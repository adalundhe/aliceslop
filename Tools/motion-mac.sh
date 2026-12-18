#!/bin/bash
# The same stereo mix feeds both the live level and these offline takes.
# --study captures the closer gesture reel. --remix replays just the audio.
set -eu
cd "$(dirname "$0")/.."
duration=20
frames="AliceSlop/Saved/OrraMotion"
name=SaintOrra
export ORRA_LOG=OrraRehearsal
opts=(-OrraRehearsal -NoSound -unattended)
if [[ "${1:-}" == "--portrait" ]]; then
    export ORRA_WIDTH=1440 ORRA_HEIGHT=2160 ORRA_LOG=OrraPortrait
    ./"Play Saint Orra.command" "${opts[@]}" -OrraSource -OrraPortrait -RenderOffscreen
    test -s AliceSlop/Saved/OrraPortrait/Nell.pose
    cp AliceSlop/Saved/OrraPortrait/take0013.png Previews/Nell-Portrait.png
    cp AliceSlop/Saved/OrraPortrait/take0034.png Previews/Nell-Full.png
    cp AliceSlop/Saved/OrraPortrait/take0052.png Previews/Nell-ThreeQuarter.png
    exit 0
elif [[ "${1:-}" == "--face" ]]; then
    export ORRA_WIDTH=1600 ORRA_HEIGHT=1200 ORRA_LOG=OrraFace
    ./"Play Saint Orra.command" "${opts[@]}" -OrraSource -OrraFace -RenderOffscreen
    test -s AliceSlop/Saved/OrraFace/head0239.pose
    exit 0
elif [[ "${1:-}" == "--climb" || "${1:-}" == "--walk" || "${1:-}" == "--nell" ]]; then
    echo "Retired city animation. Use Tools/nell-yard-course.sh for Nell." >&2
    exit 2
elif [[ "${1:-}" == "--study" ]]; then
    shift
    duration=16
    frames="AliceSlop/Saved/OrraStudy"
    name=SaintOrra-Study
    export ORRA_LOG=OrraStudy
    opts+=(-OrraStudy)
fi
if [[ "${1:-}" == "--remix" ]]; then
    ./"Play Saint Orra.command" "${opts[@]}" -OrraRemix -nullrhi
elif [[ "${1:-}" != "--encode" ]]; then
    ./"Play Saint Orra.command" "${opts[@]}" -RenderOffscreen
fi
test "$(wc -c < "$frames/mix.f32" | tr -d ' ')" = "$((duration*48000*8))"
test -s "$(printf '%s/take%04d.png' "$frames" "$((duration*30-1))")"
ffmpeg -loglevel error -y -framerate 30 -i "$frames/take%04d.png" \
    -f f32le -ar 48000 -ac 2 -i "$frames/mix.f32" \
    -c:v libx264 -crf 16 -preset fast -pix_fmt yuv420p \
    -af "alimiter=limit=0.94:level=false:latency=1,afade=t=out:st=$((duration-1)).8:d=0.2" \
    -c:a aac -b:a 224k -ar 48000 -movflags +faststart -t "$duration" "Previews/$name.mp4"
if [[ "$duration" != 20 ]]; then exit 0; fi

# A broadly playable small copy for inline viewers, and a silent fallback.
ffmpeg -v error -xerror -i Previews/SaintOrra.mp4 -vf "scale=960:600:flags=lanczos,setsar=1" \
  -pix_fmt yuv420p -c:v libx264 -preset fast -crf 21 -maxrate 1600k -bufsize 2000k \
  -profile:v baseline -level:v 3.1 -c:a aac -b:a 96k -ar 44100 \
  -movflags +faststart -y Previews/SaintOrra-Preview.mp4
ffmpeg -v error -xerror -i Previews/SaintOrra.mp4 \
  -filter_complex "fps=8,scale=360:225:flags=lanczos,split[p][v];[p]palettegen=max_colors=96:stats_mode=diff[pal];[v][pal]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle" \
  -loop 0 -y Previews/SaintOrra-Preview.gif
