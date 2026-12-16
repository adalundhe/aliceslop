#!/bin/bash
# One bounded job. Repeat exactly on a paused or partial selection.
set -euo pipefail
: "${ORRA_JOB_FD:?Run through Tools/serial-unreal.py}"
root=$(cd "${1:?Project root}" && pwd)
output=${2:?Fresh independent destination}
family=${3:?stock, face, shelter or issued}
side=${4:?2048 or 4096}
shift 4
here=$(cd "$(dirname "$0")" && pwd)
src="$root/Art/Foundry/Weaving"
[[ "$side" == 2048 || "$side" == 4096 ]] || exit 2
[[ $# -gt 0 ]] || { echo "Choose named textile articles" >&2; exit 2; }
case "$family" in
    stock) entry=weave.sh;;
    issued|face|shelter) entry=print.sh;;
    *) echo "Unknown article condition" >&2; exit 2;;
esac
export MAYA_LOCATION=${MAYA_LOCATION:-/Applications/Autodesk/maya2027}
export MAYAPY=${MAYAPY:-"$MAYA_LOCATION/Maya.app/Contents/bin/mayapy"}
python3 -B "$here/preflight.py" "$root" --host --locked --output "$output"
mkdir -p "$output"
dst=$(cd "$output" && pwd)
work=$(mktemp -d "$dst/session.XXXXXXXX")
plates="$dst/$family$side"
mkdir -p "$work/maya"
export MAYA_APP_DIR="$work/maya" MAYA_DISABLE_CIP=1 MAYA_DISABLE_CER=1
export PYTHONDONTWRITEBYTECODE=1 OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 VECLIB_MAXIMUM_THREADS=1
echo "Maya log $work/Print.log"
(
    cd "$here"
    shasum -a 256 Weaver.cpp Spindle.hpp Service.hpp Measure.hpp Scene.hpp build.sh
    cd "$root"
    shasum -a 256 OrraMetal/{Jobs.hpp,Environment/Print.hpp} Art/Foundry/Press/Encode.hpp
) >"$work/Build.sha256"
bundle="$dst/bin/orraWeave.bundle"
if [[ -f "$bundle" ]]; then
    cmp "$work/Build.sha256" "$dst/bin/Build.sha256"
    (cd "$dst/bin" && shasum -a 256 -c Binary.sha256)
else
    bash "$here/build.sh" "$root" "$work/bin"
    cp "$work/Build.sha256" "$work/bin/Build.sha256"
    (cd "$work/bin" && shasum -a 256 orraWeave.bundle >Binary.sha256)
    [[ ! -e "$dst/bin" ]] || { echo "Unregistered binary location" >&2; exit 1; }
    mv "$work/bin" "$dst/bin"
fi
args=("$work/Print.log" "$bundle" "$plates" "$@" --src "$src" --side "$side"
    --count 3 --workers "${WEAVER_WORKERS:-6}" --seconds 25 --row-cap "${WEAVER_ROW_CAP:-0}" --probe)
if [[ "$family" != stock ]]; then args+=(--state "$family"); fi
bash "$here/$entry" "${args[@]}"
if grep -Eq '^(PANEL|WEAVER)_OK complete$' "$work/Print.log"; then
    if [[ "$family" == stock ]]; then
        python3 -B "$here/check.py" "$plates"
    else
        python3 -B "$here/check_panels.py" --src "$src" "$plates"
    fi
    echo "Verified selection in $plates"
else
    echo "Selection incomplete. Repeat the same reserved command from the same output directory."
fi
