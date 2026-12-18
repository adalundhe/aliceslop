#!/bin/bash
# Publish a native dry Blender reference and an independent side-by-side
# comparison from the two original RGB sequences. Never resolve over time.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ $# == 0 || $# -gt 2 || ( $# == 2 && $2 != --reference-only ) ]]; then
    echo 'Usage: bash Tools/nell-plates.sh listening|hands|strands [--reference-only]' >&2
    exit 2
fi
shot=$1
shift
check=(python3 -B Tools/check-nell-plates.py)
settings=$("${check[@]}" --inputs "$shot" "$@")
read -r ref take first frames width height crf raw_width raw_height <<< "$settings"
if [[ $# == 0 ]]; then
    python3 -B Tools/check-nell-materials.py --widths --labels "$take"
fi

duration=$((frames * 5 / 2))
source_rgb=AliceSlop/Saved/NellDry/$ref/take%04d.png
yard_rgb=AliceSlop/Saved/OrraYard$take/take%04d.png
native=Previews/Nell-Dry-$ref.mp4
pair=Previews/Nell-$ref-Comparison.mp4
portrait=Previews/Nell-Yard-Face.mov
stage=$(mktemp -d Previews/.nell-plates.XXXXXXXX)
trap 'rm -rf "$stage"' EXIT
original=$stage/${native##*/}
split=$stage/${pair##*/}
detail=$stage/${portrait##*/}
title="Dry $ref Blender RGB 24"

encode=(-an -c:v libx264 -keyint_min 24 -preset fast -crf "$crf" -pix_fmt yuv420p -movflags +faststart)
if [[ $ref != Strands ]]; then
    encode+=(-x264-params colorprim=bt709:transfer=iec61966-2-1:range=tv)
fi
blender=(-framerate 24 -start_number "$first" -start_number_range 1 -i "$source_rgb")
verify() {
    ffmpeg -nostdin -xerror -v error -i "$1" -f null -
}
publish() {
    local destination=Previews/${1##*/}
    if [[ -f $destination ]]; then
        if cmp -s "$destination" "$1"; then return; fi
        mkdir -p Previews/Reviews/Previous
        cp -p "$destination" Previews/Reviews/Previous/
    fi
    mv -f "$1" "$destination"
    echo "Published $destination"
}

ffmpeg -v error -nostdin -xerror "${blender[@]}" -frames:v "$frames" \
    -metadata comment="$title" "${encode[@]}" "$original"
verify "$original"
if [[ $# == 1 ]]; then
    "${check[@]}" --shot "$shot" --reference-only "$original"
    publish "$original"
    exit 0
fi

# fps on the left holds each Blender frame until the next native exposure.
# Every Yard frame is used exactly once at its own 60 Hz presentation time.
left="[0:v]trim=end_frame=$frames,fps=60:round=up,format=yuv420p,setsar=1[l]"
right="[1:v]trim=end_frame=$duration,format=rgb24,"
extra=()
if [[ $ref == Listening && $raw_width == 2016 && $raw_height == 2576 ]]; then
    # Take the unscaled ProRes crop directly from this capture too.
    right+="split=2[full][crop];[crop]crop=448:512:872:160,scale=out_color_matrix=bt709:out_range=tv:flags=accurate_rnd+full_chroma_int,format=yuv444p10le[native];[full]"
    extra=(-map '[native]' -an -c:v prores_ks -profile:v 4 -alpha_bits 0 -color_primaries bt709 -color_trc iec61966-2-1 -colorspace bt709 -movflags +write_colr "$detail")
fi
if [[ $raw_width != "$width" ]]; then
    filter=lanczos
    if [[ $ref == Listening ]]; then filter=bicubic:param0=0:param1=0.46; fi
    right+="scale=$width:$height:flags=$filter,format=gbrp,"
fi
right+="format=yuv420p,setsar=1[r]"
ffmpeg -v error -nostdin -xerror "${blender[@]}" \
    -framerate 60 -start_number 0 -start_number_range 1 -i "$yard_rgb" \
    -filter_complex "$left;$right;[l][r]hstack=inputs=2:shortest=1[both]" \
    -map '[both]' -fps_mode passthrough -metadata comment="$title | Yard RGB 60" \
    "${encode[@]}" "$split" ${extra[@]+"${extra[@]}"}
verify "$split"
if [[ -f $detail ]]; then
    verify "$detail"
    python3 -B Tools/check-nell-face-crop.py "$detail"
fi
"${check[@]}" --shot "$shot" "$original" "$split"

# Only rotate a previous version once the entire new take is verified.
publish "$original"
if [[ -f $detail ]]; then publish "$detail"; fi
publish "$split"
python3 -B Tools/nell-review-rates.py
echo "Checked $duration dry $ref pairs at 60 fps"
