#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
b=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
d=AliceSlop/Saved/NellRest
mkdir -p "$d"
if [[ "${1:-}" != --encode ]]; then
    if [[ "${1:-}" != --render ]]; then
        "$b" -b Art/Nell-Tilt-Live.blend --disable-autoexec --python-exit-code 1 -P Art/nell_rest.py
    fi
    "$b" -b Art/Nell-Rest.blend --disable-autoexec --python-exit-code 1 --python-expr "import bpy;s=bpy.context.scene;p=bpy.context.preferences.addons['cycles'].preferences;p.compute_device_type='METAL';p.refresh_devices();[setattr(d,'use',d.type=='METAL') for d in p.devices];s.cycles.device='GPU';s.render.use_persistent_data=True;s.render.use_sequencer=False;s.frame_end=288;s.cycles.samples=4;bpy.ops.render.render(animation=True)"
fi
for clip in Rest Idle; do
    start=1; total=288
    if [[ "$clip" == Idle ]]; then start=97; total=192; fi
    output="Previews/Nell-Rest-$clip.mp4"
    if [[ "$clip" == Rest ]]; then output=Previews/Nell-Rest.mp4; fi
    ffmpeg -v error -xerror -y -framerate 24 -start_number "$start" -i "$d/idle%04d.png" \
        -frames:v "$total" -c:v libx264 -pix_fmt yuv420p -crf 12 -preset fast -movflags +faststart "$output"
    test "$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$output")" = "$total"
    ffmpeg -v error -xerror -i "$output" -f null -
done
cp "$d/idle0157.png" Previews/Nell-Rest.png

