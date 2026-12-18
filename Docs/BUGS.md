# OrraMetal engine bugs

Found on 17 December 2026 by running each engine subsystem on its own through its Studio binding
(`OrraMetal/Studio/Bench/Bindings`) and reading the numbers. The writer who found each bug reproduced it, usually on
the engine test's own setup; none has been rechecked independently yet. Full write-ups, with inputs:
`Saved/OrraMetal/Studio/research/defects/bind-<group>.md`. On the team board: `studio-defects-33` and
`studio-defects-35`. Studio changed no engine file; each bug belongs to its owner.

Each entry gives where, what came out, what should come out, and who has taken it when the board shows that.

---

## Most important

### 1. Auto-exposure is 34× too bright in daylight
- Where: `OrraMetal/Engine/Render/PostProcess.metal:775`
- Observed: the exposureScale floor of 0.01 is reached at EV100 6.91 (15 cd/m²), but `max_ev100` is 16. A whole frame at 512 cd/m² gives ev100 12.01 and exposureScale 0.01.
- Expected: 0.000291, by the line's own formula. The guide states both limits (`RenderGraphVisibilityAndTaa.md:930, 992`). Every daylight scene is affected.

### 2. A floor on the GGX pdf breaks energy conservation
- Where: `OrraMetal/Engine/Shaders/OrraShaderExchange.hpp:1496` and `:1696`; integrator at `:1631`
- Observed: π·dDen² is floored at 1e-7, which caps the GGX distribution below roughness 0.116. The white-furnace integrator always samples a coat lobe at roughness ≥ 0.04 with that capped pdf, even at coat weight 0. A white metal integrates to 1.944 at roughness 0.1, 1.847 at 0.2 and 1.559 at 0.3. The test's own material (base 0.8, metallic 0.85, roughness 0.2) gives 1.36 in all four renderers, so `allPassed` is false.
- Expected: ≤ 1.005, as the comment at `:1634` promises. Without the floor: 1.00, 1.00, 0.99.
- Status: Lighting is tracing it (board posts light-power731, light-cells734).

### 3. The fire plume creates mass
- Where: `ThermodynamicsAndFirePropagation.h:526-535` (Physics FrontierNext)
- Observed: the plume adds fuel gas, heat and oxygen to a cell from the one below without taking them from it. In the test's sealed room, solid + gas grows from 30.08 kg to 54.83 kg in 7 s while burning.
- Expected: mass conserved.

### 4. AI hearing depends on the tick rate
- Where: `Perception.hpp:961` (through `SensoryCommon.hpp:429`)
- Observed: a heard sound is added to awareness once per tick, unlike sight and proximity (gain × dt). The same footsteps give awareness 0.47 (Investigating) at 10 Hz and 1.0 (Combat) at 20 and 60 Hz by 3.5 s.
- Expected: the same at any rate.

### 5. AI threat decay depends on the tick rate
- Where: `InfluenceMap.hpp:1192-1196` and `:1201`
- Observed: each decay step is truncated. Threat left after 20 s: 0.0051 at 5 Hz, 0.0034 at 60 Hz, 0.0018 at 120 Hz.
- Expected: 0.0052 at any rate.

### 6. The character workbench's true side view is mirrored
- Where: `CharacterWorkbench.hpp:530-534`; guide `RiggingGeometryAndWorkbench.md:532`
- Observed: both say TrueSideView shows "+X forward goes right". The engine's view matrix puts screen right at world (-1, 0, 0) (lookAtRH: (0,-1,0) × (0,0,1) = (-1,0,0); the ortho projection does not flip), so a subject facing +X faces left. OppositeSideView is the one with +X on the right.
- Expected: text and view agree. This matters for every true side view used in animation blocking.

### 7. Effects keep addresses of temporaries
- Where: `OrraMetal/Engine/Core/Effect.hpp:51`
- Observed: `fx::Env` holds addresses of temporaries; AddressSanitizer reports stack-use-after-scope.
- Expected: no dangling references.

---

## Core, build, telemetry

### 8. A refused publish is counted twice
- Where: `Core/EventBus.hpp:628-633`
- Observed: one refused publish is counted both as refused and as dropped.
- Expected: counted once.

### 9. Headers that do not compile by themselves
- Where:
  - `Build/OrraDagDaemonHotReloadRemoteCasAndBisect.hpp`: three classes lock a `mutex_` they never declare (lines 1245, 1613, 2953).
  - `Physics/FrontierNext/IpcBarrierContactSolver.hpp:272`: `Vec3d` is ambiguous with ExactIslandAndSymplecticSolver.
  - `WorldDataLayersOfpaAndDesirePaths.h:449`: `owAbs` is missing.
  - `API/PhysicsStudio.hpp`, `API/OrraEngine.hpp` and `API/WorldAndWeatherStudio.hpp` fail through these.
- Expected: each header compiles alone.
- Status: Physics has taken the IpcBarrier and OrraDag ones (physics-ipc509). Lighting's Compile707 fixed `owAbs` and is installed.

### 10. The guide and the code disagree on the catch-up default
- Where: Foundations/04 guide
- Observed: the guide says 8; the header, the config and the reference guide say 4 (100 ms gives 4 ticks of a 120 Hz domain).
- Expected: one value.

### 11. The memory guide asserts what the engine doesn't give
- Where: `Docs/.../JobsAllCoreAndMemory.md:951`
- Observed: the guide asserts fragmentation > 0.2; the engine gives 0.142857.
- Expected: the guide or the allocator corrected.

### 12. Framework enforcement can't be switched off
- Where: `Shaders/FeatureShaderGraph.hpp:1270`
- Observed: with `enforceFrameworks=false` it still refuses with FSG_MISSING_FRAMEWORK MetalFX.
- Expected: no refusal when not enforced.

### 13. Wrong plural rules for Serbian, Croatian and Bosnian
- Where: `Core/Extensibility/CrossPlatformI18nReflectionAndScripting.hpp:1245-1246`
- Observed: sr, hr and bs get the Russian rules, so sr-RS 5 gives Many.
- Expected: CLDR (which the header cites) gives other.

### 14. The console clamps integers but refuses floats
- Where: `Console.hpp:34`
- Observed: "ai.maxAgents 99999999999999999999" is clamped to 256, but "r.lodBias 1e39" is refused as NonFiniteFloat.
- Expected: clamped, as the header's "automatic clamping" comment says.

### 15. Scene limits that nothing reads
- Where: Core/Scene config
- Observed: `max_vertices_per_mesh` and `max_indices_per_mesh` are read only by their loader and one config test.
- Expected: enforced by importers, as the guide says.

---

## AI and navigation

### 16. Fast-forward departs from stepping
- Where: `AI/Character/DrivesAndSchedules.hpp:934`
- Observed: after `fastForwardHours`, the drives part company with stepped time at 24 h (rest 0.39 to 0.98 along 0 to 48 h).
- Expected: the same drives either way.

### 17. Social memory rounding depends on frame rate
- Where: `AI/SocialMemory.hpp:970-980`
- Observed: 8-bit rounding at 30 Hz loses small changes.
- Expected: rate-independent.

### 18. Crowd diffusion is applied per step
- Where: `AI/Crowds/CrowdsSwarmsAndMultiModalNav.hpp:3955`
- Observed: diffusion is per step, not per second.
- Expected: rate-independent.

### 19. The relation registry stores fewer ids than it advertises
- Observed: HtnRelationRegistry advertises 768 game relation ids; only 256 can be stored.
- Expected: stores what it advertises, or advertises 256.

### 20. Two engine tests that cannot fail
- Observed: the FlankLeft steering check is one; the other is in bind-minds.md (finding 6).
- Expected: tests that fail when the code is wrong.

### 21. A breach pays out whatever the cover protected
- Where: tactics (bind-minds.md, finding 7)
- Observed: a breach pays whatever the cover protected, whatever was breached.

### 22. The squad never stands down
- Where: `ArchetypeBuilder.hpp:606-611`
- Observed: AiRuntimeWorld never clears its squad's threat. Both agents are Unaware from 30 s, yet the squad is still in FlushFromCover at 60 s.
- Expected: the squad stands down.

### 23. A wall counts as cover from the wrong side
- Where: `TacticalQuery.hpp:760-767` and `:819-822`
- Observed: with the threat 25 cm in front of the stand point, on the defender's own side of the wall, cover 101 still scores 2.697.
- Expected: no cover.

