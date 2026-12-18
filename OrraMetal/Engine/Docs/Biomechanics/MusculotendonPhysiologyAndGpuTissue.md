# OrraMetal Musculotendon Biomechanics, Unified Multi-Compartment Physiology & 40-Core Metal GPU Tissue Reference Manual

> **Scope:** Authoritative AAA studio engineering reference for all 5 source files in `OrraMetal/Engine/Biomechanics/` (`namespace engine::biomechanics`), all 3 mirrored strict JSON schemas in `OrraMetal/Engine/Config/Biomechanics/*_config.json`, all 7 curated subsystem presets under `OrraMetal/Engine/Presets/Subsystems/Biomechanics/`, the 32 biomechanics entries in `OrraMetal/Engine/Presets/Catalogs/AnimationRiggingAndBio.preset_catalog.json`, and the Apple Silicon CPU + Metal GPU verification suite `OrraMetal/tests/FrontierBiomechanicsTest.mm`:
> - **`MusculotendonAnatomy.hpp`** (`2,505` lines) — 240 Hz implicit backward-Euler damped Newton-Raphson Hill-Thelen musculotendon equilibrium solver, constant-thickness pennation kinematics, C1-smooth concentric/eccentric force-velocity & nonlinear toe+linear tendon elasticity with exact analytical strain energy, closed-form geodesic bone wrapping (`Cylinder`, `Sphere`, `Ellipsoid`, `Retinaculum`), central finite-difference virtual-work moment arms, 7-kind synovial joint taxonomy, separated unladen body mass vs. carried equipment mass, O(N) reverse-topological gravitational joint torques, reusable peer-reviewed Human Athletic (`226`-compartment) / Quadruped Predator (`96`-compartment) / Heavy Armored atlases, and IEEE-754 bitwise-deterministic `1T == 18T` execution.
> - **`PhysiologyExertion.hpp`** (`923` lines) — Zero-stamina-bar unified multi-compartment metabolic, cardiopulmonary, autonomic, and thermoregulatory engine: per-compartment alactic ATP-PCr, anaerobic glycolysis + lactate/H+ acidosis, aerobic oxidative phosphorylation ($VO_2$) constrained by Rowell functional hyperemia and cardiac output, 8–12 Hz neuromuscular fatigue tremor, EPOC oxygen debt, asymmetric 40%/60% respiratory waveforms, whole-body heat balance + evaporative sweat cooling, 5-region cutaneous blush/wetness/temperature signals, structured couplers (`SkeletonBreathDrive`, `FacialAutonomicDrive`, `VocalExertionDrive`), and bit-exact FNV-1a binary state persistence (`'OPHY'`).
> - **`GpuMuscleFasciaSkin.h` / `.hpp` / `.metal`** (`614` / `438` / `111` lines) — Shared C++20 ↔ Metal 3.1 ABI and 2-pass 40-core Metal compute pipeline: Pass 1 ping-pong Jacobi inter-compartment capsule contact resolution with exact area-preserving cross-sectional ovalization ($\pi r_{\min} r_{\max} = \pi r_{\text{live}}^2$), Pass 2 fused constant-volume muscle belly bulging, crisp Gaussian taut tendon ridge pop, geodesic bone-landmark tangential skin sliding (zero bone clipping), single-pass neighbor edge-strain micro-wrinkles, surface normal recomputation, vascular blush export, exact CPU ↔ Metal GPU numerical parity, and direct delta export into `engine::rigging::frontier::NeuralTissueTrainer::fit(...)`.
>
> **Mirror Path:** `OrraMetal/Engine/Docs/Biomechanics/MusculotendonPhysiologyAndGpuTissue.md` mirrors `OrraMetal/Engine/Biomechanics/`.
> **Companion Manuals:** [FrontierBiomechanicalRigging.md](../Rigging/FrontierBiomechanicalRigging.md) (`GpuSkinningAndMicroDeform`, `FacialRigSystem`, `NeuralTissueDeformer`, `AnatomicalSkeletonRig`, `PoweredAnimationRig`, `AutoRigBuilder`) · [AnatomicalWireframeAndAnimationModeling.md](../Tools/AnatomicalWireframeAndAnimationModeling.md) (`AnatomicalWireframeStudio`, `AnimationModelingGraph`, `CharacterWorkbench`) · [ConfigAndOverrideManual.md](../Core/ConfigAndOverrideManual.md) (`ConfigRegistry`, `ORRA_CONFIG_OVERRIDES`, strict schema validation) · [SubsystemPresetsCatalog.md](../Core/SubsystemPresetsCatalog.md) (all 7 biomechanics presets & cross-domain stacking).
>
> **Build & Composition Contract:** C++20 (`-std=c++20 -O3 -Wall -Wextra -Werror`) and Metal 3.1 (`-std=metal3.1`, `MTLMathModeSafe`, `-Werror`). Strictly opt-in composable (**`0` heap bytes** and **`0` allocations** when default-constructed / unattached), **zero arbitrary engine hard caps** (`max_muscles = 0`, `max_compartments = 0`, `max_vertices = 0`, `max_landmarks = 0` denote unbounded dynamic scaling), **`0` steady-state heap allocations** across every hot simulation/serialization/dispatch path, and **strict IEEE-754 `1T == 18T` bitwise determinism**.
>
> **Apple M5 Max Architectural Footprint & Verification Gate Targets (18-Core ARM64 CPU, 40-Core Metal GPU, Unified Memory):**
> - **Opt-In Unattached Footprint:** **`0 B` heap / `0` allocations** for default-constructed `MusculotendonRig`, `PhysiologyExertionSystem`, and `GpuMuscleFasciaSkinSystem`.
> - **Pillar 1 (`226`-Compartment Human Atlas @ `240 Hz`):** Test-suite hard gate **`< 0.08 ms` p50** single-character step (`< 0.05 ms` athletic preset budget), `0` steady-state allocs, `1T == 18T` bit-exact across 36-character (`8,136`-compartment) batches and single-character muscle chunks.
> - **Pillar 2 (`226`-Compartment Physiology @ `60 Hz`):** Test-suite hard gate **`< 5.0 µs/char` p50** (`0` steady-state allocs), **`10.81 KiB`** (`11,072 B`) bit-exact FNV-1a serialized transition blob (`24 B` header + `200 B` whole-body + `226 × 48 B` compartments).
> - **Pillar 3 (`65,536` Verts × `226` Compartments × `64` Landmarks GPU Deform):** Analytical exact GPU footprint **`8.044 MiB`** (`8,435,152 B` = `128 B/vert` + `192 B/comp` ping-pong + `48 B/landmark` + `80 B` uniforms; `~8.11 MiB` page-aligned `MTLResource::allocatedSize`), achieving **`~18.5×–18.6×` less VRAM** than UE 5.9 Chaos Flesh's conservative `150 MiB` tetrahedral FEM + ML Deformer baseline (hard gate `>= 15.0×`). Test-suite M5 Max 40-core GPU latency gate **`< 0.20 ms` p50** (`< 0.15 ms` athletic preset target) with exact CPU ↔ GPU parity (`< 1e-3 cm` pos, `< 1e-3` norm, `< 1e-4` blush), plus unbounded upward override verified at **`131,072` verts × `512` compartments**.

---

## Table of Contents

