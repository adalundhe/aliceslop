# OrraMetal Preset Pack P1: Visuals, Cinema Camera, Lighting/Sky & Spectral Color

> **Pack Root:** `OrraMetal/Engine/Presets/Packs/VisualsAndCinema/**`  
> **Inventory:** **65 curated presets** across **4 visual groups** (`CameraAndFilm`: 20, `LightingAndSky`: 18, `ColorAndSpectral`: 14, `RenderAndVisuals`: 13), comprising **218 strict partial deep-JSON overlay files** covering **24 / 24 (100%)** of OrraMetal's `Engine/Config/{Camera,Color,Render}/**` schemas.  
> **Zero-Fuss Stacking:** Every preset directory is auto-discovered by `engine::core::PresetLibrary::discover()` and works immediately with zero C++ changes via `ORRA_CONFIG_OVERRIDES=dir1:dir2:...` or 1-line C++ `PresetLibrary::applyStack({...})`.

---

## Table of Contents

1. [Visuals & Cinema Stacking Architecture](#1-visuals--cinema-stacking-architecture)
2. [Look-Dev Selection Trees (Mermaid Flowcharts)](#2-look-dev-selection-trees-mermaid-flowcharts)
   - [2.1 CameraAndFilm Decision Tree](#21-cameraandfilm-decision-tree)
   - [2.2 LightingAndSky Decision Tree](#22-lightingandsky-decision-tree)
   - [2.3 ColorAndSpectral Decision Tree](#23-colorandspectral-decision-tree)
   - [2.4 RenderAndVisuals Decision Tree](#24-renderandvisuals-decision-tree)
3. [Complete 65-Preset Reference Catalog](#3-complete-65-preset-reference-catalog)
   - [3.1 CameraAndFilm (20 Presets)](#31-cameraandfilm-20-presets)
   - [3.2 LightingAndSky (18 Presets)](#32-lightingandsky-18-presets)
   - [3.3 ColorAndSpectral (14 Presets)](#33-colorandspectral-14-presets)
   - [3.4 RenderAndVisuals (13 Presets)](#34-renderandvisuals-13-presets)
4. [Curated Multi-Preset Stacking Recipes](#4-curated-multi-preset-stacking-recipes)
5. [Base Schema Coverage & Strict Validation Contract](#5-base-schema-coverage--strict-validation-contract)

---

## 1. Visuals & Cinema Stacking Architecture

Presets in `Packs/VisualsAndCinema/**` are engineered to compose cleanly left-to-right over OrraMetal's base `Engine/Config/**` defaults and existing `Performance/*` or `Genre/*` profiles. Because every file is a **partial deep-JSON overlay**, stacking a `LightingAndSky` mood, a `CameraAndFilm` lens/stock, a `ColorAndSpectral` display/metamerism profile, and one or more `RenderAndVisuals` subsystem toggles mutates only the targeted leaves while leaving untouched sibling keys intact.

```mermaid
flowchart TD
    Base["Base Engine/Config (24 Camera, Color & Render Schemas)"] --> L1["Layer 1: Performance / Hardware Budget"]
    L1 --> L2["Layer 2: Genre / Gameplay Profile"]
    L2 --> Sky["Layer 3a: LightingAndSky (18 Atmospheres, Time-of-Day & Practicals)"]
    Sky --> Cam["Layer 3b: CameraAndFilm (20 Lenses, Sensor Gates, Film Stocks & Filters)"]
    Cam --> Col["Layer 3c: ColorAndSpectral (14 HDR Targets, Metamerism, Grades & QA)"]
    Col --> Ren["Layer 5: RenderAndVisuals (13 GI, Neural, Wave-Optics, SSS & TSR Toggles)"]
    Ren --> Audit["Strict RFC 8259 Deep-Merge + PresetLibrary Schema & Range Audit"]
    Audit --> Live["Live Metal Pipeline (Zero C++ Changes, Transactional Hot-Reload)"]
```

**Recommended intra-layer order when stacking within Layer 3:** apply `LightingAndSky` first, then `CameraAndFilm`, then `ColorAndSpectral` last so your display target (`HDR10_PQ_*`, `DisplayP3_MacBook_SDR`, `DciP3_Theatrical_2_6`, or `KhronosPbrNeutral_AssetQA`) has final authority over output tone-mapping and EDR headroom.

---

## 2. Look-Dev Selection Trees (Mermaid Flowcharts)

### 2.1 CameraAndFilm Decision Tree

```mermaid
flowchart TD
    CStart["Choose CameraAndFilm Preset"] --> CBranch{"Primary Optical Goal?"}
    CBranch -->|"Cinema Glass & Sensor Format"| CLens{"Perspective & Format?"}
    CBranch -->|"Photochemical / Digital Emulsion"| CStock{"Lighting Balance & Palette?"}
    CBranch -->|"Specialty Matte-Box Filter"| CFilter{"Optical Effect?"}
    CLens -->|"Warm 50mm Portrait Roll-Off"| C1["CookeS4_50mm_WarmSkin"]
    CLens -->|"Razor T/1.3 Shallow DoF"| C2["MasterPrime35mm_T1_3_ShallowDof"]
    CLens -->|"Monumental 70mm Scale"| C3["Imax70mm_15Perf_Epic"]
    CLens -->|"Large-Format Digital Latitude"| C4["ArriAlexa65_65mm_LogC4"]
    CLens -->|"Kinetic 35mm Handheld"| C5["Super35_3Perf_Handheld"]
    CLens -->|"Deep-Focus Street Doc"| C6["MicroFourThirds_StreetDoc"]
    CLens -->|"16mm Architectural Lines"| C7["UltraWide16mm_Architectural"]
    CLens -->|"400mm Background Compression"| C8["Telephoto400mm_Compression"]
    CStock -->|"3200K Night / Tungsten Halation"| C9["KodakVision3_500T_Tungsten"]
    CStock -->|"5500K Crisp Daylight Negative"| C10["KodakVision3_250D_Daylight"]
    CStock -->|"Low-Contrast Soft Pastel"| C11["FujiEterna_500T_Pastel"]
    CStock -->|"Vivid Deep-Black Slide"| C12["Kodachrome64_PunchySlide"]
    CStock -->|"Classic Hollywood 3-Strip"| C13["Technicolor3Strip_Classic"]
    CStock -->|"Punchy VistaVision Digital"| C14["RedIPP2_HighContrast"]
    CFilter -->|"720nm Surreal Wood-Effect IR"| C15["IR720nm_WoodEffect_Surreal"]
    CFilter -->|"850nm Pure Monochrome IR"| C16["IR850nm_MonochromeNoir"]
    CFilter -->|"365nm UV Forensic Glow"| C17["UV365nm_ForensicGlow"]
    CFilter -->|"Dreamy Highlight Diffusion"| C18["BlackProMist_DreamyHalation"]
    CFilter -->|"Cut Wet Surface Glare"| C19["BrewsterPolarizer_WetGlareCut"]
    CFilter -->|"2.0x Scope Blue Streaks"| C20["AnamorphicStreak_BlueSciFi"]
```

### 2.2 LightingAndSky Decision Tree

```mermaid
flowchart TD
    LStart["Choose LightingAndSky Preset"] --> LEnv{"Exterior Sky or Interior / Practical?"}
    LEnv -->|"Exterior Sky & Astronomical"| LTime{"Time of Day / Atmosphere?"}
    LEnv -->|"Interior / Practical / Architectural"| LInt{"Primary Light Motivation?"}
    LTime -->|"Early Morning Mist"| L1["Dawn_GoldenLowSun"]
    LTime -->|"Harsh Arid Midday"| L2["HighNoon_CrispDesert"]
    LTime -->|"Fiery Grazing Shadows"| L3["Sunset_LongShadows"]
    LTime -->|"Ozone Cobalt Blue Hour"| L4["CivilTwilight_OzoneBlueHour"]
    LTime -->|"Legible Silver Moonlight"| L5["FullMoon_SilverNight"]
    LTime -->|"Pitch-Black Dark Sky"| L6["StarlitNewMoon_PitchBlack"]
    LTime -->|"Surreal Eclipse Totality"| L7["TotalSolarEclipse_Corona"]
    LTime -->|"Exoplanet Twin-Star Haze"| L8["BinaryDualSun_Alien"]
    LTime -->|"Diffuse Cloud Softbox"| L17["OvercastSoftbox_Exterior"]
    LInt -->|"1900K Hearth & Candles"| L9["CandlelitTavern_Flicker"]
    LInt -->|"Dense Fog & Gas Lanterns"| L10["GaslightFog_Victorian"]
    LInt -->|"Clinical Green-Spiked Tubes"| L11["FluorescentCorridor_Industrial"]
    LInt -->|"Blinding High-EV Arc Sparks"| L12["ArcWelder_WorkshopSparks"]
    LInt -->|"Jewel Colored Glass Shadows"| L13["StainedGlassCathedral_ColoredShadows"]
    LInt -->|"Slatted Noir Window Bars"| L14["VenetianBlinds_FilmNoir"]
    LInt -->|"Harsh Single Overhead Bulb"| L15["Interrogation_HardOverhead"]
    LInt -->|"Calibrated Track IES Spots"| L16["MuseumGallery_TrackIES"]
    LInt -->|"Sunlit Window Sky Portals"| L18["WarmInterior_SkyPortals"]
```

### 2.3 ColorAndSpectral Decision Tree

```mermaid
flowchart TD
    MStart["Choose ColorAndSpectral Preset"] --> MGoal{"Primary Color Goal?"}
    MGoal -->|"Calibrated Display Mastering"| MDisp{"Target Display / Standard?"}
    MGoal -->|"Physical Spectral Transport"| MSpec{"Narrowband / UV Light Source?"}
    MGoal -->|"Stylized Photochemical Grade"| MGrade{"Print Process?"}
    MGoal -->|"Look-Dev & Accessibility QA"| MQA{"Inspection Purpose?"}
    MDisp -->|"1000-Nit OLED HDR10 PQ"| M1["HDR10_PQ_1000Nit_Master"]
    MDisp -->|"4000-Nit Reference PQ AP0"| M2["HDR10_PQ_4000Nit_Reference"]
    MDisp -->|"BT.2100 Live Broadcast HLG"| M3["HLG_BT2100_LiveBroadcast"]
    MDisp -->|"DCI-P3 D63 2.6 Theater DCP"| M4["DciP3_Theatrical_2_6"]
    MDisp -->|"Apple Display P3 SDR"| M5["DisplayP3_MacBook_SDR"]
    MDisp -->|"ACEScg XDR Grading Work"| M14["ACEScg_HighHeadroom_Work"]
    MSpec -->|"589nm Streetlamp Collapse"| M7["SodiumVapor_NightMetamerism"]
    MSpec -->|"19th-Century Welsbach Glow"| M8["GasMantle_WarmMetamerism"]
    MSpec -->|"Blacklight Stokes Fluorescence"| M9["UvFluorescence_Nightclub"]
    MGrade -->|"Silver-Retention Gritty"| M10["BleachBypass_Gritty"]
    MGrade -->|"Silver-Sulfide Archival"| M11["WarmSepia_Archival"]
    MQA -->|"Zero-Skew Albedo Truth"| M6["KhronosPbrNeutral_AssetQA"]
    MQA -->|"M-Cone Green Deficiency Sim"| M12["ColorblindQA_DeuteranopiaSim"]
    MQA -->|"L-Cone Red Deficiency Sim"| M13["ColorblindQA_ProtanopiaSim"]
```

### 2.4 RenderAndVisuals Decision Tree

```mermaid
flowchart TD
    RStart["Choose RenderAndVisuals Override"] --> RNeed{"Bottleneck or Fidelity Target?"}
    RNeed -->|"Global Illumination & Lights"| RGI{"Scene Lighting Geometry?"}
    RNeed -->|"Reflections, Caustics & Glints"| ROpt{"Surface Optics?"}
    RNeed -->|"Characters, Contact & Shafts"| RHero{"Visual Hero Focus?"}
    RNeed -->|"Frame-Rate, VRAM & Clarity"| RPerf{"Performance / Temporal Goal?"}
    RGI -->|"Thin-Wall Interiors (Zero Leak)"| R1["ZeroLeak_Interior_RadianceCascades"]
    RGI -->|"100K+ Dynamic Lights / City"| R2["DenseLights_100K_RestirGi"]
    RGI -->|"Fast-Adapting Online Neural GI"| R4["NeuralGI_OnlineNRC_Ultra"]
    ROpt -->|"Dispersive Pools & Crystal"| R3["WaterAndGlass_SpectralCaustics"]
    ROpt -->|"Snow, Gemstones & Metal Flakes"| R6["PolarizedGlints_JewelryAndSnow"]
    ROpt -->|"Rain-Slick Full-Res Hybrid RT"| R8["MirrorWet_HybridReflections"]
    RHero -->|"Close-Up Skin SSS & Hair FOM"| R9["PortraitHero_BurleySssAndHair"]
    RHero -->|"Grounded Contact Micro-Shadows"| R10["CrispContact_XeGtaoAndMicroShadows"]
    RHero -->|"Dense Volumetric Light Shafts"| R12["VolumetricGodRays_DenseShafts"]
    RPerf -->|"25x Material VRAM Compression"| R5["NeuralTextures_25x_LeanVRAM"]
    RPerf -->|"120 Hz Foveated Optical VRS"| R7["VRS_AggressiveFoveated_120Hz"]
    RPerf -->|"Ghost-Free Fast Combat TSR"| R11["ReactiveTSR_FastMotionSharp"]
    RPerf -->|"Locked 60 fps 4K Console DRS"| R13["Checkerboard4K_ConsoleParity"]
```

---

## 3. Complete 65-Preset Reference Catalog

### 3.1 CameraAndFilm (20 Presets)

*Camera Lenses, Sensor Gates, Film Emulsions & Optical Filters (20 Presets)*  
Layer 3 (`LookDev / Art Direction`) — swaps cinema glass, large-format gates, photochemical negative/reversal stocks, infrared/UV pass filters, diffusion, polarizers, and anamorphic streaks.

| # | Preset Name | Layer | Overridden Modules | Summary | GPU / Memory Impact |
|---|---|---|---|---|---|
| 1 | `Packs/VisualsAndCinema/CameraAndFilm/AnamorphicStreak_BlueSciFi` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json`, `hdr_display_and_grading_config.json`, `post_process_config.json` | Front-anamorphic 2.0x scope 40mm T/2.0 cinema rig with signature cobalt streak halation, elliptical 7-blade bokeh, edge mumps, barrel curvature, and cool sci-fi highlight tint. | GPU: medium (22px oval bokeh CoC + half-res streak glare pyramid); Mem: negligible |
| 2 | `Packs/VisualsAndCinema/CameraAndFilm/ArriAlexa65_65mm_LogC4` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json`, `color_management_config.json` | Large-format 54.12x25.58mm ARRI ALEXA 65 digital cinema gate paired with 65mm f/2.0 Prime DNA optics, 17-stop LogC4 highlight latitude, and ARRI Wide Gamut 4 color pipeline. | GPU: low-medium (18px smooth CoC + AWG4 color pipeline); Mem: negligible |
| 3 | `Packs/VisualsAndCinema/CameraAndFilm/BlackProMist_DreamyHalation` | 3 | `optical_filters_and_film_config.json`, `physical_lens_config.json`, `post_process_config.json` | Tiffen Black Pro-Mist 1/2 optical diffusion filter look that wraps practical lights and speculars in a luminous dreamy halo while keeping shadow blacks deep and crisp. | GPU: low-medium (half-res glare pyramid + elevated bloom); Mem: negligible |
| 4 | `Packs/VisualsAndCinema/CameraAndFilm/BrewsterPolarizer_WetGlareCut` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `glint_polarized_vrs_config.json` | High-efficiency circular polarizer tuned to water's Brewster angle (IOR 1.333, 99% polarization efficiency), stripping blinding specular glare off wet roads, lakes, and foliage while deepening Rayleigh skies. | GPU: low (Stokes polarizer evaluation in matte box & wave-optics); Mem: negligible |
| 5 | `Packs/VisualsAndCinema/CameraAndFilm/CookeS4_50mm_WarmSkin` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json`, `hdr_display_and_grading_config.json` | Signature 'Cooke Look' 50mm T/2.0 spherical prime on full-frame 36x24 with smooth 8-blade focus rolloff, gentle warm skin rendering, and subtle Kodak 250D halation. | GPU: low (14px soft bokeh CoC + light halation pyramid); Mem: negligible |
| 6 | `Packs/VisualsAndCinema/CameraAndFilm/FujiEterna_500T_Pastel` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json`, `hdr_display_and_grading_config.json` | Velvety low-contrast Fujifilm Eterna 500T motion picture stock with lyrical cyan-emerald shadow pastel tones, gentle print contrast (0.86), and delicate highlight shoulder rolloff. | GPU: low (standard halation + smooth grain); Mem: negligible |
| 7 | `Packs/VisualsAndCinema/CameraAndFilm/IR720nm_WoodEffect_Surreal` | 3 | `optical_filters_and_film_config.json`, `physical_lens_config.json`, `hdr_display_and_grading_config.json`, `post_process_config.json` | Near-infrared 720nm pass-filter look evoking luminous snow-white foliage (Wood Effect), deep blackened skies, crimson-amber false-color split, IR longitudinal focus shift, and glowing halation. | GPU: low (boosted halation + bloom pass); Mem: negligible |
| 8 | `Packs/VisualsAndCinema/CameraAndFilm/IR850nm_MonochromeNoir` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json`, `hdr_display_and_grading_config.json` | Deep 850nm pure-infrared monochrome look combining zero visible-color leak, obsidian Rayleigh skies, luminous alabaster highlights, Double-X 5222 silver grain, and stark noir print contrast. | GPU: low (monochrome Double-X stock + high-contrast halation); Mem: negligible |
| 9 | `Packs/VisualsAndCinema/CameraAndFilm/Imax70mm_15Perf_Epic` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json` | Monumental 70.41x52.63mm 15-perf horizontal 70mm film gate with 65mm f/2.8 medium-wide optics, vast field of view paired with medium-format depth falloff, ultra-fine grain, and 24 fps cadence. | GPU: medium (22px large-format CoC + high-res glare pyramid); Mem: negligible |
| 10 | `Packs/VisualsAndCinema/CameraAndFilm/Kodachrome64_PunchySlide` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json`, `hdr_display_and_grading_config.json` | Iconic ISO 64 subtractive dye-coupler reversal slide emulsion with razor-fine grain, rich jewel-tone reds and yellows, tight 10.5-stop exposure latitude, and deep velvety D-max blacks. | GPU: very low (minimal halation + fine grain); Mem: negligible |
| 11 | `Packs/VisualsAndCinema/CameraAndFilm/KodakVision3_250D_Daylight` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json` | 5500K daylight-balanced 250 ISO color negative with fine T-grain microstructure, natural foliage greens, generous sun-bleached highlight shoulder, and ND 0.6 exterior exposure control. | GPU: low (fine grain + subtle daylight halation); Mem: negligible |
| 12 | `Packs/VisualsAndCinema/CameraAndFilm/KodakVision3_500T_Tungsten` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json`, `hdr_display_and_grading_config.json` | 3200K tungsten-balanced 500 ISO motion picture negative featuring rich shadow latitude, red-amber remjet highlight halation, tactile grain structure, and cool midnight shadow separation. | GPU: low (halation pyramid + grain pass); Mem: negligible |
| 13 | `Packs/VisualsAndCinema/CameraAndFilm/MasterPrime35mm_T1_3_ShallowDof` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json`, `post_process_config.json` | Ultra-fast apochromatic 35mm T/1.3 cinema prime with fluorite low-dispersion glass (Vd 92), negligible focus breathing (0.05), circular 9-blade bokeh, and 26px shallow-focus separation. | GPU: medium (26px CoC bokeh scatter + half-res glare pyramid); Mem: negligible |
| 14 | `Packs/VisualsAndCinema/CameraAndFilm/MicroFourThirds_StreetDoc` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json` | Agile 17.3x13.0mm Micro Four Thirds reportage setup with 17mm f/2.8 lens (34mm equivalent), deep zone-focused field depth, fast auto-exposure adaptation, and crisp handheld agility. | GPU: very low (7px tight CoC, halation off); Mem: negligible |
| 15 | `Packs/VisualsAndCinema/CameraAndFilm/RedIPP2_HighContrast` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json`, `color_management_config.json`, `hdr_display_and_grading_config.json` | Large-format 37.72x25.17mm VistaVision global-shutter sensor with REDWideGamutRGB color space, crisp IPP2 high-contrast output transform, apochromatic glass, and razor-clean shadows. | GPU: low (clean digital IPP2 rolloff without halation); Mem: negligible |
| 16 | `Packs/VisualsAndCinema/CameraAndFilm/Super35_3Perf_Handheld` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json` | Tactile 24.89x13.86mm Super35 3-perf film gate with 28mm cinema prime, organic handheld spring-arm sway, rolling shutter cadence, tactile Vision3 500T grain, and subtle gate weave. | GPU: low (12px CoC + standard halation & grain); Mem: negligible |
| 17 | `Packs/VisualsAndCinema/CameraAndFilm/Technicolor3Strip_Classic` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json`, `hdr_display_and_grading_config.json` | Golden-Age three-strip beam-splitter imbibition dye-transfer look with saturated crimson, emerald, and cobalt primaries, high theatrical print contrast, 24 fps cadence, and subtle gate weave. | GPU: low (dye-transfer curve + subtle gate weave & grain); Mem: negligible |
| 18 | `Packs/VisualsAndCinema/CameraAndFilm/Telephoto400mm_Compression` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json`, `post_process_config.json` | Super-telephoto 400mm f/2.8 apochromatic prime compressing distant backdrops into creamy 32px bokeh disks with subtle pincushion geometry, 11-blade iris, and long-standoff framing. | GPU: medium (32px wide-radius DoF CoC + half-res glare); Mem: negligible |
| 19 | `Packs/VisualsAndCinema/CameraAndFilm/UV365nm_ForensicGlow` | 3 | `optical_filters_and_film_config.json`, `hdr_display_and_grading_config.json`, `spectral_engine_config.json`, `post_process_config.json` | 365nm UV-pass inspection & detective-vision rig activating 64-bin spectral Stokes fluorescence (0.98 quantum yield) under mercury-arc UV excitation with glowing violet-cyan forensic bloom. | GPU: low-medium (spectral fluorescence + UV bloom & CA); Mem: negligible |
| 20 | `Packs/VisualsAndCinema/CameraAndFilm/UltraWide16mm_Architectural` | 3 | `camera_director_config.json`, `optical_filters_and_film_config.json`, `physical_lens_config.json`, `post_process_config.json` | Dramatic 16mm rectilinear ultra-wide prime stopped down to f/5.6 for deep architectural sharpness, pronounced leading lines, natural cosine-fourth vignetting, and leveled horizon framing. | GPU: very low (4px deep-focus CoC, grain/halation off); Mem: negligible |

### 3.2 LightingAndSky (18 Presets)

*Physical Sky Atmospheres, Time-of-Day, Practicals & Interior Moods (18 Presets)*  
Layer 3 (`LookDev / Art Direction`) — sets photometric EV100 exposure, Rayleigh/Mie/Chappuis ozone sky tables, PCSS/VSM shadow softness, IES/gobo beams, colored stained-glass shadows, and volumetric fog.

| # | Preset Name | Layer | Overridden Modules | Summary | GPU / Memory Impact |
|---|---|---|---|---|---|
| 1 | `Packs/VisualsAndCinema/LightingAndSky/ArcWelder_WorkshopSparks` | 3 | `spectral_engine_config.json`, `light_studio_config.json`, `post_process_config.json` | Blinding electric-arc flashes with UV-rich mercury-arc spectral emission, rapid 8.5x bright-adaptation exposure tracking, 4x EDR bloom headroom, and oily blue-white workshop smoke scatter. | GPU: low (boosted bloom + fast auto-exposure histogram); Mem: negligible |
| 2 | `Packs/VisualsAndCinema/LightingAndSky/BinaryDualSun_Alien` | 3 | `light_studio_config.json`, `physical_sky_atmosphere_config.json`, `soft_cached_shadows_config.json`, `post_process_config.json` | Exotic twin-star exoplanet atmosphere with dense 4.2x dust turbidity, low-ozone amber-ochre sky scatter out to 120 km aerial perspective, wide twin-source soft penumbra, and boosted multi-scattering. | GPU: medium-high (56-step sky + 64^3 aerial froxels + 40-tap PCSS); Mem: low-medium (+64^3 aerial froxel & high-res transmittance LUT) |
| 3 | `Packs/VisualsAndCinema/LightingAndSky/CandlelitTavern_Flicker` | 3 | `spectral_engine_config.json`, `light_studio_config.json`, `soft_cached_shadows_config.json`, `post_process_config.json` | Intimate 1900K beeswax candlelight and hearth interior at EV100 2.0 using true candle-flame spectral illuminant, 5-bounce warm color bleeding, cozy woodsmoke haze, and FOM hair shadows. | GPU: low-medium (32-tap soft shadows + 5-bounce spectral uplift); Mem: negligible |
| 4 | `Packs/VisualsAndCinema/LightingAndSky/CivilTwilight_OzoneBlueHour` | 3 | `light_studio_config.json`, `physical_sky_atmosphere_config.json`, `post_process_config.json` | Post-sunset Belt of Venus and deep cobalt twilight driven by 2.8x Chappuis ozone band absorption, crystal-clear 0.55 Mie turbidity, 48-step sky raymarch, and boosted sky-portal gain. | GPU: medium (48-step sky + 64-dir multi-scatter + 128px IBL); Mem: low |
| 5 | `Packs/VisualsAndCinema/LightingAndSky/Dawn_GoldenLowSun` | 3 | `light_studio_config.json`, `physical_sky_atmosphere_config.json`, `soft_cached_shadows_config.json`, `post_process_config.json` | Crisp early sunrise at EV100 10.5 with cool ozone zenith transitioning into peach-gold horizon haze, low-lying valley ground fog, 128px live sky IBL, and elongated soft PCSS penumbras. | GPU: medium (40-step sky raymarch + 128px IBL + 32-tap PCSS); Mem: low (+128px live IBL mip chain) |
| 6 | `Packs/VisualsAndCinema/LightingAndSky/FluorescentCorridor_Industrial` | 3 | `hdr_display_and_grading_config.json`, `spectral_engine_config.json`, `area_ies_gobo_lights_config.json`, `light_studio_config.json`, `post_process_config.json` | Clinical overhead tri-band fluorescent tube lighting modeled with CIE F11 spectral illuminant, 512 area-light capacity, 128px IES luminaire profiles, subtle green ballast cast, and dry corridor air. | GPU: low-medium (512 area/IES lights + 48-bin spectral uplift); Mem: low (+32 IES profile slots) |
| 7 | `Packs/VisualsAndCinema/LightingAndSky/FullMoon_SilverNight` | 3 | `light_studio_config.json`, `physical_sky_atmosphere_config.json`, `soft_cached_shadows_config.json`, `post_process_config.json` | Photometric full-moon illumination at EV100 -1.5 (0.08 nits nocturnal skylight), crisp 0.022 lunar shadow edge, silver-indigo nocturnal mist, and dark-adapted auto-exposure down to -8 EV100. | GPU: low-medium (128px nocturnal IBL + 24-tap PCSS); Mem: low |
| 8 | `Packs/VisualsAndCinema/LightingAndSky/GaslightFog_Victorian` | 3 | `spectral_engine_config.json`, `area_ies_gobo_lights_config.json`, `light_studio_config.json`, `physical_sky_atmosphere_config.json`, `post_process_config.json` | Thick 19th-century pea-soup street fog pierced by 2450K Welsbach gas-mantle lamps, 64-step volumetric gobo cones, 256px lantern masks, heavy 5.5x Mie turbidity, and glowing halo bloom. | GPU: medium (64-step volumetric gobo raymarch + dense exponential fog); Mem: low (+256px gobo & 128px IES LUTs) |
| 9 | `Packs/VisualsAndCinema/LightingAndSky/HighNoon_CrispDesert` | 3 | `light_studio_config.json`, `physical_sky_atmosphere_config.json`, `soft_cached_shadows_config.json`, `post_process_config.json` | Blazing overhead midday sun at EV100 15.2 with arid dust clarity out to 80 km, razor-tight solar shadow penumbra (0.012 UV), 64x64 VSM virtual shadow detail, and sun-baked sand bounce. | GPU: low-medium (64x64 VSM page grid + 32-step sky); Mem: low |
| 10 | `Packs/VisualsAndCinema/LightingAndSky/Interrogation_HardOverhead` | 3 | `area_ies_gobo_lights_config.json`, `light_studio_config.json`, `soft_cached_shadows_config.json`, `post_process_config.json` | Oppressive single bare overhead pendant at EV100 4.8 with ultra-hard 0.006 UV shadows, near-zero 0.06 nits ambient, 0.96 negative-fill walls, zero sky portals, and heavy vignette isolation. | GPU: low-medium (256px VSM pages + 48-step overhead cone); Mem: low |
| 11 | `Packs/VisualsAndCinema/LightingAndSky/MuseumGallery_TrackIES` | 3 | `spectral_engine_config.json`, `area_ies_gobo_lights_config.json`, `light_studio_config.json`, `soft_cached_shadows_config.json` | Architectural museum exhibition lighting featuring 64 calibrated IES track-spot profiles at 256px resolution, 128x64 LTC area LUTs, barn-door framing, CIE D50 gallery white, and cached static VSM pages. | GPU: medium (64 IES profiles + 256px VSM static page cache); Mem: low-medium (+64 IES LUT slices & 256px VSM pages) |
| 12 | `Packs/VisualsAndCinema/LightingAndSky/OvercastSoftbox_Exterior` | 3 | `light_studio_config.json`, `physical_sky_atmosphere_config.json`, `soft_cached_shadows_config.json`, `post_process_config.json` | Omnidirectional northern-sky cloud canopy acting as a giant softbox at EV100 11.2 with wide 0.16 UV soft PCSS penumbras (48 PCF taps), 128px overcast IBL wrap, and clean zero-glare shading. | GPU: medium (48-tap wide PCSS soft shadow filter + 128px IBL); Mem: low |
| 13 | `Packs/VisualsAndCinema/LightingAndSky/StainedGlassCathedral_ColoredShadows` | 3 | `area_ies_gobo_lights_config.json`, `light_studio_config.json`, `soft_cached_shadows_config.json`, `post_process_config.json` | High-resolution 1024px colored transmissive shadow maps paired with 512px volumetric stained-glass gobo shafts (64 raymarch steps), incense haze, and boosted clerestory sky portals. | GPU: medium-high (1024px colored transmissive map + 64-step volumetric gobos); Mem: medium (+1024px RGBA transmissive shadow map + 512px gobos) |
| 14 | `Packs/VisualsAndCinema/LightingAndSky/StarlitNewMoon_PitchBlack` | 3 | `light_studio_config.json`, `physical_sky_atmosphere_config.json`, `post_process_config.json` | True astronomical dark-sky site at EV100 -4.8 with 0.008 nits airglow floor, ultra-clear 0.22 Mie atmosphere, deep negative fill, and -12 EV100 dark adaptation so handheld torches and lanterns command the frame. | GPU: low (standard night sky + minimal fog); Mem: negligible |
| 15 | `Packs/VisualsAndCinema/LightingAndSky/Sunset_LongShadows` | 3 | `light_studio_config.json`, `physical_sky_atmosphere_config.json`, `soft_cached_shadows_config.json`, `post_process_config.json` | Dramatic late-afternoon crimson-amber sunset at EV100 9.0 with heavy 2.8x Mie horizon glow, 1.65x Chappuis magenta-violet zenith, 384x216 sky LUT, expanded VSM cache, and strong forward-scattered light. | GPU: medium (48-step sky + 384x216 sky LUT + 12x12 VSM pool); Mem: low-medium (+larger physical VSM shadow pool) |
| 16 | `Packs/VisualsAndCinema/LightingAndSky/TotalSolarEclipse_Corona` | 3 | `light_studio_config.json`, `physical_sky_atmosphere_config.json`, `post_process_config.json` | Surreal solar eclipse totality at EV100 1.2 featuring 3.6x ozone zenith darkening, 64-step 512x128 transmittance atmosphere raymarching, pearlescent corona bloom, and 360-degree horizon twilight. | GPU: medium-high (64-step sky raymarch + 512x128 transmittance + 64^3 MS LUT); Mem: low (+high-res sky LUTs & 128px IBL) |
| 17 | `Packs/VisualsAndCinema/LightingAndSky/VenetianBlinds_FilmNoir` | 3 | `area_ies_gobo_lights_config.json`, `light_studio_config.json`, `soft_cached_shadows_config.json`, `post_process_config.json` | Razor-edged slatted window-blind gobo bars (512px masks, 0.008 UV hard shadow penumbra, 256px VSM pages) slicing through cigarette-smoke haze with 0.94 negative-fill shadow carving. | GPU: medium (512px gobo + 64-step volumetric bars + 256px VSM pages); Mem: low-medium (+256px VSM page texels & 512px gobo texture) |
| 18 | `Packs/VisualsAndCinema/LightingAndSky/WarmInterior_SkyPortals` | 3 | `area_ies_gobo_lights_config.json`, `light_studio_config.json`, `radiance_cascades_config.json`, `soft_cached_shadows_config.json` | Luminous plaster-and-timber interior bathed in 3.2x high-gain window sky portals, 0.94 warm bounce cards, 128x64 LTC window emitters, and 6-cascade multi-bounce Radiance Cascades GI. | GPU: medium-high (6-cascade 192x192 RC GI + 32-tap soft window shadows); Mem: medium (+192x192 6-cascade probe atlas) |

### 3.3 ColorAndSpectral (14 Presets)

*HDR Display Mastering, Spectral Metamerism, Film Grades & Accessibility QA (14 Presets)*  
Layer 3 (`LookDev / Art Direction`) — configures ACEScg/AP0/Rec.2020/P3 working spaces, PQ/HLG/DCI-P3/XDR/sRGB display outputs, narrowband sodium/gas-mantle/UV spectral transport, archival grades, and colorblind QA.

| # | Preset Name | Layer | Overridden Modules | Summary | GPU / Memory Impact |
|---|---|---|---|---|---|
| 1 | `Packs/VisualsAndCinema/ColorAndSpectral/ACEScg_HighHeadroom_Work` | 3 | `color_management_config.json`, `hdr_display_and_grading_config.json`, `spectral_engine_config.json`, `post_process_config.json` | Scene-referred VFX and grading working profile in ACEScg AP1 with ACES 2.0 RGC, 64-bin ACEScg spectral uplift, 1600-nit Apple XDR 8x EDR monitoring, 256^3 max LUT capacity, and 512px scopes. | GPU: low-medium (64-bin 6-bounce spectral + 512px scopes + EDR); Mem: low (+32^3 spectral seed LUT & scopes) |
| 2 | `Packs/VisualsAndCinema/ColorAndSpectral/BleachBypass_Gritty` | 3 | `optical_filters_and_film_config.json`, `hdr_display_and_grading_config.json` | Photochemical skip-bleach silver-retention grade with crushed ink shadows, steely high-contrast speculars, 42% desaturated midtones, and pronounced 1.35x film grain. | GPU: low (CDL + log wheels + silver-retention film contrast); Mem: negligible |
| 3 | `Packs/VisualsAndCinema/ColorAndSpectral/ColorblindQA_DeuteranopiaSim` | 3 | `color_management_config.json`, `hdr_display_and_grading_config.json` | Accessibility verification look compressing red-green M-cone separation with 512px CIE chromaticity scopes and weighted Delta-E2000 tolerances to verify HUD, telegraph, and silhouette readability. | GPU: low (CDL simulation + 512px QA scopes); Mem: low (+512px scopes) |
| 4 | `Packs/VisualsAndCinema/ColorAndSpectral/ColorblindQA_ProtanopiaSim` | 3 | `color_management_config.json`, `hdr_display_and_grading_config.json` | Accessibility QA look simulating L-cone protanopia including red-channel luminance darkening plus 512px scopes so dark-red danger markers immediately expose insufficient brightness contrast. | GPU: low (CDL red-attenuation simulation + 512px QA scopes); Mem: low (+512px scopes) |
| 5 | `Packs/VisualsAndCinema/ColorAndSpectral/DciP3_Theatrical_2_6` | 3 | `color_management_config.json`, `hdr_display_and_grading_config.json`, `post_process_config.json` | Digital Cinema Package (DCP) projection workflow calibrated to DCI-P3 D63 whitepoint, pure 2.6 theater gamma, 48-nit dark-room reference white, and ACES 2.0 cinema transform. | GPU: low (ACES 2.0 DCI-P3 ODT + 512px scopes); Mem: negligible |
| 6 | `Packs/VisualsAndCinema/ColorAndSpectral/DisplayP3_MacBook_SDR` | 3 | `optical_filters_and_film_config.json`, `color_management_config.json`, `hdr_display_and_grading_config.json`, `post_process_config.json` | Wide-gamut Apple Display P3 D65 SDR profile calibrated for MacBook Pro and Studio Display development with AgX highlight preservation, 1.0x EDR headroom, and Display P3 film output. | GPU: very low (standard AgX SDR Display P3); Mem: negligible |
| 7 | `Packs/VisualsAndCinema/ColorAndSpectral/GasMantle_WarmMetamerism` | 3 | `color_management_config.json`, `hdr_display_and_grading_config.json`, `spectral_engine_config.json` | Historical 19th-century Welsbach thoria-ceria gas mantle spectrum with 64-bin quadrature and 5-bounce spectral interreflection, lending brass and jade an eerie luminous warmth while muting scarlets. | GPU: low-medium (64-bin 5-bounce spectral polish); Mem: low (+24^3 spectral seed LUT) |
| 8 | `Packs/VisualsAndCinema/ColorAndSpectral/HDR10_PQ_1000Nit_Master` | 3 | `color_management_config.json`, `hdr_display_and_grading_config.json`, `post_process_config.json` | Consumer OLED & MiniLED HDR10 PQ Rec.2020 delivery pipeline anchored to ITU-R BT.2408 203-nit reference diffuse white, 1000-nit mastering peak, ACES 2.0 ODT, and 512px scopes. | GPU: low (ACES 2.0 PQ ODT + 512px scopes); Mem: low (+512px scope render targets) |
| 9 | `Packs/VisualsAndCinema/ColorAndSpectral/HDR10_PQ_4000Nit_Reference` | 3 | `color_management_config.json`, `hdr_display_and_grading_config.json`, `spectral_engine_config.json`, `post_process_config.json` | Dolby Pulsar / Sony BVM-HX3110 4000-nit PQ Rec.2020 mastering suite using ACES 2065-1 AP0 archival space, 64-bin 6-bounce spectral precision, strict 0.0005 gamut tolerance, and full 16x EDR headroom. | GPU: low-medium (64-bin 6-bounce spectral + 512px reference scopes); Mem: low (+32^3 spectral LUT) |
| 10 | `Packs/VisualsAndCinema/ColorAndSpectral/HLG_BT2100_LiveBroadcast` | 3 | `color_management_config.json`, `hdr_display_and_grading_config.json`, `post_process_config.json` | Scene-referred ITU-R BT.2100 Hybrid Log-Gamma broadcast pipeline in Rec.2020 with 1000-nit HLG system peak and AgX tone mapping for backward-compatible live streaming and television. | GPU: low (AgX + HLG OETF + 384px broadcast scopes); Mem: negligible |
| 11 | `Packs/VisualsAndCinema/ColorAndSpectral/KhronosPbrNeutral_AssetQA` | 3 | `optical_filters_and_film_config.json`, `color_management_config.json`, `hdr_display_and_grading_config.json`, `spectral_engine_config.json` | Reference Khronos PBR Neutral tone mapper in sRGB IEC with RGC, 3D LUTs, film stock, grain, and halation bypassed for exact albedo hue and saturation fidelity during asset QA. | GPU: very low (minimal tonemapper, zero film/LUT overhead); Mem: negligible |
| 12 | `Packs/VisualsAndCinema/ColorAndSpectral/SodiumVapor_NightMetamerism` | 3 | `color_management_config.json`, `hdr_display_and_grading_config.json`, `spectral_engine_config.json` | True narrowband 589 nm low/high-pressure sodium streetlamp metamerism powered by 64-bin spectral quadrature, 6-bounce integration, and 16 GPU Gauss-Newton polish iterations. | GPU: low-medium (64-bin 6-bounce spectral + 16 polish iters); Mem: low (+24^3 spectral seed LUT) |
| 13 | `Packs/VisualsAndCinema/ColorAndSpectral/UvFluorescence_Nightclub` | 3 | `color_management_config.json`, `hdr_display_and_grading_config.json`, `spectral_engine_config.json`, `post_process_config.json` | High-quantum-yield (0.96) blacklight UV-to-visible Stokes fluorescence under mercury-arc excitation with wide ACES RGC neon headroom, deep violet club shadows, and 4x EDR glow. | GPU: low-medium (spectral fluorescence + bloom + ACES RGC); Mem: negligible |
| 14 | `Packs/VisualsAndCinema/ColorAndSpectral/WarmSepia_Archival` | 3 | `optical_filters_and_film_config.json`, `hdr_display_and_grading_config.json` | Archival silver-sulfide sepia tone with warm umber highlights, deep espresso shadows, Double-X monochrome base grain, and nostalgic 0.35 mechanical gate weave. | GPU: low (CDL sepia split + Double-X grain & weave); Mem: negligible |

### 3.4 RenderAndVisuals (13 Presets)

*Global Illumination, Neural Rendering, Wave-Optics, Shading & Reconstruction (13 Presets)*  
Layer 5 (`Subsystem Override`) — dials individual Metal rendering subsystems: zero-leak Radiance Cascades, 131K-light ReSTIR GI, dispersive spectral caustics, online NRC, 25x NTC, polarized glints, 120 Hz VRS, hybrid RT reflections, Burley SSS/Marschner hair, XeGTAO, reactive TSR, volumetric god rays, and 4K checkerboard DRS.

| # | Preset Name | Layer | Overridden Modules | Summary | GPU / Memory Impact |
|---|---|---|---|---|---|
| 1 | `Packs/VisualsAndCinema/RenderAndVisuals/Checkerboard4K_ConsoleParity` | 5 | `soft_cached_shadows_config.json`, `checkerboard_taa_config.json`, `gtao_and_temporal_visuals_config.json`, `hybrid_reflections_config.json` | Balanced 60 fps 4K reconstruction profile using PID-damped horizontal DRS (0.70-1.0x, 14.2ms GPU target, 16px alignment), reactive TSR, half-res GTAO & SSR, and static VSM page caching. | GPU: low-medium (strict 14.2ms 60 fps GPU budget with smooth DRS); Mem: low (half-res AO/reflection buffers + static VSM cache) |
| 2 | `Packs/VisualsAndCinema/RenderAndVisuals/CrispContact_XeGtaoAndMicroShadows` | 5 | `gtao_and_temporal_visuals_config.json` | Full-resolution multi-bounce XeGTAO (6 slices x 6 steps/side) with bent normals and 12-step screen-space contact micro-shadows (0.95 strength) grounding footwear, fingers, pleats, and fine stonework. | GPU: medium-high (full-res 36-tap GTAO + 12-step contact raymarch); Mem: low-medium (full-res bent-normal + AO targets) |
| 3 | `Packs/VisualsAndCinema/RenderAndVisuals/DenseLights_100K_RestirGi` | 5 | `restir_gi_config.json`, `clustered_pbr_config.json` | Unlocks 131,072 emissive/point lights via alias-table ReSTIR GI reservoir resampling at 1280x720 with 64 initial candidates, 6 spatial neighbors, unbiased MIS visibility, and expanded 24x16x32 PBR light clusters. | GPU: high (1280x720 ReSTIR GI + 64 candidates + unbiased visibility); Mem: medium (+131K light buffer & temporal reservoirs) |
| 4 | `Packs/VisualsAndCinema/RenderAndVisuals/MirrorWet_HybridReflections` | 5 | `hybrid_reflections_config.json` | Full-resolution hybrid SSR (64 steps) + Metal hardware raytracing reflections with 0.72 roughness cutoff, virtual-hit reprojection, 4-pass SVGF À-Trous denoising, and rain-rippled puddle optics. | GPU: high (full-res SSR + Metal RT + 4-pass SVGF À-Trous); Mem: medium (full-res reflection history & moments buffers) |
| 5 | `Packs/VisualsAndCinema/RenderAndVisuals/NeuralGI_OnlineNRC_Ultra` | 5 | `neural_radiance_cache_config.json` | High-resolution 1280x720 online Neural Radiance Cache training 16,384 path samples/frame across 4 mini-batches with 512-resolution multi-resolution hash grid and self-bootstrapping infinite-bounce convergence. | GPU: high (1280x720 MLP inference + 4 online training mini-batches/frame); Mem: low-medium (compact 6-level hash table + MLP weights) |
| 6 | `Packs/VisualsAndCinema/RenderAndVisuals/NeuralTextures_25x_LeanVRAM` | 5 | `render_graph_config.json`, `neural_texture_compression_config.json` | Compresses 12-channel 1024x1024 PBR material stacks ~25x via quantized neural latent grids (480 QAT steps, 31.5 dB PSNR floor, all-core training) plus aggressive render-graph heap aliasing and memoryless passes. | GPU: low-medium (tiny neural decoder MLP per texel fetch); Mem: huge savings (~25x material VRAM reduction + aliased transient heaps) |
| 7 | `Packs/VisualsAndCinema/RenderAndVisuals/PolarizedGlints_JewelryAndSnow` | 5 | `spectral_caustics_config.json`, `aaa_shading_models_config.json`, `glint_polarized_vrs_config.json` | Sub-pixel stochastic microfacet sparkle (2048 facets/UV, 0.014 micro-roughness, 16 LODs) with 4-bounce Stokes polarized raytracing, Belcour thin-film iridescence, and diamond-grade spectral dispersion. | GPU: high (1280x720 4-bounce polarized RT + 16-LOD microfacet glints); Mem: medium |
| 8 | `Packs/VisualsAndCinema/RenderAndVisuals/PortraitHero_BurleySssAndHair` | 5 | `soft_cached_shadows_config.json`, `aaa_shading_models_config.json` | Cinema close-up character shading profile maximizing 15-tap Separable Burley skin subsurface scattering, calibrated sebum specular lobe, Marschner strand glints, velvet sheen, and 1024px 4-harmonic FOM hair shadows. | GPU: medium-high (15-tap bilateral SSS + 1024px 4-harmonic FOM hair shadows); Mem: medium (+1024px FOM hair shadow atlas) |
| 9 | `Packs/VisualsAndCinema/RenderAndVisuals/ReactiveTSR_FastMotionSharp` | 5 | `post_process_config.json`, `checkerboard_taa_config.json`, `gtao_and_temporal_visuals_config.json` | High-responsiveness temporal super-resolution with 0.98 reactive suppression, tight 1.05 variance clamping, elevated motion/disocclusion rejection, 0.42 CAS sharpening, and zero motion-blur smear. | GPU: low (tight temporal rejection & CAS sharpen); Mem: negligible |
| 10 | `Packs/VisualsAndCinema/RenderAndVisuals/VRS_AggressiveFoveated_120Hz` | 5 | `checkerboard_taa_config.json`, `gpu_visibility_config.json`, `glint_polarized_vrs_config.json` | High-refresh 120 Hz Metal Variable Rate Shading guided by tight optical CoC (2/4.5px) and velocity (3.5/8px) thresholds, 7.6ms DRS frame target, and GPU indirect command buffer visibility. | GPU: major savings (up to 4x shading reduction in defocused & fast-moving tiles); Mem: negligible |
| 11 | `Packs/VisualsAndCinema/RenderAndVisuals/VolumetricGodRays_DenseShafts` | 5 | `area_ies_gobo_lights_config.json`, `post_process_config.json`, `gtao_and_temporal_visuals_config.json` | Ultra-dense 256x144x128 volumetric froxel grid with 0.86 forward Henyey-Greenstein scattering, cloud crepuscular shafts enabled, 64-step volumetric gobo beams, and dramatic sunlit atmosphere. | GPU: high (256x144x128 froxel march + 64-step volumetric gobos); Mem: medium-high (+4.7M 3D froxel volume) |
| 12 | `Packs/VisualsAndCinema/RenderAndVisuals/WaterAndGlass_SpectralCaustics` | 5 | `spectral_caustics_config.json`, `hybrid_reflections_config.json` | High-resolution 512x512 photon-splatted spectral caustics into 1024x1024 ACEScg receivers with Fresnel transmission, full prismatic chromatic dispersion, and coupled water-film reflections. | GPU: medium-high (512^2 dispersive photon splatting + 1024^2 caustic map); Mem: medium (+1024x1024 fixed-point caustic receiver) |
| 13 | `Packs/VisualsAndCinema/RenderAndVisuals/ZeroLeak_Interior_RadianceCascades` | 5 | `radiance_cascades_config.json`, `gtao_and_temporal_visuals_config.json` | Dense 256x256x4 3D Radiance Cascades probe grid across 6 cascades with fine 35cm Cascade-0 range, 8-dir angular sampling, strict bilinear-fix anti-leaking, 0.92 multi-bounce, and bent-normal GTAO. | GPU: high (256x256x4 6-cascade 8-dir probe marching); Mem: medium-high (+3D cascade probe atlas) |

---

## 4. Curated Multi-Preset Stacking Recipes

Every recipe below composes orthogonal presets from left (lowest precedence) to right (highest precedence). Swap any single layer without touching the others.

### 4.1 Victorian Gaslight Mystery (Nocturnal Street & Wet Cobblestones)

Combines pea-soup volumetric gaslight gobos, Welsbach spectral metamerism, Kodak 500T tungsten halation, and full-res rain-slicked hybrid RT reflections.

**CLI Environment Override (Zero C++ Changes):**
```bash
ORRA_CONFIG_OVERRIDES="OrraMetal/Engine/Presets/Packs/VisualsAndCinema/LightingAndSky/GaslightFog_Victorian:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/CameraAndFilm/KodakVision3_500T_Tungsten:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/ColorAndSpectral/GasMantle_WarmMetamerism:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/RenderAndVisuals/MirrorWet_HybridReflections:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/RenderAndVisuals/CrispContact_XeGtaoAndMicroShadows" ./YourApp
```

**C++ `PresetLibrary::applyStack`:**
```cpp
engine::core::PresetLibrary::applyStack({
    "Packs/VisualsAndCinema/LightingAndSky/GaslightFog_Victorian",
    "Packs/VisualsAndCinema/CameraAndFilm/KodakVision3_500T_Tungsten",
    "Packs/VisualsAndCinema/ColorAndSpectral/GasMantle_WarmMetamerism",
    "Packs/VisualsAndCinema/RenderAndVisuals/MirrorWet_HybridReflections",
    "Packs/VisualsAndCinema/RenderAndVisuals/CrispContact_XeGtaoAndMicroShadows"
});
```

### 4.2 Prestige IMAX 70mm Epic (4000-Nit HDR Mastering Showcase)

Pairs monumental 15-perf 70mm framing with fiery grazing sunset shadows, dense crepuscular shafts, and 4000-nit AP0 HDR10 reference mastering.

**CLI Environment Override (Zero C++ Changes):**
```bash
ORRA_CONFIG_OVERRIDES="OrraMetal/Engine/Presets/Packs/VisualsAndCinema/LightingAndSky/Sunset_LongShadows:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/CameraAndFilm/Imax70mm_15Perf_Epic:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/ColorAndSpectral/HDR10_PQ_4000Nit_Reference:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/RenderAndVisuals/VolumetricGodRays_DenseShafts" ./YourApp
```

**C++ `PresetLibrary::applyStack`:**
```cpp
engine::core::PresetLibrary::applyStack({
    "Packs/VisualsAndCinema/LightingAndSky/Sunset_LongShadows",
    "Packs/VisualsAndCinema/CameraAndFilm/Imax70mm_15Perf_Epic",
    "Packs/VisualsAndCinema/ColorAndSpectral/HDR10_PQ_4000Nit_Reference",
    "Packs/VisualsAndCinema/RenderAndVisuals/VolumetricGodRays_DenseShafts"
});
```

### 4.3 Close-Up Hero Portrait Look-Dev (Skin, Hair & Grounded Contact)

Soft overcast cloud softbox lighting with warm Cooke S4 50mm optics, ACEScg XDR working headroom, 15-tap Burley SSS, 1024px FOM hair shadows, and full-res XeGTAO.

**CLI Environment Override (Zero C++ Changes):**
```bash
ORRA_CONFIG_OVERRIDES="OrraMetal/Engine/Presets/Packs/VisualsAndCinema/LightingAndSky/OvercastSoftbox_Exterior:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/CameraAndFilm/CookeS4_50mm_WarmSkin:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/ColorAndSpectral/ACEScg_HighHeadroom_Work:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/RenderAndVisuals/PortraitHero_BurleySssAndHair:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/RenderAndVisuals/CrispContact_XeGtaoAndMicroShadows" ./YourApp
```

**C++ `PresetLibrary::applyStack`:**
```cpp
engine::core::PresetLibrary::applyStack({
    "Packs/VisualsAndCinema/LightingAndSky/OvercastSoftbox_Exterior",
    "Packs/VisualsAndCinema/CameraAndFilm/CookeS4_50mm_WarmSkin",
    "Packs/VisualsAndCinema/ColorAndSpectral/ACEScg_HighHeadroom_Work",
    "Packs/VisualsAndCinema/RenderAndVisuals/PortraitHero_BurleySssAndHair",
    "Packs/VisualsAndCinema/RenderAndVisuals/CrispContact_XeGtaoAndMicroShadows"
});
```

### 4.4 Detective Film Noir Cutscene (Monochrome Chiaroscuro Interior)

Razor slatted venetian-blind gobos, tactile Super35 3-perf handheld cadence, 850nm infrared monochrome contrast, and zero-leak 6-cascade interior GI.

**CLI Environment Override (Zero C++ Changes):**
```bash
ORRA_CONFIG_OVERRIDES="OrraMetal/Engine/Presets/Packs/VisualsAndCinema/LightingAndSky/VenetianBlinds_FilmNoir:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/CameraAndFilm/Super35_3Perf_Handheld:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/CameraAndFilm/IR850nm_MonochromeNoir:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/RenderAndVisuals/ZeroLeak_Interior_RadianceCascades" ./YourApp
```

**C++ `PresetLibrary::applyStack`:**
```cpp
engine::core::PresetLibrary::applyStack({
    "Packs/VisualsAndCinema/LightingAndSky/VenetianBlinds_FilmNoir",
    "Packs/VisualsAndCinema/CameraAndFilm/Super35_3Perf_Handheld",
    "Packs/VisualsAndCinema/CameraAndFilm/IR850nm_MonochromeNoir",
    "Packs/VisualsAndCinema/RenderAndVisuals/ZeroLeak_Interior_RadianceCascades"
});
```

### 4.5 Sci-Fi Night City 120 Hz Action (100K Lights + Anamorphic + VRS)

Unlocks 131,072 emissive lights in ReSTIR GI with UV nightclub fluorescence, 2.0x blue anamorphic streaks, ghost-free reactive TSR, and aggressive 120 Hz foveated VRS.

**CLI Environment Override (Zero C++ Changes):**
```bash
ORRA_CONFIG_OVERRIDES="OrraMetal/Engine/Presets/Packs/VisualsAndCinema/LightingAndSky/CivilTwilight_OzoneBlueHour:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/CameraAndFilm/AnamorphicStreak_BlueSciFi:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/ColorAndSpectral/UvFluorescence_Nightclub:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/RenderAndVisuals/DenseLights_100K_RestirGi:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/RenderAndVisuals/ReactiveTSR_FastMotionSharp:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/RenderAndVisuals/VRS_AggressiveFoveated_120Hz" ./YourApp
```

**C++ `PresetLibrary::applyStack`:**
```cpp
engine::core::PresetLibrary::applyStack({
    "Packs/VisualsAndCinema/LightingAndSky/CivilTwilight_OzoneBlueHour",
    "Packs/VisualsAndCinema/CameraAndFilm/AnamorphicStreak_BlueSciFi",
    "Packs/VisualsAndCinema/ColorAndSpectral/UvFluorescence_Nightclub",
    "Packs/VisualsAndCinema/RenderAndVisuals/DenseLights_100K_RestirGi",
    "Packs/VisualsAndCinema/RenderAndVisuals/ReactiveTSR_FastMotionSharp",
    "Packs/VisualsAndCinema/RenderAndVisuals/VRS_AggressiveFoveated_120Hz"
});
```

### 4.6 Console-Parity 4K 60 fps Open-World Adventure

Clean ARRI ALEXA 65 LogC4 framing in crisp morning sunlight targeting Apple Display P3 SDR with 25x neural texture VRAM compression and PID-damped 4K checkerboard DRS.

**CLI Environment Override (Zero C++ Changes):**
```bash
ORRA_CONFIG_OVERRIDES="OrraMetal/Engine/Presets/Packs/VisualsAndCinema/LightingAndSky/Dawn_GoldenLowSun:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/CameraAndFilm/ArriAlexa65_65mm_LogC4:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/ColorAndSpectral/DisplayP3_MacBook_SDR:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/RenderAndVisuals/NeuralTextures_25x_LeanVRAM:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/RenderAndVisuals/ReactiveTSR_FastMotionSharp:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/RenderAndVisuals/Checkerboard4K_ConsoleParity" ./YourApp
```

**C++ `PresetLibrary::applyStack`:**
```cpp
engine::core::PresetLibrary::applyStack({
    "Packs/VisualsAndCinema/LightingAndSky/Dawn_GoldenLowSun",
    "Packs/VisualsAndCinema/CameraAndFilm/ArriAlexa65_65mm_LogC4",
    "Packs/VisualsAndCinema/ColorAndSpectral/DisplayP3_MacBook_SDR",
    "Packs/VisualsAndCinema/RenderAndVisuals/NeuralTextures_25x_LeanVRAM",
    "Packs/VisualsAndCinema/RenderAndVisuals/ReactiveTSR_FastMotionSharp",
    "Packs/VisualsAndCinema/RenderAndVisuals/Checkerboard4K_ConsoleParity"
});
```

### 4.7 Studio Asset QA & Accessibility Sign-Off

Stack `KhronosPbrNeutral_AssetQA` for exact albedo truth, then append `ColorblindQA_DeuteranopiaSim` or `ColorblindQA_ProtanopiaSim` at the tail to verify combat telegraph and HUD luminance contrast.

**CLI Environment Override (Zero C++ Changes):**
```bash
ORRA_CONFIG_OVERRIDES="OrraMetal/Engine/Presets/Packs/VisualsAndCinema/LightingAndSky/OvercastSoftbox_Exterior:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/ColorAndSpectral/KhronosPbrNeutral_AssetQA:OrraMetal/Engine/Presets/Packs/VisualsAndCinema/ColorAndSpectral/ColorblindQA_ProtanopiaSim" ./YourApp
```

**C++ `PresetLibrary::applyStack`:**
```cpp
engine::core::PresetLibrary::applyStack({
    "Packs/VisualsAndCinema/LightingAndSky/OvercastSoftbox_Exterior",
    "Packs/VisualsAndCinema/ColorAndSpectral/KhronosPbrNeutral_AssetQA",
    "Packs/VisualsAndCinema/ColorAndSpectral/ColorblindQA_ProtanopiaSim"
});
```

---

## 5. Base Schema Coverage & Strict Validation Contract

Every overlay in this pack maps **1-to-1** to one of the **24** live mirrored base schemas under `OrraMetal/Engine/Config/{Camera,Color,Render}/**`:

| Domain | Covered Base Config Schema |
|---|---|
| `Camera` | `OrraMetal/Engine/Config/Camera/camera_director_config.json` |
| `Camera` | `OrraMetal/Engine/Config/Camera/optical_filters_and_film_config.json` |
| `Camera` | `OrraMetal/Engine/Config/Camera/physical_lens_config.json` |
| `Color` | `OrraMetal/Engine/Config/Color/color_management_config.json` |
| `Color` | `OrraMetal/Engine/Config/Color/hdr_display_and_grading_config.json` |
| `Color` | `OrraMetal/Engine/Config/Color/spectral_engine_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Graph/render_graph_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Lighting/area_ies_gobo_lights_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Lighting/light_studio_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Lighting/physical_sky_atmosphere_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Lighting/radiance_cascades_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Lighting/restir_gi_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Lighting/soft_cached_shadows_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Lighting/spectral_caustics_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Neural/neural_radiance_cache_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Neural/neural_texture_compression_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/PBR/clustered_pbr_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/PostProcess/post_process_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/TAA/checkerboard_taa_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Visibility/gpu_visibility_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Visuals/aaa_shading_models_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Visuals/gtao_and_temporal_visuals_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/Visuals/hybrid_reflections_config.json` |
| `Render` | `OrraMetal/Engine/Config/Render/WaveOptics/glint_polarized_vrs_config.json` |

### Strict Automated Guarantees

- **Zero Missing Base Files:** 100% of overlay paths resolve to a live mirrored `Engine/Config/**` file with matching integer `schema_version: 1`.
- **Zero Unknown Keys & Zero Duplicate Keys:** Every nested key exists verbatim in its base schema and parses under strict RFC 8259 duplicate-key rejection.
- **Exact JSON Value Types:** Every leaf strictly matches its base schema's exact type (`bool`, `int`, `float`, `string`, `array`, or `object`) and vector array arity.
- **C++ `fromConfig()` Enum, Range & Cross-Field Invariants:** Every merged module obeys all C++ enum identifiers, `requireFloat`/`requireUint`/`requireVec3` numeric ranges, and structural invariants (e.g., Radiance Cascades `probe_grid % 2^(num_cascades-1) == 0`, NTC `texture_width/height % 16 == 0`, VSM physical pages `< 65535`, VRS `4x >= 2x`, and exact compile-time constants `hash_levels == 6`, `hash_entries_per_level == 512`, `channel_count == 12`, `vrs_tile_size_px == 16`).
- **Engine/Game Boundary Hygiene:** Verified clean via `Tools/orra mirror --include-tests`.
