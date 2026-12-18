# Non-Humanoid Animation, Broad Gameplay Systems, Crowds, Generative Audio, and Genre Cameras Manual

**Navigation:** [Engine Docs Index](../README.md) · [Config & Overrides](../Core/ConfigAndOverrideManual.md) · [Ability System](AbilitySystemManual.md) · [Rigging & Workbench](../Rigging/RiggingGeometryAndWorkbench.md) · [Animation Graph & Warping](../Animation/AnimationGraphMotionMatchingAndWarping.md) · [GPU Massive Crowds & Dialogue](../AI/Frontier/GpuMassiveCrowdsDialogueAndBandit.md) · [Open-World & 3D Navigation](../Navigation/OpenWorldAnd3DNavigation.md) · [Spatial Audio](../Audio/SpatialAudioAndAcousticPropagation.md) · [Hardware RT Acoustics & Vocal Synth](../Audio/Frontier/HardwareRtAcousticsConvolutionAndVocalSynth.md) · [Smart Follow Camera](../Camera/TracksSmartFollowAndOneShotDirector.md) · [Cinematic Sequencer](../Cinematics/CinematicSequencerManual.md)

---

## 1. Architecture Overview

This manual documents the five **Breadth Tier 1–4 Gameplay, Animation, Crowd AI, Frontier Audio, and Camera/Cinematic** subsystems in OrraMetal. Every subsystem is header-only C++20, shares fixed-layout C/Metal ABI headers where GPU or audio telemetry crosses module boundaries, validates strict mirrored JSON configuration through `engine::core::ConfigRegistry`, and runs zero-allocation steady-state loops with NaN/Inf sanitization.

| Subsystem | Headers | Mirrored JSON Config | Load Key | Namespace |
| :--- | :--- | :--- | :--- | :--- |
| **Creature Rigging, Stylized Anim & VAT Crowds** | `Engine/Rigging/Creatures/NonHumanoidRiggingAndAnim.{h,hpp}` | `Engine/Config/Rigging/Creatures/non_humanoid_rigging_and_anim_config.json` | `"Rigging/Creatures/NonHumanoidRiggingAndAnim"` | `engine::rigging::creatures` |
| **Broad Gameplay Systems (GAS, Inventory, Narrative, Economy, Puzzles)** | `Engine/Gameplay/Systems/BroadGameplaySystems.{h,hpp}` | `Engine/Config/Gameplay/Systems/broad_gameplay_systems_config.json` | `"Gameplay/Systems/BroadGameplaySystems"` | `engine::gameplay::systems` |
| **Crowds, Swarms, Traffic, Theater & 3D Multi-Modal Nav** | `Engine/AI/Crowds/CrowdsSwarmsAndMultiModalNav.{h,hpp}` | `Engine/Config/AI/Crowds/crowds_swarms_and_multi_modal_nav_config.json` | `"AI/Crowds/CrowdsSwarmsAndMultiModalNav"` | `engine::ai::crowds` |
| **Generative Music, Lip-Sync & Multi-Medium Audio** | `Engine/Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio.{h,hpp}` | `Engine/Config/Audio/Frontier/generative_music_lip_sync_and_medium_audio_config.json` | `"Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio"` | `engine::audio::frontier` |
| **Genre Cameras & Frontier Cinematics** | `Engine/Camera/Frontier/GenreCamerasAndFrontierCinematics.{h,hpp}` | `Engine/Config/Camera/Frontier/genre_cameras_and_frontier_cinematics_config.json` | `"Camera/Frontier/GenreCamerasAndFrontierCinematics"` | `engine::camera::frontier` |

```mermaid
flowchart TB
    subgraph CFG["Strict Mirrored ConfigRegistry"]
        C1["non_humanoid_rigging_and_anim_config.json"]
        C2["broad_gameplay_systems_config.json"]
        C3["crowds_swarms_and_multi_modal_nav_config.json"]
        C4["generative_music_lip_sync_and_medium_audio_config.json"]
        C5["genre_cameras_and_frontier_cinematics_config.json"]
    end

    subgraph ANIM["Creature Rigging & VAT"]
        NH["Quadruped / Arthropod / Serpentine / Avian / Tentacle / Centaur"]
        STY["Squash-Stretch / Smear / Stepped Time / Secondary XPBD"]
        VAT["VatCrowdSampler (FP16 Atlas)"]
    end

    subgraph GAME["BroadGameplaySystemsWorld"]
        GAS["GameplayTagRegistry + GasActor"]
        INV["SpatialInventory + CraftingSystem"]
        NAR["WorldBlackboard + Faction + Quest + Dialogue"]
        ECO["EconomySystem + LootTableSystem + PuzzleGraph"]
    end

    subgraph AI["CrowdsSwarmsAndMultiModalNavWorld"]
        CRD["MassiveCrowdSwarmEngine (10K+ ORCA / Continuum / Boids)"]
        TRF["RoadTrafficSimulation (IDM / MOBIL / Signals)"]
        STR["StrategicTheaterDirector (Influence & Supply)"]
        NAV["MultiModalNavigation3D (Air / Water / Solid Octree + 10-Mode Graph)"]
    end

    subgraph AUD["Frontier Audio (Lock-Free DSP)"]
        MUS["AdaptiveGenerativeMusicEngine (5 Stems, Beat/Bar Quantized)"]
        LIP["RealTimeLipSyncAnalyzer (15 Visemes to 18 FACS)"]
        MED["AcousticMediumTransitionDsp (Air / Water / Wall / Vacuum)"]
    end

    subgraph CAM["GenreCameraAndCinematicSuite"]
        RIG["6 Genre Rigs (2.5D / RTS / Twin-Stick / Split-Screen / Vehicle / Photo)"]
        SEQ["NonlinearCinematicSequencer (24M Ticks/s)"]
        DIR["AutomatedDialogueDirector (180-deg Rule) + LiveTakeRecorder"]
    end

    C1 --> ANIM
    C2 --> GAME
    C3 --> AI
    C4 --> AUD
    C5 --> CAM

    CRD -->|"CrowdAgentSnapshotGpu"| VAT
    NAV -->|"Off-Mesh & Octree Waypoints"| CRD
    CRD -->|"Crosswalk Pedestrian Sync"| TRF
    GAS -->|"Combat Intensity & Section Triggers"| MUS
    NAR -->|"Active Speaker & Script Cues"| LIP
    NAR -->|"DialogueSceneState"| DIR
    NAV -->|"Medium (Air / Water / Solid)"| MED
    DIR -->|"LiveTakeRecorder Bake"| SEQ
```

---

## 2. Non-Humanoid Rigging, Creature Locomotion, Stylized Animation, and VAT Crowds

**Headers:** `Engine/Rigging/Creatures/NonHumanoidRiggingAndAnim.h`, `Engine/Rigging/Creatures/NonHumanoidRiggingAndAnim.hpp`  
**Config:** `Engine/Config/Rigging/Creatures/non_humanoid_rigging_and_anim_config.json`  
**Unit Test:** `tests/NonHumanoidRiggingAndAnimTest.mm`

### 2.1 Shared ABI POD Layout and Enums

All GPU/CPU boundary structs are trivially copyable and checked with `static_assert` in `NonHumanoidRiggingAndAnim.h`:

| Struct | `sizeof` (Bytes) | Alignment | Key Fields |
| :--- | :---: | :---: | :--- |
| `VatTexelFp16` | `16` | `8` | `posX`, `posY`, `posZ`, `normX`, `normY`, `normZ`, `meta0`, `meta1` (`uint16_t` IEEE-754 binary16) |
| `VatClipHeaderGpu` | `64` | `16` | `boundsMin{X,Y,Z}`, `durationSec`, `boundsExtent{X,Y,Z}`, `frameRateHz`, `vertexCount`, `frameCount`, `texelOffset`, `flags`, `clipId`, `pad0..2` |
| `VatCrowdInstanceGpu` | `48` | `16` | `posX`, `posY`, `posZ`, `scale`, `rotX`, `rotY`, `rotZ`, `rotW`, `clipIndex`, `timeSec`, `speedScale`, `flags` |
| `VatSampledVertex` | `32` | `16` | `posX`, `posY`, `posZ`, `pad0`, `normX`, `normY`, `normZ`, `pad1` |
| `SecondaryColliderGpu` | `32` | `16` | `p0X..Z`, `radiusM`, `p1X..Z`, `kind` (`Sphere` / `Capsule`) |
| `Quat4` (`.hpp`) | `16` | `16` | `x`, `y`, `z`, `w` (`identity()` returns `{0, 0, 0, 1}`) |

Fixed capacity constants in `NonHumanoidRiggingAndAnim.h`: `kQuadrupedLegCount = 4`, `kQuadrupedMaxSpineSegments = 16`, `kMaxArthropodLegs = 16`, `kMaxSerpentineSegments = 64`, `kAvianMaxFeathersPerWing = 24`, `kMaxTentacleNodes = 64`, `kMaxCentaurTorsoSegments = 8`, `kMaxSecondaryNodes = 64`, `kMaxSecondaryColliders = 32`.

Enums:
- `QuadrupedGaitId`: `kQuadGaitWalk = 0`, `kQuadGaitTrot = 1`, `kQuadGaitCanter = 2`, `kQuadGaitTransverseGallop = 3`.
- `QuadrupedLegIndex`: `kQuadLegFrontLeft = 0`, `kQuadLegFrontRight = 1`, `kQuadLegHindLeft = 2`, `kQuadLegHindRight = 3`.
- `ArthropodGaitMode`: `kArthropodGaitAlternatingTripod = 0`, `kArthropodGaitMetachronalWave = 1`.
- `SecondaryColliderKind`: `kSecondaryColliderSphere = 0`, `kSecondaryColliderCapsule = 1`.
- `SteppedCurveMode`: `kSteppedModeHold = 0`, `kSteppedModeAnticipationHold = 1`.
- `VatClipFlags`: `kVatClipFlagNone = 0`, `kVatClipFlagLooping = 1 << 0`, `kVatClipFlagNormalizedBounds = 1 << 1`.
- `VatInstanceFlags`: `kVatInstanceFlagNone = 0`, `kVatInstanceFlagActive = 1 << 0`, `kVatInstanceFlagLooping = 1 << 1`.

### 2.2 Creature Kinematics & Procedural Gait Solvers

| Solver | Function Signature | Governing Mechanics & Outputs |
| :--- | :--- | :--- |
| **Digitigrade 3-Bone IK** | `solveDigitigrade3BoneIk(const DigitigradeIkInput& in, const NonHumanoidRiggingAndAnimConfig& cfg)` | Hybrid analytical + posture-guarded FABRIK 3-segment solver (femur `l1`, tibia `l2`, metatarsal `l3`) converging within `quad_digitigrade_ik_tolerance_m` (`1e-5 m`) and `quad_digitigrade_ik_max_iterations` (`12`). Returns `DigitigradeIkResult` (`hipPos`, `kneePos`, `hockPos`, `pawPos`, `endEffectorErrorM`, `maxBoneLengthErrorM`, `reachable`, `solved`). |
| **Quadruped Locomotion** | `stepQuadrupedLocomotion(QuadrupedState& state, const QuadrupedInput& input, float dt, const NonHumanoidRiggingAndAnimConfig& cfg)` | Computes dimensionless Froude speed `Fr = v / sqrt(g * h_hip)` and smoothly blends 4 gaits (`Walk` -> `Trot` -> `Canter` -> `TransverseGallop`) across `quad_transition_blend_width`, per-gait duty factors (`quad_walk_duty_factor` through `quad_gallop_duty_factor`), pelvic pitch/roll (`quad_max_pelvic_pitch_rad`, `quad_max_pelvic_roll_rad`), spinal flexion (`quad_max_spinal_flex_rad`) across up to 16 spine segments, and per-leg 3-bone digitigrade IK. |
| **Arthropod Locomotion** | `stepArthropodLocomotion(ArthropodState& state, const ArthropodInput& input, float dt, const NonHumanoidRiggingAndAnimConfig& cfg)` | Supports 6–16 legs in `AlternatingTripod` (`arthropod_tripod_duty_factor`) or `MetachronalWave` (`arthropod_metachronal_duty_factor`) with `arthropod_step_clearance_m`. Builds a 2D Andrew monotone-chain convex hull of grounded feet to verify Center-of-Mass (CoM) support margin (`arthropod_stability_margin_m`) and adapts body normal to sloped terrain (`arthropod_surface_align_rate_hz`). |
| **Serpentine Locomotion** | `stepSerpentineLocomotion(SerpentineState& state, const SerpentineInput& input, float dt, const NonHumanoidRiggingAndAnimConfig& cfg)` | Up to 64 segments driven by traveling lateral sinusoidal wave (`serpent_wave_amplitude_rad_per_m`, `serpent_wave_cycles_along_body`, `serpent_wave_frequency_hz`) with anisotropic normal-vs-tangential friction (`serpent_anisotropic_friction_ratio`, `serpent_tangent_friction_coeff`) and `serpent_forward_propulsion_gain`. |
| **Avian Wing Rig** | `evaluateAvianWingRig(const AvianWingInput& input, const NonHumanoidRiggingAndAnimConfig& cfg)` | Couples shoulder/elbow/wrist flexion into continuous wing fold (`avian_upstroke_wrist_fold_rad`), fans up to 24 primary/secondary feathers (`avian_downstroke_feather_splay_rad` / `avian_upstroke_feather_splay_rad`), and evaluates asymmetric figure-8 downstroke/upstroke flap kinematics (`avian_downstroke_fraction`, `avian_downstroke_amplitude_rad`, `avian_figure8_fore_aft_ratio`). |
| **Tentacle / Tail Chain** | `stepTentacleChain(TentacleChainState& state, const TentacleStepInput& input, float dt, const NonHumanoidRiggingAndAnimConfig& cfg)` | Distance-constrained FABRIK/Verlet chain (up to 64 nodes) with `tentacle_fabrik_iterations`, `tentacle_fabrik_tolerance_m`, `tentacle_verlet_damping`, and grasping curl (`tentacle_grasp_curl_rate_rad_per_seg`). |
| **Centaur Hybrid Spine** | `evaluateCentaurHybridSpine(const QuadrupedState& quadState, const CentaurSpineInput& input, const NonHumanoidRiggingAndAnimConfig& cfg)` | Counter-rotates human upper torso against quadruped gallop pitch/roll (`centaur_torso_counter_pitch_gain`, `centaur_torso_counter_roll_gain`) across up to 8 torso segments. |

