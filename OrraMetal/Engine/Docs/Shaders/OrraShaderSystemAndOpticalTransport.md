# OrraShader System & Frontier Optical Transport Reference Manual

> **Scope:** Authoritative engine engineering manual for the complete **OrraShader** stack (Waves 1 through 4D), feature-selected shader composition (`FeatureShaderGraph`), multi-DCC lossless exchange, the 64-cartridge canonical shader library, the 7-gate physical/GPU checker, Click-Any-Pixel debugging & PSO governance, frontier optical transport, mirrored Engine configuration schemas, zero-overhead `VisualsAndMaterialsStudio` wiring, `Tools/orra shader` CLI tooling, and pure C++20 `orra-mcp` in-process shader tools.
>
> **Architecture Invariants:**
> - **Single-Source Dual-Target ABI:** Shared `*.h` headers compile cleanly across C++20 (`-std=c++20 -Wall -Wextra -Werror`), Objective-C++ (`-x objective-c++ -std=c++20 -fobjc-arc -Wall -Wextra -Werror`), and Metal 3.1 (`-std=metal3.1 -Wall -Werror`) with `_Pragma("clang fp contract(off)")` deterministic floating-point parity and compile-time `static_assert(sizeof(...))` + `alignof(...)` checks.
> - **Hard Recursive OSL Ban:** OSL script nodes (`ShaderNodeScript`, `oslShader`, `aiOslShader`, `mayaOslShader`, `osl`, `nd_osl`) are unconditionally rejected at any group or compound nesting depth across `FeatureShaderGraph`, `OrraShaderExchange`, `OrraShaderChecker`, CLI, and MCP.
> - **Zero Steady-State Heap Allocations & Zero-Overhead Opt-In:** Every runtime evaluator operates on pre-allocated contiguous buffers; every Wave 1–4D subsystem in `VisualsAndMaterialsStudio` defaults to `false` (0 B heap / 0 B VRAM until explicitly enabled).
>
> **Authoritative Source Files:**
> - **Wave 1 (IR, Composer & Feature Graph):**
>   - [OrraShaderIR.h](../../Shaders/OrraShaderIR.h), [OrraShaderIR.hpp](../../Shaders/OrraShaderIR.hpp), [OrraShaderIR.metal](../../Shaders/OrraShaderIR.metal), [orra_shader_ir_config.json](../../Config/Shaders/orra_shader_ir_config.json)
>   - [OrraMaterialComposer.h](../../Shaders/OrraMaterialComposer.h), [OrraMaterialComposer.hpp](../../Shaders/OrraMaterialComposer.hpp), [OrraMaterialComposer.metal](../../Shaders/OrraMaterialComposer.metal), [orra_material_composer_config.json](../../Config/Shaders/orra_material_composer_config.json)
>   - [FeatureShaderGraph.h](../../Build/FeatureShaderGraph.h), [FeatureShaderGraph.hpp](../../Build/FeatureShaderGraph.hpp), [ShaderManifest.hpp](../../Build/ShaderManifest.hpp), [ShaderPipeline.hpp](../../Build/ShaderPipeline.hpp), [ShaderReport.hpp](../../Build/ShaderReport.hpp), [ShaderDraft.hpp](../../Build/ShaderDraft.hpp), [feature_shader_graph_config.json](../../Config/Build/feature_shader_graph_config.json)
> - **Wave 2 (Multi-DCC Exchange & 64-Cartridge Library):**
>   - [OrraShaderExchange.h](../../Shaders/OrraShaderExchange.h), [OrraShaderExchange.hpp](../../Shaders/OrraShaderExchange.hpp), [orra_shader_exchange_config.json](../../Config/Shaders/orra_shader_exchange_config.json)
>   - [OrraCanonicalShaderLibrary.h](../../Shaders/OrraCanonicalShaderLibrary.h), [OrraCanonicalShaderLibrary.hpp](../../Shaders/OrraCanonicalShaderLibrary.hpp), [OrraCanonicalShaderLibrary.metal](../../Shaders/OrraCanonicalShaderLibrary.metal), [orra_canonical_shader_library_config.json](../../Config/Shaders/orra_canonical_shader_library_config.json)
> - **Wave 3 (7-Gate Checker, Pixel Debugger & PSO Governance):**
>   - [OrraShaderChecker.h](../../Shaders/OrraShaderChecker.h), [OrraShaderChecker.hpp](../../Shaders/OrraShaderChecker.hpp), [OrraShaderChecker.metal](../../Shaders/OrraShaderChecker.metal), [orra_shader_checker_config.json](../../Config/Shaders/orra_shader_checker_config.json)
>   - [OrraPixelDebuggerAndPsoGovernance.h](../../Shaders/OrraPixelDebuggerAndPsoGovernance.h), [OrraPixelDebuggerAndPsoGovernance.hpp](../../Shaders/OrraPixelDebuggerAndPsoGovernance.hpp), [OrraPixelDebuggerAndPsoGovernance.metal](../../Shaders/OrraPixelDebuggerAndPsoGovernance.metal), [orra_pixel_debugger_and_pso_governance_config.json](../../Config/Shaders/orra_pixel_debugger_and_pso_governance_config.json)
> - **Wave 4A–4D (Frontier Optical Transport, Micro-Appearance, Neural/4DGS & TBDR SER):**
>   - [SpectralPolarizedMultiBounceTransport.h](../../Shaders/Frontier/SpectralPolarizedMultiBounceTransport.h), [SpectralPolarizedMultiBounceTransport.hpp](../../Shaders/Frontier/SpectralPolarizedMultiBounceTransport.hpp), [SpectralPolarizedMultiBounceTransport.metal](../../Shaders/Frontier/SpectralPolarizedMultiBounceTransport.metal), [spectral_polarized_multi_bounce_transport_config.json](../../Config/Shaders/Frontier/spectral_polarized_multi_bounce_transport_config.json)
>   - [MicroFiberGlintsVolumetricsAndShellRelief.h](../../Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.h), [MicroFiberGlintsVolumetricsAndShellRelief.hpp](../../Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.hpp), [MicroFiberGlintsVolumetricsAndShellRelief.metal](../../Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.metal), [micro_fiber_glints_volumetrics_and_shell_relief_config.json](../../Config/Shaders/Frontier/micro_fiber_glints_volumetrics_and_shell_relief_config.json)
>   - [SimdgroupNeuralBrdfAndRelightable4Dgs.h](../../Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.h), [SimdgroupNeuralBrdfAndRelightable4Dgs.hpp](../../Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.hpp), [SimdgroupNeuralBrdfAndRelightable4Dgs.metal](../../Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.metal), [simdgroup_neural_brdf_and_relightable4_dgs_config.json](../../Config/Shaders/Frontier/simdgroup_neural_brdf_and_relightable4_dgs_config.json)
>   - [TbdrWaveCompactionSerAndCrossPhysicsOptics.h](../../Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.h), [TbdrWaveCompactionSerAndCrossPhysicsOptics.hpp](../../Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.hpp), [TbdrWaveCompactionSerAndCrossPhysicsOptics.metal](../../Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.metal), [tbdr_wave_compaction_ser_and_cross_physics_optics_config.json](../../Config/Shaders/Frontier/tbdr_wave_compaction_ser_and_cross_physics_optics_config.json)
> - **Studio API, CLI & MCP Surfaces:**
>   - [VisualsAndMaterialsStudio.hpp](../../API/VisualsAndMaterialsStudio.hpp), [visuals_and_materials_studio_config.json](../../Config/API/visuals_and_materials_studio_config.json)
>   - [EngineDXTools.hpp](../../../Studio/MCP/EngineDXTools.hpp), [EngineDXInProcess.hpp](../../../Studio/MCP/EngineDXInProcess.hpp)
>   - [OrraCli.mm](../../CLI/OrraCli.mm), [orra](../../../../Tools/orra)

---

## Table of Contents

