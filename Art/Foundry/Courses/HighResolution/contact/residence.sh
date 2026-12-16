#!/bin/bash
set -euo pipefail
test -n "$ORRA_JOB_FD"
src=$(cd "$(dirname "$0")" && pwd)
test ! -e "$1"
mkdir "$1"
xcrun clang++ -std=c++20 -arch arm64 -O2 -Wall -Wextra -Werror -ffp-contract=off -IOrraMetal/Compat -IAliceSlop/Source/AliceSlop -IOrraMetal "$src/Residence.cpp" -lz -o "$1/Residence"
"$1/Residence"
