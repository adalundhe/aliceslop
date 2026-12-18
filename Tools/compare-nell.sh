#!/bin/bash
# Historical 30 Hz comparisons only. Keep them out of the live review set.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Previews/Reviews/Historical
earlier=${1:-Previews/Previous/Nell-Timing/Nell.mp4}
revised=${2:-Previews/Nell.mp4}
output=${3:-Previews/Reviews/Historical/Nell-Idle-Comparison.mp4}
width=1920
crop='crop=1080:1200:420:0'
if [[ "${1:-}" == --walk ]]; then
    earlier=Previews/Previous/Nell-Timing/Nell-Walk.mp4
    revised=Previews/Nell-Walk.mp4
    output=Previews/Reviews/Historical/Nell-Walk-Comparison.mp4
    width=1600
    crop='crop=1440:1200:80:0,scale=1080:900:flags=lanczos'
fi
for clip in "$earlier" "$revised"; do
    dimensions=$(ffprobe -v error -select_streams v:0 \
        -show_entries stream=width,height,r_frame_rate -of csv=p=0 "$clip")
    test "$dimensions" = "$width,1200,30/1" || { echo "Unexpected camera format in $clip" >&2; exit 1; }
done
# Identical central crops. Preserve the original timing without interpolation.
ffmpeg -v error -xerror -y -i "$earlier" -i "$revised" -filter_complex \
    "[0:v]${crop},pad=1086:ih:0:0:color=0x221e1e[left];[1:v]${crop}[right];[left][right]hstack=inputs=2:shortest=1[comparison]" \
    -map '[comparison]' -map 1:a:0 -t 8 -c:v libx264 -pix_fmt yuv420p -crf 15 -preset fast \
    -c:a aac -b:a 192k -af 'afade=t=out:st=7.7:d=0.3' -movflags +faststart "$output"
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$output")" = 240
if [[ "${1:-}" == --walk ]]; then
    ffmpeg -v error -xerror -y -i "$output" \
        -vf 'fps=15,scale=864:-2:flags=lanczos,split[a][b];[a]palettegen=max_colors=200:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=3:diff_mode=rectangle' \
        -loop 0 Previews/Reviews/Historical/Nell-Walk-Comparison.gif
fi
