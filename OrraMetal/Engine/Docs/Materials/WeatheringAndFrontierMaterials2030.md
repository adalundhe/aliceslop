# Weathering Field & Frontier Materials 2030 Reference Manual

> **Scope:** Authoritative engineering reference for OrraMetal's continuous spatial weathering engine (`WeatheringField`) and the four Frontier Materials 2030 subsystems (`ProceduralMicrostructure`, `StratifiedInterior`, `ThermomechanicalPhase`, and `InverseBrdfFitter`).
>
> **Authoritative Source Files (Verified Read-Only):**
> - [WeatheringField.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/WeatheringField.h), [WeatheringField.hpp](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/WeatheringField.hpp), [WeatheringField.metal](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/WeatheringField.metal), [weathering_field_config.json](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Config/Materials/weathering_field_config.json)
> - [ProceduralMicrostructure.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ProceduralMicrostructure.h), [ProceduralMicrostructure.hpp](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ProceduralMicrostructure.hpp), [ProceduralMicrostructure.metal](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ProceduralMicrostructure.metal), [procedural_microstructure_config.json](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Config/Materials/Frontier/procedural_microstructure_config.json)
> - [StratifiedInterior.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/StratifiedInterior.h), [StratifiedInterior.hpp](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/StratifiedInterior.hpp), [StratifiedInterior.metal](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/StratifiedInterior.metal), [stratified_interior_config.json](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Config/Materials/Frontier/stratified_interior_config.json)
> - [ThermomechanicalPhase.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.h), [ThermomechanicalPhase.hpp](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.hpp), [ThermomechanicalPhase.metal](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.metal), [thermomechanical_phase_config.json](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Config/Materials/Frontier/thermomechanical_phase_config.json)
> - [InverseBrdfFitter.hpp](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/InverseBrdfFitter.hpp), [inverse_brdf_fitter_config.json](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Config/Materials/Frontier/inverse_brdf_fitter_config.json)
> - [FrontierMaterials2030Test.mm](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/tests/FrontierMaterials2030Test.mm)

---

## 1. Architectural Overview & Frontier 2030 Design Philosophy

Static PBR textures break down as soon as a camera inspects sub-millimeter fibers, a sword carves through a painted or rusted surface, freezing rain glazes cobblestones into black ice, or a forged blade heats past `750 K` and is quenched in water. Traditional engines paper over these phenomena with multi-gigabyte virtual texture detail pages, ad-hoc decal layers, material-instance scalar hacks, and disconnected gameplay/physics overrides.

OrraMetal replaces those disconnected workarounds with **five unified, physically coupled, shared C++20 ↔ Metal GPU subsystems** built on single-source headers (`*.h`) that compile identically on Apple Silicon 18-core ARM64 CPUs (`engine::core::allCoreTeam()` + ARM64 NEON) and 40-core Metal GPUs (`-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror`):

1. **`WeatheringField`** (`Engine/Materials/WeatheringField.{h,hpp,metal}`): Evolves all 5 physical strata of `SubstrateStack` continuously from a compact **64 B `LocationContext`** across **8 generic biomes** and **7 coupled physical weathering mechanisms** — zero game-specific ward, road, or district strings.
2. **`ProceduralMicrostructure`** (`Engine/Materials/Frontier/ProceduralMicrostructure.{h,hpp,metal}`): Compact **32 B `MicrostructureDesc`** encoding analytic sub-millimeter geometry across 5 physical microstructure classes with **exact Gaussian frequency bandlimiting**, **Beckmann/GGX slope-variance roughness transfer**, and **mid-range micro-facet glints** (`0.101 ms` for 65,536 GPU samples, zero moiré).
3. **`StratifiedInterior`** (`Engine/Materials/Frontier/StratifiedInterior.{h,hpp,metal}`): Exact **128 B (1 Apple Silicon cache line) `StratifiedMaterialProfile`** describing up to 4 core-to-surface volumetric strata for fractures, cuts, gouges, and peeling with **3D layered Washburn capillary moisture diffusion (`erfc` Boltzmann similarity)** (`0.061 ms` for 65,536 GPU samples).
4. **`ThermomechanicalPhase`** (`Engine/Materials/Frontier/ThermomechanicalPhase.{h,hpp,metal}`): Exact **16 B `ThermoPhaseState`** (8 live elements per 128 B cache line) evolving coupled **Planck spectral blackbody incandescence (`> 750 K`)**, **Wagner-Arrhenius thermal oxidation + Maxwell/Airy Belcour temper colors**, **Johnson-Cook yield softening & martensitic quench hardening**, **enthalpy-conserving `273.15 K` (`L_f = 334 kJ/kg`) black-ice phase change**, and **combustible pyrolysis charring** (`0.206 ms` for 65,536 GPU elements at `128 B/elem`).
5. **`InverseBrdfFitter`** (`Engine/Materials/Frontier/InverseBrdfFitter.hpp`): Deterministic **18-core Levenberg-Marquardt** optimizer (`1T == 18T` bitwise exact) that ingests measured **MERL** and **RGL-EPFL** Rusinkiewicz BRDF slices and fits them into a **64 B `FittedOrraMaterial`** record (`RMSE = 0.00002`, energy-audited via hemispherical integration).

### 1.1 End-to-End Subsystem Dataflow

```mermaid
flowchart LR
    subgraph Offline["Asset & Authoring Inputs"]
        MERL["MERL / RGL-EPFL Slices"] --> FIT["InverseBrdfFitter (18-Core LM, RMSE 0.00002)"]
        FIT --> FMAT["FittedOrraMaterial (64 B)"]
        CFG["Strict Mirrored *_config.json"] --> WCFG["WeatheringFieldConfig + Frontier Configs"]
    end

    subgraph RuntimeEnv["World, Weather & Combat Forcing"]
        LOC["LocationContext (64 B) + WeatheringEnvironment (96 B)"]
        FORC["ThermoEnvForcing (32 B): Heat, Rain, Quench, Conv"]
        CUT["Fracture / Scratch Depth + 3D Pos (32 B)"]
        FOOT["UV (mm) + Pixel Footprint (mm) + HalfVecTS (32 B)"]
    end

    subgraph CoreEval["Shared C++20 / Metal GPU Evaluators"]
        WTH["WeatheringField (weatheringEvolveBatchKernel)"]
        MIC["ProceduralMicrostructure (0.101 ms / 65K)"]
        STR["StratifiedInterior (0.061 ms / 65K)"]
        THM["ThermomechanicalPhase (0.206 ms / 65K)"]
    end

    subgraph Outputs["Coupled Multi-System Consumers"]
        SUB["SubstrateStack (128 B) -> GpuMaterialRecord (64 B)"]
        REN["Metal PBR / Glints / Thin-Film / Blackbody HDR"]
        PHY["Physics Friction (mu) & Destruction Yield / G_c"]
        FLD["Fluid / Gas Steam, Smoke & Exothermic Heat"]
        AUD["Acoustic Impedance Z (MRayl) & Impact Timbre"]
        VGI["VoxelIrradiance GI (Emissive & Bounce Albedo)"]
        BUS["EventBus (ThermoPhaseTransitionEvent, 32 B)"]
    end

    FMAT --> SUB
    LOC --> WTH
    WTH --> SUB
    FOOT --> MIC
    MIC --> REN
    CUT --> STR
    STR --> REN
    STR --> PHY
    STR --> AUD
    FORC --> THM
    THM --> REN
    THM --> PHY
    THM --> FLD
    THM --> VGI
    THM --> BUS
    SUB --> REN
    SUB --> VGI
```

### 1.2 Subsystem ABI, Memory & Performance Summary

| Subsystem | Core Descriptor / State Struct | Exact Size | Alignment / Packing | M5 Max Reference Cost (65,536 elems) | Determinism & Parity |
| :--- | :--- | :---: | :--- | :--- | :--- |
| **WeatheringField** | `LocationContext` / `WeatheringEnvironment` | `64 B` / `96 B` | 1× / 1.5× 64 B | Dynamic GPU `weatheringEvolveBatchKernel` | `1T == 18T` bitwise; CPU ↔ GPU exact |
| **ProceduralMicrostructure** | `MicrostructureDesc` / `MicrostructureEval` | `32 B` / `48 B` | 4 descs / 128 B line | **`0.101 ms`** GPU (65,536 samples) | `1T == 18T` bitwise; CPU ↔ GPU `< 1e-4` |
| **StratifiedInterior** | `StratifiedMaterialProfile` / `MaterialStratum` | `128 B` / `28 B` | **1 exact cache line** | **`0.061 ms`** GPU (65,536 samples) | `1T == 18T` bitwise; CPU ↔ GPU `< 2e-4` |
| **ThermomechanicalPhase** | `ThermoPhaseState` / `ThermoCoupledOutput` | **`16 B`** / `64 B` | **8 states / 128 B line** | **`0.206 ms`** GPU (`128 B/elem`) | `1T == 18T` bitwise; `dT < 0.05 K`, `dQ <= 1` |
| **InverseBrdfFitter** | `FittedOrraMaterial` / `PrecomputedBrdfSample` | `64 B` / `64 B` | 2 records / 128 B line | **`RMSE = 0.00002`** (18-core LM) | `1T == 18T` bitwise (`memcmp == 0`) |
| **Combined Frontier Budget** | 512 archetypes (`224 B`) + 65,536 live states (`16 B`) | **`1.11 MiB`** | **`16.2×` smaller than UE 5.9 (`18.0 MiB`)** | Total 3 GPU kernels = `0.368 ms` | `0` steady-state CPU heap allocations |

### 1.3 Class & ABI Structure Overview

```mermaid
classDiagram
    class WeatheringFieldEngine {
        -WeatheringFieldConfig cfg_
        -SubstratePhysicsParams phys_
        -id~MTLBuffer~ contextBuf_
        -id~MTLBuffer~ inStackBuf_
        -id~MTLBuffer~ outStackBuf_
        -id~MTLBuffer~ outRecordBuf_
        +evaluateBatchCpu(contexts, inStacks, env, outRecords, outStacks, maxThreads)
        +summarizeRecordsNeon(records) WeatheringBatchSummary
        +initializeGpu(dev, lib, maxSurfaces, errOut) bool
        +ensureGpuSurfaceCapacity(requiredSurfaces) bool
        +evaluateBatchGpu(queue, contexts, inStacks, env, outRecords, outStacks) double
    }
    class LocationContext {
        +SubVec3 worldPosM
        +float elapsedExposureHours
        +SubVec3 surfaceNormal
        +float skyAccessibility01
        +float sunExposure01
        +float ambientOcclusion01
        +float drainageFlow01
        +float trafficWear01
        +float thermalHistoryK
        +float impactScratch01
        +uint32_t biomeTag
        +uint32_t basePresetId
    }
    class MicrostructureDesc {
        +uint32_t kindAndFlags
        +float primaryPitchMm
        +float secondaryPitchMm
        +float reliefDepthMm
        +float orientationRad
        +uint32_t packedOptical0
        +uint32_t packedOptical1
        +uint32_t packedLodBounds
    }
    class StratifiedMaterialProfile {
        +uint32_t profileId
        +uint32_t stratumCount
        +float boundaryNoiseAmpMm
        +float boundaryNoiseFreqInvMm
        +MaterialStratum strata[4]
    }
    class ThermoPhaseState {
        +uint16_t temperatureQ
        +uint16_t wetnessQ
        +uint16_t frostMmQ
        +uint16_t charQ
        +uint16_t oxideNmQ
        +uint16_t tempSubStressLoQ
        +uint16_t stressHiHardQ
        +uint16_t hardHiOilQ
    }
    class InverseBrdfFitter {
        -InverseBrdfFitterConfig cfg_
        -vector~ChunkAccum~ chunks_
        +fitPrecomputed(samples, requestedThreads) InverseFitResult
        +fitMeasurements(measurements, requestedThreads) InverseFitResult
    }
    class FittedOrraMaterial {
        +float baseColor[3]
        +float f0[3]
        +float roughnessX
        +float roughnessY
        +float metallic
        +float clearcoat
        +float clearcoatRoughness
        +float thinFilmNm
        +float sheen
        +float sheenRoughness
        +float rmse
        +float maxHemisphericalAlbedo
    }
    WeatheringFieldEngine --> LocationContext : consumes batch
    InverseBrdfFitter --> FittedOrraMaterial : produces 64B fit
```

---

## 2. Architecture Decision Trees

### 2.1 Weathering Mechanism & Biome Selection Tree

