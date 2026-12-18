#!/bin/bash
# A controlled gear / surface comparison, or the playable model at close zoom.
set -euo pipefail
cd "$(dirname "$0")/.."
# High-resolution captures need additional tiles for the local soft shadows.
export ORRA_SHADOW_PAGES=${ORRA_SHADOW_PAGES:-16384}
encode_only=0
if [[ "${1:-}" == "--encode" ]]; then encode_only=1; shift; fi
case "${1:-}" in
    --quiet) width=1280 height=1196 ;;
    --listening) width=1008 height=1288 ;;
    --performance) width=1600 height=1496 ;;
    --strands) width=992 height=1120 ;;
    --hands) width=1440 height=1036 ;;
    *) width=1600 height=1000 ;;
esac
# The face and groom carry previous vertex positions. Sample fingers spatially.
case "${1:-}" in
    --listening|--hands)
        width=$((2*width)); height=$((2*height))
        if [[ $1 == --listening ]]; then
            export ORRA_AA=${ORRA_AA:-2} ORRA_SCALE=${ORRA_SCALE:-150}
        fi
        export ORRA_AA=${ORRA_AA:-0} ORRA_SCALE=${ORRA_SCALE:-100} ORRA_SHARPEN=${ORRA_SHARPEN:-0} ;;
    --strands)
        width=$((2*width)); height=$((2*height))
        export ORRA_AA=${ORRA_AA:-2} ORRA_SCALE=${ORRA_SCALE:-150} ORRA_SHARPEN=${ORRA_SHARPEN:-0} ;;
    --close|--quiet|--performance)
        export ORRA_AA=${ORRA_AA:-2} ORRA_SCALE=${ORRA_SCALE:-200} ORRA_SHARPEN=${ORRA_SHARPEN:-0} ;;
esac
export ORRA_WIDTH=${ORRA_WIDTH:-$width} ORRA_HEIGHT=${ORRA_HEIGHT:-$height}
take=Context
count=840
fps=60
if [[ "${1:-}" == "--performance" ]]; then take=Performance; count=1200; fps=60; fi
if [[ "${1:-}" == "--close" ]]; then take=Close; count=480; fps=60; fi
if [[ "${1:-}" == "--hands" ]]; then take=Hands; count=420; fps=60; fi
if [[ "${1:-}" == "--listening" ]]; then take=Listening; count=720; fps=60; fi
if [[ "${1:-}" == "--quiet" ]]; then take=Quiet; count=960; fps=60; fi
if [[ "${1:-}" == "--walk" ]]; then take=Walk; count=720; fps=60; fi
if [[ "${1:-}" == "--strands" ]]; then take=Strands; count=300; fps=60; fi
if [[ $take == Context ]]; then
    export ORRA_AA=${ORRA_AA:-2} ORRA_SCALE=${ORRA_SCALE:-150} ORRA_SHARPEN=${ORRA_SHARPEN:-0}
    export ORRA_LOCAL_RAYS=${ORRA_LOCAL_RAYS:-16}
fi
set -- "-Yard$take"
# Only reconstructions of the wet Night studio include its starting exposure.
case "$take" in
    Performance) set -- "$@" -YardNightRain ;;
    Close) set -- "$@" -YardPortrait ;;
esac
export ORRA_LOG=NellYard$take
frames=AliceSlop/Saved/OrraYard$take
video=Previews/Nell-Yard-$take.mp4
if [[ ${ORRA_REVIEW:-0} == 1 ]]; then
    # Independent output while reviewing a new build against a prior capture.
    set -- "$@" -YardReview
    export ORRA_LOG=NellReview$take
    frames=AliceSlop/Saved/NellReviewFrames/OrraYard$take
    video=AliceSlop/Saved/NellReviewFrames/Nell-Yard-$take.mp4
fi
case "$take" in
    Quiet|Performance) set -- "$@" -YardProjection ;;
esac
mkdir -p "$(dirname "$video")"
tmp=${video%.mp4}.encoding.$$.mp4

if [[ $encode_only == 0 ]]; then
    ./"Play Nell Yard.command" -YardFilm "$@" -NoSound -unattended -RenderOffscreen -ExecCmds="t.MaxFPS 0,r.VSync 0"
