#!/bin/bash
# Use the explicit summary because a successful editor shutdown can return 0
# even when a simulation assertion failed.
set -eu
cd "$(dirname "$0")/.."
# Catch even unreachable copies of the old meter and fixed city dodge.
# Runtime tests below also check the movement costs and the effects on force.
if grep -nEi '(^|[^a-z0-9_])(stamina|cityslip|breathtime)([^a-z0-9_]|$)|Dash[[:space:]]*/[[:space:]]*0?\.26f' \
    AliceSlop/Source/AliceSlop/Orra*.{cpp,h,inl}; then
  echo "Retired exertion or evasion code found in the game module." >&2
  exit 1
fi
export ORRA_LOG=OrraTests
./"Play Saint Orra.command" -OrraTest -nullrhi -NoSound -unattended
log="AliceSlop/Saved/$ORRA_LOG.log"
grep 'ORRA TEST\|ORRA FIGHT\|ORRA ROUTE' "$log"
grep -Eq 'ORRA TEST RESULT [1-9][0-9]* passed, 0 failed' "$log"
