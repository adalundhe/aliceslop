# Engine bugs found by running subsystems alone

Found on 17 December 2026 by running each OrraMetal subsystem through its Studio binding
(`OrraMetal/Studio/Bench/Bindings`) and reading the numbers. Every entry was reproduced by the writer who found it,
usually on the engine test's own setup. None has been independently rechecked by the coordinator yet. Each gives
the file and line, what came out, and what should have.

The full write-ups, with inputs, are in `Saved/OrraMetal/Studio/research/defects/bind-<group>.md`. The team board
has them as `studio-defects-33` (first batch) and `studio-defects-35` (second batch). No engine file was changed by
Studio; each bug belongs to its owner.

**Status** says who has taken a bug, where the board shows it. Everything else is open.

## Most important

| Bug | Where | Observed | Expected |
|---|---|---|---|
| Auto-exposure 34× too bright in daylight | `Render/PostProcess.metal:775` | The exposureScale floor of 0.01 is reached at EV100 6.91 (15 cd/m²), though max_ev100 is 16. At 512 cd/m², ev100 12.01 gives exposureScale 0.01 | 0.000291, by the line's own formula (the guide states both limits: `RenderGraphVisibilityAndTaa.md:930, 992`) |
| GGX pdf floor breaks energy conservation | `Shaders/OrraShaderExchange.hpp:1496, 1696`; integrator `:1631` | π·dDen² is floored at 1e-7, capping the NDF below roughness 0.116, and a coat lobe is always sampled with that capped pdf. A white metal integrates to 1.944 at roughness 0.1, 1.847 at 0.2 and 1.559 at 0.3. The test's own material gives 1.36 in all four renderers, so `allPassed` is false | ≤ 1.005 (comment at `:1634`). Without the floor: 1.00, 1.00, 0.99. **Lighting is tracing it (light-power731, light-cells734)** |
| Fire plume creates mass | `Physics/.../ThermodynamicsAndFirePropagation.h:526-535` | Fuel gas, heat and oxygen are added to a cell from the one below without being taken from it. In the test's sealed room, solid + gas grows from 30.08 kg to 54.83 kg in 7 s | Mass conserved |
| AI hearing depends on tick rate | `AI/.../Perception.hpp:961` (with `SensoryCommon.hpp:429`) | A heard sound is added once per tick, unlike sight and proximity (gain × dt). The same footsteps give awareness 0.47 at 10 Hz and 1.0 at 20 and 60 Hz by 3.5 s | The same at any rate |
| AI threat decay depends on tick rate | `AI/.../InfluenceMap.hpp:1192-1196, 1201` | Each decay step is truncated. Threat left after 20 s: 0.0051 at 5 Hz, 0.0034 at 60 Hz, 0.0018 at 120 Hz | 0.0052 at any rate |
| True side view is mirrored | `Tools/CharacterWorkbench.hpp:530-534`, `Docs/.../RiggingGeometryAndWorkbench.md:532` | The header and guide say TrueSideView shows "+X forward goes right". The view matrix puts screen right at world (-1, 0, 0) (lookAtRH: (0,-1,0) × (0,0,1)), so a subject facing +X faces left. OppositeSideView has +X on the right | The text and the view agree. Matters for every true side view (animation blocking) |
| Effects keep addresses of temporaries | `Core/Effect.hpp:51` | `fx::Env` holds addresses of temporaries: ASan stack-use-after-scope | No dangling references |

## Core, build, telemetry

| Bug | Where | Observed | Expected |
|---|---|---|---|
| Refused publish counted twice | `Core/EventBus.hpp:628-633` | One refused publish is counted both as refused and as dropped | Counted once |
| Headers that do not compile alone | `Build/OrraDagDaemonHotReloadRemoteCasAndBisect.hpp` (three classes lock an undeclared `mutex_`: 1245, 1613, 2953); `Physics/FrontierNext/IpcBarrierContactSolver.hpp:272` (`Vec3d` ambiguous with ExactIslandAndSymplecticSolver); `WorldDataLayersOfpaAndDesirePaths.h:449` (`owAbs` missing) | Five API/engine headers fail when included alone | Each header compiles by itself. **Physics has taken the IpcBarrier and OrraDag ones (physics-ipc509). Lighting's Compile707 fixed owAbs.** |
| Guide and code disagree on catch-up | Foundations/04 guide | The guide gives a default of 8; the header, the config and the reference guide give 4 (100 ms is 4 ticks of a 120 Hz domain) | One value |
| Memory guide asserts what the engine doesn't give | `Docs/.../JobsAllCoreAndMemory.md:951` | Asserts fragmentation > 0.2 | The engine gives 0.142857: fix the guide or the allocator |
| Framework enforcement can't be switched off | `Shaders/FeatureShaderGraph.hpp:1270` | `enforceFrameworks=false` still gives FSG_MISSING_FRAMEWORK MetalFX | No refusal when not enforced |
| Wrong plural rules | `Core/Extensibility/CrossPlatformI18nReflectionAndScripting.hpp:1245-1246` | Serbian, Croatian and Bosnian get the Russian rules: sr-RS 5 gives Many | CLDR: other |
| Console clamps integers but refuses floats | `Telemetry/Console.hpp:34` | "ai.maxAgents 99999999999999999999" is clamped to 256, but "r.lodBias 1e39" is refused as NonFiniteFloat | Clamped, as the "automatic clamping" comment says |
| Scene limits read by nothing | Core/Scene config | `max_vertices_per_mesh` and `max_indices_per_mesh` are read only by their loader and one config test | Enforced by importers, as the guide says |
| Tile blob, by reading | `StaticTileBlob.hpp:760` | See bind-core.md | — |