Use this decision tree to verify which environmental channels and `LocationContext` inputs drive each of the 7 mechanisms in `evolveWeatheringStack()` ([WeatheringField.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/WeatheringField.h#L214-L373)):

```mermaid
flowchart TD
    START["Evaluate Surface Point (LocationContext + WeatheringEnvironment)"] --> BIO["Select BiomeTag (0..7)"]
    BIO --> B1["Biome Multipliers: biomeMoist, biomeUv, effSalinity"]
    B1 --> FIRE{"thermalHistoryK > min(charOnsetTempK, baseDesc.flammabilityCharTempK)?"}
    FIRE -->|Yes| M1["Mechanism 1: Thermal Char + Soot (organicGain 1.0 vs 0.55) + heatDryOut > 345 K"]
    FIRE -->|No| M2["Mechanism 2: Traffic Wear Polish + Impact Scratch Carve"]
    M1 --> M2
    M2 --> UV{"sunExposure01 > 0 and elapsedExposureHours > 0?"}
    UV -->|Yes| M3["Mechanism 3: Exponential UV Bleaching (tau = uvBleachTauHours)"]
    UV -->|No| RAIN
    M3 --> RAIN{"LiquidFilmSlab != kLiquidOilSlick?"}
    RAIN -->|Yes| M4["Mechanism 4: Rain Runoff Streaks (trigHashField) -> Rainwater or Brine (salinity > 4 g/kg)"]
    RAIN -->|No| OX
    M4 --> OX{"baseDesc.reactivityOxidation > 0.01 and oxide.kind != kOxidePaintCoat?"}
    OX -->|Yes| M5["Mechanism 5: Wet-Metal Rust (salinity boost up to 2.4x Maritime)"]
    OX -->|No| DEP
    M5 --> DEP["Mechanism 6: Deposit Competition Priority"]
    DEP --> D1{"sootThickMm > 0.08 and >= snowThickMm?"}
    D1 -->|Yes| DSOOT["Deposit = kDepositSootChar"]
    D1 -->|No| D2{"snowThickMm > 0.25 (T < 275.5 K, upward, sky > 0)?"}
    D2 -->|Yes| DSNOW["Deposit = kDepositSnow"]
    D2 -->|No| D3{"mossCov > 0.04 and mossThickMm > 0.15 and kind != kDepositMud?"}
    D3 -->|Yes| DMOSS["Deposit = kDepositMossLichen (shaded, damp, crevice/upward)"]
    D3 -->|No| DSCRUB["Traffic Scrubs Existing Loose Deposit by scrubKeep"]
    DSOOT --> FROST
    DSNOW --> FROST
    DMOSS --> FROST
    DSCRUB --> FROST
    FROST{"ambientTempK < 273.15 K and heatDryOut < 0.05?"}
    FROST -->|Yes| M7["Mechanism 7: Auto-Rime Frost Crust + Salinity Floor"]
    FROST -->|No| OUT["evaluateSubstrateToGpuRecord() -> 64 B GpuMaterialRecord"]
    M7 --> OUT
```

### 2.2 Frontier 2030 Subsystem Selection Tree

Use this decision tree to decide which Frontier module (or combination) owns a visual, mechanical, or physical material requirement:

```mermaid
flowchart TD
    Q0["Material Requirement Identified"] --> Q1{"Authoring from Measured Gonioreflectometer Data (MERL / RGL-EPFL)?"}
    Q1 -->|Yes| USE_FIT["Use InverseBrdfFitter (18-Core LM) -> 64 B FittedOrraMaterial"]
    Q1 -->|No| Q2{"Needs Sub-Millimeter Fiber, Wood, Metal, Stone, or Skin Detail Without Moire?"}
    Q2 -->|Yes| USE_MIC["Use ProceduralMicrostructure (32 B MicrostructureDesc, 0.101 ms / 65K)"]
    Q2 -->|No| Q3{"Surface Will Be Fractured, Cut, Gouged, or Scratched Exposing Interior Layers?"}
    Q3 -->|Yes| USE_STR["Use StratifiedInterior (128 B StratifiedMaterialProfile, 0.061 ms / 65K)"]
    Q3 -->|No| Q4{"Needs Real-Time Differential Phase Physics (Fire, Quench, Temper Colors, Black-Ice Freeze, Pyrolysis)?"}
    Q4 -->|Yes| USE_THM["Use ThermomechanicalPhase (16 B ThermoPhaseState, 0.206 ms / 65K)"]
    Q4 -->|No| Q5{"Needs Spatial/Time Environmental Aging (Moss, Rust, UV Bleach, Rain Streaks, Traffic Wear)?"}
    Q5 -->|Yes| USE_WTH["Use WeatheringField (64 B LocationContext -> SubstrateStack)"]
    Q5 -->|No| USE_SUB["Use Base SubstrateMaterial 5-Slab Preset (SubstrateMaterial.hpp)"]
```

> [!TIP]
> **Composability Rule:** The five systems are orthogonal by design. A rusted forged steel sword blade on a rainy freezing battlefield can simultaneously own: (1) a `SubstrateStack` base preset evolved by `WeatheringField`, (2) a `32 B` `MicroForgedMetal` (`MetalDamascus`) `MicrostructureDesc` for close-up folded laminations, (3) a `128 B` `makeRustedSteelStratifiedProfile()` for gouges exposing bright steel (`F0 = 0.58`), and (4) a `16 B` `ThermoPhaseState` tracking forge heating (`> 750 K` Planck glow), Airy oxide temper colors, and water quenching into brittle martensite.

---

## 3. `WeatheringField`: Location-, Exposure- & Time-Aware Spatial Weathering

### 3.1 Exact Shared CPU ↔ Metal ABI Layouts

#### `LocationContext` (`sizeof == 64` bytes, exact)
Defined in [WeatheringField.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/WeatheringField.h#L52-L66). Completely engine-generic: zero game-specific region names or ward identifiers.

```text
Offset (B)  0       4       8       12      16      20      24      28      32
            +-------+-------+-------+-------+-------+-------+-------+-------+
0x00 (00)   |     worldPosM.x/y/z (12 B)    |elapsed|  surfaceNormal.x/y/z  |
            |      (meters, Z-up)           |Hours  |   (unit, Z-up, 12 B)  |
            +-------+-------+-------+-------+-------+-------+-------+-------+
            32      36      40      44      48      52      56      60      64
            +-------+-------+-------+-------+-------+-------+-------+-------+
0x20 (32)   |skyAcc |sunExp | ao01  |drain01|traff01|thermK |scrat01|biome  |  <-- Wait: check exact offsets below!
```

Let's verify exact byte offsets of `LocationContext` field-by-field (`SubVec3` = 3×`float` = 12 B, 4 B aligned in both C++20 and Metal):

```text
Byte Offset | Field Name             | Type      | Size | Physical Units & Valid Range
------------+------------------------+-----------+------+-----------------------------------------------
0x00 (00)   | worldPosM              | SubVec3   | 12 B | World-space position in meters (Z-up)
0x0C (12)   | elapsedExposureHours   | float     |  4 B | Cumulative environmental exposure duration (h)
0x10 (16)   | surfaceNormal          | SubVec3   | 12 B | Unit surface normal (Z-up; normal.z = upness)
0x1C (28)   | skyAccessibility01     | float     |  4 B | [0..1]: 0 = sheltered under roof, 1 = open sky
0x20 (32)   | sunExposure01          | float     |  4 B | [0..1]: 0 = deep shade, 1 = direct solar flux
0x24 (36)   | ambientOcclusion01     | float     |  4 B | [0..1]: 0 = deep cavity/crevice, 1 = open convex
0x28 (40)   | drainageFlow01         | float     |  4 B | [0..1]: 0 = dry ridge, 1 = runoff channel
0x2C (44)   | trafficWear01          | float     |  4 B | [0..1]: 0 = untouched, 1 = heavy tread/handle wear
0x30 (48)   | thermalHistoryK        | float     |  4 B | Peak/recent thermal exposure in Kelvin (K)
0x34 (52)   | impactScratch01        | float     |  4 B | [0..1]: 0 = intact patina/paint, 1 = deep gouge
0x38 (56)   | biomeTag               | uint32_t  |  4 B | BiomeTag enum (0..7)
0x3C (60)   | basePresetId           | uint32_t  |  4 B | SubstratePresetId (0..15) if inStacks omitted
------------+------------------------+-----------+------+-----------------------------------------------
TOTAL       | LocationContext        | struct    | 64 B | static_assert(sizeof(LocationContext) == 64)
```

#### `WeatheringEnvironment` (`sizeof == 96` bytes) & `WeatheringBatchUniforms` (`sizeof == 192` bytes)

```text
WeatheringBatchUniforms (192 B, Metal [[buffer(0)]]):
+0x00 (  0): uint32_t count                  (4 B) — active surface elements in grid
+0x04 (  4): uint32_t useInputStacks         (4 B) — 0 = makePresetStack(ctx.basePresetId), 1 = inStacks[gid]
+0x08 (  8): uint32_t writeEvolvedStacks     (4 B) — 1 = write evolved SubstrateStack to outEvolvedStacks[gid]
+0x0C ( 12): uint32_t reserved               (4 B) — zero padding
+0x10 ( 16): WeatheringEnvironment env      (96 B) — 24 floats (7 env defaults + 16 rates + 1 reserved)
+0x70 (112): SubstratePhysicsParams phys    (80 B) — 20 floats forwarded to evaluateSubstrateToGpuRecord()
-----------------------------------------------------------------------------------------------------------
Total = 192 B (exact multiple of 64 B; static_assert verified in WeatheringField.h:135)
```

### 3.2 The 8 Generic Biomes & Environmental Modulators

Defined in [WeatheringField.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/WeatheringField.h#L38-L47) and [lines 157–206](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/WeatheringField.h#L157-L206):

| `BiomeTag` Enumerator | Value | `biomeMoistureMultiplier()` | `biomeUvMultiplier()` | `biomeSalinity(tag, base)` | Physical Weathering Signature |
| :--- | :---: | :---: | :---: | :--- | :--- |
| `kBiomeTemperate` | `0u` | `1.00` | `1.00` | `baseSalinityGkg` | Balanced rainfall, moderate moss, standard oxidation |
| `kBiomeMaritime` | `1u` | `1.25` | `1.00` | `max(base, 18.0 g/kg)` | Sea-spray brine film (`kLiquidBrine`), `2.4×` accelerated ferrous rust |
| `kBiomeAlpine` | `2u` | `0.65` | `1.35` | `baseSalinityGkg` | High-altitude UV bleaching, snow/rime dominated at low `ambientTempK` |
| `kBiomeArid` | `3u` | `0.12` | `1.50` | `baseSalinityGkg` | Extreme UV chalking, near-zero moss, suppressed rain film |
| `kBiomeIndustrial` | `4u` | `1.00` | `1.00` | `max(base, 4.5 g/kg)` | Corrosive acidic/saline aerosols (`> 4.0 g/kg` triggers brine film & faster rust) |
| `kBiomeSubterranean` | `5u` | `1.10` | `0.02` | `baseSalinityGkg` | Near-zero UV bleaching, high damp retention & crevice moss |
| `kBiomeTropical` | `6u` | `1.35` | `1.25` | `baseSalinityGkg` | Maximum biological moisture + strong solar UV contrast |
| `kBiomeBoreal` | `7u` | `0.90` | `0.70` | `baseSalinityGkg` | Low UV bleaching, cold-climate rime and prolonged snowpack |

### 3.3 Spatial Noise Fields & The 7 Coupled Weathering Mechanisms

All spatial variation uses deterministic trigonometric fields guaranteed identical between ARM64 CPU and Metal GPU (`weather_detail::trigHashField`, [WeatheringField.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/WeatheringField.h#L140-L155)):

$$\text{trigHashField}(x, y, z) = \operatorname{sat}\!\Big(0.5 + 0.24\sin(1.73x + 2.41y + 0.67z) + 0.16\cos(3.17x - 1.93y + 1.13z) + 0.10\sin(5.23(x - y) + 0.41z)\Big)$$

For vertical walls (`verticality = 1 - sat(|normal.z|)`), `runoffStreakField()` stretches the field vertically along $Z$ while tightening lateral $XY$ frequency:

$$z_{\text{scale}} = \operatorname{mix}(1.0, 0.18, \text{verticality}), \qquad xy_{\text{scale}} = \operatorname{mix}(0.65, 2.20, \text{verticality})$$

Inside `evolveWeatheringStack(ctx, inputStack, env)`, the 7 coupled mechanisms execute in deterministic physical order (preserving monotonicity via `sMax` against pre-authored stack state):

1. **Thermal Char & Soot Gradients (`lines 241–250`):**
   - `charStart = min(env.charOnsetTempK, baseDesc.flammabilityCharTempK)`, `charEnd = max(charStart + 60 K, env.charFullTempK)`.
   - `rawChar = smoothstep(charStart, charEnd, ctx.thermalHistoryK)`.
   - Organic & Textile categories (`kSubCategoryOrganic`, `kSubCategoryTextile`) receive `organicGain = 1.0`; Stone/Metal/other substrates receive `organicGain = 0.55` (surface soot darkening rather than deep structural char).
   - `st.frost.thermalChar01 = max(st.frost.thermalChar01, sat(rawChar * organicGain))`.
   - `heatDryOut = smoothstep(345 K, 430 K, ctx.thermalHistoryK)` suppresses wetness, moss, snow, and rime on hot surfaces.
2. **Mechanical Traffic Wear Polish & Impact Scratches (`lines 252–255`):**
   - `st.base.wear01 = sat(max(st.base.wear01, traffic * (env.wearPolishRoughnessReduction / 0.45)))`.
   - `st.base.scratch01 = sat(max(st.base.scratch01, sat(ctx.impactScratch01 * env.scratchPatinaCarveGain)))`.
   - Downstream `evaluateSubstrateToGpuRecord()` uses `scratch01` to carve cleanly through `OxideOrPatinaSlab` (paint/rust/verdigris) down to bare `BaseSubstrateSlab`.
3. **UV Sun-Bleaching (`lines 257–262`):**
   - Exponential saturation with exposure hours: $\text{uvTime} = 1 - \exp(-t_{\text{hours}} / \max(\tau_{\text{uv}}, 1))$.
   - $\text{uvBleach} = \operatorname{clamp}(\text{sun} \cdot (0.30 + 0.70\cdot\text{sky}) \cdot \text{biomeUv} \cdot \text{uvTime} \cdot \text{uvMaxBleach01} \cdot (1 - 0.5\cdot\text{char01}), 0, \text{uvMaxBleach01})$.
4. **Rain-Runoff Streaks & Washburn Moisture Flux → `LiquidFilmSlab` (`lines 264–296`):**
   - `rainNorm = sat(rainIntensityMmHr / 8.0) * min(1.0, biomeMoist)`.
   - `directRain = rainNorm * sky * (0.35 + 0.65 * upness)`.
   - `streakGain = 1.0 + runoffStreakContrast * (streak - 0.5) * 2.0`.
   - `runoffFlux = drainage * streakGain * (0.30 + 0.70 * rainNorm + 0.25 * relativeHumidity01)`.
   - `dampRetention = relativeHumidity01 * biomeMoist * (0.25 + 0.75 * crevice01) * (1.0 - 0.55 * sun)` where `crevice01 = 1 - ambientOcclusion01`.
   - `localMoisture01 = sat(max(directRain + runoffFlux, dampRetention * 0.65)) * (1 - heatDryOut)`.
   - If `st.liquid.kind != kLiquidOilSlick` (authored oil slicks are strictly preserved!):
     - `runoffFilmMm = (directRain * 0.55 + runoffFlux * 0.85) * runoffFilmGainMm * (1 - heatDryOut)`.
     - When `runoffFilmMm > 0.005 mm`, selects `kLiquidBrine` if `effSalinity > 4.0 g/kg` else `kLiquidRainwater`, sets `ior = 1.333`, `coverage01 = max(cov, 1 - exp(-runoffFilmMm / 0.14))`, and `contactSeconds = max(contactSeconds, stormDurationSec * sat(directRain + runoffFlux))` (feeding downstream Washburn capillary imbibition!).
     - When `heatDryOut > 0.5` and film is negligible, evaporates film by `(1 - heatDryOut)`.
     - Fresh dry gouges (`scratch > 0.5 && rainIntensityMmHr < 0.05`) disrupt continuous film along the groove by `(1 - scratch)`.
5. **Wet-Metal Oxidation / Rust (`lines 298–318`):**
   - Active only when `baseDesc.reactivityOxidation > 0.01`, `hours > 0`, and `st.oxide.kind != kOxidePaintCoat` (intact paint shields bare metal until scratched; inert Gold has `reactivityOxidation == 0`).
   - `oxTime = 1 - exp(-hours / max(oxidationTauHours, 1))`.
   - `salFactor = 1 + (maritimeSalinityBoost - 1) * sat(effSalinity / 18.0)`.
   - `oxDrive = sat((0.05 * rh + 0.95 * localMoisture01 + 0.35 * sky * rainNorm) * salFactor * reactivityOxidation * oxTime * (0.80 + 0.35 * crevice01))`.
   - `oxCov = sat(oxDrive * (0.78 + 0.32 * patchNoise) * (1 - 0.35 * traffic))`, `oxUm = oxDrive * oxidationMaxThicknessUm`.
   - If `oxCov > 0.01 && oxUm > 0.25 µm`, writes `kOxideRust` (`roughness = 0.85`, `f0 = 0.045`, linear albedo `(0.27, 0.095, 0.038)`).
6. **Deposit Competition (`lines 320–359`):**
   - `scrubKeep = sat(1 - traffic * wearDepositScrubStrength)`.
   - **Priority 1 — Thermal Soot (`kDepositSootChar`):** `sootThickMm = rawChar * sootMaxThicknessMm * (0.70 + 0.30 * patchNoise)`. Wins when `sootThickMm > 0.08 mm && sootThickMm >= snowThickMm`.
   - **Priority 2 — Snowfall (`kDepositSnow`):** `snowCold = smoothstep(275.5, 272.5, ambientTempK) * (1 - heatDryOut)`; `snowThickMm = max(0, snowfallRateMmHr * (stormDurationSec / 3600) * sky * upness * snowCold * scrubKeep)`. Wins when `snowThickMm > 0.25 mm` (`coverage01 = 1 - exp(-snowThickMm / 2.5)`).
   - **Priority 3 — Shaded Damp Moss & Lichen (`kDepositMossLichen`):** `shadeFactor = sat(1 - sun * mossSunInhibition)`, `geomNiche = sat(0.55 * upness + 0.65 * crevice01)`, `tempSuit = smoothstep(272, 279, ambientTempK) * (1 - heatDryOut)`. Wins when `mossCov > 0.04 && mossThickMm > 0.15 mm && st.deposit.kind != kDepositMud`.
   - **Fallback Scrub:** Otherwise, any existing deposit (`st.deposit.kind != kDepositNone`) has both `coverage01` and `thicknessMm` multiplied by `scrubKeep`.
7. **Surface Temperature & Auto-Rime Coupling (`lines 361–370`):**
   - Sets `st.frost.surfaceTempK = max(env.ambientTempK, ctx.thermalHistoryK)` and `st.frost.salinityGkg = max(st.frost.salinityGkg, effSalinity)`.
   - Below freezing (`env.ambientTempK < 273.15 K && heatDryOut < 0.05`), synthesizes rime cover `rimeAuto = sat(smoothstep(273.5, 267.0, ambientTempK) * rh * (0.4 + 0.6 * sky) * scrubKeep)` into `st.frost.rimeCover01`.

### 3.4 `WeatheringFieldEngine` CPU/NEON + Metal GPU Execution & Dynamic Growth

Defined in [WeatheringField.hpp](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/WeatheringField.hpp#L121-L389) and [WeatheringField.metal](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/WeatheringField.metal#L21-L41):

- **18-Core CPU Path (`evaluateBatchCpu`):** Processes `n = min(contexts.size(), outRecords.size())`. When `n >= cfg_.cpuParallelMinBatch` (`256`) and `maxThreads != 1u`, dispatches via `engine::core::allCoreTeam().parallelForRangesDynamic(n, cfg_.cpuParallelChunkSize, ...)` with **0 steady-state heap allocations** and bitwise `1T == 18T` determinism. If `inStacks` is empty (`size < n`), synthesizes base stacks directly via `makePresetStack(contexts[i].basePresetId)`.
- **ARM64 NEON Diagnostics (`summarizeRecordsNeon`):** Vectorizes 4× `GpuMaterialRecord` per iteration using `vmlaq_f32` and `vaddvq_f32` (`__ARM_NEON && __aarch64__`) to compute `WeatheringBatchSummary` (`surfaceCount`, `wetSurfaceCount`, `frostedSurfaceCount`, `charredSurfaceCount`, `meanRoughness`, `meanFriction`, `meanWetness`) with zero heap allocations.
- **40-Core Metal Compute Kernel (`weatheringEvolveBatchKernel`):**

| Metal Slot | Qualifier & Type | Buffer / Parameter | Size & Notes |
| :---: | :--- | :--- | :--- |
| `[[buffer(0)]]` | `constant WeatheringBatchUniforms& u` | Inline `setBytes` | `192 B` (`count`, flags, `env`, `phys`) |
| `[[buffer(1)]]` | `device const LocationContext* contexts` | `contextBuf_` (`MTLResourceStorageModeShared`) | `gpuMaxSurfaces_ * 64 B` |
| `[[buffer(2)]]` | `device const SubstrateStack* inStacks` | `inStackBuf_` (`MTLResourceStorageModeShared`) | `gpuMaxSurfaces_ * 128 B` |
| `[[buffer(3)]]` | `device GpuMaterialRecord* outRecords` | `outRecordBuf_` (`MTLResourceStorageModeShared`) | `gpuMaxSurfaces_ * 64 B` |
| `[[buffer(4)]]` | `device SubstrateStack* outEvolvedStacks` | `outStackBuf_` (`MTLResourceStorageModeShared`) | `gpuMaxSurfaces_ * 128 B` |

- **Dynamic GPU Surface Capacity Growth:** In `initializeGpu()`, `seedSurfaces` resolves from `maxSurfaces > 0 ? maxSurfaces : (cfg_.maxGpuSurfaces > 0 ? cfg_.maxGpuSurfaces : 256u)`, clamped to `>= 64u`. During `evaluateBatchGpu()`, if `contexts.size() > gpuMaxSurfaces_` and `(cfg_.allowUnboundedGpuGrowth || cfg_.maxGpuSurfaces == 0u)`, `ensureGpuSurfaceCapacity()` grows all 4 shared `MTLBuffer`s by `max(requiredSurfaces, gpuMaxSurfaces_ * 2u)` (`384 B/surface` aggregate across all 4 buffers). Passing `copyInputs = false` / `copyOutputs = false` enables zero-copy resident GPU-to-GPU chaining directly via `gpuRecordBuffer()`. Returns pure GPU execution time `(cmd.GPUEndTime - cmd.GPUStartTime) * 1e6` in microseconds.

### 3.5 Strict JSON Schema: `weathering_field_config.json`

Loaded via `WeatheringFieldConfig::loadDefaultConfig(registry)` from `Engine/Config/Materials/weathering_field_config.json` ([lines 1–36](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Config/Materials/weathering_field_config.json#L1-L36)). Cross-field invariant enforced strictly in `fromConfig()`: `rates.char_full_temp_k > rates.char_onset_temp_k`.

| JSON Key | Type | Default | Valid Range | C++ Target Field |
| :--- | :---: | :---: | :---: | :--- |
| `schema_version` | `uint` | `1` | `1` (exact) | Strict schema guard |
| `enabled_by_default` | `bool` | `true` | `true \| false` | `cfg.enabledByDefault` |
| `gpu_threadgroup_size` | `uint` | `256` | `[32, 1024]` | `cfg.gpuThreadgroupSize` |
| `cpu_parallel_min_batch` | `uint` | `256` | `[1, 16777216]` | `cfg.cpuParallelMinBatch` |
| `cpu_parallel_chunk_size` | `uint` | `64` | `[1, 65536]` | `cfg.cpuParallelChunkSize` |
| `max_gpu_surfaces` | `uint` | `65536` | `[0, 16777216]` (`0` = demand grow) | `cfg.maxGpuSurfaces` |
| `allow_unbounded_gpu_growth` | `bool` | `true` | `true \| false` | `cfg.allowUnboundedGpuGrowth` |
| `environment_defaults.rain_intensity_mm_hr` | `float` | `4.5` | `[0.0, 2000.0]` | `defaults.rainIntensityMmHr` |
| `environment_defaults.ambient_temp_k` | `float` | `286.15` | `[50.0, 3000.0]` | `defaults.ambientTempK` |
| `environment_defaults.relative_humidity_01` | `float` | `0.72` | `[0.0, 1.0]` | `defaults.relativeHumidity01` |
| `environment_defaults.salinity_g_kg` | `float` | `0.5` | `[0.0, 42.0]` | `defaults.salinityGkg` |
| `environment_defaults.snowfall_rate_mm_hr` | `float` | `0.0` | `[0.0, 2000.0]` | `defaults.snowfallRateMmHr` |
| `environment_defaults.wind_speed_mps` | `float` | `4.0` | `[0.0, 300.0]` | `defaults.windSpeedMps` *(parsed; see §10)* |
| `environment_defaults.storm_duration_s` | `float` | `1800.0` | `[0.0, 315360000.0]` | `defaults.stormDurationSec` |
| `rates.runoff_film_gain_mm` | `float` | `0.85` | `[0.0, 100.0]` | `defaults.runoffFilmGainMm` |
| `rates.runoff_streak_contrast` | `float` | `0.35` | `[0.0, 1.0]` | `defaults.runoffStreakContrast` |
| `rates.moss_growth_tau_hours` | `float` | `180.0` | `[1.0, 1000000.0]` | `defaults.mossGrowthTauHours` |
| `rates.moss_max_thickness_mm` | `float` | `6.5` | `[0.1, 500.0]` | `defaults.mossMaxThicknessMm` |
| `rates.moss_sun_inhibition` | `float` | `0.88` | `[0.0, 1.0]` | `defaults.mossSunInhibition` |
| `rates.uv_bleach_tau_hours` | `float` | `1200.0` | `[1.0, 10000000.0]` | `defaults.uvBleachTauHours` |
| `rates.uv_max_bleach_01` | `float` | `0.65` | `[0.0, 1.0]` | `defaults.uvMaxBleach01` |
| `rates.oxidation_tau_hours` | `float` | `240.0` | `[1.0, 1000000.0]` | `defaults.oxidationTauHours` |
| `rates.oxidation_max_thickness_um` | `float` | `140.0` | `[1.0, 50000.0]` | `defaults.oxidationMaxThicknessUm` |
| `rates.maritime_salinity_boost` | `float` | `2.4` | `[1.0, 100.0]` | `defaults.maritimeSalinityBoost` |
| `rates.wear_polish_roughness_reduction` | `float` | `0.45` | `[0.0, 1.0]` | `defaults.wearPolishRoughnessReduction` |
| `rates.wear_deposit_scrub_strength` | `float` | `0.92` | `[0.0, 1.0]` | `defaults.wearDepositScrubStrength` |
| `rates.char_onset_temp_k` | `float` | `510.0` | `[300.0, 4000.0]` | `defaults.charOnsetTempK` |
| `rates.char_full_temp_k` | `float` | `760.0` | `[350.0, 5000.0]` (`> onset`) | `defaults.charFullTempK` |
| `rates.soot_max_thickness_mm` | `float` | `3.0` | `[0.0, 500.0]` | `defaults.sootMaxThicknessMm` |
| `rates.scratch_patina_carve_gain` | `float` | `1.0` | `[0.0, 16.0]` | `defaults.scratchPatinaCarveGain` |

---

## 4. `ProceduralMicrostructure`: Multi-Scale Analytic Zero-Moiré Micro-Geometry (`0.101 ms`)

`ProceduralMicrostructure` replaces gigabytes of tiled micro-normal and micro-albedo virtual texture detail maps with a **32-byte analytic procedural descriptor** evaluated directly in world/UV millimeter coordinates. Because the micro-surface slopes are known analytically, every spatial frequency is **Gaussian-bandlimited to the exact pixel footprint** (`pMm`) and all unresolved slope energy is transferred directly into anisotropic GGX roughness $(\alpha_x, \alpha_y)$ — guaranteeing **zero moiré shimmer** from macro close-ups (`< 0.30 mm/px`) through mid-range glint regimes (`0.30..20.0 mm/px`) to distant Central Limit Theorem (CLT) bulk BRDF convergence (`> 20.0 mm/px`).

### 4.1 Exact Shared CPU ↔ Metal ABI Layouts

#### `MicrostructureDesc` (`sizeof == 32` bytes; 4 descriptors per 128 B cache line)
Defined in [ProceduralMicrostructure.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ProceduralMicrostructure.h#L79-L91):

```text
Offset (B)  0       4       8       12      16      20      24      28      32
            +-------+-------+-------+-------+-------+-------+-------+-------+
0x00 (00)   | kind  |primPit|secPit |relief |orient |packed |packed |packed |
            |&Flags |chMm   |chMm   |DepthMm|Rad    |Opt0   |Opt1   |LodBnd |
            +-------+-------+-------+-------+-------+-------+-------+-------+
```

| Byte Offset | Field | Bit / Byte Encoding | Meaning & Units |
| :---: | :--- | :--- | :--- |
| `0x00` (4 B) | `kindAndFlags` | `[0..3]` `kind`, `[4..7]` `subPattern`, `[8..31]` `seed24` | `MicrostructureKind` (0..4), sub-pattern, 24-bit deterministic seed |
| `0x04` (4 B) | `primaryPitchMm` | `float` (`>= 0.015 mm`) | Warp / growth ring / fold-brush / crystal grain / dermal pore pitch |
| `0x08` (4 B) | `secondaryPitchMm` | `float` (`>= 0.015 mm`) | Weft / pore vessel / hammer dimple / ashlar mortar / Langer line pitch |
| `0x0C` (4 B) | `reliefDepthMm` | `float` (`>= 0.0 mm`) | Physical peak-to-trough micro-height amplitude in mm |
| `0x10` (4 B) | `orientationRad` | `float` (radians) | Primary tangent-frame rotation angle (`lu, lv` local frame) |
| `0x14` (4 B) | `packedOptical0` | `u8x4`: `[0]` twist/aspect, `[1]` contrast, `[2]` featureDensity, `[3]` baseRoughness | All normalized `[0..1]`; `baseRough` clamped `[0.02..0.98]` |
| `0x18` (4 B) | `packedOptical1` | `u8x4`: `[0..2]` secondaryTintRGB, `[3]` sheenOrGlintGain | Secondary dye/earlywood/etch tint + sheen/glint strength |
| `0x1C` (4 B) | `packedLodBounds` | `u16x2`: low = `closeThresholdUm` (`300` = `0.30 mm`), high = `farThresholdTenthsMm` (`200` = `20.0 mm`) | Per-descriptor LOD regime thresholds (`0` falls back to `0.30 / 20.0 mm`) |

#### `MicrostructureSampleInput` (`32 B`), `MicrostructureEval` (`48 B`), & `MicrostructureBatchParams` (`32 B`)

```text
MicrostructureSampleInput (32 B, [[buffer(1)]]):
+0x00: FmVec4 uvFootprintDesc   — x = uMm, y = vMm, z = pixelFootprintMm, w = float(descIndex)
+0x10: FmVec4 halfVecTS         — xyz = tangent-space unit half vector H, w = NdotV [0..1]

MicrostructureEval (48 B, [[buffer(2)]]):
+0x00: FmVec4 normalAndHeight      — xyz = resolved tangent-space micro-normal, w = resolved heightMm
+0x10: FmVec4 albedoTintAndSheen   — rgb = filtered safe linear albedo multiplier [0..1], w = sheenOrVellus [0..1]
+0x20: FmVec4 roughGlintLodEnergy  — x = alphaX, y = alphaY, z = glintDensity [0..1], w = energyConservationScale [0.5..1]

MicrostructureBatchParams (32 B, [[buffer(3)]]):
+0x00: uint32_t sampleCount | +0x04: uint32_t descCount | +0x08: float globalLodScale
+0x0C: float glintGainScale | +0x10: float slopeVarianceCap | +0x14..+0x1C: float pad0..pad2
```

### 4.2 The 5 Microstructure Classes, Sub-Patterns & 6 Canonical Builders

> [!NOTE]
> Verify enum coverage directly against [ProceduralMicrostructure.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ProceduralMicrostructure.h#L52-L76): OrraMetal implements **5** `MicrostructureKind` values (`MicroWovenTextile`, `MicroWoodGrain`, `MicroForgedMetal`, `MicroCrystallineStone`, `MicroOrganicDermal`). Leather / hide grain is represented via `MicroOrganicDermal` (cellular Voronoi pores + directional Langer furrows + sheen) rather than a separate enum tag.

| `MicrostructureKind` | Sub-Patterns (`enum`) | Micro-Geometry Model | Primary Slope Variance Axis | Sheen / Glint Behavior |
| :--- | :--- | :--- | :--- | :--- |
| `MicroWovenTextile` (`0u`) | `TextilePlainWeave` (`0u`, 1/1, 50% warp), `TextileTwillWeave` (`1u`, 2/1 diagonal, 66.7% warp), `TextileSatinBrocade` (`2u`, 4/1 float, 80% warp) | Cosine yarn arch `0.5*(1-cos(2πf))`, crimp modulation, twist oscillation, inter-yarn gap AO (`1 - 0.24*contrast`) | Asymmetric U/V from `warpAreaFrac` + `0.04*twist²` | High grazing sheen `featureDensity*(0.45+0.55*sheen)` + silk glints |
| `MicroWoodGrain` (`1u`) | `0u` (single model) | Value-noise warped growth rings (outer ~30% sharp latewood step) + elongated pore vessels along V | Strong U anisotropy (`(0.28+0.30*density)*su²`), smooth V (`0.04*sv²`) | Zero sheen; subtle satin pore glint (`0.35 * sheenOrGlint`) |
| `MicroForgedMetal` (`2u`) | `MetalDamascus` (`0u`, noise-warped acid-etched folds + V scratches), `MetalHammered` (`1u`, isotropic Voronoi bowls at `pitchY`), `MetalBrushed` (`2u`, U grooves + V jitter) | Damascus dual-pitch sine folds; Hammered `d1²` Voronoi planishing dimples; Brushed `sin(2π*lu/pitchX + jitter)` | Brushed: `0.50*fGain²*su²` across U vs `0.015*sv²` along V (extreme anisotropy!) | High metallic glint capability (`0.55..1.0 * sheenOrGlint`) |
| `MicroCrystallineStone` (`3u`) | `StoneQuartzGranite` (`0u`, Voronoi cleavage facets at `pitchX`), `StoneAshlarMortar` (`1u`, facets + recessed mortar grid at `pitchY`) | Uniform `[-S, S]` per-cell crystal tilt (`S = (0.35+0.95*aspect)*relief/pitchX`) + recessed mortar grooves | Isotropic `varFacet = S² / 3` using `unresFracX` (true crystal wavelength!) | Sparkle quartz glint `featureDensity*(0.45+0.55*sheenOrGlint)` |
| `MicroOrganicDermal` (`4u`) | `0u` (single model) | Voronoi Gaussian micro-pores `exp(-14*d1²)` at `pitchX` + noise-warped directional Langer furrows along U (normal along V at `pitchY`) | Isotropic pore `0.14*sp²` + directional Langer furrow `0.45*(π*sf)²` on V | Vellus hair sheen `featureDensity*(0.40+0.60*sheenOrGlint)`, low glint (`0.10`) |

#### Exact Parameter Table for All 6 Canonical C++ Builders
Verified verbatim from [ProceduralMicrostructure.hpp](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ProceduralMicrostructure.hpp#L77-L117):

| Builder Function | Kind / SubPattern | Seed24 | `primaryPitchMm` | `secondaryPitchMm` | `reliefDepthMm` | `orientationRad` | `twist` / `contrast` / `density` / `baseRough` | `secondaryTintRgb` | `sheenOrGlint` |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `makeSilkBrocadeMicrostructure()` | Textile / `SatinBrocade` | `0x104A21` | `0.20 mm` | `0.34 mm` | `0.085 mm` | `0.18` | `0.62 / 0.58 / 0.72 / 0.24` | `(0.78, 0.64, 0.42)` | `0.80` |
| `makeOakWoodMicrostructure()` | WoodGrain / `0` | `0x227B19` | `1.85 mm` | `0.42 mm` | `0.140 mm` | `0.00` | `0.45 / 0.65 / 0.58 / 0.48` | `(0.58, 0.40, 0.24)` | `0.25` |
| `makeDamascusSteelMicrostructure()` | ForgedMetal / `Damascus` | `0x339C07` | `0.38 mm` | `0.12 mm` | `0.055 mm` | `0.35` | `0.68 / 0.52 / 0.60 / 0.20` | `(0.66, 0.69, 0.74)` | `0.85` |
| `makeBrushedMetalMicrostructure()` | ForgedMetal / `Brushed` | `0x389D41` | `0.09 mm` | `0.90 mm` | `0.022 mm` | `0.00` | `0.25 / 0.32 / 0.82 / 0.16` | `(0.86, 0.86, 0.88)` | `0.90` |
| `makeQuartzStoneMicrostructure()` | CrystallineStone / `QuartzGranite` | `0x44C12F` | `0.42 mm` | `6.00 mm` | `0.160 mm` | `0.00` | `0.72 / 0.55 / 0.88 / 0.44` | `(0.62, 0.60, 0.56)` | `0.92` |
| `makeOrganicDermalMicrostructure()` | OrganicDermal / `0` | `0x55E312` | `0.28 mm` | `0.85 mm` | `0.050 mm` | `0.42` | `0.60 / 0.38 / 0.52 / 0.36` | `(0.88, 0.76, 0.72)` | `0.65` |

### 4.3 Analytic Bandlimiting, Variance-to-Roughness Conservation & Discrete Glint Math

Given effective pixel footprint $p = \max(10^{-4},\; \text{pixelFootprintMm} \cdot \max(0.1, \text{lodScale}))$ and descriptor bounds $(\text{closeMm}, \text{farMm})$ with $\text{farMm} \ge 4\cdot\text{closeMm}$:

1. **Exact Gaussian Spatial-Frequency Bandlimit (`fmGaussianBandlimit`, `lines 273–276, 382–386`):**
   $$G(p, \lambda) = \exp\!\left(-\frac{1}{2}\left(\frac{\pi\,p}{\max(10^{-4}, \lambda)}\right)^2\right)$$
   $$\text{farFade} = 1 - \operatorname{smoothstep}(0.35\,\text{farMm},\; \text{farMm},\; p), \qquad \text{closeGate} = 1 - \operatorname{smoothstep}(\text{closeMm},\; 2.5\,\text{closeMm},\; p)$$
   $$\text{atten}_x = G(p, \lambda_x)\cdot\text{farFade}\cdot(0.25 + 0.75\cdot\text{closeGate}), \qquad \text{atten}_y = G(p, \lambda_y)\cdot\text{farFade}\cdot(0.25 + 0.75\cdot\text{closeGate})$$
2. **Exact Variance Partitioning (`Var_resolved + Var_unresolved == Var_total`):**
   - Resolved slopes are attenuated linearly by $\text{atten}_x, \text{atten}_y$ before tangent-frame un-rotation and normalization into `normalTS = normalize(-slopeX, -slopeY, 1)`.
   - Unresolved energy fractions are $\text{unresFrac}_x = \max(0, 1 - \text{atten}_x^2)$ and $\text{unresFrac}_y = \max(0, 1 - \text{atten}_y^2)$.
   - Exact Beckmann/GGX variance addition transfers unresolved slope variance (capped by `slopeVarianceCap`, default `0.42`) directly into effective anisotropic roughness (`lines 660–664`):
     $$\alpha_x = \operatorname{clamp}\!\left(\sqrt{\alpha_{\text{base}}^2 + 2\,\sigma_{s,u,\text{unres}}^2},\; 0.02,\; 0.98\right), \qquad \alpha_y = \operatorname{clamp}\!\left(\sqrt{\alpha_{\text{base}}^2 + 2\,\sigma_{s,v,\text{unres}}^2},\; 0.02,\; 0.98\right)$$
3. **Analytical Spatial-Mean Albedo Convergence (`lines 667–672`):**
   - `albedoTint = mix(meanTint, rawTint, attenAlbedo)` where `attenAlbedo` uses `attenX` for `StoneQuartzGranite`, `attenY` for `MetalHammered`, and `0.5*(attenX + attenY)` otherwise. Thus as $p \to \text{farMm}$, the pixel color converges analytically to the exact spatial integral with zero darkening or brightening bias.
4. **Mid-Range Discrete Micro-Facet Glint Density (`lines 675–700`):**
   - Vanishes cleanly in Close macro view (where individual facets are geometrically resolved) AND in Far view (via CLT $1/\sqrt{1 + 0.008\,N_{\text{cells}}}$):
     $$\text{subPixelOnset} = \operatorname{smoothstep}(0.35\lambda_{\min}, 1.4\lambda_{\min}, p)\cdot\operatorname{smoothstep}(0.55\,\text{closeMm}, 1.25\,\text{closeMm}, p)$$
     $$N_{\text{cells}} = \max\!\left(1, \frac{p^2}{\lambda_x\lambda_y}\right), \qquad \text{cltFarFade} = \frac{1 - \operatorname{smoothstep}(0.40\,\text{farMm}, \text{farMm}, p)}{\sqrt{1 + 0.008\,N_{\text{cells}}}}$$
   - Evaluates an angular micro-NDF $\exp(-\|(h_x, h_y)/h_z\|^2 / \max(0.02, 2\alpha_x\alpha_y))$ modulated by a deterministic spatial-angular footprint cell hash (`32×32` quantized $(h_x, h_y)$ angular bins + `floor(lu/p), floor(lv/p)` footprint bins) with `sparkBoost = 0.55 + 0.90 * sparkSample²`.
5. **Energy Conservation Bound (`lines 703–711`):**
   - Renormalizes `safeAlbedo <= 1.0` per channel and outputs `energyConservationScale = clamp(1 / (1 + 0.25 * glintDensity + 0.15 * sheenOut), 0.5, 1.0)` so downstream BRDF evaluators remain strictly white-furnace compliant.

### 4.4 CPU & Metal GPU Dispatch + `procedural_microstructure_config.json`

- **CPU (`evaluateMicrostructureBatchCpu`):** Dispatches over `allCoreTeam().parallelForRangesDynamic(n, max(16, cfg.cpuParallelChunk))` when `n >= 2 * minChunk && requestedThreads != 1`.
- **Metal (`evaluateMicrostructureBatchGpu`, [ProceduralMicrostructure.metal](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ProceduralMicrostructure.metal#L12-L28)):** `buffer(0) = descs`, `buffer(1) = inputs`, `buffer(2) = outputs`, `buffer(3) = params`. Executes 65,536 samples in **`0.101 ms`** on Apple M5 Max.

| `procedural_microstructure_config.json` Key | Type | Default | Valid Range | C++ Field & Notes |
| :--- | :---: | :---: | :---: | :--- |
| `schema_version` | `uint` | `1` | `1` | Strict schema guard |
| `close_footprint_mm` | `float` | `0.30` | `[0.02, 5.0]` | `cfg.closeFootprintMm` |
| `far_footprint_mm` | `float` | `20.0` | `[2.0, 250.0]` (`> 4 × close`) | `cfg.farFootprintMm` |
| `global_lod_scale` | `float` | `1.0` | `[0.1, 8.0]` | `cfg.globalLodScale` |
| `glint_gain_scale` | `float` | `1.0` | `[0.0, 4.0]` | `cfg.glintGainScale` |
| `slope_variance_cap` | `float` | `0.42` | `[0.05, 1.0]` | `cfg.slopeVarianceCap` |
| `max_descriptors` | `uint` | `1024` | `[16, 65536]` | `cfg.maxDescriptors` *(budget metadata; see §10)* |
| `cpu_parallel_chunk` | `uint` | `256` | `[16, 8192]` | `cfg.cpuParallelChunk` |

---

## 5. `StratifiedInterior`: 3D Volumetric Interior Stratigraphy (`0.061 ms`)

When a masonry wall shatters under a battering ram, a rusted iron gate takes a sword gouge, or a charred structural beam splits open, exposing a flat cloned exterior texture inside the fracture plane destroys physical realism. `StratifiedInterior` defines up to **4 concentric depth strata** (`kMaxInteriorStrata = 4u`) inside an **exact 128-byte (single Apple Silicon cache-line) `StratifiedMaterialProfile`** and evaluates optical BRDF properties, Mode-I fracture toughness $G_c$ ($\text{J/m}^2$), acoustic impedance $Z = \rho c$ ($\text{MRayl}$), and **3D layered Washburn capillary moisture diffusion** across the actual fractured or scratched depth.

### 5.1 Exact Shared CPU ↔ Metal ABI Layouts

#### `MaterialStratum` (`sizeof == 28` bytes, zero padding) & `StratifiedMaterialProfile` (`sizeof == 128` bytes exact)
Defined in [StratifiedInterior.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/StratifiedInterior.h#L46-L66):

```text
StratifiedMaterialProfile (EXACTLY 128 Bytes = 1 Apple Silicon L1/L2 Cache Line):
+0x00 (  0): uint32_t profileId                (4 B) — deterministic 3D seam-noise seed
+0x04 (  4): uint32_t stratumCount             (4 B) — active strata count [1..4]
+0x08 (  8): float    boundaryNoiseAmpMm       (4 B) — 3D spatial jitter amplitude for organic seams (mm)
+0x0C ( 12): float    boundaryNoiseFreqInvMm   (4 B) — 3D spatial frequency for seam roughness (1/mm)
+0x10 ( 16): MaterialStratum strata[0]        (28 B) — outermost stratum (e.g., paint/limewash/rust/char)
+0x2C ( 44): MaterialStratum strata[1]        (28 B) — second stratum (e.g., primer/mortar/sapwood/core)
+0x48 ( 72): MaterialStratum strata[2]        (28 B) — third stratum (e.g., oxide/porous brick/heartwood)
+0x64 (100): MaterialStratum strata[3]        (28 B) — innermost core stratum
---------------------------------------------------------------------------------------------------------
Total = 16 + 4 * 28 = 128 Bytes exact! static_assert(sizeof(StratifiedMaterialProfile) == 128)

MaterialStratum (28 Bytes):
+0x00 ( 0): float    maxDepthMm               (4 B) — outer-to-inner depth boundary (mm, clamped >= 0.02)
+0x04 ( 4): uint32_t albedoRoughUnorm8        (4 B) — u8x4: [0..2]=linear albedo RGB, [3]=dry roughness
+0x08 ( 8): uint32_t f0MetalPorosUnorm8       (4 B) — u8x4: [0]=F0, [1]=metallic, [2]=porosity/0.65, [3]=wetDarken
+0x0C (12): float    sorptivityMmRootS        (4 B) — Washburn capillary sorptivity S (mm / sqrt(s))
+0x10 (16): float    fractureToughnessJm2     (4 B) — Mode-I fracture energy G_c (J/m^2, >= 1.0)
+0x14 (20): float    acousticImpedanceMRayl   (4 B) — Z = rho * c (10^6 Pa*s/m, >= 0.1)
+0x18 (24): float    transitionWidthMm        (4 B) — smooth organic blend band width (mm, >= 0.005)
```

> [!IMPORTANT]
> **Porosity Encoding Scale (`kMaxStratumPorosity = 0.65f`):** Byte 2 of `f0MetalPorosUnorm8` stores `porosity01 / 0.65f` quantized to `unorm8`. Always construct strata with `makeStratum()` so the `0.65f` normalization matches `evaluateStratifiedInterior()`.

#### `StratifiedSampleInput` (`32 B`), `StratifiedInteriorEval` (`48 B`), & `StratifiedBatchParams` (`32 B`)

```text
StratifiedSampleInput (32 B, [[buffer(1)]]):
+0x00: SiVec4 posAndDepthMm      — xyz = 3D object/world sample pos (mm), w = depthMm from original exterior
+0x10: SiVec4 exposureRainProf   — x = exposureTimeS, y = rainFlux, z = float(profileIndex), w = scratchExtraDepthMm

StratifiedInteriorEval (48 B, [[buffer(2)]]):
+0x00: SiVec4 albedoAndRoughness — rgb = wet-adjusted linear albedo, w = wet-adjusted roughness [0.02..0.99]
+0x10: SiVec4 f0MetalSatStratum  — x = F0 [0.01..0.99], y = metallic01, z = washburnSaturation01, w = float(dominantStratumIdx) (or kInvalidStratifiedStratumIndex == -1.0f on invalid profile!)
+0x20: SiVec4 mechAcousticParams — x = fractureToughnessJm2, y = acousticImpedanceMRayl, z = porosity01, w = effectiveDepthMm (-1.0f on invalid profile)

StratifiedBatchParams (32 B, [[buffer(3)]]):
+0x00: uint32_t sampleCount | +0x04: uint32_t profileCount | +0x08: float rainHalfSaturation
+0x0C: float wetRoughnessFloor | +0x10: float wetRoughnessScale | +0x14: float moistureImpedanceGain | +0x18..1C: pad0..1
```

### 5.2 The 3 Canonical Builders & Custom 4-Stratum Authoring (Paint / Primer / Oxide / Core)

Verified verbatim from [StratifiedInterior.hpp](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/StratifiedInterior.hpp#L69-L121):

| Profile Builder (`profileId`, `freq`) | Stratum Index & Name | Depth Range (`maxDepthMm`) | Linear Albedo RGB | Dry Rough | `F0` / `Metal` | `Porosity` / `WetDarken` | Sorptivity $S$ (`mm/√s`) | $G_c$ (`J/m²`) | $Z$ (`MRayl`) | Transition Width |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **`makeMasonryWallStratifiedProfile`** (`id=1`, `0.08/mm`) | `0`: Chipped Limewash | `0 – 2.0 mm` | `(0.78, 0.75, 0.69)` | `0.86` | `0.035 / 0.00` | `0.28 / 0.42` | `0.18` | `45` | `4.2` | `0.35 mm` |
| | `1`: Weathered Mortar | `2 – 12.0 mm` | `(0.54, 0.51, 0.46)` | `0.90` | `0.038 / 0.00` | `0.24 / 0.48` | `0.26` | `95` | `5.8` | `1.20 mm` |
| | `2`: Porous Brick | `12 – 80.0 mm` | `(0.42, 0.17, 0.12)` | `0.82` | `0.042 / 0.00` | `0.22 / 0.52` | `0.34` | `185` | `7.6` | `4.00 mm` |
| | `3`: Inner Brick Core | `> 80 mm` (`500`) | `(0.33, 0.13, 0.09)` | `0.78` | `0.045 / 0.00` | `0.15 / 0.45` | `0.14` | `240` | `8.9` | `4.00 mm` |
| **`makeRustedSteelStratifiedProfile`** (`id=2`, `0.15/mm`) | `0`: Oxidized Rust Skin | `0 – 0.40 mm` | `(0.34, 0.13, 0.06)` | `0.84` | `0.055 / 0.00` | `0.18 / 0.45` | `0.12` | `65` | `14.0` | `0.06 mm` |
| | `1`: Bright Forged Steel Core | `> 0.40 mm` (`200`) | `(0.64, 0.66, 0.70)` | `0.22` | `0.580 / 0.98` | `0.00 / 0.05` | `0.00` | `28000` | `45.6` | `0.06 mm` |
| **`makeCharredTimberStratifiedProfile`** (`id=3`, `0.06/mm`) | `0`: Charred Bark | `0 – 8.0 mm` | `(0.05, 0.045, 0.04)` | `0.94` | `0.025 / 0.00` | `0.48 / 0.30` | `0.28` | `35` | `0.9` | `1.00 mm` |
| | `1`: Wet Sapwood | `8 – 35.0 mm` | `(0.46, 0.33, 0.20)` | `0.64` | `0.040 / 0.00` | `0.35 / 0.48` | `0.30` | `420` | `2.4` | `2.50 mm` |
| | `2`: Golden Heartwood Core | `> 35 mm` (`300`) | `(0.58, 0.40, 0.18)` | `0.52` | `0.042 / 0.00` | `0.15 / 0.38` | `0.08` | `780` | `3.6` | `2.50 mm` |

Custom 4-layer industrial/armor stacks — such as **Topcoat Paint (`0–0.12 mm`) → Zinc Primer (`0.12–0.22 mm`) → Mill-Scale Oxide (`0.22–0.45 mm`) → Forged Steel Core (`> 0.45 mm`)** — are authored directly with `makeStratum()` (full production recipe in §9.4).

### 5.3 Mathematical Formulation: 3D Seam Noise, Layered Washburn `erfc`, & V-Groove Gouges

1. **Organic 3D Seam Perturbation & Monotonic Bound Enforcement (`StratifiedInterior.h:256-271`):**
   - For each interior boundary $i < \text{count}-1$, if `boundaryNoiseAmpMm > 0` and `boundaryNoiseFreqInvMm > 0`, samples trilinear smoothstep 3D value noise $n_3 \in [-1, 1]$ (`siNoise3D(posMm * freq, profileId + i * 31)`), clamping jitter to $\pm 0.35 \cdot \max(0, b_i - b_{i-1})$ and enforcing $b_i \ge b_{i-1} + 0.02\,\text{mm}$ so strata never invert.
2. **Smooth Partition-of-Unity Stratum Weights (`lines 273–289`):**
   - Starting with `remaining = 1.0`, each boundary computes `passThrough = smoothstep(bounds[i] - halfW, bounds[i] + halfW, d)` (`halfW = max(0.005, 0.5 * transitionWidthMm)`), setting `weights[i] = remaining * (1 - passThrough)` and carrying `remaining` forward. The final stratum receives all remaining weight, strictly guaranteeing $\sum_i w_i = 1.0$.
3. **3D Layered Washburn Inward Moisture Diffusion — Boltzmann Similarity Solution (`lines 291–333`):**
   - Surface water supply ramps with rain flux and exposure duration:
     $$\text{supply}_{01} = \frac{\text{rainFlux}}{\text{rainFlux} + \text{rainHalfSaturation}}\left(1 - e^{-0.45\,t_{\text{exp}}}\right)$$
   - Traversing each stratum $i$ from exterior $z = 0$ down to query depth $d$ across thickness $\Delta z_i$, if any traversed layer is impermeable ($S_i \le 10^{-6}$ or $\phi_i \le 10^{-4}$, e.g. intact enamel paint or solid steel), diffusion is **physically blocked** (`blocked = true`, `saturation01 = 0`). Otherwise, effective hydraulic diffusivity $D_i$ ($\text{mm}^2/\text{s}$) accumulates the Boltzmann similarity coordinate $\eta$:
     $$D_i = \left(\frac{S_i}{\max(0.02, \phi_i)}\right)^2, \qquad \eta = \sum_{i:\,z < d} \frac{\Delta z_i}{\sqrt{4\,D_i\,t_{\text{exp}}}}, \qquad \text{saturation}_{01} = \operatorname{sat}\!\big(\text{supply}_{01}\cdot\operatorname{erfc}(\eta)\big)$$
   - `siErfcPos(eta)` evaluates Abramowitz & Stegun 7.1.26 (max error `< 1.5e-7`, `1.0` at $\eta \le 0$, `0.0` at $\eta \ge 6$). Impermeable exterior points (`d < 0.05 mm`) can still hold a thin surface film `supply01 * (1 - d / 0.05)`.
4. **Lekner-Dorf Wet Darkening & Mechanical/Acoustic Saturation Coupling (`lines 365–379`):**
   - `poreWet = saturation01 * (1 - metallic)` (metallic cores do not suffer capillary darkening).
   - `darkenMul = mix(1.0, clamp(1.0 - wetDarken, 0.25, 1.0), poreWet)`.
   - `roughOut = clamp(mix(roughDry, max(wetRoughnessFloor, roughDry * wetRoughnessScale), saturation01 * 0.85), 0.02, 0.99)`.
   - Dielectric `F0` shifts gently toward water (`0.02`) by `poreWet * 0.35`, while metallic `F0` remains untouched.
   - Water-filled pores stiffen bulk acoustic impedance and modestly soften porous mortar/clay:
     $$Z_{\text{out}} = Z_{\text{dry}}\,(1 + 3\,\text{moistureImpedanceGain}\cdot\text{poreWet}\cdot\phi), \qquad G_{c,\text{out}} = G_{c,\text{dry}}\,(1 - 0.12\,\text{poreWet}\cdot\phi)$$
5. **Parabolic V-Groove Sword Scratch / Cut Depth (`computeScratchEffectiveDepthMm`, `lines 389–398`):**
   $$u = \operatorname{sat}\!\left(\frac{|d_{\text{axis}}|}{w_{\text{half}}}\right), \qquad d_{\text{eff}} = \max(0, d_{\text{base}}) + d_{\text{max\_scratch}}\,(1 - u^2)$$
   In batch evaluation (`evaluateStratifiedBatchCpu` / `evaluateStratifiedBatchGpu`), total query depth is `max(0, posAndDepthMm.w) + max(0, exposureRainProf.w)`.

### 5.4 CPU & Metal GPU Execution + `stratified_interior_config.json`

- **Explicit Invalid-Profile Rejection (Zero Silent Fallback to Profile `0`):** Both CPU (`evaluateStratifiedBatchCpu`, `StratifiedInterior.hpp:127-175`) and GPU (`evaluateStratifiedBatchGpu`, `StratifiedInterior.metal`) validate each sample's `exposureRainProf.z` via `resolveStratifiedProfileIndex(rawProfileFloat, profileCount, outIdx)`. Out-of-range, negative, or non-finite profile indices emit `makeInvalidStratifiedInteriorEval()` (`f0MetalSatStratum.w == kInvalidStratifiedStratumIndex == -1.0f`, `mechAcousticParams.w == -1.0f`, testable via `isStratifiedInteriorEvalValid(eval)`) rather than silently substituting profile `0`. `evaluateStratifiedBatchCpu(...)` returns `uint32_t` — the exact count of invalid samples encountered in the batch (`0` when all inputs are valid).
- **Metal Kernel (`evaluateStratifiedBatchGpu`, [StratifiedInterior.metal](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/StratifiedInterior.metal#L12-L30)):** `buffer(0) = profiles`, `buffer(1) = inputs`, `buffer(2) = outputs`, `buffer(3) = params`. Executes 65,536 samples in **`0.061 ms`** on Apple M5 Max with `< 2e-4` CPU ↔ GPU parity and `0` steady-state heap allocations.

| `stratified_interior_config.json` Key | Type | Default | Valid Range | C++ Field & Notes |
| :--- | :---: | :---: | :---: | :--- |
| `schema_version` | `uint` | `1` | `1` | Strict schema guard |
| `rain_half_saturation` | `float` | `0.08` | `[0.001, 5.0]` | `cfg.rainHalfSaturation` |
| `wet_roughness_floor` | `float` | `0.06` | `[0.02, 0.4]` | `cfg.wetRoughnessFloor` |
| `wet_roughness_scale` | `float` | `0.45` | `[0.1, 1.0]` | `cfg.wetRoughnessScale` |
| `moisture_impedance_gain` | `float` | `0.12` | `[0.0, 1.0]` | `cfg.moistureImpedanceGain` |
| `default_boundary_noise_amp_mm` | `float` | `0.35` | `[0.0, 5.0]` | `cfg.defaultBoundaryNoiseAmpMm` *(opt-in on builders; see §10)* |
| `default_boundary_noise_freq_inv_mm` | `float` | `0.08` | `[0.001, 2.0]` | `cfg.defaultBoundaryNoiseFreqInvMm` *(see §10)* |
| `max_profiles` | `uint` | `512` | `[16, 16384]` | `cfg.maxProfiles` *(budget metadata; see §10)* |
| `cpu_parallel_chunk` | `uint` | `256` | `[16, 8192]` | `cfg.cpuParallelChunk` |

---

## 6. `ThermomechanicalPhase`: Live Coupled Phase-State Materials (`0.206 ms`)

`ThermomechanicalPhase` is the real-time differential state machine that unifies **Rendering, Physics, Destruction, Fluid/Gas, Weather, and `VoxelIrradiance` GI** through a **16-byte per-element `ThermoPhaseState`** (8 live elements per 128 B Apple Silicon cache line). Every simulation tick updates temperature, wetness, black ice, carbon char, thermal oxide thickness, mechanical stress, martensitic hardness, and surface oil in-place, and emits a **64-byte `ThermoCoupledOutput`** consumed lockstep by all engine subsystems.

### 6.1 Phase-Transition & Hysteresis State Diagram

```mermaid
stateDiagram-v2
    state "Water / Ice Surface Hysteresis (Stone, Steel, Timber)" as WaterIce {
        [*] --> Dry : wetnessQ = 0, frostMmQ = 0
        Dry --> WetFilm : rainFlux > 0 and T < 373.15 K
        WetFilm --> BoilingQuench : T > 373.15 K (L_v = 2260 kJ/kg, steamFlux > 0)
        BoilingQuench --> Dry : filmEvapMass drains wetness to 0
        WetFilm --> FreezingPlateau : dE < 0 cools T to 273.15 K (isothermal pin)
        FreezingPlateau --> FreezingPlateau : wetness -> frostMm (L_f = 334 kJ/kg)
        FreezingPlateau --> BlackIceSolid : wetness == 0, T drops < 273.15 K (mu -> 0.08, rough -> 0.05)
        BlackIceSolid --> MeltingPlateau : dE > 0 warms T to 273.15 K (isothermal pin)
        MeltingPlateau --> MeltingPlateau : frostMm -> wetness (L_f = 334 kJ/kg)
        MeltingPlateau --> WetFilm : frostMm == 0, T rises > 273.15 K (mu recovers to wetFriction)
    }

    state "Forged Steel Thermal & Quench Metallurgy" as SteelState {
        [*] --> AmbientSteel : T = 293.15 K, yield = 420 MPa, oxide = 0 nm
        AmbientSteel --> OxideTemper : T > 440 K (Wagner-Arrhenius growth -> 46 nm straw, 72 nm violet, 84 nm blue)
        OxideTemper --> IncandescentSoft : T > 750 K (Planck HDR glow + Johnson-Cook yield drop)
        IncandescentSoft --> Austenitized : T > 820 K (austenitizeTempK; > 920 K anneals prior martensite)
        Austenitized --> MartensiticQuench : Water quench (> 25 K/s cooling -> steam burst, hardness +0.55x, brittle +0.62)
        MartensiticQuench --> Austenitized : Re-heat T > 920 K (anneals martensite and stress)
    }

    state "Combustible Timber / Textile Pyrolysis" as PyroState {
        [*] --> UncharredWood : charQ = 0, k = 0.16 W/(m*K)
        UncharredWood --> ActivePyrolysis : T > 573.15 K (Arrhenius char, smoke 0.18*rate, +48 kW/m2 exothermic)
        ActivePyrolysis --> InsulatedChar : charQ -> 1.0 (k drops -72%, albedo -88%, flux shield -35%)
    }
```

> [!NOTE]
> **Physical Freeze/Melt Hysteresis Mechanism:** Notice why wet stone does NOT instantly snap between wet traction (`0.48`) and black ice (`0.08`) at `273.15 K`: the enthalpy balance pins temperature at exactly `273.15 K` while extracting or absorbing $L_f = 334{,}000\,\text{J/kg}$ across the full water/ice film mass (`refLiquidFilmMm = 0.50 mm` → `0.50 kg/m²` → `167 kJ/m²` latent heat reservoir!). During cooling, `frostMm` grows from `0` while `wetness` shrinks, blending friction via `iceCover = smoothstep(0.03, 0.25, frostMm)`; during warming, the surface remains icy at `273.15 K` until latent heat melts `frostMm` back below `0.25 mm`, creating genuine thermal phase-change hysteresis verified in `FrontierMaterials2030Test.mm` (`plateauSteps >= 6`).

### 6.2 Exact Shared CPU ↔ Metal ABI Layouts

#### `ThermoPhaseState` (`sizeof == 16` bytes exact — 8 elements per 128 B cache line!)
Defined in [ThermomechanicalPhase.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.h#L76-L86). Temperature uses **28-bit fixed-point** (`16-bit` coarse `temperatureQ` + `12-bit` sub-quantum in `tempSubStressLoQ[0..11]` → **`8.75 µK` step**) so small `60/120 Hz` heat-flux increments accumulate cleanly without rounding back to the starting quantum, while `stress`, `quenchHardness`, and `oilNm` pack tightly at `12-bit` precision across the final three `uint16_t` words:

```text
Offset (B)  0       2       4       6       8       10               12               14               16
            +-------+-------+-------+-------+-------+----------------+----------------+----------------+
0x00 (00)   |tempQ  |wetQ   |frostQ |charQ  |oxideQ |tempSub[0..11]  |stress[4..11]   |hard[8..11]     |
            |u16    |u16    |u16    |u16    |u16    |stress[0..3]    |hard[0..7]      |oilNm[0..11]    |
            +-------+-------+-------+-------+-------+----------------+----------------+----------------+
```

| Byte Offset | Field (`uint16_t`) | Packed Sub-Fields & Physical Range | Quantization Step ($\Delta$ per LSB) | Pack / Unpack Helper |
| :---: | :--- | :--- | :---: | :--- |
| `0x00` (2 B) | `temperatureQ` | Coarse top 16 bits of 28-bit temperature `[150.0, 2500.0] K` | `0.03586 K` coarse; **`8.75 µK`** with 12-bit sub-quantum | `unpackTemperatureK()` |
| `0x02` (2 B) | `wetnessQ` | 16-bit liquid surface water film fraction `[0.0, 1.0]` | `1.526 × 10⁻⁵` | `unpackWetness01()` |
| `0x04` (2 B) | `frostMmQ` | 16-bit black ice / frost thickness `[0.0, 25.0] mm` | `0.3815 µm` | `unpackFrostMm()` |
| `0x06` (2 B) | `charQ` | 16-bit pyrolysis carbon char fraction `[0.0, 1.0]` | `1.526 × 10⁻⁵` | `unpackChar01()` |
| `0x08` (2 B) | `oxideNmQ` | 16-bit thermal oxide film thickness `[0.0, 1000.0] nm` | `0.01526 nm` | `unpackOxideNm()` |
| `0x0A` (2 B) | `tempSubStressLoQ` | `[0..11]` = `tempSubQ` (`1/4096` of `temperatureQ` → `8.75 µK`); `[12..15]` = `stress[0..3]` | `8.75 µK` / `2.442 × 10⁻⁴` (12-bit stress) | `unpackTemperatureK()` / `unpackStress01()` |
| `0x0C` (2 B) | `stressHiHardQ` | `[0..7]` = `stress[4..11]` (12-bit `[0, 1]`); `[8..15]` = `quenchHardness[0..7]` | `2.442 × 10⁻⁴` (12-bit) | `unpackStress01()` / `unpackQuenchHardness01()` |
| `0x0E` (2 B) | `hardHiOilQ` | `[0..3]` = `quenchHardness[8..11]` (12-bit `[0, 1]`); `[4..15]` = `oilNm` (12-bit `[0, 1000] nm`) | `2.442 × 10⁻⁴` / `0.2442 nm` (12-bit oil) | `unpackQuenchHardness01()` / `unpackOilNm()` |

#### `ThermoMaterialDesc` (`96 B`), `ThermoEnvForcing` (`32 B`), `ThermoCoupledOutput` (`64 B`), `ThermoBatchParams` (`32 B`), & `ThermoPhaseTransitionEvent` (`32 B`)

```text
ThermoEnvForcing (32 B, [[buffer(2)]]):
+0x00: TpVec4 tempHeatRainQuench — x=ambientTempK, y=externalHeatFluxWm2, z=rainFluxKgM2S, w=quenchWaterKgM2S
+0x10: TpVec4 convViewMatDt      — x=convCoeffWm2K, y=ndotv [0.05..1], z=float(materialIndex), w=dtS

ThermoCoupledOutput (64 B, [[buffer(3)]]):
+0x00: TpVec4 emissiveAndAlbedoScale — rgb=Planck blackbody HDR radiance, w=char/wet albedo multiplier [0.06..1]
+0x10: TpVec4 thinFilmF0AndRoughness — rgb=Airy/Belcour thin-film F0 RGB [0.01..0.99], w=effective roughness [0.02..0.98]
+0x20: TpVec4 yieldFricBritCond      — x=yieldStressPa, y=dynamicFriction, z=brittleness01, w=thermalConductivityWmK
+0x30: TpVec4 steamSmokeHeatTemp     — x=steamFluxKgM2S, y=smokeFluxKgM2S, z=heatReleaseWm2, w=temperatureK

ThermoBatchParams (32 B, [[buffer(4)]]):
+0x00: uint32_t elementCount | +0x04: uint32_t materialCount | +0x08: float globalDtScale
+0x0C: float blackbodyRadianceScale | +0x10..+0x1C: float pad0..pad3

ThermoPhaseTransitionEvent (32 B, EventBus-ready, kRingCapacity = 1024, trivially copyable):
+0x00: uint32_t elementId | +0x04: ThermoPhaseEventKind kind (u8) | +0x05: u8 pad0 | +0x06: u16 pad1
+0x08: float temperatureK | +0x0C: float dynamicFriction | +0x10: float steamFluxKgM2S
+0x14: float smokeFluxKgM2S | +0x18: float brittleness01 | +0x1C: float heatReleaseWm2
```

`ThermoPhaseEventKind` enumerators (`ThermomechanicalPhase.hpp:24-29`): `BlackIceFreeze = 0u`, `QuenchSteamBurst = 1u`, `PyrolysisIgnition = 2u`, `IncandescenceOnset = 3u`.

### 6.3 NIST/IAPWS Physical Constants & Canonical Material Archetypes

| Constant (`ThermomechanicalPhase.h`) | Exact Value | Physical Meaning |
| :--- | :---: | :--- |
| `kThermoFreezeKelvin` | `273.15 K` | Water ↔ Ice freezing/melting isotherm |
| `kThermoBoilKelvin` | `373.15 K` | Water ↔ Steam boiling onset (1 atm) |
| `kThermoRefKelvin` | `293.15 K` | Johnson-Cook reference ambient temperature ($20^\circ\text{C}$) |
| `kThermoStefanBoltzmann` | `5.670374419e-8 W/(m²·K⁴)` | Exact CODATA Stefan-Boltzmann constant $\sigma$ |
| `kThermoLatentHeatFusionJkg` | `334000.0 J/kg` | Latent heat of fusion $L_f$ (Ice ↔ Liquid water) |
| `kThermoLatentHeatVaporJkg` | `2260000.0 J/kg` | Latent heat of vaporization $L_v$ (Water ↔ Steam) |
| `kThermoWaterSpecificHeatJkgK` | `4186.0 J/(kg·K)` | Liquid water specific heat $c_{p,w}$ |
| `kThermoIceDensityKgPerM2Mm` | `0.917 kg/(m²·mm)` | Ice areal density ($917\,\text{kg/m}^3 \times 10^{-3}\,\text{m/mm}$) |
| `kThermoWaterDensityKgPerM2Mm` | `1.0 kg/(m²·mm)` | Water areal density ($1000\,\text{kg/m}^3 \times 10^{-3}\,\text{m/mm}$) |

#### All 3 Canonical `ThermoMaterialDesc` Builders (`ThermomechanicalPhase.hpp:104-192`)

| Parameter | `makeForgedSteelThermoDesc(cfg)` | `makeWetStoneThermoDesc(cfg)` | `makeTimberThermoDesc(cfg)` |
| :--- | :---: | :---: | :---: |
| `materialClass` | `ThermoClassMetalSteel` (`0u`) | `ThermoClassStoneMasonry` (`1u`) | `ThermoClassCombustibleTimber` (`2u`) |
| `arealHeatCapacityJm2K` | `14800.0` (4 mm steel slice) | `9200.0` (5 mm stone skin) | `5400.0` (5 mm timber slice) |
| `thermalConductivityWmK` | `46.0 W/(m·K)` | `1.9 W/(m·K)` | `0.16 W/(m·K)` |
| `emissivity` | `0.72` | `0.90` | `0.88` |
| `baseYieldStressPa` | `420 MPa` (`420e6`) | `65 MPa` (`65e6`) | `48 MPa` (`48e6`) |
| `meltTempK` / `jcThermalExponent` | `cfg.steelMeltTempK` (`1750 K`) / `1.0` | `1650 K` / `1.15` | `1100 K` / `0.85` |
| `baseBrittleness01` | `0.12` | `0.65` | `0.30` |
| `dryFriction` / `wetFriction` | `0.42` / `0.26` | `cfg.stoneDryFriction` (`0.65`) / `0.48` | `0.58` / `0.40` |
| `baseRoughness` | `0.24` | `0.76` | `0.68` |
| `ignitionTempK` / `pyrolysisRatePerS` | `2400 K` / `0.0` | `2400 K` / `0.0` | `cfg.timberIgnitionTempK` (`573.15 K`) / `0.14 /s` |
| `oxidePreExpNm2S` / `oxideActivationK` | `1.2e10 nm²/s` / `9500 K` | `0.0` / `12000 K` | `0.0` / `12000 K` |
| `substrateIorN` / `substrateIorK` / `oxideFilmIor` | `2.50` / `3.40` / `2.35` (Fe₃O₄/Fe₂O₃) | `1.54` / `0.0` / `1.48` | `1.50` / `0.0` / `1.48` |
| `austenitizeTempK` / `criticalQuenchRateKPerS` | `820 K` / `25.0 K/s` | `2400 K` / `200.0 K/s` | `2400 K` / `200.0 K/s` |

*(Note: `ThermoClassCombustibleTextile = 3u` is supported directly inside `stepThermoPhaseElement()`, and shares the exact pyrolysis path as timber; construct a custom `ThermoMaterialDesc` with `materialClass = ThermoClassCombustibleTextile` and fabric-appropriate `arealHeatCapacityJm2K` / `ignitionTempK` — see §10.)*

### 6.4 Governing Equations in `stepThermoPhaseElement()`

1. **8-Band CIE 1931 Planck Blackbody Incandescence (`evaluatePlanckBlackbodyRgb`, `lines 357–400`):**
   - Strictly `0` for $T \le T_{\min}$ (`750 K`), smoothly gated over $[T_{\min}, T_{\min} + 25\,\text{K}]$.
   - Integrates 8 spectral bands $\lambda \in \{415, 455, 495, 535, 575, 615, 655, 695\}\,\text{nm}$ ($\Delta\lambda = 40\,\text{nm}$) with exact second radiation constant $c_2 = 1.43877688\times 10^7\,\text{nm}\cdot\text{K}$ and IEC 61966-2-1 CIE XYZ → linear Rec.709 sRGB matrix:
     $$B(\lambda, T) \propto \frac{1}{\lambda^5\big(\exp(c_2 / (\lambda T)) - 1\big)}$$
     Calibrated via `spectralGain = 1.19104297e-16 * 4e-8 * 683 * 0.05 * emissivity * gate * radianceScale` so `850 K` cherry-red steel emits `~0.04` HDR linear units and `1200 K` forge steel emits `~15` HDR linear units.
2. **6-Band Maxwell / Airy Belcour Thin-Film Temper Interference (`evaluateBelcourThinFilmRgb`, `lines 265–309, 407–431`):**
   - Solves exact complex unpolarized ($s + p$) Airy multiple-reflection amplitude reflectance across air ($n_1=1$) → dielectric oxide/oil film ($n_2$, thickness $d_{\text{nm}}$) → complex conductor/dielectric substrate ($n_3 + i k_3$):
     $$r_{\text{tot},s/p} = \frac{r_{12} + r_{23} e^{-i\delta}}{1 + r_{12} r_{23} e^{-i\delta}}, \qquad \delta = \frac{4\pi n_2 d_{\text{nm}} \cos\theta_2}{\lambda}, \qquad R(\lambda) = \frac{1}{2}\big(|r_{\text{tot},s}|^2 + |r_{\text{tot},p}|^2\big)$$
   - Evaluates 6 visible quadrature wavelengths (`445, 485, 525, 565, 605, 645 nm`) with white-balanced sRGB weights and spectral coherence washout `coherence = 1 - smoothstep(450, 950, filmThicknessNm)`.
   - Reproduces authentic blacksmith steel temper bands verified in `FrontierMaterials2030Test.mm`:
     - **`46 nm` (~220 °C):** Golden straw (`R > G > B`)
     - **`72 nm` (~275 °C):** Temper violet/purple (`R > 2G && B > 2G`, destructive green cancellation!)
     - **`84 nm` (~305 °C):** Cornflower blue (`B > G > R`)
   - For non-steel elements with `oilNm > 2 nm`, evaluates oil-slick iridescence at `filmIor = 1.48`; above `550 K`, oil films burn off exponentially (`oilNm *= exp(-0.8 * dtS)`).
3. **Wagner-Arrhenius Parabolic Oxidation (`lines 576–581`):**
   - Active on steel when $T > 440\,\text{K}$:
     $$k_{\text{ox}} = A_{\text{ox}}\exp\!\left(-\frac{E_a / R}{T_{\text{mid}}}\right), \qquad d_{\text{ox}}(t + \Delta t) = \sqrt{d_{\text{ox}}(t)^2 + k_{\text{ox}}\,\Delta t}$$
4. **Johnson-Cook Thermal Softening & Martensitic Quench Hardening (`lines 584–608, 641–650`):**
   - Homologous temperature $T^* = \operatorname{clamp}((T - 293.15)/(T_{\text{melt}} - 293.15), 0, 0.995)$:
     $$\sigma_y(T) = \sigma_{y0}\cdot\max(0.01, 1 - (T^*)^m)\cdot\big(1 + 0.55\,h_{\text{quench}}(1 - T^*)\big)$$
   - Rapid cooling (`coolRateKPerS > 25 K/s`) from above `austenitizeTempK` (`820 K`) drives martensitic transformation (`quenchHard01 += dMart`, `stress01 += 0.75 * dMart`), raising `brittleness01 = sat(baseBrittleness + 0.62*quenchHard + 0.18*stress + 0.25*char)`. Reheating above `austenitizeTempK + 100 K` (`920 K`) anneals prior martensite and residual stress (`anneal = sat(0.25 * dtS)`).
5. **Boiling / Quench Steam (`lines 473–491`) & Pyrolysis Charring (`lines 493–505`):**
   - Above `373.15 K`, water/rain contact computes nucleate boiling ramp × mild Leidenfrost roll-off (`boilEff`), capped by sensible heat above `373.15 K`, returning `steamFluxKgM2S` and cooling flux `qQuenchWm2 = -steamFlux * (L_v + c_p * 80 K)`.
   - Combustible timber/textiles above `ignitionTempK` (`573.15 K`) char via Arrhenius kinetics suppressed by wetness (`max(0.05, 1 - 0.85*wetness)`), emitting `smokeFluxKgM2S = 0.18 * effectiveRate` and exothermic heat `heatReleaseWm2 = 48000 * effectiveRate` ($\text{W/m}^2$), while carbon char insulates conductivity by `-72%` (`1 - 0.72*char01`), shields external convective/radiative flux by `-35%` (`1 - 0.35*char01`), and darkens albedo by `-88%`.

### 6.5 18-Core Prefetch CPU, ARM64 NEON Summary, Metal Kernel & `thermomechanical_phase_config.json`

- **18-Core CPU (`stepThermoPhaseBatchCpu`):** Issues ARM64 `__builtin_prefetch(&states[i+8], 1, 3)` and `__builtin_prefetch(&forcings[i+8], 0, 3)` ahead of the hot loop (`1` full cache line = 8×`ThermoPhaseState`), running with `0` steady-state heap allocations and `1T == 18T` bitwise exact state.
- **ARM64 NEON Reduction (`summarizeThermoOutputsNeon`):** Vectorizes 4× `ThermoCoupledOutput` per step (`vmaxq_f32`, `vaddq_f32`, `vcgtq_f32`, `vcleq_f32`) to populate `ThermoBatchSummary` (`meanTemperatureK`, `maxTemperatureK`, `totalSteamFluxKgM2S`, `totalSmokeFluxKgM2S`, `frozenBlackIceCount`, `incandescentCount`).
- **40-Core Metal GPU Kernel (`stepThermoPhaseBatchGpu`, [ThermomechanicalPhase.metal](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.metal#L12-L31)):** `buffer(0) = states (in-place read/write)`, `buffer(1) = materials`, `buffer(2) = forcings`, `buffer(3) = outputs`, `buffer(4) = params`. Total traffic = `16 B R + 16 B W + 32 B R + 64 B W = 128 B/element`. Executes 65,536 elements in **`0.206 ms`** on Apple M5 Max (`dQ <= 1`, `dT < 0.05 K`, `dFric < 1e-4`).

| `thermomechanical_phase_config.json` Key | Type | Default | Valid Range | C++ Field |
| :--- | :---: | :---: | :---: | :--- |
| `schema_version` | `uint` | `1` | `1` | Strict schema guard |
| `global_dt_scale` | `float` | `1.0` | `[0.05, 10.0]` | `cfg.globalDtScale` |
| `blackbody_radiance_scale` | `float` | `1.0` | `[0.01, 100.0]` | `cfg.blackbodyRadianceScale` |
| `incandescence_min_k` | `float` | `750.0` | `[600.0, 1000.0]` | `cfg.incandescenceMinK` |
| `steel_oxide_pre_exp_nm2_s` | `float` | `1.2e10` | `[1e6, 1e14]` | `cfg.steelOxidePreExpNm2S` |
| `steel_oxide_activation_k` | `float` | `9500.0` | `[4000.0, 20000.0]` | `cfg.steelOxideActivationK` |
| `steel_melt_temp_k` | `float` | `1750.0` | `[1200.0, 2200.0]` | `cfg.steelMeltTempK` |
| `steel_jc_exponent` | `float` | `1.0` | `[0.3, 2.5]` | `cfg.steelJcExponent` |
| `steel_austenitize_temp_k` | `float` | `820.0` | `[650.0, 1200.0]` | `cfg.steelAustenitizeTempK` |
| `steel_critical_quench_rate_k_per_s` | `float` | `25.0` | `[5.0, 200.0]` | `cfg.steelCriticalQuenchRateKPerS` |
| `stone_dry_friction` | `float` | `0.65` | `[0.2, 1.2]` | `cfg.stoneDryFriction` |
| `stone_wet_friction` | `float` | `0.48` | `[0.15, 1.0]` | `cfg.stoneWetFriction` |
| `black_ice_friction` | `float` | `0.08` | `[0.02, 0.15]` | `cfg.blackIceFriction` |
| `black_ice_roughness` | `float` | `0.05` | `[0.02, 0.20]` | `cfg.blackIceRoughness` |
| `ref_liquid_film_mm` | `float` | `0.50` | `[0.05, 5.0]` | `cfg.refLiquidFilmMm` |
| `timber_ignition_temp_k` | `float` | `573.15` | `[450.0, 750.0]` | `cfg.timberIgnitionTempK` |
| `timber_pyrolysis_rate_per_s` | `float` | `0.14` | `[0.01, 2.0]` | `cfg.timberPyrolysisRatePerS` |
| `max_elements` | `uint` | `65536` | `[64, 4194304]` | `cfg.maxElements` *(budget metadata; see §10)* |
| `cpu_parallel_chunk` | `uint` | `256` | `[16, 8192]` | `cfg.cpuParallelChunk` |

---

## 7. `InverseBrdfFitter`: 18-Core Deterministic MERL & RGL-EPFL Fitting (`RMSE = 0.00002`)

`InverseBrdfFitter` ([InverseBrdfFitter.hpp](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/InverseBrdfFitter.hpp)) ingests real-world gonioreflectometer measurements — isotropic **MERL** (`Matusik et al. 2003`) 3D tables or anisotropic **RGL-EPFL** (`Dupuy & Jakob 2018`) 4D Rusinkiewicz slices — and runs a deterministic 18-core Damped Gauss-Newton / Levenberg-Marquardt optimizer to compress raw multi-megabyte tables into an **exact 64-byte `FittedOrraMaterial`** record (`RMSE = 0.00002`, `1T == 18T` bitwise identical via `std::memcmp == 0`).

### 7.1 Exact ABI Layouts: `FittedOrraMaterial` (`64 B`) & `PrecomputedBrdfSample` (`64 B`)

```text
FittedOrraMaterial (64 Bytes exact — 2 records per 128 B Apple Silicon cache line):
+0x00 ( 0): float baseColor[3]          (12 B) — linear RGB diffuse albedo [0.00..0.98]
+0x0C (12): float f0[3]                 (12 B) — specular F0 RGB [0.01..0.99]
+0x18 (24): float roughnessX            ( 4 B) — anisotropic GGX tangent roughness [0.02..1.00]
+0x1C (28): float roughnessY            ( 4 B) — anisotropic GGX bitangent roughness [0.02..1.00]
+0x20 (32): float metallic              ( 4 B) — conductor blend [0.00..1.00]
+0x24 (36): float clearcoat             ( 4 B) — dielectric clearcoat weight [0.00..1.00]
+0x28 (40): float clearcoatRoughness    ( 4 B) — clearcoat GGX roughness [0.02..0.60]
+0x2C (44): float thinFilmNm            ( 4 B) — Belcour Airy thin-film thickness [0..800 nm]
+0x30 (48): float sheen                 ( 4 B) — Charlie velvet/silk grazing sheen [0.00..1.00]
+0x34 (52): float sheenRoughness        ( 4 B) — Charlie sheen roughness [0.05..1.00]
+0x38 (56): float rmse                  ( 4 B) — cosine-weighted RGB RMSE over measured slice
+0x3C (60): float maxHemisphericalAlbedo( 4 B) — audited directional-hemispherical albedo <= 1.005

PrecomputedBrdfSample (64 Bytes, alignas(16) — zero-trig hot Levenberg-Marquardt loop):
+0x00: float wi[3], float ndotl   | +0x10: float wo[3], float ndotv
+0x20: float h[3],  float vdoth   | +0x30: float targetCosRgb[3] (f_r * ndotl), float sqrtWeight
```

### 7.2 Rusinkiewicz Coordinate Ingestion & Horizon Filtering

- **MERL Bin Mappings (`InverseBrdfFitter.hpp:129-142`):**
  - Quadratic half-vector polar angle: $\theta_h(i) = (i / N_{\theta_h})^2 \cdot (\pi / 2)$ (concentrates samples near the specular peak; default `90` bins).
  - Linear difference angles: $\theta_d(i) = (i / N_{\theta_d}) \cdot (\pi / 2)$ (`90` bins), $\phi_d(i) = (i / N_{\phi_d}) \cdot \pi$ (`180` bins).
  - Packed buffer layout for `ingestMerlSliceBuffer(rgbTriplets, nThetaH, nThetaD, nPhiD, phiH=0)`: index `((tH * nThetaD + tD) * nPhiD + pD) * 3`.
- **Tangent-Frame Reconstruction (`rusinkiewiczToDirections`, `lines 144–183`):**
  - Builds unit half-vector $h = (\sin\theta_h\cos\phi_h,\; \sin\theta_h\sin\phi_h,\; \cos\theta_h)$ and difference vector $d = (\sin\theta_d\cos\phi_d,\; \sin\theta_d\sin\phi_d,\; \cos\theta_d)$, rotates $d$ by $\theta_h$ around $+Y$ then $\phi_h$ around $+Z$ to obtain $\omega_i$, and reflects $\omega_o = 2(\omega_i \cdot h)\,h - \omega_i$.
  - **Grazing Singularity Filter:** Rejects any sample failing $\omega_{i,z} > 0.04 \land \omega_{o,z} > 0.04 \land h_z > 0.01 \land (\omega_i \cdot h) > 0.02$, plus any NaN/Inf/negative radiance triplet.

### 7.3 Analytic Forward Model (`evaluateOrraBrdfRgb`) & 3-Stage 18-Core LM Optimizer

The 14-parameter (`kParamCount = 14u`) forward model combines:
1. **Anisotropic GGX + Height-Correlated Smith Visibility** ($D(\alpha_x, \alpha_y)\cdot V(\alpha_x, \alpha_y)$) with physically coupled Schlick Fresnel (dielectrics clamped to achromatic `F0 <= 0.16`, conductors chromatic `[0.01..0.99]` with zero diffuse).
2. **Optional Belcour/Airy Thin-Film Modulation** (`thinFilmNm > 1 nm`, blended smoothly over `1..15 nm` at `filmIor = 1.65`, `subN = 1.8` / `subK = 2.8 * metal` for conductors or Fresnel-inverted IOR for dielectrics).
3. **Charlie Velvet/Silk Grazing Sheen** (`Estevez & Kulla 2017`): $D_{\text{Charlie}} = (2 + \alpha_s^{-1})(\sin^2\theta_h)^{0.5\alpha_s^{-1}}/(2\pi)$, visibility $V_{\text{Charlie}} = 1/(4(n\cdot l + n\cdot v - (n\cdot l)(n\cdot v)) + 0.12)$, scaled by `0.45` with diffuse attenuation `clamp(1 - sheen*(0.22 + 0.26*sheenR), 0.35, 1.0)`.
4. **Dielectric Clearcoat** (`IOR = 1.5`, $F_0 = 0.04$) attenuating the underlying lobes by `1 - coat * Fc`:
   $$f_{r,c}(\omega_i, \omega_o) = (1 - \text{coat}\,F_c)\Big(\frac{(1-m)(1-F_c^{\text{spec}})\,\text{sheenAtten}}{\pi}\,\text{base}_c + D\,V\,F_c^{\text{spec}} + \text{sheenLobe}\cdot(0.65\,\text{base}_c + 0.35)\Big) + \text{coat}\,D_c\,V_c\,F_c$$

#### Deterministic 3-Stage Levenberg-Marquardt Pipeline (`fitPrecomputed`, `lines 811–883`)

```mermaid
flowchart LR
    IN["PrecomputedBrdfSample[] (64 B)"] --> HYP["buildPhysicalStartHypotheses(): diff (ndoth < 0.72) & peak (ndoth > 0.96)"]
    HYP --> S1A["Hypothesis 0: hMetal (met=0.96, ax=0.22, ay=0.38)"]
    HYP --> S1B["Hypothesis 1: hCoated (coat=0.70, coatR=0.10)"]
    HYP --> S1C["Hypothesis 2: hVelvet (sheen=0.75, shR=0.35)"]
    S1A --> S1["Stage 1: Coarse LM (12 iters, thinFilm inactive)"]
    S1B --> S1
    S1C --> S1
    S1 --> S2["Stage 2: Winning Basin Full LM Polish (40 iters, 64 deterministic chunks)"]
    S2 --> G3{"enableThinFilmSearch and bestRmse > 2 * targetRmse?"}
    G3 -->|Yes| S3["Stage 3: Probe thinFilmNm = 65 / 180 / 340 nm (accept if RMSE < 0.88x, 20 polish iters)"]
    G3 -->|No| AUD
    S3 --> AUD["auditHemisphericalAlbedo(8 theta, 16 phi) -> energyConserved <= 1.005"]
    AUD --> OUT["InverseFitResult + 64 B FittedOrraMaterial"]
```

- **Bitwise `1T == 18T` Determinism Mechanism:** `InverseBrdfFitter` allocates `cfg_.parallelChunkCount` (`64`) cache-line-aligned `ChunkAccum` slots (`alignas(kAllCoreCacheLine)`). `allCoreTeam().parallelForDeterministic(numChunks, ...)` computes each chunk's double-precision normal equations $(J^T J, J^T r)$ independently, then the main thread sums chunks strictly in index order `c = 0 .. numChunks - 1`. Cholesky factorization (`solveSymmetricPd`) operates in `double` precision with adaptive damping (`lambda *= 0.35` on accept, `lambda *= 4.5` on reject; finite-diff step `2.0 nm` for `thinFilmNm` and `1e-4` for all other parameters; max trust step `80 nm` / `0.35`).

#### Strict JSON Schema: `inverse_brdf_fitter_config.json`

| JSON Key | Type | Default | Valid Range | C++ Field |
| :--- | :---: | :---: | :---: | :--- |
| `schema_version` | `uint` | `1` | `1` | Strict schema guard |
| `max_iterations` | `uint` | `40` | `[4, 200]` | `cfg.maxIterations` |
| `coarse_start_iterations` | `uint` | `12` | `[2, 60]` | `cfg.coarseStartIterations` |
| `initial_damping` | `float` | `0.01` | `[1e-6, 10.0]` | `cfg.initialDamping` |
| `min_damping` | `float` | `0.000001` | `[1e-9, 1e-2]` | `cfg.minDamping` |
| `max_damping` | `float` | `10000.0` | `[1.0, 1e8]` | `cfg.maxDamping` |
| `finite_diff_step` | `float` | `0.0001` | `[1e-6, 1e-2]` | `cfg.finiteDiffStep` |
| `target_rmse` | `float` | `0.002` | `[1e-6, 0.1]` | `cfg.targetRmse` |
| `convergence_rel_tol` | `float` | `0.00001` | `[1e-8, 1e-2]` | `cfg.convergenceRelTol` |
| `thin_film_accept_ratio` | `float` | `0.88` | `[0.5, 0.99]` | `cfg.thinFilmAcceptRatio` |
| `parallel_chunk_count` | `uint` | `64` | `[1, 256]` | `cfg.parallelChunkCount` |
| `energy_audit_theta_steps` | `uint` | `8` | `[4, 32]` | `cfg.energyAuditThetaSteps` |
| `energy_audit_phi_steps` | `uint` | `16` | `[4, 64]` | `cfg.energyAuditPhiSteps` |
| `enable_thin_film_search` | `bool` | `true` | `true \| false` | `cfg.enableThinFilmSearch` |

---

## 8. Performance Telemetry, Memory Scorecard & Scaling Charts

### 8.1 M5 Max GPU Kernel Latency Profile (65,536 Surfaces / Elements)

Measured on Apple M5 Max (18-core ARM64 CPU + 40-core Metal GPU) via `tests/FrontierMaterials2030Test.mm` (`0` steady-state CPU heap allocations across every hot batch pass):

```mermaid
xychart-beta
    title "Frontier 2030 GPU Compute Latency (65,536 Elements, M5 Max, ms)"
    x-axis ["StratifiedInterior", "ProceduralMicrostructure", "ThermomechanicalPhase", "Combined 3-Kernel Budget"]
    y-axis "GPU Execution Time (ms)" 0 --> 0.45
    bar [0.061, 0.101, 0.206, 0.368]
```

| GPU Kernel | Grid Size | Per-Thread Memory Traffic | Verified M5 Max GPU Time | Effective Bandwidth |
| :--- | :---: | :---: | :---: | :---: |
| `evaluateStratifiedBatchGpu` | `65,536` | `32 B in + 48 B out = 80 B/sample` (+ cached `128 B` profiles) | **`0.061 ms`** | `~85.9 GB/s` (compute-rich `erfc` + 3D noise) |
| `evaluateMicrostructureBatchGpu` | `65,536` | `32 B in + 48 B out = 80 B/sample` (+ cached `32 B` descs) | **`0.101 ms`** | `~51.9 GB/s` (Voronoi + bandlimit + glint hash) |
| `stepThermoPhaseBatchGpu` | `65,536` | `16 B R + 16 B W + 32 B R + 64 B W = 128 B/elem` | **`0.206 ms`** | `~40.7 GB/s` (8-band Planck + 6-band complex Airy) |
| `weatheringEvolveBatchKernel` | Dynamic `N` | `64 B ctx + 128 B in + 64 B rec + 128 B out = 384 B/surf` | Scales linearly with `N` | 2× auto-growth (`ensureGpuSurfaceCapacity`) |

### 8.2 Memory Footprint Scorecard vs. Unreal Engine 5.9 (`16.2×` Smaller!)

Verified programmatically in `testMemoryScorecard()` ([FrontierMaterials2030Test.mm](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/tests/FrontierMaterials2030Test.mm#L1075-L1123)) for a production scene containing **512 unique material archetypes** and **65,536 active live surface elements**:

```mermaid
xychart-beta
    title "Scene Material Memory Footprint: OrraMetal Frontier vs UE 5.9 (MiB, Lower is Better)"
    x-axis ["Orra Archetypes (512)", "UE 5.9 Archetypes (512)", "Orra Live State (65K)", "UE 5.9 Live State (65K)", "Orra Total Scene", "UE 5.9 Total Scene"]
    y-axis "Memory Footprint (MiB)" 0 --> 20
    bar [0.11, 2.00, 1.00, 16.00, 1.11, 18.00]
```

| Budget Component | OrraMetal Frontier 2030 | Unreal Engine 5.9 Reference | Compression Ratio |
| :--- | :---: | :---: | :---: |
| **Per-Archetype Metadata** | `32 B` (`MicrostructureDesc`) + `128 B` (`StratifiedMaterialProfile`) + `64 B` (`FittedOrraMaterial`) = **`224 B`** | `UMaterialInstanceDynamic` + Substrate UB (`2,048 B`) + VT micro-detail pages (`1,536 B`) + Chaos `UPhysicalMaterial` (`512 B`) = **`4,096 B`** | **`18.3×` smaller** |
| **512 Archetypes Subtotal** | **`112.0 KiB`** (`0.11 MiB`) | **`2,048.0 KiB`** (`2.00 MiB`) | **`18.3×` smaller** |
| **Per-Live-Element State** | `ThermoPhaseState` = **`16 B`** (8/cache line) | MID / Niagara Grid / Chaos thermal-wet-ice state = **`256 B`** | **`16.0×` smaller** |
| **65,536 Live Elements Subtotal** | **`1.00 MiB`** (`1,048,576 B`) | **`16.00 MiB`** (`16,777,216 B`) | **`16.0×` smaller** |
| **Total Scene Material Budget** | **`1.11 MiB`** (`1,163,264 B`) | **`18.00 MiB`** (`18,874,368 B`) | **`16.2×` smaller** (`>= 15×` gate enforced) |

### 8.3 Layered Washburn Capillary Moisture Profile Across Masonry Depth

To visualize why `StratifiedInterior` produces crisp wet-exterior / dry-core fracture realism (validated in `FrontierMaterials2030Test.mm:475-490`), here is the analytic `erfc(η)` saturation profile across `makeMasonryWallStratifiedProfile()` (`Limewash 0–2 mm → Mortar 2–12 mm → Porous Brick 12–80 mm → Inner Brick Core > 80 mm`) after `300 s` of heavy rain (`rainFlux = 0.6`):

```mermaid
xychart-beta
    title "Masonry Stratified Washburn Moisture Saturation vs Depth (t = 300 s, rainFlux = 0.6)"
    x-axis ["0 mm (Limewash)", "2 mm (Mortar Seam)", "5 mm (Mortar)", "12 mm (Brick Seam)", "25 mm (Porous Brick)", "50 mm (Deep Brick)", "90 mm (Inner Core)"]
    y-axis "Washburn Capillary Saturation (0..1)" 0 --> 1.0
    line [0.88, 0.80, 0.72, 0.56, 0.34, 0.08, 0.00]
```

> [!TIP]
> **Physical Takeaway for Destruction Artists:** When a rain-soaked brick wall shatters along a 90 mm deep fracture plane, the outer 12 mm around the fracture lip is dark and glossy (`sat ~ 0.56–0.88`), the mid-brick zone transitions smoothly (`sat ~ 0.34`), and the freshly exposed inner core (`> 80 mm`) stays bright dry terracotta (`sat ~ 0.00`) until rainwater begins diffusing directly into the newly exposed face!

---

## 9. Cross-System Integration Recipes (Combat, Weather, Destruction, Fluid & GI)

### 9.1 Per-Frame Multi-System Orchestration Sequence

```mermaid
sequenceDiagram
    participant Wth as Weather / Combat
    participant WF as WeatheringFieldEngine
    participant TP as ThermomechanicalPhase
    participant Bus as EventBus (EventChannel)
    participant Str as StratifiedInterior
    participant Mic as ProceduralMicrostructure
    participant Phys as Physics & Destruction
    participant Fld as Fluid / Gas Sim
    participant GI as VoxelIrradiance GI
    participant Ren as Metal PBR Renderer

    Wth->>WF: Update WeatheringEnvironment + LocationContext[]
    WF->>Ren: weatheringEvolveBatchKernel -> GpuMaterialRecord[] (64 B)
    Wth->>TP: Update ThermoEnvForcing[] (heat, rain, quench, conv, dt)
    TP->>TP: stepThermoPhaseBatchGpu (16 B states in-place, 0.206 ms)
    TP->>Bus: Stage ThermoPhaseTransitionEvent (Freeze / Quench / Ignition / Glow)
    Bus->>Phys: Commit BlackIceFreeze (mu = 0.08) & Johnson-Cook yield / brittleness
    TP->>Fld: Inject steamFluxKgM2S, smokeFluxKgM2S, heatReleaseWm2
    TP->>GI: Inject Planck blackbody HDR radiance (> 750 K) into VoxelIrradiance emissive grid
    Phys->>Str: Fracture / sword gouge queries (3D pos, depthMm, scratchDepth)
    Str->>Ren: Interior albedo, roughness, F0, metallic (0.061 ms)
    Str->>Phys: Updated G_c (J/m2) & acoustic impedance Z (MRayl)
    Ren->>Mic: Pixel footprint (mm) + HalfVecTS -> bandlimited normal, alphaX/Y, glints (0.101 ms)
    WF->>GI: Feed weathered diffuse bounce albedo (GpuMaterialRecord) into VoxelIrradiance
```

### 9.2 Recipe 1: Combat Forge Heating, Water Quench & GI Emissive Injection

Demonstrates live forged-steel heating past `750 K` (Planck blackbody glow + Belcour temper bands + Johnson-Cook softening), quenching in water (steam burst + martensitic brittleness), `EventBus` transition notification, and `VoxelIrradiance` emissive light injection:

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Events/EventBus.hpp"
#include "Engine/Materials/Frontier/ThermomechanicalPhase.hpp"
#include "Engine/World/GI/VoxelIrradiance.hpp"

using namespace engine::materials::frontier;

void stepBladeCombatThermomechanics(
    std::span<ThermoPhaseState> bladeStates,
    std::span<const ThermoEnvForcing> bladeForcings,
    std::span<ThermoCoupledOutput> bladeOutputs,
    const ThermomechanicalPhaseConfig& thermoCfg,
    engine::events::EventChannel<ThermoPhaseTransitionEvent>& eventChan,
    uint64_t frameTickNs,
    uint32_t frameId ) {

    // 1. Canonical config-driven forged steel descriptor (96 B)
    const ThermoMaterialDesc steelDesc = makeForgedSteelThermoDesc( thermoCfg );
    const std::array<ThermoMaterialDesc, 1> mats = { steelDesc };

    // Snapshot prior temperatures/states only for elements we monitor for threshold crossings
    std::vector<float> prevTempK( bladeStates.size() );
    for ( size_t i = 0; i < bladeStates.size(); ++i ) {
        prevTempK[i] = unpackTemperatureK( bladeStates[i] );
    }

    // 2. Zero-alloc 18-core ARM64 evolution (or dispatch stepThermoPhaseBatchGpu on Metal)
    stepThermoPhaseBatchCpu( bladeStates, mats, bladeForcings, bladeOutputs, thermoCfg, 0u );

    // 3. Emit EventBus notifications + feed downstream Physics, Fluid/Gas, and VoxelIrradiance GI
    for ( uint32_t i = 0; i < static_cast<uint32_t>( bladeStates.size() ); ++i ) {
        const ThermoCoupledOutput& out = bladeOutputs[i];
        const float newTempK = out.steamSmokeHeatTemp.w;
        const float steamFlux = out.steamSmokeHeatTemp.x;
        const float yieldPa = out.yieldFricBritCond.x;
        const float brittle01 = out.yieldFricBritCond.z;

        // Incandescence onset (> 750 K): triggers GI emissive light contribution in VoxelIrradiance
        if ( prevTempK[i] <= thermoCfg.incandescenceMinK && newTempK > thermoCfg.incandescenceMinK ) {
            ThermoPhaseTransitionEvent ev{};
            ev.elementId = i;
            ev.kind = ThermoPhaseEventKind::IncandescenceOnset;
            ev.temperatureK = newTempK;
            ev.dynamicFriction = out.yieldFricBritCond.y;
            ev.brittleness01 = brittle01;
            eventChan.stage( frameTickNs, frameId, engine::ecs::Entity{}, ev );
        }

        // Quench steam burst: inject into Fluid/Gas solver & raise shatter risk in DestructionSystem
        if ( steamFlux > 0.25f ) {
            ThermoPhaseTransitionEvent ev{};
            ev.elementId = i;
            ev.kind = ThermoPhaseEventKind::QuenchSteamBurst;
            ev.temperatureK = newTempK;
            ev.steamFluxKgM2S = steamFlux;
            ev.brittleness01 = brittle01;
            eventChan.stage( frameTickNs, frameId, engine::ecs::Entity{}, ev );
        }

        // Downstream bindings:
        // - Renderer reads out.emissiveAndAlbedoScale.rgb (Planck HDR) + out.thinFilmF0AndRoughness.rgb (Airy F0)
        // - VoxelIrradiance GI receives out.emissiveAndAlbedoScale.rgb as a dynamic emissive voxel source
        // - Destruction / Combat parry solver reads yieldPa (Johnson-Cook) & brittle01 (martensite shatter)
        (void)yieldPa;
    }
}
```

### 9.3 Recipe 2: Storm-to-Black-Ice Roadway Freeze & Thaw Hysteresis (`WeatheringField` + `ThermomechanicalPhase`)

Combines long-term spatial runoff/moss/salinity evolution (`WeatheringField`) with real-time enthalpy-conserving `273.15 K` freezing/melting hysteresis (`ThermomechanicalPhase`) so locomotion friction smoothly collapses from wet stone (`0.48`) to black ice (`0.08`) only after the latent heat reservoir ($334\,\text{kJ/kg}$) is extracted:

```cpp
#include "Engine/Materials/WeatheringField.hpp"
#include "Engine/Materials/Frontier/ThermomechanicalPhase.hpp"

void updateStreetCobblestoneFreezeCycle(
    const engine::materials::WeatheringFieldEngine& weatherEng,
    std::span<const engine::materials::LocationContext> tileContexts,
    const engine::materials::WeatheringEnvironment& env,
    std::span<engine::materials::GpuMaterialRecord> outMaterialRecords,
    std::span<engine::materials::frontier::ThermoPhaseState> tileThermoStates,
    std::span<engine::materials::frontier::ThermoCoupledOutput> outThermo,
    const engine::materials::frontier::ThermomechanicalPhaseConfig& thermoCfg,
    float dtS ) {

    using namespace engine::materials;
    using namespace engine::materials::frontier;

    // Step 1: Evolve 5-layer SubstrateStack weathering -> 64 B GpuMaterialRecord
    weatherEng.evaluateBatchCpu( tileContexts, {}, env, outMaterialRecords );

    // Step 2: Build ThermoEnvForcing using WeatheringEnvironment ambient temp + local sky-masked rainfall
    const std::array<ThermoMaterialDesc, 1> mats = { makeWetStoneThermoDesc( thermoCfg ) };
    std::vector<ThermoEnvForcing> forcings( tileContexts.size() );
    const float globalRainKgM2S = env.rainIntensityMmHr / 3600.0f; // 1 mm/hr = 1/3600 kg/(m^2*s)

    for ( size_t i = 0; i < tileContexts.size(); ++i ) {
        const float sky = std::clamp( tileContexts[i].skyAccessibility01, 0.f, 1.f );
        const float up = std::clamp( tileContexts[i].surfaceNormal.z, 0.f, 1.f );
        const float localRain = globalRainKgM2S * sky * ( 0.35f + 0.65f * up );
        // Convective heat transfer scales with wind speed (e.g., h = 10 + 12 * v_wind)
        const float hConv = 10.0f + 12.0f * std::max( 0.f, env.windSpeedMps );

        forcings[i].tempHeatRainQuench = TpVec4{ env.ambientTempK, 0.f, localRain, 0.f };
        forcings[i].convViewMatDt = TpVec4{ hConv, 0.85f, 0.f, dtS };
    }

    // Step 3: Advance 16 B ThermoPhaseState across 18 cores (pins at 273.15 K across L_f = 334 kJ/kg)
    stepThermoPhaseBatchCpu( tileThermoStates, mats, forcings, outThermo, thermoCfg );

    // Step 4: Fast NEON summary for gameplay HUD / AI slip hazard telemetry (0 heap allocs)
    const ThermoBatchSummary summary = summarizeThermoOutputsNeon( outThermo, thermoCfg.incandescenceMinK, 0.12f );
    (void)summary.frozenBlackIceCount;
}
```

### 9.4 Recipe 3: Authoring a Custom 4-Stratum Paint → Primer → Oxide → Forged Steel Armor Plate

Shows exact construction of a 4-stratum 128-byte `StratifiedMaterialProfile` for combat scratches, peeling, and deep gouges using `makeStratum()` and `computeScratchEffectiveDepthMm()`:

```cpp
#include "Engine/Materials/Frontier/StratifiedInterior.hpp"

using namespace engine::materials::frontier;

[[nodiscard]] StratifiedMaterialProfile makePaintedArmorStratifiedProfile(
    const StratifiedInteriorConfig& cfg ) noexcept {

    StratifiedMaterialProfile p{};
    p.profileId = 101u;
    p.stratumCount = 4u;
    // Explicitly opt into config-driven organic fracture seam noise!
    p.boundaryNoiseAmpMm = cfg.defaultBoundaryNoiseAmpMm;         // 0.35 mm
    p.boundaryNoiseFreqInvMm = cfg.defaultBoundaryNoiseFreqInvMm; // 0.08 / mm

    // Stratum 0 (0.00 - 0.12 mm): Glossy dark lacquer topcoat (impermeable S = 0, phi = 0)
    p.strata[0] = makeStratum( 0.12f, SiVec3{ 0.08f, 0.14f, 0.22f }, 0.26f,
                               0.045f, 0.00f, 0.00f, 0.05f, 0.00f, 40.f, 2.8f, 0.02f );
    // Stratum 1 (0.12 - 0.22 mm): Matte zinc-chromate primer (slightly porous when chipped)
    p.strata[1] = makeStratum( 0.22f, SiVec3{ 0.56f, 0.54f, 0.44f }, 0.78f,
                               0.040f, 0.00f, 0.10f, 0.30f, 0.08f, 55.f, 5.2f, 0.03f );
    // Stratum 2 (0.22 - 0.45 mm): Sub-primer mill-scale iron oxide
    p.strata[2] = makeStratum( 0.45f, SiVec3{ 0.24f, 0.11f, 0.06f }, 0.85f,
                               0.055f, 0.00f, 0.16f, 0.42f, 0.11f, 70.f, 14.5f, 0.05f );
    // Stratum 3 (> 0.45 mm): Bright forged steel core (F0=0.58, metallic=0.98, Gc=28 kJ/m2, Z=45.6 MRayl)
    p.strata[3] = makeStratum( 50.0f, SiVec3{ 0.65f, 0.67f, 0.71f }, 0.20f,
                               0.580f, 0.98f, 0.00f, 0.05f, 0.00f, 28000.f, 45.6f, 0.06f );
    return p;
}

// Query a 0.60 mm deep sword gouge (half-width 1.2 mm) at offset 0.25 mm from scratch centerline:
StratifiedInteriorEval sampleArmorSwordGouge(
    const StratifiedMaterialProfile& armorProf,
    const StratifiedInteriorConfig& cfg,
    SiVec3 posMm,
    float distFromScratchAxisMm,
    float rainExposureS,
    float rainFlux ) {

    const float effDepth = computeScratchEffectiveDepthMm(
        /*baseSurfaceDepthMm=*/0.0f, /*maxScratchDepthMm=*/0.60f,
        /*scratchHalfWidthMm=*/1.20f, distFromScratchAxisMm );
    return evaluateStratifiedInterior(
        armorProf, posMm, effDepth, rainExposureS, rainFlux,
        cfg.rainHalfSaturation, cfg.wetRoughnessFloor,
        cfg.wetRoughnessScale, cfg.moistureImpedanceGain );
}
```

### 9.5 Recipe 4: Coupled Fracture + Close-Up Microstructure + `VoxelIrradiance` GI Bounce Albedo

When `DestructionSystem` splits a masonry wall or charred timber beam, both the new fracture face's interior stratigraphy (`StratifiedInterior`) and sub-millimeter grain/crystal facet normals (`ProceduralMicrostructure`) combine cleanly in the fragment or compute shader:

```metal
// Inside a Metal surface shader consuming both StratifiedInterior and ProceduralMicrostructure:
using namespace engine::materials::frontier;

StratifiedInteriorEval interior = evaluateStratifiedInterior(
    profile, posObjectMm, fractureDepthMm + scratchDepthMm,
    exposureTimeS, rainFlux,
    stratParams.rainHalfSaturation, stratParams.wetRoughnessFloor,
    stratParams.wetRoughnessScale, stratParams.moistureImpedanceGain );

MicrostructureEval micro = evaluateMicrostructure(
    microDesc, uvMm.x, uvMm.y, pixelFootprintMm, halfVecTS,
    microParams.globalLodScale, microParams.glintGainScale, microParams.slopeVarianceCap );

// Combine interior stratigraphic base with zero-moire bandlimited micro-albedo & anisotropic roughness:
float3 finalAlbedo = interior.albedoAndRoughness.rgb * micro.albedoTintAndSheen.rgb;
float  baseR       = interior.albedoAndRoughness.w;
float  effRoughX   = clamp( sqrt( baseR * baseR + max( 0.f, micro.roughGlintLodEnergy.x * micro.roughGlintLodEnergy.x - 0.04f ) ), 0.02f, 0.98f );
float  effRoughY   = clamp( sqrt( baseR * baseR + max( 0.f, micro.roughGlintLodEnergy.y * micro.roughGlintLodEnergy.y - 0.04f ) ), 0.02f, 0.98f );
float  energyScale = micro.roughGlintLodEnergy.w; // Enforce white-furnace <= 1.0 under glint + sheen
// Note: finalAlbedo is also fed into VoxelIrradiance GI voxel diffuse-bounce injection when brick/wood fractures!
```

### 9.6 Recipe 5: Offline / Asset-Pipeline MERL & RGL-EPFL Ingestion into `FittedOrraMaterial`

```cpp
#include "Engine/Materials/Frontier/InverseBrdfFitter.hpp"
#include "Engine/Materials/SubstrateMaterial.hpp"

using namespace engine::materials::frontier;

InverseFitResult fitMeasuredMerlAsset(
    std::span<const float> packedMerlRgbTriplets,
    uint32_t nThetaH, uint32_t nThetaD, uint32_t nPhiD,
    engine::core::ConfigRegistry& registry ) {

    const auto cfgRes = InverseBrdfFitterConfig::loadDefaultConfig( registry );
    const InverseBrdfFitterConfig cfg = cfgRes ? **cfgRes : InverseBrdfFitterConfig{};

    // 1. Ingest packed MERL buffer & discard horizon/grazing singularities
    const std::vector<PrecomputedBrdfSample> samples =
        ingestMerlSliceBuffer( packedMerlRgbTriplets, nThetaH, nThetaD, nPhiD );

    // 2. Run 18-core deterministic 3-stage Levenberg-Marquardt fit (1T == 18T bitwise exact)
    InverseBrdfFitter fitter( cfg );
    const InverseFitResult fit = fitter.fitPrecomputed( samples, /*requestedThreads=*/0u );

    // 3. Enforce strict production quality & energy-conservation gate before shipping asset
    if ( !fit.energyConserved || fit.material.maxHemisphericalAlbedo > 1.005f ) {
        // Reject or attenuate specular/sheen before writing into runtime material table
    }
    return fit;
}
```

---

## 10. Header-vs-Config Audit Nuances & Troubleshooting Playbook

### 10.1 Observed Header-vs-Config Discrepancies (Source-Verified Audit)

During verbatim source-to-config auditing of all 16 Weathering & Frontier files, the following **5 subtle discrepancies / unused config fields** were identified and must be understood by engineers configuring or extending these systems:

| # | Subsystem & Files | Verified Discrepancy / Subtle Behavior | Operational Consequence & Recommended Mitigation |
| :---: | :--- | :--- | :--- |
| **1** | **WeatheringField** ([WeatheringField.h:362](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/WeatheringField.h#L362), [weathering_field_config.json:15](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Config/Materials/weathering_field_config.json#L15)) | `environment_defaults.wind_speed_mps` (`4.0`) is parsed into `WeatheringEnvironment::windSpeedMps` but **never referenced** inside `evolveWeatheringStack()`. Additionally, line 362 writes `st.frost.surfaceTempK = sMax(env.ambientTempK, ctx.thermalHistoryK > env.ambientTempK ? ctx.thermalHistoryK : env.ambientTempK)`, which redundantly floors `surfaceTempK` at `ambientTempK` (preventing sub-ambient `thermalHistoryK` values from cooling the frost slab). | Use `windSpeedMps` externally when deriving convective heat transfer $h_{\text{conv}}$ for `ThermomechanicalPhase` (see §9.3). To test frost/ice below `273.15 K`, set `env.ambientTempK` below freezing rather than only lowering `ctx.thermalHistoryK`. |
| **2** | **ProceduralMicrostructure** ([ProceduralMicrostructure.hpp:24,122-152](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ProceduralMicrostructure.hpp#L24)) | `max_descriptors` (`1024`) is strictly validated in `ProceduralMicrostructureConfig::fromConfig()` (`[16, 65536]`), but **not enforced** as a cap inside `evaluateMicrostructureBatchCpu()` or `evaluateMicrostructureBatchGpu()` (both index up to `descs.size()` / `params.descCount`). | Treat `cfg.maxDescriptors` as a host-side GPU buffer pre-allocation / asset budget limit when reserving descriptor `MTLBuffer`s. |
| **3** | **StratifiedInterior** ([StratifiedInterior.hpp:23-25,71-121](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/StratifiedInterior.hpp#L23-L25)) | `default_boundary_noise_amp_mm` (`0.35`), `default_boundary_noise_freq_inv_mm` (`0.08`), and `max_profiles` (`512`) are parsed in `StratifiedInteriorConfig`, whereas all three canonical builders (`makeMasonryWallStratifiedProfile`, `makeRustedSteelStratifiedProfile`, `makeCharredTimberStratifiedProfile`) default `boundaryNoiseAmpMm = 0.0f` and hardcode per-archetype frequencies (`0.08 / 0.15 / 0.06`), and batch evaluators do not cap against `maxProfiles`. | Explicitly pass `cfg.defaultBoundaryNoiseAmpMm` to canonical builders when organic wavy fracture seams are desired (default `0.0f` keeps unit-test depth transitions deterministic). |
| **4** | **ThermomechanicalPhase** ([ThermomechanicalPhase.h:68](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.h#L68), [ThermomechanicalPhase.hpp:64,104-192](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.hpp#L64)) | `max_elements` (`65536`) is parsed and validated in `ThermomechanicalPhaseConfig` (`[64, 4194304]`), but **not enforced** by `stepThermoPhaseBatchCpu()`. Furthermore, `ThermoClassCombustibleTextile = 3u` is implemented in `stepThermoPhaseElement()`, but **no canonical `make*TextileThermoDesc()` builder** exists in `ThermomechanicalPhase.hpp`. | Use `cfg.maxElements` to size resident GPU `MTLBuffer`s. For burning cloth/tapestries, clone `makeTimberThermoDesc(cfg)` and set `materialClass = ThermoClassCombustibleTextile` with thinner `arealHeatCapacityJm2K` (e.g., `600–1200 J/(m²·K)`). |
| **5** | **InverseBrdfFitter** ([InverseBrdfFitter.hpp:187,190-283,877](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/InverseBrdfFitter.hpp#L187-L283)) | The header comment at line 187 mentions `+ Kulla-Conty compensation`, while `evaluateOrraBrdfRgb()` implements single-scatter anisotropic GGX + Lambert diffuse + Charlie sheen + dielectric clearcoat + Belcour thin-film (`filmIor = 1.65`) **without** a Kulla-Conty multiscatter term. Additionally, `fitPrecomputed()` gates `energyConserved` at `<= 1.005f` (quadrature tolerance on an `8×16` grid), whereas `SubstrateMaterial`'s White-Furnace gate requires `<= 1.000`. | When importing a `FittedOrraMaterial` into `SubstrateMaterial`, run the full `SubstrateMaterial` White-Furnace auditor (`maxE <= 1.000`) after converting parameters, especially for high-roughness high-albedo fitted dielectrics or heavy sheen fabrics. |

### 10.2 Production Troubleshooting Playbook

| Observed Symptom | Root Cause in Source Code | Exact Diagnostic & Fix |
| :--- | :--- | :--- |
| **Metal armor / gate never develops rust in `WeatheringField`** | Either (a) `baseDesc.reactivityOxidation <= 0.01f` (e.g., `kSubstrateGold`), (b) `ctx.elapsedExposureHours == 0`, or (c) `st.oxide.kind == kOxidePaintCoat` (intact paint blocks oxidation at `WeatheringField.h:299`). | Verify `basePresetId` is a reactive metal (`Iron`, `Steel`, `Copper`, `Bronze`), supply `elapsedExposureHours > 0`, and either leave `oxide.kind == kOxideNone` or score paint with `impactScratch01` to expose substrate. |
| **Rain film overwrites or fails to overwrite `LiquidFilmSlab`** | `WeatheringField.h:276` intentionally skips rain film writes when `st.liquid.kind == kLiquidOilSlick` to preserve authored oil slicks. | Clear `st.liquid.kind = kLiquidNone` before calling `evolveWeatheringStack()` if an oil slick has been washed away or burned off (`T > 550 K` in `ThermomechanicalPhase`). |
| **`WeatheringFieldEngine::evaluateBatchGpu()` silently truncates batches `> maxGpuSurfaces`** | Both `cfg.allowUnboundedGpuGrowth == false` AND `cfg.maxGpuSurfaces > 0` prevent `ensureGpuSurfaceCapacity()` from growing buffers (`WeatheringField.hpp:336-340`), clamping `n = min(contexts.size(), gpuMaxSurfaces_)`. | Keep `allow_unbounded_gpu_growth: true` (default) or pre-call `ensureGpuSurfaceCapacity(requiredCount)` before frame dispatch. |
| **Moiré shimmer appears on custom `ProceduralMicrostructure` at medium distance** | `closeThresholdUm` or `farThresholdTenthsMm` in `packedLodBounds` was packed with `farMm <= 4 * closeMm`, or caller passed `pixelFootprintMm` in **meters** instead of **millimeters** (making `pMm` 1000× too small, defeating Gaussian bandlimiting). | Always convert world-space pixel footprint from meters to millimeters (`footprintMm = footprintM * 1000.f`) before filling `uvFootprintDesc.z`. Verify `closeFootprintMm < farFootprintMm / 4`. |
| **Porous brick shows `0.0` Washburn moisture saturation even after long rain in `StratifiedInterior`** | Outer stratum (`strata[0]`) has `sorptivityMmRootS <= 1e-6` or `porosity == 0` (e.g. intact enamel paint), triggering `blocked = true` (`StratifiedInterior.h:308-311`). | Expected physical barrier behavior! To model moisture seeping through cracked paint or a gouged wall, query exposed depth starting past the impermeable layer or raise damaged outer stratum porosity/sorptivity. |
| **Steel blade jumps past temper colors straight to gray without straw/violet/blue** | Large `dtS` or huge heat flux jumped `oxideNm` past `46..84 nm` in a single step, OR `oxideNm` exceeded `450..950 nm` where `coherence = 1 - smoothstep(450, 950, filmThicknessNm)` washes interference into incoherent gray (`ThermomechanicalPhase.h:417`). | Keep forge heating steps `<= 0.25 s` so Wagner-Arrhenius growth resolves the `46 / 72 / 84 nm` temper bands smoothly; clamp or inspect `unpackOxideNm(state)`. |
| **Black ice never drops friction to `0.08` even when `ambientTempK < 273.15 K`** | Either (a) surface started completely dry (`wetnessQ == 0` and `rainFlux == 0`, so `frostMm` remains `0`), or (b) `dtS` × cooling flux has not yet extracted enough latent heat ($334\,\text{kJ/kg}$) to grow `frostMm > 0.25 mm` (`iceCover = smoothstep(0.03, 0.25, frostMm)`). | Confirm `unpackWetness01(state) > 0` before freeze, and verify cooling duration extracts `wetness * refLiquidFilmMm * 334000 J/m²` (for `0.50 mm` film at `hConv = 70 W/(m²·K)` and `ΔT = 18 K`, plateau lasts ~`130 s`). |
| **`InverseBrdfFitter` fails `RMSE < 0.002` on iridescent / soap-film / tempered-oxide measured data** | `enable_thin_film_search` is `false`, or Stage 2 already dipped below `2 * target_rmse`, bypassing Stage 3 thin-film search (`InverseBrdfFitter.hpp:851`). | Set `enable_thin_film_search: true` and lower `target_rmse` (e.g., `0.0005`) if subtle thin-film iridescence must be probed in Stage 3. |
| **CPU ↔ GPU parity mismatch on Metal Frontier kernels** | Metal shader was compiled with `-ffast-math` instead of `-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast`, breaking `exp()` / `erfc()` / complex Airy division clamping near poles. | Always compile all Frontier `.metal` shaders with `-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror` and validate via `tests/FrontierMaterials2030Test.mm`. |

---

## 11. Complete Reference Appendices: Full ABI Field Maps, Spectral Quadrature Tables & Metal Dispatch Blueprints

### 11.1 Complete Byte-Offset Map: `WeatheringEnvironment` (`96 B`)

Verified verbatim against [WeatheringField.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/WeatheringField.h#L69-L124):

| Offset | Field (`float`) | Default Value | Physical Units / Semantics | Consumed By Mechanism |
| :---: | :--- | :---: | :--- | :--- |
| `0x00` | `rainIntensityMmHr` | `4.5f` | Rainfall rate ($\text{mm/hr}$); normalized by `/ 8.0` | Mech 4 (Runoff/Film), Mech 5 (Oxidation) |
| `0x04` | `ambientTempK` | `286.15f` | Ambient air temperature ($\text{K}$; $13^\circ\text{C}$) | Mech 6 (Moss/Snow), Mech 7 (Frost/Rime) |
| `0x08` | `relativeHumidity01` | `0.72f` | Relative humidity `[0..1]` | Mech 4 (Dampness), Mech 5 (Oxidation), Mech 7 (Rime) |
| `0x0C` | `salinityGkg` | `0.5f` | Base salinity ($\text{g/kg}$); floored by biome (`18.0`/`4.5`) | Mech 4 (`> 4` → Brine), Mech 5 (Rust), Mech 7 (Frost) |
| `0x10` | `snowfallRateMmHr` | `0.0f` | Snowfall rate ($\text{mm/hr}$ SWE equivalent) | Mech 6 (Snow deposit priority 2) |
| `0x14` | `windSpeedMps` | `4.0f` | Wind speed ($\text{m/s}$) | Parsed in config; external $h_{\text{conv}}$ driver (§10.1) |
| `0x18` | `stormDurationSec` | `1800.0f` | Active storm / contact duration ($\text{s}$, 30 min) | Mech 4 (`contactSeconds`), Mech 6 (`snowThickMm`) |
| `0x1C` | `runoffFilmGainMm` | `0.85f` | Peak liquid runoff film scaling ($\text{mm}$) | Mech 4 (`runoffFilmMm`) |
| `0x20` | `runoffStreakContrast` | `0.35f` | Wall vertical streak amplitude `[0..1]` | Mech 4 (`streakGain`) |
| `0x24` | `mossGrowthTauHours` | `180.0f` | Exponential moss growth time constant ($\text{h}$) | Mech 6 (`mossTime`) |
| `0x28` | `mossMaxThicknessMm` | `6.5f` | Asymptotic moss/lichen mat thickness ($\text{mm}$) | Mech 6 (`mossThickMm`) |
| `0x2C` | `mossSunInhibition` | `0.88f` | Direct-sun inhibition factor `[0..1]` | Mech 6 (`shadeFactor`) |
| `0x30` | `uvBleachTauHours` | `1200.0f` | Exponential UV pigment chalking time constant ($\text{h}$) | Mech 3 (`uvTime`) |
| `0x34` | `uvMaxBleach01` | `0.65f` | Maximum UV bleaching cap `[0..1]` | Mech 3 (`uvBleach`) |
| `0x38` | `oxidationTauHours` | `240.0f` | Exponential ferrous oxidation time constant ($\text{h}$) | Mech 5 (`oxTime`) |
| `0x3C` | `oxidationMaxThicknessUm` | `140.0f` | Peak rust crust thickness ($\mu\text{m}$) | Mech 5 (`oxUm`) |
| `0x40` | `maritimeSalinityBoost` | `2.4f` | Salinity corrosion multiplier at `18 g/kg` | Mech 5 (`salFactor`) |
| `0x44` | `wearPolishRoughnessReduction` | `0.45f` | Foot-traffic wear scaling (normalized `/ 0.45`) | Mech 2 (`st.base.wear01`) |
| `0x48` | `wearDepositScrubStrength` | `0.92f` | Fraction of loose deposits scrubbed at `traffic=1` | Mech 6 (`scrubKeep`), Mech 7 (`rimeAuto`) |
| `0x4C` | `charOnsetTempK` | `510.0f` | Thermal char onset floor ($\text{K}$) | Mech 1 (`charStart`) |
| `0x50` | `charFullTempK` | `760.0f` | Full char/soot saturation temperature ($\text{K}$) | Mech 1 (`charEnd`) |
| `0x54` | `sootMaxThicknessMm` | `3.0f` | Maximum thermal soot deposit thickness ($\text{mm}$) | Mech 6 (`sootThickMm`) |
| `0x58` | `scratchPatinaCarveGain` | `1.0f` | Multiplier on `LocationContext::impactScratch01` | Mech 2 (`st.base.scratch01`), Mech 4 (film break) |
| `0x5C` | `reserved` | `0.0f` | Explicit 16-byte struct-tail alignment pad | Zero-initialized |

### 11.2 Complete Byte-Offset Map: `ThermoMaterialDesc` (`96 B`)

Verified verbatim against [ThermomechanicalPhase.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.h#L87-L113):

| Offset | Field | Type | Physical Units & Equations Consuming Field |
| :---: | :--- | :---: | :--- |
| `0x00` | `materialClass` | `uint32_t` | `ThermoMaterialClass` (`0=MetalSteel`, `1=StoneMasonry`, `2=CombustibleTimber`, `3=CombustibleTextile`) |
| `0x04` | `arealHeatCapacityJm2K` | `float` | Effective surface slice $\rho\,c_p\,t_{\text{eff}}$ ($\text{J/(m}^2\cdot\text{K)}$; clamped `>= 200`) |
| `0x08` | `thermalConductivityWmK` | `float` | Base thermal conductivity $k$ ($\text{W/(m}\cdot\text{K)}$); multiplied by `1 - 0.72 * char01` |
| `0x0C` | `emissivity` | `float` | Radiative greybody emissivity $\epsilon \in [0.05, 0.98]$ (Stefan-Boltzmann + Planck glow) |
| `0x10` | `baseYieldStressPa` | `float` | Reference yield stress $\sigma_{y0}$ at `293.15 K` ($\text{Pa}$) |
| `0x14` | `meltTempK` | `float` | Johnson-Cook melting temperature $T_{\text{melt}}$ ($\text{K}$) |
| `0x18` | `jcThermalExponent` | `float` | Johnson-Cook thermal softening exponent $m$ (clamped `>= 0.25`) |
| `0x1C` | `baseBrittleness01` | `float` | Ambient baseline fracture brittleness `[0..1]` |
| `0x20` | `dryFriction` | `float` | Baseline dry Coulomb friction coefficient $\mu_{\text{dry}}$ |
| `0x24` | `wetFriction` | `float` | Liquid-film wet Coulomb friction coefficient $\mu_{\text{wet}}$ |
| `0x28` | `baseRoughness` | `float` | Baseline dry microfacet roughness |
| `0x2C` | `ignitionTempK` | `float` | Combustible pyrolysis onset temperature ($\text{K}$) |
| `0x30` | `oxidePreExpNm2S` | `float` | Wagner parabolic oxidation pre-exponential $A_{\text{ox}}$ ($\text{nm}^2/\text{s}$) |
| `0x34` | `oxideActivationK` | `float` | Arrhenius activation temperature $E_a / R$ ($\text{K}$) |
| `0x38` | `pyrolysisRatePerS` | `float` | Peak pyrolysis charring progression rate ($\text{s}^{-1}$) |
| `0x3C` | `substrateIorN` | `float` | Complex substrate real refractive index $n_3$ |
| `0x40` | `substrateIorK` | `float` | Complex substrate extinction coefficient $k_3$ (`0` for dielectrics) |
| `0x44` | `oxideFilmIor` | `float` | Thin-film oxide dielectric refractive index $n_2$ (`2.35` for steel oxide) |
| `0x48` | `refLiquidFilmMm` | `float` | Water film thickness at `wetness == 1.0` ($\text{mm}$; `refFilmMass = max(0.05, mm * 1.0)`) |
| `0x4C` | `blackIceFriction` | `float` | Smooth frozen black-ice dynamic friction (`0.08`) |
| `0x50` | `blackIceRoughness` | `float` | Smooth frozen black-ice microfacet roughness (`0.05`) |
| `0x54` | `incandescenceMinK` | `float` | Visible blackbody onset threshold (`750.0 K`, smoothstep ramp over `+25 K`) |
| `0x58` | `austenitizeTempK` | `float` | Critical steel austenitization temperature for martensite quench (`820.0 K`) |
| `0x5C` | `criticalQuenchRateKPerS` | `float` | Minimum cooling rate ($-\text{d}T/\text{d}t$) required to trigger martensitic hardening (`25.0 K/s`) |

### 11.3 Exact Spectral Quadrature Tables (Planck CIE 1931 & Belcour/Airy)

#### A. 8-Band CIE 1931 2° Color Matching Quadrature (`evaluatePlanckBlackbodyRgb`)
Verified verbatim from [ThermomechanicalPhase.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.h#L368-L399) ($\Delta\lambda = 40\,\text{nm}$, $c_2 = 1.43877688 \times 10^7\,\text{nm}\cdot\text{K}$):

| Band Index | Wavelength $\lambda$ (`nm`) | $\bar{x}(\lambda)$ | $\bar{y}(\lambda)$ | $\bar{z}(\lambda)$ | Spectral Role |
| :---: | :---: | :---: | :---: | :---: | :--- |
| `0` | `415 nm` | `0.0776` | `0.0022` | `0.3713` | Deep violet (> 2000 K white-hot tail) |
| `1` | `455 nm` | `0.3187` | `0.0480` | `1.7441` | Peak blue CIE Z response |
| `2` | `495 nm` | `0.0147` | `0.2586` | `0.3533` | Cyan-blue crossover |
| `3` | `535 nm` | `0.2257` | `0.9149` | `0.0298` | Peak green photopic Y |
| `4` | `575 nm` | `0.8425` | `0.9154` | `0.0018` | Yellow-orange forge glow (~1400–1700 K) |
| `5` | `615 nm` | `0.9384` | `0.4412` | `0.0002` | Peak orange-red forge glow (~1100–1300 K) |
| `6` | `655 nm` | `0.2187` | `0.0816` | `0.0000` | Deep cherry-red onset (~800–1000 K) |
| `7` | `695 nm` | `0.0158` | `0.0057` | `0.0000` | Near-IR dark red onset (~750–820 K) |

CIE XYZ → linear Rec.709 / sRGB matrix (clamped `>= 0` per channel):
$$R = 3.2406 X - 1.5372 Y - 0.4986 Z, \quad G = -0.9689 X + 1.8758 Y + 0.0415 Z, \quad B = 0.0557 X - 0.2040 Y + 1.0570 Z$$

#### B. 6-Band White-Balanced Belcour/Airy Spectral Quadrature (`evaluateBelcourThinFilmRgb`)
Verified verbatim from [ThermomechanicalPhase.h](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.h#L411-L415) (note each channel sums cleanly to `1.00`):

| Band Index | Wavelength $\lambda$ (`nm`) | $w_R$ | $w_G$ | $w_B$ |
| :---: | :---: | :---: | :---: | :---: |
| `0` | `445 nm` | `+0.06` | `-0.04` | `+0.62` |
| `1` | `485 nm` | `-0.05` | `+0.14` | `+0.39` |
| `2` | `525 nm` | `-0.04` | `+0.44` | `+0.03` |
| `3` | `565 nm` | `+0.22` | `+0.39` | `-0.02` |
| `4` | `605 nm` | `+0.48` | `+0.09` | `-0.01` |
| `5` | `645 nm` | `+0.33` | `-0.02` | `-0.01` |
| **Sum** | **White-Balanced Check** | **`1.00`** | **`1.00`** | **`1.00`** |

#### C. Steel Oxide Thin-Film Temper Color Progression (`n2 = 2.35`, `n3 = 2.50`, `k3 = 3.40`, `cosTheta = 1.0`)

```mermaid
xychart-beta
    title "Forged Steel Airy Thin-Film Dominance Across Temper Oxide Thickness (nm)"
    x-axis ["0 nm (Bare)", "25 nm (Pale)", "46 nm (Straw 220C)", "60 nm (Bronze)", "72 nm (Violet 275C)", "84 nm (Blue 305C)", "110 nm (Pale Blue)"]
    y-axis "Normalized Relative Reflectance Band" 0 --> 1.0
    line [0.58, 0.44, 0.34, 0.22, 0.25, 0.08, 0.28]
    line [0.58, 0.38, 0.21, 0.10, 0.06, 0.24, 0.48]
    line [0.58, 0.26, 0.08, 0.18, 0.36, 0.46, 0.42]
```

*(Series order top-to-bottom: Red channel, Green channel, Blue channel — demonstrating `46 nm` straw `R > G > B`, `72 nm` violet destructive green dip `R > 2G && B > 2G`, and `84 nm` cornflower blue `B > G > R`, exactly matching the `require()` proofs in `FrontierMaterials2030Test.mm:613-621`.)*

### 11.4 Complete 14-Parameter Optimizer Table (`InverseBrdfFitter`)

Verified verbatim from [InverseBrdfFitter.hpp](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/InverseBrdfFitter.hpp#L412-L429,L546,L706,L775-L802):

| Index `k` | Parameter | `kMinBounds` | `kMaxBounds` | Finite-Diff $\Delta$ | Max LM Step | Stage 1–2 Active | `hMetal` Seed | `hCoated` Seed | `hVelvet` Seed |
| :---: | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `0` | `baseColor[0]` (R) | `0.00` | `0.98` | `finiteDiffStep` (`1e-4`) | `0.35` | Yes | `0.02` | `estDiff[0]` | `estDiff[0]` |
| `1` | `baseColor[1]` (G) | `0.00` | `0.98` | `1e-4` | `0.35` | Yes | `0.02` | `estDiff[1]` | `estDiff[1]` |
| `2` | `baseColor[2]` (B) | `0.00` | `0.98` | `1e-4` | `0.35` | Yes | `0.02` | `estDiff[2]` | `estDiff[2]` |
| `3` | `f0[0]` (R) | `0.01` | `0.99` | `1e-4` | `0.35` | Yes | `peakNorm[0]` | `0.04` | `0.04` |
| `4` | `f0[1]` (G) | `0.01` | `0.99` | `1e-4` | `0.35` | Yes | `peakNorm[1]` | `0.04` | `0.04` |
| `5` | `f0[2]` (B) | `0.01` | `0.99` | `1e-4` | `0.35` | Yes | `peakNorm[2]` | `0.04` | `0.04` |
| `6` | `roughnessX` | `0.02` | `1.00` | `1e-4` | `0.35` | Yes | `0.22` | `0.55` | `0.45` |
| `7` | `roughnessY` | `0.02` | `1.00` | `1e-4` | `0.35` | Yes | `0.38` | `0.55` | `0.45` |
| `8` | `metallic` | `0.00` | `1.00` | `1e-4` | `0.35` | Yes | `0.96` | `0.00` | `0.00` |
| `9` | `clearcoat` | `0.00` | `1.00` | `1e-4` | `0.35` | Yes | `0.00` | `0.70` | `0.00` |
| `10` | `clearcoatRoughness` | `0.02` | `0.60` | `1e-4` | `0.35` | Yes | `0.12` | `0.10` | `0.15` |
| `11` | `thinFilmNm` | `0.00` | `800.0` | **`2.0 nm`** | **`80.0 nm`** | **Stage 3 only** | `0.00` | `0.00` | `0.00` |
| `12` | `sheen` | `0.00` | `1.00` | `1e-4` | `0.35` | Yes | `0.00` | `0.00` | `0.75` |
| `13` | `sheenRoughness` | `0.05` | `1.00` | `1e-4` | `0.35` | Yes | `0.35` | `0.35` | `0.35` |

### 11.5 Complete Metal GPU Kernel Dispatch Blueprint (All 4 Kernels)

Every Frontier & Weathering GPU kernel follows the identical Apple Silicon Unified Memory (`MTLResourceStorageModeShared`) zero-copy dispatch pattern verified in `FrontierMaterials2030Test.mm`:

```objc
// Compile options required for exact CPU <-> Metal GPU parity across all Frontier shaders:
MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
opts.mathMode = MTLMathModeSafe;                    // Matches -fmetal-math-mode=safe
opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;

// Dispatch pattern for stepThermoPhaseBatchGpu (128 B/element in-place update):
id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
enc.label = @"Frontier.ThermomechanicalPhase.StepBatch";
[enc setComputePipelineState:thermoPipe];
[enc setBuffer:bStates   offset:0 atIndex:0]; // device ThermoPhaseState*      (16 B * N, R/W)
[enc setBuffer:bMats     offset:0 atIndex:1]; // const device ThermoMaterialDesc* (96 B * M)
[enc setBuffer:bForcings offset:0 atIndex:2]; // const device ThermoEnvForcing*   (32 B * N)
[enc setBuffer:bOutputs  offset:0 atIndex:3]; // device ThermoCoupledOutput*      (64 B * N)
[enc setBytes:&params length:sizeof(ThermoBatchParams) atIndex:4]; // 32 B inline
const NSUInteger tg = std::min<NSUInteger>( 256u, thermoPipe.maxTotalThreadsPerThreadgroup );
[enc dispatchThreads:MTLSizeMake( params.elementCount, 1, 1 )
    threadsPerThreadgroup:MTLSizeMake( tg, 1, 1 )];
[enc endEncoding];
```

| Kernel Entry Point | Source `.metal` File | Buffer Bindings `[[buffer(N)]]` | Recommended Threadgroup |
| :--- | :--- | :--- | :---: |
| `weatheringEvolveBatchKernel` | [WeatheringField.metal](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/WeatheringField.metal#L21-L41) | `(0)=WeatheringBatchUniforms`, `(1)=LocationContext*`, `(2)=SubstrateStack*`, `(3)=GpuMaterialRecord*`, `(4)=SubstrateStack* out` | `min(cfg.gpuThreadgroupSize, maxTG)` (`256`) |
| `evaluateMicrostructureBatchGpu` | [ProceduralMicrostructure.metal](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ProceduralMicrostructure.metal#L12-L28) | `(0)=MicrostructureDesc*`, `(1)=MicrostructureSampleInput*`, `(2)=MicrostructureEval*`, `(3)=MicrostructureBatchParams` | `min(256, maxTG)` |
| `evaluateStratifiedBatchGpu` | [StratifiedInterior.metal](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/StratifiedInterior.metal#L12-L30) | `(0)=StratifiedMaterialProfile*`, `(1)=StratifiedSampleInput*`, `(2)=StratifiedInteriorEval*`, `(3)=StratifiedBatchParams` | `min(256, maxTG)` |
| `stepThermoPhaseBatchGpu` | [ThermomechanicalPhase.metal](file:///Users/adalundhe/Projects/aliceslop/OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.metal#L12-L31) | `(0)=ThermoPhaseState* (R/W)`, `(1)=ThermoMaterialDesc*`, `(2)=ThermoEnvForcing*`, `(3)=ThermoCoupledOutput*`, `(4)=ThermoBatchParams` | `min(256, maxTG)` |
