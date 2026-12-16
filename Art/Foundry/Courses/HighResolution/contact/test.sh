#!/bin/bash
set -euo pipefail
test -n "$ORRA_JOB_FD"
src=$(cd "$(dirname "$0")" && pwd)
test ! -e "$1"
mkdir "$1"
xcrun clang++ -std=c++20 -arch arm64 -O2 -ffp-contract=off -Wall -Wextra -Werror -fobjc-arc -fmodules-cache-path="$1/Cache" -IOrraMetal/Compat -IOrraMetal -IAliceSlop/Source/AliceSlop -IAliceSlop/Shaders/Private "$src/Trial.mm" -lz -framework Foundation -framework Metal -o "$1/Facet"
"$1/Facet" "$src/Facet.h"