#### Batch-4 Digitigrade 3-Bone IK Hardening (`NonHumanoidRiggingAndAnim.hpp`)

`solveDigitigrade3BoneIk` combines a closed-form anatomical Z-shape construction with a strictly guarded iterative refinement pass:
- **Exact Reach Clamp & Singularity Guard:** Targets are clamped into `[rMin, rMax]` where `rMax = l1 + l2 + l3` and `rMin = max(0, 2 * max(l1, l2, l3) - (l1 + l2 + l3))` (setting `reachable = false` whenever clamped). Zero-distance targets (`D == 0`, target coincident with hip) and degenerate pole directions are handled without NaN or division by zero.
- **Post-Analytical FABRIK Refinement with Digitigrade Posture Guard:** Whenever the closed-form seed leaves `bestEndErr > ikTol` or `bestBoneErr > ikTol`, the solver runs up to `quad_digitigrade_ik_max_iterations` (`12`) backward/forward FABRIK passes. Each candidate pose is committed **only** if it preserves the true digitigrade Z-bend (`dot(curKnee - hip, v) >= -1e-5` forward knee and `dot(curHock - clampedTarget, v) <= 1e-5` backward hock) **and** strictly lowers total error (`candEndErr + candBoneErr < bestEndErr + bestBoneErr`). On Apple M5 Max, Suite 1 measures `maxIkErr=6.5166e-08 m` and `maxBoneErr=8.9407e-08 m`.

```mermaid
stateDiagram-v2
    [*] --> Walk : "Fr < 0.45 (quad_walk_to_trot_froude)"
    Walk --> Trot : "Fr >= 0.45 (diagonal sync)"
    Trot --> Walk : "Fr < 0.45"
    Trot --> Canter : "Fr >= 1.25 (3-beat asymmetric)"
    Canter --> Trot : "Fr < 1.25"
    Canter --> TransverseGallop : "Fr >= 2.05 (4-beat + suspension)"
    TransverseGallop --> Canter : "Fr < 2.05"
```

### 2.3 Stylized Animation, FP16 VAT Crowds, and Secondary Physics

- **Volume-Preserving Squash & Stretch:** `computeVolumePreservingSquashStretch(desiredPrimaryScale, primaryAxis, cfg)` and `computeArbitraryAxisSquashStretchMatrix(desiredPrimaryScale, stretchAxis, cfg)` clamp primary scale `s` to `[squash_stretch_min_factor, squash_stretch_max_factor]` and scale orthogonal axes by `1 / sqrt(s)` so `det(M) == 1.0` strictly.
- **Velocity Smear Frames:** `applyVelocitySmearFrame(positions, pivotPos, velocityMps, dt, cfg)` elongates trailing vertices opposite velocity when speed exceeds `smear_velocity_threshold_mps`, scaled by `smear_elongation_per_mps` and bounded by `smear_max_elongation_m`.
- **Stepped Animation (On 2s / 3s):** `evaluateSteppedTime(continuousTimeSec, durationSec, looping, holdFrames, baseFps, mode, cfg)` quantizes evaluation time at `stepped_base_frame_rate_hz` (`24.0 Hz`) and `stepped_default_hold_frames` (`2`) with `kSteppedModeHold` or `kSteppedModeAnticipationHold` (micro-overshoot via `stepped_anticipation_bias`).
- **FP16 Vertex Animation Texture (VAT) Crowds:** `bakeVatClip(atlas, clipId, frameCount, vertexCount, frameRateHz, looping, frameMajorPositions, frameMajorNormals, cfg)` normalizes positions into clip AABB bounds and packs positions + normals into 16-byte `VatTexelFp16` entries (`packVatTexelFp16` / `unpackVatTexelFp16` in `.h`). Runtime `VatCrowdSampler::sampleCrowdVertexBatch(instances, vertexIndex, outWorldVertices, cfg)` transforms up to `vat_max_instances` (`65,536`) instances with zero heap allocations and zero skeletal skinning.
- **Secondary Physics Chains:** `stepSecondaryChain(state, params, rootPos, rootRot, windMps, colliders, dt, cfg)` simulates cloth/ear/ponytail/cape chains up to 64 nodes with spring stiffness (`secondary_default_stiffness`), damping (`secondary_default_damping`), gravity (`secondary_gravity_mps2`), wind drag (`secondary_wind_drag_coeff`), velocity cap (`secondary_max_velocity_mps`), max substep (`secondary_max_step_sec`), constraint passes (`secondary_constraint_iterations`), stretch cap (`secondary_max_stretch_ratio`), and analytic `Sphere`/`Capsule` penetration resolution.

### 2.4 Complete Mirrored Config Reference (`non_humanoid_rigging_and_anim_config.json`)

| JSON Key | Default | Validated Range | Description |
| :--- | :---: | :---: | :--- |
| `schema_version` | `1` | `1` | Strict schema version. |
| `enable_quadruped_solver` | `true` | `bool` | Master enable for quadruped solver. |
| `enable_arthropod_solver` | `true` | `bool` | Master enable for arthropod solver. |
| `enable_serpentine_solver` | `true` | `bool` | Master enable for serpentine solver. |
| `enable_avian_wing_solver` | `true` | `bool` | Master enable for avian wing solver. |
| `enable_tentacle_and_centaur_solver` | `true` | `bool` | Master enable for tentacle chain & centaur hybrid spine. |
| `enable_stylized_modifiers` | `true` | `bool` | Master enable for squash/stretch, smears, and stepped curves. |
| `enable_vat_crowd_sampler` | `true` | `bool` | Master enable for VAT crowd vertex sampling. |
| `enable_secondary_dynamics` | `true` | `bool` | Master enable for secondary physics chains. |
| `strict_zero_alloc_steady_state` | `true` | `bool` | Enforces zero steady-state allocations on runtime paths. |
| `quad_walk_to_trot_froude` | `0.45` | `[0.05, 10.0]` | Walk-to-trot Froude threshold (`< trot_to_canter`). |
| `quad_trot_to_canter_froude` | `1.25` | `[0.1, 20.0]` | Trot-to-canter Froude threshold (`< canter_to_gallop`). |
| `quad_canter_to_gallop_froude` | `2.05` | `[0.2, 30.0]` | Canter-to-transverse-gallop Froude threshold. |
| `quad_transition_blend_width` | `0.25` | `[0.01, 5.0]` | Smoothstep gait transition width in Froude units. |
| `quad_walk_duty_factor` | `0.65` | `[0.1, 0.95]` | Walk stance fraction. |
| `quad_trot_duty_factor` | `0.48` | `[0.1, 0.95]` | Trot stance fraction. |
| `quad_canter_duty_factor` | `0.36` | `[0.1, 0.95]` | Canter stance fraction. |
| `quad_gallop_duty_factor` | `0.26` | `[0.05, 0.9]` | Transverse gallop stance fraction. |
| `quad_max_spinal_flex_rad` | `0.28` | `[0.0, 1.4]` | Max gallop sagittal spinal flexion. |
| `quad_max_pelvic_pitch_rad` | `0.42` | `[0.0, 1.4]` | Max pelvic pitch excursion. |
| `quad_max_pelvic_roll_rad` | `0.35` | `[0.0, 1.4]` | Max pelvic roll excursion. |
| `quad_digitigrade_ik_tolerance_m` | `1e-5` | `[1e-7, 0.1]` | 3-bone digitigrade IK convergence tolerance. |
| `quad_digitigrade_ik_max_iterations` | `12` | `[1, 128]` | Digitigrade IK iteration ceiling. |
| `arthropod_tripod_duty_factor` | `0.58` | `[0.501, 0.95]` | Alternating tripod stance fraction. |
| `arthropod_metachronal_duty_factor` | `0.72` | `[0.55, 0.98]` | Metachronal wave stance fraction. |
| `arthropod_step_clearance_m` | `0.08` | `[0.001, 2.0]` | Swing arc foot lift height. |
| `arthropod_stability_margin_m` | `0.02` | `[0.0, 1.0]` | Minimum CoM margin inside grounded foot convex hull. |
| `arthropod_surface_align_rate_hz` | `12.0` | `[0.1, 200.0]` | Body normal alignment rate on uneven terrain. |
| `serpent_wave_amplitude_rad_per_m` | `2.6` | `[0.05, 20.0]` | Traveling lateral wave curvature amplitude. |
| `serpent_wave_cycles_along_body` | `1.35` | `[0.25, 8.0]` | Wave cycles distributed along body length. |
| `serpent_wave_frequency_hz` | `1.6` | `[0.05, 20.0]` | Traveling wave temporal frequency. |
| `serpent_anisotropic_friction_ratio` | `6.0` | `[1.0, 100.0]` | Ratio of normal-to-tangential belly scale friction. |
| `serpent_tangent_friction_coeff` | `0.12` | `[0.001, 5.0]` | Tangential gliding friction coefficient. |
| `serpent_forward_propulsion_gain` | `1.0` | `[0.0, 10.0]` | Forward thrust coupling gain. |
| `avian_downstroke_fraction` | `0.56` | `[0.2, 0.85]` | Fraction of flap cycle spent in power downstroke. |
| `avian_downstroke_amplitude_rad` | `0.95` | `[0.05, 1.5]` | Peak downstroke dihedral angle. |
| `avian_upstroke_wrist_fold_rad` | `1.15` | `[0.05, 2.5]` | Upstroke wrist drag-reduction fold angle. |
| `avian_figure8_fore_aft_ratio` | `0.35` | `[0.0, 1.5]` | Fore-aft figure-8 sweep ratio. |
| `avian_downstroke_feather_splay_rad` | `0.52` | `[0.0, 1.5]` | Primary feather fan spread during downstroke. |
| `avian_upstroke_feather_splay_rad` | `0.1` | `[0.0, 1.5]` | Primary feather tuck spread during upstroke. |
| `tentacle_fabrik_iterations` | `10` | `[1, 128]` | FABRIK distance projection iterations. |
| `tentacle_fabrik_tolerance_m` | `0.0001` | `[1e-6, 0.1]` | FABRIK tip convergence tolerance. |
| `tentacle_verlet_damping` | `0.88` | `[0.0, 0.999]` | Verlet velocity damping per step. |
| `tentacle_grasp_curl_rate_rad_per_seg` | `0.48` | `[0.0, 1.5]` | Grasping curl rate per segment. |
| `centaur_torso_counter_pitch_gain` | `0.65` | `[0.0, 1.5]` | Human torso pitch stabilization gain. |
| `centaur_torso_counter_roll_gain` | `0.75` | `[0.0, 1.5]` | Human torso roll stabilization gain. |
| `squash_stretch_max_factor` | `2.5` | `[1.0, 10.0]` | Upper clamp on primary stretch factor. |
| `squash_stretch_min_factor` | `0.4` | `[0.1, 1.0]` | Lower clamp on primary stretch factor (`<= max_factor`). |
| `smear_velocity_threshold_mps` | `4.0` | `[0.0, 200.0]` | Minimum speed for velocity smear activation. |
| `smear_elongation_per_mps` | `0.045` | `[0.0, 5.0]` | Vertex elongation per m/s excess speed. |
| `smear_max_elongation_m` | `0.85` | `[0.0, 20.0]` | Maximum smear elongation length. |
| `stepped_base_frame_rate_hz` | `24.0` | `[1.0, 240.0]` | Base film rate for stepped-time quantization. |
| `stepped_default_hold_frames` | `2` | `[1, 24]` | Default stepped hold cadence (2 = on 2s). |
| `stepped_anticipation_bias` | `0.25` | `[0.0, 0.95]` | Anticipation overshoot bias in `AnticipationHold`. |
| `vat_max_clips` | `256` | `[1, 65536]` | Maximum clips packed into a `VatCrowdAtlas`. |
| `vat_max_instances` | `65536` | `[1, 4194304]` | Batch cap in `VatCrowdSampler::sampleCrowdVertexBatch`. |
| `vat_default_frame_rate_hz` | `30.0` | `[1.0, 240.0]` | Fallback clip bake framerate. |
| `secondary_default_stiffness` | `140.0` | `[0.0, 50000.0]` | Default secondary chain rest spring stiffness. |
| `secondary_default_damping` | `14.0` | `[0.0, 5000.0]` | Default secondary chain damping coefficient. |
| `secondary_gravity_mps2` | `9.80665` | `[0.0, 100.0]` | Gravity acceleration on secondary nodes. |
| `secondary_wind_drag_coeff` | `0.85` | `[0.0, 100.0]` | Aerodynamic wind drag coefficient. |
| `secondary_max_velocity_mps` | `25.0` | `[0.1, 500.0]` | Velocity clamp on secondary nodes. |
| `secondary_max_step_sec` | `0.0166667` | `[0.0005, 0.1]` | Substep ceiling for secondary integration. |
| `secondary_constraint_iterations` | `6` | `[1, 64]` | Distance/collider projection iterations per substep. |
| `secondary_max_stretch_ratio` | `1.05` | `[1.0, 3.0]` | Maximum segment stretch factor. |