### 24. A wide GRU is silently cut to 32 units
- Where: `TinyNeuralAI.hpp:1229` and `:1248` (evaluateCombatFootwork, evaluateLocomotionModulator); `:580-585`
- Observed: evaluation takes only the fixed 32-float GruHiddenState, so units past 32 start from zero every step, though the builder accepts up to `max_gru_hidden_dim` (512). A 64-wide GRU gives INT8 output 0 of -0.337, against -0.195 with the full state (FP32 -0.192). The footwork follows the wrong one (desiredRadialDeltaM -0.606).
- Expected: the whole state, or a refusal.

### 25. Looser climb limits make longer flight paths
- Where: `VolumetricNavOctree.hpp:919`, `:438-444`
- Observed: 32.0 m at 89° against 21.7 m at 88.9°; 60.5 m at 90° against 23.4 m.
- Expected: never longer for a looser limit.

### 26. Flyers are refused by a wide arch
- Where: `VolumetricNavOctree.hpp:404`
- Observed: a flyer passes a gap only if it fits at a leaf's centre, so an 8 m arch refuses any radius from 3.3 m.
- Expected: passes.

### 27. The GPU crowd has no runner
- Where: `AI/Frontier/GpuMassiveCrowdSim`
- Observed: its eight Metal kernels are dispatched only by its test; nothing in the engine runs them.
- Expected: a runner the engine calls.

### 28. The dialogue cost claim doesn't hold
- Where: EmergentDialogueAndCampaignAdaptation
- Observed: claims to be at least 20× leaner; measures 4.64×.

---

## Physics: rigid bodies, joints, collision, vehicles

### 29. Stacked boxes fall by themselves (D1)
- Where: `Physics/Rigid/ParallelSolver.hpp` (`ParallelPhysicsWorld::step`, 5317), default config
- Observed: one column of 20 cm boxes (density 600, friction 0.65, restitution 0) with nothing pushing. At 120 Hz, 2 to 4 boxes stand, but 5 and 6 topple (six: top box from z 110 to 90.6 at 1 s and 17.9 at 1.5 s). At 60 Hz two boxes fall (top from 30.0 to 27.0).
- Expected: they stand and sleep.

### 30. Whether a joint breaks depends on the step rate (D5)
- Where: `Physics/Rigid/Joints.hpp:1317` (also 495, 779, 974); the torque limit at 1321 is multiplied by dt
- Observed: the impulse of one step is compared with `breakImpulseNs`. 12 N s breaks at 717 N at 60 Hz, 1425 N at 120 Hz, 2867 N at 240 Hz. `linImpulseNs` keeps its last value after breaking.
- Expected: rate-independent.

### 31. Joints are five times softer than their compliance (D6)
- Where: `Joints.hpp:328` and `:1070`
- Observed: compliance is used as gamma beside the ERP bias, so the sag is compliance / erp: 2.39 mm under 511 N, 4.89 mm under 1011 N (4.7 to 4.9e-6 m/N at a set 1e-6).
- Expected: 1e-6 m/N.

### 32. A body pressed hard sinks into its support (D7)
- Where: ParallelSolver
- Observed: a 2 kg plate on a ledge sits 1 cm in under about 540 N at 120 Hz, 5.8 cm in under 2500 N, and 3 cm in under 300 N at 60 Hz. Landing at 6 m/s it went 4 cm in for a step.
- Expected: rests on the surface.

### 33. A cast's contact normal is 5.5° off (D8)
- Where: `Physics/Collision/GjkEpa.hpp:1449`
- Observed: a sphere of radius 2 cast at a box face gives normal (-0.9954, -0.0678, -0.0678).
- Expected: (-1, 0, 0). The test checks only x, to 0.01.

### 34. A car in gear cannot be braked to rest (D3)
- Where: `Physics/Vehicles/VehicleAndMachineryDynamics.hpp:1336-1341` and `:1346-1348`
- Observed: sports sedan, full brake, no throttle, clutch in. The speed stays at 0.892 m/s from 13 s, with the engine held at 0.75 of idle (637.5 rpm).
- Expected: at rest.

### 35. A braked car runs backwards at the end of its stop (D4)
- Where: same header, clutch out
- Observed: 0.83 m/s at 12.6 s, then -0.83 m/s at 12.8 s, oscillating until it comes to rest at 14 s.
- Expected: at rest without reversing. The test stops counting at 0.3 m/s (`:412`).

### 36. A 1000:1 stack comes apart under a small push
- Where: `Physics/FrontierNext/ExactIslandAndSymplecticSolver.hpp:1575-1932`
- Observed: the push is bounded at 30 N s per step, far below the 98 N s that static friction holds. The solver converges on step 1, fails on step 2 (residual 6.0 m/s) and creates 44.8 N s of momentum; the stack comes apart in 0.4 s. More iterations don't help.
- Expected: it holds.

### 37. Pins drift
- Where: `UnifiedMultiphysicsCouplerAndTribology.hpp:746-783`
- Observed: on the test's own chain the pins end at 0.0553 m/s of relative velocity, growing with the substep, because the anchors stay fixed while the bodies move.
- Expected: < 1e-4, as `IpcBarrierAndMultiphysicsTribologyTest.mm:926` asserts.

### 38. The differentiable optimiser never converges
- Where: `DifferentiablePhysicsEngine.hpp:336`, `:373-393`, `:411` (DiffLbfgsOptimizer::minimize)
- Observed: every curvature pair is dropped (s·y < 0) and the step never grows. On the test's 2-link reach the loss goes only from 1.585 to 1.559 in 80 iterations, and the hand ends 1.76 m from the target. The gradient matches central differences.
- Expected: < 0.03 m (`HyperelasticFemDiffPhysicsAndModalAcousticsTest.mm:912`).

### 39. Point-triangle CCD stops early (not proved)
- Observed: it stops at the project's cap of 256 subdivisions with a time of impact of 0.0078.
- Expected: 0.0100, which needs 681 subdivisions.

---

## Physics: fluids, deformation, ropes, ragdoll, IK

