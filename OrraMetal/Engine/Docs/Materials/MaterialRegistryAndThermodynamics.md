# OrraMetal Studio Reference Manual — Material Registry, Shared CPU/Metal Trait ABI & Coupled Surface Thermodynamics

**Subsystem Scope:** `Engine/Materials/MaterialTraits.hpp` · `Engine/Config/Materials/material_traits_config.json` · `tests/MaterialsFluidGasTest.mm`
**Namespace:** `engine::materials` (helpers in `engine::materials::detail`)
**Config Key (`ConfigRegistry`):** `registry.loadEngine<MaterialTraitsConfig>("Materials/MaterialTraits")` → slot key `"Engine/Materials/MaterialTraits"`
**Related Manuals:** [OrraShaderSystemAndOpticalTransport.md](../Shaders/OrraShaderSystemAndOpticalTransport.md) · [SubstrateMaterialsAndGraphCompiler.md](SubstrateMaterialsAndGraphCompiler.md) · [WeatheringAndFrontierMaterials2030.md](WeatheringAndFrontierMaterials2030.md) · [UnitsConfigBootstrapAndStudioFacades.md](../API/UnitsConfigBootstrapAndStudioFacades.md)
**Target Audience:** Rendering engineers, physics & gameplay engineers, audio designers, technical artists, world builders, and engine tools programmers.

---

## Table of Contents

