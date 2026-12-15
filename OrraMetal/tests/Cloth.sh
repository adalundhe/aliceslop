#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
if [[ -z "${ORRA_JOB_FD:-}" ]]; then
    exec python3 Tools/serial-unreal.py /bin/bash OrraMetal/tests/Cloth.sh "$@"
fi
out=Saved/OrraMetal
bash OrraMetal/build.sh "$out/ClothTest"
"$out/ClothTest"

