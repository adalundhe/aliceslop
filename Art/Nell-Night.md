# Nell on watch

## Complexion

[Revised clip](../Previews/Nell-Night-Window.mp4) · [Matched stills](../Previews/Nell-Night-Skin.png) · [Moving comparison](../Previews/Nell-Night-Skin.mp4) · [Original clip](../Previews/Nell-Night-Window-Previous.mp4)

Both comparisons have the original Window skin on the left. Use the still to judge the material alone. Both sides are native crops from frame 155, with 105 Cycles samples at 1600 × 1496. The short movies use the same performance and softened lighting. The older movie has 40 samples at 912 × 856. The new one has 56 samples at 1368 × 1284. The comparison enlarges the older crop to match.

Use [Open Nell Listening](../Open%20Nell%20Listening.command) and find **N → Nell → Performance → Complexion**. All five controls support keyframes. Their values live on **Nell · Exposure** in the saved files. The numbers below are artistic settings for the station shot.

| Control | Value | Where to look |
| --- | ---: | --- |
| Warmth | 0.91 | The undertone shared by the cheek, chin and lip edge |
| Flush | 0.65 | Local colour around the cheekbones, nose, mouth and lids |
| Surface relief | 1.36 | The transition from light to shade across the cheek. Excess makes it look pitted. |
| Film | 1.44 | Small reflections over oiled or rain-exposed areas. The wet inner lip has its own control. |
| Scatter | 1.16 | How much of the skin and lip response comes from subsurface scattering |

The [material](nell_complexion.py) stores three-dimensional positions in millimetres on the undeformed head and lips. The colour variation, moisture coverage and surface relief sample those coordinates as the mesh moves. The original maps still supply pores, freckles and strain response. The additional bump changes the surface normal in Cycles. It leaves the sculpt and silhouette intact.

For another face, fit the regional masks in `map_regions` to its own expression landmarks. Check the two materials where the lips join the face. The [scene test](check_nell_complexion.py) verifies that both sides share the same fields, follows them through sampled poses, and exercises the controls. To regenerate the comparisons, run `Tools/nell-night.sh --light`, then `Tools/nell-night.sh --window`, then `Tools/nell-skin-compare.sh`. Keep the two Window-Previous reference files unchanged.

## Platform window

[Same pose, two lighting setups](../Previews/Nell-Night-Light.png) · [Full portrait](../Previews/Nell-Night-Window.png) · [Face in motion](../Previews/Nell-Night-Window.mp4) · [Tied hair in motion](../Previews/Nell-Night-Strands.mp4) · [Rear detail](../Previews/Nell-Night-Strands.png)

Compare the old setup on the left with the new one on the right. Both use frame 155 of [Listening](Nell-Night-Listening.blend), the same strands, camera, exposure and 105 samples. Look at the transitions across the bridge of the nose, the lower lid and the cheek. Check the lower lip and the reflected window in both eyes as she turns. The older performance videos below predate the lighting change.

In [the light setup](nell_window_light.py), the window grew from 19.6 × 56.5 cm to 73.5 × 102 cm. The warm lamp grew from 14 × 24.7 cm to 47 × 69 cm and dropped from 15.6 W to 11 W. This spreads the reflection on the collar and softens the shadow at the hairline. The sky and paving lights are also broader. The station stays dark.

In the Shader Editor, find **Nell · Reflected window** on **Complexion** and **Vermilion**. The first multiplier retains 43% of the earlier coat weight on the skin and 66% on the lips. **Nell · Skin response** then varies film coverage across the face. The cornea keeps its own material. The lighting comparison uses the current skin shader on both sides and resets the window multipliers with the earlier lights on the left.

From the project root, run `Tools/nell-night.sh` with one option per call. Use `--light` for the comparison and portrait, `--window` for frames 140–199, `--strands` for the rear detail and `--macro` for frames 129–180 of [Turn](Nell-Night-Turn.blend). The two close movies are separate performances. Use `--turn-build` to regenerate Turn from Listening before `--turn` for the wider motion. Save edits separately before rebuilding. Run `Tools/check-nell-night.sh --media` to verify the encodes. See the [strand notes](Anatomy/Hair.md) for dynamics checks.

## Watch performance

[Watch the take](../Previews/Nell-Night-Watch.mp4) · [Compare resting intent](../Previews/Nell-Night-Intent.png) · [View three moments](../Previews/Nell-Night-Attention.png)

Nell is waiting to find out if someone has followed her onto the platform. She has picked an arch from which she can see the stairs. The acting choice is that she would rather see someone first than be seen looking. This gives her a reason to keep her gaze still, to glance with her eyes before committing her head, and to look back once.

The comparison holds frame 53. Both halves have the same target, head pose, breathing, lens, lights and render settings. The facial contribution of **Resting intent** is zero on the left and one on the right. Look at the little difference in lid support, inner brow height and the corners of her mouth. The three separate movie frames are 53, 91 and 136 in time order.

## Direct another take

