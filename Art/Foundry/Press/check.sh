#!/bin/bash
# Optional arguments are unmodified PNT2 plates to verify against their actual owner.
set -euo pipefail
: "${ORRA_JOB_FD:?Run with Tools/orra lock}"
work=Saved/OrraMetal/Materials
make -f OrraMetal/Makefile -f OrraMetal/Game/Materials/Build/Cook.mk FOUNDRY_OUT="$work" foundry-check
if (( $# )); then
    Saved/OrraMetal/StockChartTest "$work/Foundry/Collection.stk" "$@"
fi
