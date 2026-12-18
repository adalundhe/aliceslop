#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
blender=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
if [[ "${1:-}" != --encode ]]; then
    python3 Tools/nell-inquest-audio.py --admission
    "$blender" -b Art/Nell-Inquest.blend --python-exit-code 1 -P Art/nell_live.py
    "$blender" -b Art/Nell-Live.blend --python-exit-code 1 -P Art/nell_admission.py
fi
ffmpeg -v error -xerror -y -framerate 24 -start_number 1 -i AliceSlop/Saved/NellAdmission/shot%04d.png \
    -i Art/Foley/Nell-Admission.wav -t 8 -c:v libx264 -pix_fmt yuv420p -crf 12 -preset fast \
    -movflags +faststart -c:a aac -b:a 224k Previews/Nell-Admission.mp4
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 Previews/Nell-Admission.mp4)" = 192
cp AliceSlop/Saved/NellAdmission/shot0047.png Previews/Nell-Admission.png
# Keep the entire eye line and both temples in view. One render per output frame.
ffmpeg -v error -xerror -y -framerate 12 -start_number 1 -i AliceSlop/Saved/NellAdmission/shot%04d.png \
    -frames:v 192 -vf 'crop=576:270:176:152' -an -c:v libx264 -pix_fmt yuv420p -crf 10 \
    -preset fast -movflags +faststart Previews/Nell-Eyeline.mp4
ffmpeg -v error -xerror -y -i Previews/Nell-Inquest.mp4 -i Previews/Nell-Admission.mp4 \
    -filter_complex '[0:v]scale=832:520,setsar=1,pad=838:520:0:0:color=0x161312[a];[1:v]scale=832:520:flags=lanczos,setsar=1[b];[a][b]hstack=shortest=1[v]' \
    -map '[v]' -map 1:a -c:v libx264 -pix_fmt yuv420p -crf 12 -preset fast -movflags +faststart -c:a copy Previews/Nell-Admission-Comparison.mp4
