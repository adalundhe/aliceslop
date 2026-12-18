# Cookbook 4: Cinematography, Physically Based Lighting, Spectral Color & HDR Mastering

> **Scope:** Complete cinematography, look-development, lighting, optical camera emulation, spectral color science, and **Apple XDR 1,600-nit EDR / HDR10 / DCI-P3** mastering cookbook for OrraMetal on **Apple Silicon M5 Max**. Combines **`LightStudio` + `AreaIesGoboLights` + `PhysicalSkyAtmosphere` + `SoftCachedShadows`**, **`RadianceCascades` + `RestirGi` + `SpectralCaustics` + `NeuralRadianceCache` + Default-ON `HybridReflections` / `AaaShadingModels` / `GtaoAndTemporalVisuals`**, **`PhysicalLens` + `OpticalFiltersAndFilm` + `CameraOptics` + `CameraDirector`**, **`ColorManagement` + `SpectralEngine` + `HdrDisplayAndGrading`** (`.cube` LUTs, ACES 2.0 / AgX / Khronos PBR Neutral, GPU Waveform/Parade/CIE Vectorscope), and **`Sequencer`** (`"OSQ1"` v3) playable-to-film timelines.
>
> **Companion Reference Manuals:** [LightStudioAndPhysicalSky.md](../Render/LightStudioAndPhysicalSky.md) · [FrontierLightingAndGi.md](../Render/FrontierLightingAndGi.md) · [RenderGraphVisibilityAndTaa.md](../Render/RenderGraphVisibilityAndTaa.md) · [DefaultHybridReflectionsAndVisuals.md](../Render/DefaultHybridReflectionsAndVisuals.md) · [CinemaCameraOpticsAndFilm.md](../Camera/CinemaCameraOpticsAndFilm.md) · [CinemaFrontierLensSensorPrintAndRigs.md](../Camera/CinemaFrontierLensSensorPrintAndRigs.md) · [SpectralColorAndHdrMastering.md](../Color/SpectralColorAndHdrMastering.md) · [CinematicSequencerManual.md](../Cinematics/CinematicSequencerManual.md)

---

## Table of Contents

