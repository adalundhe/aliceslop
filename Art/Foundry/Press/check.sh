#!/bin/bash
# Run from the project root through Tools/serial-unreal.py. Optional
# arguments are unmodified PNT2 plates to check against their material.
set -euo pipefail
: "${ORRA_JOB_FD:?Run through Tools/serial-unreal.py}"
src="$(cd "$(dirname "$0")" && pwd)"
build=Saved/OrraMetal/Environment
mkdir -p "$build"
d=$(mktemp -d "$build/StockCheck.XXXXXX")
printf '%s\n' "$d"
python3 -B "$src/package.py" "$d/Collection.stk"
for test in StockChartTest WetStockTest; do
    xcrun clang++ -IOrraMetal/Compat -IAliceSlop/Source/AliceSlop -IOrraMetal \
        -std=c++20 -O3 -Werror -Wall -Wextra -arch arm64 \
        "OrraMetal/tests/$test.cpp" -lcompression -lz -o "$d/$test"
done
"$d/StockChartTest" "$d/Collection.stk" "$@"
"$d/WetStockTest"
