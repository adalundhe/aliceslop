# Where Nell loses weight on screen

**The stop needs a planted boot.** In a flat-ground replay, the right boot slid 10.69 cm in 0.15 s while touching the pavement. The camera hid the soles.

## Footage inspected

I sampled local copies of the three supplied clips. The YouTube pages were unavailable. Video Understanding read the shorter clips. I used FFmpeg for the long AV1 clip after the connector failed to decode it. These samples show performance choices. They cannot establish muscle forces, response times or absolute distances.

| Source and samples | Observation and limit |
|---|---|
| [Shadows, 30.00–31.87 s](https://www.youtube.com/watch?v=kGpSWJfX7is&t=30s), 7.5 Hz | Head and trunk pitch over the covered stack, knees gather at 30.40, torso stays low through 30.80. The arms alternate again as the legs separate and the coat trails. Lumber hides one hand. |
| [Shadows, 208.0–211.8 s](https://www.youtube.com/watch?v=kGpSWJfX7is&t=208s), 5 Hz | Shoulders turn away at 208.8. Steps carry across the roof, then down the far slope. The camera exaggerates the turn. Roof courses and the moving shadow clarify travel. |
| [Shadows, 686.0–692.8 s](https://www.youtube.com/watch?v=kGpSWJfX7is&t=686s), 5 Hz | Low departure at 687.8, knees gather, arms open. Contact dips below frame at 688.8. The trunk rises by 689.6, arms settle lower. This is recovery after a drop. |
| [Shadows, 10.8–13.0 s](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=10s), 5 Hz, [58.4–61.15 s](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=58s), 4 Hz | Head drops as hands take weight. Boots scissor overhead, then swing below the grip during a camera whip. In a separate shot after a dissolve, hands reach the trim and one knee rises higher for the next reach. |
| [Shadows, 63.8–66.6 s](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=63s), 5 Hz | At 65.0 one knee leads and the other leg trails. Arms open before the trunk folds into a roll. The shadow closes on the feet. A dissolve interrupts recovery. |
| [Syndicate, 11.1–14.1 s](https://www.youtube.com/watch?v=AipoSjA0HwM&t=11s), 0.3 s intervals, [200.8–202.63 s](https://www.youtube.com/watch?v=AipoSjA0HwM&t=200s), 6 Hz | Shoulders turn and arms separate at the ridge. Coat and camera hide the boots. At the cornice, hands rise above the head, chest clears, hips follow. Lean persists onto the roof. |

## Metal walk

I inspected raw 960 × 540 frames 0, 31, 72, 92–94, 110, 139, 154–156 and 164 in `Saved/OrraMetal/Stride`. The bow shifts and arms change carriage, but the hem tilts as a unit. The skirt hides the knees and the frame cuts off foot contact. The witness ahead lacks a readable shadow. Uniform paving and bright window silhouettes offer few distance cues. The face is out of view. The daylight references show different actions and cannot establish a matching nighttime exposure or walking cadence.

Run `python3 OrraMetal/tests/boot_contact.py` from the project root. The [CPU check](tests/BootContact.cpp) replays the initial 165-frame `--walk` on a flat floor at 120 Hz with two steps per frame. It tracks 1,039 actual lower mesh points per boot through matrices 11 and 14 and the model transform, below the shin blend. Only points within 0.5 mm of the ground throughout an interval count. A median XY drift above 1 cm or no continuous support fails this diagnostic. The threshold is a review choice. Current result **fails**.

| Right boot interval | Points | Median drift | Root travel |
|---|---:|---:|---:|
| 0–15, still | 39 | 0.00 cm | 0.00 cm |
| 82–93, walking | 27 | 0.19 cm | 21.63 cm |
| 155–164, braking | 17 | 10.69 cm | 4.14 cm |
| 155–180, CPU continuation beyond capture | 17 | 19.10 cm | 4.59 cm |

At frame 164 the replay still moves at 12.27 cm/s. [Rig.cpp](Rig.cpp) blends toward the body-relative Listening ankle while correcting sole height. Keep the loaded boot fixed in world space through braking. Let the other foot settle. Recapture both leads and a turn from the side and rear through a full second of rest.

The rig drives gait, spine and arms but keeps Listening head orientation. [Glass.metal](Glass.metal) binds the skirt to the pelvis. Traversal stays grounded with zero palm and grip loads. No handoff to a ledge or roll was demonstrated.

**Performance.** The operator reported about 103 ms GPU time per frame, over six times the 16.67 ms budget. The offline samples are spaced at 60 Hz. Live responsiveness remains unmeasured here.

Baseline SHA-256 prefixes for [Rig.cpp](Rig.cpp), [Glass.metal](Glass.metal) and frame 164 are `cd0cc00c145e`, `a3fb5f18245b` and `5cd2f52b4faa` respectively.
