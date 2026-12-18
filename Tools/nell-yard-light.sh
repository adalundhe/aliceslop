#!/bin/bash
# Short exposure and shadow tests use the real opening pose and lens.
# Never publish a partial shot into a full performance or rotate its archive.
set -euo pipefail
cd "$(dirname "$0")/.."
# High-resolution captures need additional tiles for the local soft shadows.
export ORRA_SHADOW_PAGES=${ORRA_SHADOW_PAGES:-16384}
case "${1:-}" in
    listening) take=Listening; ref=Listening; w=1008; h=1288 ;;
    strands)   take=Strands; ref=Strands; w=992; h=1120 ;;
    hands)     take=Hands; ref=Glove; w=1440; h=1036 ;;
    *) echo "Usage: $0 listening | strands | hands" >&2; exit 2 ;;
esac
deliver=$w
projection=()
if [[ $take == Listening ]]; then
    # Match the production camera and AA history before comparing small
    # features. Screen-percentage upscaling changes the eyelid silhouette.
    export ORRA_SCALE=${ORRA_SCALE:-150}
    w=$((w*2)); h=$((h*2))
    projection=(-YardProjection)
elif [[ $take == Strands ]]; then
    export ORRA_AA=${ORRA_AA:-0}
    w=$((w*2)); h=$((h*2))
    projection=(-YardProjection)
elif [[ $take == Hands ]]; then
    export ORRA_AA=${ORRA_AA:-0} ORRA_SCALE=${ORRA_SCALE:-100}
    w=$((w*2)); h=$((h*2))
fi
export ORRA_LOG=NellLight$take ORRA_WIDTH=$w ORRA_HEIGHT=$h ORRA_SHARPEN=0
export ORRA_AA=${ORRA_AA:-2} ORRA_SCALE=${ORRA_SCALE:-200}
export ORRA_LOCAL_RAYS=${ORRA_LOCAL_RAYS:-16}
path=AliceSlop/Saved/NellReviewFrames/OrraYard$take
commands="t.MaxFPS 0,r.VSync 0"
capture() {
    local log=AliceSlop/Saved/$ORRA_LOG.log
    ./"Play Nell Yard.command" -YardFilm "-Yard$take" -YardReview -YardNightRain -YardReviewFrames=21 \
        ${projection[@]+"${projection[@]}"} -NoSound -unattended -RenderOffscreen -ExecCmds="$1"
    test "$(grep -c 'YARD_VIEW ' "$log")" = 21
    if grep -Ei 'Virtual Shadow Map Page Pool overflow|Failed to compile Material|LogTemp: Error:|Fatal error:' "$log"; then exit 1; fi
}
pose() {
    sed -nE 's/.*(YARD_(VIEW|LOOK|AXIS|DIGITS|YOKE|SKIN|JOINT|WATER|TRUNK|HIPS) 10 .*)/\1/p' "$1"
}
case "${2:-}" in
    --detail)
        # This is the Lit_DetailLighting override from GameViewportClient.
        # Preserve the camera, poses, normals, exposure and roughness.
        # Always capture both sides afresh. A prior movie can predate a
        # change in materials, projection or even the underlying mesh.
        detail=AliceSlop/Saved/NellReviewFrames/Relief$take.png
        temp=Previews/Nell-$take-Relief.partial.$$.png
        trap 'rm -f "$detail" "$temp"' EXIT
        ORRA_LOG=NellRelief$take capture "$commands,ShowFlag.OverrideDiffuseAndSpecular 1"
        grep -Eiq 'ShowFlag.OverrideDiffuseAndSpecular = "?1' "AliceSlop/Saved/NellRelief$take.log"
        cp "$path/take0010.png" "$detail" ;;
    --no-scatter) commands="$commands,r.SSS.Scale 0" ;;
    --soft) commands="$commands,r.ContactShadows 0,r.Shadow.Virtual.SMRT.SamplesPerRayLocal 8,r.Shadow.Virtual.SMRT.MaxRayAngleFromLight 0.05,r.Shadow.Virtual.SMRT.AdaptiveRayCount 0,r.Shadow.Virtual.OnePassProjection 0" ;;
    "") ;;
    --diffuse-only) commands="$commands,showflag.Specular 0" ;;
    *) echo 'Unknown lighting test. Choose --detail, --soft, --no-scatter or --diffuse-only.' >&2; exit 2 ;;
esac
capture "$commands"
log=AliceSlop/Saved/$ORRA_LOG.log
case "${2:-}" in
    --no-scatter) grep -Fq 'r.SSS.Scale = "0"' "$log" ;;
    --diffuse-only) grep -Fiq 'showflag.Specular = "0"' "$log" ;;
esac
if [[ ${2:-} == --detail ]]; then
    grep -q 'YARD_VIEW 10 ' "$log"
    diff -u <(pose "$log") <(pose "AliceSlop/Saved/NellRelief$take.log")
    regular="$path/take0010.png"
    if cmp -s "$regular" "$detail"; then echo "Detail Lighting did not change the render" >&2; exit 1; fi
    ffmpeg -nostdin -v error -xerror -y -i "$regular" -i "$detail" \
        -filter_complex "[0:v]setsar=1[a];[1:v]setsar=1[b];[a][b]hstack" -frames:v 1 "$temp"
    mv -f "$temp" "Previews/Nell-$take-Relief.png"
    echo "Lit and Detail Lighting in Previews/Nell-$take-Relief.png"
fi
# Match exact frames 0,2,4,6,8 at 24 Hz to 0,5,10,15,20 at 60 Hz.
# This is before the optional groom resolve. No spatial crop or colour fit.
ffmpeg -nostdin -v error -xerror -y -i "Previews/Nell-Night-$ref.mp4" \
    -framerate 60 -start_number 0 -i "$path/take%04d.png" \
    -filter_complex "[0:v]select='not(mod(n,2))',setpts=N/(12*TB),setsar=1[l];[1:v]select='not(mod(n,5))',setpts=N/(12*TB),scale=$deliver:-2:flags=lanczos,setsar=1[r];[l][r]hstack=inputs=2:shortest=1" \
    -frames:v 5 -fps_mode passthrough -start_number 0 "$path/pair%d.png"
test -s "$path/pair4.png"
echo "Five pairs in $path"
