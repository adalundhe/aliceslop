#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
blender=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
if [[ "${1:-}" != --encode ]]; then
    "$blender" -b Art/Nell-Rig.blend --python-exit-code 1 -P Art/nell_inquest.py
fi
ffmpeg -v error -xerror -y -framerate 24 -start_number 1 -i AliceSlop/Saved/NellInquest/take%04d.png \
    -i Art/Foley/Nell-Inquest.wav -t 8 -c:v libx264 -pix_fmt yuv420p -crf 12 -preset fast \
    -movflags +faststart -c:a aac -b:a 224k Previews/Nell-Inquest.mp4
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 Previews/Nell-Inquest.mp4)" = 192
ffmpeg -v error -xerror -y -i Previews/Nell-Inquest.mp4 \
    -vf 'fps=12,scale=480:300:flags=lanczos,split[a][b];[a]palettegen=max_colors=246[p];[b][p]paletteuse=dither=bayer:bayer_scale=3' \
    -loop 0 Previews/Nell-Inquest.gif
