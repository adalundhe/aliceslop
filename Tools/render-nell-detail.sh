#!/bin/bash
# Preserve both original .blend files, the sound guide and their existing previews.
set -euo pipefail
cd "$(dirname "$0")/.."
b=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
render=AliceSlop/Saved/NellDetail
if [[ "${1:-}" != --encode ]]; then
    if [[ "${1:-}" != --render ]]; then
        for base in Live Admission; do
            "$b" -b Art/Nell-"$base".blend --disable-autoexec --python-exit-code 1 -P Art/nell_detail.py
        done
    fi
    "$b" -b Art/Nell-Detail.blend --disable-autoexec --python-exit-code 1 --python-expr "import bpy;s=bpy.context.scene;p=bpy.context.preferences.addons['cycles'].preferences;p.compute_device_type='METAL';p.refresh_devices();[setattr(d,'use',d.type=='METAL') for d in p.devices];s.cycles.device='GPU';s.render.use_persistent_data=True;s.render.use_sequencer=False;bpy.ops.render.render(animation=True)"
fi
ffmpeg -v error -xerror -y -framerate 24 -start_number 1 -i "$render/shot%04d.png" -i Previews/Nell-Admission.mp4 \
    -map 0:v -map 1:a -t 8 -c:v libx264 -pix_fmt yuv420p -crf 11 -preset fast -movflags +faststart -c:a copy Previews/Nell-Detail.mp4
test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 Previews/Nell-Detail.mp4)" = 192
ffmpeg -v error -xerror -y -i Previews/Nell-Admission.mp4 -i Previews/Nell-Detail.mp4 \
    -filter_complex '[0:v]crop=560:560:170:20,pad=566:560:0:0:color=0x171517[a];[1:v]crop=560:560:170:20[b];[a][b]hstack=shortest=1[v]' \
    -map '[v]' -map 1:a -t 8 -c:v libx264 -pix_fmt yuv420p -crf 10 -preset fast -movflags +faststart -c:a copy Previews/Nell-Detail-Comparison.mp4
