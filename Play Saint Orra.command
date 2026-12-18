#!/bin/bash
# Standalone editor game, no changes to installed Unreal Engine.
set -eu
cd "$(dirname "$0")"
if [[ -z ${ORRA_JOB_FD:-} ]]; then
  exec python3 Tools/serial-unreal.py /bin/bash "./Play Saint Orra.command" "$@"
fi
UE="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
module=AliceSlop/Binaries/Mac/libUnrealEditor-AliceSlop.dylib
if [[ ! -f "$module" || -n "$(find AliceSlop/Source -type f -newer "$module" -print -quit)" ]]; then
  Tools/build-mac.sh
fi
# Both levels bind Nell's current Blender groom. Headless simulation
# tests have no rendered assets to prepare.
if [[ " $* " != *" -OrraTest "* ]]; then
  Tools/ensure-nell-groom.sh
fi
exec "$UE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/AliceSlop/AliceSlop.uproject" -game -windowed -ResX="${ORRA_WIDTH:-1440}" -ResY="${ORRA_HEIGHT:-900}" -nosplash -ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False -NoP4 -NoLiveCoding -abslog="$PWD/AliceSlop/Saved/${ORRA_LOG:-OrraGame}.log" "$@"

