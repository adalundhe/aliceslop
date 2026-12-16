#!/bin/bash
# Run from the project root using Tools/serial-unreal.py.
set -euo pipefail
: "${ORRA_JOB_FD:?Use Tools/serial-unreal.py for the complete Maya check}"
ma="${MAYAPY:-/Applications/Autodesk/maya2027/Maya.app/Contents/bin/mayapy}"
test -x "$ma"
mkdir -p Saved/OrraMetal
tmp=$(mktemp -d "$PWD/Saved/OrraMetal/Relief.XXXXXX")
echo "Review folder $tmp"
export MAYA_APP_DIR="$tmp/preferences"
mkdir "$MAYA_APP_DIR" "$tmp/source"
r=Art/Foundry
cp -cp "$r/Relief/"*.{mb,ma,py,json,usdc} "$r"/{assay,casting}.py OrraMetal/Resources/{Outfall,StreetGrate,SluiceMetal}.json "$tmp/source/"
"$ma" -B "$tmp/source/check_source.py" "$tmp/source" "$tmp/read" "$r/Fittings.orra" OrraMetal/Resources/Fittings.json
grep -Fxq "Relief, Twinbank and Collector matched." "$tmp/read/verified"
cmp "$r/Fittings.orra" "$tmp/read/Fittings.orra"
cmp OrraMetal/Resources/Fittings.json "$tmp/read/Fittings.json"
cmp "$r/Fittings.orra" "$tmp/read/collector/Fittings.orra"
cmp OrraMetal/Resources/Fittings.json "$tmp/read/collector/Fittings.json"
for k in Fittings Outfall StreetGrate SluiceMetal;do python3 -B OrraMetal/Resources/compile.py --check "$k";done
echo "Survey verified against the loaded library."


