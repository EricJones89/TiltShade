"""Validate TestFlight CI settings, generate Unreal config and Xcode export options."""
from __future__ import annotations
import argparse
import json
import os
from pathlib import Path
import plistlib
import re
import sys

IOS = "/Script/IOSRuntimeSettings.IOSRuntimeSettings"
XCODE = "/Script/MacTargetPlatform.XcodeProjectSettings"

def validate(env):
    bundle = env.get("IOS_BUNDLE_ID", "")
    team = env.get("APPLE_TEAM_ID", "")
    version = env.get("IOS_MARKETING_VERSION") or "0.1.0"
    if not re.fullmatch(r"[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+){2,}", bundle):
        raise ValueError("Set IOS_BUNDLE_ID to the exact registered App Store Connect bundle identifier.")
    if not re.fullmatch(r"[A-Z0-9]{10}", team):
        raise ValueError("Set APPLE_TEAM_ID to your 10-character Apple Developer Team ID.")
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise ValueError("IOS_MARKETING_VERSION must have three numeric components, such as 0.1.0.")
    return bundle, team, version

def section_values(text, section, values):
    """Unreal INI files permit repeated keys and array operators; preserve all unrelated lines."""
    lines = text.splitlines()
    heading = f"[{section}]"
    try:
        begin = next(i for i, line in enumerate(lines) if line.strip() == heading)
    except StopIteration:
        return text.rstrip() + "\n\n" + heading + "\n" + "\n".join(
            f"{key}={value}" for key, value in values.items()) + "\n"
    end = next((i for i in range(begin + 1, len(lines))
                if lines[i].strip().startswith("[")), len(lines))
    keys = {key.lower() for key in values}
    keep = [line for line in lines[begin + 1:end]
            if "=" not in line or line.split("=", 1)[0].strip().lower() not in keys]
    while keep and not keep[-1].strip():
        keep.pop()
    lines[begin + 1:end] = keep + [f"{key}={value}" for key, value in values.items()] + [""]
    return "\n".join(lines).rstrip() + "\n"

def configure_ini(path, env):
    bundle, team, version = validate(env)
    text = path.read_text()
    text = section_values(text, IOS, {
        "BundleIdentifier": bundle, "BundleName": "TiltShade",
        "BundleDisplayName": "TiltShade", "VersionInfo": version,
        "bAutomaticSigning": "True",
    })
    text = section_values(text, XCODE, {
        "bUseModernXcode": "True", "bUseModernCodeSigning": "True",
        "ModernSigningPrefix": bundle.rsplit(".", 1)[0],
        "ModernSigningTeam": team,
    })
    path.write_text(text)

def export_options(team, upload):
    return {
        "method": "app-store-connect",
        "destination": "upload" if upload else "export",
        "signingStyle": "automatic",
        "teamID": team,
        "manageAppVersionAndBuildNumber": bool(upload),
        "uploadSymbols": bool(upload),
    }

def archive_info(archive, bundle, version):
    apps = list((archive / "Products/Applications").glob("*.app"))
    if len(apps) != 1:
        raise ValueError(f"Expected exactly one app in archive: {archive}")
    info = plistlib.loads((apps[0] / "Info.plist").read_bytes())
    if info.get("CFBundleIdentifier") != bundle:
        raise ValueError(f"Archive bundle ID does not match IOS_BUNDLE_ID: {info.get('CFBundleIdentifier')!r}")
    if info.get("CFBundleShortVersionString") != version:
        raise ValueError(f"Archive marketing version does not match IOS_MARKETING_VERSION: {info.get('CFBundleShortVersionString')!r}")
    sdk = info.get("DTSDKName", "")
    if not re.match(r"iphoneos(?:2[6-9]|[3-9][0-9])(?:\.|$)", sdk):
        raise ValueError(f"Archive lacks the required iOS 26+ SDK metadata: {sdk!r}")
    number = str(info.get("CFBundleVersion", ""))
    if not number:
        raise ValueError("Archive has no CFBundleVersion.")
    return {"bundle_id": bundle, "marketing_version": version, "archive_build_number": number,
            "sdk": sdk, "archive": archive.name}

def find_archive(roots, marker, bundle, version):
    newest = []
    threshold = marker.stat().st_mtime
    errors = []
    for root in roots:
        if not root.is_dir():
            continue
        for current, dirs, _ in os.walk(root):
            for name in list(dirs):
                if not name.endswith(".xcarchive"):
                    continue
                dirs.remove(name)
                archive = Path(current) / name
                info = archive / "Info.plist"
                if not info.exists() or info.stat().st_mtime < threshold:
                    continue
                try:
                    details = archive_info(archive, bundle, version)
                except (ValueError, OSError, plistlib.InvalidFileException) as exc:
                    errors.append(str(exc))
                    continue
                newest.append((info.stat().st_mtime, archive, details))
    if not newest:
        hint = "; ".join(errors[-3:]) or "No freshly generated .xcarchive found."
        raise ValueError(f"Cannot upload a valid new TiltShade archive. {hint}")
    _, archive, details = max(newest, key=lambda row: row[0])
    return archive, details

def main():
    p = argparse.ArgumentParser(description=__doc__)
    sub = p.add_subparsers(dest="action", required=True)
    sub.add_parser("check")
    cfg = sub.add_parser("configure")
    cfg.add_argument("ini", type=Path)
    exp = sub.add_parser("export")
    exp.add_argument("plist", type=Path)
    exp.add_argument("--upload", choices=("true", "false"), required=True)
    arc = sub.add_parser("archive")
    arc.add_argument("marker", type=Path)
    arc.add_argument("metadata", type=Path)
    arc.add_argument("roots", nargs="+", type=Path)
    args = p.parse_args()
    bundle, team, version = validate(os.environ)
    if args.action == "configure":
        configure_ini(args.ini, os.environ)
    elif args.action == "export":
        args.plist.write_bytes(plistlib.dumps(export_options(team, args.upload == "true")))
    elif args.action == "archive":
        archive, details = find_archive(args.roots, args.marker, bundle, version)
        args.metadata.write_text(json.dumps(details, indent=2) + "\n")
        print(archive)
    elif args.action == "check":
        print("TestFlight configuration format is valid.")
    return 0

if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, OSError) as exc:
        print(f"TestFlight configuration error: {exc}", file=sys.stderr)
        sys.exit(1)
