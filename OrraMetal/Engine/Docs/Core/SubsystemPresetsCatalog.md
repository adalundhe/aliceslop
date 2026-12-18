# OrraMetal Per-Subsystem Presets Catalog & Option Matrix

> **Scope:** Authoritative visual catalog and stacking guide for all **85 curated per-subsystem presets** across **21 engine domains** under `OrraMetal/Engine/Presets/Subsystems/**`, encompassing **328 strict partial deep-JSON overlay files** and covering **172 / 172 (100%)** of OrraMetal's mirrored `Engine/Config/**` schemas.
>
> **Zero-Fuss Integration:** Every preset directory is a drop-in override root consumable with zero C++ changes via `ORRA_CONFIG_OVERRIDES=dir1:dir2:...`, via `engine::core::ConfigRegistry::addOverrideSearchRoot(dir)`, or natively via `engine::core::PresetLibrary::applyStack({...})`. Every overlay is verified against its 1-to-1 base schema and live C++ `fromConfig()` validators by `OrraMetal/tests/SubsystemPresetsValidationTest.cpp`.
>
> **Complementary Catalog:** Pairs cleanly with OrraMetal's 20 cross-cutting presets under `Engine/Presets/{Performance,LookDev,Genre,Authoring}/` (Layers 1-4). All `Subsystems/**` manifests conform natively to `PresetManifest` (`schema_version: 1`, integer `recommended_stack_layer`, strict `overridden_modules`).

---

## Table of Contents

