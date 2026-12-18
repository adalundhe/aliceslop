# Nell’s crouch · take 07

[Arm study](../ArmStudy.html) · [Five seconds at speed](../Arms.mp4) · [Whole film](../Pace.mp4) · [Side by side](../Compare.mp4) · [Both sides](../BothSides.mp4) · [Offline player with joint overlay](../Crouch.html)

Nell keeps the taller fast crouch and the approved slow walk. The arm swing completes one cycle over two strides. Each complete swing visible in the straight passage now takes 75 pictures at 60 fps, compared with 37–38 earlier. The finer 120 Hz controller places the peaks within a frame of those on screen. The change is in the pose controller. The film runs at its recorded speed.

Open the [five-second arm study](../ArmStudy.html) directly in a browser. Start at step 2 to see how far the earlier elbow came back. Turn on **Joints** to follow the shield arm in green, the sword arm in blue and the blade in gold. Choose **Revised** and **2× arms**, then press **Hold for 04** to change takes without changing the framing. On narrow screens, take 07 opens first. The [desktop](Checks/Player/Layer.png), [phone width](Checks/Player/Phone.png) and [close crop](Checks/Player/Detail.png) show the three views.

The source archive includes this player, the [four poses](../Joints.png), the [angle plot](../Trace.png) and all source checks. Extract the archive before opening the player. Links to the complete movies, the native launcher and the rotatable wireframe work in the project’s review folder. The compact player contains the video and joint data for both takes and needs no local server.

## Playback checks

The [earlier player](Checks/Player/LoopControl.log) missed a jump to step 3 after the first loop in a hidden WebKit window at 390 pixels. An independent [delayed decode test](Checks/Player/ReadinessControl.log) caught a way for frame 459 to remain visible after requesting 373. A [repeat trial](Checks/Player/LoopTrace.log) showed that the requested time was already correct while WebKit still reported a seek in progress. Repeating the request at that time delivered the missing event. The player now anchors a pause to the last displayed picture. It waits for decoded pixels and checks for a pending seek once after 160 ms. A newer choice takes precedence. Only a stalled or displaced request gets repeated.

The [WebKit run](Checks/Player/Replay443.log) covers widths of 390 and 1,280 pixels on a Mac. At each width it runs through a normal-speed loop, jumps to step 3, holds the earlier take, releases it, plays at quarter speed and returns through the start and end frames. The sampled colours of both takes on frame 373 match before and after looping, then again after scrubbing across the film. The checks use a hidden window. They establish decoder and control behaviour. They measure neither physical phone performance nor every displayed refresh.

Run `node Checks/Player/Interaction.cjs` from Source to check the film and trace hashes, all 300 labels forward and backward, both joint overlays, late or stalled seeks and interruption by newer inputs. The [Mac loop test](Checks/Player/Loop443.mm) and [interaction test](Checks/Player/Browser443.mm) take the absolute path of the extracted HTML file as their argument.

## How to read the motion

Fast input begins on frame 249. In the settled run at 2.08 m/s, frames 325 through 458, the earlier and revised upper arm angles span 49.12° and 13.40° on the shield side and 41.24° and 16.29° on the sword side. The blade pitch spans 30.05° and 11.17°. Each arm changes direction four times instead of seven. A reversal requires more than two degrees of travel away from an extreme. The [angle plot](../Trace.png) uses every displayed sample in this interval. The [five-second clip](../Arms.mp4) shows frames 244 through 543 and includes the acceleration and release. The highlighted middle section is the measurement window.

Each display frame uses the later of two simulation steps. The arm spline advances from support phase at 120 Hz. The shield stays close to the ribs. The sword hand travels through a slightly longer arc. A brief change of attention can recruit the shoulder progressively without shortening a nearly extended arm in one step. See the [reference notes](Checks/Movement.md) for the observations behind these choices. They describe movement and staging. The elapsed time and joint angles here come from the game.

The measured [pose rotations](Checks/Rotation433-native.json) also include twist. Adding the shortest turn between adjacent frames through the entire acceleration, fast stride and braking section, frames 249–545, gives 617° and 623° in 04 against 259° and 244° in 07. The largest single fast step between frames 325 and 458 falls from 4.39° to 1.35° for the shield arm and 4.92° to 0.98° for the sword arm.

