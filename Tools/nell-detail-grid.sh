#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
b=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
if [[ "${1:-}" != --encode ]]; then
  "$b" -b Art/Nell-Detail.blend --disable-autoexec --python-exit-code 1 -P Art/nell_grid.py
fi
ffmpeg -v error -xerror -y -framerate 24 -start_number 1 -i AliceSlop/Saved/NellDetail/grid%04d.png \
    -i Previews/Nell-Admission.mp4 -map 0:v -map 1:a -t 8 -c:v libx264 -pix_fmt yuv420p -crf 12 \
    -preset fast -movflags +faststart -c:a copy Previews/Nell-Grid.mp4