fi
if [[ $take == Close || $take == Hands || $take == Performance ]]; then
    # These three input scripts stay on flat ground throughout the shot.
    awk '/YARD_VIEW / {split($0,a,"YARD_VIEW ");split(a[2],v," ");if(v[4]+0 != 0){print "Unexpected vertical travel at frame "v[1];exit 1}}' "AliceSlop/Saved/$ORRA_LOG.log"
fi
grep -q 'NELL_OCIO_READY Linear Rec.709 to sRGB / Nell AgX' "AliceSlop/Saved/$ORRA_LOG.log" || {
    echo 'Missing Yard OCIO display confirmation' >&2
    exit 1
}
if grep -Ei 'Failed to compile Material|Failed to compile global shader|Error:.*Nell.*(ush|Shader)' "AliceSlop/Saved/$ORRA_LOG.log"; then
    echo 'Shader compilation failed. Refusing to publish a substitute.' >&2
    exit 1
fi
test "$(grep -c 'YARD_VIEW ' "AliceSlop/Saved/$ORRA_LOG.log")" = "$count"
if [[ ${ORRA_REVIEW:-0} != 1 ]]; then
    case "$take" in
        Listening|Hands|Strands|Walk|Performance)
            python3 -B Tools/check-nell-materials.py --widths --labels "$take" ;;
    esac
fi
if [[ $take == Listening ]]; then
    python3 -B Tools/check-nell-topology.py --orbit-log "AliceSlop/Saved/$ORRA_LOG.log"
fi
if [[ $take == Close ]]; then
    python3 -B Tools/check-yard-performance.py --close "AliceSlop/Saved/$ORRA_LOG.log"
fi
if [[ $take == Context ]]; then
    python3 -B Tools/check-nell-vault.py "AliceSlop/Saved/$ORRA_LOG.log"
fi
test "$(wc -c < "$frames/mix.f32" | tr -d ' ')" = "$((count*384000/fps))"
# Accumulate only the same visible groom point in the current take.
# The shader and the physics also work in play. Bidirectional sampling
# uses future frames, so it runs only for these offline recordings.
encode() {
    ffmpeg -v error -nostdin -xerror -y "$@" \
    -f f32le -ar 48000 -ac 2 -i "$frames/mix.f32" \
    -af "alimiter=limit=0.94:level=false:latency=1,afade=t=out:st=$((count/fps-1)).85:d=0.15" \
    -t "$((count/fps))" -c:v libx264 -crf 10 -preset fast -pix_fmt yuv420p -movflags +faststart \
    -c:a aac -b:a 224k "$tmp"
}
case "$take" in
    Quiet|Performance)
        Tools/nell-yard-resolve.sh "$frames" "$ORRA_WIDTH" "$ORRA_HEIGHT" "$count" \
            2>"AliceSlop/Saved/NellYard${take}Resolve.log" | \
            encode -f rawvideo -pix_fmt rgb24 -s "${ORRA_WIDTH}x${ORRA_HEIGHT}" -framerate "$fps" -i pipe:0
        ;;
    *) encode -framerate "$fps" -start_number 0 -i "$frames/take%04d.png" ;;
esac
ffmpeg -v error -xerror -i "$tmp" -f null -
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$tmp")" = "$count"

if [[ ${ORRA_REVIEW:-0} != 1 && -f "$video" ]]; then
    mkdir -p Previews/Reviews/Previous
    cp -p "$video" Previews/Reviews/Previous/
fi
mv -f "$tmp" "$video"
if [[ ${ORRA_REVIEW:-0} != 1 ]]; then
    case "$take" in
        Hands) Tools/nell-match.sh hands ;;
        Listening) Tools/nell-match.sh listening ;;
        Strands) Tools/nell-match.sh strands ;;
        Performance) Tools/nell-match.sh window; Tools/nell-match.sh previous ;;
    esac
fi
case "$take" in
    Quiet|Performance)
        # The large projection vectors are scratch data for this exact run.
        python3 - "$frames/groom" "$count" <<'PYTHON'
import sys
from pathlib import Path
folder=Path(sys.argv[1])
for i in range(int(sys.argv[2])):
    (folder/f'projection{i:04d}.bin').unlink()
(folder/'topology.bin').unlink()
PYTHON
        ;;
esac
