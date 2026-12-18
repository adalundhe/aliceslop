#!/bin/bash
# Read saved graph dependencies in a commandlet. Never save or recompile assets.
set -eu
cd "$(dirname "$0")/.."
UE="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
LOG="$PWD/AliceSlop/Saved/NellMaterialGraphs.log"
python3 Tools/serial-unreal.py "$UE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" \
    "$PWD/AliceSlop/AliceSlop.uproject" -run=pythonscript -script="$PWD/Tools/check-nell-materials.py" \
    -nullrhi -ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False \
    -unattended -nosplash -stdout -NoSound -NoP4 -abslog="$LOG"
grep -q 'NELL_GRAPH_PASS checked' "$LOG"
if [ "${1:-}" != --graphs-only ]; then
    python3 Tools/check-nell-materials.py "$@"
fi
