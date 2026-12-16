#!/bin/bash
set -euo pipefail
test -n "${ORRA_JOB_FD:-}"
src=$(cd "$(dirname "$0")" && pwd)
d=$1
shift
python3 -B "$src/prepare.py" --stage "$d" "$@"
maya=/Applications/Autodesk/maya2027
lib="$maya/Maya.app/Contents/MacOS"
xcrun clang++ -std=c++20 -arch arm64 -O3 -ffp-contract=off -Wall -Wextra -Werror -bundle -DMAC_PLUGIN -D_BOOL -DOSMac_ -DREQUIRE_IOSTREAM -isystem "$maya/include" "$d/Mill.cpp" -L"$lib" -lOpenMaya -lOpenMayaRender -lFoundation -Wl,-rpath,"$lib" -o "$d/orraSection.bundle"
python3 -B "$src/prepare.py" --verify "$d" "$@"
python3 -B - "$d" <<'PY'
from pathlib import Path
import hashlib,sys
d=Path(sys.argv[1])
stamp=' '.join(hashlib.sha256((d/n).read_bytes()).hexdigest() for n in ['Sources.json','orraSection.bundle'])
with (d/'Binding').open('x') as f:
    print(stamp,file=f)
print(stamp)
PY

xcrun clang++ -std=c++20 -arch arm64 -O3 -ffp-contract=off -Wall -Wextra -Werror -I"$d" "$src/Witness.cpp" -o "$d/EndwoodTest"
PYTHONPATH="$d" python3 -B - <<'PY' | "$d/EndwoodTest"
from Registry import book, input_spec
rows = book()
for name in ('WoodPavior', 'TarBlock'):
    r = rows[name]
    print(r['stockId'], input_spec(r,1)[1], input_spec(r,2)[1])
PY
