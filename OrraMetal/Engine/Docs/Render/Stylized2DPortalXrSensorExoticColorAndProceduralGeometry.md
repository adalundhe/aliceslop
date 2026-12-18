# Stylized Modes, 2D, 3DGS, Portals, XR, Multi-Sensor, Exotic Color, Procedural Geometry & Volumetric VFX Reference Manual

> **Scope:** Authoritative studio engineering specification for OrraMetal's four Breadth Tier 1–4 rendering, exotic optical material, runtime procedural geometry, and volumetric VFX subsystems:
> - **Six Render Modes (`Stylized2DPortalXrSensor`, namespace `engine::render::modes`):** `Engine/Render/Modes/Stylized2DPortalXrSensor.h`, `Engine/Render/Modes/Stylized2DPortalXrSensor.hpp`, `Engine/Render/Modes/Stylized2DPortalXrSensor.metal`, `Engine/Config/Render/Modes/stylized2_d_portal_xr_sensor_config.json`, `tests/Stylized2DPortalXrSensorTest.mm`
> - **Exotic Materials, Historical Film Emulsions & Machado CVD (`ExoticMaterialsAndSpecialtyColor`, namespace `engine::materials::exotic`):** `Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.h`, `Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.hpp`, `Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.metal`, `Engine/Config/Materials/Exotic/exotic_materials_and_specialty_color_config.json`, `tests/ExoticMaterialsAndSpecialtyColorTest.mm`
> - **Runtime Procedural Geometry (`RuntimeProceduralGeometry`, namespace `engine::geometry::procedural`):** `Engine/Geometry/RuntimeProceduralGeometry.h`, `Engine/Geometry/RuntimeProceduralGeometry.hpp`, `Engine/Config/Geometry/runtime_procedural_geometry_config.json`, `tests/RuntimeProceduralGeometryTest.mm`
> - **Volumetric Beams, Fractal Lightning, Forcefields & Species-Aged Fluid Decals (`VolumetricBeamsAndFluidDecals`, namespace `engine::render::vfx`):** `Engine/Render/VFX/VolumetricBeamsAndFluidDecals.h`, `Engine/Render/VFX/VolumetricBeamsAndFluidDecals.hpp`, `Engine/Render/VFX/VolumetricBeamsAndFluidDecals.metal`, `Engine/Config/Render/VFX/volumetric_beams_and_fluid_decals_config.json`, `tests/VolumetricBeamsAndFluidDecalsTest.mm`
>
> **Build, ODR & Shader Contract:** Every `.h` file dual-compiles cleanly in pure C++20 (`-std=c++20 -O3 -Wall -Wextra -Werror`, zero `__OBJC__`, zero `Game/` includes) and Metal 3.1 (`-std=metal3.1 -Wall -Werror`, `MTLMathModeSafe`, `MTLMathFloatingPointFunctionsFast`) with compile-time `static_assert`-enforced POD sizes and alignments. Objective-C++ Metal GPU orchestrators (`Stylized2DPortalXrSensorGpuEngine`, `ExoticMaterialsGpuEngine`, `VolumetricBeamsAndFluidDecalsGpu`) are cleanly isolated behind `#ifdef __OBJC__` so `.cpp` and `.mm` translation units maintain identical C++ ODR layouts.
>
> **Hardware Baseline:** Verified live on **Apple M5 Max** (18 CPU cores, 40 GPU cores, 128 GiB UMA): all 6 render modes @ `640×360` resident in **`43.53 MiB` (`45,648,392 B`, `11.76×` leaner than UE 5.9's `512.00 MiB`)**, `0 B` when disabled, `0` steady-state heap allocations, `0` NaN/Inf across all four test suites, and `maxE_CPU = maxE_GPU = 0.9840 <= 1.005` across `144` White-Furnace integrals.
>
> **Companion Manuals:** [RenderGraph, Visibility & TAA](RenderGraphVisibilityAndTaa.md) · [Spectral Color & HDR Mastering](../Color/SpectralColorAndHdrMastering.md) · [Substrate Materials & Graph Compiler](../Materials/SubstrateMaterialsAndGraphCompiler.md) · [GPU VFX: Particles, Ribbons & Decals](../VFX/GpuVfxParticlesRibbonsDecals.md) · [Config & Override Manual](../Core/ConfigAndOverrideManual.md) · [Documentation Hub](../README.md)

---

## Table of Contents

1. [Executive Architecture, Subsystem Dataflow & Mode Selection Decision Tree](#1-executive-architecture-subsystem-dataflow--mode-selection-decision-tree)
2. [Six Render Modes (`Stylized2DPortalXrSensor`) — Deep Technical Guide](#2-six-render-modes-stylized2dportalxrsensor--deep-technical-guide)
3. [Exotic Optical Materials, Historical Film Emulsions & Machado CVD (`ExoticMaterialsAndSpecialtyColor`)](#3-exotic-optical-materials-historical-film-emulsions--machado-cvd-exoticmaterialsandspecialtycolor)
4. [Runtime Procedural Geometry (`RuntimeProceduralGeometry`)](#4-runtime-procedural-geometry-runtimeproceduralgeometry)
5. [Volumetric Beams, Forcefields & Species-Aged Fluid Decals (`VolumetricBeamsAndFluidDecals`)](#5-volumetric-beams-forcefields--species-aged-fluid-decals-volumetricbeamsandfluiddecals)
6. [Exact Metal 3.1 Shader & Shared POD Buffer ABI Reference](#6-exact-metal-31-shader--shared-pod-buffer-abi-reference)
7. [Mirrored JSON Schemas, Partial Override Recipes & Zero-Cost Disabled-Path Guarantees](#7-mirrored-json-schemas-partial-override-recipes--zero-cost-disabled-path-guarantees)
8. [End-to-End C++20 & Objective-C++ Metal 3.1 GPU Dispatch Cookbooks](#8-end-to-end-c20--objective-c-metal-31-gpu-dispatch-cookbooks)
9. [Memory Budgets, Performance Tuning & Troubleshooting / Gotchas Playbook](#9-memory-budgets-performance-tuning--troubleshooting--gotchas-playbook)
10. [Live Apple M5 Max Verification Scorecard](#10-live-apple-m5-max-verification-scorecard)

---

## 1. Executive Architecture, Subsystem Dataflow & Mode Selection Decision Tree

All four subsystems share OrraMetal's core architectural invariants: strict RFC 8259 mirrored JSON schemas (`schema_version = 1`), fail-loudly cross-field validation via `engine::core::ConfigReader`, **zero bytes allocated when disabled or unattached**, **zero steady-state heap allocations** during per-frame simulation, upload, and Metal compute dispatch, and shared mathematical equations compiled identically for both C++20 CPU oracles and Metal 3.1 GPU kernels.

### 1.1 Cross-Subsystem Pipeline & `PhysicalFieldBus` Coupling

```mermaid
flowchart LR
    subgraph GEOM["RuntimeProceduralGeometry (Pure C++20 Double-Precision)"]
        CSG["BSP Boolean CSG (Union / Intersect / Diff + T-Junction Repair)"]
        SUBD["Loop & Catmull-Clark SubD (Hoppe Semi-Sharp Creases)"]
        NURBS["NURBS Curves & Surfaces (Cox-de Boor + Boehm + Adaptive Tess)"]
        DC["Hermite Dual-Contouring SDF (Secant/Bisect + Givens-QR/SVD QEF)"]
        UV["Normal-Angle Charts + Planar/CG-LSCM + Skyline Atlas"]
        QEM["Garland-Heckbert SymMat4 QEM Decimation + Manifold Audit"]
        CSG & SUBD & NURBS & DC --> UV --> QEM
    end

    subgraph MAT["ExoticMaterialsAndSpecialtyColor (18C CPU + 4 Metal Kernels)"]
        EXO["7 Exotic Optical Families (14 Sub-Models, 20 Presets, White-Furnace <= 1.005)"]
        FILM["7 Historical Film Emulsions (H-D Curves, Wratten Filters, Selwyn Grain)"]
        CVD["Machado (2009) CVD Simulation & Orthogonal Daltonization"]
    end

    subgraph MODES["Stylized2DPortalXrSensor (8 Metal Compute Kernels)"]
        M1["1. NPR Suite (Cel, Hair-Band, Rim, Sobel/Roberts Ink, TAM, Kuwahara, Halftone)"]
        M2["2. 2D Pipeline (Sprites, 9-Slice, 4 Tilemap Topologies, 2D Lights & Shadows)"]
        M3["3. 3DGS (48 B Splat, EWA Cov, 16x16 Bitonic Depth Sort)"]
        M4["4. Portals & Mirrors (Rigid 180 deg / Householder + Lengyel Metal 0..1)"]
        M5["5. Stereo XR Foveation (Off-Axis Vergence Frusta, 1x1 / 2x2 / 4x4)"]
        M6["6. Multi-Sensor (Planck 8-14 um LWIR, Gen-3 NVG, Sonar, LIDAR, X-Ray)"]
    end

    subgraph VFX["VolumetricBeamsAndFluidDecals (4 Metal Compute Kernels)"]
        V1["Analytical Capsule/Cone Beams + Branched Fractal Lightning"]
        V2["Geodesic Hex-Lattice Forcefields + Damped Impact Ripples"]
        V3["O(1) LRU OBB Persistent Decals (LiquidSpecies Aging & Evaporation)"]
        V4["Friedlander Blast Shockwaves + Buoyant Convective Heat Haze"]
    end

    PFB["PhysicalFieldBus (ThermalSample, SurfaceDeposit, PressureImpulse, GeometrySdf)"]

    GEOM -- "48 B ProceduralVertexGpu" --> MODES
    PFB -- "ThermalSample (24 B)" --> M6
    PFB -- "ingestPhysicalFieldBus (Deposits, Overpressure, Wind, Temp)" --> VFX
    EXO --> MODES
    VFX --> FILM
    MODES --> FILM --> CVD
```

### 1.2 Render Mode & Optical Path Selection Decision Tree

Use this decision tree to select the owning render mode or material path without duplicating logic or paying for unused GPU buffers:

```mermaid
flowchart TD
    START["Select Rendering / Optical Path for View or Surface"] --> Q_DIM{"Is the Scene Primarily 2D Sprites / Tilemaps?"}
    Q_DIM -- "Yes (Ortho / Iso / Hex Grid, 9-Slice UI, 2D Lights)" --> PATH_2D["Stylized2DPortalXrSensor: kRenderMode2D (render2DScenePassKernel)"]
    Q_DIM -- "No (3D World View)" --> Q_PRIM{"What Geometric Representation Drives the View?"}

    Q_PRIM -- "Radiometric 3D Gaussian Cloud (48 B Splats)" --> PATH_3DGS["Stylized2DPortalXrSensor: kRenderMode3DGS (gsProjectAndBinKernel + gsSortAndCompositeTileKernel)"]
    Q_PRIM -- "Non-Euclidean Portal Aperture or Planar Mirror" --> PATH_PORTAL["Stylized2DPortalXrSensor: kRenderModePortal (Lengyel Oblique Metal 0..1 + portalObliqueProjectKernel)"]
    Q_PRIM -- "Stereo Head-Mounted Display / VisionOS Gaze VRS" --> PATH_XR["Stylized2DPortalXrSensor: kRenderModeXrFoveated (buildStereoXrEyeViews + xrClassifyFoveationTilesKernel + xrFoveatedShadeKernel)"]
    Q_PRIM -- "Tactical / Diagnostic Physical Sensor" --> PATH_SENSOR["Stylized2DPortalXrSensor: kRenderModeMultiSensor (LWIR / Gen-3 NVG / Sonar / LIDAR / X-Ray)"]
    Q_PRIM -- "Standard 3D Mesh / Procedural Geometry" --> Q_LOOK{"What Shading Style or Material Physics Is Required?"}

    Q_LOOK -- "Stylized Cel, Ink Outlines, Hatching, Kuwahara, Halftone" --> PATH_NPR["Stylized2DPortalXrSensor: kRenderModeNpr (nprStylizedPassKernel)"]
    Q_LOOK -- "Diffraction, Opal, Thermochromic, Retroreflector, Luminescence, Gemstone, Holographic" --> PATH_EXO["ExoticMaterialsAndSpecialtyColor (evaluateExoticMaterial / ExoticMaterialsGpuEngine)"]
    Q_LOOK -- "Standard Physical Multi-Layer PBR (Metals, Stone, Wood, Wetness, Frost)" --> PATH_SUB["Default SubstrateMaterial + ClusteredPBR (See Companion Manuals)"]

    PATH_2D & PATH_3DGS & PATH_PORTAL & PATH_XR & PATH_SENSOR & PATH_NPR & PATH_EXO & PATH_SUB --> Q_POST{"Apply Historical Film Stock or Accessibility CVD?"}
    Q_POST -- "Yes" --> PATH_POST["historicalFilmEmulsionBatchKernel -> cvdAccessibilityBatchKernel (Machado 2009)"]
    Q_POST -- "No" --> PATH_ODT["Standard HdrDisplayAndGrading ODT"]
```

---

## 2. Six Render Modes (`Stylized2DPortalXrSensor`) — Deep Technical Guide

- **Source Files:** `Engine/Render/Modes/Stylized2DPortalXrSensor.h`, `Engine/Render/Modes/Stylized2DPortalXrSensor.hpp`, `Engine/Render/Modes/Stylized2DPortalXrSensor.metal`
- **Config File:** `Engine/Config/Render/Modes/stylized2_d_portal_xr_sensor_config.json` (registry load key `"Render/Modes/Stylized2DPortalXrSensor"`)
- **Namespace:** `engine::render::modes`
- **Coordinate Convention:** Right-handed view space (camera looks down `-Z`), Metal clip-space depth `[0, 1]`, SI meters (`m`), Kelvin (`K`), micrometers (`um`), and radians (`rad`).

### 2.1 Selective Bitmask Provisioning & Shared Output Target

`Stylized2DPortalXrSensorGpuEngine::initialize(dev, lib, cfg, enabledModesMask, errorOut)` takes a bitmask of `RenderModeBit` flags:

| Bit Constant | Mask Value | Provisioned Pipelines (`Stylized2DPortalXrSensor.metal`) | Provisioned GPU Buffers |
|---|---|---|---|
| `kRenderModeNone` | `0x00` | None (`0 B` allocated, returns `true`) | None (`0 B` CPU & GPU) |
| `kRenderModeNpr` | `1 << 0` | `nprStylizedPassKernel` | `nprInputBuf_` (`W*H*64 B`) |
| `kRenderMode2D` | `1 << 1` | `render2DScenePassKernel` | `sprites2DBuf_`, `lights2DBuf_`, `occluders2DBuf_`, `tiles2DBuf_` |
| `kRenderMode3DGS` | `1 << 2` | `gsProjectAndBinKernel`, `gsSortAndCompositeTileKernel` | `gsSplatsBuf_`, `gsProjectedBuf_`, Private `gsTileCountsBuf_` & `gsTileIndicesBuf_` |
| `kRenderModePortal` | `1 << 3` | `portalObliqueProjectKernel` | `portalSamplesBuf_` (`W*H*32 B`) |
| `kRenderModeXrFoveated` | `1 << 4` | `xrClassifyFoveationTilesKernel`, `xrFoveatedShadeKernel` | `xrTileTiersBuf_` (`tiles*1 B`), `xrStatsBuf_` (`16 B`) |
| `kRenderModeMultiSensor` | `1 << 5` | `multiSensorVisionKernel` | `sensorInputBuf_` (`W*H*64 B`) |
| `kRenderModeAll` | `0x3F` | All 8 compute pipelines | All mode buffers + shared `RGBA16Float` `sharedOutTex_` & `sharedOutPixelsBuf_` |

### 2.2 Mode 1 — Composable NPR / Stylized Suite (`nprStylizedPassKernel`)

All 7 NPR stylization stages execute in a single `16×8` compute pass controlled by the `NprFeatureBit` bitmask (`dimsAndFlags.z`). Each stage can be combined freely:

1. **Anisotropic Kuwahara Painterly Filter (`kNprFeatKuwahara`):** Estimates local luminance gradient `(gx, gy)` from 4-neighbor Rec.709 luminance, computes structure-tensor orientation `theta = 0.5 * atan2(2*gx*gy, gx^2 - gy^2)`, stretches sampling quadrants by `anisoX = 1 + kuwaharaAnisotropy` and `anisoY = 1 / anisoX` up to radius `rad in [1..4]`, and selects the minimum-variance quadrant mean RGB.
2. **Quantized Cel / Toon Ramp (`kNprFeatCelToon`):** Uses precomputed `viewDirAndNdotL.w` (or `clamp(dot(N, L), 0, 1)` when `<= -1.5f`) and quantizes into `celBands in [2..16]` bands via `q = (floor(ndl*B) + smoothstep(0.5 - sm, 0.5 + sm, frac)) / B`, mixed over `[npr_cel_shadow_floor, 1.0]`.
3. **Kajiya-Kay Anisotropic Hair Specular Ribbon (`kNprFeatHairSpecBand`):** Shifts tangent `T_shifted = normalize(T + hairSpecShift * N)`, evaluates `sinTH = sqrt(max(1 - dot(T_shifted, H)^2, 0))`, raises to `hairSpecPower`, applies `smoothstep(0.35, 0.55, rawBand)` gated by `albedoAndHairMask.w`, `hairSpecStrength`, and `smoothstep(0.0, 0.1, ndl)`.
4. **Fresnel Rim Light (`kNprFeatRimLight`):** Computes `rimRaw = pow(1 - dot(N, V), rimPower)` and thresholds via `smoothstep(rimThresh, min(rimThresh + 0.2, 1.0), rimRaw) * rimIntensity`, adding `baseAlbedo * rim + 0.35 * rim`.
5. **Cross-Hatching Tonal Art Map (`kNprFeatCrossHatch`):** Evaluates 4 rotated procedural stroke layers (`+45°`, `-45°`, horizontal, vertical) in `evalCrossHatchCoverage` triggered progressively as `darkness = 1 - luma` crosses `0.18`, `0.42`, `0.65`, and `0.82` with weights `{0.35, 0.30, 0.20, 0.15}`.
6. **Comic Ben-Day Halftone Dots (`kNprFeatHalftone`):** Rotates pixel coordinates by `npr_halftone_angle_deg`, computes cell distance `length(fract(rp) - 0.5)`, and modulates luminance with dot radius `0.46 * sqrt(1 - luma)`.
7. **Depth + Normal Distance-Tapered Ink Outlines (`kNprFeatInkOutline`):** Linearly tapers kernel step width from `npr_outline_width_near_px` at `taper_near_m` down to `npr_outline_width_far_px` at `taper_far_m`. Supports both `kNprOutlineSobel` (`3×3` normalized depth gradient `/ (4*centerDepth)` + normal gradient `* 0.25`) and `kNprOutlineRoberts` (`2×2` diagonal cross differences). Blends toward `inkAndShadowTint.xyz` using `max(dEdge, nEdge) * inkStrength * widthAtten`.

### 2.3 Mode 2 — 2D Rendering Pipeline (`render2DScenePassKernel`)

- **Zero-Alloc Z-Sort (`Sprite2DBatch`):** Fixed-capacity `reserve(maxSprites)` batcher; `push()` stamps monotonic submission index into `atlasAndFlags.w`, and `sortBackToFront()` performs deterministic back-to-front Z ordering on `transformMeta.y` tie-broken by `atlasAndFlags.w` with zero heap allocations.
- **Exact 9-Slice UV Quartering (`modeEvaluate9SliceUv`):** Preserves pixel-exact corner borders (`bordersPx = {left, right, bottom, top}`, clamped to `0.49 * span`) by mapping border pixels linearly into the `[0, 0.25]` and `[0.75, 1.0]` UV border strips while stretching the interior across `[0.25, 0.75]`.
- **Four Tilemap Topologies (`TilemapTopology2D`):**
  - `kTileTopologyOrtho (0)`: center `((c + 0.5) * W, (r + 0.5) * H)`; inverse `floor(x / W), floor(y / H)`.
  - `kTileTopologyIsometric (1)`: center `((c - r) * 0.5*W, (c + r) * 0.5*H)`; inverse `round(0.5*(uIso + vIso)), round(0.5*(vIso - uIso))`.
  - `kTileTopologyHexPointy (2)`: odd-row offset `+0.5*W`, vertical step `0.75*H`; inverse searches the `3×3` neighbor neighborhood around `(approxCol, approxRow)` for minimum squared Euclidean distance (identical on CPU `worldToTileCoord2DCpu` and GPU `worldToTileCoord2D`).
  - `kTileTopologyHexFlat (3)`: odd-column offset `+0.5*H`, horizontal step `0.75*W`; same exact `3×3` Voronoi nearest-center inverse.
- **2D Normal-Mapped Lighting & Analytic Segment Shadows:** Point lights (`outerConeCos <= -0.999f`) and spotlights (`smoothstep(outerC, innerC, cosAng)`) use quadratic radial attenuation `(1 - d/R)^2`, elevated 3D light vector `(toLight.x, toLight.y, max(lightHeightPx, 1.0))` against tilted sprite normals (`kSpriteFlagNormalMapped`), and analytical 2D ray-segment intersections against `ShadowOccluder2DGpu` using `tBias = clamp(biasPx / dist, 1e-4, 0.25)` with multiplicative partial opacity `visibility *= (1 - opacity)`.

### 2.4 Mode 3 — 3D Gaussian Splatting (`gsProjectAndBinKernel` & `gsSortAndCompositeTileKernel`)

```mermaid
flowchart LR
    PACK["CPU packGaussianSplat3D (48 B GaussianSplat3DGpu)"] --> BLIT["MTLBlitCommandEncoder: fillBuffer(gsTileCountsBuf_, 0)"]
    BLIT --> P1["Pass 1: gsProjectAndBinKernel (128x1, 1 Thread / Splat)"]
    subgraph EWA["Per-Splat EWA Projection & Atomic Binning"]
        P1 --> VIEW["RH View (-Z > near) & Metal 0..1 Clip NDC"]
        VIEW --> COV["RS(RS)^T -> sigmaCam = W*sigma3D*W^T -> EWA Jacobian J (tanClamp=1.3) + lowPass*I"]
        COV --> RAD["Max Eigenvalue -> radiusPx = ceil(3 * sqrt(lambdaMax)) + SH0/SH1 Color"]
        RAD --> BIN["atomic_fetch_add(tileCounts[tileId], 1) -> tileSplatIndices (Cap 256/Tile)"]
    end
    BIN --> P2["Pass 2: gsSortAndCompositeTileKernel (16x16 TG = 1 Tile)"]
    subgraph TILE["In-Threadgroup SRAM Sort & Front-to-Back Composite"]
        P2 --> LOAD["Load <=256 Splats into SRAM tgDepth[256] & tgIdx[256] (2 KiB)"]
        LOAD --> BIT["256-Lane Parallel Bitonic Sort (Ascending View Depth, Deterministic Index Tie-Break)"]
        BIT --> COMP["Evaluate Conic Power -0.5*(a*dx^2 + 2*b*dx*dy + c*dy^2) & Alpha"]
        COMP --> EOUT["accum += T * alpha * rgb; T *= (1 - alpha); break if T < 0.001"]
    end
    EOUT --> OUT["Write RGBA16Float sharedOutTex_ & sharedOutPixelsBuf_ (.w = T)"]
```

#### Exact 48-Byte `GaussianSplat3DGpu` Bit Layout

Packing 3D Gaussians into **48 bytes** (versus 236–256 bytes in standard PLY/FP32 reference implementations — a **`~5×` bandwidth reduction**) enables 16,384 splats to fit in just **`768 KiB`** (or 1,000,000 splats in `45.78 MiB`):

| Byte Offset | Size | Field(s) | Encoding & Dequantization Formula |
|---|---|---|---|
| `0..11` | `12 B` | `posX`, `posY`, `posZ` | `fp32` world position (`m`) |
| `12..17` | `6 B` | `scaleXHalf`, `scaleYHalf`, `scaleZHalf` | IEEE-754 `binary16` (`>= 1e-5f`), converted via `modeFloatToHalfBits` / `modeHalfBitsToFloat` |
| `18..19` | `2 B` | `opacityHalf` | IEEE-754 `binary16` clamped to `[0, 1]` |
| `20..27` | `8 B` | `quatX`, `quatY`, `quatZ`, `quatW` | `snorm16` unit quaternion (`int16 / 32767.0f`), renormalized in `quatToMat3` |
| `28..33` | `6 B` | `dcRHalf`, `dcGHalf`, `dcBHalf` | IEEE-754 `binary16` SH0 DC linear RGB (`>= 0`) |
| `34..35` | `2 B` | `sh1ScaleHalf` | IEEE-754 `binary16` shared peak amplitude across all 9 SH1 coefficients |
| `36..44` | `9 B` | `sh1[9]` | `int8` (`snorm8`): 3 SH1 basis bands (`Y, Z, X`) × RGB, decoded via `val * (sh1Scale / 127.0f)` with `kModeShC1 = 0.4886025119029199f` (`sqrt(3/(4*pi))`) |
| `45..47` | `3 B` | `flags`, `lodLevel`, `pad0` | `uint8` metadata & explicit alignment pad |

**EWA Jacobian (`gsProjectAndBinKernel`):** With camera-space coordinates clamped to `[-tanClamp * d, +tanClamp * d]` (`tanClamp = gs_tan_half_fov_clamp = 1.3`) to prevent perspective blow-up near the frustum perimeter, the `2×3` Jacobian rows are `jRow0 = (fx/d, 0, fx*tx/d^2)` and `jRow1 = (0, -fy/d, -fy*ty/d^2)`. Adding `gs_lowpass_filter_eps` (`0.3 px^2`) to `covXX` and `covYY` acts as an analytic EWA anti-aliasing low-pass filter guaranteeing positive-definite determinants (`det > 1e-8`) even for sub-pixel splats.

### 2.5 Mode 4 — Non-Euclidean Portals & Planar Mirrors (`portalObliqueProjectKernel`)

- **Rigid 180° Portal-Pair Transform (`buildPortalPairTeleportMatrix` / `linkPortalPair`):** Maps local aperture coordinates `(u, v, w) -> (-u, +v, -w)` via `R = [ -dR, +dU, -dN ] * [ sR, sU, sN ]^T` and `t = dC - R * sC`. Preserves right-handed orientation (`det(R) = +1`) and enforces exact involution `M(B->A) * M(A->B) == I`. `teleportPoint`, `teleportDirection`, and `teleportRay` reuse `portal.teleportMatrix` directly.
- **Householder Planar Mirror Matrix (`buildPlanarMirrorMatrix`):** Constructs exact reflection `M = I - 2 * n * n^T` with translation `2 * dot(n, p0) * n` (`det(M) = -1`, `M * M == I`).
- **Lengyel Oblique Near-Plane Clipping for Metal `[0, 1]` Depth (`buildLengyelObliqueProjectionMetal`):** Given camera-space clip plane `C = (n_in, -dot(n_in, p0_cam) - clipBias)` (kept region satisfies `dot(C, v_cam) >= 0`, guarded by `C.w < -1e-6f`):
  1. Compute clip-space opposite corner `qClip = (sgn(C.x), sgn(C.y), 1.0, 1.0)` (Metal far plane is `z_ndc = +1.0`, unlike OpenGL `[-1, 1]`).
  2. Transform back to view space: `qCam = inverse(proj) * qClip`.
  3. Scale plane so the far plane remains anchored at `z_clip = w_clip`: `scale = dot(row3(proj), qCam) / dot(C, qCam)`.
  4. Replace row 2 of `proj` directly with `newRow2 = C * scale` — clipping every fragment behind the exit portal aperture cleanly at `z_clip < 0` with zero extra clip-distance shader outputs.
- **Zero-Alloc Recursive Chains (`chainPortalViews` & `chainPortalViewsSequence`):** Iteratively chains `nextView = curView * inverse(src.teleportMatrix)` up to `kModeMaxPortalRecursion = 8` into a caller-owned `std::span<PortalViewChainEntry>`. In `portalObliqueProjectKernel`, fragments failing stencil match or `0 <= clipPos.z <= clipPos.w` write `.w = -1.0f` for explicit diagnostic rejection, while accepted fragments attenuate by `pow(recursionAttenuation, recursionDepth)` and store `zNdc` in `.w`.

### 2.6 Mode 5 — Stereo XR / VisionOS Foveated Rendering (`xrClassifyFoveationTilesKernel` & `xrFoveatedShadeKernel`)

- **Off-Axis Asymmetric Stereo Frusta (`buildStereoXrEyeViews`):** Shifts left/right eye cameras along `±0.5 * ipdM * rAxis` while keeping parallel viewing axes (eliminating vertical keystone distortion from toe-in cameras). Horizontal tangent bounds shift by `deltaTan = (0.5 * ipdM) / vergenceDistM`:
  - Left eye: `[tanL + deltaTan, tanR + deltaTan]`
  - Right eye: `[tanL - deltaTan, tanR - deltaTan]`
  This aligns left and right NDC X coordinates identically (`deltaNdcX == 0`) on the exact vergence plane `z = -vergenceDistM`.
- **Two-Pass Gaze-Tracked Variable-Rate Shading:**
  1. GPU blit zeroes the `16 B` `XrFoveaStatsGpu` counters.
  2. `xrClassifyFoveationTilesKernel` (`8×8` TG) classifies each `16×16` pixel tile center UV against `gazeAndFovea.xy` via `modeClassifyFoveationTier` into `kFoveaRate1x1 (0)` (`dist <= innerRadiusUv`), `kFoveaRate2x2 (1)` (`<= midRadiusUv`), or `kFoveaRate4x4 (2)` (`> midRadiusUv`), updating `innerTiles`, `midTiles`, `outerTiles`, and `totalTiles` atomically.
  3. `xrFoveatedShadeKernel` (`16×16` TG) executes full shading **only on leader lanes** (`100%` of lanes in `1×1`, `25%` `(x&1)==0 && (y&1)==0` in `2×2`, `6.25%` `(x&3)==0 && (y&3)==0` in `4×4`), stores into `threadgroup float3 tgColor[16][16]`, synchronizes via `threadgroup_barrier(mem_flags::mem_threadgroup)`, and broadcasts `tgColor[localId.y & ~mask][localId.x & ~mask]` to follower pixels while recording `rateMult` in `outPixels.w`.

### 2.7 Mode 6 — Multi-Sensor Imaging (`multiSensorVisionKernel`)

`SensorPixelInputGpu` (`64 B`) directly embeds `PhysicalFieldBus::ThermalSample` (`24 B` at bytes `0..23`), coupling live world thermal fields straight into radiometric sensor imagery:

| `SensorModeKind` | Physical Governing Model & Shared Helper | Key Diagnostics (`outPixels.w`) & Palettes |
|---|---|---|
| `kSensorModeThermalLwir (0)` | Exact **8-point Gauss-Legendre** quadrature (`modePlanckBandRadianceUm`) of Planck spectral radiance `B(lambda, T) = c1 / (lambda^5 * (exp(c2/(lambda*T)) - 1))` over `[8, 14] um` (`c1 = 1.191042972e8 W·um^4·m^-2·sr^-1`, `c2 = 14387.76877 um·K`). Surface + reflected ambient `L_leave = eps*L(T_s) + (1-eps)*L(T_amb)` attenuated by Beer-Lambert atmosphere `tau = exp(-extKm * distKm)`. Optional NETD thermal noise adds `N(0,1) * netdK * dL/dT`. | `outDiag = rad` (`W·m^-2·sr^-1`); `kThermalPaletteIronbow`, `kThermalPaletteWhiteHot`, `kThermalPaletteBlackHot` |
| `kSensorModeNvgGen3 (1)` | Amplifies `visibleLum * tubeGain`, adds `3×3` highlight bloom halo (`0.06 * sum(max(nAmp - bloomThresh, 0))`), injects signal-dependent Gaussian-approximated Poisson shot noise `N(0,1) * sigma * sqrt(max(amp, 1e-4))`, and applies microchannel-plate soft auto-gating `gated = ceiling * noisy / (noisy + ceiling)` strictly bounded by `autoGateCeiling`. | `outDiag = min(gated, autoGate)`; `kNvgPhosphorP43Green` `(0.14, 1.00, 0.22)` & `kNvgPhosphorP45White` `(0.76, 0.94, 1.00)` |
| `kSensorModeActiveSonar (2)` | Gaussian ping shell `exp(-0.5 * ((d - pingR) / (0.5*pulseW))^2)` modulated by two-way acoustic absorption & geometric spreading `exp(-2*alpha*d) / (1 + 0.02*d^2)`, `surfaceReflectivity`, and `|dot(N, V)|`. | `outDiag = ret`; cyan-teal acoustic display `(0.08, 0.88, 1.0) * ret` |
| `kSensorModeLidarSweep (3)` | Wrapped azimuth delta `atan2(sin(dAz), cos(dAz))` gated to `|dAz| <= sectorHalfRad`, exponential azimuth phosphor trail `exp(-1.5*|dAz|/sectorHalf)`, discrete elevation scanline rings (`sensor_lidar_elevation_rings`), and range-coded false color. | `outDiag = ret`; smooth range-coded RGB ramp |
| `kSensorModeXrayBeerLambert (4)` | Exact Beer-Lambert exponential attenuation `T = exp(-mu * rho * dx * scale)` (`modeBeerLambertTransmittance`; multi-layer CPU chain via `evaluateBeerLambertLayers`), clamped to `[minTransmittance, 1.0]` with optional polarity inversion (`xrayParams.w > 0.5`). | `outDiag = T` (`[0, 1]` raw transmittance) |

---

## 3. Exotic Optical Materials, Historical Film Emulsions & Machado CVD (`ExoticMaterialsAndSpecialtyColor`)

- **Source Files:** `Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.h`, `Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.hpp`, `Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.metal`
- **Config File:** `Engine/Config/Materials/Exotic/exotic_materials_and_specialty_color_config.json` (registry load key `"Materials/Exotic/ExoticMaterialsAndSpecialtyColor"`)
- **Namespace:** `engine::materials::exotic`

### 3.1 Non-Negative Spectral Quadrature & 4-Strategy MIS White-Furnace Integrator

Built directly atop `Engine/Color/SpectralOptics.h` (Airy & Belcour-Barla thin-film interference, Cauchy dispersion, Beer-Lambert transmittance, Stern/Lekner-Dorf external/internal TIR) and `Engine/Render/PBR/Microfacet.h`, `ExoticMaterialsAndSpecialtyColor` projects 16-bin spectral integrals (`[380, 780] nm`, `dLambda = 25 nm`) to linear Rec.709 via `computeNonNegativeCieRec709Weights`. Every quadrature weight satisfies `W_c(lambda_k) >= 0` and `sum_k W_c(lambda_k) == 1.000000` for `c in {R, G, B}`, guaranteeing mathematically that any passive spectral albedo `E(lambda) <= 1` produces Rec.709 directional albedo `E_rgb <= (1, 1, 1)` with zero negative-lobe clipping bias.

Every passive exotic BRDF is gated identically on CPU and Metal GPU by `integrateExoticWhiteFurnace` — a **4-Strategy Balance-Heuristic MIS** integrator over Hammersley low-discrepancy samples (default `512` samples, energy ceiling `white_furnace_energy_limit = 1.005`):
1. Cosine-weighted hemisphere (`pdf = l.z / pi`)
2. Isotropic GGX VNDF on `alphaBase` (`sampleGgxVndfIso`)
3. Adaptive secondary strategy: second GGX VNDF (`alphaSpec2` for clearcoat/top-coat) **or** secondary von Mises-Fisher lobe (`vmfCenter2`, `vmfKappa2` for `-1` diffraction order & blue Cauchy dispersion peak)
4. Adaptive primary sharp-lobe strategy: tilted micro-flake GGX VNDF (`sampleGgxVndfFrame` in the stochastic flake normal frame `nf` for car-paint glints) **or** primary von Mises-Fisher lobe (`vmfCenter1 = V` for retroreflectors, `+1` diffraction order for gratings/foils, or mirror return for gemstones)

### 3.2 Seven Exotic Material Families, 14 Optical Sub-Models & 20 Curated Presets

All 20 canonical factory presets are returned by `buildCanonicalExoticMaterialCatalog()` (`kCanonicalExoticPresetCount = 20`) using one unified `128 B` (1 Apple Silicon cache line) `ExoticMaterialDesc`:

| # | `ExoticMaterialKind` | Sub-Modes (`subMode` / `flags`) | Exact Governing Physics Equations (`ExoticMaterialsAndSpecialtyColor.h`) | Curated Factory Presets (`20` Total) |
|---|---|---|---|---|
| **1** | `kExoticDiffractionGrating (1)` | `kGratingLinearGrooves (0)`, `kGratingMorphoLamellae (1)`, `kGratingScarabPhotonic (2)`, `kGratingOpalBragg (3)` | **Linear / Biological Grating:** `d*(sin(ti) + sin(to)) = m*lambda` across `m in {-2,-1,+1,+2}` (`orderW = {0.10, 0.37, 0.37, 0.10}`, `0.94` efficiency) with `diffractionOrderKappa` quadratic pitch scaling (`pitch / 780 nm`), vMF angular lobes normalized by `grazingSafeInvCos(ndotl)`, plus Airy thin-film reflectance for Morpho/Scarab lamellae. **Opal Bragg:** 3D silica-sphere Bragg condition `lambda_B = 2*d*sqrt(n_eff^2 - sin^2(theta_h))` with Gaussian stop-band `sigma = clamp(0.06*d, 14, 45) nm`. | `makeOpticalDiscGratingPreset(false)` (CD `1600 nm`), `makeOpticalDiscGratingPreset(true)` (DVD `740 nm`), `makeMorphoButterflyPreset` (`780 nm` pitch, `210 nm` chitin, `n=1.56`), `makeJewelScarabPreset` (`680 nm`, `320 nm`, `n=1.58`), `makePreciousOpalPreset` (`225 nm`, `n_eff=1.45`) |
| **2** | `kExoticCholestericThermochromic (2)` | Single-handed (`rMax=0.50`) or `kExoticFlagDualHandedCholesteric` (`rMax=0.92`) | Exponential thermal helical pitch contraction `P(T) = P_ref * exp(-k_T * (T - T_ref))`, Fergason oblique Bragg reflection `lambda_B = P(T) * sqrt(n_bar^2 - sin^2(theta_h))`, bandwidth `max(delta_n * P(T), 18 nm)`, flat-top super-Gaussian stop-band `exp(-0.5*u^2*(1 + 0.25*u^2))`, smooth clearing/crystallization window `[minTempC-3, maxTempC+3]`. *(Note: photochromic/electrochromic look-dev variations can drive `viewDirAndTempC.w` with an external UV/voltage control variable without changing the shader ABI.)* | `makeThermochromicCholestericPreset(dualHanded)` (shifts Red `~22°C` → Green `~28°C` → Blue `~35°C`) |
| **3** | `kExoticPearlescentCarPaint (3)` | `kExoticFlagThinFilmOvercoat`, `kExoticFlagEnableFlakeGlints` | Dielectric clearcoat (`n=1.50`), two-way Beer-Lambert coat transmittance (`evalTwoWayFilmTransmittance`), oblique flop blend `(1 - vdoth)^flopExp` modulated by Belcour-Barla mica thin-film (`n=1.56`), plus spatially hashed stochastic micro-flake glints (`nf = normalize(gx, gy, 1)`) normalized by `4 * nfDotV * ndotl` so hemisphere energy stays `<= 1.0`. | `makePearlescentCarPaintPreset` (`n=1.50`, `340 nm` mica pearl, `24 flakes/mm`) |
| **4** | `kExoticRetroreflective (4)` | `kRetroGlassBead (0)`, `kRetroCornerCube (1)` | Backscatter vMF lobe centered on `V` (`kappa = clamp(2 / coneHalfRad^2, 8, 4000)`) divided by reciprocal `max(ndotv, ndotl, 0.05)`. Glass beads apply double-transmission Fresnel `(1 - F_entry)^2`; corner cubes apply sharp triple-face TIR aperture `1.15 * (ndotv*ndotl)^0.5`. | `makeGlassBeadRetroreflectorPreset` (`n=1.92`), `makeCornerCubeRetroreflectorPreset` (`cone=0.045 rad` ≈ `2.58°`) |
| **5** | `kExoticLuminescent (5)` | `kLumFluorescence (0)`, `kLumPhosphorescence (1)`, `kLumBioluminescence (2)` | Passive dielectric GGX + Lambertian BRDF (`<= 1.0`) plus separate active `emissiveAndPeakLambda` channel: **Fluorescence** uses Stokes photon-energy ratio `lambdaEx / lambdaEm`; **Phosphorescence** evaluates bi-exponential trap decay `w_f*exp(-t/tau_f) + (1-w_f)*exp(-t/tau_s)`; **Bioluminescence** evaluates dual-substrate Michaelis-Menten kinetics `(S/(Km+S)) * (O2/(0.15+O2))` × asymmetric thermal enzyme denaturation (`sigmaT = 9°C` above `tOptC`, `16°C` below). Emission persists even when `L` is below horizon (`ndotl <= 0`). | `makeUvFluorescentMineralPreset` (`365 -> 528 nm`), `makeStrontiumAluminatePhosphorPreset` (`tau = 18 s / 180 s`, `520 nm`), `makeLuciferinBioluminescentPreset` (`480 nm`, `tOpt = 22°C`) |
| **6** | `kExoticGemstone (6)` | Sub-modes `0..3` (Diamond, Emerald, Ruby, Sapphire) | 16-bin spectral Cauchy dispersion `evalCauchyIor(lambda, n_D, V_d)`, Stern/Lekner-Dorf internal TIR brilliance `evalLeknerDorfInternalReflection(nLam)`, prism-dispersed pavilion fire shifted by `fireSpread * (nLam - n_D)` along the crown refraction plane, Beer-Lambert body absorption, plus optional `694.3 nm` Cr3+ UV fluorescence. | `makeDiamondGemstonePreset` (`n=2.417, Vd=55.3`), `makeEmeraldGemstonePreset` (`n=1.576, Vd=57.0`), `makeRubyGemstonePreset` (`n=1.770, Vd=72.2`, `694.3 nm` UV glow), `makeSapphireGemstonePreset` (`n=1.770, Vd=72.2`) |
| **7** | `kExoticAnisotropicAndHolographic (7)` | `kAnisoVelvet (0)`, `kAnisoSilk (1)`, `kAnisoBrushedMetal (2)`, `kAnisoHolographicFoil (3)` | **Velvet:** Estevez-Kulla (SIGGRAPH 2017) Charlie micro-fiber sheen (`0.72 * D * V` conservative bound). **Silk:** warp/weft cross-thread blend `hR.y^2 / (hR.x^2 + hR.y^2)` + anisotropic GGX. **Brushed Metal:** tangent-rotated anisotropic GGX conductor (`aspect = sqrt(1 - 0.9*aniso)`). **Holographic Foil:** spatially hashed multi-domain embossed diffraction grating patches (`domAngle`, `domPitch`) routed through `evaluateDiffractionGratingCore`. | `makeAnisotropicVelvetPreset`, `makeAnisotropicSilkPreset` (`aniso=0.72`), `makeBrushedMetalPreset` (`aniso=0.80`), `makeHolographicFoilPreset` (`1100 nm` base pitch, `240 nm` film) |

### 3.3 Seven Historical Film Emulsions & Machado (2009) CVD Pipeline

```mermaid
flowchart LR
    SRC["Linear Rec.709 RGB + Optional NIR (750-900 nm)"] --> EXP["Exposure Scale 2^(EV + extraEv)"]
    EXP --> PROC{"HistoricalFilmProcess (1..7)"}
    PROC -- "1. Technicolor 3-Strip" --> TC["Beamsplitter RGB -> H-D Reversal -> Subtractive CMY Coupler Matrix"]
    PROC -- "2. Kodachrome 64" --> K64["K-14 Positive Reversal (D_max=3.4, Steep Gamma 1.58-1.68)"]
    PROC -- "3. Kodak Tri-X 400" --> TX["Panchromatic + Wratten (#25 Red / #8 Yellow / #11 Green) + Selwyn sqrt(D) Grain"]
    PROC -- "4. Aerochrome III IR" --> IR["Wratten #12 Yellow -> NIR->Red, Red->Green, Green->Blue (Crimson Foliage)"]
    PROC -- "5. Cyanotype (1842)" --> CY["UV/Blue (0.04R+0.16G+0.80B) -> Beer-Lambert Prussian Blue on Cotton Rag"]
    PROC -- "6. Autochrome (1907)" --> AU["Additive Orange / Green / Violet Potato-Starch Mosaic + Pastel Macro"]
    PROC -- "7. Wet-Plate Collodion (1851)" --> WP["Orthochromatic Blue/UV Only (0.03R+0.22G+0.75B) + Silver-Sepia Toning"]
    TC & K64 & TX & IR & CY & AU & WP --> BLEND["Blend With Source (toeShoulderDmax.w)"]
    BLEND --> CVD{"CvdAccessibilityMode"}
    CVD -- "kCvdModeSimulate (1)" --> SIM["Machado (2009) Piecewise Linear-sRGB Matrix (s in 0..1)"]
    CVD -- "kCvdModeDaltonize (2) / Both (3)" --> DALT["Project Lost Error e = src - sim Into Orthogonal Discernible Channel + Optional Luma Lock"]
```

**Calibrated Film Mathematics (`film_detail`):**
- **Hurter-Driffield Negative Density (`hdCurveDensity`):** `D(E) = D_max / (1 + exp(-gamma * (log10(E + 0.015*toe) + 0.72) * (1 + 0.35*shoulder)))`.
- **18% Middle-Gray Reversal Transmittance (`hdReversalTransmittance`):** Anchored at `D_min = 0.02` and `D_mid = 0.7447275` (`-log10(0.18)`) at `E = 0.18`, returning `10^(-D_rev)`.
- **Selwyn Silver-Halide Grain (Tri-X 400):** `rmsGrain = grainAmt * 0.14 * sqrt(max(normD, 0.02)) * (1 - 0.35 * normD^2)`, reproducing real photographic granularity peaking in upper midtones and rolling off in dense highlight shoulders.

### 3.4 Machado et al. (2009) CVD Simulation & Orthogonal Daltonization

`machadoMatrix(deficiencyType, severity01)` interpolates piecewise-linearly across exact published linear-sRGB matrices at severity `0.0` (identity), `0.5` (anomalous trichromacy), and `1.0` (full dichromacy) for `kCvdProtanopia`, `kCvdDeuteranopia`, `kCvdTritanopia`, and `kCvdAchromatopsia` (Rec.709 luminance rows). **Every row sums to exactly `1.000000`**, preserving achromatic whites and neutral grays with zero tint drift across `s in [0, 1]`.

Perceptual Daltonization (`kCvdModeDaltonize`, `kCvdModeDaltonizeAndSimulate`) computes `err = src - simSrc` (strictly `0` on neutral grays!) and projects lost chromatic contrast into orthogonal channels discernible to the viewer:
- **Protanopia / Deuteranopia:** `rgErr = err.x - err.y`; shifts into `(0.15*err.x, -0.25*rgErr + 0.20*err.y, 0.85*rgErr + 0.35*err.z)` (blue-yellow & lightness axis).
- **Tritanopia:** `byErr = err.z - 0.5*(err.x + err.y)`; shifts into `(0.75*byErr + 0.25*err.x, -0.45*byErr + 0.20*err.y, 0.15*err.z)` (red-green axis).
- **Achromatopsia:** `dY = 0.45*err.x - 0.35*err.z`; converts iso-luminant chroma differences into luminance separation `(dY, dY, dY)`.
- **Optional Luminance Lock (`preserveLuminance`):** Rescales daltonized RGB by `clamp(srcLuma / newLuma, 0.65, 1.45)` (skipped for Achromatopsia, where luminance separation is the carrier).

---

## 4. Runtime Procedural Geometry (`RuntimeProceduralGeometry`)

- **Source Files:** `Engine/Geometry/RuntimeProceduralGeometry.h`, `Engine/Geometry/RuntimeProceduralGeometry.hpp`
- **Config File:** `Engine/Config/Geometry/runtime_procedural_geometry_config.json` (registry load key `"Geometry/RuntimeProceduralGeometry"`)
- **Namespace:** `engine::geometry::procedural`

Pure C++20 double-precision geometric kernels returning zero-allocation typed errors via `ProcResult<T>` (`engine::fx::Result<T, ProceduralError>` with `ProceduralErrorCode`: `kProcOk`, `kProcDisabled`, `kProcEmptyInput`, `kProcInvalidTopology`, `kProcInvalidParameter`, `kProcNonFiniteInput`, `kProcBudgetExceeded`, `kProcDegenerateGeometry`).

### 4.1 Procedural Generation, Extraction, UV Atlas & Decimation Pipeline

```mermaid
flowchart LR
    subgraph SRC["Parametric & Implicit Generators"]
        A1["BSP Boolean CSG (Union / Intersect / Diff -> Weld -> T-Junction Split)"]
        A2["SubD Refinement (Loop Triangle + Catmull-Clark Quad + Hoppe Creases)"]
        A3["NURBS (Cox-de Boor Rational Eval, Boehm Knot Insert, Adaptive Tensor Tess)"]
        A4["Hermite Dual-Contouring SDF (Secant + 12-Step Bisect -> Givens-QR + SVD QEF)"]
    end

    subgraph UVP["Automatic UV Unwrapping & Atlas Packing (unwrapAndPackUvs)"]
        U1["Area-Seeded Normal-Angle Chart Segmentation (uv_chart_normal_angle_deg)"]
        U2["Planar + Matrix-Free CG LSCM Parameterization (Levy et al. 2002)"]
        U3{"Flipped Tri OR Distortion > uv_max_chart_distortion?"}
        U4["Deterministic 3D PCA Centroid Bisection + Re-Connect"]
        U5["2D PCA Rect Alignment + 32-Step Binary-Search Skyline Bin Pack (Gutter Guard)"]
        U1 --> U2 --> U3
        U3 -- "Yes" --> U4 --> U2
        U3 -- "No" --> U5
    end

    subgraph SIMP["Simplification & GPU Export"]
        Q1["Garland-Heckbert SymMat4 QEM Edge-Collapse Queue (Boundary Planes + Link Condition + Normal-Flip Guard)"]
        Q2["auditMesh (Watertight, Manifold, Bowtie Umbrella Check, Euler Chi, Signed Volume)"]
        Q3["48 B ProceduralVertexGpu + 32 B ProceduralUvChartGpu + 48 B ProceduralMeshSummaryGpu"]
        Q1 --> Q2 --> Q3
    end

    A1 & A2 & A3 & A4 --> U1
    U5 --> Q1
```

### 4.2 Deep Algorithm & Invariant Breakdowns

1. **BSP Boolean CSG (`booleanCsg(meshA, meshB, op)`):**
   - Builds deterministic balanced BSP trees over double-precision polygons (`16` strided splitter candidates scored by `splits*4 + |front - back|`, falling back to median-centroid spatial bisection on convex face sets to prevent `O(N)` degenerate trees).
   - Canonical lexicographic endpoint ordering (`lexLess`) during spanning edge splits guarantees bit-identical intersection coordinates across adjacent opposite half-edges.
   - Post-boolean cleanup runs spatial-hash vertex welding (`csg_weld_epsilon = 1e-5`), deterministic T-junction edge splitting (`splitTJunctionsImpl`), and full `auditMesh` verification (watertight, Euler characteristic `chi = V - E + F`, positive signed volume).
2. **Loop & Catmull-Clark Subdivision (`subdivideLoop`, `subdivideCatmullClark`):**
   - Implements Warren/Loop triangle stencils and Catmull-Clark arbitrary-polygon-to-quad stencils with Hoppe semi-sharp crease rules (`sharpness` capped at `subd_crease_sharpness_cap = 10.0`, decremented by `1.0` per level unless pinned at the cap; corner vertices with `>= 3` sharp edges stay pinned, `2` sharp edges follow the `0.75 / 0.125 / 0.125` B-spline crease stencil).
   - Computes exact analytical limit normals (`computeLoopLimitNormals`, `computeCatmullClarkLimitNormals`) and exports both `PolygonMesh quadMesh` and shortest-diagonal triangulated `ProceduralMesh triangleMesh`.
3. **NURBS Curves & Tensor-Product Surfaces (`evaluateNurbs*`, `insertNurbs*`, `tessellateNurbs*`):**
   - Uses Piegl & Tiller Algorithm A2.3 (`dersBasisFuns`) for simultaneous basis and rational first derivatives (`(Ad - pos*Wd) / W`), Algorithm A5.1 (`insertKnot1D`) for exact shape-preserving Boehm knot insertion in homogeneous `D4` space, and curvature-adaptive subdivision (`sagitta > flatEps || 1 - dot(t0, t1) > flatEps`) emitting T-junction-free tensor grids.
   - Built-in analytic constructors: `makeBoxQuadMesh`, `makeBoxMesh`, `makeIcoSphereMesh`, `makeTorusQuadMesh`, `makeNurbsCircle`, `makeNurbsCylinder`, `makeNurbsTorus`.
4. **Hermite Dual-Contouring SDF (`dualContourSdf(SdfFn&&, DualContouringParams)`):**
   - **Why Hermite Dual-Contouring instead of Marching Cubes:** Marching Cubes places vertices solely along grid edges, beveling every sharp cube corner and crease. OrraMetal's `dualContourSdf` accepts either scalar `double(x,y,z)` SDFs (with central-difference gradient `dc_gradient_epsilon = 1e-4`) or analytic `HermiteSample(x,y,z)` callables, refines each sign-changing grid edge via a linear secant step (exact on planar faces!) plus `dc_hermite_bisection_steps = 12` bisection steps, accumulates Hermite planes via Givens QR factorization inside `QefSolver`, and solves the mass-point-shifted normal equations with 32-sweep `3×3` symmetric Jacobi SVD truncated at `dc_qef_svd_tolerance = 1e-6`. Out-of-cell minimizers compare AABB clamping, ray-AABB intersection from the mass point, and the mass point itself, recovering misaligned sharp corners to **`0.000000e+00`** error.
5. **Automatic UV Unwrapping & Skyline Atlas Packing (`unwrapAndPackUvs`):**
   - Segments manifold triangles deterministically (seeded by largest triangle area first) under `uv_chart_normal_angle_deg = 45.0°`.
   - Parameterizes each chart with `kUvProjectionPlanar`, `kUvProjectionLscm` (matrix-free Conjugate Gradient solver for Levy et al. 2002 Cauchy-Riemann conformal energy pinning the two farthest boundary vertices), or `kUvProjectionAutoBest` (picks lower `max(angleDistortion, areaDistortion)`).
   - Rejects any flipped UV triangle (`uvArea <= 1e-15`) or distortion exceeding `uv_max_chart_distortion = 1.35`, deterministically bisecting offending charts along their longest 3D PCA covariance axis until acceptable.
   - Normalizes each chart to true 3D surface area (uniform texel density), rotates to 2D PCA principal axes, and packs via 32-step binary-search Skyline bin packing with `0°/90°` rotation and `uv_gutter_pixels = 4` padding, auditing `outOfBoundsUvCount == 0` and `overlappingChartPairs == 0`.
6. **Garland-Heckbert QEM Decimation & Manifold Audit (`decimateQem`, `auditMesh`, `weldVertices`):**
   - Accumulates area-weighted symmetric `4×4` plane quadrics (`SymMat4`, 10 doubles) per vertex plus perpendicular boundary constraint planes scaled by `qem_boundary_penalty_weight * edgeLen` (`1000.0`) when `preserveBoundaries = true`.
   - Every candidate edge collapse is validated against the **topological link condition** (`|N(u) ∩ N(v)| == sharedTriangles`), boundary-chord pinch guard, `>2`-face non-manifold edge prevention, duplicate triangle guard, and normal-flip rejection (`dot(oldN, newN) >= qem_max_normal_flip_cos = 0.25`).
   - `auditMesh` additionally walks every vertex's incident triangle umbrella via DFS to detect bowtie/pinch non-manifold vertices.

---

## 5. Volumetric Beams, Forcefields & Species-Aged Fluid Decals (`VolumetricBeamsAndFluidDecals`)

- **Source Files:** `Engine/Render/VFX/VolumetricBeamsAndFluidDecals.h`, `Engine/Render/VFX/VolumetricBeamsAndFluidDecals.hpp`, `Engine/Render/VFX/VolumetricBeamsAndFluidDecals.metal`
- **Config File:** `Engine/Config/Render/VFX/volumetric_beams_and_fluid_decals_config.json` (registry load key `"Render/VFX/VolumetricBeamsAndFluidDecals"`)
- **Namespace:** `engine::render::vfx`
- **Coordinate Convention:** Right-handed Z-up (`+Z` zenith), SI meters (`m`), seconds (`s`), Kelvin (`K`) / Celsius (`°C`).

### 5.1 `PhysicalFieldBus` Ingestion, Zero-Alloc LRU Ring & 4-Pass Metal Sequence

```mermaid
sequenceDiagram
    participant Bus as "PhysicalFieldBus (Deposits, Pressure, Thermal, SDF)"
    participant Sys as "VolumetricBeamsAndFluidDecalsSystem (Pure C++20)"
    participant Lru as "PersistentDecalLruRing (O(1) Ring, 0 Allocs)"
    participant Gpu as "VolumetricBeamsAndFluidDecalsGpu (Metal 3.1)"

    Sys->>Bus: "ingestPhysicalFieldBus(bus)"
    Bus-->>Sys: "SurfaceDepositEventGpu -> sample GeometrySdf normal + ThermalSample T/RH"
    Sys->>Lru: "spawnDecal() -> O(1) emplace or LRU tail eviction (0 heap allocs)"
    Bus-->>Sys: "PressureImpulseEventGpu -> spawnShockwave(overpressure, supersonic flag)"
    Bus-->>Sys: "sampleVelocityPressure() + sampleThermal() -> update active ThermalHazeVolumeGpu"
    Sys->>Sys: "step(dtSec) -> decay lightning, expand ripples & shockwaves, advance decal age"
    Gpu->>Sys: "uploadFromSystem(sys) -> 0-alloc memcpy into shared MTLBuffers"
    Gpu->>Gpu: "Pass 1 (8x8): vfxEvalBeamsAndLightningKernel -> beamHdrTex_ + beamHdrOutBuf_"
    Gpu->>Gpu: "Pass 2 (8x8): vfxEvalForcefieldsKernel -> shieldHdrTex_ + shieldUvRefractOutBuf_"
    Gpu->>Gpu: "Pass 3 (8x8): vfxProjectFluidDecalsKernel -> decalAlbedoRoughTex_ + decalOutBuf_"
    Gpu->>Gpu: "Pass 4 (8x8): vfxEvalShockwaveAndHeatHazeKernel -> distortedTex_ + distortionUvOutBuf_"
```

### 5.2 Analytical Volumetric Beams & Deterministic Branched Fractal Lightning

- **Capsule / Tapered-Cone Beams (`evalVolumetricBeamScalar`):** Solves exact ray-segment closest approach `(tRay, sSeg)` clamped to `[0, maxRayT]` (supporting scene depth occlusion via `kVfxFrameFlagUseDepthOcclusion`), linearly interpolates tapered radius `coreR = rA + (rB - rA)*sSeg`, computes sharp core glow `(coreR^2 / (coreR^2 + dMinSq))^falloffPow`, and adds the closed-form Lorentzian volumetric path integral across `[tRay - halfSpan, tRay + halfSpan]` using `atan(sinAxis * dt / a)` modulated by `4*pi * evalHenyeyGreenstein(cosAxis, phaseG)`.
- **Branched Fractal Lightning (`spawnBranchedLightning`):** Generates deterministic zero-allocation PCG midpoint displacement inside stack-allocated `std::array<simd_float3, 129>` (`depth in [1..7]` -> `2..128` contiguous leader segments with `0.00e+00` joint gap) and iteratively expands up to `4` recursive fork generations in a `128`-slot stack queue (`kMaxForkStackJobs = 128`). During `step(dtSec)`, segments decay as `exp(-ageNorm * 2.2 * (1 + 1.35 * generation))` with 95 rad/s plasma flicker so forks fade significantly faster than the primary leader, while `vfxEvalBeamsAndLightningKernel` desaturates the centerline toward hot white (`mix(color, white, 0.75 * coreSharp)`).

### 5.3 Geodesic Hex-Lattice Forcefields & Damped Impact Ripples

`vfxEvalForcefieldsKernel` analytically ray-intersects each active `ForcefieldDomeGpu`, computes pinch-free cube-face tangent coordinates (`sphereCubeFaceUv`), evaluates an exact pointy-top hexagonal distance field (`evalHexLattice`), and sums:
- **Fresnel Rim + Lattice Glow:** `(1 - |dot(N, V)|)^fresnelPower` boosted along hex edges.
- **Damage Crack Veins & Flicker (`integrity < 1`):** 3-octave fBm veins around `|fbm - 0.5|` pulsed at `crackFlickerFreqHz` with orange-amber energy bleed.
- **Depth-Seam Glow:** Smooth contact highlight within `seamWidthM` of opaque scene depth.
- **Geodesic Impact Ripples (`evalForcefieldRippleWave`):** Great-circle distance `d = R * acos(dot(N, impDir))` drives `A * sin(k*d - w*t) * exp(-D*t) * exp(-((d - curR)/bw)^2)`, contributing both hex-edge HDR emission and tangent-projected screen UV refraction.

### 5.4 Persistent `O(1)` LRU OBB Decals & `LiquidSpeciesGpu` Aging Kinetics

`PersistentDecalLruRing` maintains an intrusive index-linked LRU list (`slots_`, `occupied_`, `prev_`, `next_`, `generation_`) delivering `O(1)` `emplace()`, `touch()`, and tail eviction with **zero heap allocations**. In `vfxProjectFluidDecalsKernel`, each active `ProjectedDecalGpu` (`128 B`):
1. Transforms G-buffer world position into local `[-1, 1]^3` OBB coordinates and rejects out-of-box samples strictly.
2. Enforces grazing normal cutoff (`dot(curNormal, projNormal) > normalFadeCosMin`) with smooth angle and Z-depth fade.
3. Evaluates style-specific procedural masks (`kDecalStyleFluidPuddle`, `kDecalStyleBloodSplatter`, `kDecalStyleScorch`, `kDecalStyleBulletHole`, `kDecalStyleCrater` with raised radial rim normal perturbation, `kDecalStyleFootprint` with heel/arch/ball/tread SDF, `kDecalStyleOilSlick`).
4. For `kDecalFlagUseLiquidSpecies`, maps `PhysicalFieldBus::LiquidSpeciesId` via `fieldBusSpeciesToThermoKind` to `thermo::LiquidSpeciesGpu`, evaluates moisture evaporation `evalDecalRemainingWetness` (`w0 * exp(-evap * volatility * max(1-RH, 0.02) * exp(0.055*(T-20)) * ageSec)`), queries `evalSpeciesAgeOptics` (oxyhemoglobin → methemoglobin blood oxidation darkening & crusting, coffee-ring rim pinning, Kubelka-Munk turbid scattering, two-way Beer-Lambert film absorption, and Belcour-Barla oil thin-film iridescence).

### 5.5 Friedlander Blast Shockwaves & Buoyant Convective Thermal Heat Haze

- **Friedlander Shockwaves (`evalFriedlanderWave`):** Computes normalized shell coordinate `tau = (frontR - rDistM) / shellThicknessM`: smooth Hermite shock rise on `[-0.15, 0]`, exact Friedlander overpressure + rarefaction waveform `(1 - tau) * exp(-b * tau)` with tail fade on `[0, 3.5]`, radially symmetric screen-space UV displacement, and optional supersonic Wilson-cloud condensation tint (`kShockwaveFlagSupersonicCondensation`).
- **Buoyant Convective Heat Haze:** Projects rays against each downwind-advected vertical plume axis, scales refractivity via Gladstone-Dale thermal contrast `deltaT / (293.15 + deltaT)`, and offsets scene UVs using the screen-projected finite-difference gradient of 3D advected value noise (`safeUvOff` clamped to `[-0.25, +0.25]`), bilinearly resampling `sceneColorIn`.

---

## 6. Exact Metal 3.1 Shader & Shared POD Buffer ABI Reference

### 6.1 `Stylized2DPortalXrSensor.metal` (8 Compute Kernels)

| Kernel Function (`Stylized2DPortalXrSensor.metal`) | Dispatch & Threadgroup | `[[buffer(N)]]` Bindings (Exact Types & `sizeof`) | `[[texture(0)]]` & Threadgroup SRAM |
|---|---|---|---|
| `nprStylizedPassKernel` | `dispatchThreads(w, h, 1)` · TG `16×8×1` | `b0`: `constant NprParamsGpu&` (`128 B`, `setBytes`) · `b1`: `device const NprScenePixelGpu*` (`64 B`) · `b2`: `device float4*` (`outPixels`) | `t0`: `RGBA16Float` write (`sharedOutTex_`) · SRAM: `0 B` |
| `render2DScenePassKernel` | `dispatchThreads(w, h, 1)` · TG `16×8×1` | `b0`: `constant Scene2DParamsGpu&` (`80 B`) · `b1`: `Sprite2DGpu*` (`96 B`) · `b2`: `Light2DGpu*` (`48 B`) · `b3`: `ShadowOccluder2DGpu*` (`32 B`) · `b4`: `TileCell2DGpu*` (`16 B`) · `b5`: `float4*` (`outPixels`) | `t0`: `RGBA16Float` write (`sharedOutTex_`) · SRAM: `0 B` |
| `gsProjectAndBinKernel` | `dispatchThreads(splatCount, 1, 1)` · TG `128×1×1` | `b0`: `constant GaussianSplatParamsGpu&` (`208 B`) · `b1`: `GaussianSplat3DGpu*` (`48 B`) · `b2`: `ProjectedSplat2DGpu*` (`64 B`) · `b3`: `atomic_uint*` (`tileCounts`, Private, blit-zeroed) · `b4`: `uint*` (`tileSplatIndices`, Private) | None · SRAM: `0 B` |
| `gsSortAndCompositeTileKernel` | `dispatchThreadgroups(tX, tY, 1)` · TG `16×16×1` | `b0`: `constant GaussianSplatParamsGpu&` (`208 B`) · `b1`: `ProjectedSplat2DGpu*` (`64 B`) · `b2`: `const uint*` (`tileCounts`) · `b3`: `const uint*` (`tileSplatIndices`) · `b4`: `float4*` (`outPixels`, `.w = transmittance`) | `t0`: `RGBA16Float` write · SRAM: `float tgDepth[256]` + `uint tgIdx[256]` = **`2,048 B`** |
| `portalObliqueProjectKernel` | `dispatchThreads(w, h, 1)` · TG `16×8×1` | `b0`: `constant PortalRenderParamsGpu&` (`176 B`) · `b1`: `PortalSampleInputGpu*` (`32 B`) · `b2`: `float4*` (`outPixels`, `.w = zNdc` or `-1.0f` rejected) | `t0`: `RGBA16Float` write · SRAM: `0 B` |
| `xrClassifyFoveationTilesKernel` | `dispatchThreads(tX, tY, 1)` · TG `8×8×1` | `b0`: `constant XrEyeViewGpu&` (`256 B`) · `b1`: `uint8_t*` (`outTileTiers`) · `b2`: `atomic_uint*` (`XrFoveaStatsGpu`, `16 B`, blit-zeroed) | None · SRAM: `0 B` |
| `xrFoveatedShadeKernel` | `dispatchThreadgroups(tX, tY, 1)` · TG `16×16×1` | `b0`: `constant XrEyeViewGpu&` (`256 B`) · `b1`: `const uint8_t*` (`tileTiers`) · `b2`: `float4*` (`outPixels`, `.w = rateMult`) | `t0`: `RGBA16Float` write · SRAM: `float3 tgColor[16][16]` = **`4,096 B`** |
| `multiSensorVisionKernel` | `dispatchThreads(w, h, 1)` · TG `16×8×1` | `b0`: `constant SensorModeParamsGpu&` (`128 B`) · `b1`: `SensorPixelInputGpu*` (`64 B`, embeds `24 B` `ThermalSample`) · `b2`: `float4*` (`outPixels`, `.w = outDiag`) | `t0`: `RGBA16Float` write · SRAM: `0 B` |

### 6.2 `ExoticMaterialsAndSpecialtyColor.metal` (4 Compute Kernels)

| Kernel Function (`ExoticMaterialsAndSpecialtyColor.metal`) | Dispatch & Threadgroup | `[[buffer(N)]]` Bindings (Exact Types & `sizeof`) |
|---|---|---|
| `exoticMaterialBrdfBatchKernel` | `dispatchThreads(n, 1, 1)` · TG `min(gpu_batch_threadgroup_size [256], pso.maxTotalThreadsPerThreadgroup)` | `b0`: `constant ExoticBatchUniforms&` (`16 B`) · `b1`: `const ExoticMaterialDesc*` (`128 B`) · `b2`: `const ExoticMaterialSampleInput*` (`64 B`) · `b3`: `ExoticMaterialEval*` (`48 B`) |
| `exoticMaterialWhiteFurnaceKernel` | `dispatchThreads(n, 1, 1)` · TG `min(256, maxTG)` | `b0`: `constant ExoticBatchUniforms&` (`16 B`) · `b1`: `const ExoticMaterialDesc*` (`128 B`) · `b2`: `const ExoticWhiteFurnaceQuery*` (`32 B`) · `b3`: `ExoticWhiteFurnaceResult*` (`32 B`) |
| `historicalFilmEmulsionBatchKernel` | `dispatchThreads(n, 1, 1)` · TG `min(256, maxTG)` | `b0`: `constant FilmBatchUniforms&` (`80 B`) · `b1`: `const FilmSampleInput*` (`32 B`) · `b2`: `FilmSampleOutput*` (`32 B`) |
| `cvdAccessibilityBatchKernel` | `dispatchThreads(n, 1, 1)` · TG `min(256, maxTG)` | `b0`: `constant CvdBatchUniforms&` (`48 B`) · `b1`: `const float4*` (`inColors`, `16 B`) · `b2`: `CvdSampleOutput*` (`32 B`) |

### 6.3 `VolumetricBeamsAndFluidDecals.metal` (4 Compute Kernels)

All four kernels are dispatched by `VolumetricBeamsAndFluidDecalsGpu::dispatch2D` using `dispatchThreadgroups((w+7)/8, (h+7)/8, 1)` with uniform `8×8×1` threadgroups (`64` threads/TG):

| Kernel Function (`VolumetricBeamsAndFluidDecals.metal`) | `[[buffer(N)]]` Bindings (Exact Types & `sizeof`) | `[[texture(0)]]` (`RGBA16Float` Private) |
|---|---|---|
| `vfxEvalBeamsAndLightningKernel` | `b0`: `constant VfxFrameUniforms&` (`112 B`) · `b1`: `const VolumetricBeamGpu*` (`64 B`) · `b2`: `const LightningSegmentGpu*` (`64 B`) · `b3`: `const float*` (`sceneDepthM`) · `b4`: `float4*` (`outHdrBuffer`) | `t0`: `beamHdrTex_` (`access::write`) |
| `vfxEvalForcefieldsKernel` | `b0`: `constant VfxFrameUniforms&` (`112 B`) · `b1`: `const ForcefieldDomeGpu*` (`80 B`) · `b2`: `const ForcefieldRippleGpu*` (`64 B`) · `b3`: `const float*` (`sceneDepthM`) · `b4`: `float4*` (`outShieldHdr`) · `b5`: `float2*` (`outShieldUvRefract`) | `t0`: `shieldHdrTex_` (`access::write`) |
| `vfxProjectFluidDecalsKernel` | `b0`: `constant VfxFrameUniforms&` (`112 B`) · `b1`: `const VfxSurfaceSampleGpu*` (`48 B`) · `b2`: `const ProjectedDecalGpu*` (`128 B`) · `b3`: `const thermo::LiquidSpeciesGpu*` (`speciesTable`) · `b4`: `VfxDecalOutputGpu*` (`48 B`) | `t0`: `decalAlbedoRoughTex_` (`access::write`) |
| `vfxEvalShockwaveAndHeatHazeKernel` | `b0`: `constant VfxFrameUniforms&` (`112 B`) · `b1`: `const ShockwaveRingGpu*` (`64 B`) · `b2`: `const ThermalHazeVolumeGpu*` (`64 B`) · `b3`: `const float4*` (`sceneColorIn`) · `b4`: `float2*` (`outUvOffset`) · `b5`: `float4*` (`outDistortedColor`) | `t0`: `distortedTex_` (`access::write`) |

### 6.4 Complete Cross-Subsystem `static_assert`-Verified POD ABI Dictionary

| Subsystem Header | Struct Name | Exact `sizeof` | Alignment / Contract Notes |
|---|---|---:|---|
| `Stylized2DPortalXrSensor.h` | `NprScenePixelGpu` / `NprParamsGpu` | `64 B` / `128 B` | `trivially_copyable` & `standard_layout` |
| `Stylized2DPortalXrSensor.h` | `Sprite2DGpu` / `Light2DGpu` / `ShadowOccluder2DGpu` / `TileCell2DGpu` / `Scene2DParamsGpu` | `96 B` / `48 B` / `32 B` / `16 B` / `80 B` | 16 B SIMD vector layout |
| `Stylized2DPortalXrSensor.h` | `GaussianSplat3DGpu` / `ProjectedSplat2DGpu` / `GaussianSplatParamsGpu` | `48 B` / `64 B` / `208 B` | Compact 48 B fp16+snorm16+snorm8 splat |
| `Stylized2DPortalXrSensor.h` | `PortalDescGpu` / `PortalSampleInputGpu` / `PortalRenderParamsGpu` | `160 B` / `32 B` / `176 B` | Column-major `simd_float4x4` |
| `Stylized2DPortalXrSensor.h` | `XrEyeViewGpu` / `XrFoveaStatsGpu` | `256 B` / `16 B` | `tilesX \| (tilesY << 16)` packed |
| `Stylized2DPortalXrSensor.h` | `SensorPixelInputGpu` / `SensorModeParamsGpu` | `64 B` / `128 B` | Embeds `24 B` `ThermalSample` at `0..23` |
| `ExoticMaterialsAndSpecialtyColor.h` | `ExoticMaterialDesc` / `ExoticMaterialSampleInput` / `ExoticMaterialEval` | `128 B` / `64 B` / `48 B` | `ExoticMaterialDesc` = 1 M5 Max cache line |
| `ExoticMaterialsAndSpecialtyColor.h` | `ExoticWhiteFurnaceQuery` / `ExoticWhiteFurnaceResult` | `32 B` / `32 B` | CPU & GPU 4-strategy MIS parity |
| `ExoticMaterialsAndSpecialtyColor.h` | `HistoricalFilmParams` / `FilmSampleInput` / `FilmSampleOutput` | `64 B` / `32 B` / `32 B` | Linear Rec.709 + NIR `.w` channel |
| `ExoticMaterialsAndSpecialtyColor.h` | `CvdAccessibilityParams` / `CvdSampleOutput` | `32 B` / `32 B` | Machado (2009) linear-sRGB |
| `ExoticMaterialsAndSpecialtyColor.h` | `ExoticBatchUniforms` / `FilmBatchUniforms` / `CvdBatchUniforms` | `16 B` / `80 B` / `48 B` | Passed via `setBytes:atIndex:0` |
| `RuntimeProceduralGeometry.h` | `ProceduralVertexGpu` / `ProceduralUvChartGpu` / `ProceduralMeshSummaryGpu` | `48 B` / `32 B` / `48 B` | `p(3), n(3), t(4), uv(2)` fp32 layout |
| `VolumetricBeamsAndFluidDecals.h` | `VolumetricBeamGpu` / `LightningSegmentGpu` / `ForcefieldDomeGpu` / `ForcefieldRippleGpu` | `64 B` / `64 B` / `80 B` / `64 B` | All `alignof == 16` |
| `VolumetricBeamsAndFluidDecals.h` | `ProjectedDecalGpu` / `ShockwaveRingGpu` / `ThermalHazeVolumeGpu` | `128 B` / `64 B` / `64 B` | `ProjectedDecalGpu` = 1 cache line |
| `VolumetricBeamsAndFluidDecals.h` | `VfxSurfaceSampleGpu` / `VfxDecalOutputGpu` / `VfxFrameUniforms` | `48 B` / `48 B` / `112 B` | All `alignof == 16` |

---

## 7. Mirrored JSON Schemas, Partial Override Recipes & Zero-Cost Disabled-Path Guarantees

### 7.1 Complete Mirrored Schema Summary & Cross-Field Invariants

#### A. `stylized2_d_portal_xr_sensor_config.json` (`"Render/Modes/Stylized2DPortalXrSensor"`, 73 keys)

**Cross-field invariants (`fromConfig`):** `npr_outline_taper_far_m > npr_outline_taper_near_m`, `npr_outline_width_near_px >= npr_outline_width_far_px`, `xr_far_plane_m > xr_near_plane_m`, `xr_fovea_mid_radius_uv > xr_fovea_inner_radius_uv`, `xr_fovea_inner_rate >= xr_fovea_mid_rate >= xr_fovea_outer_rate`, `sensor_thermal_max_temp_k > sensor_thermal_min_temp_k`, `sensor_thermal_lambda_max_um > sensor_thermal_lambda_min_um`, `sensor_nvg_bloom_threshold <= sensor_nvg_auto_gate_ceiling`, and `gs_max_splats_per_tile` must be a **power of two** in `[16, 256]`.

| Group | Exact JSON Keys (Default · Validated Range) |
|---|---|
| **Viewport** | `render_width` (`640`, `[32, 3840]`), `render_height` (`360`, `[32, 2160]`) |
| **NPR (`npr_*`)** | `npr_cel_band_count` (`4`, `[2, 16]`), `npr_cel_band_smoothness` (`0.04`, `[0.001, 0.45]`), `npr_cel_shadow_floor` (`0.22`, `[0, 0.9]`), `npr_hair_spec_power` (`48.0`, `[2, 256]`), `npr_hair_spec_shift` (`0.15`, `[-1, 1]`), `npr_hair_spec_strength` (`0.65`, `[0, 4]`), `npr_rim_power` (`3.0`, `[0.5, 16]`), `npr_rim_intensity` (`0.55`, `[0, 4]`), `npr_rim_threshold` (`0.35`, `[0, 0.95]`), `npr_depth_edge_threshold` (`0.08`, `[0.001, 4]`), `npr_normal_edge_threshold` (`0.35`, `[0.01, 2]`), `npr_outline_width_near_px` (`2.5`, `[0.5, 8]`), `npr_outline_width_far_px` (`0.75`, `[0.25, 8]`), `npr_outline_taper_near_m` (`2.0`, `[0.1, 500]`), `npr_outline_taper_far_m` (`30.0`, `[0.2, 5000]`), `npr_ink_strength` (`0.92`, `[0, 1]`), `npr_hatch_scale_px` (`8.0`, `[2, 64]`), `npr_hatch_strength` (`0.55`, `[0, 1]`), `npr_kuwahara_radius_px` (`3.0`, `[1, 4]`), `npr_kuwahara_anisotropy` (`0.5`, `[0, 1]`), `npr_halftone_freq_px` (`6.0`, `[2, 32]`), `npr_halftone_strength` (`0.45`, `[0, 1]`), `npr_halftone_angle_deg` (`45.0`, `[0, 360]`) |
| **2D (`pipeline2d_*`)** | `pipeline2d_max_sprites` (`4096`, `[16, 65536]`), `pipeline2d_max_lights` (`128`, `[1, 1024]`), `pipeline2d_max_occluders` (`256`, `[1, 4096]`), `pipeline2d_max_tile_cols` (`64`, `[4, 512]`), `pipeline2d_max_tile_rows` (`64`, `[4, 512]`), `pipeline2d_shadow_ray_bias_px` (`0.5`, `[0.01, 16]`) |
| **3DGS (`gs_*`)** | `gs_max_splats` (`16384`, `[16, 262144]`), `gs_max_splats_per_tile` (`256`, PoT `[16, 256]`), `gs_lowpass_filter_eps` (`0.3`, `[0.01, 4]`), `gs_min_alpha_cutoff` (`0.0039215686`, `[1e-5, 0.2]`), `gs_early_out_transmittance` (`0.001`, `[1e-5, 0.1]`), `gs_max_alpha_clamp` (`0.99`, `[0.5, 1]`), `gs_tan_half_fov_clamp` (`1.3`, `[0.5, 4]`) |
| **Portals (`portal_*`)** | `portal_max_portals` (`32`, `[1, 256]`), `portal_max_recursion_depth` (`4`, `[1, 8]`), `portal_oblique_clip_bias` (`0.001`, `[0, 0.25]`), `portal_recursion_attenuation` (`0.96`, `[0.5, 1]`) |
| **XR (`xr_*`)** | `xr_default_ipd_m` (`0.063`, `[0.045, 0.085]`), `xr_default_vergence_m` (`2.5`, `[0.25, 100]`), `xr_near_plane_m` (`0.05`, `[0.005, 5]`), `xr_far_plane_m` (`500.0`, `[5, 50000]`), `xr_fovea_inner_radius_uv` (`0.16`, `[0.02, 0.5]`), `xr_fovea_mid_radius_uv` (`0.34`, `[0.05, 0.9]`), `xr_fovea_inner_rate` (`1.0`, `[0.25, 1]`), `xr_fovea_mid_rate` (`0.5`, `[0.125, 1]`), `xr_fovea_outer_rate` (`0.25`, `[0.0625, 1]`) |
| **Sensors (`sensor_*`)** | Thermal: `sensor_thermal_min_temp_k` (`270`, `[50, 1000]`), `sensor_thermal_max_temp_k` (`340`, `[100, 4000]`), `sensor_thermal_ambient_temp_k` (`290`, `[100, 1000]`), `sensor_thermal_lambda_min_um` (`8.0`, `[1, 20]`), `sensor_thermal_lambda_max_um` (`14.0`, `[2, 30]`), `sensor_thermal_default_emissivity` (`0.95`, `[0.05, 1]`), `sensor_thermal_atm_extinction_per_km` (`0.15`, `[0, 10]`), `sensor_thermal_netd_k` (`0.04`, `[0, 2]`). NVG: `sensor_nvg_tube_gain` (`6.0`, `[0.5, 1000]`), `sensor_nvg_shot_noise_sigma` (`0.04`, `[0, 1]`), `sensor_nvg_auto_gate_ceiling` (`1.0`, `[0.1, 4]`), `sensor_nvg_bloom_threshold` (`0.72`, `[0.05, 4]`). Sonar: `sensor_sonar_pulse_width_m` (`1.5`, `[0.1, 20]`), `sensor_sonar_max_range_m` (`120.0`, `[5, 2000]`), `sensor_sonar_absorption_per_m` (`0.015`, `[0, 1]`). LIDAR: `sensor_lidar_sector_half_deg` (`18.0`, `[1, 180]`), `sensor_lidar_elevation_rings` (`32`, `[4, 256]`), `sensor_lidar_max_range_m` (`150.0`, `[5, 2000]`). X-Ray: `sensor_xray_incident_intensity` (`1.0`, `[0.1, 100]`), `sensor_xray_attenuation_scale` (`1.0`, `[0.05, 20]`), `sensor_xray_min_transmittance` (`0.005`, `[0, 0.25]`) |

#### B. `exotic_materials_and_specialty_color_config.json` (`"Materials/Exotic/ExoticMaterialsAndSpecialtyColor"`, 21 keys)

| JSON Key | Default | Validated Range / Allowed Strings |
|---|---|---|
| `enable_exotic_materials` / `enable_historical_film` / `enable_cvd_accessibility` | `false` / `false` / `false` | `bool` (opt-in zero-cost defaults) |
| `default_film_process` | `"none"` | `"none"`, `"technicolor_3strip"`, `"kodachrome_64"`, `"kodak_trix_400"`, `"kodak_aerochrome_ir"`, `"cyanotype"`, `"autochrome"`, `"wet_plate_collodion"` |
| `default_lens_filter` | `"none"` | `"none"`, `"red_25"`, `"yellow_8"`, `"green_11"` |
| `default_cvd_deficiency` | `"none"` | `"none"`, `"protanopia"`, `"deuteranopia"`, `"tritanopia"`, `"achromatopsia"` |
| `default_cvd_mode` | `"disabled"` | `"disabled"`, `"simulate"`, `"daltonize"`, `"daltonize_and_simulate"` |
| `default_cvd_severity` / `default_daltonization_strength` | `0.0` / `0.85` | `[0.0, 1.0]` / `[0.0, 1.0]` |
| `cvd_preserve_luminance` / `cvd_gamut_clamp_max` | `true` / `1.0` | `bool` / `[1.0, 100.0]` |
| `white_furnace_energy_limit` / `white_furnace_samples` | `1.005` / `512` | `[1.0, 1.05]` / `[64, 16384]` |
| `default_ambient_temp_c` / `default_film_grain_amount` / `default_film_grain_scale` | `25.0` / `0.35` / `4.0` | `[-40, 120]` / `[0, 1]` / `[0.25, 64]` |
| `default_material_capacity` / `default_gpu_batch_capacity` | `64` / `4096` | `[1, 16384]` / `[1, 16777216]` |
| `gpu_batch_threadgroup_size` / `cpu_parallel_chunk` | `256` / `512` | `[1, 1024]` / `[16, 65536]` |

#### C. `runtime_procedural_geometry_config.json` (`"Geometry/RuntimeProceduralGeometry"`, 27 keys)

| JSON Key | Default | Validated Range |
|---|---|---|
| `enabled` | `true` | `bool` |
| `csg_plane_epsilon` / `csg_weld_epsilon` / `csg_max_bsp_depth` / `csg_max_output_triangles` | `1e-5` / `1e-5` / `96` / `262144` | `[1e-9, 1e-1]` / `[1e-9, 1e-1]` / `[8, 1024]` / `[0, 16777216]` |
| `subd_max_levels` / `subd_crease_sharpness_cap` | `6` / `10.0` | `[1, 10]` / `[0.0, 64.0]` |
| `nurbs_adaptive_flatness_epsilon` / `nurbs_max_subdivision_depth` / `nurbs_min_curve_samples` / `nurbs_derivative_step_epsilon` | `1e-3` / `8` / `16` / `1e-6` | `[1e-7, 1.0]` / `[1, 16]` / `[2, 4096]` / `[1e-10, 1e-2]` |
| `dc_default_grid_resolution` / `dc_gradient_epsilon` / `dc_qef_svd_tolerance` / `dc_hermite_bisection_steps` / `dc_cell_clamp_margin` | `24` / `1e-4` / `1e-6` / `12` / `0.0` | `[4, 256]` / `[1e-8, 1e-1]` / `[1e-12, 1e-1]` / `[1, 32]` / `[0.0, 0.5]` |
| `uv_chart_normal_angle_deg` / `uv_max_chart_distortion` / `uv_atlas_resolution` / `uv_gutter_pixels` | `45.0` / `1.35` / `1024` / `4` | `[1.0, 179.0]` / `[1.0, 100.0]` / `[64, 16384]` / `[0, 128]` |
| `uv_lscm_max_iterations` / `uv_lscm_convergence_epsilon` | `256` / `1e-6` | `[16, 4096]` / `[1e-10, 1e-1]` |
| `qem_boundary_penalty_weight` / `qem_max_normal_flip_cos` | `1000.0` / `0.25` | `[0.0, 1e9]` / `[-1.0, 1.0]` |
| `weld_default_epsilon` / `manifold_min_triangle_area` | `1e-5` / `1e-12` | `[1e-9, 1.0]` / `[0.0, 1e-2]` |

#### D. `volumetric_beams_and_fluid_decals_config.json` (`"Render/VFX/VolumetricBeamsAndFluidDecals"`, 33 keys)

**Cross-field invariant:** when `enabled && max_lightning_segments > 0`, `max_lightning_segments >= (1 << lightning_subdivision_depth)`.

| JSON Key | Default | Validated Range |
|---|---|---|
| `enabled` / `strict_zero_alloc_steady_state` | `true` / `true` | `bool` |
| `screen_width` / `screen_height` | `1280` / `720` | `[16, 7680]` / `[16, 4320]` |
| `max_volumetric_beams` / `max_lightning_segments` / `max_forcefield_domes` / `max_forcefield_ripples` | `64` / `2048` / `16` / `64` | `[0, 4096]` / `[0, 65536]` / `[0, 256]` / `[0, 1024]` |
| `max_persistent_decals` / `max_shockwave_rings` / `max_thermal_haze_volumes` | `512` / `32` / `32` | `[0, 16384]` / `[0, 512]` / `[0, 512]` |
| `beam_default_halo_scale` / `beam_default_core_falloff` | `3.5` / `2.0` | `[1.0, 16.0]` / `[0.5, 8.0]` |
| `lightning_subdivision_depth` / `lightning_max_fork_depth` / `lightning_jitter_ratio` / `lightning_fork_probability` | `4` / `2` / `0.22` / `0.35` | `[1, 7]` / `[0, 4]` / `[0.0, 0.75]` / `[0.0, 1.0]` |
| `lightning_fork_intensity_decay` / `lightning_fork_radius_decay` | `0.55` / `0.62` | `[0.05, 0.98]` / `[0.10, 0.98]` |
| `forcefield_default_hex_scale` / `forcefield_default_fresnel_power` | `14.0` / `3.0` | `[1.0, 128.0]` / `[0.5, 12.0]` |
| `forcefield_ripple_wave_number` / `forcefield_ripple_angular_freq` / `forcefield_ripple_damping` | `18.0` / `24.0` / `2.2` | `[0.5, 200]` / `[0.5, 200]` / `[0.01, 50]` |
| `decal_default_normal_fade_cos` / `decal_default_edge_softness` | `0.25` / `0.15` | `[-1.0, 0.99]` / `[0.001, 0.5]` |
| `decal_base_evaporation_rate_per_s` / `decal_ambient_temp_c` / `decal_relative_humidity` | `0.0015` / `20.0` / `0.50` | `[0, 1]` / `[-40, 80]` / `[0, 1]` |
| `shockwave_default_refraction_uv` / `shockwave_friedlander_decay_b` / `heat_haze_default_refraction_uv` | `0.025` / `1.6` / `0.008` | `[0, 0.25]` / `[0.1, 10.0]` / `[0.0, 0.15]` |

### 7.2 Partial JSON Override Recipes

Never fork or copy full engine JSON files. Apply tiny partial patches via `ORRA_CONFIG_OVERRIDES`, `addOverrideSearchRoot`, or `ConfigRegistry::setEngineOverrideJson` (all validated strictly through `finishStrict()`):

```cpp
// 1. Scale 3DGS to 131,072 splats at 1080p with tighter XR foveation:
configs.setEngineOverrideJson( "Render/Modes/Stylized2DPortalXrSensor", R"({
  "render_width": 1920,
  "render_height": 1080,
  "gs_max_splats": 131072,
  "xr_fovea_inner_radius_uv": 0.14,
  "xr_fovea_mid_radius_uv": 0.30
})" );

// 2. Enable Exotic Materials + Kodak Aerochrome III IR + Deuteranopia Daltonization:
configs.setEngineOverrideJson( "Materials/Exotic/ExoticMaterialsAndSpecialtyColor", R"({
  "enable_exotic_materials": true,
  "enable_historical_film": true,
  "enable_cvd_accessibility": true,
  "default_film_process": "kodak_aerochrome_ir",
  "default_cvd_deficiency": "deuteranopia",
  "default_cvd_mode": "daltonize",
  "default_cvd_severity": 1.0,
  "default_gpu_batch_capacity": 65536
})" );

// 3. Higher-resolution Dual-Contouring + 2048px UV Atlas:
configs.setEngineOverrideJson( "Geometry/RuntimeProceduralGeometry", R"({
  "dc_default_grid_resolution": 48,
  "uv_atlas_resolution": 2048,
  "uv_gutter_pixels": 6
})" );

// 4. Heavy Boss Arena VFX (2,048 persistent decals, depth-6 lightning -> >=64 segments):
configs.setEngineOverrideJson( "Render/VFX/VolumetricBeamsAndFluidDecals", R"({
  "max_persistent_decals": 2048,
  "lightning_subdivision_depth": 6,
  "max_lightning_segments": 8192,
  "decal_ambient_temp_c": 12.0,
  "decal_relative_humidity": 0.85
})" );
```

### 7.3 Zero-Cost Disabled-Path Guarantees

| Subsystem | Disabled Trigger | Verified CPU Heap | Verified GPU VRAM | Behavior on Call |
|---|---|---:|---:|---|
| `Stylized2DPortalXrSensorGpuEngine` | `enabledModesMask == kRenderModeNone` | **`0 B`** | **`0 B`** | `initialize()` returns `true`; `encode*Pass()` returns `false` cleanly |
| `ExoticMaterialsAndSpecialtyColor` | Default JSON (`enable_* == false`) | **`0 B`** | **`0 B`** | Film & CVD evaluators return identity pass-through (`blend01 = 0`, `kCvdModeDisabled`) |
| `RuntimeProceduralGeometryEngine` | `cfg.enabled == false` | **`0 B`** | **`0 B`** | Every operation returns `kProcDisabled` (`0` allocations) |
| `VolumetricBeamsAndFluidDecalsSystem` / `Gpu` | `cfg.enabled == false` | **`0 B`** (`allocatedPoolBytes()`) | **`0 B`** (`gpuAllocatedBytes()`) | `spawn*` returns `kVfxInvalidIndex`/`0`; `step()` / `encode*()` no-op cleanly |

---

## 8. End-to-End C++20 & Objective-C++ Metal 3.1 GPU Dispatch Cookbooks

### 8.1 Pure C++20 Multi-Subsystem Integration Cookbook (No `__OBJC__`)

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Geometry/RuntimeProceduralGeometry.hpp"
#include "Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.hpp"
#include "Engine/Render/Modes/Stylized2DPortalXrSensor.hpp"
#include "Engine/Render/VFX/VolumetricBeamsAndFluidDecals.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>

int runRenderBreadthIntegrationCpu() {
    using namespace engine::core;
    using namespace engine::geometry::procedural;
    using namespace engine::materials::exotic;
    using namespace engine::render::modes;
    using namespace engine::render::vfx;

    ConfigRegistry configs;

    // 1. Runtime Procedural Geometry: Hermite Dual-Contouring -> UV Atlas -> QEM Decimation
    const auto& geoCfg =
        *requireConfigOrThrow( RuntimeProceduralGeometryConfig::loadDefaultConfig( configs ) );
    RuntimeProceduralGeometryEngine geo( geoCfg );

    DualContouringParams dcParams{};
    dcParams.bounds = Bounds3{ Vec3{ -1.2f, -1.2f, -1.2f }, Vec3{ 1.2f, 1.2f, 1.2f } };
    dcParams.resX = dcParams.resY = dcParams.resZ = 16u;
    auto boxSdf = []( double x, double y, double z ) noexcept -> double {
        const double qx = std::fabs( x ) - 0.75;
        const double qy = std::fabs( y ) - 0.75;
        const double qz = std::fabs( z ) - 0.75;
        const double outside = std::sqrt( std::max( qx, 0.0 ) * std::max( qx, 0.0 ) +
                                          std::max( qy, 0.0 ) * std::max( qy, 0.0 ) +
                                          std::max( qz, 0.0 ) * std::max( qz, 0.0 ) );
        return outside + std::min( std::max( { qx, qy, qz } ), 0.0 );
    };
    auto dcRes = geo.dualContourSdf( boxSdf, dcParams );
    assert( dcRes && dcRes.value().audit.isWatertight );

    auto uvRes = geo.unwrapAndPackUvs( dcRes.value().triangleMesh, kUvProjectionAutoBest );
    assert( uvRes && uvRes.value().overlappingChartPairs == 0u );

    auto qemRes = geo.decimateQem( uvRes.value().mesh, 64u, true );
    assert( qemRes && qemRes.value().finalTriangles <= 64u );

    // 2. Exotic Materials White-Furnace + Historical Film + Machado CVD Daltonization
    const auto& exoCfg =
        *requireConfigOrThrow( ExoticMaterialsAndSpecialtyColorConfig::loadDefaultConfig( configs ) );
    const ExoticMaterialDesc morpho = makeMorphoButterflyPreset();
    ExoticWhiteFurnaceQuery wfQ{ 0u, exoCfg.whiteFurnaceSamples, 0.75f, 25.0f, ExoticF4{ 0.f, 0.f, 0.f, 0.f } };
    const ExoticWhiteFurnaceResult wfR = integrateExoticWhiteFurnace( morpho, wfQ );
    assert( wfR.directionalAlbedoAndMax.w <= exoCfg.whiteFurnaceEnergyLimit );

    const FilmSampleOutput irFoliage = evaluateHistoricalFilmProcess(
        makeKodakAerochromeIrParams(),
        FilmSampleInput{ ExoticF4{ 0.08f, 0.24f, 0.06f, 0.72f }, ExoticF4{ 0.5f, 0.5f, 0.0f, 0.0f } } );
    const CvdSampleOutput dalt = evaluateCvdAccessibility(
        makeCvdAccessibilityParams( kCvdDeuteranopia, kCvdModeDaltonize, 1.0f, 0.85f, true ),
        ExoticF3{ irFoliage.rgbAndDensity.x, irFoliage.rgbAndDensity.y, irFoliage.rgbAndDensity.z } );
    assert( dalt.rgbAndLuma.w >= 0.0f );

    // 3. Render Modes: Non-Euclidean Portal Pair + Stereo XR Off-Axis Eye Views
    const auto& modeCfg =
        *requireConfigOrThrow( Stylized2DPortalXrSensorConfig::loadDefaultConfig( configs ) );
    PortalDescGpu portalA = makePortalDescriptor( 1u, 2u, 1u, kPortalKindPair,
                                                  simd_make_float3( 0.f, 4.f, 1.5f ),
                                                  simd_make_float3( 0.f, -1.f, 0.f ),
                                                  simd_make_float3( 0.f, 0.f, 1.f ), 1.2f, 2.0f );
    PortalDescGpu portalB = makePortalDescriptor( 2u, 1u, 2u, kPortalKindPair,
                                                  simd_make_float3( 10.f, 0.f, 1.5f ),
                                                  simd_make_float3( 1.f, 0.f, 0.f ),
                                                  simd_make_float3( 0.f, 0.f, 1.f ), 1.2f, 2.0f );
    linkPortalPair( portalA, portalB );

    XrEyeViewGpu leftEye{}, rightEye{};
    buildStereoXrEyeViews( simd_make_float3( 0.f, 0.f, 1.7f ), simd_make_float3( 1.f, 0.f, 0.f ),
                           simd_make_float3( 0.f, 0.f, 1.f ), simd_make_float3( 0.f, 1.f, 0.f ),
                           modeCfg.xrDefaultIpdM, modeCfg.xrDefaultVergenceM,
                           simd_make_float4( -0.9f, 0.9f, -0.8f, 0.8f ),
                           simd_make_float4( -0.9f, 0.9f, -0.8f, 0.8f ),
                           simd_make_float2( 0.5f, 0.5f ), simd_make_float2( 0.5f, 0.5f ),
                           modeCfg.renderWidth, modeCfg.renderHeight, modeCfg, leftEye, rightEye );

    // 4. Volumetric Beams, Branched Lightning, Hex Forcefield & Friedlander Shockwave
    const auto& vfxCfg =
        *requireConfigOrThrow( VolumetricBeamsAndFluidDecalsConfig::loadDefaultConfig( configs ) );
    VolumetricBeamsAndFluidDecalsSystem vfx( vfxCfg );
    const uint32_t dome = vfx.spawnForcefieldDome( simd_make_float3( 0.f, 5.f, 1.5f ), 2.5f,
                                                   simd_make_float3( 0.2f, 0.7f, 1.0f ) );
    (void)vfx.spawnForcefieldRipple( dome, simd_make_float3( 0.f, 2.5f, 1.5f ) );
    BranchedLightningDesc bolt{};
    bolt.startPosM = simd_make_float3( 0.f, 5.f, 8.f );
    bolt.endPosM = simd_make_float3( 0.f, 5.f, 4.f );
    assert( vfx.spawnBranchedLightning( bolt ) >= 16u );
    (void)vfx.spawnShockwave( simd_make_float3( 0.f, 5.f, 1.5f ), 45000.0f );
    vfx.step( 1.0f / 60.0f );
    return 0;
}
```

### 8.2 Objective-C++ (`.mm`) Live Metal 3.1 GPU Dispatch Cookbook

Compile-clean pattern matching the exact Objective-C++ orchestrator APIs (`Stylized2DPortalXrSensorGpuEngine`, `ExoticMaterialsGpuEngine`, and `VolumetricBeamsAndFluidDecalsGpu`) with zero steady-state allocations:

```objc
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.hpp"
#include "Engine/Render/Modes/Stylized2DPortalXrSensor.hpp"
#include "Engine/Render/VFX/VolumetricBeamsAndFluidDecals.hpp"

#include <array>
#include <string>

bool dispatchBreadthGpuFrame( id<MTLDevice> dev, id<MTLCommandQueue> queue,
                              id<MTLLibrary> modesLib, id<MTLLibrary> exoticLib, id<MTLLibrary> vfxLib,
                              engine::core::ConfigRegistry& configs,
                              engine::core::fields::PhysicalFieldBus& fieldBus ) {
    using namespace engine::core;
    using namespace engine::render::modes;
    using namespace engine::materials::exotic;
    using namespace engine::render::vfx;

    const auto& modeCfg = *requireConfigOrThrow( Stylized2DPortalXrSensorConfig::loadDefaultConfig( configs ) );
    const auto& exoCfg  = *requireConfigOrThrow( ExoticMaterialsAndSpecialtyColorConfig::loadDefaultConfig( configs ) );
    const auto& vfxCfg  = *requireConfigOrThrow( VolumetricBeamsAndFluidDecalsConfig::loadDefaultConfig( configs ) );

    // 1. Initialize only the active Render Modes (selective bitmask -> pay only for enabled modes)
    Stylized2DPortalXrSensorGpuEngine modesGpu;
    std::string err;
    const uint32_t mask = kRenderMode3DGS | kRenderModeXrFoveated | kRenderModeMultiSensor;
    if ( !modesGpu.initialize( dev, modesLib, modeCfg, mask, &err ) ) {
        return false;
    }

    // Pack and upload 48 B 3D Gaussian Splats (0 heap allocs after init)
    std::array<GaussianSplat3DGpu, 2> splats = {
        packGaussianSplat3D( simd_make_float3( 0.f, 0.f, -3.5f ), simd_make_float3( 0.25f, 0.25f, 0.25f ),
                             simd_make_float4( 0.f, 0.f, 0.f, 1.f ), 0.92f, simd_make_float3( 0.9f, 0.2f, 0.1f ) ),
        packGaussianSplat3D( simd_make_float3( 0.4f, 0.1f, -4.2f ), simd_make_float3( 0.30f, 0.18f, 0.22f ),
                             simd_make_float4( 0.f, 0.f, 0.f, 1.f ), 0.85f, simd_make_float3( 0.1f, 0.7f, 0.9f ) ),
    };
    const uint32_t uploadedSplats = modesGpu.uploadGaussianSplats( splats );

    GaussianSplatParamsGpu gsParams{};
    gsParams.viewMatrix = buildLookAtRH( simd_make_float3( 0.f, 0.f, 0.f ), simd_make_float3( 0.f, 0.f, -1.f ),
                                         simd_make_float3( 0.f, 1.f, 0.f ) );
    const float fovY = 60.0f * kModeDegToRad;
    const float aspect = float( modeCfg.renderWidth ) / float( modeCfg.renderHeight );
    gsParams.projMatrix = buildPerspectiveMetal( fovY, aspect, 0.05f, 200.0f );
    gsParams.camPosAndNear = simd_make_float4( 0.f, 0.f, 0.f, 0.05f );
    const float focalY = 0.5f * float( modeCfg.renderHeight ) / std::tan( 0.5f * fovY );
    gsParams.screenAndFocal = simd_make_float4( float( modeCfg.renderWidth ), float( modeCfg.renderHeight ),
                                                focalY, focalY );
    gsParams.rasterTuning = simd_make_float4( modeCfg.gsLowpassFilterEps, modeCfg.gsMinAlphaCutoff,
                                              modeCfg.gsEarlyOutTransmittance, modeCfg.gsMaxAlphaClamp );
    gsParams.bgColorAndFov = simd_make_float4( 0.02f, 0.02f, 0.03f, modeCfg.gsTanHalfFovClamp );
    const uint32_t tilesX = ( modeCfg.renderWidth + kModeTileSize - 1u ) / kModeTileSize;
    const uint32_t tilesY = ( modeCfg.renderHeight + kModeTileSize - 1u ) / kModeTileSize;
    gsParams.countsAndTiles = simd_make_uint4( uploadedSplats, tilesX, tilesY, modeCfg.gsMaxSplatsPerTile );

    // 2. Initialize Exotic Materials / Film / CVD GPU Engine (pre-sized -> 0 steady-state buffer allocs)
    ExoticMaterialsGpuEngine exoticGpu;
    const auto catalog = buildCanonicalExoticMaterialCatalog();
    if ( !exoticGpu.initialize( dev, exoticLib, exoCfg, uint32_t( catalog.size() ), 256u, &err ) ) {
        return false;
    }

    // 3. Initialize Volumetric Beams, Forcefields & Fluid Decals CPU + GPU pair
    VolumetricBeamsAndFluidDecalsSystem vfxSys( vfxCfg );
    VolumetricBeamsAndFluidDecalsGpu vfxGpu;
    if ( !vfxGpu.initialize( dev, vfxLib, vfxCfg, &err ) ) {
        return false;
    }
    (void)vfxSys.ingestPhysicalFieldBus( fieldBus );
    vfxSys.step( 1.0f / 60.0f );
    vfxGpu.uploadFromSystem( vfxSys );

    // 4. Encode all passes into one Metal command buffer (0 steady-state heap allocations)
    id<MTLCommandBuffer> cmd = [queue commandBuffer];
    modesGpu.encode3DGaussianSplatPass( cmd, gsParams );

    std::array<ExoticWhiteFurnaceQuery, 1> wfQueries = {
        ExoticWhiteFurnaceQuery{ 0u, exoCfg.whiteFurnaceSamples, 0.70f, 25.0f, ExoticF4{ 0.f, 0.f, 0.f, 0.f } },
    };
    exoticGpu.encodeWhiteFurnaceBatch( cmd, catalog, wfQueries );

    VfxCameraParams cam{};
    // Disable kVfxFrameFlagWriteLinearReadback in live production to avoid redundant buffer stores:
    const VfxFrameUniforms vfxU =
        vfxSys.makeFrameUniforms( cam, vfxCfg.screenWidth, vfxCfg.screenHeight, kVfxFrameFlagUseDepthOcclusion );
    vfxGpu.encodeBeamsAndLightning( cmd, vfxU );
    vfxGpu.encodeForcefields( cmd, vfxU );
    vfxGpu.encodeFluidDecals( cmd, vfxU );
    vfxGpu.encodeShockwavesAndHeatHaze( cmd, vfxU );

    [cmd commit];
    [cmd waitUntilCompleted];
    return ( cmd.status == MTLCommandBufferStatusCompleted );
}
```

---

## 9. Memory Budgets, Performance Tuning & Troubleshooting / Gotchas Playbook

### 9.1 Byte-Exact Memory Budgets & Apple M5 Max vs. UE 5.9 Comparison

| Subsystem & Configuration | Exact Buffer / Pool Breakdown | Total Resident Footprint | Comparison / Scaling Formula |
|---|---|---:|---|
| **`Stylized2DPortalXrSensorGpuEngine`** (all 6 modes @ `640×360`, `230,400 px`, `920` tiles) | Shared `RGBA16F` tex (`1.76 MiB`) + readback (`3.52 MiB`) + NPR (`14.06 MiB`) + 2D (`0.45 MiB`) + 3DGS (`2.65 MiB`) + Portal (`7.03 MiB`) + XR (`936 B`) + Multi-Sensor (`14.06 MiB`) | **`43.53 MiB`** (`45,648,392 B`) | **`11.76×` leaner** than UE 5.9 (`512.00 MiB`); **`0 B`** when disabled; selective bitmask enables e.g. 3DGS-only in **`7.93 MiB`** |
| **`ExoticMaterialsGpuEngine`** (default `64` mats, `4096` batch) | `matBuf_` (`8.00 KiB`) + 8 shared batch buffers (`288 B/elem × 4096 = 1.125 MiB`) | **`1.13 MiB`** (`1,187,840 B`) | Linear scaling: `128 B/mat + 288 B/batch_elem`; **`0 B`** if uninitialized |
| **`VolumetricBeamsAndFluidDecalsSystem`** (CPU pools, default config) | Beams (`4 KiB`) + Lightning & Life (`152 KiB`) + Domes/Ripples (`5.25 KiB`) + `512` LRU Decals (`69.5 KiB`) + Shocks/Haze (`4 KiB`) | **`234.75 KiB`** (`240,384 B`) | **`0 B`** when `enabled: false`; `139 B` per persistent decal LRU slot |
| **`VolumetricBeamsAndFluidDecalsGpu`** (default `1280×720`, `921,600 px`) | Entity descriptors (`~212 KiB`) + 4 Private `RGBA16F` targets (`28.13 MiB`) + 9 shared diagnostic/input screen buffers (`180 B/px = 158.20 MiB`) | **`~186.5 MiB`** | Screen buffers scale linearly with `W × H`; halve resolution (`640×360`) for **`~46.8 MiB`**; **`0 B`** when `enabled: false` |
| **`RuntimeProceduralGeometryEngine`** (CPU idle state) | Stores only `RuntimeProceduralGeometryConfig` POD (`0` persistent arenas) | **`0 B` heap** | Peak transient memory scales with `dualContourSdf` grid (`(resX+1)(resY+1)(resZ+1) × 8 B` + `QefSolver` per cell; capped at `257³`) |

### 9.2 Production Tuning Guidelines

- **Bind Only Needed Render Modes:** Never pass `kRenderModeAll` in shipping gameplay when only 1–2 modes are active; `nprInputBuf_` and `sensorInputBuf_` each allocate `64 B/px` (`14.06 MiB` at `640×360`, `126.56 MiB` at `1920×1080`). Passing `kRenderMode3DGS` alone drops memory to just the splat/tile buffers plus the shared output target.
- **Skip Linear Diagnostic Readback Buffers in Live Frames:** For `VolumetricBeamsAndFluidDecals`, omit `kVfxFrameFlagWriteLinearReadback` in `makeFrameUniforms()` during live rendering so the four Metal kernels write only to the Private `RGBA16Float` textures (`beamHdrTex_`, `shieldHdrTex_`, `decalAlbedoRoughTex_`, `distortedTex_`) and save `112 B/px` of unified DRAM write traffic.
- **Pre-Size `ExoticMaterialsGpuEngine` Before Entering the Frame Loop:** Call `initialize(dev, lib, cfg, maxMats, maxBatch)` once at scene load so `ensureMaterialCapacity()` and `ensureBatchCapacity()` never reallocate `MTLBuffer`s mid-frame (`bufferAllocationCount()` remains constant at steady state).
- **Tune 3DGS Tile Density:** Keep `gs_max_splats_per_tile` at `256` for dense splat clouds (the 256-lane `16×16` Bitonic sort uses only `2 KiB` threadgroup SRAM — `6.25%` of M5 Max's `32 KiB` SRAM). Lowering `gs_early_out_transmittance` below `0.001` burns ALU with imperceptible gain; raising it to `0.005` accelerates heavily overdrawn clouds.
- **Dual-Contouring Grid Budget:** Use `res = 16..32` for runtime debris/props and `48..64` for hero SDFs; pass analytic `HermiteSample` normals whenever available to eliminate `6×` finite-difference SDF evaluations per edge crossing.

### 9.3 Troubleshooting & Gotchas Reference Table

| Symptom / Failure Mode | Root Cause (Verified in Source) | Exact Fix |
|---|---|---|
| **Config load fails with `RangeViolation` on `gs_max_splats_per_tile`** | `Stylized2DPortalXrSensorConfig::fromConfig` enforces `requirePowerOfTwoUint(..., 16, 256)` because `gsSortAndCompositeTileKernel` runs a power-of-two Bitonic network. | Use `16`, `32`, `64`, `128`, or `256`. |
| **3DGS tiles drop background splats in dense clusters** | `gsProjectAndBinKernel` atomically caps binned splats per `16×16` tile at `min(countsAndTiles.w, 256)`. Splats beyond slot `255` are skipped. | Increase `gs_max_splats_per_tile` to `256`, cull low-opacity splats (`gs_min_alpha_cutoff`), or increase LOD decimation. |
| **Lengyel oblique portal frustum stops clipping near portal plane** | `buildLengyelObliqueProjectionMetal` returns unmodified `proj` when `clipPlaneCam.w >= -1e-6f` (camera is on or behind the exit plane) or `denom <= 1e-6f`. | Ensure camera stays strictly on the front side of the portal plane (`dot(n_in, p0_cam) > clipBias`) or snap through `teleportPoint()` on crossing. |
| **Portal pixels report black with `.w == -1.0f`** | `portalObliqueProjectKernel` rejects fragments when `worldPosAndValid.w <= 0.5f`, stencil mismatch (`colorAndPortalId.w != activeStencilRef`), or `clipPos.z` outside `[0, clipPos.w]`. | Verify `PortalRenderParamsGpu::dimsAndMeta.w` matches `PortalSampleInputGpu::colorAndPortalId.w` (or set `0` to disable stencil filtering). |
| **NVG config rejected at startup** | Cross-field invariant requires `sensor_nvg_bloom_threshold <= sensor_nvg_auto_gate_ceiling`. | Keep `sensor_nvg_bloom_threshold` strictly below `sensor_nvg_auto_gate_ceiling` (defaults `0.72 <= 1.0`). |
| **`VolumetricBeamsAndFluidDecalsConfig` rejects deep lightning** | Cross-field invariant enforces `max_lightning_segments >= (1 << lightning_subdivision_depth)` when `enabled && max_lightning_segments > 0`. | When increasing `lightning_subdivision_depth` (e.g., to `7` -> `128` leader segments), raise `max_lightning_segments` accordingly. |
| **Exotic material White-Furnace fails or micro-flake glints show noisy energy** | Calling `integrateExoticWhiteFurnace` with very low `sampleCount` (`< 256`) under-samples narrow specular/vMF lobes, or custom `ExoticMaterialDesc` has out-of-range albedo `> 1.0`. | Use `white_furnace_samples >= 512` (default `512`) and clamp passive `baseAlbedoAndRoughness.xyz` to `[0, 1]`. |
| **Metal 3.1 runtime compilation fails with missing header types** | `.metal` files include shared `.h` files (`PhysicalFieldBus.h`, `SpectralOptics.h`, `LiquidSpecies.h`, `Microfacet.h`) when compiled offline or in-memory. | Pass `-IOrraMetal` to `xcrun metal -std=metal3.1 -Wall -Werror` or concatenate dependency headers in order (as shown in `tests/*Test.mm`). |
| **`dualContourSdf` returns `kProcBudgetExceeded`** | Grid exceeds `kMaxDcGridDim = 512` per axis or `kMaxDcCornerBudget = 257³` (`16,974,593`) total corners. | Keep `resX * resY * resZ` within `256³` or partition large worlds into chunked SDF bounds. |
| **`decimateQem` stops above `targetTriangleCount`** | Strict topological link condition (`|N(u) ∩ N(v)| == sharedCount`), boundary-chord pinch guard, and `qem_max_normal_flip_cos` (`0.25`) refuse collapses that would create non-manifold edges or fold triangles. | Lower `qem_max_normal_flip_cos` (e.g., `0.0`) or set `preserveBoundaries = false` if aggressive open-border simplification is acceptable. |
| **`ExoticMaterialsGpuEngine` allocates during frame loop** | Incoming batch `n` exceeded `batchCap_` or `mCount` exceeded `materialCap_`, triggering `ensureBatchCapacity()` / `ensureMaterialCapacity()`. | Pre-size capacities at `initialize()` and assert `bufferAllocationCount()` is unchanged across steady-state frames. |

---

## 10. Live Apple M5 Max Verification Scorecard

All metrics below are transcribed verbatim from live Apple M5 Max test runs (`-std=c++20 -O3 -Wall -Wextra -Werror` + strict `-std=metal3.1 -Wall -Werror`, `0` mirror violations across `272` configs, `0` boundary violations across `1,978` scanned files):

### 10.1 Six Render Modes (`BreadthT2_Stylized2DPortalXrSensor.log`)

| Gate / Metric | Verified Live Apple M5 Max Result |
|---|---|
| GPU Hardware & Compiler | **Apple M5 Max**, Metal 3.1 strict (`-std=metal3.1 -Wall -Werror`), Pure C++20 syntax clean (no `__OBJC__`, no `Game/`), `clang-format` clean |
| Resident GPU VRAM (All 6 Modes @ `640×360`) | **`43.53 MiB` (`45,648,392 B`)** — **`11.76×` leaner** than UE 5.9 (`512.00 MiB`) |
| Disabled Mode Footprint (`kRenderModeNone`) | **`0 B`** CPU & GPU |
| Steady-State Heap Allocations / Non-Finite Pixels | **`0` steady-state heap allocs** · **`0` NaN/Inf pixels** |
| Suite Status | `Stylized2DPortalXrSensorTest PASSED` (all 6 render modes + config + 0 allocs + 0 NaN/Inf) |

### 10.2 Exotic Materials, Film Emulsions & Machado CVD (`ExoticMaterialsAndSpecialtyColorTest.log`)

| Suite | Verified Live Apple M5 Max Metrics |
|---|---|
| **Suite 0 — Config & Compiler** | Mirrored config loaded, opt-in zero-cost defaults, `5` negative controls & upward override verified; Metal 3.1 strict `-Werror` compiled on **Apple M5 Max** |
| **Suite 1 — White-Furnace Gate** | `144` integrals across `24` materials: **`maxE_CPU = 0.9840`**, **`maxE_GPU = 0.9840`** (`<= 1.005`), **`CPU == GPU maxDiff = 0.000006`**, `0` NaN/Inf |
| **Suite 2 — Exotic Optical Physics** | CD grating rainbow shift **`450 / 535 / 640 nm`**, CornerCube **`4567.1×`** backscatter peak, Cholesteric **`645 → 545 → 448 nm`** thermal shift, Diamond Cauchy dispersion, Anisotropic **`60.5×`** highlight ratio, **`CPU == GPU maxRelDiff = 0.000010`** |
| **Suite 3 — 7 Historical Film Emulsions** | Kodak Aerochrome IR foliage **`RGB = 0.76 / 0.03 / 0.20`**, Tri-X 400 **`grainStd = 0.0505`**, Wet-Plate Collodion **`B/R = 2.49×`**, Cyanotype & Autochrome mosaic verified (`CPU == GPU`) |
| **Suite 4 — Machado (2009) CVD & Daltonization** | Perceptual contrast recovery: **Protan = `98.1×`**, **Deutan = `30.7×`**, **Tritan = `4.5×`**, **Achrom = `16.2×`**; white/gray invariant (`CPU == GPU`) |
| **Suite 5 — Zero-Alloc & Adversarial Fuzz** | **`cpuHeapAllocs = 0`**, **`gpuBufAllocs = 0`**, **`0` NaN/Inf** across **`2048 × 3`** adversarial CPU+GPU fuzz samples |

### 10.3 Runtime Procedural Geometry (`BreadthT2_ProceduralGeometry.log`)

| Check | Verified Live Apple M5 Max Metrics |
|---|---|
| **1–2. ABI, Metal Round-Trip & Config** | `48 / 32 / 48 B` `static_assert`s + Metal 3.1 live GPU round-trip; mirrored JSON + `10` negative controls + zero-cost disabled (`0` allocs) |
| **3A. CSG Box − CornerBox** | `vol = 7.000000` (exact `7.0`, **`err = 0.000000%`**), `watertight = 1`, `chi = 2` |
| **3B. CSG Box − ThroughHole** | `vol = 6.000000` (exact `6.0`, **`err = 0.000000%`**), `watertight = 1`, `chi = 0` |
| **3C. CSG Box − Sphere** | `vol = 7.287805` (exact `7.281622`, **`err = 0.084906%`**), `nonManifold = 0`, `tris = 3517` |
| **3D. CSG Union / Intersect** | Adjacent & identical coplanar Union + Intersection + bit-exact determinism passed |
| **4A–4C. Loop & Catmull-Clark SubD** | Loop ico L3: `tris = 1280`, `nonManifold = 0`, `radialCV = 0.002909`, `minLimitNormalDot = 0.999619`; Catmull-Clark torus L3: `quads = 3072`, `nonManifold = 0`, `chi = 0`, `meanLimitNormalDot = 0.997334`; Sharp creases: `smoothMaxZ = 0.878472`, **`creasedMaxZ = 1.000000`**, `propagatedCreaseEdges = 32` |
| **5. NURBS Precision** | Circle **`maxRadiusErr = 3.690584e-08`**, Boehm knot insertion **`boehmErr = 0.000000e+00`**, torus **`torusSurfErr = 8.705633e-08`**, **`torusNormalErr = 1.819662e-07`** |
| **6A–6C. Hermite Dual-Contouring SDF** | Misaligned sharp cube: **`worstCornerErr = 0.000000e+00`**, `vol = 8.000000`, `watertight = 1`, `quads = 726`; Grid-aligned Hermite cube: **`worstCornerErr = 0.000000e+00`**, `vol = 8.000000`; Sphere SDF: `vol = 4.202510` (exact `4.188790`, `err = 0.327532%`), `chi = 2` |
| **7. UV Unwrap & Skyline Atlas** | Box/Planar: `6` charts, `oob = 0`, `overlaps = 0`, `eff = 0.651133`, `maxAngleDist = 1.000000`, `maxAreaDist = 1.000000`; Sphere/LSCM: `12` charts, `eff = 0.509168`, `maxAngleDist = 1.040605`, `maxAreaDist = 1.068788`; Torus/AutoBest: `19` charts, `eff = 0.317286`, `maxAngleDist = 1.047665`, `maxAreaDist = 1.032664` |
| **8A–8B. QEM Decimation** | Sphere `1280 → 320` tris: `watertight = 1`, `chi = 2`, **`maxErr = 3.228403e-05`**; Open patch `200 → 50` tris: `manifold = 1`, `chi = 1`, exact preserved bounds `[0.000000, 2.000000]²` |

### 10.4 Volumetric Beams, Forcefields & Fluid Decals (`BreadthT2_VfxBeamsAndDecals.log`)

| Suite | Verified Live Apple M5 Max Metrics |
|---|---|
| **Suite 0 — ABI, Config & Zero-Cost** | Shared POD ABI + mirrored JSON + `5` negative controls + opt-in zero-cost (**`0 B`**) passed; Metal 3.1 `-Werror` `0` warnings; Pure C++20 ODR clean |
| **Suite 1 — Volumetric Beam GPU** | Axis falloff monotonic: **`axis = 13.26 > off4 = 4.15 > off12 = 1.28 > off24 = 0.53`**, cone ratio **`coneR/L = 2.16`**, depth-occluded **`occ = 0.007`** |
| **Suite 2 — Branched Lightning GPU** | `segs = 52`, `forks = 36`, **`maxGap = 0.00e+00`**, `peakLum = 73.81`, faster fork decay verified (**`leaderKeep = 0.39 > forkKeep = 0.10`**) |
| **Suite 3 — Hex Forcefield GPU** | Fresnel limb brightening **`limb = 0.214 > center = 0.031`**, ripple expansion **`6.0 px → 14.3 px`**, exponential damping **`3.30 → 0.000`**, integrity crack flicker **`flickerDiff = 148.78`** |
| **Suite 4 — OBB Decals GPU** | Blood aging: luminance **`0.120 → 0.070`**, Red **`0.331 → 0.111`**, roughness **`0.05 → 0.65`**; water evaporated **`waterEvapCov = 0.0000`** vs persistent oil **`oilCov = 0.96`**; LRU ring **`evicted = 20 @ 0 allocs`** |
| **Suite 5 — Shockwave, Heat Haze & Bus** | Friedlander shockwave **`maxUv = 0.0264`**, exact radial symmetry **`symErr = 0.00e+00`**; convective heat haze **`mag = 0.0040`**, **`shimmer = 0.513`**; `PhysicalFieldBus` ingestion **`0` allocs** |
| **Suite 6 — 20-Frame Steady-State Loop** | 20 full VFX + LRU wraparound + FieldBus + GPU upload frames: **`0` heap allocations**, **`0` NaN/Inf** |
