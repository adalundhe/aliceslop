# The body palette and the two rest frames

[The editable biped calibration](Resources/SkeletonBind.json) stores independent left and right landmarks in centimetres. X points forward, Y toward the character's right, Z up. The compiler emits an immutable UUID-addressed record. Pose state belongs to the actor. The record, the typed lookup and the double-precision view need no runtime update.

Use `skeleton::side(0)` for the left side and `skeleton::side(1)` for the right. `skeleton::side<FVector>(i)` supplies the original decimal pivots to the double-precision solver. The float and double views must agree on repacking. Coordinates use a one-micrometre authoring grid to retain the existing decimal pivots through float packing. It implies no anatomical precision. Use `skeleton::centre<>` or `skeleton::centre<FVector>` for the centreline. The hip centre is the lower end of the Blender pelvis bone. The waist joins the two branches. Lumbar and ribs denote the upper endpoints at 110 and 122 cm. The neck and head denote their lower endpoints.

A second calibration can have different left and right proportions. Read its record with `resources::SkeletonBind::find(uuid)` and retain the pointer on the owning instance. Build its typed view once. Do not reflect one edited side over the other. The checks enforce biped side order, trunk order and broad centimetre ranges to catch unit errors, a misplaced pivot or a collapsed segment. The span ranges are asset authoring limits.

## Source check on December 14

I inspected the saved armature-space rest heads and tails in the five Blender 5.3 files below. This was a read of the stored Bone records. It did not execute handlers, evaluate poses or verify final skin.

* [Yard](../Art/Nell-Yard.blend) and [Yard Feet](../Art/Nell-Yard-Feet.blend) match exactly on 21 shared bones. The 25 joint landmarks reflect Blender Y and multiply metres by 100. The largest absolute coordinate residual after rounding to the source's 0.001 cm is 0.000009728 cm. The [Yard authoring script](../Art/nell_yard_rig.py) and [leg and arm export](../Art/export_yard_idle.py) agree on those pivots. This is the neutral coordinate frame of the registered mesh.
* [Night Live](../Art/Nell-Night-Live.blend), [Listening](../Art/Nell-Night-Listening.blend) and [Glove](../Art/Nell-Night-Glove.blend) match each other on 131 stored rest bone pairs. Their rest orientation and origin differ from the Yard. The [hand exporter](../Art/export_yard_hands.py) registers each palm and applies the Y change once. The body exporter registers each moving segment. Preserve these fitted rotations and the original evaluated Night performance.

| Bone | Yard length in cm | Night left minus Yard in cm | Night right minus Yard in cm |
| --- | ---: | ---: | ---: |
| Upper arm | 28.717809 | +0.000050 | −0.000018 |
| Forearm | 22.942242 | +0.000086 | +0.000033 |
| Hand | 10.562193 | −1.002407 | −1.002351 |
| Thigh | 36.719612 | +0.000190 | +0.000288 |
| Shin | 39.350855 | +0.000036 | −0.000166 |
| Boot | 15.473848 | +0.451354 | +0.451335 |

The left wrist in Night rest differs from Yard by approximately (−3.44, +11.37, +19.80) cm after reflection. The right differs by (+13.30, +7.28, +0.21) cm. Copying those coordinates directly into the player would move the already registered hands a second time.

The hand tail and boot tail are endpoints of the Yard bones. Actual finger contact uses the live phalanges. The sole, ankle-local toe landmarks, cuff and carried fittings, the torso's fitted rib and collar pivots and the 151.8 cm groom and skull origin keep their individual registrations. Do not substitute a nearest bone endpoint for one of those sites.

## Reproduction

Cook and check the collection with `python3 -B OrraMetal/Resources/compile.py SkeletonBind` and `python3 -B OrraMetal/Resources/compile.py --check SkeletonBind`. [The calibration test](tests/SkeletonBindTest.cpp) checks the existing pivots in both numeric representations and rejects missing sides, non-finite landmarks, unsupported precision, implausible spans, reversed hierarchy and collapsed bones. A left-only change verifies that the right wrist stays fixed. Recheck both hands, elbows, boots and attachment sites on final posing whenever a calibration changes. The standalone test cannot prove garment clearance or visible contact.
