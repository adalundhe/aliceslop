# Nell’s limb landmarks and muscle activity

The same elbow angle can occur during a relaxed reach, a palm support or a loaded hang. The existing joint samples can anchor muscle paths. Estimating effort also requires the task, which side carries weight, and whether a contact is approaching, holding or releasing. The attachment and recruitment proposals below describe an animation model. No sensor measured Nell’s muscle forces.

## What reaches the Yard

Use the [Yard rig](../nell_yard_rig.py) and the [Listening and Turn exporter](../export_yard_idle.py) as the registration reference. In actor space use centimetres, X forward, Y right, Z up. Side indices 0 and 1 mean Nell’s left and right. For the following bind positions use `s = −1` on the left and `+1` on the right. Apply the exporter’s fitted bases once. Blender’s side sign and the foot’s medial coordinate have different meanings.

| Chain | Centres in actor bind space | Exported orientation |
| --- | --- | --- |
| Arm | Shoulder (−1, 15.75s, 135.6), elbow (−3.88, 21.915s, 107.7), wrist from the fitted hand | Upper arm, forearm and hand |
| Leg | Hip (0, 8.8s, 86), knee (1.2, 8.8s, 49.3), ankle (−0.8, 8.8s, 10), boot tip from the evaluated bone tail | Thigh, shin and boot |

The exporter saves absolute rotations for these segments, pelvis and chest. It checks forward kinematics to 0.03 mm and planted ankle drift to 0.02 mm for those takes. The boot tip is inside the footwear. Verify ground contact on the sole. The [axial chart](Nell.json) uses millimetres relative to the pelvis and positive Y left. Follow the [axial exporter](../export_yard_axial.py) for its own rotation, reflection and scale.

* [Foot export](../nell_yard_feet.py) `NV01` records 25 ankle-local points per side. Heel, subtalar joint, arch, Achilles and tibialis anterior precede five four-point toe rays. Positive local Y is medial. The hallux repeats its single interphalangeal point. Keep the existing [calf, shin, intrinsic and fascia response](../../AliceSlop/Source/AliceSlop/OrraFoot.h) as a single drive for the boot.
* [Hand registration](../export_yard_hands.py) fits five four-point chains to the skin. The thumb repeats its last sample. Listening carries flexion and spread controls. Preserve the [existing finger solver](../../AliceSlop/Source/AliceSlop/OrraDigits.h) and its contact. Neither the repeated thumb nor hallux entry adds a joint.
* These exports supply no independent scapula, patella, fibular or paired radius and ulna transforms. A clavicle ending at the shoulder gives a direction. It cannot determine scapular tilt. A line through elbow and wrist cannot determine forearm twist.

## What the captured poses establish

I inspected `AliceSlop/Saved/NellReviewStation3.log` through `NellReviewStation9.log` at 480 frames per station. These counts describe the logs at review time. The [pose writer](../../AliceSlop/Source/AliceSlop/OrraNellMotion.inl) and [final assembly](../../AliceSlop/Source/AliceSlop/OrraArt.cpp) sample different stages.

| Record | Rows | Interpretation |
| --- | ---: | --- |
| `YARD_REST` | 3,360 | After the frame and Listening weight, read four triples of XYZ points in order, left arm, right arm, left leg, right leg. Final joint positions subtract the actor position and retain yaw and the common floor correction. |
| `YARD_JOINT` | 13,440 | World wrist or ankle before common lift, unsigned bend and rotation summaries. Quaternion travel magnitudes cannot recover rotation axes. |
| `YARD_HAND` and `YARD_DIGITS` | 6,720 each | One final skin vertex per side and three flexion values each for index through little finger. Thumb contact, palm pressure and full skin strain remain unobserved. |
| `YARD_SUPPORT` | 60 | Station 6 samples palm support and wrist error. The support weights have no force calibration. |
| `YARD_FOOT`, `YARD_TREAD`, `YARD_PLANT` | 0 | These station runs omitted the extra joint diagnostics. Enable `-YardRig` in a recorded study and include a loaded plain walk for plant rows. |

For every `YARD_REST` chain I measured the two successive Euclidean distances. Both sides held the same lengths to three decimal places across the sample, **28.718 cm upper arm, 22.942 cm forearm, 36.720 cm thigh and 39.351 cm shin**. These constrain bone scale. They leave muscle path length, volume change and support effort unresolved.

## Attachment plan

