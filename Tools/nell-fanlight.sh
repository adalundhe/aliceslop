#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ -z ${ORRA_JOB_FD:-} ]]; then
    export ORRA_FREE_GIB=${ORRA_FREE_GIB:-22}
    exec python3 Tools/serial-unreal.py /bin/bash Tools/nell-fanlight.sh "$@"
fi
kind=${1:-film}
args=()
case "$kind" in
    audit) dir=AliceSlop/Saved/NellLightStudy/OrraYardClose; args+=(-FanlightAudit)
        export ORRA_LOG=NellFanlightAudit ORRA_WIDTH=1280 ORRA_HEIGHT=720 ORRA_SCALE=100;;
    test) dir=AliceSlop/Saved/NellFanlightFrames/OrraYardClose; args+=(-YardReviewFrames=24)
        export ORRA_LOG=NellFanlightTest ORRA_WIDTH=1600 ORRA_HEIGHT=1000 ORRA_SCALE=130;;
    film) dir=AliceSlop/Saved/NellFanlightFrames/OrraYardClose; args+=(-YardReviewFrames=480)
        export ORRA_LOG=NellFanlight ORRA_WIDTH=1920 ORRA_HEIGHT=1080 ORRA_SCALE=${ORRA_SCALE:-150};;
    *) echo "Use audit, test or film" >&2; exit 2;;
esac
mkdir -p "$dir" Previews/Reviews/Previous
# A clean destination is required for every take. Preserve failed work.
if [[ -e "$dir/take0000.png" || -e "$dir/light00_00.png" || -e "$dir/mix.f32" ]]; then
    mv "$dir" "$dir-$(date +%s)"
    mkdir "$dir"
fi
./"Play Nell Fanlight.command" -YardFilm -YardClose -YardReview "${args[@]}" \
    -NoSound -unattended -RenderOffscreen -ExecCmds="t.MaxFPS 0,r.VSync 0"
log="AliceSlop/Saved/$ORRA_LOG.log"
grep -q 'FANLIGHT world=16 glass=NellFanlight contact=M_YardContact' "$log"
if grep -E 'Failed to compile Material|Fatal error|Log.*: Error:|Missing shader map for .*M_Nell' "$log"; then exit 1; fi
if [[ "$kind" == audit ]]; then
    for name in 00_00 01_03 02_05 03_04 04_13 05_00; do test -s "$dir/light$name.png"; done
    python3 -B Tools/check-fanlight-views.py "$dir"
    exit
fi
if [[ "$kind" == test ]]; then test -s "$dir/take0023.png"; exit; fi
python3 -B Tools/check-fanlight-motion.py "$log"
python3 -B - "$dir" "$log" <<'PY'
import sys,pathlib,re,math,runpy
d=pathlib.Path(sys.argv[1])
assert sorted(f.name for f in d.glob('take*.png'))==[f'take{i:04d}.png' for i in range(480)]
assert (d/'mix.f32').stat().st_size==480*800*8
s=pathlib.Path(sys.argv[2]).read_text()
water=re.findall(r'YARD_WATER (\d+) (.*)',s)
assert len(water)==480 and all(all(float(x)==0 for x in row.split()) for _,row in water)
assert len(re.findall('YARD_VIEW ',s))==480
assert len(re.findall('YARD_PORTRAIT ',s))==480
assert 'YARD_TEAR ' in s and 'YARD_SWEAT ' in s
lens = [list(map(float, row.split())) for row in re.findall(r'YARD_PORTRAIT ([^\n]+)',s)]
assert all(math.isfinite(v) for row in lens for v in row)
mm = [18./math.tan(math.radians(row[1]*.5)) for row in lens]
assert all(min(abs(x-m) for x in mm)<1.0 for m in (36,50,75,96,120))
assert max(abs(row[5]-min(row[3:5])) for row in lens[:215])<.01
assert 'NELL_OCIO_READY' in s
checks=runpy.run_path('Tools/check-nell-materials.py')
print(checks['section_readbacks']('Close',s,480))
print('Focal lengths',min(mm),max(mm))
PY
c++ -std=c++20 -Werror Tools/check-nell-tear.cpp -o "$dir/check-tear"
"$dir/check-tear" "$log" --require-film
out=Previews/Nell-Fanlight.mp4
ffmpeg -v error -nostdin -y -framerate 60 -i "$dir/take%04d.png" -f f32le -ar 48000 -ac 2 -i "$dir/mix.f32" \
    -c:v libx264 -pix_fmt yuv420p -preset slow -crf 9 -threads 6 -movflags +faststart \
    -af 'alimiter=limit=0.94:level=false:latency=1,afade=t=out:st=7.80:d=0.20' -c:a aac -b:a 224k "$dir/delivery.mp4"
ffprobe -v error -show_entries stream=codec_name,width,height,nb_frames,duration,r_frame_rate "$dir/delivery.mp4"
mkdir -p Previews/Reviews/Fanlight
python3 -B Tools/check-fanlight-hair.py "$dir" "$dir/delivery.mp4" > "$dir/Hair.txt"
if [[ -f "$out" ]]; then mv "$out" Previews/Reviews/Previous/; fi
mv "$dir/delivery.mp4" "$out"
cp "$dir/take0008.png" Previews/Nell-Fanlight.png
cp "$dir/take0097.png" Previews/Reviews/Fanlight/Detail.png
cp "$dir/Hair.txt" Previews/Reviews/Fanlight/
