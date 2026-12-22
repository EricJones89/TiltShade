#!/bin/bash
# Build a Shipping iOS archive and export/upload it using Xcode.
# Run only on a dedicated signing Mac. Never commit credentials or modify
# the repository's Windows development engine association.
set -euo pipefail
umask 077
root="$(cd "$(dirname "$0")/.." && pwd)"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
uat="$engine/Engine/Build/BatchFiles/RunUAT.sh"
run_tag="${GITHUB_RUN_ID:-local-$(date +%s)}-${GITHUB_RUN_ATTEMPT:-1}"
out="$root/Saved/TestFlightOutput/$run_tag"
upload="${UPLOAD_TESTFLIGHT:-true}"
fail(){ echo "TestFlight: $*" >&2; exit 1; }
[[ "$(uname -s)" == Darwin ]] || fail "A macOS runner with Xcode 26 and Unreal 5.9 (iOS platform support) is required."
[[ "$upload" == true || "$upload" == false ]] || fail "UPLOAD_TESTFLIGHT must be true or false."
[[ -f "$uat" ]] || fail "Unreal Engine not found; set UE_ROOT to the UE 5.9 installation directory."
[[ -f "$engine/Engine/Build/Build.version" ]] || fail "Cannot identify the Unreal Engine version."
python3 - "$engine/Engine/Build/Build.version" <<'PY'
import json,sys
v=json.load(open(sys.argv[1]))
if (v.get("MajorVersion",0),v.get("MinorVersion",0)) < (5,9):
    sys.exit("TestFlight needs an engine supporting Xcode 26/iOS 26: use Unreal Engine 5.9 or newer.")
print(f"Unreal Engine {v['MajorVersion']}.{v['MinorVersion']}.{v.get('PatchVersion',0)}")
PY
xcodebuild -version
sdk="$(xcrun --sdk iphoneos --show-sdk-version)"
[[ "${sdk%%.*}" =~ ^[0-9]+$ ]] && (( ${sdk%%.*} >= 26 )) || fail "iOS SDK 26+ required by App Store Connect; select Xcode 26+."
xcode_major="$(xcodebuild -version | awk '/^Xcode /{split($2,v,"."); print v[1]; exit}')"
[[ "$xcode_major" =~ ^[0-9]+$ ]] && ((xcode_major>=26)) || fail "Xcode 26+ required."
python3 "$root/Scripts/testflight_config.py" check
[[ -n "${ASC_KEY_ID:-}" && -n "${ASC_ISSUER_ID:-}" && -n "${ASC_PRIVATE_KEY_B64:-}" ]] \
    || fail "Missing App Store Connect API key secrets; see docs/TestFlight.md."
[[ "$ASC_KEY_ID" =~ ^[A-Z0-9]{10}$ ]] || fail "ASC_KEY_ID is invalid."
[[ "$ASC_ISSUER_ID" =~ ^[0-9a-fA-F-]{36}$ ]] || fail "ASC_ISSUER_ID is invalid."
# No secrets are written to the checkout, logs, or artifacts. The configuration
# change is temporary and restored on all normal or interrupted exits.
tmp="$(mktemp -d "${RUNNER_TEMP:-${TMPDIR:-/tmp}}/tiltshade-testflight.XXXXXX")"
config="$root/Config/DefaultEngine.ini"
backup="$tmp/DefaultEngine.ini.orig"
cleanup(){
    if [[ -f "$backup" ]]; then cp "$backup" "$config"; fi
    rm -rf -- "$tmp"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
cp "$config" "$backup"
key="$tmp/AuthKey_${ASC_KEY_ID}.p8"
python3 - "$key" <<'PY'
import base64,os,sys
from pathlib import Path
try:
    raw=base64.b64decode(os.environ.pop("ASC_PRIVATE_KEY_B64"),validate=True)
    if b"-----BEGIN PRIVATE KEY-----" not in raw or b"-----END PRIVATE KEY-----" not in raw:
        raise ValueError()
    p=Path(sys.argv[1]);p.write_bytes(raw);p.chmod(0o600)
except Exception:
    sys.exit("Invalid ASC_PRIVATE_KEY_B64. Encode the downloaded .p8 file as single-line base64.")
PY
unset ASC_PRIVATE_KEY_B64
python3 "$root/Scripts/testflight_config.py" configure "$config"
python3 "$root/Scripts/testflight_config.py" export "$tmp/ExportOptions.plist" --upload "$upload"
# Public repository job logs must not expose local signing diagnostics or
# distribute signed artifacts. On a dedicated public runner keep detailed
# logs local; private/local runs may stream them.
run_logged(){
    local log="$1"; shift
    if [[ "${REPOSITORY_PRIVATE:-true}" == true ]]; then
        "$@" 2>&1 | tee "$log"
    elif ! "$@" > "$log" 2>&1; then
        fail "Build or export failed; detailed diagnostics remain on the isolated Mac runner."
    fi
}
# Save build logs separately; only a newly produced archive matching the
# registered bundle, marketing version and SDK can reach the upload step.
mkdir -p "$out"
marker="$tmp/archive-start"
touch "$marker"
# Keep key ID and issuer out of the UAT environment; only Xcode export needs these.
build_archive(){
    # Avoid passing the upload credentials to Unreal's subprocesses.
    env -u ASC_KEY_ID -u ASC_ISSUER_ID /bin/bash "$uat" BuildCookRun "-project=$root/TiltShade.uproject" \
        -unattended -noP4 -platform=IOS -clientconfig=Shipping -build -cook \
        -map=/Engine/Maps/Entry -stage -pak -package -distribution -archive \
        "-archivedirectory=$out/archives" -utf8output
}
run_logged "$out/uat.log" build_archive
archive="$(python3 "$root/Scripts/testflight_config.py" archive "$marker" "$out/archive-metadata.json" \
    "$out/archives" "$root/Saved" "$HOME/Library/Developer/Xcode/Archives")"
echo "Found new validated iOS archive: $(basename "$archive")"
# Xcode cloud signing manages distribution certificates and, on upload,
# chooses a fresh build number in App Store Connect. This never submits
# for public App Store review or releases a version.
mkdir -p "$out/export"
run_logged "$out/export.log" xcodebuild -exportArchive -archivePath "$archive" \
    -exportOptionsPlist "$tmp/ExportOptions.plist" -exportPath "$out/export" \
    -allowProvisioningUpdates -authenticationKeyPath "$key" \
    -authenticationKeyID "$ASC_KEY_ID" -authenticationKeyIssuerID "$ASC_ISSUER_ID"
if [[ "$upload" == true ]]; then
    result="Upload accepted by Xcode; App Store Connect processing and TestFlight tester assignment remain pending."
else
    # A build-only run should actually produce an export rather than falsely
    # succeed with an empty folder.
    shopt -s nullglob
    ipas=("$out/export/"*.ipa)
    ((${#ipas[@]} == 1)) || fail "Expected one exported IPA, found ${#ipas[@]}."
    result="Signed IPA exported; no TestFlight upload requested."
fi
printf '%s\n' "$result" | tee "$out/result.txt"
if [[ -n "${GITHUB_STEP_SUMMARY:-}" ]]; then
    printf '### TiltShade iOS release\n\n%s\n' "$result" >> "$GITHUB_STEP_SUMMARY"
fi