## AI and navigation

| Bug | Where | Observed | Expected |
|---|---|---|---|
| Fast-forward departs from stepping | `AI/Character/DrivesAndSchedules.hpp:934` | `fastForwardHours` parts company with stepped time at 24 h | The same drives either way |
| Social memory rounds by frame rate | `AI/SocialMemory.hpp:970-980` | 8-bit rounding at 30 Hz loses small changes | Rate-independent |
| Crowd diffusion per step | `AI/Crowds/CrowdsSwarmsAndMultiModalNav.hpp:3955` | Diffusion is applied per step, not per second | Rate-independent |
| Relation registry too small | HtnRelationRegistry | Advertises 768 game ids; only 256 can be stored | Stores what it advertises |
| Tests that cannot fail | The FlankLeft steering check, and one more (bind-minds.md, 6 and 7) | Assertions always pass | Tests that can fail |
| Breach payout | Tactics | A breach pays whatever the cover protected | See bind-minds.md, 7 |
| Squad never stands down | `AI/.../ArchetypeBuilder.hpp:606-611` | AiRuntimeWorld never clears its squad's threat. Both agents are Unaware from 30 s, the squad still in FlushFromCover at 60 s | Stand down |
| Cover on the wrong side | `AI/.../TacticalQuery.hpp:760-767, 819-822` | A wall counts as cover from a threat on the defender's own side of it. Threat 25 cm in front: cover 101 still scores 2.697 | No cover |
| Wide GRU silently truncated | `AI/.../TinyNeuralAI.hpp:1229, 1248, 580-585` | Evaluation takes only the fixed 32-float GRU state, so units past 32 start from zero every step. A 64-wide GRU gives INT8 output 0 of -0.337 against -0.195 (FP32 -0.192) | The whole state, or a refusal |
| Looser limits make longer paths | `Navigation/.../VolumetricNavOctree.hpp:919, 438-444` | 32.0 m at 89° against 21.7 m at 88.9°; 60.5 against 23.4 at 90° | Never longer |
| Flyers refused by a wide arch | `VolumetricNavOctree.hpp:404` | A flyer passes only if it fits at a leaf's centre: an 8 m arch refuses radius ≥ 3.3 m | Passes |
| GPU crowd has no runner | `AI/Frontier/GpuMassiveCrowdSim` | Its eight kernels are dispatched only by the test | A runner the engine calls |
| Dialogue cost claim | EmergentDialogue | Claims ≥ 20× leaner; measures 4.64× | The claim matches |

## Physics: rigid, joints, collision, vehicles

