#!/bin/bash
# Build only the Maya plug-in for asset authors using the game's own cook graph.
set -euo pipefail
: "${ORRA_JOB_FD:?Run with Tools/orra lock}"
cd "${1:-$PWD}"
work=Saved/OrraMetal/Materials
dst=${2:-$work/Foundry/Tools}
make -f OrraMetal/Makefile -f OrraMetal/Game/Materials/Build/Cook.mk Saved/OrraMetal/OrraFoundry
Saved/OrraMetal/OrraFoundry "$work" foundry:press
src="$work/Foundry/Tools/orraPrint.bundle"
mkdir -p "$dst"
if [[ ! "$src" -ef "$dst/orraPrint.bundle" ]]; then
    cp "$src" "$dst/orraPrint.bundle"
    cmp "$src" "$dst/orraPrint.bundle"
fi
printf '%s\n' "$dst/orraPrint.bundle"
