#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
if [[ -z "${ORRA_JOB_FD:-}" ]]; then
    exec python3 Tools/serial-unreal.py /bin/bash OrraMetal/tests/Jump.sh
fi
out=Saved/OrraMetal
bash OrraMetal/build.sh "$out/JumpTest" "$out/ControlsTest" "$out/JumpStairsTest" "$out/JumpForceTest"
"$out/ControlsTest"
failed=0
"$out/JumpStairsTest" || failed=1
"$out/JumpForceTest" || failed=1
"$out/JumpTest" || failed=1
exit "$failed"
