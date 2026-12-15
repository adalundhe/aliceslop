# Nell · verifying the journey from Blender to the Yard

[Listening](../../Previews/Nell-Listening-Comparison.mp4) · [Footfalls](../../Previews/Nell-Yard-Walk.mp4) · [Turn](../../Previews/Nell-Yard-Strands.mp4) · [Glove](../../Previews/Nell-Glove-Comparison.mp4) · [Window](../../Previews/Nell-Window-Comparison.mp4)

Listening, Glove and Strands play at 60 fps. Blender is on the left. Each original 24 fps frame stays on screen for two or three frames, starting at the first 60 Hz tick on or after its timestamp. Unreal is on the right and contributes a new pose at every tick. Step by five ticks to compare simultaneous poses. Both sides retain their own lighting, framing and motion. The Blender hair study covers 52 source frames of a longer turn. Check the end of the standalone Yard clip for shoulder motion and hair settling.

## What crosses into Unreal

The Yard builds procedural mesh sections from evaluated Blender data in `Content/Orra`. It also consumes generated C++ control tables and texture maps. It does not use an FBX import, a Manny skeleton or an Animation Sequence for Nell.

| Import concern | What to inspect |
| --- | --- |
| Transforms and scale | `export_meshes.py` converts evaluated points to centimetres in a common basis. Check winding on mirrored parts, inverse-transpose normals and the local bind used by each surface exporter. Keep the original rig transforms intact. |
| Selection and smoothing | Exporters select the authored objects and material sections. Preserve corner normals, split UVs and the original Rest and Complexion charts. An automatic unwrap would invalidate the painted data. |
| Deformation | Read the evaluated controls, vertex offsets, weights, normals and strain. Check the published mesh after the last component transform. A skeleton alone cannot communicate the geometry node fields. |
| Shading | `nell_window_maps.py` bakes image channels. `Tools/materials.py` builds the engine graphs. Check each output connection, texture colour space and the material actually assigned to the submitted section. |
| Camera and lights | The optical export records the source lights, hair scattering parameters and display settings. The engine uses real-time area lights, virtual shadow maps and its own display transform. The yard has different surroundings and reflections. |

