# StageCraft LED Volume, Gaffer Shaping, Mie Haze & Corneal Optics (`engine::render::lighting::cinema_frontier`)

> **Scope:** Authoritative architectural, optical-physics, Metal 3.1 GPU, and configuration manual for OrraMetal's Cinema Lighting Frontier (`OrraMetal/Engine/Render/Lighting/CinemaFrontier/`): ILM StageCraft curved cylindrical LED stage volume, overhead "Chicken Coop" ceiling softbox, camera-tracked inner frustum, virtual gaffer cards, 2D hierarchical Warp-MIP + Veach balance-heuristic MIS importance sampler (`StageCraftLedVolume.{h,hpp,metal}`), physical cinema light modifiers (variable 12°–65° Fresnel, 20°/40°/60° egg-crate honeycomb softbox grid, half/full single/double scrims & graduated net flags, animated Branchaloris/Venetian/Organic cookies, 5 spectral fixture SPDs) & Deakins-grade multi-scattering anisotropic Mie haze with 3D ground mist banks and drifting airborne dust motes (`CinematicLightShaping.{h,hpp,metal}`), and feature-film hero ocular look-dev optics featuring exact Snell ($\mathrm{IOR}=1.376$) corneal refraction caustics, anatomical limbal ring darkening, warm vascular sclera SSS, and 64-bit light-linked specular eye catchlights (`HeroLookDevOptics.{h,hpp,metal}`).
>
> **Mirrored Source Files:**
> - [StageCraftLedVolume.h](../../Render/Lighting/CinemaFrontier/StageCraftLedVolume.h), [StageCraftLedVolume.hpp](../../Render/Lighting/CinemaFrontier/StageCraftLedVolume.hpp), [StageCraftLedVolume.metal](../../Render/Lighting/CinemaFrontier/StageCraftLedVolume.metal)
> - [CinematicLightShaping.h](../../Render/Lighting/CinemaFrontier/CinematicLightShaping.h), [CinematicLightShaping.hpp](../../Render/Lighting/CinemaFrontier/CinematicLightShaping.hpp), [CinematicLightShaping.metal](../../Render/Lighting/CinemaFrontier/CinematicLightShaping.metal)
> - [HeroLookDevOptics.h](../../Render/Lighting/CinemaFrontier/HeroLookDevOptics.h), [HeroLookDevOptics.hpp](../../Render/Lighting/CinemaFrontier/HeroLookDevOptics.hpp), [HeroLookDevOptics.metal](../../Render/Lighting/CinemaFrontier/HeroLookDevOptics.metal)
> - [stage_craft_led_volume_config.json](../../Config/Render/Lighting/CinemaFrontier/stage_craft_led_volume_config.json)
> - [cinematic_light_shaping_config.json](../../Config/Render/Lighting/CinemaFrontier/cinematic_light_shaping_config.json)
> - [hero_look_dev_optics_config.json](../../Config/Render/Lighting/CinemaFrontier/hero_look_dev_optics_config.json)
> - [CinemaLightingFrontierTest.mm](../../../tests/CinemaLightingFrontierTest.mm) (Live Apple Silicon Metal 3.1 GPU verification & UE 5.9 VRAM/latency scorecard)
> - Curated DP Presets: `OrraMetal/Engine/Presets/Subsystems/CinemaLightingFrontier/` (4 complete studio presets)
>
> **Related Manuals:**
> - [CinemaFrontierLensSensorPrintAndRigs.md](../Camera/CinemaFrontierLensSensorPrintAndRigs.md) — downstream multi-element lenses, sensor noise/print pipeline & cinema rigs
> - [OpticalBenchFilmFilterLabAndFluentController.md](../Camera/OpticalBenchFilmFilterLabAndFluentController.md) — MTF optical bench, photochemical film lab & fluent camera controller
> - [TracksSmartFollowAndOneShotDirector.md](../Camera/TracksSmartFollowAndOneShotDirector.md) — virtual camera motion feeding StageCraft inner-frustum tracking

---

## Table of Contents

