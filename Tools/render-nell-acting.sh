#!/bin/bash
# One camera on the combined Blender rig, every frame of the eight second take.
set -euo pipefail
cd "$(dirname "$0")/.."
blender=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
if [[ "${1:-}" != --encode ]]; then
    "$blender" -b Art/Nell-Rig.blend --python-exit-code 1 -P Art/nell_acting_take.py
fi
ffmpeg -v error -xerror -y -framerate 30 -start_number 1 -i AliceSlop/Saved/NellActing/take%04d.png \
    -vf 'setsar=1' -frames:v 240 -c:v libx264 -pix_fmt yuv420p -crf 13 -preset fast -an -movflags +faststart Previews/Nell-Acting.mp4
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 Previews/Nell-Acting.mp4)" = 240
ffmpeg -v error -xerror -y -i Previews/Nell-Acting.mp4 \
    -vf 'fps=15,scale=360:420:flags=lanczos,split[a][b];[a]palettegen=max_colors=244[p];[b][p]paletteuse=dither=bayer:bayer_scale=3' \
    -loop 0 Previews/Nell-Acting.gif
