#!/bin/bash
# Run from the checkout with python3 Tools/serial-unreal.py bash Art/Foundry/Riverworks/verify.sh.
# All Maya output, user preferences and executables land in a fresh inspection directory.
set -euo pipefail
: "${ORRA_JOB_FD:?Use Tools/serial-unreal.py for the complete Maya check}"
o=OrraMetal
r=Art/Foundry/Riverworks
p=$o/Environment
stock=$o/Resources/DriftStock.json
maya="${MAYAPY:-/Applications/Autodesk/maya2027/Maya.app/Contents/bin/mayapy}"
test -x "$maya" || { echo "Maya 2027 mayapy required at $maya" >&2; exit 1; }
mkdir -p Saved/OrraMetal
audit=$(mktemp -d "$PWD/Saved/OrraMetal/Tissue.XXXXXX")
echo "Working in $audit"
export MAYA_APP_DIR="$audit/Maya"
mkdir "$MAYA_APP_DIR"
cp -p "$r"/{Tissue.mb,measure.json} "$audit/"
python3 -B "$o/Resources/compile.py" --check DriftStock
python3 -B "$r/binding.py" "$stock" "$audit/reordered.json" "$r/measure.json"
if ! "$maya" -B "$PWD/$r/publish.py" "$audit" "$audit/reordered.json" >"$audit/import.log" 2>&1; then
    tail -30 "$audit/import.log"
    exit 1
fi
grep -E '^Maya reload|^Cooked linked|WARNING' "$audit/import.log" || true
cmp "$r/Lamina.orra" "$audit/Lamina.orra"
cmp "$r/Closed.json" "$audit/Closed.json"
python3 -B "$r/dry_profile.py" "$audit/reordered.json" "$audit/measure.json" "$audit/stock.json"
cmp "$stock" "$audit/stock.json"
flags=(-std=c++20 -O2 -Wall -Wextra -Werror -IOrraMetal/Compat -IAliceSlop/Source/AliceSlop -IOrraMetal)
xcrun clang++ "${flags[@]}" "$r/Sections.cpp" -lz -o "$audit/Sections"
"$audit/Sections" "$audit/Lamina.orra" >"$audit/Immersion.inl"
cmp "$p/Immersion.inl" "$audit/Immersion.inl"
for test in LaminaTest ImmersionTest; do
    xcrun clang++ "${flags[@]}" "$o/tests/$test.cpp" -lz -o "$audit/$test"
    "$audit/$test" "$audit/Lamina.orra"
done
shasum -a 256 "$r/Lamina.orra" "$stock" "$p/Immersion.inl"
echo "Reopened Maya shapes and graphs agree with the native stock and displacement tables."
