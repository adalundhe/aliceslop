#!/bin/bash
# Temporary Workbench rendering of the Blender replay, beside the corresponding
# camera frames. Run alone after the course and replay bake have finished.
set -euo pipefail
cd "$(dirname "$0")/.."
blender=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
dir=AliceSlop/Saved/NellSpring
blend=Art/Nell-Muscles-Motion.blend
out=Previews/Nell-Yard-Muscles.mp4
if [[ ${1:-} == --starts ]]; then
    station=--starts
    shift
    frames=AliceSlop/Saved/NellReviewFrames/OrraJumpStarts
    dir=AliceSlop/Saved/NellSpringStarts
    offset=0
    log=AliceSlop/Saved/NellJumpStarts.log
    blend=Art/Nell-Muscles-Starts.blend
    out=Previews/Nell-Yard-Muscle-Starts.mp4
    python3 -B Tools/check-nell-jump-starts.py "$log" AliceSlop/Saved/NellSpringReview.log
    python3 -B Tools/check-nell-materials.py --starts
elif [[ ${1:-} == --dash ]]; then
    station=--dash
    shift
    frames=AliceSlop/Saved/NellReviewFrames/OrraDashJump
    dir=AliceSlop/Saved/NellSpringDash
    offset=0
    log=AliceSlop/Saved/NellDashJump.log
    blend=Art/Nell-Muscles-Dash.blend
    out=Previews/Nell-Yard-Muscle-Dash.mp4
    python3 -B Tools/check-nell-dash-jump.py "$log"
    python3 -B Tools/check-nell-materials.py --dash
    python3 -B Tools/check-nell-transitions.py "$log" --require-hands --frames 480
elif [[ ${1:-} == --station ]]; then
    station=--station
    shift
    frames=AliceSlop/Saved/NellReviewFrames/OrraYardCourse
    offset=0
    log=AliceSlop/Saved/NellSpringReview.log
    grep -Fq 'YARD_REVIEW_STATION 9 480' "$log"
    python3 -B Tools/check-nell-jump.py "$log"
    python3 -B Tools/check-nell-materials.py --spring
else
    station=
    frames=AliceSlop/Saved/OrraYardCourse
    offset=2880
    python3 -B Tools/check-nell-course.py
fi
if (( $# > 1 )) || [[ -n ${1:-} && ${1:-} != --encode && ${1:-} != --check ]]; then
    echo "Usage: $0 [--starts | --dash | --station] [--encode | --check]" >&2
    exit 2
fi
mkdir -p "$dir"
if [[ ${1:-} != --encode ]]; then
    "$blender" -t 1 -b "$blend" --python-exit-code 1 \
        -P Art/nell_spring_study.py -- "$PWD/$dir" "$station" "${1:-}"
fi
if [[ ${1:-} == --check ]]; then exit 0; fi
if [[ $station == --dash ]]; then
    # An encode-only pass must not pair a previous bake with a newer take.
    for ((frame=0; frame<480; frame++)); do
        printf -v pose '%s/study-%04d.png' "$dir" "$((frame+1))"
        printf -v camera '%s/take%04d.png' "$frames" "$frame"
        if [[ ! $pose -nt $log || ! -f $frames/.capturebegin || ! $camera -nt $frames/.capturebegin ]]; then
            echo "Missing or stale dash review frame $frame" >&2
            exit 1
        fi
    done
fi
tmp=${out%.mp4}.encoding.$$.mp4
trap 'rm -f "$tmp"' EXIT
ffmpeg -v error -nostdin -xerror -y \
    -framerate 60 -start_number "$((offset+1))" -i "$dir/study-%04d.png" \
    -framerate 60 -start_number "$offset" -i "$frames/take%04d.png" \
    -ss "$((offset/60))" -f f32le -ar 48000 -ac 2 -i "$frames/mix.f32" \
    -filter_complex "[1:v]crop=1080:1260:705:88[yard];[0:v][yard]hstack=shortest=1[study]" \
    -map '[study]' -map 2:a -t 8 -c:v libx264 -crf 10 -preset fast -pix_fmt yuv420p \
    -af "alimiter=limit=0.94:level=false:latency=1,afade=t=in:d=0.04,afade=t=out:st=7.85:d=0.15" \
    -c:a aac -b:a 224k -movflags +faststart "$tmp"
ffmpeg -v error -nostdin -xerror -i "$tmp" -f null -
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=width,height,r_frame_rate,nb_frames -of csv=p=0 "$tmp")" = "2160,1260,60/1,480"
mkdir -p Previews/Reviews/Previous
if [[ -f $out ]]; then cp -p "$out" Previews/Reviews/Previous/; fi
mv -f "$tmp" "$out"
echo "Published $out"
