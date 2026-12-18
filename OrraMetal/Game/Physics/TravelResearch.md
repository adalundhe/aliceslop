# Contact between impacts

## Which path owns a receiver

A particle needs a collision with the material as it moved through the step. A geometric midpoint of two poses can lie in empty air. The same receiver can visit one point twice with opposite velocities, or wait for an impact before it starts moving. This affects [airborne deposits](AirCargo.hpp#L136), [droplets and secondary grains](Particles.hpp#L482) and [water leaving roofs](RoofFlight.hpp#L126). The common point of use is [FlightIndex](../Physics.cpp#L65). The source of motion is the [accepted rigid drift](RigidSolver.hpp#L1394).

In the previous integration, [motionBetween](RigidGeometry.hpp#L37) formed an endpoint translation and used the relative quaternion and endpoint spin to choose an angular displacement. That is useful for a caller that only has two poses. A single velocity and rotation cannot encode an earlier impact, a change of pivot or the time when a motion limit stopped integration. The new route consumes accepted rigid intervals. Static scenery and prescribed linear motion keep their ordinary index.

This relies on the [component dynamics and interface tests](WeldResearch.md). Two additional pre-change regressions isolate why the path must be recorded at the component solve. A legal 8 N·s [push through the light tip](../tests/FractureWeldTest.cpp#L420) was rejected when evaluating that tip alone at 11,940.299 m/s. The [typed receiver](Members.hpp#L279) now verifies and commits the whole constrained response once. The tip moves at 24.428072 m/s and the common interface has zero slip. In the [opposed-load control](../tests/WeldMotionTest.cpp#L153) the old first contact response turned equal and opposite preloads of 2 N·s into 7.99999857 N·s and 15.9999971 J of spurious output. With the opening component state constrained before contact evaluation, the same probe has zero impulse, zero joules and no reported impact. This evidence concerns the stated geometry. It does not establish material failure thresholds.

## Sources examined

| Primary reference | Observed property and consequence |
|---|---|
| [Jolt 7eeabd2, ShapeCast](../../../JoltPhysics/Jolt/Physics/Collision/ShapeCast.h#L13), [ray parameter](../../../JoltPhysics/Jolt/Physics/Collision/ShapeCast.h#L55), [initial penetration and ordering](../../../JoltPhysics/Jolt/Physics/Collision/ShapeCast.h#L111), [query collector](../../../JoltPhysics/Jolt/Physics/Collision/NarrowPhaseQuery.cpp#L312) | Jolt's shape cast describes a straight translation with fixed orientation. The collector may shrink an early-out fraction. An initial penetration can be ranked by depth. We keep one normalized clock and a shared horizon across static, driven and solved objects. An incoming probe can start in contact. A receding touch cannot by itself establish an impact. |
| [Jolt PhysicsSystem rotation](../../../JoltPhysics/Jolt/Physics/PhysicsSystem.cpp#L1637), [translation threshold](../../../JoltPhysics/Jolt/Physics/PhysicsSystem.cpp#L1672), [ID tie](../../../JoltPhysics/Jolt/Physics/PhysicsSystem.cpp#L1851), [COM cast](../../../JoltPhysics/Jolt/Physics/PhysicsSystem.cpp#L2049), [ordering](../../../JoltPhysics/Jolt/Physics/PhysicsSystem.cpp#L2217), [limited advance](../../../JoltPhysics/Jolt/Physics/PhysicsSystem.cpp#L2402) | Jolt advances rotation, tests the linear travel, casts from the centre-of-mass transform and resolves fractions in order. We preserve accepted fractions and stable body IDs. A single linear cast can miss both the rotating child and the return leg of a rebound. |
| [Tang et al., C2A, sections II and III, equations 2 and 3](https://wwwx.cs.unc.edu/~geom/papers/documents/articles/2009/tang09.pdf#page=3) | Conservative advancement uses a lower bound on separation and an upper bound on motion in its direction. Known travel permits directed motion bounds. Our [convex solver](RigidGeometry.hpp#L250) uses linear displacement plus a projected angular radius, including the offset from the assembly centre. We do not import their mesh hierarchy or claim their geometric guarantees for our bounded float iteration. |
| [Box2D collision documentation, Time of impact](https://box2d.org/documentation/md_collision.html) and [Erin Catto, Continuous Collision, pp. 14–17](https://box2d.org/files/ErinCatto_ContinuousCollision_GDC2013.pdf#page=14) | A separating-axis search may miss a rotating graze even at modest angles. A fixed-orientation cast has different limits. The straight sphere route keeps the existing double-precision feature roots. Rotating original geometry gets tests for re-entry, ordinary initial contact, clipping and radial clearance. |
| [Effect v4 onboarding](https://effect.website/docs/v4/onboarding/) | Effects describe work and its explicit environmental needs. [Entity push](Members.hpp#L95) stays typed. The travel record is internal numerical output of a completed solve. Readers only receive const trajectories and contact values. They cannot mutate a component or send a second impulse. |


## How the accepted path is used

1. A [mobile index](RigidQuery.hpp#L362) requests capture. Its [optional integration argument](Rigid.hpp#L323) records the ordered, fixed roster at the beginning. [Independent contacts](RigidSolver.hpp#L1394) publish the incoming segment only after the projected outgoing branch has been accepted. The [shared advance](RigidSolver.hpp#L1454) publishes only the time it advances. The worker join precedes both publications. Position correction and a change of velocity with no time elapsed do not sweep across other objects.
2. A [segment](RigidTravel.hpp#L19) holds position in cm, orientation, total prospective travel in cm, optional arm about the component centre in cm, and the actual angular increments in world radians. It retains start and accepted end fractions. Each angular stage has nominal width `(1 − start) / stages`. Rejecting the remainder of the last stage does not stretch its orientation or position over the accepted part.
3. For component translation `d`, initial orbital arm `r` and stage rotation `Q(u)`, the member centre follows `x(0) + u d + Q(u) r − r` where `0 ≤ u ≤ 1`. Its local material coordinates rotate by the same increment. The broad bound intersects the original angular envelope with a sphere swept about the assembly centre along accepted travel. Rejecting wide empty bounds matters most for large offsets and whole revolutions. Both sphere geometry and the coating orientation of a spinning sphere are retained.
4. [Query clipping](RigidQuery.hpp#L215) intersects the probe's absolute window with the accepted portion of each stage and the current earliest hit. At a hit, the material point velocity is `0.01 (d + θ × a) / Δt` in m/s. The rotation vector `θ` is in radians. The arm `a` runs from the component centre to the point on the receiver, in cm. The probe reports its velocity minus this value. The original material identity, coefficients and receiver-local position feed the existing contact path. Equal absolute fractions break ties by ID. The earlier accepted segment wins a tie on the same body.
5. A body asleep until its first impact is held fixed for that prefix. After the interacting-impact limit its unsimulated tail is held at the stopped pose. Rebuilding with a different roster, shape or endpoint pose throws. A copy owns the completed observation, with no pointer into solver scratch. The next recording or ordinary rebuild retires it. A rebase belongs between intervals.

The optional [travel buffer](RigidTravel.hpp) is 770,064 bytes on the test Mac. Each of 256 body slots has up to 18 segments, enough for one independent and one shared advance in each of nine passes including the final clamp. A segment stores at most eight angular increments. No event allocates. The ordinary index handle is 24 bytes on this build and allocates no travel buffer. Solving with no observer skips capture. The world can emit after the solver, so active solves record their eligible paths even when an emission queue starts empty. The mobile tree is rebuilt only for query consumers. An idle world uses the ordinary path. There is no independent update clock or persistent entity for these samples. A submitted water impulse still applies at the event point after the solve. It cannot retroactively change earlier motion within that interval.

## Reproductions and controls

The first private travel run kept the old receding-touch rejection to isolate a discrepancy. A bar of half extents 24 × 0.5 × 1 cm turns through six revolutions in one stress interval. A 0.2 cm probe starts just touching the departing long face at (20, −0.7, 0) cm. Its first return fraction is `2 atan2(20, 0.7) / (12 π)`. The fixed probe has a nonzero lever arm. An unsegmented cast discarded the entire interval. The earlier staged observer and solver discarded the first angular segment and found the next encounter, exactly one half-turn late.

```text
travel receding and re-entering angular probe direct -1 observed 0.164810598 solver 0.164810598 expected 0.0814772844
```

The [shared opening search](RigidGeometry.hpp#L316) handles a receding angular contact in [direct and accepted casts](RigidQuery.hpp#L119) and [rigid advance](RigidSolver.hpp#L678). It requires a resolved gap before resuming the existing conservative approach. The solver first checks separating motion across the current contact patch. A supported body must not acquire an artificial second impact. The initial solver clearance is 0.012 cm. Subsequent stages and queries use the original 0.0005 cm tolerance. At most 24 attempts seek an opening and at most 32 seek the next contact. These explicit numerical limits can still miss an extremely brief opening, a near-parallel return, or motion whose entire opening is below clearance. Six revolutions in 1/120 s exercise a numerical bound. They provide no physical estimate for a street prop.

| Fixture | Adversarial check |
|---|---|
| [Rebound](../tests/TravelTest.cpp#L62) | A 2 cm radius body at 72 m/s passes a stationary 0.5 cm probe both before and after the wall. Endpoints miss both. The outgoing leg reverses point velocity and local material side. An interval after the probe exits and before the return must remain clear. Filter masks, stale shapes, copy isolation and a rebase are checked independently. |
| [Orbital translation](../tests/TravelTest.cpp#L110) | Two welded spheres rotate about a centre 30 cm away. The endpoint chord misses the outer apex and reports a false centre hit. The analytic fraction is `0.5 − 2 asin(1.5/60) / π`. Repeat with reversed insertion order and a (1850, −2000, 75) cm offset. Test clipped entry, material velocity and surface address. |
| [Multi-turn panel](../tests/TravelTest.cpp#L142) and [initial touch](../tests/TravelTest.cpp#L286) | Test early and delayed windows, radial clearance, a receding initial touch and an approaching one at zero time. Reverse spin and compare the direct query, the accepted observer and the actual rigid contact. |
| [Indirect contact](../tests/TravelTest.cpp#L163) and [moving probe](../tests/TravelTest.cpp#L203) | The second equal-mass sphere can move only after momentum transfer. The old calculation arrived at 0.439189106 instead of 0.585. [The sleeping control](../tests/TravelTest.cpp#L180) repeats this handoff after an idle period and verifies that the original stationary prefix is still queryable. A second test combines a 120 m/s receiver and a moving probe over the absolute interval 0.3 to 0.7 and compares identical driven paths with IDs on either side of the solved ID. |
| [Tumble](../tests/TravelTest.cpp#L233) and [impact limit](../tests/TravelTest.cpp#L323) | Independently bracket the exterior of a translating, asymmetric rotating box by evaluating the rigid integrator. Estimate the material velocity by a centred difference. Check that a piece trapped between walls has a stationary tail after the limit. |

A separate private test calls [roof travel](RoofFlight.hpp#L106) through the proposed world index with the same rebounding body. It starts one drop at time zero, one halfway through and one at 0.75. Only the first two should meet a solid. Panel and water interfaces report clear, so this isolates rigid reception. All observed runs compare the solved world digest against the same forces, contact path and roster without capture.

## Visual review and limits of the evidence

The [Death Stranding 2 hands-on report](https://blog.playstation.com/?p=404503) describes ground dust at the walker and floods that alter passage. The [Remedy interview on Control Resonant, “Mapping out ‘Strange York’”](https://blog.playstation.com/?p=423896) describes leaves, water and litter responding to disturbances. A comparable physical test here would ask whether rain hits the outside of an orbiting post instead of a non-existent chord through its centre, a grain follows the right face, and the dry neighbour stays still. The reports motivate this comparison. They supply no measured timestep, dimensions or material calibration. The [DS2 moment at 3:40](SettlementResearch.md#L92) was described by the coordinating reviewer. I did not inspect that external clip.

At 10:23 UTC I inspected [Storm P10 and P11 at 32, 69 and 136](../../Saved/OrraMetal/Physics/Storm-P10-Storm-P11-32-69-136.jpg). Bright streak bundles over the paving in the left samples at 32 and 69 recede in the right samples. The right surfaces retain small highlights but the image does not resolve a material point crossing a loose piece. [P11](../../Saved/OrraMetal/Physics/Storm-P11.log) reports 17 active layers, 6.991 mg retained and no released body. All 180 offline GPU durations exceeded 33.33 ms at 3840 × 2160. The median was 58.669 ms. Its 358 physics steps averaged 0.3457 ms and peaked at 0.8415 ms. These measurements predate the travel change and cannot certify current cost or live performance.

At 10:33 UTC I inspected [the Applause contact sheet](../../Saved/OrraMetal/study-applause-j-46-312.jpg) and [Requiem, 2:33–2:44.5](../../Saved/OrraMetal/study-dRWvuTGzhyA-153.jpg) from [the source video](https://www.youtube.com/watch?v=dRWvuTGzhyA&t=153s). The latter samples show a stationary counter edge and upright foreground prop before a cut. In the local Applause panels the upright street fixtures remain planted at the edge of the action. A passing foreground hand appears above the paving. The images are useful for checking unintended breakage, but they show no unambiguous contact between a hand and a marker. I inspected sampled panels only. A live and a recorded sequence with a moving component, a clear receiver and a genuinely opposite return velocity are still needed. This pass changed no choreography, shot, light, mesh or shader.

At 10:43 UTC I inspected [the BellFlight01 sheet](../../Saved/OrraMetal/study-BellFlight01-8-365.jpg). The edge markers remain in their paving sockets as the viewpoint advances. The [matching offline log](../../Saved/OrraMetal/Environment/BellFlight01.log) has no active free body, release, particle birth or contact. It shows a 4K median of 18.283 ms but frame 0 exceeded 33.33 ms. This is a useful clean-route control. It cannot measure a lift or the cost of an active travel observer.

## Birth time belongs to the transfer

The lift that follows abrasive sliding has another clock hazard. A receiver's end pose can be well past its point of contact. A newly detached grain can be sent back through the portion of the step before it existed. [SideFX's POP Source, Birth and Interpolate Source](https://www.sidefx.com/docs/houdini/nodes/dop/popsource.html) distinguishes age within the current step from source sampling and discusses fast emitters and pre-solve versus post-solve placement. This is a useful implementation comparison. A random age or a guessed previous point would destroy the chronology of a recorded contact. Our transfer uses the measured fraction when the work permits it.

The [contact record](RigidSolver.hpp#L1155) retains the two world orientations, the pressure centroid, and its two receiver-local coordinates at first load. A single contributing manifold can emit at that fraction. A later nonzero signed contribution invalidates an early attribution. Contact accounting still sums all signed terms before clamping. If the first patch supplied no work, if later loads changed it, or if the caller supplied no single witness, the pair has its final budget only at the end of the step. A late cost cannot pay an earlier launch.

[Coating](Coating.hpp#L81) reconstructs both material frames independently, including for spinning spheres. For receiver A, subtract the rotated local A arm from the reported world contact centre. Apply that same frame to the stamped material point, which may be slightly offset from the contact centroid. Repeat for B. Shelter is sampled at this pose. [The existing typed layer](Surface.hpp#L325) reserves each distinct mass and heat before withdrawal. Every [offered lift](Coating.hpp#L147) carries its own fraction, preserving two simultaneous sides and several different materials on one side. There is no global deferred-emission flag. Rejected capacity and zero remaining sliding work retain the old behavior.

[AirCargo](AirCargo.hpp#L255) validates one birth fraction in [0, 1] per packet. A pending fraction participates in a snapshot and the digest. [The first transport interval](AirCargo.hpp#L103) consumes the fraction once. For source time `s`, integrate over `Δt = (1 − s)/120 s`. If the cast reports absolute time `t`, the traversed share of this segment is `f = (t − s)/(1 − s)`. A birth at one takes no transport, cooling, aging or collision until the next active interval. Existing direct releases default to zero. Multiple lifts in the same job retain their independent times.

### Receiver velocity under drag

[Jolt's CCD response](../../../JoltPhysics/Jolt/Physics/PhysicsSystem.cpp#L2264) computes point velocities separately at collision. [Body](../../../JoltPhysics/Jolt/Physics/Body/Body.h#L174) distinguishes a static receiver, and [MotionProperties](../../../JoltPhysics/Jolt/Physics/Body/MotionProperties.h#L145) adds the angular contribution. In our sphere sweep, relative means probe minus receiver. Let `u = 0.01 (endCm − startCm)/Δt` be the velocity of the actual linear probe in m/s. The surface velocity is `u − reportedRelative`. Using the post-drag endpoint carrier velocity instead of `u` moves even a fixed surface by approximately half the grain's velocity change. [The trace](AirCargo.hpp#L149) reconstructs the surface with the cast displacement and interpolates the carrier velocity at `f` before computing actual relative impact speed.

This separates two approximations. The particle's own nonlinear drag and gravity path is represented by a trapezoidal straight segment over the available interval. Its velocity is interpolated over that segment. The receiver follows accepted rigid intervals. This does not certify curved flight under very high acceleration or resolve multiple airborne contacts inside one transport call. The lift launch work still sets the existing world-frame launch speed. Entrained substrate recoil and transferring momentum of a moving film are separate coupling questions.

### Engine comparison and controls

The [DOOM 3 rigid-body response, lines 100–141](https://github.com/id-Software/DOOM-3/blob/master/neo/game/physics/Physics_RigidBody.cpp#L100-L141) evaluates velocity at the contact from the centre-of-mass state, includes the lever arm and changes angular momentum with its cross product. Its near-zero fraction branch damps momentum. Our opening and closing work accounting keeps the measured velocity even at a boundary. Adding an arbitrary fraction threshold there would corrupt the support and microscopic-slide controls. In [Model_prt.cpp, lines 121–193](https://github.com/id-Software/DOOM-3/blob/master/neo/renderer/Model_prt.cpp#L121-L193) the renderer derives per-particle cycle age and rejects out-of-life samples. Our material carriers have a heat and mass budget. Their clocks and bookings must survive frame skips, so timing belongs to the simulation while the renderer consumes only the resulting age and presentation history. This follows [the local id Tech review](../IdTech.md#L22).

The [endpoint test](../tests/TravelLiftTest.cpp#L53) gives a moving screen one early packet and one that does not exist until the end of the same step. Only the early packet should land. A copied parcel must begin its next flight exactly once and pre-release state must affect the digest. The [partial transport test](../tests/TravelLiftTest.cpp#L109) sends a grain after the screen has departed, then changes the crossing time to put it into the release interval. It rejects negative, late and non-finite fractions. The [velocity test](../tests/TravelLiftTest.cpp#L153) compares stationary and translating faces and a third case in which both the ash and receiver reverse their initial direction.

The [moving pair](../tests/TravelLiftTest.cpp#L215) uses two 2 cm spheres approaching at 24 m/s each, spinning at 90 and 45 rad/s, with three distinct packets offset from the two contact points. The exact impact fraction is 0.5. Each side must launch from its own material point after a reversed registration order as well. The [sliding plate](../tests/TravelLiftTest.cpp#L278) exercises accumulated work at the opening and closing time. It may launch only at the endpoint. These fixtures test release chronology and booking independently of camera or visual scale.

## Original timing failures

The prior W4 headers produced these measurements in the same geometry. The moving screen had already passed when the grain was born.

```text
lift endpoint initial 8.79645957e-07 kg transfer 2.10271849e-07 kg, impacts 1 before birth, settled 2.10271849e-07 kg. Collision 160 B state 1015888 B carrier 272 B Lift 112 B
lift host expected 0 m/s reconstructed -2.1802254 m/s, time 0.408263206
lift host expected -3 m/s reconstructed -5.1802254 m/s, time 0.269394636
```


## Isolated numerical evidence

Apple Clang C++20 ran the production headers and the proposed flight binding at `-O3 -Wall -Wextra -Werror`. All 35 prior rigid groups passed. The grouped harness tested the matching roof head separately against clear panel and water inputs.

```text
Rotated edges 55872 tested 29963 hits 0 missed 0 false, worst travel error 0.0000747 mm
Weld motion passed, state 1065040 B scratch 2514112 B
travel rebound old 0, entry 0.291666657 return 0.558333278 velocity -72 72 m/s
travel orbit shifted 0 chord hit 0 false 1, arc 0.48408252 clipped 0.484082758 expected 0.484082848
travel orbit shifted 1 chord hit 0 false 1, arc 0.484082133 clipped 0.484082907 expected 0.484082848
travel spinner entry 0.122214213 late 0.622214198 expected 0.122214213
travel indirect before 0.439189106 accepted 0.584999919 expected .585
travel clamped stop 0.600000024 cm, observer late speed 0 m/s
travel receding +1 turn direct 0.0814772695 observed 0.0814772695 solver 0.0814772546 expected 0.0814772844
travel receding -1 turn direct 0.0814772695 observed 0.0814772695 solver 0.0814772546 expected 0.0814772844
travel resting 0.1 held 0.1 awakened 0.584999919
travel moving query 0.556666613 relative -180 m/s, ties 16 17
travel tumble expected 0.605563283 hit 0.605560064 address drift 8.218527e-06 cm rate error 0.0078692 m/s
Travel passed, observer 770064 B, terrain index handle 24 B
lift endpoint witness 0 2.10271849e-07 kg released, 2.10271849e-07 kg of independent early mass settled, 1 hit
lift endpoint witness 1 2.10271849e-07 kg released, 2.10271849e-07 kg of independent early mass settled, 1 hit
lift clipped birth 0.625 arrival 0.749959946 expected 0.749960005 age 0.001041333 s
lift host expected 0 actual 0 m/s carrier 8 -> 6.219789 at 0.408263206
lift host expected -3 actual -2.99999952 m/s carrier 8 -> 6.825318 at 0.269394636
lift host expected -72 actual -72 m/s carrier 2 -> -2.428046 at 0.677375793
lift moving reversed 0 t 0.5 single 1 sliding 0.0174493026 J, 2/1 launches worst 3.58748821e-07 cm
lift moving reversed 1 t 0.5 single 1 sliding 0.0174493026 J, 2/1 launches worst 3.58748821e-07 cm
lift aggregate first 0 single 0 sliding 0.331426322 J
Travel lift passed. Collision 176 B state 1065040 B carrier 272 B Lift 112 B
Settlement passed. Ledger 280608 B, packet 40 B, lift 112 B, draw 3248 B.
Multiple products. 29 deposits, 3.66875e-05 kg retained, 405.810691 J cooled
Film grip passed
travel runoff start 0 hit 0.291666657 receiver 72 m/s, delayed 0.558333278 -72 m/s, late 0
```
