#!/bin/bash
# Create the isolated contact study after Tools/test-mac.sh
set -eu
cd "$(dirname "$0")/.."
test "$(wc -c < AliceSlop/Saved/OrraAudition.f32 | tr -d ' ')" = 6144000
ffmpeg -v error -f f32le -ar 48000 -ac 2 -i AliceSlop/Saved/OrraAudition.f32 \
  -af 'alimiter=limit=0.9:level=false:latency=1' -c:a pcm_s16le -y Previews/ContactStudy.wav
