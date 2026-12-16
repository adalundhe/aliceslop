# Nell’s walk on level stone

**13 December 2026 · CPU motion check.** The [Walk B review](ReviewMotion.md) found a right heel sliding 19.48 cm during the stop and a knee bending backwards for a frame. With the same inputs, 39 points on that boot now stay within 0.5 mm of the floor throughout frames 155–229. Their median endpoint displacement rounds to **0.00 cm**. At frames 162, 163 and 164 the knee points forward on all three samples.

These are CPU measurements of [Rig.cpp](Rig.cpp) `d846f2ff1e9c` with [PlantTest.cpp](tests/PlantTest.cpp) `85094a123442` (SHA-256 prefixes). The earlier film remains evidence of the defect. This check does not establish final GPU geometry, visual quality or interactive speed.

## What informed the steps

I inspected local copies at the sample times below. Video Understanding supplied the game, animation and rehearsal frames. Its decoder failed on the human walking clip, so I used FFmpeg to inspect that profile. Moving cameras, edits, silhouette overlap and uncalibrated ground prevent recovering reliable distances, forces or response times.

| Source | Observed sequence and limit | Decision for Nell |
|---|---|---|
| [Filmed walker](https://www.youtube.com/watch?v=KLk22vSIdR4&t=5s), 0–1.35 and 5.10–6.45 s every 0.15 s | The trunk travels before the first long separation. During the stop the forward heel receives the body and the other leg comes through, with the arms settling across the last few samples. This is one profile strip of one walker. | Hold the standing footprint through departure. Separate the braking step from the gathering step. |
| [Dutch National Ballet rehearsal](https://commons.wikimedia.org/wiki/File:David_Dawson's_new_ballet_rehearsal_of_Timelapse_%28Mnemosyne%29_at_Dutch_National_Ballet.webm), 69.50–70.21 s at 7 Hz | The front dancers open sideways, soften the receiving leg and carry the upper body across while the other foot gathers. Rehearsed choreography in a wide shot. | Let the hips yield over the supporting leg. Keep the chest carried through the transfer and retain the boots’ modest turnout. |
| [Rapa hip reel](https://www.youtube.com/watch?v=wTZbx6bJP18&t=6s), 6.20–6.80 s at 10 Hz and 34.40–35.20 s at 5 Hz | The forward toe is up before the rear heel lifts. The rear knee folds, the ankles pass, and in front view the head moves little as the arms alternate. The camera swings away from profile. | Roll across the tread and check the knee as the rear boot leaves. Preserve opposing arm swing. |
| [Gamma starts and stops](https://www.youtube.com/watch?v=Xbtbt5t_NUU&t=31s), 31.10–31.70 s at 5 Hz and 33.80–34.80 s at 6 Hz | A short departure from the group stance. In the side view the rear heel stays high while the lead takes support, then the rear foot gathers. The figures stay centred in place. | Allow shared support before each free arc. The [crouch pass](https://www.youtube.com/watch?v=72i8u83MAmA&t=10s), 10.20–11.20 s at 3 Hz, keeps the torso low throughout. Keep this separate from walking. |
| [Syndicate](https://www.youtube.com/watch?v=AipoSjA0HwM&t=11s), 11.10–13.77 s at 3 Hz and [200.85–202.60 s](https://www.youtube.com/watch?v=AipoSjA0HwM&t=200s) at 4 Hz | At the ridge the body leans and the arms spread unevenly before the drop. At the cornice the hands go high, head and chest clear, hips follow, then the arms open again as the feet take over. The coat, leaves and camera obscure foot placement. No distinct head lead can be timed at the ridge. | Check the order in which supports change and the continuation of the trunk. Neither shot supplies a level stop. |
| [Shadows](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=58s), 58.40–60.73 s at 3 Hz and [64.30–66.55 s](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=64s) at 4 Hz | An edit separates the roof from a run to the wall. Hands reach above the head, the trunk follows and a knee draws up. In the drop one leg trails, arms open, then head and trunk fold into the roll. The character dips below frame and a dissolve interrupts recovery. | Inspect both sides of a handoff. Exclude the obscured landings from timing and contact calibration. |

I read [Kwon and colleagues, Table 1](https://www.mdpi.com/2076-3417/13/12/7323). Planned and unplanned termination took 0.86 ± 0.10 and 0.58 ± 0.14 s under the study’s event definitions. Nell’s input release and root stop use different events. A [professional ballet gait study](https://pubmed.ncbi.nlm.nih.gov/37830340/) reported narrower and faster steps in ten dancers than in ten controls, with similar stability at touchdown and liftoff. A [pressure-plate study](https://pubmed.ncbi.nlm.nih.gov/25088458/) found differences in medial forefoot loading among barefoot dancers. I read both abstracts. These motivate separate heel and forefoot checks without transferring barefoot pressures into leather boots.

I also read the [CAVE Academy walk lesson](https://caveacademy.com/wiki/post-production-shots/animation/animation-training/introduction-to-animation-course/animating-a-walk-cycle/) on the contact and down poses at frames 1 and 4 and [Animation Mentor’s written tutorial](https://www.animationmentor.com/blog/tutorial-animating-human-walk-cycle/) on hip transfer, foot translation and knee pops. I did not inspect the embedded tutorial videos. See the [lower-body study](../Art/Anatomy/LowerBody.md), [leg layers](../Art/Anatomy/LowerLayers.md) and [distal anatomy](../Art/Anatomy/DistalLayers.md) for skeletal landmarks, the dancer and athlete tissue estimates, and restrictions on applying them to the clothed surface.

## From input to the final joints

The simulation owns each footprint and advances at 120 Hz. The new walk starts on the measured Listening marks and holds the support heading in world space. At full input the first target is 49.5 cm ahead of the initial root. The opening step and second step request 0.50 and 0.525 s. Subsequent steps request 0.585 s with the first 0.075 s in shared support. The free foot follows steering less as touchdown approaches. These are animation choices, rounded to simulation ticks. The arm, spine and muscle drivers read the same support phase.

The solver integrates the ankle’s horizontal travel about successive contacts on the lower hull of the ORR2 boot. A rolling ankle can travel while the loaded patch holds still. The shared pelvis yields before either two-link chain reaches full extension. The hinge direction comes from the flexed source leg projected against its **own** axis and transported to the new axis. Direct projection of a whole thigh against a changing axis could reverse its bend. The leg twist distribution still runs before the final matrices are written.

At release a copy of the current traction state forecasts the remaining dry braking distance. The live simulation still advances effort once per tick. A free boot can land at its final mark, or finish an already committed step before a smaller repositioning. A wall can shorten the forecast. Only the next placement changes. The resting mark on each side comes from Blender’s asymmetric Listening stance. The independent face clock continues and the simulation exposes the corresponding arm blend as `yokeWeight`.

## Retest

Run these checks separately from the project root.

```sh
python3 OrraMetal/tests/boot_contact.py
xcrun clang++ -std=c++20 -O2 -Wall -Wextra -Werror -IOrraMetal/Compat -IAliceSlop/Source/AliceSlop OrraMetal/Rig.cpp OrraMetal/tests/PlantTest.cpp -o /tmp/orra-plant
/tmp/orra-plant
xcrun clang++ -std=c++20 -O2 -Wall -Wextra -Werror -IOrraMetal/Compat -IAliceSlop/Source/AliceSlop OrraMetal/Rig.cpp OrraMetal/tests/RigTest.cpp -o /tmp/orra-rig-test
/tmp/orra-rig-test
```

The original [contact test](tests/BootContact.cpp) failed before the change and passed after. I separately extended its sample count to 230 in a temporary copy and tracked each of the 1,039 actual points on each side. All positions include the model transform. [Glass.metal](Glass.metal) uses boot matrices 11 and 14 below the shin blend. This CPU proxy must change if the shader begins moving those vertices independently.

| 60 Hz window | Previous median drift | New median drift | New continuous points |
|---|---:|---:|---:|
| Right 43–48 | 4.18 cm | 0.00 cm | 4 |
| Right 82–93 | 0.19 cm | 0.00 cm | 7 |
| Right 155–164 | 10.69 cm | 0.00 cm | 39 |
| Right 155–180 | 19.10 cm | 0.00 cm | 39 |
| Right 155–229 | 19.48 cm | 0.00 cm | 39 |
| Left 178–229 | 1.15 cm | 0.00 cm | 40 |

The new contact frames are 46 left, 78 right, 113 left, 148 right and 172 left. The root comes to rest at 173. A temporary check demanding one continuous patch across the **old** 76–82 and 111–129 intervals failed because those intervals now straddle transfers. At 78–84 right and 114–132 left there are five continuous points each with 0.00 cm median drift. At 16–25 the right support holds while the left rolls. The largest excursion of any continuously near-floor point across the whole replay was 0.00430 cm and the deepest penetration was 0.00792 cm.

At frames 162–164 the right knee’s consecutive displacements fell from 6.513 and 5.849 cm to 0.203 and 0.117 cm. The normalized forward bend components changed from +0.704, −0.994, +0.544 to +0.996, +0.995, +0.993. RigTest measured 0.000162 cm worst Listening pivot error and 1.93 cm maximum local opening ankle change per 60 Hz frame.

PlantTest tracks 11 measured tread points per side every simulation tick. It covers both stopping leads, interruption, resumed travel, both quarter turns, one flat wall and 129 release frames from 51 through 179. An early version reintroduced a knee jump by squeezing heel lift into the last shared tick at release 51. The revised version reserves time to roll and passes this case. The eight named routes reach 0.012 cm peak excursion and 0.012 cm cumulative travel on a continuous patch, rounded. A one-tick right-boot perturbation yields 3.001 cm peak and 6.004 cm cumulative travel. Removing the final left contact also fails as intended. PlantTest requires both failures.

### Oblique starts and the G recovery

The first correction (`0424d1277689`) still turned Nell before the footprints latched. The two opening ticks moved the right tread by up to 0.672 cm on an abrupt turn. The knee could travel 4.068 cm in one tick. Waiting for active travel before starting the yaw and increasing the shared leg extension reserve from 0.33 to 0.53 cm brought the eight headings at releases 140 and 175 down to 0.007 cm tread excursion and 3.855 cm maximum knee travel per tick. These are free turns toward eight input directions. They do not cover strafing while facing a fixed target.

The four-second [G test route](TestRoute.hpp) uses 480 ticks with forward held on ticks 48–335 and the camera turning toward +Y at 0.14 rad/s on ticks 120–299. The first movie frame follows tick 1. The left boot swings during frames 165–183. Its heel holds from frame 190 through 239. The right boot rolls and **gathers** into Listening, moving the heel 17.029 cm horizontally from frame 190 to 208 and lifting to 3.139 cm at frame 197. The root stops at frame 202 and the right heel holds from 208 through 239. The maximum continuous tread excursion is 0.007 cm and the largest absolute floor error for the lowest point is 0.008 cm. This reproduces the command sequence on the local flat plane. The movie camera and city collision are outside this fixture.

The simulation digest agreed for 480 ticks with pose sampling at 10 Hz on one copy and two projections per tick on another. It samples named effort, tissue, footprint and pose state independently of rendering. It is a same-build diagnostic and omits internal histories and render-only results.

## Outstanding checks

The fixture is level, dry and local. It does not resolve split-height treads, a rotating floor, high-speed gait changes, individual toes or skin compression. See the [skirt response](Cloth.md) for separate cloth tests. The rigid sole profile approximates the very small resting roll. Inspect final GPU positions and normals, both abrupt turns, the wall stop, the first and last shared contacts and a full second of Listening from profile and behind. Check arms, hands, hair, face and hem in motion, including frames 139–149 where the late braking input shortens a reaching step. Measure live presentation separately from export.
