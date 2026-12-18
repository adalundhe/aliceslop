#!/bin/bash
# Check the saved authoring libraries before any GPU test. No Blender file is saved.
set -euo pipefail
cd "$(dirname "$0")/.."
blender=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
"$blender" -t 1 -b --factory-startup --python-exit-code 1 -P Art/nell_dermis.py -- --verify-freckles
"$blender" -t 1 -b Art/Nell-Eye-Optics.blend --python-exit-code 1 -P Tools/check-nell-eye-optics.py
"$blender" -t 1 -b Art/Nell-Skin-Optics.blend --python-exit-code 1 -P Tools/check-nell-skin-optics.py
"$blender" -t 1 -b Art/Nell-Loom-Optics.blend --python-exit-code 1 -P Art/nell_loom.py -- --check
"$blender" -t 1 -b Art/Nell-Night-Listening.blend --disable-autoexec --python-exit-code 1 -P Art/nell_fibre_optics.py -P Art/nell_weave.py -- --check
"$blender" -t 1 -b --factory-startup --python-exit-code 1 -P Tools/check-nell-metal.py -- --cycles-device METAL
for file in Art/Nell-Night.blend Art/Nell-Night-*.blend; do
    "$blender" -t 1 -b "$file" --python-exit-code 1 --python-expr '
import sys, bpy
from pathlib import Path
sys.path.insert(0, str(Path.cwd()/"Art"))
from nell_metal import metal
metal(bpy.context.scene)
print("NELL_NIGHT_NATIVE", Path(bpy.data.filepath).name, len(bpy.data.materials), "materials")
'
done
