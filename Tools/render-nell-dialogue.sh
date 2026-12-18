#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
blender=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
if [[ "${1:-}" != --encode ]]; then
    "$blender" -b Art/Nell-Rig.blend --python-exit-code 1 -P Art/nell_dialogue.py
fi
ffmpeg -v error -xerror -y -framerate 30 -start_number 1 -i AliceSlop/Saved/NellDialogueRigid/line%04d.png \
    -i Art/Anatomy/Nell-Guide.wav -frames:v 132 -c:v libx264 -pix_fmt yuv420p -crf 12 -preset fast \
    -movflags +faststart -c:a aac -b:a 128k Previews/Nell-Dialogue.mp4
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 Previews/Nell-Dialogue.mp4)" = 132
ffmpeg -v error -xerror -y -i Previews/Nell-Dialogue.mp4 \
    -vf 'fps=15,scale=360:410:flags=lanczos,split[a][b];[a]palettegen=max_colors=244[p];[b][p]paletteuse=dither=bayer:bayer_scale=3' \
    -loop 0 Previews/Nell-Dialogue.gif
ffmpeg -v error -xerror -y -i Previews/Nell-Dialogue.mp4 -an \
    -vf 'crop=452:420:54:92,select=eq(n\,20)+eq(n\,34)+eq(n\,39)+eq(n\,67)+eq(n\,79)+eq(n\,102),tile=3x2' \
    -frames:v 1 -update 1 Previews/Nell-Dialogue.png
previous=Previews/Previous/First-Dialogue/Nell-Dialogue.mp4
if [[ -s "$previous" ]]; then
    # Same audio guide, 30 fps scene, focal length, pose and framing.
    # At half speed each original frame is shown once, with no blending.
    ffmpeg -loglevel error -xerror -y -i "$previous" -i Previews/Nell-Dialogue.mp4 \
        -filter_complex '[0:v]crop=320:182:116:300,pad=324:182:0:0:color=0x110e0e[a];[1:v]crop=320:182:116:300[b];[a][b]hstack=shortest=1,scale=1288:364:flags=lanczos,setsar=1,setpts=2*(PTS-STARTPTS)[c]' \
        -map '[c]' -an -r 15 -c:v libx264 -pix_fmt yuv420p -crf 11 -preset fast -movflags +faststart Previews/Nell-Teeth.mp4
    ffmpeg -loglevel error -xerror -y -i Previews/Nell-Teeth.mp4 \
        -vf 'select=eq(n\,20)+eq(n\,39)+eq(n\,67),tile=1x3' -frames:v 1 -update 1 Previews/Nell-Teeth.png
fi