Open [Open Nell Watch.command](../Open%20Nell%20Watch.command) on macOS. In Blender, hover over the 3D Viewport and press **N → Nell → Attention**. The [saved scene](Nell-Night-Watch.blend) also plays as native keys without the sidebar. Use the launcher for the directing tools. Save your edits to a new file to keep them separate from future builds.

1. Set **Seed** to 16 and choose **Generate from this seed** for the filmed performance. With the provided targets, priorities and timing she watches the arch, notices the stair at 3.43 s, listens at 4.12 s, returns to the arch at 7.63 s and settles at 9.04 s. Blinks have a separate schedule.
2. Try **5**. She stays on the arch for all twelve seconds. Several decisions pass without an entry gesture. The body keeps recovering and the eyes blink twice. Use **Try next seed** to explore other choices.
3. Under **Sight lines and cues**, move a target or change its priority. To direct a specific moment, go to frame 50 and choose **Mark cue for door**, then generate. The marker stays editable. Delete the cue and generate to remove it. With the original controls and seed 17, this turns her toward the door just after two seconds. A cue inside the first 0.47 seconds of a state change is ignored. Keep one cue per frame.
4. The generator copies the existing actions on facial, posture, hand effort and fixation controls. It replaces the generated channels on the copies. Prior actions are retained in the file. Hand-authored trims outside those channels stay active. Only generated state markers are replaced. The footage uses frames 1–288 at 24 fps. Frame 289 is a boundary sample. Watch has no forced return to its starting pose.

For a continuous preview use [Open Nell Rig.command](../Open%20Nell%20Rig.command) with the [unkeyed rig](Nell-Night-Live.blend). It opens with the resting expression. **Apply resting intent** sets the facial defaults and gaze on this rig. **Start live attention** arms the controls. Play the timeline and try **Look toward rail**. The preview carries its decision history across the end of the range. Changing the seed takes effect on restarting. A backward scrub advances the live simulation by one tick. Use a generated take for frame-accurate scrubbing. **Stop and restore pose** returns the controlled inputs to the values they held before preview. Stop before saving or manually keying those inputs. Live preview requires the four input objects to be unkeyed.

| Control | What to watch |
| --- | --- |
| Resting intent | How much guarded asymmetry survives a hold |
| Reaction | Strength of the brief recognition response, cheek engagement and release |
| Head follow | How much the chin, neck and head follow the eye movement |
| Dwell | Multiplier on the time until the next decision. Higher gives her more time. |
| Stay | Greater weight for continuing the current state. A repeated choice extends the hold. |
| Priority | Relative weight when choosing a new location. Recently checked points lose weight. |
| Cue threshold | Minimum strength of an incoming cue. The sidebar sends full strength. |
| Seed | Reproduces the decisions for a given set of inputs |

The [decision graph](humanoid_attention.py) chooses between Watch, Locate, Inspect, Listen and Recheck. Execution is event-driven. Recheck remembers the preceding target. The [Blender adapter](nell_attention.py) separates the eyes, lid support, blink, lip seal, hand tension and head follow in time. Both eyes aim at one world point. For a new character, replace the four targets and calibrate the head axes and response strengths before changing the probabilities. The world targets stand in for environmental cues. There is no scene perception, sound analysis or Unreal runtime connection in this study.

## Other review files

In [Listening](Anatomy/Idle.md), the footstep is an acting cue in a silent eight-second shot. Use [Open Nell Listening](../Open%20Nell%20Listening.command) to edit the saved keys. The original Standing and Watch actions remain available separately.

The earlier [hair comparison](../Previews/Nell-Night-Hair.mp4) shows the previous motion on the left and the gravity study on the right. [The detail pass](../Previews/Nell-Night-Hair-Close.mp4) shows the full eight seconds before resizing. To rebuild the comparison after rendering Listening, run `Tools/nell-night.sh --hair-compare` with the earlier PNGs in `AliceSlop/Saved/NellRain/BeforeDrape`.

| What to inspect | Review | Editable asset |
| --- | --- | --- |
| Lip compression, release and skin continuity | [Three seconds of speech](../Previews/Nell-Night-Lips.mp4) · [Two angles](../Previews/Nell-Night-Lips.png) · [Lip tissue controls](Anatomy/Lips.md) | [Dialogue](Nell-Night.blend) |
| Eyes leading the turn, weight transfer and different arm timings | [Full figure](../Previews/Nell-Night-Listening.mp4) · [Close-ups](../Previews/Nell-Night-Listening.png) · [Silhouettes](../Previews/Nell-Night-Silhouette.png) | [Listening](Nell-Night-Listening.blend) |
| Rest after effort, shoulder height, planted feet | [12 seconds](../Previews/Nell-Night-Standing.mp4) · [8-second loop](../Previews/Nell-Night-Idle.mp4) | [Standing](Nell-Night-Standing.blend) |
| Wrist roll, closure and glove folds | [Seven seconds](../Previews/Nell-Night-Glove.mp4) · [Joint detail](../Previews/Nell-Night-Joints.png) · [Rest](../Previews/Nell-Night-Hand.png) · [Spread](../Previews/Nell-Night-Spread.png) · [Fist](../Previews/Nell-Night-Bent.png) · [Two fingers free](../Previews/Nell-Night-Independent.png) | [Glove](Nell-Night-Glove.blend) |
| Speech and skin response | [Dialogue](../Previews/Nell-Night.mp4) · [Portrait](../Previews/Nell-Night.png) · [Expression comparison](../Previews/Nell-Night-Expression.png) · [Dust around the lips](../Previews/Nell-Night-Specks.png) | [Dialogue](Nell-Night.blend) |
| Curve through the torso and neck | [Front and profile](../Previews/Nell-Night-Spine.mp4) | [Mechanics](Anatomy/Mechanics.md) |

