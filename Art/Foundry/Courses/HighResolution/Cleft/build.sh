#!/bin/bash
set -euo pipefail
test -n "$ORRA_JOB_FD"
libdir=$(cd "$(dirname "$0")" && pwd)
d=$1
python3 -B "$libdir/prepare.py" --expect f32b3f46e5600d5998a9333d8e6428345aa25c3783e6834a8a40008f1017b6ad --stage "$d"
maya=/Applications/Autodesk/maya2027
lib="$maya/Maya.app/Contents/MacOS"
xcrun clang++ -std=c++20 -arch arm64 -O3 -ffp-contract=off -Wall -Wextra -Werror -bundle -DMAC_PLUGIN -D_BOOL -DOSMac_ -DREQUIRE_IOSTREAM -isystem "$maya/include" "$d/Mill.cpp" -L"$lib" -lOpenMaya -lOpenMayaRender -lFoundation -Wl,-rpath,"$lib" -o "$d/orraSection.bundle"
python3 -B -c 'from pathlib import Path;import hashlib,sys; root=Path(sys.argv[1]); h=hashlib.sha256((root/"orraSection.bundle").read_bytes()).hexdigest();s=hashlib.sha256((root/"Sources.json").read_bytes()).hexdigest(); (root/"Binding").open("x").write(s+" "+h+"\n"); print(s,h)' "$d"
