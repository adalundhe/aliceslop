#!/bin/bash
# Build one arm64 Maya 2027 MPxCommand in the shared job reservation.
set -euo pipefail
if [[ -z ${ORRA_JOB_FD:-} ]];then echo "Reserve a project job first" >&2; exit 2;fi
root=${1:-$PWD}
out=${2:?Specify a separate output directory}
sourceDir="$(cd "$(dirname "$0")" && pwd)"
maya=${MAYA_LOCATION:-/Applications/Autodesk/maya2027}
lib="$maya/Maya.app/Contents/MacOS"
test -f "$maya/include/maya/MFnNurbsCurve.h"
test -f "$root/OrraMetal/Environment/Print.hpp"
test -f "$root/Art/Foundry/Press/Encode.hpp"
mkdir -p "$out"
xcrun clang++ -std=c++20 -arch arm64 -O3 -ffp-contract=off -Wall -Wextra -Werror -bundle \
  -DMAC_PLUGIN -D_BOOL -DOSMac_ -DREQUIRE_IOSTREAM -isystem "$maya/include" \
  -I"$root/OrraMetal" -I"$root/Art/Foundry/Press" "$sourceDir/Weaver.cpp" \
  -L"$lib" -lOpenMaya -lcompression -lz -lFoundation -Wl,-rpath,"$lib" -o "$out/orraWeave.bundle"
