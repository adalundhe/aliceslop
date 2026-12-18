#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
UE="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
exec python3 Tools/serial-unreal.py /bin/bash "$UE/Engine/Build/BatchFiles/Mac/Build.sh" AliceSlopEditor Mac Development -Project="$PWD/AliceSlop/AliceSlop.uproject" -NoHotReloadFromIDE -MaxParallelActions=1 "$@"