The change from 06 to 07 is separate. The curved guard of the sword caught the hanging skirt on the way down and again at the end. The shoulder now opens enough to carry the rigid guard, hand and forearm past the skirt. Compare [the front view](../Wire/Wrist.png) with [the profile](../Wire/Profile.png) or rotate the [wireframe](../Wire/Movement.html). The 429 changed simulation steps produce 215 changed arm poses in the movie. All 1,146 travelling steps keep the 06 joints, fingers, rigid equipment and feet exactly. The fabric keeps its own history.

The fast steps have 11 brief flight intervals, the highest with the lower shoe 3.64 cm off the ground. These match the original route. The deliberate slow steps kept at least one foot planted. The shield camera and the reverse angle retain their separate spatial sound. The two-view movie uses the shield camera for sound.

## How the fitting works

The weapon shape comes from the registered mesh. The content check uses the character’s equipment frame, partitions whole faces and asks Orra’s collider fitter for each capsule. The six groups represent this weapon’s pommel, handle, guard regions and blade. Every one of the 11,590 triangles contributes its three corners to a single group. The default padding leaves at least 0.14999 cm beyond the measured corner. The independent garment model uses five supports relative to the moving waist. These describe the hanging cut and the forward pleat. They are a conservative fit for the carried arm. The dressed proof uses the actual submitted triangles.

The engine evaluates the whole span against each support over the rotation, preserving the shoulder pivot. A gradual approach starts before contact. The resolved stride drive hands the arm over to movement, so when a wall arrests the body the hand follows through. In a hard stop during leftward travel the opening grows by 0.27° in the first arrested step. The speed dropped to zero from 395 cm/s after the preceding 540 cm/s sample.

## Which source to use

| Change set | Start from | Files | Purpose |
|---|---|---:|---|
| 04-to-07 | Swift374 | 9 | Complete forward film change |
| 06-to-07 | Ease396 | 4 | Garment clearance on the same film host |
| Metered | Integration/Metered or Integration/BellStamp with the three registered Maya inputs | 60 | Playable integrated movement with directional travel, tests and equipment fitting |
| Joined418-to-433 | Crossing418 | 8 | Equipment fit on top of the previous 58-file integrated change |

Choose one row for the matching original. Applying multiple rows together would repeat changes. The joined version uses the engine’s existing registry, step phase, spline, body constraints and contact ownership. Its character data resides in the OrraMetal game settings. Keep the camera and contact bindings of the matching build together.

From the Source directory, verify with `shasum -a 256 -c Source.sha256`. Run `python3 Verify.py Metered /path/to/integration --art-root /path/to/project` to verify the original, or `python3 Verify.py Metered /path/to/joined --after` to check the revised set and its inverse. The verifier stages its work in a temporary directory. Each Paths.json contains original and revised SHA-256 values. A dash identifies an absent original. The patch format is `git apply -p2` from a matching source tree. Preserve the Maya output bytes, including the whitespace in exported tangent arrays.

## Configuring and reproducing the run

Use the project registry to change the profiles. The file names below are relative to OrraMetal/Game/Config/Characters/Locomotion. Sparse values go under the corresponding Game/Config path in the project override directory or a root in `ORRA_CONFIG_OVERRIDES`.

* `traversal_config.json` controls the exchange speeds, stride count per cycle, knot positions, tension, arm angles and the separate crossing-step values.
* `gear_pose_config.json` holds the fitted spans, the clearance supports and the attack and release distances and angles. Its opening limit is a maximum. The sampled opening is at most 11.33° on this route.
* `carry_fit_config.json` contains the station positions used by the content check. `Saved/OrraMetal/CarryFit` checks the stored shape, and `--emit` prints a fresh set of spans for review. Changing the engine collider padding through a sparse override from 0.15 to 0.30 cm increased all six radii by 0.15 cm. The endpoints stayed fixed. Removing it restored the bytes.

