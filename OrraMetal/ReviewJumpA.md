# Run A motion review

**Hold this take for revision.** The arm reversal and sudden lift of the chest crowd the last few frames on the ground. At touchdown the waist appears to stop falling, then drops a second time. The continued run and eventual stop read more clearly.

## Which run

[Run A](../Saved/OrraMetal/LeapRunA.mp4) and its [export log](../Saved/OrraMetal/LeapRunA.log) cover four seconds at 1920 × 1080, 60 fps, yaw 1.10 rad. Repeat with `--jump run` and 240 frames. [JumpRoute](TestRoute.hpp) presses forward and sprint at tick 24, pulses jump at 120 for one tick and releases both held inputs at 240. Frame numbers start at zero. [Runtime](Runtime.mm) draws frame *f* after ticks *2f* and *2f + 1*. The log places first flight at 136 (frame 68), peak root clearance of 33.40 cm at 166 (83) and touchdown at 198 (99). Preparation lasts 133 ms and flight 517 ms.

I inspected decoded strips from first to last frame, including adjacent frames around both transitions and enlarged boot crops. This was a scripted export. I did not assess full-speed playback, sound or live display timing. The trailing boot and hands disappear behind the skirt at critical moments. The shot cannot establish anatomical side, tread slip, skin or garment penetration, or gaze.

## Where the motion breaks

**Landing, frames 94–113.** The forward boot reaches out as the face, hand and sash drop together. The waist checks at frames 98–100. Only then does the trunk fold substantially over the leg. The elbow follows and the run resumes by 113.

| Frame | 95 | 96 | 97 | 98 | 99 | 100 | 101 | 102 | 103 | 104 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Cheek y | 331 | 339 | 347 | 357 | 357 | 359 | 367 | 379 | 389 | 393 |
| Waist bow y | 493 | 501 | 511 | 521 | 521 | 521 | 526 | 531 | 531 | 529 |

These are approximate median positions of skin and violet pixels in local crops, in pixels down from the top. Allow several pixels of uncertainty. The camera follows the midpoint of root and support height with a gain of 0.19 per tick. The pause is visible in projection. Its physical cause needs world coordinates.

**Push and flight, frames 58–93.** The near elbow starts back as the reaching boot comes down. The far hand sweeps below the waist by 65. The heel lifts, the skirt opens and the near arm drives across as the chest abruptly rises. Over 64–68 the cheek rises 56 pixels, including 20 in 65–66 alone, while the bow rises 28. The raised knee and trailing boot separate clearly. Across 74–85 the cheek stays 120–128 pixels horizontally and 151–156 vertically from the bow. The upper body looks braced through the apex. This small change alone cannot establish a frozen joint.

**Release, frames 119–239.** Forward input continues 350 ms past contact. There is no visible reset at release. Another push follows at 124–130, the feet separate at 137–141 and the rear boot gathers behind the hem at 144–153. The hands settle as the torso straightens by 167. The final thumbnails remain quiet.

## Support and handoffs

[Flight3](../Saved/OrraMetal/Flight3.log) used different approaches from the movie's 96 sprint ticks. Below are forward trials from [JumpTest](tests/JumpTest.cpp). Times are 120 Hz ticks relative to the button. Heights in cm are the lowest sampled tread point on each boot immediately before flight and on the first grounded tick.

| Input, approach ticks | First air / catch | Departure L/R | Catch L/R | Peak drift in cm @ tick |
| --- | ---: | ---: | ---: | ---: |
| Walk through, 145 | 32 / 86 | 3.54 / 0 | 0 / 3.97 | 0.009 @ 165 |
| Walk release, 215 | 32 / 86 | 0 / 3.70 | 3.97 / 0 | 0.018 @ 289 |
| Jog release, 108 | 20 / 77 | 0.08 / 7.36 | 12.61 / 0.23 | 5.040 @ 106 |
| Run through, 85 | 27 / 89 | 0 / 14.81 | 20.49 / 0.29 | 5.606 @ 184 |
| Run release, 127 | 28 / 90 | 14.49 / 0 | 0.03 / 20.49 | 6.952 @ 131 |

The lower side switches in every row. The 0.23 and 0.29 cm gaps exceed the ±0.05 cm tracking band. Drift follows one of eleven tread landmarks per boot continuously inside that band. The large peaks occur **after** the catch, including 41 ticks after input release in run through. The strict 1 mm rest check allows active slides to pass. Neither the camera nor these gaps measure load.

Both walks have their largest wrist and departing knee steps on first air, 7.55/5.44 and 7.51/5.40 cm respectively. Both sprint wrist peaks precede release from the ground by four ticks, 9.67 and 9.61 cm. These are displacements per tick. Compare adjacent velocity samples before attributing physical jerk.

## Source findings and retest

SHA-256 prefixes identify the movie `93ebcb029133`, Flight3 `412e2982ac3a` and first inspected [Rig.cpp](Rig.cpp) `3a3e938c48eb`. The export does not identify its source hash.

