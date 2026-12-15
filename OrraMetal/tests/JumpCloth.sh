#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
if [[ -z "${ORRA_JOB_FD:-}" ]]; then
    exec python3 Tools/serial-unreal.py /bin/bash OrraMetal/tests/JumpCloth.sh "$@"
fi
out=Saved/OrraMetal
bash OrraMetal/build.sh "$out/JumpClothTest"
result=0
for route in "${@:-run}"; do
    "$out/JumpClothTest" "$route" > "$out/JumpCloth-$route.log" 2>&1 || result=1
    tail -5 "$out/JumpCloth-$route.log"
done
exit "$result"
