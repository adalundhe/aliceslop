#!/bin/bash
# Run from anywhere. --build recreates the Night derivatives from the
# unmodified Station and Standing performances. --render uses saved scenes.
set -euo pipefail
cd "$(dirname "$0")/.."
b=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
d=AliceSlop/Saved/NellRain
mkdir -p "$d" Previews
run_scene() {
    local file=$1 program=$2
    shift 2
    "$b" -b "$file" --disable-autoexec --python-exit-code 1 -P "Art/$program.py" -- "$@"
}
build_scenes() {
    for shot in Station Station-Live Standing; do
        run_scene "Art/Nell-$shot.blend" nell_rain
    done
    for source in Rain Rest Live; do
        run_scene "$d/${source}Support.blend" nell_rain --finish
    done
    run_scene Art/Nell-Night-Live.blend nell_glove_study --save
    run_scene Art/Nell-Night-Standing.blend nell_attention --build
    run_scene Art/Nell-Night-Standing.blend nell_listen_study --build
    run_scene Art/Nell-Night-Listening.blend nell_drape_turn --build
}
encode() {
    local stem=$1 clip=$2 first=$3 count=$4 quality=${5:-11}
    local media=() last=$((first+count-1))
    for ((i=first;i<=last;i++));do
        printf -v f '%s/%s%04d.png' "$d" "$stem" "$i"
        if [[ ! -s "$f" ]];then echo "Missing $f" >&2; exit 1; fi
    done
    if [[ $stem == take ]];then
        media=(-i Previews/Nell-Quiet.mp4 -map 0:v -map 1:a -t 8 -c:a copy)
    else
        media=(-frames:v "$count" -an)
    fi
    ffmpeg -xerror -v error -y -framerate 24 -start_number "$first" -i "$d/$stem%04d.png" \
        "${media[@]}" -c:v libx264 -preset fast -crf "$quality" -pix_fmt yuv420p -movflags +faststart "Previews/Nell-$clip.mp4"
    echo "Previews/Nell-$clip.mp4"
}
encode_stand() {
    encode full Night-Standing 1 288
    encode full Night-Idle 97 192
}
resolve_groom() (
    # Process clean samples from the same performance. No recursively filtered input.
    set -euo pipefail
    local scene=Listening first=97 last=288 size=704x768 source=fibre output=locks
    local projection=full
    if [[ ${1:-} == Turn ]]; then
        scene=Turn first=129 last=236 size=768x912 source=drape output=drapeStable
    elif [[ ${1:-} == Macro ]]; then
        scene=Turn first=129 last=180 size=992x1120 source=macro output=macroStable projection=--macro
    elif [[ ${1:-} == Window ]]; then
        first=140 last=199 size=1368x1284 source=window output=softWindow projection=--window
    fi
    scratch=$(mktemp -d "${TMPDIR:-/tmp}/nell-project.XXXXXXXX")
    trap 'rm -f "$scratch"/projection*.bin "$scratch/topology.bin" "$scratch/resolve"; rmdir "$scratch"' EXIT
    "${CXX:-clang++}" -std=c++17 -O3 Art/nell_groom_resolve.cpp -o "$scratch/resolve"
    run_scene "Art/Nell-Night-$scene.blend" nell_groom_projection "$scratch" "$projection"
    ffmpeg -v error -xerror -nostdin -framerate 24 -start_number "$first" -i "$d/$source%04d.png" \
        -frames:v "$((last-first+1))" -pix_fmt rgb24 -f rawvideo - | \
        "$scratch/resolve" "$scratch" "$first" "$last" | \
        ffmpeg -v error -xerror -y -f rawvideo -pixel_format rgb24 -video_size "$size" \
        -framerate 24 -i - -start_number "$first" -compression_level 2 "$d/$output%04d.png"
)
encode_listening() {
    for ((i=97;i<=288;i++));do
        printf -v number '%04d' "$i"
        for part in platform locks;do
            [[ -s "$d/$part$number.png" ]] || { echo "Missing $part$number" >&2; exit 1; }
        done
    done
    ffmpeg -v error -y -xerror -framerate 24 -start_number 97 -i "$d/platform%04d.png" -framerate 24 -start_number 97 -i "$d/locks%04d.png" \
        -filter_complex "[0:v]format=gbrp,split[base][zone];[zone]crop=352:384:368:48[edge];[1:v]scale=352:384:flags=bicubic:param0=0:param1=0.46,format=gbrp[detail];[edge][detail]blend=all_expr='A+(B-A)*clip(min(min(X,W-1-X),min(Y,H-1-Y))/22,0,1)'[patch];[base][patch]overlay=368:48:format=gbrp:shortest=1,format=rgb24[out]" -map '[out]' -frames:v 192 -start_number 97 -compression_level 3 "$d/listening%04d.png"
    encode listening Night-Listening 97 192 8
    encode locks Night-Hair-Close 97 192 7
}
encode_lips() {
    ffmpeg -xerror -v error -y -framerate 24 -start_number 41 -i "$d/lineLip%04d.png" \
        -ss 1.666667 -i Previews/Nell-Quiet.mp4 -map 0:v -map 1:a -t 3 -c:a aac -b:a 192k \
        -c:v libx264 -preset fast -crf 10 -pix_fmt yuv420p -movflags +faststart Previews/Nell-Night-Lips.mp4
    ffmpeg -v error -xerror -y -i "$d/lipNew0155.png" -i "$d/lipTurn0155.png" \
        -filter_complex '[0:v][1:v]xstack=inputs=2:layout=0_0|0_565:fill=0x141519' \
        -frames:v 1 -update 1 Previews/Nell-Night-Lips.png
}
encode_watch() {
    encode watch Night-Watch 1 288
    ffmpeg -v error -xerror -y -i "$d/watch0053.png" -i "$d/watch0091.png" -i "$d/watch0136.png" \
        -filter_complex '[0:v]crop=930:980:175:90[a];[1:v]crop=930:980:175:90[b];[2:v]crop=930:980:175:90[c];[a][b][c]xstack=inputs=3:layout=0_0|940_0|1880_0:fill=0x101112' \
        -frames:v 1 -update 1 Previews/Nell-Night-Attention.png
}
compare() {
    ffmpeg -v error -xerror -y -i "$d/authored73.png" -i "$d/quieter73.png" \
        -i "$d/authored111.png" -i "$d/quieter111.png" \
        -filter_complex '[0:v][1:v][2:v][3:v]xstack=inputs=4:layout=0_0|846_0|0_794|846_794:fill=0x17181c' \
        -frames:v 1 -update 1 Previews/Nell-Night-Expression.png
}
# Parse the dispatch and exit together. A long render must never resume
# reading at an obsolete offset if the script is edited while it runs.
{
case "${1:---help}" in
    --build) build_scenes ;;
    --render|--resume)
        run_scene Art/Nell-Night.blend nell_night_render "$1"
        encode take Night 1 192
        run_scene Art/Nell-Night-Standing.blend nell_idle_camera "$1"
        run_scene Art/Nell-Night-Standing.blend nell_idle_camera --close "$1"
        encode breath Night-Breath 97 192
        encode_stand ;;
    --stills)
        for part in --hero --face;do
            run_scene Art/Nell-Night.blend nell_night_studies "$part"
        done
        run_scene Art/Nell-Night-Live.blend nell_glove_study --stills
        compare ;;
    --glove)
        if [[ ${2:-} == --encode ]]; then
            run_scene Art/Nell-Night-Live.blend nell_glove_study --encode
        else
            run_scene Art/Nell-Night-Live.blend nell_glove_study
            run_scene Art/Nell-Night-Live.blend nell_glove_study --folds
        fi ;;
    --folds) run_scene Art/Nell-Night-Live.blend nell_glove_study --folds ;;
    --listening-build) run_scene Art/Nell-Night-Standing.blend nell_listen_study --build --intensity "${2:-1}" ;;
    --lips)
        run_scene Art/Nell-Night-Listening.blend nell_mouth_study
        run_scene Art/Nell-Night.blend nell_mouth_study --speech
        encode_lips ;;
    --lips-encode) encode_lips ;;
    --hair-resolve) resolve_groom; encode_listening ;;
    --turn-build) run_scene Art/Nell-Night-Listening.blend nell_drape_turn --build ;;
    --strands) run_scene Art/Nell-Night-Turn.blend nell_drape_turn --strands ;;
    --light)
        run_scene Art/Nell-Night-Listening.blend nell_window_study
        ffmpeg -v error -xerror -y -i "$d/hardWindow.png" -i Previews/Nell-Night-Window.png \
            -filter_complex '[0:v]crop=910:1120:250:94[a];[1:v]crop=910:1120:250:94[b];[a][b]xstack=inputs=2:layout=0_0|916_0:fill=0x191b20' \
            -frames:v 1 -update 1 Previews/Nell-Night-Light.png ;;
    --window|--window-resolve)
        if [[ $1 == --window ]]; then run_scene Art/Nell-Night-Listening.blend nell_window_study --motion; fi
        resolve_groom Window
        encode softWindow Night-Window 140 60 7 ;;
    --macro|--macro-resolve)
        if [[ $1 == --macro ]]; then run_scene Art/Nell-Night-Turn.blend nell_drape_turn --macro; fi
        resolve_groom Macro
        encode macroStable Night-Strands 129 52 7 ;;
    --drape-profile)
        "$b" -b --factory-startup --disable-autoexec --python-exit-code 1 -P Art/nell_drape_profile.py
        ffmpeg -v error -xerror -y -i "$d/oldDrape.png" -i "$d/newDrape.png" \
            -filter_complex '[0:v][1:v]xstack=inputs=2:layout=0_0|786_0:fill=0x23262e' \
            -frames:v 1 -update 1 Previews/Nell-Night-Drape.png ;;
    --finish-compare)
        ffmpeg -v error -xerror -y -i "$d/BeforeFinish/profile.png" -i "$d/newDrape.png" \
            -filter_complex '[0:v][1:v]xstack=inputs=2:layout=0_0|786_0:fill=0x23262e' \
            -frames:v 1 -update 1 Previews/Nell-Night-Fibres.png ;;
    --turn|--turn-resolve|--turn-encode)
        if [[ $1 == --turn ]]; then run_scene Art/Nell-Night-Turn.blend nell_drape_turn --render; fi
        if [[ $1 != --turn-encode ]]; then resolve_groom Turn; fi
        encode drapeStable Night-Turn 129 108 8 ;;
    --hair-compare)
        ffmpeg -v error -y -xerror -framerate 24 -start_number 97 -i "$d/BeforeDrape/listening%04d.png" -framerate 24 -start_number 97 -i "$d/listening%04d.png" -filter_complex "[0:v]crop=308:300:390:52[a];[1:v]crop=308:300:390:52[b];[a][b]xstack=inputs=2:layout=0_0|310_0:fill=0x292a2c,scale=1236:600:flags=bicubic" -frames:v 192 -an -c:v libx264 -crf 9 -preset fast -pix_fmt yuv420p -movflags +faststart Previews/Nell-Night-Hair.mp4 ;;
    --listening-encode) encode_listening ;;
    --listening|--listening-stills)
        if [[ "$1" == --listening ]]; then
            run_scene Art/Nell-Night-Listening.blend nell_listen_study --render
            run_scene Art/Nell-Night-Listening.blend nell_listen_study --detail
            resolve_groom
            encode_listening
        fi
        run_scene Art/Nell-Night-Listening.blend nell_listen_study --portraits
        ffmpeg -v error -xerror -y -i "$d/attend145.png" -i "$d/attend155.png" -i "$d/attend205.png" \
            -filter_complex '[0:v]crop=900:1010:140:50[a];[1:v]crop=900:1010:140:50[b];[2:v]crop=900:1010:140:50[c];[a][b][c]xstack=inputs=3:layout=0_0|906_0|1812_0:fill=0x141519' \
            -frames:v 1 -update 1 Previews/Nell-Night-Listening.png ;;
    --silhouette)
        "$b" -b --factory-startup --disable-autoexec --python-exit-code 1 -P Art/nell_idle_silhouette.py
        ffmpeg -v error -xerror -y -i "$d/rearStanding97.png" -i "$d/rearListening97.png" -i "$d/rearListening205.png" \
            -i "$d/profileStanding97.png" -i "$d/profileListening97.png" -i "$d/profileListening205.png" \
            -filter_complex '[0:v][1:v][2:v][3:v][4:v][5:v]xstack=inputs=6:layout=0_0|784_0|1568_0|0_1284|784_1284|1568_1284:fill=0x141519' \
            -frames:v 1 -update 1 Previews/Nell-Night-Silhouette.png ;;
    --watch-render) run_scene Art/Nell-Night-Watch.blend nell_watch_render; encode_watch ;;
    --watch) encode_watch ;;
    --intent)
        run_scene Art/Nell-Night-Watch.blend nell_watch_render --rest-pair
        ffmpeg -v error -xerror -y -i "$d/relaxed.png" -i "$d/intent.png" \
            -filter_complex '[0:v]crop=864:900:200:140[x];[1:v]crop=864:900:200:140[y];[x][y]hstack=inputs=2' \
            -frames:v 1 -update 1 Previews/Nell-Night-Intent.png ;;
    --compare) compare ;;
    --dialogue) encode take Night 1 192 ;;
    --standing) encode_stand ;;
    --breath) encode breath Night-Breath 97 192 ;;
    --encode) encode take Night 1 192; encode_stand; encode breath Night-Breath 97 192; encode_watch; compare ;;
    --spine) Tools/nell-spine-views.sh ;;
    --upstream)
        for shot in Quiet Quiet-Live;do
            run_scene "Art/Nell-$shot.blend" nell_tilt
        done
        run_scene Art/Nell-Tilt-Live.blend nell_rest
        for shot in Tilt Tilt-Live Rest;do
            run_scene "Art/Nell-$shot.blend" nell_girdle
        done ;;
    *) echo "Usage: $0 --upstream | --build | --render | --resume | --stills | --glove | --folds | --listening-build [intensity] | --listening | --listening-encode | --listening-stills | --hair-resolve | --hair-compare | --light | --window | --window-resolve | --drape-profile | --finish-compare | --strands | --macro | --macro-resolve | --turn-build | --turn | --turn-resolve | --turn-encode | --lips | --lips-encode | --silhouette | --watch-render | --watch | --intent | --spine | --encode" ;;
esac
exit "$?"
}
