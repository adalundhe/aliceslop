# OrraMetal Next-Gen Physics Depth & Breadth Reference Manual (`Physics/FrontierNext`)

> **Scope:** Authoritative engine engineering manual for all **14 Next-Gen Physics Waves A–C subsystems** under `OrraMetal/Engine/Physics/FrontierNext/` (`namespace engine::physics::frontier`), their **8 Apple Silicon Metal 3.1 GPU runners**, compile-time-verified cross-ABI POD layouts, strict mirrored JSON configuration schemas, and zero-overhead opt-in integration + sign-correct gravity propagation in `PhysicsStudio`.
>
> **Core Coordinate & Engineering Invariants:**
> - **Coordinate System & Units:** Right-handed Z-up SI units (`m`, `kg`, `s`, `N`, `Pa`, `K`, `rad`, `V`, `A`, `T`). World gravity vector points along `-Z` (`(0, 0, -g)`).
> - **Single-Source Dual-Target ABI:** Shared `*.h` headers compile cleanly under C++20 (`-std=c++20 -Wall -Wextra -Werror`), Objective-C++ (`-x objective-c++ -std=c++20 -fobjc-arc -Wall -Wextra -Werror`), and Metal 3.1 (`-std=metal3.1 -fmetal-math-mode=safe -Wall -Werror`) with `_Pragma("clang fp contract(off)")` deterministic parity and `static_assert(sizeof(...))` + `alignof(...)` ABI contracts.
> - **Zero Steady-State Heap Allocations & Zero-Overhead Disabled Path:** All 14 solvers pre-allocate fixed-capacity working buffers during `configure(...)` / `initialize(...)` / `init(...)`, allocate `0 B` when `cfg.enabled == false`, and perform zero dynamic allocations in steady-state stepping.
>
> **Authoritative Source Files:**
> - **Wave A (Depth — Contact, Coupling, Symplectic Precision & Large-World GPU):**
>   - [IpcBarrierContactSolver.h](../../../Physics/FrontierNext/IpcBarrierContactSolver.h), [IpcBarrierContactSolver.hpp](../../../Physics/FrontierNext/IpcBarrierContactSolver.hpp), [IpcBarrierContactSolver.metal](../../../Physics/FrontierNext/IpcBarrierContactSolver.metal), [ipc_barrier_contact_solver_config.json](../../../Config/Physics/FrontierNext/ipc_barrier_contact_solver_config.json)
>   - [UnifiedMultiphysicsCouplerAndTribology.h](../../../Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology.h), [UnifiedMultiphysicsCouplerAndTribology.hpp](../../../Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology.hpp), [UnifiedMultiphysicsCouplerAndTribology.metal](../../../Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology.metal), [unified_multiphysics_coupler_and_tribology_config.json](../../../Config/Physics/FrontierNext/unified_multiphysics_coupler_and_tribology_config.json)
>   - [ExactIslandAndSymplecticSolver.h](../../../Physics/FrontierNext/ExactIslandAndSymplecticSolver.h), [ExactIslandAndSymplecticSolver.hpp](../../../Physics/FrontierNext/ExactIslandAndSymplecticSolver.hpp), [exact_island_and_symplectic_solver_config.json](../../../Config/Physics/FrontierNext/exact_island_and_symplectic_solver_config.json)
>   - [DeterministicLargeWorldGpuPhysics.h](../../../Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.h), [DeterministicLargeWorldGpuPhysics.hpp](../../../Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.hpp), [DeterministicLargeWorldGpuPhysics.metal](../../../Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.metal), [deterministic_large_world_gpu_physics_config.json](../../../Config/Physics/FrontierNext/deterministic_large_world_gpu_physics_config.json)
> - **Wave B (Deformables, Differentiable Adjoints, Vibro-Acoustics, Granular, Aero & Naval):**
>   - [HyperelasticFemAndDynamicSlicing.h](../../../Physics/FrontierNext/HyperelasticFemAndDynamicSlicing.h), [HyperelasticFemAndDynamicSlicing.hpp](../../../Physics/FrontierNext/HyperelasticFemAndDynamicSlicing.hpp), [HyperelasticFemAndDynamicSlicing.metal](../../../Physics/FrontierNext/HyperelasticFemAndDynamicSlicing.metal), [hyperelastic_fem_and_dynamic_slicing_config.json](../../../Config/Physics/FrontierNext/hyperelastic_fem_and_dynamic_slicing_config.json)
>   - [DifferentiablePhysicsEngine.h](../../../Physics/FrontierNext/DifferentiablePhysicsEngine.h), [DifferentiablePhysicsEngine.hpp](../../../Physics/FrontierNext/DifferentiablePhysicsEngine.hpp), [differentiable_physics_engine_config.json](../../../Config/Physics/FrontierNext/differentiable_physics_engine_config.json)
>   - [ModalVibroAcoustics.h](../../../Physics/FrontierNext/ModalVibroAcoustics.h), [ModalVibroAcoustics.hpp](../../../Physics/FrontierNext/ModalVibroAcoustics.hpp), [ModalVibroAcoustics.metal](../../../Physics/FrontierNext/ModalVibroAcoustics.metal), [modal_vibro_acoustics_config.json](../../../Config/Physics/FrontierNext/modal_vibro_acoustics_config.json)
>   - [GranularAndTerramechanicsEngine.h](../../../Physics/FrontierNext/GranularAndTerramechanicsEngine.h), [GranularAndTerramechanicsEngine.hpp](../../../Physics/FrontierNext/GranularAndTerramechanicsEngine.hpp), [GranularAndTerramechanicsEngine.metal](../../../Physics/FrontierNext/GranularAndTerramechanicsEngine.metal), [granular_and_terramechanics_engine_config.json](../../../Config/Physics/FrontierNext/granular_and_terramechanics_engine_config.json)
>   - [FlightAndAeroSurfacePhysics.h](../../../Physics/FrontierNext/FlightAndAeroSurfacePhysics.h), [FlightAndAeroSurfacePhysics.hpp](../../../Physics/FrontierNext/FlightAndAeroSurfacePhysics.hpp), [flight_and_aero_surface_physics_config.json](../../../Config/Physics/FrontierNext/flight_and_aero_surface_physics_config.json)
>   - [NavalAndSubmergedHydrodynamics.h](../../../Physics/FrontierNext/NavalAndSubmergedHydrodynamics.h), [NavalAndSubmergedHydrodynamics.hpp](../../../Physics/FrontierNext/NavalAndSubmergedHydrodynamics.hpp), [NavalAndSubmergedHydrodynamics.metal](../../../Physics/FrontierNext/NavalAndSubmergedHydrodynamics.metal), [naval_and_submerged_hydrodynamics_config.json](../../../Config/Physics/FrontierNext/naval_and_submerged_hydrodynamics_config.json)
> - **Wave C (Thermodynamics, Electromechanics, Interactive Bio/Blade & Non-Euclidean):**
>   - [ThermodynamicsAndFirePropagation.h](../../../Physics/FrontierNext/ThermodynamicsAndFirePropagation.h), [ThermodynamicsAndFirePropagation.hpp](../../../Physics/FrontierNext/ThermodynamicsAndFirePropagation.hpp), [ThermodynamicsAndFirePropagation.metal](../../../Physics/FrontierNext/ThermodynamicsAndFirePropagation.metal), [thermodynamics_and_fire_propagation_config.json](../../../Config/Physics/FrontierNext/thermodynamics_and_fire_propagation_config.json)
>   - [ElectromechanicsAndCircuitPhysics.h](../../../Physics/FrontierNext/ElectromechanicsAndCircuitPhysics.h), [ElectromechanicsAndCircuitPhysics.hpp](../../../Physics/FrontierNext/ElectromechanicsAndCircuitPhysics.hpp), [electromechanics_and_circuit_physics_config.json](../../../Config/Physics/FrontierNext/electromechanics_and_circuit_physics_config.json)
>   - [InteractiveBioAndSlicingPhysics.h](../../../Physics/FrontierNext/InteractiveBioAndSlicingPhysics.h), [InteractiveBioAndSlicingPhysics.hpp](../../../Physics/FrontierNext/InteractiveBioAndSlicingPhysics.hpp), [interactive_bio_and_slicing_physics_config.json](../../../Config/Physics/FrontierNext/interactive_bio_and_slicing_physics_config.json)
>   - [NonEuclideanAndMultiFramePhysics.h](../../../Physics/FrontierNext/NonEuclideanAndMultiFramePhysics.h), [NonEuclideanAndMultiFramePhysics.hpp](../../../Physics/FrontierNext/NonEuclideanAndMultiFramePhysics.hpp), [non_euclidean_and_multi_frame_physics_config.json](../../../Config/Physics/FrontierNext/non_euclidean_and_multi_frame_physics_config.json)
> - **Studio API & Field Coupling:**
>   - [PhysicsStudio.hpp](../../../API/PhysicsStudio.hpp), [physics_studio_config.json](../../../Config/API/physics_studio_config.json), [PhysicalFieldBus.h](../../../Core/PhysicalFieldBus.h)

---

## Table of Contents

