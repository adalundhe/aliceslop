#!/bin/bash
# Same course input and render settings as the full run, isolated gap jumps.
set -euo pipefail
cd "$(dirname "$0")/.."
frames=AliceSlop/Saved/NellReviewFrames/OrraYardCourse
export ORRA_LOG=NellSpringReview
station=9
extra=()
out=Previews/Reviews/Nell-Yard-Spring.mp4
public=Previews/Nell-Yard-Jumps.mp4
if [[ ${1:-} == --starts ]]; then
    shift
    station=5
    extra=(-YardJumpStarts)
    export ORRA_LOG=NellJumpStarts
    frames=AliceSlop/Saved/NellReviewFrames/OrraJumpStarts
    out=Previews/Reviews/Nell-Yard-Starts.mp4
    public=Previews/Nell-Yard-Jump-Starts.mp4
elif [[ ${1:-} == --dash ]]; then
    shift
    extra=(-YardDashJump)
    export ORRA_LOG=NellDashJump
    frames=AliceSlop/Saved/NellReviewFrames/OrraDashJump
    out=Previews/Reviews/Nell-Yard-Dash.mp4
    public=Previews/Nell-Yard-Dash-Jump.mp4
fi
if (( $# > 1 )) || [[ -n ${1:-} && ${1:-} != --encode ]]; then
    echo "Usage: $0 [--starts | --dash] [--encode]" >&2
    exit 2
fi
export ORRA_WIDTH=2560 ORRA_HEIGHT=1440 ORRA_SCALE=150
export ORRA_AA=2 ORRA_SHARPEN=0
export ORRA_SHADOW_PAGES=16384 ORRA_LOCAL_RAYS=16
log=AliceSlop/Saved/$ORRA_LOG.log
if [[ ${1:-} != --encode ]]; then
    mkdir -p "$frames"
    touch "$frames/.capturebegin"
    ./"Play Nell Yard.command" -YardFilm -YardCourse -YardReview "-YardReviewStation=$station" ${extra[@]+"${extra[@]}"} \
        -NoSound -unattended -RenderOffscreen -ExecCmds="t.MaxFPS 0,r.VSync 0"
fi
grep -Fq "YARD_REVIEW_STATION $station 480" "$log"
for ((frame=0; frame<480; frame++)); do
    printf -v png '%s/take%04d.png' "$frames" "$frame"
    test -f "$frames/.capturebegin" && test "$png" -nt "$frames/.capturebegin" || exit 1
done
test "$(wc -c < "$frames/mix.f32" | tr -d ' ')" = 3072000
if [[ $ORRA_LOG == NellDashJump ]]; then
    python3 -B Tools/check-nell-dash-jump.py "$log"
    python3 -B Tools/check-nell-materials.py --dash
elif [[ $station == 9 ]]; then
    python3 -B Tools/check-nell-trunk.py "$log"
    python3 -B Tools/check-nell-jump.py "$log"
    python3 -B Tools/check-nell-materials.py --spring
else
    python3 -B Tools/check-nell-jump-starts.py "$log" AliceSlop/Saved/NellSpringReview.log
    python3 -B Tools/check-nell-materials.py --starts
fi
python3 -B Tools/check-nell-transitions.py "$log" --require-hands --frames 480
tmp=${out%.mp4}.encoding.$$.mp4
mkdir -p Previews/Reviews/Previous
copy=${public%.mp4}.encoding.$$.mp4
trap 'rm -f "$tmp" "$copy"' EXIT
ffmpeg -y -nostdin -v error -xerror -framerate 60 -start_number 0 -i "$frames/take%04d.png" \
    -f f32le -ar 48000 -ac 2 -i "$frames/mix.f32" -map 0:v -map 1:a \
    -c:v libx264 -crf 10 -preset fast -pix_fmt yuv420p \
    -af 'alimiter=limit=0.94:level=false:latency=1,afade=t=out:st=7.80:d=0.20' \
    -c:a aac -b:a 224k -movflags +faststart -t 8 "$tmp"
ffmpeg -nostdin -v error -xerror -i "$tmp" -map 0:v:0 -map 0:a:0 -f null -
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=width,height,r_frame_rate,nb_frames -of csv=p=0 "$tmp")" = "2560,1440,60/1,480"
cp -p "$tmp" "$copy"
for target in "$out" "$public"; do
    if [[ -f "$target" ]] && ! cmp -s "$tmp" "$target"; then
        cp -p "$target" Previews/Reviews/Previous/
    fi
done
mv -f "$tmp" "$out"
mv -f "$copy" "$public"
echo "Published $out and $public"
