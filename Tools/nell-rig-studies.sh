#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
blender=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
if [[ "${1:-}" != --encode ]]; then
    "$blender" -b Art/Nell-Inquest.blend --python-exit-code 1 -P Art/nell_oval_study.py
    "$blender" -b Art/Nell-Live.blend --python-exit-code 1 -P Art/nell_pose_sheet.py
fi
out=AliceSlop/Saved/NellOval
ffmpeg -v error -xerror -y -i "$out/Front0.png" -i "$out/Oblique0.png" -i "$out/Side0.png" \
    -i "$out/Front1.png" -i "$out/Oblique1.png" -i "$out/Side1.png" \
    -filter_complex '[0][1][2]hstack=inputs=3[a];[3][4][5]hstack=inputs=3[b];[a][b]vstack' -frames:v 1 -update 1 Previews/Nell-Oval.png
out=AliceSlop/Saved/NellLive
for study in Pose Focus; do
    ffmpeg -v error -xerror -y -i "$out/${study}0.png" -i "$out/${study}1.png" -i "$out/${study}2.png" \
        -filter_complex hstack=inputs=3 -frames:v 1 -update 1 "Previews/Nell-Control-$study.png"
done