1. [Biomechanical Architecture, Opt-In Composition & Selection Trees](#1-biomechanical-architecture-opt-in-composition--selection-trees)
2. [Pillar 1 — `MusculotendonAnatomy`: 240 Hz Hill-Thelen Solver, Bone Wrapping & Synovial Joints](#2-pillar-1--musculotendonanatomy-240-hz-hill-thelen-solver-bone-wrapping--synovial-joints)
3. [Pillar 2 — `PhysiologyExertion`: Unified Multi-Compartment Bioenergetics, Cardiopulmonary & Thermal Engine](#3-pillar-2--physiologyexertion-unified-multi-compartment-bioenergetics-cardiopulmonary--thermal-engine)
4. [Pillar 3 — `GpuMuscleFasciaSkin`: 40-Core Metal Tissue Contact, Tendon Pop & Bone-Landmark Skin Sliding](#4-pillar-3--gpumusclefasciaskin-40-core-metal-tissue-contact-tendon-pop--bone-landmark-skin-sliding)
5. [Exact Byte-Offset Struct & GPU Buffer Layout Atlas (ARM64 LP64 ↔ Metal 3.1)](#5-exact-byte-offset-struct--gpu-buffer-layout-atlas-arm64-lp64--metal-31)
6. [System Ownership, Class & Configuration Relationships (`classDiagram`)](#6-system-ownership-class--configuration-relationships-classdiagram)
7. [Complete Annotated Configuration Reference (All 94 Keys Across 3 Mirrored Schemas & Presets)](#7-complete-annotated-configuration-reference-all-94-keys-across-3-mirrored-schemas--presets)
8. [Complete C++20 & Metal Compute API Reference Catalog](#8-complete-c20--metal-compute-api-reference-catalog)
9. [Compilable End-to-End C++20 & Objective-C++/Metal Production Recipes](#9-compilable-end-to-end-c20--objective-cmetal-production-recipes)
10. [Automated Verification Matrix (`tests/FrontierBiomechanicsTest.mm`), Invariants & Troubleshooting Runbook](#10-automated-verification-matrix-testsfrontierbiomechanicstestmm-invariants--troubleshooting-runbook)
11. [Complete 226-Compartment Human Athletic & 96-Compartment Quadruped Anatomy Inventory](#11-complete-226-compartment-human-athletic--96-compartment-quadruped-anatomy-inventory)
12. [Complete 32-Preset Biomechanics Catalog Matrix, Data Cardinality (`erDiagram`) & Fragment Shader Integration](#12-complete-32-preset-biomechanics-catalog-matrix-data-cardinality-erdiagram--fragment-shader-integration)
13. [Apple Silicon Execution Roofline, Metal 3.1 Compilation Contract & Extended Host Struct Atlas](#13-apple-silicon-execution-roofline-metal-31-compilation-contract--extended-host-struct-atlas)

---

## 1. Biomechanical Architecture, Opt-In Composition & Selection Trees

Most real-time character engines treat physical effort as a single scalar "stamina bar" disconnected from skeletal mechanics, and fake anatomical surface deformation with heavy tetrahedral FEM solvers (`150–280 MiB` per hero in UE 5.9 Chaos Flesh) or baked pose-space morphs that ignore fatigue, tendon tension, bone sliding, and inter-compartment volume conservation. OrraMetal replaces both with a **strictly opt-in, three-pillar physical stack** rooted in peer-reviewed human and comparative biomechanics:

1. **Pillar 1 (`MusculotendonAnatomy.hpp`):** Models individual musculotendon actuators at `240 Hz` using Hill-Thelen equilibrium dynamics, analytical geodesic bone wrapping, exact virtual-work moment arms, 7 synovial joint classes, and explicit separation of unladen anatomical body mass from carried equipment/armor mass.
2. **Pillar 2 (`PhysiologyExertion.hpp`):** Consumes live per-compartment metabolic and eccentric braking power from Pillar 1 (or whole-body fallback power) and advances **one unified exertion model** across every playable level, training space, and recorded sequence—eliminating artificial stamina bars, duplicate recharge timers, or renderer-owned fatigue hacks. Exports local `forceCapacity01` straight back into Pillar 1 and drives skeletal breathing, facial autonomic cues, vocal exertion jitter, and 5-region cutaneous blush/sweat shaders.
3. **Pillar 3 (`GpuMuscleFasciaSkin.{h,hpp,metal}`):** Packs live wrapped muscle capsules and regional vascular blush from Pillars 1–2 into a `96 B/compartment` GPU buffer and executes a two-pass 40-core Metal compute pipeline (`gpuResolveMuscleContactsKernel` + `gpuDeformMuscleFasciaSkinKernel`) inside **`8.044 MiB`** (`128 B/vertex`) for a 65,536-vertex hero, with a direct distillation bridge into `engine::rigging::frontier::NeuralTissueDeformer` (`~69.9 KiB`) for mid/distant LODs.

### 1.1 Three-Pillar Subsystem Inventory

| Pillar & Module | Source Files (`Engine/Biomechanics/`) | Mirrored JSON Config & Registry Key | Steady-State Heap Allocs | Exact Data Footprint | M5 Max Gate / Target Budget |
|---|---|---|---|---|---|
| **Pillar 1: Musculotendon Anatomy** | `MusculotendonAnatomy.hpp` (`2,505` L) | `Biomechanics/musculotendon_anatomy_config.json` (`"Biomechanics/MusculotendonAnatomy"`) | **`0`** in `step()`, `stepBatchParallel()`, `computeGravitationalJointTorques()` | `0 B` unattached; `~145 KiB` for `226`-comp / `40`-seg / `39`-joint / `9`-wrap human atlas | **`< 0.08 ms` p50** (`226` comps @ `240 Hz`, `< 0.05 ms` athletic target); `1T == 18T` IEEE-754 exact |
| **Pillar 2: Unified Physiology & Exertion** | `PhysiologyExertion.hpp` (`923` L) | `Biomechanics/physiology_exertion_config.json` (`"Biomechanics/PhysiologyExertion"`) | **`0`** in `step()`, `stepFromMusculotendon()`, `stepBatchParallel()`, `serializeStateInto()`, `restoreStateFrom()` | `0 B` unattached; `~14.5 KiB` live heap (`226` comps); **`11,072 B` (`10.81 KiB`)** serialized blob | **`< 5.0 µs/char` p50** (`226` comps @ `60 Hz`); `1T == 18T` bit-exact |
| **Pillar 3: GPU Muscle / Fascia / Skin Slide** | `GpuMuscleFasciaSkin.h` (`614` L), `.hpp` (`438` L), `.metal` (`111` L) | `Biomechanics/gpu_muscle_fascia_skin_config.json` (`"Biomechanics/GpuMuscleFasciaSkin"`) | **`0`** in `packMuscleBindings()`, `packCapsulesFromSimulation()`, `resolveMuscleContactsCpu()`, `deformSkinCpu()` | `0 B` unattached; **`8.044 MiB`** exact (`~8.11 MiB` page-aligned) for `65,536` v × `226` c × `64` lm | **`< 0.20 ms` p50** (`65K × 226` 40-core Metal GPU, `< 0.15 ms` athletic target); **`~18.5× < UE 5.9`** Chaos Flesh |

### 1.2 End-to-End Coupled Biomechanics Data & GPU Pipeline

```mermaid
flowchart LR
    POSE["Skeletal SegmentPoses[] +\nNeural Excitations[0..M-1]\n(Animation / IK / Active Ragdoll)"] --> P1

    subgraph P1["Pillar 1: MusculotendonRig (240 Hz CPU, 1T==18T)"]
        WRAP["Analytical Bone Wrapping\n(Cylinder / Sphere / Ellipsoid /\nRetinaculum Geodesics)"] --> HILL["Backward-Euler Newton-Raphson\nHill-Thelen Equilibrium\n(f_L, f_PE, f_V, Pennation, Tendon)"]
        HILL --> TORQ["Virtual-Work Moment Arms\nr = -dl_mt/dq + O(N) Gravity\n+ Co-Contraction Stiffness"]
    end

    TORQ -->|"metabolicPowerW[], eccentricBrakingPowerW[]"| P2
    P2 -->|"forceCapacities[] (0-alloc span)"| HILL

    subgraph P2["Pillar 2: PhysiologyExertionSystem (< 5 us CPU)"]
        MET["Per-Compartment Bioenergetics\n(Rowell O2 Cap, ATP-PCr,\nGlycolytic Lactate, 8-12 Hz Tremor)"] --> CARD["Cardiopulmonary & Thermal\n(VO2, EPOC, HR/SV, 40/60 Breath,\nCore/Skin Temp, Sweat, 5-Reg Blush)"]
    end

    CARD -->|"SkeletonBreathDrive"| SKEL["AnatomicalSkeletonRig\n(Ribs / Sternum / Diaphragm)"]
    CARD -->|"FacialAutonomicDrive"| FACE["FacialRigSystem\n(Nostrils / Blinks / Blush)"]
    CARD -->|"VocalExertionDrive"| VOC["VocalTractSynthesizer\n(Breath / Subglottal / Jitter)"]
    TORQ -->|"JointTorqueAccum[] + ForceCap"| RAG["PoweredAnimationRig\n(Featherstone Active Ragdoll)"]

    TORQ -->|"packCapsulesFromSimulation()"| PACK["GpuMuscleCapsuleState[M]\n(96 B/comp, 0 heap allocs)"]
    CARD -->|"regionSignals[].vascularBlush01"| PACK

    subgraph P3["Pillar 3: 40-Core Metal Compute (GpuMuscleFasciaSkin.metal)"]
        PASS1["Pass 1: gpuResolveMuscleContactsKernel\n(4-6x Jacobi Ping-Pong Capsule Contact +\nArea-Conserving Cross-Section Ovalization)"] --> PASS2["Pass 2: gpuDeformMuscleFasciaSkinKernel\n(Const-Volume Bulge + Tendon Ridge Pop +\nBone-Landmark Glide + Edge Wrinkles + Normals)"]
    end

    PACK --> PASS1
    LM["GpuBoneLandmark[L] (48 B)\n+ SkinVertexInput (48 B)\n+ SkinTopology (32 B)"] --> PASS2
    PASS2 --> OUT["GpuBioSkinVertexOutput[V] (48 B/v)\n(Pos, MicroStrain, Norm, Wrinkle,\nBlush, TendonPop, BoneSlide, Bulge)"]
    OUT -->|"Optional Offline LOD Export"| NN["NeuralTissueTrainer::fit()\n(INT8 MLP+PCA ~69.9 KiB LOD)"]
```

### 1.3 Decision Tree: Selecting Biomechanical & Tissue Deformation Tier

```mermaid
flowchart TD
    START["Select Biomechanics & Tissue Tier for Character"] --> QOPT{"Does Character Need Live\nPhysical Effort or Muscle Deform?"}

    QOPT -- "No (Background Prop /\nPure Kinematic Crowd)" --> ZERO["Do Not Attach Biomechanics\n(0 B heap, 0 CPU/GPU cost;\nStrictly opt-in composition)"]
    QOPT -- "Yes" --> QPHYS{"Needs Exertion / Fatigue /\nBreath / Blush / Vocal Coupling?"}

    QPHYS -- "Whole-body only\n(Lightweight NPC)" --> P2_GLOB["Attach PhysiologyExertionSystem\nwith globalExternalPowerW\n(0 compartments or coarse N=16;\n< 1 us/char, bit-exact save/load)"]
    QPHYS -- "True localized limb fatigue,\ntremor & anaerobic debt" --> P12["Attach MusculotendonRig (240 Hz) +\nPhysiologyExertionSystem\n(226-comp Human or 96-comp Quadruped;\n< 0.08 ms + < 5 us, 1T==18T)"]

    P2_GLOB --> QSURF
    P12 --> QSURF

    QSURF{"Required Skin / Soft-Tissue\nSurface Fidelity & View Distance?"}
    QSURF -- "Distant / Crowd LOD\n(> 15 m camera)" --> LOD_SKIN["GpuSkinningAndMicroDeform Only\n(Hybrid DQS/LBS + Self-Contact;\nZero biomechanics GPU buffers)"]
    QSURF -- "Mid-Distance Hero / Boss\n(4-15 m, Ultra-Compact VRAM)" --> LOD_NN["Distill Pillar 3 -> NeuralTissueDeformer\nvia exportNeuralTrainingDeltas()\n(~69.9 KiB INT8 MLP+PCA, < 0.02 ms GPU)"]
    QSURF -- "Close-Up Hero / Cutscene /\nInteractive Bare Skin & Tendons" --> FULL_P3["Full Pillar 3 GpuMuscleFasciaSkin\n(Pass 1 Jacobi Contact Ovalization +\nPass 2 Bulge, Tendon Pop, Bone Slide,\nWrinkles & Vascular Blush; 8.04 MiB @ 65K)"]

    FULL_P3 --> QSTYLE{"Art Direction & Archetype?"}
    QSTYLE -- "Classical Dancer / Realistic Human" --> PRE_BAL["Preset: BalletDancer_Athletic or\nTrainedDancer_240Hz_Anatomical\n(54 kg ref, 230-245 N/mm Achilles)"]
    QSTYLE -- "Armored Combatant (+25 kg Gear)" --> PRE_KNI["Preset: HeavyArmored_Knight\n(88 kg unladen + carried gear,\n6 contact iters, 0.65x evap cooling)"]
    QSTYLE -- "Creature / Digitigrade Predator" --> PRE_QUAD["Preset: Quadruped_Predator\n(96-comp atlas, v_max=14.5 lopt/s,\n310 N/mm calcaneal spring)"]
    QSTYLE -- "Stylized Action / Exaggerated Read" --> PRE_STY["Preset: Stylized_Exaggerated\n(1.45x force, 1.65x bulge, 1.55x tendon;\n100% reversible back to base realism)"]
```

### 1.4 Verified Analytical VRAM Efficiency & M5 Max Latency Budget Scorecard

> **Measurement Provenance Note:** Memory sizes below are **exact analytical footprints** computed directly from the `static_assert`-enforced ABI structures in `GpuMuscleFasciaSkin.h` and `PhysiologyExertion.hpp` (plus Metal 16 KiB shared-buffer page alignment). Latency bars reflect the **hard verification gates enforced in `OrraMetal/tests/FrontierBiomechanicsTest.mm`** and preset budget specifications (unexecuted in this read-only documentation pass; do not treat pass gates as post-hoc telemetry).

```mermaid
xychart-beta
    title "Hero Soft-Tissue GPU VRAM Footprint: OrraMetal Pillar 3 vs UE 5.9 Chaos Flesh (MiB, Lower is Better)"
    x-axis ["UE 5.9 Chaos Flesh (Min Baseline)", "OrraMetal 131K v x 512 c (2x Unbounded)", "OrraMetal 65K v x 226 c (Hero)", "OrraMetal Neural LOD (INT8)"]
    y-axis "GPU VRAM (MiB)" 0 --> 160
    bar [150.0, 16.09, 8.04, 0.07]
```

```mermaid
xychart-beta
    title "Apple M5 Max Hard Verification Latency Gates by Biomechanics Stage (Milliseconds, Lower is Better)"
    x-axis ["Pillar 2 Phys (226 c)", "Pillar 1 Muscle (226 c @ 240Hz)", "Pillar 3 GPU Deform (65K x 226)", "Combined Full Hero Gate"]
    y-axis "Frame Budget Gate (ms)" 0 --> 0.30
    bar [0.005, 0.080, 0.200, 0.285]
```

---

## 2. Pillar 1 — `MusculotendonAnatomy`: 240 Hz Hill-Thelen Solver, Bone Wrapping & Synovial Joints

**Header:** `OrraMetal/Engine/Biomechanics/MusculotendonAnatomy.hpp` (`2,505` lines)  
**Mirrored Config:** `OrraMetal/Engine/Config/Biomechanics/musculotendon_anatomy_config.json` (Registry key: `"Biomechanics/MusculotendonAnatomy"`)

### 2.1 Literature Grounding & Physical Unit Conventions

Every default constant in `MusculotendonAnatomyConfig` and `buildHumanAthleticAtlas` is anchored in peer-reviewed musculoskeletal measurements rather than arbitrary game tuning:

| Reference Anchor | Physical Data Used in `MusculotendonAnatomy.hpp` | Implementation Symbol / Default |
|---|---|---|
| **Hill (1938), Thelen (2003), Millard et al. (2013)** | Equilibrium fiber-tendon dynamics, asymmetric activation/deactivation kinetics ($\tau_{\text{act}} = 15\text{ ms}$, $\tau_{\text{deact}} = 50\text{ ms}$), constant-thickness pennation ($l_f\sin\alpha = l_{\text{opt}}\sin\alpha_0$), C1 toe+linear tendon curve ($\varepsilon_{0}^T = 4.9\%$, toe fraction $0.33$, $k_{\text{toe}} = 3.0$), concentric Hill $A_f = 0.25$, eccentric Thelen $F_{\max}^{\text{ecc}} = 1.40$. | `evalPennationCosSin`, `evalActiveForceLength`, `evalPassiveForceLength`, `evalForceVelocity`, `evalTendonForceAndEnergy`, `detail::bakeTendonCurve` |
| **Moltubakk et al. (2018)** | Trained classical dancer calf architecture: `55 mm` medial gastrocnemius fascicle (`optimalFiberLengthM = 0.055f`), `207 mm` Achilles tendon slack length (`tendonSlackLengthM = 0.207f`), `230 N/mm` (`230,000 N/m`) Achilles stiffness at `54 kg` reference body mass, allometrically scaled by $(M / M_{\text{ref}})^{1/3}$. | `achilles_reference_stiffness_n_per_m = 230000.0`, `reference_body_mass_kg = 54.0`, `buildHumanAthleticAtlas` |
| **Bruno et al., Riem et al., Zheng et al., Female Sprint MRI** | 17-segment thoracolumbar spine (`L5..L1` + `T12..T1`), whole-body regional muscle volumes (e.g., SCM `44.15 cm^3`/side, multifidus `161 cm^3`/side, erector spinae `370 cm^3`/side, deltoid `235 cm^3`, biceps `87 cm^3`, triceps `233 cm^3`, gluteus maximus `765 cm^3`, quadriceps `RF 234 / VL 531 / VI 464 / VM 326 cm^3`), specific tension `268,000 Pa`, muscle density `1060 kg/m^3`, tendon density `1120 kg/m^3`. | `buildHumanAthleticAtlas` (`226` compartments, `40` segments, `39` joints, `9` wrap surfaces) |
| **Charlton & Johnson (2001), Garner & Pandy (2000)** | Closed-form geodesic obstacle wrapping over anatomical cylinders, spheres, ellipsoids, and fibrous pulley retinacula. | `solveWrappedPathSegment`, `WrapSurfaceDef`, `WrapSurfaceWorld` |

**Unit Discipline (Strict Zero-Ambiguity Rule):**
- **Geometry, poses, offsets, radii, and GPU coordinates:** **centimeters (`cm`)** (`kBioCmToM = 0.01f`, `kBioMToCm = 100.0f`), matching OrraMetal's `SkeletonData` / `PoseBuffer` / Metal skinning conventions.
- **Internal Hill-Thelen biomechanics, forces, energies, and torques:** strict **SI units** (`m`, `m/s`, `kg`, `N`, `N/m`, `N·m`, `J`, `W`, `Pa`, `rad`, `rad/s`), converted cleanly at the boundary (`pathLenCm * kBioCmToM`, `leverM = (ins - jointWorld) * kBioCmToM`).
- **Coordinate Frame:** Right-handed **Z-up** (`gravity = (0, 0, -gravityMS2)`), `+X` anterior/forward, `+Y` left, `-Y` right.

### 2.2 Complete Mathematical Formulation of the 240 Hz Hill-Thelen Equilibrium Solver

#### 1. Architectural Peak Force & Series Damping Baking (`MusculotendonDef::bakeDerivedConstants`)
When `peakIsometricForceN <= 0` and `volumeM3 > 0`, peak isometric force is derived from total musculotendon volume $V_{mt}$ by partitioning contractile and tendinous cross-sectional areas under equal axial tension $F_0$:

$$F_0 = \frac{V_{mt}}{\dfrac{l_{\text{opt}}}{\sigma_0} + \dfrac{l_{ts}}{E_T \, \varepsilon_0^T}}$$

where $\sigma_0 =$ `specific_tension_pa` (`268,000 Pa`), $E_T =$ `tendon_youngs_modulus_gpa` $\times 10^9$ (`1.2 GPa`), and $\varepsilon_0^T =$ `tendonStrainAtF0` (`0.049`). When an explicit secant stiffness override `tendonStiffnessNPerM > 0` is supplied (such as the `230,000 N/m` Achilles complex), effective reference strain is derived directly as:

$$\varepsilon_{0,\text{eff}}^T = \operatorname{clamp}\!\left(\frac{F_0}{k_T \, l_{ts}}, \; 0.004, \; 0.25\right)$$

Parallel fiber dashpot damping (`fiberDampingNsPerM`) uses the tissue-calibrated critical-damping expression capped to Millard's lightweight fiber damping ceiling for unconditional Newton convergence:

$$c_f = \min\!\left(2\zeta \sqrt{k_{\text{eff}}\left(m_m + \frac{m_t}{3}\right)}, \; 3 \cdot \frac{0.05 \, F_0}{v_{\max} \, l_{\text{opt}}}\right)$$

#### 2. Constant-Thickness Pennation Kinematics (`evalPennationCosSin`)
Muscle fascicles rotate as they shorten while conserving aponeurosis thickness $h = l_{\text{opt}} \sin(\alpha_0)$, clamped geometrically at `kMaxPennationRad = 1.4311699866 rad` (`82°`) to prevent singular $\cos(\alpha) \to 0$:

$$\sin(\alpha) = \operatorname{clamp}\!\left(\frac{l_{\text{opt}}\sin\alpha_0}{\max(l_f, 10^{-5})}, \; 0, \; \sin(82^\circ)\right), \qquad \cos(\alpha) = \sqrt{\max(10^{-6}, \; 1 - \sin^2\alpha)}$$

#### 3. Active Force-Length $f_L(\tilde{l})$ & Passive Exponential Elasticity $f_{PE}(\tilde{l})$
With normalized fiber length $\tilde{l} = l_f / l_{\text{opt}}$:

$$f_L(\tilde{l}) = \exp\!\left(-\frac{(\tilde{l} - 1)^2}{\gamma}\right), \qquad \gamma = \text{active\_gamma} = 0.45$$

For $\tilde{l} > 1$ (zero when $\tilde{l} \le 1$), with $k_{PE} = 4.0$, $\varepsilon_0^M = 0.60$, and exponent clamped to `12.0`:

$$f_{PE}(\tilde{l}) = \frac{\exp\!\left(\min\!\left(12, \; k_{PE}\frac{\tilde{l}-1}{\varepsilon_0^M}\right)\right) - 1}{e^{k_{PE}} - 1}, \qquad \frac{\partial f_{PE}}{\partial \tilde{l}} = \frac{k_{PE}}{\varepsilon_0^M}\frac{\exp(\cdots)}{e^{k_{PE}} - 1}$$

#### 4. C1-Smooth Concentric & Eccentric Force-Velocity $f_V(\tilde{v})$
With normalized fiber velocity $\tilde{v} = v_f / (v_{\max} \, l_{\text{opt}})$ ($\tilde{v} < 0$ concentric shortening, $\tilde{v} = 0$ isometric, $\tilde{v} > 0$ eccentric lengthening), shape constant $A_f = 0.25$, maximal eccentric multiplier $F_{\text{len}} = 1.40$, and isometric slope $S_0 = 1 + 1/A_f$:

$$f_V(\tilde{v}) = \begin{cases} 0, & \tilde{v} \le -0.999 \quad (\text{slope floor } 0.02) \\ \dfrac{1 + \tilde{v}}{1 - \tilde{v}/A_f}, & -0.999 < \tilde{v} \le 0 \\ 1 + (F_{\text{len}} - 1)\dfrac{\tilde{v}}{\tilde{v} + c_{\text{ecc}}}, & \tilde{v} > 0, \quad c_{\text{ecc}} = \dfrac{F_{\text{len}} - 1}{S_0} \end{cases}$$

Both branches share exact value $f_V(0) = 1$ and exact derivative $f_V'(0^-) = f_V'(0^+) = S_0 = 1 + 1/A_f$, guaranteeing $C^1$ smoothness across the isometric transition for Newton-Raphson equilibrium!

#### 5. C1-Continuous Nonlinear Toe + Linear Tendon Curve & Exact Strain Energy
Precomputed once in `detail::bakeTendonCurve(eps0T, toeFrac, kToe)` with $\varepsilon_{\text{toe}} = \rho \, \varepsilon_0^T$ ($\rho = 0.33$, $k_{\text{toe}} = 3.0$), $f_{\text{toe}}$ and $k_{\text{lin}}$ solved analytically so that $f_T(\varepsilon_{\text{toe}})$ and $f_T'(\varepsilon_{\text{toe}})$ are $C^1$-continuous and $f_T(\varepsilon_0^T) = 1.0$:

$$f_T(\varepsilon) = \begin{cases} 0, & \varepsilon \le 0 \\ f_{\text{toe}} \dfrac{e^{k_{\text{toe}} \varepsilon / \varepsilon_{\text{toe}}} - 1}{e^{k_{\text{toe}}} - 1}, & 0 < \varepsilon \le \varepsilon_{\text{toe}} \\ f_{\text{toe}} + k_{\text{lin}}(\varepsilon - \varepsilon_{\text{toe}}), & \varepsilon > \varepsilon_{\text{toe}} \end{cases}$$

Exact analytical elastic strain energy $E_T(\varepsilon) = F_0 l_{ts} \int_0^{\varepsilon} f_T(s)\,ds$ satisfies thermodynamic consistency $\dfrac{dE_T}{dl_T} = F_T$ to $< 10^{-3}$ relative error (explicitly asserted in `FrontierBiomechanicsTest.mm` Suite 1.2!), enabling real plyometric stretch-shortening energy storage (`> 8 J` in the Achilles landing proof) and push-off recoil.

#### 6. First-Order Asymmetric Thelen Activation Dynamics
Using exact exponential integration (unconditionally stable for any $\Delta t_{\text{sub}}$), excitation $u \in [0.005, 1]$ drives activation $a \in [0.005, 1]$ with activation-dependent calcium uptake/release time constants:

$$\tau(u, a) = \begin{cases} \tau_{\text{act}}(0.5 + 1.5a), & u > a \\ \dfrac{\tau_{\text{deact}}}{0.5 + 1.5a}, & u \le a \end{cases}, \qquad a_{n+1} = a_n + (u - a_n)\left(1 - e^{-\Delta t_{\text{sub}} / \tau}\right)$$

#### 7. Implicit Backward-Euler Damped Newton-Raphson Fiber-Tendon Equilibrium
At each `240 Hz` substep ($\Delta t_{\text{sub}} = 1 / \text{sim\_hz} \approx 4.167\text{ ms}$), `integrateSingleMuscleSubstep` enforces series force equilibrium between pennated muscle fiber force and tendon force with backward-Euler fiber velocity $v_f = (l_f - l_{f,\text{prev}})/\Delta t_{\text{sub}}$ and kinematic constraint $l_T = l_{mt} - l_f\cos\alpha$:

$$R(l_f) = \Big(F_{0,\text{eff}} \, a \, f_L(\tilde{l}) \, f_V(\tilde{v}) + F_0 \, f_{PE}(\tilde{l}) + c_f \, v_f\Big)\cos\alpha - F_T\!\left(\frac{l_{mt} - l_f\cos\alpha - l_{ts}}{l_{ts}}\right) = 0$$

where $F_{0,\text{eff}} = F_0 \cdot \operatorname{clamp}(\text{fatigueScale}, 0.05, 2.0) \cdot \text{stylizationForceGain}$. Because every term in $\dfrac{dR}{dl_f}$ is strictly positive:

$$\frac{dR}{dl_f} = \left(F_{0,\text{eff}} a f_L \frac{f_V'}{v_{\max} l_{\text{opt}} \Delta t_{\text{sub}}} + F_0 \frac{f_{PE}'}{l_{\text{opt}}} + \frac{c_f}{\Delta t_{\text{sub}}}\right)\cos\alpha + \frac{k_T}{\cos\alpha} > 0$$

the residual $R(l_f)$ is strictly monotonic, converging in `<= 6` clamped Newton steps (`step` clamped to `±0.15 * l_opt`, stopping at $|R| \le 10^{-4} F_0$) with **zero stiffness blow-up even for `310,000 N/m` tendons**.

#### 8. Mechanical Power, Metabolic Heat, Co-Contraction Stiffness & Volume-Conserving Bulge
From converged $(l_f, v_f, a, F_{\text{active}}, F_T, k_T)$:
- **Eccentric braking power:** $P_{\text{ecc}} = \max(0, \; F_{\text{active}} \, v_f)$ (W; absorbed during active lengthening $v_f > 0$).
- **Concentric mechanical power:** $P_{\text{conc}} = \max(0, \; -F_{\text{active}} \, v_f)$ (W; positive shortening work $v_f < 0$).
- **Umberger-inspired metabolic demand (feeds Pillar 2):**
  $$P_{\text{met}} = (40a + 20a^2)\,m_{\text{muscle}} + P_{\text{conc}} + \begin{cases} 1.25\,P_{\text{conc}}, & v_f < 0 \\ 0.30\,P_{\text{ecc}}, & v_f \ge 0 \end{cases}$$
- **Series co-contraction stiffness:** $k_{\text{fiber}} = \dfrac{12 F_{0,\text{eff}} a}{l_{\text{opt}}} + \dfrac{F_0 f_{PE}'}{l_{\text{opt}}}$, $k_{\text{series}} = \dfrac{k_{\text{fiber}} k_T}{k_{\text{fiber}} + k_T} \cdot \text{coContractionStiffnessGain}$. When an antagonist muscle is linked via `linkAntagonistPair(mA, mB)`, joint rotational stiffness accumulates $K_{\text{joint}} += r^2 \, k_{\text{series}} \cdot \big(1 + 0.5\min(a_{\text{ag}}, a_{\text{ant}})\big)$.
- **Constant-volume radial belly radius (feeds Pillar 3):**
  $$r_{\text{iso}} = \frac{r_{\text{rest}}}{\sqrt{\max(0.45, \; \tilde{l})}}, \qquad r_{\text{live}} = \max\!\Big(0.35\,r_{\text{rest}}, \; r_{\text{rest}} + (r_{\text{iso}} - r_{\text{rest}})\,g_{\text{bulge}} + 0.08\,r_{\text{rest}}\,a\,g_{\text{bulge}}\Big)$$

### 2.3 Closed-Form Analytical Geodesic Bone Wrapping & Virtual-Work Moment Arms

Without obstacle wrapping, muscles spanning flexed joints (such as the quadriceps over the femoral condyle at `95°` knee flexion) cut straight through bone, collapsing length and **catastrophically inverting extensor torque into flexor torque**. `solveWrappedPathSegment()` implements four exact analytical obstacle solvers (`WrapSurfaceKind`):

| `WrapSurfaceKind` | Geometry & Local Frame (`WrapSurfaceWorld`) | Closed-Form Geodesic Solver | Primary Anatomical Usage |
|---|---|---|---|
| `Cylinder` (`1`) | Right circular cylinder of radius `radiiCm.x` along `axisZ`; `axisX` = anatomical wrap side (`wrapSideBias` `+1` / `-1` / `0`) | Evaluates both CCW and CW circle tangent arcs, enforces anatomical side bias so deep-flexion chords never snap through bone, computes exact helical geodesic length $\sqrt{(d_P + R\Delta\theta + d_S)^2 + \Delta z^2}$ and exact world tangent points `tangentStartCm`, `tangentEndCm`. | Femoral condyle / patellar groove (`R = 3.6 cm`), digitigrade stifle cylinder (`R = 3.8 cm`) |
| `Sphere` (`2`) | Sphere of radius `radiiCm.x` centered at `centerCm` | Exact great-circle tangent arc $\Delta\theta = \theta - \arccos(R/r_P) - \arccos(R/r_S)$ with antipodal `+X` plane fallback; $l = \sqrt{r_P^2 - R^2} + R\Delta\theta + \sqrt{r_S^2 - R^2}$. | Humeral head / deltoid & biceps long head (`R = 2.8 cm`) |
| `Ellipsoid` (`3`) | Tri-axial ellipsoid `(rx, ry, rz) = radiiCm` | Maps endpoints into unit-sphere scaled space $\mathbf{p}_U = \mathbf{p}_L \oslash \mathbf{r}$, computes exact unit-sphere tangents, maps back to ellipsoid surface, and integrates an 8-segment geodesic arc (`kArcSamples = 8`). | Thoracic ribcage (`10.5 × 14.0 × 16.5 cm`) for obliques, transversus abdominis, serratus, latissimus dorsi |
| `Retinaculum` (`4`) | Fibrous pulley aperture of radius `radiiCm.x` in local `z = 0` plane | Intersects segment with `z = 0` plane; if $x^2 + y^2 > R^2$, projects crossing onto circle boundary $R$ to prevent tendon bowstringing across joints. | Wrist extensor/flexor retinaculum (`R = 2.2 cm`), ankle extensor retinaculum (`R = 2.8 cm`) |

**Exact Virtual-Work Moment Arm (`computeMomentArmPrimaryM`):**  
Rather than approximating lever arms from straight lines, `MusculotendonRig` applies the Principle of Virtual Work ($\tau\,\delta q = -F_{mt}\,\delta l_{mt}$) via central finite differences around the primary joint axis `axisPrimary` with step $\varepsilon =$ `moment_arm_fd_eps_rad` (`0.002 rad`):

$$r(q) = -\frac{l_{mt}(q + \varepsilon) - l_{mt}(q - \varepsilon)}{2\varepsilon}, \qquad \tau_{\text{primary}} = r(q) \cdot F_T$$

When rotating the child segment by $\pm\varepsilon$, any wrap surface attached to `jnt.childSegment` is rotated rigidly alongside the bone. At `95°` knee flexion around a `3.6 cm` femoral condyle cylinder, the wrapped quadriceps preserves an exact `+3.6 cm` (`+0.036 m`) extensor moment arm, whereas enabling the negative-control switch `MusculotendonStepInput::bypassWrapping = true` cuts behind the knee and inverts the sign to negative!

### 2.4 Synovial Joint Taxonomy, Separated Mass & Gravitational Torques

`MusculotendonAnatomy.hpp` distinguishes all **7 anatomical synovial joint classes** (`SynovialJointKind`), each exposing `synovialJointDofCount()` and `synovialJointKindName()`:

| `SynovialJointKind` | Enum Value | DoF Count | Biomechanical Kinematics | Example Joints in `buildHumanAthleticAtlas` |
|---|---|---|---|---|
| `BallAndSocket` | `0` | `3` | 3-axis spherical rotation | Glenohumeral shoulders, acetabulofemoral hips |
| `Hinge` | `1` | `1` | Uniaxial flexion/extension | Humeroulnar elbows, talocrural ankles, toe IP/MTP |
| `Pivot` | `2` | `1` | Uniaxial axial twist | Atlantoaxial cervical pivot (`C1–C2`) |
| `Gliding` | `3` | `2` | Plane sliding / small coupled roll | Scapulothoracic glide, patellofemoral glide |
| `Condyloid` | `4` | `2` | Biaxial + optional `flexionAxialAllowanceRatio` | Radiocarpal wrists, atlanto-occipital head, tibiofemoral knees (`0.35` flexion-coupled axial twist) |
| `Saddle` | `5` | `2` | Reciprocal biaxial saddle | Sternoclavicular joints (and 1st CMC thumb) |
| `Coupled` | `6` | `3` | Multi-segment coupled vertebral facets | All 17 thoracolumbar spine joints (`L5..L1`, `T12..T1`) |

**Strict Body Mass vs. Carried Mass Separation:**  
Every `BodySegmentDef` stores `segmentBodyMassKg` (unladen anatomical tissue, `bodyComLocalCm`) completely separately from `carriedMassKg` (armor, footwear, packs, held weapons at `carriedComLocalCm`), adjustable live via `setSegmentCarriedMass()`. Adding `+25 kg` of armor or weapons:
1. **Never mutates** `unladenBodyMassKg`, muscle volumes (`volumeM3`), or peak isometric forces (`peakIsometricForceN`).
2. **Accurately shifts** `WholeBodyMassProperties::totalComCm` and `comShiftCm`.
3. **Accurately increases** O(N) reverse-topological gravitational joint torques (`computeGravitationalJointTorques`) on every supporting joint proximal to the carried load, plus passive elastic ligament restoring torque (`4 * passiveStiffnessNmPerRad` outside `[minPrimaryRad, maxPrimaryRad]`) and viscous damping (`-qd * passiveDampingNmsPerRad`).

### 2.5 Reusable Built-In Anatomical Atlases

| Builder Function | Segments | Joints | Wrap Surfaces | Muscle Compartments | Default Mass Split | Highlight Calibration |
|---|---|---|---|---|---|---|
| `buildHumanAthleticAtlas(cfg, 54.0f, 5.0f)` | `40` (Pelvis + `17` spine + Neck/Head + `2×10` appendicular) | `39` (all 7 `SynovialJointKind`s) | `9` (`2` Sphere humeral, `2` Cyl femoral condyle, `2` Ret wrist, `2` Ret ankle, `1` Ellip thorax) | **`226`** (`66` trunk + `32` neck/shoulder + `40` arm/hand + `88` pelvis/leg/foot) | `54.0 kg` unladen + `5.0 kg` carried | Moltubakk `55 mm` gastroc / `207 mm` Achilles / `230 kN/m`; antagonist links (`biceps↔triceps`, `quad↔hamstring`, `medGastroc↔tibAnt`) |
| `buildQuadrupedAtlas(cfg, 68.0f, 0.0f)` | `20` (Pelvis, Lumbar, Thorax, Neck, Head, Tail + `2×7` limb) | `19` (digitigrade stifle & hock) | `2` (bilateral stifle cylinders `R = 3.8 cm`) | **`96`** (`48`/side across gallop spine, forelimb, hindlimb) | `68.0 kg` unladen + `0.0 kg` carried | Elongated `265 mm` spring calcaneal tendon (`0.22 × achillesReferenceStiffnessNPerM` per slip) |
| `buildHeavyArmoredAtlas(cfg, 88.0f, 25.0f)` | `40` | `39` | `9` | **`226`** (allometrically scaled to `88 kg` unladen!) | `88.0 kg` unladen + `25.0 kg` carried | Heavy unladen musculature cleanly separated from `+25 kg` plate armor & weapon CoM/torque burden |

### 2.6 Deterministic `1T == 18T` Parallel Execution Contract

Both intra-rig parallelism (`rig.step(in, dt, maxThreads)` splitting muscles into chunks of `parallel_grain_size = 16`) and multi-character batch parallelism (`MusculotendonRig::stepBatchParallel(rigs, inputs, summaries, dt, maxThreads)`) dispatch independent muscle/rig workers through `engine::core::allCoreTeam().parallelForDeterministic(...)` and perform all joint-torque and summary reductions in **strict canonical ascending muscle index order `0..N-1`**. Combined with `MusculotendonState::bitwiseEqual()` and `JointTorqueAccum::bitwiseEqual()` (which compare exact IEEE-754 `std::bit_cast<uint32_t>` lanes while ignoring ARM64 `simd_float3` undefined padding lane 3), single-threaded and 18-core execution are **100% bitwise identical**.

---

## 3. Pillar 2 — `PhysiologyExertion`: Unified Multi-Compartment Bioenergetics, Cardiopulmonary & Thermal Engine

**Header:** `OrraMetal/Engine/Biomechanics/PhysiologyExertion.hpp` (`923` lines)  
**Mirrored Config:** `OrraMetal/Engine/Config/Biomechanics/physiology_exertion_config.json` (Registry key: `"Biomechanics/PhysiologyExertion"`)

### 3.1 Architecture: Zero Legacy Stamina Bars

In real human movement, sprinting uphill depletes the calves, quadriceps, and glutes while leaving the biceps and forearms nearly fresh for a crisp guard or pull-up—yet whole-body cardiac output, ventilation, oxygen debt (EPOC), and core temperature rise globally and constrain systemic oxygen delivery (**Rowell functional hyperemia ceiling**). `PhysiologyExertionSystem` implements this exact physiology with **zero steady-state heap allocations** and **`< 5.0 µs/character` p50** across all `226` compartments:
- No global scalar stamina counter.
- No separate recharge timer or renderer-owned recovery path.
- Single source of truth advancing once per live simulation step (`step()` or `stepFromMusculotendon()`), preserving exact metabolic, cardiovascular, and thermal state across live station/map transitions via zero-alloc FNV-1a binary serialization.

### 3.2 Multi-Compartment Metabolic, Fatigue & Recovery State Machine

```mermaid
stateDiagram-v2
    [*] --> AerobicRest: "initialize() / attachToMusculotendonRig()\n(ATP-PCr=1.0, Lactate=0.9 mmol/L, HR=54 bpm)"

    AerobicRest --> SteadyAerobic: "demandW <= localAeroCapW\n(Oxidative flux covers 100% demand)"
    SteadyAerobic --> AerobicRest: "demandW -> basal\n(HR/RR decay to rest)"

    SteadyAerobic --> AlacticBurst: "demandW > localAeroCapW\n(Anaerobic deficit > 0;\nATP-PCr absorbs 25-100% burst)"
    AerobicRest --> AlacticBurst: "Explosive sprint / jump / parry\n(Immediate phosphagen draw)"

    AlacticBurst --> AnaerobicGlycolytic: "PCr drops below (1 - lactate_onset_threshold_01)\nor deficit exceeds PCr share\n(Lactate rises up to 18 mmol/L; EPOC accumulates)"
    AlacticBurst --> EpocRecovery: "demandW <= localAeroCapW\n(Aerobic surplus resynthesizes PCr, tau=24 s)"

    AnaerobicGlycolytic --> TremorAndForceFloor: "localFatigue01 > tremor_onset_fatigue_01 (0.45)\n(8-12 Hz neuromuscular tremor;\nforceCapacity01 -> fatigue_force_floor 0.28)"
    TremorAndForceFloor --> EpocRecovery: "Exertion stops / drops aerobic\n(HR remains elevated by EPOC debt)"
    AnaerobicGlycolytic --> EpocRecovery: "demandW <= localAeroCapW"

    EpocRecovery --> SteadyAerobic: "PCr resynthesized (tau=24 s) ->\nLactate cleared (tau=180 s) ->\nEPOC repaid (tau=95 s)"
    EpocRecovery --> AlacticBurst: "Renewed burst before full clearance\n(Compounds existing acidosis & EPOC!)"

    state "Live Map / Station Transition" as TRANS
    TremorAndForceFloor --> TRANS: "serializeStateInto() ('OPHY' + FNV-1a)"
    EpocRecovery --> TRANS: "serializeStateInto() ('OPHY' + FNV-1a)"
    TRANS --> TremorAndForceFloor: "restoreStateFrom() (Bit-exact, 0 allocs)"
    TRANS --> EpocRecovery: "restoreStateFrom() (Bit-exact, 0 allocs)"
```

### 3.3 Complete Governing Bioenergetic, Cardiopulmonary & Thermal Equations

#### 1. Whole-Body Aerobic Power & Rowell Functional Hyperemia Ceiling
Using `kO2EnergyJPerLiter = 20900.0f` ($\approx 20.9\text{ kJ/L O}_2$ oxidized):

$$P_{\text{aero,max}} = \frac{VO_{2\max} \cdot M_{\text{body}}}{60000} \cdot 20900 \text{ W}, \qquad P_{\text{rest}} = \frac{VO_{2,\text{rest}} \cdot M_{\text{body}}}{60000} \cdot 20900 \text{ W}$$

Cardiac output $\dot{Q} = (\text{HR} \cdot \text{SV}) / 1000\text{ L/min}$ defines normalized perfusion $p_c = \operatorname{clamp}(\dot{Q}/\dot{Q}_{\max}, 0.20, 1.0)$. A pre-pass sums requested aerobic demand across all working compartments where each isolated compartment can hyperemically draw up to $(1.2 + 1.8p_c)$ of its mass share (capped at $0.45 P_{\text{aero,max}}$). Whenever whole-body requested aerobic power exceeds $P_{\text{avail}} = P_{\text{aero,max}}(0.35 + 0.65p_c)$, `o2DeliveryScale` throttles every compartment proportionally—accurately reproducing cardiovascular oxygen competition during full-body sprinting!

#### 2. Per-Compartment ATP-PCr, Anaerobic Glycolysis, Local Fatigue & Tremor
For each compartment $i$ with wet muscle mass $m_i$, demand $P_i$, eccentric braking power $P_{i,\text{ecc}}$, and anaerobic deficit $P_{i,\text{ana}} = \max(0, P_i - P_{i,\text{aero}})$:
- **Alactic Phosphagen (ATP-PCr):** Capacity $E_{\text{PCr},i} = C_{\text{PCr}} \, m_i$ (`420 J/kg`). While $P_{i,\text{ana}} > 0$, PCr covers fraction $0.25 + 0.75\operatorname{clamp}(\text{PCr}_i / 0.35, 0, 1)$ of the deficit immediately. During aerobic surplus ($P_{i,\text{ana}} = 0$), PCr resynthesizes exponentially with time constant `atp_pcr_resynthesis_tau_sec` (`24 s`) scaled by `aeroSurplus01`.
- **Anaerobic Glycolysis & Lactate:** Residual deficit $P_{\text{glyco}}$ plus PCr-depletion trigger above `lactate_onset_threshold_01` (`0.35`) drives lactate production:
  $$\Delta\text{Lac}_i = \left(0.42 \, I_{\text{glyco}} + 0.0008 \, \frac{P_{i,\text{ecc}}}{m_i}\right)\Delta t, \qquad \text{Lac}_i \in [\text{0.9}, \; \text{lactate\_max\_mmol\_l}]$$
  Calibrated to reach `12–16 mmol/L` after `35–60 s` of maximal sprint; clears during aerobic recovery with time constant `lactate_clearance_tau_sec` (`180 s`).
- **Peripheral Fatigue & Exported Force Capacity (Zero `std::pow` Hot Path):**
  With $d_{\text{PCr}} = 1 - \text{PCr}_i$ and normalized lactate $\tilde{L} = (\text{Lac}_i - 0.9)/(\text{Lac}_{\max} - 0.9)$:
  $$F_{\text{fat},i} = \operatorname{clamp}\!\Big(0.44 \, d_{\text{PCr}}\sqrt{d_{\text{PCr}}} + 0.76 \, \tilde{L}(0.90 + 0.10\tilde{L}), \; 0, \; 1\Big)$$
  $$\text{forceCapacity01}_i = \max\!\Big(f_{\text{floor}}, \; 1 - (1 - f_{\text{floor}})F_{\text{fat},i}\Big), \qquad f_{\text{floor}} = 0.28$$
- **Physiological 8–12 Hz Neuromuscular Tremor:** Activates smoothly whenever $F_{\text{fat},i} > \text{tremor\_onset\_fatigue\_01}$ (`0.45`), shifting frequency downward slightly under severe exhaustion ($f_{\text{tr}} = f_{\text{base}}(1 - 0.16\,t_{\text{frac}})$, e.g. `9.5 -> 7.98 Hz`) and scaling sinusoidal `tremorForceDelta` quadratically with $t_{\text{frac}}^2$ up to `tremor_max_amplitude` (`0.08`).

#### 3. EPOC Oxygen Debt, Heart Rate, Stroke Volume & 40%/60% Respiratory Waveform
- **EPOC Debt:** Accumulates $\Delta O_{2,\text{debt}} = (\sum P_{i,\text{ana}}\Delta t)/20900\text{ L}$ and repays exponentially with `oxygen_debt_epoc_tau_sec` (`95 s`, clamped `[0, 18] L`), driving elevated post-exercise $VO_2$, HR, and ventilation for minutes after effort stops!
- **Heart Rate & Stroke Volume:** `hrDrive01 = clamp(max(vo2Fraction01, epocDrive01) + thermalHrDrift + 0.22 * autonomicThreat01, 0, 1)` tracks asymmetrically (`hr_rise_tau_sec = 14 s` rising, `hr_recovery_tau_sec = 32 s` recovering). Stroke volume rises along a concave curve plateauing at `50%` `hrDrive01`.
- **Asymmetric Respiratory Cycle:** Lactate acidosis adds up to `+0.35` ventilatory drive (`respDrive01`). Continuous `breathPhaseRad` advances at $\text{RR}/60\text{ Hz}$ and shapes a realistic **40% inhale / 60% exhale** raised-cosine volume wave (`breathWave01` $\in [0,1]$) and signed sinusoidal flow (`breathFlowNorm` $\in [-1, +1]$).

#### 4. Thermoregulation, Evaporative Sweat Cooling & 5-Region Cutaneous Signals
Metabolic inefficiency generates heat $P_{\text{heat}} = (P_{\text{rest}} + \sum P_i)(1 - \eta_{\text{met}})$ ($\eta_{\text{met}} = 0.25$). Dry convective loss accounts for wind (`airSpeedMPerS`) and clothing insulation (`clothingInsulationClo`). Above `sweat_onset_core_delta_c` (`+0.25 °C`), sweat rate ramps toward `max_sweat_rate_l_per_hr` (`1.6 L/h`) providing latent cooling ($2.43\text{ MJ/L}$ attenuated by `relativeHumidity01` and `cloFactor`). Core temperature integrates against $M_{\text{body}} \cdot c_p$ (`3470 J/(kg·°C)`). Vasodilation and local compartment demand synthesize 5 anatomical surface channels (`PhysiologySurfaceRegion`):

| `PhysiologySurfaceRegion` | Enum | Mapped `AnatomicalRegion`s | Blush Weight | Sweat Weight | Downstream Shader Consumer |
|---|---|---|---|---|---|
| `FaceCheeks` | `0` | `NeckHead` | `1.18×` | `0.85×` | Burley SSS hemoglobin flush + facial brow/cheek sweat film (`0..48 µm`) |
| `NeckChest` | `1` | `ShoulderArm` | `1.00×` | `1.15×` | Clavicle/sternum sheen & capillary flush |
| `ForearmsHands` | `2` | `ForearmHand` | `0.72×` | `0.70×` | Dorsal hand/forearm micro-tremor & vascular blush |
| `TorsoBack` | `3` | `Trunk` | `0.82×` | `1.25×` | High-density eccrine torso sweat wetting (`WeatheringField` / cloth dampness) |
| `LowerLimbs` | `4` | `PelvisHip`, `Thigh`, `CalfAnkle`, `FootDigit` | `0.65×` | `0.80×` | Calf/thigh flush & local tremor telemetry |

### 3.4 Downstream Couplers & Bit-Exact Live State Serialization

Three zero-allocation value-returning export methods couple `PhysiologyExertionSystem` cleanly across the engine without introducing header cycles:
- **`exportSkeletonBreathDrive()` → `SkeletonBreathDrive`:** Supplies `breathPhaseRad`, `breathWave01`, `exertion01`, `ribExpansionScale` (`1.0..1.85×`), `sternumLiftScale` (`1.0..1.95×`), and `diaphragmDescentScale` (`1.0..1.75×`) for `AnatomicalSkeletonRig::solveSpineAndBreathing()`.
- **`exportFacialAutonomicDrive()` → `FacialAutonomicDrive`:** Supplies inhale-synchronized `nostrilFlare01`, `mouthBreathOpen01` (physiological oronasal transition onset at `30 L/min` minute ventilation!), `blinkRateMultiplier` (`1.0..1.45×`), `eyelidFatigueDroop01`, `facialBlush01`, and `browTension01` for `FacialRigSystem`.
- **`exportVocalExertionDrive()` → `VocalExertionDrive`:** Supplies `exertion01`, `fatigue01`, `breathPhase01` (`[0..1)` matching `VocalBiomechanicalState::breathPhase01`), `subglottalPressure01`, `vocalJitter01`, `aspirationGain01`, and `inhaling` for `VocalTractSynthesizer`.

**Bit-Exact Transition Persistence (`serializeStateInto` / `restoreStateFrom`):**  
Writes a 24-byte `SerializedHeader` (`magic = 0x4F504859u` `'OPHY'`, `version = 1u`, `compartmentCount`, `FNV-1a 64-bit payloadChecksum`) followed by raw `CardiopulmonaryThermalState` (`200 B`) and `CompartmentMetabolicState[N]` (`48 B × N`). Restoring into an already-sized rig performs **zero heap allocations**, restores every float bit-for-bit (`memcmp == 0`), and rejects any truncated, version-mismatched, or single-bit-flipped blob cleanly (`returns false`).

---

## 4. Pillar 3 — `GpuMuscleFasciaSkin`: 40-Core Metal Tissue Contact, Tendon Pop & Bone-Landmark Skin Sliding

**Files:**
- `OrraMetal/Engine/Biomechanics/GpuMuscleFasciaSkin.h` (`614` lines — shared C++20 ↔ Metal 3.1 ABI & device/host math)
- `OrraMetal/Engine/Biomechanics/GpuMuscleFasciaSkin.hpp` (`438` lines — host controller, zero-alloc capsule packer, exact CPU reference, Neural LOD export)
- `OrraMetal/Engine/Biomechanics/GpuMuscleFasciaSkin.metal` (`111` lines — 2 compute kernels)
- `OrraMetal/Engine/Config/Biomechanics/gpu_muscle_fascia_skin_config.json` (Registry key: `"Biomechanics/GpuMuscleFasciaSkin"`)

### 4.1 Two-Pass 40-Core Metal Compute Pipeline & Resource Binding Map

To avoid allocating multi-hundred-megabyte tetrahedral FEM meshes while preserving true volumetric muscle-on-muscle flattening, sharp distal tendon cords, zero bony clipping, and real-time surface micro-wrinkles, Pillar 3 executes two ultra-compact Metal 3.1 compute kernels using **100% shared inline math** (`namespace engine::biomechanics::gpu_bio_detail`):

| Kernel Entry Point (`GpuMuscleFasciaSkin.metal`) | Grid / Dispatch | Buffer Slot Bindings | Purpose |
|---|---|---|---|
| **`gpuResolveMuscleContactsFusedKernel`** (Pass 1 Fast Path, `<= 256` compartments) | 1 threadgroup (`tgSize` strided loop over `n = min(compartmentCount, 256)`; all `contact_solver_iterations` fused in **ONE** dispatch) | `buffer(0)`: `const device GpuMuscleCapsuleState* inCapsules`<br>`buffer(1)`: `device GpuMuscleCapsuleState* outCapsules`<br>`buffer(2)`: `constant GpuBioDispatchParams& p` | Compact SoA **`~27 KiB` threadgroup SRAM** (`tgP0`, `tgP1`, `tgMin`, `tgMax`, `tgGrp`, `tgComp`, `tgNormOval`, `tgDelta`, `tgNextNormOval`) with strided threadgroup loops — safe for any `tgSize` and `<= 256` compartments (compartments `>= 256` pass through unchanged; use `gpuResolveMuscleContactsSimdKernel` when `compartmentCount > 256`) |
| **`gpuResolveMuscleContactsSimdKernel`** / **`gpuResolveMuscleContactsKernel`** (Pass 1 General Path, arbitrary `N`) | `compartmentCount` SIMD-groups (`1` SIMD32 per compartment, 0 TG SRAM) or 1 thread/compartment, ping-ponged `contact_solver_iterations` times | `buffer(0)`: `const device GpuMuscleCapsuleState* inCapsules`<br>`buffer(1)`: `device GpuMuscleCapsuleState* outCapsules`<br>`buffer(2)`: `constant GpuBioDispatchParams& p` | Scales past `256` compartments (`256..4096+`) using hardware `simd_sum`/`simd_max`/`simd_broadcast` reductions (Jacobi capsule separation + area-conserving ovalization) |
| **`gpuDeformMuscleFasciaSkinKernel`** (Pass 2 Fused; or split `gpuDeformMuscleFasciaPositionsKernel` + `gpuComputeBioStrainNormalsKernel`) | `vertexCount` threads (`threadgroup_size = 256`) | `buffer(0)`: `const device GpuBioSkinVertexInput* inVerts`<br>`buffer(1)`: `const device GpuBioSkinTopology* inTopo`<br>`buffer(2)`: `const device GpuMuscleCapsuleState* resolvedCapsules`<br>`buffer(3)`: `const device GpuBoneLandmark* landmarks`<br>`buffer(4)`: `device GpuBioSkinVertexOutput* outVerts`<br>`buffer(5)`: `constant GpuBioDispatchParams& p` | Fused constant-volume radial belly bulge, crisp Gaussian tendon ridge pop, geodesic bone-landmark skin sliding, single-pass neighbor edge-strain wrinkles, normal recomputation & vascular blush |

> **Binding Reservation Guarantee:** Compute bindings stay strictly within `buffer(0..5)`—zero collision with collaborator fragment `15`/`24`, vertex `17`/`18`, or texture `48–51` reservations.

### 4.2 Per-Frame 18-Core CPU → 40-Core Metal GPU Execution Sequence

```mermaid
sequenceDiagram
    participant Game as "Simulation Tick (60 Hz)"
    participant P1 as "MusculotendonRig (18C CPU, 240 Hz)"
    participant P2 as "PhysiologyExertionSystem (18C CPU)"
    participant Host as "GpuMuscleFasciaSkinSystem"
    participant GPU1 as "Metal Pass 1: Contact Resolve (40C)"
    participant GPU2 as "Metal Pass 2: Fascia & Skin (40C)"
    participant Shade as "Render / SSS / Wrinkle Shader"

    Game->>P1: "step(poses, excitations, phys.forceCapacities(), dt)"
    Note over P1: "4 substeps @ 240 Hz: Wrap -> Newton Hill-Thelen -> Torques (0 allocs)"
    P1-->>Game: "MusculotendonStepSummary + JointTorqueAccum[]"
    Game->>P2: "stepFromMusculotendon(rig, env, dt)"
    Note over P2: "ATP-PCr / Lactate / VO2 / EPOC / Thermal / 5-Reg Blush (< 5 us, 0 allocs)"
    P2-->>Game: "SkeletonBreath / FacialAutonomic / VocalExertion Drives"
    Game->>Host: "packCapsulesFromSimulation(rig, &phys, bufCapA)"
    Note over Host: "Zero-alloc copy into MTLResourceStorageModeShared (226 x 96 B)"
    Host->>GPU1: "Encode 4x Ping-Pong Dispatches (bufCapA <-> bufCapB)"
    Note over GPU1: "Ericson RTCD segment-segment dist + compliance share + ovalization"
    GPU1->>GPU2: "Bind resolvedCapsules at buffer(2) (Same CommandEncoder!)"
    Note over GPU2: "1 thread/vert (65K threads, TG=256): Bulge + Tendon + BoneSlide + EdgeStrain"
    GPU2-->>Shade: "GpuBioSkinVertexOutput[V] (Pos, MicroStrain, Norm, Wrinkle, Blush, TendonPop)"
```

### 4.3 Pass 1: Inter-Compartment Tissue Contact Resolution & Exact Area Ovalization

`resolveSingleCapsuleContactIter()` tests each active capsule `idx` (`GpuMuscleFlagAllowContactResolve`) against every neighbor `j` sharing at least one `collisionGroupMask` bit (`(grpA & other.meta.z) != 0`, automatically set to `1u << (uint32_t(def.region) & 7u)` by `packCapsulesFromSimulation`):
1. **Bounding-Sphere Broadphase:** Rejects distant pairs when $\|\mathbf{m}_A - \mathbf{m}_B\|^2 > (h_A + h_B + r_A + r_B + m_c)^2$.
2. **Exact Ericson RTCD Segment-Segment Closest Points:** Computes `closestPointsSegmentSegment(a0, a1, b0, b1, cA, cB)` and penetration $p = (r_A + r_B + m_c) - \|\mathbf{c}_A - \mathbf{c}_B\|$.
3. **Compliance-Weighted Separation:** Shifts endpoints along separating normal $\mathbf{n}$ proportional to relative tissue compliance $s_A = c_A / (c_A + c_B)$, averaged across concurrent contacts for unconditional Jacobi stability. Over `contact_solver_iterations = 4` iterations, `1.85 cm` overlapping thigh compartments resolve to **`0.0000 cm`** residual penetration!
4. **Volume-Conserving Cross-Sectional Ovalization (`evalOvalizedCrossSectionRadius`):** Records compression ratio $\delta = \operatorname{clamp}(p_{\max} / (2.5 r_A), 0, \text{maxOvalization})$ (`<= 0.48`) alongside `strongestNormal` in `contactNormalAndOval`. During Pass 2, the cross-section deforms into an ellipse with semi-minor axis $r_{\min} = r_{\text{live}}(1 - \delta)$ along $\mathbf{n}_c$ and semi-major axis $r_{\max} = r_{\text{live}} / (1 - \delta)$ orthogonally:

$$r(\hat{\mathbf{d}}) = \frac{r_{\text{live}}}{\sqrt{\left(\dfrac{|\hat{\mathbf{d}}\cdot\mathbf{n}_c|}{1 - \delta}\right)^2 + \Big(1 - (\hat{\mathbf{d}}\cdot\mathbf{n}_c)^2\Big)(1 - \delta)^2}}, \qquad \pi \, r_{\min} \, r_{\max} = \pi \, r_{\text{live}}^2 \text{ (exact!)}$$

### 4.4 Pass 2: Fused Volumetric Bulge, Tendon Ridge Pop, Bone-Landmark Skin Sliding & Edge-Strain Wrinkles

Inside `deformBioSkinVertexCore()` (shared identically between `deformSkinCpu` and `gpuDeformMuscleFasciaSkinKernel`):

1. **Constant-Volume Muscle Belly Bulging (`GpuBioFlagVolumeBulge`):**
   Unpacks up to `4` bound muscle compartments (`uint16_t` index + `UNORM16` weight from `bindingMeta`). Along each capsule segment (`t in [0, 1]`), shapes a smooth fusiform belly envelope (`proxRamp * distRamp`, tapering smoothly into `tendonZoneStartT`) and far radial falloff (`2.5 * rRest .. 4.5 * rRest`). Applies exact cylindrical area conservation $\pi(\rho'^2 - r_{\text{live}}^2) = \pi(\rho^2 - r_{\text{rest}}^2)$:
   $$\Delta A = \big(r_{\text{live}}(\hat{\mathbf{d}})^2 - r_{\text{rest}}^2\big) \, B_{\text{axial}}(t) \, F_{\text{far}}(\rho) \, g_{\text{bulge}}, \qquad \rho' = \sqrt{\max(0.25\rho_{\text{eff}}^2, \; \rho_{\text{eff}}^2 + \Delta A)}$$
   Enforces non-penetration of overlying dermis into the live capsule (`minClearRho = (rLiveDir + effDermis) * bellyProfile`) while preserving exact `0.000 cm` drift at rest (`rLive == rRest`).

2. **Crisp Taut Tendon Ridge Emergence (`GpuBioFlagTendonPop`):**
   Active in the distal tendon zone (`t >= tendonZoneStartT - 0.08`) whenever `topo.tendonAffinity > 0` and `tendonTension01 > 0`. Unlike the broad belly, tendon pop applies a narrow Gaussian ridge profile around the cord core $r_{\text{cord}} = 0.35\,r_{\text{rest}}$ with width $\sigma = \max(0.12, \; r_{\text{rest}} \cdot \text{tendonRidgeSharpness})$:
   $$\Delta r_{\text{tendon}} = T_{01} \cdot h_{\text{ridge}} \cdot g_{\text{tendon}} \cdot s_{\text{prom}} \cdot A_{\text{tend}}(t) \cdot \exp\!\left(-\frac{\max(0, \rho - r_{\text{cord}} - d_{\text{dermis}})^2}{2\sigma^2}\right) \cdot \text{tendonAffinity}$$
   where $s_{\text{prom}} = 1.25$ when `GpuMuscleFlagTendonProminent` is set (Achilles, SCM, biceps, wrist/ankle cords) and `0.65` otherwise. Lateral skin `3.5 cm` off the Achilles cord sees `< 10%` of crest lift!

3. **Geodesic Bone-Landmark Tangential Skin Sliding (`GpuBioFlagBoneSkinSlide`):**
   Evaluates up to `2` subcutaneous bony landmarks per vertex (`topo.landmarkIdxA`, `landmarkIdxB`: spheres when `p0 == p1` such as patella/malleolus, or line segments such as clavicle/ulnar crest/shin). Inside `clearR + slideZone` (where `clearR = boneR + max(lm.minDermisThicknessCm, p.minDermisClearanceCm)`):
   - Decomposes soft-tissue displacement `rawDelta = pos - basePos` into normal and tangential components relative to $\mathbf{n}_{\text{bone}}$.
   - Rotates the vertex geodesically along the bone curvature shell by $\theta = \operatorname{clamp}(\text{glideStep} / r_{\text{shell}}, 0, 1.2\text{ rad})$ (`nBone * cos(theta) + tanDir * sin(theta)`), eliminating sticky-mesh pinching!
   - Applies a **post-glide hard clearance projection** against the updated closest point on the bone segment, guaranteeing **`0` bone-clipping vertices** on both spherical patellae and linear clavicles.

4. **Single-Pass Cache-Hot Neighbor Edge-Strain Micro-Wrinkles & Normal Recomputation (`GpuBioFlagEdgeStrainWrinkles`):**
   Without needing a second compute pass or global barrier, evaluates `deformBioSkinVertexCore()` on topological rest neighbors `topo.neighborA` and `topo.neighborB` directly from L1/L2 cache:
   - Computes mean relative strain $\varepsilon_{\text{edge}} = \operatorname{avg}(\|\mathbf{p}_{\text{nb}} - \mathbf{p}_{\text{def}}\| / l_{\text{rest}})$.
   - Maps $\varepsilon_{\text{edge}}$ via `evalBioWrinkleFromStrain()` into `wrinkleFactor` $\in [-1, +1]$ (`+` compression folds scaled by `wrinkleCompressRange = 0.16`, `-` stretch pore-smoothing scaled by `wrinkleStretchRange = 0.20`).
   - Computes flipped-safe geometric normal $\mathbf{n}_{\text{geo}} = \pm\operatorname{normalize}((\mathbf{p}_A - \mathbf{p}) \times (\mathbf{p}_B - \mathbf{p}))$ aligned with `baseNorm` and blends by `normalRecomputeBlend` (`0.85`).
   - Outputs regional `vascularBlush01 = clamp((0.65 * avgMuscleBlush + 0.35 * globalPhysiologyBlush01) * blushAffinity * vascularBlushGain, 0, 1)`.

### 4.5 Direct Neural Tissue LOD Distillation Bridge

`GpuMuscleFasciaSkinSystem::exportNeuralTrainingDeltas()` appends `(activation01, fiberStrain)` driver features per muscle (`2 × maxDriverMuscles` floats) and exact per-vertex volumetric displacement deltas `outPos - posedPos` (`cm`) directly into vectors consumed by `engine::rigging::frontier::NeuralTissueTrainer::fit(...)`. This allows hero volumetric biomechanics to train a **`< 64 KiB` INT8 MLP+PCA surrogate** (verified `> 98%` PCA variance, `< 0.05 cm` RMSE in `FrontierBiomechanicsTest.mm` Proof F) for seamless mid-distance LOD transitions!

---

## 5. Exact Byte-Offset Struct & GPU Buffer Layout Atlas (ARM64 LP64 ↔ Metal 3.1)

Every GPU struct below is verified by compile-time `static_assert(sizeof(...))` in `GpuMuscleFasciaSkin.h` and `PhysiologyExertion.hpp`, matching ARM64 LP64 and Metal 3.1 alignment rules identically (`simd_float3` = `16 B` aligned/sized, `simd_float4` / `simd_uint4` = `16 B`).

### 5.1 Pillar 3 Metal Compute ABI Layouts

```text
GpuMuscleCapsuleState — 96 Bytes Exact (alignof = 16; 3 entries = 288 B; Pass 1 ping-pong buffer(0)/(1), Pass 2 buffer(2))
Offset  Size  Field                         Lanes / Semantics
+0x00   16 B  BioVec4 p0AndRestRadiusCm     [x, y, z = proximal wrapped pt (cm) | w = rest belly radius (cm)]
+0x10   16 B  BioVec4 p1AndLiveRadiusCm     [x, y, z = distal wrapped pt (cm)   | w = live volume radius (cm)]
+0x20   16 B  BioVec4 physState             [x = activation01 | y = fiberStrain | z = tendonTension01 | w = tendonZoneStartT]
+0x30   16 B  BioVec4 tissueParams          [x = compliance01 | y = tendonRidgeHeightCm | z = vascularBlush01 | w = bellyBulgeGain]
+0x40   16 B  BioVec4 contactNormalAndOval  [x, y, z = resolved contact normal  | w = ovalization delta in [0..0.48]]
+0x50   16 B  BioUint4 meta                 [x = compartmentId | y = regionId | z = collisionGroupMask | w = GpuMuscleCapsuleFlagBits]
Total = 0x60 (96 B)   static_assert(sizeof(GpuMuscleCapsuleState) == 96)

GpuBoneLandmark — 48 Bytes Exact (alignof = 16; Pass 2 buffer(3))
Offset  Size  Field                         Lanes / Semantics
+0x00   16 B  BioVec4 p0AndBoneRadiusCm     [x, y, z = bone start/center (cm)   | w = bone radius (cm)]
+0x10   16 B  BioVec4 p1AndSlideZoneCm      [x, y, z = bone end (==p0: sphere)  | w = tangential slide zone (cm)]
+0x20   16 B  BioVec4 slideParams           [x = minDermisThicknessCm | y = slideMobility01 | z = tangentialGlideGain | w = pad]
Total = 0x30 (48 B)   static_assert(sizeof(GpuBoneLandmark) == 48)

GpuBioSkinVertexInput — 48 Bytes Exact (alignof = 16; Pass 2 buffer(0))
Offset  Size  Field                         Lanes / Semantics
+0x00   16 B  BioVec4 posedPosAndThicknessCm [x, y, z = skeletal-skinned pos cm | w = dermis/fascia thickness cm]
+0x10   16 B  BioVec4 posedNormAndSlideMask  [x, y, z = skinned unit normal     | w = fascia slide mobility [0..1]]
+0x20   16 B  BioUint4 bindingMeta           [x = m0|(m1<<16) | y = m2|(m3<<16) | z = w0|(w1<<16) UNORM16 | w = w2|(w3<<16) UNORM16]
Total = 0x30 (48 B)   static_assert(sizeof(GpuBioSkinVertexInput) == 48)

GpuBioSkinTopology — 32 Bytes Exact (alignof = 4; 4 entries per 128 B cache line; Pass 2 buffer(1))
Offset  Size  Field                         Semantics
+0x00    4 B  uint32_t neighborA            Topological rest neighbor vertex index A (kGpuBioInvalidIndex if none)
+0x04    4 B  uint32_t neighborB            Topological rest neighbor vertex index B (kGpuBioInvalidIndex if none)
+0x08    4 B  float    restLenA             Rest edge length to neighbor A (cm)
+0x0C    4 B  float    restLenB             Rest edge length to neighbor B (cm)
+0x10    4 B  uint32_t landmarkIdxA         Bound bony landmark index A (kGpuBioInvalidIndex if none)
+0x14    4 B  uint32_t landmarkIdxB         Bound bony landmark index B (kGpuBioInvalidIndex if none)
+0x18    4 B  float    tendonAffinity       [0..1] sensitivity to overlying taut tendon ridge emergence
+0x1C    4 B  float    blushAffinity        [0..1] regional capillary perfusion weighting
Total = 0x20 (32 B)   static_assert(sizeof(GpuBioSkinTopology) == 32)

GpuBioSkinVertexOutput — 48 Bytes Exact (alignof = 16; Pass 2 buffer(4))
Offset  Size  Field                         Lanes / Semantics
+0x00   16 B  BioVec4 posAndMicroStrain     [x, y, z = final deformed pos (cm)  | w = microStrain (<1 comp, 1 rest, >1 stretch)]
+0x10   16 B  BioVec4 normAndWrinkle        [x, y, z = recomputed unit normal   | w = wrinkleFactor (+comp fold, -stretch smooth)]
+0x20   16 B  BioVec4 surfaceSignals        [x = vascularBlush01 | y = tendonPop01 | z = boneSlideDistCm | w = muscleBulgeCm]
Total = 0x30 (48 B)   static_assert(sizeof(GpuBioSkinVertexOutput) == 48)

GpuBioDispatchParams — 80 Bytes Exact (alignof = 4; Pass 1 buffer(2), Pass 2 buffer(5))
+0x00: vertexCount (4)        +0x04: compartmentCount (4)     +0x08: landmarkCount (4)       +0x0C: contactIteration (4)
+0x10: contactMarginCm (4)    +0x14: contactOvalizationMax(4) +0x18: muscleBulgeGain (4)     +0x1C: tendonRidgeGain (4)
+0x20: tendonRidgeSharpness(4)+0x24: boneSlideMobilityGain(4) +0x28: minDermisClearanceCm(4) +0x2C: wrinkleCompressRange (4)
+0x30: wrinkleStretchRange(4) +0x34: normalRecomputeBlend (4) +0x38: vascularBlushGain (4)   +0x3C: globalPhysiologyBlush01 (4)
+0x40: flags (GpuBioFlagBits) +0x44: pad0 (4)                 +0x48: pad1 (4)                +0x4C: pad2 (4)
Total = 0x50 (80 B)   static_assert(sizeof(GpuBioDispatchParams) == 80)
```

### 5.2 Pillar 1 & Pillar 2 Host & Wire-Format Struct Layouts

```text
SegmentPose — 32 Bytes (alignof = 16)                    JointTorqueAccum — 64 Bytes (alignof = 16, exact half cache line)
+0x00..0x0F (16 B): V3 posCm (xyz + 4B SIMD pad)         +0x00..0x13 (20 B): 5 floats (muscle/grav/passive/net/coContractionStiff)
+0x10..0x1F (16 B): Quat rot (x, y, z, w)                +0x14..0x1F (12 B): alignment padding for V3
                                                         +0x20..0x2F (16 B): V3 muscleTorqueWorldNm
                                                         +0x30..0x3F (16 B): V3 gravitationalTorqueWorldNm

MusculotendonState — 224 Bytes (alignof = 16)
+0x00..0x17 (24 B): excitation01, activation01, pathLengthM, pathVelocityMPerS, straightLineLengthM, wrapArcLengthM
+0x18..0x1F  (8 B): bool wrapped (1 B) + 7 B alignment padding
+0x20..0x5F (64 B): 4x V3 (effectiveOriginCm, effectiveInsertionCm, wrapTangentStartCm, wrapTangentEndCm)
+0x60..0xBB (92 B): 23 floats (fiberLengthM .. jointTorqueNm)
+0xBC..0xBF  (4 B): alignment padding for V3
+0xC0..0xCF (16 B): V3 torqueWorldNm
+0xD0..0xD7  (8 B): liveBellyRadiusCm, tendonTension01
+0xD8..0xDF  (8 B): tail alignment padding -> Total = 0xE0 (224 B)

PhysiologyExertionSystem Binary Transition Blob ('OPHY', 0-alloc restore into matching rig)
+0x00..0x17  (24 B): SerializedHeader [magic=0x4F504859u | version=1u | compartmentCount | reserved | uint64_t fnv1a64Checksum]
+0x18..0xDF (200 B): CardiopulmonaryThermalState [25 floats (100 B) + 5x PhysiologyRegionSurfaceSignal (5 x 20 B = 100 B)]
+0xE0..END (48*N B): CompartmentMetabolicState[N]
                     Per entry (48 B): +0x00 muscleMassKg(4), +0x04 anatReg(1), +0x05 surfReg(1), +0x06 pad0(2),
                     +0x08..0x2F: 10 floats (atpPcr01, glycolyticLactateMmolL, localAerobicFlux01, localFatigue01,
                     forceCapacity01, tremorPhaseRad, tremorFreqHz, tremorAmplitude, tremorForceDelta, lastMetabolicPowerW)
Example (N = 226 compartments): 24 + 200 + 10,848 = 11,072 Bytes (10.81 KiB exact!)
```

### 5.3 Exact GPU VRAM Scaling (`computeRequiredGpuVramBytes`) vs. UE 5.9 Chaos Flesh

$$\text{VRAM}_{\text{bytes}}(V, M, L) = 128\,V + 192\,M + 48\max(1, L) + 80$$

| Character Workload | Vertices ($V$) | Compartments ($M$) | Landmarks ($L$) | Exact Analytical GPU Bytes | Metal Shared Page-Aligned Est. | Savings vs. UE 5.9 Chaos Flesh (`150 MiB` min) |
|---|---|---|---|---|---|---|
| Secondary / Mid-Hero | `16,384` | `96` | `32` | `2.02 MiB` (`2,117,200 B`) | `~2.06 MiB` | **`~72.8×` smaller** |
| **Standard Athletic Hero** | **`65,536`** | **`226`** | **`64`** | **`8.044 MiB` (`8,435,152 B`)** | **`~8.11 MiB`** | **`~18.5×` smaller** (gate `>= 15×`) |
| **2× Unbounded Close-Up Hero** | **`131,072`** | **`512`** | **`128`** | **`16.10 MiB` (`16,881,744 B`)** | **`~16.16 MiB`** | **`~9.3×` smaller** at 2× density |
| Cinema Extreme Macro | `262,144` | `512` | `256` | `32.10 MiB` (`33,665,104 B`) | `~32.17 MiB` | **`~4.7×` smaller** at 4× density |
| Distilled Neural Tissue LOD | `1,536` | `6–16` drivers | `0` | **`69.93 KiB`** (`0.068 MiB`) | `~80 KiB` | **`> 2,100×` smaller** |

---

## 6. System Ownership, Class & Configuration Relationships (`classDiagram`)

```mermaid
classDiagram
    class MusculotendonAnatomyConfig {
        +float simHz
        +uint32_t maxSubstepsPerFrame
        +uint32_t maxMuscles
        +float achillesReferenceStiffnessNPerM
        +float referenceBodyMassKg
        +uint32_t equilibriumNewtonIters
        +fromConfig(obj, path) ConfigResult
        +loadDefaultConfig(registry) ConfigResult
    }

    class MusculotendonRig {
        -MusculotendonAnatomyConfig cfg_
        -vector~BodySegmentDef~ segments_
        -vector~SynovialJointDef~ joints_
        -vector~WrapSurfaceDef~ wrapSurfaces_
        -vector~MusculotendonDef~ muscleDefs_
        -vector~MusculotendonState~ muscleStates_
        -vector~JointTorqueAccum~ jointTorques_
        +reserveFromConfig(cfg) void
        +addSegment(seg) uint32_t
        +addJoint(joint) uint32_t
        +addWrapSurface(wrap) uint32_t
        +addMuscle(def, viaPts, wrapIndices) uint32_t
        +linkAntagonistPair(mA, mB) void
        +setSegmentCarriedMass(segIdx, kg, com) void
        +initializeRestLengthsFromPose(poses, bypass) void
        +computeWholeBodyMassProperties(poses) WholeBodyMassProperties
        +computeGravitationalJointTorques(poses, out, scratchMass, scratchComNum) void
        +computeGravitationalJointTorques(poses, out) void
        +step(input, dt, maxThreads) MusculotendonStepSummary
        +stepBatchParallel(rigs, inputs, sums, dt, maxThreads) void
    }

    class BuiltAtlasPose {
        +MusculotendonRig rig
        +vector~SegmentPose~ restPoses
        +uint32_t pelvisSegment
        +uint32_t kneeRightJoint
        +uint32_t ankleRightJoint
        +uint32_t achillesRightMuscle
        +uint32_t quadricepsRightMuscle
        +uint32_t bicepsRightMuscle
    }

    class PhysiologyExertionConfig {
        +uint32_t maxCompartments
        +float restingHeartRateBpm
        +float maxHeartRateBpm
        +float vo2MaxMlKgMin
        +float atpPcrCapacityJPerKgMuscle
        +float fatigueForceFloor
        +fromConfig(obj, path) ConfigResult
        +loadDefaultConfig(registry) ConfigResult
    }

    class PhysiologyExertionSystem {
        -PhysiologyExertionConfig cfg_
        -CardiopulmonaryThermalState state_
        -vector~CompartmentMetabolicState~ compartments_
        -vector~float~ forceCapacities_
        +initialize(cfg, bodyMassKg, numComp, defaultKg) void
        +attachToMusculotendonRig(cfg, rig, unladenKg) void
        +step(input, dtSec) void
        +stepFromMusculotendon(rig, env, dtSec) void
        +forceCapacities() span~const float~
        +exportSkeletonBreathDrive() SkeletonBreathDrive
        +exportFacialAutonomicDrive() FacialAutonomicDrive
        +exportVocalExertionDrive() VocalExertionDrive
        +serializeStateInto(outBuf, written) bool
        +restoreStateFrom(inBuf) bool
        +stepBatchParallel(systems, inputs, dt, maxThreads) void
    }

    class GpuMuscleFasciaSkinConfig {
        +uint32_t initialVertexCapacity
        +uint32_t maxVertices
        +uint32_t contactSolverIterations
        +float muscleBulgeGain
        +float tendonRidgeGain
        +uint32_t threadgroupSize
        +fromConfig(obj, path) ConfigResult
        +loadDefaultConfig(registry) ConfigResult
    }

    class GpuMuscleFasciaSkinSystem {
        -GpuMuscleFasciaSkinConfig cfg_
        +packMuscleBindings(indices, weights) BioUint4
        +buildDispatchParams(v, c, l, blush) GpuBioDispatchParams
        +computeRequiredGpuVramBytes(v, c, l) size_t
        +packCapsulesFromSimulation(rig, phys, out) uint32_t
        +measureCapsulePenetration(caps, margin, pairs, maxPen) void
        +resolveMuscleContactsCpu(in, ping, out, params) TissueContactDiagnostics
        +deformSkinCpu(inV, inT, caps, lms, outV, params) void
        +exportNeuralTrainingDeltas(posed, def, caps, maxDrv, feat, deltas) void
    }

    MusculotendonRig *-- MusculotendonAnatomyConfig : "configured by"
    BuiltAtlasPose *-- MusculotendonRig : "builds & initializes"
    PhysiologyExertionSystem *-- PhysiologyExertionConfig : "configured by"
    PhysiologyExertionSystem ..> MusculotendonRig : "attaches & reads metabolicPowerW"
    MusculotendonRig ..> PhysiologyExertionSystem : "reads forceCapacities()"
    GpuMuscleFasciaSkinSystem *-- GpuMuscleFasciaSkinConfig : "configured by"
    GpuMuscleFasciaSkinSystem ..> MusculotendonRig : "packs live capsules"
    GpuMuscleFasciaSkinSystem ..> PhysiologyExertionSystem : "packs regional vascularBlush01"
```

---

## 7. Complete Annotated Configuration Reference (All 94 Keys Across 3 Mirrored Schemas & Presets)

All three biomechanics configuration schemas enforce **strict RFC 8259 parsing** with `r.requireSchemaVersion(1u)` and `r.finishStrict()`. Any misspelled key (`ConfigErrorCode::UnknownKey`), wrong JSON type (`TypeMismatch`), out-of-range scalar (`RangeViolation`), or violated cross-field invariant fails loudly without mutating live runtime state.

### 7.1 `Biomechanics/musculotendon_anatomy_config.json` (32 Keys)

**Registry Key:** `"Biomechanics/MusculotendonAnatomy"` (`"Engine/Biomechanics/MusculotendonAnatomy"` via `reg.get<MusculotendonAnatomyConfig>`)  
**Loader:** `MusculotendonAnatomyConfig::loadDefaultConfig(registry)`

| JSON Key | C++ Field | Type | Default | Valid Range | Units / Physical Meaning |
|---|---|---|---|---|---|
| `schema_version` | *(checked)* | `uint32` | `1` | `== 1` | Strict schema revision |
| `sim_hz` | `simHz` | `float` | `240.0` | `[30.0, 4000.0]` | Fixed substep rate (`Hz`) for implicit Hill-Thelen equilibrium |
| `max_substeps_per_frame` | `maxSubstepsPerFrame` | `uint32` | `16` | `>= 1` | Spiral-of-death substep clamp per `step()` call |
| `initial_muscle_capacity` | `initialMuscleCapacity` | `uint32` | `256` | `>= 0` | Pre-reserved muscle slot capacity (`reserveFromConfig`) |
| `max_muscles` | `maxMuscles` | `uint32` | `0` | `>= 0` | Soft muscle cap (`0` = **unbounded** dynamic scaling) |
| `initial_wrap_surface_capacity` | `initialWrapSurfaceCapacity` | `uint32` | `64` | `>= 0` | Pre-reserved analytical bone wrap obstacle capacity |
| `initial_segment_capacity` | `initialSegmentCapacity` | `uint32` | `128` | `>= 0` | Pre-reserved body segment capacity |
| `initial_joint_capacity` | `initialJointCapacity` | `uint32` | `128` | `>= 0` | Pre-reserved synovial joint capacity |
| `muscle_density_kg_m3` | `muscleDensityKgM3` | `float` | `1060.0` | `[500.0, 2500.0]` | Skeletal muscle wet mass density ($\text{kg/m}^3$) |
| `tendon_density_kg_m3` | `tendonDensityKgM3` | `float` | `1120.0` | `[500.0, 2500.0]` | Collagenous tendon mass density ($\text{kg/m}^3$) |
| `specific_tension_pa` | `specificTensionPa` | `float` | `268000.0` | `[50000.0, 1500000.0]` | Peak isometric stress per PCSA ($\text{Pa}$; `26.8 N/cm^2`) |
| `tendon_youngs_modulus_gpa` | `tendonYoungsModulusGpa` | `float` | `1.2` | `[0.1, 20.0]` | Tendon linear elastic modulus ($\text{GPa}$) |
| `default_tendon_strain_at_f0` | `defaultTendonStrainAtF0` | `float` | `0.049` | `[0.005, 0.25]` | Dimensionless tendon strain $\varepsilon_0^T$ at peak isometric force $F_0$ |
| `default_activation_tau_sec` | `defaultActivationTauSec` | `float` | `0.015` | `[0.002, 0.5]` | Neural-to-calcium activation rise time constant (`s`) |
| `default_deactivation_tau_sec` | `defaultDeactivationTauSec` | `float` | `0.050` | `[0.004, 1.0]` | Calcium reuptake deactivation time constant (`s`) |
| `default_max_eccentric_multiplier` | `defaultMaxEccentricMultiplier` | `float` | `1.40` | `[1.05, 2.5]` | Peak eccentric lengthening force ratio $F_{\max}^{\text{ecc}} / F_0$ |
| `default_max_contraction_vel_lopt_s` | `defaultMaxContractionVelLoptS` | `float` | `10.0` | `[1.0, 40.0]` | Unloaded peak shortening speed ($l_{\text{opt}}/\text{s}$) |
| `hill_af_shape` | `hillAfShape` | `float` | `0.25` | `[0.05, 2.0]` | Hill concentric hyperbolic curvature factor $A_f$ |
| `passive_kpe` | `passiveKpe` | `float` | `4.0` | `[0.5, 12.0]` | Passive fiber exponential shape constant $k_{PE}$ |
| `passive_strain_0` | `passiveStrain0` | `float` | `0.60` | `[0.15, 2.0]` | Passive fiber strain $\varepsilon_0^M$ where $f_{PE} = 1.0$ |
| `active_gamma` | `activeGamma` | `float` | `0.45` | `[0.10, 2.0]` | Gaussian active force-length width parameter $\gamma$ |
| `tendon_toe_strain_fraction` | `tendonToeStrainFraction` | `float` | `0.33` | `[0.05, 0.75]` | Ratio $\varepsilon_{\text{toe}} / \varepsilon_0^T$ where tendon transitions toe → linear |
| `tendon_toe_k` | `tendonToeK` | `float` | `3.0` | `[0.25, 10.0]` | Exponential toe-region curvature $k_{\text{toe}}$ |
| `co_contraction_stiffness_gain` | `coContractionStiffnessGain` | `float` | `1.0` | `[0.0, 5.0]` | Multiplier on active series co-contraction joint stiffness |
| `achilles_reference_stiffness_n_per_m` | `achillesReferenceStiffnessNPerM` | `float` | `230000.0` | `[10000.0, 2000000.0]` | Moltubakk Achilles stiffness ($\text{N/m}$) at `reference_body_mass_kg` |
| `reference_body_mass_kg` | `referenceBodyMassKg` | `float` | `54.0` | `[5.0, 1000.0]` | Allometric reference unladen body mass (`kg`) |
| `gravity_m_s2` | `gravityMS2` | `float` | `9.80665` | `[0.0, 50.0]` | Standard gravitational acceleration ($\text{m/s}^2$, `-Z` axis) |
| `moment_arm_fd_eps_rad` | `momentArmFdEpsRad` | `float` | `0.002` | `[1e-5, 0.05]` | Central finite-difference step $\varepsilon$ (`rad`) for $r = -dl_{mt}/dq$ |
| `equilibrium_newton_iters` | `equilibriumNewtonIters` | `uint32` | `6` | `[1, 32]` | Maximum damped Newton-Raphson iterations per substep |
| `stylization_force_gain` | `stylizationForceGain` | `float` | `1.0` | `[0.1, 10.0]` | Reversible artistic force multiplier (`1.0` = pure physical) |
| `stylization_bulge_gain` | `stylizationBulgeGain` | `float` | `1.0` | `[0.0, 5.0]` | Reversible artistic radial bulge multiplier (`1.0` = exact constant volume) |
| `parallel_grain_size` | `parallelGrainSize` | `uint32` | `16` | `>= 1` | Muscles per worker chunk in single-rig parallel `step()` |

> **Cross-Field Invariant:** `default_activation_tau_sec <= default_deactivation_tau_sec` (violating fails with `ConfigErrorCode::RangeViolation`).

### 7.2 `Biomechanics/physiology_exertion_config.json` (37 Keys)

**Registry Key:** `"Biomechanics/PhysiologyExertion"` (`"Engine/Biomechanics/PhysiologyExertion"`)  
**Loader:** `PhysiologyExertionConfig::loadDefaultConfig(registry)`

| JSON Key | C++ Field | Type | Default | Valid Range | Units / Physical Meaning |
|---|---|---|---|---|---|
| `schema_version` | *(checked)* | `uint32` | `1` | `== 1` | Strict schema revision |
| `initial_compartment_capacity` | `initialCompartmentCapacity` | `uint32` | `256` | `>= 0` | Pre-reserved metabolic compartment vector capacity |
| `max_compartments` | `maxCompartments` | `uint32` | `0` | `>= 0` | Soft compartment cap (`0` = **unbounded**) |
| `resting_heart_rate_bpm` | `restingHeartRateBpm` | `float` | `54.0` | `[25.0, 160.0]` | Basal resting heart rate (`bpm`; athletic dancer baseline) |
| `max_heart_rate_bpm` | `maxHeartRateBpm` | `float` | `196.0` | `[100.0, 340.0]` | Maximal peak heart rate (`bpm`; up to `340` for small/fast creatures) |
| `hr_rise_tau_sec` | `hrRiseTauSec` | `float` | `14.0` | `[1.0, 120.0]` | Exponential HR onset time constant (`s`) |
| `hr_recovery_tau_sec` | `hrRecoveryTauSec` | `float` | `32.0` | `[2.0, 300.0]` | Exponential HR recovery time constant (`s`) |
| `vo2_max_ml_kg_min` | `vo2MaxMlKgMin` | `float` | `56.0` | `[15.0, 150.0]` | Maximal aerobic oxygen uptake ($\text{mL}/(\text{kg}\cdot\text{min})$) |
| `resting_vo2_ml_kg_min` | `restingVo2MlKgMin` | `float` | `3.5` | `[1.5, 12.0]` | Basal resting $VO_2$ (`1 MET = 3.5 mL/kg/min`) |
| `stroke_volume_rest_ml` | `strokeVolumeRestMl` | `float` | `78.0` | `[20.0, 250.0]` | Resting ventricular stroke volume (`mL/beat`) |
| `stroke_volume_max_ml` | `strokeVolumeMaxMl` | `float` | `128.0` | `[30.0, 400.0]` | Peak exercise stroke volume (`mL/beat`) |
| `resting_resp_rate_bpm` | `restingRespRateBpm` | `float` | `12.0` | `[4.0, 60.0]` | Resting respiratory rate (`breaths/min`) |
| `max_resp_rate_bpm` | `maxRespRateBpm` | `float` | `48.0` | `[20.0, 180.0]` | Peak exertion respiratory rate (`breaths/min`) |
| `resting_tidal_volume_l` | `restingTidalVolumeL` | `float` | `0.50` | `[0.15, 2.0]` | Quiet breathing tidal volume (`L`) |
| `max_tidal_volume_l` | `maxTidalVolumeL` | `float` | `2.60` | `[0.50, 6.0]` | Peak exertion tidal volume (`L`) |
| `atp_pcr_capacity_j_per_kg_muscle` | `atpPcrCapacityJPerKgMuscle` | `float` | `420.0` | `[50.0, 2000.0]` | Phosphocreatine high-energy store ($\text{J/kg}$ wet muscle) |
| `atp_pcr_resynthesis_tau_sec` | `atpPcrResynthesisTauSec` | `float` | `24.0` | `[2.0, 180.0]` | Aerobic PCr replenishment time constant (`s`) |
| `glycolytic_max_power_w_per_kg` | `glycolyticMaxPowerWPerKg` | `float` | `28.0` | `[2.0, 150.0]` | Reference peak glycolytic power ($\text{W/kg}$ wet muscle) |
| `lactate_onset_threshold_01` | `lactateOnsetThreshold01` | `float` | `0.35` | `[0.05, 0.95]` | Remaining PCr threshold below which glycolytic flux surges |
| `lactate_clearance_tau_sec` | `lactateClearanceTauSec` | `float` | `180.0` | `[10.0, 1200.0]` | Oxidative lactate clearance time constant (`s`) |
| `lactate_max_mmol_l` | `lactateMaxMmolL` | `float` | `18.0` | `[4.0, 35.0]` | Physiological saturation ceiling for local lactate ($\text{mmol/L}$) |
| `oxygen_debt_epoc_tau_sec` | `oxygenDebtEpocTauSec` | `float` | `95.0` | `[10.0, 900.0]` | Excess post-exercise oxygen consumption repayment $\tau$ (`s`) |
| `fatigue_force_floor` | `fatigueForceFloor` | `float` | `0.28` | `[0.05, 0.95]` | Minimum residual contractile capacity at `localFatigue01 == 1.0` |
| `tremor_onset_fatigue_01` | `tremorOnsetFatigue01` | `float` | `0.45` | `[0.05, 0.95]` | Local fatigue index where 8–12 Hz motor-unit tremor emerges |
| `tremor_base_freq_hz` | `tremorBaseFreqHz` | `float` | `9.5` | `[4.0, 20.0]` | Nominal physiological tremor frequency (`Hz`) |
| `tremor_max_amplitude` | `tremorMaxAmplitude` | `float` | `0.08` | `[0.0, 0.5]` | Peak normalized force-tremor oscillation amplitude |
| `core_temp_rest_c` | `coreTempRestC` | `float` | `36.8` | `[34.0, 40.0]` | Resting deep core temperature (`°C`) |
| `core_temp_max_c` | `coreTempMaxC` | `float` | `39.4` | `[37.5, 43.0]` | Hyperthermic clamp ceiling (`°C`) |
| `skin_temp_rest_c` | `skinTempRestC` | `float` | `33.2` | `[25.0, 38.0]` | Resting mean cutaneous temperature (`°C`) |
| `ambient_temp_c` | `ambientTempC` | `float` | `20.0` | `[-40.0, 55.0]` | Default config ambient temperature (`°C`; overridable per step in `PhysiologyEnvironment`) |
| `metabolic_efficiency` | `metabolicEfficiency` | `float` | `0.25` | `[0.10, 0.60]` | Mechanical work efficiency (`1 - eff` becomes metabolic heat) |
| `body_thermal_capacity_j_per_kg_c` | `bodyThermalCapacityJPerKgC` | `float` | `3470.0` | `[2000.0, 4500.0]` | Whole-body specific heat capacity ($\text{J}/(\text{kg}\cdot^\circ\text{C})$) |
| `sweat_onset_core_delta_c` | `sweatOnsetCoreDeltaC` | `float` | `0.25` | `[0.02, 2.0]` | Core temperature rise above rest triggering eccrine sweating (`°C`) |
| `max_sweat_rate_l_per_hr` | `maxSweatRateLPerHr` | `float` | `1.6` | `[0.0, 5.0]` | Peak whole-body sweat rate (`L/hr`) |
| `vasodilation_onset_core_delta_c` | `vasodilationOnsetCoreDeltaC` | `float` | `0.12` | `[0.01, 2.0]` | Core temperature rise triggering cutaneous vasodilation (`°C`) |
| `blush_response_gain` | `blushResponseGain` | `float` | `1.0` | `[0.0, 4.0]` | Scalar multiplier on regional `vascularBlush01` |
| `sweat_evap_cooling_gain` | `sweatEvapCoolingGain` | `float` | `1.0` | `[0.0, 3.0]` | Multiplier on evaporative sweat cooling (lowered under heavy armor) |

> **5 Strict Ordering Invariants:** `resting_heart_rate_bpm < max_heart_rate_bpm`, `resting_vo2_ml_kg_min < vo2_max_ml_kg_min`, `resting_resp_rate_bpm < max_resp_rate_bpm`, `resting_tidal_volume_l < max_tidal_volume_l`, `core_temp_rest_c < core_temp_max_c`.

### 7.3 `Biomechanics/gpu_muscle_fascia_skin_config.json` (25 Keys)

**Registry Key:** `"Biomechanics/GpuMuscleFasciaSkin"` (`"Engine/Biomechanics/GpuMuscleFasciaSkin"`)  
**Loader:** `GpuMuscleFasciaSkinConfig::loadDefaultConfig(registry)`

| JSON Key | C++ Field | Type | Default | Valid Range | Units / Physical Meaning |
|---|---|---|---|---|---|
| `schema_version` | *(checked)* | `uint32` | `1` | `== 1` | Strict schema revision |
| `initial_vertex_capacity` | `initialVertexCapacity` | `uint32` | `65536` | `>= 0` | Default initial skin vertex buffer allocation count |
| `max_vertices` | `maxVertices` | `uint32` | `0` | `>= 0` | Soft vertex dispatch cap (`0` = **unbounded**) |
| `initial_compartment_capacity` | `initialCompartmentCapacity` | `uint32` | `256` | `>= 0` | Default initial muscle capsule buffer capacity |
| `max_compartments` | `maxCompartments` | `uint32` | `0` | `>= 0` | Soft compartment cap (`0` = **unbounded**) |
| `initial_landmark_capacity` | `initialLandmarkCapacity` | `uint32` | `64` | `>= 0` | Default initial bony landmark buffer capacity |
| `max_landmarks` | `maxLandmarks` | `uint32` | `0` | `>= 0` | Soft bony landmark cap (`0` = **unbounded**) |
| `contact_solver_iterations` | `contactSolverIterations` | `uint32` | `4` | `[1, 32]` | Pass 1 Jacobi ping-pong contact resolution sweeps |
| `contact_margin_cm` | `contactMarginCm` | `float` | `0.05` | `[0.0, 5.0]` | Minimum fascia clearance margin between adjacent capsules (`cm`) |
| `contact_ovalization_max` | `contactOvalizationMax` | `float` | `0.45` | `[0.0, 0.48]` | Max area-preserving compression ratio $\delta$ (`r_min = r*(1-d)`) |
| `muscle_bulge_gain` | `muscleBulgeGain` | `float` | `1.0` | `[0.0, 5.0]` | Global volumetric belly bulge multiplier (`1.0` = exact $V=\text{const}$) |
| `tendon_ridge_gain` | `tendonRidgeGain` | `float` | `1.0` | `[0.0, 5.0]` | Global taut tendon ridge emergence multiplier |
| `tendon_ridge_sharpness` | `tendonRidgeSharpness` | `float` | `0.28` | `[0.08, 1.5]` | Gaussian ridge width fraction $\sigma / r_{\text{rest}}$ (smaller = crisper cord) |
| `bone_slide_mobility_gain` | `boneSlideMobilityGain` | `float` | `1.0` | `[0.0, 3.0]` | Global multiplier on geodesic tangential skin glide over bones |
| `min_dermis_clearance_cm` | `minDermisClearanceCm` | `float` | `0.22` | `[0.01, 3.0]` | Global minimum dermis clearance above bony landmarks (`cm`) |
| `wrinkle_compress_range` | `wrinkleCompressRange` | `float` | `0.16` | `[0.01, 0.9]` | Edge compression strain mapping to `wrinkleFactor = +1.0` |
| `wrinkle_stretch_range` | `wrinkleStretchRange` | `float` | `0.20` | `[0.01, 2.0]` | Edge stretch strain mapping to `wrinkleFactor = -1.0` |
| `normal_recompute_blend` | `normalRecomputeBlend` | `float` | `0.85` | `[0.0, 1.0]` | Blend weight between skinned normal and deformed geometric cross normal |
| `vascular_blush_gain` | `vascularBlushGain` | `float` | `1.0` | `[0.0, 4.0]` | Global capillary perfusion blush output multiplier |
| `enable_volume_bulge` | `enableVolumeBulge` | `bool` | `true` | `bool` | Sets `GpuBioFlagVolumeBulge` (`1 << 0`) |
| `enable_tendon_pop` | `enableTendonPop` | `bool` | `true` | `bool` | Sets `GpuBioFlagTendonPop` (`1 << 1`) |
| `enable_tissue_contact` | `enableTissueContact` | `bool` | `true` | `bool` | Sets `GpuBioFlagTissueContact` (`1 << 2`) |
| `enable_bone_skin_slide` | `enableBoneSkinSlide` | `bool` | `true` | `bool` | Sets `GpuBioFlagBoneSkinSlide` (`1 << 3`) |
| `enable_edge_strain_wrinkles` | `enableEdgeStrainWrinkles` | `bool` | `true` | `bool` | Sets `GpuBioFlagEdgeStrainWrinkles` (`1 << 4`) |
| `threadgroup_size` | `threadgroupSize` | `uint32` | `256` | Pow2 `[32, 1024]` | Metal compute threadgroup width (`requirePowerOfTwoUint`) |

### 7.4 Curated Subsystem Presets (All 7) & 32-Entry Catalog Matrix

All 7 standalone presets live under `OrraMetal/Engine/Presets/Subsystems/Biomechanics/` (Recommended Stack Layer `5`), and can be stacked via `ORRA_CONFIG_OVERRIDES=<path>` or `ConfigRegistry::addOverrideSearchRoot(...)` / `PresetLibrary::applyStack(...)`:

| Preset Directory / Manifest ID | Overridden Modules | Key Verified Parameter Overrides (vs. Base Default) | Intended Archetype & Budget Note |
|---|---|---|---|
| `BalletDancer_Athletic` (`biomechanics.ballet_dancer_athletic`) | All 3 | `activation_tau` `0.013`, `deactivation_tau` `0.044`, `max_eccentric` `1.42`, `co_contraction` `1.15`; `resting_hr` `52`, `max_hr` `198`, `vo2_max` `58`, `atp_pcr` `445`, `pcr_tau` `21`, `lact_clear` `155`, `blush` `1.05`; `tendon_ridge_gain` `1.18`, `sharpness` `0.25`, `bone_slide` `1.08`, `min_dermis` `0.20` | Classical dancer baseline (`54 kg`, `230 N/mm` Achilles); `< 0.05 ms` P1 + `< 0.005 ms` P2 + `< 0.15 ms` P3, `~8.0 MiB` |
| `TrainedDancer_240Hz_Anatomical` (`Subsystems/Biomechanics/TrainedDancer_240Hz_Anatomical`) | All 3 | `initial_muscle_capacity` `384`, `specific_tension` `275000`, `achilles_stiffness` `245000`, `newton_iters` `8`; `vo2_max` `60`, `sv_rest/max` `82/136`, `atp_pcr` `450`, `lactate_onset` `0.42`; `initial_vertex_capacity` `131072`, `initial_compartment_capacity` `384`, `contact_iters` `6`, `bulge` `1.05`, `tendon` `1.10` | High-precision hero dancer close-up (`131K` verts, `8` Newton iters, `6` contact sweeps) |
| `EnduranceAthlete_LowFatigue` (`Subsystems/Biomechanics/EnduranceAthlete_LowFatigue`) | `Musculotendon`, `Physiology` | `co_contraction` `0.96`; `resting_hr` `48`, `hr_recovery_tau` `24`, `vo2_max` `66`, `atp_pcr` `520`, `pcr_tau` `18`, `lactate_onset` `0.48`, `lact_clear` `135`, `epoc_tau` `72`, `fatigue_floor` `0.36`, `tremor_onset` `0.58`, `tremor_max` `0.055`, `sweat_cooling` `1.2` | Prolonged multi-wave traversal & endurance duels with delayed neuromuscular tremor |
| `Exhausted_HighTremor_Stressed` (`Subsystems/Biomechanics/Exhausted_HighTremor_Stressed`) | All 3 | `co_contraction` `1.22`; `hr_rise` `9`, `hr_rec` `48`, `atp_pcr` `310`, `lactate_onset` `0.22`, `lact_clear` `260`, `fatigue_floor` `0.20`, `tremor_onset` `0.25`, `tremor_hz` `10.5`, `tremor_max` `0.14`, `ambient_temp` `29`, `sweat_onset` `0.15`, `max_sweat` `2.2`, `blush` `1.55`; `tendon_gain` `1.35`, `sharpness` `0.36`, `vascular_blush` `1.55` | Exhaustion, thermal-stress & late-fight telegraphing QA showcase |
| `HeavyArmored_Knight` (`biomechanics.heavy_armored_knight`) | All 3 | `reference_body_mass_kg` `88`, `achilles` `270000`, `act/deact_tau` `0.020/0.062`, `co_contraction` `1.35`, `stylization_force` `1.15`; `resting/max_hr` `62/186`, `vo2_max` `48`, `atp_pcr` `490`, `glyco` `31`, `max_sweat` `2.1`, `sweat_cooling` `0.65`, `blush` `1.15`; `contact_iters` `6`, `bulge` `1.12`, `tendon` `0.92`, `min_dermis` `0.28` | Heavy combatant separating `88 kg` unladen body from `+25 kg` plate armor thermal/torque burden |
| `Quadruped_Predator` (`biomechanics.quadruped_predator`) | All 3 | `reference_body_mass_kg` `68`, `achilles` `310000`, `act/deact_tau` `0.009/0.032`, `v_max` `14.5`, `max_ecc` `1.46`, `tendon_strain_at_f0` `0.062`; `resting/max_hr` `68/240`, `vo2_max` `78`, `resp` `18/95`, `atp_pcr` `540`, `glyco` `42`, `max_sweat` `0.35`, `blush` `0.35`; `bulge` `1.15`, `tendon` `1.32`, `sharpness` `0.22`, `bone_slide` `1.25`, `min_dermis` `0.18`, `vascular_blush` `0.35` | Digitigrade quadruped (`96`-comp atlas) with elastic calcaneal catapult & low cutaneous blush/sweat |
| `Stylized_Exaggerated` (`biomechanics.stylized_exaggerated`) | All 3 | `act/deact_tau` `0.008/0.028`, `co_contraction` `1.40`, `stylization_force` `1.45`, `stylization_bulge` `1.65`; `tremor_onset` `0.35`, `tremor_max` `0.14`, `sweat_onset` `0.15`, `max_sweat` `2.2`, `blush` `1.60`; `bulge` `1.65`, `tendon` `1.55`, `sharpness` `0.22`, `bone_slide` `1.20`, `wrinkle_compress` `0.12`, `vascular_blush` `1.60` | 100% reversible heroic artistic exaggeration layered over identical anatomy (`0` extra VRAM) |

**32-Entry Catalog Matrix (`OrraMetal/Engine/Presets/Catalogs/AnimationRiggingAndBio.preset_catalog.json`):**  
Combines **8 body archetypes** (`Bio_ClassicalBallet_54kg`, `Bio_OlympicSprinter_72kg`, `Bio_EnduranceRunner_60kg`, `Bio_HeavyPlateKnight_118kg`, `Bio_ExhaustedFatigued_Depleted`, `Bio_StylizedHeroic_Exaggerated`, `Bio_LightAcrobat_48kg`, `Bio_ColossusBrute_260kg`) × **4 environmental/precision regimes** (`_Temperate20C_240Hz`, `_ArcticMinus15C_Cold`, `_Desert42C_HeatFlush`, `_HighPrecision_480Hz`), all addressable via `PresetLibrary::apply(registry, "Catalog/AnimationRiggingAndBio/Bio_...")`.

### 7.5 Configuration Override Precedence & CLI One-Liners

From lowest to highest precedence (per `Engine/Core/Config.hpp`):
1. **Base Mirrored Engine Config:** `OrraMetal/Engine/Config/Biomechanics/*_config.json`
2. **Environment Variable (`ORRA_CONFIG_OVERRIDES`):** Colon-separated directories, rightmost wins (zero C++ changes!):
   ```bash
   export ORRA_CONFIG_OVERRIDES="OrraMetal/Engine/Presets/Subsystems/Biomechanics/BalletDancer_Athletic"
   ```
3. **Registered Search Roots:** `registry.addOverrideSearchRoot(presetDir)` (later-added wins; used by `PresetLibrary::applyStack`)
4. **Programmatic JSON Patches (Highest):** `registry.setEngineOverrideJson("Biomechanics/GpuMuscleFasciaSkin", R"({"schema_version":1,"max_vertices":131072})")` + `registry.reloadAllModified()`.

---

## 8. Complete C++20 & Metal Compute API Reference Catalog

### 8.1 `MusculotendonAnatomy.hpp` (`namespace engine::biomechanics`)

| Symbol | Kind | Hot-Path Allocs | Signature / Role |
|---|---|---|---|
| `evalPennationCosSin` | Free `inline` | `0` | `(fiberLengthM, optFiberLengthM, pennationAtOptRad, outAlphaRad, outCosA, outSinA)` — Exact constant-thickness pennation |
| `evalActiveForceLength` | Free `inline` | `0` | `(normLf, gamma) -> float` — Gaussian $f_L(\tilde{l})$ peaking at `1.0` |
| `evalPassiveForceLength` | Free `inline` | `0` | `(normLf, kPe, e0M, outFpe, outDFpeDl)` — Exponential fiber passive curve + derivative |
| `evalForceVelocity` | Free `inline` | `0` | `(normVf, aF, fMaxEcc, outFv, outDFvDv)` — $C^1$ concentric Hill + eccentric Thelen curve + derivative |
| `evalTendonForceAndEnergy` | Free `inline` | `0` | `(strain, peakForceN, slackLenM, tc, outForceN, outStiffnessNPerM, outEnergyJ)` — Toe+linear tendon force, stiffness & exact strain energy |
| `solveWrappedPathSegment` | Free `inline` | `0` | `(pWorldCm, sWorldCm, WrapSurfaceWorld) -> WrapPathResult` — Closed-form `Cylinder`, `Sphere`, `Ellipsoid`, `Retinaculum` geodesic wrapper |
| `MusculotendonRig::reserveFromConfig` | Method | Init | Pre-allocates segments, joints, wraps, muscles, and scratch vectors from `MusculotendonAnatomyConfig` |
| `MusculotendonRig::addSegment` / `addJoint` / `addWrapSurface` / `addMuscle` | Methods | Init | Registers anatomy; `addMuscle` bakes derived curve constants once and returns `kInvalidBioIndex` only if `maxMuscles > 0` reached |
| `MusculotendonRig::linkAntagonistPair` | Method | `0` | Links agonist/antagonist indices for co-contraction joint stiffening |
| `MusculotendonRig::setSegmentCarriedMass` | Method | `0` | Mutates external gear/weapon load on any segment without altering tissue volumes |
| `MusculotendonRig::initializeRestLengthsFromPose` | Method | `0` | Calibrates tendon slack lengths $l_{ts} = l_{mt,\text{rest}} - l_{\text{opt}}\cos\alpha_0$ in rest pose |
| `MusculotendonRig::computeWholeBodyMassProperties` | Method | `0` | Returns `WholeBodyMassProperties` separating unladen vs. carried mass & exact `comShiftCm` |
| `MusculotendonRig::computeGravitationalJointTorques` | Method (`const noexcept`, 4-arg & 2-arg overloads) | `0` | O(N) reverse-topological subtree gravity torque pass across all joints using caller-owned scratch `(poses, outTorques, scratchSubtreeMassKg, scratchSubtreeComNum)` (strictly thread-safe, 0 shared writes, 0 heap allocs; 2-arg `const` overload uses thread-private `256`-segment stack scratch with zero-alloc fallback for `> 256` segments) |
| `MusculotendonRig::step` | Method | **`0`** | Deterministic `240 Hz` fixed-substep advance (`maxThreads = 1` or multi-core); returns `MusculotendonStepSummary` |
| `MusculotendonRig::stepBatchParallel` | Static | **`0`** | 18-core deterministic batch advance across `std::span<MusculotendonRig*>` (`1T == 18T` bit-exact) |
| `buildHumanAthleticAtlas` / `buildQuadrupedAtlas` / `buildHeavyArmoredAtlas` | Builders | Init | Construct peer-reviewed `226`-comp human (`54 kg`), `96`-comp predator (`68 kg`), or `226`-comp armored (`88 + 25 kg`) `BuiltAtlasPose` |
| `MusculotendonState::bitwiseEqual` / `JointTorqueAccum::bitwiseEqual` | Static | `0` | Strict IEEE-754 bit-exact equality immune to ARM64 `simd_float3` lane-3 padding |

### 8.2 `PhysiologyExertion.hpp` (`namespace engine::biomechanics`)

| Symbol | Kind | Hot-Path Allocs | Signature / Role |
|---|---|---|---|
| `PhysiologyExertionSystem::initialize` | Method | Init | Initializes `numCompartments` with uniform default muscle mass and body mass |
| `PhysiologyExertionSystem::attachToMusculotendonRig` | Method | Init | Attaches 1-to-1 to Pillar 1 `MusculotendonRig`, inheriting exact `muscleMassKg` & `AnatomicalRegion`s |
| `PhysiologyExertionSystem::step` | Method | **`0`** | Advances all compartments (Rowell O2 cap, ATP-PCr, glycolysis, tremor), cardiopulmonary & thermoregulation |
| `PhysiologyExertionSystem::stepFromMusculotendon` | Method | **`0`** | Zero-alloc coupler pulling `metabolicPowerW` & `eccentricBrakingPowerW` straight from `MusculotendonRig` |
| `PhysiologyExertionSystem::forceCapacities` | Getter | `0` | Returns contiguous `std::span<const float>` wired directly into `MusculotendonStepInput::fatigueForceScale01` |
| `exportSkeletonBreathDrive` / `exportFacialAutonomicDrive` / `exportVocalExertionDrive` | Methods | `0` | Value-return structured autonomic/respiratory/vocal couplings |
| `requiredSerializedBytes` / `serializeStateInto` / `serializeState` / `restoreStateFrom` | Methods | **`0`** (`Into`/`From`) | Bit-exact `'OPHY'` binary persistence with 64-bit FNV-1a payload integrity check |
| `PhysiologyExertionSystem::stepBatchParallel` | Static | **`0`** | 18-core deterministic batch physiology step (`1T == 18T` bit-exact) |

### 8.3 `GpuMuscleFasciaSkin.{h,hpp,metal}` (`namespace engine::biomechanics`)

| Symbol | Kind | Hot-Path Allocs | Signature / Role |
|---|---|---|---|
| `GpuMuscleFasciaSkinSystem::packMuscleBindings` | Static | `0` | Normalizes & packs up to 4 `(uint16_t idx, float weight)` muscle bindings into `16 B` `BioUint4` |
| `GpuMuscleFasciaSkinSystem::buildDispatchParams` | Method | `0` | Populates `80 B` `GpuBioDispatchParams` enforcing config feature flags & soft caps |
| `GpuMuscleFasciaSkinSystem::computeRequiredGpuVramBytes` | Static | `0` | Exact analytical GPU buffer VRAM sum (`128*V + 192*M + 48*max(1,L) + 80`) |
| `GpuMuscleFasciaSkinSystem::packCapsulesFromSimulation` | Static | **`0`** | Packs live Pillar 1 wrapped capsules + Pillar 2 regional blush into `std::span<GpuMuscleCapsuleState>` |
| `GpuMuscleFasciaSkinSystem::measureCapsulePenetration` | Static | `0` | Exact worst-case overlapping compartment pair count & penetration (`cm`) |
| `GpuMuscleFasciaSkinSystem::resolveMuscleContactsCpu` | Method | **`0`** | Exact CPU reference Pass 1 returning `TissueContactDiagnostics` (matches Metal Pass 1) |
| `GpuMuscleFasciaSkinSystem::deformSkinCpu` | Static | **`0`** | Exact CPU reference Pass 2 (matches Metal Pass 2 vertex-for-vertex `< 1e-3 cm`) |
| `GpuMuscleFasciaSkinSystem::exportNeuralTrainingDeltas` | Static | Offline | Appends `(activation, fiberStrain)` features + `outPos - posedPos` deltas for `NeuralTissueTrainer::fit` |
| `gpuResolveMuscleContactsKernel` | Metal `kernel` | GPU | Pass 1 Jacobi inter-compartment capsule contact & ovalization kernel (`buffer(0..2)`) |
| `gpuDeformMuscleFasciaSkinKernel` | Metal `kernel` | GPU | Pass 2 fused bulge, tendon pop, bone-landmark slide, edge-strain wrinkle & blush kernel (`buffer(0..5)`) |

---

## 9. Compilable End-to-End C++20 & Objective-C++/Metal Production Recipes

Every recipe below uses exact verified headers, namespaces, structs, and method signatures from `OrraMetal/Engine/Biomechanics/`, `Engine/Core/`, `Engine/Rigging/Frontier/`, and `Engine/Audio/Frontier/`.

### 9.1 Recipe 1 — Quick-Start: 226-Compartment Human Atlas + Unified Physiology Coupling (Zero Hot Allocs)

```cpp
#include "Engine/Biomechanics/MusculotendonAnatomy.hpp"
#include "Engine/Biomechanics/PhysiologyExertion.hpp"
#include "Engine/Core/Config.hpp"

#include <cstdio>
#include <vector>

void runQuickStartHeroBiomechanics() {
	using namespace engine::core;
	using namespace engine::biomechanics;

	// 1. Strictly load mirrored base JSON schemas (fails loudly on unknown keys or bad ranges).
	ConfigRegistry reg{};
	auto mCfgRes = MusculotendonAnatomyConfig::loadDefaultConfig( reg );
	auto pCfgRes = PhysiologyExertionConfig::loadDefaultConfig( reg );
	if ( !mCfgRes || !pCfgRes ) {
		std::fprintf( stderr, "Biomechanics config load failed!\n" );
		return;
	}
	const MusculotendonAnatomyConfig& mCfg = *mCfgRes.value();
	const PhysiologyExertionConfig& pCfg = *pCfgRes.value();

	// 2. Build 226-compartment athletic atlas separating 54.0 kg unladen tissue from +5.0 kg carried gear.
	BuiltAtlasPose atlas = buildHumanAthleticAtlas( mCfg, /*unladenBodyMassKg=*/54.0f, /*carriedMassKg=*/5.0f );

	// 3. Attach unified multi-compartment physiology 1-to-1 to all 226 muscle compartments.
	PhysiologyExertionSystem phys{};
	phys.attachToMusculotendonRig( pCfg, atlas.rig, /*unladenBodyMassKg=*/54.0f );

	// Preallocate excitation buffer once outside the simulation loop (0 steady-state heap allocs).
	std::vector<float> excitations( atlas.rig.muscleCount(), 0.12f );
	excitations[atlas.achillesRightMuscle] = 0.88f;
	excitations[atlas.quadricepsRightMuscle] = 0.82f;

	PhysiologyEnvironment env{};
	env.ambientTempC = 20.0f;
	env.relativeHumidity01 = 0.45f;
	env.airSpeedMPerS = 0.8f;
	env.clothingInsulationClo = 0.45f;
	env.autonomicThreat01 = 0.35f;

	// 4. Advance 60 Hz frame loop (Pillar 1 internally substeps 4x @ 240 Hz; Pillar 2 advances once/step).
	constexpr float kFrameDt = 1.0f / 60.0f;
	for ( int frame = 0; frame < 600; ++frame ) {
		MusculotendonStepInput mIn{};
		mIn.segmentPoses = atlas.restPoses;
		mIn.excitations01 = excitations;
		mIn.fatigueForceScale01 = phys.forceCapacities(); // Closed-loop peripheral force capacity!
		mIn.bypassWrapping = false;
		mIn.computeFiniteDiffMomentArms = true;

		const MusculotendonStepSummary sum = atlas.rig.step( mIn, kFrameDt, /*maxThreads=*/1u );
		phys.stepFromMusculotendon( atlas.rig, env, kFrameDt );

		if ( frame == 599 ) {
			const auto& st = phys.state();
			const auto& calf = phys.compartments()[atlas.achillesRightMuscle];
			const auto& arm = phys.compartments()[atlas.bicepsRightMuscle];
			std::printf( "Frame %d | F_tendon=%.0f N | Calf PCr=%.2f ForceCap=%.2f (Arm ForceCap=%.2f) | "
						 "HR=%.1f bpm | RR=%.1f/min | Core=%.2f C\n",
						 frame, sum.totalTendonForceN, calf.atpPcr01, calf.forceCapacity01,
						 arm.forceCapacity01, st.heartRateBpm, st.respiratoryRateBpm, st.coreTempC );
		}
	}
}
```

### 9.2 Recipe 2 — Full Multi-Layer Composition: Biomechanics + `AnatomicalSkeletonRig` + `FacialRigSystem` + `PoweredAnimationRig` + `VocalTractSynthesizer`

```cpp
#include "Engine/Audio/Frontier/PartitionedConvolutionAndVocalSynth.hpp"
#include "Engine/Biomechanics/MusculotendonAnatomy.hpp"
#include "Engine/Biomechanics/PhysiologyExertion.hpp"
#include "Engine/Rigging/Frontier/AnatomicalSkeletonRig.hpp"
#include "Engine/Rigging/Frontier/FacialRigSystem.hpp"
#include "Engine/Rigging/Frontier/PoweredAnimationRig.hpp"

void stepUnifiedCharacterBiomechanicsFrame(
	const engine::animation::SkeletonData& skel,
	engine::animation::PoseBuffer& animPose,
	engine::animation::PoseBuffer& finalPoweredPose,
	engine::biomechanics::MusculotendonRig& muscleRig,
	engine::biomechanics::PhysiologyExertionSystem& phys,
	const engine::biomechanics::MusculotendonStepInput& muscleIn,
	const engine::biomechanics::PhysiologyEnvironment& env,
	const engine::rigging::frontier::AnatomicalSkeletonRig& anatSkel,
	std::span<const uint32_t> spineBones,
	int32_t leftRibBone, int32_t rightRibBone, int32_t sternumBone, int32_t diaphragmBone,
	engine::rigging::frontier::FacialRigSystem& facialRig,
	engine::rigging::frontier::FacialControlInput& facialCtrl,
	engine::rigging::frontier::PoweredAnimationRig& poweredRig,
	uint32_t rightLegLinkIdx, uint32_t rightArmLinkIdx,
	uint32_t rightQuadMuscleIdx, uint32_t rightBicepsMuscleIdx,
	engine::audio::frontier::VocalVoiceParams& outVocalParams,
	float dtSec ) noexcept {

	using namespace engine::biomechanics;
	using namespace engine::rigging::frontier;

	// 1. Advance 240 Hz musculotendon equilibrium with closed-loop Pillar 2 force capacities.
	MusculotendonStepInput coupledIn = muscleIn;
	coupledIn.fatigueForceScale01 = phys.forceCapacities();
	(void)muscleRig.step( coupledIn, dtSec, /*maxThreads=*/1u );

	// 2. Advance single-source PhysiologyExertionSystem once per live simulation step.
	phys.stepFromMusculotendon( muscleRig, env, dtSec );

	// 3. Drive AnatomicalSkeletonRig ribcage / sternum / diaphragm from real respiratory phase & Vt.
	const SkeletonBreathDrive breath = phys.exportSkeletonBreathDrive();
	SpineTorsionInput spineIn{};
	spineIn.breathPhaseRad = breath.breathPhaseRad;
	spineIn.exertion01 = breath.exertion01;
	(void)anatSkel.solveSpineAndBreathing( skel, animPose, spineBones, leftRibBone, rightRibBone,
										   sternumBone, diaphragmBone, spineIn );

	// 4. Drive FacialRigSystem nostrils, mouth breathing, blink/droop & exertion cues.
	const FacialAutonomicDrive faceDrive = phys.exportFacialAutonomicDrive();
	facialCtrl.exertion01 = phys.state().wholeBodyExertion01;
	facialCtrl.setSymmetric( FacsActionUnit::AU38_NostrilDilator, faceDrive.nostrilFlare01 );
	facialCtrl.setSymmetric( FacsActionUnit::AU26_JawDrop, faceDrive.mouthBreathOpen01 );
	facialCtrl.setSymmetric( FacsActionUnit::AU4_BrowLowerer, faceDrive.browTension01 * 0.45f );
	(void)facialRig.evaluate( facialCtrl, dtSec );

	// 5. Couple local per-limb force capacity into Featherstone PoweredAnimationRig PD muscle motors!
	//    Fatigued legs soften under impact while fresh arms preserve crisp parry/guard stiffness.
	const auto comps = phys.compartments();
	poweredRig.setGlobalEffortScale( 1.0f - 0.35f * phys.state().wholeBodyFatigue01 );
	if ( rightQuadMuscleIdx < comps.size() ) {
		poweredRig.setLinkEffortScale( rightLegLinkIdx, comps[rightQuadMuscleIdx].forceCapacity01 );
	}
	if ( rightBicepsMuscleIdx < comps.size() ) {
		poweredRig.setLinkEffortScale( rightArmLinkIdx, comps[rightBicepsMuscleIdx].forceCapacity01 );
	}
	(void)poweredRig.step( skel, animPose, dtSec, finalPoweredPose );

	// 6. Drive procedural VocalTractSynthesizer breath phase, exertion & fatigue vocal jitter.
	const VocalExertionDrive vocal = phys.exportVocalExertionDrive();
	outVocalParams.bio.exertion01 = vocal.exertion01;
	outVocalParams.bio.fatigue01 = vocal.fatigue01;
	outVocalParams.bio.breathPhase01 = vocal.breathPhase01;
}
```

### 9.3 Recipe 3 — Objective-C++ / Metal 3.1 Two-Pass 40-Core GPU Tissue Dispatch + Exact Parity Verification

```objc
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Biomechanics/GpuMuscleFasciaSkin.hpp"

struct MetalBiomechanicsContext {
	id<MTLDevice> gpu = nil;
	id<MTLCommandQueue> queue = nil;
	id<MTLComputePipelineState> resolveContactsPipe = nil;
	id<MTLComputePipelineState> deformSkinPipe = nil;
	id<MTLBuffer> bufCapA = nil;
	id<MTLBuffer> bufCapB = nil;
	id<MTLBuffer> bufInVerts = nil;
	id<MTLBuffer> bufTopo = nil;
	id<MTLBuffer> bufLandmarks = nil;
	id<MTLBuffer> bufOutVerts = nil;
};

void dispatchBiomechanicsTissueGpu(
	const MetalBiomechanicsContext& ctx,
	const engine::biomechanics::GpuMuscleFasciaSkinSystem& bioGpu,
	const engine::biomechanics::MusculotendonRig& rig,
	const engine::biomechanics::PhysiologyExertionSystem& phys,
	uint32_t vertexCount, uint32_t landmarkCount ) {

	using namespace engine::biomechanics;
	const uint32_t compCount = rig.muscleCount();

	// 1. Zero-alloc host pack directly into Unified Shared Memory buffer A (no staging copy!).
	auto* capDst = static_cast<GpuMuscleCapsuleState*>( ctx.bufCapA.contents );
	const uint32_t packed = GpuMuscleFasciaSkinSystem::packCapsulesFromSimulation(
		rig, &phys, std::span<GpuMuscleCapsuleState>( capDst, compCount ) );

	GpuBioDispatchParams params = bioGpu.buildDispatchParams(
		vertexCount, packed, landmarkCount, phys.exportFacialAutonomicDrive().facialBlush01 );

	id<MTLCommandBuffer> cmd = [ctx.queue commandBuffer];
	id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];

	// 2. Pass 1: Ping-pong Jacobi inter-compartment contact resolution & exact area ovalization.
	id<MTLBuffer> srcCap = ctx.bufCapA;
	id<MTLBuffer> dstCap = ctx.bufCapB;
	const uint32_t tgCfg = bioGpu.config().threadgroupSize;
	if ( ( params.flags & GpuBioFlagTissueContact ) != 0u && params.compartmentCount > 0u ) {
		[enc setComputePipelineState:ctx.resolveContactsPipe];
		const NSUInteger capTg =
			std::min<NSUInteger>( tgCfg, ctx.resolveContactsPipe.maxTotalThreadsPerThreadgroup );
		for ( uint32_t it = 0u; it < bioGpu.config().contactSolverIterations; ++it ) {
			params.contactIteration = it;
			[enc setBuffer:srcCap offset:0 atIndex:0];
			[enc setBuffer:dstCap offset:0 atIndex:1];
			[enc setBytes:&params length:sizeof( params ) atIndex:2];
			[enc dispatchThreads:MTLSizeMake( params.compartmentCount, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( std::min<NSUInteger>( capTg, params.compartmentCount ), 1, 1 )];
			std::swap( srcCap, dstCap );
		}
	}

	// 3. Pass 2: Fused 40-core vertex bulge, tendon pop, bone-landmark slide, edge wrinkles & blush.
	//    Runs in the exact same MTLComputeCommandEncoder -> automatic Metal memory hazard barrier!
	[enc setComputePipelineState:ctx.deformSkinPipe];
	[enc setBuffer:ctx.bufInVerts offset:0 atIndex:0];
	[enc setBuffer:ctx.bufTopo offset:0 atIndex:1];
	[enc setBuffer:srcCap offset:0 atIndex:2]; // Final resolved ping-pong buffer
	[enc setBuffer:ctx.bufLandmarks offset:0 atIndex:3];
	[enc setBuffer:ctx.bufOutVerts offset:0 atIndex:4];
	[enc setBytes:&params length:sizeof( params ) atIndex:5];
	const NSUInteger skinTg =
		std::min<NSUInteger>( tgCfg, ctx.deformSkinPipe.maxTotalThreadsPerThreadgroup );
	[enc dispatchThreads:MTLSizeMake( params.vertexCount, 1, 1 )
		threadsPerThreadgroup:MTLSizeMake( std::min<NSUInteger>( skinTg, params.vertexCount ), 1, 1 )];

	[enc endEncoding];
	[cmd commit];
}
```

### 9.4 Recipe 4 — Live Map/Station Transition Serialization, Hot-Reload Preset Stacking & Unbounded `512`-Muscle / `131,072`-Vertex Override

```cpp
#include "Engine/Biomechanics/GpuMuscleFasciaSkin.hpp"
#include "Engine/Biomechanics/MusculotendonAnatomy.hpp"
#include "Engine/Biomechanics/PhysiologyExertion.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PresetLibrary.hpp"

#include <cstddef>
#include <vector>

bool transitionMapAndApplyUnboundedOverride(
	engine::core::ConfigRegistry& reg,
	const engine::biomechanics::PhysiologyExertionSystem& sourceMapPhys,
	engine::biomechanics::PhysiologyExertionSystem& destMapPhys,
	engine::biomechanics::MusculotendonRig& heroRig,
	engine::biomechanics::GpuMuscleFasciaSkinSystem& gpuTissue ) {

	using namespace engine::core;
	using namespace engine::biomechanics;

	// 1. Bit-exact zero-allocation live fatigue/EPOC/thermal carry-over across map/station load.
	std::vector<std::byte> blob( sourceMapPhys.requiredSerializedBytes() );
	size_t bytesWritten = 0u;
	if ( !sourceMapPhys.serializeStateInto( blob, bytesWritten ) ) {
		return false;
	}
	if ( !destMapPhys.restoreStateFrom( std::span<const std::byte>( blob.data(), bytesWritten ) ) ) {
		return false; // Rejected if magic/version/FNV-1a checksum mismatch
	}

	// 2. Stack a curated subsystem preset + lift capacities to 512 muscles / 131,072 vertices live!
	auto stackRes = PresetLibrary::applyStack( reg, { "biomechanics.ballet_dancer_athletic" } );
	if ( !stackRes ) {
		return false;
	}
	reg.setEngineOverrideJson(
		"Biomechanics/MusculotendonAnatomy",
		R"({"schema_version": 1, "initial_muscle_capacity": 512, "max_muscles": 0})" );
	reg.setEngineOverrideJson(
		"Biomechanics/GpuMuscleFasciaSkin",
		R"({"schema_version": 1, "initial_vertex_capacity": 131072, "max_vertices": 0, "initial_compartment_capacity": 512, "max_compartments": 0})" );

	const ReloadAllSummary reload = reg.reloadAllModified();
	if ( !reload.errors.empty() ) {
		return false;
	}
	heroRig.setConfig( reg.get<MusculotendonAnatomyConfig>( "Engine/Biomechanics/MusculotendonAnatomy" ) );
	destMapPhys.setConfig( reg.get<PhysiologyExertionConfig>( "Engine/Biomechanics/PhysiologyExertion" ) );
	gpuTissue.setConfig( reg.get<GpuMuscleFasciaSkinConfig>( "Engine/Biomechanics/GpuMuscleFasciaSkin" ) );
	return true;
}
```

### 9.5 Recipe 5 — Distilling Volumetric Biomechanics into a `< 64 KiB` INT8 `NeuralTissueDeformer` LOD Asset

```cpp
#include "Engine/Biomechanics/GpuMuscleFasciaSkin.hpp"
#include "Engine/Rigging/Frontier/NeuralTissueDeformer.hpp"

#include <cstdio>
#include <vector>

bool distillVolumetricBiomechanicsToNeuralLod(
	const engine::biomechanics::GpuMuscleFasciaSkinSystem& bioGpu,
	std::span<const engine::biomechanics::GpuBioSkinVertexInput> restSkinVerts,
	std::span<const engine::biomechanics::GpuBioSkinTopology> skinTopo,
	std::span<const std::vector<engine::biomechanics::GpuMuscleCapsuleState>> poseCapsuleSnapshots,
	uint32_t driverMuscleCount,
	engine::rigging::frontier::NeuralTissueDeformerAsset& outCompactInt8Asset ) {

	using namespace engine::biomechanics;
	using namespace engine::rigging::frontier;

	const uint32_t sampleCount = uint32_t( poseCapsuleSnapshots.size() );
	const uint32_t vertCount = uint32_t( restSkinVerts.size() );
	std::vector<GpuBioSkinVertexOutput> deformedScratch( vertCount );
	std::vector<float> trainFeatures;
	std::vector<engine::core::V3> trainDeltasCm;

	for ( uint32_t s = 0u; s < sampleCount; ++s ) {
		const auto& caps = poseCapsuleSnapshots[s];
		auto params = bioGpu.buildDispatchParams( vertCount, uint32_t( caps.size() ), 0u, 0.0f );
		GpuMuscleFasciaSkinSystem::deformSkinCpu( restSkinVerts, skinTopo, caps, {}, deformedScratch, params );
		GpuMuscleFasciaSkinSystem::exportNeuralTrainingDeltas(
			restSkinVerts, deformedScratch, caps, driverMuscleCount, trainFeatures, trainDeltasCm );
	}

	NeuralTissueDeformerConfig nCfg{};
	nCfg.trainEpochs = 300u;
	auto fitRes = NeuralTissueTrainer::fit(
		sampleCount, /*inputDim=*/driverMuscleCount * 2u, vertCount,
		trainFeatures, trainDeltasCm, nCfg,
		/*hidden1=*/24u, /*hidden2=*/24u, /*pcaComponents=*/8u );
	if ( !fitRes ) {
		return false;
	}
	const auto& [asset, metrics] = fitRes.value();
	outCompactInt8Asset = asset;
	std::printf( "Distilled Neural LOD: PCA var=%.2f%%, RMSE=%.4f cm, size=%.1f KiB\n",
				 metrics.pcaVarianceCaptured * 100.0f, metrics.trainRmseCm,
				 double( metrics.modelTotalBytes ) / 1024.0 );
	return true;
}
```

---

## 10. Automated Verification Matrix (`tests/FrontierBiomechanicsTest.mm`), Invariants & Troubleshooting Runbook

### 10.1 Automated Proof & Adversarial Negative-Control Matrix (`FrontierBiomechanicsTest.mm`)

| Suite | Sub-Proof | Enforced Quantitative Gate / Physical Invariant | Negative Control Verified |
|---|---|---|---|
| **Suite 0** | Opt-In Zero Cost, Mirrored Configs, 4 Curated Presets, Upward Overrides | `0 B` heap / `0` allocs unattached; all 3 base JSONs load cleanly; 4 curated presets strictly manifest+key audited & reversibly reset; upward override lifts to `512` muscles & `131,072` verts | Rejects `UnknownKey`, `SchemaVersionMismatch`, `activation_tau > deactivation_tau`, non-pow2 `threadgroup_size = 300`, `resting_hr >= max_hr`, and enforces soft `max_muscles = 512` boundary |
| **Suite 1** | Hill-Thelen Curves, Pennation, Moltubakk Achilles, Wrapping, Mass Split, 226-Comp `1T == 18T` | $f_L$ symmetric peak `1.0`; $f_V$ $C^1$ across `v = 0` (`< 0.05` slope delta); pennation err `< 1e-6 m`; tendon $dE/dl_t == F_t$ (`< 1e-3`); Achilles stores `> 8 J`, recoils `< 25%`, $P_{\text{ecc}} > 50\text{ W}$; knee wrap `+3.6 cm` (`±0.2 cm`) moment arm across `20..110°`; all 7 `SynovialJointKind`s present; `226` comps @ `240 Hz` **`< 0.08 ms` p50**, `0` allocs; `36`-char batch & intra-rig **`1T == 18T` IEEE-754 bitwise exact**; `96`-comp Quadruped atlas valid | `bypassWrapping = true` at `95°` knee cuts through bone and **inverts** extensor moment arm to negative (`< 0.0 m`); adding `+25 kg` carried mass shifts CoM `> 2×` more than `+5 kg` and raises shoulder grav torque while keeping `unladenBodyMassKg` & muscle `volumeM3` invariant |
| **Suite 2** | Multi-Compartment Physiology, Live Persistence, Recovery, `1T == 18T` | `120 s` lower-limb sprint: calf/quad `atpPcr01 < 0.25`, lactate `> 8 mmol/L`, `forceCapacity01 < 0.60` (`>= floor`), `8–12 Hz` tremor `> 0.005`, `HR > 155 bpm`, `RR > 32/min`, sweat `> 0.2 L/h`, downstream drives elevated; **`< 5.0 µs/char` p50**, `0` allocs; bit-exact `serializeStateInto` / `restoreStateFrom` (`memcmp == 0`, `0` allocs); `5 s` post-sprint HR stays elevated (`+60 bpm` EPOC); `90 s` rest recovers PCr `> 0.90`; `36`-char `1T == 18T` exact | Resting right biceps stays `atpPcr01 > 0.95` & `forceCapacity01 > 0.98` (proves zero legacy stamina bar!); flipping 1 byte (`^ 0x5A`) in serialized blob is **rejected loudly** by FNV-1a checksum |
| **Suite 3** | Live 40-Core Metal GPU Proofs A–F (`GpuMuscleFasciaSkin.metal`) | **A:** Constant-volume bulge $V_{\text{contracted}}/V_{\text{rest}} \in [0.98, 1.02]$; **B:** Taut Achilles ridge `> 0.55 cm`, `> 10×` low tension, lateral `< 10%`; **C:** `1.85 cm` overlap resolved to **`<= 1e-4 cm`**, ovalization area ratio $r_{\min}r_{\max}/r_{\text{live}}^2 \in [0.9999, 1.0001]$; **D:** Patella + clavicle `minClearance >= -1e-4 cm` (`0` clips), positive tangential slide; **E:** `65,536 v × 226 c × 64 lm` **`< 0.20 ms` p50**, **`>= 15×` less VRAM** vs `150 MiB` UE 5.9 Chaos Flesh, CPU↔GPU parity `< 1e-3 cm` pos / `< 1e-3` norm / `< 1e-4` blush; **F:** `131,072 v × 512 c` finite + Neural LOD `> 98%` PCA var, `< 0.05 cm` RMSE, `< 64 KiB` | Proof D negative control: disabling `GpuBioFlagBoneSkinSlide` causes deliberate patella clipping (`r < 2.60 cm`), confirming the bone-clearance detector catches regressions |

### 10.2 Failure Modes & Studio Troubleshooting Runbook

| Symptom / Failure Mode | Root Cause to Check | Exact Diagnostic & Fix |
|---|---|---|
| **Negative or flipped joint torque during deep knee/shoulder flexion** | Missing wrap surface on the muscle (`wrapIndices` empty), inverted `wrapSideBias`, or `MusculotendonStepInput::bypassWrapping == true`. | Inspect `st.wrapped` and compare `st.pathLengthM` vs `st.straightLineLengthM`. Confirm `WrapSurfaceDef::localRefDir` points toward the anatomical wrap side (e.g., `+X` anterior for femoral condyle) with `wrapSideBias = +1.0f`. |
| **Zero tendon force or flat elastic recoil despite high excitation** | `initializeRestLengthsFromPose()` was skipped after registering muscles whose geometric origin-to-insertion span exceeded `tendonSlackLengthM + l_opt * cos(alpha0)`, or vice versa (`pathLenM < tendonSlackLengthM`). | Always call `rig.initializeRestLengthsFromPose(restPoses)` once in the neutral bind pose so `l_ts = l_mt_rest - l_opt * cos(alpha_0)`, then check `st.tendonStrain > 0.0f` during active contraction. |
| **Slow Newton convergence or subtle jitter on ultra-stiff tendons (`> 500 kN/m`)** | `sim_hz` lowered too far (e.g. `60 Hz`) or `equilibrium_newton_iters` too small (`< 4`). | Keep `sim_hz >= 240.0` (or `480.0` via `Bio_*_HighPrecision_480Hz`) and `equilibrium_newton_iters = 6..8`. Verify `dampingRatioZeta` is in `[0.15, 0.35]`. |
| **Resting limbs fatiguing alongside sprinting limbs** | Caller passed `globalExternalPowerW` instead of per-compartment `compartmentMetabolicPowerW` (or called `stepFromMusculotendon` with uniform high excitations across all muscles). | Populate `PhysiologyStepInput::compartmentMetabolicPowerW` per compartment (or call `stepFromMusculotendon()` with anatomically localized excitations). Confirm `phys.compartments()[armIdx].atpPcr01 > 0.95f` during isolated lower-limb work. |
| **Fatigue resets to 100% across station/map changes** | New level constructed a fresh `PhysiologyExertionSystem` without transferring the `'OPHY'` binary state blob. | Call `serializeStateInto()` before unloading the source map and `restoreStateFrom()` on the destination rig after `attachToMusculotendonRig()`; assert `restoreStateFrom() == true`. |
| **Residual inter-compartment capsule penetration (`> 0.01 cm`) in Pass 1** | Adjacent compartments have disjoint `collisionGroupMask` (`meta.z`) bits, `GpuMuscleFlagAllowContactResolve` is unset, `contact_solver_iterations` is too low for dense clusters, or ping-pong `bufCapA` was not re-seeded from host before the next frame. | Check `measureCapsulePenetration()`. Ensure colliding compartments share a bit in `meta.z`, increase `contact_solver_iterations` from `4` to `6` (as in `HeavyArmored_Knight`), and always bind the final `srcCap` after the ping-pong loop to Pass 2 `[[buffer(2)]]`. |
| **Skin clips through patella, clavicle, or malleolus during extreme flexion** | `GpuBioFlagBoneSkinSlide` disabled, `topo.landmarkIdxA/B == kGpuBioInvalidIndex`, or `min_dermis_clearance_cm` set below mesh vertex offset. | Verify `topo.landmarkIdxA` binds the nearest landmark index, ensure `GpuBioFlagBoneSkinSlide` is enabled in `gpu_muscle_fascia_skin_config.json`, and keep `min_dermis_clearance_cm >= 0.18 cm`. |
| **CPU ↔ Metal GPU parity drift `> 1e-3 cm`** | Shader compiled with unsafe fast-math NaN/inf optimizations (`MTLMathModeFast` instead of `MTLMathModeSafe`), or Pass 2 bound `bufCapA` instead of the post-ping-pong `resolvedCaps` buffer on an odd iteration count. | Always compile `GpuMuscleFasciaSkin.metal` with `MTLMathModeSafe` + `-Werror`, and track `srcCap` across `std::swap(srcCap, dstCap)` so Pass 2 always reads the final resolved capsule buffer. |
| **Config load fails with `RangeViolation` / `UnknownKey`** | Typo in JSON override key, `activation_tau > deactivation_tau`, non-power-of-two `threadgroup_size`, or `resting_* >= max_*` in `physiology_exertion_config.json`. | Log `res.error().format()` directly; it prints exact file path, offending key, and violated bound without overwriting the live config POD. |

---

## 11. Complete 226-Compartment Human Athletic & 96-Compartment Quadruped Anatomy Inventory

This section documents the exact skeletal hierarchy, analytical wrap surfaces, compartment-by-compartment architectural parameters, and antagonist couplings constructed by `buildHumanAthleticAtlas()` and `buildQuadrupedAtlas()` in `OrraMetal/Engine/Biomechanics/MusculotendonAnatomy.hpp`.

### 11.1 `buildHumanAthleticAtlas`: 40-Segment Axial & Bilateral Appendicular Skeleton

All coordinates below are scaled allometrically at build time by $\text{lengthScale} = (M_{\text{unladen}} / M_{\text{ref}})^{1/3}$ (`1.0` at `54.0 kg` reference), muscle volumes scale linearly with $M_{\text{unladen}} / M_{\text{ref}}$, and Moltubakk Achilles tendon stiffness scales by $(M_{\text{unladen}} / M_{\text{ref}})^{1/3}$. Carried mass fractions (`carryFrac`) act strictly on `BodySegmentDef::carriedMassKg` at `carriedComLocalCm` without ever altering tissue volume.

| Segment Group | Count | `AnatomicalRegion` | Body Mass Fraction | Carried Load Share & Offset (`cm`) | Parent Joint `SynovialJointKind` | Primary ROM (`rad`) & Passive Stiffness (`N·m/rad`) |
|---|---|---|---|---|---|---|
| **Pelvis** (`segPelvis`) | `1` | `PelvisHip` | `0.136` | `35%` @ `(-2, 0, -4)` | *(Root)* | — |
| **Lumbar Spine (`L5..L1`)** (`segSpine[0..4]`) | `5` | `Trunk` | `0.014` each | `0%` | `Coupled` (`3` DoF) | `[-0.14, +0.18]`, `22.0` |
| **Thoracic Spine (`T12..T1`)** (`segSpine[5..16]`) | `12` | `Trunk` | `0.0195` each | `40%` on `T7` (`v == 10`) @ `(-6, 0, 0)` | `Coupled` (`3` DoF) | `[-0.14, +0.18]`, `22.0` |
| **Cervical Neck** (`segNeck`) | `1` | `NeckHead` | `0.020` | `0%` | `Pivot` (`1` DoF, Z-twist) | `[-1.25, +1.25]`, `10.0` |
| **Head** (`segHead`) | `1` | `NeckHead` | `0.068` | `0%` | `Condyloid` (`2` DoF) | `[-0.75, +0.75]`, `9.0` |
| **Clavicles (L/R)** (`segClav[0..1]`) | `2` | `ShoulderArm` | `0.008` each | `0%` | `Saddle` (`2` DoF) | `[-0.35, +0.60]`, `12.0` |
| **Scapulae (L/R)** (`segScap[0..1]`) | `2` | `ShoulderArm` | `0.012` each | `0%` | `Gliding` (`2` DoF) | `[-0.45, +0.95]`, `11.0` |
| **Humeri (L/R)** (`segHum[0..1]`) | `2` | `ShoulderArm` | `0.028` each | `0%` | `BallAndSocket` (`3` DoF) | `[-1.00, +3.00]`, `14.0` |
| **Forearms (L/R)** (`segFore[0..1]`) | `2` | `ForearmHand` | `0.016` each | `0%` | `Hinge` (`1` DoF) | `[0.00, +2.53]`, `10.0` |
| **Hands (L/R)** (`segHand[0..1]`) | `2` | `ForearmHand` | `0.006` each | `15%` on Right hand @ `(+12, 0, 0)` | `Condyloid` (`2` DoF) | `[-1.20, +1.20]`, `6.0` |
| **Femora (L/R)** (`segFem[0..1]`) | `2` | `Thigh` | `0.102` each | `0%` | `BallAndSocket` (`3` DoF) | `[-0.52, +2.18]`, `24.0` |
| **Patellae (L/R)** (`segPat[0..1]`) | `2` | `Thigh` | `0.003` each | `0%` | `Gliding` (`2` DoF) | `[-0.40, +0.40]`, `15.0` |
| **Tibiae (L/R)** (`segTib[0..1]`) | `2` | `CalfAnkle` | `0.046` each | `0%` | `Condyloid` (`2` DoF, `0.35` flex-twist) | `[0.00, +2.55]`, `18.0` |
| **Feet (L/R)** (`segFoot[0..1]`) | `2` | `FootDigit` | `0.013` each | `5%` per boot @ `(+4, 0, -4)` | `Hinge` (`1` DoF) | `[-0.95, +0.55]`, `16.0` |
| **Toes (L/R)** (`segToe[0..1]`) | `2` | `FootDigit` | `0.002` each | `0%` | `Hinge` (`1` DoF) | `[-0.35, +1.25]`, `4.0` |

### 11.2 Analytical Wrap Surface Registry (9 Obstacles in `buildHumanAthleticAtlas`)

| Obstacle | Count | `WrapSurfaceKind` | Attached Bone | Local Center (`cm` × `lengthScale`) | Axis / RefDir | Radii (`cm` × `lengthScale`) | Wrapped Muscle Groups |
|---|---|---|---|---|---|---|---|
| `wrapHumeralHead[0..1]` | `2` | `Sphere` | `segHum[side]` | `(0, 0, 0)` | `Z` / `(0, ±1, 0.4)` | `2.8` isotropic | Deltoid (ant/mid/post), Rotator Cuff, Biceps Long Head |
| `wrapFemoralCondyle[0..1]` | `2` | `Cylinder` | `segFem[side]` | `(0, 0, -40.5)` | `Y` / `+X` (anterior) | `3.6` isotropic | All 8 Quadriceps Femoris heads (RF, VL, VI, VM) |
| `wrapWristRet[0..1]` | `2` | `Retinaculum` | `segFore[side]` | `(0, 0, -24.0)` | `Z` / `+X` | `2.2` aperture | All 11 wrist & finger flexor/extensor tendons per side |
| `wrapAnkleRet[0..1]` | `2` | `Retinaculum` | `segTib[side]` | `(1.5, 0, -37.0)` | `Z` / `+X` | `2.8` aperture | Tibialis Anterior & Extensor Hallucis/Digitorum Longus |
| `wrapThoraxEllipsoid` | `1` | `Ellipsoid` | `segSpine[10]` | `(2.0, 0, 0)` | `Z` / `+X` | `(10.5, 14.0, 16.5)` | External Oblique, Transversus Abdominis, Serratus, Latissimus Dorsi |

### 11.3 Complete 226-Compartment Human Muscle Inventory (`66 + 32 + 40 + 88 = 226`)

| Group & Muscle Compartment | Compartments (Bilateral) | `AnatomicalRegion` | Vol/Comp @ `54 kg` (`cm^3`) | $l_{\text{opt}}$ / $l_{ts}$ (`m`) | Pennation (`deg`) | $\tau_{\text{act}}$ / $\tau_{\text{deact}}$ (`ms`) | Rest Radius (`cm`) | Tendon Prominent / Wrap |
|---|---|---|---|---|---|---|---|---|
| **A. Axial & Trunk Wall (`66` total)** | | | | | | | | |
| Lumbar/Thoracic Multifidus slips (`15`/side) | `30` | `Trunk` | `10.7` | `0.045 / 0.030` | `18°` | `26 / 68` | `1.25` | No / None |
| Erector Spinae long slips (`2`/side) | `4` | `Trunk` | `185.0` | `0.140 / 0.13–0.14` | `8°` | `24 / 64` | `2.3–2.4` | No / None |
| Rectus Abdominis (`2`/side) | `4` | `Trunk` | `104.0` | `0.12–0.13 / 0.07–0.08` | `8°` | `24 / 64` | `1.60` | No / None |
| External Oblique (`2`/side) | `4` | `Trunk` | `73.0` | `0.110 / 0.090` | `8°` | `24 / 64` | `1.30` | No / `wrapThoraxEllipsoid` |
| Internal Oblique (`2`/side) | `4` | `Trunk` | `55.0` | `0.090 / 0.070` | `8°` | `24 / 64` | `1.20` | No / None |
| Quadratus Lumborum (`1`/side) | `2` | `Trunk` | `42.0` | `0.080 / 0.050` | `8°` | `24 / 64` | `1.40` | No / None |
| Iliopsoas Trunk (`1`/side) | `2` | `Trunk` | `120.0` | `0.110 / 0.100` | `8°` | `24 / 64` | `2.00` | No / None |
| Transversus Abdominis bands (`3`/side) | `6` | `Trunk` | `28.0` | `0.100 / 0.050` | `4°` | `22 / 58` | `0.90` | No / `wrapThoraxEllipsoid` |
| Serratus Anterior / Intercostal (`5`/side) | `10` | `Trunk` | `27.4` | `0.095 / 0.045` | `6°` | `20 / 54` | `1.10` | No / `wrapThoraxEllipsoid` |
| **B. Neck & Shoulder Girdle (`32` total)** | | | | | | | | |
| Sternocleidomastoid sternal/clav (`2`/side) | `4` | `NeckHead` | `22.1 / 22.05` | `0.110–0.115 / 0.052–0.055` | `5°` | `15 / 45` | `1.10–1.15` | **Yes** / None |
| Splenius & Levator Scapulae (`2`/side) | `4` | `NeckHead` | `38.0 / 26.0` | `0.085–0.095 / 0.040–0.045` | `7°` | `18 / 50` | `1.15–1.35` | No / None |
| Trapezius upper/mid/lower (`3`/side) | `6` | `ShoulderArm` | `45.7` | `0.105 / 0.055` | `8°` | `18 / 52` | `1.70` | No / None |
| Latissimus Dorsi (`2`/side) | `4` | `ShoulderArm` | `118.5` | `0.175 / 0.145` | `6°` | `18 / 52` | `2.10` | No / `wrapThoraxEllipsoid` |
| Pectoralis Major (`2`/side) + Minor (`1`/side) | `6` | `ShoulderArm` | `86.5 / 27.0` | `0.075–0.145 / 0.045–0.080` | `8°–9°` | `16–17 / 48–50` | `1.2–2.1` | No / None |
| Deltoid Ant / Mid / Post (`3`/side) | `6` | `ShoulderArm` | `78.3` | `0.095 / 0.075` | `20°` | `15 / 46` | `2.30` | No / `wrapHumeralHead` |
| Rotator Cuff Aggregate (`1`/side) | `2` | `ShoulderArm` | `92.0` | `0.068 / 0.048` | `16°` | `16 / 48` | `1.80` | No / `wrapHumeralHead` |
| **C. Arms, Forearms & Hands (`40` total)** | | | | | | | | |
| Biceps Brachii Long & Short (`2`/side) | `4` | `ShoulderArm` | `46.0 / 41.0` | `0.115–0.125 / 0.180–0.195` | `0°` | `14 / 44` | `1.8–1.9` | **Long=Yes** / Long=`wrapHumeralHead` |
| Brachialis (`1`/side) | `2` | `ShoulderArm` | `79.0` | `0.086 / 0.054` | `12°` | `15 / 46` | `1.85` | No / None |
| Triceps Brachii Long / Lat / Med (`3`/side) | `6` | `ShoulderArm` | `92 / 84 / 57` | `0.082–0.118 / 0.095–0.185` | `14°–16°` | `15 / 46` | `1.8–2.3` | **Long=Yes** / Antagonist↔Biceps Long |
| Brachioradialis, Pronator, Supinator (`3`/side) | `6` | `ForearmHand` | `37 / 24 / 18` | `0.042–0.165 / 0.032–0.115` | `4°–10°` | `14 / 42` | `1.0–1.45` | **BR=Yes** / None |
| Wrist/Finger Flexors & Extensors (`11`/side) | `22` | `ForearmHand` | `24.5` | `0.068 / 0.205` | `10°` | `13 / 40` | `0.95` | **Yes** / `wrapWristRet` |
| **D. Pelvis, Thigh, Calf & Foot (`88` total)** | | | | | | | | |
| Gluteus Max (`3`), Med (`3`), Min (`2`)/side | `16` | `PelvisHip` | `255 / 89 / 68.5` | `0.055–0.145 / 0.050–0.115` | `12°–18°` | `17–18 / 52–54` | `1.9–3.6` | No / None |
| Adductors + Hip Rotators/TFL/Sartorius (`11`/side) | `22` | `Thigh` | `167.4 / 58.0` | `0.115–0.125 / 0.110–0.135` | `9°–11°` | `17–18 / 52–54` | `1.7–2.7` | No / None |
| Quadriceps Femoris RF/VL/VI/VM (`8`/side) | `16` | `Thigh` | `117 / 265.5 / 232 / 163` | `0.088 / 0.215` | `14°` | `16 / 48` | `3.00` | **RF=Yes** / `wrapFemoralCondyle` |
| Hamstrings SM/ST/BFLH/BFSH (`6`/side) | `12` | `Thigh` | `108 / 103.5 / 175.5 / 70.2` | `0.098 / 0.245` | `11°` | `16 / 50` | `2.40` | **ST,BFLH=Yes** / Antagonist↔Quad |
| Medial Gastrocnemius (`1`/side, Moltubakk) | `2` | `CalfAnkle` | `237.6` | **`0.055 / 0.207`** | `17°` | `15 / 48` | `2.65` | **Yes** / `0.40 * AchillesK`; Antag↔TibAnt |
| Lateral Gastrocnemius (`1`/side) | `2` | `CalfAnkle` | `141.5` | `0.059 / 0.210` | `14°` | `15 / 48` | `2.20` | **Yes** / `0.22 * AchillesK` |
| Soleus Deep & Superficial (`2`/side) | `4` | `CalfAnkle` | `164.0` | `0.042 / 0.215` | `25°` | `19 / 58` | `2.60` | **Yes** / `0.19 * AchillesK` each |
| Shin & Foot Intrinsics (`7`/side) | `14` | `CalfAnkle` | `26–77` | `0.068 / 0.225` | `10°` | `15 / 46` | `1.45` | **Yes** / Ant. slips=`wrapAnkleRet` |

### 11.4 `buildQuadrupedAtlas`: 96-Compartment Digitigrade Predator Breakdown

Constructs `20` body segments (`Pelvis`, `Lumbar`, `Thorax`, `Neck`, `Head`, `Tail` + bilateral `Scapula`, `Humerus`, `Radius`, `FrontPaw`, `Femur`, `Tibia`, `Hock`), `19` synovial joints, `2` bilateral stifle wrapping cylinders (`R = 3.8 cm`), and `96` muscle compartments (`48`/side: `12` gallop spine, `12` forelimb, `12` hindlimb thigh/stifle, and `12` elongated `265 mm` calcaneal spring tendon compartments).

---

## 12. Complete 32-Preset Biomechanics Catalog Matrix, Data Cardinality (`erDiagram`) & Fragment Shader Integration

### 12.1 Data Cardinality Across Configs, Presets & Runtime Buffers (`erDiagram`)

```mermaid
erDiagram
    CONFIG_REGISTRY ||--|| MUSCULOTENDON_CONFIG : "loads Biomechanics/MusculotendonAnatomy"
    CONFIG_REGISTRY ||--|| PHYSIOLOGY_CONFIG : "loads Biomechanics/PhysiologyExertion"
    CONFIG_REGISTRY ||--|| GPU_TISSUE_CONFIG : "loads Biomechanics/GpuMuscleFasciaSkin"
    PRESET_LIBRARY }o--o{ CONFIG_REGISTRY : "stacks Layer-5 overlays & catalog patches"

    MUSCULOTENDON_RIG ||--o{ BODY_SEGMENT_DEF : "owns 40+ unladen/carried segments"
    MUSCULOTENDON_RIG ||--o{ SYNOVIAL_JOINT_DEF : "owns 39+ 7-kind joints"
    MUSCULOTENDON_RIG ||--o{ WRAP_SURFACE_DEF : "owns 9+ analytical geodesics"
    MUSCULOTENDON_RIG ||--o{ MUSCULOTENDON_DEF : "owns 226..512+ compartments"
    MUSCULOTENDON_DEF ||--|| MUSCULOTENDON_STATE : "advances at 240 Hz"

    PHYSIOLOGY_SYSTEM ||--|| CARDIOPULMONARY_STATE : "integrates VO2 / EPOC / HR / Thermal"
    PHYSIOLOGY_SYSTEM ||--o{ COMPARTMENT_METABOLIC : "1-to-1 with muscle compartments"
    COMPARTMENT_METABOLIC }o--|| MUSCULOTENDON_STATE : "reads metabolicPowerW, writes forceCapacity01"

    GPU_TISSUE_SYSTEM ||--o{ GPU_CAPSULE_STATE : "packs 2x ping-pong 96 B capsules"
    GPU_TISSUE_SYSTEM ||--o{ GPU_BONE_LANDMARK : "binds 64+ 48 B bone landmarks"
    GPU_TISSUE_SYSTEM ||--o{ GPU_SKIN_VERTEX_OUT : "deforms 65K..131K+ 48 B vertices"
```

### 12.2 All 8 Archetypes × 4 Environmental/Precision Regimes (`Catalog/AnimationRiggingAndBio/Bio_*`)

Each archetype below exists in all **4 environmental/solver variants** (`_Temperate20C_240Hz`, `_ArcticMinus15C_Cold` [`ambient_temp_c = -15`, `blush = 0.45`, `sweat_cooling = 0.55`], `_Desert42C_HeatFlush` [`ambient_temp_c = 42`, `blush = 2.2`, `sweat_cooling = 1.85`], and `_HighPrecision_480Hz` [`sim_hz = 480`, `newton_iters = 12`, `blush = 1.25`, `sweat_cooling = 1.15`])—totaling **32** verified catalog presets:

| Catalog Archetype Prefix | Mass (`kg`) | $\sigma_0$ (`Pa`) | $\tau_{\text{act}}/\tau_{\text{deact}}$ (`ms`) | Achilles $k$ (`N/m`) | HR Rest/Max (`bpm`) | $VO_{2\max}$ | Coupled `AnatomicalSkeletonRig` Overrides |
|---|---|---|---|---|---|---|---|
| `Bio_ClassicalBallet_54kg_*` | `54.0` | `285,000` | `11 / 42` | `265,000` | `48 / 198` | `64.0` | `max_demi_pointe_deg = 82`, `windlass_arch_lift_cm = 0.85`, `clavicle_max_elev = 42` |
| `Bio_OlympicSprinter_72kg_*` | `72.0` | `350,000` | `8 / 36` | `340,000` | `46 / 202` | `60.0` | `v_max = 14.5`, `atp_pcr = 640`, `glyco = 44`, `max_demi_pointe_deg = 68` |
| `Bio_EnduranceRunner_60kg_*` | `60.0` | `245,000` | `18 / 58` | `230,000` | `39 / 192` | `82.0` | `sv_rest/max = 102/172`, `lact_clear = 90 s`, `met_eff = 0.32`, `diaphragm = 2.4 cm` |
| `Bio_HeavyPlateKnight_118kg_*` | `118.0` | `325,000` | `20 / 68` | `230,000` | `62 / 188` | `48.0` | `co_contraction = 1.85`, `max_sweat = 2.4 L/h`, `demi_pointe = 34`, `clavicle = 24` |
| `Bio_ExhaustedFatigued_Depleted_*` | `64.0` | `210,000` | `28 / 88` | `230,000` | `88 / 186` | `38.0` | `force_floor = 0.14`, `tremor_onset = 0.20`, `tremor_amp = 0.22`, `breath_exertion_gain = 2.4` |
| `Bio_StylizedHeroic_Exaggerated_*` | `76.0` | `520,000` | `6 / 28` | `230,000` | `44 / 225` | `96.0` | `stylization_force = 2.2`, `bulge = 2.0`, `atp_pcr = 950`, `force_floor = 0.58` |
| `Bio_LightAcrobat_48kg_*` | `48.0` | `295,000` | `10 / 38` | `230,000` | `50 / 204` | `68.0` | `v_max = 13.0`, `pcr_tau = 16 s`, `demi_pointe = 84`, `clavicle = 50`, `toe_splay = 24` |
| `Bio_ColossusBrute_260kg_*` | `260.0` | `620,000` | `32 / 95` | `720,000` | `42 / 152` | `56.0` | `vt_rest/max = 1.25/5.2 L`, `max_sweat = 3.4 L/h`, `rib/sternum/diaphragm = 2.8/2.4/3.8 cm` |

### 12.3 Wiring `GpuBioSkinVertexOutput` into Skin Material & Subsurface Fragment Shaders

Every output vertex written by `gpuDeformMuscleFasciaSkinKernel` into `[[buffer(4)]]` carries ready-to-shade physiological and mechanical channels that eliminate separate post-processing wrinkle or blush passes:

| `GpuBioSkinVertexOutput` Lane | Range & Units | Direct Material / Lighting Consumer |
|---|---|---|
| `posAndMicroStrain.xyz` | World/model `cm` | Final deformed vertex position feeding rasterization / ray-tracing BLAS refit |
| `posAndMicroStrain.w` | `~[0.75, 1.30]` (`1.0` rest) | Raw local skin stretch ratio (modulates pore anisotropy & dermis specular micro-roughness) |
| `normAndWrinkle.xyz` | Unit vector | Recomputed geometric+skinned vertex normal capturing live muscle belly & tendon ridge slope |
| `normAndWrinkle.w` | `[-1.0, +1.0]` | `+` (`0..+1`) blends compressed wrinkle normal/cavity map; `-` (`-1..0`) smooths pores under tension |
| `surfaceSignals.x` | `[0.0, 1.0]` | `vascularBlush01` — shifts Burley SSS hemoglobin absorption & subtle cutaneous warmth without albedo banding |
| `surfaceSignals.y` | `[0.0, 1.0]` | `tendonPop01` — tightens specular highlight sheen & subtle ischemic blanching right over taut tendon crests |
| `surfaceSignals.z` | `>= 0.0 cm` | `boneSlideDistCm` — telemetry / UV-relaxation weight over patella, clavicle, malleoli, and knuckles |
| `surfaceSignals.w` | Signed `cm` | `muscleBulgeCm` — radial displacement diagnostic & optional micro-vein prominence modulation |

---

## 13. Apple Silicon Execution Roofline, Metal 3.1 Compilation Contract & Extended Host Struct Atlas

### 13.1 Apple Silicon 18-Core CPU & 40-Core Metal GPU Roofline Discipline

| Optimization Principle | Concrete Implementation in `Engine/Biomechanics/` | Measured / Analytical Payoff |
|---|---|---|
| **Unified Shared Memory Zero-Copy Capsule Upload** | `GpuMuscleFasciaSkinSystem::packCapsulesFromSimulation()` writes `96 B` capsules straight into `MTLResourceStorageModeShared` (`226 × 96 B = 21.7 KiB`), avoiding CPU→staging→GPU copies. | Eliminates DMA staging latency; entire capsule array fits inside Apple M5 Max L1/L2 cache during Pass 1 and Pass 2. |
| **Zero-Scatter Gather Architecture in Pass 2** | Every GPU vertex thread owns exactly 1 `GpuBioSkinVertexOutput` (`48 B`) and gathers up to 4 muscle capsules + 2 bony landmarks + 2 edge-strain neighbors read-only—zero atomics, zero global barriers, zero race conditions. | Scales linearly across all 40 Metal GPU cores at `threadgroup_size = 256` (`128 B/vertex` total DRAM traffic). |
| **Transcendental-Free Hot-Path Fatigue Math** | `PhysiologyExertionSystem::step()` replaces `450+` per-character `std::pow()` calls with hardware `std::sqrt()` and FMA polynomial shaping (`pcrDeficit * sqrt(pcrDeficit)`, `lactNorm * (0.90 + 0.10 * lactNorm)`). | Keeps `226`-compartment whole-body + thermal update under the **`< 5.0 µs/char`** gate. |
| **Canonical Index-Ordered Reductions** | `MusculotendonRig::step()` parallelizes muscle chunks (`parallel_grain_size = 16`) via `AllCoreTeam::parallelForDeterministic()`, then accumulates `JointTorqueAccum` and `MusculotendonStepSummary` strictly in `m = 0..N-1` order. | Guarantees **IEEE-754 `1T == 18T` bit-exact determinism** with zero mutexes or atomic FP adds. |
| **Pre-Baked Curve Constants & Subtree Scratch** | `MusculotendonDef::bakeDerivedConstants()` computes `pennationWidthM`, `fiberDampingNsPerM`, and all 7 `TendonCurveConstants` once at registration; `MusculotendonRig` owns pre-sized `scratchWrapWorld_`, `scratchSubtreeMassKg_`, and `scratchSubtreeComNum_`. | **`0` steady-state heap allocations** verified via global `operator new` instrumentation. |

### 13.2 Strict Metal 3.1 Shader Compilation Contract

All Metal kernels in `OrraMetal/Engine/Biomechanics/GpuMuscleFasciaSkin.metal` MUST be compiled with the following `MTLCompileOptions` contract (verified in `FrontierBiomechanicsTest.mm` lines 133–145):

```objc
MTLCompileOptions* opts = [MTLCompileOptions new];
opts.mathMode = MTLMathModeSafe;                                   // Preserves IEEE NaN/Inf/sign semantics for exact CPU<->GPU parity
opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast; // Hardware SFU sqrt/exp/sin/cos within < 1e-3 cm parity
opts.languageVersion = MTLLanguageVersion3_1;                      // Metal 3.1 C++14/SIMD feature set
// Treat ANY NSError warning as a fatal build failure (-Werror parity):
// require(lib != nil && err == nil)
```

> **Shader Rule Reminder:** Never emit OSL script nodes (`ShaderNodeScript`), never fall back to CPU automatically for GPU tissue passes, and always validate both numerical parity (`deformSkinCpu` vs `gpuDeformMuscleFasciaSkinKernel`) and live Metal pixel appearance after changing any bulge, tendon, bone-slide, or blush formula.

### 13.3 Extended Host Struct Byte-Offset Atlas (ARM64 LP64)

```text
BodySegmentDef — 96 Bytes (alignof = 16)
+0x00 (4 B): uint32_t segmentId             +0x04 (4 B): uint32_t parentSegment
+0x08 (1 B): AnatomicalRegion region        +0x09..0B  : 3 B pad
+0x0C (4 B): float segmentBodyMassKg        +0x10 (4 B): float carriedMassKg        +0x14..1F: 12 B pad (V3 align)
+0x20 (16B): V3 restOffsetLocalCm           +0x30 (16B): V3 bodyComLocalCm
+0x40 (16B): V3 carriedComLocalCm           +0x50 (16B): V3 inertiaDiagKgM2
Total = 0x60 (96 B)

SynovialJointDef — 112 Bytes (alignof = 16)
+0x00 (4 B): uint32_t jointId               +0x04 (1 B): SynovialJointKind kind     +0x05..07: 3 B pad
+0x08 (4 B): uint32_t parentSegment         +0x0C (4 B): uint32_t childSegment
+0x10 (16B): V3 anchorInParentCm            +0x20 (16B): V3 axisPrimary
+0x30 (16B): V3 axisSecondary               +0x40 (16B): V3 axisTertiary
+0x50 (28B): 7 floats (min/maxPrimaryRad, min/maxSecondaryRad, passiveStiffness, passiveDamping, flexionAxialAllowanceRatio)
+0x6C (4 B): tail alignment padding -> Total = 0x70 (112 B)

WrapSurfaceDef — 96 Bytes (alignof = 16)                 WrapSurfaceWorld — 112 Bytes (alignof = 16)
+0x00 (1 B): WrapSurfaceKind kind (+3 B pad)             +0x00 (1 B): WrapSurfaceKind kind (+15 B pad)
+0x04 (4 B): uint32_t boneIndex (+8 B pad)               +0x10 (16B): V3 centerCm
+0x10 (16B): V3 localCenterCm                            +0x20 (16B): V3 axisX (aligned w/ refDir)
+0x20 (16B): V3 localAxis                                +0x30 (16B): V3 axisY
+0x30 (16B): V3 localRefDir                              +0x40 (16B): V3 axisZ (cylinder axis / ret normal)
+0x40 (16B): V3 radiiCm                                  +0x50 (16B): V3 radiiCm
+0x50 (4 B): float wrapSideBias (+12 B tail pad)         +0x60 (4 B): float wrapSideBias (+12 B tail pad)
Total = 0x60 (96 B)                                      Total = 0x70 (112 B)

MusculotendonDef — 208 Bytes (alignof = 16)
+0x00 (4 B): uint32_t compartmentId         +0x04 (4 B): uint32_t lineOfPullId
+0x08 (1 B): AnatomicalRegion region (+3B)  +0x0C (4 B): uint32_t originBone
+0x10 (4 B): uint32_t insertionBone (+12B)  +0x20 (16B): V3 originLocalCm
+0x30 (16B): V3 insertionLocalCm            +0x40 (24B): 6x uint32_t (viaOff/Cnt, wrapOff/Cnt, primaryJoint, antagonistIdx)
+0x58 (56B): 14 floats (volumeM3, lOpt, lTs, pennation, F0, kT, eps0T, tauAct, tauDeact, vMax, fEcc, mM, mT, zeta)
+0x90 (12B): 3 floats (restBellyRadiusCm, tendonDistalFraction, tissueCompliance01)
+0x9C (1 B): bool isTendonProminent (+3B)   +0xA0 (8 B): pennationWidthM, fiberDampingNsPerM
+0xA8 (28B): detail::TendonCurveConstants (7 pre-baked floats: eps0T, epsToe, fToe, kToe, invExpKMinus1, kLin, eToeNorm)
+0xC4 (12B): tail alignment padding -> Total = 0xD0 (208 B)
```

### 13.4 Memory Footprint Audit for a Complete `226`-Compartment Hero Character

| Sub-Allocation | Formula / Count | Exact Bytes |
|---|---|---|
| `MusculotendonRig::segments_` + subtree scratch (`40` segs) | `40 × (96 + 4 + 16)` | `4,640 B` (`4.53 KiB`) |
| `MusculotendonRig::joints_` + `jointTorques_` (`39` joints) | `39 × (112 + 64)` | `6,864 B` (`6.70 KiB`) |
| `MusculotendonRig::wrapSurfaces_` + `scratchWrapWorld_` (`9` wraps) | `9 × (96 + 112)` | `1,872 B` (`1.83 KiB`) |
| `MusculotendonRig::muscleDefs_` + `muscleStates_` + `scratchExcitation_` (`226` muscles) | `226 × (208 + 224 + 4)` | `98,536 B` (`96.23 KiB`) |
| `PhysiologyExertionSystem` (`226` comps, live + scratch + capacities) | `200 + 226 × (48 + 4 + 4 + 4)` | `13,760 B` (`13.44 KiB`) |
| **Total Host CPU State (Pillars 1 + 2, exact live payload)** | **Sum above (excluding vector reserve slack)** | **`125,672 B` (`122.73 KiB`)** |
| **Total GPU VRAM (Pillar 3, `65,536` verts × `226` comps × `64` landmarks)** | `computeRequiredGpuVramBytes(65536, 226, 64)` | **`8,435,152 B` (`8.044 MiB`)** |
