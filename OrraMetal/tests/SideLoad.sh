#!/bin/bash
# From the repository root, run bash OrraMetal/tests/SideLoad.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
if [[ -z "${ORRA_JOB_FD:-}" ]]; then
    exec python3 Tools/serial-unreal.py /bin/bash OrraMetal/tests/SideLoad.sh
fi
out=Saved/OrraMetal
mkdir -p "$out"
xcrun clang++ -std=c++20 -O2 -Wall -Wextra -Werror -IOrraMetal -fobjc-arc \
    OrraMetal/tests/SideLoad.mm -framework Foundation -framework Metal -framework MetalKit \
    -o "$out/SideLoad"
status=0
for image in Art/Surfaces/NellSide{Dermis,Zones}.png Art/Surfaces/NellDermalGrain.png; do
    if ! ffmpeg -nostdin -v error -xerror -threads 1 -i "$image" -frames:v 1 \
        -pix_fmt rgba -threads 1 -f rawvideo - | "$out/SideLoad" "$image"; then
        status=1
    fi
done
exit "$status"
