set -euo pipefail
: "${ORRA_JOB_FD:?requires project lock}"
p=$(cd "$(dirname "$0")" && pwd)
s=$(cd "$p/../.." && pwd)
cd "$s/../FeatherTrial"
date
memory_pressure -Q
sysctl vm.swapusage
df -h .
ps -Ac -o comm= |grep -Ei 'Unreal|Blender|SaintOrra|Maya' ||true
export ORRA_BUILD_ID=$(python3 -B OrraMetal/Provenance.py --record --id)
test "$ORRA_BUILD_ID" = "$(cat "$s/Feather/build")"
echo "$ORRA_BUILD_ID"
function capture {
 local name=$1 samples=$2 flags=$3
 local args=(--review --traverse --hold --width 1280 --frames 25 --samples "$samples" --inspect beauty)
 Saved/OrraMetal/SaintOrra "${args[@]}" --capture "$p/$name" >"$p/$name.log" 2>&1 || { tail -7 "$p/$name.log"|cut -c1-196;return 1; }
 grep -F "flags 1663/$flags " "$p/$name.log" |head -1
 pin=$(awk '/^Stills SHA-256 /{print $3;exit}' "$p/$name.log")
 python3 -B OrraMetal/tests/Still.py "$p/$name" "$pin" -- "${args[@]}" > "$p/$name.proof"
 grep -E 'GPU submissions' "$p/$name.log"|cut -c1-112
 grep '^Stock Metal IO cumulative session' "$p/$name.log"|tail -1
 python3 -B OrraMetal/tests/SurfaceOutliers.py "$p/$name"
}
export ORRA_CONFIG_OVERRIDES="$p/Quiet"
capture NoSensor 4 78
capture Single 1 78
unset ORRA_CONFIG_OVERRIDES
capture Return 4 79
python3 -B - "$s" "$p" <<'PY'
import os,sys
from pathlib import Path as P
s,p=map(P,sys.argv[1:]);sys.path.insert(0,str(s/'Measure'))
text=(s/'Measure/fixed.py').read_text()
body=text[:text.index('for panel in')]+text[text.index('stack=list'):]
for item in [s/'Feather/settled',p/'NoSensor',p/'Single',p/'Return']:
 print(item.name)
 sys.argv[1]=str(item)
 exec(compile(body.replace("frames(out/'settled')","frames(out)"),'Held','exec'),{})
PY
date