| Bug | Where | Observed | Expected |
|---|---|---|---|
| Stacked boxes fall by themselves (D1) | `Physics/Rigid/ParallelSolver.hpp` (`step`, 5317) | At 120 Hz, columns of 5 and 6 boxes of 20 cm topple untouched; at 60 Hz, two boxes fall | They stand and sleep |
| Joint break depends on step rate (D5) | `Physics/Rigid/Joints.hpp:1317` (and 495, 779, 974) | The impulse of one step is compared with `breakImpulseNs`: 12 N s breaks at 717 N at 60 Hz, 1425 at 120 Hz, 2867 at 240 Hz | Rate-independent |
| Joints 5× softer than their compliance (D6) | `Joints.hpp:328, 1070` | Compliance is used as gamma beside the ERP bias, so the sag is compliance / erp: 4.7 to 4.9e-6 m/N at 1e-6 | 1e-6 m/N |
| Pressed bodies sink in (D7) | ParallelSolver | 2 kg plate on a ledge: 1 cm in under 540 N at 120 Hz, 5.8 cm under 2500 N | Rests on the surface |
| Cast normal 5.5° off (D8) | `Physics/Collision/GjkEpa.hpp:1449` | A sphere cast at a box face gives (-0.9954, -0.0678, -0.0678) | (-1, 0, 0). The test checks x only, to 0.01 |
| Car can't be braked to rest (D3) | `Physics/Vehicles/VehicleAndMachineryDynamics.hpp:1336-1341, 1346-1348` | Full brake, clutch in: it stays at 0.892 m/s, held up by an engine kept at 0.75 of idle | At rest |
| Braked car rolls backwards (D4) | Same header | Clutch out: -0.83 m/s at 12.8 s, oscillating until 14 s | At rest without reversing (the test stops counting at 0.3 m/s, `:412`) |
| 1000:1 stack breaks apart | `Physics/FrontierNext/ExactIslandAndSymplecticSolver.hpp:1575-1932` | Under a bounded push (30 N s per step, below 98 N s of static friction) it converges on step 1, then fails (residual 6.0 m/s), creates 44.8 N s of momentum and comes apart in 0.4 s | Holds |
| Pins drift | `Physics/.../UnifiedMultiphysicsCouplerAndTribology.hpp:746-783` | The test's chain ends with 0.0553 m/s of relative pin velocity, growing with the substep (anchors stay fixed while the bodies move) | < 1e-4 (`IpcBarrierAndMultiphysicsTribologyTest.mm:926`) |
| Optimiser never converges | `Physics/FrontierNext/DifferentiablePhysicsEngine.hpp:336, 373-393, 411` (DiffLbfgsOptimizer::minimize) | Every curvature pair is dropped (s·y < 0) and the step never grows. Loss 1.585 to 1.559 in 80 iterations; the hand ends 1.76 m off | < 0.03 m (test `:912`). The gradient is correct |
| Point-triangle CCD cap (not proved) | CCD | Stops at the 256-subdivision cap with toi 0.0078 | 0.0100 (needs 681) |

## Physics: deformation, fluids, ropes, ragdoll, IK

| Bug | Where | Observed | Expected |
|---|---|---|---|
| Film on a slope doesn't run off | `Physics/Fluids/FluidGasCompute.metal:49-104` (`computeKtFaceFluxX/Y`) | A centred bed-slope source term is missing, so an even film on an even slope gets no force. Rain on an evenly falling street does not run off | Manning: 0.39 m/s, 0.124 m of summed depth at the low wall in 8 s (Audusse et al. 2004) |
| Zero-energy strike dents; taps add up (D12) | `Physics/Deformation/MultiScale/SurfaceDentGouge.hpp:146`, `.h:356` | Depth floored at 0.05 mm, and Kt − 1 summed over strikes. A 0 J strike gives Kt 1.53; twenty 1 J taps reach Kt 11.6, one 760 J blow 4.64 | Energy-consistent (Inglis gives 4.63 for two 380 J strikes, the code 6.14) |
| Foot never follows the ground down (D2) | `Physics/IK/TerrainIK.hpp:656-659` | `finalAnkleZ` is the larger of ground and animated foot. With the ground 20 cm lower, the sole hangs 20 cm over it and `pelvisDropCm` stays 0 | Foot to ground, pelvis drops |
| Slack rope reads 2.6× its tension (D9) | `Physics/Fields/CosseratRopesAndElectromagnetism.hpp:1889-1892` | The catenary reads 26.9 N at 4 iterations (10.4 at 32), and that number decides the snap | About 10 N |
| Finer substeps snap a rope (D10) | Same header, `setRodNodePosition` (781) | A pinned end moved once a step: a peak of 263 N at 8 substeps, 870 N at 32, which snaps a slackening rope | Independent of substeps |
| Recoil overstated (D11) | `Physics/Ragdoll/ArticulatedRagdoll.hpp:613` | `peakRecoilRad` is the turning rate × 0.08: 0.702 rad reported, 0.256 reached | What is reached |
| Arc nodes unbounded (not proved) | ElectromechanicsAndCircuitPhysics | A puddle reaches 996,671 K at 5 MV | A physical bound |
| Trainer aircraft can't hold level flight (not proved) | FlightAndAeroSurfacePhysics | No steady elevator holds level from the test's own start | Trimmable |
| Ocean, vortex noise, orifice | OceanSpectrumCoupler, AeroVortexField, `XpbdSoftBodyCloth.hpp:1044-1046` | To look at; see bind-physics-frontier.md, 2 to 4 | — |

## Rendering

