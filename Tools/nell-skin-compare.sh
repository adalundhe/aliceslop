#!/bin/bash
# Preserve the fixed baseline. Only the right-hand image follows the current export.
set -euo pipefail
cd "$(dirname "$0")/../Previews"
p=Nell-Night-Window
probe() {
    ffprobe -v error -select_streams v:0 -show_entries stream=width,height,r_frame_rate,nb_frames -of csv=p=0 "$1"
}
[[ $(probe "$p-Previous.mp4") == 912,856,24/1,60 ]]
[[ $(probe "$p.mp4") == 1368,1284,24/1,60 ]]
# Both stills came from the same 1600 x 1496 camera. Keep the original pixels.
ffmpeg -v error -xerror -y -i "$p-Previous.png" -i "$p.png" \
    -filter_complex '[0:v]crop=780:972:360:136[a];[1:v]crop=780:972:360:136[b];[a][b]xstack=inputs=2:layout=0_0|786_0:fill=0x191b20' \
    -frames:v 1 -update 1 Nell-Night-Skin.png
# Both movies start at frame 140. Only enlarge the previous, lower-res crop.
ffmpeg -v error -xerror -y -i "$p-Previous.mp4" -i "$p.mp4" \
    -filter_complex '[0:v]crop=536:640:176:48,scale=804:960:flags=lanczos[a];[1:v]crop=804:960:264:72[b];[a][b]xstack=inputs=2:layout=0_0|810_0:fill=0x191b20' \
    -frames:v 60 -an -c:v libx264 -crf 9 -preset fast -pix_fmt yuv420p -movflags +faststart Nell-Night-Skin.mp4
[[ $(probe Nell-Night-Skin.mp4) == 1614,960,24/1,60 ]]
