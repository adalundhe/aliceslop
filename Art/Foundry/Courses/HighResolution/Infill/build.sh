#!/bin/bash
set -euo pipefail
test -n "$ORRA_JOB_FD"
libdir=$(cd "$(dirname "$0")" && pwd)
d=$1
python3 -B "$libdir/prepare.py" --expect 9ae0cbc7a2c3988531415f4ad90dcf0587e7f1a357e8a3a0b392049269fab855 --stage "$d"
maya=/Applications/Autodesk/maya2027
lib="$maya/Maya.app/Contents/MacOS"
xcrun clang++ -std=c++20 -arch arm64 -O3 -ffp-contract=off -Wall -Wextra -Werror -bundle -DMAC_PLUGIN -D_BOOL -DOSMac_ -DREQUIRE_IOSTREAM -isystem "$maya/include" "$d/Mill.cpp" -L"$lib" -lOpenMaya -lOpenMayaRender -lFoundation -Wl,-rpath,"$lib" -o "$d/orraSection.bundle"
python3 -B -c 'from pathlib import Path;import hashlib,sys; root=Path(sys.argv[1]); h=hashlib.sha256((root/"orraSection.bundle").read_bytes()).hexdigest();s=hashlib.sha256((root/"Sources.json").read_bytes()).hexdigest(); (root/"Binding").open("x").write(s+" "+h+"\n"); print(s,h)' "$d"