1. [Executive Overview, Cinematography Craft & Opt-In Footprint vs. UE 5.9](#1-executive-overview-cinematography-craft--opt-in-footprint-vs-ue-59)
2. [GPU Struct Byte-Offset Maps & Metal 3.1 Kernel Binding Hygiene](#2-gpu-struct-byte-offset-maps--metal-31-kernel-binding-hygiene)
3. [StageCraftLedVolume: Curved LED Wall, Inner Frustum, Virtual Gaffer Cards & 2D Warp-MIP](#3-stagecraftledvolume-curved-led-wall-inner-frustum-virtual-gaffer-cards--2d-warp-mip)
4. [CinematicLightShaping: Physical Modifiers, Spectral SPDs & Multi-Scattering Mie Haze](#4-cinematiclightshaping-physical-modifiers-spectral-spds--multi-scattering-mie-haze)
5. [HeroLookDevOptics: Exact Snell Corneal Caustics, Anatomical Eye & 64-Bit Catchlights](#5-herolookdevoptics-exact-snell-corneal-caustics-anatomical-eye--64-bit-catchlights)
6. [Complete Annotated JSON Configuration Reference & Curated DP Preset Catalog](#6-complete-annotated-json-configuration-reference--curated-dp-preset-catalog)
7. [End-to-End Compilable Objective-C++ / Metal 3.1 Integration Recipes](#7-end-to-end-compilable-objective-c--metal-31-integration-recipes)
8. [Live M5 Max Verification Scorecard, Optical Invariants & Troubleshooting Runbook](#8-live-m5-max-verification-scorecard-optical-invariants--troubleshooting-runbook)

---

## 1. Executive Overview, Cinematography Craft & Opt-In Footprint vs. UE 5.9

### 1.1 Studio Lighting & Look-Dev Philosophy: Three Frontier Disciplines

Real-time game lighting historically relied on punctual point/spot lights, flat single-scatter exponential fog, and baked eye-reflection cubemaps. Feature-film Directors of Photography (DPs) and virtual-production gaffers sculpt light completely differently — controlling **angular collimation**, **negative fill**, **unbleached textile bounce**, **multi-scattered atmospheric haze**, **camera-decoupled LED stages**, and **anatomical corneal optics**. The `engine::render::lighting::cinema_frontier` layer delivers all three frontier cinema disciplines as independent, zero-overhead-when-unused Metal 3.1 compute engines:

| Frontier Discipline | Real-World Production Craft | OrraMetal GPU Driver & Shader | Defining Optical & Physical Capability |
| :--- | :--- | :--- | :--- |
| **Virtual Production LED Stage** | *ILM StageCraft* ICVFX volume | `StageCraftLedVolumeEngine` (`StageCraftLedVolume.metal`, 6 kernels) | Curved 270°/360° cylindrical LED wall + 4×4 overhead "Chicken Coop" truss softbox + camera-tracked Inner Frustum decoupled from Outer Ambient Wall + Virtual Gaffer Cards (HDR Light Card, Duvetyne Black Flag, Unbleached Muslin Bounce, 1/4–Full Silk Scrim) + 2D Hierarchical Warp-MIP & Veach MIS (`> 4×` lower variance) + SMD pixel-pitch moiré & off-axis chromatic shift. |
| **Physical Gaffer Modifiers & Volumetric Haze** | *Roger Deakins* grip craft & *Blade Runner* silhouette haze | `CinematicLightShapingEngine` (`CinematicLightShaping.metal`, 4 kernels) | Variable 12°–65° super-Gaussian Fresnel lens, 20°/40°/60° egg-crate honeycomb softbox grid preserving Karis soft area speculars, exact EV half/full scrims & graduated net flags, zero-VRAM procedural animated Branchaloris/Venetian/Organic cookies, 5 CIE 1931 luminance-normalized physical fixture SPDs, Wrenninge multi-scattering dual-lobe Cornette-Shanks/HG Mie haze, 3D exponential ground mist banks, and sparkling airborne dust motes. |
| **Feature-Film Hero Ocular Optics** | Close-up theatrical eye look-dev | `HeroLookDevOpticsEngine` (`HeroLookDevOptics.metal`, 1 kernel) | Zero-LUT analytic Snell refraction ($\mathrm{IOR}=1.376$) through a `7.8 mm` convex anterior cornea onto a recessed `3.1 mm` concave iris bowl with 2D Newton-Raphson ray-bundle Jacobian caustic concentration (`far/near > 1.4×` vs flat Lambertian `< 0.7×`), view parallax refraction, procedural radial iris stroma & collarette, anatomical limbal ring darkening, warm vascular sclera SSS, and strict 64-bit light-linked specular catchlights (`> 5×` cornea boost, exact `0.0` unlinked skin spill). |

### 1.2 Coordinate Systems & Physical Units

- **World Space (`StageCraftLedVolume` & `CinematicLightShaping`):** Right-handed Z-up (`+Z` zenith, `+X` LED wall center forward, `+Y` left), distances in centimetres (`cm`), optical extinction coefficients in $\text{m}^{-1}$ (`baseHazeDensityPerM`, `peakDensityPerM`), luminous intensities in candela (`cd`), LED radiance in linear nits/relative HDR, and color temperatures in Kelvin (`1667–25000 K`) with CIE 1960 UCS $\pm D_{uv}$ green/magenta shift (`[-0.05, +0.05]`).
- **Eye-Local Anatomy Space (`HeroLookDevOptics`):** `+Z_eye` = optical gaze axis pointing out of the pupil, `+X_eye` = lateral, `+Y_eye` = superior (up), physical anatomical radii and anterior chamber depth strictly in **millimetres (`mm`)** matching Gullstrand human ocular anatomy (`corneaRadiusMm = 7.8`, `eyeballRadiusMm = 12.0`, `irisRadiusMm = 5.9`, `anteriorChamberDepthMm = 3.1`).
- **Shared CPU/GPU Single-Source Headers:** Every struct (`static_assert` size-locked), Planckian/Duv converter, Fresnel/Egg-Crate/Scrim/Cookie evaluator, dual-lobe Mie phase function, and Snell caustic Newton solver lives in dual-compiled `.h` headers (`#ifdef __METAL_VERSION__`) guaranteeing bit-consistent math between CPU verification/tools and Metal 3.1 compute shaders.

### 1.3 Opt-In Composition & Exact VRAM / Latency Scorecard vs. Unreal Engine 5.9

Each of the three drivers is strictly opt-in (`0 B` VRAM, `0` GPU cycles unless instantiated and initialized). Even when **all three** engines are active simultaneously at default production settings, total tracked GPU footprint is **`2.54 MiB`** — over **`100×` smaller than UE 5.9's `264 MiB` (1440p) / `384 MiB` (4K)** feature-film ICVFX + volumetric fog + eye look-dev baseline — while completing in **`< 0.40 ms` combined GPU p50** on Apple M5 Max:

| Subsystem | OrraMetal Tracked VRAM (Default) | Exact Allocation Breakdown | OrraMetal M5 Max GPU p50 Budget | UE 5.9 Reference Baseline (1440p / 4K) | OrraMetal Advantage |
| :--- | :---: | :--- | :---: | :---: | :--- |
| **1. `StageCraftLedVolume`** | **`0.46 MiB`** (`486,060 B`) | `64×64` RG11B10F ceiling (`16 KiB`) + `256×144` RG11B10F inner frustum (`144 KiB`) + `256×128` RG11B10F dome (`128 KiB`) + 9-level R32F Warp-MIP (`170.7 KiB`) + `128` cards (`16 KiB`) | **`< 0.15 ms`** (Dome + 9-level Warp-MIP + 1024 MIS queries) | `162 MiB` (nDisplay ICVFX LED Wall + Inner Frustum HDR + SkyLight Cubemap + Light Cards) | **`349×` lower VRAM**; zero cubemap prefilter stall; fused single-encoder Mips 0..4 |
| **2. `CinematicLightShaping`** | **`1.72 MiB`** (`1,806,336 B`) | Dual `64×36×48` RGBA16F 3D froxels (`1.69 MiB`) + `256` fixtures (`32 KiB`) + `64` mist banks (`4 KiB`) + **`0 B` cookie atlas** | **`< 0.19 ms`** (Fused froxel inject/accum + 1024 shaped queries) | `82 MiB` (Volumetric Fog `160×90×128` FP16 ×3 + `2048²` Light Function Cookie Atlas) | **`47.6×` lower VRAM**; 0 B procedural animated Branchaloris cookie; 4–10 octave multi-scattering |
| **3. `HeroLookDevOptics`** | **`0.36 MiB`** (`372,736 B`) | `128` eye lights (`12 KiB`) + `2048` queries (`224 KiB`) + `2048` results (`128 KiB`) + **`0 B` caustic LUTs** | **`< 0.06 ms`** (2048 hero eye pixels × 6 lights, 5–6 Newton iters) | `20 MiB` (Hero Eye Substrate/SSS + Reflection Capture + Caustic/Iris LUTs) | **`56×` lower VRAM**; exact analytic Snell + 2D Jacobian caustics with zero LUT discretization |
| **COMBINED TOTAL** | **`2.54 MiB`** (`2,665,132 B`) | All 3 frontier engines simultaneously active (plus zero-cap auto-growing buffers) | **`< 0.40 ms` p50** (CI hard gate) | **`264 MiB` (1440p) / `384 MiB` (4K)**, `~3.40 ms` | **`103.9×` (1440p) / `151.1×` (4K) VRAM reduction** & **`> 8.5×` faster GPU** |

### 1.4 Decision Tree: Virtual Production StageCraft vs. Physical Gaffer Rig, Haze & Hero Ocular Optics

```mermaid
flowchart TD
    Start["Scene Lighting & Look-Dev Goal"] --> Q1{"Virtual Production ICVFX Stage or Wrap-Around Studio Dome?"}
    Q1 -- "Yes" --> SC1["StageCraftLedVolumeEngine (270/360 deg Curved LED + Chicken-Coop Ceiling)"]
    SC1 --> Q1A{"Need Camera-Tracked Parallax Plate Behind Actors?"}
    Q1A -- "Yes" --> SC2["Enable Inner Frustum (inner_frustum_contributes_to_lighting: false for DP isolation)"]
    Q1A -- "No (Pure Studio IBL Dome)" --> SC3["Grade Outer Wall + Place Virtual Gaffer Cards (HDR / Duvetyne / Muslin / Silk)"]
    SC2 --> SC4{"Authentic Camera-to-LED Hardware Artifacts Wanted?"}
    SC4 -- "Yes (ICVFX Look)" --> SC5["enable_led_moire_simulation: true + enable_off_axis_shift: true"]
    SC4 -- "No (Clean CG Plate)" --> SC6["Disable Moire & Off-Axis Shift (Candlelight / Portrait Presets)"]

    Q1 -- "No (Location / Architectural Set)" --> Q2{"Need Directional Cinema Fixtures or Volumetric Atmosphere?"}
    SC3 & SC5 & SC6 --> Q2
    Q2 -- "Yes" --> SH1["CinematicLightShapingEngine"]
    SH1 --> Q2A{"Primary Light Shaping Need?"}
    Q2A -- "Controlled Spot-to-Flood Beam" --> M1["fixtureAttachFresnelLens (12..65 deg)"]
    Q2A -- "Soft Key Without Wall Spill" --> M2["fixtureAttachEggCrateGrid (20/40/60 deg + Soft Area GGX)"]
    Q2A -- "Balance Near vs Far Exposure" --> M3["fixtureAttachScrim (Half-Double -1.0 EV / Graduated Net)"]
    Q2A -- "Dappled Foliage / Slatted Shadows" --> M4["fixtureAttachBranchalorisCookie (0 B Procedural Canopy/Venetian)"]
    SH1 --> Q2B{"Atmospheric Silhouette Depth?"}
    Q2B -- "Blade Runner / Noir Haze" --> H1["Multi-Scattering Dual-Lobe Mie (4-5 octaves, g=0.82-0.84) + Ground Mist Banks + Dust Motes"]
    Q2B -- "Subtle Interior Air" --> H2["Low Base Density (0.014/m) + Dust Motes Only (enable_ground_mist_banks: false)"]

    M1 & M2 & M3 & M4 & H1 & H2 & Q2 --> Q3{"Close-Up Hero Character Eyes in Frame?"}
    Q3 -- "Yes" --> E1["HeroLookDevOpticsEngine (Exact Snell IOR=1.376 Caustics + Limbal + Sclera SSS)"]
    E1 --> E2["Attach Catchlights on kEyeChannelCatchlight (1 << 2) for >5x Glint & 0.0 Skin Spill"]
    Q3 -- "No" --> Done["Skip HeroLookDevOpticsEngine (0 B VRAM, 0 GPU Cycles)"]
    E2 --> Done2["Composite Final Cinema Lighting Passes"]
```

### 1.5 Virtual Production, Gaffer Rig & Hero Ocular Lifecycle State Machine

```mermaid
stateDiagram-v2
    [*] --> Uninitialized: "Opt-In: 0 B VRAM, 0 GPU cycles"
    Uninitialized --> ConfigValidated: "ConfigRegistry::loadEngine() + finishStrict()"
    ConfigValidated --> GpuInitialized: "initialize(MTLDevice, MTLLibrary, cfg)"

    state GpuInitialized {
        [*] --> IdleBuffersReady
        IdleBuffersReady --> StageCraftActive: "uploadGafferCards() (auto-grows past max_gaffer_cards)"
        StageCraftActive --> DomeAndWarpMipBuilt: "encodeUpdateDomeAndWarpMip() (Ceiling+Inner -> Composite+Mip0..4 -> Mip4..8)"
        DomeAndWarpMipBuilt --> StageEvaluated: "encodeEvaluateSurfaceBatch() / encodeEvaluateCameraRays()"
        StageEvaluated --> IdleBuffersReady

        IdleBuffersReady --> ShapingActive: "uploadFixtures() + uploadMistBanks() (zero hard cap)"
        ShapingActive --> FroxelsAndSurfaceBuilt: "encodeUpdateHazeAndEvaluateSurface() (3D Inject + Surface || -> Accum)"
        FroxelsAndSurfaceBuilt --> HazeRaysEvaluated: "encodeEvaluateHazeRays() (optional precision raymarch)"
        HazeRaysEvaluated --> IdleBuffersReady

        IdleBuffersReady --> HeroEyesActive: "uploadEyeLights() (64-bit channel masks)"
        HeroEyesActive --> CornealOpticsEvaluated: "encodeEvaluateEyeBatch() (5-6 iter Snell Newton + Catchlights)"
        CornealOpticsEvaluated --> IdleBuffersReady
    }

    GpuInitialized --> Reconfigured: "Preset switch / upward capacity override -> re-initialize()"
    Reconfigured --> GpuInitialized
```

### 1.6 Unified 11-Kernel Metal 3.1 Compute Pipeline

```mermaid
flowchart LR
    subgraph SC["StageCraftLedVolume.metal (6 Kernels, < 0.15 ms)"]
        K1["1. stageCraftBuildCeilingKernel (64x64)"]
        K2["2. stageCraftRenderInnerFrustumKernel (256x144)"]
        K3["3. stageCraftCompositeDomeKernel (256x128 + Fused Mips 0..4)"]
        K4["4. stageCraftWarpMipReduce4Kernel (Mips 4..8 -> 1x1)"]
        K5["5. stageCraftEvalLightingKernel (Veach MIS: Warp-MIP + Cos)"]
        K6["6. stageCraftEvalCameraRaysKernel (Inner Frustum + Moire + Off-Axis)"]
        K1 --> K3
        K2 --> K3
        K3 --> K4 --> K5
        K1 --> K6
        K2 --> K6
    end

    subgraph CLS["CinematicLightShaping.metal (4 Kernels, < 0.19 ms)"]
        K7["7. shapingEvalSurfaceKernel (Fresnel + EggCrate + Scrim + Cookie)"]
        K8["8. shapingHazeInjectFroxelsKernel (64x36x48 Dual-Lobe Mie + Mist + Motes)"]
        K9["9. shapingHazeAccumulateFroxelsKernel (Beer-Lambert Front-to-Back)"]
        K10["10. shapingEvalHazeRayKernel (Precision Raymarch Query)"]
        K8 --> K9
    end

    subgraph HLO["HeroLookDevOptics.metal (1 Kernel, < 0.06 ms)"]
        K11["11. heroLookDevOpticsEvalKernel (Snell IOR=1.376 Newton + Jacobian + 64-bit Catchlights)"]
    end

    CFG["Strict ConfigRegistry (3 JSONs + 4 DP Presets)"] --> SC & CLS & HLO
```

---

## 2. GPU Struct Byte-Offset Maps & Metal 3.1 Kernel Binding Hygiene

### 2.1 Class & GPU Record Architecture

```mermaid
classDiagram
    class StageCraftLedVolumeEngine {
        -id~MTLTexture~ ceilingTex_
        -id~MTLTexture~ innerFrustumTex_
        -id~MTLTexture~ domeRadianceTex_
        -id~MTLTexture~ warpMipTex_
        -vector~id~MTLTexture~~ warpMipViews_
        -id~MTLBuffer~ cardsBuf_
        +initialize(dev, lib, cfg, err) bool
        +uploadGafferCards(cards) uint32_t
        +encodeUpdateDomeAndWarpMip(cmd, state, flags)
        +encodeUpdateDomeAndEvaluateBatch(cmd, state, queries, flags) uint32_t
        +encodeEvaluateSurfaceBatch(cmd, state, queries, flags) uint32_t
        +encodeEvaluateCameraRays(cmd, state, rays, flags) uint32_t
        +vramBytes() size_t
    }

    class CinematicLightShapingEngine {
        -id~MTLTexture~ froxelInjectTex_
        -id~MTLTexture~ froxelAccumTex_
        -id~MTLBuffer~ fixturesBuf_
        -id~MTLBuffer~ mistBanksBuf_
        +initialize(dev, lib, cfg, err) bool
        +uploadFixtures(fixtures) uint32_t
        +uploadMistBanks(banks) uint32_t
        +encodeUpdateHazeFroxels(cmd, state, flags)
        +encodeUpdateHazeAndEvaluateSurface(cmd, state, queries, flags) uint32_t
        +encodeEvaluateSurfaceBatch(cmd, state, queries, flags) uint32_t
        +encodeEvaluateHazeRays(cmd, state, rays, flags) uint32_t
        +froxelAccumTexture() id~MTLTexture~
    }

    class HeroLookDevOpticsEngine {
        -id~MTLBuffer~ lightsBuf_
        -id~MTLBuffer~ queryBuf_
        -id~MTLBuffer~ resultBuf_
        +initialize(dev, lib, cfg, err) bool
        +uploadEyeLights(lights) uint32_t
        +encodeEvaluateEyeBatch(cmd, queries, ambientFloor, flags) uint32_t
        +eyeResults(count) span~HeroEyeResult~
        +vramBytes() size_t
    }

    class StageCraftState {
        +StageCraftLedVolumeConfig fromConfig()
        +toUniforms(...) StageCraftUniforms
    }
    class VolumetricCinemaHazeState {
        +fromConfig(cfg) VolumetricCinemaHazeState
        +toUniforms(...) CinematicShapingUniforms
    }
    class HeroLookDevOpticsConfig {
        +toUniforms(...) HeroEyeUniforms
    }

    StageCraftLedVolumeEngine ..> StageCraftState : "consumes"
    CinematicLightShapingEngine ..> VolumetricCinemaHazeState : "consumes"
    HeroLookDevOpticsEngine *-- HeroLookDevOpticsConfig
```

### 2.2 Exact `static_assert`-Verified GPU Struct Byte-Offset Layouts

Every GPU struct in all three `.h` headers is 16-byte aligned and guarded by compile-time `static_assert(sizeof(...) == N)` on BOTH C++ and Metal 3.1 compilers, guaranteeing zero packing drift.

#### A. `StageCraftLedVolume.h` GPU Structs

```text
StageCraftUniforms (sizeof = 256 bytes, static_assert verified)
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x0F: CfF4 stageOriginRadius     (xyz = stage floor center cm, w = wallRadiusCm)                                        |
| 0x10..0x1F: CfF4 wallGeom              (x = wallHeightCm, y = wallHalfArcRad, z = ceilingRadiusCm, w = timeSec)               |
| 0x20..0x2F: CfF4 outerTintBrightness   (rgb = linear outer wall tint, w = outerWallBrightness)                                |
| 0x30..0x3F: CfF4 outerHorizonAndFloor  (rgb = outer wall horizon tint, w = floorBounceAlbedo)                                 |
| 0x40..0x4F: CfF4 ceilingTintBrightness (rgb = linear ceiling softbox tint, w = ceilingBrightness)                             |
| 0x50..0x5F: CfF4 innerTintBrightness   (rgb = linear inner frustum tint, w = innerFrustumBrightness)                          |
| 0x60..0x6F: CfF4 camPosOverscan        (xyz = tracked camera world pos cm, w = innerFrustumOverscan)                          |
| 0x70..0x7F: CfF4 camForwardTanX        (xyz = unit camera forward, w = tan(halfHorizontalFov))                                |
| 0x80..0x8F: CfF4 camRightTanY          (xyz = unit camera right, w = tan(halfVerticalFov))                                    |
| 0x90..0x9F: CfF4 camUpFeather          (xyz = unit camera up, w = innerFrustumFeatherRad)                                     |
| 0xA0..0xAF: CfF4 ledHardwareParams     (x = pixelPitchMm, y = fillFactor, z = offAxisShiftStrength, w = focalMm)              |
| 0xB0..0xBF: CfU4 dimsA                 (x = wallWidth, y = wallHeight, z = ceilingDim, w = maxMipLevel)                       |
| 0xC0..0xCF: CfU4 dimsB                 (x = innerWidth, y = innerHeight, z = cardCount, w = StageCraftEvalFlags)              |
| 0xD0..0xDF: CfU4 queryAndSampleCounts  (x = queryCount, y = samplesPerQuery, z = frameSeed, w = reserved)                     |
| 0xE0..0xEF: CfF4 diffuseEnvAvgRgb      (rgb = dome average radiance hint for silk scrims, w = epsFloor = 1e-4)                |
| 0xF0..0xFF: CfF4 reservedTail          (16 B reserved)                                                                        |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+

LedGafferCard (sizeof = 128 bytes = 1 Apple Silicon cache line, static_assert verified)
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x0F: CfF4 dirOrCoordHalfW (Dir: xyz=unitDir,w=halfWRad | Wall: x=az,y=elev01,w=halfAz | Ceil: x=u,y=v,w=halfU)         |
| 0x10..0x1F: CfF4 upOrAxisHalfH   (Dir: xyz=upHint, w=halfHRad | Wall/Ceil: w=halfElev or halfV)                               |
| 0x20..0x2F: CfF4 colorBrightness (rgb = post-Kelvin/Duv linear color, w = brightness / emission nits)                         |
| 0x30..0x3F: CfF4 shapingParams   (x = strength/opacity, y = feather01, z = kelvin diag, w = silkDensity 0/1/2)                |
| 0x40..0x4F: CfU4 meta            (x = LedGafferCardType, y = LedCardPlacementMode, z = LedCardFlags, w = reserved)            |
| 0x50..0x53: uint32 channelMaskLo | 0x54..0x57: uint32 channelMaskHi | 0x58..0x5B: float bounceAmbientDrive | 0x5C..0x5F: rot  |
| 0x60..0x6F: CfF4 reservedA       (16 B reserved)                                                                              |
| 0x70..0x7F: CfF4 reservedB       (16 B reserved)                                                                              |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
```

```text
StageSurfaceQuery (sizeof = 80 bytes, static_assert verified) & StageShadeResult (sizeof = 48 bytes)
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| Query  0x00..0x0F: CfF4 posRough         (xyz = world pos cm, w = perceptual roughness [0.04..1.0])                           |
| Query  0x10..0x1F: CfF4 normalMetal      (xyz = unit surface normal, w = metallic [0..1])                                     |
| Query  0x20..0x2F: CfF4 viewDirF0        (xyz = unit view direction toward camera, w = dielectric F0)                         |
| Query  0x30..0x3F: CfF4 albedoSampleSeed (rgb = linear diffuse albedo [0..1], w = deterministic per-query seed)               |
| Query  0x40..0x4F: CfU4 channelMaskFlags (x = receiver mask lo32, y = receiver mask hi32, z = localFlags, w = reserved)       |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| Result 0x00..0x0F: CfF4 diffuseRgb       (rgb = importance-sampled diffuse reflected radiance, w = sampleCount)               |
| Result 0x10..0x1F: CfF4 specularRgb      (rgb = importance-sampled GGX specular reflected radiance, w = avgPdf)               |
| Result 0x20..0x2F: CfF4 totalRgb         (rgb = total combined radiance, w = Rec.709 diagnostic luminance)                    |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+

StageCameraRayQuery (48 B), StageCameraRayResult (48 B) & StageWarpMipUniforms (16 B) — all static_assert verified
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| CamRayQ 0x00..0x0F: CfF4 rayOriginPxPitch (xyz = ray origin cm, w = projected pixel footprint scale mm at 1 m)                |
| CamRayQ 0x10..0x1F: CfF4 rayDirFocal      (xyz = unit ray direction, w = reserved)                                            |
| CamRayQ 0x20..0x2F: CfU4 flagsMeta        (x = flags, y/z/w = reserved)                                                       |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| CamRayR 0x00..0x0F: CfF4 visibleRgb       (rgb = camera-visible LED radiance w/ inner frustum + moire/shift, w = hitDistCm)   |
| CamRayR 0x10..0x1F: CfF4 innerOuterDiag   (x = innerFrustumMask [0..1], y = moireFactor, z = offAxisAngleRad, w = regionId)   |
| CamRayR 0x20..0x2F: CfF4 innerPlateRgb    (rgb = pure tracked inner frustum radiance for A/B diagnostics, w = offAxisShift)   |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| WarpU   0x00..0x03: uint32 srcWidth | 0x04..0x07: uint32 srcHeight | 0x08..0x0B: uint32 numLevels | 0x0C..0x0F: uint32 tgW   |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
```

#### B. `CinematicLightShaping.h` GPU Structs

```text
CinematicShapingUniforms (sizeof = 192 bytes, static_assert verified)
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x0F: ClsF4 camPosNear        (xyz = camera world pos cm, w = hazeNearCm)                                               |
| 0x10..0x1F: ClsF4 camFwdFar         (xyz = unit camera forward, w = hazeFarCm)                                                |
| 0x20..0x2F: ClsF4 camRightTanX      (xyz = unit camera right, w = tan(halfHorizontalFov))                                     |
| 0x30..0x3F: ClsF4 camUpTanY         (xyz = unit camera up, w = tan(halfVerticalFov))                                          |
| 0x40..0x4F: ClsF4 baseHazeAlbedoDen (rgb = base haze scattering albedo, w = baseHazeDensityPerM)                              |
| 0x50..0x5F: ClsF4 miePhaseParams    (x = gForward, y = gBack, z = backWeight, w = timeSec)                                    |
| 0x60..0x6F: ClsF4 multiScatterParams(x = contribution a, y = extinctionScale b, z = anisotropyScale c, w = float(octaves))    |
| 0x70..0x7F: ClsF4 dustMoteParams    (x = moteDensity, y = moteSparkleGain, z = cellSizeCm, w = ambientHazeFloor)              |
| 0x80..0x8F: ClsF4 windVelocityCmSec (xyz = global airborne dust drift cm/s, w = reserved)                                     |
| 0x90..0x9F: ClsU4 countsFlags       (x = fixtureCount, y = mistBankCount, z = queryCount, w = CinemaHazeFlags)                |
| 0xA0..0xAF: ClsU4 froxelDimsSteps   (x = froxelW, y = froxelH, z = froxelD, w = hazeRaymarchSteps)                            |
| 0xB0..0xBF: ClsU4 reservedTail      (16 B reserved)                                                                           |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+

ShapedCinemaFixture (sizeof = 128 bytes = 1 Apple Silicon cache line, static_assert verified)
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x0F: ClsF4 posRadiusCm     (xyz = world pos cm, w = influence radius cm, <=0 unbounded)                                |
| 0x10..0x1F: ClsF4 tangentEmitterR (xyz = unit local X tangent, w = physical softbox/lens emitter radius cm)                   |
| 0x20..0x2F: ClsF4 bitangentBeam   (xyz = unit local Y bitangent, w = Fresnel full beam angle rad, 12..65 deg)                 |
| 0x30..0x3F: ClsF4 forwardCandela  (xyz = unit local +Z forward emission dir, w = peak luminous intensity cd)                  |
| 0x40..0x4F: ClsF4 colorIntensity  (rgb = spectral linear RGB lum-normalized, w = intensity multiplier)                        |
| 0x50..0x5F: ClsF4 modParamsA      (x = fresnelFieldRad, y = eggCrateRad, z = scrimCutEv, w = scrimAxisAngleRad)               |
| 0x60..0x6F: ClsF4 modParamsB      (x = cookieScale, y = cookieWindSpeed, z = cookieContrast, w = cookiePhaseSeed)             |
| 0x70..0x7F: ClsU4 meta            (x = spectrum | (flags << 8), y = scrimMode | (cookieMode << 8), z = maskLo, w = maskHi)    |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+

GroundMistBank (sizeof = 64 bytes, static_assert verified)
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x0F: ClsF4 centerRadiusCm (xyz = world center cm, w = horizontal radius cm)                                            |
| 0x10..0x1F: ClsF4 heightDensity  (x = baseZCm, y = heightFalloffCm, z = peakDensityPerM, w = noiseScalePerM)                  |
| 0x20..0x2F: ClsF4 albedoNoiseAmp (rgb = mist scattering albedo, w = noiseAmplitude [0..1])                                    |
| 0x30..0x3F: ClsF4 windDriftVel   (xyz = wind drift velocity cm/s, w = verticalThicknessCm, <=0 unbounded)                     |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
```

```text
ShapedSurfaceQuery (80 B), ShapedSurfaceResult (48 B), HazeRayQuery (48 B) & HazeRayResult (48 B) — all static_assert verified
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| SurfQ  0x00..0x0F: ClsF4 posRough         (xyz = world position cm, w = perceptual roughness)                                 |
| SurfQ  0x10..0x1F: ClsF4 normalMetal      (xyz = unit surface normal, w = metallic [0..1])                                    |
| SurfQ  0x20..0x2F: ClsF4 viewDirF0        (xyz = unit view direction toward camera, w = dielectric F0)                        |
| SurfQ  0x30..0x3F: ClsF4 albedoPad        (rgb = linear diffuse albedo [0..1], w = reserved)                                  |
| SurfQ  0x40..0x4F: ClsU4 channelMaskFlags (x = receiver mask lo, y = receiver mask hi, z = flags, w = reserved)               |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| SurfR  0x00..0x0F: ClsF4 diffuseRgb       (rgb = diffuse radiance, w = modifierFresnelEggProduct diagnostic)                  |
| SurfR  0x10..0x1F: ClsF4 specularRgb      (rgb = GGX specular radiance, w = modifierScrimFactor diagnostic)                   |
| SurfR  0x20..0x2F: ClsF4 totalRgb         (rgb = total combined radiance, w = modifierCookieFactor diagnostic)                |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| HazeQ  0x00..0x0F: ClsF4 rayOriginTMax    (xyz = ray origin cm, w = max march distance cm)                                    |
| HazeQ  0x10..0x1F: ClsF4 rayDirStepScale  (xyz = unit ray direction, w = step override, <=0 uses config haze_raymarch_steps)  |
| HazeQ  0x20..0x2F: ClsU4 flagsMask        (x = per-query CinemaHazeFlags override, y = maskLo, z = maskHi, w = reserved)      |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| HazeR  0x00..0x0F: ClsF4 inScatterTrans   (rgb = accumulated multi-scattered Mie radiance, w = final transmittance [0..1])    |
| HazeR  0x10..0x1F: ClsF4 diagnostics      (x = singleScatterLum, y = multiScatterGainLum, z = mistOpticalDepth, w = moteLum)  |
| HazeR  0x20..0x2F: ClsF4 reservedOut      (16 B reserved)                                                                     |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
```

#### C. `HeroLookDevOptics.h` GPU Structs

```text
HeroEyeUniforms (sizeof = 128 bytes = 1 Apple Silicon cache line, static_assert verified)
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x0F: HloF4 corneaOptics    (x = corneaIor 1.376, y = corneaF0 0.025, z = corneaRadiusMm 7.8, w = eyeballRadiusMm 12.0) |
| 0x10..0x1F: HloF4 irisAnatomy     (x = irisRadiusMm 5.9, y = anteriorChamberDepthMm 3.1, z = concavityMm 0.42, w = pupilMm)   |
| 0x20..0x2F: HloF4 limbalCaustic   (x = limbalWidthMm, y = limbalDarkening, z = causticFocusGain, w = causticJacobianClamp)    |
| 0x30..0x3F: HloF4 corneaAndSclera (x = corneaRoughness, y = scleraSssWrap, z = scleraRoughness, w = reserved)                 |
| 0x40..0x4F: HloF4 scleraSssTint   (rgb = vascular SSS tint [1.0, 0.44, 0.30], w = ambientEnvFloor)                            |
| 0x50..0x5F: HloU4 countsFlags     (x = lightCount, y = queryCount, z = snellNewtonIters, w = EyeOpticsFlags)                  |
| 0x60..0x6F: HloF4 reservedA       (16 B reserved)                                                                             |
| 0x70..0x7F: HloF4 reservedB       (16 B reserved)                                                                             |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+

EyeLightGpu (sizeof = 96 bytes, static_assert verified)
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x0F: HloF4 dirToLightAngularRad (xyz = unit dir in eye-local frame, w = angular radius rad)                            |
| 0x10..0x1F: HloF4 tangentHalfW         (xyz = unit tangent for rect/panel, w = angular half-width rad)                        |
| 0x20..0x2F: HloF4 bitangentHalfH       (xyz = unit bitangent for rect/panel, w = angular half-height rad)                     |
| 0x30..0x3F: HloF4 colorIntensity       (rgb = linear light color, w = illuminance/radiance intensity)                         |
| 0x40..0x4F: HloF4 catchlightParams     (x = catchlightGain, y = ringInnerRatio [0..0.95], z = softnessRad, w = reserved)      |
| 0x50..0x5F: HloU4 metaAndChannels      (x = shape | (flags << 8), y = channelMaskLo, z = channelMaskHi, w = reserved)         |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+

HeroEyeQuery (sizeof = 112 bytes, static_assert verified) & HeroEyeResult (sizeof = 64 bytes, static_assert verified)
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| Query  0x00..0x0F: localPosPupilMm (xy mm, z=pupilOverrideMm) | Result 0x00..0x0F: irisCausticRgb (rgb, w=causticFocusFactor) |
| Query  0x10..0x1F: viewDirEyeLocal (xyz unit, w=roughOverride)| Result 0x10..0x1F: scleraSssRgb   (rgb, w=limbalRingFactor)   |
| Query  0x20..0x2F: irisOuterRgb    (rgb, w=collaretteFrac)    | Result 0x20..0x2F: catchlightRgb  (rgb, w=corneaFresnelF)     |
| Query  0x30..0x3F: irisInnerRgb    (rgb, w=fiberStrength)     | Result 0x30..0x3F: totalRgb       (rgb, w=regionId 0..4)      |
| Query  0x40..0x4F: scleraAlbedoNrmX(rgb, w=nonEyeNrm.x)       +-------+-------+-------+-------+-------+-------+-------+-------+
| Query  0x50..0x5F: nonEyeNormalMeta(xyz normal, w=F0 override)                                                                |
| Query  0x60..0x6F: channelMaskFlags(x=maskLo, y=maskHi, z=EyeQueryFlags, w=reserved)                                          |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
```

### 2.3 Complete Metal 3.1 Compute Kernel Binding Table & Reserved Collaborator Protection

All 11 compute kernels execute inside isolated `MTLComputeCommandEncoder` passes using strictly low buffer indices `buffer(0..4)` and texture indices `texture(0..7)`. **Zero reserved collaborator render slots are ever touched:**
- Reserved Vertex `buffer(17)` / `buffer(18)`: **Untouched — zero conflict.**
- Reserved Fragment `buffer(15)` / `buffer(24)`: **Untouched — zero conflict.**
- Reserved Textures `texture(48..51)`: **Untouched — zero conflict.**

| Shader & Kernel Name | Buffers (`[[buffer(N)]]`) | Textures (`[[texture(N)]]`) | Threadgroup Shape |
| :--- | :--- | :--- | :---: |
| **`StageCraftLedVolume.metal`** | | | |
| `stageCraftBuildCeilingKernel` | `0`: `StageCraftUniforms` (setBytes), `1`: `LedGafferCard[]` | `0`: `ceilingOut` (`write`) | `8 × 8 × 1` |
| `stageCraftRenderInnerFrustumKernel` | `0`: `StageCraftUniforms` (setBytes) | `0`: `innerOut` (`write`) | `8 × 8 × 1` |
| `stageCraftCompositeDomeKernel` | `0`: `StageCraftUniforms` (setBytes), `1`: `LedGafferCard[]` | `0`: `ceilingTex` (`sample`), `1`: `innerTex` (`sample`), `2`: `domeOut` (`write`), `3..7`: `warpMip0..4Out` (`write`) | `16 × 16 × 1` (fused 5-level `sW[256]` reduction) |
| `stageCraftWarpMipReduce4Kernel` | `0`: `StageWarpMipUniforms` (setBytes) | `0`: `srcTex` (`read`), `1..4`: `dst1..4Tex` (`write`) | `min(16,srcW) × min(16,srcH) × 1` |
| `stageCraftEvalLightingKernel` | `0`: `StageCraftUniforms`, `1`: `StageSurfaceQuery[]`, `2`: `StageShadeResult[]` | `0`: `domeTex` (`sample`), `1`: `warpMipTex` (`sample`) | `64 × 1 × 1` |
| `stageCraftEvalCameraRaysKernel` | `0`: `StageCraftUniforms`, `1`: `LedGafferCard[]`, `2`: `StageCameraRayQuery[]`, `3`: `StageCameraRayResult[]` | `0`: `ceilingTex` (`sample`), `1`: `innerTex` (`sample`) | `64 × 1 × 1` |
| **`CinematicLightShaping.metal`** | | | |
| `shapingEvalSurfaceKernel` | `0`: `CinematicShapingUniforms`, `1`: `ShapedCinemaFixture[]`, `2`: `ShapedSurfaceQuery[]`, `3`: `ShapedSurfaceResult[]` | *(none)* | `64 × 1 × 1` |
| `shapingHazeInjectFroxelsKernel` | `0`: `CinematicShapingUniforms`, `1`: `ShapedCinemaFixture[]`, `2`: `GroundMistBank[]` | `0`: `froxelInjectOut` (`texture3d write`) | `4 × 4 × 4` |
| `shapingHazeAccumulateFroxelsKernel` | `0`: `CinematicShapingUniforms` | `0`: `froxelInjectIn` (`texture3d read`), `1`: `froxelAccumOut` (`texture3d write`) | `8 × 8 × 1` |
| `shapingEvalHazeRayKernel` | `0`: `CinematicShapingUniforms`, `1`: `ShapedCinemaFixture[]`, `2`: `GroundMistBank[]`, `3`: `HazeRayQuery[]`, `4`: `HazeRayResult[]` | *(none)* | `64 × 1 × 1` |
| **`HeroLookDevOptics.metal`** | | | |
| `heroLookDevOpticsEvalKernel` | `0`: `HeroEyeUniforms`, `1`: `EyeLightGpu[]`, `2`: `HeroEyeQuery[]`, `3`: `HeroEyeResult[]` | *(none)* | `64 × 1 × 1` |

### 2.4 Exhaustive Enum & Bitflag Reference (`engine::render::lighting::cinema_frontier`)

| Header | Enum Type | Exact Enumerator Tokens & Values |
| :--- | :--- | :--- |
| `StageCraftLedVolume.h` | `LedGafferCardType` | `kLedCardHdrLightCard = 0`, `kLedCardDuvetyneBlackFlag = 1`, `kLedCardUnbleachedMuslinBounce = 2`, `kLedCardSilkDiffusionScrim = 3` |
| `StageCraftLedVolume.h` | `LedSilkDensity` | `kLedSilkQuarter = 0` (`-0.25 EV`), `kLedSilkHalf = 1` (`-0.50 EV`), `kLedSilkFullGrid = 2` (`-1.25 EV`) |
| `StageCraftLedVolume.h` | `LedCardPlacementMode` | `kLedPlaceDirection = 0`, `kLedPlaceCylinderWall = 1`, `kLedPlaceCeiling = 2` |
| `StageCraftLedVolume.h` | `LedCardFlags` | `kLedCardFlagNone = 0`, `kLedCardFlagElliptical = 1<<0`, `kLedCardFlagVisibleToCamera = 1<<1`, `kLedCardFlagVisibleToLighting = 1<<2` |
| `StageCraftLedVolume.h` | `StageCraftEvalFlags` | `kStageEvalNone = 0`, `kStageEvalEnabled = 1<<0`, `kStageEvalInnerFrustumToLighting = 1<<1`, `kStageEvalLedMoire = 1<<2`, `kStageEvalOffAxisShift = 1<<3`, `kStageEvalUniformControl = 1<<4` |
| `StageCraftLedVolume.h` | `StageSurfaceRegion` | `kStageRegionOpenBay = 0`, `kStageRegionCylinderWall = 1`, `kStageRegionCeiling = 2`, `kStageRegionFloor = 3` |
| `CinematicLightShaping.h` | `CinemaFixtureSpectrum` | `kFixtureSpectrumCustom = 0`, `kFixtureSpectrumHmi5600K = 1`, `kFixtureSpectrumTungsten3200K = 2`, `kFixtureSpectrumCarbonArc5800K = 3`, `kFixtureSpectrumSodiumVapor2100K = 4`, `kFixtureSpectrumGasMantle2650K = 5` |
| `CinematicLightShaping.h` | `CinemaFixtureFlags` | `kFixtureFlagNone = 0`, `kFixtureFlagFresnelLens = 1<<0`, `kFixtureFlagEggCrateGrid = 1<<1`, `kFixtureFlagScrim = 1<<2`, `kFixtureFlagBranchalorisCookie = 1<<3`, `kFixtureFlagSoftAreaEmitter = 1<<4`, `kFixtureFlagVolumetricScatter = 1<<5` |
| `CinematicLightShaping.h` | `CinemaScrimMode` | `kScrimNone = 0`, `kScrimHalfSingle = 1`, `kScrimHalfDouble = 2`, `kScrimFullSingle = 3`, `kScrimFullDouble = 4`, `kScrimGraduatedNet = 5` |
| `CinematicLightShaping.h` | `CinemaCookieMode` | `kCookieNone = 0`, `kCookieBranchalorisCanopy = 1`, `kCookieVenetianCucoloris = 2`, `kCookieOrganicBreakup = 3` |
| `CinematicLightShaping.h` | `CinemaHazeFlags` | `kHazeFlagNone = 0`, `kHazeFlagEnabled = 1<<0`, `kHazeFlagGroundMist = 1<<1`, `kHazeFlagDustMotes = 1<<2`, `kHazeFlagSingleScatterOnly = 1<<3`, `kHazeFlagEnableCookies = 1<<4` |
| `HeroLookDevOptics.h` | `EyeLightShape` | `kEyeLightDirectional = 0`, `kEyeLightRectCard = 1`, `kEyeLightRingLight = 2`, `kEyeLightLedDomePanel = 3` |
| `HeroLookDevOptics.h` | `EyeLightFlags` | `kEyeLightFlagNone = 0`, `kEyeLightFlagIlluminatesIris = 1<<0`, `kEyeLightFlagIlluminatesCatchlight = 1<<1`, `kEyeLightFlagCatchlightOnly = 1<<2` |
| `HeroLookDevOptics.h` | `EyeOpticsFlags` | `kEyeOpticsNone = 0`, `kEyeOpticsEnabled = 1<<0`, `kEyeOpticsCornealCaustics = 1<<1`, `kEyeOpticsViewParallax = 1<<2`, `kEyeOpticsLimbalRing = 1<<3`, `kEyeOpticsScleraSss = 1<<4`, `kEyeOpticsCatchlights = 1<<5`, `kEyeOpticsFlatLambertianControl = 1<<6` |
| `HeroLookDevOptics.h` | `EyeQueryFlags` | `kEyeQueryFlagNone = 0`, `kEyeQueryFlagDirectIrisProbe = 1<<0`, `kEyeQueryFlagFlatLambertian = 1<<1`, `kEyeQueryFlagNonEyeSurface = 1<<2` |
| `HeroLookDevOptics.h` | 64-Bit Channels | `kEyeChannelAll = ~0ULL`, `kEyeChannelHeroBody = 1ULL<<1`, `kEyeChannelCatchlight = 1ULL<<2`, `kEyeChannelEnvironment = 1ULL<<4` |

---

## 3. StageCraftLedVolume: Curved LED Wall, Inner Frustum, Virtual Gaffer Cards & 2D Warp-MIP

Sources: [StageCraftLedVolume.h](../../Render/Lighting/CinemaFrontier/StageCraftLedVolume.h), [StageCraftLedVolume.hpp](../../Render/Lighting/CinemaFrontier/StageCraftLedVolume.hpp), [StageCraftLedVolume.metal](../../Render/Lighting/CinemaFrontier/StageCraftLedVolume.metal)

### 3.1 Physical Stage Geometry, Overhead "Chicken Coop" & CIE 1931 Planckian + $D_{uv}$ Color

`StageCraftLedVolumeEngine` models a physical soundstage volume centered at `stageOriginCm` with radius $R_{\text{wall}}$ (`800 cm`, `900 cm` in ILM preset), height $H_{\text{wall}}$ (`600 cm`), horizontal wrap arc (`270°` leaving a `90°` open camera/crew bay behind `-X`, or `360°` closed cyclorama), and circular overhead "Chicken Coop" ceiling softbox of radius $R_{\text{ceil}}$ (`720 cm`):

- **Region Classification (`stage_detail::classifyDomeDirection`):** Maps every equirectangular dome direction $\mathbf{d}$ (using `u ∈ [0,1) → φ ∈ [-π,π)` with `u=0.5` along `+X`, `v ∈ [0,1] → θ ∈ [0,π]` with `v=0` at `+Z`) into one of four physical stage surfaces: `kStageRegionCeiling`, `kStageRegionFloor` (soft bounce scaled by `0.12 * floorBounceAlbedo`), `kStageRegionCylinderWall` ($|\text{az}| \le \text{halfArc}$), or `kStageRegionOpenBay`.
- **Overhead "Chicken Coop" Ceiling (`stageCraftBuildCeilingKernel`):** Renders a `4 × 4` overhead softbox panel bay grid with dark aluminum truss ribs (`panelMask = 0.25 + 0.75 * seamX * seamY`) and soft circular radial falloff (`0.85 → 1.0`), then applies ceiling-visible virtual gaffer cards.
- **Kang et al. (2002) CIE 1931 Planckian Locus + CIE 1960 UCS $\pm D_{uv}$ (`cfKelvinDuvToLinearRgb`):** Converts `(kelvin ∈ [1667, 25000], duv ∈ [-0.05, +0.05])` to CIE $(x_c, y_c)$ via piecewise cubic polynomials in $t = 1000 / T$:
  - For $T \le 4000\text{ K}$: $x_c = -0.2661239\,t^3 - 0.2343589\,t^2 + 0.8776956\,t + 0.179910$; for $T > 4000\text{ K}$: $x_c = -3.0258469\,t^3 + 2.1070379\,t^2 + 0.2226347\,t + 0.240390$.
  - $y_c(x_c)$ uses three exact segments ($T \le 2222\text{ K}$, $2222 < T \le 4000\text{ K}$, $T > 4000\text{ K}$), followed by CIE 1960 UCS projection $(u_0, v_0) = (4 x_c, 6 y_c)/(-2 x_c + 12 y_c + 3)$, orthogonal shift $(u_1, v_1) = (u_0 - 0.60\,D_{uv},\; v_0 + 0.80\,D_{uv})$ ($+D_{uv}$ shifts green like HMI/fluorescents, $-D_{uv}$ shifts magenta), inverse mapping $(x_c, y_c) = (3 u_1, 2 v_1)/(2 u_1 - 8 v_1 + 4)$, D65 CIE XYZ → linear Rec.709 matrix transform, non-negative clamp, and normalization to **exact unit Rec.709 luminance** (`0.2126*R + 0.7152*G + 0.0722*B == 1.0`) so changing Kelvin never alters photometric exposure!

#### Runtime-Animatable `StageCraftState` Fields Beyond Static JSON Config

While `StageCraftState::fromConfig(cfg)` seeds static stage defaults from JSON, virtual-production shots animate additional real-time state fields every frame:

| `StageCraftState` Field | Type | Default | Live Virtual-Production Role |
| :--- | :---: | :---: | :--- |
| `stageOriginCm` | `simd_float3` | `{0, 0, 0}` | World-space center of the curved LED floor bay (`cm`). |
| `outerWallColorScale` | `simd_float3` | `{1, 1, 1}` | Artistic RGB grade multiplier applied on top of `outerWallKelvin`/`Duv`. |
| `outerHorizonColor` | `simd_float3` | `{1.05, 0.96, 0.88}` | Cyclorama horizon band tint (`55%` Gaussian blend centered at `elev = 0.35`). |
| `floorBounceAlbedo` | `float` | `0.25` | Soundstage floor bounce multiplier (`0.12 * floorBounceAlbedo * outerWall`). |
| `ceilingColorScale` | `simd_float3` | `{1, 1, 1}` | RGB grade multiplier on overhead 4×4 Chicken-Coop softbox. |
| `innerFrustumKelvin` / `Duv` | `float` | `6200.0` / `0.0` | Independent color temperature of camera-tracked inner frustum plate. |
| `innerFrustumBrightness` | `float` | `1.5` | Independent HDR exposure of camera-visible virtual-set background. |
| `innerFrustumColorScale` | `simd_float3` | `{1, 1, 1}` | Independent RGB artistic grade on camera plate (isolated from hero lighting). |
| `cameraPosCm` / `Forward` / `UpHint` | `simd_float3` | `{-260,0,160}` / `+X` / `+Z` | Live tracked cinema camera pose (feed directly from `CameraPose`!). |
| `cameraHorizontalFovDeg` / `Aspect` | `float` | `46.0` / `16/9` | Tracked lens FOV & gate aspect determining overscanned inner frustum cone. |
| `timeSec` / `frameSeed` | `float` / `uint32_t` | `0.0` / `1` | Animation clock and deterministic per-frame R2 Cranley-Patterson seed. |

### 3.2 Camera-Tracked Inner Frustum vs. Decoupled Outer Ambient Wall

In real ILM StageCraft ICVFX shoots, the portion of the curved LED wall seen directly through the cinema camera displays a perspective-correct, camera-tracked virtual environment (**Inner Frustum**), while the surrounding 270° LED wall (**Outer Wall**) is independently graded by the DP to light the actors cleanly without color pollution from background pans:

- `stageProjectInnerFrustum(worldPt, u, outNdcUv)` projects any cylinder wall hit point into the tracked camera's overscanned frustum ($\tan_X \cdot \text{overscan},\; \tan_Y \cdot \text{overscan}$) and computes a smooth edge feather mask (`innerFrustumFeatherDeg`).
- **Default DP Isolation (`inner_frustum_contributes_to_lighting: false`):** `stageCraftCompositeDomeKernel` skips the inner frustum when building `domeRadianceTex_` so panning the camera (`0° → +38°`) moves the cool sapphire virtual set across the wall (`stageCraftEvalCameraRaysKernel`) while hero actor lighting from the warm amber outer wall changes by **`< 1e-4`**!
- Set `inner_frustum_contributes_to_lighting: true` only when you intentionally want bright explosions or vehicle headlights inside the camera frustum to reflect back onto foreground faces.

### 3.3 Virtual Gaffer Cards (`LedGafferCard`)

Upload any count of `LedGafferCard` records via `uploadGafferCards(...)` (auto-grows GPU storage past `max_gaffer_cards` with zero hard cap). Cards support three placement modes (`kLedPlaceDirection` gnomonic tangent angles, `kLedPlaceCylinderWall` `(az, elev01)`, `kLedPlaceCeiling` `(u, v)`), optional elliptical mask (`kLedCardFlagElliptical`), in-plane roll (`rotationRad`), and independent `kLedCardFlagVisibleToCamera` / `kLedCardFlagVisibleToLighting` visibility flags:

| Card Type (`LedGafferCardType`) | Builder Helper | Radiometric Blending Equation in `applyGafferCards` | Verified Studio Effect |
| :--- | :--- | :--- | :--- |
| `kLedCardHdrLightCard` | `makeHdrLightCard(...)` | $\mathbf{C} \leftarrow \operatorname{mix}(\mathbf{C},\; \mathbf{c}_{\text{rgb}} \cdot L_{\text{nits}},\; m \cdot s)$ | Places emissive softbox / sky-panel key anywhere on dome without lighting-camera bleed. |
| `kLedCardDuvetyneBlackFlag` | `makeDuvetyneBlackFlag(...)` | $\mathbf{C} \leftarrow \mathbf{C} \cdot (1 - \operatorname{clamp}(m \cdot s,\; 0,\; 0.995))$ | Matte black negative fill cutting unwanted LED wall wrap by **`> 60%`** on targeted cheek. |
| `kLedCardUnbleachedMuslinBounce` | `makeUnbleachedMuslinBounce(...)` | $\mathbf{C} \leftarrow \mathbf{C}(1 - 0.35 m s) + \mathbf{c}_{\text{rgb}} \cdot (1.12, 0.94, 0.68) \cdot (B + B_{\text{amb}}) m s$ | Lifts shadow cheek warmly (**`> 1.8×`** lift, creamy `R > 1.45 * B` cotton bounce). |
| `kLedCardSilkDiffusionScrim` | `makeSilkDiffusionScrim(..., density)` | $\mathbf{C} \leftarrow \operatorname{mix}\!\big(\mathbf{C},\; \tau_{\text{silk}} \cdot \operatorname{mix}(\mathbf{C}, \bar{\mathbf{C}}_{\text{dome}} \mathbf{c}_{\text{rgb}}, \beta_{\text{diff}}),\; m s\big)$ | Exact monotonic stop cut: **1/4 Silk** (`-0.25 EV`, $\tau=0.8409$, $\beta=0.28$), **1/2 Silk** (`-0.50 EV`, $\tau=0.7071$, $\beta=0.54$), **Full Grid** (`-1.25 EV`, $\tau=0.4204$, $\beta=0.82$). |

### 3.4 Fused 2D Hierarchical Warp-MIP & Two-Strategy Veach MIS Importance Sampling

Sampling an HDR dome with bright compact light cards using uniform spherical Monte Carlo produces extreme firefly variance. `StageCraftLedVolume` builds a complete solid-angle-weighted luminance pyramid and samples it via **Two-Strategy Veach Balance-Heuristic MIS** in `< 0.15 ms`:

1. **Solid-Angle Luminance Weight (Mip 0):** For every equirectangular texel $(u, v)$,
   $$
   w_0(u, v) = \big(L(\mathbf{C}) + \epsilon_{\text{floor}}\big) \cdot \max(\sin\theta,\; 10^{-4}).
   $$
2. **Fused 5-Level Threadgroup Reduction (`stageCraftCompositeDomeKernel`):** Each `16 × 16` threadgroup writes `domeOut` + `warpMip0Out`, then immediately reduces `16×16 → 8×8 → 4×4 → 2×2 → 1×1` in shared `threadgroup float sW[256]`, outputting **Mips `0, 1, 2, 3, 4` in ONE dispatch**!
3. **Single-Pass Remaining Reduction (`stageCraftWarpMipReduce4Kernel`):** For a `256 × 128` dome (`9` mip levels total), ONE additional 4-level reduction collapses Mip 4 (`16 × 8`) directly to Mip 8 (`1 × 1`, storing dome-wide mean weight $w_{\text{top}}$). Zero extra VRAM is allocated for mip views (`newTextureViewWithPixelFormat` aliases `warpMipTex_`).
4. **Top-Down Hierarchical Warp Descent (`sampleHierarchicalWarpMip`):** Starting at `maxMip`, descends level-by-level splitting along X and/or Y proportionally to child weights using low-discrepancy R2 quasi-random samples (`kG1 = 0.7548777`, `kG2 = 0.5698403`) with per-query Wang-hash Cranley-Patterson shifts. Exact unbiased solid-angle PDF:
   $$
   p_{\text{warp}}(\omega) = \frac{w_{\text{leaf}} / w_{\text{top}}}{2\pi^2 \sin\theta}.
   $$
5. **Two-Strategy Veach Balance-Heuristic MIS (`stageCraftEvalLightingKernel`):** Allocates $n_{\text{cos}} = \max(1, N/4)$ cosine-weighted hemisphere samples around surface normal $\mathbf{N}$ ($p_{\text{cos}} = (\mathbf{N}\cdot\mathbf{L})/\pi$) and $n_{\text{warp}} = N - n_{\text{cos}}$ Warp-MIP samples, combining both with exact balance-heuristic denominator $1 / (n_{\text{warp}} p_{\text{warp}} + n_{\text{cos}} p_{\text{cos}})$. This preserves **statistical unbiasedness**, **energy conservation**, **`> 4×` variance reduction** on compact HDR light cards, AND clean noise-free shadow-side muslin bounce / Duvetyne flags even when a blazing key card sits behind the surface normal!

#### Default `256 × 128` 9-Level R32F Warp-MIP Pyramid Memory & Dispatch Map

| Mip Level | Resolution | Texels | Size (`R32Float`, `4 B/px`) | Producing Kernel & Pass | Reduction Step |
| :---: | :---: | :---: | :---: | :--- | :--- |
| `0` | `256 × 128` | `32,768` | `131,072 B` | `stageCraftCompositeDomeKernel` (Pass 2) | Solid-angle luminance $(L + \epsilon)\sin\theta$ |
| `1` | `128 × 64` | `8,192` | `32,768 B` | `stageCraftCompositeDomeKernel` (fused) | `2×2` shared `sW[256]` average (`8×8` active threads) |
| `2` | `64 × 32` | `2,048` | `8,192 B` | `stageCraftCompositeDomeKernel` (fused) | `2×2` shared `sW[256]` average (`4×4` active threads) |
| `3` | `32 × 16` | `512` | `2,048 B` | `stageCraftCompositeDomeKernel` (fused) | `2×2` shared `sW[256]` average (`2×2` active threads) |
| `4` | `16 × 8` | `128` | `512 B` | `stageCraftCompositeDomeKernel` (fused) | `2×2` shared `sW[256]` average (`1×1` per TG) |
| `5` | `8 × 4` | `32` | `128 B` | `stageCraftWarpMipReduce4Kernel` (Pass 3) | Step 0 (`splitX && splitY`, `2×2` avg) |
| `6` | `4 × 2` | `8` | `32 B` | `stageCraftWarpMipReduce4Kernel` (Pass 3) | Step 1 (`splitX && splitY`, `2×2` avg) |
| `7` | `2 × 1` | `2` | `8 B` | `stageCraftWarpMipReduce4Kernel` (Pass 3) | Step 2 (`splitX && splitY`, `2×2` avg) |
| `8` (`maxMip`) | `1 × 1` | `1` | `4 B` | `stageCraftWarpMipReduce4Kernel` (Pass 3) | Step 3 (`splitX` only, `2×1` avg $\to w_{\text{top}}$) |
| **Total** | `9` levels | **`43,691`** | **`174,764 B` (`170.7 KiB`)** | **Only 2 compute dispatches + 1 barrier** | Zero extra VRAM for per-mip `MTLTextureView`s |

### 3.5 Physical SMD LED Pixel-Pitch Moiré & Off-Axis Viewing-Angle Shift

In `stageCraftEvalCameraRaysKernel`, camera rays striking the cylindrical wall or ceiling optionally simulate physical SMD LED panel artifacts:
- **Pixel-Pitch Moiré (`kStageEvalLedMoire`):** Computes physical wall arc coordinate `arcMm = wallAz * wallRadius * 10` and `vertMm = (z - z0) * 10`, compares `ledPixelPitchMm` (`2.84 mm` typical ROE Black Pearl BP2V2) against projected camera pixel footprint `camFootprintMm = pxPitchAt1m * hitDistM`, yielding `nyquistRatio = pitchMm / camFootprintMm`, `aliasStrength = smoothstep(0.25, 1.35, nyquistRatio) * (1 - fillFactor)`, and periodic modulation `moireFactor = clamp(1 + aliasStrength * 0.35 * 0.5 * (cos(2π·arc/p) + cos(2π·vert/p)), 0.55, 1.45)`.
- **Off-Axis Viewing-Angle Shift (`kStageEvalOffAxisShift`):** At grazing angle $\cos\theta_v = \mathbf{N}_{\text{wall}}\cdot(-\mathbf{r}_d)$, applies $\text{grazing} = (1 - \cos\theta_v)^{1.6}$, luminance rolloff $\operatorname{mix}(1, \cos^{0.35}\theta_v, s)$, and characteristic SMD cyan/green off-axis tint $(1 - 0.38 s g,\; 1 + 0.08 s g,\; 1 + 0.28 s g)$.

```mermaid
sequenceDiagram
    participant App as Objective-C++ Render Loop
    participant Enc as Single MTLComputeCommandEncoder
    participant Tex as Private GPU Textures (0.46 MiB)

    App->>Enc: encodeUpdateDomeAndEvaluateBatch(cmd, state, queries)
    Enc->>Tex: Pass 1A: stageCraftBuildCeilingKernel -> ceilingTex (64x64)
    Enc->>Tex: Pass 1B (parallel): stageCraftRenderInnerFrustumKernel -> innerTex (256x144)
    Note over Enc,Tex: memoryBarrierWithScope(MTLBarrierScopeTextures)
    Enc->>Tex: Pass 2: stageCraftCompositeDomeKernel -> domeTex + Fused Warp-MIP 0..4
    Note over Enc,Tex: memoryBarrierWithScope(MTLBarrierScopeTextures)
    Enc->>Tex: Pass 3: stageCraftWarpMipReduce4Kernel -> Warp-MIP 5..8 (1x1 root)
    Note over Enc,Tex: memoryBarrierWithScope(MTLBarrierScopeTextures)
    Enc->>Tex: Pass 4: stageCraftEvalLightingKernel (reads domeTex + warpMipTex -> StageShadeResult[])
    Enc-->>App: endEncoding() (Total GPU p50 < 150 us on Apple M5 Max)
```

---

## 4. CinematicLightShaping: Physical Modifiers, Spectral SPDs & Multi-Scattering Mie Haze

Sources: [CinematicLightShaping.h](../../Render/Lighting/CinemaFrontier/CinematicLightShaping.h), [CinematicLightShaping.hpp](../../Render/Lighting/CinemaFrontier/CinematicLightShaping.hpp), [CinematicLightShaping.metal](../../Render/Lighting/CinemaFrontier/CinematicLightShaping.metal)

### 4.1 Four Physical Cinema Light Modifiers (`ShapedCinemaFixture`)

Every `ShapedCinemaFixture` (`128 B`) carries an orthonormal local light frame $(\mathbf{T}, \mathbf{B}, \mathbf{F})$, finite emitter radius `emitterRadiusCm` (broadening GGX speculars via Karis area-light roughness broadening $\alpha = \alpha_{\text{base}} + 0.5\sin\alpha_{\text{emit}}$ plus horizon wrap), 64-bit light-linking mask (`meta.z`, `meta.w`), smooth quartic distance window `rangeWindow = (1 - (d/R)^4)^2`, and four composable multiplicative optical modifiers evaluated in exact CPU/GPU parity:

1. **Variable Fresnel Lens (`shapingEvalFresnelLens`, `12°–65°` Spot-to-Flood):**
   Given off-axis angle $\theta = \arccos(\text{localDir.z})$, half-beam $\theta_b = \tfrac{1}{2}\text{beamAngleRad}$, and half-field $\theta_f = \tfrac{1}{2}\text{fieldAngleRad}$ (default $1.45\,\theta_b$), evaluates a smooth concentric super-Gaussian core calibrated to exact `0.50` at $\theta = \theta_b$ and windowed to `0.0` at $\theta_f$:
   $$
   G_{\text{Fresnel}}(\theta) = \exp\!\left(-\ln(2)\,u^2(0.75 + 0.25\,u)\right) \cdot \big(1 - \operatorname{smoothstep}(0.92\,\theta_b,\; \theta_f,\; \theta)\big), \quad u = \frac{\theta}{\theta_b}.
   $$
2. **Egg-Crate / Honeycomb Softbox Grid (`shapingEvalEggCrateGrid`, `20°/40°/60°`):**
   Models real square fabric louver geometry with cell cutoff angle $\alpha$:
   $$
   a_x = \operatorname{clamp}\!\left(1 - \frac{|l_x|/l_z}{\tan\alpha}, 0, 1\right), \quad
   \tilde{a}_x = a_x\big(1 + 0.35\,a_x(1 - a_x)\big), \quad
   G_{\text{grid}} = \tilde{a}_x \tilde{a}_y + (1 - \tilde{a}_x \tilde{a}_y)\cdot 0.015\,l_z^2.
   $$
   Preserves **`> 95%` on-axis peak** AND softbox emitter radius while cutting `45°` off-axis spill by **`> 80%`** on a `20°` grid!
3. **Half-Double Scrim & Graduated Net Flag (`shapingEvalScrim`):**
   Computes signed angular wire coordinate $s = (l_x / l_z)\sin\phi_{\text{axis}} + (l_y / l_z)\cos\phi_{\text{axis}}$ (`axisAngleDeg = 0` cuts the upper `+B` half). Exact EV cut $g = 2^{\text{cutEv}}$:
   - `kScrimFullSingle`: constant $2^{-0.5} = 0.7071$; `kScrimFullDouble`: constant $2^{\text{cutEv}}$.
   - `kScrimHalfSingle` / `kScrimHalfDouble`: crisp `±0.045` wire feather across $s = 0$ (e.g., cutting upper foreground subject half by exact **`50.0%`** at `-1.0 EV` while leaving lower/distant half at **`100.0%`**!).
   - `kScrimGraduatedNet`: smooth EV ramp $2^{\text{cutEv} \cdot \operatorname{smoothstep}(-0.45, +0.45, s)}$.
4. **Zero-VRAM Procedural Animated Cookies (`shapingEvalCookie`):**
   Projects `(u0, v0) = (localDir.xy / localDir.z) * scale` into three procedural cinema gobos requiring **zero texture atlas VRAM**:
   - `kCookieBranchalorisCanopy`: dual harmonic wind-swaying primary/secondary sinuous tree boughs + 2-octave fluttering leaf canopy fBm (achieves **`> 3×` dappled spatial contrast** with continuous organic temporal sway).
   - `kCookieVenetianCucoloris`: slatted architectural blind bands (`sin((4 v0 + 0.15 sin t) π)`).
   - `kCookieOrganicBreakup`: soft abstract cinema key-light breakup.

#### Calibrated Modifier Reference Table (Exact Attenuation Checkpoints)

| Modifier & Configuration | On-Axis ($\theta = 0^\circ$) | Half-Beam / Wire Center | Off-Axis (`45°` / Upper Half) | Key Invariant Verified |
| :--- | :---: | :---: | :---: | :--- |
| **Fresnel `12°` Spot** (`field = 17.4°`) | `1.000` | `0.500` at `6°` | `0.000` past `8.7°` | Razor-tight key spot; `> 5×` narrower than `65°` flood at `22°`. |
| **Fresnel `65°` Flood** (`field = 94.3°`) | `1.000` | `0.500` at `32.5°` | Smooth falloff to `47.1°` | Broad theatrical wash with soft concentric edge. |
| **Egg-Crate `20°` Louver** | `1.000` (`> 95%` peak) | `0.56` at `10°` | `~0.013` (`> 80%` cut at `45°`) | Kills wall spill while keeping `45 cm` softbox specular size! |
| **Egg-Crate `40°` / `60°` Louver** | `1.000` | Monotonic `60° > 40° > 20°` | Soft cutoff past `40°` / `60°` | Balanced studio key collimation (`40°` default). |
| **Half-Single / Half-Double Scrim** (`-0.5 / -1.0 EV`) | `0.854 / 0.750` at wire $s=0$ | `±0.045` feather band | `70.7% / 50.0%` upper, `100.0%` lower | Balances near-subject upper intensity without altering distant lower exposure. |
| **Graduated Net Flag** (`cutEv = -2.0`) | `0.500` at $s = 0$ | Smoothstep across `[-0.45, +0.45]` | `25.0%` at $s \ge +0.45$, `100%` at $s \le -0.45$ | Seamless horizon / foreground gradient attenuation. |

### 4.2 Five Physical Spectral Fixture Presets (`cinemaSpectrumToLinearRgb`)

Every preset approximates real CIE 1931 2° spectral power distribution (SPD) chromaticity normalized to **exact unit Rec.709 luminance (`1.000`)**:

| Enum (`CinemaFixtureSpectrum`) | Physical Source & SPD Signature | Raw Linear RGB (Pre-Norm) | Luminance-Normalized RGB |
| :--- | :--- | :---: | :---: |
| `kFixtureSpectrumHmi5600K` | 5600 K rare-earth HMI arc (+Duv crisp daylight) | `(0.945, 1.022, 0.968)` | `(0.9434, 1.0203, 0.9664)` |
| `kFixtureSpectrumTungsten3200K` | 3200 K Tungsten-Halogen Planckian continuous | `(1.540, 0.905, 0.348)` | `(1.5403, 0.9052, 0.3481)` |
| `kFixtureSpectrumCarbonArc5800K` | 5800 K Brute Carbon Arc (energetic blue-violet tail) | `(0.955, 0.992, 1.215)` | `(0.9547, 0.9917, 1.2146)` |
| `kFixtureSpectrumSodiumVapor2100K` | 2100 K High-Pressure Sodium (589 nm D-line amber, depleted blue) | `(1.985, 0.798, 0.098)` | `(1.9854, 0.7982, 0.0980)` |
| `kFixtureSpectrumGasMantle2650K` | 2650 K Welsbach thorium/cerium incandescent mantle (ivory-gold) | `(1.585, 0.915, 0.118)` | `(1.5852, 0.9151, 0.1180)` |

### 4.3 Deakins Multi-Scattering Anisotropic Dual-Lobe Mie Haze, Ground Mist & Dust Motes

1. **Dual-Lobe Cornette-Shanks + Henyey-Greenstein Mie Phase (`shapingDualLobeMiePhase`):**
   Combines a strong forward Cornette-Shanks halo ($g_{\text{fwd}} \approx 0.82\text{–}0.84$, producing iconic luminous haloes around backlit practical streetlamps with **`> 6×` forward-to-90°-side ratio**) with a subtle backward Henyey-Greenstein lobe ($g_{\text{back}} \approx -0.25$, weight $w_b \approx 0.15$):
   $$
   P_{\text{CS}}(\mu, g) = \frac{3}{8\pi}\frac{(1-g^2)(1+\mu^2)}{(2+g^2)(1+g^2-2g\mu)^{3/2}}, \qquad
   P_{\text{HG}}(\mu, g) = \frac{1}{4\pi}\frac{1-g^2}{(1+g^2-2g\mu)^{3/2}},
   $$
   $$
   P_{\text{Mie}}(\mu) = (1 - w_b)\,P_{\text{CS}}(\mu, g_{\text{fwd}}) + w_b\,P_{\text{HG}}(\mu, g_{\text{back}}), \qquad \mu = \mathbf{r}_d \cdot \mathbf{L}.
   $$
2. **Wrenninge Multi-Scattering Octave Summation (`evalPointVolumetricScatter`):**
   Single-scattering Beer-Lambert haze turns dark and muddy at high optical depth $\tau_{\text{light}} = \sigma_t d_m$. Summing $N_{\text{oct}}$ octaves (`4` default, `5` in *Deakins Blade Runner* preset, up to `10+` via override) with geometric decay $(a^k, b^k, c^k)$ reduces extinction and broadens phase anisotropy on higher bounces, yielding luminous deep haze penetration (**`> 1.35×` lift** over 1-octave `kHazeFlagSingleScatterOnly`):
   $$
   \mathbf{L}_{\text{scatter}} = \mathbf{E}_{\text{light}}\,\boldsymbol{\alpha}_{\text{alb}}\,\sigma_t \sum_{k=0}^{N_{\text{oct}}-1} a^k\,e^{-\tau_{\text{light}}\,b^k}\,P_{\text{Mie}}\!\big(\mu;\; g_{\text{fwd}} c^k,\; g_{\text{back}} c^k,\; w_b\big).
   $$
3. **3D Exponential Ground Mist Banks (`GroundMistBank`):**
   Localized drifting fog pools combining smooth radial envelope (`1 - smoothstep(0.35, 1.0, r/R)`), exponential vertical decay $e^{-\max(z - z_{\text{base}}, 0)/H_{\text{falloff}}}$, soft floor/ceiling caps, and wind-advected 3D value noise (`evalMediumAtPoint`), concentrating optical depth strongly near the floor (**`> 10×`** higher at `z = 25 cm` vs `z = 520 cm`).
4. **Drifting Airborne Dust Motes (`evalDriftingDustMoteGlint`):**
   Advects world point $\mathbf{P}$ by `windVelocityCmSec * timeSec` across `dustMoteCellSizeCm` (`32 cm`) cells, hashes two harmonically floating sub-cell motes with sharp Gaussian sparkle envelopes (`exp(-22 * d^2)`) and narrow forward phase ($g = 0.88$) so motes glisten strictly inside illuminated practical light cones!
5. **Logarithmic 3D Froxel Grid (`64 × 36 × 48` `RGBA16Float`):**
   `shapingHazeInjectFroxelsKernel` maps slice $z$ logarithmically via $d(z) = z_{\text{near}}(z_{\text{far}}/z_{\text{near}})^{(z+0.5)/D}$, writing `(totalScatter.rgb, sigmaT)`. `shapingHazeAccumulateFroxelsKernel` integrates front-to-back with analytical constant-density Beer-Lambert slice integration:
   $$
   T_{\text{step}} = e^{-\sigma_t \Delta s_m}, \qquad
   \mathbf{L}_{\text{accum}} \mathrel{+}= T \cdot \mathbf{L}_{\text{in}} \cdot \frac{1 - T_{\text{step}}}{\sigma_t}, \qquad
   T \leftarrow T \cdot T_{\text{step}}.
   $$
   In `encodeUpdateHazeAndEvaluateSurface`, `shapingEvalSurfaceKernel` dispatches in parallel with `shapingHazeInjectFroxelsKernel` inside ONE compute encoder before the single texture barrier!

#### Area-Softened Cook-Torrance Smith-GGX BRDF (`evalShapedBrdf`) & Runtime `VolumetricCinemaHazeState`

To guarantee that large egg-crate softboxes (`emitterRadiusCm = 45 cm`) preserve realistic wide specular highlights instead of shrinking to harsh punctual pinpoints, `shaping_detail::evalShapedBrdf` computes angular emitter extent $\sin\alpha_{\text{emit}} = \operatorname{clamp}(r_{\text{emit}} / \max(d, r_{\text{emit}}), 0, 0.85)$ and applies Karis (2013) area-light GGX roughness broadening + soft horizon wrap:
$$
(\mathbf{N}\cdot\mathbf{L})_{\text{soft}} = \operatorname{clamp}\!\left(\frac{\mathbf{N}\cdot\mathbf{L} + 0.5\sin\alpha_{\text{emit}}}{1 + 0.5\sin\alpha_{\text{emit}}},\; 0,\; 1\right), \qquad
\alpha = \operatorname{clamp}\!\big(r^2 + 0.5\sin\alpha_{\text{emit}},\; 0.0016,\; 1\big),
$$
with energy-preserving normalization blend $\operatorname{mix}(1,\; \alpha_{\text{base}}^2 / \alpha^2,\; 0.5)$, height-correlated Smith-GGX visibility $V = 0.5 / (\text{ggx}_V + \text{ggx}_L)$, and Schlick Fresnel $\mathbf{F} = \mathbf{F}_0 + (1 - \mathbf{F}_0)(1 - \mathbf{V}\cdot\mathbf{H})^5$.

| `VolumetricCinemaHazeState` Runtime Field | Type | Default | Live Per-Frame Role |
| :--- | :---: | :---: | :--- |
| `cameraPosCm` / `Forward` / `UpHint` | `simd_float3` | `{0,0,160}` / `+X` / `+Z` | Anchors the `64 × 36 × 48` logarithmic froxel frustum in world space. |
| `cameraHorizontalFovDeg` / `Aspect` | `float` | `50.0` / `16/9` | Sets froxel frustum horizontal/vertical tangent extents (`tanX`, `tanY`). |
| `windVelocityCmSec` | `simd_float3` | `{12.0, 6.0, -2.5}` | Advects airborne dust motes across 3D cells every frame (`cm/s`). |
| `timeSec` | `float` | `0.0` | Drives wind-swaying Branchaloris canopy boughs, mist noise drift, and dust mote harmonic sparkle. |

```mermaid
sequenceDiagram
    participant App as Objective-C++ Render Loop
    participant Enc as Single MTLComputeCommandEncoder
    participant Vol as Dual 64x36x48 RGBA16F Froxels (1.69 MiB)

    App->>Enc: encodeUpdateHazeAndEvaluateSurface(cmd, hazeState, surfQueries)
    Enc->>Vol: Pass 1A: shapingHazeInjectFroxelsKernel (4x4x4 TG, Dual-Lobe Mie + Mist + Motes)
    Enc->>App: Pass 1B (parallel): shapingEvalSurfaceKernel (Fresnel + EggCrate + Scrim + Cookie -> SurfResult[])
    Note over Enc,Vol: memoryBarrierWithScope(MTLBarrierScopeTextures)
    Enc->>Vol: Pass 2: shapingHazeAccumulateFroxelsKernel (8x8x1 TG, Analytical Beer-Lambert 0..47)
    Enc-->>App: endEncoding() -> bind froxelAccumTexture() in scene lighting shader
```

#### Worked Wrenninge Multi-Scattering Octave Table (*Deakins Blade Runner* Preset: $a=0.62, b=0.42, c=0.64, g_{\text{fwd}}=0.84, g_{\text{back}}=-0.25$)

| Octave $k$ | Contribution $a^k$ | Extinction Scale $b^k$ | Effective $g_{\text{fwd}} \cdot c^k$ | Effective $g_{\text{back}} \cdot c^k$ | Transmittance $e^{-\tau b^k}$ at $\tau = 2.0$ | Physical Role in Deep Haze |
| :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| `0` (Single) | `1.000` | `1.000` | `+0.840` | `-0.250` | `0.135` | Razor-sharp forward Cornette-Shanks halo around lamp core |
| `1` | `0.620` | `0.420` | `+0.538` | `-0.160` | `0.432` | Mid-angle atmospheric corona softening beam boundary |
| `2` | `0.384` | `0.176` | `+0.344` | `-0.102` | `0.703` | Deep penetration glow illuminating mid-corridor mist |
| `3` | `0.238` | `0.074` | `+0.220` | `-0.066` | `0.862` | Broad diffuse silhouette lift separating foreground actors |
| `4` | `0.148` | `0.031` | `+0.141` | `-0.042` | `0.940` | Near-isotropic far-field ambient scattering floor (`> 1.35×` lift) |

```mermaid
xychart-beta
    title "Egg-Crate Collimation (20/40/60 deg) & Dual-Lobe Mie Forward Scattering (g=0.82, log10 scale)"
    x-axis "Off-Axis Angle (deg)" [0, 10, 20, 30, 40, 50, 60, 70, 80, 90]
    y-axis "Normalized Transmission [0..1] / Scaled Mie Phase" 0.0 --> 1.15
    line "Egg-Crate 20 deg Grid" [1.00, 0.56, 0.015, 0.014, 0.013, 0.012, 0.010, 0.008, 0.006, 0.002]
    line "Egg-Crate 40 deg Grid" [1.00, 0.82, 0.61, 0.34, 0.015, 0.013, 0.010, 0.008, 0.005, 0.002]
    line "Egg-Crate 60 deg Grid" [1.00, 0.93, 0.82, 0.68, 0.50, 0.28, 0.015, 0.010, 0.006, 0.002]
    line "Mie Phase P(theta)/P(0) (g_fwd=0.82)" [1.00, 0.54, 0.19, 0.07, 0.03, 0.016, 0.010, 0.007, 0.005, 0.004]
```

---

## 5. HeroLookDevOptics: Exact Snell Corneal Caustics, Anatomical Eye & 64-Bit Catchlights

Sources: [HeroLookDevOptics.h](../../Render/Lighting/CinemaFrontier/HeroLookDevOptics.h), [HeroLookDevOptics.hpp](../../Render/Lighting/CinemaFrontier/HeroLookDevOptics.hpp), [HeroLookDevOptics.metal](../../Render/Lighting/CinemaFrontier/HeroLookDevOptics.metal)

### 5.1 Gullstrand Anatomical Ocular Geometry (Eye-Local Millimetre Space)

Every human eye is a compound refractive optical instrument — NOT a painted diffuse sphere. `HeroLookDevOptics` models the exact anterior anatomy in millimetres (`+Z_eye` gaze axis):

- **Convex Anterior Corneal Dome (`hloCorneaDomeGeometry`):** Spherical cap of radius $R_c = 7.8\text{ mm}$ whose apex sits at $z = \text{ACD} = 3.1\text{ mm}$ (sphere center at $z_0 = \text{ACD} - R_c = -4.7\text{ mm}$), with refractive index $\mathrm{IOR} = 1.376$ and normal-incidence Schlick reflectance $F_0 = ((1.376-1)/(1.376+1))^2 \approx 0.025$:
  $$
  z_c(x, y) = (\text{ACD} - R_c) + \sqrt{R_c^2 - (x^2 + y^2)}, \qquad
  \mathbf{N}_c(x, y) = \frac{(x,\; y,\; \sqrt{R_c^2 - r^2})}{R_c}.
  $$
- **Recessed Concave Iris Stroma (`hloConcaveIrisGeometry`):** Recessed bowl of radius $R_i = 5.9\text{ mm}$ and concavity $c = 0.42\text{ mm}$ whose surface normal tilts inward toward the optical axis:
  $$
  z_i(x, y) = -c\!\left(1 - \frac{x^2 + y^2}{R_i^2}\right), \qquad
  \mathbf{N}_{\text{iris}}(x, y) = \operatorname{normalize}\!\left(-\frac{2c}{R_i^2}x,\; -\frac{2c}{R_i^2}y,\; 1\right).
  $$
- **View Parallax Refraction (`refractViewToIris`):** Traces the camera view ray $\mathbf{V}$ into the corneal dome via Snell's law ($\eta = 1/\mathrm{IOR}$) and intersects the concave iris plane in two exact steps, displacing the sampled iris coordinates naturally with viewing angle so the iris appears physically recessed beneath a wet refractive lens.

```text
Anatomical Gullstrand Ocular Cross-Section (Eye-Local Millimetres, +Z_eye = Gaze Axis)

                             +Z_eye (Camera / Gaze Axis)
                                        ^
                                  , - ~ | ~ - ,            <- Anterior Corneal Dome: R_c = 7.8 mm, IOR = 1.376, F0 = 0.025
                              , '       | Apex  ' ,           z_apex = +3.1 mm (Anterior Chamber Depth)
                            ,           | (+3.1)    ,
             Key Light     /  \  Snell  |            \     <- 55 deg Oblique Key Light (+X side) refracts inward:
             from +55 deg /    \ Refract|             \       focuses converging ray bundle onto FAR opposing (-X) iris!
        (-X Far Crescent)/      \       |              \ (+X Near Side: limbal self-shadowed)
           =============|====[  * * ]===|===(   )=======|=============  z = 0.0 mm (Limbus border, R_i = 5.9 mm)
         Sclera SSS     \    Far Iris   |   Pupil (1.8) /     Sclera SSS
         (R_e = 12.0 mm) \   Caustic    |  Concave Bowl/      (Warm Vascular Terminator Wrap)
                          \  Crescent   |  (-0.42 mm) /
```

#### Diagnostic `HeroEyeResult::totalRgb.w` Region Classification

| `totalRgb.w` Value | Region Meaning | Primary Active Shading Terms |
| :---: | :--- | :--- |
| `0.0` | **Optical Black Pupil** (`r < pupilRadiusMm`) | Zero iris diffuse (`pupilMaskDiag < 0.5`), full wet corneal Fresnel catchlight (`catchlightRgb`). |
| `1.0` | **Iris Stroma** (`pupil <= r < limbus`) | Snell corneal caustic + `5%` aqueous bounce + radial fibers + collarette + view parallax + corneal catchlight. |
| `2.0` | **Anatomical Limbal Ring** (`limbalFactorDiag < 0.85`) | Corneal-scleral border darkening (`limbalRingDarkening = 0.68..0.72`) + smooth sclera transition. |
| `3.0` | **Sclera & Wet Conjunctiva** (`corneaMask <= 0.5`) | Pre-integrated warm vascular sclera SSS (`scleraSssWrap = 0.45..0.48`) + `0.45×` wet conjunctiva specular. |
| `4.0` | **Unlinked Non-Eye Surface** (`kEyeQueryFlagNonEyeSurface`) | Standard Lambertian diffuse; `catchlightRgb == 0.0` strictly when `kEyeChannelCatchlight` bit is absent. |

### 5.2 Inverse Snell + 2D Ray-Bundle Jacobian Caustic Concentration Solver

Why do feature-film portraits under oblique `55°` side light exhibit a glowing jewel-like crescent on the **far opposing side** of the iris (`-X` when the key light is on `+X`)? Because the convex corneal dome acts as a converging refractive lens! A flat Lambertian sphere shades the near side bright and the far side dark (`far/near < 0.7×`), which immediately screams "uncanny CG."

`hloSolveCornealIrisCaustic` solves the exact inverse Snell problem analytically per pixel in **`5–6` Newton-Raphson iterations** with **zero LUT textures**:

1. **Forward Snell Map $\mathbf{F}_L(\mathbf{x}_c) \mapsto \mathbf{x}_{\text{iris}}$ (`hloForwardSnellCorneaToIris`):**
   Given corneal entry point $\mathbf{x}_c \in \mathbb{R}^2$ and incoming light direction $-\mathbf{L}$, computes $\cos\theta_i = \mathbf{L}\cdot\mathbf{N}_c$, refracted ray $\mathbf{T} = \operatorname{normalize}(-\eta\mathbf{L} + (\eta\cos\theta_i - \cos\theta_t)\mathbf{N}_c)$, and two-step intersection with the concave iris bowl.
2. **Physics-Guided Newton-Raphson Inversion:**
   Initializes $\mathbf{x}_c^{(0)} = \mathbf{x}_{\text{iris}} + \frac{0.65\,\text{ACD}}{\max(L_z, 0.32)}\mathbf{L}_{xy}$ (clamped inside $0.90\,R_i$). Each iteration computes the exact `2 × 2` finite-difference Jacobian $\mathbf{J}$ at $h = 0.025\text{ mm}$ (`25 µm`) and takes a trust-region-clamped (`1.25 mm` max step) Newton update $\Delta\mathbf{x}_c = \mathbf{J}^{-1}(\mathbf{x}_{\text{target}} - \mathbf{F}_L(\mathbf{x}_c))$ until residual error `< 1e-5 mm²`. Rays whose converged entry point exceeds transparent corneal radius $R_i$ are smoothly attenuated by the physical limbal aperture mask (`smoothstep(0.94 R_i, 1.03 R_i, entryR)`), automatically casting authentic limbal self-shadows on the near side!
3. **Exact Ray-Bundle Flux Conservation & Caustic Concentration:**
   By flux conservation across the corneal differential area $dA_c = dx_c\,dy_c / N_{c,z}$ projecting onto iris area $dA_{\text{iris}} = |\det\mathbf{J}|\,dx_c\,dy_c$, the exact refracted caustic irradiance factor is:
   $$
   E_{\text{caustic}}(\mathbf{x}_{\text{iris}}) =
   \big(1 - F_{\text{Schlick}}(\cos\theta_i, F_0)\big) \cdot
   \frac{\cos\theta_i / \max(N_{c,z}, 0.15)}{\max(|\det\mathbf{J}|,\; J_{\text{clamp}})} \cdot
   \max(\mathbf{N}_{\text{iris}}\cdot(-\mathbf{T}), 0) \cdot
   A_{\text{limbal}}(\|\mathbf{x}_c^*\|).
   $$
   Multiplied by `causticFocusGain` (`1.25`, `1.35` in *HeroPortrait* preset) plus a subtle `5%` internal aqueous-chamber bounce floor, this produces **`far/near > 1.4×`** opposing caustic focus under a `55°` side key vs **`< 0.7×`** on the `kEyeOpticsFlatLambertianControl` control!

```mermaid
xychart-beta
    title "55 deg Oblique Side Key (+X): Iris Luminance Profile (Far -X Crescent vs Near +X)"
    x-axis "Iris Horizontal Coordinate x (mm, -X = Far Opposing, +X = Near Light Side)" [-4.5, -4.1, -3.6, -3.1, -2.6, 2.6, 3.1, 3.6, 4.1, 4.5]
    y-axis "Relative Iris Stroma Irradiance Factor" 0.0 --> 1.8
    line "Exact Snell IOR=1.376 Corneal Caustic (far/near > 1.4x)" [1.58, 1.46, 1.32, 1.18, 1.04, 0.62, 0.54, 0.45, 0.34, 0.22]
    line "Flat Lambertian Negative Control (far/near < 0.7x)" [0.24, 0.31, 0.39, 0.46, 0.53, 0.88, 0.91, 0.94, 0.96, 0.97]
```

### 5.3 Procedural Iris Stroma, Anatomical Limbal Ring, Sclera SSS & 64-Bit Light-Linked Catchlights

- **Iris Stroma & Optical Black Pupil (`evalIrisStromaAlbedo`):** Crisp optical black pupil margin (`smoothstep(r_p - 0.08, r_p + 0.10, r)`), radial fibrous crypts (3-harmonic azimuthal wave at frequencies `34 / 61 / 19`), Gaussian Fuchs collarette peak at `collaretteRadiusFrac` (`0.45–0.48`), and anatomical **limbal ring darkening** centered at $R_i - 0.35\,w_{\text{limbus}}$ (`limbalRingDarkening = 0.68`, `0.72` in portrait preset).
- **Warm Vascular Sclera Subsurface Scatter:** Beyond the smooth corneal-to-scleral limbal blend (`[R_i - 0.15, R_i + 0.25]`), evaluates eyeball normal $\mathbf{N}_{\text{sclera}}$ (`eyeballRadiusMm = 12.0 mm`), wraps illumination across the shadow terminator via `wrapped = clamp((ndl + scleraWrap)/(1 + scleraWrap), 0, 1)`, and tints the scattered band warmly by `scleraSssTint * 1.15` (`[1.0, 0.44, 0.30]`), topped by a wet conjunctiva specular (`F0 = 0.022`, `scleraRoughness = 0.14`).
- **Art-Directable 64-Bit Light-Linked Eye Catchlights (`evalCatchlightSpecular`):**
  On film sets, gaffers place tiny "eye-light" Obie lamps or crisp bounce cards strictly to keep an actor's eyes alive in dark scenes without washing out facial shadows. `EyeLightGpu` enforces 64-bit light-linking bitmasks (`hloChannelMasksOverlap`):
  - Standard channels: `kEyeChannelHeroBody = 1ULL << 1`, **`kEyeChannelCatchlight = 1ULL << 2`**, `kEyeChannelEnvironment = 1ULL << 4`, `kEyeChannelAll = ~0ULL`.
  - Setting `kEyeLightFlagCatchlightOnly` + `channelMask = kEyeChannelCatchlight` illuminates ONLY the wet corneal Fresnel catchlight (`> 5×` specular boost on cornea) across four art-directable shapes (`kEyeLightDirectional` GGX glint, `kEyeLightRectCard` softbox window, `kEyeLightLedDomePanel` curved LED tile reflection with subtle `0.85 + 0.15 cos(gx/hw)` dome modulation, and `kEyeLightRingLight` annular portrait ring light), while producing **EXACT `0.0`** radiance on unlinked skin and background surfaces!

### 5.4 Entity-Relationship Diagram: CinemaLightingFrontier Schemas & 64-Bit Light Linking

```mermaid
erDiagram
    CONFIG_REGISTRY ||--|| STAGE_CRAFT_CONFIG : "loads (schema v1)"
    CONFIG_REGISTRY ||--|| LIGHT_SHAPING_CONFIG : "loads (schema v1)"
    CONFIG_REGISTRY ||--|| HERO_OPTICS_CONFIG : "loads (schema v1)"
    DP_LIGHTING_PRESET ||--o{ CONFIG_REGISTRY : "adds sparse override root (4 presets)"

    STAGE_CRAFT_ENGINE ||--|| STAGE_CRAFT_UNIFORMS : "256 B"
    STAGE_CRAFT_ENGINE ||--o{ LED_GAFFER_CARD : "128 B (zero hard cap)"
    STAGE_CRAFT_ENGINE ||--|| WARP_MIP_PYRAMID : "R32F 9-level MIS PDF"

    LIGHT_SHAPING_ENGINE ||--|| SHAPING_UNIFORMS : "192 B"
    LIGHT_SHAPING_ENGINE ||--o{ SHAPED_CINEMA_FIXTURE : "128 B (64-bit mask)"
    LIGHT_SHAPING_ENGINE ||--o{ GROUND_MIST_BANK : "64 B"
    LIGHT_SHAPING_ENGINE ||--|| FROXEL_VOLUME_3D : "dual 64x36x48 RGBA16F"

    HERO_OPTICS_ENGINE ||--|| HERO_EYE_UNIFORMS : "128 B"
    HERO_OPTICS_ENGINE ||--o{ EYE_LIGHT_GPU : "96 B (64-bit mask)"
    LIGHT_LINKING_CHANNELS ||--o{ LED_GAFFER_CARD : "channelMaskLo/Hi"
    LIGHT_LINKING_CHANNELS ||--o{ SHAPED_CINEMA_FIXTURE : "meta.z/w"
    LIGHT_LINKING_CHANNELS ||--o{ EYE_LIGHT_GPU : "kEyeChannelCatchlight (1<<2)"
```

---

## 6. Complete Annotated JSON Configuration Reference & Curated DP Preset Catalog

All three modules enforce `schema_version: 1` and strict `ConfigReader::finishStrict()` checking.

### 6.1 `stage_craft_led_volume_config.json` (29 Keys)

**Engine Registry Key:** `"Render/Lighting/CinemaFrontier/StageCraftLedVolume"`  
**File Path:** [stage_craft_led_volume_config.json](../../Config/Render/Lighting/CinemaFrontier/stage_craft_led_volume_config.json)

| JSON Key | C++ Field (`StageCraftLedVolumeConfig`) | Type | JSON Default | Strict Bounds | Notes & Tuning |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `schema_version` | *(validated)* | `uint` | `1` | `== 1` | Strict schema contract. |
| `enabled` | `enabled` | `bool` | `true` | `bool` | Master toggle (`kStageEvalEnabled`). |
| `wall_width` | `wallWidth` | `uint` | `256` | Po2 `[16, 16384]` | Equirectangular dome width (must be power of two for Warp-MIP!). |
| `wall_height` | `wallHeight` | `uint` | `128` | Po2 `[16, 16384]` | Equirectangular dome height (must be power of two!). |
| `ceiling_dim` | `ceilingDim` | `uint` | `64` | Po2 `[8, 4096]` | Square resolution of overhead Chicken-Coop ceiling texture. |
| `inner_frustum_width` | `innerFrustumWidth` | `uint` | `256` | `[16, 16384]` | Camera-tracked inner frustum plate width (`320` in ILM preset, `1920` tested). |
| `inner_frustum_height` | `innerFrustumHeight` | `uint` | `144` | `[16, 16384]` | Camera-tracked inner frustum plate height (`180` in ILM preset, `1080` tested). |
| `use_rg11b10f_dome` | `useRg11b10fDome` | `bool` | `true` | `bool` | `true` = `RG11B10Float` (`4 B/px`, half VRAM); `false` = `RGBA16Float` (`8 B/px`). |
| `max_gaffer_cards` | `maxGafferCards` | `uint` | `128` | `>= 1` | Initial GPU card buffer capacity (auto-grows upward; `32768` tested). |
| `max_queries` | `maxQueries` | `uint` | `4096` | `>= 16` | Initial query/result buffer capacity (auto-grows upward; `262144` tested). |
| `importance_samples_per_query` | `importanceSamplesPerQuery` | `uint` | **`16`** *(C++ struct init `24`)* | `>= 1` | Total Veach MIS samples per query (`32` in ILM & HeroPortrait presets). |
| `wall_radius_cm` | `wallRadiusCm` | `float` | `800.0` | `>= 50.0` | Curved LED wall radius (`900 cm` in ILM preset). |
| `wall_height_cm` | `wallHeightCm` | `float` | `600.0` | `>= 50.0` | LED wall vertical height (`640 cm` in ILM preset). |
| `wall_arc_deg` | `wallArcDeg` | `float` | `270.0` | `[45.0, 360.0]` | Wrap arc (`270°` open camera bay, `360°` closed studio cyclorama). |
| `ceiling_radius_cm` | `ceilingRadiusCm` | `float` | `720.0` | `>= 50.0` | Overhead Chicken-Coop ceiling softbox radius (`820 cm` in ILM preset). |
| `outer_wall_kelvin` | `outerWallKelvin` | `float` | `5600.0` | `[1667, 25000]` | Ambient outer wall color temperature (`K`). |
| `outer_wall_duv` | `outerWallDuv` | `float` | `0.0` | `[-0.05, 0.05]` | CIE 1960 UCS green (`+`) / magenta (`-`) shift. |
| `outer_wall_brightness` | `outerWallBrightness` | `float` | `1.0` | `>= 0.0` | Linear outer wall HDR intensity scalar. |
| `ceiling_kelvin` | `ceilingKelvin` | `float` | `5400.0` | `[1667, 25000]` | Overhead softbox color temperature (`K`). |
| `ceiling_duv` | `ceilingDuv` | `float` | `0.0` | `[-0.05, 0.05]` | Overhead softbox green/magenta shift. |
| `ceiling_brightness` | `ceilingBrightness` | `float` | `1.25` | `>= 0.0` | Linear ceiling softbox HDR brightness. |
| `inner_frustum_overscan` | `innerFrustumOverscan` | `float` | `1.12` | `[1.0, 2.0]` | Overscan margin around camera FOV preventing black borders on fast pans. |
| `inner_frustum_feather_deg` | `innerFrustumFeatherDeg` | `float` | `3.5` | `[0.1, 45.0]` | Smooth edge blend between inner frustum plate and outer wall. |
| `inner_frustum_contributes_to_lighting` | `innerFrustumContributesToLighting` | `bool` | `false` | `bool` | `false` isolates hero lighting from camera pan/frustum grade. |
| `enable_led_moire_simulation` | `enableLedMoireSimulation` | `bool` | `true` | `bool` | Enables physical SMD pixel-pitch aliasing in camera rays. |
| `enable_off_axis_shift` | `enableOffAxisShift` | `bool` | `true` | `bool` | Enables grazing-angle SMD luminance drop + cyan/green color shift. |
| `led_pixel_pitch_mm` | `ledPixelPitchMm` | `float` | `2.84` | `[0.25, 50.0]` | Physical LED pitch (`2.84 mm` ROE BP2V2; `1.9 mm` fine-pitch wall). |
| `led_fill_factor` | `ledFillFactor` | `float` | `0.44` | `[0.1, 0.98]` | Active diode emitter fill ratio (lower fill increases moiré contrast). |
| `off_axis_shift_strength` | `offAxisShiftStrength` | `float` | `0.22` | `[0.0, 1.0]` | Magnitude of off-axis viewing-angle chromatic shift. |

### 6.2 `cinematic_light_shaping_config.json` (29 Keys)

**Engine Registry Key:** `"Render/Lighting/CinemaFrontier/CinematicLightShaping"`  
**File Path:** [cinematic_light_shaping_config.json](../../Config/Render/Lighting/CinemaFrontier/cinematic_light_shaping_config.json)

| JSON Key | C++ Field (`CinematicLightShapingConfig`) | Type | Default | Strict Bounds | Notes & Tuning |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `schema_version` | *(validated)* | `uint` | `1` | `== 1` | Strict schema contract. |
| `enabled` | `enabled` | `bool` | `true` | `bool` | Master toggle (`kHazeFlagEnabled`). |
| `max_shaped_fixtures` | `maxShapedFixtures` | `uint` | `256` | `>= 1` | Initial fixture buffer capacity (auto-grows; `65536` tested). |
| `max_mist_banks` | `maxMistBanks` | `uint` | `64` | `>= 1` | Initial ground mist bank capacity (auto-grows; `4096` tested). |
| `max_queries` | `maxQueries` | `uint` | `4096` | `>= 16` | Initial query/result buffer capacity (auto-grows; `262144` tested). |
| `froxel_width` | `froxelWidth` | `uint` | `64` | `[8, 1024]` | 3D volumetric froxel X resolution (`160` high-tier tested). |
| `froxel_height` | `froxelHeight` | `uint` | `36` | `[8, 1024]` | 3D volumetric froxel Y resolution (`90` high-tier tested). |
| `froxel_depth` | `froxelDepth` | `uint` | `48` | `[4, 512]` | 3D logarithmic depth slices (`128` high-tier tested). |
| `haze_raymarch_steps` | `hazeRaymarchSteps` | `uint` | `40` | `>= 4` | Default steps for `shapingEvalHazeRayKernel` (`48` in Deakins preset). |
| `haze_near_cm` | `hazeNearCm` | `float` | `30.0` | `>= 1.0` | Froxel frustum near plane (`cm`). |
| `haze_far_cm` | `hazeFarCm` | `float` | `6000.0` | `>= 50.0` | Froxel frustum far plane (`8500 cm` in Deakins preset). |
| `base_haze_density_per_m` | `baseHazeDensityPerM` | `float` | `0.018` | `>= 0.0` | Uniform ambient haze extinction $\sigma_t$ ($\text{m}^{-1}$; `0.042` Deakins). |
| `base_haze_albedo` | `baseHazeAlbedo` | `vec3` | `[0.92, 0.94, 0.97]` | `[0.0, 1.0]^3` | Base aerosol single-scattering albedo. |
| `mie_g_forward` | `mieGForward` | `float` | `0.82` | `[0.0, 0.95]` | Forward Cornette-Shanks anisotropy (`0.84` dramatic practical haloes). |
| `mie_g_back` | `mieGBack` | `float` | `-0.25` | `[-0.95, 0.0]` | Backward Henyey-Greenstein anisotropy. |
| `mie_back_lobe_weight` | `mieBackLobeWeight` | `float` | `0.15` | `[0.0, 0.5]` | Blend weight of backward Mie lobe ($w_b$). |
| `multi_scatter_octaves` | `multiScatterOctaves` | `uint` | `4` | `>= 1` | Wrenninge multi-scattering octave count (`5` Deakins, `10` tested). |
| `multi_scatter_contribution` | `multiScatterContribution` | `float` | `0.55` | `[0.0, 0.95]` | Amplitude decay $a$ per higher scatter octave. |
| `multi_scatter_extinction_scale` | `multiScatterExtinctionScale` | `float` | `0.45` | `[0.05, 1.0]` | Optical depth multiplier $b$ per octave (lower = deeper glow). |
| `multi_scatter_anisotropy_scale` | `multiScatterAnisotropyScale` | `float` | `0.65` | `[0.05, 1.0]` | Phase anisotropy decay $c$ per octave (more isotropic deeper). |
| `enable_ground_mist_banks` | `enableGroundMistBanks` | `bool` | `true` | `bool` | Enables `GroundMistBank` evaluation (`kHazeFlagGroundMist`). |
| `enable_dust_motes` | `enableDustMotes` | `bool` | `true` | `bool` | Enables drifting sparkling dust motes (`kHazeFlagDustMotes`). |
| `dust_mote_density` | `dustMoteDensity` | `float` | `0.35` | `[0.0, 1.0]` | Cell occupancy probability for floating motes. |
| `dust_mote_sparkle_gain` | `dustMoteSparkleGain` | `float` | `3.5` | `>= 0.0` | Specular glint multiplier inside directional light beams. |
| `dust_mote_cell_size_cm` | `dustMoteCellSizeCm` | `float` | `32.0` | `>= 4.0` | 3D spatial grid spacing of mote cells (`cm`). |
| `default_fresnel_beam_deg` | `defaultFresnelBeamDeg` | `float` | `32.0` | `[12.0, 65.0]` | Default Fresnel spot-to-flood beam angle (`deg`). |
| `default_egg_crate_deg` | `defaultEggCrateDeg` | `float` | `40.0` | `[5.0, 85.0]` | Default egg-crate honeycomb cutoff angle (`20°` tight drama). |
| `default_scrim_cut_ev` | `defaultScrimCutEv` | `float` | `-1.0` | `[-6.0, 0.0]` | Default double-scrim / graduated net cut in stops (`EV`). |
| `enable_branchaloris_cookie` | `enableBranchalorisCookie` | `bool` | `true` | `bool` | Global cookie switch (`kHazeFlagEnableCookies`). |

### 6.3 `hero_look_dev_optics_config.json` (26 Keys)

**Engine Registry Key:** `"Render/Lighting/CinemaFrontier/HeroLookDevOptics"`  
**File Path:** [hero_look_dev_optics_config.json](../../Config/Render/Lighting/CinemaFrontier/hero_look_dev_optics_config.json)

| JSON Key | C++ Field (`HeroLookDevOpticsConfig`) | Type | Default | Strict Bounds | Notes & Tuning |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `schema_version` | *(validated)* | `uint` | `1` | `== 1` | Strict schema contract. |
| `enabled` | `enabled` | `bool` | `true` | `bool` | Master toggle (`kEyeOpticsEnabled`). |
| `max_eye_lights` | `maxEyeLights` | `uint` | `128` | `>= 1` | Initial eye light buffer capacity (auto-grows; `4096` tested). |
| `max_eye_queries` | `maxEyeQueries` | `uint` | `2048` | `>= 16` | Initial eye query buffer capacity (auto-grows; `262144` tested). |
| `cornea_ior` | `corneaIor` | `float` | `1.376` | `[1.0, 2.5]` | Physical human anterior corneal refractive index. |
| `cornea_f0` | `corneaF0` | `float` | `0.025` | `[0.001, 0.25]` | Normal-incidence wet tear-film Fresnel reflectance. |
| `cornea_radius_mm` | `corneaRadiusMm` | `float` | `7.8` | `[3.0, 30.0]` | Anterior corneal radius of curvature (`mm`). |
| `eyeball_radius_mm` | `eyeballRadiusMm` | `float` | `12.0` | `[5.0, 50.0]` | Adult human globe radius (`mm`). |
| `iris_radius_mm` | `irisRadiusMm` | `float` | `5.9` | `[1.5, 20.0]` | Visible iris / corneal aperture radius (`mm`). |
| `anterior_chamber_depth_mm` | `anteriorChamberDepthMm` | `float` | `3.1` | `[0.5, 15.0]` | Distance from corneal apex to iris plane (`mm`). |
| `iris_concavity_mm` | `irisConcavityMm` | `float` | `0.42` | `[0.0, 5.0]` | Central bowl concavity depth (`0.45 mm` in HeroPortrait preset). |
| `default_pupil_radius_mm` | `defaultPupilRadiusMm` | `float` | `1.8` | `[0.3, 8.0]` | Default pupil radius when `localPosPupilMm.z <= 0`. |
| `limbal_ring_width_mm` | `limbalRingWidthMm` | `float` | `0.65` | `[0.05, 4.0]` | Anatomical corneal-scleral darkening ring width (`mm`). |
| `limbal_ring_darkening` | `limbalRingDarkening` | `float` | `0.68` | `[0.0, 0.95]` | Peak limbal ring attenuation (`0.72` in HeroPortrait preset). |
| `caustic_focus_gain` | `causticFocusGain` | `float` | `1.25` | `>= 0.0` | Artistic gain scaling exact Snell Jacobian caustic (`1.35` portrait). |
| `caustic_jacobian_clamp` | `causticJacobianClamp` | `float` | `0.22` | `[0.02, 2.0]` | Minimum `|det J|` floor preventing infinite caustic fold spikes. |
| `snell_newton_iterations` | `snellNewtonIterations` | `uint` | `5` | `[2, 16]` | Inverse Snell Newton-Raphson iterations (`6` in HeroPortrait preset). |
| `cornea_roughness` | `corneaRoughness` | `float` | `0.022` | `[0.003, 0.5]` | Wet tear-film GGX roughness (`0.018` glass-crisp portrait). |
| `sclera_sss_wrap` | `scleraSssWrap` | `float` | `0.45` | `[0.0, 1.0]` | Sclera terminator wrap factor (`0.48` portrait). |
| `sclera_sss_tint` | `scleraSssTint` | `vec3` | `[1.0, 0.44, 0.30]` | `[0.0, 2.0]^3` | Warm vascular red-orange subsurface scatter tint. |
| `sclera_roughness` | `scleraRoughness` | `float` | `0.14` | `[0.01, 1.0]` | Wet conjunctiva specular roughness (`0.12` portrait). |
| `enable_corneal_caustics` | `enableCornealCaustics` | `bool` | `true` | `bool` | Enables exact Snell corneal-to-iris caustic solver. |
| `enable_view_parallax_refraction` | `enableViewParallaxRefraction` | `bool` | `true` | `bool` | Refracts view ray through cornea onto recessed iris plane. |
| `enable_limbal_ring` | `enableLimbalRing` | `bool` | `true` | `bool` | Enables anatomical limbal border darkening. |
| `enable_sclera_sss` | `enableScleraSss` | `bool` | `true` | `bool` | Enables warm vascular sclera wrap scatter. |
| `enable_light_linked_catchlights` | `enableLightLinkedCatchlights` | `bool` | `true` | `bool` | Enables 64-bit light-linked specular catchlights. |

### 6.4 Curated DP Lighting Preset Catalog (`OrraMetal/Engine/Presets/Subsystems/CinemaLightingFrontier/`)

All 4 presets live at `recommended_stack_layer: 3`, pass strict manifest & deep-subset overlay audits in `CinemaLightingFrontierTest.mm` Suite 0, and target distinct feature-film looks:

| Preset Folder ID | Overridden Modules | Signature Key Overrides | GPU & VRAM Profile |
| :--- | :--- | :--- | :--- |
| **`ILM_StageCraft_LedVolume`** | `stage_craft_led_volume`, `hero_look_dev_optics` | `inner_frustum: 320×180`, `max_gaffer_cards: 256`, `importance_samples_per_query: 32`, `wall_radius_cm: 900`, `wall_height_cm: 640`, `ceiling_radius_cm: 820`, `outer_wall_brightness: 1.15`, `ceiling_brightness: 1.4`, `inner_frustum_overscan: 1.15`, `led_fill_factor: 0.42`, `off_axis_shift_strength: 0.25`, `cornea_roughness: 0.02`, `caustic_focus_gain: 1.3` | `< 0.15 ms`, `~1.0 MiB` |
| **`Deakins_BladeRunner_MieHaze`** | `cinematic_light_shaping`, `stage_craft_led_volume` | `haze_raymarch_steps: 48`, `haze_far_cm: 8500`, `base_haze_density_per_m: 0.042`, `base_haze_albedo: [0.96, 0.88, 0.78]`, `mie_g_forward: 0.84`, `mie_back_lobe_weight: 0.16`, `multi_scatter_octaves: 5`, `multi_scatter_contribution: 0.62`, `dust_mote_density: 0.55`, `dust_mote_sparkle_gain: 4.8`, `default_fresnel_beam_deg: 24`, `default_egg_crate_deg: 20`, `outer_wall_kelvin: 2700`, `outer_wall_duv: 0.002`, `enable_led_moire_simulation: false` | Low-Medium, `~2.3 MiB` |
| **`Candlelight_MuslinBounce_Cookie`** | `cinematic_light_shaping`, `stage_craft_led_volume` | `base_haze_density_per_m: 0.014`, `base_haze_albedo: [0.98, 0.92, 0.82]`, `mie_g_forward: 0.78`, `multi_scatter_octaves: 3`, `enable_ground_mist_banks: false`, `dust_mote_density: 0.42`, `dust_mote_sparkle_gain: 4.0`, `default_fresnel_beam_deg: 28`, `default_egg_crate_deg: 20`, `wall_arc_deg: 360`, `outer_wall_kelvin: 2650`, `outer_wall_brightness: 0.28`, `ceiling_kelvin: 2900`, `ceiling_brightness: 0.22` | Low (`0 B` cookie atlas), `< 2.2 MiB` |
| **`HeroPortrait_CornealCaustics`** | `hero_look_dev_optics`, `stage_craft_led_volume` | `iris_concavity_mm: 0.45`, `default_pupil_radius_mm: 1.75`, `limbal_ring_width_mm: 0.7`, `limbal_ring_darkening: 0.72`, `caustic_focus_gain: 1.35`, `caustic_jacobian_clamp: 0.2`, `snell_newton_iterations: 6`, `cornea_roughness: 0.018`, `sclera_sss_wrap: 0.48`, `sclera_sss_tint: [1.0, 0.42, 0.28]`, `sclera_roughness: 0.12`, `importance_samples_per_query: 32`, `outer_wall_kelvin: 5000`, `enable_led_moire_simulation: false` | `< 0.06 ms` eyes, `< 0.4 MiB` (`0 B` LUTs) |

#### Exact Sparse Overlay Excerpts (Verified Against Disk)

**1. `ILM_StageCraft_LedVolume` (`stage_craft_led_volume_config.json` + `hero_look_dev_optics_config.json`):**
```json
{
  "schema_version": 1, "enabled": true,
  "wall_width": 256, "wall_height": 128, "ceiling_dim": 64,
  "inner_frustum_width": 320, "inner_frustum_height": 180, "use_rg11b10f_dome": true,
  "max_gaffer_cards": 256, "importance_samples_per_query": 32,
  "wall_radius_cm": 900.0, "wall_height_cm": 640.0, "wall_arc_deg": 270.0, "ceiling_radius_cm": 820.0,
  "outer_wall_kelvin": 5400.0, "outer_wall_duv": 0.0, "outer_wall_brightness": 1.15,
  "ceiling_kelvin": 5200.0, "ceiling_duv": 0.0, "ceiling_brightness": 1.4,
  "inner_frustum_overscan": 1.15, "inner_frustum_feather_deg": 4.0,
  "inner_frustum_contributes_to_lighting": false,
  "enable_led_moire_simulation": true, "enable_off_axis_shift": true,
  "led_pixel_pitch_mm": 2.84, "led_fill_factor": 0.42, "off_axis_shift_strength": 0.25
}
```

**2. `Deakins_BladeRunner_MieHaze` (`cinematic_light_shaping_config.json` + `stage_craft_led_volume_config.json`):**
```json
{
  "schema_version": 1, "enabled": true,
  "froxel_width": 64, "froxel_height": 36, "froxel_depth": 48,
  "haze_raymarch_steps": 48, "haze_near_cm": 35.0, "haze_far_cm": 8500.0,
  "base_haze_density_per_m": 0.042, "base_haze_albedo": [0.96, 0.88, 0.78],
  "mie_g_forward": 0.84, "mie_g_back": -0.25, "mie_back_lobe_weight": 0.16,
  "multi_scatter_octaves": 5, "multi_scatter_contribution": 0.62,
  "multi_scatter_extinction_scale": 0.42, "multi_scatter_anisotropy_scale": 0.64,
  "enable_ground_mist_banks": true, "enable_dust_motes": true,
  "dust_mote_density": 0.55, "dust_mote_sparkle_gain": 4.8, "dust_mote_cell_size_cm": 28.0,
  "default_fresnel_beam_deg": 24.0, "default_egg_crate_deg": 20.0, "enable_branchaloris_cookie": true
}
```

**3. `Candlelight_MuslinBounce_Cookie` (`cinematic_light_shaping_config.json` + `stage_craft_led_volume_config.json`):**
```json
{
  "schema_version": 1, "enabled": true,
  "base_haze_density_per_m": 0.014, "base_haze_albedo": [0.98, 0.92, 0.82],
  "mie_g_forward": 0.78, "mie_g_back": -0.22, "multi_scatter_octaves": 3,
  "enable_ground_mist_banks": false, "enable_dust_motes": true,
  "dust_mote_density": 0.42, "dust_mote_sparkle_gain": 4.0,
  "default_fresnel_beam_deg": 28.0, "default_egg_crate_deg": 20.0,
  "default_scrim_cut_ev": -1.0, "enable_branchaloris_cookie": true
}
```
```json
{
  "schema_version": 1, "enabled": true, "wall_arc_deg": 360.0,
  "outer_wall_kelvin": 2650.0, "outer_wall_duv": 0.001, "outer_wall_brightness": 0.28,
  "ceiling_kelvin": 2900.0, "ceiling_brightness": 0.22,
  "enable_led_moire_simulation": false, "enable_off_axis_shift": false
}
```

**4. `HeroPortrait_CornealCaustics` (`hero_look_dev_optics_config.json` + `stage_craft_led_volume_config.json`):**
```json
{
  "schema_version": 1, "enabled": true,
  "cornea_ior": 1.376, "cornea_f0": 0.025, "cornea_radius_mm": 7.8, "eyeball_radius_mm": 12.0,
  "iris_radius_mm": 5.9, "anterior_chamber_depth_mm": 3.1, "iris_concavity_mm": 0.45,
  "default_pupil_radius_mm": 1.75, "limbal_ring_width_mm": 0.7, "limbal_ring_darkening": 0.72,
  "caustic_focus_gain": 1.35, "caustic_jacobian_clamp": 0.2, "snell_newton_iterations": 6,
  "cornea_roughness": 0.018, "sclera_sss_wrap": 0.48, "sclera_sss_tint": [1.0, 0.42, 0.28],
  "sclera_roughness": 0.12, "enable_corneal_caustics": true, "enable_view_parallax_refraction": true,
  "enable_limbal_ring": true, "enable_sclera_sss": true, "enable_light_linked_catchlights": true
}
```

#### Verified Upward Capacity Overrides & Zero Hard Caps

All GPU buffers (`cardsBuf_`, `fixturesBuf_`, `mistBanksBuf_`, `lightsBuf_`, query/result buffers) auto-grow cleanly via `std::max(required, cap * 2u)` if live uploads exceed the initial config value, AND all configs accept massive upward JSON overrides directly (verified in Suite 0):
- StageCraft upward override tested: `wall_width: 1024`, `wall_height: 512`, `ceiling_dim: 256`, `inner_frustum: 1920×1080`, `use_rg11b10f_dome: false`, `max_gaffer_cards: 32768`, `max_queries: 262144`, `importance_samples_per_query: 128`.
- LightShaping upward override tested: `max_shaped_fixtures: 65536`, `max_mist_banks: 4096`, `froxel: 160×90×128`, `haze_raymarch_steps: 128`, `multi_scatter_octaves: 10`.
- HeroOptics upward override tested: `max_eye_lights: 4096`, `max_eye_queries: 262144`, `snell_newton_iterations: 8`.

---

## 7. End-to-End Compilable Objective-C++ / Metal 3.1 Integration Recipes

All examples below use strictly generic `engine::*` symbols and compile cleanly with Objective-C++20 and Metal 3.1 (`MTLLanguageVersion3_1`, `MTLMathModeSafe`, `-Werror`).

### 7.1 Recipe A: ILM StageCraft LED Volume with Virtual Gaffer Rig & Tracked Inner Frustum

```objc
#import <Metal/Metal.h>
#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/StageCraftLedVolume.hpp"
#include <vector>

void renderStageCraftVirtualStage( id<MTLDevice> gpu, id<MTLLibrary> stageLib,
								   id<MTLCommandQueue> queue, const std::filesystem::path& engineRoot ) {
	using namespace engine::core;
	using namespace engine::render::lighting::cinema_frontier;

	ConfigRegistry reg( engineRoot );
	reg.addOverrideSearchRoot( engineRoot / "Engine" / "Presets" / "Subsystems" /
							   "CinemaLightingFrontier" / "ILM_StageCraft_LedVolume" );
	const auto cfgRes = StageCraftLedVolumeConfig::loadDefaultConfig( reg );
	if ( !cfgRes ) { return; }

	StageCraftLedVolumeEngine stage{};
	std::string err;
	if ( !stage.initialize( gpu, stageLib, *cfgRes.value(), &err ) ) { return; }

	// Sculpt the virtual soundstage with 4 physical gaffer elements:
	const std::vector<LedGafferCard> gafferRig = {
		makeHdrLightCard( simd_make_float3( 0.80f, 0.25f, 0.54f ), 18.0f, 14.0f, 55.0f, 5600.0f ),
		makeDuvetyneBlackFlag( simd_make_float3( -0.15f, 0.98f, 0.0f ), 48.0f, 45.0f, 0.96f, 0.14f ),
		makeUnbleachedMuslinBounce( simd_make_float3( 0.20f, -0.96f, 0.12f ), 42.0f, 36.0f, 2.1f, 3600.0f ),
		makeSilkDiffusionScrim( simd_make_float3( 0.0f, 0.0f, 1.0f ), 50.0f, 50.0f, kLedSilkHalf ),
	};
	stage.uploadGafferCards( gafferRig );

	StageCraftState st = StageCraftState::fromConfig( *cfgRes.value() );
	st.cameraPosCm = simd_make_float3( -240.0f, 0.0f, 160.0f );
	st.cameraForward = cfNormalize3( simd_make_float3( 1.0f, 0.15f, 0.08f ) );
	st.cameraHorizontalFovDeg = 42.0f;

	StageSurfaceQuery heroQuery{};
	heroQuery.posRough = simd_make_float4( 0.0f, 0.0f, 150.0f, 0.38f );
	heroQuery.normalMetal = simd_make_float4( 0.8f, -0.6f, 0.0f, 0.0f );
	heroQuery.viewDirF0 = simd_make_float4( -1.0f, 0.0f, 0.05f, 0.04f );
	heroQuery.albedoSampleSeed = simd_make_float4( 0.72f, 0.58f, 0.48f, 0.37f );
	heroQuery.channelMaskFlags = simd_make_uint4( kCfChannelAllBits, kCfChannelAllBits, 0u, 0u );

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	const uint32_t evaluated =
		stage.encodeUpdateDomeAndEvaluateBatch( cmd, st, std::span<const StageSurfaceQuery>( &heroQuery, 1u ) );
	[cmd commit];
	[cmd waitUntilCompleted];
	const auto shaded = stage.shadeResults( evaluated );
	(void)shaded;
}
```

### 7.2 Recipe B: Deakins Physical Gaffer Rig + 5-Octave Multi-Scattering Mie Haze & Mist Banks

```objc
#import <Metal/Metal.h>
#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/CinematicLightShaping.hpp"
#include <vector>

void renderDeakinsAtmosphericStage( id<MTLDevice> gpu, id<MTLLibrary> shapingLib,
									id<MTLCommandQueue> queue, const std::filesystem::path& engineRoot ) {
	using namespace engine::core;
	using namespace engine::render::lighting::cinema_frontier;

	ConfigRegistry reg( engineRoot );
	reg.addOverrideSearchRoot( engineRoot / "Engine" / "Presets" / "Subsystems" /
							   "CinemaLightingFrontier" / "Deakins_BladeRunner_MieHaze" );
	const auto cfgRes = CinematicLightShapingConfig::loadDefaultConfig( reg );
	if ( !cfgRes ) { return; }

	CinematicLightShapingEngine shaping{};
	std::string err;
	if ( !shaping.initialize( gpu, shapingLib, *cfgRes.value(), &err ) ) { return; }

	// Practical 2100 K Sodium-Vapor streetlamp + 5600 K HMI key with 20 deg egg-crate, half-double scrim & canopy cookie
	ShapedCinemaFixture sodiumLamp = makeShapedCinemaFixture(
		simd_make_float3( 600.0f, 0.0f, 420.0f ), simd_make_float3( 0.0f, 0.0f, -1.0f ),
		8500.0f, kFixtureSpectrumSodiumVapor2100K, /*influenceRadiusCm=*/4500.0f, /*emitterR=*/18.0f );
	fixtureAttachFresnelLens( sodiumLamp, 28.0f );

	ShapedCinemaFixture hmiKey = makeShapedCinemaFixture(
		simd_make_float3( -180.0f, 240.0f, 260.0f ), simd_make_float3( 0.55f, -0.78f, -0.28f ),
		4200.0f, kFixtureSpectrumHmi5600K, 3000.0f, 45.0f );
	fixtureAttachEggCrateGrid( hmiKey, 20.0f );
	fixtureAttachScrim( hmiKey, kScrimHalfDouble, -1.0f, 0.0f );
	fixtureAttachBranchalorisCookie( hmiKey, kCookieBranchalorisCanopy, 2.8f, 1.2f, 0.90f, 0.25f );

	const std::vector<ShapedCinemaFixture> fixtures = { sodiumLamp, hmiKey };
	const std::vector<GroundMistBank> mistBanks = {
		makeGroundMistBank( simd_make_float3( 450.0f, 0.0f, 0.0f ), /*radius=*/1200.0f, /*baseZ=*/0.0f,
							/*falloffH=*/95.0f, /*peakDen=*/0.14f, simd_make_float3( 0.92f, 0.90f, 0.86f ) ),
	};
	shaping.uploadFixtures( fixtures );
	shaping.uploadMistBanks( mistBanks );

	VolumetricCinemaHazeState hazeState = VolumetricCinemaHazeState::fromConfig( *cfgRes.value() );
	hazeState.timeSec = 1.25f;

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	shaping.encodeUpdateHazeFroxels( cmd, hazeState );
	[cmd commit];
	[cmd waitUntilCompleted];

	// Downstream scene shaders bind shaping.froxelAccumTexture() for logarithmic volumetric fog lookup!
	id<MTLTexture> froxelAccum = shaping.froxelAccumTexture();
	(void)froxelAccum;
}
```

### 7.3 Recipe C: Hero Portrait Exact Snell Corneal Caustics & 64-Bit Light-Linked Catchlights

```objc
#import <Metal/Metal.h>
#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/HeroLookDevOptics.hpp"
#include <vector>

void renderHeroPortraitEye( id<MTLDevice> gpu, id<MTLLibrary> opticsLib,
							id<MTLCommandQueue> queue, const std::filesystem::path& engineRoot ) {
	using namespace engine::core;
	using namespace engine::render::lighting::cinema_frontier;

	ConfigRegistry reg( engineRoot );
	reg.addOverrideSearchRoot( engineRoot / "Engine" / "Presets" / "Subsystems" /
							   "CinemaLightingFrontier" / "HeroPortrait_CornealCaustics" );
	const auto cfgRes = HeroLookDevOpticsConfig::loadDefaultConfig( reg );
	if ( !cfgRes ) { return; }

	HeroLookDevOpticsEngine eyeOptics{};
	std::string err;
	if ( !eyeOptics.initialize( gpu, opticsLib, *cfgRes.value(), &err ) ) { return; }

	// 55 deg oblique key light (drives opposing far-side Snell iris caustic crescent!)
	// + rectangular softbox & beauty ring catchlights linked STRICTLY to kEyeChannelCatchlight (1 << 2)
	const float ang = 55.0f * kHloDegToRad;
	const std::vector<EyeLightGpu> eyeLights = {
		makeEyeKeyLight( simd_make_float3( std::sin( ang ), 0.12f, std::cos( ang ) ),
						 simd_make_float3( 1.0f, 0.96f, 0.90f ), 4.2f, /*alsoCatchlight=*/false ),
		makeEyeCatchlightCard( simd_make_float3( 0.35f, 0.35f, 0.87f ), 13.0f, 9.0f,
							   simd_make_float3( 1.0f, 0.98f, 0.94f ), 22.0f, 2.4f,
							   kEyeChannelCatchlight, /*catchlightOnly=*/true, kEyeLightRectCard ),
		makeEyeRingCatchlight( simd_make_float3( 0.0f, 0.04f, 0.999f ), 17.0f, 0.70f,
							   simd_make_float3( 1.0f, 1.0f, 1.0f ), 14.0f, 1.8f, kEyeChannelCatchlight ),
	};
	eyeOptics.uploadEyeLights( eyeLights );

	const std::vector<HeroEyeQuery> queries = {
		// Far opposing iris crescent (-3.5 mm) — receives bright focused Snell caustic
		makeHeroEyeQuery( -3.5f, 0.0f, simd_make_float3( 0.0f, 0.0f, 1.0f ),
						  simd_make_float3( 0.14f, 0.28f, 0.34f ), simd_make_float3( 0.36f, 0.30f, 0.16f ),
						  kEyeChannelHeroBody | kEyeChannelCatchlight ),
		// Corneal glint hit zone (+1.5, +1.5 mm) — receives >5x catchlight boost
		makeHeroEyeQuery( +1.5f, +1.5f, simd_make_float3( 0.0f, 0.0f, 1.0f ),
						  simd_make_float3( 0.14f, 0.28f, 0.34f ), simd_make_float3( 0.36f, 0.30f, 0.16f ),
						  kEyeChannelHeroBody | kEyeChannelCatchlight ),
	};

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	const uint32_t n = eyeOptics.encodeEvaluateEyeBatch( cmd, queries, /*ambientEnvFloor=*/0.04f );
	[cmd commit];
	[cmd waitUntilCompleted];
	const auto results = eyeOptics.eyeResults( n );
	(void)results;
}
```

### 7.4 Recipe D: Strict Zero-Warning (`-Werror`) Metal 3.1 Runtime Shader Compilation Helper

When loading `.metal` compute libraries from source at runtime (mirroring `CinemaLightingFrontierTest.mm`), inline the dual-compiled `.h` header cleanly and compile with strict `MTLLanguageVersion3_1` + `MTLMathModeSafe` so zero compiler warnings can ship silently:

```objc
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <string>

id<MTLLibrary> compileCinemaFrontierMetalStrict( id<MTLDevice> gpu, const std::string& preprocessedSource,
												 std::string* errorOut ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:preprocessedSource.c_str()]
										   options:opts
											 error:&err];
	if ( lib == nil || err != nil ) {
		if ( errorOut != nullptr ) {
			*errorOut = ( err != nil ) ? err.localizedDescription.UTF8String : "Metal 3.1 compile failed";
		}
		return nil;
	}
	return lib;
}
```

### 7.5 Recipe E: Single-Frame Multi-Engine Submission (StageCraft + Mie Haze + Hero Corneal Optics)

All three opt-in drivers can encode sequentially onto one `MTLCommandBuffer` in under `0.40 ms` total GPU p50 on Apple M5 Max with zero cross-subsystem resource contention:

```objc
#import <Metal/Metal.h>
#include "Engine/Render/Lighting/CinemaFrontier/CinematicLightShaping.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/HeroLookDevOptics.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/StageCraftLedVolume.hpp"

void encodeFullCinemaLightingFrontierFrame(
	id<MTLCommandQueue> queue,
	engine::render::lighting::cinema_frontier::StageCraftLedVolumeEngine& stage,
	const engine::render::lighting::cinema_frontier::StageCraftState& stageState,
	std::span<const engine::render::lighting::cinema_frontier::StageSurfaceQuery> stageQueries,
	engine::render::lighting::cinema_frontier::CinematicLightShapingEngine& shaping,
	const engine::render::lighting::cinema_frontier::VolumetricCinemaHazeState& hazeState,
	std::span<const engine::render::lighting::cinema_frontier::ShapedSurfaceQuery> shapedQueries,
	engine::render::lighting::cinema_frontier::HeroLookDevOpticsEngine& heroEyes,
	std::span<const engine::render::lighting::cinema_frontier::HeroEyeQuery> eyeQueries ) {
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	cmd.label = @"OrraMetal.CinemaLightingFrontier.Frame";

	// 1. Virtual Production LED Stage + 9-level 2D Warp-MIP + Veach MIS Surface Eval (< 0.15 ms)
	(void)stage.encodeUpdateDomeAndEvaluateBatch( cmd, stageState, stageQueries );

	// 2. Fused 3D Volumetric Mie Haze Froxels (64x36x48) + Shaped Cinema Fixtures (< 0.19 ms)
	(void)shaping.encodeUpdateHazeAndEvaluateSurface( cmd, hazeState, shapedQueries );

	// 3. Analytic Snell (IOR=1.376) Hero Corneal Caustics & 64-Bit Linked Catchlights (< 0.06 ms)
	(void)heroEyes.encodeEvaluateEyeBatch( cmd, eyeQueries, /*ambientEnvFloor=*/0.04f );

	[cmd commit];
	// Downstream render pass binds stage.domeRadianceTexture(), shaping.froxelAccumTexture(),
	// and consumes eyeResults / shadeResults on completion without touching reserved bindings!
}
```

---

## 8. Live M5 Max Verification Scorecard, Optical Invariants & Troubleshooting Runbook

### 8.1 Automated GPU Proof Matrix (`OrraMetal/tests/CinemaLightingFrontierTest.mm`)

Every Metal 3.1 kernel is compiled strictly under `MTLLanguageVersion3_1` + `MTLMathModeSafe` + zero-warning (`-Werror`) checks and executed live on Apple Silicon GPU across four verification suites:

| Suite | Sub-Proof | Verified Quantitative Contract |
| :---: | :--- | :--- |
| **Suite 0** | `testConfigsAndPresets` | Loads all 3 base JSONs; proves `UnknownKey`, non-Po2 `wall_width` (`RangeViolation`), and out-of-range Fresnel (`95°`, `RangeViolation`) fail loudly; proves upward overrides (`1024×512` dome, `32768` cards, `65536` fixtures, `10` octaves, `262144` eye queries); validates all **4/4 DP presets** via strict manifest schema + deep-subset JSON audit + live `ConfigRegistry` load. |
| **Suite 1** | `runStageCraftSuite` (1A–1G) | **1A:** 2D Hierarchical Warp-MIP unbiased vs uniform MC AND **`> 4.0×` lower variance** + 360° white-dome energy conservation (`diffuse ∈ (0.50, 1.05)`). **1B:** Duvetyne black flag cuts targeted cheek **`> 60%`**. **1C:** Unbleached muslin lifts shadow cheek **`> 1.8×`** with warm `R > 1.45 * B`. **1D:** Silk scrim monotonic `None > 1/4 > 1/2 > Full Grid`. **1E:** Inner Frustum tracks `+38°` camera pan cleanly while outer wall hero lighting shifts **`< 1e-4`** + off-axis shift increases at `70°` grazing angle. **1F:** Dynamic GPU card buffer auto-grows past `max_gaffer_cards`. **1G:** Live M5 Max GPU p50 **`< 150 µs`** (`< 0.15 ms`). |
| **Suite 2** | `runCinematicShapingSuite` (2A–2G) | **2A:** `20°` Egg-Crate cuts `45°` spill **`> 80%`** while keeping **`> 95%`** on-axis peak; monotonic `60° > 40° > 20°`. **2B:** Half-Double Scrim (`-1.0 EV`) cuts upper half to **`48%–52%`** while preserving lower half at **`98%–102%`**. **2C:** `65°` Fresnel flood `> 5×` wider at `22°` than `12°` spot + all 5 spectral SPDs luminance-normalized to `1.000 ± 0.001`. **2D:** Animated Branchaloris cookie **`> 3×`** spatial contrast + smooth continuous wind sway. **2E:** Mie forward/90°-side lamp halo **`> 6.0×`**, 4-octave multi-scatter **`> 1.35×`** lift vs single-scatter, ground mist `> 10×` floor concentration, sparkling airborne dust motes. **2F:** Dynamic fixture buffer auto-grow. **2G:** `64×36×48` 3D froxel + 1024 shaped surface benchmark. |
| **Suite 3** | `runHeroOpticsSuite` (3A–3E) | **3A:** Oblique `55°` key light Snell corneal caustic focuses far opposing iris hemisphere **`far/near > 1.4×`** vs Flat Lambertian negative control **`< 0.7×`**. **3B:** Optical black pupil (`< 2%` of mid-iris), limbal ring darkening (`< 65%` mid-iris), warm vascular sclera SSS wrapping past shadow terminator (`R > 1.8 * B`). **3C:** 64-bit light-linked catchlight boosts cornea **`> 5.0×`** while unlinked skin & environment stay **EXACT `0.0`** + annular ring catchlight proof. **3D:** Dynamic eye light buffer auto-grow. **3E:** 2048 eye pixels × 6 lights M5 Max benchmark. |
| **Scorecard** | `main()` Final Gate | Combined 3-engine GPU p50 **`< 0.40 ms`** and combined VRAM **`>= 15×` lower** than UE 5.9 `264 MiB` 1440p baseline (actual `2.54 MiB` = **`103.9×`** vs 1440p / **`151.1×`** vs 4K!). |

### 8.2 Public Engine Drivers & Ergonomic Builder Quick-Reference Matrix

| Driver / Builder Symbol | Header | Role & Key Parameters | GPU Auto-Grow / Zero Cap? |
| :--- | :--- | :--- | :---: |
| `StageCraftLedVolumeEngine` | `StageCraftLedVolume.hpp` | `initialize`, `uploadGafferCards`, `encodeUpdateDomeAndWarpMip`, `encodeUpdateDomeAndEvaluateBatch`, `encodeEvaluateSurfaceBatch`, `encodeEvaluateCameraRays`, `vramBytes`, `domeRadianceTexture`, `warpMipTexture` | **Yes** (`cardsBuf_`, query/result buffers) |
| `makeHdrLightCard` | `StageCraftLedVolume.hpp` | `(unitDir, halfWidthDeg, halfHeightDeg, brightnessNits, kelvin, duv, feather01, elliptical, visibleToCamera)` | Value struct (`128 B`) |
| `makeDuvetyneBlackFlag` | `StageCraftLedVolume.hpp` | `(unitDir, halfWidthDeg, halfHeightDeg, opacity=0.96, feather01=0.15)` | Value struct (`128 B`) |
| `makeUnbleachedMuslinBounce` | `StageCraftLedVolume.hpp` | `(unitDir, halfWidthDeg, halfHeightDeg, bounceBrightness, kelvin=3800, feather01=0.40)` | Value struct (`128 B`) |
| `makeSilkDiffusionScrim` | `StageCraftLedVolume.hpp` | `(unitDir, halfWidthDeg, halfHeightDeg, LedSilkDensity, feather01=0.25)` | Value struct (`128 B`) |
| `CinematicLightShapingEngine` | `CinematicLightShaping.hpp` | `initialize`, `uploadFixtures`, `uploadMistBanks`, `encodeUpdateHazeFroxels`, `encodeUpdateHazeAndEvaluateSurface`, `encodeEvaluateSurfaceBatch`, `encodeEvaluateHazeRays`, `froxelAccumTexture` | **Yes** (`fixturesBuf_`, `mistBanksBuf_`, query/result buffers) |
| `makeShapedCinemaFixture` | `CinematicLightShaping.hpp` | `(posCm, forwardDir, peakCandela, CinemaFixtureSpectrum, influenceRadiusCm, emitterRadiusCm, channelMask)` | Value struct (`128 B`) |
| `fixtureAttachFresnelLens` / `EggCrateGrid` / `Scrim` / `BranchalorisCookie` | `CinematicLightShaping.hpp` | Composable in-place optical modifier mutators setting flags & calibrated parameters on `ShapedCinemaFixture` | Zero heap alloc |
| `makeGroundMistBank` | `CinematicLightShaping.hpp` | `(centerCm, radiusCm, baseZCm, heightFalloffCm, peakDensityPerM, albedo, noiseScalePerM, noiseAmp, windDriftCmSec)` | Value struct (`64 B`) |
| `HeroLookDevOpticsEngine` | `HeroLookDevOptics.hpp` | `initialize`, `uploadEyeLights`, `encodeEvaluateEyeBatch`, `eyeResults`, `vramBytes`, `lightCapacity`, `queryCapacity` | **Yes** (`lightsBuf_`, query/result buffers) |
| `makeEyeKeyLight` / `makeEyeCatchlightCard` / `makeEyeRingCatchlight` | `HeroLookDevOptics.hpp` | Ergonomic studio eye-light & 64-bit light-linked catchlight builders (`kEyeChannelCatchlight = 1ULL << 2`) | Value struct (`96 B`) |
| `makeHeroEyeQuery` | `HeroLookDevOptics.hpp` | `(localXMm, localYMm, viewDirEyeLocal, irisOuterRgb, irisInnerRgb, receiverChannelMask, queryFlags, pupilRadiusMm)` | Value struct (`112 B`) |

### 8.3 Physical & GPU Engineering Invariants

1. **Power-of-Two Warp-MIP Requirement:** `wall_width`, `wall_height`, and `ceiling_dim` MUST be powers of two (`>= 16` for wall, `>= 8` for ceiling) so fused `16 × 16` threadgroup Warp-MIP reduction aligns cleanly down to exact `1 × 1`.
2. **Luminance-Normalized Spectral Presets:** Both `cfKelvinDuvToLinearRgb` and `cinemaSpectrumToLinearRgb` normalize Rec.709 luminance to `1.000`, guaranteeing artists can change color temperature (`2100 K ↔ 5800 K`) or green/magenta `$D_{uv}$` without altering lighting ratios or auto-exposure metering.
3. **Strict 64-Bit Light-Linking Hygiene:** Never set `kEyeChannelAll` on an art-directable eye catchlight card unless you deliberately want it to reflect across facial skin; reserve `kEyeChannelCatchlight = 1ULL << 2` exclusively for ocular surfaces.
4. **Shader Include Preprocessing for Runtime Source Compilation:** When compiling `.metal` files from source strings at runtime (`MTLDevice::newLibraryWithSource`), inline the companion `.h` header cleanly (stripping duplicate `#pragma once`), matching `preprocessMetalWithHeader` in `CinemaLightingFrontierTest.mm`.

#### Strict Negative Schema Controls Verified in Suite 0

| Invalid Config Payload | Target Config Type | Guaranteed `ConfigErrorCode` |
| :--- | :--- | :--- |
| Extra `"bogus_typo_key": 123` member | `HeroLookDevOpticsConfig` | `ConfigErrorCode::UnknownKey` |
| Non-power-of-two `"wall_width": 300` | `StageCraftLedVolumeConfig` | `ConfigErrorCode::RangeViolation` |
| Out-of-bounds `"default_fresnel_beam_deg": 95.0` (max `65.0`) | `CinematicLightShapingConfig` | `ConfigErrorCode::RangeViolation` |
| Wrong JSON value type or array length in any DP preset overlay | All 4 presets (`verifySubsetValue`) | Strict test failure before merge |

### 8.4 Failure Modes & Troubleshooting Runbook

| # | Symptom / Failure Mode | Root Cause | Concrete Fix |
| :---: | :--- | :--- | :--- |
| **1** | `StageCraftLedVolumeConfig` fails at load with `RangeViolation` on `wall_width` | Configured non-power-of-two dome dimension (e.g., `300`) | Set `wall_width` and `wall_height` to powers of two (`256×128`, `512×256`, `1024×512`). |
| **2** | Panning virtual camera changes hero actor skin tint unexpectedly | `inner_frustum_contributes_to_lighting` was set to `true` | Set `inner_frustum_contributes_to_lighting: false` to decouple camera inner frustum from ambient outer-wall lighting. |
| **3** | Fireflies / noisy shadows under a small bright HDR gaffer card | `importance_samples_per_query` too low or `kStageEvalUniformControl` flag accidentally enabled | Clear `kStageEvalUniformControl` and set `importance_samples_per_query` to `16–32` (`Veach MIS` active). |
| **4** | Visible grid strobing or cyan shift on wide shots of the LED wall | Authentic SMD LED simulation active (`enable_led_moire_simulation` / `enable_off_axis_shift`) when clean CG backdrop was intended | Set `enable_led_moire_simulation: false` and `enable_off_axis_shift: false` (as in *Candlelight* and *HeroPortrait* presets). |
| **5** | Egg-crate softbox still spills onto side walls at `45°` | `default_egg_crate_deg` left at `60°` or `fixtureAttachEggCrateGrid` not called | Attach a tighter `20°` egg-crate louver (`> 80%` spill cut at `45°`, `> 95%` on-axis peak preserved). |
| **6** | Half-Double Scrim cuts the lower half of the frame instead of the upper half | Fixture bitangent inverted or `axisAngleDeg` rotated by `180°` | Verify `axisAngleDeg = 0.0` cuts `+B` (upper half when forward is horizontal) or set `axisAngleDeg = 180.0` to flip. |
| **7** | Volumetric haze looks dark, flat, and muddy deep down a corridor | `kHazeFlagSingleScatterOnly` set or `multi_scatter_octaves == 1` | Clear `kHazeFlagSingleScatterOnly` and configure `multi_scatter_octaves: 4..5`, `multi_scatter_contribution: 0.55..0.62`. |
| **8** | Ground mist banks do not appear near the floor | `enable_ground_mist_banks: false`, `mistBanks` not uploaded, or `baseZCm` set below world floor offset | Enable `enable_ground_mist_banks: true`, call `uploadMistBanks(...)`, and match `baseZCm` to local terrain elevation. |
| **9** | Hero iris under oblique side light looks flat/dark on the opposing crescent | `enable_corneal_caustics: false` or `kEyeOpticsFlatLambertianControl` flag left enabled | Enable `enable_corneal_caustics: true`, verify `cornea_ior: 1.376`, `snell_newton_iterations >= 5`, and clear flat negative-control flags. |
| **10** | Bright white caustic spike or flicker at grazing light incidence | `caustic_jacobian_clamp` lowered too close to `0.02` | Keep `caustic_jacobian_clamp` in `[0.18, 0.25]` so singular fold caustics stay smoothly bounded. |
| **11** | Art-directable eye catchlight adds an unwanted bright specular patch to character cheeks | Catchlight created with `kEyeChannelAll` or skin query accidentally sets `kEyeChannelCatchlight` bit | Assign `kEyeChannelCatchlight` (`1ULL << 2`) strictly to eye catchlights (`catchlightOnly = true`) and omit that bit from non-eye `channelMaskFlags`. |
| **12** | Metal 3.1 shader compilation fails under `-Werror` | Unused variables or missing shared `.h` header inline when compiling from source | Inline the exact companion `.h` header (`StageCraftLedVolume.h` / `CinematicLightShaping.h` / `HeroLookDevOptics.h`) with `#pragma once` stripped and compile with `MTLLanguageVersion3_1`. |