**Cross-Field Invariants:**
- `quad_walk_to_trot_froude < quad_trot_to_canter_froude < quad_canter_to_gallop_froude`
- `squash_stretch_min_factor <= squash_stretch_max_factor`

---

## 3. Broad Gameplay Systems (GAS, Spatial Inventory, Narrative, Economy & Puzzles)

**Headers:** `Engine/Gameplay/Systems/BroadGameplaySystems.h`, `Engine/Gameplay/Systems/BroadGameplaySystems.hpp`  
**Config:** `Engine/Config/Gameplay/Systems/broad_gameplay_systems_config.json`  
**Unit Test:** `tests/BroadGameplaySystemsTest.mm`

### 3.1 Core Value Types and Fixed Capacities

`BroadGameplaySystems.h` enforces strict deterministic POD layouts (`std::is_trivially_copyable_v` verified by `static_assert`):

- `DeterministicRng` (`16 B`, PCG32 `state`/`inc`, `nextU32()`, `nextFloat01()`, `rangeInt(min, max)`).
- `TagBitset512` (`64 B`, `uint64_t words[8]`, 512 hierarchical tags, `kMaxTagDepth = 8`).
- Fixed-size capacities: `kMaxGameplayTags = 512`, `kMaxAttributesCapacity = 64`, `kMaxModifiersPerEffect = 8`, `kMaxRecipeIngredients = 8`, `kMaxQuestObjectives = 8`, `kMaxQuestStages = 16`, `kMaxDialogueChoices = 8`, `kMaxDialoguePredicates = 4`, `kMaxDialogueMutations = 4`, `kMaxLootEntries = 32`, `kMaxLootSubTables = 8`, `kMaxPuzzleInputsPerNode = 8`.

### 3.2 Five Gameplay Sub-Domains Unified in `BroadGameplaySystemsWorld`

1. **Gameplay Ability System (GAS):**
   - `GameplayTagRegistry`: registers dotted paths (e.g. `"Status.Debuff.Burning"`), precomputing ancestor bitmasks in `TagBitset512` so `matches(child, ancestor)` and `GameplayTagContainer::hasAll/hasAny` run in `O(1)` bitset ops.
   - `AttributeSet`: tracks `baseValue`, `currentValue`, `[minVal, maxVal]` clamps, and ordered `ModifierOp` recalculation (`Additive`, `Multiplicative`, `Override`).
   - `GasCatalog` & `GasActor`: supports `Instant`, `Duration`, and `Infinite` effects; `None`, `AggregateByTarget`, and `AggregateBySource` stacking; `RefreshOnApplication` / `ExtendOnApplication` / `KeepExisting`; periodic ticks; immunity tags; ability activation cost/cooldown/tag-blocking/cancellation; and explicit 4-phase lifecycle (`Idle` -> `Casting` -> `Channeling` -> `Recovery` -> `Idle`).

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Casting : "tryActivateAbility() passes tags/cost/cooldown and castDurationSec > 0"
    Idle --> Channeling : "castDurationSec == 0 and channelDurationSec > 0"
    Idle --> Recovery : "instant cast and recoveryDurationSec > 0"
    Casting --> Channeling : "cast timer expires and channelDurationSec > 0"
    Casting --> Recovery : "cast timer expires and channelDurationSec == 0"
    Channeling --> Recovery : "channel timer expires"
    Recovery --> Idle : "recovery timer expires"
    Casting --> Idle : "cancelAbilitiesWithTags()"
    Channeling --> Idle : "cancelAbilitiesWithTags()"
```

2. **Spatial Tetris-Grid Inventory & Crafting:**
   - `ItemCatalog`: defines item footprint (`gridWidth`, `gridHeight`), `rotatable`, `maxStack`, `unitWeightKg`, `equipSlotMask` (32-bit slot mask), and `baseQuality`.
   - `SpatialInventory`: supports `placeAt`, `autoInsert` (quality-weighted stack merging + automatic rotation packing), `moveItem`, `rotateItemInPlace`, `equipItem`, `unequipItem`, `consumeByDef` (deterministic ascending `instanceId` order), encumbrance speed penalty (`encumbrance_slow_ratio` to `1.0`), and atomic `beginTransaction()` / `commitTransaction()` / `rollbackTransaction()` with 64-bit `stateFingerprint()`.
   - `CraftingSystem`: validates ingredients, rolls deterministic output quality using weighted input quality + skill bonus + `DeterministicRng`, and commits/rolls back inventory atomically (`CraftResult`).

3. **Narrative, World State, Factions, Quests & Branching Dialogue:**
   - `WorldBlackboard`: deterministic FNV-1a hashed `bool` and `int64_t` key-value store (`setFlag`, `getFlag`, `setInt`, `addInt`, `getInt`).
   - `FactionSystem`: directed affinity matrix (`-1..+1`) with reputation spillover (`faction_spillover_damping`) and 7 standing tiers (`Hated` through `Exalted`).
   - `QuestSystem`: multi-stage state machine (`Locked` -> `Available` -> `Active` -> `Completed` / `Failed`) evaluated against `WorldPredicate` conditions (`BlackboardFlagEquals`, `BlackboardIntCompare`, `HasItemCount`, `FactionReputationAtLeast`, `QuestStatusEquals`, `ActorHasTag`) and emitting `WorldMutation` effects on stage transitions.
   - `DialogueEngine`: filters `DialogueChoiceDef` options via predicates (`getAvailableChoices`), resolves deterministic skill checks (`skill_check_dice_sides`), and executes choice mutations + transitions via `selectChoice`.

4. **Dynamic Economy & Pity-Protected Loot Tables:**
   - `EconomySystem`: multi-market integer minor-currency economy (`int64_t` prices, zero floating-point currency drift). Computes supply/demand scarcity multiplier bounded by `[min_price_multiplier, max_price_multiplier]` using `default_price_elasticity`, applies `merchant_buy_spread` (`1.15`) and `merchant_sell_spread` (`0.7`), integrates per-unit marginal slippage across bulk trades (`buyFromMarket`, `sellToMarket`), and runs unconditionally stable exponential stock mean-reversion (`restock_mean_reversion_rate`) in `tick(dt)`.
   - `LootTableSystem`: weighted hierarchical tables (`max_loot_tables`, `max_loot_entries_per_table`) with `luck` multiplier (`luck_weight_scale`) and guaranteed pity escalation (`pityMissCount`, `resetPity`).

5. **Interactive Puzzle & Contraption Graph:**
   - `PuzzleGraph`: directed logic/mechanical graph supporting 15 `PuzzleNodeKind` types (`PressurePlate`, `Lever`, `KeyLock`, `AndGate`, `OrGate`, `NotGate`, `XorGate`, `DelayTimer`, `Latch`, `Counter`, `BeamEmitter`, `BeamReceiver`, `DoorActuator`, `BridgeActuator`, `Trap`), deterministic fixed-point propagation (`evaluateInstant()`, `tick(dt)`) bounded by `max_propagation_passes` with counterweight tolerance (`counterweight_tolerance`) and explicit combinational cycle detection (`PuzzleEvaluationSummary::combinationalCycleDetected`).

### 3.3 Complete Mirrored Config Reference (`broad_gameplay_systems_config.json`)

| Section / JSON Key | Default | Validated Range | Description |
| :--- | :---: | :---: | :--- |
| `schema_version` | `1` | `1` | Strict schema version. |
| `enable_gas` | `true` | `bool` | Master enable for GAS subsystem. |
| `enable_inventory_crafting` | `true` | `bool` | Master enable for Spatial Inventory & Crafting. |
| `enable_narrative_quests_factions` | `true` | `bool` | Master enable for Blackboard, Factions, Quests & Dialogue. |
| `enable_economy_loot` | `true` | `bool` | Master enable for Economy & Loot Tables. |
| `enable_puzzle_graph` | `true` | `bool` | Master enable for Puzzle Graph evaluator. |
| `strict_zero_alloc_steady_state` | `true` | `bool` | Zero steady-state heap allocation guard. |
| `deterministic_seed` | `133742` | `[0, INT64_MAX]` | Initial deterministic PCG32 world seed. |
| `max_delta_time_sec` | `0.25` | `[1e-4, 10.0]` | Maximum clamped simulation timestep. |
| `gas.max_tags` | `256` | `[16, 512]` | Maximum registered gameplay tags. |
| `gas.max_attributes_per_actor` | `32` | `[1, 64]` | Attribute capacity per `GasActor`. |
| `gas.max_abilities_per_actor` | `32` | `[1, 256]` | Granted ability slots per actor. |
| `gas.max_active_effects_per_actor` | `64` | `[1, 512]` | Active effect slots per actor. |
| `gas.max_modifiers_per_effect` | `8` | `[1, 8]` | Modifiers per `GameplayEffectSpec`. |
| `gas.periodic_tick_epsilon_sec` | `1e-5` | `[1e-7, 0.01]` | Period accumulator boundary epsilon. |
| `inventory.default_grid_width` | `10` | `[1, 64]` | Default backpack grid width (`<= max_grid_width`). |
| `inventory.default_grid_height` | `6` | `[1, 64]` | Default backpack grid height (`<= max_grid_height`). |
| `inventory.max_grid_width` | `32` | `[1, 128]` | Hard max grid width. |
| `inventory.max_grid_height` | `32` | `[1, 128]` | Hard max grid height. |
| `inventory.max_weight_kg` | `60.0` | `[0.1, 100000.0]` | Hard carry weight ceiling. |
| `inventory.encumbrance_slow_ratio` | `0.75` | `[0.05, 1.0]` | Weight ratio where movement slowdown begins. |
| `inventory.max_equipment_slots` | `16` | `[1, 32]` | Maximum equipment slot indices. |
| `inventory.max_items_per_container` | `256` | `[1, 4096]` | Instance pool capacity per container. |
| `inventory.quality_min` | `0.0` | `[0.0, 100.0]` | Minimum item quality (`<= quality_max`). |
| `inventory.quality_max` | `1.0` | `[0.0, 100.0]` | Maximum item quality. |
| `narrative.max_blackboard_entries` | `256` | `[8, 4096]` | Blackboard capacity. |
| `narrative.max_dialogue_nodes` | `512` | `[4, 8192]` | Dialogue graph node capacity. |
| `narrative.max_quests` | `256` | `[4, 4096]` | Registered quest capacity. |
| `narrative.max_objectives_per_quest` | `16` | `[1, 16]` | Objective slots per quest. |
| `narrative.max_factions` | `32` | `[2, 64]` | Maximum faction count. |
| `narrative.faction_rep_min` | `-1000` | `[-1000000, 0]` | Minimum faction reputation (`< faction_rep_max`). |
| `narrative.faction_rep_max` | `1000` | `[1, 1000000]` | Maximum faction reputation. |
| `narrative.faction_spillover_damping` | `0.5` | `[0.0, 2.0]` | Allied/rival faction reputation propagation factor. |
| `narrative.skill_check_dice_sides` | `100` | `[2, 10000]` | Deterministic dialogue skill-check roll range. |
| `economy.max_markets` | `32` | `[1, 512]` | Concurrent simulated markets. |
| `economy.max_commodities_per_market` | `128` | `[1, 1024]` | Commodities per market. |
| `economy.default_price_elasticity` | `0.85` | `[0.0, 10.0]` | Scarcity curve exponent. |
| `economy.min_price_multiplier` | `0.25` | `[0.01, 1.0]` | Price floor multiplier (`<= max_price_multiplier`). |
| `economy.max_price_multiplier` | `4.0` | `[1.0, 100.0]` | Price ceiling multiplier. |
| `economy.merchant_buy_spread` | `1.15` | `[0.5, 10.0]` | Ask markup when player buys (`>= merchant_sell_spread`). |
| `economy.merchant_sell_spread` | `0.7` | `[0.05, 10.0]` | Bid markdown when player sells. |
| `economy.restock_mean_reversion_rate` | `0.15` | `[0.0, 100.0]` | Exponential mean-reversion rate toward target stock. |
| `economy.max_loot_tables` | `128` | `[1, 1024]` | Loot table registry capacity. |
| `economy.max_loot_entries_per_table` | `64` | `[1, 64]` | Entries per loot table. |
| `economy.luck_weight_scale` | `0.25` | `[0.0, 10.0]` | Scaling factor for actor `luck` parameter. |
| `puzzle.max_nodes_per_graph` | `256` | `[1, 4096]` | Maximum puzzle graph nodes. |
| `puzzle.max_edges_per_graph` | `512` | `[1, 16384]` | Maximum puzzle graph edges. |
| `puzzle.max_propagation_passes` | `64` | `[1, 1024]` | Fixed-point convergence iteration ceiling. |
| `puzzle.counterweight_tolerance` | `0.01` | `[1e-6, 100.0]` | Mass balance tolerance for counterweight plates. |

---

## 4. Massive Crowds, Road Traffic, Strategic Theater & 3D Multi-Modal Navigation

**Headers:** `Engine/AI/Crowds/CrowdsSwarmsAndMultiModalNav.h`, `Engine/AI/Crowds/CrowdsSwarmsAndMultiModalNav.hpp`  
**Config:** `Engine/Config/AI/Crowds/crowds_swarms_and_multi_modal_nav_config.json`  
**Unit Test:** `tests/CrowdsSwarmsAndMultiModalNavTest.mm`

### 4.1 ECS Components and GPU Snapshot ABI

All 4 ECS handles are 8-byte PODs (`CrowdSwarmAgentComponent`, `TrafficVehicleComponent`, `StrategicUnitComponent`, `MultiModalNavigatorComponent`) that bind entities to pre-allocated SoA slots inside `CrowdsSwarmsAndMultiModalNavWorld`.

| Snapshot POD | `sizeof` (Bytes) | Alignment | Contents |
| :--- | :---: | :---: | :--- |
| `CrowdAgentSnapshotGpu` | `48` | `16` | `posX..Z`, `radiusM`, `velX..Z`, `panic01`, `mode`, `flags`, `groupId`, `flockId` |
| `TrafficVehicleSnapshotGpu` | `48` | `16` | `posX..Z`, `speedMps`, `fwdX..Z`, `accelMps2`, `laneId`, `vehicleState`, `flags`, `vehicleId` |
| `StrategicSectorSnapshotGpu` | `32` | `16` | `centerX..Z`, `threat`, `control`, `supply`, `visibility`, `ownerFaction` |
| `MultiModalPathStepGpu` | `32` | `16` | `posX..Z`, `cost`, `nodeId`, `modality`, `flags`, `pad0` |

### 4.2 Four Cooperative AI & Navigation Engines

```mermaid
flowchart LR
    subgraph WORLD["CrowdsSwarmsAndMultiModalNavWorld"]
        direction TB
        M1["MassiveCrowdSwarmEngine (10K+ Zero-Alloc SoA)"]
        M2["RoadTrafficSimulation (IDM + MOBIL + Signals)"]
        M3["StrategicTheaterDirector (4 Influence Layers + Supply Cuts)"]
        M4["MultiModalNavigation3D (Octree 3D A* + 10-Mode Graph)"]
    end

    M4 -->|"Preferred Velocity & Waypoints"| M1
    M1 -->|"syncPedestriansFromCrowd()"| M2
    M3 -->|"StrategicOrder (Hold / Reinforce / Flank / Encircle / Retreat / ReconnectSupply)"| M1
    M1 -->|"CrowdAgentSnapshotGpu"| GPU["Metal Instancing / VAT Crowd"]
    M2 -->|"TrafficVehicleSnapshotGpu"| GPU
    M3 -->|"StrategicSectorSnapshotGpu"| HUD["Tactical Map / AI Director"]