1. [Architecture Overview & End-to-End Pipeline](#1-architecture-overview--end-to-end-pipeline)
2. [Wave 1 — Strongly-Typed SSA Shader IR, 5-Layer Material Composer & FeatureShaderGraph](#2-wave-1--strongly-typed-ssa-shader-ir-5-layer-material-composer--featureshadergraph)
3. [Wave 2 — Multi-DCC Shader Exchange & 64-Cartridge Canonical Shader Library](#3-wave-2--multi-dcc-shader-exchange--64-cartridge-canonical-shader-library)
4. [Wave 3 — 7-Gate Shader Checker, Click-Any-Pixel Debugger & PSO Governance](#4-wave-3--7-gate-shader-checker-click-any-pixel-debugger--pso-governance)
5. [Wave 4A–4D — Frontier Optical Transport, Micro-Appearance, Neural/4DGS & TBDR SER](#5-wave-4a4d--frontier-optical-transport-micro-appearance-neural4dgs--tbdr-ser)
6. [Mirrored Config Schemas, Studio Zero-Overhead Wiring, CLI & MCP Reference](#6-mirrored-config-schemas-studio-zero-overhead-wiring-cli--mcp-reference)
7. [Verification Suites & Commands](#7-verification-suites--commands)

---

## 1. Architecture Overview & End-to-End Pipeline

The OrraShader stack organizes authoring, multi-DCC interchange, physical surface composition, formal compile/GPU verification, live debugging, and frontier optical transport into four orthogonal waves under `namespace engine::shaders` (`engine::shaders::frontier` for Wave 4) and `namespace engine::build` (for `FeatureShaderGraph`).

```mermaid
flowchart LR
    subgraph Authoring["DCC & Graph Authoring"]
        BL["Blender 4.x+ Metal Cycles JSON"]
        MY["Autodesk Maya .ma / LookdevX / OpenPBR"]
        STD["MaterialX 1.39 / OpenUSD / glTF 2.0"]
        CAT["64 Canonical Shader Cartridges"]
    end

    subgraph Wave12["Waves 1 & 2: Exchange, IR, Composer & Feature Graph"]
        EX["OrraShaderExchange (Hard Recursive OSL Ban)"]
        IR["OrraShaderIR (14 PhysicalTypes, Protocols, Autodiff)"]
        CMP["OrraMaterialComposer (5 Layers, 48 Decay Modes, 288 B)"]
        FSG["FeatureShaderGraph (Pre-Compile Linker + #line SourceMap)"]
    end

    subgraph Wave3["Wave 3: Verification, Debug & PSO Governance"]
        CHK["OrraShaderChecker (7-Gate Physical & GPU Suite)"]
        DBG["OrraPixelDebugger (176 B Capture + Magenta Overlay)"]
        HOT["TransactionalShaderHotReloader (Gates 1-3 Rollback)"]
        PSO["OrraPsoGovernance (Dead-Variant Pruning + Archive)"]
    end

    subgraph Wave4["Wave 4A-4D: Frontier Optical Transport & Apple Silicon TBDR"]
        W4A["Wave 4A: Spectral 4-Band + Mueller-Stokes + Adding-Doubling + Donaldson"]
        W4B["Wave 4B: Yarn/Ply Cloth + vMF Glints + Correlated Vol-SSS + Shell Relief"]
        W4C["Wave 4C: simdgroup_half8x8 Neural BRDF + Relightable 4DGS + Diff LookDev"]
        W4D["Wave 4D: 8x8 TBDR SER + VFT + Inline RT + Cross-Physics Optical Coupler"]
    end

    subgraph Tooling["Runtime Studio, CLI & MCP"]
        VIS["VisualsAndMaterialsStudio (Zero-Overhead Opt-In)"]
        CLI["Tools/orra shader (8 Subcommands)"]
        MCP["orra-mcp shaders Tool (12 In-Process Actions)"]
    end

    BL --> EX
    MY --> EX
    STD --> EX
    EX --> IR
    CAT --> CMP
    CAT --> EX
    IR --> FSG
    CMP --> CHK
    FSG --> CHK
    CHK --> HOT
    CHK --> PSO
    PSO --> W4D
    DBG --> VIS
    W4A --> VIS
    W4B --> VIS
    W4C --> VIS
    W4D --> VIS
    CHK --> CLI
    CHK --> MCP
    EX --> CLI
    EX --> MCP
    CAT --> CLI
    CAT --> MCP
```

### 1.1 Wave Summary Matrix

| Wave | Module | Namespace | Compute Targets | Key Responsibility |
| :--- | :--- | :--- | :--- | :--- |
| **1A** | `OrraShaderIR` | `engine::shaders` | C++20 CPU + Metal 3.1 (3 kernels + 1 fragment) | Strongly-typed SSA IR, 14 `PhysicalType` tags, 5 Slang-class protocols, Toksvig derivatives, reverse-mode autodiff, Metal 3.1 + UE5 HLSL emission |
| **1B** | `OrraMaterialComposer` | `engine::shaders` | C++20 CPU + Metal 3.1 (2 kernels) | 5 orthogonal energy-conserving physical layers (`288 B` `ComposedMaterialGpuBlock`), 48 physical decay modes, lock-free atomic bindless slot allocator |
| **1C** | `FeatureShaderGraph` | `engine::build` / `engine::build::shaders` | C++20 + ObjC++ Metal Runtime | Atomic feature cartridges, pre-compile symbol/slot/config/ABI linker, bidirectional `#line` `SourceMap`, diagnostic remapper, 5-rule tri-mode header hygiene scanner |
| **2A** | `OrraShaderExchange` | `engine::shaders` | C++20 | Bidirectional Blender Cycles Metal JSON, Maya `.ma`/Hypershade/LookdevX (OpenPBR + OCIO ACEScg), MaterialX 1.39, OpenUSD, glTF 2.0, Metal 3.1 + `#line`, UE5 HLSL; recursive OSL ban; 4-way parity harness |
| **2B** | `OrraCanonicalShaderLibrary` | `engine::shaders` | C++20 CPU + Metal 3.1 (3 kernels) | 64 composable canonical cartridges across 5 families (`12 + 12 + 14 + 16 + 10`), White-Furnace & Helmholtz-verified `144 B` parameter blocks |
| **3A** | `OrraShaderChecker` | `engine::shaders` | C++20 CPU + Metal 3.1 (6 kernels) | 7-gate automated verification suite: OSL ban, strict Metal 3.1 compile, White-Furnace/Helmholtz/Corner Fuzz, CPU↔GPU parity, TBDR budget, 6-preset LookDev sphere, binding provenance + omission canary |
| **3B** | `OrraPixelDebuggerAndPsoGovernance` | `engine::shaders` | C++20 CPU + Metal 3.1 (2 kernels) | Click-Any-Pixel `176 B` GPU debugger, SIMD-reduced neon-magenta NaN/Inf/Energy overlay, atomic Gates 1–3 hot reload with rollback, dead-variant PSO pruning & `MTLBinaryArchive` governance |
| **4A** | `SpectralPolarizedMultiBounceTransport` | `engine::shaders::frontier` | C++20 CPU + Metal 3.1 (5 kernels) | 4-band `[380..780 nm]` hero-wavelength + 4×4 Mueller-Stokes polarization, Cloude PSD validation, 32×32 Kulla-Conty LUT + 6-slab Belcour Adding-Doubling, 4×4 Donaldson fluorescence, phosphorescence & Planck blackbody |
| **4B** | `MicroFiberGlintsVolumetricsAndShellRelief` | `engine::shaders::frontier` | C++20 CPU + Metal 3.1 (4 kernels) | Twisted yarn/ply cloth BCSDF with wet clumping, Chermain/Deliot micro-glints + vMF/LEAN AA, correlated non-exponential volumetrics + 4-band spectral SSS, prismatic shell-space ray-marched micro-displacement |
| **4C** | `SimdgroupNeuralBrdfAndRelightable4Dgs` | `engine::shaders::frontier` | C++20 CPU + Metal 3.1 (4 kernels) | Apple Silicon `simdgroup_half8x8` FP16 Neural BRDF (`8→16→16→8` MLP), relightable BRDF-decomposed 4D Gaussian splats, live GPU differentiable LookDev Adam auto-matcher |
| **4D** | `TbdrWaveCompactionSerAndCrossPhysicsOptics` | `engine::shaders::frontier` | C++20 CPU + Metal 3.1 (8 kernels + 6 `[[visible]]`) | 8×8 TBDR `4,240 B` (`<= 32 KiB`) imageblock SRAM, software SER wave compaction, `MTLVisibleFunctionTable`, inline RT shadows/reflections, 4-domain live cross-physics optical coupler |

For related material and build manuals, see [SubstrateMaterialsAndGraphCompiler.md](../Materials/SubstrateMaterialsAndGraphCompiler.md), [WeatheringAndFrontierMaterials2030.md](../Materials/WeatheringAndFrontierMaterials2030.md), [SpectralColorAndHdrMastering.md](../Color/SpectralColorAndHdrMastering.md), [OrraDagIncrementalBuildVersioningAndAB.md](../Build/OrraDagIncrementalBuildVersioningAndAB.md), and [NextGenPhysicsDepthAndBreadth.md](../Physics/FrontierNext/NextGenPhysicsDepthAndBreadth.md).

---

## 2. Wave 1 — Strongly-Typed SSA Shader IR, 5-Layer Material Composer & FeatureShaderGraph

### 2.1 `OrraShaderIR` (`OrraShaderIR.{h,hpp,metal}`)

`OrraShaderIR` defines a strongly-typed SSA intermediate representation that catches physical unit, color-space, coordinate-frame, and protocol-signature bugs at graph validation time before any Metal or HLSL compiler invocation.

#### Physical Type System (`PhysicalType`, 14 Compile-Time Tags)

Every SSA node (`IrNode`) pairs an `IrValueKind` (`Float1`, `Float2`, `Float3`, `Float4`, `Uint1`, `Bool1`) with a `PhysicalType`:

| `PhysicalType` Enum | Default `IrValueKind` | Physical Domain & Validation Rule |
| :--- | :--- | :--- |
| `LinearRec709` (`0`) | `Float3` | Scene-linear Rec.709 RGB; implicit mixing with `ACEScg`, `sRGB`, or `Spectral4Band` raises `ShaderIrErrorCode::ColorSpaceMismatch` |
| `ACEScg` (`1`) | `Float3` | Scene-linear ACES AP1 RGB; requires explicit `IrOpcode::ColorConvert` to/from `LinearRec709` or `sRGB` |
| `Spectral4Band` (`2`) | `Float4` | 4-band hero-wavelength spectral vector |
| `sRGB` (`3`) | `Float3` | Gamma-encoded sRGB texture space; cannot feed linear lighting directly without `IrOpcode::ColorConvert` |
| `NormalsWorld` (`4`) | `Float3` | World-space unit normals; mixing with `NormalsTangent` raises `ShaderIrErrorCode::NormalSpaceMismatch` |
| `NormalsTangent` (`5`) | `Float3` | Tangent-space unit normals; requires `IrOpcode::NormalTangentToWorld` / `NormalWorldToTangent` |
| `Meters` (`6`) | `Float1` | SI length in meters; checked via `ShaderIrErrorCode::PhysicalUnitMismatch` and `IrOpcode::UnitScale` |
| `RoughnessPerceptual` (`7`) | `Float1` | Artist-facing perceptual roughness $r$; feeding directly into microfacet $\alpha$ raises `ShaderIrErrorCode::RoughnessUnitMismatch` without `IrOpcode::SquareRoughness` |
| `AlphaRoughness` (`8`) | `Float1` | Microfacet roughness $\alpha = r^2$ (clamped to `default_min_alpha_roughness = 0.0004`); inverse via `IrOpcode::SqrtAlphaToRoughness` |
| `RadianceNit` (`9`) | `Float3` | Linear HDR radiance ($\text{cd/m}^2$ / nit) |
| `Normalized01` (`10`) | `Float1` | Dimensionless `[0, 1]` weight or mask |
| `ScalarDimensionless` (`11`) | `Float1` | Unconstrained dimensionless scalar |
| `IorComplex` (`12`) | `Float2` | Complex index of refraction `(n, k)` |
| `UvCoord` (`13`) | `Float2` | Texture UV coordinates |

#### Slang-Class Modular Protocols & 3 Metal Lowering Modes

`OrraShaderIR` formalizes 5 typed shader extension interfaces (`ShaderProtocolKind`), each lowered via `ProtocolLoweringMode` (`FunctionConstant = 0`, `DynamicLibrary = 1`, `VisibleFunctionTable = 2`):

| `ShaderProtocolKind` | Return Type (`PhysicalType`) | Canonical Parameter Signature |
| :--- | :--- | :--- |
| `IBsdfLobe` (`0`) | `float3` (`RadianceNit`) | `(float3 baseColor, float alpha, float ndotv, float ndotl, float ndoth, float vdoth)` |
| `IDisplacementField` (`1`) | `float3` (`Meters`) | `(float3 worldPos, float3 worldNormal, float2 uv, float timeSec)` |
| `IVolumeMedium` (`2`) | `float4` (`RadianceNit`) | `(float3 worldPos, float3 rayDir, float stepMeters, float densityScale)` |
| `ILightEmitter` (`3`) | `float3` (`RadianceNit`) | `(float3 worldPos, float3 surfaceNormal, float3 lightPos, float intensityNit)` |
| `IPostStage` (`4`) | `float4` (`LinearRec709`) | `(float4 hdrColor, float2 uv, float exposure, float timeSec)` |

#### IR Passes, Automatic Derivatives, Reverse-Mode Autodiff & Dual Codegen

- **`IrBuilder` & `IrValidator`:** Constructs acyclic SSA graphs (`IrGraph`, capped at `max_nodes = 4096`) and validates every edge against 13 `ShaderIrErrorCode` rules (`InvalidNodeRef`, `TypeMismatch`, `ColorSpaceMismatch`, `RoughnessUnitMismatch`, `NormalSpaceMismatch`, `PhysicalUnitMismatch`, `ArityMismatch`, `CycleDetected`, `ProtocolSignatureMismatch`, `MissingProtocolImplementation`, `GraphLimitExceeded`, `EmptyGraph`, `UnsupportedAutodiffOp`), emitting `ShaderIrDiagnostic` records with `nodeId`, `socketName`, `sourceFile:sourceLine`, and `fixHint`.
- **`IrDerivativePass` (Toksvig / LEAN Specular Anti-Aliasing):** Automatically inserts `IrOpcode::Dfdx`, `Dfdy`, and `ToksvigVariance` nodes to filter normal-map slope variance into `AlphaRoughness` (`toksvig_variance_scale = 0.5`). Both compute (`orraIrEvaluateToksvigAnalyticKernel`) and hardware fragment (`orraIrToksvigFragment` using `dfdx`/`dfdy`) stages evaluate the same `irComputeToksvigVariance` / `irComputeToksvigAlphaRoughness` math.
- **`IrAutodiffPass`:** Builds a reverse-mode adjoint tape over differentiable SSA opcodes (`IrAutodiffTapeResult`) and evaluates the exact analytical 7-parameter BRDF forward + reverse-mode adjoint (`dL/dBaseColor`, `dL/dRoughness`, `dL/dMetallic`, `dL/dCoatWeight`, `dL/dSheenWeight`, `dL/dThinFilmNm`, `dL/dIor`) in `irEvaluateBrdfForwardAndAdjoint` with finite-difference verification (`autodiff_fd_epsilon = 0.0005`, `autodiff_max_grad_error = 0.0001`).
- **`IrCodegenMetal` & `IrCodegenHlsl`:** Emit target shaders (`IrCodegenOutput`) with `IrSourceMap` `#line` directives (`emit_line_directives = true`) mapping generated Metal 3.1 (`IrTargetStage::Compute` or `Fragment`) and UE5 HLSL lines back to original IR node locations. `compileIrGraphToBytecode` packs flat SSA instructions (`IrPackedInstruction`) into a `CompiledIrProgram` executable identically on CPU and GPU.

#### Verified POD ABI & Metal 3.1 Entry Points (`OrraShaderIR`)

| POD Struct | Verified Size | Alignment | Purpose |
| :--- | :---: | :---: | :--- |
| `IrEvalVertexInput` | `64 B` | `16 B` | Tangent/world `N`, `V`, `L`, `H` with dot products (`NdotV`, `NdotL`, `VdotH`, `NdotH`) |
| `IrDifferentiableBrdfParams` | `48 B` | `16 B` | Base color, perceptual roughness, metallic, coat, sheen, thin-film nm, IOR, coat/sheen rough, film IOR |
| `IrTargetSample` | `32 B` | `16 B` | Target BRDF RGB, sample weight, `|dN/dx|^2`, `|dN/dy|^2`, Toksvig scale |
| `IrBrdfAdjointOutput` | `64 B` | `16 B` | Forward BRDF RGB + loss, exact 7-parameter gradients, Toksvig filtered $\alpha$, finite flag |
| `IrPackedInstruction` | `48 B` | `16 B` | Flat SSA bytecode opcode, dst/src registers (`kIrMaxEvalRegs = 64`), flags, 4 float immediates |
| `IrEvalBatchHeader` | `16 B` | `16 B` | `elementCount`, `instructionCount`, `outputReg`, `flags` |

Metal 3.1 kernels & fragment stages in [OrraShaderIR.metal](../../Shaders/OrraShaderIR.metal):
1. `orraIrEvaluateBytecodeKernel` — flat SSA bytecode evaluator (`kIrMaxInputs = 32` per thread)
2. `orraIrEvaluateBrdfAdjointKernel` — differentiable 7-parameter BRDF forward + reverse-mode adjoint kernel
3. `orraIrEvaluateToksvigAnalyticKernel` — compute analytical normal-derivative Toksvig roughness filter
4. `orraIrToksvigFragment` — hardware `dfdx`/`dfdy` fragment-stage Toksvig anti-aliasing

---

### 2.2 `OrraMaterialComposer` (`OrraMaterialComposer.{h,hpp,metal}`)

`OrraMaterialComposer` composes five strictly orthogonal physical material layers into a single 16-byte-aligned `288 B` (`18 x 16 B`) `ComposedMaterialGpuBlock` with top-to-bottom optical transmittance chaining so layered combinations never violate White-Furnace energy conservation ($E(\mu_v) \le 1.005$).

#### 5-Layer Transmittance Chain & Verified POD ABI

```mermaid
flowchart TD
    L4["Layer 4: Layer4SurfaceLiquid (48 B) — Rain Film, Capillary Wicking, Meniscus Roughness, Beer-Lambert, Oil Airy"] -->|"Transmittance T_liquid"| L3["Layer 3: Layer3PhysicalDecay (64 B) — 48-Mode Physical Decay, Spalling, Flaking, Moss, Patina, Perforation"]
    L3 -->|"Transmittance T_decay"| L2["Layer 2: Layer2MicrostructureOptics (48 B) — Clearcoat, Airy Thin-Film, Micro-Glints, Polarization, Charlie Sheen"]
    L2 -->|"Transmittance T_coatThinFilm * T_sheen"| L1["Layer 1: Layer1BaseSubstrate (64 B) — Dielectric / Conductor / Subsurface / HairFiber / WovenCloth + Sub-Strata"]
    HDR["ComposedMaterialHeader (32 B) — activeLayerMask, materialId, bindlessBaseSlot, 4 Texture Slots"] -.->|"Packs with"| L5["Layer 5: Layer5WorldLightingCamera (32 B) — Shadow Alpha-Perforation, ReSTIR GI, GI Roughness Floor, Lens Dispersion"]
```

| POD Struct | Verified Size | Alignment | Notes |
| :--- | :---: | :---: | :--- |
| `ComposedMaterialHeader` | `32 B` | `16 B` | `activeLayerMask` (`kComposerLayerAll = 0x1F`), `materialId`, `bindlessBaseSlot`, `bindlessSlotStride`, `bindlessTextureSlots[4]` |
| `Layer1BaseSubstrate` | `64 B` | `16 B` | `BaseSubstrateClass` (`Dielectric`, `Conductor`, `Subsurface`, `HairFiber`, `WovenCloth`), base/sub-strata albedo/roughness/metallic, IOR, anisotropy, SSS, porosity |
| `Layer2MicrostructureOptics` | `48 B` | `16 B` | Micro-glint weight/roughness, Airy thin-film nm/IOR, clearcoat, Charlie sheen + tint, polarization strength |
| `Layer3PhysicalDecay` | `64 B` | `16 B` | Primary & secondary `DecayModeId` (`0..47`), severity/mix, spalling, flaking curl, moss velvet, patina cover/tint/roughness, craquelure, perforation mask/cutoff, cavity AO |
| `Layer4SurfaceLiquid` | `48 B` | `16 B` | Rain film depth (mm), capillary wicking, meniscus roughness, liquid coverage, liquid IOR, Beer-Lambert $\sigma_a$, stain strength/tint, oil film nm, porous darkening power |
| `Layer5WorldLightingCamera` | `32 B` | `16 B` | `hookFlags` (`kMaterialHookShadowAlphaPerforation`, `kMaterialHookRestirGi`, `kMaterialHookGiDiffuseFloor`, `kMaterialHookLensDispersion`), shadow alpha threshold, GI roughness floor, Abbe dispersion, HDR emissive + ReSTIR weight |
| **`ComposedMaterialGpuBlock`** | **`288 B`** | `16 B` | Unified 5-layer GPU parameter block (`32 + 64 + 48 + 64 + 48 + 32 = 288 B`) |
| `ComposedEvalQuery` | `48 B` | `16 B` | Tangent-space `V`, `L`, glint UV, footprint, dispersion shift |
| `ComposedEvalResult` | `64 B` | `16 B` | 5-layer BRDF RGB + opacity, 4-stage transmittance chain, analytical directional albedo + effective roughness, world hook flags |
| `WhiteFurnaceEvalOutput` | `32 B` | `16 B` | Integrated directional albedo RGB + max channel, min sample, combined transmittance, $\cos\theta_v$, finiteness flag |
| `WhiteFurnaceBatchParams` | `16 B` | `16 B` | Metal kernel batch dispatch parameters (`elementCount`, `sampleCount`) |

#### Complete 48-Mode Physical Decay Taxonomy (`DecayModeId`, `kComposerDecayModeCount = 48`)

| Family | Range | Exact `DecayModeId` Enumerators |
| :--- | :---: | :--- |
| **Mechanical & Structural** | `0..7` | `Spalling`, `FlakingCurl`, `Craquelure`, `EdgeChipping`, `SurfaceAbrasion`, `ImpactGouging`, `Delamination`, `FatigueCracking` |
| **Corrosion & Chemical** | `8..15` | `IronRust`, `CopperVerdigris`, `SilverTarnish`, `BronzePatina`, `GalvanicPitting`, `AcidEtching`, `SaltEfflorescence`, `SulfationCrust` |
| **Biological & Organic** | `16..23` | `MossVelvet`, `CrustoseLichen`, `DampAlgae`, `BlackMold`, `DryRot`, `FungalStaining`, `RootSpalling`, `BiofilmSlime` |
| **Thermal & Radiative** | `24..31` | `PyrolysisChar`, `SootDeposit`, `HeatTintOxide`, `Vitrification`, `UvPhotobleaching`, `ThermalCrazing`, `FreezeThawSpall`, `FrostHeaveCrack` |
| **Particulate & Weathering** | `32..39` | `WindblownDust`, `MudSplatter`, `AshFallout`, `CalcifiedScale`, `PigmentChalking`, `RainStreaking`, `MineralRunoff`, `AtmosphericGrime` |
| **Textile, Fibrous & Perforation** | `40..47` | `EdgeFraying`, `MothPerforation`, `SeamTear`, `WaterloggedFelt`, `OilEmbrittlement`, `CreasePolish`, `DyeBleedFade`, `SaltStiffening` |

#### Lock-Free Bindless Allocation & Runtime Kernels

- **`MaterialBindlessSlotRegistry`:** Lock-free `std::atomic<uint32_t>` CAS range allocator (`allocateRange(slotCount)`) starting at `bindless_base_slot_offset = 16` up to `max_bindless_slots = 262144`, preventing bindless descriptor collisions with zero steady-state heap allocations.
- **`OrraMaterialComposer`:** Pre-allocates a fixed slab of `ComposedMaterialGpuBlock` entries (`initialize(cfg, reserveMaterials)`), resets per-frame (`resetFrame()`), and packs materials in-place via `composeIntoSlot(desc, outMaterialId)` -> `packComposedMaterialBlock(...)`.
- **Metal 3.1 Kernels** ([OrraMaterialComposer.metal](../../Shaders/OrraMaterialComposer.metal)):
  1. `orraComposeEvaluateMaterialKernel` — batched 5-layer evaluation calling `evaluateComposedMaterialCore`
  2. `orraComposeWhiteFurnaceKernel` — 3-strategy balance-heuristic MIS hemisphere directional-albedo verification calling `integrateComposedWhiteFurnace`

---

### 2.3 `FeatureShaderGraph` & Recipe Build Pipeline (`Engine/Build/`)

`FeatureShaderGraph` (`FeatureShaderGraph.{h,hpp}`) provides feature-selected Metal shader composition, sub-millisecond pre-compile validation, bidirectional `#line` source mapping, compiler diagnostic root-cause collapsing, and tri-mode header hygiene enforcement.

#### Core Contracts & Pre-Compile Linker (`FeatureGraphResolver`)

- **Atomic Feature Cartridge (`FeatureCartridgeSpec`):** Declares `featureId`, `sourceFile`, `sourceLine`, `shaderSource`, `exportedSymbols`, `requiredSymbols`, `dependsOnFeatures`, `functionConstants` (`FeatureFunctionConstantSpec`: `Bool`, `Int32`, `UInt32`, `Float32`), `configModulePath` + `requiredConfigKeys`, `bufferBindings` & `textureBindings` (`FeatureBindingSpec` with `BindingAccessMode`: `ReadOnly`, `WriteOnly`, `ReadWrite`, `Sample`), `renderStageName`, `physicalFieldBusPorts`, `requiredFrameworks`, `podAbiStructName` + `podAbiSizeBytes`, and optional `exportAsDynamicLibrary` + `dynamicLibraryDecls`.
- **Pre-Compile Checks (`FeatureGraphErrorCode`, 22 codes):** `FeatureCartridgeRegistry` + `FeatureGraphResolver` validate dependency graphs (`MissingFeatureDependency`, `CircularFeatureDependency`), symbol ownership and lexical body verification (`MissingRequiredSymbol`, `DeclaredSymbolMissingInSource`, `DuplicateExportedSymbolOdr`), resource slot collisions (`BufferSlotCollision`, `TextureSlotCollision`, `FunctionConstantSlotCollision`), strict Engine config keys (`MissingRequiredConfigKey`, `ConfigParseOrTypeError`), host POD ABI byte strides (`AbiStrideMismatch`), frameworks (`MissingRequiredFramework`), and header hygiene (`HeaderHygieneViolation`) before launching Metal compilation.
- **Content-Addressed Bundle (`ResolvedFeatureBundle`):** Produces topological dependency order (`resolvedTopoOrder`), `reverseDependents`, `composedMetalSource` (plus `dynamicLibrarySource` and `entryPointLinkSource` for `MTLDynamicLibrary` linking), a bidirectional `SourceMap` (`mapGeneratedLine`, `findByOriginalLocation`, `mapOriginalLocation`, `mapFeatureLine`), a SHA-256 `bundleActionKey` (`Digest256`), `activeFunctionConstants`, and `bindingManifest`.

#### Bidirectional `#line` SourceMap & Diagnostic Remapper (`DiagnosticRemapper`)

When `enable_source_map_line_directives = true`, composed Metal translation units carry `#line` directives tied to `SourceMapEntry` records (`generatedLine`, `featureId`, `originalFile`, `originalLine`, `symbolHint`). `DiagnosticRemapper` parses raw Metal compiler diagnostics, maps generated line numbers back to the exact authored cartridge file/line/column, collapses cascaded downstream errors (`deduplicate_cascaded_diagnostics = true`, tracking `collapsedCascadeCount`), and formats terminal or strict JSON diagnostics (`formatTerminal`, `formatJson`).

#### Tri-Mode Header Hygiene Scanner (`HeaderHygieneScanner`)

`HeaderHygieneScanner` performs pre-flight lexical scans across shared headers (`HeaderHygieneInput`) and enforces 5 `HeaderHygieneKind` invariants:
1. `DuplicateSiblingHelperSymbol` (`duplicate_sibling_helper_symbol`) — detects ODR collisions across sibling headers
2. `Cpp17NestedNamespaceInMslHeader` (`cpp17_nested_namespace_in_msl_header`) — catches `namespace a::b` in MSL-included headers (MSL requires nested `namespace a { namespace b {`)
3. `UnguardedObjcInCppHeader` (`unguarded_objc_in_cpp_header`) — catches unguarded Objective-C constructs outside `#ifdef __OBJC__`
4. `SigemptysetMacroTrap` (`sigemptyset_macro_trap`) — catches macOS POSIX macro conflicts
5. `ForbiddenOslShaderNodeScript` (`forbidden_osl_shader_node_script`) — enforces the hard OSL ban at header scan time

#### Project Shader Recipe Pipeline (`ShaderManifest.hpp`, `ShaderDraft.hpp`, `ShaderPipeline.hpp`, `ShaderReport.hpp`)

Built directly on `FeatureCartridgeRegistry` + `FeatureGraphResolver` + `OrraDagEngine`:
- `Manifest` declares `roots`, `modules` (`name`, `imports`, `sources` including `folder/*.metal` globs), and `bindings` (`feature`, `owner`, `entry`, `stage`, `argument`, `buffer`, `header`, `profile`, `option`, `test`).
- `resolve(...)` validates non-escaping canonical workspace paths, verifies declared config options against their JSON profiles, prevents `(stage, entry, buffer)` slot collisions, and generates `OrraShaderBindings.h` containing `enum : unsigned { orra_<stage>_<entry>_<argument> = <buffer>u };` via `bindingHeader(plan)`.
- `compile(...)` content-addresses each recipe under `<indexRoot>/shader-recipes/<sha256>/` (`Module.metal` + `OrraShaderBindings.h`), delegates AIR compilation, linking, and pipeline prewarming to `OrraDagEngine::buildIncrementalShaderPipeline`, and verifies Metal's dependency scanner registered every declared input.

---

## 3. Wave 2 — Multi-DCC Shader Exchange & 64-Cartridge Canonical Shader Library

### 3.1 `OrraShaderExchange` (`OrraShaderExchange.{h,hpp}`)

`OrraShaderExchange` converts material graphs losslessly through a superset canonical representation (`CanonicalShaderGraph` + `CanonicalPbrMaterialParams`) with explicit per-socket provenance (`SocketBindingRecord`), recursive group flattening, OCIO color-space conversion, UDIM tile token preservation, a hard recursive OSL ban, and a 4-way cross-DCC parity harness.

#### Supported DCC & Open Standard Formats (`ShaderDccFormat`, 9 Formats)

| `ShaderDccFormat` | Canonical Name | Direction | Supported Nodes & Features |
| :--- | :--- | :---: | :--- |
| `BlenderCyclesMetalJson` (`0`) | `blender_cycles_metal_json` | Import & Export | Blender 4.x+ Metal Cycles `ShaderNodeTree` JSON: `ShaderNodeBsdfPrincipled` v4, `ShaderNodeBsdfHairPrincipled`, `MixShader`/`AddShader`, `ValToRGB`, `TexNoise`/`Voronoi`/`Wave`/`Gabor`, `TexImage` + UDIM, `Bump`/`NormalMap`/`Displacement`, recursive `ShaderNodeGroup` flattening (`max_group_flatten_depth = 32`) |
| `MayaAsciiMa` (`1`) | `maya_ascii_ma` | Import & Export | Autodesk Maya ASCII `.ma`: `standardSurface`, `openPBRSurface`, `aiStandardSurface`, `aiStandardHair`, `aiCarPaint`, `aiLayerShader`, `aiMixShader`, `file` + OCIO + UDIM, `place2dTexture`, `bump2d`, `aiNormalMap`, `remapValue`, `ramp`, `aiNoise`, `aiThinFilm`, nested `container`/`dagContainer` flattening |
| `MayaHypershadeJson` (`2`) | `maya_hypershade_json` | Import | Maya Hypershade JSON graphs (`importMayaJson`) |
| `MayaLookdevXJson` (`3`) | `maya_lookdevx_json` | Import & Export | Maya LookdevX / OpenPBR JSON graphs with recursive `compound`/`nodegraph` flattening (`importMayaJson`, `exportMayaLookdevXJson`) |
| `MaterialX139` (`4`) | `materialx_1_39` | Import & Export | MaterialX v1.39 `.mtlx` XML (`open_pbr_surface`, `standard_surface`, `image` with `colorspace`) |
| `OpenUsdShadeUsda` (`5`) | `openusd_usdshade_usda` | Import & Export | OpenUSD UsdShade `.usda` (`UsdPreviewSurface` + OpenPBR/MaterialX inputs) |
| `Gltf2PbrJson` (`6`) | `gltf_2_0_pbr` | Import & Export | glTF 2.0 PBR JSON plus 9 `KHR_materials_*` extensions |
| `OrraMetal31` (`7`) | `orra_metal_3_1` | Export | Native Metal 3.1 `.metal` source with `#line` source maps (`emit_metal_source_maps = true`) |
| `UnrealHlslUsh` (`8`) | `unreal_hlsl_ush` | Export | Unreal Engine 5 HLSL `.ush` plus Material Function Parameter Manifest (`emit_ue5_manifest = true`) |

#### Strict Recursive OSL Ban, Color Space Mapping & Zero-Silent-Drops Provenance

- **Recursive OSL Ban (`isForbiddenOslNodeType`):** Whenever `forbid_osl_nodes = true`, every importer recursively inspects node types, XML tags, and UsdShade `info:id` attributes across all `ShaderNodeGroup`, `container`, `dagContainer`, `compound`, and `nodegraph` depths. Any match to `shadernodescript`, `oslshader`, `aioslshader`, `mayaoslshader`, `osl`, `nd_osl`, or substrings `oslshader` / `shadernodescript` aborts import immediately with diagnostic code `OSL_FORBIDDEN`, sets `ExchangeReport::oslViolationDetected = true`, and records the full nested path in `oslViolationPath`.
- **OCIO Color-Space & UDIM Preservation:** `ColorSpaceId` (`LinearRec709`, `Srgb`, `AcesCg`, `NonColorRaw`, `LinearRec2020`, `Unknown`) maps cleanly across Blender (`Linear Rec.709`, `sRGB`, `ACEScg`, `Non-Color`), Maya OCIO (`scene-linear Rec.709-sRGB`, `Utility - sRGB - Texture`, `ACEScg`, `Raw`), and MaterialX (`lin_rec709`, `srgb_texture`, `acescg`, `none`). `detectUdimInPath` detects `<UDIM>`, `<udim>`, `%(UDIM)d`, and 4-digit Mari tile suffixes (`1001..1099`) when `preserve_udim_tokens = true`.
- **Zero Silent Drops (`BindingStatus`):** Every imported or exported socket produces a `SocketBindingRecord` classified as `Mapped`, `Approximated`, or `Dropped`. Under `strict_zero_silent_drops = true`, unhandled sockets are explicitly surfaced in `ExchangeReport` / `ExportArtifact` rather than silently discarded.

#### 4-Way Cross-DCC Parity Harness (`CrossDccParityHarness`)

`CrossDccParityHarness::evaluateFourWay` and `comparePair` evaluate all 6 pairwise combinations of 4 backends (`ParityBackendKind`: `BlenderCyclesMetal`, `MayaOpenPbr`, `OrraMetal31`, `Ue5Hlsl`) over a stratified angular swatch (`parity_swatch_samples = 64`) and decompose residuals across 6 lobes (`ParityLobeKind`: `DiffuseAlbedo`, `GgxSpecular`, `Sheen`, `Clearcoat`, `ThinFilm`, `Subsurface`):

| Metric | Default Config Key & Threshold (`orra_shader_exchange_config.json`) |
| :--- | :--- |
| Combined RGB RMS | `parity_max_rms = 0.035` |
| Mean CIEDE2000 $\Delta E_{00}$ | `parity_max_ciede2000 = 3.0` |
| Structural Similarity (Wang 2004 SSIM) | `parity_min_ssim = 0.96` |
| Specular Highlight Centroid Shift | `parity_max_centroid_shift_deg = 2.5` deg |
| White-Furnace Directional Albedo Delta | `parity_max_white_furnace_delta = 0.03` (ceiling `white_furnace_energy_limit = 1.005`) |
| Automated Lobe Attribution | Reports `dominantMismatchLobe`, `lobeAttributionConfidence`, and per-lobe `lobeResidualRms[7]` |

---

### 3.2 `OrraCanonicalShaderLibrary` (`OrraCanonicalShaderLibrary.{h,hpp,metal}`)

`OrraCanonicalShaderLibrary` ships **64 composable physical, stylized, and multi-sensor shader cartridges** partitioned into **5 families (`12 + 12 + 14 + 16 + 10 = 64`)**, all evaluated through a unified single-source-of-truth C++20 / Metal 3.1 core (`evaluateCanonicalCartridgeCore`) supporting 9 `CanonicalOpticsMode` paths (`StandardPbr`, `ComplexIorConductor`, `AiryThinFilm`, `BraggCholesteric`, `CauchyDispersion`, `MarschnerHair`, `GlintDualLobe`, `Stylized`, `MultiSensor`) and 8 `CartridgeFeatureFlags` (`ProceduralWeave`, `ProceduralCavity`, `WetCapillary`, `Perforation`, `DecayCoupled`, `Bioluminescent`, `Birefringent`, `AnamorphicStreak`).

#### Verified POD ABI & Metal 3.1 Kernels

| POD Struct | Verified Size | Role |
| :--- | :---: | :--- |
| `CanonicalCartridgeParams` | `144 B` | Complete cartridge optical/physical parameter block (all 64 table entries) |
| `CartridgeEvalInput` | `64 B` | Tangent-space `V`/`L`, temperature (K), time (s), UV, wetness, decay progress, cartridge index, thickness/depth |
| `CartridgeEvalOutput` | `64 B` | Passive BRDF RGB + analytical energy bound, emissive/sensor radiance, perturbed normal + cavity AO/opacity, diagnostics |
| `CartridgeWhiteFurnaceQuery` | `32 B` | `cartridgeIndex`, `sampleCount`, `cosThetaV`, `tempK`, UV/wetness/decay |
| `CartridgeWhiteFurnaceResult` | `32 B` | Directional albedo $E(\mu_v)$ RGB + max channel, min channel, sample count, non-finite count |
| `CartridgeReciprocityResult` | `32 B` | $f(V, L)$, $f(L, V)$, $\max|f(V,L)-f(L,V)|$, validity flag |
| `CartridgeBatchUniforms` | `16 B` | `count`, `cartridgeCount`, `flags`, pad |

Metal 3.1 kernels in [OrraCanonicalShaderLibrary.metal](../../Shaders/OrraCanonicalShaderLibrary.metal): `orraCanonicalCartridgeEvalKernel`, `orraCanonicalCartridgeWhiteFurnaceKernel`, `orraCanonicalCartridgeReciprocityKernel` (wrapped by `OrraCanonicalShaderLibraryGpuEngine` on ObjC++ and `evaluateCartridgeCpu` / `evaluateCartridgeBatchCpu` / `composeCartridges` on C++20).

#### Complete 64-Cartridge Catalog

##### Family 0 — `CharacterAndOrganic` (`kCartridgeFamilyCharacterOrganic`, IDs `0..11`, 12 Cartridges)

| ID | Unique Key | Display Name | `CanonicalOpticsMode` | Est. ALU / Regs |
| :---: | :--- | :--- | :--- | :---: |
| `0` | `char.epidermis_dermis_sss` | Epidermis/Dermis Multi-Layer SSS | `StandardPbr` | `92` / `28` |
| `1` | `char.sebum_oil_micro_lobe` | Sebum Oil Micro-Lobe | `StandardPbr` | `84` / `26` |
| `2` | `char.blush_freckle_vascular` | Blush & Freckle Vascular Tint | `StandardPbr` | `88` / `26` |
| `3` | `char.dynamic_wrinkle_cavity` | Dynamic Wrinkle Cavity | `StandardPbr` | `86` / `24` |
| `4` | `char.cornea_iris_limbus_eye` | Cornea/Iris/Limbus Caustic Eye | `CauchyDispersion` | `112` / `32` |
| `5` | `char.wet_tear_line_meniscus` | Wet Tear-Line Meniscus | `StandardPbr` | `78` / `24` |
| `6` | `char.lip_velvet_moisture` | Lip Velvet & Moisture | `StandardPbr` | `88` / `26` |
| `7` | `char.marschner_dual_scatter_hair` | Marschner Dual-Scatter Hair | `MarschnerHair` | `124` / `36` |
| `8` | `char.fine_vellus_peach_fuzz` | Fine Vellus Peach-Fuzz | `StandardPbr` | `76` / `22` |
| `9` | `char.fingernail_keratin_coat` | Fingernail Keratin Coat | `StandardPbr` | `82` / `24` |
| `10` | `char.wet_perspiration_micro_beads` | Wet Perspiration Micro-Beads | `GlintDualLobe` | `94` / `28` |
| `11` | `char.scar_bruise_sub_stratum` | Scar & Bruise Sub-Stratum | `StandardPbr` | `90` / `26` |

##### Family 1 — `TextilesAndCraft` (`kCartridgeFamilyTextilesCraft`, IDs `12..23`, 12 Cartridges)

| ID | Unique Key | Display Name | `CanonicalOpticsMode` | Est. ALU / Regs |
| :---: | :--- | :--- | :--- | :---: |
| `12` | `textile.charlie_cloth_sheen` | Charlie/Estevez Cloth Sheen | `StandardPbr` | `78` / `22` |
| `13` | `textile.anisotropic_woven_silk` | Anisotropic Woven Silk | `StandardPbr` | `92` / `26` |
| `14` | `textile.crushed_velvet_grazing_rim` | Crushed Velvet Grazing Rim | `StandardPbr` | `84` / `24` |
| `15` | `textile.diagonal_twill_weave` | Diagonal Twill Weave | `StandardPbr` | `84` / `24` |
| `16` | `textile.raw_indigo_denim` | Raw Indigo Denim | `StandardPbr` | `86` / `24` |
| `17` | `textile.brushed_wool_micro_fuzz` | Brushed Wool Micro-Fuzz | `StandardPbr` | `82` / `24` |
| `18` | `textile.stitched_seam_pleat_ao` | Stitched Seam & Pleat AO | `StandardPbr` | `80` / `22` |
| `19` | `textile.metallic_thread_embroidery` | Metallic Thread Embroidery | `ComplexIorConductor` | `98` / `28` |
| `20` | `textile.waxed_pull_up_leather` | Waxed Pull-Up Leather | `StandardPbr` | `90` / `26` |
| `21` | `textile.suede_nap_anisotropy` | Suede Nap Anisotropy | `StandardPbr` | `84` / `24` |
| `22` | `textile.fine_lace_perforation` | Fine Lace Alpha-Perforation | `StandardPbr` | `86` / `24` |
| `23` | `textile.wet_capillary_fabric_darkening` | Wet Capillary Fabric Darkening | `StandardPbr` | `88` / `26` |

##### Family 2 — `MetalsGemsAndExoticOptics` (`kCartridgeFamilyMetalsGemsExotic`, IDs `24..37`, 14 Cartridges)

| ID | Unique Key | Display Name | `CanonicalOpticsMode` | Coupled Decay ID | Est. ALU / Regs |
| :---: | :--- | :--- | :--- | :---: | :---: |
| `24` | `metal.measured_complex_ior` | Measured Complex-IOR Metals (Au/Ag/Cu/Fe/Ti) | `ComplexIorConductor` | `-1` | `96` / `28` |
| `25` | `metal.brushed_anisotropic_steel` | Brushed Anisotropic Steel | `ComplexIorConductor` | `-1` | `100` / `30` |
| `26` | `metal.patinated_bronze` | Patinated Bronze | `ComplexIorConductor` | `3` | `102` / `30` |
| `27` | `exotic.airy_thin_film_iridescence` | Airy Thin-Film Oil/Oxide Iridescence | `AiryThinFilm` | `-1` | `116` / `34` |
| `28` | `exotic.structural_opal_diffraction` | Structural Opal Diffraction | `BraggCholesteric` | `-1` | `120` / `34` |
| `29` | `exotic.dual_coat_pearlescent_lacquer` | Dual-Coat Pearlescent Lacquer | `AiryThinFilm` | `-1` | `118` / `34` |
| `30` | `gem.chromatic_dispersion_crystal` | Chromatic Dispersion Crystal | `CauchyDispersion` | `-1` | `114` / `32` |
| `31` | `gem.birefringent_calcite_ice` | Birefringent Calcite/Ice | `CauchyDispersion` | `-1` | `118` / `34` |
| `32` | `exotic.cholesteric_beetle_carapace` | Cholesteric Beetle Carapace | `BraggCholesteric` | `-1` | `122` / `34` |
| `33` | `metal.forged_hammered_steel_glints` | Forged Hammered Steel Glints | `GlintDualLobe` | `-1` | `106` / `30` |
| `34` | `metal.enamel_glaze_over_metal` | Enamel Glaze Over Metal | `StandardPbr` | `-1` | `94` / `28` |
| `35` | `glass.smoked_tinted_architectural` | Smoked Tinted Architectural Glass | `CauchyDispersion` | `-1` | `92` / `26` |
| `36` | `exotic.dichroic_coated_lens` | Dichroic Coated Lens | `AiryThinFilm` | `-1` | `116` / `34` |
| `37` | `metal.electroplated_chrome` | Electroplated Chrome | `ComplexIorConductor` | `-1` | `90` / `26` |

##### Family 3 — `WorldWeatherAnd48Decay` (`kCartridgeFamilyWorldWeatherDecay`, IDs `38..53`, 16 Cartridges)

| ID | Unique Key | Display Name | `CanonicalOpticsMode` | Coupled Decay ID | Est. ALU / Regs |
| :---: | :--- | :--- | :--- | :---: | :---: |
| `38` | `decay.red_rust_flaking_curl` | Red Rust Flaking Curl | `StandardPbr` | `0` | `102` / `30` |
| `39` | `decay.copper_verdigris_patina` | Copper Verdigris Patina | `StandardPbr` | `2` | `100` / `28` |
| `40` | `decay.freeze_thaw_spalled_stone` | Freeze-Thaw Spalled Stone | `StandardPbr` | `6` | `94` / `26` |
| `41` | `decay.moss_velvet_colonization` | Moss Velvet Colonization | `StandardPbr` | `36` | `96` / `28` |
| `42` | `decay.algae_slippery_biofilm` | Algae Slippery Biofilm | `StandardPbr` | `38` | `96` / `28` |
| `43` | `decay.bioluminescent_mycelial_veins` | Bioluminescent Mycelial Veins | `StandardPbr` | `41` | `104` / `30` |
| `44` | `decay.peeling_paint_delamination` | Peeling Paint Delamination | `StandardPbr` | `19` | `98` / `28` |
| `45` | `decay.alligator_charred_timber` | Alligator Charred Timber | `StandardPbr` | `16` | `96` / `28` |
| `46` | `weather.capillary_liquid_seepage` | Capillary Liquid Seepage & Meniscus | `StandardPbr` | `-1` | `94` / `26` |
| `47` | `decay.aged_dried_stains` | Aged Dried Blood/Mud Stains | `StandardPbr` | `30` | `94` / `26` |
| `48` | `world.triplanar_svt_bedrock` | Tri-Planar SVT Bedrock | `StandardPbr` | `-1` | `88` / `24` |
| `49` | `weather.sparkle_ice_crystal_snow` | Sparkle Ice-Crystal Snow | `GlintDualLobe` | `-1` | `108` / `30` |
| `50` | `weather.wet_asphalt_puddle_mirror` | Wet Asphalt Puddle Mirror | `StandardPbr` | `-1` | `96` / `28` |
| `51` | `world.caustic_river_ocean_water` | Caustic River/Ocean Water | `CauchyDispersion` | `-1` | `110` / `32` |
| `52` | `world.volumetric_cumulus_cloud` | Volumetric Cumulus Cloud Scatter | `StandardPbr` | `-1` | `92` / `26` |
| `53` | `world.stratified_atmospheric_fog` | Stratified Atmospheric Fog | `StandardPbr` | `-1` | `86` / `24` |

##### Family 4 — `StylizedCinemaAndMultiSensor` (`kCartridgeFamilyStylizedCinemaSensor`, IDs `54..63`, 10 Cartridges)

| ID | Unique Key | Display Name | `CanonicalOpticsMode` | Est. ALU / Regs |
| :---: | :--- | :--- | :--- | :---: |
| `54` | `stylized.quantized_cel_toon` | Quantized Cel Toon Shading | `Stylized` | `74` / `20` |
| `55` | `stylized.cross_hatch_ink_engraving` | Cross-Hatch Ink Engraving | `Stylized` | `80` / `22` |
| `56` | `stylized.painterly_brush_stroke_normal` | Painterly Brush-Stroke Normal | `Stylized` | `88` / `24` |
| `57` | `stylized.silhouette_ink_contour` | Silhouette Ink Contour | `Stylized` | `74` / `20` |
| `58` | `sensor.thermal_lwir_blackbody` | Thermal LWIR Blackbody | `MultiSensor` | `86` / `24` |
| `59` | `sensor.gen3_night_vision_phosphor` | Gen-3 Night Vision Phosphor | `MultiSensor` | `84` / `24` |
| `60` | `sensor.acoustic_sonar_depth_pulse` | Acoustic Sonar Depth Pulse | `MultiSensor` | `84` / `24` |
| `61` | `sensor.xray_attenuation_radiograph` | X-Ray Attenuation Radiograph | `MultiSensor` | `82` / `22` |
| `62` | `cinema.non_euclidean_portal_refraction` | Non-Euclidean Portal Refraction | `MultiSensor` | `98` / `28` |
| `63` | `cinema.anamorphic_halation_film` | Anamorphic Halation Film Emulsion | `MultiSensor` | `96` / `28` |

---

## 4. Wave 3 — 7-Gate Shader Checker, Click-Any-Pixel Debugger & PSO Governance

### 4.1 `OrraShaderChecker` (`OrraShaderChecker.{h,hpp,metal}`)

`OrraShaderChecker` runs a deterministic **7-gate verification pipeline** (`runAllSevenGatesMetal`, or individual `runGate1..7` entry points) uniting static graph inspection, strict Metal 3.1 compilation, live GPU physical conservation & adversarial fuzzing, CPU↔GPU parity, Apple Silicon TBDR budget enforcement, perceptual LookDev regression testing, and binding provenance auditing.

```mermaid
flowchart TD
    IN["ShaderGraphDocument + FeatureCartridgeRegistry + CheckerMaterialParams"] --> G1["Gate 1: Pre-Flight + Recursive OSL Ban + FeatureGraphResolver + HeaderHygiene"]
    G1 --> G2["Gate 2: Strict Metal 3.1 Compile (-Wall -Werror, Safe Math) + #line Remap"]
    G2 --> G3["Gate 3: White-Furnace MIS (<= 1.005) + Helmholtz (< 1e-4) + 64-Case NaN/Inf Corner Fuzz"]
    G3 --> G4["Gate 4: 100%-Element CPU <-> Metal 3.1 Parity (< 1e-4 abs & rel)"]
    G4 --> G5["Gate 5: Apple Silicon TBDR Budget (<= 32 KiB Imageblock, <= 16 Tex, >= 128 TG, Grade >= C)"]
    G5 --> G6["Gate 6: 6-Preset LookDev Golden Sphere (CIEDE2000 <= 2.0, SSIM >= 0.98, FLIP <= 0.05)"]
    G6 --> G7["Gate 7: Binding Provenance Audit + Deliberate Omission-Canary Proof"]
    G7 --> OUT["SevenGateVerificationReport + 256 B CheckerSevenGateSummaryPod + RFC 8259 JSON"]
```

#### The 7 Verification Gates

| Gate | Entry Method | Report Struct | Enforced Contracts & Default Thresholds (`orra_shader_checker_config.json`) |
| :---: | :--- | :--- | :--- |
| **1** | `runGate1PreFlight` | `Gate1PreFlightReport` | Recursive OSL ban up to `max_nested_node_depth = 64` (`reject_blender_osl_nodes`, `reject_maya_osl_nodes`), `FeatureGraphResolver` dependency/symbol/slot/ABI resolution, `HeaderHygieneScanner` |
| **2** | `runGate2MetalCompile` / `runGate2RemapOnly` | `Gate2CompileReport` | Live Metal 3.1 compile with `strict_metal_warnings_as_errors = true` and `use_safe_math_mode = true`, `#line` root-cause diagnostic remapping & cascade collapsing |
| **3** | `runGate3PhysicsAndCornerFuzzMetal` / `runGate3CpuReference` | `Gate3PhysicsFuzzReport` | **White-Furnace MIS** (`16 x 16` roughness × angle grid, `256` Heitz VNDF + cosine samples, `white_furnace_max_directional_albedo = 1.005`), **Helmholtz reciprocity** (`512` pairs, `<= 1e-4`), **Adversarial Corner Fuzz** (`64` degenerate cases with zero normals/tangents, grazing angles, `CheckerFaultBit` fault injection + atomic `CornerFuzzTrapCountersGpu` NaN/Inf/negative-radiance/overflow counters) |
| **4** | `runGate4CpuMetalParityMetal` | `Gate4ParityReport` | 100%-element scan over `parity_element_count = 1024` evaluations comparing BRDF, Fresnel, and individual lobes (`parity_max_abs_error = 1e-4`, `parity_max_rel_error = 1e-4`) |
| **5** | `runGate5TbdrBudgetMetal` / `runGate5StaticBudget` | `Gate5TbdrBudgetReport` | Inspects `MTLComputePipelineState` + `MTLComputePipelineReflection`: `tbdr_max_imageblock_bytes = 32768`, `tbdr_max_texture_fetches = 16`, `tbdr_min_threadgroup_threads = 128`, `tbdr_min_roofline_grade = "C"` |
| **6** | `runGate6LookDevSphereMetal` | `Gate6LookDevReport` | Renders 6 canonical lighting presets (`LookDevLightPreset`: `Midday`, `Overcast`, `Moonlight`, `Candlelight`, `Cavity`, `GrazingRim`) at `64 x 64` and compares via GPU `20 x 20` TG-halo perceptual comparator (`lookdev_max_ciede2000_mean = 2.0`, `lookdev_min_ssim = 0.98`, `lookdev_max_flip_mean = 0.05`, zero NaN pixels) |
| **7** | `runGate7BindingProvenance` | `Gate7BindingProvenanceReport` | Cross-checks `extractExpectedBindingsFromBundle` vs `extractMetalReflectionBindings` vs live bound slots (`ShaderBindingKind`: `Buffer`, `Texture`, `FunctionConstant`, `Sampler`) to detect omitted, unbound, unused, or downstream-overwritten bindings, then runs a deliberate omission canary (`enforce_binding_omission_canary = true`) proving the checker catches removed bindings |

#### Verified POD ABI & Metal 3.1 Kernels (`OrraShaderChecker`)

- **14 Verified POD Structs:** `CheckerMaterialParams` (`64 B`), `WhiteFurnaceParams` (`32 B`), `WhiteFurnaceCellResult` (`32 B`), `HelmholtzPairInput` (`48 B`), `HelmholtzPairOutput` (`32 B`), `CornerFuzzCase` (`80 B`), `CornerFuzzTrapCounters` / `CornerFuzzTrapCountersGpu` (`32 B`), `ParityEvalInput` (`64 B`), `ParityEvalOutput` (`32 B`), `LookDevSphereParams` (`64 B`), `LookDevPerceptualMetricsPod` (`48 B`), `CheckerGateStatusPod` (`32 B`), and `CheckerSevenGateSummaryPod` (`256 B`).
- **6 Metal 3.1 Kernels** ([OrraShaderChecker.metal](../../Shaders/OrraShaderChecker.metal)): `orraWhiteFurnaceKernel`, `orraHelmholtzReciprocityKernel`, `orraCornerCaseFuzzKernel`, `orraParityEvalKernel`, `orraLookDevSphereKernel`, `orraLookDevPerceptualCompareKernel`.

---

### 4.2 `OrraPixelDebugger`, Transactional Hot Reload & `OrraPsoGovernance` (`OrraPixelDebuggerAndPsoGovernance.{h,hpp,metal}`)

#### Click-Any-Pixel GPU Step-Debugger (`OrraPixelDebugger`)

- Captures a complete `176 B` `PixelDebugCapture` snapshot at any `(targetPixelX, targetPixelY)` up to `4096 x 4096`: `baseColor` + alpha, `worldNormal` + $N\cdot V$, `sheenLobe`, `coatLobe`, `fresnel`, `diffuseIrradiance` + $N\cdot L$, `specularRadiance` + directional-albedo estimate, `finalRadiance` + luminance, `perceptualRoughness`, `metallic`, `decayMask`, `wetFilmDepthMm`, `activeFunctionConstantMask`, `estimatedRegisters`, `energyViolationFlag`, `nanInfFlag`, coordinates, `capturedValid`, and `faultBits`.
- **Diagnostic Overlay Kernel (`orraPixelDebugOverlayKernel`):** Performs bit-level IEEE-754 finiteness detection (`dbgIsNonFiniteBits`) and energy-violation inspection (`energy_violation_threshold = 1.005`), painting faulty pixels pure neon magenta `(1.0, 0.0, 1.0, 1.0)` so NaNs can never poison the diagnostic view. Uses two-level `simd_sum`/`simd_min` → threadgroup SRAM (`768 B`) reduction into `PixelOverlayCountersGpu` (`32 B`), executing zero global atomics on clean frames.
- **Verified POD ABI:** `PixelSurfaceInput` (`64 B`), `PixelDebugCaptureRequest` (`64 B`), `PixelDebugCapture` (`176 B`), `PixelOverlayCounters` / `PixelOverlayCountersGpu` (`32 B`).
- **Metal 3.1 Kernels** ([OrraPixelDebuggerAndPsoGovernance.metal](../../Shaders/OrraPixelDebuggerAndPsoGovernance.metal)): `orraPixelDebugShadeAndCaptureKernel`, `orraPixelDebugOverlayKernel`.

#### Transactional Hot Reload (`TransactionalShaderHotReloader`)

`installInitialKnownGoodMetal` and `attemptLiveEditMetal` execute Gates 1 → 2 → 3 (`hot_reload_require_gates_1_to_3 = true`, `hot_reload_budget_ms = 10.0`) before swapping `activePso_`, `activeLibrary_`, `activeBundleKey_`, and incrementing `activeGeneration_`. If any gate fails (OSL violation, compile warning/error, or White-Furnace/Helmholtz/NaN failure), the active known-good PSO remains untouched with zero dropped frames (`rolledBackToKnownGood = true`) and returns a structured `HotReloadTransactionResult` containing `failedGate`, `offendingFeatureOrNodeId`, `file:line:column`, `fixHint`, and `diagnosticsJson`.

#### PSO Governance (`OrraPsoGovernance`)

Prevents combinatorial shader permutation explosion and runtime compilation hitches:
- **Constraint-Based Dead-Variant Pruning (`VariantConstraintRule`):** Evaluates `OptionalFeatureAxis` combinations and `SceneMaterialFeatureSet` consumers against `MutuallyExclusive` and `RequiresFeature` constraints (`pso_enable_dead_variant_pruning = true`, capped at `pso_max_reachable_variants = 4096`), deduplicating aliases into canonical content-addressed `ReachableVariantDescriptor` entries (`VariantPruningReport`).
- **Binary Archive Warm Hit-Rate & Zero-Hitch Dispatch:** Tracks `MTLBinaryArchive` (`pso_binary_archive_schema_version = 1`, `pso_target_warm_hit_rate = 0.95`) and dispatches through `PsoDispatchDecision` (`GovernedPsoState`: `Unloaded`, `WarmingAsync`, `Resident`, `Failed`). Under `pso_enforce_zero_hitch_fallback = true`, uncompiled variants never stall the main thread: they immediately return the prewarmed fallback PSO (`usedFallback = true`, `stalledMainThread = false`) while queuing asynchronous specialization, exporting metrics via `PsoGovernanceTelemetry::toJson()`.

---

## 5. Wave 4A–4D — Frontier Optical Transport, Micro-Appearance, Neural/4DGS & TBDR SER

### 5.1 Wave 4A — `SpectralPolarizedMultiBounceTransport` (`Shaders/Frontier/SpectralPolarizedMultiBounceTransport.{h,hpp,metal}`)

Implements hero-wavelength spectral transport, full 4×4 Mueller-Stokes polarization, multi-bounce N-slab Adding-Doubling, and bispectral luminescence in a single shared C++20 / Metal 3.1 header:

1. **4-Band Hero-Wavelength Spectral + 4×4 Mueller-Stokes Polarization:**
   - Carries 4 wavelengths across `[380, 780] nm` and four full Stokes vectors `(I, Q, U, V)` in `SpectralStokesPacket` (`128 B`), alongside reference tangent axis, propagation direction, optical path length, and medium IOR.
   - Supports 4 `SpmtTransportMode` operations (`FresnelReflection`, `FresnelTransmission`, `RayleighSky`, `WaveplateAndPolarizer`) with exact tangent-frame rotation $M_{\text{rot}}(\phi)$, complex Fresnel amplitudes $(r_s, r_p, t_s, t_p)$ for dielectrics and conductors ($n + ik$) capturing Brewster extinction ($R_p(\theta_B) = 0$) and metallic phase retardance $\delta = \arg(r_p) - \arg(r_s)$, plus `PolarizerFilterDesc` (`Linear`, `RightCircular`, `LeftCircular`, `WaveplateRetarder`, `CircularAnalyzer`).
   - **Cloude Physicality Validator (`CloudeValidationResult`, `32 B`):** Computes the 4 real eigenvalues of the 4×4 Hermitian Cloude coherency matrix $H(M)$ and verifies positive semi-definiteness ($\lambda_{\min} \ge -\text{tol}$, `cloude_eigen_tolerance = 0.0001`), passivity ($m_{00} + \sqrt{m_{01}^2 + m_{02}^2 + m_{03}^2} \le 1 + \text{tol}$), and Stokes Poincaré-cone realizability ($Q^2 + U^2 + V^2 \le I^2$).
2. **Multi-Bounce Microfacet + 6-Slab Belcour/Jakob Adding-Doubling:**
   - Precomputes a `32 x 32` Kulla-Conty/Zeltner GGX directional-albedo LUT $E(\mu_o, \alpha)$ and 32-entry hemispherical average $E_{\text{avg}}(\alpha)$ via 8-point Gauss-Legendre quadrature (`MicrofacetAlbedoLut`, `4,224 B`).
   - Composes up to 6 physical slabs (`AddingDoublingSlabStack`, `592 B`) ordered top-to-bottom (`LiquidFilm`, `PatinaDust`, `Clearcoat`, `ThinFilmOxide`, `Sheen`, `BaseSubstrate`) with roughness-variance propagation and MIS White-Furnace conservation (`white_furnace_ceiling = 1.005`).
3. **Bispectral 4×4 Donaldson Fluorescence, Phosphorescence & CODATA-2018 Planck Blackbody:**
   - Evaluates a 4×4 bispectral Donaldson redistribution matrix (`DonaldsonEmissionBlock`, `144 B`) enforcing strictly lower-triangular Stokes redshift ($\lambda_{\text{emit}} > \lambda_{\text{exc}}$) unless `kDonaldsonFlagAllowMultiPhotonUpconversion` is explicitly set (`enforce_strict_stokes_redshift = true`).
   - Integrates exponential phosphorescence afterglow $E(t + \Delta t) = E(t)e^{-\Delta t/\tau} + \eta I_{\text{exc}}$ and exact CODATA-2018 Planck blackbody spectral radiance ($c_1 = 119104.297240$, $c_2 = 14387.768775\ \mu\text{m}\cdot\text{K}$, Wien $b = 2897.771955\ \mu\text{m}\cdot\text{K}$, `blackbody_min_temp_k = 100.0`, `blackbody_max_temp_k = 30000.0`) converted via Wyman-Sloan-Shirley CIE 1931 CMFs.

#### Wave 4A Verified POD ABI & Metal 3.1 Kernels

- **Verified POD Structs:** `SpectralStokesPacket` (`128 B`), `AddingDoublingSlab` (`96 B`), `AddingDoublingSlabStack` (`592 B`), `DonaldsonEmissionBlock` (`144 B`), `PolarizerFilterDesc` (`32 B`), `Mueller4x4` (`64 B`), `CloudeValidationResult` (`32 B`), `MicrofacetAlbedoLut` (`4,224 B`), `SpmtBatchUniforms` (`16 B`), `SpmtPolarizedQuery` (`272 B`), `SpmtPolarizedResult` (`208 B`), `SpmtAddingDoublingQuery` (`624 B`), `SpmtAddingDoublingResult` (`96 B`), `SpmtDonaldsonQuery` (`176 B`), `SpmtDonaldsonResult` (`96 B`).
- **Host / GPU API:** `SpectralPolarizedMultiBounceTransportGpu` + CPU batch functions (`generateMicrofacetAlbedoLutCpu`, `evaluatePolarizedBatchCpu`, `evaluateAddingDoublingBatchCpu`, `evaluateDonaldsonBatchCpu`).
- **5 Metal 3.1 Kernels** ([SpectralPolarizedMultiBounceTransport.metal](../../Shaders/Frontier/SpectralPolarizedMultiBounceTransport.metal)): `spmtGenerateMicrofacetLutKernel`, `spmtFinalizeMicrofacetLutAvgKernel`, `spmtPolarizedTransportKernel`, `spmtAddingDoublingStackKernel`, `spmtDonaldsonEmissionKernel`.

---

### 5.2 Wave 4B — `MicroFiberGlintsVolumetricsAndShellRelief` (`Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.{h,hpp,metal}`)

Unifies four sub-millimeter micro-appearance and relief solvers inside `MicroFiberGlintsVolumetricsAndShellReliefEngine` (CPU) and `MicroFiberGlintsVolumetricsAndShellReliefGpuEngine` (Metal 3.1):

1. **Twisted Yarn/Ply & Flyaway Micro-Fiber Cloth/Fur BCSDF (`YarnPlyMicroClothEvaluator`):** Models twisted warp/weft yarn ply geometry (`twistAngleRad`, `plyCount`, `yarnPacking01`, `plyGrooveDepth01`), grazing flyaway sheen (`max_flyaway_rim_weight = 0.65`), capillary wet-fiber clumping (`wet_clump_tightening = 0.62`, `wet_roughness_floor = 0.04`), and Lekner-Dorf internal wet darkening within `energy_conservation_ceiling = 1.005`.
2. **Multi-Scale Analytic + Stochastic Micro-Glints & vMF/LEAN Specular AA (`MicroGlintVmfEvaluator`):** Combines Chermain/Deliot discrete stochastic micro-facet glint evaluation (`density_per_uv = 512.0`, `max_lod_levels = 12`) with von Mises-Fisher (`vmf_min_kappa = 0.5`, `vmf_max_kappa = 100000.0`) and LEAN slope-covariance (`slopeVarU`, `slopeVarV`, `slopeCovUV`) anisotropic roughness filtering for shimmer-free specular anti-aliasing.
3. **Correlated Non-Exponential Volumetrics & 4-Band Spectral SSS (`CorrelatedVolumeAndSpectralSssEvaluator`):** Evaluates Davis-Mineev / Bitterli non-exponential correlated transmittance (reducing smoothly to Beer-Lambert below `alpha_beer_threshold = 0.01`) alongside 4-wavelength `(650, 550, 490, 450 nm)` spectral subsurface scattering and backlit thin-slab transmittance across 5 `SpectralSssPresetKind` materials (`HumanDermisHemoglobin`, `MelaninEpidermis`, `JadeNephrite`, `Beeswax`, `BotanicalLeaf`).
4. **Prismatic Shell-Space Ray-Marched Micro-Displacement (`PrismaticShellReliefEvaluator`):** Marches curved tangent-space shell volumes (`coarse_steps = 16`, `binary_steps = 6`) across 3 analytic height profiles (`GaussianBump`, `CobbleWeave`, `RidgeGroove`) with soft-horizon self-shadowing (`shadow_steps = 16`) and curvature-aware silhouette clipping (`kShellFlagCurvatureSilhouetteClip`, `kShellFlagClipUvBounds`).

#### Wave 4B Verified POD ABI & Metal 3.1 Kernels

| Solver | Input Struct | Uniforms Struct | Output Struct | Metal 3.1 Kernel |
| :--- | :---: | :---: | :---: | :--- |
| Yarn/Ply Cloth BCSDF | `YarnPlyClothEvalInput` (`112 B`) | `YarnPlyClothUniforms` (`32 B`) | `YarnPlyClothEvalOutput` (`64 B`) | `evalYarnPlyMicroClothKernel` |
| Micro-Glints + vMF/LEAN | `MicroGlintVmfEvalInput` (`64 B`) | `MicroGlintVmfUniforms` (`48 B`) | `MicroGlintVmfEvalOutput` (`48 B`) | `evalMicroGlintVmfKernel` |
| Correlated Vol + 4-Band SSS | `CorrelatedVolSssEvalInput` (`112 B`) | `CorrelatedVolSssUniforms` (`32 B`) | `CorrelatedVolSssEvalOutput` (`80 B`) | `evalCorrelatedVolumeAndSpectralSssKernel` |
| Prismatic Shell Relief | `PrismaticShellReliefInput` (`96 B`) | `PrismaticShellReliefUniforms` (`32 B`) | `PrismaticShellReliefOutput` (`48 B`) | `evalPrismaticShellReliefKernel` |

---

### 5.3 Wave 4C — `SimdgroupNeuralBrdfAndRelightable4Dgs` (`Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.{h,hpp,metal}`)

1. **Apple Silicon `simdgroup_half8x8` Neural BRDF / BTF Field (`SimdgroupNeuralBrdfEngine`):**
   - Evaluates a 3-layer quantized IEEE-754 binary16 MLP (`8 -> 16 -> 16 -> 8`, `552` total parameters packed in `1,120 B` `NeuralBrdfMlpWeights`) mapping 4 Rusinkiewicz half-difference coordinates $(\cos\theta_h, \sin\theta_h, \cos\theta_d, \cos\phi_d)$ plus 4 learned latent codes (`NeuralBrdfSampleInput`, `32 B`) to RGB diffuse, RGB specular, effective roughness, and energy scale (`NeuralBrdfSampleOutput`, `32 B`) with SiLU hidden activations.
   - `evalSimdgroupNeuralBrdfKernel` launches 128-thread threadgroups (`4` independent 32-lane SIMD groups, `32` samples/TG) staging all MLP weights and broadcasted biases once in `1,664 B` of threadgroup SRAM plus `2,048 B` of ping-pong activation tiles (`3,712 B` total SRAM) for 4× weight reuse and zero SIMD divergence across all `simdgroup_load` / `simdgroup_multiply_accumulate` / `simdgroup_store` instructions.
2. **Relightable BRDF-Decomposed 4D Gaussian Splats (`Relightable4DgsShadingEngine`):**
   - Decomposes each dynamic splat (`Relightable4DgsSplat`, `112 B`) into world center, opacity, 3D covariance scales, orientation quaternion, linear base albedo, metallic, world normal, roughness, SSS weight, residual SH0, wet-film depth, decay mask, and shadow occlusion.
   - `relight4DgsSplatsKernel` shades up to `16` live `DynamicLightPrompt` emitters (`64 B`; `Directional`, `Point`, `Area` with roughness widening) incorporating GGX specular, wet-film Fresnel darkening & coat boost, decay modulation, and wrap SSS (`Relit4DgsSplatOutput`, `48 B`).
3. **Live GPU Differentiable Relighting & LookDev Auto-Matcher (`GpuDifferentiableLookdevFitter`):**
   - Optimizes 6 physical material parameters (`albedoRGB`, `roughness`, `metallic`, `coat`, packed in `32 B` `LookdevMaterialParams`) against reference swatch pixels (`LookdevSwatchPixel`, `80 B`) via two deterministic GPU kernels: `diffLookdevAdjointReduceKernel` (exact analytical reverse-mode adjoint + threadgroup binary-tree reduction, `256` threads/group) and `diffLookdevAdamStepKernel` (ordered cross-group reduction + bias-corrected Adam update in `160 B` `DiffLookdevFitState`, `64` threads/group, `lookdev_max_iterations = 60`, `lookdev_target_mse = 1e-6`).

#### Wave 4C Verified POD ABI & Metal 3.1 Kernels

- **Verified POD Structs:** `NeuralBrdfMlpWeights` (`1,120 B`), `NeuralBrdfSampleInput` (`32 B`), `NeuralBrdfSampleOutput` (`32 B`), `NeuralBrdfDispatchUniforms` (`16 B`), `Relightable4DgsSplat` (`112 B`), `DynamicLightPrompt` (`64 B`), `Relit4DgsSplatOutput` (`48 B`), `Relight4DgsUniforms` (`48 B`), `LookdevSwatchPixel` (`80 B`), `LookdevMaterialParams` (`32 B`), `DiffLookdevFitState` (`160 B`), `DiffLookdevUniforms` (`32 B`).
- **4 Metal 3.1 Kernels** ([SimdgroupNeuralBrdfAndRelightable4Dgs.metal](../../Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.metal)): `evalSimdgroupNeuralBrdfKernel`, `relight4DgsSplatsKernel`, `diffLookdevAdjointReduceKernel`, `diffLookdevAdamStepKernel`.

---

### 5.4 Wave 4D — `TbdrWaveCompactionSerAndCrossPhysicsOptics` (`Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.{h,hpp,metal}`)

#### TBDR 8×8 Tile-Binned Software SER, `MTLVisibleFunctionTable` & Inline Hardware RT

Designed specifically for Apple Silicon Tile-Based Deferred Rendering (TBDR) SRAM budgets and 32-wide SIMD groups (`TbdrWaveCompactionSerCpuEngine` + `TbdrWaveCompactionSerMetalRuntime`):

```mermaid
flowchart LR
    P0["Pass 0: tbdrClearWaveStateKernel"] --> P1["Pass 1: tbdrClassifyTilesKernel (8x8 SIMD-Ballot, 0 Atomics, 4,240 B <= 32 KiB SRAM)"]
    P1 --> P2A1["Pass 2A-1: tbdrWaveBlockScanKernel (256-Thread TG-SRAM + SIMD Scan)"]
    P2A1 --> P2A2["Pass 2A-2: computeWaveClassOffsetsKernel (Global Offsets + Telemetry)"]
    P2A2 --> P2B["Pass 2B: compactMaterialWavesKernel (O(1) 4-Bit Radix Ballot Bijection)"]
    P2B --> P3["Pass 3: shadeCompactedWavesVftKernel (MTLVisibleFunctionTable + Inline RT + Cross-Physics)"]
    XPH["evaluateCrossPhysicsOpticsKernel (4-Domain Live Optical Coupler)"] -.->|"Coupled Tint / Normal / Emissive"| P3
```

- **Hard On-Chip TBDR SRAM Cap:** `TileImageblockFrame` (`64` `TileImageblockPixel` entries of `64 B` + class counts/offsets + tile metadata) is compile-time verified at **`4,240 B <= 32,768 B`** (`32 KiB`), leaving ample headroom in Apple Silicon tile memory.
- **Zero-Atomic Tile Classification & Deterministic Bijection:** `tbdrClassifyTilesKernel` classifies 8×8 VisBuffer tiles across up to `16` material classes (`MaterialWaveClass`: `Dielectric`, `AnisotropicMetal`, `ThinFilmIridescent`, `SubsurfaceOrganic`, `WetDecayedStone`, `EmissiveCorona`) using `simd_ballot` without per-pixel global atomics. `tbdrWaveBlockScanKernel` and `computeWaveClassOffsetsKernel` build exact class offsets; `compactMaterialWavesKernel` emits a bijective compacted pixel stream (`WaveCompactionPixelRecord`, `16 B`) validated against `min_compacted_coherence_ratio = 0.9` (`PixelBijectionReport` & `WaveCoherenceMetrics`).
- **Metal 3.1 `MTLVisibleFunctionTable` & Inline Ray Tracing:** `shadeCompactedWavesVftKernel` dispatches `WaveShadeInput` (`144 B`) through `visible_function_table<float4(WaveShadeInput)>` across 6 `[[visible]]` material functions (`shadeMaterialDielectric`, `shadeMaterialAnisotropicMetal`, `shadeMaterialThinFilmIridescent`, `shadeMaterialSubsurfaceOrganic`, `shadeMaterialWetDecayedStone`, `shadeMaterialEmissiveCorona`) while tracing inline hardware micro-shadows and micro-reflections via `raytracing::intersector<raytracing::triangle_data>` (`rt_shadow_ray_bias_m = 0.002`) and validating parity against `shadeUnsortedReferenceKernel`.

#### Live 4-Domain Cross-Physics Optical Coupler (`CrossPhysicsOpticCoupler`)

Translates live simulation state from OrraMetal's physics solvers ([NextGenPhysicsDepthAndBreadth.md](../Physics/FrontierNext/NextGenPhysicsDepthAndBreadth.md)) into optical reflectance, normal perturbation, and HDR emission (`CrossPhysicsOpticalInputGpu`, `112 B` → `CrossPhysicsOpticalOutputGpu`, `96 B`):

1. **Thermal Temper-Color Oxidation (`kCrossPhysThermalTemper`):** Integrates Arrhenius parabolic $\text{Fe}_3\text{O}_4$ oxide film growth (`temper_oxide_pre_exp_nm2_per_s = 7020.0`, `temper_oxide_activation_k = 3000.0`, onset `170 °C`, capped at `1200 nm`) and evaluates 16-bin `[380..780 nm]` CIE 1931 spectral Airy multi-beam thin-film interference (`n_ox = 2.40` over steel `n = 2.48, k = 3.43`), reproducing metallurgical straw → violet → peacock blue → grey-blue temper progressions.
2. **Photoelastic Stress-Fringe Birefringence (`kCrossPhysPhotoelasticStress`):** Applies the Maxwell stress-optic law ($\delta(\lambda) = \frac{2\pi}{\lambda} C |\sigma_1 - \sigma_2| t$) under crossed polarizers to render spectral rainbow interference fringes across strained transparent solids.
3. **Acoustic Modal Micro-Ripple Shimmer (`kCrossPhysAcousticRipple`):** Converts modal displacement amplitude $A$, dominant frequency $f$, and capillary/flexural wave speed $c_w$ into micro-ripple normal perturbation and Kaplanyan/Toksvig micro-slope specular roughness shimmer.
4. **Dielectric Corona & Arc UV Emission + Donaldson Fluorescence (`kCrossPhysDielectricCorona`):** Strictly zero when $E \le E_{\text{breakdown}}$ (`default_breakdown_field_vm = 3.0e6 V/m`); above breakdown, computes humidity-modulated violet corona radiance plus UV-to-visible Stokes fluorescence via Donaldson quantum yield.

#### Wave 4D Verified POD ABI & Metal 3.1 Kernels

- **Verified POD Structs:** `TileImageblockPixel` (`64 B`), `TileImageblockFrame` (`4,240 B`), `VisBufferSampleGpu` (`64 B`), `WaveMaterialDescriptorGpu` (`64 B`), `TileClassificationRecordGpu` (`96 B`), `WaveCompactionPixelRecord` (`16 B`), `WaveCompactionUniformsGpu` (`96 B`), `WaveCompactionSummaryGpu` (`160 B`), `WaveShadeInput` (`144 B`), `WaveRayStatsGpu` (`16 B`), `CrossPhysicsOpticalInputGpu` (`112 B`), `CrossPhysicsOpticalOutputGpu` (`96 B`), `CrossPhysicsBatchUniformsGpu` (`32 B`).
- **8 Compute Kernels + 6 `[[visible]]` Functions** ([TbdrWaveCompactionSerAndCrossPhysicsOptics.metal](../../Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.metal)): `tbdrClearWaveStateKernel`, `tbdrClassifyTilesKernel`, `tbdrWaveBlockScanKernel`, `computeWaveClassOffsetsKernel`, `compactMaterialWavesKernel`, `shadeCompactedWavesVftKernel`, `shadeUnsortedReferenceKernel`, `evaluateCrossPhysicsOpticsKernel`.

---

## 6. Mirrored Config Schemas, Studio Zero-Overhead Wiring, CLI & MCP Reference

### 6.1 Exact Mirrored Configuration Paths (`schema_version == 1`)

Every subsystem loads its strict Engine JSON configuration via `engine::core::ConfigRegistry::loadEngine<T>(...)` (`finishStrict()` rejects unknown or missing keys). Note the exact mirrored filename for Wave 4C (`simdgroup_neural_brdf_and_relightable4_dgs_config.json`, matching camel-to-snake splitting of `Relightable4Dgs`):

| Wave | C++ Config Struct | Logical Module Path | Exact Mirrored File Path |
| :--- | :--- | :--- | :--- |
| **1A** | `OrraShaderIRConfig` | `Shaders/OrraShaderIR` | [OrraMetal/Engine/Config/Shaders/orra_shader_ir_config.json](../../Config/Shaders/orra_shader_ir_config.json) |
| **1B** | `OrraMaterialComposerConfig` | `Shaders/OrraMaterialComposer` | [OrraMetal/Engine/Config/Shaders/orra_material_composer_config.json](../../Config/Shaders/orra_material_composer_config.json) |
| **1C** | `FeatureShaderGraphConfig` | `Build/FeatureShaderGraph` | [OrraMetal/Engine/Config/Build/feature_shader_graph_config.json](../../Config/Build/feature_shader_graph_config.json) |
| **2A** | `OrraShaderExchangeConfig` | `Shaders/OrraShaderExchange` | [OrraMetal/Engine/Config/Shaders/orra_shader_exchange_config.json](../../Config/Shaders/orra_shader_exchange_config.json) |
| **2B** | `OrraCanonicalShaderLibraryConfig` | `Shaders/OrraCanonicalShaderLibrary` | [OrraMetal/Engine/Config/Shaders/orra_canonical_shader_library_config.json](../../Config/Shaders/orra_canonical_shader_library_config.json) |
| **3A** | `OrraShaderCheckerConfig` | `Shaders/OrraShaderChecker` | [OrraMetal/Engine/Config/Shaders/orra_shader_checker_config.json](../../Config/Shaders/orra_shader_checker_config.json) |
| **3B** | `OrraPixelDebuggerAndPsoGovernanceConfig` | `Shaders/OrraPixelDebuggerAndPsoGovernance` | [OrraMetal/Engine/Config/Shaders/orra_pixel_debugger_and_pso_governance_config.json](../../Config/Shaders/orra_pixel_debugger_and_pso_governance_config.json) |
| **4A** | `SpectralPolarizedMultiBounceTransportConfig` | `Shaders/Frontier/SpectralPolarizedMultiBounceTransport` | [OrraMetal/Engine/Config/Shaders/Frontier/spectral_polarized_multi_bounce_transport_config.json](../../Config/Shaders/Frontier/spectral_polarized_multi_bounce_transport_config.json) |
| **4B** | `MicroFiberGlintsVolumetricsAndShellReliefConfig` | `Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief` | [OrraMetal/Engine/Config/Shaders/Frontier/micro_fiber_glints_volumetrics_and_shell_relief_config.json](../../Config/Shaders/Frontier/micro_fiber_glints_volumetrics_and_shell_relief_config.json) |
| **4C** | `SimdgroupNeuralBrdfAndRelightable4DgsConfig` | `Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs` | [OrraMetal/Engine/Config/Shaders/Frontier/simdgroup_neural_brdf_and_relightable4_dgs_config.json](../../Config/Shaders/Frontier/simdgroup_neural_brdf_and_relightable4_dgs_config.json) |
| **4D** | `TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig` | `Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics` | [OrraMetal/Engine/Config/Shaders/Frontier/tbdr_wave_compaction_ser_and_cross_physics_optics_config.json](../../Config/Shaders/Frontier/tbdr_wave_compaction_ser_and_cross_physics_optics_config.json) |

### 6.2 `VisualsAndMaterialsStudio` Zero-Overhead Opt-In Wiring

In [VisualsAndMaterialsStudio.hpp](../../API/VisualsAndMaterialsStudio.hpp), all 12 OrraShader Wave 1–4D opt-in booleans in `VisualsAndMaterialsStudioConfig` default to `false` so baseline initialization allocates **0 B CPU heap and 0 B GPU VRAM** for unused shader subsystems (tracked via `VisualsStudioMemoryTelemetry`). Each subsystem can be activated either declaratively in `API/VisualsAndMaterialsStudio` config or lazily at runtime:

| Config Key (`VisualsAndMaterialsStudioConfig`) | Lazy CPU Enabler (`StudioResult<T*>`) | Lazy Metal GPU Enabler (`#ifdef __OBJC__`) |
| :--- | :--- | :--- |
| `enable_orra_shader_ir` | `enableOrraShaderIr()` → `OrraShaderIrRuntime*` | *(CPU IR / codegen / bytecode runtime)* |
| `enable_orra_material_composer` | `enableOrraMaterialComposer(reserveMaterials = 256)` → `OrraMaterialComposer*` | *(packs `ComposedMaterialGpuBlock` buffers)* |
| `enable_orra_shader_exchange` | `enableOrraShaderExchange()` → `OrraShaderExchangeHub*` | *(CPU multi-DCC exchange & 4-way parity)* |
| `enable_canonical_shader_library` | `enableCanonicalShaderLibrary()` → `CanonicalShaderLibraryRuntime*` | `enableCanonicalShaderLibraryGpu(dev, lib, ...)` → `OrraCanonicalShaderLibraryGpuEngine*` |
| `enable_orra_shader_checker` | `enableOrraShaderChecker()` → `OrraShaderChecker*` | *(GPU methods take `device`, `queue`, `checkerLib` directly)* |
| `enable_orra_pixel_debugger` | `enableOrraPixelDebugger()` → `OrraPixelDebugger*` | *(Metal capture methods take `device`, `queue`, `lib`)* |
| `enable_orra_hot_reloader` | `enableOrraHotReloader()` → `TransactionalShaderHotReloader*` | *(atomic Gates 1–3 Metal live edit methods)* |
| `enable_orra_pso_governance` | `enableOrraPsoGovernance()` → `OrraPsoGovernance*` | *(async `MTLBinaryArchive` specialization & fallback)* |
| `enable_spectral_polarized_transport` | `enableSpectralPolarizedTransport()` → `SpectralPolarizedTransportRuntime*` | `enableSpectralPolarizedTransportGpu(dev, lib)` → `SpectralPolarizedMultiBounceTransportGpu*` |
| `enable_micro_fiber_glints_volumetrics` | `enableMicroFiberGlintsVolumetrics()` → `MicroFiberGlintsVolumetricsAndShellReliefEngine*` | `enableMicroFiberGlintsVolumetricsGpu(dev, queue, lib)` → `MicroFiberGlintsVolumetricsAndShellReliefGpuEngine*` |
| `enable_simdgroup_neural_brdf_4dgs` | `enableSimdgroupNeuralBrdf4Dgs()` → `SimdgroupNeuralBrdfAnd4DgsRuntime*` | `enableSimdgroupNeuralBrdf4DgsGpu(dev, lib)` → `SimdgroupNeuralBrdfAnd4DgsRuntime*` |
| `enable_tbdr_wave_compaction_ser` | `enableTbdrWaveCompactionSer(w, h)` → `TbdrWaveCompactionSerRuntime*` | `enableTbdrWaveCompactionSerGpu(dev, queue, hdrPath, metalPath)` → `TbdrWaveCompactionSerMetalRuntime*` |

### 6.3 `Tools/orra shader` CLI Command Reference

Implemented natively in C++20 inside [OrraCli.mm](../../CLI/OrraCli.mm) (`cmdShader`) and invoked via [Tools/orra](../../../../Tools/orra) (zero Python; all subcommands support `--json` for machine-readable CI/editor consumption):

| CLI Command | Arguments & Flags | Function |
| :--- | :--- | :--- |
| `Tools/orra shader check [paths...]` | `[--strict]` `[--json]` | Verifies Metal 3.1 shaders, recursive OSL ban (Blender & Maya), strict Engine JSON config schemas, helper bodies, and `#line` source maps |
| `Tools/orra shader cartridges` | `[--family <id\|name>]` `[--search <query>]` `[--json]` | Indexes and queries all 64 canonical cartridges with family, ALU/register/SRAM estimates, and Blender/Maya/UE5 mappings |
| `Tools/orra shader import-blender <graph.json>` | `[--out <canonical.json>]` `[--strict]` `[--json]` | Imports native Blender Cycles Metal node JSON, flattens nested `ShaderNodeGroup`s, enforces hard OSL ban, emits canonical exchange JSON |
| `Tools/orra shader import-maya <file.ma\|json>` | `[--out <canonical.json>]` `[--strict]` `[--json]` | Imports Autodesk Maya ASCII (`.ma`) or Hypershade/LookdevX JSON, flattens nested containers/compounds, bans `oslShader`/`aiOslShader`, preserves OCIO ACEScg & UDIMs |
| `Tools/orra shader export <canonical.json>` | `--target {metal,hlsl,mtlx,usda,gltf,blender,maya}` `[--maya-format {ma,json}]` `[--out <path>]` `[--json]` | Exports canonical exchange JSON to Metal 3.1, UE5 HLSL, MaterialX, OpenUSD, glTF 2.0, Blender Cycles JSON, or Maya `.ma`/LookdevX JSON |
| `Tools/orra shader compose <layers...>` | `[--out <canonical.json>]` `[--json]` | Composes cartridges, decay modes, and 5-layer stack slots while validating energy conservation and TBDR SRAM `<= 32 KiB` |
| `Tools/orra shader pso-audit` | `[--json]` | Audits reachable PSO feature sets, dead-variant pruning, and OrraShader Waves 1–4 readiness |
| `Tools/orra shader diff <left.json> <right.json>` | `[--json]` | Diffs two canonical shader graphs socket-by-socket with physical parameter, color-space, and BRDF lobe deltas |

### 6.4 Pure C++20 `orra-mcp` In-Process `shaders` Tool

Registered in [EngineDXTools.hpp](../../../Studio/MCP/EngineDXTools.hpp) and executed natively in-process in [EngineDXInProcess.hpp](../../../Studio/MCP/EngineDXInProcess.hpp) (zero Python subprocess spawning for shader operations), the `shaders` MCP tool exposes 12 actions:

- **Workspace & FeatureShaderGraph Actions:** `list`, `check`, `cartridges`, `resolve`, `remap`, `canaries`
- **Native OrraShader Waves 1–3 In-Process Actions:**

| MCP `action` | Key Parameters | In-Process Behavior & Returned Payload |
| :--- | :--- | :--- |
| `canonical_list` | `family` / `category`, `query`, `limit` (`1..64`) | Filters all 64 `CanonicalCartridgeDesc` entries across the 5 families by family ID/name or case-insensitive substring on key, display name, or DCC mapping; returns per-family counts and summaries |
| `canonical_inspect` | `cartridge` / `id` / `target` | Inspects one canonical cartridge (`uniqueKey` or numeric ID `0..63`), runs in-process White-Furnace (`96` samples) & Helmholtz reciprocity checks, exports a live Metal 3.1 preview (`mslPreview`), and returns full `CanonicalCartridgeParams` |
| `exchange_import` | `source` or `path`, `format` (`auto`, `blender_cycles`, `maya_ma`, `maya_openpbr`, `materialx`, `usd_preview`, `gltf_pbr`, `metal31`, `ue5_hlsl`) | Runs `OrraShaderExchange` importers with `forbidOslNodes = true`, returning normalized `CanonicalShaderGraph`, `SocketBindingRecord` list (`mappedCount`, `approximatedCount`, `droppedCount`), and OSL/import diagnostics |
| `exchange_export` | `source`/`path` or `cartridge`, `format`, `target_format` (default `metal31`) | Exports an imported graph or canonical cartridge to any supported target format (`primaryText`, `secondaryManifest`, binding provenance counts) |
| `compose` | `preset` (`default` \| `full_five_layer`), `cartridge`, `layers` (JSON overrides) | Packs a 5-layer `ComposedMaterialGpuBlock` (`288 B`) through `OrraMaterialComposer`, evaluates sample BRDF + transmittance chain, and runs multi-angle White-Furnace conservation (`cosThetaV = 0.25, 0.60, 0.95`) |
| `check_source` | `source`/`path`, `format`, `features`, `cartridge`, `layers` | Runs `OrraShaderChecker` static/CPU pre-flight (recursive OSL ban, `HeaderHygieneScanner`, compact CPU White-Furnace / Helmholtz / 64-case corner fuzzing) and returns structured findings |

---

## 7. Verification Suites & Commands

Every Wave 1–4D module is backed by an engine-generic Objective-C++ Metal 3.1 live GPU verification suite under `OrraMetal/tests/` and static config/CLI validators:

### 7.1 Automated Static & CLI Pre-Flight Commands

```bash
# 1. Verify strict Engine JSON config mirrors and Engine/ boundary purity
Tools/orra mirror --include-tests

# 2. Run the OrraShader CLI static/OSL/schema/PSO checks
Tools/orra shader check --strict
Tools/orra shader cartridges --json
Tools/orra shader pso-audit
```

### 7.2 Direct Metal 3.1 Shader Compilation Checks (`-std=metal3.1 -Wall -Werror`)

```bash
for m in \
  OrraMetal/Engine/Shaders/OrraShaderIR.metal \
  OrraMetal/Engine/Shaders/OrraMaterialComposer.metal \
  OrraMetal/Engine/Shaders/OrraCanonicalShaderLibrary.metal \
  OrraMetal/Engine/Shaders/OrraShaderChecker.metal \
  OrraMetal/Engine/Shaders/OrraPixelDebuggerAndPsoGovernance.metal \
  OrraMetal/Engine/Shaders/Frontier/SpectralPolarizedMultiBounceTransport.metal \
  OrraMetal/Engine/Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.metal \
  OrraMetal/Engine/Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.metal \
  OrraMetal/Engine/Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.metal; do
  xcrun -sdk macosx metal -std=metal3.1 -fmetal-math-mode=safe -Wall -Werror \
    -IOrraMetal -IOrraMetal/Engine/Shaders -IOrraMetal/Engine/Shaders/Frontier \
    -c "$m" -o "/tmp/$(basename "$m" .metal).air"
done
```

### 7.3 Live Apple Silicon Metal 3.1 Test Suites (`OrraMetal/tests/`)

| Wave | Verification Suite | Covered Contracts |
| :--- | :--- | :--- |
| **1A–1B** | [OrraShaderIRAndComposerTest.mm](../../../tests/OrraShaderIRAndComposerTest.mm) | Physical type rejection, 3 protocol lowering modes, reverse-mode autodiff `< 1e-4` vs central FD, 5-layer White-Furnace `<= 1.005`, 48 decay modes, CPU↔GPU parity `< 1e-4`, zero steady-state allocations |
| **1C** | [FeatureShaderGraphTest.mm](../../../tests/FeatureShaderGraphTest.mm) | Pre-compile linker, cycle/ODR/slot/config/ABI error codes, `#line` `SourceMap` remapping, 5-rule `HeaderHygieneScanner`, `FeatureMetalRuntimeCompiler` |
| **2A–2B** | [OrraShaderExchangeAndLibraryTest.mm](../../../tests/OrraShaderExchangeAndLibraryTest.mm) | All 9 DCC formats, recursive OSL ban, zero-silent-drops provenance, 4-way cross-DCC parity harness, all 64 canonical cartridges (White-Furnace, Helmholtz, corner fuzz, CPU↔GPU parity) |
| **3A–3B** | [OrraShaderCheckerAndDebuggerTest.mm](../../../tests/OrraShaderCheckerAndDebuggerTest.mm) | All 7 checker gates + deliberate binding-omission canary, Click-Any-Pixel `176 B` capture + neon-magenta overlay, atomic Gates 1–3 hot reload + rollback, dead-variant pruning & zero-hitch fallback PSO |
| **4A** | [SpectralPolarizedMultiBounceTransportTest.mm](../../../tests/SpectralPolarizedMultiBounceTransportTest.mm) | Brewster extinction, metallic circular retardance, Cloude PSD validation, 32×32 LUT + 6-slab Adding-Doubling White-Furnace, Donaldson Stokes redshift, CODATA-2018 Wien peak, CPU↔GPU parity |
| **4B** | [MicroFiberGlintsVolumetricsAndShellReliefTest.mm](../../../tests/MicroFiberGlintsVolumetricsAndShellReliefTest.mm) | Yarn/ply cloth wet clumping, Chermain/Deliot micro-glints + vMF/LEAN AA, correlated volumetrics + 4-band spectral SSS presets, prismatic shell ray-march + silhouette clip, CPU↔GPU parity |
| **4C** | [SimdgroupNeuralBrdfAndRelightable4DgsTest.mm](../../../tests/SimdgroupNeuralBrdfAndRelightable4DgsTest.mm) | Live Metal 3.1 `simdgroup_half8x8` Neural BRDF parity, relightable 4DGS dynamic light/wetness/decay/SSS shading, GPU differentiable LookDev Adam convergence |
| **4D** | [TbdrWaveCompactionSerAndCrossPhysicsOpticsTest.mm](../../../tests/TbdrWaveCompactionSerAndCrossPhysicsOpticsTest.mm) | 8×8 TBDR `4,240 B <= 32 KiB` SRAM budget, pixel bijection & coherence ratio, `MTLVisibleFunctionTable` + inline RT parity vs unsorted oracle, all 4 cross-physics optical effects |

To compile and execute any individual Objective-C++ Metal test standalone (serialized via `Tools/orra lock` or `make -f OrraMetal/Makefile` when running full engine checks):

```bash
xcrun clang++ -x objective-c++ -std=c++20 -O3 -fobjc-arc -Wall -Wextra -Werror \
  -IOrraMetal -IOrraMetal/Engine/Compat -IOrraMetal/Engine/Core \
  OrraMetal/tests/<SuiteName>.mm -o /tmp/<SuiteName> \
  -lz -lcompression -framework Foundation -framework Metal -framework Accelerate
/tmp/<SuiteName>
```
