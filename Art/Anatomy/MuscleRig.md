# Nell’s muscle rig and movement study

## What to inspect

Open [Nell-Muscles.blend](../Nell-Muscles.blend) and pose the armature. The source is the 101-bone body in [Night Listening](../Nell-Night-Listening.blend). The face, groom, original performance and surfaces stay in their own source scenes. The study has 112 lines of pull and 226 fitted muscle compartments. The [trunk](TrunkLayers.md), [upper limb](UpperLayers.md) and [lower limb](LowerLayers.md) studies describe measured volume, local thickness, modelling choices and limitations. The rig separates muscle surfaces, skeletal landmarks, fascia and bone-local attachment frames. The viewport fibre colours follow each compartment. Switch to material colours to examine the discrete regions. Select a mesh to see compartment volumes, middle depths, estimated force and timing in its custom properties. The [calibration tables](TissueCalibration.md) describe the cohorts and assumptions.

The [skeletal landmark model](../nell_muscle_landmarks.py) fits vertebrae, clavicles, scapulae, ribs, a pelvic ring, sockets, joint ends, digits and a skull to the Night bind. These analytical surfaces provide attachment and depth context. Ribs 8–10 omit the continuous cartilage bridge. The toes of the inspection skeleton follow the boot while the live Yard uses separate toe deformations. The study models the combined volume of each muscle group without resolving tissue contact. Adjacent shapes can overlap at large bends. Avoid using the display as a clinical atlas.


Rebuild the study and [runtime table](../../AliceSlop/Source/AliceSlop/OrraMuscleData.h) together from the project root with Blender in background mode and [nell_muscle_rig.py](../nell_muscle_rig.py). The generator reads the Night armature, validates both endpoints of each deforming path at rest and during a 16° lumbar bend, checks volume, resets the pose and writes both outputs. Make attachment edits in the generator or [axial profile](Nell.json) so the exported data and visible guides agree. Changes made only in the companion file are temporary.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Art/nell_muscle_rig.py
python3 -B Tools/check-nell-wiring.py --self-test
```

## Playing the captured movement

[The scrub-ready study](../Nell-Muscles-Motion.blend) opens on the crouch before the vertical jump. Select the viewport and press Space to play or scrub the timeline. Each Blender frame corresponds to the zero-based Yard frame plus one. The timeline markers label the movement tests. In the static study, the armature is free to pose.

Each hand has its own neutral orientation. [The replay](../nell_muscle_replay.py) fits the five base joints about the wrist to [Nell’s exported hand](../../AliceSlop/Source/AliceSlop/OrraHandData.h) and applies the recorded hand quaternion directly. Using the forearm orientation as the bind previously added part of the original posed wrist bend again. The bake checks the resulting wrist-to-middle-knuckle vector against the independent game endpoint on both sides.

[The replay script](../nell_muscle_replay.py) maps the final 26 trunk and neck markers and the 12 arm and leg points from an actual gameplay recording onto the original bone lengths. The shoulder and pelvic bars establish orientation. Twist between the four recorded trunk orientations is interpolated. Twelve recorded segment quaternions provide twist as the limb axes are fitted to the measured directions. Both boots use their own bind pitch. The head follows its final recorded quaternion. The shoulder blade tracks the moving clavicle at the shared socket. Individual finger and toe poses, facial motion and world travel remain outside this reconstruction. The fitting in the game makes the dressed torso longer and the neck segment shorter. Compare tangent directions rather than expecting the length of the fitted links on the original armature. This reconstruction is for inspection only. It cannot be selected as a gameplay animation.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b Art/Nell-Muscles.blend --python-exit-code 1 -P Art/nell_muscle_replay.py -- AliceSlop/Saved/NellSpringReview.log
Tools/nell-spring-study.sh --station
```

The [jump study](../../Previews/Nell-Yard-Muscles.mp4) places the root-relative Blender replay alongside a crop of the same 480 Yard frames. The two traces are measured forward inclinations in Nell’s facing frame. The difference between them shows when the upper body folds beyond the hip hinge. The zero line marks upright. The plot reads the live game angles, independently of the fitted Blender bone lengths. The replay stores the capture digest so a newer recording cannot silently supply the plot for an older action.

The small arc tracks the Yard actor from the first airborne sample to the first grounded sample. For a vertical jump the caption gives the height above the deck. All plots use the same scale. The standing, lateral and diagonal starts have a separate [Blender action](../Nell-Muscles-Starts.blend) and [synchronized film](../../Previews/Nell-Yard-Muscle-Starts.mp4). The profile swings to a front view during the pause before the side jump.

