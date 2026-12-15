# From sole contact to the shoulders

Nell hears the latch. Her back heel is already raised. She can press the ball of that foot into the stone, turn her ribs toward the sound, then let the heel settle as she decides to stay. The same opening can become a step if the front leg accepts her weight and the back boot releases. Build these as two outcomes of one preparation.

## What the existing pose establishes

The [Quiet rig](../nell_body_rig.py) uses two bones per leg for inverse kinematics. Each boot copies the orientation of its target. The [spine check](../check_nell_spine.py) measured less than 0.001 mm of drift at the boot bone endpoints over 192 frames. Those endpoints sit inside the footwear.

At frame 1 I sampled the evaluated `legL · Kid leather` and `legR · Kid leather` meshes in world space. The table gives the lowest vertex in each region relative to a reference plane at Z = 0. For each boot, project the ankle-to-bone-tip vector onto the horizontal plane and normalize it. Measure forward distance along that axis from the ankle.

| Region | Nell’s left | Nell’s right |
| --- | --- | --- |
| Behind the ankle | 0.00 mm | +94.21 mm |
| 100–160 mm ahead | +0.86 mm | −1.94 mm |

The right forefoot is the plausible pivot. Verify its small negative offset against the actual paving. The [thigh and calf controls](../nell_load.py) shape the costume. The shot supplies no measured forces, muscle activity or plantar pressure.

## Build the reusable skeleton