[Play.command](../Play.command) uses the project’s serial launcher and the separate checked movement build on the development Mac. The default runs the timed route. With `--interactive`, use X to crouch, WASD to walk and Shift to quicken the steps. With `--check`, the command verifies the 60 movement inputs without opening the game. The offline player and movies work away from that installation.

## Verification and limits

[The complete fitted check](Checks/Every433/All.json) covers 840 final poses. It found no triangle crossings between the gown and the registered right hand, nails, glove, arm fitting or weapon. In 227 poses their footprints looking along the side axis were separate. The other poses contributed 3,140 limiting observations. The closest was the pommel beside a moving border on picture 262. They were 1.303 cm apart along the side axis at a common fore-aft position and height. The [earlier named checks](Checks/Note433/Surfaces.md) describe the first 269 poses. Adding 571 new poses and repeating 52 of the originals moved the minimum from picture 33 to picture 262. All 606,270 repeated vertices agreed.

The later 120 Hz test below also checks the intermediate simulated poses. Cloth self-contact and other limbs remain outside this measurement. The hem covers part of the quicker step. The reverse angle separates the hilt from the shield and shows where the embroidery below the chain appears to notch on 188 and 545. The cuff briefly catches a strong reflection while Nell stands, and the crown has an angular loop at rest. Both films use the ordinary distance-selected hair level 4 throughout. At that distance the renderer uses the wider framing mesh of 2,905,540 triangles. The closest level has 11,552,710 triangles.

The [shield camera](../Pace.mp4) places the disc in front of the sword wrist on 542 pictures. The [opposite camera](../SwordSide/Pace.mp4) has no such overlap. Compare the [shield-side rays](Checks/Note433/LensSide.json), [sword-side rays](Checks/Note433/LensSword.json) and [boot locations](Checks/Note433/Footline.json). The narrowest screen gap between the blade point and a shoe marker is 1.63 pixels in the reverse angle on picture 727. The same points are 69.90 cm apart in three dimensions.

Run `python3 Inspect.py` in this directory to check the signed samples and count the arm reversals. When the source directory is beside the movies, `python3 Inspect.py ..` checks both recordings and input tapes too. The [profile trace](../Trace.png), [four steps](../Pair.png), [joints](../Joints.png) and [slowdown](../Braking.png) show the corresponding poses.

### Controller and playback

Each of the six [clearance settings](Checks/Joined/Overrides.json) changed the sword wrist during a relevant exercise. Changing the release threshold affected the guard command and left the free run alone. All seven malformed configurations were rejected. Withdrawing the new clearance by setting its opening to zero restored the earlier no-clearance control on the two free routes. Restoring the registered settings reproduced all three runs. The [arm timing tests](Checks/Profile418.json) are from the unchanged twelve-value motion setup.

The film and its accompanying hashes were recorded with build `edd5c63af21a`. The recorded time base is 60 fps. The shield-side export cost 29.80 ms median and 35.09 ms at the 95th percentile on the GPU. The opposite export had a 29.95 ms median. The [joined build](Checks/Joined/Id.log) adds the directional setup, checks and equipment cook to the agreed integration host. It is separate from the shared editor checkout where [18 input files](Checks/SeparateInputs.json) differ. The shared migration, camera and combat changes remain in place.

### Every simulation step

The [second contact pass](Checks/Ticks/Report.json) submits the dressed surfaces on all 1,680 simulation steps. It uses the same game objects and Metal library as the recording. The [four changed lines in the observer](Checks/Ticks/Change.diff) expand its sample list and request the pose on every command. The controller, player, costume and camera inputs are untouched. All six command and pose records match both original observations.

On the 840 odd steps that correspond to display frames, all signed triangle results and the [10,227,908 retained vertex observations](Checks/Ticks/Metal.json) match the film checks. The other 840 steps supply another 10,227,568 vertex observations. No right-hand or weapon crossing was found in either group.

| Samples | Poses | Separate projected footprints | Signed lateral comparisons | Narrowest sideways margin |
|---|---:|---:|---:|---|
| Shown on film | 840 | 227 | 3,140 | Pommel at tick 525, 1.303 cm |
| Between film frames | 840 | 229 | 3,140 | Pommel at tick 526, 1.412 cm |
| Entire route | 1,680 | 456 | 6,280 | Pommel at tick 525, 1.303 cm |
| Steady fast travel only | 268 | 240 | 43 | Pommel at tick 735, 10.839 cm |

