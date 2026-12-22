"""Offline tests of the CI gate, archive validation, and scripted release flow."""
import base64
import importlib.util
import json
import os
from pathlib import Path
import plistlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("testflight_config", ROOT/"Scripts/testflight_config.py")
config = importlib.util.module_from_spec(spec)
spec.loader.exec_module(config)
ENV = {
    "IOS_BUNDLE_ID": "com.example.TiltShade",
    "APPLE_TEAM_ID": "ABCDE12345",
    "IOS_MARKETING_VERSION": "0.1.0",
}
ORIGINAL = """[/Script/EngineSettings.GameMapsSettings]
GameDefaultMap=/Engine/Maps/Entry

[/Script/IOSRuntimeSettings.IOSRuntimeSettings]
bSupportsLandscapeLeftOrientation=True
BundleIdentifier=com.old.TiltShade
AdditionalPlistData=<key>NSMotionUsageDescription</key><string>Tilt to steer</string>
"""

class TestConfig(unittest.TestCase):
    def test_config_preserves_unrelated_settings(self):
        with tempfile.TemporaryDirectory() as td:
            ini = Path(td)/"DefaultEngine.ini"
            ini.write_text(ORIGINAL)
            config.configure_ini(ini, ENV)
            text = ini.read_text()
            self.assertIn("GameDefaultMap=/Engine/Maps/Entry", text)
            self.assertIn("bSupportsLandscapeLeftOrientation=True", text)
            self.assertIn("NSMotionUsageDescription", text)
            self.assertIn("BundleIdentifier=com.example.TiltShade", text)
            self.assertNotIn("com.old.TiltShade", text)
            self.assertIn("ModernSigningTeam=ABCDE12345", text)
            config.configure_ini(ini, ENV)
            self.assertEqual(text, ini.read_text())

    def test_reject_invalid_values(self):
        for key,val in [("IOS_BUNDLE_ID","com.*"),("APPLE_TEAM_ID","bad"),
                        ("IOS_MARKETING_VERSION","bad\nOther=key")]:
            with self.subTest(key=key):
                env=dict(ENV);env[key]=val
                with self.assertRaises(ValueError): config.validate(env)

    def test_export_options(self):
        for upload in (True,False):
            result=config.export_options(ENV["APPLE_TEAM_ID"],upload)
            self.assertEqual(result["method"],"app-store-connect")
            self.assertEqual(result["destination"],"upload" if upload else "export")
            self.assertEqual(result["manageAppVersionAndBuildNumber"],upload)
            self.assertEqual(result["teamID"],ENV["APPLE_TEAM_ID"])
            self.assertEqual(result["signingStyle"],"automatic")

    def test_archive_validation(self):
        with tempfile.TemporaryDirectory() as td:
            a=Path(td)/"TiltShade.xcarchive"
            app=a/"Products/Applications/TiltShade.app";app.mkdir(parents=True)
            info={"CFBundleIdentifier":ENV["IOS_BUNDLE_ID"],
                  "CFBundleShortVersionString":ENV["IOS_MARKETING_VERSION"],
                  "CFBundleVersion":"1","DTSDKName":"iphoneos26.1"}
            path=app/"Info.plist";path.write_bytes(plistlib.dumps(info))
            self.assertEqual(config.archive_info(a,ENV["IOS_BUNDLE_ID"],"0.1.0")["sdk"],"iphoneos26.1")
            for key,bad in [("CFBundleIdentifier","com.wrong.App"),("CFBundleShortVersionString","1.0.0"),
                            ("DTSDKName","iphoneos17.1"),("CFBundleVersion","")]:
                invalid=dict(info);invalid[key]=bad;path.write_bytes(plistlib.dumps(invalid))
                with self.assertRaises(ValueError):config.archive_info(a,ENV["IOS_BUNDLE_ID"],"0.1.0")