1. [5-Layer Preset Architecture & Deep-JSON Merge Semantics](#1-5-layer-preset-architecture--deep-json-merge-semantics)
2. [Interactive Subsystem Preset Decision Trees](#2-interactive-subsystem-preset-decision-trees)
3. [Master Coverage Summary Across All 21 Domains](#3-master-coverage-summary-across-all-21-domains)
4. [Complete Per-Domain Preset Catalog & Exact Parameter Deltas](#4-complete-per-domain-preset-catalog--exact-parameter-deltas)
   - [4.1 Core (3 Presets)](#41-core)
   - [4.2 Streaming (3 Presets)](#42-streaming)
   - [4.3 Render (4 Presets)](#43-render)
   - [4.4 Lighting (4 Presets)](#44-lighting)
   - [4.5 Camera (5 Presets)](#45-camera)
   - [4.6 Color (4 Presets)](#46-color)
   - [4.7 Materials (5 Presets)](#47-materials)
   - [4.8 World (4 Presets)](#48-world)
   - [4.9 Physics (7 Presets)](#49-physics)
   - [4.10 AI (5 Presets)](#410-ai)
   - [4.11 Navigation (4 Presets)](#411-navigation)
   - [4.12 Combat (4 Presets)](#412-combat)
   - [4.13 Audio (4 Presets)](#413-audio)
   - [4.14 Rigging (3 Presets)](#414-rigging)
   - [4.15 Animation (3 Presets)](#415-animation)
   - [4.16 AnimationModeling (2 Presets)](#416-animationmodeling)
   - [4.17 Biomechanics (7 Presets)](#417-biomechanics)
   - [4.18 Persistence (3 Presets)](#418-persistence)
   - [4.19 Cinematics (2 Presets)](#419-cinematics)
   - [4.20 Cooker (2 Presets)](#420-cooker)
   - [4.21 Interactive (7 Presets)](#421-interactive)
5. [Curated Multi-Domain Stacking Recipes & CLI One-Liners](#5-curated-multi-domain-stacking-recipes--cli-one-liners)
6. [Manifest Schema Contract, Custom Preset Authoring & Strict Validation](#6-manifest-schema-contract-custom-preset-authoring--strict-validation)

---

## 1. 5-Layer Preset Architecture & Deep-JSON Merge Semantics

OrraMetal's configuration engine (`Engine/Core/Config.hpp`) resolves every mirrored module (`Engine/Config/<Subdir>/<module>_config.json`) by deep-merging partial JSON objects in strict ascending precedence order:

1. **Base Mirrored Schema (Lowest Precedence):** `OrraMetal/Engine/Config/<Subdir>/<module>_config.json` — defines every required key, canonical default value, and `schema_version`.
2. **`ORRA_CONFIG_OVERRIDES` Environment Variable:** Colon-separated (`:`) list of preset directories evaluated strictly left-to-right (later directory wins per key).
3. **`ConfigRegistry::addOverrideSearchRoot(dir)`:** Programmatic C++ override roots evaluated in registration order (later-added root wins over earlier roots and over `ORRA_CONFIG_OVERRIDES`).
4. **Programmatic Runtime Patch (Highest Precedence):** `setEngineOverrideJson(...)` / `setGameOverrideJson(...)` for live sliders, debug toggles, and automated test fixtures.

Because every overlay performs a **recursive deep-object merge** (`mergeConfigObjectInPlace`), overriding `"optics": { "focal_length_mm": 40.0, "anamorphic_squeeze": 2.0 }` mutates *only* those two leaves while keeping all 28 untouched sibling keys in `Camera/physical_lens_config.json` verbatim. Any misspelled key, mismatched JSON value kind, or out-of-range value fails loudly at load time (`UnknownKey`, `TypeMismatch`, `RangeViolation`) and leaves the previous live POD untouched on hot-reload.

```mermaid
flowchart TD
    Base["Base Engine/Config/** (172 Mirrored Schemas)"] --> L1["Layer 1: Runtime & Hardware (Core/*, Streaming/*, Performance/*)"]
    L1 --> L2["Layer 2: Genre & Gameplay (Genre/*)"]
    L2 --> L3["Layer 3: LookDev & Optics (Lighting/*, Camera/*, Color/*, Materials/*, Cinematics/*)"]
    L3 --> L4["Layer 4: Authoring & Tooling (Cooker/*, DevTools, BlockingStudio)"]
    L4 --> L5["Layer 5: Targeted Subsystem Overrides (Render/*, World/*, Physics/*, AI/*, Nav/*, Combat/*, Audio/*, Rigging/*, Anim/*, Biomechanics/*, Persistence/*, Interactive/*)"]
    L5 --> Prog["Highest Precedence: Programmatic setEngineOverrideJson() Patches"]
    Prog --> Strict["Strict RFC 8259 Parse + finishStrict() + T::fromConfig() Range & Invariant Check"]
    Strict --> Pod["Immutable 128B-Aligned POD Slot in ConfigRegistry (0 Hot-Path Heap Allocs)"]
```

---

## 2. Interactive Subsystem Preset Decision Trees

Use the four domain-cluster decision trees below to pick exact subsystem presets in seconds.

### 2.1 Runtime, Streaming & Core Rendering Decision Tree

```mermaid
flowchart TD
    Start1["Choose Runtime, Streaming & Render Baseline"] --> QCore{"Primary CPU Scheduling Goal?"}
    QCore -->|"Determinism & Low Frame Variance"| C1["Core/LowJitter_Deterministic"]
    QCore -->|"18-Core M5 Max Peak Throughput"| C2["Core/AllCore_MaxThroughput"]
    QCore -->|"Battery / Thin Laptop / Headless CI"| C3["Core/UltraLean_MinimalFootprint"]
    C1 --> QStream{"Unified Memory / Storage Envelope?"}
    C2 --> QStream
    C3 --> QStream
    QStream -->|"8-16 GiB Laptop"| S1["Streaming/Laptop_TinyPool_128MiB"]
    QStream -->|"32+ GiB NVMe 4K Open World"| S2["Streaming/ZeroHitch_4K_NvmeDirect"]
    QStream -->|"64-128 GiB Studio Workstation"| S3["Streaming/WarmUma_InstantMount"]
    S1 --> QRender{"GPU Rendering Target?"}
    S2 --> QRender
    S3 --> QRender
    QRender -->|"Locked 60 fps Gameplay"| R1["Render/Balanced_60fps_TSR"]
    QRender -->|"Full-Res RT + ReSTIR GI + 6-Cascade RC"| R2["Render/MaxFidelity_HybridRT_GI"]
    QRender -->|"Neural NRC + NTC + Wave-Optics Glints/VRS"| R3["Render/Frontier2030_NeuralAndGlints"]
    QRender -->|"Unfiltered A/B Dry Reference Compare"| R4["Render/CleanReference_Debug"]
```

### 2.2 LookDev, Lighting, Camera, Color, Materials & Cinematics Decision Tree

```mermaid
flowchart TD
    Start2["Choose Artistic LookDev & Optical Stack"] --> QLight{"Lighting Mood?"}
    QLight -->|"Neutral LookDev Key/Fill/Rim"| L1["Lighting/Studio_KeyFillRim"]
    QLight -->|"Cathedrals & Volumetric Gobos"| L2["Lighting/Architectural_IES_Gobos"]
    QLight -->|"Dramatic Baroque Contrast"| L3["Lighting/Chiaroscuro_HighContrast"]
    QLight -->|"Twilight Physical Sky & Ozone"| L4["Lighting/ArcticBlueHour_PhysicalSky"]
    Start2 --> QCam{"Cinema Lens & Film Stock?"}
    QCam -->|"2x Widescreen 40mm T/2 Scope"| Cam1["Camera/Anamorphic40mm_T2_Cinema"]
    QCam -->|"Human-Eye 50mm Documentary"| Cam2["Camera/Natural50mm_Documentary"]
    QCam -->|"200mm Alexa 65 Portrait Bokeh"| Cam3["Camera/Telephoto200mm_Portrait"]
    QCam -->|"Monochrome Double-X 5222 Grain"| Cam4["Camera/Vintage_DoubleX_5222_Mono"]
    QCam -->|"Noir Dual-Plane Focus"| Cam5["Camera/SplitDiopter_NoirThriller"]
    Start2 --> QColor{"Display & Mastering Target?"}
    QColor -->|"Apple Pro Display / XDR 1600-Nit"| Col1["Color/AppleXDR_1600Nit_EDR"]
    QColor -->|"SDR Rec.709 / Blender AgX Parity"| Col2["Color/Rec709_AgX_Broadcast"]
    QColor -->|"DCI-P3 Theatrical ACES 2.0"| Col3["Color/ACES2_CinemaMastering"]
    QColor -->|"Unbiased Khronos PBR-Neutral"| Col4["Color/NeutralLookDev_Linear"]
    Start2 --> QMat{"Surface Weather & Thermal Regime?"}
    QMat -->|"Storm Rain Capillary Wetting"| M1["Materials/StormWet_Capillary"]
    QMat -->|"Moss, Salt Rust & UV Age"| M2["Materials/AgedRuins_HeavyWeathering"]
    QMat -->|"Freezing 265K Black Ice"| M3["Materials/SubZero_BlackIce_265K"]
    QMat -->|"Forge Heat & Tempered Steel"| M4["Materials/ForgeHeat_TemperedSteel"]
    QMat -->|"4,096+ Studio Mega-Library"| M5["Materials/Unbounded_4096_MegaLibrary"]
```

### 2.3 World, Physics, Biomechanics, Rigging & Animation Decision Tree

```mermaid
flowchart TD
    Start3["Choose World, Simulation & Character Stack"] --> QWorld{"Environment Scale & Hazard?"}
    QWorld -->|"Dense 524K Foliage Forest"| W1["World/DenseProcedural_Forest"]
    QWorld -->|"Overhanging Caves & Hydraulic Erosion"| W2["World/OverhangingCaverns_VolumetricSDF"]
    QWorld -->|"Destructible Urban Collapse"| W3["World/DestructibleUrban_Fracture"]
    QWorld -->|"Cyclonic Nubis3 Superstorm"| W4["World/Superstorm_Nubis3_Clouds"]
    Start3 --> QPhys{"Dominant Physics Solver Focus?"}
    QPhys -->|"120 Hz Rigid & Articulated Chains"| P1["Physics/Rigid_120Hz_Articulated"]
    QPhys -->|"131K GPU LBVH Debris Storm"| P2["Physics/Collision_65K_GpuLbvh_Debris"]
    QPhys -->|"Euphoria Active-Balance Ragdolls"| P3["Physics/Ragdoll_Euphoria_ActiveBalance"]
    QPhys -->|"Sparse VDB Fire & APIC-FLIP Liquid"| P4["Physics/Fluids_SparseVdb_Combustion"]
    QPhys -->|"Rough JONSWAP Storm Ocean"| P5["Physics/Ocean_RoughStorm_JONSWAP"]
    QPhys -->|"MPM Heavy Snow/Mud & 12x XPBD Cloth"| P6["Physics/Continuum_HeavySnowMud_MPM_XPBD"]
    QPhys -->|"1 cm Persistent Footprints & Gouges"| P7["Physics/Deformation_DeepPersistentTracks"]
    Start3 --> QChar{"Character Rigging, Anim & Physiology?"}
    QChar -->|"Hero 12-Weight + Fluid Motion Matching + Dancer 240Hz"| Ch1["Rigging/HeroAnatomical + Animation/FluidLocomotion + Biomechanics/TrainedDancer"]
    QChar -->|"Combat Warping + Endurance Physiology"| Ch2["Animation/SnappyCombat_MotionWarping + Biomechanics/EnduranceAthlete_LowFatigue"]
    QChar -->|"Facial Close-Up 96-AU + 256-FACS Sequencer"| Ch3["Rigging/FacialCloseUp_96AU_FACS + Cinematics/HeroCutscene_256FACS_Unbounded"]
    QChar -->|"4K Crowd Batching + 4-Weight Lean Rig"| Ch4["Rigging/FastCrowd_4Weights_Lean + Animation/CrowdLod_BatchedAnim"]
```

### 2.4 AI, Navigation, Combat, Audio, Persistence, Cooker & Interactive Decision Tree

```mermaid
flowchart TD
    Start4["Choose Gameplay, Audio, Persistence & Tooling"] --> QAI{"AI & Navigation Archetype?"}
    QAI -->|"Hyper-Acute 5-Sense Predator"| A1["AI/ApexPredator_Full5Senses + Audio/Stealth_HighDiffractionCues"]
    QAI -->|"Lean Acoustic Stealth Tripwire"| A2["AI/AcousticTripwire_100Byte + Navigation/MultiRadius_CityParkour"]
    QAI -->|"Elite MCTS + FP16 Neural Squads"| A3["AI/TacticalSquad_MctsAndNeural + Navigation/MultiRadius_CityParkour"]
    QAI -->|"20K Living City A-Life"| A4["AI/LivingCity_10K_ALife"]
    QAI -->|"100K GPU Crowd + NEON Flow Field"| A5["AI/HighDensity_ORCA_Crowd + Navigation/SwarmHorde_NeonFlowField"]
    QAI -->|"Aerial Flocks / Rolling Ships"| A6["Navigation/AerialFlocks_3D_VolumetricSVO or Navigation/RollingShip_MovingDeck"]
    Start4 --> QCombat{"Combat & Input Feel?"}
    QCombat -->|"120 Hz Precision Fencing"| Co1["Combat/PrecisionFencing_TightParry + Interactive/Input_TightCombatBuffer"]
    QCombat -->|"Heavy Posture & Blade Clashes"| Co2["Combat/HeavyPosture_BreakAndClash + Audio/TactileProcedural_FoleyFocus"]
    QCombat -->|"Multi-Part Monster Break"| Co3["Combat/MonsterHunt_MultiPartBreak"]
    QCombat -->|"Generous Stylized Combo Cancels"| Co4["Combat/StylizedAction_GenerousCancel + Interactive/Vfx_256K_DenseParticles"]
    Start4 --> QOps{"Persistence, Cooking & DevTools?"}
    QOps -->|"Ironman HMAC + Fsync Saves"| Op1["Persistence/Hardcore_HmacJournal_FullSync"]
    QOps -->|"Open-World CoW LZ4 Autosave"| Op2["Persistence/OpenWorld_CoW_DeltaAutoSave"]
    QOps -->|"1-Hour LZFSE Desync Bisector"| Op3["Persistence/Tournament_1Hour_DesyncReplay + Interactive/Netcode_RollbackAndEncryptedSync"]
    QOps -->|"Studio CI Gate / Hero Cooking / Wireframe"| Op4["Cooker/* + Interactive/DevTools_PerfettoAndDebugDraw + Interactive/BlockingStudio_WireframeAndGraph"]
```

---

## 3. Master Coverage Summary Across All 21 Domains

| # | Subsystem Domain | Presets | Overlay Files | Stack Layer(s) | Preset Names |
|---:|---|---:|---:|---|---|
| 1 | **Core** | 3 | 23 | L1 | `AllCore_MaxThroughput`, `LowJitter_Deterministic`, `UltraLean_MinimalFootprint` |
| 2 | **Streaming** | 3 | 9 | L1 | `Laptop_TinyPool_128MiB`, `WarmUma_InstantMount`, `ZeroHitch_4K_NvmeDirect` |
| 3 | **Render** | 4 | 25 | L5 | `Balanced_60fps_TSR`, `CleanReference_Debug`, `Frontier2030_NeuralAndGlints`, `MaxFidelity_HybridRT_GI` |
| 4 | **Lighting** | 4 | 16 | L3 | `Architectural_IES_Gobos`, `ArcticBlueHour_PhysicalSky`, `Chiaroscuro_HighContrast`, `Studio_KeyFillRim` |
| 5 | **Camera** | 5 | 15 | L3 | `Anamorphic40mm_T2_Cinema`, `Natural50mm_Documentary`, `SplitDiopter_NoirThriller`, `Telephoto200mm_Portrait`, `Vintage_DoubleX_5222_Mono` |
| 6 | **Color** | 4 | 12 | L3 | `ACES2_CinemaMastering`, `AppleXDR_1600Nit_EDR`, `NeutralLookDev_Linear`, `Rec709_AgX_Broadcast` |
| 7 | **Materials** | 5 | 23 | L3, L5 | `AgedRuins_HeavyWeathering`, `ForgeHeat_TemperedSteel`, `StormWet_Capillary`, `SubZero_BlackIce_265K`, `Unbounded_4096_MegaLibrary` |
| 8 | **World** | 4 | 13 | L5 | `DenseProcedural_Forest`, `DestructibleUrban_Fracture`, `OverhangingCaverns_VolumetricSDF`, `Superstorm_Nubis3_Clouds` |
| 9 | **Physics** | 7 | 28 | L5 | `Collision_65K_GpuLbvh_Debris`, `Continuum_HeavySnowMud_MPM_XPBD`, `Deformation_DeepPersistentTracks`, `Fluids_SparseVdb_Combustion`, `Ocean_RoughStorm_JONSWAP`, `Ragdoll_Euphoria_ActiveBalance`, `Rigid_120Hz_Articulated` |
| 10 | **AI** | 5 | 32 | L5 | `AcousticTripwire_100Byte`, `ApexPredator_Full5Senses`, `HighDensity_ORCA_Crowd`, `LivingCity_10K_ALife`, `TacticalSquad_MctsAndNeural` |
| 11 | **Navigation** | 4 | 7 | L5 | `AerialFlocks_3D_VolumetricSVO`, `MultiRadius_CityParkour`, `RollingShip_MovingDeck`, `SwarmHorde_NeonFlowField` |
| 12 | **Combat** | 4 | 13 | L5 | `HeavyPosture_BreakAndClash`, `MonsterHunt_MultiPartBreak`, `PrecisionFencing_TightParry`, `StylizedAction_GenerousCancel` |
| 13 | **Audio** | 4 | 18 | L5 | `BinauralHeadphones_Hrtf3rdOrder`, `Cathedral_RichAcousticPortals`, `Stealth_HighDiffractionCues`, `TactileProcedural_FoleyFocus` |
| 14 | **Rigging** | 3 | 18 | L3, L5 | `FacialCloseUp_96AU_FACS`, `FastCrowd_4Weights_Lean`, `HeroAnatomical_12Weights_400Bones` |
| 15 | **Animation** | 3 | 13 | L5 | `CrowdLod_BatchedAnim`, `FluidLocomotion_MotionMatching`, `SnappyCombat_MotionWarping` |
| 16 | **AnimationModeling** | 2 | 4 | L5 | `BalletBlocking_StrictRealism`, `StylizedAction_SmearAndArcs` |
| 17 | **Biomechanics** | 7 | 20 | L5 | `BalletDancer_Athletic`, `EnduranceAthlete_LowFatigue`, `Exhausted_HighTremor_Stressed`, `HeavyArmored_Knight`, `Quadruped_Predator`, `Stylized_Exaggerated`, `TrainedDancer_240Hz_Anatomical` |
| 18 | **Persistence** | 3 | 7 | L5 | `Hardcore_HmacJournal_FullSync`, `OpenWorld_CoW_DeltaAutoSave`, `Tournament_1Hour_DesyncReplay` |
| 19 | **Cinematics** | 2 | 2 | L3, L5 | `GameplayBarks_ZeroAlloc_Lean`, `HeroCutscene_256FACS_Unbounded` |
| 20 | **Cooker** | 2 | 8 | L4 | `HeroAsset_12Weights_Unbounded`, `StrictStudio_12Canary_8Weights` |
| 21 | **Interactive** | 7 | 22 | L4, L5 | `BlockingStudio_WireframeAndGraph`, `DevTools_PerfettoAndDebugDraw`, `Graph_ResponsiveSpringsAndBlends`, `Hud_4K_CrispMsdf`, `Input_TightCombatBuffer`, `Netcode_RollbackAndEncryptedSync`, `Vfx_256K_DenseParticles` |
| **Total** | **21 Domains** | **85** | **328** | **L1, L3, L4, L5** | **172 / 172 (100%) Engine Configs Covered** |

---

## 4. Complete Per-Domain Preset Catalog & Exact Parameter Deltas

Every value below is extracted verbatim from the validated JSON overlay files under `OrraMetal/Engine/Presets/Subsystems/` and compared directly against the base defaults in `OrraMetal/Engine/Config/`.

### 4.1 Core

**Layer 1 — Runtime & Scheduling Foundation** — **3 presets** covering **10 engine config modules**.

Controls the 18-core Apple Silicon `AllCoreTeam`, Chase-Lev job scheduler, deterministic fixed-rate `SystemScheduler`, lock-free `EventBus`, TLSF `RelocatableHeap`, ECS/scene initial reserves, spatial tile commit rings, and strict `PresetLibrary` audit policy.

> **Stacking Guidance:** Always place `Core/*` first in your override stack so downstream subsystem presets inherit consistent tick cadence and worker spin policies.

| Preset (`Subsystems/Core/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `AllCore_MaxThroughput` | L1 | 9 | **CPU:** high (sustained 18-core utilization during heavy waves); **GPU:** negligible; **Mem:** medium (+192 MiB relocatable & streaming heaps) | Unleashes all 18 Apple Silicon M5 Max cores with extended zero-syscall spin windows, high-capacity job deques, expanded ECS/mesh initial reserves, and generous streaming/defrag budgets. |
| `LowJitter_Deterministic` | L1 | 6 | **CPU:** low-medium (prefers 6 Super cores for small/medium waves); **GPU:** negligible; **Mem:** low (standard capacities) | Minimizes cross-cluster scheduling jitter with SuperCluster L2-local execution, tight futex spin windows, strict event-bus overflow checking, and deterministic 120 Hz rigid/combat fixed ticks. |
| `UltraLean_MinimalFootprint` | L1 | 8 | **CPU:** very low (short 20 us spins park idle workers immediately); **GPU:** negligible; **Mem:** very low (-70% core arena/heap reserves) | Minimizes RAM, idle power draw, and background thread wakeups for thin laptops, battery play, and headless CI test runners. |

#### `Subsystems/Core/AllCore_MaxThroughput` — All-Core 18-Thread Max Throughput

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Core/AllCore_MaxThroughput`
- **Stack Layer:** `1` — Layer 1 (Runtime/Hardware)
- **Tags:** `core`, `all-cores`, `m5-max`, `throughput`, `18-core`
- **Tradeoff Note:** Ideal for dense crowds, destruction, and multi-physics workloads on desktop/workstation Apple Silicon.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Core/AllCore_MaxThroughput`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Core/all_core_runtime_config.json`: `worker_spin_us`: 200 -> **400**; `join_spin_us`: 40 -> **80**; `barrier_spin_us`: 20 -> **40**; `max_team_threads` = 32 *(pinned)*; `dynamic_chunk_divisor_per_worker`: 4 -> **6**; `default_execution_tier`: auto -> **all_cores**
  - `Core/engine_config.json`: `streaming_heap_bytes`: 16777216 -> **67108864**; `enable_parallel` = true *(pinned)*; `defrag_copy_budget_bytes`: 65536 -> **262144**; `physics_rigid_hz` = 120 *(pinned)*; `combat_hz` = 120 *(pinned)*; `animation_ik_hz` = 120 *(pinned)*; `visibility_placement_hz` = 60 *(pinned)*; `fluid_gas_hz`: 30 -> **60**; `htn_ai_hz`: 20 -> **30**
  - `Core/entity_config.json`: `initial_entity_capacity`: 256 -> **4096**; `initial_component_pool_capacity`: 256 -> **4096**; `initial_bindings_capacity`: 64 -> **512**; `initial_message_handler_capacity`: 16 -> **64**; `revision_batch_size`: 4096 -> **8192**
  - `Core/event_bus_config.json`: `default_ring_capacity`: 256 -> **1024**; `staging_chunk_bytes`: 512 -> **1024**; `overflow_slab_chunks`: 64 -> **128**; `max_overflow_slabs`: 16 -> **32**; `default_overflow_policy` = strict_fail *(pinned)*
  - `Core/jobs_config.json`: `local_deque_capacity`: 1024 -> **2048**; `injector_queue_capacity`: 4096 -> **8192**; `worker_spin_us`: 200 -> **400**; `wait_spin_us`: 50 -> **100**; `worker_wait_timeout_us`: 100 -> **150**; `super_cluster_slice_multiplier` = 6 *(pinned)*
  - `Core/memory_config.json`: `default_arena_capacity_bytes`: 4194304 -> **16777216**; `default_relocatable_heap_bytes`: 67108864 -> **268435456**; `initial_heap_slot_reserve`: 256 -> **1024**; `initial_heap_span_reserve`: 512 -> **2048**; `tlsf_exact_bin_probes`: 4 -> **8**
  - `Core/scene_config.json`: `initial_mesh_vertex_capacity`: 256 -> **4096**; `initial_mesh_index_capacity`: 768 -> **12288**
  - `Core/static_tile_blob_config.json`: `lod0_radius`: 1 -> **2**; `lod1_radius`: 3 -> **4**; `lod2_radius`: 5 -> **7**; `max_commits_per_frame`: 4 -> **8**; `defrag_budget_per_frame_bytes`: 262144 -> **1048576**
  - `Core/system_scheduler_config.json`: `allow_parallel` = true *(pinned)*; `rigid_physics_hz` = 120 *(pinned)*; `rigid_physics_substeps` = 2 *(pinned)*; `animation_ik_hz` = 120 *(pinned)*; `fluid_pavement_hz` = 60 *(pinned)*; `gas_atmosphere_hz`: 30 -> **60**; `ai_htn_planning_hz`: 20 -> **30**; `procedural_streaming_hz`: 15 -> **30**; `default_max_catch_up_steps` = 4 *(pinned)*

#### `Subsystems/Core/LowJitter_Deterministic` — Low-Jitter Deterministic Cadence

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Core/LowJitter_Deterministic`
- **Stack Layer:** `1` — Layer 1 (Runtime/Hardware)
- **Tags:** `core`, `deterministic`, `low-jitter`, `super-cluster`, `fixed-tick`
- **Tradeoff Note:** Trades peak 18-core fan-out throughput for minimal frame-time variance and strict causal determinism.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Core/LowJitter_Deterministic`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Core/all_core_runtime_config.json`: `worker_spin_us`: 200 -> **80**; `join_spin_us`: 40 -> **20**; `barrier_spin_us`: 20 -> **12**; `max_team_threads`: 32 -> **18**; `dynamic_chunk_divisor_per_worker`: 4 -> **2**; `default_execution_tier`: auto -> **super_cluster**
  - `Core/engine_config.json`: `enable_parallel` = true *(pinned)*; `defrag_copy_budget_bytes`: 65536 -> **32768**; `physics_rigid_hz` = 120 *(pinned)*; `combat_hz` = 120 *(pinned)*; `animation_ik_hz` = 120 *(pinned)*; `visibility_placement_hz` = 60 *(pinned)*; `fluid_gas_hz` = 30 *(pinned)*; `htn_ai_hz` = 20 *(pinned)*
  - `Core/event_bus_config.json`: `default_ring_capacity`: 256 -> **512**; `default_overflow_policy` = strict_fail *(pinned)*
  - `Core/jobs_config.json`: `worker_spin_us`: 200 -> **80**; `wait_spin_us`: 50 -> **25**; `worker_wait_timeout_us`: 100 -> **60**; `super_cluster_slice_multiplier`: 6 -> **8**
  - `Core/preset_library_config.json`: `strict_manifest_fields` = true *(pinned)*; `audit_schema_on_apply` = true *(pinned)*; `rollback_on_reload_error` = true *(pinned)*
  - `Core/system_scheduler_config.json`: `allow_parallel` = true *(pinned)*; `measure_cpu_telemetry`: false -> **true**; `ewma_alpha`: 0.125 -> **0.1**; `input_combat_hz` = 120 *(pinned)*; `rigid_physics_hz` = 120 *(pinned)*; `rigid_physics_substeps` = 2 *(pinned)*; `animation_ik_hz` = 120 *(pinned)*; `default_max_catch_up_steps`: 4 -> **2**

#### `Subsystems/Core/UltraLean_MinimalFootprint` — Ultra-Lean Minimal Footprint

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Core/UltraLean_MinimalFootprint`
- **Stack Layer:** `1` — Layer 1 (Runtime/Hardware)
- **Tags:** `core`, `lean`, `battery`, `laptop`, `minimal-ram`
- **Tradeoff Note:** Reduces non-combat background cadence and spatial tile commit rings; combat stays responsive at 60 Hz.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Core/UltraLean_MinimalFootprint`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Core/all_core_runtime_config.json`: `worker_spin_us`: 200 -> **20**; `join_spin_us`: 40 -> **10**; `barrier_spin_us`: 20 -> **5**; `max_team_threads`: 32 -> **8**; `dynamic_chunk_divisor_per_worker`: 4 -> **2**; `default_execution_tier` = auto *(pinned)*
  - `Core/engine_config.json`: `streaming_heap_bytes`: 16777216 -> **8388608**; `defrag_copy_budget_bytes`: 65536 -> **16384**; `physics_rigid_hz`: 120 -> **60**; `combat_hz`: 120 -> **60**; `animation_ik_hz`: 120 -> **60**; `visibility_placement_hz`: 60 -> **30**; `fluid_gas_hz`: 30 -> **15**; `htn_ai_hz`: 20 -> **10**; `environment_weather_hz`: 10 -> **5**
  - `Core/entity_config.json`: `initial_entity_capacity`: 256 -> **128**; `initial_component_pool_capacity`: 256 -> **128**; `initial_bindings_capacity`: 64 -> **32**; `revision_batch_size`: 4096 -> **1024**
  - `Core/event_bus_config.json`: `default_ring_capacity`: 256 -> **128**; `overflow_slab_chunks`: 64 -> **32**; `max_overflow_slabs`: 16 -> **8**; `default_overflow_policy`: strict_fail -> **drop_oldest_counted**
  - `Core/jobs_config.json`: `local_deque_capacity`: 1024 -> **256**; `injector_queue_capacity`: 4096 -> **1024**; `worker_spin_us`: 200 -> **20**; `wait_spin_us`: 50 -> **10**; `worker_wait_timeout_us`: 100 -> **50**
  - `Core/memory_config.json`: `default_arena_capacity_bytes`: 4194304 -> **1048576**; `default_relocatable_heap_bytes`: 67108864 -> **16777216**; `initial_heap_slot_reserve`: 256 -> **64**; `initial_heap_span_reserve`: 512 -> **128**
  - `Core/static_tile_blob_config.json`: `lod0_radius` = 1 *(pinned)*; `lod1_radius`: 3 -> **2**; `lod2_radius`: 5 -> **3**; `max_commits_per_frame`: 4 -> **2**; `defrag_budget_per_frame_bytes`: 262144 -> **65536**
  - `Core/system_scheduler_config.json`: `input_combat_hz`: 120 -> **60**; `rigid_physics_hz`: 120 -> **60**; `rigid_physics_substeps`: 2 -> **1**; `animation_ik_hz`: 120 -> **60**; `fluid_pavement_hz`: 60 -> **30**; `gas_atmosphere_hz`: 30 -> **15**; `ai_htn_planning_hz`: 20 -> **10**; `procedural_streaming_hz`: 15 -> **10**; `weather_clouds_hz`: 10 -> **5**; `default_max_catch_up_steps`: 4 -> **2**

---

### 4.2 Streaming

**Layer 1 — Asset, Texture & PSO Streaming** — **3 presets** covering **3 engine config modules**.

Controls Metal `MTLIOCommandQueue` asset streaming, virtualized mip-tail `TextureStreamPool` residency, `MTLBinaryArchive` async PSO compilation concurrency, and per-frame I/O/mount/defrag budgets.

> **Stacking Guidance:** Match `Streaming/*` to the target Mac's Unified Memory pool (`Laptop_TinyPool_128MiB` for 8-16 GiB, `ZeroHitch_4K_NvmeDirect` for 32+ GiB, `WarmUma_InstantMount` for 64-128 GiB studio workstations).

| Preset (`Subsystems/Streaming/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `Laptop_TinyPool_128MiB` | L1 | 3 | **CPU:** low (throttled PSO compiler concurrency); **GPU:** low (reduced high-mip residency); **Mem:** very low (~144 MiB total streaming budget) | Tightly bounded 128 MiB UMA streaming envelope with compact 32px mip tails, conservative 8 MiB/frame I/O pacing, and 6-thread PSO compilation for 8-16 GiB laptops. |
| `WarmUma_InstantMount` | L1 | 3 | **CPU:** medium-high during initial warm-up, negligible once resident; **GPU:** negligible (zero thrash once warm); **Mem:** very high (~6.5 GiB resident cache ceiling) | Studio workstation preset exploiting massive Apple Silicon unified memory: 2 GiB asset heap, 4 GiB high-mip cache, huge residency hysteresis, and 32 mounts/frame for instant cinematic cuts. |
| `ZeroHitch_4K_NvmeDirect` | L1 | 3 | **CPU:** medium during zone transitions (18 concurrent PSO compiles); **GPU:** low (async MTLIO DMA); **Mem:** high (~1.6 GiB combined asset + texture pools) | High-throughput Metal MTLIOCommandQueue streaming tuned for 4K textures, rapid traversal, 18-core parallel PSO compilation, and zero pop-in hysteresis. |

#### `Subsystems/Streaming/Laptop_TinyPool_128MiB` — Laptop 128 MiB Tiny Streaming Pool

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Streaming/Laptop_TinyPool_128MiB`
- **Stack Layer:** `1` — Layer 1 (Runtime/Hardware)
- **Tags:** `streaming`, `laptop`, `128mib`, `low-memory`, `uma`
- **Tradeoff Note:** May stream down distant texture mips earlier during rapid camera sweeps to prevent UMA swap pressure.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Streaming/Laptop_TinyPool_128MiB`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Streaming/resource_stream_engine_config.json`: `asset_heap_bytes`: 67108864 -> **33554432**; `decode_scratch_bytes`: 8388608 -> **4194304**; `max_resident_assets`: 4096 -> **2048**; `max_zones`: 512 -> **256**; `default_load_radius_cm`: 12000.0 -> **7500.0**; `hysteresis_band_cm`: 4000.0 -> **2000.0**; `prediction_lead_sec`: 0.75 -> **0.5**; `min_zone_residency_frames`: 30 -> **15**; `texture_pool.max_textures`: 1024 -> **512**; `texture_pool.max_feedback_items`: 8192 -> **4096**; `texture_pool.tail_max_dim`: 64 -> **32**; `texture_pool.tail_heap_bytes`: 33554432 -> **16777216**; `texture_pool.high_mip_pool_bytes`: 134217728 -> **96468992**; `texture_pool.max_io_bytes_per_frame`: 33554432 -> **8388608**; `texture_pool.max_loads_per_frame`: 16 -> **6**; `texture_pool.hysteresis_frames`: 24 -> **12**; `texture_pool.eviction_hysteresis_margin`: 0.15 -> **0.1**; `shader_streamer.max_concurrent_compiles`: 16 -> **6**; `shader_streamer.max_submits_per_tick`: 8 -> **4**; `shader_streamer.maximize_concurrent_compilation`: true -> **false**; `shader_streamer.auto_populate_archive` = true *(pinned)*; `frame_budget.max_asset_heap_bytes`: 67108864 -> **33554432**; `frame_budget.max_asset_bytes_per_frame`: 8388608 -> **4194304**; `frame_budget.max_asset_mounts_per_frame`: 8 -> **4**; `frame_budget.max_texture_io_bytes_per_frame`: 33554432 -> **8388608**; `frame_budget.max_texture_loads_per_frame`: 8 -> **6**; `frame_budget.max_pso_submits_per_frame`: 8 -> **4**; `frame_budget.defrag_bytes_per_frame`: 262144 -> **131072**
  - `Streaming/shader_pipeline_streamer_config.json`: `max_concurrent_compiles`: 16 -> **6**; `max_submits_per_tick`: 8 -> **4**; `maximize_concurrent_compilation`: true -> **false**; `auto_populate_archive` = true *(pinned)*
  - `Streaming/texture_stream_pool_config.json`: `max_textures`: 1024 -> **512**; `max_feedback_items`: 8192 -> **4096**; `tail_max_dim`: 64 -> **32**; `tail_heap_bytes`: 33554432 -> **16777216**; `high_mip_pool_bytes`: 134217728 -> **96468992**; `max_io_bytes_per_frame`: 33554432 -> **8388608**; `max_loads_per_frame`: 16 -> **6**; `hysteresis_frames`: 24 -> **12**; `eviction_hysteresis_margin`: 0.15 -> **0.1**

#### `Subsystems/Streaming/WarmUma_InstantMount` — Warm 128 GiB UMA Instant Mount

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Streaming/WarmUma_InstantMount`
- **Stack Layer:** `1` — Layer 1 (Runtime/Hardware)
- **Tags:** `streaming`, `uma`, `workstation`, `instant-mount`, `cinematics`
- **Tradeoff Note:** Designed for 64-128 GiB M3/M4/M5 Max workstations, multi-angle filming, and fast scene reloads.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Streaming/WarmUma_InstantMount`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Streaming/resource_stream_engine_config.json`: `asset_heap_bytes`: 67108864 -> **2147483648**; `decode_scratch_bytes`: 8388608 -> **134217728**; `max_resident_assets`: 4096 -> **65536**; `max_zones`: 512 -> **4096**; `default_load_radius_cm`: 12000.0 -> **32000.0**; `hysteresis_band_cm`: 4000.0 -> **16000.0**; `prediction_lead_sec`: 0.75 -> **2.0**; `min_zone_residency_frames`: 30 -> **300**; `texture_pool.max_textures`: 1024 -> **16384**; `texture_pool.max_feedback_items`: 8192 -> **65536**; `texture_pool.tail_max_dim`: 64 -> **256**; `texture_pool.tail_heap_bytes`: 33554432 -> **268435456**; `texture_pool.high_mip_pool_bytes`: 134217728 -> **4294967296**; `texture_pool.max_io_bytes_per_frame`: 33554432 -> **268435456**; `texture_pool.max_loads_per_frame`: 16 -> **64**; `texture_pool.hysteresis_frames`: 24 -> **240**; `texture_pool.eviction_hysteresis_margin`: 0.15 -> **0.35**; `shader_streamer.max_concurrent_compiles`: 16 -> **32**; `shader_streamer.max_submits_per_tick`: 8 -> **32**; `shader_streamer.maximize_concurrent_compilation` = true *(pinned)*; `shader_streamer.auto_populate_archive` = true *(pinned)*; `frame_budget.max_asset_heap_bytes`: 67108864 -> **2147483648**; `frame_budget.max_asset_bytes_per_frame`: 8388608 -> **134217728**; `frame_budget.max_asset_mounts_per_frame`: 8 -> **32**; `frame_budget.max_texture_io_bytes_per_frame`: 33554432 -> **268435456**; `frame_budget.max_texture_loads_per_frame`: 8 -> **64**; `frame_budget.max_pso_submits_per_frame`: 8 -> **32**; `frame_budget.defrag_bytes_per_frame`: 262144 -> **4194304**
  - `Streaming/shader_pipeline_streamer_config.json`: `max_concurrent_compiles`: 16 -> **32**; `max_submits_per_tick`: 8 -> **32**; `maximize_concurrent_compilation` = true *(pinned)*; `auto_populate_archive` = true *(pinned)*
  - `Streaming/texture_stream_pool_config.json`: `max_textures`: 1024 -> **16384**; `max_feedback_items`: 8192 -> **65536**; `tail_max_dim`: 64 -> **256**; `tail_heap_bytes`: 33554432 -> **268435456**; `high_mip_pool_bytes`: 134217728 -> **4294967296**; `max_io_bytes_per_frame`: 33554432 -> **268435456**; `max_loads_per_frame`: 16 -> **64**; `hysteresis_frames`: 24 -> **240**; `eviction_hysteresis_margin`: 0.15 -> **0.35**

#### `Subsystems/Streaming/ZeroHitch_4K_NvmeDirect` — Zero-Hitch 4K NVMe Direct Streaming

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Streaming/ZeroHitch_4K_NvmeDirect`
- **Stack Layer:** `1` — Layer 1 (Runtime/Hardware)
- **Tags:** `streaming`, `4k`, `nvme-direct`, `zero-hitch`, `pso`
- **Tradeoff Note:** Eliminates mip pop-in during fast sprints or camera cuts on 32+ GiB Apple Silicon systems.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Streaming/ZeroHitch_4K_NvmeDirect`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Streaming/resource_stream_engine_config.json`: `asset_heap_bytes`: 67108864 -> **536870912**; `decode_scratch_bytes`: 8388608 -> **33554432**; `max_resident_assets`: 4096 -> **16384**; `max_zones`: 512 -> **1024**; `default_load_radius_cm`: 12000.0 -> **18000.0**; `hysteresis_band_cm`: 4000.0 -> **6000.0**; `prediction_lead_sec`: 0.75 -> **1.25**; `min_zone_residency_frames`: 30 -> **45**; `texture_pool.max_textures`: 1024 -> **4096**; `texture_pool.max_feedback_items`: 8192 -> **32768**; `texture_pool.tail_max_dim`: 64 -> **128**; `texture_pool.tail_heap_bytes`: 33554432 -> **134217728**; `texture_pool.high_mip_pool_bytes`: 134217728 -> **1073741824**; `texture_pool.max_io_bytes_per_frame`: 33554432 -> **67108864**; `texture_pool.max_loads_per_frame`: 16 -> **32**; `texture_pool.hysteresis_frames`: 24 -> **36**; `texture_pool.eviction_hysteresis_margin`: 0.15 -> **0.2**; `shader_streamer.max_concurrent_compiles`: 16 -> **18**; `shader_streamer.max_submits_per_tick`: 8 -> **16**; `shader_streamer.maximize_concurrent_compilation` = true *(pinned)*; `shader_streamer.auto_populate_archive` = true *(pinned)*; `frame_budget.max_asset_heap_bytes`: 67108864 -> **536870912**; `frame_budget.max_asset_bytes_per_frame`: 8388608 -> **33554432**; `frame_budget.max_asset_mounts_per_frame`: 8 -> **16**; `frame_budget.max_texture_io_bytes_per_frame`: 33554432 -> **67108864**; `frame_budget.max_texture_loads_per_frame`: 8 -> **24**; `frame_budget.max_pso_submits_per_frame`: 8 -> **16**; `frame_budget.defrag_bytes_per_frame`: 262144 -> **1048576**
  - `Streaming/shader_pipeline_streamer_config.json`: `max_concurrent_compiles`: 16 -> **18**; `max_submits_per_tick`: 8 -> **16**; `maximize_concurrent_compilation` = true *(pinned)*; `auto_populate_archive` = true *(pinned)*
  - `Streaming/texture_stream_pool_config.json`: `max_textures`: 1024 -> **4096**; `max_feedback_items`: 8192 -> **32768**; `tail_max_dim`: 64 -> **128**; `tail_heap_bytes`: 33554432 -> **134217728**; `high_mip_pool_bytes`: 134217728 -> **1073741824**; `max_io_bytes_per_frame`: 33554432 -> **67108864**; `max_loads_per_frame`: 16 -> **32**; `hysteresis_frames`: 24 -> **36**; `eviction_hysteresis_margin`: 0.15 -> **0.2**

---

### 4.3 Render

**Layer 5 — Core Rendering & Post-Process Pipeline** — **4 presets** covering **14 engine config modules**.

Tunes `RenderGraph` heap aliasing, Clustered PBR, GPU Hi-Z visibility & ICB draw budgets, AAA shading models (Burley SSS, Marschner hair, thin-film, clearcoat), GTAO + reactive TSR, Hybrid SSR/Hardware-RT reflections, DRS/Checkerboard TAA, ReSTIR GI, Radiance Cascades, Neural Radiance Cache, Neural Texture Compression, Wave-Optics Glints/Polarization/VRS, and Post-Process.

> **Stacking Guidance:** Use `Balanced_60fps_TSR` for interactive gameplay, `MaxFidelity_HybridRT_GI` or `Frontier2030_NeuralAndGlints` for showcase capture, and `CleanReference_Debug` for pixel-exact dry A/B lookdev comparisons.

| Preset (`Subsystems/Render/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `Balanced_60fps_TSR` | L5 | 6 | **CPU:** low; **GPU:** medium (holds 13.5 ms GPU frame budget with 3 ms headroom); **Mem:** medium (half-res AO/reflections + heap aliasing) | Production 60 fps baseline pairing PID dynamic resolution scaling (0.72x-1.0x @ 13.5 ms target), reactive TSR, half-res GTAO & hybrid RT reflections, and 640x360 ReSTIR GI. |
| `CleanReference_Debug` | L5 | 4 | **CPU:** low; **GPU:** medium (native 1.0x locked resolution, reduced post-process); **Mem:** low | Strips bloom, vignette, grain, chromatic aberration, motion blur, fog, and aggressive temporal blending while locking 1.0x native resolution for pixel-exact lookdev and reference plate comparison. |
| `Frontier2030_NeuralAndGlints` | L5 | 6 | **CPU:** medium (all-core NTC training / cache sync); **GPU:** high (online NRC training + 3-bounce polarized RT + spectral caustics); **Mem:** medium (compressed NTC latents offset higher NRC/glint buffers) | Activates OrraMetal's frontier rendering stack: high-res online Neural Radiance Cache, 1024px 32 dB Neural Texture Compression, wave-optics microfacet glints with Stokes polarization & VRS, and dispersive spectral caustics. |
| `MaxFidelity_HybridRT_GI` | L5 | 9 | **CPU:** low-medium (larger visibility & cluster dispatch); **GPU:** very high (full-res RT + 720p ReSTIR + 6-cascade RC); **Mem:** high (1024x512 Hi-Z + full-res reflection/GI reservoirs) | Native 1.0x locked resolution with full-resolution hardware RT reflections, 1280x720 ReSTIR GI, 256x256 6-cascade Radiance Cascades, full-res 4-slice GTAO, and 11-tap Burley SSS. |

#### `Subsystems/Render/Balanced_60fps_TSR` — Balanced 60 FPS Reactive TSR & DRS

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Render/Balanced_60fps_TSR`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `render`, `60fps`, `tsr`, `drs`, `balanced`
- **Tradeoff Note:** Recommended default rendering layer for live interactive gameplay across Apple Silicon GPUs.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Render/Balanced_60fps_TSR`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Render/Graph/render_graph_config.json`: `enable_dead_pass_culling` = true *(pinned)*; `enable_heap_aliasing` = true *(pinned)*; `enable_memoryless_promotion` = true *(pinned)*
  - `Render/Lighting/restir_gi_config.json`: `buffer_width` = 640 *(pinned)*; `buffer_height` = 360 *(pinned)*; `initial_candidates`: 32 -> **24**; `temporal_m_clamp` = 20 *(pinned)*; `spatial_neighbors` = 4 *(pinned)*
  - `Render/PostProcess/post_process_config.json`: `composite.bloom_intensity`: 0.04 -> **0.035**; `composite.vignette_strength`: 0.0 -> **0.08**
  - `Render/TAA/checkerboard_taa_config.json`: `drs.target_frame_ms` = 13.5 *(pinned)*; `drs.min_scale`: 0.667 -> **0.72**; `drs.max_scale` = 1.0 *(pinned)*; `drs.downstep_rate`: 0.055 -> **0.05**; `drs.upstep_rate`: 0.015 -> **0.02**; `drs.up_hysteresis_frames`: 8 -> **10**; `drs.down_hysteresis_frames` = 2 *(pinned)*; `sharpness`: 0.25 -> **0.28**; `history_blend_max`: 0.97 -> **0.96**; `variance_gamma` = 1.25 *(pinned)*
  - `Render/Visuals/gtao_and_temporal_visuals_config.json`: `half_res_gtao` = true *(pinned)*; `enable_reactive_tsr` = true *(pinned)*; `gtao_slices` = 2 *(pinned)*; `gtao_steps_per_side` = 3 *(pinned)*; `contact_shadow_steps` = 4 *(pinned)*; `tsr_base_history_weight`: 0.9 -> **0.91**; `tsr_reactive_suppression` = 0.92 *(pinned)*; `froxel_dim_x` = 128 *(pinned)*; `froxel_dim_y` = 72 *(pinned)*; `froxel_dim_z` = 64 *(pinned)*
  - `Render/Visuals/hybrid_reflections_config.json`: `half_res_mode` = true *(pinned)*; `enable_hardware_rt` = true *(pinned)*; `max_ssr_steps` = 32 *(pinned)*; `atrous_iterations` = 2 *(pinned)*; `roughness_cutoff`: 0.55 -> **0.52**

#### `Subsystems/Render/CleanReference_Debug` — Clean Unfiltered A/B Reference Mode

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Render/CleanReference_Debug`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `render`, `reference`, `debug`, `a-b-comparison`, `unfiltered`
- **Tradeoff Note:** Ideal for dry reference comparison against offline path-traced renders without temporal smearing or post-process bias.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Render/CleanReference_Debug`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Render/PostProcess/post_process_config.json`: `fog.base_density`: 0.015 -> **0.0**; `fog.sun_intensity`: 2.5 -> **0.0**; `fog.ambient_intensity`: 0.12 -> **0.0**; `exposure.exposure_bias_ev` = 0.0 *(pinned)*; `composite.bloom_intensity`: 0.04 -> **0.0**; `composite.lut_strength` = 0.0 *(pinned)*; `composite.vignette_strength` = 0.0 *(pinned)*; `composite.dof_max_coc_px` = 0.0 *(pinned)*; `composite.motion_blur_scale` = 0.0 *(pinned)*; `composite.chromatic_aberration` = 0.0 *(pinned)*
  - `Render/TAA/checkerboard_taa_config.json`: `drs.min_scale`: 0.667 -> **1.0**; `drs.max_scale` = 1.0 *(pinned)*; `sharpness`: 0.25 -> **0.0**; `exposure` = 1.0 *(pinned)*; `film_grain_strength`: 0.012 -> **0.0**; `history_blend_min`: 0.05 -> **0.0**; `history_blend_max`: 0.97 -> **0.25**
  - `Render/Visuals/gtao_and_temporal_visuals_config.json`: `half_res_gtao`: true -> **false**; `enable_cloud_god_rays`: true -> **false**; `tsr_base_history_weight`: 0.9 -> **0.15**; `fog_base_density_m`: 0.018 -> **0.0**
  - `Render/Visuals/hybrid_reflections_config.json`: `half_res_mode`: true -> **false**; `rain_ripple_intensity`: 0.65 -> **0.0**; `temporal_weight`: 0.9 -> **0.35**

#### `Subsystems/Render/Frontier2030_NeuralAndGlints` — Frontier 2030 Neural GI, NTC & Wave-Optics Glints

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Render/Frontier2030_NeuralAndGlints`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `render`, `frontier`, `neural-radiance-cache`, `ntc`, `glints`, `polarization`, `vrs`
- **Tradeoff Note:** Showcases next-generation neural and wave-optics rendering on Apple M4/M5 GPU hardware raytracing.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Render/Frontier2030_NeuralAndGlints`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Render/Lighting/spectral_caustics_config.json`: `heightfield_dim`: 256 -> **512**; `photon_grid_dim`: 256 -> **512**; `receiver_width`: 512 -> **1024**; `receiver_height`: 512 -> **1024**; `optical_medium` = flint_glass *(pinned)*; `color_space`: linear_srgb -> **acescg**; `enable_fresnel_transmission` = true *(pinned)*; `enable_chromatic_dispersion` = true *(pinned)*
  - `Render/Neural/neural_radiance_cache_config.json`: `inference_width`: 640 -> **1280**; `inference_height`: 360 -> **720**; `max_train_samples`: 4096 -> **16384**; `mini_batches_per_frame`: 1 -> **2**; `base_resolution`: 4 -> **8**; `max_resolution`: 128 -> **256**; `ema_alpha`: 0.5 -> **0.4**; `enable_self_bootstrap` = true *(pinned)*
  - `Render/Neural/neural_texture_compression_config.json`: `texture_width`: 512 -> **1024**; `texture_height`: 512 -> **1024**; `train_steps`: 240 -> **384**; `batch_texels_per_step`: 32768 -> **65536**; `qat_start_fraction`: 0.7 -> **0.75**; `target_min_psnr_db`: 28.0 -> **32.0**; `use_all_cores` = true *(pinned)*
  - `Render/Visuals/aaa_shading_models_config.json`: `enable_belcour_thin_film` = true *(pinned)*; `enable_kulla_conty_ms` = true *(pinned)*; `hair_glint_weight`: 0.35 -> **0.5**
  - `Render/Visuals/hybrid_reflections_config.json`: `enable_hardware_rt` = true *(pinned)*; `enable_water_film_optics` = true *(pinned)*; `atrous_iterations`: 2 -> **3**
  - `Render/WaveOptics/glint_polarized_vrs_config.json`: `screen_width`: 1280 -> **1920**; `screen_height`: 720 -> **1080**; `glint_base_roughness`: 0.28 -> **0.24**; `glint_micro_roughness`: 0.035 -> **0.025**; `glint_density_per_uv`: 256.0 -> **512.0**; `glint_max_lod_levels`: 12 -> **14**; `polarizer_enabled` = true *(pinned)*; `rt_width`: 640 -> **960**; `rt_height`: 360 -> **540**; `rt_max_bounces`: 3 -> **4**; `rt_specular_roughness_cutoff`: 0.35 -> **0.45**; `rt_restir_spatial_neighbors`: 4 -> **6**; `rt_restir_temporal_m_clamp`: 16 -> **24**; `vrs_coc_2x_threshold_px`: 4.0 -> **5.0**; `vrs_coc_4x_threshold_px`: 8.0 -> **10.0**; `vrs_enable_metal_rate_map` = true *(pinned)*

#### `Subsystems/Render/MaxFidelity_HybridRT_GI` — Max-Fidelity Hybrid RT Reflections & GI

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Render/MaxFidelity_HybridRT_GI`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `render`, `raytracing`, `restir-gi`, `radiance-cascades`, `gtao`, `max-fidelity`
- **Tradeoff Note:** Targets 60 fps on M4/M5 Max or offline/cinematic capture where visual accuracy beats frame-budget margin.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Render/MaxFidelity_HybridRT_GI`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Render/Graph/render_graph_config.json`: `initial_pass_capacity`: 64 -> **128**; `initial_resource_capacity`: 64 -> **128**; `enable_dead_pass_culling` = true *(pinned)*; `enable_heap_aliasing` = true *(pinned)*; `enable_memoryless_promotion` = true *(pinned)*
  - `Render/Lighting/radiance_cascades_config.json`: `probe_grid_x`: 128 -> **256**; `probe_grid_y`: 128 -> **256**; `cascade0_angular_dim`: 4 -> **6**; `num_cascades`: 5 -> **6**; `multi_bounce_gain`: 0.85 -> **0.9**; `enable_bilinear_fix` = true *(pinned)*; `enable_multi_bounce` = true *(pinned)*
  - `Render/Lighting/restir_gi_config.json`: `buffer_width`: 640 -> **1280**; `buffer_height`: 360 -> **720**; `initial_candidates`: 32 -> **64**; `temporal_m_clamp`: 20 -> **32**; `spatial_neighbors`: 4 -> **6**; `spatial_radius_px`: 16.0 -> **20.0**; `enable_visibility_pass` = true *(pinned)*; `enable_unbiased_mis` = true *(pinned)*
  - `Render/PBR/clustered_pbr_config.json`: `cluster_dim_x`: 16 -> **24**; `cluster_dim_y`: 9 -> **14**; `cluster_dim_z`: 24 -> **32**; `max_lights` = 1024 *(pinned)*; `max_lights_per_cluster` = 128 *(pinned)*; `voxel_gi_span_cm`: 4096.0 -> **6144.0**
  - `Render/TAA/checkerboard_taa_config.json`: `drs.target_frame_ms`: 13.5 -> **15.5**; `drs.min_scale`: 0.667 -> **1.0**; `drs.max_scale` = 1.0 *(pinned)*; `sharpness`: 0.25 -> **0.18**; `film_grain_strength`: 0.012 -> **0.0**
  - `Render/Visibility/gpu_visibility_config.json`: `max_instances`: 65536 -> **131072**; `max_objects`: 65536 -> **131072**; `max_dynamic_actors`: 4096 -> **8192**; `hiz_width`: 512 -> **1024**; `hiz_height`: 256 -> **512**; `enable_icb` = true *(pinned)*
  - `Render/Visuals/aaa_shading_models_config.json`: `enable_kulla_conty_ms` = true *(pinned)*; `enable_anisotropic_ggx` = true *(pinned)*; `enable_burley_sss` = true *(pinned)*; `enable_marschner_hair` = true *(pinned)*; `enable_belcour_thin_film` = true *(pinned)*; `enable_clearcoat` = true *(pinned)*; `enable_fabric_sheen` = true *(pinned)*; `sss_tap_radius`: 7 -> **11**; `hair_glint_weight`: 0.35 -> **0.45**
  - `Render/Visuals/gtao_and_temporal_visuals_config.json`: `half_res_gtao`: true -> **false**; `enable_multi_bounce` = true *(pinned)*; `enable_bent_normals` = true *(pinned)*; `enable_contact_micro_shadows` = true *(pinned)*; `enable_reactive_tsr` = true *(pinned)*; `enable_cloud_god_rays` = true *(pinned)*; `gtao_slices`: 2 -> **4**; `gtao_steps_per_side`: 3 -> **5**; `gtao_world_radius_cm`: 48.0 -> **64.0**; `contact_shadow_steps`: 4 -> **8**; `froxel_dim_x`: 128 -> **192**; `froxel_dim_y`: 72 -> **108**; `froxel_dim_z`: 64 -> **96**
  - `Render/Visuals/hybrid_reflections_config.json`: `half_res_mode`: true -> **false**; `enable_hardware_rt` = true *(pinned)*; `enable_water_film_optics` = true *(pinned)*; `enable_virtual_hit_reprojection` = true *(pinned)*; `enable_svgf_atrous` = true *(pinned)*; `max_ssr_steps`: 32 -> **64**; `atrous_iterations`: 2 -> **4**; `max_rt_materials`: 1024 -> **4096**; `roughness_cutoff`: 0.55 -> **0.72**; `max_ray_dist_cm`: 4500.0 -> **9000.0**

---

### 4.4 Lighting

**Layer 3 — Cinematography & Physical Atmosphere** — **4 presets** covering **8 engine config modules**.

Configures `LightStudio` gaffer rigs (key/fill/rim, bounce cards, negative fill, light linking), photometric IES profiles, volumetric gobo light shafts, Virtual Shadow Maps + PCSS + FOM hair shadows, Hillaire physical sky & ozone transmittance, Radiance Cascades, and dispersive spectral caustics.

> **Stacking Guidance:** Stack `Lighting/*` at Layer 3 after your `Render/*` base so lighting artistic choices override exposure, sky turbidity, and shadow softness without perturbing core visibility or render-graph settings.

| Preset (`Subsystems/Lighting/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `Architectural_IES_Gobos` | L3 | 4 | **CPU:** low; **GPU:** high (64-step volumetric gobos + 64 IES profiles + 256 VSM pages); **Mem:** medium (+gobo/IES texture arrays & physical VSM pages) | Built for cathedrals, interiors, and city streets with 64 IES profiles, 256px projected gobo masks, 64-step volumetric light-shaft raymarching, and dense 16x16 cached VSM shadow pages. |
| `ArcticBlueHour_PhysicalSky` | L3 | 4 | **CPU:** negligible; **GPU:** medium (48-step sky raymarch + 128px IBL + 512px caustics); **Mem:** low (+sky LUT & cubemap mip chain) | High-latitude twilight atmosphere with 2.2x Chappuis ozone absorption, ultra-clear 0.45 Mie turbidity, 384x216 sky-view LUT, 128px live IBL cubemap, and icy water caustics. |
| `Chiaroscuro_HighContrast` | L3 | 4 | **CPU:** negligible; **GPU:** medium (tight PCSS + visibility-verified ReSTIR GI); **Mem:** negligible | Painterly baroque high-contrast lighting with 94% negative-fill shadow carving, minimal ambient floor (0.35 nits), crisp small-source shadows, and warm atmospheric haze. |
| `Studio_KeyFillRim` | L3 | 4 | **CPU:** low; **GPU:** medium (high-sample PCSS + 512px FOM hair maps); **Mem:** low-medium (expanded VSM physical shadow pool) | Calibrated neutral 3-point look-development lighting studio with bounce cards, controlled negative fill, high-resolution PCSS shadows, and FOM hair self-shadowing. |

#### `Subsystems/Lighting/Architectural_IES_Gobos` — Architectural Photometric IES & Volumetric Gobos

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Lighting/Architectural_IES_Gobos`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `lighting`, `ies`, `gobos`, `architectural`, `volumetric`, `vsm`
- **Tradeoff Note:** Maximizes architectural fixture realism, stained-glass transmissive shadows, and crisp window-mullion gobos.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Lighting/Architectural_IES_Gobos`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Render/Lighting/area_ies_gobo_lights_config.json`: `max_lights`: 256 -> **512**; `max_polygon_vertices`: 2048 -> **4096**; `max_ies_profiles`: 16 -> **64**; `max_gobo_masks`: 16 -> **64**; `max_emitter_textures`: 8 -> **32**; `ies_lut_dim`: 64 -> **128**; `gobo_tex_dim`: 128 -> **256**; `volumetric_raymarch_steps`: 32 -> **64**; `enable_barn_doors` = true *(pinned)*; `enable_textured_emitters` = true *(pinned)*; `enable_volumetric_gobos` = true *(pinned)*
  - `Render/Lighting/light_studio_config.json`: `max_studio_lights`: 1024 -> **2048**; `default_exposure_ev100`: 12.0 -> **9.5**; `default_ambient_nits`: 1.5 -> **0.65**; `default_sky_portal_gain`: 1.0 -> **1.35**; `default_preset`: studio_3point_lookdev -> **candlelit_interior**; `enable_light_linking` = true *(pinned)*; `enable_gaffer_tools` = true *(pinned)*
  - `Render/Lighting/restir_gi_config.json`: `initial_candidates`: 32 -> **48**; `spatial_neighbors`: 4 -> **5**; `enable_visibility_pass` = true *(pinned)*; `enable_unbiased_mis` = true *(pinned)*
  - `Render/Lighting/soft_cached_shadows_config.json`: `vsm_virtual_pages_dim`: 32 -> **64**; `vsm_physical_pages_x`: 8 -> **16**; `vsm_physical_pages_y`: 8 -> **16**; `transmissive_map_dim`: 256 -> **512**; `max_casters`: 256 -> **512**; `enable_static_page_cache` = true *(pinned)*; `enable_colored_transmissive` = true *(pinned)*

#### `Subsystems/Lighting/ArcticBlueHour_PhysicalSky` — Arctic Blue-Hour Ozone Physical Sky

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Lighting/ArcticBlueHour_PhysicalSky`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `lighting`, `sky`, `atmosphere`, `blue-hour`, `arctic`, `ozone`, `ibl`
- **Tradeoff Note:** Produces authentic deep cobalt twilight gradients and crisp cool skylight reflection probes.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Lighting/ArcticBlueHour_PhysicalSky`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Render/Lighting/light_studio_config.json`: `default_exposure_ev100`: 12.0 -> **9.0**; `default_ambient_nits`: 1.5 -> **0.9**; `default_sky_portal_gain`: 1.0 -> **1.6**; `default_preset`: studio_3point_lookdev -> **blue_hour_ozone**
  - `Render/Lighting/physical_sky_atmosphere_config.json`: `transmittance_width`: 256 -> **512**; `transmittance_height`: 64 -> **128**; `multi_scatter_dim`: 32 -> **64**; `sky_view_width`: 192 -> **384**; `sky_view_height`: 108 -> **216**; `aerial_froxel_dim`: 32 -> **64**; `ibl_cube_dim`: 64 -> **128**; `ibl_mip_count`: 6 -> **7**; `sky_raymarch_steps`: 24 -> **48**; `multi_scatter_dirs`: 32 -> **64**; `aerial_max_distance_km`: 32.0 -> **64.0**; `default_ozone_multiplier`: 1.0 -> **2.2**; `default_mie_turbidity`: 1.0 -> **0.45**; `enable_multi_scattering` = true *(pinned)*; `enable_live_ibl` = true *(pinned)*
  - `Render/Lighting/spectral_caustics_config.json`: `optical_medium`: flint_glass -> **water**; `color_space`: linear_srgb -> **acescg**; `enable_fresnel_transmission` = true *(pinned)*; `enable_chromatic_dispersion` = true *(pinned)*
  - `Render/PostProcess/post_process_config.json`: `fog.base_density`: 0.015 -> **0.008**; `fog.height_falloff`: 0.08 -> **0.06**; `fog.anisotropy_g`: 0.55 -> **0.48**; `fog.albedo`: [0.85, 0.9, 0.96] -> **[0.62, 0.78, 0.98]**; `fog.sun_intensity`: 2.5 -> **1.8**; `fog.ambient_intensity`: 0.12 -> **0.16**

#### `Subsystems/Lighting/Chiaroscuro_HighContrast` — Caravaggio Chiaroscuro High-Contrast Lighting

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Lighting/Chiaroscuro_HighContrast`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `lighting`, `chiaroscuro`, `high-contrast`, `dramatic`, `noir`
- **Tradeoff Note:** Carves dramatic pools of light out of deep shadow without crushing facial key planes.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Lighting/Chiaroscuro_HighContrast`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Render/Lighting/light_studio_config.json`: `default_exposure_ev100`: 12.0 -> **8.5**; `default_ambient_nits`: 1.5 -> **0.35**; `default_bounce_card_reflectance`: 0.85 -> **0.42**; `default_negative_fill_absorption`: 0.78 -> **0.94**; `default_sky_portal_gain`: 1.0 -> **0.45**; `default_preset`: studio_3point_lookdev -> **caravaggio_chiaroscuro**; `enable_light_linking` = true *(pinned)*; `enable_gaffer_tools` = true *(pinned)*
  - `Render/Lighting/restir_gi_config.json`: `initial_candidates`: 32 -> **48**; `temporal_m_clamp`: 20 -> **24**; `spatial_neighbors` = 4 *(pinned)*; `normal_similarity_cos`: 0.9 -> **0.94**; `enable_visibility_pass` = true *(pinned)*
  - `Render/Lighting/soft_cached_shadows_config.json`: `pcss_blocker_samples`: 16 -> **24**; `pcss_pcf_samples`: 24 -> **32**; `pcss_light_size_uv`: 0.045 -> **0.022**; `pcss_depth_bias`: 0.0015 -> **0.001**; `enable_fom_hair_shadows` = true *(pinned)*
  - `Render/PostProcess/post_process_config.json`: `fog.base_density`: 0.015 -> **0.024**; `fog.height_falloff`: 0.08 -> **0.11**; `fog.anisotropy_g`: 0.55 -> **0.68**; `fog.albedo`: [0.85, 0.9, 0.96] -> **[0.78, 0.72, 0.64]**; `fog.sun_intensity`: 2.5 -> **3.4**; `fog.ambient_intensity`: 0.12 -> **0.04**; `composite.bloom_intensity`: 0.04 -> **0.06**; `composite.vignette_strength`: 0.0 -> **0.22**

#### `Subsystems/Lighting/Studio_KeyFillRim` — Studio 3-Point Key / Fill / Rim LookDev

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Lighting/Studio_KeyFillRim`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `lighting`, `studio`, `3-point`, `lookdev`, `pcss`, `fom`
- **Tradeoff Note:** Preserves accurate skin, hair, and material roughness readability under neutral EV100=11.0 studio key lighting.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Lighting/Studio_KeyFillRim`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Render/Lighting/area_ies_gobo_lights_config.json`: `ltc_lut_width` = 64 *(pinned)*; `ltc_lut_height`: 32 -> **64**; `enable_barn_doors` = true *(pinned)*; `enable_textured_emitters` = true *(pinned)*; `enable_volumetric_gobos`: true -> **false**
  - `Render/Lighting/light_studio_config.json`: `default_exposure_ev100`: 12.0 -> **11.0**; `default_ambient_nits`: 1.5 -> **1.2**; `default_bounce_card_reflectance`: 0.85 -> **0.88**; `default_negative_fill_absorption`: 0.78 -> **0.82**; `default_sky_portal_gain`: 1.0 -> **0.75**; `default_preset` = studio_3point_lookdev *(pinned)*; `enable_light_linking` = true *(pinned)*; `enable_gaffer_tools` = true *(pinned)*
  - `Render/Lighting/radiance_cascades_config.json`: `multi_bounce_gain`: 0.85 -> **0.82**; `enable_bilinear_fix` = true *(pinned)*; `enable_multi_bounce` = true *(pinned)*
  - `Render/Lighting/soft_cached_shadows_config.json`: `vsm_physical_pages_x`: 8 -> **12**; `vsm_physical_pages_y`: 8 -> **12**; `pcss_blocker_samples`: 16 -> **24**; `pcss_pcf_samples`: 24 -> **32**; `pcss_light_size_uv`: 0.045 -> **0.055**; `fom_map_dim`: 256 -> **512**; `fom_harmonics` = 4 *(pinned)*; `enable_colored_transmissive` = true *(pinned)*; `enable_fom_hair_shadows` = true *(pinned)*

---

### 4.5 Camera

**Layer 3 — Physical Cinema Lenses, Sensors & Film Emulation** — **5 presets** covering **3 engine config modules**.

Governs `PhysicalLens` sensor gates (`super35_3perf`, `full_frame_36x24`, `arri_alexa_65`), anamorphic squeeze/mumps, Seidel/Brown-Conrady distortion, chromatic aberration, iris bokeh, `OpticalFiltersAndFilm` photochemical stocks (`kodak_vision3_500t`, `kodak_vision3_250d`, `fuji_eterna_500t`, `kodak_double_x_5222`), halation, silver-halide grain, matte-box polarizers/split-diopters, and `CameraDirector` spring arms.

> **Stacking Guidance:** Camera presets are self-contained optical packages — stack any `Camera/*` preset directly over any Render/Lighting/Color stack for instant lens swaps.

| Preset (`Subsystems/Camera/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `Anamorphic40mm_T2_Cinema` | L3 | 3 | **CPU:** negligible; **GPU:** low-medium (16px oval DoF CoC + halation glare pyramid); **Mem:** negligible | Classic 2.0x anamorphic 40mm T/2.0 widescreen prime on Super35 3-perf gate with subtle barrel distortion, focus breathing, oval bokeh, and Kodak Vision3 500T film stock with warm halation. |
| `Natural50mm_Documentary` | L3 | 3 | **CPU:** negligible; **GPU:** low (restrained 10px CoC and minimal glare); **Mem:** negligible | Human-eye 50mm spherical full-frame prime on Kodak Vision3 250D daylight stock with realistic rolling-shutter cadence, restrained distortion, and organic handheld spring-arm follow. |
| `SplitDiopter_NoirThriller` | L3 | 3 | **CPU:** negligible; **GPU:** low-medium (split-diopter CoC shader + polarizer glare pass); **Mem:** negligible | Suspenseful dual-plane focus setup with +3.5D split-diopter matte-box optics, sharp seam transition, deep-focus f/4.0 32mm lens, polarized glare control, and high-contrast Vision3 500T print. |
| `Telephoto200mm_Portrait` | L3 | 3 | **CPU:** negligible; **GPU:** medium (24px max DoF CoC radius for shallow background melt); **Mem:** negligible | Compressed 200mm f/2.0 portrait lens on ARRI Alexa 65 large-format sensor with 11-blade rounded iris bokeh, creamy Fuji Eterna 500T skin roll-off, and generous 24px DoF CoC budget. |
| `Vintage_DoubleX_5222_Mono` | L3 | 3 | **CPU:** negligible; **GPU:** low-medium (grain + halation + CA); **Mem:** negligible | Authentic 1960s 35mm black-and-white cinema emulation using Kodak Double-X 5222 stock, vintage uncoated glass aberrations, strong silver-halide grain, halation, and mechanical gate weave. |

#### `Subsystems/Camera/Anamorphic40mm_T2_Cinema` — Anamorphic 40mm T/2.0 Cinema Prime

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Camera/Anamorphic40mm_T2_Cinema`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `camera`, `anamorphic`, `40mm`, `cinema`, `kodak-500t`, `bokeh`
- **Tradeoff Note:** Delivers 2.39:1 scope framing feel, subtle edge character, and tactile film highlight bloom.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Camera/Anamorphic40mm_T2_Cinema`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Camera/camera_director_config.json`: `follow_spring_arm.lens.focal_length_mm`: 35.0 -> **40.0**; `follow_spring_arm.lens.sensor_width_mm`: 36.0 -> **24.89**; `follow_spring_arm.lens.aperture_fstop`: 2.8 -> **2.0**; `cinema_optics.sensor_format`: full_frame_36x24 -> **super35_3perf**; `cinema_optics.default_film_stock`: neutral_linear -> **kodak_vision3_500t**; `cinema_optics.film_blend_weight`: 0.0 -> **0.9**; `cinema_optics.shutter_angle_deg` = 180.0 *(pinned)*; `cinema_optics.iso`: 800.0 -> **500.0**; `cinema_optics.optical_transmission`: 0.92 -> **0.88**; `cinema_optics.focus_breathing_strength`: 0.65 -> **0.78**; `cinema_optics.anamorphic_squeeze`: 1.0 -> **2.0**
  - `Camera/optical_filters_and_film_config.json`: `film_stock.default_stock` = kodak_vision3_500t *(pinned)*; `film_stock.blend_weight`: 1.0 -> **0.9**; `film_stock.enable_halation` = true *(pinned)*; `film_stock.halation_strength`: 1.0 -> **1.15**; `film_stock.halation_threshold`: 1.15 -> **1.1**; `film_stock.enable_grain` = true *(pinned)*; `film_stock.grain_strength`: 1.0 -> **0.65**; `film_stock.grain_scale` = 1.0 *(pinned)*; `film_stock.print_contrast_scale`: 1.0 -> **1.08**; `film_stock.saturation_scale`: 1.0 -> **1.04**; `gpu_budget.dof_max_coc_px`: 12.0 -> **16.0**; `gpu_budget.glare_pyramid_divisor` = 4 *(pinned)*
  - `Camera/physical_lens_config.json`: `sensor.format`: full_frame_36x24 -> **super35_3perf**; `sensor.width_mm`: 36.0 -> **24.89**; `sensor.height_mm`: 24.0 -> **13.86**; `sensor.base_iso`: 800.0 -> **500.0**; `sensor.dynamic_range_stops`: 15.5 -> **16.0**; `sensor.shutter_readout_mode` = global *(pinned)*; `optics.focal_length_mm`: 35.0 -> **40.0**; `optics.focus_distance_m`: 3.5 -> **3.2**; `optics.focus_breathing_strength`: 0.65 -> **0.78**; `optics.aperture_fstop` = 2.0 *(pinned)*; `optics.optical_transmission`: 0.92 -> **0.88**; `optics.iris_blade_count` = 9 *(pinned)*; `optics.iris_blade_curvature`: 0.25 -> **0.3**; `optics.anamorphic_squeeze`: 1.0 -> **2.0**; `optics.anamorphic_mumps`: 0.0 -> **0.14**; `optics.distortion_k1`: 0.0 -> **-0.045**; `optics.distortion_k2`: 0.0 -> **0.012**; `optics.lateral_ca_strength`: 0.25 -> **0.38**; `optics.longitudinal_ca_strength`: 0.15 -> **0.28**; `optics.natural_vignette_strength`: 0.65 -> **0.75**; `optics.mechanical_vignette_strength`: 0.25 -> **0.35**; `optics.shutter_angle_deg` = 180.0 *(pinned)*; `optics.iso`: 800.0 -> **500.0**

#### `Subsystems/Camera/Natural50mm_Documentary` — Natural 50mm f/2.8 Documentary Rig

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Camera/Natural50mm_Documentary`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `camera`, `50mm`, `documentary`, `natural`, `kodak-250d`, `full-frame`
- **Tradeoff Note:** Neutral perspective without wide-angle distortion or heavy cinema stylization; great for grounded movement studies.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Camera/Natural50mm_Documentary`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Camera/camera_director_config.json`: `follow_spring_arm.desired_arm_length_cm`: 320.0 -> **340.0**; `follow_spring_arm.follow_omega`: 14.0 -> **11.0**; `follow_spring_arm.lens.focal_length_mm`: 35.0 -> **50.0**; `follow_spring_arm.lens.sensor_width_mm` = 36.0 *(pinned)*; `follow_spring_arm.lens.aperture_fstop` = 2.8 *(pinned)*; `cinema_optics.sensor_format` = full_frame_36x24 *(pinned)*; `cinema_optics.default_film_stock`: neutral_linear -> **kodak_vision3_250d**; `cinema_optics.film_blend_weight`: 0.0 -> **0.65**; `cinema_optics.shutter_angle_deg`: 180.0 -> **172.8**; `cinema_optics.iso`: 800.0 -> **250.0**; `cinema_optics.optical_transmission`: 0.92 -> **0.95**; `cinema_optics.focus_breathing_strength`: 0.65 -> **0.35**; `cinema_optics.anamorphic_squeeze` = 1.0 *(pinned)*
  - `Camera/optical_filters_and_film_config.json`: `film_stock.default_stock`: kodak_vision3_500t -> **kodak_vision3_250d**; `film_stock.blend_weight`: 1.0 -> **0.65**; `film_stock.enable_halation` = true *(pinned)*; `film_stock.halation_strength`: 1.0 -> **0.45**; `film_stock.enable_grain` = true *(pinned)*; `film_stock.grain_strength`: 1.0 -> **0.4**; `film_stock.print_contrast_scale` = 1.0 *(pinned)*; `film_stock.saturation_scale` = 1.0 *(pinned)*; `gpu_budget.dof_max_coc_px`: 12.0 -> **10.0**
  - `Camera/physical_lens_config.json`: `sensor.format` = full_frame_36x24 *(pinned)*; `sensor.width_mm` = 36.0 *(pinned)*; `sensor.height_mm` = 24.0 *(pinned)*; `sensor.base_iso`: 800.0 -> **250.0**; `sensor.readout_time_ms`: 8.0 -> **11.5**; `sensor.shutter_readout_mode`: global -> **rolling**; `optics.focal_length_mm`: 35.0 -> **50.0**; `optics.focus_distance_m` = 3.5 *(pinned)*; `optics.focus_breathing_strength`: 0.65 -> **0.35**; `optics.aperture_fstop`: 2.0 -> **2.8**; `optics.optical_transmission`: 0.92 -> **0.95**; `optics.iris_blade_count` = 9 *(pinned)*; `optics.anamorphic_squeeze` = 1.0 *(pinned)*; `optics.distortion_k1`: 0.0 -> **-0.008**; `optics.lateral_ca_strength`: 0.25 -> **0.14**; `optics.longitudinal_ca_strength`: 0.15 -> **0.1**; `optics.natural_vignette_strength`: 0.65 -> **0.48**; `optics.mechanical_vignette_strength`: 0.25 -> **0.12**; `optics.shutter_angle_deg`: 180.0 -> **172.8**; `optics.iso`: 800.0 -> **250.0**; `autofocus.natural_omega`: 14.0 -> **11.0**; `autofocus.damping_ratio`: 1.0 -> **0.95**; `autofocus.contrast_hunt_amp`: 0.015 -> **0.02**

#### `Subsystems/Camera/SplitDiopter_NoirThriller` — Split-Diopter Noir Thriller Rig

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Camera/SplitDiopter_NoirThriller`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `camera`, `split-diopter`, `noir`, `thriller`, `dual-focus`
- **Tradeoff Note:** Keeps an extreme foreground prop or face simultaneously sharp alongside a distant threat across the room.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Camera/SplitDiopter_NoirThriller`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Camera/camera_director_config.json`: `follow_spring_arm.lens.focal_length_mm`: 35.0 -> **32.0**; `follow_spring_arm.lens.aperture_fstop`: 2.8 -> **4.0**; `follow_spring_arm.lens.focus_distance_cm`: 320.0 -> **650.0**; `cinema_optics.default_film_stock`: neutral_linear -> **kodak_vision3_500t**; `cinema_optics.film_blend_weight`: 0.0 -> **0.95**
  - `Camera/optical_filters_and_film_config.json`: `film_stock.default_stock` = kodak_vision3_500t *(pinned)*; `film_stock.blend_weight`: 1.0 -> **0.95**; `film_stock.enable_halation` = true *(pinned)*; `film_stock.halation_strength`: 1.0 -> **1.35**; `film_stock.enable_grain` = true *(pinned)*; `film_stock.grain_strength`: 1.0 -> **0.9**; `film_stock.print_contrast_scale`: 1.0 -> **1.22**; `film_stock.saturation_scale`: 1.0 -> **0.82**; `matte_box_defaults.polarizer_efficiency`: 0.94 -> **0.96**; `matte_box_defaults.polarizer_glare_strength`: 0.9 -> **0.95**; `matte_box_defaults.split_diopter_power`: 2.0 -> **3.5**; `matte_box_defaults.split_diopter_seam_softness`: 0.06 -> **0.035**; `gpu_budget.dof_max_coc_px`: 12.0 -> **14.0**
  - `Camera/physical_lens_config.json`: `optics.focal_length_mm`: 35.0 -> **32.0**; `optics.focus_distance_m`: 3.5 -> **6.5**; `optics.aperture_fstop`: 2.0 -> **4.0**; `optics.iris_blade_count` = 9 *(pinned)*; `optics.natural_vignette_strength`: 0.65 -> **0.85**; `optics.mechanical_vignette_strength`: 0.25 -> **0.38**; `optics.shutter_angle_deg` = 180.0 *(pinned)*

#### `Subsystems/Camera/Telephoto200mm_Portrait` — Telephoto 200mm f/2.0 Large-Format Portrait

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Camera/Telephoto200mm_Portrait`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `camera`, `telephoto`, `200mm`, `portrait`, `alexa-65`, `fuji-eterna`
- **Tradeoff Note:** Ideal for character facial close-ups, hair/cloth inspection, and dramatic compressed framing.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Camera/Telephoto200mm_Portrait`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Camera/camera_director_config.json`: `aim_over_shoulder.lens.focal_length_mm`: 65.0 -> **200.0**; `aim_over_shoulder.lens.sensor_width_mm`: 36.0 -> **54.12**; `aim_over_shoulder.lens.aperture_fstop` = 2.0 *(pinned)*; `aim_over_shoulder.lens.focus_distance_cm`: 600.0 -> **420.0**; `trauma_shake.max_pitch_rad`: 0.045 -> **0.015**; `trauma_shake.max_yaw_rad`: 0.04 -> **0.012**; `trauma_shake.max_roll_rad`: 0.055 -> **0.015**; `trauma_shake.max_translate_cm`: 6.5 -> **2.0**; `cinema_optics.sensor_format`: full_frame_36x24 -> **arri_alexa_65**; `cinema_optics.default_film_stock`: neutral_linear -> **fuji_eterna_500t**; `cinema_optics.film_blend_weight`: 0.0 -> **0.85**; `cinema_optics.optical_transmission`: 0.92 -> **0.94**; `cinema_optics.focus_breathing_strength`: 0.65 -> **0.25**
  - `Camera/optical_filters_and_film_config.json`: `film_stock.default_stock`: kodak_vision3_500t -> **fuji_eterna_500t**; `film_stock.blend_weight`: 1.0 -> **0.85**; `film_stock.enable_halation` = true *(pinned)*; `film_stock.halation_strength`: 1.0 -> **0.55**; `film_stock.enable_grain` = true *(pinned)*; `film_stock.grain_strength`: 1.0 -> **0.35**; `film_stock.print_contrast_scale`: 1.0 -> **0.94**; `film_stock.saturation_scale`: 1.0 -> **0.96**; `gpu_budget.dof_max_coc_px`: 12.0 -> **24.0**; `gpu_budget.glare_pyramid_divisor`: 4 -> **2**
  - `Camera/physical_lens_config.json`: `sensor.format`: full_frame_36x24 -> **arri_alexa_65**; `sensor.width_mm`: 36.0 -> **54.12**; `sensor.height_mm`: 24.0 -> **25.58**; `sensor.base_iso` = 800.0 *(pinned)*; `sensor.dynamic_range_stops`: 15.5 -> **16.5**; `sensor.shutter_readout_mode` = global *(pinned)*; `optics.focal_length_mm`: 35.0 -> **200.0**; `optics.focus_distance_m`: 3.5 -> **4.2**; `optics.focus_breathing_strength`: 0.65 -> **0.25**; `optics.aperture_fstop` = 2.0 *(pinned)*; `optics.optical_transmission`: 0.92 -> **0.94**; `optics.iris_blade_count`: 9 -> **11**; `optics.iris_blade_curvature`: 0.25 -> **0.45**; `optics.anamorphic_squeeze` = 1.0 *(pinned)*; `optics.distortion_k1`: 0.0 -> **0.004**; `optics.abbe_number_vd`: 64.17 -> **81.6**; `optics.lateral_ca_strength`: 0.25 -> **0.08**; `optics.longitudinal_ca_strength`: 0.15 -> **0.12**; `optics.natural_vignette_strength`: 0.65 -> **0.35**; `optics.mechanical_vignette_strength`: 0.25 -> **0.1**; `autofocus.max_speed_diopters_per_sec`: 4.5 -> **3.0**; `autofocus.natural_omega`: 14.0 -> **9.0**; `autofocus.damping_ratio`: 1.0 -> **1.05**; `autofocus.contrast_hunt_amp`: 0.015 -> **0.005**

#### `Subsystems/Camera/Vintage_DoubleX_5222_Mono` — Vintage Eastman Double-X 5222 Monochrome

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Camera/Vintage_DoubleX_5222_Mono`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `camera`, `monochrome`, `black-and-white`, `double-x-5222`, `vintage`, `film-grain`
- **Tradeoff Note:** Zeroes chroma saturation and boosts print contrast for stark silver-gelatin tonal separation.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Camera/Vintage_DoubleX_5222_Mono`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Camera/camera_director_config.json`: `cinema_optics.sensor_format`: full_frame_36x24 -> **super35_3perf**; `cinema_optics.default_film_stock`: neutral_linear -> **kodak_double_x_5222**; `cinema_optics.film_blend_weight`: 0.0 -> **1.0**; `cinema_optics.shutter_angle_deg` = 180.0 *(pinned)*; `cinema_optics.iso`: 800.0 -> **250.0**; `cinema_optics.optical_transmission`: 0.92 -> **0.84**
  - `Camera/optical_filters_and_film_config.json`: `film_stock.default_stock`: kodak_vision3_500t -> **kodak_double_x_5222**; `film_stock.blend_weight` = 1.0 *(pinned)*; `film_stock.enable_halation` = true *(pinned)*; `film_stock.halation_strength`: 1.0 -> **1.65**; `film_stock.halation_threshold`: 1.15 -> **0.95**; `film_stock.enable_grain` = true *(pinned)*; `film_stock.grain_strength`: 1.0 -> **1.65**; `film_stock.grain_scale`: 1.0 -> **1.35**; `film_stock.gate_weave_strength`: 0.0 -> **0.35**; `film_stock.print_contrast_scale`: 1.0 -> **1.28**; `film_stock.saturation_scale`: 1.0 -> **0.0**
  - `Camera/physical_lens_config.json`: `sensor.format`: full_frame_36x24 -> **super35_3perf**; `sensor.width_mm`: 36.0 -> **24.89**; `sensor.height_mm`: 24.0 -> **13.86**; `sensor.base_iso`: 800.0 -> **250.0**; `sensor.dynamic_range_stops`: 15.5 -> **12.5**; `optics.focal_length_mm` = 35.0 *(pinned)*; `optics.aperture_fstop`: 2.0 -> **2.4**; `optics.optical_transmission`: 0.92 -> **0.84**; `optics.iris_blade_count`: 9 -> **7**; `optics.iris_blade_curvature`: 0.25 -> **0.12**; `optics.distortion_k1`: 0.0 -> **-0.032**; `optics.abbe_number_vd`: 64.17 -> **48.0**; `optics.lateral_ca_strength`: 0.25 -> **0.65**; `optics.longitudinal_ca_strength`: 0.15 -> **0.45**; `optics.natural_vignette_strength`: 0.65 -> **0.95**; `optics.mechanical_vignette_strength`: 0.25 -> **0.45**; `optics.shutter_angle_deg` = 180.0 *(pinned)*; `optics.frame_rate_fps`: 60.0 -> **24.0**; `optics.iso`: 800.0 -> **250.0**

---

### 4.6 Color

**Layer 3 — Color Management, EDR Mastering & Spectral Uplift** — **4 presets** covering **3 engine config modules**.

Configures scene-referred working spaces (`acescg_ap1`, `aces2065_1_ap0`), CAT16/Bradford chromatic adaptation, ACES Reference Gamut Compression, display targets (`apple_xdr_edr`, `dci_p3_theater`, `rec709_bt1886`, `srgb_iec`), tone mappers (`aces_2_0`, `agx`, `khronos_pbr_neutral`), and multi-bounce spectral uplift quadrature.

> **Stacking Guidance:** Pair `AppleXDR_1600Nit_EDR` on XDR MacBooks/Studio Displays, `Rec709_AgX_Broadcast` for SDR/Blender AgX parity, `ACES2_CinemaMastering` for theatrical finishing, and `NeutralLookDev_Linear` for asset calibration.

| Preset (`Subsystems/Color/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `ACES2_CinemaMastering` | L3 | 3 | **CPU:** medium during spectral seed LUT build (32^3 seed LUT); **GPU:** low-medium (6-bounce spectral polish + 512px video scopes); **Mem:** low (+32^3 spectral seed LUT) | Theatrical grading & HDR10/DCI-P3 mastering pipeline with ACES 2065-1 AP0 archival working space, DCI-P3 2.6 theater gamma, high-precision 64-bin 6-bounce spectral integration, and 512px scopes. |
| `AppleXDR_1600Nit_EDR` | L3 | 3 | **CPU:** low (all-core 64-bin spectral LUT build once at startup); **GPU:** low (single-pass ACES 2.0 + EDR encode); **Mem:** negligible | Wide-gamut ACEScg AP1 working pipeline targeting Apple Liquid Retina / Pro Display XDR 1600-nit EDR output with ACES 2.0 tone mapping, CAT16 adaptation, ACES RGC, and 64-bin spectral rendering. |
| `NeutralLookDev_Linear` | L3 | 3 | **CPU:** negligible; **GPU:** very low; **Mem:** negligible | Uncolored asset-verification color pipeline using Khronos PBR Neutral tone mapping on sRGB IEC with 3D LUTs and pre-grade RGC bypassed so albedo and roughness errors show immediately. |
| `Rec709_AgX_Broadcast` | L3 | 3 | **CPU:** negligible; **GPU:** very low; **Mem:** negligible | SDR Rec.709 BT.1886 (gamma 2.4) broadcast and web delivery pipeline using AgX highlight desaturation for smooth, Blender-consistent highlight roll-off without neon hue skews. |

#### `Subsystems/Color/ACES2_CinemaMastering` — ACES 2.0 DCI-P3 Cinema Mastering

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Color/ACES2_CinemaMastering`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `color`, `aces-2`, `dci-p3`, `cinema`, `mastering`, `spectral`
- **Tradeoff Note:** Targets calibrated DCI-P3 theatrical projectors and HDR10 PQ reference mastering workflows.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Color/ACES2_CinemaMastering`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Color/color_management_config.json`: `default_working_space`: acescg_ap1 -> **aces2065_1_ap0**; `default_adaptation_method` = cat16 *(pinned)*; `enable_aces_rgc` = true *(pinned)*
  - `Color/hdr_display_and_grading_config.json`: `default_display_target`: apple_xdr_edr -> **dci_p3_theater**; `default_tonemapper` = aces_2_0 *(pinned)*; `hdr10_mastering_peak_nits` = 1000.0 *(pinned)*; `dci_p3_gamma` = 2.6 *(pinned)*; `enable_aces_rgc_pre_grade` = true *(pinned)*; `enable_3d_lut` = true *(pinned)*; `scope_width`: 256 -> **512**; `scope_height`: 256 -> **512**; `cie_scope_resolution`: 256 -> **512**
  - `Color/spectral_engine_config.json`: `default_illuminant` = cie_d65 *(pinned)*; `default_uplift_space`: rec709_srgb -> **dci_p3_d63**; `quadrature_bins`: 32 -> **64**; `seed_lut_dim`: 16 -> **32**; `gauss_newton_max_iters`: 16 -> **24**; `gpu_polish_iters`: 10 -> **16**; `default_multi_bounce_count`: 4 -> **6**; `enable_fluorescence` = true *(pinned)*

#### `Subsystems/Color/AppleXDR_1600Nit_EDR` — Apple Pro Display XDR 1600-Nit EDR

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Color/AppleXDR_1600Nit_EDR`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `color`, `hdr`, `edr`, `apple-xdr`, `1600-nit`, `aces-2`
- **Tradeoff Note:** Preserves specular highlights up to 1600 nits on macOS XDR displays while holding 100-nit SDR diffuse white.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Color/AppleXDR_1600Nit_EDR`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Color/color_management_config.json`: `default_working_space` = acescg_ap1 *(pinned)*; `default_adaptation_method` = cat16 *(pinned)*; `enable_aces_rgc` = true *(pinned)*; `jzazbz_reference_peak_nits` = 10000.0 *(pinned)*
  - `Color/hdr_display_and_grading_config.json`: `default_display_target` = apple_xdr_edr *(pinned)*; `default_tonemapper` = aces_2_0 *(pinned)*; `sdr_reference_white_nits` = 100.0 *(pinned)*; `xdr_peak_nits` = 1600.0 *(pinned)*; `enable_aces_rgc_pre_grade` = true *(pinned)*; `enable_3d_lut` = true *(pinned)*; `enable_false_color_overlay` = false *(pinned)*
  - `Color/spectral_engine_config.json`: `default_illuminant` = cie_d65 *(pinned)*; `default_uplift_space`: rec709_srgb -> **display_p3_d65**; `quadrature_bins`: 32 -> **64**; `gpu_polish_iters`: 10 -> **12**; `default_multi_bounce_count` = 4 *(pinned)*; `enable_fluorescence` = true *(pinned)*

#### `Subsystems/Color/NeutralLookDev_Linear` — Neutral LookDev Khronos PBR-Neutral

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Color/NeutralLookDev_Linear`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `color`, `lookdev`, `neutral`, `khronos-pbr-neutral`, `calibration`
- **Tradeoff Note:** Ideal for texture artists verifying physical albedo calibration and skin/fabric hue accuracy.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Color/NeutralLookDev_Linear`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Color/color_management_config.json`: `default_working_space` = acescg_ap1 *(pinned)*; `default_adaptation_method`: cat16 -> **bradford**; `enable_aces_rgc`: true -> **false**
  - `Color/hdr_display_and_grading_config.json`: `default_display_target`: apple_xdr_edr -> **srgb_iec**; `default_tonemapper`: aces_2_0 -> **khronos_pbr_neutral**; `exposure_ev` = 0.0 *(pinned)*; `cdl_saturation` = 1.0 *(pinned)*; `enable_aces_rgc_pre_grade`: true -> **false**; `enable_3d_lut`: true -> **false**; `enable_false_color_overlay` = false *(pinned)*; `scope_width`: 256 -> **512**; `scope_height`: 256 -> **512**; `cie_scope_resolution`: 256 -> **512**
  - `Color/spectral_engine_config.json`: `default_illuminant` = cie_d65 *(pinned)*; `default_uplift_space` = rec709_srgb *(pinned)*; `enable_fluorescence`: true -> **false**

#### `Subsystems/Color/Rec709_AgX_Broadcast` — Rec.709 BT.1886 AgX Broadcast SDR

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Color/Rec709_AgX_Broadcast`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `color`, `rec709`, `agx`, `sdr`, `broadcast`, `bt1886`
- **Tradeoff Note:** Matches standard sRGB/Rec.709 monitors and Blender AgX look-development review plates.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Color/Rec709_AgX_Broadcast`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Color/color_management_config.json`: `default_working_space` = acescg_ap1 *(pinned)*; `default_adaptation_method` = cat16 *(pinned)*; `enable_aces_rgc` = true *(pinned)*
  - `Color/hdr_display_and_grading_config.json`: `default_display_target`: apple_xdr_edr -> **rec709_bt1886**; `default_tonemapper`: aces_2_0 -> **agx**; `sdr_reference_white_nits` = 100.0 *(pinned)*; `bt1886_gamma` = 2.4 *(pinned)*; `bt1886_black_level_nits` = 0.05 *(pinned)*; `enable_aces_rgc_pre_grade` = true *(pinned)*; `enable_false_color_overlay` = false *(pinned)*
  - `Color/spectral_engine_config.json`: `default_illuminant` = cie_d65 *(pinned)*; `default_uplift_space` = rec709_srgb *(pinned)*; `quadrature_bins` = 32 *(pinned)*

---

### 4.7 Materials

**Layer 3 & 5 — Substrate Physics, Weathering & Thermomechanics** — **5 presets** covering **7 engine config modules**.

Drives physically coupled `SubstrateMaterial` bindless tables, `MaterialTraits` capillary/frost synthesis, `WeatheringField` rain/moss/salt/UV/char rates, `StratifiedInterior` moisture roughness, `ThermomechanicalPhase` blackbody incandescence & black-ice friction, `ProceduralMicrostructure` glint LODs, and `InverseBrdfFitter` calibration.

> **Stacking Guidance:** Keep `StormWet_Capillary` conditional on rainy environments or named wet fixtures; dry default scenes remain clean until a wet preset or weather event activates.

| Preset (`Subsystems/Materials/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `AgedRuins_HeavyWeathering` | L3 | 3 | **CPU:** negligible; **GPU:** low; **Mem:** negligible | Accelerates multi-decade patina accumulation: thick 18 mm shade moss, aggressive maritime salt-spray oxidation (450 um), deep UV sun bleaching, heavy wear scrub, and ragged stratified boundary noise. |
| `ForgeHeat_TemperedSteel` | L3 | 4 | **CPU:** negligible; **GPU:** low (thin-film oxide interference + blackbody emission); **Mem:** negligible | High-temperature smithy and wildfire thermomechanical regime with boosted Planck blackbody incandescence, rapid iridescent steel oxide tempering, fast timber charring, and dense soot deposition. |
| `StormWet_Capillary` | L3 | 4 | **CPU:** negligible; **GPU:** low (same substrate shader path, active capillary film terms); **Mem:** negligible | Saturates porous masonry, wood, and textiles under a 42 mm/hr cloudburst (96% RH, 8 C) with deep Washburn darkening, glossy water-film roughness floors, strong runoff streaking, and wet acoustic muting. |
| `SubZero_BlackIce_265K` | L3 | 5 | **CPU:** negligible; **GPU:** low (enhanced micro-facet crystal glint gain); **Mem:** negligible | Freezing -8 C (265.15 K) winter regime with snowfall accumulation, ultra-slick 0.05 black-ice friction and 0.035 specular roughness, stiff frozen textiles, and sparkling ice-crystal micro-glints. |
| `Unbounded_4096_MegaLibrary` | L5 | 7 | **CPU:** medium during inverse BRDF fitting (120 iters, 128 parallel chunks); **GPU:** low (bindless O(1) indexing); **Mem:** high (262K bindless + weathering + thermo surface arrays) | Expands material registries, bindless GPU tables (262K records), microstructure/stratified/thermo pools, and inverse BRDF fitting accuracy (120 iters, 0.0005 RMSE) for studio-scale open worlds. |

#### `Subsystems/Materials/AgedRuins_HeavyWeathering` — Aged Coastal Ruins Heavy Weathering

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Materials/AgedRuins_HeavyWeathering`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `materials`, `weathering`, `ruins`, `moss`, `rust`, `patina`
- **Tradeoff Note:** Transforms clean architectural assets into weathered coastal stonework and oxidized ironwork.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Materials/AgedRuins_HeavyWeathering`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Materials/Frontier/procedural_microstructure_config.json`: `global_lod_scale`: 1.0 -> **1.25**; `slope_variance_cap`: 0.42 -> **0.58**
  - `Materials/Frontier/stratified_interior_config.json`: `default_boundary_noise_amp_mm`: 0.35 -> **0.95**; `default_boundary_noise_freq_inv_mm`: 0.08 -> **0.16**
  - `Materials/weathering_field_config.json`: `environment_defaults.rain_intensity_mm_hr`: 4.5 -> **8.5**; `environment_defaults.relative_humidity_01`: 0.72 -> **0.86**; `environment_defaults.salinity_g_kg`: 0.5 -> **8.5**; `environment_defaults.wind_speed_mps`: 4.0 -> **9.5**; `environment_defaults.storm_duration_s`: 1800.0 -> **28800.0**; `rates.runoff_streak_contrast`: 0.35 -> **0.58**; `rates.moss_growth_tau_hours`: 180.0 -> **48.0**; `rates.moss_max_thickness_mm`: 6.5 -> **18.0**; `rates.moss_sun_inhibition`: 0.88 -> **0.72**; `rates.uv_bleach_tau_hours`: 1200.0 -> **360.0**; `rates.uv_max_bleach_01`: 0.65 -> **0.82**; `rates.oxidation_tau_hours`: 240.0 -> **72.0**; `rates.oxidation_max_thickness_um`: 140.0 -> **450.0**; `rates.maritime_salinity_boost`: 2.4 -> **4.2**; `rates.wear_polish_roughness_reduction`: 0.45 -> **0.62**; `rates.wear_deposit_scrub_strength`: 0.92 -> **0.96**; `rates.scratch_patina_carve_gain`: 1.0 -> **1.85**

#### `Subsystems/Materials/ForgeHeat_TemperedSteel` — Forge Heat, Tempered Steel & Pyrolysis

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Materials/ForgeHeat_TemperedSteel`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `materials`, `forge`, `incandescence`, `tempered-steel`, `pyrolysis`, `fire`
- **Tradeoff Note:** Showcases physical steel temper colors (straw -> purple -> blue) and glowing heated blade edges.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Materials/ForgeHeat_TemperedSteel`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Materials/Frontier/inverse_brdf_fitter_config.json`: `enable_thin_film_search` = true *(pinned)*; `thin_film_accept_ratio`: 0.88 -> **0.92**
  - `Materials/Frontier/procedural_microstructure_config.json`: `glint_gain_scale`: 1.0 -> **1.45**
  - `Materials/Frontier/thermomechanical_phase_config.json`: `global_dt_scale`: 1.0 -> **1.5**; `blackbody_radiance_scale`: 1.0 -> **2.2**; `incandescence_min_k`: 750.0 -> **680.0**; `steel_oxide_pre_exp_nm2_s`: 1.2e+10 -> **2.4e+10**; `steel_critical_quench_rate_k_per_s`: 25.0 -> **35.0**; `timber_ignition_temp_k`: 573.15 -> **540.0**; `timber_pyrolysis_rate_per_s`: 0.14 -> **0.28**
  - `Materials/weathering_field_config.json`: `environment_defaults.rain_intensity_mm_hr`: 4.5 -> **0.0**; `environment_defaults.ambient_temp_k`: 286.15 -> **318.15**; `environment_defaults.relative_humidity_01`: 0.72 -> **0.22**; `rates.char_onset_temp_k`: 510.0 -> **470.0**; `rates.char_full_temp_k`: 760.0 -> **700.0**; `rates.soot_max_thickness_mm`: 3.0 -> **6.5**

#### `Subsystems/Materials/StormWet_Capillary` — Storm-Wet Capillary Imbibition Regime

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Materials/StormWet_Capillary`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `materials`, `wet`, `storm`, `capillary`, `washburn`, `rain`
- **Tradeoff Note:** Keep conditional on rainy scenes or explicit wet test fixtures; drives coherent visual, friction, and acoustic wetting.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Materials/StormWet_Capillary`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Materials/Frontier/stratified_interior_config.json`: `rain_half_saturation`: 0.08 -> **0.045**; `wet_roughness_floor`: 0.06 -> **0.035**; `wet_roughness_scale`: 0.45 -> **0.32**; `moisture_impedance_gain`: 0.12 -> **0.24**
  - `Materials/material_traits_config.json`: `synthesis.washburn_skin_depth_m`: 0.012 -> **0.018**; `synthesis.acoustic_wet_mute_scale`: 0.55 -> **0.72**
  - `Materials/substrate_material_config.json`: `physics.washburn_skin_depth_m`: 0.012 -> **0.018**; `physics.porous_darken_power`: 1.35 -> **1.65**; `physics.hydroplane_film_scale_mm`: 0.45 -> **0.85**
  - `Materials/weathering_field_config.json`: `environment_defaults.rain_intensity_mm_hr`: 4.5 -> **42.0**; `environment_defaults.ambient_temp_k`: 286.15 -> **281.15**; `environment_defaults.relative_humidity_01`: 0.72 -> **0.96**; `environment_defaults.salinity_g_kg`: 0.5 -> **1.2**; `environment_defaults.wind_speed_mps`: 4.0 -> **16.0**; `environment_defaults.storm_duration_s`: 1800.0 -> **5400.0**; `rates.runoff_film_gain_mm`: 0.85 -> **1.85**; `rates.runoff_streak_contrast`: 0.35 -> **0.62**

#### `Subsystems/Materials/SubZero_BlackIce_265K` — Sub-Zero 265 K Black Ice & Rime Frost

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Materials/SubZero_BlackIce_265K`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `materials`, `ice`, `black-ice`, `winter`, `subzero`, `frost`
- **Tradeoff Note:** Couples directly with footing friction and cloth stiffness so icy cobbles look and behave treacherously slick.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Materials/SubZero_BlackIce_265K`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Materials/Frontier/procedural_microstructure_config.json`: `glint_gain_scale`: 1.0 -> **1.85**; `close_footprint_mm`: 0.3 -> **0.2**
  - `Materials/Frontier/thermomechanical_phase_config.json`: `black_ice_friction`: 0.08 -> **0.05**; `black_ice_roughness`: 0.05 -> **0.035**; `ref_liquid_film_mm`: 0.5 -> **0.35**
  - `Materials/material_traits_config.json`: `synthesis.frost_freeze_ramp_upper_k`: 0.6 -> **0.35**; `synthesis.frost_freeze_ramp_lower_k`: 1.8 -> **1.1**; `synthesis.frost_rime_friction`: 0.34 -> **0.24**; `synthesis.frost_glaze_friction`: 0.085 -> **0.055**; `synthesis.frost_stiffness_boost_scale`: 4.5 -> **6.5**
  - `Materials/substrate_material_config.json`: `physics.freeze_ramp_upper_k`: 0.5 -> **0.35**; `physics.freeze_ramp_lower_k`: 1.5 -> **1.1**; `physics.frost_glaze_friction`: 0.075 -> **0.05**; `physics.frost_rime_friction`: 0.28 -> **0.22**; `physics.frost_crust_toughness_j_m2`: 1.8 -> **3.4**; `physics.glint_max_weight`: 0.32 -> **0.35**
  - `Materials/weathering_field_config.json`: `environment_defaults.rain_intensity_mm_hr`: 4.5 -> **0.0**; `environment_defaults.ambient_temp_k`: 286.15 -> **265.15**; `environment_defaults.relative_humidity_01`: 0.72 -> **0.84**; `environment_defaults.snowfall_rate_mm_hr`: 0.0 -> **14.0**; `environment_defaults.wind_speed_mps`: 4.0 -> **11.0**

#### `Subsystems/Materials/Unbounded_4096_MegaLibrary` — Unbounded 4,096-Material Mega-Library & High-Precision BRDF Fitter

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Materials/Unbounded_4096_MegaLibrary`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `materials`, `unbounded`, `bindless`, `mega-library`, `inverse-brdf`
- **Tradeoff Note:** Zero arbitrary small material caps; ideal for huge open-world biomes and measured-BRDF authoring pipelines.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Materials/Unbounded_4096_MegaLibrary`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Materials/Frontier/inverse_brdf_fitter_config.json`: `max_iterations`: 40 -> **120**; `coarse_start_iterations`: 12 -> **24**; `target_rmse`: 0.002 -> **0.0005**; `parallel_chunk_count`: 64 -> **128**; `energy_audit_theta_steps`: 8 -> **16**; `energy_audit_phi_steps`: 16 -> **32**; `enable_thin_film_search` = true *(pinned)*
  - `Materials/Frontier/procedural_microstructure_config.json`: `max_descriptors`: 1024 -> **4096**
  - `Materials/Frontier/stratified_interior_config.json`: `max_profiles`: 512 -> **2048**
  - `Materials/Frontier/thermomechanical_phase_config.json`: `max_elements`: 65536 -> **262144**
  - `Materials/material_traits_config.json`: `registry.initial_material_capacity`: 256 -> **4096**; `registry.max_materials` = 0 *(pinned)*; `registry.initial_matter_slot_capacity`: 32 -> **128**; `registry.initial_fabric_stock_capacity`: 64 -> **256**
  - `Materials/substrate_material_config.json`: `initial_table_capacity`: 256 -> **4096**; `max_bindless_records`: 65536 -> **262144**; `allow_unbounded_table_growth` = true *(pinned)*; `white_furnace.hemisphere_samples`: 1024 -> **2048**; `white_furnace.max_gpu_records`: 512 -> **4096**; `compiler.max_subgraph_depth`: 16 -> **32**; `compiler.max_bytecode_ops`: 128 -> **512**; `compiler.max_registers`: 16 -> **32**
  - `Materials/weathering_field_config.json`: `max_gpu_surfaces`: 65536 -> **262144**; `allow_unbounded_gpu_growth` = true *(pinned)*

---

### 4.8 World

**Layer 5 — Open-World Streaming, Terrain, Clouds & Destruction** — **4 presets** covering **9 engine config modules**.

Tunes `WorldPartition` streaming rings, `ClusterLodDag` meshlet error & impostors, GPU `ProceduralPlacement`, `TerrainClipmap`, overhanging `VolumetricTerrainSdf`, `TerrainSvtAndErosion` hydraulic pipe flow, `NubisClouds` cyclonic superstorms, `VoxelIrradiance` weather GI, and `DestructionSystem` Voronoi fracture budgets.

> **Stacking Guidance:** Combine `World/Superstorm_Nubis3_Clouds` + `Materials/StormWet_Capillary` + `Physics/Ocean_RoughStorm_JONSWAP` for end-to-end synchronized weather.

| Preset (`Subsystems/World/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `DenseProcedural_Forest` | L5 | 4 | **CPU:** low (GPU-driven placement & LOD DAG); **GPU:** high (524K foliage instances + 0.75px cluster error threshold); **Mem:** high (512 MiB world partition streaming rings) | Scales GPU procedural placement to 524,288 instances across 512 cells, tightens Cluster LOD DAG to 0.75 px error, raises World Partition memory to 512 MiB, and refines terrain clipmap micro-relief. |
| `DestructibleUrban_Fracture` | L5 | 3 | **CPU:** medium-high during cascading structural collapses; **GPU:** medium (2048 Voxel GI bricks + dense debris meshlets); **Mem:** medium (128 rigid islands + expanded GI brick pool) | Expands active rigid fracture islands to 128, amplifies cascade drama and dust plumes, retains close/mid rubble detail out to 140 m, and upgrades Voxel GI brick capacity for live wall breaches. |
| `OverhangingCaverns_VolumetricSDF` | L5 | 3 | **CPU:** medium during live excavation/sculpting (parallel brick contouring); **GPU:** medium-high (16x16 SVT tile pool + 512x512 pipe erosion); **Mem:** high (4,096 SDF bricks + 1M vertex / 2M triangle buffers) | High-resolution 12.5 cm narrow-band sparse volumetric SDF terrain with 4,096 bricks, 1M extracted vertices, 6-iter sharp QEF contouring, and 512x512 hydraulic erosion with crisp cliff triplanar blending. |
| `Superstorm_Nubis3_Clouds` | L5 | 3 | **CPU:** negligible; **GPU:** high (96 far cloud raymarch steps + full temporal detail); **Mem:** low | Unleashes a towering cyclonic anvil superstorm: 92% cloud coverage, 88% precipitation, 0.85 superstorm vortex intensity, 38 m/s gale winds, 96 raymarch steps, lightning-coupled Voxel GI, and rain-puddled erosion. |

#### `Subsystems/World/DenseProcedural_Forest` — Dense Procedural Forest & Micro-Detail Terrain

- **Path:** `OrraMetal/Engine/Presets/Subsystems/World/DenseProcedural_Forest`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `world`, `forest`, `foliage`, `procedural-placement`, `cluster-lod`, `open-world`
- **Tradeoff Note:** Eliminates distant tree popping via hemisphere impostors and 256K visible draw capacity.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/World/DenseProcedural_Forest`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `World/Placement/procedural_placement_config.json`: `grid_res`: 32 -> **64**; `max_active_cells`: 128 -> **512**; `max_layers`: 8 -> **16**; `max_total_instances`: 131072 -> **524288**; `max_readback`: 4096 -> **8192**
  - `World/Terrain/terrain_clipmap_config.json`: `base_step_cm`: 100.0 -> **64.0**; `micro_amp_cm`: 8.0 -> **12.0**; `target_pixel_error`: 1.5 -> **1.0**; `max_tess_factor`: 16.0 -> **24.0**
  - `World/cluster_lod_dag_config.json`: `default_error_threshold_px`: 1.0 -> **0.75**; `shadow_pass_error_bias`: 2.5 -> **2.0**; `impostor_grid_size`: 8 -> **12**; `impostor_min_distance_cm`: 200000.0 -> **300000.0**; `max_visible_draws`: 65536 -> **262144**; `max_worklist_capacity`: 65536 -> **262144**
  - `World/world_partition_config.json`: `total_memory_budget_mb`: 384.0 -> **512.0**; `total_io_budget_mb_per_sec`: 256.0 -> **384.0**; `dynamic_reserve_mb`: 32.0 -> **48.0**; `rings.near.memory_budget_mb`: 192.0 -> **256.0**; `rings.near.io_budget_mb_per_sec`: 144.0 -> **200.0**; `rings.mid.memory_budget_mb`: 104.0 -> **128.0**; `rings.mid.io_budget_mb_per_sec`: 64.0 -> **96.0**; `rings.far.memory_budget_mb`: 56.0 -> **80.0**; `rings.far.io_budget_mb_per_sec`: 32.0 -> **56.0**; `rings.vista.memory_budget_mb`: 32.0 -> **48.0**; `rings.vista.io_budget_mb_per_sec`: 16.0 -> **32.0**

#### `Subsystems/World/DestructibleUrban_Fracture` — Destructible Urban Voronoi Fracture

- **Path:** `OrraMetal/Engine/Presets/Subsystems/World/DestructibleUrban_Fracture`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `world`, `destruction`, `fracture`, `urban`, `debris`, `voxel-gi`
- **Tradeoff Note:** Pairs seamlessly with Physics/Collision_65K_GpuLbvh_Debris and Interactive/Vfx_256K_DenseParticles.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/World/DestructibleUrban_Fracture`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `World/Destruction/destruction_system_config.json`: `style.debris_velocity_scale`: 1.0 -> **1.25**; `style.cascade_drama_scale`: 1.0 -> **1.45**; `style.dust_plume_scale`: 1.0 -> **1.8**; `style.angular_spin_scale`: 1.0 -> **1.3**; `style.hang_time_gravity_scale`: 1.0 -> **0.92**; `debris_budget.max_active_rigid_islands`: 32 -> **128**; `debris_budget.max_dust_events_per_impact`: 8 -> **24**; `debris_budget.lod0_distance_m`: 15.0 -> **25.0**; `debris_budget.lod1_distance_m`: 40.0 -> **65.0**; `debris_budget.lod2_distance_m`: 90.0 -> **140.0**
  - `World/GI/voxel_irradiance_config.json`: `max_bricks`: 1024 -> **2048**; `weather.glossy_max_dist_cm`: 1800.0 -> **2400.0**
  - `World/cluster_lod_dag_config.json`: `max_visible_draws`: 65536 -> **131072**; `gi_pass_error_bias`: 4.0 -> **3.0**

#### `Subsystems/World/OverhangingCaverns_VolumetricSDF` — Overhanging Caverns & Volumetric SDF Terrain

- **Path:** `OrraMetal/Engine/Presets/Subsystems/World/OverhangingCaverns_VolumetricSDF`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `world`, `caverns`, `overhangs`, `volumetric-sdf`, `erosion`, `svt`
- **Tradeoff Note:** Enables true 3D caves, sea arches, destructible tunnels, and crisp overhanging rock lips.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/World/OverhangingCaverns_VolumetricSDF`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `World/Terrain/Volumetric/terrain_svt_and_erosion_config.json`: `svt_physical_tiles_x`: 12 -> **16**; `svt_physical_tiles_y`: 12 -> **16**; `triplanar_sharpness`: 6.0 -> **10.0**; `steep_cliff_threshold_deg`: 60.0 -> **48.0**; `erosion_grid_width`: 256 -> **512**; `erosion_grid_height`: 256 -> **512**; `erosion_cell_size_cm`: 20.0 -> **12.5**; `dissolve_rate_per_s`: 0.25 -> **0.4**; `deposit_rate_per_s`: 0.35 -> **0.45**
  - `World/Terrain/Volumetric/volumetric_terrain_sdf_config.json`: `voxel_size_cm`: 25.0 -> **12.5**; `narrow_band_cm`: 100.0 -> **75.0**; `max_bricks`: 1024 -> **4096**; `hash_table_capacity`: 4096 -> **16384**; `max_extracted_vertices`: 262144 -> **1048576**; `max_extracted_triangles`: 524288 -> **2097152**; `default_smooth_blend_cm`: 35.0 -> **22.0**; `qef_projection_iterations`: 3 -> **6**; `bisection_iterations`: 14 -> **18**
  - `World/Terrain/terrain_clipmap_config.json`: `deform_enabled` = true *(pinned)*; `target_pixel_error`: 1.5 -> **1.0**; `max_shadow_steps`: 128 -> **192**

#### `Subsystems/World/Superstorm_Nubis3_Clouds` — Cyclonic Nubis3 Volumetric Superstorm

- **Path:** `OrraMetal/Engine/Presets/Subsystems/World/Superstorm_Nubis3_Clouds`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `world`, `clouds`, `nubis3`, `superstorm`, `lightning`, `weather`
- **Tradeoff Note:** Stack with Materials/StormWet_Capillary and Physics/Ocean_RoughStorm_JONSWAP for cohesive storm scenes.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/World/Superstorm_Nubis3_Clouds`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `World/Clouds/nubis_clouds_config.json`: `coverage`: 0.56 -> **0.92**; `precipitation`: 0.24 -> **0.88**; `cloud_type`: 0.55 -> **0.85**; `cloud_bottom_m`: 1500.0 -> **900.0**; `cloud_top_m`: 5000.0 -> **8500.0**; `detail_scale`: 1.0 -> **1.35**; `extinction_scale`: 0.009 -> **0.014**; `powder_strength`: 1.0 -> **1.25**; `silver_lining_boost`: 0.85 -> **1.2**; `wind_speed_mps`: 14.0 -> **38.0**; `wind_top_shear_m`: 650.0 -> **1400.0**; `vortex_swirl_rate`: 0.55 -> **1.65**; `superstorm_intensity`: 0.0 -> **0.85**; `near_field_density_scale`: 1.0 -> **1.4**; `aerial_horizon_color`: [0.42, 0.56, 0.78] -> **[0.22, 0.28, 0.36]**; `aerial_extinction_per_m`: 2.6e-05 -> **5.5e-05**; `max_far_steps`: 48 -> **96**; `temporal_blend_alpha`: 0.25 -> **0.18**; `enable_temporal` = true *(pinned)*; `enable_near_field_sdf` = true *(pinned)*; `enable_aerial_perspective` = true *(pinned)*
  - `World/GI/voxel_irradiance_config.json`: `weather.overcast`: 0.0 -> **0.9**; `weather.wetness`: 0.0 -> **0.88**; `weather.overcast_tint`: [0.72, 0.8, 0.92] -> **[0.56, 0.65, 0.78]**; `weather.ambient_scale`: 1.0 -> **0.72**; `weather.dynamic_lightning_rgb`: [0.0, 0.0, 0.0] -> **[0.85, 0.92, 1.0]**; `weather.lightning_active`: 0.0 -> **0.45**; `weather.lightning_directionality`: 0.55 -> **0.75**; `weather.glossy_sky_gain`: 0.85 -> **1.15**
  - `World/Terrain/Volumetric/terrain_svt_and_erosion_config.json`: `rain_rate_cm_per_s`: 0.04 -> **0.12**; `puddle_full_wet_mm`: 1.5 -> **1.2**; `puddle_reflect_min_mm`: 0.4 -> **0.3**; `puddle_reflect_full_mm`: 3.0 -> **2.2**

---

### 4.9 Physics

**Layer 5 — Rigid, Collision, Ragdoll, Fluids, Ocean, Continuum & Deformation** — **7 presets** covering **27 engine config modules**.

Covers all 27 physics modules: 120 Hz `TgsSoftCcdSolver` & RK4 `FeatherstoneArticulation`, 131K `GpuCollisionPipeline` & `SatManifoldClipper` / `ScrewCcdAndSceneQueries` / `QBVH4` / `GjkEpa`, Euphoria active-balance & anatomical ragdolls + `TerrainIK`, `SparseFluidVdb` Arrhenius combustion + `ApicFlipLiquid` + `AeroVortexField`, JONSWAP `OceanSpectrumCoupler` + seawater buoyancy & thermodynamics, MLS-MPM snow/mud continuum + 12-substep XPBD cloth/muscles, and multi-scale `NestedDeformationClipmap` + `SurfaceDentGouge`.

> **Stacking Guidance:** Physics presets are cleanly orthogonal across sub-domains — you can safely stack e.g. `Rigid_120Hz_Articulated` + `Ragdoll_Euphoria_ActiveBalance` + `Deformation_DeepPersistentTracks` simultaneously.

| Preset (`Subsystems/Physics/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `Collision_65K_GpuLbvh_Debris` | L5 | 5 | **CPU:** medium (parallel SAT manifold clipping + QBVH4 queries); **GPU:** medium (Metal GPU spatial hash / LBVH broadphase); **Mem:** medium-high (131K bodies + 262K contact manifolds) | High-volume collision pipeline built for massive rubble showers: 131K GPU collision bodies, 262K contacts & spatial hash buckets, 32K SAT clipper batches, high-precision Screw CCD, and fast QBVH4/GJK-EPA. |
| `Continuum_HeavySnowMud_MPM_XPBD` | L5 | 2 | **CPU:** medium-high (6 MPM substeps + 12 XPBD substeps); **GPU:** medium-high (96^3 P2G/G2P grid + 65K cloth particles); **Mem:** high (131K MPM + 65K XPBD particle/constraint arrays) | High-resolution 96^3 MLS-MPM elastoplastic continuum (131K particles, 6 substeps) tuned for deep clumping snow and cohesive mud, paired with 12-substep XPBD cloth/hair rods and Hill-type muscles. |
| `Deformation_DeepPersistentTracks` | L5 | 3 | **CPU:** low (parallel active-tile relaxation); **GPU:** medium (4-substep fused SRAM clipmap + 16K sparse pages); **Mem:** medium (16,384 persistent deformation tile pages) | Fine 1.0 / 4.0 / 16.0 cm nested deformation clipmap with 16,384 persistent pages, slow elastic recovery, zero rain erasure, and 180 mm deep weapon/impact dent-gouge tracking across 1,024 objects. |
| `Fluids_SparseVdb_Combustion` | L5 | 4 | **CPU:** low-medium (emitter & probe scheduling); **GPU:** high (1024 sparse VDB bricks + 131K APIC-FLIP + SWE); **Mem:** high (sparse VDB brick pool + 131K liquid particles) | High-detail volumetric fire, soot, and steam-quench combustion (1,024 active VDB bricks @ 16 cm voxels), 131K APIC-FLIP liquid particles, coupled SWE water/air compute, and 8K blade/body aero vortices. |
| `Ocean_RoughStorm_JONSWAP` | L5 | 4 | **CPU:** low (hull buoyancy triangle integration); **GPU:** medium-high (3x 512x512 FFT cascades + 128x128 shoreline SWE); **Mem:** medium (512px complex FFT displacement/foam maps) | Violent North Sea storm swell: 512x512 3-cascade JONSWAP FFT spectrum at 24 m/s gale winds and 280 km fetch, steep 1.65 choppiness, aggressive whitecap breaking, seawater hull buoyancy, and low-pressure storm thermodynamics. |
| `Ragdoll_Euphoria_ActiveBalance` | L5 | 5 | **CPU:** medium (128 Tier-0 active ragdolls + 4-substep anatomical limits); **GPU:** negligible; **Mem:** low | Full neuromuscular active-balance characters: responsive capture-point stepping (up to 8 stumble steps), arm bracing & ledge grabs, 25 ms alert reflexes, exponential ligament limits, pose-matched get-up, and terrain IK. |
| `Rigid_120Hz_Articulated` | L5 | 5 | **CPU:** medium-high (6 TGS substeps + 8 RK4 Featherstone substeps); **GPU:** negligible (CPU NEON/AllCore parallel); **Mem:** low | High-stability rigid-body & articulated chain regime: 6-substep TGS-Soft CCD with 0.25 mm slop, 8-substep RK4 Featherstone ABA, 16-iter parallel PGS, stiff joints, and active-edge mesh-SDF clamping. |

#### `Subsystems/Physics/Collision_65K_GpuLbvh_Debris` — 65K-131K GPU LBVH Broadphase & Debris Collision

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Physics/Collision_65K_GpuLbvh_Debris`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `physics`, `collision`, `gpu-lbvh`, `debris`, `sat`, `screw-ccd`
- **Tradeoff Note:** Handles urban collapse debris fields and fast blade/projectile sweeps without tunneling.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Physics/Collision_65K_GpuLbvh_Debris`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Physics/Collision/Frontier/gpu_collision_pipeline_config.json`: `max_bodies`: 65536 -> **131072**; `max_contacts`: 131072 -> **262144**; `hash_table_buckets`: 65536 -> **262144**; `max_oversized_bodies`: 1024 -> **2048**; `cell_size_cm`: 32.0 -> **24.0**; `speculative_margin_cm`: 0.0 -> **0.5**; `threadgroup_size` = 256 *(pinned)*; `enable_layer_filtering`: false -> **true**
  - `Physics/Collision/Frontier/sat_manifold_clipper_config.json`: `default_batch_capacity`: 16384 -> **32768**; `speculative_margin_cm`: 0.0 -> **0.25**; `parallel_batch_threshold`: 1024 -> **512**
  - `Physics/Collision/Frontier/screw_ccd_and_scene_queries_config.json`: `ccd_max_iterations`: 128 -> **160**; `ccd_tolerance_cm`: 0.005 -> **0.0025**; `ccd_enable_bilateral_angular_bound` = true *(pinned)*; `default_max_query_hits`: 64 -> **128**; `default_batch_query_capacity`: 4096 -> **16384**; `parallel_query_threshold`: 64 -> **32**; `self_collision_hash_table_buckets`: 65536 -> **131072**; `default_max_self_collision_pairs`: 16384 -> **32768**
  - `Physics/Collision/gjk_epa_config.json`: `gjk_max_iterations`: 64 -> **96**; `epa_max_iterations`: 64 -> **96**; `ccd_max_steps`: 96 -> **128**
  - `Physics/Collision/qbvh4_config.json`: `parallel_morton_threshold`: 512 -> **256**; `parallel_query_min_count`: 64 -> **32**; `default_leaf_margin_cm`: 0.012 -> **0.01**

#### `Subsystems/Physics/Continuum_HeavySnowMud_MPM_XPBD` — MPM Heavy Snow/Mud Continuum & 12-Substep XPBD Cloth

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Physics/Continuum_HeavySnowMud_MPM_XPBD`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `physics`, `mpm`, `xpbd`, `snow`, `mud`, `cloth`, `soft-body`
- **Tradeoff Note:** Delivers crisp deep snow clumping, mud splash displacement, and zero-stretch wet heavy garments.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Physics/Continuum_HeavySnowMud_MPM_XPBD`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Physics/Frontier/mpm_continuum_config.json`: `grid_dim_x`: 64 -> **96**; `grid_dim_y`: 64 -> **96**; `grid_dim_z`: 64 -> **96**; `grid_dx_m`: 0.05 -> **0.04**; `substep_dt_s`: 0.001 -> **0.0008**; `substeps_per_frame`: 4 -> **6**; `max_particles`: 65536 -> **131072**; `boundary_friction`: 0.35 -> **0.5**; `snow_critical_compression`: 0.025 -> **0.022**; `snow_critical_stretch`: 0.0075 -> **0.0068**; `snow_hardening`: 10.0 -> **12.5**; `granular_friction_deg`: 32.0 -> **36.0**; `granular_cohesion_strain`: 0.004 -> **0.0065**; `liquid_viscosity_pa_s`: 0.08 -> **0.14**
  - `Physics/Frontier/xpbd_soft_body_cloth_config.json`: `substeps_per_frame`: 8 -> **12**; `solver_iterations`: 1 -> **2**; `global_damping_per_s`: 0.35 -> **0.42**; `wet_damping_gain`: 2.4 -> **3.2**; `wet_bending_soften_gain`: 0.45 -> **0.55**; `max_particles`: 32768 -> **65536**; `max_stretch_constraints`: 98304 -> **196608**; `max_bend_constraints`: 49152 -> **98304**; `max_rod_elements`: 16384 -> **32768**; `max_hill_muscles`: 1024 -> **2048**

#### `Subsystems/Physics/Deformation_DeepPersistentTracks` — Multi-Scale Deep Persistent Tracks & Surface Gouges

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Physics/Deformation_DeepPersistentTracks`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `physics`, `deformation`, `tracks`, `footprints`, `dents`, `gouges`
- **Tradeoff Note:** Footprints, boot heels, collapsed bodies, and blade gouges persist crisply across long encounters.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Physics/Deformation_DeepPersistentTracks`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Physics/Deformation/MultiScale/nested_deformation_clipmap_config.json`: `cascade_pitches_cm`: [1.5, 6.0, 24.0] -> **[1.0, 4.0, 16.0]**; `elastic_relax_tau_s`: 0.25 -> **0.65**; `vertical_drain_rate_per_s`: 1.8 -> **0.9**; `snow_sinter_rate_per_s`: 0.45 -> **0.75**; `rain_wash_rate_per_s` = 0.0 *(pinned)*; `relax_substeps`: 3 -> **4**; `max_persistent_pages`: 4096 -> **16384**; `page_nonempty_threshold_mm`: 0.02 -> **0.01**; `cascade_blend_tiles`: 1.0 -> **1.25**
  - `Physics/Deformation/MultiScale/surface_dent_gouge_config.json`: `max_stamps_per_object` = 64 *(pinned)*; `max_tracked_objects`: 512 -> **1024**; `default_rim_width_scale`: 0.65 -> **0.8**; `max_dent_depth_mm`: 120.0 -> **180.0**; `plastic_strain_depth_ref_mm`: 8.0 -> **6.0**
  - `Physics/Deformation/deformation_field_config.json`: `pitch_cm`: 10.0 -> **6.0**; `elastic_relax_tau_s`: 0.25 -> **0.65**; `snow_sinter_rate_per_s`: 0.45 -> **0.75**; `rain_wash_rate_per_s` = 0.0 *(pinned)*; `relax_substeps`: 3 -> **4**

#### `Subsystems/Physics/Fluids_SparseVdb_Combustion` — Sparse VDB Combustion, APIC-FLIP Liquid & Aero Vortices

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Physics/Fluids_SparseVdb_Combustion`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `physics`, `fluids`, `vdb`, `combustion`, `apic-flip`, `aero-vortex`
- **Tradeoff Note:** Produces billowing Arrhenius fireballs, water-to-steam quench blasts, swirling sword wakes, and viscous splashes.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Physics/Fluids_SparseVdb_Combustion`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Physics/Fluids/Frontier/apic_flip_liquid_config.json`: `grid_dim_x`: 64 -> **96**; `grid_dim_y`: 64 -> **96**; `grid_dim_z`: 64 -> **96**; `max_particles`: 65536 -> **131072**; `pressure_iterations`: 12 -> **18**; `curvature_smooth_iterations`: 20 -> **28**; `grid_dx_m`: 0.06 -> **0.045**; `flip_blend`: 0.85 -> **0.9**
  - `Physics/Fluids/Frontier/sparse_fluid_vdb_config.json`: `max_active_bricks`: 512 -> **1024**; `max_emitters`: 32 -> **64**; `max_radiant_probes`: 64 -> **128**; `pressure_iterations`: 12 -> **18**; `use_bfecc` = true *(pinned)*; `enable_combustion` = true *(pinned)*; `enable_vorticity` = true *(pinned)*; `voxel_dx_m`: 0.25 -> **0.16**; `vorticity_eps`: 0.35 -> **0.48**; `arrhenius_pre_exp_per_s`: 18.0 -> **24.0**; `combustion_heat_release_k`: 1450.0 -> **1650.0**; `combustion_expansion_scale`: 1.35 -> **1.65**; `steam_yield_per_water`: 2.6 -> **3.2**; `steam_expansion_scale`: 2.2 -> **2.6**
  - `Physics/Fluids/fluid_gas_compute_config.json`: `swe_dx_m`: 0.25 -> **0.18**; `swe_vorticity_eps`: 0.15 -> **0.22**; `air_dx_m`: 0.5 -> **0.35**; `air_vorticity_eps`: 0.25 -> **0.36**; `air_baroclinic_scale`: 0.12 -> **0.18**
  - `Physics/Frontier/aero_vortex_field_config.json`: `max_vortex_particles`: 4096 -> **8192**; `max_shockwaves`: 32 -> **64**; `vortex_stretching_scale`: 1.0 -> **1.25**; `curl_noise_amplitude_mps`: 0.35 -> **0.55**; `sword_shed_circulation_coeff`: 0.42 -> **0.58**; `body_shed_circulation_coeff`: 0.28 -> **0.36**

#### `Subsystems/Physics/Ocean_RoughStorm_JONSWAP` — Rough Storm Beaufort 9 JONSWAP Ocean & Buoyancy

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Physics/Ocean_RoughStorm_JONSWAP`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `physics`, `ocean`, `jonswap`, `storm`, `buoyancy`, `waves`
- **Tradeoff Note:** Pairs with Navigation/RollingShip_MovingDeck and World/Superstorm_Nubis3_Clouds.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Physics/Ocean_RoughStorm_JONSWAP`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Physics/Fluids/Frontier/ocean_spectrum_coupler_config.json`: `fft_dim`: 256 -> **512**; `cascade_count`: 2 -> **3**; `swe_strip_width`: 64 -> **128**; `swe_strip_height`: 64 -> **128**; `near_patch_size_m`: 28.0 -> **32.0**; `swell_patch_size_m`: 220.0 -> **360.0**; `wind_speed_mps`: 12.0 -> **24.0**; `fetch_m`: 100000.0 -> **280000.0**; `jonswap_gamma`: 3.3 -> **4.5**; `swell_alignment`: 3.5 -> **4.5**; `swell_bias`: 0.35 -> **0.48**; `choppiness_lambda`: 1.15 -> **1.65**; `spectrum_scale`: 1.0 -> **1.35**; `foam_jacobian_break`: 0.45 -> **0.58**; `foam_jacobian_full`: 0.05 -> **0.12**; `shoal_break_strength`: 0.65 -> **0.95**; `swe_couple_max_depth_m`: 4.5 -> **6.5**
  - `Physics/Rigid/Frontier/mesh_sdf_buoyancy_collider_config.json`: `fluid_density_kg_m3`: 1000.0 -> **1024.8**; `normal_drag_coeff`: 1.05 -> **1.25**; `suction_drag_coeff`: 0.45 -> **0.55**; `added_mass_coeff`: 0.5 -> **0.65**; `angular_drag_coeff`: 0.4 -> **0.55**
  - `Physics/Thermo/condensation_config.json`: `reference_pressure_pa`: 101325.0 -> **96800.0**; `default_temp_c`: 10.0 -> **6.0**; `default_relative_humidity`: 0.7 -> **0.94**; `default_wind_mps`: 0.0 -> **24.0**; `default_rain_rate_mm_hr`: 0.0 -> **28.0**
  - `Physics/Thermo/liquid_properties_config.json`: `atmosphere_pa`: 101325.0 -> **96800.0**

#### `Subsystems/Physics/Ragdoll_Euphoria_ActiveBalance` — Euphoria Active-Balance & Anatomical Ragdoll

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Physics/Ragdoll_Euphoria_ActiveBalance`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `physics`, `ragdoll`, `euphoria`, `active-balance`, `ligaments`, `terrain-ik`
- **Tradeoff Note:** Characters stumble, windmill arms, grab railings, tuck heads on impact, and smoothly rise from any slump.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Physics/Ragdoll_Euphoria_ActiveBalance`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Physics/IK/terrain_ik_config.json`: `lookahead_time_s`: 0.14 -> **0.16**; `pelvis_smooth_speed`: 14.0 -> **18.0**; `foot_smooth_speed`: 22.0 -> **28.0**; `com_balance_gain`: 0.35 -> **0.55**
  - `Physics/Ragdoll/Frontier/anatomical_ragdoll_constraints_config.json`: `substeps_per_frame`: 2 -> **4**; `solver_iterations`: 3 -> **5**; `ligament_soft_onset_ratio`: 0.78 -> **0.74**; `ligament_exp_rate`: 4.2 -> **4.8**; `ligament_max_torque_nm`: 320.0 -> **360.0**; `self_collision_iterations`: 2 -> **3**; `alert_reflex_latency_s`: 0.03 -> **0.025**; `dazed_reflex_latency_s`: 0.18 -> **0.16**; `enable_neon_screening` = true *(pinned)*
  - `Physics/Ragdoll/Frontier/euphoria_balance_controller_config.json`: `max_recoverable_cp_dist_cm`: 105.0 -> **125.0**; `max_consecutive_stumble_steps`: 6 -> **8**; `step_swing_duration_s`: 0.22 -> **0.19**; `stance_support_kp_n_per_m`: 3200.0 -> **3800.0**; `stance_support_kd_ns_per_m`: 420.0 -> **460.0**; `stance_max_force_n`: 1800.0 -> **2200.0**; `upright_torque_kp_nm`: 260.0 -> **310.0**; `upright_max_torque_nm`: 240.0 -> **290.0**; `windmill_gain`: 42.0 -> **52.0**; `torso_counter_twist_gain`: 36.0 -> **44.0**; `brace_reach_speed_mps`: 5.5 -> **6.8**; `brace_arm_stiffness_n_per_m`: 2600.0 -> **3200.0**; `grab_reach_radius_cm`: 55.0 -> **65.0**; `grab_default_max_force_n`: 680.0 -> **820.0**
  - `Physics/Ragdoll/Frontier/pose_matched_get_up_and_crowd_config.json`: `tier0_max_active`: 64 -> **128**; `tier1_max_active`: 256 -> **512**; `tier0_distance_m`: 25.0 -> **35.0**; `tier1_distance_m`: 60.0 -> **80.0**; `get_up_duration_s`: 1.5 -> **1.35**; `get_up_entry_inertialize_s`: 0.22 -> **0.18**; `get_up_exit_inertialize_s`: 0.2 -> **0.18**; `enable_parallel` = true *(pinned)*
  - `Physics/Ragdoll/articulated_ragdoll_config.json`: `active_balance_gain`: 0.0 -> **0.85**; `motor_decay_rate`: 2.0 -> **1.4**; `recovery_duration_s`: 0.45 -> **0.38**; `recoil_pos_stiffness`: 140.0 -> **180.0**; `recoil_rot_stiffness`: 160.0 -> **200.0**

#### `Subsystems/Physics/Rigid_120Hz_Articulated` — Precision 120 Hz Rigid & Featherstone Articulated Solver

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Physics/Rigid_120Hz_Articulated`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `physics`, `rigid`, `120hz`, `featherstone`, `tgs-soft`, `ccd`
- **Tradeoff Note:** Zero joint stretching or high-mass-ratio stack jitter for weapons, vehicles, cranes, and armor rigs.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Physics/Rigid_120Hz_Articulated`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Physics/Rigid/Frontier/featherstone_articulation_config.json`: `substeps_per_frame`: 4 -> **8**; `integrator` = rk4 *(pinned)*; `default_armature`: 0.0 -> **0.002**; `joint_damping`: 0.0 -> **0.05**; `max_links_per_articulation`: 64 -> **96**; `enable_parallel` = true *(pinned)*
  - `Physics/Rigid/Frontier/mesh_sdf_buoyancy_collider_config.json`: `enable_active_edge_clamping` = true *(pinned)*; `max_mesh_contacts`: 8 -> **12**; `max_sdf_contacts`: 8 -> **12**; `sdf_contact_margin_m`: 0.002 -> **0.001**
  - `Physics/Rigid/Frontier/tgs_soft_ccd_solver_config.json`: `substeps_per_frame`: 4 -> **6**; `velocity_iterations`: 6 -> **10**; `relax_iterations`: 2 -> **4**; `contact_hertz`: 120.0 -> **180.0**; `contact_damping_ratio`: 2.0 -> **2.2**; `penetration_slop_m`: 0.0005 -> **0.00025**; `speculative_distance_m`: 0.04 -> **0.06**; `gyro_newton_iterations`: 4 -> **6**; `enable_gyroscopic` = true *(pinned)*; `enable_ccd` = true *(pinned)*; `max_toi_substeps`: 4 -> **8**; `ccd_tolerance_cm`: 0.001 -> **0.0005**; `initial_body_capacity`: 256 -> **1024**; `initial_contact_capacity`: 2048 -> **8192**; `enable_parallel` = true *(pinned)*
  - `Physics/Rigid/joints_config.json`: `default_erp`: 0.2 -> **0.25**; `default_compliance` = 0.0 *(pinned)*; `default_motor_stiffness`: 180.0 -> **260.0**; `default_motor_damping`: 24.0 -> **32.0**; `default_max_torque_nm`: 85.0 -> **140.0**
  - `Physics/Rigid/parallel_solver_config.json`: `velocity_iterations`: 10 -> **16**; `baumgarte_factor`: 0.22 -> **0.25**; `penetration_slop_cm`: 0.05 -> **0.025**; `enable_warm_start` = true *(pinned)*; `enable_gyroscopic` = true *(pinned)*; `enable_parallel` = true *(pinned)*

---

### 4.10 AI

**Layer 5 — 5-Sense Perception, Tactical Squads, A-Life & 100K Crowds** — **5 presets** covering **25 engine config modules**.

Covers all 25 AI modules: Bayesian 5-sense `SensoryCortex` (sight, hearing, smell anemotaxis, seismic/wake touch, taste), `Perception`, `InfluenceMap`, `SquadDirector` attack tokens, root-parallel `TacticalLookahead` MCTS, `TacticalQuery`, FP16 `TinyNeuralAI`, `UtilityAdaptiveAI`, `EnvironmentalAffordances`, HTN `WorldState`/`Trace`, `PacingAndResponse`, `SocialMemory` 20K A-Life, `SmartObjects`, `EmergentDialogueAndCampaignAdaptation`, `CrowdSteering` ORCA, and 100K `GpuMassiveCrowdSim`.

> **Stacking Guidance:** Pair `ApexPredator_Full5Senses` or `AcousticTripwire_100Byte` with `Audio/Stealth_HighDiffractionCues` for systemic stealth gameplay.

| Preset (`Subsystems/AI/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `AcousticTripwire_100Byte` | L5 | 5 | **CPU:** very low (32 LOS rays/tick, compact 256-entity pools); **GPU:** negligible; **Mem:** very low (compact observation rings and 2-belief cortex) | Ultra-lean sound-driven patrol perception with 1.0 dB SNR hearing sensitivity, razor-tight diffraction localization, low LOS raycast budget, and persistent acoustic influence maps. |
| `ApexPredator_Full5Senses` | L5 | 8 | **CPU:** medium (128 LOS rays/tick + 4096 scent puffs + 1024 listeners); **GPU:** negligible; **Mem:** low-medium (8192 sensory observations/tick) | Hyper-acute multimodal predator perception combining sight, hearing, scent-plume anemotaxis, seismic/air-wake touch, and toxin/blood taste with 1.90 cross-modal log-odds synergy and rapid alert escalation. |
| `HighDensity_ORCA_Crowd` | L5 | 2 | **CPU:** medium (2,048 CPU ORCA agents near hero); **GPU:** medium (100K Metal spatial-hash crowd kernel); **Mem:** medium (131K hash buckets + 256x256 flow grid) | Tunes both the 100K-agent Metal GPU crowd simulator (bidirectional lane formation, panic contagion, hero promotion hysteresis) and CPU ORCA steering (2,048 agents, 24 neighbors, 6 separation passes). |
| `LivingCity_10K_ALife` | L5 | 5 | **CPU:** medium (tiered 30/10/1/0.1 Hz A-Life LOD schedule); **GPU:** negligible; **Mem:** medium (20K inhabitant records + 4096 smart object slots) | Simulates a bustling living metropolis: 20,000 off-screen A-Life inhabitants, 512 active detailed NPCs, 6-hop rumor networks, 4,096 smart-object routines with storm-shelter seeking, and expanded emergent conversation graphs. |
| `TacticalSquad_MctsAndNeural` | L5 | 12 | **CPU:** medium-high (32 root-parallel MCTS trees + tactical cover queries); **GPU:** negligible (CPU NEON FP16 TinyNeuralAI); **Mem:** low-medium | Elite coordinated combat AI combining 6-ply 32-tree root-parallel MCTS, FP16 TinyNeuralAI footwork, adaptive counter-play utility curves, tactical cover queries, environmental hazard exploitation, HTN traces, and pacing director. |

#### `Subsystems/AI/AcousticTripwire_100Byte` — Acoustic-Tripwire 100-Byte Stealth AI

- **Path:** `OrraMetal/Engine/Presets/Subsystems/AI/AcousticTripwire_100Byte`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `ai`, `stealth`, `acoustic`, `lean`, `tripwire`
- **Tradeoff Note:** Ideal for blind/darkness stealth encounters or low-overhead sentry garrisons.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/AI/AcousticTripwire_100Byte`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `AI/Senses/hearing_sense_config.json`: `max_listeners`: 512 -> **256**; `max_events_per_tick`: 512 -> **256**; `reverb_cone_widen_rad`: 0.75 -> **0.42**; `bounce_cone_widen_rad`: 0.28 -> **0.16**; `occlusion_cone_widen_per_db`: 0.015 -> **0.008**; `diffraction_cone_widen_per_db`: 0.02 -> **0.01**; `min_snr_db`: 2.0 -> **1.0**; `snr_full_scale_db`: 36.0 -> **28.0**
  - `AI/Senses/sensory_common_config.json`: `max_observations_per_tick`: 4096 -> **1024**; `default_ring_capacity`: 512 -> **256**; `max_uncertainty_radius_m`: 150.0 -> **90.0**
  - `AI/Senses/sensory_cortex_config.json`: `max_entities`: 512 -> **256**; `max_incoming_observations`: 4096 -> **1024**; `sight_bayes_weight`: 1.25 -> **0.75**; `hearing_bayes_weight`: 0.95 -> **1.75**; `max_fused_beliefs_per_entity`: 4 -> **2**; `max_obs_per_entity_per_tick`: 8 -> **4**
  - `AI/influence_map_config.json`: `cell_size_m`: 2.0 -> **1.5**; `acoustic_decay_per_sec`: 0.85 -> **0.45**; `search_diffusion_max_alpha`: 0.72 -> **0.78**
  - `AI/perception_config.json`: `max_agents`: 512 -> **256**; `los_budget_per_tick`: 64 -> **32**; `max_beliefs_per_agent`: 4 -> **2**; `curious_threshold`: 0.15 -> **0.12**; `investigating_threshold`: 0.4 -> **0.35**; `alert_threshold`: 0.7 -> **0.65**; `combat_threshold`: 0.95 -> **0.9**; `rain_hearing_noise_floor_db`: 28.0 -> **22.0**; `wind_hearing_noise_floor_db`: 18.0 -> **14.0**

#### `Subsystems/AI/ApexPredator_Full5Senses` — Apex Predator Full 5-Sense Bayesian Cortex

- **Path:** `OrraMetal/Engine/Presets/Subsystems/AI/ApexPredator_Full5Senses`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `ai`, `senses`, `predator`, `stealth`, `bayesian`, `5-senses`
- **Tradeoff Note:** Makes stealth deeply physical: downwind scent trails, backlit silhouettes, footstep vibrations, and blade air wakes all register.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/AI/ApexPredator_Full5Senses`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `AI/Senses/hearing_sense_config.json`: `max_listeners`: 512 -> **1024**; `max_events_per_tick`: 512 -> **1024**; `min_snr_db`: 2.0 -> **1.0**; `snr_full_scale_db`: 36.0 -> **30.0**
  - `AI/Senses/sensory_common_config.json`: `max_observations_per_tick`: 4096 -> **8192**; `default_ring_capacity`: 512 -> **1024**; `min_observation_confidence`: 0.02 -> **0.01**; `max_uncertainty_radius_m`: 150.0 -> **200.0**
  - `AI/Senses/sensory_cortex_config.json`: `max_entities`: 512 -> **1024**; `max_incoming_observations`: 4096 -> **8192**; `belief_decay_rate_per_sec`: 0.25 -> **0.14**; `fusion_cluster_radius_m`: 6.0 -> **8.0**; `cross_modal_synergy_log_odds`: 1.35 -> **1.9**; `sight_bayes_weight`: 1.25 -> **1.45**; `hearing_bayes_weight`: 0.95 -> **1.25**; `smell_bayes_weight`: 0.85 -> **1.35**; `touch_bayes_weight`: 1.15 -> **1.3**; `taste_bayes_weight`: 1.1 -> **1.25**; `attention_decay_per_sec`: 0.45 -> **0.25**; `max_fused_beliefs_per_entity`: 4 -> **8**
  - `AI/Senses/sight_sense_config.json`: `max_observers`: 512 -> **1024**; `los_budget_per_tick`: 64 -> **128**; `los_cache_ttl_sec`: 0.75 -> **0.45**; `backlit_silhouette_boost`: 0.72 -> **0.95**; `motion_contrast_boost`: 2.4 -> **3.1**; `detection_contrast_threshold`: 0.24 -> **0.14**; `focus_attention_boost`: 0.45 -> **0.7**
  - `AI/Senses/smell_sense_config.json`: `max_smellers`: 512 -> **1024**; `max_puffs`: 2048 -> **4096**; `base_decay_per_sec`: 0.06 -> **0.035**; `humidity_persistence_boost`: 1.6 -> **2.2**; `upwind_anemotaxis_weight`: 0.55 -> **0.78**; `min_concentration_cutoff`: 0.002 -> **0.0008**
  - `AI/Senses/taste_sense_config.json`: `max_tasters`: 512 -> **1024**; `blood_oxidation_half_life_sec`: 300.0 -> **480.0**; `toxin_learn_threshold`: 0.28 -> **0.18**; `aversion_warn_threshold`: 0.35 -> **0.25**
  - `AI/Senses/touch_sense_config.json`: `max_entities`: 512 -> **1024**; `seismic_attenuation_scale`: 1.0 -> **0.65**; `air_wake_shear_threshold_pa`: 0.45 -> **0.22**; `radiant_heat_threshold_wm2`: 35.0 -> **22.0**
  - `AI/perception_config.json`: `los_budget_per_tick`: 64 -> **128**; `curious_threshold`: 0.15 -> **0.1**; `investigating_threshold`: 0.4 -> **0.3**; `alert_threshold`: 0.7 -> **0.58**; `combat_threshold`: 0.95 -> **0.85**; `search_duration_sec`: 6.0 -> **10.0**; `default_belief_decay_rate`: 0.12 -> **0.07**; `squad_share_confidence_scale`: 0.85 -> **0.92**; `squad_share_radius_m`: 25.0 -> **35.0**

#### `Subsystems/AI/HighDensity_ORCA_Crowd` — High-Density 100K GPU Crowd & Crisp ORCA Steering

- **Path:** `OrraMetal/Engine/Presets/Subsystems/AI/HighDensity_ORCA_Crowd`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `ai`, `crowd`, `orca`, `100k`, `gpu-crowd`, `steering`
- **Tradeoff Note:** Pairs with Animation/CrowdLod_BatchedAnim and Navigation/SwarmHorde_NeonFlowField.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/AI/HighDensity_ORCA_Crowd`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `AI/Frontier/gpu_massive_crowd_sim_config.json`: `default_max_agents` = 100000 *(pinned)*; `hash_table_buckets`: 65536 -> **131072**; `cell_size_cm`: 200.0 -> **180.0**; `max_neighbors_per_agent`: 32 -> **40**; `max_hero_promotions`: 256 -> **512**; `max_hero_demotions`: 256 -> **512**; `flow_grid_width`: 128 -> **256**; `flow_grid_height`: 128 -> **256**; `safety_margin_scale`: 1.15 -> **1.2**; `lane_right_bias_strength`: 420.0 -> **360.0**; `lane_alignment_strength`: 115.0 -> **165.0**; `panic_contagion_radius_cm`: 450.0 -> **600.0**; `panic_contagion_rate`: 4.8 -> **6.2**; `hero_radius_cm`: 1800.0 -> **2200.0**; `lod_near_radius_cm`: 4500.0 -> **5500.0**; `lod_mid_radius_cm`: 12000.0 -> **15000.0**
  - `AI/crowd_steering_config.json`: `max_agents`: 1024 -> **2048**; `spatial_cell_size_m`: 3.0 -> **2.5**; `max_neighbors`: 16 -> **24**; `max_gather_candidates`: 96 -> **128**; `safety_margin_scale`: 1.04 -> **1.08**; `right_hand_bias_scale`: 0.015 -> **0.03**; `separation_iterations`: 4 -> **6**; `parallel_min_agents`: 32 -> **16**

#### `Subsystems/AI/LivingCity_10K_ALife` — Living City 20K A-Life & Emergent Dialogue

- **Path:** `OrraMetal/Engine/Presets/Subsystems/AI/LivingCity_10K_ALife`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `ai`, `a-life`, `city`, `social-memory`, `smart-objects`, `dialogue`
- **Tradeoff Note:** NPCs share rumors across 6 social hops, shelter indoors when storms hit, and remember episodic events.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/AI/LivingCity_10K_ALife`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `AI/Frontier/emergent_dialogue_and_campaign_adaptation_config.json`: `dialogue.default_max_rules`: 512 -> **1024**; `dialogue.default_max_criteria`: 2048 -> **4096**; `dialogue.default_max_speakers`: 256 -> **512**; `dialogue.default_max_active_conversations`: 32 -> **64**; `dialogue.default_speaker_cooldown_sec`: 8.0 -> **6.0**; `dialogue.default_global_cooldown_sec`: 3.0 -> **2.0**
  - `AI/archetype_builder_config.json`: `max_world_agents`: 512 -> **2048**
  - `AI/environmental_affordances_config.json`: `max_affordances`: 2048 -> **4096**; `storm_shelter_rain_threshold`: 0.45 -> **0.3**; `storm_shelter_priority`: 1.85 -> **2.6**
  - `AI/smart_objects_config.json`: `max_slots`: 2048 -> **4096**; `storm_shelter_threshold`: 0.4 -> **0.3**; `storm_shelter_bonus`: 3.0 -> **4.5**; `exposed_rain_penalty`: 2.5 -> **3.5**
  - `AI/social_memory_config.json`: `max_inhabitants`: 10000 -> **20000**; `max_active_detailed_npcs`: 256 -> **512**; `tier0_radius_m`: 35.0 -> **45.0**; `tier1_radius_m`: 85.0 -> **110.0**; `tier2_radius_m`: 200.0 -> **280.0**; `tier0_update_hz` = 30.0 *(pinned)*; `tier1_update_hz`: 10.0 -> **12.0**; `tier2_update_hz`: 1.0 -> **2.0**; `rumor_share_radius_m`: 12.0 -> **16.0**; `rumor_hop_confidence_decay`: 0.78 -> **0.84**; `rumor_max_hops`: 4 -> **6**; `max_episodic_events_per_npc`: 16 -> **24**; `max_rumors_per_carrier`: 4 -> **6**

#### `Subsystems/AI/TacticalSquad_MctsAndNeural` — Tactical Squad MCTS Lookahead & TinyNeuralAI

- **Path:** `OrraMetal/Engine/Presets/Subsystems/AI/TacticalSquad_MctsAndNeural`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `ai`, `tactical`, `squad`, `mcts`, `neural`, `htn`, `adaptive`
- **Tradeoff Note:** Produces flanking, feints, cover flushing, kickable rubble use, and anti-dogpile token choreography.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/AI/TacticalSquad_MctsAndNeural`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `AI/Frontier/emergent_dialogue_and_campaign_adaptation_config.json`: `campaign_director.dominance_window_encounters`: 40 -> **32**; `campaign_director.thompson_beta_weight`: 0.65 -> **0.75**; `campaign_director.min_exploration_epsilon`: 0.1 -> **0.08**
  - `AI/HTN/trace_config.json`: `default_enabled` = true *(pinned)*; `ring_capacity`: 1024 -> **2048**
  - `AI/HTN/world_state_config.json`: `max_facts`: 512 -> **1024**; `max_relations`: 64 -> **128**; `key_buckets`: 512 -> **1024**
  - `AI/ai_arena_harness_config.json`: `max_simultaneous_attacks`: 2 -> **3**; `max_agents_per_encounter`: 16 -> **24**
  - `AI/archetype_builder_config.json`: `max_archetypes`: 128 -> **256**; `max_world_agents`: 512 -> **1024**
  - `AI/environmental_affordances_config.json`: `shock_avoidance_priority`: 2.6 -> **3.1**; `fire_avoidance_priority`: 2.4 -> **2.9**; `rubble_kick_priority`: 1.65 -> **2.25**; `shadow_ambush_priority`: 1.55 -> **2.1**
  - `AI/pacing_and_response_config.json`: `intensity_rise_rate`: 1.4 -> **1.65**; `sustain_peak_max_sec`: 10.0 -> **12.0**; `peak_reinforcement_cooldown_mult`: 0.9 -> **0.8**; `default_global_bark_cooldown_sec`: 1.25 -> **0.9**
  - `AI/squad_director_config.json`: `difficulty_scale`: 1.0 -> **1.35**; `melee_token_base_capacity`: 2 -> **3**; `ranged_token_base_capacity` = 2 *(pinned)*; `heavy_token_base_capacity`: 1 -> **2**; `token_post_release_cooldown_sec`: 2.0 -> **1.4**; `token_global_reissue_delay_sec`: 0.45 -> **0.3**; `regroup_casualty_ratio`: 0.45 -> **0.55**
  - `AI/tactical_lookahead_config.json`: `max_ply_depth`: 4 -> **6**; `root_parallel_trees`: 16 -> **32**; `iterations_per_root`: 40 -> **80**; `max_mcts_nodes_per_root`: 256 -> **512**; `flank_eval_weight`: 0.15 -> **0.32**; `cover_eval_weight`: 0.05 -> **0.18**; `posture_eval_weight`: 0.75 -> **1.1**
  - `AI/tactical_query_config.json`: `max_candidates`: 512 -> **1024**; `max_cover_segments`: 1024 -> **2048**; `cover_sample_spacing_m`: 1.5 -> **1.0**; `parallel_min_candidates`: 128 -> **64**
  - `AI/tiny_neural_ai_config.json`: `max_shared_policies`: 32 -> **64**; `max_neural_width` = 128 *(pinned)*; `max_gru_hidden_dim`: 32 -> **64**; `footwork_max_radial_delta_m`: 1.8 -> **2.2**; `footwork_max_strafe_mps`: 3.2 -> **3.8**; `prefer_fp16_weights`: false -> **true**
  - `AI/utility_adaptive_ai_config.json`: `habit_ema_alpha`: 0.22 -> **0.3**; `min_observations_for_adaptation`: 3 -> **2**; `full_confidence_observations`: 10 -> **8**; `max_global_adaptation_cap`: 0.65 -> **0.78**; `max_feint_rate`: 0.45 -> **0.58**; `max_delayed_swing_prob`: 0.4 -> **0.52**; `max_flank_bias`: 0.35 -> **0.5**; `max_guard_break_bonus`: 0.45 -> **0.58**

---

### 4.11 Navigation

**Layer 5 — Multi-Radius HPA*, 3D Volumetric SVO, Moving Decks & Flow Fields** — **4 presets** covering **4 engine config modules**.

Tunes multi-radius `MultiRadiusHpaNav` (parkour vault/mantle/beam/ladder off-mesh traversal + flood/ice/oil costs), 3D `VolumetricNavOctree` flight pathfinding, `MovingPlatformAndFlowField` rolling ship decks / gangplanks / NEON multi-layer flow fields, and `DynamicNavMesh` ORCA local avoidance.

> **Stacking Guidance:** Stack `Navigation/RollingShip_MovingDeck` with `Physics/Ocean_RoughStorm_JONSWAP` for naval combat, or `SwarmHorde_NeonFlowField` with `AI/HighDensity_ORCA_Crowd` for pitched battles.

| Preset (`Subsystems/Navigation/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `AerialFlocks_3D_VolumetricSVO` | L5 | 1 | **CPU:** medium (parallel batch 3D A* + 3 string-pull passes); **GPU:** negligible; **Mem:** medium (262,144 Morton SVO nodes) | Large-volume 128 m sparse voxel octree (depth 2..8, 262K nodes) for birds, drones, and aerial predators with steep 72 deg climb / 80 deg dive envelopes, 120 m ceiling, and 3-pass string-pull smoothing. |
| `MultiRadius_CityParkour` | L5 | 2 | **CPU:** medium (512 resident nav tiles + dense parkour off-mesh links); **GPU:** negligible; **Mem:** medium (512 tiles x 512 polys) | Expands multi-radius HPA* urban traversal links: agile vaulting up to 1.5 m, mantling up to 2.8 m, 4.8 m rooftop jump gaps, 12 cm narrow balance beams, 512 resident tiles, and severe flood/black-ice/fire avoidance. |
| `RollingShip_MovingDeck` | L5 | 2 | **CPU:** low (local-frame nav transforms without rebaking); **GPU:** negligible; **Mem:** low | Built for heaving naval vessels, barges, and lifts: 128 moving local-space nav decks, 38 deg storm-roll walkability, forgiving gangplank auto-stitching across swells, and 64x64 deck grid resolution. |
| `SwarmHorde_NeonFlowField` | L5 | 2 | **CPU:** low-medium (NEON-vectorized multi-core sweep); **GPU:** negligible; **Mem:** low-medium (256x256x4 multi-layer cost/vector fields) | Massive 256x256 4-layer height-aware flow field with 48 Dijkstra sweep iterations and aggressive NEON/AllCore parallelization for tens of thousands of simultaneous horde agents. |

#### `Subsystems/Navigation/AerialFlocks_3D_VolumetricSVO` — Aerial Flocks 3D Volumetric SVO Pathfinding

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Navigation/AerialFlocks_3D_VolumetricSVO`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `navigation`, `3d`, `aerial`, `svo`, `octree`, `flight`
- **Tradeoff Note:** Produces natural sweeping 3D trajectories around towers, arches, and rigging cables.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Navigation/AerialFlocks_3D_VolumetricSVO`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Navigation/Frontier/volumetric_nav_octree_config.json`: `root_extent_m`: 64.0 -> **128.0**; `min_depth` = 2 *(pinned)*; `max_depth`: 7 -> **8**; `max_nodes`: 131072 -> **262144**; `heuristic_weight`: 1.25 -> **1.15**; `climb_cost_multiplier`: 1.15 -> **1.08**; `dive_cost_multiplier`: 1.02 -> **0.96**; `default_agent_radius_m`: 0.35 -> **0.25**; `default_max_climb_angle_deg`: 55.0 -> **72.0**; `default_max_dive_angle_deg`: 65.0 -> **80.0**; `default_min_altitude_m`: 0.25 -> **0.4**; `default_max_altitude_m`: 60.0 -> **120.0**; `string_pull_relax_passes`: 1 -> **3**; `max_los_steps`: 512 -> **1024**; `parallel_min_batch_queries`: 16 -> **8**

#### `Subsystems/Navigation/MultiRadius_CityParkour` — Multi-Radius City Parkour HPA* Navigation

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Navigation/MultiRadius_CityParkour`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `navigation`, `parkour`, `hpa`, `multi-radius`, `urban`, `off-mesh`
- **Tradeoff Note:** Enables agile rooftop pursuers and multi-size agents (small scouts to large brutes) to route intelligently.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Navigation/MultiRadius_CityParkour`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Navigation/Frontier/multi_radius_hpa_nav_config.json`: `max_resident_tiles`: 256 -> **512**; `max_polys_per_tile`: 256 -> **512**; `query_corridor_capacity`: 1024 -> **2048**; `direct_detailed_max_dist_m`: 128.0 -> **192.0**; `near_field_refine_radius_m`: 128.0 -> **192.0**; `min_vault_height_m`: 0.55 -> **0.45**; `max_vault_height_m`: 1.35 -> **1.5**; `max_vault_thickness_m`: 1.1 -> **1.35**; `min_mantle_height_m`: 0.9 -> **0.8**; `max_mantle_height_m`: 2.4 -> **2.8**; `mantle_reach_m`: 1.25 -> **1.45**; `max_ledge_drop_height_m`: 4.5 -> **5.5**; `max_ladder_height_m`: 12.0 -> **18.0**; `max_jump_gap_m`: 4.0 -> **4.8**; `min_beam_width_m`: 0.15 -> **0.12**; `flood_cost_per_meter`: 4.0 -> **6.0**; `black_ice_cost_multiplier`: 2.25 -> **3.2**; `burning_oil_cost_multiplier`: 12.0 -> **18.0**
  - `Navigation/dynamic_nav_mesh_config.json`: `tiles_x`: 4 -> **8**; `tiles_y`: 4 -> **8**; `default_agent_max_speed_mps`: 3.2 -> **4.8**

#### `Subsystems/Navigation/RollingShip_MovingDeck` — Rolling Ship Decks & Dynamic Gangplank Docking

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Navigation/RollingShip_MovingDeck`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `navigation`, `moving-platform`, `ship`, `gangplank`, `naval`
- **Tradeoff Note:** Allows AI and crowds to seamlessly board and disembark pitching ferries and rolling harbor barges.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Navigation/RollingShip_MovingDeck`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Navigation/Frontier/moving_platform_and_flow_field_config.json`: `max_platforms`: 64 -> **128**; `deck_build_grid_dim`: 32 -> **64**; `max_polys_per_deck`: 128 -> **256**; `max_walkable_tilt_deg`: 28.0 -> **38.0**; `gangplank_connect_dist_m`: 1.35 -> **1.75**; `gangplank_disconnect_dist_m`: 1.85 -> **2.45**; `gangplank_max_height_delta_m`: 0.65 -> **1.05**; `gangplank_max_platform_speed_mps`: 0.45 -> **0.95**; `gangplank_min_alignment_cos`: 0.7 -> **0.55**; `disembark_snap_dist_m`: 0.35 -> **0.55**
  - `Navigation/dynamic_nav_mesh_config.json`: `default_time_horizon_sec`: 2.5 -> **1.8**

#### `Subsystems/Navigation/SwarmHorde_NeonFlowField` — Swarm Horde NEON Multi-Layer Flow Field

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Navigation/SwarmHorde_NeonFlowField`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `navigation`, `flow-field`, `horde`, `swarm`, `neon`
- **Tradeoff Note:** Replaces per-agent A* with O(1) bilinear flow-field lookups across bridges and multi-story walkways.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Navigation/SwarmHorde_NeonFlowField`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Navigation/Frontier/moving_platform_and_flow_field_config.json`: `default_flow_grid_width`: 64 -> **256**; `default_flow_grid_height`: 64 -> **256**; `default_flow_cell_size_m`: 1.0 -> **0.75**; `default_flow_layers`: 1 -> **4**; `flow_max_sweep_iterations`: 24 -> **48**; `flow_parallel_min_cells`: 8192 -> **2048**; `flow_parallel_min_agents`: 128 -> **64**
  - `Navigation/dynamic_nav_mesh_config.json`: `orca_cell_size_m`: 3.0 -> **2.0**; `default_agent_radius_m`: 0.4 -> **0.32**; `default_agent_max_speed_mps`: 3.2 -> **4.2**; `default_neighbor_dist_m`: 6.0 -> **4.5**; `default_max_neighbors`: 16 -> **24**

---

### 4.12 Combat

**Layer 5 — Action Timelines, Posture/Clash, Damage Physics & Part Breaking** — **4 presets** covering **5 engine config modules**.

Controls `ActionTimeline` frame cadence, swept blade substeps, input buffer & motion warping, `PostureAndClash` deflect/parry/clash/riposte windows, `DamageModel` physical weapon/armor/footing solvers, `PartBreakSystem` weakpoint/detachment mechanics, and `CombatInspector` frame-data auditing.

> **Stacking Guidance:** Match `Combat/PrecisionFencing_TightParry` with `Interactive/Input_TightCombatBuffer` and `Animation/SnappyCombat_MotionWarping` for crisp 120 Hz dueling.

| Preset (`Subsystems/Combat/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `HeavyPosture_BreakAndClash` | L5 | 3 | **CPU:** negligible; **GPU:** negligible; **Mem:** negligible | Deliberate high-posture duels inspired by posture-break and weapon-clash action games: 140 posture / 95 poise pools, wider 90 ms clash window, 2.8x hyper-armor, punishing 2.1 s guard-break staggers, and heavy impact recoil. |
| `MonsterHunt_MultiPartBreak` | L5 | 3 | **CPU:** low (parallel batch chunk=8); **GPU:** negligible; **Mem:** low (512 assemblies x 32 parts) | Scales part-break tracking to 512 assemblies x 32 breakable parts with 80% armored shell absorption until fractured, 2.75x exposed weakpoint payoff, and energetic 4.2 m/s part ejection. |
| `PrecisionFencing_TightParry` | L5 | 4 | **CPU:** low (12 swept blade substeps); **GPU:** negligible; **Mem:** low (expanded 480-frame inspector ring) | 120 Hz dueling cadence with 40 ms perfect deflect / 95 ms timed parry windows, 12-substep swept blade collision, tight 0.11 s input buffer, restrained motion warp, and lethal 2.8x ripostes. |
| `StylizedAction_GenerousCancel` | L5 | 3 | **CPU:** negligible; **GPU:** negligible; **Mem:** negligible | Fluid high-tempo character-action feel: generous 0.24 s input buffer, 4-frame hit-confirm cancel bonuses, wide 320 cm target warp & 1.55x stride stretch, forgiving 75 ms deflect / 165 ms parry, and punchy hitstop. |

#### `Subsystems/Combat/HeavyPosture_BreakAndClash` — Heavy Posture Break & Blade Clash Duels

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Combat/HeavyPosture_BreakAndClash`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `combat`, `posture`, `clash`, `heavy`, `guard-break`, `poise`
- **Tradeoff Note:** Emphasizes stamina/posture attrition, dramatic blade-on-blade clashes, and weighty armored trades.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Combat/HeavyPosture_BreakAndClash`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Combat/action_timeline_config.json`: `default_input_buffer_sec`: 0.16 -> **0.18**; `default_max_warp_distance_cm`: 240.0 -> **220.0**
  - `Combat/damage_model_config.json`: `solver.perfect_deflect_window_sec`: 0.055 -> **0.06**; `solver.timed_parry_window_sec`: 0.125 -> **0.135**; `solver.attacker_wall_rebound_cm`: 275.0 -> **320.0**; `solver.defender_back_wall_crush_cm`: 28.0 -> **36.0**; `stylization_presets.cinematic_action.hitstop_scale`: 1.65 -> **1.85**; `stylization_presets.cinematic_action.parry_spark_yield`: 1.9 -> **2.3**; `stylization_presets.cinematic_action.parry_arc_shockwave`: 1.6 -> **1.9**; `stylization_presets.cinematic_action.camera_shake_scale`: 1.4 -> **1.6**
  - `Combat/posture_and_clash_config.json`: `default_max_posture`: 100.0 -> **140.0**; `default_max_poise`: 60.0 -> **95.0**; `base_posture_regen_per_sec`: 14.0 -> **10.0**; `posture_regen_delay_sec`: 0.85 -> **1.15**; `guard_hold_regen_scale`: 0.35 -> **0.25**; `fatigued_regen_scale`: 0.45 -> **0.32**; `poise_regen_per_sec`: 18.0 -> **12.0**; `perfect_deflect_window_sec`: 0.055 -> **0.06**; `timed_parry_window_sec`: 0.125 -> **0.135**; `clash_simultaneity_window_sec`: 0.065 -> **0.09**; `guard_break_stagger_sec`: 1.65 -> **2.1**; `riposte_window_sec`: 1.4 -> **1.75**; `riposte_damage_multiplier`: 2.4 -> **2.6**; `hyper_armor_poise_multiplier`: 2.2 -> **2.8**; `deflect_posture_transfer_scale`: 1.35 -> **1.65**; `hitstop_max_duration_sec`: 0.22 -> **0.26**; `ragdoll_recoil_impulse_scale`: 1.0 -> **1.35**

#### `Subsystems/Combat/MonsterHunt_MultiPartBreak` — Monster Hunt Multi-Part Break & Detachment

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Combat/MonsterHunt_MultiPartBreak`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `combat`, `monster-hunt`, `part-break`, `weakpoint`, `dismemberment`
- **Tradeoff Note:** Encourages targeted strikes to crack carapaces, sever tails/horns, and expose vulnerable inner tissue.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Combat/MonsterHunt_MultiPartBreak`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Combat/combat_inspector_config.json`: `max_hurtboxes_per_frame`: 8 -> **16**; `max_detached_parts_per_frame`: 4 -> **12**; `audit_max_dps_ceiling`: 350.0 -> **550.0**
  - `Combat/damage_model_config.json`: `solver.default_defender_mass_kg`: 62.0 -> **180.0**; `solver.default_base_of_support_radius_m`: 0.24 -> **0.55**; `solver.default_lethal_trauma_threshold`: 140.0 -> **260.0**
  - `Combat/part_break_system_config.json`: `max_assemblies`: 256 -> **512**; `max_parts_per_assembly`: 16 -> **32**; `default_weakpoint_multiplier`: 2.25 -> **2.75**; `default_armor_absorption_ratio`: 0.72 -> **0.8**; `default_detach_eject_speed_mps`: 2.8 -> **4.2**; `default_detach_spin_rad_s`: 5.5 -> **8.5**; `fracture_wear_threshold_01`: 0.5 -> **0.42**; `parallel_batch_min_chunk`: 16 -> **8**

#### `Subsystems/Combat/PrecisionFencing_TightParry` — Precision Fencing & Razor-Tight Parry

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Combat/PrecisionFencing_TightParry`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `combat`, `fencing`, `parry`, `duel`, `120hz`, `precision`
- **Tradeoff Note:** Rewards disciplined spacing, clean footwork, and frame-accurate blade deflection over button mashing.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Combat/PrecisionFencing_TightParry`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Combat/action_timeline_config.json`: `nominal_fps`: 60 -> **120**; `default_sweep_substeps`: 8 -> **12**; `default_input_buffer_sec`: 0.16 -> **0.11**; `default_max_stride_stretch`: 1.35 -> **1.18**; `default_min_stride_scale`: 0.55 -> **0.72**; `default_max_warp_distance_cm`: 240.0 -> **160.0**; `default_hit_confirm_cancel_bonus_frames`: 2.0 -> **1.0**
  - `Combat/combat_inspector_config.json`: `ring_capacity_frames`: 240 -> **480**; `audit_min_parry_frames`: 3 -> **4**; `audit_max_safe_warp_stretch`: 1.65 -> **1.3**
  - `Combat/damage_model_config.json`: `solver.perfect_deflect_window_sec`: 0.055 -> **0.04**; `solver.timed_parry_window_sec`: 0.125 -> **0.095**; `solver.default_global_damage_scale`: 1.0 -> **1.15**; `stylization_presets.realism_default.hitstop_scale`: 1.0 -> **0.85**; `stylization_presets.realism_default.parry_spark_yield`: 1.0 -> **1.2**
  - `Combat/posture_and_clash_config.json`: `base_posture_regen_per_sec`: 14.0 -> **16.0**; `posture_regen_delay_sec`: 0.85 -> **0.7**; `perfect_deflect_window_sec`: 0.055 -> **0.04**; `timed_parry_window_sec`: 0.125 -> **0.095**; `clash_simultaneity_window_sec`: 0.065 -> **0.05**; `guard_break_stagger_sec`: 1.65 -> **1.45**; `riposte_window_sec`: 1.4 -> **1.25**; `riposte_damage_multiplier`: 2.4 -> **2.8**; `deflect_posture_transfer_scale`: 1.35 -> **1.55**; `hitstop_max_duration_sec`: 0.22 -> **0.14**

#### `Subsystems/Combat/StylizedAction_GenerousCancel` — Stylized Character-Action Generous Cancel

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Combat/StylizedAction_GenerousCancel`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `combat`, `stylized`, `character-action`, `cancel`, `generous-buffer`
- **Tradeoff Note:** Prioritizes expressive combo flow, gap closing, and dramatic kinetic feedback.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Combat/StylizedAction_GenerousCancel`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Combat/action_timeline_config.json`: `default_input_buffer_sec`: 0.16 -> **0.24**; `default_max_stride_stretch`: 1.35 -> **1.55**; `default_min_stride_scale`: 0.55 -> **0.45**; `default_max_warp_yaw_rate_rad_s`: 9.0 -> **14.0**; `default_max_warp_distance_cm`: 240.0 -> **320.0**; `default_hit_confirm_cancel_bonus_frames`: 2.0 -> **4.0**; `max_combo_branches_per_move`: 12 -> **24**; `max_buffered_inputs`: 8 -> **16**
  - `Combat/damage_model_config.json`: `solver.perfect_deflect_window_sec`: 0.055 -> **0.075**; `solver.timed_parry_window_sec`: 0.125 -> **0.165**; `stylization_presets.stylized_anime.hitstop_scale`: 2.8 -> **3.0**; `stylization_presets.stylized_anime.parry_spark_yield`: 3.6 -> **4.0**
  - `Combat/posture_and_clash_config.json`: `perfect_deflect_window_sec`: 0.055 -> **0.075**; `timed_parry_window_sec`: 0.125 -> **0.165**; `clash_simultaneity_window_sec`: 0.065 -> **0.085**; `hitstop_min_time_scale`: 0.04 -> **0.025**; `hitstop_max_duration_sec`: 0.22 -> **0.3**; `ragdoll_recoil_impulse_scale`: 1.0 -> **1.65**

---

### 4.13 Audio

**Layer 5 — 3rd-Order HOA HRTF, RT Acoustics, Portals & Procedural Foley** — **4 presets** covering **9 engine config modules**.

Covers all 9 audio modules: `HrtfAmbisonics` 3rd-order binaural HRIR decoding, `HardwareRtAcoustics` raytraced early reflections, `AcousticPropagation` portal/diffraction graph, `PartitionedConvolutionAndVocalSynth` zero-latency FFT IR + formant exertion vocals, `ProceduralFoley` Strouhal blade whistles / Minnaert raindrops / surface scrapes, `AudioDspGraph`, `DynamicMixAndMusic` HDR LUFS mixing, `SpatialAudioEngine`, and `AudioStreamDecoder`.

> **Stacking Guidance:** Stack `BinauralHeadphones_Hrtf3rdOrder` with `Cathedral_RichAcousticPortals` or `TactileProcedural_FoleyFocus` — each preset targets complementary audio parameters.

| Preset (`Subsystems/Audio/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `BinauralHeadphones_Hrtf3rdOrder` | L5 | 4 | **CPU:** low-medium (64-tap HRIR convolution + 64 physical voices); **GPU:** low (4096-ray hardware RT acoustics); **Mem:** low | Reference headphone spatialization using 3rd-order Ambisonics (16 channels), 64-tap HRIR pinna filtering, Max-rE decoding, near-field ILD boost, 64 physical voices, and hardware RT early reflections. |
| `Cathedral_RichAcousticPortals` | L5 | 5 | **CPU:** medium (768-partition FFT convolution + 8-hop portal graph); **GPU:** medium (8,192 6-bounce RT acoustic rays); **Mem:** low-medium (4s partitioned IR buffers + 16K DSP delay lines) | Monumental reverberant architecture: 8,192 hardware RT rays, 6 bounces, 128 acoustic portals (8 hops), 4.0 s zero-latency partitioned convolution IR (768 partitions), and 2,400 m^3 stone nave volume. |
| `Stealth_HighDiffractionCues` | L5 | 5 | **CPU:** low-medium (32 diffraction probes + 32 streaming voices); **GPU:** low; **Mem:** low | Maximizes around-the-corner footstep and voice intelligibility: 32 diffraction probes, capped 18 dB diffraction loss, wide 42 dB HDR dynamic window, crisp dialogue sidechain ducking, and 32 low-latency stream decoders. |
| `TactileProcedural_FoleyFocus` | L5 | 4 | **CPU:** low-medium (64 raindrop resonators + 32 formant vocal voices); **GPU:** negligible; **Mem:** very low (zero sample RAM for procedural foley) | Spotlights physics-synthesized audio: 64 Minnaert raindrop voices, crisp Q=18 Strouhal blade-whistle resonances, boosted metal/stone scrape asperity, and expressive 32-voice formant breathing/exertion vocal synthesis. |

#### `Subsystems/Audio/BinauralHeadphones_Hrtf3rdOrder` — Binaural Headphones 3rd-Order HOA & 64-Tap HRIR

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Audio/BinauralHeadphones_Hrtf3rdOrder`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `audio`, `binaural`, `headphones`, `hrtf`, `ambisonics`, `3rd-order`
- **Tradeoff Note:** Delivers pinpoint front/back and elevation cues on studio headphones and AirPods Max.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Audio/BinauralHeadphones_Hrtf3rdOrder`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Audio/Frontier/hardware_rt_acoustics_config.json`: `ray_count` = 4096 *(pinned)*; `max_bounces` = 4 *(pinned)*; `max_early_taps` = 64 *(pinned)*
  - `Audio/dynamic_mix_and_music_config.json`: `max_physical_psycho_voices`: 16 -> **32**; `max_psycho_voices`: 64 -> **128**; `target_integrated_lufs` = -14.0 *(pinned)*; `limiter_ceiling_dbtp` = -1.0 *(pinned)*
  - `Audio/hrtf_ambisonics_config.json`: `default_order` = 3 *(pinned)*; `hrir_taps`: 48 -> **64**; `pinna_notch_depth_db`: 11.0 -> **12.5**; `front_back_contrast_db`: 7.5 -> **9.0**; `overhead_boost_db`: 5.5 -> **6.5**; `head_shadow_max_db`: 14.0 -> **15.5**; `use_max_re_weights` = true *(pinned)*; `enable_near_field_ild_boost` = true *(pinned)*
  - `Audio/spatial_audio_engine_config.json`: `max_physical_voices`: 32 -> **64**; `max_total_voices`: 128 -> **256**; `command_ring_capacity`: 256 -> **512**

#### `Subsystems/Audio/Cathedral_RichAcousticPortals` — Cathedral Rich Acoustic Portals & 4s Partitioned Convolution

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Audio/Cathedral_RichAcousticPortals`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `audio`, `cathedral`, `reverb`, `portals`, `convolution`, `rt-acoustics`
- **Tradeoff Note:** Creates lush, physically accurate nave tails and doorway coupling between side chapels and halls.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Audio/Cathedral_RichAcousticPortals`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Audio/Frontier/hardware_rt_acoustics_config.json`: `ray_count`: 4096 -> **8192**; `max_bounces`: 4 -> **6**; `max_early_taps`: 64 -> **96**; `max_ray_distance_m`: 120.0 -> **180.0**; `early_reflection_window_ms`: 80.0 -> **120.0**; `rir_duration_sec`: 2.0 -> **4.0**; `rir_echogram_bins`: 128 -> **256**
  - `Audio/Frontier/partitioned_convolution_and_vocal_synth_config.json`: `max_ir_seconds`: 2.0 -> **4.0**; `max_partitions`: 384 -> **768**; `crossfade_samples`: 512 -> **1024**; `convolution_wet_gain`: 1.0 -> **1.15**
  - `Audio/acoustic_propagation_config.json`: `max_reflection_bounces`: 3 -> **6**; `reflection_ray_count`: 48 -> **128**; `rt60_probe_ray_count`: 96 -> **192**; `max_early_taps`: 12 -> **32**; `max_portal_hops`: 4 -> **8**; `max_acoustic_portals`: 64 -> **128**; `max_reverb_override_zones`: 32 -> **64**; `max_ray_distance_m`: 65.0 -> **140.0**; `default_room_volume_m3`: 180.0 -> **2400.0**; `default_wet_gain_scale`: 0.45 -> **0.68**; `max_rt60_sec`: 10.0 -> **12.0**
  - `Audio/audio_dsp_graph_config.json`: `max_nodes_per_graph`: 128 -> **256**; `max_delay_line_samples`: 8192 -> **16384**
  - `Audio/spatial_audio_engine_config.json`: `default_room_volume_m3`: 220.0 -> **2400.0**; `default_room_absorption`: 0.35 -> **0.14**; `default_reverb_wet_mix`: 0.25 -> **0.42**; `default_reverb_predelay_ms`: 8.0 -> **18.0**

#### `Subsystems/Audio/Stealth_HighDiffractionCues` — Stealth High-Diffraction Gameplay Cues

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Audio/Stealth_HighDiffractionCues`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `audio`, `stealth`, `diffraction`, `cues`, `hdr-mix`, `dialogue`
- **Tradeoff Note:** Prevents distant or occluded footsteps from vanishing behind walls while keeping explosive transients controlled.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Audio/Stealth_HighDiffractionCues`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Audio/Frontier/hardware_rt_acoustics_config.json`: `diffraction_probe_count`: 16 -> **32**; `diffraction_probe_radius_m`: 1.75 -> **2.4**; `max_diffraction_loss_db`: 28.0 -> **18.0**
  - `Audio/acoustic_propagation_config.json`: `edge_probe_min_radius_cm`: 55.0 -> **40.0**; `edge_probe_max_radius_cm`: 260.0 -> **340.0**; `max_diffraction_loss_db`: 26.0 -> **18.0**; `default_wet_gain_scale`: 0.45 -> **0.32**
  - `Audio/audio_stream_decoder_config.json`: `max_streaming_voices`: 16 -> **32**; `resident_head_duration_ms`: 85 -> **110**; `spsc_ring_blocks`: 16 -> **32**; `io_prefetch_low_watermark_blocks`: 6 -> **10**; `default_codec` = ima_adpcm_4bit *(pinned)*
  - `Audio/dynamic_mix_and_music_config.json`: `hdr_window_range_db`: 32.0 -> **42.0**; `hdr_attack_ms`: 6.0 -> **4.0**; `hdr_release_ms`: 850.0 -> **600.0**; `dialogue_mid_duck_db`: 9.0 -> **12.0**; `masking_margin_db`: 12.0 -> **9.0**
  - `Audio/spatial_audio_engine_config.json`: `diffraction_probe_radius_cm`: 110.0 -> **160.0**; `default_reverb_wet_mix`: 0.25 -> **0.18**

#### `Subsystems/Audio/TactileProcedural_FoleyFocus` — Tactile Procedural Foley & Exertion Vocal Synth

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Audio/TactileProcedural_FoleyFocus`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `audio`, `foley`, `procedural`, `blade-whistle`, `vocal-synth`, `raindrops`
- **Tradeoff Note:** Makes every blade draw, armor scrape, puddle step, and heavy breath physically responsive to impact speed and fatigue.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Audio/TactileProcedural_FoleyFocus`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Audio/Frontier/partitioned_convolution_and_vocal_synth_config.json`: `max_vocal_voices`: 16 -> **32**; `exertion_pitch_boost_hz`: 45.0 -> **58.0**; `fatigue_jitter_ratio`: 0.018 -> **0.026**; `aspiration_noise_gain`: 0.42 -> **0.54**; `param_slew_time_ms`: 8.0 -> **6.0**; `vocal_master_gain`: 0.85 -> **0.95**
  - `Audio/audio_dsp_graph_config.json`: `default_soft_clip_drive`: 1.5 -> **1.75**
  - `Audio/dynamic_mix_and_music_config.json`: `sidechain_duck_max_db`: 18.0 -> **14.0**
  - `Audio/procedural_foley_config.json`: `max_raindrop_voices`: 16 -> **64**; `aero_whistle_q`: 14.0 -> **18.5**; `aero_turbulence_mix`: 0.28 -> **0.36**; `scrape_asperity_scale`: 1.0 -> **1.35**; `scrape_force_gain_scale`: 0.045 -> **0.068**; `minnaert_chirp_rate_per_sec`: 18.0 -> **22.0**

---

### 4.14 Rigging

**Layer 3 & 5 — Anatomical Skeletons, 12-Weight GPU Skinning, Neural Tissue & FACS** — **3 presets** covering **10 engine config modules**.

Covers all 10 rigging modules: `GpuSkinningAndMicroDeform` (4- to 12-weight DQS, self-contact bulge, edge-strain wrinkles), `AnatomicalSkeletonRig` (scapulohumeral glide, rib breathing, foot windlass arch), `FullBodyIK`, `NeuralTissueDeformer`, `PoweredAnimationRig` (RK4/Euler), `RbfCorrectives`, `ControlRig`, `Retargeter`, `AutoRigBuilder`, and `FacialRigSystem` (up to 96 AU FACS + micro-saccades).

> **Stacking Guidance:** Pair `HeroAnatomical_12Weights_400Bones` with `Cooker/HeroAsset_12Weights_Unbounded` during asset cooking so the cooker admits all 12 bone influences.

| Preset (`Subsystems/Rigging/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `FacialCloseUp_96AU_FACS` | L3 | 3 | **CPU:** low (96 AU channels + 128 combo rules); **GPU:** low-medium (12-weight facial skinning + strain wrinkle maps); **Mem:** low | Cinema portrait facial solver: 96 FACS action units, 128 combo corrective rules, 48 Hz AU smoothing, realistic sticky-lip break dynamics, high-gain eyelid gaze coupling, micro-saccades, and sensitive skin wrinkle compression. |
| `FastCrowd_4Weights_Lean` | L5 | 6 | **CPU:** very low (4-iter IK, 64 RBF poses, 4-substep Euler); **GPU:** very low (4-weight skinning without micro-deform passes); **Mem:** very low (compact bone palettes and 64 KiB tissue budget) | High-throughput background NPC rigging: 4 bone influences, 128 bones, disabled self-contact and wrinkle shaders, 4-iter fast IK, compact 64 KiB neural deformer budget, and 4-substep Euler powered rig. |
| `HeroAnatomical_12Weights_400Bones` | L5 | 9 | **CPU:** medium-high (24-iter IK + 12-substep RK4 powered rig + 1024 RBF poses); **GPU:** medium (12-weight DQS skinning + self-contact + strain wrinkles); **Mem:** medium (512 KiB neural tissue budget + 1024 RBF pose tables) | Uncompromised hero-character deformation: 12 skin weights, 512 bones, 24-iter full-body IK, 64-mode Neural Tissue Deformer, 12-substep RK4 Powered Animation Rig, 1,024 RBF corrective poses, self-contact bulge, and edge-strain wrinkles. |

#### `Subsystems/Rigging/FacialCloseUp_96AU_FACS` — Facial Close-Up 96-AU FACS & Micro-Saccades

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Rigging/FacialCloseUp_96AU_FACS`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `rigging`, `facial`, `facs`, `96-au`, `closeup`, `eyes`, `lips`
- **Tradeoff Note:** Essential for tight dialogues, resting-performance close-ups, and nuanced gaze/blink/lip-seal fidelity.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Rigging/FacialCloseUp_96AU_FACS`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Rigging/Frontier/anatomical_skeleton_rig_config.json`: `breath_rib_lateral_cm`: 1.1 -> **1.25**; `breath_sternum_anterior_cm`: 0.9 -> **1.05**
  - `Rigging/Frontier/facial_rig_system_config.json`: `au_channel_count`: 48 -> **96**; `max_combo_rules`: 64 -> **128**; `au_smooth_rate_hz`: 28.0 -> **48.0**; `cheek_squint_lower_lid_coupling`: 0.68 -> **0.76**; `lip_seal_engage_threshold`: 0.55 -> **0.5**; `sticky_lip_break_jaw_open`: 0.24 -> **0.28**; `saccade_overshoot_ratio`: 0.06 -> **0.075**; `vor_gain`: 0.92 -> **0.96**; `upper_lid_pitch_track_gain`: 0.88 -> **0.92**; `lower_lid_pitch_track_gain`: 0.52 -> **0.58**; `sclera_min_clearance_deg`: 4.0 -> **3.5**; `brow_gaze_coupling`: 0.28 -> **0.34**; `micro_saccade_max_deg`: 2.2 -> **2.6**; `nostril_speech_flare_gain`: 0.35 -> **0.42**
  - `Rigging/Frontier/gpu_skinning_and_micro_deform_config.json`: `max_bone_influences`: 8 -> **12**; `wrinkle_compress_range`: 0.18 -> **0.14**; `wrinkle_stretch_range`: 0.22 -> **0.18**; `enable_edge_strain_wrinkles` = true *(pinned)*

#### `Subsystems/Rigging/FastCrowd_4Weights_Lean` — Fast Crowd 4-Weight Lean Rigging

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Rigging/FastCrowd_4Weights_Lean`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `rigging`, `crowd`, `4-weights`, `lean`, `lod`
- **Tradeoff Note:** Designed for background crowds and distant LOD tiers where 12-weight hero deformation is invisible.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Rigging/FastCrowd_4Weights_Lean`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Rigging/Frontier/gpu_skinning_and_micro_deform_config.json`: `max_bones`: 512 -> **128**; `max_bone_influences`: 8 -> **4**; `max_contact_pairs`: 64 -> **16**; `max_rbf_targets`: 256 -> **64**; `default_dqs_blend`: 1.0 -> **0.0**; `enable_multi_segment_twist`: true -> **false**; `enable_self_contact`: true -> **false**; `enable_edge_strain_wrinkles`: true -> **false**
  - `Rigging/Frontier/neural_tissue_deformer_config.json`: `default_hidden1_dim`: 48 -> **24**; `default_hidden2_dim`: 48 -> **24**; `default_pca_modes`: 12 -> **6**; `max_memory_budget_bytes`: 262144 -> **65536**; `default_global_blend`: 1.0 -> **0.0**
  - `Rigging/Frontier/powered_animation_rig_config.json`: `substeps_per_frame`: 8 -> **4**; `use_rk4_integrator` = false *(pinned)*
  - `Rigging/control_rig_config.json`: `max_instructions`: 256 -> **96**; `max_spring_slots`: 64 -> **16**
  - `Rigging/full_body_ik_config.json`: `max_iterations`: 16 -> **4**; `position_tolerance_cm`: 0.05 -> **0.25**; `fabrik_warmstart_iterations`: 4 -> **2**; `enable_shoulder_coupling`: true -> **false**
  - `Rigging/rbf_correctives_config.json`: `max_poses`: 512 -> **64**; `max_drivers`: 128 -> **32**; `max_targets`: 512 -> **64**; `renormalize_normals`: true -> **false**

#### `Subsystems/Rigging/HeroAnatomical_12Weights_400Bones` — Hero Anatomical 12-Weight 512-Bone Film Rig

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Rigging/HeroAnatomical_12Weights_400Bones`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `rigging`, `hero`, `12-weights`, `anatomical`, `neural-tissue`, `rbf`, `dqs`
- **Tradeoff Note:** Preserves delicate clavicle/scapula glide, rib-cage breathing, demi-pointe windlass arches, and finger DIP/PIP coupling.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Rigging/HeroAnatomical_12Weights_400Bones`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Rigging/Frontier/anatomical_skeleton_rig_config.json`: `ellipsoid_newton_iters`: 8 -> **12**; `breath_exertion_gain`: 1.35 -> **1.45**; `max_demi_pointe_deg`: 72.0 -> **75.0**
  - `Rigging/Frontier/auto_rig_builder_config.json`: `max_bones_per_rig` = 512 *(pinned)*; `rom_audit_ring_segments`: 32 -> **48**; `min_volume_det`: 0.7 -> **0.78**; `max_self_intersection_cm`: 0.08 -> **0.05**; `rom_sweep_substeps`: 8 -> **12**
  - `Rigging/Frontier/gpu_skinning_and_micro_deform_config.json`: `max_bones` = 512 *(pinned)*; `max_bone_influences`: 8 -> **12**; `max_contact_pairs`: 64 -> **128**; `max_rbf_targets`: 256 -> **512**; `default_dqs_blend` = 1.0 *(pinned)*; `enable_multi_segment_twist` = true *(pinned)*; `enable_self_contact` = true *(pinned)*; `enable_edge_strain_wrinkles` = true *(pinned)*
  - `Rigging/Frontier/neural_tissue_deformer_config.json`: `max_hidden_dim`: 128 -> **192**; `max_pca_modes` = 64 *(pinned)*; `default_hidden1_dim`: 48 -> **64**; `default_hidden2_dim`: 48 -> **64**; `default_pca_modes`: 12 -> **24**; `max_memory_budget_bytes`: 262144 -> **524288**; `use_neon_acceleration` = true *(pinned)*
  - `Rigging/Frontier/powered_animation_rig_config.json`: `substeps_per_frame`: 8 -> **12**; `default_gravity_comp_weight`: 0.85 -> **0.92**; `use_rk4_integrator`: false -> **true**
  - `Rigging/control_rig_config.json`: `max_instructions`: 256 -> **512**; `max_spring_slots`: 64 -> **128**
  - `Rigging/full_body_ik_config.json`: `max_iterations`: 16 -> **24**; `position_tolerance_cm`: 0.05 -> **0.02**; `rotation_tolerance_rad`: 0.005 -> **0.002**; `fabrik_warmstart_iterations`: 4 -> **6**; `com_balance_gain`: 0.65 -> **0.78**; `enable_shoulder_coupling` = true *(pinned)*; `enable_twist_distribution` = true *(pinned)*
  - `Rigging/rbf_correctives_config.json`: `default_kernel` = wendland_c2 *(pinned)*; `default_distance_metric` = quaternion_geodesic *(pinned)*; `max_poses`: 512 -> **1024**; `max_drivers`: 128 -> **256**; `max_targets`: 512 -> **1024**; `renormalize_normals` = true *(pinned)*
  - `Rigging/retargeter_config.json`: `enable_foot_ik_pinning` = true *(pinned)*; `enable_hand_ik_pinning` = true *(pinned)*; `foot_contact_ik_weight`: 1.5 -> **1.75**

---

### 4.15 Animation

**Layer 5 — Motion Matching, Warping, Procedural Modifiers & Crowd Batching** — **3 presets** covering **7 engine config modules**.

Covers all 7 animation modules: `AnimationRuntime` motion matching & inertialization, `LearnedMotionMatching` neural latent stepper, `LocomotionWarping` foot-lock & stride/orientation warp, `SyncedInteractionWarp` vault/mantle/finisher anchors, `ProceduralAnimationModifiers` banking/leaning/breathing, `AnimGraphCompiler`, and `CrowdAnimBatcher` tiered LODs.

> **Stacking Guidance:** Use `FluidLocomotion_MotionMatching` for exploration/narrative traversal, `SnappyCombat_MotionWarping` for melee duels, and `CrowdLod_BatchedAnim` alongside `Rigging/FastCrowd_4Weights_Lean`.

| Preset (`Subsystems/Animation/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `CrowdLod_BatchedAnim` | L5 | 3 | **CPU:** low per agent (30 Hz Tier-1 / 12 Hz Tier-2 decimation); **GPU:** low; **Mem:** low (64 KiB compact motion matching network) | Scales animation evaluation to 4,096 simultaneous agents via tight 10 m / 25 m / 75 m LOD bands, 128 Tier-0 + 512 Tier-1 active slots, 12-bone Tier-1 skeleton reduction, 32-agent parallel chunks, and 64 KiB compact latent networks. |
| `FluidLocomotion_MotionMatching` | L5 | 5 | **CPU:** low-medium (24-dim learned latent + 4-frame reprojection); **GPU:** negligible; **Mem:** low (256 KiB latent motion matching weights) | Graceful weight-transferred locomotion with balanced trajectory/foot matching, smooth 0.20 s inertialization, 24-dim learned latent motion matching, zero-skate foot locking, full spine counter-rotation, and subtle banking. |
| `SnappyCombat_MotionWarping` | L5 | 5 | **CPU:** low; **GPU:** negligible; **Mem:** negligible | Immediate-response combat & traversal animation: 40 ms min switch interval, 90 ms inertialization, trajectory-weighted matching, wide orientation warping, and 16-anchor synced vault/finisher warping. |

#### `Subsystems/Animation/CrowdLod_BatchedAnim` — Tiered Crowd LOD Batched Animation

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Animation/CrowdLod_BatchedAnim`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `animation`, `crowd`, `lod`, `batching`, `4096-agents`
- **Tradeoff Note:** Pairs cleanly with Rigging/FastCrowd_4Weights_Lean and AI/HighDensity_ORCA_Crowd.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Animation/CrowdLod_BatchedAnim`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Animation/Frontier/crowd_anim_batcher_config.json`: `tier0_hero_max_dist_cm`: 1400.0 -> **1000.0**; `tier1_mid_max_dist_cm`: 3500.0 -> **2500.0**; `tier2_crowd_max_dist_cm`: 9000.0 -> **7500.0**; `tier0_max_active_slots`: 64 -> **128**; `tier1_max_active_slots`: 256 -> **512**; `tier1_reduced_bone_count`: 16 -> **12**; `default_agent_capacity`: 1024 -> **4096**; `tier0_update_hz` = 60.0 *(pinned)*; `tier1_update_hz` = 30.0 *(pinned)*; `tier2_update_hz`: 15.0 -> **12.0**; `parallel_chunk_size`: 16 -> **32**
  - `Animation/Frontier/learned_motion_matching_config.json`: `latent_dim`: 16 -> **12**; `projector_hidden_dim`: 64 -> **48**; `stepper_hidden_dim`: 64 -> **48**; `decompressor_hidden_dim`: 96 -> **64**; `max_decoded_bones`: 24 -> **16**; `reproject_interval_frames`: 6 -> **10**; `max_network_budget_bytes`: 131072 -> **65536**
  - `Animation/animation_runtime_config.json`: `min_switch_interval_sec`: 0.08 -> **0.14**

#### `Subsystems/Animation/FluidLocomotion_MotionMatching` — Fluid Locomotion & Learned Motion Matching

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Animation/FluidLocomotion_MotionMatching`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `animation`, `locomotion`, `motion-matching`, `inertialization`, `foot-locking`
- **Tradeoff Note:** Prioritizes grounded pelvis transfer, smooth turns, and zero foot skating over abrupt arcade snapping.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Animation/FluidLocomotion_MotionMatching`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Animation/Frontier/anim_graph_compiler_config.json`: `default_transition_duration_sec`: 0.18 -> **0.2**; `sync_phase_lock_stiffness` = 1.0 *(pinned)*
  - `Animation/Frontier/learned_motion_matching_config.json`: `latent_dim`: 16 -> **24**; `projector_hidden_dim`: 64 -> **96**; `stepper_hidden_dim`: 64 -> **96**; `decompressor_hidden_dim`: 96 -> **128**; `max_decoded_bones`: 24 -> **48**; `reproject_interval_frames`: 6 -> **4**; `reproject_error_threshold`: 0.45 -> **0.32**; `max_network_budget_bytes`: 131072 -> **262144**
  - `Animation/Frontier/locomotion_warping_config.json`: `foot_plant_height_cm`: 3.5 -> **3.0**; `foot_plant_speed_cm_s`: 28.0 -> **24.0**; `lock_blend_in_sec`: 0.03 -> **0.025**; `unlock_blend_out_sec`: 0.08 -> **0.09**; `pelvis_warp_ratio`: 0.9 -> **0.92**; `spine_counter_rotation_ratio` = 1.0 *(pinned)*
  - `Animation/Frontier/procedural_animation_modifiers_config.json`: `trajectory_half_life_sec` = 0.16 *(pinned)*; `facing_half_life_sec` = 0.14 *(pinned)*; `bank_angle_scale`: 1.0 -> **1.1**; `max_bank_angle_deg`: 28.0 -> **24.0**; `accel_lean_scale`: 0.75 -> **0.82**; `breath_rib_expansion_deg`: 2.4 -> **2.8**
  - `Animation/animation_runtime_config.json`: `motion_weights.trajectory_pos`: 1.5 -> **1.6**; `motion_weights.trajectory_facing`: 1.0 -> **1.15**; `motion_weights.foot_pos`: 0.85 -> **1.1**; `motion_weights.foot_vel`: 1.0 -> **1.25**; `motion_weights.hip_vel`: 1.1 -> **1.2**; `min_switch_interval_sec` = 0.08 *(pinned)*; `switch_cost_benefit_ratio`: 0.88 -> **0.86**; `default_inertialize_duration_sec`: 0.18 -> **0.2**; `default_clip_sample_rate_hz` = 60.0 *(pinned)*

#### `Subsystems/Animation/SnappyCombat_MotionWarping` — Snappy Combat Transitions & Synced Interaction Warping

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Animation/SnappyCombat_MotionWarping`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `animation`, `combat`, `motion-warping`, `snappy`, `synced-interaction`
- **Tradeoff Note:** Eliminates sluggish turn-in-place delay during parries, dodges, vaults, and multi-actor takedowns.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Animation/SnappyCombat_MotionWarping`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Animation/Frontier/anim_graph_compiler_config.json`: `max_states`: 32 -> **64**; `max_transitions`: 64 -> **192**; `default_transition_duration_sec`: 0.18 -> **0.08**; `sync_phase_lock_stiffness`: 1.0 -> **0.85**
  - `Animation/Frontier/locomotion_warping_config.json`: `min_stride_scale`: 0.3 -> **0.4**; `max_stride_scale`: 1.6 -> **1.75**; `max_orientation_warp_deg`: 65.0 -> **85.0**; `lock_blend_in_sec`: 0.03 -> **0.02**; `unlock_blend_out_sec`: 0.08 -> **0.05**
  - `Animation/Frontier/procedural_animation_modifiers_config.json`: `trajectory_half_life_sec`: 0.16 -> **0.09**; `facing_half_life_sec`: 0.14 -> **0.08**; `lean_half_life_sec`: 0.12 -> **0.08**
  - `Animation/Frontier/synced_interaction_warp_config.json`: `min_obstacle_height_cm`: 60.0 -> **50.0**; `max_obstacle_height_cm`: 180.0 -> **220.0**; `clearance_margin_cm`: 8.0 -> **10.0**; `contact_ik_lead_in`: 0.08 -> **0.06**; `contact_ik_lead_out`: 0.08 -> **0.06**; `max_warp_anchors`: 8 -> **16**; `max_synced_actors`: 4 -> **8**; `sync_approach_blend_window`: 0.35 -> **0.28**
  - `Animation/animation_runtime_config.json`: `motion_weights.trajectory_pos`: 1.5 -> **2.2**; `motion_weights.trajectory_facing`: 1.0 -> **1.8**; `motion_weights.foot_pos`: 0.85 -> **0.7**; `motion_weights.foot_vel`: 1.0 -> **0.85**; `motion_weights.hip_vel`: 1.1 -> **1.35**; `min_switch_interval_sec`: 0.08 -> **0.04**; `switch_cost_benefit_ratio`: 0.88 -> **0.92**; `default_inertialize_duration_sec`: 0.18 -> **0.09**

---

### 4.16 AnimationModeling

**Layer 5 — Anatomical Wireframe Studio & Animation Modeling Graph** — **2 presets** covering **2 engine config modules**.

Covers `Tools/AnatomicalWireframeStudio` (orthographic true-scale multi-angle blocking panels, silhouette/capsule hoops, motion-arc ribbons, spacing ticks) and `Tools/AnimationModelingGraph` (TCB timing curves, smear stretch, biomechanical foot-slide/hinged-waist/loop-seam defect tolerances).

> **Stacking Guidance:** Use `BalletBlocking_StrictRealism` during anatomical blocking passes and `StylizedAction_SmearAndArcs` to explore reversible smear-frame/arc exaggeration.

| Preset (`Subsystems/AnimationModeling/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `BalletBlocking_StrictRealism` | L5 | 2 | **Frame:** < 0.15 ms GPU wireframe & silhouette rasterization at 1080p; **Mem:** < 14 MiB full 1080p studio target + 0.5 MiB primitive buffer (>= 10x less VRAM than UE 5.9 ControlRig viewport) | True-scale orthographic anatomical wireframe blocking with high-resolution capsule hoops, zero stylization distortion, and strict biomechanical defect tolerances for classical dancer movement review. |
| `StylizedAction_SmearAndArcs` | L5 | 2 | **Frame:** < 0.15 ms GPU wireframe & silhouette rasterization at 1080p; **Mem:** < 14 MiB full 1080p studio target + 0.5 MiB primitive buffer (>= 10x less VRAM than UE 5.9 ControlRig viewport) | Reversible action stylization profile layered on the physical skeleton with bold motion-arc ribbons, pronounced spacing ticks, snappy TCB timing holds, controlled smear stretch, and heroic muscle pop. |

#### `Subsystems/AnimationModeling/BalletBlocking_StrictRealism` — Ballet Blocking — Strict Anatomical Realism

- **Path:** `OrraMetal/Engine/Presets/Subsystems/AnimationModeling/BalletBlocking_StrictRealism`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `animation-blocking`, `ballet`, `strict-realism`, `orthographic`, `biomechanics`
- **Hardware / Budget Notes:** Apple Silicon (M1-M5 Max / Metal 3.1+) — < 0.15 ms GPU wireframe & silhouette rasterization at 1080p; < 14 MiB full 1080p studio target + 0.5 MiB primitive buffer (>= 10x less VRAM than UE 5.9 ControlRig viewport)
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/AnimationModeling/BalletBlocking_StrictRealism`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Tools/anatomical_wireframe_studio_config.json`: `default_ortho_half_height_cm`: 115.0 -> **110.0**; `bone_line_radius_cm`: 0.55 -> **0.48**; `joint_sphere_radius_cm`: 1.45 -> **1.35**; `muscle_fiber_radius_cm`: 0.65 -> **0.6**; `tendon_segment_radius_cm`: 0.48 -> **0.45**; `motion_arc_radius_cm`: 0.45 -> **0.4**; `spacing_tick_length_cm`: 2.2 -> **2.0**; `capsule_ring_segments`: 12 -> **16**; `capsule_stations`: 3 -> **4**; `aa_feather_px`: 1.25 -> **1.15**; `default_silhouette_only` = false *(pinned)*; `default_layer_mask` = 31 *(pinned)*
  - `Tools/animation_modeling_graph_config.json`: `default_tcb_tension` = 0.0 *(pinned)*; `default_tcb_continuity` = 0.0 *(pinned)*; `default_tcb_bias` = 0.0 *(pinned)*; `default_timing_snap_strength` = 0.0 *(pinned)*; `default_arc_exaggeration` = 0.0 *(pinned)*; `default_smear_stretch_factor` = 0.0 *(pinned)*; `default_muscle_pop_gain` = 0.0 *(pinned)*; `foot_contact_height_threshold_cm`: 4.0 -> **3.0**; `foot_slide_max_step_cm`: 0.45 -> **0.25**; `foot_slide_max_speed_cm_per_sec`: 18.0 -> **12.0**; `root_height_pop_max_delta_cm`: 2.2 -> **1.6**; `root_height_pop_max_accel_cm_s2`: 7500.0 -> **6200.0**; `hinged_waist_min_total_bend_deg`: 12.0 -> **10.0**; `hinged_waist_max_share_ratio`: 0.62 -> **0.55**; `hinged_waist_max_single_joint_deg`: 24.0 -> **20.0**; `limb_overstretch_max_ratio`: 0.03 -> **0.015**; `joint_range_tolerance_deg`: 1.5 -> **0.5**; `loop_seam_max_pos_jump_cm`: 2.5 -> **1.5**; `loop_seam_max_rot_jump_deg`: 12.0 -> **8.0**; `mirrored_timing_min_phase_offset_cycles`: 0.08 -> **0.1**

#### `Subsystems/AnimationModeling/StylizedAction_SmearAndArcs` — Stylized Action — Smear Frames & Exaggerated Arcs

- **Path:** `OrraMetal/Engine/Presets/Subsystems/AnimationModeling/StylizedAction_SmearAndArcs`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `animation-modeling`, `stylized`, `smear`, `motion-arcs`, `action`
- **Hardware / Budget Notes:** Apple Silicon (M1-M5 Max / Metal 3.1+) — < 0.15 ms GPU wireframe & silhouette rasterization at 1080p; < 14 MiB full 1080p studio target + 0.5 MiB primitive buffer (>= 10x less VRAM than UE 5.9 ControlRig viewport)
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/AnimationModeling/StylizedAction_SmearAndArcs`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Tools/anatomical_wireframe_studio_config.json`: `bone_line_radius_cm`: 0.55 -> **0.65**; `joint_sphere_radius_cm`: 1.45 -> **1.6**; `muscle_fiber_radius_cm`: 0.65 -> **0.85**; `tendon_segment_radius_cm`: 0.48 -> **0.58**; `motion_arc_radius_cm`: 0.45 -> **0.85**; `spacing_tick_length_cm`: 2.2 -> **3.4**; `capsule_ring_segments` = 12 *(pinned)*; `capsule_stations` = 3 *(pinned)*; `aa_feather_px`: 1.25 -> **1.35**; `default_layer_mask` = 31 *(pinned)*; `palette_silhouette_fg_rgba`: [242, 246, 250, 255] -> **[250, 250, 255, 255]**; `palette_silhouette_bg_rgba`: [10, 16, 24, 255] -> **[6, 10, 16, 255]**
  - `Tools/animation_modeling_graph_config.json`: `default_tcb_tension`: 0.0 -> **0.25**; `default_tcb_continuity`: 0.0 -> **0.1**; `default_tcb_bias` = 0.0 *(pinned)*; `default_timing_snap_strength`: 0.0 -> **0.45**; `default_arc_exaggeration`: 0.0 -> **0.35**; `default_smear_stretch_factor`: 0.0 -> **0.28**; `default_muscle_pop_gain`: 0.0 -> **0.55**; `max_smear_stretch_scale`: 1.45 -> **1.65**; `limb_overstretch_max_ratio`: 0.03 -> **0.12**; `root_height_pop_max_delta_cm`: 2.2 -> **3.2**; `root_height_pop_max_accel_cm_s2`: 7500.0 -> **9800.0**

---

### 4.17 Biomechanics

**Layer 5 — Musculotendon Anatomy, Physiological Exertion & GPU Muscle-Fascia-Skin** — **7 presets** covering **3 engine config modules**.

Covers all 3 biomechanics modules: 240 Hz `MusculotendonAnatomy` Hill-type force-length-velocity + tendon elasticity, `PhysiologyExertion` single-source cardiovascular/VO2/ATP-PCr/lactate/EPOC/thermal/tremor simulation, and `GpuMuscleFasciaSkin` volume-preserving bulge, tendon ridge pop, bone-skin slide, and vascular blush.

> **Stacking Guidance:** Keeps one unified exertion simulation across city, yard, and filmed runs without artificial stamina counters.

| Preset (`Subsystems/Biomechanics/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `BalletDancer_Athletic` | L5 | 3 | **Frame:** < 0.05 ms CPU 240 Hz musculotendon + < 0.005 ms physiology + < 0.15 ms Metal GPU skin deform; **Mem:** ~8.0 MiB GPU VRAM for 65K vertices x 226 compartments (>= 18x smaller than Chaos Flesh) | Trained classical dancer biomechanics grounded in Moltubakk Achilles stiffness (230 N/mm @ 54 kg), Betancourt Leon proportions, high aerobic VO2max, rapid PCr resynthesis, and crisp tendon definition. |
| `EnduranceAthlete_LowFatigue` | L5 | 2 | **CPU:** low (240 Hz standard equilibrium); **GPU:** low; **Mem:** negligible | Tuned for sustained multi-wave traversal and prolonged duels: 66 mL/kg/min VO2 max, rapid 18 s ATP-PCr resynthesis, fast 135 s lactate clearance, higher 0.55 fatigue tremor threshold, and efficient sweat evaporative cooling. |
| `Exhausted_HighTremor_Stressed` | L5 | 3 | **CPU:** negligible; **GPU:** low (heightened tendon pop & vascular blush); **Mem:** negligible | Exaggerates late-encounter physiological strain for gameplay drama and testing: earlier 0.25 tremor onset, stronger 0.14 tremor amplitude, slower lactate/EPOC recovery, elevated vascular blush (1.55x), and prominent tendon ridges under strain. |
| `HeavyArmored_Knight` | L5 | 3 | **Frame:** < 0.06 ms CPU 240 Hz musculotendon + < 0.005 ms physiology + < 0.16 ms Metal GPU skin deform; **Mem:** ~8.0 MiB GPU VRAM for 65K vertices x 226 compartments | Heavy humanoid combatant separating high unladen skeletal muscle mass (88 kg) from carried plate armor load (+25 kg), with high joint co-contraction bracing, elevated heat retention, and robust contact resolution. |
| `Quadruped_Predator` | L5 | 3 | **Frame:** < 0.04 ms CPU 240 Hz musculotendon + < 0.004 ms physiology + < 0.14 ms Metal GPU skin deform; **Mem:** ~8.0 MiB GPU VRAM for 65K vertices x 96-226 compartments | Explosive digitigrade quadruped biomechanics featuring fast-twitch activation kinetics, elastic calcaneal tendon catapult storage, elevated cardiopulmonary ceiling, and high subcutaneous skin glide mobility. |
| `Stylized_Exaggerated` | L5 | 3 | **Frame:** < 0.05 ms CPU 240 Hz musculotendon + < 0.005 ms physiology + < 0.15 ms Metal GPU skin deform; **Mem:** ~8.0 MiB GPU VRAM for 65K vertices x 226 compartments (identical memory footprint) | Reversible artistic amplification preset for stylized action titles: boosts force readout, volumetric muscle bulge, crisp tendon pop, micro-wrinkle contrast, and vascular flush while preserving identical underlying anatomy. |
| `TrainedDancer_240Hz_Anatomical` | L5 | 3 | **CPU:** medium (240 Hz musculotendon equilibrium with 8 Newton iterations); **GPU:** low-medium (GPU muscle-fascia-skin bulge, tendon pop & contact); **Mem:** low (131K hero skin vertices + 512 muscle compartments) | Calibrated to trained classical ballet & athletic physiology: 240 Hz Hill-type musculotendon equilibrium, 52 bpm resting HR, 60 mL/kg/min VO2 max, elastic Achilles energy storage, and full GPU muscle bulge, tendon ridge pop, bone-skin slide, and vascular blush. |

#### `biomechanics.ballet_dancer_athletic` — Ballet Dancer Athletic

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Biomechanics/BalletDancer_Athletic`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `biomechanics`, `ballet`, `athletic`, `humanoid`, `physical`
- **Hardware / Budget Notes:** Apple Silicon M-Series (18C CPU / 40C Metal GPU) — < 0.05 ms CPU 240 Hz musculotendon + < 0.005 ms physiology + < 0.15 ms Metal GPU skin deform; ~8.0 MiB GPU VRAM for 65K vertices x 226 compartments (>= 18x smaller than Chaos Flesh)
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Biomechanics/BalletDancer_Athletic`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Biomechanics/musculotendon_anatomy_config.json`: `reference_body_mass_kg` = 54.0 *(pinned)*; `achilles_reference_stiffness_n_per_m` = 230000.0 *(pinned)*; `default_activation_tau_sec`: 0.015 -> **0.013**; `default_deactivation_tau_sec`: 0.05 -> **0.044**; `default_max_eccentric_multiplier`: 1.4 -> **1.42**; `co_contraction_stiffness_gain`: 1.0 -> **1.15**; `stylization_force_gain` = 1.0 *(pinned)*; `stylization_bulge_gain` = 1.0 *(pinned)*
  - `Biomechanics/physiology_exertion_config.json`: `resting_heart_rate_bpm`: 54.0 -> **52.0**; `max_heart_rate_bpm`: 196.0 -> **198.0**; `vo2_max_ml_kg_min`: 56.0 -> **58.0**; `resting_resp_rate_bpm`: 12.0 -> **11.5**; `atp_pcr_capacity_j_per_kg_muscle`: 420.0 -> **445.0**; `atp_pcr_resynthesis_tau_sec`: 24.0 -> **21.0**; `lactate_clearance_tau_sec`: 180.0 -> **155.0**; `blush_response_gain`: 1.0 -> **1.05**
  - `Biomechanics/gpu_muscle_fascia_skin_config.json`: `muscle_bulge_gain` = 1.0 *(pinned)*; `tendon_ridge_gain`: 1.0 -> **1.18**; `tendon_ridge_sharpness`: 0.28 -> **0.25**; `bone_slide_mobility_gain`: 1.0 -> **1.08**; `min_dermis_clearance_cm`: 0.22 -> **0.2**; `vascular_blush_gain`: 1.0 -> **1.05**

#### `Subsystems/Biomechanics/EnduranceAthlete_LowFatigue` — Endurance Athlete High Aerobic Capacity & Fast Recovery

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Biomechanics/EnduranceAthlete_LowFatigue`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `biomechanics`, `endurance`, `stamina`, `recovery`, `aerobic`
- **Tradeoff Note:** Delays acute neuromuscular tremor while preserving realistic exertion breathing and heart-rate rise.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Biomechanics/EnduranceAthlete_LowFatigue`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Biomechanics/musculotendon_anatomy_config.json`: `co_contraction_stiffness_gain`: 1.0 -> **0.96**
  - `Biomechanics/physiology_exertion_config.json`: `resting_heart_rate_bpm`: 54.0 -> **48.0**; `hr_recovery_tau_sec`: 32.0 -> **24.0**; `vo2_max_ml_kg_min`: 56.0 -> **66.0**; `atp_pcr_capacity_j_per_kg_muscle`: 420.0 -> **520.0**; `atp_pcr_resynthesis_tau_sec`: 24.0 -> **18.0**; `lactate_onset_threshold_01`: 0.35 -> **0.48**; `lactate_clearance_tau_sec`: 180.0 -> **135.0**; `oxygen_debt_epoc_tau_sec`: 95.0 -> **72.0**; `fatigue_force_floor`: 0.28 -> **0.36**; `tremor_onset_fatigue_01`: 0.45 -> **0.58**; `tremor_max_amplitude`: 0.08 -> **0.055**; `sweat_evap_cooling_gain`: 1.0 -> **1.2**

#### `Subsystems/Biomechanics/Exhausted_HighTremor_Stressed` — Exhausted High-Tremor & Thermal Stress Showcase

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Biomechanics/Exhausted_HighTremor_Stressed`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `biomechanics`, `fatigue`, `tremor`, `exhaustion`, `thermal-stress`, `blush`
- **Tradeoff Note:** Ideal for testing failure states, fatigued combat telegraphing, and thermal/blush shader visibility.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Biomechanics/Exhausted_HighTremor_Stressed`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Biomechanics/gpu_muscle_fascia_skin_config.json`: `tendon_ridge_gain`: 1.0 -> **1.35**; `tendon_ridge_sharpness`: 0.28 -> **0.36**; `vascular_blush_gain`: 1.0 -> **1.55**
  - `Biomechanics/musculotendon_anatomy_config.json`: `co_contraction_stiffness_gain`: 1.0 -> **1.22**
  - `Biomechanics/physiology_exertion_config.json`: `hr_rise_tau_sec`: 14.0 -> **9.0**; `hr_recovery_tau_sec`: 32.0 -> **48.0**; `atp_pcr_capacity_j_per_kg_muscle`: 420.0 -> **310.0**; `lactate_onset_threshold_01`: 0.35 -> **0.22**; `lactate_clearance_tau_sec`: 180.0 -> **260.0**; `fatigue_force_floor`: 0.28 -> **0.2**; `tremor_onset_fatigue_01`: 0.45 -> **0.25**; `tremor_base_freq_hz`: 9.5 -> **10.5**; `tremor_max_amplitude`: 0.08 -> **0.14**; `ambient_temp_c`: 20.0 -> **29.0**; `sweat_onset_core_delta_c`: 0.25 -> **0.15**; `max_sweat_rate_l_per_hr`: 1.6 -> **2.2**; `blush_response_gain`: 1.0 -> **1.55**

#### `biomechanics.heavy_armored_knight` — Heavy Armored Knight

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Biomechanics/HeavyArmored_Knight`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `biomechanics`, `heavy`, `armored`, `combat`, `humanoid`
- **Hardware / Budget Notes:** Apple Silicon M-Series (18C CPU / 40C Metal GPU) — < 0.06 ms CPU 240 Hz musculotendon + < 0.005 ms physiology + < 0.16 ms Metal GPU skin deform; ~8.0 MiB GPU VRAM for 65K vertices x 226 compartments
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Biomechanics/HeavyArmored_Knight`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Biomechanics/musculotendon_anatomy_config.json`: `reference_body_mass_kg`: 54.0 -> **88.0**; `achilles_reference_stiffness_n_per_m`: 230000.0 -> **270000.0**; `default_activation_tau_sec`: 0.015 -> **0.02**; `default_deactivation_tau_sec`: 0.05 -> **0.062**; `default_max_eccentric_multiplier`: 1.4 -> **1.38**; `co_contraction_stiffness_gain`: 1.0 -> **1.35**; `stylization_force_gain`: 1.0 -> **1.15**; `stylization_bulge_gain`: 1.0 -> **1.05**
  - `Biomechanics/physiology_exertion_config.json`: `resting_heart_rate_bpm`: 54.0 -> **62.0**; `max_heart_rate_bpm`: 196.0 -> **186.0**; `vo2_max_ml_kg_min`: 56.0 -> **48.0**; `atp_pcr_capacity_j_per_kg_muscle`: 420.0 -> **490.0**; `glycolytic_max_power_w_per_kg`: 28.0 -> **31.0**; `max_sweat_rate_l_per_hr`: 1.6 -> **2.1**; `sweat_evap_cooling_gain`: 1.0 -> **0.65**; `blush_response_gain`: 1.0 -> **1.15**
  - `Biomechanics/gpu_muscle_fascia_skin_config.json`: `contact_solver_iterations`: 4 -> **6**; `muscle_bulge_gain`: 1.0 -> **1.12**; `tendon_ridge_gain`: 1.0 -> **0.92**; `bone_slide_mobility_gain`: 1.0 -> **0.95**; `min_dermis_clearance_cm`: 0.22 -> **0.28**

#### `biomechanics.quadruped_predator` — Quadruped Predator

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Biomechanics/Quadruped_Predator`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `biomechanics`, `quadruped`, `creature`, `predator`, `elastic`
- **Hardware / Budget Notes:** Apple Silicon M-Series (18C CPU / 40C Metal GPU) — < 0.04 ms CPU 240 Hz musculotendon + < 0.004 ms physiology + < 0.14 ms Metal GPU skin deform; ~8.0 MiB GPU VRAM for 65K vertices x 96-226 compartments
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Biomechanics/Quadruped_Predator`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Biomechanics/musculotendon_anatomy_config.json`: `reference_body_mass_kg`: 54.0 -> **68.0**; `achilles_reference_stiffness_n_per_m`: 230000.0 -> **310000.0**; `default_activation_tau_sec`: 0.015 -> **0.009**; `default_deactivation_tau_sec`: 0.05 -> **0.032**; `default_max_contraction_vel_lopt_s`: 10.0 -> **14.5**; `default_max_eccentric_multiplier`: 1.4 -> **1.46**; `default_tendon_strain_at_f0`: 0.049 -> **0.062**; `stylization_force_gain` = 1.0 *(pinned)*; `stylization_bulge_gain` = 1.0 *(pinned)*
  - `Biomechanics/physiology_exertion_config.json`: `resting_heart_rate_bpm`: 54.0 -> **68.0**; `max_heart_rate_bpm`: 196.0 -> **240.0**; `vo2_max_ml_kg_min`: 56.0 -> **78.0**; `resting_resp_rate_bpm`: 12.0 -> **18.0**; `max_resp_rate_bpm`: 48.0 -> **95.0**; `atp_pcr_capacity_j_per_kg_muscle`: 420.0 -> **540.0**; `glycolytic_max_power_w_per_kg`: 28.0 -> **42.0**; `max_sweat_rate_l_per_hr`: 1.6 -> **0.35**; `blush_response_gain`: 1.0 -> **0.35**
  - `Biomechanics/gpu_muscle_fascia_skin_config.json`: `muscle_bulge_gain`: 1.0 -> **1.15**; `tendon_ridge_gain`: 1.0 -> **1.32**; `tendon_ridge_sharpness`: 0.28 -> **0.22**; `bone_slide_mobility_gain`: 1.0 -> **1.25**; `min_dermis_clearance_cm`: 0.22 -> **0.18**; `vascular_blush_gain`: 1.0 -> **0.35**

#### `biomechanics.stylized_exaggerated` — Stylized Exaggerated

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Biomechanics/Stylized_Exaggerated`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `biomechanics`, `stylized`, `heroic`, `exaggerated`, `reversible`
- **Hardware / Budget Notes:** Apple Silicon M-Series (18C CPU / 40C Metal GPU) — < 0.05 ms CPU 240 Hz musculotendon + < 0.005 ms physiology + < 0.15 ms Metal GPU skin deform; ~8.0 MiB GPU VRAM for 65K vertices x 226 compartments (identical memory footprint)
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Biomechanics/Stylized_Exaggerated`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Biomechanics/musculotendon_anatomy_config.json`: `default_activation_tau_sec`: 0.015 -> **0.008**; `default_deactivation_tau_sec`: 0.05 -> **0.028**; `co_contraction_stiffness_gain`: 1.0 -> **1.4**; `stylization_force_gain`: 1.0 -> **1.45**; `stylization_bulge_gain`: 1.0 -> **1.65**
  - `Biomechanics/physiology_exertion_config.json`: `tremor_onset_fatigue_01`: 0.45 -> **0.35**; `tremor_max_amplitude`: 0.08 -> **0.14**; `sweat_onset_core_delta_c`: 0.25 -> **0.15**; `max_sweat_rate_l_per_hr`: 1.6 -> **2.2**; `blush_response_gain`: 1.0 -> **1.6**
  - `Biomechanics/gpu_muscle_fascia_skin_config.json`: `muscle_bulge_gain`: 1.0 -> **1.65**; `tendon_ridge_gain`: 1.0 -> **1.55**; `tendon_ridge_sharpness`: 0.28 -> **0.22**; `bone_slide_mobility_gain`: 1.0 -> **1.2**; `wrinkle_compress_range`: 0.16 -> **0.12**; `vascular_blush_gain`: 1.0 -> **1.6**

#### `Subsystems/Biomechanics/TrainedDancer_240Hz_Anatomical` — Trained Classical Dancer 240 Hz Musculotendon & Tissue

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Biomechanics/TrainedDancer_240Hz_Anatomical`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `biomechanics`, `dancer`, `musculotendon`, `240hz`, `fascia`, `physiology`
- **Tradeoff Note:** Preserves natural athletic power, controlled deceleration, and organic skin/tendon surface articulation.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Biomechanics/TrainedDancer_240Hz_Anatomical`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Biomechanics/gpu_muscle_fascia_skin_config.json`: `initial_vertex_capacity`: 65536 -> **131072**; `initial_compartment_capacity`: 256 -> **384**; `contact_solver_iterations`: 4 -> **6**; `muscle_bulge_gain`: 1.0 -> **1.05**; `tendon_ridge_gain`: 1.0 -> **1.1**; `bone_slide_mobility_gain`: 1.0 -> **1.05**; `vascular_blush_gain` = 1.0 *(pinned)*; `enable_volume_bulge` = true *(pinned)*; `enable_tendon_pop` = true *(pinned)*; `enable_tissue_contact` = true *(pinned)*; `enable_bone_skin_slide` = true *(pinned)*; `enable_edge_strain_wrinkles` = true *(pinned)*
  - `Biomechanics/musculotendon_anatomy_config.json`: `sim_hz` = 240.0 *(pinned)*; `max_substeps_per_frame` = 16 *(pinned)*; `initial_muscle_capacity`: 256 -> **384**; `specific_tension_pa`: 268000.0 -> **275000.0**; `co_contraction_stiffness_gain`: 1.0 -> **1.08**; `achilles_reference_stiffness_n_per_m`: 230000.0 -> **245000.0**; `equilibrium_newton_iters`: 6 -> **8**
  - `Biomechanics/physiology_exertion_config.json`: `resting_heart_rate_bpm`: 54.0 -> **52.0**; `max_heart_rate_bpm`: 196.0 -> **198.0**; `vo2_max_ml_kg_min`: 56.0 -> **60.0**; `stroke_volume_rest_ml`: 78.0 -> **82.0**; `stroke_volume_max_ml`: 128.0 -> **136.0**; `atp_pcr_capacity_j_per_kg_muscle`: 420.0 -> **450.0**; `lactate_onset_threshold_01`: 0.35 -> **0.42**; `blush_response_gain` = 1.0 *(pinned)*

---

### 4.18 Persistence

**Layer 5 — HMAC Atomic Save Journals, CoW World Deltas & Desync Bisector** — **3 presets** covering **4 engine config modules**.

Covers all 4 persistence modules: `AtomicSaveJournal` F_FULLFSYNC + hardware SHA-256 HMAC backup rings, `StreamingWorldDeltaStore` sub-50 us Copy-on-Write LZ4 cell autosaves, `LongReplayDesyncBisector` LZFSE 1-hour deterministic replays with O(log N) desync bisection, and `SaveReplaySystem`.

> **Stacking Guidance:** Use `Hardcore_HmacJournal_FullSync` for shipping ironman saves, `OpenWorld_CoW_DeltaAutoSave` for open worlds, and `Tournament_1Hour_DesyncReplay` for QA & competitive determinism audits.

| Preset (`Subsystems/Persistence/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `Hardcore_HmacJournal_FullSync` | L5 | 2 | **CPU:** very low (ARMv8 Crypto hardware SHA-256); **GPU:** none; **Mem:** low (5 rotating save slots on disk) | Maximum save integrity for ironman campaigns and studio QA: 5-slot rotating backup ring, mandatory F_FULLFSYNC barriers, hardware SHA-256 HMAC authentication, backup verification on rotate, and strict load checksums. |
| `OpenWorld_CoW_DeltaAutoSave` | L5 | 3 | **CPU:** very low on main thread (<30 us CoW fork, parallel background LZ4); **GPU:** none; **Mem:** medium (256 pre-reserved cell delta maps) | Hitch-free open-world persistence supporting 16,384 streaming delta cells, sub-30 us Copy-on-Write snapshots, LZ4 high-speed compression, 35 ms quick-load budget, and 128 MiB journal ceilings. |
| `Tournament_1Hour_DesyncReplay` | L5 | 2 | **CPU:** low (periodic 30s keyframe snapshots + background LZFSE); **GPU:** none; **Mem:** low (~1 MiB compressed 1-hour archive + 65K input ring) | Deterministic 60 Hz match/QA recorder with 30-second (1,800-tick) keyframes, LZFSE high-ratio compression within a 1 MiB archive budget, per-subsystem state digests, 64 O(log N) bisector probes, and 65K input ring. |

#### `Subsystems/Persistence/Hardcore_HmacJournal_FullSync` — Hardcore HMAC-SHA256 Atomic Journal & Full Fsync

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Persistence/Hardcore_HmacJournal_FullSync`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `persistence`, `save`, `hmac`, `fsync`, `ironman`, `crash-safe`
- **Tradeoff Note:** Guarantees zero corrupted saves even on sudden power loss; rejects tampered or unauthenticated files.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Persistence/Hardcore_HmacJournal_FullSync`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Persistence/Frontier/atomic_save_journal_config.json`: `backup_ring_count`: 2 -> **5**; `max_payload_bytes`: 67108864 -> **134217728**; `write_chunk_bytes` = 262144 *(pinned)*; `require_full_fsync` = true *(pinned)*; `require_hmac_verification` = true *(pinned)*; `verify_backup_on_rotate` = true *(pinned)*; `enable_hardware_sha256` = true *(pinned)*; `allow_legacy_unauthenticated` = false *(pinned)*
  - `Persistence/save_replay_system_config.json`: `verify_checksum_on_load` = true *(pinned)*

#### `Subsystems/Persistence/OpenWorld_CoW_DeltaAutoSave` — Open-World Copy-on-Write Delta Autosave

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Persistence/OpenWorld_CoW_DeltaAutoSave`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `persistence`, `open-world`, `cow`, `delta-save`, `lz4`, `autosave`
- **Tradeoff Note:** Allows seamless background autosaves every few minutes across massive streaming cities with zero frame drop.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Persistence/OpenWorld_CoW_DeltaAutoSave`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Persistence/Frontier/atomic_save_journal_config.json`: `backup_ring_count`: 2 -> **3**; `max_payload_bytes`: 67108864 -> **134217728**; `write_chunk_bytes`: 262144 -> **524288**; `require_full_fsync` = true *(pinned)*; `require_hmac_verification` = true *(pinned)*
  - `Persistence/Frontier/streaming_world_delta_store_config.json`: `max_cells`: 4096 -> **16384**; `initial_cell_capacity`: 64 -> **256**; `compression_codec` = lz4 *(pinned)*; `max_migration_hops`: 32 -> **64**; `max_fields_per_entity`: 128 -> **256**; `max_entity_record_bytes`: 65536 -> **131072**; `cow_snapshot_budget_us`: 50 -> **30**; `quick_load_budget_ms`: 50 -> **35**
  - `Persistence/save_replay_system_config.json`: `max_migration_hops`: 64 -> **128**; `verify_checksum_on_load` = true *(pinned)*

#### `Subsystems/Persistence/Tournament_1Hour_DesyncReplay` — Tournament 1-Hour LZFSE Replay & Desync Bisector

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Persistence/Tournament_1Hour_DesyncReplay`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `persistence`, `replay`, `tournament`, `desync`, `bisector`, `lzfse`
- **Tradeoff Note:** Pinpoints the exact tick and subsystem of any determinism divergence in seconds.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Persistence/Tournament_1Hour_DesyncReplay`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Persistence/Frontier/long_replay_desync_bisector_config.json`: `tick_rate_hz` = 60 *(pinned)*; `input_chunk_ticks` = 3600 *(pinned)*; `keyframe_interval_ticks`: 3600 -> **1800**; `compression_codec` = lzfse *(pinned)*; `max_archive_bytes_budget`: 512000 -> **1048576**; `max_keyframe_uncompressed_bytes`: 65536 -> **131072**; `enable_subsystem_digests` = true *(pinned)*; `bisector_max_probes`: 32 -> **64**
  - `Persistence/save_replay_system_config.json`: `input_ring_capacity_pow2`: 4096 -> **65536**; `keyframe_capacity`: 64 -> **256**; `max_keyframe_bytes`: 4096 -> **16384**; `verify_checksum_on_load` = true *(pinned)*

---

### 4.19 Cinematics

**Layer 3 & 5 — Cutscene & Bark Sequencer** — **2 presets** covering **1 engine config modules**.

Configures `Sequencer` frame rate, gameplay handoff spring damping & blend durations, viseme anticipation/release, bilabial boost, gaze/eyelid coupling, and FACS channel/actor/clip/event capacities (53-channel lean barks vs 256-channel unbounded cutscenes).

> **Stacking Guidance:** Stack `HeroCutscene_256FACS_Unbounded` with `Rigging/FacialCloseUp_96AU_FACS` and `Camera/Telephoto200mm_Portrait` for feature-film dialogue scenes.

| Preset (`Subsystems/Cinematics/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `GameplayBarks_ZeroAlloc_Lean` | L5 | 1 | **CPU:** very low; **GPU:** negligible; **Mem:** very low (strictly bounded pools) | Lightweight in-gameplay dialogue/bark sequencer bounded strictly to 53 built-in FACS channels, 16 actors, 2 clips/actor, 128 event ring, and snappy 0.25 s blend-in/out without disrupting player control. |
| `HeroCutscene_256FACS_Unbounded` | L3 | 1 | **CPU:** low (pre-reserved 64 actors x 8 clips); **GPU:** negligible; **Mem:** low | Feature-film cutscene sequencer: 256 FACS channels, unbounded actors/clips/events (0=unbounded), 1,024-slot event ring, silky 0.85 s/0.95 s gameplay handoffs, and heightened bilabial/eyelid performance fidelity. |

#### `Subsystems/Cinematics/GameplayBarks_ZeroAlloc_Lean` — Gameplay Barks Zero-Alloc Lean Sequencer

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Cinematics/GameplayBarks_ZeroAlloc_Lean`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `cinematics`, `barks`, `zero-alloc`, `lean`, `gameplay`
- **Tradeoff Note:** Ideal for background NPC barks and combat callouts where camera handoffs stay crisp and minimal.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Cinematics/GameplayBarks_ZeroAlloc_Lean`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Cinematics/sequencer_config.json`: `default_blend_in_sec`: 0.65 -> **0.25**; `default_blend_out_sec`: 0.75 -> **0.25**; `default_handoff_spring_omega`: 11.0 -> **16.0**; `default_facs_channels`: 64 -> **53**; `max_facs_channels`: 0 -> **53**; `initial_sequence_actors`: 32 -> **16**; `max_sequence_actors`: 0 -> **16**; `initial_active_clips_per_actor`: 4 -> **2**; `max_active_clips_per_actor`: 0 -> **2**; `initial_events_per_step`: 32 -> **16**; `max_events_per_step`: 0 -> **32**; `event_ring_capacity`: 256 -> **128**

#### `Subsystems/Cinematics/HeroCutscene_256FACS_Unbounded` — Hero Cutscene 256-FACS Unbounded Sequencer

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Cinematics/HeroCutscene_256FACS_Unbounded`
- **Stack Layer:** `3` — Layer 3 (LookDev/Art)
- **Tags:** `cinematics`, `cutscene`, `sequencer`, `256-facs`, `unbounded`
- **Tradeoff Note:** Never clips ensemble scenes or dense facial blendshape tracks during dramatic story sequences.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Cinematics/HeroCutscene_256FACS_Unbounded`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Cinematics/sequencer_config.json`: `default_fps_num` = 60 *(pinned)*; `default_fps_den` = 1 *(pinned)*; `default_blend_in_sec`: 0.65 -> **0.85**; `default_blend_out_sec`: 0.75 -> **0.95**; `default_handoff_spring_omega`: 11.0 -> **9.5**; `default_viseme_anticipation_sec`: 0.055 -> **0.06**; `default_viseme_release_sec`: 0.075 -> **0.085**; `bilabial_dominance_boost`: 1.65 -> **1.8**; `eyelid_gaze_coupling`: 0.32 -> **0.38**; `default_facs_channels`: 64 -> **256**; `max_facs_channels` = 0 *(pinned)*; `initial_sequence_actors`: 32 -> **64**; `max_sequence_actors` = 0 *(pinned)*; `initial_active_clips_per_actor`: 4 -> **8**; `max_active_clips_per_actor` = 0 *(pinned)*; `initial_events_per_step`: 32 -> **64**; `max_events_per_step` = 0 *(pinned)*; `event_ring_capacity`: 256 -> **1024**

---

### 4.20 Cooker

**Layer 4 — Offline Asset Cooking, Geometry Processing & CI Validation** — **2 presets** covering **4 engine config modules**.

Covers `AssetCooker`, `AssetValidator`, `ColliderFitter`, and `MeshProcessor`: meshlet bounds, 8- vs 12-weight skinning validation, QuickHull collider tolerances, seam-preserving QEM simplification, and mandatory OSL `ShaderNodeScript` rejection.

> **Stacking Guidance:** Run `StrictStudio_12Canary_8Weights` on general world props and `HeroAsset_12Weights_Unbounded` when cooking high-fidelity hero character rigs.

| Preset (`Subsystems/Cooker/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `HeroAsset_12Weights_Unbounded` | L4 | 4 | **CPU:** medium at cook time (richer QEM & 48-vertex QuickHull); **GPU:** none (offline cook); **Mem:** medium at cook time (unbounded asset/meshlet/vertex budgets) | Unbounded hero-character cooking preset admitting 12 skin bone influences across AssetValidator and MeshProcessor, 64-byte SIMD section alignment, 48-vertex convex hulls, and elevated skin-seam QEM preservation. |
| `StrictStudio_12Canary_8Weights` | L4 | 4 | **CPU:** low-medium at cook time; **GPU:** none (offline cook/validation); **Mem:** low | Strict asset-cooker and validator gate enforcing 8 bone influences, tight 0.002 skin-weight sum & 0.01 normal tolerances, closed manifold meshes, mandatory OSL rejection, and seam-preserving QEM meshlets. |

#### `Subsystems/Cooker/HeroAsset_12Weights_Unbounded` — Hero Asset 12-Weight Unbounded Cooker

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Cooker/HeroAsset_12Weights_Unbounded`
- **Stack Layer:** `4` — Layer 4 (Authoring/Tooling)
- **Tags:** `cooker`, `hero-asset`, `12-weights`, `unbounded`, `meshlets`
- **Tradeoff Note:** Pairs with Rigging/HeroAnatomical_12Weights_400Bones while preserving strict OSL shader rejection.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Cooker/HeroAsset_12Weights_Unbounded`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Cooker/asset_cooker_config.json`: `max_assets` = 0 *(pinned)*; `max_meshlets` = 0 *(pinned)*; `max_dependencies` = 0 *(pinned)*; `max_mip_levels` = 0 *(pinned)*; `max_materials` = 0 *(pinned)*; `max_textures` = 0 *(pinned)*; `max_vertices_per_bundle` = 0 *(pinned)*; `section_alignment_bytes`: 16 -> **64**; `verify_checksum_on_open` = true *(pinned)*
  - `Cooker/asset_validator_config.json`: `max_bone_influences`: 8 -> **12**; `skin_weight_sum_tolerance`: 0.005 -> **0.003**; `normal_length_tolerance`: 0.02 -> **0.015**; `reject_osl_shader_nodes` = true *(pinned)*
  - `Geometry/collider_fitter_config.json`: `capsule_radius_padding_cm`: 0.15 -> **0.1**; `obb_padding_cm`: 0.1 -> **0.08**; `max_hull_vertices`: 32 -> **48**; `jacobi_max_iterations`: 32 -> **64**; `prefer_tightest_volume` = true *(pinned)*
  - `Geometry/mesh_processor_config.json`: `max_bone_influences`: 8 -> **12**; `meshlet_fallback_probe_count`: 64 -> **128**; `qem_uv_seam_penalty_weight`: 250.0 -> **400.0**; `qem_material_seam_penalty_weight`: 500.0 -> **800.0**; `qem_skin_discontinuity_penalty`: 20.0 -> **50.0**

#### `Subsystems/Cooker/StrictStudio_12Canary_8Weights` — Strict Studio CI Gate (8 Weights & Tight Geometry Tolerances)

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Cooker/StrictStudio_12Canary_8Weights`
- **Stack Layer:** `4` — Layer 4 (Authoring/Tooling)
- **Tags:** `cooker`, `validator`, `ci-gate`, `strict`, `8-weights`, `geometry`
- **Tradeoff Note:** Catches broken normals, non-manifold edges, orphan bundle refs, and forbidden OSL nodes before assets reach runtime.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Cooker/StrictStudio_12Canary_8Weights`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Cooker/asset_cooker_config.json`: `max_meshlet_vertices` = 64 *(pinned)*; `max_meshlet_triangles` = 124 *(pinned)*; `section_alignment_bytes` = 16 *(pinned)*; `verify_checksum_on_open` = true *(pinned)*
  - `Cooker/asset_validator_config.json`: `max_meshlet_vertices` = 64 *(pinned)*; `max_meshlet_triangles` = 124 *(pinned)*; `max_bone_influences` = 8 *(pinned)*; `skin_weight_sum_tolerance`: 0.005 -> **0.002**; `normal_length_tolerance`: 0.02 -> **0.01**; `meshlet_bounds_tolerance_cm`: 0.01 -> **0.005**; `reject_open_edges_on_closed_meshes` = true *(pinned)*; `reject_non_manifold_edges` = true *(pinned)*; `reject_orphan_bundle_assets` = true *(pinned)*; `reject_osl_shader_nodes` = true *(pinned)*
  - `Geometry/collider_fitter_config.json`: `max_hull_vertices` = 32 *(pinned)*; `jacobi_max_iterations`: 32 -> **48**; `prefer_tightest_volume` = true *(pinned)*
  - `Geometry/mesh_processor_config.json`: `max_bone_influences` = 8 *(pinned)*; `qem_boundary_penalty_weight`: 1000.0 -> **1500.0**; `qem_uv_seam_penalty_weight`: 250.0 -> **350.0**; `qem_material_seam_penalty_weight`: 500.0 -> **750.0**; `qem_skin_discontinuity_penalty`: 20.0 -> **35.0**

---

### 4.21 Interactive

**Layer 4 & 5 — UI, Subframe Input, Coupled VFX, Netcode, Node Graphs & DevTools** — **7 presets** covering **20 engine config modules**.

Covers `UI` (MSDF + Vector-SDF BiDi), `Input` (8 kHz subframe polling + adaptive LRA haptics), `VFX` (512K particles + 1080p WBOIT + DOM + RT sub-emitters), `Network` + `Gameplay` (rollback netcode, encrypted delta replication, abilities), `Graph` (springs, blends, Metal 3.1 GPU codegen), `Telemetry` + `Remote` (Perfetto profiler, debug draw, console, RPC server), and `Tools` (Character Workbench, Anatomical Wireframe Studio, Animation Modeling Graph).

> **Stacking Guidance:** Layer-4 tooling presets (`DevTools_PerfettoAndDebugDraw`, `BlockingStudio_WireframeAndGraph`) append cleanly at the end of any stack without mutating gameplay or rendering aesthetics.

| Preset (`Subsystems/Interactive/...`) | Layer | Modules | CPU / GPU / Memory Tradeoffs | Summary |
|---|---:|---:|---|---|
| `BlockingStudio_WireframeAndGraph` | L4 | 3 | **CPU:** low (offline/interactive blocking evaluation & audit pass); **GPU:** low (anti-aliased 32K wireframe primitives); **Mem:** low | Dedicated animation-blocking and defect-audit studio: 1920x1080 multi-angle anatomical wireframe panels (skeleton, muscle fibers, tendons, motion arcs, GRF arrows), strict foot-slide & hinged-waist audits, and 1280x720 offline HTML viewer exports. |
| `DevTools_PerfettoAndDebugDraw` | L4 | 6 | **CPU:** low-medium (expanded trace rings + 4 ms remote RPC pump); **GPU:** low (debug line/tri overlay when visible); **Mem:** medium (~32 MiB profiling rings + debug draw buffers) | Full studio instrumentation: 65K per-thread Perfetto profiler rings, 131K debug-draw lines, 32 remote RPC clients (4 ms pump budget), Metal shader debug comments, 512 console entries, and strict Character Workbench joint audits. |
| `Graph_ResponsiveSpringsAndBlends` | L5 | 3 | **CPU:** very low (constant-folded & DCE-optimized graph IR); **GPU:** low (64-wide threadgroup Metal 3.1 emission); **Mem:** low | Crisp critically damped procedural springs (omega=18), fast 80 ms/120 ms state blends, and high-capacity 4,096-node / 8,192-edge GPU node-graph IR with 12 optimization passes and strict OSL rejection. |
| `Hud_4K_CrispMsdf` | L5 | 2 | **CPU:** negligible; **GPU:** low (16px tile-binned vector SDF + reactive TSR mask); **Mem:** low (+8 MiB 2048x1024 glyph atlases) | Razor-sharp Retina/4K UI rendering with 2048x1024 MSDF & SDF glyph atlases, 64 px MSDF cells, 6.0 px distance range, 4 subpixel phases, high-contrast 1.5x accessibility gain, and dense diegetic mesh tessellation. |
| `Input_TightCombatBuffer` | L5 | 2 | **CPU:** very low (lock-free 4096-event ring); **GPU:** none; **Mem:** negligible | Zero-slop competitive input tuning: 8,000 Hz subframe polling, tight 6 ms Kalman prediction horizon, low 0.08 inner stick dead zone, quadratic response curve, hair-trigger 0.25 threshold, and 64-impulse LRA haptics. |
| `Netcode_RollbackAndEncryptedSync` | L5 | 4 | **CPU:** low-medium (120 Hz lag-comp history + rollback resimulation); **GPU:** none; **Mem:** low (128-tick lag-comp capsule rings + 2048 replicated entities) | Low-latency multiplayer synchronization: 20-bit position / 14-bit velocity quantization, 1-frame input delay, 12-frame rollback, 120 Hz server lag-compensation (200 ms rewind), 2 KiB/tick delta budget, and expanded gameplay/ability state. |
| `Vfx_256K_DenseParticles` | L5 | 2 | **CPU:** negligible (100% GPU-driven particle compute); **GPU:** high (524K particles + 1080p WBOIT + 512px DOM + 3 RT bounces); **Mem:** medium-high (512K particle structs + 1080p accumulation targets) | Spectacle-grade GPU VFX: 524,288 coupled particles, 256 emitters, 512 ribbons & decals, 1920x1080 Weighted Blended OIT, 512px Deep Opacity Maps, 3 RT collision sub-bounces, and 512 aero vortex coupling slots. |

#### `Subsystems/Interactive/BlockingStudio_WireframeAndGraph` — Animation Blocking Wireframe Studio & Modeling Graph

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Interactive/BlockingStudio_WireframeAndGraph`
- **Stack Layer:** `4` — Layer 4 (Authoring/Tooling)
- **Tags:** `interactive`, `tools`, `animation-blocking`, `wireframe`, `modeling-graph`, `audit`
- **Tradeoff Note:** Enforces zero-foot-slide (<0.35 cm/step), strict waist bend distribution, and clean multi-angle offline review exports.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Interactive/BlockingStudio_WireframeAndGraph`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Tools/anatomical_wireframe_studio_config.json`: `default_primitive_capacity`: 16384 -> **32768**; `default_render_width` = 1920 *(pinned)*; `default_render_height` = 1080 *(pinned)*; `max_panels` = 6 *(pinned)*; `capsule_ring_segments`: 12 -> **16**; `aa_feather_px`: 1.25 -> **1.15**; `default_layer_mask` = 31 *(pinned)*; `max_motion_arc_samples`: 256 -> **384**
  - `Tools/animation_modeling_graph_config.json`: `default_sample_rate_hz` = 60.0 *(pinned)*; `foot_slide_max_step_cm`: 0.45 -> **0.35**; `foot_slide_max_speed_cm_per_sec`: 18.0 -> **14.0**; `root_height_pop_max_delta_cm`: 2.2 -> **1.8**; `hinged_waist_max_share_ratio`: 0.62 -> **0.58**; `joint_range_tolerance_deg`: 1.5 -> **1.0**; `offline_html_default_width` = 1280 *(pinned)*; `offline_html_default_height` = 720 *(pinned)*; `contact_sheet_panel_width`: 320 -> **360**; `contact_sheet_panel_height`: 300 -> **320**
  - `Tools/character_workbench_config.json`: `joint_warn_threshold`: 0.7 -> **0.68**; `joint_error_threshold`: 0.95 -> **0.92**; `max_pose_book_entries`: 128 -> **256**

#### `Subsystems/Interactive/DevTools_PerfettoAndDebugDraw` — Developer Telemetry, Perfetto, Debug Draw & Workbench

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Interactive/DevTools_PerfettoAndDebugDraw`
- **Stack Layer:** `4` — Layer 4 (Authoring/Tooling)
- **Tags:** `interactive`, `devtools`, `perfetto`, `profiler`, `debug-draw`, `remote`, `workbench`
- **Tradeoff Note:** Safe Layer-4 overlay for profiling, lookdev inspection, and remote automation; strip before shipping.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Interactive/DevTools_PerfettoAndDebugDraw`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Graph/Frontier/node_graph_debugger_and_gpu_backend_config.json`: `codegen.emit_debug_comments`: false -> **true**; `debugger.trace_ring_capacity`: 1024 -> **4096**; `debugger.max_breakpoints`: 64 -> **128**; `debugger.max_step_budget`: 4096 -> **16384**
  - `Remote/server_config.json`: `max_clients`: 16 -> **32**; `max_request_bytes`: 1048576 -> **4194304**; `max_queued_requests`: 256 -> **512**; `max_outbox_bytes`: 16777216 -> **33554432**; `pump_budget_us`: 2000 -> **4000**
  - `Telemetry/console_config.json`: `max_history_entries`: 256 -> **512**; `initial_cvar_capacity`: 128 -> **256**; `initial_command_capacity`: 64 -> **128**
  - `Telemetry/debug_draw_config.json`: `max_lines`: 32768 -> **131072**; `max_triangles`: 8192 -> **32768**; `max_text_anchors`: 1024 -> **4096**
  - `Telemetry/profiler_config.json`: `thread_capacity`: 32 -> **64**; `per_thread_samples`: 16384 -> **65536**; `gpu_ring_capacity`: 2048 -> **8192**; `causal_ring_capacity`: 4096 -> **16384**; `roofline_capacity`: 512 -> **2048**
  - `Tools/character_workbench_config.json`: `joint_warn_threshold`: 0.7 -> **0.65**; `joint_error_threshold`: 0.95 -> **0.9**; `max_pose_book_entries`: 128 -> **512**

#### `Subsystems/Interactive/Graph_ResponsiveSpringsAndBlends` — Responsive Node-Graph Springs, Blends & Metal 3.1 Codegen

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Interactive/Graph_ResponsiveSpringsAndBlends`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `interactive`, `graph`, `springs`, `blends`, `metal-codegen`
- **Tradeoff Note:** Ideal for responsive procedural animation graphs, UI motion springs, and complex material/shader graphs.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Interactive/Graph_ResponsiveSpringsAndBlends`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Graph/Frontier/node_graph_debugger_and_gpu_backend_config.json`: `ir.max_nodes`: 2048 -> **4096**; `ir.max_edges`: 4096 -> **8192**; `ir.max_subgraph_depth`: 16 -> **24**; `ir.max_optimization_passes`: 8 -> **12**; `ir.enable_dce` = true *(pinned)*; `ir.enable_constant_folding` = true *(pinned)*; `ir.reject_osl_script_nodes` = true *(pinned)*; `codegen.metal_language_version_major` = 3 *(pinned)*; `codegen.metal_language_version_minor` = 1 *(pinned)*; `codegen.emit_debug_comments` = false *(pinned)*; `codegen.max_emitted_source_bytes`: 262144 -> **524288**
  - `Graph/blend_config.json`: `default_enter_sec`: 0.15 -> **0.08**; `default_exit_sec`: 0.2 -> **0.12**
  - `Graph/spring_config.json`: `default_omega`: 12.0 -> **18.0**; `default_zeta` = 1.0 *(pinned)*; `default_exp_rate_per_sec`: 8.0 -> **12.0**

#### `Subsystems/Interactive/Hud_4K_CrispMsdf` — 4K Crisp MSDF & Vector-SDF BiDi HUD

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Interactive/Hud_4K_CrispMsdf`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `interactive`, `ui`, `hud`, `4k`, `msdf`, `vector-sdf`, `accessibility`
- **Tradeoff Note:** Eliminates text shimmer under TSR and scales cleanly from 75% to 250% accessibility sizes.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Interactive/Hud_4K_CrispMsdf`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `UI/Frontier/vector_sdf_and_bidi_ui_config.json`: `initial_primitive_capacity`: 1024 -> **2048**; `max_prims_per_tile_slot`: 128 -> **256**; `aa_width_px`: 1.0 -> **0.85**; `reactive_mask_boost`: 1.0 -> **1.35**; `atlas_width_px`: 1024 -> **2048**; `atlas_height_px`: 512 -> **1024**; `atlas_subpixel_phases` = 4 *(pinned)*; `atlas_initial_glyph_cache_capacity`: 1024 -> **2048**; `high_contrast_gain`: 1.35 -> **1.5**; `diegetic_default_tess_x`: 24 -> **32**; `diegetic_default_tess_y`: 8 -> **12**
  - `UI/ui_engine_config.json`: `max_primitives`: 8192 -> **16384**; `initial_node_reserve`: 1024 -> **2048**; `msdf_atlas_width`: 512 -> **2048**; `msdf_atlas_height`: 256 -> **1024**; `msdf_cell_px`: 32 -> **64**; `msdf_px_range`: 4.0 -> **6.0**; `default_appearance.font_size_px`: 22.0 -> **24.0**; `default_appearance.border_width_px`: 1.5 -> **2.0**; `default_appearance.focused_border_width_px`: 3.0 -> **3.5**

#### `Subsystems/Interactive/Input_TightCombatBuffer` — Competitive 8 kHz Subframe Input & Combat Haptics

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Interactive/Input_TightCombatBuffer`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `interactive`, `input`, `8khz`, `subframe`, `haptics`, `combat`
- **Tradeoff Note:** Pairs with Combat/PrecisionFencing_TightParry for crisp parry timing and tactile blade-clash LRA pulses.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Interactive/Input_TightCombatBuffer`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Input/Frontier/adaptive_haptics_and_subframe_input_config.json`: `initial_event_queue_capacity`: 2048 -> **4096**; `expected_polling_rate_hz`: 4000 -> **8000**; `max_prediction_horizon_ms`: 12.0 -> **6.0**; `cursor_kalman_measurement_noise`: 0.35 -> **0.2**; `gyro_kalman_measurement_noise`: 0.08 -> **0.05**; `trigger_max_force_newtons`: 14.0 -> **16.0**; `haptic_max_active_impulses`: 32 -> **64**; `haptic_soft_clip_gain`: 1.25 -> **1.4**; `hold_toggle_debounce_ms`: 35.0 -> **22.0**
  - `Input/input_action_system_config.json`: `default_stick.dead_zone_mode` = scaled_radial *(pinned)*; `default_stick.response_curve`: cubic -> **quadratic**; `default_stick.inner_dead_zone`: 0.14 -> **0.08**; `default_stick.outer_dead_zone`: 0.96 -> **0.98**; `default_stick.exponent`: 2.2 -> **1.7**; `default_stick.sensitivity`: 1.0 -> **1.15**; `trigger_inner_dead_zone`: 0.05 -> **0.02**; `default_analog_threshold`: 0.45 -> **0.25**; `combat_energy_norm_j`: 180.0 -> **140.0**; `haptic_soft_mix_gain`: 1.35 -> **1.55**; `max_haptic_channels`: 16 -> **32**

#### `Subsystems/Interactive/Netcode_RollbackAndEncryptedSync` — Competitive Rollback Netcode & Encrypted Delta Replication

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Interactive/Netcode_RollbackAndEncryptedSync`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `interactive`, `network`, `rollback`, `netcode`, `replication`, `gameplay`
- **Tradeoff Note:** Balances tight melee/duel responsiveness with encrypted packet efficiency over WAN links.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Interactive/Netcode_RollbackAndEncryptedSync`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `Gameplay/ability_system_config.json`: `max_active_effects_per_actor`: 16 -> **32**; `max_abilities_per_actor`: 16 -> **32**; `max_mods_per_effect`: 4 -> **8**
  - `Gameplay/deterministic_net_sync_config.json`: `quantization.pos_bits`: 18 -> **20**; `quantization.vel_bits`: 12 -> **14**; `quantization.quat_comp_bits`: 10 -> **12**; `quantization.pos_dirty_eps_cm`: 0.5 -> **0.25**; `rollback.input_delay_frames`: 2 -> **1**; `rollback.max_rollback_frames`: 16 -> **12**; `interest.max_relevancy_dist_cm`: 15000.0 -> **20000.0**; `interest.initial_tracked_entities`: 256 -> **512**
  - `Gameplay/gameplay_framework_config.json`: `initial_tag_reserve`: 128 -> **256**; `initial_trigger_volumes`: 64 -> **128**; `max_registered_tags`: 512 -> **1024**; `max_attributes`: 32 -> **64**
  - `Network/Frontier/encrypted_delta_replication_config.json`: `transport.min_rto_ms`: 20.0 -> **15.0**; `transport.initial_rtt_ms`: 50.0 -> **35.0**; `transport.pacing_gain`: 1.25 -> **1.35**; `quantization.pos_bits`: 18 -> **20**; `quantization.vel_bits`: 12 -> **14**; `quantization.quat_comp_bits`: 10 -> **12**; `quantization.pos_delta_eps_m`: 0.005 -> **0.0025**; `replication.max_entities`: 1024 -> **2048**; `replication.baseline_history_ticks`: 16 -> **32**; `replication.bandwidth_budget_bytes_per_tick`: 1024 -> **2048**; `lag_compensation.max_tracked_entities`: 32 -> **64**; `lag_compensation.history_ring_ticks`: 64 -> **128**; `lag_compensation.max_rewind_ms`: 250.0 -> **200.0**; `lag_compensation.server_tick_rate_hz`: 60.0 -> **120.0**

#### `Subsystems/Interactive/Vfx_256K_DenseParticles` — Dense 512K GPU Particles, 1080p WBOIT & Coupled DOM

- **Path:** `OrraMetal/Engine/Presets/Subsystems/Interactive/Vfx_256K_DenseParticles`
- **Stack Layer:** `5` — Layer 5 (Subsystem Override)
- **Tags:** `interactive`, `vfx`, `particles`, `wboit`, `dom`, `gpu-vfx`
- **Tradeoff Note:** Powers dense sparks, embers, rain spray, and swirling dust plumes without alpha-sorting artifacts.
- **CLI One-Liner:** `ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Subsystems/Interactive/Vfx_256K_DenseParticles`
- **Exact Module Parameter Deltas (`base -> override`):**
  - `VFX/Frontier/coupled_oit_gpu_vfx_config.json`: `default_max_particles`: 262144 -> **524288**; `max_emitters`: 128 -> **256**; `max_aero_vortices`: 256 -> **512**; `max_aero_shockwaves`: 32 -> **64**; `max_fluid_feedback_bricks`: 1024 -> **2048**; `wboit_width`: 1280 -> **1920**; `wboit_height`: 720 -> **1080**; `dom_resolution`: 256 -> **512**; `rt_max_sub_bounces`: 2 -> **3**; `rt_sub_emit_min_impact_speed_mps`: 1.5 -> **1.1**
  - `VFX/gpu_vfx_config.json`: `default_max_particles`: 262144 -> **524288**; `max_emitters`: 64 -> **256**; `max_ribbon_points`: 256 -> **512**; `max_decals`: 256 -> **512**

---

## 5. Curated Multi-Domain Stacking Recipes & CLI One-Liners

Because presets only declare partial leaf deltas, combining orthogonal subsystem presets produces clean, conflict-free stacks with deterministic left-to-right precedence. Set `P=OrraMetal/Engine/Presets/Subsystems` in your shell to keep command lines compact.

### 5.1 Wet Anamorphic Fencing Duel + Binaural Audio + 5-Sense Predator (Verified Stack 1)

Combines scope 40 mm T/2 cinema optics, storm capillary wetting, razor-tight 120 Hz fencing parries, 3rd-order binaural headphones, and hyper-acute 5-sense predator AI. Verified end-to-end in `SubsystemPresetsValidationTest.cpp`.

**CLI One-Liner (`ORRA_CONFIG_OVERRIDES`):**

```bash
P=OrraMetal/Engine/Presets/Subsystems
ORRA_CONFIG_OVERRIDES="$P/Camera/Anamorphic40mm_T2_Cinema:$P/Materials/StormWet_Capillary:$P/Combat/PrecisionFencing_TightParry:$P/Audio/BinauralHeadphones_Hrtf3rdOrder:$P/AI/ApexPredator_Full5Senses" ./your_orrametal_target
```

**C++20 `ConfigRegistry` Snippet:**

```cpp
engine::core::ConfigRegistry registry;
const std::filesystem::path sub = "OrraMetal/Engine/Presets/Subsystems";
registry.addOverrideSearchRoot( sub / "Camera" / "Anamorphic40mm_T2_Cinema" );
registry.addOverrideSearchRoot( sub / "Materials" / "StormWet_Capillary" );
registry.addOverrideSearchRoot( sub / "Combat" / "PrecisionFencing_TightParry" );
registry.addOverrideSearchRoot( sub / "Audio" / "BinauralHeadphones_Hrtf3rdOrder" );
registry.addOverrideSearchRoot( sub / "AI" / "ApexPredator_Full5Senses" );
```

> **Stack Note:** Zero module overlap across all 5 presets; untouched base defaults (e.g., `max_focal_mm=600.0`, `moss_growth_tau_hours=180.0`) remain intact.

### 5.2 Arctic Blue-Hour North-Sea Superstorm on Apple Pro Display XDR 1600-Nit (Verified Stack 2)

Full 18-core M5 Max throughput driving a cyclonic Nubis3 superstorm over Beaufort-9 JONSWAP ocean swells, lit by high-ozone arctic twilight sky and mastered to 1600-nit Apple XDR EDR.

**CLI One-Liner (`ORRA_CONFIG_OVERRIDES`):**

```bash
P=OrraMetal/Engine/Presets/Subsystems
ORRA_CONFIG_OVERRIDES="$P/Core/AllCore_MaxThroughput:$P/Streaming/ZeroHitch_4K_NvmeDirect:$P/Render/MaxFidelity_HybridRT_GI:$P/Lighting/ArcticBlueHour_PhysicalSky:$P/Color/AppleXDR_1600Nit_EDR:$P/World/Superstorm_Nubis3_Clouds:$P/Physics/Ocean_RoughStorm_JONSWAP:$P/Navigation/RollingShip_MovingDeck" ./your_orrametal_target
```

**C++20 `ConfigRegistry` Snippet:**

```cpp
engine::core::ConfigRegistry registry;
const std::filesystem::path sub = "OrraMetal/Engine/Presets/Subsystems";
registry.addOverrideSearchRoot( sub / "Core" / "AllCore_MaxThroughput" );
registry.addOverrideSearchRoot( sub / "Streaming" / "ZeroHitch_4K_NvmeDirect" );
registry.addOverrideSearchRoot( sub / "Render" / "MaxFidelity_HybridRT_GI" );
registry.addOverrideSearchRoot( sub / "Lighting" / "ArcticBlueHour_PhysicalSky" );
registry.addOverrideSearchRoot( sub / "Color" / "AppleXDR_1600Nit_EDR" );
registry.addOverrideSearchRoot( sub / "World" / "Superstorm_Nubis3_Clouds" );
registry.addOverrideSearchRoot( sub / "Physics" / "Ocean_RoughStorm_JONSWAP" );
registry.addOverrideSearchRoot( sub / "Navigation" / "RollingShip_MovingDeck" );
```

> **Stack Note:** Note: `Lighting/ArcticBlueHour_PhysicalSky` overrides `Render/PostProcess/post_process_config.json` fog tint cleanly; `Render/MaxFidelity_HybridRT_GI` sets full-res RT reflections and ReSTIR GI.

### 5.3 Hero Film Close-Up & LookDev Calibration Stack (Verified Stack 3)

Uncompromised character lookdev & cutscene inspection: 12-weight 512-bone anatomical rig, 96-AU FACS facial micro-saccades, 256-FACS unbounded sequencer, 240 Hz trained-dancer biomechanics, 200 mm Alexa 65 telephoto portrait lens, 3-point studio lighting, and Blender-consistent Rec.709 AgX.

**CLI One-Liner (`ORRA_CONFIG_OVERRIDES`):**

```bash
P=OrraMetal/Engine/Presets/Subsystems
ORRA_CONFIG_OVERRIDES="$P/Streaming/WarmUma_InstantMount:$P/Render/CleanReference_Debug:$P/Lighting/Studio_KeyFillRim:$P/Camera/Telephoto200mm_Portrait:$P/Color/Rec709_AgX_Broadcast:$P/Rigging/HeroAnatomical_12Weights_400Bones:$P/Rigging/FacialCloseUp_96AU_FACS:$P/Animation/FluidLocomotion_MotionMatching:$P/Biomechanics/TrainedDancer_240Hz_Anatomical:$P/Cinematics/HeroCutscene_256FACS_Unbounded" ./your_orrametal_target
```

**C++20 `ConfigRegistry` Snippet:**

```cpp
engine::core::ConfigRegistry registry;
const std::filesystem::path sub = "OrraMetal/Engine/Presets/Subsystems";
registry.addOverrideSearchRoot( sub / "Streaming" / "WarmUma_InstantMount" );
registry.addOverrideSearchRoot( sub / "Render" / "CleanReference_Debug" );
registry.addOverrideSearchRoot( sub / "Lighting" / "Studio_KeyFillRim" );
registry.addOverrideSearchRoot( sub / "Camera" / "Telephoto200mm_Portrait" );
registry.addOverrideSearchRoot( sub / "Color" / "Rec709_AgX_Broadcast" );
registry.addOverrideSearchRoot( sub / "Rigging" / "HeroAnatomical_12Weights_400Bones" );
registry.addOverrideSearchRoot( sub / "Rigging" / "FacialCloseUp_96AU_FACS" );
registry.addOverrideSearchRoot( sub / "Animation" / "FluidLocomotion_MotionMatching" );
registry.addOverrideSearchRoot( sub / "Biomechanics" / "TrainedDancer_240Hz_Anatomical" );
registry.addOverrideSearchRoot( sub / "Cinematics" / "HeroCutscene_256FACS_Unbounded" );
```

> **Stack Note:** `Rigging/FacialCloseUp_96AU_FACS` is stacked *after* `Rigging/HeroAnatomical_12Weights_400Bones` so its tighter `wrinkle_compress_range=0.14` refines facial micro-wrinkles while retaining all 512-bone/12-weight DQS settings.

### 5.4 100K Living City & Urban Siege Destruction Showcase

Pushes Apple Silicon M5 Max to full scale: 18-core AllCore throughput, 100K GPU crowds, 4,096 tiered crowd animation batching, 4-weight lean crowd rigs, 256x256 4-layer NEON flow fields, 131K GPU LBVH debris collision, 128 fracture islands, and 512K WBOIT VFX particles.

**CLI One-Liner (`ORRA_CONFIG_OVERRIDES`):**

```bash
P=OrraMetal/Engine/Presets/Subsystems
ORRA_CONFIG_OVERRIDES="$P/Core/AllCore_MaxThroughput:$P/Streaming/ZeroHitch_4K_NvmeDirect:$P/Render/Balanced_60fps_TSR:$P/World/DestructibleUrban_Fracture:$P/Physics/Collision_65K_GpuLbvh_Debris:$P/AI/HighDensity_ORCA_Crowd:$P/Navigation/SwarmHorde_NeonFlowField:$P/Rigging/FastCrowd_4Weights_Lean:$P/Animation/CrowdLod_BatchedAnim:$P/Interactive/Vfx_256K_DenseParticles" ./your_orrametal_target
```

**C++20 `ConfigRegistry` Snippet:**

```cpp
engine::core::ConfigRegistry registry;
const std::filesystem::path sub = "OrraMetal/Engine/Presets/Subsystems";
registry.addOverrideSearchRoot( sub / "Core" / "AllCore_MaxThroughput" );
registry.addOverrideSearchRoot( sub / "Streaming" / "ZeroHitch_4K_NvmeDirect" );
registry.addOverrideSearchRoot( sub / "Render" / "Balanced_60fps_TSR" );
registry.addOverrideSearchRoot( sub / "World" / "DestructibleUrban_Fracture" );
registry.addOverrideSearchRoot( sub / "Physics" / "Collision_65K_GpuLbvh_Debris" );
registry.addOverrideSearchRoot( sub / "AI" / "HighDensity_ORCA_Crowd" );
registry.addOverrideSearchRoot( sub / "Navigation" / "SwarmHorde_NeonFlowField" );
registry.addOverrideSearchRoot( sub / "Rigging" / "FastCrowd_4Weights_Lean" );
registry.addOverrideSearchRoot( sub / "Animation" / "CrowdLod_BatchedAnim" );
registry.addOverrideSearchRoot( sub / "Interactive" / "Vfx_256K_DenseParticles" );
```

> **Stack Note:** Balances massive simulation counts with `Render/Balanced_60fps_TSR` dynamic resolution scaling and `FastCrowd_4Weights_Lean` skinning.

### 5.5 Ultra-Lean 128 MiB Laptop / Battery Play

Minimizes RAM pressure and idle power draw on 8-16 GiB laptops while preserving responsive 60 Hz combat, sharp HUD legibility, and stealth acoustic cues.

**CLI One-Liner (`ORRA_CONFIG_OVERRIDES`):**

```bash
P=OrraMetal/Engine/Presets/Subsystems
ORRA_CONFIG_OVERRIDES="$P/Core/UltraLean_MinimalFootprint:$P/Streaming/Laptop_TinyPool_128MiB:$P/Render/Balanced_60fps_TSR:$P/Color/Rec709_AgX_Broadcast:$P/AI/AcousticTripwire_100Byte:$P/Cinematics/GameplayBarks_ZeroAlloc_Lean:$P/Interactive/Hud_4K_CrispMsdf" ./your_orrametal_target
```

**C++20 `ConfigRegistry` Snippet:**

```cpp
engine::core::ConfigRegistry registry;
const std::filesystem::path sub = "OrraMetal/Engine/Presets/Subsystems";
registry.addOverrideSearchRoot( sub / "Core" / "UltraLean_MinimalFootprint" );
registry.addOverrideSearchRoot( sub / "Streaming" / "Laptop_TinyPool_128MiB" );
registry.addOverrideSearchRoot( sub / "Render" / "Balanced_60fps_TSR" );
registry.addOverrideSearchRoot( sub / "Color" / "Rec709_AgX_Broadcast" );
registry.addOverrideSearchRoot( sub / "AI" / "AcousticTripwire_100Byte" );
registry.addOverrideSearchRoot( sub / "Cinematics" / "GameplayBarks_ZeroAlloc_Lean" );
registry.addOverrideSearchRoot( sub / "Interactive" / "Hud_4K_CrispMsdf" );
```

> **Stack Note:** Keeps combined streaming heap/texture pool under ~144 MiB and parks idle CPU threads after 20 us.

### 5.6 Esports / Competitive QA Determinism, Rollback Netcode & 1-Hour Desync Replay

Locks deterministic low-jitter scheduling, 8 kHz subframe input, 120 Hz precision fencing, encrypted 120 Hz rollback netcode, HMAC full-fsync save journaling, 1-hour LZFSE desync bisector recording, and Perfetto profiling.

**CLI One-Liner (`ORRA_CONFIG_OVERRIDES`):**

```bash
P=OrraMetal/Engine/Presets/Subsystems
ORRA_CONFIG_OVERRIDES="$P/Core/LowJitter_Deterministic:$P/Combat/PrecisionFencing_TightParry:$P/Animation/SnappyCombat_MotionWarping:$P/Interactive/Input_TightCombatBuffer:$P/Interactive/Netcode_RollbackAndEncryptedSync:$P/Persistence/Hardcore_HmacJournal_FullSync:$P/Persistence/Tournament_1Hour_DesyncReplay:$P/Interactive/DevTools_PerfettoAndDebugDraw" ./your_orrametal_target
```

**C++20 `ConfigRegistry` Snippet:**

```cpp
engine::core::ConfigRegistry registry;
const std::filesystem::path sub = "OrraMetal/Engine/Presets/Subsystems";
registry.addOverrideSearchRoot( sub / "Core" / "LowJitter_Deterministic" );
registry.addOverrideSearchRoot( sub / "Combat" / "PrecisionFencing_TightParry" );
registry.addOverrideSearchRoot( sub / "Animation" / "SnappyCombat_MotionWarping" );
registry.addOverrideSearchRoot( sub / "Interactive" / "Input_TightCombatBuffer" );
registry.addOverrideSearchRoot( sub / "Interactive" / "Netcode_RollbackAndEncryptedSync" );
registry.addOverrideSearchRoot( sub / "Persistence" / "Hardcore_HmacJournal_FullSync" );
registry.addOverrideSearchRoot( sub / "Persistence" / "Tournament_1Hour_DesyncReplay" );
registry.addOverrideSearchRoot( sub / "Interactive" / "DevTools_PerfettoAndDebugDraw" );
```

> **Stack Note:** Captures 60 Hz deterministic inputs + 30 s keyframes + subsystem digests in <1 MiB/hour while maintaining strict HMAC save barriers.

### 5.7 Animation Blocking & Studio CI Asset Cooking Gate

Pre-rigged studio authoring workflow pairing 1920x1080 anatomical wireframe panels, strict foot-slide / hinged-waist modeling audits, clean unfiltered reference rendering, neutral Khronos PBR calibration, and strict 12-weight hero or 8-weight CI cooking gates.

**CLI One-Liner (`ORRA_CONFIG_OVERRIDES`):**

```bash
P=OrraMetal/Engine/Presets/Subsystems
ORRA_CONFIG_OVERRIDES="$P/Core/LowJitter_Deterministic:$P/Render/CleanReference_Debug:$P/Lighting/Studio_KeyFillRim:$P/Color/NeutralLookDev_Linear:$P/Cooker/HeroAsset_12Weights_Unbounded:$P/Interactive/BlockingStudio_WireframeAndGraph:$P/Interactive/DevTools_PerfettoAndDebugDraw" ./your_orrametal_target
```

**C++20 `ConfigRegistry` Snippet:**

```cpp
engine::core::ConfigRegistry registry;
const std::filesystem::path sub = "OrraMetal/Engine/Presets/Subsystems";
registry.addOverrideSearchRoot( sub / "Core" / "LowJitter_Deterministic" );
registry.addOverrideSearchRoot( sub / "Render" / "CleanReference_Debug" );
registry.addOverrideSearchRoot( sub / "Lighting" / "Studio_KeyFillRim" );
registry.addOverrideSearchRoot( sub / "Color" / "NeutralLookDev_Linear" );
registry.addOverrideSearchRoot( sub / "Cooker" / "HeroAsset_12Weights_Unbounded" );
registry.addOverrideSearchRoot( sub / "Interactive" / "BlockingStudio_WireframeAndGraph" );
registry.addOverrideSearchRoot( sub / "Interactive" / "DevTools_PerfettoAndDebugDraw" );
```

> **Stack Note:** Swap `Cooker/HeroAsset_12Weights_Unbounded` for `Cooker/StrictStudio_12Canary_8Weights` when auditing general world prop bundles.

---

## 6. Manifest Schema Contract, Custom Preset Authoring & Strict Validation

### 6.1 Required `preset_manifest.json` Schema

Every preset folder under `OrraMetal/Engine/Presets/Subsystems/<Domain>/<PresetName>/` must contain a strict RFC 8259 `preset_manifest.json` adhering to this contract (natively compatible with both `SubsystemPresetsValidationTest.cpp` and `Engine/Core/PresetLibrary.hpp`):

```json
{
  "schema_version": 1,
  "id": "Subsystems/Camera/Anamorphic40mm_T2_Cinema",
  "category": "Subsystems",
  "domain": "Camera",
  "title": "Anamorphic 40mm T/2.0 Cinema Prime",
  "summary": "Concise 1-2 sentence technical description of intent and visible/behavioral effect.",
  "recommended_stack_layer": 3,
  "tags": ["camera", "anamorphic", "40mm", "cinema"],
  "overridden_modules": [
    "Camera/camera_director_config.json",
    "Camera/optical_filters_and_film_config.json",
    "Camera/physical_lens_config.json"
  ],
  "tradeoffs": {
    "cpu_impact": "negligible",
    "gpu_impact": "low-medium (16px oval DoF CoC + halation glare pyramid)",
    "memory_impact": "negligible",
    "notes": "Delivers 2.39:1 scope framing feel and subtle highlight bloom."
  }
}
```

| Field | JSON Type | Constraints |
|---|---|---|
| `schema_version` | `int` | Must be `1`. |
| `id` | `string` | Must equal `Subsystems/<Domain>/<PresetName>` and be globally unique. |
| `category` | `string` | Must be `"Subsystems"`. |
| `domain` | `string` | Must match the parent `<Domain>` folder name verbatim. |
| `title` | `string` | Non-empty human-readable preset display title. |
| `summary` | `string` | Non-empty 1-2 sentence technical overview. |
| `recommended_stack_layer` | `int` | Integer in `[1, 5]` (`1` Runtime/Hardware, `2` Genre, `3` LookDev/Art, `4` Authoring/Tooling, `5` Subsystem Override). |
| `tags` | `string[]` | 1-32 non-empty lowercase search/filter tags. |
| `overridden_modules` | `string[]` | Exact sorted list of `<Subdir>/<module>_config.json` files present in the preset folder (1-to-1 with `Engine/Config/**`). |
| `tradeoffs` | `object` | Required keys `cpu_impact`, `gpu_impact`, `memory_impact`, `notes` (all non-empty strings). |

### 6.2 Adding a New Subsystem Preset in 3 Steps

1. **Create the Preset Directory:** `mkdir -p OrraMetal/Engine/Presets/Subsystems/<Domain>/<PresetName>/<Subdir>`
2. **Write Partial Deep-JSON Overlays & Manifest:** Copy only the keys you want to override from `OrraMetal/Engine/Config/<Subdir>/<module>_config.json` (matching integer vs floating-point JSON types verbatim and preserving `"schema_version": 1`), then add `preset_manifest.json` listing all overlay paths in `overridden_modules`.
3. **Run Automated Strict Validation:** Execute `SubsystemPresetsValidationTest.cpp` (automatically discovers every preset under `Engine/Presets/Subsystems/` with zero registration boilerplate!) and `Tools/check-config-mirror.py`:

```bash
# Compile & execute strict schema + deep-subset + live C++ fromConfig() + stacking validation
Tools/orra lock -- bash -lc '
  xcrun clang++ -std=c++20 -O3 -Wall -Wextra -Werror \
    -IOrraMetal/Engine/Compat -IAliceSlop/Source/AliceSlop -IOrraMetal \
    OrraMetal/tests/SubsystemPresetsValidationTest.cpp \
    -o /tmp/SubsystemPresetsValidationTest -lcompression -framework Accelerate && \
    /tmp/SubsystemPresetsValidationTest
'

# Verify mirror integrity & Engine/Game boundary hygiene
Tools/orra mirror --include-tests
```

### 6.3 What `SubsystemPresetsValidationTest.cpp` Guarantees Automatically

- **100% Manifest Integrity:** Rejects missing fields, duplicate preset IDs, mismatched folder/domain names, or unlisted/missing overlay files across both Subsystem Catalog manifests (`category: "Subsystems"` + `domain` + `tradeoffs`) and sibling `PresetLibrary.hpp` domain manifests.
- **100% 1-to-1 Base Mirror Alignment:** Every overlay `<Subdir>/<module>_config.json` must resolve to an existing base file in `OrraMetal/Engine/Config/`.
- **Zero Unknown Keys / Zero Type Drift:** Recursive deep-subset validation checks every leaf key path and exact `ConfigValueKind` (`Bool`, `Int`, `Double`, `String`, `Array`, `Object`) plus post-merge value propagation.
- **Live C++ `fromConfig()` Acceptance:** Exercises 60 live C++ engine schema parsers across all 21 domains through `ConfigRegistry::addOverrideSearchRoot(...)` to prove every enum literal, power-of-two constraint, numeric bound, and cross-field invariant passes.
- **Multi-Domain Stacking & CLI `ORRA_CONFIG_OVERRIDES`:** Verifies 6 realistic multi-domain stacks, later-root-wins precedence, untouched base field preservation, and 5 loud negative controls (`UnknownKey`, `TypeMismatch`, `RangeViolation`, `MissingRequiredKey`).