Standing uses a separate authored look sequence. Its recovery occupies frames 1–96. The last eight seconds form the reusable body loop. Watch reuses the physical recovery with a separate, generated performance. The two shots have different eye and hand timing. The earlier [breathing study](../Previews/Nell-Night-Breath.mp4) is a baseline. Rendering that angle again uses the current Standing performance.

The standing and idle movies use the same 1316 × 1680 source frames. The previous 564 × 720, three-sample proof lost detail even when the rain was hidden. The new portrait and standing renders use 24 Cycles samples, a fixed sampling seed, stationary lighting, no optical flow and no motion blur. [Platform rain](nell_station_rain.py) is geometry in three background layers. It has no refractive sheet in front of the lens. Inspect facial detail in Watch at 1280 × 1196. The full-body framing puts fewer pixels across her eyes.

## Pose the character

- **Facial response** adjusts the contribution of the mixer. **Eye and cheek**, **Corner** and **Articulation** provide 45 independent gains and 45 trims. Use the paired controls to tune one side at a time. A lift at the mouth corner can still engage a cheek and a loaded lower lid. Speech, brow effort and the skin response retain their own controls. **Neutral face** uses the stored defaults, including Nell’s current resting intent on Live. See [Face](Anatomy/Face.md).
- **Stance**, **Head and neck**, **Spine tension** and **Shoulder girdle** separate bending, tilt, load and breathing. The spine uses five lumbar and twelve thoracic links, followed by seven cervical links and a skull cradle. In the [spine review](../Previews/Nell-Night-Spine.mp4), compare the opening curve with the animated one from both angles. For edited posture on Live, key first, use **Chest and arm timing → Bake arm response**, then **Bake follow-through**. See [Upper body](Anatomy/UpperBody.md).
- **Hand closure** controls a coordinated fist, four separate curls, thumb clearance and thumb wrap on each hand. Use [Open Nell Hand](../Open%20Nell%20Hand.command) to scrub the gesture. In the unkeyed Live file, try **Fist** from 0 to 1 with the individual joint trims at rest. **Wrist and hand** and the **tendon response** groups add finer control. See [Hands and leather](Anatomy/Hands.md) for the joint folds and fit checks.
- **Exposure** controls rain, oil and coal smoke. The separate **Dust specks** control belongs to the dialogue asset. The mask follows the actual vermilion boundary. Skin, hair, leather and fabric use their own responses. The [groom](Anatomy/Hair.md) combines lock controls with 762 independently integrated free strands of 28 points each. Wet clumping and contact are approximations. Regenerating attention retains the existing secondary animation. Large pose or wind changes need a separate follow-through bake. The live attention preview does not run a hair or cloth solver on every frame.

## Reproduce and test

Use Blender 5.3.1, Python 3, FFmpeg and ffprobe. Listening also uses a C++17 compiler (clang++ or CXX) and about 2.4 GB of temporary storage for the projected surfaces. With existing platform and fibre frames from the saved take, use `Tools/nell-night.sh --hair-resolve` to run tracking and encoding, or `--listening-encode` to reuse the resolved locks. The launchers accept a BLENDER environment override. From the project root the following commands rebuild derived files. Keep a copy of custom edits first. The scripts write to Art, Previews and AliceSlop/Saved/NellRain. No install or persistent Blender registration is needed.

```sh
Tools/nell-night.sh --upstream
Tools/nell-night.sh --build
Tools/nell-night.sh --watch-render
Tools/nell-night.sh --intent
Tools/nell-night.sh --glove
Tools/nell-night.sh --listening
Tools/nell-night.sh --lips
Tools/nell-night.sh --silhouette
Tools/nell-night.sh --render
Tools/nell-night.sh --stills
Tools/nell-night.sh --spine
Tools/check-nell-night.sh --rig
Tools/check-nell-night.sh --media
```

Start at **--build** if the Station and Standing sources already exist. Use **--watch** or **--standing** to encode existing frame sets. The [graph checks](check_attention.py) run separately with Python. The [Blender checks](check_nell_attention.py) compare the target with the two actual pupil directions, exercise the live cue and restore path, test both hands and create an alternate take in memory. These checks cover mechanics. Whether a held expression conveys Nell’s character still calls for a viewing at normal speed.
