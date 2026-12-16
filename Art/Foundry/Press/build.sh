#!/bin/bash
set -euo pipefail
if [[ -z ${ORRA_JOB_FD:-} ]];then echo "Use Tools/serial-unreal.py to reserve this Mac" >&2; exit 2;fi
root=${1:-$PWD}
dst=${2:-$root/Saved/OrraMetal/Maya}
maya=${MAYA_LOCATION:-/Applications/Autodesk/maya2027}
lib="$maya/Maya.app/Contents/MacOS"
test -e "$maya/include/maya/MRenderUtil.h"
mkdir -p "$dst"
xcrun clang++ -std=c++20 -arch arm64 -O2 -ffp-contract=off -Wall -Wextra -Werror -bundle -DMAC_PLUGIN -D_BOOL -DOSMac_ -DREQUIRE_IOSTREAM -isystem "$maya/include" -I"$root/OrraMetal" "$root/Art/Foundry/Press/Press.cpp" -L"$lib" -lOpenMaya -lOpenMayaRender -lcompression -lz -lFoundation -Wl,-rpath,"$lib" -o "$dst/orraPrint.bundle"
