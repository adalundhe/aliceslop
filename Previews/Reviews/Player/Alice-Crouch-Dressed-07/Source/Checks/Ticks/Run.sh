#!/bin/bash
set -euo pipefail
: "$ORRA_JOB_FD"
test -z "${ORRA_CONFIG_OVERRIDES:-}"
w="$(cd "$(dirname "$0")"&&pwd -P)"
q="$(cd "$w/../../Traversal203"&&pwd -P)"
s="$q/CrouchDressed01"
obj="$w/Ticks"
t="$q/TrainASafe433"
a="$s/Passage433"
b="$s/Every433"
d="$s/Dressed433"
check(){
    (cd "$w";shasum -a256 -c Inputs.sha256 >/dev/null)
    (cd "$a";shasum -a256 -c Inputs.sha256 >/dev/null)
    (cd "$b";shasum -a256 -c Passed.sha256 >/dev/null)
    (cd "$t"
      shasum -a256 -c Proof.sha256 Link.sha256 "$d/Motion.sha256" "$a/RunA/Observer.sha256" >/dev/null
      test "$(python3 -B OrraMetal/Provenance.py --id)" = "$(cat Build.id)")
}
check
test ! -e "$obj"
mkdir "$obj"
cp "$w/Frames.txt" "$obj/Frames.txt"
cd "$t"
o=Saved/OrraMetal
echo "Start observation build $(date -u)"
xcrun clang++ -std=c++20 -fobjc-arc -DNDEBUG -O3 -Wall -Wextra -Werror \
 -IOrraMetal/Engine/Compat -IAliceSlop/Source/AliceSlop -IOrraMetal \
 -IOrraMetal/Engine/Core -IOrraMetal/Game -IOrraMetal/Game/City \
 -IOrraMetal/Game/Environment -IArt -c "$w/OutlineStudy.mm" -o "$obj/Outline.o"
xcrun clang++ "$obj/Outline.o" "$o"/{Rig,Groom,Nell,Lids,City,Cast,Procession,Players,Mourners,Deep}.o \
 -o "$obj/review" -lz -lcompression -framework Foundation -framework Accelerate \
 -framework Metal -framework CoreGraphics -framework QuartzCore -framework MetalKit
shasum -a256 "$obj/review" "$obj/Outline.o" "$o"/{Rig,Groom,Nell,Lids,City,Cast,Procession,Players,Mourners,Deep}.o "$o/Glass.metallib" > "$obj/Observer.sha256"
echo "Native geometry every 120 Hz interval $(date -u)"
"$obj/review" "$obj" crouch-pace > "$obj/Submitted.log" 2>&1 || { tail -14 "$obj/Submitted.log";exit 3; }
for k in body eyes palette stamps perception events;do
    cmp "$obj/crouch-pace.$k" "$d/Field/crouch-pace.$k"
    cmp "$obj/crouch-pace.$k" "$a/RunA/crouch-pace.$k"
    cmp "$obj/crouch-pace.$k" "$b/RunB/crouch-pace.$k"
done
echo "All controller samples agree with both film observations $(date -u)"
shasum -a256 -c "$obj/Observer.sha256" >/dev/null
check
cd "$obj"
shasum -a256 Observer.sha256 crouch-pace.* Frames.txt Submitted.log Clearance.csv Sites.bin > Results.sha256
echo "Output registered $(date -u)"