1. [Executive Architecture & Design Invariants](#1-executive-architecture--design-invariants)
2. [System Topology, Dataflow & Decision Architecture](#2-system-topology-dataflow--decision-architecture)
3. [Shared CPU (C++20) ↔ Metal GPU (MSL) ABI & Byte-Exact Struct Layouts](#3-shared-cpu-c20--metal-gpu-msl-abi--byte-exact-struct-layouts)
4. [Enumerations, Constants & Bitmask Composition Semantics](#4-enumerations-constants--bitmask-composition-semantics)
5. [Unbounded Dynamically Auto-Rehashing `MaterialLibrary`](#5-unbounded-dynamically-auto-rehashing-materiallibrary)
6. [Complete 73-Archetype Calibrated Baseline Catalog](#6-complete-73-archetype-calibrated-baseline-catalog)
7. [Coupled Surface Thermodynamics & Time-Evolving Physics](#7-coupled-surface-thermodynamics--time-evolving-physics)
8. [Location-Aware Deterministic Synthesizer (`synthesizeLocalMaterial`)](#8-location-aware-deterministic-synthesizer-synthesizelocalmaterial)
9. [Complete C++20 API Reference](#9-complete-c20-api-reference)
10. [Strict JSON Configuration Schema & Override Layering](#10-strict-json-configuration-schema--override-layering)
11. [Cross-System Couplings (Physics, Combat, Acoustics, Fluids & Rendering)](#11-cross-system-couplings-physics-combat-acoustics-fluids--rendering)
12. [Production Recipes & External Registration Cookbooks](#12-production-recipes--external-registration-cookbooks)
13. [Verification, Live GPU Parity & Performance Roofline](#13-verification-live-gpu-parity--performance-roofline)
14. [Audit Notes: Subtle Header, Baseline & Config Nuances](#14-audit-notes-subtle-header-baseline--config-nuances)
15. [Troubleshooting & Diagnostic Runbook](#15-troubleshooting--diagnostic-runbook)
16. [Deterministic Hashing, Course Indexing & Complete `kStockBaselines[32]` GPU Table](#16-deterministic-hashing-course-indexing--complete-kstockbaselines32-gpu-table)

---

## 1. Executive Architecture & Design Invariants

`Engine/Materials/MaterialTraits.hpp` is OrraMetal's foundational physical-material authority. Rather than duplicating ad-hoc friction constants inside rigid-body physics, albedo values inside shaders, sorptivity curves inside hydrology, and ring frequencies inside audio banks, every subsystem queries one unified, dual-compiled (`#ifdef __METAL_VERSION__`) source of truth.

### Core Architectural Guarantees

| Invariant | Concrete Mechanism | Verified File Reference |
| :--- | :--- | :--- |
| **Single-Header CPU ↔ GPU Parity** | `MaterialTraits.hpp` compiles unmodified under both Apple Clang C++20 (`simd_float{2,3,4}`) and Metal Shading Language (`metal::float{2,3,4}`). Every ABI struct is `static_assert`-locked to multiples of 16 bytes. | `MaterialTraits.hpp:6-35`, `199-463` |
| **Zero-Divergence Procedural Synthesis** | `synthesizeLocalMaterial(LocalMaterialQuery)` uses identical unsigned Feistel bit-mixing (`mPermute`, `mGrain`, `mWard`), integer course indexing (`mCourseIndex`), and IEEE-754 float math on CPU and GPU. Live Metal GPU parity test asserts exact discrete equality on `primaryStockId`, `depositStockId`, `activeTraits`, `variationHash` and `maxRelDiff < 1e-4` across 256 randomized world samples. | `MaterialTraits.hpp:107-122`, `678-962`; `MaterialsFluidGasTest.mm:690-762` |
| **Unbounded Dynamic Material Registry** | `MaterialLibrary` uses a Structure-of-Arrays (SoA) trait store indexed by a dynamically auto-rehashing power-of-two open-addressing UUID hash table. Default `initial_material_capacity = 256`, `max_materials = 0` (unbounded), `max_load_factor = 0.65`. Optional hard ceilings throw `std::overflow_error` loudly instead of truncating or silently overwriting slots. | `MaterialTraits.hpp:2496-2502`, `2694-3276` |
| **1-to-1 Calibrated 73-Record Baseline** | `MaterialLibrary::standard()` / `defaultTable()` ships pre-populated with **73 physically calibrated archetypes** (18 Matter, 32 Fabric Stocks, 12 Textiles, 5 Deposits, 6 Liquids) matching `Engine/Config/Materials/material_traits_config.json` UUID-for-UUID and field-for-field. | `MaterialTraits.hpp:1114-2492`; `material_traits_config.json:28-1730` |
| **Coupled Multiphysics Continuity** | Capillary Washburn imbibition (`h(t) ~ sqrt(t)`), UNESCO brine freezing-point depression (`T_f = 273.1525 - 0.054 * S`), glaze-vs-rime ice phase mechanics, moisture swelling/softening, Biot viscous pore-mute acoustics, and deposit erosion/binding are solved analytically in lockstep from the same trait records. | `MaterialTraits.hpp:328-424`, `798-945` |
| **Fail-Loudly Strict JSON Loading** | `MaterialTraitsConfig::fromConfig()` parses via `engine::core::ConfigReader` with `requireSchemaVersion(1)`, strict range clamping, canonical 36-char RFC 4122 UUID verification, and `finishStrict()` rejection of misspelled or unknown keys. | `MaterialTraits.hpp:2524-2686` |

### Dual-Path Evaluation Model

OrraMetal separates **Authored Static Catalog Queries** (CPU SoA `MaterialLibrary`, arbitrary runtime extensions, full 73+ archetypes) from **Location-Anchored Procedural Field Queries** (`synthesizeLocalMaterial`, shared CPU + Metal compute/fragment shaders, zero-memory-fetch urban architectural synthesis):

- Use **`MaterialLibrary`** when an entity, collider, armor plate (`PartBreakSystem`), garment mesh, liquid body, or VFX emitter holds an explicit `MaterialId`, `Uuid`, `legacyMatterSlot`, or `fabricStockId` (or registers custom project/DLC materials dynamically at runtime).
- Use **`synthesizeLocalMaterial(LocalMaterialQuery)`** when shading or querying architectural urban surfaces (carriageways, channels, kerbs, footways, masonry walls, roofs, canals) where per-stone variation, mortar joint proximity, tidal capillary bands, biofilm algae, traffic polish, Washburn wetness duration, and frost/black-ice transitions must evaluate identically in CPU physics raycasts and Metal fragment/compute shaders without streaming giant material-ID textures.

---

## 2. System Topology, Dataflow & Decision Architecture

### 2.1 End-to-End Material Pipeline Dataflow

```mermaid
flowchart LR
    JSON["material_traits_config.json (73 Baseline Records)"] --> CFG["ConfigRegistry::loadEngine (Strict Schema v1 + Overrides)"]
    OV["Project Overrides (ORRA_CONFIG_OVERRIDES / addOverrideSearchRoot)"] --> CFG
    DEF["MaterialTraitsConfig::defaults (Compile-Time Fallback)"] --> LIB["MaterialLibrary (SoA Trait Tables + O(1) UUID Hash)"]
    CFG --> LIB
    EXT["Runtime C++ Registration (registerCustomMaterial / register*)"] --> LIB

    LIB --> PHYS["Rigid Physics & PartBreakSystem (MechanicalTrait)"]
    LIB --> CLOTH["XPBD Cloth & Garment Sim (TextileTrait + PorousTrait)"]
    LIB --> AUDIO["Decima Audio Synthesis (BulkTrait + AcousticFractureResponse)"]
    LIB --> GPU_UP["Metal Buffer Upload (std::span SoA Views)"]

    Q["LocalMaterialQuery (64 B World Pos, Zone, Tide, Wetness, Temp)"] --> SYNTH["synthesizeLocalMaterial (Dual C++20 / MSL)"]
    BASE["kStockBaselines[32] (O(1) Constant Table)"] --> SYNTH
    SYNTH --> WB["washburnImbibition (Capillary h ~ sqrt(t))"]
    SYNTH --> FR["evaluateFrostPhase (Brine Depression + Glaze/Rime)"]
    WB --> AC["synthesizeAcousticFracture (Biot Pore Mute + Stiffness)"]
    FR --> AC
    AC --> PROF["LocalMaterialProfile (352 B Identical CPU & GPU)"]
```

### 2.2 Decision Tree: Selecting the Right Material Lookup or Registration Path

```mermaid
flowchart TD
    START["Need Material Properties at Runtime"] --> Q1{"Surface Defined by Architectural World Coords (Street / Wall / Roof / Canal)?"}
    Q1 -- "Yes" --> Q2{"Need Identical CPU Physics + GPU Shader Evaluation with Zero Texture Fetches?"}
    Q2 -- "Yes" --> USE_SYNTH["Call synthesizeLocalMaterial(LocalMaterialQuery)"]
    Q2 -- "No (Authored Custom Material Map)" --> USE_LIB_CHECK
    Q1 -- "No (Entity, Prop, Armor, Cloth, Liquid, VFX)" --> USE_LIB_CHECK{"Using Built-In 73 Calibrated Archetypes?"}

    USE_LIB_CHECK -- "Yes, Unmodified Engine Defaults" --> STD["MaterialLibrary::standard() (Zero-Alloc Singleton)"]
    USE_LIB_CHECK -- "Yes, With Project JSON Overrides" --> LOAD_CFG["ConfigRegistry::loadEngine -> loadMaterialCatalogFromConfig()"]
    USE_LIB_CHECK -- "No, Need New Project / Gameplay Material" --> Q3{"Fits a Domain Record Schema (Matter / Fabric / Textile / Deposit / Liquid)?"}

    Q3 -- "Yes" --> Q4{"Authored Data-Driven or Runtime Procedural?"}
    Q4 -- "Data-Driven" --> JSON_OV["Add Entry to Override material_traits_config.json"]
    Q4 -- "Runtime C++" --> REG_SPEC["Call registerMatter / registerFabricStock / registerTextile / registerDeposit / registerLiquid"]
    Q3 -- "No (Bespoke Trait Combination)" --> REG_CUST["Call registerCustomMaterial(uuid, &bulk, &mech, ...)"]
```

### 2.3 `MaterialLibrary` Dynamic Rehash & Capacity Lifecycle (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> EmptyInit: createEmpty(regCfg)
    [*] --> Populated: MaterialLibrary() / buildFromConfig(cfg)

    EmptyInit --> Ready: resetStorage(initial_material_capacity=256)
    Populated --> Ready: populateFromConfig(73 records, cap=256, lf=0.285)

    Ready --> CapacityCheck: register*() / appendArchetype()
    Ready --> PrewarmCheck: reserveMaterials(N)

    CapacityCheck --> CeilingViolation: max_materials > 0 and size >= max_materials
    PrewarmCheck --> CeilingViolation: max_materials > 0 and N > max_materials
    CeilingViolation --> Ready: throws std::overflow_error (Table Unmodified)

    CapacityCheck --> LoadFactorCheck: Within Policy Ceiling (or max_materials == 0)
    LoadFactorCheck --> DirectInsert: targetCount <= floor(cap * maxLoadFactor)
    LoadFactorCheck --> Rehash2x: targetCount > floor(cap * maxLoadFactor)

    PrewarmCheck --> RehashTarget: requiredTableCapacityFor(N) > cap
    PrewarmCheck --> Ready: Vectors Reserved (No Rehash Needed)

    Rehash2x --> DirectInsert: Allocate 2x Power-of-Two Table, Re-Insert All UUIDs, Swap tableMask_
    RehashTarget --> Ready: Allocate Next Power-of-Two Table, Re-Insert All UUIDs, Swap tableMask_

    DirectInsert --> SecondaryIndexUpdate: Push SoA Traits + UUID + Linear-Probe Slot
    SecondaryIndexUpdate --> Ready: Auto-Resize matterSlotIndex_ / fabricStockIndex_ if Needed
```

### 2.4 Startup & Hot-Reload Sequence (`sequenceDiagram`)

```mermaid
sequenceDiagram
    participant App as Engine Startup / Tools
    participant Reg as engine::core::ConfigRegistry
    participant Disk as Engine + Override JSON Files
    participant Cfg as MaterialTraitsConfig
    participant Lib as MaterialLibrary

    App->>Reg: addOverrideSearchRoot("Project/Overrides")
    App->>Reg: loadEngine<MaterialTraitsConfig>("Materials/MaterialTraits")
    Reg->>Disk: Read Engine/Config/Materials/material_traits_config.json
    Reg->>Disk: Deep-merge matching override JSONs + ORRA_CONFIG_OVERRIDES
    Reg->>Cfg: MaterialTraitsConfig::fromConfig(mergedObj, path)
    Cfg->>Cfg: requireSchemaVersion(1), parse registry, synthesis, 5 catalogs
    Cfg->>Cfg: Verify total <= max_materials (when > 0) & finishStrict()
    alt Validation Succeeds
        Cfg-->>Reg: configOk(MaterialTraitsConfig)
        Reg-->>App: const MaterialTraitsConfig*
        App->>Lib: loadMaterialCatalogFromConfig(registry)
        Lib->>Lib: resetStorage(regCfg, total) + register 5 catalog arrays
        Lib-->>App: ConfigResult<MaterialLibrary> (Ready)
    else Schema / Range / Unknown Key / UUID Error
        Cfg-->>Reg: configErr(ConfigError with file:line:col)
        Reg-->>App: Failure (Previous Generation Preserved on Hot-Reload)
    end
```

---

## 3. Shared CPU (C++20) ↔ Metal GPU (MSL) ABI & Byte-Exact Struct Layouts

Every trait and query/response structure in `Engine/Materials/MaterialTraits.hpp` is compiled identically by C++20 and Metal Shading Language. On C++, `Vec2`/`Vec3`/`Vec4` alias Apple `<simd/simd.h>` (`simd_float2`, `simd_float3`, `simd_float4`); on Metal (`__METAL_VERSION__`), they alias `metal::float2`, `metal::float3`, `metal::float4`. All structs are strictly 16-byte aligned and verified by compile-time `static_assert(sizeof(...))` guards.

### 3.1 ABI Struct Summary Matrix

| Struct | Byte Size | Alignment | Primary Role | SoA Table in `MaterialLibrary`? |
| :--- | :---: | :---: | :--- | :---: |
| `BulkTrait` | **16 B** | 4 B | Mass density, bulk modulus, acoustic impedance, P-wave speed | Yes (`bulkTable()`) |
| `PorousTrait` | **48 B** | 4 B | Porosity, pore radius, Washburn sorptivity, hydraulic conductivity, contact angles, Manning $n$, swelling, drainage | Yes (`porousTable()`) |
| `MechanicalTrait` | **48 B** | 4 B | Elasticity, Poisson's ratio, yield, fracture toughness, dry/wet/worn friction, restitution, wear durability, compliance, strengths | Yes (`mechanicalTable()`) |
| `ThermalTrait` | **32 B** | 4 B | Specific heat, conductivity, emissivity, latent heat, melt/boil/ignition temps, thermal expansion | Yes (`thermalTable()`) |
| `TextileTrait` | **32 B** | 4 B | Areal mass, warp/weft/bias stiffness, bending rigidity, wet mass uptake, tear threshold, relaxation time | Yes (`textileTable()`) |
| `OpticalTrait` | **48 B** | 16 B | Linear albedo + roughness (`Vec4`), coating tint + IOR (`Vec4`), micro-roughness, metallic, SSS radius, wet darken factor | Yes (`opticalTable()`) |
| `DepositTrait` | **32 B** | 4 B | Grain density/diameter, erosion & deposition shear thresholds, erodibility, wet binding, capture & launch speeds | Yes (`depositTable()`) |
| `AnisotropyTrait` | **32 B** | 4 B | Tangent direction XY, optical anisotropy, directional friction & sorptivity ratios, grain pitch, groove depth | No (Procedural in `LocalMaterialProfile`) |
| `AcousticFractureResponse` | **32 B** | 4 B | Effective impedance, impact ring Hz, damping, brittle fracture energy, impact gain, wet mute, ice crack threshold, scuff scale | No (Synthesized on demand) |
| `MaterialArchetype` | **48 B** | 4 B | Material ID, trait bitmask, legacy/fabric slots, 7 SoA trait indices, group ID | Yes (`archetypes()`) |
| `WashburnState` | **16 B** | 4 B | Penetration depth (m), absorbed mass ($\text{kg/m}^2$), pore saturation $[0,1]$, moisture swelling strain | Transient output |
| `FrostPhaseState` | **32 B** | 4 B | Brine freezing point (K), ice fraction, glaze ratio, effective friction, ice crust toughness, roughness target, IOR, stiffness boost | Transient output |
| `LocalMaterialQuery` | **64 B** | 16 B | World position + tide (`Vec4`), district, zone, shelter, age, wear, wetness, duration, temp, salinity, frost, mud/snow, seed | GPU input buffer |
| `LocalMaterialProfile` | **352 B** | 16 B | Complete synthesized material state (IDs, mask, hash, 8 trait blocks, 3 `Vec4` telemetry packs) | GPU output buffer |

### 3.2 Exact Byte-Offset Layouts

#### `BulkTrait` (16 Bytes) & `WashburnState` (16 Bytes)

```text
BulkTrait (16 B)
0x00 ┌─────────────────┬─────────────────┬─────────────────┬─────────────────┐
     │ densityKgM3     │ bulkModulusPa   │ acousticImped.. │ soundSpeedMps   │
     │ f32 [0..3]      │ f32 [4..7]      │ f32 [8..11]     │ f32 [12..15]    │
     └─────────────────┴─────────────────┴─────────────────┴─────────────────┘

WashburnState (16 B)
0x00 ┌─────────────────┬─────────────────┬─────────────────┬─────────────────┐
     │ penetrationDep..│ absorbedKgM2    │ poreSaturation01│ moistureSwell.. │
     │ f32 [0..3]      │ f32 [4..7]      │ f32 [8..11]     │ f32 [12..15]    │
     └─────────────────┴─────────────────┴─────────────────┴─────────────────┘
```

#### `PorousTrait` (48 Bytes)

```text
PorousTrait (48 B)
0x00 ┌─────────────────┬─────────────────┬─────────────────┬─────────────────┐
     │ connectedPoros..│ capillaryPoros..│ poreRadiusM     │ sorptivityKgM2..│
     │ f32 [0..3]      │ f32 [4..7]      │ f32 [8..11]     │ f32 [12..15]    │
0x10 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ hydraulicCond.. │ advancingCont.. │ recedingCont..  │ manningN        │
     │ f32 [16..19]    │ f32 [20..23]    │ f32 [24..27]    │ f32 [28..31]    │
0x20 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ moistureSwell.. │ retainedDeten.. │ drainSeconds    │ fallingFraction │
     │ f32 [32..35]    │ f32 [36..39]    │ f32 [40..43]    │ f32 [44..47]    │
     └─────────────────┴─────────────────┴─────────────────┴─────────────────┘
```

#### `MechanicalTrait` (48 Bytes)

```text
MechanicalTrait (48 B)
0x00 ┌─────────────────┬─────────────────┬─────────────────┬─────────────────┐
     │ youngsModulusPa │ poissonRatio    │ yieldStressPa   │ fractureTough.. │
     │ f32 [0..3]      │ f32 [4..7]      │ f32 [8..11]     │ f32 [12..15]    │
0x10 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ dryFriction     │ wetFriction     │ wornFriction    │ restitution     │
     │ f32 [16..19]    │ f32 [20..23]    │ f32 [24..27]    │ f32 [28..31]    │
0x20 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ wearDurability..│ compliancePerPa │ compressiveStr..│ flexuralStren.. │
     │ f32 [32..35]    │ f32 [36..39]    │ f32 [40..43]    │ f32 [44..47]    │
     └─────────────────┴─────────────────┴─────────────────┴─────────────────┘
```

#### `OpticalTrait` (48 Bytes, 16-Byte Aligned)

```text
OpticalTrait (48 B)
0x00 ┌───────────────────────────────────────────────────────────────────────┐
     │ albedoRoughness (Vec4: x=albedoR, y=albedoG, z=albedoB, w=roughness)  │
     │ f32x4 [0..15]                                                         │
0x10 ├───────────────────────────────────────────────────────────────────────┤
     │ coatingTintIor (Vec4: x=tintR, y=tintG, z=tintB, w=dielectric IOR)    │
     │ f32x4 [16..31]                                                        │
0x20 ├─────────────────┬─────────────────┬─────────────────┬─────────────────┤
     │ microRoughnessM │ metallic        │ subsurfaceRad.. │ wetDarkenFactor │
     │ f32 [32..35]    │ f32 [36..39]    │ f32 [40..43]    │ f32 [44..47]    │
     └─────────────────┴─────────────────┴─────────────────┴─────────────────┘
```

#### `ThermalTrait` (32 B), `TextileTrait` (32 B), `DepositTrait` (32 B), `AnisotropyTrait` (32 B), `AcousticFractureResponse` (32 B), `FrostPhaseState` (32 B)

```text
ThermalTrait (32 B)
0x00 │ specificHeatJkgK │ thermalCondWmK   │ emissivity       │ latentHeatJkg    │
0x10 │ meltPointK       │ boilPointK       │ ignitionPointK   │ thermalExpPerK   │

TextileTrait (32 B)
0x00 │ arealMassKgM2    │ warpStiffnessNm  │ weftStiffnessNm  │ biasStiffnessNm  │
0x10 │ bendingRigidNm   │ wetMassUptake..  │ tearThresholdJm2 │ relaxSeconds     │

DepositTrait (32 B)
0x00 │ grainDensityKgM3 │ grainDiameterM   │ erosionShearPa   │ depositShearPa   │
0x10 │ erodibility      │ wetBindingFactor │ captureMps       │ launchMps        │

AnisotropyTrait (32 B)
0x00 │ tangentDirX      │ tangentDirY      │ opticalAniso     │ frictionAlongRat │
0x10 │ frictionAcrossR  │ sorptivityAnisoR │ grainPitchCm     │ grooveDepthMm    │

AcousticFractureResponse (32 B)
0x00 │ impedanceRayl    │ ringFrequencyHz  │ dampingRatio     │ brittleEnergyJm2 │
0x10 │ impactGain       │ wetMuteFactor    │ iceCrackThreshPa │ scuffRoughScale  │

FrostPhaseState (32 B)
0x00 │ freezingK        │ iceFraction01    │ glazeRatio01     │ effectiveFric    │
0x10 │ iceCrustToughJm2 │ opticalRoughTgt  │ effectiveIor     │ stiffnessBoost   │
```

#### `MaterialArchetype` (48 Bytes)

```text
MaterialArchetype (48 B)
0x00 ┌─────────────────┬─────────────────┬─────────────────┬─────────────────┐
     │ id (MaterialId) │ traits (Mask)   │ legacyMatterSlt │ fabricStockId   │
     │ u32 [0..3]      │ u32 [4..7]      │ u32 [8..11]     │ u32 [12..15]    │
0x10 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ bulkIdx         │ porousIdx       │ mechanicalIdx   │ thermalIdx      │
     │ u32 [16..19]    │ u32 [20..23]    │ u32 [24..27]    │ u32 [28..31]    │
0x20 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ textileIdx      │ opticalIdx      │ depositIdx      │ groupId         │
     │ u32 [32..35]    │ u32 [36..39]    │ u32 [40..43]    │ u32 [44..47]    │
     └─────────────────┴─────────────────┴─────────────────┴─────────────────┘
```

#### `LocalMaterialQuery` (64 Bytes, 16-Byte Aligned)

```text
LocalMaterialQuery (64 B)
0x00 ┌───────────────────────────────────────────────────────────────────────┐
     │ worldPosCmAndTide (Vec4: x=worldX_cm, y=worldY_cm, z=worldZ_cm, w=tide)│
     │ f32x4 [0..15]                                                         │
0x10 ├─────────────────┬─────────────────┬─────────────────┬─────────────────┤
     │ districtId (0..5│ zone (0..6)     │ shelterExposure │ ageYears (<0=pr)│
     │ u32 [16..19]    │ u32 [20..23]    │ f32 [24..27]    │ f32 [28..31]    │
0x20 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ wear01          │ wetness01       │ wetDurationS    │ surfaceTempK    │
     │ f32 [32..35]    │ f32 [36..39]    │ f32 [40..43]    │ f32 [44..47]    │
0x30 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ salinityGkg     │ frostCover01    │ mudSnowCover01  │ variationSeed   │
     │ f32 [48..51]    │ f32 [52..55]    │ f32 [56..59]    │ u32 [60..63]    │
     └─────────────────┴─────────────────┴─────────────────┴─────────────────┘
```

#### `LocalMaterialProfile` (352 Bytes, 16-Byte Aligned)

```text
LocalMaterialProfile (352 B = 22 x 16-byte SIMD lanes)
0x000 ┌─────────────────┬─────────────────┬─────────────────┬─────────────────┐
      │ primaryStockId  │ depositStockId  │ activeTraits    │ variationHash   │  16 B
0x010 ├─────────────────┴─────────────────┴─────────────────┴─────────────────┤
      │ bulk (BulkTrait)                                                      │  16 B
0x020 ├───────────────────────────────────────────────────────────────────────┤
      │ porous (PorousTrait)                                                  │  48 B
0x050 ├───────────────────────────────────────────────────────────────────────┤
      │ mechanical (MechanicalTrait)                                          │  48 B
0x080 ├───────────────────────────────────────────────────────────────────────┤
      │ thermal (ThermalTrait)                                                │  32 B
0x0A0 ├───────────────────────────────────────────────────────────────────────┤
      │ optical (OpticalTrait, naturally 16B aligned at 0x0A0)                │  48 B
0x0D0 ├───────────────────────────────────────────────────────────────────────┤
      │ deposit (DepositTrait)                                                │  32 B
0x0F0 ├───────────────────────────────────────────────────────────────────────┤
      │ anisotropy (AnisotropyTrait)                                          │  32 B
0x110 ├───────────────────────────────────────────────────────────────────────┤
      │ acoustic (AcousticFractureResponse)                                   │  32 B
0x130 ├───────────────────────────────────────────────────────────────────────┤
      │ stateMetrics (Vec4: x=effWet, y=effWear, z=polish01, w=jointFrac)     │  16 B
0x140 ├───────────────────────────────────────────────────────────────────────┤
      │ phaseMetrics (Vec4: x=poreSat, y=iceFrac, z=patina01, w=biofilm01)    │  16 B
0x150 ├───────────────────────────────────────────────────────────────────────┤
      │ depositMetrics (Vec4: x=dustMm, y=washburnDepthMm, z=effFric, w=swell)│  16 B
0x160 └───────────────────────────────────────────────────────────────────────┘ (Total: 352 B)
```

Notice the zero-padding perfection: `optical` begins at `0x0A0` (160, exact multiple of 16), and `stateMetrics`, `phaseMetrics`, `depositMetrics` occupy `0x130..0x15F` (304..351) with zero implicit compiler padding on either ARM64 C++20 or Metal Apple Silicon GPUs.

---

## 4. Enumerations, Constants & Bitmask Composition Semantics

### 4.1 Sentinel Identifiers & Aliases

```cpp
using MaterialId = uint32_t;
using TraitMask  = uint32_t;

inline constexpr MaterialId InvalidMaterialId = 0xFFFFFFFFu; // constant in Metal
inline constexpr uint32_t   InvalidTraitIndex = 0xFFFFFFFFu; // constant in Metal
```

- Any absent trait slot in `MaterialArchetype` (e.g., `textileIdx` on stone) is explicitly set to `InvalidTraitIndex` (`0xFFFFFFFFu`), and its corresponding bit in `traits` is `0`.
- Lookup misses (`findByUuid`, `findByLegacyMatterSlot`, `findByFabricStockId`) return `InvalidMaterialId`.

### 4.2 `TraitBits` (`uint32_t`)

| Enumerator | Bit Value | Hex | Associated SoA Table / Semantics |
| :--- | :---: | :---: | :--- |
| `TraitNone` | `0u` | `0x0000` | No traits present |
| `TraitBulk` | `1u << 0u` | `0x0001` | `bulkTable()` — mass density, bulk modulus, impedance, sound speed |
| `TraitPorous` | `1u << 1u` | `0x0002` | `porousTable()` — porosity, capillary Washburn sorptivity, hydraulic flow |
| `TraitMechanical` | `1u << 2u` | `0x0004` | `mechanicalTable()` — Young's modulus, yield, fracture, friction, restitution |
| `TraitThermal` | `1u << 3u` | `0x0008` | `thermalTable()` — $c_p$, $k$, emissivity, latent heat, melt/boil/ignition |
| `TraitTextile` | `1u << 4u` | `0x0010` | `textileTable()` — woven/knitted/hide cloth stiffness, tear threshold, wet uptake |
| `TraitOptical` | `1u << 5u` | `0x0020` | `opticalTable()` — linear albedo, roughness, coating tint, IOR, metallic, SSS |
| `TraitDeposit` | `1u << 6u` | `0x0040` | `depositTable()` — granular sediment erosion, shear thresholds, capture/launch |
| `TraitLiquid` | `1u << 7u` | `0x0080` | Semantic flag indicating liquid-phase material (no dedicated SoA table; uses Bulk + Thermal + Optical) |
| `TraitAnisotropic` | `1u << 8u` | `0x0100` | Semantic flag indicating directional anisotropy (populated on Fabric Stocks, Textiles, and `LocalMaterialProfile`) |

### 4.3 `StreetZone` (`uint32_t`) & Course Pitch Table

| Enumerator | Value | Default `kZoneCoursePitch` (cm) | Architectural Semantics |
| :--- | :---: | :---: | :--- |
| `ZoneCarriageway` | `0u` | `25.0` | Vehicular roadbed (whin, sett, pennant, macadam, wood/tar block, asphalt, flint, engineering repair) |
| `ZoneChannel` | `1u` | `25.0` | Road gutter / drainage channel (whin/sett, silt/ash deposits, alternating course axis on odd `blockX`) |
| `ZoneKerb` | `2u` | `100.0` | Granite/sett kerbstone (Cornish / sett, mortar-pointed joints, alternating course axis on odd `blockX`) |
| `ZoneFootway` | `3u` | `55.0` | Pedestrian flagstone pavement (York flag, split/cleft flag, pennant, rag repair) |
| `ZoneWall` | `4u` | `22.0` | Masonry wall courses (Kent rag, stock brick, red kiln brick, lime pointing) |
| `ZoneRoof` | `5u` | `32.0` | Pitched roof slate & iron flashing (`88%` river slate, `12%` cast iron) |
| `ZoneCanal` | `6u` | `25.0` | Tidal canal embankment (rag/whin, dock silt, forced minimum salinity `28 g/kg`, full biofilm algae factor) |

### 4.4 `StockKind` (`uint32_t`, `0..31`, `StockCount = 32u`) & Material Groups

| `groupId` | Material Family | Member `StockKind` Enumerators |
| :---: | :--- | :--- |
| `1u` | Natural Stone & Slate | `StockWhin (0)`, `StockCornish (1)`, `StockSett (2)`, `StockPennant (3)`, `StockYork (4)`, `StockCleft (5)`, `StockSlateRoof (10)`, `StockRag (11)`, `StockFlint (26)` |
| `2u` | Fired Masonry Brick | `StockKiln (6)`, `StockStockBrick (7)`, `StockEngineering (27)` |
| `3u` | Timber & Treated Wood Paviors | `StockPine (8)`, `StockOak (9)`, `StockWoodBlock (21)`, `StockTarBlock (22)` |
| `4u` | Loose Granular Mineral / Road Aggregates | `StockDust (12)`, `StockClay (14)`, `StockSand (17)`, `StockGrit (18)`, `StockSilt (19)`, `StockMacadam (23)`, `StockBrickDust (28)`, `StockAsh (29)` |
| `5u` | Mineral Coatings & Oxide Scales | `StockLime (13)`, `StockOxide (25)` |
| `6u` | Organic Loose Residues | `StockWort (15)`, `StockStable (31)` |
| `7u` | Lime Mortar Pointing | `StockPointing (16)` |
| `8u` | Bituminous & Petroleum Coatings | `StockAsphalt (20)`, `StockGrease (30)` |
| `9u` | Ferrous Metal | `StockIron (24)` |
| `10u` | Woven/Knitted Textiles & Hide (`registerTextile`) | All 12 Textile catalog records |
| `11u` | Atmospheric Fallout Deposits (`registerDeposit`) | All 5 Deposit catalog records |
| `12u` | Liquids (`registerLiquid`) | All 6 Liquid catalog records |

---

## 5. Unbounded Dynamically Auto-Rehashing `MaterialLibrary`

### 5.1 Design Rationale: Eliminating Fixed Material Ceilings

Legacy fixed-size material tables capped projects at hardcoded counts (e.g., 256 archetypes), breaking large open-world biome packs, DLC material expansions, and runtime procedural materials. `MaterialLibrary` replaces fixed arrays with:

1. **Contiguous Structure-of-Arrays (SoA) Storage:** Separate `std::vector` arenas for `archetypes_`, `uuids_`, `bulk_`, `porous_`, `mechanical_`, `thermal_`, `textile_`, `optical_`, and `deposit_`. Every trait vector can be uploaded directly to Metal via zero-copy `std::span<const T>` accessors (`archetypes()`, `bulkTable()`, etc.).
2. **Power-of-Two Open-Addressing UUID Index (`uuidIndex_`):**
   - Each slot is `struct HashSlot { engine::core::Uuid uuid{}; MaterialId id{ InvalidMaterialId }; };` (20 bytes).
   - Hashing uses a 128-bit SplitMix64-grade avalanche mixer (`hashUuid`, lines 2738–2748):
     $$a = \text{BE64}(\text{bytes}[0..7]), \quad b = \text{BE64}(\text{bytes}[8..15])$$
     $$h_0 = a \oplus (b \cdot \texttt{0x9e3779b97f4a7c15}), \quad h_1 = (h_0 \oplus (h_0 \gg 30)) \cdot \texttt{0xbf58476d1ce4e5b9}$$
     $$h_2 = (h_1 \oplus (h_1 \gg 27)) \cdot \texttt{0x94d049bb133111eb}, \quad h = h_2 \oplus (h_2 \gg 31)$$
   - Slot probing uses bitmasking (`slot = size_t(hashUuid(u)) & tableMask_`) with linear probing `(slot + 1u) & tableMask_`, terminating immediately on `InvalidMaterialId` (not found) or exact 16-byte UUID match.
3. **Automatic 2x Power-of-Two Growth Before Collision Degradation:**
   - Default `MaterialRegistryConfig`:
     - `initialMaterialCapacity = 256u` (lean seed; next power-of-two ≥ 16)
     - `maxMaterials = 0u` (**unbounded growth** — zero artificial ceiling)
     - `maxLoadFactor = 0.65f` (sanitized/clamped to `[0.25f, 0.90f]`; NaN/Inf resets to `0.65f`)
     - `initialMatterSlotCapacity = 32u`
     - `initialFabricStockCapacity = 64u`
   - Before every insertion (`appendArchetype`), `ensureUuidCapacityFor(archetypes_.size() + 1u)` computes:
     $$\text{maxAllowed} = \min\left(\text{cap} - 1,\ \lfloor \text{cap} \cdot \text{maxLoadFactor} \rfloor\right)$$
     If `targetCount > maxAllowed`, the table grows to `nextPowerOfTwo(max(requiredTableCapacityFor(targetCount), cap << 1u))` and re-inserts all existing UUIDs cleanly.
   - Example growth trajectory under defaults (`initial=256`, `maxLoadFactor=0.65`):
     - At 73 baseline materials: `tableCapacity() = 256`, `loadFactor() = 73 / 256 = 0.2852`.
     - Up to `166` materials (`floor(256 * 0.65) = 166`): zero rehashes.
     - Insertion #167 triggers 2x rehash → `512` slots (`loadFactor = 0.326`), supporting up to `332` materials.
     - Insertion #333 triggers 2x rehash → `1024` slots, and so on without upper limit while `maxMaterials == 0u`.
4. **Auto-Growing Secondary Direct-Mapped Indices:**
   - `matterSlotIndex_` maps `legacyMatterSlot -> MaterialId` in $O(1)$ (`findByLegacyMatterSlot`), resizing automatically (`slot + 1`, filled with `InvalidMaterialId`) whenever a registered `legacyMatterSlot` exceeds current vector size.
   - `fabricStockIndex_` maps `fabricStockId -> MaterialId` in $O(1)$ (`findByFabricStockId`), auto-resizing identically.
5. **Fail-Loudly Policy Ceiling (`maxMaterials > 0`):**
   - When a project explicitly configures `registry.max_materials > 0` (e.g., for strict memory budgeting), three enforcement sites throw `std::overflow_error` rather than dropping or overwriting entries:
     - `MaterialTraitsConfig::fromConfig()` rejects JSON catalogs whose combined 5-array total exceeds `registry.max_materials` (`ConfigErrorCode::RangeViolation`).
     - `appendArchetype()` throws `std::overflow_error` before mutating any vector or index.
     - `reserveMaterials(expectedTotalMaterials)` and `setRegistryConfig(regCfg)` throw `std::overflow_error` if requested or current counts exceed the new ceiling.
6. **Zero-Rehash Pre-Warming (`reserveMaterials`):**
   - Calling `lib.reserveMaterials(N)` reserves `archetypes_`, `uuids_`, `bulk_`, `mechanical_`, `thermal_`, `optical_` to `N` and immediately rehashes `uuidIndex_` once to `requiredTableCapacityFor(N)` if larger than current `tableCapacity()`.

### 5.2 UUID Overwrite Behavior on Duplicate Registration

Observe lines 2755–2757 and 2803–2816 of `MaterialTraits.hpp`:
- `appendArchetype()` always appends a new `MaterialId = archetypes_.size()` to `archetypes_` and `uuids_`.
- `insertIntoTable()` checks `if (table[slot].id == InvalidMaterialId || table[slot].uuid == u)` and **updates the slot in place** to point to the newly appended `MaterialId`.
- Therefore, re-registering an existing UUID at runtime acts as a **last-writer-wins override** for `findByUuid(uuid)`, while preserving the earlier `MaterialId` intact for any existing handles referencing the old slot (append-only, handle-stable SoA arenas). Similarly, `setMatterSlot()` and `setFabricStockSlot()` overwrite the secondary index mapping to the newest `MaterialId`.

---

## 6. Complete 73-Archetype Calibrated Baseline Catalog

`MaterialLibrary::standard()` (and `material_traits_config.json`) populates exactly **73 archetypes** in deterministic registration order:
- **IDs `0..17` (18 entries):** `matter` (legacy matter slots `1..18`)
- **IDs `18..49` (32 entries):** `fabric_stocks` (architectural stocks `0..31`)
- **IDs `50..61` (12 entries):** `textiles` (`groupId = 10`)
- **IDs `62..66` (5 entries):** `deposits` (`groupId = 11`)
- **IDs `67..72` (6 entries):** `liquids` (`groupId = 12`)

### 6.1 Matter Catalog (`IDs 0..17`, 18 Archetypes)

Every `MatterRecord` gets `TraitBulk | TraitMechanical | TraitThermal | TraitOptical`, plus `TraitPorous` when `has_porosity == true`. Bulk modulus is estimated from density (`>5000: 140 GPa`, `>1800: 35 GPa`, `>500: 2.2 GPa`, else `0.14 MPa`); `youngsModulusPa = estBulk * 1.4`; `poissonRatio = 0.26`; `specificHeat = (rho > 5000 ? 460 : 900) J/(kg·K)`; `thermalConductivity = (rho > 5000 ? 52 : 1.4) W/(m·K)`.

| `MaterialId` | JSON `name` | Slot | UUID | $\rho$ ($\text{kg/m}^3$) | $\mu_{\text{dry}}$ | $e$ | Wet / Worn Grip | Crush (MPa) | Shear (kPa) / Sep ($\text{J/m}^2$) | Porous ($\phi_{\text{conn}} / \phi_{\text{cap}} / S$) | Albedo (RGB) | Rough | Metal | IOR |
| :---: | :--- | :---: | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- | :---: | :---: | :---: |
| `0` | `blood` | `1` | `754f2f23-5d66-4951-9361-29eff953baa6` | `1060` | `0.86` | `0.01` | `0.78 / 0.92` | `0.1` | `0 / 0` | No | `(0.087, 0.004, 0.002)` | `0.21` | `0.0` | `1.36` |
| `1` | `thread` | `2` | `a9f31c32-ef9f-41d0-a29e-893e404161d8` | `1280` | `0.81` | `0.09` | `0.78 / 0.92` | `0.1` | `0 / 0` | No | `(0.150, 0.035, 0.024)` | `0.77` | `0.0` | `0.0` |
| `2` | `pinion` | `3` | `42f0629c-7006-4cd6-a960-960984cedad8` | `8100` | `0.43` | `0.27` | `0.78 / 0.92` | `0.1` | `0 / 0` | No | `(0.370, 0.220, 0.084)` | `0.33` | `1.0` | `0.0` |
| `3` | `splinter` | `4` | `c254215d-2e27-4054-ae6c-9dd869538423` | `670` | `0.59` | `0.22` | `0.78 / 0.92` | `0.1` | `0 / 0` | Yes (`0.49 / 0.38 / 0.013`) | `(0.230, 0.104, 0.048)` | `0.72` | `0.0` | `0.0` |
| `4` | `dust` | `5` | `37041964-6626-49e9-b5d8-cdddfe60ccbc` | `2410` | `0.70` | `0.14` | `0.78 / 0.92` | `0.1` | `0 / 0` | No | `(0.710, 0.620, 0.530)` | `1.00` | `0.0` | `0.0` |
| `5` | `chip` | `6` | `28b770b4-d242-4ec3-a97b-b7422d552927` | `2240` | `0.53` | `0.24` | `0.72 / 1.07` | `115.0` | `98 / 215` | Yes (`0.07 / 0.043 / 0.012`) | `(0.640, 0.610, 0.530)` | `0.33` | `0.0` | `0.0` |
| `6` | `spark` | `7` | `ae012b85-b580-4b03-b188-51104c9ad825` | `7860` | `0.45` | `0.29` | `0.78 / 0.92` | `0.1` | `0 / 0` | No | `(0.250, 0.086, 0.011)` | `0.35` | `0.7` | `0.0` |
| `7` | `oil` | `8` | `d5b04097-76c1-43a0-b57f-4f71dbd3f965` | `875` | `0.23` | `0.015` | `0.78 / 0.92` | `0.1` | `0 / 0` | No | `(0.038, 0.017, 0.004)` | `0.12` | `0.0` | `1.47` |
| `8` | `smoke` | `9` | `85af3e18-3244-4123-aa0f-d4823ff04d73` | `0.91` | `0.00` | `0.00` | `0.78 / 0.92` | `0.1` | `0 / 0` | No | `(0.360, 0.320, 0.300)` | `1.00` | `0.0` | `0.0` |
| `9` | `spray` | `10` | `fe6f02a7-54a6-436e-bd1e-56e996482214` | `1000` | `0.16` | `0.06` | `0.78 / 0.92` | `0.1` | `0 / 0` | No | `(0.024, 0.062, 0.072)` | `0.10` | `0.0` | `1.333` |
| `10` | `limestone` | `11` | `4208d7c5-6817-4c22-83b2-ebc648341aaa` | `2410` | `0.70` | `0.14` | `0.79 / 0.88` | `75.0` | `680 / 1160` | Yes (`0.107 / 0.086 / 0.018074`) | `(0.330, 0.290, 0.245)` | `0.82` | `0.0` | `0.0` |
| `11` | `glass` | `12` | `efb1f5c8-e6e0-450a-9c52-89274ec2a05a` | `2510` | `0.46` | `0.27` | `0.61 / 1.16` | `220.0` | `184 / 225` | No | `(0.068, 0.103, 0.094)` | `0.17` | `0.0` | `1.51` |
| `12` | `iron` | `13` | `0bffb229-84af-474b-b919-bfedec1b5587` | `7860` | `0.45` | `0.29` | `0.67 / 1.08` | `156.0` | `1600 / 3100` | No | `(0.420, 0.398, 0.380)` | `0.43` | `1.0` | `0.0` |
| `13` | `wood` | `14` | `3a8f9e84-04d6-4183-9c50-ce3c3675b95a` | `670` | `0.59` | `0.22` | `0.83 / 1.14` | `34.0` | `1030 / 1840` | Yes (`0.49 / 0.38 / 0.013`) | `(0.145, 0.062, 0.027)` | `0.68` | `0.0` | `0.0` |
| `14` | `water` | `15` | `9d435e4b-8360-4bb9-8c8a-86924bcea3d5` | `1000` | `0.16` | `0.06` | `0.78 / 0.92` | `0.1` | `0 / 0` | No | `(0.024, 0.062, 0.072)` | `0.10` | `0.0` | `1.333` |
| `15` | `residue` | `16` | `6d81ed89-f937-42a1-94dd-481b36b0384b` | `1150` | `0.84` | `0.02` | `0.78 / 0.92` | `0.1` | `0 / 0` | No | `(0.064, 0.014, 0.007)` | `0.82` | `0.0` | `0.0` |
| `16` | `snow` | `17` | `35f0a883-8254-4945-bb1c-52e27c38d0b4` | `76` | `0.78` | `0.04` | `0.78 / 0.92` | `0.1` | `0 / 0` | No | `(0.910, 0.944, 0.969)` | `0.81` | `0.0` | `0.0` |
| `17` | `sleet` | `18` | `c58a909f-2f45-4e7e-8c5a-7f59c4a4c3b6` | `846` | `0.21` | `0.26` | `0.78 / 0.92` | `0.1` | `0 / 0` | No | `(0.710, 0.798, 0.860)` | `0.41` | `0.0` | `1.31` |

*Note on `drain_seconds` / `falling_fraction` / `scour_j_m2`:* Porous Matter entries carry explicit drainage kinetics — `splinter` (`15 s`, `0.35`, scour `250`), `chip` (`35 s`, `0.35`, scour `410`), `limestone` (`30 s`, `0.40`, scour `840`), `wood` (`15 s`, `0.35`, scour `670`). Non-porous `glass` has `scour_j_m2 = 210` and `iron` has `scour_j_m2 = 340`; all others default to `250.0`.

### 6.2 Architectural Fabric Stock Catalog (`IDs 18..49`, 32 Archetypes)

Every `FabricStockRecord` gets `TraitBulk | TraitMechanical | TraitThermal | TraitOptical | TraitAnisotropic`, plus `TraitPorous` when `connected_porosity > 0` and `TraitDeposit` when `erodibility_kg_m2_s_pa > 0 || grain_diameter_m > 0`.

| `MaterialId` | `stock_id` | JSON `name` | `StockKind` | Grp | Legacy Slot | $\rho_{\text{dry}}$ / $\rho_{\text{grain}}$ ($\text{kg/m}^3$) | $\phi_{\text{conn}}$ / $\phi_{\text{cap}}$ | $S$ ($\text{kg/m}^2\sqrt{\text{s}}$) | $K$ (m/s) | Manning $n$ | Adv / Rec ($\deg$) | Comp / Flex (MPa) | $\mu_{\text{dry}}$ / $e$ | Rough / $R_q$ (mm) | Erosion $\tau_c$ (Pa) / Erod. |
| :---: | :---: | :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `18` | `0` | `blue_whin` | `StockWhin` | `1` | `11` | `2910 / 2925` | `0.005 / 0.0038` | `0.0007` | `2.0e-12` | `0.013` | `75 / 32` | `145 / 26.5` | `0.70 / 0.14` | `0.65 / 0.26` | `0 / 0` |
| `19` | `1` | `cornish` | `StockCornish` | `1` | `11` | `2644 / 2660` | `0.006 / 0.0052` | `0.0010` | `2.4e-12` | `0.014` | `71 / 28` | `219 / 24.1` | `0.70 / 0.14` | `0.60 / 0.35` | `0 / 0` |
| `20` | `2` | `grey_sett` | `StockSett` | `1` | `11` | `2620 / 2670` | `0.017 / 0.0110` | `0.0020` | `5.0e-11` | `0.013` | `62 / 26` | `156 / 16.0` | `0.70 / 0.14` | `0.63 / 0.41` | `0 / 0` |
| `21` | `3` | `pennant` | `StockPennant` | `1` | `11` | `2416 / 2640` | `0.079 / 0.0604` | `0.0150` | `7.0e-10` | `0.015` | `64 / 20` | `93 / 15.0` | `0.70 / 0.14` | `0.67 / 0.27` | `0 / 0` |
| `22` | `4` | `york_flag` | `StockYork` | `1` | `11` | `2390 / 2625` | `0.089 / 0.0693` | `0.0210` | `9.0e-10` | `0.016` | `61 / 17` | `134.5 / 15.5` | `0.70 / 0.14` | `0.68 / 0.31` | `0 / 0` |
| `23` | `5` | `split_flag` | `StockCleft` | `1` | `11` | `2250 / 2640` | `0.141 / 0.0950` | `0.0380` | `3.0e-9` | `0.018` | `67 / 24` | `72 / 9.0` | `0.70 / 0.14` | `0.64 / 0.65` | `0 / 0` |
| `24` | `6` | `red_kiln` | `StockKiln` | `2` | `11` | `1820 / 2520` | `0.260 / 0.1800` | `0.1240` | `2.0e-8` | `0.014` | `60 / 19` | `21 / 3.0` | `0.70 / 0.14` | `0.71 / 0.45` | `0 / 0` |
| `25` | `7` | `stock_brick` | `StockStockBrick` | `2` | `11` | `1620 / 2480` | `0.320 / 0.2200` | `0.1900` | `5.0e-8` | `0.016` | `48 / 11` | `14 / 2.0` | `0.70 / 0.14` | `0.76 / 0.68` | `0 / 0` |
| `26` | `8` | `pitch_pine` | `StockPine` | `3` | `14` | `591 / 1500` | `0.450 / 0.3100` | `0.0031` | `9.5e-11` | `0.012` | `96 / 46` | `42 / 73.0` | `0.59 / 0.22` | `0.55 / 0.17` | `0 / 0` |
| `27` | `9` | `oak` | `StockOak` | `3` | `14` | `685 / 1500` | `0.470 / 0.3700` | `0.0040` | `3.4e-10` | `0.013` | `85 / 44` | `46 / 85.0` | `0.59 / 0.22` | `0.52 / 0.24` | `0 / 0` |
| `28` | `10` | `river_slate` | `StockSlateRoof` | `1` | `11` | `2730 / 2760` | `0.009 / 0.0040` | `0.0006` | `3.0e-12` | `0.011` | `80 / 41` | `117 / 28.0` | `0.70 / 0.14` | `0.45 / 0.12` | `0 / 0` |
| `29` | `11` | `kent_rag` | `StockRag` | `1` | `11` | `2270 / 2700` | `0.148 / 0.0940` | `0.0440` | `4.0e-9` | `0.019` | `54 / 16` | `65 / 6.0` | `0.70 / 0.14` | `0.71 / 0.73` | `0 / 0` |
| `30` | `12` | `coal_dust` | `StockDust` | `4` | `5` | `495 / 1390` | `0.560 / 0.1100` | `0.0061` | `8.3e-6` | `0.021` | `91 / 32` | `0 / 0` | `0.70 / 0.14` | `0.82 / 0.039` | `0.067 / 0.0025` |
| `31` | `13` | `lime_wash` | `StockLime` | `5` | `5` | `1490 / 2590` | `0.390 / 0.1950` | `0.0710` | `8.1e-9` | `0.016` | `50 / 21` | `0 / 0` | `0.70 / 0.14` | `0.86 / 0.036` | `0.80 / 2.5e-5` |
| `32` | `14` | `wheel_clay` | `StockClay` | `4` | `5` | `1390 / 2700` | `0.450 / 0.3200` | `0.0380` | `2.7e-8` | `0.023` | `63 / 17` | `0 / 0` | `0.70 / 0.14` | `0.76 / 0.17` | `0.42 / 0.00043` |
| `33` | `15` | `wort` | `StockWort` | `6` | `16` | `256 / 1100` | `0.640 / 0.5500` | `0.0920` | `8.0e-6` | `0.042` | `75 / 23` | `0 / 0` | `0.84 / 0.02` | `0.63 / 0.67` | `0.85 / 0.00082` |
| `34` | `16` | `lime_point` | `StockPointing` | `7` | `11` | `1610 / 2580` | `0.350 / 0.2400` | `0.1350` | `8.2e-8` | `0.019` | `44 / 12` | `4 / 1.2` | `0.70 / 0.14` | `0.84 / 0.48` | `4.40 / 2.1e-5` |
| `35` | `17` | `joint_sand` | `StockSand` | `4` | `5` | `1590 / 2660` | `0.390 / 0.2100` | `0.0820` | `1.7e-5` | `0.021` | `44 / 14` | `0 / 0` | `0.70 / 0.14` | `0.81 / 0.42` | `0.31 / 0.0012` |
| `36` | `18` | `grit` | `StockGrit` | `4` | `5` | `1760 / 2780` | `0.350 / 0.1100` | `0.0380` | `1.6e-4` | `0.025` | `60 / 21` | `0 / 0` | `0.70 / 0.14` | `0.76 / 0.81` | `1.07 / 0.0011` |
| `37` | `19` | `dock_silt` | `StockSilt` | `4` | `16` | `925 / 2470` | `0.540 / 0.3700` | `0.0690` | `7.3e-7` | `0.028` | `72 / 27` | `0 / 0` | `0.84 / 0.02` | `0.72 / 0.14` | `0.142 / 0.0040` |
| `38` | `20` | `mastic` | `StockAsphalt` | `8` | `8` | `2250 / 2420` | `0.018 / 0.0060` | `0.0002` | `1.2e-12` | `0.012` | `99 / 53` | `7 / 2.0` | `0.23 / 0.015` | `0.53 / 0.19` | `0 / 0` |
| `39` | `21` | `wood_pavior` | `StockWoodBlock` | `3` | `14` | `558 / 1500` | `0.540 / 0.4100` | `0.0130` | `1.8e-8` | `0.015` | `88 / 40` | `38 / 64.0` | `0.59 / 0.22` | `0.62 / 0.57` | `0 / 0` |
| `40` | `22` | `tar_block` | `StockTarBlock` | `3` | `14` | `629 / 1500` | `0.270 / 0.1200` | `0.0020` | `1.7e-10` | `0.013` | `114 / 68` | `41 / 63.0` | `0.59 / 0.22` | `0.44 / 0.32` | `0 / 0` |
| `41` | `23` | `macadam` | `StockMacadam` | `4` | `6` | `2100 / 2690` | `0.190 / 0.0900` | `0.0280` | `8.4e-6` | `0.023` | `68 / 22` | `0 / 0` | `0.53 / 0.24` | `0.69 / 1.43` | `2.97 / 1.3e-5` |
| `42` | `24` | `cast_iron` | `StockIron` | `9` | `13` | `7130 / 7280` | `0.000 / 0.0000` | `0.0000` | `0` | `0.012` | `85 / 33` | `610 / 320.0` | `0.45 / 0.29` | `0.44 / 0.156` | `0 / 0` |
| `43` | `25` | `rust_scale` | `StockOxide` | `5` | `13` | `3650 / 5180` | `0.270 / 0.0900` | `0.0084` | `8.8e-10` | `0.018` | `51 / 12` | `0 / 0` | `0.45 / 0.29` | `0.81 / 0.27` | `2.90 / 7.9e-5` |
| `44` | `26` | `flint` | `StockFlint` | `1` | `11` | `2640 / 2670` | `0.008 / 0.0030` | `0.00045` | `1.1e-12` | `0.011` | `82 / 38` | `172 / 14.0` | `0.70 / 0.14` | `0.41 / 0.085` | `0 / 0` |
| `45` | `27` | `engineering` | `StockEngineering` | `2` | `11` | `2160 / 2490` | `0.102 / 0.0640` | `0.0183` | `1.7e-9` | `0.013` | `71 / 27` | `66 / 8.0` | `0.70 / 0.14` | `0.57 / 0.21` | `0 / 0` |
| `46` | `28` | `brick_dust` | `StockBrickDust` | `4` | `5` | `1080 / 2450` | `0.520 / 0.3900` | `0.0910` | `2.7e-6` | `0.021` | `52 / 16` | `0 / 0` | `0.70 / 0.14` | `0.83 / 0.12` | `0.125 / 0.0017` |
| `47` | `29` | `ash` | `StockAsh` | `4` | `5` | `620 / 2240` | `0.670 / 0.4300` | `0.0460` | `1.8e-6` | `0.019` | `63 / 19` | `0 / 0` | `0.70 / 0.14` | `0.87 / 0.097` | `0.049 / 0.0037` |
| `48` | `30` | `wheel_grease` | `StockGrease` | `8` | `8` | `916 / 916` | `0.000 / 0.0000` | `0.0000` | `0` | `0.011` | `112 / 66` | `0 / 0` | `0.23 / 0.015` | `0.25 / 0.038` | `0 / 0` |
| `49` | `31` | `stable_sweep` | `StockStable` | `6` | `16` | `326 / 1310` | `0.680 / 0.4800` | `0.0990` | `1.6e-5` | `0.033` | `81 / 24` | `0 / 0` | `0.84 / 0.02` | `0.79 / 0.48` | `0.22 / 0.0029` |

#### Fabric Stock UUIDs, Compliance, Durability, Retained Detention & Grain Diameter Reference

| `stock_id` | UUID | `compliance_per_pa` | `durability_j_m2` | `retained_mm` | `grain_diameter_m` | `deposit_threshold_pa` |
| :---: | :--- | :---: | :---: | :---: | :---: | :---: |
| `0` (`blue_whin`) | `a5f97be1-38f4-5443-8ce2-274766cb2d3f` | `1.31578947e-11` | `1700.0` | `0.028` | `0.00040` | `0.0` |
| `1` (`cornish`) | `c3c3f810-b43f-5bcb-b568-f010d7de9225` | `1.72413793e-11` | `1500.0` | `0.042` | `0.00070` | `0.0` |
| `2` (`grey_sett`) | `a8469929-a4fd-5c0e-9001-2a5f164a3a16` | `1.63934426e-11` | `1350.0` | `0.048` | `0.00120` | `0.0` |
| `3` (`pennant`) | `21473234-c8d4-5d53-880c-f17a7b0be6eb` | `3.44827586e-11` | `880.0` | `0.075` | `0.00018` | `0.0` |
| `4` (`york_flag`) | `40333ae9-91fc-5072-ae73-bc7704f45e0f` | `3.84615385e-11` | `760.0` | `0.091` | `0.00024` | `0.0` |
| `5` (`split_flag`) | `b035ae98-351f-5897-b3f0-968244dd2ce1` | `4.76190476e-11` | `580.0` | `0.130` | `0.00041` | `0.0` |
| `6` (`red_kiln`) | `70b4cd81-e256-55ff-9dc5-71c1a6fe8e61` | `8.33333333e-11` | `400.0` | `0.093` | `0.00033` | `0.0` |
| `7` (`stock_brick`) | `cd1b95df-1186-5471-af0b-ae97e80dfae4` | `1.25e-10` | `350.0` | `0.124` | `0.00052` | `0.0` |
| `8` (`pitch_pine`) | `c0d7db0b-0297-5e41-9e67-ca16881af9f0` | `9.09090909e-11` | `570.0` | `0.057` | `0.00015` | `0.0` |
| `9` (`oak`) | `0d09f121-0ee2-5aca-ae5f-6c734f8787ea` | `9.43396226e-11` | `930.0` | `0.064` | `0.00022` | `0.0` |
| `10` (`river_slate`) | `6cbcb1ef-1299-560d-b403-09cf5821c585` | `1.92307692e-11` | `380.0` | `0.022` | `0.00007` | `0.0` |
| `11` (`kent_rag`) | `5202b22a-71a2-56a3-9e72-38ff151ecdfa` | `4.16666667e-11` | `775.0` | `0.165` | `0.00047` | `0.0` |
| `12` (`coal_dust`) | `9b65cbc3-037c-567e-9470-76aabd1bceec` | `3.33333333e-7` | `0.11` | `0.029` | `5.3e-5` | `0.035` |
| `13` (`lime_wash`) | `5e1eab22-acfa-53f0-88ff-41335560b7c1` | `1.92307692e-9` | `47.0` | `0.023` | `1.9e-5` | `0.044` |
| `14` (`wheel_clay`) | `968d1a89-ce6c-5971-a89c-77f60e85fe16` | `1.25e-7` | `7.0` | `0.096` | `2.5e-5` | `0.083` |
| `15` (`wort`) | `f3dec43e-ab18-547a-a51d-5aaae9159a1a` | `1.72413793e-6` | `0.33` | `0.370` | `0.00051` | `0.134` |
| `16` (`lime_point`) | `0cc50666-4afe-5c0c-bf9a-1cb3401aec9b` | `3.84615385e-10` | `124.0` | `0.117` | `0.00029` | `0.083` |
| `17` (`joint_sand`) | `0c90e1b9-7c42-5f1d-a28c-ec2209543f8c` | `4.16666667e-8` | `15.0` | `0.125` | `0.00049` | `0.140` |
| `18` (`grit`) | `7ea024aa-91cd-5b81-a4bd-d55699d9cf8e` | `2.43902439e-8` | `18.0` | `0.148` | `0.00167` | `0.650` |
| `19` (`dock_silt`) | `519317dd-34aa-5d42-8bfe-2ce959ba22ca` | `4.76190476e-7` | `0.21` | `0.152` | `3.4e-5` | `0.049` |
| `20` (`mastic`) | `128379b0-4b95-5510-8d0f-048d1018e042` | `3.7037037e-10` | `435.0` | `0.026` | `0.00067` | `0.0` |
| `21` (`wood_pavior`) | `c4898395-e20f-5ec5-aecd-b1a6cd996048` | `1.11111111e-10` | `484.0` | `0.091` | `0.00014` | `0.0` |
| `22` (`tar_block`) | `12464575-7d80-5bd5-a6ed-f31bf753a8ed` | `1.14942529e-10` | `519.0` | `0.051` | `0.00013` | `0.0` |
| `23` (`macadam`) | `3235e860-4031-53f8-9305-48a3c1c75178` | `8.06451613e-9` | `178.0` | `0.194` | `0.00450` | `1.130` |
| `24` (`cast_iron`) | `e0981474-4b2b-5afa-af5a-eaf0c3c62934` | `8.19672131e-12` | `6800.0` | `0.039` | `0.0` | `0.0` |
| `25` (`rust_scale`) | `569170d9-169d-5d26-8a8e-9097eedef690` | `8.1300813e-10` | `61.0` | `0.092` | `0.00036` | `0.320` |
| `26` (`flint`) | `445c2643-479f-5505-bf2f-88fe4268d7bc` | `1.36986301e-11` | `875.0` | `0.019` | `0.00031` | `0.0` |
| `27` (`engineering`) | `4a2cae89-a716-5219-84c7-9eec5433ada8` | `5.26315789e-11` | `710.0` | `0.052` | `0.00016` | `0.0` |
| `28` (`brick_dust`) | `f891cb3e-cd36-5437-95f7-aabdaa6c1324` | `2.38095238e-7` | `0.31` | `0.074` | `0.00019` | `0.073` |
| `29` (`ash`) | `80d5e193-2480-5192-aff8-521edea3943f` | `5.88235294e-7` | `0.12` | `0.042` | `8.4e-5` | `0.022` |
| `30` (`wheel_grease`) | `4ad3f9d3-deaa-5013-ad0f-f58683ad6e72` | `5.0e-6` | `1.12` | `0.019` | `0.0` | `0.0` |
| `31` (`stable_sweep`) | `df48e24e-44ee-5db5-a749-8fc143d13e85` | `4.16666667e-6` | `0.78` | `0.290` | `0.00110` | `0.130` |

### 6.3 Woven & Leather Textile Catalog (`IDs 50..61`, 12 Archetypes)

Every `TextileRecord` (`groupId = 10`) gets `TraitBulk | TraitPorous | TraitMechanical | TraitThermal | TraitTextile | TraitOptical | TraitAnisotropic`. Derived physics in `registerTextile()` (`MaterialTraits.hpp:3071-3086`):
- `warpStiffnessNm = warpJcm2 * 1e4`, `weftStiffnessNm = fillJcm2 * 1e4`, `biasStiffnessNm = 0.35 * (warpNm + weftNm)`
- `arealMassKgM2 = clamp(0.08 + 0.45 * warpJcm2, 0.06, 0.85)`, `bendingRigidityNm = 0.002 * sqrt(warpNm * weftNm)`
- `wetMassUptakeRatio = 1.65`, `tearThresholdJm2 = sewnJcm2 * 1e4`, `wearDurabilityJm2 = wearAt * 1000`
- Shared textile constants: $\rho = 1320\text{ kg/m}^3$, $K_{\text{bulk}} = 2.5\text{ GPa}$, $\phi_{\text{conn}} = 0.62$, $\phi_{\text{cap}} = 0.48$, $r_{\text{pore}} = 25\ \mu\text{m}$, $S = 0.085$, $c_p = 1340$, $k = 0.055$, $T_{\text{ign}} = 535\text{ K}$, dry/wet/worn friction `0.58 / 0.72 / 0.50` (wet fabric clings harder!), SSS radius `1.5 mm`.

| `MaterialId` | JSON `name` | UUID | `warp_j_cm2` | `fill_j_cm2` | `sewn_j_cm2` | `wear_at` | `relax_seconds` | Derived `arealMass` ($\text{kg/m}^2$) | Derived `warp/weft/bias` (N/m) | Derived `tear` ($\text{J/m}^2$) |
| :---: | :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `50` | `plain_weave` | `a96db541-6abe-4e51-ad36-b527e7153ebb` | `0.150` | `0.150` | `0.105` | `0.54` | `0.52` | `0.1475` | `1500 / 1500 / 1050` | `1050` |
| `51` | `broadcloth` | `201968aa-fe93-478d-9809-a181bf2a3531` | `0.300` | `0.240` | `0.160` | `0.56` | `0.68` | `0.2150` | `3000 / 2400 / 1890` | `1600` |
| `52` | `taffeta` | `2255e418-cd8f-4c8b-93ef-c8334edd676a` | `0.180` | `0.140` | `0.120` | `0.62` | `0.37` | `0.1610` | `1800 / 1400 / 1120` | `1200` |
| `53` | `lawn` | `d3311466-1ad0-46f6-bf12-f9befebe686e` | `0.125` | `0.110` | `0.080` | `0.53` | `0.26` | `0.1363` | `1250 / 1100 / 822.5` | `800` |
| `54` | `scallop` | `2643ae6f-8679-48ba-89fe-428e41027cea` | `0.095` | `0.054` | `0.048` | `0.49` | `0.28` | `0.1228` | `950 / 540 / 521.5` | `480` |
| `55` | `velvet` | `9e550b42-f82b-40c3-a97c-7b688ef2da13` | `0.230` | `0.180` | `0.134` | `0.61` | `0.52` | `0.1835` | `2300 / 1800 / 1435` | `1340` |
| `56` | `twill` | `1d171a4e-a3a5-4dbc-8769-f375ba0bd5cc` | `0.320` | `0.250` | `0.175` | `0.57` | `0.54` | `0.2240` | `3200 / 2500 / 1995` | `1750` |
| `57` | `silk_tape` | `b835472c-d5d1-4297-acd9-93f4fe2da195` | `0.260` | `0.058` | `0.078` | `0.65` | `0.29` | `0.1970` | `2600 / 580 / 1113` | `780` |
| `58` | `knit` | `ae5bbc05-7a34-4e32-ae5e-aa1dd422f2d1` | `0.140` | `0.090` | `0.100` | `0.37` | `0.80` | `0.1430` | `1400 / 900 / 805` | `1000` |
| `59` | `canvas` | `cf1a084a-9cf8-4966-a48d-d45fed168971` | `0.410` | `0.360` | `0.280` | `0.68` | `0.55` | `0.2645` | `4100 / 3600 / 2695` | `2800` |
| `60` | `gauze` | `e7f67269-eb55-4656-86a4-206d1d44db3b` | `0.062` | `0.038` | `0.033` | `0.46` | `0.21` | `0.1079` | `620 / 380 / 350` | `330` |
| `61` | `hide` | `0ae43ae9-787a-48f3-8f6e-722e0a7f7610` | `0.620` | `0.570` | `0.300` | `0.71` | `0.41` | `0.3590` | `6200 / 5700 / 4165` | `3000` |

### 6.4 Atmospheric Deposit Catalog (`IDs 62..66`, 5 Archetypes)

Every `DepositRecord` (`groupId = 11`) gets `TraitBulk | TraitOptical | TraitDeposit` (`bulk = makeBulk(1450, 8e7)`, `grainDensityKgM3 = 1850`, `grainDiameterM = 35e-6`, `erosionShearThresholdPa = 0.12 * scourRatio`, `depositShearThresholdPa = 0.04`, `erodibility = 0.0015`). Note these archetypes intentionally omit `TraitMechanical`.

| `MaterialId` | JSON `name` | UUID | `capture_m_s` | `wet_binding` | `scour_ratio` | `launch_m_s` | `wet_brightness` | `tint` (RGB) | `roughness` |
| :---: | :--- | :--- | :---: | :---: | :---: | :---: | :---: | :--- | :---: |
| `62` | `dust` | `4857709a-2ca3-4532-be7d-266339e6f9fe` | `0.38` | `2.70` | `0.92` | `0.84` | `0.68` | `(0.710, 0.620, 0.530)` | `1.00` |
| `63` | `soot` | `fb690873-f155-4464-975f-db08d3f8313f` | `0.95` | `3.50` | `0.29` | `0.56` | `0.78` | `(0.021, 0.019, 0.017)` | `0.91` |
| `64` | `ash` | `84e0a15e-50a6-4a9f-b85c-4c3899a00bfa` | `0.35` | `1.80` | `1.20` | `0.70` | `0.52` | `(0.500, 0.465, 0.408)` | `0.92` |
| `65` | `ember` | `d528ef00-d84a-41fc-a906-978a0e6cc8e4` | `0.19` | `2.10` | `0.54` | `0.37` | `0.65` | `(0.046, 0.035, 0.027)` | `0.83` |
| `66` | `spark` | `54f68770-830e-4ac1-9c57-7d988b9cf9e3` | `0.22` | `1.65` | `0.61` | `0.48` | `0.69` | `(0.115, 0.084, 0.056)` | `0.76` |

### 6.5 Liquid Catalog (`IDs 67..72`, 6 Archetypes)

Every `LiquidRecord` (`groupId = 12`) gets `TraitBulk | TraitThermal | TraitOptical | TraitLiquid` (`emissivity = 0.96`, optical base albedo `(0.015, 0.032, 0.042)`, roughness `0.03`, SSS radius `0.02 m`, `wetDarkenFactor = 1.0`, dielectric IOR = `refractive_index`).

| `MaterialId` | JSON `name` | UUID | $\rho$ ($\text{kg/m}^3$) | $K_{\text{bulk}}$ (GPa) | $c_p$ ($\text{J/kg·K}$) | $k$ ($\text{W/m·K}$) | $L_v$ ($\text{kJ/kg}$) | $T_{\text{freeze}}$ (K) | $T_{\text{boil}}$ (K) | $\alpha_V$ ($\text{K}^{-1}$) | $n$ (IOR) |
| :---: | :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `67` | `fresh_water` | `39c62f93-26bd-4ba6-b149-d83f7612a537` | `998.21` | `2.18` | `4184.0` | `0.598000` | `2256.4` | `273.1525` | `373.1243` | `0.000207` | `1.3330` |
| `68` | `seawater` | `ae280e2d-78ef-418b-83c4-378f88f978d0` | `1024.80` | `2.30` | `3994.0` | `0.590000` | `2256.4` | `271.2400` | `373.6400` | `0.000257` | `1.3390` |
| `69` | `ethanol` | `86bdad40-f890-4def-9265-ab58f726decb` | `790.37` | `0.87` | `2400.0` | `0.171000` | `853.0` | `159.0000` | `351.5000` | `0.001180` | `1.3610` |
| `70` | `glycerol` | `fccd98d5-b503-4ee4-a84c-f60425e86bbb` | `1261.30` | `4.54` | `2401.7` | `0.285000` | `852.0` | `291.8000` | `563.0000` | `0.000503` | `1.4730` |
| `71` | `silicone20` | `63a6c5b9-2e33-42d2-b5f2-302ffd1a7654` | `950.00` | `1.00` | `1600.0` | `0.142256` | `0.0` | `0.0000` | `0.0000` | `0.001070` | `1.4009` |
| `72` | `silicone100` | `6df3f189-af48-468c-bea1-22c73bc87470` | `966.00` | `1.00` | `1500.0` | `0.154808` | `0.0` | `0.0000` | `0.0000` | `0.000960` | `1.4025` |

---

## 7. Coupled Surface Thermodynamics & Time-Evolving Physics

All three inline physics evaluators compile identically on C++20 and Metal GPU.

### 7.1 Capillary Washburn Imbibition (`washburnImbibition`)

**Signatures (`MaterialTraits.hpp:369-403, 1053-1058, 3325-3330`):**
```cpp
// Dual CPU/Metal core accepting explicit MaterialSynthesisParams (default overload uses defaultMaterialSynthesisParams()):
inline WashburnState washburnImbibition(
    PorousTrait p, float contactSeconds, float availableFilmMm,
    float liquidDensityKgM3, float liquidViscosityPaS, float liquidTensionNm,
    MaterialSynthesisParams synth );
// Host convenience overload accepting MaterialSynthesisConfig (also exposed on MaterialLibrary::washburnImbibition):
inline WashburnState washburnImbibition(
    PorousTrait p, float contactSeconds, float availableFilmMm,
    float liquidDensityKgM3, float liquidViscosityPaS, float liquidTensionNm,
    const MaterialSynthesisConfig& cfg ) noexcept;
```

#### Governing Equations

1. **Early-Out Guard:** If $\phi_{\text{conn}} \le 10^{-6}$, $t \le 0$, or $h_{\text{film}} \le 0$, returns `{0, 0, 0, 0}`.
2. **Lucas-Washburn Capillary Kinetics:**
   $$\cos\theta = \max\left(0,\ \cos\left(\theta_{\text{adv}} \cdot \frac{\pi}{180}\right)\right), \quad r = \max(10^{-8},\ r_{\text{pore}}), \quad \mu = \max(10^{-5},\ \mu_{\text{liq}})$$
   $$D_W = \frac{\gamma\, r\, \cos\theta}{2\,\mu}, \qquad h_W(t) = \sqrt{\max(0,\ D_W\, t)}$$
   Notice that hydrophobic surfaces ($\theta_{\text{adv}} \ge 90^\circ$, such as `tar_block` at $114^\circ$, `mastic` at $99^\circ$, `pitch_pine` at $96^\circ$, `coal_dust` at $91^\circ$, `wheel_grease` at $112^\circ$) yield $\cos\theta = 0 \Rightarrow h_W = 0$.
3. **Harmonization with Empirical Sorptivity ($S$):**
   $$m_W = h_W(t)\cdot \phi_{\text{cap}}^{\ast}\cdot \rho_{\text{liq}}, \qquad m_S = \begin{cases} S \sqrt{t} & S > 0 \\ 0 & \text{otherwise} \end{cases}$$
   $$m_{\text{driven}} = \begin{cases} \frac{1}{2}(m_S + m_W) & m_S > 0 \\ m_W & \text{otherwise} \end{cases}$$
   where $\phi_{\text{cap}}^{\ast} = \max(10^{-4},\ \phi_{\text{cap}})$. Because both $m_W \propto \sqrt{t}$ and $m_S \propto \sqrt{t}$, their arithmetic blend preserves exact $t^{1/2}$ scaling in the unsaturated regime (verified in `MaterialsFluidGasTest.mm:681`: at $4\times$ contact time, $h(0.20\text{ s}) / h(0.05\text{ s}) = 2.0000 \pm 10^{-4}$).
4. **Supply & Weathered-Skin Storage Caps:**
   $$m_{\text{avail}} = h_{\text{film,mm}} \cdot 10^{-3} \cdot \rho_{\text{liq}}, \qquad m_{\max} = d_{\text{skin}} \cdot \phi_{\text{conn}} \cdot \rho_{\text{liq}}, \quad d_{\text{skin}} = 0.012\text{ m (12 mm)}$$
   $$m_{\text{abs}} = \min\!\big(m_{\text{driven}},\ \min(m_{\text{avail}},\ m_{\max})\big)$$
5. **Derived Penetration, Pore Saturation & Swelling Strain:**
   $$h_{\text{pen}} = \frac{m_{\text{abs}}}{\max(10^{-5},\ \phi_{\text{cap}}^{\ast}\cdot\rho_{\text{liq}})}, \qquad s_{\text{pore}} = \text{sat}\!\left(\frac{m_{\text{abs}}}{\max(10^{-6},\ m_{\max})}\right), \qquad \varepsilon_{\text{swell}} = \alpha_{\text{swell}}\cdot s_{\text{pore}}$$

### 7.2 Continuous Frost, Rime & Black-Ice Phase Transition (`evaluateFrostPhase`)

**Signatures (`MaterialTraits.hpp:418-447, 1061-1067, 3332-3337`):**
```cpp
inline FrostPhaseState evaluateFrostPhase(
    float surfaceTempK, float wetness01, float frostCover01,
    float salinityGkg, float dryFriction, float wetFriction,
    MaterialSynthesisParams synth );
// Plus default overload, MaterialSynthesisConfig overload, and MaterialLibrary::evaluateFrostPhase(...)
```

#### Phase-Transition State Diagram (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> WarmSurface: T > T_freeze + 0.6 K
    WarmSurface --> TransitionRamp: T <= T_freeze + 0.6 K (waterAvail > 0)
    TransitionRamp --> WarmSurface: T > T_freeze + 0.6 K
    TransitionRamp --> FrozenFully: T <= T_freeze - 1.8 K

    state FrozenFully {
        [*] --> GlazeBlackIce: wetness01 >> frostCover01 (glaze -> 1.0)
        [*] --> CrystallineRime: frostCover01 >> wetness01 (glaze -> 0.0)
        GlazeBlackIce: mu -> 0.085, Rough -> 0.055, Crust -> 2.4 J/m2
        CrystallineRime: mu -> 0.340, Rough -> 0.560, Crust -> 0.8 J/m2
    }

    FrozenFully --> TransitionRamp: Warming above T_freeze - 1.8 K
```

#### Exact Equations

1. **UNESCO-Linearized Brine Freezing-Point Depression:**
   $$S = \text{clamp}(S_{\text{g/kg}},\ 0,\ 42), \qquad T_{\text{freeze}}(S) = 273.1525 - 0.054\cdot S\text{ [K]}$$
   - Fresh water ($S = 0$): $T_{\text{freeze}} = 273.1525\text{ K}$ ($+0.0025^\circ\text{C}$).
   - Tidal canal minimum ($S = 28\text{ g/kg}$, auto-enforced in `ZoneCanal`): $T_{\text{freeze}} = 271.6405\text{ K}$ ($-1.51^\circ\text{C}$).
   - Full seawater ($S = 35\text{ g/kg}$): $T_{\text{freeze}} = 271.2625\text{ K}$ ($-1.89^\circ\text{C}$).
2. **Smooth Hermite Freezing Ramp & Ice Fraction:**
   $$f_{\text{ramp}} = \text{smoothstep}(T_{\text{freeze}} + 0.6,\ T_{\text{freeze}} - 1.8,\ T_{\text{surf}})$$
   $$w_{\text{avail}} = \text{sat}(\text{wetness} + \text{frostCover}), \qquad f_{\text{ice}} = f_{\text{ramp}}\cdot w_{\text{avail}}$$
   Note the descending bounds in `mSmoothstep(hi, lo, x)`: `f_ramp = 0` at $T \ge T_f + 0.6\text{ K}$, `0.5` at $T = T_f - 0.6\text{ K}$, and `1.0` at $T \le T_f - 1.8\text{ K}$.
3. **Glaze (Black Ice) vs. Rime Discrimination:**
   $$g = \begin{cases} \text{sat}\!\left(\dfrac{\text{wetness}}{\max(10^{-4},\ \text{wetness} + \text{frostCover})}\right) & f_{\text{ice}} > 10^{-5} \\ 0 & \text{otherwise} \end{cases}$$
   A wet road freezing (`wetness > 0, frostCover = 0`) produces $g = 1.0$ (mirror-smooth black ice); dry stone gathering frost hoar (`wetness = 0, frostCover > 0`) produces $g = 0.0$ (rough crystalline rime).
4. **Coupled Mechanical & Optical Targets:**
   $$\mu_{\text{liq}} = \text{mix}(\mu_{\text{dry}},\ \mu_{\text{wet}},\ \text{sat}(\text{wetness})), \qquad \mu_{\text{frozen}} = \text{mix}(0.34,\ 0.085,\ g)$$
   $$\mu_{\text{eff}} = \text{mix}(\mu_{\text{liq}},\ \mu_{\text{frozen}},\ f_{\text{ice}})$$
   $$\alpha_{\text{rough}} = \text{mix}(0.56,\ 0.055,\ g), \qquad n_{\text{eff}} = \text{mix}(1.333,\ 1.309,\ f_{\text{ice}})$$
   $$G_{c,\text{crust}} = \text{mix}(0.8,\ 2.4,\ g)\cdot f_{\text{ice}}\text{ [J/m}^2\text{]}, \qquad \kappa_{\text{stiff}} = 1 + 4.5\cdot f_{\text{ice}}\cdot\text{sat}(\text{wetness} + 0.25)$$

### 7.3 Coupled Acoustic & Brittle Fracture Synthesis (`synthesizeAcousticFracture`)

**Signatures (`MaterialTraits.hpp:449-479, 1070-1073, 3339-3345`):**
```cpp
inline AcousticFractureResponse synthesizeAcousticFracture(
    BulkTrait bulk, MechanicalTrait mech, PorousTrait porous,
    float poreSaturation01, float iceFraction01,
    MaterialSynthesisParams synth );
// Plus default overload, MaterialSynthesisConfig overload, and MaterialLibrary::synthesizeAcousticFracture(...)
```

#### Governing Equations

1. **Water-Filled Pore Density & Frozen Matrix Stiffening:**
   $$\rho_{\text{eff}} = \rho_{\text{bulk}} + \phi_{\text{conn}}\, s_{\text{pore}} \cdot 1000.0$$
   $$K_{\text{eff}} = \max\!\big(10^6,\ K_{\text{bulk}}\cdot(1 + 1.8\, f_{\text{ice}})\big), \qquad c_{\text{eff}} = \sqrt{\frac{K_{\text{eff}}}{\max(1,\ \rho_{\text{eff}})}}, \qquad Z = \rho_{\text{eff}}\, c_{\text{eff}}\text{ [Rayl]}$$
2. **Impact Ring Pitch & Biot Viscous Pore Damping:**
   $$f_{\text{ring}} = \text{clamp}\!\big(0.045\, c_{\text{eff}} + 180\cdot\text{sat}(e),\ 65,\ 4800\big)\text{ [Hz]}$$
   $$m_{\text{wet}} = \text{sat}\!\big(0.55\cdot s_{\text{pore}}\cdot(0.35 + \phi_{\text{conn}})\big)$$
   $$\zeta = \text{clamp}\!\big(0.04 + 0.55\cdot(1 - e) + 0.32\, m_{\text{wet}} - 0.14\, f_{\text{ice}},\ 0.02,\ 0.96\big)$$
   Notice the physical realism: water inside open pores raises $\rho_{\text{eff}}$ (lowering wave speed $c_{\text{eff}}$ and pitch) while increasing viscous Biot damping $\zeta$ (`+0.32 * wetMute`); freezing reverses damping (`-0.14 * iceFraction01`) and boosts stiffness (`1 + 1.8 * iceFraction01`), making frozen soil and wet timber ring sharply!
3. **Brittle Fracture, Impact Gain, Ice Crack & Scuff Roughness:**
   $$G_{c,\text{brittle}} = \max\!\big(0.5,\ G_c\cdot(1 - 0.35\, f_{\text{ice}}) + 2.2\, f_{\text{ice}}\big)\text{ [J/m}^2\text{]}$$
   $$g_{\text{impact}} = \text{sat}\!\left(\frac{Z}{1.4\times 10^7}\right), \qquad \sigma_{\text{iceCrack}} = \begin{cases} \text{mix}(6\times 10^5,\ 2.2\times 10^6,\ f_{\text{ice}}) & f_{\text{ice}} > 0.05 \\ 0 & \text{otherwise} \end{cases}$$
   $$s_{\text{scuff}} = \text{clamp}\!\big(0.4 + 1.2\,\mu_{\text{dry}} - 0.35\, f_{\text{ice}},\ 0.1,\ 2.5\big)$$

---

## 8. Location-Aware Deterministic Synthesizer (`synthesizeLocalMaterial`)

`synthesizeLocalMaterial(LocalMaterialQuery q)` (plus `synthesizeLocalMaterial(q, MaterialSynthesisParams)`, `synthesizeLocalMaterial(q, const MaterialSynthesisConfig&)`, and `MaterialLibrary::synthesizeLocalMaterial(q)`, `MaterialTraits.hpp:729-1078, 3347-3349`) deterministically synthesizes a complete 352-byte `LocalMaterialProfile` purely from world coordinates, district/zone tags, exposure, weather, seed, and configured `MaterialSynthesisParams` / `MaterialSynthesisConfig`.

### 8.1 Multi-Scale World-Anchored Addressing Hierarchy

1. **Ward / Block Grid (50 m × 50 m):**
   `blockX = mCourseIndex(wx + 2500, 5000)`, `blockY = mCourseIndex(wy + 2500, 5000)`, `blockHash = mWard(blockX, blockY)`.
2. **Lot Grid (3.17 m × 4.03 m):**
   `lotHash = mWard(mCourseIndex(wx, 317), mCourseIndex(wy, 403))`.
3. **Repair Patch Grid (1.95 m × 1.81 m, offset `+55, +74` cm):**
   `patchVal = mGrain(patchHash, 14u)`; `repaired = (patchVal > 0.855f)` (~14.5% of patches represent historic street repairs).
4. **Individual Stone / Brick Course Module:**
   Pitch $P = \texttt{kZoneCoursePitch}[\text{zone}]$ (`25 / 25 / 100 / 55 / 22 / 32 / 25` cm), vertical slice `16 cm`:
   - `stoneI = mCourseIndex(wx, P)`, `stoneJ = mCourseIndex(wy, 0.5 * P)`, `stoneK = mCourseIndex(wz, 16)`.
   - `stoneHash = mPermute(mWard(stoneI, stoneJ) ^ (stoneK * 0x57b5b559u) ^ (zone * 0x9e3779b9u) ^ variationSeed)`.
   - `groutHalfCm = 0.35 + 0.22 * mGrain(stoneHash, 8u)`, distance to nearest course edge `distEdge`, smooth mortar fraction `jointFrac = 1 - smoothstep(0.4 * groutHalfCm, groutHalfCm + 0.9, distEdge)`.
5. **Age Synthesis (`years` & `age01`):**
   - If `q.ageYears >= 0.f`, uses caller-supplied age directly.
   - If `q.ageYears < 0.f`, repaired patches synthesize `0.25..4.25 yr`; original stock synthesizes `7..70 yr` from weighted lot/block/stone grain (`0.47 * lot + 0.38 * block + 0.15 * stone`). Normalized `age01 = sat(years / 70)`.

### 8.2 Primary Architectural Stock & Deposit Selection Matrix

#### Primary Stock Selection (`primaryId`)

| `StreetZone` | District / Condition | Selection Rule (`cut = 0.81 * stone + 0.19 * lot`) |
| :--- | :--- | :--- |
| `ZoneFootway` | Repaired (`patchVal > 0.855`) | `StockRag` |
| `ZoneFootway` | `districtId == 1` | `cut < 0.71 ? StockCleft : StockPennant` |
| `ZoneFootway` | Other districts | `cut < 0.74 ? StockYork : StockCleft` |
| `ZoneKerb` | All districts | `cut < 0.25 ? StockCornish : StockSett` |
| `ZoneChannel` | All districts | `cut < 0.72 ? StockWhin : StockSett` |
| `ZoneWall` | `districtId ∈ {0, 1}` | `cut < 0.45 ? StockRag : StockStockBrick` |
| `ZoneWall` | `districtId ∈ {2, 3, 4, 5}` | `cut < 0.30 ? StockKiln : StockStockBrick` |
| `ZoneRoof` | All districts | `cut < 0.88 ? StockSlateRoof : StockIron` |
| `ZoneCanal` | All districts | `cut < 0.58 ? StockRag : StockWhin` |
| `ZoneCarriageway` | Repaired (`selectRoadStock`) | `cut < 0.14 ? StockEngineering : cut < 0.61 ? StockSett : StockWhin` |
| `ZoneCarriageway` | `districtId == 1` | `cut < 0.68 ? StockWhin : cut < 0.92 ? StockPennant : StockSett` |
| `ZoneCarriageway` | `districtId == 2`, `campaign < 0.64` | `StockMacadam` (else default carriageway mix) |
| `ZoneCarriageway` | `districtId == 3` | `cut < 0.32 ? StockFlint : cut < 0.91 ? StockSett : StockWhin` |
| `ZoneCarriageway` | `districtId == 4`, `campaign < 0.52` | `cut < 0.84 ? StockWoodBlock : StockTarBlock` |
| `ZoneCarriageway` | `districtId == 5`, `campaign < 0.32` | `StockAsphalt` |
| `ZoneCarriageway` | `districtId == 5`, `0.32 <= campaign < 0.76` | `cut < 0.73 ? StockTarBlock : StockWoodBlock` |
| `ZoneCarriageway` | Fallback (`districtId == 0` or campaign miss) | `cut < 0.08 ? StockCornish : cut < 0.36 ? StockWhin : cut < 0.81 ? StockSett : StockPennant` |
| **Joint Override** | `!isBound && jointFrac > 0.62` (`isBound` = Asphalt / Macadam / Iron) | `ZoneChannel / ZoneKerb / ZoneWall / patchVal < 0.32` → `StockPointing`, else `StockSand` |

#### Loose Deposit Stock Selection (`depositId`, `depRand = mGrain(stoneHash, 31u)`)

| Condition (Priority Order) | Deposit Stock |
| :--- | :--- |
| `zone == ZoneCanal` | `StockSilt` |
| `zone == ZoneChannel` | `depRand > 0.59 ? StockSilt : StockAsh` |
| `districtId == 1` | `depRand < 0.48 ? StockDust : StockGrit` |
| `districtId == 2` | `depRand < 0.61 ? StockClay : StockWort` |
| `districtId == 4` | `depRand < 0.56 ? StockStable : StockBrickDust` |
| Default (`districtId ∈ {0, 3, 5}`) | `depRand < 0.55 ? StockClay : StockDust` |

### 8.3 Coupled Field Modulation Formulas (Lines 761–945)

1. **Tidal Capillary Band & Biofilm Algae:**
   - `aboveTideCm = wz - tideCm`
   - `submerged01 = 1 - smoothstep(-2, 18, aboveTideCm)`
   - `tideCapillary01 = (zone == ZoneCanal || aboveTideCm < 65) ? (1 - smoothstep(-5, 55, aboveTideCm)) : 0`
   - `biofilm01 = sat((1 - smoothstep(-10, 42, aboveTideCm)) * (0.45 + 0.55 * age01) * (zone == ZoneCanal ? 1.0 : 0.4))`
   - `effWet = sat(max(q.wetness01, max(submerged01, 0.72 * tideCapillary01)))`
2. **Traffic Wear, Polish, Patina & Distress:**
   - `effWear = sat(max(q.wear01, 0.12 + 0.48 * age01 + 0.18 * mGrain(stoneHash, 7u)))`
   - `polish01 = (primaryId ∈ {StockPointing, StockSand}) ? 0 : sat(0.52 * effWear + 0.25 * age01 - 0.22 * jointFrac)`
   - `patina01 = sat(age01 * (0.35 + 0.65 * exposure) * (0.45 + 0.55 * effWet))`
   - `distress = sat(effWear * (0.4 + 0.6 * age01) + 0.25 * jointFrac)`
   - `shift = mGrain(stoneHash, 0x74a7u) - 0.5` (per-stone variance in `[-0.5, +0.5]`)
3. **Washburn & Frost Integration:**
   - Contact time `contactSec = q.wetDurationS > 0 ? q.wetDurationS : (effWet > 0.01 ? effWet² * 900 : 0)`.
   - `availableFilmMm = effWet * 2.5 + submerged01 * 50.0` (water: `998.2 kg/m³`, `0.001002 Pa·s`, `0.0728 N/m`).
   - `poreSat = max(wb.poreSaturation01, submerged01)`.
   - `tempK = q.surfaceTempK > 150.f ? q.surfaceTempK : 285.15f`; `salinity = (zone == ZoneCanal) ? max(q.salinityGkg, 28.f) : q.salinityGkg`.
4. **Moisture Softening & Frost Stiffening:**
   - `wetSoften = (groupId ∈ {3, 4}) ? (1 - 0.45 * poreSat) : 1.0` (timber and loose/clay soils soften up to 45% when saturated).
   - `youngsModulusPa = base.youngsPa * wetSoften * frost.stiffnessBoost`.
   - `yieldStressPa = base.yieldPa * wetSoften * frost.stiffnessBoost`.
   - `compliancePerPa = base.compliancePerPa * (1 + 0.52 * distress) / (wetSoften * frost.stiffnessBoost)`.
5. **Thermal Pore Coupling:**
   - `waterFrac = connectedPorosity * poreSat`.
   - `specificHeatJkgK = base.thermalCp * (1 - waterFrac) + 4182.0 * waterFrac`.
   - `thermalConductivityWmK = base.thermalK + 0.60 * waterFrac + 1.6 * iceFraction01 * waterFrac`.
   - `emissivity = (groupId == 9) ? mix(0.35, 0.82, patina01) : 0.92` (oxidized iron becomes radiatively black!).
   - `ignitionPointK`: `573 K` (timber, group 3), `640 K` (asphalt/bitumen, group 8), `0 K` (non-combustible).
6. **Optical Synthesis Pipeline (Strict Physical Layering Order):**
   1. Per-stone albedo jitter: `(1 + 0.14*shift, 1 + 0.12*shift, 1 + 0.10*shift)` and polish/distress roughness `clamp(base.rough - 0.17*polish + 0.08*distress, 0.08, 0.99)`.
   2. Oxidation / Patina: Iron (`groupId == 9`) shifts toward rust `(0.24, 0.095, 0.045)`, roughness `0.82`, metallic `0.12`. Brick (`groupId == 2`) develops dry lime efflorescence `(0.58, 0.55, 0.49)` weighted by `patina01 * 0.18 * (1 - effWet)`.
   3. Tidal biofilm algae: blends toward `(0.038, 0.068, 0.034)` with roughness `0.28`.
   4. Loose dust/mud/snow deposit overlay: `dustMm = (0.08 + 0.65*(1 - exposure) + 0.45*jointFrac + 1.8*mudSnow) * (1 - 0.55*polish01)`; `depositBlend = sat(0.85*mudSnow + 0.18*dustMm)`.
   5. Capillary + film wet darkening: `wetDarken = clamp(0.42 + 0.44 * (1 - sat(3 * connectedPorosity)), 0.38, 0.88)`; `opticalWet = sat(max(effWet, 0.85 * poreSat))`; roughness smoothed toward `0.075` by `0.82 * effWet²`.
   6. Frost/glaze ice overlay (`iceFraction01 > 0.005`): blends toward blue-tinted rime/glaze albedo and `frost.opticalRoughnessTarget`, with ice SSS radius `0.008 * iceFraction01` (when `iceFraction01 > 0.1`).
7. **Anisotropy & Course Axis Swapping:**
   - In `ZoneChannel` and `ZoneKerb`, odd `blockX` swaps tangent `(1,0) ↔ (0,1)`.
   - Timber (`groupId == 3`) receives strong optical (`0.45`), friction (`0.88` along / `1.14` across grain), and sorptivity (`2.4x` along-grain wicking) anisotropy.
   - `grooveDepthMm = jointFrac * 4.5 + base.microRoughM * 1000.0`.

---

## 9. Complete C++20 API Reference

All CPU-side catalog types live in `namespace engine::materials` inside `#ifndef __METAL_VERSION__` (`MaterialTraits.hpp:964-3310`).

### 9.1 Configuration & Catalog Record Structs

#### `MaterialRegistryConfig` (`MaterialTraits.hpp:2496-2502`)

```cpp
struct MaterialRegistryConfig {
    uint32_t initialMaterialCapacity    = 256u;  // Power-of-two seed >= 16; auto-grows cleanly
    uint32_t maxMaterials               = 0u;    // 0 = unbounded; >0 throws std::overflow_error on exceed
    float    maxLoadFactor              = 0.65f; // Clamped to [0.25, 0.90]; NaN/Inf -> 0.65
    uint32_t initialMatterSlotCapacity  = 32u;   // Initial size of matterSlotIndex_
    uint32_t initialFabricStockCapacity = 64u;   // Initial size of fabricStockIndex_
};
```

#### `MaterialSynthesisConfig` (`MaterialTraits.hpp:972-981`)

```cpp
struct MaterialSynthesisConfig {
    float washburnSkinDepthM       = 0.012f; // Active capillary weathered skin depth (m)
    float frostFreezeRampUpperK    = 0.6f;   // Upper smoothstep offset above T_freeze (K)
    float frostFreezeRampLowerK    = 1.8f;   // Lower smoothstep offset below T_freeze (K)
    float frostRimeFriction        = 0.34f;  // Crystalline rime friction coefficient
    float frostGlazeFriction       = 0.085f; // Smooth black-ice glaze friction coefficient
    float frostStiffnessBoostScale = 4.5f;   // Frozen pore-matrix stiffness multiplier
    float acousticWetMuteScale     = 0.55f;  // Biot viscous pore damping scale
    std::array<float, 7> zoneCoursePitchCm{ 25.f, 25.f, 100.f, 55.f, 22.f, 32.f, 25.f };
};
```

#### Domain Record Structs (`MaterialTraits.hpp:983-1071`)

| Struct | Members (Defaults) | Registration Conversion Rules |
| :--- | :--- | :--- |
| `MatterRecord` | `uuid`, `legacyMatterSlot=0`, `densityKgM3=1000`, `friction=0.5`, `restitution=0.1`, `shearKPa=0`, `separationJm2=0`, `wetGripRatio=0.78`, `wornGripRatio=0.92`, `crushPa=1e5`, `scourJm2=250`, `hasPorosity=false`, `connectedPorosity=0`, `capillaryPorosity=0`, `sorptivityKgM2RootS=0`, `drainSeconds=0`, `fallingFraction=0`, `albedoR/G/B=(0.35,0.33,0.31)`, `roughness=0.65`, `metallic=0`, `ior=1.5` | Sets `TraitBulk\|TraitMechanical\|TraitThermal\|TraitOptical` (+ `TraitPorous` if `hasPorosity`). Registers `legacyMatterSlot` in `matterSlotIndex_`. `groupId = 0`. |
| `FabricStockRecord` | `uuid`, `groupId=1`, `stockId=0`, `legacyMatterSlot=0`, `connectedPorosity=0`, `capillaryPorosity=0`, `sorptivityKgM2RootS=0`, `conductivityMps=0`, `manningN=0.013`, `retainedMm=0.02`, `advancingDeg=70`, `recedingDeg=30`, `compliancePerPa=1e-11`, `durabilityJm2=500`, `dryDensityKgM3=2000`, `grainDensityKgM3=2500`, `grainDiameterM=0`, `erosionThresholdPa=0`, `erodibilityKgM2SPa=0`, `depositThresholdPa=0`, `roughness=0.65`, `roughnessM=0.0002`, `compressivePa=0`, `flexuralPa=0`, `dryFriction=-1`, `restitution=-1` | Sets `TraitBulk\|TraitMechanical\|TraitThermal\|TraitOptical\|TraitAnisotropic`, + `TraitPorous` if `connectedPorosity > 0`, + `TraitDeposit` if `erodibilityKgM2SPa > 0 \|\| grainDiameterM > 0`. Complements thermal & albedo/metallic from `detail::stockBaseline(stockId)`. Negative `dryFriction`/`restitution` fall back to `stockBaseline`. Registers `stockId` in `fabricStockIndex_`. |
| `TextileRecord` | `uuid`, `warpJcm2=0.2`, `fillJcm2=0.2`, `sewnJcm2=0.1`, `wearAt=0.5`, `relaxSeconds=0.5` | Sets `TraitBulk\|TraitPorous\|TraitMechanical\|TraitThermal\|TraitTextile\|TraitOptical\|TraitAnisotropic`, `groupId = 10`. Converts $\text{J/cm}^2 \to \text{N/m}$ (`* 1e4`). |
| `DepositRecord` | `uuid`, `captureMps=0.35`, `wetBinding=2.0`, `scourRatio=0.8`, `launchMps=0.7`, `wetBrightness=0.65`, `tintR/G/B=(0.5,0.45,0.4)`, `roughness=0.9` | Sets `TraitBulk\|TraitOptical\|TraitDeposit`, `groupId = 11`. `erosionShearThresholdPa = 0.12 * scourRatio`. |
| `LiquidRecord` | `uuid`, `densityKgM3=998.21`, `bulkPa=2.18e9`, `cpJkgK=4184`, `conductivityWmK=0.598`, `latentJkg=2256400`, `freezingK=273.1525`, `boilReferenceK=373.1243`, `expansionPerK=0.000207`, `refractiveIndex=1.333` | Sets `TraitBulk\|TraitThermal\|TraitOptical\|TraitLiquid`, `groupId = 12`. |

#### `MaterialTraitsConfig` (`MaterialTraits.hpp:2504-2692`)

| Method | Signature | Behavior |
| :--- | :--- | :--- |
| `defaults()` | `static MaterialTraitsConfig defaults()` | Constructs the complete 73-record default config matching `material_traits_config.json` 1-to-1. |
| `fromConfig(...)` | `static ConfigResult<MaterialTraitsConfig> fromConfig(const ConfigObject& obj, std::string_view filePath)` | Strict schema v1 parser. Validates all types, ranges, canonical UUIDs, combined `max_materials` ceiling, and `finishStrict()` unknown-key check. |
| `loadDefaultConfig(...)` | `static ConfigResult<const MaterialTraitsConfig*> loadDefaultConfig(ConfigRegistry& registry)` | Calls `registry.loadEngine<MaterialTraitsConfig>("Materials/MaterialTraits")`. |

### 9.2 `MaterialLibrary` Class Reference (`MaterialTraits.hpp:2694-3276`)

```mermaid
classDiagram
    class MaterialLibrary {
        -MaterialRegistryConfig registryCfg_
        -MaterialSynthesisConfig synthesisCfg_
        -vector~MaterialArchetype~ archetypes_
        -vector~Uuid~ uuids_
        -vector~BulkTrait~ bulk_
        -vector~PorousTrait~ porous_
        -vector~MechanicalTrait~ mechanical_
        -vector~ThermalTrait~ thermal_
        -vector~TextileTrait~ textile_
        -vector~OpticalTrait~ optical_
        -vector~DepositTrait~ deposit_
        -vector~HashSlot~ uuidIndex_
        -size_t tableMask_
        -vector~MaterialId~ matterSlotIndex_
        -vector~MaterialId~ fabricStockIndex_
        +createEmpty(regCfg) MaterialLibrary
        +buildFromConfig(cfg) MaterialLibrary
        +buildDefaultTable() MaterialLibrary
        +defaultTable() const MaterialLibrary&
        +standard() const MaterialLibrary&
        +configure(cfg) void
        +setRegistryConfig(regCfg) void
        +reserveMaterials(expectedTotalMaterials) void
        +registerMatter(d) MaterialId
        +registerFabricStock(d) MaterialId
        +registerTextile(d) MaterialId
        +registerDeposit(d) MaterialId
        +registerLiquid(d) MaterialId
        +registerCustomMaterial(...) MaterialId
        +findByUuid(u) MaterialId
        +findByLegacyMatterSlot(slot) MaterialId
        +findByFabricStockId(stockId) MaterialId
        +uuidOf(id) const Uuid&
        +archetype(id) const MaterialArchetype&
        +bulk(id) const BulkTrait*
        +porous(id) const PorousTrait*
        +mechanical(id) const MechanicalTrait*
        +thermal(id) const ThermalTrait*
        +textile(id) const TextileTrait*
        +optical(id) const OpticalTrait*
        +deposit(id) const DepositTrait*
    }
```

#### Constructors, Factories & Lifecycle Control

| Method | Complexity | Exceptions | Notes |
| :--- | :---: | :--- | :--- |
| `MaterialLibrary()` | $O(N)$ (`N=73`) | `std::bad_alloc` | Builds default 73-record table with `initialMaterialCapacity=256`, `maxMaterials=0`. |
| `explicit MaterialLibrary(const MaterialTraitsConfig& cfg)` | $O(N)$ | `std::overflow_error` if `maxMaterials > 0 && N > maxMaterials` | Builds library from parsed or programmatic config. |
| `static MaterialLibrary createEmpty(const MaterialRegistryConfig& regCfg = {})` | $O(C_{\text{init}})$ | `std::bad_alloc` | Allocates empty table seeded to `nextPowerOfTwo(max(16, initialMaterialCapacity))`. |
| `static MaterialLibrary buildFromConfig(const MaterialTraitsConfig& cfg)` | $O(N)$ | `std::overflow_error` | Named factory equivalent to `MaterialLibrary(cfg)`. |
| `static MaterialLibrary buildDefaultTable()` | $O(N)$ | `std::bad_alloc` | Returns fresh mutable copy of the 73-record default table. |
| `static const MaterialLibrary& defaultTable()` / `standard()` | $O(1)$ amortized | `std::bad_alloc` (first call) | Thread-safe C++11 function-local `static const` immutable singleton. |
| `void configure(const MaterialTraitsConfig& cfg)` | $O(N)$ | `std::overflow_error` | Clears and repopulates entire library from `cfg` (invalidates prior `MaterialId`s). |
| `void setRegistryConfig(const MaterialRegistryConfig& regCfg)` | $O(1)$ or $O(N)$ rehash | `std::overflow_error` if `count() > new maxMaterials` | Updates policy ceiling & `maxLoadFactor`; rehashes upward immediately if required by tighter load factor. |
| `void reserveMaterials(size_t expectedTotalMaterials)` | $O(N)$ if rehash | `std::overflow_error` if `maxMaterials > 0 && expected > maxMaterials` | Reserves `archetypes_`, `uuids_`, `bulk_`, `mechanical_`, `thermal_`, `optical_`, and pre-grows `uuidIndex_` to power-of-two capacity. |

#### Registration Methods (All Return Newly Assigned `MaterialId`)

| Method | Signature | Behavior & Side Effects |
| :--- | :--- | :--- |
| `registerMatter` | `MaterialId registerMatter(const MatterRecord& d)` | Appends Bulk, Mechanical, Thermal, optional Porous, Optical traits; updates `uuidIndex_` and `matterSlotIndex_[d.legacyMatterSlot]`. |
| `registerFabricStock` | `MaterialId registerFabricStock(const FabricStockRecord& d)` | Appends Bulk, optional Porous, Mechanical, Thermal, Optical, optional Deposit traits; sets `TraitAnisotropic`; updates `uuidIndex_` and `fabricStockIndex_[d.stockId]`. |
| `registerTextile` | `MaterialId registerTextile(const TextileRecord& d)` | Appends Bulk, Porous, Mechanical, Thermal, Textile, Optical traits; sets `TraitAnisotropic`; `groupId = 10`. |
| `registerDeposit` | `MaterialId registerDeposit(const DepositRecord& d)` | Appends Bulk, Optical, Deposit traits; `groupId = 11`. |
| `registerLiquid` | `MaterialId registerLiquid(const LiquidRecord& d)` | Appends Bulk, Thermal, Optical traits; sets `TraitLiquid`; `groupId = 12`. |
| `registerCustomMaterial` | `MaterialId registerCustomMaterial(const Uuid& uuid, const BulkTrait* bulk, const MechanicalTrait* mech, const ThermalTrait* thermal, const OpticalTrait* optical, const PorousTrait* porous = nullptr, const TextileTrait* textile = nullptr, const DepositTrait* deposit = nullptr, TraitMask extraFlags = TraitNone, uint32_t groupId = 0u, uint32_t legacyMatterSlot = InvalidTraitIndex, uint32_t fabricStockId = InvalidTraitIndex)` | Fully composable registration: pass non-null pointers only for traits that apply; `TraitBits` are OR'd automatically alongside `extraFlags` (e.g., `TraitAnisotropic \| TraitLiquid`). Optionally binds secondary indices when `!= InvalidTraitIndex`. |

#### O(1) Lookups, Introspection & Zero-Copy SoA Spans

| Method | Complexity | Failure Mode | Returns |
| :--- | :---: | :--- | :--- |
| `findByUuid(const Uuid& u)` | $O(1)$ expected | Returns `InvalidMaterialId` | `MaterialId` |
| `findByLegacyMatterSlot(uint32_t slot)` | $O(1)$ | Returns `InvalidMaterialId` | `MaterialId` |
| `findByFabricStockId(uint32_t stockId)` | $O(1)$ | Returns `InvalidMaterialId` | `MaterialId` |
| `uuidOf(MaterialId id)` | $O(1)$ | Throws `std::out_of_range` | `const engine::core::Uuid&` |
| `archetype(MaterialId id)` | $O(1)$ | Throws `std::out_of_range` | `const MaterialArchetype&` |
| `bulk(id)` / `porous(id)` / `mechanical(id)` / `thermal(id)` / `textile(id)` / `optical(id)` / `deposit(id)` | $O(1)$ `noexcept` | Returns `nullptr` if invalid ID or trait absent | `const <Trait>*` |
| `count()` / `tableCapacity()` / `maxMaterials()` / `maxLoadFactor()` / `loadFactor()` | $O(1)$ `noexcept` | Never fails | Sizing & hash diagnostics |
| `registryConfig()` / `synthesisConfig()` | $O(1)$ `noexcept` | Never fails | `const MaterialRegistryConfig&` / `const MaterialSynthesisConfig&` |
| `archetypes()` / `bulkTable()` / `porousTable()` / `mechanicalTable()` / `thermalTable()` / `textileTable()` / `opticalTable()` / `depositTable()` | $O(1)$ `noexcept` | Never fails | `std::span<const T>` ready for Metal upload |

#### Free Helper Functions (`MaterialTraits.hpp:3278-3309`)

```cpp
MaterialLibrary buildDefaultTable();
const MaterialLibrary& defaultTable();

ConfigResult<MaterialLibrary> loadMaterialCatalogFromConfig(
    const engine::core::ConfigObject& obj,
    std::string_view filePath = "<memory>" );

ConfigResult<MaterialLibrary> loadMaterialCatalogFromConfig(
    const engine::core::ConfigRegistry& registry,
    std::string_view key = "Engine/Materials/MaterialTraits" );
```

### 9.3 Thread-Safety Contract

- **Immutable Singleton & Read-Only Queries:** `MaterialLibrary::standard()` / `defaultTable()` and all `const` lookup/accessor methods (`findByUuid`, `bulk`, `mechanical`, `archetypes()`, etc.) are 100% lock-free and safe for concurrent reads across all worker threads.
- **Mutable Registration:** `register*()`, `reserveMaterials()`, `configure()`, and `setRegistryConfig()` mutate internal `std::vector` storage (which may reallocate and invalidate raw trait pointers and spans). Perform registration during level/asset load or synchronize external writers with a shared mutex (`std::shared_mutex`) or double-buffered immutable `std::shared_ptr<const MaterialLibrary>` publication.

---

## 10. Strict JSON Configuration Schema & Override Layering

**Canonical Base File:** `OrraMetal/Engine/Config/Materials/material_traits_config.json` (1,731 lines)
**Parser:** `MaterialTraitsConfig::fromConfig()` via `engine::core::ConfigReader` (strict RFC 8259: no comments, no trailing commas, no NaN/Inf, no duplicate keys, no unknown keys).

### 10.1 Top-Level Keys & `registry` / `synthesis` Schema

| JSON Key Path | Type | Default | Valid Range / Constraint | Error Code on Violation |
| :--- | :---: | :---: | :--- | :--- |
| `schema_version` | `uint` | `1` | Exact match `== 1` | `SchemaVersionMismatch` |
| `registry.initial_material_capacity` | `uint` | `256` | `[16, 16777216]` | `RangeViolation` |
| `registry.max_materials` | `uint` | `0` | `[0, 16777216]` (`0` = unbounded; when `> 0`, total catalog entries across all 5 arrays must be `<= max_materials`) | `RangeViolation` |
| `registry.max_load_factor` | `float` | `0.65` | `[0.25, 0.90]` | `RangeViolation` |
| `registry.initial_matter_slot_capacity` | `uint` | `32` | `[1, 65536]` | `RangeViolation` |
| `registry.initial_fabric_stock_capacity` | `uint` | `64` | `[1, 65536]` | `RangeViolation` |
| `synthesis.washburn_skin_depth_m` | `float` | `0.012` | `[1e-4, 1.0]` | `RangeViolation` |
| `synthesis.frost_freeze_ramp_upper_k` | `float` | `0.6` | `[0.0, 10.0]` | `RangeViolation` |
| `synthesis.frost_freeze_ramp_lower_k` | `float` | `1.8` | `[0.0, 20.0]` | `RangeViolation` |
| `synthesis.frost_rime_friction` | `float` | `0.34` | `[0.01, 2.0]` | `RangeViolation` |
| `synthesis.frost_glaze_friction` | `float` | `0.085` | `[0.005, 1.0]` | `RangeViolation` |
| `synthesis.frost_stiffness_boost_scale` | `float` | `4.5` | `[0.0, 100.0]` | `RangeViolation` |
| `synthesis.acoustic_wet_mute_scale` | `float` | `0.55` | `[0.0, 2.0]` | `RangeViolation` |
| `synthesis.zone_course_pitch_cm` | `float[7]` | `[25,25,100,55,22,32,25]` | Exact length `7`; each element `[1.0, 1000.0]` | `RangeViolation` / `TypeMismatch` |

### 10.2 Catalog Array Schemas & Validation Bounds

| Array Key | Min / Max Count | Required Item Fields & Exact Bounds |
| :--- | :---: | :--- |
| `matter` | `[1, maxCatalog]` | `name` (string), `uuid` (36-char RFC 4122 hex+hyphens), `legacy_matter_slot` `[0, 65535]`, `density_kg_m3` `[0.01, 30000]`, `friction` `[0, 4]`, `restitution` `[0, 1]`, `shear_kpa` `[0, 1e7]`, `separation_j_m2` `[0, 1e7]`, `wet_grip_ratio` `[0, 4]`, `worn_grip_ratio` `[0, 4]`, `crush_pa` `[0, 1e12]`, `scour_j_m2` `[0, 1e7]`, `has_porosity` (bool), `connected_porosity` `[0, 1]`, `capillary_porosity` `[0, 1]`, `sorptivity_kg_m2_root_s` `[0, 100]`, `drain_seconds` `[0, 1e5]`, `falling_fraction` `[0, 1]`, `albedo` (`vec3`, each `[0, 1]`), `roughness` `[0, 1]`, `metallic` `[0, 1]`, `ior` `[0, 10]` |
| `fabric_stocks` | `[1, maxCatalog]` | `name` (string), `uuid` (canonical UUID), `group_id` `[0, 65535]`, `stock_id` `[0, 65535]`, `legacy_matter_slot` `[0, 65535]`, `connected_porosity` `[0, 1]`, `capillary_porosity` `[0, 1]`, `sorptivity_kg_m2_root_s` `[0, 100]`, `conductivity_m_s` `[0, 10]`, `manning_n` `[0, 1]`, `retained_mm` `[0, 100]`, `advancing_deg` `[0, 180]`, `receding_deg` `[0, 180]`, `compliance_per_pa` `[0, 1]`, `durability_j_m2` `[0, 1e7]`, `dry_density_kg_m3` `[1, 30000]`, `grain_density_kg_m3` `[1, 30000]`, `grain_diameter_m` `[0, 1]`, `erosion_threshold_pa` `[0, 1e6]`, `erodibility_kg_m2_s_pa` `[0, 100]`, `deposit_threshold_pa` `[0, 1e6]`, `roughness` `[0, 1]`, `roughness_m` `[0, 1]`, `compressive_pa` `[0, 1e12]`, `flexural_pa` `[0, 1e12]`, `dry_friction` `[-1, 4]`, `restitution` `[-1, 1]` |
| `textiles` | `[0, maxCatalog]` | `name` (string), `uuid` (canonical UUID), `warp_j_cm2` `[0, 100]`, `fill_j_cm2` `[0, 100]`, `sewn_j_cm2` `[0, 100]`, `wear_at` `[0, 10]`, `relax_seconds` `[0, 1000]` |
| `deposits` | `[0, maxCatalog]` | `name` (string), `uuid` (canonical UUID), `capture_m_s` `[0, 100]`, `wet_binding` `[0, 100]`, `scour_ratio` `[0, 100]`, `launch_m_s` `[0, 100]`, `wet_brightness` `[0, 2]`, `tint` (`vec3`, each `[0, 1]`), `roughness` `[0, 1]` |
| `liquids` | `[0, maxCatalog]` | `name` (string), `uuid` (canonical UUID), `density_kg_m3` `[1, 30000]`, `bulk_pa` `[1e5, 1e12]`, `cp_j_kg_k` `[10, 50000]`, `conductivity_w_m_k` `[1e-4, 1000]`, `latent_j_kg` `[0, 1e8]`, `freezing_k` `[0, 2000]`, `boil_reference_k` `[0, 3000]`, `expansion_per_k` `[-0.1, 0.1]`, `refractive_index` `[1, 10]` |

### 10.3 Override Resolution & Deep-Merge Semantics

`ConfigRegistry::loadEngine<MaterialTraitsConfig>("Materials/MaterialTraits")` resolves layers in ascending priority (later overrides win):
1. Base engine JSON: `<repo>/Engine/Config/Materials/material_traits_config.json`
2. Registered search roots via `registry.addOverrideSearchRoot(dir)` (searched as `<dir>/Materials/material_traits_config.json`, `<dir>/Engine/Materials/material_traits_config.json`, or `<dir>/Engine/Config/Materials/material_traits_config.json`)
3. Environment variable `ORRA_CONFIG_OVERRIDES` (colon-separated paths, rightmost wins)

**Critical Deep-Merge Rule:**
- JSON **objects** (such as `registry` and `synthesis`) deep-merge per key — a partial override file containing only `{"registry": {"initial_material_capacity": 4096}}` cleanly overrides that single key while inheriting all 73 catalog entries and all other fields from the base file.
- JSON **arrays** (such as `matter`, `fabric_stocks`, `textiles`, `deposits`, `liquids`, `zone_course_pitch_cm`) **replace the entire array** when present in an override file. Therefore, to **add** custom materials without duplicating the 73 baseline entries in JSON, prefer runtime registration via `MaterialLibrary::registerCustomMaterial()` / `register*()` after loading the base catalog (or programmatically merge your project's extra catalog JSON array on top of `MaterialTraitsConfig`).

---

## 11. Cross-System Couplings (Physics, Combat, Acoustics, Fluids & Rendering)

### 11.1 Combat Armor Penetration & Part Breakage (`Engine/Combat/PartBreakSystem.hpp:573-599`)

When a swept weapon hit intersects an `ArmorPartInstance`, `applySweptHit()` queries `matLib->mechanical(def.materialId)`:
- `yieldMPa = max(1.0f, mech->yieldStressPa * 1e-6f)` drives the weapon-vs-armor hardness ratio:
  $$\text{hardnessRatio} = \text{clamp}\!\left(\frac{H_{\text{weapon,MPa}}}{\max(50,\ 2.5\cdot \sigma_{y,\text{MPa}})},\ 0.35,\ 2.0\right)$$
- `fractureJm2 = max(10.0f, mech->fractureToughnessJm2)` drives toughness resistance:
  $$\text{toughnessResist} = \text{clamp}\!\left(\sqrt{\frac{G_c}{1200}},\ 0.5,\ 2.5\right)$$
- `dryFriction` and `restitution` are passed to detached rigid-body armor debris spawned into `ParallelPhysicsWorld`.
- Concrete contrast from the 73-archetype table: `iron` (`ID 12`: `yield = 156 MPa`, `fracture = 3100 J/m²`) produces `toughnessResist = 1.607`, whereas `glass` (`ID 11`: `yield = 220 MPa`, `fracture = 225 J/m²`) produces `toughnessResist = 0.50` — shattering more than $3\times$ faster under blunt impact despite higher compressive strength!

### 11.2 Coupled Thermodynamics Suite (`WaterEquation`, `Enthalpy`, `Condensation`)

`tests/MaterialsFluidGasTest.mm` verifies `MaterialTraits.hpp` alongside OrraMetal's IAPWS-calibrated thermodynamic foundation (`Engine/Physics/Thermo/{WaterEquation,Enthalpy,Condensation}.hpp`):
- **Liquid Catalog Anchor:** `fresh_water` (`ID 67`: $\rho = 998.21\text{ kg/m}^3$, $K = 2.18\text{ GPa}$, $c_p = 4184\text{ J/kg·K}$, $L_v = 2256.4\text{ kJ/kg}$, $T_f = 273.1525\text{ K}$, $T_b = 373.1243\text{ K}$) and `seawater` (`ID 68`: $\rho = 1024.8$, $T_f = 271.24\text{ K}$) anchor the fluid-material boundary used by `washburnImbibition` (water properties `998.2 kg/m³`, `0.001002 Pa·s`, `0.0728 N/m`) and `evaluateFrostPhase` (`273.1525 - 0.054 * S`).
- **Verified IAPWS & Conservation Tolerances (`MaterialsFluidGasTest.mm:411-502`):**
  - `WaterEquation` IAPWS SR6-08 LUT (`[253.15, 383.15] K`): `maxRelRef < 1e-11`, `maxAbsDvdt < 1e-15`, NEON64 `maxRelTherm4 < 1e-12`, NEON32 `maxRelTherm4f < 1e-5`, SoA 16-wide `referenceThermalBatchF` `maxRelBatchF < 1e-6`.
  - `WaterEquation` IAPWS SR1-86 saturation/latent/boiling round-trip (`[273.16, 646.90] K`): `maxRelSat < 1e-11`, `maxRelLat < 1e-10`, `maxBoilErr < 1e-9 K`.
  - `Enthalpy` `invert4` and `evaporate` conservation: `maxInvErr < 1e-10 K`, mass conservation error `< 1e-14 kg`, energy conservation error `< 1e-7 J`.
  - `Condensation` moist-air equilibrium (`Environment::condensed` / `condensed4`): saturation pressure residual `< 1e-2 Pa`, scalar-vs-NEON4 parity `< 1e-12`.

### 11.3 Shallow-Water Infiltration, Poroelastic Deformation & XPBD Cloth Coupling

- **SWE Porous Bed Infiltration (`FluidGasCompute.metal`):** Feeds `PorousTrait::manningN`, `connectedPorosity`, and `hydraulicConductivityMps` into the 2D Kurganov-Tadmor shallow-water solver (`bed = Vec4{z, manningN, connectedPorosity, drainRate}`), debiting both fluid volume and horizontal momentum carried by absorbed water (`MaterialsFluidGasTest.mm:1282-1339`, mass conservation `< 1e-5`).
- **Rolling Deformation Field (`DeformationField.hpp`):** Couples substrate `yieldStressPa`, `youngsModulusPa`, `connectedPorosity`, and ambient temperature for mud rim heave, Biot pore pressure, Darcy surface water squeeze, and sub-zero snow sintering (`MaterialsFluidGasTest.mm:843-1004`).
- **XPBD Cloth & Garments:** Reads `TextileTrait` (`arealMassKgM2`, `warpStiffnessNm`, `weftStiffnessNm`, `biasStiffnessNm`, `bendingRigidityNm`, `wetMassUptakeRatio`, `tearThresholdJm2`, `relaxSeconds`) so wet garments gain up to `+165%` mass (`wetMassUptakeRatio = 1.65`) and soften/cling (`wetFriction = 0.72` vs `dryFriction = 0.58`).

### 11.4 Rendering, Substrate Shading & Voxel GI Integration

- **Zero-Copy Metal Binding & Substrate Material Graph:** Upload `lib.archetypes()`, `lib.opticalTable()`, `lib.porousTable()`, etc. directly into `MTLBuffer`s or run `synthesizeLocalMaterial()` inline in visibility/deferred/compute passes to populate `SubstrateStack` base albedo, roughness, coating IOR, wetness darkening, frost rime/glaze, and directional anisotropy (see [SubstrateMaterialsAndGraphCompiler.md](SubstrateMaterialsAndGraphCompiler.md) and [WeatheringAndFrontierMaterials2030.md](WeatheringAndFrontierMaterials2030.md)).
- **`OrraShader` 5-Layer Composer, 64-Cartridge Library & Frontier Optical Transport:** Physical `MaterialTraits` optical/thermal/porous outputs map directly into the `OrraShader` Waves 1–4 pipeline — feeding the energy-conserving 5-layer `OrraMaterialComposer` (`288 B` `ComposedMaterialGpuBlock`), the 64-cartridge `OrraCanonicalShaderLibrary`, multi-DCC `OrraShaderExchange`, 7-gate `OrraShaderChecker`, and Wave 4A–4D spectral/polarized/micro-fiber/neural/TBDR SER transport. See [OrraShaderSystemAndOpticalTransport.md](../Shaders/OrraShaderSystemAndOpticalTransport.md#22-orramaterialcomposer-orramaterialcomposerhhppmetal), [Wave 2 Canonical Library](../Shaders/OrraShaderSystemAndOpticalTransport.md#32-orracanonicalshaderlibrary-orracanonicalshaderlibraryhhppmetal), and [VisualsAndMaterialsStudio Opt-In Wiring](../Shaders/OrraShaderSystemAndOpticalTransport.md#62-visualsandmaterialsstudio-zero-overhead-opt-in-wiring).
- **Voxel Irradiance GI Coupling (`Engine/World/GI/VoxelIrradiance.{h,hpp,metal}`):** Surface bounces injected into `VoxelIrradiance` read `OpticalTrait::albedoRoughness.xyz` (diffuse bounce reflectance) and `ThermalTrait::emissivity` (thermal/emissive radiance weight) directly from `LocalMaterialProfile` or `MaterialLibrary::optical(id)`, ensuring darkened wet stone (`wetDarkenFactor = 0.38..0.88`) and frosted snow/rime (`albedo -> 0.68..0.73`) automatically change indirect bounce illumination and sky-albedo coupling without separate GI material overrides.

---

## 12. Production Recipes & External Registration Cookbooks

### Recipe 1: Startup Config Loading with Project Override Layering

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include <cstdio>

engine::materials::MaterialLibrary initStudioMaterialLibrary(
    engine::core::ConfigRegistry& registry,
    const std::filesystem::path& projectOverrideDir ) {

    // 1. Register project override root (takes precedence over Engine/Config/...;
    //    ORRA_CONFIG_OVERRIDES env var takes precedence over this root).
    registry.addOverrideSearchRoot( projectOverrideDir );

    // 2. Load & strictly validate Engine/Config/Materials/material_traits_config.json
    //    deep-merged with any <projectOverrideDir>/Materials/material_traits_config.json.
    auto cfgRes = engine::materials::MaterialTraitsConfig::loadDefaultConfig( registry );
    if ( !cfgRes ) {
        std::fprintf( stderr, "FATAL: MaterialTraits config failed: %s\n",
                      cfgRes.error().format().c_str() );
        throw engine::core::ConfigException( cfgRes.error() );
    }

    // 3. Build MaterialLibrary from the registered slot ("Engine/Materials/MaterialTraits").
    auto libRes = engine::materials::loadMaterialCatalogFromConfig( registry );
    if ( !libRes )
        throw engine::core::ConfigException( libRes.error() );

    return std::move( libRes ).value();
}
```

### Recipe 2: Zero-Rehash Pre-Warming & Unbounded Bulk Registration (4,096+ Materials)

Minimal project override JSON (`MyProject/Overrides/Materials/material_traits_config.json`):
```json
{
  "registry": {
    "initial_material_capacity": 4096,
    "max_materials": 0,
    "max_load_factor": 0.65
  }
}
```

Runtime registration of a large procedural/DLC catalog with zero incremental rehashing:
```cpp
using namespace engine::materials;

void registerDlcMaterialPack( MaterialLibrary& lib,
                              std::span<const MatterRecord> dlcMatters,
                              std::span<const FabricStockRecord> dlcStocks ) {
    const size_t targetTotal = lib.count() + dlcMatters.size() + dlcStocks.size();
    // Single upfront allocation & single power-of-two rehash (throws std::overflow_error
    // immediately if a project explicitly configured registry.max_materials < targetTotal).
    lib.reserveMaterials( targetTotal );

    for ( const auto& m : dlcMatters )
        (void)lib.registerMatter( m );
    for ( const auto& f : dlcStocks )
        (void)lib.registerFabricStock( f );

    // Inspect resulting hash health:
    // lib.loadFactor() <= lib.maxLoadFactor() (guaranteed <= 0.65 by default)
}
```

### Recipe 3: Registering a Bespoke Multi-Trait Alloy via `registerCustomMaterial`

```cpp
using namespace engine::materials;

MaterialId registerTemperedBronzeArmor( MaterialLibrary& lib ) {
    engine::core::Uuid bronzeUuid{};
    const bool parsed = detail::parseUuidString(
        "9a1b2c3d-4e5f-4a6b-8c7d-0e1f2a3b4c5d", bronzeUuid );
    if ( !parsed )
        throw std::invalid_argument( "Bad UUID" );

    // Sound speed c = sqrt(105e9 / 8800) = 3454.25 m/s; Z = 3.04e7 Rayl
    const BulkTrait bulk{ 8800.f, 1.05e11f, 8800.f * 3454.25f, 3454.25f };
    const MechanicalTrait mech{
        1.15e11f, // youngsModulusPa (115 GPa)
        0.34f,    // poissonRatio
        2.75e8f,  // yieldStressPa (275 MPa -> PartBreakSystem hardness)
        4200.f,   // fractureToughnessJm2 (high ductile toughness)
        0.42f,    // dryFriction
        0.28f,    // wetFriction
        0.36f,    // wornFriction
        0.31f,    // restitution
        7400.f,   // wearDurabilityJm2
        8.7e-12f, // compliancePerPa
        5.10e8f,  // compressiveStrengthPa
        3.40e8f   // flexuralStrengthPa
    };
    const ThermalTrait thermal{
        380.f,    // specificHeatJkgK
        58.f,     // thermalConductivityWmK
        0.28f,    // emissivity (unpatinated bronze)
        0.f,      // latentHeatJkg
        1223.f,   // meltPointK
        2570.f,   // boilPointK
        0.f,      // ignitionPointK
        1.8e-5f   // thermalExpansionPerK
    };
    const OpticalTrait optical{
        Vec4{ 0.72f, 0.50f, 0.24f, 0.28f }, // linear albedo + base roughness
        Vec4{ 0.35f, 0.62f, 0.48f, 0.f },   // verdigris patina tint, metallic (IOR=0)
        0.00012f, // microRoughnessM
        0.96f,    // metallic
        0.f,      // subsurfaceRadiusM
        0.78f     // wetDarkenFactor
    };

    return lib.registerCustomMaterial(
        bronzeUuid, &bulk, &mech, &thermal, &optical,
        /*porous*/ nullptr, /*textile*/ nullptr, /*deposit*/ nullptr,
        /*extraFlags*/ TraitAnisotropic,
        /*groupId*/ 9u,
        /*legacyMatterSlot*/ InvalidTraitIndex,
        /*fabricStockId*/ InvalidTraitIndex );
}
```

### Recipe 4: Live Metal Compute Dispatch of `synthesizeLocalMaterial` (CPU ↔ GPU Parity)

Metal kernel (including `MaterialTraits.hpp` directly — zero struct duplication):
```metal
#include "Engine/Materials/MaterialTraits.hpp"
using namespace metal;

kernel void evalStreetSurfaceKernel(
    const device engine::materials::LocalMaterialQuery*   queries  [[buffer(0)]],
    device       engine::materials::LocalMaterialProfile* profiles [[buffer(1)]],
    constant     uint&                                    count    [[buffer(2)]],
    uint gid [[thread_position_in_grid]] ) {
    if ( gid >= count ) return;
    profiles[gid] = engine::materials::synthesizeLocalMaterial( queries[gid] );
}
```

Host dispatch (`MTLMathModeSafe` + `MTLMathFloatingPointFunctionsFast`, matching `MaterialsFluidGasTest.mm:120-122` for `< 1e-4` float parity and bit-exact discrete stock/hash parity):
```objc
// queriesBuf: sizeof(LocalMaterialQuery) * count  (64 B/item, 16-byte aligned)
// profilesBuf: sizeof(LocalMaterialProfile) * count (352 B/item, 16-byte aligned)
[enc setComputePipelineState:evalStreetPipe];
[enc setBuffer:queriesBuf offset:0 atIndex:0];
[enc setBuffer:profilesBuf offset:0 atIndex:1];
[enc setBytes:&count length:sizeof(uint32_t) atIndex:2];
[enc dispatchThreads:MTLSizeMake(count, 1, 1)
    threadsPerThreadgroup:MTLSizeMake(64, 1, 1)];
```

### Recipe 5: Enforcing a Hard Policy Ceiling & Testing Rejection Safely

```cpp
MaterialRegistryConfig capped{};
capped.initialMaterialCapacity = 128u;
capped.maxMaterials = 100u; // Hard project ceiling
capped.maxLoadFactor = 0.65f;

auto lib = MaterialLibrary::createEmpty( capped );
// Reserve within ceiling succeeds:
lib.reserveMaterials( 100u );

// Attempting to reserve or register entry #101 throws std::overflow_error loudly
// without mutating existing archetypes or indices:
try {
    lib.reserveMaterials( 101u );
} catch ( const std::overflow_error& e ) {
    std::fprintf( stderr, "Expected policy guard tripped: %s\n", e.what() );
}
```

---

## 13. Verification, Live GPU Parity & Performance Roofline

### 13.1 Automated Test Coverage (`tests/MaterialsFluidGasTest.mm`)

`testMaterialTraitsAndGpuParity()` (`MaterialsFluidGasTest.mm:627-763`) validates every contract on real Apple Silicon Metal hardware:

| Verification Check | Test Method / Input | Pass Criterion |
| :--- | :--- | :--- |
| **Catalog Completeness** | `MaterialLibrary::standard()` | Exact count `== 73u`: `18` Matter (`slots 1..18`), `32` Fabric Stocks (`stockId 0..31`), `12` Textiles, `5` Deposit-only (`!TraitMechanical`), `6` Liquids (`TraitLiquid`). |
| **UUID & Secondary Index Bijection** | Every `id ∈ [0, 72]` | `findByUuid(uuidOf(id)) == id`, `findByLegacyMatterSlot(1..18)` and `findByFabricStockId(0..31)` all valid with non-null `bulk`, `mechanical`, `optical`. |
| **JSON Config Parity** | Parse `Engine/Config/Materials/material_traits_config.json` via `loadMaterialCatalogFromConfig()` | Exact count (`73`) and exact UUID-for-UUID order match against `MaterialLibrary::standard()`. |
| **Washburn $\sqrt{t}$ Kinetics** | Brick pore (`0.28, 0.20, 1e-5, S=0.08`) at `t = 0.05 s`, `0.20 s`, `16.0 s` | `wb4.penetrationDepthM / wb1.penetrationDepthM == 2.0 ± 1e-4` and `wbSat.poreSaturation01 >= 0.999`. |
| **Frost & Black-Ice Transition** | `evaluateFrostPhase` at `288.15 K` vs `268.15 K`, `wetness=0.9, frost=0, salinity=0` | `warm.iceFraction01 == 0`, `glaze.iceFraction01 > 0.85`, `glaze.effectiveFriction < 0.16`. |
| **Live CPU ↔ Metal GPU Parity** | 256 randomized `LocalMaterialQuery` samples across all 6 districts, 7 zones, tide bands, ages, temperatures, frost & mud covers | Exact discrete equality (`primaryStockId`, `depositStockId`, `activeTraits`, `variationHash`) and `maxRelDiff < 1e-4` across density, albedo, roughness, yield stress, acoustic impedance, and effective friction. |

### 13.2 Analytical Physics Visualizations

#### Capillary Washburn Saturation Profile (10 mm Water Film, 0..60 s Contact)

```mermaid
xychart-beta
    title "Washburn Pore Saturation (0 to 1) vs Contact Time (s) Across Calibrated Stocks"
    x-axis "Contact Time (s)" [0, 1, 4, 9, 16, 25, 36, 49, 60]
    y-axis "Pore Saturation (0..1)" 0 --> 1.05
    line "Stock Brick (phi=0.32, S=0.19)" [0.00, 0.26, 0.52, 0.78, 1.00, 1.00, 1.00, 1.00, 1.00]
    line "York Flag (phi=0.089, S=0.021)" [0.00, 0.11, 0.22, 0.33, 0.44, 0.55, 0.66, 0.77, 0.85]
    line "Blue Whin (phi=0.005, S=0.0007)" [0.00, 0.06, 0.12, 0.18, 0.24, 0.30, 0.36, 0.42, 0.46]
    line "Tar Block (adv=114 deg, Hydrophobic)" [0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00]
```

#### Frost & Black-Ice Friction Collapse Across Temperature (Wet Stone `mu_dry=0.72, mu_wet=0.56`)

```mermaid
xychart-beta
    title "Effective Friction vs Surface Temperature (K): Fresh Water vs Canal Brine (35 g/kg)"
    x-axis "Surface Temperature (K)" [269, 270, 271, 271.5, 272, 272.5, 273, 273.5, 274, 275]
    y-axis "Effective Friction (mu)" 0 --> 0.65
    line "Fresh Wet Stone (S=0 g/kg, Glaze)" [0.085, 0.085, 0.085, 0.095, 0.174, 0.322, 0.469, 0.556, 0.560, 0.560]
    line "Canal Brine Stone (S=35 g/kg, Glaze)" [0.085, 0.112, 0.285, 0.431, 0.560, 0.560, 0.560, 0.560, 0.560, 0.560]
    line "Fresh Rime Frost (wet=0, frost=1)" [0.340, 0.340, 0.340, 0.348, 0.411, 0.529, 0.648, 0.717, 0.720, 0.720]
```

#### `MaterialLibrary` Auto-Rehash Capacity Scaling (`initial=256`, `max_load_factor=0.65`)

```mermaid
xychart-beta
    title "MaterialLibrary Hash Load Factor Sawtooth During Unbounded Growth (0..1024 Materials)"
    x-axis "Registered Materials" [73, 166, 167, 332, 333, 665, 666, 1024]
    y-axis "Load Factor (count / tableCapacity)" 0 --> 0.75
    line "Actual Load Factor" [0.285, 0.648, 0.326, 0.648, 0.325, 0.649, 0.325, 0.500]
    line "Max Load Factor Ceiling (0.65)" [0.650, 0.650, 0.650, 0.650, 0.650, 0.650, 0.650, 0.650]
```

### 13.3 Memory Footprint Breakdown

| Resource | Size per Entry | Baseline (73 Archetypes, Cap=256) | Large Open World (4,096 Archetypes, Cap=8,192) |
| :--- | :---: | :---: | :---: |
| `archetypes_` (`MaterialArchetype`) | 48 B | 3.5 KiB | 192 KiB |
| `uuids_` (`engine::core::Uuid`) | 16 B | 1.1 KiB | 64 KiB |
| `uuidIndex_` (`HashSlot`, 20 B) | 20 B / slot | 5.0 KiB | 160 KiB |
| All 7 SoA Trait Tables combined | ~180–256 B | ~13.8 KiB | ~960 KiB |
| Secondary Indices (`matter` + `fabric`) | 4 B / slot | 0.4 KiB | ~0.5 KiB |
| **Total `MaterialLibrary` Footprint** | — | **~24 KiB (fits in L1D cache!)** | **~1.38 MiB (fits in L2 cache!)** |

---

## 14. Audit Notes: Subtle Header, Baseline & Config Nuances

Direct line-by-line inspection of `Engine/Materials/MaterialTraits.hpp` and `Engine/Config/Materials/material_traits_config.json` surfaced **six concrete implementation nuances** every engineer integrating this subsystem should know:

1. **`MaterialSynthesisConfig` / `MaterialSynthesisParams` Wiring Across CPU, `MaterialLibrary` & Metal (`MaterialTraits.hpp:337-479, 729-1078, 3323-3349`):**
   - `MaterialTraitsConfig::fromConfig()` validates and populates all fields of `MaterialSynthesisConfig`, which converts cleanly via `cfg.toParams()` into the dual C++20/Metal POD `MaterialSynthesisParams`.
   - All four synthesis evaluators — `washburnImbibition()`, `evaluateFrostPhase()`, `synthesizeAcousticFracture()`, and `synthesizeLocalMaterial()` — accept `MaterialSynthesisParams` (or host `const MaterialSynthesisConfig&`), and `MaterialLibrary` exposes member wrappers (`lib.washburnImbibition(...)`, `lib.evaluateFrostPhase(...)`, `lib.synthesizeAcousticFracture(...)`, `lib.synthesizeLocalMaterial(...)`) that automatically pass `lib.synthesisConfig()`. Zero-argument standalone overloads delegate to `defaultMaterialSynthesisParams()` matching the base JSON defaults.
2. **Coarse `detail::kStockBaselines[32]` vs. Individually Calibrated `FabricStockRecord` Entries (`MaterialTraits.hpp:498-631` vs `1549-2414`):**
   - `kDefaultFabricStockRecords` and `material_traits_config.json` match **100% identically** across all 73 records.
   - By contrast, the compact GPU/CPU constant table `detail::kStockBaselines[32]` (used by `synthesizeLocalMaterial()` and for optical/thermal complement fields inside `registerFabricStock()`) groups several stocks onto shared prototypes:
     - `StockPine (8)`, `StockOak (9)`, `StockWoodBlock (21)` share `density=640`, `porosity=0.46` in `kStockBaselines` vs distinct `591 / 685 / 558 kg/m³` and `0.45 / 0.47 / 0.54` in `FabricStockRecord`.
     - `StockKiln (6)`, `StockStockBrick (7)`, `StockEngineering (27)` share `density=1780`, `porosity=0.26` in `kStockBaselines` vs `1820 / 1620 / 2160 kg/m³` and `0.26 / 0.32 / 0.102` in `FabricStockRecord`.
     - `StockGrease (30)` aliases `StockDust` (`groupId=4, density=1350, porosity=0.48`) in `kStockBaselines` vs `groupId=8, density=916, porosity=0.0, roughness=0.25` in `FabricStockRecord`.
     - `StockOxide (25)` aliases `StockDust` (`groupId=4, density=1350`) in `kStockBaselines` vs `groupId=5, density=3650` in `FabricStockRecord`.
     - `StockSand (17)` aliases `StockPointing` (`groupId=7`), `StockFlint (26)` aliases `StockRag` (`porosity=0.045` vs `0.008`), and `StockWort (15)` / `StockStable (31)` have `groupId=4` in `kStockBaselines` vs `groupId=6` in `FabricStockRecord`.
   - **Operational takeaway:** Query `MaterialLibrary` (`findByFabricStockId`) when you need the exact individually calibrated physical properties of `oak` vs `pitch_pine` or `wheel_grease`; use `synthesizeLocalMaterial()` for fast, zero-fetch urban architectural shading/physics parity.
3. **`registerFabricStock` `wornFriction` Uses `base.dryFriction` Instead of Overridden `d.dryFriction` (`MaterialTraits.hpp:3036-3040`):**
   - Line 3036 computes `const float dryFric = d.dryFriction >= 0.f ? d.dryFriction : base.dryFriction;`, yet line 3040 writes `base.dryFriction * 0.88f` into `MechanicalTrait::wornFriction` (and `base.wetFriction` into `wetFriction`). For stocks where `d.dryFriction` differs significantly from `base.dryFriction` (e.g., `mastic` `0.23` vs `0.82`, `wheel_grease` `0.23` vs `0.68`, `macadam` `0.53` vs `0.76`), `wornFriction` and `wetFriction` reflect `kStockBaselines` rather than `d.dryFriction`. If registering a custom low-friction stock via `FabricStockRecord`, verify `mechanical(id)->wetFriction` / `wornFriction`, or use `registerCustomMaterial()` to specify all three friction coefficients explicitly.
4. **JSON `"name"` Field Is Validated Then Discarded (`MaterialTraits.hpp:2567, 2598, 2630, 2642, 2659`):**
   - Every item in `matter`, `fabric_stocks`, `textiles`, `deposits`, and `liquids` MUST contain a string `"name"` key (omitting it fails with `MissingRequiredKey`), but `MaterialLibrary` does not store human-readable names in memory — runtime lookup is strictly by `Uuid`, `MaterialId`, `legacyMatterSlot`, or `fabricStockId`.
5. **Secondary Slot Isolation Between `registerMatter` and `registerFabricStock` (`MaterialTraits.hpp:3007, 3053`):**
   - Although `FabricStockRecord` carries a `legacyMatterSlot` field (stored in `MaterialArchetype::legacyMatterSlot`), `registerFabricStock()` only calls `setFabricStockSlot(d.stockId, id)` and intentionally does **not** overwrite `matterSlotIndex_`. Thus `findByLegacyMatterSlot(1..18)` stably resolves to the 18 Matter archetypes (`IDs 0..17`).
6. **`AnisotropyTrait` Has No CPU SoA Table in `MaterialLibrary` (`MaterialTraits.hpp:309-323`):**
   - `TraitAnisotropic` (`1 << 8`) is a semantic flag bit on `MaterialArchetype::traits`; full `AnisotropyTrait` parameters are synthesized per-world-point inside `LocalMaterialProfile::anisotropy`.

---

## 15. Troubleshooting & Diagnostic Runbook

| Symptom | Likely Root Cause | Verification & Remediation |
| :--- | :--- | :--- |
| **`ConfigError [UnknownKey]` when loading override JSON** | Typo in key name or leftover comment/metadata key (`_comment`). `fromConfig()` invokes `finishStrict()`. | Inspect `err.format()` for exact `file:line:col` and key path. Remove unknown keys or match Section 10 schema verbatim. |
| **`ConfigError [RangeViolation]: invalid canonical UUID string`** | UUID missing hyphens, wrong length (`!= 36`), or non-hex character. | Format as canonical 36-char RFC 4122 lowercase/uppercase hex `xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx` (`detail::parseUuidString`). |
| **`std::overflow_error: MaterialLibrary exceeded configured registry.max_materials ceiling`** | Project override set `registry.max_materials > 0` below total baseline (73) + dynamic registrations. | Set `"max_materials": 0` for unbounded growth, or raise `max_materials` above your peak catalog size. Verify `lib.count()` vs `lib.maxMaterials()`. |
| **Override JSON replaced all 73 baseline materials with only 1 entry** | Override file included a `"matter": [ ... ]` array — JSON array merge replaces rather than concatenates. | Keep `"matter"`/`"fabric_stocks"` out of partial override files if only tuning `registry`/`synthesis`, OR register extra materials at runtime via `registerMatter()` / `registerCustomMaterial()`. |
| **`findByUuid()` returns `InvalidMaterialId` (`0xFFFFFFFF`)** | Material registered into a local `MaterialLibrary` instance while querying `MaterialLibrary::standard()`, or `configure()` reset storage. | Pass your active `MaterialLibrary&` explicitly; `standard()` is an immutable singleton containing only the 73 defaults. |
| **CPU vs. Metal GPU `synthesizeLocalMaterial` float diff exceeds `1e-4`** | Metal shader compiled with aggressive fast-math (`MTLMathModeFast`) causing `cos`/`sqrt`/FMA divergence. | Compile Metal libraries with `opts.mathMode = MTLMathModeSafe; opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;` (`MaterialsFluidGasTest.mm:121-122`). |
| **Washburn returns `{0, 0, 0, 0}` on visibly porous surface** | Surface advancing contact angle $\theta_{\text{adv}} \ge 90^\circ$ (hydrophobic, e.g. `tar_block` $114^\circ$, `mastic` $99^\circ$, `pitch_pine` $96^\circ$), or `availableFilmMm <= 0`, or `connectedPorosity <= 1e-6`. | Check `PorousTrait::advancingContactDeg` (`cos(advDeg) == 0` when $\ge 90^\circ$); note `mSorptivity` still drives absorption only when `sorptivityKgM2RootS > 0`. |
| **Surface fails to freeze at `272.5 K` in `ZoneCanal`** | `ZoneCanal` enforces a minimum brackish salinity of `28 g/kg` (`T_freeze = 271.64 K`), shifting the freezing ramp downward by `1.51 K`. | Expected physical brine depression! To test fresh-water freezing, use `ZoneCarriageway`/`ZoneFootway` with `salinityGkg = 0.0f` or cool below `269.8 K`. |
| **Editing `synthesis.frost_glaze_friction` in JSON does not change standalone `evaluateFrostPhase()` output** | Called the default-params free overload instead of the config-wired overload or `MaterialLibrary::evaluateFrostPhase()`. | Call `lib.evaluateFrostPhase(...)` / `lib.synthesizeLocalMaterial(q)` or pass `lib.synthesisConfig()` (or `cfg.toParams()` into Metal shaders) so JSON `synthesis.*` overrides propagate identically on CPU and GPU. |
| **Dangling `const MechanicalTrait*` pointer after registering new materials** | `register*()` triggered `std::vector` reallocation on `mechanical_`. | Store `MaterialId` handles (stable forever across appends) rather than raw trait pointers, or pre-warm with `reserveMaterials(N)` before taking pointers. |

---

## 16. Deterministic Hashing, Course Indexing & Complete `kStockBaselines[32]` GPU Table

For shader engineers, determinism auditors, and physics-vs-rendering parity debugging, this section documents the exact bit-level hash primitives and the entire 32-row `detail::kStockBaselines` lookup table shared between C++20 (`constexpr std::array<StockBaseline, StockCount>`) and Metal (`constant StockBaseline kStockBaselines[StockCount]`).

### 16.1 Bit-Exact Deterministic Math & Hash Primitives (`MaterialTraits.hpp:37-123`)

| Function | Exact Implementation (`MaterialTraits.hpp`) | Purpose & Determinism Notes |
| :--- | :--- | :--- |
| `mPermute(uint32_t x)` | `x = (x ^ (x >> 16u)) * 0x7feb352du;`<br>`x = (x ^ (x >> 15u)) * 0x846ca68bu;`<br>`return x ^ (x >> 16u);` | 32-bit exact bijection (Chris Wellons / Murmur-grade finalizer); zero floating-point ops → bit-identical across ARM64 CPU and Apple Silicon Metal GPU. |
| `mGrain(uint32_t key, uint32_t field)` | `float(mPermute(key ^ (field * 0x9e3779b9u)) >> 8u) * (1.f / 16777216.f)` | Extracts exact 24-bit mantissa uniform random float in `[0.0, 1.0)` using golden-ratio Weyl constant `0x9e3779b9u`. |
| `mCourseIndex(float p, float width)` | `trial = int32_t(p / width);`<br>`first = float(trial) * width;`<br>`return trial - int32_t(p < first) + int32_t(p >= first + width);` | Branchless floor-division that eliminates negative-coordinate off-by-one seams (`-0.01 cm` maps cleanly to course index `-1`, not `0`) and corrects float rounding boundary drift where `p >= (trial+1)*width`. |
| `mWard(int32_t x, int32_t y)` | `mPermute(0x851bb833u ^ uint32_t(x) * 0x5a43ae93u ^ uint32_t(y) * 0x8209089bu)` | Deterministic 2D integer cell hash used for 50 m blocks (`blockHash`), 3.17×4.03 m lots (`lotHash`), 1.95×1.81 m repair patches (`patchHash`), and individual stone courses (`stoneHash`). |
| `mSmoothstep(lo, hi, x)` | `if (mAbs(hi - lo) < 1e-12f) return x >= hi ? 1.f : 0.f;`<br>`t = mSaturate((x - lo) / (hi - lo)); return t * t * (3.f - 2.f * t);` | Supports both ascending (`lo < hi`) and descending (`lo > hi`, used in `evaluateFrostPhase` cooling ramp) intervals safely without NaN division. |

#### Exact `stoneHash` & Grain Channel Allocation Map in `synthesizeLocalMaterial`

| Hash Key | `field` Constant | Meaning |
| :--- | :---: | :--- |
| `blockHash` | `8u` | Block-level construction era component (`0.38` weight in `ageRand`) |
| `blockHash` (`bay`) | `53u` | District paving campaign selector (`campaign` in `selectRoadStock`) |
| `lotHash` | `11u` | Lot-level stone cut variation (`0.19` weight in `cut`) |
| `lotHash` | `22u` | Lot-level age component (`0.47` weight in `ageRand`) |
| `patchHash` | `14u` | Repair patch trigger (`patchVal > 0.855` → repaired; `< 0.32` → mortar pointing in joints) |
| `patchHash` | `19u` | Repaired patch age (`0.25 + 4.0 * grain` years) |
| `stoneHash` | `3u` | Per-stone age jitter (`0.15` weight in `ageRand`) |
| `stoneHash` | `7u` | Per-stone wear jitter (`0.18` weight in `effWear`) |
| `stoneHash` | `8u` | Mortar joint half-width jitter (`0.35 + 0.22 * grain` cm) |
| `stoneHash` | `9u` | Primary per-stone stock selection cut (`0.81` weight in `cut`) |
| `stoneHash` | `31u` | Loose deposit stock selector (`depRand`) |
| `stoneHash` | `0x74a7u` | Symmetric stone-to-stone material variance (`shift = grain - 0.5 ∈ [-0.5, +0.5]`) |

### 16.2 Complete `detail::kStockBaselines[32]` GPU/CPU Constant Table (`MaterialTraits.hpp:498-631`)

Out-of-range `stockId >= 32` falls back safely to `StockDust` (`stockId = 12`, `densityKgM3 = 1350.0`), enforced by compile-time `static_assert` checks (`MaterialTraits.hpp:649-655`).

| `stockId` | `StockKind` | Grp | $\rho$ | $E$ (Pa) | $\sigma_y$ (Pa) | $G_c$ ($\text{J/m}^2$) | $\mu_d / \mu_w$ | $e$ | $\phi / \phi_c$ | $S$ | $K$ (m/s) | $n$ | Adv/Rec | Dur. | Comp. ($\text{Pa}^{-1}$) | Albedo (RGB) | Rough / $R_q$ (mm) | Met | $c_p / k$ | Grain (mm) | $\tau_e$ / Erod |
| :---: | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- | :---: | :---: | :---: | :---: | :---: |
| `0` | `StockWhin` | `1` | `2910` | `6.8e10` | `1.45e8` | `120` | `0.72/0.56` | `0.14` | `.005/.0038` | `0.0007` | `2e-12` | `.013` | `75/32` | `1700` | `1.3e-11` | `(.145,.155,.170)` | `.65/.26` | `0` | `820/2.4` | `0.40` | `0/0` |
| `1` | `StockCornish` | `1` | `2640` | `5.6e10` | `1.85e8` | `110` | `0.74/0.58` | `0.15` | `.006/.0052` | `0.0010` | `2.4e-12` | `.014` | `71/28` | `1500` | `1.7e-11` | `(.245,.240,.232)` | `.60/.35` | `0` | `790/2.9` | `0.70` | `0/0` |
| `2` | `StockSett` | `1` | `2620` | `5.2e10` | `1.55e8` | `95` | `0.71/0.54` | `0.14` | `.017/.011` | `0.0020` | `5e-11` | `.013` | `62/26` | `1350` | `1.6e-11` | `(.185,.185,.182)` | `.63/.41` | `0` | `810/2.5` | `1.20` | `0/0` |
| `3` | `StockPennant` | `1` | `2416` | `3.1e10` | `9.3e7` | `72` | `0.76/0.60` | `0.12` | `.079/.060` | `0.015` | `7e-10` | `.015` | `64/20` | `880` | `3.4e-11` | `(.210,.205,.195)` | `.67/.27` | `0` | `840/2.1` | `0.18` | `0/0` |
| `4` | `StockYork` | `1` | `2390` | `2.9e10` | `1.34e8` | `68` | `0.78/0.62` | `0.12` | `.089/.069` | `0.021` | `9e-10` | `.016` | `61/17` | `760` | `3.8e-11` | `(.285,.265,.220)` | `.68/.31` | `0` | `850/2.0` | `0.24` | `0/0` |
| `5` | `StockCleft` | `1` | `2250` | `2.4e10` | `7.2e7` | `58` | `0.80/0.64` | `0.11` | `.141/.095` | `0.038` | `3e-9` | `.018` | `67/24` | `580` | `4.7e-11` | `(.230,.220,.200)` | `.64/.65` | `0` | `860/1.8` | `0.41` | `0/0` |
| `6` | `StockKiln` | `2` | `1780` | `1.4e10` | `2.2e7` | `36` | `0.77/0.61` | `0.11` | `.26/.18` | `0.12` | `2.5e-8` | `.015` | `54/15` | `380` | `1.2e-10` | `(.310,.155,.110)` | `.74/.48` | `0` | `840/0.78` | `0.35` | `0/0` |
| `7` | `StockStockBrick` | `2` | `1780` | `1.4e10` | `2.2e7` | `36` | `0.77/0.61` | `0.11` | `.26/.18` | `0.12` | `2.5e-8` | `.015` | `54/15` | `380` | `1.2e-10` | `(.310,.155,.110)` | `.74/.48` | `0` | `840/0.78` | `0.35` | `0/0` |
| `8` | `StockPine` | `3` | `640` | `1.1e10` | `4.2e7` | `42` | `0.66/0.48` | `0.16` | `.46/.36` | `0.009` | `4e-9` | `.013` | `86/44` | `780` | `1.1e-10` | `(.195,.140,.095)` | `.56/.22` | `0` | `1600/0.16` | `0.15` | `0/0` |
| `9` | `StockOak` | `3` | `640` | `1.1e10` | `4.2e7` | `42` | `0.66/0.48` | `0.16` | `.46/.36` | `0.009` | `4e-9` | `.013` | `86/44` | `780` | `1.1e-10` | `(.195,.140,.095)` | `.56/.22` | `0` | `1600/0.16` | `0.15` | `0/0` |
| `10` | `StockSlateRoof` | `1` | `2730` | `4.8e10` | `1.15e8` | `64` | `0.58/0.40` | `0.16` | `.009/.004` | `0.0006` | `3e-12` | `.011` | `80/41` | `380` | `2.0e-11` | `(.110,.120,.138)` | `.45/.12` | `0` | `760/2.1` | `0.07` | `0/0` |
| `11` | `StockRag` | `1` | `2480` | `4.4e10` | `1.30e8` | `82` | `0.72/0.55` | `0.15` | `.045/.025` | `0.014` | `1.2e-9` | `.016` | `66/25` | `820` | `2.8e-11` | `(.250,.242,.215)` | `.62/.50` | `0` | `810/2.2` | `0.40` | `0/0` |
| `12` | `StockDust` | `4` | `1350` | `3.5e7` | `6.5e4` | `4.0` | `0.68/0.45` | `0.05` | `.48/.28` | `0.045` | `4e-6` | `.022` | `78/26` | `6.0` | `2e-7` | `(.260,.235,.205)` | `.88/.18` | `0` | `920/0.55` | `0.08` | `.14/.0020` |
| `13` | `StockLime` | `4` | `1350` | `3.5e7` | `6.5e4` | `4.0` | `0.68/0.45` | `0.05` | `.48/.28` | `0.045` | `4e-6` | `.022` | `78/26` | `6.0` | `2e-7` | `(.260,.235,.205)` | `.88/.18` | `0` | `920/0.55` | `0.08` | `.14/.0020` |
| `14` | `StockClay` | `4` | `1180` | `1.8e7` | `4.2e4` | `2.5` | `0.62/0.31` | `0.03` | `.54/.40` | `0.068` | `6e-7` | `.028` | `72/24` | `3.5` | `4e-7` | `(.135,.112,.088)` | `.74/.32` | `0` | `1350/0.85` | `0.04` | `.22/.0012` |
| `15` | `StockWort` | `4` | `1180` | `1.8e7` | `4.2e4` | `2.5` | `0.62/0.31` | `0.03` | `.54/.40` | `0.068` | `6e-7` | `.028` | `72/24` | `3.5` | `4e-7` | `(.135,.112,.088)` | `.74/.32` | `0` | `1350/0.85` | `0.04` | `.22/.0012` |
| `16` | `StockPointing` | `7` | `1620` | `3.2e9` | `4.0e6` | `10` | `0.78/0.62` | `0.08` | `.36/.22` | `0.11` | `1.5e-5` | `.020` | `44/12` | `85` | `4e-9` | `(.335,.315,.270)` | `.83/.45` | `0` | `860/0.95` | `0.48` | `.35/.0008` |
| `17` | `StockSand` | `7` | `1620` | `3.2e9` | `4.0e6` | `10` | `0.78/0.62` | `0.08` | `.36/.22` | `0.11` | `1.5e-5` | `.020` | `44/12` | `85` | `4e-9` | `(.335,.315,.270)` | `.83/.45` | `0` | `860/0.95` | `0.48` | `.35/.0008` |
| `18` | `StockGrit` | `4` | `1350` | `3.5e7` | `6.5e4` | `4.0` | `0.68/0.45` | `0.05` | `.48/.28` | `0.045` | `4e-6` | `.022` | `78/26` | `6.0` | `2e-7` | `(.260,.235,.205)` | `.88/.18` | `0` | `920/0.55` | `0.08` | `.14/.0020` |
| `19` | `StockSilt` | `4` | `1180` | `1.8e7` | `4.2e4` | `2.5` | `0.62/0.31` | `0.03` | `.54/.40` | `0.068` | `6e-7` | `.028` | `72/24` | `3.5` | `4e-7` | `(.135,.112,.088)` | `.74/.32` | `0` | `1350/0.85` | `0.04` | `.22/.0012` |
| `20` | `StockAsphalt` | `8` | `2250` | `3.5e9` | `7.0e6` | `28` | `0.82/0.63` | `0.08` | `.018/.006` | `0.0002` | `1e-12` | `.012` | `99/53` | `435` | `3.7e-10` | `(.072,.074,.078)` | `.53/.19` | `0` | `920/0.75` | `0.65` | `0/0` |
| `21` | `StockWoodBlock` | `3` | `640` | `1.1e10` | `4.2e7` | `42` | `0.66/0.48` | `0.16` | `.46/.36` | `0.009` | `4e-9` | `.013` | `86/44` | `780` | `1.1e-10` | `(.195,.140,.095)` | `.56/.22` | `0` | `1600/0.16` | `0.15` | `0/0` |
| `22` | `StockTarBlock` | `3` | `780` | `1.1e10` | `4.2e7` | `42` | `0.62/0.44` | `0.16` | `.27/.12` | `0.002` | `1e-10` | `.013` | `114/68` | `780` | `1.1e-10` | `(.075,.068,.062)` | `.44/.22` | `0` | `1600/0.16` | `0.15` | `0/0` |
| `23` | `StockMacadam` | `4` | `2100` | `4.2e8` | `3.5e5` | `12` | `0.76/0.57` | `0.07` | `.19/.09` | `0.028` | `8e-6` | `.023` | `68/22` | `178` | `8e-9` | `(.195,.188,.175)` | `.69/1.40` | `0` | `880/1.2` | `4.50` | `2.97/1.3e-5` |
| `24` | `StockIron` | `9` | `7130` | `1.2e11` | `2.4e8` | `3200` | `0.45/0.29` | `0.28` | `0/0` | `0` | `0` | `.012` | `85/33` | `6800` | `8e-12` | `(.220,.212,.205)` | `.42/.15` | `.92` | `460/52` | `0` | `0/0` |
| `25` | `StockOxide` | `4` | `1350` | `3.5e7` | `6.5e4` | `4.0` | `0.68/0.45` | `0.05` | `.48/.28` | `0.045` | `4e-6` | `.022` | `78/26` | `6.0` | `2e-7` | `(.260,.235,.205)` | `.88/.18` | `0` | `920/0.55` | `0.08` | `.14/.0020` |
| `26` | `StockFlint` | `1` | `2480` | `4.4e10` | `1.30e8` | `82` | `0.72/0.55` | `0.15` | `.045/.025` | `0.014` | `1.2e-9` | `.016` | `66/25` | `820` | `2.8e-11` | `(.250,.242,.215)` | `.62/.50` | `0` | `810/2.2` | `0.40` | `0/0` |
| `27` | `StockEngineering` | `2` | `1780` | `1.4e10` | `2.2e7` | `36` | `0.77/0.61` | `0.11` | `.26/.18` | `0.12` | `2.5e-8` | `.015` | `54/15` | `380` | `1.2e-10` | `(.310,.155,.110)` | `.74/.48` | `0` | `840/0.78` | `0.35` | `0/0` |
| `28` | `StockBrickDust` | `4` | `1350` | `3.5e7` | `6.5e4` | `4.0` | `0.68/0.45` | `0.05` | `.48/.28` | `0.045` | `4e-6` | `.022` | `78/26` | `6.0` | `2e-7` | `(.260,.235,.205)` | `.88/.18` | `0` | `920/0.55` | `0.08` | `.14/.0020` |
| `29` | `StockAsh` | `4` | `1350` | `3.5e7` | `6.5e4` | `4.0` | `0.68/0.45` | `0.05` | `.48/.28` | `0.045` | `4e-6` | `.022` | `78/26` | `6.0` | `2e-7` | `(.260,.235,.205)` | `.88/.18` | `0` | `920/0.55` | `0.08` | `.14/.0020` |
| `30` | `StockGrease` | `4` | `1350` | `3.5e7` | `6.5e4` | `4.0` | `0.68/0.45` | `0.05` | `.48/.28` | `0.045` | `4e-6` | `.022` | `78/26` | `6.0` | `2e-7` | `(.260,.235,.205)` | `.88/.18` | `0` | `920/0.55` | `0.08` | `.14/.0020` |
| `31` | `StockStable` | `4` | `1180` | `1.8e7` | `4.2e4` | `2.5` | `0.62/0.31` | `0.03` | `.54/.40` | `0.068` | `6e-7` | `.028` | `72/24` | `3.5` | `4e-7` | `(.135,.112,.088)` | `.74/.32` | `0` | `1350/0.85` | `0.04` | `.22/.0012` |
