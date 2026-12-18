#!/bin/bash
# Check the files on disk in fresh Blender processes. No scene saves.
set -euo pipefail
cd "$(dirname "$0")/.."
b=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
if [[ "${1:-}" != --media ]]; then
    "$b" -b Art/Nell-Tilt-Live.blend --disable-autoexec --python-exit-code 1 -P Art/check_nell_spine.py -- --neutral
    for test in quiet live air; do
        "$b" -b Art/Nell-Tilt-Live.blend --disable-autoexec --python-exit-code 1 -P "Art/check_nell_$test.py"
    done
    for test in spine tilt quiet load expression arch; do
        "$b" -b Art/Nell-Tilt.blend --disable-autoexec --python-exit-code 1 -P "Art/check_nell_$test.py"
    done
fi
if [[ "${1:-}" == --rig ]]; then exit 0; fi
audio_hash() {
    ffmpeg -v error -xerror -i "$1" -map 0:a:0 -f hash -hash SHA256 -
}
source_hash=$(audio_hash Previews/Nell-Quiet.mp4)
for path in Previews/Nell-Tilt{,-Comparison,-Motion}.mp4; do
    echo "$path"
    ffprobe -v error -show_entries stream=codec_name,width,height,r_frame_rate,nb_frames,duration -of csv=p=0 "$path"
    frames=$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$path")
    [[ "$frames" == 192 ]]
    ffmpeg -v error -xerror -i "$path" -f null -
    [[ "$(audio_hash "$path")" == "$source_hash" ]]
done
echo 'All three videos decode and carry the original guide audio.'

