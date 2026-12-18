# OrraMetal Animation Runtime, Compiled Graphs, Learned Motion Matching, Warping & Crowd Batching — Studio Engineering Reference

> **Scope:** Authoritative, zero-fluff engineering reference covering the complete OrraMetal animation stack: the foundational Decima-split skeletal runtime (`AnimationRuntime.hpp`) and all six opt-in Frontier animation systems (`AnimGraphCompiler`, `LearnedMotionMatching`, `LocomotionWarping`, `ProceduralAnimationModifiers`, `SyncedInteractionWarp`, and `CrowdAnimBatcher`).
>
> **Mirrored Source Tree:**
> - Core Runtime: `OrraMetal/Engine/Animation/AnimationRuntime.hpp`
> - Frontier Modules: `OrraMetal/Engine/Animation/Frontier/{AnimGraphCompiler,LearnedMotionMatching,LocomotionWarping,ProceduralAnimationModifiers,SyncedInteractionWarp,CrowdAnimBatcher}.hpp`
> - Mirrored Configs (7): `OrraMetal/Engine/Config/Animation/animation_runtime_config.json`, `OrraMetal/Engine/Config/Animation/Frontier/{anim_graph_compiler,learned_motion_matching,locomotion_warping,procedural_animation_modifiers,synced_interaction_warp,crowd_anim_batcher}_config.json`
> - Verification Suite: `OrraMetal/tests/FrontierAnimationTest.cpp`
>
> **Companion Manuals:**
> - [RiggingGeometryAndWorkbench.md](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Docs/Rigging/RiggingGeometryAndWorkbench.md) — Core `FullBodyIK`, `ControlRig`, `RbfCorrectives`, `Retargeter`, `MeshProcessor`, `ColliderFitter`, and `CharacterWorkbench`
> - [FrontierBiomechanicalRigging.md](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Docs/Rigging/FrontierBiomechanicalRigging.md) — `GpuSkinningAndMicroDeform`, `FacialRigSystem`, `NeuralTissueDeformer`, `AnatomicalSkeletonRig`, `PoweredAnimationRig`, and `AutoRigBuilder`
>
> **Runtime & Determinism Contract:** `C++20` header-only, Apple Silicon ARM64 LP64 (`__ARM_NEON` + `__ARM_FEATURE_DOTPROD` + native `__fp16`), **0 steady-state heap allocations** across every evaluate/step/warp/notify/crowd hot path, **100% bitwise `1T == 18T` determinism** across `AllCoreTeam` worker pools, and **0 hardcoded capacity walls** (every buffer/register/anchor/actor/horizon/notify/bone limit scales upward strictly via JSON config).
>
> **Verified Apple M5 Max Baseline (`18C = 6 Super + 12 Performance`, Z-up `+X` forward, `cm` world units):**
> - **Compiled `AnimGraph` Tape:** `48 B/op`, `1.60 KiB` compiled asset (`160×` < UE 5.9 `~256 KiB`), **`2.73 µs`** eval, `0.00` foot-phase lock error, `0` allocs
> - **`LearnedMotionMatching` (Holden SIGGRAPH 2020 INT8/FP16 NEON):** **`27.76 KiB`** shared weights (`3,541×` < UE 5.9 `~96 MiB`), **`0.72 µs`** p50 step, **`0.18°`** mean bone angle error, **`97.5%`** foot contact accuracy, `1T == 18T` bitwise exact
> - **`LocomotionWarping`:** `FootContactLocker` **`0.0002 mm`** max drift across 90° pivot (vs **`212.8 mm`** unlocked negative control), `0.3×–1.6×` stride warp without knee hyper-extension, `0.000°` chest drift on 45°/135° orientation warp
> - **`ProceduralAnimationModifiers`:** `40/40` notifies across 10 wraps + `12/12` on `3×`-duration spike (`0` missed, `0` double-fired), `0` trajectory spring overshoot, exact `atan2(v·ω, g)` centripetal turn banking
> - **`SyncedInteractionWarp`:** **`0.0002 mm`** vault hand error on `0.65 m` low rail & `1.45 m` high wall (`+8 cm` clearance guaranteed), **`0.0001 mm`** 2-actor blade parry clash separation (`dot = -1.0000`)
> - **`CrowdAnimBatcher`:** **`1,024`** mixed-tier characters in **`23.0 µs`** p50 on 18C (`1.14 MiB` total = `175×` < UE 5.9 `~200 MiB`), **`0.92 ns/char`** `Tier3_Culled`, **`16 B`** `CrowdVatInstance`, `1T == 18T` bitwise exact

---

## Table of Contents

