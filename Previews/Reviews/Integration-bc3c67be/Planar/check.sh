#!/bin/bash
set -euo pipefail
: "${ORRA_JOB_FD:?Run under Tools/serial-unreal.py}"
d=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$d/../../../../../.." && pwd)
t=$(cd "$d/../../../FeatherTrial/OrraMetal" && pwd)
cd "$root"
ulimit -c 0
memory_pressure -Q
sysctl vm.swapusage
python3 -B - "$t" "$d" <<'PY'
import re, sys
from pathlib import Path
t,d=map(Path,sys.argv[1:])
host=(t/'Game/Runtime/Runtime.mm').read_text()
j=re.findall(r'static constexpr V2 offsets\[\]\s*=\s*(\{.*?\});\s*V2 j = offsets\[frame % 8\]',host,re.S)
if len(j)!=1 or j[0].count('{')!=9: raise SystemExit("Unexpected jitter schedule")
(d/'Offsets.inc').write_text('static constexpr simd_float2 offsets[] = '+j[0]+';\n')
print('Runtime offsets', ' '.join(j[0].split()))
PY
python3 -B "$d/band.py"
flags=(-std=c++20 -O1 -Wall -Wextra -Werror -fobjc-arc -fmodules-cache-path="$d/Cache"
 -I"$t/Engine/Compat" -IAliceSlop/Source/AliceSlop -I"$t" -I"$t/Engine/Core" -I"$t/Game" -I"$t/Game/City" -I"$t/Game/Environment" -IArt)
xcrun clang++ "${flags[@]}" "$d/Patch.mm" -framework Foundation -framework Metal -lz -o "$d/patch-probe"
rc=0
"$d/patch-probe" "$t" "$d/Missing" "$d/Patch.metal" >"$d/Missing.log" 2>&1 || rc=$?
test "$rc" = 2
grep -F 'Missing required shader' "$d/Missing.log" |cut -c1-155
"$d/patch-probe" "$t" "$t" "$d/Patch.metal" 2>&1 |tee "$d/Patch.log"
