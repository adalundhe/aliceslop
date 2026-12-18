#!/bin/bash
# Check the files on disk in fresh Blender processes. No scene saves.
set -euo pipefail
cd "$(dirname "$0")/.."
b=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
if [[ "${1:-}" != --media ]]; then
    "$b" -b --factory-startup --python-exit-code 1 -P Art/check_humanoid.py
    for part in hand_pose fitted_glove hand_skin knuckles; do
        "$b" -b Art/Nell-Night-Live.blend --disable-autoexec --python-exit-code 1 -P "Art/nell_$part.py" -- --check
    done
    for scene in Live Glove; do
        "$b" -b "Art/Nell-Night-$scene.blend" --disable-autoexec --python-exit-code 1 -P Art/check_nell_closure.py
        "$b" -b "Art/Nell-Night-$scene.blend" --disable-autoexec --python-exit-code 1 -P Art/check_nell_nails.py
    done
    "$b" -b Art/Nell-Night-Live.blend --disable-autoexec --python-exit-code 1 -P Art/check_nell_spine.py -- --neutral
    for test in quiet live air night follow; do
        "$b" -b Art/Nell-Night-Live.blend --disable-autoexec --python-exit-code 1 -P "Art/check_nell_$test.py"
    done
    for test in spine tilt quiet load expression arch upper night; do
        "$b" -b Art/Nell-Night.blend --disable-autoexec --python-exit-code 1 -P "Art/check_nell_$test.py"
    done
    "$b" -b Art/Nell-Night-Standing.blend --disable-autoexec --python-exit-code 1 -P Art/check_nell_standing.py -P Art/check_nell_upper.py -P Art/nell_station_rain.py -- --check
    python3 Art/check_attention.py
    python3 Art/check_nell_drape.py
    for file in Art/Nell-Night.blend Art/Nell-Night-{Live,Standing,Watch,Glove,Listening,Turn}.blend; do
        "$b" -b "$file" --disable-autoexec --python-exit-code 1 -P Art/check_nell_complexion.py
    done
    for scene in Turn Listening; do
        "$b" -b "Art/Nell-Night-$scene.blend" --disable-autoexec --python-exit-code 1 -P Art/check_nell_fibre_volume.py
    done
    "$b" -b Art/Nell-Night-Listening.blend --disable-autoexec --python-exit-code 1 -P Art/nell_listen_study.py -- --check
    for scene in Nell-Night Nell-Night-Listening; do
        "$b" -b "Art/$scene.blend" --disable-autoexec --python-exit-code 1 -P Art/check_nell_labial.py
    done
    for scene in Live Watch; do
        "$b" -b "Art/Nell-Night-$scene.blend" --disable-autoexec --python-exit-code 1 -P Art/check_nell_attention.py
    done
fi
if [[ "${1:-}" == --rig ]]; then exit 0; fi
audio_hash() {
    ffmpeg -v error -xerror -i "$1" -map 0:a:0 -f hash -hash SHA256 -
}
source_hash=$(audio_hash Previews/Nell-Quiet.mp4)
for path in Previews/Nell-Night{,-Spine}.mp4; do
    echo "$path"
    ffprobe -v error -show_entries stream=codec_name,width,height,r_frame_rate,nb_frames,duration -of csv=p=0 "$path"
    frames=$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$path")
    [[ "$frames" == 192 ]]
    ffmpeg -v error -xerror -i "$path" -f null -
    [[ "$(audio_hash "$path")" == "$source_hash" ]]
done
echo 'Both dialogue clips decode and carry the original guide audio.'

for clip in Night-Standing Night-Idle Night-Breath Night-Glove Night-Watch Night-Listening Night-Lips Night-Hair Night-Hair-Close Night-Turn Night-Strands Night-Window Night-Skin; do
    path="Previews/Nell-$clip.mp4"
    count=288
    if [[ "$clip" == Night-Idle || "$clip" == Night-Breath || "$clip" == Night-Listening ]]; then count=192; fi
    if [[ "$clip" == Night-Glove ]]; then count=168; fi
    case "$clip" in
        Night-Idle|Night-Standing) size=1316,1680 ;;
        Night-Watch|Night-Breath) size=1280,1196 ;;
        Night-Glove) size=1440,1036 ;;
        Night-Listening) size=1008,1288 ;;
        Night-Lips) size=920,560; count=72 ;;
        Night-Hair-Close) size=704,768; count=192 ;;
        Night-Hair) size=1236,600; count=192 ;;
        Night-Turn) size=768,912; count=108 ;;
        Night-Strands) size=992,1120; count=52 ;;
        Night-Window) size=1368,1284; count=60 ;;
        Night-Skin) size=1614,960; count=60 ;;
    esac
    info=$(ffprobe -v error -select_streams v:0 -show_entries stream=width,height,r_frame_rate,nb_frames -of csv=p=0 "$path")
    echo "$path $info"
    [[ "$info" == "$size,24/1,$count" ]]
    ffmpeg -v error -xerror -i "$path" -f null -
done
