#!/bin/bash
# Run this through Tools/serial-unreal.py from the project root.
set -euo pipefail
cd "$(dirname "$0")/../.."
if [[ -z "${ORRA_JOB_FD:-}" ]]; then
    exec python3 Tools/serial-unreal.py /bin/bash OrraMetal/tests/SplitPasses.sh
fi
bash OrraMetal/build.sh
ORRA_BUILD_ID=$(python3 -B OrraMetal/Provenance.py --record --id)
export ORRA_BUILD_ID
out=$(mktemp -d Saved/OrraMetal/Passes-XXXXXX)
echo "GPU diagnostic in $out"
shasum -a 256 OrraMetal/{Runtime.mm,Glass.metal,Groom.cpp,Shared.h,HairMotion.hpp} \
    Saved/OrraMetal/{Glass.metallib,SaintOrra} > "$out/sha256.txt"
for lens in wide portrait; do
    options=()
    if [[ "$lens" == wide ]]; then options=(--walk); fi
    Saved/OrraMetal/SaintOrra --profile --movie "$out/$lens.mp4" --frames 60 ${options[@]+"${options[@]}"} 2>&1 | tee "$out/$lens.log"
done
