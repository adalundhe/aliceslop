#!/bin/bash
# Hold the body and camera fixed while varying only the named shape or facial pose.
set -euo pipefail
cd "$(dirname "$0")/.."
blender=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
if [[ "${1:-}" != --encode ]]; then
    "$blender" -b Art/Nell-Rig.blend --python-exit-code 1 -P Art/nell_inspect.py
fi
frames=AliceSlop/Saved/NellInspect
cp "$frames/Profile.png" Previews/Nell-Jaw-Profile.png
cp "$frames/ThreeQuarter.png" Previews/Nell-Mandible.png
ffmpeg -loglevel error -y -i "$frames/Before.png" -i "$frames/After.png" \
    -filter_complex hstack -frames:v 1 -update 1 Previews/Nell-Jaw.png
ffmpeg -loglevel error -y -i "$frames/Face1.png" -i "$frames/Face60.png" -i "$frames/Face99.png" \
    -filter_complex hstack=inputs=3 -frames:v 1 -update 1 Previews/Nell-Expressions.png
ffmpeg -loglevel error -y -i "$frames/Profile.png" -i "$frames/Parted.png" \
    -filter_complex hstack -frames:v 1 -update 1 Previews/Nell-Profile-Breath.png
earlier=Previews/Previous/Nell-Timing/Nell-Expression.mp4
if [[ -s "$earlier" && -s Previews/Nell-Expression.mp4 ]]; then
    ffmpeg -loglevel error -xerror -y -i "$earlier" -i Previews/Nell-Expression.mp4 \
        -filter_complex '[0:v]crop=730:438:432:528,pad=736:438:0:0:color=0x171513[a];[1:v]crop=730:438:432:528[b];[a][b]hstack=shortest=1[c]' \
        -map '[c]' -an -c:v libx264 -pix_fmt yuv420p -crf 12 -preset fast -movflags +faststart Previews/Nell-Lip-Comparison.mp4
fi
ffmpeg -loglevel error -y -i "$frames/Frontal.png" -i "$frames/ThreeQuarter.png" -i "$frames/After.png" \
    -filter_complex hstack=inputs=3 -frames:v 1 -update 1 Previews/Nell-Jaw-Views.png
if [[ -s Previews/Previous/Nell-Jaw/Nell-Jaw-Profile.png ]]; then
    ffmpeg -loglevel error -y -i Previews/Previous/Nell-Jaw/Nell-Jaw-Profile.png -i "$frames/Profile.png" \
        -filter_complex '[0:v]crop=560:380:16:416[a];[1:v]crop=560:380:16:416[b];[a][b]hstack' \
        -frames:v 1 -update 1 Previews/Nell-Throat.png
fi
