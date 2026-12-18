#!/bin/bash
# Left is the original Blender capture. Right is the closest 60 Hz Yard frame.
# The source cameras are calibrated. No exposure or spatial alignment filters.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ ${1:-} == listening || ${1:-} == strands || ${1:-} == hands ]]; then
    if [[ $# != 1 ]]; then
        echo 'Dry comparisons require original PNG sequences. Movie overrides are disabled.' >&2
        exit 2
    fi
    exec bash Tools/nell-plates.sh "$1"
fi
case "${1:-}" in
  previous) ref=Window-Previous yard=Performance frames=60 start=108 ;;
  window) ref=Window yard=Performance frames=60 start=108 ;;
  *) echo 'Specify listening, hands, strands, previous or window' >&2; exit 2 ;;
esac
input=Previews/Nell-Night-$ref.mp4
sourceclip=${2:-Previews/Nell-Yard-$yard.mp4}
output=${3:-Previews/Nell-$ref-Comparison.mp4}
case "${output##*/}" in
    Nell-Listening-Comparison.mp4|Nell-Glove-Comparison.mp4|Nell-Strands-Comparison.mp4|Nell-Dry-*.mp4)
        echo 'The wet Window fixture cannot replace dry comparisons or references.' >&2
        exit 2 ;;
esac
# Validate the complete decode before replacing a movie open for review.
partial="${output%.mp4}.partial.$$.mp4"
size=$(ffprobe -v error -select_streams v:0 -show_entries stream=width,height -of csv=p=0 "$input" | tr ',' ':')
ffmpeg -v error -xerror -y -i "$input" -i "$sourceclip" \
 -filter_complex "[0:v]setsar=1,setpts=PTS-STARTPTS[a];[1:v]select='gte(n,$start)*(eq(mod(n,5),0)+eq(mod(n,5),3))',setpts=N/(24*TB),scale=$size:flags=lanczos,setsar=1[b];[a][b]hstack=inputs=2:shortest=1[v]" \
 -map "[v]" -frames:v "$frames" -r 24 -c:v libx264 -crf 9 -pix_fmt yuv420p -movflags +faststart "$partial"
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$partial")" = "$frames"
ffmpeg -nostdin -xerror -v error -i "$partial" -f null -
if [[ -f "$output" ]]; then
    archive="$(dirname "$output")/Reviews/Previous"
    mkdir -p "$archive"
    cp -p "$output" "$archive/"
fi
mv -f "$partial" "$output"
printf 'Published %s (%d pairs)\n' "$output" "$frames"