1. [Master Scene-Referred-to-XDR Pipeline & Look-Dev Decision Tree](#1-master-scene-referred-to-xdr-pipeline--look-dev-decision-tree)
2. [Direct Lighting & Gaffer Workflows (`LightStudio`, LTC/IES/Gobo, Hillaire Sky & Soft VSM/FOM Shadows)](#2-direct-lighting--gaffer-workflows-lightstudio-ltciesgobo-hillaire-sky--soft-vsmfom-shadows)
3. [Layering Indirect GI, Spectral Caustics, Neural Radiance Cache & Default-ON AAA Visuals](#3-layering-indirect-gi-spectral-caustics-neural-radiance-cache--default-on-aaa-visuals)
4. [Shooting With Cinema Optics: `PhysicalLens`, 8-Slot Matte-Box Filters, Film Emulation & `CameraDirector`](#4-shooting-with-cinema-optics-physicallens-8-slot-matte-box-filters-film-emulation--cameradirector)
5. [Wide-Gamut Color Management, `SpectralEngine` Metamerism & `HdrDisplayAndGrading` Mastering](#5-wide-gamut-color-management-spectralengine-metamerism--hdrdisplayandgrading-mastering)
6. [Playable-to-Film Multi-Track Timelines (`engine::cinematics::Sequencer`)](#6-playable-to-film-multi-track-timelines-enginecinematicssequencer)
7. [Complete Verified 61-Kernel Metal Lighting, Optics & Color Pipeline Reference](#7-complete-verified-61-kernel-metal-lighting-optics--color-pipeline-reference)
8. [Ready-to-Drop Cinema Look-Dev & Apple XDR 1,600-Nit `ORRA_CONFIG_OVERRIDES` Profile](#8-ready-to-drop-cinema-look-dev--apple-xdr-1600-nit-orra_config_overrides-profile)
9. [Apple M5 Max Frame-Time & VRAM Budget Scorecard (Recorded vs. Enforced Gates)](#9-apple-m5-max-frame-time--vram-budget-scorecard-recorded-vs-enforced-gates)
10. [Cinematography, Color Science & HDR Mastering QC Checklist](#10-cinematography-color-science--hdr-mastering-qc-checklist)

---

## 1. Master Scene-Referred-to-XDR Pipeline & Look-Dev Decision Tree

OrraMetal preserves an unbroken **scene-referred linear wide-gamut (`ACEScg AP1`, D60)** color pipeline from calibrated physical luminaires (lumens, candela, lux, nits, EV100, Kelvin+Duv, physical illuminant SPDs) through multi-bounce GI, hardware ray-traced reflections, physical glass optics, and film emulsion — finishing in a **single fused 4K Metal compute pass (`< 0.45 ms` p50)** that applies ACES 1.3 Reference Gamut Compression, ACEScct Log + ASC CDL grading, a 33³ tetrahedral Adobe `.cube` 3D LUT, ACES 2.0 / AgX / Khronos PBR Neutral tone mapping, display ODT encoding, and live GPU color scopes.

### 1.1 Master Scene-Referred Linear → Optics → Apple XDR 1,600-Nit Mastering Pipeline (`flowchart LR`)

```mermaid
flowchart LR
    subgraph DIRECT["1. Scene-Referred Direct & Sky (ACEScg AP1 Linear)"]
        LS["LightStudio (9 Presets + 9 Light-Linking Masks + Gaffer Cards/Flags)"]
        AREA["AreaIesGoboLights (32 KiB LTC + 8 KiB IES + Volumetric Gobos)"]
        SKY["PhysicalSkyAtmosphere (Hillaire 4-LUT <1 MiB + 400,000:1 Sun/Moon)"]
        SHAD["SoftCachedShadows (5.5 MiB VSM Cache + PCSS + Glass + 4-Harm FOM)"]
        LS --> AREA
        LS --> SKY
        LS --> SHAD
    end

    subgraph INDIRECT["2. Indirect GI, Caustics, Neural Cache & Default-ON Visuals"]
        RC["RadianceCascades (4.3 MiB, 5 Casc, Zero Leak, 1-Frame Breach)"]
        RST["RestirGi (20.3 MiB, 100K Lights, Pairwise MIS)"]
        NRC["NeuralRadianceCache (111.4 KiB SLC-Resident Hash + 32x32 FP16 MLP)"]
        CAU["SpectralCaustics (5.25 MiB, 4 Hero Wavelengths + Airy Thin-Film)"]
        VIS["Default-ON Visuals: HybridReflections + 7-Lobe AaaShading + XeGTAO/TSR"]
        LS --> RC
        LS --> RST
        AREA --> VIS
        SKY --> VIS
        SHAD --> VIS
        RC --> VIS
        RST --> VIS
        NRC --> VIS
        CAU --> VIS
    end

    subgraph OPTICS["3. Physical Cinema Camera, Matte-Box & Film (5.44 MiB Heap)"]
        SEQ["Sequencer (OSQ1 v3, 24M Ticks/s) -> CameraDirector Custom Slot 4..15"]
        LENS["PhysicalLens (7 Sensors, 6 Cinema Presets, Focus Breathing, Rack-Focus)"]
        MATTE["OpticalFilterStack (8 Slots: ND, Polarizer, Pro-Mist, Split-Diopter, Streak)"]
        FILM["FilmStockState (9 Stocks: Vision3 500T, Double-X, LogC4, IPP2, Halation)"]
        CPIPE["CameraOpticsPipeline (3-Wave Compute <0.50 ms @ 4K, RG11B10F)"]
        SEQ --> LENS --> MATTE --> FILM --> CPIPE
        VIS --> CPIPE
    end

    subgraph COLOR["4. Spectral Color, Grading, ODT & Scopes (<0.45 ms @ 4K Fused)"]
        SPEC["SpectralEngine (10 Illuminant SPDs 2.1 KiB, Jakob-Hanika Uplift, Metamerism)"]
        RGC["ColorManagement (10 Spaces, CAT16, ACES 1.3 RGC, Oklab/JzAzBz/dE2000)"]
        GRD["HdrMasteringAndScopesEngine: ACEScct Log + ASC CDL + 33^3 .cube LUT (210 KiB)"]
        ODT["Tone Mapper (ACES 2.0 / AgX / Khronos) -> Apple XDR 1,600-nit EDR / HDR10 / DCI-P3"]
        SCOP["Live GPU Scopes (1.25 MiB): Waveform + RGB Parade + CIE 1931 xy + False Color"]
        SPEC --> RGC
        CPIPE --> RGC --> GRD --> ODT
        GRD --> SCOP
    end
```

### 1.2 Look-Dev, Tone Mapper & Display ODT Selection Decision Tree (`flowchart TD`)

```mermaid
flowchart TD
    GOAL["Select Target Delivery & Look-Dev Mode"] --> MODE{"Primary Production Intent?"}

    MODE -- "Calibrated Material / Shader Look-Dev" --> LD_PRESET["Apply LightStudio Studio3PointLookdev or NeutralWhiteFurnace"]
    LD_PRESET --> LD_TM["Use ToneMapperId::kToneMapperKhronosPbrNeutral (0 Hue/Chroma Shift on Albedos)"]
    LD_TM --> LD_FILM["Keep FilmStockId::NeutralLinear (blend_weight: 0.0, outputDisplayP3: 0)"]

    MODE -- "Cinematic Feature / Playable Apple XDR Mastering" --> XDR_PRESET["Apply Motivated LightStudio Preset (GoldenHour / Caravaggio / Noir / MoonlitHarbor)"]
    XDR_PRESET --> XDR_OPT{"Photochemical Film Emulation Desired?"}
    XDR_OPT -- "Yes (Anamorphic / Vision3 500T / Double-X)" --> FILM_ON["Mount PhysicalLens + OpticalFilterStack + FilmStock (Keep outputDisplayP3 = 0!)"]
    XDR_OPT -- "No (Clean Digital Alexa / LogC4)" --> FILM_LOG["Use NeutralLinear or ArriLogC4 + Creative 33^3 .cube Show LUT"]
    FILM_ON --> TM_CHOICE{"Select Tone Mapper (HdrDisplayAndGrading)"}
    FILM_LOG --> TM_CHOICE
    TM_CHOICE -- "Peak HDR 1,600-nit Fidelity & Hue Stability" --> ACES2["ToneMapperId::kToneMapperAces2_0 (CAM16 JMh) + enable_aces_rgc_pre_grade: true"]
    TM_CHOICE -- "Soft Filmic Highlight Desaturation" --> AGX["ToneMapperId::kToneMapperAgX (Sobotka Inset/Outset)"]

    ACES2 --> DISP{"Target Mastering Display?"}
    AGX --> DISP
    LD_FILM --> DISP

    DISP -- "MacBook Pro / Pro Display XDR (up to 1,600 nits)" --> ODT_XDR["kDisplayAppleXdrEdr (Display P3 D65, Linear EDR clamped to live edrHeadroom)"]
    DISP -- "HDR10 TV / Grading Monitor (1,000-4,000 nits)" --> ODT_PQ["kDisplayHdr10PqRec2020 (Rec.2020 D65 + SMPTE ST-2084 PQ)"]
    DISP -- "Broadcast HDR TV" --> ODT_HLG["kDisplayHlgRec2020 (Rec.2020 D65 + ARIB STD-B67 HLG)"]
    DISP -- "Theatrical Digital Cinema Projector" --> ODT_DCI["kDisplayDciP3Theater (DCI-P3 D63, gamma 2.6)"]
    DISP -- "SDR Video / Desktop Web" --> ODT_SDR["kDisplayRec709Bt1886 (gamma 2.4, 0.05 nits) or kDisplaySrgbIec"]

    ODT_XDR --> VERIFY["Verify on Live GPU Scopes (0 OOG Magenta, Clipped < 1%, Crushed < 2%)"]
    ODT_PQ --> VERIFY
    ODT_HLG --> VERIFY
    ODT_DCI --> VERIFY
    ODT_SDR --> VERIFY
```

### 1.2.1 Complete Single-Frame Lighting → Optics → XDR Mastering Sequence (`sequenceDiagram`)

```mermaid
sequenceDiagram
    participant CPU as CPU Director (LightStudio + Sequencer + CameraDirector)
    participant SKY as PhysicalSky & SoftCachedShadows (VSM/PCSS/FOM)
    participant GI as Indirect GI (RadianceCascades + ReSTIR + NRC + Caustics)
    participant VIS as Default-ON Visuals (HybridRefl + AaaShading + XeGTAO/TSR)
    participant OPT as CameraOpticsPipeline (5.44 MiB Heap, 3 Waves)
    participant HDR as HdrMasteringAndScopesEngine (Fused 4K ODT + Scopes)

    CPU->>CPU: SequencePlayer::step -> applyToCameraDirector(customSlot 4..15)
    CPU->>CPU: LightStudio exports to Area, ReSTIR, RC & ClusteredPBR (64-bit masks)
    CPU->>SKY: sky.encodeUpdate (<150 us) + VsmPageCache dirty-only jobs (0 static rebuilds)
    SKY->>GI: Feed skyViewLut + live 6-mip IBL + shadow transmittance/FOM
    GI->>GI: rcTraceAndMerge (BilinearFix) + restir 5-pass + nrcTrain/Infer (111 KiB) + Caustics
    GI->>VIS: Feed diffuse GI + 100K-light direct + spectral caustics
    VIS->>VIS: Half-res XeGTAO (<0.15 ms) + HybridReflections (virtual-hit <0.5 px) + 7-Lobe AAA + SSS
    VIS->>OPT: Hand off scene-referred linear ACEScg AP1 HDR buffer
    OPT->>OPT: Wave 1 Prefilter -> Wave 2 QuarterBokeh + GlareFused -> Wave 3 Composite (<0.50 ms)
    OPT->>HDR: Hand off optically filtered linear frame (outputDisplayP3 = 0!)
    HDR->>HDR: Fused gradeOdtAndScopesKernel: RGC -> ACEScct/CDL -> 33^3 .cube -> ACES 2.0 -> XDR EDR (<0.45 ms)
    HDR-->>CPU: ScopeSummaryStats (8,294,400 px exact accounting: clipped / OOG / crushed)
```

### 1.3 Four Critical Pipeline Gotchas to Avoid Up Front

1. **Inverted Tone-Mapper Enum IDs (`PostProcess.h` vs. `HdrDisplayAndGrading.h`):**
   - `engine::render::post::ToneMapperMode` (`PostProcess.h`): `kToneMapperAgX = 0u`, `kToneMapperACES2 = 1u`.
   - `engine::color::ToneMapperId` (`HdrDisplayAndGrading.h`): **`kToneMapperAces2_0 = 0u`**, **`kToneMapperAgX = 1u`**, `kToneMapperKhronosPbrNeutral = 2u`, `kToneMapperNone = 3u`.
   - *Rule:* Never cast raw `uint32_t` tone-mapper IDs across `engine::render::post` and `engine::color`!
2. **Prevent Double Color-Space Conversion:** When `HdrMasteringAndScopesEngine` owns the final ODT pass (recommended for all HDR/XDR and look-dev grading), keep `FilmStockState::outputDisplayP3 = 0u` (`optical_filters_and_film_config.json` defaults `output_display_p3: false`).
3. **Exact Disk JSON Defaults vs. C++ Struct Defaults:**
   - `physical_sky_atmosphere_config.json` sets `"sky_raymarch_steps": 24` (whereas C++ struct default is `32`).
   - `spectral_engine_config.json` sets `"gpu_polish_iters": 10` (whereas C++ struct default is `3`).
   - `neural_radiance_cache_config.json` sets `mini_batches_per_frame: 1`, `mlp_learning_rate: 0.016`, `adam_beta1: 0.88`, `adam_beta2: 0.98`, `ema_alpha: 0.50`.
   - `camera_director_config.json` sets `default_film_stock: "neutral_linear"`, `film_blend_weight: 0.0`, while standalone `optical_filters_and_film_config.json` sets `"kodak_vision3_500t"`, `blend_weight: 1.0`.
4. **`Sequencer` → `CameraDirector` Layer Slot:** Always allocate a custom layer slot (`4..15`) via `camDirector.addCustomLayer(...)` — check that the handle is not `engine::camera::kInvalidCameraLayer` (`UINT32_MAX`; `SequencePlayer::applyToCameraDirector` guards `director.isValidLayerHandle(customLayerSlot)` and cleanly no-ops on invalid handles, and **never** pass slot `0u` or you will overwrite built-in `FollowSpringArm`)!

---

## 2. Direct Lighting & Gaffer Workflows (`LightStudio`, LTC/IES/Gobo, Hillaire Sky & Soft VSM/FOM Shadows)

### 2.1 All 9 Calibrated `LightStudio` Presets (`Engine/Render/Lighting/LightStudio.hpp`)

`engine::render::lighting::LightStudio` lets lighting artists switch between nine physically calibrated lighting setups in one call (`studio.applyPreset(LightingPreset::...)`) and sculpt further with real-set gaffer tools (`BounceCard`, `NegativeFillFlag`, `SkyPortal`, barn doors, IES fixtures, Gobos, and 64-bit light linking):

| Preset (`LightingPreset`) | JSON Key | Sun / Moon & Sky | Target EV100 / Ambient | Pre-Built Studio Rig Lights & Gaffer Tools |
| --- | --- | --- | --- | --- |
| `GoldenHour` | `"golden_hour"` | Sun `7.5°` el / `245°` az, turb `1.6`, ozone `1.15`, overcast `0.08` | `12.2` / `8.0 nits` | `GoldenSun` (Dir `14,000 lx`, `3400K`) + `WarmGroundBounce` (`BounceCard` `220×140 cm`, `32 nits`) |
| `BlueHourOzone` | `"blue_hour_ozone"` | Sun `-4°`, ozone `1.45`, moon `28°` (phase `0.35`) | `4.5` / `2.4 nits` | `CobaltTwilightSky` (`SkyPortal` `9800K`, gain `1.25`) + `WarmWindowPractical` (Rect `2400K`, `1800 lm`) |
| `OvercastRainStorm` | `"overcast_rain_storm"` | Sun `32°`, overcast `0.92`, turb `2.8` | `9.5` / `14.0 nits` | `StormCloudSoftbox` (Rect `6900K` Duv `+0.004`, `65 nits`) + `DistantLightningFlash` (`45,000 lm`, `11,500K`, `kFlickerLightningBolt`) |
| `CandlelitInterior` | `"candlelit_interior"` | Sun `-28°` | `2.0` / `0.35 nits` | `TaperCandleKey` (Point `14 cd`, `1900K`, `kFlickerCandleDraft`) + `HearthEmberGlow` (Disk `900 lm`, `2100K`) + `NightMullionWindow` (`SkyPortal` `8500K`, gain `0.45`) |
| `MoonlitHarbor` | `"moonlit_harbor"` | Sun `-32°`, full moon `46°` (`phase=1.0`), stars `1.0`, aurora `0.35` | `-1.5` / `0.08 nits` | `FullMoonKey` (Dir `0.25 lx`, `7600K`) + `PierGasLantern` (`IesGoboFixture` `180 cd`, `2450K`, `kFlickerGasMantle`) |
| `CaravaggioChiaroscuro` | `"caravaggio_chiaroscuro"` | Sun `-25°` | `5.5` / `1.2 nits` | `HighSideClerestoryKey` (Rect `3200K`, `6200 lm`, barn doors `0.42/0.28 rad`) + `TenebrismShadowFlag` (`NegativeFillFlag` `180×220 cm`, absorb `0.88`) + `SubtleEyeCatchlight` (Spot `28 cd`, `4600K`, linked **`kHeroEyeChannel`**, `castShadows=false`) |
| `NoirStreetlampFog` | `"noir_streetlamp_fog"` | Sun `-22°`, moon `22°`, turb `3.2` | `3.2` / `0.25 nits` | `AlleyStreetlamp` (`IesGoboFixture` `2400 cd`, `2850K` Duv `-0.004`, gobo 0, `58°`, volumetric) + `WetSignageNeon` (Tube `r=3.5 cm`, `850 nits`, cyan, `kFlickerFluorescentBallast`) |
| `Studio3PointLookdev` | `"studio_3point_lookdev"` | Sun `45°`, overcast `0.35` | `10.0` / `4.0 nits` | `KeySoftbox45` (Rect `5400K`, `9000 lm`) + `FillReflectorCard` (`BounceCard` `38 nits`) + `HairShoulderRim` (Rect `6400K`, `5500 lm`, linked `kLightChannelHeroBody \| kLightChannelHeroRim`) |
| `NeutralWhiteFurnace` | `"neutral_white_furnace"` | Sun `90°`, overcast `1.0` | `10.0` / `0.0 nits` | `WhiteFurnaceCanopy` (Rect `12000×12000 cm`, `{1,1,1}`, `1.0 nits`, two-sided, `castShadows=false`) |

### 2.2 64-Bit Light Linking Channels & Fluent Gaffer Authoring

OrraMetal defines `kLightChannelAll (~0ull)` plus 8 dedicated bit masks (`kLightChannelDefault`, `kLightChannelHeroBody`, `kHeroEyeChannel`, `kLightChannelHeroRim`, `kLightChannelEnvironment`, `kLightChannelFoliage`, `kLightChannelVolumetrics`, `kLightChannelTransmissive`), exported simultaneously to all four downstream lighting backends (`AreaIesGoboLights`, `RestirGi`, `RadianceCascades`, and `ClusteredPBR`):

```cpp
#include "Engine/Render/Lighting/LightStudio.hpp"
#include "Engine/Render/Lighting/AreaIesGoboLights.hpp"
#include "Engine/Render/Lighting/PhysicalSkyAtmosphere.hpp"
#include "Engine/Render/Lighting/SoftCachedShadows.hpp"

using namespace engine::render::lighting;

void authorCaravaggioHeroPortraitRig(
    engine::core::ConfigRegistry& configs,
    AreaIesGoboLightsEngine& areaEngine,
    PhysicalSkyAtmosphereEngine& skyEngine,
    SoftCachedShadowsEngine& shadowEngine,
    std::string_view iesLm63Text) {

    const auto studioCfg = *engine::core::requireConfigOrThrow(LightStudioConfig::loadDefaultConfig(configs));
    LightStudio studio(studioCfg);

    // 1. Start from CaravaggioChiaroscuro (barn-doored key + negative fill flag + eye catchlight):
    studio.applyPreset(LightingPreset::CaravaggioChiaroscuro);

    // 2. Add a stained-glass gobo practical casting volumetric shafts & colored Beer-Lambert shadow:
    studio.addIesGoboFixture("CathedralLantern")
        .at({ -240.0f, 180.0f, 310.0f })
        .aimAt({ 0.0f, 0.0f, 155.0f })
        .candela(1850.0f)
        .kelvin(2650.0f, /*duv=*/-0.003f)
        .ies(/*slice=*/0u)
        .gobo(/*slice=*/0u, /*fovDeg=*/52.0f, /*volumetric=*/true)
        .flicker(kFlickerGasMantle, /*seed=*/42u)
        .castShadows(true)
        .commit();

    // 3. Add a hero-only cool rim light that never pollutes background architecture:
    studio.addRectLight("HeroHairRim")
        .at({ 160.0f, -140.0f, 225.0f })
        .aimAt({ 0.0f, 0.0f, 165.0f })
        .size(90.0f, 45.0f)
        .lumens(4200.0f)
        .kelvin(6800.0f)
        .linkChannel(kLightChannelHeroBody | kLightChannelHeroRim)
        .invisibleToCamera(true)
        .commit();

    // 4. Parse LM-63 IES profile (8 KiB 64x64 R16F) + generate procedural stained-glass gobo:
    auto iesRes = parseIesLm63(iesLm63Text);
    if (iesRes) areaEngine.uploadIesProfile(0u, iesRes.value());
    areaEngine.uploadGoboRgba8(0u, buildProceduralGoboRgba8(ProceduralGoboPattern::StainedGlassRose, 128u));

    // 5. Export one authored rig simultaneously to ALL 4 lighting backends:
    std::vector<AreaLightGpu> areaLights;
    std::vector<simd_float4> polyVerts;
    std::vector<RestirLight> restirLights;
    std::vector<RcPrimitive> rcPrimitives;
    std::vector<engine::render::pbr::ClusterLight> clusterLights;

    studio.exportToAreaLights(areaLights, polyVerts);
    studio.exportToRestirLights(restirLights);
    studio.exportToRadiancePrimitives(rcPrimitives);
    studio.exportToClusterLights(clusterLights);
    areaEngine.uploadLights(areaLights, polyVerts);
    (void)skyEngine; (void)shadowEngine;
}
```

### 2.3 Physical Sky (400,000:1 Sun-to-Moon Range) & Zero-Static-Rebuild Soft Shadows

- **`PhysicalSkyAtmosphereEngine` (`< 1 MiB` total VRAM, ~816 KiB):** Uses Hillaire 2020 4-LUTs (`256×64` Transmittance, `32×32` Multi-Scatter, `192×108` SkyView, `32³` Aerial Perspective) + live 6-mip `64×64×6` GGX IBL cubemap + `160 B` L2 RGB SH (`skyUpdate` gate **`< 120 µs`** LUTs, **`< 150 µs`** with live IBL). `SkyAtmosphereState::toUniforms()` automatically scales FP16 LUT range (`64.0 → 2.0 → 0.01 → 0.001`) so both `127,500 lx` midday sun and `0.25 lx` full moon (`400,000:1` ratio) retain full FP16 precision without underflow or overflow.
- **`SoftCachedShadowsEngine` (`~5.5 MiB` total VRAM):** Virtual Shadow Map (`32×32` virtual pages backed by `8×8 × 128² R32F` physical pool = `4.0 MiB`) caches static architectural shadows (`staticPagesRendered == 0` when only dynamic characters move!), pairs with PCSS variable penumbra (`16` blocker / `24` PCF samples), Beer–Lambert stained-glass transmission (`256² RGBA16F` = `512 KiB`), and 4-harmonic Fejér-monotonic `(4/5, 3/5, 2/5, 1/5)` Fourier Opacity Maps (`2× 256² RGBA16F` = `1.0 MiB`) for soft, Gibbs-ringing-free hero hair shadows.

### 2.4 Real-Time Twilight-to-Full-Moon Sky Transition & Dirty-Only VSM Caching

```cpp
#include "Engine/Render/Lighting/PhysicalSkyAtmosphere.hpp"
#include "Engine/Render/Lighting/SoftCachedShadows.hpp"

using namespace engine::render::lighting;

void updateTwilightSkyAndCachedShadows(
    PhysicalSkyAtmosphereEngine& skyEngine,
    SoftCachedShadowsEngine& shadowEngine,
    SkyAtmosphereState& skyState,
    float latitudeDeg,
    uint32_t dayOfYear,
    float solarHour24,          // e.g., 19.65f (Blue Hour -> Moonlit Harbor transition)
    simd_float4 heroMovingBoundsUv,
    bool architectureChanged) {

    // 1. Compute astronomical ephemeris & enable ozone + stars + subtle aurora:
    const CelestialAngles sunAngles = skyComputeSolarEphemeris(latitudeDeg, dayOfYear, solarHour24);
    skyState.sunDirection     = skyDirectionFromElevAzDeg(sunAngles.elevationDeg, sunAngles.azimuthDeg);
    skyState.moonDirection    = skyDirectionFromElevAzDeg(/*el=*/42.0f, /*az=*/210.0f);
    skyState.moonPhase01      = 1.0f; // Full moon (exact 400,000:1 sun-to-moon illuminance ratio!)
    skyState.ozoneMultiplier  = 1.45f; // Chappuis ozone band boosts twilight B/R > 1.15x
    skyState.flags            = kSkyFlagMultiScattering | kSkyFlagOzone |
                                kSkyFlagStarsAndMilkyWay | kSkyFlagAurora;

    // 2. Update VSM page cache: static architectural pages stay 100% cached (staticPagesRendered == 0)
    //    unless a building collapses or sun angle shifts past threshold!
    VsmPageCache& cache = shadowEngine.pageCache();
    cache.beginFrame();
    if (architectureChanged) {
        cache.invalidateAllStatic();
    }
    cache.markDynamicUvBounds(heroMovingBoundsUv.x, heroMovingBoundsUv.y,
                              heroMovingBoundsUv.z, heroMovingBoundsUv.w);
    cache.requestUvRegion(0.0f, 0.0f, 1.0f, 1.0f);

    // 3. Register colored stained glass (Beer-Lambert) + hair FOM casters (zero Gibbs ringing):
    std::vector<ShadowCasterGpu> casters;
    casters.push_back(makeOpaqueBoxCaster({ 0.f, 0.f, 100.f }, { 50.f, 50.f, 100.f }, kShadowCasterStatic));
    casters.push_back(makeTransmissiveGlassCaster(
        { -180.f, 0.f, 180.f }, { 8.f, 60.f, 120.f }, /*absorptionSigma=*/{ 0.15f, 1.40f, 2.20f }));
    casters.push_back(makeFomVolumeSlabCaster(
        { 0.f, 0.f, 165.f }, { 16.f, 16.f, 22.f }, /*opticalDepth=*/1.8f));
    shadowEngine.uploadCasters(casters);
    (void)skyEngine;
}
```

---

## 3. Layering Indirect GI, Spectral Caustics, Neural Radiance Cache & Default-ON AAA Visuals

OrraMetal lets studios layer four complementary indirect transport systems plus three **default-ON** AAA visual stacks inside **~10×–38× less VRAM than UE 5.9 Lumen**:

| System | VRAM Footprint | Temporal / Noise Behavior | Best Used For | Key Physical / Config Guardrail |
| --- | ---: | --- | --- | --- |
| **`RadianceCascades`** | **~4.3 MiB** (`128×128×1`, 5 casc) | **0.000000** stochastic variance; **1-frame** wall-breach response | Interior/exterior diffuse GI with instant door/wall/torch response | Keep `enable_bilinear_fix: true` (`< 1e-3` thin-wall leak); **`probe_grid_x/y` MUST be divisible by `2^(num_cascades - 1)`** |
| **`RestirGi`** | **~20.3 MiB** (`640×360` + 100K lights) | `> 50×` variance reduction vs. 1-sample MC; Pairwise MIS `< 3.5%` | City streets, markets, torches, and neon signage with **10,000–131,072 lights** | Keep `enable_visibility_pass: true` (`0.0` shadow leak) & `enable_unbiased_mis: true` |
| **`NeuralRadianceCache`** | **`111.375 KiB`** exact (SLC-resident!) | Self-bootstrapping online Adam training (`p50 < 250 µs` train / `< 300 µs` infer) | Cheap multi-bounce path termination & fast dynamic relighting | Default JSON: `mini_batches_per_frame: 1`, `mlp_learning_rate: 0.016`, `ema_alpha: 0.50` |
| **`SpectralCaustics`** | **~5.25 MiB** (`512²`) | Flux-conserving (`< 0.5%` error), 4 hero wavelengths `[380, 780]` nm | Sunlit water pools, leaded glass windows, diamond/crystal prisms, oil slicks | 5 `ThinFilmPreset`s (`OilOnWetPavement`, `SoapFilm`, `BeetleChitin`, `WetSilkBrocade`, `HeatTemperedSteel`) |
| **`HybridReflections`** *(Default-ON)* | **~20.7 MiB** (1080p) / **~83 MiB** (4K half-res) | Hi-Z SSR + indirect HW RT missed-ray fallback + SVGF à-trous | Wet cobble puddles, mirrors, tempered steel, off-screen behind-camera reflections | Keep `enable_virtual_hit_reprojection: true` (`< 0.5 px` parallax vs. `> 25 px` surface motion) & `R + T <= 1.0` |
| **`AaaShadingModels`** *(Default-ON)* | **0 MiB** persistent (`8.3 MiB` 1080p trans.) | 7 white-furnace-verified lobes (`E <= 1.005`) | Skin (Burley SSS), Marschner strand hair, silk sheen, brushed metal, clearcoat, thin-film | 16×16 TG atomic early-out skips non-skin tiles automatically |
| **`GtaoAndTemporalVisuals`** *(Default-ON)* | **~25.5 MiB** (1080p) | Half-res XeGTAO **`< 0.15 ms`**, reactive TSR, `128×72×64` God-Rays | Grounded contact micro-shadows, bent-normal diffuse/spec occlusion, ghost-free hair/rain TSR | Always populate reactive mask (`r=hair, g=rain, b=wetSpec`) before `tsrReactiveResolveKernel` |

### 3.1 Encoding the Layered Lighting + Visuals Frame (Objective-C++ / Metal)

```objc++
#include "Engine/Render/Lighting/PhysicalSkyAtmosphere.hpp"
#include "Engine/Render/Lighting/SoftCachedShadows.hpp"
#include "Engine/Render/Lighting/RadianceCascades.hpp"
#include "Engine/Render/Lighting/RestirGi.hpp"
#include "Engine/Render/Lighting/SpectralCaustics.hpp"
#include "Engine/Render/Neural/NeuralRadianceCache.hpp"
#include "Engine/Render/Visuals/HybridReflections.hpp"
#include "Engine/Render/Visuals/AaaShadingModels.hpp"
#include "Engine/Render/Visuals/GtaoAndTemporalVisuals.hpp"

void encodeLayeredLightingAndDefaultVisuals(
    id<MTLCommandBuffer> cmdBuf,
    engine::render::lighting::PhysicalSkyAtmosphereEngine& sky,
    const engine::render::lighting::SkyAtmosphereState& skyState,
    engine::render::lighting::SoftCachedShadowsEngine& shadows,
    engine::render::lighting::RadianceCascadesEngine& rc,
    engine::render::lighting::RestirGiEngine& restir,
    engine::render::neural::NeuralRadianceCacheEngine& nrc,
    engine::render::visuals::HybridReflectionsPipeline& refl,
    engine::render::visuals::GtaoAndTemporalVisualsPipeline& gtaoTsr,
    uint32_t frameIdx) {

    // 1. Update Hillaire 4-LUT Physical Sky + live 6-mip IBL (< 150 us) & dirty-only VSM pages:
    sky.encodeUpdate(cmdBuf, skyState, /*rebuildAtmosphereProfile=*/(frameIdx == 0u), /*updateIbl=*/true);
    shadows.encodeUpdateShadowMaps(cmdBuf);

    // 2. Indirect diffuse GI: zero-noise RadianceCascades (5 cascades, Bilinear Fix) +
    //    ReSTIR many-light resampling + SLC-resident 111.4 KiB NeuralRadianceCache:
    rc.encodeUpdate(cmdBuf);
    restir.encodeFrame(cmdBuf, frameIdx);
    nrc.encodeTrainStep(cmdBuf, /*sampleCount=*/2048u, /*useSelfBootstrap=*/true);
    nrc.encodeInference(cmdBuf);

    // 3. Default-ON Half-Res XeGTAO (< 0.15 ms) + Contact Shadows + Hybrid SSR/HW-RT Reflections:
    gtaoTsr.encodeGtaoAndBentNormals(cmdBuf);
    gtaoTsr.encodeContactMicroShadows(cmdBuf);
    refl.encodeExecute(cmdBuf);

    // 4. Cloud-shadow volumetric God-Rays + Reactive TSR (zero hair/rain ghosting):
    gtaoTsr.encodeCloudGodRayFroxels(cmdBuf);
    gtaoTsr.encodeReactiveTsr(cmdBuf);
}
```

### 3.2 Spectral Caustics & Calibrated Airy Thin-Film Interference Presets

When shooting sunlit puddles, crystal goblets, wet silk brocade, or tempered steel blades, pair `SpectralCausticsEngine` (`5.25 MiB` @ `512²`, 4 Wilkie hero wavelengths across `[380, 780]` nm with `< 0.5%` flux conservation error) with its five built-in `ThinFilmPreset` factories:

```cpp
#include "Engine/Render/Lighting/SpectralCaustics.hpp"

using namespace engine::render::lighting;

void configureCausticsAndThinFilmBench(
    SpectralCausticsEngine& causticEngine,
    std::vector<ThinFilmQuery>& outThinFilmQueries) {

    // Select optical dispersion medium (Water n_d=1.333, CrownGlass 1.517, FlintGlass 1.648, Diamond 2.417):
    causticEngine.setMedium(OpticalMediumId::FlintGlass);
    causticEngine.setColorSpace(SpectralColorSpace::AcesCg);
    causticEngine.setFlags(kCausticFlagFresnel | kCausticFlagDispersion);

    // Sample all 5 physically calibrated thin-film interference presets:
    const ThinFilmPreset oilPuddle = makeOilOnWetPavementPreset();
    const ThinFilmPreset soapFilm  = makeSoapFilmPreset();
    const ThinFilmPreset chitin    = makeBeetleChitinPreset();
    const ThinFilmPreset wetSilk   = makeWetSilkBrocadePreset();
    const ThinFilmPreset heatSteel = makeHeatTemperedSteelPreset();

    for (const ThinFilmPreset& p : { oilPuddle, soapFilm, chitin, wetSilk, heatSteel }) {
        ThinFilmQuery q{};
        q.cosThetaAndFilmNm = { 0.866f, p.filmThicknessNm, p.filmIor, p.substrateIor };
        outThinFilmQueries.push_back(q);
    }
    // Dispatch causticEngine.encodeCaustics(cmdBuf) + causticEngine.encodeThinFilmBatch(cmdBuf)!
}
```

### 3.3 Initializing `RadianceCascades`, `RestirGi` (100K-Light Alias Table) & `NeuralRadianceCache`

When lighting dense city markets or torch-lit cathedrals, combine `RadianceCascades` (noise-free diffuse bounce), `RestirGi` (O(1) importance resampling over up to `131,072` lights via `buildRestirAliasTable`), and the `111.375 KiB` `NeuralRadianceCache` (fast secondary multi-bounce termination):

```cpp
#include "Engine/Render/Lighting/RadianceCascades.hpp"
#include "Engine/Render/Lighting/RestirGi.hpp"
#include "Engine/Render/Neural/NeuralRadianceCache.hpp"

using namespace engine::render::lighting;
using namespace engine::render::neural;

void initializeIndirectLightingStack(
    id<MTLDevice> device,
    const engine::core::ConfigRegistry& configs,
    const std::vector<RcPrimitive>& rcPrims,
    const std::vector<RestirLight>& sceneLights,
    RadianceCascadesEngine& rcEngine,
    RestirGiEngine& restirEngine,
    NeuralRadianceCacheEngine& nrcEngine) {

    // 1. RadianceCascades (~4.3 MiB @ 128x128x1, 5 cascades, Bilinear Fix ON -> 0 thin-wall leak):
    const auto rcCfg = *engine::core::requireConfigOrThrow(RadianceCascadesConfig::loadDefaultConfig(configs));
    // Verify divisibility invariant before init: 128 % 2^(5-1) == 128 % 16 == 0!
    assert((rcCfg.probeGridX % (1u << (rcCfg.numCascades - 1u))) == 0u);
    rcEngine.initialize(device, rcCfg);
    rcEngine.uploadPrimitives(rcPrims);
    rcEngine.resetMultiBounceHistory();

    // 2. ReSTIR DI/GI (~20.3 MiB @ 640x360 + 100K lights; 781 KiB O(1) Walker alias table):
    const auto rstCfg = *engine::core::requireConfigOrThrow(RestirGiConfig::loadDefaultConfig(configs));
    restirEngine.initialize(device, rstCfg);
    std::vector<RestirAliasEntry> aliasTable;
    buildRestirAliasTable(sceneLights, aliasTable);
    restirEngine.uploadLightsAndAliasTable(sceneLights, aliasTable);

    // 3. NeuralRadianceCache (exact 114,048 B = 111.375 KiB: 16,768 B infer + 97,280 B Adam train):
    const auto nrcCfg = *engine::core::requireConfigOrThrow(NeuralRadianceCacheConfig::loadDefaultConfig(configs));
    const NrcMemoryFootprint fp = computeNrcMemoryFootprint();
    assert(fp.totalBytes == 114048u); // Guaranteed L2/SLC-resident on Apple M5 Max!
    nrcEngine.initialize(device, nrcCfg);
    nrcEngine.resetWeights(/*seed=*/0x1337u);
}
```

---

## 4. Shooting With Cinema Optics: `PhysicalLens`, 8-Slot Matte-Box Filters, Film Emulation & `CameraDirector`

OrraMetal replaces fake post-process "blur + vignette" sliders with real optical physics compiled into a **single private `5.44 MiB` `MTLHeap` (`< 6.5 MiB` aligned @ 4K — `>= 24×` leaner than UE 5.9's `~160 MiB` cinema buffers)** executing in **`< 0.50 ms` p50 @ 4K** on Apple M5 Max across 3 concurrent compute waves and 3 function-constant PSO tiers (`Full`, `Cinema`, `Lean`).

### 4.1 The 7 Physical Sensor Gates & 6 Iconic Cinema Lens Presets (`PhysicalLens.hpp`)

| Sensor Gate (`SensorFormatId`) | Dimensions (`mm`) | Pitch (`µm`) | Base ISO / DR | Shutter Readout |
| --- | ---: | ---: | ---: | --- |
| `Super35_3Perf` (`"super35_3perf"`) | `24.89 × 13.86` | `6.48` | ISO 800 / 15.0 st | Rolling `6.9 ms` |
| `FullFrame_36x24` (`"full_frame_36x24"`) | `36.00 × 24.00` | `5.95` | ISO 800 / 15.5 st | Global `8.0 ms` |
| `VistaVision` (`"vista_vision"`) | `37.72 × 25.17` | `5.00` | ISO 800 / 16.0 st | Rolling `7.5 ms` |
| `ArriAlexa65` (`"arri_alexa_65"`) | `54.12 × 25.58` | `8.25` | ISO 800 / 14.5 st | Rolling `6.5 ms` |
| `Imax70mm_15Perf` (`"imax_70mm_15perf"`) | `70.41 × 52.63` | `4.50` | ISO 500 / 15.5 st | Global `0.0 ms` |
| `MicroFourThirds` (`"micro_four_thirds"`) | `17.30 × 13.00` | `3.75` | ISO 400 / 13.5 st | Rolling `10.5 ms` |

| Cinema Lens Preset (`LensPresetId`) | Gate | Focal / T-Stop | Iris Blades | Squeeze / Mumps | `k1` Distort / Abbe `Vd` | Focus Breathing |
| --- | --- | --- | ---: | --- | --- | ---: |
| `Anamorphic40mmT2` | Super35 | `40 mm T2.0` (`τ=0.88`) | 7 (`curv=0.15`) | **`2.0×` / `0.18`** | `-0.055` / `48.0` | `0.85` |
| `CookeS4_50mmT2` | FullFrame | `50 mm T2.0` (`τ=0.93`) | 8 (`curv=0.45`) | Spherical `1.0×` | `-0.012` / `64.17` | `0.20` |
| `MasterPrime35mmT1_3` | FullFrame | `35 mm T1.3` (`τ=0.96`) | 9 (`curv=0.65`) | Spherical `1.0×` | `-0.004` / `92.0` (APO) | `0.05` |
| `ParfocalZoom24_70T2_8` | FullFrame | `24–70 mm T2.8` (`τ=0.85`) | 9 (`curv=0.40`) | Spherical `1.0×` | `-0.025` / `60.0` | `0.55` |
| `Telephoto70_200T2_8` | FullFrame | `70–200 mm T2.8` (`τ=0.84`) | 11 (`curv=0.55`) | Spherical `1.0×` | `+0.018` / `78.0` | `0.40` |
| `UltraWide16mmT2_8` | FullFrame | `16 mm T2.8` (`τ=0.90`) | 9 (`curv=0.35`) | Spherical `1.0×` | `-0.095` / `55.0` | `0.35` |

### 4.2 Authoring a 40 mm Anamorphic Shot With Matte-Box Filters & Vision3 500T Emulsion

```cpp
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Camera/OpticalFiltersAndFilm.hpp"
#include "Engine/Camera/CameraDirector.hpp"

using namespace engine::camera;

CameraOpticsGpuPacket shootAnamorphicNoirCloseUp(
    CameraDirector& director,
    uint32_t width, uint32_t height,
    simd_float3 sunDir,
    uint32_t frameIdx,
    float dtSec) {

    // 1. Mount 40mm T2.0 2x Anamorphic lens (with mumps, 7-blade oval bokeh, 0.85 breathing):
    PhysicalLensState lens = PhysicalLensState::preset(LensPresetId::Anamorphic40mmT2);
    lens.shutterAngleDeg   = 180.0f; // Classic 1/48 s @ 24 fps or 1/120 s @ 60 fps motion blur
    lens.iso               = 500.0f;

    // 2. Pull smooth diopter-space rack focus from foreground raindrop (1.1 m) to hero eye (2.4 m):
    director.beginRackFocus(/*fromM=*/1.1f, /*toM=*/2.4f, /*durSec=*/0.85f);

    // 3. Load up to 8 physical matte-box filters (264 B stack, exact Fresnel/Rayleigh physics):
    OpticalFilterStack matteBox{};
    matteBox.push(OpticalFilterSlot::makePolarizer(
        /*rotRad=*/1.5708f, /*eff=*/0.94f, /*skyStr=*/0.65f, /*glareStr=*/0.90f, /*ior=*/1.333f));
    matteBox.push(OpticalFilterSlot::makeDiffusion(DiffusionPreset::BlackProMist_1_4, 1.0f));
    matteBox.push(OpticalFilterSlot::makeStreakOrStarburst(
        StreakPreset::AnamorphicBlue, /*intensity=*/0.42f, /*angleRad=*/0.0f, /*length=*/0.85f));
    matteBox.push(OpticalFilterSlot::makeSplitDiopter(
        /*power=*/2.0f, /*splitPos=*/0.0f, /*splitAngleRad=*/0.0f, /*seamSoftness=*/0.06f, /*nearSide=*/-1.0f));

    // 4. Emulate Kodak Vision3 500T photochemical H&D curve + crimson halation + grain
    //    (IMPORTANT: keep outputDisplayP3 = 0u because HdrMasteringAndScopesEngine owns the ODT!):
    FilmStockState film = FilmStockState::preset(FilmStockId::KodakVision3_500T, /*blendWeight=*/1.0f);
    film.outputDisplayP3 = 0u;
    // Also available: KodakVision3_250D, KodakDoubleX_5222 (B&W), FujiEterna_500T,
    // Kodachrome_64, Technicolor_3Strip, ArriLogC4, RedIPP2, NeutralLinear.

    // 5. Compile into 512 B CameraOpticsUniforms GPU packet (0 heap allocations):
    CameraOpticsSceneContext ctx{};
    ctx.sunDirectionWorld = sunDir;
    ctx.frameIndex        = frameIdx;
    ctx.dtSec             = dtSec;
    return buildCameraOpticsGpuPacket(lens, matteBox, film, width, height, ctx);
}
```

### 4.3 Complete Matte-Box Filter Slot Factories & 9 Photochemical Film Stocks Reference

| `OpticalFilterSlot` Factory | Presets / Physical Parameters | Visual Effect on Scene-Referred HDR |
| --- | --- | --- |
| `makeNeutralDensity(od)` | `od = 0.3` per stop (`ND 0.9` = 3 stops) | Pure optical exposure attenuation so `T1.3` / `T2.0` stays usable in bright noon sun |
| `makeGraduatedNd(od, elev, roll, feather)` | Horizon roll angle + smooth feather band | Darkens overcast/bright skies by 2–3 stops without crushing foreground shadows |
| `makePolarizer(rot, eff, sky, glare, ior)` | Brewster `ior = 1.333`, Fresnel & Rayleigh 90° | Cuts >95% wet-pavement/water glare and deepens 90° zenith blue sky |
| `makeDiffusion(preset, scale)` | `BlackProMist_{1_8,1_4,1_2,1}`, `Glimmerglass`, `HollywoodBlackmagic` | Halos bright highlights softly while preserving micro-contrast in shadow blacks |
| `makeColorGel(preset, str, ccMG, factor)` | `Wratten85B`, `Wratten80A`, `Wratten81EF`, `FluorescentFL_D`, `CC_MagentaGreen`, `CustomTint` | Physical tungsten↔daylight color conversion and fluorescent green spike correction |
| `makeInfraredUv(preset, ...)` | `IR_720nm_Wood`, `IR_850nm_Mono`, `UV_Pass_365nm` | Foliage Wood-effect glow, black skies, forensic UV fluorescence reveal |
| `makeStreakOrStarburst(preset, ...)` | `Anamorphic{Blue,Amber,Neutral}`, `Starburst{4Pt,6Pt,8Pt}` | Horizontal anamorphic flare streaks or aperture-diffraction starbursts |
| `makeSplitDiopter(power, pos, angle, ...)` | `+1..+4` diopter close-up split plane | Dual simultaneous focal planes (e.g., foreground dagger + distant antagonist both razor-sharp) |

| Film Stock (`FilmStockId`) | JSON Key | Transfer Curve & Base ISO | Signature Look |
| --- | --- | --- | --- |
| `KodakVision3_500T` | `"kodak_vision3_500t"` | H&D Tungsten, ISO 500 | Crimson halation, lush night skin tones, organic grain |
| `KodakVision3_250D` | `"kodak_vision3_250d"` | H&D Daylight, ISO 250 | Crisp outdoor daylight latitude, warm highlight shoulder |
| `KodakDoubleX_5222` | `"kodak_double_x_5222"` | H&D Monochrome, ISO 250 | High-contrast silver-halide noir B&W |
| `FujiEterna_500T` | `"fuji_eterna_500t"` | H&D Tungsten, ISO 500 | Subtle cyan-green shadow tint, silky low-contrast rolloff |
| `Kodachrome_64` | `"kodachrome_64"` | H&D Reversal, ISO 64 | Archival deep reds/yellows, ultra-fine grain, punchy toe |
| `Technicolor_3Strip` | `"technicolor_3strip"` | 3-Strip Dye Transfer, ISO 100 | Iconic saturated crimson/teal separation |
| `ArriLogC4` | `"arri_logc4"` | Official ARRI LogC4, ISO 800 | Wide-latitude digital cinema log ready for show `.cube` LUTs |
| `RedIPP2` | `"red_ipp2"` | RED IPP2, ISO 800 | High-headroom digital cinema highlight rolloff |
| `NeutralLinear` | `"neutral_linear"` | Scene-linear passthrough, ISO 800 | Pure reference baseline for PBR look-dev & shader calibration |

### 4.4 Encoding `CameraOpticsPipeline` Across 3 Concurrent Waves (`5.44 MiB` Single `MTLHeap`)

`CameraOpticsPipeline` aliases its four quarter/eighth-res working textures (`texGlareQuarter_`, `texQuarterCoc_`, `texQuarterBokeh_`, `texGlareCombined_`) inside one private `MTLHeap` (`< 6.5 MiB` aligned @ 4K) and specializes `cameraOpticsComposite` into three zero-branch PSOs (`Full`, `Cinema`, `Lean`) via Metal function constants `0` (`extendedModes`) and `1` (`cinemaLayers`):

```objc++
#include "Engine/Camera/OpticalFiltersAndFilm.hpp"

void encode4kCinemaOpticsPass(
    id<MTLCommandBuffer> cmdBuf,
    engine::camera::CameraOpticsPipeline& opticsPipe,
    const engine::camera::CameraOpticsGpuPacket& packet,
    id<MTLTexture> sceneLinearHdrTex,    // RG11B10Float or RGBA16Float
    id<MTLTexture> sceneReversedZDepth,  // R32Float
    id<MTLTexture> outFilteredLinearTex) {

    // Automatically selects psoCompositeLean_ / psoCompositeCinema_ / psoCompositeFull_
    // based on packet.uniforms.activeFlags and executes all 3 waves in < 0.50 ms @ 4K:
    opticsPipe.encode(cmdBuf, packet, sceneLinearHdrTex, sceneReversedZDepth, outFilteredLinearTex);
}
```

### 4.5 Continuous Phase-Detect Autofocus (`AutofocusPuller`), NEON Auto-Exposure & Log₂ Lens Blending

Camera operators transitioning smoothly between gameplay (`35 mm f/2.8`) and over-the-shoulder aiming (`65 mm f/2.0`) or cinematic close-ups (`85 mm T1.4`) should never linearly interpolate focal length or focus distance in metres (which makes focus feel slow up close and instantaneous at infinity!). OrraMetal's `blendPhysicalLens`, `AutofocusPuller` (`60 B`), and `AutoExposureMeter` (`48 B`, ARM64 NEON) interpolate in **log₂ focal/stops and inverse-metre diopters**:

```cpp
#include "Engine/Camera/PhysicalLens.hpp"

using namespace engine::camera;

PhysicalLensState drivePhysicalCameraOperator(
    const PhysicalLensState& wideGameplayLens,
    const PhysicalLensState& tightPortraitLens,
    AutofocusPuller& afPuller,
    AutoExposureMeter& aeMeter,
    std::span<const float> downsampledLumaBuffer,
    float blendAlpha01,
    float measuredSubjectDistM,
    float dtSec) {

    // 1. Blend focal length in log2(mm), aperture in log2(f-stop), and focus in diopters (1/m):
    PhysicalLensState liveLens = blendPhysicalLens(wideGameplayLens, tightPortraitLens, blendAlpha01);

    // 2. Drive 2nd-order diopter-space autofocus servo (max 4.5 D/s, 36 D/s^2, omega 14, zeta 1.0):
    afPuller.setMode(AutofocusMode::ContinuousPhaseDetectAF);
    afPuller.setTargetDistanceM(measuredSubjectDistM);
    liveLens.focusDistanceM = afPuller.step(dtSec);

    // 3. Evaluate ARM64 NEON histogram-trimmed metering (10th-95th percentile, key 0.18,
    //    bright->dark 1.6 EV/s vs dark->bright 3.5 EV/s adaptation):
    aeMeter.setMode(ExposureMeterMode::HistogramTrimmed);
    const float targetEv100 = aeMeter.evaluateLuminanceNeon(downsampledLumaBuffer, dtSec);
    liveLens.exposureBiasEv = targetEv100 - liveLens.computeEv100();
    return liveLens;
}
```

---

## 5. Wide-Gamut Color Management, `SpectralEngine` Metamerism & `HdrDisplayAndGrading` Mastering

### 5.1 Wide-Gamut Color Metrology & ACES 1.3 Gamut Compression (`ColorManagement`)

`engine::color::ColorManagementTable` (`<= 2 KiB`, 128 B aligned) provides `< 1e-5` round-trip matrices across **10 color spaces** (`cie_xyz`, `aces2065_1_ap0`, `acescg_ap1`, `rec2020`, `display_p3_d65`, `dci_p3_d63`, `rec709_srgb`, `arri_wide_gamut4`, `red_wide_gamut_rgb`, `prophoto_rgb`), Bradford & CAT16 whitepoint adaptation (`D65/D60/D50/D63/E/A`), perceptual **Oklab/Oklch** & **JzAzBz** (calibrated up to `10,000 nits`), **Sharma (2005) CIEDE2000** (`< 1e-4` CPU / `< 1e-3` GPU), and invertible **ACES 1.3 Reference Gamut Compression (`S-2021-004`)** (`acesRgcForward` / `acesRgcInverse`) that tames neon/LED negative primaries before grading with `< 1e-6` in-gamut drift.

### 5.2 Spectral Metamerism & Multi-Bounce Saturation (`SpectralEngine`)

Standard RGB renderers fail catastrophically when sodium-vapor streetlamps (`589.3 nm` Na-D doublet) or Welsbach gas mantles (`ThO₂/CeO₂` `~2350 K`) illuminate dyed wool and human skin. `engine::color::SpectralEngineCpu` / `SpectralEngineGpu` packs **10 physical illuminant SPDs** into **`2,112 B` (`< 4 KiB`)** and uplifts RGB textures into smooth `12 B` **Jakob–Hanika sigmoid polynomials** (`48 KiB` 16³ seed LUT + `gpu_polish_iters: 10`), capturing true metamerism (`D65 ΔE2000 < 1.0` diverging to **`ΔE2000 > 8.0`** under Sodium Vapor or Gas Mantle) and UV optical fluorescence (`FluorescentMaterial`, `32 B`).

### 5.3 Fused 4K Grading + `.cube` 3D LUT + Apple XDR 1,600-Nit EDR ODT + Live GPU Scopes (`HdrDisplayAndGrading`)

`engine::color::HdrMasteringAndScopesEngine` fuses ACES 1.3 RGC, exposure EV, ACEScct Log wheels (`18%` grey pivot `0.4135884`), ASC CDL (`slope/offset/power/saturation`), a **33³ `PackedLutEntry16` Adobe `.cube` 3D LUT (`210.6 KiB` exact — `21×` smaller than UE 5.9's `65³ RGBA32F`!)** evaluated via exact **6-tetrahedra barycentric interpolation**, tone mapping (`ACES 2.0 CAM16 JMh`, `AgX`, `Khronos PBR Neutral`, or `None`), display ODT (`Apple XDR 1,600-nit EDR`, `HDR10 PQ Rec.2020`, `HLG Rec.2020`, `DCI-P3 Theater`, `Rec.709 BT.1886`, `sRGB IEC`), false-color out-of-gamut overlay (magenta `{1.0, 0.0, 0.85}`), and **all 3 GPU color scopes (`1.25 MiB` total: 256² Luma Waveform + 3×256² RGB Parade + 256² CIE 1931 xy Vectorscope + 64 B `ScopeSummaryStats`)** into a **single 4K Metal compute kernel (`gradeOdtAndScopesKernel`) running in `< 0.45 ms` p50 on M5 Max**!

```objc++
#include "Engine/Color/ColorManagement.hpp"
#include "Engine/Color/SpectralEngine.hpp"
#include "Engine/Color/HdrDisplayAndGrading.hpp"

using namespace engine::color;

void runFused4kXdrMasteringAndScopes(
    id<MTLCommandBuffer> cmdBuf,
    HdrMasteringAndScopesEngine& masterEngine,
    const engine::core::ConfigRegistry& configs,
    id<MTLTexture> sceneLinearAcesCgTex,
    id<MTLTexture> outXdrEdrDrawableTex,
    float liveMacScreenEdrHeadroom,   // From NSScreen.maximumExtendedDynamicRangeColorComponentValue
    const std::string& showCubeLutPath,
    bool enableFalseColorQc) {

    const auto cmCfg  = *engine::core::requireConfigOrThrow(ColorManagementConfig::loadDefaultConfig(configs));
    const auto hdrCfg = *engine::core::requireConfigOrThrow(HdrDisplayAndGradingConfig::loadDefaultConfig(configs));

    // 1. Load & upload 33^3 Adobe .cube show LUT (210.6 KiB packed UNORM16, 21x smaller than UE 5.9):
    AdobeCubeLut3D showLut{};
    std::string lutErr;
    const bool hasLut = loadAdobeCubeLut3DFile(showCubeLutPath, showLut, &lutErr, hdrCfg.maxCubeLutDim);
    if (hasLut) {
        masterEngine.uploadCubeLut3D(showLut);
    }

    // 2. Build fused mastering uniforms: ACEScg AP1 -> ACES 1.3 RGC -> ACEScct/CDL -> 33^3 LUT
    //    -> ACES 2.0 CAM16 JMh -> Apple XDR 1,600-nit Linear Extended Display P3 EDR:
    const HdrGradingUniforms u = buildHdrGradingUniforms(
        hdrCfg, cmCfg,
        uint32_t(sceneLinearAcesCgTex.width),
        uint32_t(sceneLinearAcesCgTex.height),
        kColorSpaceAcesCg_Ap1,
        kDisplayAppleXdrEdr,
        kToneMapperAces2_0,
        liveMacScreenEdrHeadroom,     // Clamped automatically to min(edrHeadroom, xdr_peak_nits / sdr_ref)
        hasLut ? &showLut : nullptr,
        enableFalseColorQc);          // Flags OOG pixels in magenta (1.0, 0.0, 0.85)

    // 3. Single fused 4K pass (< 0.45 ms p50 on M5 Max): writes final XDR drawable + all 3 scopes!
    masterEngine.encodeClearScopes(cmdBuf);
    masterEngine.encodeFusedGradeOdtAndScopes(cmdBuf, u, sceneLinearAcesCgTex, outXdrEdrDrawableTex);

    // After GPU completion, inspect 100% exact pixel accounting (8,294,400 px @ 4K):
    // const ScopeSummaryStats& stats = masterEngine.scopeSummary();
    // stats.clippedPixels, stats.outOfGamutPixels, stats.crushedBlackPixels!
}
```

### 5.4 Verifying Metamerism (`SpectralEngine`), Multi-Target ODTs & Perceptual Metrology (`CIEDE2000`)

Before locking a show LUT or lighting preset for final mastering, run automated color-science QA checks across illuminants and target displays:

```cpp
#include "Engine/Color/ColorManagement.hpp"
#include "Engine/Color/SpectralEngine.hpp"
#include "Engine/Color/HdrDisplayAndGrading.hpp"

using namespace engine::color;

void runSpectralMetamerismAndMultiDisplayAudit(const engine::core::ConfigRegistry& configs) {
    const auto cmCfg   = *engine::core::requireConfigOrThrow(ColorManagementConfig::loadDefaultConfig(configs));
    const auto specCfg = *engine::core::requireConfigOrThrow(SpectralEngineConfig::loadDefaultConfig(configs));

    // 1. Verify metameric paint / textile divergence under Sodium Vapor (589.3 nm) & Gas Mantle:
    SpectralEngineCpu spectral{};
    spectral.initialize(specCfg, kColorSpaceRec709_sRgb); // 48 KiB 16^3 Jakob-Hanika LUT + 2,112 B SPDs

    FluorescentMaterial swatchA{}, swatchB{};
    spectral.constructMetamericPair(/*targetSrgbD65=*/{ 0.42f, 0.34f, 0.28f }, swatchA, swatchB);

    const simd_float3 xyzAD65 = spectral.evalMaterialXyz(swatchA, 1u, kIlluminantCieD65, 6500.f, false, false, 0.f, 0.f);
    const simd_float3 xyzBD65 = spectral.evalMaterialXyz(swatchB, 1u, kIlluminantCieD65, 6500.f, false, false, 0.f, 0.f);
    const simd_float3 xyzANa  = spectral.evalMaterialXyz(swatchA, 1u, kIlluminantSodiumVaporLpsHps, 0.f, false, false, 0.f, 0.f);
    const simd_float3 xyzBNa  = spectral.evalMaterialXyz(swatchB, 1u, kIlluminantSodiumVaporLpsHps, 0.f, false, false, 0.f, 0.f);

    const float dE_daylight = cieDeltaE2000(xyzToCieLab(xyzAD65, standardWhitepointXy(kWhitepointD65)),
                                            xyzToCieLab(xyzBD65, standardWhitepointXy(kWhitepointD65)));
    const float dE_sodium   = cieDeltaE2000(xyzToCieLab(xyzANa,  standardWhitepointXy(kWhitepointD65)),
                                            xyzToCieLab(xyzBNa,  standardWhitepointXy(kWhitepointD65)));
    // Verified physics: indistinguishable in daylight (dE_daylight < 1.0), starkly distinct under Na-D (> 8.0)!
    assert(dE_daylight < 1.0f && dE_sodium > 8.0f);

    // 2. Programmatically generate a validated 33^3 Adobe .cube show LUT (portable to DaVinci Resolve):
    const std::string cubeText = generateAdobeCubeLut3DText(
        /*dim=*/33u, "OrraMetal_NoirShow_v1",
        [](simd_float3 acesCctIn) {
            // Subtle shadow lift + warm highlight tint in ACEScct log space:
            return simd_clamp(acesCctIn * simd_float3{ 1.02f, 1.00f, 0.97f } + simd_float3{ 0.0f, 0.004f, 0.008f },
                              0.0f, 1.0f);
        },
        /*domMin=*/{ 0.f, 0.f, 0.f }, /*domMax=*/{ 1.f, 1.f, 1.f });
    (void)cubeText; (void)cmCfg;
}
```

### 5.5 All 6 Mastering Display Targets & Transfer Functions Reference

| `DisplayTargetId` | JSON String | Output Primaries & Whitepoint | EOTF / OETF & Reference Peak | When to Select |
| --- | --- | --- | --- | --- |
| `kDisplayAppleXdrEdr` *(Default)* | `"apple_xdr_edr"` | Display P3 (D65) | Linear Extended EDR (`min(edrHeadroom, xdr_peak_nits / sdr_ref)`, up to **1,600 nits**) | MacBook Pro Liquid Retina XDR & Apple Pro Display XDR live play / grading |
| `kDisplayHdr10PqRec2020` | `"hdr10_pq_rec2020"` | Rec.2020 (D65) | SMPTE ST-2084 PQ (`1,000 / 4,000 / 10,000 nits`) | Mastering HDR10 trailers, living-room OLED TVs, external SDI reference monitors |
| `kDisplayHlgRec2020` | `"hlg_rec2020"` | Rec.2020 (D65) | ARIB STD-B67 / BT.2100 HLG (`1,000 nits`) | Live broadcast & SDR-backward-compatible HDR streams |
| `kDisplayDciP3Theater` | `"dci_p3_theater"` | DCI-P3 (**D63**) | Pure Power Gamma `2.6` (`48 nits` dark room) | Theatrical digital cinema DCP exports |
| `kDisplayRec709Bt1886` | `"rec709_bt1886"` | Rec.709 (D65) | ITU-R BT.1886 (`gamma 2.4`, `0.05 nit` black) | Graded SDR video deliverables & dark-room review |
| `kDisplaySrgbIec` | `"srgb_iec"` | Rec.709 (D65) | IEC 61966-2-1 piecewise sRGB | Web screenshots, desktop documentation, PNG plates |

### 5.6 Complete Reference: All 10 Working Color Spaces (`ColorSpaceId`) & All 10 Physical Illuminant SPDs (`IlluminantId`)

| `ColorSpaceId` | JSON String | Whitepoint | Gamut Role in OrraMetal |
| --- | --- | --- | --- |
| `kColorSpaceCieXyz` | `"cie_xyz"` | Equal-Energy / Adapted | Device-independent spectral connection space |
| `kColorSpaceAces2065_1_Ap0` | `"aces2065_1_ap0"` | D60 | Archival OpenEXR interchange & master container |
| `kColorSpaceAcesCg_Ap1` *(Default)* | `"acescg_ap1"` | D60 | Scene-referred linear rendering & lighting working space |
| `kColorSpaceRec2020` | `"rec2020"` | D65 | HDR10 PQ / HLG ultra-wide broadcast & TV mastering gamut |
| `kColorSpaceDisplayP3_D65` | `"display_p3_d65"` | D65 | Apple Liquid Retina XDR / Pro Display XDR native EDR gamut |
| `kColorSpaceDciP3_D63` | `"dci_p3_d63"` | **D63** | Digital cinema theatrical projection mastering |
| `kColorSpaceRec709_sRgb` | `"rec709_srgb"` | D65 | Legacy texture input uplift, SDR video & web delivery |
| `kColorSpaceArriWideGamut4` | `"arri_wide_gamut4"` | D65 | ARRI ALEXA 35 / LogC4 show LUT pipeline |
| `kColorSpaceRedWideGamutRgb` | `"red_wide_gamut_rgb"` | D65 | RED V-RAPTOR / IPP2 show LUT pipeline |
| `kColorSpaceProPhotoRgb` | `"prophoto_rgb"` | **D50** | Wide-gamut still photography / color checker calibration |

| `IlluminantId` | JSON String | Physical Spectral Signature (`IlluminantSpdTables`: `2,112 B` Exact) |
| --- | --- | --- |
| `kIlluminantCieD65` *(Default)* | `"cie_d65"` | Standard midday northern-hemisphere daylight (`6504 K`) |
| `kIlluminantCieD50` | `"cie_d50"` | Warm horizon daylight / print proofing (`5003 K`) |
| `kIlluminantCieA` | `"cie_a"` | Incandescent tungsten filament (`2856 K`) |
| `kIlluminantCieF11` | `"cie_f11"` | Narrow tri-band fluorescent (`4000 K`, strong spiky metamerism) |
| `kIlluminantSodiumVaporLpsHps` | `"sodium_vapor_lps_hps"` | Streetlamp sodium D-doublet (`589.3 nm` spike — collapses blues/reds) |
| `kIlluminantGasMantleWelsbach` | `"gas_mantle_welsbach"` | Victorian ThO₂/CeO₂ gas streetlamp (`~2350 K` with green-yellow selective emission) |
| `kIlluminantMercuryArc` | `"mercury_arc"` | Industrial blue-green Hg discharge lines (`436 / 546 nm`) |
| `kIlluminantWhiteLedPhosphor` | `"white_led_phosphor"` | `450 nm` InGaN blue pump + broad YAG:Ce yellow phosphor |
| `kIlluminantCandleFlame` | `"candle_flame"` | `1900 K` blackbody soot + `516.5 nm` C₂ Swan emission band |
| `kIlluminantPlanckBlackbody` | `"planck_blackbody"` | Exact analytic Planckian radiator (`800–30,000 K`) |

---

## 6. Playable-to-Film Multi-Track Timelines (`engine::cinematics::Sequencer`)

OrraMetal guarantees **one character, one lighting stack, and one camera/color pipeline** across live gameplay and cutscenes (`Engine/Cinematics/Sequencer.hpp`, `"OSQ1"` v3 binary).

- **Exact Rational Timebase:** `kTicksPerSecond = 24,000,000LL` divides `24`, `23.976` (`24000/1001`), `30`, `60`, `59.94` (`60000/1001`), and `120 Hz` with **zero floating-point drift** over multi-hour sequences.
- **Ultra-Compact Zero-Alloc Playback:** Compact POD keyframes (`PackedQuat64` `8 B`, `FacsKeyframe` `8 B`, `VisemeKeyframe` `12 B`, `AtmosphereKeyframe` `40 B`, `CameraTrackKey` `88 B`) pack a full 60-second dialogue cutscene into **`< 24 KiB` (`< 16 B/keyframe`)** with **`< 512 B` `SequencePlayer`** runtime state and **0 heap allocations** across 10,000 `step()` + `evaluate()` loops.
- **Playable-to-Film Atmosphere & Camera Continuity:**
  - `blendAtmosphereWithWorld(liveWorld, overrideSample)` uses shortest-arc 24h midnight wrap and stays **bit-identical to `liveWorld`** whenever `overrideWeight <= 0`.
  - `playWithBlendIn(liveCam, overrideSec, autoBlendOut)` executes `QuinticC2` or `InertialSpringC1` handoff (`< 0.75 cm` residual @ 60 fps) onto a dedicated `CameraDirector::addCustomLayer(...)` slot (`4..15`).
- **Format & Range Guardrails:**
  - Use **`serializeSequenceBinary` (`"OSQ1"` v3)** for production cutscenes (saves all **11 track arrays** including `facsKeys`, `gazeKeys`, `atmosphereKeys`, `timeDilationKeys`, `audioCues`, and actor tracks). `serializeSequenceJson` covers only `camera_keys`, `viseme_keys`, and `event_triggers`.
  - Note focal-length clamp: `Sequencer.hpp` clamps `CameraTrackKey::focalLengthMm` to `[8.0, 400.0] mm`, whereas `PhysicalLensState` spans `[12.0, 600.0] mm` — keep authored cutscene lenses inside `[12.0, 400.0] mm` for 1:1 parity!

```cpp
#include "Engine/Cinematics/Sequencer.hpp"
#include "Engine/Camera/CameraDirector.hpp"

using namespace engine::cinematics;

void buildAndPlayCutsceneWithLiveHandoff(
    engine::camera::CameraDirector& camDirector,
    engine::events::EventBus& bus,
    const engine::core::ConfigRegistry& configs,
    const LiveCameraInput& liveGameplayCam) {

    const auto seqCfg = *engine::core::requireConfigOrThrow(SequencerConfig::loadDefaultConfig(configs));

    // 1. Author deterministic multi-track sequence (24M ticks/s, 60 fps):
    SequenceBuilder b{};
    b.setName("Chapel_Monologue_Shot01")
     .setFrameRate(FrameRate::fps60())
     .setDurationSeconds(8.0)
     .setBlendIn(0.65f, HandoffBlendMode::QuinticC2)
     .setBlendOut(0.75f, HandoffBlendMode::InertialSpringC1)
     .addCameraLookAt(SequenceTick::fromSeconds(0.0), { -220.f, 80.f, 165.f }, { 0.f, 0.f, 155.f }, 50.0f)
     .addCameraLookAt(SequenceTick::fromSeconds(4.5), { -145.f, 35.f, 162.f }, { 0.f, 0.f, 158.f }, 85.0f)
     .addFacsKey(SequenceTick::fromSeconds(1.2), /*actorId=*/0u, FacsChannel::BrowInnerUp, 0.55f)
     .addViseme(SequenceTick::fromSeconds(1.5), /*actorId=*/0u, Viseme::AA, 0.85f, 0.18f)
     .addGazeKey(SequenceTick::fromSeconds(1.0), /*actorId=*/0u, { -145.f, 35.f, 162.f }, 1.0f);
    SequenceAsset asset = b.build();

    // 2. Serialize all 11 tracks to "OSQ1" v3 binary with ARM64 4-way CRC32:
    const std::vector<uint8_t> osq1Bytes = serializeSequenceBinary(asset);
    (void)osq1Bytes;

    // 3. Allocate a DEDICATED custom CameraDirector slot (4..15) — NEVER pass slot 0u!
    //    (Returns engine::camera::kInvalidCameraLayer if full; applyToCameraDirector guards isValidLayerHandle().)
    const uint32_t cutsceneSlot = camDirector.addCustomLayer(
        /*priority=*/110,
        engine::camera::BlendTransitionMode::CriticallyDampedSpring,
        /*blendRate=*/seqCfg.defaultHandoffSpringOmega);

    SequencePlayer player(seqCfg);
    player.registerEventChannelsForConfig(bus); // Wires cfg_.eventRingCapacity (default 256) into EventBus!
    player.bind(asset);

    SequenceEvaluation eval{};
    player.prepareEvaluation(eval); // Pre-allocates once -> 0 steady-state heap allocs!
    player.playWithBlendIn(liveGameplayCam, /*overrideSec=*/-1.0f, /*autoBlendOut=*/true);

    // Each 60 fps display frame:
    player.step(1.0 / 60.0, eval, &bus);
    SequencePlayer::applyToCameraDirector(camDirector, cutsceneSlot, eval.camera);
}
```

### 6.1 Seamless Live-World Atmosphere Blending & Independent Resting Facial Timing

Cutscenes must never snap the sky time-of-day or kill a hero's subtle resting breathing/blinking when transitioning back to gameplay:

- **Shortest-Arc 24-Hour Atmosphere Blend:** `Sequencer` tags each `AtmosphereKeyframe` (`40 B`) with a domain bitmask (`kAtmoMaskTimeOfDay`, `kAtmoMaskSunSky`, `kAtmoMaskFog`, `kAtmoMaskWeather`, `kAtmoMaskWetness`, `kAtmoMaskAll = 0x1F`). Calling `blendAtmosphereWithWorld(liveWorldAtmo, eval.atmosphere)` wraps midnight seamlessly (`23.5 h → 0.5 h` crosses `00:00` instead of rewinding through noon!) and returns **bit-identical `liveWorldAtmo`** whenever `overrideWeight <= 0.0f`.
- **Co-Articulated Speech & Alive Resting Face:** `sequencer_config.json` drives anticipatory visemes (`default_viseme_anticipation_sec: 0.055`, `release: 0.075`, `bilabial_dominance_boost: 1.65` for crisp `BMP` lip closures), anatomical gaze limits (`max_eye_yaw_deg: 35`, `pitch_up: 20`, `pitch_down: 25`, `eyelid_gaze_coupling: 0.32`), and an independent resting clock (`setRestingClockSeconds`, `resting_blink_interval_sec: 3.8`, `resting_breath_hz: 0.24`) so characters remain alive during silent holds and smoothly hand off to gameplay.

---

## 7. Complete Verified 61-Kernel Metal Lighting, Optics & Color Pipeline Reference

| Stage | Metal File | Verified Kernel Entry Points |
| --- | --- | --- |
| **Area / IES / Gobo** | `Engine/Render/Lighting/AreaIesGoboLights.metal` | `evalAreaIesGoboLightsKernel`, `evalVolumetricGoboRaysKernel` |
| **Physical Sky** | `Engine/Render/Lighting/PhysicalSkyAtmosphere.metal` | `skyTransmittanceLutKernel`, `skyMultiScatteringLutKernel`, `skyViewLutKernel`, `skyAerialPerspectiveLutKernel`, `skyPrefilterIblKernel`, `skyComputeShKernel`, `skyEvalQueryBatchKernel` |
| **Soft Shadows** | `Engine/Render/Lighting/SoftCachedShadows.metal` | `shadowRenderVsmPagesKernel`, `shadowBuildTransmissiveMapKernel`, `shadowBuildFomKernel`, `pcssShadowKernel` |
| **Radiance Cascades** | `Engine/Render/Lighting/RadianceCascades.metal` | `rcTraceAndMergeCascadeKernel`, `rcResolveProbeIrradianceKernel`, `rcEvaluateQueriesKernel` |
| **ReSTIR DI/GI** | `Engine/Render/Lighting/RestirGi.metal` | `restirInitialCandidatesKernel`, `restirVisibilityPassKernel`, `restirTemporalReuseKernel`, `restirSpatialReuseKernel`, `restirFinalShadeKernel` |
| **Spectral Caustics** | `Engine/Render/Lighting/SpectralCaustics.metal` | `causticClearAccumKernel`, `causticRefractSplatKernel`, `causticResolveToHdrKernel`, `evalThinFilmBatchKernel` |
| **Neural Cache** | `Engine/Render/Neural/NeuralRadianceCache.metal` | `nrcTrainKernel`, `nrcOptimizeKernel`, `nrcInferKernel` |
| **Hybrid Reflections** | `Engine/Render/Visuals/HybridReflections.metal` | `hybridReflBuildHiZKernel`, `hybridReflResetStatsKernel`, `hybridReflSsrCompactKernel`, `hybridReflPrepIndirectKernel`, `hybridReflHardwareRtKernel`, `hybridReflTemporalResolveKernel`, `hybridReflAtrousKernel`, `hybridReflCompositeWaterKernel` |
| **AAA Shading + SSS** | `Engine/Render/Visuals/AaaShadingModels.metal` | `aaaUnifiedShadeKernel`, `aaaSssHorizontalKernel`, `aaaSssVerticalCompositeKernel`, `aaaBrdfEvalBatchKernel` |
| **XeGTAO / TSR / Rays** | `Engine/Render/Visuals/GtaoAndTemporalVisuals.metal` | `gtaoBentNormalKernel`, `contactMicroShadowKernel`, `tsrReactiveMaskKernel`, `tsrReactiveResolveKernel`, `cloudGodRayFroxelKernel`, `cloudGodRayCompositeKernel` |
| **Cinema Optics** | `Engine/Camera/CameraOptics.metal` | `cameraOpticsPrefilter`, `cameraOpticsQuarterBokeh`, `cameraOpticsGlareFused`, `cameraOpticsComposite` (`[[function_constant(0/1)]]`) |
| **Color Management** | `Engine/Color/ColorManagement.metal` | `colorSpaceConvertBatchKernel`, `colorPerceptualRoundTripKernel`, `colorDeltaE2000BatchKernel`, `acesRgcBatchKernel` |
| **Spectral Engine** | `Engine/Color/SpectralEngine.metal` | `spectralUpliftBatchKernel`, `spectralRelightBatchKernel` |
| **HDR Grade + Scopes** | `Engine/Color/HdrDisplayAndGrading.metal` | `gradeAndOdtKernel`, `colorScopesClearKernel`, `colorScopesKernel`, `gradeOdtAndScopesKernel`, `evalLutTetrahedralBatchKernel` |

---

## 8. Ready-to-Drop Cinema Look-Dev & Apple XDR 1,600-Nit `ORRA_CONFIG_OVERRIDES` Profile

Drop these strict RFC 8259 partial JSON overlays into `Overrides/CinemaXdrMastering/` and launch with `ORRA_CONFIG_OVERRIDES=Overrides/CinemaXdrMastering`:

```jsonc
// Overrides/CinemaXdrMastering/Render/Lighting/light_studio_config.json
{
  "schema_version": 1,
  "default_preset": "caravaggio_chiaroscuro",
  "enable_light_linking": true,
  "enable_gaffer_tools": true
}

// Overrides/CinemaXdrMastering/Render/Lighting/radiance_cascades_config.json
{
  "schema_version": 1,
  "probe_grid_x": 128,
  "probe_grid_y": 128,
  "num_cascades": 5,
  "enable_bilinear_fix": true,
  "enable_multi_bounce": true
}

// Overrides/CinemaXdrMastering/Render/Visuals/hybrid_reflections_config.json
{
  "schema_version": 1,
  "default_enabled": true,
  "enable_hardware_rt": true,
  "enable_virtual_hit_reprojection": true,
  "enable_svgf_atrous": true
}

// Overrides/CinemaXdrMastering/Camera/physical_lens_config.json
{
  "schema_version": 1,
  "sensor": { "format": "super35_3perf", "shutter_readout_mode": "global" },
  "optics": {
    "focal_length_mm": 40.0,
    "aperture_fstop": 2.0,
    "anamorphic_squeeze": 2.0,
    "anamorphic_mumps": 0.18,
    "focus_breathing_strength": 0.85,
    "shutter_angle_deg": 180.0,
    "frame_rate_fps": 60.0
  }
}

// Overrides/CinemaXdrMastering/Camera/optical_filters_and_film_config.json
{
  "schema_version": 1,
  "film_stock": {
    "default_stock": "kodak_vision3_500t",
    "blend_weight": 1.0,
    "enable_halation": true,
    "enable_grain": true,
    "output_display_p3": false
  }
}

// Overrides/CinemaXdrMastering/Color/color_management_config.json
{
  "schema_version": 1,
  "default_working_space": "acescg_ap1",
  "default_adaptation_method": "cat16",
  "enable_aces_rgc": true
}

// Overrides/CinemaXdrMastering/Color/hdr_display_and_grading_config.json
{
  "schema_version": 1,
  "default_display_target": "apple_xdr_edr",
  "default_tonemapper": "aces_2_0",
  "sdr_reference_white_nits": 100.0,
  "xdr_peak_nits": 1600.0,
  "enable_aces_rgc_pre_grade": true,
  "enable_3d_lut": true,
  "enable_false_color_overlay": false
}
```

---

## 9. Apple M5 Max Frame-Time & VRAM Budget Scorecard (Recorded vs. Enforced Gates)

*(Provenance clarity: Tier-2 core render passes marked **Measured** come verbatim from `OrraMetal/ARCHITECTURE.md` §3.3; Frontier Lighting, Cinema Optics, and Spectral Color Mastering rows marked **Enforced Gate** reflect exact `ORRA_CHECK`/`need()` M5 Max regression ceilings in their respective `.mm` test suites.)*

| Subsystem | Provenance | M5 Max Latency | Exact Memory / VRAM Footprint | UE 5.9 Comparison |
| --- | --- | ---: | ---: | --- |
| **`PhysicalSkyAtmosphere` (4-LUT + Live IBL)** | Enforced Gate (`LightStudioTest.mm`) | **`< 0.12 ms`** LUT / **`< 0.15 ms`** + IBL | **`< 1.0 MiB`** (~816 KiB) | Part of `~7.98 MiB` LightStudio stack (`~38×–56×` < UE 5.9 `304/448 MiB`) |
| **`AreaIesGoboLights` + `SoftCachedShadows`** | Enforced Gate (`LightStudioTest.mm`) | Dirty-only VSM (`0` static pages on actor move) | `1.6 MiB` Area/LTC/IES + **`5.5 MiB`** VSM/Glass/FOM | `>= 40×` smaller than UE 5.9 VSM |
| **`RadianceCascades` + `RestirGi` + `SpectralCaustics`** | Enforced Gate (`FrontierLightingTest.mm`) | 1-frame noise-free RC + O(1) 100K-light ReSTIR | `4.3 + 20.3 + 5.25 =` **`~29.85 MiB`** | `12.9×–17.2×` less VRAM than UE 5.9 Lumen (`384/512 MiB`) |
| **`NeuralRadianceCache` (6-Lvl Hash + 32×32 MLP)** | Enforced Gate (`FrontierVisuals2030Test.mm`) | Train **`< 0.25 ms`**, Infer **`< 0.30 ms`** | **`111.375 KiB`** exact (L2/SLC-resident) | Part of `>= 10×` leaner 2030 visuals stack |
| **`ClusteredPBR` (512 Lights, 4K)** | **Measured** (`ARCHITECTURE.md`) | Cull **`0.028 ms`** + Shade **`2.179 ms`** | **`~1.1 MiB`** persistent (SLC-resident) | 0 cluster overflows |
| **`CheckerboardTAA` + HiZ-SSR + TBDR Hair OIT (4K)** | **Measured** (`ARCHITECTURE.md`) | **`1.065 ms`** combined (`46.86 dB` PSNR) | `~166 MiB` aliased (vs. `2,048 MiB` UE 5.9) | **`12.3×` less VRAM**; `0.00000` red ghosting |
| **Half-Res XeGTAO + Bent Normals (`960×540`)** | Enforced Gate (`DefaultVisualsReflectionsTest.mm`) | **`< 0.15 ms` median** | `~25.5 MiB` @ 1080p (with TSR + God-Rays) | Full Default Visuals `>= 10×` < UE 5.9 (`640/1,180 MiB`) |
| **4K `CameraOpticsPipeline` (Full Anamorphic + 6 Filters + Film)** | Enforced Gate (`CinemaCameraOpticsTest.mm`) | **`< 0.50 ms` p50** (doc target `< 0.40 ms`) | **`5.44 MiB`** logical (`< 6.5 MiB` `MTLHeap`) | **`>= 24×` smaller** than UE 5.9 `~160 MiB` 4K cinema buffers |
| **4K Fused Grading + 33³ `.cube` LUT + ACES 2.0 + XDR EDR + 3 Scopes** | Enforced Gate (`SpectralColorMasteringTest.mm`) | **`< 0.45 ms` p50** (`< 0.25 ms` scopes alone) | **`~1.51 MiB`** (`210.6 KiB` LUT + `1.25 MiB` scopes) | **`~27×` smaller** than UE 5.9 OCIO+PP (`41.18 MiB`) |
| **60 s Dialogue `Sequencer` (`"OSQ1"` v3)** | Enforced Gate (`CinematicsPartitionTest.cpp`) | `0` allocs across 10K `step()` + `evaluate()` | **`< 24 KiB`** asset (`< 16 B/kf`) + `< 512 B` player | **`> 15×` smaller** than UE 5.9 `ULevelSequence` |

---

## 10. Cinematography, Color Science & HDR Mastering QC Checklist

- [ ] **Scene-Referred Integrity:** All lights authored in physical units (`lumens`, `candela`, `lux`, `nits`, `EV100`, `Kelvin+Duv`); `NeutralWhiteFurnace` confirms `E <= 1.005` on all 7 `AaaShadingModels` lobes and `R + T <= 1.0` on wet reflections.
- [ ] **No Double Color Conversion or Tone-Mapper Swap:** `FilmStockState::outputDisplayP3 == 0u` when `HdrMasteringAndScopesEngine` owns the ODT; `PostProcess.h` (`AgX=0`) and `HdrDisplayAndGrading.h` (`ACES2=0`) enum IDs never mixed.
- [ ] **GI & Shadow Hygiene:** `RadianceCascades` `enable_bilinear_fix: true` and `probe_grid_x/y % 2^(num_cascades-1) == 0`; `SoftCachedShadows` `staticPagesRendered == 0` when only dynamic actors move; Fejér FOM hair shadows strictly monotonic.
- [ ] **Reflection Parallax & TSR Ghosting:** `HybridReflections` `enable_virtual_hit_reprojection: true` (`< 0.5 px` pan error); `tsrReactiveMaskKernel` flags hair, rain, and wet specular before `tsrReactiveResolveKernel`.
- [ ] **Spectral Metamerism & Show LUT Verified:** Sodium-vapor and gas-mantle scenes run `SpectralEngine` uplift (`gpu_polish_iters: 10`); 33³ `.cube` LUT passes `< 1e-4` GPU 6-tetrahedra accuracy.
- [ ] **Live Apple XDR 1,600-Nit Scope Gate:** Inspect `ScopeSummaryStats` and toggle `enable_false_color_overlay: true` to confirm `0` unintentional out-of-gamut magenta spikes, controlled peak highlight rolloff at live `edrHeadroom`, and clean shadow toe (`crushedBlackPixels` within creative intent).
- [ ] **Cutscene-to-Gameplay Continuity:** `SequencePlayer::applyToCameraDirector` writes strictly to a dedicated `addCustomLayer` slot (`4..15`); production timelines serialized as `"OSQ1"` v3 binary (not JSON subset); `blendAtmosphereWithWorld` returns bit-identical live weather at `overrideWeight == 0`.

---

## 11. Complete 18-File Disk-Verified Lighting, Camera, Color & Sequencer Config Reference

Use this quick-lookup table when authoring partial JSON overlays under `ORRA_CONFIG_OVERRIDES` (all 18 files carry `"schema_version": 1`; disk defaults verified directly against `OrraMetal/Engine/Config/`):

| Config Path (`Engine/Config/...`) | Key Verified Disk Defaults & Critical Guardrails |
| --- | --- |
| `Render/Lighting/light_studio_config.json` | `max_studio_lights: 1024`, `default_exposure_ev100: 12.0`, `default_ambient_nits: 1.5`, `default_bounce_card_reflectance: 0.85`, `default_negative_fill_absorption: 0.78`, `default_sky_portal_gain: 1.0`, `default_preset: "studio_3point_lookdev"`, `enable_light_linking: true`, `enable_gaffer_tools: true` |
| `Render/Lighting/area_ies_gobo_lights_config.json` | `max_lights: 256`, `max_polygon_vertices: 2048`, `max_ies_profiles: 16`, `max_gobo_masks: 16`, `ltc_lut_width/height: 64/32` (`32 KiB`), `ies_lut_dim: 64` (`8 KiB/profile`), `gobo_tex_dim: 128`, `volumetric_raymarch_steps: 32`, `enable_barn_doors/textured_emitters/volumetric_gobos: true` |
| `Render/Lighting/physical_sky_atmosphere_config.json` | `transmittance_width/height: 256/64`, `multi_scatter_dim: 32`, `sky_view_width/height: 192/108`, `aerial_froxel_dim: 32`, `ibl_cube_dim: 64`, `ibl_mip_count: 6`, **`sky_raymarch_steps: 24`** *(disk JSON default!)*, `multi_scatter_dirs: 32`, `aerial_max_distance_km: 32.0`, `enable_multi_scattering/live_ibl: true` |
| `Render/Lighting/soft_cached_shadows_config.json` | `vsm_virtual_pages_dim: 32`, `vsm_page_texel_dim: 128`, `vsm_physical_pages_x/y: 8/8` (`x*y < 65535`), `pcss_blocker/pcf_samples: 16/24`, `pcss_light_size_uv: 0.045`, `pcss_depth_bias: 0.0015`, `transmissive_map_dim: 256`, `fom_map_dim: 256`, `fom_harmonics: 4` (`[2..4]`), `enable_static_page_cache/colored_transmissive/fom_hair_shadows: true` |
| `Render/Lighting/radiance_cascades_config.json` | `probe_grid_x/y/z: 128/128/1`, `cascade0_angular_dim: 4`, `num_cascades: 5` (**`x,y % 2^(num_cascades-1) == 0`**), `cascade0_range_cm: 80.0`, `multi_bounce_gain: 0.85` (`<= 0.98`), `enable_bilinear_fix/multi_bounce: true` |
| `Render/Lighting/restir_gi_config.json` | `buffer_width/height: 640/360`, `max_lights: 100000` (cap `131072`), `initial_candidates: 32`, `temporal_m_clamp: 20`, `spatial_neighbors: 4`, `spatial_radius_px: 16.0`, `normal_similarity_cos: 0.9`, `depth_similarity_rel: 0.1`, `use_alias_table/enable_visibility_pass/temporal_reuse/spatial_reuse/unbiased_mis: true` |
| `Render/Lighting/spectral_caustics_config.json` | `heightfield_dim: 256`, `photon_grid_dim: 256`, `receiver_width/height: 512/512`, `optical_medium: "flint_glass"`, `color_space: "linear_srgb"`, `enable_fresnel_transmission/chromatic_dispersion: true`, `fixed_point_scale: 4096.0` |
| `Render/Neural/neural_radiance_cache_config.json` | `inference_width/height: 640/360`, `max_train_samples: 4096`, **`mini_batches_per_frame: 1`**, `hash_levels: 6`, `hash_entries_per_level: 512`, **`mlp_learning_rate: 0.016`**, `hash_learning_rate: 0.045`, **`adam_beta1/2: 0.88/0.98`**, **`ema_alpha: 0.5`**, `gradient_clip: 4.0`, `enable_self_bootstrap: true` |
| `Render/Visuals/hybrid_reflections_config.json` | `default_enabled: true`, `half_res_mode: true`, `enable_hardware_rt/water_film_optics/virtual_hit_reprojection/svgf_atrous: true`, `max_ssr_steps: 32`, `atrous_iterations: 2`, `roughness_cutoff: 0.55`, `rt_min_dist_cm: 1.0`, `temporal_weight: 0.9`, `water_absorption_sigma_m: [0.45, 0.12, 0.05]` |
| `Render/Visuals/aaa_shading_models_config.json` | All 7 lobes `default_enabled: true`; `sss_mean_free_path_mm: [3.67, 1.37, 0.68]`, `sss_depth_edge_cm: 1.25`, `sss_tap_radius: 7`, `skin_f0: 0.028`, `skin_sebum_weight: 0.15`, `hair_ior: 1.55`, `hair_cuticle_shift_rad: 0.035`, `hair_glint_weight: 0.35`, `thin_film_default_ior: 1.5`, `clearcoat_ior: 1.5` |
| `Render/Visuals/gtao_and_temporal_visuals_config.json` | All 6 toggles `true`; `gtao_slices: 2`, `gtao_steps_per_side: 3`, `gtao_world_radius_cm: 48.0`, `contact_shadow_steps: 4`, `tsr_base_history_weight: 0.9`, `tsr_reactive_suppression: 0.92`, `froxel_dim_x/y/z: 128/72/64`, `fog_anisotropy_g: 0.72` |
| `Camera/physical_lens_config.json` | `sensor.format: "full_frame_36x24"` (`36×24 mm`, `5.95 µm`, ISO 800, 15.5 st, `"global"`), `optics.{focal_length_mm: 35.0, aperture_fstop: 2.0, optical_transmission: 0.92, shutter_angle_deg: 180.0, frame_rate_fps: 60.0}`, `autofocus.{max_speed_diopters_per_sec: 4.5, natural_omega: 14.0}` |
| `Camera/optical_filters_and_film_config.json` | `film_stock.{default_stock: "kodak_vision3_500t", blend_weight: 1.0, enable_halation: true, enable_grain: true, output_display_p3: false}`, `matte_box_defaults.{polarizer_efficiency: 0.94, polarizer_surface_ior: 1.333}`, `gpu_budget.{dof_max_coc_px: 12.0, glare_pyramid_divisor: 4}` |
| `Camera/camera_director_config.json` | `default_blend_rate: 8.0`, `default_fps: 60`, `follow_spring_arm` (`320 cm`, `35 mm f/2.8`), `combat_lock_on` (`340–520 cm`, `32 mm f/2.8`), `aim_over_shoulder` (`65 mm f/2.0`), `cinema_optics.{default_film_stock: "neutral_linear", film_blend_weight: 0.0}` |
| `Color/color_management_config.json` | `default_working_space: "acescg_ap1"`, `default_adaptation_method: "cat16"`, `enable_aces_rgc: true`, `rgc_threshold_rgb: [0.815, 0.803, 0.88]`, `rgc_limit_rgb: [1.147, 1.264, 1.312]`, `rgc_power: 1.2`, `jzazbz_reference_peak_nits: 10000.0` |
| `Color/spectral_engine_config.json` | `default_illuminant: "cie_d65"`, `default_uplift_space: "rec709_srgb"`, `quadrature_bins: 32`, `seed_lut_dim: 16`, `gauss_newton_max_iters: 16`, **`gpu_polish_iters: 10`** *(disk JSON default!)*, `default_multi_bounce_count: 4`, `enable_fluorescence: true` |
| `Color/hdr_display_and_grading_config.json` | `default_display_target: "apple_xdr_edr"`, `default_tonemapper: "aces_2_0"`, `sdr_reference_white_nits: 100.0`, `xdr_peak_nits: 1600.0`, `hdr10_mastering_peak_nits: 1000.0`, `enable_aces_rgc_pre_grade: true`, `enable_3d_lut: true`, `scope_width/height: 256/256`, `max_cube_lut_dim: 256` |
| `Cinematics/sequencer_config.json` | `default_fps_num/den: 60/1`, `default_blend_in/out_sec: 0.65/0.75`, `default_viseme_anticipation/release_sec: 0.055/0.075`, `bilabial_dominance_boost: 1.65`, `max_eye_yaw/pitch_up/down_deg: 35/20/25`, `resting_blink_interval_sec: 3.8`, `resting_breath_hz: 0.24`, `event_ring_capacity: 256` |

---

## 12. Studio Look-Dev Recipe Gallery (Three Complete End-to-End Shots)

Below are three ready-to-adapt cinematic look-dev recipes showing how `LightStudio`, `SpectralEngine`, `PhysicalLens`, `OpticalFilterStack`, `FilmStockState`, and `HdrDisplayAndGrading` lock together without breaking physical calibration:

### Recipe 1: Moonlit Wet Harbor (400,000:1 Lunar Range + Brewster Polarization + Vision3 500T)

| Stage | Exact API Selection & Calibration |
| --- | --- |
| **Lighting & Sky** | `LightStudio::applyPreset(LightingPreset::MoonlitHarbor)` → Full Moon `0.25 lx` (`7600 K`, `46°` el) + Stars `1.0` + Aurora `0.35` + `PierGasLantern` (`180 cd`, `2450 K`, `kFlickerGasMantle`, IES slice `0`). `SkyAtmosphereState::toUniforms()` auto-scales FP16 LUT range down to `0.001` so zero banding occurs! |
| **Spectral & Reflections** | Uplift pier woodwork/coats under `kIlluminantGasMantleWelsbach` (authentic ThO₂/CeO₂ selective green-yellow emission); `HybridReflections` `enable_water_film_optics: true` (`R + T <= 1.0`, `water_absorption_sigma_m: [0.45, 0.12, 0.05]`, virtual-hit parallax `< 0.5 px`). |
| **Camera & Matte-Box** | `LensPresetId::CookeS4_50mmT2` (`FullFrame_36x24`, `T2.0`, `8` curved blades, `EV100 = -1.5`, ISO `800`) + `makePolarizer(rot=1.57, ior=1.333)` cutting selective water glare + `makeDiffusion(BlackProMist_1_8)` for subtle gas-lantern halation. |
| **Film & XDR Mastering** | `FilmStockId::KodakVision3_500T` (`outputDisplayP3 = 0`) → `kToneMapperAces2_0` → `kDisplayAppleXdrEdr` (`1,600 nits` peak on specular lantern sparks while harbor shadows rest cleanly above `0.05 nit` floor). |

### Recipe 2: Noir Foggy Alley With Split-Diopter & Sodium-Vapor Metamerism

| Stage | Exact API Selection & Calibration |
| --- | --- |
| **Lighting & Shadows** | `LightStudio::applyPreset(LightingPreset::NoirStreetlampFog)` → `AlleyStreetlamp` (`2,400 cd`, `2850 K`, gobo `58°` volumetric god-rays) + `WetSignageNeon` (`850 nits`, `kFlickerFluorescentBallast`) + `RestirGi` (`100K` city windows) + `RadianceCascades` (`BilinearFix` ON so alley doors seal cleanly). |
| **Spectral Metamerism** | Light street pedestrians under `kIlluminantSodiumVaporLpsHps` (`589.3 nm` Na-D doublet) so metameric fabrics shift realistically (`ΔE2000 > 8.0`) as characters walk from cyan neon into amber streetlamp cones. |
| **Camera & Matte-Box** | `LensPresetId::Anamorphic40mmT2` (`Super35_3Perf`, `2.0×` squeeze, `0.18` mumps) + `makeSplitDiopter(power=+2.0, seamSoftness=0.06)` keeping both foreground hand (0.5 m) and distant silhouette (12 m) sharp + `makeStreakOrStarburst(AnamorphicBlue, 0.38)`. |
| **Film & Mastering** | `FilmStockId::KodakDoubleX_5222` (for monochrome silver-halide noir) OR `FujiEterna_500T` (for color noir) → `kToneMapperAgX` → `kDisplayDciP3Theater` (D63, `gamma 2.6`) or `kDisplayAppleXdrEdr`. |

### Recipe 3: Calibrated Hero Asset Look-Dev Turntable (Zero Color Distortion)

| Stage | Exact API Selection & Calibration |
| --- | --- |
| **Lighting & Furnace Check** | First verify `LightingPreset::NeutralWhiteFurnace` (confirm all 7 `AaaShadingModels` lobes read `<= 1.005` on GPU scopes), then switch to `LightingPreset::Studio3PointLookdev` (`KeySoftbox45` `5400 K`, `FillReflectorCard` `38 nits`, `HairShoulderRim` linked to `kLightChannelHeroBody \| kLightChannelHeroRim`). |
| **Camera & Optics** | `LensPresetId::MasterPrime35mmT1_3` (APO `Vd=92.0`, `k1=-0.004`, breathing `0.05`) or `85 mm` portrait equivalent; **empty `OpticalFilterStack`** (no diffusion/streaks/polarizer biasing roughness perception); `FilmStockId::NeutralLinear` (`blend_weight: 0.0`). |
| **Mastering & Scopes** | `kToneMapperKhronosPbrNeutral` (zero hue/saturation skew on calibrated albedos) → `kDisplaySrgbIec` / `kDisplayAppleXdrEdr`, with `enable_false_color_overlay: true` toggled periodically to confirm zero out-of-gamut albedo spikes! |

---

## 13. Verified C++ ↔ Metal Cinematography, Lighting & Color ABI Struct Footprints

Always rely on the live `static_assert(sizeof(...))` byte sizes below when wiring Metal compute encoders (several older header comments lag behind these verified sizes):

| Subsystem | Shared ABI Struct | Verified `static_assert` Size | Alignment / Notes |
| --- | --- | ---: | --- |
| `LightStudio` | `StudioLightRecord` | **`64 B`** | 2 lights per 128 B cache line |
| `AreaIesGoboLights` | `AreaLightGpu` / `AreaSurfaceQuery` / `AreaShadeResult` / `AreaEvalUniforms` | `128 B` / `80 B` / `48 B` / `32 B` | `VolumetricGoboQuery`: `48 B`; LTC LUT = exact `32,768 B` |
| `PhysicalSkyAtmosphere` | `SkyAtmosphereUniforms` / `SkyIblShData` / `SkySampleQuery` | `256 B` / `160 B` / `32 B` | `SkySampleResult`: `16 B`; Total 4-LUT + IBL `< 1 MiB` |
| `SoftCachedShadows` | `VsmPageTableEntry` / `VsmDirtyPageJob` / `ShadowCasterGpu` / `ShadowUniforms` | `8 B` / `16 B` / `64 B` / `64 B` | `ShadowReceiverQuery`/`EvalResult`: `32 B` |
| `RadianceCascades` | `RcPrimitive` / `RcUniforms` / `RcQuery` / `RcQueryResult` | `64 B` / `112 B` / `48 B` / `32 B` | 5 cascades @ `128×128×1` = `~4.3 MiB` |
| `RestirGi` | `RestirReservoir` / `RestirLight` / `RestirAliasEntry` / `RestirUniforms` | `32 B` / `32 B` / `8 B` / `80 B` | `RestirSurface`/`Occluder`: `32 B`; max `131,072` lights |
| `SpectralCaustics` | `CausticUniforms` / `ThinFilmQuery` / `ThinFilmResult` | `112 B` / `32 B` / `16 B` | 4 Wilkie hero wavelengths `[380, 780]` nm + inline single-slab & 32-bit `speciesCount` |
| `NeuralRadianceCache` | `NrcQuery` / `NrcTrainSample` / `NrcUniforms` / `NrcTrainStats` | **`48 B`** / `96 B` / `96 B` / `16 B` | Exact model + Adam footprint = **`114,048 B` (`111.375 KiB`)** |
| `HybridReflections` | `HybridReflectionsUniforms` / `RtInstanceMaterial` / `MissedRayWorkItem` | **`480 B`** / `64 B` / `8 B` | `HybridReflectionStats`: `32 B`, `HybridRtIndirectArgs`: `16 B` |
| `AaaShadingModels` | `AaaShadingUniforms` / `AaaBrdfEvalInput` / `AaaBrdfEvalOutput` | **`224 B`** / `112 B` / `32 B` | `0 B` persistent VRAM |
| `GtaoAndTemporalVisuals` | `GtaoTemporalUniforms` | **`384 B`** | Half-res XeGTAO + Contact + Reactive TSR + Froxels |
| `CameraOptics` & `PhysicalLens` | `CameraOpticsUniforms` / `SensorGate` / `AutofocusPuller` / `OpticalFilterStack` | `512 B` / **`28 B`** / **`60 B`** / `264 B` | `FilmStockState`: `52 B`; `PhysicalLensState <= 256 B`; `CinemaCameraRig <= 1024 B` |
| `ColorManagement` & `Spectral` | `AcesRgcParams` / `SpectrumCoeffs` / `FluorescentMaterial` / `IlluminantSpdTables` | `32 B` / `12 B` / `32 B` / **`2,112 B`** | `ColorManagementTable <= 2 KiB`; 16³ seed LUT = `48 KiB` |
| `HdrDisplayAndGrading` | `PackedLutEntry16` / `ScopeSummaryStats` | `6 B` / `64 B` | 33³ `.cube` = `215,622 B` (`210.6 KiB`); 3 scopes = `1.25 MiB` |
| `Sequencer` (`"OSQ1"` v3) | `PackedQuat64` / `FacsKeyframe` / `VisemeKeyframe` / `AtmosphereKeyframe` / `CameraTrackKey` | `8 B` / `8 B` / `12 B` / `40 B` / `88 B` | `< 16 B/keyframe` avg; 60 s cutscene `< 24 KiB` |

---

## 14. Multi-Target HDR Mastering Switcher, ACES 1.3 RGC Round-Trip & Live GPU Scope QC Harness

Studios routinely master one timeline simultaneously for **Apple XDR 1,600-nit EDR** (live Mac playback), **HDR10 PQ Rec.2020** (living-room OLED trailers), **DCI-P3 D63** (theatrical DCP), and **Rec.709 BT.1886** (broadcast/web SDR) while validating zero gamut inversion and exact pixel accounting via `ScopeSummaryStats`:

```objc++
#include "Engine/Color/ColorManagement.hpp"
#include "Engine/Color/HdrDisplayAndGrading.hpp"
#include <cstdio>
#include <array>

using namespace engine::color;

struct MasteringQcMetrics {
    DisplayTargetId target{};
    double clippedPct   = 0.0;
    double outOfGamutPct = 0.0;
    double crushedPct   = 0.0;
    uint64_t totalPx    = 0u;
};

// Switch cleanly across all 4 studio deliverables from ONE scene-referred ACEScg AP1 frame:
std::array<MasteringQcMetrics, 4> runMultiDeliverableMasteringQc(
    id<MTLCommandQueue> queue,
    HdrMasteringAndScopesEngine& masterEngine,
    const engine::core::ConfigRegistry& configs,
    id<MTLTexture> sceneLinearAcesCg4k,
    id<MTLTexture> stagingOutput4k,
    const AdobeCubeLut3D* showLut,
    float liveMacXdrHeadroom) {

    const auto cmCfg  = *engine::core::requireConfigOrThrow(ColorManagementConfig::loadDefaultConfig(configs));
    const auto hdrCfg = *engine::core::requireConfigOrThrow(HdrDisplayAndGradingConfig::loadDefaultConfig(configs));

    // 1. Verify invertible ACES 1.3 Reference Gamut Compression (S-2021-004) round-trip (< 1e-5):
    const AcesRgcParams rgc = makeDefaultAcesRgcParams();
    const simd_float3 extremeNeonAcesCg = { 2.4f, -0.18f, 1.9f };
    const simd_float3 compressed = acesRgcForward(extremeNeonAcesCg, rgc);
    const simd_float3 recovered  = acesRgcInverse(compressed, rgc);
    assert(simd_length(recovered - extremeNeonAcesCg) < 1e-4f);

    // 2. Verify 18-core CPU ColorManagementTable batch conversion parity (< 1e-6 vs GPU):
    ColorManagementTable cmTable{};
    cmTable.rebuild(cmCfg);

    const std::array<DisplayTargetId, 4> targets = {
        kDisplayAppleXdrEdr,       // Display P3 D65 Linear Extended EDR up to 1,600 nits
        kDisplayHdr10PqRec2020,    // Rec.2020 D65 + SMPTE ST-2084 PQ (1,000 nits)
        kDisplayDciP3Theater,      // DCI-P3 D63, gamma 2.6
        kDisplayRec709Bt1886       // Rec.709 D65, BT.1886 gamma 2.4 (0.05 nit black)
    };

    std::array<MasteringQcMetrics, 4> report{};
    for (size_t i = 0; i < targets.size(); ++i) {
        @autoreleasepool {
            id<MTLCommandBuffer> cmdBuf = [queue commandBuffer];
            const HdrGradingUniforms u = buildHdrGradingUniforms(
                hdrCfg, cmCfg,
                uint32_t(sceneLinearAcesCg4k.width),
                uint32_t(sceneLinearAcesCg4k.height),
                kColorSpaceAcesCg_Ap1,
                targets[i],
                kToneMapperAces2_0,
                liveMacXdrHeadroom,
                showLut,
                /*enableFalseColor=*/false);

            // Single fused 4K pass (< 0.45 ms p50): ACES RGC -> Log/CDL -> 33^3 LUT -> ODT -> 3 Scopes:
            masterEngine.encodeClearScopes(cmdBuf);
            masterEngine.encodeFusedGradeOdtAndScopes(cmdBuf, u, sceneLinearAcesCg4k, stagingOutput4k);
            [cmdBuf commit];
            [cmdBuf waitUntilCompleted];

            const ScopeSummaryStats& s = masterEngine.scopeSummary();
            // Exact 100% 4K pixel accounting: 3840 * 2160 == 8,294,400 pixels!
            const double invTotal = (s.totalPixels > 0u) ? (100.0 / double(s.totalPixels)) : 0.0;
            report[i] = MasteringQcMetrics{
                targets[i],
                double(s.clippedPixels)      * invTotal,
                double(s.outOfGamutPixels)   * invTotal,
                double(s.crushedBlackPixels) * invTotal,
                s.totalPixels
            };
        }
    }
    return report;
}
```

### 14.1 Interpreting Live GPU Scope Signals (`lumaWaveform`, `rgbParade`, `cieVectorscope`)

| Scope Buffer (`HdrMasteringAndScopesEngine`) | Exact Resolution & VRAM | Diagnostic Signal to Watch During Color Grading |
| --- | --- | --- |
| `lumaWaveform()` | `256 × 256` (`256 KiB`) | Horizontal image sweep vs. luminance; verify skin midtones land near `0.40–0.55` SDR / `35–55 nits` and specular highlights roll smoothly into `1,000–1,600 nit` EDR headroom without flat-top clipping |
| `rgbParade()` | `3 × 256 × 256` (`768 KiB`) | Separated R/G/B waveforms; instantly reveals color casts in deep shadows (lifted blue toe) or highlight channel skew when comparing `ACES 2.0` vs. `AgX` |
| `cieVectorscope()` | `256 × 256` (`256 KiB`) | Chromaticity plotted on CIE 1931 `xy` horseshoe with Rec.709 / Display P3 / Rec.2020 gamut triangles; confirms ACES 1.3 RGC keeps neon lights smoothly inside target gamut |
| `scopeSummary()` (`ScopeSummaryStats`, `64 B`) | Exact integer counters | Automated CI gate: assert `outOfGamutPixels == 0` under `enable_aces_rgc_pre_grade: true` and `totalPixels == width * height` (`8,294,400` @ 4K) |
| `kHdrFlagFalseColor` Overlay | Zero extra VRAM | Paints any out-of-gamut pixel beyond `out_of_gamut_tolerance (0.001)` solid magenta `{1.0, 0.0, 0.85}` in live viewport |

### 14.2 Perceptual Color Interpolation & HDR Gamut Verification Helpers (`ColorManagement.hpp`)

When blending sky tints, UI accents, or emissive particle ramps in wide-gamut HDR without muddy grey midpoints or abrupt hue twists, use `ColorManagement`'s perceptual color-space functions instead of naive linear RGB `mix()`:
- **SDR / UI / Midtone Hue-Preserving Gradients:** `lerpOklchLinearSrgb(a, b, t)` (via `linearSrgbToOklab` → `oklabToOklch`, `< 1e-5` round-trip).
- **HDR Emissive & 10,000-Nit Mastering Gradients:** `xyzD65NitsToJzAzBz(xyzNits)` / `jzAzBzToXyzD65Nits` / `jzAzBzToJzCzhz` (`< 2e-4` relative error all the way to `10,000 nits`).
- **Automated Look-Dev Parity Regression Testing:** `cieDeltaE2000` (FP32 CPU/GPU) and `cieDeltaE2000Double` (FP64 CPU, validated against all 16 Sharma 2005 reference pairs to `< 1e-4` CPU / `< 1e-3` GPU) — flag any shader/LUT regression where `ΔE2000 > 1.0` (just-noticeable difference threshold) on neutral look-dev reference plates!

### 14.3 `CameraOptics` 16-Bit `OpticsActiveFlags` & Function-Constant PSO Specialization Map

`CameraOptics.h` packs all 16 physical optical layers into `CameraOpticsUniforms::activeFlags` (`512 B` = 4 Apple Silicon cache lines), while `CameraOpticsPipeline` selects the leanest zero-branch specialized PSO automatically via Metal `[[function_constant(0)]]` (`extendedModes`) and `[[function_constant(1)]]` (`cinemaLayers`):

| Flag Bit (`OpticsActiveFlags`) | Specialized PSO Tier | Physical Optical / Emulsion Layer Activated |
| --- | --- | --- |
| `Distortion`, `ChromaticAberration`, `Vignette`, `InfiniteFar` | `psoCompositeLean_` (`FC0=0, FC1=0`) | Brown-Conrady `k1..k3`/`p1..p2` lens warp, Abbe `Vd` lateral/longitudinal CA, natural+mechanical vignetting |
| `Dof`, `GraduatedNd`, `Polarizer`, `Diffusion`, `StreakStar`, `Halation`, `FilmStock`, `FilmGrain` | `psoCompositeCinema_` (`FC0=0, FC1=1`) | Quarter-res oval anamorphic bokeh, Fresnel/Rayleigh polarizer, Black Pro-Mist halation, H&D / LogC4 / IPP2 stock + grain |
| `SplitDiopter`, `ColorGel`, `IrUv`, `MonochromeStock` | `psoCompositeFull_` (`FC0=1, FC1=1`) | Dual-plane split diopter seam, Wratten/CC color conversion gels, `720/850 nm` IR Wood-effect / `365 nm` UV fluorescence, Double-X mono |

### 14.4 Exact Metal Kernel Bindings for Optics, Color Management, Spectral & HDR Mastering

| Shader File & Kernel | Buffer Bindings | Texture Bindings |
| --- | --- | --- |
| `CameraOptics.metal` :: `cameraOpticsPrefilter` / `QuarterBokeh` / `GlareFused` / `Composite` | `b0=Prefilter/Blur/OpticsUniforms (32/64/512 B)` | Scene HDR (`RG11B10F`), Reversed-Z Depth (`R32F`), 4 single-heap quarter/eighth textures (`5.44 MiB` total) |
| `ColorManagement.metal` :: `colorSpaceConvertBatchKernel` / `PerceptualRoundTrip` / `DeltaE2000Batch` / `AcesRgcBatch` | `b0=Uniforms`, `b1=inRgb`, `b2=outRgb` (or `b1=labA, b2=labB, b3=outDeltaE`) | — (18C CPU parity `< 1e-6`) |
| `SpectralEngine.metal` :: `spectralUpliftBatchKernel` / `spectralRelightBatchKernel` | `b0=SpectralUpliftUniforms`, `b1=seedLut16^3 (48 KiB)`, `b2=spds (2,112 B)`, `b3=queries (64 B)`, `b4=out` | — (`gpu_polish_iters: 10` on disk) |
| `HdrDisplayAndGrading.metal` :: `gradeOdtAndScopesKernel` | `b0=HdrGradingUniforms`, `b1=packedCubeLut16 (210.6 KiB)`, `b2=waveform`, `b3=parade`, `b4=vectorscope`, `b5=ScopeSummaryStats (64 B)` | `t0=sceneLinearIn`, `t1=outDisplayOdt` (`< 0.45 ms` @ 4K fused!) |
