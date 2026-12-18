# OrraMetal Articulated Multi-Body Rigs, Anatomical Ragdolls, Euphoria Dynamic Balance & 18-Core Crowd Pools — Studio Reference Manual

> **Scope & Authority:** Complete architectural, biomechanical, ECS `fx::Effect`, SIMD/SoA memory-layout, configuration, and production integration reference for OrraMetal's articulated multi-body machines, breakable armor detachment, asymmetric 4-quadrant anatomical joint constraints, Euphoria-class Capture-Point dynamic balance, reflexive fall-bracing & railing grabbing, 6-posture contact-aware C1 inertialized get-up, and 18-core bit-deterministic crowd ragdoll pools.
> **Verification Status:** 100% grounded in live repository headers, mirrored JSON configurations, and automated biomechanical proof suites on Apple Silicon (M5 Max 18-Core CPU).

## Table of Contents

1. [System Charter, Source Inventory & Ownership Decision Tree](#1-system-charter-source-inventory--ownership-decision-tree)
2. [Core Decima Multi-Body Rigs, Detachment & ECS `fx::Effect` (`ArticulatedRagdoll.hpp`)](#2-core-decima-multi-body-rigs-detachment--ecs-fxeffect-articulatedragdollhpp)
3. [Frontier Anatomical Joint Constraints, Ligament Physics, NEON Self-Collision & Biomechanical Tone (`AnatomicalRagdollConstraints.hpp`)](#3-frontier-anatomical-joint-constraints-ligament-physics-neon-self-collision--biomechanical-tone-anatomicalragdollconstraintshpp)
4. [Euphoria-Class Dynamic Balance, Fall-Bracing & Physical Grab Solver (`EuphoriaBalanceController.hpp`)](#4-euphoria-class-dynamic-balance-fall-bracing--physical-grab-solver-euphoriabalancecontrollerhpp)
5. [6-Posture Contact-Aware C1 Inertialized Get-Up & 18-Core Crowd Ragdoll Pool (`PoseMatchedGetUpAndCrowd.hpp`)](#5-6-posture-contact-aware-c1-inertialized-get-up--18-core-crowd-ragdoll-pool-posematchedgetupandcrowdhpp)
6. [Complete Mirrored Frontier Configuration Reference & Audit Findings](#6-complete-mirrored-frontier-configuration-reference--audit-findings)
7. [Production C++20 Integration Recipes](#7-production-c20-integration-recipes)
8. [Apple M5 Max Memory Footprint, Roofline Budgets & Visualizations](#8-apple-m5-max-memory-footprint-roofline-budgets--visualizations)
9. [Complete Verbatim Public API & Cross-Domain Integration Map](#9-complete-verbatim-public-api--cross-domain-integration-map)
10. [Automated Verification Map & Troubleshooting Matrix](#10-automated-verification-map--troubleshooting-matrix)
11. [Mathematical, XPBD & ARM64 NEON Deep-Dive (`ragdoll_math` & `stepAnatomicalRagdoll`)](#11-mathematical-xpbd--arm64-neon-deep-dive-ragdoll_math--stepanatomicalragdoll)
12. [Detailed Structural Reference, Biomechanical Curves & 2-Bone Arm IK](#12-detailed-structural-reference-biomechanical-curves--2-bone-arm-ik)
13. [Advanced Authoring Recipes: 48-Bone Bosses, Hybrid Armored Characters & Cross-Domain Coupling](#13-advanced-authoring-recipes-48-bone-bosses-hybrid-armored-characters--cross-domain-coupling)
14. [Exact Force-Budget Equations, Environment Math & Crowd Pool Memory Layouts](#14-exact-force-budget-equations-environment-math--crowd-pool-memory-layouts)
15. [Complete Verbatim Method Signatures & Diagnostic Engineering Reference](#15-complete-verbatim-method-signatures--diagnostic-engineering-reference)
16. [Frame-Loop Execution Sequence, Telemetry Diagnostics & Profiling](#16-frame-loop-execution-sequence-telemetry-diagnostics--profiling)

---

## 1. System Charter, Source Inventory & Ownership Decision Tree

OrraMetal organizes articulated characters and breakable multi-body actors into **two interoperable layers**:

1. **Core ECS Multi-Body Articulations & Decima Detachment (`Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp`):**
   - Tightly integrated with `ParallelPhysicsWorld` (`HingeJoint` / `ConeTwistJoint`) and OrraMetal ECS (`Entity::dispatch`, `TraitsList`, `Messages`, `fx::defer`, `MemberDetachedEvent`).
   - Drives multi-part machines, armored enemies, and breakable limbs: kinematic-to-dynamic atomic part detachment with exact velocity inheritance, localized additive spring-damper hit recoil propagated up parent chains, powered knockdown ragdolls with exponential motor decay, and 2-posture (Prone/Supine) Hermite stand-up recovery.
2. **Frontier Biomechanical & Euphoria Ragdoll Stack (`Engine/Physics/Ragdoll/Frontier/`):**
   - **`AnatomicalRagdollConstraints.hpp` (2,453 lines):** Arbitrary N-bone XPBD solver (`80 B/bone` 4-wide NEON `RagdollPoseSoA`), C1 asymmetric 4-quadrant elliptical swing-twist envelopes with Newton closest-point projection, progressive J-curve exponential ligament stops with overdamped viscous hysteresis (zero rubbery snap-back), 4-wide NEON `SelfCollisionMatrix` (`0.0 mm` non-adjacent limb pretzeling), and `BiomechanicalToneSolver` (`140–220 ms` dazed `NeuralDelayRing`, unilateral knee-injury buckling, exertion fatigue, neurogenic spasm -> relaxation).
   - **`EuphoriaBalanceController.hpp` (1,284 lines):** Live 2D Andrew monotone-chain `DynamicSupportPolygon`, Instantaneous Capture-Point (ICP) stumble-stepping across flats/slopes/stairs, angular-momentum arm windmilling + torso counter-twist, neural-delay-gated wall/floor fall-bracing with eccentric arm shock absorption and chin-to-chest head tuck (`< 0.50×` limp head impact velocity), and `RagdollGrabSolver` (physical railing/ledge/prop clinging with force-break overload & endurance drain, plus kinematic dragging/pinning).
   - **`PoseMatchedGetUpAndCrowd.hpp` (1,173 lines):** 6-posture resting classifier (`Prone`, `Supine`, `LeftSide`, `RightSide`, `WallSlump`, `StairDrape`), surface-pinned 2-bone analytical arm IK push-off, Bollo GDC 2018 Cubic-Hermite C1 entry/exit inertialization (`< 0.018 rad/frame` angular continuity, `0.0 mm` floor/wall clip), and 18-core `CrowdRagdollPool` (`Tier0_Hero`, `Tier1_Mid`, `Tier2_Sleeping` at `0 µs` CPU, `1T == 18T` bit parity, `>= 15×` less memory than UE 5.9 Chaos).

### 1.1 Live Source, Config & Verification Inventory

| Subsystem | Header Path | Mirrored Config JSON | Config Registry Key | Primary Verification Suite |
| :--- | :--- | :--- | :--- | :--- |
| Decima Multi-Body Rigs, Detachment & ECS `fx::Effect` | `Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp` (1,048 lines) | `Engine/Config/Physics/Ragdoll/articulated_ragdoll_config.json` | `Physics/Ragdoll/ArticulatedRagdoll` *(see §2.6 audit)* | `tests/JoltPhysicsUpgradeTest.cpp` (`testArticulatedRagdollAndDetachment`) |
| Anatomical Envelopes, Ligaments, NEON Self-Collision & Tone | `Engine/Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp` (2,453 lines) | `Engine/Config/Physics/Ragdoll/Frontier/anatomical_ragdoll_constraints_config.json` | `Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints` | `tests/FrontierRagdollTest.cpp` (`testConfigs`, `testAnatomicalConstraintsAndTone`) |
| Euphoria ICP Balance, Fall-Bracing & Physical Grab/Pin | `Engine/Physics/Ragdoll/Frontier/EuphoriaBalanceController.hpp` (1,284 lines) | `Engine/Config/Physics/Ragdoll/Frontier/euphoria_balance_controller_config.json` | `Physics/Ragdoll/Frontier/EuphoriaBalanceController` | `tests/FrontierRagdollTest.cpp` (`testEuphoriaBalanceAndGrab`) |
| 6-Posture C1 Get-Up & 18-Core Multi-LOD Crowd Pool | `Engine/Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp` (1,173 lines) | `Engine/Config/Physics/Ragdoll/Frontier/pose_matched_get_up_and_crowd_config.json` | `Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd` | `tests/FrontierRagdollTest.cpp` (`testSixPostureGetUp`, `testCrowdPoolAndConfigOverrides`) |

### 1.2 Ragdoll Subsystem Ownership Decision Tree

```mermaid
flowchart TD
    Start["Character, Machine, or Enemy Physical Reaction Request"] --> QCore{"Needs Rigid-World Coupling & ; Breakable Collectible Armor/Parts?"}

    QCore -->|"Yes: Armor Plates, Mech Limbs, ; Weapons, ECS fx::Effect Dispatch"| ArtRig["ArticulatedRig + ArticulatedRigSystem ; (ArticulatedBodyComponent / DetachablePartComponent) ; Backed by ParallelPhysicsWorld Hinge/ConeTwist"]

    QCore -->|"No: Humanoid/Creature Biomechanical ; Ragdoll or Active Balance"| QScale{"Active Actor Count & Fidelity?"}

    QScale -->|"Single Hero / Named Enemy / Boss ; (Needs Stumble, Brace, Grab, 6-Posture Get-Up)"| Hero["Frontier Tier0_Hero Stack: ; AnatomicalRagdollConstraints + ; BiomechanicalToneSolver + ; EuphoriaBalanceController + ; ContactAwareGetUpController"]

    QScale -->|"10 to 256+ Battlefield Actors ; (Camera Distance LOD & Zero-Cost Sleeping)"| Crowd["CrowdRagdollPool (18-Core AllCoreTeam) ; Tier0_Hero (<= 25 m) + ; Tier1_Mid Proxy (<= 60 m) + ; Tier2_Sleeping (0 us CPU until Hit)"]

    ArtRig --> QHybrid{"Also Needs Euphoria Stumble / ; Anatomical 4-Quadrant Envelopes?"}
    QHybrid -->|"Yes: Hero Armored Knight / Boss"| Compose["Compose Both Opt-In: ; ArticulatedRig owns detachable armor + recoil; ; Frontier Tier0_Hero owns skeletal balance & get-up"]
    QHybrid -->|"No: Mechanical Walker / Turret"| PureArt["Use ArticulatedRig Alone ; (Hinge/ConeTwist + DetachPartMsg + Recoil)"]
```

### 1.3 Coordinate, Unit & Gravity Sign Conventions (Critical Audit Callout!)

| Convention | Value / Rule | Exact Header Scope |
| :--- | :--- | :--- |
| **World Coordinate Frame** | Right-handed **`+X` Forward, `+Y` Left, `+Z` Up** | Shared by `ArticulatedRagdoll.hpp` (`pelvisForwardLocal={1,0,0}`, `pelvisUpLocal={0,0,1}`) and all three Frontier Ragdoll headers (`pelvisRightLocal={0,-1,0}`). |
| **Positions & Capsule Geometry** | **Centimetres (`cm`)** | `posCm`, `localAnchorParentCm`, `halfLengthCm`, `radiusCm`, `stepOvershootCm`, `wallSlumpMaxDistCm`. Internal conversion constants: `kRagdollCmToM = 0.01f`, `kRagdollMToCm = 100.0f`. |
| **Velocities, Masses, Forces & Torques** | **SI (`m/s`, `rad/s`, `kg`, `kg·m²`, `N`, `N·m`, `N·s`)** | `vel` in `m/s`, `angVel` in `rad/s`, `massKg` in `kg`, `invInertiaDiagKgM2` in `(kg·m²)⁻¹`, `extForceN` in `N`, `extTorqueNm` in `N·m`. |
| **Gravity Sign Asymmetry!** | **NEGATIVE vs POSITIVE!** | `anatomical_ragdoll_constraints_config.json` uses **signed negative** `"gravity_mps2": -9.80665` (applied directly as `v.z += cfg.gravityMps2 * dt`).<br>`euphoria_balance_controller_config.json` uses **unsigned positive magnitude** `"gravity_mps2": 9.80665` (validated `>= 0.01f`, used inside `sqrt(g / h_com)` and upward anti-gravity `+m * g`!). |

---

## 2. Core Decima Multi-Body Rigs, Detachment & ECS `fx::Effect` (`ArticulatedRagdoll.hpp`)

`Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp` (1,048 lines) implements Horizon/Decima-style multi-body articulated characters and mechanical creatures natively wired into `ParallelPhysicsWorld` and OrraMetal's ECS message dispatcher.

### 2.1 Rig Construction & Intra-Ragdoll Collision Groups

When `ArticulatedRig::build(world, defs, initialWorldPoses)` constructs a rig:
1. For each `BoneDef`, computes `density = clamp(massKg / max(1e-6f, shape.volumeM3()), 10.f, 50000.f)` so `ParallelPhysicsWorld::addBody(..., /*kinematic=*/true)` creates an exact-inertia rigid body matching `massKg`.
2. Assigns Jolt-style non-zero intra-ragdoll collision group **`rigId + 1u`** (`world.setBodyCollisionGroup(bodySlot, rigId + 1u)`): attached bones of the same rig skip socket self-overlap jitter (e.g., pauldron-against-shoulder) while colliding normally with world scenery and all other actors.
3. Creates `HingeJoint` or `ConeTwistJoint` constraints between every child bone and its `parentBone` (`id = (uint64_t(rigId) << 32) | (i + 1u)`). While bodies are kinematic, these joints incur zero solver cost; on knockdown, flipping bodies dynamic activates the full articulated skeleton in the exact same frame with zero joint-creation overhead.
4. For every `BoneDef` with `detachable == true`, appends a `DetachablePartState` (`health = maxStructuralHealth > 0 ? maxStructuralHealth : 100.f`).

### 2.2 Exact Kinematic-to-Dynamic Detachment Velocity Inheritance

During kinematic animation, `syncKinematicFromAnimation(world, newRootPosCm, newRootRot, newRootVelMps, newRootAngVelRadS, animWorldPoses, dt)` isolates each bone's **residual animation velocity** (`animVelMps`, `animAngVelRadS`) above rigid parent/root transport:
$$
v_{\text{bone, anim}} = \frac{0.01}{\Delta t}(p_{\text{cur}} - p_{\text{prev}}) - \Big(v_{\text{parent}} + \omega_{\text{parent}} \times r_{\text{bone}}\Big), \qquad \omega_{\text{bone, anim}} = \frac{\Delta \theta_{\text{world}}}{\Delta t} - \omega_{\text{parent}}
$$
When `detachPart(world, registry, partIdx, extraImpulseNs, outEvents)` fires (either via lethal damage or explicit `DetachPartMsg`), it executes an atomic 5-step handoff:
1. **Exact Velocity Inheritance:** Computes world launch velocities with zero frame-skip discontinuity:
   $$
   v_{\text{part}} = v_{\text{parent}} + \omega_{\text{parent}} \times \big(0.01 \cdot (p_{\text{bone}} - p_{\text{parent}})\big) + v_{\text{bone, anim}} + \frac{J_{\text{extra}}}{m_{\text{bone}}}, \qquad \omega_{\text{part}} = \omega_{\text{parent}} + \omega_{\text{bone, anim}}
   $$
2. **Constraint Severance:** Marks the connecting `HingeJoint` or `ConeTwistJoint` as `broken = true`.
3. **Full World & Owner Collision Restore:** Resets `world.setBodyCollisionGroup(bone.bodySlot, 0u)` so the detached armor plate immediately bounces off its former owner as well as terrain, then flips the body to dynamic via `world.setBodyDynamic(bone.bodySlot, vPart, wPart, bone.def.massKg)`.
4. **ECS Collectible Spawn:** If `ecs::Registry* registry` is provided, creates a new world entity (`registry->create()`) with `CollectiblePartComponent{ rigId, partIdx, boneIndex, bodyId, bodySlot, collectible, /*collected=*/false }`.
5. **Typed Event Emission:** Pushes `MemberDetachedEvent` into `ArticulatedRigSystem::eventSink()` for audio, VFX sparks, loot UI, and AI threat systems.

### 2.3 `DetachablePartComponent` & `ArticulatedRig` Lifecycle State Machines

```mermaid
stateDiagram-v2
    state "Detachable Part Lifecycle" as PartLife {
        [*] --> KinematicBound: ArticulatedRig::build() ; (group = rigId+1, kinematic=true)
        KinematicBound --> DamagedRecoil: PartDamageMsg (health > 0) ; applyHitImpulse() parent-chain spring recoil
        DamagedRecoil --> KinematicBound: Spring-damper decays to 0 ; (stepAdditiveRecoil)
        DamagedRecoil --> DetachedDynamic: PartDamageMsg (health <= 0) ; or DetachPartMsg
        KinematicBound --> DetachedDynamic: DetachPartMsg (forced sever)
        DetachedDynamic --> CollectibleWorld: joint.broken=true; group=0; ; setBodyDynamic(vPart, wPart); ; spawn CollectiblePartComponent
        CollectibleWorld --> Collected: Gameplay pickup sets collected=true
        Collected --> [*]
    }

    state "ArticulatedRig RagdollState Lifecycle" as RigLife {
        [*] --> Kinematic: Sync from animation ; (syncKinematicFromAnimation)
        Kinematic --> PoweredRagdoll: KnockdownMsg ; All attached bones -> dynamic; ; motorStrength *= exp(-decay * dt)
        PoweredRagdoll --> Settled: maxLin <= 0.15 m/s && ; maxAng <= 0.35 rad/s for 0.25 s; ; classifyRestingOrientation(Prone/Supine)
        PoweredRagdoll --> GettingUp: Early RecoverStandMsg
        Settled --> GettingUp: RecoverStandMsg ; Snapshot poses -> kinematic; ; Hermite smoothstep + liftArc
        GettingUp --> Kinematic: recoveryElapsedS >= recoveryDurationS (0.45 s)
    }
```

### 2.4 Additive Physics Hit-Reaction Blending (`applyHitImpulse` & `stepAdditiveRecoil`)

Non-lethal strikes never interrupt authored locomotion animations — instead, `applyHitImpulse(boneIdx, worldImpulseNs, worldHitPointCm)` injects a localized spring-damper kick that propagates up the parent bone hierarchy:
- **Parent-Chain Propagation:** Starts at `weight = 1.0f` on the struck bone and walks `cur = b.def.parentBone`, multiplying `weight *= 0.55f` each link until `weight <= 0.1f` or reaching the root.
- **Linear & Angular Whip Kick:**
  - Linear velocity kick: `posVelCmS += 100.f * invMass * scaledImp` (`invMass = 1 / max(0.5f, massKg)`).
  - Rotational kick combines lever torque (`invI * cross(armM, scaledImp)` with $I \approx 0.4 m r^2$) plus center-of-mass directional whip (`0.12f * invMass * cross({0, 0, 1}, scaledImp)`).
- **Semi-Implicit Spring-Damper Recovery (`stepAdditiveRecoil(dt)`):** Integrates position (`stiffness=140`, `damping=20`, clamped to `12.0 cm`) and axis-angle rotation (`stiffness=160`, `damping=22`, clamped to `0.65 rad`), then composites cleanly onto animated bone transforms in `evaluatePoseWithAdditiveRecoil()`.

### 2.5 Five Open Decima `fx::Effect` ECS Messages (`ArticulatedBodyComponent` & `DetachablePartComponent`)

Both `ArticulatedBodyComponent` (`Traits: ArticulatedTrait, RagdollTrait`) and optional per-part `DetachablePartComponent` (`Traits: DetachableTrait`) return `fx::defer<Reply, ArticulatedError, ArticulatedServices>` effects executed via `Entity::dispatch(msg).run(Context<ArticulatedServices>)`.

| `fx::Effect` Message | Payload Fields | Reply Struct & Fields | Possible `ArticulatedError` | Handler Behavior |
| :--- | :--- | :--- | :--- | :--- |
| **`PartDamageMsg`** | `uint32_t partIndex`<br>`float damage`<br>`V3 worldHitPointCm`<br>`V3 worldImpulseNs` | `PartDamageReply`:<br>`remainingHealth`, `detachedNow`, `detachedBodyId`, `spawnedEntity`, `handlersVisited` | `InvalidRig`, `InvalidPart` | Subtracts `damage`; if `health > 0` applies `applyHitImpulse()`, else calls `detachPart()` & spawns `CollectiblePartComponent`. *(See `armorMultiplier` ordering note below!)* |
| **`DetachPartMsg`** | `uint32_t partIndex`<br>`V3 extraImpulseNs` | `DetachPartReply`:<br>`detached`, `detachedBodyId`, `spawnedEntity`, `inheritedVelMps`, `inheritedAngVelRadS` | `InvalidRig`, `InvalidPart`, `AlreadyDetached` | Immediately severs joint, restores full collision, launches dynamic body with inherited velocity + `extraImpulseNs`, emits `MemberDetachedEvent`. |
| **`HitImpulseMsg`** | `uint32_t boneIndex`<br>`V3 worldImpulseNs`<br>`V3 worldHitPointCm` | `HitImpulseReply`:<br>`applied`, `peakRecoilRad`, `affectedBones` | `InvalidRig` | Injects localized additive spring-damper recoil along bone + ancestor chain without leaving `Kinematic` state. |
| **`KnockdownMsg`** | `uint32_t hitBoneIndex`<br>`V3 knockdownImpulseNs`<br>`float initialMotorStrength = 1.f`<br>`float motorDecayRate = 2.2f` | `KnockdownReply`:<br>`enteredRagdoll`, `activeRagdollBones` | `InvalidRig` | Converts all non-detached bones to dynamic with inherited velocity, applies `knockdownImpulseNs` at `hitBoneIndex`, activates joint PD motors decaying via $e^{-\text{decay}\cdot t}$. |
| **`RecoverStandMsg`** | `float blendDurationS = 0.45f` | `RecoverStandReply`:<br>`startedRecovery`, `posture` (`Prone`/`Supine`), `worldYawRad` | `InvalidRig`, `InvalidState` | Valid only from `Settled` or `PoweredRagdoll`. Classifies pelvis forward vs `+Z`, snapshots resting transforms, flips bones back to kinematic, starts smoothstep stand-up blend (`sampleRecoveryPose`). |

```mermaid
sequenceDiagram
    participant Combat as Weapon Hitbox / Combat System
    participant ECS as Entity::dispatch (fx::Effect)
    participant Body as ArticulatedBodyComponent
    participant Rig as ArticulatedRig
    participant Phys as ParallelPhysicsWorld
    participant Reg as ecs::Registry

    Combat->>ECS: dispatch(PartDamageMsg{partIdx, dmg, hitPt, imp})
    ECS->>Body: receive(msg, prior) -> fx::defer(ArticulatedServices)
    Body->>Rig: findRig(rigId), subtract part.health
    alt part.health > 0 (Armor Intact)
        Rig->>Rig: applyHitImpulse(boneIndex, imp, hitPt) - (Additive spring recoil up parent chain)
        Body-->>Combat: PartDamageReply{remainingHealth > 0, detachedNow=false}
    else part.health <= 0 (Structural Failure!)
        Body->>Rig: detachPart(world, registry, partIdx, imp, &eventSink)
        Rig->>Phys: joint.broken = true, setBodyCollisionGroup(slot, 0)
        Rig->>Phys: setBodyDynamic(slot, vPart, wPart, massKg)
        Rig->>Reg: create() + attach(CollectiblePartComponent)
        Rig->>Rig: push MemberDetachedEvent into eventSink
        Body-->>Combat: PartDamageReply{health=0, detachedNow=true, spawnedEntity}
    end
```

### 2.6 `ArticulatedRagdollConfig` & `articulated_ragdoll_config.json` Reference + Audit Findings

| JSON Key (`articulated_ragdoll_config.json`) | C++ Field (`ArticulatedRagdollConfig`) | Default | Valid Range | Live Consumer Audit Status |
| :--- | :--- | :---: | :---: | :--- |
| `motor_decay_rate` | `motorDecayRate` | `2.0` | `[0, 100]` | **Mismatch:** `KnockdownMsg` & `triggerKnockdown()` default to **`2.2f`**, not `2.0f`! |
| `active_balance_gain` | `activeBalanceGain` | `0.0` | `[0, 1]` | Unwired (`ArticulatedRig` defaults literal `0.f`) |
| `settle_duration_required_s` | `settleDurationRequiredS` | `0.25` | `[0.01, 30]` | Unwired (`ArticulatedRig` defaults literal `0.25f`) |
| `settle_lin_threshold_mps` | `settleLinThresholdMps` | `0.15` | `[0, 10]` | Unwired (`ArticulatedRig` defaults literal `0.15f`) |
| `settle_ang_threshold_rad_s` | `settleAngThresholdRadS` | `0.35` | `[0, 20]` | Unwired (`ArticulatedRig` defaults literal `0.35f`) |
| `recovery_duration_s` | `recoveryDurationS` | `0.45` | `[0.05, 10]` | Unwired (`RecoverStandMsg` defaults literal `0.45f`) |
| `recoil_pos_stiffness` | `recoilPosStiffness` | `140.0` | `[1, 10000]` | Unwired (`AdditiveRecoilState` defaults literal `140.f`) |
| `recoil_pos_damping` | `recoilPosDamping` | `20.0` | `[0, 1000]` | Unwired (`AdditiveRecoilState` defaults literal `20.f`) |
| `recoil_rot_stiffness` | `recoilRotStiffness` | `160.0` | `[1, 10000]` | Unwired (`AdditiveRecoilState` defaults literal `160.f`) |
| `recoil_rot_damping` | `recoilRotDamping` | `22.0` | `[0, 1000]` | Unwired (`AdditiveRecoilState` defaults literal `22.f`) |
| `recoil_max_pos_cm` | `recoilMaxPosCm` | `12.0` | `[0.1, 100]` | **Hardcoded `12.f`** inside `stepAdditiveRecoil()` |
| `recoil_max_rot_rad` | `recoilMaxRotRad` | `0.65` | `[0.05, pi]` | **Hardcoded `0.65f`** inside `stepAdditiveRecoil()` |
| `recoil_parent_propagation_decay` | `recoilParentPropagationDecay` | `0.55` | `[0, 1]` | **Hardcoded `0.55f`** inside `applyHitImpulse()` |

> [!WARNING]
> **Two Subtle Audit Findings in `ArticulatedRagdoll.hpp`:**
> 1. **Config Wiring Gap:** `ArticulatedRagdollConfig` lacks `loadDefaultConfig(ConfigRegistry&)` and `ArticulatedRig`/`ArticulatedRigSystem` do not take an `ArticulatedRagdollConfig` parameter; callers must manually copy config values onto `ArticulatedRig` / `AdditiveRecoilState` fields (and `recoil_max_pos_cm`, `recoil_max_rot_rad`, `recoil_parent_propagation_decay` remain literal constants inside methods).
> 2. **`DetachablePartComponent::armorMultiplier` Dispatch-Order Gotcha:** On lines 1013–1025, `DetachablePartComponent::receive(PartDamageMsg)` applies `msg.damage * armorMultiplier` **only if `prior.handlersVisited == 0`**. If both `ArticulatedBodyComponent` and `DetachablePartComponent` live on the same entity and `ArticulatedBodyComponent` handles the message first, `armorMultiplier` is silently skipped! Always mount `DetachablePartComponent` on a **dedicated sub-entity** (e.g., an individual armor plate entity forwarding to `rigId`/`partIndex`) when relying on `armorMultiplier`.

---

## 3. Frontier Anatomical Joint Constraints, Ligament Physics, NEON Self-Collision & Biomechanical Tone (`AnatomicalRagdollConstraints.hpp`)

`Engine/Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp` (2,453 lines) replaces symmetric circular ragdoll cones and elastic hard walls with real human joint biomechanics, zero-pretzeling self-collision, and an ultra-compact `80 B/bone` NEON SoA XPBD solver.

### 3.1 Asymmetric 4-Quadrant Elliptical Joint Envelopes (`AsymmetricJointEnvelope`)

Real human joints are radically asymmetric: a human shoulder flexes **`+180°`** overhead forward yet extends only **`-45°`** backward, abducts **`+165°`** outward yet adducts only **`-35°`** across the chest! A symmetric cone either locks the shoulder into a robotic half-range (`±45°`) or allows grotesque backward hyperextension (`-180°`).

`AsymmetricJointEnvelope` defines a **C1-continuous 4-quadrant piecewise elliptical cone** using four strictly positive semi-axes `(swingPosYRad, swingNegYRad, swingPosZRad, swingNegZRad)` plus asymmetric axial twist `[twistMinRad, twistMaxRad]` (or 1-DOF `Hinge1D` `[hingeMinRad, hingeMaxRad]`):

```text
================================================================================
  Asymmetric 4-Quadrant Elliptical Joint Envelope — Right Human Shoulder (deg)
================================================================================
                         +Y Flexion (+180 deg)
                                   ^
                              ..---+---..
                          .-'   .-----.   '-.        Outer solid curve (r = 1.0):
                        .'   .-' soft  '-.   '.        Exact 4-quadrant ellipse
                       /    /   r=0.78    \    \       (sy/ay)^2 + (sz/az)^2 = 1
                      |    |   ligament    |    |
  -Z Adduction       |    |    onset ->    |    |   +Z Abduction (+165 deg)
   (-35 deg)   <-----+----+-------(+)------+----+------------------------------>
                      \    \               /   /
                       '.   '-.         .-'  .'
                         '-.__ '-------' __.'     * Violated sample (sy, sz)
                              '----+----'           projected via 3 damped
                                   v                Newton Lagrange steps onto
                         -Y Extension (-45 deg)     EXACT Euclidean closest pt
                                                    (outY, outZ) + exact normal!

  Inside r <= 0.78 : Zero passive ligament torque (free anatomical ROM!)
  0.78 < r <= 1.00 : Progressive J-curve exponential ligament barrier + viscous drag
  r > 1.00         : Hard XPBD limit projection + 92% outward velocity arrest (0 bounce!)
================================================================================
```

**Exact Quarter-Ellipse Closest-Point Projection (`projectOntoQuarterEllipse`):**
Given swing angles $(s_y, s_z)$ extracted via exact swing-twist decomposition (`decomposeSwingTwist`) and quadrant semi-axes $(a_y, a_z)$ chosen by the signs of $s_y, s_z$:
- Normalized radius: $r = \sqrt{(s_y / a_y)^2 + (s_z / a_z)^2}$.
- When $r > 1$, simple radial scaling $(s_y/r, s_z/r)$ produces a biased normal on highly eccentric quadrants like `180° × 35°`! Instead, OrraMetal runs **3 damped Newton-Raphson iterations on the Lagrange multiplier $t \ge 0$**:
  $$
  g(t) = \left(\frac{a_y |s_y|}{t + a_y^2}\right)^2 + \left(\frac{a_z |s_z|}{t + a_z^2}\right)^2 - 1 = 0, \qquad g'(t) = -2\left(\frac{r_y^2}{t + a_y^2} + \frac{r_z^2}{t + a_z^2}\right)
  $$
  yielding the **exact Euclidean closest boundary point** $(p_y, p_z)$ and analytical outward gradient normal $\hat{n} \propto (p_y / a_y^2,\; p_z / a_z^2)$.

### 3.2 Progressive J-Curve Exponential Ligament Law & Overdamped Hysteresis

Real joint capsules and ligaments exhibit a J-shaped collagen stress-strain curve: completely slack through mid-ROM, then exponentially stiffening near end-range with heavy viscoelastic energy dissipation so limbs settle naturally without rubbery bounce-back.

`computeNonlinearLigamentLaw()` computes:
$$
\tau_{\text{lig}}(r) = \begin{cases} 0 & r \le r_{\text{onset}} \;(0.78) \\[4pt] \min\!\Big(\tau_{\max},\; k_{\text{base}}\big(e^{\alpha \cdot \xi} - 1\big)\Big) & r > r_{\text{onset}},\; \xi = \min(r - r_{\text{onset}}, 2.5) \end{cases}
$$
$$
c_{\text{visc}}(r) = c_{\text{base}} \cdot \Big(0.35 + 2.2 \cdot \text{clamp}\!\big(\tfrac{\xi}{1 - r_{\text{onset}}},\, 0,\, 2.5\big)^2\Big)
$$
where defaults are `ligament_soft_onset_ratio = 0.78`, `ligament_exp_rate = 4.2`, `ligament_base_stiffness_nm = 28.0`, `ligament_max_torque_nm = 320.0`, `ligament_viscous_damping_nms = 14.0`.

**Asymmetric Viscoelastic Hysteresis (Zero Rubbery Snap-Back):**
In `evaluateAsymmetricEnvelope()`:
- Against outward velocity (`outOmega >= 0`): damping applies `sVisc * outOmega`.
- Against inward rebound velocity (`outOmega < 0`): damping scales by **`1.6×`** (`1.6f * sVisc * outOmega`) and clamps total restoring torque `max(0.0f, sTau + damp)`, **killing elastic recoil**.
- Furthermore, Stage 5 of `stepAnatomicalRagdoll()` applies a direct velocity-level arrest impulse killing **`92%`** of outward limit velocity when violated (`45%` inside soft zone), eliminating high-energy limit bounce completely.

### 3.3 Built-In Human Anatomical Joint Presets & 17-Bone Standard Humanoid Archetype

| Preset Factory | Kind | `+Y` / `-Y` Swing (`deg`) | `+Z` / `-Z` Swing (`deg`) | Twist / Hinge (`deg`) | Base PD Motor (`Kp / Kd / Max N·m`) |
| :--- | :--- | :---: | :---: | :---: | :---: |
| `makeShoulderPreset(isLeft)` | `BallAndSocketAsymmetric` | `+180°` flex / `-45°` ext | Left: `+35°` add / `-165°` abd<br>Right: `+165°` abd / `-35°` add | `-70° .. +90°` | `120 / 16 / 85` |
| `makeHipPreset(isLeft)` | `BallAndSocketAsymmetric` | `+125°` flex / `-20°` ext | Left: `+25°` add / `-45°` abd<br>Right: `+45°` abd / `-25°` add | `-40° .. +45°` | `240 / 32 / 175` |
| `makeKneePreset()` | `Hinge1D` (`+Y` axis) | *(hinge)* | *(hinge)* | `0° .. +140°` | `220 / 28 / 160` |
| `makeElbowPreset()` | `Hinge1D` (`-Y` axis) | *(hinge)* | *(hinge)* | `0° .. +145°` | `95 / 14 / 65` |
| `makeSpinePreset()` | `BallAndSocketAsymmetric` | `+45°` flex / `-22°` ext | `+28°` / `-28°` lateral | `-30° .. +30°` | `260 / 34 / 165` |
| `makeNeckPreset()` | `BallAndSocketAsymmetric` | `+55°` chin / `-45°` up | `+38°` / `-38°` tilt | `-65° .. +65°` | `75 / 11 / 42` |
| `makeAnklePreset()` | `BallAndSocketAsymmetric` | `+25°` dorsi / `-48°` plantar | `+22°` inv / `-18°` ev | `-18° .. +18°` | `160 / 22 / 110` |
| `makeWristPreset()` | `BallAndSocketAsymmetric` | `+70°` / `-65°` | `+28°` / `-20°` | `-75° .. +75°` | `40 / 6 / 24` |

`buildStandardHumanoidArchetype(cfg)` constructs a **17-bone, `70.9 kg`, `174 cm` adult humanoid** (while the solver supports any N-bone skeleton — a **48-bone boss** is explicitly verified in `testCrowdPoolAndConfigOverrides()`!):

| Index | Bone (`HumanoidBoneMap`) | Parent | `AnatomicalZone` | Mass (`kg`) | Bind Pos (`cm`) | Capsule `(halfL, r)` cm | `tier1ProxyMember` |
| :---: | :--- | :---: | :--- | :---: | :---: | :---: | :---: |
| `0` | `pelvis` | `-1` | `Pelvis` | `11.0` | `(0, 0, 95)` | `(6.0, 9.5)` axis `+Y` | **Yes** |
| `1` | `lumbar` | `0` | `Spine` | `9.0` | `(0, 0, 110)` | `(6.5, 9.0)` axis `+Z` | No |
| `2` | `thorax` | `1` | `Thorax` | `14.0` | `(0, 0, 130)` | `(10.5, 11.5)` axis `+Z` | **Yes** |
| `3` | `neck` | `2` | `Neck` | `1.5` | `(0, 0, 147)` | `(3.5, 4.8)` axis `+Z` | No |
| `4` | `head` | `3` | `Head` | `4.8` | `(0, 0, 160)` | `(6.5, 9.2)` axis `+Z` | **Yes** |
| `5` / `8` | `upperArmL` / `R` | `2` | `LeftArm` / `RightArm` | `2.2` | `(0, ±20.5, 126)` | `(12.0, 4.4)` axis `+Z` | **Yes** |
| `6` / `9` | `forearmL` / `R` | `5` / `8` | `LeftArm` / `RightArm` | `1.4` | `(0, ±21.5, 101)` | `(11.0, 3.6)` axis `+Z` | **Yes** |
| `7` / `10` | `handL` / `R` | `6` / `9` | `LeftArm` / `RightArm` | `0.5` | `(0, ±22.0, 84)` | `(4.5, 3.2)` axis `+Z` | No |
| `11` / `14` | `thighL` / `R` | `0` | `LeftHip` / `RightHip` | `7.0` | `(0, ±10.5, 69)` | `(16.5, 7.0)` axis `+Z` | **Yes** |
| `12` / `15` | `shinL` / `R` | `11` / `14` | `LeftKnee` / `RightKnee` | `3.2` | `(0, ±10.5, 29)` | `(16.5, 4.8)` axis `+Z` | **Yes** |
| `13` / `16` | `footL` / `R` | `12` / `15` | `LeftAnkle` / `RightAnkle` | `1.0` | `(4.5, ±10.5, 4.5)` | `(7.5, 4.5)` axis `+X` | No |

*(Note: 11 bones have `tier1ProxyMember == true` in `buildStandardHumanoidArchetype` — see §6.6 audit discrepancy vs `tier1_bone_count = 10`!)*

### 3.4 Exact 80 B/Bone `RagdollPoseSoA` Layout & 4-Wide NEON `SelfCollisionMatrix`

Every ragdoll's live kinematic/dynamic state fits inside a single contiguous `float` slab (`alignas(128) RagdollPoseSoA`) padded to `stride4 = (boneCount + 3u) & ~3u` for direct 4-wide ARM64 NEON loads/stores:

```text
================================================================================
  RagdollPoseSoA (80 Bytes / Padded Bone Lane, alignas(128))
  Example: 17-Bone Humanoid -> stride4 = 20 -> 20 channels * 20 floats * 4 B = 1,600 B!
================================================================================
Channel Index   Byte Offset (stride4 = S)    Channel Name       Units
--------------------------------------------------------------------------------
ch[0] .. ch[2]  0*4S  ..  2*4S               posX, posY, posZ   World position (cm)
ch[3] .. ch[5]  3*4S  ..  5*4S               prevPosX/Y/Z       XPBD substep start (cm)
ch[6] .. ch[8]  6*4S  ..  8*4S               velX, velY, velZ   Linear velocity (m/s)
ch[9] .. ch[12] 9*4S  .. 12*4S               rotX, Y, Z, W      Unit quaternion (W init=1)
ch[13].. ch[16] 13*4S .. 16*4S               prevRotX, Y, Z, W  XPBD substep start quat
ch[17].. ch[19] 17*4S .. 19*4S               angVelX, Y, Z      Angular velocity (rad/s)
--------------------------------------------------------------------------------
TOTAL = 20 floats * 4 Bytes = 80 Bytes / padded lane (1,600 B for 17-bone humanoid!)
Compare UE 5.9 Chaos: ~4,096 B/bone * 17 = 69,632 B (68.0 KiB) -> > 43x denser state!
================================================================================
```

**Non-Adjacent Capsule `SelfCollisionMatrix`:**
- Dynamically allocates an arbitrary $N \times N$ bitset (`excludedBits_`) + flat `activePairs_` list of `CapsulePair { uint16_t a, b }` (zero bone-count or pair-count ceilings!).
- `buildFromBones()` excludes:
  1. Direct parent-child bone pairs (`exclude_parent_child = true`), and
  2. Bind-pose overlapping sockets (`d2 < (rSum - 0.25)^2` when `exclude_bind_overlaps = true`), while strictly preserving thigh-vs-thigh, forearm-vs-torso, hand-vs-head, and knee-vs-chest!
- `resolveSelfCollisions()` runs `self_collision_iterations = 2` base passes (plus up to 6 adaptive translational polish passes only when contacts remain, costing `0 µs` when clean):
  1. Screens 4 candidate pairs simultaneously using ARM64 NEON `screenCapsulePairs4()` (`vfmaq_f32` squared midpoint distance vs `(reachA + reachB + margin)^2`), iterating hits via `__builtin_ctz(mask)`.
  2. Runs exact Ericson §5.1.9 `closestPointsSegments()` narrowphase on pairs passing coarse screening.
  3. On passes `0 .. iters - 2`, applies full inertia-weighted `applyXpbdPairPositionCorrection()`; on passes `iter + 1 >= iters` (**polish passes**), applies pure mass-weighted translational separation (`penCm + 0.003f`) guaranteeing **`0.0 mm` residual limb pretzeling** (verified in `testAnatomicalConstraintsAndTone()` vs `> 20 mm` negative control when disabled!), plus zero-restitution velocity impulse and Coulomb garment/skin friction (`self_collision_friction = 0.35`).

### 3.5 `BiomechanicalToneSolver` & Circular `NeuralDelayRing`

`BiomechanicalToneSolver` modulates every bone's motor stiffness, damping, torque ceiling, and neurogenic spasm torque (`BoneToneState`) across 5 `ConsciousnessState` modes (`Alert`, `Exerted`, `Dazed`, `Unconscious`, `Dead`):
- **`NeuralDelayRing`:** Pre-reserved circular FIFO (`initial_delay_ring_capacity = 16`, overwrites oldest on saturation — 0 allocs). `submitStimulus()` timestamps incoming sensory events (`BalanceLoss`, `FallImpactThreat`, `GrabOpportunity`); `pollReflex()` releases an event only once `(simTimeS - triggerTimeS) >= activeReflexLatencyS()`:
  - `Alert`: `alert_reflex_latency_s = 0.03 s` (`30 ms`).
  - `Exerted`: `0.03 + 0.04 * exertionLevel` (`30–70 ms`).
  - `Dazed`: `dazed_reflex_latency_s = 0.18 s` (clamped inside `[dazed_latency_min_s = 0.14 s, dazed_latency_max_s = 0.22 s]`).
  - `Unconscious` / `Dead`: `reflexesEnabled() == false` (clears delay ring immediately).
- **Unconscious Neurogenic Spasm -> Exponential Tone Relaxation:**
  - During `0 <= unconsciousElapsedS < 0.18 s` (`unconscious_spasm_duration_s`): injects a bell-shaped flexor twitch `spasm = sin(pi * u)`, `spasmTorqueNm = spasm * 18.0 N·m` along each joint's `secondaryAxisLocal`, with elevated tone `0.55 + 0.35 * spasm`.
  - Post-spasm (`tPost >= 0`): decays exponentially `globalTone = 0.55 * exp(-tPost / 0.35)` (`unconscious_tone_relax_tau_s = 0.35 s`) down to `0.0` while retaining passive residual joint damping `unconscious_residual_damping_scale = 0.18` so bodies drape heavily and stably over stairs and curbs.
- **Unilateral Knee-Injury Coupling & Exertion Fatigue:**
  - Exertion scales global stiffness linearly down to `exertion_min_stiffness_scale = 0.35`.
  - Setting `setZoneInjury(AnatomicalZone::LeftKnee, 0.9f)` drops stiffness by up to `88%` (`injury_max_stiffness_drop = 0.88`) and max torque by up to `85%` (`injury_max_torque_drop = 0.85`), **and automatically propagates `0.55×` weakness into the ipsilateral `LeftHip` and `LeftAnkle`**, driving authentic unilateral knee buckling in `EuphoriaBalanceController`!

### 3.6 5-Stage `stepAnatomicalRagdoll()` Substep Pipeline

```mermaid
flowchart LR
    S1["1. Predict & Integrate (2 Substeps/Frame) ; Snapshot prevPos/prevRot; ; Apply ctrl forces/torques + PD Motors + ; J-Curve Ligaments + Spasm Torque; ; 4-Wide NEON Symplectic Integration"] --> S2["2. XPBD Constraint Loop (3 Iters) ; 2a. 3-DOF Ball-Socket Anchors ; 2b. 4-Quadrant Elliptical Limit Projection ; 2c. Terrain/Slope/Stair & Wall Contacts"]
    S2 --> S3["3. Positional Self-Collision ; 4-Wide NEON screenCapsulePairs4 ; -> Exact Segment-Segment XPBD + ; 0.0 mm Final Polish Pass"]
    S3 --> S4["4. Velocity Derivation & Rolling Drag ; v = (p - prevP)/dt (clamp 35 m/s) ; w = rotVec(q * conj(prevQ))/dt (clamp 45) ; Low-speed Stribeck ground damping"]
    S4 --> S5["5. Zero-Bounce Velocity Arrest ; Kill 92% outward limit vel (45% soft zone) ; + Final Self-Collision Zero-Restitution & ; Coulomb Friction Pass"]
```

---

## 4. Euphoria-Class Dynamic Balance, Fall-Bracing & Physical Grab Solver (`EuphoriaBalanceController.hpp`)

`Engine/Physics/Ragdoll/Frontier/EuphoriaBalanceController.hpp` (1,284 lines) transforms a passive ragdoll into an active, self-preserving biomechanical agent using live centroidal dynamics, Instantaneous Capture-Point (ICP) foot placement, reflexive fall-bracing, and physical grasping/dragging/pinning.

### 4.1 Instantaneous Capture-Point (ICP) & Dynamic 2D Support Polygon

On every frame, `EuphoriaBalanceController::step()` computes exact mass-weighted Center of Mass ($x_{\text{com}}, v_{\text{com}}$) and centroidal angular momentum $L = \sum r_i \times m_i (v_i - v_{\text{com}})$, builds the live 2D convex hull (`DynamicSupportPolygon` via zero-alloc Andrew's monotone chain) from the 4 toe/heel corners of every grounded non-swinging foot (sole clearance `<= 8.0 cm`), and evaluates the Linear Inverted Pendulum **Instantaneous Capture Point**:
$$
\omega_0 = \sqrt{\frac{g}{\max(h_{\text{com}},\, 0.05\text{ m})}}, \qquad x_{\text{cp}} = x_{\text{com}, xy} + \frac{v_{\text{com}, xy}}{\omega_0}
$$
where $h_{\text{com}} = \max(\text{min\_com\_height\_cm},\; z_{\text{com}} - z_{\text{support}})$ and $g = \text{gravity\_mps2} = +9.80665\text{ m/s}^2$.

### 4.2 Unified Consciousness, Neural Delay & Euphoria Balance State Machine

```mermaid
stateDiagram-v2
    [*] --> Balanced: Standing upright ; (x_cp inside DynamicSupportPolygon)

    Balanced --> StumbleStepping: x_cp outside support by > ; stumble_trigger_margin_cm (2.0 cm) ; & recoverable (<= 105 cm, upright >= 0.55)
    StumbleStepping --> StumbleStepping: Swing foot lands (stepPhase == 1) ; & x_cp still outside (< 6 steps): ; Alternate swing leg (prefer healthy knee)
    StumbleStepping --> Balanced: x_cp recaptured inside support ; & horiz speed < 0.25 m/s (reset step count)

    Balanced --> GrabbingArrest: Hand clasps railing/ledge/prop ; within grab_reach_radius_cm (55 cm)
    StumbleStepping --> GrabbingArrest: Reflexive hand grab while stumbling
    FallBracing --> GrabbingArrest: Reflexive hand catch mid-fall
    GrabbingArrest --> FallBracing: Pull force > F_gripMax (680 N * tone * endurance) ; or endurance exhausted -> overload release + 0.35 s cooldown

    Balanced --> FallBracing: Irrecoverable trigger: ; cpDist > 105 cm OR upright < 0.55 OR ; pelvisH < 0.52 OR steps >= 6 OR both knees injured
    StumbleStepping --> FallBracing: Irrecoverable loss of balance

    state FallBracing {
        [*] --> NeuralDelayWait: Submit FallImpactThreat to NeuralDelayRing ; Alert: 30 ms | Exerted: 30-70 ms | Dazed: 140-220 ms
        NeuralDelayWait --> ImpactPredict: pollReflex() matures!
        ImpactPredict --> WallBrace: Wall hit & tWall < tGround (< 120 cm) ; Extend palms to wall + eccentric cushion
        ImpactPredict --> FloorBrace: Ground closer than wall ; Plant palms <= 32 cm ahead + eccentric cushion
        WallBrace --> HeadTuck: Chin-to-chest neck/head tuck (0.78 rad) ; Peak head impact < 0.50x limp speed!
        FloorBrace --> HeadTuck
    }

    Balanced --> Limp: Consciousness -> Unconscious / Dead
    StumbleStepping --> Limp: Consciousness -> Unconscious / Dead
    FallBracing --> Limp: Consciousness -> Unconscious / Dead
    GrabbingArrest --> Limp: Consciousness -> Unconscious / Dead ; (Immediate grip release!)

    state Limp {
        [*] --> NeurogenicSpasm: 0 .. 180 ms: sin(pi*u) flexor twitch (18 N*m)
        NeurogenicSpasm --> ToneRelaxation: t > 180 ms: tone = 0.55 * exp(-t / 0.35 s) ; Heavy grounded settling (residual damp = 0.18)
    }
```

### 4.3 Active Biomechanical Behaviors in `EuphoriaBalanceController`

1. **Stance Support & Unilateral Knee-Injury Buckling:**
   - Computes per-leg health `legScale = shin.stiffnessScale * thigh.stiffnessScale`.
   - Applies vertical PD height support (`3,200 N/m`, `420 N·s/m`, max `1,800 N`) distributed `65%` pelvis / `35%` thorax, horizontal CoM braking toward `supportPoly_.centroid()`, and upright trunk restoring torque (`260 N·m/rad`, `48 N·m·s/rad`, max `240 N·m`).
   - When `|rightLegScale - leftLegScale| > 0.12`, injects unilateral lateral hip drop (`140 N`), roll torque (`95 N·m`), and forced knee flexion (`1.15 * |legDiff|` rad) on the wounded leg — causing realistic one-sided buckling and collapse toward the injured knee!
2. **Capture-Point Stumble Stepping, Arm Windmilling & Torso Counter-Twist:**
   - Selects trailing/unloaded foot (or strictly healthy leg if one knee has `injury >= 0.75`), projects target `(cpLen + 16 cm)` clamped to `max_step_reach_cm = 68 cm` onto live terrain/slopes/stairs while preserving `±10.5 cm` lateral hip width to prevent leg scissoring.
   - Guides swing foot along a smoothstep parabolic arc (`step_lift_clearance_cm = 14 cm` plus extra riser clearance when stepping up stairs) over `step_swing_duration_s = 0.22 s`.
   - Simultaneously drives out-of-phase shoulder **arm windmilling** (`windmillPhase_ += 11.5 * dt`, max `65 N·m`) and equal-and-opposite reaction torque (`0.85 * windmillMagNm`) + yaw **torso counter-twist** (`36 N·m` gain) on the thorax to fight forward tip-over angular momentum.
3. **Neural-Delay-Gated Fall-Bracing & Protective Chin-to-Chest Tuck:**
   - On fall onset, submits `FallImpactThreat` **once** to `BiomechanicalToneSolver::submitStimulus()`. Arms stay unbraced until `pollReflex()` matures (`30 ms` Alert vs `140–220 ms` Dazed!).
   - Compares estimated time-to-impact `tWall` (probing up to `brace_wall_probe_dist_cm = 120 cm`) vs `tGround`.
   - Drives shoulder flexion + `0.45 rad` elbow cushion bend, reaches palms at `5.5 m/s` toward lateral `±18 cm` surface targets, and engages eccentric arm-brace shock absorption (`2,600 N/m`, `380 N·s/m`, max `950 N` split `55%` thorax / `25%` lumbar / `20%` pelvis) + tangential palm braking once within `handClearance < 48 cm` & `thoraxClearance < 92 cm`.
   - Actively tucks chin to chest (`brace_head_tuck_angle_rad = 0.78 rad`, pitch-sign-flipped for supine vs prone falls) + applies protective cervical lift (`<= 380 N`), proving **`< 0.50×` limp head impact velocity** in `testEuphoriaBalanceAndGrab()`.

### 4.4 Physical Grabbing, Railing Clinging, Dragging & Pinning (`RagdollGrabSolver`)

`RagdollGrabSolver` manages arbitrary dynamic `GrabAnchor` segments across 5 `GrabAnchorKind` modes (`RailingSegment`, `LedgeEdge`, `PropRim`, `OpponentLimb`, `DragOrPinTarget`):
- **Kinematic Dragging & Pinning (`DragOrPinTarget`):** Attaches a damped spring tether (`5,500 N/m`, `420 N·s/m`, capped at `6,000 N`, distributing `35%` follow-through to the parent bone) to drag, sling, or pin any ragdoll bone across stairs and uneven geometry (optionally breakable when `maxGripForceOverrideN > 0`).
- **Reflexive Railing/Ledge Clasp (`RailingSegment`/`LedgeEdge`/`PropRim`/`OpponentLimb`):**
  - When `seekReflexiveGrab` is true and a hand lies within `grab_reach_radius_cm = 55 cm` (outside `0.35 s` cooldown), clasps the closest point on the anchor segment.
  - Stabilizes the lightweight `0.5 kg` hand with a bounded `110 N` wrist clasp while transmitting true body suspension tension `F_pull` (`72%` thorax / `28%` pelvis, plus `0.5 * m * g` upward hang support per clasping hand when holding near/above chest height).
  - **Physical Overload Break & Endurance Drain:** Evaluates `effectiveMaxF = baseMaxF * max(bt.maxTorqueScale, 0.1) * max(0.25, gripEndurance01)`. Whenever `pullMagN > effectiveMaxF`, **cleanly releases** (`releasedByOverload = true`, enters `grab_release_cooldown_s = 0.35 s`). Sustained hanging drains `gripEndurance01` at `pullMagN * 0.00025 * dt`.

---

## 5. 6-Posture Contact-Aware C1 Inertialized Get-Up & 18-Core Crowd Ragdoll Pool (`PoseMatchedGetUpAndCrowd.hpp`)

`Engine/Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp` (1,173 lines) handles both seamless ragdoll-to-locomotion recovery across complex architectural environments and massive 18-core multi-LOD crowd simulation.

### 5.1 6-Posture Resting Classification Decision Tree (`classifyExtendedRestingPosture`)

When a ragdoll prepares to stand up, `classifyExtendedRestingPosture()` evaluates live pelvis axes (`fwdW`, `upW`, `rightW`), spine elevation vector `spineDirW = normalize(thorax - pelvis)`, nearest vertical wall within `wall_slump_max_dist_cm` (`45 cm`), and terrain elevation span across head, pelvis, and both feet:

```mermaid
flowchart TD
    Start["classifyExtendedRestingPosture(pose, arch, env, cfg)"] --> QWall{"Wall within 45 cm AND ; spineDirW.z >= 0.32?"}
    QWall -->|"Yes"| WallSlump["WallSlump (5) ; Heading = wallNormal; ; Stand pushed 24 cm out from wall; ; Pin BOTH palms onto vertical wall!"]
    QWall -->|"No"| QStair{"terrainHeightSpanCm >= 18 cm ; AND any bone on stair step?"}
    QStair -->|"Yes"| StairDrape["StairDrape (6) ; Heading = pelvis -> head XY; ; Pin BOTH palms onto real upper/adjacent stair treads!"]
    QStair -->|"No"| QLeft{"pelvisRightW.z > 0.55?"}
    QLeft -->|"Yes"| LeftSide["LeftSide (3) ; (Right side points up -> lying on left) ; Heading = pelvisFwd XY; ; Right hand in front of chest, left props laterally"]
    QLeft -->|"No"| QRight{"pelvisRightW.z < -0.55?"}
    QRight -->|"Yes"| RightSide["RightSide (4) ; (Right side points down -> lying on right) ; Heading = pelvisFwd XY; ; Left hand in front of chest, right props laterally"]
    QRight -->|"No"| QProne{"pelvisFwdW.z < 0.0?"}
    QProne -->|"Yes"| Prone["Prone (1) (Face-Down) ; Heading = pelvisUp XY; ; Chest-side push-up palm plants on floor"]
    QProne -->|"No"| Supine["Supine (2) (Face-Up) ; Heading = -pelvisUp XY; ; Rear hip-side palm plants on floor"]
```

*(Custom game-specific postures can also be registered dynamically via `ContactAwareGetUpController::registerCustomPostureProfile()` with zero hardcoded posture ceiling.)*

### 5.2 Contact-Aware 2-Bone Arm IK Push-Off & Bollo GDC 2018 C1 Inertialization

```mermaid
flowchart LR
    B0["beginGetUp(livePose) ; Snapshot pos/rot/vel/angVel; ; Compute entryOffsets (absorbs residual vel!); ; Auto-stretch duration so quintic peak <= 0.018 rad/frame"] --> B1["1. C2 Quintic Minimum-Jerk Trajectory ; alpha(u) = u^3*(10 - 15u + 6u^2) ; + Posture midLiftArcCm * sin(pi*u)*(1-alpha) ; + Entry Bollo Cubic-Hermite Offset (0.22 s)"]
    B1 --> B2{"u < getUpPushOffPhaseEnd ; (0.48)?"}
    B2 -->|"Yes: Push-Off Window"| B3["2a. pinArmToContact() ; Law-of-cosines 2-bone Arm IK ; Flush onto real Floor / Wall / Stair Tread! ; Smooth bell weight ramps 0 -> 1 -> 0"]
    B2 -->|"No: Rise & Exit Window"| B4["2b. Exit C1 Inertialization (0.20 s) ; Capture residual push-off delta once; ; Decay via Bollo Hermite h00/h10 to 0"]
    B3 --> B5["3. Strict C1 & Zero-Clip Guard ; Clamp per-frame delta rot <= 0.018 rad; ; Enforce >= 0.5 cm floor & wall clearance; ; Derive exact vel/angVel for locomotion handoff"]
    B4 --> B5
```

**Bollo GDC 2018 Cubic-Hermite Inertialization Kernel (`evalHermiteInertialOffset`):**
For normalized time $u = t / T \in [0, 1]$, the Hermite basis decays initial position/rotation offsets $(x_0, \theta_0)$ and velocities $(v_0, \omega_0)$ to exact zero position and zero velocity at $t = T$:
$$
h_{00}(u) = 2u^3 - 3u^2 + 1, \qquad h_{10}(u) = (u^3 - 2u^2 + u)\,T
$$
$$
\Delta p(t) = p_0\,h_{00}(u) + v_0\,h_{10}(u), \qquad \Delta r(t) = r_0\,h_{00}(u) + \omega_0\,h_{10}(u)
$$
Combined with the C2 quintic progress curve $\alpha(u) = 10u^3 - 15u^4 + 6u^5$ and automatic duration scaling (`minDurForSmooth = maxAngleToStand * 1.95 / (maxStepRad * 60)`), every bone transitions across all 6 postures with **`< 0.018 rad` peak frame-to-frame jump**, **`<= 1.5 cm` verified hand contact error**, **`0.0 mm` floor/wall clipping**, and **zero heap allocations**.

### 5.3 18-Core Multi-LOD `CrowdRagdollPool` & `1T == 18T` Bitwise Determinism

`CrowdRagdollPool` manages arbitrary populations of ragdolls (64 default, 256+ verified via upward config override) across three LOD tiers with cache-line-isolated `alignas(128) RagdollSlot` and `alignas(128) WorkerScratch` buffers:

```mermaid
stateDiagram-v2
    [*] --> Tier0_Hero: spawnRagdoll(..., Tier0_Hero) ; Allocates HeroBundle (Tone + Euphoria + GetUp)
    [*] --> Tier1_Mid: spawnRagdoll(..., Tier1_Mid) ; No HeroBundle! Compact pose only
    [*] --> Tier2_Sleeping: spawnRagdoll(..., Tier2_Sleeping) ; Build SleepingCapsule immediately

    Tier0_Hero --> Tier1_Mid: updateDistanceLods(): ; dist > 25 m OR tier0MaxActive (64) full
    Tier1_Mid --> Tier0_Hero: updateDistanceLods(): ; dist <= 25 m AND slot.hero != nullptr!

    Tier0_Hero --> Tier2_Sleeping: NEON computeMaxSpeeds(): ; maxLin <= 0.08 m/s && maxAng <= 0.15 rad/s ; for sleep_settle_time_s (0.35 s) ; Zero vels; build SleepingCapsule; 0 us CPU!
    Tier1_Mid --> Tier2_Sleeping: Same energy-gated settle threshold

    Tier2_Sleeping --> Tier0_Hero: applyImpulse (>= 2.5 N*s) OR disturbInRadius() ; (when awakeTier == Tier0_Hero)
    Tier2_Sleeping --> Tier1_Mid: applyImpulse (>= 2.5 N*s) OR disturbInRadius() ; (when awakeTier == Tier1_Mid)
```

**Why `1T == 18T` Bitwise Determinism Holds Even With Dynamic Work Stealing (`nextIdx.fetch_add(1)`):**
- Every `RagdollSlot` is strictly independent during `stepSingleSlot()` (no inter-ragdoll mutation inside the parallel worker loop) and `alignas(128)` prevents false sharing.
- Each worker uses its own isolated `WorkerScratch& ws = workerScratch_[workerId]` (`RagdollSolverScratch` + `RagdollControlBuffer`) cleared before each slot.
- `computeStateDigest()` computes a deterministic FNV-1a 64-bit hash over `tier` and raw `pose.data` bytes in canonical slot index order `0 .. N-1`. `testCrowdPoolAndConfigOverrides()` proves **identical 64-bit digests between `1T` and `18T`** on both 64-ragdoll and 256-ragdoll crowds with **zero steady-state heap allocations**!
- **True `0 µs` Sleeping Cost:** Before parallel dispatch, `step()` compacts non-sleeping indices into pre-reserved `activeIndices_`. When all 64 ragdolls are `Tier2_Sleeping`, `activeIndices_` is empty (`activeStepped == 0`), taking `< 5 µs` total scan time (typically `~0.1–0.3 µs`) and **zero solver cycles**!


---

## 6. Complete Mirrored Frontier Configuration Reference & Audit Findings

All three Frontier Ragdoll configurations enforce OrraMetal's **zero-arbitrary-limits policy** (strict lower bounds, unbounded upward scaling, and `finishStrict()` rejection of unknown keys).

### 6.1 `AnatomicalRagdollConstraintsConfig` (`anatomical_ragdoll_constraints_config.json` — 35 Keys)

Registry key: `"Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints"` via `AnatomicalRagdollConstraintsConfig::loadDefaultConfig(registry)`.

| JSON Key | C++ Field | Default | Validation / Constraint | Notes |
| :--- | :--- | :---: | :---: | :--- |
| `schema_version` | *(validated)* | `1` | `== 1` | Schema guard |
| `initial_bone_capacity` | `initialBoneCapacity` | `32` | `>= 1` | Pre-reserved bone capacity (48+ boss tested!) |
| `initial_capsule_capacity` | `initialCapsuleCapacity` | `32` | `>= 1` | *(Audit §6.4: parsed/validated, currently unused!)* |
| `initial_exclusion_pair_capacity` | `initialExclusionPairCapacity` | `512` | `>= 1` | Pre-reserved `SelfCollisionMatrix::activePairs_` |
| `initial_zone_capacity` | `initialZoneCapacity` | `16` | `>= 1` | Pre-reserved `BiomechanicalToneSolver::zoneInjury_` |
| `initial_delay_ring_capacity` | `initialDelayRingCapacity` | `16` | `>= 1` | Circular `NeuralDelayRing` event capacity |
| `substeps_per_frame` | `substepsPerFrame` | `2` | `>= 1` | XPBD substeps per frame |
| `solver_iterations` | `solverIterations` | `3` | `>= 1` | Constraint iterations per substep (`Tier1` clamps to `min(2, iters)`) |
| `gravity_mps2` | `gravityMps2` | `-9.80665` | `[-1000, 1000]` | **SIGNED NEGATIVE** vertical gravity (`m/s²`)! |
| `ligament_soft_onset_ratio` | `ligamentSoftOnsetRatio` | `0.78` | `[0.05, 0.99]` | Normalized ROM ratio where J-curve ligaments engage |
| `ligament_exp_rate` | `ligamentExpRate` | `4.2` | `[0.1, 30.0]` | Exponential stiffness rate $\alpha$ in $e^{\alpha \xi} - 1$ |
| `ligament_base_stiffness_nm` | `ligamentBaseStiffnessNm` | `28.0` | `>= 0.0` | Base exponential ligament stiffness (`N·m`) |
| `ligament_max_torque_nm` | `ligamentMaxTorqueNm` | `320.0` | `>= 0.0` | Maximum passive ligament barrier torque (`N·m`) |
| `ligament_viscous_damping_nms` | `ligamentViscousDampingNms` | `14.0` | `>= 0.0` | Base viscoelastic end-stop damping (`N·m·s/rad`) |
| `limit_compliance` | `limitCompliance` | `0.00015` | `>= 0.0` | XPBD angular limit compliance ($\alpha / \Delta t^2$) |
| `joint_anchor_compliance` | `jointAnchorCompliance` | `0.00001` | `>= 0.0` | XPBD 3-DOF ball-socket anchor compliance |
| `self_collision_margin_cm` | `selfCollisionMarginCm` | `0.15` | `>= 0.0` | Coarse + narrowphase self-collision margin (`cm`) |
| `self_collision_friction` | `selfCollisionFriction` | `0.35` | `[0.0, 5.0]` | Garment/skin Coulomb tangential friction |
| `self_collision_iterations` | `selfCollisionIterations` | `2` | `>= 1` | Base self-collision passes (`iter + 1 >= iters` runs exact `0.0 mm` polish, with up to 6 adaptive polish passes when contacts remain) |
| `exclude_parent_child` | `excludeParentChild` | `true` | `bool` | Exclude adjacent parent-child capsule pairs |
| `exclude_bind_overlaps` | `excludeBindOverlaps` | `true` | `bool` | Exclude capsules overlapping in neutral bind pose |
| `alert_reflex_latency_s` | `alertReflexLatencyS` | `0.03` | `>= 0.0` | `Alert` neural delay (`30 ms`) |
| `dazed_reflex_latency_s` | `dazedReflexLatencyS` | `0.18` | `>= 0.0` | Default `Dazed` neural delay (`180 ms`) |
| `dazed_latency_min_s` | `dazedLatencyMinS` | `0.14` | `>= 0.0` | Lower clamp for `Dazed` reflex latency (`140 ms`) |
| `dazed_latency_max_s` | `dazedLatencyMaxS` | `0.22` | `>= min` | Upper clamp for `Dazed` reflex latency (`220 ms`) |
| `unconscious_spasm_duration_s` | `unconsciousSpasmDurationS` | `0.18` | `>= 0.0` | Duration of initial neurogenic flexor twitch (`s`) |
| `unconscious_spasm_torque_nm` | `unconsciousSpasmTorqueNm` | `18.0` | `>= 0.0` | Peak neurogenic flexor spasm torque (`N·m`) |
| `unconscious_tone_relax_tau_s` | `unconsciousToneRelaxTauS` | `0.35` | `>= 1e-4` | Exponential post-spasm tone decay time constant (`s`) |
| `unconscious_residual_damping_scale` | `unconsciousResidualDampingScale` | `0.18` | `[0.0, 2.0]` | Passive limp joint viscosity floor (`0.18×`) |
| `injury_max_stiffness_drop` | `injuryMaxStiffnessDrop` | `0.88` | `[0.0, 1.0]` | Max motor stiffness drop at `injury = 1.0` (`-88%`) |
| `injury_max_torque_drop` | `injuryMaxTorqueDrop` | `0.85` | `[0.0, 1.0]` | Max motor torque drop at `injury = 1.0` (`-85%`) |
| `exertion_min_stiffness_scale` | `exertionMinStiffnessScale` | `0.35` | `[0.01, 1.0]` | Exhausted (`exertion = 1.0`) stiffness floor |
| `linear_damping` | `linearDamping` | `0.12` | `>= 0.0` | Global linear viscous drag (`s⁻¹`) |
| `angular_damping` | `angularDamping` | `0.22` | `>= 0.0` | Global angular viscous drag (`s⁻¹`) |
| `enable_neon_screening` | `enableNeonScreening` | `true` | `bool` | Enable 4-wide ARM64 NEON `screenCapsulePairs4()` |

### 6.2 `EuphoriaBalanceControllerConfig` (`euphoria_balance_controller_config.json` — 39 Keys)

Registry key: `"Physics/Ragdoll/Frontier/EuphoriaBalanceController"` via `EuphoriaBalanceControllerConfig::loadDefaultConfig(registry)`.

| JSON Key | C++ Field | Default | Validation / Constraint | Notes |
| :--- | :--- | :---: | :---: | :--- |
| `schema_version` | *(validated)* | `1` | `== 1` | Schema guard |
| `initial_support_vertex_capacity` | `initialSupportVertexCapacity` | `32` | `>= 3` | Pre-reserved `DynamicSupportPolygon` vertices |
| `initial_grab_anchor_capacity` | `initialGrabAnchorCapacity` | `64` | `>= 1` | Pre-reserved `RagdollGrabSolver::anchors_` |
| `initial_limb_chain_capacity` | `initialLimbChainCapacity` | `16` | `>= 1` | Pre-reserved `RagdollGrabSolver::hands_` |
| `gravity_mps2` | `gravityMps2` | `9.80665` | `>= 0.01` | **UNSIGNED POSITIVE** gravity magnitude (`m/s²`)! |
| `min_com_height_cm` | `minComHeightCm` | `30.0` | `>= 1.0` | Lower clamp on $h_{\text{com}}$ in $\omega_0 = \sqrt{g / h}$ |
| `support_margin_cm` | `supportMarginCm` | `1.5` | `>= 0.0` | Tolerance margin for 1-pt/2-pt support polygon |
| `stumble_trigger_margin_cm` | `stumbleTriggerMarginCm` | `2.0` | `>= 0.0` | Outside-support ICP distance triggering stumble step |
| `max_recoverable_cp_dist_cm` | `maxRecoverableCpDistCm` | `105.0` | `>= 1.0` | ICP distance beyond which balance enters `FallBracing` |
| `max_consecutive_stumble_steps` | `maxConsecutiveStumbleSteps` | `6` | `>= 1` | Max steps before admitting irrecoverable fall |
| `min_upright_dot_for_recovery` | `minUprightDotForRecovery` | `0.55` | `[-1.0, 1.0]` | Minimum `pelvisUpW.z` to stay in stance/stumble |
| `min_pelvis_height_ratio_for_recovery` | `minPelvisHeightRatioForRecovery` | `0.52` | `[0.05, 1.0]` | Min `pelvisHeight / standingPelvisHeight` before bracing |
| `step_overshoot_cm` | `stepOvershootCm` | `16.0` | `>= 0.0` | Foot placement overshoot past Capture Point (`cm`) |
| `max_step_reach_cm` | `maxStepReachCm` | `68.0` | `>= 5.0` | Max anatomical stumble-step stride reach (`cm`) |
| `step_swing_duration_s` | `stepSwingDurationS` | `0.22` | `>= 0.02` | Stumble step swing cycle duration (`s`) |
| `step_lift_clearance_cm` | `stepLiftClearanceCm` | `14.0` | `>= 0.0` | Parabolic swing foot clearance arc (`cm`) |
| `stance_support_kp_n_per_m` | `stanceSupportKpNPerM` | `3200.0` | `>= 0.0` | Vertical stance leg PD stiffness (`N/m`) |
| `stance_support_kd_ns_per_m` | `stanceSupportKdNsPerM` | `420.0` | `>= 0.0` | Vertical stance leg PD damping (`N·s/m`) |
| `stance_max_force_n` | `stanceMaxForceN` | `1800.0` | `>= 0.0` | Vertical stance leg max push force (`N`) |
| `upright_torque_kp_nm` | `uprightTorqueKpNm` | `260.0` | `>= 0.0` | Pelvis/thorax upright orientation stiffness (`N·m/rad`) |
| `upright_torque_kd_nms` | `uprightTorqueKdNms` | `48.0` | `>= 0.0` | Pelvis/thorax upright damping (`N·m·s/rad`) |
| `upright_max_torque_nm` | `uprightMaxTorqueNm` | `240.0` | `>= 0.0` | Upright torque cap (`N·m`) |
| `windmill_gain` | `windmillGain` | `42.0` | `>= 0.0` | Arm windmilling angular-momentum torque gain |
| `windmill_max_torque_nm` | `windmillMaxTorqueNm` | `65.0` | `>= 0.0` | Peak arm windmill & counter-twist torque (`N·m`) |
| `torso_counter_twist_gain` | `torsoCounterTwistGain` | `36.0` | `>= 0.0` | Thorax yaw counter-twist torque gain |
| `brace_reach_speed_mps` | `braceReachSpeedMps` | `5.5` | `>= 0.1` | Reflexive palm extension speed toward impact (`m/s`) |
| `brace_arm_stiffness_n_per_m` | `braceArmStiffnessNPerM` | `2600.0` | `>= 0.0` | Eccentric arm-brace compression stiffness (`N/m`) |
| `brace_arm_damping_ns_per_m` | `braceArmDampingNsPerM` | `380.0` | `>= 0.0` | Eccentric arm-brace shock damping (`N·s/m`) |
| `brace_arm_max_force_n` | `braceArmMaxForceN` | `950.0` | `>= 0.0` | Max eccentric bracing cushion force per arm (`N`) |
| `brace_head_tuck_angle_rad` | `braceHeadTuckAngleRad` | `0.78` | `[0.0, 1.5]` | Target cervical chin-to-chest tuck angle (`~44.7°`) |
| `brace_head_tuck_stiffness_nm` | `braceHeadTuckStiffnessNm` | `95.0` | `>= 0.0` | Cervical tuck lift force base scaling |
| `brace_head_tuck_damping_nms` | `braceHeadTuckDampingNms` | `16.0` | `>= 0.0` | Cervical tuck approach-velocity damping scaling |
| `brace_wall_probe_dist_cm` | `braceWallProbeDistCm` | `120.0` | `>= 1.0` | Forward wall look-ahead distance for wall bracing (`cm`) |
| `grab_reach_radius_cm` | `grabReachRadiusCm` | `55.0` | `>= 1.0` | Hand search radius for reflexive railing/ledge clasp (`cm`) |
| `grab_default_max_force_n` | `grabDefaultMaxForceN` | `680.0` | `>= 1.0` | Default hand grip overload break threshold (`N`) |
| `grab_spring_stiffness_n_per_m` | `grabSpringStiffnessNPerM` | `5500.0` | `>= 0.0` | Grab/drag spring tether stiffness (`N/m`) |
| `grab_spring_damping_ns_per_m` | `grabSpringDampingNsPerM` | `420.0` | `>= 0.0` | Grab/drag spring tether damping (`N·s/m`) |
| `grab_release_cooldown_s` | `grabReleaseCooldownS` | `0.35` | `>= 0.0` | Cooldown after overload break before re-grasping (`s`) |
| `grab_endurance_drain_per_n_s` | `grabEnduranceDrainPerNS` | `0.00025` | `>= 0.0` | Grip endurance depletion rate per `N·s` load |

### 6.3 `PoseMatchedGetUpAndCrowdConfig` (`pose_matched_get_up_and_crowd_config.json` — 26 Keys)

Registry key: `"Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd"` via `PoseMatchedGetUpAndCrowdConfig::loadDefaultConfig(registry)`.

| JSON Key | C++ Field | Default | Validation / Constraint | Notes |
| :--- | :--- | :---: | :---: | :--- |
| `schema_version` | *(validated)* | `1` | `== 1` | Schema guard |
| `initial_pool_capacity` | `initialPoolCapacity` | `64` | `>= 1` | Pre-reserved `CrowdRagdollPool::slots_` (256+ tested!) |
| `initial_bones_per_ragdoll` | `initialBonesPerRagdoll` | `24` | `>= 1` | Initial `WorkerScratch` bone reservation |
| `initial_posture_profile_capacity` | `initialPostureProfileCapacity` | `16` | `>= 6` | Pre-reserved get-up posture profile slots |
| `tier0_max_active` | `tier0MaxActive` | `64` | `>= 0` | Max concurrent `Tier0_Hero` ragdolls in `updateDistanceLods` |
| `tier1_max_active` | `tier1MaxActive` | `256` | `>= 0` | Max concurrent `Tier1_Mid` ragdolls in `updateDistanceLods` |
| `tier1_bone_count` | `tier1BoneCount` | `10` | `>= 1` | Slices/pads `arch.tier1BoneIndices` in `registerArchetype()` and rebuilds skipped-parent `tier1` anchors |
| `tier0_distance_m` | `tier0DistanceM` | `25.0` | `>= 0.1` | Camera distance cutoff for `Tier0_Hero` (`m`) |
| `tier1_distance_m` | `tier1DistanceM` | `60.0` | `>= 0.1` | Camera distance cutoff for `Tier1_Mid` (`m`) |
| `sleep_linear_threshold_mps` | `sleepLinearThresholdMps` | `0.08` | `>= 0.0` | Max bone speed (`m/s`) to accumulate settle timer |
| `sleep_angular_threshold_rad_s` | `sleepAngularThresholdRadS` | `0.15` | `>= 0.0` | Max bone angular speed (`rad/s`) to settle |
| `sleep_settle_time_s` | `sleepSettleTimeS` | `0.35` | `>= 0.01` | Consecutive quiet time before entering `Tier2_Sleeping` |
| `wake_impulse_threshold_ns` | `wakeImpulseThresholdNs` | `2.5` | `>= 0.0` | Min impulse (`N·s`) required to wake a `Tier2_Sleeping` slot |
| `side_posture_dot_threshold` | `sidePostureDotThreshold` | `0.55` | `[0.1, 0.95]` | `\|pelvisRightW.z\|` cutoff for `LeftSide` / `RightSide` |
| `wall_slump_max_dist_cm` | `wallSlumpMaxDistCm` | `45.0` | `>= 1.0` | Max wall distance for `WallSlump` classification (`cm`) |
| `wall_slump_min_spine_up_dot` | `wallSlumpMinSpineUpDot` | `0.32` | `[-1.0, 1.0]` | Min `spineDirW.z` for `WallSlump` vs floor lying |
| `stair_drape_min_height_span_cm` | `stairDrapeMinHeightSpanCm` | `18.0` | `>= 1.0` | Min ground-Z span across head/pelvis/feet for `StairDrape` |
| `get_up_duration_s` | `getUpDurationS` | `1.5` | `>= 0.1` | Nominal get-up duration (auto-extended if needed for C1) |
| `get_up_push_off_phase_end` | `getUpPushOffPhaseEnd` | `0.48` | `[0.1, 0.9]` | Normalized progress $u$ ending hand-pinned push-off |
| `get_up_entry_inertialize_s` | `getUpEntryInertializeS` | `0.22` | `>= 0.01` | Entry Bollo Hermite velocity absorption window (`s`) |
| `get_up_exit_inertialize_s` | `getUpExitInertializeS` | `0.20` | `>= 0.01` | Exit Bollo Hermite post-push-off bleed window (`s`) |
| `get_up_max_step_angular_rad` | `getUpMaxStepAngularRad` | `0.018` | `[0.001, 0.5]` | Strict C1 max per-frame rotation jump (`rad` @ 60 Hz) |
| `get_up_floor_clearance_cm` | `getUpFloorClearanceCm` | `0.5` | `>= 0.0` | Guaranteed floor stand-off clearance during get-up (`cm`) |
| `get_up_hand_contact_tolerance_cm` | `getUpHandContactToleranceCm` | `1.5` | `>= 0.05` | Telemetry pass threshold for verified palm push contact |
| `enable_parallel` | `enableParallel` | `true` | `bool` | Enable 18-core `AllCoreTeam` stepping in `CrowdRagdollPool` |
| `max_worker_threads` | `maxWorkerThreads` | `0` | `>= 0` | Worker thread cap (`0` = full 18 cores) |

### 6.4 Consolidated Header-vs-Config Audit Discrepancies (Ragdoll Domain)

| Discrepancy # | Files Involved | Verified Disk Behavior | Engineering Impact / Action |
| :---: | :--- | :--- | :--- |
| **1** | `ArticulatedRagdoll.hpp` vs `articulated_ragdoll_config.json` | `ArticulatedRagdollConfig` lacks `loadDefaultConfig()`; `ArticulatedRig` doesn't consume it; `KnockdownMsg` defaults `motorDecayRate = 2.2f` vs JSON `2.0f`; `12.f`, `0.65f`, `0.55f` are hardcoded inside recoil methods. | Manually apply config fields to `ArticulatedRig` / `KnockdownMsg` at rig creation, or wire `ArticulatedRagdollConfig` into `ArticulatedRig`. |
| **2** | `AnatomicalRagdollConstraints.hpp` vs `anatomical_ragdoll_constraints_config.json` | `initial_capsule_capacity` (`32`) is parsed/validated in `AnatomicalRagdollConstraintsConfig`, **never read** anywhere in the solver (`initialBoneCapacity` governs all reservations). | Override `initial_bone_capacity` (not `initial_capsule_capacity`) when scaling to 48-bone bosses! |
| **3** | `anatomical_ragdoll_constraints_config.json` vs `euphoria_balance_controller_config.json` | Opposite gravity signs: Anatomical uses **negative** `-9.80665`, Euphoria requires **positive** `+9.80665` (`>= 0.01`). | Never copy `gravity_mps2` verbatim across both configs without `std::abs()` / sign inversion! |
| **4** | `PoseMatchedGetUpAndCrowd.hpp` vs `pose_matched_get_up_and_crowd_config.json` | **Resolved:** `CrowdRagdollPool::registerArchetype()` slices/pads `arch.tier1BoneIndices` to `tier1BoneCount` and calls `arch.rebuildTier1Anchors()` so skipped-parent Tier1 joints (e.g., Head over Neck) preserve exact bind anchors with zero offset error; `updateDistanceLods()` demotes slots beyond `tier1DistanceM` or over `tier1MaxActive` to `Tier2_Sleeping`. | Configure `tier1_bone_count`, `tier1_max_active`, and `tier1_distance_m` directly via JSON or `PoseMatchedGetUpAndCrowdConfig`. |
| **5** | `PoseMatchedGetUpAndCrowd.hpp` (`CrowdRagdollPool::updateDistanceLods`) | Slots spawned as `Tier1_Mid` or `Tier2_Sleeping` have `hero == nullptr` and **cannot be dynamically promoted to `Tier0_Hero`** when the camera approaches (`if (... && s.hero)`). | Spawn any actor that may ever enter `Tier0_Hero` distance with `initialTier = Tier0_Hero` (and let `updateDistanceLods()` demote it to `Tier1_Mid` when distant). |

---

## 7. Production C++20 Integration Recipes

### 7.1 Recipe 1: Decima Multi-Body Armored Machine with `fx::Effect` Detachment & Additive Recoil

```cpp
#include "Engine/Core/Entity.hpp"
#include "Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp"

using namespace engine::core;
using namespace engine::physics::rigid;
using namespace engine::physics::ragdoll;

void runArmoredMachineCombatStep(
    ParallelPhysicsWorld& physics,
    ecs::Registry& registry,
    ArticulatedRigSystem& rigSys,
    std::span<const BoneDef> machineBones,
    std::span<const collision::Transform> initialPoses,
    std::span<const collision::Transform> animPoses,
    float dt )
{
    // 1. Create ECS entity & articulated rig backed by ParallelPhysicsWorld Hinge/ConeTwist joints
    const ecs::Entity boss = registry.create();
    const uint32_t rigId = rigSys.createRig( physics, boss, machineBones, initialPoses );
    registry.attach( boss, ArticulatedBodyComponent{ rigId } );

    // Optional: mount DetachablePartComponent on a SEPARATE sub-entity so armorMultiplier executes!
    const ecs::Entity leftPauldron = registry.create();
    registry.attach( leftPauldron, DetachablePartComponent{ rigId, /*partIndex=*/0u, /*armorMultiplier=*/0.75f } );

    // 2. Every animated frame: sync kinematics so exact bone velocities are tracked for detachment
    ArticulatedRig* rig = rigSys.findRig( rigId );
    rig->syncKinematicFromAnimation(
        physics, /*rootPosCm=*/{ 0.f, 0.f, 0.f }, engine::physics::rigid::identity,
        /*rootVelMps=*/{ 3.5f, 0.f, 0.f }, /*rootAngVelRadS=*/{ 0.f, 0.f, 1.2f }, animPoses, dt );

    // 3. Deliver combat strike via open Decima fx::Effect message
    const ArticulatedServices svc{ &physics, &registry, &rigSys };
    const PartDamageMsg hit{
        /*partIndex=*/0u, /*damage=*/150.f,
        /*worldHitPointCm=*/{ 10.f, 25.f, 140.f },
        /*worldImpulseNs=*/{ -40.f, 25.f, 15.f }
    };
    const auto res = registry.dispatch( leftPauldron, hit ).run( svc );
    if ( res.ok() && res.value().detachedNow ) {
        // Detached pauldron now flies dynamically with exact v_parent + omega x r + v_anim + J/m,
        // has collisionGroup == 0 (collides with owner + world), and spawned CollectiblePartComponent!
        const ecs::Entity pickup = res.value().spawnedEntity;
        (void)pickup;
    }

    // 4. Advance physics & recoil spring-dampers, then blend additive recoil onto render pose
    rigSys.stepAll( physics, dt );
    std::vector<collision::Transform> renderPoses( animPoses.size() );
    rig->evaluatePoseWithAdditiveRecoil( animPoses, renderPoses );
}
```

### 7.2 Recipe 2: Hero Euphoria Ragdoll (Unilateral Knee Injury, Railing Grab, Fall-Bracing & 6-Posture C1 Get-Up)

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp"

using namespace engine::core;
using namespace engine::physics::ragdoll::frontier;

struct HeroBiomechanicalActor {
    AnatomicalRagdollConstraintsConfig anatCfg{};
    EuphoriaBalanceControllerConfig euphCfg{};
    PoseMatchedGetUpAndCrowdConfig crowdCfg{};

    RagdollArchetype arch{};
    RagdollPoseSoA pose{};
    BiomechanicalToneSolver tone{};
    EuphoriaBalanceController euphoria{};
    ContactAwareGetUpController getUp{};
    RagdollSolverScratch scratch{};
    RagdollControlBuffer ctrl{};

    void initialize( ConfigRegistry& registry, V3 spawnPosCm ) {
        anatCfg  = *AnatomicalRagdollConstraintsConfig::loadDefaultConfig( registry ).value();
        euphCfg  = *EuphoriaBalanceControllerConfig::loadDefaultConfig( registry ).value();
        crowdCfg = *PoseMatchedGetUpAndCrowdConfig::loadDefaultConfig( registry ).value();

        arch = buildStandardHumanoidArchetype( anatCfg );
        pose.resize( uint32_t( arch.bones.size() ) );
        pose.initFromArchetype( arch, spawnPosCm );

        tone.configure( anatCfg, arch );
        euphoria.configure( euphCfg, arch );
        getUp.configure( crowdCfg, uint32_t( arch.bones.size() ) );
        scratch.reserve( uint32_t( arch.bones.size() ) );
        ctrl.resize( uint32_t( arch.bones.size() ) );

        // Register a nearby staircase railing segment that the hero can reflexively clasp!
        euphoria.grabSolver().addAnchor( GrabAnchor{
            /*id=*/1u, GrabAnchorKind::RailingSegment,
            /*pointACm=*/{ -80.f, 42.f, 105.f }, /*pointBCm=*/{ 180.f, 42.f, 105.f },
            /*gripNormal=*/{ 0.f, -1.f, 0.f }, /*anchorVelMps=*/{}, /*maxGripForceOverrideN=*/0.f
        } );
    }

    void inflictDazedLeftKneeStrike() {
        tone.setConsciousness( ConsciousnessState::Dazed, /*dazedLatencyS=*/0.18f );
        tone.setZoneInjury( AnatomicalZone::LeftKnee, 0.90f ); // Weakens LeftKnee + 0.55x LeftHip/LeftAnkle!
        tone.setExertion( 0.65f );
    }

    void tickFrame( const EnvironmentSurfaceQuery& env, float dt, bool requestGetUp ) {
        if ( requestGetUp && !getUp.isActive() ) {
            // Classifies WallSlump / StairDrape / LeftSide / RightSide / Prone / Supine automatically!
            (void)getUp.beginGetUp( pose, arch, env );
        }
        if ( getUp.isActive() ) {
            const GetUpStepTelemetry tel = getUp.step( pose, arch, env, dt );
            if ( tel.finished ) {
                tone.setConsciousness( ConsciousnessState::Alert );
                euphoria.reset();
            }
            return;
        }

        // Zero steady-state allocations across tone -> Euphoria ICP -> XPBD + 4-quadrant + NEON self-col!
        tone.step( dt );
        euphoria.step( pose, arch, env, tone, ctrl, dt );
        (void)stepAnatomicalRagdoll( pose, arch, anatCfg, env, &tone, &ctrl, scratch, dt, true );
    }
};
```

### 7.3 Recipe 3: 18-Core Bit-Deterministic `CrowdRagdollPool` + 48-Bone Boss Upward Override

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp"

using namespace engine::core;
using namespace engine::physics::ragdoll::frontier;

uint64_t stepBattlefieldCrowd(
    ConfigRegistry& registry,
    const EnvironmentSurfaceQuery& env,
    V3 cameraPosCm,
    float dt )
{
    auto anatCfg  = *AnatomicalRagdollConstraintsConfig::loadDefaultConfig( registry ).value();
    auto euphCfg  = *EuphoriaBalanceControllerConfig::loadDefaultConfig( registry ).value();
    auto crowdCfg = *PoseMatchedGetUpAndCrowdConfig::loadDefaultConfig( registry ).value();

    // Upward override for massive 128-ragdoll crowd + 48-bone boss (zero arbitrary hard caps!)
    anatCfg.initialBoneCapacity = 64u;
    anatCfg.initialExclusionPairCapacity = 2048u;
    crowdCfg.initialPoolCapacity = 128u;
    crowdCfg.tier0MaxActive = 32u;
    crowdCfg.tier1MaxActive = 96u;

    CrowdRagdollPool pool;
    pool.configure( crowdCfg, anatCfg, euphCfg );
    const uint32_t humanArch = pool.registerArchetype( buildStandardHumanoidArchetype( anatCfg ) );

    // Spawn 32 Hero-capable + 96 Mid-LOD actors (0 allocs once spawned!)
    for ( uint32_t i = 0u; i < 128u; ++i ) {
        const RagdollLodTier tier = ( i < 32u ) ? RagdollLodTier::Tier0_Hero : RagdollLodTier::Tier1_Mid;
        const V3 offset{ float( i % 16u ) * 160.f, float( i / 16u ) * 160.f, 0.f };
        (void)pool.spawnRagdoll( humanArch, tier, offset );
    }

    // Dynamic distance LOD update + blast impulse waking sleeping Tier2 ragdolls inside 220 cm!
    pool.updateDistanceLods( cameraPosCm );
    (void)pool.disturbInRadius( V3{ 300.f, 200.f, 60.f }, /*radiusCm=*/220.f, /*radialImpulseNs=*/95.f );

    // Step across all 18 Apple Silicon cores (1T == 18T bitwise identical!)
    const CrowdStepStats stats = pool.step( env, dt );
    (void)stats;
    return pool.computeStateDigest(); // Exact FNV-1a bitwise parity verification digest
}
```

### 7.4 Recipe 4: Bridging Live `SceneQueryWorld` Terrain & Walls into `EnvironmentSurfaceQuery`

```cpp
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"
#include "Engine/Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp"

using namespace engine::core;
using namespace engine::physics::collision::frontier;
using namespace engine::physics::ragdoll::frontier;

inline void sampleSceneWorldGround( void* user, float xCm, float yCm, SurfaceSample& out ) {
    const auto* world = static_cast<const SceneQueryWorld*>( user );
    const RayQuery downRay{ V3{ xCm, yCm, 500.f }, V3{ 0.f, 0.f, -1.f }, /*maxDistCm=*/1500.f, /*layerMask=*/1u };
    const SceneQueryHit hit = world->raycastClosest( downRay );
    if ( hit.hit ) {
        out.heightZCm = hit.pointCm.z;
        out.normal = hit.normal;
        out.friction = 0.78f;
    } else {
        out.heightZCm = 0.f;
        out.normal = V3{ 0.f, 0.f, 1.f };
        out.friction = 0.75f;
    }
}

EnvironmentSurfaceQuery bindRagdollEnvironment( const SceneQueryWorld& world ) {
    EnvironmentSurfaceQuery env{};
    env.customGround = &sampleSceneWorldGround;
    env.customUser = const_cast<SceneQueryWorld*>( &world );
    return env;
}
```

---

## 8. Apple M5 Max Memory Footprint, Roofline Budgets & Visualizations

### 8.1 Memory & Throughput Charts vs. UE 5.9 Chaos (`xychart-beta`)

`FrontierRagdollTest.cpp` benchmarks OrraMetal's memory footprint directly against the documented **UE 5.9 Chaos 17-bone Humanoid PhysicsAsset baseline** (`FBodyInstance ~1,120 B + Chaos::FPBDRigidParticle ~1,440 B + joint/shape overhead = 4,096 B/bone -> 69,632 B / 68.0 KiB per ragdoll`, `4.25 MiB` for 64 ragdolls):

```mermaid
xychart-beta
    title "17-Bone Humanoid Ragdoll Memory Footprint (KiB per Ragdoll, Lower Is Better)"
    x-axis ["UE 5.9 Chaos", "OrraMetal Tier0 Hero (Total)", "OrraMetal Tier1/Tier2 Slot", "OrraMetal PoseSoA Slab"]
    y-axis "KiB / Ragdoll" 0 --> 72
    bar [68.0, 4.4, 1.8, 1.56]
```

```mermaid
xychart-beta
    title "64-Ragdoll Frame Budget Targets on M5 Max 18-Core CPU (Microseconds, Lower Is Better)"
    x-axis ["Target Budget (64 Active)", "64 Tier2 Sleeping Scan Budget"]
    y-axis "Microseconds (us)" 0 --> 550
    bar [500, 5]
```

### 8.2 Exact Per-Component Memory Anatomy (17-Bone Humanoid)

| Component | Per-Ragdoll / Shared | Exact Memory Footprint | Notes |
| :--- | :---: | ---: | :--- |
| **`RagdollPoseSoA`** (`stride4 = 20`) | Per Ragdoll | **`1,600 B`** (`1.56 KiB`) | 20 contiguous float channels × 20 lanes × 4 B (`80 B/lane`) |
| **`RagdollSlot` overhead** (`alignas(128)`) | Per Ragdoll | **`~256 B`** | Includes `SleepingCapsule`, timers, tier flags |
| **`Tier1_Mid` / `Tier2_Sleeping` Total** | Per Ragdoll | **`~1.85 KiB`** | **No `HeroBundle`** -> **`~36.7×` less RAM than UE 5.9 Chaos!** |
| **`HeroBundle`** (`Tone` + `Euphoria` + `GetUp`) | `Tier0_Hero` Only | **`~2.55 KiB`** | Allocated ONLY for `Tier0_Hero` slots (`~4.4 KiB` total -> **`>= 15×` less RAM than Chaos!**) |
| **`RagdollArchetype` + `SelfCollisionMatrix`** | **Shared (1× per species)** | **`~4.5 KiB`** | Shared immutable descriptor across all 64–256 ragdolls! |
| **`WorkerScratch`** (`alignas(128)`) | **1× per CPU thread (18×)** | **`~2.2 KiB / core`** | Zero-contention per-worker scratch (`~40 KiB` total across 18 cores) |

---

## 9. Complete Verbatim Public API & Cross-Domain Integration Map

### 9.1 Public Type & Function Index (All 4 Ragdoll Headers)

| Header | Verbatim Public Types & Entry Points |
| :--- | :--- |
| **`ArticulatedRagdoll.hpp`** | `ArticulatedRagdollConfig`, `ArticulatedTrait`, `DetachableTrait`, `RagdollTrait`, `CollectiblePartTrait`, `ArticulatedError`, `RagdollState` (`Kinematic`, `PoweredRagdoll`, `Settled`, `GettingUp`), `RestingPosture` (`Unknown`, `Prone`, `Supine`), `RagdollJointType`, `MemberDetachedEvent`, `GetUpClassification`, `BoneJointSpec`, `BoneDef`, `AdditiveRecoilState`, `DetachablePartState`, `ArticulatedServices`, `PartDamageMsg/Reply`, `DetachPartMsg/Reply`, `HitImpulseMsg/Reply`, `KnockdownMsg/Reply`, `RecoverStandMsg/Reply`, `CollectiblePartComponent`, `ArticulatedRig` (`build`, `syncKinematicFromAnimation`, `detachPart`, `applyHitImpulse`, `stepAdditiveRecoil`, `evaluatePoseWithAdditiveRecoil`, `triggerKnockdown`, `updateJointMotorStrength`, `classifyRestingOrientation`, `step`, `beginRecovery`, `sampleRecoveryPose`), `ArticulatedRigSystem`, `ArticulatedBodyComponent`, `DetachablePartComponent` |
| **`AnatomicalRagdollConstraints.hpp`** | `AnatomicalRagdollConstraintsConfig::loadDefaultConfig`, `AnatomicalJointKind` (`Free`, `BallAndSocketAsymmetric`, `Hinge1D`, `Fixed`), `AsymmetricJointEnvelope` (`makeShoulderPreset`, `makeHipPreset`, `makeKneePreset`, `makeElbowPreset`, `makeSpinePreset`, `makeNeckPreset`, `makeAnklePreset`, `makeWristPreset`), `EnvelopeEvaluation`, `projectOntoQuarterEllipse()`, `computeNonlinearLigamentLaw()`, `evaluateAsymmetricEnvelope()`, `AnatomicalZone` (`Pelvis..Custom`), `BoneCapsuleDesc`, `RagdollBoneDesc`, `WallPlaneDesc`, `SurfaceSample`, `WallSample`, `TerrainMode` (`Flat`, `Slope`, `Stairs`), `EnvironmentSurfaceQuery`, `CapsulePair`, `SelfCollisionStats`, `SelfCollisionMatrix`, `HumanoidBoneMap`, `RagdollArchetype`, `buildStandardHumanoidArchetype()`, `RagdollPoseSoA`, `ConsciousnessState`, `NeuralStimulusKind`, `NeuralReflexEvent`, `BoneToneState`, `NeuralDelayRing`, `BiomechanicalToneSolver`, `RagdollSolverScratch`, `RagdollControlBuffer`, `applyXpbdPairPositionCorrection()`, `resolveSelfCollisions()`, `measureMaxSelfCollisionPenetrationMm()`, `stepAnatomicalRagdoll()` |
| **`EuphoriaBalanceController.hpp`** | `EuphoriaBalanceControllerConfig::loadDefaultConfig`, `DynamicSupportPolygon`, `GrabAnchorKind` (`RailingSegment`, `LedgeEdge`, `PropRim`, `OpponentLimb`, `DragOrPinTarget`), `GrabAnchor`, `GrabHandState`, `RagdollGrabSolver`, `BalanceRegime` (`Balanced`, `StumbleStepping`, `FallBracing`, `GrabbingArrest`, `Limp`), `EuphoriaTelemetry`, `EuphoriaBalanceController` |
| **`PoseMatchedGetUpAndCrowd.hpp`** | `PoseMatchedGetUpAndCrowdConfig::loadDefaultConfig`, `ExtendedRestingPosture` (`Unknown`, `Prone`, `Supine`, `LeftSide`, `RightSide`, `WallSlump`, `StairDrape`), `GetUpPostureProfile`, `ExtendedGetUpClassification`, `classifyExtendedRestingPosture()`, `GetUpStepTelemetry`, `ContactAwareGetUpController`, `RagdollLodTier` (`Tier0_Hero`, `Tier1_Mid`, `Tier2_Sleeping`), `SleepingCapsule`, `CrowdStepStats`, `CrowdRagdollPool` (`configure`, `registerArchetype`, `spawnRagdoll`, `updateDistanceLods`, `applyImpulse`, `disturbInRadius`, `step`, `computeStateDigest`) |

---

## 10. Automated Verification Map & Troubleshooting Matrix

### 10.1 Automated Proof & Benchmark Suite Mapping

| Suite / Test Function | Verified Claims & Quantitative Assertions |
| :--- | :--- |
| `tests/JoltPhysicsUpgradeTest.cpp`: `testArticulatedRagdollAndDetachment()` | ECS `fx::Effect` dispatch of all 5 messages (`PartDamageMsg`, `DetachPartMsg`, `HitImpulseMsg`, `KnockdownMsg`, `RecoverStandMsg`), exact detachment velocity inheritance, `CollectiblePartComponent` spawn, `MemberDetachedEvent` emission, additive recoil decay, Prone/Supine stand-up recovery |
| `tests/FrontierRagdollTest.cpp`: `testConfigs()` | All 3 mirrored Frontier JSON configs parse cleanly via `ConfigRegistry`; strict rejection of unknown keys & `dazed_latency_max_s < dazed_latency_min_s` range violation |
| `tests/FrontierRagdollTest.cpp`: `testEuphoriaBalanceAndGrab()` | Capture-Point stumble stepping recovers balance; arm windmilling & counter-twist engage; floor/wall fall-bracing + chin tuck proves **`< 0.50×` limp head impact velocity**; railing clasp arrests fall and releases cleanly when `F_pull > F_gripMax`; kinematic drag/pin across stairs |
| `tests/FrontierRagdollTest.cpp`: `testAnatomicalConstraintsAndTone()` | **3A:** Shoulder flexes freely to `+160°` while backward extension blocks at `-45°` with zero rubbery snap-back; Hip `+115°` flex vs `-30°` block.<br>**3B:** Self-collision OFF `> 20 mm` limb pretzeling vs ON **`0.0 mm`**.<br>**3C:** Left knee injury drops left stiffness `< 0.25×` right and triggers unilateral left buckling; `Dazed` delays brace reflex within **`140–220 ms`** (`~180 ms`); `Unconscious` triggers peak spasm `> 0.85` followed by exponential relaxation to heavy rest. |
| `tests/FrontierRagdollTest.cpp`: `testSixPostureGetUp()` | Classifies all 6 postures (`Prone`, `Supine`, `LeftSide`, `RightSide`, `WallSlump`, `StairDrape`); verifies flush hand push contact (`<= 1.5 cm`), C1 smoothness (`< 0.018 rad/frame`), `0.0 mm` floor/wall clip, `0` heap allocations |
| `tests/FrontierRagdollTest.cpp`: `testCrowdPoolAndConfigOverrides()` | 64 Mixed-LOD & 64 All-Tier0 Hero **`< 500 µs` on 18C**; `1T == 18T` exact FNV-1a bit parity; 64 Tier2 sleeping **`< 5 µs`** (`0` active stepped) + instant blast wake; 48-bone boss (`0` allocs) & 256 active crowd (`1T == 18T`, `0` allocs); **`>= 15×` less memory than UE 5.9 Chaos** |

### 10.2 Production Troubleshooting Matrix

| Symptom | Root Cause | Diagnostic Check | Verified Resolution |
| :--- | :--- | :--- | :--- |
| **Ragdoll shoots upward toward the sky on frame 1** | Positive `+9.80665` copied from `euphoria_balance_controller_config.json` into `anatomical_ragdoll_constraints_config.json` | Inspect `gravity_mps2` sign in both configs (§1.3 & §6.4) | Anatomical MUST be **`-9.80665`**; Euphoria MUST be **`+9.80665`** |
| **Config fails to load when changing `euphoria_balance_controller_config.json` gravity to `-9.81`** | `EuphoriaBalanceControllerConfig` validates `gravity_mps2 >= 0.01f` | Check `ConfigErrorCode::RangeViolation` | Always supply positive magnitude (`9.80665`) to Euphoria config |
| **`DetachablePartComponent::armorMultiplier` has zero effect on incoming damage** | Both `ArticulatedBodyComponent` and `DetachablePartComponent` are attached to the same entity and `ArticulatedBodyComponent` runs first (`prior.handlersVisited != 0`) | Check `PartDamageReply::handlersVisited` & component layout (§2.6) | Mount `DetachablePartComponent` on a dedicated sub-entity per armor plate |
| **Detached armor plates pass straight through their former owner** | Custom detachment code forgot to clear the Jolt-style intra-ragdoll collision group | Inspect `world.storage().collisionGroup[slot]` | Always use `ArticulatedRig::detachPart()`, which resets `setBodyCollisionGroup(slot, 0u)` atomically |
| **Ragdoll stays stuck in `Tier1_Mid` even when the player walks right next to it (`< 5 m`)** | Ragdoll was originally spawned with `Tier1_Mid`, so `slot.hero == nullptr` and `updateDistanceLods()` cannot promote it | Inspect `pool.euphoriaOf(id) == nullptr` (§6.4) | Spawn actors that may ever become Hero close-ups with `Tier0_Hero`, then let `updateDistanceLods()` demote distant ones to `Tier1_Mid` |
| **Setting `tier1_bone_count = 6` in JSON still simulates 11 bones in `Tier1_Mid`** | `CrowdRagdollPool` uses `arch.tier1BoneIndices` populated from `RagdollBoneDesc::tier1ProxyMember`, ignoring `tier1_bone_count` (§6.4) | Print `arch.tier1BoneIndices.size()` | Toggle `RagdollBoneDesc::tier1ProxyMember` directly when building your `RagdollArchetype` |
| **Limb bounces back like rubber when hitting elbow/shoulder end-stop** | Running too few substeps (`< 2`) or zeroing `ligament_viscous_damping_nms` | Check `substeps_per_frame` & Stage 5 velocity arrest in `stepAnatomicalRagdoll()` | Restore `substeps_per_frame = 2` (or `4` for extreme impacts), `ligament_viscous_damping_nms = 14.0`, `ligament_soft_onset_ratio = 0.78` |
| **Forearms clip through chest or thighs cross through each other** | `enableSelfCollision = false`, `Tier1_Mid` active (self-collision disabled on Tier1), or bind pose had arms overlapping torso (`exclude_bind_overlaps` excluded them!) | Run `measureMaxSelfCollisionPenetrationMm()` & inspect `arch.selfCollision.isExcluded(a, b)` | Author bind pose in a slight A-pose (like `y = ±20.5 cm` in `buildStandardHumanoidArchetype`) so forearm-torso and thigh-thigh pairs stay active, or call `selfCollision.setExcluded(a, b, false)` + `rebuildActivePairs()` |
| **Character gets up into a wall instead of pushing off it** | Wall not added to `EnvironmentSurfaceQuery::walls` or `spineDirW.z < 0.32` | Inspect `ExtendedGetUpClassification::{posture, hasWallSupport, wallNormal}` | Populate `env.walls` near the ragdoll (from `SceneQueryWorld`/`QBVH4` probe) before calling `ContactAwareGetUpController::beginGetUp()` |
| **48-bone boss ragdoll allocates heap memory during simulation** | `initial_bone_capacity` (`32`) or `initial_exclusion_pair_capacity` (`512`) was left at defaults, or `initial_capsule_capacity` was raised instead of `initial_bone_capacity` | Check `AnatomicalRagdollConstraintsConfig` & `PoseMatchedGetUpAndCrowdConfig::initialBonesPerRagdoll` | Raise `initial_bone_capacity >= 48`, `initial_bones_per_ragdoll >= 48`, and `initial_exclusion_pair_capacity >= 2048` before calling `CrowdRagdollPool::configure()` |


---

## 11. Mathematical, XPBD & ARM64 NEON Deep-Dive (`ragdoll_math` & `stepAnatomicalRagdoll`)

### 11.1 Numerical Precision Primitives (`ragdoll_math`)

All three Frontier Ragdoll headers share the numerically hardened quaternion and segment math library in `AnatomicalRagdollConstraints.hpp`:

1. **Kahan / Markley Geodesic Quaternion Angle (`quatAngleBetween(a, b)`):**
   Naive `2 * acos(clamp(|dot(a, b)|, 0, 1))` suffers catastrophic floating-point cancellation near `dot -> 1.0`, losing half of FP32's significand bits for small C1 frame-to-frame rotations (`< 0.018 rad`). `quatAngleBetween()` aligns hemispheres (`if dot(a, b) < 0: b = -b`) and computes:
   $$
   \theta(a, b) = 4\,\operatorname{atan2}\!\big(\|a - b\|_2,\; \|a + b\|_2\big) \in [0, \pi]
   $$
   This stays accurate to full machine epsilon (`~1e-7 rad`) across the entire `[0, pi]` domain, ensuring `ContactAwareGetUpController::peakAngularJumpRad_` and `get_up_max_step_angular_rad` clamping are exact.
2. **Taylor-Guarded Exponential Map (`rotVecToQuat(r)`):**
   When $\|r\|^2 < 10^{-8}$, evaluates $\sin(\theta/2)/\theta \approx \tfrac{1}{2} - \tfrac{\theta^2}{48}$ and $\cos(\theta/2) \approx 1 - \tfrac{\theta^2}{8}$ with zero `0/0` division risk; integrates world angular velocity via left-multiplied exponential map:
   $$
   q_{t+\Delta t} = \operatorname{normalize}\!\Big(\exp(\tfrac{1}{2}\omega_{\text{world}}\Delta t)\otimes q_t\Big)
   $$
3. **Exact Swing-Twist Decomposition (`decomposeSwingTwist(q, twistAxis)`):**
   Decomposes any bind-relative orientation $q_\Delta = q_{\text{bind}}^{-1} \otimes q_{\text{rel}}$ (canonicalized to $q_w \ge 0$) into $q_\Delta = q_{\text{swing}} \otimes q_{\text{twist}}$ where $q_{\text{twist}}$ rotates purely around unit `twistAxis` ($\hat{a}$):
   - Projects the imaginary vector onto $\hat{a}$: $p = (v \cdot \hat{a})\,\hat{a}$.
   - If $\|p\|^2 + q_w^2 < 10^{-12}$ (exact $180^\circ$ perpendicular swing singularity), safely returns `qTwist = identity`, `twistAngle = 0`, `qSwing = q`.
   - Otherwise normalizes $q_{\text{twist}} = \operatorname{normalize}(p, q_w)$, extracts signed $\theta_{\text{twist}} = 2\,\operatorname{atan2}(v \cdot \hat{a}\,/\,\|q_{\text{twist}}\|,\; q_{\text{twist}, w})$, and recovers pure swing $q_{\text{swing}} = \operatorname{normalize}(q \otimes q_{\text{twist}}^{-1})$.
4. **Zero-Matrix World Inverse Inertia Projection (`invInertiaAlongAxis` & `applyInvInertiaWorld`):**
   Instead of storing a 36-byte world-space $3\times 3$ inverse inertia tensor per bone per step, OrraMetal stores only a 3-float principal diagonal `invInertiaDiagKgM2` inside the immutable shared `RagdollArchetype` and rotates vectors on demand:
   $$
   w_{\text{axis}} = (R^T \hat{n})^T \, I_{\text{local}}^{-1} \, (R^T \hat{n}), \qquad \Delta\omega_{\text{world}} = R \Big(I_{\text{local}}^{-1} \big(R^T \tau_{\text{world}}\,\Delta t\big)\Big)
   $$
   This saves `36 B × N_bones` per ragdoll in RAM while requiring only two fast quaternion-vector products (`quatRotateInv` + `quatRotate`).

### 11.2 XPBD Positional & Angular Limit Solver Equations

Inside `stepAnatomicalRagdoll()`, every substep ($\Delta t = \Delta t_{\text{frame}} / \text{substeps\_per\_frame}$, default `1/120 s` at 60 Hz) executes:

1. **Ball-Socket 3-DOF Anchor & Self-Collision XPBD (`applyXpbdPairPositionCorrection`):**
   Given world contact/anchor points $c_A, c_B$, unit direction $\hat{n}$ (`B -> A`), error $C = d_{\text{cm}} \cdot 0.01\text{ m}$, compliance $\alpha_{\text{phys}}$, and scaled compliance $\tilde{\alpha} = \alpha_{\text{phys}} / \Delta t^2$:
   $$
   r_A = (c_A - x_A)\cdot 0.01, \qquad r_B = (c_B - x_B)\cdot 0.01
   $$
   $$
   w_A = m_A^{-1} + (r_A \times \hat{n})^T I_{A,\text{world}}^{-1}(r_A \times \hat{n}), \qquad w_B = m_B^{-1} + (r_B \times \hat{n})^T I_{B,\text{world}}^{-1}(r_B \times \hat{n})
   $$
   $$
   \Delta\lambda = \frac{C}{w_A + w_B + \tilde{\alpha}}, \qquad \Delta x_A = +\frac{\Delta\lambda}{m_A}\hat{n}, \qquad \Delta x_B = -\frac{\Delta\lambda}{m_B}\hat{n}
   $$
   $$
   \Delta\theta_A = I_{A,\text{world}}^{-1}\big(r_A \times (\Delta\lambda\,\hat{n})\big), \qquad \Delta\theta_B = -I_{B,\text{world}}^{-1}\big(r_B \times (\Delta\lambda\,\hat{n})\big)
   $$
   Default anchor compliance `joint_anchor_compliance = 1e-5` keeps sockets virtually inextensible across high-impulse impacts without hard-constraint numerical explosion.
2. **Asymmetric 4-Quadrant Angular Limit XPBD Projection:**
   When `evaluateAsymmetricEnvelope()` reports `ev.violated == true`:
   - Computes desired world child orientation $q_{C,\text{des}} = q_P \otimes q_{\text{clampedRel}}$ and angular error vector $e = \text{rotVec}(q_{C,\text{des}} \otimes q_C^{-1})$ with magnitude $\phi = \|e\|$ and unit axis $\hat{u} = e / \phi$.
   - Computes generalized rotational inverse masses $w_P = \hat{u}^T I_P^{-1} \hat{u}$, $w_C = \hat{u}^T I_C^{-1} \hat{u}$, and $\Delta\lambda = \phi / (w_P + w_C + \text{limit\_compliance} / \Delta t^2)$.
   - Applies equal-and-opposite inertia-weighted quaternion updates: $q_C \leftarrow \exp(\Delta\lambda w_C \hat{u}) \otimes q_C$ and $q_P \leftarrow \exp(-\Delta\lambda w_P \hat{u}) \otimes q_P$.
3. **Stability Clamps & Stribeck Ground Settling:**
   - **Per-Substep Motor/Ligament Impulse Clamp:** Limits `|dw|` to `18.0f * dt * 60.0f` rad/s per substep to prevent extreme torque stiffness from overshooting thin bones like hands (`0.5 kg`).
   - **Derived Velocity Safety Caps:** After XPBD position/orientation correction, derived velocities are clamped at **`35.0 m/s`** linear and **`45.0 rad/s`** angular — preserving violent explosion throws while guarding against numerical spikes on corner pinches.
   - **Low-Speed Contact Rolling Damping:** For any bone whose lowest capsule endpoint lies within `0.75 cm` of ground (`lowZ <= groundZ + r + 0.75`) and whose speed squared is `< 0.64 m²/s²` (`< 0.8 m/s`), scales `vel *= 0.90f` and `angVel *= 0.84f` per substep, cleanly arresting micro-rolling so settled ragdolls cross `sleep_linear_threshold_mps = 0.08` and enter `0 µs` `Tier2_Sleeping` promptly!

### 11.3 ARM64 NEON Vectorized Hot Loops in `RagdollPoseSoA`

Because `RagdollPoseSoA` stores 20 contiguous float channels padded to `stride4` (`(boneCount + 3) & ~3`), three hot loops run 4 bones/pairs per NEON cycle with zero gather/scatter overhead:

1. **4-Wide Symplectic Velocity & Position Integrator (`stepAnatomicalRagdoll` Stage 1):**
   Processes `i = 0, 4, 8, ... < stride4`:
   - `vz = vmulq_f32(vaddq_f32(vld1q_f32(velZ + i), vGzDt), vDamp)`
   - `posZ = vfmaq_f32(vld1q_f32(posZ + i), vz, vDtCm)` (fused multiply-add!)
   - `angVelX/Y/Z = vmulq_f32(vld1q_f32(angVel + i), vAngDamp)`
   For a 17-bone humanoid (`stride4 = 20`), the entire skeleton integrates linearly in **only 5 NEON loop iterations**.
2. **4-Wide Capsule Bounding-Sphere Coarse Screening (`ragdoll_math::screenCapsulePairs4`):**
   Loads 4 candidate `(a, b)` capsule midpoints and `reachSum = reach[a] + reach[b] + margin`, computes squared center distance via chained `vfmaq_f32`, compares `vcleq_f32(d2, r2)`, and packs a 4-bit active mask decoded via `__builtin_ctz(mask)`. Rejects `~80–95%` of non-adjacent pairs before scalar `closestPointsSegments()` is ever touched.
3. **4-Wide Energy-Gate Sleep Detector (`CrowdRagdollPool::computeMaxSpeeds`):**
   Computes `vMaxV2 = vmaxq_f32(vMaxV2, v2)` and `vMaxW2 = vmaxq_f32(vMaxW2, w2)` across `stride4` lanes and finishes with two single-instruction ARMv8 horizontal reductions (`vmaxvq_f32(vMaxV2)`, `vmaxvq_f32(vMaxW2)`).

---

## 12. Detailed Structural Reference, Biomechanical Curves & 2-Bone Arm IK

### 12.1 `NeuralDelayRing` Circular Buffer Layout & Semantics

```text
================================================================================
  NeuralDelayRing (Pre-Reserved Circular FIFO — Zero Steady-State Allocations)
================================================================================
  ring_[0 .. cap-1]   (default cap = initial_delay_ring_capacity = 16)
  Each entry: NeuralReflexEvent { triggerTimeS, kind, comPosCm, comVelMps,
                                  threatDir, magnitude } (56 Bytes)

  +------+------+------+------+------+------+------+------+
  | [0]  | [1]  | [2]  | [3]  | [4]  | ...  | [14] | [15] |
  +------+------+------+------+------+------+------+------+
            ^                   ^
          head_            tail = (head_ + count_) % cap
        (oldest)            (next push slot)

  push(ev):
    - If count_ < cap: write ring_[tail], ++count_
    - If count_ == cap: overwrite ring_[head_], head_ = (head_ + 1) % cap
      (strictly bounded memory; zero heap growth even under rapid hit spam!)
  popMatured(currentTimeS, latencyS, out):
    - Peek ring_[head_]; if (currentTimeS - triggerTimeS) + 1e-6f < latencyS -> false
    - Else copy to out, head_ = (head_ + 1) % cap, --count_ -> true
================================================================================
```

### 12.2 `BiomechanicalToneSolver` Exact Response Curve Table

This table tabulates exact live outputs of `BiomechanicalToneSolver::step()` under default `anatomical_ragdoll_constraints_config.json` parameters:

| Consciousness State / Condition | `activeReflexLatencyS()` | Global `stiffnessScale` | Global `maxTorqueScale` | Global `dampingScale` | `spasmTorqueNm` | Behavioral Effect |
| :--- | :---: | :---: | :---: | :---: | :---: | :--- |
| **`Alert`** (`exertion = 0.0`) | **`0.030 s`** (`30 ms`) | `1.000` | `1.000` | `1.000` | `0.0` | Crisp stance, immediate stumble & fall-brace |
| **`Exerted`** (`exertion = 0.5`) | **`0.050 s`** (`50 ms`) | `0.675` | `0.675` | `0.822` | `0.0` | Heavier sway, slightly slower reflex |
| **`Exerted`** (`exertion = 1.0`) | **`0.070 s`** (`70 ms`) | `0.350` | `0.350` | `0.592` | `0.0` | Fatigued muscles (`exertion_min_stiffness_scale`) |
| **`Dazed`** (`exertion = 0.0`, default) | **`0.180 s`** (`[140, 220] ms`) | `0.650` | `0.700` | `0.800` | `0.0` | Visibly delayed fall-brace & stumble reaction |
| **`Unconscious` / `Dead`** (`t = 0.09 s`, mid-spasm) | *(disabled)* | `0.900` | `0.900` | `0.900` | **`18.0 N·m`** | Peak bell-shaped neurogenic flexor twitch (`sin(pi/2)`) |
| **`Unconscious` / `Dead`** (`t = 0.18 s`, spasm end) | *(disabled)* | `0.550` | `0.550` | `0.631` | `0.0` | Onset of post-spasm exponential relaxation |
| **`Unconscious` / `Dead`** (`t = 0.53 s`, `+1 τ`) | *(disabled)* | `0.202` | `0.202` | `0.346` | `0.0` | Heavy sagging into floor/stairs |
| **`Unconscious` / `Dead`** (`t = 1.58 s`, `+4 τ`) | *(disabled)* | `0.010` | `0.010` | `0.188` | `0.0` | Fully limp with `0.18×` passive tissue damping |
| **Unilateral `LeftKnee` injury = `1.0`** (`Alert`) | `0.030 s` | Knee: **`0.120`**<br>Hip/Ankle: **`0.516`**<br>Right leg: **`1.000`** | Knee: **`0.150`**<br>Hip/Ankle: **`0.533`**<br>Right leg: **`1.000`** | Knee: `0.346`<br>Hip/Ankle: `0.718` | `0.0` | `0.55×` coupled limb weakness drives unilateral left collapse! |

### 12.3 Built-In 6-Posture `GetUpPostureProfile` Table & 2-Bone Arm IK (`pinArmToContact`)

Every `ContactAwareGetUpController::configure()` pre-populates these exact 6 profiles verbatim (plus dynamic slots via `registerCustomPostureProfile()`):

| `ExtendedRestingPosture` | `midLiftArcCm` | `midPelvisPitchRad` | `midPelvisRollRad` | `useLeftHandPush` | `useRightHandPush` | `pushOffWall` | `pushOffUpperStair` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **`Prone` (`1`)** | `14.0 cm` | `+0.30 rad` | `0.00 rad` | `true` | `true` | `false` | `false` |
| **`Supine` (`2`)** | `16.0 cm` | `-0.35 rad` | `0.00 rad` | `true` | `true` | `false` | `false` |
| **`LeftSide` (`3`)** | `14.0 cm` | `+0.15 rad` | `-0.25 rad` | `true` | `true` | `false` | `false` |
| **`RightSide` (`4`)** | `14.0 cm` | `+0.15 rad` | `+0.25 rad` | `true` | `true` | `false` | `false` |
| **`WallSlump` (`5`)** | `10.0 cm` | `+0.20 rad` | `0.00 rad` | `true` | `true` | **`true`** | `false` |
| **`StairDrape` (`6`)** | `18.0 cm` | `+0.28 rad` | `0.00 rad` | `true` | `true` | `false` | **`true`** |

**Exact 2-Bone Analytical Arm IK (`pinArmToContact`) Geometry:**
During `u < get_up_push_off_phase_end` (`0.48`), a smooth bell weight `smoothPinW = smoothstep(min(1, 1.25 * sin(pi * u / pushEnd)))` peaks cleanly at `1.0` mid-push-off while ramping smoothly to `0` at both ends (preserving C1 continuity):

```text
                      elbowPos  (bent along ortho = normalize(elbowHint - proj))
                         /\
                 l1     /  \     l2
          (upperArm)   /    \   (forearm)
                      / a    \
        shoulderPos  *--------*  clampedHand  (d = clamp(|goalHand - shoulder|,
                                               |l1 - l2| + 2.0 cm, l1 + l2 - 0.5 cm))

  Law of Cosines:
    cos(a) = clamp((l1^2 + d^2 - l2^2) / (2 * l1 * d), -1, +1)
    sin(a) = sqrt(max(0, 1 - cos(a)^2))
    elbowPos = shoulderPos + dir * (l1 * cos(a)) + ortho * (l1 * sin(a))

  Result: Upper arm & forearm midpoints + quatFromTo(-Z -> boneDir) SLERP smoothly
          by smoothPinW while hand plants FLUSH onto floor, vertical wall, or upper stair!
```

### 12.4 Complete Field-by-Field Telemetry & Core Struct Reference

| Struct | Complete Verbatim Fields |
| :--- | :--- |
| **`EuphoriaTelemetry`** (`EuphoriaBalanceController.hpp`) | `BalanceRegime regime`, `V3 comPosCm`, `V3 comVelMps`, `V2 capturePointXYCm`, `V2 supportClosestXYCm`, `float comHeightCm`, `float cpDistOutsideCm`, `float pelvisUprightDot`, `uint32_t stumbleStepsTaken`, `bool swingLegIsLeft`, `float swingPhase01`, `V3 activeStepTargetCm`, `float windmillTorqueNm`, `float torsoCounterTwistNm`, `bool braceReflexActive`, `bool braceTargetIsWall`, `float braceActivationTimeS`, `float headTuckAngleRad`, `float peakHeadSpeedMps`, `uint32_t activeGrabHands` |
| **`GrabAnchor`** (`EuphoriaBalanceController.hpp`) | `uint32_t id`, `GrabAnchorKind kind`, `V3 pointACm`, `V3 pointBCm`, `V3 gripNormal`, `V3 anchorVelMps`, `float maxGripForceOverrideN`, `uint32_t pinnedBoneIndex`, `bool active` |
| **`GrabHandState`** (`EuphoriaBalanceController.hpp`) | `uint32_t boneIndex`, `uint32_t anchorId`, `bool grabbing`, `bool releasedByOverload`, `V3 worldGrabPointCm`, `float currentPullForceN`, `float peakPullForceN`, `float gripEndurance01`, `float releaseCooldownS` |
| **`ExtendedGetUpClassification`** (`PoseMatchedGetUpAndCrowd.hpp`) | `ExtendedRestingPosture posture`, `float worldYawRad`, `V3 rootPosCm`, `V3 standOriginCm`, `V3 pelvisForwardWorld`, `V3 pelvisUpWorld`, `V3 pelvisRightWorld`, `float terrainHeightSpanCm`, `bool hasWallSupport`, `V3 wallContactPointCm`, `V3 wallNormal`, `V3 leftHandPushTargetCm`, `V3 rightHandPushTargetCm`, `V3 pushSurfaceNormal`, `bool useLeftHandPush`, `bool useRightHandPush` |
| **`GetUpStepTelemetry`** (`PoseMatchedGetUpAndCrowd.hpp`) | `ExtendedRestingPosture posture`, `float progress01`, `float maxAngularJumpRad`, `float minHandSurfaceErrorCm`, `float maxFloorClipMm`, `bool handPushContactVerified`, `bool finished` |
| **`CrowdStepStats`** (`PoseMatchedGetUpAndCrowd.hpp`) | `uint32_t totalRagdolls`, `uint32_t activeTier0`, `uint32_t activeTier1`, `uint32_t sleepingTier2`, `uint32_t activeStepped` |
| **`BoneJointSpec`** (`ArticulatedRagdoll.hpp`) | `RagdollJointType type`, `V3 localAnchorParentCm`, `V3 localAnchorChildCm`, `V3 hingeAxisLocal`, `V3 hingeRefLocal`, `float minAngleRad`, `float maxAngleRad`, `float swingLimitYRad`, `float swingLimitZRad`, `float twistMinRad`, `float twistMaxRad`, `float baseMotorStiffness`, `float baseMotorDamping`, `float baseMaxTorqueNm`, `float breakImpulseNs` |
| **`BoneDef`** (`ArticulatedRagdoll.hpp`) | `uint32_t boneIndex`, `int32_t parentBone`, `ConvexShape shape`, `float massKg`, `float friction`, `float restitution`, `Transform localBind`, `BoneJointSpec joint`, `bool detachable`, `bool collectibleOnDetach`, `float maxStructuralHealth` |
| **`MemberDetachedEvent`** (`ArticulatedRagdoll.hpp`) | `ecs::Entity ownerEntity`, `ecs::Entity spawnedPartEntity`, `uint32_t rigId`, `uint32_t partIndex`, `uint32_t boneIndex`, `uint64_t dynamicBodyId`, `uint32_t dynamicBodySlot`, `V3 inheritedVelMps`, `V3 inheritedAngVelRadS`, `bool collectible` |
| **`ArticulatedRig::BoneRuntime`** (`ArticulatedRagdoll.hpp`) | `BoneDef def`, `uint32_t bodySlot`, `uint64_t bodyId`, `uint32_t jointIndex`, `RagdollJointType jointType`, `Transform currentPose`, `Transform prevPose`, `V3 animVelMps`, `V3 animAngVelRadS`, `Transform snapshotPose`, `AdditiveRecoilState recoil`, `bool detached`, `bool poseInitialized` |
| **`DetachablePartState`** (`ArticulatedRagdoll.hpp`) | `uint32_t partIndex`, `uint32_t boneIndex`, `float health`, `float maxHealth`, `bool detached`, `bool collectible`, `uint64_t dynamicBodyId`, `uint32_t dynamicBodySlot`, `ecs::Entity spawnedEntity` |
| **`AdditiveRecoilState`** (`ArticulatedRagdoll.hpp`) | `V3 posOffsetCm`, `V3 posVelCmS`, `V3 rotOffsetRad`, `V3 rotVelRadS`, `float posStiffness` (`140`), `float posDamping` (`20`), `float rotStiffness` (`160`), `float rotDamping` (`22`) |
| **`CollectiblePartComponent`** (`ArticulatedRagdoll.hpp`) | `Traits = TraitsList<CollectiblePartTrait>`, `uint32_t sourceRigId`, `uint32_t partIndex`, `uint32_t boneIndex`, `uint64_t dynamicBodyId`, `uint32_t dynamicBodySlot`, `bool collectible`, `bool collected` |
| **`GetUpClassification`** (`ArticulatedRagdoll.hpp`) | `RestingPosture posture` (`Unknown`/`Prone`/`Supine`), `float worldYawRad`, `V3 rootPosCm`, `V3 pelvisForwardWorld`, `V3 pelvisUpWorld` |
| **`EnvironmentSurfaceQuery`** (`AnatomicalRagdollConstraints.hpp`) | `TerrainMode mode` (`Flat`/`Slope`/`Stairs`), `float flatGroundZCm`, `float surfaceFriction`, `float slopeX/Y`, `float slopeOriginXCm/YCm`, `float stairStartXCm`, `float stairRunCm` (`30.0`), `float stairRiseCm` (`18.0`), `int32_t stairStepCount` (`12`), `vector<WallPlaneDesc> walls`, `CustomGroundFn customGround`, `void* customUser` |

### 12.5 `ArticulatedRig` vs `ParallelPhysicsWorld` Joint Binding Layout

When `ArticulatedRig::build()` binds child bones into `ParallelPhysicsWorld`, every joint receives a deterministic 64-bit composite ID `(uint64_t(rigId) << 32) | (boneIndex + 1u)` and maps fields 1:1 as follows:

| `BoneJointSpec` Field | `HingeJoint` Target Field | `ConeTwistJoint` Target Field | Notes |
| :--- | :--- | :--- | :--- |
| `localAnchorParentCm` / `ChildCm` | `localAnchorACm` / `localAnchorBCm` | `localAnchorACm` / `localAnchorBCm` | Joint pivot in parent/child local cm |
| `hingeAxisLocal` / `hingeRefLocal` | `localAxisA/B`, `localRefA/B` | *(unused)* | Hinge axis & zero-angle reference |
| `minAngleRad` / `maxAngleRad` | `minAngleRad` / `maxAngleRad` (`enableLimits = true`) | *(unused)* | 1-DOF hinge angular stops |
| `swingLimitYRad` / `ZRad` | *(unused)* | `swingLimitYRad` / `ZRad` (`enableSwingLimit = true`) | Elliptical cone swing stops |
| `twistMinRad` / `twistMaxRad` | *(unused)* | `twistMinRad` / `twistMaxRad` (`enableTwistLimit = true`) | Axial twist stops |
| `baseMotorStiffness` / `Damping` / `MaxTorqueNm` | `motor.{stiffness, damping, maxForceOrTorque}` (`MotorMode::Position`) | `motorStiffness`, `motorDamping`, `maxMotorTorqueNm` (`enableMotor = true`) | Scaled dynamically by `max(motorStrength, activeBalanceGain)` |
| `breakImpulseNs` | `breakImpulseNs` | `breakImpulseNs` | `0.0` = unbreakable unless `detachPart()` sets `broken = true` |


---

## 13. Advanced Authoring Recipes: 48-Bone Bosses, Hybrid Armored Characters & Cross-Domain Coupling

### 13.1 Recipe 5: 48-Bone Multi-Limbed Boss Archetype (Zero Arbitrary Ceilings, Zero Allocs)

Because `RagdollArchetype`, `SelfCollisionMatrix`, `RagdollPoseSoA`, and `CrowdRagdollPool` impose **zero fixed bone or pair ceilings**, authoring a 48-bone winged/quadruped/tentacled boss requires only raising the mirrored initial reservation hints before `finalize()` and `configure()`:

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp"

using namespace engine::core;
using namespace engine::physics::ragdoll::frontier;

RagdollArchetype build48BoneBossArchetype( const AnatomicalRagdollConstraintsConfig& cfg ) {
    RagdollArchetype boss{};
    boss.bones.resize( 48u );

    // 0..7: Heavy segmented spine + tail + head (8 core trunk bones)
    for ( uint32_t i = 0u; i < 8u; ++i ) {
        auto& b = boss.bones[i];
        b.boneIndex = i;
        b.parentBone = ( i == 0u ) ? -1 : int32_t( i - 1u );
        b.zone = ( i == 0u ) ? AnatomicalZone::Pelvis
                             : ( i < 6u ? AnatomicalZone::Spine : AnatomicalZone::Head );
        b.massKg = ( i < 4u ) ? 45.0f : 22.0f;
        b.bindPosWorldCm = V3{ float( i ) * 28.0f, 0.0f, 160.0f };
        b.capsule = BoneCapsuleDesc{ V3{ 1.0f, 0.0f, 0.0f }, 12.0f, 14.0f };
        b.envelope = ( i == 0u ) ? AsymmetricJointEnvelope{ AnatomicalJointKind::Free }
                                 : AsymmetricJointEnvelope::makeSpinePreset();
        b.tier1ProxyMember = ( i % 2u == 0u ); // Compact Tier1 proxy skeleton
        if ( b.parentBone >= 0 ) {
            const V3 jPos = 0.5f * ( b.bindPosWorldCm + boss.bones[uint32_t( b.parentBone )].bindPosWorldCm );
            b.localAnchorParentCm = jPos - boss.bones[uint32_t( b.parentBone )].bindPosWorldCm;
            b.localAnchorChildCm = jPos - b.bindPosWorldCm;
        }
    }

    // 8..47: 8 articulated limbs/appendages x 5 segments each (= 40 bones -> 48 total!)
    for ( uint32_t limb = 0u; limb < 8u; ++limb ) {
        const uint32_t rootSpine = 1u + ( limb / 2u );
        const float sideSign = ( limb % 2u == 0u ) ? 1.0f : -1.0f;
        for ( uint32_t seg = 0u; seg < 5u; ++seg ) {
            const uint32_t idx = 8u + limb * 5u + seg;
            auto& b = boss.bones[idx];
            b.boneIndex = idx;
            b.parentBone = ( seg == 0u ) ? int32_t( rootSpine ) : int32_t( idx - 1u );
            b.zone = ( sideSign > 0.0f ) ? AnatomicalZone::LeftArm : AnatomicalZone::RightArm;
            b.massKg = 14.0f - 2.0f * float( seg );
            b.bindPosWorldCm = V3{
                boss.bones[rootSpine].bindPosWorldCm.x,
                sideSign * ( 38.0f + float( seg ) * 24.0f ),
                145.0f - float( seg ) * 24.0f
            };
            b.capsule = BoneCapsuleDesc{ V3{ 0.0f, 0.0f, 1.0f }, 11.0f, 6.5f - 0.6f * float( seg ) };
            b.envelope = ( seg == 0u ) ? AsymmetricJointEnvelope::makeShoulderPreset( sideSign > 0.0f )
                                       : AsymmetricJointEnvelope::makeElbowPreset();
            b.tier1ProxyMember = ( seg == 0u || seg == 2u );

            const V3 pPos = boss.bones[uint32_t( b.parentBone )].bindPosWorldCm;
            const V3 jPos = 0.5f * ( b.bindPosWorldCm + pPos );
            b.localAnchorParentCm = jPos - pPos;
            b.localAnchorChildCm = jPos - b.bindPosWorldCm;
        }
    }

    boss.finalize( cfg );

    // Optional surgical exclusion override: prevent adjacent shoulder roots from fighting
    boss.selfCollision.setExcluded( 8u, 18u, true );
    boss.selfCollision.rebuildActivePairs();
    return boss;
}

void spawnAndStepBossZeroAlloc( ConfigRegistry& registry, const EnvironmentSurfaceQuery& env, float dt ) {
    auto anatCfg  = *AnatomicalRagdollConstraintsConfig::loadDefaultConfig( registry ).value();
    auto euphCfg  = *EuphoriaBalanceControllerConfig::loadDefaultConfig( registry ).value();
    auto crowdCfg = *PoseMatchedGetUpAndCrowdConfig::loadDefaultConfig( registry ).value();

    // Raise initial reservation capacities so 48-bone boss steps with ZERO heap allocations!
    anatCfg.initialBoneCapacity = 48u;
    anatCfg.initialExclusionPairCapacity = 2048u;
    crowdCfg.initialBonesPerRagdoll = 48u;

    CrowdRagdollPool pool;
    pool.configure( crowdCfg, anatCfg, euphCfg );
    const uint32_t bossArch = pool.registerArchetype( build48BoneBossArchetype( anatCfg ) );
    const uint32_t bossId = pool.spawnRagdoll(
        bossArch, RagdollLodTier::Tier0_Hero, V3{ 0.f, 0.f, 20.f },
        ragdoll_math::quatIdentity(), /*enableEuphoria=*/false, /*allowSleeping=*/true );

    (void)pool.applyImpulse( bossId, 4u, V3{ 420.f, -150.f, 80.f } );
    (void)pool.step( env, dt ); // Exact 0 steady-state allocations across all 48 bones!
}
```

### 13.2 Recipe 6: Hybrid Armored Character Composition & Live Exertion Coupling (`FOrraSim`)

When a hero character or elite knight wears **breakable, collectible armor** (`ArticulatedRagdoll.hpp`) while also requiring **Euphoria balance, knee-injury buckling, exertion fatigue, and 6-posture C1 get-up** (`Frontier`), compose both subsystems cleanly without duplicating simulation ownership:

1. **Single Exertion Authority:** Never invent a second ragdoll stamina meter! Read live effort/local-capacity `exertion01` directly from the character's single exertion simulation (`FOrraSim::UpdateEffort`) and feed it into `BiomechanicalToneSolver::setExertion(exertion01)` every tick.
2. **Ownership Split:**
   - **While Standing / Animated:** `ArticulatedRig::syncKinematicFromAnimation()` tracks armor bones kinematically (`collisionGroup = rigId + 1u`), processes `PartDamageMsg`/`DetachPartMsg`/`HitImpulseMsg`, spawns `CollectiblePartComponent` entities when armor breaks, and layers additive recoil onto the animated skeleton.
   - **On Stumble / Knockdown / Unconscious:** Snapshot live bone world transforms and velocities into `RagdollPoseSoA` (`setPos`/`setRot`/`setVel`/`setAngVel`), run `BiomechanicalToneSolver` + `EuphoriaBalanceController` + `stepAnatomicalRagdoll()`, and sync surviving attached armor sockets on `ArticulatedRig` from the live `RagdollPoseSoA` poses so detached plates continue tumbling independently inside `ParallelPhysicsWorld`!
   - **On Recovery:** Run `ContactAwareGetUpController::beginGetUp()` -> `step()` (6-posture surface-pinned C1 inertialized stand-up) until `tel.finished == true`, then hand continuous velocity and orientation cleanly back to animation + `TerrainIK`.

```cpp
// Bridge live FOrraSim exertion & Frontier RagdollPoseSoA with ArticulatedRig breakable armor:
void tickHybridArmoredCharacter(
    ArticulatedRig& armorRig,
    engine::physics::rigid::ParallelPhysicsWorld& rigidWorld,
    RagdollPoseSoA& frontierPose,
    const RagdollArchetype& arch,
    BiomechanicalToneSolver& tone,
    EuphoriaBalanceController& euphoria,
    ContactAwareGetUpController& getUp,
    const AnatomicalRagdollConstraintsConfig& anatCfg,
    const EnvironmentSurfaceQuery& env,
    RagdollSolverScratch& scratch,
    RagdollControlBuffer& ctrl,
    float simExertion01, // Read directly from FOrraSim::UpdateEffort — never a separate counter!
    bool ragdollActive,
    float dt )
{
    // 1. Couple live physiological fatigue into muscle stiffness & reflex latency
    tone.setExertion( simExertion01 );
    if ( simExertion01 > 0.75f && tone.consciousness() == ConsciousnessState::Alert )
        tone.setConsciousness( ConsciousnessState::Exerted );

    // 2. Step surviving attached armor recoil & already-detached dynamic armor plates in rigidWorld
    armorRig.step( rigidWorld, dt );

    if ( !ragdollActive )
        return;

    // 3. Step Frontier biomechanical ragdoll (or 6-posture C1 get-up if recovering)
    if ( getUp.isActive() ) {
        (void)getUp.step( frontierPose, arch, env, dt );
    } else {
        tone.step( dt );
        euphoria.step( frontierPose, arch, env, tone, ctrl, dt );
        (void)stepAnatomicalRagdoll( frontierPose, arch, anatCfg, env, &tone, &ctrl, scratch, dt, true );
    }

    // 4. Mirror live Frontier skeletal bone poses onto non-detached armor sockets in ParallelPhysicsWorld
    //    so breaking an armor plate mid-ragdoll inherits exact live ragdoll velocity!
    const uint32_t syncCount = std::min<uint32_t>(
        uint32_t( armorRig.bones.size() ), frontierPose.boneCount );
    for ( uint32_t i = 0u; i < syncCount; ++i ) {
        auto& br = armorRig.bones[i];
        if ( br.detached )
            continue;
        br.currentPose = { frontierPose.pos( i ), frontierPose.rot( i ) };
        rigidWorld.setBodyKinematic(
            br.bodySlot, frontierPose.pos( i ), frontierPose.rot( i ),
            frontierPose.vel( i ), frontierPose.angVel( i ) );
    }
}
```

### 13.3 Cross-Domain Ragdoll Integration Architecture

```mermaid
flowchart LR
    subgraph Exertion ["Single Physiological Exertion Model"]
        ORRA["FOrraSim::UpdateEffort ; (Live Fatigue & Local Capacity)"]
    end

    subgraph CombatECS ["ECS & Combat Messages"]
        FX["Entity::dispatch (fx::Effect) ; PartDamage / DetachPart / ; HitImpulse / Knockdown / RecoverStand"]
    end

    subgraph CollisionWorld ["Collision & Terrain Probes"]
        SQ["SceneQueryWorld / QBVH4 ; (Ground, Stairs & Wall Planes)"]
    end

    subgraph RagdollDomain ["Ragdoll Domain (Engine/Physics/Ragdoll)"]
        ARIG["ArticulatedRigSystem ; (Breakable Armor + Recoil)"]
        TONE["BiomechanicalToneSolver ; (NeuralDelayRing + Injury + Spasm)"]
        EUPH["EuphoriaBalanceController ; (ICP Stumble + Brace + Grab)"]
        XPBD["stepAnatomicalRagdoll ; (4-Quadrant + J-Ligament + NEON Self-Col)"]
        GETUP["ContactAwareGetUpController ; (6-Posture C1 Inertialized Stand-Up)"]
        POOL["CrowdRagdollPool ; (18-Core Tier0/Tier1/Tier2 0 us Sleep)"]
    end

    subgraph RigidAndIK ["Downstream Rigid & IK"]
        PWORLD["ParallelPhysicsWorld ; (Detached Dynamic Armor / Debris)"]
        TIK["TerrainIK ; (Post-GetUp Foot Grounding & Aim)"]
    end

    ORRA -->|"setExertion(effort)"| TONE
    FX -->|"fx::defer"| ARIG
    ARIG -->|"detachPart -> setBodyDynamic"| PWORLD
    SQ -->|"EnvironmentSurfaceQuery"| EUPH
    SQ -->|"EnvironmentSurfaceQuery"| XPBD
    SQ -->|"Walls & Stairs"| GETUP
    TONE --> EUPH
    TONE --> XPBD
    EUPH -->|"RagdollControlBuffer"| XPBD
    XPBD -->|"Settled Pose"| GETUP
    POOL -->|"Schedules 1..256 Slots"| XPBD
    GETUP -->|"C1 Continuous Stand Pose"| TIK
```

### 13.4 Production Biomechanical Tuning Playbook

| Aesthetic / Gameplay Goal | Recommended Tunable Adjustment | Physical Rationale & Safety Guardrail |
| :--- | :--- | :--- |
| **Heavy Armored Knight (Slower, Weightier Fall & Less Flail)** | Raise bone masses in `RagdollArchetype` (`+35%`), raise `ligament_viscous_damping_nms` (`14 -> 22`), lower `windmill_max_torque_nm` (`65 -> 40`) | Higher inertia + viscous damping yields weighty, grounded collapses without sacrificing 4-quadrant anatomical stops |
| **Agile Acrobat / Trained Dancer Recovery** | Lower `stumble_trigger_margin_cm` (`2.0 -> 1.0`), raise `max_recoverable_cp_dist_cm` (`105 -> 125`), lower `step_swing_duration_s` (`0.22 -> 0.17`), raise `brace_reach_speed_mps` (`5.5 -> 7.0`) | Initiates rapid Capture-Point recovery steps earlier and plants palms decisively on falls while staying within joint ROM |
| **Concussed / Stunned Enemy (Delayed Reflexive Brace)** | Call `tone.setConsciousness(ConsciousnessState::Dazed, 0.21f)` (within `[0.14, 0.22] s` band) | Holds `FallImpactThreat` in `NeuralDelayRing` for `210 ms` so arms brace late and visibly absorb heavier impact |
| **Instant Lethal Kill on Stairs (Zero Stiff Boards)** | Call `tone.setConsciousness(ConsciousnessState::Dead)`; optionally shorten `unconscious_spasm_duration_s` (`0.18 -> 0.10`) and `unconscious_tone_relax_tau_s` (`0.35 -> 0.22`) | Produces brief involuntary flexor jerk followed by rapid limp relaxation that drapes smoothly over individual `18 cm` stair risers |
| **Slippery Wet Railings (Earlier Grip Break)** | Set `GrabAnchor::maxGripForceOverrideN = 320.0f` or raise `grab_endurance_drain_per_n_s` (`0.00025 -> 0.001`) | Triggers authentic `releasedByOverload` slip-off after a dramatic brief catch without altering global dry-grip defaults |
| **Dense 256-Body Battlefield Under Tight Frame Budget** | Set `tier0_max_active = 16`, `tier0_distance_m = 18.0`, `tier1_max_active = 240`, `sleep_settle_time_s = 0.25` | Keeps hero Euphoria + self-collision strictly on nearby screen-space actors while retiring settled distant bodies to `0 µs` `Tier2_Sleeping` |


---

## 14. Exact Force-Budget Equations, Environment Math & Crowd Pool Memory Layouts

### 14.1 `EuphoriaBalanceController` Exact Force & Torque Distribution Budgets

When debugging active balance, stumble recovery, fall bracing, or railing arrest, use this exact table of live-header force/torque splits and thresholds (`EuphoriaBalanceController.hpp` lines 400–1270):

| Active Behavior | Target Bones & Exact Split | Exact Governing Formula / Thresholds | Clamp / Safety Guard |
| :--- | :--- | :--- | :--- |
| **Vertical Stance Support** | `pelvis`: **`65%`**<br>`thorax`: **`35%`** | `desiredPelvisZ = groundZ + standingPelvisH * (0.85 + 0.15 * activeSupportScale)`<br>`fZ = m*g*min(1, 1.15*S) + (Kp*zErrM - Kd*vz)*S` | `clamp(fZ, 0, stanceMaxForceN * max(S, 0.1))` (`1,800 N` default) |
| **Horizontal CoM Capture Braking** | `pelvis`: **`70%`**<br>`thorax`: **`30%`** | `fHoriz = (horizErrM * 950.0 - comVelXY * 260.0) * S * (stepping ? 0.45 : 1.0)` | `maxHorizF = 480.0 * S` (`N`) |
| **Upright Trunk Orientation Torque** | `pelvis`: `1.00× Kp/Kd`<br>`thorax`: `0.75× Kp/Kd` | `tiltErr = cross(boneUpW, +Z)`<br>`tau = (tiltErr * uprightKp - angVel * uprightKd) * S` | `maxUt = uprightMaxTorqueNm * S` (`240 N·m` default) |
| **Unilateral Knee-Injury Buckling** | `pelvis` (force + roll)<br>injured `shin` (flex target) | Triggers when `\|rightLegScale - leftLegScale\| > 0.12`:<br>`fLat = sideLeft * (legDiff * 140.0 N)`<br>`tauRoll = fwdAxis * (-legDiff * 95.0 N·m)`<br>`shinTarget = 1.15 * \|legDiff\| rad` flexion | Bounded by `makeKneePreset()` (`0°..140°`) & ligament stops |
| **Stumble Step Foot Guidance** | `swingFoot`: **`1.00×`**<br>`swingShin`: **`+0.45×`**<br>`pelvis`: **`-0.15×`** (reaction) | `fSwing = (footGoalCm - footPos) * 0.01 * 1200.0 - footVel * 65.0`<br>`swingThigh` motorWeight=`1.8`, `swingShin` motorWeight=`1.6` | `\|fSwing\| <= 320.0 N`; smoothstep parabolic arc + riser clearance |
| **Arm Windmilling & Torso Counter-Twist** | `upperArmL/R`: `-0.5×` pitch<br>`thorax`: `-0.85×` pitch + `±1.0×` yaw | `windmillPhase += 11.5 * dt`<br>`windmillMag = min(65, 42 * (0.45 + tipMag))`<br>`counterTwist = min(65, 36 * (0.35 + tipMag))` | Both capped at `windmill_max_torque_nm` (`65 N·m`) |
| **Fall-Brace Arm Reach (Pre-Impact)** | `handL/R`: **`+1.00×`**<br>`thorax`: **`-0.50×`** (reaction) | Engages when `distToTargetCm > 2.0`:<br>`fReach = (reachDir * 5.5 - handVel) * (38.0 * toneScale)`<br>`upperArm` motorWeight=`1.6`, `forearm` `0.45 rad` bend (`1.4`) | `maxReachF = 160.0 * toneScale` (`N` per hand) |
| **Fall-Brace Eccentric Shock Absorption** | `thorax`: **`55%`** + `-130 * vTang`<br>`lumbar`: **`25%`**<br>`pelvis`: **`20%`** | Engages when `handClearance < 48 cm && thoraxClearance < 92 cm`:<br>`armCompressM = max(0, (86 - thoraxClearance) * 0.01)`<br>`fMag = braceArmKp * armCompressM + braceArmKd * approachMps` | `fMag <= braceArmMaxForceN * toneScale` (`950 N` per arm) |
| **Fall-Brace Chin-to-Chest Head Tuck** | `head`: **`+1.00×`**<br>`neck`: **`+0.35×`**<br>`thorax`: **`-0.25×`** (reaction) | `neck/head` target pitch `0.78 rad * pitchSign` (motorWeight=`2.4`)<br>When `headHeight < 95 cm`:<br>`tuckForce = headTuckKp * 1.8 + headApproach * headTuckKd * 5.0` | `tuckForce <= 380.0 N`; achieves `< 0.50×` limp head speed |
| **Reflexive Railing/Ledge Clasp** | `hand`: bounded `fHand`<br>`thorax`: **`72%`** `fSupport`<br>`pelvis`: **`28%`** `fSupport` | `stretchM = max(0, (armDistCm - 54.0) * 0.01)`<br>`tension = stretchM * (0.45 * grabKp) + vAway * (0.65 * grabKd)`<br>+ `0.50 * m * g` vertical assist if `targetZ >= thoraxZ - 40 cm`<br>+ `(anchorVel - thoraxVel) * 110.0` swing drag | `\|fHand\| <= 110 N`; releases cleanly if `\|fSupport\| > effectiveMaxF` (`680 N * tone * endurance`) |
| **Kinematic Drag / Pin Tether** | `pinnedBone`: **`1.00×`**<br>`parentBone`: **`+0.35×`** | `fDrag = posErrM * grabKp + velErrMps * grabKd` (`5500 N/m`, `420 N·s/m`) | `\|fDrag\| <= 6000.0 N` (or breaks if `maxGripForceOverrideN > 0` exceeded) |

### 14.2 `EnvironmentSurfaceQuery` Analytical Terrain, Stair & Wall Equations

`EnvironmentSurfaceQuery` (`AnatomicalRagdollConstraints.hpp` lines 956–1069) provides both zero-dependency analytical surfaces (for deterministic unit tests, gyms, and fast fallback floors) and a `CustomGroundFn` hook for full `SceneQueryWorld`/`QBVH4` integration:

| `TerrainMode` / Query | Exact Formula | Normal & Metadata Output |
| :--- | :--- | :--- |
| **`TerrainMode::Flat`** | $z(x, y) = \text{flatGroundZCm}$ | `normal = {0, 0, 1}`, `isStairStep = false`, `stepIndex = 0` |
| **`TerrainMode::Slope`** | $z(x, y) = z_0 + s_x(x - x_0) + s_y(y - y_0)$ | `normal = normalize({-slopeX, -slopeY, 1.0})` |
| **`TerrainMode::Stairs`** | For $x \le x_{\text{start}}$: $z = z_0$ (`stepIndex = 0`, `isStairStep = false`).<br>For $x > x_{\text{start}}$: `rawStep = floor((x - x_start) / max(stairRunCm, 1.0))`,<br>`clampedStep = clamp(rawStep, 0, stairStepCount)`,<br>$z = z_0 + \text{clampedStep} \cdot \text{stairRiseCm}$. | `normal = {0, 0, 1}`, `stepIndex = clampedStep`,<br>`isStairStep = (rawStep >= 0 && rawStep < stairStepCount)` |
| **`sampleNearestWall(posCm, maxRangeCm)`** | Iterates `walls[]`: rejects if `pos.z < minZCm \|\| pos.z > maxZCm`, computes `d = dot(pos - pointCm, n)`, rejects if `d < -40 cm \|\| d > bestDist` or horizontal tangent distance `> halfWidthCm`. | Returns closest `WallSample { hit, signedDistCm, closestPointCm, normal }` pointing **into playable space** away from wall. |
| **`CustomGroundFn`** | When `customGround != nullptr`, bypasses analytical modes and invokes `customGround(customUser, xCm, yCm, out)`. | Populates full `SurfaceSample` directly from `SceneQueryWorld` or `StaticQBVH4` raycast! |

### 14.3 `CrowdRagdollPool` Cache-Line Isolation & Memory Layout Blueprint

To guarantee **zero false sharing across all 18 Apple M5 Max CPU cores** while preserving `>= 15×` memory reduction over UE 5.9 Chaos, `CrowdRagdollPool` enforces `alignas(128)` alignment boundaries on every per-slot and per-worker mutable structure:

```text
================================================================================
  CrowdRagdollPool Cache-Line Isolation Architecture (Apple Silicon 128 B Lines)
================================================================================
  SHARED IMMUTABLE (Read-Only During 18C Parallel Step):
  +--------------------------------------------------------------------------+
  | archetypes_[0..A-1]  : RagdollBoneDesc[] + SelfCollisionMatrix + BoneMap |
  |                        (Cached cleanly in L2 across all 18 cores!)       |
  +--------------------------------------------------------------------------+

  PER-SLOT MUTABLE (Disjoint Ownership per Worker Fetch-Add Index):
  +--------------------------------------------------------------------------+
  | alignas(128) RagdollSlot[i]                                              |
  |   [id, archetypeIdx, tier, awakeTier, allowSleeping, enableSelfCollision]|
  |   [settleTimerS, SleepingCapsule{pointA, pointB, radius=24, center}]     |
  |   [alignas(128) RagdollPoseSoA: 20 channels * stride4 * 4 B = 1,600 B]   |
  |   [unique_ptr<HeroBundle> -> NULL for Tier1_Mid / Tier2_Sleeping!]       |
  |     |-- If Tier0_Hero: BiomechanicalToneSolver                           |
  |     |--                EuphoriaBalanceController (+ DynamicSupportPoly   |
  |     |                  + RagdollGrabSolver)                              |
  |     +--                ContactAwareGetUpController (6+ profiles, C1)     |
  +--------------------------------------------------------------------------+

  PER-WORKER SCRATCH (18 Isolated Slots — Zero Cross-Core Contention!):
  +--------------------------------------------------------------------------+
  | alignas(128) WorkerScratch[workerId]  (workerId in 0..17)                |
  |   [RagdollSolverScratch: capA, capB, capMidX/Y/Z, capReach (stride4)]    |
  |   [RagdollControlBuffer: extForceN, extTorqueNm, targetRelRot, motorWt]  |
  +--------------------------------------------------------------------------+

  ATOMIC WORK DISPATCHER (Dedicated 128 B Cache Line):
  +--------------------------------------------------------------------------+
  | alignas(128) std::atomic<uint32_t> nextIdx{0};  // Dynamic steal over    |
  | activeIndices_[0..activeN-1] (strictly excludes Tier2_Sleeping slots!)   |
  +--------------------------------------------------------------------------+
================================================================================
```

### 14.4 Architectural Comparison: Core `ArticulatedRig` vs. Frontier Biomechanical Ragdoll

Use this side-by-side matrix during system architecture reviews to decide which layer owns a new character, creature, or destructible prop feature:

| Engineering Dimension | Core `ArticulatedRagdoll.hpp` | Frontier (`Anatomical` + `Euphoria` + `GetUpAndCrowd`) |
| :--- | :--- | :--- |
| **Underlying Physics Solver** | `ParallelPhysicsWorld` (`HingeJoint` / `ConeTwistJoint`, rigid-body islands) | Self-contained 2-substep XPBD + 4-wide NEON SoA (`stepAnatomicalRagdoll`) |
| **Joint Limit Topology** | Symmetric/elliptic `ConeTwistJoint` + 1D `HingeJoint` | **Asymmetric 4-quadrant C1 elliptical cones** + Newton closest-point projection + **J-curve exponential ligaments** + `92%` zero-bounce velocity arrest |
| **Self-Collision** | Intra-ragdoll exclusion group `rigId + 1u` (skips all self-pairs while attached) | **Selective `SelfCollisionMatrix`** (excludes only parent-child & bind overlaps; resolves non-adjacent limbs via 4-wide NEON to **`0.0 mm`**) |
| **Part Detachment & ECS Loot** | **Native:** `PartDamageMsg`/`DetachPartMsg`, exact inherited velocity, `CollectiblePartComponent`, `MemberDetachedEvent` | Composable opt-in with `ArticulatedRig` (§13.2) |
| **Additive Animated Recoil** | **Native:** `HitImpulseMsg`, parent-chain `0.55×` spring-damper recoil | Applied upstream before entering ragdoll or via `ArticulatedRig` |
| **Active Balance & Reflexes** | Basic optional `activeBalanceGain` motor floor | **Full Euphoria:** Live 2D ICP stumble-stepping, arm windmilling, torso counter-twist, wall/floor fall-bracing + chin tuck (`< 0.50×` head impact), `RagdollGrabSolver` |
| **Neurological & Injury Modeling** | Single exponential `motorDecayRate` | `BiomechanicalToneSolver`: `140–220 ms` dazed `NeuralDelayRing`, unilateral knee-injury buckling, exertion coupling, `180 ms` neurogenic spasm -> relaxation |
| **Get-Up Recovery** | 2 postures (`Prone`, `Supine`), Hermite smoothstep + lift arc | **6+ postures** (`Prone`, `Supine`, `LeftSide`, `RightSide`, `WallSlump`, `StairDrape`), **2-bone surface-pinned Arm IK**, **Bollo GDC 2018 C1 Inertialization** (`< 0.018 rad/frame`) |
| **Multi-LOD Crowd Scaling** | Sequential `stepAll()` across `ParallelPhysicsWorld` bodies | **18-core `CrowdRagdollPool`**: `Tier0_Hero`, `Tier1_Mid`, `Tier2_Sleeping` (`0 µs` CPU), `1T == 18T` bit parity, `>= 15×` less RAM than UE 5.9 Chaos |


---

## 15. Complete Verbatim Method Signatures & Diagnostic Engineering Reference

### 15.1 Exact `ArticulatedRig` Transport, Joint Construction & 2-Posture Recovery Formulas

For teams extending `ArticulatedRagdoll.hpp` or auditing velocity parity between skeletal animation and `ParallelPhysicsWorld` dynamic detachment:

1. **Exact Hierarchical Transport Decomposition (`syncKinematicFromAnimation`):**
   For bone `i` with parent `p < i` (bones must be ordered parent-before-child so `bones[p].animVelMps` and `bones[p].animAngVelRadS` are finalized before bone `i` evaluates!):
   - Total finite-difference world velocity:
     $$
     v_{\text{total}} = \frac{0.01}{\Delta t}\big(p_i(t) - p_i(t - \Delta t)\big), \qquad \omega_{\text{total}} = \frac{1}{\Delta t}\,\text{rotationErrorWorld}\big(q_i(t-\Delta t),\, q_i(t)\big)
     $$
   - Rigid parent transport velocities:
     $$
     v_P = v_{\text{root}} + \omega_{\text{root}} \times 0.01(p_P - p_{\text{root}}) + v_{P,\text{anim}}, \qquad \omega_P = \omega_{\text{root}} + \omega_{P,\text{anim}}
     $$
   - Isolated residual animation velocities stored per bone:
     $$
     v_{i,\text{anim}} = v_{\text{total}} - \Big(v_P + \omega_P \times 0.01(p_i - p_P)\Big), \qquad \omega_{i,\text{anim}} = \omega_{\text{total}} - \omega_P
     $$
   - **Precondition Warning:** If a skeleton passes `BoneDef` entries out of topological order (`parentBone >= i`), lines 441 and 461 (`if (b.def.parentBone >= 0 && size_t(b.def.parentBone) < i)`) fall back to root transport instead of parent transport! Always order `BoneDef` spans topologically (root at index `0`, every child strictly after its parent).
2. **Motor Decay & Active-Balance Floor (`updateJointMotorStrength`):**
   Effective motor gain is `gain = max(motorStrength, activeBalanceGain)`. During `PoweredRagdoll` and `Settled`, `motorStrength *= exp(-motorDecayRate * dt)` (zeroed below `1e-4f`):
   - `stiffness = baseMotorStiffness * gain`
   - `damping = baseMotorDamping * sqrt(max(gain, 0.05f))` (note the square-root damping law keeping damping ratio $\zeta = c / (2\sqrt{kI})$ roughly constant as stiffness decays!)
   - `maxTorque = baseMaxTorqueNm * gain`
   - Motors toggle off completely when `gain <= 1e-3f`.
3. **Core 2-Posture Recovery Profile (`sampleRecoveryPose`):**
   - Hermite smoothstep $\alpha(u) = 3u^2 - 2u^3$ with clearance arc `liftArc = sin(pi * u)`.
   - Mid-recovery roll pitch: `+0.35 * liftArc` rad for `Prone`, `-0.45 * liftArc` rad for `Supine` applied about the stand-root local right axis.
   - Pelvis lifts by `+8.0 cm * liftArc * (1 - alpha)`; all other non-detached bones lift by `+4.0 cm * liftArc * (1 - alpha)` to prevent floor scraping.
   - Detached bones (`b.detached == true`) are never pulled back to the standing skeleton — `outWorldPoses[i]` keeps their live dynamic world pose so broken armor pieces stay scattered on the ground!

### 15.2 Complete Verbatim Public Method Signatures (All 4 Ragdoll Headers)

#### A. `ArticulatedRagdoll.hpp` (`engine::physics::ragdoll`)

| Class / Struct | Verbatim Method Signature |
| :--- | :--- |
| `ArticulatedRig` | `void build(ParallelPhysicsWorld& world, span<const BoneDef> defs, span<const Transform> initialWorldPoses)` |
| `ArticulatedRig` | `void syncKinematicFromAnimation(ParallelPhysicsWorld& world, V3 newRootPosCm, V4 newRootRot, V3 newRootVelMps, V3 newRootAngVelRadS, span<const Transform> animWorldPoses, float dt)` |
| `ArticulatedRig` | `DetachPartReply detachPart(ParallelPhysicsWorld& world, ecs::Registry* registry, uint32_t partIdx, V3 extraImpulseNs, vector<MemberDetachedEvent>* outEvents = nullptr)` |
| `ArticulatedRig` | `HitImpulseReply applyHitImpulse(uint32_t boneIdx, V3 worldImpulseNs, V3 worldHitPointCm) noexcept` |
| `ArticulatedRig` | `void stepAdditiveRecoil(float dt) noexcept` |
| `ArticulatedRig` | `void evaluatePoseWithAdditiveRecoil(span<const Transform> animPoses, span<Transform> outPoses) const noexcept` |
| `ArticulatedRig` | `KnockdownReply triggerKnockdown(ParallelPhysicsWorld& world, uint32_t hitBoneIdx, V3 knockdownImpulseNs, float initialStrength = 1.f, float decayRate = 2.2f) noexcept` |
| `ArticulatedRig` | `void updateJointMotorStrength(ParallelPhysicsWorld& world) noexcept` |
| `ArticulatedRig` | `GetUpClassification classifyRestingOrientation(const ParallelPhysicsWorld& world) const noexcept` |
| `ArticulatedRig` | `void step(ParallelPhysicsWorld& world, float dt) noexcept` |
| `ArticulatedRig` | `RecoverStandReply beginRecovery(ParallelPhysicsWorld& world, float blendDurationS = 0.45f) noexcept` |
| `ArticulatedRig` | `float sampleRecoveryPose(span<const Transform> targetLocalStandPoses, float groundZCm, span<Transform> outWorldPoses) const noexcept` |
| `ArticulatedRigSystem` | `uint32_t createRig(ParallelPhysicsWorld& world, ecs::Entity owner, span<const BoneDef> defs, span<const Transform> initialPoses)` |
| `ArticulatedRigSystem` | `ArticulatedRig* findRig(uint32_t rigId) noexcept` / `const ArticulatedRig* findRig(uint32_t rigId) const noexcept` |
| `ArticulatedRigSystem` | `span<const MemberDetachedEvent> detachedEventsThisStep() const noexcept` / `void clearStepEvents() noexcept` / `void stepAll(ParallelPhysicsWorld& world, float dt) noexcept` |

#### B. `AnatomicalRagdollConstraints.hpp` (`engine::physics::ragdoll::frontier`)

| Class / Function | Verbatim Method Signature |
| :--- | :--- |
| Envelope & Ligaments | `void projectOntoQuarterEllipse(float y, float z, float ay, float az, float& outY, float& outZ, float& outNormY, float& outNormZ) noexcept` |
| Envelope & Ligaments | `void computeNonlinearLigamentLaw(float ratio, float softOnset, float expRate, float baseStiffnessNm, float maxTorqueNm, float baseViscousNms, float& outTorqueMagNm, float& outViscousNms) noexcept` |
| Envelope & Ligaments | `EnvelopeEvaluation evaluateAsymmetricEnvelope(const AsymmetricJointEnvelope& env, V4 qRel, V3 relOmegaParent, const AnatomicalRagdollConstraintsConfig& cfg) noexcept` |
| `SelfCollisionMatrix` | `void reserve(uint32_t boneCap, uint32_t pairCap)` / `void buildFromBones(span<const RagdollBoneDesc> bones, const AnatomicalRagdollConstraintsConfig& cfg)` / `void setExcluded(uint32_t a, uint32_t b, bool excluded) noexcept` / `void rebuildActivePairs()` / `bool isExcluded(uint32_t a, uint32_t b) const noexcept` / `span<const CapsulePair> activePairs() const noexcept` |
| `RagdollArchetype` | `void finalize(const AnatomicalRagdollConstraintsConfig& cfg)` / `RagdollArchetype buildStandardHumanoidArchetype(const AnatomicalRagdollConstraintsConfig& cfg)` |
| `RagdollPoseSoA` | `void resize(uint32_t numBones)` / `void initFromArchetype(const RagdollArchetype& arch, V3 worldOffsetCm = {}, V4 worldYawRot = quatIdentity()) noexcept` / `pos/prevPos/vel/rot/prevRot/angVel` accessors & mutators |
| `NeuralDelayRing` | `void configure(uint32_t capacity)` / `void clear() noexcept` / `void push(const NeuralReflexEvent& ev) noexcept` / `bool popMatured(float currentTimeS, float latencyS, NeuralReflexEvent& out) noexcept` |
| `BiomechanicalToneSolver` | `void configure(const AnatomicalRagdollConstraintsConfig& cfg, const RagdollArchetype& arch)` / `void reset() noexcept` / `void setConsciousness(ConsciousnessState s, float dazedLatencyS = -1.f) noexcept` / `void setExertion(float exertion01) noexcept` / `void setZoneInjury(AnatomicalZone zone, float severity01) noexcept` / `void submitStimulus(NeuralStimulusKind kind, V3 comPosCm, V3 comVelMps, V3 threatDir, float magnitude) noexcept` / `bool pollReflex(NeuralReflexEvent& out) noexcept` / `void step(float dt) noexcept` / `BoneToneState boneTone(uint32_t boneIdx) const noexcept` |
| XPBD & Self-Collision | `void applyXpbdPairPositionCorrection(RagdollPoseSoA& pose, const RagdollArchetype& arch, uint32_t iA, uint32_t iB, V3 cACm, V3 cBCm, V3 normalFromBtoA, float penetrationCm, float compliance, float dt) noexcept` |
| XPBD & Self-Collision | `SelfCollisionStats resolveSelfCollisions(RagdollPoseSoA& pose, const RagdollArchetype& arch, const AnatomicalRagdollConstraintsConfig& cfg, float dt, RagdollSolverScratch& scratch, bool applyPositional = true, bool applyVelocityImpulse = true) noexcept` |
| XPBD & Self-Collision | `float measureMaxSelfCollisionPenetrationMm(const RagdollPoseSoA& pose, const RagdollArchetype& arch) noexcept` |
| XPBD & Self-Collision | `SelfCollisionStats stepAnatomicalRagdoll(RagdollPoseSoA& pose, const RagdollArchetype& arch, const AnatomicalRagdollConstraintsConfig& cfg, const EnvironmentSurfaceQuery& env, const BiomechanicalToneSolver* tone, const RagdollControlBuffer* ctrl, RagdollSolverScratch& scratch, float dtFrame, bool enableSelfCollision = true, span<const uint32_t> activeBoneSubset = {}) noexcept` |

#### C. `EuphoriaBalanceController.hpp` & `PoseMatchedGetUpAndCrowd.hpp` (`engine::physics::ragdoll::frontier`)

| Class / Function | Verbatim Method Signature |
| :--- | :--- |
| `DynamicSupportPolygon` | `void reserve(uint32_t capacity)` / `void clear() noexcept` / `void addVertex(V2 p) noexcept` / `void buildConvexHull() noexcept` / `bool evaluate(V2 p, V2& outClosest, float& outDistOutsideCm) const noexcept` / `V2 centroid() const noexcept` |
| `RagdollGrabSolver` | `void configure(const EuphoriaBalanceControllerConfig& cfg, const RagdollArchetype& arch)` / `void resetHands() noexcept` / `void clearAnchors() noexcept` / `uint32_t addAnchor(const GrabAnchor& anchor)` / `bool updateAnchorPose(uint32_t id, V3 pointACm, V3 pointBCm, V3 velMps) noexcept` / `void setAnchorActive(uint32_t id, bool active) noexcept` / `uint32_t step(RagdollPoseSoA& pose, const RagdollArchetype& arch, const BiomechanicalToneSolver* tone, RagdollControlBuffer& ctrl, float dt, bool seekReflexiveGrab) noexcept` |
| `EuphoriaBalanceController` | `void configure(const EuphoriaBalanceControllerConfig& cfg, const RagdollArchetype& arch)` / `void reset() noexcept` / `void step(RagdollPoseSoA& pose, const RagdollArchetype& arch, const EnvironmentSurfaceQuery& env, BiomechanicalToneSolver& tone, RagdollControlBuffer& ctrl, float dt) noexcept` / `const EuphoriaTelemetry& telemetry() const noexcept` |
| `ContactAwareGetUpController` | `ExtendedGetUpClassification classifyExtendedRestingPosture(const RagdollPoseSoA& pose, const RagdollArchetype& arch, const EnvironmentSurfaceQuery& env, const PoseMatchedGetUpAndCrowdConfig& cfg) noexcept` |
| `ContactAwareGetUpController` | `void configure(const PoseMatchedGetUpAndCrowdConfig& cfg, uint32_t boneCount)` / `void registerCustomPostureProfile(const GetUpPostureProfile& profile)` / `ExtendedGetUpClassification beginGetUp(const RagdollPoseSoA& livePose, const RagdollArchetype& arch, const EnvironmentSurfaceQuery& env) noexcept` / `GetUpStepTelemetry step(RagdollPoseSoA& pose, const RagdollArchetype& arch, const EnvironmentSurfaceQuery& env, float dt, span<const V3> targetLocalStandPos = {}, span<const V4> targetLocalStandRot = {}) noexcept` |
| `CrowdRagdollPool` | `void configure(const PoseMatchedGetUpAndCrowdConfig& crowdCfg, const AnatomicalRagdollConstraintsConfig& anatCfg, const EuphoriaBalanceControllerConfig& euphCfg)` / `uint32_t registerArchetype(RagdollArchetype arch)` / `uint32_t spawnRagdoll(uint32_t archetypeIdx, RagdollLodTier initialTier, V3 worldOffsetCm, V4 worldYawRot = quatIdentity(), bool enableEuphoria = true, bool allowSleeping = true)` / `void updateDistanceLods(V3 cameraPosCm) noexcept` / `bool applyImpulse(uint32_t ragdollId, uint32_t boneIdx, V3 impulseNs) noexcept` / `uint32_t disturbInRadius(V3 centerCm, float radiusCm, float radialImpulseNs) noexcept` / `CrowdStepStats step(const EnvironmentSurfaceQuery& env, float dt, uint32_t threadCountOverride = 0u) noexcept` / `uint64_t computeStateDigest() const noexcept` |

### 15.3 Pre-Ship Ragdoll Adversarial Quality Checklist

Before shipping any new character, enemy, or boss ragdoll asset, verify all 7 adversarial checks:
1. **Asymmetric ROM Extremes:** Apply `±80 N·m` torques to shoulders, hips, knees, and elbows — confirm shoulders reach `+160°+` flexion freely while blocking backward extension around `-45°` with zero rubbery recoil.
2. **Non-Adjacent Self-Collision Stress:** Drive forearms across thorax and knees into chest — assert `measureMaxSelfCollisionPenetrationMm() <= 0.1 mm`.
3. **Neurological Latency Band:** Compare `Alert` vs `Dazed` (`0.18 s`) fall-brace onset — assert `braceActivationTimeS - fallThreatDetectedTimeS` lies strictly within `[0.14, 0.22] s`.
4. **Unconscious Heavy Settling:** Set `ConsciousnessState::Unconscious` on a staircase (`TerrainMode::Stairs`) — confirm initial flexor twitch peaks near `t = 0.09 s`, followed by limp drape across individual risers and transition to `Tier2_Sleeping` (`0 µs` CPU).
5. **All 6 Get-Up Postures:** Drop into `Prone`, `Supine`, `LeftSide`, `RightSide`, `WallSlump`, and `StairDrape` — confirm `handPushContactVerified == true`, `maxAngularJumpRad < 0.018`, `maxFloorClipMm == 0.0`, and `0` heap allocations.
6. **Bitwise Determinism (`1T == 18T`):** Run `CrowdRagdollPool::step()` with `threadCountOverride = 1` vs `18` and assert identical 64-bit `computeStateDigest()` hashes.
7. **Detached Armor Continuity:** Break armor mid-sprint via `PartDamageMsg` — verify zero one-frame teleport, exact inherited velocity (`v_parent + omega × r + v_anim + J/m`), collision with former owner (`group == 0`), and `CollectiblePartComponent` creation.


---

## 16. Frame-Loop Execution Sequence, Telemetry Diagnostics & Profiling

### 16.1 End-to-End 60 Hz Ragdoll Frame Execution Sequence

This sequence diagram shows the exact order of operations in a 60 Hz gameplay frame combining single-authority exertion (`FOrraSim::UpdateEffort`), ECS combat messages (`ArticulatedRigSystem`), 18-core biomechanical crowd simulation (`CrowdRagdollPool`), and seamless post-get-up handoff to `TerrainIK`:

```mermaid
sequenceDiagram
    participant Sim as FOrraSim::UpdateEffort
    participant Combat as Combat & ECS Dispatch
    participant ARig as ArticulatedRigSystem
    participant Pool as CrowdRagdollPool (18C)
    participant Env as SceneQueryWorld / QBVH4
    participant IK as TerrainIK & Renderer

    Sim->>Pool: Push live exertion01 into Hero tone.setExertion()
    Combat->>ARig: Entity::dispatch(PartDamage / DetachPart / HitImpulse / Knockdown)
    ARig->>ARig: Update detached armor in ParallelPhysicsWorld + stepAdditiveRecoil(dt)

    Pool->>Pool: updateDistanceLods(cameraPosCm) & compact activeIndices_ (skip Tier2!)
    par 18-Core AllCoreTeam Dynamic Steal (alignas(128) slots & WorkerScratch)
        Pool->>Env: sampleGround() & sampleNearestWall() via EnvironmentSurfaceQuery
        Pool->>Pool: Tier0_Hero: tone.step -> euphoria.step (ICP/Brace/Grab) -> stepAnatomicalRagdoll (2 substeps)
        Pool->>Pool: Tier1_Mid: stepAnatomicalRagdoll on tier1BoneIndices (0 self-collision)
        Pool->>Pool: NEON computeMaxSpeeds() -> settle to 0 us Tier2_Sleeping
    end

    alt Hero ContactAwareGetUpController finished == true
        Pool->>IK: Hand off C1-continuous world pose, vel & worldYawRad to locomotion + TerrainIK
    else Hero Actively Simulating
        Pool->>IK: Export 80 B/bone RagdollPoseSoA transforms directly to skinning matrices
    end
```

### 16.2 Live Telemetry Inspection & Anomaly Thresholds

Use these exact telemetry fields during live debugging, soak testing, and automated CI regression gates:

| Telemetry Struct | Field | Healthy Nominal Range | Warning / Defect Trigger | Immediate Diagnostic Action |
| :--- | :--- | :---: | :---: | :--- |
| **`SelfCollisionStats`** | `maxPenetrationMm` | **`0.000 – 0.05 mm`** | **`> 0.5 mm`** | Check `enableSelfCollision == true`, `self_collision_iterations >= 2`, and verify the colliding bone pair isn't erroneously excluded in `SelfCollisionMatrix::isExcluded(a, b)`. |
| **`SelfCollisionStats`** | `pairsPassedCoarse / pairsScreenedNeon` | **`5% – 20%`** | **`> 60%`** | Check bone capsule `radiusCm` / `halfLengthCm` or `self_collision_margin_cm` — overly inflated capsules defeat NEON coarse screening! |
| **`EuphoriaTelemetry`** | `cpDistOutsideCm` | `0.0 cm` (`Balanced`)<br>`2–105 cm` (`StumbleStepping`) | Spikes `> 200 cm` on gentle bump | Inspect incoming hit impulse scale (`N·s` vs `cm·kg/s` unit mix-up!) and verify `arch.totalMassKg` matches expected ~70 kg humanoid mass. |
| **`EuphoriaTelemetry`** | `braceActivationTimeS - fallThreatDetectedTimeS` | `~0.03 s` (`Alert`)<br>`0.14–0.22 s` (`Dazed`) | **`< 0.0` (never fired)** | Verify `tone.reflexesEnabled() == true` (not `Unconscious`/`Dead`), `tone.step(dt)` is advancing `simTimeS`, and `initial_delay_ring_capacity >= 4`. |
| **`EuphoriaTelemetry`** | `peakHeadSpeedMps` | **`< 0.50×` limp baseline** | **`>= 0.70×` limp baseline** | Confirm `braceReflexActive == true`, `brace_arm_max_force_n >= 950 N`, `brace_head_tuck_angle_rad >= 0.78`, and `env.sampleGround` returns accurate floor height. |
| **`GrabHandState`** | `currentPullForceN` / `peakPullForceN` | `150 – 680 N` | `releasedByOverload` on gentle hang | Check `grab_default_max_force_n` (`680 N`), `anchor->maxGripForceOverrideN`, `gripEndurance01`, and `tone.boneTone(hand).maxTorqueScale`. |
| **`GetUpStepTelemetry`** | `maxAngularJumpRad` | **`<= 0.018 rad`** (`1.03°`) | **`> 0.025 rad`** | Ensure `dt` is steady (60 Hz) and `get_up_max_step_angular_rad` wasn't widened; verify `beginGetUp()` captured live pose right before first `step()`. |
| **`GetUpStepTelemetry`** | `minHandSurfaceErrorCm` | **`0.0 – 1.5 cm`** (`handPushContactVerified == true`) | **`> 2.5 cm`** | Check `l1 + l2` arm reach vs `wallSlumpMaxDistCm` (`45 cm`) or extreme stair riser height (`> 30 cm`). |
| **`GetUpStepTelemetry`** | `maxFloorClipMm` | **`0.000 mm`** | **`> 0.1 mm`** | Verify `get_up_floor_clearance_cm >= 0.5` and `EnvironmentSurfaceQuery::sampleGround` matches the visual terrain collision mesh. |
| **`CrowdStepStats`** | `activeStepped` vs `sleepingTier2` | Drops to `0` after bodies settle (`~0.35–1.5 s`) | Never drops to `0` | Inspect `sleep_linear_threshold_mps` (`0.08`), `sleep_angular_threshold_rad_s` (`0.15`), `allowSleeping == true`, and check for perpetual external force jitter in `ctrl`. |
| **`CrowdRagdollPool`** | `computeStateDigest()` (`1T` vs `18T`) | **100% identical 64-bit FNV-1a hash** | Any bit mismatch | Check custom `EnvironmentSurfaceQuery::customGround` callback for thread-unsafe mutable state or non-deterministic floating-point side effects! |

### 16.3 Heap-Allocation Hygiene Contract

Every Frontier Ragdoll steady-state hot path (`stepAnatomicalRagdoll`, `resolveSelfCollisions`, `BiomechanicalToneSolver::step`, `EuphoriaBalanceController::step`, `RagdollGrabSolver::step`, `ContactAwareGetUpController::step`, `CrowdRagdollPool::step`) is verified by a global `operator new` counter in `tests/FrontierRagdollTest.cpp` to execute with **exact `0` heap allocations**. To preserve this invariant in production:
- Call `configure()` / `reserve()` / `resize()` strictly during level load or actor spawn — **never** inside the 60 Hz frame tick.
- Pre-populate `EnvironmentSurfaceQuery::walls` via a reused vector capacity (`walls.clear()` without `shrink_to_fit()`).
- Size `initial_bone_capacity`, `initial_bones_per_ragdoll`, `initial_exclusion_pair_capacity`, `initial_pool_capacity`, `initial_grab_anchor_capacity`, and `initial_support_vertex_capacity` in the mirrored JSON configs to match or exceed the largest creature/crowd budget in your project.


### 16.4 Deterministic Rollback & Network Snapshot Budget

Because every Frontier ragdoll's complete dynamic state lives in contiguous SoA floats (`RagdollPoseSoA::data`) plus plain scalar controller fields, snapshotting or rolling back a ragdoll across frames requires no graph serialization or pointer patching:

| Snapshot Slice | Exact Byte Count (17-Bone Humanoid) | Fields Included |
| :--- | ---: | :--- |
| **`RagdollPoseSoA::data`** | **`1,600 B`** (`20 × 20 × 4 B`) | All 20 SoA channels (`pos`, `prevPos`, `vel`, `rot`, `prevRot`, `angVel`) |
| **`BiomechanicalToneSolver` state** | **`~120 B`** | `state_`, `simTimeS_`, `unconsciousElapsedS_`, `exertionLevel_`, `zoneInjury_[14]`, `NeuralDelayRing` (`head_`, `count_`, active entries) |
| **`EuphoriaBalanceController` + `RagdollGrabSolver`** | **`~240 B`** | `regime_`, `stumbleStepsTaken_`, `steppingActive_`, `swingIsLeft_`, `stepPhase_`, `stepStartCm_`, `stepTargetCm_`, `windmillPhase_`, fall-brace timers, `GrabHandState[2]` |
| **`ContactAwareGetUpController`** (only if `isActive()`) | **`~1,700 B`** | `cls_`, `elapsedS_`, `exitElapsedS_`, `effectiveDurationS_`, `snapshotPos/Rot/Vel/AngVel`, `entryOffsets_`, `exitOffsets_` |
| **Total Active Hero Snapshot (non-get-up)** | **`~1.96 KiB`** | `memcpy`-speed deterministic restore matching `computeStateDigest()` bit-for-bit! |
| **Total `Tier1_Mid` / `Tier2_Sleeping` Snapshot** | **`~1.65 KiB`** | `tier`, `awakeTier`, `settleTimerS`, `sleepCapsule`, `RagdollPoseSoA::data` |

> [!TIP]
> When pairing `CrowdRagdollPool` with `TgsSoftCcdSolver`'s `< 20 µs` rigid-body rollback buffer, always restore `RagdollPoseSoA` **before** calling `updateDistanceLods()` or `step()`, and verify rollback determinism in CI by asserting identical `CrowdRagdollPool::computeStateDigest()` before and after a save/restore/re-simulate cycle.
