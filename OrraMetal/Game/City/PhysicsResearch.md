# AliceSlop physics research and challenge tests

This is a working evidence index for the native OrraMetal client. The first review was on 14 December 2026 local time. Investigate the mechanism again when a new defect, profile, material family or streaming mode changes the assumptions. The comparison standard applies in motion, after input ceases and through a change of camera. Successful encoding establishes the capture format. Test presentation separately.

## Which system owns the failure?

Trace an observable back through the final material and transformed geometry, submitted instance and interpolation, accepted contact, motion solver, source resource and original measurements. Record a failing case, a second asset or configuration, and an unchanged control. A change that helps only one camera or route has failed that test. Preserve the original failure evidence when rewriting a subsystem.

| Question | Sources, calibration and limitations | Executable checks |
|---|---|---|
| Who can change a dynamic object, and when? | [Identity, compilation, effects, activation and scheduling](Physics/ArchitectureResearch.md) | [Entity binding and streamed physics](tests/PhysicsTest.cpp), [emission and history](tests/ParticleTest.cpp) |
| Where does an impulse or a moment come from? | [Rigid bodies, continuous collision and contact](Physics/RigidResearch.md) | [Rigid solver](tests/RigidTest.cpp) |
| How do partial immersion, buoyancy, water transport and wakes interact? | [Liquid response and receiving surfaces](Physics/FluidResearch.md) | [Fluid tests](tests/FluidTest.cpp) |
| How much work remains after a connection breaks? | [Fracture and structural support](Physics/FractureResearch.md) | [Fracture tests](tests/FractureTest.cpp), [obstruction](tests/ObstructionTest.cpp) |
| What flies, hits, settles and survives a redraw? | [Particle mechanics, precipitation and rendering](Physics/ParticleResearch.md), [lighting contract](Lighting/ParticleInterface.md) | [Transport and submission](tests/ParticleTest.cpp) |
| How do a moving leg, a pinned waist and an arbitrary support plane interact? | [Garment contacts](Physics/ClothResearch.md) | [Cloth](tests/ClothTest.cpp), [final jump geometry](tests/JumpClothTest.cpp) |

Use the [physics integration contract](Physics.md) for units and owners. The local Jolt checkout at `7eeabd2c0e95f018d55d0c73f4a03027ff1b7949` is a reference implementation. All new solvers here must establish their own stability, performance, conservation and lifetime guarantees. Keep source numbers, scaled estimates, game parameters and observed measurements distinguishable.

## External tests of quality

These are first-party descriptions and interviews read during implementation. They supply qualitative targets. They do not report the source games' equations, measured timings or contact tolerances. Separate any video inspection by timestamp and camera.

