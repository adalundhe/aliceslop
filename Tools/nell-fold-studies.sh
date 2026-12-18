#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
b=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
if [[ "${1:-}" != --encode ]]; then
  for take in Admission Detail; do
    "$b" -b "Art/Nell-$take.blend" --disable-autoexec --python-exit-code 1 -P Art/nell_fold_studies.py
  done
fi
d=AliceSlop/Saved/NellDetail
cp "$d/revised107.png" Previews/Nell-Detail.png
ffmpeg -v error -xerror -y -i "$d/original107.png" -i "$d/revised107.png" \
    -i "$d/original77.png" -i "$d/revised77.png" -i "$d/original41.png" -i "$d/revised41.png" \
    -i "$d/original156.png" -i "$d/revised156.png" \
    -filter_complex '[0][1]hstack[a];[2][3]hstack[b];[4][5]hstack[c];[6][7]hstack[d];[a][b][c][d]vstack=inputs=4' -frames:v 1 -update 1 Previews/Nell-Folds.png
ffmpeg -v error -xerror -y -i "$d/original107.png" -i "$d/revised107.png" \
    -i "$d/original77.png" -i "$d/revised77.png" -i "$d/original41.png" -i "$d/revised41.png" \
    -filter_complex '[0]crop=592:266:94:80[a];[1]crop=592:266:94:80[b];[2]crop=592:266:42:142[c];[3]crop=592:266:42:142[d];[4]crop=592:266:120:364[e];[5]crop=592:266:120:364[f];[a][b]hstack[r1];[c][d]hstack[r2];[e][f]hstack[r3];[r1][r2][r3]vstack=inputs=3' -frames:v 1 -update 1 Previews/Nell-Detail-Comparison.png
