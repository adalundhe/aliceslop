# OrraMetal Rigid-Body Physics, Constraints, Articulations, TGS-Soft CCD & Surface/Buoyancy Reference Manual

**Engine Subsystem:** `Engine/Physics/Rigid/` & `Engine/Physics/Rigid/Frontier/`  
**Namespaces:** `engine::physics::rigid`, `engine::physics::rigid::frontier`  
**Config Mirrors:** `Engine/Config/Physics/Rigid/**/*_config.json`  
**Target Hardware:** Apple M5 Max (18 CPU Cores: 6 Super + 12 Performance, 128 B L1/L2 Cache Lines, ARM64 NEON, Darwin Futex Barriers)  
**Determinism Contract:** Bitwise-exact `1T == 4T == 6T == 8T == 10T == 12T == 14T == 16T == 18T` parity, zero steady-state heap allocations in `step()`

---

## Table of Contents

1. [Architecture Overview & Solver Selection](#1-architecture-overview--solver-selection)
   - [1.1 Subsystem Matrix](#11-subsystem-matrix)
   - [1.2 Solver Ownership Decision Tree](#12-solver-ownership-decision-tree)
   - [1.3 Coordinate Systems, Physical Units & Gravity Conventions](#13-coordinate-systems-physical-units--gravity-conventions)
2. [Core Rigid Types, Gravity & Collision Filtering](#2-core-rigid-types-gravity--collision-filtering)
   - [2.1 `Gravity.hpp` — Single-Source Acceleration Constants](#21-gravityhpp--single-source-acceleration-constants)
   - [2.2 `CollisionFilter.hpp` — Bitmask Groups, Masks & Atomic Revisions](#22-collisionfilterhpp--bitmask-groups-masks--atomic-revisions)
   - [2.3 `Types.hpp` — Core Bodies, Colliders, Collision Events & Fluid Coupling](#23-typeshpp--core-bodies-colliders-collision-events--fluid-coupling)
3. [18-Core Heterogeneous Parallel Rigid Solver (`ParallelSolver.hpp`)](#3-18-core-heterogeneous-parallel-rigid-solver-parallelsolverhpp)
   - [3.1 Apple M5 Max Roofline & JoltPhysics 5.60× Throughput Comparison](#31-apple-m5-max-roofline--joltphysics-560-throughput-comparison)
   - [3.2 End-to-End 8-Phase Execution Pipeline](#32-end-to-end-8-phase-execution-pipeline)
   - [3.3 128-Byte Cache-Line SoA Storage & Struct Byte Layouts](#33-128-byte-cache-line-soa-storage--struct-byte-layouts)
   - [3.4 4-Wide ARM64 NEON Integration & Implicit Gyroscopic Torque](#34-4-wide-arm64-neon-integration--implicit-gyroscopic-torque)
   - [3.5 Lock-Free Atomic Union-Find Island Builder](#35-lock-free-atomic-union-find-island-builder)
   - [3.6 Round-7 `SpatialSubdomainSplitter` & 16-Slot Streaming NEON Batch Packer](#36-round-7-spatialsubdomainsplitter--16-slot-streaming-neon-batch-packer)
   - [3.7 `ManifoldBatch4` & `ManifoldAniso4` Register-Only NEON Contact Solver](#37-manifoldbatch4--manifoldaniso4-register-only-neon-contact-solver)
   - [3.8 Fast Box-Box 15-Axis SAT, 3-FMA Re-Projection & Two-Tier `WarmContactCache`](#38-fast-box-box-15-axis-sat-3-fma-re-projection--two-tier-warmcontactcache)
   - [3.9 Island Sleeping Lifecycle & `ParallelPhysicsWorld` API](#39-island-sleeping-lifecycle--parallelphysicsworld-api)
   - [3.10 `ParallelSolverConfig` & `parallel_solver_config.json` Schema](#310-parallelsolverconfig--parallel_solver_configjson-schema)
4. [Articulated Constraint & Motor Library (`Joints.hpp`)](#4-articulated-constraint--motor-library-jointshpp)
   - [4.1 Exact 3×3 Square-Root-Free `Block3x3LDLT` Solver & `joint_math`](#41-exact-33-square-root-free-block3x3ldlt-solver--joint_math)
   - [4.2 Unconditionally A-Stable Implicit PD Motors & ERP/CFM/XPBD Compliance](#42-unconditionally-a-stable-implicit-pd-motors--erpcfmxpbd-compliance)
   - [4.3 `HingeJoint` — 5-DOF Lock, Angular Limits & PD Motor](#43-hingejoint--5-dof-lock-angular-limits--pd-motor)
   - [4.4 `ConeTwistJoint` — 3-DOF Ball, Elliptical Swing Cone, Twist & Spherical Motor](#44-conetwistjoint--3-dof-ball-elliptical-swing-cone-twist--spherical-motor)
   - [4.5 `SliderJoint` — 5-DOF Lock, Prismatic Rail Limits & Linear Motor](#45-sliderjoint--5-dof-lock-prismatic-rail-limits--linear-motor)
   - [4.6 `SixDofJoint` — Per-Axis Configurable DOFs, Fast LDLT Promotion & Distance/Spring Authoring](#46-sixdofjoint--per-axis-configurable-dofs-fast-ldlt-promotion--distancespring-authoring)
   - [4.7 `JointsConfig` & `joints_config.json` Schema](#47-jointsconfig--joints_configjson-schema)
5. [Frontier O(N) Featherstone Articulations (`FeatherstoneArticulation.hpp`)](#5-frontier-on-featherstone-articulations-featherstonearticulationhpp)
   - [5.1 6D Plücker Spatial Vector Algebra & `SmallCholesky<N>`](#51-6d-plcker-spatial-vector-algebra--smallcholeskyn)
   - [5.2 Exact 3-Pass O(N) Articulated Body Algorithm (ABA)](#52-exact-3-pass-on-articulated-body-algorithm-aba)
   - [5.3 Exact O(N) Recursive Newton-Euler Inverse Dynamics (RNEA)](#53-exact-on-recursive-newton-euler-inverse-dynamics-rnea)
   - [5.4 CFL-Adaptive Configuration-Manifold Integrators (`Euler` / `RK2` / `RK4`)](#54-cfl-adaptive-configuration-manifold-integrators-euler--rk2--rk4)
   - [5.5 `< 256 B/link` Persistent SoA Memory Layout & Instantaneous Impulse Injection](#55--256-blink-persistent-soa-memory-layout--instantaneous-impulse-injection)
   - [5.6 `FeatherstoneArticulationWorld` API & `featherstone_articulation_config.json` Schema](#56-featherstonearticulationworld-api--featherstone_articulation_configjson-schema)
6. [Frontier Sub-Stepped TGS-Soft, Implicit Gyroscopic, TOI CCD & Rollback Solver (`TgsSoftCcdSolver.hpp`)](#6-frontier-sub-stepped-tgs-soft-implicit-gyroscopic-toi-ccd--rollback-solver-tgssoftccdsolverhpp)
   - [6.1 Box2D v3 Soft-Constraint Mathematics & Unbiased Relaxation](#61-box2d-v3-soft-constraint-mathematics--unbiased-relaxation)
   - [6.2 FP64 Implicit Newton-Raphson Gyroscopic Integrator (Dzhanibekov Stability)](#62-fp64-implicit-newton-raphson-gyroscopic-integrator-dzhanibekov-stability)
   - [6.3 Speculative Contacts, Octant-Sign Warm Keys & Bilateral TOI CCD](#63-speculative-contacts-octant-sign-warm-keys--bilateral-toi-ccd)
   - [6.4 Island Sleeping, Flood-Wake Propagation & `< 20 µs` Bit-Exact Rollback Snapshots](#64-island-sleeping-flood-wake-propagation---20-s-bit-exact-rollback-snapshots)
   - [6.5 `TgsSoftCcdSolver` API & `tgs_soft_ccd_solver_config.json` Schema](#65-tgssoftccdsolver-api--tgs_soft_ccd_solver_configjson-schema)
7. [Frontier Ghost-Free Active-Edge Mesh, 3D SDF & Polyhedral Buoyancy (`MeshSdfBuoyancyCollider.hpp`)](#7-frontier-ghost-free-active-edge-mesh-3d-sdf--polyhedral-buoyancy-meshsdfbuoyancycolliderhpp)
   - [7.1 Dihedral Active-Edge Classification, 32 B Triangles & 128 B NEON `TriBvhNode4`](#71-dihedral-active-edge-classification-32-b-triangles--128-b-neon-tribvhnode4)
   - [7.2 Direct 3D Volumetric SDF Contacts & Live CSG Destruction](#72-direct-3d-volumetric-sdf-contacts--live-csg-destruction)
   - [7.3 Exact Polyhedral Archimedes Buoyancy, Wave Torque & Hydrodynamic Drag](#73-exact-polyhedral-archimedes-buoyancy-wave-torque--hydrodynamic-drag)
   - [7.4 Complete API & `mesh_sdf_buoyancy_collider_config.json` Schema](#74-complete-api--mesh_sdf_buoyancy_collider_configjson-schema)
8. [Production C++20 Integration Recipes](#8-production-c20-integration-recipes)
9. [Apple M5 Max Performance Budgets, Memory Scorecards & Troubleshooting](#9-apple-m5-max-performance-budgets-memory-scorecards--troubleshooting)

---

## 1. Architecture Overview & Solver Selection

OrraMetal separates rigid-body simulation into **three specialized, deterministic, zero-steady-state-allocation solvers** plus a **block-factorized maximal-coordinate joint library** and a **surface/volumetric contact and buoyancy collider suite**. Rather than forcing cranes, 24-box towers, 200 m/s projectiles, GGPO rollback netcode, and 1,240-body debris piles through a single monolithic solver with contradictory tuning trade-offs, each simulation regime runs on its mathematically optimal formulation while sharing Apple Silicon 128-byte cache-line SoA design and `AllCoreTeam` 18-core execution.

### 1.1 Subsystem Matrix

| Subsystem | Header | Namespace | Position Units | Primary Ownership |
| :--- | :--- | :--- | :--- | :--- |
| **Core Types & Filters** | `Engine/Physics/Rigid/{Types,Gravity,CollisionFilter}.hpp` | `engine::physics::rigid` | **cm** (`*Cm`), SI vel/force | Shared body/collider ABI, layer bitmasks, contact & fluid sample records |
| **Maximal-Coordinate Joints** | `Engine/Physics/Rigid/Joints.hpp` | `engine::physics::rigid` | **cm** anchors, **m** limits/SI | `HingeJoint`, `ConeTwistJoint`, `SliderJoint`, `SixDofJoint`, `Block3x3LDLT`, implicit PD `MotorConfig` |
| **18-Core Parallel Solver & Island Rows** | `Engine/Physics/Rigid/{ParallelSolver,IslandRows}.hpp` | `engine::physics::rigid` | **cm** (`*Cm`), SI vel/force | Large rigid piles, destructible props, compound vehicles, ragdoll/machine bodies (**5.60× JoltPhysics**), shared `ParallelSolverConfig` & `packIslandRows` |
| **Featherstone ABA / RNEA** | `Engine/Physics/Rigid/Frontier/FeatherstoneArticulation.hpp` | `engine::physics::rigid::frontier` | **SI metres** (`*M`) | `>= 1,000:1` mass-ratio chains, cranes, robotic arms, zero-stretch skeletal hierarchies (`0.000000 m` joint drift) |
| **Sub-Stepped TGS-Soft + CCD** | `Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp` | `engine::physics::rigid::frontier` | **cm** (`*Cm`), **m** contact/slop | Tall stacks (24+ boxes), `200 m/s` vs `2 cm` wall CCD, Dzhanibekov gyroscopic spin, `< 20 µs` rollback snapshots |
| **Active-Edge Mesh / SDF / Buoyancy** | `Engine/Physics/Rigid/Frontier/MeshSdfBuoyancyCollider.hpp` | `engine::physics::rigid::frontier` | **SI metres** (`*M`) | Ghost-free static triangle terrain, cave/crater volumetric SDFs, exact clipped polyhedral Archimedes buoyancy |

### 1.2 Solver Ownership Decision Tree

```mermaid
flowchart TD
    Start["Rigid Body or Articulated Mechanism Needs Simulation"] --> Q1{"Is it a kinematic tree with high mass ratios (>= 10:1), cranes, robotics, or zero-drift chains?"}
    Q1 -->|Yes| Featherstone["Use FeatherstoneArticulationWorld (O(N) ABA/RNEA, FP64, SI metres, 0.000000 m separation)"]
    Q1 -->|No| Q2{"Does it require < 20 us rollback snapshots, 200 m/s TOI CCD, Dzhanibekov midpoint spin, or 24-high jitter-free stacks?"}
    Q2 -->|Yes| TgsSoft["Use TgsSoftCcdSolver (Sub-stepped TGS-Soft + Unbiased Relax + Bilateral TOI CCD + Snapshots)"]
    Q2 -->|No| Q3{"Is it > 4,000 fractured GPU-only debris fragments with simple analytical proxies?"}
    Q3 -->|Yes| GpuPipe["Offload broadphase/narrowphase to 40-Core Metal GpuCollisionPipeline (see Collision Manual)"]
    Q3 -->|No| Q4{"Does it need CompoundShape, Maximal-Coord Joints (Hinge/ConeTwist/Slider/6-DOF), Ragdoll Detachment, or 18-core large islands?"}
    Q4 -->|Yes| Parallel["Use ParallelPhysicsWorld (18-Core Round-7 SpatialSubdomainSplitter + 4-Wide NEON ManifoldBatch4)"]
    Q4 -->|No| Parallel

    SurfStart["Static Environment or Liquid Interaction"] --> S1{"Triangle mesh terrain / architecture with internal seams?"}
    S1 -->|Yes| ActiveEdge["Cook ActiveEdgeTriMesh (32 B/tri + 128 B TriBvhNode4 + Dihedral Voronoi Clamping)"]
    S1 -->|No| S2{"Caves, overhangs, or live CSG blast craters?"}
    S2 -->|Yes| VolSdf["Use VolumetricSdfField (Trilinear 8-voxel phi + analytical gradient + CSG union/carve)"]
    S2 -->|No| S3{"Floating hull, crate, or vessel in waves and currents?"}
    S3 -->|Yes| Buoy["Use computePolyhedralBuoyancy (Watertight clipped tetrahedra + 3-pt Gauss drag + added mass)"]
```

### 1.3 Coordinate Systems, Physical Units & Gravity Conventions

A critical invariant when bridging OrraMetal rigid subsystems is **strict unit discipline**. Never pass centimetre coordinates into `FeatherstoneArticulationWorld` or `MeshSdfBuoyancyCollider`, and never pass metre positions into `ParallelPhysicsWorld` or `TgsSoftCcdSolver`!

| Quantity | `Types.hpp` / `Joints.hpp` / `ParallelSolver.hpp` | `TgsSoftCcdSolver.hpp` | `FeatherstoneArticulation.hpp` | `MeshSdfBuoyancyCollider.hpp` |
| :--- | :--- | :--- | :--- | :--- |
| **World Position & Extents** | Centimetres (`posCm`, `halfExtentsCm`, `localAnchorACm`) | Centimetres (`positionCm`, `halfExtentsCm`, `ccdToleranceCm`) | **Metres** (`parentToJointPosM`, `initialBasePosM`, `LinkWorldState::pos*`) | **Metres** (`verticesM`, `centerM`, `originM`, `bodyPosM`) |
| **Contact & Limit Lengths** | `SliderJoint` / `SixDofJoint` limits in **m**; `penetrationSlopCm` in **cm**; internal lever arms `raM`, `rbM` in **m** (`0.01f * cm`) | `penetrationSlopM`, `speculativeDistanceM`, `separationM`, `localAnchorAM/BM` in **m**; AABB/CCD in **cm** | All coordinates `q` in **rad** (revolute) or **m** (prismatic / floating base) | All distances, depths, radii, margins, areas, volumes in **m**, **m²**, **m³** |
| **Linear Velocity** | SI `m/s` (`velMps`, `velX/Y/Z`) — position step multiplies by `100.f * dt` | SI `m/s` (`velX_/Y_/Z_`) — position step multiplies by `100.f * h` | SI `m/s` (`LinkWorldState::linVel*`, spatial `bot`) | SI `m/s` (`bodyVelMps`, `currentVelocityMps`) |
| **Angular Velocity** | SI `rad/s` (`angVelRadS`, `angVelX/Y/Z`) | SI `rad/s` (`angVelX_/Y_/Z_`) | SI `rad/s` (`qd`, `LinkWorldState::angVel*`, spatial `top`) | SI `rad/s` (`bodyAngVelRadS`) |
| **Mass & Inertia** | `kg`, `kg/m³`, `kg·m²` | `kg`, `kg/m³`, `kg·m²` | `kg`, `kg·m²` (FP64 internal) | `kg`, `kg/m³`, `kg·m²` |
| **Force, Impulse, Torque** | `N`, `N·s`, `N·m`, `N·m·s` | `N`, `N·s`, `N·m` | `N`, `N·s`, `N·m` | `N`, `N·m` |
| **Orientation** | Unit quaternion `V4{x, y, z, w}`, `identity = {0,0,0,1}` | Unit quaternion `V4{x, y, z, w}` | FP64 `Quatd{x, y, z, w}` (`worldState_` cached in FP32) | Unit quaternion `V4{x, y, z, w}` |
| **Up Axis & Default Gravity** | `+Z` up; `earth = {0, 0, -9.81f}` (`gravityCm = 981.0`) | `+Z` up; `gravityMps2 = -9.80665f` (signed Z) | `+Z` up; `gravityMps2 = -9.80665f` (signed Z) | `+Z` up; `gravityMps2 = +9.80665f` (**positive scalar magnitude**) |

> **Warning on Gravity Sign:** `featherstone_articulation_config.json` and `tgs_soft_ccd_solver_config.json` store `gravity_mps2` as **negative** (`-9.80665`, range `[-1000, 1000]`), whereas `mesh_sdf_buoyancy_collider_config.json` stores `gravity_mps2` as a **positive magnitude** (`+9.80665`, range `[0.0, 1000.0]`) because `computePolyhedralBuoyancy` computes upward buoyant force `fBuoy = {0, 0, +rho * g * vSub}`. Meanwhile `Gravity.hpp` defines `gravitySI = 9.81` (`earth = {0, 0, -9.81f}`). Always pass explicit gravity when coupling two worlds so hydrostatic equilibrium and free-fall match identically.

---

## 2. Core Rigid Types, Gravity & Collision Filtering

### 2.1 `Gravity.hpp` — Single-Source Acceleration Constants

`Engine/Physics/Rigid/Gravity.hpp` derives all centimetre and SI metre constants from a single double-precision authored constant so double-precision controller paths and single-precision solver paths never drift:

```cpp
namespace engine::physics::rigid {
inline constexpr double gravityCm   = 981.;
inline constexpr double gravitySI   = gravityCm / 100.;
inline constexpr float  gravityCmS2 = float( gravityCm );   // 981.0f cm/s^2
inline constexpr float  gravityMps2 = float( gravitySI );   // 9.81f  m/s^2
}
```

### 2.2 `CollisionFilter.hpp` — Bitmask Groups, Masks & Atomic Revisions

`Engine/Physics/Rigid/CollisionFilter.hpp` defines the canonical pair-acceptance and scene-query filtering ABI. **Membership (`group`) and response (`mask`) are strictly independent:**

| Constant / Type | Definition | Semantics |
| :--- | :--- | :--- |
| `bodyGroup` | `1u` (`0x01`) | Default dynamic rigid-body membership bit |
| `sceneryGroup` | `1u << 1` (`0x02`) | Static world geometry membership bit (auto-assigned to static bodies by `ParallelPhysicsWorld::addBody`) |
| `drivenGroup` | `1u << 3` (`0x08`) | Kinematic / motor-driven surfaces (bit 2 is intentionally reserved in the ABI) |
| `CollisionFilter` | `{ uint32_t group, mask; }` | Exact pair-filter tuple; `CollisionFilter::of(target)` extracts `{target.group, target.mask}` |
| `acceptsPair(a, b)` | `(a.group & b.mask) && (b.group & a.mask)` | Symmetric mutual visibility predicate; **both** bodies must allow the other's group |
| `CollisionQuery` | `{ uint32_t mask = ~0u; uint64_t skip = 0; }` | `sees(target)` returns `(target.group & mask) && (!skip || target.id != skip)` |
| `FilterResult` | `enum class : uint8_t { Changed, Unchanged, Missing, Stale, Rejected }` | Conditional pre-commit filter mutation status (no filter mutation is allowed inside contact workers or between solved path segments) |

**Special Filter Combinations:**
- **Query-only wall (invisible to rigid pair contact, visible to ray/sweep queries):** `group = sceneryGroup, mask = 0u`. `acceptsPair` fails because `b.mask == 0`, while `CollisionQuery{sceneryGroup}.sees(wall)` succeeds.
- **Completely hidden / ghost body:** `group = 0u` makes the shape invisible to both `acceptsPair` and `CollisionQuery::sees`.
- **Note on `ParallelPhysicsWorld` vs `CollisionFilter`:** `ParallelPhysicsWorld` stores `layerMask` (used in `QBVH4::queryBox`) and `collisionGroup` (where `collisionGroup == 0` collides with everything, and equal non-zero `collisionGroup` skips intra-group self-collision, e.g., within one ragdoll or articulated machine). `TgsSoftCcdSolver` checks `(layerMask_[i] & layerMask_[j]) != 0u` and equal non-zero `collisionGroup_`.

### 2.3 `Types.hpp` — Core Bodies, Colliders, Collision Events & Fluid Coupling

`Engine/Physics/Rigid/Types.hpp` defines the foundational scene-interchange structs and constants:

- `earth = V3{ 0, 0, -gravityMps2 }` (`{0, 0, -9.81f}`)
- `identity = V4{ 0, 0, 0, 1 }`
- `maxBodies = 256u`, `maxPairEvents = 12 * maxBodies` (`3072u`) — legacy fixed-cap simulation constants (note: `ParallelPhysicsWorld` and `TgsSoftCcdSolver` dynamically scale far beyond 256 bodies via `AlignedBuffer` and `std::vector`).

#### `enum class Material : uint8_t`
Values `1..10` share the contact system's debris table and must stay synchronized with Lighting's optical table (`0 = None` has no visible material):
`None(0)`, `Blood(1)`, `Thread(2)`, `Pinion(3)`, `Splinter(4)`, `Dust(5)`, `Chip(6)`, `Spark(7)`, `Oil(8)`, `Smoke(9)`, `Spray(10)`, `Limestone(11)`, `Glass(12)`, `Iron(13)`, `Wood(14)`, `Water(15)`, `Residue(16)`, `Snow(17)`, `Sleet(18)`, `Count(19)`.

#### Core Struct Field Reference (`Types.hpp`)

| Struct | Field | Type | Default | Description |
| :--- | :--- | :--- | :--- | :--- |
| **`Shape`** | `kind` | `Geometry` (`Box`, `Sphere`) | `Geometry::Box` | Primitive kind (`halfCm.x` = radius for `Sphere`) |
| | `halfCm` | `V3` | `{1, 1, 1}` | Half-extents in centimetres |
| **`Body`** | `id` | `uint64_t` | `0` | Persistent body identifier |
| | `shape` | `Shape` | `{}` | Analytic box or sphere geometry |
| | `positionCm`, `rotation` | `V3`, `V4` | `{}`, `identity` | World CoM (cm) & orientation quaternion |
| | `velocityMps`, `angularRadS` | `V3`, `V3` | `{}`, `{}` | Linear (`m/s`) & angular (`rad/s`) velocity |
| | `densityKgM3`, `friction`, `restitution` | `float` | `1000.f`, `0.6f`, `0.1f` | Material density & contact coefficients |
| | `material` | `Material` | `Material::Limestone` | Physical/optical material tag |
| | `group`, `mask` | `uint32_t` | `bodyGroup`, `~0u` | Collision filter membership & mask |
| | `sleepTicks`, `asleep` | `uint16_t`, `bool` | `0`, `false` | Sleep accumulator & asleep state |
| | `wetness`, `poreKg` | `float`, `double` | `0.f`, `0.0` | Surface film wetness & retained internal liquid mass |
| **`Collider`** | `id`, `shape`, `positionCm`, `rotation` | — | `0`, `{}`, `{}`, `identity` | Static or kinematic surface pose at interval **START** |
| | `velocityMps`, `angularRadS` | `V3`, `V3` | `{}`, `{}` | Driven motion (zero for static; solver never mutates) |
| | `friction`, `restitution`, `material` | `float`, `float`, `Material` | `0.6f`, `0.1f`, `Limestone` | Surface contact properties |
| | `group`, `mask` | `uint32_t` | `sceneryGroup`, `~0u` | Scenery filter bits |
| | `coupledKg` | `float` | `0.f` | Effective contact mass for driven surfaces (`0` = static/infinite) |
| | `halfSpineCm` | `float` | `0.f` | Sweeps spherical section along local Z `[-halfSpineCm, +halfSpineCm]` (contact shape only, never free-body inertia) |
| | `pivotArmCm` | `V3` | `{}` | Initial world-space lever arm for prescribed rotation about a separate shaft |
| **`Collision`** | `a`, `b` | `uint64_t` | `0`, `0` | Colliding body/collider IDs |
| | `pointCm`, `normal` | `V3`, `V3` | `{}`, `{}` | World contact point (cm) and normal **from B into A** |
| | `relativeMps`, `impulseNs` | `V3`, `V3` | `{}`, `{}` | Pre-contact relative velocity (`A - B`) and impulse on A |
| | `fraction` | `float` | `0.f` | Normalized TOI fraction in `[0, 1]` |
| | `dissipatedJ`, `slidingJ` | `float`, `float` | `-1.f`, `0.f` | Solver pair energy dissipation (`< 0` = unavailable) & sliding portion |
| | `localPointACm`, `localPointBCm` | `V3`, `V3` | `{}`, `{}` | Contact witness in each first-hit local frame |
| | `materialB`, `frictionB`, `restitutionB` | `Material`, `float`, `float` | `None`, `-1.f`, `-1.f` | Receiver surface properties at query time (`< 0` = not provided) |
| | `workAtContact` | `bool` | `false` | `true` only if `dissipatedJ` belongs to this first loaded manifold |
| | `firstRotationA`, `firstRotationB` | `V4`, `V4` | `identity`, `identity` | Quaternions at first-hit time |
| | `castReceiverMps(fromCm, toCm, start, end)` | method → `V3` | — | Reconstructs receiver velocity from sphere-cast endpoints: `(toCm - fromCm) * (0.01f / ((end - start) * SimulationTick)) - relativeMps` |
| **`FluidBox`** | `id`, `lowCm`, `highCm`, `densityKgM3`, `currentMps`, `condition` | — | `1000.f` | Analytic basin or thermo-material-backed fluid volume (`thermo::Condition`) |
| **`FluidSample`** | `valid`, `surfaceCm`, `depthCm`, `densityKgM3`, `currentMps`, `mobileDepthM`, `gaugePa`, `pressurePa`, `localDensityKgM3`, `temperatureK`, `material`, `hasTransport`, `exposure`, `fractionOriginal`, `inflowPerS`, `renewalPerS`, `evaporatedKgM2s`, `iceFraction`, `foam`, `meanAgeSeconds`, `salinityGkg`, `viscosityPaS`, `tensionNm` | — | — | Full thermodynamic & hydrodynamic point sample (depth signed relative to query; `mobileDepthM` clipped at bed) |

---

## 3. 18-Core Heterogeneous Parallel Rigid Solver (`ParallelSolver.hpp`)

`Engine/Physics/Rigid/ParallelSolver.hpp` implements `ParallelPhysicsWorld` — OrraMetal's flagship high-throughput maximal-coordinate rigid-body and joint solver engineered specifically around Apple Silicon's heterogeneous Super + Performance core topology, 128-byte cache lines, and 4-wide ARM64 NEON registers.

### 3.1 Apple M5 Max Roofline & JoltPhysics 5.60× Throughput Comparison

On **Apple M5 Max** (18 CPU cores: 6 Super + 12 Performance, 128 B L1D/L2 cache lines), `ParallelPhysicsWorld` achieves **`2,532.3 steps/sec` (`0.395 ms/step`)** on the 1,240-box `PyramidScene` (`allowSleeping = false`, 60 Hz, 10 velocity iterations) — **5.60× faster** than JoltPhysics `Distribution` peak (`452.5 steps/sec` at 4 threads) — while maintaining **100% bitwise determinism across `1T == 4T == 6T == 8T == 10T == 12T == 14T == 16T == 18T`** (verified via `ParallelPhysicsWorld::digest()`).

```mermaid
xychart-beta
    title "1,240-Box PyramidScene Throughput on Apple M5 Max (steps/sec, 10 PGS iters, sleeping off)"
    x-axis ["Jolt 4T Peak", "OrraMetal 18T (ParallelPhysicsWorld)"]
    y-axis "Simulation Steps / Second" 0 --> 2800
    bar [452.5, 2532.3]
```

**Why It Beats JoltPhysics 5.60× on Apple Silicon:**
1. **Round-7 4-Wave Shifted 2×2 `SpatialSubdomainSplitter`:** Replaces high-barrier edge coloring with a 4-wave shifted 2×2 spatial decomposition (`~44` Darwin `FutexBarrier` waits total across 10 iterations) and Morton-groups permuted `SolverBodyVel` per cell padded to exact 128-byte (4-slot) cache-line boundaries — **zero cross-core false sharing in all 4 waves**.
2. **Single-Pass O(N) 16-Slot Streaming 4-Wide NEON Packer:** Sorts each 2×2 block's contacts bottom-to-top and packs conflict-free contacts directly into 4-wide `ManifoldBatch4`s (~94% full SIMD lane density, near-zero scalar tail).
3. **1,280 B Isotropic-Fast-Path `ManifoldBatch4`:** Keeps `vRelN` scalar projection across 1..4 points (1 FMA/point instead of 12 linear-velocity ops/point), reuses `rxn`/`rxt`/`n` with scalar `invIA`/`invIB` on isotropic bodies (**42 fewer 128-bit vector loads per batch per iteration**), and allocates `ManifoldAniso4` out-of-line **only** when an island actually contains anisotropic bodies.
4. **Super-First L1-Pinned LPT Scheduling:** Tasks inside each wave are sorted descending by weight (`cc + 2*jc`). Worker `workerId` executes `tasks[tBeg + workerId]` first with **zero atomics**, pinning the 6 heaviest center pyramid blocks to the 6 M5 Max Super cores across all 10 iterations before stealing tail tasks dynamically.
5. **Phase Fusion & Zero-Alloc Steady State:** On single-large-island scenes with no joints, velocity integration + `SolverBodyVel` sync (`Phase A0`) and `SolverBodyVel` unsync + position integration + `WarmContactCache` update (`Phase D/E`) execute inside a **single `AllCoreTeam::run` region**, overlapping Worker 0's contact routing with Workers 1..17's velocity integration.

### 3.2 End-to-End 8-Phase Execution Pipeline

A cold or dirty tree finishes its Morton work before the solver leases the collision team. The narrow phase gives each pair chunk a disjoint range in the contact array. After the team joins at a barrier, the caller compacts valid hits in input order, moving ranges toward the front. Another barrier protects reuse of the space. The solver can traverse a loose candidate set in multiple windows without retaining a separate contact vector for every worker.

The standard integration path uses one `dispatchWaves` grant across velocity updates, independent small islands and position updates. The final large island owns position updates when present. A single large island with no small islands or joints can also own the velocity update. Check `telemetry().workers.integrationWaves` for the number of participants in the shared dispatch. Zero means the solver skipped that dispatch. One includes a nested call where the parent already holds all helpers. The engine uses `parallel_integration_bodies`, `island_work_per_worker` and the configured `dynamic_chunk_divisor_per_worker` to size the work.

```mermaid
flowchart LR
    P1["1. AABB + Axes + Fat-Escape (BodyBoxCache 64B, BodyAabb 32B)"] --> P2["2. QBVH4 Broadphase Sync (Clean / IncrementalDirty / FullRebuild)"]
    P2 --> P3["3. Chunked Tight-AABB Filter + Fast Box-Box SAT / GJK-EPA"]
    P3 --> P4["4. Lock-Free Atomic Union-Find Islands (Skipped O(1) on Exact Topology Match)"]
    P4 --> P5["5. 4-Wide NEON Vel Integration + Implicit Gyro (Fused into Phase A0 if 1 Large Island)"]
    P5 --> P6A["6a. Independent islands in AllCoreTeam::dispatchWaves (scalar PGS)"]
    P5 --> P6B["6b. Large Islands: Round-7 SpatialSubdomainSplitter + 4-Wide NEON ManifoldBatch4"]
    P6A --> P7["7. 4-Wide NEON Pos/Quat Integration + World Inertia Refresh"]
    P6B --> P7
    P7 --> P8["8. Two-Tier WarmContactCache (In-Place or Overlapped Rebuild) + Contact Events + Island Sleeping"]
```

```mermaid
sequenceDiagram
    participant Main as Worker 0 (Super Core)
    participant Team as Workers 1..17 (AllCoreTeam)
    participant Cache as WarmContactCache (8 KiB Bloom)

    Note over Main,Team: Single Fused Large-Island Team Region (solveLargeIsland)
    par Phase A0 (Overlapped when topology changed)
        Main->>Main: routeContactsAndBuildTasks (4 shifted 2x2 waves)
        Main->>Main: NEON vel integrate + sv sync (dynamic steal)
    and
        Team->>Team: NEON vel integrate + sv sync (32-body chunks)
    end
    Main<<->>Team: FutexBarrier (Phase A0 done)

    par Phase A2 (Streaming 4-Wide NEON Pack)
        Main->>Main: buildTaskLocal (16-slot packer) -> finalizeTaskOffsets
        Team->>Team: buildTaskLocal (16-slot packer)
    end
    Main<<->>Team: FutexBarrier
    par Phase A2b (Direct Hit -> 1,280 B ManifoldBatch4 Pack)
        Main->>Cache: Read h.cachedWarm (lock-free)
        Team->>Cache: Read h.cachedWarm (lock-free)
    end
    Main<<->>Team: FutexBarrier

    Note over Main,Team: Phase B (Warm-Start) + Phase C (10 Velocity Iterations x 4 Waves)
    loop iter = 0 .. velocityIterations - 1
        loop wave = 0 .. 3 (activeSpatialWaves)
            Main->>Main: L1-pinned task[tBeg+0] + dynamic LPT steal
            Team->>Team: L1-pinned task[tBeg+w] + dynamic LPT steal
            Main<<->>Team: FutexBarrier
        end
    end

    par Phase D + E1 (Post-Step Fusion)
        Main->>Main: Unsync sv -> SoABodies + NEON pos integrate + extract SolvedImpulse
        Team->>Team: Unsync sv -> SoABodies + NEON pos integrate + extract SolvedImpulse
    end
    Main<<->>Team: FutexBarrier

    par Phase E2 (Two-Tier WarmContactCache Update)
        Main->>Cache: In-Place Update OR memset(table+bloom) + final non-atomic insert
        Team->>Cache: Dynamic-steal writeWarmEntry (64-entry chunks)
    end
```

### 3.3 128-Byte Cache-Line SoA Storage & Struct Byte Layouts

#### `AlignedBuffer<T, Alignment = 128>`
Contiguous trivially-copyable heap buffer allocated via `::operator new(newCap * sizeof(T), std::align_val_t(128))`. Every allocation rounds capacity up to a multiple of 4 (`(newCap + 3u) & ~3u`) so 4-wide NEON loads/stores never overrun array bounds. Uses exact initial reservations on first `reserve()`, then `1.5×` growth (`cap + max(cap/2, 16)`) to avoid giant power-of-two slabs. Provides `resizeUninitialized(n)` and `push_back_unpadded(val)` for zero-memset hot scratch paths.

#### `struct alignas(128) SoABodies`
Splits **hot NEON simulation streams** from **cold shape/material metadata**:
- **Hot 128 B-aligned streams:** `posX/Y/Z`, `velX/Y/Z`, `angVelX/Y/Z`, `invMass`, symmetric world inverse inertia (`invIxx`, `invIxy`, `invIxz`, `invIyy`, `invIyz`, `invIzz`), `rot` (`V4`), `sleepTicks` (`uint16_t`), `activeMask` (`0xFFFFFFFFu` active dynamic, `0u` static/kinematic/sleeping — used directly as ARM64 `vbslq_f32` select mask!).
- **Compact Shape Compression (`CompactShape`, 48 B):** Replaces storing a full 2,208 B `collision::ConvexShape` per body! Stores `V3 halfExtentsCm`, `V3 capsuleAxis`, `int32_t hullIndex = -1`, `collision::ConvexKind kind`. Full `ConvexHullData` is stored out-of-line in `hullShapes` **only** for `ConvexKind::ConvexHull` bodies; `CompoundShape` instances live out-of-line in `compounds` indexed by `compoundIndex[i]`.
- **Isotropic Inertia Detection (`detectIsotropic`):** Checks whether `localInertia` is diagonal and equal across all 3 axes within `1e-5f * max(1, |d0|, |d1|, |d2|)`. Sets `isIsotropicInertia[i] = 1u`, skipping the `R * I_loc^-1 * R^T` rotation transform on every step, skipping implicit gyroscopic torque, and activating the zero-load isotropic `ManifoldBatch4` solver path!

#### Exact Cache-Line Byte Layouts (`ParallelSolver.hpp`)

```text
+======================================================================================+
| BodyBoxCache (alignas(64), static_assert sizeof == 64 B — 1/2 Apple M5 Cache Line)   |
+-----------+-----------+-----------+-----------+-----------+-----------+--------------+
| 0..3: px  | 4..7: py  | 8..11: pz | 12..15:hx | 16..19:a0x| 20..23:a0y| 24..27: a0z  |
+-----------+-----------+-----------+-----------+-----------+-----------+--------------+
| 28..31:hy | 32..35:a1x| 36..39:a1y| 40..43:a1z| 44..47:hz | 48..51:a2x| 52..55: a2y  |
+-----------+-----------+-----------+-----------+-----------+-----------+--------------+
| 56..59:a2z| 60..63:rad (bounding radius in cm)                                       |
+======================================================================================+

+======================================================================================+
| BodyAabb (alignas(32), static_assert sizeof == 32 B — 4 bodies / 128 B Cache Line)   |
+-----------+-----------+-----------+-----------+-----------+-----------+--------------+
| 0..3:minX | 4..7:minY | 8..11:minZ|12..15:flgs| 16..19:mxX| 20..23:mxY| 24..27: mxZ  |
+-----------+-----------+-----------+-----------+-----------+-----------+--------------+
| 28..31: pad (= boundingRadiusCm)                                                     |
| flags bits: bit0=isStatic, bit1=isDynamic, bit2=asleep, bit3=hasGroup, bit4=SimpleBox|
+======================================================================================+

+======================================================================================+
| SolverBodyVel (alignas(32), sizeof == 32 B — 4 slots / 128 B Cache Line)             |
| Slot `dummySlot` is zeroed sentinel for static/world/masked lanes (branchless gather)|
+-------------------------------------------+------------------------------------------+
| 0..15:  float v[4] = { vx, vy, vz, invM } | 16..31: float w[4] = { wx, wy, wz, isoI }|
|   (v[3] = invMass; w[3] = isoInvI >= 0, or -1.f when body has anisotropic inertia!)  |
+===========================================+==========================================+

+======================================================================================+
| ManifoldBatch4 (alignas(128), ~1,280 B = 10 Apple Silicon 128 B Cache Lines)         |
+--------------------------------------------------------------------------------------+
| Header (64 B):                                                                       |
|   bodyA[4] (16B) | bodyB[4] (16B) | contactIdx[4] (16B) | anisoIdx (4B)              |
|   pointCount[4] (4B) | dynMaskA | dynMaskB | laneCount | maxPoints | hasWarm (5B+3B) |
+--------------------------------------------------------------------------------------+
| Shared Basis & Mass Streams (224 B, all alignas(16) float[4]):                       |
|   nx, ny, nz (48B) | t1x, t1y, t1z (48B) | t2x, t2y, t2z (48B)                       |
|   invMassA, invMassB, invIA, invIB, mu (80B)                                         |
+--------------------------------------------------------------------------------------+
| Centroid 2D Friction & Twist Streams (288 B, all alignas(16) float[4]):              |
|   rxt1A[x,y,z], rxt1B[x,y,z] (96B) | rxt2A[x,y,z], rxt2B[x,y,z] (96B)                |
|   invEffT1, invEffT2, lamT1, lamT2, invEffTwist, lamTwist (96B)                      |
+--------------------------------------------------------------------------------------+
| 4 Contact Point Rows: ManifoldPoint4 pts[4] (4 x 160 B = 640 B):                     |
|   Per point: rxnA[x,y,z] (48B) | rxnB[x,y,z] (48B)                                   |
|              invEffN (16B) | bias (16B) | leverDist (16B) | lamN (16B)               |
+--------------------------------------------------------------------------------------+
| Total unpadded: 64 + 224 + 288 + 640 = 1,216 B -> padded to 128 B align = 1,280 B!   |
| Side array ManifoldAniso4 (alignas(64), 672 B) allocated ONLY if islandHasAnisotropic|
+======================================================================================+
```

### 3.4 4-Wide ARM64 NEON Integration & Implicit Gyroscopic Torque

#### `integrateVelocitiesNEONRange(bodies, begin, end, gravityMps2, linearDamping, angularDamping, dt, enableGyroscopic)`
Processes 4 bodies per iteration over 4-aligned ranges `[begin, end)` using `vld1q_f32`, `vaddq_f32`, `vmulq_f32`, and branchless `vbslq_f32(activeMask, next, cur)`:
$$\mathbf{v}' = (\mathbf{v} + \mathbf{g}\Delta t)\cdot \operatorname{clamp}(1 - c_{\text{lin}}\Delta t, 0, 1), \qquad \boldsymbol{\omega}' = \boldsymbol{\omega}\cdot \operatorname{clamp}(1 - c_{\text{ang}}\Delta t, 0, 1)$$

#### `applyImplicitGyroscopicTorque(bodies, i, dt)`
Immediately following linear/angular damping (when `enableGyroscopic == true`, `activeMask[i] != 0`, `isIsotropicInertia[i] == 0`, and $\|\boldsymbol{\omega}_{\text{world}}\|^2 \ge 10^{-6}$), performs Erwin Catto's (GDC 2015) single-step local-frame Newton solve **paired with exact angular-momentum-sphere projection**:

1. Transform into body-local frame: $\boldsymbol{\omega}_0 = q^{-1} \boldsymbol{\omega}_{\text{world}}$, $\mathbf{L}_0 = \mathbf{I}\boldsymbol{\omega}_0$.
2. Residual: $\mathbf{f} = \Delta t (\boldsymbol{\omega}_0 \times \mathbf{L}_0)$. Early exit if $\|\mathbf{f}\|^2 < 10^{-12}$ or $\|\mathbf{L}_0\|^2 < 10^{-16}$.
3. Exact Jacobian: $\mathbf{J} = \mathbf{I} + \Delta t\bigl([\boldsymbol{\omega}_0]_\times \mathbf{I} - [\mathbf{L}_0]_\times\bigr)$. Guard $|\det(\mathbf{J})| \ge 10^{-16}$.
4. Newton update: $\boldsymbol{\omega}_{\text{next}} = \boldsymbol{\omega}_0 - \mathbf{J}^{-1}\mathbf{f}$, $\mathbf{L}_{\text{next}} = \mathbf{I}\boldsymbol{\omega}_{\text{next}}$.
5. **Momentum-sphere re-projection:** $\mathbf{L}_{\text{cons}} = \mathbf{L}_{\text{next}} \sqrt{\|\mathbf{L}_0\|^2 / \|\mathbf{L}_{\text{next}}\|^2}$, $\boldsymbol{\omega}_{\text{world}}' = q (\mathbf{I}^{-1}\mathbf{L}_{\text{cons}})$. This removes the artificial energy/momentum decay of backward Euler while preserving unconditional A-stability on fast asymmetric tumblers.

#### `integratePositionsNEONRange(bodies, begin, end, dt)`
Advances positions in centimetres via `vfmaq_f32(curP, vel, 100.f * dt)` masked by `activeMask`, then integrates non-zero angular velocities via exponential map `collision::rotate(bodies.rot[i], dt * w)` and refreshes the world inverse inertia tensor **only** for anisotropic bodies (`!isIsotropicInertia[i]`).

### 3.5 Lock-Free Atomic Union-Find Island Builder

`LockFreeIslandBuilder` partitions all dynamic bodies, active contacts, and unbroken joints into independent connected components with zero global locks:

- **Adaptive Serial/Parallel Dispatch:** Below `16,384` contact links, uses zero-atomic `findRootSerial` / `uniteSerial` (path halving on plain `uint32_t`). At `>= 16,384` contact links with `enableParallel == true`, runs lock-free CAS path-halving (`findRoot` + `unite` with `compare_exchange_weak(..., acq_rel, relaxed)`) across `AllCoreTeam::parallelForDynamic` in 512-link chunks.
- **Cycle-Free Deterministic Roots:** `unite` always attaches the **larger body index to the smaller body index** (`if (a < b) swap(a, b); p[a] = b;`). This prevents union cycles and makes root indices invariant to thread interleaving.
- **Canonical Island Ordering:** Islands are sorted deterministically by `minBodyId` (`uint64_t`), then prefix-sum scattered in $O(N)$ into contiguous `islandBodies`, `islandContacts`, and `islandJoints` arrays.
- **Large Island Classification:** An island is flagged `isLarge = true` when:
  $$N_{\text{bodies}} \ge \texttt{largeIslandBodyThreshold} \quad \lor \quad (N_{\text{contacts}} + N_{\text{joints}}) \ge \texttt{largeIslandConstraintThreshold}$$
  - *Note:* `ParallelSolverConfig` defaults to `48` bodies / `64` constraints (matching `parallel_solver_config.json`), whereas `LockFreeIslandBuilder::buildIslandsLockFree` default C++ arguments are `64` / `96`. `ParallelPhysicsWorld::step` always forwards `cfg.largeIslandBodyThreshold` and `cfg.largeIslandConstraintThreshold`.
- **O(1) Exact-Topology Reuse:** When a scene has a single large island, zero small islands, zero joints, unchanged `bodyTopologyVersion`, identical `activeMask` (`memcmp == 0`), and identical `contactLinks` (`memcmp == 0`), `ParallelPhysicsWorld::step` skips both `buildIslandsLockFree` and `SpatialSubdomainSplitter` partitioning completely, jumping straight to Jacobian repacking!

#### Shared Island Row Packing & Solver Policy (`OrraMetal/Engine/Physics/Rigid/IslandRows.hpp`)

`OrraMetal/Engine/Physics/Rigid/IslandRows.hpp` (`namespace engine::physics::rigid`, included by `ParallelSolver.hpp:8`) decouples the solver configuration schema, non-owning island row slices, worker-sizing predicates, and deterministic stable row scatter from `ParallelPhysicsWorld` so both the engine solver pool and game-side island consumers can share identical scheduling thresholds and bounds-checked packing against their own storage containers:

| Symbol (`IslandRows.hpp`) | Definition / Signature | Purpose & Invariants |
| :--- | :--- | :--- |
| **`ParallelSolverConfig`** | Full config struct (`fromConfig()`, `loadDefaultConfig("Physics/Rigid/ParallelSolver")`, `static constexpr uint32_t unionThreshold = 16384u`) | Single source of truth for `parallel_solver_config.json` (detailed in [§3.10](#310-parallelsolverconfig--parallel_solver_configjson-schema)). |
| **`IslandData`** | `{ uint64_t minBodyId; uint32_t bodyBegin, bodyEnd, contactBegin, contactEnd, jointBegin, jointEnd; bool hasActiveBody, isLarge; }` | Non-owning half-open `[Begin, End)` row ranges for solvers that already know connected bodies; neither world anchors nor sleeping rows join two islands. |
| **`noIsland`** | `inline constexpr uint32_t noIsland = UINT32_MAX` | Sentinel returned by `islandAt(i)` for inactive/sleeping/unassigned constraint rows skipped during scatter. |
| **`parallelCollisions(cfg, bodies, pairs)`** | `cfg.enableParallel && (bodies >= cfg.parallelCollisionBodies \|\| pairs >= cfg.parallelCollisionPairs)` | Decides whether the combined collision pass runs in parallel across `AllCoreTeam`. |
| **`solverWorkers(cfg)`** | `(cfg.enableParallel && cfg.maxWorkerThreads != 1u) ? engine::jobs::workerCeiling(cfg.maxWorkerThreads) : 1u` | Resolves the active worker ceiling from `Engine/Core/Jobs.hpp` without hardcoding core counts. |
| **`islandWork(contacts, joints)`** / **`islandWork(IslandData)`** | `contacts + 4u * joints` | Deterministic work-unit heuristic weighting articulated joints `4×` single contact manifolds. |
| **`islandTasks(cfg, count, work)`** | Bounded by `min(solverWorkers(cfg), count, work / max(1u, cfg.islandWorkPerWorker))` | Returns `0` when `!count \|\| !work`, `1` when serial or below `2` work slices per worker, else the exact worker grant for independent island waves. |
| **`packIslandRows<Begin, End>(islands, count, islandAt, reserve)`** | Two-pass deterministic counting-sort / stable scatter returning total packed `uint32_t length` | Used by `ParallelSolver.hpp` (lines `859`, `866`) for both contacts (`&IslandData::contactBegin/End`) and joints (`&IslandData::jointBegin/End`). Pass 1 counts per-island rows (throwing `std::out_of_range` if `id >= islands.size()`), converts counts to exclusive prefix sums `[Begin, End)`, and requests storage via `reserve(length)` (throwing `std::length_error` if `rows.size() < length`). Pass 2 uses `.*Begin` as a provisional write cursor bounded by `.*End`, throwing `std::logic_error` if `islandAt(i)` mutates between passes or final cursors disagree with `.*End`, then restores `.*Begin` cleanly. |

### 3.6 Round-7 `SpatialSubdomainSplitter` & 16-Slot Streaming NEON Batch Packer

Large islands cannot be solved serially on 1 core without bottlenecking M5 Max, nor can traditional edge-coloring avoid massive barrier overhead (often 12–24 colors × 10 iterations = 120–240 barriers). `SpatialSubdomainSplitter` solves this in 4 stages:

1. **Stage 1a (`prepareBodyCells`):**
   - Computes island AABB, average body AABB width `avgW`, and `islandHasAnisotropic`.
   - Selects 2D projection axes `(ax0, ax1)` — preserves horizontal `(X, Y)` so vertical gravity columns stay inside one cell unless `min(span.x, span.y) < 0.25f * span.z` (tall thin walls choose the two largest spans).
   - Computes grid dimensions `(nx, ny)` (even, capped at `maxDim ∈ {6, 8, 12, 14, 16}` scaling with `nB` up to `>= 2500`) using cell width `>= 1.05 * avgW` so touching bodies are almost always within `<= 1` cell apart.
   - **Morton 2×2 Block Layout + 128 B Cache-Line Padding:** Maps cell `(gx, gy)` to:
     $$\text{cellId} = \bigl(((g_y \gg 1) \cdot w_{0,nx} + (g_x \gg 1)) \ll 2\bigr) \;\big|\; (g_x \,\&\, 1) \;\big|\; ((g_y \,\&\, 1) \ll 1)$$
     Every non-empty cell's `SolverBodyVel` range is rounded up to a 4-slot boundary (`(permOffset + 3u) & ~3u`, i.e., `4 × 32 B = 128 B`), placing every cell on **exclusive Apple Silicon cache lines**! A zeroed 4-slot `dummySlot` is appended at the end for static/masked lanes.
2. **Stage 1b (`routeContactsAndBuildTasks`):**
   - Routes every dynamic-dynamic contact/joint pair `(a, b)` where `|gxA - gxB| <= 1` and `|gyA - gyB| <= 1` into one of **4 conflict-free shifted 2×2 spatial waves**:
     - **Wave 0** (`oddX=0, oddY=0`): Cell interiors + even-X/Y/diagonal seams (~70% of contacts) + all dynamic-static pairs.
     - **Wave 1** (`oddX=1, oddY=0`): Odd-X seams + odd-X/even-Y diagonals (~15%).
     - **Wave 2** (`oddX=0, oddY=1`): Odd-Y seams + even-X/odd-Y diagonals (~12%).
     - **Wave 3** (`oddX=1, oddY=1`): Odd-X/odd-Y corner diagonals (~3%).
   - Pairs spanning `> 1` cell fall back to a 32-color greedy bitmask residual bucket (`kMaxResidualColors = 32`, color 31 = serial tail) — empty (`0` residual barriers) on regular stacks/pyramids.
   - Sorts tasks inside each wave descending by `weight = contactCount + 2 * jointCount` (tie-broken by `blockId`) for Longest-Processing-Time-First (LPT) scheduling.
3. **Stage 2 (`buildTaskLocal` — parallel across 18 cores):**
   - Sorts each 2×2 block's contacts bottom-to-top by `min(posZ[a], posZ[b])` (tie-broken by `cIdx`) to preserve optimal Gauss-Seidel bottom-up convergence.
   - Runs a **single-pass O(N) 16-slot streaming 4-wide NEON packer**: maintains 16 open `BatchSlot`s and a `uint16_t bodySlotMask[bodyCount]`. For each contact `(a, b)`, finds the lowest non-empty open slot where neither `a` nor `b` is present (`avail = ~(mask[a] | mask[b])`), preferring partially-filled slots (`avail & nonEmptyMask`). As soon as a slot hits 4 lanes, it immediately flushes to `localSlots` and clears only its 8 body bits — zero full-array clear passes! Partial slots with 2–3 lanes flush as partial `ManifoldBatch4`; 1-lane stragglers go to `localScalars`.
4. **Stage 2b (`finalizeTaskOffsets`):** Worker 0 prefix-sums batch/scalar counts and allocates `batches`, `anisoBatches` (only if `islandHasAnisotropic`), and `scalarPrepared` via `resizeUninitialized`.

### 3.7 `ManifoldBatch4` & `ManifoldAniso4` Register-Only NEON Contact Solver

Both `warmStartManifoldBatch4NEON` and `solveManifoldBatch4NEON` load 4 bodies via pure-register 4×4 AoS↔SoA NEON transposes (`load4SolverVel` / `store4SolverVel` using `vtrn1q_f32`/`vtrn2q_f32` + `vzip1q_f64`/`vzip2q_f64`, zero stack bounce) and execute **zero cross products and zero 3×3 matrix multiplies** inside the velocity loop:

1. **Normal Impulse Rows (`1..4` points, compile-time specialized for `maxPts == 4`, `1`, or general):**
   - Computes initial scalar normal velocity `vRelN = dot(vA - vB, n)` once before the point loop.
   - For each point $k$:
     $$v_{n,k} = v_{\text{rel},n} + \boldsymbol{\omega}_A \cdot (\mathbf{r}_{A,k} \times \mathbf{n}) - \boldsymbol{\omega}_B \cdot (\mathbf{r}_{B,k} \times \mathbf{n})$$
     $$\lambda_{n,k}' = \max\bigl(0,\; \lambda_{n,k} + (b_k - v_{n,k})\, K_{n,k}^{-1}\bigr), \qquad \Delta\lambda_{n,k} = \lambda_{n,k}' - \lambda_{n,k}$$
   - Updates `vRelN += (invMassA + invMassB) * dN` in **1 FMA** instead of modifying `vA`/`vB` per point, accumulating `dSumN`, `sumN`, and `sumLeverN += nextN * leverDist`.
   - On the isotropic fast path (`anisoIdx == kNoAnisoBatch`), updates angular velocities directly with `rxn * (invI * dN)` reusing already-loaded `rxn` registers.
   - Applies linear velocity delta `dSumN * n` to `vA` and `vB` **once** after all 4 points!
2. **Coupled 2D Centroid Coulomb Friction Cone:**
   - Computes centroid tangent velocities $v_{t1}, v_{t2}$ using precomputed centroid lever Jacobians `rxt1A/B`, `rxt2A/B`.
   - Updates unconstrained $\lambda_{t1}', \lambda_{t2}' = \lambda_{t} - v_t K_t^{-1}$, then clamps radially onto the circular cone $\sqrt{\lambda_{t1}'^2 + \lambda_{t2}'^2} \le \mu \sum_k \lambda_{n,k}$ using 2-NR ARM64 `vrsqrteq_f32` / `vrsqrtsq_f32`.
3. **Torsional (Twist) Friction around Contact Normal (`maxPts > 1`):**
   - Prevents flat-resting boxes from spinning endlessly on frictionless contact centroids:
     $$\lambda_{\text{tw}}' = \operatorname{clamp}\!\left(\lambda_{\text{tw}} - \bigl((\boldsymbol{\omega}_A - \boldsymbol{\omega}_B)\cdot\mathbf{n}\bigr)\,K_{\text{tw}}^{-1},\; -\mu \sum_k \lambda_{n,k} d_{\text{lever},k},\; +\mu \sum_k \lambda_{n,k} d_{\text{lever},k}\right)$$
4. **Fast ARM64 Math Helpers during Packing (`prepareAndPackBatch4Direct`):**
   - `fastRecipMask4(x, eps)`: 2-NR `vrecpeq_f32`/`vrecpsq_f32` (~23-bit IEEE-754 accuracy, masked to `0` on `<= 1e-12`, 3× faster than `fdiv`).
   - `fastSqrt4(x)`: 1-NR `vrsqrteq_f32`/`vrsqrtsq_f32` (~16-bit accuracy for twist lever arms, zero `fsqrt` stall).

### 3.8 Fast Box-Box 15-Axis SAT, 3-FMA Re-Projection & Two-Tier `WarmContactCache`

- **Fat-AABB Broadphase Caching (`kFatAabbMarginCm = 8.0f`):** Dynamic AABBs are padded by `0.25 cm` tight + `8.0 cm` fat margin. When zero bodies escape their fat AABBs, `syncBroadphase()` is skipped completely (`BpAction::Clean`). Partial escapes (`< bodyCount/8`) run incremental dirty-body queries (`BpAction::IncrementalDirty` parallel at `>= 64` dirty bodies, serial below); large escapes trigger `BpAction::FullRebuild`.
- **3-FMA Persistent Box-Face Re-Projection:** For box-box pairs with a cached `WarmManifoldEntry` (`isBoxFace == 1 && reuseAge < 16`), if squared center movement `< 0.0625 cm²` (`0.25 cm`) and `|dot(q, lastRot)| > 0.9999` (`~0.81°`), `generateContactPair` skips the 15-axis SAT & clipping completely — rotating `localNormalA` and `localACm/BCm` via 3 FMAs against `BodyBoxCache` axes and validating `depth >= -0.05 cm` and `lateralSq <= 0.0625 cm²`. On exact re-projection (`reuseAge > 0`), warm impulses transfer O(1) directly by index; otherwise warm points match within a `2 cm` (`4.0 cm²`) local persistence radius.
- **Fast Box-Box SAT (`boxBoxCollideFast`):** Bounding-sphere early reject → 3 face axes of A (lazy `R` rows) → 3 face axes of B → 9 edge-edge cross axes with zero `sqrtf` on both separating and non-winning penetrating axes → face preference hysteresis (`0.002 cm`) → 2D reference-face Sutherland-Hodgman clipping with interior bypass → greedy max-min distance reduction to `<= 4` points directly in reference frame.
- **General Convex Fallback:** Spheres, `DynamicCapsule`, `ConvexHull`, and `CompoundShape` route cleanly to `collision::gjkEpaCollide(...)`.
- **Combined Material Rules:**
  - Friction: `fA == fB ? fA : sqrt(fA * fB)` (geometric mean)
  - Restitution: `max(restitutionA, restitutionB)`
  - Normal bias: `max(baumgarteFactor / dt * max(0, (depthCm - penetrationSlopCm) * 0.01), (-vn > restitutionThresholdMps ? -restitution * vn : 0))`
- **Two-Tier `WarmContactCache`:**
  - **8 KiB L1D Bloom Filter:** `kBloomWords = 1024` (`65,536` bits), hashed via `(idA * 0x9e3779b97f4a7c15ULL) ^ (idB * 0x243f6a8885a308d3ULL)`. Rejects cache misses in L1 without touching the open-addressed hash table.
  - **Fast Path A (`updateInPlaceDynamicSlice`):** When contact topology matches previous frame (`canUpdateInPlace`), all 18 cores update `entries[i]` in-place in 64-entry chunks with **zero memset, zero barriers, zero hash-table writes**.
  - **Fast Path B (`rebuildDynamicSlice`):** Overlaps Worker 0's `memset(table + bloom)` with Workers 1..17 filling `entries[i]`, followed by a single-core plain non-atomic linear-probing insert on Worker 0.

### 3.9 Island Sleeping Lifecycle & `ParallelPhysicsWorld` API

```mermaid
stateDiagram-v2
    [*] --> Active : addBody() / setBodyDynamic()
    Active --> QuietAccumulating : All island bodies |v| <= sleepLin && |w| <= sleepAng
    QuietAccumulating --> Active : Any body exceeds threshold (sleepTicks = 0)
    QuietAccumulating --> Sleeping : Every body sleepTicks >= sleepTicksRequired (45)
    Sleeping --> Active : Contact with awake body / applyImpulse() / wakeBody() / setBodyDynamic()
    Active --> Kinematic : setBodyKinematic() (invMass=0, activeMask=0)
    Kinematic --> Active : setBodyDynamic(velMps, angVelRadS, overrideMassKg)
```

#### Key `ParallelPhysicsWorld` Public Methods

| Method | Signature / Returns | Notes |
| :--- | :--- | :--- |
| `reserve` | `void reserve(size_t maxBodiesHint)` | Pre-allocates SoA bodies, ID map, broadphase cache, hits, warm cache for zero-alloc `step()` |
| `optimizeBroadphase` | `uint32_t optimizeBroadphase(bool enableParallel = true, uint32_t maxThreads = 0, uint32_t parallelBodies = ParallelSolverConfig{}.parallelIntegrationBodies, SolverWorkers* stats = nullptr, uint32_t grain = ParallelSolverConfig{}.boundsChunk)` | Refreshes tight bounds and synchronizes the two `QBVH4` trees. Returns the largest Morton worker grant, or zero if no entries need rebuilding |
| `addBody` | `uint32_t addBody(const ConvexShape&, V3 posCm, V4 rot=identity, float densityKgM3=1000, bool staticBody=false, bool kinematicBody=false, float friction=0.6, float restitution=0.1, uint64_t explicitId=0, uint32_t layer=bodyGroup)` | Returns dense slot index; static bodies auto-receive `sceneryGroup` |
| `addCompoundBody` | `uint32_t addCompoundBody(const CompoundShape&, V3 posCm, V4 rot=identity, bool staticBody=false, bool kinematicBody=false, float friction=0.6, float restitution=0.1, uint64_t explicitId=0, uint32_t layer=bodyGroup)` | Computes parallel-axis inertia from `CompoundShape::computeMassProperties()` |
| `findBodySlot` | `uint32_t findBodySlot(uint64_t id) const` | O(1) lookup via `collision::IdSlotMap` |
| `setBodyCollisionGroup` | `void setBodyCollisionGroup(uint32_t slot, uint32_t groupId)` | Equal non-zero groups skip self-collision |
| `wakeBody` | `void wakeBody(uint32_t slot)` | Clears `asleep`, resets `sleepTicks`, sets `activeMask`, bumps `bodyTopologyVersion` |
| `setBodyDynamic` | `void setBodyDynamic(uint32_t slot, V3 velMps, V3 angVelRadS, float overrideMassKg = 0.f)` | Atomically converts kinematic body to dynamic with inherited velocity & optional rescaled mass/inertia |
| `setBodyKinematic` | `void setBodyKinematic(uint32_t slot, V3 posCm, V4 rot, V3 velMps={}, V3 angVelRadS={})` | Sets `invMass = 0`, `activeMask = 0`, updates pose & driven velocity |
| `applyImpulse` | `void applyImpulse(uint32_t slot, V3 impulseNs, V3 worldPointCm)` | Wakes body; applies `Δv = invM * J` and `Δω = I_world^-1 (r_m × J)` |
| `add*Joint` / accessor | `addHingeJoint` / `addConeTwistJoint` / `addSliderJoint` / `addSixDofJoint` + `hinge(idx)` / `coneTwist(idx)` / `slider(idx)` / `sixDof(idx)` | Appends joint and registers `JointRef` in `allJoints`; `collideConnected = false` auto-suppresses pair contact |
| `step` | `void step(float dt, V3 gravityMps2 = earth, const ParallelSolverConfig& cfg = {})` | Executes full 8-phase deterministic simulation step |
| `digest` | `uint64_t digest() const` | FNV-1a bitwise digest across all body poses, velocities, rotations, and sleep flags (canonicalizes `-0.0f`) |
| `storage` / `broadphaseTree` / `telemetry` / `contactEvents` | Accessors to `SoABodies`, `QBVH4`, `SolverTelemetry` (incl. `SolverPhaseTimingUs`), `std::span<const RigidContactEvent>` | `contactEvents()` populated when `cfg.emitContactEvents == true` and `totalNormalImpulse > 0` |

### 3.10 `ParallelSolverConfig` & `parallel_solver_config.json` Schema

Mirrored file: `Engine/Config/Physics/Rigid/parallel_solver_config.json` (`schema_version: 1`), defined in `Engine/Physics/Rigid/IslandRows.hpp` and parsed strictly by `ParallelSolverConfig::fromConfig(obj, filePath)`:

| JSON Key | C++ Field | Type | Default | Valid Range | Purpose |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `velocity_iterations` | `velocityIterations` | `uint32_t` | `10` | `[1, 128]` | PGS velocity solver sweeps per step |
| `large_island_body_threshold` | `largeIslandBodyThreshold` | `uint32_t` | `48` | `[2, 65536]` | Min island bodies to use `SpatialSubdomainSplitter` + NEON batches |
| `large_island_constraint_threshold` | `largeIslandConstraintThreshold` | `uint32_t` | `64` | `[2, 262144]` | Min island contacts+joints to promote to large-island solver |
| `max_worker_threads` | `maxWorkerThreads` | `uint32_t` | `0` | `[0, 256]` | `0` uses the engine budget. A positive value caps every phase, including a cold tree build. |
| `baumgarte_factor` | `baumgarteFactor` | `float` | `0.22` | `[0.0, 1.0]` | Position error stabilization fraction per step |
| `penetration_slop_cm` | `penetrationSlopCm` | `float` | `0.05` | `[0.0, 10.0]` | Allowed penetration allowance (cm) before Baumgarte activates |
| `restitution_threshold_mps` | `restitutionThresholdMps` | `float` | `0.5` | `[0.0, 100.0]` | Minimum closing speed (`m/s`) to trigger elastic bounce |
| `linear_damping` | `linearDamping` | `float` | `0.05` | `[0.0, 10.0]` | Linear velocity damping rate (`1/s`) |
| `angular_damping` | `angularDamping` | `float` | `0.05` | `[0.0, 10.0]` | Angular velocity damping rate (`1/s`) |
| `sleep_linear_threshold_mps` | `sleepLinearThresholdMps` | `float` | `0.04` | `[0.0, 10.0]` | Max linear speed (`m/s`) for island sleep accumulation |
| `sleep_angular_threshold_rad_s` | `sleepAngularThresholdRadS` | `float` | `0.06` | `[0.0, 10.0]` | Max angular speed (`rad/s`) for island sleep accumulation |
| `sleep_ticks_required` | `sleepTicksRequired` | `uint16_t` | `45` | `[1, 60000]` | Consecutive quiet ticks before entire island sleeps |
| `enable_warm_start` | `enableWarmStart` | `bool` | `true` | bool | Apply cached contact & joint impulses before iteration 0 |
| `enable_sleeping` | `enableSleeping` | `bool` | `true` | bool | Enable island deactivation & contact/impulse wake propagation |
| `enable_gyroscopic` | `enableGyroscopic` | `bool` | `true` | bool | Enable Catto implicit gyroscopic torque + momentum projection |
| `enable_parallel` | `enableParallel` | `bool` | `true` | bool | Enable parallel dispatch through `AllCoreTeam`. When disabled, the caller performs the solve and tree build. |
| `emit_contact_events` | `emitContactEvents` | `bool` | `true` | bool | Populate `contactEvents()` span with positive-impulse manifolds |
| `profile_phases` | `profilePhases` | `bool` | `false` | bool | Record microsecond timings into `SolverTelemetry::timingUs` |
| `parallel_collision_bodies` | `parallelCollisionBodies` | `uint32_t` | `128` | `>= 1` | Body count that enables the combined collision pass |
| `parallel_collision_pairs` | `parallelCollisionPairs` | `uint32_t` | `256` | `>= 1` | Cached pair count that also enables the collision pass |
| `parallel_refit_bodies` | `parallelRefitBodies` | `uint32_t` | `64` | `>= 1` | Minimum escaped bodies for parallel incremental pairing |
| `parallel_integration_bodies` | `parallelIntegrationBodies` | `uint32_t` | `256` | `>= 1` | Minimum bodies for parallel bounds and separate integration batches |
| `parallel_union_contacts` | `parallelUnionContacts` | `uint32_t` | `16384` | `>= 1` | Minimum contact links for parallel island union |
| `parallel_cache_contacts` | `parallelCacheContacts` | `uint32_t` | `256` | `>= 1` | Minimum active contacts for parallel warm cache work |
| `island_work_per_worker` | `islandWorkPerWorker` | `uint32_t` | `16` | `>= 1` | Work units per large island worker, with one unit per contact and four per joint |
| `island_full_team_contacts` | `islandFullTeamContacts` | `uint32_t` | `512` | `>= 1` | Minimum contacts that make the full configured team eligible for a large island |
| `bounds_chunk` | `boundsChunk` | `uint32_t` | `32` | `>= 1` | Bodies per chunk when refreshing bounds |
| `island_union_chunk` | `islandUnionChunk` | `uint32_t` | `512` | `>= 1` | Contact edges per chunk during island union |
| `position_iterations` | `positionIterations` | `uint32_t` | `4` | `[1, 128]` | Iterations for clients with a separate position projection. The velocity solver still uses `velocity_iterations`. |

Load the profile through `registry.loadEngine<ParallelSolverConfig>("Physics/Rigid/ParallelSolver")` and pass the result to `step`. The scheduling fields after `profile_phases` and `position_iterations` are optional in schema 1. Existing profiles use the defaults shown above. A project can provide a partial override in `Game/Overrides/Engine/Config/Physics/Rigid/parallel_solver_config.json`. For example, `{"max_worker_threads":2,"parallel_collision_bodies":256}` limits this solver to two workers and raises its body threshold. The independent pair threshold can still trigger a parallel pass. The shared job policy accounts for the active execution tier and the number of independent blocks in the solve. Setting a high limit preserves this automatic sizing. Select `all_cores` in the `Core/AllCoreRuntime` profile to exercise full width when the workload permits it.

When the set of bodies changes, `step` completes the bounds and Morton tree builds before taking the collision team's barrier. On ordinary steps, moving bodies refit existing leaves inside the collision pass. The tree also observes `Qbvh4Config::maxWorkerThreads`. Read `world.telemetry().workers` after a step to distinguish the actual grants for `bounds`, `morton`, `collision`, `islandUnion`, `integrationWaves`, `peakIsland` and `warmCache`. A zero means that stage did not issue the measured dispatch. One means the calling thread alone. A grant counts participants, including the caller, and does not measure CPU occupancy.

---

## 4. Articulated Constraint & Motor Library (`Joints.hpp`)

`Engine/Physics/Rigid/Joints.hpp` provides maximal-coordinate constraints for `ParallelPhysicsWorld` and standalone articulated assemblies. All joints accept `kWorldBodySlot` (`UINT32_MAX`) for either `bodyA` or `bodyB` to anchor directly to the immobile world frame via `makeWorldBodyState()`.

### 4.1 Exact 3×3 Square-Root-Free `Block3x3LDLT` Solver & `joint_math`

Solving a 3-DOF ball anchor or 3-DOF orientation lock as three sequential scalar Gauss-Seidel rows introduces axis-coupling lag and springiness under high inertia ratios. `Joints.hpp` instead solves coupled 3×3 symmetric positive-definite Delassus matrices $\mathbf{K}\Delta\boldsymbol{\lambda} = \mathbf{b}$ simultaneously using a **square-root-free exact $\mathbf{L}\mathbf{D}\mathbf{L}^T$ factorization (`Block3x3LDLT`)**:

$$\mathbf{K}_{\text{point}} = (m_A^{-1} + m_B^{-1} + \gamma)\mathbf{I}_3 - [\mathbf{r}_A]_\times \mathbf{I}_A^{-1} [\mathbf{r}_A]_\times - [\mathbf{r}_B]_\times \mathbf{I}_B^{-1} [\mathbf{r}_B]_\times$$
$$\mathbf{K}_{\text{ang}} = \mathbf{I}_A^{-1} + \mathbf{I}_B^{-1} + \gamma\mathbf{I}_3$$

`Block3x3LDLT::factorize(K)` checks every pivot $d_0, d_1, d_2 > \epsilon$ (`1e-12f`) without a single `sqrtf`, pre-inverting $d_i^{-1}$ during `prepare()` so each velocity iteration solves $\mathbf{L}\mathbf{y}=\mathbf{b}$, $\mathbf{D}\mathbf{z}=\mathbf{y}$, $\mathbf{L}^T\mathbf{x}=\mathbf{z}$ in 9 multiplies and 6 subtracts.

**Core `joint_math` Primitives:**
- `skew(r)`: Returns $[\mathbf{r}]_\times$ such that $[\mathbf{r}]_\times \mathbf{v} = \mathbf{r} \times \mathbf{v}$.
- `pointEffectiveInvMass(a, b, raM, rbM, cfm)` & `angularEffectiveInvMass(a, b, cfm)`: Builds exact 3×3 coupled Delassus matrices.
- `linearScalarInvMass(a, b, raM, rbM, axis)` & `angularScalarInvMass(a, b, axis)`: Scalar effective inverse mass along a single unit axis.
- `applyPointImpulse(a, b, raM, rbM, pNs)`: Applies $+p$ to body A and $-p$ to body B (with torques $\mathbf{r}_A \times \mathbf{p}$ and $-\mathbf{r}_B \times \mathbf{p}$).
- `applyAngularImpulseBA(a, b, angImpulseNms)`: Applies $-\boldsymbol{\tau}$ to A and $+\boldsymbol{\tau}$ to B, matching Jacobian $J\mathbf{v} = \hat{\mathbf{u}}\cdot(\boldsymbol{\omega}_B - \boldsymbol{\omega}_A)$.
- `rotationErrorWorld(qA, qB)`: Computes exact $SO(3)$ logarithm $\theta\hat{\mathbf{u}}$ rotating $q_A \to q_B$ in world space (shortest-arc flipped when $q_\Delta.w < 0$, linear approximation $2\mathbf{q}_{\Delta,xyz}$ when $\sin(\theta/2) < 10^{-6}$).
- `decomposeSwingTwistX(qRel, outSwing, outTwist)`: Exact quaternion decomposition $q_{\text{rel}} = q_{\text{swing}} \cdot q_{\text{twist}}$ about local X axis $(1, 0, 0)$.

### 4.2 Unconditionally A-Stable Implicit PD Motors & ERP/CFM/XPBD Compliance

#### Unified Compliance Regularization ($\gamma$)
Every joint unifies ODE-style CFM (`cfm`) and Macklin XPBD inverse stiffness (`compliance`, in $\text{m/N}$ or $\text{rad/(N}\cdot\text{m)}$) into a single diagonal regularization term during `prepare()`:
$$\gamma = \text{cfm} + \frac{\text{compliance}}{\Delta t^2}$$
The constraint row velocity equation solved iteratively is:
$$\Delta\lambda = -K_{\text{eff}} \bigl(J\mathbf{v} + b_{\text{bias}} + \gamma \lambda_{\text{accum}}\bigr), \qquad b_{\text{bias}} = \frac{\text{erp}}{\Delta t} C(\mathbf{q})$$

#### Unconditionally A-Stable `PreparedMotorRow` (`MotorConfig`)
`MotorConfig` supports `MotorMode::{Off, Velocity, Position}` with fields `targetPosition` (`rad` or `m`), `targetVelocity` (`rad/s` or `m/s`), `stiffness` ($k_p$: $\text{N}\cdot\text{m/rad}$ or $\text{N/m}$), `damping` ($k_d$: $\text{N}\cdot\text{m}\cdot\text{s/rad}$ or $\text{N}\cdot\text{s/m}$), and `maxForceOrTorque` ($\text{N}\cdot\text{m}$ or $\text{N}$).

- **`MotorMode::Velocity`:** $\gamma = 0$, $b = -v_{\text{target}}$, $m_{\text{eff}} = K^{-1}$, clamped to $\pm F_{\max}\Delta t$.
- **`MotorMode::Position` (Implicit Euler PD Soft Constraint):**
  $$\frac{\lambda}{\Delta t} + (k_d + \Delta t\,k_p)v = k_p(q_{\text{target}} - q_{\text{cur}}) + k_d v_{\text{target}}$$
  Rearranged into soft-constraint form with $e_q = q_{\text{cur}} - q_{\text{target}}$ and $D = \max(10^{-6},\; k_d + \Delta t\,k_p)$:
  $$\gamma = \frac{1}{\Delta t\,D}, \qquad b = \frac{k_p\,e_q - k_d\,v_{\text{target}}}{D}, \qquad m_{\text{eff}} = \frac{1}{K + \gamma}, \qquad \lambda_{\max} = F_{\max}\Delta t$$
  Because $\gamma > 0$ folds both stiffness and damping implicitly into the effective mass denominator, arbitrarily high $k_p$ (e.g., `1e5 N·m/rad`) never explodes at 60 Hz!

### 4.3 `HingeJoint` — 5-DOF Lock, Angular Limits & PD Motor

Constrains two bodies to rotate around a single shared axis (`localAxisA`, `localAxisB`, default `{0, 0, 1}`), measuring signed angle `currentAngleRad` via `atan2(dot(a1, refA × refB), dot(refA, refB))` from projected reference vectors `localRefA`/`localRefB` (default `{1, 0, 0}`).

- **Solve Order in `solveVelocity`:**
  1. **1-DOF Angular Motor** (`motorRow`, solved *before* hard limits so hard stops always overpower motors).
  2. **1-DOF Angular Limit** (`[minAngleRad, maxAngleRad]`, one-sided impulse clamp: `>= 0` on low limit, `<= 0` on high limit).
  3. **2-DOF Axis Alignment Lock** along orthonormal axes `alignAxis[0..1] ⊥ a1`, error `tiltErr = a1 × b1`.
  4. **3-DOF Ball Anchor Lock** via exact `Block3x3LDLT anchorSolver` (`pA - pB = 0`).
- **Breakable Thresholds (`checkBreak(dt)`):** Sets `broken = true` when `breakImpulseNs > 0 && |anchorImpulseNs| > breakImpulseNs`, OR when `breakTorqueNms > 0 && hypot(alignImpulse[0], alignImpulse[1]) + |limitImpulse| > breakTorqueNms * dt`.

### 4.4 `ConeTwistJoint` — 3-DOF Ball, Elliptical Swing Cone, Twist & Spherical Motor

The primary joint for powered characters, articulated limbs, and universal-joint turrets. Local joint frames `localFrameA`/`localFrameB` define **local X as the twist axis** and **local Y/Z as the elliptical swing axes**.

- **Elliptical Swing Cone Limit:** Decomposes $q_{\text{rel}} = q_A^{-1} q_B$ via `decomposeSwingTwistX`. Extracts `currentTwistRad` and swing angle components `(currentSwingYRad, currentSwingZRad)`. Tests:
  $$E = \sqrt{\left(\frac{s_y}{\text{lim}_Y}\right)^2 + \left(\frac{s_z}{\text{lim}_Z}\right)^2} > 1$$
  When violated, projects onto the ellipse boundary and applies a one-sided restoring angular constraint along the exact outward ellipse gradient $\nabla E = (0,\; s_y/\text{lim}_Y^2,\; s_z/\text{lim}_Z^2)$ rotated into world space by $q_A$.
- **Twist Limit:** Constrains `currentTwistRad` inside `[twistMinRad, twistMaxRad]` along world twist axis $q_B \cdot (1,0,0)$.
- **3-Axis Spherical PD Motor:** When `enableMotor && maxMotorTorqueNm > 0`, computes world-space log error `rotationErrorWorld(qA * targetRelRot, qB)` and solves 3 implicit `PreparedMotorRow`s along `qA`'s world X/Y/Z axes with shared `motorStiffness`, `motorDamping`, and `maxMotorTorqueNm`.
- **Break Condition:** Breaks if `|anchorImpulseNs| > breakImpulseNs` or `|swingImpulse| + |twistImpulse| > breakTorqueNms * dt`.

### 4.5 `SliderJoint` — 5-DOF Lock, Prismatic Rail Limits & Linear Motor

Constrains body B to translate along `localAxisA` (default `{1, 0, 0}`) relative to body A with all 3 rotational DOFs locked:

- **Solve Order in `solveVelocity`:**
  1. **1-DOF Linear Motor** along `slideAxis` (measuring `currentDistM = dot(slideAxis, pB - pA)` in metres).
  2. **1-DOF Linear Limits** (`[minDistM, maxDistM]`, default `[-1.f, 1.f]`).
  3. **2-DOF Perpendicular Linear Lock** along `perpAxis[0..1] ⊥ slideAxis`.
  4. **3-DOF Orientation Lock** via exact `Block3x3LDLT rotSolver` with bias `(erp/dt) * rotationErrorWorld(qA, qB)`.
- **Sign Convention Note:** Because `dBA = pB - pA`, linear impulses act on B as `+P` and A as `-P`; `SliderJoint` passes `-P` to `joint_math::applyPointImpulse(a, b, raM, rbM, -P)`.
- **Break Condition:** Breaks if `hypot(perpImpulse[0], perpImpulse[1]) + |limitImpulse| > breakImpulseNs` or `|rotImpulseNms| > breakTorqueNms * dt`.

### 4.6 `SixDofJoint` — Per-Axis Configurable DOFs, Fast LDLT Promotion & Distance/Spring Authoring

Configures each of 3 linear (`linear[0..2]`) and 3 angular (`angular[0..2]`) axes independently via `SixDofAxisConfig{ AxisMode mode; float minVal; float maxVal; MotorConfig motor; }`:

| `AxisMode` | Behavior |
| :--- | :--- |
| `Locked` | Bilateral zero-error constraint (`limitState = 2`); when all 3 linear OR all 3 angular axes are `Locked`, automatically promotes to `Block3x3LDLT` (`allLinLocked` / `allAngLocked`) for exact coupled solving! |
| `Limited` | Unilateral stop enforcing `val ∈ [minVal, maxVal]` (`m` for linear, `rad` for angular) |
| `Motorized` | Runs implicit PD `PreparedMotorRow` **and** simultaneously enforces `[minVal, maxVal]` stops whenever `minVal < maxVal`! |
| `Free` | Unconstrained axis (`impulse = 0`) |

#### Authoring Distance Constraints, Cables & Suspension Springs
`Joints.hpp` intentionally avoids a separate `DistanceJoint` class; every distance, suspension, and spring-damper topology is authored cleanly with existing primitives:
- **Prismatic Suspension Strut / Hydraulic Piston (1D Spring-Damper):** Use `SliderJoint` (or `SixDofJoint` with 2 linear axes `Locked`, 1 linear axis `Motorized` + `minVal < maxVal`, 3 angular axes `Locked`) with `MotorConfig{MotorMode::Position, restLengthM, 0.f, springK_Nm, dampC_Nsm, maxForceN}`.
- **6-DOF Compliant Mount / Weld / Breakable Glue:** Use `SixDofJoint` with all 6 axes `Locked`, setting `compliance > 0` (`1 / stiffness`) and `breakImpulseNs` / `breakTorqueNms` to control structural yield.
- **Tether / Distance Rod / Pendulum Anchor:** Lock the 3 linear axes at the pivot via `SixDofJoint` (`linear[0..2] = Locked`, `angular[0..2] = Free`) with `localAnchorBCm = {0, 0, +rodLengthCm}` — giving exact 3×3 `Block3x3LDLT` rod rigidity with zero drift; for a stretchable spring-tether along a known axis, use `SixDofJoint` `linear[axis] = Motorized` with `MotorMode::Position`, `targetPosition = restDistM`, and optional hard upper limit `maxVal = maxStretchM`.

### 4.7 `JointsConfig` & `joints_config.json` Schema

Mirrored file: `Engine/Config/Physics/Rigid/joints_config.json` (`schema_version: 1`), parsed by `JointsConfig::fromConfig(obj, filePath)`:

| JSON Key | C++ Field (`JointsConfig`) | Type | Default | Valid Range | Header vs Config Audit Note |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `default_erp` | `defaultErp` | `float` | `0.2` | `[0.0, 1.0]` | Matches `erp = 0.2f` in all 4 joint structs |
| `default_cfm` | `defaultCfm` | `float` | `0.0` | `[0.0, 1.0]` | Matches `cfm = 0.f` in all 4 joint structs |
| `default_compliance` | `defaultCompliance` | `float` | `0.0` | `[0.0, 1.0]` | Matches `compliance = 0.f` in all 4 joint structs |
| `default_motor_stiffness` | `defaultMotorStiffness` | `float` | `180.0` | `[0.0, 1e7]` | **Discrepancy:** `MotorConfig::stiffness` & `ConeTwistJoint::motorStiffness` default to `0.f`; callers must apply from `JointsConfig` |
| `default_motor_damping` | `defaultMotorDamping` | `float` | `24.0` | `[0.0, 1e6]` | **Discrepancy:** `MotorConfig::damping` & `ConeTwistJoint::motorDamping` default to `0.f`; callers must apply from `JointsConfig` |
| `default_max_torque_nm` | `defaultMaxTorqueNm` | `float` | `85.0` | `[0.0, 1e7]` | **Discrepancy:** `MotorConfig::maxForceOrTorque` & `ConeTwistJoint::maxMotorTorqueNm` default to `0.f`; callers must apply from `JointsConfig` |
| `default_swing_limit_rad` | `defaultSwingLimitRad` | `float` | `0.8` | `[0.0, pi]` | **Discrepancy:** `ConeTwistJoint::swingLimitYRad` & `swingLimitZRad` default to `0.7f`, not `0.8f`! |
| `default_twist_limit_rad` | `defaultTwistLimitRad` | `float` | `0.5` | `[0.0, pi]` | Matches `ConeTwistJoint::twistMinRad = -0.5f`, `twistMaxRad = +0.5f` |
| `ldlt_pivot_epsilon` | `ldltPivotEpsilon` | `float` | `1e-12` | `[1e-15, 1e-4]` | Wired into `Block3x3LDLT::factorize(..., pivotEpsilon)` via `applyConfig(const JointsConfig&)` across `HingeJoint`/`ConeTwistJoint`/`SliderJoint`/`SixDofJoint` |

---

## 5. Frontier O(N) Featherstone Articulations (`FeatherstoneArticulation.hpp`)

`Engine/Physics/Rigid/Frontier/FeatherstoneArticulation.hpp` implements Roy Featherstone's exact $O(N)$ **Articulated Body Algorithm (ABA)** for forward dynamics and **Recursive Newton-Euler Algorithm (RNEA)** for inverse dynamics in `namespace engine::physics::rigid::frontier`. Unlike maximal-coordinate iterative PGS solvers (which stretch or explode when mass ratios exceed ~10:1), Featherstone's reduced-coordinate formulation represents an entire kinematic tree strictly in minimal generalized coordinates $\mathbf{q}$, guaranteeing **exact `0.000000 m` joint separation** even across `>= 1,000:1` mass-ratio chains, cranes, counterweighted booms, and robotic manipulators.

> **Units:** `FeatherstoneArticulationWorld` operates **purely in SI metres, kilograms, seconds, radians, Newtons, and N·m**. All internal ABA/RNEA math and coordinate integration run in **IEEE-754 FP64 (`double`)** to maintain energy conservation and numerical conditioning across extreme mass ratios.

### 5.1 6D Plücker Spatial Vector Algebra & `SmallCholesky<N>`

| Type | Layout / Precision | Operations |
| :--- | :--- | :--- |
| **`Vec3d`** | `double x, y, z` | `dot`, `cross`, `normSq`, `norm`, `safeNormalize` (fallback `{0,0,1}` below `1e-24`) |
| **`Mat3d`** | `double m[3][3]` (row-major) | `identity`, `skew(v)`, `fromSymmetric6(s[6])`, `transpose`, `mul`, `mulTranspose`, `+`, `-`, `*` |
| **`Quatd`** | `double x, y, z, w` | `normalized`, `conjugate`, `*`, `rotate`, `rotateInv`, `toMat3` ($R_{\text{parent}\leftarrow\text{child}}$), `fromAxisAngle`, `fromRotationVector` ($\exp$), `toRotationVector` ($\log$, shortest arc), `fromMat3` (Shepperd branchless-sign extraction) |
| **`SpatialVec6`** | `alignas(16) { Vec3d top; Vec3d bot; }` | Plücker 6D motion $[\boldsymbol{\omega}; \mathbf{v}]$ or force $[\boldsymbol{\tau}; \mathbf{f}]$; **`spatialDot`** uses **ARM64 FP64 NEON** (`vmulq_f64` + 2× `vfmaq_f64` + `vaddvq_f64`); `spatialCrossMotion` ($\mathbf{v}\times \mathbf{m} = [\boldsymbol{\omega}\times \mathbf{m}_\omega;\; \mathbf{v}\times\mathbf{m}_\omega + \boldsymbol{\omega}\times\mathbf{m}_v]$); `spatialCrossForce` ($\mathbf{v}\times^* \mathbf{f} = [\boldsymbol{\omega}\times\boldsymbol{\tau} + \mathbf{v}\times\mathbf{F};\; \boldsymbol{\omega}\times\mathbf{F}]$) |
| **`SpatialTransform`** | `{ Mat3d E; Vec3d r; }` (`plux(E, r)`) | Maps frame $A \to B$ where $E = R_{B\leftarrow A}$ and $\mathbf{r}$ is origin $A \to B$ in frame $A$. Provides `applyMotion`, `applyMotionInv`, `applyForce` ($X^*$), `applyForceInv` ($X^T$), `compose` ($X_{C\leftarrow B} X_{B\leftarrow A}$), `inverse` |
| **`SpatialMat6`** | `{ Mat3d tl, tr, br; }` | Symmetric 6×6 block matrix $\begin{bmatrix} tl & tr \\ tr^T & br \end{bmatrix}$. `fromRigidBody(m, c, I_c)` sets $tl = I_c - m[\mathbf{c}]_\times^2$, $tr = m[\mathbf{c}]_\times$, $br = m\mathbf{I}_3$. Provides `mul`, `transformToParent(X)` ($X^T I X$), `subRank1(u, s)` ($I \leftarrow I - s\,\mathbf{u}\mathbf{u}^T$), `entry(r, c)` |
| **`SmallCholesky<N>`** | `double L[N][N]; bool valid;` | Exact $N\times N$ ($N \in \{3, 6\}$) SPD Cholesky $\mathbf{L}\mathbf{L}^T$ factorization & solve guarding every diagonal pivot `sum > choleskyEpsilon` (`1e-12`) |

### 5.2 Exact 3-Pass O(N) Articulated Body Algorithm (ABA)

```mermaid
flowchart LR
    P1["Pass 1: Root -> Leaves (i = 0..N-1)
    X_up = X_J(q_i) * X_T
    X_world = X_up * X_world[p]
    v_i = X_up * v_p + S_i * qd_i
    c_i = v_i x (S_i * qd_i)
    I_A = I_rigid, p_A = v_i x* (I_rigid * v_i) - f_ext"] --> P2["Pass 2: Leaves -> Root (i = N-1..0)
    U_i = I_A * S_i
    D_i = S_i^T U_i + armature + h*kd + h^2*kp (implicit PD!)
    u_i = tau_eff - S_i^T p_A
    Propagate I_a = I_A - U D^-1 U^T and p_a to parent p"]
    P2 --> P3["Pass 3: Root -> Leaves (i = 0..N-1)
    a'_i = X_up * a_p + c_i (a_base = [0; 0,0,-g_z])
    qdd_i = D_i^-1 (u_i - U_i^T a'_i)
    a_i = a'_i + S_i * qdd_i"]
```

#### Supported Joint Types (`ArticulationJointType`)

| Joint Type | `dofCount` | `coordCount` | Subspace Matrix $S_i$ | Solver Linear Algebra |
| :--- | :--- | :--- | :--- | :--- |
| `Fixed` (`0`) | `0` | `0` | $\emptyset$ | Directly folds $X^T I_A X$ and $X^T(p_A + I_A c)$ into parent |
| `Revolute` (`1`) | `1` | `1` (`q` rad) | $[\hat{\mathbf{a}}; \mathbf{0}]$ | Scalar $D^{-1} = 1 / (\mathbf{S}^T\mathbf{U} + \text{diag})$; rank-1 `subRank1(U, invD)` |
| `Prismatic` (`2`) | `1` | `1` (`q` m) | $[\mathbf{0}; \hat{\mathbf{a}}]$ | Scalar $D^{-1} = 1 / (\mathbf{S}^T\mathbf{U} + \text{diag})$; rank-1 `subRank1(U, invD)` |
| `Spherical` (`3`) | `3` | `4` (`Quatd`) | $[\mathbf{I}_3; \mathbf{0}_3]$ | 3×3 `SmallCholesky<3>` on $tl + \text{diag}\cdot \mathbf{I}_3$; 3-column Schur complement |
| `FloatingBase` (`4`) | `6` | `7` (`posM + Quatd`) | $\mathbf{I}_6$ (must be root `parentLocalIndex == -1`) | 6×6 `SmallCholesky<6>` on full $I_A + \text{armature}\cdot \mathbf{I}_6$ |

#### Unconditionally A-Stable Implicit PD Drives inside Pass 2
Rather than injecting explicit PD torques that destabilize stiff motors, `evalAbaCore` injects the motor's analytical velocity/position Jacobian directly into the articulated inertia matrix diagonal $D_i$:

- **1-DOF (`Revolute` / `Prismatic`):**
  $$\tau_{\text{raw}} = k_p\bigl(q_{\text{target}} - q - h_{\text{pd}}\dot{q}\bigr) + k_d(\dot{q}_{\text{target}} - \dot{q}), \qquad s = \min\!\left(1,\; \frac{\tau_{\max}}{|\tau_{\text{raw}}|}\right)$$
  $$\tau_{\text{eff}} \mathrel{+}= \operatorname{clamp}(\tau_{\text{raw}}, -\tau_{\max}, +\tau_{\max}), \qquad D_{\text{diag}} \mathrel{+}= \text{armature} + h_{\text{pd}} c_{\text{global}} + s(h_{\text{pd}} k_d + h_{\text{pd}}^2 k_p)$$
- **3-DOF (`Spherical`):** Computes child-frame geodesic rotation error $\mathbf{e} = \log(q_{\text{cur}}^{-1} q_{\text{target}})$ via `toRotationVector()`, radial torque clamp $s = \min(1, \tau_{\max}/\|\boldsymbol{\tau}_{\text{raw}}\|)$, and adds $s(h_{\text{pd}} k_d + h_{\text{pd}}^2 k_p)$ to all 3 diagonal entries of `Dmat[3][3]`.
- Note: `FloatingBase` applies `armature` to its 6×6 diagonal, and intentionally does **not** apply global `jointDamping` (free-flying bodies have zero artificial joint drag).

### 5.3 Exact O(N) Recursive Newton-Euler Inverse Dynamics (RNEA)

`computeRnea(artIdx, qIn, qdIn, qddTarget, tauOut)` solves the exact inverse problem: given state $(\mathbf{q}, \dot{\mathbf{q}})$ and desired accelerations $\ddot{\mathbf{q}}^*$, returns generalized torques $\boldsymbol{\tau}$ such that `computeAba(artIdx, q, qd, tau)` reproduces $\ddot{\mathbf{q}}^*$ to FP64 machine precision:

1. **Pass 1 (Forward Kinematics & Net Body Wrenches):** Propagates $\mathbf{v}_i$ and $\mathbf{a}_i = X_{\text{up}}\mathbf{a}_p + S_i\ddot{q}_i^* + \mathbf{v}_i \times (S_i\dot{q}_i)$ from gravity base $\mathbf{a}_{\text{base}} = [\mathbf{0}; 0, 0, -g_z]$, then computes net rigid wrench $\mathbf{f}_i = I_i \mathbf{a}_i + \mathbf{v}_i \times^* (I_i \mathbf{v}_i) - \mathbf{f}_{\text{ext},i}$.
2. **Pass 2 (Backward Wrench Accumulation & Subspace Projection):** Projects $\tau_i = S_i^T \mathbf{f}_i + \text{armature}\cdot \ddot{q}_i^* + c_{\text{damp}}\cdot \dot{q}_i$ (with $c_{\text{damp}} = 0$ for `FloatingBase`) and accumulates $\mathbf{f}_p \mathrel{+}= X_{\text{up}}^T \mathbf{f}_i$.

Use RNEA for **exact gravity compensation** (pass `qddTarget = {0...}`), **computed-torque feedforward robotics**, and **inverse-dynamics foot/weapon force verification**.

### 5.4 CFL-Adaptive Configuration-Manifold Integrators (`Euler` / `RK2` / `RK4`)

`stepSingleArticulation` subdivides `dt` into `baseSubsteps = max(1, cfg_.substepsPerFrame)` (`baseH = dt / baseSubsteps`), with automatic CFL-adaptive step halving down to `minH = dt / max(256, maxAdaptiveSubsteps)` during extreme high-tension whip transients (e.g., 1,000:1 chain snap) and automatic doubling back up to `baseH` once smooth:

| Integrator (`ArticulationIntegrator`) | JSON Name | ABA Evals / Substep | Automatic Halving Guard (`h -> 0.5*h`) | Recovery Guard (`curH -> 2*curH`) |
| :--- | :--- | :--- | :--- | :--- |
| `SemiImplicitEuler` (`0`) | `"semi_implicit_euler"` | 1 | Non-finite `qdd1`, `maxDv > 8.0`, or `maxDq > 0.35` | `maxDv < 2.0 && maxDq < 0.08` |
| `Rk2Midpoint` (`1`) | `"rk2"` | 2 | Non-finite `qdd2`, `errVel = max|h*(qdd2-qdd1)| > 0.25`, or `maxDq > 0.30` | `errVel < 0.04 && maxDq < 0.08` |
| `Rk4` (`2`, **default**) | `"rk4"` | 4 | Non-finite `qdd1..4`, `stageDefect = max(h*max(|d12|,|d23|,|d34|)) > 0.5`, or `maxDq > 0.25` | `stageDefect < 0.08 && maxDq < 0.06` |

- **Manifold Coordinate Update (`integrateCoordsManifold`):**
  - 1-DOF: $q_{\text{out}} = q_{\text{in}} + h \dot{q}$.
  - `Spherical`: $q_{\text{out}} = \operatorname{normalize}\bigl(q_0 \cdot \exp(h \boldsymbol{\omega})\bigr)$.
  - `FloatingBase`: rotates body-frame linear velocity $\mathbf{v}_{\text{world}} = q_0 \cdot \mathbf{v}_{\text{body}}$, advances $\mathbf{p}_{\text{out}} = \mathbf{p}_{\text{in}} + h\mathbf{v}_{\text{world}}$ and $q_{\text{out}} = \operatorname{normalize}(q_0 \cdot \exp(h\boldsymbol{\omega}_{\text{body}}))$.
- **Hard Joint Limit Projection (`enforceJointLimits`):** Runs at the end of every accepted substep. Clamps 1-DOF $q \in [q_{\min}, q_{\max}]$ reflecting inward velocity by `-limitRestitution * qd`. For `Spherical` joints, clamps total rotation vector angle $\|\mathbf{rv}\| \le \max(10^{-4}, q_{\max})$ and reflects outward angular velocity component $\boldsymbol{\omega} \leftarrow \boldsymbol{\omega} - (1 + e)(\boldsymbol{\omega}\cdot\hat{\mathbf{d}})\hat{\mathbf{d}}$.

### 5.5 `< 256 B/link` Persistent SoA Memory Layout & Instantaneous Impulse Injection

`FeatherstoneArticulationWorld` packs all articulations into contiguous flat SoA streams — **`228 B/link` for a 1-DOF link** vs `> 4,096 B/link` in UE 5.9 Chaos (**~18× smaller footprint**), while keeping per-worker `alignas(128) AbaWorkspace` buffers completely outside the persistent link storage:

```text
+======================================================================================+
| FeatherstoneArticulationWorld Persistent SoA Footprint (1-DOF Link = 228 B/link!)    |
+--------------------------------------------------------------------------------------+
| Stream                 | Struct / Type      | Static Size | Contents                 |
+------------------------+--------------------+-------------+--------------------------+
| topo_[i]               | LinkTopoRecord     |  16 B       | parent, coordOff, dofOff,|
|                        | (static_assert 16) |             | flags, jointType, dofCnt |
+------------------------+--------------------+-------------+--------------------------+
| geom_[i]               | LinkJointGeom      |  40 B       | parentToJoint pos (12B), |
|                        | (static_assert 40) |             | rot quat (16B), axis(12B)|
+------------------------+--------------------+-------------+--------------------------+
| inertia_[i]            | LinkInertiaRecord  |  40 B       | massKg (4B), com (12B),  |
|                        | (static_assert 40) |             | iSym[6] (24B)            |
+------------------------+--------------------+-------------+--------------------------+
| drive_[i]              | LinkDriveRecord    |  32 B       | qMin, qMax, kp, kd,      |
|                        | (static_assert 32) |             | maxT, tgtQ, tgtQd, armat.|
+------------------------+--------------------+-------------+--------------------------+
| worldState_[i]         | LinkWorldState     |  52 B       | pos(12B), rot(16B),      |
|                        | (static_assert 52) |             | linVel(12B), angVel(12B) |
+------------------------+--------------------+-------------+--------------------------+
| extWrench_[i]          | LinkExtWrench      |  24 B       | world fx,fy,fz,tx,ty,tz  |
|                        | (static_assert 24) |             | (cleared after step!)    |
+------------------------+--------------------+-------------+--------------------------+
| Per-Link Sum = 204 B + DOF Arrays (q_: 8B + qd_: 8B + qdd_: 4B + tau_: 4B = 24 B)   |
| TOTAL = 228 B / 1-DOF link (< 256 B target vs > 4,096 B UE 5.9 Chaos!)              |
+======================================================================================+
```

```mermaid
xychart-beta
    title "Articulated Link Persistent Memory Footprint (Bytes / Link, lower is better)"
    x-axis ["OrraMetal Featherstone (1-DOF)", "UE 5.9 Chaos Articulation Link"]
    y-axis "Bytes per Link" 0 --> 4500
    bar [228, 4096]
```

#### Exact $O(N)$ Instantaneous Impulse Propagation (`applyWorldImpulseAtPoint`)
When a bullet, sword blow, or rigid contact hits link `localLink` at `worldPointM` with linear impulse `impulseNs`:
1. Computes world angular impulse $\boldsymbol{\tau}_{\text{imp}} = (\mathbf{p}_{\text{world}} - \mathbf{p}_{\text{link}}) \times \mathbf{J}_{\text{world}}$, rotates both into link frame via `ws.xWorld[localLink].E`.
2. Calls `evalAbaCore(..., includeGravityAndBias = false, overrideExtLinkForce = ws.extImp.data(), ...)` — setting gravity, Coriolis, and motors to zero so ABA evaluates the **exact inverse mass matrix projection** $\Delta\dot{\mathbf{q}} = \mathbf{M}(\mathbf{q})^{-1}\mathbf{J}_{\text{link}}^T \mathbf{W}_{\text{imp}}$ in $O(N)$!
3. Adds $\Delta\dot{\mathbf{q}}$ directly into `qd_` and refreshes `worldState_` immediately.

### 5.6 `FeatherstoneArticulationWorld` API & `featherstone_articulation_config.json` Schema

#### Key Public API
- `addArticulation(std::span<const ArticulationLinkDesc> links) -> uint32_t`: Validates `1 <= links.size() <= maxLinksPerArticulation`, strict topological order (`parentLocalIndex < index`), and root-only `FloatingBase`. Immediately sizes worker workspaces and caches initial `worldState_`.
- `step(double dt)`: Steps all articulations across `AllCoreTeam::parallelForRangesDynamic(nArts, 8u, ...)` using per-worker 128 B-aligned `AbaWorkspace` (`1T == 18T` bitwise identical, zero allocs).
- `coords(artIdx)` / `velocities(artIdx)` / `accelerations(artIdx)` / `jointTorques(artIdx)` / `linkWorldState(artIdx, localLink)`: Zero-copy spans & world kinematics cache.
- `setJointMotorTarget(artIdx, localLink, targetQ, targetQd = 0.f)`: Updates 1-DOF motor setpoint.
- `addWorldForceAtPoint(artIdx, localLink, forceN, worldPointM)`: Accumulates external spatial wrench for the next `step()` (auto-cleared at end of step).
- `applyWorldImpulseAtPoint(artIdx, localLink, impulseNs, worldPointM)`: Instantaneous $O(N)$ velocity jump across entire tree.
- `computeAba(...)` & `computeRnea(...)`: Pure forward/inverse dynamics queries.
- Diagnostics: `computeMechanicalEnergyJ(artIdx)`, `measureMaxJointSeparationM(artIdx)` (verifies `0.000000 m`), `computeStateHash64()`, `activeMemoryBytes()`, `allocatedMemoryBytes()`, `bytesPerLink()`.

#### Mirrored Config (`Engine/Config/Physics/Rigid/Frontier/featherstone_articulation_config.json`)
Loaded via `FeatherstoneArticulationConfig::loadDefaultConfig(registry)` (`schema_version: 1`, path `"Physics/Rigid/Frontier/FeatherstoneArticulation"`):

| JSON Key | C++ Field | Type | Default | Valid Range | Purpose |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `substeps_per_frame` | `substepsPerFrame` | `uint32_t` | `4` | `[1, 4096]` | Base substeps per `step(dt)` call |
| `integrator` | `integrator` | `ArticulationIntegrator` | `"rk4"` (`Rk4`) | `"semi_implicit_euler"`, `"rk2"`, `"rk4"` | Configuration-manifold integrator |
| `gravity_mps2` | `gravityMps2` | `float` | `-9.80665` | `[-1000, 1000]` | Signed Z gravitational acceleration (`m/s²`) |
| `default_armature` | `defaultArmature` | `float` | `0.0` | `[0, 1e6]` | Global reflected rotor inertia added to every joint diagonal $D_i$ |
| `joint_damping` | `jointDamping` | `float` | `0.0` | `[0, 1e6]` | Implicit viscous joint damping (excluded on `FloatingBase`) |
| `limit_restitution` | `limitRestitution` | `float` | `0.0` | `[0, 1]` | Bounce coefficient when hitting `qMin`/`qMax` or spherical cone limit |
| `cholesky_epsilon` | `choleskyEpsilon` | `double` | `1e-12` | `[1e-15, 1e-2]` | Minimum SPD pivot threshold for `SmallCholesky<3/6>` & scalar `invD` |
| `max_links_per_articulation` | `maxLinksPerArticulation` | `uint32_t` | `64` | `[1, 65536]` | Upper bound enforced in `addArticulation()` |
| `max_adaptive_substeps` | `maxAdaptiveSubsteps` | `uint32_t` | `512` | `[1, 65536]` | Max CFL-subdivided iterations per `step(dt)` |
| `max_worker_threads` | `maxWorkerThreads` | `uint32_t` | `0` | `[0, 1024]` | `0` = auto all cores via `AllCoreTeam` |
| `enable_parallel` | `enableParallel` | `bool` | `true` | bool | Enable multi-articulation parallel stepping (`1T == 18T`) |

---

## 6. Frontier Sub-Stepped TGS-Soft, Implicit Gyroscopic, TOI CCD & Rollback Solver (`TgsSoftCcdSolver.hpp`)

`Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp` implements Erin Catto's Box2D v3.0 **Sub-Stepped TGS-Soft** formulation extended to 3D with **FP64 multi-iteration Implicit Midpoint/Euler Gyroscopic Torque**, **Speculative Contacts**, **Bilateral Conservative-Advancement TOI CCD**, **Contact-Graph Island Sleeping with 1-Tick Flood-Wake**, and **`< 20 µs` zero-allocation bit-exact Rollback Snapshots**.

### 6.1 Box2D v3 Soft-Constraint Mathematics & Unbiased Relaxation

Standard Baumgarte stabilization injects position error directly as velocity (`bias = beta/dt * pen`), which remains inside body velocities after integration — causing tall stacks to bounce and jitter. `TgsSoftCcdSolver` eliminates this completely using `SoftSpringParams` + a two-stage substep solve:

#### Soft Spring Parameter Derivation (`SoftSpringParams::make(hertz, dampingRatio, h)`)
Given substep duration $h = \Delta t / N_{\text{substeps}}$, contact natural frequency $f$ (`contactHertz = 120 Hz`), and damping ratio $\zeta$ (`contactDampingRatio = 2.0`, overdamped):
$$\omega = 2\pi f, \qquad a_1 = 2\zeta + h\omega, \qquad a_2 = h\omega a_1, \qquad a_3 = \frac{1}{1 + a_2}$$
$$\text{biasRate} = \frac{\omega}{a_1}, \qquad \text{massScale} = a_2 a_3, \qquad \text{impulseScale} = a_3$$

#### Substep Execution Sequence inside `solveIslandTgsSoft` (`sub = 0 .. substeps - 1`)
1. **Velocity Integration + Implicit Gyroscopic Torque:** Integrates gravity (`gZ = gravityMps2 * h`) and implicit damping `1 / (1 + c * h)`, then invokes `solveImplicitGyroscopicLocal` on every non-isotropic active body.
2. **Exact Substep Anchor & Separation Refresh:** Re-rotates `localAnchorAM`/`localAnchorBM` with current quaternions `rot_[a]`, `rot_[b]` and recomputes exact signed separation $s = (\mathbf{w}_A - \mathbf{w}_B)\cdot\mathbf{n}$ and effective masses $m_N, m_{T0}, m_{T1}$ **every substep** (true non-linear Gauss-Seidel / TGS!).
   - On `sub == 0`: evaluates restitution velocity `restitutionVel = -e * vn0` when `vn0 < -restitutionThresholdMps && separationM <= 0.005 m`; warm-starts touching contacts (`separationM <= 0.002 m`) scaled by `warmStartScale`.
   - On `sub > 0`: clears `restitutionVel` and tangential impulses (so resting stacks never accumulate phantom `4×` sideways friction kicks!), carrying normal support impulse cleanly forward whenever `separationM <= 0.002 m`.
3. **Biased Soft-TGS Symmetric Gauss-Seidel Pass (`velocityIterations = 6`):**
   - Alternates manifold order `(it & 1)` (always bottom-to-top on `it = 0`) and 4-corner parity `((sub + it) & 1)` to eliminate stacking lean bias.
   - For **speculative separated contacts** ($s > 0$): $\Delta\lambda_n = -m_N(v_n + s / h)$ (stops impending impact inside substep $h$ with zero artificial bounce).
   - For **penetrating contacts** ($s \le 0$):
     $$d = \max(0,\; -s - \text{penetrationSlopM}), \qquad v_{\text{push}} = \min(\text{biasRate}\cdot d,\; \text{maxPushSpeedMps})$$
     $$\Delta\lambda_n = -\text{massScale}\cdot m_N \bigl(v_n - \max(v_{\text{push}}, v_{\text{rest}})\bigr) - \text{impulseScale}\cdot \lambda_n$$
   - Followed by per-point isotropic 2D Coulomb friction cone projection $\|\boldsymbol{\lambda}_t\| \le \mu \lambda_n$.
4. **Position & Orientation Integration:** Advances `posCm += vel * (100 * h)` and `rot = rotate(rot, w * h)` + `refreshWorldInvInertia` for anisotropic bodies.
5. **Unbiased Relaxation Pass (`relaxIterations = 2`):** Runs `solveVelocityPass(useBias = false, ...)` with `massScale = 1`, `impulseScale = 0`, skipping speculative contacts ($s > 0$), solving $\Delta\lambda_n = -m_N(v_n - v_{\text{rest}})$ — cleanly cancelling all residual Baumgarte push-out velocity!

### 6.2 FP64 Implicit Newton-Raphson Gyroscopic Integrator (Dzhanibekov Stability)

`tgs_detail::solveImplicitGyroscopicLocal(localI6, w0, h, maxIters, theta)` solves the non-linear Euler rotational equation in body-local coordinates in **IEEE-754 FP64** using `solve3x3d` (Gaussian elimination with partial pivoting, singularity guard `< 1e-18`):

$$\mathbf{F}(\boldsymbol{\omega}) = \mathbf{I}(\boldsymbol{\omega} - \boldsymbol{\omega}_0) + h\bigl(\boldsymbol{\omega}_\theta \times (\mathbf{I}\boldsymbol{\omega}_\theta)\bigr) = \mathbf{0}, \qquad \boldsymbol{\omega}_\theta = (1 - \theta)\boldsymbol{\omega}_0 + \theta\boldsymbol{\omega}$$
$$\mathbf{J}(\boldsymbol{\omega}) = \frac{\partial \mathbf{F}}{\partial \boldsymbol{\omega}} = \mathbf{I} + \theta h\bigl([\boldsymbol{\omega}_\theta]_\times \mathbf{I} - [\mathbf{I}\boldsymbol{\omega}_\theta]_\times\bigr)$$

Converges quadratically in `<= gyroNewtonIterations` (`4`) steps (early exit at $\|\mathbf{F}\|^2 \le 10^{-22}$):
- **`gyroImplicitTheta = 0.5f` (Default — Implicit Midpoint):** Symplectic / geometric integrator that provably conserves **both** rotational kinetic energy $T = \frac{1}{2}\boldsymbol{\omega}^T\mathbf{I}\boldsymbol{\omega}$ and angular momentum magnitude $\|\mathbf{L}\|$ to machine precision across hundreds of Dzhanibekov intermediate-axis T-handle flips with zero blow-up!
- **`gyroImplicitTheta = 1.0f` (Backward Euler):** Strictly energy-dissipative ($T_{n+1} \le T_n$), unconditionally A-stable even on extreme stiffness/time steps.
- Use `TgsBodyDesc::explicitLocalInertiaDiag` to author exact asymmetric tensors (e.g., $I_1 < I_2 < I_3$ wingnut / T-handle) and `rotationalKineticEnergyJ(i)` to verify conservation.

### 6.3 Speculative Contacts, Octant-Sign Warm Keys & Bilateral TOI CCD

#### Speculative Manifolds & Octant-Sign Canonical Warm-Start Keys
- Broadphase (deterministic 1D X-axis Sweep-and-Prune) expands every active dynamic AABB by `speculativeDistanceM * 100 + 0.5 cm` **plus** its predicted frame displacement `vel * (100 * dt)`.
- `generateManifold` uses exact analytic SAT + Sutherland-Hodgman face clipping for Box/Sphere pairs (extending depth acceptance down to `-speculativeMarginCm` so separated approaching faces generate full 4-point speculative patches!) and `gjkEpaCollide` for `DynamicCapsule` / `ConvexHull`.
- **Octant-Sign Canonical Corner Ordering:** Sorts the up to 4 box-face contact points by `octantKey(localAnchorAM) = (x>=0?1:0) | (y>=0?2:0) | (z>=0?4:0)` and hashes `(idA, idB, (octantKey << 2) | slot)` into a 64-bit FNV-1a `cacheKey`. Because octant signs never flip under micro-tilts, warm-start impulses stay pinned to the exact same physical box corners across frames!

#### Swept Bilateral Conservative-Advancement TOI CCD (`processFastBodyCcd`)
- **Zero-Cost Slow Body Guard:** Triggers **only** when `enableCcd && (flags & kFlagCcd)` and:
  $$\|\mathbf{v}\|^2 \Delta t^2 > \bigl(\texttt{ccdSpeedThresholdRatio} \cdot r_{\min,\text{m}}\bigr)^2$$
  Slow stacks and resting bodies incur **0 µs** CCD overhead!
- **Multi-Bounce Sub-Stepping (`maxToiSubsteps = 4`):** For each fast body, sweeps its motion over `remDt` against all layer/group-compatible bodies using exact swept analytical `collision::arrival(pathA, pathB, ...)` for Box/Sphere pairs and `collision::gjkCast(..., ccdToleranceCm)` for Capsules/Hulls.
- Advances the fast body to the earliest TOI `earliestToi ∈ [0, 1]`, wakes the impacted dynamic target, resolves exact impact + restitution impulse at `hitPointCm`, applies a `max(2 * ccdToleranceCm, 0.002 cm)` normal nudge to prevent zero-dt chatter, and repeats for `remDt *= (1 - earliestToi)`. Eliminates **100% of tunneling** on `200 m/s` projectiles vs `2 cm` thin walls.

### 6.4 Island Sleeping, Flood-Wake Propagation & `< 20 µs` Bit-Exact Rollback Snapshots

```mermaid
stateDiagram-v2
    [*] --> Active : addBody()
    Active --> CalmAccumulating : Island all |v| <= sleepLin && |w| <= sleepAng && !wakeFlag
    CalmAccumulating --> Active : Any body moving or wakeFlag set (sleepTicks = 0)
    CalmAccumulating --> Sleeping : min(sleepTicks) >= sleepTicksRequired (30) -> 0 us/step!
    Sleeping --> FloodWaking : CCD hit / applyImpulseNs / applyShockwave / awake contact
    FloodWaking --> Active : Single-tick AABB flood-wake across entire stacked tower
```

- **1-Tick Tower Flood-Wake:** Whenever `wakeBody()`, `applyImpulseNs()`, `applyShockwave()`, or a CCD impact sets `wakeFlag_[i] = 1` on any body (e.g., bottom block of a sleeping 24-box tower), `step()` flood-wakes all touching sleeping neighbors within `+1 cm` AABB tolerance **before** broadphase so the entire tower wakes with complete manifolds on Tick 0!

#### `< 20 µs` Zero-Alloc Bit-Exact Rollback Snapshot Binary Layout (`SolverSnapshot`)

Pre-allocate once via `reserveSnapshot(snap)`, then call `captureSnapshot(snap)` and `restoreSnapshot(snap)` in `< 20 µs` with **zero heap allocations** and **`memcmp == 0` bit-exact replay parity**:

```text
+======================================================================================+
| SolverSnapshot::bytes Contiguous Binary Format = 24 + 90 * N + 24 * W bytes          |
+--------------------------------------------------------------------------------------+
| Offset 0..23 (24 B Header):                                                          |
|   [0..7]   uint64_t tick                                                             |
|   [8..11]  uint32_t bodyCount (N)                                                    |
|   [12..15] uint32_t warmCount (W)                                                    |
|   [16..19] uint32_t activeIslands                                                    |
|   [20..23] uint32_t sleepingIslands                                                  |
+--------------------------------------------------------------------------------------+
| Mutable Body SoA Payload (90 * N bytes, contiguous memcpy per stream):               |
|   16 float arrays (64*N B): posX, posY, posZ, velX, velY, velZ, angVelX, angVelY,    |
|                             angVelZ, invIxx, invIxy, invIxz, invIyy, invIyz, invIzz, |
|                             invMass                                                  |
|   rot_        (16*N B): V4[N]                                                        |
|   sleepTicks_ ( 4*N B): uint32_t[N]                                                  |
|   activeMask_ ( 4*N B): uint32_t[N]                                                  |
|   asleep_     ( 1*N B): uint8_t[N]                                                   |
|   wakeFlag_   ( 1*N B): uint8_t[N]                                                   |
+--------------------------------------------------------------------------------------+
| Warm-Start Cache Payload (24 * W bytes):                                             |
|   WarmCacheEntry[W]: { uint64_t key; float n, t0, t1; uint32_t pad; } (24 B each)    |
+======================================================================================+
```

- **Delta Snapshots (`captureDeltaSnapshot(baseline, outDelta)`):** Compares each body's `posX/Y/Z` and `velX/Y/Z` byte-for-byte via `memcmp` against `baseline`, emitting only changed body indices (`changedIndices`) and packed states (`changedBodyBytes`) plus `warmEntries` for `DeterministicNetSync` / `SaveReplaySystem`.
- **Memory Footprint (`activeBodyMemoryBytes()`):** `91 B/body` hot SoA (`16 floats + V4 + 2*u32 + 3*u8`) + cold metadata (~`113–128 B/body` depending on `TgsCompactShape` alignment) ≈ **`~204–219 B/body`** vs `> 3,500 B/body` in UE 5.9 Chaos (**> 16× smaller**)!

### 6.5 `TgsSoftCcdSolver` API & `tgs_soft_ccd_solver_config.json` Schema

#### Key Public Methods
`reserveFromConfig()`, `reserve(maxBodies, maxContacts)`, `clear()`, `addBody(TgsBodyDesc) -> uint32_t`, `positionCm(i)`, `rotation(i)`, `velocityMps(i)`, `angularVelocityRadS(i)`, `isAsleep(i)`, `setVelocityMps(i, v)`, `setAngularVelocityRadS(i, w)`, `wakeBody(i)`, `applyImpulseNs(i, imp)`, `applyShockwave(centerCm, radiusCm, peakImpulseNs)`, `rotationalKineticEnergyJ(i)`, `step(float dt)`, `reserveSnapshot(...)`, `captureSnapshot(...)`, `restoreSnapshot(...) -> bool`, `captureDeltaSnapshot(...)`, `computeStateHash64()`, `activeBodyMemoryBytes()`, `bytesPerBody()`, `lastStats()`, `tickCount()`.

#### Mirrored Config (`Engine/Config/Physics/Rigid/Frontier/tgs_soft_ccd_solver_config.json`)
Loaded via `TgsSoftCcdSolverConfig::loadDefaultConfig(registry)` (`schema_version: 1`, path `"Physics/Rigid/Frontier/TgsSoftCcdSolver"`):

| JSON Key | C++ Field | Type | Default | Valid Range | Purpose |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `substeps_per_frame` | `substepsPerFrame` | `uint32_t` | `4` | `[1, 1024]` | TGS substeps per `step(dt)` |
| `velocity_iterations` | `velocityIterations` | `uint32_t` | `6` | `[1, 1024]` | Biased TGS-Soft Gauss-Seidel passes per substep |
| `relax_iterations` | `relaxIterations` | `uint32_t` | `2` | `[0, 1024]` | Unbiased post-integration relaxation passes per substep |
| `contact_hertz` | `contactHertz` | `float` | `120.0` | `[0.1, 100000]` | Soft contact spring natural frequency (Hz) |
| `contact_damping_ratio` | `contactDampingRatio` | `float` | `2.0` | `[0.0, 10000]` | Contact damping ratio ($\zeta = 2.0$ overdamped) |
| `max_push_speed_mps` | `maxPushSpeedMps` | `float` | `4.0` | `[0.0, 100000]` | Cap on soft depenetration velocity (`m/s`) |
| `penetration_slop_m` | `penetrationSlopM` | `float` | `0.0005` | `[0.0, 1.0]` | Allowed penetration allowance (`0.5 mm`) |
| `speculative_distance_m` | `speculativeDistanceM` | `float` | `0.04` | `[0.0, 100.0]` | Speculative contact generation gap (`4 cm`) |
| `warm_start_scale` | `warmStartScale` | `float` | `1.0` | `[0.0, 1.0]` | Warm-start impulse multiplier on substep 0 |
| `restitution_threshold_mps` | `restitutionThresholdMps` | `float` | `1.0` | `[0.0, 10000]` | Minimum impact speed (`m/s`) for restitution bounce |
| `gravity_mps2` | `gravityMps2` | `float` | `-9.80665` | `[-1000, 1000]` | Signed Z gravity (`m/s²`) |
| `linear_damping` | `linearDamping` | `float` | `0.02` | `[0.0, 1000]` | Implicit linear damping rate (`1/s`) |
| `angular_damping` | `angularDamping` | `float` | `0.02` | `[0.0, 1000]` | Implicit angular damping rate (`1/s`) |
| `gyro_newton_iterations` | `gyroNewtonIterations` | `uint32_t` | `4` | `[1, 256]` | Max FP64 Newton-Raphson iterations per gyro solve |
| `gyro_implicit_theta` | `gyroImplicitTheta` | `float` | `0.5` | `[0.5, 1.0]` | `0.5` = energy-conserving midpoint; `1.0` = backward Euler |
| `enable_gyroscopic` | `enableGyroscopic` | `bool` | `true` | bool | Enable implicit gyroscopic torque on anisotropic bodies |
| `enable_ccd` | `enableCcd` | `bool` | `true` | bool | Enable swept TOI CCD pass on fast bodies |
| `ccd_speed_threshold_ratio` | `ccdSpeedThresholdRatio` | `float` | `0.5` | `[0.001, 1000]` | CCD triggers when `|v|*dt > ratio * minRadiusM` |
| `max_toi_substeps` | `maxToiSubsteps` | `uint32_t` | `4` | `[1, 256]` | Max consecutive TOI bounces per body per step |
| `ccd_tolerance_cm` | `ccdToleranceCm` | `float` | `0.001` | `[1e-6, 100]` | Conservative-advancement GJK cast tolerance (`0.01 mm`) |
| `enable_sleeping` | `enableSleeping` | `bool` | `true` | bool | Enable deterministic island sleeping & flood-wake |
| `sleep_linear_threshold_mps` | `sleepLinearThresholdMps` | `float` | `0.05` | `[0.0, 100]` | Sleep linear speed threshold (`m/s`) |
| `sleep_angular_threshold_rad_s` | `sleepAngularThresholdRadS` | `float` | `0.08` | `[0.0, 100]` | Sleep angular speed threshold (`rad/s`) |
| `sleep_ticks_required` | `sleepTicksRequired` | `uint32_t` | `30` | `[1, 1000000]` | Quiet ticks required before island sleeps |
| `initial_body_capacity` | `initialBodyCapacity` | `uint32_t` | `256` | `[1, 10000000]` | Used by `reserveFromConfig()` |
| `initial_contact_capacity` | `initialContactCapacity` | `uint32_t` | `2048` | `[1, 50000000]` | Used by `reserveFromConfig()` |
| `enable_parallel` | `enableParallel` | `bool` | `true` | bool | Enable 18-core island parallelism (`1T == 18T`) |
| `max_worker_threads` | `maxWorkerThreads` | `uint32_t` | `0` | `[0, 1024]` | `0` = auto all cores via `AllCoreTeam` |

---

## 7. Frontier Ghost-Free Active-Edge Mesh, 3D SDF & Polyhedral Buoyancy (`MeshSdfBuoyancyCollider.hpp`)

`Engine/Physics/Rigid/Frontier/MeshSdfBuoyancyCollider.hpp` provides three zero-steady-state-allocation environment/fluid physics subsystems operating in **SI metres (`*M`)** under `namespace engine::physics::rigid::frontier`. Both mesh and SDF queries return `ContactManifoldBuffer<PointT, 8u>` — an inline 8-contact stack struct with automatic overflow to `std::vector` only if config overrides raise `max_mesh_contacts` or `max_sdf_contacts` above `8`.

### 7.1 Dihedral Active-Edge Classification, 32 B Triangles & 128 B NEON `TriBvhNode4`

Sliding a sphere, wheel, or box across a tessellated static floor produces catastrophic "ghost collisions" whenever the contact normal tilts backward off an internal triangle seam edge. `ActiveEdgeTriMesh` eliminates 100% of ghost spikes during `cook()`:

1. **Undirected Half-Edge Adjacency & Dihedral Classification (`MeshEdgeKind`):**
   - For every shared internal edge between triangles $T_0, T_1$ with unit normals $\mathbf{n}_0, \mathbf{n}_1$ and opposite vertices $\mathbf{v}_{\text{opp},0}, \mathbf{v}_{\text{opp},1}$, computes $\cos\theta = \mathbf{n}_0\cdot\mathbf{n}_1$ and signed opposite-vertex heights $h_1 = \mathbf{n}_0\cdot(\mathbf{v}_{\text{opp},1} - \mathbf{p}_{\text{edge}})$, $h_0 = \mathbf{n}_1\cdot(\mathbf{v}_{\text{opp},0} - \mathbf{p}_{\text{edge}})$:
     - Single incident triangle → **`Boundary` (`0`, Active)**
     - $\cos\theta \ge \texttt{flatEdgeCosThreshold}$ (`0.9995`, $\approx 1.81^\circ$) → **`Flat` (`2`, Inactive)**
     - $h_1 > \texttt{concaveHeightEpsilonM}$ (`1e-5 m`) or $h_0 > \texttt{concaveHeightEpsilonM}$ → **`Concave` (`3`, Inactive)**
     - Otherwise → **`Convex` (`1`, Active)**
   - Packs 3 edge bits (`0..2`) and 3 vertex bits (`3..5`, active iff incident to *any* active edge) into `ActiveEdgeTriangle::activeMask`.
2. **Morton-Sorted 4-Wide NEON BVH4 (`TriBvhNode4`, `128 B`):**
   - Computes 30-bit 3D Morton codes (`expandBits10`) over triangle centroids, sorts triangles in Morton order, and builds a 4-way radix-split BVH (`maxTrianglesPerBvhLeaf = 4`).
   - Queries via `queryAabb(qMin, qMax, fn)` using **4-wide ARM64 NEON** (`testTriNode4BoxNEON`: 6 `vld1q_f32` + `vcleq_f32`/`vcgeq_f32` + `vandq_u32`) and an inline 64-entry stack (zero allocs for `bvh_traversal_stack_depth <= 64`, spilling seamlessly if configured higher).
3. **Exact Voronoi Normal Clamping:**
   - **`collideSphere(centerM, radiusM, useActiveEdgeClamping)`:** Runs Ericson RTCD Ch. 5.1.5 `closestPointOnTriangle` returning exact Voronoi feature `TriFeature::{Face, Edge01, Edge12, Edge20, Vert0, Vert1, Vert2}`. When `useActiveEdgeClamping` is enabled and the hit feature is inactive (`!isEdgeActive` / `!isVertexActive`), **clamps contact normal strictly to `tri.faceNormal()`** with `depth = radiusM - planeDist` and sets `clampedToFace = true`. Pass `useActiveEdgeClamping = false` as a negative control to reproduce raw ghost spikes.
   - **`collideBox(boxCenterM, boxRot, boxHalfExtentsM, useActiveEdgeClamping)`:** Runs full 13-axis SAT (1 face normal + 3 box axes + 9 triangle-edge × box-axis cross axes). Clamps normal to `nFace` unless the OBB actually intersects an active edge segment (`segIntersectsLocalBox`) or active vertex (`ptInLocalBox`) and the winning edge/deepest corner feature is active.
   - Nearby hits (`dot(n1, n2) > 0.995` and `distSq < 1e-4 m²`) cluster cleanly keeping maximum depth (`addContactClustered`).

#### Exact Byte-Offset Layouts (`ActiveEdgeTriangle` 32 B & `TriBvhNode4` 128 B)

```text
+======================================================================================+
| ActiveEdgeTriangle (static_assert sizeof == 32 B — 4 triangles / Apple Cache Line)   |
+------------+------------+------------+------------+------------+---------------------+
| 0..3:  i0  | 4..7:  i1  | 8..11: i2  | 12..15: nx | 16..19: ny | 20..23: nz          |
+------------+------------+------------+------------+------------+---------------------+
| 24: activeMask (bits 0..2 edges, 3..5 verts) | 25..27: edgeKind[3]                   |
| 28..29: materialId (uint16_t)                | 30..31: flags (uint16_t)              |
+======================================================================================+

+======================================================================================+
| TriBvhNode4 (alignas(128), static_assert sizeof == 128 B — EXACT 1 M5 Cache Line!)   |
+--------------------------------------------------------------------------------------+
|   0..15:  float   minX[4]     |  16..31:  float   minY[4]     |  32..47: float minZ[4]
|  48..63:  float   maxX[4]     |  64..79:  float   maxY[4]     |  80..95: float maxZ[4]
|  96..111: int32_t child[4]    (>= 0: child node idx; < 0: leaf start = -(child+1);   |
|                                INT32_MIN = kEmptyLane)                               |
| 112..127: uint32_t leafCount[4]                                                      |
+======================================================================================+
```

### 7.2 Direct 3D Volumetric SDF Contacts & Live CSG Destruction

Heightfields cannot represent caves, arches, overhangs, or blasted undercut craters. `VolumetricSdfField` stores a dense 3D float signed-distance grid $\phi(x, y, z)$ (`< 0` solid, `> 0` air) with:
- **Live CSG Authoring & Destruction:** `allocate(originM, voxelSizeM, nx, ny, nz, fillVal)`, `fillPlane(floorZM)`, `unionBox(minM, maxM)` ($\phi \leftarrow \min(\phi, d_{\text{box}})$), `carveSphere(centerM, radiusM)` ($\phi \leftarrow \max(\phi, -d_{\text{sphere}})$ for real-time blast craters and cave chambers).
- **Single-Fetch Trilinear Distance + Exact Analytical Gradient (`sampleDistanceAndGradient`):** Loads the 8 enclosing voxel corners once and evaluates both $\phi(\mathbf{p})$ and exact partial derivatives $(\partial\phi/\partial x, \partial\phi/\partial y, \partial\phi/\partial z)$ analytically (no 6-point finite-difference stalls!).
- **Multi-Point Contact Manifolds:**
  - `collideSphere(centerM, radiusM)`: Evaluates center query **plus 14 surface probes** (6 cardinal + 8 diagonal `±1/√3`) to capture simultaneous floor + wall + ceiling overhang contacts, refining each hit onto the $\phi=0$ isosurface via 1 Newton step `surfPt = probe - phi * n` and computing circular cap `contactAreaM2 = pi * (2*R*d - d^2)`.
  - `collideBox(centerM, rot, halfExtentsM)`: Evaluates **8 OBB corners + 6 face centers** (`14` probes).
  - Clusters contacts whose `dot(n1, n2) >= sdfNormalMergeCos` (`0.92`) and `distSq < 0.04 m²` (`20 cm`), keeping deepest penetration and maximum contact area.

### 7.3 Exact Polyhedral Archimedes Buoyancy, Wave Torque & Hydrodynamic Drag

`computePolyhedralBuoyancy<WaveSampler>(hull, bodyPosM, bodyRot, bodyVelMps, bodyAngVelRadS, comLocalM, wave, timeS, cfg)` performs exact, zero-allocation submerged polyhedron integration against any `WaveSampler` duck-typed with `fluidDensityKgM3`, `waveHeightM(x, y, t)`, and `currentAt(x, y, z, t)` (default: `DynamicWaveField`):

1. **Exact Waterline Clipping & Watertight Cap Closure:**
   - Transforms every CCW outward hull triangle `(w0, w1, w2)` into world space and evaluates signed height above wave surface $h_k = w_{k,z} - \eta(w_{k,x}, w_{k,y}, t)$.
   - Places local reference apex `refPt = {comWorld.x, comWorld.y, waveHeightM(comWorld.x, comWorld.y, t)}` directly on the waterline to maximize FP64 precision.
   - **3 submerged (`nSub == 3`):** Accumulates full signed tetrahedron `(refPt, w0, w1, w2)` in FP64 (`V_tet = dot(da, db × dc)/6`, `C_tet = refPt + 0.25*(da + db + dc)`).
   - **1 submerged (`nSub == 1`):** Clips to 1 submerged triangle `(w_i0, p01, p02)` **plus** waterplane closure cap tetrahedron `(p02, p01, refPt)`!
   - **2 submerged (`nSub == 2`):** Clips to 2 submerged triangles `(w_i0, w_i1, p12)` and `(w_i0, p12, p02)` **plus** closure cap `(p02, p12, refPt)`!
2. **Exact Buoyancy Force & Righting/Capsizing Torque:**
   $$\mathbf{F}_{\text{buoy}} = (0,\; 0,\; \rho g V_{\text{sub}}), \qquad \boldsymbol{\tau}_{\text{buoy}} = (\mathbf{C}_B - \mathbf{C}_M) \times \mathbf{F}_{\text{buoy}}$$
   Because $\mathbf{C}_B$ is the true submerged centroid under arbitrary tilted wave planes, tilted hulls automatically experience physically exact restoring metacentric righting torque or wave-slope capsizing torque!
3. **3-Point Edge-Midpoint Gaussian Quadrature Hydrodynamic Drag:**
   - Evaluates each submerged hull face at its 3 edge midpoints (`subArea = area / 3`, exact for quadratic integrands so flat keel/hull plates generate true rotational yaw/roll drag!).
   - At each quadrature point with relative velocity $\mathbf{v}_{\text{rel}} = (\mathbf{v} + \boldsymbol{\omega}\times\mathbf{r}) - \mathbf{v}_{\text{current}}$, normal $v_n = \mathbf{v}_{\text{rel}}\cdot\hat{\mathbf{n}}_{\text{out}}$, and tangential $\mathbf{v}_t = \mathbf{v}_{\text{rel}} - v_n\hat{\mathbf{n}}_{\text{out}}$:
     $$\mathbf{f}_{\text{norm}} = -\tfrac{1}{2}\rho C_{d,\text{norm}}\, A_{\text{sub}} |v_n| v_n\,\hat{\mathbf{n}}_{\text{out}} \quad \bigl(C_d = \texttt{normalDragCoeff}\text{ if }v_n\ge 0,\text{ else }\texttt{suctionDragCoeff}\bigr)$$
     $$\mathbf{f}_{\text{skin}} = -\tfrac{1}{2}\rho C_{\text{skin}}\, A_{\text{sub}} \|\mathbf{v}_t\|\,\mathbf{v}_t, \qquad \mathbf{f}_{\text{visc}} = -c_{\text{visc}}\,\rho A_{\text{sub}}\,\mathbf{v}_{\text{rel}}$$
4. **Displaced Added Mass & Rotational Added-Inertia Damping:**
   $$m_{\text{add}} = C_{\text{add}}\,\rho V_{\text{sub}}, \qquad I_{\text{add}} = 0.25\,m_{\text{add}}\max(10^{-4},\; A_{\text{sub}}/6)$$
   $$\boldsymbol{\tau}_{\text{angDamp}} = -C_{\text{angDrag}}\,I_{\text{add}}\,(1 + \|\boldsymbol{\omega}\|)\,\boldsymbol{\omega}$$
   `BuoyancyResult` exposes `addedMassKg` and `addedInertiaKgM2` so callers can also fold virtual mass directly into their rigid-body effective mass denominator for unconditionally stable light-wood / inflatable floats!

### 7.4 Complete API & `mesh_sdf_buoyancy_collider_config.json` Schema

Mirrored file: `Engine/Config/Physics/Rigid/Frontier/mesh_sdf_buoyancy_collider_config.json` (`schema_version: 1`, path `"Physics/Rigid/Frontier/MeshSdfBuoyancyCollider"`), loaded via `MeshSdfBuoyancyColliderConfig::loadDefaultConfig(registry)`:

| JSON Key | C++ Field | Type | Default | Valid Range | Purpose |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `enable_active_edge_clamping` | `enableActiveEdgeClamping` | `bool` | `true` | bool | Default clamping mode for 2-arg `collideSphere` |
| `flat_edge_cos_threshold` | `flatEdgeCosThreshold` | `float` | `0.9995` | `[0.5, 1.0]` | Dihedral cosine above which internal shared edges are `Flat` (inactive) |
| `concave_height_epsilon_m` | `concaveHeightEpsilonM` | `float` | `1e-5` | `[0.0, 1.0]` | Opposite-vertex signed height (m) classifying shared edges as `Concave` |
| `max_triangles_per_bvh_leaf` | `maxTrianglesPerBvhLeaf` | `uint32_t` | `4` | `[1, 1024]` | Max triangles per `TriBvhNode4` leaf lane |
| `bvh_traversal_stack_depth` | `bvhTraversalStackDepth` | `uint32_t` | `64` | `[16, 4096]` | Max BVH traversal stack (`<= 64` = zero-alloc inline stack) |
| `max_mesh_contacts` | `maxMeshContacts` | `uint32_t` | `8` | `[1, 4096]` | Max clustered contacts per mesh query (`<= 8` = zero-alloc inline) |
| `max_sdf_contacts` | `maxSdfContacts` | `uint32_t` | `8` | `[1, 4096]` | Max clustered contacts per SDF query (`<= 8` = zero-alloc inline) |
| `sdf_contact_margin_m` | `sdfContactMarginM` | `float` | `0.002` | `[0.0, 10.0]` | Surface probe trigger margin (`2 mm`) |
| `sdf_normal_merge_cos` | `sdfNormalMergeCos` | `float` | `0.92` | `[-1.0, 1.0]` | Normal dot threshold for merging nearby SDF contacts |
| `fluid_density_kg_m3` | `fluidDensityKgM3` | `float` | `1000.0` | `[0.01, 100000]` | Fallback fluid density (`kg/m³`) when `wave.fluidDensityKgM3 <= 0` |
| `gravity_mps2` | `gravityMps2` | `float` | `9.80665` | `[0.0, 1000.0]` | **Positive** gravity magnitude (`m/s²`) for upward buoyancy `+rho*g*V` |
| `normal_drag_coeff` | `normalDragCoeff` | `float` | `1.05` | `[0.0, 1000]` | Windward form/pressure drag coefficient ($v_n \ge 0$) |
| `suction_drag_coeff` | `suctionDragCoeff` | `float` | `0.45` | `[0.0, 1000]` | Leeward suction drag coefficient ($v_n < 0$) |
| `skin_friction_coeff` | `skinFrictionCoeff` | `float` | `0.08` | `[0.0, 1000]` | Tangential skin friction coefficient |
| `linear_viscous_drag` | `linearViscousDrag` | `float` | `0.35` | `[0.0, 1000]` | Low-Reynolds linear viscous damping coefficient |
| `added_mass_coeff` | `addedMassCoeff` | `float` | `0.5` | `[0.0, 1000]` | Displaced fluid added-mass fraction ($C_a = 0.5$ for sphere) |
| `angular_drag_coeff` | `angularDragCoeff` | `float` | `0.4` | `[0.0, 1000]` | Rotational added-inertia hydrodynamic damping coefficient |

---

## 8. Production C++20 Integration Recipes

All four recipes compile verbatim against live OrraMetal headers with exact verified namespaces, field names, and physical units.

### 8.1 Recipe A — Multi-Part Vehicle Chassis with Suspension Struts, Motorized Wheels & Breakable Bumper (`ParallelPhysicsWorld`)

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"

using namespace engine::physics::rigid;
using namespace engine::physics::collision;
using engine::core::V3;

void simulateArticulatedVehicle( engine::core::ConfigRegistry& registry ) {
	const auto cfgRes = registry.loadEngine<ParallelSolverConfig>( "Physics/Rigid/ParallelSolver" );
	const ParallelSolverConfig cfg = cfgRes ? *cfgRes.value() : ParallelSolverConfig{};

	ParallelPhysicsWorld world;
	world.reserve( 64 );

	// 1. Static road floor (centimetres!)
	world.addBody( ConvexShape::makeBox( { 5000.f, 5000.f, 50.f } ),
				   /*posCm=*/{ 0.f, 0.f, -50.f }, identity, 2400.f, /*staticBody=*/true );

	// 2. Compound vehicle chassis (lower heavy skidplate + upper cabin -> low CoM via parallel-axis theorem)
	CompoundShape chassisComp{};
	chassisComp.addChild( ConvexShape::makeBox( { 180.f, 85.f, 22.f } ), { { 0.f, 0.f, 0.f }, identity }, 2200.f );
	chassisComp.addChild( ConvexShape::makeBox( { 95.f, 75.f, 35.f } ), { { -15.f, 0.f, 55.f }, identity }, 450.f );
	const uint32_t chassis = world.addCompoundBody( chassisComp, { 0.f, 0.f, 90.f }, identity,
													false, false, 0.5f, 0.05f );
	world.setBodyCollisionGroup( chassis, 10u ); // Skip self-collision inside vehicle group 10

	// 3. Four wheels with vertical SliderJoint suspension springs + HingeJoint driven axles
	const V3 wheelOffsetsCm[4] = {
		{ +125.f, +95.f, -35.f }, { +125.f, -95.f, -35.f },
		{ -125.f, +95.f, -35.f }, { -125.f, -95.f, -35.f },
	};
	for ( int i = 0; i < 4; ++i ) {
		const V3 hubPosCm = V3{ 0.f, 0.f, 90.f } + wheelOffsetsCm[i];
		const uint32_t hub = world.addBody( ConvexShape::makeBox( { 12.f, 12.f, 12.f } ), hubPosCm,
											identity, 800.f, false, false, 0.4f, 0.f );
		const uint32_t wheel = world.addBody( ConvexShape::makeSphere( 34.f ), hubPosCm,
											  identity, 950.f, false, false, 1.15f, 0.05f );
		world.setBodyCollisionGroup( hub, 10u );
		world.setBodyCollisionGroup( wheel, 10u );

		// Suspension spring-damper along +Z via SliderJoint with implicit Position PD motor
		SliderJoint strut{};
		strut.bodyA = chassis;
		strut.bodyB = hub;
		strut.localAnchorACm = wheelOffsetsCm[i];
		strut.localAnchorBCm = {};
		strut.localAxisA = { 0.f, 0.f, 1.f };
		strut.enableLimits = true;
		strut.minDistM = -0.18f; // droop stop (-18 cm)
		strut.maxDistM = +0.22f; // bump stop (+22 cm)
		strut.motor = { MotorMode::Position, /*targetPosition=*/0.f, /*targetVelocity=*/0.f,
						/*stiffness=*/18000.f, /*damping=*/2400.f, /*maxForce=*/35000.f };
		world.addSliderJoint( strut );

		// Motorized wheel axle around +Y
		HingeJoint axle{};
		axle.bodyA = hub;
		axle.bodyB = wheel;
		axle.localAxisA = { 0.f, 1.f, 0.f };
		axle.localAxisB = { 0.f, 1.f, 0.f };
		axle.motor = { MotorMode::Velocity, 0.f, /*targetVelocity=*/18.f, 0.f, 0.f, /*maxTorqueNm=*/650.f };
		world.addHingeJoint( axle );
	}

	// 4. Breakable front bumper welded via 6-DOF fast LDLT block lock
	const uint32_t bumper = world.addBody( ConvexShape::makeBox( { 12.f, 82.f, 18.f } ),
										   { 194.f, 0.f, 75.f }, identity, 1200.f );
	world.setBodyCollisionGroup( bumper, 10u );
	SixDofJoint weld{};
	weld.bodyA = chassis;
	weld.bodyB = bumper;
	weld.localAnchorACm = { 194.f, 0.f, -15.f };
	weld.localAnchorBCm = {};
	for ( int k = 0; k < 3; ++k ) {
		weld.linear[k].mode = AxisMode::Locked;
		weld.angular[k].mode = AxisMode::Locked;
	}
	weld.breakImpulseNs = 4500.f; // Detaches cleanly on hard frontal collision!
	weld.breakTorqueNms = 1800.f;
	const uint32_t weldIdx = world.addSixDofJoint( weld );

	world.optimizeBroadphase();
	for ( int frame = 0; frame < 180; ++frame ) {
		world.step( 1.f / 60.f, earth, cfg );
		if ( world.sixDof( weldIdx ).broken ) {
			// Re-enable collision with chassis once sheared off!
			world.setBodyCollisionGroup( bumper, 0u );
		}
	}
}
```

### 8.2 Recipe B — 1,000:1 Mass-Ratio Industrial Crane with RNEA Gravity Compensation & Impulse Hit (`FeatherstoneArticulationWorld`)

```cpp
#include "Engine/Physics/Rigid/Frontier/FeatherstoneArticulation.hpp"

using namespace engine::physics::rigid::frontier;

void simulateHeavyCraneAndChain( engine::core::ConfigRegistry& registry ) {
	const auto cfgRes = FeatherstoneArticulationConfig::loadDefaultConfig( registry );
	FeatherstoneArticulationWorld world( *cfgRes.value() );

	// 1-DOF light cable links (1 kg) carrying a 1,000 kg wrecking ball (exact 1,000:1 mass ratio, SI metres!)
	std::vector<ArticulationLinkDesc> links( 6 );
	for ( int i = 0; i < 6; ++i ) {
		auto& L = links[size_t( i )];
		L.parentLocalIndex = i - 1; // -1 for root attached to world
		L.jointType = ( i == 0 ) ? ArticulationJointType::Revolute : ArticulationJointType::Spherical;
		L.parentToJointPosM = ( i == 0 ) ? Vec3d{ 0.0, 0.0, 10.0 } : Vec3d{ 0.0, 0.0, -1.0 };
		L.jointAxis = { 0.0, 1.0, 0.0 };
		const bool isPayload = ( i == 5 );
		L.massKg = isPayload ? 1000.0 : 1.0;
		L.comLocalM = { 0.0, 0.0, -0.5 };
		const double Idiag = isPayload ? 160.0 : 0.08;
		L.inertiaComKgM2 = { Idiag, 0.0, 0.0, Idiag, 0.0, Idiag };
		if ( i == 0 ) {
			L.hasMotor = true;
			L.motorKp = 50000.0;
			L.motorKd = 4000.0;
			L.motorMaxTorque = 250000.0;
			L.motorTargetQ = 0.25; // slew crane boom to +0.25 rad
			L.hasLimits = true;
			L.qMin = -1.2;
			L.qMax = +1.2;
		}
	}
	const uint32_t crane = world.addArticulation( links );

	// Exact RNEA static gravity-compensation feedforward torque query (qddTarget = 0)
	const size_t nDofs = world.articulationSpan( crane ).dofCount;
	std::vector<double> zeroAcc( nDofs, 0.0 ), gravTau( nDofs, 0.0 );
	world.computeRnea( crane, world.coords( crane ), world.velocities( crane ), zeroAcc, gravTau );

	for ( int frame = 0; frame < 120; ++frame ) {
		if ( frame == 30 ) {
			// Exact O(N) instantaneous sideways blast impulse on the 1,000 kg wrecking ball!
			const LinkWorldState& ball = world.linkWorldState( crane, 5u );
			world.applyWorldImpulseAtPoint( crane, 5u, /*impulseNs=*/{ 2500.0, 0.0, 0.0 },
											{ ball.posX, ball.posY, ball.posZ } );
		}
		world.step( 1.0 / 60.0 );
	}
	// Guaranteed exact 0.000000 m joint separation even after 1,000:1 whip impulse!
	const double driftM = world.measureMaxJointSeparationM( crane );
	(void)driftM;
}
```

### 8.3 Recipe C — 24-Box Tower, 200 m/s Bullet TOI CCD & `< 20 µs` GGPO Rollback Loop (`TgsSoftCcdSolver`)

```cpp
#include "Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp"

using namespace engine::physics::rigid::frontier;
using namespace engine::physics::collision;

void simulateTowerCcdAndRollback( engine::core::ConfigRegistry& registry ) {
	const auto cfgRes = TgsSoftCcdSolverConfig::loadDefaultConfig( registry );
	TgsSoftCcdSolver solver( *cfgRes.value() );
	solver.reserveFromConfig();

	// Static floor + thin 2 cm steel target wall
	TgsBodyDesc floor{};
	floor.shape = ConvexShape::makeBox( { 2000.f, 2000.f, 50.f } );
	floor.positionCm = { 0.f, 0.f, -50.f };
	floor.isStatic = true;
	solver.addBody( floor );

	TgsBodyDesc thinWall{};
	thinWall.shape = ConvexShape::makeBox( { 1.f, 300.f, 300.f } ); // 2 cm thick!
	thinWall.positionCm = { 500.f, 0.f, 300.f };
	thinWall.isStatic = true;
	solver.addBody( thinWall );

	// 24-box vertical tower (zero jitter, zero Baumgarte bounce explosion)
	for ( int k = 0; k < 24; ++k ) {
		TgsBodyDesc b{};
		b.shape = ConvexShape::makeBox( { 25.f, 25.f, 25.f } );
		b.positionCm = { 0.f, 0.f, 25.f + 50.f * float( k ) };
		b.friction = 0.7f;
		solver.addBody( b );
	}

	// Hyper-velocity 200 m/s projectile aimed directly at the 2 cm wall
	TgsBodyDesc bullet{};
	bullet.shape = ConvexShape::makeSphere( 4.f );
	bullet.positionCm = { 100.f, 0.f, 200.f };
	bullet.velocityMps = { 200.f, 0.f, 0.f };
	bullet.restitution = 0.4f;
	bullet.enableCcd = true;
	const uint32_t bulletIdx = solver.addBody( bullet );
	(void)bulletIdx;

	// Pre-allocate zero-alloc rollback snapshot buffer
	SolverSnapshot snap{};
	solver.reserveSnapshot( snap );

	for ( int t = 0; t < 20; ++t )
		solver.step( 1.f / 60.f );

	// Capture snapshot (< 20 us), advance 10 frames, record digest, rollback, replay -> bit-exact!
	solver.captureSnapshot( snap );
	for ( int t = 0; t < 10; ++t )
		solver.step( 1.f / 60.f );
	const uint64_t hashA = solver.computeStateHash64();

	solver.restoreSnapshot( snap );
	for ( int t = 0; t < 10; ++t )
		solver.step( 1.f / 60.f );
	const uint64_t hashB = solver.computeStateHash64(); // Guaranteed: hashA == hashB!
	(void)hashA;
	(void)hashB;
}
```

### 8.4 Recipe D — Ghost-Free Terrain Mesh, Live Blast-Crater SDF & Buoyant Hull (`MeshSdfBuoyancyCollider`)

```cpp
#include "Engine/Physics/Rigid/Frontier/MeshSdfBuoyancyCollider.hpp"

using namespace engine::physics::rigid::frontier;
using engine::core::V3;

void runSurfaceSdfAndBuoyancy( engine::core::ConfigRegistry& registry ) {
	const auto cfgRes = MeshSdfBuoyancyColliderConfig::loadDefaultConfig( registry );
	const auto& cfg = *cfgRes.value();

	// 1. Active-Edge BVH4 static triangle mesh (SI metres!)
	ActiveEdgeTriMesh terrain( cfg );
	const std::array<V3, 4> verts = { V3{ 0, 0, 0 }, V3{ 10, 0, 0 }, V3{ 10, 10, 0 }, V3{ 0, 10, 0 } };
	const std::array<uint32_t, 6> tris = { 0, 1, 2, 0, 2, 3 }; // Shared diagonal is classified Flat (inactive!)
	terrain.cook( verts, tris );
	const MeshContactManifold wheelHit = terrain.collideSphere( /*centerM=*/{ 5.f, 5.f, 0.45f }, /*radiusM=*/0.5f );
	// Guaranteed: wheelHit[0].normal == {0, 0, 1} with clampedToFace == true on internal seam!

	// 2. Volumetric 3D SDF with overhang + live CSG blast crater
	VolumetricSdfField sdf( cfg );
	sdf.allocate( /*originM=*/{ -8.f, -8.f, -4.f }, /*voxelSizeM=*/0.25f, 65u, 65u, 33u );
	sdf.fillPlane( 0.f );
	sdf.unionBox( { -2.f, -2.f, 1.5f }, { 2.f, 2.f, 2.5f } ); // overhead stone arch
	sdf.carveSphere( { 0.f, 0.f, 0.f }, 1.6f );               // live grenade crater
	const SdfContactManifold crateHits = sdf.collideBox( { 0.f, 0.f, -1.2f }, identity, { 0.4f, 0.4f, 0.4f } );

	// 3. Exact clipped polyhedral Archimedes buoyancy in dynamic 3D waves
	const PolyhedronHull boatHull = PolyhedronHull::makeBox( { 2.0f, 0.9f, 0.45f } ); // 4m x 1.8m x 0.9m
	DynamicWaveField ocean{};
	ocean.meanWaterLevelZM = 0.f;
	ocean.waveAmplitudeM = 0.35f;
	ocean.currentVelocityMps = { 0.6f, 0.1f, 0.f };
	const BuoyancyResult buoy = computePolyhedralBuoyancy(
		boatHull, /*bodyPosM=*/{ 0.f, 0.f, -0.05f }, /*bodyRot=*/identity,
		/*bodyVelMps=*/{ 0.2f, 0.f, -0.1f }, /*bodyAngVelRadS=*/{ 0.15f, 0.f, 0.f },
		/*comLocalM=*/{ 0.f, 0.f, -0.15f }, ocean, /*timeS=*/1.25f, cfg );
	// Apply buoy.totalForceN and buoy.totalTorqueNm (and optionally fold buoy.addedMassKg into invMass!)
	(void)wheelHit;
	(void)crateHits;
	(void)buoy;
}
```

---

## 9. Apple M5 Max Performance Budgets, Memory Scorecards & Troubleshooting

### 9.1 Verified Apple M5 Max Memory & Performance Budgets

| Subsystem / Metric | OrraMetal Verified Target | Industry Reference | Advantage |
| :--- | :--- | :--- | :--- |
| **`ParallelPhysicsWorld` 1,240-Box Pyramid** | **`2,532.3 steps/s` (`0.395 ms/step`) @ 18T** | JoltPhysics `452.5 steps/s` @ 4T peak | **5.60× faster** |
| **`ParallelPhysicsWorld` Thread Parity** | `1T == 4T == 6T == 8T == 10T == 12T == 14T == 16T == 18T` | Exact `digest()` FNV-1a parity | 100% bitwise deterministic |
| **`ManifoldBatch4` Footprint** | `1,280 B` (10 M5 cache lines); `0 B` `ManifoldAniso4` on isotropic | Scatter AoS contact solver | 42 fewer 128-bit loads/batch/iter |
| **`FeatherstoneArticulationWorld` Memory** | **`228 B / 1-DOF link`** (`< 256 B/link`) | UE 5.9 Chaos `> 4,096 B/link` | **~18× less memory** |
| **`FeatherstoneArticulationWorld` Drift** | **`0.000000 m`** at `>= 1,000:1` mass ratio | PGS stretches / diverges > 10:1 | Exact reduced-coordinate |
| **`TgsSoftCcdSolver` Memory** | **`~204 B/body`** (`91 B` hot SoA + cold) | UE 5.9 Chaos `> 3,500 B/body` | **> 16× less memory** |
| **`TgsSoftCcdSolver` Rollback Snapshot** | **`< 20 µs`** capture & restore (`24 + 90*N + 24*W B`) | Full scene serialization `> 500 µs` | **> 25× faster**, `memcmp == 0` |
| **`ActiveEdgeTriMesh` Storage** | **`32 B/triangle`** + **`128 B/TriBvhNode4`** | Unpacked mesh colliders `~96–160 B/tri` | 4 tris / cache line; 0 ghost spikes |
| **Steady-State Heap Allocations (`step()`)** | **`0` allocations** across all 3 rigid engines & mesh/SDF/buoyancy | — | Pre-sized via `reserve()` |

### 9.2 Subtle Header-vs-Config Discrepancy Audit (Live Disk Verification)

1. **`JointsConfig` vs Joint Struct Defaults (`Joints.hpp` vs `joints_config.json`):**
   - `JointsConfig::defaultSwingLimitRad = 0.8f` (`joints_config.json`: `0.8`), but `ConeTwistJoint::swingLimitYRad` and `swingLimitZRad` default to **`0.7f`**.
   - `JointsConfig` defines `defaultMotorStiffness = 180.f`, `defaultMotorDamping = 24.f`, `defaultMaxTorqueNm = 85.f`, whereas `MotorConfig` and `ConeTwistJoint` default those fields to **`0.f`** (motors off until explicitly set).
   - `Block3x3LDLT::factorize()` hardcodes `constexpr float eps = 1e-12f;` instead of consuming `JointsConfig::ldltPivotEpsilon`.
2. **`LockFreeIslandBuilder` vs `ParallelSolverConfig` (`ParallelSolver.hpp` vs `parallel_solver_config.json`):**
   - `LockFreeIslandBuilder::buildIslandsLockFree` default C++ arguments are `(64, 96)`, whereas `ParallelSolverConfig` and `parallel_solver_config.json` default to **`(48, 64)`** (`ParallelPhysicsWorld::step` forwards `cfg` values explicitly).
3. **`loadDefaultConfig` Availability:**
   - All three Frontier configs (`FeatherstoneArticulationConfig`, `TgsSoftCcdSolverConfig`, `MeshSdfBuoyancyColliderConfig`) expose `loadDefaultConfig(ConfigRegistry&)`; core configs (`JointsConfig`, `ParallelSolverConfig`) expose `fromConfig(...)` directly and are loaded via `registry.loadEngine<T>(...)`.
4. **Gravity Constant & Sign Differences Across Headers:**
   - `Gravity.hpp` / `Types.hpp`: `earth = {0, 0, -9.81f}`.
   - `FeatherstoneArticulationConfig` & `TgsSoftCcdSolverConfig`: `gravityMps2 = -9.80665f` (signed Z).
   - `MeshSdfBuoyancyColliderConfig`: `gravityMps2 = +9.80665f` (positive magnitude).

### 9.3 Studio Troubleshooting Matrix

| Symptom | Root Cause | Diagnostic Check | Verified Fix |
| :--- | :--- | :--- | :--- |
| **Chain stretches 10–50 cm or explodes at high mass ratio** | Using maximal-coordinate `ParallelPhysicsWorld` joints for a `>= 15:1` mass-ratio crane/chain | Check `maxMass / minMass`; inspect `anchorImpulseNs` saturation | Move mechanism to `FeatherstoneArticulationWorld` (`0.000000 m` exact separation at `1,000:1+`) |
| **Floating crane / terrain collider off by factor of 100×** | Passing centimetre coordinates into `FeatherstoneArticulationWorld` or `MeshSdfBuoyancyCollider` (or metres into `ParallelPhysicsWorld`/`TgsSoftCcdSolver`) | Inspect `LinkWorldState::pos*` vs `SoABodies::posX/Y/Z` | Multiply by `0.01f` (`cm -> m`) entering Featherstone/Mesh/SDF/Buoyancy; multiply by `100.f` (`m -> cm`) returning to `ParallelPhysicsWorld`/`TgsSoftCcdSolver` |
| **Wheel or crate jumps upward crossing flat floor seams** | Raw triangle mesh collision without dihedral active-edge clamping, or `flat_edge_cos_threshold` set too close to `1.0` for slightly quantized normals | Call `collideSphere(..., false)` vs `true`; inspect `MeshContactPoint::clampedToFace` and `ActiveEdgeTriangle::edgeKind` | Enable `enable_active_edge_clamping: true` and keep `flat_edge_cos_threshold <= 0.9995` |
| **24-box tower jitters or pops apart on spawn** | Using high `baumgarte_factor` in `ParallelPhysicsWorld` without sub-stepping, or `relax_iterations == 0` in `TgsSoftCcdSolver` | Compare `TgsSoftCcdSolver` with `relax_iterations = 2` vs `0`; check initial overlap vs `penetration_slop_m` | Use `TgsSoftCcdSolver` with `substeps_per_frame >= 4`, `contact_damping_ratio = 2.0`, `relax_iterations >= 2` |
| **Fast projectile tunnels through thin 2 cm wall** | `ParallelPhysicsWorld` is discrete-only, or `TgsSoftCcdSolver` body has `enableCcd = false` or `ccd_speed_threshold_ratio` too large | Inspect `TgsStepStats::ccdBodiesProcessed` and `ccdHits` | Simulate projectile in `TgsSoftCcdSolver` with `enableCcd = true` and `ccd_speed_threshold_ratio <= 0.5` |
| **Asymmetric spinning body gains rotational energy and explodes** | `enable_gyroscopic = false` or explicit torque integration outside solver | Log `TgsSoftCcdSolver::rotationalKineticEnergyJ(i)` over 600 steps | Keep `enable_gyroscopic = true` and `gyro_implicit_theta = 0.5` (midpoint) or `1.0` (backward Euler) |
| **Rollback replay hash mismatch (`hashA != hashB`)** | Non-deterministic external force ordering, mutating `ids_`/body count between capture and restore, or forgetting `restoreSnapshot` return check | Assert `restoreSnapshot(snap) == true` and compare `computeStateHash64()` on `1T` vs `18T` | Freeze body topology during rollback window; verify `snap.bodyCount == solver.bodyCount()` |
| **`ParallelPhysicsWorld` runs slower than expected on large piles** | `reserve()` not called (causing reallocations), `optimizeBroadphase()` skipped, or `large_island_body_threshold` set higher than scene size (forcing single-core `solveSmallIsland`) | Enable `profile_phases = true` and inspect `telemetry().timingUs` and `largeIslandCount` / `neonBatchesSolved` | Call `world.reserve(N)` + `world.optimizeBroadphase()`, keep `large_island_body_threshold <= 48`, `enable_parallel = true` |
| **Motorized `ConeTwistJoint` or `SixDofJoint` does nothing** | Left `motorStiffness` / `maxMotorTorqueNm` at struct default `0.f` assuming `joints_config.json` auto-populates them | Inspect `motorRow.active` (requires `maxForceOrTorque > 0.f` and `mode != Off`) | Explicitly initialize joint motor parameters from loaded `JointsConfig` |
| **Light wooden raft oscillates violently in waves** | Large buoyancy force divided by tiny body mass without accounting for displaced water inertia | Check `buoy.addedMassKg / bodyMassKg` ratio | Fold `buoy.addedMassKg` and `buoy.addedInertiaKgM2` into effective integration mass/inertia, or raise `angular_drag_coeff` / `linear_viscous_drag` |

---

## 10. Exhaustive Data-Structure, Spatial-Grid & Cross-Solver Reference Appendix

### 10.1 Subsystem Architecture & Ownership Class Diagram

```mermaid
classDiagram
    class ParallelPhysicsWorld {
        +SoABodies bodies
        +QBVH4 broadphase
        +LockFreeIslandBuilder islandBuilder
        +SpatialSubdomainSplitter spatialSplitter
        +WarmContactCache warmCache
        +addBody(...) uint32_t
        +addCompoundBody(...) uint32_t
        +setBodyDynamic(...) void
        +setBodyKinematic(...) void
        +step(dt, gravity, cfg) void
        +digest() uint64_t
    }
    class SoABodies {
        +AlignedBuffer~float,128~ posX, posY, posZ
        +AlignedBuffer~float,128~ velX, velY, velZ
        +AlignedBuffer~float,128~ angVelX, angVelY, angVelZ
        +AlignedBuffer~float,128~ invMass
        +AlignedBuffer~float,128~ invIxx..invIzz
        +AlignedBuffer~V4,128~ rot
        +AlignedBuffer~uint32_t,128~ activeMask
        +CompactShape compactShapes[]
        +pushBody(...) uint32_t
        +refreshWorldInertia(i) void
    }
    class SpatialSubdomainSplitter {
        +AlignedBuffer~ManifoldBatch4,128~ batches
        +AlignedBuffer~ManifoldAniso4,128~ anisoBatches
        +prepareBodyCells(...) SubdomainPlan
        +routeContactsAndBuildTasks(...) void
        +buildTaskLocal(...) void
        +finalizeTaskOffsets(...) void
    }
    class HingeJoint {
        +Block3x3LDLT anchorSolver
        +PreparedMotorRow motorRow
        +prepare(a, b, dt) void
        +warmStart(a, b) void
        +solveVelocity(a, b) void
        +checkBreak(dt) bool
    }
    class ConeTwistJoint {
        +Block3x3LDLT anchorSolver
        +PreparedMotorRow motorRows[3]
        +prepare(a, b, dt) void
        +solveVelocity(a, b) void
        +checkBreak(dt) bool
    }
    class SliderJoint {
        +Block3x3LDLT rotSolver
        +PreparedMotorRow motorRow
        +prepare(a, b, dt) void
        +solveVelocity(a, b) void
    }
    class SixDofJoint {
        +SixDofAxisConfig linear[3]
        +SixDofAxisConfig angular[3]
        +Block3x3LDLT linBlock
        +Block3x3LDLT angBlock
        +prepare(a, b, dt) void
        +solveVelocity(a, b) void
    }
    class FeatherstoneArticulationWorld {
        +LinkTopoRecord topo_[]
        +LinkJointGeom geom_[]
        +LinkInertiaRecord inertia_[]
        +LinkDriveRecord drive_[]
        +LinkWorldState worldState_[]
        +addArticulation(links) uint32_t
        +step(dt) void
        +computeAba(...) void
        +computeRnea(...) void
        +applyWorldImpulseAtPoint(...) void
    }
    class TgsSoftCcdSolver {
        +AlignedBuffer~float,128~ posX..invIzz
        +addBody(desc) uint32_t
        +step(dt) void
        +captureSnapshot(snap) void
        +restoreSnapshot(snap) bool
        +captureDeltaSnapshot(base, out) void
    }
    class ActiveEdgeTriMesh {
        +ActiveEdgeTriangle triangles_[]
        +TriBvhNode4 bvhNodes_[]
        +cook(verts, indices, matIds) void
        +collideSphere(c, r, clamp) MeshContactManifold
        +collideBox(c, q, h, clamp) MeshContactManifold
    }
    class VolumetricSdfField {
        +allocate(origin, voxel, nx, ny, nz) void
        +unionBox(minM, maxM) void
        +carveSphere(c, r) void
        +collideSphere(c, r) SdfContactManifold
        +collideBox(c, q, h) SdfContactManifold
    }

    ParallelPhysicsWorld *-- SoABodies
    ParallelPhysicsWorld *-- SpatialSubdomainSplitter
    ParallelPhysicsWorld *-- HingeJoint
    ParallelPhysicsWorld *-- ConeTwistJoint
    ParallelPhysicsWorld *-- SliderJoint
    ParallelPhysicsWorld *-- SixDofJoint
```

### 10.2 Round-7 4-Wave Shifted 2×2 Spatial Decomposition Diagram

The diagram below illustrates how `SpatialSubdomainSplitter::routeContactsAndBuildTasks` assigns every adjacent-cell contact pair `(gxA, gyA) <-> (gxB, gyB)` with `|gxA - gxB| <= 1` and `|gyA - gyB| <= 1` into 4 completely disjoint spatial waves — guaranteeing that no two blocks in the same wave ever touch the same `SolverBodyVel` cache line:

```text
Cell Grid (nx=4, ny=4), Morton-grouped into Wave-0 2x2 blocks, each cell padded to 128 B:

       gx=0       gx=1   |   gx=2       gx=3
    +----------+----------+----------+----------+
gy=0| Cell 0   | Cell 1   | Cell 4   | Cell 5   |  Wave 0 blocks (offset 0,0):
    |  (0,0)   |  (1,0)   |  (2,0)   |  (3,0)   |    B0={0,1,2,3}, B1={4,5,6,7}
    +--- W0 ---+--- W0 ---+--- W0 ---+--- W0 ---+    B2={8,9,10,11}, B3={12,13,14,15}
gy=1| Cell 2   | Cell 3   | Cell 6   | Cell 7   |  (Owns ALL cell interiors, all
    |  (0,1)   |  (1,1)   |  (2,1)   |  (3,1)   |   even X/Y seams, and all dyn-static!)
    +==========+==========+==========+==========+
gy=2| Cell 8   | Cell 9   | Cell 12  | Cell 13  |  Wave 1 blocks (offset 1,0):
    |  (0,2)   |  (1,2)   |  (2,2)   |  (3,2)   |    Spans odd-X seams: (1<->2)
    +--- W0 ---+--- W0 ---+--- W0 ---+--- W0 ---+    Blocks: {1,4,3,6} and {9,12,11,14}
gy=3| Cell 10  | Cell 11  | Cell 14  | Cell 15  |
    |  (0,3)   |  (1,3)   |  (2,3)   |  (3,3)   |  Wave 2 blocks (offset 0,1):
    +----------+----------+----------+----------+    Spans odd-Y seams: (1<->2 in Y)
                                                     Blocks: {2,3,8,9} and {6,7,12,13}
    Routing formula for dynamic pair (a, b):
      minX = min(gxA, gxB), maxX = max(gxA, gxB)   Wave 3 blocks (offset 1,1):
      minY = min(gyA, gyB), maxY = max(gyA, gyB)     Spans odd-X AND odd-Y corner diagonal
      if (maxX-minX > 1 || maxY-minY > 1)            Block: {3,6,9,12} (1 corner seam!)
          -> kResidualTag (32-color fallback)
      oddX = (maxX > minX) && ((minX & 1) != 0)    Cache-line isolation guarantee:
      oddY = (maxY > minY) && ((minY & 1) != 0)      Each Cell k starts at 4-slot (128 B)
      wave = (oddX ? 1 : 0) | (oddY ? 2 : 0)         aligned SolverBodyVel offset -> ZERO
      bx = minX >> 1, by = minY >> 1                 cross-core false sharing in ALL waves!
```

**16-Slot Streaming 4-Wide NEON Packer (`buildTaskLocal`) Mechanics:**
Inside each disjoint 2×2 block task, contacts are sorted ascending by `min(posZ[a], posZ[b])`, then streamed through 16 open `BatchSlot` accumulators (`openSlots[0..15]`):
1. Compute `forbidden = (dynA ? bodySlotMask[a] : 0) | (dynB ? bodySlotMask[b] : 0)`.
2. Compute `avail = uint16_t(~forbidden)`.
3. Prefer partially-filled open slots first (`pref = avail & nonEmptyMask`) to maximize 4-lane completion speed while preserving bottom-to-top Gauss-Seidel ordering: `s = countr_zero(pref ? pref : avail)`.
4. If `avail == 0` (ultra-rare hub body occupying all 16 open slots), flush the slot with the highest `laneCount` (`bestS`), freeing its bit immediately.
5. Append contact to `openSlots[s]`, set bit `1 << s` on `bodySlotMask[a]` and `bodySlotMask[b]`, record body indices in `openBodies[s][0..7]`.
6. When `openSlots[s].laneCount == 4`, immediately flush `openSlots[s]` to `localSlots` and clear bit `1 << s` on only the `<= 8` recorded bodies (`O(1)` cleanup, zero `memset`).

### 10.3 Active-Edge Dihedral Classification & Voronoi Normal Clamp Diagram

```text
   (A) Flat / Concave Internal Seam (INACTIVE EDGE)      (B) Convex Ridge / Step (ACTIVE EDGE)
            
         Sphere traveling --->                                 Sphere traveling --->
              .---.                                                 .---.
             /  C  \                                               /  C  \
            |   |   |                                             |    \  |
             \  v  /                                               \    v/
       =======*===========*=======                           =======*====*
         Tri0 | n_face    | Tri1                               Tri0 |     \  Tri1
         n0^  | (clamped) |  ^n1                               n0^  |      \  ^n1
                                                                    |       \
   RAW (clamp=false): closestPointOnTriangle                  Convex edge activeMask bit = 1:
     hits Edge01 -> raw normal tilts backward!                  closestPointOnTriangle hits
     Injects phantom upward & backward impulse!                 Edge01 -> normal smoothly
                                                                interpolates over ridge!
   ACTIVE-EDGE (clamp=true):
     cos(n0,n1) >= 0.9995 (Flat) OR h > 1e-5 m (Concave)
     -> activeMask bit = 0 -> Voronoi clamp forces:
        normal = tri.faceNormal()
        depth  = radiusM - dot(C - v0, nFace)
        clampedToFace = true  (0.000 m/s ghost spike!)
```

### 10.4 Polyhedral Archimedes Buoyancy Clipping Cases (`computePolyhedralBuoyancy`)

Every outward CCW triangle `(w0, w1, w2)` of `PolyhedronHull` is classified by vertex heights $h_k = w_{k,z} - \eta(w_{k,x}, w_{k,y}, t)$ (`sub[k] = h[k] < 0`):

| Case (`nSub`) | Cyclic Rotation | Submerged Hull Triangles (`accumulateSubmergedHullFace`) | Waterplane Closure Cap (`accumulateTet`) | Drag Quadrature Points |
| :--- | :--- | :--- | :--- | :--- |
| **`0`** (all dry) | None | None (skipped) | None | `0` |
| **`1`** (1 vertex wet) | Rotate CCW so wet vertex is `i0` | 1 triangle: `(w[i0], p01, p02)` where `p0k = lerp(w[i0], w[ik], -h[i0]/(h[ik]-h[i0]))` | 1 cap tet: `(p02, p01, refPt)` (reverses waterline edge `p01->p02` to seal closed volume!) | `3` edge midpoints |
| **`2`** (2 vertices wet) | Rotate CCW so dry vertex is `i2` | 2 triangles: `(w[i0], w[i1], p12)` and `(w[i0], p12, p02)` | 1 cap tet: `(p02, p12, refPt)` | `6` edge midpoints (3 per tri) |
| **`3`** (all wet) | None | 1 triangle: `(w[0], w[1], w[2])` | None (completely submerged interior face) | `3` edge midpoints |

### 10.5 Exhaustive Field-by-Field Struct Reference Catalog

#### A. `ParallelSolver.hpp` Core Structures

| Struct | Complete Field List & Semantics |
| :--- | :--- |
| **`RigidContactEvent`** | `uint64_t bodyIdA`, `bodyIdB`; `V3 pointCm` (average contact point across manifold); `V3 normal` (B into A); `float normalImpulseNs` (sum of positive `lamN[0..pointCount-1]`); `float penetrationCm` (max `depthCm`) |
| **`IslandData`** | `uint64_t minBodyId`; `uint32_t bodyBegin, bodyEnd`, `contactBegin, contactEnd`, `jointBegin, jointEnd`; `bool hasActiveBody`; `bool isLarge` |
| **`IslandLink`** | `uint32_t bodyA = 0`, `bodyB = kWorldBodySlot` (8 B compact link stream for L1D routing) |
| **`ContactPointRow`** | `V3 pointWorldCm, localACm, localBCm, raM, rbM, rxnA, rxnB, wnA, wnB`; `float depthCm, leverDistM, invEffMassN, velocityBias, normalImpulse` |
| **`ContactConstraint`** | `uint32_t bodyA, bodyB, permBodyA, permBodyB`; `float invMassA, invMassB`; `uint64_t idA, idB`; `const WarmManifoldEntry* cachedWarm`; `V3 normal, t1, t2, rxt1A/B, wt1A/B, rxt2A/B, wt2A/B, wTwistA/B`; `float friction, restitution, invEffMassT1/T2/Twist, tangentImpulse1/2, twistImpulse`; `uint32_t pointCount`; `uint8_t isBoxFace, reuseAge`; `ContactPointRow points[4]` |
| **`NarrowContactHit`** | Trivially copyable (~224 B): `uint32_t bodyA, bodyB`; `uint64_t idA, idB`; `const WarmManifoldEntry* cachedWarm`; `Vec3P normal`; `float friction, restitution`; `uint32_t pointCount`; `uint8_t isBoxFace, reuseAge`; `Vec3P pointWorldCm[4], localACm[4], localBCm[4]`; `float depthCm[4]` |
| **`WarmManifoldEntry`** | `uint64_t idA, idB`; `V4 lastRotA, lastRotB`; `Vec3P lastPosACm, lastPosBCm, localNormalA`; `uint32_t count`; `uint8_t isBoxFace, reuseAge`; `Vec3P localACm[4], localBCm[4]`; `float normalImpulse[4], tangentImpulse1, tangentImpulse2, twistImpulse` |
| **`SolvedImpulse`** | `float lamN[4]`, `lamT1`, `lamT2`, `lamTwist` (28 B write-out record from NEON/scalar solve) |
| **`SolverPhaseTimingUs`** | `double broadphaseUs, narrowphaseUs, islandUs, splitUs, solveUs, integrateUs, warmCacheUs` |
| **`SolverTelemetry`** | `uint32_t islandCount, largeIslandCount, contactManifoldCount, neonBatchesSolved, activeBodyCount, sleepingBodyCount`; `SolverPhaseTimingUs timingUs` |
| **`SubdomainPlan`** | `uint32_t nx, ny, dummySlot, totalPermSlots`; `bool islandHasAnisotropic`; `uint32_t waveTaskBegin/End[4]`, `numActiveSpatialWaves`, `activeSpatialWaves[4]`; `uint32_t numResidualColors`, `residualColors[32]`, `resBatchBegin/End[32]`, `resScalarBegin/End[32]`, `resJointBegin/End[32]`; `uint32_t tailContactBegin/End`, `tailJointBegin/End`, `spatialTotalBatches/Scalar`, `resTotalBatches/Scalar`, `totalBatches/Scalar` |

#### B. `Joints.hpp` Complete Configuration, Warm-Start & Telemetry Fields

| Joint Struct | Authored Config Fields | Persistent Warm-Start & Readout Telemetry | Prepared Per-Step Internals |
| :--- | :--- | :--- | :--- |
| **`HingeJoint`** | `id`, `bodyA`, `bodyB`, `localAnchorACm`, `localAnchorBCm`, `localAxisA/B` (`{0,0,1}`), `localRefA/B` (`{1,0,0}`), `erp` (`0.2`), `cfm` (`0`), `compliance` (`0`), `enableLimits` (`false`), `minAngleRad` (`-pi`), `maxAngleRad` (`+pi`), `motor` (`MotorConfig`), `breakImpulseNs` (`0`), `breakTorqueNms` (`0`), `collideConnected` (`false`), `broken` (`false`) | `anchorImpulseNs` (`V3`), `alignImpulse[2]`, `limitImpulse`, `motorImpulse`, **`currentAngleRad`** (live hinge angle readout) | `raM`, `rbM`, `anchorBiasMps`, `anchorSolver` (`Block3x3LDLT`), `anchorGamma`, `worldAxis`, `alignAxis[2]`, `alignEffMass[2]`, `alignBias[2]`, `limitState` (`-1/0/+1`), `limitEffMass`, `limitBias`, `motorRow` |
| **`ConeTwistJoint`** | `id`, `bodyA`, `bodyB`, `localAnchorACm`, `localAnchorBCm`, `localFrameA/B` (`identity`), `erp` (`0.2`), `cfm` (`0`), `compliance` (`0`), `enableSwingLimit` (`true`), `swingLimitYRad` (`0.7`), `swingLimitZRad` (`0.7`), `enableTwistLimit` (`true`), `twistMinRad` (`-0.5`), `twistMaxRad` (`+0.5`), `enableMotor` (`false`), `targetRelRot` (`identity`), `motorStiffness` (`0`), `motorDamping` (`0`), `maxMotorTorqueNm` (`0`), `breakImpulseNs`, `breakTorqueNms`, `collideConnected`, `broken` | `anchorImpulseNs` (`V3`), `swingImpulse`, `twistImpulse`, `motorImpulse` (`V3`), **`currentSwingYRad`**, **`currentSwingZRad`**, **`currentTwistRad`** | `raM`, `rbM`, `anchorBiasMps`, `anchorSolver` (`Block3x3LDLT`), `gamma`, `swingActive`, `swingAxisWorld`, `swingEffMass`, `swingBias`, `twistState`, `twistAxisWorld`, `twistEffMass`, `twistBias`, `motorAxes[3]`, `motorRows[3]` |
| **`SliderJoint`** | `id`, `bodyA`, `bodyB`, `localAnchorACm`, `localAnchorBCm`, `localAxisA` (`{1,0,0}`), `localFrameA/B` (`identity`), `erp` (`0.2`), `cfm` (`0`), `compliance` (`0`), `enableLimits` (`false`), `minDistM` (`-1`), `maxDistM` (`+1`), `motor` (`MotorConfig`), `breakImpulseNs`, `breakTorqueNms`, `collideConnected`, `broken` | `perpImpulse[2]`, `rotImpulseNms` (`V3`), `limitImpulse`, `motorImpulse`, **`currentDistM`** (signed slide distance in metres) | `raM`, `rbM`, `slideAxis`, `perpAxis[2]`, `perpEffMass[2]`, `perpBias[2]`, `gamma`, `rotSolver` (`Block3x3LDLT`), `rotBiasRadS`, `limitState`, `limitEffMass`, `limitBias`, `motorRow` |
| **`SixDofJoint`** | `id`, `bodyA`, `bodyB`, `localAnchorACm`, `localAnchorBCm`, `localFrameA/B` (`identity`), `linear[3]` (`SixDofAxisConfig`), `angular[3]` (`SixDofAxisConfig`), `erp` (`0.2`), `cfm` (`0`), `compliance` (`0`), `breakImpulseNs`, `breakTorqueNms`, `collideConnected`, `broken` | `linImpulseNs` (`V3`), `linMotorImpulseNs` (`V3`), `angImpulseNms` (`V3`), `angMotorImpulseNms` (`V3`) | `raM`, `rbM`, `axes[3]`, `gamma`, `allLinLocked`, `linBlock`, `linBlockBias`, `allAngLocked`, `angBlock`, `angBlockBias`, `linLimitState/EffMass/Bias[3]`, `linMotorRows[3]`, `angLimitState/EffMass/Bias[3]`, `angMotorRows[3]` |

#### C. Frontier Descriptor & Result Structures (`Featherstone`, `TgsSoftCcd`, `MeshSdfBuoyancy`)

| Struct | Complete Field List & Semantics |
| :--- | :--- |
| **`ArticulationLinkDesc`** | `int32_t parentLocalIndex = -1`; `ArticulationJointType jointType = Revolute`; `Vec3d parentToJointPosM`; `Quatd parentToJointRot`; `Vec3d jointAxis = {0,1,0}`; `double massKg = 1.0`; `Vec3d comLocalM`; `std::array<double,6> inertiaComKgM2` (`[Ixx,Ixy,Ixz,Iyy,Iyz,Izz]`); `bool hasLimits`, `double qMin = -pi, qMax = +pi`; `bool hasMotor`, `double motorKp, motorKd, motorMaxTorque, motorTargetQ, motorTargetQd`, `Quatd motorTargetQuat`; `double armature = 0.0`; `double initialQ, initialQd`; `Vec3d initialBasePosM`; `Quatd initialQuat` |
| **`ArticulationSpan`** | `uint32_t linkBegin, linkCount, coordBegin, coordCount, dofBegin, dofCount, sphericalTargetBegin, sphericalTargetCount` |
| **`TgsBodyDesc`** | `uint64_t id = 0`; `ConvexShape shape = Box(25,25,25)`; `V3 positionCm`, `V4 rotation = identity`, `V3 velocityMps`, `V3 angularVelocityRadS`; `float densityKgM3 = 1000`, `explicitMassKg = 0`; `V3 explicitLocalInertiaDiag` (overrides tensor when all 3 components `> 0`); `float friction = 0.6`, `restitution = 0`; `uint32_t layerMask = bodyGroup`, `collisionGroup = 0`; `bool isStatic = false, isKinematic = false, enableCcd = true` |
| **`TgsContactPoint`** | `uint64_t cacheKey`; `V3 localAnchorAM, localAnchorBM, rAM, rBM`; `float separationM` (`< 0` penetrating, `> 0` speculative); `float effMassN, effMassT0, effMassT1, normalImpulse, tangentImpulse0, tangentImpulse1, restitutionVel` |
| **`TgsStepStats`** | `uint32_t activeBodies, sleepingBodies, activeIslands, sleepingIslands, manifoldCount, contactPointCount, ccdBodiesProcessed, ccdHits` |
| **`SolverSnapshot`** / **`SolverDeltaSnapshot`** | `SolverSnapshot`: `uint64_t tick`, `uint32_t bodyCount, warmCount, activeIslands, sleepingIslands`, `std::vector<std::byte> bytes` (`byteSize()`). `SolverDeltaSnapshot`: `tick, bodyCount, changedBodyCount, warmCount`, `changedIndices`, `changedBodyBytes`, `warmEntries` |
| **`MeshContactPoint`** | `V3 pointM, normal`; `float depthM`; `uint32_t triangleIndex`; `uint8_t featureType` (`0=face, 1=edge, 2=vertex`); `bool clampedToFace` |
| **`SdfContactPoint`** | `V3 pointM, normal`; `float depthM, contactAreaM2` |
| **`PolyhedronHull`** | `std::vector<V3> verticesM`; `std::vector<std::array<uint32_t, 3>> triangles` (CCW outward); `float totalVolumeM3, totalSurfaceAreaM2`; `recomputeTotals()`, `PolyhedronHull::makeBox(V3 halfM)` |
| **`DynamicWaveField`** | `float meanWaterLevelZM = 0`, `waveAmplitudeM = 0`, `waveNumberX = 0.8`, `waveNumberY = 0.3`, `waveFreqRadS = 2.0`; `V3 currentVelocityMps`; `float fluidDensityKgM3 = 1000`; `waveHeightM(x, y, t)`, `currentAt(x, y, z, t)` |
| **`BuoyancyResult`** | `float submergedVolumeM3, submergedFraction, submergedAreaM2`; `V3 centerOfBuoyancyWorldM, buoyancyForceN, buoyancyTorqueNm, dragForceN, dragTorqueNm, totalForceN, totalTorqueNm`; `float addedMassKg, addedInertiaKgM2` |

### 10.6 Cross-Solver Coupling Pattern (Featherstone Crane ↔ ParallelPhysicsWorld Rigid Environment)

When an articulated machine simulated in `FeatherstoneArticulationWorld` (metres) must interact two-way with free rigid debris or walls in `ParallelPhysicsWorld` (centimetres):

1. **Forward Kinematic Proxy Sync (`Featherstone -> ParallelPhysicsWorld`):** Before `parallelWorld.step(dt)`, mirror each colliding articulation link's `LinkWorldState` (`pos * 100.f` to cm, `rot`, `linVel`, `angVel`) into a kinematic proxy body in `ParallelPhysicsWorld` via `parallelWorld.setBodyKinematic(proxySlot, posCm, rot, linVelMps, angVelRadS)`.
2. **Step Rigid World (`ParallelPhysicsWorld::step`):** Free boxes/debris collide cleanly against the driven kinematic crane payload, emitting `RigidContactEvent` entries in `parallelWorld.contactEvents()`.
3. **Two-Way Reaction Impulse Feedback (`ParallelPhysicsWorld -> Featherstone`):** For every `RigidContactEvent` touching `proxyId`, inject the opposite reaction impulse back into `FeatherstoneArticulationWorld` via `applyWorldImpulseAtPoint(artIdx, localLink, reactionImpulseNs, hitPointM)` (converting `ev.pointCm * 0.01f` to metres and negating `ev.normal * ev.normalImpulseNs` when proxy is body A, or keeping sign when proxy is body B).
4. **Step Articulation (`FeatherstoneArticulationWorld::step`):** The entire 1,000:1 crane boom and cable recoil dynamically in $O(N)$ with exact `0.000000 m` joint separation!

### 10.7 Cross-Engine Feature & Determinism Verification Matrix

| Capability | `ParallelPhysicsWorld` | `TgsSoftCcdSolver` | `FeatherstoneArticulationWorld` |
| :--- | :--- | :--- | :--- |
| **Determinism Verification API** | `digest()` (FNV-1a, `-0.0f` canonicalized) | `computeStateHash64()` + `memcmp == 0` snapshot replay | `computeStateHash64()` (raw `q_`, `qd_`, `worldState_` bits) |
| **Multi-Core Thread Parity** | `1T == 4T == ... == 18T` exact | `1T == 18T` exact | `1T == 18T` exact |
| **Maximal Joints (`Joints.hpp`)** | Built-in (`Hinge`, `ConeTwist`, `Slider`, `SixDof`) | Not integrated (contact-only rigid world) | Replaced by exact reduced-coordinate joints (`Fixed`, `Revolute`, `Prismatic`, `Spherical`, `FloatingBase`) |
| **`CompoundShape` Support** | Native (`addCompoundBody`, parallel-axis inertia) | Single `ConvexShape` per body | Per-link inertia tensor (`inertiaComKgM2` + `comLocalM`) |
| **Continuous Collision Detection** | Discrete + fat-AABB broadphase | Integrated Speculative + Swept Bilateral TOI CCD (`200 m/s` vs `2 cm`) | External contact impulse injection (`applyWorldImpulseAtPoint`) |
| **Implicit Gyroscopic Torque** | 1-step Catto Newton + exact `|L|` sphere projection | Multi-iter FP64 Newton (`theta=0.5` midpoint or `1.0` Euler) | Exact 6D spatial Coriolis/centrifugal term `v x* (I*v)` in FP64 |
| **Rollback Snapshot Support** | External state serialization | Built-in `< 20 µs` zero-alloc `SolverSnapshot` & `SolverDeltaSnapshot` | Compact flat `q_`/`qd_` `double` spans |
| **Sleeping Overhead** | O(1) island skip + exact topology reuse | `0 µs` sleeping islands + 1-tick AABB flood-wake | Always-active tree (fast `O(N)` per articulation) |

### 10.8 ARM64 NEON Register Residency Budget & Verification Suite Mapping

#### ARM64 32×128-Bit Vector Register Map (`solveManifoldBatch4NEON` — Zero Stack Spills!)
ARM64 exposes 32 architectural 128-bit SIMD registers (`v0`–`v31`). `solveManifoldBatch4NEON` deliberately keeps all 12 body velocity lanes live across all 1..4 contact points, 2D centroid friction, and twist friction while eliminating register spills through scoped normal/tangent loads and the scalar `vRelN`/`dSumN` projection optimization:

```text
+======================================================================================+
| solveManifoldBatch4NEON Live 128-Bit Vector Register Allocation (Isotropic Fast Path)|
+--------------------------------------------------------------------------------------+
| v0 .. v5   (6 regs): Body A live state   -> v_vAx, v_vAy, v_vAz, v_wAx, v_wAy, v_wAz |
| v6 .. v11  (6 regs): Body B live state   -> v_vBx, v_vBy, v_vBz, v_wBx, v_wBy, v_wBz |
| v12 .. v14 (3 regs): Normal-loop accum   -> vRelN, dSumN, sumN                       |
| v15        (1 reg) : Twist lever accum   -> sumLeverN (only when maxPts > 1)         |
| v16 .. v19 (4 regs): Shared constants    -> zero, invMassSum, iA, iB                 |
| v20 .. v25 (6 regs): Point Jacobians     -> rxnAx/y/z, rxnBx/y/z (loaded once/point, |
|                                             reused for both vn dot & wA/wB update!)  |
| v26 .. v31 (6 regs): Scratch temps       -> vnA, vnB, oldN, nextN, dN, wDA/wDB       |
+--------------------------------------------------------------------------------------+
| PEAK LIVE = 32 / 32 ARM64 Q-registers -> ZERO stack spills inside the 10-iter loop!  |
| After the point loop, v12 (vRelN), v17 (invMassSum), and v20..v31 are immediately    |
| recycled for the single batched dSumN linear apply, 2D Coulomb friction cone, and    |
| torsional twist solve — keeping memory traffic strictly sequential L1D streaming.    |
+======================================================================================+
```

#### Verification & Regression Test Harness Mapping
Every invariant documented in this manual is directly verified by the engine's automated test suites:

| Verification Suite | Entry Function | Verified Physical & Engineering Invariants |
| :--- | :--- | :--- |
| **`tests/JoltPhysicsUpgradeTest.cpp`** | `testArticulatedJoints()` | Exact `Block3x3LDLT` stability, `HingeJoint` limits & PD motor, `ConeTwistJoint` elliptical swing cone + spherical motor, `SliderJoint` prismatic limits, `SixDofJoint` locked/limited/motorized & break thresholds |
| **`tests/JoltPhysicsUpgradeTest.cpp`** | `testParallelSolver512BodyStackAndGyro()` | 512-body stack stability, implicit gyroscopic torque conservation, `1T == NT` `digest()` bitwise parity, `SpatialSubdomainSplitter` large-island solving |
| **`tests/FrontierRigidPhysicsTest.cpp`** | `testConfigs(...)` | Strict `schema_version: 1` JSON config load, default validation, override propagation, and range rejection for `featherstone_articulation_config.json`, `tgs_soft_ccd_solver_config.json`, and `mesh_sdf_buoyancy_collider_config.json` |
| **`tests/FrontierRigidPhysicsTest.cpp`** | `testFeatherstoneArticulation(...)` | Exact `0.000000 m` joint separation at `>= 1,000:1` mass ratios, `ABA(q, qd, RNEA(q, qd, qdd*)) == qdd*` round-trip, RK4 energy conservation, implicit PD motors, `applyWorldImpulseAtPoint`, `< 256 B/link`, `1T == 18T` parity |
| **`tests/FrontierRigidPhysicsTest.cpp`** | `testTgsSoftCcdSolver(...)` | 24-box tower zero-jitter stability, Dzhanibekov intermediate-axis flip energy conservation vs explicit-Euler negative control, `200 m/s` vs `2 cm` wall `0%` tunneling TOI CCD, island sleeping & 1-tick flood-wake, `< 20 µs` bit-exact rollback snapshot (`memcmp == 0`), `1T == 18T` parity |
| **`tests/FrontierRigidPhysicsTest.cpp`** | `testMeshSdfBuoyancy(...)` | `ActiveEdgeTriMesh` ghost-collision elimination (`clampedToFace == true`) vs raw negative control (`useActiveEdgeClamping = false`), `VolumetricSdfField` overhang & live `carveSphere` crater contacts, `computePolyhedralBuoyancy` Archimedes volume accuracy, wave righting torque, hydrodynamic drag & added mass |
| **`tests/FrontierRigidPhysicsTest.cpp`** | `printAndVerifyScorecard(...)` | End-to-end Apple M5 Max 18-core throughput & `>= 15×` memory advantage scorecard vs UE 5.9 Chaos |
