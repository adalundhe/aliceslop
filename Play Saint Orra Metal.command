#!/bin/bash
set -eu
cd "$(dirname "$0")"
if [[ -z "${ORRA_JOB_FD:-}" ]];then
    exec python3 Tools/serial-unreal.py /bin/bash "$0" "$@"
fi
bash OrraMetal/build.sh
ORRA_BUILD_ID=$(python3 -B OrraMetal/Provenance.py --record --id)
export ORRA_BUILD_ID
exec Saved/OrraMetal/SaintOrra "$@"
