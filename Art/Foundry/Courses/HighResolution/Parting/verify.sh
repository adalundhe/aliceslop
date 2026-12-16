#!/bin/bash
# From project root, under the common job lock. No warming of the master.
set -euo pipefail
test -n "$ORRA_JOB_FD"
test "$#" = 2
dir=$(cd "$(dirname "$0")" && pwd)
d=$1
native=$2
python3 -B "$dir/prepare.py" --verify "$d" --native "$native"
test ! -e "$d/Check"
mkdir "$d/Check"
cp -p "$d/Plate.cpp" "$d/Check/Plate.cpp"
xcrun clang++ -std=c++20 -O3 -arch arm64 -ffp-contract=off -Wall -Wextra -Werror -I"$d" "$d/Check/Plate.cpp" -o "$d/Check/Plate"
"$d/Check/Plate"
xcrun clang++ -std=c++20 -O3 -arch arm64 -ffp-contract=off -Wall -Wextra -Werror -I"$d" "$dir/Witness.cpp" -o "$d/Check/Witness"
python3 -B - "$d" <<'PY' | "$d/Check/Witness"
import sys
sys.path.insert(0,sys.argv[1])
from Registry import book,input_spec
row=book()['GreySett']
print(input_spec(row,1)[1],input_spec(row,2)[1])
PY
python3 -B "$dir/Continuity.py" "$native" "$d"
