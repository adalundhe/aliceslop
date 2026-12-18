#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
b=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
d=AliceSlop/Saved/NellTilt
if [[ "${1:-}" != --encode ]]; then
    "$b" -b Art/Nell-Tilt.blend --disable-autoexec --python-exit-code 1 -P Art/nell_tilt_portrait.py
    "$b" -b Art/Nell-Tilt.blend --disable-autoexec --python-exit-code 1 -P Art/nell_grid.py -- --wide
    "$b" -b Art/Nell-Tilt.blend --disable-autoexec --python-exit-code 1 -P Art/nell_tilt_trace.py
    if [[ ! -f AliceSlop/Saved/NellQuiet/support0192.png ]]; then
        "$b" -b Art/Nell-Quiet.blend --disable-autoexec --python-exit-code 1 -P Art/nell_grid.py -- --wide
    fi
fi
ffmpeg -v error -xerror -y -framerate 24 -start_number 1 -i AliceSlop/Saved/NellQuiet/support%04d.png \
    -framerate 24 -start_number 1 -i "$d/support%04d.png" -framerate 24 -start_number 1 -i "$d/axis%04d.png" -i Previews/Nell-Quiet.mp4 \
    -filter_complex '[0:v]crop=560:728:60:32,pad=566:728:0:0:color=0x111317[a];[1:v]split=2[now][structure];[now]crop=560:728:60:32,pad=566:728:0:0:color=0x111317[b];[structure]lutrgb=r=val*0.52:g=val*0.56:b=val*0.61[under];[under][2]overlay=format=auto:shortest=1,crop=560:728:60:32[c];[a][b][c]hstack=inputs=3:shortest=1[v]' \
    -map '[v]' -map 3:a -t 8 -c:v libx264 -pix_fmt yuv420p -crf 12 -preset fast -movflags +faststart -c:a copy Previews/Nell-Tilt-Motion.mp4
cp "$d/shot0052.png" Previews/Nell-Tilt.png

