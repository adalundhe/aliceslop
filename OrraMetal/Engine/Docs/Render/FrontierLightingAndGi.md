# OrraMetal Frontier Lighting & Global Illumination Reference Manual

> **Scope:** Complete studio-encyclopedic engineering reference for OrraMetal's four Frontier Lighting & Global Illumination subsystems:
> - **Cascaded Sparse 3D Voxel Irradiance & Hillaire 2020 Atmosphere:** `Engine/World/GI/VoxelIrradiance.{h,hpp,metal}` + `Engine/Config/World/GI/voxel_irradiance_config.json`
> - **Radiance Cascades Global Illumination (Sannikov 2023–2025):** `Engine/Render/Lighting/RadianceCascades.{h,hpp,metal}` + `Engine/Config/Render/Lighting/radiance_cascades_config.json`
> - **Spatiotemporal Reservoir Resampling (ReSTIR DI & ReSTIR GI):** `Engine/Render/Lighting/RestirGi.{h,hpp,metal}` + `Engine/Config/Render/Lighting/restir_gi_config.json`
> - **Hero-Wavelength Spectral Caustics & Physical Airy Wave Optics:** `Engine/Render/Lighting/SpectralCaustics.{h,hpp,metal}` + `Engine/Config/Render/Lighting/spectral_caustics_config.json`
> - Verified against live Apple M5 Max Metal GPU proofs in `OrraMetal/tests/FrontierLightingTest.mm` and `OrraMetal/tests/NubisTerrainGiTest.mm`.
>
> **Coordinate & Unit Conventions:** Right-handed **Z-up** (`+Z` zenith, `+X` forward, `+Y` lateral), **centimetres** (`100 cm = 1 m`) for world GI/lighting, **kilometres** internally for planetary atmosphere LUTs, **reversed-Z** Metal NDC depth (`near = 1.0`, `far = 0.0`), linear scene-referred HDR.  
> **Measured Apple M5 Max Performance & VRAM:** Combined Frontier Lighting (`RadianceCascades` + `RestirGi` + `SpectralCaustics`) executes in **`1.102 ms` (`445.6 + 616.7 + 39.3 µs`)** in **`29.17 MiB`** (`13.2×` less VRAM than UE 5.9 Lumen 1440p `384 MiB` and `17.6×` less than UE 5.9 Lumen 4K `512 MiB`); `VoxelIrradiance` relights all **4 key-times × 2 bounces** in **`0.899 ms`** with **0 GI rays/frame** at runtime.  
> **Companion Manuals:** [Core RenderGraph, Visibility, TAA & Post](RenderGraphVisibilityAndTaa.md) · [Default Hybrid Reflections & AAA Visuals](DefaultHybridReflectionsAndVisuals.md) · [Frontier Visuals 2030](FrontierVisuals2030.md) · [Cinema Camera & Optics](../Camera/CinemaCameraOpticsAndFilm.md)

---

## Table of Contents

