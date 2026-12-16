#!/bin/bash
# Run from the root with Tools/serial-unreal.py. Build privately in a fresh
# directory. Output contains all local material sources next to the .ma files.
set -euo pipefail
: "${ORRA_JOB_FD:?Require the project launcher}"
root="$PWD"
shop=$(cd "$(dirname "$0")" && pwd)
dst=$1
[ "$#" -ge 3 ] && [ "$#" -le 4 ] || { echo "Use signs.sh NEW_DEST WIDTH HEIGHT [ORDER.json]" >&2;exit 2; }
test ! -e "$dst"
mkdir -p "$dst/preferences"
dst=$(cd "$dst" && pwd)
export MAYA_APP_DIR="$dst/preferences" PYTHONDONTWRITEBYTECODE=1 OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 VECLIB_MAXIMUM_THREADS=1
maya=/Applications/Autodesk/maya2027
lib="$maya/Maya.app/Contents/MacOS"
ma="$maya/Maya.app/Contents/bin/mayapy"
xcrun clang++ -std=c++20 -arch arm64 -O3 -ffp-contract=off -Wall -Wextra -Werror -bundle -DMAC_PLUGIN -D_BOOL -DOSMac_ -DREQUIRE_IOSTREAM \
    -isystem "$maya/include" -I"$root/OrraMetal" -I"$root/Art/Foundry/Press" "$shop/Letterpress.cpp" -L"$lib" \
    -lOpenMaya -lOpenMayaRender -lcompression -lz -lFoundation -Wl,-rpath,"$lib" -o "$dst/orraSign.bundle"
function run_sign_pass(){
    local phase=$1
    shift
    local log="$dst/$phase.log"
    if ! "$ma" -B "$shop/signs.py" "$@" >"$log" 2>&1 ||
        grep -Eq '^Traceback \(most recent call last\)|Fatal Error|Segmentation fault' "$log" ||
        [ "$(grep -cxF "SIGN_CHECKED $phase" "$log")" != 1 ];then
        tail -20 "$log" >&2
        return 1
    fi
    grep -E 'Physical lettering|Verified physical face assignments|Native fit|SIGN_CHECKED' "$log"
}
run_sign_pass created "$dst/bench" "$dst/orraSign.bundle" "${@:2}"
test -f "$dst/bench/reading.json"
# The authoring tree is unavailable when Maya resolves the graph a second time.
# This also forces all generated references to be portable to the quay.
test ! -e "$dst/assembly"
mkdir "$dst/reopened"
mv "$dst/bench" "$dst/assembly"
export MAYA_APP_DIR="$dst/reopened"
run_sign_pass opened "$dst/assembly" open
echo "Reopened on new workspace in $SECONDS seconds"