| Bug | Where | Observed | Expected |
|---|---|---|---|
| Bent normal leans 17° | `GtaoAndTemporalVisuals.metal:343-346` | The |sin h| weight used by the visibility at 338-339 is missing. An open floor gives (-0.0775, -0.2841, 0.9557) | (0, 0, 1) |
| Stale aliasing fences | `RenderGraph.hpp` `reset()` (849-865), fence loop (1615-1640) | `placedScratch_` survives reset, so a frame with nothing placed waits on a fence for nothing (fenceCount 0 fresh, 1 after reset) | 0 |
| NaN polarization angle | `GlintPolarizedVrs.metal` near 368 | 0.5·atan2(u, q) with q = u = 0 at normal incidence gives NaN psi. The sky and the puddle also report the same axis in different ranges | Defined, one convention |
| LED volume buffers replaced without copying | `StageCraftLedVolume.hpp:657-678` | See bind-light.md | **Lighting is reproducing it (light-bind718)** |
| Adjoint ignores the roughness clamp | `OrraShaderIR.h:825` | The gradient differs from the clamped forward pass | **Lighting is reproducing it (light-bind718)** |
| Shader checker gate 3 | `Shaders/OrraShaderChecker.hpp:1614, 1602` | The CPU gate runs no white furnace; `firstFailFlags` is never set | **Lighting has a candidate (light-cells734)** |
| Pixel debugger's first fault | `OrraPixelDebuggerAndPsoGovernance.hpp:503`, `.metal:154` | The smallest x and smallest y are reported separately: (0,0) with 230 faults | (28,0), the first in row order |
| Afterglow depends on frame rate | `SpectralPolarizedMultiBounceTransport.h:2007` | The charge has no dt: 11.9, 23.7, 47.3, 94.5 at 15, 30, 60, 120 Hz | Rate-independent |
| Voxel GI thickens slabs and drops geometry | `VoxelIrradiance.hpp:468` | A 50 cm slab is voxelised 100 cm thick; geometry is dropped without a count when bricks run out | True thickness; a count of what was dropped |

## Materials, world, destruction

| Bug | Where | Observed | Expected |
|---|---|---|---|
| Frozen granite stiffer than steel | `Materials/MaterialTraits.hpp:439` | At 0.8 wetness, 52 to 239 GPa | The boost is meant for soft beds (comment) |
| Debris momentum | `World/.../DestructionSystem.hpp:221` | Debris carries 576 of the blow's 1650 N·s, and blocks the blow never touched spin faster as the energy rises | Momentum conserved |

## Bodies, animation, camera, audio

| Bug | Where | Observed | Expected |
|---|---|---|---|
| Vault sinks through the floor | `Animation/Frontier/SyncedInteractionWarp.hpp:331` | The warp moves the body below the floor | Above the floor |
| Creature foot slides; limits clamped | `NonHumanoidRiggingAndAnim.hpp:911-912`, `.h:42-47` | An arthropod's grounded foot sweeps a whole stride. Tentacle grasp fails. Legs, tentacles, chains and feathers are capped below what the header advertises (`legCount` 12 and 16 give the same) | See bind-bodies.md, 1 to 5 |
| Kinetic energy includes potential | `Rigging/.../PoweredAnimationRig.hpp:723` | `kineticEnergyJ` is total mechanical energy: 481.92 J standing still | 0 at rest |
| Foot roll ignores slope pitch | `Rigging/.../AnatomicalSkeletonRig.hpp:513-557` | On a 15° slope the heel is 1.47 cm inside the ground and the toe 5.36 cm above it | Both on the ground |
| Muscle contact separates and flattens | `Biomechanics/GpuMuscleFasciaSkin.h:368-388` | Test case (r 3 cm, 4.2 cm apart): the flattened faces end 1.53 cm apart | Touching |
| Convolution truncates silently | PartitionedConvolution | An impulse response longer than the configured 2 s is cut, and success is still reported | Refused or reported |
| Biomechanics defaults carry one dancer study (for the owner to decide) | `MusculotendonAnatomy.hpp:92-93`, `PhysiologyExertion.hpp:256, 345` | `reference_body_mass_kg` 54 and Achilles 230 N/mm by default | A generic adult default (the bindings use 70 kg) |

## Play, input, network, platform

| Bug | Where | Observed | Expected |
|---|---|---|---|
| Cursor filter lags and overshoots | `Input/Frontier/AdaptiveHapticsAndSubframeInput.hpp:200-267` | The Kalman filter lags 91 px during a flick and overshoots by 76 px after the hand stops | Tracks |
| Net sync cannot encode zero | `Network/.../DeterministicNetSync.hpp:133, 255` | maxQ = 2^bits − 1 has no zero level: a velocity of 0 comes back as 0.01563 m/s, a position of 0 as 0.381 cm | 0 |
| Refresh governor flaps | `Platform/MediaCodecAndPlatformServices.hpp:612-643` | It judges "comfortable" against the current rate's budget: under a steady 13 ms load it drops to 60 Hz, then jumps to 120 Hz for a frame every recovery_hysteresis_sec (8.05 s, 14.1 s) | No flapping, as its own comment says |
