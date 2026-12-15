# Seating Nell’s left glove

## What blocks contact

[PalmTest](tests/PalmTest.cpp) screened 185,412 original `armL` triangle corners. In [CheckAB3](../Saved/OrraMetal/CheckAB3.log#L2), **0 of 626** rising-arm orientations brought all three leather regions within 1 mm of the first surface. At the best sampled combination (+10° pitch, +15° tilt, 75° extension), the little finger touched first.

| Surface | Height above plane in mm |
| --- | ---: |
| Cuff | 0.44 |
| Other palm | 1.73 |
| Heel | 1.92 |
| Index side | 3.09 |
| Little side | 11.93 |

Lowering the wrist to seat the heel would bury the finger by 1.92 mm and the cuff by 1.48 mm. The outer pad would still float by about 10 mm. Opening the fingers alone leaves the leather uneven. This static grid held the elbow at its bind relationship and omitted digit motion. It cannot establish the limits of the fitted hand or a moving transfer.

## Where the data stops

[Nell::load](Nell.cpp) keeps the low material byte of ORR2 tags and leaves arm corners on the fixed track. [Rig.cpp](Rig.cpp) uses the middle knuckle to orient the wrist. [Glass.metal](Glass.metal) blends left arm matrices 3–5 in `bone` by height and distance along the forearm. The fingers inherit the hand transform. There is no digit palette or palm corrective in `deform`.

Use the [Night hand export](../Art/export_yard_hands.py) and [binding export](../Art/export_glove_binding.py). The following are file contracts from the exporters and readers, pending independent Metal validation.

1. Before deduplication, validate both arm corner counts. Retain sleeve and cuff triangles with high tag 8 or 9. Replace the remaining hand surfaces once with NH01 as in [ReadNightHand](../AliceSlop/Source/AliceSlop/OrraHandFit.inl). Preserve side and site identity through UV splits. Each hand has 89,465 sites. Validate HC01 source indices and GR01 leather index and UV checksums. Reject missing or mismatched bindings.
2. Match NG01 by rest position. Apply sparse shape deltas and normal rotations before hemisphere-corrected dual quaternion blending of up to two influences. Apply the outer wrist and forearm weights once. See [Prepare and Apply](../AliceSlop/Source/AliceSlop/OrraGloveBinding.h) and [digit pivots](../Art/Anatomy/NellHand.json). Reserve evaluated Glove frames for comparison.

## Smallest useful experiment

Rebuild heel and side patches on NH01. Sweep wrist orientation and articulated digits within joint limits, checking the entire hand, cuff and sleeve. Measure contiguous leather contact area alongside minimum gaps. If a residual remains, author a localized load-driven palm corrective in Blender from that residual, tapering to zero at seams. Never transfer ORR2 corner IDs or gap offsets to Night.

At fixed ticks, uncurl the digits ahead of arrival, clear the thumb and settle the heel into broader support. For a wrist-bound heel offset `d`, target wrist position `anchor − R d`. Iterate mixed-weight sites against the final surface. Solve from the chest socket including the final pelvis sink in `project`. Preserve the 28.718 and 22.942 cm links and elbow bend direction. Recheck after twist distribution and rest blending. An unreachable target gets zero support. Keep the loaded patch fixed through weight transfer and ease out on release.

## Proving alignment

Evaluate small witness sets on CPU. Keep static bindings resident and current and previous palettes outside `View`. Route fitted sites through one `deform` branch shared by camera, velocity and shadow. Include digit and load state in replay checks.

In a diagnostic only, compare Metal outputs against CPU positions and normals in actor space on both sides of entry, loading and release. Proposed tolerances are 0.1 mm and 1°. Check UV duplicates, previous pose, fixed link lengths, swept clearance and loaded patch slip and gap under 1 mm. Reject penetration beyond numerical tolerance. Corrupt a binding, freeze the previous palette and force an unreachable anchor separately. Each defect must be detected before judging the filmed transfer.

## What should carry weight in a rolling transfer?

**Separate the two sides of the heel.** [Scigliano et al.](https://www.ors.org/transactions/2024/109.pdf#page=1) measured higher mean pressure at both fleshy palm bases than at the metacarpals and fingers during stable handstands in 15 participants. PalmTest combines the bases and samples both side patches farther toward the knuckles. Add separate thenar and hypothenar witnesses on the fitted glove. Track area and gap separately from force. Simultaneous contact at all three original regions is a geometry challenge. The study establishes neither that requirement nor a first-touch order for a roll.

**Test hand direction with elbow yield.** Changing hand placement altered elbow angles and moments in [seven international female gymnasts performing round-offs](https://pubmed.ncbi.nlm.nih.gov/25122997/). Sweep palm heading along with forearm turn. Reject a locked elbow followed by a sudden collapse or a hand that stays pinned as the shoulder turns under. No measured angle transfers directly to Nell.

**Separate support from release.** The [ISTD floorwork score, page 1](https://www.istd.org/documents/modern-theatre-advanced-2-modern-floor-sequence-syllabus-notes/1advanced-2-modern-floor-sequence-option-b-july2024.pdf#page=1) describes hand support and rebound on counts 1–2, followed by a same-side shoulder descent with the arm folding inward on 3–7. This is written choreography. The [Toulouse parkour study, Fig. 2.5 description](https://utheme.utoulouse.fr/files/original/f601388b15f9a867f2fc538bb3b04c642acf0023.pdf#page=44) describes both hands after forefoot arrival and a diagonal shoulder-to-opposite-hip roll. Nell’s left-only transfer is an original choice. Check the last loaded palm sample, first free wrist sample and approaching shoulder together.

**Fresh motion check.** Revisited the [cached handspring](https://www.youtube.com/watch?v=YsHw68PjjwE&t=150s) from [DashStudy](DashStudy.md#people), 12 samples at 30 Hz from 150.05–150.42 s. Both arms reach as the legs split. Around 150.18–150.32 s the visible elbow stays nearly straight while the hips pass high over the hands. Preserve the reach only. Overlapping forearms and grass hide the pad order, and this inverted push supplies no elbow target for a low roll.

**Comparison strips.** Rechecked [Royal Ballet at 9.75–11.40 s](https://www.youtube.com/watch?v=Acc5akNgImA&t=9s). The arms lower through the receiving step, with no palm plant. The [Syndicate ridge at 12.65–14.85 s](https://www.youtube.com/watch?v=AipoSjA0HwM&t=12s) shows uneven elbow opening through a fold. In [Shadows at 64.48–66.48 s](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=64s), head and chest dip before one side turns down. The overhead framing and late dissolve obscure contact.