Fit attachment offsets in each bone’s bind frame. The [open lower-limb anatomy tables](https://openstax.org/books/anatomy-and-physiology/pages/11-6-appendicular-muscles-of-the-pelvic-girdle-and-lower-limbs) and [upper-limb tables](https://openstax.org/books/anatomy-and-physiology-2e/pages/11-5-muscles-of-the-pectoral-girdle-and-upper-limbs) identify the bones. [Rajagopal and colleagues, figure 1 and model description](https://pmc.ncbi.nlm.nih.gov/articles/PMC5507211/) demonstrate body-fixed points, wrapping and distinct lower-limb muscle paths. Their upper body uses joint torques. None of those sources provides coordinates fitted to Nell.

| Articulation | Proposed landmarks and paths | Check on Nell |
| --- | --- | --- |
| Hip | Gluteus medius from lateral ilium to greater trochanter. Gluteus maximus from posterior pelvis to femur and iliotibial tract. Iliacus and psoas converge on the lesser trochanter. | Separate stance-side pelvic balance from extension and swing flexion. Anchor psoas to the lumbar chain. |
| Knee | Vasti from femur and rectus femoris from pelvis route over the patella to tibial tuberosity. Medial hamstrings reach proximal medial tibia, biceps femoris reaches fibular head. | Fit a moving anterior patellar guide. Keep the two-joint rectus and long hamstrings sensitive to hip angle. |
| Ankle and toes | Gastrocnemius starts above the knee on femur, soleus on tibia and fibula. Both load the Achilles at the calcaneus. Tibialis anterior runs to medial cuneiform and first metatarsal. | With a fixed ankle, bending the knee should change gastrocnemius length more than soleus. Feed existing heel and ray landmarks through roll-off. |
| Shoulder girdle | Serratus anterior from ribs to medial scapular border. Trapezius from skull and spine to clavicle and scapula. Deltoid from clavicle, acromion and scapular spine to humerus. | Separate sternoclavicular motion, scapular glide and humeral elevation. Mark a derived scapular frame as estimated. Preserve the socket. |
| Elbow and forearm | Biceps from scapula to radial tuberosity, brachialis from humerus to proximal ulna, triceps to olecranon. Only the long triceps head crosses the shoulder. | Resolve flexion separately from pronation and supination. Track radial rotation about the ulna with the final hand and forearm frames. |
| Wrist and fingers | Route superficial and deep finger flexors across the palm side of the wrist to middle and distal phalanges respectively. Give the thumb its own path. | Keep a grip active during a stationary hold. Measure palm and fingertip contact independently of wrist angle. |

## Recruitment evidence and limits

These are published measurements and model references. The timing cues are proposals for Nell. Surface electromyography (EMG) describes sampled electrical activity. It supplies neither tissue displacement nor a universal animation gain.

| Primary evidence | Application and limits |
| --- | --- |
| [Five female ballet and seven modern professionals performing demi-pliés](https://pubmed.ncbi.nlm.nih.gov/8052117/) showed midcycle activity in both measured vasti throughout the trials and a tibialis anterior peak in 97% of trials. [Seven female ballet dancers balancing on tiptoe](https://pubmed.ncbi.nlm.nih.gov/26618330/) showed coordinated forefoot, ankle and knee motion with coactivation. | Carry shin and knee activity through the lowest point even as velocity reverses. Couple forefoot balance to the leg. Neither stage turnout nor tiptoe height transfers directly to boots. |
| [Three sauté variations, three trials each in one experienced woman](https://ojs.ub.uni-konstanz.de/cpa/article/view/676) showed frequent preactivation before landing. [35 women dancers and 20 women basketball players dropping from 45 cm](https://pubmed.ncbi.nlm.nih.gov/23015996/) differed in leg stiffness but showed similar knee stiffness and no significant overall EMG onset or magnitude difference. | Prepare the expected landing side before impact. Permit active lengthening while the knees yield. The pilot cannot set a universal lead time or a dancer-specific activation multiplier. |
| [Running at 3.7 m/s in 20 women and 20 men](https://pubmed.ncbi.nlm.nih.gov/22948078/) showed higher peak and average gluteus maximus activity in the women. [College soccer athletes, 20 women and 20 men, figures 4–6](https://pubmed.ncbi.nlm.nih.gov/18345337/) showed phase-dependent differences during sidestep cuts. | Give hip extension, lateral support and knee coactivation independent preparation and loading phases. Calibrate against Nell’s support, speed and change of direction. |
| [Professional ballet rehearsal and performance](https://pubmed.ncbi.nlm.nih.gov/3237792/) sampled trapezius EMG. [Twenty women in competitive ballroom dance](https://pubmed.ncbi.nlm.nih.gov/23752282/) had no significant group differences in the reported neck and upper trapezius comparisons. | Separate shoulder carriage from elbow and wrist effort. These studies give no isolated ballet arm or grip timing. |
| [37 professional women volleyball players](https://pubmed.ncbi.nlm.nih.gov/30100280/) performed supported knee push-ups with bilateral serratus and trapezius recording. [Eight national-level women swimmers, figure 2 and table 5](https://pmc.ncbi.nlm.nih.gov/articles/PMC12328436/) showed shifts in triceps, anterior deltoid and latissimus timing across breathing protocols. | Let palm support, upper-arm effort and breathing vary independently. Neither exercise establishes a vault force or contact duration. |
| [Nine women and 13 men hanging from 20 and 30 mm holds](https://link.springer.com/content/pdf/10.1007/s00421-026-06284-9.pdf#page=1) sustained near-isometric forearm demand. Similar endurance times accompanied different EMG changes. | Hold forearm activity through a stationary hang. Joint speed alone would incorrectly relax the grip. |

## What the limb pass now does

The [Night muscle study](../nell_muscle_rig.py) supplies the [generated points and radii](../../AliceSlop/Source/AliceSlop/OrraMuscleData.h). Each side has seven paths for the leg and six for the arm. The [limb response](../../AliceSlop/Source/AliceSlop/OrraLimbResponse.h) checks the original span lengths and fits upper and lower attachments separately using the shortest rotation between corresponding Night and Yard segments. Hand and boot offsets retain their anatomical direction at the terminal pivot. Rest length for motion is the distance between the fitted ends. The lumbar reference in Yard bind space is (0, 0, 99) cm.

The [pose solve](../../AliceSlop/Source/AliceSlop/OrraNellMotion.inl) carries the bodice pivot through the same translation and rotation as the rest of the body during a roll. The [assembly call](../../AliceSlop/Source/AliceSlop/OrraArt.cpp) samples the same curved spine centres and rotations as the `YARD_AXIS` positions. For each trunk attachment subtract its Night bone head from the Night origin, rotate that offset by the corresponding solved frame and add the current bone head. Pelvic sites and latissimus use index 0, iliopsoas uses index 2 (`lumbar.03`) and serratus uses index 8 (`thoracic.09`). The shoulder and hip can then move independently of those origins. Sampling is independent of draw order and recording flags.

[Limb binding](../../AliceSlop/Source/AliceSlop/OrraFlex.inl) passes the maximum observed heel and toe contact. The receiving boot starts preparing during the final 0.16 s of predicted descent. That window follows the Yard stride handoff and is an animation choice. The selected vault palm needs both its support window and a nearby wrist. Hanging uses grip proximity and low wrist speed. Each drive combines task effort with the change in its own length and a bounded radius response. Activity persists at zero shortening speed. The [Blender garment masks](../nell_load.py) distribute motion on sleeve and free leg fabric. The final mesh update also turns the local shading frame.

These are straight spans with a shared collar approximation for scapular motion. Patellar wrapping, separate calf heads and radius–ulna rotation remain outside this model. The current limb pass changes garment shape. It cannot determine joint torque, effort in newtons or individual muscle volume from the film.

## Evidence and outstanding checks

At station 9, frame 58 with zero yoke blend, the previous shoulder-relative calculation placed the left latissimus origin 9.215 cm from the waist. Recomputing the same logged frame using the waist centre and rotation gives 5.713 cm, equal to the bind offset. This is a calculation from the earlier log. The bilateral regression moves each socket 6 cm against a bent, rolled trunk and checks all three resulting span lengths against the independently transformed bone offsets.

A separate calculation read all 12 generated joint centres and 26 paths. The largest difference between the stored Night rest length and the distance between its endpoints was 1.12 × 10⁻⁸ cm or less. At the [two synthetic stocking probes](../../AliceSlop/Source/AliceSlop/OrraTraversalTests.inl), removing the loaded vastus contribution predicted 0.375 mm left and 0.370 mm right displacement changes, with first-order shading rotations of 0.00227 and 0.00223 radians. These probe estimates are independent of a rendered capture. The earlier station logs predate the new limb drive.

1. Transform each attachment with its final segment orientation and pivot. Sum the distances between successive path points, including moving guides. Report length relative to bind, shortening rate per second, support and estimated activity separately. Reject a missing frame or zero bind length. Exclude repeated digit markers from segment normalization.
2. For a chain A–B–C, use the angle between B−A and C−B, with zero at straight extension. Clamp the normalized dot product before taking its arccosine. Log the bend plane and full segment rotations for signed motion and twist. Repeating the pose after translating, yawing or lifting the entire actor should leave lengths unchanged.
3. Record each side through preparation, push, flight, landing, recovery, palm support and hang. Compare equal joint angles under load and at rest. Check that the final skin or clothing vertices and normals respond while bone lengths and planted contacts hold. Disable one drive in a negative test and require the corresponding surface check to fail. Existing station rows alone cannot verify that response.
