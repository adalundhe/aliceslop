#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ -z ${ORRA_JOB_FD:-} ]]; then
    exec python3 Tools/serial-unreal.py /bin/bash "$0"
fi
"${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}" -t 1 -b --factory-startup --python-exit-code 1 -P Art/nell_fanlight.py -- --cycles-device METAL
"${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/AliceSlop/AliceSlop.uproject" \
    -run=pythonscript -script="$PWD/Tools/nell-fanlight-assets.py" -nullrhi -unattended -NoP4 -NoSound -nosplash -stdout \
    -ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False \
    -abslog="$PWD/AliceSlop/Saved/NellFanlightAssets.log"
grep -q 'FANLIGHT_ASSETS ready' AliceSlop/Saved/NellFanlightAssets.log