```

| Engine | Algorithms & Key Methods |
| :--- | :--- |
| **`MassiveCrowdSwarmEngine`** | Zero-alloc SoA engine pre-sized to `max_crowd_agents` (default `16,384`, up to `1,048,576`). Supports 4 `CrowdMode` solvers in one simulation: `Orca` (2D half-plane LP collision avoidance with `orca_time_horizon_sec`, `orca_safety_margin_scale`, `orca_right_hand_bias`, `orca_min_mass_responsibility`), `Continuum` (Treuille 2D Eikonal potential + density-coupled speed field on `continuum_grid_width x continuum_grid_height`), `HybridOrcaContinuum` (blends continuum flow via `continuum_blend_weight` with local ORCA), and `Boids3D` (3D separation/alignment/cohesion/goal + `PredatorStimulus` scatter + panic contagion). Thread-safe worker scratch buffers (`step(dtSec, maxThreads)`). |
| **`RoadTrafficSimulation`** | Intelligent Driver Model (IDM) longitudinal car-following (`idm_delta`, `idm_time_headway_sec`, `idm_min_gap_m`, `idm_max_accel_mps2`, `idm_comfort_decel_mps2`, `idm_max_decel_mps2`) paired with MOBIL incentive-based lane changing (`mobil_politeness`, `mobil_safe_decel_mps2`, `mobil_accel_threshold_mps2`, `mobil_cooldown_sec`). Handles `TrafficIntersectionDesc` reservation locks, signal phase cycles (`Green`/`Yellow`/`Red`), stop-sign dwell timers, crosswalk pedestrian yielding (`syncPedestriansFromCrowd`), and zero-overlap verification (`hasAnyVehicleOverlap`). |
| **`StrategicTheaterDirector`** | Graph-based theater AI across up to `max_strategic_sectors` sectors and `max_strategic_squads` squads. Diffuses & decays 4 `StrategicInfluenceLayer` channels (`Threat`, `Control`, `Supply`, `Visibility`), detects enemy-severed supply lines via BFS/reachability (`isSectorSupplyCut`, `supplyCutReport`), and assigns hysteresis-stabilized `StrategicOrderKind` directives (`Hold`, `Reinforce`, `Flank`, `Encircle`, `Retreat`, `ReconnectSupply`). |
| **`MultiModalNavigation3D`** | Two-tier navigation: (1) Sparse 3D octree (`Air`, `Water`, `SolidObstacle`) with `markOctreeBoxMedium`, `setWaterSurfaceZ`, and 3D A* `findPath3D(startM, goalM, allowedMediaMask, agentRadiusM, outWaypoints)`; (2) 10-modality off-mesh graph (`GroundWalk`, `LadderClimb`, `LedgeClimb`, `WallRun`, `Swim`, `Dive`, `Flight`, `PortalJump`, `VehicleEmbark`, `VehicleDisembark`) with configurable per-modality `ModalityCostProfile` multipliers and dynamic edge enable/disable (`findMultiModalPath`). |

### 4.3 Complete Mirrored Config Reference (`crowds_swarms_and_multi_modal_nav_config.json`)

| JSON Key | Default | Validated Range | Description |
| :--- | :---: | :---: | :--- |
| `schema_version` / `enabled` | `1` / `true` | `1` / `bool` | Strict schema version & master gate. |
| `enable_crowd_engine` / `enable_traffic_sim` / `enable_strategic_director` / `enable_multimodal_nav` / `strict_zero_alloc_steady_state` | `true` | `bool` | Per-pillar enables & zero-alloc enforcement. |
| `max_crowd_agents` | `16384` | `[1, 1048576]` | Pre-allocated SoA crowd slot capacity. |
| `crowd_hash_buckets` | `32768` | pow2 `[64, 1048576]` | Spatial hash bucket count. |
| `crowd_spatial_cell_size_m` | `2.5` | `[0.25, 256.0]` | 3D spatial hash cell size. |
| `crowd_max_neighbors` / `crowd_max_gather_candidates` | `12` / `48` | `[1, 128]` / `[4, 1024]` | Neighbor cap and spatial-hash candidate gather cap. |
| `crowd_parallel_min_agents` | `256` | `[1, 1048576]` | Agent threshold to engage parallel workers. |
| `orca_time_horizon_sec` | `2.0` | `[0.05, 30.0]` | Reciprocal velocity obstacle lookahead time. |
| `orca_safety_margin_scale` / `orca_right_hand_bias` | `1.03` / `0.03` | `[1.0, 2.5]` / `[0.0, 0.5]` | Radius inflation and symmetry-breaking right-hand bias. |
| `orca_min_mass_responsibility` | `0.08` | `[0.0, 0.5]` | Minimum avoidance share for heavy agents. |
| `orca_separation_iterations` / `orca_separation_padding_m` | `4` / `0.005` | `[0, 32]` / `[0.0, 0.5]` | Post-ORCA overlap relaxation iterations & padding. |
| `continuum_grid_width` / `continuum_grid_height` | `64` / `64` | `[4, 512]` | 2D Treuille continuum grid dimensions. |
| `continuum_cell_size_m` | `2.0` | `[0.25, 64.0]` | Cell size of continuum potential field. |
| `continuum_density_min` / `continuum_density_max` | `0.5` / `4.0` | `[0.01, 50]` / `[0.05, 100]` | Density speed-reduction thresholds (`max > min`). |
| `continuum_min_speed_mps` | `0.35` | `[0.05, 20.0]` | Minimum crowd speed at maximum congestion. |
| `continuum_discomfort_weight` / `continuum_density_cost_weight` | `3.0` / `2.0` | `[0.0, 100.0]` | Discomfort and density Eikonal cost weights. |
| `continuum_blend_weight` | `0.85` | `[0.0, 1.0]` | Blend factor for `HybridOrcaContinuum`. |
| `boids_neighbor_radius_m` / `boids_separation_radius_m` | `5.0` / `1.6` | `[0.25, 128]` / `[0.1, 64]` | Boids neighbor & separation radii (`neighbor >= separation`). |
| `boids_separation_weight` / `boids_alignment_weight` / `boids_cohesion_weight` / `boids_goal_weight` | `2.4 / 1.2 / 0.9 / 0.45` | `[0.0, 50.0]` | 3D Boids steering weights. |
| `boids_min_speed_mps` | `2.0` | `[0.0, 100.0]` | Minimum 3D Boids cruising speed. |
| `predator_scatter_radius_m` / `predator_scatter_strength` | `12.0` / `18.0` | `[0.5, 256]` / `[0.0, 200]` | Default predator flee trigger radius and force. |
| `panic_contagion_radius_m` / `panic_contagion_rate` | `6.0` / `3.5` | `[0.25, 128]` / `[0.0, 50]` | Panic propagation radius and contagion rate. |
| `panic_decay_rate` / `panic_flee_threshold` / `panic_speed_boost_scale` | `0.15 / 0.25 / 0.65` | `[0, 20]` / `[0.01, 1]` / `[0, 3]` | Panic decay, flee trigger threshold, and speed boost. |
| `max_road_lanes` / `max_intersections` | `256` / `64` | `[1, 65536]` / `[1, 16384]` | Road topology capacity limits. |
| `max_traffic_vehicles` / `max_traffic_pedestrians` | `1024` / `1024` | `[1, 65536]` | Traffic actor capacities. |
| `idm_delta` / `idm_min_gap_m` / `idm_time_headway_sec` | `4.0 / 2.0 / 1.4` | `[1, 10]` / `[0.2, 20]` / `[0.1, 10]` | IDM exponent, standstill gap, and desired headway. |
| `idm_max_accel_mps2` / `idm_comfort_decel_mps2` / `idm_max_decel_mps2` | `2.4 / 3.2 / 9.0` | `[0.1, 30]` / `[0.1, 30]` / `[0.5, 50]` | Acceleration, comfort braking, max braking (`max >= comfort`). |
| `mobil_politeness` / `mobil_safe_decel_mps2` / `mobil_accel_threshold_mps2` / `mobil_cooldown_sec` | `0.3 / 4.0 / 0.25 / 1.5` | `[0, 2]` / `[0.2, 30]` / `[0, 10]` / `[0, 30]` | MOBIL lane-change incentive & safety parameters. |
| `lane_change_duration_sec` / `stop_sign_dwell_sec` / `stop_speed_threshold_mps` | `1.2 / 0.6 / 0.2` | `[0.1, 10]` / `[0, 10]` / `[0.01, 2]` | Lane transition, stop-sign dwell, and stopped threshold. |
| `intersection_box_radius_m` / `crosswalk_yield_margin_m` / `signal_stop_margin_m` | `6.0 / 1.5 / 0.6` | `[1, 64]` / `[0.1, 15]` / `[0.05, 10]` | Intersection conflict box, crosswalk, and stop-line margins. |
| `max_strategic_sectors` / `max_strategic_squads` | `64` / `128` | `[1, 4096]` / `[1, 8192]` | Theater graph capacity limits. |
| `strategic_diffusion_rate` | `0.35` | `[0.0, 1.0]` | Neighbor influence diffusion rate per step. |
| `strategic_threat_decay_per_sec` / `strategic_control_decay_per_sec` / `strategic_supply_decay_per_sec` / `strategic_visibility_decay_per_sec` | `0.08 / 0.02 / 0.05 / 0.25` | `[0.0, 10.0]` | Per-layer exponential decay rates. |
| `strategic_supply_cut_depletion_per_sec` | `0.2` | `[0.0, 10.0]` | Supply drain rate for isolated sectors/squads. |
| `strategic_reinforce_threat_weight` / `strategic_flank_bonus` / `strategic_encircle_bonus` | `2.8 / 1.8 / 2.4` | `[0.0, 50.0]` | Tactical priority weights for reinforce, flank, and encircle. |
| `strategic_retreat_overmatch_ratio` / `strategic_retreat_supply_threshold` | `2.0` / `0.25` | `[1.0, 20.0]` / `[0.0, 1.0]` | Retreat triggers for enemy overmatch or low supply. |
| `strategic_reconnect_supply_bonus` / `strategic_order_hysteresis_bonus` | `2.6` / `0.35` | `[0.0, 50.0]` / `[0.0, 10.0]` | Reconnect priority & anti-thrash hysteresis bonus. |
| `octree_world_extent_m` / `octree_max_depth` / `octree_max_nodes` / `octree_max_path_waypoints` | `128.0 / 5 / 16384 / 512` | `[4, 16384]` / `[1, 8]` / `[64, 1M]` / `[8, 16384]` | 3D octree dimensions and waypoint bounds. |
| `multimodal_max_nodes` / `multimodal_max_edges` / `multimodal_max_path_steps` | `2048 / 8192 / 256` | `[8, 262144]` / `[8, 1M]` / `[8, 16384]` | Off-mesh multi-modal graph limits. |
| `cost_mult_ground_walk`, `cost_mult_ladder_climb`, `cost_mult_ledge_climb`, `cost_mult_wall_run`, `cost_mult_swim`, `cost_mult_dive`, `cost_mult_flight`, `cost_mult_portal_jump`, `cost_mult_vehicle_embark`, `cost_mult_vehicle_disembark` | `1.0 / 1.6 / 1.4 / 1.25 / 2.2 / 2.6 / 0.8 / 0.5 / 0.9 / 0.9` | `[0.05, 100.0]` (`portal_jump`: `[0.01, 100.0]`) | Traversal cost multipliers for all 10 `NavModality` types. |

---

## 5. Generative Music, 15-Viseme FACS Lip-Sync & Multi-Medium Acoustics

**Headers:** `Engine/Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio.h`, `Engine/Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio.hpp`  
**Config:** `Engine/Config/Audio/Frontier/generative_music_lip_sync_and_medium_audio_config.json`  
**Unit Test:** `tests/GenerativeAudioAndLipSyncTest.mm`

### 5.1 Lock-Free Audio Architecture

All DSP callbacks (`AdaptiveGenerativeMusicEngine::processBlock`, `AcousticMediumTransitionDsp::processBlock`, `RealTimeLipSyncAnalyzer::analyzeFrame`) execute with **zero heap allocations, zero mutex locks, and explicit denormal flushing**. Game-thread state changes communicate through a bounded power-of-two `AudioSpscRing<Command>`.

```mermaid
sequenceDiagram
    participant Game as "Game Thread (GAS / Narrative / Physics)"
    participant Ring as "AudioSpscRing (Lock-Free SPSC)"
    participant Mus as AdaptiveGenerativeMusicEngine
    participant Lip as RealTimeLipSyncAnalyzer
    participant Med as AcousticMediumTransitionDsp

    Game->>Ring: enqueueIntensity(0.85) / enqueueSectionTransition(Combat, NextBar, true)
    Game->>Lip: analyzeFrame(pcmMono, outVisemes, outFacs)
    Note over Lip: 15 Oculus Visemes to 18 FACS Weights
    Game->>Med: evaluateTransition(MediumTransitionParams)
    Note over Med: Fresnel T, Thorp/ISO Absorption, Mass Law, Doppler
    Mus->>Ring: drainCommands() in processBlock()
    Mus->>Mus: Sample-exact bar boundary swap + stinger + 5-stem equal-power remix
    Mus->>Med: processBlockStereo(inL, inR, outL, outR, numFrames, params)
    Med-->>Game: MediumTransitionTelemetry & filtered stereo PCM
