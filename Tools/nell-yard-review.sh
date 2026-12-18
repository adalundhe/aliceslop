#!/bin/bash
# Cut eight-second sections only from a validated native 60 Hz course.
set -euo pipefail
cd "$(dirname "$0")/.."
python3 -B Tools/check-nell-course.py
python3 -B Tools/check-nell-trunk.py AliceSlop/Saved/NellYardCourse.log
python3 -B Tools/check-nell-jump.py AliceSlop/Saved/NellYardCourse.log
python3 -B Tools/check-nell-transitions.py AliceSlop/Saved/NellYardCourse.log --require-hands
frames=AliceSlop/Saved/OrraYardCourse
mkdir -p Previews/Reviews/Previous
cut_take() {
    local slot=$1 out=Previews/Nell-Yard-$2.mp4
    local tmp=${out%.mp4}.encoding.$$.mp4
    ffmpeg -nostdin -v error -xerror -y -framerate 60 -start_number "$((slot*480))" -i "$frames/take%04d.png" \
        -ss "$((slot*8))" -f f32le -ar 48000 -ac 2 -i "$frames/mix.f32" \
        -af "alimiter=limit=0.94:level=false:latency=1,afade=t=in:d=0.04,afade=t=out:st=7.85:d=0.15" \
        -t 8 -c:v libx264 -crf 10 -preset fast -pix_fmt yuv420p -movflags +faststart -c:a aac -b:a 224k "$tmp"
    test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$tmp")" = 480
    if [[ -f $out ]]; then cp -p "$out" Previews/Reviews/Previous/; fi
    mv -f "$tmp" "$out"
}
cut_take 0 Arcade
cut_take 1 Run
cut_take 2 Evade
cut_take 3 Vault
cut_take 4 Balcony
cut_take 5 Ladder
cut_take 6 Jumps