class TestMockRelease(unittest.TestCase):
    """Fake tools prove orchestration; no Apple account, signing, or real upload is used."""
    def run_pipeline(self, upload, archive_sdk="iphoneos26.1", xcode_sdk="26.1.1"):
        with tempfile.TemporaryDirectory() as td:
            temp=Path(td);project=temp/"project";scripts=project/"Scripts"
            scripts.mkdir(parents=True);(project/"Config").mkdir()
            for script in ("package-testflight.sh","testflight_config.py"):
                shutil.copyfile(ROOT/"Scripts"/script,scripts/script)
            ini=project/"Config/DefaultEngine.ini";ini.write_text(ORIGINAL)
            (project/"TiltShade.uproject").write_text('{"EngineAssociation":"5.9"}')
            engine=temp/"UE_5.9";uat=engine/"Engine/Build/BatchFiles/RunUAT.sh"
            uat.parent.mkdir(parents=True)
            (engine/"Engine/Build/Build.version").write_text('{"MajorVersion":5,"MinorVersion":9,"PatchVersion":0}')
            uat.write_text("""#!/bin/bash
set -euo pipefail
python3 - "$@" <<'UAT'
import os,sys,plistlib
from pathlib import Path
args=sys.argv[1:]
assert "-distribution" in args and "-clientconfig=Shipping" in args
assert "ASC_PRIVATE_KEY_B64" not in os.environ and "ASC_KEY_ID" not in os.environ
out=Path(next(a.split("=",1)[1] for a in args if a.startswith("-archivedirectory=")))
proj=Path(next(a.split("=",1)[1] for a in args if a.startswith("-project="))).parent
assert "ModernSigningTeam=ABCDE12345" in (proj/"Config/DefaultEngine.ini").read_text()
archive=out/"TiltShade.xcarchive"
app=archive/"Products/Applications/TiltShade.app";app.mkdir(parents=True)
(archive/"Info.plist").write_bytes(plistlib.dumps({"Name":"TiltShade"}))
(app/"Info.plist").write_bytes(plistlib.dumps({"CFBundleIdentifier":"com.example.TiltShade","CFBundleShortVersionString":"0.1.0","CFBundleVersion":"1","DTSDKName":os.environ["FAKE_ARCHIVE_SDK"]}))
UAT
""")
            bin=temp/"bin";bin.mkdir()
            tools={
                "uname":"#!/bin/sh\necho Darwin\n",
                "xcrun":f"#!/bin/sh\necho {xcode_sdk}\n",
                "xcodebuild":"""#!/bin/bash
set -euo pipefail
if [[ "$1" == -version ]]; then
 echo 'Xcode 26.1.1'
 exit 0
fi
python3 - "$@" <<'XCODE'
import os,sys,plistlib
from pathlib import Path
args=sys.argv[1:]
assert "-exportArchive" in args and "-allowProvisioningUpdates" in args
def val(key):return args[args.index(key)+1]
key=Path(val("-authenticationKeyPath"))
assert key.exists() and key.stat().st_mode & 0o777 == 0o600
opts=plistlib.loads(Path(val("-exportOptionsPlist")).read_bytes())
assert opts["method"]=="app-store-connect" and opts["teamID"]=="ABCDE12345"
assert opts["destination"]==("upload" if os.environ["UPLOAD_TESTFLIGHT"]=="true" else "export")
assert opts["manageAppVersionAndBuildNumber"]==(opts["destination"]=="upload")
assert "ASC_PRIVATE_KEY_B64" not in os.environ
if opts["destination"]=="export":
 (Path(val("-exportPath"))/"TiltShade.ipa").write_bytes(b"MOCK IPA")
Path(os.environ["MOCK_EXPORT_MARKER"]).write_text(opts["destination"])
print("MOCK Xcode distribution completed")
XCODE
"""
            }
            for name,body in tools.items():
                f=bin/name;f.write_text(body);f.chmod(0o755)
            marker=temp/"export-called";runner=temp/"runner";runner.mkdir()
            home=temp/"home";home.mkdir()
            fake_key=b"-----BEGIN PRIVATE KEY-----\nMOCK-TEST-ONLY\n-----END PRIVATE KEY-----\n"
            env=dict(os.environ,**ENV,PATH=str(bin)+os.pathsep+os.environ["PATH"],UE_ROOT=str(engine),
                     RUNNER_TEMP=str(runner),HOME=str(home),ASC_KEY_ID="ABCDE12345",
                     ASC_ISSUER_ID="01234567-89ab-cdef-0123-456789abcdef",
                     ASC_PRIVATE_KEY_B64=base64.b64encode(fake_key).decode(),
                     UPLOAD_TESTFLIGHT=str(upload).lower(),FAKE_ARCHIVE_SDK=archive_sdk,
                     MOCK_EXPORT_MARKER=str(marker),GITHUB_RUN_ID="test",GITHUB_RUN_ATTEMPT="1")
            result=subprocess.run(["bash",str(scripts/"package-testflight.sh")],env=env,
                                  text=True,capture_output=True,timeout=30)
            self.assertEqual(ini.read_text(),ORIGINAL)
            self.assertEqual(list(runner.iterdir()),[])  # temporary credentials removed
            self.assertNotIn("MOCK-TEST-ONLY",result.stdout+result.stderr)
            valid=archive_sdk.startswith("iphoneos26.") and xcode_sdk.startswith("26.")
            if valid:
                self.assertEqual(result.returncode,0,result.stdout+result.stderr)
                self.assertEqual(marker.read_text(),"upload" if upload else "export")
                out=project/"Saved/TestFlightOutput/test-1"
                self.assertTrue((out/"archive-metadata.json").exists())
                self.assertTrue((out/"result.txt").exists())
            else:
                self.assertNotEqual(result.returncode,0)
                self.assertFalse(marker.exists())

    def test_upload_orchestration(self):self.run_pipeline(True)
    def test_export_only_orchestration(self):self.run_pipeline(False)
    def test_reject_old_archive_sdk(self):self.run_pipeline(True,archive_sdk="iphoneos17.1")
    def test_reject_old_sdk_before_build(self):self.run_pipeline(True,xcode_sdk="17.1")

if __name__=="__main__":unittest.main()
