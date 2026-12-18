#!/bin/bash
# Two fixed, simultaneous cameras. Replay the original frames at one fifth speed.
set -euo pipefail
cd "$(dirname "$0")/.."
blender=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
if [[ "${1:-}" != --encode ]]; then
    "$blender" -b Art/Nell-Rig.blend --python-exit-code 1 -P Art/nell_blink_take.py
fi
dir=AliceSlop/Saved/NellBlink
ffmpeg -v error -xerror -y -framerate 6 -start_number 27 -i "$dir/front%02d.png" \
    -framerate 6 -start_number 27 -i "$dir/side%02d.png" \
    -filter_complex '[0:v]pad=752:304:0:0:color=0x151414[a];[a][1:v]vstack,split[v][g];[g]scale=540:-2:flags=lanczos,split[x][y];[x]palettegen[p];[y][p]paletteuse=dither=bayer:bayer_scale=4[gif]' \
    -map '[v]' -c:v libx264 -pix_fmt yuv420p -crf 12 -movflags +faststart Previews/Nell-Blink.mp4 \
    -map '[gif]' -loop 0 Previews/Nell-Blink.gif
ffmpeg -loglevel error -y -i "$dir/front28.png" -i "$dir/front30.png" -i "$dir/front32.png" -i "$dir/front36.png" \
    -filter_complex '[0:v][1:v]hstack[top];[2:v][3:v]hstack[base];[top][base]vstack' \
    -frames:v 1 -update 1 Previews/Nell-Blink.png