* [Death Stranding 2 hands-on report](https://blog.playstation.com/2025/05/08/death-stranding-2-on-the-beach-hands-on-report/) links changed load, support, tremors, falling rocks, rain and flooded rivers. Test retained water as mass, changing support and moving immersion together. A convincing wet shader alone says nothing about traction or wake direction.
* [Control Resonant's designers](https://blog.playstation.com/?p=423896) and [Remedy's gameplay account](https://www.remedygames.com/article/remedy-entertainment-unveils-new-gameplay-details-for-control-resonant) describe environmental reaction, structural failure and reorientation relative to gravity. Test that a freed part leaves both collision and drawing exactly once, carries momentum, remains visible in another view and no longer supports neighbors. Vary the load direction and reference frame. Changing a free body's gravity alone cannot establish full locomotion under arbitrary gravity.
* [Resident Evil Requiem's director](https://gameinformer.com/interview/2026/01/26/resident-evil-requiem-qa-chainsaws-zombies-nostalgia-and-everything-else-we) connects traces in the environment to game state. [Capcom's production description](https://www.capcom.co.jp/ir/english/news/html/e260304.html) highlights close-range hair and eye detail. Test whether material history remains attached through movement, a camera cut and a change of origin. Check the lighting of moving fibres separately from their physical envelopes.

## First fight evidence

The clips below are original gameplay-path exports in [the physics review folder](../Previews/Reviews/Physics/). The matching logs in [Saved](../Saved/OrraMetal/Physics/) include command options, build IDs and picture proof. These are historical snapshots as the controller, transport and rendering change.

| Take | Observation | Decision |
|---|---|---|
| [Returns-P02](../Previews/Reviews/Physics/Returns-P02.mp4), build 2b93c47b | 360 consecutive 3840×2160 pictures at 60 Hz. Contact times in simulation intervals were 101.5571, 224.2049, 442.3950 and 554.9853. | Three later events had the hand first under the stricter contact witness. Retain this as a failed physical check. Never certify four returns from it. |
| [Palm-P03](../Previews/Reviews/Physics/Palm-P03.mp4), build 8f8a046b | Reciprocal receivers independently estimated work at 104.0362. | Combat changed the two-endpoint solve. Never add the two old estimates. |
| [Palm-P04](../Previews/Reviews/Physics/Palm-P04.mp4), build c8c6be6c | 165 pictures, 132000 stereo samples, Metal validation enabled. Both sides report 52.8933 N·s in opposing directions and 223.4980 J each. There were 41 births and 28 solid contacts across the take. | In inspected frames from 0.817 to 0.935 s the forearm overlaps the palm. Small secondary particles are difficult to separate at review size. Check a complementary angle and full-resolution frames. The blue triangle on the street matches the bronze and zinc compass in the city mesh. |

The P02 live run used a different build, 282b8ddd. It missed the 33⅓ ms delivery floor on 102 of 146 intervals, with three drops, a 75 ms peak interval and an 82.019 ms GPU peak. Physics reported a 0.152 ms CPU peak and 0.0185 ms for packing on that trace. The [P04 export](../Saved/OrraMetal/Physics/Palm-P04.log) reported 26.390 ms median GPU and 31.924 ms at the 95th percentile, with a 60.694 ms maximum. Export work and live delivery cannot be interchanged. Continue to report the worst delivered interval, number over the floor, lost presentations, quality, route and hardware. Neither a percentile nor a finite test proves an all-times guarantee.

## Wider system checks on December 15

| Question | Evidence and next failure to check |
|---|---|
| How do query tolerances and fast motion compare with Jolt? | [Feature and implementation review](Physics/JoltReview.md), [contact analysis](Physics/JoltContacts.md), [precision test](tests/PrecisionTest.cpp). The controlled result concerns one shape pair and a fixed workload. |
| How are support and incoming momentum shared? | [Flight and support record](Physics/SupportResearch.md), [loaded vertical handoff](tests/LiftTest.cpp), [world handoff](tests/PhysicsTest.cpp). |
| Where does a passing particle actually become visible? | [Atmospheric populations and diagnostic evidence](Physics/FieldResearch.md), [field](tests/FieldTest.cpp), [geometry and Metal](tests/RainPathTest.mm), [airborne material](tests/AirCargoTest.cpp), [condensation](tests/CondensationTest.cpp). |
| What remains attached after impact or rebase? | [Surface transport](Physics/SurfaceResearch.md), [deposits](Physics/SettlementResearch.md), [projection](Physics/ProjectionResearch.md), [grip](Physics/GripResearch.md). |
| Which material parameters can change supported mass, transport or appearance? | [Wetting](Physics/MoistureResearch.md), [porosity](Physics/PorosityResearch.md), [layer transport](Physics/FluidResearch.md). |
| What does the final evaluated groom actually intersect? | [Guide, follower, skin and clothing contact](Physics/HairResearch.md). The guide contacts and the final geometry can disagree. |

### Native weather performance

[Storm-P10](../Previews/Reviews/Physics/Storm-P10.mp4), c5e89cfc, was a scripted native 4K export with Metal validation and contact instrumentation. CPU physics cost 0.53 ms per local interval and packing 0.17 ms per submitted view at the 95th percentile. GPU median, 95th percentile and peak were 55.180, 72.697 and 97.595 ms. All 180 exceeded 1/30 s. [The live run](../Saved/OrraMetal/Physics/LiveStorm-P10.log) on 517e8e8d submitted and completed 110 commands over 6.155 s. The window reported all 110 dropped and no valid presentation intervals. GPU median and 95th percentile were 95.105 and 103.133 ms, with a 115.031 ms peak. Physics CPU and packing were 0.68 and 0.20 ms at the 95th percentile. A single wait for a page still in use took 66.4505 ms. This is an outstanding presentation and budget failure. A different build or an isolated command buffer is not a delivery measurement.

## Testing what a contact actually changes

| Question | Reproduction and limitations |
|---|---|
| Does an occupied shape really reach the visible surface? | [Signed measurements, mounted parts and the prior submitted pose](Physics/ContactReview.md) |
| Did the observer have permission, and did the two objects actually cross? | [Policy and continuous intervals](Physics/PassageResearch.md) and [motion of a solved body](Physics/TravelResearch.md) |
| Can an impact be lost between the simulation and an exposure? | [Moving sources, clipping and carry across a shutter](Physics/ExposureResearch.md) |
| What happens to water after the rain ends? | [Contributing area, roof storage and flight](Physics/RunoffResearch.md) |
| Did that boot have enough liquid to make a splash? | [Boot quadrature, motion and available work](Physics/TreadResearch.md) |

[Storm-P11](../Previews/Reviews/Physics/Storm-P11.mp4), ced4103e, is a 180-frame 4K scripted recording at 60 Hz. The [source log](../Saved/OrraMetal/Physics/Storm-P11.log) records a 58.669 ms median, 83.053 ms p95 and a 102.674 ms peak. All 180 measured GPU frames exceeded 33⅓ ms. The [matched field runs](Physics/FieldResearch.md#cost-of-the-submitted-field-on-the-full-street) and the active sensor tests are separate. The UI and the native presentation callback determine actual live visibility. A successful export supplies neither a presentation rate nor a general engine comparison.