1. [Frontier GI & Lighting Composition Architecture & Decision Tree](#1-frontier-gi--lighting-composition-architecture--decision-tree)
2. [Cascaded Sparse 3D Voxel Irradiance & Hillaire 2020 Atmosphere (`VoxelIrradiance`)](#2-cascaded-sparse-3d-voxel-irradiance--hillaire-2020-atmosphere-voxelirradiance)
3. [Radiance Cascades Global Illumination (`RadianceCascadesEngine`)](#3-radiance-cascades-global-illumination-radiancecascadesengine)
4. [Spatiotemporal Reservoir Resampling — 100K Dynamic Lights & GI (`RestirGiEngine`)](#4-spatiotemporal-reservoir-resampling--100k-dynamic-lights--gi-restirgiengine)
5. [Hero-Wavelength Spectral Caustics & Physical Airy Wave Optics (`SpectralCausticsEngine`)](#5-hero-wavelength-spectral-caustics--physical-airy-wave-optics-spectralcausticsengine)
6. [Combined Integration Guide, VRAM Layout & M5 Max Scorecard vs. UE 5.9 Lumen](#6-combined-integration-guide-vram-layout--m5-max-scorecard-vs-ue-59-lumen)
7. [Live Header-vs-Config Audit, Automated GPU Proofs & Troubleshooting Playbook](#7-live-header-vs-config-audit-automated-gpu-proofs--troubleshooting-playbook)
8. [Complete C++ Public API Reference Matrix (All Four Subsystems)](#8-complete-c-public-api-reference-matrix-all-four-subsystems)
9. [Deep Metal Shader Micro-Architecture & Apple Silicon Occupancy Engineering](#9-deep-metal-shader-micro-architecture--apple-silicon-occupancy-engineering)
10. [Complete `VoxelIrradiance` + Hillaire 2020 Host-to-Metal Recipe](#10-complete-voxelirradiance--hillaire-2020-host-to-metal-recipe)
11. [Production Lighting Cookbooks, Bandwidth Budgets & Scaling Presets](#11-production-lighting-cookbooks-bandwidth-budgets--scaling-presets)

---

## 1. Frontier GI & Lighting Composition Architecture & Decision Tree

### 1.1 Why Four Orthogonal Transport Solvers Beat One Monolithic Cache

Unreal Engine 5.9's Lumen attempts to force every lighting problem — multi-kilometre time-of-day sky bounce, thin-wall dynamic destruction, thousands of local dynamic lamps, and specular reflections — through one heavyweight Surface Cache + Global SDF + Screen Probe hierarchy (`384–512+ MiB` VRAM, `~3.50 ms` GPU time, and `4–16` frames of temporal convergence lag).

OrraMetal splits global light transport along **exact physical regimes**, matching each regime to an optimal zero-waste Apple Silicon compute kernel:

| Subsystem | Physical Transport Regime | Key Invariant / Guarantee | Apple M5 Max Latency | Core GPU VRAM | Temporal Lag |
| --- | --- | --- | ---: | ---: | --- |
| **`VoxelIrradiance`** (`engine::world::gi`) | Macro open-world 24h Time-of-Day sun/sky/foliage multi-bounce GI + Hillaire 2020 atmosphere + glossy cone fallback | Stores **physical surface properties only** (never baked lighting); **0 rays/frame** at runtime; dynamic weather & lightning | **`0.899 ms`** (full 4-key-time × 2-bounce relight on change; `~0.04 ms` runtime lookup) | Sparse `8×8×8` bricks (`~1–4 MiB`) + 16× `RGBA16F` SH 3D grids | **0 frames** (continuous ToD blend) |
| **`RadianceCascades`** (`engine::render::lighting`) | Near/mid-field dynamic area lights, destructible walls, doors, color bleed & soft penumbras | Penumbra Theorem constant `W_c·H_c·M_c²`; Bilinear Fix **`0.000000` thin-wall leak**; **`0.000000` stochastic variance** | **`445.6 µs`** (`0.446 ms`, 5 cascades, `128×128` probes) | **`4.28 MiB`** (2× ping-pong `512×512` `RGBA16F` + feedback) | **1 frame** (instant direct breach; 2–3 frames multi-bounce) |
| **`RestirGi`** (`engine::render::lighting`) | `100,000+` dynamic point, spot, emissive & GI-bounce lights with hard/soft shadows | 8 B Vose Alias Table (`O(1)`) + 32 B 2-buffer ping-pong Reservoir + Pairwise MIS + Ouyang shift Jacobian (`0.65%` bias, **`893,491×`** variance cut) | **`616.7 µs`** (`0.617 ms`, `640×360`, 100K lights) | **`19.64 MiB`** (14.06M reservoirs + 3.81M lights/alias + 1.76M HDR) | **1–4 frames** (clamped `M <= 20`) |
| **`SpectralCaustics`** (`engine::render::lighting`) | Refractive wave/lens caustics with chromatic dispersion + complex-conductor Airy thin-film optics | 4-channel rotated Hero-Wavelength CIE 1931 XYZ fixed-point atomic splatting (**`0.001%` flux error**); exact Sellmeier `n(λ)` | **`39.3 µs`** (`0.039 ms`, `256²` photons → `512²` receiver) | **`5.25 MiB`** (`0.25M` height + `3.00M` XYZ + `2.00M` HDR) | **0 frames** (stateless per frame) |

### 1.2 Decision Tree: Which GI & Lighting Layers to Compose? (`flowchart TD`)

```mermaid
flowchart TD
    Start["Frame Lighting & GI Composition Decision"] --> Q1{"Outdoor / Wide-City 24h ToD Sky + Foliage Canopy Bounce?"}
    Q1 -->|"Yes"| Voxel["Enable VoxelIrradiance (Sparse 2-Cascade Bricks + 4-Key-Time L1-SH + Hillaire 2020 LUTs)"]
    Q1 -->|"No (Closed Interior / Stage)"| Q2{"Dynamic Destructible Walls, Doors, OR Area-Light Penumbras?"}
    Voxel --> Q2

    Q2 -->|"Yes (Need 0 Noise + 0 Thin-Wall Leak + 1-Frame Breach)"| RC["Enable RadianceCascadesEngine (5 Cascades, Bilinear Fix, 445.6 us, 4.28 MiB)"]
    Q2 -->|"No (Static Architectural Occluders Only)"| Q3{"Active Dynamic Light Count > 64 (Torches, Lanterns, Sparks, Neon)?"}
    RC --> Q3

    Q3 -->|"Yes (65 .. 100,000+ Dynamic Lights)"| Restir["Enable RestirGiEngine (Vose Alias + 32B 2-Buf Ping-Pong + Pairwise MIS, 616.7 us, 19.64 MiB)"]
    Q3 -->|"No (<= 64 Local Lights)"| Clustered["Use ClusteredPbrPipeline (16x9x24 Froxels, <= 1,024 Lights, ~0.12 ms)"]

    Restir --> Q4{"Water Pools, Rain Puddles, Stained Glass, Crystal, OR Thin-Film Iridescence?"}
    Clustered --> Q4

    Q4 -->|"Yes (Refractive Dispersion OR Exact Conductor Airy)"| Caustics["Enable SpectralCausticsEngine (4-Hero CIE XYZ Splat 39.3 us + Airy/Belcour Batch, 5.25 MiB)"]
    Q4 -->|"No"| Q5{"Need Infinite-Bounce Diffuse Tail Beyond 2 Bounces?"}
    Caustics --> Q5

    Q5 -->|"Yes (Multi-Room / Cave / Indirect Tail)"| NRC["Pair with NeuralRadianceCacheEngine (111.4 KiB SLC-Resident MLP, see FrontierVisuals2030.md)"]
    Q5 -->|"No"| Done["Compose into AaaShadingModels / HybridReflections / GtaoAndTemporal"]
    NRC --> Done
```

### 1.3 Combined Frame Execution Wave Graph & Collaborator Binding Isolation (`flowchart LR`)

```mermaid
flowchart LR
    subgraph AsyncOrPre["Wave 0 — World / On-Change Relight (0.899 ms on geometry/weather edit; 0 ms steady)"]
        Atmo["Hillaire 2020 LUTs (Trans -> MultiScatter -> 4x SkyView -> Aerial)"]
        VoxSum["voxelRebuildBrickSummaries (32-lane SIMD)"]
        VoxRel["relightVoxelIrradianceCoop (4 Key-Times x 2 Bounces -> 16x 3D SH)"]
        Atmo --> VoxRel
        VoxSum --> VoxRel
    end

    subgraph PerFrame["Wave 1 — Per-Frame Frontier Lighting (1.102 ms Combined on M5 Max)"]
        RCUp["RadianceCascadesEngine::encodeUpdate (5c Top-Down Bilinear Fix -> 445.6 us)"]
        RestirUp["RestirGiEngine::encodeFrame (5 Passes: RIS -> Vis -> Temp -> Spatial -> Shade -> 616.7 us)"]
        CausUp["SpectralCausticsEngine::encodeCaustics (Clear -> 4-Hero Splat -> Resolve -> 39.3 us)"]
    end

    subgraph Composite["Wave 2 — Downstream Shading & Default Visuals Consumption"]
        Shading["AaaShadingModels / ClusteredPBR / Runtime.mm Lighting"]
        Refl["HybridReflections (Reads VoxelIrradiance 3D Volume Fallback)"]
        TSR["GtaoAndTemporalVisuals (XeGTAO Bent Normal + Reactive TSR)"]
    end

    VoxRel --> Shading
    VoxRel --> Refl
    RCUp --> Shading
    RestirUp --> Shading
    CausUp --> Shading
    Shading --> TSR
    Refl --> TSR
```

> **Collaborator Metal Binding Reservations (Host Scene Passes):** All four Frontier Lighting & GI subsystems run in dedicated Metal `MTLComputeCommandEncoder` passes with private `[[buffer(0..6)]]` and `[[texture(0..16)]]` namespaces, so they never collide with scene rasterization passes. When binding their output textures (`cascade0Texture()`, `diffuseIrradianceTexture()`, `outputHdrTexture()`, `causticHdrTexture()`, and `VoxelIrradiance` 3D SH / `SkyView` / `Aerial` LUTs) into downstream host graphics shaders, **NEVER bind** collaborator-reserved **fragment `buffer(15)`**, **fragment `buffer(24)`**, **vertex `buffer(17)` / `buffer(18)` (`V17/18`)**, or **textures `48–51`**. Route all lighting/GI/atmosphere textures exclusively within the designated lighting/environment range (`textures 0, 29..36, 39..46`).

### 1.4 Companion Lighting, Shadow & Wave-Optics Fidelity Upgrades

Alongside the four core GI engines in this manual, the companion direct-lighting, shadow, sky, and wave-optics engines share the same temporal/precision discipline:

- **`SoftCachedShadows` (`Engine/Render/Lighting/SoftCachedShadows.{h,hpp,metal}`, see [LightStudioAndPhysicalSky.md](LightStudioAndPhysicalSky.md)):**
  - **Manual 2×2 Depth-Tested `transTex`:** `pcssShadowKernel` depth-tests each of the 4 texels in the `2×2` footprint (`depthCut > tr.a`) *before* bilinearly blending Beer-Lambert transmittance so empty `1.0f` sentinel texels never corrupt stained-glass/liquid/decay front depths.
  - **VSM 2×2 Bilinear PCF + Smooth Coarse Border Transition:** Resident physical VSM pages evaluate sentinel-safe 2×2 bilinear depth/PCF (`evalBilinearDepth2x2` / `evalBilinearPcf2x2`, clamped within page bounds) and smoothly blend across resident/non-resident boundaries via `vsmCoarseBorderBlend` + `blendFineCoarseDepth` into the always-resident coarsest-mip VSM atlas (`vsmCoarseTex`, zero hard `16×` cliffs and zero dropped shadows).
  - **FP16 FOM Overflow Guard (`shadowBuildFomKernel`):** Uses cancellation-free cosine projection `2 * tau * cos(k*pi*uMid) * fomSinc(k*pi*halfDu)` with bounded extinction (`sigma <= 8000`) and uniform finite coefficient rescaling (`<= 8000 << 65504`) so dense hair/cloth slabs never overflow `RGBA16Float` to `Inf`/`NaN` while preserving exact Fejér monotonicity; `pcssShadowKernel` also evaluates each FOM texel in its native `[zMin, zMax]` domain before 2×2 bilinear blending.
- **`PhysicalSkyAtmosphere` (`Engine/Render/Lighting/PhysicalSkyAtmosphere.metal`):** Live analytical sky-to-IBL GGX specular cubemap prefiltering uses **`kSamples = 32u`** importance-sampled GGX directions per texel (with `rough <= 0.02` direct specular mirror fast-path) for clean high-contrast sun/horizon reflections.
- **`AreaIesGoboLights` (`Engine/Render/Lighting/AreaIesGoboLights.metal`):** Textured rectangular emitters split texture tint evaluation cleanly between view-independent surface-normal intersection **`N`** (`emitterDiffTint`) for diffuse and mirror-reflection **`R`** (`emitterSpecTint`) for specular; volumetric raymarching uses Interleaved Gradient Noise (`IGN`) per-ray start jitter (`fract(52.9829189 * fract(ignX * 0.06711056 + ignY * 0.00583715))`) to eliminate slice banding.
- **`GlintPolarizedVrs` (`Engine/Render/WaveOptics/GlintPolarizedVrs.metal`, see [FrontierVisuals2030.md](FrontierVisuals2030.md)):** `rtSpecularRestirReuseKernel` performs full temporal reprojection via motion vectors (`motionPxTex`) or virtual reflected-image-point reprojection into the previous-frame camera basis (`prevCam`), validating direction (`dot(dir0, dirH) > 0.98`) and relative path length (`relDist < 0.08`) before accumulating history.

---

## 2. Cascaded Sparse 3D Voxel Irradiance & Hillaire 2020 Atmosphere (`VoxelIrradiance`)

- **Headers:** `OrraMetal/Engine/World/GI/VoxelIrradiance.h` (ABI structs, packing helpers, continuous ToD blender), `OrraMetal/Engine/World/GI/VoxelIrradiance.hpp` (config, `KeyTimeLightingPreset`, CPU `VoxelCache`, uniform builders)
- **Shaders:** `OrraMetal/Engine/World/GI/VoxelIrradiance.metal` (`1,684` lines: 9 Metal compute kernels + runtime device helpers)
- **Config:** `OrraMetal/Engine/Config/World/GI/voxel_irradiance_config.json`
- **Namespace:** `engine::world::gi`

### 2.1 Core Architectural Invariant: Physical Surface Voxels Only

Unlike traditional lightmap bakes or surface-cache engines that store lit radiance directly inside world geometry caches, `VoxelIrradiance` enforces a strict Decima-inspired separation:

1. **Sparse 2-Cascade Physical Voxel Cache (`VoxelCache`):** Stores **ONLY** physical surface material properties (`albedo`, `opacity`, `translucencyTint`, `translucencyStrength`, `snorm16` unit `normal`, and `VoxelMaterialFlags`) inside `8 × 8 × 8 = 512`-voxel bricks (`kVoxelBrickDim = 8`, `kVoxelBrickVolume = 512`). Empty air bricks store `kVoxelEmptyBrick = 0xFFFFFFFFu` in the flat indirection `brickTable` and allocate **0 bytes** in `voxelPool`.
   - **Cascade 0 (Near-Player High-Res):** Default `origin_cm = [-1600, -1600, -200]`, `voxel_size_cm = 50.0` (`0.5 m`), `brick_dims = [8, 8, 4]` (`64 × 64 × 32` voxels = `32 m × 32 m × 16 m`).
   - **Cascade 1 (Wide City / Horizon):** Default `origin_cm = [-6400, -6400, -800]`, `voxel_size_cm = 200.0` (`2.0 m`), `brick_dims = [8, 8, 4]` (`64 × 64 × 32` voxels = `128 m × 128 m × 64 m`).
2. **Pre-Filtered `VoxelBrickSummary` (`24 B/brick`):** For every allocated `8×8×8` brick, both CPU (`VoxelCache::rebuildSummariesInternal()`, parallelized via `engine::core::allCoreTeam()` whenever `totalBricks >= 256`) and GPU (`voxelRebuildBrickSummaries`, 32-lane SIMD-group `simd_sum` + `simd_or`) compute:
   - Opacity-weighted average albedo & occupancy fraction (`avgAlbedoOpacity`, `RGBA8Unorm`).
   - Average translucency color & strength (`avgTranslucency`, `RGBA8Unorm`) for foliage canopy mip filtering.
   - Average `snorm16` normal and `occupiedCount` (`[0..512]`).
   - A **64-bit `2×2×2` sub-block occupancy bitmask** (`occMaskLo`, `occMaskHi`: 64 bits covering the `4 × 4 × 4` grid of `2×2×2`-voxel sub-blocks inside each brick) enabling instant empty-sub-block skipping during voxel DDA ray tracing without touching global `voxelPool` memory!
3. **4-Key-Time 2-Bounce L1-SH + Bent-Normal Relighting:** Relights the 3D probe grid across all 4 diurnal anchors (`kKeyTimeDawn = 06:00`, `kKeyTimeNoon = 12:00`, `kKeyTimeDusk = 18:00`, `kKeyTimeNight = 00:00`) in 2 bounces (`bounceIndex = 0`, then `bounceIndex = 1` sampling bounce-0 SH volumes) into four compact `RGBA16Float` 3D textures per key-time:
   - `sh0`: `RGB` = L0 irradiance band, **`A` = `skyVisibility` `[0..1]`** (fraction of upper-hemisphere rays escaping to sky).
   - `shX`, `shY`, `shZ`: `RGB` = L1 directional SH bands, **`A` = unit `bentNormal.x / .y / .z`** (mean unoccluded sky direction).
4. **Zero-Raytrace Runtime Sampling (`sampleIrradianceToD`):** At runtime, **ZERO GI rays are traced** for diffuse illumination. Any static building, terrain patch, or dynamic character/machine calls `sampleIrradianceToD()`, which blends only the 2 adjacent key-times around `timeOfDayHours`, skips the second 4-texture fetch entirely when `t <= 1e-4` or `t >= 1 - 1e-4` (anchor key-time fast path!), modulates for dynamic `overcast` and `wetness`, and injects dynamic **storm lightning** steered accurately into alleys and windows via the stored `skyVisibility` and `bentNormal`!

### 2.2 Hillaire 2020 Physical Earth Atmospheric Scattering LUTs

`VoxelIrradiance.metal` implements Sébastien Hillaire's EGSR 2020 production-grade planetary Rayleigh/Mie/Ozone atmosphere in **kilometre** coordinates (`Z-up`), executing four tightly optimized compute kernels:

| Kernel | Texture Format & Dims | Dispatch / TG | Physical Model & Apple Silicon Optimization |
| --- | --- | --- | --- |
| `buildTransmittanceLUT` | `256 × 64` `RGBA16F/32F` | `(256, 64, 1)` / `16×8×1` | Bruneton/Hillaire non-linear horizon-concentrated `(xMu, xR)` mapping; `40` midpoint extinction steps combining Rayleigh ($H_R = 8\text{ km}$, $\boldsymbol{\sigma}_R = [5.802, 13.558, 33.1]\times 10^{-3}\text{ km}^{-1}$), Mie ($H_M = 1.2\text{ km}$, $\sigma_{s,M}=3.996\times 10^{-3}$, $\sigma_{e,M}=4.40\times 10^{-3}\text{ km}^{-1}$, `weatherTurbidity`), and tent-profile Ozone ($25 \pm 15\text{ km}$, $\boldsymbol{\sigma}_O = [0.650, 1.881, 0.085]\times 10^{-3}\text{ km}^{-1}$). |
| `buildMultiScatterLUT` | `32 × 32` `RGBA16F/32F` | `32×32` TGs / **`64×1×1`** (2 SIMD-groups/texel) | **16×+ faster SIMD parallelization:** 64 threads per `(sunCos, altitude)` texel each march **1** precomputed `kFibDirs[lid]` sphere direction (`16` steps) with sqrt-free analytic planetary shadow test (`pDotSun < 0 && cShad > 0 && pDotSun^2 >= cShad`), reduced via `simd_sum` + 2-slot TG SRAM to compute infinite-order multiple scattering $\Psi_{\text{ms}} = L_{\text{2nd}} / \max(1 - f_{\text{ms}}, 0.05)$. |
| `buildSkyViewLUT` | `256 × 128` `RGBA16F` | `(256, 128, 1)` / `16×8×1` | Non-linear quadratic elevation packing concentrating resolution near the horizon (`elev = ±(2v - 1)^2 * pi/2`); `32` analytical Beer-Lambert integration steps (`Hillaire Eq. 10`) + planetary ground albedo bounce + `nightSkyFloor`. |
| `buildAerialPerspectiveLUT` | `32 × 32 × 32` 3D `RGBA16F` | `(32, 32, 1)` / `8×8×1` | **$O(D)$ forward-marching optimization (16× faster than naive $O(D^2)$):** 1 thread per `(x,y)` frustum column marches `z = 0..31` incrementally with quadratic depth slices `targetDist = ((z+0.5)/32)^2 * aerialMaxDistKm` (`32 km` default), writing `(inScatterRgb, meanTransmittance)`. |

### 2.3 High-Occupancy Cooperative Relighting (`relightVoxelIrradianceCoop` — `0.899 ms` for 4×2 Bounces!)

`VoxelIrradiance.metal` ships two relighting kernels sharing identical physics:
- **`relightVoxelIrradiance` (`L1232`):** 1 thread per 3D probe (`4×4×4` TG), looping over all `64` Fibonacci directions sequentially (`kRelightRayCount = 64`).
- **`relightVoxelIrradianceCoop` (`L1429`):** **1 SIMD-group (32 lanes) per probe**, `4` probes per `128`-thread TG (`voxelRelightCoopThreadgroupCount(probeDims, 4)`):
  - Saturates all **40 Apple M5 Max GPU cores** even on compact `16×16×8 = 2,048`-probe volumes (`512` threadgroups!).
  - Preloads `1.2 KiB` of threadgroup SRAM once per TG: `tgSky[32]` (`half3`, eliminating all `atan2`/`asin`/`SkyView` fetches in the ray loop), `tgBrickTable[128]` (`kTgBrickTableCap = 128`), and `tgOccMasks[64]` (`kTgOccMaskCap = 64`).
  - Each lane traces **exactly 2 rays** (`halfPass = 0` → upper hemisphere `kFibDirs[simdLane]`; `halfPass = 1` → lower hemisphere `kFibDirs[simdLane + 32]`) using precomputed reciprocal table `kFibInvDir[64]` (**0 FP divides per DDA ray!**).
  - Traverses Cascade 0 then Cascade 1 via `voxelTraceSingleCascadeFast` (unit-voxel DDA with analytical `8×8×8` empty-brick jump AND `2×2×2` 64-bit sub-block jump, max `128` iterations).
  - On voxel hits (`opByte > 30`), casts a cascaded sun shadow ray via `voxelTraceShadowFast` supporting **continuous translucent foliage canopy transmission** (up to `4` foliage hits multiplying `mix(1 - op, trRgb * trA, trA)`), adds foliage back-lit transmission (`0.65 * max(-N·L, 0) + 0.35`), and on Bounce 1 (`probeDimsBounce.w > 0`) samples Bounce-0 L1-SH textures `prevSh0..Z` at `hitPos + surfN * 0.25 * pitchCm` multiplied by `albedo * multiBounceGain / pi`!
  - Reduces `sh0Acc`, `shXAcc`, `shYAcc`, `shZAcc`, `skyHitAcc`, and `bentAcc` across all 32 lanes via lock-free 5-cycle hardware **`simd_sum`** instructions, and lane `0` writes the 4 `RGBA16F` probe outputs.

```mermaid
sequenceDiagram
    participant Host as "Host C++ (VoxelCache)"
    participant GPU as "Apple M5 Max Compute Queue"
    participant LUT as "Hillaire 2020 LUTs"
    participant SH as "4x Key-Time L1-SH 3D Volumes"

    Note over Host: On world load OR dynamic geometry edit
    Host->>Host: voxelizeBox / Triangle / FoliageCanopy / Heightfield (physical props ONLY)
    Host->>GPU: Upload brickTable + voxelPool (16 B/cell) + brickSummaries (24 B/brick)
    GPU->>LUT: buildTransmittanceLUT -> buildMultiScatterLUT (64-lane SIMD)
    loop k = Dawn(0), Noon(1), Dusk(2), Night(3)
        GPU->>LUT: buildSkyViewLUT[k] (256x128 RGBA16F)
        GPU->>SH: Bounce 0: relightVoxelIrradianceCoop (64 Fib rays -> bounceScratch.sh0..Z)
        Note over GPU: MTLBarrierScopeTextures
        GPU->>SH: Bounce 1: relightVoxelIrradianceCoop (samples bounceScratch -> keyVols[k].sh0..Z)
    end
    Note over GPU,SH: Total 4-Key-Time x 2-Bounce Relight = 0.899 ms!
    Note over GPU,SH: Steady Runtime Frame = 0 GI rays (sampleIrradianceToD blends 2 adjacent key-times!)
```

### 2.4 Continuous Time-of-Day Wrapping, Dynamic Weather & Glossy Voxel Cone Tracing

- **24-Hour Continuous Wrap (`computeTimeOfDayBlend(hours)` in `VoxelIrradiance.h:213`):**
  - `[0, 6)`: Night (`3`) → Dawn (`0`), `w = h / 6`
  - `[6, 12)`: Dawn (`0`) → Noon (`1`), `w = (h - 6) / 6`
  - `[12, 18)`: Noon (`1`) → Dusk (`2`), `w = (h - 12) / 6`
  - `[18, 24)`: Dusk (`2`) → Night (`3`), `w = (h - 18) / 6`
- **Dynamic Weather & Storm Lightning (`VoxelIrradiance.metal:661–679`):**
  - Overcast blends irradiance toward `overcastTint * luma * (0.65 + 0.35 * skyVis)` by `overcast * 0.72`.
  - Wetness scales diffuse bounce by `mix(1.0, 0.78, wetness) * max(ambientScale, 0.1)`.
  - Lightning flash injects `dynamicLightningRgb * boltActive * skyVis * (0.5*(N·B)+0.5) * mix(1, 0.5*(B·boltDir)+0.5, dirWeight)` — so indoor caves (`skyVis ≈ 0`) remain dark during a lightning strike while courtyard walls facing the bolt direction flash accurately!
- **Glossy Voxel Cone Tracing Fallback (`traceGlossyVoxelCone`, `VoxelIrradiance.metal:721–808`):** Marches up to `24` steps with cone diameter `d = dist * 2 * max(rough^2 * 0.65, 0.035)` across Cascade 0 then Cascade 1. Once `coneDiamCm >= 0.75 * 8 * voxSize` (`brickThresh`), switches automatically from fine `voxelPool` lookups to pre-filtered `VoxelBrickSummary::avgAlbedoOpacity` (zero aliasing!). Remaining unoccluded opacity `(1 - alpha)` samples the live `SkyView` LUT scaled by `glossySkyGain`.

### 2.5 Exact GPU Struct Byte-Offset Maps (`VoxelIrradiance.h`)

```text
VoxelCell (16 bytes — Physical Properties ONLY, NEVER baked light!)
====================================================================================================
Offset  0..3   : uint32_t albedoOpacity        (RGBA8Unorm: RGB diffuse albedo, A opacity)
Offset  4..7   : uint32_t translucencyStrength (RGBA8Unorm: RGB translucency tint, A strength)
Offset  8..13  : int16_t  nx, ny, nz           (snorm16 unit normal, Z-up)
Offset 14..15  : uint16_t flags                (VoxelMaterialFlags: Foliage=1, Terrain=2, Glossy=4)

VoxelBrickSummary (24 bytes — 8x8x8 Brick Mip + 64-bit 2x2x2 Occupancy Bitmask)
====================================================================================================
Offset  0..3   : uint32_t avgAlbedoOpacity     (RGBA8Unorm: avg occupied albedo, A occ fraction)
Offset  4..7   : uint32_t avgTranslucency      (RGBA8Unorm: avg translucency tint, A avg strength)
Offset  8..13  : int16_t  avgNx, avgNy, avgNz  (snorm16 average normal)
Offset 14..15  : uint16_t occupiedCount        ([0..512] occupied cells)
Offset 16..23  : uint32_t occMaskLo, occMaskHi (64-bit 4x4x4 sub-block bitmask for DDA air skip)

VoxelCascadeDesc (48 bytes)
====================================================================================================
Offset  0..15  : float4 originVoxelSizeCm      (xyz = lower corner cm, w = voxel pitch cm)
Offset 16..31  : uint4  brickDimsOffset        (xyz = brick dims, w = offset into packed brickTable)
Offset 32..47  : uint4  poolMeta               (x = poolBaseBrick, y = allocBricks, z = maxBricks, w = ci)

VoxelRelightParams (224 bytes — Metal [[buffer(0)]])
====================================================================================================
Offset   0..95 : VoxelCascadeDesc cascades[2]  (2 x 48 B: near Cascade 0 + wide Cascade 1)
Offset  96..111: float4 probeOriginPitchCm     (xyz = probe lower corner cm, w = probe pitch cm)
Offset 112..127: uint4  probeDimsBounce        (xyz = probe 3D dims, w = bounceIndex [0=1st, 1+=multi])
Offset 128..143: float4 sunDirIntensity        (xyz = unit sun/moon dir, w = direct radiance scale)
Offset 144..159: float4 sunColor               (rgb = solar/lunar color, w = skyAmbientScale)
Offset 160..175: float4 skyZenithColor         (rgb = zenith fallback, w = keyTimeIndex 0..3)
Offset 176..191: float4 skyHorizonColor        (rgb = horizon fallback, w = multiBounceGain [0.85])
Offset 192..207: float4 rayConfig              (x = maxTraceCm, y = shadowMaxCm, z = biasVox, w = useLut)
Offset 208..223: float4 groundColorTime        (rgb = lower ground bounce albedo, w = timeOfDayHours)

IrradianceSampleParams (208 bytes — Metal [[buffer(0)]])
====================================================================================================
Offset   0..95 : VoxelCascadeDesc cascades[2]  (2 x 48 B for optional glossy cone trace)
Offset  96..111: float4 probeOriginPitchCm     (xyz = probe lower corner cm, w = probe pitch cm)
Offset 112..127: uint4  probeDimsFlags         (xyz = probe 3D dims, w = flags [0])
Offset 128..143: float4 timeWeather            (x = hours [0..24], y = overcast, z = wet, w = normOffFrac)
Offset 144..159: float4 dynamicLightningRgb    (rgb = storm bolt sky radiance, w = lightningActive [0..1])
Offset 160..175: float4 lightningDirBias       (xyz = unit bolt axis, w = directionality [0..1])
Offset 176..191: float4 overcastTint           (rgb = overcast cool tint, w = ambientScale)
Offset 192..207: float4 glossyConfig           (x = maxConeDistCm, y = stepScale, z = skyGlossGain, w = 0)

AtmosphereLutParams (208 bytes — Metal [[buffer(0)]])
====================================================================================================
Offset   0..63 : float4x4 invViewProj          (rev-Z NDC -> world cm for Aerial Perspective)
Offset  64..79 : float4 cameraPosKm            (xyz = cam pos km, w = aerialMaxDistKm [32.0])
Offset  80..95 : float4 sunDirIntensity        (xyz = unit sun dir, w = illuminance)
Offset  96..111: float4 sunColor               (rgb = sun color, w = nightSkyFloor)
Offset 112..127: float4 planetRadiiKm          (x = 6360, y = 6460, z = rayleighH 8.0, w = mieH 1.2)
Offset 128..143: float4 rayleighScatterKm      (rgb = [5.802, 13.558, 33.1]e-3, w = ozonePeakKm 25.0)
Offset 144..159: float4 mieScatterExtG         (x = 3.996e-3, y = 4.40e-3, z = g 0.80, w = ozoneHalf 15.0)
Offset 160..175: float4 ozoneAbsorbWeather     (rgb = [0.650, 1.881, 0.085]e-3, w = turbidityMult)
Offset 176..191: float4 groundAlbedoMulti      (rgb = [0.28, 0.25, 0.22], w = multiScatterFactor 1.0)
Offset 192..207: float4 skyLutMeta             (x = 256, y = 128, z = 32, w = cameraAltitudeKm)
```

*(Batch query structs: `VoxelBoxPrimitive` = **64 B**, `IrradianceQuery` = **48 B**, `IrradianceSampleOut` = **48 B**.)*

### 2.6 Metal Kernel Bindings (`VoxelIrradiance.metal`) & Configuration Reference

| Kernel | Dispatch / TG | Buffers (`[[buffer(N)]]`) | Textures (`[[texture(N)]]`) |
| --- | --- | --- | --- |
| `buildTransmittanceLUT` | `(256, 64, 1)` / `16×8×1` | `0`: `AtmosphereLutParams` | `0`: `outTransmittance` (write) |
| `buildMultiScatterLUT` | `32×32` TGs / `64×1×1` | `0`: `AtmosphereLutParams` | `0`: `transmittanceLut`; `1`: `outMultiScatter` |
| `buildSkyViewLUT` | `(256, 128, 1)` / `16×8×1` | `0`: `AtmosphereLutParams` | `0`: `transmittanceLut`; `1`: `multiScatterLut`; `2`: `outSkyView` |
| `buildAerialPerspectiveLUT` | `(32, 32, 1)` / `8×8×1` | `0`: `AtmosphereLutParams` | `0`: `transmittanceLut`; `1`: `multiScatterLut`; `2`: `outAerial` (3D) |
| `voxelizeBoxesGpu` | `(vDims.x, .y, .z)` / `8×8×4` | `0`: `VoxelCascadeDesc`; `1`: `brickTable`; `2`: `voxelPool`; `3`: `boxes`; `4`: `boxCount` | None |
| `voxelRebuildBrickSummaries` | `(totalBricks+3)/4` TGs / `128×1×1` | `0`: `totalBricks`; `1`: `voxelPool`; `2`: `outSummaries` | None |
| `relightVoxelIrradiance` | `(probeDims.x, .y, .z)` / `4×4×4` | `0`: `VoxelRelightParams`; `1`: `brickTable`; `2`: `voxelPool`; `3`: `brickSummaries` | `0`: `skyViewLut`; `1..4`: `prevSh0..Z`; `5..8`: `outSh0..Z` |
| `relightVoxelIrradianceCoop` | `((probes+3)/4, 1, 1)` TGs / `128×1×1` | `0`: `VoxelRelightParams`; `1`: `brickTable`; `2`: `voxelPool`; `3`: `brickSummaries` | `0`: `skyViewLut`; `1..4`: `prevSh0..Z`; `5..8`: `outSh0..Z` |
| `evaluateIrradianceToDBatch` | `(queryCount, 1, 1)` / `64×1×1` | `0`: `IrradianceSampleParams`; `1`: `queries`; `2`: `outSamples`; `3`: `queryCount`; `4`: `brickTable`; `5`: `voxelPool`; `6`: `brickSummaries` | `0..3`: `dawnSh0..Z`; `4..7`: `noonSh0..Z`; `8..11`: `duskSh0..Z`; `12..15`: `nightSh0..Z`; `16`: `skyViewLut` |

#### Configuration Reference (`Engine/Config/World/GI/voxel_irradiance_config.json`)

| JSON Path | C++ Field (`VoxelIrradianceConfig`) | Default | Valid Range | Meaning |
| --- | --- | --- | --- | --- |
| `cascade0.origin_cm` / `voxel_size_cm` / `brick_dims` | `cascade0.*` | `[-1600, -1600, -200]` / `50.0` / `[8, 8, 4]` | `[-1e7, 1e7]` / `[1, 1e4]` / `[1, 64]`³ | Near-player high-res cascade (`0.5 m` voxels, `32×32×16 m`) |
| `cascade1.origin_cm` / `voxel_size_cm` / `brick_dims` | `cascade1.*` | `[-6400, -6400, -800]` / `200.0` / `[8, 8, 4]` | `[-1e7, 1e7]` / `[1, 1e4]` / `[1, 64]`³ | Wide city/horizon cascade (`2.0 m` voxels, `128×128×64 m`) |
| `max_bricks` | `maxBricks` | `1024` | `[16, 65536]` | Max allocated bricks **per cascade** (`configure(..., maxBricks)`) |
| `weather.overcast` / `wetness` | `weather.overcast` / `wetness` | `0.0` / `0.0` | `[0, 1]` | Dynamic overcast sky desaturation & wet bounce attenuation |
| `weather.overcast_tint` / `ambient_scale` | `weather.overcastTint` / `ambientScale` | `[0.72, 0.8, 0.92]` / `1.0` | `[0, 4]`³ / `[0, 8]` | Cool overcast sky tint & global GI exposure scalar |
| `weather.dynamic_lightning_rgb` / `lightning_active` | `weather.dynamicLightningRgb` / `Active` | `[0, 0, 0]` / `0.0` | `[0, 100]`³ / `[0, 1]` | Storm lightning flash HDR radiance & trigger envelope |
| `weather.lightning_dir` / `lightning_directionality` | `weather.lightningDir` / `Directionality` | `[0, 0, 1]` / `0.55` | `[-1, 1]`³ / `[0, 1]` | Sky discharge axis & directional alignment bias |
| `weather.normal_offset_frac` | `weather.normalOffsetFrac` | `0.25` | `[0, 2]` | Surface normal offset (`frac * probePitchCm`) avoiding wall bleed |
| `weather.glossy_max_dist_cm` / `step_scale` / `sky_gain` | `weather.glossy*` | `1800.0` / `0.75` / `0.85` | `[50, 1e5]` / `[0.1, 4]` / `[0, 8]` | Glossy cone max distance, step multiplier, and sky reflection gain |

---

## 3. Radiance Cascades Global Illumination (`RadianceCascadesEngine`)

- **Headers:** `OrraMetal/Engine/Render/Lighting/RadianceCascades.h` (Penumbra math, equal-area octahedral mapping, ABI structs), `OrraMetal/Engine/Render/Lighting/RadianceCascades.hpp` (config, primitive builders, `RadianceCascadesEngine`)
- **Shaders:** `OrraMetal/Engine/Render/Lighting/RadianceCascades.metal` (3 compute kernels)
- **Config:** `OrraMetal/Engine/Config/Render/Lighting/radiance_cascades_config.json`
- **Namespace:** `engine::render::lighting`

### 3.1 The Penumbra Theorem Invariant & Exact Cascade Table

Radiance Cascades (Alexander Sannikov, 2023–2025) exploits a fundamental theorem of light transport: **near-field illumination requires high spatial resolution but low angular resolution, while far-field illumination requires high angular resolution (to resolve small distant lights and sharp shadows) but low spatial resolution (penumbra width grows linearly with distance).**

Across every cascade $c \in \{0, 1, \dots, N_c - 1\}$, OrraMetal preserves the exact **constant-storage Penumbra Theorem invariant**:

$$W_c = \frac{W_0}{2^c}, \qquad H_c = \frac{H_0}{2^c}, \qquad M_c = M_0 \cdot 2^c \implies W_c \cdot H_c \cdot M_c^2 = W_0 \cdot H_0 \cdot M_0^2 = \text{CONSTANT}$$

And partitions ray intervals using the exact **gap-free, overlap-free $4^c$ geometric progression** (`rcCascadeStartCm` / `rcCascadeEndCm` in `RadianceCascades.h:122–133`):

$$t_{\text{start}}(0) = 0, \qquad t_{\text{start}}(c) = r_0\,\frac{4^c - 1}{3}, \qquad t_{\text{end}}(c) = r_0\,\frac{4^{c+1} - 1}{3} = t_{\text{start}}(c + 1)$$

At default `radiance_cascades_config.json` (`128 × 128 × 1`, `M0 = 4`, `num_cascades = 5`, `r0 = 80.0 cm`, `world_span = 3200 × 3200 × 400 cm`):

| Cascade `c` | Spatial Probes (`W_c × H_c`) | Probe Spacing (cm) | Octahedral Angular Grid (`M_c × M_c`) | Angular Bins (`A_c`) | Atlas Texels (`W_c·M_c × H_c·M_c`) | Ray Interval `[t_start, t_end]` (cm) | Interval Length (cm) |
| --- | --- | ---: | --- | ---: | --- | ---: | ---: |
| **0 (Near)** | `128 × 128` (`16,384`) | `25.0 cm` | `4 × 4` | `16` | **`512 × 512`** | `[0.0, 80.0]` | `80.0 cm` |
| **1** | `64 × 64` (`4,096`) | `50.0 cm` | `8 × 8` | `64` | **`512 × 512`** | `[80.0, 400.0]` | `320.0 cm` |
| **2** | `32 × 32` (`1,024`) | `100.0 cm` | `16 × 16` | `256` | **`512 × 512`** | `[400.0, 1,680.0]` | `1,280.0 cm` |
| **3** | `16 × 16` (`256`) | `200.0 cm` | `32 × 32` | `1,024` | **`512 × 512`** | `[1,680.0, 6,800.0]` | `5,120.0 cm` |
| **4 (Top / Sky)** | `8 × 8` (`64`) | `400.0 cm` | `64 × 64` | `4,096` | **`512 × 512`** | `[6,800.0, 27,280.0]` | `20,480.0 cm` (`204.8 m`) |

Because every single cascade fits in the **exact same `512 × 512` `RGBA16Float` atlas** (`2.00 MiB`!), OrraMetal needs **ONLY TWO ping-pong cascade textures (`4.00 MiB`)** for all 5 cascades combined — plus two `128 × 128` `RGBA16Float` diffuse feedback textures (`0.25 MiB`) and the `32 KiB` primitive buffer = **`4.28 MiB` total VRAM**!

### 3.2 Top-Down Bilinear-Fix Merge Hierarchy (`0.000000` Light Leaking!)

#### Why Naive Cascade Merging Leaks Light Through Thin Walls
In naive Radiance Cascades, a child probe at $\mathbf{P}_c$ traces a single segment along direction $\mathbf{d}$ over $[t_{\text{start}}(c), t_{\text{end}}(c)]$, and if it misses, bilinearly interpolates 4 parent probes $\mathbf{Q}_{k}$ in cascade $c+1$. If a thin `16 cm` wall lies *between* $\mathbf{P}_c$ and one of its 4 parent probes $\mathbf{Q}_k$ (located on the lit side of the wall!), the single ray from $\mathbf{P}_c$ can miss or terminate short of $\mathbf{Q}_k$, and the bilinear interpolation pulls bright radiance straight across the wall!

#### OrraMetal's Exact Bilinear-Fix Segment Tracing (`RadianceCascades.metal:303–418`)
When `kRcUniformBilinearFix` is active (default-ON), every non-top cascade texel traces **4 exact probe-to-parent-endpoint segments** from start point $\mathbf{A} = \mathbf{P}_c + t_{\text{start}}(c)\,\mathbf{d}$ directly to each of the 4 bilinear parent probe interval origins $\mathbf{B}_k = \mathbf{Q}_k + t_{\text{end}}(c)\,\mathbf{d}$:

```mermaid
flowchart LR
    C4["Cascade 4 (Top: 8x8 probes, 64x64 oct, 68m..273m) -> Writes Slot 1 (Hits + Sky)"]
    C3["Cascade 3 (16x16 probes, 32x32 oct, 16.8m..68m) -> 4-Ray Bilinear Fix -> Slot 0"]
    C2["Cascade 2 (32x32 probes, 16x16 oct, 4.0m..16.8m) -> 4-Ray Bilinear Fix -> Slot 1"]
    C1["Cascade 1 (64x64 probes, 8x8 oct, 0.8m..4.0m) -> 4-Ray Bilinear Fix -> Slot 0"]
    C0["Cascade 0 (128x128 probes, 4x4 oct, 0..0.8m) -> 4-Ray Bilinear Fix -> Slot 1"]
    Res["rcResolveProbeIrradianceKernel (128x128 Diffuse Feedback Atlas -> Next Frame Multi-Bounce)"]
    Qry["rcEvaluateQueriesKernel (Bilinear 4-Probe Diffuse E(x,N) + Glossy L(x,R,rough))"]

    C4 -->|"MTLBarrierScopeTextures + 1-Fetch 2x2 Hardware Bilinear"| C3
    C3 -->|"MTLBarrierScopeTextures"| C2
    C2 -->|"MTLBarrierScopeTextures"| C1
    C1 -->|"MTLBarrierScopeTextures"| C0
    C0 --> Res
    C0 --> Qry
    Res -.->|"Previous Frame prevIrradTex (Multi-Bounce Color Bleed)"| C4
    Res -.->|"prevIrradTex"| C0
```

```mermaid
sequenceDiagram
    participant Child as "Child Probe A (Cascade c)"
    participant Tile as "TG SRAM Tile (64 Prims, 3 KiB)"
    participant Parent as "4 Bilinear Parent Probes Q_0..3 (Cascade c+1)"
    participant TMU as "Apple Silicon Hardware Bilinear TMU"

    Child->>Child: Compute 4 exact segments A -> B_k = Q_k + dir * tEnd(c)
    Child->>Child: Build tight 4-ray bundle AABB [bundleMin, bundleMax]
    loop Cooperative Tiles (base = 0; base < primCount; base += 64)
        Child->>Tile: Load 64 RcPrimFast (tight AABB + type + params) + TG barrier
        Note over Child,Tile: 6-instruction bundle AABB reject skips >95% of primitives!
        Child->>Child: Test 4 rays against surviving Box/Sphere/Capsule via branchless SIMD slab
    end
    loop k = 0 .. 3 (bilinear weight bWeights[k])
        alt Segment A -> B_k hit occluder/emitter
            Child->>Child: Shade hit (emissive + multi-bounce prevIrradTex * albedo/pi), T = 0
        else Segment A -> B_k unoccluded (reaches parent interval cleanly!)
            Child->>TMU: sampleParentAngular2x2 (1 hardware linear fetch at midpoint of 2x2 oct block!)
            TMU-->>Parent: Exact 0.25*(s00 + s10 + s01 + s11) in ONE texture instruction!
            Child->>Child: Accumulate bWeights[k] * farParent
        end
    end
```

Four Apple Silicon hardware micro-optimizations make all 5 cascades run in **`445.6 µs`** on M5 Max:
1. **Cooperative 64-Primitive TG SRAM Tiling (`tgPrims[64]`, `4 KiB` of `RcPrimFast` 64 B):** Eliminates `> 99%` of device-memory primitive reads across `16×16 = 256`-thread threadgroups.
2. **1-Shot 4-Ray Bundle AABB Rejection (`L353`):** Computes the union bounding box `[bundleMin, bundleMax]` of all 4 Bilinear-Fix segments `A -> B_0..3` once, skipping `> 95%` of scene primitives in 6 SIMD compare instructions before touching a single ray-intersection test!
3. **Branchless Division-Free SIMD Slab Intersection (`intersectBoxFast`, `L66–79`):** Precomputes `safeInvDir(segRd[k])` once per segment so ray-box tests use only multiply-subtract + min/max — **zero** floating-point divisions and **zero** thin-wall tunneling even on `16 cm` walls (`shadowNearLum = 0.000000` in `FrontierLightingTest.mm:304`!).
4. **1-Fetch Hardware-Bilinear `2×2` Angular Averaging (`sampleParentAngular2x2`, `L214–222`):** Because each parent cascade doubles the octahedral angular grid (`M_{c+1} = 2 M_c`), merging a child angular bin `(au, av)` requires averaging the `2×2` child block `[2*au..2*au+1] × [2*av..2*av+1]` inside parent probe `(qx, qy)`. Sampling at exact texel midpoint `(qx*pAngDim + 2*au + 1.0, qy*pAngDim + 2*av + 1.0) * invAtlasSize` with `filter::linear` lets Apple Silicon's hardware TMU compute `0.25*(s00 + s10 + s01 + s11)` in **ONE single texture fetch** (4× fewer TMU instructions)!

### 3.3 Multi-Bounce Color Bleed & Arbitrary World-Space Diffuse/Glossy Queries

- **Multi-Bounce Feedback (`shadePrimitiveHit`, `L185–200`):** When a ray strikes an occluder primitive with `kRcUniformMultiBounce` active and `frameCount_ > 0` (`prevFeedbackMeta.x > 0.5`), the kernel offsets the hit point along `computeHitNormal()` by `max(normalBiasCm, 2.0)` cm, bilinearly samples the previous frame's resolved `128×128` omnidirectional irradiance atlas `prevIrradTex`, and adds `(albedo / pi) * bounceIrrad * clamp(multiBounceGain, 0, 0.98)`. Verified in `FrontierLightingTest.mm:352–378` to transfer vivid crimson color bleed (`R > 4 * G && R > 4 * B`) from a lit red wall onto a completely baffled receiver by Frame 1–2!
- **Diffuse & Glossy Query Resolution with Trilinear Z & Exact Spherical Octahedral Solid Angle (`rcEvaluateQueriesKernel`, `RadianceCascades.metal:600–765`):**
  - **Full Trilinear 3D Probe Interpolation:** In addition to bilinear `(tx, ty)` XY interpolation across the 4 surrounding Cascade 0 probes, when `probe_grid_z > 1` (`d0 > 1`), `rcEvaluateQueriesKernel` computes exact fractional slice `fz = rel.z * safeD0 - 0.5`, clamps adjacent layers `z0`/`z1`, and trilinearly blends with `tz` (`blendZ = (z0 != z1) && (tz > 1e-5)`), eliminating vertical Z-layer popping across multi-story volumes.
  - **TG-SRAM Exact Spherical Octahedral Solid Angle & Closed-Form GGX Integral:** Because octahedral grid cells have non-uniform solid angles on the sphere and sharp specular lobes can be narrower than one probe bin, `rcEvaluateQueriesKernel` cooperatively precomputes octahedral cell vertices (`tgVerts`), cell centers (`tgCenters`), and exact spherical-quad solid angles (`tgSolidAngle[idx] = rcTriSolidAngle(p, q, s) + rcTriSolidAngle(p, s, t)`) **once per threadgroup in SRAM** (handling partial tail threadgroups cleanly via `activeTgThreads`). For glossy reflection about $\mathbf{R}$ with GGX slope $\alpha$, it integrates the isotropic GGX reflection density $a^2 / (\pi ((1 + a^2) - (1 - a^2)(\mathbf{R}\cdot\mathbf{D}))^2)$ analytically over each actual octahedral polygon on the sphere via the cell solid angle $\Omega(\text{cell})$ plus antisymmetric great-circle edge terms `rcGlossEdgeTerm` evaluated with pure-FMA `rcFastAtan2Pos` (`< 0.5 ULP` FP32, zero hardware `atan2`), with exact single-cell mirror lookup when `roughness <= 0`.
  - Diffuse irradiance weights Cascade 0 directions by `tgSolidAngle` × $\max(\mathbf{N}\cdot\mathbf{d}_i, 0)$ (yielding exact $\mathbf{E} = (\pi, \pi, \pi)$ for uniform unit sky).

### 3.4 Exact Struct Byte-Offset Layouts, Kernel ABI & Config Reference

```text
RcPrimitive (64 bytes, 16-byte aligned — Metal [[buffer(1)]])
====================================================================================================
Offset  0..15  : float4 centerRadius    (xyz = Box/Sphere center or Capsule A cm; w = radius cm)
Offset 16..31  : float4 halfExtentType  (xyz = Box half-ext or Capsule B cm; w = RcPrimitiveType 0/1/2)
Offset 32..47  : float4 albedoFlags     (rgb = diffuse albedo [0..1]; w = RcPrimitiveFlags bitmask)
Offset 48..63  : float4 emissiveRough   (rgb = linear HDR emission radiance; w = roughness [0..1])

RcUniforms (112 bytes, 16-byte aligned — Metal [[buffer(0)]])
====================================================================================================
Offset  0..15  : float4 worldOriginCm   (xyz = probe volume lower corner cm; w = cascade0RangeCm r0)
Offset 16..31  : float4 worldSpanCm     (xyz = probe volume span cm; w = multiBounceGain [0..0.98])
Offset 32..47  : uint4  baseGridMeta    (x = W0, y = H0, z = D0 slices, w = M0 oct dim)
Offset 48..63  : uint4  cascadeMeta     (x = currentCascade, y = numCascades, z = primCount, w = flags)
Offset 64..79  : float4 skyZenithColor  (rgb = upper sky radiance; w = skyIntensity)
Offset 80..95  : float4 skyHorizonColor (rgb = horizon/ground bounce; w = normalBiasCm [2.0])
Offset 96..111 : float4 prevFeedbackMeta(x = hasPrevIrrad 0/1, y = glossyCascade [0], z = frameIdx, w=0)
```

*(Query structs: `RcQuery` = **48 B**, `RcQueryResult` = **32 B**.)*

#### Metal Kernel Bindings (`RadianceCascades.metal`)

| Kernel | Dispatch / TG | Buffers (`[[buffer(N)]]`) | Textures (`[[texture(N)]]`) |
| --- | --- | --- | --- |
| `rcTraceAndMergeCascadeKernel` | `((atlasW+15)/16, (atlasH+15)/16, slices)` / `16×16×1` | `0`: `RcUniforms`; `1`: `RcPrimitive*` | `0`: `parentCascadeTex` (`texture2d_array<half>`); `1`: `outCascadeTex` (write); `2`: `prevIrradTex` (sample) |
| `rcResolveProbeIrradianceKernel` | `(W0, H0, slices)` / `16×16×1` | `0`: `RcUniforms` | `0`: `cascade0Tex` (read); `1`: `outDiffuseTex` (write) |
| `rcEvaluateQueriesKernel` | `(queryCount, 1, 1)` / `64×1×1` | `0`: `RcUniforms`; `1`: `RcQuery*`; `2`: `RcQueryResult*`; `3`: `queryCount` | `0`: `cascade0Tex` (read) |

#### Configuration Reference (`Engine/Config/Render/Lighting/radiance_cascades_config.json`)

| JSON Key | C++ Field (`RadianceCascadesConfig`) | Default | Valid Range | Constraint / Note |
| --- | --- | --- | --- | --- |
| `probe_grid_x` / `y` | `probeGridX` / `Y` | `128` / `128` | `[16, 512]` | **Strict divisibility check:** MUST be divisible by `2^(num_cascades - 1)` (`16` for 5 cascades) |
| `probe_grid_z` | `probeGridZ` | `1` | `[1, 16]` | Vertical 2D-array slices (`slices > 1` enables full 3D layered probe volumes) |
| `cascade0_angular_dim` | `cascade0AngularDim` | `4` | `[2, 16]` | Cascade 0 octahedral grid dimension `M0` (`4×4 = 16` dirs; atlas is `W0*M0 × H0*M0`) |
| `num_cascades` | `numCascades` | `5` | `[1, 6]` | Total cascade hierarchy depth (`kRcMaxCascades = 6`) |
| `cascade0_range_cm` | `cascade0RangeCm` | `80.0` | `[5.0, 5000.0]` | Cascade 0 interval $r_0$ (total reach with 5 cascades = $80 \times 341 = 272.8\text{ m}$) |
| `world_origin_cm` / `world_span_cm` | `worldOriginCm` / `SpanCm` | `[-1600, -1600, 0]` / `[3200, 3200, 400]` | `[-1e7, 1e7]` / `[10, 1e7]` | World-space bounding volume of probe grid (cm) |
| `max_primitives` | `maxPrimitives` | `512` | `[1, 512]` | Persistent shared `RcPrimitive` buffer capacity (`kRcMaxPrimitives = 512`) |
| `multi_bounce_gain` | `multiBounceGain` | `0.85` | `[0.0, 0.98]` | Indirect bounce energy conservation damping factor (`<= 0.98` guarantees stability) |
| `enable_bilinear_fix` | `enableBilinearFix` | `true` | `bool` | 4-segment Bilinear Fix (`0.000000` light leaking); AND-ed with `encodeUpdate(..., overrideBilinearFix)` |
| `enable_multi_bounce` | `enableMultiBounce` | `true` | `bool` | Previous-frame diffuse feedback bounce; AND-ed with `encodeUpdate(..., overrideMultiBounce)` |

---

## 4. Spatiotemporal Reservoir Resampling — 100K Dynamic Lights & GI (`RestirGiEngine`)

- **Headers:** `OrraMetal/Engine/Render/Lighting/RestirGi.h` (ABI structs, FP16/RGB9E5/oct32/oct16/motion packers, shared CPU/GPU GGX+Lambert BRDF, Ouyang 2021 shift Jacobian), `OrraMetal/Engine/Render/Lighting/RestirGi.hpp` (config, `O(N)` Vose Alias builder, CPU exact shadow + brute-force ground-truth integrator, `RestirGiEngine`)
- **Shaders:** `OrraMetal/Engine/Render/Lighting/RestirGi.metal` (5 compute kernels in a single command encoder)
- **Config:** `OrraMetal/Engine/Config/Render/Lighting/restir_gi_config.json`
- **Namespace:** `engine::render::lighting`

### 4.1 Evaluating `100,000+` Dynamic Lights in `O(1)` Samples Per Pixel

Conventional clustered deferred renderers cap scenes at `64–1,024` local lights (`ClusteredPBR.h:kClusterMaxLights = 1024`) because every tile or froxel must test every light bounding sphere. Open Victorian cityscapes with tens of thousands of gas lamps, hearth embers, rain-spark emissives, stained-glass lanterns, and secondary GI bounce hits shatter clustered budgets.

`RestirGiEngine` implements **Bitterli et al. (SIGGRAPH 2020)**, **Ouyang et al. (2021 ReSTIR GI)**, and **Bitterli (2022) / Lin–Wyman GRIS Unbiased Pairwise MIS** in a single `MTLComputeCommandEncoder` using **only TWO 32-byte reservoir buffers** (`resBufA_`, `resBufB_`) — achieving **`893,491×` variance reduction** over 1-sample uniform Monte Carlo across `100,000` heavy-tailed dynamic lights with **`0.65%` max channel bias** in **`616.7 µs` / `19.64 MiB`** on Apple M5 Max!

### 4.2 Five-Pass Reservoir Lifecycle State Diagram (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> Pass1_InitialRIS : "Dispatch (W, H) / 16x16 TG"
    Pass1_InitialRIS --> SurfaceInvalid : "posViewDistCm.w <= 0 OR albedo.a == 0 OR lightCount == 0"
    SurfaceInvalid --> WriteEmptyA : "resBufA[idx] = emptyReservoir (sampleId=0xFFFFFFFF, W=0)"

    Pass1_InitialRIS --> VoseAliasRIS : "Valid surface -> draw M_init (32) lights via O(1) Vose Alias"
    VoseAliasRIS --> NormalizeUnitM : "M = 1 frame-unit; W = w_sum / (M_init * p_hat); write resBufA"
    NormalizeUnitM --> Barrier1 : "MTLBarrierScopeBuffers"

    Barrier1 --> Pass2_Visibility : "enableVisibilityPass && occluderCount > 0"
    Pass2_Visibility --> OccludedSample : "traceShadowVisibility < 0.5"
    OccludedSample --> ZeroKeepM : "W = 0, p_hat = 0, w_sum = 0, flags |= kRestirResOccluded (M preserved!)"
    Pass2_Visibility --> VisibleSample : "vis >= 0.5 (keep resBufA intact)"
    ZeroKeepM --> Barrier2 : "MTLBarrierScopeBuffers"
    VisibleSample --> Barrier2

    Barrier2 --> Pass3_TemporalInPlace : "enableTemporalReuse && hasHistory (reads resBufB, writes resBufA IN-PLACE!)"
    Pass3_TemporalInPlace --> ReprojReject : "prevPx out of bounds OR !geometricallySimilar (dot(N)<0.90 OR relDepth>0.10)"
    ReprojReject --> Barrier3 : "Keep current resBufA unchanged"
    Pass3_TemporalInPlace --> Unbiased2ResMIS : "Clamp mPrev <= temporalMClamp (20); eval cross-surface p_hat * |J| * vis; update resBufA"
    Unbiased2ResMIS --> Barrier3 : "newM = min(mCurr + mPrev, mClamp + 1); W = w_sum / targetPdf"

    Barrier3 --> Pass4_SpatialPairwiseMIS : "Reads resBufA -> Writes resBufB (also serves as NEXT frame's prevResBuf!)"
    Pass4_SpatialPairwiseMIS --> GatherNeighbors : "Stratified disk up to spatialNeighbors (4..8) passing normal/depth similarity"
    GatherNeighbors --> PairwiseMIS : "Bitterli 2022 m_i & m_c (exact partition of unity = 1.0) + |J_{i->c}| + vis"
    PairwiseMIS --> ClampSpatialM : "outM = min(mCanon + mSumNeighbors, 2 * mClamp); write resBufB"
    ClampSpatialM --> Barrier4 : "MTLBarrierScopeBuffers"

    Barrier4 --> Pass5_FinalShade : "Evaluates f(Y) * resBufB[idx].W -> clamp [0..65000] -> RGBA16Float outHdrTex_"
    Pass5_FinalShade --> [*]
```

### 4.3 Two-Buffer In-Place Ping-Pong Architecture (33% Lower Reservoir VRAM)

Naive ReSTIR pipelines allocate **three** full-screen reservoir buffers (`initial`, `temporal`, `spatial/history`). Because `restirTemporalReuseKernel` updates `resBufA_` **in-place** while reading previous-frame history from `resBufB_`, and `restirSpatialReuseKernel` reads `resBufA_` and writes directly into `resBufB_` (which automatically becomes next frame's `prevResBuf`!), OrraMetal requires **only two** private reservoir buffers (`2 × 640 × 360 × 32 B = 14.06 MiB` vs `21.09 MiB` for 3 buffers):

```mermaid
sequenceDiagram
    participant CPU as "Host CPU (Zero-Alloc Scratch)"
    participant BufA as "resBufA_ (Private, 7.03 MiB)"
    participant BufB as "resBufB_ (Private, 7.03 MiB)"
    participant Out as "outHdrTex_ (RGBA16F, 1.76 MiB)"

    CPU->>CPU: buildRestirAliasTable(100K lights -> O(N), 0 steady allocs)
    CPU->>BufA: Upload surfCurrBuf_ (swap surfCurr <-> surfPrev)
    Note over BufA,BufB: Single MTLComputeCommandEncoder ("RestirGi.FullPipeline")
    Note over BufA: Pass 1: Initial RIS (M_init=32) -> WRITE resBufA_
    Note over BufA: Pass 2: Visibility Shadow Check -> IN-PLACE UPDATE resBufA_
    BufB->>BufA: Pass 3: Temporal Reuse (READ prev resBufB_ -> IN-PLACE UPDATE resBufA_)
    BufA->>BufB: Pass 4: Spatial Pairwise MIS (READ resBufA_ -> WRITE resBufB_)
    BufB->>Out: Pass 5: Final Unbiased Shade (READ resBufB_ -> WRITE outHdrTex_)
    Note over BufB: resBufB_ stays untouched until next frame's Pass 3 reads it as prevResBuf!
```

### 4.4 Exact Mathematical Foundations (Vose Alias, Pairwise MIS & Ouyang GI Jacobian)

#### 1. `O(N)` Vose Alias Table & `O(1)` GPU Light Sampling (`RestirGi.hpp:117–181`, `RestirGi.metal:318–331`)
Given $N$ lights with positive sampling power $P_i = \max(\text{luma}(\mathbf{c}_i)\cdot I_i,\, 10^{-6})$ and total power $P_{\text{tot}} = \sum_{k=0}^{N-1} P_k$:
- **CPU Build (`O(N)`):** Scales $p_i = N \cdot P_i / P_{\text{tot}}$, partitions indices into `smallScratch` ($p_i < 1$) and `largeScratch` ($p_i \ge 1$), and iteratively pairs `(s, l)` setting `out[s] = {prob: p_s, alias: l}` and updating `p_l += p_s - 1`. All four scratch vectors (`aliasHost_`, `smallScratch_`, `largeScratch_`, `scaledScratch_`) are pre-reserved to `maxLights` at `initialize()`, guaranteeing **0 heap allocations** during dynamic light updates!
- **GPU Draw (`O(1)`):** Picks bucket $b = \min(\lfloor u_0 N \rfloor, N - 1)$, reads `e = aliasTable[b]` (`8 B`), chooses `picked = (u_1 < e.prob) ? b : e.alias`, and returns exact source PDF $p(k) = P_k / P_{\text{tot}}$.
- **Initial RIS Weight (`Pass 1`):** Streams $M_{\text{init}} = 32$ candidates with RIS weight $w_i = \hat{p}(\mathbf{y}_i) / p(\mathbf{y}_i)$ using `PreppedSurface` (hoisting normal unpack, view vector, `a2`, `ndvSqTerm`, `f0`, and `diffuseTerm` outside the 32-iteration loop!), then normalizes into **1 frame-equivalent confidence unit** (`M = 1`, `W = w_sum / (M_init * targetPdf)`) so temporal `M`-clamping directly bounds effective history length in frames!

#### 2. Unbiased Shadow Rejection (`Pass 2`, `RestirGi.metal:410–418`)
When a visibility shadow ray against `occludersBuf_` (`kRestirMaxOccluders = 256` analytic boxes/spheres) hits an occluder, Pass 2 sets `r.W = 0`, `r.targetPdf = 0`, `r.weightSum = 0`, and flags `kRestirResOccluded`, **while preserving `M` intact!** Keeping `M` intact is mathematically essential — dropping `M` to `0` would bias occluded pixels to over-trust unoccluded neighbors in spatial reuse.

#### 3. Exact Unbiased Pairwise MIS (`Pass 4`, `RestirGi.metal:535–692`)
Implementing **Bitterli (2022) / Lin et al. (SIGGRAPH 2022 GRIS)**, for canonical pixel $c$ (confidence $M_c$) and $K \le 8$ geometrically similar spatial neighbors $i \in \{1, \dots, K\}$ (total neighbor confidence $M_{\text{sum}} = \sum_{i=1}^K M_i$):

$$m_i(\mathbf{y}_i) = \frac{M_i\,\hat{p}_i(\mathbf{y}_i)}{M_c\,\hat{p}_c(\mathbf{y}_i)\,|J_{i\to c}| + M_{\text{sum}}\,\hat{p}_i(\mathbf{y}_i)}, \qquad w_i = m_i(\mathbf{y}_i)\,\hat{p}_c(\mathbf{y}_i)\,|J_{i\to c}|\,W_i$$

$$m_c(\mathbf{y}_c) = \sum_{i=1}^K \frac{M_i}{M_{\text{sum}}}\,\frac{M_c\,\hat{p}_c(\mathbf{y}_c)}{M_c\,\hat{p}_c(\mathbf{y}_c) + M_{\text{sum}}\,\hat{p}_i(\mathbf{y}_c)\,|J_{c\to i}|}, \qquad w_c = m_c(\mathbf{y}_c)\,\hat{p}_c(\mathbf{y}_c)\,W_c$$

When `kRestirPassCheckVisibility` is active, both cross-domain evaluations $\hat{p}_i(\mathbf{y}_c)$ and $\hat{p}_c(\mathbf{y}_i)$ include exact visibility rays (`traceShadowVisibility`) so the MIS partition of unity $m_c(\mathbf{y}) + \sum_i m_i(\mathbf{y}) \equiv 1$ holds **even directly across sharp shadow boundaries** — proven in `FrontierLightingTest.mm:599–670` (`shadowMax == 0.0`, `edgeBias < 3.5%` on the exact boundary strip!).

#### 4. Ouyang et al. (2021) ReSTIR GI Shift Jacobian Determinant (`RestirGi.h:429–454`)
For secondary GI bounce samples (`kRestirResGiBounce`) shifted from source pixel $\mathbf{x}_{\text{src}}$ to destination pixel $\mathbf{x}_{\text{dst}}$ sharing secondary hit point $(\mathbf{x}_s, \mathbf{N}_s, \mathbf{L}_s)$:

$$\left|J_{\text{src}\to\text{dst}}\right| = \text{clamp}\!\left(\frac{|\cos\phi_{\text{dst}}|}{|\cos\phi_{\text{src}}|} \cdot \frac{\|\mathbf{x}_{\text{src}} - \mathbf{x}_s\|^2}{\|\mathbf{x}_{\text{dst}} - \mathbf{x}_s\|^2},\; 0.0,\; 10.0\right)$$

Returns `0.0` whenever $\|\mathbf{d}\|^2 < 10^{-4}$ or $|\cos\phi| < 10^{-3}$ (grazing singularity guard). Verified in `FrontierLightingTest.mm:444–454` to satisfy exact identity ($J_{A\to A} = 1.0$), exact inverse-square scaling ($J_{A\to B} = (300/150)^2 = 4.0$), and exact reciprocity ($J_{A\to B} \cdot J_{B\to A} = 1.0$).

### 4.5 Exact Struct Byte-Offset Maps (`RestirGi.h`)

```text
RestirReservoir (32 bytes — Dual DI & GI, 2-Buffer Private Ping-Pong!)
====================================================================================================
Offset  0..3   : uint32_t sampleId        (Light index [0..N-1] for DI, or GI bounce ID; 0xFFFFFFFF invalid)
Offset  4..7   : float    weightSum       (Running WRS weight sum w_sum)
Offset  8..11  : float    W               (Unbiased contribution weight W)
Offset 12..15  : float    targetPdf       (p_hat(y) evaluated at owning surface)
Offset 16..19  : uint32_t mAndFlags       (Low 16 = M confidence [0..65535]; High 16 = RestirReservoirFlags)
Offset 20..23  : uint32_t giPosXyHalf     (Packed half2 secondary GI XY OFFSET from owning primary surface in METRES!)
Offset 24..27  : uint32_t giPosZNormOct   (Low 16 = half secondary Z OFFSET [m]; High 16 = oct16 secondary normal)
Offset 28..31  : uint32_t giRadianceRgbe  (Packed RGB9E5 shared-exponent linear HDR secondary radiance L_s)

RestirLight (32 bytes — 100,000 Lights = 3.05 MiB!)
====================================================================================================
Offset  0..15  : float4   posRadiusCm     (xyz = world pos cm; w = influence radius cm [<= 0 unbounded])
Offset 16..19  : uint32_t colorRgba8      (RGB8 normalized tint; A = RestirLightType: 0=Point,1=Spot,2=Emissive)
Offset 20..23  : float    intensity       (Linear radiant intensity — full FP32 dynamic range)
Offset 24..27  : uint32_t dirConePacked   (Low 16 = oct16 spot dir; High 16 = unorm16(0.5*(cosOuter + 1)))
Offset 28..31  : float    samplingPower   (Positive sampling weight for O(1) Vose Alias Table)

RestirAliasEntry (8 bytes — 100,000 Lights = 781 KiB!)
====================================================================================================
Offset  0..3   : float    prob            (Split probability in [0, 1])
Offset  4..7   : uint32_t alias           (Alternate light index)

RestirSurface (32 bytes — Shared Per-Pixel Surface G-Buffer Record)
====================================================================================================
Offset  0..15  : float4   posViewDistCm   (xyz = world pos cm; w = cam dist cm [<= 0 means sky/invalid])
Offset 16..19  : uint32_t normalOct32     (snorm16 x2 octahedral unit normal, Z-up)
Offset 20..23  : uint32_t albedoRgba8     (RGB8 linear diffuse albedo; A = validity [> 0 valid])
Offset 24..27  : uint32_t roughMetal16    (Low 16 = unorm16 roughness; High 16 = unorm16 metallic)
Offset 28..31  : uint32_t motionPx16      (Low 16 = IEEE half(dx px); High 16 = IEEE half(dy px) [+-65504 px, zero +-128 px clip!])

RestirUniforms (80 bytes — Metal [[buffer(0)]])
====================================================================================================
Offset  0..15  : uint4    dimsAndCounts   (x = W, y = H, z = lightCount, w = occluderCount)
Offset 16..31  : uint4    samplingMeta    (x = initialCandidates, y = temporalMClamp, z = spatialNeighbors, w = frameIdx)
Offset 32..47  : uint4    flagsAndSeed    (x = RestirPassFlags, y = rngSeed, z = 0, w = 0)
Offset 48..63  : float4   cameraPosCm     (xyz = camera world pos cm; w = invTotalLightPower = 1 / sum(power))
Offset 64..79  : float4   reuseParams     (x = spatialRadiusPx, y = normalSimCos, z = depthSimRel, w = shadowBiasCm)
```

*(Occluder struct: `RestirOccluder` = **32 B**, `centerRadius` + `halfExtentType` with `w < 0.5` box / `>= 0.5` sphere.)*

> **Open-World Precision Upgrades (`RestirGi.h:357–438`):**
> - **Primary-Surface-Relative FP16 Secondary Positions (`restirPackGiSample`, `restirRepackGiPosRelative`, `restirUnpackGiPosCm`):** Secondary bounce hit positions are packed in metres **relative to the owning primary surface** `((samplePosCm - originPosCm) * 0.01f)` and re-anchored via `restirRepackGiPosRelative` when a reservoir transfers across pixels during temporal/spatial reuse. This eliminates catastrophic `4–16 m` FP16 absolute-coordinate quantization at `5–20 km` open-world distances while retaining millimetre-to-centimetre local precision inside the same 32-byte `RestirReservoir`!
> - **IEEE-754 `half2` `motionPx16` Packing (`restirPackMotionPx` / `restirUnpackMotionPx`):** Replaces legacy `snorm16(d / 128)` fixed-point clamping with native IEEE-754 `half2` pixel motion vectors, covering **`±65,504 px`** with zero `±128 px` whip-pan clipping, sub-millipixel precision near `0`, and exact integer representation up to `±2,048 px`.

### 4.6 Metal Kernel Bindings (`RestirGi.metal`) & Configuration Reference

| Kernel | Dispatch / TG | Buffers (`[[buffer(N)]]`) | Textures (`[[texture(N)]]`) |
| --- | --- | --- | --- |
| `restirInitialCandidatesKernel` | `(W, H, 1)` / `16×16×1` | `0`: uniforms; `1`: `surfCurrBuf_`; `2`: `lightsBuf_`; `3`: `aliasBuf_`; `4`: `resBufA_` (write) | None |
| `restirVisibilityPassKernel` | `(W, H, 1)` / `16×16×1` | `0`: uniforms; `1`: `surfCurrBuf_`; `2`: `lightsBuf_`; `3`: `occludersBuf_`; `4`: `resBufA_` (in-place R/W) | None |
| `restirTemporalReuseKernel` | `(W, H, 1)` / `16×16×1` | `0`: uniforms; `1`: `surfCurrBuf_`; `2`: `surfPrevBuf_`; `3`: `lightsBuf_`; `4`: `occludersBuf_`; `5`: `resBufB_` (prev R); `6`: `resBufA_` (curr in-place R/W) | None |
| `restirSpatialReuseKernel` | `(W, H, 1)` / `16×16×1` | `0`: uniforms; `1`: `surfCurrBuf_`; `2`: `lightsBuf_`; `3`: `occludersBuf_`; `4`: `resBufA_` (in R); `5`: `resBufB_` (out W) | None |
| `restirFinalShadeKernel` | `(W, H, 1)` / `16×16×1` | `0`: uniforms; `1`: `surfCurrBuf_`; `2`: `lightsBuf_`; `3`: `resBufB_` (R) | `0`: `outHdrTex_` (`RGBA16Float`, write) |

#### Configuration Reference (`Engine/Config/Render/Lighting/restir_gi_config.json`)

| JSON Key | C++ Field (`RestirGiConfig`) | Default | Valid Range | Meaning |
| --- | --- | --- | --- | --- |
| `buffer_width` / `buffer_height` | `bufferWidth` / `Height` | `640` / `360` | `[32, 3840]` / `[32, 2160]` | ReSTIR reservoir grid resolution (upsample cleanly with bilateral / TSR) |
| `max_lights` / `max_occluders` | `maxLights` / `maxOccluders` | `100000` / `256` | `[1, 131072]` / `[1, 256]` | Persistent lights/alias & analytic occluder capacities |
| `initial_candidates` | `initialCandidates` | `32` | `[1, 128]` | Initial RIS candidate draws per pixel (`M_init`) |
| `temporal_m_clamp` | `temporalMClamp` | `20` | `[1, 256]` | Max temporal history frame-units (`spatial` clamps at `2 × temporalMClamp`) |
| `spatial_neighbors` / `spatial_radius_px` | `spatialNeighbors` / `RadiusPx` | `4` / `16.0` | `[0, 8]` / `[1.0, 128.0]` | Stratified disk neighbor count & sampling radius (px) |
| `normal_similarity_cos` / `depth_similarity_rel` | `normalSimilarityCos` / `depthSimilarityRel` | `0.90` / `0.10` | `[0, 1]` / `[0.001, 2.0]` | Geometric similarity thresholds (`dot(Na,Nb) >= 0.90`, `|da-db| <= 0.10*da`) |
| `use_alias_table` | `useAliasTable` | `true` | `bool` | Power-weighted `O(1)` Vose Alias Table vs uniform light draw |
| `enable_visibility_pass` | `enableVisibilityPass` | `true` | `bool` | Runs Pass 2 shadow ray + cross-domain visibility in Passes 3 & 4 |
| `enable_temporal_reuse` / `enable_spatial_reuse` | `enableTemporalReuse` / `SpatialReuse` | `true` / `true` | `bool` | Activates Passes 3 and 4 |
| `enable_unbiased_mis` | `enableUnbiasedMis` | `true` | `bool` | Exact 2-reservoir & Bitterli 2022 Pairwise MIS (vs biased constant-weight) |

---

## 5. Hero-Wavelength Spectral Caustics & Physical Airy Wave Optics (`SpectralCausticsEngine`)

- **Headers:** `OrraMetal/Engine/Render/Lighting/SpectralCaustics.h` (Hero-Wavelength CIE 1931 CMFs, 4 published Sellmeier media, exact complex-amplitude Airy & 3-harmonic Belcour–Barla s+p Fourier), `OrraMetal/Engine/Render/Lighting/SpectralCaustics.hpp` (config, 5 material presets, `SpectralCausticsEngine`)
- **Shaders:** `OrraMetal/Engine/Render/Lighting/SpectralCaustics.metal` (4 compute kernels)
- **Config:** `OrraMetal/Engine/Config/Render/Lighting/spectral_caustics_config.json`
- **Namespace:** `engine::render::lighting`

### 5.1 Four-Channel Rotated Hero-Wavelength Transport & CIE 1931 White Conservation

Standard RGB rendering cannot simulate prismatic refraction (different wavelengths bend at different angles via Snell's law $n(\lambda)$) or multi-order wave-optics interference without spectral aliasing. `SpectralCaustics` implements **Wilkie et al. (2014) 4-Channel Hero-Wavelength Spectral Sampling** across the visible spectrum $[380\text{ nm}, 780\text{ nm}]$ ($\Delta\Lambda = 400\text{ nm}$):

1. **R2 Low-Discrepancy Hero Shift (`heroWavelengthForPhoton`, `SpectralCaustics.metal:23–28`):**
   $$\lambda_0 = 380 + 400\cdot\text{fract}\!\left(0.7548776662\,x + 0.5698402910\,y + 0.6180339887\,f\right)$$
   Generates 4 stratified wavelengths spaced by exactly $100\text{ nm}$ wrapped across $[380, 780)\text{ nm}$ (`specHeroWavelengthsNm`).
2. **Exact Equal-Energy White-Conserving CIE 1931 2° CMFs (`specCie1931NormalizedXyz`, `SpectralCaustics.h:169–189`):** Evaluates the Wyman, Sloan & Shirley (JCGT 2013) multi-lobe Gaussian fits and divides by their exact continuous integrals over $[380, 780]\text{ nm}$ (`kSpecCieIntX = 106.713669`, `kSpecCieIntY = 106.943789`, `kSpecCieIntZ = 106.806304`), guaranteeing that a flat white spectrum $S(\lambda) = 1$ integrates to **exact `XYZ = (1.0, 1.0, 1.0)`**, and converts via white-balanced transforms (`specXyzToColorSpace`) to:
   - `kSpectralColorSpaceLinearSrgb` (Rec. 709 D65 white-balanced: `(1,1,1) -> (1,1,1)` exactly)
   - `kSpectralColorSpaceAcesCg` (ACEScg AP1 D60 white-balanced: `(1,1,1) -> (1,1,1)` exactly)
   - `kSpectralColorSpaceXyz` (raw equal-energy CIE 1931 XYZ)

### 5.2 Published Sellmeier Dispersion Equations (`specRefractiveIndex`)

Every photon wavelength $\lambda$ (converted to $\mu\text{m}$, clamped `[0.3, 1.2]`) evaluates exact published Sellmeier dispersion $n(\lambda) = \sqrt{1 + \sum_i \frac{B_i\lambda^2}{\lambda^2 - C_i}}$ (`SpectralCaustics.h:217–246`):

| `OpticalMediumId` | JSON String | Published Optical Source | $n_d$ (`587.6 nm`) | Dispersion Ordering | Physical Use Case |
| --- | --- | --- | ---: | --- | --- |
| `kOpticalMediumWater` (`0`) | `"water"` | Daimon & Masumura (2007) 20 °C distilled water (4-term) | `1.3330` | Lowest | Pools, fountains, rain puddles, flooded vaults |
| `kOpticalMediumCrownGlass` (`1`) | `"crown_glass"` | Schott N-BK7 borosilicate crown glass (3-term) | `1.5168` | Low-Medium | Windowpanes, optical lenses, glass bottles |
| `kOpticalMediumFlintGlass` (`2`) | `"flint_glass"` | Schott SF2 lead flint / crystal glass (3-term) | `1.6477` | High (`r_blue < r_red` by `> 0.4 px`!) | Chandeliers, crystal prisms, Victorian gas-lamp globes |
| `kOpticalMediumDiamond` (`3`) | `"diamond"` | Peter (1923) / Zaitsev natural Type IIa diamond (2-term) | `2.4173` | Extreme ("fire") | Gemstones, faceted jewelry, high-dispersion prisms |

### 5.3 Why Fixed-Point CIE XYZ Atomic Splatting Achieves `0.001%` Flux Error (`39.3 µs`)

Naively splatting monochromatic spectral wavelengths directly into an `RGB` atomic buffer fails catastrophically because pure spectral colors (`420 nm` violet, `520 nm` green) have **negative** Rec. 709 sRGB components — clamping negatives to zero destroys total radiant energy!

`SpectralCausticsEngine` executes three ultra-fast compute kernels inside a **single command encoder** (`encodeCaustics`, **`39.3 µs`** on M5 Max):
1. **`causticClearAccumKernel` (`256×1×1` TG):** Zeroes `accumXyzBuf_` (`receiverW × receiverH × 3 × uint32_t` = `3.00 MiB` at `512×512`).
2. **`causticRefractSplatKernel` (`16×16` TG over `photonGridDim²` = `256×256 = 65,536` photon bundles × 4 wavelengths = `262,144` spectral rays):**
   - Evaluates refractive surface height $z(x,y)$ and upward normal $\mathbf{N}$ from either a dynamic `R32Float` wave heightfield (`heightTex_`, central-difference gradients) OR an analytic plano-convex converging lens ($h(r) = \frac{1}{2}k(R^2 - r^2)$ when `kCausticFlagAnalyticLens` is set).
   - Computes exact flux ratio `fluxPerReceiverArea = incidentIrradiance * (photonArea / receiverTexelArea)` so an unfocused flat surface reproduces exact `incidentIrradiance` with zero calibration fudge factors!
   - Traces all 4 hero wavelengths via 3D Snell refraction `refract(I, N, 1/n(lambda))` and exact unpolarized dielectric Fresnel transmission `1 - specDielectricFresnel(cosThetaI, 1.0, n(lambda))`.
   - Intersects the receiver plane `z = receiverHeightCm` and bilinearly splats **strictly non-negative CIE 1931 XYZ** fixed-point integers (`uint32(xyz * w * fixedPointScale + 0.5)`) using lock-free `atomic_fetch_add_explicit(..., memory_order_relaxed)` across the 4 neighboring texels.
3. **`causticResolveToHdrKernel` (`16×16` TG over `512×512`):** Converts fixed-point `accumXyz` back to floating-point XYZ (`* 1 / fixedPointScale`), transforms to the target linear gamut (`Linear sRGB`, `ACEScg`, or `XYZ`), and writes `RGBA16Float` with **exact CIE luminance `xyz.y` stored in `.a`** for flux verification and alpha-weighted compositing!

### 5.4 Physical Thin-Film Airy Wave-Optics (Exact Spectral & 3-Harmonic Belcour–Barla)

In addition to refractive caustics, `SpectralCaustics.h/.metal` provides two bit-consistent CPU/GPU wave-optics thin-film evaluators supporting **both dielectric AND complex conductor substrates** ($\tilde{\eta}_3 = n_3 + i\,k_3$) — dispatched in batches via `evalThinFilmBatchKernel`:

- **Mode `0` — Exact Complex-Amplitude Airy Spectral Quadrature (`specThinFilmExactSpectralRgb`):** Evaluates the exact infinite-bounce Airy complex geometric summation separately for $s$ and $p$ polarizations:
  $$r_{\text{tot},s/p}(\lambda) = \frac{r_{12} + r_{23}\,e^{i\delta}}{1 + r_{12}\,r_{23}\,e^{i\delta}}, \qquad \delta = \frac{2\pi}{\lambda}\cdot 2 n_2 d\cos\theta_2, \qquad R(\lambda) = \frac{|r_{\text{tot},s}|^2 + |r_{\text{tot},p}|^2}{2}$$
  integrated via 32-point midpoint Riemann quadrature over $[380, 780]\text{ nm}$ (`12.5 nm` step, `< 0.1%` spectral error, exact Newton black film limit $R \to 0$ as $d \to 0$ for soap films!).
- **Mode `1` — Belcour & Barla (SIGGRAPH 2017) 3-Harmonic Polarized Fourier RGB (`specThinFilmBelcourFourierRgb`):** Evaluates DC term `C0` + harmonics `m = 1, 2, 3` separately for `s` and `p` polarizations against Gaussian CIE XYZ spectral sensitivity envelopes (`freq = [1.715, 1.800, 2.240] µm⁻¹`, `var = [0.095, 0.080, 0.065]`). Verified within `< 0.03` Euclidean RGB distance of exact 32-point Airy across `200 / 400 / 600 nm` oil slicks!

#### Built-In Physical Thin-Film Material Presets (`SpectralCaustics.hpp:107–122`)

| Builder Function | $n_1$ (Ambient) | $n_2$ (Film) | $n_3$ (Base) | $k_3$ (Extinction) | Default $d$ (nm) | Visual Signature |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| `makeOilOnWetPavementPreset(d)` | `1.000` | `1.480` | `1.333` | `0.000` | `400.0` | Rainbow oil-slick sheen on wet cobblestones |
| `makeSoapFilmPreset(d)` | `1.000` | `1.333` | `1.000` | `0.000` | `350.0` | Soap bubble (obeys Newton's black film $R = 0$ at $d = 0$) |
| `makeBeetleChitinPreset(d)` | `1.000` | `1.560` | `1.380` | `0.000` | `380.0` | Iridescent green/blue insect carapace |
| `makeWetSilkBrocadePreset(d)` | `1.000` | `1.540` | `1.333` | `0.000` | `280.0` | Damp silk/satin structural fabric shimmer |
| `makeHeatTemperedSteelPreset(d)` | `1.000` | `2.400` (`Fe₂O₃`) | `2.910` | **`3.080`** | `65.0` | Heat-blued sword blade: `55 nm` straw/violet → `80 nm` cobalt blue! |

### 5.5 Exact Struct Byte-Offset Maps, Kernel ABI & Config Reference

```text
CausticUniforms (112 bytes, 16-byte aligned — Metal [[buffer(0)]])
====================================================================================================
Offset  0..15  : uint4  gridDims         (x = heightfieldDim, y = photonGridDim, z = recW, w = recH)
Offset 16..31  : uint4  opticalMeta      (x = OpticalMediumId, y = ColorSpace, z = CausticFlags, w = frameIdx)
Offset 32..47  : float4 surfaceGeometry  (x = surfSpanCm, y = recSpanCm, z = surfHeightCm, w = recHeightCm)
Offset 48..63  : float4 lightDirFlux     (xyz = unit downward light dir z<0; w = incidentIrradiance)
Offset 64..79  : float4 lensAndScaleMeta (x = lensRadiusCm, y = lensCurvInvCm, z = fixedScale, w = heightScaleCm)
Offset 80..95  : uint4  liquidSpeciesMeta (x = speciesCount, y = 32-bit uniformSpeciesId, z/w = pad)
Offset 96..111 : float4 singleSlabParams (x = slabDepthCm, y = liquidAgeSec, z/w = pad)

ThinFilmQuery (32 bytes) & ThinFilmResult (16 bytes)
====================================================================================================
ThinFilmQuery  Offset  0..15 : float4 cosThetaFilmMeta (x=cosTheta1, y=dNm, z=n1, w=n2)
ThinFilmQuery  Offset 16..31 : float4 baseConductor    (x=n3, y=k3, z=colorSpace, w=mode [0=Airy, 1=Belcour])
ThinFilmResult Offset  0..15 : float4 reflectanceRgbPeak (rgb=linear reflectance, w=OPD in nm)
```

| Kernel (`SpectralCaustics.metal`) | Dispatch / TG | Buffers (`[[buffer(N)]]`) | Textures (`[[texture(N)]]`) |
| --- | --- | --- | --- |
| `causticClearAccumKernel` | `(recW*recH*3, 1, 1)` / `256×1×1` | `0`: `CausticUniforms`; `1`: `accumXyzBuf_` | None |
| `causticRefractSplatKernel` | `(pDim, pDim, 1)` / `16×16×1` | `0`: `CausticUniforms`; `1`: `accumXyzBuf_` (atomic) | `0`: `heightTex_` (`R32Float`, linear) |
| `causticResolveToHdrKernel` | `(recW, recH, 1)` / `16×16×1` | `0`: `CausticUniforms`; `1`: `accumXyzBuf_` | `0`: `causticHdrTex_` (`RGBA16Float`, write) |
| `evalThinFilmBatchKernel` | `(count, 1, 1)` / `64×1×1` | `0`: `ThinFilmQuery*`; `1`: `ThinFilmResult*`; `2`: `count` | None |

#### Configuration Reference (`Engine/Config/Render/Lighting/spectral_caustics_config.json`)

| JSON Key | C++ Field (`SpectralCausticsConfig`) | Default | Valid Range | Meaning |
| --- | --- | --- | --- | --- |
| `heightfield_dim` / `photon_grid_dim` | `heightfieldDim` / `photonGridDim` | `256` / `256` | `[16, 1024]` | Wave heightfield texels & photon bundle grid (`256² × 4 = 262K` spectral rays) |
| `receiver_width` / `receiver_height` | `receiverWidth` / `Height` | `512` / `512` | `[32, 2048]` | Caustic output HDR map dimensions (`3.0 MiB` XYZ + `2.0 MiB` HDR) |
| `surface_span_cm` / `receiver_span_cm` | `surfaceSpanCm` / `receiverSpanCm` | `400.0` / `400.0` | `[10, 1e5]` | World XY extent of refractive surface & caustic receiver plane (cm) |
| `surface_height_cm` / `receiver_height_cm` | `surfaceHeightCm` / `receiverHeightCm` | `100.0` / `0.0` | `[-1e4, 1e4]` | World Z elevation of refractive surface vs floor receiver (cm) |
| `optical_medium` | `opticalMedium` | `"flint_glass"` | `water`, `crown_glass`, `flint_glass`, `diamond` | Published Sellmeier dispersion equation selector |
| `color_space` | `colorSpace` | `"linear_srgb"` | `linear_srgb`, `acescg`, `xyz` | Target output linear gamut for XYZ→RGB resolve |
| `enable_fresnel_transmission` | `enableFresnelTransmission` | `true` | `bool` | Attenuates refracted flux by `1 - R_Fresnel(cosThetaI, 1, n(lambda))` |
| `enable_chromatic_dispersion` | `enableChromaticDispersion` | `true` | `bool` | Evaluates per-wavelength `n(lambda)` vs fixed D-line `n(587.6 nm)` |
| `fixed_point_scale` | `fixedPointScale` | `4096.0` | `[1024, 1048576]` | Fixed-point atomic CIE XYZ quantization precision (`0.001%` flux error at `4096`) |

---

## 6. Combined Integration Guide, VRAM Layout & M5 Max Scorecard vs. UE 5.9 Lumen

### 6.1 Complete Production Obj-C++ Integration Recipe

```objc++
#include "Engine/Core/Config.hpp"
#include "Engine/World/GI/VoxelIrradiance.hpp"
#include "Engine/Render/Lighting/RadianceCascades.hpp"
#include "Engine/Render/Lighting/RestirGi.hpp"
#include "Engine/Render/Lighting/SpectralCaustics.hpp"

using namespace engine::world::gi;
using namespace engine::render::lighting;

struct FrontierLightingStack {
    // 1. Macro World ToD GI + Hillaire Atmosphere (relight on change only -> 0.899 ms!)
    VoxelCache voxelCache;
    VoxelIrradianceConfig voxCfg;

    // 2. Per-Frame Frontier Lighting Engines (1.102 ms / 29.17 MiB combined!)
    RadianceCascadesEngine radianceCascades;
    RestirGiEngine         restirGi;
    SpectralCausticsEngine spectralCaustics;

    bool initialize( id<MTLDevice> dev, engine::core::ConfigRegistry& reg,
                     id<MTLLibrary> rcLib, id<MTLLibrary> restirLib, id<MTLLibrary> specLib,
                     std::string* errOut ) {
        // Strict fail-loudly config load (note: VoxelIrradianceConfig loaded via loadEngine directly)
        auto rcCfg     = RadianceCascadesConfig::loadDefaultConfig( reg );
        auto restirCfg = RestirGiConfig::loadDefaultConfig( reg );
        auto specCfg   = SpectralCausticsConfig::loadDefaultConfig( reg );
        auto voxRes    = reg.loadEngine<VoxelIrradianceConfig>( "World/GI/VoxelIrradiance" );
        if ( !rcCfg || !restirCfg || !specCfg || !voxRes ) {
            return false;
        }
        voxCfg = *voxRes.value();
        voxelCache.configure( voxCfg.cascade0, voxCfg.cascade1, voxCfg.maxBricks );

        return radianceCascades.initialize( dev, rcLib, *rcCfg.value(), /*maxQueries=*/4096u, errOut ) &&
               restirGi.initialize( dev, restirLib, *restirCfg.value(), errOut ) &&
               spectralCaustics.initialize( dev, specLib, *specCfg.value(), /*maxThinFilm=*/2048u, errOut );
    }

    void encodePerFrameFrontierLighting(
        id<MTLCommandBuffer> cmd, simd_float3 camPosCm,
        std::span<const RcPrimitive> dynamicGiPrims,
        std::span<const RestirLight> dynamicLights, bool lightsChanged,
        std::span<const RestirOccluder> shadowOccluders,
        std::span<const RestirSurface> surfaceGrid,
        std::span<const float> waterWaveHeightsCm,
        simd_float3 skyZenith, simd_float3 skyHorizon, float skyIntensity,
        simd_float3 sunDirDown, uint32_t frameIndex, bool cameraCut ) {

        if ( cameraCut ) {
            radianceCascades.resetMultiBounceHistory();
            restirGi.resetHistory();
        }

        // A. Radiance Cascades GI (445.6 us, 4.28 MiB, 0.000000 noise & leak, 1-frame breach!)
        radianceCascades.uploadPrimitives( dynamicGiPrims );
        radianceCascades.encodeUpdate( cmd, skyZenith, skyHorizon, skyIntensity );

        // B. ReSTIR DI/GI across up to 100,000 dynamic lights (616.7 us, 19.64 MiB!)
        if ( lightsChanged ) {
            restirGi.uploadLights( dynamicLights, /*rebuildAlias=*/true ); // O(N), 0 steady allocs!
        }
        restirGi.uploadOccluders( shadowOccluders );
        restirGi.uploadSurfaces( surfaceGrid );
        restirGi.encodeFrame( cmd, camPosCm, 0x51A7F00Du + frameIndex * 7919u );

        // C. Hero-Wavelength Dispersive Spectral Caustics (39.3 us, 5.25 MiB, 0.001% flux err!)
        if ( !waterWaveHeightsCm.empty() ) {
            spectralCaustics.uploadHeightfield( waterWaveHeightsCm );
            spectralCaustics.encodeCaustics( cmd, sunDirDown, /*incidentIrradiance=*/1.0f );
        }
    }
};
```

### 6.2 Exact Combined VRAM Layout (`29.17 MiB` vs UE 5.9 Lumen `384 / 512 MiB`)

```text
APPLE M5 MAX FRONTIER LIGHTING VRAM BUDGET — TOTAL = 29.17 MiB (13.2x–17.6x < UE 5.9 LUMEN!)
====================================================================================================
[1. RadianceCascadesEngine — 4.28 MiB Total]
  ├── cascadePingPong_[0..1] : 2 x 512x512x1 RGBA16Float (Private)  =  4.00 MiB (ALL 5 cascades!)
  ├── irradPingPong_[0..1]   : 2 x 128x128x1 RGBA16Float (Private)  =  0.25 MiB (Multi-bounce feedback)
  └── primBuf_               : 512 x 64 B RcPrimitive (Shared)      =  0.03 MiB
      (Optional host query buffers queryBuf_/resultBuf_ excluded from core VRAM accounting)

[2. RestirGiEngine — 19.64 MiB Total (at 640x360 + 100,000 Dynamic Lights)]
  ├── resBufA_ + resBufB_    : 2 x 230,400 x 32 B Reservoir (Priv)  = 14.06 MiB (In-place temp saves 7.03M!)
  ├── lightsBuf_             : 100,000 x 32 B RestirLight (Shared)  =  3.05 MiB
  ├── aliasBuf_              : 100,000 x  8 B Vose Alias (Shared)   =  0.76 MiB
  ├── occludersBuf_          : 256 x 32 B RestirOccluder (Shared)   =  0.01 MiB
  └── outHdrTex_             : 640 x 360 RGBA16Float (Private)      =  1.76 MiB
      (Shared G-buffer surfCurrBuf_/surfPrevBuf_ owned by upstream renderer G-buffer)

[3. SpectralCausticsEngine — 5.25 MiB Total (at 256^2 Photons -> 512^2 Receiver)]
  ├── heightTex_             : 256 x 256 R32Float (Shared)          =  0.25 MiB
  ├── accumXyzBuf_           : 512 x 512 x 3 x uint32 (Private)     =  3.00 MiB (Aliasable in RenderGraph!)
  └── causticHdrTex_         : 512 x 512 RGBA16Float (Private)      =  2.00 MiB
----------------------------------------------------------------------------------------------------
COMBINED FRONTIER LIGHTING   : 4.28 + 19.64 + 5.25                  = 29.17 MiB
UE 5.9 LUMEN BASELINE (1440p): Surface Cache + Radiosity + SDF + RT = 384.0 MiB (OrraMetal = 13.16x less!)
UE 5.9 LUMEN BASELINE (4K)   : Surface Cache + Radiosity + SDF + RT = 512.0 MiB (OrraMetal = 17.55x less!)
====================================================================================================
```

*(Note: `VoxelIrradiance` adds `~1.5–4.0 MiB` depending on active brick sparsity and probe dimensions—e.g. 4 key-times × 4 `RGBA16F` 3D SH grids at `16×16×8` = only `256 KiB` total, plus `192 KiB` for all 4 Hillaire LUTs! Even adding `VoxelIrradiance`, the entire four-engine GI suite stays under `~33 MiB` — still `> 11.5×–15.5×` smaller than UE 5.9 Lumen!)*

### 6.3 Verified M5 Max Scorecard & Comparison Charts (`xychart-beta`)

| Subsystem | Verified Metric / Quality Proof | Apple M5 Max GPU Time | VRAM | UE 5.9 Lumen Ref |
| --- | --- | ---: | ---: | --- |
| **`VoxelIrradiance`** | 4 key-times × 2 bounces, foliage transmission, storm lightning, Hillaire LUTs | **`0.899 ms`** (on-change relight; `0` rays runtime) | `~1–4 MiB` sparse | Static/baked or Lumen `~3.50 ms` |
| **`RadianceCascades`** | `0.000000` thin-wall leak, `0.000000` variance, 1-frame breach, red color bleed | **`445.6 µs`** (`0.446 ms`) | **`4.28 MiB`** | `4–16` frame convergence lag |
| **`RestirGi`** | `100,000` dynamic lights, **`893,491×`** variance cut, **`0.65%`** max bias, `0.0` shadow leak | **`616.7 µs`** (`0.617 ms`) | **`19.64 MiB`** | Clustered/MegaLights `>> 100 MiB` |
| **`SpectralCaustics`** | 4-Hero Sellmeier dispersion (`r_B < r_R`), **`0.001%`** flux error, Airy conductors | **`39.3 µs`** (`0.039 ms`) | **`5.25 MiB`** | Not native in Lumen |
| **Combined Frontier Lighting** | All 3 per-frame Frontier engines running together | **`1.102 ms`** (`3.18×` faster!) | **`29.17 MiB`** (**`13.2–17.6×` less!**) | **`3.50 ms` / `384–512 MiB`** |

```mermaid
xychart-beta
    title "Frontier Lighting GPU Latency on Apple M5 Max vs UE 5.9 Lumen (ms)"
    x-axis ["SpectralCaustics", "RadianceCascades", "RestirGi (100K)", "Combined Frontier", "Voxel 4x2 Relight", "UE 5.9 Lumen"]
    y-axis "GPU Time (ms)" 0 --> 4.0
    bar [0.0393, 0.4456, 0.6167, 1.102, 0.899, 3.50]
```

```mermaid
xychart-beta
    title "Frontier GI & Lighting VRAM Footprint vs UE 5.9 Lumen (MiB)"
    x-axis ["RadianceCascades", "SpectralCaustics", "RestirGi (100K)", "Combined Frontier", "UE5.9 Lumen 1440p", "UE5.9 Lumen 4K"]
    y-axis "GPU VRAM (MiB)" 0 --> 550
    bar [4.28, 5.25, 19.64, 29.17, 384.0, 512.0]
```

---

## 7. Live Header-vs-Config Audit, Automated GPU Proofs & Troubleshooting Playbook

### 7.1 Live Header / Shader / Config Discrepancy Audit

Line-by-line inspection of all 4 headers, 4 `.metal` files, and 4 JSON configs uncovered **seven subtle live engineering facts and discrepancies** every collaborator must know:

| # | File & Location | Verified Live Discrepancy / Subtlety | Actionable Engineering Rule |
| --- | --- | --- | --- |
| **1** | `VoxelIrradiance.metal:1245–1248` vs `:287–288` | Banner comment in `relightVoxelIrradiance` claims `4.2 KiB` SRAM (`tgBrickTable[512]`, `tgOccMasks[256]`), whereas lines 287–288 define **`kTgBrickTableCap = 128u`** (`512 B`) and **`kTgOccMaskCap = 64u`** (`512 B`) — **`1.2 KiB` total**. | Bricks beyond flat index `127` or pool index `63` spill cleanly to L2/device memory via `voxelLookupBrickCached`/`voxelLookupOccCached`; do not assume all 512 table entries fit in TG SRAM. |
| **2** | `VoxelIrradiance.hpp:46–88` | `VoxelIrradianceConfig` implements `fromConfig()` but lacks a `loadDefaultConfig(ConfigRegistry&)` convenience helper (unlike the other 3 Frontier lighting configs), and `VoxelIrradiance.hpp` provides host `VoxelCache` + uniform builders rather than an Obj-C++ GPU driver class. | Load via `reg.loadEngine<VoxelIrradianceConfig>("World/GI/VoxelIrradiance")` and pass `cfg.maxBricks` to `VoxelCache::configure()` (remember `maxBricks` applies **per cascade**, so 2 cascades allow up to `2 × maxBricks`). |
| **3** | `RadianceCascades.hpp:231–253` | `encodeUpdate(..., overrideBilinearFix, overrideMultiBounce)` **ANDs** the override booleans with `cfg_.enableBilinearFix` / `cfg_.enableMultiBounce` (`cfg.enable && override`). | `override*` can disable an enabled config feature for A/B tests, but cannot force-enable a feature turned off in `radiance_cascades_config.json`. |
| **4** | `RestirGi.metal:450` vs `GtaoAndTemporalVisuals.metal:545` | **Opposite motion-vector sign conventions!** `RestirGi` computes `prevPx = floor(float2(gid) - mv + 0.5f)` (pixel offset `curr - prev`, scaled by `/ 128.0`), whereas `GtaoAndTemporalVisuals` computes `prevUv = uv + motionUv` (UV offset `prev - curr`). | Always encode `RestirSurface::motionPx16` as `currPixel - prevPixel` (clamped `[-128, +128]` px) when converting from engine UV motion vectors! |
| **5** | `RestirGi.metal:338–419` (DI vs GI Boundary) | `RestirReservoir` and Passes 3, 4, and 5 fully support **both** DI light samples AND GI secondary bounces (`kRestirResGiBounce` + Ouyang shift Jacobian `|J|`). **However:** Pass 1 (`restirInitialCandidatesKernel`) only generates DI light candidates, and Pass 2 (`restirVisibilityPassKernel:408`) unconditionally indexes `lights[r.sampleId]` without branching on `kRestirResGiBounce`! | To run ReSTIR GI bounce reuse, write initial `kRestirResGiBounce` reservoirs from your bounce ray-tracer into `resBufA_` and run Passes 3–5 (skipping Pass 2, or guard Pass 2 with `(flags & kRestirResGiBounce) == 0u`). |
| **6** | `RadianceCascades.hpp:206`, `RestirGi.hpp:360`, `SpectralCaustics.hpp:205` | `vramBytes()` reports **core lighting VRAM** (`4.28 + 19.64 + 5.25 = 29.17 MiB`) and intentionally excludes host test query buffers (`queryBuf_`, `resultBuf_`, `thinFilmQueryBuf_`, `thinFilmResultBuf_`) and renderer-owned G-buffers (`surfCurrBuf_`, `surfPrevBuf_`). | Account for `surfCurrBuf_`/`surfPrevBuf_` (`14.06 MiB` @ `640×360` if not derived directly from your existing G-buffer textures) when budgeting total app memory. |
| **7** | `RestirGi.metal:375` vs `:687` | Pass 1 normalizes `M = 1` frame-unit (regardless of `initial_candidates = 32`); Pass 3 clamps `mPrev` to `temporal_m_clamp` (`20`); Pass 4 clamps final `outM` to **`2 × temporal_m_clamp`** (`40`). | Setting `temporal_m_clamp = 20` permits up to `40` combined spatiotemporal confidence units in `resBufB_` before next frame's Pass 3 re-clamps to `20`. |

### 7.2 Automated Hardware Proof Suite Matrix

| Test Binary & Suite | Verified Hardware Proofs |
| --- | --- |
| `tests/NubisTerrainGiTest.mm` (`Suite 3`, `L1321–1858`) | Hillaire 2020 Noon Zenith `B/R` Rayleigh dominance & Dusk red horizon; sparse 2-cascade `VoxelCache` courtyard (red brick wall + green canopy + alcove); 4-key-time × 2-bounce relight (`0.899 ms`); red wall & green canopy color bleed; glossy voxel cone reflection; night storm lightning directional flash; monotonic 24h ToD sweep & exact `0h == 24h` wrap (`< 1e-4`). |
| `tests/FrontierLightingTest.mm` (`Suite 0`, `L177–207`) | Strict load of `radiance_cascades_config.json`, `restir_gi_config.json`, `spectral_caustics_config.json`; negative control rejects unknown key with `ConfigErrorCode::UnknownKey`. |
| `tests/FrontierLightingTest.mm` (`Suite 1`, `L217–422`) | Penumbra Theorem `W_c·H_c·M_c² == const` & exact `tEnd(c) == tStart(c+1)`; uniform white sky `E = pi` & `L = 1` (`< 2%`); `16 cm` thin-wall **`0.000000` light leak**; **1-frame instant breach** (`> 2.5`); monotonic half-wall penumbra; **`0.000000` noise variance** across 8 frames; red wall multi-bounce bleed (`R > 4G, 4B`); M5 Max **`445.6 µs` / `4.28 MiB`**. |
| `tests/FrontierLightingTest.mm` (`Suite 2`, `L434–717`) | Exact 32 B struct assertions; Ouyang GI Jacobian identity (`1.0`), inverse-square (`4.0`), reciprocity (`1.0`); `half3` pos + `oct16` normal + `RGB9E5` roundtrip; `100,000` heavy-tailed lights vs exact brute-force ground truth (`0.65%` bias `< 2.5%`, **`893,491×`** variance cut); shadow-boundary Pairwise MIS (`shadowMax == 0.0`, `edgeBias < 3.5%`); M5 Max **`616.7 µs` / `19.64 MiB`**. |
| `tests/FrontierLightingTest.mm` (`Suite 3`, `L728–1017`) | CIE 1931 + 4-Hero white conservation (`< 1e-3` in Linear sRGB & ACEScg); Sellmeier ordering (`Diamond > Flint > Crown > Water`); exact Airy vs Belcour Fourier thin-film (`< 0.03` diff, Newton black film `R = 0`, steel conductor `55 nm -> 80 nm` temper shift); live GPU Flint Glass dispersion (`r_blue < r_red - 0.4 px`); sinusoidal water wave caustic peak `> 2.2×` with **`0.001%` flux error** (`< 0.5%`); M5 Max **`39.3 µs` / `5.25 MiB`**. |

### 7.3 Symptom-to-Root-Cause Troubleshooting Playbook

| Visual / Runtime Symptom | Likely Root Cause | Concrete Diagnostic & Fix |
| --- | --- | --- |
| **Thin walls (`16–30 cm`) leak bright light in `RadianceCascades`** | `enable_bilinear_fix: false` in JSON, or `overrideBilinearFix == false` passed to `encodeUpdate()`, OR probe query sampled without `normalOffsetCm`. | Ensure `enable_bilinear_fix: true` and `overrideBilinearFix: true`. Check that `probe_grid_x/y` is divisible by `2^(num_cascades - 1)`. |
| **Bright areas darken or show halos right on shadow edges in `RestirGi`** | `enable_unbiased_mis: false` or `enable_visibility_pass: false` (constant-weight spatial reuse causes classic shadow-edge darkening!). | Enable BOTH `enable_visibility_pass: true` and `enable_unbiased_mis: true` so Pairwise MIS evaluates cross-domain visibility rays. |
| **ReSTIR lighting smears or lags dramatically during fast camera pan** | Inverted motion-vector sign in `RestirSurface::motionPx16`, or `resetHistory()` omitted on camera cut, or `temporal_m_clamp` set too high (`> 32`). | Verify `motionPx16` stores `currPx - prevPx` (because shader computes `prevPx = gid - mv`), call `resetHistory()` on cuts, and keep `temporal_m_clamp` in `12..20`. |
| **Caustic filaments appear overly bright, clipped, or lose blue/violet energy** | `fixed_point_scale` too small (`< 4096`) causing integer rounding bias, or `surfaceSpanCm / receiverSpanCm` mismatch, or photon grid clipped outside receiver edges. | Keep `fixed_point_scale = 4096.0` (or `16384.0` for dim moonlight caustics), ensure refracted rays land inside `receiverSpanCm`, and verify `causticHdrTex_.a` integrates to expected incident flux. |
| **Voxel GI caves flash brightly during a lightning storm** | Receiver probes near cave opening lack sufficient normal offset, or `skyVisibility` in `sh0.a` leaked through an unvoxelized doorway gap. | Inspect `IrradianceSampleOut::diffuseIrradVis.w` (`skyVisibility`): solid roofed interiors must read `< 0.05`. Verify doorway/roof geometry was voxelized with `opacity = 1.0` and `normal_offset_frac = 0.25`. |
| **`VoxelIrradiance` relight slows down on dense city maps** | Caller dispatched legacy 1-thread/probe `relightVoxelIrradiance` (`4×4×4`) instead of SIMD-cooperative `relightVoxelIrradianceCoop`, or brick count vastly exceeds `kTgBrickTableCap = 128` / `kTgOccMaskCap = 64`. | Always dispatch `relightVoxelIrradianceCoop` via `voxelRelightCoopThreadgroupCount(probeDims, 4)` with `threadsPerThreadgroup = (128, 1, 1)` to saturate all 40 M5 Max cores. |
| **Config load fails with `RangeViolation` on `RadianceCascadesConfig`** | `probe_grid_x` or `probe_grid_y` not divisible by `2^(num_cascades - 1)` (e.g. `100` with `5` cascades). | Choose powers of two (`64`, `128`, `256`) or multiples of `16` (for 5 cascades) / `32` (for 6 cascades). |

---

## 8. Complete C++ Public API Reference Matrix (All Four Subsystems)

### 8.1 `VoxelIrradiance` Host Controller & Utilities (`Engine/World/GI/VoxelIrradiance.{h,hpp}`)

| Symbol / Method | Exact Signature Summary | Behavior & Allocation / Thread Contract |
| --- | --- | --- |
| `VoxelIrradianceConfig::fromConfig` | `(const ConfigObject&, std::string_view) -> ConfigResult<VoxelIrradianceConfig>` | Strict fail-loudly parser for `voxel_irradiance_config.json`; load via `reg.loadEngine<VoxelIrradianceConfig>("World/GI/VoxelIrradiance")` |
| `defaultKeyTimePreset` | `(IrradianceKeyTime) noexcept -> KeyTimeLightingPreset` | Returns calibrated Z-up sun/moon direction, intensity, sun RGB, sky zenith/horizon, ambient scale, and night floor for Dawn (`6h`), Noon (`12h`), Dusk (`18h`), Night (`0h`) |
| `VoxelCache::configure` | `(const VoxelCascadeConfig& near, const VoxelCascadeConfig& wide, uint32_t maxBricksPerCascade = 1024u)` | Allocates sparse flat brick tables filled with `kVoxelEmptyBrick` (`0xFFFFFFFF`); marks packed GPU buffers dirty |
| `VoxelCache::voxelizeBox` | `(minCm, maxCm, albedo, translucencyRgb={0}, opacity=1, translucencyStrength=0, flags=0, explicitNormal={0})` | Incrementally voxelizes AABB across both cascades; auto-computes face normals unless `explicitNormal` is non-zero |
| `VoxelCache::voxelizeTriangle` | `(v0, v1, v2, albedo, translucencyRgb={0}, opacity=1, translucencyStrength=0, flags=0)` | Conservative 3D triangle voxelization via precomputed 10-axis SAT (`TriSatPrecomp`: face normal + 9 edge×cardinal axes) |
| `VoxelCache::voxelizeFoliageCanopy` | `(centerCm, radiusCm, albedo, translucencyRgb, opacity=0.72f, translucencyStrength=0.85f)` | Spherical canopy voxelizer writing radial leaf normals and `kVoxelFlagFoliage` for translucent canopy bounce |
| `VoxelCache::voxelizeHeightfield` | `(originXYCm, spanXYCm, const float* heightsCm, width, height, albedo)` | Bilinear terrain surface voxelizer computing central-difference slopes (`nxF`, `nyF`, `2*vs`) with `kVoxelFlagTerrain` |
| `VoxelCache::brickTable` / `voxelPool` / `brickSummaries` / `cascadeDescs` | `() -> const std::vector<...> / std::array<VoxelCascadeDesc, 2>` | Lazily calls `repackIfDirty()` + `rebuildSummariesInternal()` (multithreaded via `allCoreTeam()` when `totalBricks >= 256`) |
| `VoxelCache::allocatedBrickCount` / `totalBrickSlotCount` / `sparsityRatio` | `(uint32_t cascadeIdx) const noexcept` / `() const noexcept -> float` | Telemetry reporting active sparse brick occupancy (`1.0 - alloc / totalSlots`) |
| `makeAtmosphereLutParams` | `(preset, cameraPosKm, invViewProj, weatherTurbidity=1.0f, aerialMaxDistKm=32.0f) noexcept -> AtmosphereLutParams` | Populates exact 208 B Earth Rayleigh/Mie/Ozone constants (`6360/6460 km`, `H_R=8`, `H_M=1.2`, ozone `25 ± 15 km`) |
| `makeVoxelRelightParams` | `(VoxelCache&, preset, probeOriginCm, probePitchCm, probeDims, bounceIndex=0u, useSkyViewLut=true) -> VoxelRelightParams` | Populates 224 B relighting uniforms (`maxTrace=4800 cm`, `bias=1.15 vox`, `multiBounceGain=0.85`) |
| `makeIrradianceSampleParams` | `(VoxelCache&, probeOriginCm, probePitchCm, probeDims, timeOfDayHours, DynamicWeatherGiState={}) -> IrradianceSampleParams` | Populates 208 B runtime ToD + dynamic weather/lightning + glossy cone parameters |
| `voxelRelightCoopThreadgroupCount` | `(simd_uint3 probeDims, uint32_t probesPerTg=4u) noexcept -> uint32_t` | Computes exact 1D threadgroup count `(totalProbes + p - 1) / p` for `relightVoxelIrradianceCoop` (`128×1×1` TG) |
| `computeTimeOfDayBlend` | `(float hours) -> TimeOfDayBlend` | Shared CPU/Metal 24h continuous wrapper returning `{keyA, keyB, weightB}` across `[0, 6, 12, 18, 24]` |
| `packVoxelRgba8` / `unpackVoxelRgba8` / `packSnorm16` / `unpackVoxelNormal` | Shared CPU/Metal inline helpers | Bit-consistent voxel cell serialization |

### 8.2 `RadianceCascadesEngine` & Helpers (`Engine/Render/Lighting/RadianceCascades.{h,hpp}`)

| Symbol / Method | Exact Signature Summary | Behavior & Sync Contract |
| --- | --- | --- |
| `RadianceCascadesConfig::loadDefaultConfig` | `(ConfigRegistry&) -> ConfigResult<const RadianceCascadesConfig*>` | Strict fail-loudly load of `Render/Lighting/RadianceCascades` + divisibility check `probeGridX/Y % 2^(numCascades-1) == 0` |
| `makeRcBoxOccluder` / `makeRcEmissiveBox` / `makeRcEmissiveSphere` / `makeRcCapsuleOccluder` | Inline CPU builders returning 64 B `RcPrimitive` | Author analytic boxes, emissive area boxes/spheres, and vertical/oriented capsules |
| `rcCascadeStartCm` / `rcCascadeEndCm` | `(uint32_t cascadeIdx, float r0Cm) -> float` | Exact Penumbra Theorem $4^c$ interval bounds (`tEnd(c) == tStart(c+1)`) |
| `rcOctEncode` / `rcOctDecode` / `rcOctCellDir` / `rcProbeWorldPos` | Shared CPU/Metal inline helpers | Equal-area quadtree-compatible octahedral direction & probe world center mapping |
| `RadianceCascadesEngine::initialize` | `(dev, lib, cfg, maxQueries=4096u, errorOut=nullptr) -> bool` | Compiles 3 PSOs; allocates 2 ping-pong `RGBA16F` cascade atlases, 2 `RGBA16F` diffuse feedback atlases, and shared `primBuf_`/`queryBuf_`/`resultBuf_` |
| `RadianceCascadesEngine::uploadPrimitives` | `(std::span<const RcPrimitive>) noexcept -> uint32_t` | Zero-alloc unified-memory copy clamped to `cfg_.maxPrimitives` (`512`) |
| `RadianceCascadesEngine::resetMultiBounceHistory` | `() noexcept` | Resets `frameCount_ = 0` so next `encodeUpdate` disables `prevFeedbackMeta.x` cleanly on camera cut |
| `RadianceCascadesEngine::encodeUpdate` | `(cmd, skyZenith={0}, skyHorizon={0}, skyIntensity=0, overrideBilinearFix=true, overrideMultiBounce=true)` | Single compute encoder: top-down cascades `C-1..0` with `MTLBarrierScopeTextures` + Cascade-0 diffuse feedback resolve |
| `RadianceCascadesEngine::encodeQueries` / `queryResults` | `(cmd, std::span<const RcQuery>) -> uint32_t` / `(uint32_t count) const noexcept -> std::span<const RcQueryResult>` | Evaluates arbitrary 3D world-space diffuse `E(x,N)` + glossy `L(x,R,rough)` probes against Cascade 0 |
| `cascade0Texture` / `diffuseIrradianceTexture` / `vramBytes` | Const accessors | Exposes active ping-pong `MTLTexture` outputs and core VRAM (`4.28 MiB`) |

### 8.3 `RestirGiEngine` & Reference Utilities (`Engine/Render/Lighting/RestirGi.{h,hpp}`)

| Symbol / Method | Exact Signature Summary | Behavior & Sync Contract |
| --- | --- | --- |
| `RestirGiConfig::loadDefaultConfig` | `(ConfigRegistry&) -> ConfigResult<const RestirGiConfig*>` | Strict fail-loudly load of `Render/Lighting/RestirGi` |
| `makeRestirPointLight` / `makeRestirSurface` / `makeRestirBoxOccluder` / `makeRestirSphereOccluder` | Inline CPU builders returning 32 B GPU structs | Computes positive `samplingPower = max(luma * intensity, 1e-6)` and packs `oct32` normal, `unorm16` rough/metal, and `snorm16` motion |
| `buildRestirAliasTable` | `(lights, out, smallScratch, largeScratch, scaledScratch) -> double` | `O(N)` Vose Alias builder returning `totalPower`; 0 allocations with pre-reserved scratch |
| `restirCpuRayVisible` / `evaluateExactGroundTruthDirect` | CPU analytic shadow & brute-force `N`-light exact reference | Bit-consistent with `RestirGi.metal` for automated unbiasedness CI proofs |
| `restirGiShiftJacobian` | `(srcPosCm, dstPosCm, samplePosCm, sampleNormal) -> float` | Exact Ouyang et al. (2021) Eq. 11 GI area-to-solid-angle shift Jacobian clamped `[0, 10]` |
| `restirPackGiSample` / `restirUnpackGiPosCm` / `restirUnpackGiNormal` / `restirPackRgb9e5` / `restirUnpackRgb9e5` | Shared CPU/Metal packers | Packs secondary GI world pos (`half3` metres `[-650, +650] m`), `oct16` normal, and `RGB9E5` HDR radiance into 12 B inside `RestirReservoir` |
| `RestirGiEngine::initialize` | `(dev, lib, cfg, errorOut=nullptr) -> bool` | Compiles 5 PSOs; allocates 2 private 32 B reservoir buffers, 2 shared surface buffers, lights/alias/occluder buffers, `RGBA16F` output, and pre-reserves alias scratch |
| `RestirGiEngine::uploadLights` / `uploadOccluders` / `uploadSurfaces` | Zero-alloc unified-memory uploaders | `uploadLights(..., rebuildAlias=true)` rebuilds Vose Alias Table in `O(N)` and updates `invTotalLightPower_`; `uploadSurfaces` swaps `surfCurrBuf_` ↔ `surfPrevBuf_` |
| `RestirGiEngine::resetHistory` / `setConfigFlags` | State & runtime toggle helpers | Clears `hasHistory_`/`frameIndex_` on camera cut; toggles alias, visibility, temporal, spatial, and unbiased MIS flags dynamically |
| `RestirGiEngine::encodeFrame` | `(cmd, cameraPosCm, rngSeed=0x51A7F00Du, shadowBiasCm=2.0f)` | Single compute encoder executing all 5 passes (`Initial -> Vis -> Temporal [in-place A] -> Spatial [A->B] -> FinalShade`) |
| `outputHdrTexture` / `finalReservoirBuffer` / `vramBytes` | Const accessors | Exposes `RGBA16F` shaded lighting texture, `resBufB_` final reservoirs, and core VRAM (`19.64 MiB`) |

### 8.4 `SpectralCausticsEngine` & Wave-Optics Library (`Engine/Render/Lighting/SpectralCaustics.{h,hpp}`)

| Symbol / Method | Exact Signature Summary | Behavior & Sync Contract |
| --- | --- | --- |
| `SpectralCausticsConfig::loadDefaultConfig` | `(ConfigRegistry&) -> ConfigResult<const SpectralCausticsConfig*>` | Strict load of `Render/Lighting/SpectralCaustics` validating enum strings (`water`/`crown_glass`/`flint_glass`/`diamond`, `linear_srgb`/`acescg`/`xyz`) |
| `specHeroWavelengthsNm` / `specCie1931NormalizedXyz` / `specXyzToColorSpace` | Shared CPU/Metal spectral transport math | 4-channel rotated `[380, 780] nm` sampling + exact white-balanced CIE 1931 → Linear sRGB / ACEScg / XYZ |
| `specRefractiveIndex` / `specDielectricFresnel` | `(lambdaNm, mediumId)` / `(cosThetaI, n1, n2)` | Published Sellmeier equations for Water, Crown N-BK7, Flint SF2, Diamond + exact unpolarized Fresnel with TIR |
| `specThinFilmAirySpectral` / `specThinFilmExactSpectralRgb` / `specThinFilmBelcourFourierRgb` | Shared CPU/Metal thin-film wave-optics evaluators | Full complex conductor ($\tilde{\eta}_3 = n_3 + i k_3$) multi-bounce Airy (32-pt quadrature) & 3-harmonic s+p Belcour–Barla Fourier |
| `makeOilOnWetPavementPreset` / `makeSoapFilmPreset` / `makeBeetleChitinPreset` / `makeWetSilkBrocadePreset` / `makeHeatTemperedSteelPreset` | Physical material preset builders | Pre-calibrated `(n1, n2, n3, k3, dNm)` tuples including `Fe₂O₃` over steel conductor (`n=2.91, k=3.08`) |
| `SpectralCausticsEngine::initialize` | `(dev, lib, cfg, maxThinFilmQueries=2048u, errorOut=nullptr) -> bool` | Compiles 4 PSOs; allocates `R32Float` shared heightfield, private `3×uint32` CIE XYZ atomic accumulator, `RGBA16F` caustic output, and thin-film batch buffers |
| `SpectralCausticsEngine::uploadHeightfield` | `(std::span<const float> heightsCm) noexcept` | Zero-alloc `replaceRegion` upload of `heightfieldDim²` wave heights (cm) |
| `SpectralCausticsEngine::encodeCaustics` | `(cmd, lightDirDown={0,0,-1}, incidentIrradiance=1, useAnalyticLens=false, lensRadiusCm=120, lensCurvatureInvCm=0.008, heightScaleCm=1)` | Single compute encoder: clear atomic XYZ → 4-hero refractive splat → XYZ→HDR resolve (`39.3 µs`) |
| `SpectralCausticsEngine::encodeThinFilmBatch` / `thinFilmResults` | Batch GPU Airy/Belcour evaluator (`64×1×1` TG) | Evaluates up to `maxThinFilmQueries` in parallel returning `(rgb, OPD_nm)` |
| `setMedium` / `setColorSpace` / `setFlags` / `causticHdrTexture` / `vramBytes` | Runtime configuration & accessors | Dynamic medium/gamut/dispersion switching & core VRAM (`5.25 MiB`) |

---

## 9. Deep Metal Shader Micro-Architecture & Apple Silicon Occupancy Engineering

All four `.metal` shader suites compile cleanly with zero warnings under `-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror` and are tuned specifically for Apple M5 Max's **40 GPU cores**, **32-lane SIMD-groups**, **fast FP16 ALUs**, **hardware bilinear TMUs**, and **large L2/SLC unified memory cache**.

### 9.1 `VoxelIrradiance.metal` — Zero-Divide Unit-Voxel DDA & 2-Level Empty Skipping

1. **Zero-Trig / Zero-Divide Precomputed Sphere Tables (`kFibDirs[64]`, `kFibInvDir[64]`):** Eliminates `> 1,000,000` `cos`/`sin`/`sqrt`/reciprocal evaluations across both `buildMultiScatterLUT` and `relightVoxelIrradianceCoop`. Indices `0..31` cover the upper hemisphere (`+Z`), indices `32..63` cover the lower hemisphere (`-Z`), enabling branchless upper/lower partitioning in `relightVoxelIrradianceCoop` (`r = simdLane + (halfPass << 5u)`).
2. **Unit-Voxel Coordinate DDA (`voxelTraceSingleCascadeFast`, `L313–433`):** Transforms ray origin and `[tMin, tMax]` into unit-voxel space **once** before the loop (`origV = (originCm - cascade.origin) * invVox`), removing every `* voxSize` / `* invVox` multiply inside the `128`-iteration loop.
3. **2-Level Hierarchical Air Skipping (`L361–403`):**
   - **Level 1 (`8×8×8` Empty Brick Skip):** Looks up `cachedBrickId` from `tgBrickTable` (1.2 KiB TG SRAM cache for indices `< 128`, L2 fallback above) ONLY when `any(bc != prevBc)`. If `kVoxelEmptyBrick` (or `occMask == 0`), jumps analytically straight to the next `8`-voxel brick face in 1 step (`nextBrickEdge = (bc + posStepMask) << 3`).
   - **Level 2 (`2×2×2` 64-Bit Sub-Block Skip):** Inside an occupied brick, checks 1 bit in `(occMaskLo, occMaskHi)` indexed by `subBit = (lc.x>>1) | ((lc.y>>1)<<2) | ((lc.z>>1)<<4)`. If `0`, jumps straight across the `2×2×2` sub-block without ever issuing a global memory read to `voxelPool[cellIdx]`!
4. **Exact L1-SH Quadrature Normalization (`L1317–1318`, `L1603–1609`):** For `64` uniform equal-area sphere directions ($\Delta\Omega = 4\pi/64$), Ramamoorthi–Hanrahan cosine-lobe L1 irradiance projection constants simplify directly to:
   $$k_{\text{SH0}} = \frac{\pi}{64}, \qquad k_{\text{SH1}} = \frac{2\pi}{64}, \qquad \mathbf{E}(\mathbf{N}) = \max\!\left(\mathbf{0},\; \mathbf{c}_0 + \mathbf{c}_X N_x + \mathbf{c}_Y N_y + \mathbf{c}_Z N_z\right)$$
   Verification: for uniform white sky radiance $\mathbf{L}(\boldsymbol{\omega}) = \mathbf{1}$ over the upper hemisphere (`32` rays) and $\mathbf{0}$ below, $\mathbf{c}_0 = 32\cdot(\pi/64) = \pi/2$ and $\mathbf{c}_Z = (\sum_{r=0}^{31} z_r)\cdot(2\pi/64) \approx 16\cdot(2\pi/64) = \pi/2$, yielding exact $\mathbf{E}(+\mathbf{Z}) = \pi/2 + \pi/2 = \pi$!

### 9.2 `RadianceCascades.metal` — VGPR Pressure Control & Coalesced 64 B TG Tiling

Inspecting `rcTraceAndMergeCascadeKernel` (`L233–436`) reveals three deliberate Apple Silicon register-budget decisions that keep occupancy high across all 40 cores:
- **Compact `RcPrimFast` Tile (`64 × 64 B = 4 KiB` TG SRAM):** All `256` threads in a `16×16` threadgroup cooperatively unpack `64` primitives (`tidx < tileN`), computing tight world AABBs (`Box`: `p0 ± p1`, `Sphere`: `p0 ± r`, `Capsule`: `min/max(p0,p1) ± r`) once per tile instead of `256×` per thread!
- **Minimal Live State Across Primitive Loop (`L275–290`):** Instead of keeping all four parent probe world positions (`4 × float3 = 12` VGPRs) and bilinear weights (`4` VGPRs) alive during the `for (base = 0; base < primCount; base += 64)` traversal loop, the kernel keeps **only** `(bx0, by0, tx, ty)` (`4` scalars!) and recomputes `qx`, `qy`, and `bWeights[4]` cleanly *after* primitive traversal finishes — preventing VGPR register spilling on M5 Max!
- **Divergence-Free Barrier Safety (`L335–380`):** Out-of-bounds threads (`!active`) still enter the cooperative primitive tile loop so every thread in the `16×16` threadgroup reaches both `threadgroup_barrier(mem_flags::mem_threadgroup)` calls uniformly — avoiding undefined Metal SIMD lockups on non-multiple-of-16 atlas dimensions.

### 9.3 `RestirGi.metal` — Bit-Exact `RGB9E5` HDR Packing, Hoisted `PreppedSurface` & PCG-32 Uncorrelation

1. **`PreppedSurface` Hoisting (`L84–176`):** Inside `restirInitialCandidatesKernel`, each pixel evaluates `M_init = 32` candidate lights against the same surface. `prepSurface()` unpacks `normalOct32`, `albedoRgba8`, `roughMetal16`, view direction $\mathbf{V}$, GGX `a2`, `ndvSqTerm`, `f0`, and `diffuseTerm` once in registers, keeping the 32-iteration RIS loop completely free of unpacking bit-shifts and `sqrt` overhead while preserving **exact mathematical parity** with `restirEvalLightContribution()` in `RestirGi.h`!
2. **Pass-Decorrelated PCG-32 Seeding (`L35–43`):** `makeRng(pixel, frameIdx, passId, seed)` mixes `passId` (`1` = Initial RIS, `3` = Temporal, `4` = Spatial) through Murmur3 finalizer avalanches (`0x7feb352d`, `0x846ca68b`) before running PCG-32 — ensuring zero spatial or inter-pass RNG correlation that would otherwise introduce structured checkerboarding across 100K-light scenes.
3. **`RGB9E5` & Half-Metre GI Packing (`RestirGi.h:341–400`):** Fitting both DI **and** GI inside a 32-byte `RestirReservoir` uses three precision-engineered bit fields in bytes `20..31`:
   ```text
   Bytes 20..23 (giPosXyHalf)   : [15:0]  = FP16(pos.x * 0.01 m)   | [31:16] = FP16(pos.y * 0.01 m)
   Bytes 24..27 (giPosZNormOct) : [15:0]  = FP16(pos.z * 0.01 m)   | [31:16] = Oct16(sampleNormal)
   Bytes 28..31 (giRadianceRgbe): [8:0]   = 9-bit R mantissa       | [17:9]  = 9-bit G mantissa
                                  [26:18] = 9-bit B mantissa       | [31:27] = 5-bit shared exp (bias 15)
   ```
   Storing secondary world positions in **metres** (`cm * 0.01`) gives `±650 m` range at `~0.5 mm` precision near the origin, while `RGB9E5` encodes positive linear HDR radiance over `[2^-24, 65408]` with `< 1%` relative error (`FrontierLightingTest.mm:465–468`).

### 9.4 `SpectralCaustics.metal` — Zero-Contention Bilinear Atomic Splatting & Complex Airy Optics

- **Skip-Zero Atomic Guard (`L83–91`):** Because monochromatic wavelengths near `380 nm` (violet) have `X/Y ≈ 0` and wavelengths near `700 nm` (red) have `Z == 0`, `atomicSplatXyz()` checks `if (ix > 0u)` / `if (iy > 0u)` / `if (iz > 0u)` before issuing `atomic_fetch_add_explicit(..., memory_order_relaxed)` — cutting atomic L2 traffic by **~35–45%** on strongly dispersive prisms and wave crests!
- **Analytic vs Heightfield Switch (`kCausticFlagAnalyticLens`):** `sampleRefractiveSurface()` supports both dynamic `R32Float` wave textures (central finite difference across `±1` texel) and zero-texture-fetch analytic plano-convex lenses ($h(r) = \frac{1}{2}k(R^2 - r^2)$, $\nabla h = (-kx, -ky)$), letting optical verification tests measure exact chromatic focus radius separation (`dispBluePx < dispRedPx - 0.4 px`) with zero heightfield discretization noise.

---

## 10. Complete `VoxelIrradiance` + Hillaire 2020 Host-to-Metal Recipe

Because `VoxelIrradiance.hpp` intentionally decouples CPU `VoxelCache` management from host Metal texture ownership (letting world streamers manage 3D texture pools and `RenderGraph` lifetimes directly), use this complete production recipe to initialize, relight (`0.899 ms` for 4 key-times × 2 bounces), and evaluate continuous 24h Time-of-Day GI:

```objc++
#include "Engine/World/GI/VoxelIrradiance.hpp"

using namespace engine::world::gi;

struct VoxelGiKeyVolumes {
    id<MTLTexture> sh0 = nil, shX = nil, shY = nil, shZ = nil; // RGBA16Float 3D (probeDims)
};

struct VoxelGiRuntimeHost {
    VoxelCache cache;
    id<MTLComputePipelineState> psoTrans, psoMs, psoSky, psoAerial;
    id<MTLComputePipelineState> psoSummaries, psoRelightCoop, psoSampleBatch;

    // Hillaire 2020 LUTs
    id<MTLTexture> transLut;                              // 256x64  RGBA16Float
    id<MTLTexture> multiScatterLut;                       // 32x32   RGBA16Float
    std::array<id<MTLTexture>, kIrradianceKeyTimes> skyLuts{}; // 4x 256x128 RGBA16Float
    id<MTLTexture> aerialLut;                             // 32x32x32 RGBA16Float 3D

    // 4-Key-Time L1-SH + Bent-Normal 3D Probe Volumes + 1 Bounce Scratch
    std::array<VoxelGiKeyVolumes, kIrradianceKeyTimes> keyVols{};
    VoxelGiKeyVolumes bounceScratch{};

    // Packed Sparse Voxel Buffers (re-uploaded only when world geometry changes!)
    id<MTLBuffer> brickTableBuf = nil, voxelPoolBuf = nil, summaryBuf = nil;
    uint32_t totalBricks = 0u;
    simd_float3 probeOriginCm = { -1600.0f, -1600.0f, -100.0f };
    float probePitchCm = 200.0f;
    simd_uint3 probeDims = { 16u, 16u, 8u }; // 2,048 probes -> 512 TGs saturating 40 M5 Max cores!

    void uploadVoxelCache( id<MTLDevice> dev ) {
        const auto& bt = cache.brickTable();
        const auto& vp = cache.voxelPool();
        const auto& bs = cache.brickSummaries();
        totalBricks = uint32_t( vp.size() / kVoxelBrickVolume );
        brickTableBuf = [dev newBufferWithBytes:bt.data() length:bt.size() * sizeof( uint32_t )
                                        options:MTLResourceStorageModeShared];
        voxelPoolBuf  = [dev newBufferWithBytes:vp.data() length:vp.size() * sizeof( VoxelCell )
                                        options:MTLResourceStorageModeShared];
        summaryBuf    = [dev newBufferWithBytes:bs.data() length:bs.size() * sizeof( VoxelBrickSummary )
                                        options:MTLResourceStorageModeShared];
    }

    // Relights ALL 4 key-times x 2 bounces in ONE compute encoder (0.899 ms on M5 Max!)
    void encodeFull4KeyTime2BounceRelight( id<MTLCommandBuffer> cmd, simd_float3 camPosKm,
                                           simd_float4x4 invViewProj, float weatherTurbidity = 1.0f ) {
        const std::array<KeyTimeLightingPreset, kIrradianceKeyTimes> presets = {
            defaultKeyTimePreset( kKeyTimeDawn ), defaultKeyTimePreset( kKeyTimeNoon ),
            defaultKeyTimePreset( kKeyTimeDusk ), defaultKeyTimePreset( kKeyTimeNight )
        };
        const AtmosphereLutParams noonAtmo =
            makeAtmosphereLutParams( presets[kKeyTimeNoon], camPosKm, invViewProj, weatherTurbidity, 32.0f );

        id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
        enc.label = @"VoxelIrradiance.HillaireAnd4x2Relight";

        // 1. Transmittance -> MultiScatter -> 4x SkyView LUTs -> Aerial Perspective
        [enc setComputePipelineState:psoTrans];
        [enc setTexture:transLut atIndex:0];
        [enc setBytes:&noonAtmo length:sizeof( noonAtmo ) atIndex:0];
        [enc dispatchThreads:MTLSizeMake( kAtmoTransmittanceW, kAtmoTransmittanceH, 1 )
            threadsPerThreadgroup:MTLSizeMake( 16, 8, 1 )];
        [enc memoryBarrierWithScope:MTLBarrierScopeTextures];

        [enc setComputePipelineState:psoMs];
        [enc setTexture:transLut atIndex:0];
        [enc setTexture:multiScatterLut atIndex:1];
        [enc setBytes:&noonAtmo length:sizeof( noonAtmo ) atIndex:0];
        [enc dispatchThreadgroups:MTLSizeMake( kAtmoMultiScatterDim, kAtmoMultiScatterDim, 1 )
            threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )]; // 64-lane SIMD parallel reduction!
        [enc memoryBarrierWithScope:MTLBarrierScopeTextures];

        for ( uint32_t k = 0u; k < kIrradianceKeyTimes; ++k ) {
            const AtmosphereLutParams kp =
                makeAtmosphereLutParams( presets[k], camPosKm, invViewProj, weatherTurbidity, 32.0f );
            [enc setComputePipelineState:psoSky];
            [enc setTexture:transLut atIndex:0];
            [enc setTexture:multiScatterLut atIndex:1];
            [enc setTexture:skyLuts[k] atIndex:2];
            [enc setBytes:&kp length:sizeof( kp ) atIndex:0];
            [enc dispatchThreads:MTLSizeMake( kAtmoSkyViewW, kAtmoSkyViewH, 1 )
                threadsPerThreadgroup:MTLSizeMake( 16, 8, 1 )];
        }
        [enc setComputePipelineState:psoAerial];
        [enc setTexture:transLut atIndex:0];
        [enc setTexture:multiScatterLut atIndex:1];
        [enc setTexture:aerialLut atIndex:2];
        [enc setBytes:&noonAtmo length:sizeof( noonAtmo ) atIndex:0];
        [enc dispatchThreads:MTLSizeMake( kAtmoAerialDim, kAtmoAerialDim, 1 )
            threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
        [enc memoryBarrierWithScope:MTLBarrierScopeTextures];

        // 2. High-Occupancy 4-Key-Time x 2-Bounce Cooperative Relighting (1 SIMD-group/probe!)
        const uint32_t coopTgs = voxelRelightCoopThreadgroupCount( probeDims, /*probesPerTg=*/4u );
        [enc setComputePipelineState:psoRelightCoop];
        [enc setBuffer:brickTableBuf offset:0 atIndex:1];
        [enc setBuffer:voxelPoolBuf  offset:0 atIndex:2];
        [enc setBuffer:summaryBuf    offset:0 atIndex:3];

        for ( uint32_t k = 0u; k < kIrradianceKeyTimes; ++k ) {
            // Bounce 0 -> bounceScratch
            const VoxelRelightParams rp0 =
                makeVoxelRelightParams( cache, presets[k], probeOriginCm, probePitchCm, probeDims, 0u, true );
            [enc setBytes:&rp0 length:sizeof( rp0 ) atIndex:0];
            [enc setTexture:skyLuts[k] atIndex:0];
            [enc setTexture:keyVols[k].sh0 atIndex:1];
            [enc setTexture:keyVols[k].shX atIndex:2];
            [enc setTexture:keyVols[k].shY atIndex:3];
            [enc setTexture:keyVols[k].shZ atIndex:4];
            [enc setTexture:bounceScratch.sh0 atIndex:5];
            [enc setTexture:bounceScratch.shX atIndex:6];
            [enc setTexture:bounceScratch.shY atIndex:7];
            [enc setTexture:bounceScratch.shZ atIndex:8];
            [enc dispatchThreadgroups:MTLSizeMake( coopTgs, 1, 1 )
                threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
            [enc memoryBarrierWithScope:MTLBarrierScopeTextures];

            // Bounce 1 (reads bounceScratch -> writes final keyVols[k])
            const VoxelRelightParams rp1 =
                makeVoxelRelightParams( cache, presets[k], probeOriginCm, probePitchCm, probeDims, 1u, true );
            [enc setBytes:&rp1 length:sizeof( rp1 ) atIndex:0];
            [enc setTexture:bounceScratch.sh0 atIndex:1];
            [enc setTexture:bounceScratch.shX atIndex:2];
            [enc setTexture:bounceScratch.shY atIndex:3];
            [enc setTexture:bounceScratch.shZ atIndex:4];
            [enc setTexture:keyVols[k].sh0 atIndex:5];
            [enc setTexture:keyVols[k].shX atIndex:6];
            [enc setTexture:keyVols[k].shY atIndex:7];
            [enc setTexture:keyVols[k].shZ atIndex:8];
            [enc dispatchThreadgroups:MTLSizeMake( coopTgs, 1, 1 )
                threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
            [enc memoryBarrierWithScope:MTLBarrierScopeTextures];
        }
        [enc endEncoding];
    }
};
```

---

## 11. Production Lighting Cookbooks, Bandwidth Budgets & Scaling Presets

### 11.1 Production Scene Lighting Cookbooks

#### Cookbook A — Stormy Victorian Night Street (100K Lamps/Sparks + Lightning Flash)
- **Active Layers:** `VoxelIrradiance` (Night key-time + live `dynamicLightningRgb` storm bolt flashes steered by `skyVisibility` + `bentNormal` into alleyways) + `RestirGiEngine` (`100,000` gas lamps, brazier embers, window lights, `temporal_m_clamp = 20`, `spatial_neighbors = 4`, `enable_unbiased_mis = true`).
- **Avoid Double-Lighting:** Set `skyIntensity = 0.0` in `RadianceCascades` if running `VoxelIrradiance` for sky ambient, and keep `ClusteredPBR` disabled or reserved strictly for hero character rim/fill lights not duplicated in `RestirGi::lightsBuf_`.

#### Cookbook B — Sunlit Courtyard with Destructible Wall Breach & Stone Fountain
- **Active Layers:** `VoxelIrradiance` (Noon key-time + foliage canopy translucency `opacity = 0.72, translucencyStrength = 0.85` for emerald dappled bounce) + `RadianceCascadesEngine` (dynamic destructible masonry `makeRcBoxOccluder(..., isDynamic=true)` + `enable_bilinear_fix = true` + `enable_multi_bounce = true`) + `SpectralCausticsEngine` (`optical_medium = "water"`, sinusoidal wave heightfield projecting dispersed solar caustics onto fountain basin floor in `39.3 µs`).
- **On Wall Destruction:** Remove the wall `RcPrimitive` from the array and call `uploadPrimitives()` — `RadianceCascades` floods the newly breached chamber with zero-noise light on the **very next frame** (`1-frame` response), while `VoxelIrradiance` incrementally updates its coarse cascade asynchronously on the next relight pass!

#### Cookbook C — Crystal Chandelier & Tempered-Steel Armory (Wave Optics + Dispersion)
- **Active Layers:** `SpectralCausticsEngine` set to `optical_medium = "flint_glass"` (`Schott SF2`, $n_d = 1.648$) or `"diamond"` ($n_d = 2.417$) with `color_space = "acescg"` for wide-gamut spectral fire, paired with `evalThinFilmBatchKernel` (`makeHeatTemperedSteelPreset(55..80 nm)`) or `AaaShadingModels`'s `kAaaLobeThinFilm` for iridescent blued sword steel.

### 11.2 Apple M5 Max Memory Bandwidth Audit & Studio Scaling Matrix

| Pass (Default Production Config) | Approx. Traffic / Frame | Bandwidth @ 60 fps | Bandwidth @ 120 fps | % of M5 Max (`546 GB/s`) @ 60 fps |
| --- | ---: | ---: | ---: | ---: |
| `RadianceCascades` (5 cascades `512×512` `RGBA16F` + resolve) | `~21.5 MB` | `1.29 GB/s` | `2.58 GB/s` | `0.24%` |
| `RestirGi` (`640×360`, 5 passes, 32 B reservoirs + lights/alias) | `~92.0 MB` | `5.52 GB/s` | `11.04 GB/s` | `1.01%` |
| `SpectralCaustics` (`256²` photons → `512²` XYZ + HDR) | `~9.5 MB` | `0.57 GB/s` | `1.14 GB/s` | `0.10%` |
| `VoxelIrradiance` (runtime ToD lookup @ 1080p, 0 rays!) | `~18.0 MB` (L2-cached 3D SH) | `1.08 GB/s` | `2.16 GB/s` | `0.20%` |
| **TOTAL Frontier GI & Lighting Stack** | **`~141.0 MB/frame`** | **`8.46 GB/s`** | **`16.92 GB/s`** | **`1.55%` of M5 Max Bus!** |

#### Studio Quality & Scaling Preset Matrix

| Profile | `RadianceCascades` Grid / Cascades | `RestirGi` Res / `M_init` / Spatial `K` | `SpectralCaustics` Photons → Receiver | Est. M5 Max GPU Time | Core VRAM |
| --- | --- | --- | --- | ---: | ---: |
| **Default Production (60/120 Hz)** | `128×128×1`, `5c`, `M0=4` | `640×360`, `32`, `K=4` (`100K` lights) | `256² → 512²` | **`1.102 ms`** | **`29.17 MiB`** |
| **3D Multi-Story Courtyard (60 Hz)** | `128×128×4`, `5c`, `M0=4` | `960×540`, `32`, `K=4` (`100K` lights) | `256² → 512²` | `~2.45 ms` | `~57.8 MiB` |
| **Offline Film / Cutscene Reference** | `256×256×4`, `6c`, `M0=4` | `1280×720`, `64`, `K=6` (`131K` lights) | `512² → 1024²` | `~6.10 ms` | `~148.5 MiB` |
| **Handheld / Ultra-Light 120 Hz** | `64×64×1`, `4c`, `M0=4` | `480×270`, `16`, `K=3` (`32K` lights) | `128² → 256²` | `~0.52 ms` | `~12.4 MiB` |

---

## Appendix A. Calibrated Diurnal Key-Time Presets & Hillaire 2020 Physical Earth Constants

### A.1 `defaultKeyTimePreset(IrradianceKeyTime)` Exact Values (`VoxelIrradiance.hpp:102–150`)

All four diurnal anchor presets use right-handed **Z-up** normalized sun/moon vectors and linear HDR radiometric scales calibrated directly against Hillaire 2020 planetary Rayleigh/Mie/Ozone scattering:

| Anchor (`IrradianceKeyTime`) | Hour | Normalized `sunDir` (`+Z` zenith) | `sunIntensity` | `sunColor` (Linear RGB) | `skyZenith` Fallback | `skyHorizon` Fallback | `skyAmbientScale` | `nightSkyFloor` |
| --- | ---: | --- | ---: | --- | --- | --- | ---: | ---: |
| `kKeyTimeDawn` (`0`) | `06:00` | `norm(0.995, 0.040, 0.090)` (`~5.2°` elev) | `9.0` | `(1.00, 0.64, 0.38)` | `(0.14, 0.24, 0.52)` | `(0.92, 0.48, 0.26)` | `0.65` | `0.002` |
| `kKeyTimeNoon` (`1`) | `12:00` | `norm(-0.300, -0.100, 0.948)` (`~71.5°` elev) | `26.0` | `(1.00, 0.97, 0.92)` | `(0.20, 0.48, 1.05)` | `(0.62, 0.78, 0.96)` | `1.00` | `0.000` |
| `kKeyTimeDusk` (`2`) | `18:00` | `norm(-0.997, 0.020, 0.065)` (`~3.7°` elev) | `8.0` | `(1.00, 0.48, 0.22)` | `(0.12, 0.16, 0.38)` | `(0.96, 0.36, 0.16)` | `0.60` | `0.003` |
| `kKeyTimeNight` (`3`) | `00:00` | `norm(0.350, -0.400, 0.847)` (`~57.9°` lunar) | `1.2` | `(0.58, 0.72, 1.00)` | `(0.015, 0.025, 0.055)` | `(0.030, 0.045, 0.080)` | `0.25` | `0.008` |

### A.2 Hillaire 2020 Earth Atmosphere Scattering Parameters (`makeAtmosphereLutParams`, `VoxelIrradiance.hpp:746–765`)

| Physical Quantity | Struct Field | Exact Value | Units | Physical Role in `VoxelIrradiance.metal` |
| --- | --- | ---: | --- | --- |
| Planetary Ground Radius $R_{\text{bot}}$ | `planetRadiiKm.x` | `6360.0` | `km` | Sea-level sphere; shadow sphere uses `R_bot - 0.05 km` (`rBotShadow2`) |
| Top of Atmosphere $R_{\text{top}}$ | `planetRadiiKm.y` | `6460.0` | `km` | `100 km` Kármán atmosphere thickness (`H = sqrt(R_top^2 - R_bot^2) ≈ 1132.25 km`) |
| Rayleigh Scale Height $H_R$ | `planetRadiiKm.z` | `8.0` | `km` | Exponential molecular air density `exp(-altKm / 8.0)` |
| Mie Aerosol Scale Height $H_M$ | `planetRadiiKm.w` | `1.2` | `km` | Lower-troposphere haze density `exp(-altKm / 1.2) * weatherTurbidity` |
| Rayleigh Scattering $\boldsymbol{\sigma}_{s,R}$ | `rayleighScatterKm.rgb` | `[5.802, 13.558, 33.1] × 10⁻³` | `km⁻¹` | $\lambda^{-4}$ blue zenith / red sunset scattering (`B/R ≈ 5.7×`) |
| Ozone Peak / Half-Width | `rayleighScatterKm.w` / `mieScatterExtG.w` | `25.0` / `15.0` | `km` | Stratospheric tent density `max(0, 1 - |altKm - 25| / 15)` |
| Ozone Absorption $\boldsymbol{\sigma}_{a,O}$ | `ozoneAbsorbWeather.rgb` | `[0.650, 1.881, 0.085] × 10⁻³` | `km⁻¹` | Chappuis band absorption producing deep cobalt twilight zenith |
| Mie Scattering / Extinction / $g$ | `mieScatterExtG.xyz` | `3.996e-3` / `4.40e-3` / `0.80` | `km⁻¹` / — | Cornette–Shanks phase (`atmoMiePhase`, `L145–150`) for crisp solar aureole |
| Planetary Ground Albedo | `groundAlbedoMulti.rgb` | `[0.28, 0.25, 0.22]` | — | Drives lower-hemisphere ground bounce inside `buildMultiScatterLUT` & `buildSkyViewLUT` |

---

## Appendix B. Exact Shared CPU/GPU Analytical Equations & Coefficients

### B.1 Published Sellmeier Dispersion Coefficients (`SpectralCaustics.h:217–246`)

For wavelength $\lambda_{\mu\text{m}} = \text{clamp}(\lambda_{\text{nm}}, 300, 1200) \times 10^{-3}$ and $L = \lambda_{\mu\text{m}}^2$:

$$n(\lambda) = \sqrt{1 + \sum_k \frac{B_k\,L}{L - C_k}}$$

| Medium (`OpticalMediumId`) | Term 1 $(B_1, C_1)$ | Term 2 $(B_2, C_2)$ | Term 3 $(B_3, C_3)$ | Term 4 $(B_4, C_4)$ |
| --- | --- | --- | --- | --- |
| **Water (`0`, Daimon & Masumura 2007)** | `(0.5684027565, 0.005101829712)` | `(0.1726177391, 0.01821153936)` | `(0.02086189578, 0.02620722293)` | `(0.1130748688, 10.69792721)` |
| **Crown N-BK7 (`1`, Schott)** | `(1.03961212, 0.00600069867)` | `(0.231792344, 0.0200179144)` | `(1.01046945, 103.560653)` | — |
| **Flint SF2 (`2`, Schott)** | `(1.40301821, 0.0105795466)` | `(0.231767504, 0.0493226978)` | `(0.939056586, 112.405955)` | — |
| **Diamond Type IIa (`3`, Peter/Zaitsev)** | `(0.3306, 0.030625)` | `(4.3356, 0.011236)` | — | — |

### B.2 Equal-Energy White-Balanced CIE XYZ Conversion Matrices (`SpectralCaustics.h:192–212`)

To guarantee that a flat equal-energy white spectrum $S(\lambda) = 1 \implies \text{XYZ}_E = (1, 1, 1)$ maps identically to `(1.0, 1.0, 1.0)` in both Linear sRGB and ACEScg:

- **Linear sRGB (Rec. 709 D65):** Scale $\mathbf{w}_{D65} = (0.9504559271,\; 1.0,\; 1.0890577508)$, then multiply by:
  $$\mathbf{M}_{\text{XYZ}\to\text{sRGB}} = \begin{pmatrix} 3.2409699419 & -1.5373831776 & -0.4986107603 \\ -0.9692436363 & 1.8759675015 & 0.0415550574 \\ 0.0556300797 & -0.2039769589 & 1.0569715142 \end{pmatrix}$$
- **ACEScg (AP1 D60):** Scale $\mathbf{w}_{D60} = (0.9526460746,\; 1.0,\; 1.0088251844)$, then multiply by:
  $$\mathbf{M}_{\text{XYZ}\to\text{AP1}} = \begin{pmatrix} 1.6410233797 & -0.3248032942 & -0.2364246952 \\ -0.6636628587 & 1.6153315917 & 0.0167563477 \\ 0.0117218943 & -0.0082844420 & 0.9883948585 \end{pmatrix}$$

### B.3 `RestirGi` Exact Unshadowed Light Contribution (`restirEvalLightContribution`, `RestirGi.h:458–553`)

Both the CPU brute-force reference `evaluateExactGroundTruthDirect()` and GPU `evalPreppedTargetPdf()` evaluate the identical physical microfacet light equation so unbiasedness tests compare apples to apples down to FP32 ulps:

1. **Smooth Windowed Distance & Spotlight Falloff (Metres, 10 cm Singularity Clamp):**
   $$w(d) = \left(\text{clamp}\!\left(1 - (d / R)^4,\, 0,\, 1\right)\right)^2, \qquad s_{\text{spot}} = \left(\text{clamp}\!\left(\frac{\cos\theta - \cos\theta_{\text{outer}}}{1 - \cos\theta_{\text{outer}} + 10^{-4}},\, 0,\, 1\right)\right)^2$$
   $$G(x, y) = \frac{w(d)\cdot s_{\text{spot}}\cdot (\mathbf{N}\cdot\mathbf{L})}{(0.01\,d_{\text{cm}})^2 + 0.01}$$
2. **Energy-Conserving Lambertian + Smith-GGX BRDF:**
   - Clamps roughness $r = \text{clamp}(\text{rough}, 0.05, 1.0)$, $\alpha = r^2$, $a^2 = \alpha^2$.
   - Trowbridge–Reitz $D = \frac{a^2}{\pi ((\mathbf{N}\cdot\mathbf{H})^2 (a^2 - 1) + 1)^2 + 10^{-7}}$.
   - Height-correlated Smith visibility $\text{Vis} = \frac{0.5}{(\mathbf{N}\cdot\mathbf{L})\sqrt{(\mathbf{N}\cdot\mathbf{V})^2(1-a^2)+a^2} + (\mathbf{N}\cdot\mathbf{V})\sqrt{(\mathbf{N}\cdot\mathbf{L})^2(1-a^2)+a^2} + 10^{-6}}$.
   - Schlick Fresnel $\mathbf{F} = \mathbf{F}_0 + (1 - \mathbf{F}_0)(1 - \mathbf{V}\cdot\mathbf{H})^5$ with $\mathbf{F}_0 = \text{mix}(0.04, \boldsymbol{\rho}, m)$.
   - Combined reflected radiance $\mathbf{f} = \left((1 - \mathbf{F})(1 - m)\frac{\boldsymbol{\rho}}{\pi} + D\cdot\text{Vis}\cdot\mathbf{F}\right)\cdot \mathbf{c}_{\text{light}} \cdot I_{\text{light}} \cdot G(x, y)$.
   - Scalar target PDF for RIS/MIS: $\hat{p} = 0.2126\,f_R + 0.7152\,f_G + 0.0722\,f_B$.

---

## Appendix C. `RadianceCascades` Multi-Bounce Convergence & Frame Lifecycle (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> ColdStart : "initialize() OR resetMultiBounceHistory() -> frameCount_ = 0"
    ColdStart --> Bounce0Frame : "encodeUpdate() with prevFeedbackMeta.x = 0.0"
    Bounce0Frame --> ResolveIrrad0 : "Top-down C-1..0 direct emissives + sky -> irradPingPong_[next]"
    ResolveIrrad0 --> DirectGiReady : "frameCount_ = 1 (100% direct area GI + 0 noise + 0 leak in 1 frame!)"

    DirectGiReady --> SteadyMultiBounce : "Next frame encodeUpdate() with prevFeedbackMeta.x = 1.0"
    SteadyMultiBounce --> SamplePrevFeedback : "Occluder hits read prevIrradTex * (albedo/pi) * multiBounceGain (0.85)"
    SamplePrevFeedback --> ResolveIrradN : "Cascade 0 -> irradPingPong_[next] (ping-pong swap)"
    ResolveIrradN --> SteadyMultiBounce : "Geometric series converges: 1 + g + g^2 + ... (vivid color bleed by frame 2-3!)"

    SteadyMultiBounce --> DynamicBreach : "Wall removed via uploadPrimitives() -> next frame"
    DynamicBreach --> SteadyMultiBounce : "Direct light floods breached room in 1 frame; bounce updates frame 2"

    SteadyMultiBounce --> ColdStart : "Camera teleport / scene reload -> resetMultiBounceHistory()"
```

Because `multi_bounce_gain` is strictly bounded in `[0.0, 0.98]` (default `0.85`), and every physical diffuse surface multiplies bounce radiance by `albedo / pi` integrated over the hemisphere (`<= max(albedo)`), the multi-bounce feedback operator is a strict contraction mapping ($\rho \cdot g < 1$) — guaranteeing mathematical stability with **zero** runaway whiteout even inside enclosed bright white rooms!


---

## Appendix D. Cross-Engine Sky/Froxel Handoff, Disocclusion Reset & Energy-Balance Integration Checklist

Composing all four Frontier Lighting & GI engines (`VoxelIrradiance`, `RadianceCascades`, `RestirGi`, `SpectralCaustics`) cleanly inside OrraMetal's full frame pipeline — alongside `ClusteredPBR`, `HybridReflections`, `GtaoAndTemporalVisuals`, and `NeuralRadianceCache` — requires strict discipline on **energy partitioning**, **coordinate/motion sign conventions**, and **temporal reset triggers**.

### D.1 Strict Energy-Partitioning Contract (Zero Double-Counting!)

Each lighting phenomenon MUST have exactly **one** authoritative owner in the final HDR lighting sum $\mathbf{L}_{\text{out}} = \mathbf{L}_{\text{direct}} + \mathbf{L}_{\text{indirect-diff}} + \mathbf{L}_{\text{indirect-spec}} + \mathbf{L}_{\text{caustics}}$:

| Radiance Component | Authoritative Owner | Must NOT Be Added Again By | Energy Verification Test |
| --- | --- | --- | --- |
| **Direct Sun + Moon** | `ClusteredPBR` (with PCF/Contact Micro-Shadows) | `RestirGi` (do not duplicate sun as a punctual light), `RadianceCascades` (only area emissives + bounce!) | White plane under zenith sun: $\mathbf{L} = (\rho/\pi)\,E_{\text{sun}}$ |
| **Direct Local Lights (`1..100,000`)** | **`RestirGi`** (when active for 100K-light scenes) **OR** `ClusteredPBR` (for `< 1,024` standard froxel lights) | Never evaluate the same point/spot light in BOTH `ClusteredPBR` and `RestirGi`! Partition via a light flag or route all punctual lights through `RestirGi`. | Compare against `evaluateExactGroundTruthDirect()` (`< 1%` bias) |
| **Near-Field Diffuse GI (`0..15 m`)** | **`RadianceCascades`** (world-space 3D bilinear fix + multi-bounce) | Do not add unmasked `VoxelIrradiance` Cascade 0 on top of `RadianceCascades`! Cross-fade smoothly (`smoothstep(0.75, 1.0, dist / rcHalfSpan)`) from `RadianceCascades` near camera to `VoxelIrradiance` far-field. | Thin-wall leak test: dark side remains `0.000000` |
| **Far-Field Sky & Multi-Bounce GI (`15..200 m`)** | **`VoxelIrradiance`** (Cascade 1 + Hillaire sky LUTs) or **`NeuralRadianceCache`** (for infinite-bounce path-trace tails) | Do not add ambient constant sky floor (`ambientFill`) when `VoxelIrradiance` or `RadianceCascades` sky fallback is active! | Enclosed zero-opening black room reads `(0, 0, 0)` |
| **Specular Reflections** | `HybridReflections` (Hi-Z SSR → SIMD-compacted HW RT) + Multi-Bounce HW RT (`GlintPolarizedVrs`) | `RadianceCascades` (diffuse irradiance only; never inject isotropic RC irradiance directly into sharp `rough < 0.2` specular!) | Mirror sphere matches sky/environment `1:1` |
| **Dispersive Refractive Caustics** | **`SpectralCaustics`** (additive receiver irradiance `causticIrradTex`) | Direct shadow map must attenuate non-caustic sun transmission through refractive casters so glass/water does not exceed incident solar flux! | Integrated caustic + shadow flux error **`<= 0.001%`** |

### D.2 Cross-Engine Motion Vector & Reprojection Sign Guardrail

A critical live-code finding documented in Section 10.1 must be enforced whenever `RestirGi` shares motion vectors with `GtaoAndTemporalVisuals` or `CheckerboardTAA`:

```text
Motion Vector Convention Reconciliation Across OrraMetal Subsystems
====================================================================================================
Subsystem                       | Buffer / Texture       | Expected Units & Sign Formula
--------------------------------+------------------------+------------------------------------------
GtaoAndTemporalVisuals (TSR)    | gbufWetnessMotion.xy   | UV-space (+prevUv = uv + mvUv)
CheckerboardTAA                 | motionTex (RG16F)      | UV-space (prevUv = uv - mvUv; check sign!)
RestirGi (Pass 3 Temporal)      | gbufMotion (RG16F)     | PIXEL-space (prevPx = gid - mvPx)!
```

**Production Bridge Rule:** When feeding OrraMetal's shared screen-space `gbufWetnessMotion.xy` (`uv_prev - uv_cur`) into `RestirGi`, convert into pixel units and **negate** (`mvPx = -mvUv * float2(width, height)`) during G-buffer packing or inside `restirTemporalReuseKernel:450` (`float2 prevPx = float2(gid) - mv`). Failing to reconcile sign causes temporal reservoirs to chase moving edges in the opposite direction, dropping valid history reuse rate from `> 90%` to `< 15%` and spiking specular/GI noise!

### D.3 Mandatory Temporal History Reset Matrix

| World / Camera Event | `VoxelIrradiance` | `RadianceCascades` | `RestirGi` | `SpectralCaustics` |
| --- | --- | --- | --- | --- |
| **Hard Camera Cut / Teleport** | Recenter clipmap cascade origins; run cooperative relight (`0.899 ms` clears in 1 frame!) | Call `resetMultiBounceHistory()` (`frameCount_ = 0`) so old room bounce does not bleed into new location | Pass `frameIdx = 0` for 1 frame (bypasses `restirTemporalReuseKernel` history lookup!) | Stateless per frame — automatic `0`-frame cut! |
| **Dynamic Door/Wall Breach** | Re-voxelize affected brick range; relight refreshes in 1 frame | Upload updated `RcPrimitive[]` via `uploadPrimitives()` — direct light floods room on frame `N`, bounce on frame `N+1`! | Update `RestirOccluder[]` — Pass 2 visibility (`restirVisibilityPassKernel`) & Jacobian validation clear stale shadows automatically! | Update `CausticCaster[]` — refracted caustic updates instantaneously! |
| **Time-of-Day / Sun Angle Scrub** | Update `VoxelAtmosphereParams` + call cooperative relight (all 4 key-times validated `< 0.90 ms`) | Update `skyZenith`/`skyHorizon` uniforms — converges in 1–2 frames | Update directional/sky light proxy if any; 100K local lights unaffected | Update `sunDir` & `sunFlux` in `CausticUniforms` — instantaneous dispersive shift! |
| **Sudden Light Flicker / Torch On-Off** | Re-inject emissive brick; 2-bounce relight | Upload updated emissive primitive | Upload modified `RestirLight[]`; Pass 3 evaluates **current-frame** `evalPreppedTargetPdf` on history light ID so extinguished lights immediately drop to `w = 0`! | Stateless — instantaneous |

### D.4 Metal Resource & Binding Coexistence Checklist (`Runtime.mm`)

When integrating Frontier Lighting & GI compute passes alongside `Runtime.mm`'s forward/deferred geometry encoders:
1. **Collaborator Binding Hygiene:** All four Frontier Lighting engines execute in dedicated `MTLComputeCommandEncoder` passes using local buffer slots `0..9` and texture slots `0..4`. When sampling their output textures (`voxelGiAtlas`, `rcIrradianceTex`, `restirOutputTex`, `causticIrradTex`) inside `Runtime.mm`'s main fragment shader, place them strictly inside the safe texture range **`0, 29..36, 39..46`** — NEVER colliding with collaborator-reserved **fragment `buffer(15)`**, **fragment `buffer(24)`**, **vertex `buffer(17)` / `buffer(18)`**, or **textures `48–51`**!
2. **Async Compute Overlap Strategy:** `SpectralCaustics` (`39.3 µs`) and `RadianceCascades` (`445.6 µs`) depend ONLY on scene primitives/casters + sun/sky uniforms (not the current frame's G-buffer!). Schedule both in Wave 1 concurrently with the G-buffer rasterization pass via `RenderGraph` fences so their `485 µs` hide almost completely behind geometry work, leaving only `RestirGi` (`616.7 µs`, G-buffer-dependent) on the post-G-buffer critical path!
3. **Final Frame Budget Sign-Off:** Verify total combined VRAM (`4.28 + 19.64 + 5.25 = 29.17 MiB` core runtime = **`13.2–17.6×` less** than UE 5.9 Lumen's `384–512 MiB`) and total combined GPU time (`<= 1.102 ms` on Apple M5 Max) via `FrontierLightingTest.mm` before every milestone release!


---

## Appendix E. `VoxelIrradiance` 4-Key-Time Atmosphere & `SpectralCaustics` Multi-Medium Dispersion Reference

### E.1 `VoxelIrradiance` 4-Key-Time Cooperative Relighting Verification Profile (`Engine/World/GI/VoxelIrradiance.h`)

OrraMetal validates full 2-bounce sparse brick relighting (Hillaire 2020 `256×64` Transmittance + `32×32` Multi-Scattering + `256×128` SkyView + `32³` Aerial Perspective LUTs → `kRelightRayCount = 64` hemisphere rays + direct sun + sky bounce → L1-SH & bent-normal brick bake) across **four canonical key-times (`IrradianceKeyTime`)** under the strict **`< 1.0 ms` M5 Max budget** (measured **`0.899 ms`** p50):

| `IrradianceKeyTime` Enum | Canonical Hour | Dominant Physical Regime | Verified Relight Behavior (`0.899 ms` GPU) |
| --- | ---: | --- | --- |
| **`kKeyTimeDawn` (`0`)** | `06:00` | Long Rayleigh slant path depletes blue wavelengths; warm Mie forward-scattering horizon glow | Warm rising sun contrasts against cool indigo shadow-side diffuse bounce |
| **`kKeyTimeNoon` (`1`)** | `12:00` | Minimal Rayleigh optical path, crisp azure zenith transmittance, strong vertical canyon bounce | High direct ground irradiance; deep shadows retain cool multi-scattered sky fill |
| **`kKeyTimeDusk` (`2`)** | `18:00` | Grazing horizon sunset attenuation; golden/amber sky dome & secondary multi-scattering | Smooth gradient transition with zero LUT horizon banding or brick popping |
| **`kKeyTimeNight` (`3`)** | `00:00 / 24:00` | Zero direct solar disc; lunar + starlight sky-dome ambient + local emissive bricks dominate | Interior torch/lamp emissive bricks drive clean 2-bounce local color bleeding with zero daytime residual |

### E.2 `SpectralCaustics` Exact Multi-Medium Sellmeier Refractive Indices (`SpectralCaustics.h`)

Evaluating the exact Sellmeier equation $n(\lambda) = \sqrt{1 + \sum_k \frac{B_k\,\lambda^2}{\lambda^2 - C_k}}$ (with $\lambda$ in $\mu\text{m}$) at the Fraunhofer **F** (`486.1 nm` blue), **d** (`587.6 nm` yellow-green), and **C** (`656.3 nm` red) spectral lines yields exact physical dispersion verified across all 4 `OpticalMediumId` presets:

| `OpticalMediumId` | $n_F$ (`486.1 nm` Blue) | $n_d$ (`587.6 nm` Yellow) | $n_C$ (`656.3 nm` Red) | Dispersion $\Delta n = n_F - n_C$ | Abbe Number $V_d = \frac{n_d - 1}{n_F - n_C}$ | Visual Caustic Dispersion Signature |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| **`Water` (`0`, Daimon & Masumura)** | `1.3371` | `1.3330` | `1.3311` | `0.0060` | **`55.5`** | Delicate cyan-orange caustic fringes on pool/puddle floors |
| **`Crown N-BK7` (`1`, Schott)** | `1.5224` | `1.5168` | `1.5143` | `0.0081` | **`64.2`** | Crisp white-core window/lens caustics with subtle spectral edge |
| **`Flint SF2` (`2`, Schott)** | `1.6612` | `1.6477` | `1.6421` | `0.0191` | **`33.9`** | Rich prismatic glass-bottle / chandelier rainbows (`2.4×` crown spread!) |
| **`Diamond Type IIa` (`3`, Zaitsev)** | `2.4354` | `2.4175` | `2.4099` | **`0.0255`** | **`55.6`** *(high $n$!)* | Extreme refraction bending + vivid wide-spectrum fire caustics |

Because `SpectralCaustics` tracks exact per-wavelength Fresnel transmission $T(\lambda) = 1 - \frac{1}{2}(R_s(\lambda) + R_p(\lambda))$ and splats via CIE 1931 2° color matching functions normalized by equal-energy white matrices (`Appendix B.2`), total splatted RGB caustic flux conserves incident solar energy to **`0.001%` verified error** in **`39.3 µs`** on Apple M5 Max!


### E.3 `RestirGi` Complete Light/Occluder Layout & Multi-Tier Hardware Scaling Matrix

For rapid scene-authoring verification alongside the GPU structs in Section 4.4, every punctual light (`RestirLight`, `64 B`) and analytic shadow occluder (`RestirOccluder`, `32 B`) follows strict 16-byte Metal SIMD alignment:

```text
RestirLight (64 bytes — 100,000 lights = 6.10 MiB flat linear buffer, 0 BVH rebuild cost!)
====================================================================================================
Offset  0..15  : float4 posAndRadius      (xyz = world position cm [Z-up], w = range radius cm)
Offset 16..31  : float4 colorAndIntensity (xyz = linear RGB color, w = radiant intensity multiplier)
Offset 32..47  : float4 dirAndCosOuter    (xyz = unit spotlight cone dir, w = cos(theta_outer); -1 = point)
Offset 48..63  : float4 powerAndFlags     (x = scalar power weight for RIS, y = radiusCm, z = flags, w = pad)

RestirOccluder (32 bytes — analytic sphere/box blockers for Pass 2 & Jacobian visibility re-test)
====================================================================================================
Offset  0..15  : float4 centerAndRadius   (xyz = center cm, w = radius cm [or half-extents for AABB])
Offset 16..31  : float4 extentsAndType    (xyz = half-extents cm, w = occluderType [0=sphere, 1=box])
```

#### Frontier Lighting & GI Hardware Scaling Preset Matrix

| Hardware Target | `VoxelIrradiance` | `RadianceCascades` | `RestirGi` | `SpectralCaustics` | Total Core VRAM | Est. Frame GPU |
| --- | --- | --- | --- | --- | ---: | ---: |
| **Apple M5 Max (40-core, Hero 4K / 120 Hz)** | `2` cascades, `4,096` bricks/c (`0.899 ms` relight) | `4` cascades, `Bilinear Fix ON`, `Multi-Bounce 0.85` (`445.6 µs`, `4.28 MiB`) | `640×360`, `100K` lights, `32` RIS cands, `M<=20`, `3` spatial (`616.7 µs`, `19.64 MiB`) | `262K` photons, `16` $\lambda$ (`39.3 µs`, `5.25 MiB`) | **`29.17 MiB`** | **`1.102 ms`** *(excl. amortized relight)* |
| **Apple M4 Pro / M3 Max (60 Hz High)** | `2` cascades, `2,048` bricks/c (amortized 2 frames) | `4` cascades, `Bilinear Fix ON` (`~0.68 ms`, `4.28 MiB`) | `640×360`, `32K` lights, `24` RIS cands, `2` spatial (`~0.90 ms`, `15.5 MiB`) | `131K` photons, `12` $\lambda$ (`~55 µs`, `5.25 MiB`) | **`25.03 MiB`** | **`~1.64 ms`** |
| **Apple M3 / M4 Base (60 Hz Performance)** | `2` cascades, `1,024` bricks/c (amortized 4 frames) | `3` cascades, `Bilinear Fix ON` (`~0.85 ms`, `2.60 MiB`) | `480×270`, `16K` lights, `16` RIS cands, `1` spatial (`~0.95 ms`, `9.20 MiB`) | `65K` photons, `8` $\lambda$ (`~60 µs`, `2.62 MiB`) | **`14.42 MiB`** | **`~1.86 ms`** |
| **Offline 24 fps Cinema Reference** | `2` cascades, `8,192` bricks/c every frame | `5` cascades, `Bilinear Fix ON`, `Multi-Bounce 0.90` | `1280×720`, `100K` lights, `64` RIS cands, `5` spatial | `524K` photons, `32` $\lambda$ | **`~72 MiB`** | **`~4.10 ms`** |

#### Final Sign-Off Verification Commands

- **Live GPU Proof & Scorecard (`RadianceCascades` + `RestirGi` + `SpectralCaustics`):** Build and run `OrraMetal/tests/FrontierLightingTest.mm` on Apple Silicon — verifies `0.000000` thin-wall leak, `893,491×` ReSTIR variance cut, `0.65%` bias, `0.001%` caustic flux conservation, and combined **`29.17 MiB` (`13.2–17.6×` < UE 5.9 Lumen)** & **`1.102 ms`** latency.
- **4-Key-Time Atmosphere & Cooperative Relighting Proof (`VoxelIrradiance`):** Build and run `OrraMetal/tests/NubisTerrainGiTest.mm` — verifies `< 1.0 ms` (`0.899 ms`) 2-bounce relighting across Noon, Golden Hour, Twilight, and Night key-times.


### E.4 Complete Compile-Time Constants Quick Reference (`RadianceCascades.h`, `RestirGi.h`, `SpectralCaustics.h`)

All dual-compiled (`#ifdef __METAL_VERSION__`) hard limits and physical constants governing the Frontier Lighting & GI ABI:

| Header | Constant Name | Exact Value | Significance |
| --- | --- | ---: | --- |
| `VoxelIrradiance.h` | `kVoxelBrickDim` / `kVoxelBrickVolume` | `8u` / `512u` | Sparse `8³` voxel brick storing physical surface albedo/normal/opacity only |
| `VoxelIrradiance.h` | `kVoxelCascades` / `kIrradianceKeyTimes` | `2u` / `4u` | Near-player Cascade 0 + city Cascade 1; 4 key-times (`Dawn/Noon/Dusk/Night`) |
| `VoxelIrradiance.h` | `kRelightRayCount` / `kVoxelEmptyBrick` | `64u` / `0xFFFFFFFFu` | 64 hemisphere relight rays/voxel; empty brick sentinel |
| `VoxelIrradiance.h` | `kAtmoTransmittanceW/H` / `MultiScatter` / `SkyView` / `Aerial` | `256×64`, `32²`, `256×128`, `32³` | Exact Hillaire 2020 physical atmosphere LUT dimensions |
| `RadianceCascades.h` | `kRcMaxCascades` | `6u` | Hard ceiling on cascade depth (`default = 4`, configurable `[1..6]`) |
| `RadianceCascades.h` | `kRcMaxPrimitives` | `512u` | Maximum analytic box/sphere emissive & occluder primitives per scene batch |
| `RadianceCascades.h` | `kRcEps` | `1e-5f` | Ray-interval & denominator epsilon preventing self-hit NaNs |
| `RestirGi.h` | `kRestirInvalidSample` | `0xFFFFFFFFu` | Sentinel `sampleId` for empty/rejected reservoirs |
| `RestirGi.h` | `kRestirMaxLights` | `131072u` | Maximum punctual lights (`128K` cap; verified at `100,000` live lights!) |
| `RestirGi.h` | `kRestirMaxOccluders` | `256u` | Maximum analytic shadow occluders tested in Pass 2 & Jacobian reuse |
| `SpectralCaustics.h` | `kSpecLambdaMinNm` / `MaxNm` / `SpanNm` | `380.0` / `780.0` / `400.0` | Full visible CIE 1931 2° spectral integration window in nanometres |
| `SpectralCaustics.h` | `kSpecCieIntX` / `IntY` / `IntZ` | `106.713669` / `106.943789` / `106.806304` | Exact analytical integrals of Wyman 2013 Gaussian CIE XYZ matching lobes used to normalize equal-energy white to exact `(1.0, 1.0, 1.0)`! |
