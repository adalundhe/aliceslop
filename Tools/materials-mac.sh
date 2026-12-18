#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
UE="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
exec python3 Tools/serial-unreal.py "$UE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/AliceSlop/AliceSlop.uproject" -run=pythonscript -script="$PWD/Tools/materials.py" -nullrhi -ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False -unattended -nosplash -stdout -NoSound -NoP4 -abslog="$PWD/AliceSlop/Saved/OrraMaterials.log"

