# OrraMetal LightStudio, Analytic LTC Area/IES/Gobo Lights, Physical Sky Atmosphere & Soft Cached Shadows Reference Manual

> **Scope:** Complete studio-encyclopedic engineering reference for OrraMetal's four unified cinematic direct-lighting, physical-sky, and shadow subsystems:
> - **Analytic LTC Area Lights, Real IESNA LM-63 Photometrics & Projected Gobos:** `Engine/Render/Lighting/AreaIesGoboLights.{h,hpp,metal}` + `Engine/Config/Render/Lighting/area_ies_gobo_lights_config.json`
> - **Hillaire 2020 Multi-Scattering Physical Sky, Celestial Ephemeris & Live GGX/SH IBL:** `Engine/Render/Lighting/PhysicalSkyAtmosphere.{h,hpp,metal}` + `Engine/Config/Render/Lighting/physical_sky_atmosphere_config.json`
> - **Contact-Hardening PCSS, Cached Static VSM, Beer-Lambert Colored Glass & 4-Harmonic Fejér FOM:** `Engine/Render/Lighting/SoftCachedShadows.{h,hpp,metal}` + `Engine/Config/Render/Lighting/soft_cached_shadows_config.json`
> - **Unified `LightStudio` Gaffer Palette, 64-Bit Light Linking, 7 Spectral Illuminant SPDs, `SpectralIlluminantPort`, 9 Presets & 4 Multi-Backend Bridges:** `Engine/Render/Lighting/LightStudio.hpp` + `Engine/Config/Render/Lighting/light_studio_config.json`
> - Verified against live Apple M5 Max Metal GPU proofs (`-fmetal-math-mode=safe`, `-Werror`) in `OrraMetal/tests/LightStudioTest.mm`, `OrraMetal/tests/VisualsLiquidOpticsLightingTest.mm`, and `OrraMetal/tests/FrontierLightingTest.mm`.
>
> **Coordinate & Unit Conventions:** Right-handed **Z-up** (`+Z` zenith, `+X` forward/North, `+Y` lateral/West; East is `-Y`), **centimetres** (`100 cm = 1 m`) for studio light positions, extents, and volumetric marching, **kilometres** internally for planetary atmosphere raymarching (`R_planet = 6,360 km`, `R_top = 6,460 km`), and **linear scene-referred photometric SI units** (`lm`, `cd`, `lx`, `cd/m²` nits, `EV100`).
> **Measured Apple M5 Max Performance & VRAM:** Complete `LightStudio` suite executes in **`0.187 ms` combined GPU p50** (with `PhysicalSky` full 4-LUT + Live GGX/L2 SH IBL in **`111.7 µs`** / **`0.79 MiB`**, `SoftCachedShadows` PCSS + VSM + Beer-Lambert + Fejér FOM in **`18.3 µs`** / **`5.52 MiB`** with **`staticRedraws = 0`** on dynamic-only motion, `AreaIesGoboLights` in **`1.72 MiB`** with **`32 KiB`** shared LTC LUT, and `1,024 × 64 B` `StudioLightRecord` table in **`64 KiB`**) — **`8.10 MiB` total VRAM** (**`37.6×`** smaller than UE 5.9 1440p `304 MiB` and **`55.3×`** smaller than UE 5.9 4K `448 MiB`).
> **Companion Manuals:** [Frontier Lighting & Global Illumination](FrontierLightingAndGi.md) · [Core RenderGraph, Visibility, TAA & Post](RenderGraphVisibilityAndTaa.md) · [Default Hybrid Reflections & AAA Visuals](DefaultHybridReflectionsAndVisuals.md) · [Wide-Gamut Spectral Color & HDR Mastering](../Color/SpectralColorAndHdrMastering.md) · [Cinema Camera & Optics](../Camera/CinemaCameraOpticsAndFilm.md)

---

## Table of Contents

