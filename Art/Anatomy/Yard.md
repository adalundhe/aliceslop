# Nell in the rehearsal yard

[Play on macOS](../../Play%20Nell%20Yard.command) · [Seven-route draft before transition fixes](../../Previews/Reviews/Nell-Yard-Course-Work.mp4) · [Verification status](../../Nell-Movement.md#latest-verification) · [Timing research](Response.md) · [Costume simulation](YardCloth.md) · [Reference footage](YardReferences.md)

Nell begins between a timber rail and two open lanes. The grid on the ground marks metres. Use the seams to check a planted foot, the brass edging to check a catch and the marks on the ladder to check a pause. Turn the camera to profile to see the shift from heel to toe and the skirt continuing past the hips at a stop.

## Try the course

**Straight ahead.** Sprint along the brass line. Press Space at the timber to vault. Keep moving towards the high wall and jump about 3.3 metres before it. Keep a forward input through the catch. Release forward to stay hanging. Move sideways along the edge. Press Space to pull up, or push forward again. At the top, face out near the edge and press E to lower to a hang. E again lets go.

**Left.** Follow the green lane. E mounts the ladder from either end. Try stopping halfway and watch the hands and boots settle onto the rungs. Continue up to the gallery. At running speed, ask for the jump about a metre and a half before the 3.18 m gap. Leave room to brake on the far side. Across the yard, the broad low timber platform also permits a mantle onto its top.

**Right.** Approach the sparring partner and use Q to keep it in view. Hold guard through the first cue. Release and try a fresh tap on the next. The ring shows the incoming beat and an opening after a successful response. The final part of recovery accepts a new input. Empty movements cannot build pressure. The partner resets its health so it can repeat the exercise.

**Water.** The shallow strip beyond the green lane wets the hem. For a whole-outfit test, hold U and watch the water mass in the corner. Compare sideways steps, a roll and a dash while the layers drain and dry. R returns to dry cloth.

| Input | Keyboard and mouse | Controller |
| --- | --- | --- |
| Move, run, face camera direction | WASD, hold Shift, hold left Alt | Left stick, hold L3, hold LT |
| Look, lock target | Mouse or arrows, Q | Right stick, R3 |
| Jump, vault, pull up | Space | A |
| Ladder, lower, release | E | X |
| Vertical and sideways travel | W/S and A/D | Left stick |
| Evade, roll, dash | V, C, G | B, D-pad right, Y |
| Chain, heavy | J or left click, F | RB, RT |
| Guard, parry | Hold or tap K or right mouse | Hold or tap LB |
| Jog, crouch | Hold X, hold Z | Analog run, hold D-pad down |
| Soak, reset | Hold U, R | Water lane, D-pad left |
| Controls | H | Start |
| Show or hide the joint view | B | — |

Use the wheel for zoom, minus and plus for sensitivity, Tab for prompts and I for impact camera. Evade with no direction to step back.

## Seven practice stations

Use a number to reset the Yard at a station. You retain control of movement and camera. The [60 Hz film inputs](../../AliceSlop/Source/AliceSlop/OrraCourse.h) start on those same marks. The simulation advances twice per exposure at 120 Hz. The table describes the current recording script. Check [the movement log](../../Nell-Movement.md) for the last verified recording.

| Key | Film start | What to inspect |
| --- | --- | --- |
| 3 | 0 s | From the face to a full stride and a planted stop. Check the weight crossing the hips. |
| 4 | 8 s | Crouch, pause low, creep, stand, jog, sprint, jump and settle. |
| 5 | 16 s | Lateral travel, reverse diagonal, acceleration, side and back steps, roll and dash. |
| 6 | 24 s | Rail, catch, hang, lateral travel, press and exit. |
| 7 | 32 s | Lower over an edge, move both ways, release and recover. |
| 8 | 40 s | Pause on the ladder, transfer to the top, return and step off. |
| 9 | 48 s | Cross the gap, return and jump in place. |

## Reading the joints

Press **B** during play. Blue follows Nell’s left side and amber follows her right. The white line follows 17 segments through the lumbar and thoracic spine and eight through the neck and head support. The connecting bars span her shoulders and hips. The coloured diamonds mark joint centres, including the ankles and wrists. Their height above a surface includes the thickness of the boot or hand. The knee readout measures the angle between the posed thigh and shin, with zero at full extension. The overlay is projected from the current pose, so it stays available through turns and behind the skirt.

Compare wrist locations with the contact surface and use the boot mesh to check support. The ankle rises while the heel rolls off a planted toe. Use the rendered boot to distinguish this from sliding.

## Driving the pose

**Timber.** The [step vault in the parkour literature](https://jmablog.com/research/pkvs/read/litreview) combines a hand contact with foot support on the obstacle. Compare the [movement reference at 70.53 s](https://www.youtube.com/watch?v=Rp8DKlTANpI&t=70s). The dry crossing ranges from a 1.475 s step down to a 1.36 s vault. Velocity into the obstacle and the current push or braking predict approach speed 115 ms ahead. Wet cloth and limited landing room reduce carry. The fastest clear approach adds 105 cm of travel. In the fast opening take the free left hand supports Nell while both boots clear the beam. Either hand can support the crossing. With both free, she can load both palms. A more cautious crossing uses a step. The game drives the angle of the pushing knee through toe-off and recovery. Following the old floor target all the way to maximum reach caused a sudden snap at extension. The high wall has a separate hang, pull and staggered step.

**Independent controls.** See the [trunk research](Trunk.md) and [editable Blender study](YardBlender.md). In the Unreal yard the console accepts `NellPose Segment Bend Turn Tilt`. Use `Pelvis`, `Lumbar`, `Ribs`, `Sternum`, `Left` or `Right`. Each angle is additive and limited to ±15°. Try `NellPose Pelvis 0 -8 3` and `NellPose Left 0 6 9` while walking. Use `NellPose Reset 0 0 0` to clear the adjustments. The clavicles pivot separately and carry the sleeve heads. The Blender file is an unkeyed posing rig. Unreal drives its own joints from player input.

**Response.** [Measurements of human movement](Response.md) guided the spacing. The values below are tuning choices for Nell. The player supplies the decision. After the input, grounded acceleration develops over time, with a separate braking response. Direction changes preserve velocity. Cadence advances from actual distance on the ground. See the [walking and running study](Locomotion.md) and [Gamma movement study](GammaMovement.md).

[Jump preparation and landing](../../AliceSlop/Source/AliceSlop/OrraMovementScore.h) use separate curves for the ankle, arm sweep, torso hinge, extension, suspension and recovery. Check the contact before and after each change of support.

**Arrival.** On descent the solver samples upcoming decks and checks whether the airborne trajectory crosses them. The receiving leg prepares in the final 218 ms. Contact starts a 430 ms compression and return. A harder landing reserves the first 125 ms for weight acceptance. Ongoing forward travel continues. Compare the arrival of the boot with the continuing motion of the shoulders and skirt.

**Spine and limbs.** [OrraSpine.h](../../AliceSlop/Source/AliceSlop/OrraSpine.h) tracks hip, lumbar and rib rotations relative to the filtered sternum. Integrated tangents give the bodice a curved, constant-length centreline. The arm sockets follow the upper trunk. [OrraYardPose.inl](../../AliceSlop/Source/AliceSlop/OrraYardPose.inl) fits the arms to the ledge and the legs to the wall or rung. A dry ledge catch takes 360 ms. During sideways travel the head turns into the reach, the hips lag and the free legs counterbalance. From a hang the first 880 ms let Nell find support with her right boot and then her left. Toe targets use visible mortar courses at 64.6 and 77.3 cm on the high wall. The wall collider is flat and reach limits leave up to about 2 cm of clearance in this brace. The press takes 1.56 s. Nell arrives crouched and recovers over another 670 ms. The ladder skips the search for holds. Ledge descent takes 1.97 s and ladder descent onto the rungs takes 1.65 s. The loaded hand rolls from a hooked position to a palm support before release. Reach limits take priority when a target lies outside the chain.

**Timing in the ring.** A fresh guard begins with 75 ms of preparation followed by a 185 ms scoring window. The partner cues its initial beat for 640 or 870 ms. The three light actions last 540, 560 and 680 ms, the heavy one 940 ms. A dry directional step takes 560 ms plus 60 ms recovery. A dry roll needs 890 ms plus 165 ms. A dash takes 620 ms plus 95 ms. These intervals describe separate actions and overlap with preparatory motion in other body parts. Hit pauses and costume load can extend elapsed time.

## Scope and reproduction

The Blender [gameplay source](../cast.blend) feeds the Unreal character. [Yard performance](YardPerformance.md) explains how the [Night studies](../Nell-Night.md) supply the fitted hands, idle controls, axial rig and hair. Unreal combines these with procedural movement, a full-density groom, muscle response fields and sampled cloth contacts. The motion settings live in the yard. The main city uses its existing controller.

Run `Tools/test-mac.sh` for simulation checks. Once it exits, `Tools/nell-yard.sh` renders 3,360 frames at 2560 × 1440 and 60 fps with stereo sound. `Tools/check-nell-course.py` rejects captures from the retired input sequence. Review the final geometry with `python3 Tools/check-nell-transitions.py AliceSlop/Saved/NellYardCourse.log --require-hands`. `Tools/nell-yard-review.sh` cuts individual stations only from a verified recording. Keep the [project rules](../../AGENTS.md) in force during review.