After the station 9 recording and study, run the following commands one at a time.

```sh
Tools/nell-yard-spring.sh --starts
/Applications/Blender.app/Contents/MacOS/Blender -t 1 -b Art/Nell-Muscles.blend --python-exit-code 1 -P Art/nell_muscle_replay.py -- AliceSlop/Saved/NellJumpStarts.log
Tools/nell-spring-study.sh --starts
python3 -B Tools/nell-jump-lineup.py
python3 -B Tools/nell-jump-lineup.py --distance
python3 -B Tools/nell-jump-lineup.py --changes
```

The [three profiles](../../Previews/Nell-Jump-Directions.mp4) show the standing forward jump, running leap and retreat. First air is frame 46 on all three. The 60 Hz samples play at their own speed. Use the full studies for the approach, recovery and game sound.

The [fixed-camera comparison](../../Previews/Nell-Jump-Travel.mp4) restores recorded root travel relative to first air. Amber marks launch and teal marks arrival. The barefoot study uses a floor reference fitted to the booted pose. Check sole contact in the game log.

The [previous and revised profiles](../../Previews/Nell-Jump-Changes.mp4) use the two station studies saved by the publisher. The command needs `rsvg-convert` for the two titles. Both inputs must be from the same 480-frame station script. [Changes](../../Previews/Nell-Compare.html#changes) opens at Yard frame 104.

## Skeletal registration

- The [NLM Visible Human Project](https://www.nlm.nih.gov/research/visible/visible_human.html) and its [3D CT segmentation](https://huggingface.co/datasets/BoneHub/visible-human-3d-models/blob/main/README.md) provide a full-body female anatomical reference. Follow the femora from the sides of the pelvis down toward the knees. Keep hip joint centers distinct from the lumbar origin. Treat gaps at the field-of-view boundary as missing scan data.
- The [Zygote female skeleton](https://www.zygote.com/poly-models/3d-female-systems/3d-female-skeleton) gives a second view of the rib cage, shoulder girdle and pelvis. Check the sternum, medial clavicles and free lower ribs separately. [NIH’s articulated pelvis](https://3d.nih.gov/entries/3dpx-014841) distinguishes the pelvic ring from the sockets. Use Nell’s measured joint centers for retargeting. No scan supplies her proportions.
- [Bruno et al.](https://pubmed.ncbi.nlm.nih.gov/25901907/) model individual thoracic and lumbar vertebrae and the rib cage. Keep all five lumbar and twelve thoracic joints in order. Drive each segment with the moments of paths that cross it. Attach the shoulder girdle to the moving thorax and solve the neck from the resulting transform. A single rigid chest pitch misses the changing curvature.

## Recruitment and motion

The [abdominal wall and thorax](https://openstax.org/books/anatomy-and-physiology/pages/11-4-axial-muscles-of-the-abdominal-wall-and-thorax) motivate two rectus paths from the pubic region toward the costal margin, opposite oblique diagonals, and lateral support between pelvis and ribs. Five long pairs and 15 short multifidus paths per side make 40 trunk spans. Six more paths wrap around the waist, each sampled along seven markers. They carry separate upper, middle and lower transversus activation and strain on each side. See [limb recruitment](LimbRecruitment.md) for the remaining 66, including supported holds.

| Reference | Consequence for the pose |
| --- | --- |
| [Female sprint MRI](https://pubmed.ncbi.nlm.nih.gov/36170567/) and [hip and leg anatomy](https://openstax.org/books/anatomy-and-physiology/pages/11-6-appendicular-muscles-of-the-pelvic-girdle-and-lower-limbs) | Keep hip extension, lateral pelvic support, adduction, knee extension and hip flexion distinct. Use loaded stance and swing to decide which side works. The study measures volumes, so it supplies no timing curves or force constants. |
| [Pelvic control in ballet](https://pubmed.ncbi.nlm.nih.gov/20058547/) and [dancers’ abdominal MRI](https://pubmed.ncbi.nlm.nih.gov/24113393/) | A supported trunk can have simultaneous opposed activity. Use coactivation to stiffen under load and release as the supporting leg lengthens. The MRI measures muscle thickness. The brace signal combines with region-specific drives on the six transverse paths. |
| [Twelve female ballet dancers jumping in neutral and turnout](https://pubmed.ncbi.nlm.nih.gov/27418231/) | The study reports lower-trunk forward inclinations around 18–20° during push-off. Compare the moving lower trunk with the pelvis and upper back separately. Those are task-specific segment measurements. Avoid setting every vertebra to that angle or forcing turnout on the Yard jumps. |
| [Initiating a ballet turn](https://pubmed.ncbi.nlm.nih.gov/29772411/) | Begin the turn against a loaded foot. Let the upper trunk and pelvis lead at different times. Keep the gaze on the path during travel. |
| [CD Projekt Red and Epic tech demonstration](https://press.cdprojektred.com/en/news/1778/cd-projekt-red-and-epic-games-present-the-witcher-4-unreal-engine-5-tech-demo-at-the-state-of-unreal-2025) | Use underlying deformation to drive the playable appearance. Nell uses an analytic reduced model. It does not train an ML Deformer, solve tissue contacts or simulate a full continuum of muscle and fascia. |

## Joints and force transmission

The [synovial joint classification](https://openstax.org/books/anatomy-and-physiology-2e/pages/9-4-synovial-joints) distinguishes free rotation of the shoulder and hip, flexion at the elbow and pronation along the forearm. [Three-dimensional measurements of dancers](https://pubmed.ncbi.nlm.nih.gov/27015006/) separate hip, knee and foot contributions to turnout. [Professional dancers landing in three foot positions](https://pubmed.ncbi.nlm.nih.gov/38934793/) show why the ankle needs a separate load response. These papers inform the degrees of freedom. They do not prescribe a single turnout angle for ordinary travel.

The Yard solves shoulder and hip orientation freely, then decomposes axial rotation about the solved forearm or shin. Forearm rotation can take a larger share than rotation at a flexed knee. Extension reduces the knee allowance. The reciprocal rotation at the wrist or ankle preserves the target point and orientation. This is kinematic coupling, with neither an explicit radius sliding on an ulna nor rolling articular cartilage. The head rotates over the moving cervical chain. The paired sternocleidomastoid responses contribute lateral flexion to voluntary turns while respecting recorded head motion.

The [motor solver](../../AliceSlop/Source/AliceSlop/OrraMotor.h) integrates separate command and stretch histories at 240 Hz. It applies time constants to activation and relaxation, solves the fibre velocity and tensile spring in the same step, and records elastic energy and positive eccentric power. The [ground model](../../AliceSlop/Source/AliceSlop/OrraGround.h) projects estimated bilateral extensor tension through effective levers to limit acceleration. It uses the same simulation state in the takeoff forecast. This is a reduced controller. It does not infer motor-unit firing, reconstruct individual neurons, predict injury or derive every movement from force alone. Player intent, authored movement phases, contacts and the Yard gravity of 13.6 m/s² still contribute. Braking here means absorbing work during active lengthening.

## Runtime and tests

[Trunk effort](../../AliceSlop/Source/AliceSlop/OrraYardTrunk.inl) follows ground support, acceleration, braking, turns, crouch, airborne phases, rolls, reaches and hand loads. [Muscle response](../../AliceSlop/Source/AliceSlop/OrraMuscles.h) integrates activation, uses last-frame normalized length and rate to moderate tension, and applies the character’s co-contraction term. [The spine](../../AliceSlop/Source/AliceSlop/OrraSpine.h) integrates the moments from the waist through the sternum. The resultant orientation and integrated position drive the upper body. Length changes expand or draw in the fitted waist. [The limb paths](../../AliceSlop/Source/AliceSlop/OrraLimbResponse.h) drive surface displacement and orientation around solved bones. Foot and palm constraints still take precedence over free movement. The limb paths do not predict the whole trajectory.

A 16° Blender lumbar bend shortens the left rectus to 0.927 and lengthens the left erector to 1.042 of rest length. A separate fixed-hip Unreal test at 0.9 bilateral abdominal excitation produced −8.81° at lumbar link 5, −16.26° at the sternum, and 6.12 cm forward travel of the column tip. These are tests of two different poses. The rates, stiffness, radii and attachment offsets are artistic estimates. The [movement checklist](../../Nell-Movement.md) tracks actual Yard results.

Inspect the rendered pose alongside the live markers. The numeric test in [check-nell-trunk.py](../../Tools/check-nell-trunk.py) uses facing-space joint orientations, the final skeleton after whole-body turns, and signed muscle contributions, stiffness and relative lengths at 60 Hz. It cannot certify cloth clearance or image quality.
