#!/bin/bash
# Close inspection stays at render resolution. Both analysis passes are 24 fps.
set -euo pipefail
cd "$(dirname "$0")/.."
b=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
d=AliceSlop/Saved/NellArc
if [[ "${1:-}" != --encode && "${1:-}" != --plate ]]; then
    for take in Detail Arc; do
        "$b" -b "Art/Nell-$take.blend" --disable-autoexec --python-exit-code 1 -P Art/nell_arc_study.py
    done
    "$b" -b Art/Nell-Arc.blend --disable-autoexec --python-exit-code 1 -P Art/nell_arc_portrait.py
    for study in wide strain; do
        "$b" -b Art/Nell-Arc.blend --disable-autoexec --python-exit-code 1 -P Art/nell_grid.py -- "--$study"
    done
fi
cp "$d/revised107.png" Previews/Nell-Arc.png
ffmpeg -v error -xerror -y -i "$d/original107.png" -i "$d/revised107.png" \
    -i "$d/original41.png" -i "$d/revised41.png" -i "$d/original110.png" -i "$d/revised110.png" \
    -filter_complex '[0]crop=608:330:66:165[a];[1]crop=608:330:66:165[b];[2]crop=608:264:96:485[c];[3]crop=608:264:96:485[d];[4]crop=608:264:62:490[e];[5]crop=608:264:62:490[f];[a][b]hstack[r1];[c][d]hstack[r2];[e][f]hstack[r3];[r1][r2][r3]vstack=inputs=3' -frames:v 1 -update 1 Previews/Nell-Arc-Comparison.png
if [[ "${1:-}" == --plate ]]; then exit 0; fi
ffmpeg -v error -xerror -y -framerate 24 -start_number 1 -i "$d/support%04d.png" -framerate 24 -start_number 1 -i "$d/strain%04d.png" -i Previews/Nell-Detail.mp4 \
    -filter_complex '[0:v]crop=680:648:0:32,pad=686:648:0:0:color=0x111317[a];[1:v]scale=648:648:flags=lanczos[b];[a][b]hstack=shortest=1[v]' \
    -map '[v]' -map 2:a -t 8 -c:v libx264 -pix_fmt yuv420p -crf 12 -preset fast -movflags +faststart -c:a copy Previews/Nell-Arc-Motion.mp4
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 Previews/Nell-Arc-Motion.mp4)" = 192