```

### 5.2 Adaptive Generative Music & Real-Time DSP Synthesis

- **5 Vertical Remix Stems (`VerticalRemixStemId`):** `Ambient (0)`, `Exploration (1)`, `Tension (2)`, `Combat (3)`, `Boss (4)`. Equal-power intensity curves (`setIntensityImmediate` / `enqueueIntensity`) plus direct custom weights (`enqueueCustomStemMix`), crossfaded over `vertical_crossfade_ms` (`250 ms`).
- **7 Horizontal Sections (`GenerativeMusicSectionId`):** `Ambient`, `Exploration`, `Tension`, `Combat`, `Boss`, `Bridge`, `Victory`. Quantized transitions (`MusicalQuantizeGrid`: `Immediate`, `NextSubdivision`, `NextBeat`, `NextBar`) execute with **0-sample drift** on exact sample boundaries (`transitionScheduledSample`) with tail overlap (`horizontal_tail_overlap_ms`, `600 ms`), optionally firing an aligned harmonic stinger (`stinger_gain`).
- **Embedded Procedural Synthesis Primitives:**
  - `PolyBlepOscillator` (`Sine`, `Saw`, `Square`, `Triangle` with anti-aliased PolyBLEP/PolyBLAMP edges).
  - `CytomicSvf` (TPT state-variable filter: `LowPass`, `BandPass`, `HighPass`, `Notch`, configured by `synth_filter_cutoff_hz` and `synth_filter_resonance_q`).
  - `AdsrEnvelope`, `KarplusStrongVoice` (plucked string waveguide down to `karplus_min_freq_hz` with `karplus_default_damping`), `ProceduralPercussionVoice` (`Kick`, `Snare`, `ClosedHat`, `OpenHat`, `Tom`), 8 `MusicalScaleKind` modes (`Major`, `NaturalMinor`, `HarmonicMinor`, `Dorian`, `Phrygian`, `Lydian`, `Mixolydian`, `PentatonicMinor`), and 4 `ArpeggiatorPattern` styles (`Up`, `Down`, `UpDown`, `ChordPulse`).

### 5.3 15-Viseme to 18-FACS Lip-Sync Engine

`VisemeId` defines all 15 Oculus/MPEG-4 visemes: `sil (0)`, `PP (1)`, `FF (2)`, `TH (3)`, `DD (4)`, `kk (5)`, `CH (6)`, `SS (7)`, `nn (8)`, `RR (9)`, `aa (10)`, `E (11)`, `ih (12)`, `oh (13)`, `ou (14)`.

- **Real-Time PCM Formant Analyzer (`RealTimeLipSyncAnalyzer::analyzeFrame`):** Extracts RMS energy (gated by `lipsync_noise_floor_rms`), plosive onset detection (`lipsync_onset_threshold_db`), zero-crossing rate, spectral centroid, and `F1`/`F2` formant bands with asymmetric attack/release envelope smoothing (`lipsync_viseme_attack_ms <= lipsync_viseme_release_ms`) and projects visemes into 18 `FacsLipSyncWeights` channels (`jawDrop`, `jawForward`, `lipsTogether`, `lipFunnel`, `lipPucker`, `lipStretchLeft/Right`, `lipCornerPullLeft/Right`, `lipPress`, `lipBiteLower`, `upperLipRaise`, `lowerLipDepress`, `cheekPuff`, `tongueOut`, `tongueUp`, `mouthShrugUpper`, `mouthShrugLower`).
- **Deterministic Text/Timeline Fallback (`VisemeCueTimeline`):** `buildFromText(text, startTimeSec, phonemesPerSec)` maps English digraphs/graphemes at `lipsync_default_phonemes_per_sec` (`12.0`) into up to `lipsync_max_timeline_cues` (`256`) timed viseme cues with co-articulation blending (`lipsync_coarticulation_overlap_ms`, `35 ms`).

### 5.4 Multi-Medium Acoustic Propagation Physics

`AcousticMediumTransitionDsp` models physically grounded cross-medium acoustics across `AcousticMediumKind` (`Air`, `Water`, `Seawater`, `SolidWall`, `Vacuum`, `Custom`):

| Physical Phenomenon | Implemented Analytical Model (`GenerativeMusicLipSyncAndMediumAudio.h/.hpp`) |
| :--- | :--- |
| **Acoustic Impedance Mismatch (Fresnel)** | Normal-incidence energy transmission `T = 4 * Z1 * Z2 / (Z1 + Z2)^2`; amplitude gain `sqrt(T)`; reflected fraction `1 - T`. For air (`Z ~ 413 Rayl`) to water (`Z ~ 1.48e6 Rayl`), `T ~ 0.0011` (~`-29.5 dB`). Vacuum forces `T = 0`. |
| **Underwater Absorption** | Thorp / Francois-Garrison frequency-dependent attenuation (`computeThorpWaterAbsorptionDbPerKm`) parameterized by `water_salinity_ppt`, `air_temperature_c`, and `water_ph`. |
| **Atmospheric Absorption** | ISO 9613-1 / Stokes-Kirchhoff relaxation absorption (`computeAirStokesAbsorptionDbPerM`) parameterized by `air_humidity_01` and `air_temperature_c`. |
| **Solid Wall Transmission Loss** | Limp-wall mass law `TL_dB = 10 * log10(1 + (pi * f * m / Z_ref)^2)` via `computeSolidWallMassLawLossDb(surfaceMassKgM2, freqHz, zRef)` (default `default_wall_surface_mass_kg_m2 = 60.0 kg/m^2`). |
| **Cross-Medium Doppler** | Classical Doppler ratio `computeMediumDopplerRatio(c1, c2, vSrc, vDst, maxRatio)` clamped to `[1/maxRatio, maxRatio]` driving a fractional-delay `DopplerDelayLine` sized by `max_doppler_delay_ms`. |
| **Submersion, Bubbles & Bone Conduction** | Log-interpolated low-pass cutoff down to `underwater_submersion_cutoff_hz` (`550 Hz`), underwater bubble resonator (`underwater_bubble_resonance_hz`, `underwater_bubble_rate_hz`), and bone-conduction bandpass (`bone_conduction_resonance_hz`, `bone_conduction_bandwidth_hz`). |

### 5.5 Complete Mirrored Config Reference (`generative_music_lip_sync_and_medium_audio_config.json`)

| JSON Key | Default | Validated Range | Description |
| :--- | :---: | :---: | :--- |
| `schema_version` | `1` | `1` | Strict schema version. |
| `sample_rate_hz` | `48000` | `>= 8000` | Master audio sample rate. |
| `max_block_size` | `512` | `>= 16` | Pre-allocated DSP block capacity. |
| `default_bpm` | `120.0` | `[20.0, 360.0]` | Initial musical tempo. |
| `default_beats_per_bar` | `4` | `[1, 32]` | Meter numerator (beats per bar). |
| `default_beat_unit` | `4` | pow2 `[1, 32]` | Meter denominator (4 = quarter note). |
| `subdivisions_per_beat` | `4` | `[1, 16]` | Quantization subdivisions per beat (16th notes = 4). |
| `vertical_crossfade_ms` | `250.0` | `>= 1.0` | Smoothing time for vertical stem gain crossfades. |
| `horizontal_tail_overlap_ms` | `600.0` | `>= 0.0` | Outgoing deck tail overlap during horizontal transitions. |
| `stinger_gain` | `0.65` | `[0.0, 4.0]` | Default stinger mix gain. |
| `music_master_gain` | `0.80` | `[0.0, 4.0]` | Master bus gain for adaptive music engine. |
| `music_command_queue_capacity` | `64` | pow2 `>= 8` | Lock-free SPSC command ring capacity. |
| `karplus_min_freq_hz` | `40.0` | `[16.0, 500.0]` and `< 0.25*sr` | Lowest pluck frequency (sizes waveguide delay line). |
| `karplus_default_damping` | `0.996` | `[0.80, 0.9999]` | Plucked string feedback low-pass decay factor. |
| `synth_filter_cutoff_hz` | `3200.0` | `>= 80.0` and `< 0.48*sr` | Default Cytomic SVF cutoff frequency. |
| `synth_filter_resonance_q` | `0.85` | `[0.5, 16.0]` | Default Cytomic SVF resonance Q. |
| `lipsync_noise_floor_rms` | `0.012` | `[1e-5, 0.5]` | RMS noise floor gate for `sil` viseme. |
| `lipsync_viseme_attack_ms` | `14.0` | `[1.0, 500.0]` | Viseme attack smoothing (`<= lipsync_viseme_release_ms`). |
| `lipsync_viseme_release_ms` | `65.0` | `[1.0, 1000.0]` | Viseme release smoothing. |
| `lipsync_onset_threshold_db` | `6.0` | `[1.0, 36.0]` | Transient energy jump threshold for plosive detection. |
| `lipsync_max_timeline_cues` | `256` | `>= 16` | Maximum cues stored in `VisemeCueTimeline`. |
| `lipsync_default_phonemes_per_sec` | `12.0` | `[2.0, 40.0]` | Default speaking rate for text-to-viseme synthesis. |
| `lipsync_coarticulation_overlap_ms` | `35.0` | `[0.0, 250.0]` | Co-articulation cross-blend overlap window. |
| `air_speed_of_sound_mps` | `343.0` | `[150.0, 600.0]` | Default dry air speed of sound. |
| `air_density_kg_m3` | `1.2041` | `[0.1, 10.0]` | Default air density (determines `Z_air = rho * c`). |
| `air_humidity_01` | `0.50` | `[0.01, 1.0]` | Relative atmospheric humidity. |
| `air_temperature_c` | `20.0` | `[-60.0, 80.0]` | Ambient air/water temperature. |
| `water_speed_of_sound_mps` | `1480.0` | `[1000.0, 2000.0]` | Default water speed of sound. |
| `water_density_kg_m3` | `998.2` | `[900.0, 1200.0]` | Default water density (`Z_water = rho * c`). |
| `water_salinity_ppt` | `0.0` | `[0.0, 50.0]` | Water salinity in parts per thousand (`0` = freshwater, `35` = seawater). |
| `water_ph` | `8.0` | `[5.0, 10.0]` | Water pH for boric-acid Thorp relaxation term. |
| `underwater_submersion_cutoff_hz` | `550.0` | `>= 80.0` and `< 0.45*sr` | Low-pass cutoff when fully submerged. |
| `underwater_bubble_resonance_hz` | `820.0` | `>= 100.0` and `< 0.45*sr` | Underwater bubble modulation center frequency. |
| `underwater_bubble_rate_hz` | `5.5` | `[0.1, 40.0]` | Underwater bubble modulation LFO rate. |
| `bone_conduction_resonance_hz` | `360.0` | `>= 80.0` and `< 0.45*sr` | Cranial bone-conduction center frequency. |
| `bone_conduction_bandwidth_hz` | `650.0` | `>= 40.0` | Bone-conduction resonant filter bandwidth. |
| `default_wall_surface_mass_kg_m2` | `60.0` | `>= 0.5` | Default intervening wall areal mass for mass-law TL. |
| `max_doppler_delay_ms` | `120.0` | `>= 5.0` | Maximum Doppler fractional delay buffer length. |
| `max_doppler_pitch_ratio` | `2.0` | `[1.05, 8.0]` | Upper clamp on Doppler pitch shift ratio. |
| `medium_param_slew_ms` | `15.0` | `[0.5, 500.0]` | Smoothing slew time for cross-medium DSP parameter changes. |

---

## 6. Genre Cameras & Frontier Cinematics

**Headers:** `Engine/Camera/Frontier/GenreCamerasAndFrontierCinematics.h`, `Engine/Camera/Frontier/GenreCamerasAndFrontierCinematics.hpp`  
**Config:** `Engine/Config/Camera/Frontier/genre_cameras_and_frontier_cinematics_config.json`  
**Unit Test:** `tests/GenreCamerasAndCinematicsTest.mm`

### 6.1 Shared Camera ABI and Rational Tick Clock

`GenreCamerasAndFrontierCinematics.h` defines exact integer tick timing (`kFrontierTicksPerSecond = 24,000,000LL` — divisible cleanly by 24, 25, 30, 48, 50, 60, 120, 240, and 1000 fps with zero cumulative float drift) and trivially copyable GPU uniform blocks:

| POD Struct | `sizeof` (Bytes) | Alignment | Purpose |
| :--- | :---: | :---: | :--- |
| `CameraFrameOutput` | `112` | `16` | Position, quaternion, basis vectors (`forward`/`right`/`up`), `verticalFovDeg`, `focalLengthMm`, `apertureFStop`, `focusDistanceM`, `near/far`, `aspectRatio`, `rollRad`, `activeKind`, `shotId`, plus bit-exact `bitEquals()`. |
| `SplitScreenViewportSlice` | `192` | `16` | Per-player `CameraFrameOutput` + `clipPlaneNormal`, `clipPlaneOffset`, `viewportRect`, `playerId`. |
| `SplitScreenUniforms` | `816` | `16` | Up to 4 `SplitScreenViewportSlice` entries, `splitFactor01`, `dividerCenterUv`, `dividerNormalUv`, `dividerWidthPx`, `activePlayerCount`. |
| `PhotoModeGuideUniforms` | `160` | `16` | GPU overlay lines for `RuleOfThirds`, `GoldenRatio`, `Diagonal`, and `Crosshair`. |
| `TransformLensKeyframe` | `96` | `16` | Tick timestamp, position, orientation, focal length, aperture, focus distance, roll, tangents, `CurveInterpMode`. |
| `CameraCutSegment` | `32` | `8` | `[startTick, endTick)` track selection + optional transition blend ticks. |
| `SequencerCueKeyframe` | `32` | `8` | Tick timestamp, `cueId`, `cueKind`, user payload. |
| `TimeDilationKeyframe` | `16` | `8` | Piecewise time-scale control point for analytic tick-to-wall-time integration. |
| `SubSequenceClip` | `48` | `8` | Nested sequence binding (`childSequenceIndex`, `parentStartTick`, `parentEndTick`, `childStartOffsetTick`, `timeScale`). |
| `TakeRecordedSample` | `64` | `16` | Zero-alloc recorded actor/camera sample (`tick`, `actorId`, `pos`, `rot`, `focalLengthMm`, `apertureFStop`, `focusDistanceM`). |

### 6.2 Six Genre Camera Rigs & Three Frontier Cinematic Modules

```mermaid
flowchart TB
    SUITE["GenreCameraAndCinematicSuite (Zero-Cost When kGenreCameraNone)"]

    subgraph RIGS["6 Dedicated Genre Rigs"]
        R1["SideScroller25DRig (Hysteresis Deadzone, Look-Ahead, Platform Snap, Room Clamps)"]
        R2["IsometricRtsRig (Zoom-Coupled Pitch/FOV, Edge/WASD Pan, Yaw Snap, Terrain Clearance)"]
        R3["TopDownTwinStickRig (Asymmetric Aim Lead + Multi-Target Bounding Zoom)"]
        R4["DynamicSplitScreenSolver (Seamless Shared-to-Dynamic Voronoi Split)"]
        R5["VehicleCameraRig (Chase Drift Lag / Cockpit G-Force Head Spring / Hood + Speed FOV)"]
        R6["PhotoModeStudioRig (Fly / Orbit, Tether, Sphere Collision, Lens/DOF, Guides)"]
    end

    subgraph CINE["Frontier Cinematics"]
        S1["NonlinearCinematicSequencer (24M Ticks/s, Catmull-Rom + SQUAD, Sub-Sequences, Time Dilation)"]
        S2["AutomatedDialogueDirector (180-deg Line-of-Action Lock, OTS / Close-Up / Two-Shot / Reaction)"]
        S3["LiveTakeRecorder (Zero-Alloc Capture -> bakeToTransformLensTrack)"]
    end

    SUITE --> RIGS
    SUITE --> CINE
    S3 -->|"Bake Recorded Samples"| S1
    S2 -->|"Record Live Dialogue Cuts"| S3