| Structure | Evidence and rig decision |
| --- | --- |
| Pelvis and hip | Fit the hip pivots to the [femoral heads inside the sockets](https://www.ncbi.nlm.nih.gov/books/NBK526019/). Track the iliac crests and sacrum as [pelvic landmarks](https://openstax.org/books/anatomy-and-physiology-2e/pages/8-3-the-pelvic-girdle-and-pelvis). Preserve socket spacing through weight shifts. [Biplane imaging of walking](https://pubmed.ncbi.nlm.nih.gov/42751931/) found small sacroiliac excursions, supporting a single pelvic ring for ordinary gameplay. |
| Knee | Preserve femur and shin lengths. Set the bend plane from the character’s flexed leg and carry it continuously through near-extension. Add a sliding patella and small flexion-dependent translations for close views. [X-ray tracking across six tasks](https://pubmed.ncbi.nlm.nih.gov/33094419/) found several secondary motions coupled to knee flexion. Keep axial rotation adjustable for turns and stairs. |
| Ankle and foot | [Dual fluoroscopy](https://pubmed.ncbi.nlm.nih.gov/27455417/) places more up-down motion at the ankle joint and more side tilt and twist below the talus. Give these separate controls. Add heel, inner and outer ball, and big-toe contacts. Let the arch yield under load. [Foot-loading experiments](https://pmc.ncbi.nlm.nih.gov/articles/PMC7423437/) support increasing forefoot stiffness with push-off effort independently of toe extension. Calibrate the visible bend to each shoe’s sole. |

## Animate the transfer

1. **Prepare.** From an even stance, try starting a right step. The combined centre of pressure can move briefly right as the body’s centre of mass starts left. Let the left knee soften. A [force-plate and muscle-recording study](https://pubmed.ncbi.nlm.nih.gov/27642280/) found that stance width affected the preparation. Shorten it when Nell already leans over her left foot.
2. **Accept and propel.** During double support the [leading leg can absorb energy while the trailing leg adds it](https://pubmed.ncbi.nlm.nih.gov/11747890/). Give each side its own load curve. Allow pressure to travel under a stationary sole. Release the heel before the loaded forefoot. In single support, let the [stance-side hip abductors](https://www.ncbi.nlm.nih.gov/books/NBK557509/) check the opposite hip’s drop.
3. **Turn.** Carry pelvic motion into the lumbar spine and allow the rib cage, arms and head to respond separately. Try the same turn with one arm held against the bodice. [Arm restraint changed the turning moment at the ground](https://pubmed.ncbi.nlm.nih.gov/19640879/) in a walking experiment. [Thorax and pelvis timing alone cannot identify trunk stiffness](https://pubmed.ncbi.nlm.nih.gov/30705368/). Expose bracing separately from rotation.
4. **Land.** Begin preparing the hips and knees before contact. For a quiet descent, let them continue flexing as the body slows. [Landing experiments](https://pubmed.ncbi.nlm.nih.gov/1548984/) found more energy absorption at the hip and knee in softer landings. Keep the gaze on the destination while the belt descends.

## Loads and visible tissue

For a physics pass, assign segment masses and include carried objects. In world coordinates the required sum of contact forces is `mass × (centre-of-mass acceleration − gravity)` when gravity and contacts are the only external loads. For each contact compute the [turning effect about the centre of mass](https://pmc.ncbi.nlm.nih.gov/articles/PMC10192365/) from the lever arm crossed with the force, plus the contact’s free moment. Include rail or ledge support when climbing. [Sharing a combined force between two feet requires assumptions](https://pubmed.ncbi.nlm.nih.gov/25239287/). Label inferred loads as estimates.

Keep joint angle, muscle effort and tendon extension independent. [Ultrasound during walking](https://pubmed.ncbi.nlm.nih.gov/11217891/) showed calf fibres holding nearly steady as tendon stretched and then recoiled. Shape the calf belly and Achilles separately. Allow opposed muscles to brace with little joint travel. [Inverse dynamics](https://opensimconfluence.atlassian.net/wiki/spaces/OpenSim/pages/53090079/How%2BInverse%2BDynami) gives net joint demands. Several muscle combinations can meet them.

[Skin and bone markers move relative to one another](https://pubmed.ncbi.nlm.nih.gov/22225853/). Anchor the shin ridge, let thigh tissue slide and compress behind a bent knee, then solve clothing against that surface. Pin the waistband, let the raised thigh pick up the skirt and let friction delay its release. Preserve clearance between layers through [cloth contact and self-collision](https://graphics.stanford.edu/papers/cloth-sig02/).

## Review in Blender and after export

- Compare a held pose, an aborted step and a completed step from the same start. Draw the active contacts, pelvis, sternum and head in front and side views. Mark the first frame each contact carries load and the last frame it stays planted.
- Track each planted sole patch in its supporting surface’s coordinates. Start with a 1 mm drift budget on rigid level ground. Report penetration separately. Exclude intentional pivots and slips from the stationary test. On wet stone compare tangential force demand with available friction before allowing a planted turn.
- Replay a stair descent and a landing at normal speed and frame by frame. Check knee flips, ankle clearance, garment intersections and settling after contact. Repeat on a character with different limb lengths and footwear. Refit contact points and joint centres before comparing timing.

## Articulated Yard boots

### Start and finish on the captured stance

The [Listening export](../export_yard_idle.py) records the armature after constraints. Across frames 97–288, the left ankle is at (4.70, −5.30, 9.90) cm and the right at (−2.20, 13.70, 9.90) cm in the character’s frame. The shoes turn outward. The measured ankle-to-boot-tip headings are −10° and +7°. The fitted leather orientation differs slightly from the boot bone, so the runtime uses the exported boot rotation. It also keeps the thigh and shin twist when adjusting the legs to the contact plane.

At either knee, take the angle between the hip-to-knee vector and the knee-to-ankle vector. Across the 192 samples the left leg flexes 22.64°–27.70° and the right 13.00°–17.28°. The left knee is visibly softer even though both shoes stay seated. Compare the two heels, forefeet, ankle positions and knee angles during the settled portions of each take. A knee angle alone cannot establish a planted boot.

In the first 60 frames of the Unreal Listening check with NV01, the solved ankles stayed within 0.001 mm of those rounded horizontal coordinates. The left ankle height ranged from 9.949 to 9.968 cm, the right from 9.952 to 9.955 cm. The left knee flexed 23.27°–23.65° and the right 14.08°–14.19°. These numbers describe the quiet stance. Measure the tread again through the first and last steps of the [walk](Locomotion.md#what-to-check-in-the-yard) to test release and recovery.

### Drive the tread and leather together

[Nell’s Blender rig and exporter](../nell_yard_feet.py) define the shoe in centimetres relative to the ankle. The NV01 file in `Content/Orra/nell_foot.orra` stores 25 landmarks and 9,664 weighted positions per side. The first five landmarks locate the heel, subtalar pivot, arch and the Achilles and tibialis attachments. Each ray has four landmarks. The hallux repeats the interphalangeal pivot in its record because it has only two phalanges. The remaining rays have separate proximal and distal interphalangeal joints. Reflected Y coordinates keep the big toe on the medial edge of either shoe.

The [foot solver](../../AliceSlop/Source/AliceSlop/OrraFoot.h) uses these landmarks, the exported weights and five sets of extension, curl and spread gains. `FOrraRig::FootControl[0]` controls the left shoe and index 1 controls the right. Per-ray `Extend`, `Curl` and `Fan` add degrees. `ArchLift` is in centimetres. `Inversion` adds degrees of hindfoot tilt. `Plantar` and `Dorsal` add to normalized muscle drive. Keep the toe cap coherent by distributing each ray’s influence onto neighbouring vertices.

Three cues have separate drivers.

* **Initial support.** Sample the lowest part of the posed tread around the heel and each metatarsal. Use the last solved clearances as feedback on the next frame. The heel pad yields, the dorsal side tightens during toe-up and the arch lowers once both ends carry load.
* **Push-off.** Raise the heel, then allow extension about the five metatarsal heads. Keep some digital flexion against the surface. The [toe torque study](https://pmc.ncbi.nlm.nih.gov/articles/PMC11744321/) distinguishes hallux and lesser-digit flexors. The fitted gains reflect the restricted movement available inside these boots.
* **Recoil.** The plantar fascia wraps at the extended hallux. The arch also responds to active muscle drive, following the distinction in [Farris and colleagues](https://pmc.ncbi.nlm.nih.gov/articles/PMC7423437/) and [Kelly and colleagues](https://pmc.ncbi.nlm.nih.gov/articles/PMC4277100/). The injected delays, pressure proxies and amplitudes are animation controls. They have no force calibration or measured EMG.

The [mesh binding](../../AliceSlop/Source/AliceSlop/OrraFlex.inl) evaluates the same deformation for rendered leather and the unique tread positions used by the leg solver. The first UE binding reported 2,618 unique left and 2,619 unique right tread positions. Both the Yard and city use the fitted tread. The city solver projects those samples against the local grade. A rail, split-level step or unsupported edge still needs its own surface checks.

The [walk test](../../Tools/check-yard-walk.py) requires a `YARD_FOOT` record per leg per frame. Read the six contact values first, followed by calf, shin, intrinsic and fascia response, arch excursion, hindfoot tilt, five MTP angles, hallux and fifth-toe flexion, and peak toe-box travel. Compare these with `YARD_TREAD` and `YARD_PLANT`. The contact model samples proximity to the support plane.
