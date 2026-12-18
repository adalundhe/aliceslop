# What moves first?

Watch [Nell walk, stop and turn](../Previews/Nell-Walk.mp4) at normal speed first. The camera stays in one place on Bell Street for eight seconds. The game receives ordinary movement and look inputs. The camera never follows her face. The [slower version](../Previews/Nell-Footwork.mp4) shows two windows from that take, each with 60 original frames played at 10 fps.

| Original take | Watch for |
| --- | --- |
| 1.00–3.00 s | Follow the boot against a joint in the paving. On the stop, watch the gloved hand come back across the waist. A second glance happens with the feet still. |
| 3.50–5.50 s | Start at the nose and hair pin as she looks across the street. Watch the shoulder line change, then the belt. Look at the last forward foot and how quickly the trailing boot moves into place. |
| 5.50–8.00 s | Compare the motion in the hair at the temple with the loose lengths. The belt, brooch and sleeve seam reveal how much of a breath travels up the body. |

In the [idle comparison](../Previews/Nell-Idle-Comparison.mp4) and [walking comparison](../Previews/Nell-Walk-Comparison.mp4), the previous take is on the left. Both sides use the same camera, crop and playback speed. Follow the order of motion within each half. For camera perspective alone, use the [earlier frozen head study](../Previews/Nell-Orbit.mp4). See [the mesh measurements](Character-Studies.md#check-the-turn-in-the-actual-pose) for hair attachment.

The [walk recording](../AliceSlop/Source/AliceSlop/OrraStudy.inl) runs at 30 fps. It ramps the stick up to 29% over frames 6–15, eases it back over 49–56 and sends a separate look input over 68–79. The second look starts on frame 106, nine frames before the second push. The last release runs from frame 141 to 149. The slow copy joins frames 30–89 and 105–164. The cut at 6 s in that copy skips the pause between them.

## Fitting the arms

The [front](../Previews/Nell-Arms-Front.png) and [oblique](../Previews/Nell-Arms.png) clay comparisons isolate the arms before introducing the sword. Both sides are orthographic. At the same head size the previous free elbow sits well outside the dress. Shortening the arm alone brought the hand into the overskirt. The revised pose closes the gap at the upper sleeve and lets the forearm continue out past the velvet. Watch the elbow as well as the fingertips. A change in angle can keep the fingertips at nearly the same height despite a change in length.

| Rig measurement along the joint centres | Earlier | Revised |
| --- | ---: | ---: |
| Shoulder to elbow | 31.91 cm | 28.72 cm |
| Elbow to wrist | 25.07 cm | 22.94 cm |
| Shoulder to wrist through the elbow | 56.98 cm | 51.66 cm |
| Right elbow's horizontal distance from the shoulder in the portrait | ≈22.3 cm | 16.1 cm |

For a repeatable silhouette check, measure from the crown of the hair to the floor under the supporting heel. In [Nell's drawing](Concepts/Nell-Full-Length.png), the chin is about 13% down that span, the belt about 36%, the cuff about 48% and the lowest open fingertip about 57%. These are projected landmarks in this pose. In the [old portrait](../Previews/Previous/Nell-Reach/Nell-Figure.png) the fingers were already near 57%. The elbow was angled out so far that the fingertips disguised the extra length. The last row in the table measures that reach on the ground plane. It varies with the pose. Check an open hand against an open hand before judging a closed glove.

These are character proportions chosen against [the concept art](Concepts/Nell-Full-Length.png). External body measurements in [NC State's anthropometry tables](https://ergocenter.ncsu.edu/wp-content/uploads/sites/358/2026/02/01-Anthropometry-Summary-Tables.pdf) use different landmarks. Use those tables to check overall stature, shoulder and fingertip levels. Do not substitute an exterior measurement directly for a joint-to-joint distance.

The [dress pattern](nell_tailor.py) takes up 10% of the upper arm and 8.5% of the forearm. Glove scale stays fixed. Each rigid accessory moves with its own section. The right glove closes around the sword in the final [full figure](../Previews/Nell-Figure.png). [Pose validation](check_nell_pose.py) measures the cap, cuff, palm and prop separately. Restrict the cuff sample to its own tagged vertices so that metal studs on the glove cannot bias its rotation.

## Animation references from the project review

The timecodes below refer to the supplied videos. I used the visible motion as reference. All of Nell's animation here comes from the game's own pose solver.

| Film and time | What to track | Application to Nell |
| --- | --- | --- |
| [Female Movement Final](https://www.youtube.com/watch?v=Xbtbt5t_NUU&t=32s) · 32.65–34.45 s | In the front walking figure, the reaching heel is well ahead of the trunk. The free arm swings through while the legs come together. | Let the feet, chest and hands arrive separately. Check that the last step shortens without an abrupt return to the idle silhouette. |
| [Female Locomotion](https://www.youtube.com/watch?v=wTZbx6bJP18&t=36s) · 35.92–37.40 s | Follow the centre walker against the stationary figures. The open hand drifts out from the thigh then returns. The chest stays much quieter than the passing legs. | Reduce the walking lean, separate pelvic yaw from shoulder yaw and give the wrist a smaller, later arc. |
| [Female Sword Combat Animations Showcase](https://www.youtube.com/watch?v=Tb4o-xul5d0&t=13s) · 13.30–14.50 s | The three figures have distinct arm silhouettes and head heights at different speeds. | Keep the carried prop attached to the palm. Account for different loads on the two arms. |
| [Stylised animation pack](https://www.youtube.com/watch?v=UlPO_F5cynI&t=3s) · 3.77–4.95 s | The left figure flexes through knees and trunk, then returns through several poses. The silhouette stays asymmetrical. | Compare compression and recovery timing across body types. Retain Nell's shoulder breadth and limb lengths. |
| [Female Sword Combat Game Animation](https://www.youtube.com/watch?v=Rp8DKlTANpI&t=75s) · 74.9–76.1 s | The character changes facing in steps. The prop makes a small wrist rotation visible at a distance. | Inspect the glove attachment under rotation. Judge the turn from the belt, boots and face as well. |
| [Unreal Engine Parkour System](https://www.youtube.com/watch?v=XceElLFdKiw&t=3s) · 3.40–4.40 s | The hands hold a ledge while the torso passes over it. A knee comes through before the trailing leg. | Separate the reach, support and release in the low mantle. |
| [Unreal Engine Parkour Showcase](https://www.youtube.com/watch?v=5X55x_UjxH4&t=5s) · 4.85–6.04 s | The character drops briefly under the hands before rising. The back and loose layers obscure most of the knees. | Include a side view and a rear view when testing a long-skirted character. |
| [Unreal Engine 4 Parkour Girl](https://www.youtube.com/watch?v=hf_Hq0YB6cc&t=29s) · 29.50–30.65 s | One knee rises while the body is below the lip. The hips pass over the edge after the head and shoulders. | Stage the two legs separately. Use a distinct motion for a low obstacle and a high climb. |

## Getting over the oak box

The [Bell Street mantle](../Previews/Nell-Climb.mp4) repeats one low climb onto the oak box. The second angle starts at 4 s. The capture uses extra lights and moves bystanders away. The player input and collision checks are live. The study sends a forward jump on frame 38 of each angle, at 1.27 s and 5.27 s. Nell needs no reel for this ledge.

The [simulation](../AliceSlop/Source/AliceSlop/OrraSim.cpp) allows 0.76 s plus 0.002 s per centimetre of rise. If Nell starts close to the obstacle, the move gains up to 0.15 s to make room for the transfer. Here the deck is 100 cm high and the approach is clear, giving **0.96 s** for the climb. She carries her entry velocity into the reach, starts to rise 15% of the way through and crosses the edge while still rising. Her root peaks 7 cm above the deck at 73% of the move and settles over the final 27%.

The [pose solver](../AliceSlop/Source/AliceSlop/OrraNellMotion.inl) aims each wrist just above the deck and limits reach to the lengths of the arms. The right hand follows the left by about 45 ms on this box. The left knee lifts first. Watch the trailing leg as the hands let go. There is no finger collision solver. The sword hides during the climb and returns in hand after landing. The long skirt can obscure the knees or intersect the obstacle. The hanging, wall traversal and rail sequences in the reference films remain separate work.

[Study the two angles together at one-third speed](../Previews/Nell-Climb-Slow.mp4). This inspection copy lifts the shadows and plays the original frames at 10 fps. The side view shows the gap between the boots and ground. The rear view shows when the hips rise past the edge. Follow the wrist through the short period of support and look for drift against the corner of the box.

## Reference films

These timecodes refer to the films. The corresponding joint recordings start and end at different points. Each observation describes one performance.

| Footage | Visible action | How to use it |
| --- | --- | --- |
| [CMU 16_29, walking turn](https://mocap.cs.cmu.edu/subjects/16/16_29.mpg) · 2.40–3.59 s | The body travels over a supporting foot. The head and shoulders come into profile as the legs pass. The reaching heel is already ahead while the other foot trails. | Mark the support change separately from the change in gaze. Look for a wrist continuing its arc as the chest turns. |
| [CMU 16_33, slow stop](https://mocap.cs.cmu.edu/subjects/16/16_33.mpg) · 3.30–4.47 s and 5.33 s | The trailing foot closes the stance with a shorter step. The hands continue to settle. The performer then looks aside while standing. | Separate the last step from the final hand pose. Let a glance end before it becomes a step. |
| [CMU 13_10, overhead reach](https://mocap.cs.cmu.edu/subjects/13/13_10.mpg) · 17.35–19.35 s | The chin is already up while the knees and elbows are bent. The arms start at different heights. Elbows open and heels rise. The spacing of the hands changes overhead. | Check knees, heel rise, collar clearance, shoulder lift and elbow extension on the same pass. A sleeve rotating around a stationary pivot will miss the reach. |
| [CMU 13_07, handling a bottle](https://mocap.cs.cmu.edu/subjects/13/13_07.mpg) · 2.60–4.00 s | The hands meet near the sternum. One elbow travels out as the other arm drops. The head tips as the bottle reaches the mouth. | Work back from the contact at the lips. Track the free hand independently. The wide shot cannot resolve fingertip contact. |
| [Agashe et al., video 2](https://commons.wikimedia.org/wiki/File:Global-cortical-activity-predicts-shape-of-hand-during-grasping-Video2.ogv) · 5.20–6.20 s | Watch the **human hand entering from the left**. It approaches palm up with the thumb apart, receives a card from the prosthesis, closes around the edge and turns the card as it withdraws. | Mark palm angle, thumb opposition, fingertip contact and withdrawal. The device on the right gives no reference for natural finger motion. |

## A measured walking turn

![Head, chest and pelvis angular speed during the same 90-degree walking turn](Turn-16-29.svg)

In [CMU 16_29](https://mocap.cs.cmu.edu/subjects/16/16_29.amc), the head reached peak turning speed at 0.858 s, the thorax at 0.942 s and the root at 0.992 s. The first and last peaks were 16 capture samples apart, equivalent to four frames at 30 fps. These are **peak speeds**. They do not specify when to start each joint. [Research on whole-body turns](https://pubmed.ncbi.nlm.nih.gov/16506002/) also describes a head lead followed by stabilization as the pelvis finishes turning towards a visible target.

The [standing track 77_02](https://mocap.cs.cmu.edu/subjects/77/77_02.amc) gives a useful counterexample to moving all joints together. Over the entire take, the smoothed head heading spans about 79°, the chest 20° and the root 18°. In [ready stance 77_03](https://mocap.cs.cmu.edu/subjects/77/77_03.amc) those spans are 107°, 48° and 28°. These are whole-take ranges from joint data. The peaks can belong to different gestures.

The [analysis script](study_movement.py) evaluates the XYZ joint hierarchy in world space, projects each forward axis onto the ground and unwraps the heading. A centred 13-sample mean at 120 Hz precedes differentiation. Treat results near a vertical forward axis with caution. Check raw local channels before assigning meaning to a trace. In 16_29 both clavicle channels and both grouped finger channels have zero range to two decimal places. Use the film for shoulder motion and a separate close view for individual fingers.

## Applying this to the rig

The real-time pose is procedural. No captured animation is baked into Nell. These settings are artistic choices for her proportions, costume and gait.

* **Feet and hips.** The [simulation](../AliceSlop/Source/AliceSlop/OrraSim.cpp) and [leg solver](../AliceSlop/Source/AliceSlop/OrraLeg.h) share a distance-to-phase conversion. At steady walking speed a complete stride covers about 134 cm. Each boot has a support interval of about 55% of that cycle. The intervals overlap. Running retains a flight phase. Braking depends on speed at release. The planted boot holds its location and heading in the street while the pelvis turns. When the other foot can take the load, a short step can close the stance. Check the heel and toe separately through the transfer.
* **Spine and neck.** Trace the belt, brooch, ear and nose. A glance can happen with the boots planted. [Gaze, head and chest](../AliceSlop/Source/AliceSlop/OrraArt.cpp) follow the look input in sequence. The upper body turns above the lower ribs. The belt follows the pelvis, and the skirt can continue after the shoulder line settles. The pinned roots inherit the same rotation as the skull. Apply inertia to the free lengths in head space.
* **Breathing at rest.** At the base rate of 0.239 cycles per second, one breath takes about 4.2 s. The chest expands over roughly 35% of the cycle, pauses briefly and releases over roughly 55%. The collar follows with a lag. After exertion, breathing speeds up and gradually recovers without restarting the cycle. Follow the brooch against the collar and the slower transfer of weight between hips.
* **Arms and hands.** The [arm solver](../AliceSlop/Source/AliceSlop/OrraNellMotion.inl) rolls each shoulder forward and up with the opposite step. Two successive responses let the elbow and wrist return to rest on separate timings. The right arm carries the default sword. Its swing is smaller. A hand can keep moving as the stance closes. Shoulder blade travel is approximated by moving the sleeve pivot. Glove contact and pressure against the dress remain approximate.
* **Different characters.** Film a walk, turn, stop and reach at one focal length. Identify the loaded side and track the free hand. For a rigid mechanism record the stop and play in each joint. For an organic character check how the weight shifts before a reach and how the neck stabilizes the gaze. Keep the timings specific to the action.

## Where to check the timing

The [timing check](../Tools/check-nell-timing.py) compares brightness changes between consecutive frames with the median of five nearby transitions. The percentages below divide the sum of absolute departures from that median by total image change. A regular sequence can have a low value even when a foot slides. Rain, moving hair and lighting also affect the result. Use the flagged times to inspect the motion at normal speed, then step through the source frames.

| Unreal take | Previous | Revised | Revised frames to inspect |
| --- | ---: | ---: | --- |
| Walk, upper body crop | 1.49% | 1.23% | 46–47 at 1.57 s and 139–140 at 4.67 s |
| Climb, side | 6.06% | 4.24% | 40–41 at 1.37 s and 46–47 at 1.57 s |
| Climb, rear | 4.03% | 2.18% | 159–160 at 5.33 s and 170–171 at 5.70 s |
| Idle, first eight seconds | 1.06% | 1.06% | 19–20 at 0.67 s and 216–217 at 7.23 s |

The idle result is unchanged at this precision. On the side view of the climb, the largest departure fell from 0.1063 to 0.0390 while the 95th percentile rose from 0.0037 to 0.0352. Look closely at how the approach becomes a reach. The new timing spreads the movement over more frames, and the aggregate number alone cannot tell us how convincing the weight transfer feels.

## Reproduction

Download the [16 skeleton](https://mocap.cs.cmu.edu/subjects/16/16.asf) and [turn recording](https://mocap.cs.cmu.edu/subjects/16/16_29.amc) into the same working directory. Run from the project root with the path to that directory in `CMU`. For subject 77 use its matching [skeleton](https://mocap.cs.cmu.edu/subjects/77/77.asf) and 60 Hz.

```sh
BLENDER=/Applications/Blender.app/Contents/MacOS/Blender
"$BLENDER" -b --factory-startup --python-exit-code 1 -P Art/study_movement.py -- "$CMU/16.asf" "$CMU/16_29.amc" 120 Art/Turn-16-29.svg
bash Tools/test-mac.sh
bash Tools/motion-mac.sh --portrait
"$BLENDER" -b --factory-startup --python-exit-code 1 -P Art/check_nell_pose.py
bash Tools/nell-yard-course.sh
python3 Tools/check-nell-timing.py --top 2
```

The retired city walk and climb are historical evidence only. The timing check uses the earlier takes under `Previews/Previous/Nell-Timing`. The tests check contact intervals, arm response under time subdivision, limb lengths and attachment constraints. Inspect the actual films for sliding, clipping and weight.

Motion data courtesy of the [Carnegie Mellon Graphics Lab Motion Capture Database](https://mocap.cs.cmu.edu/), supported by NSF EIA-0196217. The reference films and raw capture files stay outside the game.
