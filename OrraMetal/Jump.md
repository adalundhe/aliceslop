# Leaving the ground on Bell Street

Use **Space** during travel. A tap from rest with no direction gives a vertical jump. A direction pressed at the same time selects travel relative to the camera. An incoming stride carries momentum through the flight. The scripted observation cameras hold the input basis fixed so their positions can change independently. A press during loading, flight or the catch cannot start a second impulse.

## Basis for the motion

The [dancer and athlete study](JumpResearch.md) separates the visible preparation from the last push. The [two rooftop clips and animation lessons](JumpComparison.md) are checks on order, silhouette and timing. The [women's long jump report](https://worldathletics.org/download/download?filename=2e017c6c-2756-4f21-98ff-edba6ef779a3.pdf&urlslug=Women%27s+long+jump+-+2018+IAAF+World+Indoor+Championships+Biomechanical+Report) concerns a specialist approach. This street jump has a shorter approach and modest flight. The [ballet study](https://pubmed.ncbi.nlm.nih.gov/27942700/) informs the decision to check both leads and the reception separately. No reference keyframes enter the game.

The [original controller](Rig.cpp) updates at 120 Hz. It reads horizontal travel, leg reserve and intent at the Space edge. Horizontal launch from rest starts at 224 cm/s forward, 172 back or 196 to the side. At speed it carries 94% of initial velocity plus up to 22 cm/s from intent. The vertical target is 210–256 cm/s before a reduction from effort and the weakest of the six calf, vastus and gluteal capacities. Preparation is 450 ms for the fresh standing player. From a run the controller selects a support interval and the opposite knee. These are game choices. Waiting for the next support can still cause a noticeable change of latency on adjacent input ticks.

The root follows a parabola at 981 cm/s² with separate support and headroom probes. The pelvis starts from its last solved position. Supported extension accelerates into flight. Reception carries the fraction of the landing tick past first contact into the bend. The descending boot cannot climb through the face of a step. Solid plinths remain blocking throughout flight. A moving capsule retains clearance under the gallery. The lower spinal links, sternum, clavicles, head and wrists follow the changing load. A world-space mark holds the rolling tread through changes in speed. During travel the controller lets that correction go during swing.

The eight stance motors see the requested horizontal acceleration while supported and zero new demand during flight. The [force regression](tests/JumpForceTest.cpp) measures their activation and elastic energy separately from the work of the rest of the body. Stance capacity limits ordinary travel. The jump still prescribes its launch from available capacity and updates effort. It does not solve an inverse-dynamics takeoff or recover independent vertical ground forces from both boots.

## How to repeat

Run one job at a time from the repository root. The launchers use the shared lock.

```sh
bash OrraMetal/tests/Jump.sh
bash OrraMetal/tests/JumpCloth.sh run walk vertical forward back left right
./Play\ Saint\ Orra\ Metal.command --jump run --movie Saved/OrraMetal/Trial.mp4
python3 OrraMetal/tests/Movie.py Saved/OrraMetal/Trial.mp4 240
```

Choose a fresh movie name. [The routes](TestRoute.hpp) exercise the regular key queue. Travel starts at tick 24 and Space arrives at 120 for the walk and run, with release at 240. Standing routes pulse at 72. Frame zero includes ticks zero and one. The take records and replays two simulation ticks per video frame, checking the input and the resulting state. A failed run, a recording and a review must leave the campaign save alone.

## Defects and retests on 14 December

[The first review](ReviewJumpA.md) caught a same-side arm lead and an interruption during landing. [The engineering review](ReviewJumpEngine.md) found a riser snap, a low-roof edge, a solid plinth and stale support recruitment, among other issues. [Flight 4](../Saved/OrraMetal/Flight4.log) shows the old wrist travelling in the same direction as the knee. The seven movie tests initially failed on a missing clock admission in the test itself. [Flight 5](../Saved/OrraMetal/Flight5.log) then exposed 7.227 cm of sliding on the scripted run. The first garment test crossed the leg on 61 of 480 ticks. The initial turn regression moved one guide 8.42 cm in a tick.

[Flight 10](../Saved/OrraMetal/Flight10.log) includes 35 travel cases plus the seven movie inputs. All passed the 0.1 cm patch displacement and path limits on the sampled tread in level support. These measurements start at the jump edge. The two sprint leads now produce opposite signed knee and wrist separations at apex. Additional tests cover nine height or collision cases and a support decay fixture. In that fixture activation fell from 0.1000 at release to 0.0047 at the apex. Energy fell from 0.8711 to 0.000905 J. These are values in the simulation.

| Movie route | Input to air, ticks | Ticks in air | Peak root rise, cm | Flight travel, cm | Peak patch drift, cm |
|---|---:|---:|---:|---:|---:|
| Vertical | 54 | 51 | 22.5 | 0 | 0.002 |
| Forward | 54 | 54 | 25.1 | 100.8 | 0.015 |
| Back | 54 | 54 | 25.1 | 77.4 | 0.012 |
| Left | 54 | 54 | 25.1 | 88.2 | 0.012 |
| Right | 54 | 54 | 25.1 | 88.2 | 0.015 |
| Walk | 32 | 54 | 25.1 | 59.8 | 0.014 |
| Run | 16 | 62 | 33.4 | 273.6 | 0.003 |

The [cloth test](tests/JumpClothTest.cpp) independently evaluates the pose of the original pleats and the two leg meshes. It checks surface crossings on CPU, waistband deformation, hem height and sightlines through the garment. The shin, shoe, projected knee tangent and lengths of the successive rows now affect the pleats. The top of each thigh blends into the seat. The [seven-route test](../Saved/OrraMetal/ClothU.log) detected zero crossings in 3,360 samples. The [sprint turn](../Saved/OrraMetal/Folds2.log) reached 4.61 cm per tick, still close to the 5 cm limit. Measurements can miss contact between ticks, with other equipment, with individual stone treads or in the rendered Metal vertices.

**Outstanding.** The sprint approach has a shallow final bend and a fast hand. Backward and lateral movement still need sustained input, abrupt reversals and analog transitions at partial fatigue. Recheck toe motion, gaze, shadows, hand carriage and hair in motion. Verify angled landings on individual treads, limited headroom poses, delays and recovery during actual play. A dash jump, vault and hand-led roll each need their own performance and tests.
