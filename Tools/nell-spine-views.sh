#!/bin/bash
# Two fixed orthographic views, synchronized to the eight-second dialogue.
set -euo pipefail
cd "$(dirname "$0")/.."
b=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
d=AliceSlop/Saved/NellRain
clip=Previews/Nell-Night-Spine.mp4
if [[ "${1:-}" != --encode ]]; then
    "$b" -b Art/Nell-Night.blend -t 5 --disable-autoexec --python-exit-code 1 -P Art/nell_spine_views.py
fi
for ((i=1; i<=192; i++)); do
    printf -v file '%s/axes%04d.png' "$d" "$i"
    [[ -s "$file" ]] || { echo "Missing $file" >&2; exit 1; }
done
ffmpeg -v error -xerror -y -framerate 24 -start_number 1 -i "$d/axes%04d.png" \
    -i Previews/Nell-Quiet.mp4 -map 0:v -map 1:a -t 8 -c:v libx264 -threads 4 -crf 12 \
    -preset fast -pix_fmt yuv420p -movflags +faststart -c:a copy "$clip"
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$clip")" = 192
ffmpeg -v error -xerror -threads 4 -i "$clip" -f null -
echo "$clip"
