#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
b=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
d=AliceSlop/Saved/NellArc
if [[ "${1:-}" != --encode ]]; then
    for take in Detail Arc; do
        "$b" -b "Art/Nell-$take.blend" --disable-autoexec --python-exit-code 1 -P Art/nell_grid.py -- --profile
    done
fi
ffmpeg -v error -xerror -y -framerate 24 -start_number 1 -i "$d/before%04d.png" -framerate 24 -start_number 1 -i "$d/after%04d.png" -i Previews/Nell-Detail.mp4 \
    -filter_complex '[0:v]pad=546:616:0:0:color=0x111317[a];[a][1:v]hstack=shortest=1[v]' -map '[v]' -map 2:a -t 8 -c:v libx264 -pix_fmt yuv420p -crf 12 -preset fast -movflags +faststart -c:a copy Previews/Nell-Arc-Profile.mp4