1. [Unified LightStudio Architecture, Decision Tree & Frame Dataflow](#1-unified-lightstudio-architecture-decision-tree--frame-dataflow)
2. [Analytic LTC Area Lights, IESNA LM-63 & Projected Gobos (`AreaIesGoboLights`)](#2-analytic-ltc-area-lights-iesna-lm-63--projected-gobos-areaiesgobolights)
3. [Hillaire 2020 Physical Sky Atmosphere, Ephemeris & Live IBL (`PhysicalSkyAtmosphere`)](#3-hillaire-2020-physical-sky-atmosphere-ephemeris--live-ibl-physicalskyatmosphere)
4. [PCSS Contact-Hardening, Cached Static VSM, Colored Glass & Fejér FOM (`SoftCachedShadows`)](#4-pcss-contact-hardening-cached-static-vsm-colored-glass--fejr-fom-softcachedshadows)
5. [Unified `LightStudio` Palette, 64-Bit Light Linking, Gaffer Tools, 9 Presets & 4 Bridges](#5-unified-lightstudio-palette-64-bit-light-linking-gaffer-tools-9-presets--4-bridges)
6. [Dynamic GPU Buffer Auto-Growth, Zero Hard Caps & Strict Config Schema](#6-dynamic-gpu-buffer-auto-growth-zero-hard-caps--strict-config-schema)
7. [Apple M5 Max Roofline, Exact VRAM Budget & Scorecard vs. UE 5.9](#7-apple-m5-max-roofline-exact-vram-budget--scorecard-vs-ue-59)
8. [Complete C++ & Metal API, Shader Kernel & Binding Reference Matrix](#8-complete-c--metal-api-shader-kernel--binding-reference-matrix)
9. [Live Header-vs-Config, Shader Parity Audit & Apple M5 Max Verification Scorecard](#9-live-header-vs-config-shader-parity-audit--apple-m5-max-verification-scorecard)
10. [Production Gaffer Cookbooks, End-to-End Integration Recipe & Troubleshooting Playbook](#10-production-gaffer-cookbooks-end-to-end-integration-recipe--troubleshooting-playbook)
11. [Deep Metal Shader Micro-Architecture, Mathematical Derivations & Downstream Consumption](#11-deep-metal-shader-micro-architecture-mathematical-derivations--downstream-consumption)
12. [Production Scaling Presets & Cinematographic Gaffer Recipes](#12-production-scaling-presets--cinematographic-gaffer-recipes)
13. [Exhaustive Field Dictionaries: `LightBuilder`, `StudioLightDesc`, `SkyAtmosphereState` & `IESNA:LM-63` Grammar](#13-exhaustive-field-dictionaries-lightbuilder-studiolightdesc-skyatmospherestate--iesnalm-63-grammar)
14. [Collaborator Metal Binding Safety & Drop-In G-Buffer Shading Snippets (LTC + VSM/PCSS/FOM)](#14-collaborator-metal-binding-safety--drop-in-g-buffer-shading-snippets-ltc--vsmpcssfom)

---

## 1. Unified LightStudio Architecture, Decision Tree & Frame Dataflow

### 1.1 Architectural Motivation: Cinematographic Direct Control at 1/40th the VRAM

Traditional game lighting stacks fracture across incompatible authoring workflows: point/spot lights use arbitrary unitless multipliers, area lights approximate specular lobes with broken Representative-Point hacks that explode at grazing angles, sky domes bake static HDRIs that fail to respond to time-of-day or ozone twilight, virtual shadow maps reserve `256–512 MiB` physical pools and churn static pages, and lighting artists lack real film-set gaffer tools (4-flap barn doors, black-velvet negative-fill flags, invisible warm bounce cards, interior sky portals, and 64-bit per-channel light linking).

OrraMetal unifies the entire direct-lighting, physical-sky, and shadow pipeline into **four orthogonal, zero-steady-state-allocation subsystems** anchored by one compact `64 B` `StudioLightRecord` and one fluent C++ gaffer API (`LightStudio` + `LightBuilder`):

| Subsystem | Header / Shader / Config | Physical Responsibility | Key Mathematical / Systems Guarantee | Exact Default VRAM |
| --- | --- | --- | --- | ---: |
| **`AreaIesGoboLights`** | `AreaIesGoboLights.{h,hpp,metal}` · `area_ies_gobo_lights_config.json` | Noise-free Heitz 2016 LTC area lights (`Rect` + 4-flap barn doors, `Disk`, `Tube`, `Polygon <= 8v`), real `IESNA:LM-63` photometrics, projected Gobos & volumetric god-rays, SI units, Kelvin+Duv, 5 flicker waveforms | `32 KiB` shared LTC LUT (`2 × 64×32 RGBA16F`), un-divided `(ggxScale, ggxBias, zHemi)` eliminates bilinear Jensen overshoot (`0.95..1.005` white furnace), exact Baum/Lambert edge integral, zero hard caps via auto-growing Metal buffers | **`1.72 MiB`** (`1,760 KiB`) |
| **`PhysicalSkyAtmosphere`** | `PhysicalSkyAtmosphere.{h,hpp,metal}` · `physical_sky_atmosphere_config.json` | Hillaire 2020 4-LUT multi-scattering atmosphere, astronomical solar ephemeris, Ozone Chappuis blue hour, lunar opposition surge (`~400,000:1` ratio), starfield/Milky Way/airglow, 557.7/630 nm Aurora, eclipse, dual-sun, live GGX IBL cubemap + 9-coeff L2 SH | Auto-ranging FP16 `lutRadianceScale` (`64.0 / 2.0 / 0.01 / 0.001`) preserves `10+` photometric decades without FP16 `Inf`/underflow; single-pass cumulative Z prefix-scan aerial froxel LUT (`8×` fewer steps); SIMD-group `simd_sum` multi-scatter & SH reductions | **`0.79 MiB`** (`810.1 KiB`) |
| **`SoftCachedShadows`** | `SoftCachedShadows.{h,hpp,metal}` · `soft_cached_shadows_config.json` | Contact-hardening PCSS (rotated Vogel-disk blocker search + proportional penumbra + variable-radius PCF), compact cached static/dynamic VSM page pool, Beer-Lambert colored transmissive shadows, 4-harmonic Fejér-monotonic hair/smoke FOM | `8 B` `VsmPageTableEntry` (`32×32 = 8 KiB`); `staticPagesRendered == 0` on dynamic-only motion; non-negative Fejér kernel `K_4(t) >= 0` guarantees strictly monotonic hair transmittance with zero Gibbs ringing | **`5.52 MiB`** (`5,656 KiB`) |
| **`LightStudio`** | `LightStudio.hpp` · `light_studio_config.json` | Authoring palette covering all 12 cinema/game light types, 64-bit Light Linking, Gaffer tools (`SkyPortal`, `BounceCard`, `NegativeFillFlag`), 9 one-click presets, and 4 zero-loss backend bridges | Exact `64 B` cache-line `StudioLightRecord` (`1,024 × 64 B = 64 KiB`); exports simultaneously to `AreaIesGoboLights`, `RestirGi`, `RadianceCascades`, and `ClusteredPBR` | **`0.06 MiB`** (`64.0 KiB`) |
| **Combined Suite** | All 4 headers + 3 Metal files + 4 strict JSON configs | Complete physical direct lighting, sky, IBL & shadows | **`0.187 ms`** GPU p50 on Apple M5 Max; **`8.10 MiB`** total VRAM (**`37.6×`** < UE 5.9 1440p, **`55.3×`** < UE 5.9 4K) | **`8.10 MiB`** (`8,290.1 KiB`) |

### 1.2 Decision Tree: Choosing Light Types, Gaffer Tools & Shadow Modes (`flowchart TD`)

```mermaid
flowchart TD
    Start["Scene Lighting Requirement"] --> Q1{"Outdoor Planetary Sky, Sun/Moon, Weather, OR Aerial Perspective?"}
    Q1 -->|"Yes"| Sky["Use PhysicalSkyAtmosphere (Hillaire 4-LUTs + Live GGX/L2 SH IBL, 0.79 MiB)"]
    Q1 -->|"No (Interior / Stage)"| Q2{"Select Direct Emitter / Gaffer Tool Role"}
    Sky --> Q2

    Q2 -->|"Window / Softbox / Clerestory"| Rect["addRectLight (LTC Rect + Optional 4-Flap Barn Doors + Textured Emitter)"]
    Q2 -->|"Lantern Lens / Ceiling Oculi"| Disk["addDiskLight (Area-Preserving 12-gon LTC Disk, rEff = 1.0233267 * R)"]
    Q2 -->|"Neon Sign / Gas Bar / Glowing Blade"| Tube["addTubeLight (8-Vertex Silhouette Capsule Stadium LTC)"]
    Q2 -->|"Archway / Stained Window / Skylight"| Poly["addPolygonLight (Arbitrary Convex Polygon <= 8 Vertices)"]
    Q2 -->|"Real Fixture Photometry / Window Pattern"| Ies["addIesGoboFixture (64x64 R16F IES LM-63 + 128x128 RGBA8 Gobo + Vol God-Rays)"]
    Q2 -->|"Exterior Sky Channeled Through Opening"| Portal["addSkyPortal (Rect LTC Multiplying Live Sky Radiance * portalGain)"]
    Q2 -->|"Lift Shadows Without Visible Light Source"| Bounce["addBounceCard (Invisible-to-Camera Rect LTC Reflecting Key * reflectanceRgb)"]
    Q2 -->|"Carve Chiaroscuro / Deepen Shadow Contrast"| NegFill["addNegativeFillFlag (Negative colorScale.w Absorbs Ambient via Solid Angle)"]
    Q2 -->|"Eye Catchlight / Hero-Only Rim Isolation"| Link["Set .linkChannel(kHeroEyeChannel) or .linkChannel(kLightChannelHeroRim)"]

    Rect --> Q3{"Shadow & Transmittance Requirement"}
    Disk --> Q3
    Tube --> Q3
    Poly --> Q3
    Ies --> Q3

    Q3 -->|"Contact-Hardening Soft Opaque Shadows"| VsmPcss["SoftCachedShadows: VsmPageCache + pcssShadowKernel (qFlags bit 0)"]
    Q3 -->|"Stained Glass / Tinted Foliage Projection"| Trans["SoftCachedShadows: shadowBuildTransmissiveMapKernel + Beer-Lambert (qFlags bit 1)"]
    Q3 -->|"Hair Strands, Smoke Plumes, Thin Silk/Veils"| Fom["SoftCachedShadows: shadowBuildFomKernel 4-Harmonic Fejer FOM (qFlags bit 2)"]
    Q3 -->|"Static World + Moving Actors (Budget Critical)"| StaticCache["Enable enable_static_page_cache = true (0 Static Redraws on Dynamic Motion)"]

    VsmPcss --> Q4{"Target Downstream Lighting Backend"}
    Trans --> Q4
    Fom --> Q4
    StaticCache --> Q4
    Portal --> Q4
    Bounce --> Q4
    NegFill --> Q4
    Link --> Q4

    Q4 -->|"Hero Direct Area/IES/Gobo/Gaffer"| ExpArea["LightStudio::exportToAreaLights -> AreaIesGoboLightsEngine"]
    Q4 -->|"100K Dynamic Lights / Reservoir GI"| ExpRestir["LightStudio::exportToRestirLights -> RestirGiEngine"]
    Q4 -->|"Near-Field Multi-Bounce / Destructible Walls"| ExpRc["LightStudio::exportToRadiancePrimitives -> RadianceCascadesEngine"]
    Q4 -->|"Froxel Forward/Deferred Local Lights"| ExpCluster["LightStudio::exportToClusterLights -> ClusteredPBR"]
```

### 1.3 Complete Frame Execution Pipeline & Multi-Backend Bridge Flow (`flowchart LR`)

```mermaid
flowchart LR
    subgraph Author["CPU Authoring (LightStudio, < 1 us)"]
        LS["LightStudio + LightBuilder (9 Presets, 12 Types, 64B Records)"]
        SkySt["SkyAtmosphereState (Ephemeris, Weather, Moon, Aurora, Eclipse)"]
        VsmMgr["VsmPageCache (beginFrame -> requestUvRegion -> markDynamicUvBounds)"]
    end

    subgraph Bridges["Zero-Loss Multi-Backend Bridges"]
        B1["exportToAreaLights -> AreaLightGpu (128B) + polyVerts"]
        B2["exportToRestirLights -> RestirLight (32B)"]
        B3["exportToRadiancePrimitives -> RcPrimitive (64B)"]
        B4["exportToClusterLights -> ClusterLight (64B)"]
    end

    subgraph GpuSky["GPU Pass Group A — PhysicalSkyAtmosphere (111.7 us Full / < 100 us TOD)"]
        KTrans["1. skyTransmittanceLutKernel (256x64 RGBA16F, On Profile Change)"]
        KMs["2. skyMultiScatteringLutKernel (32x32 TG x 32 SIMD, On Profile Change)"]
        KView["3. skyViewLutKernel (192x108 RGBA16F, Scaled by lutRadianceScale)"]
        KAer["4. skyAerialPerspectiveLutKernel (32x32 Prefix-Scan -> 32^3 RGBA16F)"]
        KIbl["5. skyPrefilterIblKernel (64x64x6, 6 Mips GGX)"]
        KSh["6. skyComputeShKernel (32 SIMD x 8 Fib = 256 -> SkyIblShData 160B)"]
        KTrans --> KMs --> KView --> KIbl
        KMs --> KAer
        KView --> KSh
    end

    subgraph GpuShadow["GPU Pass Group B — SoftCachedShadows (18.3 us Eval)"]
        KStatic["1. shadowRenderVsmPagesKernel Static (0 Dispatches if Cached)"]
        KDyn["2. shadowRenderVsmPagesKernel Dynamic (Copies Static + Composites Dyn)"]
        KGlass["3. shadowBuildTransmissiveMapKernel (256x256 RGBA16F Beer-Lambert)"]
        KFom["4. shadowBuildFomKernel (2 x 256x256 RGBA16F 4H Fejer Cosine)"]
        KPcss["5. pcssShadowKernel (Vogel Blocker + Penumbra + PCF + Trans + FOM)"]
        KStatic --> KDyn --> KPcss
        KGlass --> KPcss
        KFom --> KPcss
    end

    subgraph GpuArea["GPU Pass Group C — AreaIesGoboLights"]
        KArea["1. evalAreaIesGoboLightsKernel (32 KiB LTC + IES + Gobo + NegFill)"]
        KVol["2. evalVolumetricGoboRaysKernel (Henyey-Greenstein + Gobo + IES March)"]
    end

    LS --> B1 --> KArea
    LS --> B1 --> KVol
    LS --> B2
    LS --> B3
    LS --> B4
    SkySt --> KTrans
    KSh -->|"Live Sky Radiance for SkyPortals"| B1
    VsmMgr --> KStatic
    VsmMgr --> KDyn
```

### 1.4 Class & Data Ownership Overview (`classDiagram`)

```mermaid
classDiagram
    class LightStudio {
        -LightStudioConfig cfg_
        -SkyAtmosphereState sky_
        -LightingPreset activePreset_
        -float exposureEv100_
        -float ambientNits_
        -vector~StudioLightDesc~ lights_
        +applyPreset(LightingPreset) void
        +addRectLight(string) LightBuilder
        +addDiskLight(string) LightBuilder
        +addTubeLight(string) LightBuilder
        +addPolygonLight(string) LightBuilder
        +addIesGoboFixture(string) LightBuilder
        +addSkyPortal(string) LightBuilder
        +addBounceCard(string) LightBuilder
        +addNegativeFillFlag(string) LightBuilder
        +buildStudioRecords(vector~StudioLightRecord~, vector~StudioLightSpectralMeta~) void
        +publishToSpectralIlluminantPort(SpectralIlluminantPort&, simd_float3) uint32_t
        +publishToPhysicalFieldBus(PhysicalFieldBus&, simd_float3) uint32_t
        +stainResponse(StudioIlluminantPreset, IlluminantStainMaterialKind, float, float, float) IlluminantStainResponse
        +speciesResponse(StudioIlluminantPreset, LiquidSpeciesGpu, float, float, float, float) IlluminantStainResponse
        +exportToAreaLights(vector~AreaLightGpu~, vector~simd_float4~, simd_float3) void
        +exportToRestirLights(vector~RestirLight~) void
        +exportToRadiancePrimitives(vector~RcPrimitive~) void
        +exportToClusterLights(vector~ClusterLight~) void
    }

    class LightBuilder {
        -LightStudio& studio_
        -StudioLightDesc desc_
        +at(simd_float3) LightBuilder&
        +aimAt(simd_float3) LightBuilder&
        +size(float, float) LightBuilder&
        +barnDoors(float, float, float, float) LightBuilder&
        +lumens(float) LightBuilder&
        +candela(float) LightBuilder&
        +lux(float, float) LightBuilder&
        +nits(float) LightBuilder&
        +ev100(float) LightBuilder&
        +kelvin(float, float) LightBuilder&
        +illuminant(StudioIlluminantPreset) LightBuilder&
        +ies(uint16_t) LightBuilder&
        +gobo(uint16_t, float, bool) LightBuilder&
        +linkChannel(uint64_t) LightBuilder&
        +commit() StudioLightHandle
    }

    class AreaIesGoboLightsEngine {
        -id~MTLTexture~ ltcMatTex_
        -id~MTLTexture~ ltcAmpTex_
        -id~MTLTexture~ iesArrayTex_
        -id~MTLTexture~ goboArrayTex_
        -id~MTLTexture~ emitterArrayTex_
        -id~MTLBuffer~ lightsBuf_
        -id~MTLBuffer~ polyVertsBuf_
        +initialize(id~MTLDevice~, id~MTLLibrary~, AreaIesGoboLightsConfig) bool
        +uploadIesProfile(uint32_t, IesProfile) bool
        +uploadGoboRgba8(uint32_t, span) bool
        +uploadEmitterTextureRgba8(uint32_t, span) bool
        +uploadLights(span~AreaLightGpu~, span~simd_float4~) uint32_t
        +encodeEvaluateBatch(id~MTLCommandBuffer~, span~AreaSurfaceQuery~, float) uint32_t
        +encodeVolumetricGoboRays(id~MTLCommandBuffer~, span~VolumetricGoboQuery~, float) uint32_t
    }

    class PhysicalSkyAtmosphereEngine {
        -id~MTLTexture~ transLutTex_
        -id~MTLTexture~ multiScatterLutTex_
        -id~MTLTexture~ skyViewLutTex_
        -id~MTLTexture~ aerialLutTex_
        -id~MTLTexture~ iblCubeTex_
        -id~MTLBuffer~ shBuf_
        +initialize(id~MTLDevice~, id~MTLLibrary~, PhysicalSkyAtmosphereConfig, uint32_t) bool
        +encodeUpdate(id~MTLCommandBuffer~, SkyAtmosphereState, bool, bool) void
        +encodeSampleQueries(id~MTLCommandBuffer~, span~SkySampleQuery~) uint32_t
        +iblShData() SkyIblShData
    }

    class SoftCachedShadowsEngine {
        -VsmPageCache pageCache_
        -id~MTLTexture~ vsmPhysicalPoolTex_
        -id~MTLTexture~ transmissiveTex_
        -id~MTLTexture~ fomTex0_
        -id~MTLTexture~ fomTex1_
        +initialize(id~MTLDevice~, id~MTLLibrary~, SoftCachedShadowsConfig) bool
        +uploadCasters(span~ShadowCasterGpu~) uint32_t
        +encodeUpdateShadowMaps(id~MTLCommandBuffer~, bool, bool) VsmFrameStats
        +encodeEvaluateShadows(id~MTLCommandBuffer~, span~ShadowReceiverQuery~, bool, float) uint32_t
    }

    class VsmPageCache {
        -vector~VsmPageTableEntry~ table_
        -vector~VsmDirtyPageJob~ staticJobs_
        -vector~VsmDirtyPageJob~ dynamicJobs_
        +beginFrame() void
        +requestUvRegion(simd_float2, simd_float2) void
        +invalidateStaticUvBounds(simd_float2, simd_float2) void
        +markDynamicUvBounds(simd_float2, simd_float2) void
        +buildDirtyJobs() VsmFrameStats
    }

    LightStudio "1" *-- "many" StudioLightDesc : owns
    LightStudio "1" *-- "1" SkyAtmosphereState : configures
    LightStudio ..> LightBuilder : creates
    LightStudio ..> AreaIesGoboLightsEngine : exports AreaLightGpu
    LightStudio ..> PhysicalSkyAtmosphereEngine : feeds SkyAtmosphereState
    SoftCachedShadowsEngine "1" *-- "1" VsmPageCache : manages
```

---

## 2. Analytic LTC Area Lights, IESNA LM-63 & Projected Gobos (`AreaIesGoboLights`)

- **Files:** `Engine/Render/Lighting/AreaIesGoboLights.h` (698 lines), `Engine/Render/Lighting/AreaIesGoboLights.hpp` (1,038 lines), `Engine/Render/Lighting/AreaIesGoboLights.metal` (491 lines)
- **Config:** `Engine/Config/Render/Lighting/area_ies_gobo_lights_config.json`
- **Namespace:** `engine::render::lighting`

### 2.1 Heitz (2016) Analytic Linearly Transformed Cosines & 32 KiB White-Furnace LUT

Linearly Transformed Cosines (LTC) transform the clamped cosine distribution $D_0(\omega_0) = \frac{1}{\pi}\max(0, \omega_0 \cdot \hat{z})$ via an invertible $3 \times 3$ matrix $M$ so that $D(\omega) = D_0\!\left(\frac{M^{-1}\omega}{\|M^{-1}\omega\|}\right) \frac{\det(M^{-1})}{\|M^{-1}\omega\|^3}$ closely approximates the GGX microfacet specular BRDF lobe for any perceptual roughness $r \in [0.04, 1.0]$ and view elevation $\cos\theta = N \cdot V \in [0, 1]$.

#### Compact 32 KiB LUT Representation & Un-Divided Anti-Jensen Normalization

Rather than storing two heavyweight `64×64` FP32 tables (`128 KiB`), `buildLtcLutTables(64, 32)` fits two `64×32 RGBA16Float` textures (**`32,768 B` = `32.0 KiB` total**):

1. **`ltcMatTex_` (`64×32 RGBA16F`, `16 KiB`):** Stores the compact 4-parameter normalized inverse LTC matrix $M^{-1}$ (with $m_{11} = 1$, $m_{01} = m_{10} = m_{12} = m_{21} = 0$):
   $$M^{-1} = \begin{bmatrix} m_{00} & 0 & m_{02} \\ 0 & 1 & 0 \\ m_{20} & 0 & m_{22} \end{bmatrix}, \quad \text{packed as } \texttt{invM} = (m_{00}, m_{02}, m_{20}, m_{22}) = \left(\frac{\sigma_y}{\sigma_x}\cos\theta_m,\; \frac{\sigma_y}{\sigma_x}\sin\theta_m,\; -\sigma_y\sin\theta_m,\; \sigma_y\cos\theta_m\right)$$
   Each texel is fit via **128-sample low-discrepancy Heitz (2018) GGX Visible Normal Distribution Function (VNDF)** integration (Van der Corput radical inverse `ltcRadicalInverseVdC` + height-correlated Smith $G_2 / G_{1,V} = \frac{1 + \Lambda(V)}{1 + \Lambda(V) + \Lambda(L)}$):
   - Dominant lobe tilt $\theta_m = \operatorname{clamp}(\operatorname{atan2}(-\bar{L}_x, \bar{L}_z), 0, 1.48\text{ rad})$.
   - Exact cosine-moment matched lobe widths $\sigma_x = \operatorname{clamp}(\sqrt{2 M_{xx} / M_{zz}}, \max(\alpha, 0.008), 1.0)$ and $\sigma_y = \operatorname{clamp}(\sqrt{2 M_{yy} / M_{zz}}, \max(\alpha, 0.008), 1.0)$, smoothly converging to the isotropic cosine limit ($\sigma = 1$) as roughness $\to 1$.

2. **`ltcAmpTex_` (`64×32 RGBA16F`, `16 KiB`):** Stores **un-divided** split-sum directional Fresnel albedo and exact upper-hemisphere LTC integral:
   $$\texttt{amp} = \bigl(\text{ggxScale},\; \text{ggxBias},\; Z_{\text{hemi}},\; \text{totalAlbedo}\bigr)$$
   where:
   - $\text{ggxScale} = \frac{1}{128}\sum w (1 - (1 - V\cdot H)^5)$, $\text{ggxBias} = \frac{1}{128}\sum w (1 - V\cdot H)^5$, $\text{totalAlbedo} = \operatorname{clamp}(\text{ggxScale} + \text{ggxBias}, 0, 1)$.
   - $Z_{\text{hemi}} = \max(\texttt{ltcIntegrateLocalPolygon}(\text{hemiQuad}, 4, M^{-1}, \text{false}), 0.05)$ is evaluated against a massive upper-hemisphere horizon square `[-1000..+1000, -1000..+1000, z=0.01]`.
   - **Why Un-Divided Storage Matters (White-Furnace Invariant):** Storing `ggxScale / Z_hemi` directly in an FP16 texture suffers from **Jensen's inequality overshoot** under hardware bilinear filtering at grazing angles where $Z_{\text{hemi}}$ varies rapidly. By storing `ggxScale`, `ggxBias`, and `Z_hemi` separately and computing `specForm = clamp(specFormRaw * (1.0 / max(amp.z, 0.05)), 0.0, 1.0)` in `evalAreaIesGoboLightsKernel` (`AreaIesGoboLights.metal:155-156,383`), bilinear interpolation yields exact `1.000` energy conservation across all roughness values (`0.08..0.92`) and grazing angles (`0°..76°`), proven in `LightStudioTest.mm` Suite 1A (`0.95 <= tot <= 1.005`).

3. **Exact LUT UV Parameterization (`ltcLookupUv`):**
   $$u_{\text{norm}} = \frac{\operatorname{clamp}(r, 0.04, 1.0) - 0.04}{0.96}, \quad v_{\text{norm}} = \sqrt{1 - \operatorname{clamp}(N \cdot V, 0, 1)}$$
   with half-texel inset $u = u_{\text{norm}}(1 - W^{-1}) + \frac{1}{2}W^{-1}$ and $v = v_{\text{norm}}(1 - H^{-1}) + \frac{1}{2}H^{-1}$ so boundary roughness and grazing texel centers map without extrapolation error.

#### Singularity-Free Clipped Spherical Polygon Integrator (`ltcIntegrateLocalPolygon`)

For every area emitter shape (Rect, Disk, Tube, Convex Polygon), `evalAreaIesGoboLightsKernel` constructs a convex world polygon, transforms vertices into the view-aligned shading tangent frame $(T_1, T_2, N)$ where $T_1 = \operatorname{normalize}(V - N(V\cdot N))$ and $T_2 = N \times T_1$, and evaluates `ltcIntegrateLocalPolygon`:
1. **Horizon Clip (Shading Frame):** Sutherland-Hodgman clips the input polygon against $z \ge 0$ (`ltcClipPolygonAboveZ0`, zero allocations, stack array up to `kAreaMaxClipVerts = 16`).
2. **Linear Transform:** Multiplies every vertex by $M^{-1}$ (`ltcTransformVec`), or identity `idM = (1, 0, 0, 1)` for exact diffuse Lambertian form factor.
3. **Cosine-Domain Clip:** Clips the transformed polygon again against $z \ge 0$ (`ltcClipPolygonAboveZ0`), preventing inverted negative-hemisphere lobes at grazing angles.
4. **Unit-Sphere Projection & Exact Baum/Lambert Vector Irradiance Edge Integral (`ltcEdgeIntegralZ`):** Normalizes each clipped vertex onto $S^2$ and sums the $z$-component of every directed spherical edge:
   $$e_z(v_1, v_2) = \frac{\arccos(v_1 \cdot v_2)}{\sqrt{1 - (v_1 \cdot v_2)^2}} (v_{1x} v_{2y} - v_{1y} v_{2x})$$
   Near-collinear edges ($1 - x^2 \le 10^{-7}$ with $x \ge 0$) switch smoothly to the exact 2nd-order Taylor limit $\left(1 + \frac{1 - x}{3}\right)(v_{1x} v_{2y} - v_{1y} v_{2x})$, eliminating `NaN`/division-by-zero singularities.
5. **Form Factor & Energy Split:**
   $$F_{\text{form}} = \operatorname{clamp}\!\left(\frac{\sum e_z}{2\pi},\; 0,\; 1\right), \quad L_{\text{diff}} = (1 - F_{\text{hemi}})(1 - m)\,\rho_d\,E\,F_{\text{diff}}, \quad L_{\text{spec}} = F_{\text{hemi}}\,E\,\operatorname{clamp}\!\left(\frac{F_{\text{spec,raw}}}{Z_{\text{hemi}}}, 0, 1\right)$$
   where $F_{\text{hemi}} = \operatorname{clamp}(F_0 \cdot \text{ggxScale} + F_{90} \cdot \text{ggxBias}, 0, 1)$ and $F_0 = \operatorname{mix}(F_{0,\text{diel}}, \rho_d, m)$.

### 2.2 Area Emitter Shapes, 4-Flap Barn Doors & Filtered Textured Emitters

| `AreaLightShape` | ID | Geometric Reduction to LTC Polygon | Special Rules & Exact Constants |
| --- | ---: | --- | --- |
| `kAreaShapeRect` | `0` | 4-vertex CCW quad in light local frame `(minX..maxX, minY..maxY)` | Supports physical **4-flap barn-door plane clipping** (`areaClipRectWithBarnDoors`) and **plane-intersection textured emitter sampling** (`sampleTexturedRectEmitter` along specular reflection ray `R = reflect(-V, N)`). |
| `kAreaShapeDisk` | `1` | Area-preserving **12-gon** in `(T, B)` plane | Effective radius $r_{\text{eff}} = 1.0233267 \cdot R$ matches exact disk area $\pi R^2$ (`12 * 0.5 * sin(30°) * 1.0233267² = 3.14159`), eliminating grazing-angle disk-ellipse singularities. |
| `kAreaShapeTube` | `2` | View-facing **8-vertex area-preserving stadium silhouette** of capsule `A -> B` with radius `R_tube` (`min 0.25 cm`) | Scale factor `1.035 * R_tube` compensates octagonal cap facets (`c45 = 0.70710678`). Smoothly falls back to 12-gon facing disk if `axisLen < 1e-3 cm` (degenerate sphere) or `length(cross(uAxis, viewAxis)) < 1e-3` (end-on view at nearer endpoint). Always evaluates `evalTwoSided = true`. |
| `kAreaShapePolygon` | `3` | Arbitrary convex polygon (`3..8` world vertices read from `polyVerts[polyOffset .. polyOffset + polyCount)`) | `polyOffset = meta.z & 0xFFFFFFu`, `polyCount = (meta.z >> 24u) & 0xFFu` (capped by `kAreaMaxPolyVerts = 8`, validated against `u.countsFlags.w`). |
| `kAreaShapeIesSpot` | `4` | Punctual GGX + Lambert direct BRDF (`evalPunctualBrdf`) with optional `64×64 R16F` polar IES LUT + projected Gobo | Inverse-square law in metres: $I_{\text{cd}} / (d_m^2 + 0.0025)$ multiplied by smooth quartic range window $w(d, R) = \operatorname{clamp}(1 - (d/R)^4, 0, 1)^2$ (`1.0` if $R \le 0$). |
| `kAreaShapePoint` | `5` | Punctual GGX + Lambert direct BRDF with optional IES/Gobo | Shares punctual path with `kAreaShapeIesSpot`; `normalPeak.w` stores isotropic candela ($\text{cd} = \text{lm} / 4\pi$). |

#### Physical 4-Flap Barn-Door Plane Clipping (`areaClipRectWithBarnDoors`)

Each rectangular softbox supports 4 independently hinged studio barn doors packed in `barnDoorsRad = (left, right, top, bottom)` (radians, clamped to `[0, 1.48 rad]`, `0` = wide open). Each flap has physical length equal to the emitter's half-width (`halfW` for left/right) or half-height (`halfH` for top/bottom). For example, the left flap hinged at $x = -h_w$ tilted inward by $\alpha$ has tip $(x_{\text{tip}}, z_{\text{tip}}) = (-h_w + h_w\sin\alpha,\; h_w\cos\alpha)$:
- If the shading point in light-local coordinates satisfies $p_z > z_{\text{tip}} + 10^{-4}$, the sightline from $P$ grazing the flap tip intersects the emitter plane $z=0$ at:
  $$x_{\text{cut}} = \frac{p_z x_{\text{tip}} - z_{\text{tip}} p_x}{p_z - z_{\text{tip}}}$$
  clamping `outMinX = max(outMinX, cutX)`.
- If $p_z \le z_{\text{tip}}$ and $p_x < x_{\text{tip}}$, the shading point is completely behind the flap (`return false`, zero emission).
- After clipping all four flaps, if `outMaxX <= outMinX + 1e-4` or `outMaxY <= outMinY + 1e-4`, the entire light is cleanly flagged off before LTC integration.

### 2.3 Real `IESNA:LM-63` Photometric Parser & `64×64 R16F` Polar LUT

`parseIesLm63(std::string_view text)` (`AreaIesGoboLights.hpp:391-546`) parses real manufacturer ASCII photometric files conforming to **LM-63-1995, LM-63-2002, and LM-63-2019**, returning `engine::fx::Result<IesProfile, IesParseError>`:
- Reads header version line (`IESNA:LM-63-2002`), scans keywords until mandatory `TILT=` directive (`TILT=NONE` or `TILT=INCLUDE` — when `INCLUDE` is present, validates `0 <= nPairs <= 1024` and skips the `2 * nPairs` angle/factor entries cleanly). Missing `TILT=` fails loudly.
- Parses all **13 standard numeric fields** (10 photometric header values + 3 ballast/wattage fields), stripping optional trailing commas and validating finite doubles:
  - `numLamps`, `lumensPerLamp`, `candelaMultiplier` (`> 0`), `numVert` (`2..65536`), `numHoriz` (`1..65536`), `photometricType` (`1=Type C`, `2=Type B`, `3=Type A`), `ballastFactor` (`> 0`), `inputWatts`.
- Validates strictly non-decreasing `verticalAnglesDeg` (`[0..180]`) and `horizontalAnglesDeg` (`[0..360]`), scales every candela entry by `candelaMultiplier * ballastFactor`, computes exact `peakCandela`, and numerically integrates total luminous flux on a `72 × 36` polar grid:
  $$\Phi = \int_0^{2\pi}\!\!\int_0^{\pi} I(\theta, \phi)\sin\theta\,d\theta\,d\phi$$
- **Exact Type-C Horizontal Symmetry Folding (`IesProfile::sampleCandela`):**
  - `maxH <= 0°` (or `nH == 1`): axially symmetric (`phi = horizontalAnglesDeg.front()`).
  - `maxH <= 90°`: quadrant symmetry folding `[90..180] -> 180-phi`, `[180..270] -> phi-180`, `[270..360] -> 360-phi`.
  - `maxH <= 180°`: bilateral symmetry folding `[180..360] -> 360-phi`.
  - `maxH > 180°`: full asymmetric 360° lookup. Angles outside `[vertMin, vertMax]` drop cleanly to `0.0` (e.g., downward-only `0..90°` luminaire).
- **Compact GPU Baking (`buildPolarLutR16f(64)`):** Normalizes `sampleCandela(thetaDeg, phiDeg) / peakCandela` into a `64×64 R16Float` slice (**`8 KiB` per profile**, `128 KiB` for 16 profiles). On GPU, `areaIesPolarUv(-L, light)` maps azimuth $\phi \in [0, 2\pi) \to u \in [0, 1]$ and nadir polar angle $\theta = \arccos((-L) \cdot \text{fwd}) \in [0, \pi] \to v \in [0, 1]$ with hardware bilinear filtering.

### 2.4 Projected Gobos, Procedural Patterns & Volumetric God-Rays

`areaProjectGoboUv(worldPointCm, light, outUv)` projects any world shading point or volumetric raymarch sample into the light's frustum:
$$z = (P - P_L)\cdot \hat{f}, \quad (u, v) = \left(\frac{1}{2} + \frac{(P - P_L)\cdot \hat{t}}{2 z \tan(\text{FOV}/2)},\; \frac{1}{2} + \frac{(P - P_L)\cdot \hat{b}}{2 z \tan(\text{FOV}/2)}\right)$$
Points behind the light ($z \le 10^{-3}$) or outside $[0, 1]^2$ are culled. `buildProceduralGoboRgba8(pattern, dim)` provides four studio-ready `128×128 RGBA8Unorm` masks (`64 KiB` each; alpha stores luminance):
1. `ProceduralGoboPattern::VenetianBlinds`: 8 horizontal open slots (`0.22 < fract(8v) < 0.72`) + vertical lift cords at `u = 0.22, 0.78`.
2. `ProceduralGoboPattern::StainedGlassRose`: Gothic rose window with dark lead cames (`0.02`), central warm gold medallion (`r <= 0.22`), ruby (`cx >= 0`) / cobalt (`cx < 0`) inner panes (`r <= 0.52`), and emerald (`cy >= 0`) / amber (`cy < 0`) outer panes.
3. `ProceduralGoboPattern::FoliageCanopy`: Multi-frequency sinusoidal dappled leaf canopy with warm-green chlorophyll tint `(0.85, 1.0, 0.72)`.
4. `ProceduralGoboPattern::LeadedMullions`: Crisp `3×4` architectural leaded window grid (`0.03` bars, `0.96` glass).

**Volumetric God-Ray Kernel (`evalVolumetricGoboRaysKernel`):** Marches `steps = max(volumetricRaymarchSteps, 4)` midpoint samples along `[0, tMax]` (default `32` steps), evaluating projected Gobo RGB, polar IES LUT, flicker waveform, inverse-square attenuation `win / (distM^2 + 0.05)`, Beer-Lambert optical extinction `trans *= exp(-sigmaS * dsCm)`, and **Henyey-Greenstein phase function**:
$$P_{\text{HG}}(\cos\theta, g) = \frac{1}{4\pi}\frac{1 - g^2}{(1 + g^2 - 2g\cos\theta)^{3/2}}$$
Output `float4(accumInscatterRgb, transmittance)` composites directly over scene HDR (`sceneHdr * res.a + res.rgb`).

### 2.5 SI Photometry, Planckian Kelvin + `±Duv` Blackbody & 5 Physical Flicker Waveforms

- **SI Photometric Conversions (`AreaIesGoboLights.h:283-305`):**
  - `photometricLumensToCandelaIsotropic(lm)` = $\max(\text{lm}, 0) / (4\pi)$
  - `photometricLumensToNitsArea(lm, areaM2)` = $\max(\text{lm}, 0) / (\pi \cdot \max(A, 10^{-6}))$
  - `photometricLuxToCandela(lx, refDistM)` = $\max(\text{lx}, 0) \cdot \max(d, 10^{-4})^2$
  - `photometricEv100ToNits(ev100)` = $2^{\text{EV}_{100} - 3}$ (ISO 2720 $K=12.5, S=100 \Rightarrow 12.5/100 = 2^{-3}$; e.g., `EV100 = 10` $\to$ `128 cd/m²`)
  - `photometricEv100ToLux(ev100)` = $2.5 \cdot 2^{\text{EV}_{100}}$ (ISO 2720 incident constant $C=250, S=100$; e.g., `EV100 = 10` $\to$ `2,560 lx`)
- **Planckian Kelvin (`1,800 K .. 15,000 K`) + Green/Magenta Tint (`±0.05 Duv` in CIE 1960 UCS):**
  `areaKelvinDuvToLinearRgb(kelvin, duv)` evaluates Kang et al. (2002) piecewise cubic CIE 1931 $(x_c, y_c)$ polynomials (clamped `[1800, 15000] K`), transforms to CIE 1960 $(u, v) = (4x/D, 6y/D)$, computes the local locus tangent via `±25 K` central difference, offsets along the unit normal pointing toward `+v` (`+Duv` = green shift, `-Duv` = magenta shift), converts back to CIE XYZ $\to$ linear Rec.709 RGB, clamps negatives, and **normalizes luminance to exact `Y = 1.0`** (`0.2126 R + 0.7152 G + 0.0722 B == 1.0`) so changing color temperature never shifts photometric brightness.
- **5 Physical Flicker Waveforms (`areaEvalFlickerWaveform`, CPU/Metal bit-identical):**

| `FlickerWaveform` | ID | Physical Model & Frequency Structure | Output Clamped Range |
| --- | ---: | --- | --- |
| `kFlickerSteady` | `0` | Constant output `1.0f` | `[1.00, 1.00]` |
| `kFlickerCandleDraft` | `1` | Convective wax-flame oscillation (3 harmonics: `19.7, 43.1, 81.9 rad/s`) + asymmetric draft dips when `sin(4.3t + 0.5) > 0.72` | `[0.35, 1.30]` |
| `kFlickerGasMantle` | `2` | Incandescent mantle thermal core + high-frequency gas-line hiss (`117, 193 rad/s`) + gentle pressure sway (`9.4 rad/s`) | `[0.85, 1.12]` |
| `kFlickerFluorescentBallast` | `3` | `120 Hz` AC mains ripple (`±8%`) + deterministic hash-triggered aging starter dropouts (`3.5 Hz` slots, `18%` trigger rate) | `[0.08, 1.18]` |
| `kFlickerArcWelder` | `4` | `48 Hz` value-noise chaotic plasma spikes (`1 + 4.5*(n - 0.65)` when `n > 0.65`) gated by `6.2 rad/s` arc burst envelope | `[0.02, 2.60]` |
| `kFlickerLightningBolt` | `5` | 4-second storm cycle (`cycleT < 0.45 s`): sharp double-exponential return stroke (`e^{-24t}(1-e^{-900t})`) + `0.11 s` restrike (`0.72×`) + `0.22 s` third stroke (`0.40×`) | `[0.00, 1.50]` |

### 2.6 Exact Byte-Offset ASCII Memory Maps (`AreaIesGoboLights.h`)

```text
AreaLightGpu — 128 Bytes (Exact Apple Silicon L1/L2 Cache Line, 16-Byte Aligned)
Offset  Size   Field                Type       Exact Bit / Component Layout
------  -----  -------------------  ---------  ----------------------------------------------------------------
0x00    16 B   posRadiusCm          float4     xyz = center (or tube start A) in cm; w = influence radius cm (<=0 unbounded)
0x10    16 B   tangentHalfW         float4     xyz = unit local X tangent (or tube end B cm); w = halfWidth (or disk/tube R cm)
0x20    16 B   bitangentHalfH       float4     xyz = unit local Y bitangent (or tube unit axis); w = halfHeight (or tube halfLen cm)
0x30    16 B   normalPeak           float4     xyz = unit local +Z emission dir; w = nits (area) or peak candela (punctual/IES)
0x40    16 B   colorScale           float4     rgb = luminance-normalized linear tint; w = scale (<0 => Negative-Fill absorption)
0x50    16 B   barnDoorsRad         float4     x = left, y = right, z = top, w = bottom inward flap angle (rad; 0 = open)
0x60    16 B   meta                 uint4      x: [0..7] shape | [8..31] AreaLightFlags
                                               y: [0..15] iesSlice (0xFFFF=none) | [16..31] goboSlice (0xFFFF=none)
                                               z: [0..23] polyOffset (up to 16.7M) | [24..31] polyCount (<=8)  [*]
                                               w: [0..15] emitterSlice (0xFFFF=none) | [16..23] flickerType | [24..31] 0
0x70     4 B   channelMaskLo        uint32_t   Low 32 bits of 64-bit Light Linking channel mask
0x74     4 B   channelMaskHi        uint32_t   High 32 bits of 64-bit Light Linking channel mask
0x78     4 B   goboTanHalfFov       float      tan(0.5 * goboFovRad) for frustum Gobo projection (fallback 0.7)
0x7C     4 B   flickerSeed          float      Deterministic time-phase seed for flicker waveform
Total = 128 B  (static_assert(sizeof(AreaLightGpu) == 128))
[*] Note: Header comment at AreaIesGoboLights.h:130 states polyCount<<16; live packing/shader use 24/8 split (polyCount<<24).

AreaSurfaceQuery — 80 Bytes                   AreaShadeResult — 48 Bytes
Offset  Size   Field                          Offset  Size   Field
------  -----  -----------------------------  ------  -----  --------------------------------------------------
0x00    16 B   posRough (xyz cm, rough)       0x00    16 B   diffuseRgb (rgb HDR, w = sumDiffForm)
0x10    16 B   normalMetal (unit N, metal)    0x10    16 B   specularRgb (rgb HDR, w = sumSpecForm)
0x20    16 B   viewDirF0 (unit V, diel F0)    0x20    16 B   totalRgb (rgb HDR >=0, w = diagnostic ies*gobo gain)
0x30    16 B   albedoAmbient (rgb, ambNits)   Total = 48 B   (static_assert == 48)
0x40    16 B   channelMaskFlags (lo,hi,f,0)
Total = 80 B   (static_assert == 80)

VolumetricGoboQuery — 48 Bytes                AreaEvalUniforms — 32 Bytes
Offset  Size   Field                          Offset  Size   Field
------  -----  -----------------------------  ------  -----  --------------------------------------------------
0x00    16 B   rayOriginTMax (ro cm, tMax)    0x00    16 B   countsFlags (queryN, lightN, evalFlags, polyVertN)
0x10    16 B   rayDirSigma (unit rd, sigma_s) 0x10    16 B   timeMeta (timeSec, volSteps, ltcLutW, ltcLutH)
0x20    16 B   phaseAndMeta (g, lightIdx,..)  Total = 32 B   (static_assert == 32)
Total = 48 B   (static_assert == 48)
```

---

## 3. Hillaire 2020 Physical Sky Atmosphere, Ephemeris & Live IBL (`PhysicalSkyAtmosphere`)

- **Files:** `Engine/Render/Lighting/PhysicalSkyAtmosphere.h` (394 lines), `Engine/Render/Lighting/PhysicalSkyAtmosphere.hpp` (529 lines), `Engine/Render/Lighting/PhysicalSkyAtmosphere.metal` (700 lines)
- **Config:** `Engine/Config/Render/Lighting/physical_sky_atmosphere_config.json`
- **Namespace:** `engine::render::lighting`

### 3.1 Compact `< 1 MiB` (`0.79 MiB`) Hillaire 2020 4-LUT + Live GGX/SH IBL Pipeline

`PhysicalSkyAtmosphereEngine` implements Sebastien Hillaire's production multi-scattering sky model (EGSR / SIGGRAPH 2020) paired with real-time analytical GGX specular cubemap prefiltering and 9-coefficient L2 Spherical Harmonics irradiance — fitting the **entire sky + aerial perspective + live IBL suite inside `829,536 B` (`810.09 KiB` = `0.79 MiB`)**:

| Resource | Metal Format & Dimensions | Storage / Usage | Exact Bytes | Update Cadence |
| --- | --- | --- | ---: | --- |
| `transLutTex_` | `256 × 64` `RGBA16Float` 2D | `Private` (`Read\|Write`) | `131,072 B` (`128.0 KiB`) | Only when `rebuildAtmosphereProfile == true` (turbidity/ozone/overcast edit) |
| `multiScatterLutTex_` | `32 × 32` `RGBA16Float` 2D | `Private` (`Read\|Write`) | `8,192 B` (`8.0 KiB`) | Only when `rebuildAtmosphereProfile == true` |
| `skyViewLutTex_` | `192 × 108` `RGBA16Float` 2D | `Private` (`Read\|Write`) | `165,888 B` (`162.0 KiB`) | Every ToD / sun / moon / aurora frame |
| `aerialLutTex_` | `32 × 32 × 32` `RGBA16Float` 3D | `Private` (`Read\|Write`) | `262,144 B` (`256.0 KiB`) | Every camera/ToD frame (single-pass Z prefix-scan) |
| **Core 4-LUT Subtotal** | `coreLutBytes()` | — | **`567,296 B` (`554.0 KiB`)** | — |
| `iblCubeTex_` | `64 × 64 × 6` `RGBA16Float` Cube (`6` mips: `64..2`) | `Private` (`Read\|Write`, zero-copy 2DArray mip views) | `262,080 B` (`255.9 KiB`) | When `updateIbl && enableLiveIbl` |
| `shBuf_` (`SkyIblShData`) | `160 B` (`9 × float4` SH + `float4` groundLux) | `Shared` (zero-copy UMA CPU readback) | `160 B` (`0.16 KiB`) | When `updateIbl && enableLiveIbl` |
| **Live IBL Subtotal** | `iblBytes()` | — | **`262,240 B` (`256.1 KiB`)** | — |
| **Total `vramBytes()`** | `coreLutBytes() + iblBytes()` | — | **`829,536 B` (`0.79 MiB`)** | **`111.7 µs`** Full 4-LUT + Live IBL on M5 Max! |

#### Hillaire 4-LUT + Live GGX/SH IBL Pass Sequence (`sequenceDiagram`)

```mermaid
sequenceDiagram
    participant CPU as SkyAtmosphereState (CPU)
    participant Enc as MTLComputeCommandEncoder
    participant T as TransmittanceLUT (256x64)
    participant MS as MultiScatterLUT (32x32)
    participant SV as SkyViewLUT (192x108)
    participant AP as AerialPerspectiveLUT (32^3)
    participant IBL as IBL Cubemap (64x64x6, 6 mips)
    participant SH as SkyIblShData (160B Shared)

    CPU->>CPU: toUniforms(cfg) -> Ephemeris + Auto-Range lutRadianceScale
    opt rebuildAtmosphereProfile == true
        CPU->>Enc: Dispatch skyTransmittanceLutKernel (256x64, TG 8x8, 24 steps)
        Enc->>T: Write optical transmittance exp(-tau)
        Enc->>Enc: memoryBarrierWithScope(Textures)
        CPU->>Enc: Dispatch skyMultiScatteringLutKernel (32x32 TGs x 32 SIMD lanes)
        T-->>Enc: Sample transmittance along 32 Fibonacci dirs x 12 steps
        Enc->>MS: simd_sum reduction -> psi_ms = L2 / (1 - f_ms)
        Enc->>Enc: memoryBarrierWithScope(Textures)
    end
    CPU->>Enc: Dispatch skyViewLutKernel (192x108, TG 8x8, quadratic steps)
    T-->>Enc: Sample transmittance
    MS-->>Enc: Sample isotropic multi-scatter
    Enc->>SV: Write (Rayleigh+Mie+Ozone+Moon+DualSun+Stars+Aurora+Corona) / scale
    CPU->>Enc: Dispatch skyAerialPerspectiveLutKernel (32x32, TG 8x8, Z prefix-scan)
    T-->>Enc: Sample transmittance
    MS-->>Enc: Sample multi-scatter
    Enc->>AP: Write 32 cumulative Z slices per thread (8x fewer steps)
    opt updateIbl && cfg.enableLiveIbl
        Enc->>Enc: memoryBarrierWithScope(Textures)
        loop m = 0 .. iblMipCount - 1 (64..2)
            CPU->>Enc: Dispatch skyPrefilterIblKernel (dim x dim x 6, 8 GGX samples)
            SV-->>Enc: Sample SkyViewLUT (scaled)
            Enc->>IBL: Write mip view m (zero extra VRAM)
        end
        CPU->>Enc: Dispatch skyComputeShKernel (1 TG x 32 SIMD x 8 Fib = 256 samples)
        T-->>Enc: Direct sun/moon ground transmittance
        SV-->>Enc: Sample SkyViewLUT * lutRadianceScale (exact physical cd/m^2)
        Enc->>SH: simd_sum -> 9 L2 SH coeffs + groundLuxSummary (directSun, sky, moon, total)
    end
```

### 3.2 Physical Atmospheric Medium, Ozone Chappuis Blue Hour & Auto-Ranging FP16 Scale

#### Hillaire (2020) Table 1 Earth Atmosphere Constants (`PhysicalSkyAtmosphere.h` & `.hpp`)

| Medium Component | Formula vs. Altitude $h \in [0, 100]\text{ km}$ | Sea-Level Coefficients ($\text{km}^{-1}$) | Scale Height / Peak |
| --- | --- | --- | --- |
| **Rayleigh Molecules** | $d_R(h) = e^{-h / H_R}$ | $\sigma_{s,R} = (5.802,\; 13.558,\; 33.100) \times 10^{-3}$ | $H_R = 8.0\text{ km}$ |
| **Mie Aerosols** | $d_M(h) = e^{-h / H_M}$ | $\sigma_{s,M} = 3.996\times 10^{-3}\cdot\text{turb}$, $\sigma_{t,M} = 4.400\times 10^{-3}\cdot\text{turb}$ | $H_M = 1.2\text{ km}$, Cornette-Shanks $g \in [0, 0.95]$ (default `0.80`) |
| **Stratospheric Ozone (Chappuis Band 500–700 nm)** | $d_O(h) = \max\!\left(0,\; 1 - \frac{|h - 25|}{15}\right)\cdot M_{\text{ozone}}$ | $\sigma_{a,O} = (0.650,\; 1.881,\; 0.085) \times 10^{-3}$ (pure absorption, zero scattering) | Tent profile peaking at $25\text{ km}$, half-width $15\text{ km}$ (`10..40 km`) |
| **Effective Turbidity** | $\text{turb} = \operatorname{clamp}(\text{mieTurbidity} \cdot (1 + 2.5\cdot\text{overcast}),\; 0.1,\; 15.0)$ | Couples haze & storm overcast naturally | Ground albedo default `(0.18, 0.18, 0.18)` |

**Why Ozone Chappuis Absorption Produces True Blue Hour:** At civil twilight ($\text{sunElevationDeg} = -4^\circ$), sunlight grazing the stratosphere travels hundreds of kilometres through the `10–40 km` ozone layer before scattering downward toward the zenith. Because the Chappuis band absorbs green (`1.881e-3`) and red (`0.650e-3`) roughly **$22\times$ and $7.6\times$ more strongly than blue (`0.085e-3`)**, twilight skies shift to vivid deep cobalt rather than muddy grey-brown. `LightStudioTest.mm` Suite 2C proves at $-4^\circ$ elevation that enabling `ozoneMultiplier = 1.0` elevates zenith `B/R` by $>1.15\times$ and `B/G` by $>1.50\times$ relative to `ozoneMultiplier = 0.0`.

#### Auto-Ranging Photometric FP16 LUT Scale (`10+` Orders of Magnitude)

IEEE-754 FP16 has a maximum finite value of `65,504` and minimum normal of `6.10e-5`, which cannot natively span noon sunlight (`~102,000 lx` / zenith sky `~4,000+ cd/m²`) AND moonless starlight (`0.0015 lx` / `~0.00048 cd/m²`) without either saturating day or quantizing night to zero. `SkyAtmosphereState::toUniforms()` automatically selects `lutRadianceScale` (`u.auroraAndNight.w`) across four physical photometric regimes, dividing values before writing `skyViewLutTex_` / `aerialLutTex_` / `iblCubeTex_` and multiplying back during shading and SH integration:

```mermaid
stateDiagram-v2
    [*] --> DaytimeOrDualSun : sunElevDeg > 2.0 deg OR enableDualSun
    [*] --> TwilightBlueHour : -9.0 deg < sunElevDeg <= 2.0 deg
    [*] --> MoonlitOrAuroraNight : sunElevDeg <= -9.0 deg AND (moonLux > 0.02 OR aurora > 0.05)
    [*] --> StarlitAirglowNight : sunElevDeg <= -9.0 deg AND moonLux <= 0.02 AND aurora <= 0.05

    state DaytimeOrDualSun {
        [*] --> ClearDay : eclipseCoverage <= 0.1
        ClearDay --> TotalEclipseCorona : eclipseCoverage -> 1.0 (sunLux *= 0.004 + Corona Glow)
        note right of ClearDay : lutRadianceScale = 64.0\nFP16 range covers 0.004 .. 3.84M cd/m^2
    }

    state TwilightBlueHour {
        [*] --> OzoneCobalt : ozoneMultiplier > 0 (Chappuis 500-700nm)
        note right of OzoneCobalt : lutRadianceScale = 2.0\nPreserves smooth twilight horizon & zenith
    }

    state MoonlitOrAuroraNight {
        [*] --> LunarRayleigh : moonPhase01 > 0 (400,000:1 Base + Opposition Surge)
        LunarRayleigh --> GeomagneticAurora : auroraIntensity > 0 (557.7nm + 630nm)
        note right of LunarRayleigh : lutRadianceScale = 0.01\nSub-nit moonlight & aurora stay in [0.01..500] FP16
    }

    state StarlitAirglowNight {
        [*] --> DeepNight : Airglow + Milky Way + Procedural Planckian Stars
        note right of DeepNight : lutRadianceScale = 0.001\nZero FP16 subnormal underflow down to 1e-6 cd/m^2
    }

    DaytimeOrDualSun --> TwilightBlueHour : Sunset (sunElev <= 2.0 deg)
    TwilightBlueHour --> MoonlitOrAuroraNight : Astronomical Dusk (sunElev <= -9.0 deg, Moon/Aurora)
    TwilightBlueHour --> StarlitAirglowNight : Astronomical Dusk (sunElev <= -9.0 deg, Dark)
    MoonlitOrAuroraNight --> StarlitAirglowNight : Moonset / Aurora Fades
    StarlitAirglowNight --> MoonlitOrAuroraNight : Moonrise / Aurora Active
    MoonlitOrAuroraNight --> TwilightBlueHour : Dawn (sunElev > -9.0 deg)
    StarlitAirglowNight --> TwilightBlueHour : Dawn (sunElev > -9.0 deg)
    TwilightBlueHour --> DaytimeOrDualSun : Sunrise (sunElev > 2.0 deg)
```

> **CRITICAL SHADER INTEGRATION RULE (`iblCubemap()` vs `iblShData()`):**
> - `skyViewLut()`, `aerialPerspectiveLut()`, and `iblCubemap()` store **scaled** FP16 radiance (`physicalRadiance / lutRadianceScale`). Every shader sampling those three textures MUST multiply `.rgb` by `skyUniforms.auroraAndNight.w` (`lutRadianceScale`) to recover exact physical `cd/m²`!
> - Conversely, `SkyIblShData` (`iblShData()`, populated by `skyComputeShKernel`) ALREADY multiplies by `radScale` internally, so `sh[0..8]` and `groundLuxSummary` are immediately in unscaled physical units (`cd/m²·sr` and `lx`).

### 3.3 Celestial Ephemeris, `435,897:1` Sun/Moon Photometry, Aurora, Eclipse & Dual-Sun

- **Astronomical Solar Ephemeris (`skyComputeSolarEphemeris(latitudeDeg, dayOfYear, solarHour)`):**
  - Declination $\delta = 23.44^\circ \sin\!\left(\frac{2\pi(\text{dayOfYear} - 81)}{365}\right)$, hour angle $H = 15^\circ(\text{solarHour} - 12)$.
  - Elevation $\sin\theta_e = \sin\phi\sin\delta + \cos\phi\cos\delta\cos H$; horizontal projection into OrraMetal Z-up (`+X` North, `+Y` West, `+Z` Zenith). Verified at `51.5° N`: Summer Solstice noon `~61.94°`, Winter Solstice noon `~15.06°`, midnight `< -0.1 rad`.
- **Lunar Opposition Surge & `~400,000:1` (`435,897:1` Measured) Sun-to-Full-Moon Ratio:**
  - Extra-atmospheric solar illuminance `kSkySolarIlluminanceLux = 127,500 lx`; base full-moon illuminance `127,500 / 400,000 = 0.31875 lx` with cool lunar regolith/mesopic tint `(0.84, 0.92, 1.15)`.
  - `skyLunarPhaseFactor(p)` models the real **opposition surge** (a quarter moon at `p = 0.5` is only `~11%` of full moon luminance, NOT `50%`):
    $$f_{\text{moon}}(p) = \cos^2\!\left(\frac{\pi(1 - p)}{2}\right)\exp\bigl(-1.65(1 - p)\bigr)$$
    Because atmospheric transmittance also attenuates solar vs lunar elevations slightly differently (80° sun vs 75° full moon in `LightStudioTest.mm` Suite 2B), live GPU verification measures **`435,897:1`** sun-to-full-moon horizontal lux ratio (within the exact physical `[250,000:1 .. 600,000:1]` range).
- **Procedural Starfield, Milky Way & Van Rhijn Night Airglow (`evalStarsMilkyWayAirglow`):**
  - Van Rhijn horizon brightening `1 / sqrt(max(rd.z^2 + 0.08, 0.08))` scaling `airglowLux / pi` (`default 0.0015 lx`) with cool nightglow spectrum `(0.55, 0.85, 1.35)`.
  - Inclined Milky Way band (`galNorth = normalize(0.42, -0.78, 0.46)`, `~62.8°` inclination) with sinusoidal dust lanes, plus multi-cell `floor(rd * 240)` procedural stars (`hash > 0.985`, power-law magnitude `pow(..., 2.2)`, Planckian red-to-blue color temperature jitter), attenuated by atmospheric space transmittance and overcast cloud cover (`1 - 0.85 * overcast`).
- **Aurora Borealis Geomagnetic Curtains (`evalAuroraCurtains`):**
  - Projects upper-hemisphere rays onto two physical ionospheric emission shells:
    - **Lower `115 km` shell (`557.7 nm` emerald green atomic oxygen):** `(0.10, 1.00, 0.36) * greenBand * 0.042`, peaking at low-to-mid elevations (`smoothstep(0.03, 0.28, rd.z)`).
    - **Upper `225 km` shell (`630.0 nm` crimson-red atomic oxygen crown):** `(0.96, 0.12, 0.16) * redBand * 0.032`, peaking higher in the sky (`smoothstep(0.18, 0.65, rd.z)`).
  - Animated seamlessly by `timeSec * 0.35`.
- **Solar Eclipse & Dual-Sun:**
  - `eclipseCoverage` in `[0, 1]` cuts solar illuminance via `clamp(1 - eclipseCoverage * 0.996, 0.004, 1.0)` (`>95%` daylight drop at totality) and injects a pearly exponential solar corona (`exp(-ang * 48) * 120 * ecl * (1.0, 0.82, 0.65)`) in `skyViewLutKernel` when `ecl > 0.1`.
  - `enableDualSun = true` evaluates a second independent sun (`secondarySunElevationDeg`, `secondarySunAzimuthDeg`, `secondarySunScale`, `secondarySunColor`) through the full Rayleigh + Mie + Multi-Scattering integrator inside `integrateAtmosphereRay`.

### 3.4 Exact Byte-Offset ASCII Memory Maps (`PhysicalSkyAtmosphere.h`)

```text
SkyAtmosphereUniforms — 256 Bytes (16 x float4/uint4, 16-Byte Aligned)
Offset  Size   Field                 Type    Exact Component Meaning
------  -----  --------------------  ------  ---------------------------------------------------------------
0x00    16 B   sunDirAndLux          float4  xyz = unit dir to sun (Z-up); w = extra-atm solar lux (127500 * eclipseAtten)
0x10    16 B   sunColorAndEclipse    float4  rgb = (1.0, 0.985, 0.965); w = eclipseCoverage [0..1]
0x20    16 B   moonDirAndLux         float4  xyz = unit dir to moon (Z-up); w = extra-atm lunar lux
0x30    16 B   moonColorAndPhase     float4  rgb = (0.84, 0.92, 1.15); w = moonPhase01 [0..1]
0x40    16 B   secondarySunDirLux    float4  xyz = dual-sun unit dir; w = secondarySunLux (0 if disabled)
0x50    16 B   secondarySunColorPad  float4  rgb = dual-sun linear tint; w = timeSec (aurora animation)
0x60    16 B   rayleighScatterH      float4  rgb = (5.802e-3, 13.558e-3, 33.100e-3) km^-1; w = 8.0 km
0x70    16 B   mieScatterExtG        float4  x = sigma_s, y = sigma_t (km^-1), z = Mie g [0..0.95], w = 1.2 km
0x80    16 B   ozoneAbsorbAndMult    float4  rgb = (0.650e-3, 1.881e-3, 0.085e-3) km^-1; w = ozoneMult [0..4]
0x90    16 B   groundAlbedoOvercast  float4  rgb = ground albedo; w = overcastCoverage [0..1]
0xA0    16 B   auroraAndNight        float4  x = auroraIntensity, y = starIntensity, z = airglowLux, w = lutRadianceScale
0xB0    16 B   cameraPosAndAerial    float4  xyz = camera pos (km); w = aerialMaxDistanceKm (default 32.0)
0xC0    16 B   cameraForwardAndFov   float4  xyz = unit cam forward; w = tanHalfFov
0xD0    16 B   cameraRightAndAspect  float4  xyz = unit cam right; w = aspectRatio
0xE0    16 B   lutDimsA              uint4   x = transW(256), y = transH(64), z = msDim(32), w = skyViewW(192)
0xF0    16 B   lutDimsB              uint4   x = skyViewH(108), y = aerialDim(32), z = SkyFlags,
                                             w = (skyRaymarchSteps & 0xFFFF) | ((multiScatterDirs & 0xFFFF) << 16)
Total = 256 B  (static_assert(sizeof(SkyAtmosphereUniforms) == 256))

SkyIblShData — 160 Bytes                      SkySampleQuery — 32 B / SkySampleResult — 16 B
Offset  Size   Field                          Offset  Size   Field
------  -----  -----------------------------  ------  -----  -----------------------------------------------
0x00   144 B   sh[9] (float4, L2 SH rgb,0)    0x00    16 B   dirAndDistKm (xyz unit dir, w distKm)
0x90    16 B   groundLuxSummary:              0x10    16 B   meta (x = includeSolarDisk 0/1, yzw = 0)
                 x = directSunLux             --------------------------------------------------------------
                 y = diffuseSkyLux            SkySampleResult (16 B):
                 z = directMoonLux            0x00    16 B   radianceAndTrans (rgb cd/m^2, w avgTrans)
                 w = totalHorizontalLux
Total = 160 B  (static_assert == 160)
```

---

## 4. PCSS Contact-Hardening, Cached Static VSM, Colored Glass & Fejér FOM (`SoftCachedShadows`)

- **Files:** `Engine/Render/Lighting/SoftCachedShadows.h` (241 lines), `Engine/Render/Lighting/SoftCachedShadows.hpp` (679 lines), `Engine/Render/Lighting/SoftCachedShadows.metal` (343 lines)
- **Config:** `Engine/Config/Render/Lighting/soft_cached_shadows_config.json`
- **Namespace:** `engine::render::lighting`

### 4.1 Compact `8 B` Cached Static/Dynamic VSM Page Table (`4.0 MiB` Pool, `staticRedraws = 0`)

Instead of UE 5.9's `256–512 MiB` virtual shadow map physical page pool, `SoftCachedShadowsEngine` pairs a **`32 × 32` virtual page table (`1,024 × 8 B = 8.0 KiB`)** with a **`64`-page (`8 × 8` grid of `128 × 128` `R32Float` tiles = `1024 × 1024` = `4.00 MiB`)** physical atlas, giving an effective **`4,096 × 4,096` virtual shadow map** with separate resident static and transient dynamic composite slots inside one unified pool.

#### VSM Page Lifecycle, Static Caching & Dynamic Composite State Machine (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> Unallocated : initialize() (static=0xFFFF, dynamic=0xFFFF, flags=0)

    Unallocated --> StaticAllocatedDirty : requestUvRegion() + buildDirtyJobs() -> allocatePhysPage(isDynamic=false)
    StaticAllocatedDirty --> StaticResidentClean : shadowRenderVsmPagesKernel (Static Pass) -> flags |= Valid, clear StaticDirty

    StaticResidentClean --> StaticResidentHit : Next Frame requestUvRegion() (No Static Edit, No Dynamic Overlap)\n[staticCacheHits++, staticPagesRendered = 0!]
    StaticResidentHit --> StaticResidentClean : Sample Reads staticPhysPage Directly (Zero Copy)

    StaticResidentClean --> DynamicComposited : markDynamicUvBounds() -> allocatePhysPage(isDynamic=true)\nshadowRenderVsmPagesKernel Dynamic Pass copies staticPhysPage + composites dynamic casters
    DynamicComposited --> StaticResidentClean : Next beginFrame() releases dynamicPhysPage to free pool\n(staticPhysPage stays untouched & Valid -> 0 Static Redraws!)

    StaticResidentClean --> StaticAllocatedDirty : invalidateStaticUvBounds() OR invalidateAllStatic() -> flags |= StaticDirty
    StaticResidentClean --> Unallocated : LRU Eviction (lastUsedFrame != frameCounter_, oldest age)
    DynamicComposited --> Unallocated : LRU Eviction if Pool Exhausted Across Prior Frames
```

#### Exact Zero-Copy Static/Dynamic Separation Mechanics (`VsmPageCache`)

1. **`beginFrame()`:** Increments `uint16_t frameCounter_`, clears `kVsmPageRequested` on all entries, and for any entry with `kVsmPageHasDynamic`, releases `e.dynamicPhysPage` back to the free pool (`physOwnerVirtual_[p] = UINT32_MAX`, `e.dynamicPhysPage = 0xFFFF`) **without touching `e.staticPhysPage` or `kVsmPageValid`**. Thus any virtual page vacated by a moving character immediately reverts to reading `staticPhysPage` directly with zero GPU copy!
2. **`requestUvRegion(uvMin, uvMax)`:** Sets `kVsmPageRequested` and stamps `e.lastUsedFrame = frameCounter_` (protecting all currently visible pages from LRU eviction in this frame).
3. **`markDynamicUvBounds(uvMin, uvMax)`:** Sets `kVsmPageDynamicDirty | kVsmPageHasDynamic` ONLY — never sets `kVsmPageStaticDirty`.
4. **`buildDirtyJobs()`:**
   - Static job emitted ONLY if `staticPhysPage == 0xFFFF`, `!enableStaticCache_`, or `kVsmPageStaticDirty` is set. Otherwise `staticCacheHits++` and **`staticPagesRendered == 0`**.
   - Dynamic job emitted when `kVsmPageHasDynamic` is set, passing `srcStaticPhysPage = e.staticPhysPage` so `shadowRenderVsmPagesKernel` initializes `minDepth = vsmPool.read(srcBase + gid.xy).r` and iterates ONLY dynamic casters (`casterDynamic == true`) — zero re-rasterization of static geometry!
   - Uses two disjoint slices inside `dirtyJobsBuf_` (`[0..maxJobs)` static, `[maxJobs..2*maxJobs)` dynamic) so both dispatches record cleanly into a single `MTLComputeCommandEncoder` separated by `memoryBarrierWithScope:MTLBarrierScopeTextures` with zero CPU-GPU race.
   - `sampleVsmDepth()` in `SoftCachedShadows.metal:53` picks `phys = (entry.dynamicPhysPage != 0xFFFF) ? entry.dynamicPhysPage : entry.staticPhysPage` in one branchless ternary.

### 4.2 Contact-Hardening PCSS with Rotated Vogel-Disk Sampling (`pcssShadowKernel`)

When `q.meta.z & 1u` is set, `pcssShadowKernel` executes exact 3-stage Percentage-Closer Soft Shadows using golden-angle Vogel-disk Poisson offsets (`kShadowGoldenAngle = 2.39996323 rad`) rotated per pixel by a fast PCG-style hash (`ignAngle(q.meta.w ^ gid)`):

1. **Stage 1 — Vogel-Disk Blocker Search (`blockerSamples = max(cfg.pcssBlockerSamples, 4)`, default `16`):**
   - Perspective search radius: $r_{\text{search}} = w_{\text{light}} \cdot \operatorname{clamp}\!\left(\frac{d_{\text{recv}} - d_{\text{near}}}{\max(d_{\text{recv}}, 10^{-3})},\; 0.05,\; 1.0\right)$; orthographic: $r_{\text{search}} = w_{\text{light}}$.
   - Averages all samples with $d_{\text{map}} < d_{\text{recv}} - \text{bias}$ to yield `avgBlocker` and `blockerRatio`. Early-outs (`opaqueVis = 1.0`) if `blockerCount == 0`.
2. **Stage 2 — Proportional Contact-Hardening Penumbra Estimator:**
   $$w_{\text{penumbra}} = \begin{cases} \dfrac{\max(d_{\text{recv}} - d_{\text{blocker}}, 0)}{\max(d_{\text{blocker}}, 0.02)}\, w_{\text{light}} & \text{(perspective)} \\[6pt] 2\,\max(d_{\text{recv}} - d_{\text{blocker}}, 0)\,w_{\text{light}} & \text{(orthographic)} \end{cases}$$
   clamped to $[0.00025,\; 2.5\,w_{\text{light}}]$. At tight ground contact ($d_{\text{recv}} \approx d_{\text{blocker}}$), the filter collapses to razor-sharp shadow edges; for elevated casters ($d_{\text{recv}} \gg d_{\text{blocker}}$), the penumbra widens smoothly (`>6×` verified in `LightStudioTest.mm` Suite 3A).
3. **Stage 3 — Variable-Radius Vogel-Disk PCF (`pcfSamples = max(cfg.pcssPcfSamples, 4)`, default `24`):**
   - Rotates the Vogel disk by `phi + 1.13 rad` to decorrelate PCF samples from blocker-search taps and counts `dRecv - bias <= dMap`.

### 4.3 Colored Beer-Lambert Transmissive Shadows & 4-Harmonic Fejér-Monotonic Hair FOM

- **Beer-Lambert Stained Glass & Foliage (`shadowBuildTransmissiveMapKernel`, `256×256 RGBA16F = 512 KiB`):**
  Accumulates multiplicative spectral transmittance $T_{\text{rgb}} = \prod_i \exp(-\sigma_{a,i} \cdot \text{thickness}_i)$ and minimum front depth `frontDepth` in `.a`. In `pcssShadowKernel` (when `q.meta.z & 2u`), receivers behind the glass (`dRecv > tr.a + 0.5 * bias`) receive `tr.rgb`; receivers in front receive unattenuated `(1, 1, 1)`.
- **4-Harmonic Fejér-Windowed Half-Range Cosine Fourier Opacity Maps (`shadowBuildFomKernel`, `2 × 256×256 RGBA16F = 1.0 MiB`):**
  Standard truncated Fourier Opacity Maps suffer from severe **Gibbs oscillation ringing**, where reconstructed optical depth $\tau(d)$ can dip downward inside hair volumes, creating non-physical bright halo bands inside dark hair. OrraMetal eliminates Gibbs ringing mathematically:
  1. **Tight Local Depth Framing (Pass 1):** Scans volumetric slab casters (`kShadowCasterVolumetricSlab`) overlapping each texel UV to find exact tight depth bounds $[z_{\min}, z_{\max}]$, maximizing Fourier resolution strictly across the hair/smoke thickness rather than wasting harmonics on empty air.
  2. **Analytic Cosine Projection (Pass 2):** For every slab $[u_0, u_1] \subset [0, 1]$ with normalized extinction $\sigma = \tau / \max(u_1 - u_0, 10^{-4})$:
     $$a_0 \mathrel{+}= 2\tau, \qquad a_k \mathrel{+}= \frac{2\sigma}{\pi k}\bigl(\sin(\pi k u_1) - \sin(\pi k u_0)\bigr), \quad k \in \{1, 2, 3, 4\}$$
     Packed into `fomTex0 = (a0, a1, a2, a3)` and `fomTex1 = (a4, zMin, zMax, totalTau)`.
  3. **Fejér-Windowed Reconstruction (`shadowEvaluateFejerFomTransmittance`):** Applies the Cesàro / Fejér weights $w_k = \frac{N + 1 - k}{N + 1}$ for $N = 4$ (`w1 = 0.8, w2 = 0.6, w3 = 0.4, w4 = 0.2`):
     $$\tau(d) = \frac{1}{2}a_0 d + \sum_{k=1}^{4} w_k \frac{a_k}{\pi k}\sin(\pi k d), \qquad T(d) = \exp\!\bigl(-\max(\tau(d), 0)\bigr)$$
     Because the Fejér kernel $K_N(t) = \frac{1}{N+1}\left(\frac{\sin((N+1)t/2)}{\sin(t/2)}\right)^2 \ge 0$ everywhere, convolving any non-negative density $\sigma(u) \ge 0$ with $K_4$ produces a **strictly non-negative smoothed density**, guaranteeing $\tau'(d) \ge 0$ and **strictly monotonically non-increasing transmittance $T(d)$** across `[zMin, zMax]`, while snapping smoothly to `1.0` for $d \le z_{\min}$ and exact Beer-Lambert `exp(-totalTau)` for $d \ge z_{\max}$!

### 4.4 Exact Byte-Offset ASCII Memory Maps (`SoftCachedShadows.h`)

```text
VsmPageTableEntry — 8 Bytes (32 x 32 Virtual Grid = 8,192 B = 8.0 KiB!)
Offset  Size   Field              Type      Description
------  -----  -----------------  --------  ----------------------------------------------------------------
0x00     2 B   staticPhysPage     uint16_t  Physical atlas slot for cached static depth (0xFFFF = unmapped)
0x02     2 B   dynamicPhysPage    uint16_t  Physical atlas slot for static+dynamic composite (0xFFFF = read static)
0x04     2 B   flags              uint16_t  VsmPageFlags (bit0=Valid, bit1=StaticDirty, bit2=DynDirty, bit3=HasDyn, bit4=Req)
0x06     2 B   lastUsedFrame      uint16_t  16-bit wrap-safe LRU frame stamp
Total =  8 B   (static_assert(sizeof(VsmPageTableEntry) == 8))

VsmDirtyPageJob — 16 Bytes                    ShadowCasterGpu — 64 Bytes
Offset  Size   Field                          Offset  Size   Field
------  -----  -----------------------------  ------  -----  -----------------------------------------------
0x00     4 B   vPageX (uint32_t)              0x00    16 B   uvCenterHalfExt (center xy, halfExt zw)
0x04     4 B   vPageY (uint32_t)              0x10    16 B   depthAndMeta (zMin, zMax, thicknessOrTau, 0)
0x08     4 B   dstPhysPage (uint32_t)         0x20    16 B   colorOrSigmaRgb (Beer-Lambert sigma_a rgb, alpha)
0x0C     4 B   srcStaticPhysPage (0xFFFF=clr) 0x30    16 B   typeFlagsMask (kind, flags, exclLo, exclHi)
Total = 16 B   (static_assert == 16)          Total = 64 B   (static_assert == 64)

ShadowReceiverQuery — 32 Bytes                ShadowEvalResult — 32 Bytes
Offset  Size   Field                          Offset  Size   Field
------  -----  -----------------------------  ------  -----  -----------------------------------------------
0x00    16 B   uvDepthBias (u,v,dRecv,bias)   0x00    16 B   rgbVisibility (combined rgb, scalar opaqueVis)
0x10    16 B   meta (chLo,chHi,qFlags,seed)   0x10    16 B   diagnostics (penumbraUv, avgBlocker, fomT, bRatio)
               qFlags: b0=PCSS b1=Trans b2=FOM Total = 32 B  (static_assert == 32)
Total = 32 B   (static_assert == 32)

ShadowUniforms — 64 Bytes
Offset  Size   Field          Type    Layout
------  -----  -------------  ------  ----------------------------------------------------------------------
0x00    16 B   vsmDims        uint4   x=virtualPagesDim(32), y=pageTexelDim(128), z=physPagesX(8), w=physPagesY(8)
0x10    16 B   mapAndCounts   uint4   x=transMapDim(256), y=fomMapDim(256), z=casterCount, w=queryOrJobCount
0x20    16 B   pcssParams     float4  x=lightSizeUv(0.045), y=depthBias(0.0015), z=blockerSamples(16), w=pcfSamples(24)
0x30    16 B   modeParams     float4  x=isPerspective(1/0), y=nearDepth(0.05), z=fomHarmonics(4), w=dynPassOrEnableFom
Total = 64 B   (static_assert == 64)
```

---

## 5. Unified `LightStudio` Palette, 64-Bit Light Linking, Gaffer Tools, 9 Presets & 4 Bridges

- **Header:** `Engine/Render/Lighting/LightStudio.hpp` (1,791 lines)
- **Config:** `Engine/Config/Render/Lighting/light_studio_config.json`
- **Namespace:** `engine::render::lighting`

### 5.1 Compact `64 B` `StudioLightRecord` Cache-Line ABI, Companion `16 B` `StudioLightSpectralMeta` & 12 Light Types

`LightStudio` separates human-ergonomic authoring (`StudioLightDesc` + fluent `LightBuilder`) from compact GPU/bridge transport (`StudioLightRecord`, exactly **`64 B`**, 16-byte aligned — two records per Apple Silicon 128 B cache line, `1,024` lights = `64 KiB`). Spectral illuminant metadata lives in an optional 1:1 **`16 B` companion `StudioLightSpectralMeta`** emitted alongside records by `buildStudioRecords(out, &outSpectralMeta)`, keeping `StudioLightRecord` strictly `64 B` with zero ABI bloat while bit `7` of `StudioLightFlags` (`kStudioFlagHasIlluminantSpd = 1u << 7`, tested via `unpackStudioLightHasIlluminantSpd(r)`) signals explicit SPD authoring.

```text
StudioLightRecord — 64 Bytes (alignas(16), 2 Records per 128B Apple Silicon Cache Line)
Offset  Size   Field                 Type        Exact Bit / Component Layout
------  -----  --------------------  ----------  -------------------------------------------------------------------
0x00    16 B   posRadiusCm           float4      xyz = world position (cm); w = influence radius cm (<=0 unbounded)
0x10    16 B   dirAndConeParam       float4      xyz = unit emission dir; w = cos(outerCone) [Spot] or tan(goboFov/2)
0x20    16 B   colorAndIntensity     float4      rgb = resolved linear tint (or BounceCard reflectance);
                                                 w = nits (area), candela (punctual), gain (SkyPortal), or -abs (NegFill)
0x30     8 B   channelMask           uint64_t    Full 64-bit Light Linking mask (receiver overlaps if (L & R) != 0)
0x38     4 B   typeFlagsAux          uint32_t    [0..3]   StudioLightType (0..11)
                                                 [4..7]   FlickerWaveform (0..5)
                                                 [8..15]  StudioLightFlags (8 bits; bit 7 = kStudioFlagHasIlluminantSpd)
                                                 [16..23] iesSlice (0xFF = none; 8-bit compact in record)
                                                 [24..31] goboSlice (0xFF = none; 8-bit compact in record)
0x3C     4 B   shapeExtentsPacked    uint32_t    [0..15]  FP16 extA (halfWidth / radius / tubeLen / cosInnerCone)
                                                 [16..31] FP16 extB (halfHeight / radius / tubeRadius / cosOuterCone)
Total = 64 B   (static_assert(sizeof(StudioLightRecord) == 64))

StudioLightSpectralMeta — 16 Bytes (alignas(16), Optional 1:1 Companion Table Entry)
Offset  Size   Field                 Type        Exact Component Layout
------  -----  --------------------  ----------  -------------------------------------------------------------------
0x00     4 B   colorIlluminantId     uint32_t    engine::color::IlluminantId mapped from preset or Kelvin range
0x04     1 B   studioPreset          uint8_t     StudioIlluminantPreset (0..6)
0x05     1 B   flags                 uint8_t     bit 0 = explicit preset authored, bit 1 = has UV component
0x06     2 B   reserved              uint16_t    0
0x08     4 B   nominalKelvin         float       Nominal CCT (K)
0x0C     4 B   tintDuv               float       CIE 1960 UCS green/magenta tint offset
Total = 16 B   (static_assert(sizeof(StudioLightSpectralMeta) == 16))
```

| `StudioLightType` | ID | Fluent Creator | Photometric Unit Canonicalization | `StudioLightRecord` `shapeExtentsPacked` |
| --- | ---: | --- | --- | --- |
| `Point` | `0` | `addPointLight(name)` | Candela (`isArea = false`) | `(halfW, halfH)` (unused) |
| `Spot` | `1` | `addSpotLight(name)` | Candela (`isArea = false`) | `(cos(innerCone), cos(outerCone))` |
| `Directional` | `2` | `addDirectionalLight(name)` | Candela/Lux (`isArea = false`, handled by PhysicalSky/VSM) | `(halfW, halfH)` |
| `RectArea` | `3` | `addRectLight(name)` | Nits (`isArea = true`, area $= W_m H_m$) | `(0.5 * widthCm, 0.5 * heightCm)` |
| `DiskArea` | `4` | `addDiskLight(name)` | Nits (`isArea = true`, area $= \pi R_m^2$) | `(radiusCm, radiusCm)` |
| `TubeArea` | `5` | `addTubeLight(name)` | Nits (`isArea = true`, area $= 2\pi R_m L_m + 4\pi R_m^2$) | `(length(B - A), radiusCm)` |
| `PolygonArea` | `6` | `addPolygonLight(name)` | Nits (`isArea = true`, fan triangulation area) | `(0.5 * widthCm, 0.5 * heightCm)` |
| `IesGoboFixture` | `7` | `addIesGoboFixture(name)` | Candela (`isArea = false`, peak multiplied by `64×64` IES LUT) | `(0.5 * widthCm, 0.5 * heightCm)` |
| `EmissiveMesh` | `8` | `addEmissiveMesh(name)` | Candela (`isArea = false` in record; emissive in ReSTIR/RC) | `(0.5 * widthCm, 0.5 * heightCm)` |
| `SkyPortal` | `9` | `addSkyPortal(name)` | `strength = max(skyPortalGain, 0)` × live sky radiance | `(0.5 * widthCm, 0.5 * heightCm)` |
| `BounceCard` | `10` | `addBounceCard(name)` | `color = reflectanceRgb`, `strength = photometricValue` (or auto `keyReferenceNits`) | `(0.5 * widthCm, 0.5 * heightCm)` |
| `NegativeFillFlag` | `11` | `addNegativeFillFlag(name)` | `strength = -clamp(negativeFillAbsorption, 0, 1)` | `(0.5 * widthCm, 0.5 * heightCm)` |

### 5.2 64-Bit Light Linking & Film-Set Gaffer Tools

#### 64-Bit Light Linking Channels (`LightStudio.hpp:44-52`)

Every light and every surface receiver (`AreaSurfaceQuery::channelMaskFlags.xy`) carries a **64-bit bitmask** (`uint64_t`), tested per light in one branchless GPU instruction (`((lightLo & recvLo) | (lightHi & recvHi)) != 0u`). Predefined studio channels occupy bits `0..7`, leaving bits `8..63` (**56 user channels**) for per-character, per-prop, or per-shot isolation:

| Constant | Bit Value | Studio Cinematography Role |
| --- | ---: | --- |
| `kLightChannelAll` | `0xFFFFFFFFFFFFFFFF` | Default universal illumination (affects every surface) |
| `kLightChannelDefault` | `1 << 0` (`0x01`) | Standard scene geometry |
| `kLightChannelHeroBody` | `1 << 1` (`0x02`) | Hero character skin, wardrobe, and groom |
| `kHeroEyeChannel` | `1 << 2` (`0x04`) | Corneal eye catchlights (zero spill onto skin/stone; verified exact `bgContrib == 0.0` in Suite 4A) |
| `kLightChannelHeroRim` | `1 << 3` (`0x08`) | Dedicated silhouette separation hair/shoulder rim lights |
| `kLightChannelEnvironment` | `1 << 4` (`0x10`) | Architecture, terrain, and background set dressing |
| `kLightChannelFoliage` | `1 << 5` (`0x20`) | Vegetation canopies and subsurface leaves |
| `kLightChannelVolumetrics` | `1 << 6` (`0x40`) | Fog, dust motes, and volumetric god-ray scattering |
| `kLightChannelTransmissive` | `1 << 7` (`0x80`) | Glass, water, crystals, and translucent textiles |

When `LightStudioConfig::enableLightLinking == false`, `exportToAreaLights()` forces every exported `AreaLightGpu` mask to `kLightChannelAll`, giving instant A/B verification of light-linking overrides.

#### Film-Set Gaffer Tools (Gated by `cfg_.enableGafferTools`)

1. **Negative-Fill Flag (`addNegativeFillFlag`):** Virtual black-velvet flop/duvetyne panel (`invisibleToCamera = true`, `castShadows = false`, default absorption `0.78`). Exports as a rectangular LTC polygon with `kAreaFlagNegativeFill` and `colorScale.w = -absorption`. In `evalAreaIesGoboLightsKernel`, its exact Lambertian cosine solid-angle form factor `diffForm` accumulates `negFillFactor += diffForm * absorption * win`, attenuating ambient bounce smoothly by `clamp(1.0 - negFillFactor, 0.0, 1.0)` — physically deepening chiaroscuro shadow ratios without creating negative HDR values or dark halos!
2. **Invisible-to-Camera Bounce Card (`addBounceCard`):** Virtual beadboard / unbleached muslin / warm gold reflector (`invisibleToCamera = true`, `castShadows = false`, default reflectance `0.85`). Exports as a rectangular LTC emitter with `color = reflectanceRgb`. If authored `photometricValue > 0`, it emits that exact luminance; if `0`, `exportToAreaLights()` automatically computes `keyReferenceNits = max(ambientNits * 2, 0.25 * max(keyArea/Dir strengths))` so bounce cards dynamically track live key-light intensity changes!
3. **Interior Sky Portal (`addSkyPortal`):** Placed across architectural windows/skylights (`invisibleToCamera = true`, `castShadows = false`, default `portalGain = 1.0`). `exportToAreaLights(lights, polys, skyPortalRadianceRgb)` multiplies live sky radiance (read from `PhysicalSkyAtmosphereEngine::iblShData()`) by the portal's linear tint and `portalGain`, channeling noise-free analytic LTC sky fill deep into interiors without noisy hemisphere Monte Carlo.

### 5.3 All 9 One-Click Cinematic Lighting Presets (`LightStudio::applyPreset`)

| `LightingPreset` Enum | Config String (`default_preset`) | Sky Configuration | Exposure (`EV100`) / Ambient | Authored Lights & Gaffer Rig |
| --- | --- | --- | ---: | --- |
| `GoldenHour` | `"golden_hour"` | Sun `7.5°` elev / `245°` az, `turb=1.6`, `ozone=1.15`, `overcast=0.08` | `12.2` / `8.0 nits` | `GoldenSun` (Dir, `14,000 lx`, `3400 K`) + `WarmGroundBounce` (BounceCard `220×140 cm`, `(0.92,0.76,0.56)`, `32 nits`) |
| `BlueHourOzone` | `"blue_hour_ozone"` | Sun `-4.0°` / `265°`, `ozone=1.45`, `turb=1.1`, Moon `28°` (`phase=0.35`) | `4.5` / `2.4 nits` | `CobaltTwilightSky` (SkyPortal `400×400 cm`, `9800 K`, `gain=1.25`) + `WarmWindowPractical` (Rect `85×120 cm`, `2400 K`, `1800 lm`) |
| `OvercastRainStorm` | `"overcast_rain_storm"` | Sun `32°` / `160°`, `overcast=0.92`, `turb=2.8` | `9.5` / `14.0 nits` | `StormCloudSoftbox` (Rect `500×500 cm`, `6900 K +0.004 Duv`, `65 nits`) + `DistantLightningFlash` (Point `45,000 lm`, `11500 K`, `kFlickerLightningBolt`) |
| `CandlelitInterior` | `"candlelit_interior"` | Sun `-28°`, `moonPhase=0` | `2.0` / `0.35 nits` | `TaperCandleKey` (Point `14 cd`, `1900 K`, `450 cm`, `CandleDraft`) + `HearthEmberGlow` (Disk `R=55 cm`, `2100 K`, `900 lm`, `CandleDraft`) + `NightMullionWindow` (SkyPortal `90×140 cm`, `8500 K`, `gain=0.45`) |
| `MoonlitHarbor` | `"moonlit_harbor"` | Sun `-32°`, Moon `46°` / `210°` (`phase=1.0`), `stars=1.0`, `aurora=0.35` | `-1.5` / `0.08 nits` | `FullMoonKey` (Dir `0.25 lx`, `7600 K`) + `PierGasLantern` (IES/Gobo `180 cd`, `2450 K`, `kFlickerGasMantle`) |
| `CaravaggioChiaroscuro` | `"caravaggio_chiaroscuro"` | Sun `-25°`, `moonPhase=0` | `5.5` / `1.2 nits` | `HighSideClerestoryKey` (Rect `75×105 cm`, `3200 K`, `6200 lm`, barn doors `0.42/0.42/0.28/0.28 rad`) + `TenebrismShadowFlag` (NegFill `180×220 cm`, `abs=0.88`) + `SubtleEyeCatchlight` (Spot `28 cd`, `4600 K`, `kHeroEyeChannel`) |
| `NoirStreetlampFog` | `"noir_streetlamp_fog"` | Sun `-22°`, Moon `22°` (`phase=0.4`), `turb=3.2` | `3.2` / `0.25 nits` | `AlleyStreetlamp` (IES/Gobo `2400 cd`, `2850 K -0.004 Duv`, gobo `0`, `58°` vol) + `WetSignageNeon` (Tube `100 cm`, `R=3.5 cm`, `850 nits`, cyan, `FluorescentBallast`) |
| `Studio3PointLookdev` | `"studio_3point_lookdev"` | Sun `45°`, `overcast=0.35` | `10.0` / `4.0 nits` | `KeySoftbox45` (Rect `130×100 cm`, `5400 K`, `9000 lm`) + `FillReflectorCard` (BounceCard `140×180 cm`, `(0.88,0.90,0.94)`, `38 nits`) + `HairShoulderRim` (Rect `90×60 cm`, `6400 K`, `5500 lm`, `HeroBody\|HeroRim`) |
| `NeutralWhiteFurnace` | `"neutral_white_furnace"` | Sun `90°`, `overcast=1.0` | `10.0` / `0.0 nits` | `WhiteFurnaceCanopy` (Rect `12000×12000 cm` at `z=80 cm`, `(1,1,1)`, `1.0 nits`, `twoSided=true`, no shadows — exact `1.0` BRDF energy conservation test) |

### 5.4 Four Multi-Backend Bridges (Single Authoring Source → Zero Drift)

Every light authored in `LightStudio` can export cleanly to **all four OrraMetal GPU lighting backends** in one call per backend (skipping disabled lights and `Directional` sun/moon which belong to `PhysicalSky` + `SoftCachedShadows`):

| Bridge Method | Output Struct & Size | Types Included | Exact Semantic Translation |
| --- | --- | --- | --- |
| `exportToAreaLights(lights, polyVerts, skyPortalRad)` | `AreaLightGpu` (`128 B`) + `simd_float4[]` | All except `Directional` (and gaffer tools if `!enableGafferTools`) | Full fidelity: LTC Rect/Disk/Tube/Polygon + 4-flap barn doors + 16-bit IES/Gobo/Emitter slices + 64-bit `channelMask` + `SkyPortal` live sky multiplication + `BounceCard` auto-key reflection + `NegativeFillFlag` negative `colorScale.w` |
| `exportToRestirLights(out)` | `RestirLight` (`32 B`) | All except `Directional`, `NegativeFillFlag` | Normalizes color into `RGBA8` (`normCol = col / maxC`), scales `intensity = candela * maxC`, maps `Spot`/`IesGobo` $\to$ `kRestirLightSpot`, area/portal/bounce/emissive $\to$ `kRestirLightEmissive`, oct16-packs direction + 16-bit `cosOuter`, computes `samplingPower = max(luma * intensity, 1e-6)` for Vose Alias Table |
| `exportToRadiancePrimitives(out)` | `RcPrimitive` (`64 B`) | All except `Directional`, `NegativeFillFlag` | Converts `TubeArea` $\to$ `kRcPrimCapsule`, `DiskArea`/`Point` $\to$ `kRcPrimSphere` (`min R = 8 cm`), others $\to$ `kRcPrimBox` (`halfZ = 4 cm`), tagged `kRcFlagEmissive \| kRcFlagDynamic` with `emissiveRough = (col * nits, 1.0)` |
| `exportToClusterLights(out)` | `ClusterLight` (`64 B`) | All except `Directional`, `NegativeFillFlag` | Defaults unbounded `influenceRadiusCm <= 0` to `1200 cm` (`12 m`) for froxel culling, maps `Spot`/`IesGobo` $\to$ `kClusterLightSpot`, `Point` $\to$ `kClusterLightPoint`, area/gaffer shapes $\to$ `kClusterLightAreaSphere` with `sphereRad = max(radiusCm, 0.25*(W+H))` |

### 5.5 Calibrated Spectral Illuminant SPDs, Prahl/Zijlstra Hemoglobin Calibration & `SpectralIlluminantPort`

`LightStudio.hpp` bridges direct lighting authoring with OrraMetal's 81-bin `[380, 780] nm` (`5 nm` step) spectral engine (`Engine/Color/SpectralEngine.hpp`), `SpectralOptics.h`, and `PhysicalFieldBus` Port 6 (`SpectralIlluminantPort`):

#### A. 7 Calibrated `StudioIlluminantPreset` SPDs (`kStudioIlluminantPresetCount = 7`)

Authored via `LightBuilder::illuminant(StudioIlluminantPreset)` (which sets `hasExplicitIlluminant = true`, `kStudioFlagHasIlluminantSpd`, and nominal CCT), every preset evaluates a unit-luminance-normalized ($\sum I(\lambda)\bar{y}(\lambda) = 1.0$) 81-bin spectrum via `evaluateStudioIlluminantSpd81(preset)` plus luminance-normalized CIE XYZ (`studioIlluminantWhiteXyz`) and non-negative Rec.709 linear RGB (`studioIlluminantLinearWhite`):

| `StudioIlluminantPreset` | ID | Token (`studioIlluminantPresetName`) | Mapped `engine::color::IlluminantId` | Nominal CCT | UV Flag | Physical Spectral Structure |
| --- | ---: | --- | --- | ---: | :---: | --- |
| `DaylightD65` | `0` | `"daylight_d65"` | `kIlluminantCieD65` | `6504 K` | Yes | Standard CIE D65 daylight SPD |
| `Tungsten2856K` | `1` | `"tungsten_2856k"` | `kIlluminantCieA` | `2856 K` | No | Standard CIE Illuminant A incandescent filament |
| `Candle1900K` | `2` | `"candle_1900k"` | `kIlluminantCandleFlame` | `1900 K` | No | `1900 K` soot blackbody + `516.5 nm` $C_2$ Swan band |
| `HighPressureSodium` | `3` | `"high_pressure_sodium"` | `kIlluminantSodiumVaporLpsHps` | `2100 K` | No | Narrow `589 nm` Na-D doublet + HPS broadening wings |
| `CoolWhiteLed` | `4` | `"cool_white_led"` | `kIlluminantWhiteLedPhosphor` | `5800 K` | Yes | `450 nm` InGaN blue pump + YAG:Ce yellow-green phosphor |
| `Moonlight` | `5` | `"moonlight"` | `kIlluminantPlanckBlackbody` | `7400 K` | No | Solar D65 $\times\,(0.55\,\text{regolith} + 0.45\,\text{Rayleigh})\times\text{UV cutoff}$ (`415 nm`) |
| `Bioluminescent` | `6` | `"bioluminescent"` | `kIlluminantPlanckBlackbody` | `9200 K` | No | Narrow `505 nm` ($\sigma=24\text{ nm}$) luciferin band + `472 nm` ($\sigma=16\text{ nm}$) shoulder |

When a light uses `.kelvin(K)` instead of `.illuminant(preset)`, `StudioLightDesc::toSpectralMeta()` automatically infers the nearest `IlluminantId` (`<= 2100 K` $\to$ `CandleFlame`, `<= 3100 K` $\to$ `CieA`, `<= 5400 K` $\to$ `CieD50`, `> 7200 K` $\to$ `PlanckBlackbody`, else `CieD65`) and sets the UV bit for `kelvin >= 5200 K`.

#### B. Prahl (1999) / Zijlstra (2000) Hemoglobin Soret Blue-Wing (`455–458 nm`) Calibration & CAT16 Metamerism

`StainAbsorption::standard()` (`LightStudio.hpp:280-309`) provides 81-bin `[380, 780] nm` (`5 nm` step) dimensionless optical absorption spectra for the three Bremmer hemoglobin populations (`oxygenated`, `methemoglobin`, `hemichrome`), explicitly modeling the published **Prahl (1999) / Zijlstra (2000) Soret-to-Q blue absorption wing (`455–458 nm`)** using Gaussian bands $G(\lambda;\mu,\sigma) = \exp(-\frac{1}{2}((\lambda-\mu)/\sigma)^2)$:
- **$\text{HbO}_2$ (`oxygenated`):** $0.018 + 2.40\,G(414, 22) + \mathbf{1.35\,G(458, 36)} + 0.85\,G(542, 16) + 0.95\,G(576, 13) + 0.35\,G(500, 32)$
- **$\text{met-Hb}$ (`methemoglobin`):** $0.065 + 2.20\,G(406, 24) + \mathbf{1.25\,G(455, 38)} + 0.68\,G(505, 32) + 0.52\,G(578, 24) + 0.42\,G(630, 22)$
- **Hemichrome (`hemichrome`):** $0.140 + 1.95\,G(412, 26) + \mathbf{1.15\,G(458, 40)} + 0.72\,G(536, 28) + 0.62\,G(570, 30) + 0.48\,G(640, 45)$

Each spectrum can be replaced independently in `LightStudioConfig` via optional 81-float JSON keys (`oxygenated_absorption_380_780_5nm`, `methemoglobin_absorption_380_780_5nm`, `hemichrome_absorption_380_780_5nm`). `evaluateIlluminantStainResponse` and `evaluateIlluminantSpeciesResponse` (also exposed on `LightStudio` as `stainResponse()` / `speciesResponse()` using `cfg_.stainAbsorption`) mix Bremmer hemoglobin fractions via reciprocal infinite-layer Kubelka–Munk ($K/S = k_{\text{tot}} / 0.16$, $R = \operatorname{clamp}(1 / (1 + K/S + \sqrt{(K/S)(K/S + 2)}),\, 0.01,\, 0.96)$), also supporting `CopperVerdigrisPatina` (`508 nm`), `OilThinFilmIridescence` (`SpectralOptics::evalAiryReflectanceWavelength`), `RedWineTannin` (`522 nm`), and arbitrary `LiquidSpeciesGpu` films. After integrating CIE 1931 XYZ under the active SPD, **CAT16 chromatic adaptation** (`engine::color::kAdaptationCat16`, preserving strictly positive cone responses even for narrow-band `589 nm` Sodium and `505 nm` Bioluminescent SPDs) produces `IlluminantStainResponse` (`linearRec709Rgb`, `adaptedD65Rgb`, `cieXyz`, `cieLabD65`, `chromaticityXy`, `luminanceY`, `metamerismDeltaE76`, `metamerismDeltaE2000`, `chromaShiftFromD65`).

#### C. Zero-Allocation `PhysicalFieldBus::SpectralIlluminantPort` Publishing

`LightStudio::publishToSpectralIlluminantPort(port, referenceWorldPosCm)` (and convenience wrapper `publishToPhysicalFieldBus(bus, referenceWorldPosCm)`) publishes active studio lights into `PhysicalFieldBus` Port 6 (`SpectralIlluminantPort`) with **0 heap allocations** (using a stack `std::array<SpectralIlluminantSample, kFieldBusMaxActiveIlluminants>` of size `32`):
- Skips disabled lights and `NegativeFillFlag` tools.
- Evaluates incident illuminance at `referenceWorldPosCm` (direct lux for `Directional`, inverse-square `cd / max(distM, 0.1)^2` for local/area lights). When more than `32` lights are active, evicts the dimmest slot so the `32` brightest local illuminants always survive.
- Propagates `kIlluminantFlagDirectional`, `kIlluminantFlagCastsShadows`, and `kIlluminantFlagHasUvComponent`, and automatically tags the single brightest sample with `kIlluminantFlagDominant` so downstream surface-stain and material shaders query live dominant illuminant SPDs directly from the bus.

---

## 6. Dynamic GPU Buffer Auto-Growth, Zero Hard Caps & Strict Config Schema

### 6.1 Zero-Hard-Cap Policy & Dynamic Metal Buffer Auto-Growth

Every buffer capacity in `AreaIesGoboLightsEngine`, `PhysicalSkyAtmosphereEngine`, `SoftCachedShadowsEngine`, and `LightStudio` follows OrraMetal's strict **no-hard-coded-cap** architecture:
1. **Initial Allocation from Mirrored Config JSON:** Every engine reads its starting capacities from strict `schema_version: 1` config JSONs (`max_lights`, `max_polygon_vertices`, `max_queries`, `max_casters`, `max_studio_lights`), accepting massive upward overrides up to hardware/ABI bounds (`max_lights <= 1,000,000`, `max_queries <= 16,777,216`, `max_studio_lights <= 1,000,000`, `vsm_physical_pages_x * y < 65,535` — the true `uint16_t` page-table index bound!).
2. **Automatic Doubling Reallocation on Spill (Zero Steady-State Allocs):** If a runtime batch ever exceeds the initial config capacity, the Metal driver automatically grows the `MTLResourceStorageModeShared` buffer to `max(required, currentCap * 2u)` before `memcpy`:
   - `AreaIesGoboLightsEngine::uploadLights`: auto-grows `lightsBuf_` (`lightCap_`) and `polyVertsBuf_` (`polyVertCap_`).
   - `AreaIesGoboLightsEngine::ensureQueryCapacity`: atomically grows `queryBuf_`, `resultBuf_`, `volQueryBuf_`, and `volResultBuf_` (`queryCap_`).
   - `PhysicalSkyAtmosphereEngine::encodeSampleQueries`: auto-grows `queryBuf_` and `resultBuf_` (`maxQueries_`).
   - `SoftCachedShadowsEngine::uploadCasters` & `encodeEvaluateShadows`: auto-grows `castersBuf_` (`casterCap_`) and `queryBuf_`/`resultBuf_` (`queryCap_`).
   - `LightStudio::setMaxStudioLights(n)`: dynamically lifts `cfg_.maxStudioLights` at runtime (`>= 1`).
   - *Important Lifetime Note:* Never trigger auto-growth while an in-flight `MTLCommandBuffer` is still reading the previous `MTLBuffer` unless using ARC-retained buffers (Metal retains the old `MTLBuffer` inside the active command buffer automatically under ARC, so replacing `lightsBuf_ = grown` is memory-safe even between queued frames!).

### 6.2 Complete Mirrored Strict Configuration Tables (All 4 JSON Files)

Every loader enforces `r.requireSchemaVersion(1u)` and `r.finishStrict()`, rejecting unknown keys (`ConfigErrorCode::UnknownKey`), missing keys, wrong types, or out-of-range values (`ConfigErrorCode::RangeViolation`) with exact file/key diagnostics.

#### A. `Engine/Config/Render/Lighting/area_ies_gobo_lights_config.json` (`AreaIesGoboLightsConfig`)

| JSON Key | C++ Field | Valid Bounds | JSON Default | C++ Default | Notes |
| --- | --- | --- | ---: | ---: | --- |
| `schema_version` | — | `1` | `1` | `1` | Strict schema check |
| `max_lights` | `maxLights` | `[1, 1000000]` | `256` | `256` | Auto-grows on `uploadLights` |
| `max_polygon_vertices` | `maxPolygonVertices` | `[8, 16777216]` | `2048` | `2048` | Auto-grows; 24-bit offset supports 16.7M |
| `max_queries` | `maxQueries` | `[16, 16777216]` | `4096` | `4096` | Auto-grows on batch/volumetric encode |
| `max_ies_profiles` | `maxIesProfiles` | `[1, 2048]` | `16` | `16` | `2DArray` slices (`8 KiB` each @ `64²`) |
| `max_gobo_masks` | `maxGoboMasks` | `[1, 2048]` | `16` | `16` | `2DArray` slices (`64 KiB` each @ `128²`) |
| `max_emitter_textures` | `maxEmitterTextures` | `[1, 2048]` | `8` | `8` | `2DArray` slices (`64 KiB` each @ `128²`) |
| `ltc_lut_width` | `ltcLutWidth` | `[16, 1024]` | `64` | `64` | Roughness axis (`64×32×2×8B = 32 KiB`) |
| `ltc_lut_height` | `ltcLutHeight` | `[16, 1024]` | `32` | `32` | `sqrt(1 - N·V)` axis |
| `ies_lut_dim` | `iesLutDim` | `[16, 2048]` | `64` | `64` | Square `R16Float` polar LUT |
| `gobo_tex_dim` | `goboTexDim` | `[16, 4096]` | `128` | `128` | Used for both Gobo and Emitter arrays |
| `volumetric_raymarch_steps` | `volumetricRaymarchSteps` | `[1, 1024]` | `32` | `32` | Shader floors to `max(steps, 4u)` |
| `enable_barn_doors` | `enableBarnDoors` | `bool` | `true` | `true` | Sets `kAreaEvalBarnDoors` bit |
| `enable_textured_emitters` | `enableTexturedEmitters` | `bool` | `true` | `true` | Sets `kAreaEvalTexturedEmitters` bit |
| `enable_volumetric_gobos` | `enableVolumetricGobos` | `bool` | `true` | `true` | Sets `kAreaEvalVolumetricGobos` bit |

#### B. `Engine/Config/Render/Lighting/physical_sky_atmosphere_config.json` (`PhysicalSkyAtmosphereConfig`)

| JSON Key | C++ Field | Valid Bounds | JSON Default | C++ Default | Notes |
| --- | --- | --- | ---: | ---: | --- |
| `schema_version` | — | `1` | `1` | `1` | Strict schema check |
| `transmittance_width` | `transmittanceWidth` | `[16, 4096]` | `256` | `256` | `cosZenith` axis |
| `transmittance_height` | `transmittanceHeight` | `[16, 2048]` | `64` | `64` | Altitude axis |
| `multi_scatter_dim` | `multiScatterDim` | `[8, 512]` | `32` | `32` | `32×32` TGs × 32 SIMD lanes |
| `sky_view_width` | `skyViewWidth` | `[32, 4096]` | `192` | `192` | Azimuth `[0..2π]` |
| `sky_view_height` | `skyViewHeight` | `[16, 2048]` | `108` | `108` | Non-linear horizon-dense elevation |
| `aerial_froxel_dim` | `aerialFroxelDim` | `[4, 256]` | `32` | `32` | `32³` 3D froxel LUT |
| `ibl_cube_dim` | `iblCubeDim` | `[16, 2048]` | `64` | `64` | Base cubemap face resolution |
| `ibl_mip_count` | `iblMipCount` | `[1, 12]` | `6` | `6` | Clamped to `log2(iblCubeDim) + 1` |
| `sky_raymarch_steps` | `skyRaymarchSteps` | `[4, 512]` | **`24`** | **`32`** | **Delta D2** (see Section 9); shader floor `16` |
| `multi_scatter_dirs` | `multiScatterDirs` | `[4, 512]` | `32` | `32` | Shader floor `8`; 32 = 1 pass/SIMD lane |
| `max_queries` | `maxQueries` | `[16, 16777216]` | `1024` | `1024` | Auto-grows on `encodeSampleQueries` |
| `aerial_max_distance_km` | `aerialMaxDistanceKm` | `[0.1, 10000.0]` | `32.0` | `32.0` | Quadratic depth slice span |
| `default_ozone_multiplier` | `defaultOzoneMultiplier` | `[0.0, 64.0]` | `1.0` | `1.0` | Advisory default; `toUniforms` clamps `[0..4]` |
| `default_mie_turbidity` | `defaultMieTurbidity` | `[0.0, 100.0]` | `1.0` | `1.0` | Advisory default; `toUniforms` clamps `[0.1..15]` |
| `enable_multi_scattering` | `enableMultiScattering` | `bool` | `true` | `true` | Sets `kSkyFlagMultiScattering` |
| `enable_live_ibl` | `enableLiveIbl` | `bool` | `true` | `true` | Gates GGX cubemap + L2 SH passes |

#### C. `Engine/Config/Render/Lighting/soft_cached_shadows_config.json` (`SoftCachedShadowsConfig`)

| JSON Key | C++ Field | Valid Bounds | JSON Default | C++ Default | Notes |
| --- | --- | --- | ---: | ---: | --- |
| `schema_version` | — | `1` | `1` | `1` | Strict schema check |
| `vsm_virtual_pages_dim` | `vsmVirtualPagesDim` | `[1, 256]` | `32` | `32` | `32×32 = 1,024` virtual pages (`8 KiB`) |
| `vsm_page_texel_dim` | `vsmPageTexelDim` | `[16, 512]` | `128` | `128` | `32×128 = 4,096²` effective VSM |
| `vsm_physical_pages_x` | `vsmPhysicalPagesX` | `[1, 128]` | `8` | `8` | Cross-checked: `x * y < 65,535` |
| `vsm_physical_pages_y` | `vsmPhysicalPagesY` | `[1, 128]` | `8` | `8` | `8×8 = 64` physical pages (`4.0 MiB`) |
| `pcss_blocker_samples` | `pcssBlockerSamples` | `[1, 256]` | `16` | `16` | Shader floor `4u` |
| `pcss_pcf_samples` | `pcssPcfSamples` | `[1, 256]` | `24` | `24` | Shader floor `4u` |
| `pcss_light_size_uv` | `pcssLightSizeUv` | `[0.0001, 2.0]` | `0.045` | `0.045` | Angular/area light radius in shadow UV |
| `pcss_depth_bias` | `pcssDepthBias` | `[0.000001, 0.1]` | `0.0015` | `0.0015` | Default bias if query `w <= 0` |
| `transmissive_map_dim` | `transmissiveMapDim` | `[16, 4096]` | `256` | `256` | `256² RGBA16F = 512 KiB` |
| `fom_map_dim` | `fomMapDim` | `[16, 4096]` | `256` | `256` | `2 × 256² RGBA16F = 1.0 MiB` |
| `fom_harmonics` | `fomHarmonics` | `[2, 4]` | `4` | `4` | Kernel always projects 4 Fejér harmonics |
| `max_casters` | `maxCasters` | `[1, 1000000]` | `256` | `256` | Auto-grows on `uploadCasters` |
| `max_queries` | `maxQueries` | `[16, 16777216]` | `4096` | `4096` | Auto-grows on `encodeEvaluateShadows` |
| `enable_static_page_cache` | `enableStaticPageCache` | `bool` | `true` | `true` | `false` forces static page redraws |
| `enable_colored_transmissive` | `enableColoredTransmissive` | `bool` | `true` | `true` | Gates `shadowBuildTransmissiveMapKernel` |
| `enable_fom_hair_shadows` | `enableFomHairShadows` | `bool` | `true` | `true` | Gates both FOM build & `pcssShadowKernel` eval |

#### D. `Engine/Config/Render/Lighting/light_studio_config.json` (`LightStudioConfig`)

| JSON Key | C++ Field | Valid Bounds | JSON Default | C++ Default | Notes |
| --- | --- | --- | ---: | ---: | --- |
| `schema_version` | — | `1` | `1` | `1` | Strict schema check |
| `max_studio_lights` | `maxStudioLights` | `[1, 1000000]` | `1024` | `1024` | Overridable at runtime via `setMaxStudioLights` |
| `default_exposure_ev100` | `defaultExposureEv100` | `[-20.0, 32.0]` | `12.0` | `12.0` | Initial camera exposure |
| `default_ambient_nits` | `defaultAmbientNits` | `[0.0, 10000000.0]` | `1.5` | `1.5` | Initial ambient luminance |
| `default_bounce_card_reflectance` | `defaultBounceCardReflectance` | `[0.01, 1.0]` | `0.85` | `0.85` | Seeded by `LightStudio::addBounceCard` |
| `default_negative_fill_absorption` | `defaultNegativeFillAbsorption` | `[0.01, 1.0]` | `0.78` | `0.78` | Seeded by `LightStudio::addNegativeFillFlag` |
| `default_sky_portal_gain` | `defaultSkyPortalGain` | `[0.0, 1000.0]` | `1.0` | `1.0` | Seeded by `LightStudio::addSkyPortal` |
| `default_preset` | `defaultPreset` | One of 9 snake_case names | `"studio_3point_lookdev"` | `Studio3PointLookdev` | Validated by `parseLightingPresetName` |
| `enable_light_linking` | `enableLightLinking` | `bool` | `true` | `true` | `false` forces `kLightChannelAll` on export |
| `enable_gaffer_tools` | `enableGafferTools` | `bool` | `true` | `true` | `false` strips Portal/Bounce/NegFill on export |
| `oxygenated_absorption_380_780_5nm` | `stainAbsorption.oxygenated` | Optional `float[81]` `>= 0` | *(omitted)* | `StainAbsorption::standard()` | Optional per-stock override for 81-bin $\text{HbO}_2$ absorption (`[380..780] nm`) |
| `methemoglobin_absorption_380_780_5nm` | `stainAbsorption.methemoglobin` | Optional `float[81]` `>= 0` | *(omitted)* | `StainAbsorption::standard()` | Optional per-stock override for 81-bin $\text{met-Hb}$ absorption (`[380..780] nm`) |
| `hemichrome_absorption_380_780_5nm` | `stainAbsorption.hemichrome` | Optional `float[81]` `>= 0` | *(omitted)* | `StainAbsorption::standard()` | Optional per-stock override for 81-bin hemichrome absorption (`[380..780] nm`) |

---

## 7. Apple M5 Max Roofline, Exact VRAM Budget & Scorecard vs. UE 5.9

### 7.1 Exact Byte-Level VRAM Breakdown (`8.10 MiB` Total)

| Subsystem & Allocation | Exact Formula | Exact Bytes | MiB | Share |
| --- | --- | ---: | ---: | ---: |
| **1. `AreaIesGoboLightsEngine`** | | **`1,802,240`** | **`1.72`** | **21.2%** |
| — Shared LTC LUT (`ltcMatTex_` + `ltcAmpTex_`) | `2 × 64 × 32 × 8 B` (`RGBA16F`) | `32,768` | `0.03` | `0.4%` |
| — IES Polar LUT Array (`iesArrayTex_`) | `16 × 64 × 64 × 2 B` (`R16F`) | `131,072` | `0.13` | `1.5%` |
| — Gobo Mask Array (`goboArrayTex_`) | `16 × 128 × 128 × 4 B` (`RGBA8`) | `1,048,576` | `1.00` | `12.4%` |
| — Emitter Texture Array (`emitterArrayTex_`) | `8 × 128 × 128 × 4 B` (`RGBA8`) | `524,288` | `0.50` | `6.2%` |
| — Lights + Polygon Vertices (`lightsBuf_`, `polyVertsBuf_`) | `256 × 128 B + 2,048 × 16 B` | `65,536` | `0.06` | `0.8%` |
| **2. `PhysicalSkyAtmosphereEngine`** | | **`829,536`** | **`0.79`** | **9.8%** |
| — `transLutTex_` (`256 × 64 RGBA16F`) | `16,384 × 8 B` | `131,072` | `0.13` | `1.5%` |
| — `multiScatterLutTex_` (`32 × 32 RGBA16F`) | `1,024 × 8 B` | `8,192` | `0.01` | `0.1%` |
| — `skyViewLutTex_` (`192 × 108 RGBA16F`) | `20,736 × 8 B` | `165,888` | `0.16` | `2.0%` |
| — `aerialLutTex_` (`32 × 32 × 32 RGBA16F`) | `32,768 × 8 B` | `262,144` | `0.25` | `3.1%` |
| — `iblCubeTex_` (`64²..2² × 6 faces RGBA16F`) | `5,460 × 6 × 8 B` | `262,080` | `0.25` | `3.1%` |
| — `shBuf_` (`SkyIblShData`) | `9 × 16 B + 16 B` | `160` | `0.00` | `0.0%` |
| **3. `SoftCachedShadowsEngine`** | | **`5,791,744`** | **`5.52`** | **68.2%** |
| — `vsmPhysicalPoolTex_` (`1024 × 1024 R32F`) | `(8×128) × (8×128) × 4 B` | `4,194,304` | `4.00` | `49.4%` |
| — `transmissiveTex_` (`256 × 256 RGBA16F`) | `65,536 × 8 B` | `524,288` | `0.50` | `6.2%` |
| — `fomTex0_` + `fomTex1_` (`2 × 256 × 256 RGBA16F`) | `2 × 65,536 × 8 B` | `1,048,576` | `1.00` | `12.4%` |
| — `pageTableBuf_` + `castersBuf_` | `1,024 × 8 B + 256 × 64 B` | `24,576` | `0.02` | `0.3%` |
| **4. `LightStudio` Record Table** | `1,024 × 64 B` (`StudioLightRecord`) | **`65,536`** | **`0.06`** | **0.8%** |
| **TOTAL `LightStudio` Suite (`vramBytes`)** | Sum of 1 + 2 + 3 + 4 | **`8,489,056`** | **`8.10`** | **100.0%** |
| *UE 5.9 1440p Reference (VSM 256 + Sky/IBL 16 + Area/Hair 32)* | Reference baseline (`LightStudioTest.mm:1345`) | `318,767,104` | `304.00` | **`37.55×` larger** |
| *UE 5.9 4K Reference* | Reference baseline (`LightStudioTest.mm:1346`) | `469,762,048` | `448.00` | **`55.34×` larger** |

*(Note on Transient Shared Query Buffers: `AreaIesGoboLightsEngine` also allocates `768 KiB` for batch query/result buffers at default `max_queries=4096`, `PhysicalSkyAtmosphereEngine` allocates `48 KiB` at `max_queries=1024`, and `SoftCachedShadowsEngine` allocates `258 KiB` for `queryBuf_`, `resultBuf_`, and `dirtyJobsBuf_`. Even including all CPU/GPU test-query staging buffers, total UMA footprint remains `< 9.15 MiB`.)*

### 7.2 Apple M5 Max Latency & VRAM Roofline Charts (`xychart-beta`)

All GPU benchmarks in `LightStudioTest.mm` batch `8` dispatches per command buffer across `20` measured iterations after `6` warmup batches so Apple M5 Max stays locked in its active rendering P-state without idle DVFS skew, measuring exact `cmd.GPUEndTime - cmd.GPUStartTime` divided by `8`:

```mermaid
xychart-beta
    title "LightStudio Suite Apple M5 Max GPU p50 Latency (us) vs UE 5.9 Reference"
    x-axis ["SoftShadows (PCSS+VSM+FOM)", "AreaIesGobo (1024x12)", "Sky+IBL (TOD)", "Sky+IBL (Full 4-LUT)", "OrraMetal Total (TOD)", "UE 5.9 Ref (2800 us)"]
    y-axis "GPU Latency (microseconds)" 0 --> 3000
    bar [18.3, 69.0, 99.7, 111.7, 187.0, 2800.0]
```

```mermaid
xychart-beta
    title "Complete Lighting, Sky & Shadows VRAM Footprint (MiB) — 37.6x to 55.3x Lower than UE 5.9"
    x-axis ["LightStudio Table", "PhysicalSky+IBL", "AreaIesGobo", "SoftShadows VSM+FOM", "OrraMetal Total", "UE 5.9 1440p", "UE 5.9 4K"]
    y-axis "VRAM Footprint (MiB)" 0 --> 460
    bar [0.06, 0.79, 1.72, 5.52, 8.10, 304.0, 448.0]
```

| Subsystem Benchmark Workload (Apple M5 Max) | GPU p50 Latency | Core VRAM | Key Efficiency Driver |
| --- | ---: | ---: | --- |
| `PhysicalSkyAtmosphere` (Full 4-LUT + Live GGX IBL + L2 SH) | **`111.7 µs`** (`< 150 µs` gate) | `0.79 MiB` | SIMD-group `simd_sum` multi-scatter (`32` lanes/texel) + single-pass Z prefix-scan aerial LUT (`8×` fewer steps) + zero-copy cube mip views |
| `PhysicalSkyAtmosphere` (TOD-only: SkyView + Aerial + Live IBL + L2 SH) | **`~99.7 µs`** (`rebuildAtmosphereProfile = false`) | `0.79 MiB` | Skips `Transmittance` & `MultiScatter` LUTs when only sun/moon/aurora moves |
| `SoftCachedShadows` (`1,024` full PCSS + VSM + Beer-Lambert + 4H Fejér FOM queries) | **`18.3 µs`** | `5.52 MiB` | `8 KiB` L1-resident page table (`8 B/entry`) + `staticRedraws = 0` on dynamic motion + branchless VSM lookup |
| `AreaIesGoboLights` (`1,024` queries × `12` mixed Rect/Disk/Tube/IES/Gobo lights) | **`~69.0 µs`** | `1.72 MiB` | `32 KiB` L1/SLC-resident LTC LUT (`1` lookup per shading point across all lights) |
| **Combined `LightStudio` Per-Frame Total (TOD Sky + Area + Shadows)** | **`0.187 ms`** (`~15×` faster than UE 5.9 `~2.80 ms`) | **`8.10 MiB`** | **`37.6×`** smaller than UE 5.9 1440p (`304 MiB`), **`55.3×`** smaller than UE 5.9 4K (`448 MiB`) |

---

## 8. Complete C++ & Metal API, Shader Kernel & Binding Reference Matrix

### 8.1 Metal Compute Kernels & Exact Resource Binding Slots

All `13` compute kernels compile cleanly under `MTLMathModeSafe` + `MTLMathFloatingPointFunctionsFast` with zero warnings (`-Werror`):

| Metal File | Kernel Function | Threadgroup Size | Buffer Bindings (`[[buffer(N)]]`) | Texture Bindings (`[[texture(N)]]`) |
| --- | --- | --- | --- | --- |
| `AreaIesGoboLights.metal` | `evalAreaIesGoboLightsKernel` | `(64, 1, 1)` | `0`: `AreaEvalUniforms` (bytes) · `1`: `lightsBuf_` · `2`: `polyVertsBuf_` · `3`: `queryBuf_` · `4`: `resultBuf_` | `0`: `ltcMatTex_` · `1`: `ltcAmpTex_` · `2`: `iesArrayTex_` · `3`: `goboArrayTex_` · `4`: `emitterArrayTex_` |
| `AreaIesGoboLights.metal` | `evalVolumetricGoboRaysKernel` | `(64, 1, 1)` | `0`: `AreaEvalUniforms` (bytes) · `1`: `lightsBuf_` · `2`: `volQueryBuf_` · `3`: `volResultBuf_` | `0`: `iesArrayTex_` · `1`: `goboArrayTex_` |
| `PhysicalSkyAtmosphere.metal` | `skyTransmittanceLutKernel` | `(8, 8, 1)` | `0`: `SkyAtmosphereUniforms` (bytes) | `0`: `transLutTex_` (`write`) |
| `PhysicalSkyAtmosphere.metal` | `skyMultiScatteringLutKernel` | `(32, 1, 1)` (1 TG/texel) | `0`: `SkyAtmosphereUniforms` (bytes) | `0`: `transLutTex_` (`sample`) · `1`: `multiScatterLutTex_` (`write`) |
| `PhysicalSkyAtmosphere.metal` | `skyViewLutKernel` | `(8, 8, 1)` | `0`: `SkyAtmosphereUniforms` (bytes) | `0`: `transLutTex_` · `1`: `multiScatterLutTex_` · `2`: `skyViewLutTex_` (`write`) |
| `PhysicalSkyAtmosphere.metal` | `skyAerialPerspectiveLutKernel` | `(8, 8, 1)` (loops Z) | `0`: `SkyAtmosphereUniforms` (bytes) | `0`: `transLutTex_` · `1`: `multiScatterLutTex_` · `2`: `aerialLutTex_` (`write`) |
| `PhysicalSkyAtmosphere.metal` | `skyPrefilterIblKernel` | `(min(dim,8), min(dim,8), 1)` | `0`: `SkyAtmosphereUniforms` · `1`: `mipMeta` (`float4(dim, rough, m, 0)`) | `0`: `skyViewLutTex_` · `1`: `iblMipViews_[m]` (`2DArray write`) |
| `PhysicalSkyAtmosphere.metal` | `skyComputeShKernel` | `(32, 1, 1)` (1 TG total) | `0`: `SkyAtmosphereUniforms` · `1`: `shBuf_` (`SkyIblShData`) | `0`: `transLutTex_` · `1`: `skyViewLutTex_` |
| `PhysicalSkyAtmosphere.metal` | `skyEvalQueryBatchKernel` | `(64, 1, 1)` | `0`: `SkyAtmosphereUniforms` · `1`: `count` (`uint32_t`) · `2`: `queryBuf_` · `3`: `resultBuf_` | `0`: `transLutTex_` · `1`: `skyViewLutTex_` |
| `SoftCachedShadows.metal` | `shadowRenderVsmPagesKernel` | `(8, 8, 1)` (Z = `jobCount`) | `0`: `ShadowUniforms` · `1`: `dirtyJobsBuf_` (offset `0` or `maxJobs*16`) · `2`: `castersBuf_` | `0`: `vsmPhysicalPoolTex_` (`read_write`) |
| `SoftCachedShadows.metal` | `shadowBuildTransmissiveMapKernel` | `(8, 8, 1)` | `0`: `ShadowUniforms` · `1`: `castersBuf_` | `0`: `transmissiveTex_` (`write`) |
| `SoftCachedShadows.metal` | `shadowBuildFomKernel` | `(8, 8, 1)` | `0`: `ShadowUniforms` · `1`: `castersBuf_` | `0`: `fomTex0_` (`write`) · `1`: `fomTex1_` (`write`) |
| `SoftCachedShadows.metal` | `pcssShadowKernel` | `(64, 1, 1)` | `0`: `ShadowUniforms` · `1`: `pageTableBuf_` · `2`: `queryBuf_` · `3`: `resultBuf_` | `0`: `vsmPhysicalPoolTex_` (`read`) · `1`: `transmissiveTex_` · `2`: `fomTex0_` · `3`: `fomTex1_` |

### 8.2 Complete C++ Public Functions, Builders & Accessors

| Subsystem | Function / Method | Signature Summary & Return Semantics |
| --- | --- | --- |
| `AreaIesGoboLights` | `buildLtcLutTables` | `(w=64, h=32) -> LtcLutTables` (128-sample GGX VNDF fit into FP16 `matRgba16f` + `ampRgba16f`, `32 KiB`) |
| `AreaIesGoboLights` | `parseIesLm63` | `(string_view) -> fx::Result<IesProfile, IesParseError>` (LM-63-1995/2002/2019, Type-C symmetry, flux integration) |
| `AreaIesGoboLights` | `buildProceduralGoboRgba8` | `(ProceduralGoboPattern, dim=128) -> vector<uint8_t>` (`VenetianBlinds`, `StainedGlassRose`, `FoliageCanopy`, `LeadedMullions`) |
| `AreaIesGoboLights` | `areaKelvinDuvToLinearRgb` | `(kelvin [1800..15000], duv [-0.05..0.05]) -> AreaF3` (luminance-normalized `Y == 1.0`) |
| `AreaIesGoboLights` | `areaEvalFlickerWaveform` | `(waveform [0..5], timeSec, seed) -> float` (CPU/Metal bit-identical) |
| `AreaIesGoboLights` | `photometric*` helpers | `LumensToCandelaIsotropic`, `LumensToNitsArea`, `LuxToCandela`, `Ev100ToNits`, `Ev100ToLux` |
| `AreaIesGoboLights` | `AreaIesGoboLightsEngine` | `initialize`, `uploadIesProfile`, `uploadGoboRgba8`, `uploadEmitterTextureRgba8`, `uploadLights`, `encodeEvaluateBatch`, `encodeVolumetricGoboRays`, `shadeResults`, `volumetricResults`, `ltcLutBytes`, `vramBytes`, `ltcMatTexture`, `ltcAmpTexture` |
| `PhysicalSkyAtmosphere` | `skyComputeSolarEphemeris` | `(latDeg, dayOfYear, solarHour) -> CelestialAngles {elevationRad, azimuthRad, directionZUp}` |
| `PhysicalSkyAtmosphere` | `skyLunarPhaseFactor` | `(moonPhase01) -> float` (physical opposition surge curve) |
| `PhysicalSkyAtmosphere` | `SkyAtmosphereState::toUniforms` | `(cfg) -> SkyAtmosphereUniforms` (256 B packed + auto-ranging FP16 `lutRadianceScale`) |
| `PhysicalSkyAtmosphere` | `PhysicalSkyAtmosphereEngine` | `initialize`, `encodeUpdate(cmd, state, rebuildAtmosphereProfile, updateIbl)`, `encodeSampleQueries`, `iblShData`, `sampleResults`, `transmittanceLut`, `multiScatteringLut`, `skyViewLut`, `aerialPerspectiveLut`, `iblCubemap`, `lastUniforms`, `coreLutBytes`, `iblBytes`, `vramBytes` |
| `SoftCachedShadows` | `VsmPageCache` | `initialize`, `beginFrame`, `requestUvRegion`, `invalidateStaticUvBounds`, `invalidateAllStatic`, `markDynamicUvBounds`, `buildDirtyJobs`, `pageTable`, `staticDirtyJobs`, `dynamicDirtyJobs`, `lastStats`, `pageTableBytes` |
| `SoftCachedShadows` | Caster Builders | `makeOpaqueBoxCaster`, `makeTransmissiveGlassCaster`, `makeFomVolumeSlabCaster` |
| `SoftCachedShadows` | `SoftCachedShadowsEngine` | `initialize`, `pageCache`, `uploadCasters`, `encodeUpdateShadowMaps(cmd, updateTrans, updateFom)`, `encodeEvaluateShadows(cmd, queries, isPersp, nearDepth)`, `shadowResults`, `vramBytes`, `vsmPhysicalPoolTexture`, `transmissiveTexture`, `fomTexture0`, `fomTexture1` |
| `LightStudio` | `LightStudio` & Spectral SPDs | `applyPreset`, `lightingPresetName`, `parseLightingPresetName`, 12 `add*Light/Tool` fluent builders, `addDescriptor`, `get`, `setMaxStudioLights`, `buildStudioRecords(out, &meta)`, `publishToSpectralIlluminantPort`, `publishToPhysicalFieldBus`, `stainResponse`, `speciesResponse`, `evaluateStudioIlluminantSpd81`, `evaluateIlluminantStainResponse`, `evaluateIlluminantSpeciesResponse`, `exportToAreaLights`, `exportToRestirLights`, `exportToRadiancePrimitives`, `exportToClusterLights` |

---

## 9. Live Header-vs-Config, Shader Parity Audit & Apple M5 Max Verification Scorecard

### 9.1 Verified Subtle Discrepancies Observed Across Live Headers, Shaders & Configs

Every manual in OrraMetal undergoes a line-by-line cross-file parity audit. The following **10 subtle header-vs-config / shader behaviors** exist on disk and must be understood by engine integrators:

| ID | Files & Exact Lines | Discrepancy / Subtlety Observed | Practical Impact & Guidance |
| --- | --- | --- | --- |
| **L-D1** | `AreaIesGoboLights.h:130` vs `AreaIesGoboLights.metal:183-184` & `LightStudio.hpp:1653` | Header comment on `AreaLightGpu::meta.z` reads `polyOffset \| (polyCount << 16)`, whereas runtime packing (`LightStudio.hpp:1653`) and Metal decoding (`AreaIesGoboLights.metal:183-184`) use a **24/8 split**: `(polyOff & 0xFFFFFFu) \| ((polyCnt & 0xFFu) << 24u)`. | **Always pack `polyCount` at bit 24** (`<< 24u`), not bit 16! This gives `16,777,215` max polygon vertices matching `max_polygon_vertices` config. |
| **L-D2** | `PhysicalSkyAtmosphere.hpp:33` vs `physical_sky_atmosphere_config.json:11` | C++ struct default is `skyRaymarchSteps = 32u`, while shipped JSON sets `"sky_raymarch_steps": 24`. | Always load via `PhysicalSkyAtmosphereConfig::loadDefaultConfig(reg)` to match the benchmarked `24`-step M5 Max profile (`111.7 µs`). |
| **L-D3** | `PhysicalSkyAtmosphere.hpp:55-56` vs `PhysicalSkyAtmosphere.metal:305,402` | Config accepts `sky_raymarch_steps >= 4` and `multi_scatter_dirs >= 4`, but Metal clamps to `max(steps, 16u)` in `skyViewLutKernel` and `max(numDirs, 8u)` in `skyMultiScatteringLutKernel`. | Setting steps below `16` or multi-scatter dirs below `8` in JSON will silently floor to `16` / `8` on GPU. |
| **L-D4** | `PhysicalSkyAtmosphere.hpp:37-38,59-60` vs `toUniforms():155,172` | `PhysicalSkyAtmosphereConfig` loads `defaultOzoneMultiplier` (`[0..64]`) and `defaultMieTurbidity` (`[0..100]`), but `SkyAtmosphereState::toUniforms(cfg)` reads `state.ozoneMultiplier` (clamped `[0..4]`) and `state.mieTurbidity` (post-overcast `turb` clamped `[0.1..15]`) rather than `cfg.default*`. | Initialize `SkyAtmosphereState::ozoneMultiplier` and `mieTurbidity` explicitly from `cfg` at world setup, staying inside `[0..4]` and `[0.1..15]`. |
| **L-D5** | `AreaIesGoboLights.hpp:60` vs `AreaIesGoboLights.metal:443` | Config allows `volumetric_raymarch_steps` in `[1..1024]`, whereas `evalVolumetricGoboRaysKernel` floors `steps = max(..., 4u)`. | Effective minimum volumetric raymarch step count is `4`. |
| **L-D6** | `SoftCachedShadows.hpp:51-52,57` vs `SoftCachedShadows.metal:275-276,225-235` | Config allows `pcss_blocker_samples` / `pcss_pcf_samples >= 1` and `fom_harmonics` in `[2..4]`, whereas `pcssShadowKernel` floors both sample counts at `4u` and `shadowBuildFomKernel` / `shadowEvaluateFejerFomTransmittance()` always compute all `4` Fejér harmonics. | Effective PCSS minimums are `4/4`; FOM always runs full 4-harmonic Fejér precision regardless of setting `fom_harmonics` to `2` or `3`. |
| **L-D7** | `SoftCachedShadows.hpp:523` vs `SoftCachedShadows.metal:322` | `cfg_.enableColoredTransmissive == false` skips `shadowBuildTransmissiveMapKernel`, whereas `pcssShadowKernel` checks only `q.meta.z & 2u` (unlike FOM which also checks `u.modeParams.w`). | When disabling `enable_colored_transmissive`, keep bit `1` cleared in `ShadowReceiverQuery::meta.z` so uninitialized `transmissiveTex_` is never sampled. |
| **L-D8** | `LightStudio.hpp:561,678` vs `light_studio_config.json:6` | `LightStudioConfig::defaultBounceCardReflectance` is `0.85f` (applied by `addBounceCard()`), while a raw default-constructed `StudioLightDesc` initializes `reflectanceRgb = {0.88f, 0.86f, 0.82f}`. | Use `LightStudio::addBounceCard()` for config-consistent defaults, or override `.reflectance(...)` explicitly. |
| **L-D9** | `LightStudio.hpp:816-818` vs `AreaIesGoboLights.h:72,129` | Compact `64 B` `StudioLightRecord` packs `iesSlice` and `goboSlice` in 8 bits (`0..254`, `0xFF` = none), whereas `AreaLightGpu` (`128 B`) and `AreaIesGoboLightsConfig` support 16-bit slice indices (`0..2047`, `0xFFFF` = none). | `LightStudio::exportToAreaLights()` reads full 16-bit slices from `StudioLightDesc`, so slices `>= 255` work cleanly in `AreaIesGoboLightsEngine`; reserve slices `0..254` if round-tripping through `StudioLightRecord`. |
| **L-D10** | `PhysicalSkyAtmosphere.h:123` vs `PhysicalSkyAtmosphere.metal:674-700` | `SkySampleQuery::dirAndDistKm.w` documents finite-distance aerial lookup, while `skyEvalQueryBatchKernel` binds only `transLut` and `skyViewLut` (evaluating infinite sky + optional solar disk via `meta.x > 0.5f`). | For finite-distance aerial perspective fog in scene shaders, sample `skyEngine.aerialPerspectiveLut()` directly with quadratic depth slice $z = \sqrt{d_{\text{km}} / d_{\max,\text{km}}}$ and multiply `.rgb` by `lutRadianceScale`. |

### 9.2 Automated Apple M5 Max Proof Matrix (`tests/LightStudioTest.mm`)

| Test Suite | Automated GPU/CPU Physical Invariants Proven | Pass Gate |
| --- | --- | --- |
| **Suite 0** | Loads all 4 mirrored JSON configs; rejects unknown key (`UnknownKey`), invalid preset (`RangeViolation`), malformed IES missing `TILT=`; verifies upward overrides (`max_lights=16384`, `max_casters=32768`, `max_studio_lights=100000`) | Strict fail-loudly + upward override |
| **Suite 1 (1A–1F)** | `ltcLutBytes() == 32768`; White-Furnace across `r ∈ {0.08,0.25,0.55,0.92}` × `0°/45°/76°` (`0.95..1.005`), grazing Fresnel `>3×` normal; glossy `>2.5×` rough; barn doors cut lateral spill `<2%`; Disk/Tube/5-gon energy-bounded; IES LM-63 `peak=1200 cd`, `30°=0.50±0.03`, `60°=0.06±0.02`; Venetian blinds `>8×` direct & `>4×` volumetric god-rays; Stained-Glass ruby/cobalt `>4×` separation; Kelvin `1900K/6504K/13000K` + `±Duv`; `EV100=10 -> 128 nits / 2560 lx`; all 5 flicker waveforms | 100% GPU verified |
| **Suite 2 (2A–2F)** | VRAM `< 1 MiB` (`0.79 MiB`); 51.5°N solstice ephemeris (`61.94°` / `15.06°`); Noon (`100k–120k lx`) > Golden > Twilight > FullMoon (`435,897:1`) > Starlit; Quarter Moon `<30%` Full Moon; Ozone `-4°` blue-hour `B/R > 1.15×` & `B/G > 1.50×`; Aurora `557.7 nm` green + `630 nm` crimson; Eclipse `>95%` cut; Overcast SH shift; 4-LUT `<120 µs`, Full+IBL `<150 µs` (`111.7 µs`) | 100% GPU verified |
| **Suite 3 (3A–3E)** | PCSS elevated penumbra `>6×` near-contact; VSM `staticPagesRendered == 0` across 5 consecutive dynamic-motion frames (`staticCacheHits > 0`); Red stained-glass `R > 0.88, G/B < 0.08`; 25-depth Fejér FOM strictly monotonic (`<= prev + 1e-4`), exit matches `exp(-2.4) ± 0.01`; GPU p50 `18.3 µs` | 100% GPU verified |
| **Suite 4 (4A–4D)** | `sizeof(StudioLightRecord) == 64`; 64-bit Light Linking `hero > 1.0`, `bg == 0.0` exact; Negative-Fill `<55%` unflagged; Warm Bounce Card `>2×` lift + `R > 1.25*B`; Sky Portal cool fill `B > 3*R`; all 9 presets round-trip & export across all 4 bridges; total VRAM `>= 10×` below UE 5.9 (`37.6×` / `55.3×`) | 100% GPU verified |

### 9.3 Live Apple M5 Max Verification Scorecard (`VisualsLiquidOpticsLightingTest` & `FrontierLightingTest`)

All metrics below are recorded verbatim from live Apple M5 Max GPU verification runs (`-std=c++20 -O3 -Wall -Wextra -Werror`, `0 NaN/Inf`):

#### A. Wave B Lane 5 — Visuals, Reflections, Caustics, Shadows & `LightStudio` (`VisualsLiquidOpticsLightingTest.mm`)

| Suite | Subsystem Verified | Live Apple M5 Max Measured Result | Status |
| --- | --- | --- | --- |
| **Suite 0** | ABIs & Mirrored Configs | Exact ABI `static_assert`s (`StudioLightRecord = 64 B`) & `6` mirrored configs | **PASS** |
| **Suite 1** | `AaaShadingModels` | White-Furnace `maxE = 0.9995 (<= 1.005)`, blood/oil/meniscus/AO/perforation/emissive & `unifiedShade tex(7..8)` verified | **PASS** |
| **Suite 2** | `HybridReflections` | Water (`n = 1.333`) vs Oil (`n = 1.485`, Airy `chroma = 0.0443`, `damp = 0.019`) vs Blood (`n = 1.390`, `R/G = 6543.0×`), `furnaceMax = 0.9414` | **PASS** |
| **Suite 3** | `SpectralCaustics` | `Airy == SpectralOptics`; Water (`Y = 16038.4`, `rB = 46.97 < rR = 47.00`), Wine (`R/G = 72.4×` crimson), Oil (`Y = 97.04`), Mud (`Y = 0.0000`) | **PASS** |
| **Suite 4** | `SoftCachedShadows` | Liquid Beer–Lambert (Wine/Blood/Water/Oil) & Decay Perforation Light-Leak (`proc hole = 1.00` vs `solid = 0.00`, `atlas hole = 1.00` vs `solid = 0.00`) | **PASS** |
| **Suite 5** | `LightStudio` | `64 B` ABI + `7` SPDs; Metamerism `dE76(Na)`: `blood = 20.0`, `verdigris = 57.6`, `oilAiry = 17.7`; `FieldBus SpectralIlluminantPort = 7` lights | **PASS** |
| **Suite 6** | Global Numerical Safety | Global `0 NaN/Inf` verified across all GPU & CPU readbacks | **PASS** |

#### B. Downstream Frontier GI, ReSTIR & Spectral Caustics Bridges (`FrontierLightingTest.mm` vs. UE 5.9 Lumen)

| System | VRAM (MiB) | GPU p50 | GPU p99 | Live Apple M5 Max Proof Highlights | Status |
| --- | ---: | ---: | ---: | --- | --- |
| **1. `RadianceCascades` GI (5c)** | **`4.28`** | **`468.0 µs`** | **`725.2 µs`** | Bright boundary `990` queries peak abs diff `1.20848e-06`; `lit = 37.29`, `shadow = 0.000000`, `afterBreach = 23.29`, `redBleed = (0.37, 0.01, 0.01)`, `noiseVar = 0.000000` | **PASS** |
| **2. `ReSTIR` DI/GI (`100,000` lights)** | **`19.64`** | **`608.1 µs`** | **`843.0 µs`** | Dielectric peaks at `.020/.025/.032/.050/.128/.740` = `19876.2 / 8156.19 / 3036.33 / 509.14 / 11.8607 / 0.010615`; `GT = (3.00, 2.66, 2.47)` vs `ReSTIR = (2.98, 2.66, 2.49)`, `maxBias = 0.65%`, `varRed = 893477×` | **PASS** |
| **3. `SpectralCaustics` + Airy** | **`8.25`** | **`112.9 µs`** | **`261.7 µs`** | `peakCaustic = 5.16×`, `fluxErr = 0.001%`, `focusR(B = 46.06 px < R = 49.19 px)` | **PASS** |
| **TOTAL OrraMetal Frontier** | **`32.17`** | **`1.189 ms`** | **`1.830 ms`** | Mirrored configs loaded & strict unknown-key rejection verified | **PASS** |
| *UE 5.9 Lumen Ref (1440p / 4K)* | `384.00 / 512.00` | `3.50 ms` | *(4–16f lag)* | OrraMetal Frontier achieves **`11.94×` memory reduction vs 1440p** and **`15.91×` vs 4K** | Ref |

---

## 10. Production Gaffer Cookbooks, End-to-End Integration Recipe & Troubleshooting Playbook

### 10.1 End-to-End Host-to-Metal Integration Recipe (Live Physical Sky → Sky Portals → Area/IES/Gobo → VSM/PCSS/FOM)

```objc
using namespace engine::core;
using namespace engine::render::lighting;

// 1. Load all four strict mirrored configs once at boot
ConfigRegistry reg;
const auto areaCfg   = *AreaIesGoboLightsConfig::loadDefaultConfig( reg ).value();
const auto skyCfg    = *PhysicalSkyAtmosphereConfig::loadDefaultConfig( reg ).value();
const auto shadowCfg = *SoftCachedShadowsConfig::loadDefaultConfig( reg ).value();
const auto studioCfg = *LightStudioConfig::loadDefaultConfig( reg ).value();

// 2. Initialize GPU engines once (zero per-frame heap allocations afterward)
AreaIesGoboLightsEngine     areaEngine;
PhysicalSkyAtmosphereEngine skyEngine;
SoftCachedShadowsEngine     shadowEngine;
areaEngine.initialize( device, areaLib, areaCfg );
skyEngine.initialize( device, skyLib, skyCfg );
shadowEngine.initialize( device, shadowLib, shadowCfg );

// Upload IES LM-63 fixture + procedural Venetian gobo to slices 1..N (slice 0 is neutral white)
if ( auto ies = parseIesLm63( iesFileText ); ies ) {
    areaEngine.uploadIesProfile( 1u, ies.value() );
}
areaEngine.uploadGoboRgba8( 1u, buildProceduralGoboRgba8( ProceduralGoboPattern::VenetianBlinds, areaCfg.goboTexDim ) );

// 3. Author a cinematic Caravaggio interior + blue-hour window portal in LightStudio
LightStudio studio( studioCfg );
studio.applyPreset( LightingPreset::CaravaggioChiaroscuro );
studio.sky().useEphemeris = true;
studio.sky().latitudeDeg  = 51.5f;
studio.sky().dayOfYear    = 295.0f;
studio.sky().solarHour    = 17.8f; // Deep ozone blue hour
studio.addSkyPortal( "NorthClerestoryPortal" )
    .at( { 0.0f, 180.0f, 240.0f } )
    .aimAt( { 0.0f, 0.0f, 140.0f } )
    .size( 140.0f, 180.0f )
    .portalGain( 1.15f )
    .commit();

// 4. Per-frame update (inside active MTLCommandBuffer):
//    4a. Update PhysicalSky (pass rebuildAtmosphereProfile = false when only sun/moon/aurora moved!)
skyEngine.encodeUpdate( cmd, studio.sky(), /*rebuildAtmosphereProfile=*/weatherChanged, /*updateIbl=*/true );

//    4b. Read previous frame's zero-copy L2 SH sky radiance to drive SkyPortals dynamically
const SkyIblShData& sh = skyEngine.iblShData();
const simd_float3 liveSkyRadiance = simd_max( sh.sh[0].xyz * 0.28209479f, simd_float3{ 0.01f, 0.01f, 0.01f } );

//    4c. Export studio lights to AreaIesGoboLights + optionally ReSTIR / RadianceCascades / ClusteredPBR
std::vector<AreaLightGpu> gpuLights;
std::vector<simd_float4>  polyVerts;
studio.exportToAreaLights( gpuLights, polyVerts, liveSkyRadiance );
areaEngine.uploadLights( gpuLights, polyVerts );

//    4d. Update VSM Page Cache (0 static redraws on dynamic-only character movement!)
shadowEngine.pageCache().beginFrame();
shadowEngine.pageCache().requestUvRegion( activeFrustumUvMin, activeFrustumUvMax );
for ( const auto& dynActorUv : movingActorBounds ) {
    shadowEngine.pageCache().markDynamicUvBounds( dynActorUv.min, dynActorUv.max );
}
shadowEngine.uploadCasters( activeShadowCasters );
const VsmFrameStats vsmStats = shadowEngine.encodeUpdateShadowMaps( cmd, /*trans=*/glassDirty, /*fom=*/hairMoved );

//    4e. Evaluate Area/IES/Gobo + Shadows (or bind ltcMatTex_/ltcAmpTex_/vsmPool/skyViewLut into g-buffer pass)
areaEngine.encodeEvaluateBatch( cmd, surfaceQueries, frameTimeSec );
shadowEngine.encodeEvaluateShadows( cmd, shadowQueries, /*isPerspective=*/true, /*nearDepth=*/0.05f );
```

### 10.2 Troubleshooting Playbook (Symptom → Root Cause → Exact Fix)

| Symptom | Root Cause | Exact Engineering Fix |
| --- | --- | --- |
| **Sky / IBL cubemap is `64×` too dim at noon or `1,000×` too bright at starlit night** | Shader sampled `skyViewLut()`, `aerialPerspectiveLut()`, or `iblCubemap()` without multiplying `.rgb` by `skyEngine.lastUniforms().auroraAndNight.w` (`lutRadianceScale`). | Multiply sampled `.rgb` by `u.auroraAndNight.w`. Do **NOT** multiply `iblShData().sh[0..8]` (already unscaled physical `cd/m²·sr`). |
| **Polygon area light renders black or reads garbage vertices** | Caller packed `AreaLightGpu::meta.z` using the outdated comment `(polyCount << 16)` instead of the live 24/8 layout `(polyOff & 0xFFFFFFu) \| ((polyCnt & 0xFFu) << 24u)`. | Use `LightStudio::exportToAreaLights()` or pack `polyCount` at bit `24`. Also verify `polyOffset + polyCount <= polyVerts.size()`. |
| **Blue-hour twilight zenith looks dull brownish-grey instead of cobalt blue** | `SkyAtmosphereState::ozoneMultiplier` is `0.0f` or `rebuildAtmosphereProfile` was `false` after editing `ozoneMultiplier`. | Set `ozoneMultiplier = 1.0..1.45` and pass `rebuildAtmosphereProfile = true` for one frame whenever ozone/turbidity/overcast changes so `TransmittanceLUT` and `MultiScatterLUT` rebuild. |
| **VSM `staticPagesRendered > 0` every frame even though only Nell is walking** | Caller called `invalidateAllStatic()` / `invalidateStaticUvBounds()` for a moving actor, OR `enable_static_page_cache` is `false`, OR active requested pages + dynamic overlays exceed `vsmPhysicalPagesX * vsmPhysicalPagesY` (causing LRU thrashing!). | Use `markDynamicUvBounds()` (never `invalidateStaticUvBounds()`) for moving actors, confirm `enable_static_page_cache = true`, and verify `requestedPages + dynamicOverlayPages <= physPagesX * physPagesY` (increase `vsm_physical_pages_x/y` in JSON if needed). |
| **Colored stained-glass shadows appear black/random when `enable_colored_transmissive = false`** | `ShadowReceiverQuery::meta.z` still has bit `1` (`doTrans`) set while `transmissiveTex_` was skipped during update (Discrepancy **L-D7**). | Clear bit `1` in `ShadowReceiverQuery::meta.z` whenever `enable_colored_transmissive` is `false`. |
| **Negative-Fill Flag has zero effect on hero cheek shadow** | Surface query `albedoAmbient.w` (`ambientLum`) is `0.0f`, OR `enable_gaffer_tools` is `false`, OR flag `channelMask` doesn't overlap receiver `channelMask`. | Negative-Fill flags physically attenuate `ambientLum` (`albedoAmbient.w`) proportionally to solid angle — supply real ambient/sky fill in `albedoAmbient.w` and verify channel overlap. |
| **IES LM-63 file rejected by `parseIesLm63()`** | Missing `TILT=` line, non-monotonic vertical/horizontal angles, `candelaMultiplier <= 0`, or truncated candela count (`numHoriz * numVert`). | Inspect returned `IesParseError::message`; fix malformed manufacturer export header so angles are strictly non-decreasing and `TILT=NONE` or valid `TILT=INCLUDE` precedes the 13 numeric header fields. |
| **LTC specular highlight clips or overshoots white furnace `> 1.0`** | Custom LUT builder pre-divided `ggxScale / zHemi` before storing in FP16 texture, triggering bilinear Jensen overshoot at grazing angles. | Always use `buildLtcLutTables()`, which stores un-divided `(ggxScale, ggxBias, zHemi, totalAlbedo)` and divides by `max(amp.z, 0.05)` post-sample in `evalAreaIesGoboLightsKernel`. |

---

## 11. Deep Metal Shader Micro-Architecture, Mathematical Derivations & Downstream Consumption

### 11.1 Exact Bit-Flag & Enumeration Bitfield Reference (All 4 Headers)

Every GPU flag bit across the lighting suite is listed below directly from `AreaIesGoboLights.h`, `PhysicalSkyAtmosphere.h`, `SoftCachedShadows.h`, and `LightStudio.hpp`:

| Enum (`Header`) | Symbol | Exact Value | Consumer Kernel / Host Logic |
| --- | --- | ---: | --- |
| `AreaLightFlags` (`AreaIesGoboLights.h:83`) | `kAreaFlagNone` | `0u` | Default one-sided area/punctual light |
| `AreaLightFlags` | `kAreaFlagTwoSided` | `1u << 0` (`0x01`) | Disables front-hemisphere cull; takes `abs(formFactor)` |
| `AreaLightFlags` | `kAreaFlagBarnDoors` | `1u << 1` (`0x02`) | Enables 4-flap plane clipping on `kAreaShapeRect` (also gated by `kAreaEvalBarnDoors`) |
| `AreaLightFlags` | `kAreaFlagTexturedEmitter` | `1u << 2` (`0x04`) | Samples `emitterTex` via reflection-ray plane intersection (gated by `kAreaEvalTexturedEmitters`) |
| `AreaLightFlags` | `kAreaFlagUseIes` | `1u << 3` (`0x08`) | Evaluates `64×64 R16F` polar LUT `iesTex` on punctual/volumetric paths |
| `AreaLightFlags` | `kAreaFlagUseGobo` | `1u << 4` (`0x10`) | Projects `128×128 RGBA8` mask `goboTex` on direct & volumetric paths |
| `AreaLightFlags` | `kAreaFlagNegativeFill` | `1u << 5` (`0x20`) | Accumulates `negFillFactor` into ambient occlusion rather than adding emission |
| `AreaLightFlags` | `kAreaFlagBounceCard` | `1u << 6` (`0x40`) | Diagnostic/classification tag for invisible bounce reflector cards |
| `AreaLightFlags` | `kAreaFlagVolumetricGodRays` | `1u << 7` (`0x80`) | Marks emitter eligible for volumetric god-ray beam marching |
| `AreaEvalFlags` (`AreaIesGoboLights.h:112`) | `kAreaEvalBarnDoors` | `1u << 0` (`0x01`) | Global dispatch enable from `cfg_.enableBarnDoors` |
| `AreaEvalFlags` | `kAreaEvalTexturedEmitters` | `1u << 1` (`0x02`) | Global dispatch enable from `cfg_.enableTexturedEmitters` |
| `AreaEvalFlags` | `kAreaEvalVolumetricGobos` | `1u << 2` (`0x04`) | Global dispatch enable from `cfg_.enableVolumetricGobos` |
| `SkyFlags` (`PhysicalSkyAtmosphere.h:83`) | `kSkyFlagMultiScattering` | `1u << 0` (`0x01`) | Adds `(sR + sM) * psiMs` isotropic infinite-order bounce in SkyView & Aerial |
| `SkyFlags` | `kSkyFlagOzone` | `1u << 1` (`0x02`) | Activates stratospheric Chappuis ozone tent profile `[10..40 km]` |
| `SkyFlags` | `kSkyFlagStarsAndMilkyWay` | `1u << 2` (`0x04`) | Enables procedural stars & inclined Milky Way band in `skyViewLutKernel` |
| `SkyFlags` | `kSkyFlagAurora` | `1u << 3` (`0x08`) | Activates dual-shell `115/225 km` 557.7 nm / 630 nm aurora curtains |
| `SkyFlags` | `kSkyFlagDualSun` | `1u << 4` (`0x10`) | Adds secondary artistic sun to `integrateAtmosphereRay` |
| `SkyFlags` | `kSkyFlagIncludeSolarDisk` | `1u << 5` (`0x20`) | Reserved flag for direct solar disk rendering (`skyEvalQueryBatchKernel` checks `q.meta.x > 0.5`) |
| `VsmPageFlags` (`SoftCachedShadows.h:58`) | `kVsmPageValid` | `1u << 0` (`0x01`) | `staticPhysPage` contains current valid static depth |
| `VsmPageFlags` | `kVsmPageStaticDirty` | `1u << 1` (`0x02`) | Static geometry invalidated; triggers static pass re-render on next request |
| `VsmPageFlags` | `kVsmPageDynamicDirty` | `1u << 2` (`0x04`) | Dynamic caster overlapped this page on current frame |
| `VsmPageFlags` | `kVsmPageHasDynamic` | `1u << 3` (`0x08`) | Page requires a dynamic composite slot (`dynamicPhysPage`) this frame |
| `VsmPageFlags` | `kVsmPageRequested` | `1u << 4` (`0x10`) | Page is inside active view/light frustum this frame (protects from LRU eviction) |
| `ShadowCasterKind` (`SoftCachedShadows.h:67`) | `kShadowCasterOpaqueBox` | `0u` | Axis-aligned UV box returning `depthAndMeta.x` inside `[center ± halfExt]` |
| `ShadowCasterKind` | `kShadowCasterOpaqueSphere` | `1u` | Ellipsoidal UV sphere returning `zMid - zRad * sqrt(1 - r^2)` inside unit disk `r^2 <= 1` |
| `ShadowCasterKind` | `kShadowCasterTransmissiveBox` | `2u` | Beer-Lambert colored absorber box rasterized into `transmissiveTex_` |
| `ShadowCasterKind` | `kShadowCasterVolumetricSlab` | `3u` | Volumetric depth slab `[depthMin, depthMax]` with optical depth `tau` projected into FOM |
| `ShadowCasterFlags` (`SoftCachedShadows.h:74`) | `kShadowCasterStatic` / `Dynamic` | `0u` / `1u` | Routes caster strictly to static cache pass (`0`) or dynamic overlay pass (`1`) |
| `StudioLightFlags` (`LightStudio.hpp:69`) | `CastShadows..HasIlluminantSpd` | `bits 0..7` | `b0=CastShadows, b1=TwoSided, b2=InvisibleToCamera, b3=BarnDoors, b4=TexturedEmitter, b5=VolumetricGodRays, b6=Enabled, b7=HasIlluminantSpd` |

### 11.2 Exact Photometric Unit Canonicalization Matrix (`StudioLightDesc::resolvedPhotometricStrength`)

When artists author lights in any of the five physical SI units (`PhotometricUnit`), `LightStudio.hpp:767-786` converts cleanly to the backend's canonical quantity (`cd/m²` **nits** for area shapes `isAreaShape == true`, or **candela** `cd` for punctual/IES shapes `isAreaShape == false`) using the emitter's exact physical surface area $A$ in $\text{m}^2$ (`areaSquareMeters()`, clamped $\ge 10^{-4}\text{ m}^2$):

| Authored `PhotometricUnit` | Emitter Area Formula ($A$ in $\text{m}^2$) | Canonical Area Output (`nits = cd/m²`) | Canonical Punctual Output (`cd`) | Physical Sanity Check |
| --- | --- | --- | --- | --- |
| `kPhotometricLumens` (`0`) | Rect/Portal/Bounce/Flag: $W_m H_m$; Disk: $\pi R_m^2$; Tube: $2\pi R_m L_m + 4\pi R_m^2$; Poly: $\sum\frac{1}{2}\|(v_i-v_0)\times(v_{i+1}-v_0)\|\cdot 10^{-4}$ | $\dfrac{\Phi_{\text{lm}}}{\pi \cdot \max(A, 10^{-6})}$ | $\dfrac{\Phi_{\text{lm}}}{4\pi}$ | `1,000 lm` isotropic bulb = `79.58 cd`; `1 m²` `1,000 lm` Lambertian panel = `318.31 nits` |
| `kPhotometricCandela` (`1`) | Same $A$ | $\dfrac{I_{\text{cd}}}{A}$ | $I_{\text{cd}}$ | `1,200 cd` peak IES spot stays `1,200 cd` |
| `kPhotometricLux` (`2`) | Same $A$ + `refLuxDistanceM` ($d \ge 0.05\text{ m}$) | $\dfrac{E_{\text{lx}} d^2}{A}$ | $E_{\text{lx}} d^2$ | `250 lx` at `2 m` = `1,000 cd` (`1000 / 2² = 250 lx`) |
| `kPhotometricNits` (`3`) | Same $A$ | $L_{\text{nits}}$ | $L_{\text{nits}} \cdot A$ | `1.0 nit` `NeutralWhiteFurnace` canopy emits exact `1.0 cd/m²` |
| `kPhotometricEv100` (`4`) | Same $A$ | $2^{\text{EV}_{100} - 3}$ | $2^{\text{EV}_{100} - 3} \cdot A$ | `EV100 = 10` $\to$ `128 cd/m²` (`2^7`) |

> **Important Nuance on `StudioLightType::BounceCard` & `SkyPortal`:**
> - For `BounceCard`, `exportToAreaLights()` uses `l.photometricValue` directly if `> 0` (regardless of unit tag when `.nits()` is called, as in the presets), or falls back to automatic `keyReferenceNits = max(ambientNits * 2.0, 0.25 * max(keyArea/Dir strengths))` if `photometricValue == 0`.
> - For `SkyPortal`, `exportToAreaLights()` sets `peakStrength = max(l.skyPortalGain, 0.0)` and multiplies `skyPortalRadianceRgb * resolvedLinearColor()`, decoupling portal gain from `photometricValue`.

### 11.3 Exact Hillaire Non-Linear LUT Parameterizations & Downstream Metal Sampling Snippets

#### 1. Transmittance LUT Bijection (`PhysicalSkyAtmosphere.h:291-318`)
With planet radius $R_p = 6360\text{ km}$, atmosphere top $R_t = 6460\text{ km}$, horizon distance $H = \sqrt{R_t^2 - R_p^2} \approx 1132.25\text{ km}$, and observer horizon tangent $\rho = \sqrt{r^2 - R_p^2}$:
$$d_{\min} = R_t - r, \qquad d_{\max} = \rho + H, \qquad d = -r\mu + \sqrt{r^2(\mu^2 - 1) + R_t^2}$$
$$u = \operatorname{clamp}\!\left(\frac{d - d_{\min}}{d_{\max} - d_{\min}},\; 0,\; 1\right), \qquad v = \operatorname{clamp}\!\left(\frac{\rho}{H},\; 0,\; 1\right)$$
This Bruneton/Hillaire bijection allocates dense texels precisely near sea-level grazing horizons ($\mu \approx 0, r \approx R_p$) where optical depth changes by orders of magnitude over a few degrees.

#### 2. Non-Linear Horizon-Dense SkyView UV Bijection (`PhysicalSkyAtmosphere.h:321-346`)
Given Z-up unit view direction $\vec{d} = (d_x, d_y, d_z)$:
$$u = \frac{\operatorname{atan2}(d_y, d_x) \bmod 2\pi}{2\pi}, \qquad \theta = \arcsin(\operatorname{clamp}(d_z, -1, 1)), \qquad v = \frac{1}{2} + \frac{1}{2}\operatorname{sign}(\theta)\sqrt{\frac{|\theta|}{\pi/2}}$$
Because $\frac{d\theta}{dv} = 2\pi(v - 0.5) \to 0$ at $v = 0.5$, half the vertical resolution of the `192 × 108` SkyView LUT concentrates tightly around the horizon band ($|\theta| < 22.5^\circ$), delivering crisp sunset gradients, Belt of Venus, and distant horizon haze in only `162 KiB`.

#### 3. Z-Up Cubemap Face Basis (`PhysicalSkyAtmosphere.metal:217-234`)
When binding `skyEngine.iblCubemap()` in downstream specular shading passes, note the exact face-to-Z-up mapping written by `skyPrefilterIblKernel`:

| Face Slice (`gid.z`) | Major Axis | Direction Formula (`a = 2u - 1`, `b = 2v - 1`) |
| ---: | --- | --- |
| `0` | `+X` (North) | `normalize(float3( +1.0, -b, -a ))` |
| `1` | `-X` (South) | `normalize(float3( -1.0, -b, +a ))` |
| `2` | `+Y` (West) | `normalize(float3( +a, +1.0, +b ))` |
| `3` | `-Y` (East) | `normalize(float3( +a, -1.0, -b ))` |
| `4` | `+Z` (Zenith) | `normalize(float3( +a, -b, +1.0 ))` |
| `5` | `-Z` (Nadir) | `normalize(float3( -a, -b, -1.0 ))` |

#### 4. Downstream Metal Fragment Shader Snippet: Consuming Live Physical Sky, Aerial Perspective & L2 SH Irradiance

```metal
// Drop-in Metal helper for downstream G-buffer / forward shaders reading PhysicalSkyAtmosphere outputs
inline float3 sampleOrraSkyDiffuseIrradiance( float3 N, constant SkyIblShData& shData ) {
    // Ramamoorthi & Hanrahan (2001) cosine-lobed L2 SH convolution weights: A0 = pi, A1 = 2*pi/3, A2 = pi/4
    // Note: SkyIblShData::sh[0..8] are ALREADY in unscaled physical cd/m^2*sr!
    constexpr float cA0 = 3.14159265f * 0.28209479f; // pi * Y00
    constexpr float cA1 = 2.09439510f * 0.48860251f; // (2pi/3) * Y1
    constexpr float cA2_0 = 0.78539816f * 1.09254843f;
    constexpr float cA2_z = 0.78539816f * 0.31539157f;
    constexpr float cA2_x = 0.78539816f * 0.54627422f;

    float3 E = shData.sh[0].rgb * cA0;
    E += shData.sh[1].rgb * ( cA1 * N.y );
    E += shData.sh[2].rgb * ( cA1 * N.z );
    E += shData.sh[3].rgb * ( cA1 * N.x );
    E += shData.sh[4].rgb * ( cA2_0 * N.x * N.y );
    E += shData.sh[5].rgb * ( cA2_0 * N.y * N.z );
    E += shData.sh[6].rgb * ( cA2_z * ( 3.0f * N.z * N.z - 1.0f ) );
    E += shData.sh[7].rgb * ( cA2_0 * N.x * N.z );
    E += shData.sh[8].rgb * ( cA2_x * ( N.x * N.x - N.y * N.y ) );
    return max( E, float3( 0.0f ) ); // Physical incident diffuse irradiance in lux (lm/m^2)!
}

inline float3 sampleOrraSkySpecularIbl( float3 R, float perceptualRoughness,
                                        constant SkyAtmosphereUniforms& skyU,
                                        texturecube<float, access::sample> iblCube,
                                        float maxMipIndex ) {
    constexpr sampler sTri( coord::normalized, address::clamp_to_edge, filter::linear, mip_filter::linear );
    const float lod = clamp( perceptualRoughness, 0.0f, 1.0f ) * maxMipIndex;
    // CRITICAL: Multiply by skyU.auroraAndNight.w (lutRadianceScale) to undo auto-ranging FP16 compression!
    return iblCube.sample( sTri, R, level( lod ) ).rgb * skyU.auroraAndNight.w;
}

inline float3 applyOrraAerialPerspective( float3 sceneHdrRadiance, float2 screenUv01, float distKm,
                                          constant SkyAtmosphereUniforms& skyU,
                                          texture3d<float, access::sample> aerialLut ) {
    constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );
    const float maxDistKm = max( skyU.cameraPosAndAerial.w, 1.0f );
    // Exact inverse of quadratic froxel Z distribution: t = maxDistKm * f^2 -> f = sqrt(t / maxDistKm)
    const float zSlice = sqrt( clamp( distKm / maxDistKm, 0.0f, 1.0f ) );
    const float4 ap = aerialLut.sample( sLin, float3( screenUv01, zSlice ) );
    const float3 inscatter = ap.rgb * skyU.auroraAndNight.w;
    const float transmittance = ap.a;
    return sceneHdrRadiance * transmittance + inscatter;
}
```

### 11.4 Apple Silicon Occupancy & Threadgroup Sizing Rationale

Every dispatch geometry across all three `.metal` shaders was tuned specifically for Apple M5 Max's **40-core GPU**, **32-wide SIMD-groups**, and **unified L1/SLC cache**:

1. **`skyMultiScatteringLutKernel` (`32 × 32` Threadgroups × `(32, 1, 1)` SIMD Lanes):** Instead of dispatching 1 thread per LUT texel looping `32` times serially (only `1,024` threads total — severely under-occupying a 40-core GPU!), OrraMetal dispatches **`1,024` threadgroups × `32` lanes = `32,768` concurrent threads**. Each lane marches `1` Fibonacci sphere direction (`12` steps) and reduces `L2` and `fMs` in **zero shared memory and zero threadgroup barriers** using single-instruction `simd_sum(localL2)` + `simd_sum(localFMs)`.
2. **`skyAerialPerspectiveLutKernel` (`32 × 32` Threads Looping `z = 0..31`):** Instead of launching `32³ = 32,768` independent threads each raymarching from camera origin to slice `z` (doing $O(N^2)$ redundant integration), each of the `1,024` XY rays runs a **cumulative prefix-scan along Z**, integrating each differential froxel slab exactly once (`8×` fewer total raymarch steps, zero redundant `TransmittanceLUT` fetches).
3. **`skyComputeShKernel` (`1` Threadgroup × `32` SIMD Lanes × `8` Fibonacci Samples = `256` Samples):** Reduces all 9 RGB SH bands (`27` floats) + `diffuseSkyLux` in registers via `simd_sum` with zero threadgroup memory traffic, completing in `< 3 µs` and writing directly into the `160 B` `MTLResourceStorageModeShared` buffer readable immediately by CPU `LightStudio` SkyPortals.
4. **`evalAreaIesGoboLightsKernel` (`(64, 1, 1)` Threads, Single LUT Fetch Outside Light Loop):** Fetches `ltcMatTex_` and `ltcAmpTex_` (`32 KiB` total — 100% resident in L1 texture cache!) **once per shading query** before iterating `li = 0..lightCount-1`, amortizing LUT lookup cost across every Rect, Disk, Tube, Polygon, Bounce Card, and Negative-Fill light.
5. **`shadowRenderVsmPagesKernel` (`(8, 8, 1)` Threads × `Z = dirtyJobCount`):** When `staticDirtyJobs()` is empty (steady-state camera + moving characters), the static dispatch is **completely omitted** (`if (jobs.empty()) return;`), burning `0.0 µs` GPU time and `0 B` memory bandwidth on static geometry!

---

## 12. Production Scaling Presets & Cinematographic Gaffer Recipes

### 12.1 Recommended Config Scaling Tiers (Mobile / 1440p Default / 4K Hero / Offline Film)

Because every limit lives in mirrored strict JSON configs (`Engine/Config/Render/Lighting/*.json`), studios scale quality seamlessly across hardware tiers without recompiling C++ or Metal shaders:

| Parameter (Across 4 JSONs) | Handheld / Low-Memory (`~3.1 MiB`) | **Default M5 Max Shipped (`8.10 MiB`)** | 4K Hero Showcase (`~22.4 MiB`) | Offline Cinema Capture (`~86.5 MiB`) |
| --- | ---: | ---: | ---: | ---: |
| `ltc_lut_width × height` | `64 × 32` (`32 KiB`) | **`64 × 32` (`32 KiB`)** | `64 × 32` (`32 KiB`) | `128 × 64` (`128 KiB`) |
| `max_ies_profiles` / `ies_lut_dim` | `8` / `64` (`64 KiB`) | **`16` / `64` (`128 KiB`)** | `64` / `128` (`2.0 MiB`) | `256` / `128` (`8.0 MiB`) |
| `max_gobo_masks` / `gobo_tex_dim` | `8` / `128` (`512 KiB`) | **`16` / `128` (`1.0 MiB`)** | `32` / `256` (`8.0 MiB`) | `64` / `512` (`64.0 MiB`) |
| `sky_view_width × height` | `128 × 64` (`64 KiB`) | **`192 × 108` (`162 KiB`)** | `256 × 144` (`288 KiB`) | `512 × 256` (`1.0 MiB`) |
| `sky_raymarch_steps` | `16` | **`24`** | `32` | `64` |
| `ibl_cube_dim` / `ibl_mip_count` | `32` / `5` (`65 KiB`) | **`64` / `6` (`256 KiB`)** | `128` / `7` (`1.0 MiB`) | `256` / `8` (`4.0 MiB`) |
| `vsm_virtual_pages_dim` / `page_texel_dim` | `16` / `128` (`2048²`) | **`32` / `128` (`4096²`)** | `64` / `128` (`8192²`) | `64` / `256` (`16384²`) |
| `vsm_physical_pages_x × y` | `6 × 6` (`36` pages = `2.25 MiB`) | **`8 × 8` (`64` pages = `4.00 MiB`)** | `12 × 12` (`144` pages = `9.00 MiB`) | `16 × 16` (`256` pages = `64.0 MiB` @ `256²`) |
| `pcss_blocker_samples` / `pcss_pcf_samples` | `8` / `12` | **`16` / `24`** | `24` / `32` | `32` / `64` |
| `transmissive_map_dim` / `fom_map_dim` | `128` / `128` (`384 KiB`) | **`256` / `256` (`1.50 MiB`)** | `512` / `512` (`6.00 MiB`) | `1024` / `1024` (`24.0 MiB`) |

### 12.2 Studio Gaffer Recipes

#### Recipe A: Nell Hero Portrait Look-Dev with Isolated Eye Catchlight & Chiaroscuro Flagging
- Start from `studio.applyPreset(LightingPreset::Studio3PointLookdev)` (`EV100 = 10.0`, `5400 K` 45° key softbox `130×100 cm`, neutral fill bounce card `140×180 cm`, `6400 K` hair/shoulder rim linked to `kLightChannelHeroBody | kLightChannelHeroRim`).
- Add a tight `kHeroEyeChannel` corneal catchlight (`addDiskLight("CornealCatch").radius(14.0f).kelvin(5800.0f).nits(220.0f).linkChannel(kHeroEyeChannel).castShadows(false).commit()`) — guaranteed **exact `0.0`** spill onto Nell's skin, leather gloves, or studio backdrop.
- Add a negative-fill velvet flag on the shadow cheek (`addNegativeFillFlag("CheekSculptFlag").size(160.0f, 200.0f).absorption(0.75f).linkChannel(kLightChannelHeroBody).commit()`) to sculpt dramatic 4:1 portrait contrast without darkening the background set.
- For hair self-shadowing, project Nell's groom strands into `SoftCachedShadows` as `kShadowCasterVolumetricSlab` strata (`fom_harmonics = 4`): Fejér windowing ensures smooth, ringing-free strand translucency in `18.3 µs`.

#### Recipe B: Stained-Glass Cathedral Rose Window with Colored Shadows & Volumetric God-Rays
- Upload `buildProceduralGoboRgba8(ProceduralGoboPattern::StainedGlassRose, 128)` to both `goboSlice = 2` and `emitterTexSlice = 1`.
- Author an `addIesGoboFixture("CathedralRoseShaft")` with `.gobo(2u, 52.0f, /*volumetric=*/true).candela(4800.0f).kelvin(4200.0f)` so both direct stone floor illumination AND `evalVolumetricGoboRaysKernel` (`gPhase = 0.72`, `sigmaS = 0.0018 cm^-1`) carry crisp ruby, cobalt, gold, and emerald volumetric shafts.
- Pair with `makeTransmissiveGlassCaster` in `SoftCachedShadows` using matching Beer-Lambert absorption coefficients (`sigma_a = (0.06, 2.80, 3.00)` for ruby glass) so dynamic sunlight through the window casts physically tinted shadows onto moving characters.

#### Recipe C: Nocturnal Moonlit Harbor with 435,897:1 Sky-to-Lantern Dynamic Range
- Apply `studio.applyPreset(LightingPreset::MoonlitHarbor)` (`sunElevationDeg = -32°`, `moonElevationDeg = 46°`, `moonPhase01 = 1.0`, `auroraIntensity = 0.35`, `EV100 = -1.5`).
- `PhysicalSkyAtmosphere` automatically drops `lutRadianceScale` to `0.01`, keeping full-moon `~0.25 lx` sky fill and `557.7 nm` emerald aurora curtains squarely in FP16's noise-free sweet spot (`[0.01..500]`) while the `2450 K` `180 cd` `kFlickerGasMantle` pier lantern provides warm localized key contrast against cool `7600 K` lunar shadows.

---

## 13. Exhaustive Field Dictionaries: `LightBuilder`, `StudioLightDesc`, `SkyAtmosphereState` & `IESNA:LM-63` Grammar

### 13.1 Complete `LightBuilder` Fluent Method Reference (`LightStudio.hpp:852-1053`)

Every method returns `LightBuilder&` (except `commit()`, which calls `studio_.addDescriptor(std::move(desc_))` and returns `StudioLightHandle{ index }`, or `StudioLightHandle{ UINT32_MAX }` if `lights_.size() >= cfg_.maxStudioLights`):

| Method Signature | Exact Clamping / Normalization | Side Effects on `StudioLightDesc` & Flags |
| --- | --- | --- |
| `at(simd_float3 posCm)` | None (cm) | Sets `positionCm` |
| `segment(simd_float3 startACm, simd_float3 endBCm)` | `direction = simd_normalize(endBCm - startACm)` | Sets `positionCm = startACm`, `tubeEndBCm = endBCm`, auto-derives `direction` |
| `direction(simd_float3 dir)` | `simd_normalize(dir)` | Sets unit forward/emission `direction` |
| `aimAt(simd_float3 targetCm)` | Guarded by `length_squared(d) > 1e-6f` | Computes `direction = normalize(targetCm - positionCm)`; call AFTER `at(...)` |
| `range(float radiusCm)` | None (`<= 0` = unbounded) | Sets `influenceRadiusCm` (quartic window in Area/ReSTIR; defaults to `1200 cm` in ClusteredPBR) |
| `size(float widthCm, float heightCm)` | `max(val, 1.0f)` | Sets `widthCm`, `heightCm` for Rect / SkyPortal / BounceCard / NegativeFillFlag |
| `radius(float radiusCm)` | `max(radiusCm, 0.25f)` | Sets `radiusCm` for Disk / Tube / ClusteredPBR sphere approximation |
| `cone(float innerDeg, float outerDeg)` | `inner ∈ [0.5, 89.0]`, `outer ∈ [inner + 0.5, 89.5]` | Sets `innerConeDeg`, `outerConeDeg` for Spot / ClusteredPBR / ReSTIR |
| `polygon(std::span<const simd_float3> verts)` | Truncated to `kAreaMaxPolyVerts = 8` | Copies vertices, auto-computes `positionCm = centroid`, and if `n >= 3` sets `direction = normalize(cross(v1-v0, v2-v0))` |
| `barnDoors(float l, float r, float t, float b)` | Radians (clamped `[0, 1.48]` in evaluator) | Sets `barnDoorsRad` AND ORs `kStudioFlagBarnDoors` |
| `lumens(float lm)` | `max(lm, 0.0f)` | Sets `unit = kPhotometricLumens`, `photometricValue = lm` |
| `candela(float cd)` | `max(cd, 0.0f)` | Sets `unit = kPhotometricCandela`, `photometricValue = cd` |
| `lux(float lx, float refDistM = 2.0f)` | `max(lx, 0.0f)`, `max(refDistM, 0.05f)` | Sets `unit = kPhotometricLux`, `photometricValue = lx`, `refLuxDistanceM` |
| `nits(float cdPerM2)` | `max(cdPerM2, 0.0f)` | Sets `unit = kPhotometricNits`, `photometricValue = cdPerM2` |
| `ev100(float stops)` | Unclamped (supports negative night stops) | Sets `unit = kPhotometricEv100`, `photometricValue = stops` |
| `kelvin(float k, float duv = 0.0f)` | `k ∈ [1800, 15000]`, `duv ∈ [-0.05, +0.05]` | Sets `kelvin`, `tintDuv`, **`useCustomColor = false`**, clears `hasExplicitIlluminant` & `kStudioFlagHasIlluminantSpd` |
| `illuminant(StudioIlluminantPreset preset)` | Enum `0..6` | Sets `illuminantPreset`, `hasExplicitIlluminant = true`, `kelvin = nominalKelvin(preset)`, `useCustomColor = false`, AND ORs `kStudioFlagHasIlluminantSpd` |
| `color(simd_float3 linearRgb)` | Unclamped linear RGB | Sets `customColorTint = linearRgb` and **`useCustomColor = true`** (bypasses Kelvin) |
| `tint(simd_float3 linearMultiplier)` | Unclamped linear multiplier | Sets `customColorTint` **without** setting `useCustomColor`; multiplies Kelvin RGB in `resolvedLinearColor()` |
| `reflectance(simd_float3 rgb)` | Component-wise clamp `[0.0, 1.0]` | Sets `reflectanceRgb` for `BounceCard` |
| `absorption(float frac)` | Clamp `[0.0, 1.0]` | Sets `negativeFillAbsorption` for `NegativeFillFlag` |
| `portalGain(float gain)` | `max(gain, 0.0f)` | Sets `skyPortalGain` for `SkyPortal` |
| `ies(uint16_t slice)` | None (`0xFFFF` disables) | Sets `iesSlice`; `exportToAreaLights` auto-sets `kAreaFlagUseIes` when `!= 0xFFFF` |
| `gobo(uint16_t slice, float fovDeg = 60.0f, bool vol = true)` | `fovDeg ∈ [5.0, 150.0]` | Sets `goboSlice`, `goboFovDeg`; if `vol`, ORs `kStudioFlagVolumetricGodRays` |
| `emitterTexture(uint16_t slice)` | None (`0xFFFF` disables) | Sets `emitterTexSlice` AND ORs `kStudioFlagTexturedEmitter` |
| `flicker(FlickerWaveform wave, float seed = 0.0f)` | Enum `0..5` | Sets `flicker` waveform and deterministic `flickerSeed` |
| `twoSided(bool enable = true)` | Boolean toggle | Sets/clears `kStudioFlagTwoSided` |
| `invisibleToCamera(bool enable = true)` | Boolean toggle | Sets/clears `kStudioFlagInvisibleToCamera` |
| `castShadows(bool enable)` | Boolean toggle | Sets/clears `kStudioFlagCastShadows` |
| `linkChannel(uint64_t mask)` | 64-bit mask | Replaces `channelMask = mask` (exclusive channel binding) |
| `addChannel(uint64_t mask)` | 64-bit mask | Adds channels via `channelMask |= mask` |
| `excludeChannel(uint64_t mask)` | 64-bit mask | Strips channels via `channelMask &= ~mask` |
| `excludeShadowChannel(uint64_t mask)` | 64-bit mask | Adds shadow-exclusion bits via `shadowExcludeMask |= mask` |
| `commit()` | — | Appends descriptor to `LightStudio` if below `maxStudioLights`; returns `StudioLightHandle` |

### 13.2 Complete `SkyAtmosphereState` Authoring Dictionary (`PhysicalSkyAtmosphere.hpp:78-202`)

| Field | Type | Default | Effective Range / Units | Interaction & Notes |
| --- | --- | ---: | --- | --- |
| `useEphemeris` | `bool` | `false` | `true` / `false` | `true` derives sun dir from `(latitudeDeg, dayOfYear, solarHour)`; `false` uses explicit elev/az |
| `latitudeDeg` | `float` | `51.5f` | `[-89.9, +89.9]` deg | Clamped inside `skyComputeSolarEphemeris` (default = London / Northern Europe) |
| `dayOfYear` | `float` | `172.0f` | `[1..365]` | `172` = Northern Summer Solstice, `355` = Winter Solstice, `81` = Vernal Equinox |
| `solarHour` | `float` | `12.0f` | `[0..24]` local solar h | `12.0` = solar noon (`H = 0`), `< 12` = East (`-Y`), `> 12` = West (`+Y`) |
| `sunElevationDeg` / `sunAzimuthDeg` | `float` | `60.0f` / `180.0f` | Degrees | Used when `useEphemeris == false`; `+X = 0°`, `+Y = 90°` |
| `moonElevationDeg` / `moonAzimuthDeg` | `float` | `-30.0f` / `35.0f` | Degrees | Always explicit even when `useEphemeris == true` |
| `moonPhase01` | `float` | `0.0f` | `[0.0, 1.0]` | `0` New, `0.5` Quarter (`~11%` opposition surge), `1.0` Full (`~0.319 lx` extra-atm) |
| `ozoneMultiplier` | `float` | `1.0f` | Clamped `[0.0, 4.0]` | `> 1e-4` sets `kSkyFlagOzone`; `1.45` deepens blue hour dramatically |
| `mieTurbidity` | `float` | `1.0f` | Post-overcast `[0.1, 15.0]` | Multiplies Hillaire base Mie `3.996e-3 / 4.400e-3 km^-1` |
| `mieAnisotropyG` | `float` | `0.80f` | Clamped `[0.0, 0.95]` | Cornette-Shanks forward-scatter lobe sharpness |
| `overcastCoverage` | `float` | `0.0f` | Clamped `[0.0, 1.0]` | Increases Mie turbidity `(1 + 2.5*o)`, attenuates stars/aurora `(1 - 0.85*o)` and direct lux `(1 - 0.92*o)`, blends cloud deck `0.78*o` |
| `groundAlbedo` | `simd_float3` | `{0.18, 0.18, 0.18}` | Linear `[0..1]` | Drives Lambertian planetary bounce in `MultiScatteringLUT` and lower hemisphere of `SkyViewLUT` |
| `starIntensity` | `float` | `1.0f` | `>= 0.0` | Scales procedural stars + inclined Milky Way (`kSkyFlagStarsAndMilkyWay` always set) |
| `airglowLux` | `float` | `0.0015f` | `>= 0.0` lx | Nighttime mesospheric airglow floor (Van Rhijn horizon brightening) |
| `auroraIntensity` | `float` | `0.0f` | `>= 0.0` | `> 1e-4` sets `kSkyFlagAurora`; `> 0.05` triggers `lutRadianceScale = 0.01` night mode |
| `eclipseCoverage` | `float` | `0.0f` | Clamped `[0.0, 1.0]` | Scales `sunLux` by `clamp(1 - 0.996*ecl, 0.004, 1.0)`; `> 0.1` injects solar corona glow |
| `enableDualSun` | `bool` | `false` | `true` / `false` | Forces `lutRadianceScale = 64.0`, sets `kSkyFlagDualSun`, integrates `secondarySun*` |
| `secondarySun*` | `float` / `float3` | `22° / 40° / 0.35 / {0.72,0.88,1.25}` | Deg / scale / RGB | Artistic twin-sun atmosphere lighting |
| `timeSec` | `float` | `0.0f` | Seconds | Animates aurora curtains (`tAnim = timeSec * 0.35`) |
| `cameraPosKm` | `simd_float3` | `{0, 0, 0.002}` | Kilometres | Observer altitude floored to `max(z, 0.002 km)` = `2 m` above sea level |
| `cameraForward` / `cameraRight` | `simd_float3` | `{1,0,0}` / `{0,-1,0}` | Unit Z-up | Orients the `32³` `AerialPerspectiveLUT` frustum (`camUp = normalize(cross(right, fwd))`) |
| `cameraTanHalfFov` / `cameraAspect` | `float` | `0.57735f` / `16/9` | Unitless | `0.57735 = tan(30°)` = `60°` vertical FOV |

### 13.3 Real `IESNA:LM-63` Parser State Machine & 13-Field Photometric Grammar (`AreaIesGoboLights.hpp:391-546`)

```mermaid
flowchart LR
    In["Raw ASCII Text (LM-63-1995 / 2002 / 2019)"] --> Hdr["Scan Header & Keyword Lines -> Capture headerVersion"]
    Hdr --> Tilt{"Found TILT= Line?"}
    Tilt -->|"No"| Err1["Return fx::Result Failure (Missing TILT= Directive)"]
    Tilt -->|"TILT=NONE"| F13["Parse 13 Numeric Header Fields (Comma-Tolerant Finite Doubles)"]
    Tilt -->|"TILT=INCLUDE"| Skip["Read geom + nPairs (0..1024), Skip 2*nPairs Tilt Entries"]
    Skip --> F13
    F13 --> Bounds{"Validate numVert (2..65536), numHoriz (1..65536), mult>0, ballast>0"}
    Bounds -->|"Fail"| Err2["Return fx::Result Failure (Bounds / Positive Scale Violation)"]
    Bounds -->|"OK"| VAng["Parse numVert Vertical Angles (Non-Decreasing, 0..180 deg)"]
    VAng --> HAng["Parse numHoriz Horizontal Angles (Non-Decreasing, 0..360 deg)"]
    HAng --> Cand["Parse numHoriz * numVert Candela Values (>= 0), Scale by mult * ballast"]
    Cand --> Flux["Integrate Total Flux (72 x 36 Polar Grid) + Compute peakCandela"]
    Flux --> Bake["buildPolarLutR16f(64): Type-C Symmetry Folding -> 64x64 R16Float (8 KiB)"]
```

| Field Index (`fields[i]`) | IESNA LM-63 Standard Name | Stored in `IesProfile` Field | Validation / Usage |
| ---: | --- | --- | --- |
| `0` | Number of lamps | `numLamps` (`int32_t`) | Parsed & preserved |
| `1` | Lumens per lamp | `lumensPerLamp` (`float`) | Parsed & preserved (`-1` for absolute photometry) |
| `2` | Candela multiplier | `candelaMultiplier` (`float`) | Must be `> 0`; multiplied into every table entry |
| `3` | Number of vertical angles | `verticalAnglesDeg.size()` | Must be in `[2, 65536]` |
| `4` | Number of horizontal angles | `horizontalAnglesDeg.size()` | Must be in `[1, 65536]` |
| `5` | Photometric type | `photometricType` (`int32_t`) | `1 = Type C`, `2 = Type B`, `3 = Type A` |
| `6` | Units type (`1=ft, 2=m`) | Parsed (validated finite) | Luminous opening units |
| `7, 8, 9` | Luminous width, length, height | Parsed (validated finite) | Fixture physical aperture metadata |
| `10` | Ballast factor | `ballastFactor` (`float`) | Must be `> 0`; multiplied into every table entry (`totalScale = mult * ballast`) |
| `11` | Future use / Ballast-lamp factor | Parsed (validated finite) | Reserved per LM-63-2002 / LM-63-2019 |
| `12` | Input watts | `inputWatts` (`float`) | Parsed & preserved for efficacy telemetry (`integratedLumens / inputWatts`) |

### 13.4 Exact `StudioLightDesc` & `VsmPageCache` Operational Invariants Checklist

- **`VsmPageCache` Pool Sizing Rule:** Always size `vsm_physical_pages_x * vsm_physical_pages_y >= maxSimultaneousRequestedVirtualPages + maxSimultaneousDynamicOverlayPages`. In `LightStudioTest.mm`, `32 × 32` virtual pages cover the light frustum while active regions request `<= 48` static pages + `<= 8` dynamic overlay pages inside the `64`-page (`8 × 8`) physical pool — guaranteeing **zero LRU thrashing** and **`staticRedraws == 0`** indefinitely!
- **Wrap-Safe 16-Bit LRU Counter:** `VsmPageCache::frameCounter_` is a `uint16_t` computing age via modular subtraction `uint16_t(frameCounter_ - oe.lastUsedFrame)`, remaining exact across `65,536`-frame wraparounds without resetting the cache.
- **Zero-Allocation Steady-State Contract:** `VsmPageCache` reserves `staticJobs_` and `dynamicJobs_` once in `initialize()`, and all three Metal engines pre-allocate all textures and shared staging buffers at boot (auto-growing only if a caller explicitly spikes beyond configured initial capacities), yielding **zero `malloc`/`new` calls per frame** at `60–120 fps`.

### 13.5 Complete `StudioLightDesc` Authored Descriptor Field Dictionary (`LightStudio.hpp:647-840`)

| Field | Type | Default | Units / Range | Exported To |
| --- | --- | ---: | --- | --- |
| `name` | `std::string` | `""` | UTF-8 label | CPU diagnostics & preset inspection |
| `type` | `StudioLightType` | `Point` | `0..11` | `StudioLightRecord` (`typeFlagsAux[0..3]`) + all 4 bridges |
| `positionCm` | `simd_float3` | `{0, 0, 200}` | cm (Z-up) | Center (or Tube endpoint `A`) in all bridges |
| `tubeEndBCm` | `simd_float3` | `{100, 0, 200}` | cm (Z-up) | Tube endpoint `B` in `AreaLightGpu::tangentHalfW.xyz`, `RcPrimitive::halfExtentType.xyz`, `StudioLightRecord` length |
| `direction` | `simd_float3` | `{0, 0, -1}` | Unit Z-up | Normalized forward/emission vector in all bridges |
| `upHint` | `simd_float3` | `{0, 0, 1}` | Unit Z-up | Preserved on CPU (`areaBuildOrthonormalBasis` uses Z-up automatically) |
| `influenceRadiusCm` | `float` | `0.0f` | cm (`<=0` unbounded) | Quartic range window in Area/ReSTIR (`1200 cm` default in ClusteredPBR) |
| `widthCm` / `heightCm` | `float` | `100.0f` / `100.0f` | cm (`>= 1.0`) | Rect / SkyPortal / BounceCard / NegativeFill extents; RC box half-extents |
| `radiusCm` | `float` | `30.0f` | cm (`>= 0.25`) | Disk / Tube radius; RC sphere (`min 8 cm`); ClusteredPBR sphere |
| `innerConeDeg` / `outerConeDeg` | `float` | `20.0f` / `42.0f` | deg | `cos()` packed into `StudioLightRecord`, `RestirLight`, `ClusterLight` |
| `barnDoorsRad` | `simd_float4` | `{0, 0, 0, 0}` | rad `[0..1.48]` | `(left, right, top, bottom)` in `AreaLightGpu::barnDoorsRad` |
| `polygonVerts` / `polygonVertCount` | `array<f3, 8>` / `uint32_t` | zeros / `0` | cm / `<= 8` | Flattened to `outPolyVerts` in `exportToAreaLights()` |
| `unit` | `PhotometricUnit` | `kPhotometricNits` | `0..4` | Canonicalized via `resolvedPhotometricStrength(isArea)` |
| `photometricValue` | `float` | `100.0f` | In `unit` | Converted to `nits` or `cd` (direct override for `BounceCard`) |
| `refLuxDistanceM` | `float` | `2.0f` | m (`>= 0.05`) | Distance $d$ in `cd = lux * d^2` |
| `kelvin` / `tintDuv` | `float` | `5600.0f` / `0.0f` | K / CIE 1960 UCS | Evaluated via `areaKelvinDuvToLinearRgb` when `!useCustomColor` |
| `customColorTint` / `useCustomColor` | `simd_float3` / `bool` | `{1,1,1}` / `false` | Linear RGB | Replaces Kelvin/SPD if `true`; multiplies Kelvin/SPD if `false` |
| `illuminantPreset` / `hasExplicitIlluminant` | `StudioIlluminantPreset` / `bool` | `DaylightD65` / `false` | `0..6` | Selects 81-bin SPD whitepoint, sets `kStudioFlagHasIlluminantSpd`, populates `StudioLightSpectralMeta` & `SpectralIlluminantPort` |
| `reflectanceRgb` | `simd_float3` | `{0.88, 0.86, 0.82}` | `[0..1]` | Diffuse reflectance tint of `BounceCard` (overridden to `0.85` by `addBounceCard()`) |
| `negativeFillAbsorption` | `float` | `0.78f` | `[0..1]` | Negated into `colorScale.w` / `colorAndIntensity.w` for `NegativeFillFlag` |
| `skyPortalGain` | `float` | `1.0f` | `>= 0.0` | Multiplier on `skyPortalRadianceRgb` in `exportToAreaLights()` |
| `iesSlice` / `goboSlice` / `emitterTexSlice` | `uint16_t` | `0xFFFF` | `0..2047` (`0xFFFF`=none) | Packed 16-bit in `AreaLightGpu::meta`; 8-bit (`0xFF`=none) in `StudioLightRecord` |
| `goboFovDeg` | `float` | `60.0f` | `[5..150]` deg | `tan(0.5 * rad)` stored in `goboTanHalfFov` / `dirAndConeParam.w` |
| `flicker` / `flickerSeed` | `FlickerWaveform` / `float` | `Steady` / `0.0f` | `0..5` / scalar | Evaluated identically on CPU and Metal GPU |
| `channelMask` / `shadowExcludeMask` | `uint64_t` | `~0ull` / `0ull` | 64-bit masks | `channelMask` exported to `AreaLightGpu` & `StudioLightRecord` |
| `flags` | `uint8_t` | `Enabled \| CastShadows` | `StudioLightFlags` | Controls visibility, shadow casting, two-sidedness, barn doors, emitters, god-rays |

### 13.6 Photometric Reference Ladder: Real-World Calibration Across `PhysicalSky` & `LightStudio`

Use this reference table (matching `PhysicalSkyAtmosphere.h`, `LightStudio.hpp`, and `LightStudioTest.mm` live proofs) to sanity-check exposure (`EV100`) and scene lighting ratios across all 10+ photometric decades:

| Lighting Regime | Solar / Lunar Geometry | Horizontal Illuminance (`groundLuxSummary.w`) | `lutRadianceScale` | Suggested Camera `EV100` | Representative `LightStudio` Practical |
| --- | --- | ---: | ---: | ---: | --- |
| **Clear Solar Noon** | Sun `80°` elev, clear (`turb = 1.0`) | `~100,000–120,000 lx` (`127,500 lx` TOA) | `64.0` | `14.5–15.0` | `NeutralWhiteFurnace` / exterior daylight bounce |
| **Overcast Rain Storm** | Sun `32°`, `overcast = 0.92`, `turb = 2.8` | `~8,000–18,000 lx` (diffuse dominated) | `64.0` | `9.5` | `StormCloudSoftbox` (`65 nits`), `DistantLightningFlash` (`45,000 lm`) |
| **Golden Hour** | Sun `6°–7.5°`, `turb = 1.6`, `ozone = 1.15` | `~6,000–15,000 lx` (warm Rayleigh+Mie) | `64.0` | `12.2` | `WarmGroundBounce` (`32 nits`, `(0.92, 0.76, 0.56)`) |
| **Ozone Blue Hour (Civil Twilight)** | Sun `-4°`, `ozone = 1.0–1.45` | `~10–150 lx` (vivid cobalt zenith) | `2.0` | `4.5` | `WarmWindowPractical` (`1,800 lm`, `2400 K`) + `CobaltTwilightSky` portal |
| **Caravaggio Chiaroscuro Interior** | Sun `-25°` (exterior dark) | `~1.2 nits` ambient (`~3.8 lx`) | `0.001` | `5.5` | `HighSideClerestoryKey` (`6,200 lm`, barn doors) + `TenebrismShadowFlag` (`0.88`) |
| **Candlelit Interior** | Sun `-28°`, New Moon | `~0.35 nits` ambient | `0.001` | `2.0` | `TaperCandleKey` (`14 cd`, `1900 K`, `CandleDraft`) + `HearthEmberGlow` (`900 lm`) |
| **Full Moonlit Harbor** | Sun `-32°`, Full Moon `46°–75°` (`phase = 1.0`) | `~0.22–0.28 lx` (**`435,897:1`** vs Noon) | `0.01` | `-1.5` | `PierGasLantern` (`180 cd`, `2450 K`, `GasMantle`) + `aurora = 0.35` |
| **Quarter Moon** | Sun `-30°`, Moon `75°` (`phase = 0.5`) | `~0.03–0.06 lx` (`< 30%` Full Moon) | `0.01` | `-3.0` | Opposition-surge physical lunar phase curve |
| **Moonless Starlit + Airglow** | Sun `-30°`, New Moon (`phase = 0.0`) | `~0.0015 lx` (airglow + Milky Way + stars) | `0.001` | `-5.5` | Preserved cleanly with zero FP16 underflow |
| **Total Solar Eclipse** | Sun `80°`, `eclipseCoverage = 1.0` | `< 5%` of Noon (`sunLux *= 0.004` + corona) | `64.0` | `7.5–9.0` | Pearly exponential solar corona (`exp(-48*ang) * 120`) |

---

## 14. Collaborator Metal Binding Safety & Drop-In G-Buffer Shading Snippets (LTC + VSM/PCSS/FOM)

### 14.1 Runtime Metal Binding Isolation Rules

All 13 compute kernels across `AreaIesGoboLights.metal`, `PhysicalSkyAtmosphere.metal`, and `SoftCachedShadows.metal` run inside dedicated `MTLComputeCommandEncoder` passes with private `[[buffer(0..4)]]` and `[[texture(0..4)]]` namespaces, guaranteeing zero binding collisions with scene rasterization passes. When binding their output textures (`ltcMatTexture()`, `ltcAmpTexture()`, `skyViewLut()`, `aerialPerspectiveLut()`, `iblCubemap()`, `vsmPhysicalPoolTexture()`, `transmissiveTexture()`, `fomTexture0()`, `fomTexture1()`) into `Game/Runtime/Runtime.mm` graphics pipelines:
- **NEVER bind** collaborator-reserved **fragment `buffer(15)`**, **fragment `buffer(24)`**, **vertex `buffer(17)` / `buffer(18)`**, or **textures `48–51`**.
- Keep all lighting, sky LUT, and shadow-pool bindings within the designated lighting/district texture slots (`textures 0, 29..36, 39..46`).
- Because `AreaIesGoboLights.h`, `PhysicalSkyAtmosphere.h`, and `SoftCachedShadows.h` are dual C++/Metal headers guarded by `#ifdef __METAL_VERSION__`, downstream fragment/compute shaders can `#include` them directly to reuse `ltcLookupUv`, `ltcIntegrateLocalPolygon`, `areaClipRectWithBarnDoors`, `areaProjectGoboUv`, `areaIesPolarUv`, `skyViewUvFromDir`, `shadowVogelDiskSample`, and `shadowEvaluateFejerFomTransmittance` with **100% bit-exact parity** against the unit-tested GPU kernels!

### 14.2 Drop-In Metal Fragment Helper: Combining Direct LTC Area Illumination, Negative-Fill & Cached VSM/FOM Visibility

```metal
// Direct downstream consumption of AreaIesGoboLights + SoftCachedShadows inside a deferred/forward pass
inline float3 shadeHeroSurfaceWithLightStudio(
    float3 worldPosCm, float3 N, float3 V, float3 albedo, float roughness, float metallic,
    float ambientLum, uint64_t receiverChannelMask,
    float2 shadowUv, float receiverDepth01, uint32_t pixelSeed,
    constant ShadowUniforms& shU, device const VsmPageTableEntry* vsmTable,
    texture2d<float, access::read> vsmPool,
    texture2d<float, access::sample> transTex,
    texture2d<float, access::sample> fomTex0,
    texture2d<float, access::sample> fomTex1,
    float3 directSunRadiance ) {
    constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );
    const float bias = shU.pcssParams.y;

    // 1. Fast branchless 8B VSM page-table depth sample + 4-harmonic Fejer hair transmittance + Beer-Lambert glass
    const float4 tr = transTex.sample( sLin, clamp( shadowUv, float2( 0.0f ), float2( 1.0f ) ) );
    const float3 transRgb = ( receiverDepth01 > tr.a + bias * 0.5f ) ? clamp( tr.rgb, float3( 0.0f ), float3( 1.0f ) ) : float3( 1.0f );

    float fomT = 1.0f;
    if ( shU.modeParams.w > 0.5f ) {
        const float4 f0 = fomTex0.sample( sLin, clamp( shadowUv, float2( 0.0f ), float2( 1.0f ) ) );
        const float4 f1 = fomTex1.sample( sLin, clamp( shadowUv, float2( 0.0f ), float2( 1.0f ) ) );
        fomT = shadowEvaluateFejerFomTransmittance( f0, f1, receiverDepth01 );
    }

    // 2. Contact-hardening PCSS visibility (using identical Vogel-disk offsets from SoftCachedShadows.h)
    const uint32_t bSamples = max( uint32_t( shU.pcssParams.z + 0.5f ), 4u );
    const float lightSize = shU.pcssParams.x;
    const float phi = float( ( pixelSeed * 747796405u ) & 0xFFFFu ) * ( 6.2831853f / 65536.0f );
    float bSum = 0.0f;
    uint32_t bCnt = 0u;
    for ( uint32_t i = 0u; i < bSamples; ++i ) {
        const float2 off = shadowVogelDiskSample( i, bSamples, phi ) * lightSize;
        const float2 cuv = clamp( shadowUv + off, float2( 0.0f ), float2( 0.99999f ) );
        const uint2 vp = min( uint2( cuv * float( shU.vsmDims.x ) ), uint2( shU.vsmDims.x - 1u ) );
        const VsmPageTableEntry e = vsmTable[vp.y * shU.vsmDims.x + vp.x];
        const uint16_t phys = ( e.dynamicPhysPage != kVsmInvalidPage ) ? e.dynamicPhysPage : e.staticPhysPage;
        float dMap = 1.0f;
        if ( phys != kVsmInvalidPage ) {
            const uint2 tile = uint2( uint32_t( phys ) % shU.vsmDims.z, uint32_t( phys ) / shU.vsmDims.z );
            const uint2 px = min( uint2( fract( cuv * float( shU.vsmDims.x ) ) * float( shU.vsmDims.y ) ), uint2( shU.vsmDims.y - 1u ) );
            dMap = vsmPool.read( tile * shU.vsmDims.y + px ).r;
        }
        if ( dMap < receiverDepth01 - bias ) { bSum += dMap; ++bCnt; }
    }
    float opaqueVis = ( bCnt == 0u ) ? 1.0f : 0.0f;
    if ( bCnt > 0u ) {
        const float avgB = bSum / float( bCnt );
        const float pen = clamp( ( max( receiverDepth01 - avgB, 0.0f ) / max( avgB, 0.02f ) ) * lightSize, 0.00025f, lightSize * 2.5f );
        const uint32_t pSamples = max( uint32_t( shU.pcssParams.w + 0.5f ), 4u );
        uint32_t lit = 0u;
        for ( uint32_t i = 0u; i < pSamples; ++i ) {
            const float2 off = shadowVogelDiskSample( i, pSamples, phi + 1.13f ) * pen;
            const float2 cuv = clamp( shadowUv + off, float2( 0.0f ), float2( 0.99999f ) );
            const uint2 vp = min( uint2( cuv * float( shU.vsmDims.x ) ), uint2( shU.vsmDims.x - 1u ) );
            const VsmPageTableEntry e = vsmTable[vp.y * shU.vsmDims.x + vp.x];
            const uint16_t phys = ( e.dynamicPhysPage != kVsmInvalidPage ) ? e.dynamicPhysPage : e.staticPhysPage;
            float dMap = 1.0f;
            if ( phys != kVsmInvalidPage ) {
                const uint2 tile = uint2( uint32_t( phys ) % shU.vsmDims.z, uint32_t( phys ) / shU.vsmDims.z );
                const uint2 px = min( uint2( fract( cuv * float( shU.vsmDims.x ) ) * float( shU.vsmDims.y ) ), uint2( shU.vsmDims.y - 1u ) );
                dMap = vsmPool.read( tile * shU.vsmDims.y + px ).r;
            }
            if ( receiverDepth01 - bias <= dMap ) { ++lit; }
        }
        opaqueVis = float( lit ) / float( pSamples );
    }

    const float3 shadowAtten = float3( opaqueVis ) * transRgb * fomT;
    return directSunRadiance * shadowAtten * albedo * kAreaInvPi + albedo * ambientLum * 0.1f;
}
```