```

Key behavioral invariants verified by the unit suite:
- **`SideScroller25DRig`:** Operates in the `+X` horizontal / `+Z` vertical plane with camera at `-Y`; distinguishes grounded `platformSnapOmega` from airborne soft zones (`airborneSoftZoneUpM`, `airborneSoftZoneDownM`) and clamps frustum corners strictly inside `[roomMinX..roomMaxX, roomMinZ..roomMaxZ]`.
- **`IsometricRtsRig`:** Critically damped zoom interpolates altitude (`min_altitude_m..max_altitude_m`), pitch (`close_pitch_deg..far_pitch_deg`), and FOV (`close_fov_deg..far_fov_deg`), snaps yaw in `yaw_snap_increment_deg` (`45 deg`) steps, and enforces `min_terrain_clearance_m`.
- **`TopDownTwinStickRig`:** Computes asymmetric aim lead (`aim_asymmetric_forward_bias`, clamped by `max_aim_lead_m`) and adjusts altitude to keep player plus up to `max_twin_stick_targets` (`64`) weighted targets inside framing padding.
- **`DynamicSplitScreenSolver`:** Smoothly blends `splitFactor01` across `[merge_distance_m, split_distance_m]` (`8.0 m` to `14.0 m`), rotating the Voronoi divider perpendicular to the player separation axis and classifying any screen UV owner via `classifyScreenUvOwner(uv)`.
- **`VehicleCameraRig`:** Supports `Chase`, `Cockpit`, and `Hood` mounts; maps speed to dynamic FOV (`base_fov_deg + max_speed_fov_boost_deg * (v/v_max)^exp`), trails drift yaw with `drift_yaw_lag_omega` and `slip_look_into_turn_gain`, and integrates a damped 3-axis G-force cockpit head spring + lateral G roll.
- **`PhotoModeStudioRig`:** Supports `Fly` and `Orbit` control modes, spherical tether clamping (`max_tether_radius_m`), obstacle sphere push-out (`addObstacleSphere`), physical lens controls (`14–200 mm`, `f/1.2–f/22`, `0.2–500 m` focus), roll up to `±180 deg`, and GPU composition guide generation (`buildGuideUniforms`).
- **`NonlinearCinematicSequencer`:** Deterministic scrub (`scrubToTick`) and wall-clock advance (`stepWallTime`) with exact piecewise-linear time-dilation integration (`sequenceTickToWallTimeSec` / `wallTimeSecToSequenceTick`), centripetal Catmull-Rom positions (`alpha = 0.5`), Shoemake SQUAD quaternion splines, recursive sub-sequences up to `max_sub_sequence_depth` (`8`), and configurable cue policies (`forward_only`, `bidirectional`, `suppress`).
- **`AutomatedDialogueDirector`:** Locks `lineSideSign_` on `beginConversation` and guarantees `signedLineOfActionDistanceM(...) * lineSideSign_ >= min_line_of_action_margin_m` on **every** generated shot (Over-the-Shoulder, Close-Up when `dramaticIntensity01 >= 0.75`, Two-Shot, and periodic Reaction inserts governed by `reaction_insert_cadence_sec` / `reaction_insert_duration_sec` and `min_shot_hold_sec`).
- **`LiveTakeRecorder`:** Pre-allocates `max_take_samples` (`16,384`), deduplicates samples within `position_dedup_epsilon_m` / `rotation_dedup_epsilon_rad`, and bakes directly into a `TransformLensTrack` via `bakeToTransformLensTrack`.

### 6.3 Complete Mirrored Config Reference (`genre_cameras_and_frontier_cinematics_config.json`)

| Object & Verbatim JSON Keys | Defaults | Validated Ranges & Invariants |
| :--- | :--- | :--- |
| `schema_version` | `1` | `1` |
| `limits`: `max_twin_stick_targets`, `max_sequencer_tracks`, `max_sequencer_keyframes`, `max_cut_segments`, `max_cue_keyframes`, `max_time_dilation_keys`, `max_sub_sequences`, `max_sub_sequence_depth`, `max_take_samples`, `max_take_tracks`, `max_dialogue_participants`, `max_photo_obstacles` | `64, 32, 2048, 256, 512, 128, 32, 8, 16384, 16, 8, 64` | `>= 1` (`max_sequencer_keyframes >= 2`, `max_take_samples >= 2`, `max_dialogue_participants >= 2`, `max_sub_sequence_depth` in `[1, 32]`). |
| `optics_defaults`: `sensor_width_mm`, `near_plane_m`, `far_plane_m`, `default_aspect_ratio`, `default_aperture_fstop`, `default_focus_distance_m` | `36.0, 0.05, 2500.0, 1.7777778, 2.8, 5.0` | `[4, 100]`, `[0.001, 10]`, `[10, 1e6]` (`far_plane_m > near_plane_m`), `[0.5, 4]`, `[0.7, 64]`, `[0.05, 10000]`. |
| `side_scroller_25d`: `camera_depth_m`, `vertical_fov_deg`, `deadzone_half_width_m`, `deadzone_half_height_m`, `deadzone_hysteresis_m`, `look_ahead_distance_m`, `look_ahead_flip_distance_m`, `look_ahead_omega`, `horizontal_track_omega`, `vertical_track_omega`, `platform_snap_omega`, `airborne_soft_zone_up_m`, `airborne_soft_zone_down_m`, `vertical_framing_offset_m` | `14.0, 42.0, 1.6, 1.1, 0.25, 2.4, 0.45, 6.0, 9.5, 7.5, 10.0, 2.6, 1.8, 1.2` | Depth `[1, 200]`, FOV `[10, 120]`, deadzone `[0, 50]`, hysteresis `[0, 10]`, look-ahead `[0, 30]` / `[0, 20]`, omegas `[0.5, 60]`, soft zones `[0, 30]`, framing offset `[-20, 20]`. |
| `isometric_rts`: `min_altitude_m`, `max_altitude_m`, `close_pitch_deg`, `far_pitch_deg`, `close_fov_deg`, `far_fov_deg`, `default_zoom_01`, `zoom_omega`, `pan_accel_mps2`, `pan_max_speed_mps`, `pan_drag_per_sec`, `edge_pan_margin_uv`, `yaw_snap_increment_deg`, `yaw_orbit_omega`, `min_terrain_clearance_m` | `10.0, 65.0, -36.0, -74.0, 48.0, 36.0, 0.35, 11.0, 85.0, 32.0, 8.5, 0.04, 45.0, 12.0, 3.5` | `max_altitude_m > min_altitude_m`; `far_pitch_deg < close_pitch_deg` (steeper); FOV `[15, 110]`; edge margin `[0, 0.45]`; yaw snap `[5, 180]`. |
| `top_down_twin_stick`: `min_altitude_m`, `max_altitude_m`, `pitch_deg`, `vertical_fov_deg`, `aim_lead_fraction`, `aim_asymmetric_forward_bias`, `max_aim_lead_m`, `position_omega`, `zoom_omega`, `framing_padding_fraction` | `12.0, 42.0, -68.0, 46.0, 0.32, 1.25, 5.5, 11.0, 6.5, 0.22` | `max_altitude_m > min_altitude_m`; pitch `[-89, -20]`; aim bias `[0.5, 3.0]`; padding `[0, 2.0]`. |
| `dynamic_split_screen`: `merge_distance_m`, `split_distance_m`, `blend_omega`, `shared_camera_pitch_deg`, `shared_camera_fov_deg`, `shared_min_distance_m`, `shared_max_distance_m`, `individual_camera_distance_m`, `framing_padding_fraction`, `divider_width_px` | `8.0, 14.0, 8.0, -52.0, 48.0, 12.0, 34.0, 13.5, 0.25, 3.0` | `split_distance_m > merge_distance_m`; `shared_max_distance_m > shared_min_distance_m`; divider `[0, 32]`. |
| `vehicle_rig`: `base_fov_deg`, `max_speed_fov_boost_deg`, `fov_max_speed_mps`, `fov_response_exponent`, `fov_omega`, `chase_distance_m`, `chase_height_m`, `chase_look_ahead_m`, `chase_pos_omega`, `drift_yaw_lag_omega`, `slip_look_into_turn_gain`, `max_slip_angle_deg`, `cockpit_local_offset_m`, `hood_local_offset_m`, `cockpit_gforce_long_gain_m_per_g`, `cockpit_gforce_lat_gain_m_per_g`, `cockpit_gforce_vert_gain_m_per_g`, `cockpit_head_max_offset_m`, `cockpit_head_omega`, `cockpit_head_damping`, `cockpit_roll_per_lat_g_deg` | `58.0, 24.0, 75.0, 1.15, 8.5, 6.2, 2.1, 4.0, 10.5, 4.2, 0.68, 42.0, [0.35,-0.38,1.18], [1.45,0,1.05], 0.045, 0.038, 0.025, 0.14, 14.0, 0.78, 3.2` | Base FOV `[25, 110]`, boost `[0, 55]`, local offsets `[-10, 10]^3`, G-gains `[0, 0.25]`, head damping `[0.2, 2.0]`, roll `[0, 15]`. |
| `photo_mode`: `fly_speed_mps`, `fly_fast_multiplier`, `fly_damping_omega`, `orbit_min_radius_m`, `orbit_max_radius_m`, `orbit_default_radius_m`, `max_tether_radius_m`, `collision_sphere_radius_m`, `min_focal_length_mm`, `max_focal_length_mm`, `min_aperture_fstop`, `max_aperture_fstop`, `min_focus_distance_m`, `max_focus_distance_m`, `max_roll_deg`, `guide_line_opacity`, `guide_line_thickness_px` | `6.0, 3.0, 14.0, 0.6, 25.0, 3.2, 30.0, 0.35, 14.0, 200.0, 1.2, 22.0, 0.2, 500.0, 180.0, 0.65, 1.5` | Strict `max > min` invariants for orbit radius, focal length, aperture, and focus distance. |
| `sequencer`: `default_fps_numerator`, `default_fps_denominator`, `catmull_rom_alpha`, `min_time_dilation`, `max_time_dilation`, `default_cue_policy` | `60, 1, 0.5, 0.01, 16.0, "forward_only"` | `max_time_dilation > min_time_dilation`; cue policy in `{"forward_only", "bidirectional", "suppress"}`. |
| `dialogue_director`: `preferred_line_side_sign`, `min_line_of_action_margin_m`, `ots_back_offset_m`, `ots_side_offset_m`, `ots_eye_offset_m`, `ots_focal_length_mm`, `ots_aperture_fstop`, `closeup_distance_m`, `closeup_angle_off_axis_deg`, `closeup_focal_length_mm`, `closeup_aperture_fstop`, `two_shot_focal_length_mm`, `two_shot_aperture_fstop`, `two_shot_margin_fraction`, `min_shot_hold_sec`, `turn_cut_delay_sec`, `reaction_insert_cadence_sec`, `reaction_insert_duration_sec`, `lead_room_fraction` | `1.0, 0.35, 1.15, 0.68, 0.04, 50.0, 2.2, 1.35, 24.0, 85.0, 2.0, 35.0, 4.0, 0.28, 1.1, 0.12, 4.5, 1.6, 0.14` | `|preferred_line_side_sign| >= 0.5` (normalized to `-1` or `+1`); lead room `[0, 0.45]`. |
| `take_recorder`: `sample_rate_hz`, `position_dedup_epsilon_m`, `rotation_dedup_epsilon_rad`, `default_bake_interp` | `60, 0.0, 0.0, "catmull_rom"` | Sample rate `[1, 1000]`; interp in `{"step", "linear", "cubic_hermite", "catmull_rom"}`. |

---

## 7. Copy-Paste C++20 End-to-End Integration Example

The following C++20 snippet loads all five mirrored JSON configs through `engine::core::ConfigRegistry` and exercises creature locomotion, GAS/inventory, crowd/navigation, adaptive music/lip-sync/medium DSP, and the 180-degree dialogue director together:

```cpp
#include "Engine/AI/Crowds/CrowdsSwarmsAndMultiModalNav.hpp"
#include "Engine/Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio.hpp"
#include "Engine/Camera/Frontier/GenreCamerasAndFrontierCinematics.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Gameplay/Systems/BroadGameplaySystems.hpp"
#include "Engine/Rigging/Creatures/NonHumanoidRiggingAndAnim.hpp"

