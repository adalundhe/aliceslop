#!/bin/bash
# Seven playable routes at 120 simulation ticks / 60 captured frames per second.
set -euo pipefail
cd "$(dirname "$0")/.."
frames=AliceSlop/Saved/OrraYardCourse
export ORRA_LOG=NellYardCourse
export ORRA_WIDTH=2560 ORRA_HEIGHT=1440
export ORRA_SCALE=${ORRA_SCALE:-150} ORRA_AA=2 ORRA_SHARPEN=0
export ORRA_SHADOW_PAGES=16384 ORRA_LOCAL_RAYS=16
if [[ ${1:-} != --encode ]]; then
    ./"Play Nell Yard.command" -YardFilm -YardCourse -NoSound -unattended -RenderOffscreen -ExecCmds="t.MaxFPS 0,r.VSync 0"
fi
python3 -B Tools/check-nell-course.py
python3 -B Tools/check-nell-trunk.py "AliceSlop/Saved/$ORRA_LOG.log"
python3 -B Tools/check-nell-jump.py "AliceSlop/Saved/$ORRA_LOG.log"
python3 -B Tools/check-nell-transitions.py "AliceSlop/Saved/$ORRA_LOG.log" --require-hands
out=Previews/Nell-Yard-Course.mp4
tmp=${out%.mp4}.encoding.$$.mp4
chapters="$frames/chapters.ffmeta"
trap 'rm -f "$tmp" "$chapters"' EXIT
{
    echo ';FFMETADATA1'
    i=0
    for title in 'Walk from rest' 'Walk, crouch and running jump' 'Sidestep, roll and dash' 'Vault and high wall' 'Ledge and drop' 'Ladder' 'Gap jumps'; do
        printf '[CHAPTER]\nTIMEBASE=1/60\nSTART=%d\nEND=%d\ntitle=%s\n' "$i" "$((i+480))" "$title"
        i=$((i+480))
    done
} > "$chapters"
ffmpeg -y -nostdin -v error -xerror -framerate 60 -start_number 0 -i "$frames/take%04d.png" \
    -f f32le -ar 48000 -ac 2 -i "$frames/mix.f32" -i "$chapters" -map 0:v -map 1:a -map_chapters 2 \
    -c:v libx264 -crf 10 -preset fast -pix_fmt yuv420p -force_key_frames 'expr:gte(t,n_forced*8)' \
    -af "alimiter=limit=0.94:level=false:latency=1,afade=t=out:st=55.80:d=0.20" \
    -c:a aac -b:a 224k -movflags +faststart -t 56 "$tmp"
ffmpeg -nostdin -v error -xerror -i "$tmp" -map 0:v:0 -map 0:a:0 -f null -
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=width,height,r_frame_rate,nb_frames -of csv=p=0 "$tmp")" = "2560,1440,60/1,3360"
if [[ -f $out ]]; then
    mkdir -p Previews/Reviews/Previous
    cp -p "$out" Previews/Reviews/Previous/
fi
mv -f "$tmp" "$out"
echo "Published $out"