1. [Architecture Overview, Subsystem Taxonomy & Cross-Domain Coupling](#1-architecture-overview-subsystem-taxonomy--cross-domain-coupling)
2. [Wave A — Depth: IPC Barriers, Multiphysics Schur Coupling, Symplectic Islands & Deterministic Large-World GPU](#2-wave-a--depth-ipc-barriers-multiphysics-schur-coupling-symplectic-islands--deterministic-large-world-gpu)
3. [Wave B — Deformables, Differentiable Physics, Vibro-Acoustics, Granular, Flight & Naval](#3-wave-b--deformables-differentiable-physics-vibro-acoustics-granular-flight--naval)
4. [Wave C — Thermodynamics & Fire, Electromechanics, Interactive Bio/Blade & Non-Euclidean Worlds](#4-wave-c--thermodynamics--fire-electromechanics-interactive-bioblade--non-euclidean-worlds)
5. [The 8 Apple Silicon Metal 3.1 GPU Runners & Compute Kernel Inventory](#5-the-8-apple-silicon-metal-31-gpu-runners--compute-kernel-inventory)
6. [`PhysicsStudio` Zero-Overhead Opt-In Wiring, Sign-Correct Gravity Propagation & Mirrored Configs](#6-physicsstudio-zero-overhead-opt-in-wiring-sign-correct-gravity-propagation--mirrored-configs)
7. [Verification Suites & Commands](#7-verification-suites--commands)

---

## 1. Architecture Overview, Subsystem Taxonomy & Cross-Domain Coupling

`Physics/FrontierNext` expands OrraMetal's foundational rigid, collision, fluid, and continuum stack ([RigidSolverJointsAndArticulations.md](../Rigid/RigidSolverJointsAndArticulations.md), [CollisionBroadphaseSatAndGpuLbvh.md](../Collision/CollisionBroadphaseSatAndGpuLbvh.md), [ContinuumSoftBodyAndAero.md](../Frontier/ContinuumSoftBodyAndAero.md), [FluidsThermoAndSparseVdb.md](../Fluids/FluidsThermoAndSparseVdb.md)) along two axes:
- **Wave A (Solver Depth):** Intersection-free IPC barrier contact, monolithic 7-domain Schur-complement multiphysics coupling + 6-DOF tribology, FP64 symplectic SO(3) / pivoted-LDL exact islands, and zero-CPU-roundtrip deterministic large-world GPU rigid dynamics.
- **Waves B & C (Physical Breadth):** Hyperelastic/elastoplastic FEM with topological slicing, reverse-mode differentiable physics, modal vibro-acoustics, granular terramechanics, 6-DOF flight/BEMT/aero-cloth, naval hydrodynamics & flooding, 3D voxel combustion & backdraft thermodynamics, electromechanics & circuits, anatomical tendon grasping & blade mechanics, and non-Euclidean multi-frame / portal / time-dilation physics.

```mermaid
flowchart LR
    subgraph Studio["PhysicsStudio (Zero-Overhead Opt-In + Gravity Sign Routing)"]
        PS["PhysicsStudio + PhysicalFieldBus"]
    end

    subgraph WaveA["Wave A: Depth (4 Subsystems, 3 Metal GPU Runners)"]
        IPC["IpcBarrierContactSolver (CCD + C2 Barrier + GPU)"]
        SCH["UnifiedMultiphysicsCouplerAndTribology (7-Domain Schur + 6-DOF Tribology + GPU)"]
        EXA["ExactIslandAndSymplecticSolver (FP64 SO(3) Midpoint + Pivoted LDL^T)"]
        LWG["DeterministicLargeWorldGpuPhysics (FP64/int64 Sector + 28-Kernel GPU)"]
    end

    subgraph WaveB["Wave B: Deformable / Diff / Audio / Granular / Aero / Naval (6 Subsystems, 4 Metal GPU Runners)"]
        FEM["HyperelasticFemAndDynamicSlicing (SNH + HGO + Plasticity + Blade Slicer + GPU)"]
        DIF["DifferentiablePhysicsEngine (Zero-Alloc AdjointTape + Adam / L-BFGS)"]
        MOD["ModalVibroAcoustics (64 Modes/Body + Acoustic Shatter + GPU)"]
        GRN["GranularAndTerramechanicsEngine (Mohr-Coulomb + Bekker-Wong + GPU)"]
        FLT["FlightAndAeroSurfacePhysics (360-deg Polar + BEMT + AeroCloth)"]
        NAV["NavalAndSubmergedHydrodynamics (Archimedes/Planing + Kelvin Wake + Flooding + GPU)"]
    end

    subgraph WaveC["Wave C: Thermo / EM / Bio / Non-Euclidean (4 Subsystems, 1 Metal GPU Runner)"]
        THM["ThermodynamicsAndFirePropagation (3D Voxel Pyrolysis + Backdraft + GPU)"]
        ELM["ElectromechanicsAndCircuitPhysics (Dipoles + Wet Arcs + Hydraulics/Gears + Grid)"]
        BIO["InteractiveBioAndSlicingPhysics (5-Finger Tendon Grasp + Blade Mechanics)"]
        NEU["NonEuclideanAndMultiFramePhysics (Gravity Frames + Portals + Time Bubbles)"]
    end

    subgraph Shaders["Downstream Optical Coupling"]
        OPT["OrraShader Wave 4D: CrossPhysicsOpticCoupler (Temper / Photoelastic / Ripple / Corona)"]
    end

    PS --> WaveA
    PS --> WaveB
    PS --> WaveC
    THM -->|"Peak Temp / Dwell"| OPT
    FEM -->|"Principal Stress"| OPT
    MOD -->|"Modal Disp / Freq"| OPT
    ELM -->|"Electric Field / Breakdown"| OPT
    SCH <-->|"7-Domain Effective Compliance"| WaveB
```

### 1.1 Master 14-Subsystem Matrix

| Wave | Subsystem | Host Solver Class(es) | Metal 3.1 GPU Runner | Config Module (`Engine/Config/...`) |
| :---: | :--- | :--- | :--- | :--- |
| **A1** | `IpcBarrierContactSolver` | `IpcBarrierContactSolver` | `IpcBarrierGpuDispatcher` | `Physics/FrontierNext/IpcBarrierContactSolver` |
| **A2** | `UnifiedMultiphysicsCouplerAndTribology` | `UnifiedMultiphysicsCouplerAndTribology` | `UnifiedTribologyGpuDispatcher` | `Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology` |
| **A3** | `ExactIslandAndSymplecticSolver` | `ExactIslandAndSymplecticSolver` | *(CPU FP64 exact solver)* | `Physics/FrontierNext/ExactIslandAndSymplecticSolver` |
| **A4** | `DeterministicLargeWorldGpuPhysics` | `LargeWorldIslandController` | `DeterministicLargeWorldGpuRunner` | `Physics/FrontierNext/DeterministicLargeWorldGpuPhysics` |
| **B1** | `HyperelasticFemAndDynamicSlicing` | `HyperelasticFemSolver`, `SweptBladeSlicer` | `HyperelasticFemGpuRunner` | `Physics/FrontierNext/HyperelasticFemAndDynamicSlicing` |
| **B2** | `DifferentiablePhysicsEngine` | `DifferentiablePhysicsEngine`, `AdjointTape`, `DiffAdamOptimizer`, `DiffLbfgsOptimizer` | *(CPU FP64 reverse-mode adjoint)* | `Physics/FrontierNext/DifferentiablePhysicsEngine` |
| **B3** | `ModalVibroAcoustics` | `ModalVibroAcousticsEngine` | `ModalVibroAcousticsGpuRunner` | `Physics/FrontierNext/ModalVibroAcoustics` |
| **B4** | `GranularAndTerramechanicsEngine` | `GranularAndTerramechanicsEngine` | `GranularAndTerramechanicsGpuEngine` | `Physics/FrontierNext/GranularAndTerramechanicsEngine` |
| **B5** | `FlightAndAeroSurfacePhysics` | `FixedWingFlightSolver`, `RotorcraftBemtSolver`, `AeroClothPatchSolver` | *(CPU 6-DOF + BEMT + XPBD cloth)* | `Physics/FrontierNext/FlightAndAeroSurfacePhysics` |
| **B6** | `NavalAndSubmergedHydrodynamics` | `NavalAndSubmergedHydrodynamicsEngine` | `NavalAndSubmergedHydrodynamicsGpuEngine` | `Physics/FrontierNext/NavalAndSubmergedHydrodynamics` |
| **C1** | `ThermodynamicsAndFirePropagation` | `ThermodynamicsFireSolver` | `ThermodynamicsFireGpuRunner` | `Physics/FrontierNext/ThermodynamicsAndFirePropagation` |
| **C2** | `ElectromechanicsAndCircuitPhysics` | `ElectromechanicsCircuitSolver` (+ free mechanical transmission solvers) | *(CPU dipoles, arcs, transmissions, grid)* | `Physics/FrontierNext/ElectromechanicsAndCircuitPhysics` |
| **C3** | `InteractiveBioAndSlicingPhysics` | `TendonGraspSolver`, `BladeContactMechanics` | *(CPU 5-finger PGS + blade mechanics)* | `Physics/FrontierNext/InteractiveBioAndSlicingPhysics` |
| **C4** | `NonEuclideanAndMultiFramePhysics` | `NonEuclideanPhysicsWorld` | *(CPU RK4 frames, portals, time bubbles)* | `Physics/FrontierNext/NonEuclideanAndMultiFramePhysics` |

---

## 2. Wave A — Depth: IPC Barriers, Multiphysics Schur Coupling, Symplectic Islands & Deterministic Large-World GPU

### 2.1 `IpcBarrierContactSolver` (`IpcBarrierContactSolver.{h,hpp,metal}`)

Implements Li et al. (SIGGRAPH 2020) **Incremental Potential Contact (IPC)** and Wang et al. (SIGGRAPH 2021) **Tight-Inclusion CCD** for provably intersection- and inversion-free contact across thin blades, multi-layer cloth, and deformables:

- **Smooth $C^2$ Log-Barrier Potential:** For unsigned Point-Triangle (Ericson 7-Voronoi-region) and Edge-Edge closest distance $d \in (0, \hat{d})$ (`d_hat_m = 0.005`, `barrier_stiffness = 100000.0`):
  $$b(d, \hat{d}) = -(d - \hat{d})^2 \ln\!\left(\frac{d}{\hat{d}}\right)$$
  with exact analytical $b'(d)$, $b''(d)$, SPD-projected spatial Hessian (`spd_floor = 1e-6`), and optional parallel edge-edge cross-product mollifier (`enable_edge_mollifier = true`, `edge_mollifier_eps = 0.001`).
- **Tight-Inclusion CCD (`computeGlobalCcdToi`):** Multilinear corner-bound interval subdivision (`max_ccd_subdivisions = 256`, `ccd_toi_tolerance = 1e-6`, `ccd_safety_factor = 0.8`) guaranteeing conservative step fraction $\alpha_{\text{toi}} \in (0, 1]$ with strict post-step clearance $d(\mathbf{x} + \alpha\Delta\mathbf{x}) > 0$.
- **Smooth $C^1/C^2$ Lagged Coulomb Friction Mollifier:** Eliminates stick-slip jitter via $f_0(u) = -\frac{u^3}{3\varepsilon_v^2} + \frac{u^2}{\varepsilon_v} + \frac{\varepsilon_v}{3}$ for $u < \varepsilon_v$ (`friction_eps_v_mps = 0.01`, `friction_coeff = 0.45`) and $f_0(u) = u$ for $u \ge \varepsilon_v$.
- **Deterministic GPU Spatial Hash & Wait-Free 64-Bit Fixed-Point Accumulation:** `IpcBarrierGpuDispatcher` runs 8 passes in [IpcBarrierContactSolver.metal](../../../Physics/FrontierNext/IpcBarrierContactSolver.metal) (`ipcClearSpatialHashAndAccum` → `ipcInsertTrianglesIntoHash` → `ipcInsertEdgesIntoHash` → `ipcCollectPtPairs` → `ipcCollectEePairs` → `ipcPrepareIndirectArgs` → `ipcAccumulateBarrierAndFriction` → `ipcDequantizeVertexAccum`) with explicit overflow telemetry (`IpcOverflowTelemetryGpu`).

#### Verified POD ABI (`IpcBarrierContactSolver.h`)

| POD Struct | Verified Size | Alignment | Role |
| :--- | :---: | :---: | :--- |
| `IpcVertexGpu` | `48 B` | `16 B` | Position, velocity, lagged position, `invMass`, `bodyId`, `IpcVertexFlags` |
| `IpcTriangleGpu` / `IpcEdgeGpu` | `16 B` / `16 B` | `16 B` | Vertex indices + `bodyId` / flags |
| `IpcContactPairGpu` | `64 B` | `16 B` | `IpcPairKind` (`PointTriangle`/`EdgeEdge`), 4 vertex indices, lagged normal/tangent frame & weights |
| `IpcVertexForceHessGpu` / `IpcVertexForceHessAtomicGpu` | `32 B` | `16 B` | FP32 per-vertex accumulated force & diagonal SPD Hessian |
| `IpcVertexForceHessFixedGpu` / `IpcVertexForceHessFixedAtomicGpu` | `64 B` | `16 B` | Wait-free 64-bit integer fixed-point deterministic vertex force + Hessian accumulator |
| `IpcPairEvalOutputGpu` | `32 B` | `16 B` | Per-pair barrier energy, distance, gradient norm, friction force |
| `IpcPairCountersGpu` / `IpcPairCountersAtomicGpu` | `16 B` | `16 B` | Active PT/EE/total pair counts |
| `IpcOverflowTelemetryGpu` / `IpcOverflowTelemetryAtomicGpu` | `16 B` | `16 B` | Hash bucket and contact pair overflow counts |
| `IpcIndirectDispatchArgsGpu` | `16 B` | `16 B` | 32-padded GPU indirect dispatch dimensions |
| `IpcUniformsGpu` | `96 B` | `16 B` | `dHat`, `barrierStiffness`, friction params, spatial hash dims, flags (`IpcSolverFlags`) |

---

### 2.2 `UnifiedMultiphysicsCouplerAndTribology` (`UnifiedMultiphysicsCouplerAndTribology.{h,hpp,metal}`)

Unifies two tightly coupled systems inside `UnifiedMultiphysicsCouplerAndTribology` (CPU) and `UnifiedTribologyGpuDispatcher` (Metal 3.1):

1. **Monolithic 7-Domain Substepped Schur-Complement Coupler:**
   - Couples all 7 `CouplingDomainId` domains: `Rigid (0)`, `Featherstone (1)`, `Cloth (2)`, `Mpm (3)`, `ApicFlip (4)`, `CosseratRope (5)`, `Blast (6)`.
   - Exchanges exact `3x3` linear and `6x6` articulated spatial inverse-inertia compliance blocks $\mathbf{W}_i = \mathbf{J}_i \mathbf{K}_i^{-1} \mathbf{J}_i^T$ (`enable_six_dof_articulated_blocks = true`), solving $(\mathbf{W}_A + \mathbf{W}_B + \alpha\mathbf{I})\boldsymbol{\lambda} = -\Delta\mathbf{v}_{\text{rel}}$ via matrix-free block-preconditioned Schur Conjugate Gradient (bilateral links) and substepped 6-DOF Projected Block Gauss-Seidel (unilateral/frictional contacts) with passivity-clamped momentum transfer (`enforce_passivity = true`, `cholesky_regularization = 1e-9`) conserving linear and angular momentum across extreme mass ratios (`200:1+`).
   - Integrates with `PhysicalFieldBus` via `populateContactFromFieldBus(...)`.
2. **Full 6-DOF Contact Tribology:**
   - **Elliptical Hertzian Patch (`semiMajorA`, `semiMinorB`):** Computes viscoelastic rolling resistance torque $\boldsymbol{\tau}_{\text{roll}}$ and Hertzian torsional spin friction torque $\tau_{\text{spin}} = \frac{3\pi}{16}\mu F_n \frac{a+b}{2}$.
   - **Stribeck-Hersey Lubrication Curve:** Transitions continuously across `TribologyLubricationRegime` (`Boundary`, `Mixed`, `HydrodynamicAquaplaning`) as a function of slip speed, liquid film thickness $h_{\text{film}}$ (`aqua_film_ref_m = 0.002`), viscosity, and biofilm (`biofilm_friction_reduction = 0.72`, `hydro_friction_floor = 0.04`).
   - **Young-Laplace Capillary Meniscus Suction:** Computes wet capillary adhesion $F_{\text{cap}}(h, \gamma, \theta)$ between `capillary_monolayer_m = 5e-6` and `capillary_rupture_m = 0.003`.
   - **Frictional Thermal Power, Sparks & Stick-Slip Squeal:** Evaluates $P = \mu F_n |\mathbf{v}_{\text{slip}}|$ driving Blok flash-temperature rise $\Delta T$, spark emission probability above `spark_temp_threshold_k = 700.0`, and negative-Stribeck squeal frequency/amplitude hooks.

#### Verified POD ABI (`UnifiedMultiphysicsCouplerAndTribology.h`)

| POD Struct | Verified Size | Alignment | Role |
| :--- | :---: | :---: | :--- |
| `TribologyParamsGpu` | `112 B` | `16 B` | Stribeck, aquaplaning, biofilm, Young-Laplace capillary, thermal/spark/squeal params & `TribologyFlags` |
| `TribologyContactInputGpu` | `160 B` | `16 B` | Normal load, relative linear/angular velocity, Hertz patch radii, film depth, viscosity, biofilm, surface temp |
| `TribologyContactOutputGpu` | `112 B` | `16 B` | Effective $\mu$, tangential/capillary forces, rolling/spin torques, flash temp, spark prob, squeal freq/amp, regime |
| `SchurPairInputGpu` | `112 B` | `16 B` | Effective compliance blocks `W_A`, `W_B`, relative velocity, compliance $\alpha$, friction $\mu$ |
| `SchurPairOutputGpu` | `48 B` | `16 B` | Solved 3D contact impulse $\boldsymbol{\lambda}$, post-solve residual, passivity clamp status |

---

### 2.3 `ExactIslandAndSymplecticSolver` (`ExactIslandAndSymplecticSolver.{h,hpp}`)

CPU FP64 (`Vec3d`, `Quatd`, `Mat3d`) high-precision rigid island solver (`ExactIslandAndSymplecticSolver`) for hero stacks, precision mechanisms, and gyroscopic bodies up to `max_island_bodies = 64`, `max_island_constraints = 64` (up to `192` scalar rows):

1. **Exponential-Map Implicit Midpoint Gyroscopic Integrator on $SO(3)$ (`integrateGyroscopicMidpoint` / `solveBodyGyroVelocityMidpoint`):**
   - Solves Newton-Raphson residual (`gyro_max_newton_iterations = 8`, `gyro_newton_tolerance = 1e-12`):
     $$\mathbf{F}(\boldsymbol{\omega}_{n+1}) = \mathbf{I}\boldsymbol{\omega}_{n+1} - \mathbf{I}\boldsymbol{\omega}_n + \Delta t\left(\boldsymbol{\omega}_{\text{mid}} \times (\mathbf{I}\boldsymbol{\omega}_{\text{mid}})\right) - \Delta t\boldsymbol{\tau} = \mathbf{0}, \qquad \boldsymbol{\omega}_{\text{mid}} = \frac{1}{2}(\boldsymbol{\omega}_n + \boldsymbol{\omega}_{n+1})$$
   - Advances orientation on $SO(3)$ via exact quaternion exponential map $\mathbf{q}_{n+1} = \mathbf{q}_n \otimes \exp(\frac{1}{2}\Delta t\,\boldsymbol{\omega}_{\text{mid}})$, conserving rotational kinetic energy $T = \frac{1}{2}\boldsymbol{\omega}^T\mathbf{I}\boldsymbol{\omega}$ and angular momentum magnitude $\|\mathbf{L}\| = \|\mathbf{I}\boldsymbol{\omega}\|$ while reproducing authentic Dzhanibekov intermediate-axis flips.
2. **Direct Pivoted Block-$LDL^T$ / Active-Set Projected-Newton LCP Sub-Solver (`solveIsland` / `stepIsland`):**
   - Assembles exact FP64 Delassus matrix $\mathbf{A} = \mathbf{J}\mathbf{M}^{-1}\mathbf{J}^T + \boldsymbol{\Sigma}$ across `ExactConstraintKind` (`Contact`, `BilateralLinear`, `BilateralAngular`) with symmetric diagonal-pivoted $LDL^T$ factorization (`active_set_max_iterations = 64`, `lcp_residual_tolerance = 1e-9`).
   - Enforces a true isotropic circular Coulomb friction cone ($\|\boldsymbol{\lambda}_t\|_2 \le \mu \lambda_n$, `enable_circular_friction_cone = true`, `friction_polish_iterations = 16`) via exact `2x2` Delassus block proximal-Newton updates.
   - Resolves overlap via **Baumgarte-free split-impulse direct position projection** (`enable_split_impulse_projection = true`, `split_impulse_bias = 0.85`, `max_split_position_correction_m = 0.05`) without injecting artificial post-collision velocity.
- **Verified POD ABI:** `ExactSymplecticBodySnapshot` (`80 B`, `alignas(16)`), `ExactIslandSolveMetrics` (`48 B`, `alignas(8)`).

---

### 2.4 `DeterministicLargeWorldGpuPhysics` (`DeterministicLargeWorldGpuPhysics.{h,hpp,metal}`)

Scales deterministic rigid-body simulation to `max_bodies = 131072` and `max_contacts = 262144` across planetary distances (`50,000+ m`) with zero CPU roundtrips per step (`LargeWorldIslandController` + `DeterministicLargeWorldGpuRunner`):

- **FP64 World Origin + `int64` Sector Grid (`LargeWorldCoord`):** Partitions world space into exact `sector_meters = 1024.0` integer sectors with island-local `float3` offsets so contact manifolds and trajectories at arbitrary multi-kilometer coordinates match `(0, 0, 0)` without FP32 mantissa starvation.
- **Zero-CPU-Roundtrip 12-Stage Metal 3.1 Pipeline (28 Kernels):** Encodes force integration, 30-bit Morton codes, zero-atomic 8-pass 4-bit radix sort with 2-level Blelloch scan, lock-free Morton LBVH construction, Sphere/OBB SAT narrowphase, GPU indirect dispatch argument generation (`GpuIndirectDispatchArgs`, 16 `LargeWorldIndirectSlot`s), canonical `(bodyA, bodyB, featureKey)` contact radix sort, deterministic `atomic_fetch_min` MIS graph coloring (`graph_color_rounds = 8`), conflict-free Gauss-Seidel + commutative `int32` fixed-point Jacobi fallback (`solver_iterations = 4`), exponential-map position integration, and bit-exact 64-bit FNV-1a/SplitMix64 state hashing (`GpuStateHashResult`, CPU == GPU) in a single command buffer.

#### Verified POD ABI (`DeterministicLargeWorldGpuPhysics.h`)

| POD Struct | Verified Size | Alignment | Role |
| :--- | :---: | :---: | :--- |
| `GpuRigidBodyState` | `64 B` | `16 B` | Local position, quaternion, linear/angular velocity, `invMass`, inertia/flags |
| `GpuRigidBodyShape` | `32 B` | `16 B` | `LargeWorldShapeKind` (`Sphere`/`Box`), half-extents/radius, friction, restitution |
| `GpuLbvhNode` | `32 B` | `16 B` | Balanced Morton LBVH node bounds + child/parent indices |
| `GpuDeterministicContact` | `64 B` | `16 B` | Canonical `(bodyA, bodyB, featureKey)`, contact point, normal, penetration, cached impulses |
| `GpuLargeWorldSimParams` | `96 B` | `16 B` | `gravity_z`, damping, ground plane, slop, projection fraction, speculative margin, world bounds |
| `GpuRadixRuntimeState` | `32 B` | `16 B` | Dynamic radix-sort element/block state for GPU indirect passes |
| `GpuIndirectDispatchArgs` | `16 B` | `16 B` | Metal indirect `dispatchThreadgroups` arguments |
| `GpuLargeWorldCounters` | `32 B` | `16 B` | Active contact count, overflow count, color/Jacobi stats |
| `GpuColorRangeState` | `80 B` | `16 B` | Per-color offset/count ranges across 8 graph colors + color-8 Jacobi fallback |
| `GpuStateHashResult` | `16 B` | `8 B` | Bit-exact 64-bit FNV-1a/SplitMix64 physics state hash + active body count |

---

## 3. Wave B — Deformables, Differentiable Physics, Vibro-Acoustics, Granular, Flight & Naval

### 3.1 `HyperelasticFemAndDynamicSlicing` (`HyperelasticFemAndDynamicSlicing.{h,hpp,metal}`)

Combines continuum solid FEM mechanics (`HyperelasticFemSolver` + `HyperelasticFemGpuRunner`) with real-time topological slicing (`SweptBladeSlicer`):

- **Inversion-Safe Stable Neo-Hookean Hyperelasticity (Smith et al. 2018):**
  $$\Psi_{\text{SNH}}(\mathbf{F}) = \frac{\mu}{2}(I_C - 3) - \mu(J - 1) + \frac{\lambda}{2}(J - 1)^2$$
  recovering cleanly from inverted elements ($\det(\mathbf{F}) < 0$).
- **Holzapfel-Gasser-Ogden (HGO) Anisotropic Fiber Reinforcement:**
  $$\Psi_{\text{fiber}}(\mathbf{F}) = \frac{k_1}{2 k_2}\left(\exp\!\left(k_2 \max(0, I_4 - 1)^2\right) - 1\right)$$
  supporting primary and secondary collagen/muscle/weave fiber directions (`FemMaterialFlags`, clamped by `max_fiber_exp_arg = 20.0`).
- **Multiplicative Elastoplasticity ($\mathbf{F} = \mathbf{F}_e \mathbf{F}_p$):** Supports `FemPlasticityModel` (`None`, `VonMises` isochoric $J_p = 1$ ductile metal denting with isotropic work hardening, `DruckerPrager` pressure-sensitive yield for clay/stone) with pull-back First Piola-Kirchhoff stress $\mathbf{P}_{\text{total}} = J_p \mathbf{P}(\mathbf{F}_e)\mathbf{F}_p^{-T}$ and lock-free deterministic CSR nodal gather on Metal (`femEvalTetStressAndForces`, `femIntegrateNodes`).
- **Real-Time Swept-Blade Topological Slicer (`SweptBladeSlicer`):** Splits intersected cloth triangles (`sliceCloth`, `1 -> 3` triangles) and tetrahedral solids (`sliceTetMesh`, `1 -> 4` or `1 -> 6` strictly positive-volume tetrahedra above `min_tet_volume_m3 = 1e-11`), applies `slice_separation_impulse_mps = 0.45`, and tracks connected components (`countClothComponents`, `countTetComponents`).
- **Verified POD ABI:** `FemMaterialGpu` (`64 B`), `FemNodeGpu` (`48 B`), `FemTetTopologyGpu` (`112 B`), `FemTetPlasticStateGpu` (`48 B`), `FemTetForceOutputGpu` (`80 B`), `FemNodeIncidentEntryGpu` (`8 B`), `FemSimParamsGpu` (`64 B`).

---

### 3.2 `DifferentiablePhysicsEngine` (`DifferentiablePhysicsEngine.{h,hpp}`)

CPU FP64 analytical reverse-mode differentiable physics engine with zero steady-state heap allocations:

- **Pre-Allocated `AdjointTape<StepRecord>`:** Fixed-capacity contiguous rollout buffer (`max_tape_steps = 512`) storing trivially copyable step records (`BallisticTapeRecord`, `RigidBounceTapeRecord`, `ArticulatedTapeRecord`) without allocating during forward or backward passes.
- **Exact Analytical VJPs Across 4 Solver Domains:**
  1. **Ballistic Projectile with Quadratic Drag & Wind** (`forwardAndBackwardBallistic`, `solveBallisticInterceptAdam`)
  2. **3D Rigid Body Impulses & Ground Bounce with Exact TOI + Coulomb Friction** (`forwardAndBackwardRigidBounce`)
  3. **Coupled 2-Link / N-Link Lagrangian Articulated Limb Torque + PD Rollout** (`max_articulated_links = 8`, `solveArticulatedReachLbfgs`)
  4. **3D Mass-Spring / Cloth Silhouette Rollout** (`max_cloth_nodes = 256`, `max_cloth_springs = 1024`, Kelvin-Voigt axial springs + wind, `forwardAndBackwardCloth`, `solveClothTargetPoseAdam`)
- **Built-In Zero-Allocation Optimizers:** `DiffAdamOptimizer` (`adam_beta1 = 0.9`, `adam_beta2 = 0.999`, `adam_epsilon = 1e-8`) and `DiffLbfgsOptimizer` (`lbfgs_history = 8`, `max_optimizer_params = 512`, `grad_clip_norm = 100000.0`, `finite_diff_epsilon = 1e-6`).

---

### 3.3 `ModalVibroAcoustics` (`ModalVibroAcoustics.{h,hpp,metal}`)

Physical impact, scrape, and resonant sound synthesis engine (`ModalVibroAcousticsEngine` + `ModalVibroAcousticsGpuRunner`):

- **Up to 64 Modes per Body (`max_bodies = 64`, `max_modes_per_body = 64`, `sample_rate_hz = 48000.0`, `block_samples = 256`):** Each mode carries eigenfrequency $\omega_k$, Rayleigh damping $\zeta_k$ (`default_rayleigh_alpha = 1.2`, `default_rayleigh_beta = 2.5e-7`), effective mass $m_k$, stiffness $K_k = m_k\omega_k^2$, and 3D spatial mode shape `ModalShapeKind` (`String1D`, `Plate2D`, `BeamCantilever`, `CylindricalBell`, `Box3D`, `DirectTable` for generalized FEM $(M, K)$ eigenvectors).
- **6 Physically Grounded Material Presets (`ModalMaterialPreset`):** `TemperedSteelBlade`, `CastBronzeBell`, `PlateArmor`, `TemperedGlassPane`, `TimberPlank`, `TautAcousticString`.
- **Strike-Position Sensitivity & Sympathetic Acoustic Shatter:** `applyStrikeImpulse(bodyId, impulseNs, u, v, w)` evaluates $\phi_k(\mathbf{x})$ so nodal-line vs antinode strikes produce distinct harmonic spectra. Exact impulse-invariant complex-phasor IIR oscillators $q_k(t)$ couple to external acoustic pressure waves (`fillSinePressureWave`, `fillBlastOverpressureWave`), accumulating total modal strain energy and triggering sympathetic shatter (`enable_acoustic_shatter = true`) when fracture threshold is exceeded.
- **Verified POD ABI:** `ModalModeGpu` (`64 B`), `ModalOscillatorStateGpu` (`16 B`), `ModalBodyDescGpu` (`48 B`), `ModalBodyStatusGpu` (`32 B`), `ModalDispatchParamsGpu` (`32 B`).

---

### 3.4 `GranularAndTerramechanicsEngine` (`GranularAndTerramechanicsEngine.{h,hpp,metal}`)

2.5D cellular granular continuum + 3D ballistic ejecta + Bekker-Wong terramechanics engine (`GranularAndTerramechanicsEngine` + `GranularAndTerramechanicsGpuEngine`):

- **8-Neighbor Conservative Mohr-Coulomb / Drucker-Prager Avalanche Solver:** Enforces material-specific angles of repose across 7 `GranularMaterialKind` presets (`DrySand 34°`, `WetSand 45°`, `Gravel 38°`, `PowderySnow 32°`, `CoinsRubble 30°`, `SoftMud 14°`, `FirmClay 28°`), capillary cohesion (`enable_cohesion`), compaction hardening (`compaction_hardening_gain = 0.28`), and granular jamming (`jamming_margin_rad = 0.035`).
- **Bekker-Wong & Janosi-Hanamoto Terramechanics:**
  - Pressure-sinkage $z = (p / (k_c / b + k_\phi))^{1/n}$ and slip-sinkage $z_{\text{tot}} = z(1 + k_s|i|)$
  - Compaction rolling resistance $R_c = b\,k_{\text{eq}} z_{\text{tot}}^{n+1}/(n+1)$ and passive Rankine bulldozing resistance $R_b$
  - Janosi-Hanamoto shear stress $\tau(j) = (c + \sigma \tan\phi)(1 - e^{-j/K})$ integrated analytically across vehicle tires and bipedal boots (`TerramechanicsContactResult`).
- **Volume-Conserving Rut Carving, Berm Uplift & Ejecta:** Supports 5 `GranularStampKind` tools (`WheelRut`, `BootFootprint`, `BulldozerBlade`, `Excavate`, `Deposit`, `max_stamps_per_step = 64`) with `berm_conservation_gain = 1.0` and up to `max_ejecta_particles = 1024` ballistic ejecta particles.
- **Verified POD ABI:** `GranularVec2` (`8 B`), `GranularVec3` (`12 B`), `GranularMaterialProps` (`48 B`), `GranularCellGpu` (`32 B`), `GranularFlux8Gpu` (`32 B`), `GranularToolStampGpu` (`64 B`), `GranularSimUniforms` (`80 B`), `GranularParticleGpu` (`48 B`), `TerramechanicsContactResult` (`48 B`), `DruckerPragerYieldResult` (`16 B`).

---

### 3.5 `FlightAndAeroSurfacePhysics` (`FlightAndAeroSurfacePhysics.{h,hpp}`)

Deterministic C++20 flight dynamics, rotorcraft aerodynamics, and deformable aero-cloth bundled in `PhysicsStudio`'s `FlightAndAeroSurfaceRuntime`:

1. **Fixed-Wing 6-DOF Blade-Element & Prandtl Lifting-Line (`FixedWingFlightSolver`):**
   - Full $360^\circ$ airfoil polars ($C_L(\alpha), C_D(\alpha), C_m(\alpha)$) across attached linear lift, smooth stall break, Viterna-Corrigan post-stall flat-plate regime, and Strouhal post-stall buffet (`default_buffet_strouhal_number = 0.21`, `default_buffet_cl_amplitude = 0.16`).
   - Control surfaces (`FlightControlSurfaceKind`: `AileronLeft`, `AileronRight`, `Elevator`, `Rudder`, `Flap`, `Spoiler`) and Prandtl induced drag with Wieselsberger/McCormick ground effect $\phi_{\text{GE}}(h/b) = \frac{(16 h/b)^2}{1 + (16 h/b)^2}$ (`default_ground_effect_min_factor = 0.32`).
2. **Rotorcraft Blade-Element Momentum Theory (`RotorcraftBemtSolver`):**
   - Annular/azimuthal integration with collective & cyclic pitch (`RotorcraftControlInput`), Glauert/Leishman **Vortex-Ring State (VRS)** thrust-loss & shudder (`vrs_max_thrust_loss_frac = 0.44`, `vrs_shudder_torque_nm = 4200.0`), and engine-out autorotation RPM energy recovery (`rotor_min_omega_rad_s = 4.0`, `rotor_max_omega_rad_s = 80.0`).
3. **Deformable Aerodynamic Cloth (`AeroClothPatchSolver`):**
   - Per-triangle membrane lift, normal pressure drag, and canopy billowing under 3D power-law wind shear (`AeroWindShearField`, `default_wind_shear_exponent = 0.18`) for 4 `AeroClothPatchKind` types (`Sail`, `Cloak`, `GliderWing`, `Parachute`, `max_cloth_vertices = 1024`, `max_cloth_triangles = 2048`, `cloth_solver_iterations = 4`).
- **Verified POD ABI:** `FlightVec3` (`12 B`), `FlightQuat` (`16 B`), `AirfoilPolar360Params` (`80 B`), `AirfoilPolar360Output` (`48 B`), `RotorcraftBemtParams` (`80 B`), `RotorcraftControlInput` (`48 B`), `RotorcraftBemtOutput` (`48 B`), `AeroClothMaterialParams` (`32 B`).

---

### 3.6 `NavalAndSubmergedHydrodynamics` (`NavalAndSubmergedHydrodynamics.{h,hpp,metal}`)

6-DOF naval hydrodynamics, propulsion, Kelvin wakes, and flooding/capsize (`NavalAndSubmergedHydrodynamicsEngine` + `NavalAndSubmergedHydrodynamicsGpuEngine`):

- **Per-Panel Hydrostatics, Savitsky Planing & Added-Mass Tensor:** Integrates Archimedes hydrostatic pressure ($-P\mathbf{n}\,dA$), Savitsky Froude planing lift (`planing_froude_onset = 0.48`, `planing_froude_full = 1.25`), ITTC-57 skin friction + anisotropic slamming drag, and 6-DOF anisotropic added mass $\mathbf{M}_{\text{eff}} = \mathbf{M} + \mathbf{M}_{\text{added}}$ (`surge 0.10`, `sway 0.88`, `heave 1.05`, `roll 0.38`, `pitch 0.72`, `yaw 0.65`) with radiation damping.
- **Propulsion, Cavitation, Rudders & Oars:** Open-water propeller $K_T(J)/K_Q(J)$ with advance ratio $J = V_a/(nD)$, cavitation number $\sigma = (p_\infty - p_v)/(\frac{1}{2}\rho v_{\text{tip}}^2)$ triggering thrust breakdown and bubble-cloud hooks when $\sigma < \sigma_{\text{crit}}$, slipstream rudder stall, and multi-oar sweep impulses (`NavalOarSweepParams`).
- **Dispersive Kelvin V-Wake Injection:** Evaluates stationary-phase Kelvin ship wakes ($19.4712^\circ$ cusp half-angle, transverse + divergent wave systems, Airy caustic envelope, stern foam) on a `96 x 96` (`1.0 m/cell`) wave-injection grid (`navalInjectKelvinWake`).
- **Compartmentalized Torricelli Flooding & Capsize:** Models multi-compartment breach inflow $Q = C_d A \sqrt{2 g \Delta h}$ (`default_torricelli_cd = 0.62`), shifting wet-cargo center of gravity and reducing metacentric height $GM$ via free-surface moment $I_{\text{fs}}$ (`enable_free_surface_moment = true`) until $GM < 0$ and the hull authentically lists past `capsize_roll_threshold_deg = 85.0`.
- **Verified POD ABI:** `NavalVec2` (`8 B`), `NavalVec3` (`12 B`), `NavalQuat` (`16 B`), `HullPanelGpu` (`48 B`), `HullPanelForceOutGpu` (`48 B`), `NavalVesselEvalUniforms` (`128 B`), `KelvinWakeSourceGpu` (`48 B`), `KelvinWakeCellGpu` (`32 B`), `KelvinWakeGridUniforms` (`48 B`), `NavalPropellerParams` (`48 B`), `NavalPropellerOutput` (`48 B`).

---

## 4. Wave C — Thermodynamics & Fire, Electromechanics, Interactive Bio/Blade & Non-Euclidean Worlds

### 4.1 `ThermodynamicsAndFirePropagation` (`ThermodynamicsAndFirePropagation.{h,hpp,metal}`)

3D voxel thermal-combustion and phase-change solver (`ThermodynamicsFireSolver` + `ThermodynamicsFireGpuRunner`, default `16 x 16 x 16` grid at `grid_dx_m = 0.5`, `max_temp_k = 2600.0`):

- **Heat Transport & Buoyant Plumes:** 3D Fourier conduction ($\partial T/\partial t = \alpha\nabla^2 T$), Stefan-Boltzmann radiative exchange ($q = \varepsilon\sigma(T_{\text{env}}^4 - T^4)$), and Boussinesq buoyant plume advection exporting `ThermoPlumeImpulseSample` (`32 B`) impulses.
- **Arrhenius Pyrolysis, Oxygen-Limited Combustion & Explosive Backdraft:** Tracks solid fuel, volatile fuel gas, and $\text{O}_2$ fraction (`ambient_oxygen_frac = 0.21`) across 6 `ThermoCombustionRegime` states (`Cold`, `Pyrolyzing`, `Smoldering` above `0.025`, `Flaming` above `0.12`, `Backdraft`, `Extinguished`). When volatile fuel gas accumulates above `backdraft_fuel_threshold_kg = 0.015` in a starved room and a vent opens (`setVentOpen`, `vent_exchange_rate_per_s = 14.0`), combustion accelerates by `backdraft_rate_multiplier = 10.0`, producing authentic heat-release and overpressure spikes.
- **Latent-Heat Phase Transitions, Structural Thermal Softening & Active Suppression:** Conserves enthalpy across ice $\leftrightarrow$ meltwater $\leftrightarrow$ steam (with ideal-gas steam expansion pressure), evaluates EN 1993-1-2 yield-strength softening $Y(T)/Y_0$ across `ThermoMaterialKind` (`Air`, `Wood`, `Steel`, `Concrete`, `Aluminum`, `IceWater`, `OilFuel`), and models 3 `ThermoSuppressionAgent` mechanisms (`Water` sensible + latent boiling, `Foam` $\text{O}_2$/pyrolysis vapor barrier, `Co2` oxygen displacement + Joule-Thomson cooling).
- **Verified POD ABI:** `ThermoVoxelCell` (`64 B`), `ThermoGridParams` (`128 B`), `ThermoPlumeImpulseSample` (`32 B`).

---

### 4.2 `ElectromechanicsAndCircuitPhysics` (`ElectromechanicsAndCircuitPhysics.{h,hpp}`)

Deterministic C++20 electromagnetic, dielectric-arc, mechanical transmission, and power-grid solver (`ElectromechanicsCircuitSolver` + free transmission functions):

- **Ferromagnetic Dipole Attraction & Lenz Eddy-Current Braking (`stepMagneticBodies`):** Exact Griffiths dipole-dipole gradient force plus induced ferromagnetic susceptibility with Curie temperature cutoff, and velocity-proportional Lenz eddy-current drag $\mathbf{F}_{\text{eddy}} = -\sigma B^2 V \mathbf{v}$ (`eddy_braking_gain = 1.0`, `max_magnetic_bodies = 128`).
- **Dielectric Breakdown & Wet-Puddle/Armor Dijkstra/A* Arc Routing (`solveDielectricArcs`):** Computes edge breakdown fields and conductivities across 6 `EmMediumKind` media (`DryAir`: `3e6 V/m`, `DryInsulator`, `WetFreshPuddle`: `1.5e5 V/m`, `WetSalinePuddle`: `2.0e4 V/m`, `ConductiveArmor`: `1.0e3 V/m`, `MetalBus`) bridged to `SurfaceLiquidField` via `applySurfaceLiquidSampleToNode(...)`, routing shortest-resistance arcs (`max_arc_nodes = 256`, `max_arc_span_m = 4.0`) and propagating Ohm's-law current and Joule heating.
- **Coupled Mechanical & Fluid Power Transmissions:**
  - `stepFluidCylinder` — hydraulic oil (bulk modulus) & pneumatic air (polytropic) cylinders (`EmFluidCylinder`, Pascal $P = F/A$, `hydraulic_substeps_per_step = 8.0`)
  - `evaluateGearTrain` — multi-stage `EmGearStage` gearboxes with backlash deadzone & meshing efficiency
  - `stepFrictionClutch` — static lock vs kinetic slip + thermal dissipation (`EmFrictionClutch`)
  - `stepRatchet` & `evaluatePulleyBlock` — one-way ratchets (`EmRatchet`) and multi-fall pulley blocks (`EmPulleyBlock`, exact mechanical advantage)
- **Thevenin Power-Grid Voltage-Sag Solver (`solvePowerGrid`):** Solves loaded bus sag (`default_grid_nominal_voltage_v = 240.0`, `default_grid_source_impedance_ohm = 0.5`, `default_grid_breaker_current_a = 400.0`, `default_brownout_threshold_norm = 0.85`), outputting `EmPowerGridState::busVoltageNorm` in `[0, 1]` to drive downstream brownout lighting flicker.

---

### 4.3 `InteractiveBioAndSlicingPhysics` (`InteractiveBioAndSlicingPhysics.{h,hpp}`)

Bundled in `PhysicsStudio`'s `InteractiveBioAndSlicingRuntime`, uniting anatomical compliant grasping and physical sword/blade contact mechanics:

1. **5-Finger Tendon-Driven Compliant Grasping (`TendonGraspSolver::solve`):**
   - Models an anatomical 5-finger × 3-phalanx hand (`Thumb`, `Index`, `Middle`, `Ring`, `Little`, `finger_pad_radius_m = 0.0085`) conforming strictly to `GraspTargetKind` SDFs (`Cylinder`, `Ledge`, `Sphere`, `Box`) with zero penetration or visual clipping.
   - Runs a Projected Gauss-Seidel wrench-equilibrium solver (`grasp_pgs_iterations = 48`, `thumb_max_tendon_force_n = 110.0`, `finger_max_tendon_force_n = 95.0`) optimizing flexor tendon tensions inside Coulomb friction cones, outputting force-closure wrench quality margins and DualSense adaptive trigger resistance.
2. **Physical Blade-Edge Alignment, Armor Deflection & Parry Binding (`BladeContactMechanics`):**
   - `evaluateCutOrDeflect`: Distinguishes `BladeContactOutcome` (`CleanCut`, `StalledCut`, `FlatSlap` above `blade_flat_slap_angle_rad = 0.7`, `GlancingDeflect` from critical angle, hardness ratio, and edge alignment) with anisotropic Atkins slice-push cutting drag.
   - `solveBladeOnBladeBind`: Classifies steel-on-steel blade engagements into `BladeBindRegime` (`Clash` above `blade_bind_clash_speed_mps = 4.5`, `Locked`, `Sliding`) with edge-bite friction boost (`blade_edge_bite_friction_boost = 0.6`, `blade_bind_contact_radius_m = 0.035`).

---

### 4.4 `NonEuclideanAndMultiFramePhysics` (`NonEuclideanAndMultiFramePhysics.{h,hpp}`)

Multi-frame relativistic/portal/gravity-well rigid simulation (`NonEuclideanPhysicsWorld`, `max_bodies = 512`):

1. **Arbitrary Local Gravity Frames (`GravityFrameKind`, `max_gravity_frames = 32`):**
   - `Uniform`, `SphericalPlanet` (Newtonian $\mathbf{g}(\mathbf{r}) = -\frac{GM}{r^2}\hat{\mathbf{r}}$), `RotatingRing` (4th-order RK4 integrating centrifugal $-\boldsymbol{\Omega}\times(\boldsymbol{\Omega}\times\mathbf{r})$, Coriolis $-2(\boldsymbol{\Omega}\times\mathbf{v})$, and Euler $-\dot{\boldsymbol{\Omega}}\times\mathbf{r}$ accelerations), and `ZeroG` with magnetic-boot surface lock (`mag_boot_default_hold_force_n = 1800.0`, `mag_boot_default_engage_range_m = 0.25`, curved-hull normal alignment stiffness/damping).
2. **Seamless Split-Collider Portal Physics (`max_portal_pairs = 32`):**
   - Computes exact proper $SO(3)$ + scale portal transforms $T_{A\to B}$ ($\det(\mathbf{R}) = +1$) transforming position, quaternion orientation, linear/angular velocity, and world inertia tensor $\mathbf{I}_B = \mathbf{R}\mathbf{I}_A\mathbf{R}^T$ to conserve kinetic energy and linear/angular momentum across the aperture (`portal_crossing_cooldown_s = 0.015`, `portal_aperture_margin_m = 0.02`).
   - Maintains `PortalGhostClone` split colliders and `SplitPortalSegmentResult` articulated segment splitting while straddling a portal plane.
3. **Local Time-Dilation Bubbles (`max_time_bubbles = 64`):**
   - Evaluates smooth $C^2$ quintic Hermite falloff $\gamma(\mathbf{x}) \in [0.01, 4.0]$ scaling $\Delta t_{\text{local}} = \gamma(\mathbf{x})\Delta t_{\text{global}}$ with conservative proper-momentum scaling across dilation boundaries.

---

## 5. The 8 Apple Silicon Metal 3.1 GPU Runners & Compute Kernel Inventory

Eight of the 14 `Physics/FrontierNext` subsystems include dedicated Apple Silicon Metal 3.1 compute shaders (`-std=metal3.1 -fmetal-math-mode=safe -Wall -Werror`) and isolated `#if defined(__OBJC__) && defined(__APPLE__)` GPU runner classes wired into `PhysicsStudio`:

| # | Wave | GPU Runner Class | `PhysicsStudio` GPU Enabler | `.metal` File & Kernels |
| :-: | :-: | :--- | :--- | :--- |
| **1** | A1 | `IpcBarrierGpuDispatcher` | `enableIpcBarrierGpu(dev, queue, lib)` | [IpcBarrierContactSolver.metal](../../../Physics/FrontierNext/IpcBarrierContactSolver.metal) (**8 kernels**): `ipcClearSpatialHashAndAccum`, `ipcInsertTrianglesIntoHash`, `ipcInsertEdgesIntoHash`, `ipcCollectPtPairs`, `ipcCollectEePairs`, `ipcPrepareIndirectArgs`, `ipcAccumulateBarrierAndFriction`, `ipcDequantizeVertexAccum` |
| **2** | A2 | `UnifiedTribologyGpuDispatcher` | `enableUnifiedTribologyGpu(dev, queue, lib)` | [UnifiedMultiphysicsCouplerAndTribology.metal](../../../Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology.metal) (**2 kernels**): `tribologyEvaluateBatchKernel`, `schurEvaluatePairBatchKernel` |
| **3** | A4 | `DeterministicLargeWorldGpuRunner` | `enableDeterministicLargeWorldGpu(dev, precompiledLib)` | [DeterministicLargeWorldGpuPhysics.metal](../../../Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.metal) (**28 kernels**): `gpuInitBodyStepAndCounters`, `gpuIntegrateForces`, `gpuComputeMortonAndAabbs`, `gpuRadixBlockHistogram`, `gpuScanExclusiveBlock`, `gpuScanExclusiveSingleBlock`, `gpuScanAddBlockOffsets`, `gpuRadixScatter`, `gpuLbvhInitLeaves`, `gpuLbvhBuildLevel`, `gpuLbvhNarrowphase`, `gpuPrepareContactSortArgs`, `gpuBuildContactSortKeysLo`, `gpuExtractContactKeysHi`, `gpuGatherSortedContacts`, `gpuClearBodyClaims`, `gpuGraphColorClaim`, `gpuGraphColorCommit`, `gpuAssignJacobiFallback`, `gpuBuildContactColorKeys`, `gpuGatherColorCompactedContacts`, `gpuPrepareColorSolverArgs`, `gpuSolveContactColor`, `gpuSolveContactsJacobiFallback`, `gpuApplyJacobiAccum`, `gpuIntegratePositions`, `gpuHashBodiesPerBlock`, `gpuFinalizeStateHash` |
| **4** | B1 | `HyperelasticFemGpuRunner` | `enableHyperelasticFemGpu(dev, queue, lib)` | [HyperelasticFemAndDynamicSlicing.metal](../../../Physics/FrontierNext/HyperelasticFemAndDynamicSlicing.metal) (**2 kernels**): `femEvalTetStressAndForces`, `femIntegrateNodes` |
| **5** | B3 | `ModalVibroAcousticsGpuRunner` | `enableModalVibroAcousticsGpu(dev, queue, lib)` | [ModalVibroAcoustics.metal](../../../Physics/FrontierNext/ModalVibroAcoustics.metal) (**2 kernels**): `modalAdvanceModesBlockKernel`, `modalReduceBodiesBlockKernel` |
| **6** | B4 | `GranularAndTerramechanicsGpuEngine` | `enableGranularTerramechanicsGpu(dev, queue, lib)` | [GranularAndTerramechanicsEngine.metal](../../../Physics/FrontierNext/GranularAndTerramechanicsEngine.metal) (**3 kernels**): `granularComputeAvalancheFluxes`, `granularApplyAvalancheFluxes`, `granularApplyRutAndStampDeposition` |
| **7** | B6 | `NavalAndSubmergedHydrodynamicsGpuEngine` | `enableNavalHydrodynamicsGpu(dev, queue, lib)` | [NavalAndSubmergedHydrodynamics.metal](../../../Physics/FrontierNext/NavalAndSubmergedHydrodynamics.metal) (**2 kernels**): `navalEvaluateHullPanels`, `navalInjectKelvinWake` |
| **8** | C1 | `ThermodynamicsFireGpuRunner` | `enableThermodynamicsFireGpu(dev, queue, lib)` | [ThermodynamicsAndFirePropagation.metal](../../../Physics/FrontierNext/ThermodynamicsAndFirePropagation.metal) (**1 kernel**): `thermoStepGridKernel` |

---

## 6. `PhysicsStudio` Zero-Overhead Opt-In Wiring, Sign-Correct Gravity Propagation & Mirrored Configs

### 6.1 Zero-Overhead Opt-In Flags & Runtime Accessors ([PhysicsStudio.hpp](../../../API/PhysicsStudio.hpp))

All 14 `Physics/FrontierNext` opt-in booleans in `PhysicsStudioConfig` default to `false` (via `optionalBool(..., false)`), guaranteeing **0 B CPU heap and 0 B GPU VRAM** until explicitly activated in `API/PhysicsStudio` config or lazily at runtime. Calling any GPU enabler automatically ensures its corresponding CPU subsystem is initialized first.

| Wave | `PhysicsStudioConfig` JSON Flag (Default `false`) | Lazy CPU Enabler (`StudioResult<T*>`) | CPU Accessor | GPU Presence Check & Accessor (`__OBJC__`) |
| :---: | :--- | :--- | :--- | :--- |
| **A1** | `enable_ipc_barrier_contact` | `enableIpcBarrierContact()` | `ipcBarrierContact()` | `hasIpcBarrierGpu()` / `ipcBarrierGpu()` |
| **A2** | `enable_unified_multiphysics_coupler` | `enableUnifiedMultiphysicsCoupler()` | `unifiedMultiphysicsCoupler()` | `hasUnifiedTribologyGpu()` / `unifiedTribologyGpu()` |
| **A3** | `enable_exact_island_symplectic` | `enableExactIslandSymplectic()` | `exactIslandSymplectic()` | *(CPU FP64)* |
| **A4** | `enable_deterministic_large_world` | `enableDeterministicLargeWorld(..., reserveBodies, reserveContacts)` | `deterministicLargeWorld()` | `hasDeterministicLargeWorldGpu()` / `deterministicLargeWorldGpu()` |
| **B1** | `enable_hyperelastic_fem_slicing` | `enableHyperelasticFemSlicing()` | `hyperelasticFemSlicing()` (`HyperelasticFemAndSlicingRuntime*`) | `hasHyperelasticFemGpu()` / `hyperelasticFemGpu()` |
| **B2** | `enable_differentiable_physics` | `enableDifferentiablePhysics()` | `differentiablePhysics()` | *(CPU FP64)* |
| **B3** | `enable_modal_vibro_acoustics` | `enableModalVibroAcoustics()` | `modalVibroAcoustics()` | `hasModalVibroAcousticsGpu()` / `modalVibroAcousticsGpu()` |
| **B4** | `enable_granular_terramechanics` | `enableGranularTerramechanics()` | `granularTerramechanics()` | `hasGranularTerramechanicsGpu()` / `granularTerramechanicsGpu()` |
| **B5** | `enable_flight_aero_surface` | `enableFlightAeroSurface()` | `flightAeroSurface()` (`FlightAndAeroSurfaceRuntime*`) | *(CPU)* |
| **B6** | `enable_naval_hydrodynamics` | `enableNavalHydrodynamics()` | `navalHydrodynamics()` | `hasNavalHydrodynamicsGpu()` / `navalHydrodynamicsGpu()` |
| **C1** | `enable_thermodynamics_fire` | `enableThermodynamicsFire(..., gridOriginM)` | `thermodynamicsFire()` | `hasThermodynamicsFireGpu()` / `thermodynamicsFireGpu()` |
| **C2** | `enable_electromechanics_circuit` | `enableElectromechanicsCircuit()` | `electromechanicsCircuit()` | *(CPU)* |
| **C3** | `enable_interactive_bio_slicing` | `enableInteractiveBioSlicing()` | `interactiveBioSlicing()` (`InteractiveBioAndSlicingRuntime*`) | *(CPU)* |
| **C4** | `enable_non_euclidean_multi_frame` | `enableNonEuclideanMultiFrame()` | `nonEuclideanMultiFrame()` | *(CPU)* |

### 6.2 Sign-Correct Gravity Propagation (`PhysicsStudio::setGravity`)

Different physical formulations encode gravity either as a **signed Z-axis component** (e.g., `-9.80665 m/s²` in direct Euler/symplectic integrators) or as a **positive scalar magnitude $g > 0$** (e.g., `+9.80665 m/s²` in hydrostatic $\rho g h$, Torricelli $\sqrt{2 g \Delta h}$, Bekker-Wong terramechanics, and flight weight equations). `PhysicsStudio::setGravity(engine::units::GravityVector g)` and every lazy `enable*()` method enforce exact sign-correct conversion so calling `setGravity(...)` never inverts buoyancy or avalanche signs:

| Gravity Convention | `GravityVector` Accessor | Target `Physics/FrontierNext` Config Fields & Live Updates |
| :--- | :--- | :--- |
| **Signed Z Component (`-9.80665 m/s²`)** | `g.signedMps2()` | `exactIslandCfg_.gravityMps2` (`double`), `largeWorldCfg_.gravityZ` (`float`), `hyperelasticFemCfg_.gravityMps2` (`float`, plus live push `hyperelasticFemSlicing_->femSolver.setGravityZ(g.signedMps2())`) |
| **Positive Magnitude (`+9.80665 m/s²`, clamped `[0.1, 50.0]`)** | `std::clamp(g.positiveMagnitudeMps2(), 0.1f, 50.0f)` | `granularCfg_.gravityMps2`, `flightAeroCfg_.gravityMps2`, `navalHydroCfg_.gravityMps2` |

### 6.3 Exact Mirrored Configuration Paths (`OrraMetal/Engine/Config/Physics/FrontierNext/`)

All 14 JSON configuration files enforce `schema_version == 1` and strict key validation (`ConfigReader::finishStrict()`):

| Wave | C++ Config Struct | Exact Mirrored JSON Path |
| :---: | :--- | :--- |
| **A1** | `IpcBarrierContactSolverConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/ipc_barrier_contact_solver_config.json](../../../Config/Physics/FrontierNext/ipc_barrier_contact_solver_config.json) |
| **A2** | `UnifiedMultiphysicsCouplerAndTribologyConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/unified_multiphysics_coupler_and_tribology_config.json](../../../Config/Physics/FrontierNext/unified_multiphysics_coupler_and_tribology_config.json) |
| **A3** | `ExactIslandAndSymplecticSolverConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/exact_island_and_symplectic_solver_config.json](../../../Config/Physics/FrontierNext/exact_island_and_symplectic_solver_config.json) |
| **A4** | `DeterministicLargeWorldGpuPhysicsConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/deterministic_large_world_gpu_physics_config.json](../../../Config/Physics/FrontierNext/deterministic_large_world_gpu_physics_config.json) |
| **B1** | `HyperelasticFemAndDynamicSlicingConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/hyperelastic_fem_and_dynamic_slicing_config.json](../../../Config/Physics/FrontierNext/hyperelastic_fem_and_dynamic_slicing_config.json) |
| **B2** | `DifferentiablePhysicsEngineConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/differentiable_physics_engine_config.json](../../../Config/Physics/FrontierNext/differentiable_physics_engine_config.json) |
| **B3** | `ModalVibroAcousticsConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/modal_vibro_acoustics_config.json](../../../Config/Physics/FrontierNext/modal_vibro_acoustics_config.json) |
| **B4** | `GranularAndTerramechanicsConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/granular_and_terramechanics_engine_config.json](../../../Config/Physics/FrontierNext/granular_and_terramechanics_engine_config.json) |
| **B5** | `FlightAndAeroSurfacePhysicsConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/flight_and_aero_surface_physics_config.json](../../../Config/Physics/FrontierNext/flight_and_aero_surface_physics_config.json) |
| **B6** | `NavalAndSubmergedHydrodynamicsConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/naval_and_submerged_hydrodynamics_config.json](../../../Config/Physics/FrontierNext/naval_and_submerged_hydrodynamics_config.json) |
| **C1** | `ThermodynamicsAndFirePropagationConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/thermodynamics_and_fire_propagation_config.json](../../../Config/Physics/FrontierNext/thermodynamics_and_fire_propagation_config.json) |
| **C2** | `ElectromechanicsAndCircuitPhysicsConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/electromechanics_and_circuit_physics_config.json](../../../Config/Physics/FrontierNext/electromechanics_and_circuit_physics_config.json) |
| **C3** | `InteractiveBioAndSlicingPhysicsConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/interactive_bio_and_slicing_physics_config.json](../../../Config/Physics/FrontierNext/interactive_bio_and_slicing_physics_config.json) |
| **C4** | `NonEuclideanAndMultiFramePhysicsConfig` | [OrraMetal/Engine/Config/Physics/FrontierNext/non_euclidean_and_multi_frame_physics_config.json](../../../Config/Physics/FrontierNext/non_euclidean_and_multi_frame_physics_config.json) |

---

## 7. Verification Suites & Commands

### 7.1 Config Mirror & Boundary Verification

```bash
Tools/orra mirror --include-tests
```

### 7.2 Direct Metal 3.1 Compilation of All 8 `Physics/FrontierNext` Shader Units

```bash
for m in \
  OrraMetal/Engine/Physics/FrontierNext/IpcBarrierContactSolver.metal \
  OrraMetal/Engine/Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology.metal \
  OrraMetal/Engine/Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.metal \
  OrraMetal/Engine/Physics/FrontierNext/HyperelasticFemAndDynamicSlicing.metal \
  OrraMetal/Engine/Physics/FrontierNext/ModalVibroAcoustics.metal \
  OrraMetal/Engine/Physics/FrontierNext/GranularAndTerramechanicsEngine.metal \
  OrraMetal/Engine/Physics/FrontierNext/NavalAndSubmergedHydrodynamics.metal \
  OrraMetal/Engine/Physics/FrontierNext/ThermodynamicsAndFirePropagation.metal; do
  xcrun -sdk macosx metal -std=metal3.1 -fmetal-math-mode=safe -Wall -Werror \
    -IOrraMetal -IOrraMetal/Engine/Physics/FrontierNext \
    -c "$m" -o "/tmp/$(basename "$m" .metal).air"
done
```

### 7.3 Live Apple Silicon Metal 3.1 Verification Suites (`OrraMetal/tests/`)

| Wave | Verification Suite | Subsystems & Contracts Verified |
| :---: | :--- | :--- |
| **A1–A2** | [IpcBarrierAndMultiphysicsTribologyTest.mm](../../../../tests/IpcBarrierAndMultiphysicsTribologyTest.mm) | IPC $C^2$ barrier vs central FD, Tight-Inclusion CCD ($d > 0$ on thin blades/cloth), smooth friction mollifier, 7-domain Schur-complement momentum conservation (`200:1` mass ratios), 6-DOF tribology (Stribeck aquaplaning, capillary suction, Hertz rolling/spin, flash temp/sparks/squeal), CPU↔GPU parity `< 1e-4`, zero steady-state allocs |
| **A3–A4** | [ExactSymplecticAndLargeWorldGpuPhysicsTest.mm](../../../../tests/ExactSymplecticAndLargeWorldGpuPhysicsTest.mm) | SO(3) implicit-midpoint Dzhanibekov flips & $T$/$\|\mathbf{L}\|$ conservation, `1000:1` mass-ratio pivoted-$LDL^T$ stack, Baumgarte-free split impulse, isotropic circular friction cone, `50 km` FP64/`int64` sector repeatability vs `(0, 0, 0)`, 100,000-body GPU bit-exact state-hash determinism |
| **B1–B3** | [HyperelasticFemDiffPhysicsAndModalAcousticsTest.mm](../../../../tests/HyperelasticFemDiffPhysicsAndModalAcousticsTest.mm) | Inversion-safe SNH ($\det(\mathbf{F}) < 0$ recovery), HGO fiber anisotropy, von Mises & Drucker-Prager multiplicative plasticity, swept-blade cloth (`1->3`) & solid (`1->4/6`) slicing, 4-domain differentiable adjoints `< 1e-4` vs FD + Adam/L-BFGS inverse design, 6 modal presets + FEM eigenmodes + sympathetic glass shatter, CPU↔GPU parity |
| **B4–B6** | [GranularFlightAndNavalPhysicsTest.mm](../../../../tests/GranularFlightAndNavalPhysicsTest.mm) | Mohr-Coulomb/Drucker-Prager angles of repose & Bekker-Wong rutting, $360^\circ$ airfoil polar/stall/ground effect, rotorcraft BEMT/VRS/autorotation, aero cloth, Archimedes/Savitsky planing, added mass, cavitation, $19.47^\circ$ Kelvin V-wake, compartmentalized Torricelli flooding & capsize, CPU↔GPU parity |
| **C1–C4** | [ThermoElectroBioAndNonEuclideanPhysicsTest.mm](../../../../tests/ThermoElectroBioAndNonEuclideanPhysicsTest.mm) | Sealed-room $\text{O}_2$ depletion & backdraft spike, Water/Foam/CO2 suppression, latent-heat phase transitions, steel softening at `650 °C`, magnetic dipoles/Curie/Lenz braking, wet-puddle dielectric arc routing, hydraulic/gear/clutch/ratchet/pulley & power-grid sag, 5-finger tendon grasp & blade cut/deflect/bind, planetary orbits/Coriolis/mag-boots/portals/time bubbles, CPU↔GPU parity |

To compile and run any suite standalone on Apple Silicon:

```bash
xcrun clang++ -x objective-c++ -std=c++20 -O3 -fobjc-arc -Wall -Wextra -Werror \
  -IOrraMetal -IOrraMetal/Engine/Compat -IOrraMetal/Engine/Core \
  OrraMetal/tests/<SuiteName>.mm -o /tmp/<SuiteName> \
  -lz -lcompression -framework Foundation -framework Metal -framework Accelerate
/tmp/<SuiteName>
```

For studio facade conventions, unit-safe types (`GravityVector`, `Pos3Meters`, `Vel3Mps`), and strict configuration bootstrapping, see [UnitsConfigBootstrapAndStudioFacades.md](../../API/UnitsConfigBootstrapAndStudioFacades.md).