#include <array>

void runFrontierGameplayFrame( const std::filesystem::path& orraMetalRoot = {} ) {
	engine::core::ConfigRegistry registry( orraMetalRoot );

	// 1. Non-Humanoid Quadruped Locomotion
	auto nhCfg = engine::rigging::creatures::NonHumanoidRiggingAndAnimConfig::loadDefaultConfig( registry );
	if ( !nhCfg ) return;
	engine::rigging::creatures::QuadrupedState wolfState{};
	engine::rigging::creatures::QuadrupedInput wolfIn{};
	wolfIn.forwardSpeedMps = 6.2f; // Crosses trot -> canter Froude threshold
	engine::rigging::creatures::stepQuadrupedLocomotion( wolfState, wolfIn, 1.0f / 60.0f, *nhCfg.value() );

	// 2. Broad Gameplay Systems (GAS + Spatial Inventory + Economy)
	auto gpCfg = engine::gameplay::systems::BroadGameplaySystemsConfig::loadDefaultConfig( registry );
	if ( !gpCfg ) return;
	engine::gameplay::systems::BroadGameplaySystemsWorld gameplay( *gpCfg.value(), 1u );
	const uint16_t combatTag = gameplay.tagRegistry().registerTag( "State.Combat.Engaged" );
	gameplay.gasActors()[0].tags().addTag( gameplay.tagRegistry(), combatTag );
	gameplay.tick( 1.0f / 60.0f );

	// 3. Crowds, Traffic, Theater & 3D Multi-Modal Navigation
	auto aiCfg = engine::ai::crowds::CrowdsSwarmsAndMultiModalNavConfig::loadDefaultConfig( registry );
	if ( !aiCfg ) return;
	engine::ai::crowds::CrowdsSwarmsAndMultiModalNavWorld aiWorld( *aiCfg.value() );
	engine::ai::crowds::CrowdAgentSpawnDesc agent{};
	agent.posM = { 0.0f, 0.0f, 0.0f };
	agent.prefVelMps = { 2.0f, 0.0f, 0.0f };
	agent.mode = engine::ai::crowds::CrowdMode::HybridOrcaContinuum;
	(void)aiWorld.crowd().addAgent( agent );
	aiWorld.step( 1.0f / 60.0f );

	// 4. Adaptive Music, Lip-Sync & Air-to-Water Acoustic Transition DSP
	auto audCfg = engine::audio::frontier::GenerativeMusicLipSyncAndMediumAudioConfig::loadDefaultConfig( registry );
	if ( !audCfg ) return;
	engine::audio::frontier::AdaptiveGenerativeMusicEngine music{};
	music.prepare( *audCfg.value() );
	(void)music.enqueueIntensity( 0.85f );
	(void)music.enqueueSectionTransition( engine::audio::frontier::GenerativeMusicSectionId::Combat,
										  engine::audio::frontier::MusicalQuantizeGrid::NextBar, true );
	std::array<float, 256> dryL{}, dryR{}, wetL{}, wetR{};
	music.processBlock( dryL.data(), dryR.data(), 256u );

	engine::audio::frontier::RealTimeLipSyncAnalyzer lipSync{};
	lipSync.prepare( *audCfg.value() );
	(void)lipSync.buildTextTimeline( "Watch the skyline!", 0.0f, 12.0f );
	engine::audio::frontier::VisemeWeights visemes{};
	engine::audio::frontier::FacsLipSyncWeights facs{};
	lipSync.evaluateTimeline( 0.15f, visemes, facs );

	engine::audio::frontier::AcousticMediumTransitionDsp mediumDsp{};
	mediumDsp.prepare( *audCfg.value() );
	engine::audio::frontier::MediumTransitionParams mp{};
	mp.sourceMedium = mediumDsp.makeDefaultAir();
	mp.listenerMedium = mediumDsp.makeDefaultWater();
	mp.propagationDistanceM = 8.0f;
	mediumDsp.processBlockStereo( dryL.data(), dryR.data(), wetL.data(), wetR.data(), 256u, mp );

	// 5. Automated 180-Degree Dialogue Director & Live Take Recorder
	auto camCfg = engine::camera::frontier::GenreCamerasAndFrontierCinematicsConfig::loadDefaultConfig( registry );
	if ( !camCfg ) return;
	engine::camera::frontier::AutomatedDialogueDirector dialogueDir( *camCfg.value() );
	engine::camera::frontier::DialogueSceneState scene{};
	scene.actorA = { 1u, simd_make_float3( -1.0f, 0.0f, 1.65f ), simd_make_float3( 1.0f, 0.0f, 0.0f ), 0.44f };
	scene.actorB = { 2u, simd_make_float3( 1.0f, 0.0f, 1.65f ), simd_make_float3( -1.0f, 0.0f, 0.0f ), 0.44f };
	scene.activeSpeakerId = 1u;
	dialogueDir.beginConversation( scene, simd_make_float3( 0.0f, -3.0f, 1.7f ) );
	const engine::camera::frontier::CameraFrameOutput camFrame = dialogueDir.step( scene, 1.0f / 60.0f );
	(void)camFrame;
}
```

---

## 8. Verification & Test Suites

| Subsystem | Test Target (`OrraMetal/tests/`) | Verified Invariants |
| :--- | :--- | :--- |
| **Creature Rigging & VAT** | `NonHumanoidRiggingAndAnimTest.mm` | Digitigrade 3-bone exact reach, Froude gait progression, arthropod convex-hull CoM margin, serpentine friction wave, avian lift/drag, tentacle XPBD length error, centaur stabilization, `det(M)==1` squash/stretch, FP16 VAT batch sampling. |
| **Broad Gameplay Systems** | `BroadGameplaySystemsTest.mm` | 512-bit tag hierarchy, GAS immunity/stacking/cancellation, atomic Tetris inventory transactions & rotation, faction spillover, quest/dialogue predicates, integer minor-currency economy reversion, loot pity guarantee, puzzle cycle detection. |
| **Crowds, Traffic & Nav** | `CrowdsSwarmsAndMultiModalNavTest.mm` | 10K+ zero-alloc SoA crowd stepping, ORCA separation, Treuille continuum flow, 3D Boids predator scatter, IDM+MOBIL zero-overlap traffic & pedestrian yielding, strategic supply-cut orders, 3D octree + 10-modality A*. |
| **Generative Audio & Lip-Sync** | `GenerativeAudioAndLipSyncTest.mm` | Lock-free SPSC command ring, 0-sample-drift bar transitions, equal-power vertical stems, 15-viseme-to-18-FACS accuracy, analytical Fresnel `T`, Thorp/ISO absorption, limp-wall mass law, cross-medium Doppler, zero NaN/Inf. |
| **Genre Cameras & Cinematics** | `GenreCamerasAndCinematicsTest.mm` | All 6 genre rigs (deadzone/room clamp, RTS pitch/terrain clearance, twin-stick aim lead, Voronoi split-screen, vehicle drift & G-force cockpit, photo mode tether/collision), 24M tick/s Catmull-Rom+SQUAD sequencer, 180-degree dialogue margin, take recorder bake. |

### 8.1 Live Apple M5 Max Verification Scorecard (Batches 3–4)

All five Breadth Tier 3 subsystems were compiled and executed live on Apple M5 Max (macOS arm64, Metal 3.1, pure C++20 syntax checks with no `__OBJC__` and no `Game/` includes, and mirror/boundary checks). Every metric below is transcribed verbatim from the verification logs.

| Subsystem & Verification Log | Build / Syntax / Lint Gates | Suite Status | Verbatim Measured Metrics & Proofs |
| :--- | :--- | :--- | :--- |
| **Non-Humanoid Rigging, Stylized Anim & VAT Crowds** (`batch4_verify/BreadthT3_NonHumanoidRigging.log`) | Pure C++20 syntax PASS; `clang-format` PASS; Boundary `scanned=1984 (Engine=436), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0`; Mirror `checked=273 (Engine=233, Game=40), violations=1` *(0 Engine violations; single unrelated orphan `Game/Config/Lighting/framing_config.json`)* | `NonHumanoidRiggingAndAnimTest passed all 10 suites.` | Suite 1 Quadruped & Digitigrade IK: `maxIkErr=6.5166e-08 m, maxBoneErr=8.9407e-08 m, walkFlex=0.0224 rad, gallopFlex=0.28 rad`. Suite 2 Arthropod: `minHexGrounded=3, minSpiderGrounded=4`. Suite 3 Serpentine: `anisoDisp=2.62039 m, isoDisp=-0.107489 m, waveDelay=0.216666 s`. Suite 4 Avian Wing: `meanDownSpan=1.8015 m, meanUpSpan=0.868283 m, peakDownSplay=0.52 rad, minUpSplay=0.1 rad`. Suite 5 Tentacle & Centaur: `tipErr=0.945462 m, curl=2.4 rad, centaurResidualPitch=0.0903389 rad`. Suite 6 Stylized: `maxVolumeDetErr=2.98023e-07, fastSmearElong=0.54 m`. Suite 7 VAT Crowd: `maxPosErr=0.000747738 m, maxNrmErr=0.000245512, crowdInstancesSampled=10240`. Suite 8 Secondary Dynamics: `totalColliderPushes=7094, maxResidualPen=8.9407e-08 m, maxLenErr=7.45058e-08 m`. Suite 9: `Zero Steady-State Allocs (0) & NaN/Inf Immunity`. |
| **Broad Gameplay Systems** (`batch3_verify/BreadthT3_BroadGameplaySystems.log`) | `clang-format` PASS; Pure C++20 syntax PASS; Mirror `checked=272 (Engine=233, Game=39), violations=0`; Boundary `scanned=1978 (Engine=435), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0` | `BroadGameplaySystemsTest: ALL 7 SUITES PASSED (0 failures).` | Suite 0: Mirrored config + negative overrides + opt-in zero-cost + deterministic RNG. Suite 1: GAS hierarchical tags + modifier order + ability phases + periodic DOT + immunity. Suite 2: 2D spatial inventory rotation/collision/stack/equip + crafting atomic rollback. Suite 3: Narrative dialogue gating + skill check + Quest DAG + Faction spillover. Suite 4: Dynamic scarcity pricing + mean-reversion restock + pity & luck loot tables. Suite 5: Puzzle graph AND/XOR/NOT/SR-latch/DelayLatch/timers/locks/counterweight. Suite 6: `0` steady-state allocs across `500` ticks + `0 NaN/Inf` under adversarial inputs. |
| **Crowds, Swarms, Traffic, Theater & 3D Nav** (`batch3_verify/BreadthT3_CrowdsSwarmsNav.log`) | Pure C++20 syntax PASS; Mirror `checked=272 (Engine=233, Game=39), violations=0`; Boundary `scanned=1978 (Engine=435), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0` | `All CrowdsSwarmsAndMultiModalNavTest suites passed (0 failures).` (11/11) | Suites 1–3: ABI + ECS traits + Metal 3.1 live GPU round-trip; strict mirrored JSON; disabled lifecycle (`0 bytes, 0 allocs`). Suite 4: `10,000-agent crowd: 0 allocs, median=2.091 ms (min=1.756 ms, max=2.315 ms), 1T==NT bitwise deterministic`. Suite 5: `Antipodal ORCA circle (24 agents): 0 allocs, worstOverlap=0 m, maxGoalErr=0.0355066 m`. Suite 6: `Continuum flow-field (deflection=12.5792 m), 3D Boids (order=0.995751, scatter=9.65713 m), panic contagion wave`. Suites 7–8: Road/Pedestrian Traffic (IDM red/green, MOBIL lane-change, AllWayStop FIFO, crosswalk yield) & Strategic Theater Director (diffusion, reinforce, supply-cut, flank, encircle, retreat). Suites 9–11: `3D Sparse Octree A*: aerial wall-bypass (5 wp, 138.105 m) & underwater reef-bypass (0 wp, 0 m), 0 allocs`; multi-modal nav (`0 allocs`); adversarial NaN/Inf/dt resilience. |
| **Generative Music, Lip-Sync & Multi-Medium Audio** (`batch3_verify/BreadthT3_GenerativeAudio.log`) | Pure C++20 syntax PASS (`.h` and `.hpp`); Mirror `checked=272 (Engine=233, Game=39), violations=0`; Boundary `scanned=1978 (Engine=435), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0` | `ALL GenerativeAudioAndLipSyncTest SUITES PASSED (0 RT allocs, 0 NaN/Inf).` | Suite 0: Mirrored config, upward overrides & `6` negative controls. Suite 1: `Music vertical sum(g^2)=1.000000, horizontal bar=96000 drift=0 samples, stingers=1, RT allocs=0`. Suite 2: `Lip-sync aa=0.993 (jaw=0.88), SS=0.978 (stretch=0.57), PP_burst=0.532 (seal=0.51), cues=12, RT allocs=0`. Suite 3A–B: `Fresnel T=0.0011176 (err=0.00e+00), underwater 200Hz vs 8kHz delta=95.6 dB`. Suite 3C: `Solid-wall mass law freqSlope=19.97 dB/dec, massDoubling=6.02 dB`. Suite 3D: `Vacuum transmission == 0.0` (exact silence). Suite 3E: `Doppler Air=1111.0 Hz (exp 1111.1), Water=307.0 Hz (exp 307.1)`. Suite 3F: `Medium-transition mono+stereo DSP RT allocs=0`. |
| **Genre Cameras & Frontier Cinematics** (`batch3_verify/BreadthT3_BroadCameraAndCinematics.log`) | Pure C++20 syntax PASS; compiled `-std=c++20 -O3 -Wall -Wextra -Werror`; Mirror `checked=272 (Engine=233, Game=39), violations=0`; Boundary `scanned=1978 (Engine=435), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0` | `ALL 10 GENRE CAMERA RIGS, FRONTIER NONLINEAR SEQUENCER, 180-DEGREE DIALOGUE DIRECTOR & ZERO-ALLOC TAKE RECORDER SUITES PASSED!` | Tests 1–10 PASS: mirrored strict config & opt-in zero-cost; 2.5D side-scroller (deadzone, look-ahead, platform snap, bounds); Isometric/RTS (monotonic zoom/pitch, glide, yaw snap, terrain clamp); Top-Down Twin-Stick (asymmetric aim lead & multi-target auto-zoom); Dynamic Split-Screen 2..4P Voronoi/Merge solver; Vehicle Rig (speed FOV, drift-lag slip, cockpit G-force head-bob, hood); Photo Mode Studio (6-DOF fly, turntable, collision sphere, guides, lens); Nonlinear Sequencer (bit-exact scrub, cues once, sub-sequences, time-dilation); Automated Dialogue Director (strict 180-deg line, OTS/CU/2-Shot/Reaction); Zero-Alloc Live Take Recorder & exact deterministic sequencer replay. |