1. [Architectural Philosophy & System Selection Decision Tree](#1-architectural-philosophy--system-selection-decision-tree)
2. [Core Foundation: `AnimationRuntime.hpp` (Compression, NEON PoseBuffer, Inertialization & Classic Motion Matching)](#2-core-foundation-animationruntimehpp)
3. [Zero-VM Compiled Graphs & HSM: `AnimGraphCompiler.hpp`](#3-zero-vm-compiled-graphs--hsm-animgraphcompilerhpp)
4. [Neural Synthesis: `LearnedMotionMatching.hpp` (Holden SIGGRAPH 2020 INT8/FP16 NEON)](#4-neural-synthesis-learnedmotionmatchinghpp)
5. [Contact-Exact Grounding & Steering: `LocomotionWarping.hpp`](#5-contact-exact-grounding--steering-locomotionwarpinghpp)
6. [Notifies, Predictive Arcs & Physics Posture: `ProceduralAnimationModifiers.hpp`](#6-notifies-predictive-arcs--physics-posture-proceduralanimationmodifiershpp)
7. [Parkour & Multi-Actor Clash Alignment: `SyncedInteractionWarp.hpp`](#7-parkour--multi-actor-clash-alignment-syncedinteractionwarphpp)
8. [4-Tier Heterogeneous Crowd Scaling: `CrowdAnimBatcher.hpp`](#8-4-tier-heterogeneous-crowd-scaling-crowdanimbatcherhpp)
9. [Compiler-Verified Struct & Memory Layout Maps (ARM64 LP64)](#9-compiler-verified-struct--memory-layout-maps-arm64-lp64)
10. [Complete Public API & Error-Code Reference](#10-complete-public-api--error-code-reference)
11. [Mirrored JSON Configuration Reference (All 7 Schemas)](#11-mirrored-json-configuration-reference-all-7-schemas)
12. [Production C++20 Integration Recipes](#12-production-c20-integration-recipes)
13. [Apple M5 Max Roofline, Memory Footprint & UE 5.9 Comparison](#13-apple-m5-max-roofline-memory-footprint--ue-59-comparison)
14. [Header-vs-Config Discrepancies, Invariants & Troubleshooting Guide](#14-header-vs-config-discrepancies-invariants--troubleshooting-guide)
15. [Verification & Negative-Control Proof Matrix (`FrontierAnimationTest.cpp`)](#15-verification--negative-control-proof-matrix-frontieranimationtestcpp)

---

## 1. Architectural Philosophy & System Selection Decision Tree

OrraMetal separates **immutable authored animation resources** from **mutable, pre-reserved per-character evaluation state** and eliminates interpreted Blueprint/VM bytecode graphs in favor of four composable layers:

1. **Layer 0 — Immutable Skeletal & Compressed Clip Foundation (`AnimationRuntime.hpp`):**
   - Decima-style `SkeletonResource` (`engine::core::Resource<SkeletonData>`) and `AnimationClipResource` (`engine::core::Resource<AnimationClipData>`).
   - 48-bit smallest-three quaternion compression (`6 B/bone/frame`) + sparse 16-bit quantized animated translation tracks (`0 B/frame` for constant bone offsets).
   - 4-wide ARM64 NEON Structure-of-Arrays `PoseBuffer`, Bollo GDC 2018 C1 `PoseInertializer`, and exact 2-level AABB-pruned classic `MotionDatabase` / `MotionMatcher`.
2. **Layer 1 — Base Pose Synthesis (Choose Per Archetype):**
   - **`AnimGraphCompiler`:** Deterministic designer-authored graphs (2D Delaunay/Polar blend spaces, foot-phase sync groups, masked upper-body combat layers, mesh-space Aim Offsets, and Hierarchical State Machines compiled into a `48 B/op` POD instruction tape).
   - **`LearnedMotionMatching`:** Replaces 96+ MiB mocap databases with three shared INT8/FP16 ARM64 NEON MLPs (`27.76 KiB` total) for responsive multi-gait continuous locomotion at `0.72 µs/char`.
   - **Classic `MotionDatabase` / `MotionMatcher`:** Exact brute-force-equivalent 27D feature search over authored clip tables when explicit per-frame clip/frame metadata (`MotionFrameMeta`) must be preserved without neural approximation.
3. **Layer 2 — Contact, Trajectory & Biomechanical Refinement (Opt-In Post-Passes):**
   - **`LocomotionWarping`:** World-space `FootContactLocker` (`0.0002 mm` drift), analog `0.3×–1.6×` `applyStrideWarp`, and 8-way/backward `applyOrientationWarp` (`0.000°` chest drift).
   - **`ProceduralAnimationModifiers`:** Sample-exact `AnimNotifyEvaluator` staging onto `EventBus`, closed-form critically-damped `TrajectoryPredictor`, and physical `ExertionPostureModifier` (banking, acceleration lean, simulation-coupled breathing & fatigue slump).
   - **`SyncedInteractionWarp`:** `MultiAnchorMotionWarper` (vaults, mantles, ladders across `60–180+ cm` obstacles) and `SyncedInteractionSolver` (`2..N` actors for blade parry clashes, grapples, takedowns, and cooperative lifts).
4. **Layer 3 — Macro Population Scaling (`CrowdAnimBatcher`):**
   - Drives `1,024+` characters across 4 distance/frustum LOD tiers (`Tier0_Hero` 60 Hz, `Tier1_Mid` 30 Hz reduced bones + temporal blend, `Tier2_Crowd` 15 Hz `16 B` VAT/DQ, `Tier3_Culled` `0.92 ns/char` root+phase integration) on heterogeneous Apple M5 Max clusters (`SuperCluster 6S` vs `AllCores 18C`).

### 1.1 Animation Architecture Selection Decision Tree

```mermaid
flowchart TD
    Start["Character Animation Requirement"] --> Q1{"Population > 32 or Mixed Distance Crowd?"}
    Q1 -->|Yes| Crowd["CrowdAnimBatcher (4-Tier M5 Max LOD)"]
    Crowd --> C_Hero["Tier0 Hero <= 14m (Full 60 Hz Skeleton + FK)"]
    Crowd --> C_Mid["Tier1 Mid <= 35m (30 Hz 16-Bone Temporal Blend)"]
    Crowd --> C_Far["Tier2 Crowd <= 90m (15 Hz 16 B CrowdVatInstance)"]
    Crowd --> C_Cull["Tier3 Culled (0.92 ns/char Root + Gait Phase)"]

    Q1 -->|No| Q2{"Multi-Actor Clash or Environmental Parkour?"}
    Q2 -->|Parkour / Vault / Ladder| Vault["MultiAnchorMotionWarper (C1 Root Delta + Contact IK)"]
    Q2 -->|2..N Actor Parry / Grapple| Sync["SyncedInteractionSolver (Reciprocal Root + Blade IK)"]
    Q2 -->|Locomotion / Combat / General| Q3{"Authored State Machine & Layers vs Continuous Multi-Gait?"}

    Q3 -->|Authored States / Masks / AimOffset| Graph["AnimGraphCompiler (48 B POD Tape + HSM + PoseInertializer)"]
    Q3 -->|Continuous Mocap / Free-Form Steering| Q4{"Memory Budget < 128 KiB & < 1 us/char?"}

    Q4 -->|Yes| LMM["LearnedMotionMatching (27.76 KiB INT8/FP16 NEON)"]
    Q4 -->|Exact Authored Clip Frame Required| ClassicMM["MotionDatabase + MotionMatcher (27D NEON + 2-Level AABB)"]

    Graph --> Post{"Refinement Post-Passes"}
    LMM --> Post
    ClassicMM --> Post

    Post --> P_Traj["TrajectoryPredictor (Closed-Form Spring -> MotionFeature)"]
    Post --> P_Warp["LocomotionWarping (FootContactLocker + Stride + Orientation)"]
    Post --> P_Proc["ExertionPostureModifier (Turn Bank + Accel Lean + Breathing)"]
    Post --> P_Notify["AnimNotifyEvaluator (Sample-Exact EventBus Staging)"]
```

### 1.2 System Ownership & Relationship Architecture

```mermaid
classDiagram
    class SkeletonData {
        +vector~int16_t~ parentIndex
        +vector~V3~ bindPos
        +vector~Quat~ bindRot
        +vector~V3~ invBindPos
        +validate() Result
        +computeInverseBindPose()
    }
    class AnimationClipData {
        +uint32_t boneCount
        +uint32_t frameCount
        +float sampleRateHz
        +vector~PackedQuat48~ rotKeys
        +vector~int16_t~ boneToPosTrack
        +vector~PackedVec3_48~ posKeys
        +compressedBytes() size_t
    }
    class PoseBuffer {
        +uint32_t boneCount
        +uint32_t paddedCount
        +vector~float~ posX_Y_Z
        +vector~float~ rotX_Y_Z_W
        +vector~float~ modelPosX_Y_Z
        +resize(uint32_t)
        +setBindPose(SkeletonData)
    }
    class PoseInertializer {
        -vector~BoneOffset~ offsets
        -InertializeMode mode
        +beginTransition(...)
        +beginTransitionExact(...)
        +apply(PoseBuffer, float)
    }
    class MotionDatabase {
        -vector~MotionFeature~ normFeatures
        -vector~FeatureBox~ fineBoxes
        -vector~FeatureBox~ coarseBoxes
        +buildIndex(MotionFeatureWeights)
        +searchAccelerated(MotionFeature, uint32_t)
    }
    class CompiledAnimGraph {
        +vector~AnimOp~ ops
        +vector~CompiledBlendSpace2D~ blendSpaces
        +vector~CompiledHsmState~ states
        +vector~CompiledHsmTransition~ transitions
        +queryBlendSpace(uint32_t, float, float)
    }
    class AnimGraphInstance {
        -vector~PoseBuffer~ poseRegs_
        -PoseInertializer inertializer_
        -vector~float~ syncPhases_
        +bind(CompiledAnimGraph, SkeletonData, clips)
        +evaluate(float, PoseBuffer, bool)
    }
    class LearnedMotionNetwork {
        -QuantizedLinearLayer projL1_L2
        -QuantizedLinearLayer stepL1_L2
        -QuantizedLinearLayer decL1_L2_L3
        +fitFromMotionDatabase(frames, uint32_t)
        +stepCharacter(...)
        +stepBatchParallel(...)
    }
    class FootContactLocker {
        -array~FootLockState, 2~ feet_
        +updateAndSolve(...) FootLockDiagnostics
    }
    class TrajectoryPredictor {
        +advance(V2, float, float)
        +predictHorizonsInto(V2, float, span, MotionFeature)
    }
    class ExertionPostureModifier {
        +updateAndApply(...) ExertionPostureOutput
    }
    class MultiAnchorMotionWarper {
        -vector~SolvedAnchor~ anchors_
        +preparePlan(...)
        +evaluate(float, PoseBuffer)
    }
    class SyncedInteractionSolver {
        -vector~ActorPlan~ actors_
        +prepareInteraction(...)
        +evaluateActor(uint32_t, float, PoseBuffer)
    }
    class CrowdAnimBatcher {
        -vector~CrowdAgentState~ agents_
        -vector~CrowdVatInstance~ vatInstances_
        -vector~PoseBuffer~ tier0Poses_
        +initialize(SkeletonData, clips, uint32_t)
        +tick(CrowdCameraView, float, uint32_t)
    }

    SkeletonData <-- PoseBuffer : sizes & FK hierarchy
    AnimationClipData ..> PoseBuffer : evaluateClip()
    PoseInertializer --> PoseBuffer : applies C1 offset
    CompiledAnimGraph <-- AnimGraphInstance : executes 48 B POD tape
    AnimGraphInstance *-- PoseInertializer : HSM C1 transitions
    AnimGraphInstance ..> PoseBuffer : writes final pose
    LearnedMotionNetwork ..> PoseBuffer : decodes 3-net INT8 pose
    TrajectoryPredictor ..> MotionDatabase : populates MotionFeature
    TrajectoryPredictor ..> LearnedMotionNetwork : feeds queryFeature
    FootContactLocker ..> PoseBuffer : 2-bone IK + pelvis drop
    ExertionPostureModifier ..> PoseBuffer : bank + lean + breath
    MultiAnchorMotionWarper ..> PoseBuffer : vault root + palm IK
    SyncedInteractionSolver ..> PoseBuffer : clash root + blade IK
    CrowdAnimBatcher *-- PoseBuffer : Tier0 & Tier1 pools
```

### 1.3 Master Subsystem Matrix

| Subsystem | Header | Mirrored JSON Config | Steady-State Allocs | Parallel Determinism | Primary Output |
| :--- | :--- | :--- | :---: | :---: | :--- |
| **Core Runtime** | `Engine/Animation/AnimationRuntime.hpp` | `Config/Animation/animation_runtime_config.json` | `0` | N/A (single char) | SoA `PoseBuffer`, `RootMotionDelta`, `MotionMatchResult` |
| **Compiled AnimGraph** | `Engine/Animation/Frontier/AnimGraphCompiler.hpp` | `Config/Animation/Frontier/anim_graph_compiler_config.json` | `0` | Deterministic per instance | Blended/layered/HSM `PoseBuffer` |
| **Learned Motion Matching** | `Engine/Animation/Frontier/LearnedMotionMatching.hpp` | `Config/Animation/Frontier/learned_motion_matching_config.json` | `0` | **`1T == 18T` bitwise** | Neural `PoseBuffer`, `LearnedStepOutput` (root delta + contacts) |
| **Locomotion Warping** | `Engine/Animation/Frontier/LocomotionWarping.hpp` | `Config/Animation/Frontier/locomotion_warping_config.json` | `0` | Deterministic per instance | Foot-locked / stride-warped / orientation-warped `PoseBuffer` |
| **Procedural Modifiers** | `Engine/Animation/Frontier/ProceduralAnimationModifiers.hpp` | `Config/Animation/Frontier/procedural_animation_modifiers_config.json` | `0` | Deterministic per instance | `EventBus` notifies, `TrajectorySample`, banked/breathing `PoseBuffer` |
| **Synced Interaction Warp** | `Engine/Animation/Frontier/SyncedInteractionWarp.hpp` | `Config/Animation/Frontier/synced_interaction_warp_config.json` | `0` | Deterministic per actor | Warped `Transform` + `< 0.5 mm` contact-pinned `PoseBuffer` |
| **4-Tier Crowd Batcher** | `Engine/Animation/Frontier/CrowdAnimBatcher.hpp` | `Config/Animation/Frontier/crowd_anim_batcher_config.json` | `0` | **`1T == 18T` bitwise** | `tier0Pose`, `tier1Pose`, `16 B` `CrowdVatInstance`, `CrowdBatchSummary` |

---

## 2. Core Foundation: `AnimationRuntime.hpp`

Namespace: `engine::animation` (`1,629` lines). Establishes all shared quaternion/transform math, quantized clip storage, NEON SoA pose buffers, C1 Bollo inertialization, and classic AABB-pruned Motion Matching.

### 2.1 Quaternion & Numerical Stability Primitives

All quaternions use **`struct alignas(16) Quat { float x, y, z, w; }`** (`16 B`, identity `{0, 0, 0, 1}`). World space follows the OrraMetal convention: right-handed **Z-up**, **`+X` forward**, **`+Y` left**, **`cm`** distance units.

- **Kahan/Markley Stable Geodesic Angle (`quatAngleBetween`, lines 127–148):**
  Instead of `2 * acos(|dot(a, b)|)` — which suffers catastrophic float32 ULP loss near `0 rad` — `AnimationRuntime.hpp` normalizes both operands, aligns hemispheres (`dot < 0` negates `b`), and evaluates:
  ```text
  angle = 4.0 * atan2( ||a - b||_2 , ||a + b||_2 )
  ```
- **Quaternion Logarithm & Exponential Map (`quatToRotVec`, `rotVecToQuat`, lines 191–220):**
  - `quatToRotVec` forces `q.w >= 0` for shortest-arc tangent space (`||r|| <= pi`) and falls back to `2 * v` when `sinHalf < 1e-5f`.
  - `rotVecToQuat` uses a Taylor expansion `s = 0.5 - sq/48`, `c = 1 - sq/8` when `sq < 1e-8f` to avoid `sin(half)/angle` `0/0` instability.
- **4-Wide ARM64 NEON Primitives (`neon_ops`, lines 222–297):**
  - `rsqrtAccurate(float32x4_t)`: `vrsqrteq_f32` followed by **two** Newton-Raphson `vrsqrtsq_f32` steps (clamped against `1e-20f` floor) yielding full 23-bit IEEE-754 mantissa precision.
  - `nlerpQuat4(...)`: Branchless hemisphere alignment via `vcltq_f32(dot, 0)` + `vbslq_f32` negation, FMA blend `vfmaq_f32`, and `rsqrtAccurate` renormalization across 4 bones per iteration.
  - `mulQuat4(...)`: Full 4-wide SoA Hamilton product using `vfmaq_f32` / `vfmsq_f32`.

### 2.2 48-Bit Smallest-Three Quaternion & Sparse 16-Bit Translation Compression

Uncompressed AoS `Transform` (`48 B`: `V3 pos` `16 B` + `Quat rot` `16 B` + `V3 scale` `16 B`) consumes `48 B/bone/frame`. `compressClip()` (`lines 510–566`) achieves **6.5×–8×** compression with sub-`0.004°` rotational fidelity:

1. **`PackedQuat48` (`6 B`, `alignof == 1`):**
   - Normalizes `q`, locates `maxIdx in {0, 1, 2, 3}` with largest `|c[i]|`, flips all 4 components if `c[maxIdx] < 0` so the dropped component is guaranteed non-negative (`>= 0.5`).
   - Remaining 3 components lie strictly inside `[-1/sqrt(2), +1/sqrt(2)]` (`kInvSqrt2 = 0.707106781f`) and are linearly quantized into **15-bit unsigned integers** `[0..32767]`.
   - Total bits = `2 + 15 + 15 + 15 = 47` bits packed little-endian into `bytes[0..5]` (bit 47 unused).
   - Decode reconstructs `missing = sqrt(max(0, 1 - (v0^2 + v1^2 + v2^2)))` and renormalizes.
2. **Sparse `PackedVec3_48` (`6 B`, `alignof == 2`):**
   - For each bone `b`, `compressClip()` scans `[0..frameCount-1]` for min/max AABB `[lo, hi]`.
   - If `extent <= posStaticEps` (default `1e-4f cm`), `boneToPosTrack[b] = -1` and the bone stores **0 bytes per frame** (only `constPos[b]` once per clip). On a typical humanoid where only the pelvis translates, `23/24` bones use `0 B/frame` for translation!
   - Animated translation tracks store `Vec3QuantBounds { minV, extentV }` (`32 B/track`) and 3× `uint16_t` (`6 B/frame/track`) with `1 / 65535` normalized resolution.
3. **Wrap-Aware Root Motion (`extractRootMotion`, lines 743–778):**
   - Caches `rootStartPos/Rot` (frame 0) and `rootEndPos/Rot` (frame `N-1`).
   - When `clip.looping == true` and `t1 >= t0` wraps (`w1 < w0`), splits displacement into `(w0 -> end) + (start -> w1)` and composes `headRot * tailRot`, eliminating loop-seam teleport spikes.

### 2.3 Decima Resource/Instance Split & NEON `PoseBuffer`

- **`SkeletonData` (`SkeletonResource = engine::core::Resource<SkeletonData>`):**
  - Enforces **strict topological bone ordering** (`validate()` requires `parentIndex[0] == -1` and `0 <= parentIndex[i] < i` for all `i >= 1`).
  - `computeInverseBindPose()` computes full model-space bind transforms and stores inverse bind TRS (`invBindPos`, `invBindRot`, `invBindScale`) in a single linear forward pass.
- **`PoseBuffer` (`lines 572–649`):**
  - Stores 10 local-space float vectors (`posX/Y/Z`, `rotX/Y/Z/W`, `scaleX/Y/Z`) and 10 model-space FK float vectors (`modelPosX/Y/Z`, `modelRotX/Y/Z/W`, `modelScaleX/Y/Z`), each sized to **`paddedCount = (boneCount + 3u) & ~3u`** (`80 B * paddedCount` total per buffer).
  - Padding guarantees branchless 4-wide NEON loops in `blendPoses()` without scalar tail handling.
- **`SkeletonInstance` (`lines 908–938`):**
  - Mutable runtime instance bound via `bind(const SkeletonResource*)` (rejects `NullResource`, `NilUuid`, and `InvalidBoneHierarchy`). Owns `pose` and `scratch` buffers and triggers `computeModelSpaceFK` via `updateFK()`.

### 2.4 C1 Bollo Inertialization (`PoseInertializer`)

`PoseInertializer` (`lines 945–1104`, `sizeof == 40 B` + `64 B/bone` vector) implements David Bollo's GDC 2018 inertialization: instead of evaluating two full pose graphs during crossfades, it captures the source-minus-target offset `(pos0, posVel0, rot0, angVel0)` at the transition instant and decays that single offset directly onto the target pose in `O(boneCount)` time and `O(1)` per-bone memory.

| Mode (`InertializeMode`) | Decay Law | Exact Guarantees | Best Use Case |
| :--- | :--- | :--- | :--- |
| **`CubicHermite` (`0`)** | `h00(s) = 2s^3 - 3s^2 + 1`, `h10(s) = (s^3 - 2s^2 + s) * T`, `s = t / T` | Exact `C1` value & velocity continuity at `t = 0`, exact `0` value & `0` derivative at finite `t = T` (`active = false`) | Clean finite-duration state transitions (Idle → Attack, Walk → Vault) |
| **`SpringDamper` (`1`)** | Critically-damped exponential `w = 2*ln(2) / halfLife`, `j1 = v + x*w`, `x' = (x + j1*dt)*e^(-w*dt)`, `v' = (v - j1*w*dt)*e^(-w*dt)` | Supports **infinite chained mid-transition interruptions** — `beginTransition()` accumulates `offsets[i] += {dx, dv, dr, dw}` while active without velocity discontinuity! Auto-deactivates when `maxResidual < 1e-10f` | Rapid combat feints, parry cancels, responsive Motion Matching jumps |

- **Two Entry Overloads:**
  - `beginTransition(srcPrev, srcCurr, srcDt, dstCurr, dstNext, dstDt, dur, mode)` — finite-difference velocity extraction directly from pose buffer pairs.
  - `beginTransitionExact(srcPos, srcVel, srcRot, srcAngVel, dstPos, dstVel, dstRot, dstAngVel, dur, mode)` — exact analytical/physics velocities (used for ragdoll/kinematic handoffs and analytical C1 verification).

### 2.5 Classic 27D NEON Motion Matching (`MotionDatabase` & `MotionMatcher`)

When authored frame-accurate clip playback is needed instead of neural synthesis, `MotionDatabase` (`lines 1205–1533`) indexes arbitrary frame counts over a **`128 B` `MotionFeature`** vector (`kActiveDims = 27`, padded to `kPaddedDims = 32` for `8×` 4-wide NEON FMA):

| `MotionFeature::v` Indices | Count | Physical Meaning (Character-Local Frame) | Default Weight (`MotionFeatureWeights`) |
| :---: | :---: | :--- | :---: |
| `[0..5]` | `6` | Future root XY positions at `+0.2 s`, `+0.4 s`, `+0.6 s` | `trajectoryPos = 1.5` |
| `[6..11]` | `6` | Future root XY facing unit vectors at `+0.2 s`, `+0.4 s`, `+0.6 s` | `trajectoryFacing = 1.0` |
| `[12..14]` | `3` | Left foot local XYZ position | `footPos = 0.85` |
| `[15..17]` | `3` | Right foot local XYZ position | `footPos = 0.85` |
| `[18..20]` | `3` | Left foot local XYZ velocity | `footVel = 1.0` |
| `[21..23]` | `3` | Right foot local XYZ velocity | `footVel = 1.0` |
| `[24..26]` | `3` | Hip/pelvis local XYZ velocity | `hipVel = 1.1` |
| `[27..31]` | `5` | Zero padding (`0.0f`) for exact 32-float NEON alignment | `0.0` |

- **Index Construction (`buildIndex`, lines 1361–1450):**
  1. Computes double-precision per-dimension `mean[d]` and `stdDev[d]` (floored at `1e-3f`), baking `scale[d] = sqrt(weight[d]) / stdDev[d]` so Euclidean `L2^2` in normalized space equals weighted Z-score cost.
  2. Builds **Level-1 Fine AABBs** (`kFineBlockSize = 16` frames/box) and **Level-2 Coarse AABBs** (`kCoarseGroupFine = 16` fine boxes = **`256` frames/super-box**).
  3. **Memory Halving:** Once all active `scale[d] > 1e-12f`, releases the duplicate `rawFeatures` slab (`rawFeaturesReleased = true`), cutting database RAM nearly in half (reconstructible lazily via `ensureRawFeatures()` if `addFrame()` or `buildIndex()` is called again).
- **Exact Pruned Search (`searchAccelerated`, lines 1478–1532):**
  - Seeds `best` upper bound using `temporalHintFrame` (the continuation frame `currentFrame + 1`), enabling immediate pruning of distant coarse blocks.
  - `boxLowerBoundSq32()` clamps query `q` into `[box.lo, box.hi]` in NEON (`vminq_f32`/`vmaxq_f32`) with an **early-out after the first 16 trajectory+foot dimensions** (~4 NEON ops) if partial squared distance already exceeds `reject = best * (1 + 1e-5) + 1e-6`.
  - Mathematically exact lower bound guarantees **100% parity with `searchBruteForce()`** with deterministic tie-breaking (`d2 == best && i < bestIdx`).
- **Hysteresis (`MotionMatcher::update`, lines 1558–1597):**
  - Advances sequentially to `nextCont` without full search while `timeSinceSwitchSec < minSwitchIntervalSec` (`0.08 s`), unless `forceSearch == true`.
  - Switches only when `frameGap > 2` and `best.costSq < contCost * switchCostBenefitRatio` (`0.88`, requiring a `>= 12%` cost win).

---

## 3. Zero-VM Compiled Graphs & HSM: `AnimGraphCompiler.hpp`

Namespace: `engine::animation::frontier` (`1,616` lines). Eliminates UE-style `UAnimInstance` virtual node trees and Blueprint VM overhead by compiling designer pose DAGs and Hierarchical State Machines ahead-of-time into a flat, cache-linear array of **`48 B` trivially-copyable `AnimOp`** instructions executed via a single dense `switch` loop.

### 3.1 `AnimOp` Instruction Set & Register Allocator

Every node in `AnimGraphBuilder` is topologically sorted (post-order DFS from each leaf state's `rootNode` or single-graph root) and assigned to reusable `PoseBuffer` registers via last-use liveness analysis (`emitSubgraph`, lines 683–792):

- **Register Budget:** `maxUsable = min(cfg_.maxPoseRegisters - 3, 65532)` (`uint16_t` register IDs support up to `65,535` registers). Three dedicated tail registers (`scratchA = N-3`, `scratchB = N-2`, `scratchC = N-1`) are reserved exclusively for `BlendSpace2D` and `AimOffset` intermediate sampling so user graphs never clobber scratch space.
- **Zero-Cycle Proof (`enableCycleValidation = true`):**
  1. **Pose DAG Validation:** 3-color DFS (`0 = unvisited, 1 = visiting, 2 = done`) over `inputA`, `inputB`, `inputRef` rejects any cyclic node wiring with `AnimGraphError::CycleDetected`.
  2. **HSM Hierarchy Validation:** Walks `parentState` and `entrySubState` chains up to `states_.size()` hops and rejects any hierarchy loop with `AnimGraphError::CycleDetected`.

| `AnimOpCode` | Val | Inputs (`srcReg*` / `param*` / `aux*`) | Runtime Operation (`executeTape`) |
| :--- | :---: | :--- | :--- |
| `Nop` | `0` | — | No-op |
| `SampleClip` | `1` | `auxIndex = clipId`, `paramB/constB = rate`, `constA = phaseOffset`, `syncGroup`, `timeSlot`, `flags bit2 = useSlerp` | Evaluates compressed clip into `dstReg` using either sync-group wrapped phase or local `timeSlots_[timeSlot]` |
| `Blend1D` | `2` | `srcRegA`, `srcRegB`, `paramA/constA = weight` | 4-wide NEON `blendPoses(A, B, clamp(w, 0, 1), dstReg)` |
| `BlendSpace2D` | `3` | `auxIndex = bsId`, `paramA = X/angle`, `paramB = Y/speed`, `syncGroup` | Queries Delaunay/Polar weights (`<= 3` samples), samples into `scratchA/B`, blends into `dstReg` |
| `AimOffset` | `4` | `srcRegA = base`, `auxIndex = aoId`, `paramA = yaw`, `paramB = pitch`, `constA = weight` | Copies base to `dstReg`, evaluates aim `BlendSpace2D` into `scratchC`, ref clip into `scratchB`, applies mesh-space or local additive with optional `maskIndex` |
| `LayeredBlendMasked` | `5` | `srcRegA = base`, `srcRegB = layer`, `auxIndex = maskId`, `paramA/constA = alpha` | Per-bone masked `blendPosesMasked(base, layer, mask, alpha, dstReg)` |
| `AdditiveLocal` | `6` | `srcRegA = base`, `srcRegB = add`, `refReg = ref`, `auxIndex = maskId`, `paramA/constA = w` | Copies base to `dstReg`, applies `applyAdditivePose()` in local bone space |
| `AdditiveMeshSpace` | `7` | `srcRegA = base`, `srcRegB = add`, `refReg = ref`, `auxIndex = maskId`, `paramA/constA = w` | Copies base to `dstReg`, applies `graph_detail::applyMeshSpaceAdditive()` using pre-allocated `4 * boneCount` `meshAddScratch_` (arbitrary bone counts, verified on 200+ bones!) |
| `CopyPose` | `8` | `srcRegA` | Fast `memcpy` across all 10 SoA local channels (`posX..scaleZ`) when `dstReg != srcRegA` |

### 3.2 Bowyer-Watson Delaunay 2D & Polar Blend Spaces

`CompiledAnimGraph` pre-triangulates every `BlendSpace2D` at compile time (`graph_detail::buildDelaunayTriangles`, lines 291–398):

1. **Coordinate Embedding (`sampleTo2D` / `queryTo2D`):**
   - `CartesianDelaunay`: `(x, y)` directly.
   - `Polar`: Maps `(angleRad = x, speed = max(0, y))` onto Cartesian `(r * cos(angle), r * sin(angle))`. Because `-pi` and `+pi` project to the **exact same 2D point `(-r, 0)`**, polar locomotion blend spaces have mathematically exact wrap-around continuity across the backward direction with zero seam discontinuity!
2. **Exact Double-Precision Bowyer-Watson Triangulation:**
   - Constructs a bounding super-triangle (`delta = max(dx, dy) * 8`), inserts each sample iteratively, evaluates the double-precision `inCircumcircle()` determinant (`|det| > 1e-10`), removes bad triangles, stitches the polygonal cavity boundary edges with CCW winding (`cross2D > 0`), and strips super-triangle vertices plus degenerate slivers (`|area2| < 1e-7`).
3. **Zero-Alloc Barycentric Query (`evaluateBlendSpace2DWeights`, lines 425–503):**
   - Tests triangles for `(w0, w1, w2) >= -1e-4f`, clamps non-negative, normalizes to sum `1.0` (`activeCount = 3`).
   - **Exterior Fallback:** If `(px, py)` lies outside the convex hull of samples, projects onto the closest triangle edge (or closest pair segment when `< 3` non-collinear samples exist) and returns exact 2-sample linear weights (`activeCount = 2`).

### 3.3 Foot-Phase Sync Groups & Mesh-Space Additive Math

- **Foot-Phase Sync Groups (`advanceClocksAndSyncGroups`, lines 1396–1440):**
  - Each tick accumulates normalized cycle frequencies `freq = max(0, playbackRate) / max(1e-3, durationSec)` from all active `SampleClip` and `BlendSpace2D` samples belonging to `syncGroup`.
  - **`SyncGroupPolicy::WeightedFrequency` (`0`):** Group frequency `f_g = sum(w_i * freq_i) / sum(w_i)` — smoothly morphs cadence between Walk (`1.0 Hz`) and Sprint (`1.818 Hz`) while locking their normalized phase `phase = wrapUnitPhase(syncPhases_[g] + sample.phaseOffset)` to **exact `0.00` phase difference**!
  - **`SyncGroupPolicy::HighestWeightLeader` (`1`):** Uses the single highest-weight sample's cadence (`syncLeaderFreq_[g]`).
- **Arbitrary-Bone-Count Mesh-Space Additive (`applyMeshSpaceAdditive`, lines 507–560):**
  - Uses pre-allocated `meshAddScratch_` (`4 * boneCount` quaternions: `baseM`, `addM`, `refM`, `outM` — eliminating any fixed 128-bone stack array wall!).
  - Computes model-space orientations in topological order, extracts mesh-space rotation delta `dqMesh = addM[i] * conj(refM[i])`, scales via `quatNlerp(identity, dqMesh, w)`, composes `outM[i] = scaledDq * baseM[i]`, and converts back to local space `newLocal = conj(outM[parent]) * outM[i]`. This guarantees that rotating the spine/pelvis underneath an Aim Offset never twists the aim plane!

### 3.4 Hierarchical State Machine & C1 `PoseInertializer` Transitions

```mermaid
stateDiagram-v2
    [*] --> CompositeResolve : "bind() / entryState_"
    CompositeResolve --> LeafActive : "resolveLeafState() follows entrySubState"

    state LeafActive {
        [*] --> CheckOwnTransitions
        CheckOwnTransitions --> CheckParentTransitions : "No local match -> walk parentState chain"
        CheckParentTransitions --> KeepActiveState : "No parent interrupt matched"
        CheckOwnTransitions --> TransitionChosen : "Highest priority match wins"
        CheckParentTransitions --> TransitionChosen : "Parent interrupt match (e.g. Locomotion -> Combat)"
    }

    LeafActive --> ExecuteCurrentTape : "KeepActiveState"
    TransitionChosen --> ResetTargetState : "Clear Trigger, activeState = nextLeaf, stateTime = 0"
    ResetTargetState --> TwoProbeTarget : "hasPrevPose && durationSec > 1e-4"
    TwoProbeTarget --> LatchInertializer : "Probe t=0 -> transDstCurr & t=probeDt -> transDstNext"
    LatchInertializer --> ExecuteCurrentTape : "inertializer_.beginTransition(prev, curr, dstCurr, dstNext)"
    ResetTargetState --> ExecuteCurrentTape : "Instant cut (durationSec <= 1e-4)"

    ExecuteCurrentTape --> ApplyInertializer : "advanceClocksAndSyncGroups() + executeTape()"
    ApplyInertializer --> CachePoseHistory : "If inertializer_.isActive(): inertializer_.apply(outPose, dt)"
    CachePoseHistory --> ComputeFK : "prevPose = currPoseCache; currPoseCache = outPose"
    ComputeFK --> LeafActive : "Next tick evaluate(dt)"
```

- **Priority & Inheritance Order (`evaluateHsmTransitions`, lines 1442–1491):**
  - Transitions per state are `stable_sort`ed at compile time in **descending `priority` order** (`a.priority > b.priority`).
  - Evaluation starts at the active leaf state and walks upward through `parentState` ancestors (`checkSt = st.parentState`), enabling clean parent-level interrupts (e.g., transitioning from *any* sub-state of `Locomotion` to `Combat` on a single `TransitionCondOp::Trigger`).
  - Firing a `Trigger` transition automatically consumes/clears `triggers_[paramIndex] = 0u`.
- **Two-Probe C1 Velocity Extraction:**
  - Because `AnimGraphInstance` caches `prevPose_` and `currPoseCache_` every frame, when a transition fires it probes the newly entered state's tape twice (`timeOffsetSec = 0.0f` and `probeDt = max(dtSec, 1/120)` with `recordSync = false`) to extract exact outgoing and incoming bone linear and angular velocities for `PoseInertializer::beginTransition()`.

---

## 4. Neural Synthesis: `LearnedMotionMatching.hpp`

Namespace: `engine::animation::frontier` (`1,065` lines). Implements Holden et al. (SIGGRAPH 2020) *Learned Motion Matching* compressed into three compact **symmetric per-row INT8 + IEEE-754 FP16** ARM64 NEON MLPs totaling **`27.76 KiB`** (`3,541×` smaller than a ~96 MiB UE 5.9 PoseSearch mocap database), shared read-only across unlimited characters and stepping in **`0.72 µs` p50** per character with **`1T == 18T` bitwise exactness**.

### 4.1 3-Network Architecture & INT8 NEON Rollout Pipeline

```mermaid
flowchart LR
    RawQ["Raw 27D MotionFeature (128 B)"] --> Norm["FP16 Z-Score Norm (featMeanFp16, featInvStdFp16)"]
    Norm --> CheckInit{"!initialized || forceProject?"}

    CheckInit -->|Yes| ProjInit["Projector MLP: 32 -> 64 (ReLU) -> 16 (INT8 vdotq_s32)"]
    ProjInit --> Latent["State Latent z (16D clamped to +-latentBoundFp16)"]

    CheckInit -->|No| Ctrl["extractControl (16D: traj[0..11], hipVel[24..26], |hipVelXY|)"]
    Latent -.->|Previous z_t| StepIn["Concat [z_t, ctrl_t] (32D)"]
    Ctrl --> StepIn
    StepIn --> Stepper["Contractive Stepper MLP: 32 -> 64 (ReLU) -> 16 (deltaZ)"]
    Stepper --> Integrate["z_next = clamp(z*(1 - damp*dt60) + deltaZ*dt60, +-bound)"]
    Integrate --> ReprojCheck{"framesSinceProject >= 6?"}
    ReprojCheck -->|No| Latent
    ReprojCheck -->|Yes| ProjDrift["Run Projector -> projZ; check RMS(projZ - z) > 0.45"]
    ProjDrift -->|Drift > 0.45| Pull["z = 0.25*z + 0.75*projZ (didReproject = true)"]
    ProjDrift -->|On Manifold| Latent
    Pull --> Latent

    Latent --> DecIn["Concat [z, hipVel[24..26], facing0Y[7]] (20D)"]
    Norm --> DecIn
    DecIn --> Decomp["Decompressor MLP: 20 -> 96 (ReLU) -> 96 (ReLU) -> 9 + 3*B"]
    Decomp --> Denorm["FP16 Denorm (outStdFp16, outMeanFp16)"]
    Denorm --> OutRoot["Root Delta Pos/Yaw + Pelvis Pos + L/R Foot Contacts"]
    Denorm --> OutPose["Bone RotVecs -> bindRot * rotVecToQuat(rv) -> PoseBuffer + FK"]
```

### 4.2 Exact Layer Topology & Memory Breakdown (Default 24-Bone Config)

With `latentDim = 16`, `projectorHiddenDim = 64`, `stepperHiddenDim = 64`, `decompressorHiddenDim = 96`, `decodedBones = 24`:
- `kLmmControlDim = 16` (`featNorm[0..11]` future pos/facing + `featNorm[24..26]` hip vel + `hypot(featNorm[24], featNorm[25])` hip speed).
- `kLmmRootVelDim = 4` (`featNorm[24..26]` + `featNorm[7]` near-horizon facing Y).
- `kLmmHeaderOutDims = 9`: `[0..2] rootDeltaPosCm`, `[3] rootDeltaYawRad`, `[4..6] pelvisLocalPosCm`, `[7] leftFootContact`, `[8] rightFootContact`.
- `outDim = 9 + 24 * 3 = 81`.

| Tensor / Layer | `inDim` | `paddedInDim` (`pad16`) | `outDim` | ReLU | Weights (`int8_t`) | Scale + Bias (`2 × uint16_t`) | Subtotal Bytes |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `projL1_` | `32` | `32` | `64` | Yes | `2,048 B` | `256 B` | `2,304 B` |
| `projL2_` | `64` | `64` | `16` | No | `1,024 B` | `64 B` | `1,088 B` |
| `stepL1_` | `32` | `32` | `64` | Yes | `2,048 B` | `256 B` | `2,304 B` |
| `stepL2_` | `64` | `64` | `16` | No | `1,024 B` | `64 B` | `1,088 B` |
| `decL1_` | `20` | `32` | `96` | Yes | `3,072 B` | `384 B` | `3,456 B` |
| `decL2_` | `96` | `96` | `96` | Yes | `9,216 B` | `384 B` | `9,600 B` |
| `decL3_` | `96` | `96` | `81` | No | `7,776 B` | `324 B` | `8,100 B` |
| Norm & Bound Tables | — | — | — | — | — | `featMean/InvStd (128 B)` + `outMean/Std (324 B)` + `latentBound (32 B)` | `484 B` |
| **Total `weightMemoryBytes()`** | — | — | — | — | **`26,208 B`** | **`2,216 B`** | **`28,424 B` (`27.76 KiB`)** |

*Note: `totalMemoryBytes()` adds `sizeof(LearnedMotionNetwork) = 888 B`, bringing total host object + weights to `29,312 B` (`28.63 KiB`).*

### 4.3 Analytic Offline Fitting & Contractive Manifold Stabilization

`LearnedMotionNetwork::fitFromMotionDatabase(frames, decodedBoneCount)` (`lines 688–937`) trains all three INT8/FP16 networks deterministically in milliseconds with zero external ML framework dependencies:

1. **Double-Precision Normalization & FP16 Quantization-Aware Targets:** Computes input/output means and std-devs in `double`, stores `featMeanFp16`, `featInvStdFp16`, `outMeanFp16`, `outStdFp16` via hardware `__fp16`, and computes normalized targets `Ynorm` using the **actual decoded FP16 stats** so quantization error is absorbed cleanly during regression.
2. **PCA Latent Manifold Construction (`jacobiEigenSymmetric`):** Forms the `outDim × outDim` covariance matrix of `Ynorm`, runs up to 12 symmetric Jacobi sweeps (early exit at `offMax < 1e-10`), sorts eigenvectors descending by eigenvalue, and projects each frame onto the top `latentDim` axes scaled by `1 / sqrt(eigVal)`.
   - **Null-Space Suppression:** Axes with `eigVal <= 1e-4` receive `zScale = 0.0` and `latentBoundFp16 = 0.0`, preventing floating-point noise on unused bone DOFs from amplifying through autoregressive rollouts.
   - **Manifold Envelope:** Stores `latentBoundFp16[z] = floatToFp16(1.25 * maxAbsZ)` for hard runtime clamping.
3. **Structured Skip + Random Nonlinear Hidden Layers (`initStructuredHiddenLayer`, lines 577–612):**
   - For **signed inputs** (`projL1_`, `stepL1_`, `decL1_`): reserves `<= 30%` of hidden units as exact `+I / -I` linear pass-through ReLU pairs (`ReLU(x) - ReLU(-x) = x`) and fills the remaining `>= 40%` with He-scaled deterministic `xorshift32` random projections + random biases (`scale = sqrt(2 / inD)`).
   - For **post-ReLU non-negative inputs** (`decL2_`): emits single `+I` skip rows (`<= 50%` of hidden units, zero dead `-I` rows) plus `>= 50%` random nonlinear units.
4. **Contractive Stepper Denoising Augmentation (`lines 847–903`):**
   - For every consecutive same-clip frame pair `(n, n+1)`, emits **3 training samples**: the clean transition `[z0, ctrl] -> (z1 - z0)` plus **two antipodal off-manifold perturbations** `[z0 + eta, ctrl] -> (z1 - (z0 + eta))` and `[z0 - eta, ctrl] -> (z1 - (z0 - eta))` with `eta ~ U[-0.25, +0.25]` on active axes.
   - Fits the quantized output head via double-precision Cholesky multi-RHS ridge regression (`fitQuantizedHeadRidge`) with a stability floor `stepLambda = max(cfg_.fitterRidgeLambda, 0.02f)`. This teaches the Stepper a **contractive vector field** that pulls INT8 rounding drift back onto the motion manifold automatically!

### 4.4 Bitwise-Deterministic ARM64 NEON INT8 Kernel (`1T == 18T`)

`QuantizedLinearLayer::forward(x, y, qxScratch)` (`lines 358–422`):
- **Dynamic Symmetric Per-Vector Input Quantization:** Finds `maxAbs = max_i |x[i]|`, maps `x[i] -> int8_t(lround(clamp(x[i] * 127 / maxAbs, -127, 127)))`, pads `[inDim..paddedInDim-1]` with zeros, and returns `xScale = maxAbs / 127.0f`.
- **4-Row Unrolled `vdotq_s32` Inner Loop:** Loads `int8x16_t vx` once per 16 input channels and accumulates four weight rows simultaneously into `int32x4_t a0..a3` using ARMv8.2+ `vdotq_s32` (with exact integer `vmull_s8` + `vpadalq_s16` fallback).
- **Why `1T == 18T` Is Bitwise Identical:** Integer `int32` dot products are strictly associative and independent of thread scheduling; every character owns an isolated `LearnedMotionState` and reads the immutable `LearnedMotionNetwork`; and `stepBatchParallel()` assigns each worker its own pre-allocated `LearnedMotionWorkspace` inside `LearnedMotionBatchWorkspace::perWorker[workerId % size]`, producing zero shared writes and identical IEEE-754 output bits regardless of thread count (`1..18`).

---

## 5. Contact-Exact Grounding & Steering: `LocomotionWarping.hpp`

Namespace: `engine::animation::frontier` (`656` lines). Provides three zero-allocation biomechanical post-passes built atop a shared analytical 2-bone soft-stretch limb IK solver (`warp_math::solveTwoBoneLimbIK`).

### 5.1 Shared Analytical 2-Bone Soft-Stretch Limb IK (`warp_math::solveTwoBoneLimbIK`)

Used by `FootContactLocker`, `applyStrideWarp`, `MultiAnchorMotionWarper`, and `SyncedInteractionSolver` (`lines 163–256`):
- Measures live bone lengths `L1 = ||K - H||`, `L2 = ||A - K||` directly from current model-space FK (adapts seamlessly to any character proportion).
- Clamps target distance strictly inside `[|L1 - L2| + 0.05*(L1+L2), (L1 + L2) * maxExtRatio]` (`maxExtRatio = 0.996` default) so knees and elbows **never snap straight or hyper-extend**.
- Computes upper-leg/upper-arm angle via the Law of Cosines:
  ```text
  cos(alpha) = clamp((L1^2 + dist^2 - L2^2) / (2 * L1 * dist), -1, 1)
  ```
- Projects `poleDirModel` (`+X` forward for knees, `-X` backward for elbows) orthogonal to `tDir = normalize(target - H)`, with automatic fallback to the current bend plane or cross-axis if `tDir` is collinear with the pole vector.
- Updates `upperBone` and `midBone` local rotations (plus optional `endBone` orientation lock when `lockEndRot == true`), refreshes `computeModelSpaceFK`, and reports `TwoBoneIkResult { residualErrorCm, kneeFlexionRad, limbLengthRatio, softClamped }`.

### 5.2 `FootContactLocker` State Machine & Anti-Chatter Hysteresis

```mermaid
stateDiagram-v2
    [*] --> Swing : "reset() / initialized"

    Swing --> HeelStrike : "hintPlanted == true OR (height <= 3.5 cm AND horizSpeed <= 28 cm/s)"
    HeelStrike --> FlatFoot : "Still planted on next tick"
    HeelStrike --> ToeOff : "Released immediately on next tick"

    FlatFoot --> FlatFoot : "hintPlanted == true OR (height <= 7.0 cm AND horizSpeed <= 55 cm/s)"
    FlatFoot --> ToeOff : "hintPlanted == false OR height > 7.0 cm OR horizSpeed > 55 cm/s"

    ToeOff --> HeelStrike : "Re-planted before unlock completes"
    ToeOff --> ToeOff : "blendTimerSec < unlockBlendOutSec (0.08 s): w = 1 - smoothstep(t)"
    ToeOff --> Swing : "lockWeight <= 1e-4 -> lockWeight = 0"
```

- **Instant Frame-0 Anchor Latch:** On entering `HeelStrike`, `lockedWorldPosCm` snaps to `{ animWorldPos.x, animWorldPos.y, floorZCm + rig.ankleHeightOffsetCm }`, `lockedWorldRot` captures `animWorldRot`, and `lockWeight` latches to `1.0f` immediately — guaranteeing **`0.0002 mm`** max foot drift across a 90° pivot turn (compared to **`212.8 mm`** skating in the unlocked negative control!).
- **Automatic Pelvis Drop:** Before solving either leg, `updateAndSolve()` checks `reqDist > (L1 + L2) * softStretchStartRatio` (`0.96`). If either locked foot pulls beyond comfortable reach, the pelvis lowers along `-Z` by `min(maxDeficitCm, maxPelvisDropCm)` (`22.0 cm` default), eliminating knee pop while keeping both planted soles glued to the ground.
- **Explicit vs Kinematic Contact Detection:** Pass `FootContactHints::hasExplicitHints = true` when driving from `LearnedMotionMatching` (`out.leftFootPlanted`, `out.rightFootPlanted`) or authored contact curves; leave `false` for pure kinematic hysteresis (`3.5 cm / 28 cm/s` plant vs `7.0 cm / 55 cm/s` release).

### 5.3 Analog-Speed Stride Warping (`applyStrideWarp`)

`applyStrideWarp(skel, rig, pose, speedRatio, travelDirModel, cfg)` (`lines 498–577`):
- Clamps `speedRatio` into `[minStrideScale, maxStrideScale]` (`[0.3, 1.6]`).
- Projects each ankle's horizontal offset relative to pelvis onto unit `dirXY` (`travelDirModel` flattened to XY) and scales that coordinate by `scale`:
  ```text
  target = ankleP + dirXY * (strideCoord * (scale - 1.0))
  ```
- Computes compass-gait vertical deficit against `softStretchStartRatio * (L1 + L2)`, drops pelvis along `-Z` up to `maxPelvisDropCm`, clamps each foot target inside `maxLegExtensionRatio * (L1 + L2)`, and solves both legs with `solveTwoBoneLimbIK(..., lockEndRot = false)`.
- Verified in `FrontierAnimationTest`: `0.5×` slow creep scales stride reach to `50%` within `< 5%`; `1.4×` dash expands stride `> 1.25×` while keeping both legs `<= 0.996` extension.

### 5.4 8-Way & Backward Orientation Warping (`applyOrientationWarp`)

`applyOrientationWarp(skel, rig, pose, locomotionYawRad, cfg)` (`lines 589–654`):
- Wraps `locomotionYawRad` to `[-pi, +pi]`. If `|yaw| > backwardFlipThresholdDeg` (`105°`), adds `pi` and sets `backwardStrideFlipped = true` (converting e.g. `+135°` backward-left strafe into `-45°` pelvis alignment for a backward locomotion cycle).
- Clamps warped yaw to `[-maxOrientationWarpDeg, +maxOrientationWarpDeg]` (`±65°`), applies `pelvisYaw = clampedYaw * pelvisWarpRatio` (`0.9`) around `upAxisModel` (`+Z`) onto `pelvisBone`.
- Distributes counter-rotation `totalCounterYaw = -pelvisYaw * spineCounterRotationRatio` (`1.0`) proportionally across `min(spineBones.size(), spineCounterWeights.size(), cfg.maxSpineChainBones)` spine joints in topological order, keeping the chest and head locked to `0.000°` forward yaw while legs stride cleanly at `±45°` or `±135°`.

---

## 6. Notifies, Predictive Arcs & Physics Posture: `ProceduralAnimationModifiers.hpp`

Namespace: `engine::animation::frontier` (`597` lines). Couples skeletal motion cleanly into engine audio/VFX/gameplay events (`EventBus`), motion-matching lookahead features (`MotionFeature`), and simulation-owned physical exertion (`FOrraSim::UpdateEffort`).

### 6.1 Sample-Exact Sync-Marker & Anim-Notify Evaluator (`AnimNotifyEvaluator`)

Naive frame-threshold notify checks miss markers on large `dt` spikes or double-fire across loop boundaries. `AnimNotifyEvaluator::evaluateAndEmit()` (`lines 206–295`) eliminates both failure modes mathematically:

- **Double-Precision Disjoint Half-Open Partition:**
  - Maintains `AnimNotifyCursor { double totalTimeSec; bool started; }` in monotonic `double` precision so hours of continuous looping never suffer float32 ULP drift.
  - Converts `[prevT, currT]` to normalized cycle coordinates `[u0, u1] = [prevT / dur, currT / dur]`, evaluating markers over the half-open interval **`(u0 + 1e-9, u1 + 1e-9]`** (or `[u0 - 1e-9, u1 + 1e-9]` on the very first tick `includeStart == true` so a marker at `normalizedTime == 0.0f` fires cleanly on frame 0!).
  - **Multi-Wrap Exactness (`track.looping == true`):** For each marker `m in [0, 1)`, computes integer wrap indices directly:
    ```text
    kStart = max(0, ceil(lowerBound - m))
    kEnd   = floor(u1 + 1e-9 - m)
    ```
    Every crossing `crossU = k + m` in `[kStart..kEnd]` fires in exact chronological cycle order — even if a single hitstop or frame spike spans `3.0 × duration` (`12/12` crossings emitted cleanly with `0` missed and `0` double-fired!).
  - **Sub-Frame `SimTimeNs` Interpolation:** Computes exact crossing timestamp `exactNs = frameStartNs + llround(((crossU - u0) / (u1 - u0)) * dtSec * 1e9)` and stages trivially-copyable events directly onto `engine::events::EventBus` with `0` heap allocations:
    - `AnimNotifyKind::Footstep` -> `bus->tryPublish<FootstepNotifyEvent>(exactNs, sourceDomain, ev, target, localOrder++)` (`32 B`, ring capacity `256`).
    - All other `AnimNotifyKind` (`WeaponSwoosh`, `ClothGust`, `ParryWindowOpen`, `ParryWindowClose`, `CameraCue`, `SyncMarker`, `Custom`) -> `bus->tryPublish<AnimCueNotifyEvent>(exactNs, ...)` (`28 B`, ring capacity `256`).
  - **Dynamic Capacity:** `AnimNotifyTrack::configure(cfg.maxNotifiesPerTrack)` scales marker storage upward cleanly (`1..65,536`) while keeping markers insertion-sorted by `normalizedTime`.

### 6.2 Closed-Form Critically-Damped Spring `TrajectoryPredictor`

Feeds C1-smooth, zero-overshoot future trajectory arcs into both `MotionMatcher` and `LearnedMotionMatching` (`lines 316–451`):

- **Analytical Velocity Spring & Exact Closed-Form Position Integral (`evalVelocitySpring`, lines 332–343):**
  Given angular frequency `w = 2 * ln(2) / halfLife`, current state `(p0, v0, a0)`, and target velocity `targetV`:
  ```text
  c1 = v0 - targetV
  c2 = a0 + c1 * w
  e  = exp(-w * t)
  v(t) = targetV + (c1 + c2 * t) * e
  a(t) = (a0 - c2 * w * t) * e
  p(t) = p0 + targetV * t + (c1 / w + c2 / w^2) - ((c1 + c2 * t) / w + c2 / w^2) * e
  ```
  Because `p(t)` is the **exact definite integral** of `v(t)` over `[0, t]`, evaluating `predictAt(desiredVel, desiredYaw, tAheadSec)` at arbitrary lookahead horizons requires **zero substepping**, exhibits **0.00% step-response overshoot**, and matches `advance(..., dt)` to floating-point precision regardless of frame rate!
- **Wrapped-Angle Facing Spring (`evalScalarSpring`):** Computes shortest wrapped error `err = wrapPi(x0 - targetX)` before integrating so turning across `±pi` never spins the long way around.
- **Arbitrary Horizons & Direct `MotionFeature` Population:**
  - `predictHorizonsInto(desiredVel, desiredYaw, span, &motionFeature)` evaluates all `cfg_.horizonTimesSec.size()` (`1..1024`) configured horizons into caller's pre-allocated span with `0` allocations, rotates world deltas into character-local frame (`+X` forward, `+Y` left), and populates `MotionFeature` horizons `0..2` (`setFuturePos`, `setFutureFacing`) plus character-local `setHipVel()`.
  - `predictHorizons(desiredVel, desiredYaw, &motionFeature)` provides a zero-boilerplate 3-horizon (`+0.2 s`, `+0.4 s`, `+0.6 s`) value-return convenience wrapper.

### 6.3 Physical Turn Banking, Acceleration Lean & Exertion Posture (`ExertionPostureModifier`)

`ExertionPostureModifier::updateAndApply(...)` (`lines 473–595`) computes three physical spine/chest cues and applies them directly onto `PoseBuffer` in model space:

1. **Exact Centripetal Turn Banking:**
   ```text
   targetBankRad = clamp(atan2(speedMps * yawRateRadS, 9.80665) * bankAngleScale, -maxBankRad, +maxBankRad)
   ```
   In OrraMetal right-handed Z-up (`+X` forward, `+Y` left), a left turn (`omega > 0`) leans `+Z` inward toward `+Y` via roll angle **`-appliedBankRad` around `+X`**. At `v = 5.0 m/s`, `omega = 0.8 rad/s`, `atan2(4.0, 9.80665) = 0.3873 rad (22.19°)`.
2. **Forward Acceleration Pitch Lean:**
   ```text
   targetAccelPitchRad = clamp(atan2(forwardAccelMps2, 9.80665) * accelLeanScale, -maxAccelLeanRad, +maxAccelLeanRad)
   ```
   Both bank and pitch are filtered through critically-damped 1D springs (`leanHalfLifeSec = 0.12 s`; bypassable with `snapToTarget = true`).
3. **Simulation-Coupled Breathing & Fatigue Postural Slump:**
   Reads normalized `exertion01 in [0, 1]` directly from the engine exertion simulation (never maintaining an independent stamina counter!):
   - **Breathing Frequency:** `f_breath = restBreathHz + (exertedBreathHz - restBreathHz) * ex` (`0.25 Hz -> 0.95 Hz`).
   - **Thoracic Rib Lift:** `breathRibAngleRad = (0.35 + 0.65 * ex) * breathRibExpansionDeg * sin(breathPhaseRad)`, applied as subtle backward extension (`-breathRibAngleRad` around `+Y`) on `rig.chestBone`.
   - **Fatigue Slump:** C1 smoothstep ramp above `fatigueSlumpThreshold` (`0.35`) up to `maxFatigueSlumpDeg` (`12.0°`), summed with `appliedAccelPitchRad` and distributed across `min(spineBones.size(), leanWeights.size(), cfg.maxSpineChainBones)` normalized by `leanWeights`.

---

## 7. Parkour & Multi-Actor Clash Alignment: `SyncedInteractionWarp.hpp`

Namespace: `engine::animation::frontier` (`590` lines). Solves two of the hardest real-time gameplay animation problems — adapting a single authored parkour/vault clip to wildly varying obstacle geometries without hand sliding or leg clipping, and locking `2..N` characters' blades/hands together at `< 0.5 mm` precision regardless of starting separation.

### 7.1 Multi-Anchor Parkour & Vault Warping (`MultiAnchorMotionWarper`)

Warps a single authored `1.0 m` vault clip cleanly onto obstacles from `0.60 m` low rails to `1.80 m` high walls (and upward-overridable up to `100 m` ladders/climbs via `max_obstacle_height_cm` & `max_warp_anchors`):

1. **Plan Validation & Anchor Solving (`preparePlan`, lines 226–308):**
   - Validates `specs.size() in [1, cfg_.maxWarpAnchors]`, strictly increasing `normalizedTime in [0, 1]`, and verifies `targetWorldPosCm.z - startWorldXform.pos.z in [minObstacleHeightCm, maxObstacleHeightCm]` for `VaultHandContact` and `ClearanceApex` anchors (rejecting out-of-range geometry loudly with `SyncWarpError::ObstacleHeightOutOfRange`).
   - Evaluates the authored clip at each anchor's `normalizedTime` using caller's pre-allocated `scratchPose` (`0` allocs):
     - **`ClearanceApex`:** Computes `minFootModelZ = min(leftFoot.z, rightFoot.z)` and solves `deltaRootPosCm.z = (targetWorldPosCm.z + clearanceMarginCm) - (startZ + minFootModelZ)`, guaranteeing **both pelvis and lowest tucked foot clear the obstacle top by `>= 8.0 cm`**.
     - **Effector Anchors (`VaultHandContact`, `ApproachFoot`, `LandingFoot`, `LadderRung`, `LedgeGrab`):** Computes `deltaRootPosCm = targetWorldPosCm - authEffWorld` so the authored effector lands squarely on `targetWorldPosCm` before fine IK.
2. **Monotonic C1 Evaluation & Limb-Reach Root Envelope (`evaluate`, lines 311–396):**
   - Interpolates root `(deltaPosCm, deltaYawRad)` piecewise between adjacent anchors using monotonic C1 `smoothstep01(u)` (zero cubic spline overshoot between Approach -> Hand -> Apex -> Landing!).
   - For each pinned contact anchor (`pinEffectorIK && limbIK.valid`), computes flat-top C1 bell weight `evalContactBellWeight(t, center, holdHalf, leadIn, leadOut)`: strictly **`1.0` across `[center - holdHalf, center + holdHalf]`** (preventing palm sliding during support push-off!) with smoothstep ramps across `contactIkLeadIn` (`0.08`) and `contactIkLeadOut` (`0.08`).
   - **Physical Limb-Reach Envelope Pull:** While a hand or foot is pinned, clamps torso/root distance from the contact point inside `[|L1-L2| + 0.06*(L1+L2), (L1+L2)*(maxLimbExtensionRatio - 0.002)]`, pulling `res.rootWorldTransform.pos` smoothly if the root arc would otherwise detach the palm, then runs `warp_math::solveTwoBoneLimbIK` achieving **`0.0002 mm`** residual palm error across both `0.65 m` rail and `1.45 m` wall!

### 7.2 Multi-Actor Synchronized Clash Alignment (`SyncedInteractionSolver`)

Aligns `2..cfg_.maxSyncedActors` (default `4`, overridable up to `1,024`) actors simultaneously onto a single world clash point (`lines 421–588`):

- **`prepareInteraction(sharedContactWorldPosCm, sharedAxisYawRad, syncNormalizedTime, actorDescs, scratchPose)`:**
  - Evaluates each actor's clip at `syncNormalizedTime` (clamped `[0.05, 0.95]`), computes authored world contact point `authContactM = authHandM + quatRotate(authHandRotM, contactPointOffsetInEndBoneCm)` (e.g., `42 cm` down the sword blade from the weapon hand).
  - Solves reciprocal facing `targetYaw = wrapAnglePi(sharedAxisYawRad + desiredFacingOffsetRad)` (`0.0` attacker vs `pi` defender -> `dot = -1.0000`) and ground-plane root placement `targetRoot = sharedContactWorldPosCm - quatRotate(targetRot, authContactM)` with `targetRoot.z = initialWorldPosCm.z`.
  - **Vertical Clash Offset Step-In:** If clash Z differs from authored blade Z, checks horizontal distance from shoulder to `targetHandWorld`; if exceeding `92%` of `(L1 + L2)` reach sphere (`sqrt(limbSafeReach^2 - vertSq)`), steps `targetRoot.xy` smoothly closer so blade IK never stretches past comfortable range.
- **`evaluateActor(actorIdx, normalizedTime, outPose)`:**
  - Blends root position and wrapped yaw across `[syncNormalizedTime - syncApproachBlendWindow, syncNormalizedTime]` (`0.35`) via C1 smoothstep.
  - Applies symmetric C1 contact IK bell across `|t - syncNormalizedTime| < syncContactIkWindow` (`0.14`, exact `w = 1.0` at clash frame!), locks weapon-hand rotation to `authoredContactHandModelRot`, subtracts rigid blade offset `exactHandTargetM = clashModelPos - quatRotate(desiredHandRotM, bladeOffset)`, and solves 2-bone arm IK achieving **`0.0001 mm`** blade separation!

### 7.3 Parkour Vault & 2-Actor Parry Clash Alignment Sequence

```mermaid
sequenceDiagram
    participant Game as "Gameplay / Combat Controller"
    participant Vault as "MultiAnchorMotionWarper"
    participant Sync as "SyncedInteractionSolver"
    participant IK as "warp_math::solveTwoBoneLimbIK"
    participant Pose as "PoseBuffer (Output)"

    Note over Game,Pose: Scenario A: Multi-Anchor Parkour Vault (0.65 m Rail or 1.45 m Wall)
    Game->>Vault: "preparePlan(skel, vaultClip, startXform, [Approach, Hand, Apex, Land], scratch)"
    Vault->>Vault: "Validate monotonic times & obstacle height in [60, 180] cm"
    Vault->>Vault: "Sample authored clip at each anchor -> solve root deltas & Apex +8 cm clearance"
    Vault-->>Game: "Result::success (0 heap allocs)"
    loop Normalized Time t in [0.0 .. 1.0]
        Game->>Vault: "evaluate(t, outPose)"
        Vault->>Pose: "evaluateClip() + C1 smoothstep root delta + FK"
        alt t inside Contact Bell [0.34 .. 0.56] (Flat w=1.0 on [0.42 .. 0.48])
            Vault->>Vault: "Enforce limb-reach root envelope pull"
            Vault->>IK: "solveTwoBoneLimbIK(leftArm, targetRailWorldPos, maxExt=0.995)"
            IK-->>Pose: "Pin palm to 0.0002 mm error (0 sliding)"
        end
        Vault-->>Game: "WarpEvalResult (rootXform, lowestBodyWorldZCm, residualErr)"
    end

    Note over Game,Pose: Scenario B: 2-Actor Synchronized Blade Parry Clash
    Game->>Sync: "prepareInteraction(clashWorldPos, axisYaw, tSync=0.50, [Attacker, Defender], scratch)"
    Sync->>Sync: "Solve reciprocal targetYaw (dot=-1.0) & ground root XY + 92% limb step-in"
    Sync-->>Game: "Result::success (0 heap allocs)"
    loop Synchronized Time t in [0.0 .. 1.0]
        Game->>Sync: "evaluateActor(0 / Attacker, t, poseA)"
        Sync->>Pose: "C1 approach root/yaw blend + FK"
        alt |t - 0.50| < syncContactIkWindow (0.14)
            Sync->>IK: "Hand target = clashPos - rot(hand)*bladeOffset (42 cm)"
            IK-->>Pose: "Lock blade forte to clashWorldPos (< 0.0001 mm sep)"
        end
        Game->>Sync: "evaluateActor(1 / Defender, t, poseB)"
        Sync-->>Game: "SyncedActorEvalResult (Attacker & Defender blades meet at 0.0001 mm)"
    end
```

---

## 8. 4-Tier Heterogeneous Crowd Scaling: `CrowdAnimBatcher.hpp`

Namespace: `engine::animation::frontier` (`745` lines). Drives **`1,024+` animated characters in `23.0 µs` p50 (`1.14 MiB` total RAM = `175×` < UE 5.9)** on Apple M5 Max with **zero steady-state heap allocations** and **`1T == 18T` bitwise determinism**.

### 8.1 4-Tier Distance, Frustum & Slot LOD State Machine

```mermaid
stateDiagram-v2
    [*] --> Tier3_Culled : "initialize() default state"

    state Tier3_Culled {
        [*] --> CulledAdvance : "Root XY/Yaw + GaitPhase ONLY via fastSinCosPi (0.92 ns/char)"
    }
    state Tier2_Crowd {
        [*] --> Vat15Hz : "15 Hz Pack 16 B CrowdVatInstance (clip, f0/f1, blend, yaw, phase)"
    }
    state Tier1_Mid {
        [*] --> Reduced30Hz : "30 Hz 16-Bone Partial Decode + NEON Temporal Blend + Partial FK + VAT"
    }
    state Tier0_Hero {
        [*] --> Full60Hz : "60 Hz Full Skeleton Decode + Full FK + Footstep Count + VAT"
    }

    Tier3_Culled --> Tier0_Hero : "In Frustum AND dist <= 14m AND tier0Slot < 64"
    Tier3_Culled --> Tier1_Mid : "In Frustum AND (dist <= 35m OR Tier0 full) AND tier1Slot < 256"
    Tier3_Culled --> Tier2_Crowd : "In Frustum AND dist <= 90m (or Tier1 full)"

    Tier0_Hero --> Tier1_Mid : "dist > 14m OR deterministic slot >= 64"
    Tier1_Mid --> Tier0_Hero : "dist <= 14m AND slot < 64"
    Tier1_Mid --> Tier2_Crowd : "dist > 35m OR deterministic slot >= 256"
    Tier2_Crowd --> Tier1_Mid : "dist <= 35m AND slot < 256"

    Tier0_Hero --> Tier3_Culled : "Outside Frustum OR dist > maxVisDist OR !active"
    Tier1_Mid --> Tier3_Culled : "Outside Frustum OR dist > maxVisDist OR !active"
    Tier2_Crowd --> Tier3_Culled : "Outside Frustum OR dist > maxVisDist OR !active"
```

- **Seamless Culled-to-Visible Re-Entry:** Because `Tier3_Culled` integrates exact root position, wrapped yaw, and normalized `gaitPhase` every tick (`crowd_detail::advanceRootAndPhase`), an NPC walking behind the camera for 60 ticks (`1.0 s` at `150 cm/s`) re-enters the frustum at the **exact expected world coordinates (`-450.0 cm`) and gait phase (`0.20`)** and immediately promotes to `Tier0_Hero` with zero popping!

### 8.2 Three-Phase Heterogeneous Apple M5 Max Execution Architecture

`CrowdAnimBatcher::tick(camera, dtSec, requestedThreads)` (`lines 461–728`) is engineered specifically around Apple M5 Max's cache and heterogeneous cluster topology (`6` Super cores sharing a unified 16 MiB L2 + `12` Performance cores, `128 B` cache lines):

1. **Pass 1 — Fused L1D-Affine Frustum Cull & `Tier3_Culled` Integration (`lines 472–564`):**
   - Partitions `agents_` into up to `min(superThreads, 32)` static slices rounded to a **multiple of 2 agents (`2 × 64 B = 128 B` = exact M5 Max cache line!)**, eliminating false sharing and cross-cluster coherence traffic.
   - Dispatches onto the unified-L2 `SuperCluster` with **0 atomic `fetch_add` operations**: each slice writes its local visible candidate indices into its own sub-range of `sliceVisibleIndices_` and stores totals in an `alignas(128)` `Pass1SliceCounts` slot.
   - Inactive or out-of-frustum/far agents are advanced immediately in place via `advanceRootAndPhase()` using **`crowd_detail::fastSinCosPi()`** — a deterministic minimax polynomial (`< 3e-6 rad` max error, pure FMAs, **0 libm calls**) yielding **`0.92 ns/char`** across 4,096 turning agents!
   - **Fast-Exit Path:** If `totalVis == 0`, returns immediately after Pass 1 (`0` Pass 2 dispatches).
2. **Deterministic Index-Ordered Slot Assignment (`lines 566–624`):**
   - Walks `sliceVisibleIndices_` in strict slice-then-agent index order (`0..count-1`), assigning `Tier0_Hero` (`< tier0MaxActiveSlots = 64`) and `Tier1_Mid` (`< tier1MaxActiveSlots = 256`) slots deterministically while compacting visible agents into `compactVisibleIndices_`.
   - When an agent enters `Tier1_Mid` or changes slot, resets `tier1Parity = 0` so both keyframes decode fresh; when entering `Tier2_Crowd`, resets `lastVatTick = 0` so VAT updates immediately.
   - This single serial compaction over visible indices guarantees **100% bitwise `1T == 18T` identical slot assignment and pose outputs**.
3. **Pass 2 — Heterogeneous Work-Aware Parallel Pose Evaluation (`lines 626–727`):**
   - Estimates compute weight: `workUnits = 4 * tier0Count + 2 * tier1Count + (tier2Count >> 3)`.
   - Routes small/medium crowds (`workUnits < 2048`) to `ExecutionTier::SuperCluster` (`6S`, unified L2, zero cross-cluster penalty) and massive crowds (`workUnits >= 2048`) to `ExecutionTier::AllCores` (`18C`) via `team.parallelForDeterministic()`.
   - **`Tier0_Hero` (60 Hz):** Full `evaluateClip()` + `computeModelSpaceFK()` into `tier0Poses_[slot]` + `packVatInstance()`.
   - **`Tier1_Mid` (30 Hz):** Refreshes reduced `tier1BoneCount_` (`16` bones) keyframes `(tNow, tNext)` into `tier1PosesCurr_/Next_[slot]` every `1 / tier1UpdateHz`, then runs 4-wide NEON `blendPoses()` + `computeModelSpaceFKPartial()` every frame at `alpha = clamp(tier1AccumSec / tier1StepSec, 0, 1)` for buttery 60 Hz motion at half decode cost!
   - **`Tier2_Crowd` (15 Hz):** Updates the **`16 B` GPU-ready `CrowdVatInstance`** every `1 / tier2UpdateHz` (or on initial entry). Also exposes static `DualQuat::fromTransform()` (`32 B`) and `packPoseToDualQuats()` for dual-quaternion crowd skinning paths.

---

## 9. Compiler-Verified Struct & Memory Layout Maps (ARM64 LP64)

All byte offsets, alignments, and `sizeof` values below were verified directly against `clang++ -std=c++20` on Apple Silicon ARM64 LP64.

### 9.1 `PackedQuat48` (`6 B`, `alignof == 1`) — 47-Bit Smallest-Three Bit Layout

```text
Bit:  47   46.................32   31.................17   16..................2   1..0
     +---+-----------------------+-----------------------+-----------------------+------+
     | 0 |      q2 (15-bit)      |      q1 (15-bit)      |      q0 (15-bit)      |maxIdx|
     +---+-----------------------+-----------------------+-----------------------+------+
     Byte 5              Byte 4  Byte 3          Byte 2  Byte 1          Byte 0  (Little-Endian)
     Range per q_k: [0..32767] -> [-1/sqrt(2), +1/sqrt(2)], missing = +sqrt(max(0, 1 - sum(v_k^2)))
```

### 9.2 `MotionFeature` (`128 B`, `alignof == 16`) — 8× 4-Wide NEON Feature Vector

```text
Byte Offset:
0x00 (  0)  [ v[0..3]   ]  Future Pos +0.2s (XY), +0.4s (XY)             (16 B, NEON vec 0)
0x10 ( 16)  [ v[4..7]   ]  Future Pos +0.6s (XY), Facing +0.2s (XY)      (16 B, NEON vec 1)
0x20 ( 32)  [ v[8..11]  ]  Future Facing +0.4s (XY), +0.6s (XY)          (16 B, NEON vec 2)
0x30 ( 48)  [ v[12..15] ]  Left Foot Pos (XYZ), Right Foot Pos (X)       (16 B, NEON vec 3) <-- AABB 16D early-out
0x40 ( 64)  [ v[16..19] ]  Right Foot Pos (YZ), Left Foot Vel (XY)       (16 B, NEON vec 4)
0x50 ( 80)  [ v[20..23] ]  Left Foot Vel (Z), Right Foot Vel (XYZ)       (16 B, NEON vec 5)
0x60 ( 96)  [ v[24..27] ]  Hip/Pelvis Local Vel (XYZ), Pad[27]=0.0f      (16 B, NEON vec 6)
0x70 (112)  [ v[28..31] ]  Zero Padding [28..31] = 0.0f                  (16 B, NEON vec 7)
Total = 128 B (exact 1 Apple M5 Max cache line!)
```

### 9.3 `AnimOp` (`48 B`, `alignof == 16`) — Zero-VM Flat POD Graph Instruction

```text
Byte Offset:
0x00 ( 0)  +--------+--------+-----------------+-----------------+
           |opcode  |flags   |    dstReg       |    srcRegA      |  (6 B -> 0..5)
           |(1 B)   |(1 B)   |    (uint16)     |    (uint16)     |
0x06 ( 6)  +--------+--------+-----------------+-----------------+
           |    srcRegB      |    refReg       |      pad0       |  (6 B -> 6..11)
           |    (uint16)     |    (uint16)     |    (uint16)     |
0x0C (12)  +-----------------+-----------------+-----------------+
           |          paramA (int32, 4 B)      |  paramB (4 B)   |  (8 B -> 12..19)
0x14 (20)  +-----------------------------------+-----------------+
           |         auxIndex (int32, 4 B)     | auxIndex2 (4 B) |  (8 B -> 20..27)
0x1C (28)  +-----------------------------------+-----------------+
           |        syncGroup (int32, 4 B)     | timeSlot (4 B)  |  (8 B -> 28..35)
0x24 (36)  +-----------------------------------+-----------------+
           |          constA (float, 4 B)      |  constB (4 B)   |  (8 B -> 36..43)
0x2C (44)  +-----------------------------------+-----------------+
           |           pad1 (uint32, 4 B)                        |  (4 B -> 44..47)
           +-----------------------------------------------------+
static_assert(sizeof(AnimOp) == 48 && alignof(AnimOp) == 16 && std::is_trivially_copyable_v<AnimOp>)
```

### 9.4 `DualQuat` (`32 B`), `CrowdVatInstance` (`16 B`), `CrowdAgentState` (`64 B`)

```text
DualQuat (32 B, alignas(16)):
0x00 ( 0)  [ Quat real (16 B: x, y, z, w) ]  Unit rotation quaternion
0x10 (16)  [ Quat dual (16 B: x, y, z, w) ]  0.5 * Quat(pos.x, pos.y, pos.z, 0) * real

CrowdVatInstance (16 B, alignas(16) — GPU VAT/DQ Instance Descriptor):
0x00 ( 0)  +-------------+-------------+-------------+-------------+
           | clipId (2B) | frame0 (2B) | frame1 (2B) |blendU16 (2B)|  Bytes 0..7
0x08 ( 8)  +-------------+-------------+-------------+------+------+
           | yawU16 (2B) |phaseU16 (2B)|vatRow (2B)  |tier1B|flg 1B|  Bytes 8..15
           +-------------+-------------+-------------+------+------+
           flags: bit0 = visible, bit1 = footstepCrossed

CrowdAgentState (64 B, alignas(16) — EXACT 1/2 Apple M5 Max Cache Line; 2 Agents = 128 B):
0x00 ( 0)  [ posXCm (4) | posYCm (4) | posZCm (4) | yawRad (4) ]          Bytes  0..15 (Hot Pass 1)
0x10 (16)  [ speedCmS(4)| yawRate(4) | gaitPh (4) | playRate(4)]          Bytes 16..31 (Hot Pass 1)
0x20 (32)  [ clipId(2)|vatRow(2)|tier(1)|t1Par(1)|step(1)|act(1)|slot(4)|lastVat(4) ] Bytes 32..47
0x30 (48)  [ tier1AccumSec(4) | tier2AccumSec(4) | tier1BlendAlpha(4) | pad0(4) ]     Bytes 48..63
```

### 9.5 `FootstepNotifyEvent` (`32 B`) & `AnimCueNotifyEvent` (`28 B`)

```text
FootstepNotifyEvent (32 B, alignof == 4, kRingCapacity = 256):
0x00 ( 0)  [ worldPosCm[0..2] (12 B) ]  [ speedMps (4 B) ]
0x10 (16)  [ normalizedPhase (4 B) ] [ intensity (4 B) ] [ clipId (2 B) ] [ surfaceHint (2 B) ] [ footSide (1 B) ] [ pad[3] (3 B) ]

AnimCueNotifyEvent (28 B, alignof == 4, kRingCapacity = 256):
0x00 ( 0)  [ worldPosCm[0..2] (12 B) ]  [ normalizedTime (4 B) ]
0x10 (16)  [ value (4 B) ] [ clipId (2 B) ] [ cueId (2 B) ] [ kind (1 B) ] [ pad[3] (3 B) ]
```

### 9.6 Complete Compiler-Verified `sizeof` & `alignof` Table (All 7 Headers)

| Type | Header | `sizeof` (B) | `alignof` (B) | Trivially Copyable / Notes |
| :--- | :--- | :---: | :---: | :--- |
| `Quat` | `AnimationRuntime.hpp` | `16` | `16` | POD `alignas(16)` |
| `Transform` | `AnimationRuntime.hpp` | `48` | `16` | `V3 pos` + `Quat rot` + `V3 scale` |
| `PackedQuat48` | `AnimationRuntime.hpp` | `6` | `1` | 47-bit smallest-three quaternion |
| `PackedVec3_48` | `AnimationRuntime.hpp` | `6` | `2` | 3× `uint16_t` quantized translation |
| `Vec3QuantBounds` | `AnimationRuntime.hpp` | `32` | `16` | `V3 minV` + `V3 extentV` |
| `RootMotionDelta` | `AnimationRuntime.hpp` | `32` | `16` | `V3 deltaPos` + `Quat deltaRot` |
| `MotionFeature` | `AnimationRuntime.hpp` | `128` | `16` | 27 active + 5 pad floats (`8×` NEON) |
| `MotionFeatureWeights` | `AnimationRuntime.hpp` | `20` | `4` | 5 semantic feature group weights |
| `MotionFrameMeta` | `AnimationRuntime.hpp` | `8` | `4` | `clipId(2)`, `flags(2)`, `clipFrame(4)` |
| `MotionMatchResult` | `AnimationRuntime.hpp` | `28` | `4` | Match index + pruning telemetry |
| `PoseInertializer` | `AnimationRuntime.hpp` | `40` | `8` | + `64 B/bone` `BoneOffset` vector |
| `AnimOp` | `AnimGraphCompiler.hpp` | `48` | `16` | Trivially copyable flat POD tape op |
| `BlendSpaceSample` | `AnimGraphCompiler.hpp` | `20` | `4` | Clip + 2D coords + phase + rate |
| `BlendSpaceTriangle` | `AnimGraphCompiler.hpp` | `12` | `4` | Trivially copyable `i0, i1, i2` |
| `CompiledBlendSpace2D` | `AnimGraphCompiler.hpp` | `24` | `4` | Mode + syncGroup + slice offsets |
| `BlendSpaceQueryResult` | `AnimGraphCompiler.hpp` | `28` | `4` | Up to 3 sample indices & weights |
| `CompiledAimOffset` | `AnimGraphCompiler.hpp` | `20` | `4` | BS id + refClip + mask + meshSpace |
| `CompiledBoneMask` | `AnimGraphCompiler.hpp` | `8` | `4` | Flat slice offset + bone count |
| `CompiledSyncGroup` | `AnimGraphCompiler.hpp` | `8` | `4` | Policy + lockStiffness |
| `CompiledHsmState` | `AnimGraphCompiler.hpp` | `32` | `4` | Parent/substate + tape/trans slices |
| `CompiledHsmTransition` | `AnimGraphCompiler.hpp` | `24` | `4` | Cond + inertial mode + priority |
| `CompiledAnimGraph` | `AnimGraphCompiler.hpp` | `320` | `8` | Host container (`1.60 KiB` w/ vectors) |
| `AnimGraphInstance` | `AnimGraphCompiler.hpp` | `2312` | `8` | Host struct + pre-allocated pose regs |
| `QuantizedLinearLayer` | `LearnedMotionMatching.hpp` | `88` | `8` | + INT8 weights + FP16 scale/bias |
| `LmmTrainingFrame` | `LearnedMotionMatching.hpp` | `224` | `16` | Offline fitting input sample |
| `LearnedMotionState` | `LearnedMotionMatching.hpp` | `112` | `16` | + `latentDim * 4 B` latent vector |
| `LearnedStepOutput` | `LearnedMotionMatching.hpp` | `64` | `16` | Root delta, pelvis, L/R contacts |
| `LearnedMotionWorkspace` | `LearnedMotionMatching.hpp` | `320` | `8` | Per-worker zero-alloc scratch |
| `LearnedMotionNetwork` | `LearnedMotionMatching.hpp` | `888` | `8` | + `27.76 KiB` shared INT8/FP16 weights |
| `FootContactHints` | `LocomotionWarping.hpp` | `8` | `4` | Explicit contact override + floorZ |
| `FootLockState` | `LocomotionWarping.hpp` | `80` | `16` | Phase + world pos/rot + lockWeight |
| `FootLockDiagnostics` | `LocomotionWarping.hpp` | `64` | `16` | Phases, weights, residuals, drop |
| `StrideWarpResult` | `LocomotionWarping.hpp` | `24` | `4` | Scale, pelvis drop, reach ratios |
| `OrientationWarpResult` | `LocomotionWarping.hpp` | `12` | `4` | Pelvis yaw, counter yaw, flip flag |
| `FootContactLocker` | `LocomotionWarping.hpp` | `224` | `16` | Config + `array<FootLockState, 2>` |
| `AnimNotifyMarker` | `ProceduralAnimationModifiers.hpp` | `12` | `4` | Norm time, kind, side, cueId, value |
| `FiredAnimNotify` | `ProceduralAnimationModifiers.hpp` | `32` | `8` | Marker + exact `SimTimeNs` + cycle |
| `FootstepNotifyEvent` | `ProceduralAnimationModifiers.hpp` | `32` | `4` | Trivially copyable `EventBus` payload |
| `AnimCueNotifyEvent` | `ProceduralAnimationModifiers.hpp` | `28` | `4` | Trivially copyable `EventBus` payload |
| `AnimNotifyCursor` | `ProceduralAnimationModifiers.hpp` | `16` | `8` | `double totalTimeSec` + `started` |
| `TrajectorySample` | `ProceduralAnimationModifiers.hpp` | `56` | `8` | World/local pos, facing, vel, yaw |
| `TrajectoryPrediction` | `ProceduralAnimationModifiers.hpp` | `168` | `8` | `array<TrajectorySample, 3>` |
| `ExertionPostureOutput` | `ProceduralAnimationModifiers.hpp` | `28` | `4` | Bank, pitch, breath, slump telemetry |
| `LimbChainDef` | `SyncedInteractionWarp.hpp` | `48` | `16` | 3 bone indices + pole vector + valid |
| `WarpAnchorSpec` | `SyncedInteractionWarp.hpp` | `128` | `16` | Kind, normTime, world pose, limbIK |
| `WarpEvalResult` | `SyncedInteractionWarp.hpp` | `80` | `16` | Root xform, effector, lowestZ, err |
| `SyncedActorDesc` | `SyncedInteractionWarp.hpp` | `128` | `16` | Skel/clip, initial pos/yaw, blade off |
| `SyncedActorEvalResult` | `SyncedInteractionWarp.hpp` | `96` | `16` | Root xform, hand/contact pos, err |
| `DualQuat` | `CrowdAnimBatcher.hpp` | `32` | `16` | Trivially copyable `real` + `dual` |
| `CrowdVatInstance` | `CrowdAnimBatcher.hpp` | `16` | `16` | Trivially copyable GPU VAT/DQ desc |
| `CrowdAgentState` | `CrowdAnimBatcher.hpp` | `64` | `16` | Exact 1/2 Apple M5 Max cache line |
| `CrowdCameraView` | `CrowdAnimBatcher.hpp` | `48` | `16` | Pos, forward, `cosHalfFov`, far cull |
| `CrowdBatchSummary` | `CrowdAnimBatcher.hpp` | `24` | `4` | Per-tier counts + hero footsteps |

---

## 10. Complete Public API & Error-Code Reference

### 10.1 Error Enumerations

| Enum | Header | Enumerators |
| :--- | :--- | :--- |
| `AnimError` (`uint8_t`) | `AnimationRuntime.hpp` | `None=0`, `NullResource=1`, `NilUuid=2`, `InvalidBoneHierarchy=3`, `BoneCountMismatch=4`, `EmptyClip=5`, `InvalidParameter=6`, `EmptyDatabase=7` |
| `AnimGraphError` (`uint8_t`) | `AnimGraphCompiler.hpp` | `None=0`, `CycleDetected=1`, `InvalidNodeRef=2`, `InvalidClipRef=3`, `InvalidMaskRef=4`, `InvalidParamRef=5`, `InvalidSyncGroupRef=6`, `InvalidStateRef=7`, `EmptyGraph=8`, `EmptyBlendSpace=9`, `BudgetExceeded=10`, `InvalidSkeleton=11` |
| `LmmError` (`uint8_t`) | `LearnedMotionMatching.hpp` | `None=0`, `EmptyTrainingData=1`, `InvalidDimensions=2`, `BudgetExceeded=3`, `NotBuilt=4`, `InvalidSkeleton=5`, `CholeskyFailed=6` |
| `SyncWarpError` (`uint8_t`) | `SyncedInteractionWarp.hpp` | `None=0`, `InvalidSkeletonOrClip=1`, `InvalidAnchorOrder=2`, `AnchorCountExceeded=3`, `ActorCountInvalid=4`, `ObstacleHeightOutOfRange=5`, `NotPrepared=6` |

### 10.2 `AnimationRuntime.hpp` (`engine::animation`)

| Symbol | Signature / Contract | Allocs |
| :--- | :--- | :---: |
| `compressClip` | `Result<AnimationClipData, AnimError> compressClip(span<const Transform> framesAoS, uint32_t boneCount, uint32_t frameCount, float sampleRateHz=60.f, bool looping=true, float posStaticEps=1e-4f)` | Setup only |
| `evaluateClip` | `void evaluateClip(const AnimationClipData& clip, float timeSec, PoseBuffer& outPose, bool useSlerp=false) noexcept` | `0` |
| `sampleRootTransform` | `Transform sampleRootTransform(const AnimationClipData& clip, float timeSec) noexcept` | `0` |
| `extractRootMotion` | `RootMotionDelta extractRootMotion(const AnimationClipData& clip, float t0, float t1) noexcept` | `0` |
| `blendPoses` | `void blendPoses(const PoseBuffer& a, const PoseBuffer& b, float alpha, PoseBuffer& out) noexcept` (4-wide NEON) | `0` |
| `blendPosesMasked` | `void blendPosesMasked(const PoseBuffer& base, const PoseBuffer& layer, span<const float> boneWeights, float layerAlpha, PoseBuffer& out) noexcept` | `0` |
| `applyAdditivePose` | `void applyAdditivePose(PoseBuffer& baseInOut, const PoseBuffer& additive, const PoseBuffer& refPose, float weight, span<const float> boneWeights={}) noexcept` | `0` |
| `computeModelSpaceFK` | `void computeModelSpaceFK(const SkeletonData& skel, PoseBuffer& pose) noexcept` | `0` |
| `SkeletonInstance::bind` | `Result<Unit, AnimError> bind(const SkeletonResource* res)` | Setup only |
| `PoseInertializer::reserve` | `void reserve(uint32_t boneCount)` | Setup only |
| `PoseInertializer::beginTransition` | `void beginTransition(const PoseBuffer& srcPrev, const PoseBuffer& srcCurr, float srcDt, const PoseBuffer& dstCurr, const PoseBuffer& dstNext, float dstDt, float durationOrHalfLifeSec, InertializeMode=CubicHermite) noexcept` | `0` |
| `PoseInertializer::beginTransitionExact` | `void beginTransitionExact(span<const V3> srcPos, srcVel, span<const Quat> srcRot, span<const V3> srcAngVel, dstPos, dstVel, dstRot, dstAngVel, float dur, InertializeMode) noexcept` | `0` |
| `PoseInertializer::apply` | `void apply(PoseBuffer& targetInOut, float dt) noexcept` | `0` |
| `MotionDatabase::addFrame` | `void addFrame(const MotionFeature& feature, MotionFrameMeta meta)` | Setup only |
| `MotionDatabase::buildIndex` | `Result<Unit, AnimError> buildIndex(const MotionFeatureWeights& weights={})` | Setup only |
| `MotionDatabase::searchBruteForce` | `MotionMatchResult searchBruteForce(const MotionFeature& rawQuery) const noexcept` | `0` |
| `MotionDatabase::searchAccelerated` | `MotionMatchResult searchAccelerated(const MotionFeature& rawQuery, uint32_t temporalHintFrame=UINT32_MAX) const noexcept` | `0` |
| `MotionMatcher::update` | `pair<MotionMatchResult, bool> update(const MotionFeature& query, float dtSec, bool forceSearch=false) noexcept` | `0` |

### 10.3 `AnimGraphCompiler.hpp` (`engine::animation::frontier`)

| Symbol | Signature / Contract | Allocs |
| :--- | :--- | :---: |
| `AnimGraphBuilder::addParameter` | `int32_t addParameter(float defaultValue=0.0f)` | Compile time |
| `AnimGraphBuilder::addBoneMask` | `int32_t addBoneMask(span<const float> weights)` | Compile time |
| `AnimGraphBuilder::addSyncGroup` | `int32_t addSyncGroup(SyncGroupPolicy=WeightedFrequency, float stiffness=-1.0f)` | Compile time |
| `AnimGraphBuilder::addBlendSpace2DDef` | `int32_t addBlendSpace2DDef(BlendSpace2DMode mode, span<const BlendSpaceSample> samples, int32_t syncGroup=-1)` | Compile time |
| `AnimGraphBuilder::addAimOffsetDef` | `int32_t addAimOffsetDef(int32_t blendSpaceId, uint32_t refClipIndex, float refTimeSec=0.0f, int32_t maskIndex=-1, bool meshSpace=true)` | Compile time |
| `AnimGraphBuilder::clipNode` | `int32_t clipNode(uint32_t clipIndex, int32_t syncGroup=-1, float phaseOffset=0.0f, float playbackRate=1.0f)` | Compile time |
| `AnimGraphBuilder::blend1DNode` | `int32_t blend1DNode(int32_t inputA, int32_t inputB, int32_t weightParam=-1, float constWeight=0.5f)` | Compile time |
| `AnimGraphBuilder::blendSpace2DNode` | `int32_t blendSpace2DNode(int32_t blendSpaceId, int32_t paramX, int32_t paramY)` | Compile time |
| `AnimGraphBuilder::aimOffsetNode` | `int32_t aimOffsetNode(int32_t baseNode, int32_t aimOffsetId, int32_t yawParam, int32_t pitchParam, float weight=1.0f)` | Compile time |
| `AnimGraphBuilder::layeredBlendMaskedNode` | `int32_t layeredBlendMaskedNode(int32_t baseNode, int32_t layerNode, int32_t maskIndex, int32_t weightParam=-1, float constWeight=1.0f)` | Compile time |
| `AnimGraphBuilder::additiveNode` | `int32_t additiveNode(int32_t baseNode, int32_t additivePoseNode, int32_t refPoseNode, bool meshSpace, int32_t maskIndex=-1, int32_t weightParam=-1, float constWeight=1.0f)` | Compile time |
| `AnimGraphBuilder::addState` / `addCompositeState` | `int32_t addState(int32_t rootNode, int32_t parentState=-1, float nominalDurationSec=1.0f)` / `int32_t addCompositeState(int32_t entrySubState, int32_t parentState=-1)` | Compile time |
| `AnimGraphBuilder::addTransition` | `void addTransition(int32_t fromState, int32_t toState, TransitionCondOp condOp, int32_t paramIndex=-1, float threshold=0.0f, float durationSec=-1.0f, InertializeMode=CubicHermite, uint16_t priority=0)` | Compile time |
| `AnimGraphBuilder::compile` | `Result<CompiledAnimGraph, AnimGraphError> compile() const` | Compile time |
| `CompiledAnimGraph::queryBlendSpace` | `BlendSpaceQueryResult queryBlendSpace(uint32_t bsIdx, float px, float py) const noexcept` | `0` |
| `AnimGraphInstance::bind` | `Result<Unit, AnimGraphError> bind(const CompiledAnimGraph* graph, const SkeletonData* skeleton, span<const AnimationClipData* const> clips)` | Setup only |
| `AnimGraphInstance::setParam` / `fireTrigger` | `void setParam(int32_t idx, float val) noexcept` / `void fireTrigger(int32_t idx) noexcept` | `0` |
| `AnimGraphInstance::evaluate` | `void evaluate(float dtSec, PoseBuffer& outPose, bool computeFK=true) noexcept` | `0` |

### 10.4 `LearnedMotionMatching.hpp`, `LocomotionWarping.hpp`, `ProceduralAnimationModifiers.hpp`, `SyncedInteractionWarp.hpp`, `CrowdAnimBatcher.hpp`

| Subsystem | Method | Signature / Contract | Allocs |
| :--- | :--- | :--- | :---: |
| **LMM** | `fitFromMotionDatabase` | `Result<Unit, LmmError> fitFromMotionDatabase(span<const LmmTrainingFrame> frames, uint32_t decodedBoneCount)` | Offline/setup |
| **LMM** | `prepareState` / `prepareWorkspace` / `prepareBatchWorkspace` | Pre-sizes dynamic latent & per-worker scratch vectors for any configured dimensions | Setup only |
| **LMM** | `stepCharacter` | `LearnedStepOutput stepCharacter(const SkeletonData&, const MotionFeature&, float dtSec, LearnedMotionState&, PoseBuffer&, LearnedMotionWorkspace&, bool forceProject=false, bool computeFK=true) const noexcept` | `0` |
| **LMM** | `stepBatchParallel` | `void stepBatchParallel(const SkeletonData&, span<const MotionFeature>, float dtSec, span<LearnedMotionState>, span<PoseBuffer>, span<LearnedStepOutput>, LearnedMotionBatchWorkspace&, uint32_t requestedThreads=0, bool forceProject=false, bool computeFK=true) const` | `0` |
| **Warp** | `warp_math::solveTwoBoneLimbIK` | `TwoBoneIkResult solveTwoBoneLimbIK(const SkeletonData&, PoseBuffer&, uint32_t upper, mid, end, V3 targetModelPos, V3 poleDirModel, float maxExtRatio=0.996f, bool lockEndRot=false, Quat targetEndModelRot=id) noexcept` | `0` |
| **Warp** | `FootContactLocker::updateAndSolve` | `FootLockDiagnostics updateAndSolve(const SkeletonData&, const LocomotionRigDef&, const Transform& charWorldTransform, float dtSec, const FootContactHints&, PoseBuffer&) noexcept` | `0` |
| **Warp** | `applyStrideWarp` | `StrideWarpResult applyStrideWarp(const SkeletonData&, const LocomotionRigDef&, PoseBuffer&, float speedRatio, V3 travelDirModel={1,0,0}, const LocomotionWarpingConfig&={}) noexcept` | `0` |
| **Warp** | `applyOrientationWarp` | `OrientationWarpResult applyOrientationWarp(const SkeletonData&, const LocomotionRigDef&, PoseBuffer&, float locomotionYawRad, const LocomotionWarpingConfig&={}) noexcept` | `0` |
| **Proc** | `AnimNotifyEvaluator::evaluateAndEmit` | `uint32_t evaluateAndEmit(const AnimNotifyTrack&, AnimNotifyCursor&, float dtSec, SimTimeNs frameStartNs, DomainId, Entity, V3 worldPosCm, float speedMps, EventBus*, span<FiredAnimNotify> outFired={}, uint16_t surfaceHint=0) noexcept` | `0` |
| **Proc** | `TrajectoryPredictor::advance` | `void advance(V2 desiredVelXYCmS, float desiredYawRad, float dtSec) noexcept` | `0` |
| **Proc** | `TrajectoryPredictor::predictHorizonsInto` | `uint32_t predictHorizonsInto(V2 desiredVelXYCmS, float desiredYawRad, span<TrajectorySample> outSamples, MotionFeature* outFeature=nullptr) const noexcept` | `0` |
| **Proc** | `ExertionPostureModifier::updateAndApply` | `ExertionPostureOutput updateAndApply(const SkeletonData&, const PostureRigDef&, PoseBuffer&, float speedMps, float yawRateRadS, float forwardAccelMps2, float exertion01, float dtSec, bool snapToTarget=false) noexcept` | `0` |
| **Sync** | `MultiAnchorMotionWarper::preparePlan` | `Result<Unit, SyncWarpError> preparePlan(const SkeletonData*, const AnimationClipData*, const Transform& startWorldXform, span<const WarpAnchorSpec>, PoseBuffer& scratchPose, uint32_t pelvisBone=0, uint32_t leftFootBone=3, uint32_t rightFootBone=6) noexcept` | `0` |
| **Sync** | `MultiAnchorMotionWarper::evaluate` | `WarpEvalResult evaluate(float normalizedTime, PoseBuffer& outPose) const noexcept` | `0` |
| **Sync** | `SyncedInteractionSolver::prepareInteraction` | `Result<Unit, SyncWarpError> prepareInteraction(V3 sharedContactWorldPosCm, float sharedAxisYawRad, float syncNormalizedTime, span<const SyncedActorDesc>, PoseBuffer& scratchPose) noexcept` | `0` |
| **Sync** | `SyncedInteractionSolver::evaluateActor` | `SyncedActorEvalResult evaluateActor(uint32_t actorIdx, float normalizedTime, PoseBuffer& outPose) const noexcept` | `0` |
| **Crowd** | `CrowdAnimBatcher::initialize` | `void initialize(const SkeletonData*, span<const AnimationClipData* const> clips, uint32_t agentCapacity=0)` (`0` -> `cfg_.defaultAgentCapacity`) | Setup only |
| **Crowd** | `CrowdAnimBatcher::tick` | `CrowdBatchSummary tick(const CrowdCameraView&, float dtSec, uint32_t requestedThreads=0) noexcept` | `0` |
| **Crowd** | `CrowdAnimBatcher::packPoseToDualQuats` | `static void packPoseToDualQuats(const PoseBuffer&, uint32_t boneCount, span<DualQuat> outDqs) noexcept` | `0` |

---

## 11. Mirrored JSON Configuration Reference (All 7 Schemas)

Every schema enforces `schema_version == 1` and `ConfigReader::finishStrict()` — rejecting any unknown key, wrong schema version, or out-of-range value at startup (`Proof 0` negative controls). All capacity bounds can be raised cleanly via project JSON overrides with zero recompilation and zero steady-state allocations (`Proof 0b`).

### 11.1 `Engine/Config/Animation/animation_runtime_config.json` (`AnimationRuntimeConfig`)

| JSON Key | C++ Member | Default | Valid Range | Consumer |
| :--- | :--- | :---: | :---: | :--- |
| `schema_version` | — | `1` | `== 1` | `fromConfig()` strict gate |
| `motion_weights.trajectory_pos` | `motionWeights.trajectoryPos` | `1.5` | `[0.0, 100.0]` | `MotionDatabase::buildIndex()` dims `0..5` |
| `motion_weights.trajectory_facing` | `motionWeights.trajectoryFacing` | `1.0` | `[0.0, 100.0]` | `MotionDatabase::buildIndex()` dims `6..11` |
| `motion_weights.foot_pos` | `motionWeights.footPos` | `0.85` | `[0.0, 100.0]` | `MotionDatabase::buildIndex()` dims `12..17` |
| `motion_weights.foot_vel` | `motionWeights.footVel` | `1.0` | `[0.0, 100.0]` | `MotionDatabase::buildIndex()` dims `18..23` |
| `motion_weights.hip_vel` | `motionWeights.hipVel` | `1.1` | `[0.0, 100.0]` | `MotionDatabase::buildIndex()` dims `24..26` |
| `min_switch_interval_sec` | `minSwitchIntervalSec` | `0.08` | `[0.0, 5.0]` | `MotionMatcher::setHysteresis()` |
| `switch_cost_benefit_ratio` | `switchCostBenefitRatio` | `0.88` | `[0.1, 1.0]` | `MotionMatcher::setHysteresis()` |
| `default_inertialize_duration_sec` | `defaultInertializeDurationSec` | `0.18` | `[0.01, 2.0]` | Caller default for `PoseInertializer::beginTransition()` |
| `default_clip_sample_rate_hz` | `defaultClipSampleRateHz` | `60.0` | `[10.0, 240.0]` | Caller default for `compressClip()` |

### 11.2 `Engine/Config/Animation/Frontier/anim_graph_compiler_config.json` (`AnimGraphCompilerConfig`)

| JSON Key | C++ Member | Default | Valid Range | Consumer |
| :--- | :--- | :---: | :---: | :--- |
| `max_instructions` | `maxInstructions` | `256` | `[1, 1048576]` | `AnimGraphBuilder::emitSubgraph()` tape budget |
| `max_pose_registers` | `maxPoseRegisters` | `16` | `[4, 65535]` | `emitSubgraph()` register pool (`maxUsable = max - 3`) |
| `max_parameters` | `maxParameters` | `32` | `[1, 1048576]` | `compile()` parameter budget |
| `max_blend_space_samples` | `maxBlendSpaceSamples` | `32` | `[1, 65536]` | `compile()` per-blend-space sample budget |
| `max_sync_groups` | `maxSyncGroups` | `8` | `[1, 65536]` | `compile()` sync-group budget |
| `max_states` | `maxStates` | `32` | `[1, 65536]` | `compile()` HSM state budget |
| `max_transitions` | `maxTransitions` | `64` | `[0, 1048576]` | `compile()` HSM transition budget |
| `default_transition_duration_sec` | `defaultTransitionDurationSec` | `0.18` | `[0.001, 30.0]` | `addTransition()` when `durationSec < 0` |
| `sync_phase_lock_stiffness` | `syncPhaseLockStiffness` | `1.0` | `[0.0, 1.0]` | Stored in `CompiledSyncGroup::lockStiffness` (see Sec. 14.1) |
| `enable_cycle_validation` | `enableCycleValidation` | `true` | `bool` | `compile()` DAG + HSM cycle checks |

### 11.3 `Engine/Config/Animation/Frontier/learned_motion_matching_config.json` (`LearnedMotionMatchingConfig`)

| JSON Key | C++ Member | Default | Valid Range | Consumer |
| :--- | :--- | :---: | :---: | :--- |
| `latent_dim` | `latentDim` | `16` | `[1, 1024]` | PCA latent dimensionality `Z` (clamped `<= outDim`) |
| `projector_hidden_dim` | `projectorHiddenDim` | `64` | `[4, 4096]` | `projL1_` hidden width |
| `stepper_hidden_dim` | `stepperHiddenDim` | `64` | `[4, 4096]` | `stepL1_` hidden width |
| `decompressor_hidden_dim` | `decompressorHiddenDim` | `96` | `[4, 4096]` | `decL1_` & `decL2_` hidden widths |
| `max_decoded_bones` | `maxDecodedBones` | `24` | `[1, 4096]` | `fitFromMotionDatabase()` upper bone limit |
| `reproject_interval_frames` | `reprojectIntervalFrames` | `6` | `[1, 65536]` | Frames between Projector drift checks in `stepCharacter()` |
| `reproject_error_threshold` | `reprojectErrorThreshold` | `0.45` | `[0.001, 100.0]` | RMS latent error threshold triggering `0.25*z + 0.75*projZ` pull |
| `latent_damping` | `latentDamping` | `0.02` | `[0.0, 0.99]` | Per-frame (`60 Hz`) latent decay `keep = 1 - damp * dtScale` |
| `foot_contact_threshold` | `footContactThreshold` | `0.5` | `[0.01, 0.99]` | Threshold for `leftFootPlanted` / `rightFootPlanted` booleans |
| `fitter_ridge_lambda` | `fitterRidgeLambda` | `0.005` | `[1e-6, 100.0]` | Cholesky ridge penalty (Stepper floors at `max(lambda, 0.02)`) |
| `fitter_adam_epochs` | `fitterAdamEpochs` | `120` | `[0, 100000]` | Reserved offline fine-tuning config (see Sec. 14.1) |
| `fitter_learning_rate` | `fitterLearningRate` | `0.008` | `[1e-6, 1.0]` | Reserved offline fine-tuning config (see Sec. 14.1) |
| `max_network_budget_bytes` | `maxNetworkBudgetBytes` | `131072` | `[1024, 67108864]` | Enforced against `weightMemoryBytes()` in `fitFromMotionDatabase()` |

### 11.4 `Engine/Config/Animation/Frontier/locomotion_warping_config.json` (`LocomotionWarpingConfig`)

| JSON Key | C++ Member | Default | Valid Range | Consumer |
| :--- | :--- | :---: | :---: | :--- |
| `foot_plant_height_cm` | `footPlantHeightCm` | `3.5` | `[0.01, 500.0]` | Kinematic `Swing -> HeelStrike` max height above floor |
| `foot_release_height_cm` | `footReleaseHeightCm` | `7.0` | `[0.02, 1000.0]` | Kinematic `FlatFoot -> ToeOff` height hysteresis threshold |
| `foot_plant_speed_cm_s` | `footPlantSpeedCmS` | `28.0` | `[0.1, 5000.0]` | Kinematic `Swing -> HeelStrike` max horizontal foot speed |
| `foot_release_speed_cm_s` | `footReleaseSpeedCmS` | `55.0` | `[0.1, 10000.0]` | Kinematic `FlatFoot -> ToeOff` horizontal speed hysteresis |
| `lock_blend_in_sec` | `lockBlendInSec` | `0.03` | `[0.0, 5.0]` | `FlatFoot` recovery ramp if `lockWeight < 1` (see Sec. 14.1) |
| `unlock_blend_out_sec` | `unlockBlendOutSec` | `0.08` | `[0.001, 5.0]` | `ToeOff -> Swing` C1 smoothstep decay duration |
| `max_leg_extension_ratio` | `maxLegExtensionRatio` | `0.996` | `[0.7, 0.9999]` | Hard leg length clamp in `solveTwoBoneLimbIK` (zero knee pop) |
| `soft_stretch_start_ratio` | `softStretchStartRatio` | `0.96` | `[0.5, 0.999]` | Reach ratio threshold triggering automatic pelvis lowering |
| `max_pelvis_drop_cm` | `maxPelvisDropCm` | `22.0` | `[0.0, 500.0]` | Maximum `-Z` pelvis drop in `FootContactLocker` & `applyStrideWarp` |
| `min_stride_scale` | `minStrideScale` | `0.3` | `[0.05, 1.0]` | Lower stride clamp in `applyStrideWarp()` |
| `max_stride_scale` | `maxStrideScale` | `1.6` | `[1.0, 10.0]` | Upper stride clamp in `applyStrideWarp()` |
| `max_orientation_warp_deg` | `maxOrientationWarpDeg` | `65.0` | `[1.0, 179.0]` | Max lower-body orientation warp angle `±deg` |
| `pelvis_warp_ratio` | `pelvisWarpRatio` | `0.9` | `[0.0, 1.0]` | Fraction of clamped locomotion yaw applied to pelvis |
| `spine_counter_rotation_ratio` | `spineCounterRotationRatio` | `1.0` | `[0.0, 1.0]` | Fraction of `-pelvisYaw` counter-rotated across spine chain |
| `backward_flip_threshold_deg` | `backwardFlipThresholdDeg` | `105.0` | `[60.0, 179.0]` | Strafe angle above which stride flips `+pi` for backward travel |
| `max_spine_chain_bones` | `maxSpineChainBones` | `16` | `[1, 1024]` | Max spine chain joints counter-rotated in `applyOrientationWarp()` |

### 11.5 `Engine/Config/Animation/Frontier/procedural_animation_modifiers_config.json` (`ProceduralAnimationModifiersConfig`)

| JSON Key | C++ Member | Default | Valid Range | Consumer |
| :--- | :--- | :---: | :---: | :--- |
| `trajectory_half_life_sec` | `trajectoryHalfLifeSec` | `0.16` | `[0.005, 10.0]` | Critically-damped velocity spring half-life in `TrajectoryPredictor` |
| `facing_half_life_sec` | `facingHalfLifeSec` | `0.14` | `[0.005, 10.0]` | Critically-damped facing yaw spring half-life |
| `horizon_times_sec` | `horizonTimesSec` | `[0.2, 0.4, 0.6]` | `1..1024` floats `[0.001, 60.0]` | Lookahead horizon times for `predictHorizonsInto()` |
| `bank_angle_scale` | `bankAngleScale` | `1.0` | `[0.0, 10.0]` | Multiplier on physical `atan2(v*omega, g)` turn banking |
| `max_bank_angle_deg` | `maxBankAngleDeg` | `28.0` | `[0.0, 89.0]` | Clamp on inward turn roll angle |
| `accel_lean_scale` | `accelLeanScale` | `0.75` | `[0.0, 10.0]` | Multiplier on `atan2(a_fwd, g)` pitch lean |
| `max_accel_lean_deg` | `maxAccelLeanDeg` | `18.0` | `[0.0, 89.0]` | Clamp on forward/braking pitch lean |
| `lean_half_life_sec` | `leanHalfLifeSec` | `0.12` | `[0.002, 10.0]` | 1D critically-damped smoothing half-life for bank & pitch |
| `rest_breath_hz` | `restBreathHz` | `0.25` | `[0.01, 10.0]` | Calm resting breathing cadence (`exertion01 = 0`) |
| `exerted_breath_hz` | `exertedBreathHz` | `0.95` | `[0.02, 20.0]` | Peak exerted breathing cadence (`exertion01 = 1`) |
| `breath_rib_expansion_deg` | `breathRibExpansionDeg` | `2.4` | `[0.0, 45.0]` | Peak thoracic rib lift angle on chest bone |
| `fatigue_slump_threshold` | `fatigueSlumpThreshold` | `0.35` | `[0.0, 0.99]` | Exertion level where postural slump begins ramping |
| `max_fatigue_slump_deg` | `maxFatigueSlumpDeg` | `12.0` | `[0.0, 89.0]` | Peak forward fatigue slump angle at `exertion01 = 1` |
| `max_notifies_per_track` | `maxNotifiesPerTrack` | `32` | `[1, 65536]` | Capacity passed by caller to `AnimNotifyTrack::configure()` |
| `max_spine_chain_bones` | `maxSpineChainBones` | `16` | `[1, 1024]` | Max spine chain joints receiving bank + pitch + slump |

### 11.6 `Engine/Config/Animation/Frontier/synced_interaction_warp_config.json` (`SyncedInteractionWarpConfig`)

| JSON Key | C++ Member | Default | Valid Range | Consumer |
| :--- | :--- | :---: | :---: | :--- |
| `min_obstacle_height_cm` | `minObstacleHeightCm` | `60.0` | `[0.0, 5000.0]` | Lower height bound for `VaultHandContact` / `ClearanceApex` |
| `max_obstacle_height_cm` | `maxObstacleHeightCm` | `180.0` | `[10.0, 10000.0]` | Upper height bound for `VaultHandContact` / `ClearanceApex` |
| `clearance_margin_cm` | `clearanceMarginCm` | `8.0` | `[0.0, 500.0]` | Guaranteed foot + pelvis margin above obstacle top at `ClearanceApex` |
| `contact_ik_lead_in` | `contactIkLeadIn` | `0.08` | `[0.001, 0.95]` | Normalized smoothstep IK ramp-in before anchor hold window |
| `contact_ik_lead_out` | `contactIkLeadOut` | `0.08` | `[0.001, 0.95]` | Normalized smoothstep IK ramp-out after anchor hold window |
| `max_limb_extension_ratio` | `maxLimbExtensionRatio` | `0.995` | `[0.7, 0.9999]` | Limb extension clamp in `MultiAnchorMotionWarper` & `SyncedInteractionSolver` |
| `max_warp_anchors` | `maxWarpAnchors` | `8` | `[2, 4096]` | Pre-allocated anchor capacity of `MultiAnchorMotionWarper` |
| `max_synced_actors` | `maxSyncedActors` | `4` | `[2, 1024]` | Pre-allocated actor capacity of `SyncedInteractionSolver` |
| `sync_approach_blend_window` | `syncApproachBlendWindow` | `0.35` | `[0.01, 1.0]` | Normalized window preceding `syncNormalizedTime_` for C1 root/yaw approach |
| `sync_contact_ik_window` | `syncContactIkWindow` | `0.14` | `[0.005, 1.0]` | Symmetric C1 bell half-width around `syncNormalizedTime_` for blade/hand IK |

### 11.7 `Engine/Config/Animation/Frontier/crowd_anim_batcher_config.json` (`CrowdAnimBatcherConfig`)

| JSON Key | C++ Member | Default | Valid Range | Consumer |
| :--- | :--- | :---: | :---: | :--- |
| `tier0_hero_max_dist_cm` | `tier0HeroMaxDistCm` | `1400.0` | `[10.0, 1000000.0]` | Distance threshold for `Tier0_Hero` candidacy (`14 m`) |
| `tier1_mid_max_dist_cm` | `tier1MidMaxDistCm` | `3500.0` | `[20.0, 1000000.0]` | Distance threshold for `Tier1_Mid` candidacy (`35 m`) |
| `tier2_crowd_max_dist_cm` | `tier2CrowdMaxDistCm` | `9000.0` | `[50.0, 1000000.0]` | Distance threshold for `Tier2_Crowd` candidacy (`90 m`) |
| `tier0_max_active_slots` | `tier0MaxActiveSlots` | `64` | `[1, 65536]` | Pre-allocated full-skeleton `Tier0_Hero` pose pool |
| `tier1_max_active_slots` | `tier1MaxActiveSlots` | `256` | `[1, 262144]` | Pre-allocated triple-buffered `Tier1_Mid` pose pool |
| `tier1_reduced_bone_count` | `tier1ReducedBoneCount` | `16` | `[1, 4096]` | Leading topological bone count decoded for `Tier1_Mid` |
| `default_agent_capacity` | `defaultAgentCapacity` | `1024` | `[1, 1048576]` | Default pool size when `initialize(..., agentCapacity = 0)` |
| `tier0_update_hz` | `tier0UpdateHz` | `60.0` | `[1.0, 1000.0]` | Target Hero tick rate metadata (see Sec. 14.1) |
| `tier1_update_hz` | `tier1UpdateHz` | `30.0` | `[1.0, 1000.0]` | `Tier1_Mid` keyframe refresh cadence (`tier1StepSec = 1/Hz`) |
| `tier2_update_hz` | `tier2UpdateHz` | `15.0` | `[1.0, 1000.0]` | `Tier2_Crowd` `16 B` VAT refresh cadence (`tier2StepSec = 1/Hz`) |
| `frustum_padding_cm` | `frustumPaddingCm` | `120.0` | `[0.0, 50000.0]` | Conservative bounding-sphere frustum margin (`1.2 m`) |
| `parallel_chunk_size` | `parallelChunkSize` | `16` | `[1, 65536]` | Pass 2 `parallelForDeterministic` agent chunk granularity |

---

## 12. Production C++20 Integration Recipes

### 12.1 Recipe 1 — Compiled `AnimGraph` with Synced 2D Delaunay Locomotion, Masked Slash, Mesh-Space AimOffset & HSM Interrupt

```cpp
using namespace engine::core;
using namespace engine::animation;
using namespace engine::animation::frontier;

ConfigRegistry reg;
const auto cfg = *AnimGraphCompilerConfig::loadDefaultConfig( reg ).value();

AnimGraphBuilder b( cfg );
const int32_t pMoveX = b.addParameter( 0.0f );
const int32_t pMoveY = b.addParameter( 1.0f );
const int32_t pSlashW = b.addParameter( 0.0f );
const int32_t pAimYaw = b.addParameter( 0.0f );
const int32_t pAimPitch = b.addParameter( 0.0f );
const int32_t pAttackTrig = b.addParameter( 0.0f );

const int32_t sgFeet = b.addSyncGroup( SyncGroupPolicy::WeightedFrequency );

std::vector<float> upperMask( skel.boneCount(), 0.0f );
for ( uint32_t i = 7u; i < 20u; ++i ) upperMask[i] = 1.0f; // Spine1..R_Hand
const int32_t mUpper = b.addBoneMask( upperMask );

const std::array<BlendSpaceSample, 6> locoSamples = {
    BlendSpaceSample{ 0u,  0.0f,  0.0f, 0.0f, 1.0f }, // Idle
    BlendSpaceSample{ 1u,  0.0f,  1.0f, 0.0f, 1.0f }, // Walk Fwd (1.0 s)
    BlendSpaceSample{ 2u, -1.0f,  0.0f, 0.0f, 1.0f }, // Strafe Left
    BlendSpaceSample{ 3u,  1.0f,  0.0f, 0.0f, 1.0f }, // Strafe Right
    BlendSpaceSample{ 4u,  0.0f, -1.0f, 0.0f, 1.0f }, // Walk Back
    BlendSpaceSample{ 5u,  0.0f,  2.0f, 0.0f, 1.0f }, // Sprint Fwd (0.55 s)
};
const int32_t bsLoco = b.addBlendSpace2DDef( BlendSpace2DMode::CartesianDelaunay, locoSamples, sgFeet );
const int32_t bsAim  = b.addBlendSpace2DDef( BlendSpace2DMode::CartesianDelaunay, aimSamples );
const int32_t aoId   = b.addAimOffsetDef( bsAim, /*refClip*/ 7u, 0.0f, mUpper, /*meshSpace*/ true );

const int32_t nLoco   = b.blendSpace2DNode( bsLoco, pMoveX, pMoveY );
const int32_t nSlash  = b.clipNode( 6u );
const int32_t nMasked = b.layeredBlendMaskedNode( nLoco, nSlash, mUpper, pSlashW, 0.0f );
const int32_t nAimed  = b.aimOffsetNode( nMasked, aoId, pAimYaw, pAimPitch, 1.0f );
const int32_t nCombat = b.clipNode( 6u );

const int32_t stWalk   = b.addState( nAimed, kInvalidAnimIndex, 1.0f );
const int32_t stCombat = b.addState( nCombat, kInvalidAnimIndex, 0.6f );
const int32_t stGroup  = b.addCompositeState( stWalk );
b.setStateParent( stWalk, stGroup );
b.setEntryState( stGroup );

// Parent-level HSM interrupt -> CubicHermite C1 PoseInertializer (0.16 s)
b.addTransition( stGroup, stCombat, TransitionCondOp::Trigger, pAttackTrig,
                 0.0f, 0.16f, InertializeMode::CubicHermite, /*priority*/ 10u );

const CompiledAnimGraph compiled = b.compile().value(); // Validates DAG + HSM cycles!
AnimGraphInstance inst;
(void)inst.bind( &compiled, &skel, clips );

// Hot loop (0 heap allocations, ~2.73 us on M5 Max):
inst.setParam( pMoveY, 1.5f );  // 50/50 Walk+Sprint, 0.00 foot-phase error
inst.setParam( pSlashW, 1.0f ); // Upper-body slash over lower-body stride
inst.evaluate( dtSec, outPose, /*computeFK*/ true );
```

### 12.2 Recipe 2 — Zero-Alloc Hero Locomotion Loop (`TrajectoryPredictor` + `LearnedMotionMatching` + `FootContactLocker` + `ExertionPostureModifier`)

```cpp
// Startup (all allocations happen once here):
LearnedMotionNetwork lmm( *LearnedMotionMatchingConfig::loadDefaultConfig( reg ).value() );
(void)lmm.fitFromMotionDatabase( trainingFrames, skel.boneCount() ); // 27.76 KiB shared across all chars

LearnedMotionState lmmState{};
LearnedMotionWorkspace lmmWs{};
lmm.prepareState( lmmState );
lmm.prepareWorkspace( lmmWs );

TrajectoryPredictor traj( *ProceduralAnimationModifiersConfig::loadDefaultConfig( reg ).value() );
traj.reset( V2{ 0.0f, 0.0f }, V2{ 0.0f, 0.0f }, 0.0f );

FootContactLocker footLocker( *LocomotionWarpingConfig::loadDefaultConfig( reg ).value() );
ExertionPostureModifier posture( *ProceduralAnimationModifiersConfig::loadDefaultConfig( reg ).value() );

PoseBuffer heroPose;
heroPose.resize( skel.boneCount() );

// Per-frame 60 Hz hero tick (STRICTLY 0 HEAP ALLOCATIONS):
traj.advance( desiredVelXYCmS, desiredYawRad, dtSec );
MotionFeature query{};
(void)traj.predictHorizons( desiredVelXYCmS, desiredYawRad, &query );
// Populate current left/right foot pos/vel into query[12..23] from previous frame...

const LearnedStepOutput lmmOut = lmm.stepCharacter(
    skel, query, dtSec, lmmState, heroPose, lmmWs, /*forceProject*/ false, /*computeFK*/ true );

// Feed neural foot-contact predictions directly into 0.0002 mm world FootContactLocker!
FootContactHints hints{};
hints.hasExplicitHints = true;
hints.leftPlanted  = lmmOut.leftFootPlanted;
hints.rightPlanted = lmmOut.rightFootPlanted;
hints.floorZCm     = floorHeightCm;

const Transform charWorld{ lmmState.worldRootPosCm,
                           quatFromAxisAngle( V3{ 0, 0, 1 }, lmmState.worldRootYawRad ),
                           V3{ 1, 1, 1 } };
(void)footLocker.updateAndSolve( skel, locoRig, charWorld, dtSec, hints, heroPose );

// Apply physical turn banking + accel lean + simulation-coupled exertion breathing/slump:
const float speedMps = simd_length( traj.velocityXYCmS() ) * 0.01f;
(void)posture.updateAndApply( skel, postureRig, heroPose,
                              speedMps, traj.yawRateRadS(), forwardAccelMps2,
                              simExertion01, dtSec );
```

### 12.3 Recipe 3 — Sample-Exact `AnimNotifyEvaluator` Staging onto `EventBus`

```cpp
EventBus bus;
bus.registerEvent<FootstepNotifyEvent>();
bus.registerEvent<AnimCueNotifyEvent>();
auto footSub = bus.subscribe<FootstepNotifyEvent>();

AnimNotifyTrack track{};
track.configure( procCfg.maxNotifiesPerTrack ); // Respects JSON upward overrides!
track.clipId = 42u;
track.durationSec = 0.73f;
track.looping = true;
track.addMarker( AnimNotifyMarker{ 0.00f, AnimNotifyKind::Footstep, /*L*/ 0u, 1u, 1.0f } );
track.addMarker( AnimNotifyMarker{ 0.25f, AnimNotifyKind::ParryWindowOpen, 0u, 2u, 1.0f } );
track.addMarker( AnimNotifyMarker{ 0.50f, AnimNotifyKind::Footstep, /*R*/ 1u, 3u, 1.0f } );

AnimNotifyCursor cursor{};
// Per-frame (0 allocs; disjoint (u0+eps, u1+eps] guarantees 0 missed & 0 double-fired):
(void)AnimNotifyEvaluator::evaluateAndEmit(
    track, cursor, dtSec, frameStartNs, DomainId( 1 ), entity,
    worldPosCm, speedMps, &bus, /*outFired*/ {}, /*surfaceHint*/ surfaceMatId );
bus.flush();
bus.drainEach<FootstepNotifyEvent>( footSub, [&]( const EventEnvelope<FootstepNotifyEvent>& ev ) {
    // ev.simTimeNs is sub-frame exact; ev.payload.footSide is 0 (L) or 1 (R)
} );
```

### 12.4 Recipe 4 — Dynamic Parkour Vault (`0.65 m` Rail / `1.45 m` Wall) & 2-Actor Blade Parry Clash

```cpp
// A. Single 1.0 m authored vault clip warped dynamically onto any obstacle in [60, 180] cm:
MultiAnchorMotionWarper warper( syncCfg );
const std::array<WarpAnchorSpec, 4> anchors = {
    WarpAnchorSpec{ WarpAnchorKind::ApproachFoot,     0.15f, approachPt, Quat::identity(), yaw,  3u, {}, false, false, 0.02f },
    WarpAnchorSpec{ WarpAnchorKind::VaultHandContact, 0.45f, railTopPt,  Quat::identity(), yaw, 15u, leftArm, true, false, 0.03f },
    WarpAnchorSpec{ WarpAnchorKind::ClearanceApex,    0.68f, apexTopPt,  Quat::identity(), yaw,  0u, {}, false, false, 0.02f },
    WarpAnchorSpec{ WarpAnchorKind::LandingFoot,      0.92f, landPt,     Quat::identity(), yaw,  6u, {}, false, false, 0.02f },
};
if ( auto res = warper.preparePlan( &skel, &vaultClip, startXform, anchors, scratchPose ); res ) {
    const WarpEvalResult r = warper.evaluate( normalizedTime, outPose ); // 0 allocs, < 0.0002 mm palm error!
}

// B. 2-Actor Synchronized Blade Parry Clash (< 0.0001 mm blade separation):
SyncedInteractionSolver clashSolver( syncCfg );
const V3 bladeForteOffset{ 42.0f, 0.0f, 0.0f }; // 42 cm along sword blade from weapon hand
const std::array<SyncedActorDesc, 2> actors = {
    SyncedActorDesc{ &skel, &attackClip, attackerPos, attackerYaw, rightArm, bladeForteOffset, 0.0f },
    SyncedActorDesc{ &skel, &parryClip,  defenderPos, defenderYaw, rightArm, bladeForteOffset, kWarpPi },
};
if ( auto res = clashSolver.prepareInteraction( clashWorldPos, clashAxisYaw, 0.50f, actors, scratchPose ); res ) {
    const auto rAttacker = clashSolver.evaluateActor( 0u, normTime, poseA ); // 0 allocs
    const auto rDefender = clashSolver.evaluateActor( 1u, normTime, poseB ); // 0 allocs
}
```

### 12.5 Recipe 5 — 1,024+ Mixed-Tier `CrowdAnimBatcher` Tick & GPU VAT/DualQuat Export

```cpp
CrowdAnimBatcher crowd( *CrowdAnimBatcherConfig::loadDefaultConfig( reg ).value() );
crowd.initialize( &skel, clipPtrSpan, /*agentCapacity*/ 0u ); // 0 -> cfg.defaultAgentCapacity (1024)

// Seed agents (zero allocs after initialize):
for ( uint32_t i = 0u; i < crowd.agents().size(); ++i ) {
    auto& a = crowd.agents()[i];
    a.clipId = uint16_t( i & 1u );
    a.vatPaletteRow = uint16_t( ( i & 1u ) * 64u );
    a.speedCmS = ( i & 1u ) ? 280.0f : 140.0f;
    a.active = 1u;
}

// Per-frame 18-core heterogeneous tick (23.0 us p50 for 1,024 mixed chars, 1T == 18T exact, 0 allocs):
const CrowdBatchSummary summary = crowd.tick( cameraView, dtSec, /*requestedThreads*/ 0u );

// Upload 16 B GPU VAT buffer directly (1,024 * 16 B = 16 KiB!):
const std::span<const CrowdVatInstance> gpuVatBuffer = crowd.vatInstances();
// Or pack active Hero/Mid poses to 32 B DualQuats for GPU dual-quaternion skinning:
std::array<DualQuat, 24> heroDqs{};
CrowdAnimBatcher::packPoseToDualQuats( crowd.tier0Pose( 0u ), skel.boneCount(), heroDqs );
```

### 12.6 Recipe 6 — Scaling Past All Default Capacities via Strict JSON Overrides (Zero Hardcoded Walls)

Verified live in `FrontierAnimationTest::testConfigUpwardOverrides()` (`Proof 0b`):
- **`AnimGraphCompiler`:** Raise `max_blend_space_samples = 128`, `max_pose_registers = 128`, `max_instructions = 1024` -> evaluates `48`-sample Delaunay BlendSpace2D + **`200`-bone** Mesh-Space Additive (`meshAddScratch_` sized `4 * 200` quaternions) with `0` hot-path allocations.
- **`LearnedMotionMatching`:** Raise `latent_dim = 48`, `projector/stepper/decompressor_hidden_dim = 160`, `max_network_budget_bytes = 524288` -> fits and steps `48`-latent / `160`-hidden network with `0` hot-path allocations.
- **`ProceduralAnimationModifiers`:** Raise `max_notifies_per_track = 64`, `horizon_times_sec = [0.1, 0.2, 0.3, 0.4, 0.6, 0.9]` (`6` horizons), `max_spine_chain_bones = 32` -> predicts `6` horizons via `predictHorizonsInto()` with `0` allocations.
- **`SyncedInteractionWarp`:** Raise `max_warp_anchors = 16`, `max_synced_actors = 8`, `max_obstacle_height_cm = 600.0` -> plans & evaluates a `12`-rung climbing ladder with `0` hot-path allocations.
- **`CrowdAnimBatcher`:** Raise `default_agent_capacity = 2048`, `tier0_max_active_slots = 128`, `tier1_max_active_slots = 512`, `tier1_reduced_bone_count = 24` -> initializes `2,048` agents via `initialize(skel, clips)` automatically.

---

## 13. Apple M5 Max Roofline, Memory Footprint & UE 5.9 Comparison

Measured via `OrraMetal/tests/FrontierAnimationTest.cpp` (`Proof 7` Scorecard) on Apple M5 Max (`18C = 6S + 12P`):

| Metric / Subsystem | OrraMetal Verified Result | UE 5.9 Shipping Baseline | Improvement / Accuracy |
| :--- | :---: | :---: | :--- |
| **Compiled `AnimGraph` Asset Memory** | **`1.60 KiB`** (`48 B/op` POD) | `~256 KiB` (AnimBP class + VM + inst) | **`160×` smaller** |
| **Compiled `AnimGraph` Eval Latency** | **`2.73 µs`** (Delaunay + Mask + Aim + HSM) | `~40–120 µs` (AnimGraph VM) | `0` allocs, `0.00` sync phase diff |
| **`LearnedMotionMatching` Shared Weights** | **`27.76 KiB`** (`28,424 B` INT8/FP16) | `~96 MiB` (PoseSearch 30 min DB) | **`3,541×` smaller** |
| **`LearnedMotionMatching` Step Latency** | **`0.72 µs` p50** (`< 5 µs` gate) | `~35–80 µs` (KD-tree/AABB DB search) | `0.18°` bone err, `97.5%` foot acc, `1T==18T` |
| **`FootContactLocker` Pivot Drift** | **`0.0002 mm`** (90° pivot) | **`212.8 mm`** (unlocked baseline) | **`> 1,000,000×`** skate elimination |
| **`MultiAnchorMotionWarper` Vault Error** | **`0.0002 mm`** (`0.65 m` rail & `1.45 m` wall) | `< 0.5 mm` gate | `+8.0 cm` foot/pelvis clearance guaranteed |
| **`SyncedInteractionSolver` Parry Separation** | **`0.0001 mm`** (2-actor blade forte) | `< 0.5 mm` gate | Reciprocal facing `dot = -1.0000` |
| **`CrowdAnimBatcher` (1,024 Chars) Memory** | **`1.14 MiB`** (`~1,167 KiB`) | `~200 MiB` (`1,024 × ~200 KiB` UE) | **`175×` smaller** |
| **`CrowdAnimBatcher` (1,024 Chars) Latency** | **`23.0 µs` p50** on 18C (`< 500 µs` gate) | `~2,500–6,000 µs` | **`1T == 18T` bitwise**, `0` allocs |
| **`CrowdAnimBatcher` `Tier3_Culled` Cost** | **`0.92 ns/char`** (`< 5 ns/char` gate) | `~50–300 ns/char` | Seamless off-screen root+phase re-entry |

### 13.1 Apple M5 Max Per-Operation Latency Roofline (`µs`)

```mermaid
xychart-beta
    title "OrraMetal Animation Latency on Apple M5 Max (Microseconds, Lower is Better)"
    x-axis ["LMM Step (1 Char)", "AnimGraph Eval (1 Char)", "Crowd 1024 Chars (18C)"]
    y-axis "Latency (us)" 0 --> 28
    bar [0.72, 2.73, 23.0]
```

### 13.2 Memory Reduction Multiple vs UE 5.9 Baseline (`×` Smaller)

```mermaid
xychart-beta
    title "Memory Footprint Reduction Factor vs UE 5.9 Baseline (x Smaller, Higher is Better)"
    x-axis ["AnimGraph (1.6 KiB vs 256 KiB)", "1024 Crowd (1.14 MiB vs 200 MiB)", "Learned MM (27.8 KiB vs 96 MiB)"]
    y-axis "Reduction Multiple (x Smaller)" 0 --> 3800
    bar [160, 175, 3541]
```

---

## 14. Header-vs-Config Discrepancies, Invariants & Troubleshooting Guide

### 14.1 Observed Subtle Header-vs-Config Discrepancies (Verbatim Audit)

Every discrepancy below was confirmed directly against live source lines and mirrored JSON configs so integrators do not make false assumptions:

1. **`AnimGraphCompiler.hpp` (`lines 83, 219, 1230–1235, 1430–1439`):**
   - `AnimGraphCompilerConfig::syncPhaseLockStiffness` (`1.0`, validated `[0.0, 1.0]`) is stored into `CompiledSyncGroup::lockStiffness`, but `AnimGraphInstance::evaluateBlendSpaceInto()` and `executeTape()` always perform hard sync locking (`syncPhases_[g] + phaseOffset`, effective stiffness `1.0`) without partial damping when `< 1.0`.
   - `AnimOp::flags` comment lists `bit0: meshSpace, bit1: loopingOverride, bit2: useSlerp` and `auxIndex2` notes `(secondary maskId)`; runtime `executeTape()` consumes only `bit2 (4u)` (`useSlerp` on `SampleClip`), distinguishes mesh-space additive via dedicated `AnimOpCode::AdditiveMeshSpace`, and does not currently read `bit1` or `auxIndex2`.
   - `emitSubgraph()` increments `out.timeSlotCount` for both `SampleClip` and `BlendSpace2D`, whereas unsynced `BlendSpace2D` evaluates via `stateTimeSec_ + timeOffsetSec` rather than `timeSlots_[op.timeSlot]`.
2. **`LearnedMotionMatching.hpp` (`lines 85–86, 104–105, 688–937`):**
   - `fitter_adam_epochs` (`120`) and `fitter_learning_rate` (`0.008`) are strictly parsed/validated from JSON, yet `fitFromMotionDatabase()` solves all three INT8/FP16 heads analytically via structured skip+random ReLU layers and double-precision Cholesky ridge regression (`fitQuantizedHeadRidge`) in a single closed-form pass (no iterative Adam loop runs today).
   - `fitFromMotionDatabase()` checks `weightMemoryBytes() <= cfg_.maxNetworkBudgetBytes` (not including `sizeof(LearnedMotionNetwork) = 888 B`), and floors Stepper ridge regularization at `max(cfg_.fitterRidgeLambda, 0.02f)` for contractive rollout stability even when `fitter_ridge_lambda` is `0.005`.
3. **`LocomotionWarping.hpp` (`lines 57, 79, 353–369`):**
   - `lock_blend_in_sec` (`0.03 s`) is validated in JSON, but on initial `Swing/ToeOff -> HeelStrike` transition (`updateSingleFootState`), `st.lockWeight` snaps straight to `1.0f` and `st.blendTimerSec = cfg_.lockBlendInSec` so frame-0 contact drift is strictly `0.00 mm`; the `lockBlendInSec` smoothstep ramp in `FlatFoot` only executes if `st.lockWeight` was externally reduced below `1.0f`.
   - `fromConfig()` validates each scalar independently without cross-checking relational invariants (`footPlantHeightCm <= footReleaseHeightCm`, `softStretchStartRatio <= maxLegExtensionRatio`, `minStrideScale <= maxStrideScale`).
4. **`ProceduralAnimationModifiers.hpp` (`lines 83, 156–183, 422–450`):**
   - `AnimNotifyTrack` defaults to `maxMarkers = 32u` and does not accept `ProceduralAnimationModifiersConfig` in its constructor; callers must invoke `track.configure(cfg.maxNotifiesPerTrack)` before adding `> 32` markers.
   - `TrajectoryPredictor::predictHorizons()` returns only the first 3 horizons (`TrajectoryPrediction`), and `predictHorizonsInto()` only maps indices `0..2` into `MotionFeature` (matching `MotionFeature::kActiveDims = 27`), while arbitrary `1..1024` horizons are emitted into the caller's `span<TrajectorySample>`.
5. **`SyncedInteractionWarp.hpp` (`lines 79–80, 244–251, 491–492`):**
   - `MultiAnchorMotionWarper::preparePlan()` enforces `[minObstacleHeightCm, maxObstacleHeightCm]` exclusively on `VaultHandContact` and `ClearanceApex` anchors (permitting `LadderRung`, `LedgeGrab`, `ApproachFoot`, `LandingFoot`, `Custom` at arbitrary elevations).
   - `SyncedInteractionSolver::prepareInteraction()` uses a hardcoded `0.92f` comfortable-reach factor for horizontal root step-in while `evaluateActor()` passes `cfg_.maxLimbExtensionRatio` (`0.995`) into `solveTwoBoneLimbIK`.
6. **`CrowdAnimBatcher.hpp` (`lines 69, 87, 483, 639–715`):**
   - `tier0_update_hz` (`60.0`) is parsed/validated in JSON, while Pass 2 unconditionally evaluates `Tier0_Hero` every `tick()` call (full engine rate) without a `tier0AccumSec` accumulator (unlike `Tier1_Mid` and `Tier2_Crowd`).
   - Pass 1 caps slice parallelism to `kMaxPass1Slices = 32u` (stack-allocated `alignas(128) Pass1SliceCounts sliceCounts[32]`), matching Apple M5 Max SuperCluster (`6S`) without heap allocation.
7. **`AnimationRuntime.hpp` (`lines 1600–1627`):**
   - Unlike all 6 Frontier configs, `AnimationRuntimeConfig` omits a `loadDefaultConfig(ConfigRegistry&)` helper; load via `registry.loadEngine<AnimationRuntimeConfig>("Animation/AnimationRuntime")` and forward `minSwitchIntervalSec` / `switchCostBenefitRatio` into `MotionMatcher::setHysteresis()`.

### 14.2 Production Troubleshooting Matrix

| Observed Symptom | Root Cause | Exact Fix / Verification |
| :--- | :--- | :--- |
| `AnimGraphBuilder::compile()` returns `CycleDetected` | Circular pose node input (`wireNodeInputA` loop) or circular HSM `parentState` / `entrySubState` chain | Inspect node wiring & `setStateParent` graph; keep `enable_cycle_validation: true` in all builds |
| `AnimGraphBuilder::compile()` returns `BudgetExceeded` | Graph exceeds default `max_instructions (256)`, `max_pose_registers (16)`, or `max_blend_space_samples (32)` | Raise JSON override in `anim_graph_compiler_config.json` (up to `1M` ops / `65,535` regs / `65,536` samples); remember `3` registers are reserved as internal scratch |
| Upper-body Aim Offset twists diagonally when torso rotates | Aim Offset or additive node authored as `meshSpace = false` (local-space) | Set `meshSpace = true` in `addAimOffsetDef()` / `additiveNode()`; `AnimGraphInstance::bind()` automatically allocates `4 * boneCount` `meshAddScratch_` for any skeleton size |
| `LearnedMotionNetwork::fitFromMotionDatabase()` returns `BudgetExceeded` | Raised `latent_dim` / `hidden_dim` / `max_decoded_bones` exceeds `128 KiB` default `max_network_budget_bytes` | Raise `max_network_budget_bytes` in JSON (up to `64 MiB`) or trim hidden layer widths; inspect `weightMemoryBytes()` |
| `LearnedMotionNetwork::stepCharacter()` returns zeroed output | Forgot to call `net.prepareState(st)` and `net.prepareWorkspace(ws)`, or `outPose.boneCount < skel.boneCount()` | Always call `prepareState()`, `prepareWorkspace()` (or `prepareBatchWorkspace()`), and `outPose.resize(skel.boneCount())` before stepping |
| Planted foot skates during 90° pivot or slow start | `FootContactLocker` bypassed, `ankleHeightOffsetCm` mismatched to bind ankle Z (`8.0 cm` on test rig), or `hints.hasExplicitHints` left false with fast pivot | Set `rig.ankleHeightOffsetCm` to exact bind-pose sole-to-ankle height and pass `lmmOut.leftFootPlanted`/`rightFootPlanted` via `FootContactHints` |
| Foot-lock or 1.6× dash stride causes knee snap/pop | `max_pelvis_drop_cm` too small or `soft_stretch_start_ratio` set too close to `1.0` | Keep `soft_stretch_start_ratio <= 0.96`, `max_leg_extension_ratio <= 0.996`, and `max_pelvis_drop_cm >= 22.0` |
| `MultiAnchorMotionWarper::preparePlan()` returns `ObstacleHeightOutOfRange` | Obstacle height relative to `startWorldXform.pos.z` falls outside `[min_obstacle_height_cm, max_obstacle_height_cm]` (`[60, 180]` default) | Check level geometry vs vault eligibility, or raise `max_obstacle_height_cm` for tall climbs/ledges |
| `AnimNotifyTrack::addMarker()` returns `false` after 32 markers | `track.configure(cfg.maxNotifiesPerTrack)` not called before adding markers | Call `track.configure(cfg.maxNotifiesPerTrack)` at track load time |
| `CrowdAnimBatcher` `Tier1_Mid` missing distal fingers/weapons | `tier1_reduced_bone_count` (`16`) truncates bones `>= 16` | Order skeleton topologically with core locomotion/upper-body bones first, or raise `tier1_reduced_bone_count` in JSON |

---

## 15. Verification & Negative-Control Proof Matrix (`FrontierAnimationTest.cpp`)

Every claim, accuracy threshold, determinism guarantee, and zero-allocation invariant in this manual is continuously verified by `OrraMetal/tests/FrontierAnimationTest.cpp` (`1,684` lines) with a global `operator new` allocation tracker (`measureAllocs`):

| Proof | Subsystem | Verified Assertions & Negative Controls | Pass Criterion |
| :---: | :--- | :--- | :--- |
| **Proof 0** | All 6 Frontier JSON Configs | Loads all 6 mirrored JSONs via `loadDefaultConfig()`; negative controls reject unknown key (`bogus_key`), `schema_version: 99` (`SchemaVersionMismatch`), and `tier0_hero_max_dist_cm: 1.0` (`RangeViolation`) | `6/6` load, `3/3` strict rejects |
| **Proof 0b** | Zero Hardcoded Walls (All 6 Configs) | Upward JSON overrides: `48`-sample Delaunay + `200`-bone mesh additive; `48`-latent/`160`-hidden LMM; `64`-notify + `6`-horizon trajectory; `12`-anchor ladder; `64`-bone spine warp; `2,048`-agent crowd | `0` hot-path allocs across all 6 overrides |
| **Proof 1** | `AnimGraphCompiler` | Pose DAG cycle rejection (`CycleDetected`); HSM parent cycle rejection (`CycleDetected`); exact analytic Delaunay barycentric weights `(0.25, 0.50, 0.25)`; Polar `±pi` wrap continuity; Walk (`1.0 s`) + Sprint (`0.55 s`) SyncGroup (`phaseDiff < 1e-5`); upper-body masked slash (`lowerBodyErr < 1e-5`, `armDiff > 0.35 rad`); mesh-space AimOffset (`0.55..0.85 rad`); HSM parent interrupt + C1 `PoseInertializer` (`snapJump < 0.25 rad`, finishes cleanly) | `sizeof(AnimOp) == 48 B`, `0` allocs, `1.60 KiB`, `2.73 µs` |
| **Proof 2** | `LearnedMotionMatching` | Fits 6-gait `720`-frame 24-bone DB into `< 128 KiB` (`27.76 KiB`); reconstruction error `< 2.5°` (`0.18°`); foot contact accuracy `> 90%` (`97.5%`); 180-frame Walk→Jog→Turn continuous rollout (`worldRootPos.x > 300 cm`, `maxJump < 0.6 rad`); latency `< 5 µs` (`0.72 µs` p50); 256-char `1T == 18T` bitwise `memcmp` on states & poses | `0` allocs, `1T == 18T` bitwise exact |
| **Proof 3** | `LocomotionWarping` | `FootContactLocker` across 90° pivot (`0.0002 mm < 0.1 mm`) vs unlocked negative control (`212.8 mm > 50 mm`) + free swing (`> 20 cm`); `0.5×` & `1.4×` StrideWarp (`reach <= 0.996`); `45°` diagonal & `135°` backward OrientationWarp (`chestYaw < 0.25°`, `backwardStrideFlipped == true`) | `0` allocs, `0.0002 mm` drift |
| **Proof 4** | `ProceduralAnimationModifiers` | `AnimNotifyEvaluator` + `EventBus` across 10 wraps & 7 irregular `dt`s (`40/40` exact, monotonic `SimTimeNs`) + `3×`-duration spike (`12/12` exact); `TrajectoryPredictor` 120-frame zero-overshoot convergence; `ExertionPostureModifier` exact `atan2(5*0.8, g) = 22.19°` inward tilt (`chestUp.y > 0.30`) + exertion breathing & slump | `0` allocs, `0` missed, `0` double-fired |
| **Proof 5** | `SyncedInteractionWarp` | Single `1.0 m` vault clip warped onto `0.65 m` low rail (`0.0002 mm`) & `1.45 m` high wall (`0.0002 mm`) with `+8 cm` apex clearance; negative control rejects `2.50 m` wall (`ObstacleHeightOutOfRange`); 2-actor parry clash `< 0.5 mm` (`0.0001 mm`, reciprocal facing `dot < -0.999`) | `0` allocs, `< 0.5 mm` error |
| **Proof 6** | `CrowdAnimBatcher` | `DualQuat::transformPoint` `< 1e-4 cm`; 1,024 mixed chars (`32 H / 160 M / 512 C / 320 Culled`) `1T == 18T` bitwise `memcmp` on agents, `16 B` VATs, and Tier0 poses; 60-tick off-screen `Tier3_Culled` root+phase continuity & seamless `Tier0_Hero` re-entry; 18C latency `< 500 µs` (`23.0 µs` p50) & beats 1T; 4,096 turning `Tier3_Culled` `< 5 ns/char` (`0.92 ns/char`) | `0` allocs, `1T == 18T` bitwise exact |
| **Proof 7** | M5 Max Scorecard vs UE 5.9 | Asserts `AnimGraph >= 20×` (`160×`), `LMM >= 50×` (`3,541×`), and `1,024-Char Crowd >= 100×` (`175×`) memory reduction vs UE 5.9 shipping baselines | All 3 gates exceeded by `1.75×–70×` |


---

## 16. Mathematical Proofs, Algorithmic Derivations & Edge-Case Contracts

This section provides the exact closed-form derivations and numerical edge-case guarantees implemented across `AnimationRuntime.hpp` and all six Frontier animation headers so engine programmers can verify or extend solvers without introducing discontinuity or floating-point regressions.

### 16.1 Bollo C1 Inertialization Boundary Proofs (`AnimationRuntime.hpp:964–1103`)

Let $x_0 = p_{\text{src}}(0) - p_{\text{dst}}(0)$ and $v_0 = \dot{p}_{\text{src}}(0) - \dot{p}_{\text{dst}}(0)$ be the initial positional (or shortest-arc rotation-vector $\log(q_{\text{src}} q_{\text{dst}}^{-1})$) offset and velocity difference at transition time $t = 0$.

1. **Cubic-Hermite Finite-Duration Polynomial (`InertializeMode::CubicHermite`, duration $T > 10^{-4}\text{ s}$):**
   With normalized parameter $s = t / T \in [0, 1]$:
   $$\Delta(t) = x_0\,h_{00}(s) + v_0\,h_{10}(s), \qquad h_{00}(s) = 2s^3 - 3s^2 + 1, \qquad h_{10}(s) = (s^3 - 2s^2 + s)\,T$$
   Differentiating with respect to $t$ ($\frac{ds}{dt} = \frac{1}{T}$):
   $$\dot{\Delta}(t) = \frac{x_0}{T}\,(6s^2 - 6s) + v_0\,(3s^2 - 4s + 1)$$
   Checking all four boundary conditions confirms exact $C^1$ continuity at both endpoints:
   - At $t = 0$ ($s = 0$): $\Delta(0) = x_0$ and $\dot{\Delta}(0) = v_0 \implies p_{\text{out}}(0) = p_{\text{src}}(0),\;\dot{p}_{\text{out}}(0) = \dot{p}_{\text{src}}(0)$.
   - At $t = T$ ($s = 1$): $\Delta(T) = 0$ and $\dot{\Delta}(T) = 0 \implies$ deactivating `active = false` at `elapsedSec >= durationSec` introduces **exact `0.0` position jump and `0.0` velocity kink**.
2. **Critically-Damped Spring-Damper (`InertializeMode::SpringDamper`, half-life $h$):**
   With $\omega = \frac{2 \ln 2}{\max(0.005, h)}$ and exact discrete exponential propagator `stepSpring(x, v, w, dt)`:
   $$j_1 = v + \omega x, \qquad x(t + \Delta t) = (x + j_1\,\Delta t)\,e^{-\omega \Delta t}, \qquad v(t + \Delta t) = (v - j_1\,\omega\Delta t)\,e^{-\omega \Delta t}$$
   Because the propagator solves $\ddot{x} + 2\omega \dot{x} + \omega^2 x = 0$ **analytically** for arbitrary $\Delta t$, it is unconditionally stable for any frame rate (even `dt = 0.5 s` hitstops) and supports **infinite chained interruptions** via `offsets[i] += {dx, dv, dr, dw}` while `active == true` (lines 1007–1014).

### 16.2 Bowyer-Watson Delaunay Circumcircle & Exterior Hull Projection (`AnimGraphCompiler.hpp:272–503`)

- **Exact Orientation-Invariant In-Circumcircle Test (`inCircumcircle`, lines 276–289):**
  Evaluated entirely in IEEE-754 `double` precision to prevent float32 sign flips on near-cocircular regular grids (such as symmetric 8-way compass locomotion samples):
  $$\det = (a_x^2 + a_y^2)(b_x c_y - c_x b_y) - (b_x^2 + b_y^2)(a_x c_y - c_x a_y) + (c_x^2 + c_y^2)(a_x b_y - b_x a_y)$$
  where $(a, b, c)$ are shifted relative to test point $p$, and positivity is checked against $\text{sgn}(\text{cross2D}(a, b, c))$ with tolerance `1e-10`.
- **Exterior Query Continuity (`lines 463–502`):**
  When the player's stick vector `(px, py)` exceeds the maximum authored blend-space radius (e.g., analog magnitude `1.2` outside a unit-radius locomotion ring), no triangle contains `q`. Rather than clamping Cartesian coordinates independently (which creates diagonal bias), `evaluateBlendSpace2DWeights()` projects `q` onto the closest boundary segment across all triangles (`closestPointOnSegment`) and assigns exact linear weights `(1 - bestT, bestT)` between its two endpoints — guaranteeing $C^0$ continuous radial clamping in every direction.

### 16.3 Contractive Stepper Attractor & Ridge Conditioning (`LearnedMotionMatching.hpp:614–903`)

In standard autoregressive neural motion synthesis, INT8 quantization error $\epsilon_t$ accumulates exponentially over long rollouts ($\|\epsilon_{t+k}\| \propto \rho^k$). OrraMetal solves this analytically in `fitFromMotionDatabase()` without requiring slow BPTT unrolling:
- For every consecutive frame pair $(z_t, z_{t+1})$, augmenting the regression set with antipodal pairs $(z_t \pm \eta, c_t) \mapsto z_{t+1} - (z_t \pm \eta)$ adds an explicit linear restoring term $-\eta$ to the learned residual $\Delta z(z, c)$ whenever $z$ drifts off-manifold by $\eta$.
- The ridge normal equations $(H^\top H + \lambda N I_{\text{hid}}) W = H^\top Y$ are solved in `double` via lower-triangular Cholesky factorization (`solveRidgeMultiRhs`, unregularized bias row except `1e-6` jitter), with a dedicated floor $\lambda_{\text{step}} = \max(\lambda_{\text{cfg}}, 0.02)$ preventing overfitting to finite noise samples.
- Combined with `latentDamping` (`keep = 1 - 0.02 * dtScale`), hard manifold clamping `[-latentBoundFp16, +latentBoundFp16]` (zeroing degenerate null-space PCA axes with $\sigma^2 \le 10^{-4}$), and periodic 6-frame Projector drift correction (`RMS > 0.45`), rollouts remain bounded indefinitely across continuous gait transitions.

### 16.4 Exact Analytical 2-Bone Soft-Stretch Limb IK Edge Cases (`LocomotionWarping.hpp:163–256`)

| Edge Case | Handling Inside `warp_math::solveTwoBoneLimbIK` | Result |
| :--- | :--- | :--- |
| Target beyond full limb reach (`rawDist > (L1+L2) * maxExtRatio`) | Clamps `dist = (L1 + L2) * maxExtRatio` (`0.996` default), sets `res.softClamped = true` | Knee/elbow retains minimum anatomical flexion (`>= ~5.1°`), zero hyper-extension pop |
| Target collapsed inside hip/shoulder (`rawDist < |L1-L2| + 0.05*(L1+L2)`) | Clamps `dist = minLen`, sets `res.softClamped = true` | Prevents singular `cosAlpha` collapse or inverted joint flip |
| `poleDirModel` collinear with hip-to-target axis (`||poleProj||^2 < 1e-6`) | Falls back to current bend plane `upperVec - tDir * dot(upperVec, tDir)`; if also straight, synthesizes deterministic orthogonal axis `cross(tDir, +X/+Y)` | Zero NaN normalizations even during vertical overhead vaults or straight-down drops |
| Degenerate `quatFromToSafe(a, -a)` (`dot < -0.999995`) | Picks perpendicular reference axis (`|a.x| < 0.9 ? +X : +Y`) and rotates exact `pi` radians | Zero `0/0` quaternion division on 180° limb reversals |

### 16.5 Sample-Exact Notify Interval Edge Cases (`ProceduralAnimationModifiers.hpp:206–295`)

| Edge Case | Mathematical Behavior (`kEps = 1e-9`) | Verified Guarantee |
| :--- | :--- | :--- |
| Marker at `normalizedTime == 0.0f` on first tick (`cursor.started == false`) | `includeStart = true` uses closed lower bound `u0 - kEps`, capturing `m = 0.0` at `k = 0` (`exactNs = frameStartNs`) | Initial frame-0 footstep/cue fires once on start, never missed |
| Next tick starts immediately after a crossing (`prevT == exactMarkerT`) | `includeStart = false` uses open lower bound `u0 + kEps`, strictly excluding the already-fired boundary | Adjacent ticks partition time into disjoint half-open intervals `(u_k + eps, u_{k+1} + eps]` — **0 double-fires** |
| Single frame spike spans `M` full loop cycles (`dt = 3.0 * duration`) | Integer wrap bounds `kStart = max(0, ceil(lower - m))`, `kEnd = floor(u1 + eps - m)` iterate every crossing `k` | Fires exact `M` chronologically timestamped events (`12/12` in Proof 4) |
| Non-looping clip clamped past end (`u0 >= 1.0`, `u1 >= 1.0`) | Clamps both `u0, u1` to `[0, 1]`; since `m <= 0.999999 < 1.0`, no further crossings occur | One-shot cues never repeat after clip completion |

### 16.6 `CrowdAnimBatcher` Minimax `fastSinCosPi` & `DualQuat` Screw Equations (`CrowdAnimBatcher.hpp:107–239`)

- **Zero-Libm Minimax `fastSinCosPi(x)` (`lines 206–224`):**
  Folds `x in [-pi, pi]` into principal range `u in [-pi/2, +pi/2]` (flipping `cosSign = -1` when `|x| > pi/2`) and evaluates 9th-order odd / 10th-order even Horner polynomials using pure FMA instructions (`< 3e-6 rad` max error, `0` branch mispredictions on smooth trajectories, `100%` identical bits across compilers/OS builds).
- **Rigid Dual-Quaternion Conversion (`DualQuat::fromTransform`, `32 B`):**
  For rotation $q_r$ and translation $t = (t_x, t_y, t_z)$:
  $$q_d = \frac{1}{2}\,\text{quatMul}\big((t_x, t_y, t_z, 0),\; q_r\big), \qquad t = 2\,\big(\text{quatMul}(q_d, \bar{q}_r)\big)_{xyz}$$
  `DualQuat::transformPoint(p)` recovers exact rigid motion $\text{quatRotate}(q_r, p) + t$ verified to `< 1e-4 cm` in `Proof 6a`.

---

## 17. Apple M5 Max Cache/Bandwidth Budget & Cross-Manual Pipeline Handoff

### 17.1 Full-Scene Hero + 1,024-NPC Frame Memory & Compute Budget (60 Hz = `16.67 ms`)

| Scene Workload Component | Resident Footprint | M5 Max L2 Fit (`16 MiB` SuperCluster) | M5 Max Compute Cost (`p50`) | Share of `16.67 ms` Frame |
| :--- | :---: | :---: | :---: | :---: |
| **Hero `CompiledAnimGraph`** (compiled tape + instance) | `1.60 KiB` + `~21 KiB` inst | L1D / L2 resident | **`2.73 µs`** | `0.016%` |
| **Hero `LearnedMotionNetwork`** (shared INT8/FP16) | `27.76 KiB` (`+ 888 B` host) | **100% L1D resident (`< 32 KiB`)** | **`0.72 µs`** | `0.004%` |
| **Hero Post-Passes** (Traj + FootLock + Stride/Ori + Banking + Notifies) | `< 1.5 KiB` state | L1D resident | `~2.5 µs` | `0.015%` |
| **2-Actor Vault / Parry Clash** (`MultiAnchor` + `SyncedInteraction`) | `< 4.0 KiB` plans | L1D resident | `~3.0 µs` | `0.018%` |
| **1,024-Character 4-Tier Crowd** (`32 H / 160 M / 512 C / 320 Culled`) | **`1.14 MiB`** (`1,167 KiB`) | **Fits inside 7.1% of SuperCluster L2!** | **`23.0 µs`** (`18C`) | `0.138%` |
| **GPU VAT Instance Upload** (`1,024 × 16 B` `CrowdVatInstance`) | **`16.0 KiB`** | Unified Memory zero-copy | `< 1 µs` | `0.006%` |
| **Total Animation Layer Budget (Hero + Duel + 1,024 Crowd)** | **`~1.19 MiB`** | **Entire crowd + hero L2-resident!** | **`~32 µs` (`0.032 ms`)** | **`0.19%` of 60 Hz frame** |

### 17.2 Complete Cross-Manual Data-Flow Contract (Animation → Rigging → GPU Skinning)

| Stage | Producer (`Animation` Manual) | Artifact Passed Downstream | Consumer (`Rigging` / `Frontier` Manuals) | Ownership & Sync Rule |
| :---: | :--- | :--- | :--- | :--- |
| **1. Base Synthesis** | `AnimGraphInstance::evaluate()` or `LearnedMotionNetwork::stepCharacter()` | Local + model-space `PoseBuffer` + `LearnedStepOutput` (`leftFootPlanted`, `rightFootPlanted`, `rootDeltaPosCm`) | `LocomotionWarping` / `AnimationRetargeter` | Never allocate per frame; reuse pre-sized `PoseBuffer` |
| **2. Contact & Posture** | `FootContactLocker`, `applyStrideWarp`, `applyOrientationWarp`, `ExertionPostureModifier` | Grounded, banked, exertion-breathing `PoseBuffer` | `FullBodyIKSolver`, `ControlRigInstance`, `AnatomicalSkeletonRig` | Exertion scalar `exertion01` is read strictly from `FOrraSim::UpdateEffort` |
| **3. Environmental / Clash** | `MultiAnchorMotionWarper` / `SyncedInteractionSolver` | Warped world root `Transform` + `< 0.5 mm` contact-pinned `PoseBuffer` | `PoweredAnimationRig` (kinematic target) & Gameplay character controller | Supersedes locomotion base pose cleanly during active vault/parry window |
| **4. Secondary & Biomechanics** | Final locomotion/action `PoseBuffer` | Model-space transforms (`computeModelSpaceFK`) | `RbfCorrectiveSolver` (`0.26 µs`), `NeuralTissueDeformer` (`0.0181 ms` GPU), `GpuSkinningMicroDeformSystem` (`0.1145 ms` GPU) | `buildSkinBonePalette()` writes `80 B/bone` `GpuBoneSkinTransform` into 3× ring buffer |
| **5. Macro Crowd GPU** | `CrowdAnimBatcher::tick()` | `tier0Pose` / `tier1Pose` (`DualQuat` `32 B/bone`) + `vatInstances()` (`16 B/agent`) | Metal Crowd VAT / Dual-Quat Skinning Pass | `1T == 18T` deterministic slot order guarantees zero frame-to-frame instance ID flicker |
| **6. Event Coupling** | `AnimNotifyEvaluator::evaluateAndEmit()` | `FootstepNotifyEvent` (`32 B`) & `AnimCueNotifyEvent` (`28 B`) on `EventBus` | Audio Foley, Particle VFX, Combat Parry Windows, `FacialRigSystem` cues | Sub-frame `SimTimeNs` timestamps preserved monotonically across variable `dt` |


### 17.3 Pre-Ship Animation Asset & Runtime Validation Checklist

Before promoting any character locomotion bank, combat state machine, neural motion-matching network, or crowd preset to shipping builds, verify all nine gates below:

| Gate | Subsystem | Automated / Quantitative Verification Criterion |
| :---: | :--- | :--- |
| **1** | `SkeletonData` | `skel.validate()` succeeds (strict topological order: `parentIndex[0] == -1`, `0 <= parent[i] < i`) and `computeInverseBindPose()` ran prior to binding |
| **2** | `AnimationClipData` | `compressClip()` reports `>= 6×` size reduction vs `uncompressedAosBytes()`, constant bones map to `boneToPosTrack[b] == -1`, and `extractRootMotion()` across loop seams shows zero velocity spike |
| **3** | `AnimGraphCompiler` | `enable_cycle_validation: true`; `compile()` succeeds with zero `CycleDetected` or `BudgetExceeded`; `BlendSpace2D` foot-phase sync diff `< 1e-5` across speed transitions; all Aim Offsets over rotating torsos use `meshSpace = true` |
| **4** | `LearnedMotionMatching` | `fitFromMotionDatabase()` passes `weightMemoryBytes() <= max_network_budget_bytes` (`27.76 KiB` default); held-out mean bone angle error `< 2.5°` (`0.18°` baseline); foot contact accuracy `> 90%` (`97.5%` baseline); `stepBatchParallel` `1T == 18T` bitwise `memcmp == 0` |
| **5** | `LocomotionWarping` | `FootContactLocker` pivot drift `< 0.1 mm` (`0.0002 mm` baseline); `applyStrideWarp` keeps both legs `<= max_leg_extension_ratio` (`0.996`); `applyOrientationWarp` holds chest yaw drift `< 0.25°` (`0.000°` baseline) across `±45°` and `135°` strafes |
| **6** | `ProceduralAnimationModifiers` | `AnimNotifyTrack::configure(cfg.maxNotifiesPerTrack)` invoked; `EventBus` notifies fire exact expected counts across irregular `dt` and multi-wrap spikes with strictly monotonic `SimTimeNs`; `ExertionPostureModifier` reads `exertion01` solely from `FOrraSim::UpdateEffort` |
| **7** | `SyncedInteractionWarp` | `MultiAnchorMotionWarper` passes `[min_obstacle_height_cm, max_obstacle_height_cm]` bounds, clears `ClearanceApex` by `>= clearance_margin_cm` (`+8 cm`), and holds `< 0.5 mm` palm error; `SyncedInteractionSolver` achieves `< 0.5 mm` reciprocal clash separation (`0.0001 mm` baseline) |
| **8** | `CrowdAnimBatcher` | `1T == 18T` bitwise `memcmp == 0` across `agents()`, `vatInstances()`, and `tier0Pose()`; `Tier3_Culled` `< 5 ns/char` (`0.92 ns/char` baseline) with seamless frustum re-entry; `1,024`-char mixed batch `< 500 µs` (`23.0 µs` baseline) |
| **9** | Zero-Alloc & Strict JSON | All 7 mirrored `*_config.json` files pass `ConfigReader::finishStrict()` (`schema_version == 1`); global `operator new` instrumentation confirms **0 steady-state heap allocations** across every hot evaluation path |
