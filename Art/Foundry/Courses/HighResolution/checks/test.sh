#!/bin/bash
set -euo pipefail
test -n "$ORRA_JOB_FD"
src=$1
test -s "$src/Dispatch.hpp"
test ! -e "$2"
mkdir "$2"
cp -p "$src/Plate.cpp" "$2/Plate.cpp"
xcrun clang++ -std=c++20 -O3 -arch arm64 -ffp-contract=off -Wall -Wextra -Werror -I"$1" "$2/Plate.cpp" -o "$2/Plate"
"$2/Plate"