- In that source, `Leap::advance` clamped the root to the floor and reset catch time. Compression began with zero slope. That could produce the check before absorption. Also trace the removal of grounded reach correction at departure.
- At full forward drive the original arm sign commanded 55° on the raised knee side and 17° opposite. The drive occupied only the last 48% of preparation. Those are commanded pitches. Chest motion, elbow bend and smoothing also affect the wrists. Head position follows the chest while head rotation retains the resting performance. Check neck response separately from facial timing.
- Source `c4e7e2e3e94b` reverses that arm sign, starts sprint drive at 25% of preparation, carries fractional catch time and uses incoming speed for compression. A later read of `1c7330f6ccfd` also shows a filtered head turn and downward pitch before contact, plus running footprint corrections. **No fresh pixels verified here.** Replay the identical command stream as in the [id Tech review](IdTech.md). Compare the first changed tick and both sides of each transition for pelvis, skull, wrists and individual tread points.
- Probe adjacent jump ticks across the 107 ms support cutoff in `Leap::begin`. At 540 cm/s one extra [step](../AliceSlop/Source/AliceSlop/OrraGroundStep.h) could cost 354 ms. Also release, reverse and reapply input across the 270 cm/s arrival branch. These risks remain untested here.

## Visual comparisons

I rechecked decoded samples of the [research clips](JumpResearch.md). These observations inform sequencing only.

- [Toruń, 120.32–121.08 s](https://www.youtube.com/watch?v=1y1q6S_aqyA&t=120s) shows alternating elbows, a knee passing the lengthening support leg, then a later heel gather. The board is partly obscured. [Royal Ballet, 9.92–11.44 s](https://www.youtube.com/watch?v=Acc5akNgImA&t=9s) shows arms continuing down as the receiving leg bends while the rear leg remains high. Borrow the overlap and leave the stage split out.
- [Syndicate, 12.60–14.50 s](https://www.youtube.com/watch?v=AipoSjA0HwM&t=12s) shows head and trunk rising together before uneven elbows open. The torso folds into the parapet transfer around 14 s. The overhead view hides support. [Shadows, 64.40–66.80 s](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=64s) keeps the head along the route as the rear foot leaves and arms spread. Head and trunk fold into a roll near 66 s. Feet leave frame and a dissolve follows. Neither gives a level runout.
- [Game Animation Sample, 101.80–103.70 s](https://www.youtube.com/watch?v=kmXaVIANa-c&t=101s) redirects the arm before the shoulder dip, then restores opposition by 103.4 s. Feet are cropped. The [tutorial, 39.25–40.42 s](https://www.youtube.com/watch?v=S9v7pzeO6G4&t=39s) staggers hips and head on rise and stylizes the stop.
- Approach checks included the [passing stride, 26.70–27.80 s](https://www.youtube.com/watch?v=Xbtbt5t_NUU&t=26s), [low pelvis through gathering, 10.00–11.47 s](https://www.youtube.com/watch?v=72i8u83MAmA&t=10s) and [heel lift during pelvic transfer, 6.20–7.08 s](https://www.youtube.com/watch?v=wTZbx6bJP18&t=6s). The last camera turns during the step.

## Standing forward jump T

The [later 1080p60 take](../Previews/Saint-Orra-Standing-Jump-T.mp4) (`3d9cdb1c51e9`) starts from rest. The [scripted export](../Saved/OrraMetal/StandT.log) places the command at frame 36, first flight at 63, peak root clearance of 25.12 cm at 76 and touchdown at 90.

**Takeoff still pops.** The chest folds and the hips sit back around 51–53. In frames 60–64 the bow's approximate screen y runs 493, 489, 489, 477, 467 and the cheek's 335, 328, 325, 311, 302. Both slow just before the sudden lift. The [standing athlete at 33.2–34.6 s](https://www.youtube.com/watch?v=vQkGog2AiPk&t=33s) carries the arm sweep through extension. Nell's near hand stays low and the carried gear hides much of the reversal. Her chest looks braced from 63–72. The tracking camera flattens the apparent rise near the apex.

**The landing carries weight.** The bow keeps descending through frames 88–93 (511, 521, 529, 538, 543, 549), bottoms near 96–97 and rises while the head still hangs forward. That overlap recalls the [guide at 39.67–40.33 s](https://www.youtube.com/watch?v=S9v7pzeO6G4&t=39s). The hair trails and the hem spreads low enough to hide the rear catch. The boots separate in flight, then overlap in projection around 116–122. The [frontal athlete at 4.4–5.0 s](https://www.youtube.com/watch?v=h36VqMBRgh4&t=4s) keeps space between the feet. The [dancer at 9.56–10.40 s](https://www.youtube.com/watch?v=cvrPLx3z7bY&t=9s) yields under a tall chest with deliberately crossed feet. A low front view would resolve Nell's ankle spacing. Sampled frames show no obvious camera cut. They cannot establish crossing, cloth penetration, exact contact or full-speed rhythm.
