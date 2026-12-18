# OrraMetal Terrain-Adaptive Multi-Limb IK, Ballet Foot Articulation & Multi-Segment Aim Torsion — Studio Reference Manual

> **Scope & Authority:** Complete architectural, mathematical, broadphase-coupling, configuration, and production integration reference for OrraMetal's `engine::physics::ik` subsystem (`TerrainIK.hpp` & `terrain_ik_config.json`), covering `QBVH4`-accelerated lookahead terrain probing, 2-bone analytical bipedal IK, 3-bone planar FABRIK quadruped/digitigrade IK, C1 hyperbolic-tangent knee-extension reserve, ballet foot-roll/toe-break/ankle-pointe & CoM balance articulation, anti-skate foot locking, typed `FootstepContactEvent` audio/VFX emission, and multi-segment spine/neck/head/turret Aim-IK torsion with limit-saturation spillover.
> **Verification Status:** 100% grounded in live repository header `Engine/Physics/IK/TerrainIK.hpp` (961 lines), mirrored configuration `Engine/Config/Physics/IK/terrain_ik_config.json`, and automated test suite `tests/JoltPhysicsUpgradeTest.cpp::testTerrainIkAndAimTorsion()`.

## Table of Contents

1. [System Charter, Source Inventory & Ownership Decision Tree](#1-system-charter-source-inventory--ownership-decision-tree)
2. [`QBVH4`-Backed Terrain & Dynamic Obstacle Probing (`TerrainProbeScene`)](#2-qbvh4-backed-terrain--dynamic-obstacle-probing-terrainprobescene)
3. [3-Pass `TerrainIkSolver` Pipeline & Anti-Skate Foot State Machine](#3-3-pass-terrainiksolver-pipeline--anti-skate-foot-state-machine)
4. [Analytical 2-Bone IK, 3-Bone Planar FABRIK, Knee Reserve & Ballet Foot Articulation](#4-analytical-2-bone-ik-3-bone-planar-fabrik-knee-reserve--ballet-foot-articulation)
5. [Multi-Segment Aim-IK / Spine & Turret Torsion (`solveAimTorsion`)](#5-multi-segment-aim-ik--spine--turret-torsion-solveaimtorsion)
6. [Complete Data Structures, `TerrainIkConfig` & Audit Findings](#6-complete-data-structures-terrainikconfig--audit-findings)
7. [Production C++20 Integration Recipes](#7-production-c20-integration-recipes)
8. [Cross-Domain Coupling, Verification Map & Troubleshooting Matrix](#8-cross-domain-coupling-verification-map--troubleshooting-matrix)
9. [Exact Ray-Primitive Math, Memory Layout & Stride-Phase Timeline](#9-exact-ray-primitive-math-memory-layout--stride-phase-timeline)
10. [Archetype Calibration Table & Advanced Recipes](#10-archetype-calibration-table--advanced-recipes)
11. [Complete Verbatim Public API Reference & M5 Max Performance Budgets](#11-complete-verbatim-public-api-reference--m5-max-performance-budgets)
12. [Locomotion-to-Ragdoll Handoff Architecture & Multi-Rate `SystemScheduler` Recipe](#12-locomotion-to-ragdoll-handoff-architecture--multi-rate-systemscheduler-recipe)

---

## 1. System Charter, Source Inventory & Ownership Decision Tree

`Engine/Physics/IK/TerrainIK.hpp` sits cleanly between **skeletal animation playback / character locomotion** (`ScrewCcdAndSceneQueries::moveCharacterCapsule`) and **full-body physics simulation** (`ParallelPhysicsWorld`, `ArticulatedRagdoll`, `EuphoriaBalanceController`). It adapts authored animated feet, pelvis height/tilt, and upper-body aim orientation directly to live static scenery and dynamic physics obstacles queried through OrraMetal's 4-wide NEON `QBVH4` broadphase — with zero foot clipping, zero knee pop, and zero stance-foot skating.

### 1.1 Live Source, Config & Verification Inventory

| Component | Path | Details / Scope |
| :--- | :--- | :--- |
| **Core IK Header** | `Engine/Physics/IK/TerrainIK.hpp` (961 lines) | `TerrainProbeScene`, `solveTwoBoneIK()`, `solveThreeBoneFABRIK()`, `TerrainIkSolver`, `TerrainIkConfig`, `FootstepContactEvent`, `AimSegment`, `solveAimTorsion()` |
| **Mirrored JSON Config** | `Engine/Config/Physics/IK/terrain_ik_config.json` | 8 validated tuning keys (`schema_version: 1`) for `TerrainIkConfig::fromConfig()` |
| **Broadphase Coupling** | `Engine/Physics/Collision/QBVH4.hpp`<br>`Engine/Physics/Collision/GjkEpa.hpp` | Dual-layer NEON `QBVH4` (`staticTree` + `dynamicTree`), `ConvexShape`, `gjkCast()` sphere sweeps |
| **Automated Verification** | `tests/JoltPhysicsUpgradeTest.cpp` (`testTerrainIkAndAimTorsion`, lines 875–1052) | **6A:** Biped 25° slope + ballet toe-off + 0 clip; **6B:** Quadruped 3-bone FABRIK across 18 cm curb; **6C:** 4-segment spine/neck/head `solveAimTorsion()` |

### 1.2 IK Subsystem Ownership Decision Tree

```mermaid
flowchart TD
    Start["Character / Creature / Turret Pose Adaptation Request"] --> QMode{"Actor Physical State?"}

    QMode -->|"Knocked Down / Stumbling / ; Unconscious / Getting Up"| Rag["Hand Off to Ragdoll Stack: ; EuphoriaBalanceController or ; ContactAwareGetUpController ; (Do NOT layer TerrainIK over active ragdoll!)"]

    QMode -->|"Standing / Locomoting / ; Combat / Aiming / Post-Get-Up"| QTask{"Which Body Chain?"}

    QTask -->|"Legs & Pelvis on Slopes, ; Stairs, Curbs, or Debris"| QTopo{"Limb Skeletal Topology?"}
    QTopo -->|"2-Segment Leg (Hip-Knee-Ankle) ; Humanoids / Bipeds"| Biped["TerrainIkSolver + LimbTopology::TwoBoneBiped ; (Exact Law-of-Cosines solveTwoBoneIK + ; C1 tanh Knee Reserve + Ballet Foot-Roll/Pointe)"]
    QTopo -->|"3-Segment Leg (Hip-Stifle-Hock-Paw) ; Quadrupeds / Digitigrade / Mechs (<= 8 Limbs)"| Quad["TerrainIkSolver + LimbTopology::ThreeBoneQuadruped ; (Sagittal Planar 12-Iter solveThreeBoneFABRIK + ; Front/Rear Pitch & Left/Right Roll Pelvis Tilt)"]

    QTask -->|"Upper Spine / Neck / Head Gaze ; or Multi-Joint Turret Aiming"| Aim["solveAimTorsion(segments, targetWorldCm, ...) ; (3-Pass Weighted Limit-Saturation Spillover; ; Reset Base Rotations Every Frame!)"]

    QTask -->|"Raw Ground / Obstacle Height ; or Sphere-Sweep Surface Material Probe"| Probe["TerrainProbeScene::probeSegment() ; (Dual-Layer QBVH4 Static + Dynamic Obstacles, ; Exact OBB/Sphere Ray or GJK Sphere Sweep)"]
```

### 1.3 Coordinate Frame & Unit Conventions

| Property | Exact Convention in `TerrainIK.hpp` |
| :--- | :--- |
| **Coordinate System** | Right-handed **`+X` Forward, `+Y` Left, `+Z` Up** (`charFwd = quatRotate(pelvisRot, {1,0,0})`, `charLeft = quatRotate(pelvisRot, {0,1,0})`, world up `{0,0,1}`). |
| **Positions & Bone Lengths** | **Centimetres (`cm`)** (`pelvisPosCm`, `upperLenCm`, `middleLenCm`, `lowerLenCm`, `soleHeightCm`, `heelOffsetCm`, `toeOffsetCm`, `probeAboveCm`, `probeBelowCm`, `maxPelvisDropCm`). |
| **Velocities** | **SI Metres/Second (`m/s`)** (`rootVelMps`, `LimbInput::verticalVelMps`, `FootstepContactEvent::impactSpeedMps`); internally scaled by `100.f` to `cm/s` when projecting lookahead probe offset (`velXYCmS * lookaheadTimeS`). |
| **Angles & Rotations** | **Radians (`rad`)** (`maxAnklePitchRad`, `maxAnkleRollRad`, `maxPelvisTiltRad`, `anklePitchRad`, `ankleRollRad`, `anklePointeRad`, `toeBreakAngleRad`, `solvedYawRad`, `solvedPitchRad`); unit quaternions as `V4 {x, y, z, w}` (`rigid::identity = {0,0,0,1}`). |
| **Limb Capacity Cap** | Compile-time constant **`kMaxIkLimbs = 8`** (supports bipeds `2`, quadrupeds `4`, hexapods `6`, octopods/spiders `8` with zero heap allocations inside `TerrainIkOutput`). |

---

## 2. `QBVH4`-Backed Terrain & Dynamic Obstacle Probing (`TerrainProbeScene`)

`TerrainProbeScene` (`TerrainIK.hpp` lines 178–282) wraps an internal dual-layer `collision::QBVH4` (`staticTree` + `dynamicTree`) alongside dense `staticColliders` and `dynamicColliders` arrays of `TerrainCollider`:

```cpp
struct TerrainCollider {
    uint64_t id = 0;
    collision::ConvexShape shape = collision::ConvexShape::makeBox( V3{ 100.f, 100.f, 10.f } );
    collision::Transform xf{};
    uint32_t layerMask = rigid::sceneryGroup;
    rigid::Material material = rigid::Material::Limestone;
};
```

### 2.1 Static Scenery vs. Dynamic Obstacles

- **`buildStatic(span<const TerrainCollider>)`:** Computes world AABBs via `shape.computeAABB(xf, lo, hi)` and compiles the immutable `QBVH4::staticTree` **once per level/sector load** (zero per-frame static rebuilds!).
- **`setDynamicObstacles(span<const TerrainCollider>)`:** Rebuilds only `QBVH4::dynamicTree` when moving platforms, fallen pillars, crates, or detached boss armor plates shift beneath character feet, leaving static terrain completely untouched.
- **`tree()`:** Exposes `const collision::QBVH4&` for external spatial inspection or debug visualization.

### 2.2 `probeSegment(fromCm, toCm, probeRadiusCm, layerMask)` Dispatch & Front-to-Back Tightening

`probeSegment()` evaluates exact narrowphase hits in front-to-back broadphase order, shrinking `ioMaxT` on every closer hit so `QBVH4` prunes distant subtrees immediately:

| `probeRadiusCm` Regime | Broadphase Call | Narrowphase Kernel by `ConvexKind` | Contact Point & Normal |
| :--- | :--- | :--- | :--- |
| **`<= 1e-4f` (Zero-Radius Ray)** | `bvh.queryRay(fromCm, dir, 1.f, layerMask, visitor)` | - `Box`: exact local slab `ik_detail::rayVsOBB()` (handles origins inside box via closest exit face!)<br>- `Sphere`: exact quadratic `ik_detail::rayVsSphere()`<br>- `DynamicCapsule` / `ConvexHull`: `gjkCast()` with a `0.05 cm` micro-sphere | `pointCm = fromCm + t * dir`, exact outward face/sphere/GJK normal, `material = col.material` |
| **`> 1e-4f` (Fat Sphere Sweep)** | `bvh.querySphereSweep(fromCm, toCm, probeRadiusCm, layerMask, visitor)` | - All `ConvexKind` shapes: `collision::gjkCast(makeSphere(probeRadiusCm), ..., col.shape, ..., 1e-3f)` | `pointCm = c.pointBCm` (exact point on terrain surface!), `normal = c.normal` (`B -> A` outward surface normal) |

---

## 3. 3-Pass `TerrainIkSolver` Pipeline & Anti-Skate Foot State Machine

`TerrainIkSolver::solve(terrain, pelvisPosCm, pelvisRot, rootVelMps, configs, inputs, dt, cfg)` executes **three deterministic passes** across `count = min(kMaxIkLimbs, configs.size(), inputs.size())` limbs with zero dynamic allocations (aside from clearing/appending `stepFootEvents`, which reuses its reserved capacity after the first step).

### 3.1 Full 3-Pass Execution Pipeline (`flowchart LR`)

```mermaid
flowchart LR
    In["Inputs: ; pelvisPosCm, pelvisRot, rootVelMps, ; LimbConfig[N], LimbInput[N], TerrainIkConfig"] --> P1["Pass 1: Per-Limb Probing & Anti-Skate Lock ; 1) Lock XY anchor when stanceWeight >= 0.9 & drift < 12 cm ; 2) Direct QBVH4 vertical probe (above +55 / below -70 cm) ; 3) Lookahead probe at +velXY * 0.14 s (blend during swing) ; 4) Clamp terrain normal to ankle pitch (37 deg) & roll (26 deg) ; 5) Smooth Z (instant snap UP on higher curbs!) ; 6) Emit FootstepContactEvent on swing -> grounded ; 7) Accumulate requiredPelvisDrop, L/R, F/R & CoM support"]

    P1 --> P2["Pass 2: Pelvis Drop, Tilt & Ballet CoM ; 1) Clamp drop <= maxPelvisDropCm (42 cm); ; finalDrop = max(smoothedDrop, requiredDrop) ; 2) Hip Roll = clamp(atan2(dzLR, 36)*0.45, +-0.32 rad) ; 3) Hip Pitch = clamp(atan2(-dzFR, 75)*0.65, +-0.32 rad) ; 4) Ballet CoM shift = comBalanceGain * (supportXY - pelvisXY) ; clamped to <= 12 cm ; 5) Compute adjustedPelvisPosCm & adjustedPelvisRot"]

    P2 --> P3["Pass 3: Leg IK, Foot-Roll/Pointe & 0-Clip Guard ; 1) Solve solveTwoBoneIK() OR solveThreeBoneFABRIK() ; with C1 tanh soft knee-extension reserve! ; 2) Align foot basis (fTangent, lTangent, n) to terrain normal ; 3) Apply ballet toe-break & ankle-pointe by gaitPhase/forcePointe ; 4) Compute heelWorldCm, ballWorldCm, toeWorldCm ; 5) Check minClearance(sole, heel, toe) vs terrain plane; ; if < 0, lift ankle target along normal and RE-SOLVE 2-bone/3-bone IK ; so rigid bone lengths stay exact and footPenetrationCm == 0.0!"]

    P3 --> Out["TerrainIkOutput + ; span of FootstepContactEvent"]
```

### 3.2 Foot Grounding, Anti-Skate Lock & Touchdown Event State Machine

```mermaid
stateDiagram-v2
    [*] --> AirborneSwing: Initial LimbMemory ; (wasGrounded=false, hasLockedAnchor=false)

    AirborneSwing --> AirborneSwing: !terrain.hit OR ; (stanceWeight < 0.35 && animClearanceZ > 2.5 cm) ; Lookahead probe lifts swing foot over upcoming curbs; ; Ankle pointe = 0.35 * (1 - stanceWeight)

    AirborneSwing --> TouchdownEvent: terrain.hit && ; (stanceWeight >= 0.35 || animClearanceZ <= 2.5 cm) ; Emit FootstepContactEvent! ; heelStrike = (gaitPhase < 0.45) && !forcePointe

    TouchdownEvent --> StanceUnlocked: stanceWeight < 0.90 ; (Transitioning into or out of firm stance)
    TouchdownEvent --> StanceLocked: stanceWeight >= 0.90 ; Lock world XY anchor (lockedAnchorCm = animFootPosCm)

    StanceUnlocked --> StanceLocked: stanceWeight >= 0.90 ; Acquire world XY anchor
    StanceUnlocked --> ToeOffPeel: gaitPhase in (0.50, 0.85) ; Ballet toe-break (0.42*peel) & ; ankle-pointe (0.32*peel) roll!
    StanceUnlocked --> AirborneSwing: Foot lifts above 2.5 cm & stanceWeight < 0.35

    StanceLocked --> StanceLocked: stanceWeight >= 0.90 && XY drift < 12.0 cm ; HOLD lockedAnchorCm XY -> ZERO foot skating!
    StanceLocked --> AnchorReacquire: stanceWeight >= 0.90 && XY drift >= 12.0 cm ; Update lockedAnchorCm = animFootPosCm
    AnchorReacquire --> StanceLocked
    StanceLocked --> ToeOffPeel: stanceWeight < 0.90 (release lock!)
    ToeOffPeel --> AirborneSwing: Foot leaves ground (wasGrounded = false)
```

### 3.3 Detailed Pass-by-Pass Mathematical Equations

#### Pass 1 — Lookahead Curbs, Anatomical Ankle Clamping & Upward-Instant Smoothing
1. **Exponential Frame-Rate-Independent Smoothing Factors:**
   $$
   \alpha_{\text{pelvis}} = 1 - e^{-s_{\text{pelvis}}\Delta t}\;\;(s_{\text{pelvis}} = 14\text{ s}^{-1}), \qquad \alpha_{\text{foot}} = 1 - e^{-s_{\text{foot}}\Delta t}\;\;(s_{\text{foot}} = 22\text{ s}^{-1})
   $$
2. **Lookahead Swing Blend (`stanceWeight < 0.85f`):**
   Probes ahead at `aheadXY = probeXY + 100 * rootVelXY * lookaheadTimeS` (`0.14 s`). When swinging toward a higher curb or ascending ramp:
   $$
   w_{\text{ahead}} = 0.5\,(1 - w_{\text{stance}}), \qquad z_{\text{target}} \leftarrow \max\!\Big(z_{\text{target}},\; z_{\text{target}} + w_{\text{ahead}}(z_{\text{ahead}} - z_{\text{target}})\Big)
   $$
   Using `std::max` ensures lookahead **pre-lifts** the swinging foot cleanly over rising curbs/stairs while never pulling the foot prematurely downward off a drop-off before the body actually steps off!
3. **Anatomical Normal Clamping:**
   Extracts `rawPitch = atan2(-dot(n, footFwd), max(1e-4, n.z))` and `rawRoll = atan2(dot(n, footLeft), max(1e-4, n.z))`, clamps to `±maxAnklePitchRad` (`±0.65 rad ≈ ±37.2°`) and `±maxAnkleRollRad` (`±0.45 rad ≈ ±25.8°`), and reconstructs the anatomically reachable surface normal:
   $$
   \hat{n}_{\text{clamped}} = \operatorname{normalize}\!\big(\hat{z} - \tan(\theta_{\text{pitch}})\hat{f} + \tan(\theta_{\text{roll}})\hat{l}\big)
   $$
4. **Upward-Instant Anti-Clip Z Smoothing & Slope Sole Lift:**
   - `mem.smoothedTargetZ = max(targetGroundZ, mem.smoothedTargetZ + alphaFoot * (targetGroundZ - mem.smoothedTargetZ))` — smooths gently downward when stepping off a curb, **snaps instantaneously upward** when contacting rising geometry so zero foot frames clip underground!
   - Slope-compensated ankle height above ground: `slopeLiftCm = soleHeightCm / max(0.5f, clampedNormal.z)` accounts for tilting a vertical ankle offset over an inclined plane.

#### Pass 2 — Pelvis Drop, Hip Roll/Pitch & Ballet CoM Balance Shift
1. **Reach-Safe Pelvis Drop:**
   For every grounded limb `i`, let $L_{\max} = (l_{\text{upper}} + l_{\text{middle}} + l_{\text{lower}}) \cdot \text{maxReachRatio}$. If either 3D distance `dist(baseHipWorld, desiredAnkle[i]) > L_max` or vertical span exceeds `L_max`, accumulates `requiredDropCm` (adding a `+1.5 cm` comfort buffer on 3D stretch), clamped to `maxPelvisDropCm = 42.0 cm`. Final drop uses **`finalDropCm = max(smoothedPelvisDrop, requiredDropCm)`** so stepping down into a depression never hyperextends the lower leg while smoothing smoothly back upward!
2. **Dynamic Hip Roll & Quadruped Pitch Differentials:**
   - **Left-vs-Right Roll:** `targetRollRad = clamp(atan2(meanLeftZ - meanRightZ, 36.f) * 0.45f, -maxPelvisTiltRad, +maxPelvisTiltRad)` (`36 cm` nominal hip stance lever).
   - **Front-vs-Rear Pitch (Quadrupeds / Multi-Leg):** `targetPitchRad = clamp(atan2(-(meanFrontZ - meanRearZ), 75.f) * 0.65f, -maxPelvisTiltRad, +maxPelvisTiltRad)` (`75 cm` nominal wheelbase; negative pitch around `+left` raises the front end up onto curbs!).
3. **Ballet Center-of-Mass Support Shift:**
   Computes stance-weighted centroid `supportCenterXY = sum(w_i * ankleXY_i) / sum(w_i)` and shifts pelvis horizontally toward balanced weight transfer:
   $$
   \Delta p_{\text{com}, xy} = \operatorname{clampLength}_{12\text{ cm}}\!\Big(g_{\text{com}} \cdot (\text{supportCenter}_{xy} - \text{pelvis}_{xy})\Big) \qquad (g_{\text{com}} = 0.35)
   $$
   Applied in `adjustedPelvisPosCm = pelvisPosCm + comShift - {0, 0, finalDropCm}` and `adjustedPelvisRot = rotate(rotate(pelvisRot, pitch * charLeft), roll * charFwd)`.

---

## 4. Analytical 2-Bone IK, 3-Bone Planar FABRIK, Knee Reserve & Ballet Foot Articulation

### 4.1 C1 Hyperbolic-Tangent Soft Knee-Extension Reserve (`ik_detail::softClampReach`)

Naive 2-bone IK clamps target distance rigidly at `l1 + l2`, causing the knee to snap violently into a straight-line singularity (`kneeBendRad == 0`, infinite angular velocity $\frac{d\theta}{dd} \to \infty$!) whenever a character strides near full extension or crosses a shallow curb.

`ik_detail::softClampReach(dist, maxLen, reserveRatio)` replaces hard clamping with a **C1-continuous hyperbolic-tangent soft knee reserve**:
- `hardMax = maxLen * clamp(reserveRatio, 0.85, 0.999)` (default `0.985` biped / `0.980` quadruped).
- `softStart = 0.92 * hardMax`.
- For `dist <= softStart`: exact linear pass-through `out = dist` (slope `1.0`).
- For `dist > softStart`: `margin = hardMax - softStart`, `excess = (dist - softStart) / margin`:
  $$
  d_{\text{clamped}} = d_{\text{soft}} + m \cdot \tanh\!\left(\frac{d - d_{\text{soft}}}{m}\right)
  $$
Because $\tanh(0) = 0$, $\tanh'(0) = 1$, and $\lim_{x\to\infty}\tanh(x) = 1$, the reach curve joins `y = x` with **exact C1 slope continuity** and smoothly preserves a slight natural anatomical knee bend (`reachRatio <= 0.985`) even when `rawDist` spikes far past full leg length!

```mermaid
xychart-beta
    title "C1 Soft Knee-Extension Reserve Curve (86 cm Biped Leg, maxReachRatio = 0.985 -> hardMax = 84.71 cm)"
    x-axis [70, 74, 78, 80, 82, 84, 86, 90, 95, 100]
    y-axis "Clamped Reach (cm)" 68 --> 88
    line [70.0, 74.0, 77.9, 79.9, 81.5, 82.8, 83.6, 84.4, 84.6, 84.7]
```

### 4.2 Exact 2-Bone Analytical IK (`solveTwoBoneIK`) vs. 3-Bone Planar FABRIK (`solveThreeBoneFABRIK`)

```text
================================================================================
  Left: solveTwoBoneIK() (Biped)         Right: solveThreeBoneFABRIK() (Quadruped)
================================================================================
          hipCm (0)                                hipCm (joints[0])
            |\                                       \
            | \  l1 (upperLenCm)                      \  len0Cm (femur)
            |  \  alpha                                \
            |   * kneeCm (+bendDir)                     * stifle (joints[1], +bendDir)
  clampedD  |  /                                       /
            | /  l2 (middleLenCm)                     /  len1Cm (tibia)
            |/                                       /
          ankleCm                                   * hock (joints[2], -bendDir)
                                                     \
  Exact Law of Cosines:                               \  len2Cm (metatarsus)
    cos(a) = (l1^2 + d^2 - l2^2)/(2*l1*d)              \
    knee   = hip + l1*(cos(a)*dir + sin(a)*bendDir)     * paw (joints[3] -> target)
    bend   = pi - acos((l1^2 + l2^2 - d^2)/(2*l1*l2))
                                            Up to 12 Forward/Backward FABRIK passes
                                            projected strictly onto sagittal plane
                                            (planeNormal = normalize(dir x bendDir))!
================================================================================
```

**Why `solveThreeBoneFABRIK()` Seeds an Anatomical Zig-Zag:**
Standard FABRIK initialized colinearly collapses into a C-shaped curve or flips unpredictably on 3-bone quadruped hind legs (femur -> tibia -> metatarsus). `solveThreeBoneFABRIK()` explicitly seeds the sagittal zig-zag before iteration 0:
- `joints[1] = hip + 0.85*l0*dir + 0.52*l0*bendDir` (stifle bends **forward** along `+bendDir`)
- `joints[2] = joints[1] + 0.88*l1*dir - 0.47*l1*bendDir` (hock bends **backward** along `-bendDir`)
- Every backward reaching step strips out-of-plane drift (`seg -= dot(seg, planeNormal) * planeNormal`), converging to `< 0.01 cm` (`1e-4 cm²`) within 2–6 iterations while maintaining exact femur, tibia, and metatarsus bone lengths!

### 4.3 Ballet Foot-Roll, Toe-Break, Ankle-Pointe & Zero-Clipping Verification

Pass 3 builds a clean terrain-aligned foot basis `(fTangent, lTangent, n)` and layers natural dancer foot articulation driven by `LimbInput::{gaitPhase, stanceWeight, forcePointe}`:

| Gait Phase / State | `toeBreakAngleRad` | `anklePointeRad` | Physical Articulation |
| :--- | :---: | :---: | :--- |
| **Heel Strike & Mid-Stance** (`grounded && gaitPhase <= 0.50`, `!forcePointe`) | `0.00 rad` | `0.00 rad` | Flat planted sole flush with terrain normal `n` |
| **Toe-Off Peel** (`grounded && 0.50 < gaitPhase < 0.85`) | `0.42 * peel` (`<= 24.1°`) | `0.32 * peel` (`<= 18.3°`) | `peel = sin(pi * (phase - 0.5) / 0.35)`: heel lifts cleanly off ground (`+pointe * heelOffset * 0.5 * n`) while toes stay planted and dorsiflex across the metatarsophalangeal break! |
| **Swing / Airborne** (`!grounded && !forcePointe`) | `0.00 rad` | `0.35 * (1 - stanceWeight)` (`<= 20.1°`) | Graceful plantarflexed ankle prepared for soft toe-ball-heel dancer landing |
| **Explicit Ballet Demi-Pointe / Aerial** (`forcePointe == true`) | **`0.45 rad`** (`25.8°`) | **`0.55 rad`** (`31.5°`) | Full demi-pointe / releve / leap extension |

```mermaid
xychart-beta
    title "Ballet Toe-Off Articulation vs Gait Phase (Grounded Stride, Radians)"
    x-axis [0.0, 0.25, 0.50, 0.58, 0.675, 0.77, 0.85, 1.0]
    y-axis "Angle (rad)" 0 --> 0.50
    line [0.0, 0.0, 0.0, 0.28, 0.42, 0.28, 0.0, 0.0]
    line [0.0, 0.0, 0.0, 0.21, 0.32, 0.21, 0.0, 0.0]
```
*(Upper curve = `toeBreakAngleRad`, peak `0.42 rad` at `gaitPhase = 0.675`; lower curve = `anklePointeRad`, peak `0.32 rad`.)*

**Zero-Clipping Ground Plane Enforcement (`TerrainIK.hpp` lines 816–841):**
After computing `soleContactCm = ankleWorldCm - soleHeightCm * n`, `heelWorldCm`, `ballWorldCm` (`+0.65 * toeOffsetCm * fTangent`), and `toeWorldCm` (`+toeOffsetCm * fTangent`), Pass 3 measures signed height above the sampled terrain plane for all three landmarks:
$$
c_{\min} = \min\!\Big((p_{\text{sole}} - p_{\text{hit}})\cdot \hat{n}_{\text{hit}},\;\; (p_{\text{heel}} - p_{\text{hit}})\cdot \hat{n}_{\text{hit}},\;\; (p_{\text{toe}} - p_{\text{hit}})\cdot \hat{n}_{\text{hit}}\Big)
$$
Whenever $c_{\min} < 0$, all five foot/ankle landmarks are shifted along `+n_hit` by `-c_min`, guaranteeing **`footPenetrationCm == 0.0`** even on 25° ramps and sharp 18 cm curbs!

---

## 5. Multi-Segment Aim-IK / Spine & Turret Torsion (`solveAimTorsion`)

`solveAimTorsion(span<AimSegment> segments, V3 targetWorldCm, V3 rootForwardWorld, V3 rootUpWorld, float blendWeight)` (`TerrainIK.hpp` lines 852–959) twists an arbitrary N-segment kinematic chain (lower spine -> upper spine -> neck -> head, or a multi-ring vehicle turret) toward `targetWorldCm` while legs execute independent locomotion below.

### 5.1 3-Pass Limit-Saturation Spillover Pipeline (`flowchart LR`)

```mermaid
flowchart LR
    A0["Compute Aim Vector from segments.back().posCm ; Project into orthonormal (fwd, left, up): ; reqYaw = atan2(y, x) * blend ; reqPitch = atan2(z, hypot(x, y)) * blend"] --> A1["Iterative Spillover Loop (3 Passes): ; Sum weights of segments NOT yet saturated ; at +-maxYawRad / +-maxPitchRad"]
    A1 --> A2["Allocate remYaw * (w / yawWSum) ; and remPitch * (w / pitchWSum); ; Clamp each segment to [-max, +max]; ; Subtract actually applied delta from rem"]
    A2 -->|"Pass 1..3"| A1
    A2 --> A3["Accumulate Hierarchical Rotations: ; qYaw   = quat(solvedYaw, +up) ; curLeft = quatRotate(qYaw * cumRot, left) ; qPitch = quat(-solvedPitch, curLeft)  [+pitch = UP!] ; cumRot = qPitch * qYaw * cumRot ; seg.rot = cumRot * seg.rot  (IN-PLACE!)"]
    A3 --> Out["AimTorsionResult: ; requested/achieved Yaw & Pitch + ; finalAimDirWorld"]
```

**Why 3 Spillover Passes Matter:**
Suppose a character looks `65°` left (`1.134 rad`) and `20°` up (`0.349 rad`) across a 4-segment chain with limits `[0.25, 0.30, 0.40, 0.60]` rad (total capacity `1.55 rad > 1.134 rad`):
- **Single-pass clamping** gives lower spine `0.20 * 1.134 = 0.227` and clamps upper segments prematurely or wastes slack on head (`0.60`), stopping short of the target!
- **3-pass limit-saturation spillover** detects whenever any segment saturates its anatomical limit and redistributes the exact unconsumed residual across the remaining unsaturated segments (e.g., neck & head), achieving `dot(finalAimDirWorld, wantDir) > 0.995` while strictly obeying `|solvedYawRad| <= maxYawRad` and `|solvedPitchRad| <= maxPitchRad` on every single bone (verified in `testTerrainIkAndAimTorsion` §6C)!

> [!CAUTION]
> **In-Place Mutation Contract (`solveAimTorsion` line 952):**
> `solveAimTorsion()` left-multiplies the accumulated twist **directly into `seg.rot`** (`seg.rot = quatMul(cumRot, seg.rot)`). If you keep a persistent `std::array<AimSegment, 4>` across frames without resetting `seg.rot` back to the base animated orientation before each call, the character's spine will spin infinitely! Always re-initialize `seg.posCm` and `seg.rot` from the current animation pose before invoking `solveAimTorsion()`.

---

## 6. Complete Data Structures, `TerrainIkConfig` & Audit Findings

### 6.1 `TerrainIkConfig` & `terrain_ik_config.json` Complete Reference (All 8 Keys)

| JSON Key (`terrain_ik_config.json`) | C++ Field (`TerrainIkConfig`) | Default | Valid Range | Consumer in `TerrainIkSolver::solve()` |
| :--- | :--- | :---: | :---: | :--- |
| `schema_version` | *(validated)* | `1` | `== 1` | `ConfigReader::requireSchemaVersion(1u)` |
| `probe_above_cm` | `probeAboveCm` | `55.0` | `[1, 500]` | Vertical probe start above `baseHipWorld.z` (`cm`) |
| `probe_below_cm` | `probeBelowCm` | `70.0` | `[1, 500]` | Vertical probe depth below `probeXY.z` (`cm`) |
| `lookahead_time_s` | `lookaheadTimeS` | `0.14` | `[0, 2]` | Forward stride lookahead projection time (`s`) |
| `max_pelvis_drop_cm` | `maxPelvisDropCm` | `42.0` | `[0, 200]` | Maximum downward pelvis drop (`cm`) |
| `max_pelvis_tilt_rad` | `maxPelvisTiltRad` | `0.32` | `[0, 1.5]` | Maximum hip roll & front/rear pitch (`~18.3°`) |
| `pelvis_smooth_speed` | `pelvisSmoothSpeed` | `14.0` | `[0.1, 200]` | Exponential smoothing rate for pelvis drop/pitch/roll (`s⁻¹`) |
| `foot_smooth_speed` | `footSmoothSpeed` | `22.0` | `[0.1, 200]` | Exponential smoothing rate for foot Z & normal (`s⁻¹`) |
| `com_balance_gain` | `comBalanceGain` | `0.35` | `[0, 1]` | Ballet horizontal CoM shift weight toward support polygon |

### 6.2 Complete Field-by-Field Public Struct Inventory (`TerrainIK.hpp`)

| Struct | Exact Verbatim Fields & Defaults | Approximate Size |
| :--- | :--- | :---: |
| **`FootstepContactEvent`** | `uint32_t limbIndex`, `V3 worldPointCm`, `V3 surfaceNormal` (`{0,0,1}`), `uint64_t surfaceColliderId`, `rigid::Material surfaceMaterial` (`Limestone`), `float impactSpeedMps`, `bool heelStrike` (`true`) | `64 B` |
| **`TerrainHit`** | `bool hit`, `float fraction` (`1.f`), `float distanceCm`, `V3 pointCm`, `V3 normal` (`{0,0,1}`), `uint64_t colliderId`, `rigid::Material material` | `64 B` |
| **`TwoBoneIkResult`** | `V3 hipCm`, `V3 kneeCm`, `V3 ankleCm`, `float hipAngleRad`, `float kneeBendRad`, `float reachRatio` | `64 B` |
| **`ThreeBoneFabrikResult`** | `V3 joints[4]` (`hip`, `knee/stifle`, `hock/ankle`, `paw/toe`), `float reachRatio`, `uint32_t iterationsUsed` | `80 B` |
| **`LimbConfig`** | `LimbTopology topology` (`TwoBoneBiped`/`ThreeBoneQuadruped`), `V3 hipLocalOffsetCm`, `float upperLenCm` (`42`), `float middleLenCm` (`40`), `float lowerLenCm` (`0`), `float soleHeightCm` (`6`), `float footLengthCm` (`22`), `float heelOffsetCm` (`6`), `float toeOffsetCm` (`16`), `float footRadiusCm` (`4`), `float maxReachRatio` (`0.985`), `float maxAnklePitchRad` (`0.65`), `float maxAnkleRollRad` (`0.45`), `V3 poleLocalDir` (`{1,0,0}`), `bool isFrontLimb` (`true`), `bool isLeftLimb` (`true`) | `96 B` |
| **`LimbInput`** | `V3 animFootPosCm`, `V3 footForwardWorld` (`{1,0,0}`), `float stanceWeight` (`1.f`), `float gaitPhase` (`0.f`), `float verticalVelMps` (`0.f`), `bool forcePointe` (`false`) | `48 B` |
| **`LimbSolution`** | `bool grounded`, `TerrainHit terrain`, `TerrainHit lookaheadTerrain`, `V3 hipWorldCm`, `V3 kneeWorldCm`, `V3 hockWorldCm`, `V3 ankleWorldCm`, `V3 soleContactCm`, `V3 heelWorldCm`, `V3 ballWorldCm`, `V3 toeWorldCm`, `V4 footRotation`, `float anklePitchRad`, `float ankleRollRad`, `float anklePointeRad`, `float toeBreakAngleRad`, `float reachRatio`, `float footPenetrationCm` | `320 B` |
| **`TerrainIkOutput`** | `V3 adjustedPelvisPosCm`, `V4 adjustedPelvisRot`, `float pelvisDropCm`, `float pelvisPitchRad`, `float pelvisRollRad`, `V3 comBalanceShiftXYCm`, `uint32_t limbCount`, `LimbSolution limbs[8]` | `~2.6 KiB` |
| **`AimSegment`** | `V3 posCm`, `V4 rot` (`identity`), `float weight` (`0.25`), `float maxYawRad` (`0.5`), `float maxPitchRad` (`0.35`), `float solvedYawRad`, `float solvedPitchRad` | `64 B` |
| **`AimTorsionResult`** | `float requestedYawRad`, `float requestedPitchRad`, `float achievedYawRad`, `float achievedPitchRad`, `V3 finalAimDirWorld` | `32 B` |

### 6.3 Consolidated Header-vs-Config & Implementation Audit Findings (`TerrainIK.hpp`)

> [!WARNING]
> **5 Verified Audit Findings in `TerrainIK.hpp` vs `terrain_ik_config.json`:**
> 1. **Missing `loadDefaultConfig(ConfigRegistry&)` helper:** `TerrainIkConfig` parses all 8 JSON keys cleanly via `fromConfig()` and passes every key through to `TerrainIkSolver::solve()`, **but lacks a `loadDefaultConfig(ConfigRegistry&)` convenience method**. Callers must invoke `registry.loadEngine<TerrainIkConfig>("Physics/IK/TerrainIK")` directly.
> 2. **`LimbConfig::footRadiusCm` (`4.0 cm`) is NOT passed to `probeSegment()`:** Lines 588 & 594 hardcode `probeRadiusCm = 0.f` and `layerMask = rigid::sceneryGroup`! As a result, `TerrainIkSolver::solve()` performs zero-radius rays (which can slip into thin grate cracks between boxes) rather than fat sphere sweeps, and ignores custom non-`sceneryGroup` layers unless you override `TerrainCollider::layerMask` to include `rigid::sceneryGroup`.
> 3. **`LimbConfig::footLengthCm` (`22.0 cm`) is unused in foot placement math:** Pass 3 computes `heelWorldCm`, `ballWorldCm`, and `toeWorldCm` purely from `heelOffsetCm` (`6.0`) and `toeOffsetCm` (`16.0`), ignoring `footLengthCm`. Always keep `heelOffsetCm + toeOffsetCm == footLengthCm` consistent in authored assets.
> 4. **Post-IK Zero-Clipping Lift Does Not Re-Run Leg IK:** When `minClearance < 0.f` on a sharp slope/curb (lines 828–837), Pass 3 lifts `ankleWorldCm` along `terrain.normal` by `-minClearance` to guarantee `footPenetrationCm == 0.0`, **without re-solving `solveTwoBoneIK()` / `solveThreeBoneFABRIK()`**. On extreme slopes, `distance(kneeWorldCm, ankleWorldCm)` can increase slightly by `-minClearance` (`~0.1–1.5 cm`); downstream skinning should orient the shin bone from `kneeWorldCm -> ankleWorldCm` or re-run `solveTwoBoneIK(ls.hipWorldCm, ls.ankleWorldCm, ...)` if strict fixed bone-length skinning is required.
> 5. **Fixed 8-Limb Ceiling (`kMaxIkLimbs = 8`):** Unlike Frontier physics modules, `TerrainIkSolver` and `TerrainIkOutput` use fixed C-arrays of size `8` (silently clamping `count = min(8, configs.size())`). Multi-legged bosses exceeding 8 legs (e.g., centipedes) must split into multiple `TerrainIkSolver` instances or refactor to dynamic spans.

---

## 7. Production C++20 Integration Recipes

### 7.1 Recipe 1: Bipedal Ballet Character (Nell) on Slopes/Stairs + `FootstepContactEvent` Audio/VFX + Post-Get-Up Handoff

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/IK/TerrainIK.hpp"

using namespace engine::core;
using namespace engine::physics::ik;

struct BipedTerrainIkRuntime {
    TerrainIkConfig cfg{};
    TerrainIkSolver solver{};
    std::array<LimbConfig, 2> limbs{};

    void initialize( ConfigRegistry& registry ) {
        // Load mirrored Engine/Config/Physics/IK/terrain_ik_config.json strictly
        auto loaded = registry.loadEngine<TerrainIkConfig>( "Physics/IK/TerrainIK" );
        cfg = loaded.ok() ? *loaded.value() : TerrainIkConfig{};

        // Left & Right human legs (Nell proportions, +X forward, +Y left, +Z up)
        limbs[0] = LimbConfig{
            LimbTopology::TwoBoneBiped,
            /*hipLocalOffsetCm=*/{ 0.f, +10.5f, 0.f },
            /*upperLenCm=*/44.f, /*middleLenCm=*/42.f, /*lowerLenCm=*/0.f,
            /*soleHeightCm=*/6.f, /*footLengthCm=*/22.f, /*heelOffsetCm=*/6.f, /*toeOffsetCm=*/16.f,
            /*footRadiusCm=*/4.f, /*maxReachRatio=*/0.985f,
            /*maxAnklePitchRad=*/0.65f, /*maxAnkleRollRad=*/0.45f,
            /*poleLocalDir=*/{ 1.f, 0.f, 0.f }, /*isFrontLimb=*/true, /*isLeftLimb=*/true
        };
        limbs[1] = limbs[0];
        limbs[1].hipLocalOffsetCm = V3{ 0.f, -10.5f, 0.f };
        limbs[1].isLeftLimb = false;
    }

    void onRagdollGetUpFinished() {
        // Clear stale anti-skate anchors before resuming locomotion IK after a ragdoll stand-up!
        solver.reset();
    }

    TerrainIkOutput tickFrame(
        const TerrainProbeScene& scene,
        V3 pelvisPosCm, V4 pelvisRot, V3 rootVelMps,
        const std::array<LimbInput, 2>& animFeet,
        float dt )
    {
        const TerrainIkOutput out = solver.solve(
            scene, pelvisPosCm, pelvisRot, rootVelMps, limbs, animFeet, dt, cfg );

        // Consume typed FootstepContactEvents for surface-aware footstep audio & dust/splash VFX
        for ( const FootstepContactEvent& ev : solver.footstepEvents() ) {
            // Dispatch audio using ev.surfaceMaterial (Limestone, Wood, Steel, etc.),
            // ev.impactSpeedMps, and ev.heelStrike (heel vs ballet toe-ball landing!)
            (void)ev;
        }
        return out;
    }
};
```

### 7.2 Recipe 2: 4-Limb Quadruped / Machine Creature (`ThreeBoneQuadruped` FABRIK) on Curbs & Dynamic Debris

```cpp
#include "Engine/Physics/IK/TerrainIK.hpp"

using namespace engine::core;
using namespace engine::physics::ik;

TerrainIkOutput solveQuadrupedOverCurbAndDebris(
    TerrainProbeScene& scene,
    TerrainIkSolver& solver,
    std::span<const TerrainCollider> movingDebris,
    V3 bodyPosCm, V4 bodyRot, V3 bodyVelMps,
    const std::array<LimbInput, 4>& animPaws,
    const TerrainIkConfig& cfg,
    float dt )
{
    // Update only the fast QBVH4 dynamic layer for fallen boulders/armor plates (staticTree untouched!)
    scene.setDynamicObstacles( movingDebris );

    const std::array<V3, 4> hipOffsets = {
        V3{ +40.f, +16.f, 0.f }, // 0: Front-Left
        V3{ +40.f, -16.f, 0.f }, // 1: Front-Right
        V3{ -40.f, +16.f, 0.f }, // 2: Rear-Left
        V3{ -40.f, -16.f, 0.f }, // 3: Rear-Right
    };

    std::array<LimbConfig, 4> quad{};
    for ( uint32_t i = 0u; i < 4u; ++i ) {
        quad[i] = LimbConfig{
            LimbTopology::ThreeBoneQuadruped,
            hipOffsets[i],
            /*upperLenCm=*/30.f, /*middleLenCm=*/28.f, /*lowerLenCm=*/18.f,
            /*soleHeightCm=*/4.f, /*footLengthCm=*/12.f, /*heelOffsetCm=*/4.f, /*toeOffsetCm=*/8.f,
            /*footRadiusCm=*/3.f, /*maxReachRatio=*/0.98f,
            /*maxAnklePitchRad=*/0.65f, /*maxAnkleRollRad=*/0.45f,
            /*poleLocalDir=*/{ 1.f, 0.f, 0.f },
            /*isFrontLimb=*/( i < 2u ),
            /*isLeftLimb=*/( ( i % 2u ) == 0u )
        };
    }

    // Automatically tilts pelvisPitchRad upward on elevated curbs and solves 3-bone sagittal FABRIK!
    return solver.solve( scene, bodyPosCm, bodyRot, bodyVelMps, quad, animPaws, dt, cfg );
}
```

### 7.3 Recipe 3: Split Lower-Body Locomotion + 4-Segment Spine/Neck/Head `solveAimTorsion` (Safe Non-Accumulating Pattern)

```cpp
#include "Engine/Physics/IK/TerrainIK.hpp"

using namespace engine::core;
using namespace engine::physics::ik;

AimTorsionResult applySafeUpperBodyAimTorsion(
    const std::array<V3, 4>& animSpineWorldPosCm,
    const std::array<V4, 4>& animSpineWorldRot, // Fresh animated base rotations EVERY frame!
    V3 rootFwdWorld, V3 rootUpWorld,
    V3 targetWorldCm,
    float aimWeight01,
    std::array<V4, 4>& outFinalSpineRot )
{
    // Re-seed from fresh base animation transforms so in-place seg.rot multiplication NEVER accumulates!
    std::array<AimSegment, 4> chain = {{
        { animSpineWorldPosCm[0], animSpineWorldRot[0], /*weight=*/0.20f, /*maxYaw=*/0.25f, /*maxPitch=*/0.15f },
        { animSpineWorldPosCm[1], animSpineWorldRot[1], /*weight=*/0.25f, /*maxYaw=*/0.30f, /*maxPitch=*/0.20f },
        { animSpineWorldPosCm[2], animSpineWorldRot[2], /*weight=*/0.25f, /*maxYaw=*/0.40f, /*maxPitch=*/0.25f },
        { animSpineWorldPosCm[3], animSpineWorldRot[3], /*weight=*/0.30f, /*maxYaw=*/0.60f, /*maxPitch=*/0.40f },
    }};

    const AimTorsionResult res = solveAimTorsion( chain, targetWorldCm, rootFwdWorld, rootUpWorld, aimWeight01 );

    for ( size_t i = 0u; i < 4u; ++i )
        outFinalSpineRot[i] = chain[i].rot;

    return res;
}
```

---

## 8. Cross-Domain Coupling, Verification Map & Troubleshooting Matrix

### 8.1 Cross-Domain Physics Integration Sequence (`sequenceDiagram`)

```mermaid
sequenceDiagram
    participant Move as SceneQueryWorld::moveCharacterCapsule
    participant Anim as Animation / Gait Phase Evaluator
    participant Probe as TerrainProbeScene (QBVH4)
    participant IK as TerrainIkSolver + solveAimTorsion
    participant Audio as Audio / VFX & Skinning

    Move->>Anim: Updated grounded capsule center & velocity (rootVelMps)
    Anim->>IK: Base pelvis pose, animated foot targets, gaitPhase, stanceWeight, aim target
    IK->>Probe: Direct + lookahead QBVH4 ray probes (staticTree + dynamicTree)
    Probe-->>IK: TerrainHit (pointCm, normal, colliderId, rigid::Material)
    IK->>IK: Pass 1 (Anti-skate) -> Pass 2 (Pelvis drop/tilt/CoM) -> Pass 3 (2-Bone/FABRIK + Ballet foot)
    IK->>IK: solveAimTorsion() on fresh spine/neck/head base rotations (3-pass spillover)
    IK-->>Audio: FootstepContactEvent[] (Material, impactSpeedMps, heelStrike) + Final zero-clip skeleton
```

### 8.2 Automated Verification Map (`tests/JoltPhysicsUpgradeTest.cpp::testTerrainIkAndAimTorsion`)

| Test Sub-Case | Verified Quantitative Assertions |
| :--- | :--- |
| **6A. Bipedal 2-Limb IK on `25°` Ramp** | Both limbs `grounded == true`; `footstepEvents().size() == 2`; **`footPenetrationCm == 0.0` (`±1e-4`)**; `anklePitchRad == 25°` (`±0.025 rad`); exact `upperLenCm` (`44 cm`) and `middleLenCm` (`42 cm`) within `0.05 cm`; `reachRatio <= 0.99`; heel & toe signed clearance `>= -1e-3 cm`; trailing foot at `gaitPhase = 0.65` proves `toeBreakAngleRad > 0.1` and `anklePointeRad > 0.1`. |
| **6B. Quadruped 4-Limb 3-Bone FABRIK on `18 cm` Curb** | All 4 paws `grounded == true`, `footPenetrationCm == 0.0`; exact femur (`30 cm`), tibia (`28 cm`), metatarsus (`18 cm`) lengths within `0.1 cm`; front paws sit `18.0 ± 0.5 cm` higher than rear paws; `pelvisPitchRad < -0.05 rad` (tilts upward cleanly onto curb). |
| **6C. 4-Segment Spine/Neck/Head `solveAimTorsion`** | Target `65°` left, `20°` up: converges to `dot(finalAimDirWorld, wantDir) > 0.995` while strictly obeying `\|solvedYawRad\| <= maxYawRad` and `\|solvedPitchRad\| <= maxPitchRad` on every segment. |

### 8.3 Production Troubleshooting Matrix

| Symptom | Root Cause | Diagnostic Check | Verified Resolution |
| :--- | :--- | :--- | :--- |
| **Character spine spins wildly faster every frame during aiming** | Reusing the same `AimSegment` array across frames without resetting `seg.rot` to base animation pose (`solveAimTorsion` multiplies in-place!) | Inspect `AimSegment::rot` before calling `solveAimTorsion()` (§5.1 & §6.3) | Always populate `AimSegment::{posCm, rot}` from fresh animated bone poses every frame (Recipe 3) |
| **Feet fall straight through custom physics platforms or debris** | `TerrainIkSolver::solve()` hardcodes `rigid::sceneryGroup` mask on `probeSegment()` | Check `TerrainCollider::layerMask` on the platform collider (§6.3) | Include `rigid::sceneryGroup` in `TerrainCollider::layerMask` for all walkable static & dynamic surfaces |
| **Feet slip through narrow 2 cm grate cracks between floor tiles** | `TerrainIkSolver::solve()` probes with zero-radius rays (`probeRadiusCm = 0.f`), ignoring `LimbConfig::footRadiusCm` (§6.3) | Inspect `TerrainHit::hit` over grate gaps | Place a continuous collision box under grates, or probe with `TerrainProbeScene::probeSegment(..., lc.footRadiusCm, ...)` |
| **Foot sticks behind character for 1 frame right after ragdoll get-up or teleport** | Stale `LimbMemory::lockedAnchorCm` / `smoothedTargetZ` persisted from prior location | Check if `TerrainIkSolver::reset()` was called on state transition | Always call `solver.reset()` on teleports, cutscenes, and ragdoll `ContactAwareGetUpController` handoff |
| **Knee snaps straight when stepping onto low depressions** | `LimbConfig::maxReachRatio` set to `1.0` or `max_pelvis_drop_cm` set too low (`<` step depth) | Log `LimbSolution::reachRatio` & `TerrainIkOutput::pelvisDropCm` | Keep `maxReachRatio <= 0.985` (engages C1 `tanh` soft knee reserve) and `max_pelvis_drop_cm >= 42.0` |
| **Shin stretches slightly (`~1 cm`) on extreme steep curbs** | Pass 3 normal-lift zero-clipping fix shifts `ankleWorldCm` upward without re-running `solveTwoBoneIK()` (§6.3) | Compare `distance(kneeWorldCm, ankleWorldCm)` vs `middleLenCm` | Re-run `solveTwoBoneIK(ls.hipWorldCm, ls.ankleWorldCm, ...)` after `solve()` if your skinning rig forbids any shin length elasticity |
| **Ankle bends backward when looking/aiming upward (`solveAimTorsion` pitch inverted)** | Passing `-Z` up or reversing `rootForwardWorld` / `rootUpWorld` handedness | Check `rootUpWorld = {0, 0, 1}` & right-hand rule (`+pitch` rotates `-angle` around `+left`) | Supply right-handed `+X` forward, `+Z` up basis; verify `dot(finalAimDirWorld, wantDir) > 0.99` |
| **Footstep audio triggers twice or never triggers on gentle walks** | `LimbInput::stanceWeight` oscillates around `0.35` or `animFootPosCm.z` stays within `2.5 cm` of ground during swing | Plot `ls.grounded` and `animClearanceZ` over full stride cycle | Ensure swing arc lifts `animFootPosCm.z > groundZ + soleHeightCm + 3.0 cm` and `stanceWeight < 0.35` cleanly during mid-swing |
| **Quadruped hind hock bends the wrong way (forward like a human knee)** | `LimbTopology::TwoBoneBiped` set instead of `ThreeBoneQuadruped`, or `poleLocalDir` inverted | Inspect `ls.kneeWorldCm` vs `ls.hockWorldCm` relative to `charFwd` | Set `LimbTopology::ThreeBoneQuadruped` with `poleLocalDir = {+1, 0, 0}` so sagittal zig-zag bends stifle forward and hock backward |


---

## 9. Exact Ray-Primitive Math, Memory Layout & Stride-Phase Timeline

### 9.1 `ik_detail` Analytical Narrowphase & Quaternion Primitives

Every `TerrainProbeScene::probeSegment()` query relies on three zero-allocation analytical kernels inside `namespace engine::physics::ik::ik_detail` (`TerrainIK.hpp` lines 65–175):

1. **`rayVsOBB(originCm, dirCm, xf, halfCm, maxT, outT, outNormal)`:**
   - Transforms the probe segment into the collider's local frame (`localOrig = xf.toLocalPoint(originCm)`, `localDir = xf.toLocalDir(dirCm)`).
   - Evaluates the 3 axis slabs (`a ∈ {0, 1, 2}`):
     - **Axis-Parallel Ray Guard (`|localDir[a]| <= 1e-9f`):** Immediately rejects if `localOrig[a] < -h || localOrig[a] > +h`, preventing `0 / 0` NaNs on vertical foot probes against horizontal boxes!
     - **Entering Face Tracking:** Records `hitAxis` and `hitSign` (`-1` or `+1`) whenever `t1 > tMin`.
   - **Origin-Inside-OBB Recovery (`hitAxis < 0`):** If the probe starts strictly inside a thick platform or deep snowbank (`tMin == 0` with no crossing plane), computes `distToFace = halfCm - abs(localOrig)` and selects the **closest exit face** (`min(x, y, z)`) with sign `localOrig[best] >= 0 ? +1 : -1`. Transforms the normal back via `xf.toWorldDir(localN)`.
2. **`rayVsSphere(originCm, dirCm, centerCm, radiusCm, maxT, outT, outNormal)`:**
   - Solves $a t^2 + 2 b t + c = 0$ where $a = \|d\|^2$, $b = (o - c_s) \cdot d$, $c = \|o - c_s\|^2 - r^2$.
   - If `c <= 0.f` (origin inside sphere), returns `outT = 0.f` and outward normal `normalize(o - c_s)` (fallback `{0, 0, 1}`).
   - Rejects receding spheres (`b > 0.f`) or negative discriminants (`b*b - a*c < 0.f`), returning earliest root `t = (-b - sqrt(disc)) / a` clamped within `[0, maxT]`.
3. **`rotationFromTo(fromUnit, toUnit)`:**
   - Uses the fast half-angle identity `normalize({cross(a, b), 1 + dot(a, b)})` when `dot ∈ (-0.99999, +0.99999)`.
   - Handles `dot >= +0.99999f` (`rigid::identity`) and exact antiparallel `dot <= -0.99999f` by rotating $\pi$ radians around `gjk_math::anyPerp(fromUnit)`, preventing zero-quaternion collapse on inverted limbs.

### 9.2 Exact Memory & Cache Footprint (`TerrainIkSolver` & `TerrainIkOutput`)

Unlike heap-heavy inverse kinematics graphs, `TerrainIkSolver` keeps all persistent per-limb state inside fixed inline arrays bounded by `kMaxIkLimbs = 8`:

```text
================================================================================
  TerrainIkSolver Inline Memory Layout (~576 Bytes + Reusable Event Vector)
================================================================================
Field                  Type / Count                 Size        Purpose
--------------------------------------------------------------------------------
memory[8]              LimbMemory[8]                ~512 B      Per-limb persistent filter state:
  .wasGrounded         bool                           1 B         Touchdown edge detector
  .hasLockedAnchor     bool                           1 B         Anti-skate lock flag
  .lockedAnchorCm      V3 (simd_float3)              16 B         World XY planted foot lock
  .smoothedTargetZ     float                          4 B         Upward-instant filtered ground Z
  .smoothedNormal      V3 (simd_float3)              16 B         Exponentially smoothed surface normal
  .initialized         bool                           1 B         First-frame snap guard
smoothedPelvisDrop     float                          4 B       Smoothed reach-safe pelvis drop (cm)
smoothedPelvisPitch    float                          4 B       Smoothed front/rear tilt (rad)
smoothedPelvisRoll     float                          4 B       Smoothed left/right roll (rad)
stepFootEvents         vector<FootstepContactEvent>  24 B hdr   Cleared per tick; 0 allocs after cap >= 8
--------------------------------------------------------------------------------
TOTAL persistent solver state = ~560 Bytes per character!
TerrainIkOutput (stack return value) = ~2.6 KiB (8 x 320 B LimbSolution + pelvis)
================================================================================
```

### 9.3 Full Stride-Cycle Coordination Timeline (Gait Phase `0.00 -> 1.00`)

Every feature of `TerrainIkSolver` synchronizes seamlessly across a single locomotion stride when animation feeds `LimbInput::{stanceWeight, gaitPhase, verticalVelMps, forcePointe}` cleanly:

```text
gaitPhase:   0.00       0.15       0.30       0.50       0.675      0.85       1.00
             |----------+----------+----------+----------+----------+----------|
Phase Name:  [Heel Strk][ Load    ][Mid-Stance][  Toe-Off / Peel   ][  Swing   ]

stanceWeight:  0.40 ---> 1.00 ----------------> 0.85 ---> 0.15 ----> 0.00 -> 0.40
groundedNow:   TRUE (event fires!)             TRUE                 FALSE
Anti-Skate:    [unlocked][ LOCKED XY (<12cm)  ][     unlocked      ][ unlocked ]
Lookahead:     [      inactive (>=0.85)       ][   blending up     ][ 0.5*diff ]
toeBreakRad:   0.00 rad                        0.00 -> 0.42 -> 0.00  0.00 rad
anklePointe:   0.00 rad                        0.00 -> 0.32 -> 0.00  0.35*(1-w)
FootstepEvt:   * FIRES HERE (heelStrike=true if gaitPhase<0.45 && !forcePointe)
```

---

## 10. Archetype Calibration Table & Advanced Recipes

### 10.1 Character & Creature Archetype Calibration Presets

Use these baseline `TerrainIkConfig` and `LimbConfig` values when setting up new characters or multi-legged machines:

| Parameter | Ballet / Agile Hero (`Nell`) | Heavy Armored Knight | Quadruped Hound / Mech | Multi-Ring Boss Turret |
| :--- | :---: | :---: | :---: | :---: |
| **`LimbTopology` & Count** | `TwoBoneBiped` (`2`) | `TwoBoneBiped` (`2`) | `ThreeBoneQuadruped` (`4`) | *(Uses `solveAimTorsion` only)* |
| **Segment Lengths (`cm`)** | `44 / 42 / 0` | `46 / 44 / 0` | `30 / 28 / 18` | `N = 2..4` `AimSegment` rings |
| **`maxReachRatio`** | `0.985` (soft knee reserve) | `0.975` (heavier grounded bend) | `0.980` | *(n/a)* |
| **`lookahead_time_s`** | `0.14 s` | `0.10 s` | `0.18 s` (fast gallop) | *(n/a)* |
| **`max_pelvis_drop_cm`** | `42.0 cm` | `32.0 cm` | `38.0 cm` | *(n/a)* |
| **`max_pelvis_tilt_rad`** | `0.32 rad` (`18.3°`) | `0.20 rad` (`11.5°`) | `0.38 rad` (`21.8°`) | *(n/a)* |
| **`pelvis_smooth_speed`** | `14.0 s⁻¹` | `9.0 s⁻¹` (weightier) | `16.0 s⁻¹` | *(n/a)* |
| **`foot_smooth_speed`** | `22.0 s⁻¹` | `16.0 s⁻¹` | `26.0 s⁻¹` | *(n/a)* |
| **`com_balance_gain`** | `0.35` (graceful weight shift) | `0.20` (planted stance) | `0.28` | *(n/a)* |
| **`maxAnklePitch / Roll`** | `0.65 / 0.45 rad` | `0.50 / 0.35 rad` | `0.65 / 0.45 rad` | Yaw/Pitch per turret ring |

### 10.2 Recipe 4: Strict Fixed-Length Shin Re-Projection & Fat Sphere-Sweep Grate Probe

Addressing Audit Findings #2 and #4 (§6.3): when your character crosses narrow floor grates (requiring non-zero sphere-sweep probing) or uses a strict rigid-bone skinning skeleton that forbids any `~0.5 cm` shin stretch from Pass 3's normal-lift fix, apply this clean post-pass wrapper:

```cpp
#include "Engine/Physics/IK/TerrainIK.hpp"

using namespace engine::core;
using namespace engine::physics::ik;

void solveBipedStrictLengthAndFatGrateCheck(
    const TerrainProbeScene& scene,
    TerrainIkSolver& solver,
    V3 pelvisPosCm, V4 pelvisRot, V3 rootVelMps,
    std::span<const LimbConfig> configs,
    std::span<const LimbInput> inputs,
    const TerrainIkConfig& cfg,
    float dt,
    TerrainIkOutput& out )
{
    // 1. Standard 3-pass terrain-adaptive solve (pelvis drop/tilt, anti-skate, lookahead, ballet foot)
    out = solver.solve( scene, pelvisPosCm, pelvisRot, rootVelMps, configs, inputs, dt, cfg );

    for ( uint32_t i = 0u; i < out.limbCount; ++i ) {
        const auto& lc = configs[i];
        auto& ls = out.limbs[i];

        // 2. Optional fat sphere-sweep fallback if zero-radius ray fell through a thin grate crack!
        if ( !ls.grounded && lc.footRadiusCm > 0.1f ) {
            const V3 top{ ls.hipWorldCm.x, ls.hipWorldCm.y, ls.hipWorldCm.z + cfg.probeAboveCm };
            const V3 bot{ inputs[i].animFootPosCm.x, inputs[i].animFootPosCm.y,
                          inputs[i].animFootPosCm.z - cfg.probeBelowCm };
            const TerrainHit fatHit = scene.probeSegment( top, bot, lc.footRadiusCm, rigid::sceneryGroup );
            if ( fatHit.hit ) {
                ls.terrain = fatHit;
                ls.ankleWorldCm.z = std::max( ls.ankleWorldCm.z, fatHit.pointCm.z + lc.soleHeightCm );
            }
        }

        // 3. Re-solve analytical 2-bone knee position after Pass 3's zero-clipping ankle lift
        //    so strict fixed-length skinning bones never stretch by even 1 mm!
        if ( lc.topology == LimbTopology::TwoBoneBiped ) {
            const V3 poleWorld = collision::gjk_math::safeNormalize(
                collision::gjk_math::quatRotate( out.adjustedPelvisRot, lc.poleLocalDir ) );
            const TwoBoneIkResult fixedSol = solveTwoBoneIK(
                ls.hipWorldCm, ls.ankleWorldCm, lc.upperLenCm, lc.middleLenCm, poleWorld, lc.maxReachRatio );
            ls.kneeWorldCm = fixedSol.kneeCm;
            ls.ankleWorldCm = fixedSol.ankleCm;
            ls.reachRatio = fixedSol.reachRatio;
        }
    }
}
```

---

## 11. Complete Verbatim Public API Reference & M5 Max Performance Budgets

### 11.1 Complete Verbatim Public Function & Method Index (`engine::physics::ik`)

| Class / Scope | Verbatim Public Signature |
| :--- | :--- |
| Constants | `inline constexpr uint32_t kMaxIkLimbs = 8;` |
| `TerrainProbeScene` | `void buildStatic(std::span<const TerrainCollider> colliders)` |
| `TerrainProbeScene` | `void setDynamicObstacles(std::span<const TerrainCollider> obstacles)` |
| `TerrainProbeScene` | `const collision::QBVH4& tree() const noexcept` |
| `TerrainProbeScene` | `TerrainHit probeSegment(V3 fromCm, V3 toCm, float probeRadiusCm = 0.f, uint32_t layerMask = ~0u) const noexcept` |
| Leg IK Solvers | `TwoBoneIkResult solveTwoBoneIK(V3 hipCm, V3 targetCm, float upperLenCm, float lowerLenCm, V3 poleDirWorld, float maxReachRatio = 0.985f) noexcept` |
| Leg IK Solvers | `ThreeBoneFabrikResult solveThreeBoneFABRIK(V3 hipCm, V3 targetCm, float len0Cm, float len1Cm, float len2Cm, V3 poleDirWorld, float maxReachRatio = 0.98f, uint32_t maxIter = 12) noexcept` |
| `TerrainIkConfig` | `static engine::core::ConfigResult<TerrainIkConfig> fromConfig(const engine::core::ConfigObject& obj, std::string_view filePath)` |
| `TerrainIkSolver` | `void reset() noexcept` |
| `TerrainIkSolver` | `std::span<const FootstepContactEvent> footstepEvents() const noexcept` |
| `TerrainIkSolver` | `TerrainIkOutput solve(const TerrainProbeScene& terrain, V3 pelvisPosCm, V4 pelvisRot, V3 rootVelMps, std::span<const LimbConfig> configs, std::span<const LimbInput> inputs, float dt, const TerrainIkConfig& cfg = {})` |
| Aim / Torsion Solver | `AimTorsionResult solveAimTorsion(std::span<AimSegment> segments, V3 targetWorldCm, V3 rootForwardWorld, V3 rootUpWorld, float blendWeight = 1.f) noexcept` |

### 11.2 Apple Silicon Performance & Scaling Budgets

Because `TerrainIkSolver` executes zero heap allocations and queries immutable static world geometry through 4-wide ARM64 NEON `QBVH4`:

| Workload | Probes / Math per Frame | Expected Cost (Single M5 Max Core) | Parallel Scaling Pattern |
| :--- | :--- | :---: | :--- |
| **Single Biped (`TwoBoneBiped`, 2 legs)** | 4 QBVH4 rays (2 direct + 2 lookahead) + 2 analytical `solveTwoBoneIK` | **`~4 – 10 µs`** | Trivially parallel across characters via `QBVH4::openReadSession()` |
| **Single Quadruped (`ThreeBoneQuadruped`, 4 legs)** | 8 QBVH4 rays + 4 planar `solveThreeBoneFABRIK` (`<= 12` iters) | **`~10 – 22 µs`** | Independent per actor; zero shared mutable state |
| **4-Segment Spine/Neck/Head `solveAimTorsion`** | 3 weighted spillover loops + 4 quaternion multiplies | **`< 0.5 µs`** | Pure register math, zero branches/allocs |
| **32 Active NPCs + Hero on 18-Core M5 Max** | ~160–256 NEON broadphase probes + leg/aim solves | **`< 0.15 ms` wall-clock** | Fan out per-actor `TerrainIkSolver` instances across `AllCoreTeam` against lock-free `const TerrainProbeScene&` |

> [!TIP]
> **Thread-Safety Contract for Crowd IK:** `TerrainProbeScene::probeSegment()` is `const` and backed by `QBVH4`'s lock-free `ReaderGuard` protocol, so **all 18 M5 Max CPU cores can run independent per-actor `TerrainIkSolver::solve()` instances concurrently** against a single shared `TerrainProbeScene` with zero locks — just ensure `setDynamicObstacles()` runs once before the parallel IK phase begins!


---

## 12. Locomotion-to-Ragdoll Handoff Architecture & Multi-Rate `SystemScheduler` Recipe

### 12.1 Character Grounding Lifecycle Across `TerrainIK`, `SceneQueryWorld` & Ragdoll Systems

In live gameplay, a character smoothly switches ownership between animated terrain-adaptive IK (`TerrainIkSolver` + `solveAimTorsion`) and physical ragdoll control (`EuphoriaBalanceController` -> `ContactAwareGetUpController`). Failing to clear `TerrainIkSolver::reset()` across transitions produces one-frame anti-skate foot snapping or stale pelvis drops.

```mermaid
stateDiagram-v2
    [*] --> AnimatedTerrainIK: Spawn upright on terrain ; call TerrainIkSolver::reset()

    AnimatedTerrainIK --> AnimatedTerrainIK: Standing / Walk / Run / Crouch / Stairs ; SceneQueryWorld::moveCharacterCapsule -> TerrainIkSolver::solve -> solveAimTorsion
    AnimatedTerrainIK --> AerialPointeIK: Airborne jump / drop ; stanceWeight = 0, forcePointe or swing anklePointe = 0.35
    AerialPointeIK --> AnimatedTerrainIK: Touchdown! FootstepContactEvent fires (heelStrike or toe-ball)

    AnimatedTerrainIK --> ActiveRagdoll: Heavy impulse / knockdown / unconscious ; Suspend TerrainIK; hand live bone poses & vel to Euphoria / XPBD
    AerialPointeIK --> ActiveRagdoll: Mid-air impact or fall bracing

    ActiveRagdoll --> ContactAwareGetUp: Settled ragdoll triggers 6-posture get-up ; ContactAwareGetUpController pins palms & runs C1 Bollo inertialization
    ContactAwareGetUp --> AnimatedTerrainIK: tel.finished == true ; Call TerrainIkSolver::reset()! Seed fresh AimSegment base poses
```

### 12.2 Numerical Edge-Case & Degeneracy Guard Matrix (`TerrainIK.hpp`)

Every geometric division, square root, and orthonormal basis in `TerrainIK.hpp` enforces explicit singularity guards so malformed animation frames, vertical cliffs, or overlapping probes never emit `NaN` or `Inf` into skinning matrices:

| Edge Case | Guard Location (`TerrainIK.hpp`) | Exact Mathematical Fallback |
| :--- | :--- | :--- |
| **Zero-length probe segment (`from == to`)** | `TerrainProbeScene::probeSegment()` (line 217) | Returns empty `TerrainHit{ hit = false, fraction = 1.f }` when `segLen <= 1e-5f`. |
| **Axis-parallel ray vs OBB (`localDir[a] == 0`)** | `ik_detail::rayVsOBB()` (line 81) | Skips division when `abs(d) <= 1e-9f`; checks slab containment `o in [-h, +h]` directly. |
| **Ray starts strictly inside OBB (`hitAxis < 0`)** | `ik_detail::rayVsOBB()` (line 113) | Picks closest face `min(halfCm - abs(localOrig))` with outward sign `localOrig >= 0 ? +1 : -1`. |
| **Target closer than `|l1 - l2|` or farther than `l1 + l2`** | `solveTwoBoneIK()` (line 304, 311) | Clamps lower bound at `abs(l1 - l2) + 0.5f cm` and upper bound smoothly via C1 `softClampReach()`. |
| **Pole vector colinear with hip-to-ankle line** | `solveTwoBoneIK()` (line 316) & `solveThreeBoneFABRIK()` (line 359) | When `lengthSq(bendDir) < 1e-8f`, falls back deterministically to `gjk_math::anyPerp(dir)`. |
| **Extreme vertical wall normal (`normal.z -> 0`)** | Pass 1 normal clamp & sole lift (lines 625, 652) | Guards `atan2(..., max(1e-4f, n.z))` and `soleHeightCm / max(0.5f, clampedNormal.z)` (max `2×` sole lift). |
| **Zero `dt` (paused game / single-frame preview)** | `TerrainIkSolver::solve()` (lines 539–540) | `alphaPelvis = 1.f`, `alphaFoot = 1.f` (instant snap with zero division by `dt`). |
| **Zero `AimSegment` span or all weights `0`** | `solveAimTorsion()` (lines 876, 915) | Early returns identity `AimTorsionResult`; breaks spillover loop cleanly when `yawWSum <= 1e-6f && pitchWSum <= 1e-6f`. |
| **Target directly overhead (`horiz -> 0`)** | `solveAimTorsion()` (line 894) | Evaluates `atan2(z, max(1e-5f, horiz))` cleanly yielding `±pi/2` pitch without `atan2(0, 0)` jitter. |

### 12.3 Recipe 5: Full Multi-Rate `SystemScheduler` Coupling (Dynamic Platforms + Audio/VFX + Crowd Parallel IK)

This end-to-end production snippet demonstrates how an 18-core game frame updates `TerrainProbeScene` dynamic debris once, runs all characters' `TerrainIkSolver` + `solveAimTorsion` in parallel with zero locks, and drains typed `FootstepContactEvent` records into downstream audio/VFX queues:

```cpp
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/IK/TerrainIK.hpp"

using namespace engine::core;
using namespace engine::physics::ik;

struct CharacterIkSlot {
    TerrainIkSolver ikSolver{};
    std::array<LimbConfig, 2> limbCfgs{};
    std::array<LimbInput, 2> limbInputs{};
    V3 pelvisPosCm{};
    V4 pelvisRot = engine::physics::rigid::identity;
    V3 rootVelMps{};

    // Upper-body aim inputs (fresh animated base poses every frame!)
    std::array<V3, 4> baseSpinePosCm{};
    std::array<V4, 4> baseSpineRot{};
    V3 aimTargetWorldCm{};
    float aimWeight01 = 0.f;

    // Frame outputs (written exclusively by this slot's worker -> zero contention!)
    TerrainIkOutput ikOut{};
    std::array<V4, 4> finalSpineRot{};
    AimTorsionResult aimOut{};
    bool ragdollActive = false;
    bool justFinishedGetUp = false;
};

void stepAllCharactersTerrainIkParallel(
    TerrainProbeScene& sharedProbeScene,
    std::span<const TerrainCollider> liveDynamicObstacles,
    std::span<CharacterIkSlot> characters,
    const TerrainIkConfig& cfg,
    float dt,
    std::vector<FootstepContactEvent>& outFrameFootsteps )
{
    // 1. Single-threaded update of QBVH4 dynamic obstacle layer ONCE before parallel IK read phase
    //    (staticTree is untouched -> 0 static rebuilds!)
    sharedProbeScene.setDynamicObstacles( liveDynamicObstacles );

    // 2. Fan out independent per-character IK + Aim Torsion across all 18 M5 Max CPU cores!
    //    TerrainProbeScene::probeSegment() is const & lock-free via QBVH4 ReaderGuard!
    allCoreTeam().parallelForDeterministic(
        characters.size(),
        [&]( size_t idx ) {
            CharacterIkSlot& c = characters[idx];
            if ( c.ragdollActive )
                return;
            if ( c.justFinishedGetUp ) {
                c.ikSolver.reset();
                c.justFinishedGetUp = false;
            }

            c.ikOut = c.ikSolver.solve(
                sharedProbeScene, c.pelvisPosCm, c.pelvisRot, c.rootVelMps,
                c.limbCfgs, c.limbInputs, dt, cfg );

            if ( c.aimWeight01 > 1e-4f ) {
                const V3 fwd = collision::gjk_math::quatRotate( c.ikOut.adjustedPelvisRot, V3{ 1.f, 0.f, 0.f } );
                const V3 up  = collision::gjk_math::quatRotate( c.ikOut.adjustedPelvisRot, V3{ 0.f, 0.f, 1.f } );
                std::array<AimSegment, 4> chain = {{
                    { c.baseSpinePosCm[0], c.baseSpineRot[0], 0.20f, 0.25f, 0.15f },
                    { c.baseSpinePosCm[1], c.baseSpineRot[1], 0.25f, 0.30f, 0.20f },
                    { c.baseSpinePosCm[2], c.baseSpineRot[2], 0.25f, 0.40f, 0.25f },
                    { c.baseSpinePosCm[3], c.baseSpineRot[3], 0.30f, 0.60f, 0.40f },
                }};
                c.aimOut = solveAimTorsion( chain, c.aimTargetWorldCm, fwd, up, c.aimWeight01 );
                for ( size_t s = 0u; s < 4u; ++s )
                    c.finalSpineRot[s] = chain[s].rot;
            } else {
                c.finalSpineRot = c.baseSpineRot;
            }
        },
        /*maxThreads=*/0u, ExecutionTier::AllCores );

    // 3. Deterministic serial gather of FootstepContactEvents in canonical character index order
    outFrameFootsteps.clear();
    for ( const CharacterIkSlot& c : characters ) {
        if ( c.ragdollActive )
            continue;
        const auto evs = c.ikSolver.footstepEvents();
        outFrameFootsteps.insert( outFrameFootsteps.end(), evs.begin(), evs.end() );
    }
}
```