This checks every simulation step. The margin is measured along the character’s lateral axis wherever projected footprints overlap. Closest distance in space and continuous clearance during interpolation between simulation steps remain open. Run `python3 Checks/Ticks/Substeps.py` to compare [all measured faces](Checks/Ticks/Clearance.csv) against the original displayed samples. Run `python3 Checks/Ticks/Injuries.py` to exercise [eleven exclusions](Checks/Ticks/Failures.log), including a missing even tick, a mislabeled feature, a claimed crossing, a missing signed bracket and a damaged position.

### Full-body trials

The joined game passed all 28 [crouch exercises](Checks/Joined/CrouchTests.json). The [test source](Applied/OrraMetal/tests/CrouchTest.cpp) runs eight speed changes, eight slow low walks, a sustained hold, releases at seven different times and four interrupted transitions. The [forward](Checks/Joined/front.log), [right](Checks/Joined/right.log), [back](Checks/Joined/back.log) and [left](Checks/Joined/left.log) groups each include the adjacent diagonal. The [settling group](Checks/Joined/settling.log) includes the final return to listening. All 20 slow and interrupted cases kept support. In the speed tests only the fast forward case had both soles up at once. The fast leg rhythm and the eleven short unsupported intervals are retained.

### Live route

The [launcher](../Play.command) verifies the joined inputs, acquires the shared job lock and runs the actual game. The timed path is `--live-player crouch-pace --yaw 1.57079632679 --ev .17 --rays software --width 1920`. I removed the recording’s `--zoom .97` after the live route [rejected the camera override](Checks/Joined/RejectedCamera.log). The live route controls its own camera distance.

On the [timed attempt](Checks/Joined/Window.log), the game requested crouch on tick 54, committed it on 56 and returned to standing by tick 1,469. The simulation completed 1,680 ticks, travelled 11.2956 m and reached 2.08 m/s. The [session was locked](Checks/Joined/Display.log) and the game reported that the window was unexposed. All 73 draws completed. All 73 callbacks gave a zero presentation timestamp. The GPU took 42.735 ms median and 77.910 ms at the 95th percentile. All draws exceeded 33.33 ms. The [timed test failed](Checks/Joined/Return.log). Neither a 30 Hz floor nor sustained 60 Hz presentation has been demonstrated. This limitation is separate from the 840-frame 60 fps recordings.

## How to reproduce the measurements

From the Source directory, run `python3 CheckAngles.py` to recompute the ranges, reversals and rotations from [04](Checks/Signals/04/Index.json) and [07](Checks/Signals/07/Index.json). Adding `--csv` writes [one row per film frame](Checks/Timeline.csv). The check compares every one of the 1,680 commands before sampling at 60 Hz. All bone transforms outside the two arms agree. All 36,960 sole observations match. During the slow approach on frames 93–248, both arms match as well.

The attack and release settings are part of the equipment fit. They can open the sword shoulder during standing and while coming to a halt on other routes, including [leftward travel](Checks/Joined/NativeJoin433.json). On the filmed route the clearance adjustment has no effect during motion. [The direction tests](Checks/Joined/Directions.md) distinguish the steady step from the handoff. In the seven additional central intervals the upper sword arm and blade turn less. The full change of speed can still increase blade pitch range when travelling left, backward or back right.

The [arm controller](Applied/OrraMetal/Game/Characters/Locomotion/CarriedStep.hpp), [equipment solver](Applied/OrraMetal/Engine/Rigging/Frontier/SideClearance.hpp) and [authored values](Applied/OrraMetal/Game/Config/Characters/Locomotion/traversal_config.json) are part of the 60 files under Applied. Those files are a review copy of the exact change to the joined game. Building requires the rest of the project. To verify the complete change and its inverse directly in this package, run `python3 Verify.py Metered Applied --after`. The [corruption checks](Checks/Joined/Injury433.log) show the failures detected when data were omitted, altered or reordered.
