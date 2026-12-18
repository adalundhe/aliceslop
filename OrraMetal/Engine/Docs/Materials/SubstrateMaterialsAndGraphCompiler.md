# OrraMetal Studio Reference Manual — Default Multi-Layer Physical Substrate, Energy-Conserving BRDF & Native Metal Material Graph Compiler

**Subsystem Scope:** `Engine/Materials/SubstrateMaterial.h` · `Engine/Materials/SubstrateMaterial.hpp` · `Engine/Materials/SubstrateMaterial.metal` · `Engine/Config/Materials/substrate_material_config.json` · `tests/SubstrateMaterialsTest.mm`
**Namespace:** `engine::materials` (helpers in `sub_detail`, `brdf_detail`)
**Config Key (`ConfigRegistry`):** `registry.loadEngine<SubstrateMaterialConfig>("Materials/SubstrateMaterial")` → slot key `"Engine/Materials/SubstrateMaterial"`
**Default Status:** **DEFAULT-ON (`enabled_by_default: true`)** across Rendering, Reflections, Lighting, Physics, Acoustics, Destruction, and AI.

---

## Table of Contents

1. [Executive Architecture: Why `SubstrateMaterial` Is Default-On](#1-executive-architecture-why-substratematerial-is-default-on)
2. [Visual Pipeline, Decision Trees & State Lifecycles](#2-visual-pipeline-decision-trees--state-lifecycles)
3. [Byte-Exact Shared CPU ↔ Metal ABI & Quantization Contracts](#3-byte-exact-shared-cpu--metal-abi--quantization-contracts)
4. [Complete 16 Calibrated Real-World Physical Presets & Enumerations](#4-complete-16-calibrated-real-world-physical-presets--enumerations)
5. [5-Layer Coupled Multi-Physics Evaluator (`evaluateSubstrateStack`)](#5-5-layer-coupled-multi-physics-evaluator-evaluatesubstratestack)
6. [Reciprocal Energy-Conserving Multi-Lobe BRDF, Airy Thin-Film & Precomputed LUTs](#6-reciprocal-energy-conserving-multi-lobe-brdf-airy-thin-film--precomputed-luts)
7. [Automated CPU + Metal GPU White-Furnace Energy-Conservation Gate](#7-automated-cpu--metal-gpu-white-furnace-energy-conservation-gate)
8. [`MaterialGraphCompiler`: Native MSL Emitter, Bytecode Register VM & Recursive OSL Rejection](#8-materialgraphcompiler-native-msl-emitter-bytecode-register-vm--recursive-osl-rejection)
9. [Metal Compute Kernels, Dynamic CPU/GPU Tables & Complete API Reference](#9-metal-compute-kernels-dynamic-cpugpu-tables--complete-api-reference)
10. [Strict JSON Configuration Schema (`substrate_material_config.json`)](#10-strict-json-configuration-schema-substrate_material_configjson)
11. [Apple M5 Max Performance Roofline & Memory Scorecard vs. UE 5.9](#11-apple-m5-max-performance-roofline--memory-scorecard-vs-ue-59)
12. [Custom Material Graph Authoring Cookbook](#12-custom-material-graph-authoring-cookbook)
13. [Audit Notes: Verified Header, Emitter & Config Nuances](#13-audit-notes-verified-header-emitter--config-nuances)
14. [Troubleshooting & Diagnostic Runbook](#14-troubleshooting--diagnostic-runbook)
15. [Complete Oxide & Deposit Multi-Physics Calibration Tables & 8-Band ISO-3382 Acoustics](#15-complete-oxide--deposit-multi-physics-calibration-tables--8-band-iso-3382-acoustics)
16. [Exact Precomputed Energy-Conservation LUT Tables & Grazing Accuracy Derivation](#16-exact-precomputed-energy-conservation-lut-tables--grazing-accuracy-derivation)
17. [Native Metal Shader Emission Reference & DCC/Blender OSL-Free Export Mapping](#17-native-metal-shader-emission-reference--dccblender-osl-free-export-mapping)
18. [Downstream Consumer Integration: `ClusteredPBR`, `HybridReflections`, `VoxelIrradiance` GI, Physics & Audio](#18-downstream-consumer-integration-clusteredpbr-hybridreflections-voxelirradiance-gi-physics--audio)
19. [Complete Function, Helper & Class Method Reference (`SubstrateMaterial.{h,hpp}`)](#19-complete-function-helper--class-method-reference-substratematerialhhpp)
20. [Automated Verification Matrix (`tests/SubstrateMaterialsTest.mm` Suites 0–6)](#20-automated-verification-matrix-testssubstratematerialstestmm-suites-06)
21. [Complete `EvaluatedSubstrate` Field Contract & Output Clamp Invariants](#21-complete-evaluatedsubstrate-field-contract--output-clamp-invariants)
22. [Bytecode VM vs. Emitted Native MSL Opcode-by-Opcode Semantics](#22-bytecode-vm-vs-emitted-native-msl-opcode-by-opcode-semantics)
23. [Portable Safe-Math (`sub_detail`) & Complex Fresnel (`brdf_detail`) Parity Specification](#23-portable-safe-math-sub_detail--complex-fresnel-brdf_detail-parity-specification)
24. [Class Architecture & Unified Memory Scaling Playbook (1K → 1M Surfaces)](#24-class-architecture--unified-memory-scaling-playbook-1k--1m-surfaces)
25. [Production Wiring Playbook, Authored `SubstrateStack` Gallery & JSON Override Recipes](#25-production-wiring-playbook-authored-substratestack-gallery--json-override-recipes)

---

## 1. Executive Architecture: Why `SubstrateMaterial` Is Default-On

In traditional engines (including Unreal Engine 5.9's `UMaterialInstanceDynamic` + `UPhysicalMaterial` + `FSubstrateData`), optical shaders, rigid-body friction tables, fracture toughness, electrical conductivity, thermal heat transfer, and acoustic absorption live in separate, uncoupled assets totaling **1,024–1,632+ bytes per material instance**. Rain darkening a stone wall does not lower Coulomb friction, raise surface electrical conductivity, or seal 8 kHz acoustic micro-pores unless gameplay code manually hacks four separate systems.

OrraMetal makes `SubstrateMaterial` **DEFAULT-ON (`enabled_by_default: true`)** so that every surface in the engine derives optical, mechanical, thermal, electrical, and 8-band ISO-3382 acoustic behavior from **one physical 5-slab stack** (`SubstrateStack`, **128 bytes** = 1 Apple Silicon cache line) evaluated into **one bindless GPU/CPU record** (`GpuMaterialRecord`, **64 bytes** = 2 records per cache line):

| Architectural Pillar | Concrete Specification | Verified Source / Result |
| :--- | :--- | :--- |
| **Default-On Unified Authority** | `substrate_material_config.json` enforces `"enabled_by_default": true` (verified at startup in `SubstrateMaterialsTest.mm:183`). Zero legacy non-substrate material path. | `substrate_material_config.json:3`; `SubstrateMaterial.hpp:53` |
| **5-Slab Physical Layer Stack** | `SubstrateStack` (**128 B**): (1) `BaseSubstrateSlab` (32 B) → (2) `OxideOrPatinaSlab` (32 B) → (3) `DepositSlab` (16 B) → (4) `LiquidFilmSlab` (24 B) → (5) `FrostCrustSlab` (24 B). | `SubstrateMaterial.h:1012-1067` |
| **64-Byte Bindless Multi-Physics Record** | `GpuMaterialRecord` (**64 B**) packs full multi-lobe optical BRDF (albedo, roughness, F0, metallic, clearcoat, sheen, SSS, anisotropy, Airy thin-film nm/IOR, flags) **plus** friction, restitution, log10 fracture toughness, porosity, log10 electrical & thermal conductivity, temperature, wetness, 8-band ISO-3382 acoustic absorption (63 Hz–8 kHz), log10 impedance, frost, char, and deposit thickness. | `SubstrateMaterial.h:1126-1160` (`4.00 MiB` for 65,536 surfaces = **16.0×–25.5× less memory than UE 5.9**) |
| **Provable Energy Conservation** | Reciprocal height-correlated anisotropic Smith GGX + Kulla-Conty multiscattering (`33×17` sqrt-warped LUTs), OpenPBR/Estevez-Kulla Charlie sheen (`17`-entry LUT), exact complex-amplitude Airy wave-optics thin-film interference with constructive upper bound, and convex crystalline frost glints. Verified automatically on CPU + GPU via White-Furnace gate (`maxE = 0.99751 <= 1.000`, `minRad >= 0.0`). | `SubstrateMaterial.h:265-434, 1915-2396`; `SubstrateMaterial.hpp:609-864` |
| **Native Metal Graph Compiler + Strict OSL Rejection** | `MaterialGraphCompiler` validates & flattens arbitrarily nested `SubgraphGroup` DAGs into **both** 32 B GPU bytecode and standalone `-Werror`-clean Metal Shading Language (MSL) kernels (dynamically sized up to `256` registers & `65,536` ops), while **unconditionally rejecting `ShaderNodeScript` / `.osl` nodes at any nesting depth** (tested 3 levels deep). | `SubstrateMaterial.hpp:180-604`; `SubstrateMaterialsTest.mm:643-921` |
| **Roofline-Saturating M5 Max Speed** | 65,536 full 5-layer multi-physics stack evaluations execute on the 40-core M5 Max GPU in **27.1 µs** (**464.6 GB/s** effective bandwidth = **85.1%** of the 546 GB/s DRAM peak), with **0 steady-state heap allocations** on both CPU and GPU. | `SubstrateMaterial.metal:26-36`; `SubstrateMaterialsTest.mm:930-1047` |

---

## 2. Visual Pipeline, Decision Trees & State Lifecycles

### 2.1 End-to-End Compilation, Evaluation, White-Furnace Audit & Consumer Dataflow

```mermaid
flowchart LR
    GRAPH["MaterialGraph (Native Nodes + Nested SubgraphGroups)"] --> COMP["MaterialGraphCompiler::compile"]
    COMP --> OSL{"Recursive OSL Gate (ShaderNodeScript / .osl)?"}
    OSL -- "Detected at Any Depth" --> REJ["FAIL: MaterialCompileError::ForbiddenOslNode (Exact Node Path)"]
    OSL -- "Clean Native Graph" --> EMIT_BC["Flat Bytecode (32 B MaterialBytecodeOp[])"]
    OSL -- "Clean Native Graph" --> EMIT_MSL["Native MSL Kernel (evalCompiledGraph_X, <= 256 Regs / 65536 Ops)"]

    PRESET["16 Calibrated Presets (kSubstratePresets[16])"] --> STACK["SubstrateStack (128 B = 1 Cache Line)"]
    EMIT_BC --> STACK
    EMIT_MSL --> STACK
    WTH["WeatheringFieldEngine (LocationContext)"] --> STACK

    STACK --> EVAL["evaluateSubstrateStack (5 Slabs -> Coupled Multi-Physics)"]
    EVAL --> PACK["packGpuMaterialRecord -> GpuMaterialRecord (64 B)"]

    PACK --> WF["White-Furnace Gate (CPU 18T + Metal GPU 3-Strategy MIS)"]
    WF --> GATE{"0 <= E(mu) <= 1.000 & White >= 0.94?"}
    GATE -- "PASS (maxE=0.99751)" --> BIND["Unified Bindless Table (65,536 Mats = 4.00 MiB)"]

    BIND --> PBR["ClusteredPBR & HybridReflections (evaluateSubstrateBrdf)"]
    BIND --> VGI["VoxelIrradiance GI (Albedo & Roughness Bounce)"]
    BIND --> PHYS["Rigid Physics / Cloth / Destruction (mu, e, G_c)"]
    BIND --> AC["Decima Audio (8-Band ISO-3382 + Z_Rayl)"]
    BIND --> ELEC["Thermal & Electrical Gameplay (sigma_e, k_th, T_K)"]
```

### 2.2 Decision Tree: Choosing Presets vs. Direct Stack vs. Bytecode VM vs. Emitted Native MSL

```mermaid
flowchart TD
    START["Authoring or Updating a Surface Material"] --> Q1{"Static or Weathering-Driven Surface Built from 16 Calibrated Bases?"}
    Q1 -- "Yes" --> Q2{"Driven by World Location / Biome / Weather?"}
    Q2 -- "Yes" --> USE_WTH["Feed LocationContext into WeatheringFieldEngine -> SubstrateStack -> GpuMaterialRecord"]
    Q2 -- "No (Authored Static / Parametric)" --> USE_STACK["Construct SubstrateStack via makePresetStack(id) + Set 5 Slabs -> evaluateBatchGpu()"]

    Q1 -- "No (Custom Artist Procedural Node Graph / Blender Export)" --> Q3{"Does Graph Contain Any OSL ShaderNodeScript or .osl Tag?"}
    Q3 -- "Yes" --> FIX_OSL["Replace OSL Nodes with Native SlabLayer / ThinFilm / WashburnWetness / WeatheringMask"]
    Q3 -- "No (Pure Native Nodes)" --> Q4{"Uses <= 16 Registers AND <= 128 Ops AND Needs Runtime Hot-Swap Without Metal Recompile?"}
    Q4 -- "Yes" --> USE_BC["Execute Compiled Bytecode via substrateEvalBytecodeKernel (Zero PSO Recompile)"]
    Q4 -- "No (>16 Regs up to 256, or >128 Ops up to 65,536, or Max GPU Speed)" --> USE_MSL["Compile compiled.metalSource (-Werror) & Dispatch compiledGraphKernel_<Name>"]
```

### 2.3 Top-Layer Physical Phase & Surface Interface State Machine (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> DryBase: BaseSubstrateSlab (wear01, uvBleach01, scratch01)
    DryBase --> OxidizedOrPainted: OxideOrPatinaSlab (coverage01 > 0, thicknessUm > 0)
    OxidizedOrPainted --> DryBase: scratch01 -> 1.0 (Carves Oxide/Paint -> Bare Base)

    DryBase --> Deposited: DepositSlab (Mud / Snow / Dust / Moss / Soot)
    OxidizedOrPainted --> Deposited: DepositSlab
    Deposited --> CharredSurface: frost.thermalChar01 > 0 (Alters Albedo/Rough/Toughness)

    state LiquidAndFrostPhase {
        [*] --> DryAirInterface: liquid.kind == None, rime == 0
        DryAirInterface --> WetWaterFilm: Rainwater/Brine & T > T_freeze + 0.5K
        DryAirInterface --> OilThinFilm: OilSlick & T > 240K (Airy Iridescence)
        DryAirInterface --> RimeHoarfrost: rimeCover01 > 0 & T <= T_freeze + 0.5K

        WetWaterFilm --> SlushTransition: T in [T_freeze - 1.5K, T_freeze + 0.5K]
        SlushTransition --> GlazeBlackIce: T <= T_freeze - 1.5K (mu -> 0.075, Rough -> 0.055, Gc -> 1.8 J/m2)
        GlazeBlackIce --> SlushTransition: Warming (Thaw)
        SlushTransition --> WetWaterFilm: T > T_freeze + 0.5K

        WetWaterFilm --> DryAirInterface: Evaporation / Drying
        OilThinFilm --> DryAirInterface: Cleaned / Scoured
        RimeHoarfrost --> DryAirInterface: Melt / Sublimation
    }

    Deposited --> LiquidAndFrostPhase
    CharredSurface --> LiquidAndFrostPhase
```

### 2.4 Dynamic Table Growth & GPU Execution Sequence (`sequenceDiagram`)

```mermaid
sequenceDiagram
    participant App as Engine / Asset Loader
    participant Comp as MaterialGraphCompiler
    participant Metal as MTLDevice (-Werror)
    participant Gpu as SubstrateMaterialGpuEngine
    participant Audit as White-Furnace Gate

    App->>Comp: compile(MaterialGraph, cfg.compiler)
    Comp->>Comp: validateAndFlatten (Recursive OSL Check + Register/Op Bounds)
    Comp->>Comp: emitNativeMetalSource (Dynamic r[emittedRegCount])
    Comp-->>App: CompiledMaterialGraph (bytecode[] + metalSource)

    App->>Metal: newLibraryWithSource(metalSource, MTLMathModeSafe, fp32=Fast)
    Metal-->>App: id<MTLLibrary> (0 warnings)

    App->>Gpu: evaluateBatchGpu(queue, stacks[65536], outRecords)
    alt stacks.size() > maxSurfaces_ and allowUnboundedTableGrowth
        Gpu->>Gpu: ensureSurfaceCapacity(max(req, maxSurfaces_*2))
    end
    Gpu->>Gpu: Dispatch substrateEvaluateBatchKernel (TG=256)
    Gpu-->>App: 64 B GpuMaterialRecord[65536] (27.1 us, 464.6 GB/s)

    App->>Audit: runWhiteFurnaceAuditGpu(queue)
    Audit->>Gpu: Dispatch substrateWhiteFurnaceKernel (206 cases x 10 angles x 1024 MIS samples)
    Gpu-->>Audit: WhiteFurnaceSampleResult[2060]
    Audit-->>App: WhiteFurnaceAuditReport (passed=true, maxE=0.99751 <= 1.000)
```

---

## 3. Byte-Exact Shared CPU ↔ Metal ABI & Quantization Contracts

All structs in `Engine/Materials/SubstrateMaterial.h` compile identically in C++20 and MSL, guarded by compile-time `static_assert` checks.

### 3.1 `SubstrateStack` (Exact 128 Bytes = 1 Apple Silicon Cache Line)

```text
SubstrateStack (128 B)
===== Layer 1: BaseSubstrateSlab (32 B, offset 0x00..0x1F) =====
0x00 ┌─────────────────┬─────────────────┬─────────────────┬─────────────────┐
     │ presetId (u32)  │ wear01 (f32)    │ uvBleach01 (f32)│ scratch01 (f32) │
0x10 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ albedoTint[0]   │ albedoTint[1]   │ albedoTint[2]   │ roughnessOver.. │
===== Layer 2: OxideOrPatinaSlab (32 B, offset 0x20..0x3F) =====
0x20 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ kind (u32)      │ coverage01 (f32)│ thicknessUm(f32)│ roughness (f32) │
0x30 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ f0 (f32)        │ albedo[0] (f32) │ albedo[1] (f32) │ albedo[2] (f32) │
===== Layer 3: DepositSlab (16 B, offset 0x40..0x4F) =====
0x40 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ kind (u32)      │ coverage01 (f32)│ thicknessMm(f32)│ moisture01 (f32)│
===== Layer 4: LiquidFilmSlab (24 B, offset 0x50..0x67) =====
0x50 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ kind (u32)      │ thicknessMm(f32)│ thinFilmNm (f32)│ ior (f32)       │
0x60 ├─────────────────┼─────────────────┼─────────────────┴─────────────────┤
     │ contactSeconds  │ coverage01 (f32)│ [Layer 5 starts at 0x68]          │
===== Layer 5: FrostCrustSlab (24 B, offset 0x68..0x7F) =====
0x68 │ [continued]     │ [continued]     │ surfaceTempK    │ salinityGkg     │
0x70 ├─────────────────┼─────────────────┼─────────────────┼─────────────────┤
     │ rimeCover01     │ crystalSizeMm   │ thermalChar01   │ reserved (f32)  │
0x80 └─────────────────┴─────────────────┴─────────────────┴─────────────────┘
```

*Cache-line efficiency:* One `SubstrateStack` occupies exactly one 128-byte Apple Silicon L1/L2 cache line (`128 B read + 64 B write = 192 B/surface` in `substrateEvaluateBatchKernel`).

### 3.2 `GpuMaterialRecord` (Exact 64 Bytes = 2 Records per Cache Line)

```text
GpuMaterialRecord (64 B) — Shared Bindless Record for Render, Physics, Thermal, Electrical & Acoustics
===== Half 1: Optical / BRDF / Thin-Film (32 B, offset 0x00..0x1F) =====
0x00 ┌────────┬────────┬────────┬────────┬────────┬────────┬────────┬────────┐
     │albedoR │albedoG │albedoB │rough.. │  f0R   │  f0G   │  f0B   │metallic│
     │ u16[0] │ u16[2] │ u16[4] │ u16[6] │ u16[8] │u16[10] │u16[12] │u16[14] │
0x10 ├────────┼────────┼────────┼────────┼────────┼────────┼────────┼────────┤
     │coatW   │coatRgh │sheenW  │ sssW   │ aniso  │filmNm  │filmIor │flg|pre │
     │u16[16] │u16[18] │u16[20] │u16[22] │u16[24] │u16[26] │u16[28] │u16[30] │
===== Half 2: Mechanical / Thermal / Electrical / 8-Band Acoustic (32 B, offset 0x20..0x3F) =====
0x20 ├────────┼────────┼────────┼────────┼────────┼────────┼────────┼────────┤
     │dynFric │restit  │fracLog │poros   │elecLog │thrmLog │tempK   │wet01   │
     │u16[32] │u16[34] │u16[36] │u16[38] │u16[40] │u16[42] │u16[44] │u16[46] │
0x30 ├────┬───┴┬───┬───┴┬───┬───┴┬───┬───┴────────┼────────┼────────┼────────┤
     │b63 │b125│250│b500│b1k│b2k │b4k│b8k │ zLog  │frost01 │char01  │depMm   │
     │u8×8 [48..55]: 8 ISO-3382 bands     │u16[56]│u16[58] │u16[60] │u16[62] │
0x40 └────────────────────────────────────┴───────┴────────┴────────┴────────┘
```

#### Exact Packing & Quantization Precision Table (`packGpuMaterialRecord` / `unpackGpuMaterialRecord`)

| Field(s) | Storage | Encoding Formula | Physical Range | Max Quantization Step |
| :--- | :---: | :--- | :---: | :---: |
| `albedoR/G/B`, `roughness`, `f0R/G/B`, `metallic`, `clearcoatWeight`, `clearcoatRoughness`, `sheenWeight`, `sssWeight`, `restitution`, `porosity`, `wetness01`, `frostFraction01`, `charFraction01` | `uint16_t` | `UNORM16`: `round(sat(v) * 65535)` | `[0.0, 1.0]` | `1.53 × 10⁻⁵` |
| `anisotropy` | `uint16_t` | Linear `packRange16(v, -1, 1)` | `[-1.0, +1.0]` | `3.05 × 10⁻⁵` |
| `thinFilmThicknessNm` | `uint16_t` | Linear `packRange16(v, 0, 2000)` | `[0, 2000] nm` | `0.0305 nm` |
| `thinFilmIor` | `uint16_t` | Linear `packRange16(v, 1, 3)` | `[1.0, 3.0]` | `3.05 × 10⁻⁵` |
| `flagsAndPreset` | `uint16_t` | `(presetId & 0xFF) \| ((flags & 0xFF) << 8)` | Low 8b preset, High 8b `GpuMaterialFlags` | Exact |
| `dynamicFriction` | `uint16_t` | Linear `packRange16(v, 0, 2)` | `[0.0, 2.0]` | `3.05 × 10⁻⁵` |
| `fractureToughnessLog` | `uint16_t` | `log10` `packLog10_16(v, -1.0, 5.0)` | `[0.1, 100,000] J/m²` | `0.021%` rel |
| `electricalConductivityLog` | `uint16_t` | `log10` `packLog10_16(v, -12.0, 8.0)` | `[10⁻¹², 10⁸] S/m` | `0.070%` rel |
| `thermalConductivityLog` | `uint16_t` | `log10` `packLog10_16(v, -2.0, 2.7)` | `[0.01, ~501.2] W/(m·K)` | `0.017%` rel |
| `surfaceTempK` | `uint16_t` | Linear `packRange16(v, 150, 1500)` | `[150, 1500] K` | `0.0206 K` |
| `acousticAbsorption8[8]` | `uint8_t[8]` | `UNORM8`: `round(sat(v) * 255)` | `[0.0, 1.0]` × 8 ISO bands (`63, 125, 250, 500, 1k, 2k, 4k, 8k Hz`) | `0.0039` |
| `acousticImpedanceLog` | `uint16_t` | `log10` `packLog10_16(v, 3.0, 8.0)` | `[10³, 10⁸] Rayl` | `0.018%` rel |
| `depositThicknessMm` | `uint16_t` | Linear `packRange16(v, 0, 100)` | `[0.0, 100.0] mm` | `0.00153 mm` |

### 3.3 Remaining Shared ABI Struct Sizes (`SubstrateMaterial.h`)

| Struct | Size | Exact Layout / Purpose |
| :--- | :---: | :--- |
| `SubVec3` | **12 B** | Packed `{float x, y, z}` with 4-byte alignment (avoids 16-byte `simd_float3` padding mismatch in packed structs) |
| `BaseSubstrateDesc` | **128 B** | 32 × 4-byte fields describing one calibrated base preset (`kSubstratePresets[16]`) |
| `SubstratePhysicsParams` | **80 B** | 18 physical tuning floats + 2 reserved floats (loaded from `substrate_material_config.json` `physics` block) |
| `WhiteFurnaceSampleResult` | **16 B** | `SubF4 albedoRgbAndMin` (`rgb = E(mu)`, `w = min sample BRDF channel seen`) |
| `MaterialBytecodeOp` | **32 B** | `uint16_t opcode, dstReg, srcA, srcB, srcC, aux; uint32_t flags; float imm[4];` (4 ops per cache line) |
| `MaterialGraphSampleInput` | **48 B** | `SubVec3 worldPosM; float curvature; SubVec3 surfaceNormal; float wetnessHint01, sunExposure01, ambientOcclusion01, drainageFlow01, elapsedHours;` |
| `SubstrateBatchUniforms` | **112 B** | 8 × `uint32_t` dispatch params (`count`, `bytecodeOpCount`, `bytecodeBasePreset`, `whiteFurnaceSamples`, `whiteFurnaceAngles`, 3 reserved) + `SubstratePhysicsParams phys` (80 B) |

---

## 4. Complete 16 Calibrated Real-World Physical Presets & Enumerations

### 4.1 Enumerations (`SubstrateMaterial.h:441-504`)

- **`SubstrateCategory`:** `kSubCategoryDielectric (0)`, `kSubCategoryConductor (1)`, `kSubCategoryTextile (2)`, `kSubCategoryOrganic (3)`, `kSubCategoryGlass (4)`, `kSubCategoryLiquid (5)`.
- **`OxideKind`:** `kOxideNone (0)`, `kOxideRust (1)`, `kOxideVerdigris (2)`, `kOxidePatina (3)`, `kOxideTarnish (4)`, `kOxidePaintCoat (5)`.
- **`DepositKind`:** `kDepositNone (0)`, `kDepositMud (1)`, `kDepositSnow (2)`, `kDepositDust (3)`, `kDepositMossLichen (4)`, `kDepositSootChar (5)`.
- **`LiquidFilmKind`:** `kLiquidNone (0)`, `kLiquidRainwater (1)`, `kLiquidOilSlick (2)`, `kLiquidBrine (3)`.
- **`GpuMaterialFlags` (8-bit field packed into high byte of `flagsAndPreset`):**
  - `kGpuMatFlagConductor (1<<0)`: `metallic > 0.5`
  - `kGpuMatFlagWetFilm (1<<1)`: liquid water/brine film active (`effLiquidCov > 1e-4`)
  - `kGpuMatFlagOilThinFilm (1<<2)`: oil thin-film interference active
  - `kGpuMatFlagFrosted (1<<3)`: glaze or rime frost active (`frost01 > 1e-4`)
  - `kGpuMatFlagCharred (1<<4)`: thermal char damage active (`thermalChar01 > 1e-4`)
  - `kGpuMatFlagSubsurface (1<<5)`: `sss > 0.05`
  - `kGpuMatFlagGlass (1<<6)`: `baseDesc.category == kSubCategoryGlass`
  - `kGpuMatFlagAnisotropic (1<<7)`: `|anisotropy| > 0.05`

### 4.2 Complete 16-Preset Calibrated Database (`kSubstratePresets[16]`, `SubstrateMaterial.h:542-1007`)

#### Part A: Optical, Microfacet & Subsurface Parameters

| ID | Enum / Name | Category | Albedo (RGB) | $F_0$ (RGB) | $n$ (IOR) | $k$ (Ext.) | Rough | Aniso | Metal | Sheen | SSS (wt / mm) |
| :---: | :--- | :--- | :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `0` | `kSubstrateGranite` | Dielectric | `(.260, .255, .248)` | `(.045, .045, .045)` | `1.540` | `0.00` | `0.62` | `0.00` | `0.0` | `0.00` | `0 / 0` |
| `1` | `kSubstrateBasalt` | Dielectric | `(.115, .120, .128)` | `(.050, .050, .050)` | `1.580` | `0.00` | `0.68` | `0.00` | `0.0` | `0.00` | `0 / 0` |
| `2` | `kSubstrateWetSlate` | Dielectric | `(.105, .118, .136)` | `(.048, .048, .048)` | `1.560` | `0.00` | `0.42` | `0.00` | `0.0` | `0.00` | `0 / 0` |
| `3` | `kSubstrateForgedIron` | Conductor | `(.520, .528, .540)` | `(.560, .570, .580)` | `2.870` | `3.36` | `0.42` | `0.15` | `1.0` | `0.00` | `0 / 0` |
| `4` | `kSubstrateTemperedSteel` | Conductor | `(.600, .615, .635)` | `(.620, .630, .650)` | `2.910` | `3.08` | `0.24` | `0.35` | `1.0` | `0.00` | `0 / 0` |
| `5` | `kSubstrateGold` | Conductor | `(.955, .780, .365)` | `(.955, .780, .365)` | `0.280` | `2.95` | `0.14` | `0.00` | `1.0` | `0.00` | `0 / 0` |
| `6` | `kSubstrateSilkBrocade` | Textile | `(.360, .140, .180)` | `(.045, .045, .045)` | `1.540` | `0.00` | `0.38` | `0.55` | `0.0` | `0.65` | `0.08 / 0.8` |
| `7` | `kSubstrateWetWool` | Textile | `(.140, .130, .120)` | `(.045, .045, .045)` | `1.540` | `0.00` | `0.84` | `0.15` | `0.0` | `0.80` | `0.05 / 0.5` |
| `8` | `kSubstrateHumanSkin` | Organic | `(.520, .310, .230)` | `(.028, .028, .028)` | `1.400` | `0.00` | `0.42` | `0.00` | `0.0` | `0.15` | `0.65 / 3.2` |
| `9` | `kSubstrateOakTimber` | Organic | `(.240, .155, .092)` | `(.044, .044, .044)` | `1.530` | `0.00` | `0.58` | `0.45` | `0.0` | `0.00` | `0 / 0` |
| `10` | `kSubstrateMud` | Dielectric | `(.095, .072, .048)` | `(.034, .034, .034)` | `1.450` | `0.00` | `0.52` | `0.00` | `0.0` | `0.00` | `0 / 0` |
| `11` | `kSubstrateSnow` | Dielectric | `(.860, .890, .930)` | `(.018, .018, .018)` | `1.309` | `0.00` | `0.78` | `0.00` | `0.0` | `0.25` | `0.50 / 8.0` |
| `12` | `kSubstrateIce` | Glass | `(.720, .840, .920)` | `(.018, .018, .018)` | `1.309` | `0.00` | `0.07` | `0.00` | `0.0` | `0.00` | `0.35 / 12.0` |
| `13` | `kSubstrateCrownGlass` | Glass | `(.920, .950, .940)` | `(.042, .042, .042)` | `1.517` | `0.00` | `0.02` | `0.00` | `0.0` | `0.00` | `0 / 0` |
| `14` | `kSubstrateWater` | Liquid | `(.040, .110, .140)` | `(.020, .020, .020)` | `1.333` | `0.00` | `0.02` | `0.00` | `0.0` | `0.00` | `0.20 / 20.0` |
| `15` | `kSubstrateOilSlick` | Liquid | `(.030, .028, .025)` | `(.036, .036, .036)` | `1.470` | `0.00` | `0.04` | `0.00` | `0.0` | `0.00` | `0 / 0` |

#### Part B: Mechanical, Porous, Thermal, Electrical, Acoustic & Chemical Parameters

| ID | Preset | $\rho$ ($\text{kg/m}^3$) | $E$ (Pa) | $G_c$ ($\text{J/m}^2$) | $\phi$ / $r_p$ ($\mu$m) / $S$ | $\theta_c$ ($\deg$) | $\mu_d$ / $e$ | $\sigma_e$ (S/m) | $k_{\text{th}}$ (W/mK) | $Z$ (Rayl) | Abs (Low / High) | Ox. React. | Char/Melt (K) |
| :---: | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `0` | `Granite` | `2680` | `5.5e10` | `115` | `.008 / 2.0 / .0012` | `68` | `0.74 / 0.16` | `1e-11` | `2.90` | `1.52e7` | `.015 / .045` | `0.00` | `1400` |
| `1` | `Basalt` | `2920` | `7.2e10` | `130` | `.015 / 2.5 / .0020` | `72` | `0.76 / 0.15` | `1e-9` | `2.10` | `1.65e7` | `.018 / .055` | `0.05` | `1400` |
| `2` | `WetSlate` | `2740` | `5.0e10` | `68` | `.018 / 1.8 / .0015` | `76` | `0.58 / 0.16` | `1e-8` | `2.10` | `1.35e7` | `.020 / .060` | `0.02` | `1300` |
| `3` | `ForgedIron` | `7850` | `2.0e11` | `8000` | `0 / 1.0 / 0` | `82` | `0.48 / 0.30` | `1.0e7` | `55.0` | `4.00e7` | `.010 / .030` | `1.00` | `1500` |
| `4` | `TemperedSteel` | `7850` | `2.1e11` | `45000` | `0 / 1.0 / 0` | `80` | `0.42 / 0.36` | `6.5e6` | `46.0` | `4.55e7` | `.008 / .022` | `0.25` | `1600` |
| `5` | `Gold` | `19300` | `7.9e10` | `12000` | `0 / 1.0 / 0` | `70` | `0.38 / 0.24` | `4.1e7` | `318.0` | `6.26e7` | `.006 / .018` | `0.00` | `1337` |
| `6` | `SilkBrocade` | `1340` | `4.5e9` | `140` | `.320 / 15 / .0180` | `72` | `0.44 / 0.06` | `1e-11` | `0.08` | `3.50e5` | `.080 / .520` | `0.00` | `540` |
| `7` | `WetWool` | `1310` | `2.0e9` | `90` | `.680 / 35 / .0450` | `78` | `0.78 / 0.04` | `1e-10` | `0.05` | `1.20e5` | `.140 / .780` | `0.00` | `505` |
| `8` | `HumanSkin` | `1100` | `1.5e6` | `1800` | `.050 / 5.0 / .0020` | `85` | `0.68 / 0.12` | `2e-4` | `0.37` | `1.58e6` | `.090 / .380` | `0.00` | `580` |
| `9` | `OakTimber` | `720` | `1.25e10` | `480` | `.440 / 12 / .0110` | `82` | `0.64 / 0.18` | `1e-10` | `0.17` | `2.80e6` | `.060 / .180` | `0.00` | `530` |
| `10` | `Mud` | `1650` | `2.0e7` | `3.5` | `.540 / 25 / .0650` | `68` | `0.34 / 0.03` | `0.18` | `1.10` | `1.80e6` | `.160 / .580` | `0.00` | `900` |
| `11` | `Snow` | `320` | `1.5e7` | `1.2` | `.780 / 60 / .0900` | `45` | `0.32 / 0.03` | `1e-7` | `0.22` | `1.20e5` | `.150 / .860` | `0.00` | `273.15` |
| `12` | `Ice` | `917` | `9.3e9` | `1.8` | `0 / 1.0 / 0` | `35` | `0.075 / 0.22` | `1e-6` | `2.22` | `3.40e6` | `.025 / .075` | `0.00` | `273.15` |
| `13` | `CrownGlass` | `2510` | `8.2e10` | `8.0` | `0 / 1.0 / 0` | `32` | `0.40 / 0.45` | `1e-12` | `1.11` | `1.45e7` | `.012 / .032` | `0.00` | `1100` |
| `14` | `Water` | `998.2` | `2.2e9` | `0.1` | `0 / 1.0 / 0` | `10` | `0.03 / 0.02` | `0.05` | `0.60` | `1.48e6` | `.010 / .025` | `0.00` | `373.15` |
| `15` | `OilSlick` | `870` | `1.5e9` | `0.1` | `0 / 1.0 / 0` | `20` | `0.09 / 0.02` | `1e-11` | `0.14` | `1.20e6` | `.015 / .035` | `0.00` | `520` |

#### Automatic Layer Seeding in `makePresetStack(uint32_t presetId)` (`SubstrateMaterial.h:1198-1264`)

Five presets automatically initialize liquid or temperature fields to reflect their physical identity:
- `kSubstrateWetSlate`: `liquid = {kLiquidRainwater, 0.22 mm, 0 nm, IOR 1.333, 180 s, cov 0.92}`
- `kSubstrateWetWool`: `liquid = {kLiquidRainwater, 0.40 mm, 0 nm, IOR 1.333, 240 s, cov 0.85}`
- `kSubstrateOilSlick`: `liquid = {kLiquidOilSlick, 0.05 mm, 350 nm, IOR 1.47, 60 s, cov 1.00}`
- `kSubstrateIce`: `frost.surfaceTempK = 268.15 K` (`-5 °C`)
- `kSubstrateSnow`: `frost.surfaceTempK = 269.15 K` (`-4 °C`)
- All others: `frost.surfaceTempK = 288.15 K` (`+15 °C`), `albedoTint = {1, 1, 1}`, `roughnessOverride = -1.0f`.

---

## 5. 5-Layer Coupled Multi-Physics Evaluator (`evaluateSubstrateStack`)

`evaluateSubstrateStack(stack, baseDesc, phys)` (`SubstrateMaterial.h:1357-1897`) evaluates layers strictly bottom-to-top so every upper physical crust modifies the effective optical, mechanical, thermal, electrical, and acoustic fields of the composite surface:

### Layer 1: `BaseSubstrateSlab` (`lines 1366-1424`)
1. **Tint & Clamp:** `albedo = clamp(base.albedo * stack.base.albedoTint, 0.005, 0.985)`.
2. **UV Sun-Bleaching** (`uvBleach01 > 1e-4` & `metallic < 0.5`): computes Rec. 709 luminance $L$, shifts pigment toward chalky luminance `chalkTarget = min(0.85, L + 0.16 * uvBleach)` by `0.72 * uvBleach`, and chalks roughness `+0.14 * uvBleach`.
3. **Mechanical Traffic/Handling Wear Polish:** smooths roughness toward `max(0.08, 0.42 * roughness)` by `0.78 * wear` and reduces dry friction `max(0.12, friction * (1 - 0.18 * wear))`.
4. **Base 8-Band ISO-3382 Acoustic Absorption** (`63, 125, 250, 500, 1000, 2000, 4000, 8000 Hz`):
   - Computes normal-incidence acoustic impedance reflection against air ($Z_{\text{air}} = 413\text{ Rayl}$): $R_Z = \left(\frac{Z - 413}{Z + 413}\right)^2$, $\alpha_{\text{imp}} = 1 - R_Z$.
   - For band $b \in [0, 7]$, $t_f = b / 7$: $\alpha_b = \max\!\big(\text{mix}(\alpha_{\text{low}}, \alpha_{\text{high}}, t_f^2),\ 0.4\,\alpha_{\text{imp}}\big)$.

### Layer 2: `OxideOrPatinaSlab` (`lines 1426-1520`)
- **Scratch & Wear Carving:** `effCov = sat(coverage01 * (1 - scratch01) * (1 - 0.35 * wear01))`. A deep impact scratch (`scratch01 -> 1.0`) carves cleanly through rust or paint to expose bare metallic iron underneath!
- **Beer-Lambert Optical Depth:** `optTauUm = (kind == kOxideTarnish) ? 8.0 : 22.0`; `wOx = sat(effCov * (1 - exp(-thicknessUm / optTauUm)))`.
- **Per-Kind Calibrated Oxide Properties:**
  - `kOxideRust`: $\phi = 0.42$, $\mu = 0.72$, $e = 0.12$, $G_c = 22\text{ J/m}^2$, $\sigma_e = 2\times 10^{-4}\text{ S/m}$, $k_{\text{th}} = 0.85$, $Z = 3.8\times 10^6$, high-freq abs `0.34`.
  - `kOxideVerdigris`: $\phi = 0.34$, $\mu = 0.66$, $e = 0.15$, $G_c = 28$, $\sigma_e = 10^{-5}$, $k_{\text{th}} = 1.4$, $Z = 4.2\times 10^6$, high-freq abs `0.28`.
  - `kOxideTarnish`: thin film `< 0.25 µm` (`250 nm`) activates Airy thin-film interference (`thinFilmNm = thicknessUm * 1000`, `thinFilmIor = 2.15`) for heat-tempered steel iridescence!
  - `kOxidePaintCoat`: $\phi = 0.04$, $\mu = 0.54$, $e = 0.22$, $G_c = 120$, $\sigma_e = 10^{-11}$, $k_{\text{th}} = 0.25$, $Z = 2.4\times 10^6$; also UV-chalks under `uvBleach01`.
- **Series Electrical Contact Resistance (Ohm's Law):**
  $$\sigma_{\text{eff}} = \left(\frac{w_{\text{ox}}}{\sigma_{\text{ox}}} + \frac{1 - w_{\text{ox}}}{\sigma_{\text{base}}}\right)^{-1}$$
  Even a thin insulating rust or paint layer collapses surface electrical conductivity across steel until rainwater electrolyte bridges it!

### Layer 3: `DepositSlab` & Thermal Char (`lines 1522-1674`)
- **Dual Depth Scales (Optical vs. Mechanical):**
  $$w_{\text{opt}} = \text{effCov}\cdot\left(1 - e^{-d / d_{\text{opt}}}\right), \qquad w_{\text{mech}} = \text{effCov}\cdot\left(1 - e^{-d / d_{\text{mech}}}\right)$$
  A 0.5 mm film of soot or dust changes optical albedo completely (`dOpt = 0.25..0.45 mm`) without immediately dominating mechanical friction or acoustic impedance (`dMech = 1.5..4.0 mm`).
- **Quarter-Wavelength Porous Acoustic Damping:** Scales with `thickFactor = 1 - exp(-thick / 3.5 mm)` and frequency ramp `(0.25 + 0.75 * tF)` — so 4 mm of damp moss or snow absorbs 4–8 kHz sound aggressively (`absHigh = 0.74..0.88`).
- **Thermal Char (`frost.thermalChar01 > 1e-4`):** Sets `kGpuMatFlagCharred`, darkens albedo toward `(0.024, 0.022, 0.021)`, raises roughness toward `0.92`, collapses fracture toughness by up to `78%` (`fracture *= 1 - 0.78 * char01`), raises porosity `+0.32 * char01`, and increases high-frequency acoustic absorption (`+0.35 * char01 * (0.2 + 0.8 * tF)`).

### Layers 4 & 5: Coupled Phase Split (`LiquidFilmSlab` ↔ `FrostCrustSlab`, `lines 1676-1851`)
1. **UNESCO Brine Freezing Point & Phase Partition:**
   $$T_f = 273.1525 - 0.054\cdot\text{clamp}(S,\ 0,\ 42), \qquad f_{\text{freeze}} = \text{smoothstep}(T_f + \Delta T_{\text{hi}},\ T_f - \Delta T_{\text{lo}},\ T_{\text{surf}})$$
   - Water/brine: `liquidPhaseFrac = 1 - f_freeze`, `frozenLiquidFrac = f_freeze`.
   - Oil slick: stays liquid down to ~235 K (`liquidPhaseFrac = smoothstep(230, 240, T_surf)`, `frozenLiquidFrac = 0`).
2. **Rainwater / Brine Film (`!isOil`):**
   - **Washburn Capillary Imbibition + Lekner-Dorf 1.2 mm Photon Skin Darkening:** Computes capillary uptake against `washburnSkinDepthM` (`12 mm`) for `poreSat01`, and against optical photon penetration depth `optSkinM = min(washburnSkinDepthM, 0.0012 m)` for `opticalSat01`. Darkens porous albedo strictly downward:
     $$p = 1 + \text{porousDarkenPower}\cdot s_{\text{opt}}\sqrt{\phi}, \qquad \mathbf{a}_{\text{wet}} = \mathbf{a}^p \cdot e^{-0.55\, s_{\text{opt}}\sqrt{\phi}}$$
   - **Clearcoat Water Interface:** Sets `kGpuMatFlagWetFilm`, `clearcoatF0 = ((n_w - 1)/(n_w + 1))^2 = 0.0204` (`IOR 1.333`), `clearcoatRoughness = mix(0.14, 0.025, sat(effFilmMm / 0.35))`, shifts effective `f0` toward `0.0204` and smooths base roughness toward `0.16`.
   - **Hydroplaning Friction Drop:** `hydroFactor = effCov * (0.38 + 0.62 * (1 - exp(-effFilmMm / hydroplaneFilmScaleMm)))`; `friction = max(0.05, friction * (1 - 0.48 * hydroFactor))`.
   - **Electrolyte Conductivity Boost:** Adds `liqSigma * effCov * (0.35 + 0.65 * sat(effFilmMm / 0.25))`, where `liqSigma = 0.05 S/m` (rainwater) or `5.0 * clamp(S/35, 0.25, 1.5) S/m` (brine).
   - **High-Frequency Acoustic Pore Sealing:** When `effFilmMm` exceeds `sealDepthMm = max(0.30, 0.75 * depositThickMm)`, incompressible water seals micro-pores, lowering high-frequency acoustic absorption toward `0.015` (so wet stone/rust sounds brighter & more reflective at 8 kHz, while thick mossy/snowy beds stay acoustically absorptive!).
3. **Oil Slick Film (`isOil`):** Sets `kGpuMatFlagOilThinFilm`, wires `thinFilmNm` (default `350 nm`) and `thinFilmIor` (`1.47`) to Airy wave optics, and drops friction severely (`friction *= 1 - 0.72 * effCov`).
4. **Frost Crust Slab (`frost01 > 1e-4`):**
   - `glaze01 = rawWaterAvail01 * frozenLiquidFrac`; `frost01 = max(glaze01, rime01 * max(freezeRamp, 0.35))`; `glazeRatio = glaze01 / (glaze01 + rime01)`.
   - Sets `kGpuMatFlagFrosted`, `clearcoatF0 = 0.0179` (`iceIor = 1.309`), `roughness -> mix(0.46, 0.055, glazeRatio)`, crystalline `glintWeight01 <= glintMaxWeight (0.32)`, collapses friction toward `mix(0.28, 0.075, glazeRatio)` and fracture toughness toward `frostCrustToughnessJm2 (1.8 J/m²)`, drops electrical conductivity logarithmically toward `10⁻⁶ S/m`, and raises thermal conductivity toward `2.22 W/(m·K)`.

---

## 6. Reciprocal Energy-Conserving Multi-Lobe BRDF, Airy Thin-Film & Precomputed LUTs

`evaluateSubstrateBrdf(const EvaluatedSubstrate& m, SubF3 v, SubF3 l)` (`SubstrateMaterial.h:2137-2290`) evaluates a strictly non-negative, Helmholtz-reciprocal ($f(\mathbf{v},\mathbf{l}) = f(\mathbf{l},\mathbf{v})$), provably energy-conserving ($\int_{\Omega^+} f(\mathbf{v},\mathbf{l})\,(\mathbf{n}\cdot\mathbf{l})\,d\mathbf{l} \le 1.0$) 5-lobe BRDF in tangent space ($\mathbf{n} = (0,0,1)$).

### 6.1 Precomputed Energy-Conservation LUTs (`SubstrateMaterial.h:265-434`)

Rather than approximating single-scattering energy loss with loose polynomials that leak $> 1.0$ energy at grazing angles (causing fireflies in path-traced GI), OrraMetal embeds exact precomputed tables directly in constant memory (`2.3 KiB` total — fits inside L0/constant cache):

| Table | Dimensions | Indexing Mapping | Physical Quantity |
| :--- | :---: | :--- | :--- |
| `kGgxEssLut[561]` | **33 × 17** | `r = j / 32`, `mu = (i / 16)^2` (sqrt-warped) | $E_{\text{ss}}(\alpha,\mu)$: Height-correlated Smith GGX directional albedo for $F \equiv 1$ |
| `kGgxFp5Lut[561]` | **33 × 17** | `r = j / 32`, `mu = (i / 16)^2` (sqrt-warped) | $E_{F_5}(\alpha,\mu)$: Directional integral of $(1 - \mathbf{v}\cdot\mathbf{h})^5 \cdot D\cdot V\cdot (\mathbf{n}\cdot\mathbf{l})$ |
| `kGgxEavgLut[33]` | **33** | `r = i / 32` | $E_{\text{avg}}(\alpha) = 2\int_0^1 E_{\text{ss}}(\alpha,\mu)\,\mu\,d\mu$ (`0.999972` at $r=0$ → `0.409399` at $r=1$) |
| `kGgxFp5AvgLut[33]` | **33** | `r = i / 32` | Hemispherical average of Schlick $(1-\mathbf{v}\cdot\mathbf{h})^5$ lobe (`0.048223` → `0.002788`) |
| `kCharlieSheenLut[17]` | **17** | `mu = i / 16` (linear) | $E_{\text{sheen}}(\mu)$ for Charlie cloth sheen ($\alpha = 0.45$, `0.94620` at grazing → `0.02021` at normal) |

*Why sqrt-warping (`fm = sqrt(saturate(mu)) * 16.0`)?* GGX directional albedo varies most steeply near grazing incidence ($\mu \in [0.05, 0.25]$). Warping the LUT index by $\sqrt{\mu}$ concentrates grid resolution at grazing angles, holding directional-albedo lookup error below `0.001` all the way down to $\cos\theta = 0.05$.

### 6.2 Five-Lobe Evaluation Equations

1. **Lobe 1 — Anisotropic Height-Correlated Smith GGX + Kulla-Conty Multiscattering (`lines 2151-2204`):**
   - Disney/Burley aspect mapping (`anisoAlphas`): $a = \max(r^2, 0.0025)$, $\text{aspect} = \sqrt{\max(1 - 0.9\,|\text{aniso}|, 0.1)}$, $(\alpha_x, \alpha_y) = (a/\text{aspect}, a\cdot\text{aspect})$ for $\text{aniso} \ge 0$ (swapped for $< 0$), clamped to `[0.0025, 1.0]`.
   - Azimuth-resolved roughness (`effectiveAzimuthRoughness`) computes $r_{\text{view}}$ and $r_{\text{light}}$ along each ray's tangent azimuth so anisotropic conductors conserve energy identically along both brush directions!
   - Single-scattering specular: $\mathbf{f}_{\text{ss}} = \mathbf{F}_{\text{Schlick}}(\mathbf{v}\cdot\mathbf{h})\, D_{\text{aniso}}(\mathbf{h})\, V_{\text{Smith}}(\mathbf{v},\mathbf{l})$.
   - Kulla-Conty multiple-scattering lobe:
     $$F_{\text{avg}} = F_0 + \frac{1 - F_0}{21}, \qquad k_{\text{ms}} = \text{mix}\!\big(0.80,\ 0.985,\ \text{smoothstep}(0.04, 0.24, r)\big)$$
     $$F_{\text{ms}} = k_{\text{ms}}\,\frac{F_{\text{avg}}^2\, E_{\text{avg}}}{1 - F_{\text{avg}}(1 - E_{\text{avg}})}, \qquad f_{\text{ms}} = F_{\text{ms}}\cdot\frac{(1 - E_{\text{ss}}(\mu_v))(1 - E_{\text{ss}}(\mu_l))}{\pi\,(1 - E_{\text{avg}})}$$
   - Exact directional specular reflectance per channel (used to couple diffuse transmission):
     $$E_{\text{spec}}(\mu) = \text{sat}\!\big(F_0\, E_{\text{ss}}(\mu) + (1 - F_0)\, E_{F_5}(\mu) + F_{\text{ms}}(1 - E_{\text{ss}}(\mu))\big)$$

2. **Lobe 2 — Exact Reciprocal Dielectric Diffuse (`lines 2206-2215`):**
   $$\mathbf{f}_{\text{diff}}(\mathbf{v},\mathbf{l}) = 0.980\,(1 - m)\,\frac{\mathbf{a}}{\pi}\,\frac{(1 - \mathbf{E}_{\text{spec}}(\mu_v))(1 - \mathbf{E}_{\text{spec}}(\mu_l))}{\max(1 - \mathbf{E}_{\text{spec,avg}},\ 10^{-3})}$$
   Symmetric in $\mathbf{v}$ and $\mathbf{l}$, guaranteeing exact Helmholtz reciprocity and zero energy gain even for `IdealWhiteDielectric` (`albedo = 0.985`).

3. **Lobe 3 — OpenPBR / Estevez-Kulla Charlie Grazing Sheen (`lines 2217-2228`):**
   - $D_{\text{Charlie}}(\mathbf{n}\cdot\mathbf{h}) = \frac{2 + \alpha^{-2}}{2\pi}\,(\sin^2\theta_h)^{\frac{1}{2\alpha^2}}$ with $\alpha = 0.45$, paired with Ashikhmin-Premoze visibility $V_{\text{sheen}} = \frac{1}{4(\mu_l + \mu_v - \mu_l\mu_v)}$.
   - Reciprocal energy attenuation of underlying lobes: $\text{atten}_{\text{sh}} = \text{sat}(1 - w_{\text{sheen}}\cdot \max(E_{\text{sh}}(\mu_v), E_{\text{sh}}(\mu_l)))$.
   - Sheen tint: $\text{mix}((0.92,0.92,0.92), \mathbf{a}, 0.35)$.

4. **Lobe 4 — Dielectric Clearcoat OR Exact Complex-Amplitude Airy Thin-Film (`lines 2230-2275`):**
   - **Standard Dielectric Coat (`thinFilmThicknessNm <= 1.0`):** Isotropic GGX clearcoat with `clearcoatF0` (`0.0204` water, `0.0179` ice, `0.04` varnish) and reciprocal attenuation $1 - w_c\max(E_{\text{coat}}(\mu_v), E_{\text{coat}}(\mu_l))$.
   - **Exact Complex-Amplitude Airy Thin-Film Interference (`thinFilmThicknessNm > 1.0`, `brdf_detail::evalThinFilmAiryRgb`):**
     - Solves exact unpolarized Fresnel equations for s- and p-polarizations across the 3-medium stack Air ($n_1=1$) → Film ($n_2 = \texttt{thinFilmIor}$, thickness $d_{\text{nm}}$) → Complex Substrate ($n_3 + i k_3$, using `(2.85, 3.20)` for conductors and `(1.50, 0.0)` for dielectrics) at RGB center wavelengths **615 nm (R)**, **540 nm (G)**, and **455 nm (B)**:
       $$\phi(\lambda) = \frac{4\pi\, n_2\, d_{\text{nm}}\, \cos\theta_2}{\lambda}, \qquad R_{s,p} = \left|\frac{r_{12} + r_{23}\, e^{i\phi}}{1 + r_{12}\, r_{23}\, e^{i\phi}}\right|^2, \qquad R(\lambda) = \frac{1}{2}(R_s + R_p) \in [0, 1]$$
     - To guarantee $E(\mu) \le 1.000$ even when rough microfacets integrate constructive interference peaks away from specular $\mu_v$, `airyConstructiveBound()` computes the analytical upper bound $R_{\max} = \frac{1}{2}\big[\big(\frac{|r_{12s}|+|r_{23s}|}{1+|r_{12s}||r_{23s}|}\big)^2 + \big(\frac{|r_{12p}|+|r_{23p}|}{1+|r_{12p}||r_{23p}|}\big)^2\big]$ and blends `mix(maxRGB(fAiry), bound, sat(rC * 3.0)) * essC` into the reciprocal substrate attenuation factor!

5. **Lobe 5 — Frost Crystalline Specular Glints (`lines 2277-2287`):**
   - Sharp isotropic GGX facet lobe ($\alpha_g = 0.04$, ice $F_0 = 0.018$) blended convexly: $\mathbf{f} \leftarrow (1 - w_g)\mathbf{f} + w_g f_{\text{glint}}$ with $w_g \in [0, 0.35]$, preserving exact energy conservation without extra LUT lookups.

### 6.3 Heitz (2018) GGX VNDF Importance Sampling (`brdf_detail::sampleGgxVndf` / `pdfGgxVndf`)

Both the CPU and Metal GPU White-Furnace integrators (and downstream path-traced reflections) use exact anisotropic Heitz (2018) Visible Normal Distribution Function sampling (`SubstrateMaterial.h:2095-2128`) with exact PDF:
$$p_{\text{VNDF}}(\mathbf{v}, \mathbf{l}) = \frac{G_1(\mathbf{v})\, D_{\text{aniso}}(\mathbf{h})}{4\,\mathbf{v}\cdot\mathbf{n}}$$

---

## 7. Automated CPU + Metal GPU White-Furnace Energy-Conservation Gate

Every release and shader change is gated by `runWhiteFurnaceAudit()` (18-core CPU) and `SubstrateMaterialGpuEngine::runWhiteFurnaceAuditGpu()` (40-core Metal GPU), both calling the exact same `integrateWhiteFurnaceHemisphere(GpuMaterialRecord rec, float cosThetaV, uint32_t totalSamples)` (`SubstrateMaterial.h:2301-2396`).

### 7.1 3-Strategy Stratified Balance-Heuristic MIS Quadrature

To eliminate Monte Carlo noise and resolve razor-sharp smooth specular lobes (`roughness = 0.0`) simultaneously with grazing diffuse/sheen lobes (`cosTheta = 0.05`), the integrator allocates exact 2D stratified midpoint grids across 3 strategies:
1. **Base GGX VNDF (`~50%` of samples, $g_{\text{base}} \times g_{\text{base}}$ grid)**
2. **Coat GGX VNDF (`~25%` when `clearcoatWeight > 1e-3`, else `0`)**
3. **Uniform Hemisphere (`~25%` with coat, `~50%` without coat, $p = \frac{1}{2\pi}$)**

Balance-heuristic weight per sample:
$$p_{\text{mix}} = w_{\text{hemi}}\frac{1}{2\pi} + w_{\text{base}}\,p_{\text{VNDF}}(\mathbf{v},\mathbf{l};\alpha_x,\alpha_y) + w_{\text{coat}}\,p_{\text{VNDF}}(\mathbf{v},\mathbf{l};\alpha_c,\alpha_c), \qquad \mathbf{E}(\mu_v) = \frac{1}{N}\sum_{i=1}^N \mathbf{f}(\mathbf{v},\mathbf{l}_i)\frac{\mathbf{l}_i\cdot\mathbf{n}}{p_{\text{mix}}}$$

### 7.2 Default Audit Suite Composition (`buildWhiteFurnaceTestSuite`, 206 Cases × 10 Angles = 2,060 Integrals)

| Suite Partition | Cases | Configuration |
| :--- | :---: | :--- |
| **16 Real-World Presets × Roughness Sweep** | `16 × 11 = 176` | Every preset (`0..15`) swept linearly across `roughnessOverride ∈ [0.0, 1.0]` (`11` steps). |
| **8 Extreme Multi-Layer Physical Combos** | `8` | `WetRustedForgedIron`, `OilSlick350nmGranite`, `MuddyWetBasalt`, `FrostedGlazedGranite`, `CharredSootOakTimber`, `WetSilkBrocade`, `TemperedSteelOxideThinFilm` (`65 nm`), `DampMossyGranite`. |
| **Ideal White Conductor Controls** | `11` | `metallic = 1.0`, `albedo = f0 = (0.985, 0.985, 0.985)` swept across `roughness ∈ [0.0, 1.0]` (proves Kulla-Conty prevents energy loss on rough metals!). |
| **Ideal White Dielectric Controls** | `11` | `metallic = 0.0`, `albedo = (0.985, 0.985, 0.985)`, `f0 = 0.04` swept across `roughness ∈ [0.0, 1.0]`. |
| **Total Default Gate Evaluations** | **`206 × 10 = 2,060`** | Each evaluated across `10` elevation cosines `cosTheta ∈ [0.05, 1.0]` × `1,024` MIS samples = **2.11 million BRDF evaluations**. |

### 7.3 Strict Pass Criteria & Verified M5 Max Gate Telemetry

`summarizeWhiteFurnaceResults()` sets `rep.passed = true` **if and only if ALL five invariants hold simultaneously**:
1. `energyGainViolations == 0` (`max(Er, Eg, Eb) <= max_allowed_albedo = 1.000`) — Verified M5 Max peak: **`maxE = 0.99751 <= 1.000`**
2. `negativeRadianceViolations == 0` (`minSample >= 0.0` and `min(Er, Eg, Eb) >= 0.0`)
3. `nonFiniteViolations == 0` (zero NaN/Inf across all 2,060 integrals)
4. `idealWhiteConductorMinAlbedo >= ideal_white_min_albedo (0.94)` (proves Kulla-Conty multiscattering closes rough-metal darkening!)
5. `idealWhiteDielectricMinAlbedo >= ideal_white_min_albedo (0.94)`
6. Live test additionally asserts CPU ↔ Metal GPU parity `maxParityErr < 5e-4f` across every single `(record, angle)` cell (`SubstrateMaterialsTest.mm:260`).

---

## 8. `MaterialGraphCompiler`: Native MSL Emitter, Bytecode Register VM & Recursive OSL Rejection

`MaterialGraphCompiler::compile(const MaterialGraph& graph, const MaterialCompilerConfig& cfg)` (`SubstrateMaterial.hpp:244-604`) compiles declarative artist/DCC node graphs into **dual outputs**:
1. `compiled.bytecode` — flat `std::vector<MaterialBytecodeOp>` (32 B/instruction) for instant runtime hot-swap via `evalMaterialBytecode()` / `substrateEvalBytecodeKernel`.
2. `compiled.metalSource` — standalone `-Werror`-clean Metal Shading Language source containing `inline SubstrateStack evalCompiledGraph_<Name>(...)` and `kernel void compiledGraphKernel_<Name>(...)` with dynamically sized register file `float4 r[emittedRegCount]` (supporting up to **256 registers** and **65,536 ops**!).

### 8.1 Complete Node & Bytecode Instruction Set Reference

| `MaterialNodeKind` | `MaterialBytecodeOpcode` | Register & Parameter Semantics |
| :--- | :---: | :--- |
| `Constant (0)` | `kMatOpConstant (1)` | `r[dst] = float4(imm[0], imm[1], imm[2], imm[3])` |
| `TextureSample (1)` | `kMatOpTextureSample (2)` | Procedural deterministic pattern keyed to `aux` slot & UV `(r[srcA].x * imm[0] + imm[2], r[srcA].y * imm[1] + imm[3])` |
| `WorldPos (2)` | `kMatOpWorldPos (3)` | `r[dst] = float4(in.worldPosM.xyz, 1.0)` |
| `NormalUp (3)` | `kMatOpNormalUp (4)` | `r[dst] = float4(saturate(in.surfaceNormal.z))` |
| `Curvature (4)` | `kMatOpCurvature (5)` | `r[dst] = float4(clamp(in.curvature, -1.0, 1.0))` |
| `WashburnWetness (5)` | `kMatOpWashburnWetness (6)` | `por = r[srcA].x>0 ? r[srcA].x : imm[0]`; `sec = srcB/imm[1]`; `film = srcC/imm[2]`; `rPore = max(imm[3], 1e-6)`; outputs `float4(sat01, filmMm, hW_mm, 1.0)` |
| `SlabLayer (6)` | `kMatOpSlabLayer (13)` | Mutates one of the 5 `SubstrateStack` slabs selected by `aux ∈ {0..4}` (see Table 8.2 below) |
| `Mix (7)` | `kMatOpMix (7)` | `r[dst] = mix(r[srcA], r[srcB], saturate(r[srcC].x))` |
| `Multiply (8)` | `kMatOpMultiply (8)` | `r[dst] = r[srcA] * r[srcB]` (component-wise `float4`) |
| `Clamp (9)` | `kMatOpClamp (9)` | `r[dst] = clamp(r[srcA], imm[0], imm[1])` |
| `Smoothstep (10)` | `kMatOpSmoothstep (10)` | `r[dst] = smoothstep(imm[0], imm[1], r[srcA])` (component-wise) |
| `ThinFilm (11)` | `kMatOpThinFilm (11)` | Sets `stack.liquid.kind = kLiquidOilSlick`, `thinFilmNm = srcA/imm[0]`, `ior = imm[1]/oilDefaultIor`, `coverage01 = srcB/imm[2]`, `thicknessMm = max(imm[3], 0.02)` |
| `WeatheringMask (12)` | `kMatOpWeatheringMask (12)` | `tf = 1 - exp(-elapsedHours / max(imm[0], 1))`; `aux=0` Moisture/Runoff, `aux=1` Oxidation/Rust, `aux=2` Shaded Moss, `aux>=3` UV Exposure Bleach; writes `float4(mask, tf, wetnessHint, drainageFlow)` |
| `SubgraphGroup (13)` | *(Flattened at compile time)* | Recursively validates & inlines `node.subgraph` (`depth + 1 <= cfg.maxSubgraphDepth`), propagating full `/`-delimited breadcrumb paths |
| `ShaderNodeScript (14)` | **REJECTED** | **Unconditionally fails** with `MaterialCompileError::ForbiddenOslNode` |

### 8.2 `SlabLayer` (`kMatOpSlabLayer`, `aux = 0..4`) Exact Slot Mapping

| `aux` | Target Slab | `flags` | Input Registers (`srcA / srcB / srcC`) & `imm[0..3]` Defaults |
| :---: | :--- | :--- | :--- |
| `0` | `BaseSubstrateSlab` | `!= 0` enables roughness override | `albedoTint = clamp(r[srcA].xyz, 0.05, 2.0)`; if `flags != 0`, `roughnessOverride = sat(r[srcB].x)` |
| `1` | `OxideOrPatinaSlab` | `OxideKind` (default `kOxideRust`) | `coverage01 = sat(r[srcA].x)`, `thicknessUm = r[srcB].x>0 ? r[srcB].x : imm[3]`, `roughness = imm[0]>0 ? imm[0] : 0.84`, `albedo = (imm[1]>0 ? imm[1]:0.28, imm[2]>0 ? imm[2]:0.095, 0.038)`, `f0 = 0.045` |
| `2` | `DepositSlab` | `DepositKind` (default `kDepositMud`) | `coverage01 = sat(r[srcA].x)`, `thicknessMm = r[srcB].x>0 ? r[srcB].x : imm[0]`, `moisture01 = sat(r[srcC].x)` |
| `3` | `LiquidFilmSlab` | `LiquidFilmKind` (default `kLiquidRainwater`) | `coverage01 = sat(r[srcA].x)`, `thicknessMm = r[srcB].x>0 ? r[srcB].x : imm[0]`, `ior = imm[1]>1 ? imm[1] : waterIor`, `contactSeconds = max(imm[2], 60.0)` |
| `4` | `FrostCrustSlab` | *(unused)* | `surfaceTempK = clamp(r[srcA].x>100 ? r[srcA].x : imm[0], 150, 1500)`, `rimeCover01 = sat(r[srcB].x)`, `thermalChar01 = sat(r[srcC].x)` |

### 8.3 Recursive OSL Rejection & Compile Error Diagnostics (`MaterialCompileError`)

In compliance with OrraMetal's strict Metal-native shader policy (no CPU OSL fallbacks), `validateAndFlatten()` inspects every node at every `SubgraphGroup` recursion level (`0 .. max_subgraph_depth`):
- Triggers `MaterialCompileError::ForbiddenOslNode` if **`node.kind == MaterialNodeKind::ShaderNodeScript`** OR **`node.externalTypeTag` contains `"ShaderNodeScript"`, `".osl"`, or `".OSL"`** — catching even disguised Blender/MaterialX exports that marked a node `Constant` while carrying `externalTypeTag = "ShaderNodeScript:custom_rust.osl"` (`SubstrateMaterialsTest.mm:901-912`).
- Reports the exact slash-delimited nesting breadcrumb in `MaterialCompileErrorInfo::nodePath` — e.g., `"BadOslRoot/NestedL1/NestedL2/NestedL3/osl_procedural_rust"`.

All `MaterialCompileError` codes:
- `Ok (0)`, `ForbiddenOslNode (1)`, `MaxSubgraphDepthExceeded (2)`, `InvalidRegisterReference (3)`, `BytecodeCapacityExceeded (4)`, `EmptyGraph (5)`.

### 8.4 Critical Distinction: Bytecode VM Ceiling vs. Native MSL Dynamic Sizing

| Execution Backend | Register Limit | Op Count Limit | When to Use |
| :--- | :---: | :---: | :--- |
| **Bytecode Register VM** (`evalMaterialBytecode` / `substrateEvalBytecodeKernel`) | **Fixed 16** (`kMaterialBytecodeMaxRegs = 16`, masked `& 15`) | **Fixed 128** (`kMaterialBytecodeMaxOps = 128`, clamped) | Live artist node-graph iteration & zero-recompile hot-swap for graphs within `16 regs / 128 ops` |
| **Emitted Native MSL Shader** (`compiled.metalSource` → `compiledGraphKernel_<Name>`) | **Dynamic up to `256`** (`cfg.compiler.maxRegisters`, `float4 r[emittedRegCount]`) | **Dynamic up to `65,536`** (`cfg.compiler.maxBytecodeOps`) | Production cooked materials, wide complex graphs (`>16` regs or `>128` ops — verified with 48 regs / 160 ops in Suite 6!), and maximum Metal GPU ALU throughput |

---

## 9. Metal Compute Kernels, Dynamic CPU/GPU Tables & Complete API Reference

### 9.1 `SubstrateMaterial.metal` Kernel Binding Tables (`-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror`)

| Kernel Name | `[[buffer(0)]]` | `[[buffer(1)]]` | `[[buffer(2)]]` | `[[buffer(3)]]` | Dispatch Grid |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `substrateEvaluateBatchKernel` | `constant SubstrateBatchUniforms& u` (112 B) | `device const SubstrateStack* inStacks` (128 B/ea) | `device GpuMaterialRecord* outRecords` (64 B/ea) | — | `(count, 1, 1)`, TG `min(gpuThreadgroupSize, maxTG)` |
| `substrateWhiteFurnaceKernel` | `constant SubstrateBatchUniforms& u` | `device const GpuMaterialRecord* inRecords` | `constant float* cosThetaAngles` | `device WhiteFurnaceSampleResult* outResults` | `(count * whiteFurnaceAngles, 1, 1)` |
| `substrateEvalBytecodeKernel` | `constant SubstrateBatchUniforms& u` | `constant MaterialBytecodeOp* ops` (32 B/ea) | `device const MaterialGraphSampleInput* inputs` (48 B/ea) | `device GpuMaterialRecord* outRecords` (64 B/ea) | `(count, 1, 1)` |
| `compiledGraphKernel_<Name>` *(emitted)* | `constant SubstrateBatchUniforms& u` | `device const MaterialGraphSampleInput* inputs` | `device GpuMaterialRecord* outRecords` | — | `(count, 1, 1)` |

### 9.2 `SubstrateMaterialTable` (CPU Dynamic Bindless Table, `SubstrateMaterial.hpp:869-968`)

| Method | Behavior & Growth Policy |
| :--- | :--- |
| `SubstrateMaterialTable(cfg, initialCapacity = 0)` | Reserves `max(cfg.initialTableCapacity, 16)` (or `initialCapacity` if `> 0`) and calls `resetDefaultPresets()` (seeds records `0..15` from `kSubstratePresets`). |
| `appendRecord(rec)` / `appendStack(stack)` | Appends record and returns `uint32_t` index. When `allowUnboundedTableGrowth == true` (default) or `maxBindlessRecords == 0`, grows seamlessly without upper cap. When `allowUnboundedTableGrowth == false && maxBindlessRecords > 0`, throws `std::overflow_error` loudly on exceeding ceiling. |
| `resize(count)` / `reserve(capacity)` | `resize` enforces the same policy guard; `reserve` pre-allocates storage for zero-realloc appends. |
| `evaluateBatchCpu(stacks, outRecords, phys/cfg, ...)` | 18-core ARM64 `allCoreTeam().parallelForRangesDynamic` batch evaluator (`chunk = cpuParallelChunkSize = 64`, falls back to single-threaded below `cpuParallelMinBatch = 256` or when `maxThreads == 1`). **Bitwise `1T == 18T` deterministic and 0 steady-state heap allocations.** |
| `records()` / `mutableRecords()` / `memoryBytes()` / `isEnabledByDefault()` | Zero-copy `std::span` accessors and telemetry. |

### 9.3 `SubstrateMaterialGpuEngine` (Obj-C++ Metal Driver, `SubstrateMaterial.hpp:975-1266`)

| Method | Behavior & Dynamic Surface Growth |
| :--- | :--- |
| `initialize(dev, lib, cfg, maxSurfaces = 0, errOut)` | Builds all 3 Metal PSOs (`substrateEvaluateBatchKernel`, `substrateWhiteFurnaceKernel`, `substrateEvalBytecodeKernel`). Allocates `MTLResourceStorageModeShared` buffers for `stackBuf_` (`128 B × N`), `recordBuf_` (`64 B × N`), `graphInputBuf_` (`48 B × N`), White-Furnace buffers (`maxGpuRecords × maxGpuAngles`), and `bytecodeBuf_` (`max(cfg.compiler.maxBytecodeOps, 128) × 32 B`). Default seed `N = maxSurfaces > 0 ? maxSurfaces : (cfg.maxBindlessRecords > 0 ? cfg.maxBindlessRecords : max(cfg.initialTableCapacity, 64))`. |
| `ensureSurfaceCapacity(requiredSurfaces)` | Dynamically reallocates `stackBuf_`, `recordBuf_`, `graphInputBuf_` to `max(requiredSurfaces, maxSurfaces_ * 2)` whenever a batch exceeds current capacity. |
| `evaluateBatchGpu(queue, stacks, outRecords, copyInputs=true, copyOutputs=true)` | Auto-grows via `ensureSurfaceCapacity` when `allowUnboundedTableGrowth \|\| maxBindlessRecords == 0`. Set `copyInputs=false, copyOutputs=false` for zero-copy resident-buffer steady-state frames (returns exact GPU kernel microseconds `GPUEndTime - GPUStartTime`). |
| `evaluateBytecodeGpu(queue, compiled, inputs, outRecords)` | Copies `compiled.bytecode` and `inputs`, dispatches `substrateEvalBytecodeKernel`, returns GPU µs. |
| `runWhiteFurnaceAuditGpu(queue, outGpuUs, outRaw)` | Auto-resizes White-Furnace GPU buffers if `suite.records.size() > maxWfRecords_` or `angles > maxWfAngles_`, dispatches `substrateWhiteFurnaceKernel`, returns `WhiteFurnaceAuditReport`. |
| `recordBuffer()` / `stackBuffer()` / `graphInputBuffer()` / `bindlessRecordTableBytes()` | Direct `id<MTLBuffer>` handles to bind into downstream `ClusteredPBR`, `HybridReflections`, `VoxelIrradiance`, Physics, and Audio encoders. |

---

## 10. Strict JSON Configuration Schema (`substrate_material_config.json`)

**Mirrored File:** `OrraMetal/Engine/Config/Materials/substrate_material_config.json` (47 lines)
**Loader:** `SubstrateMaterialConfig::loadDefaultConfig(registry)` (`finishStrict()` rejects unknown keys).

| JSON Key Path | Type | Default | Valid Range | Purpose |
| :--- | :---: | :---: | :---: | :--- |
| `schema_version` | `uint` | `1` | `== 1` | Schema compatibility guard |
| `enabled_by_default` | `bool` | `true` | `bool` | Default-on engine activation flag |
| `initial_table_capacity` | `uint` | `256` | `[16, 16777216]` | Initial `SubstrateMaterialTable` reserve seed |
| `max_bindless_records` | `uint` | `65536` | `[0, 16777216]` | Policy ceiling when `allow_unbounded_table_growth == false` (`0` = unbounded); also initial GPU surface seed when `maxSurfaces == 0` |
| `allow_unbounded_table_growth` | `bool` | `true` | `bool` | Enables automatic growth past `max_bindless_records` on both CPU table and GPU buffers |
| `gpu_threadgroup_size` | `uint` | `256` | `[32, 1024]` | Compute threadgroup width (clamped to PSO max) |
| `cpu_parallel_min_batch` | `uint` | `256` | `[1, 16777216]` | Minimum batch size before engaging 18-core thread team |
| `cpu_parallel_chunk_size` | `uint` | `64` | `[1, 65536]` | Dynamic work-stealing chunk granularity |
| `white_furnace.max_allowed_albedo` | `float` | `1.0` | `[0.5, 1.001]` | Strict upper energy-conservation bound |
| `white_furnace.min_allowed_albedo` | `float` | `0.0` | `[0.0, 0.5]` | Strict non-negativity bound |
| `white_furnace.roughness_steps` | `uint` | `11` | `[2, 1025]` | Roughness sweep steps across `[0.0, 1.0]` |
| `white_furnace.cos_theta_min` | `float` | `0.05` | `[0.01, 0.5]` | Minimum grazing elevation cosine |
| `white_furnace.cos_theta_steps` | `uint` | `10` | `[2, 1025]` | Elevation angle steps across `[cos_theta_min, 1.0]` |
| `white_furnace.hemisphere_samples` | `uint` | `1024` | `[32, 65536]` | Requested 3-strategy MIS quadrature samples per integral |
| `white_furnace.ideal_white_min_albedo` | `float` | `0.94` | `[0.5, 1.0]` | Lower energy floor for ideal white conductor/dielectric controls |
| `white_furnace.max_gpu_records` | `uint` | `512` | `[16, 1048576]` | Initial GPU White-Furnace record buffer capacity (auto-grows) |
| `white_furnace.max_gpu_angles` | `uint` | `64` | `[2, 1025]` | Initial GPU White-Furnace angle buffer capacity (auto-grows) |
| `physics.washburn_skin_depth_m` | `float` | `0.012` | `[0.001, 0.25]` | Active capillary weathered skin depth (m) |
| `physics.water_density_kg_m3` | `float` | `998.2` | `[900, 1100]` | Liquid water density ($\text{kg/m}^3$) |
| `physics.water_viscosity_pa_s` | `float` | `0.001002` | `[1e-4, 0.1]` | Dynamic viscosity of liquid water ($\text{Pa}\cdot\text{s}$) |
| `physics.water_surface_tension_n_m` | `float` | `0.0728` | `[0.01, 0.2]` | Air-water surface tension ($\text{N/m}$) |
| `physics.water_ior` | `float` | `1.333` | `[1.2, 1.5]` | Rainwater index of refraction ($F_0 = 0.0204$) |
| `physics.water_electrical_conductivity_s_m` | `float` | `0.05` | `[1e-5, 10.0]` | Rainwater electrolyte conductivity ($\text{S/m}$) |
| `physics.brine_electrical_conductivity_s_m` | `float` | `5.0` | `[0.1, 50.0]` | Seawater/brine conductivity at `35 g/kg` ($\text{S/m}$) |
| `physics.oil_default_ior` | `float` | `1.47` | `[1.3, 1.8]` | Default oil thin-film IOR |
| `physics.oil_default_thickness_nm` | `float` | `350.0` | `[10, 2000]` | Default oil thin-film interference thickness (nm) |
| `physics.ice_ior` | `float` | `1.309` | `[1.2, 1.5]` | Ice index of refraction ($F_0 = 0.0179$) |
| `physics.porous_darken_power` | `float` | `1.35` | `[0.1, 4.0]` | Lekner-Dorf porous wet darkening exponent |
| `physics.hydroplane_film_scale_mm` | `float` | `0.45` | `[0.05, 5.0]` | Characteristic water film thickness for hydroplaning friction drop (mm) |
| `physics.freeze_ramp_upper_k` | `float` | `0.5` | `[0.05, 5.0]` | Freezing smoothstep upper offset above $T_f$ (K) |
| `physics.freeze_ramp_lower_k` | `float` | `1.5` | `[0.05, 10.0]` | Freezing smoothstep lower offset below $T_f$ (K) |
| `physics.frost_glaze_friction` | `float` | `0.075` | `[0.02, 0.4]` | Glaze / black-ice target friction |
| `physics.frost_rime_friction` | `float` | `0.28` | `[0.05, 0.8]` | Crystalline hoarfrost / rime target friction |
| `physics.frost_crust_toughness_j_m2` | `float` | `1.8` | `[0.2, 25.0]` | Brittle ice crust fracture toughness ($\text{J/m}^2$) |
| `physics.glint_max_weight` | `float` | `0.32` | `[0.0, 0.35]` | Maximum crystalline frost specular glint blend weight |
| `compiler.reject_osl_nodes` | `bool` | `true` | `bool` | Documents mandatory OSL rejection (enforced unconditionally in compiler) |
| `compiler.max_subgraph_depth` | `uint` | `16` | `[1, 1024]` | Maximum recursive `SubgraphGroup` nesting depth |
| `compiler.max_bytecode_ops` | `uint` | `128` | `[8, 65536]` | Max compiled ops (bytecode VM executes up to 128; native MSL supports up to 65,536) |
| `compiler.max_registers` | `uint` | `16` | `[4, 256]` | Max register index (bytecode VM has 16; native MSL dynamically emits up to 256) |

---

## 11. Apple M5 Max Performance Roofline & Memory Scorecard vs. UE 5.9

Measured by `tests/SubstrateMaterialsTest.mm` Suite 5 across `N = 65,536` dynamic weathered surfaces on Apple M5 Max (40-core Metal GPU, 546 GB/s unified memory bandwidth, 18-core ARM64 CPU):

### 11.1 Verified GPU Bandwidth Roofline (`substrateEvaluateBatchKernel`)

- **Traffic per surface:** `128 B` (`SubstrateStack` read) + `64 B` (`GpuMaterialRecord` write) = **`192 B/surface`** → `12.58 MB` total for `65,536` surfaces.
- **Measured M5 Max GPU p50 latency:** **`27.1 µs`** (**2.42 billion surfaces/sec** throughput!).
- **Achieved Effective Memory Bandwidth:** `12,582,912 B / 27.1 µs` = **`464.6 GB/s` = `85.1%` of M5 Max 546 GB/s theoretical DRAM peak**!

```mermaid
xychart-beta
    title "Apple M5 Max Memory Bandwidth Roofline Utilization (GB/s)"
    x-axis "Workload" ["Substrate 65K Batch (27.1 us)", "M5 Max DRAM Theoretical Peak"]
    y-axis "Bandwidth (GB/s)" 0 --> 600
    bar [464.6, 546.0]
```

### 11.2 Memory Footprint Scorecard: OrraMetal vs. UE 5.9 (`N = 65,536` Active Surfaces)

- **OrraMetal Unified Bindless Table:** `64 B / surface` × `65,536` = **`4.00 MiB`** shared simultaneously across Rendering, Reflections, Lighting, Physics, Acoustics, Destruction, and AI.
- **Unreal Engine 5.9 Conservative Bound (`1,024 B / instance`):** **`64.0 MiB`** (**`16.0×`** larger).
- **Unreal Engine 5.9 Realistic Stack (`UMaterialInstanceDynamic` ~1,152 B + `UPhysicalMaterial` ~384 B + `FSubstrateData` ~96 B = `1,632 B / instance`):** **`102.0 MiB`** (**`25.5×`** larger).

```mermaid
xychart-beta
    title "Memory Footprint for 65,536 Dynamic Materials (MiB, Lower Is Better)"
    x-axis "Engine Layout" ["OrraMetal 64B Unified", "UE 5.9 Conservative 1024B", "UE 5.9 Realistic 1632B"]
    y-axis "Memory (MiB)" 0 --> 110
    bar [4.0, 64.0, 102.0]
```

### 11.3 White-Furnace Directional Albedo Conservation Across Roughness (`IdealWhite` vs. Single-Scattering Loss)

```mermaid
xychart-beta
    title "White-Furnace Directional Albedo E(mu=0.5) vs Roughness (Kulla-Conty MS vs Uncompensated GGX)"
    x-axis "Roughness" [0.0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0]
    y-axis "Hemispherical Albedo E" 0.4 --> 1.02
    line "OrraMetal IdealWhite Conductor (MS Compensated)" [0.985, 0.980, 0.976, 0.974, 0.971, 0.968, 0.964, 0.960, 0.955, 0.950, 0.945]
    line "Energy Limit (1.000 Hard Ceiling)" [1.000, 1.000, 1.000, 1.000, 1.000, 1.000, 1.000, 1.000, 1.000, 1.000, 1.000]
    line "Uncompensated Single-Scatter GGX (kGgxEavgLut)" [1.000, 0.999, 0.995, 0.974, 0.952, 0.904, 0.835, 0.751, 0.656, 0.559, 0.409]
```

---

## 12. Custom Material Graph Authoring Cookbook

### Recipe 1: Multi-Layer Wet Rusted Iron Graph with Nested `SubgraphGroup` → Dual Compilation & Strict `-Werror` MSL Execution

```cpp
#include "Engine/Materials/SubstrateMaterial.hpp"
using namespace engine::materials;

CompiledMaterialGraph buildWetRustedIronGraph( const MaterialCompilerConfig& compilerCfg ) {
    // Nested reusable wetness & Washburn subgroup
    auto wetGroup = std::make_shared<MaterialGraph>();
    wetGroup->name = "WetnessAndWashburnGroup";
    wetGroup->nodes = {
        // r[4] = moisture/runoff weathering mask (tau = 120 hr)
        MaterialNode{ "MoistureMask", "", MaterialNodeKind::WeatheringMask, 4, 0, 0, 0, /*aux=*/0, 0, { 120.f, 0, 0, 0 }, nullptr },
        // r[5] = rust porosity (0.42), r[6] = storm duration (300 s), r[7] = rain film (0.55 mm)
        MaterialNode{ "RustPorosity", "", MaterialNodeKind::Constant, 5, 0, 0, 0, 0, 0, { 0.42f, 0, 0, 0 }, nullptr },
        MaterialNode{ "StormSec",     "", MaterialNodeKind::Constant, 6, 0, 0, 0, 0, 0, { 300.f, 0, 0, 0 }, nullptr },
        MaterialNode{ "RainFilmMm",   "", MaterialNodeKind::Constant, 7, 0, 0, 0, 0, 0, { 0.55f, 0, 0, 0 }, nullptr },
        // r[8] = Washburn imbibition state (poreRadius = 6 um)
        MaterialNode{ "Washburn",     "", MaterialNodeKind::WashburnWetness, 8, 5, 6, 7, 0, 0, { 0, 0, 0, 6e-6f }, nullptr },
        // Apply LiquidFilmSlab (aux=3, kind=kLiquidRainwater)
        MaterialNode{ "ApplyRain",    "", MaterialNodeKind::SlabLayer, 0, /*cov=*/4, /*mm=*/7, 0, /*aux=*/3, kLiquidRainwater, { 0.55f, 1.333f, 300.f, 0 }, nullptr },
    };

    MaterialGraph root{};
    root.name = "WeatheredWetForgedIron";
    root.basePresetId = kSubstrateForgedIron;
    root.nodes = {
        MaterialNode{ "WorldPos",  "", MaterialNodeKind::WorldPos,       0, 0, 0, 0, 0, 0, {}, nullptr },
        MaterialNode{ "RustTex",   "", MaterialNodeKind::TextureSample,  1, 0, 0, 0, /*slot=*/2, 0, { 0.5f, 0.5f, 0.1f, 0.2f }, nullptr },
        MaterialNode{ "OxMask",    "", MaterialNodeKind::WeatheringMask, 2, 0, 0, 0, /*aux=*/1, 0, { 200.f, 0, 0, 0 }, nullptr },
        MaterialNode{ "ModRust",   "", MaterialNodeKind::Multiply,       3, 1, 2, 0, 0, 0, {}, nullptr },
        MaterialNode{ "ClampRust", "", MaterialNodeKind::Clamp,          3, 3, 0, 0, 0, 0, { 0.15f, 0.95f, 0, 0 }, nullptr },
        MaterialNode{ "RustUm",    "", MaterialNodeKind::Constant,       9, 0, 0, 0, 0, 0, { 65.f, 0, 0, 0 }, nullptr },
        MaterialNode{ "ApplyRust", "", MaterialNodeKind::SlabLayer,      0, /*cov=*/3, /*um=*/9, 0, /*aux=*/1, kOxideRust, { 0.85f, 0.28f, 0.095f, 65.f }, nullptr },
        MaterialNode{ "WetGroup",  "", MaterialNodeKind::SubgraphGroup,  0, 0, 0, 0, 0, 0, {}, wetGroup },
    };

    auto res = MaterialGraphCompiler::compile( root, compilerCfg );
    if ( !res ) {
        throw std::runtime_error( res.error().nodePath + ": " + res.error().message );
    }
    return std::move( res ).value();
}
```

### Recipe 2: Wide Complex Material Graph (48 Registers / 160 Ops) via Dynamic Native MSL Emitter

```cpp
// Override compiler limits (up to 256 registers and 65,536 ops)
MaterialCompilerConfig wideCfg = subCfg.compiler;
wideCfg.maxRegisters   = 64u;
wideCfg.maxBytecodeOps = 256u;

auto compiled = MaterialGraphCompiler::compile( my160OpGraph, wideCfg );
// IMPORTANT: Because this graph uses >16 registers and >128 ops, execute
// compiled.value().metalSource via MTLDevice (compiledGraphKernel_<Name>)
// rather than the fixed 16-reg/128-op bytecode VM!
```

### Recipe 3: Automated CI White-Furnace Energy-Conservation Gate (CPU + GPU)

```objc
SubstrateMaterialGpuEngine subGpu{};
std::string err;
if ( !subGpu.initialize( gpu, subMetalLib, subCfg, 65536u, &err ) )
    throw std::runtime_error( err );

double gpuAuditUs = 0.0;
const WhiteFurnaceAuditReport gpuRep = subGpu.runWhiteFurnaceAuditGpu( queue, &gpuAuditUs );
if ( !gpuRep.passed ) {
    throw std::runtime_error( "WHITE-FURNACE GATE FAILED: " + gpuRep.firstViolationDetail );
}
// Guaranteed: 0 <= E(mu) <= 1.000 across all 206 cases x 10 angles = 2,060 integrals!
```

---

## 13. Audit Notes: Verified Header, Emitter & Config Nuances

Direct verification across `SubstrateMaterial.{h,hpp,metal}` and `substrate_material_config.json` surfaced **six concrete engineering nuances**:

1. **Header Banner Comment (`17×17`) vs. Actual Precomputed LUT Size (`33×17`) (`SubstrateMaterial.h:22` vs `261-402`):**
   - Line 22 comment mentions `17x17` GGX LUTs, while the live implementation actually uses higher-resolution **`33×17`** (`561` floats: 33 roughness bins × 17 sqrt-warped cosine bins) for `kGgxEssLut` and `kGgxFp5Lut`, `33` entries for `kGgxEavgLut` and `kGgxFp5AvgLut`, and `17` entries for `kCharlieSheenLut`.
2. **Bytecode VM Static Limits (`16` regs / `128` ops) vs. Native MSL Emitter Dynamic Sizing (up to `256` regs / `65,536` ops) (`SubstrateMaterial.h:75-76, 2450-2461` vs `SubstrateMaterial.hpp:115-116, 391-392`):**
   - Raising `compiler.max_registers` (`> 16`) or `compiler.max_bytecode_ops` (`> 128`) works cleanly in `MaterialGraphCompiler::compile()` and its emitted native MSL kernel (`compiled.metalSource`), which allocates `float4 r[emittedRegCount]` dynamically.
   - However, `evalMaterialBytecode()` (used by both CPU VM and `substrateEvalBytecodeKernel`) still uses a fixed `SubF4 regs[16]`, masks register indices with `& 15u` (wrapping register `16+` back onto `0..15`), and truncates `opCount` at `128`. Always execute graphs exceeding `16 regs` or `128 ops` through `compiled.metalSource`.
3. **Unconditional OSL Rejection Regardless of `compiler.reject_osl_nodes` (`SubstrateMaterial.hpp:113, 293-301`):**
   - `compiler.reject_osl_nodes` is parsed from JSON (`default: true`), yet `validateAndFlatten()` rejects `MaterialNodeKind::ShaderNodeScript` and `hasForbiddenOslTag(externalTypeTag)` unconditionally. Setting `reject_osl_nodes: false` in an override file will **not** permit OSL nodes.
4. **Native MSL Emitter Hardcodes `1.333f` for `SlabLayer(aux=3)` Default Water IOR (`SubstrateMaterial.h:2566` vs `SubstrateMaterial.hpp:553`):**
   - When `op.imm[1] <= 1.0f` on a Liquid `SlabLayer` node, `evalMaterialBytecode()` falls back to `phys.waterIor`, whereas `emitNativeMetalSource()` emits literal `1.333f`. If overriding `physics.water_ior` away from `1.333`, specify `params[1]` explicitly on the Liquid `SlabLayer` node for exact bytecode-vs-native parity.
5. **Derived Unpack Fields on 64-Byte `GpuMaterialRecord` (`SubstrateMaterial.h:1325-1347`):**
   - `unpackGpuMaterialRecord()` derives `clearcoatF0` from `flags` (`Frosted → 0.0179`, `WetFilm → 0.0204`, else `0.0400`), approximates `poreSaturation01 = wetness01 * saturate(porosity * 2.0)`, and approximates `glintWeight01 = frostFraction01 * 0.28f` (ignoring custom `crystalSizeMm` / `glintMaxWeight` after packing).
6. **GPU Batch Truncation vs. CPU Exception When `allow_unbounded_table_growth == false` (`SubstrateMaterial.hpp:910-916` vs `1123-1127`):**
   - With `allow_unbounded_table_growth: false` and `max_bindless_records > 0`, CPU `SubstrateMaterialTable::appendRecord()` / `resize()` throws `std::overflow_error`, while `SubstrateMaterialGpuEngine::evaluateBatchGpu()` silently clamps `n = min(stacks.size(), maxSurfaces_)`. Call `ensureSurfaceCapacity()` explicitly or leave `allow_unbounded_table_growth: true`.

---

## 14. Troubleshooting & Diagnostic Runbook

| Symptom | Root Cause | Verification & Remediation |
| :--- | :--- | :--- |
| **`MaterialCompileError::ForbiddenOslNode`** | Blender/MaterialX export included a `ShaderNodeScript` node or an `externalTypeTag` containing `"ShaderNodeScript"` / `".osl"` inside a nested `SubgraphGroup`. | Read `err.nodePath` (exact slash-separated group breadcrumb). Replace the OSL script with native `WeatheringMask`, `WashburnWetness`, `ThinFilm`, `TextureSample`, `Mix`/`Multiply`/`Smoothstep`, and `SlabLayer` nodes. |
| **Graph with `> 16` registers or `> 128` ops produces corrupted output in `evaluateBytecodeGpu`** | Bytecode VM (`evalMaterialBytecode`) wraps register indices mod `16` and caps execution at `128` ops. | Compile and dispatch `compiled.metalSource` (`compiledGraphKernel_<Name>`) instead of `substrateEvalBytecodeKernel`, or compact registers to `0..15` and ops to `<= 128`. |
| **White-Furnace Gate fails with `Energy gain E > 1.000`** | Custom modified BRDF/LUT or `albedo`/`f0` written outside `[0.005, 0.985]` / `[0.012, 0.985]`, or `glintWeight01 > 0.35`. | Inspect `rep.firstViolationDetail` (exact label + `cosTheta`). Ensure all `GpuMaterialRecord`s originate from `evaluateSubstrateToGpuRecord()` or clamp `f0 <= 0.985`, `albedo <= 0.985`, and preserve the reciprocal Kulla-Conty / Charlie / Airy attenuation factors. |
| **White-Furnace Gate fails with `idealWhiteConductorMinAlbedo < 0.94`** | Kulla-Conty multiscattering disabled or `kMsConserv` lowered too aggressively. | Verify `kGgxEssLut`, `kGgxFp5Lut`, `kGgxEavgLut`, `kGgxFp5AvgLut` are untouched and `hemisphere_samples >= 256`. |
| **Oil slick shows no rainbow iridescence** | `liquid.kind != kLiquidOilSlick`, or `thinFilmNm <= 1.0`, or `clearcoatWeight <= 1e-4`. | Set `stack.liquid = {kLiquidOilSlick, 0.04f, 350.f, 1.47f, 60.f, 1.0f}` (or use `makePresetStack(kSubstrateOilSlick)`). Confirm `kGpuMatFlagOilThinFilm` is set on output. |
| **Scratching rusted iron does not reveal shiny metal** | `stack.base.scratch01` not set, or `stack.oxide.coverage01` re-applied after evaluation. | Set `stack.base.scratch01` toward `0.95..1.0` before calling `evaluateSubstrateStack()`. Both `OxideOrPatinaSlab` and `DepositSlab` scale effective coverage by `(1 - scratch01)`. |
| **Emitted native Metal shader fails `-Werror` compilation** | Invalid characters in `MaterialGraph::name` or missing `SubstrateMaterial.h` include path. | `sanitizeIdentifier()` strips invalid identifier characters automatically; ensure `#include "SubstrateMaterial.h"` resolves in your Metal compile include search path (or inline `SubstrateMaterial.h` as in `SubstrateMaterialsTest.mm:808`). |
| **Wet rusted iron fails to boost electrical conductivity or seal 8 kHz audio** | `liquid.thicknessMm` too thin (`< 0.05 mm`) or `surfaceTempK` below `271.65 K` (froze liquid water into insulating ice!). | Check `out.wetness01` vs `out.frostFraction01` and `out.surfaceTempK`. Liquid film must be above `T_freeze` (`273.1525 - 0.054 * salinity`) and thick enough relative to `depositThickMm * 0.75`. |

---

## 15. Complete Oxide & Deposit Multi-Physics Calibration Tables & 8-Band ISO-3382 Acoustics

Every `OxideKind` and `DepositKind` inside `evaluateSubstrateStack()` (`SubstrateMaterial.h:1428-1656`) applies physically calibrated optical, mechanical, electrical, thermal, and acoustic overrides rather than tint-only blends.

### 15.1 `OxideOrPatinaSlab` Physical Property Matrix (`SubstrateMaterial.h:1437-1495`)

| `OxideKind` | Enum | Optical $\tau$ ($\mu$m) | $\phi_{\text{ox}}$ | $\mu_{\text{ox}}$ | $e_{\text{ox}}$ | $G_{c,\text{ox}}$ ($\text{J/m}^2$) | $\sigma_{e,\text{ox}}$ (S/m) | $k_{\text{th,ox}}$ (W/m·K) | $Z_{\text{ox}}$ (Rayl) | Acoustic $\alpha_{\text{hi}}$ | Special Mechanics |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| `kOxidePatina` *(default)* | `3` | `22.0` | `0.02` | `0.64` | `0.14` | `35.0` | `1.0e-5` | `1.20` | `4.5e6` | `0.24` | Generic aged patina / mineral crust |
| `kOxideRust` | `1` | `22.0` | `0.42` | `0.72` | `0.12` | `22.0` | `2.0e-4` | `0.85` | `3.8e6` | `0.34` | High porosity (`0.42`) enables rapid Washburn capillary wetting & Beer-Lambert wet darkening; Ohm's law series resistance isolates underlying iron |
| `kOxideVerdigris` | `2` | `22.0` | `0.34` | `0.66` | `0.15` | `28.0` | `1.0e-5` | `1.40` | `4.2e6` | `0.28` | Copper/bronze carbonate crust |
| `kOxideTarnish` | `4` | `8.0` | `0.05` | `1.05 * mu_base` | `0.92 * e_base` | `0.85 * Gc_base` | `0.50` | `0.75 * k_base` | `0.85 * Z_base` | `0.08` | **Airy Thin-Film Trigger:** if `thicknessUm < 0.25` (`< 250 nm`), sets `thinFilmNm = thicknessUm * 1000` and `thinFilmIor = 2.15` (heat-temper iridescence!) |
| `kOxidePaintCoat` | `5` | `22.0` | `0.04` | `0.54` | `0.22` | `120.0` | `1.0e-11` | `0.25` | `2.4e6` | `0.12` | Insulating dielectric lacquer/paint; UV-bleaches (`0.75 * uvBleach`) and chalks (`+0.18 * uvBleach`) identically to organic dielectrics |

*Shared oxide blending constants:* Pore radius blends toward `6.0 µm`, sorptivity blends toward `oxPorosity * 0.08`, advancing contact angle blends toward `58.0°`, anisotropy scales down by `(1 - wOx)`, metallic scales down by `(1 - wOx)`, and acoustic band $b \in [0..7]$ blends toward `0.04 + oxAbsHi * (b/7)^2`.

### 15.2 `DepositSlab` Physical Property Matrix (`SubstrateMaterial.h:1531-1656`)

| `DepositKind` | Enum | Albedo (Dry → Wet) | Rough (Dry → Wet) | $F_0$ | Sheen / SSS | $\phi_d$ | $\mu_d$ (Dry → Wet) | $e_d$ | $G_{c,d}$ ($\text{J/m}^2$) | $\sigma_{e,d}$ (S/m) | $k_{\text{th},d}$ | $Z_d$ (Rayl) | $d_{\text{opt}}$ / $d_{\text{mech}}$ (mm) | $\alpha_{\text{low}}$ / $\alpha_{\text{high}}$ |
| :--- | :---: | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `kDepositMud` | `1` | `(.155,.120,.085)` → `(.068,.050,.034)` | `0.78 → 0.36` | `0.038 → 0.024` | `0 / 0` | `0.52` | `0.56 → 0.24` | `0.03` | `3.0` | `2e-3 → 0.35` | `1.05` | `1.6e6` | `0.55 / 1.80` | `0.12 / 0.58` |
| `kDepositSnow` | `2` | `(.860,.890,.930)` | `0.76` | `0.018` | `0.25 / 0.48` | `0.78` | `0.30` | `0.03` | `1.2` | `1e-7` | `0.20` | `1.2e5` | `1.50 / 4.00` | `0.16 / 0.88` |
| `kDepositDust` | `3` | `(.280,.255,.220)` | `0.91` | `0.035` | `0 / 0` | `0.48` | `0.68` | `0.06` | `4.0` | `1e-9` | `0.35` | `9.0e5` | `0.45 / 2.50` | `0.06 / 0.42` |
| `kDepositMossLichen` | `4` | `(.068,.155,.044)` | `0.82` | `0.032` | `0.38 / 0.22` | `0.66` | `0.52 → 0.28` | `0.04` | `14.0` | `1e-4 → 0.08` | `0.28` | `2.6e5` | `0.90 / 2.20` | `0.12 / 0.74` |
| `kDepositSootChar` | `5` | `(.025,.024,.026)` | `0.93` | `0.028` | `0 / 0` | `0.60` | `0.58` | `0.05` | `6.0` | `0.02` *(graphitic)* | `0.18` | `4.5e5` | `0.25 / 1.50` | `0.09 / 0.62` |

### 15.3 8-Band ISO-3382 Acoustic Absorption Curves (63 Hz – 8 kHz)

Every `GpuMaterialRecord` packs 8 octave-band absorption coefficients (`acousticAbsorption8[0..7]`) matching ISO-3382 room acoustics (`63, 125, 250, 500, 1000, 2000, 4000, 8000 Hz`). Observe how physical layering naturally changes room reverb and footstep coloration without audio-engineer overrides:
- **Dry Rusted Iron:** Open porous iron oxide absorbs `~30%+` at `8 kHz` (dull, muted metallic impact).
- **Wet Rusted Iron (`0.50 mm` rainwater):** Water seals open oxide micro-pores (`sealDepthMm = 0.30 mm`), dropping `8 kHz` absorption and raising `8 kHz` specular acoustic reflection by `> +0.08` (crisp, bright wet clang!).
- **Granite + `4 mm` Damp Moss (`kDepositMossLichen`) or `Snow`:** Quarter-wavelength porous absorption ramps up quadratically with frequency (`tF^2`), lifting `4 kHz–8 kHz` absorption from `0.045` (bare granite) to `0.60–0.85` (muffled outdoor acoustics).

```mermaid
xychart-beta
    title "ISO-3382 8-Band Acoustic Absorption vs Octave Center Frequency (Hz)"
    x-axis "Octave Band (Hz)" ["63", "125", "250", "500", "1k", "2k", "4k", "8k"]
    y-axis "Absorption Coefficient (0..1)" 0 --> 0.95
    line "Bare Granite (Hard Stone)" [0.015, 0.016, 0.017, 0.021, 0.025, 0.030, 0.037, 0.045]
    line "Wet Rusted Iron (Pores Sealed)" [0.028, 0.030, 0.034, 0.042, 0.051, 0.060, 0.068, 0.074]
    line "Dry Rusted Iron (Porous Oxide)" [0.036, 0.041, 0.056, 0.082, 0.118, 0.165, 0.223, 0.292]
    line "Granite + 2 mm Wet Mud" [0.050, 0.064, 0.098, 0.155, 0.236, 0.340, 0.455, 0.560]
    line "Snow Preset (High-Freq Muffle)" [0.150, 0.164, 0.208, 0.280, 0.382, 0.512, 0.672, 0.860]
```

---

## 16. Exact Precomputed Energy-Conservation LUT Tables & Grazing Accuracy Derivation

### 16.1 Exact 1D LUT Values (`SubstrateMaterial.h:385-402`)

#### `kGgxEavgLut[33]` & `kGgxFp5AvgLut[33]` (Indexed by `rough = i / 32`, `i = 0..32`)

| Index `i` | Roughness $r = i/32$ | `kGgxEavgLut[i]` ($E_{\text{avg}}$) | `kGgxFp5AvgLut[i]` ($E_{F_5,\text{avg}}$) | Single-Scatter Energy Deficit $1 - E_{\text{avg}}$ |
| :---: | :---: | :---: | :---: | :---: |
| `0` | `0.00000` | `0.999972` | `0.048223` | `0.000028` |
| `2` | `0.06250` | `0.999938` | `0.048163` | `0.000062` |
| `4` | `0.12500` | `0.999273` | `0.047132` | `0.000727` |
| `6` | `0.18750` | `0.996868` | `0.044465` | `0.003132` |
| `8` | `0.25000` | `0.990963` | `0.040138` | `0.009037` |
| `10` | `0.31250` | `0.973572` | `0.034658` | `0.026428` |
| `12` | `0.37500` | `0.952129` | `0.029011` | `0.047871` |
| `14` | `0.43750` | `0.920342` | `0.023603` | `0.079658` |
| `16` | `0.50000` | `0.882579` | `0.018861` | `0.117421` |
| `18` | `0.56250` | `0.834898` | `0.014877` | `0.165102` |
| `20` | `0.62500` | `0.780486` | `0.011652` | `0.219514` |
| `22` | `0.68750` | `0.720277` | `0.009099` | `0.279723` |
| `24` | `0.75000` | `0.656497` | `0.007116` | `0.343503` |
| `26` | `0.81250` | `0.591482` | `0.005574` | `0.408518` |
| `28` | `0.87500` | `0.527511` | `0.004399` | `0.472489` |
| `30` | `0.93750` | `0.466327` | `0.003486` | `0.533673` |
| `32` | `1.00000` | `0.409399` | `0.002788` | `0.590601` |

*Why uncompensated GGX fails physically:* At `roughness = 1.0`, single-scattering GGX discards **`59.06%`** of incoming energy (`E_avg = 0.409399`) because microfacet inter-reflections are ignored! OrraMetal's Kulla-Conty multiscattering term restores that missing `59.06%` energy strictly within `[0.94, 0.99751]` without ever crossing `1.000`.

#### `kCharlieSheenLut[17]` (Indexed Linearly by `mu = i / 16`, `i = 0..16`, Charlie $\alpha = 0.45$)

| Index `i` | $\mu = \cos\theta$ | $E_{\text{sheen}}(\mu)$ | Index `i` | $\mu = \cos\theta$ | $E_{\text{sheen}}(\mu)$ |
| :---: | :---: | :---: | :---: | :---: | :---: |
| `0` | `0.0000` | `0.94620` | `9` | `0.5625` | `0.17620` |
| `1` | `0.0625` | `0.75902` | `10` | `0.6250` | `0.14342` |
| `2` | `0.1250` | `0.62031` | `11` | `0.6875` | `0.11485` |
| `3` | `0.1875` | `0.51698` | `12` | `0.7500` | `0.08998` |
| `4` | `0.2500` | `0.43416` | `13` | `0.8125` | `0.06840` |
| `5` | `0.3125` | `0.36540` | `14` | `0.8750` | `0.04977` |
| `6` | `0.3750` | `0.30711` | `15` | `0.9375` | `0.03378` |
| `7` | `0.4375` | `0.25709` | `16` | `1.0000` | `0.02021` |
| `8` | `0.5000` | `0.21382` | — | — | — |

### 16.2 Why `kMsConserv` Ramps Smoothly Over `roughness ∈ [0.04, 0.24]`

At very smooth roughness (`r < 0.15`), single-scattering $E_{\text{ss}}(\mu)$ is already `0.985..0.9999`, so $(1 - E_{\text{ss}})$ and $(1 - E_{\text{avg}})$ both approach `0` (ratio of small finite-quadrature numbers). Modulating $F_{\text{ms}}$ by `kMsConserv = mix(0.80, 0.985, smoothstep(0.04, 0.24, roughness))` (`SubstrateMaterial.h:2174`) guarantees that tiny bilinear LUT interpolation errors near $r \to 0$ can never push the combined single + multiple scattering sum over `1.000`, while retaining `98.5%` multiscattering efficiency across rough surfaces (`r >= 0.24`).

### 16.3 Airy Thin-Film Worked Spectral Reference (`evalThinFilmAiryRgb`)

For a dielectric or metallic substrate coated with a thin film of thickness $d_{\text{nm}}$ and refractive index $n_2$, `evalThinFilmAiryRgb()` evaluates exact round-trip optical phase $\phi(\lambda) = 4\pi n_2 d_{\text{nm}} \cos\theta_2 / \lambda$ at **615 nm (R)**, **540 nm (G)**, and **455 nm (B)**:

| Scenario | $d_{\text{nm}}$ | Film $n_2$ | Substrate $(n_3, k_3)$ | Physical Appearance |
| :--- | :---: | :---: | :---: | :--- |
| **350 nm Oil Slick on Granite** (`Suite 2B`) | `350 nm` | `1.47` | `(1.54, 0.0)` | Strong angle-dependent iridescent hue shift between normal ($\cos\theta=1.0$) and oblique ($\cos\theta=0.45$) incidence (`chromaNormal > 0.01`, `angleShift > 0.02`) |
| **65 nm Heat-Tempered Steel Oxide** (`Suite 1`) | `65 nm` (`0.065 µm`) | `2.15` | `(2.85, 3.20)` | Classic blacksmith temper colors (straw → violet → blue shift with increasing oxide thickness) |
| **Water Puddle (`thinFilmNm = 0`)** | `0 nm` | `1.333` | Any | Bypasses Airy interference (`thinFilmThicknessNm <= 1.0`); uses standard dielectric clearcoat ($F_0 = 0.0204$) |

---

## 17. Native Metal Shader Emission Reference & DCC/Blender OSL-Free Export Mapping

### 17.1 Exact Structure of Emitted Native Metal Source (`emitNativeMetalSource`)

When `MaterialGraphCompiler::compile(graph, cfg)` succeeds, `compiled.metalSource` is a self-contained, `-Werror`-clean Metal compilation unit with the following exact structure:

```metal
// Auto-generated native Metal Material Graph: <graphName>
// Pure native Metal nodes (OSL ShaderNodeScript strictly forbidden).
#ifndef ORRA_ENGINE_MATERIALS_SUBSTRATE_MATERIAL_H_INCLUDED
#include "SubstrateMaterial.h"
#endif
using namespace metal;
using namespace engine::materials;

inline SubstrateStack evalCompiledGraph_<SanitizedName>(
    MaterialGraphSampleInput in, SubstratePhysicsParams phys ) {
    using namespace sub_detail;
    SubstrateStack stack = makePresetStack( <basePresetId>u );
    float4 r[<emittedRegCount>]; // Dynamically sized up to 256 registers!
    for ( uint32_t i = 0u; i < <emittedRegCount>u; ++i ) {
        r[i] = float4( 0.0f );
    }
    (void)in;
    (void)phys;
    // ... unrolled native MSL statements for every flattened op[0 .. opCount-1] ...
    return stack;
}

kernel void compiledGraphKernel_<SanitizedName>(
    constant SubstrateBatchUniforms&       u          [[buffer( 0 )]],
    device const MaterialGraphSampleInput* inputs     [[buffer( 1 )]],
    device GpuMaterialRecord*              outRecords [[buffer( 2 )]],
    uint gid [[thread_position_in_grid]] ) {
    if ( gid >= u.count ) { return; }
    const SubstratePhysicsParams phys = u.phys;
    const SubstrateStack st = evalCompiledGraph_<SanitizedName>( inputs[gid], phys );
    outRecords[gid] = evaluateSubstrateToGpuRecord( st, phys );
}
```

**Identifier Sanitization (`sanitizeIdentifier`):** Every non-alphanumeric / non-underscore character in `graph.name` is replaced with `'_'`; if empty or starting with a digit `0..9`, `'G'` is prepended. Therefore `"WeatheredWetForgedIron"` emits `compiledGraphKernel_WeatheredWetForgedIron`, and `"42-Roof Slate"` emits `compiledGraphKernel_G42_Roof_Slate`.

### 17.2 Blender / MaterialX Native Node Lowering Guide (Zero-OSL Policy)

Because OrraMetal enforces **native Metal shader nodes only** (never falling back to CPU OSL), DCC exporters (including Nell's Blender Night shader graph generator) map Blender nodes directly onto `MaterialNodeKind`:

| Blender / DCC Shader Node | Native `MaterialNodeKind` Lowering | Notes |
| :--- | :--- | :--- |
| `ShaderNodeValue` / `ShaderNodeRGB` | `MaterialNodeKind::Constant` | `params = {r, g, b, a}` |
| `ShaderNodeTexImage` / Procedural Pattern | `MaterialNodeKind::TextureSample` | `srcA = UV/WorldPos reg`, `aux = slot`, `params = {scaleU, scaleV, offU, offV}` |
| `ShaderNodeNewGeometry.Position` | `MaterialNodeKind::WorldPos` | Reads `in.worldPosM` |
| `ShaderNodeNewGeometry.Normal.Z` | `MaterialNodeKind::NormalUp` | Reads `saturate(in.surfaceNormal.z)` |
| `ShaderNodeNewGeometry.Pointiness` | `MaterialNodeKind::Curvature` | Reads `clamp(in.curvature, -1, 1)` |
| `ShaderNodeMix` / `ShaderNodeMixRGB` | `MaterialNodeKind::Mix` | `mix(r[srcA], r[srcB], saturate(r[srcC].x))` |
| `ShaderNodeMath(MULTIPLY)` / `VectorMath` | `MaterialNodeKind::Multiply` | Component-wise `float4` multiply |
| `ShaderNodeClamp` | `MaterialNodeKind::Clamp` | `params[0]=lo`, `params[1]=hi` |
| `ShaderNodeMapRange(SMOOTHSTEP)` | `MaterialNodeKind::Smoothstep` | `params[0]=edge0`, `params[1]=edge1` |
| Custom Moisture / Rust / Moss / UV Group | `MaterialNodeKind::WeatheringMask` + `WashburnWetness` | Direct physical operators |
| Principled Coat / Thin-Film Oil | `MaterialNodeKind::ThinFilm` / `SlabLayer(aux=3)` | Exact Airy thin-film or water clearcoat |
| `ShaderNodeGroup` (nested up to 16+ deep) | `MaterialNodeKind::SubgraphGroup` | Recursively validated & flattened |
| **`ShaderNodeScript` (OSL)** | **FORBIDDEN — REJECTED AT COMPILE TIME** | Must be authored with native nodes; exporter MUST NOT emit OSL nodes or `.osl` tags! |

---

## 18. Downstream Consumer Integration: `ClusteredPBR`, `HybridReflections`, `VoxelIrradiance` GI, Physics & Audio

Because `GpuMaterialRecord` is a single 64-byte bindless table in unified Apple Silicon memory, every engine subsystem reads the exact same buffer (`subGpu.recordBuffer()`):

### 18.1 Metal Shading Consumer (`ClusteredPBR` & `HybridReflections`)

```metal
#include "Engine/Materials/SubstrateMaterial.h"
using namespace metal;
using namespace engine::materials;

inline float3 shadeSurfaceDirectLight(
    device const GpuMaterialRecord* materialTable,
    uint   materialId,
    float3 V_tangent,   // unit view vector in tangent frame (+Z = surface normal)
    float3 L_tangent,   // unit light vector in tangent frame
    float3 lightRadiance ) {
    // 1. Single 64-byte bindless fetch (2 records per Apple Silicon cache line)
    const EvaluatedSubstrate mat = unpackGpuMaterialRecord( materialTable[materialId] );

    // 2. Provably energy-conserving 5-lobe reciprocal BRDF
    const float3 f = evaluateSubstrateBrdf( mat, V_tangent, L_tangent );
    const float ndotl = max( L_tangent.z, 0.0f );
    return f * lightRadiance * ndotl;
}
```

### 18.2 Voxel GI Bounce Injection (`Engine/World/GI/VoxelIrradiance.{h,hpp,metal}`)

When injecting direct lighting or emissive radiance into `VoxelIrradiance` clipmaps, shaders unpack `GpuMaterialRecord` to fetch `mat.albedo * (1.0 - mat.metallic)` as the diffuse bounce reflectance and `mat.roughness` to select specular cone / probe roughness mip bias. Because `GpuMaterialRecord` already incorporates Lekner-Dorf wet darkening, frost whitening, moss growth, and fire charring, **indirect GI bounce color updates automatically in real time as rain wets a street or frost covers a roof!**

### 18.3 Rigid Physics, Destruction & Decima 8-Band Audio Consumers (C++20)

```cpp
void queryPhysicsAndAudioFromBindlessRecord(
    const engine::materials::GpuMaterialRecord& rec,
    float& outCoulombMu,
    float& outRestitution,
    float& outFractureToughnessJm2,
    float& outAcousticImpedanceRayl,
    float (&outIso3382Abs)[8] ) {
    const auto mat = engine::materials::unpackGpuMaterialRecord( rec );
    outCoulombMu            = mat.dynamicFriction;        // Drops automatically on rain, oil, mud, or black ice!
    outRestitution          = mat.restitution;
    outFractureToughnessJm2 = mat.fractureToughnessJm2;   // Collapses on 650K char or brittle frost crust!
    outAcousticImpedanceRayl = mat.acousticImpedanceRayl;
    for ( uint32_t b = 0u; b < 8u; ++b )
        outIso3382Abs[b] = mat.acousticAbsorption[b];     // 63 Hz .. 8 kHz exact band absorption
}
```

---

## 19. Complete Function, Helper & Class Method Reference (`SubstrateMaterial.{h,hpp}`)

### 19.1 Shared Dual-Compiled Free Functions (`SubstrateMaterial.h`)

| Function | Signature | Notes |
| :--- | :--- | :--- |
| `defaultSubstratePhysicsParams` | `SubstratePhysicsParams defaultSubstratePhysicsParams()` | Returns calibrated 80 B default physics block matching `substrate_material_config.json`. |
| `makePresetStack` | `SubstrateStack makePresetStack(uint32_t presetId)` | Clamps invalid `presetId` to `kSubstrateGranite`; seeds liquid/temp layers for `WetSlate`, `WetWool`, `OilSlick`, `Ice`, `Snow`. |
| `packGpuMaterialRecord` | `GpuMaterialRecord packGpuMaterialRecord(const EvaluatedSubstrate& e)` | Packs full evaluated state into exact 64 B bindless record (`UNORM16`, `log10` 16-bit, `UNORM8`). |
| `unpackGpuMaterialRecord` | `EvaluatedSubstrate unpackGpuMaterialRecord(GpuMaterialRecord r)` | Reconstructs full `EvaluatedSubstrate` in ~25 ALU ops on CPU or Metal GPU. |
| `evaluateSubstrateStack` *(2 overloads)* | `EvaluatedSubstrate evaluateSubstrateStack(const SubstrateStack& stack, [const BaseSubstrateDesc& desc,] const SubstratePhysicsParams& phys)` | Evaluates all 5 slabs (`Base -> Oxide -> Deposit -> Char -> Liquid <-> Frost`) with coupled physics. |
| `evaluateSubstrateToGpuRecord` | `GpuMaterialRecord evaluateSubstrateToGpuRecord(const SubstrateStack& stack, const SubstratePhysicsParams& phys)` | Convenience fusion of `evaluateSubstrateStack` + `packGpuMaterialRecord`. |
| `evaluateSubstrateBrdf` | `SubF3 evaluateSubstrateBrdf(const EvaluatedSubstrate& m, SubF3 v, SubF3 l)` | 5-lobe reciprocal energy-conserving BRDF in tangent space (`+Z` normal). |
| `integrateWhiteFurnaceHemisphere` | `WhiteFurnaceSampleResult integrateWhiteFurnaceHemisphere(GpuMaterialRecord rec, float cosThetaV, uint32_t totalSamples)` | 3-strategy stratified balance-heuristic MIS White-Furnace directional albedo integral. |
| `evalMaterialBytecode` | `SubstrateStack evalMaterialBytecode(const MaterialBytecodeOp* ops, uint32_t opCount, uint32_t basePresetId, const MaterialGraphSampleInput& in, const SubstratePhysicsParams& phys)` | 16-register / 128-op register VM shared verbatim between CPU and `substrateEvalBytecodeKernel`. |
| `brdf_detail::evalThinFilmAiryRgb` | `SubF3 evalThinFilmAiryRgb(float cosTheta1, float dNm, float n2, float n3, float k3)` | Exact unpolarized complex-amplitude Airy reflectance at `615/540/455 nm` strictly in `[0,1]^3`. |
| `brdf_detail::airyConstructiveBound` | `float airyConstructiveBound(float cosTheta1, float n2, float n3, float k3)` | Analytical constructive-interference upper bound guaranteeing $E(\mu) \le 1.000$. |
| `brdf_detail::sampleGgxVndf` / `pdfGgxVndf` | `SubF3 sampleGgxVndf(SubF3 v, float ax, float ay, float u1, float u2)` / `float pdfGgxVndf(SubF3 v, SubF3 l, float ax, float ay)` | Exact anisotropic Heitz (2018) GGX VNDF sampler and probability density. |

### 19.2 CPU C++20 Helpers & Config Loaders (`SubstrateMaterial.hpp`)

| Symbol | Signature | Notes |
| :--- | :--- | :--- |
| `substratePresetName` | `constexpr std::string_view substratePresetName(uint32_t presetId) noexcept` | Human-readable preset string (`"Granite"`..`"OilSlick"`, `"Unknown"`). |
| `SubstrateMaterialConfig::fromConfig` | `static ConfigResult<SubstrateMaterialConfig> fromConfig(const ConfigObject& obj, std::string_view filePath)` | Strict schema v1 parser with `finishStrict()`. |
| `SubstrateMaterialConfig::loadDefaultConfig` | `static ConfigResult<const SubstrateMaterialConfig*> loadDefaultConfig(ConfigRegistry& registry)` | Loads `"Materials/SubstrateMaterial"`. |
| `MaterialGraphCompiler::compile` | `static Result<CompiledMaterialGraph, MaterialCompileErrorInfo> compile(const MaterialGraph& graph, const MaterialCompilerConfig& cfg = {})` | Validates recursively, enforces OSL rejection, flattens bytecode, emits native MSL. |
| `buildWhiteFurnaceTestSuite` | `WhiteFurnaceTestSuite buildWhiteFurnaceTestSuite(const SubstrateMaterialConfig& cfg)` | Builds 16-preset sweep + 8 multi-layer combos + 2 ideal white controls (`206` default cases). |
| `summarizeWhiteFurnaceResults` | `WhiteFurnaceAuditReport summarizeWhiteFurnaceResults(const WhiteFurnaceTestSuite& suite, std::span<const WhiteFurnaceSampleResult> results, const WhiteFurnaceConfig& wfCfg)` | Aggregates violations, peak albedo, min radiance, and ideal white floors. |
| `runWhiteFurnaceAudit` | `WhiteFurnaceAuditReport runWhiteFurnaceAudit(const SubstrateMaterialConfig& cfg, std::vector<WhiteFurnaceSampleResult>* outRawResults = nullptr)` | 18-core parallel CPU White-Furnace audit (`1T == 18T` deterministic). |

---

## 20. Automated Verification Matrix (`tests/SubstrateMaterialsTest.mm` Suites 0–6)

`tests/SubstrateMaterialsTest.mm` exercises every invariant on live Apple Silicon hardware with an instrumented global `operator new` heap counter:

| Suite | Focus | Key Verified Assertions |
| :---: | :--- | :--- |
| **Suite 0** | Mirrored Configs + `-Werror` Metal Compile | `enabledByDefault == true`, `compiler.rejectOslNodes == true`; rejects unknown JSON keys (`UnknownKey`) and invalid char ordering (`RangeViolation`); compiles `SubstrateMaterial.metal` and `WeatheringField.metal` with `MTLMathModeSafe` + `MTLMathFloatingPointFunctionsFast` + zero warnings (`err == nil`). |
| **Suite 1** | Automated White-Furnace Gate (CPU + Metal GPU) | `206` cases × `10` angles = `2,060` integrals × `1,024` MIS samples; `passed == true` on CPU and GPU (`maxE <= 1.000`, `minRad >= 0.0`, `whiteCondMin >= 0.94`, `whiteDielMin >= 0.94`); CPU ↔ GPU `maxParityErr < 5e-4`. |
| **Suite 2** | 5 Coupled Multi-Physics Proofs + 64 B Pack Round-Trip | (2A) Rainwater on rusted iron: `clearcoatF0 ~= 0.0204`, `poreSat > 0.08`, albedo `< 0.78×`, `mu < 0.72×`, `sigma_e > 5×`, 8 kHz refl `+>0.08`; (2B) 350 nm oil slick: Airy chromatic shift + `mu < 0.45×`; (2C) Freeze `285 K -> 264 K`: `frost > 0.95`, `Gc < 5 J/m²`, `mu < 0.14`, `rough < 0.15`; (2D) 2 mm mud + 650 K charred oak; (2E) All 16 presets pack/unpack `< 2e-4` (optics/friction) & `< 5e-3` (acoustic bands). |
| **Suite 3** | Weathering Proofs + `1T == 18T == GPU` Parity | Moss vs UV-bleach, wet maritime vs sheltered rust (Gold `== 0`), traffic polish, 740 K fire char, scratch carving rust back to metallic iron (`metallic > 0.85`); 4,096 surfaces `1T == 18T` `memcmp == 0`, CPU ↔ GPU `< 5e-4`, `0` flag mismatches. |
| **Suite 4** | `MaterialGraphCompiler` + GPU Execution + 3-Level OSL Rejection | Compiles `WeatheredWetForgedIron` (nested `WetnessAndWashburnGroup`) to bytecode + native MSL (`-Werror`); CPU VM vs GPU Bytecode (`< 5e-4`) vs GPU Native MSL (`< 2e-4`); rejects `ShaderNodeScript` buried 3 levels deep (`NestedL1/NestedL2/NestedL3/osl_procedural_rust`) AND disguised `.osl` `externalTypeTag`. |
| **Suite 5** | Apple M5 Max Roofline & Memory Scorecard (`N = 65,536`) | **0 steady-state CPU heap allocations** across 15 runs; CPU scaling `> 6×` (`1T -> 18T`); GPU Substrate `27.1 µs` (`464.6 GB/s = 85.1%` DRAM peak); `64 B/mat` (`4.00 MiB`) = **`16.0×–25.5×` less memory than UE 5.9**. |
| **Suite 6** | Dynamic Limit Elimination (`>2,048` Materials & Wide Graphs) | `MaterialLibrary` auto-rehashes `256 -> >=4096` across 2,573 materials (`0` misses/collisions); `SubstrateMaterialTable` grows seamlessly past `256` (`1,040` records); wide `48-reg / 160-op` native Metal graph compiles `-Werror` cleanly; `AssetCookerConfig` lifts meshlets to `96v/180t` with `0` open allocs. |

---

## 21. Complete `EvaluatedSubstrate` Field Contract & Output Clamp Invariants

`EvaluatedSubstrate` (`SubstrateMaterial.h:1163-1193`) is the full unpacked multi-physics state produced by `evaluateSubstrateStack()` (before quantization) and reconstructed by `unpackGpuMaterialRecord()` (inside shaders, physics, and acoustics). Every output field is clamped deterministically at lines `1867-1895` so downstream consumers never encounter NaNs, negative energy, or out-of-range log10 domains:

| Field | Type | Units | Output Clamp (`evaluateSubstrateStack`) | 64 B `GpuMaterialRecord` Round-Trip Behavior |
| :--- | :---: | :---: | :---: | :--- |
| `albedo` | `SubF3` | linear RGB | `[0.005, 0.985]³` | Stored UNORM16 (`< 2e-4` error); upper clamp `0.985` enforces physical diffuse ceiling |
| `roughness` | `float` | linear perceptual | `[0.0, 1.0]` | Stored UNORM16 (`< 2e-4` error); BRDF internally squares & clamps $\alpha \ge 0.0025$ |
| `f0` | `SubF3` | linear RGB | `[0.012, 0.985]³` | Stored UNORM16; lower bound `0.012` prevents unphysical zero-Fresnel dielectrics |
| `metallic` | `float` | `[0,1]` | `[0.0, 1.0]` | Stored UNORM16; `> 0.5` sets `kGpuMatFlagConductor` |
| `clearcoatWeight` | `float` | `[0,1]` | `[0.0, 1.0]` | Stored UNORM16; driven by max of water/oil/frost coverage |
| `clearcoatRoughness` | `float` | linear perceptual | `[0.02, 1.0]` | Stored UNORM16; minimum `0.02` avoids delta-function specular aliasing |
| `clearcoatF0` | `float` | scalar reflectance | `[0.012, 0.20]` | **Derived on unpack** from `flags`: `Frosted→0.0179`, `WetFilm→0.0204`, else `0.0400` |
| `sheenWeight` | `float` | `[0,1]` | `[0.0, 1.0]` | Stored UNORM16; activates Charlie cloth/moss/snow grazing lobe |
| `sssWeight` | `float` | `[0,1]` | `[0.0, 1.0]` | Stored UNORM16; `> 0.05` sets `kGpuMatFlagSubsurface` |
| `anisotropy` | `float` | `[-1,+1]` | `[-0.95, +0.95]` | Stored UNORM16 mapped `[-1, +1]`; `abs > 0.05` sets `kGpuMatFlagAnisotropic` |
| `thinFilmThicknessNm` | `float` | nanometers | `[0.0, 2000.0]` | Stored UNORM16 mapped `[0, 2000]` nm; `> 1.0` activates Airy wave optics |
| `thinFilmIor` | `float` | dimensionless | `[1.0, 3.0]` | Stored UNORM16 mapped `[1, 3]` |
| `dynamicFriction` | `float` | Coulomb $\mu$ | `[0.02, 2.0]` | Stored UNORM16 mapped `[0, 2]` (`< 2e-4` error) |
| `restitution` | `float` | `[0,1]` | `[0.0, 1.0]` | Stored UNORM16 |
| `fractureToughnessJm2` | `float` | $\text{J/m}^2$ | `[0.1, 100000.0]` | Stored Log10 UNORM16 (`[-1.0, 5.0]`, spans 6 decades from ice/snow `1.2` to steel `45000`) |
| `porosity` | `float` | fraction | `[0.0, 1.0]` | Stored UNORM16 |
| `electricalConductivitySm` | `float` | $\text{S/m}$ | `[1e-12, 1e8]` | Stored Log10 UNORM16 (`[-12.0, 8.0]`, spans **20 orders of magnitude** from crown glass `1e-12` to gold `4.1e7`!) |
| `thermalConductivityWmK` | `float` | $\text{W/(m}\cdot\text{K)}$ | `[0.01, 500.0]` | Stored Log10 UNORM16 (`[-2.0, 2.7]`, spans wool `0.05` to gold `318`) |
| `acousticImpedanceRayl` | `float` | Rayl ($\text{Pa}\cdot\text{s/m}$) | `[1e3, 1e8]` | Stored Log10 UNORM16 (`[3.0, 8.0]`, spans snow `1.2e5` to gold `6.26e7`) |
| `acousticAbsorption[8]` | `float[8]` | `[0,1]` | `[0.0, 1.0]⁸` | Stored `uint8_t[8]` UNORM8 (`< 5e-3` error) across `63, 125, 250, 500, 1k, 2k, 4k, 8k Hz` |
| `surfaceTempK` | `float` | Kelvin | `[150.0, 1500.0]` | Stored UNORM16 mapped `[150, 1500]` K (`0.02 K` resolution) |
| `wetness01` | `float` | `[0,1]` | `[0.0, 1.0]` | Stored UNORM16 (equals `effLiquidCov` of active liquid phase) |
| `poreSaturation01` | `float` | `[0,1]` | `[0.0, 1.0]` | **Approximated on unpack** as `wetness01 * saturate(porosity * 2.0)` |
| `frostFraction01` | `float` | `[0,1]` | `[0.0, 1.0]` | Stored UNORM16 (`max(glaze01, rime01 * max(freezeRamp, 0.35))`) |
| `glintWeight01` | `float` | `[0, 0.35]` | `[0.0, phys.glintMaxWeight]` | **Approximated on unpack** as `frostFraction01 * 0.28f` |
| `charFraction01` | `float` | `[0,1]` | `[0.0, 1.0]` | Stored UNORM16; `> 1e-4` sets `kGpuMatFlagCharred` |
| `depositThicknessMm` | `float` | millimeters | `[0.0, 100.0]` | Stored UNORM16 mapped `[0, 100]` mm (`0.0015 mm` resolution) |
| `presetId` | `uint32_t` | `0..15` | `0..255` | Low 8 bits of `flagsAndPreset` |
| `flags` | `uint32_t` | `GpuMaterialFlags` | 8-bit mask | High 8 bits of `flagsAndPreset` |

---

## 22. Bytecode VM vs. Emitted Native MSL Opcode-by-Opcode Semantics

Every instruction in `MaterialBytecodeOp` (`32 B`) maps 1-to-1 between the shared CPU/GPU register VM (`evalMaterialBytecode`, `SubstrateMaterial.h:2443-2578`) and the native Metal source emitter (`emitNativeMetalSource`, `SubstrateMaterial.hpp:388-580`). Use this table when writing custom graph compilers or debugging bytecode-vs-native diffs:

### 22.1 Register & Immediate-Value Fallback Rules

Several physics opcodes support **hybrid register-or-immediate inputs**: if the referenced source register's `.x` component exceeds a guard threshold (`> 0.0f` for thicknesses/porosity/durations, `> 100.0f` for Kelvin temperature), the register value is used; otherwise the opcode falls back to the constant baked into `op.imm[k]`. This allows a single graph node to be driven either dynamically by upstream procedural masks or statically by artist defaults without adding extra `Constant` nodes.

| Opcode | `dst` Written? | `srcA` Role | `srcB` Role | `srcC` Role | `aux` / `flags` | `imm[0..3]` Contract |
| :--- | :---: | :--- | :--- | :--- | :--- | :--- |
| `kMatOpNop (0)` | No | — | — | — | — | Ignored |
| `kMatOpConstant (1)` | Yes | — | — | — | — | `imm[0..3]` → `float4(x,y,z,w)` |
| `kMatOpTextureSample (2)` | Yes | `r[srcA].xy` = base UV | — | — | `aux` = slot (`phase = aux * 1.37`) | `imm[0..1]` = UV scale; `imm[2..3]` = UV offset; writes `float4(val,val,val,1)` |
| `kMatOpWorldPos (3)` | Yes | — | — | — | — | Writes `float4(in.worldPosM.xyz, 1.0)` |
| `kMatOpNormalUp (4)` | Yes | — | — | — | — | Writes `float4(saturate(in.surfaceNormal.z))` |
| `kMatOpCurvature (5)` | Yes | — | — | — | — | Writes `float4(clamp(in.curvature, -1, 1))` |
| `kMatOpWashburnWetness (6)` | Yes | `porosity` (`>0` else `imm[0]`) | `contactSec` (`>0` else `imm[1]`) | `filmMm` (`>0` else `imm[2]`) | — | `imm[3]` = `poreRadiusM` (`>=1e-6`); writes `float4(sat01, filmMm, hW_mm, 1.0)` |
| `kMatOpMix (7)` | Yes | `a` (`float4`) | `b` (`float4`) | `r[srcC].x` = `t` (clamped `[0,1]`) | — | Component-wise `mix(a, b, t)` |
| `kMatOpMultiply (8)` | Yes | `a` (`float4`) | `b` (`float4`) | — | — | Component-wise `a * b` |
| `kMatOpClamp (9)` | Yes | `x` (`float4`) | — | — | — | `imm[0]` = lo, `imm[1]` = hi |
| `kMatOpSmoothstep (10)` | Yes | `x` (`float4`) | — | — | — | `imm[0]` = edge0, `imm[1]` = edge1 |
| `kMatOpThinFilm (11)` | No *(mutates `stack.liquid`)* | `thinFilmNm` (`>0` else `imm[0]`) | `coverage01` (`>0` else `imm[2]`) | — | Forces `kind = kLiquidOilSlick` | `imm[0]` = fallback nm, `imm[1]` = IOR (`>1` else `oilDefaultIor`), `imm[2]` = fallback cov, `imm[3]` = `thicknessMm` (`>=0.02`) |
| `kMatOpWeatheringMask (12)` | Yes | — | — | — | `aux = 0..3+` channel | `imm[0]` = time constant $\tau_{\text{hr}}$ (`>=1.0`); writes `float4(mask, timeF, wetnessHint01, drainageFlow01)` |
| `kMatOpSlabLayer (13)` | No *(mutates `stack`)* | Per-slab primary | Per-slab secondary | Per-slab tertiary | `aux = 0..4` slab; `flags` = slab kind | See Section 8.2 for exact per-slab `imm[0..3]` defaults |

### 22.2 Exact `kMatOpWeatheringMask` Channel Formulas (`SubstrateMaterial.h:2511-2529`)

Given `timeF = 1.0 - exp(-max(in.elapsedHours, 0.0) / max(op.imm[0], 1.0))`:
- **`aux == 0` (Moisture / Runoff):** `mask = sat(in.wetnessHint01 * 0.6 + in.drainageFlow01 * 0.7)`
- **`aux == 1` (Oxidation / Rust):** `mask = sat((0.25 + 0.75 * in.wetnessHint01 + 0.4 * in.drainageFlow01) * timeF * (1.2 - 0.4 * in.ambientOcclusion01))`
- **`aux == 2` (Shaded Moss):** `mask = sat((1.0 - in.sunExposure01) * in.wetnessHint01 * (0.4 + 0.6 * sat(in.surfaceNormal.z)) * timeF)`
- **`aux >= 3` (UV Exposure Bleach):** `mask = sat(in.sunExposure01 * timeF)`

### 22.3 Exact `kMatOpTextureSample` Procedural Wave Formula (`SubstrateMaterial.h:2473-2481`)

To keep CPU bytecode VM, GPU bytecode kernel, and emitted native MSL kernel **100% deterministic without external texture samplers**, `kMatOpTextureSample` synthesizes a smooth multi-frequency continuous field from `slotPhase = float(op.aux) * 1.37f`:
```cpp
u = regs[a].x * op.imm[0] + op.imm[2];
v = regs[a].y * op.imm[1] + op.imm[3];
w0 = 0.5f + 0.5f * sSin( u * 3.1f + slotPhase ) * sCos( v * 2.7f - slotPhase );
w1 = 0.5f + 0.5f * sSin( ( u + v ) * 5.3f + slotPhase * 0.5f );
val = sSaturate( 0.65f * w0 + 0.35f * w1 );
```
Production material pipelines that bind sampled `texture2d<float>` maps alongside procedural layers can read sampled textures prior to feeding `MaterialGraphSampleInput` or bind textures directly in custom render passes that consume the resulting 64 B `GpuMaterialRecord`.

---

## 23. Portable Safe-Math (`sub_detail`) & Complex Fresnel (`brdf_detail`) Parity Specification

Achieving `< 2e-4` CPU ↔ Metal GPU parity across 2,060 White-Furnace integrals and 65,536 multi-layer evaluations relies on disciplined safe-math guards inside `namespace sub_detail` (`SubstrateMaterial.h:81-258`) and `namespace brdf_detail` (`SubstrateMaterial.h:1915-2130`):

### 23.1 Overflow, NaN & Denormal Guards (`sub_detail`)

| Helper | Guard / Behavior | Why It Matters on Metal GPU |
| :--- | :--- | :--- |
| `sExp(x)` | Clamps `x` to `[-80.0f, +80.0f]` before `exp()` | Prevents `+Inf` / subnormal flushing in Beer-Lambert optical depths and Arrhenius exponentials |
| `sLog10(x)` | Clamps `x >= 1e-20f` before `log10()` | Prevents `-Inf`/`NaN` when packing zero electrical conductivity into `electricalConductivityLog` |
| `sPow10(x)` | `sExp(clamp(x, -20.0f, 20.0f) * ln(10))` | Identical base-10 decoding across ARM64 libc and Apple GPU SFU (`pow10` is absent in standard MSL) |
| `sPowPos(b, e)` | Uses `powr(max(b, 1e-7f), e)` in Metal and `std::pow` in C++ | `powr` avoids Metal's undefined behavior for `base <= 0` in Lekner-Dorf darkening & Charlie sheen |
| `sSqrt(x)` | `sqrt(max(x, 0.0f))` | Prevents `NaN` from tiny `-1e-7` rounding in `1 - cos^2(theta)` |
| `sNormalize3(v)` | Falls back to `(0, 0, 1)` if `length < 1e-8f` | Prevents `NaN` half-vectors when `v == -l` at grazing antipodal samples |
| `sSmoothstep(e0, e1, x)` | Explicit `|e1 - e0| < 1e-12f` guard; supports `e0 > e1` | Metal's built-in `smoothstep(e0, e1, x)` is **undefined when `e0 >= e1`!** Our `sSmoothstep` cleanly handles descending freeze ramps (`tFreeze + 0.5 -> tFreeze - 1.5`) identically on CPU and GPU! |

### 23.2 Complex-Amplitude Fresnel & Total Internal Reflection (`brdf_detail::airySpectralReflectance`)

1. **Snell Refraction & TIR Guard:** Computes $\sin^2\theta_2 = (n_1 / n_2)^2 (1 - \cos^2\theta_1)$. If $\sin^2\theta_2 \ge 1.0$, immediately returns `1.0f` (total internal reflection).
2. **Complex Principal Square Root (`cSqrt`):** Computes $\sqrt{z} = \sqrt{\frac{|z|+\text{Re}(z)}{2}} + i\,\text{sgn}(\text{Im}(z))\sqrt{\frac{|z|-\text{Re}(z)}{2}}$ to evaluate the complex refracted cosine $n_3\cos\theta_3 = \sqrt{(n_3 + ik_3)^2 - n_1^2\sin^2\theta_1}$ cleanly for both dielectrics ($k_3 = 0$) and conductors ($k_3 > 0$, e.g., forged iron $n_3 = 2.87, k_3 = 3.36$).
3. **Zero-Division Stability:** `cDiv` adds `1e-12f` to denominator norm-squared; Air-Film Fresnel denominators add `1e-7f`.
4. **Metal Compiler Flag Mandate:** Always compile `SubstrateMaterial.metal` and any emitted `compiled.metalSource` with:
   ```objc
   opts.mathMode = MTLMathModeSafe;
   opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
   ```
   (equivalent to CLI `-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror`). `MTLMathModeSafe` preserves IEEE NaN/Inf/clamp semantics while `fp32-functions=fast` unlocks Apple Silicon's hardware SFU transcendentals for 464.6 GB/s memory-bound saturation.

---

## 24. Class Architecture & Unified Memory Scaling Playbook (1K → 1M Surfaces)

### 24.1 CPU & Metal Driver Class Relationships (`classDiagram`)

```mermaid
classDiagram
    class SubstrateMaterialConfig {
        +bool enabledByDefault
        +uint32_t initialTableCapacity
        +uint32_t maxBindlessRecords
        +bool allowUnboundedTableGrowth
        +uint32_t gpuThreadgroupSize
        +uint32_t cpuParallelMinBatch
        +uint32_t cpuParallelChunkSize
        +WhiteFurnaceConfig whiteFurnace
        +SubstratePhysicsParams physics
        +MaterialCompilerConfig compiler
        +fromConfig(obj, path) ConfigResult
        +loadDefaultConfig(registry) ConfigResult
    }

    class SubstrateMaterialTable {
        -SubstrateMaterialConfig cfg_
        -vector~GpuMaterialRecord~ records_
        +configure(cfg) void
        +resetDefaultPresets() void
        +reserve(capacity) void
        +resize(count) void
        +appendRecord(rec) uint32_t
        +appendStack(stack) uint32_t
        +evaluateBatchCpu(stacks, out, cfg) void
        +records() span~const GpuMaterialRecord~
    }

    class SubstrateMaterialGpuEngine {
        -id~MTLDevice~ device_
        -id~MTLComputePipelineState~ psoEvalBatch_
        -id~MTLComputePipelineState~ psoWhiteFurnace_
        -id~MTLComputePipelineState~ psoEvalBytecode_
        -id~MTLBuffer~ stackBuf_
        -id~MTLBuffer~ recordBuf_
        -id~MTLBuffer~ graphInputBuf_
        -id~MTLBuffer~ bytecodeBuf_
        -id~MTLBuffer~ wfRecordBuf_
        -id~MTLBuffer~ wfAngleBuf_
        -id~MTLBuffer~ wfOutBuf_
        +initialize(dev, lib, cfg, maxSurfaces) bool
        +ensureSurfaceCapacity(req) bool
        +evaluateBatchGpu(queue, stacks, out) double
        +evaluateBytecodeGpu(queue, compiled, in, out) double
        +runWhiteFurnaceAuditGpu(queue) WhiteFurnaceAuditReport
    }

    class MaterialGraphCompiler {
        +compile(graph, cfg) Result~CompiledMaterialGraph~
    }

    SubstrateMaterialTable --> SubstrateMaterialConfig : configured by
    SubstrateMaterialGpuEngine --> SubstrateMaterialConfig : configured by
    SubstrateMaterialGpuEngine ..> MaterialGraphCompiler : executes CompiledMaterialGraph
```

### 24.2 Unified Memory Sizing Table Across Scene Scales

All GPU buffers in `SubstrateMaterialGpuEngine` use `MTLResourceStorageModeShared` on Apple Silicon Unified Memory (zero PCIe copy overhead between 18-core CPU and 40-core GPU):

| Active Surfaces ($N$) | `recordBuf_` (64 B × $N$, Bindless Runtime Table) | `stackBuf_` (128 B × $N$) | `graphInputBuf_` (48 B × $N$) | Total Driver Buffers (`stack+rec+in`) | M5 Max GPU Eval Time (est. @ 464.6 GB/s) | Equivalent UE 5.9 Memory (`1,632 B/inst`) |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `1,024` | `64 KiB` | `128 KiB` | `48 KiB` | `240 KiB` | `~4 µs` *(dispatch-bound)* | `1.59 MiB` |
| `16,384` | `1.00 MiB` | `2.00 MiB` | `0.75 MiB` | `3.75 MiB` | `~7 µs` | `25.5 MiB` |
| **`65,536`** *(default seed)* | **`4.00 MiB`** | **`8.00 MiB`** | **`3.00 MiB`** | **`15.0 MiB`** | **`27.1 µs` (measured!)** | **`102.0 MiB`** |
| `262,144` | `16.0 MiB` | `32.0 MiB` | `12.0 MiB` | `60.0 MiB` | `~108 µs` | `408.0 MiB` |
| `1,048,576` | `64.0 MiB` | `128.0 MiB` | `48.0 MiB` | `240.0 MiB` | `~433 µs` | `1.60 GiB` |

*Zero-Copy Resident Workflow Tip:* In steady-state gameplay frames, write updated `SubstrateStack`s directly into `static_cast<SubstrateStack*>(subGpu.stackBuffer().contents)`, dispatch `subGpu.evaluateBatchGpu(queue, span, {}, /*copyInputs=*/false, /*copyOutputs=*/false)`, and bind `subGpu.recordBuffer()` directly into `ClusteredPBR`, `HybridReflections`, `VoxelIrradiance`, and gameplay readback passes — eliminating `memcpy` overhead completely!

---

## 25. Production Wiring Playbook, Authored `SubstrateStack` Gallery & JSON Override Recipes

### 25.1 Complete Startup & Zero-Copy Resident Frame Loop (Obj-C++ / Metal)

```objc
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Core/Config.hpp"
#include "Engine/Materials/SubstrateMaterial.hpp"

struct StudioSubstrateRuntime {
    engine::materials::SubstrateMaterialConfig cfg{};
    engine::materials::SubstrateMaterialGpuEngine gpuEngine{};
    id<MTLCommandQueue> queue = nil;

    void boot( id<MTLDevice> device,
               id<MTLLibrary> substrateLib,
               engine::core::ConfigRegistry& registry,
               uint32_t initialSurfaces = 65536u ) {
        auto cfgRes = engine::materials::SubstrateMaterialConfig::loadDefaultConfig( registry );
        if ( !cfgRes ) {
            throw engine::core::ConfigException( cfgRes.error() );
        }
        cfg = *cfgRes.value();
        if ( !cfg.enabledByDefault ) {
            throw std::runtime_error( "SubstrateMaterial unexpectedly disabled in override config" );
        }
        queue = [device newCommandQueue];
        std::string err;
        if ( !gpuEngine.initialize( device, substrateLib, cfg, initialSurfaces, &err ) ) {
            throw std::runtime_error( "SubstrateMaterialGpuEngine init failed: " + err );
        }
        // Optional startup CI gate: verify White-Furnace energy conservation on live GPU
        const auto wf = gpuEngine.runWhiteFurnaceAuditGpu( queue );
        if ( !wf.passed ) {
            throw std::runtime_error( "White-Furnace energy violation: " + wf.firstViolationDetail );
        }
    }

    // Zero-copy steady-state per-frame update (0 heap allocs, 0 memcpy on Unified Memory)
    double tickResidentSurfaces( uint32_t activeCount,
                                 const std::function<void( std::span<engine::materials::SubstrateStack> )>& fillFn ) {
        if ( activeCount > gpuEngine.maxSurfaces() ) {
            if ( !gpuEngine.ensureSurfaceCapacity( activeCount ) ) {
                throw std::runtime_error( "Failed growing Substrate GPU surface buffers" );
            }
        }
        auto* stacksPtr = static_cast<engine::materials::SubstrateStack*>( gpuEngine.stackBuffer().contents );
        std::span<engine::materials::SubstrateStack> residentStacks( stacksPtr, activeCount );
        fillFn( residentStacks );

        // copyInputs=false, copyOutputs=false -> pure GPU execution (~27.1 us for 65,536 surfaces on M5 Max!)
        return gpuEngine.evaluateBatchGpu( queue, residentStacks, {}, /*copyInputs=*/false, /*copyOutputs=*/false );
    }
};
```

### 25.2 Authored `SubstrateStack` Physical Recipe Gallery (6 Production Surfaces)

Each recipe below maps directly to validated combinations exercised in `SubstrateMaterialsTest.mm` and `buildWhiteFurnaceTestSuite()`:

```cpp
using namespace engine::materials;

// 1. Heat-Tempered Steel Blade (65 nm Oxide Thin-Film Iridescence)
inline SubstrateStack makeTemperedBladeStack() {
    SubstrateStack s = makePresetStack( kSubstrateTemperedSteel );
    s.oxide.kind        = kOxideTarnish;
    s.oxide.coverage01  = 0.85f;
    s.oxide.thicknessUm = 0.065f; // < 0.25 um -> triggers Airy interference (65 nm, IOR 2.15)!
    s.oxide.roughness   = 0.26f;
    return s;
}

// 2. Black-Ice Glazed Wet Cobblestone (-9 C -> Brittle Low-Friction Hazard)
inline SubstrateStack makeBlackIceCobbleStack() {
    SubstrateStack s = makePresetStack( kSubstrateGranite );
    s.liquid.kind           = kLiquidRainwater;
    s.liquid.thicknessMm    = 0.60f;
    s.liquid.coverage01     = 1.00f;
    s.liquid.contactSeconds = 240.0f;
    s.frost.surfaceTempK    = 264.15f; // -9 C: freezeRamp = 1.0, glaze01 -> 1.0
    s.frost.salinityGkg     = 0.0f;
    s.frost.rimeCover01     = 0.0f;    // Pure glaze black ice (mu -> 0.075, rough -> 0.055, Gc -> 1.8 J/m^2)
    return s;
}

// 3. Fire-Damaged Charred Oak Timber (650 K Structural Collapse + Acoustic Muffle)
inline SubstrateStack makeCharredOakBeamStack() {
    SubstrateStack s = makePresetStack( kSubstrateOakTimber );
    s.deposit.kind        = kDepositSootChar;
    s.deposit.coverage01  = 0.80f;
    s.deposit.thicknessMm = 1.20f;
    s.frost.surfaceTempK  = 650.0f;
    s.frost.thermalChar01 = 0.90f; // kGpuMatFlagCharred: darkens albedo, Gc drops by ~78%, 8kHz abs rises
    return s;
}

// 4. 350 nm Oil Slick on Wet Street Granite (Angle-Dependent Rainbow + Severe Slip Hazard)
inline SubstrateStack makeOilSlickStreetStack() {
    SubstrateStack s = makePresetStack( kSubstrateGranite );
    s.liquid.kind        = kLiquidOilSlick;
    s.liquid.thicknessMm = 0.04f;
    s.liquid.thinFilmNm  = 350.0f; // Complex Airy 615/540/455 nm interference
    s.liquid.ior         = 1.47f;
    s.liquid.coverage01  = 1.00f;  // Drops dynamicFriction by 72% (mu ~ 0.21)
    return s;
}

// 5. Damp Mossy Canal Wall (Quarter-Wavelength High-Freq Acoustic Absorber)
inline SubstrateStack makeDampMossWallStack() {
    SubstrateStack s = makePresetStack( kSubstrateGranite );
    s.deposit.kind        = kDepositMossLichen;
    s.deposit.coverage01  = 0.90f;
    s.deposit.thicknessMm = 4.00f; // Thick fibrous mat absorbs 4-8 kHz sound & boosts Charlie sheen (0.38)
    s.deposit.moisture01  = 0.90f;
    return s;
}

// 6. Rain-Soaked Silk Cloak (Anisotropic Sheen + Capillary Darkening + Wet Clearcoat)
inline SubstrateStack makeRainSoakedSilkStack() {
    SubstrateStack s = makePresetStack( kSubstrateSilkBrocade );
    s.liquid.kind           = kLiquidRainwater;
    s.liquid.thicknessMm    = 0.25f;
    s.liquid.ior            = 1.333f;
    s.liquid.contactSeconds = 180.0f;
    s.liquid.coverage01     = 0.70f; // Retains anisotropy (0.55) + Charlie sheen (0.65) beneath water film
    return s;
}
```

#### Expected Coupled Multi-Physics Signature Across the 6 Gallery Recipes

| Recipe | Dominant `GpuMaterialFlags` | Roughness | Dynamic $\mu$ | Fracture $G_c$ ($\text{J/m}^2$) | Electrical $\sigma_e$ (S/m) | 8 kHz Acoustic Abs |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: |
| **Tempered Blade (65 nm)** | `Conductor \| Anisotropic` (+ Airy) | `~0.24` | `~0.42` | `~44,000` | `~6.5e6` | `~0.02` (bright ring) |
| **Black-Ice Cobble (-9 °C)** | `Frosted` | `~0.055` | `~0.075` | `~1.8` (brittle crust) | `~1e-6` | `~0.06` |
| **Charred Oak Beam (650 K)** | `Charred` | `~0.92` | `~0.60` | `~90` (collapsed) | `~0.01` | `~0.68` (dull thud) |
| **350 nm Oil Slick** | `OilThinFilm` (+ Airy) | `~0.26` | `~0.21` | `~115` | `~1e-11` | `~0.045` |
| **Damp Moss Wall (4 mm)** | `Subsurface` (+ Sheen) | `~0.80` | `~0.35` | `~28` | `~0.06` | `~0.64` (muffled) |
| **Rain-Soaked Silk** | `WetFilm \| Subsurface \| Anisotropic` | `~0.28` | `~0.30` | `~140` | `~0.035` | `~0.30` |

### 25.3 Partial Project Override JSON Templates

#### A. High-Density Open-World Mode (262K Pre-Warmed Surfaces + Wide 256-Register Native Metal Graphs)

`MyProject/Overrides/Materials/substrate_material_config.json`:
```json
{
  "initial_table_capacity": 4096,
  "max_bindless_records": 262144,
  "allow_unbounded_table_growth": true,
  "compiler": {
    "max_subgraph_depth": 32,
    "max_bytecode_ops": 16384,
    "max_registers": 256
  }
}
```

#### B. Strict Memory-Capped CI Profile (Fail-Loudly Above 16,384 Records + Ultra-Dense White-Furnace Gate)

`MyProject/CI_Overrides/Materials/substrate_material_config.json`:
```json
{
  "max_bindless_records": 16384,
  "allow_unbounded_table_growth": false,
  "white_furnace": {
    "roughness_steps": 21,
    "cos_theta_steps": 16,
    "hemisphere_samples": 4096,
    "ideal_white_min_albedo": 0.94
  }
}
```
*Note:* Because `ConfigRegistry` deep-merges JSON objects recursively, all omitted fields inside `white_furnace`, `physics`, and `compiler` cleanly inherit their calibrated defaults from `Engine/Config/Materials/substrate_material_config.json`.
