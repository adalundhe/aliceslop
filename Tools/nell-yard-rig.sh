#!/bin/bash
# Rehearse the side view with the same joint display available on B.
set -euo pipefail
cd "$(dirname "$0")/.."
export ORRA_LOG=NellYardJoints
export ORRA_WIDTH=${ORRA_WIDTH:-1280} ORRA_HEIGHT=${ORRA_HEIGHT:-800}
frames=AliceSlop/Saved/OrraYardRig
video=Previews/Nell-Yard-Joints.mp4
mode=-YardRig
if [[ "${1:-}" == "--run" ]]; then
    export ORRA_LOG=NellYardRun
    frames=AliceSlop/Saved/OrraYardRun
    video=Previews/Nell-Yard-Running.mp4
    mode=-YardRun
fi
mkdir -p Previews
./"Play Nell Yard.command" -YardFilm "$mode" -NoSound -unattended -RenderOffscreen -ExecCmds="t.MaxFPS 0,r.VSync 0"
test "$(grep -c 'YARD_JOINT ' "AliceSlop/Saved/$ORRA_LOG.log")" = 1920
test "$(wc -c < "$frames/mix.f32" | tr -d ' ')" = 3072000
ffmpeg -v error -xerror -y -framerate 60 -start_number 0 -i "$frames/take%04d.png" \
    -f f32le -ar 48000 -ac 2 -i "$frames/mix.f32" \
    -af "alimiter=limit=0.94:level=false:latency=1,afade=t=out:st=7.85:d=0.15" \
    -t 8 -c:v libx264 -crf 15 -preset fast -pix_fmt yuv420p -movflags +faststart \
    -c:a aac -b:a 224k "$video"
ffmpeg -v error -xerror -i "$video" -f null -
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$video")" = 480