### 40. A film on a slope does not run off
- Where: `OrraMetal/Engine/Physics/Fluids/FluidGasCompute.metal:49-104` (`computeKtFaceFluxX` and `Y`)
- Observed: the centred bed-slope source term of hydrostatic reconstruction is missing, so an even film on an even slope gets no force. Bed falling 1.56 %, film 1 cm: after 8 s the middle cells still hold exactly 0.0100 m. Rain on an evenly falling street does not run off.
- Expected: Manning gives 0.39 m/s, and 0.124 m of summed depth reaching the low wall in 8 s (Audusse et al. 2004; the guide's own equation at `FluidsThermoAndSparseVdb.md:156`).

Physics reproduced this in Metal on 18 December. A uniform reach can carry a steady discharge while its interior depth stays constant, so the regression measures impulse, water transferred through the midpoint and inventory at each end. The earlier pressure correction used the depth at the cell centre. It cancelled the very pressure difference that drives downhill flow. The engine now reconstructs both bed and free surface, applies the residual step at the shared face and balances the pressure corrections against the integrated bed force.

In `OrraMetal/tests/MaterialsFluidGasTest.mm`, a 16 m closed reach with 64 cells, 10 mm initial depth, grade 1/64, Manning coefficient 0.015 and 5 ms steps ran for 8 s. The means over the first and last ten cells changed from 9.92 and 10.01 mm to 2.658 and 19.671 mm. Transfer per metre of width was 0.02417732 m² against a direct pressure and friction calculation of 0.02417719 m². Across eight headings the largest residual lake discharge was below 4.3 × 10⁻¹⁰ m²/s. Real raised ledges remained closed in all 32 signed controls.

A second failure at 0.1 mm came from different thresholds for carrying momentum and reconstructing a mobile film. Both now use 1 µm. At 40 µm the 25 cm grid moved 0.10470 mL in 2 s across 16 m width against 0.10431 mL predicted. The regression checks the centre discharge separately and allows one unit of single-precision rounding per measured cell when integrating tiny depth differences. The 6.25 cm repeat retains the tighter 0.2% transfer limit. This is a numerical regression. The game street uses its own cut-cell pressure solver.

### 41. A strike with no energy dents, and taps add up to a crack (D12)
- Where: `SurfaceDentGouge.hpp:146`; evaluator `SurfaceDentGouge.h:356`
- Observed: depth is clamped to at least 0.05 mm, and Kt − 1 is summed over strikes. On steel with the test's sword gouge, a 0 J strike leaves 0.05 mm and Kt 1.53. Twenty 1 J taps reach Kt 11.6, where one 760 J blow gives 4.64, and two 380 J strikes give 6.14.
- Expected: energy-consistent; the header's own Inglis formula gives 4.63 for two 380 J strikes. The guide also writes the trough as 1 − r² where the code uses (1 − r²)².

### 42. A foot never follows the ground down (D2)
- Where: `Physics/IK/TerrainIK.hpp:656-659`
- Observed: `finalAnkleZ` is the larger of the ground and the animated foot. With the ground under the left foot 20 cm lower, the sole hangs 20 cm above it and `pelvisDropCm` stays 0.
- Expected: the foot reaches the ground and the pelvis drops.

### 43. A slack rope reads 2.6 times its tension (D9)
- Where: `CosseratRopesAndElectromagnetism.hpp:1889-1892`
- Observed: the engine's own catenary (4 m, 2 kg, 20 segments, span 3 m) at rest reads 26.9 N at the default 4 iterations and 10.4 N at 32. That number also decides when the rope snaps (`:1897`).
- Expected: about 10 N.

### 44. Finer substeps make a moved rope end hit harder (D10)
- Where: same header, `setRodNodePosition` (781)
- Observed: an end brought in at 1 m/s peaks at 263 N with 8 substeps and 870 N with 32. With a 900 N limit, a rope being let slack snaps at 0.2 s.
- Expected: independent of substeps.

### 45. A hit promises more recoil than there is (D11)
- Where: `Physics/Ragdoll/ArticulatedRagdoll.hpp:613`
- Observed: `peakRecoilRad` is the turning rate × 0.08. It reports 0.702 rad; the bone peaks at 0.256 rad.
- Expected: what is reached.

### 46. Arc heating has no upper bound (not proved)
- Observed: a puddle reaches 996,671 K at 5 MV.

### 47. The trainer aircraft can't hold level flight (not proved)
- Observed: from the test's own start, no steady elevator setting holds level flight.

### 48. Ocean height, vortex noise and a punctured jet (to look at)
- OceanSpectrumCoupler gives Hs 2.22 m against an analytic 1.94 m at 12 m/s, within the scatter.
- AeroVortexField's curl noise needs a look.
- `XpbdSoftBodyCloth.hpp:1044-1046`: the jet of a punctured cloth is physically doubtful as the header words it.
- Details: bind-physics-frontier.md, 2 to 4.

---

## Rendering

### 49. The bent normal leans 17° toward the camera
- Where: `GtaoAndTemporalVisuals.metal:343-346`
- Observed: the |sin h| weight that the visibility at 338-339 has is missing. An open floor (AO 1) gives (-0.0775, -0.2841, 0.9557).
- Expected: (0, 0, 1).

### 50. Stale aliasing fences after a reset
- Where: `RenderGraph.hpp`: `reset()` (849-865) and the fence loop (1615-1640)
- Observed: `placedScratch_` survives the reset, so a frame with nothing placed reuses the last frame's indices. The same frame plans 0 fences on a fresh graph and 1 after a reset, and pass 2 waits on a fence for nothing.
- Expected: 0.

### 51. The polarization angle is NaN at normal incidence
- Where: `GlintPolarizedVrs.metal`, near line 368
- Observed: 0.5·atan2(u, q) with q = u = 0 gives NaN psi; colours are unaffected. The sky reports the axis in (-π, π] and the puddle in (-π/2, π/2] (-30° against 150° at a 30° roll).
- Expected: defined, with one convention.

### 52. LED volume buffers replaced without copying
- Where: `StageCraftLedVolume.hpp:657-678`
- Status: Lighting is reproducing it (light-bind718).

### 53. The shader adjoint ignores the roughness clamp
- Where: `OrraShaderIR.h:825`
- Status: Lighting is reproducing it (light-bind718).

### 54. Shader checker gate 3 runs no white furnace
- Where: `OrraShaderChecker.hpp:1614`; at `:1602` `firstFailFlags` is never set
- Status: Lighting has a candidate fix (light-cells734).

### 55. The pixel debugger reports a first fault that isn't a fault
- Where: `OrraPixelDebuggerAndPsoGovernance.hpp:503`, `.metal:154`
- Observed: the smallest x and the smallest y are reported separately. With 230 faults it reports (0,0), which is not faulty.
- Expected: (28,0), the first fault in row order.

### 56. Afterglow depends on the frame rate
- Where: `SpectralPolarizedMultiBounceTransport.h:2007`
- Observed: the charge has no dt. The glow stored at 2 s is 11.9, 23.7, 47.3 and 94.5 at 15, 30, 60 and 120 Hz.
- Expected: rate-independent.

### 57. Voxel GI thickens slabs and drops geometry silently
- Where: `VoxelIrradiance.hpp:468`
- Observed: a 50 cm slab is voxelised 100 cm thick, and geometry is dropped without a count when bricks run out.
- Expected: true thickness, and a count of what was dropped.

---

## Materials, world, destruction

### 58. Frozen granite is stiffer than steel
- Where: `Materials/MaterialTraits.hpp:439`
- Observed: at 0.8 wetness, frozen granite goes from 52 to 239 GPa.
- Expected: the comment says the boost is for soft beds.

### 59. Debris carries a third of the blow's momentum
- Where: `DestructionSystem.hpp:221`
- Observed: debris carries 576 of the blow's 1650 N·s, and blocks the blow never touched spin faster as the energy rises.
- Expected: momentum conserved.

---

## Bodies, animation, camera, audio

### 60. A vault sinks the body through the floor
- Where: `Animation/Frontier/SyncedInteractionWarp.hpp:331`
- Observed: the warp moves the body below the floor.
- Expected: above the floor.

### 61. A creature's grounded foot slides
- Where: `NonHumanoidRiggingAndAnim.hpp:911-912`
- Observed: in stance an arthropod's foot sweeps a whole stride.
- Expected: planted.

### 62. Creature limits below what the header advertises
- Where: `NonHumanoidRiggingAndAnim.h:42-47`
- Observed: the header advertises tentacles of up to 64 nodes and up to 24 feathers; the arrays hold 8 legs, 32 tentacle segments, 32 chain nodes and 12 feathers. A `legCount` of 12 and of 16 give the same answer. The tentacle grasp also fails (bind-bodies.md).
- Expected: the limits it advertises, or a refusal.

### 63. "Kinetic" energy includes potential energy
- Where: `PoweredAnimationRig.hpp:723`
- Observed: `PoweredStepTelemetry::kineticEnergyJ` is the total mechanical energy: 481.92 J for the test's biped standing still.
- Expected: 0 at rest.

### 64. Foot roll ignores the slope's pitch
- Where: `AnatomicalSkeletonRig.hpp:513-557`
- Observed: on a 15° slope the heel sits 1.47 cm inside the ground and the toe tip 5.36 cm above it.
- Expected: both on the ground.

### 65. Muscle contact both separates and flattens
- Where: `GpuMuscleFasciaSkin.h:368-388`
- Observed: in the test's case (r 3 cm, 4.2 cm apart) the flattened faces end 1.53 cm apart.
- Expected: touching.

### 66. Convolution truncates silently
- Where: PartitionedConvolution
- Observed: an impulse response longer than the configured 2 s is cut, and success is still reported.
- Expected: refused, or the cut reported.

### 67. The biomechanics defaults carry one dancer study (for the owner to decide)
- Where: `MusculotendonAnatomy.hpp:92-93`; `PhysiologyExertion.hpp:256`, `:345`
- Observed: `reference_body_mass_kg` is 54 and the Achilles stiffness is 230 N/mm by default, both from one trained-dancer study.
- Suggested: a generic adult default. The bindings use 70 kg.
- Status: partly changed in the working tree on 17 Dec: `musculotendon_anatomy_config.json` now gives 70 kg and 180 N/mm. The heart and lung defaults are still an athlete's (resting heart rate 54 bpm, VO2max 56).

---

## Play, input, network, platform

### 68. The cursor filter lags and overshoots
- Where: `Input/Frontier/AdaptiveHapticsAndSubframeInput.hpp:200-267`
- Observed: the Kalman filter lags 91 px during a flick and overshoots by 76 px after the hand stops.
- Expected: tracks the hand.

### 69. Net sync cannot encode zero
- Where: `DeterministicNetSync.hpp:133`, `:255`
- Observed: maxQ = 2^bits − 1 leaves no zero level. A velocity of 0 comes back as 0.01563 m/s and a position of 0 as 0.381 cm.
- Expected: 0.
- Status: **fixed** in the engine at 16:03 on 17 Dec (`DeterministicNetSync.hpp:131-133` now uses 2^bits − 2 levels, so zero is encoded exactly).

### 70. The refresh governor flaps
- Where: `MediaCodecAndPlatformServices.hpp:612-643` (ThermalAndProMotionGovernor::update)
- Observed: it judges "comfortable" against the budget of the rate it is at now. Under a steady 13 ms load it drops to 60 Hz, correctly, then jumps to 120 Hz for one frame every `recovery_hysteresis_sec` (at 8.05 s and 14.1 s).
- Expected: no flapping, as its own comment promises. The test tries only thermal blips.

---

## Found by the bug hunt

Added by the hunters as each was confirmed. The hunter is named on each entry.

### 71. A freewheeling ratchet's pawl drag pushes it along instead of braking it
- Where: `OrraMetal/Engine/Physics/FrontierNext/ElectromechanicsAndCircuitPhysics.hpp:325-328` (stepRatchet)
- Observed: the drag takes its sign and size from the applied torque, not from the motion. A ratchet freewheeling at 10 rad/s (I 0.5 kg m², default pawlDragNm 0.5) still turns at 10.000 rad/s after 2 s with no torque, and also with -0.4 N m against it: the applied torque does -8.0 J of work while the kinetic energy stays 25.0 J, so the drag has made 8 J. Under -10 N m the drag again aids the motion (-1.3 J of "heat").
- Expected: drag opposes the spin, ω = 10 − (|T| + 0.5)/I·t: 8.0 rad/s with no torque and 6.4 rad/s with -0.4 N m at 2 s, and drag work always ≥ 0. The rest case (drag held to the applied torque) is right; the turning case is not. The test (`ThermoElectroBioAndNonEuclideanPhysicsTest.mm:640-647`) starts from rest only.
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-conserve/ratchet.cpp`, 200 steps of 10 ms.
- Found by: hunt-conserve

### 72. Eddy braking uses absolute velocity and has no reaction, so a closed magnet-and-plate pair loses momentum
- Where: `OrraMetal/Engine/Physics/FrontierNext/ElectromechanicsAndCircuitPhysics.hpp:683` and `:700-702` (stepMagneticBodies); helper `ElectromechanicsAndCircuitPhysics.h:288`
- Observed: the helper's own formula is in v_rel, but the solver passes the conductor's world velocity and puts no opposite force on the magnet that makes the field. A 50 A m² magnet (1 kg) with the test's aluminium plate (2 kg) 5 cm away, both moving at +10 m/s together, nothing else present: the plate is braked (-3.2 N) and heated (28 W) while the magnet feels 0 N, and the pair's momentum falls from 30.000 to 29.688 kg m/s in 0.1 s. A magnet sweeping at 10 m/s over the plate at rest gives 0 N on both.
- Expected: force from the velocity relative to the field's source, equal and opposite on the source: no force and no heat for the pair moving together, braking and drag for the sweep; momentum conserved.
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-conserve/eddy.cpp`, default config, 100 steps of 1 ms.
- Found by: hunt-conserve

### 73. Input precision presets use the old Kalman noise unit and make the cursor lag
- Where: guide `OrraMetal/Engine/Docs/Input/FrontierSubframeAndAdaptiveHaptics.md:693` and `:696`; presets `OrraMetal/Engine/Presets/Catalogs/HardwareStreamingNetAndAccessibility.preset_catalog.json` lines 10551, 10579, 10614, 10640; code `Input/Frontier/AdaptiveHapticsAndSubframeInput.hpp:49`, `:52` (filter at 228-240)
- Observed: the code now reads `cursor_kalman_process_noise` as a CWNA spectral density, default 250000 px²/s³ (gyro 240 rad²/s³). The guide still gives 85 and 24 as a "variance q", and four catalog presets still use that old scale: Input 4 kHz Precision (140), Input 8 kHz Esports (220), GyroAim Precision (18) and FlickStick Snappy (64). Running the engine's DampedKalmanAxis1D on a 1000 px flick in 100 ms: default lags 10.5 px and overshoots 5.2 px; the 4 kHz "precision" preset lags 127.9 px and overshoots 140 px (still 42 px off 50 ms after the stop); the 8 kHz "esports" preset lags 81.7 px. The "snappy" gyro preset (64) is slower than the default (240): 0.351 rad against 0.262 rad of error 20 ms after a π-rad flick.
- Expected: guide and presets in the code's unit (the newer ProEsports_8kHz pack uses 450000 and lags 2.1 px).
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-docs/kalman.cpp` (minimum-jerk flick fed through `DampedKalmanAxis1D::update` at the preset's polling rate).
- Found by: hunt-docs

### 74. Two ruts in one track in the same step create sand
- Where: `OrraMetal/Engine/Physics/FrontierNext/GranularAndTerramechanicsEngine.hpp:237` (calibrateStampBermVolumeScale, at queue time); `GranularAndTerramechanicsEngine.h:1044` and `:1053` (evalGranularApplyStampsCell)
- Observed: each stamp's berm is sized at queue time from the bed as it is before any stamp, but stamps in one step are applied one after another, so a later stamp carves only what the earlier left and still raises its full berm. On the test's rut grid (32×32, 0.2 m cells) with a 2 cm sand bed, the test's tyre (4500 N, 0.30 × 0.30 m, slip 0.25) stamped twice at one spot in one step takes the volume from 0.81920 to 0.82072 m³ (+1.9e-3), and four times to 0.82544 m³ (+7.6e-3). Front and rear wheels in one track do this every step.
- Expected: carved volume = berm volume, within the 1e-3 the test asserts (`GranularFlightAndNavalPhysicsTest.mm:457`). One stamp, or a 0.5 m bed, stays exact.
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-conserve/granular.cpp` (evaluateTireContact with carve, then applyPendingStampsCpu).
- Found by: hunt-conserve

### 75. A lasting touch raises AI awareness once per tick
- Where: `OrraMetal/Engine/AI/Perception.hpp:1018` (touch stimulus added as an impulse); `OrraMetal/Engine/AI/Senses/SensoryCommon.hpp:456` (every Touch* observation forwarded as one)
- Observed: TouchSense emits a TouchThermal observation every tick while a heat source is in range, and the bridge turns each into a TouchStimulus that adds at least 0.05 to awareness with no dt. A 6 kW lamp 3 m from a human guard (intensity 0.087, not flagged a threat) takes the guard to Investigating in 0.50 s at 10 Hz, 0.167 s at 30 Hz, 0.083 s at 60 Hz and 0.042 s at 120 Hz; at 0.5 s awareness is 0.434 at 10 Hz and 1.0 (Combat) at 30 Hz and above. Sight and proximity in the same function use gain × dt.
- Expected: the same awareness over time at any tick rate, as for sight and proximity; a steady warm lamp should not by itself put a guard into Combat.
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-rate/touch.cpp` (SomatosensorySystem with one ThermalSource, forwardObservationToPerception, PerceptionSystem with default config, 2 s at 10/30/60/120 Hz).
- Found by: hunt-rate

### 76. Replicated rotations are twice as coarse as the network guide states
- Where: `OrraMetal/Engine/Network/Frontier/EncryptedDeltaReplication.hpp:2032` (smallest-three packing) and `:2155` (rotation dirty test); guide `OrraMetal/Engine/Docs/Network/FrontierEncryptedDeltaAndLagComp.md:401`
- Observed: the guide gives "~0.08°" rotation error and a "~0.57°" dirty threshold for rot_delta_dot_threshold 0.99995. With the default config, the identity rotation comes back as (0.00069, 0.00069, 0.00069, 0.999999), 0.137° off, because 2^bits − 1 levels put no level at 0 (the same flaw as #69, in this second replication path). A turn of 1.2° from the baseline is not marked dirty and is never sent; 1.25° is. The threshold compares |dot| of quaternions, and the angle between rotations is 2·acos|dot| = 1.15°, not acos|dot| = 0.57°.
- Expected: the guide's own bounds (0.08° error, 0.57° threshold), or a guide that states 0.14° and 1.15°. Position and velocity zero come back at the guide's stated half-step (7.8 mm, 0.031 m/s per axis), so those are within its table.
- Evidence: probes `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-edges/net.cpp` and `net2.cpp` (DeltaSnapshotQuantizer with the default config; quantizeEntity/dequantizeEntity, and computeDirtyMask against an identity baseline for turns about z of 0.57° to 1.5°).
- Found by: hunt-edges

### 77. A tumbling body loses its spin energy, and the gyroscopic test cannot see it
- Where: `OrraMetal/Engine/Physics/Rigid/ParallelSolver.hpp:509-545` (applyImplicitGyroscopicTorque); test `OrraMetal/tests/JoltPhysicsUpgradeTest.cpp:1204`
- Observed: the implicit-Euler step is rescaled to the old |L| every tick, so |L| holds by construction, and |L| is all the test checks (to 8%). Energy is not held. The test's own plate (box 2×15×30 cm, 800 kg/m³, ω (0.5, 12, 0.5), no damping, no gravity) at 120 Hz: kinetic energy 0.972 of the start after 1 s, 0.834 after 10 s, by which time the intermediate-axis tumble has died and it spins about the major axis (ω local (9.98, −0.31, 0.43)). The world L vector turns 3.4° and is off by up to 9.3% of its size. It depends on the rate: 0.851 at 240 Hz, 0.916 at 480 Hz after 10 s.
- Expected: a torque-free body keeps its energy and its world angular momentum, as the comment at `:509-511` promises ("eliminating implicit-Euler dissipation"). The test should check energy and the L vector, not |L|.
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-tests/gyro2.cpp` and `gyro3.cpp` (the test's setup, 120 and 1200 ticks at 120/240/480 Hz).
- Found by: hunt-tests

### 78. The sequencer's packed quaternion is three times less precise than its header says
- Where: `OrraMetal/Engine/Cinematics/Sequencer.hpp:194-246` (PackedQuat64 pack and unpack); also `Docs/Cinematics/CinematicSequencerManual.md:462`
- Observed: both promise "< 0.0012 deg max angular error". Over 2 million random unit quaternions the worst round trip is 0.00387°, at (0.5094, −0.4563, 0.5128, 0.5190). Near the corner where all four components are about 0.5, the rebuilt fourth component sqrt(1 − a² − b² − c²) carries the rounding of the other three, so the error is about 3× the single-component bound.
- Expected: < 0.0012°, or the header and manual stating about 0.004°. Camera keys are stored this way (`:1439`).
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-edges/quat.cpp` (pack then unpack; angle from the chord, 4·asin(|q − r|/2), in double, so float rounding of the reference does not count).
- Found by: hunt-edges

### 79. Net sync rotations err six times the header's stated bound
- Where: `OrraMetal/Engine/Gameplay/DeterministicNetSync.hpp:141` (writeSmallestThreeQuat; read back by readSmallestThreeQuat at `:263`)
- Observed: the header says the default 10 bits per component give "< 0.0007 rad max error". Over 1 million random unit quaternions, write then read gives a rotation error up to 0.00427 rad (0.245°), at (−0.5113, 0.4545, −0.5282, 0.5030). 0.0007 rad is half of one component's step (1.414/1022 / 2), not the error of the rotation, which combines three components and the rebuilt fourth.
- Expected: < 0.0007 rad as stated, which needs about 13 bits per component, or a comment that states about 0.0043 rad.
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-edges/approx.cpp` (BitWriter::writeSmallestThreeQuat then BitReader::readSmallestThreeQuat, default 10 bits; angle = 4·asin(|q − r|/2) in double).
- Found by: hunt-edges

### 80. The neural tanh misses its stated accuracy from |x| = 4
- Where: `OrraMetal/Engine/AI/TinyNeuralAI.hpp:172-182` (neural_detail::fastTanhScalar)
- Observed: the comment promises "max abs error < 1.5e-5 on [-5, 5]". The Padé form exceeds that from |x| = 4.01: 4.2e-5 at 4.5, 8.5e-5 at 4.9 and 9.6e-5 at 4.97, which is 6.4× the bound. The clamp to ±1 at 4.97 adds only about 1e-6.
- Expected: < 1.5e-5 on [-5, 5] as stated, or the comment limited to [-4, 4].
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-edges/approx.cpp` (4 million points on [-5, 5] against std::tanh in double).
- Found by: hunt-edges

### 81. Steel, concrete and aluminium walls in the fire solver hold about a thousandth of their real heat
- Where: `OrraMetal/Engine/Physics/FrontierNext/ThermodynamicsAndFirePropagation.h:394-398` (thermoCellHeatCapacityJPerK)
- Observed: solid cells add 2400 (steel), 1800 (concrete) and 1600 (aluminium) J/(m³ K). A 0.5 m steel cell therefore holds 451 J/K, only three times the air beside it (151 J/K). With the default grid sealed and the gas at 1100 K, the test's `seedStructuralSteelBeam` member at 293 K reaches 923 K (650 °C, yield 0.35) in 0.58 s.
- Expected: steel ρc ≈ 7850 kg/m³ × 440–600 J/(kg K) ≈ 3.5–4.7e6 J/(m³ K) (EN 1993-1-2, which the header cites for the yield curve), concrete ≈ 2e6 and aluminium ≈ 2.4e6. That gives about 4.9e5 J/K for the cell and tens of minutes to an hour to reach 650 °C. The engine's own `makeForgedSteelThermoDesc` uses 14800 J/(m² K) for 4 mm of steel, which is 3.7e6 J/(m³ K) (`Docs/Materials/WeatheringAndFrontierMaterials2030.md:750`).
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-conserve/steel.cpp`, default config, dt 0.02 s.
- Found by: hunt-conserve

### 82. The BRDF fitter's energy audit passes materials that reflect 25% more light than they receive
- Where: `OrraMetal/Engine/Materials/Frontier/InverseBrdfFitter.hpp:286-325` (auditHemisphericalAlbedo) and `:877` (energyConserved); tests `OrraMetal/tests/FrontierMaterials2030Test.mm:1064`, `:1084`, `:1091`, `:1096`
- Observed: the audit integrates on a fixed 16 × 16 midpoint grid of outgoing directions (defaults 8 and 16), which steps over any lobe sharper than about 0.2 rad, so it reports the lobe as nearly absent. Against a 512 × 1024 grid over the same incoming angles: white diffuse with a clear coat at roughness 0.03, audit 0.967, true 1.248; the same with full sheen, audit 0.807, true 1.118; white diffuse dielectric (F0 0.16) at roughness 0.05, audit 0.986, true 1.186. All three get `energyConserved = true`. Smooth metals are right only by chance (white metal at roughness 0.4: audit 0.780, true 0.803).
- Expected: `maxHemisphericalAlbedo` is the "verified max directional-hemispherical albedo <= 1.0" its field comment (`:44`) promises, so a fit that creates energy is flagged. The tests take the flag on trust, so they cannot fail for a sharp fitted lobe.
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-tests/audit.cpp`, calling `auditHemisphericalAlbedo` and `evaluateOrraBrdfRgb` directly.
- Found by: hunt-tests

### 83. The entity guide gives the animation/IK domain 60 Hz and a conflict that no longer exists
- Where: guide `OrraMetal/Engine/Docs/Core/EntityAndComponentModel.md:763`, `:890`, `:1522`; code `Core/Engine.hpp:52`, `:66`, `:84`
- Observed: the guide says `EngineFramePlan::kAnimationIkHz` and `engine_config.json`'s `animation_ik_hz` default to 60 Hz, warns that they "differ" from the scheduler's 120 Hz, and gives the range [1, 1000]. The engine loads 120 from the config, `kAnimationIkHz` is 120 Hz, and `animation_ik_hz` 5000 is accepted (the reader allows up to 1e9). The preset catalog inherits the error: `SubsystemPresetsCatalog.md:228` and `:246` describe their presets as raising animation_ik_hz "60 -> 120" when they change nothing.
- Expected: the guide gives 120 Hz, the code's range, and no warning about a mismatch that isn't there.
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-docs/cfgs.cpp` (loads `EngineConfig` through `ConfigRegistry`, prints `kAnimationIkHz.hertz()`, then loads 5000 from memory).
- Found by: hunt-docs

### 84. The fluid guide documents air and SWE settings that never reach the kernels, and blames a config value that isn't shipped
- Where: guide `OrraMetal/Engine/Docs/Physics/Fluids/FluidsThermoAndSparseVdb.md:391-392`, `:1378`, `:1395`; code `Physics/Fluids/FluidGasCompute.hpp:327-375` (config) and `:184-205` (AirParams)
- Observed: the guide says `fluid_gas_compute_config.json` ships `air_velocity_damping` 0.995 and `air_scalar_damping` 0.992 in [0, 1], and its troubleshooting table says this is why smoke and wind "die out unexpectedly fast". The engine loads 0.05 and 0.03, in the range [0, 20]. Also, none of the 18 `swe_*`, `air_*`, `particle_*` and `xpbd_*` values that the config table says control the kernels is ever copied into `AirParams` or the SWE parameters anywhere in the engine. `PhysicsStudio::fluidGasConfig()` only stores the config. The test that claims to check "air damping config wiring" (`tests/MaterialsFluidGasTest.mm:2101-2143`) builds `AirParams` by hand. Only the Studio binding copies `sweDtS`.
- Expected: the guide matches the shipped values, and the engine passes its config to the kernels. Otherwise the guide should say the caller fills `AirParams`.
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-docs/cfgs.cpp` (loads `FluidGasComputeConfig`: 0.05 and 0.03). A search of `OrraMetal/Engine` and `AliceSlop/Source` finds `AirParams` only in its own header and the test, and `airVelocityDamping` and `sweDtS` only in the loader.
- Found by: hunt-docs

### 85. The ragdoll guide gives solver defaults twice what the engine runs
- Where: guide `OrraMetal/Engine/Docs/Physics/Ragdoll/ArticulatedAndEuphoriaRagdolls.md:525`, `:527-528`, `:539`; code `Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp:122-136` with `anatomical_ragdoll_constraints_config.json`
- Observed: the guide gives `substeps_per_frame` 4, `solver_iterations` 4, `self_collision_iterations` 3 and `initial_zone_capacity` 32. The engine loads 2, 3, 2 and 16. That is 6 constraint passes a frame instead of 16, and 2 self-collision passes instead of the 3 that the guide's "final pass = exact 0.0 mm polish" note relies on.
- Expected: the guide gives the shipped defaults, or the config ships the documented ones.
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-docs/cfgs.cpp` (`AnatomicalRagdollConstraintsConfig::loadDefaultConfig`).
- Found by: hunt-docs

### 86. At 120 Hz and above an AI never forms a belief about whom it sees
- Where: `OrraMetal/Engine/AI/Perception.hpp:908-911` (a belief under 0.01 is dropped before this tick's sight is added); gain at `OrraMetal/Engine/AI/Perception.hpp:950-951`
- Observed: each tick the belief is decayed and dropped if below 0.01, then sight adds gain × dt. When one tick's gain is under 0.01 the belief is wiped and rebuilt from zero every tick, so confidence never rises. A guard (default profile and config) watching a target in plain view for 2 s: at 20 m, confidence 1.000 at 30 and 60 Hz but 0.009 at 120 Hz, 0.007 at 144 Hz, 0.004 at 240 Hz; at 8 m, 1.000 up to 144 Hz and 0.006 at 240 Hz. Awareness still reaches Combat, but 2 s after the target slips behind cover the guard at 30/60 Hz keeps a belief at 0.787 while at 120 Hz and above it has none, so Search has no last-known position.
- Expected: confidence and memory of a seen target the same at any tick rate; 0.787 two seconds after hiding, as at 30 and 60 Hz.
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-rate/beliefrate.cpp` (PerceptionSystem, one agent, one target at 8/20/26 m, clear LOS for 2 s then blocked for 2 s, at 30/60/120/144/240 Hz); trace in `hide.cpp`.
- Found by: hunt-rate

### 87. "Centiseconds since last seen" runs at the wrong speed for most tick rates
- Where: `OrraMetal/Engine/AI/Perception.hpp:896-907` (TargetBelief::lastSeenCs advanced by round(dt × 100) each tick)
- Observed: the rounding is applied per tick, not to the total. After a target has been hidden for 3.000 s (ageSec 3.000 at every rate), lastSeenCs reads 270 (2.70 s) at 30 Hz, 360 (3.60 s) at 60 and 120 Hz and 432 (4.32 s) at 144 Hz; at 200 Hz and above round(dt × 100) is 0 and it never advances.
- Expected: 300, by the guide's own unit and resolution ("centiseconds, 0.01 s, [0, 655.35] s", `Docs/AI/HtnPlannerAndCoreTactics.md:399`, `:1314`), at any tick rate.
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-rate/lastseen.cpp` (target seen 2 s then behind cover 3 s, default config, 30/60/120/144 Hz).
- Found by: hunt-rate

### 88. The sensory cortex counts a lasting cue again every tick
- Where: `OrraMetal/Engine/AI/Senses/SensoryCortex.hpp:754` (each observation adds at least 0.10 log-odds, no dt); decay per second at `:540-545`
- Observed: a steady cue is re-observed each tick and each observation is added as fresh Bayesian evidence, at least +0.10 log-odds even when its own likelihood ratio is negative, while forgetting is per second. A 6 kW lamp 3 m from a human guard (TouchSense intensity 0.087, confidence 0.49, so the evidence itself says less than even odds) gives a fused belief of 0.582 after 1 s and 0.649 after 3 s at 10 Hz, 0.887 and 0.992 at 30 Hz, 0.991 and 1.000 at 60 Hz, 1.000 from 1 s at 120 Hz.
- Expected: the same belief over time at any tick rate (the guide calls it Bayesian fusion of independent cues; the same lasting cue seen again one tick later is not independent evidence).
- Evidence: probe `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-rate/cortex.cpp` (SomatosensorySystem with one ThermalSource feeding SensoryCortexSystem, humanGuard profiles, default configs, 3 s at 10/30/60/120 Hz).
- Found by: hunt-rate

### 89. `orra lock` kills the job it runs after two minutes
- Where: `OrraMetal/Engine/CLI/OrraCli.mm:2932` (the lock command builds a `SubprocessSpec` and never sets its timeout), which takes the default `timeoutMs = 120000` from `OrraMetal/Engine/Build/BuildProvenanceAndPackager.h:396`
- Observed: any command run as `Tools/orra lock -- <command>` is sent SIGTERM at 120 s with "subprocess exceeded timeout of 120000 ms", whatever it is. Studio's build (`OrraMetal/Studio/build.sh`, which wraps itself in `Tools/orra lock`) was killed this way on 17 Dec at 16:2x. There is no option or config key to change it.
- Expected: a job runs for as long as it needs while it holds the lock. The engine's own guide runs long jobs this way: `Tools/orra lock -- make -f OrraMetal/Makefile Saved/OrraMetal/orra-dag` and `Tools/orra lock -- ./Saved/OrraMetal/OrraDagPipelineBenchTest` against an Unreal baseline (`Docs/Build/OrraDagIncrementalBuildVersioningAndAB.md:207, 509, 549`). `runSubprocess` already treats a timeout of 0 as none (`BuildProvenanceAndPackager.hpp:674`).
- Evidence: b37's log (`Saved/OrraMetal/Studio/stage/build/b37.log`) and the task output: "orra lock: error: [SubprocessTimedOut] /bin/bash: subprocess exceeded timeout of 120000 ms".
- Found by: coordinator
- Status: **fixed** at 16:48 on 17 Dec (`OrraCli.mm:3155`: the lock command defaults to no limit and takes `--timeout-ms`), and in the installed `Saved/OrraMetal/orra` built at 16:49.

### 90. A fading theory-of-mind belief freezes and is never forgotten at high tick rates
- Where: `OrraMetal/Engine/AI/Character/BeliefAndTheoryOfMind.hpp:968-977` (decay applied per tick to a Unit16 confidence, which rounds to the nearest 1/65535 at `:58-63`)
- Observed: once one tick's decay is under half a step of Unit16 it rounds to nothing and the belief stops fading; above that, the rounding alters the rate. A directly seen hostile location (default 0.015/s, pruned below 0.08) is pruned at 168.4 s at 30 Hz, 170.9 s at 60 Hz and 168.3 s at 120 Hz, but at 240 Hz it sticks at 0.1221 from about 160 s and is never pruned. With a slower `direct_belief_decay_per_sec` of 0.005 it is pruned at 512.7 s at 20 Hz and 518.9 s at 30 Hz, but at 60 Hz it sticks at 0.0916 and is never pruned.
- Expected: exp(-k t) at any tick rate: pruned at 168.4 s (k 0.015) and 505.1 s (k 0.005), as the config's per-second unit says.
- Evidence: probes `/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-rate/tom.cpp` and `tom2.cpp` (one NPC, one SawDirectly belief at 1.0, evaluateBatch + pruneExpiredBeliefs each tick).
- Found by: hunt-rate

### 91. Whether cloth tears depends on the step rate
- Where: `OrraMetal/Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp:603-610` (tear test on the strain of the predicted, not yet projected, positions)
- Observed: the tear threshold is compared with the strain before the constraint is solved, which includes this step's inertial overshoot (growing with dt²) and, at the default 1 solver iteration, an unconverged solve. On the binding's hanging sheet (its test's fallback weave), with a steady hem load from 1 s: at 500 m/s² the sheet tears off (247 edges) at 30 Hz, loses 17 edges at 60 Hz and holds, untorn, at 120 and 240 Hz (hem settles near z 0.84 m); at 1000 m/s² it tears off at 30 and 60 Hz and holds at 120 and 240 Hz; at 2000 m/s² it tears off at 30 and 60 Hz, loses 17 edges at 120 Hz and holds at 240 Hz.
- Expected: one answer at any rate: tearing when the tensile strain of the cloth under the load exceeds its tear strain (`:603` "rip cleanly if tensile strain exceeds threshold"; the threshold is derived from the textile's tear energy at `:1291-1298`).
- Evidence: binding `Physics/Frontier/XpbdSoftBodyCloth`, over: windAccelMps2.y 0, hemAccelMps2 0 until 1 s then 500/1000/2000, 6 s at 30/60/120/240 Hz (`/private/tmp/claude-501/s/476278734901/scratchpad/hunt/hunt-rate/four.py`).
- Found by: hunt-rate

### 92. A limb of five or more links rolls out to NaN and is still reported valid
- Where: `OrraMetal/Engine/Physics/FrontierNext/DifferentiablePhysicsEngine.hpp:1013-1029` (forwardAndBackwardArticulated, the step loop), `:1118` (res.valid = true)
- Observed: the engine admits up to 8 links (`kDiffMaxArticulatedLinks`, config `max_articulated_links` 8) and ArticulatedLimbSpec gives lengths, masses and inertias for all 8. The joint damping −kd·dq is applied explicitly, so the light distal links (inertia 0.0026 to 0.0013 kg m²) diverge. With the spec's own kd 1.2, dt 0.01 s and 60 steps, zero torques and kp 0, 5, 6, 7 and 8 links all end with loss, end effector and gradients NaN, and `valid` true; 2 to 4 links are finite. At kd 0 the 5- and 8-link limbs are finite (loss 3.30, 4.03), so the damping term is the cause. solveArticulatedReachLbfgs then reports NaN initial and final loss.
- Expected: a finite rollout for every link count the engine admits (damping taken implicitly, or a step limit), or `valid` false when the state stops being finite.
- Evidence: binding `Physics/FrontierNext/DifferentiablePhysicsEngine#Reach`, input {"linkCount": 5, "kd": 1.2, "dtS": 0.01, "steps": 60, "maxIterations": 1} → rollout.loss null (NaN), valid true; {"linkCount": 5, "kd": 0} → loss 3.30.
- Found by: hunt-edges

### Studio fluid clock and endpoint

`OrraMetal/Studio/Bench/Bindings/Physics.Fluids.mm` rounded the number of physical steps per displayed frame, then forced at least one. A 0.3 mm/s supply for two seconds added 0.7200 mm at 24 Hz, 0.6000 mm at 60 Hz and 1.2001 mm at 120 Hz. A held frame repeated the last APIC drag impulse. A multi-step frame could drop earlier impulses. `OrraMetal/Studio/Bench/Run.hpp` also dropped the last sample if the plot stride did not divide the full step count. A 601-step run at 60 Hz reported 10 s instead of 10.01667 s. A partial physical step must retain its rain and integrated gravity. An emitted final observation must include the actual last step.

### A successful build could omit every physics binding

The native `Tools/orra bind` path discovered `AE.framework` from a header inside `CoreServices.framework` and asked the linker for a separate `AE` library. The failed link then produced a host-only executable and reported success. The resulting program rejected `bind.run` for `Physics/Fluids/FluidGasCompute`. Only the outer framework in each dependency path should be linked. A failed required unit must preserve the previous working binary, report the failure and require a complete rebuild before claiming success.

### Sliding friction can point across the slip on an offset contact

- The exact island solver in `OrraMetal/Engine/Physics/FrontierNext/ExactIslandAndSymplecticSolver.hpp` scaled an unconstrained tangential impulse to fit the friction disk. At a corner, rotation couples the normal and the two tangent directions. Radial scaling can leave the friction vector oblique to the final slip, even with a negligible normal residual.
- On the unmodified header `41ebf79ce9d31d`, 1,266 of 3,888 rotated box trials failed to converge. The largest tangential velocity residual was 3.39854 m/s. A 2.4 kg example with tangential velocity −18 m/s, closing speed 0.35 m/s, friction 0.13 and zero restitution left 0.012201 m/s. The 1,296 separating controls stayed free. This is a single contact, separate from the stacked-body report in item 36.
- Combat reproduced this through the ordinary rigid-body entry. The correction eliminates the normal equation in each sliding block, solves for a nonnegative friction multiplier and audits the final velocity. The new point entry accepts the caller's reduced inverse mass and relative velocity and runs the same solver. It issues no movement or damage event.
- `OrraMetal/tests/ExactPointContactTest.cpp` checks the rigid box against the reduced point across sizes, directions, rotations, masses, friction, bounce and approach, plus invalid input and gap cases. All 3,888 passed on the revised header with a maximum velocity residual of 2.19 × 10⁻¹⁴ m/s or less. The game still owns the response to the resulting impulse.

### The transient GPU sphere test treated the final count as a peak

The 4,096-body comparison in `OrraMetal/tests/ExactSymplecticAndLargeWorldGpuPhysicsTest.mm` required over 500 contacts at step eight. On the current M5 Max build, the transient burst yielded 4,548, 4,548, 4,548, 4,548, 4,298, 1,524, 175 and 175 contacts. The runner reports the current step. Independent prefix replays now check coverage of every contact, burst density and equality to the original uninterrupted batches. A second, co-moving free-fall case requires exactly 2,048 touching pairs after all eight steps. The original CPU/GPU parity and 100,000-body checks stay in place. Neither the runner nor the launch settings have changed.

---

## Verified Resolution Ledger (`#1–#92`, Apple M5 Max, 2026-12-18)

All 92 numbered engine bug reports (`#1–#92`) were audited directly against source, headers, guides, and physical law before fixing; lockless invariants, zero arbitrary mutexes/constants, and zero hot-path steady-state heap allocations were preserved throughout.

### Verification Evidence (CPU + Metal 3.1 GPU + Studio/CLI)
- **Core, Scheduling, Persistence, Config & CLI (`#7–#15`, `#68–#70`, `#73`, `#83`, `#89`):**
  - `CoreArchitectureTest`, `EventTickSchedulerTest` (`#7` negative rvalue-ref/temporary compile check verified via dependent C++20 `requires`), `ConfigSystemTest`, `FrontierPersistenceTest`, `AdoptionPlatformAndBaselineTest`, `CrossPlatformI18nReflectionScriptingTest` (`#13` Bosnian/Croatian/Serbian plural rules), `ConcurrencyLocklessAuditTest`, `AllCoreScalingTest`, `DeterministicResourceBrokerModelCheckTest` (Suites 0–4), and `OrraMetal/Studio/build.sh --test` (`319/319` Studio/MCP checks, `155` compiled bindings, `failed_compile=0`, `#89` lock timeout removed) — **ALL PASS**.
- **AI, Navigation, Crowds & Perception (`#4–#5`, `#16–#28`, `#75`, `#86–#88`, `#90`):**
  - `FrontierAiCoreTest`, `FrontierNavigationTest`, `CharacterBeliefsNemesisPresenceTest`, `CharacterPsychologyAndDrivesTest`, `ComposableSensesTest`, `HtnAndGraphTest`, `FrontierAiNextGenTest` (100K GPU crowd `0.246 ms` p50), and `CrowdsSwarmsAndMultiModalNavTest` (`#18`, `#27`, 10K crowd `0.842 ms`, `1T==NT` bitwise) — **ALL PASS**.
- **Rigid/Articulated Physics, Granular, Thermo/EM/Fire, Cloth & DiffPhys (`#3`, `#29–#48`, `#58–#59`, `#71–#72`, `#74`, `#77`, `#81`, `#84–#85`, `#91–#92`):**
  - `JoltPhysicsUpgradeTest` (`#29–#33`, `ParallelSolver` 512-stack `1T==18T` bitwise parity), `FrontierRigidPhysicsTest`, `FrontierRagdollTest` (`#85`), `PhysicsConcurrencyDeadlockAuditTest`, `VehicleAndMachineryTest` (`#34–#35`), `CombatDestructionTest` (`#41`, `#45`, `#59`), `GranularFlightAndNavalPhysicsTest` (`#74`, 0 allocs), and `ThermoElectroBioAndNonEuclideanPhysicsTest` (`#3`, `#71`, `#72`, `#81` physical NIST/EN 1993-1-2 solid volumetric heat capacities paired with physical SI solid thermal conductivities `k = 1.4 / 45 / 205 / 0.15 W/(m·K)`, CPU↔GPU parity `maxRelErr=4.20e-05` in `0.500 ms`, 0 allocs) — **ALL PASS**.
- **Biomechanics, Animation & Audio (`#60–#67`):**
  - `FrontierAnimationTest` (`#60–#64`), `FrontierAudioNextGenTest` (`#66`, HW-RT `0.134 ms`, UPOLS `1.55e-06`), and `FrontierBiomechanicsTest` (`#65` contact separation/ovalization parity + `#67` generic 70 kg adult base defaults + `biomechanics.ballet_dancer_athletic` curated preset; CPU↔GPU parity unified via `#pragma clang fp contract(off)` + `metal::precise::sqrt/divide` + explicit `bDot3/bCross` yielding `pos=2.87e-04 cm`, `norm=1.57e-03`, 65K×226 GPU `0.0421 ms` p50) — **ALL PASS**.
- **Rendering, Shaders, Materials, Graphs & Networking (`#1–#2`, `#6`, `#49–#57`, `#69`, `#76`, `#78–#80`, `#82`):**
  - `GraphCompilerNativeTest` (7/7 suites, `maxUlp=0`), `FrontierMaterials2030Test` (`#82` BRDF white-furnace energy conservation verified, `16.2×` leaner memory), `FrontierNetGraphTest` (266,315/266,315 checks, `#78` & `#80` verified, `0 ULP` Metal GPU IR), and `MultiplayerVoipAoiAndLagCompTest` (`4,884/4,884` checks, `#69`, `#76`, `#79`) — **ALL PASS**.
- **Governance & Config Mirror:** `Saved/OrraMetal/orra lint OrraMetal/Engine` (`0` errors on Engine Character/Input/Biomechanics/Physics updates), `orra presets validate` (`0` errors), and `orra mirror` (`0` Engine config violations, `0` Engine boundary violations across 316 Engine configs).

---

## Integration Supervision Defects Found & Closed (`2026-12-18`, Apple M5 Max)

### 93. `RG11B10Float` 3-channel alpha loss on `hAtmosphere` and `hOitVfx` produced all-black frames
- Where: `OrraMetal/Engine/Render/EngineFrameRenderer.hpp:800-802`
- Observed: `hAtmosphere` (transmittance in `.w`) and `hOitVfx` (OIT alpha in `.w`) were allocated as 3-channel `TextureFormat::RG11B10Float`, causing Metal reads of `.w` to return `1.0f` and `orraHdrComposePass` to multiply scene radiance by `(1.0 - 1.0) = 0.0`, rendering `(0,0,0)` on `SceneClient` and `EngineFrameRendererTest`.
- Expected & Fix: Allocated both attachments as 4-channel `TextureFormat::RGBA16Float`; verified live RGB output (`221,91,100` / `91,220,100`) and `11/11` `EngineFrameRendererTest` suites.

### 94. `OrraScriptCompiler` coroutine global sync clobbered `vmArgPassBase` arguments
- Where: `OrraMetal/Engine/Scripting/OrraScriptCompiler.hpp:5867-5897`
- Observed: `syncGlobalsToCoro` / `syncGlobalsFromCoro` copied the contiguous register span starting at `vmMetaBase`, overwriting `[vmArgPassBase .. vmGlobalsBase)` and zeroing coroutine arguments on resume.
- Expected & Fix: Split the sync around `[vmArgPassBase .. vmGlobalsBase)`; verified `13/13` `OrraScriptAndGameplayGraphTest` suites (`0` steady allocs).

### 95. `MaterialGraphCompiler` generated MSL preamble failed Metal 3.1 `-Werror` compilation
- Where: `OrraMetal/Engine/Materials/MaterialGraphCompiler.hpp:4562-4568`, `:6130-6132`
- Observed: Generated shaders emitted bare program-scope `constexpr float` without `constant` address-space qualifier / `__attribute__((unused))` and mismatched `uint tgIdx` against `uint2 lid`, failing strict `-std=metal3.1 -fmetal-math-mode=safe -Werror`.
- Expected & Fix: Emitted `__attribute__((unused)) constant constexpr float`, `enum : uint`, and `uint2 tgPos [[threadgroup_position_in_grid]]`.

### 96. `CharacterMovementController` 120 Hz ledge-corner false steep-slope & overhang uncrouch lip embedding
- Where: `OrraMetal/Engine/Character/CharacterMovementController.hpp`
- Observed: At 120 Hz, a capsule hemisphere grazing a 90° box ledge corner produced a sloped normal that cleared `coyoteTimerSec` (breaking tick-rate parity), and `hasStandingClearanceAt` shrank the probe radius by `0.5 cm`, allowing uncrouch into an overhang lip and wedging forward motion.
- Expected & Fix: Added downward center-ray verification (`isTrueSteepSlopeUnderFeet`) and full-radius + skin-width standing clearance probe (`minDistanceToScene > 0`); verified `EngineTickRateIndependenceTest` (30–240 Hz, `0.0057 cm` spread) and `12/12` `CharacterControllerAndPlayerInputTest` suites (`0` allocs).

### 97. `ApplicationShell` 64-bit ns-to-audio overflow, capture callback replacement, `GpuScene` ahead-of-GPU handoff leak, and `SystemScheduler` worker domain collisions
- Where: `OrraMetal/Engine/App/ApplicationShell.hpp`, `OrraMetal/Engine/Render/Scene/GpuScene.hpp`, `OrraMetal/Engine/Core/SystemScheduler.hpp`, `OrraMetal/Engine/Core/EventBus.hpp`, `OrraMetal/Engine/UI/UiEngine.hpp`, `OrraMetal/Engine/Import/StandardAssetImporters.hpp`, `OrraMetal/Engine/Audio/AudioStreamDecoder.hpp`, `OrraMetal/Engine/API/AudioStudio.hpp`
- Observed: (a) `(presentationTimeNs * audioSampleRateHz) / 1e9` overflowed `uint64_t` at `432,000,000,000,000 ns` (`2289255926` vs expected `20736000000` @ 48 kHz); (b) starting capture overwrote the caller's `onGpuCompleted` callback; (c) `GpuScene::frameHandoff()` read mutable unfrozen revision/counts after freezing rev `N+1` without GPU upload; (d) `UiFontTextReactive`/`AssetImportCookWorker`/`AudioStreamWorker` hardcoded `Domain::Count + 0/+1/+2`, colliding with `allocateApplicationDomain` in 18/24 registration orders and silently losing `MaterialGraphCompiler`.
- Expected & Fix: (a) Exact `unsigned __int128` rational conversion in `nsToAudioSampleIndex`; (b) fan-out invokes caller `onGpuCompleted` before capture slot retirement; (c) atomic per-submitted-slot `GpuSceneFrameHandoff` snapshot in `markFrameSubmitted()`; (d) central `SystemScheduler::resolveApplicationDomain` + `unregisterDomain` + `EventBus::clearDomainWakes` across all workers (`0/24` collisions).

