#!/bin/bash
# Write exactly COUNT native RGB24 frames to stdout. All diagnostics go to stderr.
# No reference frames enter this pipeline. It follows the camera projections
# from the same Unreal capture as the numbered PNGs.
set -euo pipefail
if [[ $# != 4 && $# != 5 ]]; then
    echo "Usage: $0 FRAMEDIR WIDTH HEIGHT COUNT [DISPLAY_FRAMES]" >&2
    exit 2
fi
frames=$1
width=$2
height=$3
count=$4
source_dir="$(cd "$(dirname "$0")/.." && pwd)"
python3 - "$frames" "$width" "$height" "$count" <<'PY'
from pathlib import Path
import struct
import sys

root=Path(sys.argv[1])
groom=root/'groom'
if not all(s.isascii() and s.isdecimal() and not s.startswith('0') for s in sys.argv[2:]):
    raise SystemExit('Expected positive decimal dimensions and count')
w,h,n=map(int,sys.argv[2:])
if not (7<=w<=16384 and 7<=h<=16384 and n<=10000000):
    raise SystemExit('Invalid frame dimensions or count')
def check(directory, stem, suffix):
    names={file.name for file in directory.glob(stem+'[0-9]*'+suffix)
           if file.stem[len(stem):].isdigit()}
    expected={f'{stem}{i:04d}{suffix}' for i in range(n)}
    if names!=expected:
        raise SystemExit(f'{directory} incomplete or stale sequence, first difference {min(names^expected)}')
check(root,'take','.png')
check(groom,'projection','.bin')
tri=(groom/'topology.bin').stat().st_size
size=(groom/'projection0000.bin').stat().st_size
if not tri or tri%16 or not size or size%12:
    raise SystemExit('Invalid topology or initial projection size')
header=b'\x89PNG\r\n\x1a\n\0\0\0\rIHDR'+struct.pack('>II',w,h)
for i in range(n):
    with (root/f'take{i:04d}.png').open('rb') as f:
        if f.read(len(header))!=header:
            raise SystemExit(f'Frame {i} missing PNG header or wrong dimensions')
    if (groom/f'projection{i:04d}.bin').stat().st_size!=size:
        raise SystemExit(f'Projection {i} vertex count changed')
print(f'Yard {n} frames {w}x{h} / {size//12} vertices / {tri//16} triangles',file=sys.stderr)
PY
# Keep a full look-ahead window beyond a shorter delivery. Validate the
# entire source above, including frames that only the standalone shot uses.
if [[ $# == 5 ]]; then
    [[ $5 =~ ^[1-9][0-9]*$ && $5 -le $count ]] || exit 2
    if (( $5 + 8 < count )); then count=$(( $5 + 8 )); fi
fi
scratch=$(mktemp -d "${TMPDIR:-/tmp}/nell-yard-resolve.XXXXXXXX")
trap 'rm -f "$scratch/resolve"; rmdir "$scratch"' EXIT
"${CXX:-clang++}" -std=c++17 -O3 "$source_dir/Art/nell_groom_resolve.cpp" -o "$scratch/resolve" >&2
ffmpeg -v error -nostdin -xerror -framerate 60 -start_number 0 -start_number_range 1 \
    -i "$frames/take%04d.png" -map 0:v:0 -frames:v "$count" -fps_mode passthrough -pix_fmt rgb24 -f rawvideo - | \
    "$scratch/resolve" "$frames/groom" 0 "$((count-1))" "$width" "$height"
