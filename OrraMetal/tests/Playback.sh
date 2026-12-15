#!/bin/bash
# Run under Tools/serial-unreal.py. Real simulation, Metal draw, movie and audio.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=${1:?New directory for playback results}
mkdir "$out"
bash OrraMetal/build.sh
ORRA_BUILD_ID=$(python3 -B OrraMetal/Provenance.py --record --id)
export ORRA_BUILD_ID
engine=Saved/OrraMetal/SaintOrra
pair() {
    local tag=$1 frames=$2
    shift 2
    local base="$out/$tag"
    "$engine" "$@" --movie "$base-source.mp4" --write-tape "$base.ortp" > "$base-source.log" 2>&1
    "$engine" --play-tape "$base.ortp" --movie "$base-again.mp4" > "$base-again.log" 2>&1
    python3 -B OrraMetal/tests/Playback.py "$base" "$frames" --save-proofs
    for suffix in source again; do
        ffmpeg -loglevel error -xerror -i "$base-$suffix.mp4" -map 0:v -map 0:a -f framemd5 "$base-$suffix.md5"
    done
    cmp "$base-source.md5" "$base-again.md5"
    echo "$frames frames + stereo match across launches"
}
pair street 240 --replay-test 4
pair dash 330 --jump dash --frames 330 --yaw -1.46 --width 1920
pair parry 360 --parry-route --frames 360 --width 1920
# An intact file hash is insufficient. Change only an expected pose stamp
# after 123 good ticks and renew the internal seal. Playback must find it.
python3 - "$out" <<'PY'
import hashlib
from pathlib import Path
import sys
root = Path(sys.argv[1])
data = bytearray((root/"street.ortp").read_bytes())
# Derived test fixture only. A final unpaired tick still emits a picture.
partial = data[:304 + 164 * 23]
partial[12:16] = (23).to_bytes(4, "little")
with (root/"partial.ortp").open("xb") as output:
    output.write(partial + hashlib.sha256(partial).digest())
# Bell Street starts on level ground. Flip only the expected camera
# height's sign at tick zero, leaving its numerical value unchanged.
signed = data[:-32]
level = 304 + 20
if int.from_bytes(signed[level:level+4], "little") & 0x7fffffff:
    raise SystemExit("Expected a zero camera level at the start of Bell Street")
signed[level+3] ^= 0x80
with (root/"signed.ortp").open("xb") as output:
    output.write(signed + hashlib.sha256(signed).digest())
data[304 + 164 * 123 + 90] ^= 1
data[-32:] = hashlib.sha256(data[:-32]).digest()
with (root/"changed.ortp").open("xb") as output:
    output.write(data)
PY
if "$engine" --play-tape "$out/changed.ortp" --movie "$out/fault.mp4" > "$out/fault.log" 2>&1; then
    echo "Corrupted simulation accepted" >&2
    exit 1
fi
grep 'diverged at tick 123 (take 123) in projected pose' "$out/fault.log"
test ! -e "$out/fault.mp4"
if "$engine" --play-tape "$out/signed.ortp" --width 640 --movie "$out/signed.mp4" > "$out/signed.log" 2>&1; then
    echo "Signed-zero camera mismatch accepted" >&2
    exit 1
fi
grep -F 'diverged at tick 0 (take 0) in camera height' "$out/signed.log"
test ! -e "$out/signed.mp4"
"$engine" --play-tape "$out/partial.ortp" --width 640 --movie "$out/partial.mp4" > "$out/partial.log" 2>&1
python3 -B OrraMetal/tests/Movie.py --proof "$out/partial.mp4" 12 > "$out/partial.proof"
grep '"input_ticks": 23,' "$out/partial.proof"