The two [FBX](https://www.youtube.com/watch?v=BwUgj_K4y-c&t=277s) [examples](https://www.youtube.com/watch?v=L7TQcaIKrqQ&t=46s) are useful for checking selection, scale and material wiring. One disables morph import and the other disables animation export. Neither represents the evaluated performance.

## How the body moves

The starting pose comes from the constrained [Listening rig](../Nell-Night-Listening.blend), frames 97 through 288. The planted left and right ankles have different forward offsets and outward angles. The hips accept unequal loads. The left elbow folds so the hand can settle across the waist. The right hand hangs lower. The initial 8 seconds have an authored sequence of attention shifts. The 12-second [Yard recording](../../Previews/Nell-Yard-Listening.mp4) continues past the handoff to the live controller.

The state transitions in `OrraAttention.h` select a new phrase at low influence, with waiting intervals, variation in tempo and a rule against an immediate repeat. The generator has a fixed seed for repeatable review. The same sequence of events can produce the same decisions. Walking, aiming and other actions can interrupt the performance. A change in eye target leaves the body supported. Both wrists, the pelvic axis, chest and foot targets use the same fractional frame. Breathing, gaze and the release of a planted foot have separate controls. See [intent and timing](Idle.md), [gait references](GammaMovement.md) and [contact measurements](Locomotion.md).

In the [Turn scene](../Nell-Night-Turn.blend) the skull starts first. The cervical segments respond in sequence, then eight thoracic segments follow. Use the full armature take for the head, torso and both shoulders together. Running a separate idle behind the head caused a sideways slide, particularly after the turn had finished. The 60 Hz study samples frames 129 through 236 at 24 Hz and holds the last pose while hair continues to settle. The upper thorax pin is the head of thoracic.01, below the neck pivot. The yoke fits to that point and the ribs, then distributes the remaining motion outwards to the sleeve seams.

## What owns each result

| Blender source | Transfer and Unreal consumer | Evidence and limits |
| --- | --- | --- |
| Listening and Turn armatures | `export_yard_idle.py` emits `OrraNightIdle.h`, `OrraNightTurn.h` and the saved standing lens with `-- --camera`. `OrraNellMotion.inl` converts absolute orientations to local joint rotations. | Check final component positions after the floor correction. Use the independent stage export to test the upper back and both shoulders. |
| Listening controls, face and neck | `export_window_motion.py`, `export_yard_performance.py` and `export_yard_neck.py` supply the control tracks, NP01 geometry, NC01 weights and NC02 bind offsets. `OrraNightSurface.h` samples measured skin, lips, eyes and teeth. `OrraLocalStrain.h` responds to posed area. | 95,735 complexion rows carry seven cervical shares plus the rigid head. NC01 recruits 2,730 vertices omitted by the old runtime selection. The published-section test probes four moving landmarks at full weight. It cannot certify the entire rendered face. |
| [Hand controls and glove](Hands.md) | Hand chart, skin fields, bind, gesture, stage and surface exports feed `OrraDigits.h`, `OrraKnuckle.h`, `OrraGloveBinding.h` and `OrraGloveSurface.h`. | Feed the raw direct inputs through the tendon response once. Keep the evaluated finger values for comparison. Verify bend channels on both hands. The dense 168-frame glove surface is specific to the left-hand study. Live movement retains the joint rig, fit, dynamic folds and strain. |
| [Foot rig](../Nell-Yard-Feet.blend) | `nell_yard_feet.py` generates NV01. The ankle, hindfoot, arch and five digit rays drive the fitted boot and its contact samples. | Compare heel and forefoot height, pressure, lift, displacement and planted footprint. Tendon and pad controls approximate a loaded foot inside a shoe. |
| [Hair](Hair.md) | `export_yard_groom.py` and `export_yard_drape.py` provide the curves and guides to `OrraNightDrape.h` and `OrraFibres.h`. | All 25,779 base curves plus 68,791 inner curves at every distance. The solver advances 1,103 guides at 120 Hz. Fibres follow moving guides with local offsets. Contact uses posed skin and moving body volumes. This is a reduced simulation. |
| [Cloth](YardCloth.md) and light | The game supplies breeze, water load, acceleration, shadows and light sources. `Tools/materials.py` builds the Unreal materials. NW01 contains sebum, retained rain and drift per hand vertex. | Scene lights, reflections, collision and exposure differ from Cycles. Check rendered transitions as well as source data. |

## Confirming surface transfer

Use the saved scene for each shot. Run `Art/check_nell_shaders.py` inside Blender with `-- --strict --log AliceSlop/Saved/NellYardListening.log` to follow connected sockets, packed images and submitted material sections. Check each visible part separately. Some sections change tessellation, especially skin on the hands and the curve groom. Their triangle counts cannot verify that the source data made it through. Run `Tools/check-nell-materials.sh` to check the saved graphs and sampled assignments, then `Tools/check-nell-transfer.py` to compare the exported data with the runtime records.

## Capture evidence

The [dry Quiet take](../../Previews/Nell-Yard-Quiet.mp4) follows the live idle for 16 seconds with the right hand free. Resting glances, eyelids, breathing and the hand phrase have separate clocks. A free right hand can sweep hair back past the clasp. A free left hand can flex the glove or brush the bodice. The shoulder and elbow solve from the current pose, and the fingers use the saved Glove performance. The moving wrist, palm and fingers collide with the guides. Motion, exertion and vigilance ease these gestures out. The camera stays close enough to resolve the eyelids, so the lower gestures may be outside the frame.

Run `python3 -B Tools/check-nell-quiet.py --self-test` and then repeat without the flag after recording. The capture check follows the pad through approach, contact, stroke and release. The contact count measures guide points touched in a simulation step. It cannot establish which individual rendered strands are visible in front of a finger.

For a lighting test, append `-YardLightStudy` to an offscreen `-YardFilm -YardListening -YardReview -YardNightRain` capture. This holds the opening pose after its normal warm-up. Under `Saved/NellReviewFrames/OrraYardListening`, `omitNone.png` is the full lighting setup. Each other `omit*.png` disables one emitter and lets the history settle for twelve frames. Pass the stills to `Tools/check-nell-planes.py`. The surface strips track skin vertices selected at the opening pose. They distinguish a lifted cheek hollow from a dimmer crest. Hair crossing a strip can change the reading. Compare the adjoining frames and check the profile in motion as well.

For Listening, the Blender modifier stack bends the neck before evaluating tissue. The NP01 exporter samples that result and removes the seven-bone neck motion from the flexible points before packing them. Unreal reapplies the motion once. The complexion has 67,187 moving and 28,548 static points. The neutral export stays independent. Run `python3 -B Tools/check-nell-topology.py listening --positions` after a fresh take. This compares the final posed vertices with Blender at seven times, including fractional source frames.

Use `python3 -B Tools/check-nell-planes.py` to compare raw renders at the four whole-frame pairs within those seven poses. It projects the same Blender points into both images and compares the two sides of the forehead, cheeks, lower cheeks, jaw and chin. An opening still or several stills can be supplied as arguments for a lighting trial. Hair can occlude projected skin. Check the images alongside the luma and red-green differences.

For eye motion, record both `--listening` and `--quiet` with `Tools/nell-yard-context.sh`. Run `python3 -B Tools/check-nell-aperture.py` and `python3 -B Tools/check-nell-quiet.py`. The first follows the final posed wet margins through closure, reopening and the release to live idle. The second checks gameplay attention and gesture timing. A recorded shoulder gesture may move the chest while the live facial controls continue independently. Lash roots and tips follow the authored lid deformation.

The evaluated head audit compares topology, posed points and projected landmarks independently of the lighting. `Art/check_yard_topology.py` supplies the reference samples. The skin and lips contain 188,586 and 135,346 triangles. The corneas contain 29,568 triangles. NT01 supplies the articulated tongue. Check the brows, wet rims, lashes, lips, teeth and skin as separate sections. Matching triangle counts alone cannot prove that the eyelids close at the right time.

NY01 drives the upper garment. Listening and Turn share a bind. Glove uses its own 51,557-site track all the way down to the belt, beginning at Glove frame 1. NS01 uses 111,785 points for six skirt layers. The Glove skirt has a separate pose that held through all 168 source frames. Garment shading follows the final surface. Use `check-nell-yoke.py` to detect use of a different take, a late pose override or a shifted belt.

`Tools/nell-match.sh` replaces each comparison and keeps one immediately preceding file in `Previews/Reviews/Previous`. Each recording invokes it once. No reference pixels enter the engine half. Use `check-nell-eyes.py` for the open-eye and blink intervals in the original Listening reference, `check-nell-crease.py --profiles` for the finger and `check-nell-pixels.py --previous` for all 1,030 pairs. The last command exits 1 whenever decoded halves differ. Use `check-nell-pairs.py --require-shadows` to reject a take with missing shadow pages. A marking queue warning concerns performance and is reported separately by Unreal.

The opening Listening phrase holds all 192 samples, including the final 1/24 second. At 60 Hz this means 480 samples with full source weight before the live transition. Player actions can still interrupt the gesture. `Tools/check-nell-idle.py --self-test` includes a late pose change at frame 478, the penultimate sample in the comparison. Inspect the remaining four seconds of the standalone recording for a release, pause and a different gesture.

Open [Nell's frame viewer](../../Previews/Nell-Compare.html) beside the comparison movies. At 60 fps Listening opens at frame 105. Use Eyes to follow the lid edge through frames 220 and 235, then switch to Mouth and jaw. The wipe compares the same part of the two renders. The version selector loads the previous recording at the same frame. Reload the page after replacing a movie.

### Distinguishing shadow loss from softness

During Listening pre-roll, keep Nell at the first exposure's position with the same surface water, camera and opening expression. Check the first two frames as well as the sustained look. A change in the camera or face during pre-roll can leave old samples in the eye reflections. For a lighting diagnostic, `Tools/nell-yard-light.sh listening --diffuse-only` disables specular reflections on the review take. Compare this with the ordinary preflight to distinguish a reflected light from an eye colour or eyelid problem.

Run `Tools/nell-yard-light.sh listening` and then `python3 Tools/check-nell-eyes.py --preflight` after changing one light. The short take uses the same five instants in both engines and writes only into the review directory. Compare the lit cheek, both upper lids and both sides of the nose. A key-side match can coexist with excess fill on the shadow side. Keep the same sampling settings between lighting trials.

The portrait uses `SSP_NellWindow` with the scale and RGB radii from both Principled shaders in `NellOptics.json`. Unreal applies its own Burley diffusion with a world scale of 0.1. The Blender scene uses Random Walk Skin. `Tools/nell-yard-light.sh listening --no-scatter` isolates the contribution of screen-space diffusion. Use this only for diagnosis. Check the saved material settings with `Tools/check-nell-materials.sh --graphs-only`. The hand has its own profile.

On `M_NellFace`, the Rest chart locates the lower lid. UV1.x carries signed area loss and UV1.y carries weather exposure. UV2.y holds concavity measured along the edges of the final posed surface. This lets the thin skin in a moving fold scatter less light while the surrounding cheek retains its own reflection. The graph check follows this input into opacity and roughness. `Tools/check-nell-topology.py listening` verifies the final mesh readbacks across all 480 authored samples. The pre-encode check uses the same test without requiring a local copy of the Blender dumps.

For the full film, run `python3 Tools/check-nell-eyes.py` without arguments. The diagnostic separates open eyes from blinks using the recorded controls. It measures brightness and contrast in the moving eye regions. The ratio of one-pixel to three-pixel differences tracks the change in edge definition when the overall brightness changes. Noise can inflate this ratio. Check the edge correlation and inspect closing and reopening frames too. A score on an open eye says little about motion blur on a closing lid.

Use `Tools/nell-yard-light.sh listening --detail` for a matched Unreal lighting diagnostic. The left image is Lit and the right uses the engine's diffuse and specular override. The override keeps roughness and normals but changes the specular strength too. Inspect the outline of the lids, hair highlights, seams and fabric relief. A dark patch visible only in Lit can come from the material. Check with the diffuse-only and scattering tests before changing exposure.

All three takes record at twice the reference dimensions on both axes. The comparison uses the original Blender PNGs and the corresponding Unreal frames before video compression. Listening uses the Night bicubic reduction. Glove and Strands use Lanczos. `Tools/check-nell-plates.py` compares the stream metadata and x264 options. `Previews/Nell-Yard-Face.mov` retains a native, 10-bit 4:4:4 crop of the Unreal capture before comparison downsampling.

## Repeatable checks

Run these commands at the repository root with the saved scenes and generated game assets available. Blender writes comparison exports to a temporary directory. A changed source must be re-exported deliberately.

```bash
blender=/Applications/Blender.app/Contents/MacOS/Blender
"$blender" -b Art/Nell-Night-Listening.blend --python-exit-code 1 -P Art/export_yard_optics.py -- --check
for take in Listening Turn Glove
do
  "$blender" -b "Art/Nell-Night-$take.blend" --python-exit-code 1 -P Art/check_yard_source.py || exit 1
done
Tools/test-mac.sh
Tools/nell-yard-context.sh --walk
Tools/nell-yard-context.sh --listening
Tools/nell-yard-context.sh --strands
Tools/nell-yard-context.sh --hands
ORRA_SCALE=176 Tools/nell-yard-context.sh --performance
Tools/check-nell-yard.sh
```

Use the check script after complete recordings. Generating PNG frames, comparing them and encoding video take substantial memory. Record the takes sequentially on a shared workstation. Each take has a numbered frame directory and a matching log under `AliceSlop/Saved`. The comparison CSVs in `Saved/NellReview` rank errors for inspection. Region averages alone cannot distinguish a lighting difference from a slipped joint.

1. Re-evaluate the saved scene. Check the control, armature, camera, cervical and hand records, including keyed channels that are currently zero.
2. Check expected exports and their structure. A new sidecar needs a declared consumer and a test. An absent file or changed topology invalidates the capture.
3. Check binding and activation. A successful import can leave the full groom hidden or a deformation at zero. Exercise the relevant distance, gesture and foot load.
4. Check the result after the last writer. Compare mesh landmarks, final arm and leg components, and deformed ground contacts. Negative controls include a shifted wrist, a doubled curl, a lost inner groom and a late lip override.
5. Compare the whole motion. Inspect the largest differences and both ends of each take. Recheck material behavior, local occlusion and apparent joint continuity at normal speed and in adjacent frames.
