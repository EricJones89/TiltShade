#!/bin/bash
# Run on the signing Mac after configuring the iOS project settings.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
uat="$engine/Engine/Build/BatchFiles/RunUAT.sh"
if [[ ! -f "$uat" ]]; then
    echo "Set UE_ROOT to the folder containing the Unreal Engine directory." >&2
    exit 1
fi
exec /bin/bash "$uat" BuildCookRun "-project=$root/TiltShade.uproject" \
    -noP4 -platform=IOS -clientconfig=Development -build -cook \
    -map=/Engine/Maps/Entry -stage -pak -package -archive \
    "-archivedirectory=$root/Saved/IOSBuild"

