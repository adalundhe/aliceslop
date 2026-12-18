# OrraMetal Wide-Gamut Spectral Color Science & HDR Mastering Reference Manual

> **Scope:** Complete studio-encyclopedic engineering reference for OrraMetal's three wide-gamut color management, physical spectral transport, and cinema HDR mastering subsystems plus the H.264 Rec.709 video output bridge:
> - **Wide-Gamut Color Management, Perceptual Spaces, CIE ΔE2000 & ACES 1.3 RGC:** `Engine/Color/ColorManagement.{h,hpp,metal}` + `Engine/Config/Color/color_management_config.json`
> - **Engine-Wide Jakob-Hanika Spectral Uplifting, 10 Physical Illuminant SPDs, Metamerism & UV Fluorescence:** `Engine/Color/SpectralEngine.{h,hpp,metal}` + `Engine/Config/Color/spectral_engine_config.json`
> - **Apple XDR / HDR10 / HLG / DCI-P3 / BT.1886 Mastering, Cinema ODTs, ASC-CDL, ACEScct, `.cube` 3D LUTs & Live 4K GPU Scopes:** `Engine/Color/HdrDisplayAndGrading.{h,hpp,metal}` + `Engine/Config/Color/hdr_display_and_grading_config.json`
> - **Rec.709 4:2:0 H.264 Display-Code Video Bridge:** `Engine/Core/MovieColor.hpp`
> - Verified against live Apple M5 Max 40-Core Metal GPU + 18-Core ARM64 NEON proofs (`-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror`) in `OrraMetal/tests/SpectralColorMasteringTest.mm`.
>
> **Measured Apple M5 Max Performance, Roofline & Memory:** Fused 4K (`3840 × 2160` `RGBA16F`, `8,294,400` pixels) Grading + `33³` Tetrahedral Composite LUT + ACES 2.0 + XDR ODT + ALL 3 Live Video Scopes (Luma Waveform, RGB Parade, CIE 1931 `xy` Vectorscope) executes in **`0.276 ms`** = **`480.8 GB/s` effective DRAM bandwidth (`88%` of Apple M5 Max peak UMA!)**. Complete resident color stack occupies **`1.85 MiB`** (`1,938,192 B` — **`22.3×` less memory** than UE 5.9 OCIO + PostProcess `41.18 MiB`), with all 9 tabulated 81-bin + 32-bin physical illuminant SPDs fitting in **`2.06 KiB`** (`2,112 B`).
> **Companion Manuals:** [LightStudio, Area/IES/Gobo Lights & Physical Sky](../Render/LightStudioAndPhysicalSky.md) · [Frontier Lighting & GI](../Render/FrontierLightingAndGi.md) · [Cinema Camera & Optics](../Camera/CinemaCameraOpticsAndFilm.md) · [Core RenderGraph, Visibility, TAA & Post](../Render/RenderGraphVisibilityAndTaa.md)

---

## Table of Contents

1. [Wide-Gamut Spectral Color Architecture, Decision Tree & 4K Pipeline](#1-wide-gamut-spectral-color-architecture-decision-tree--4k-pipeline)
2. [Wide-Gamut Color Management, Perceptual Spaces, CIE ΔE2000 & ACES 1.3 RGC (`ColorManagement`)](#2-wide-gamut-color-management-perceptual-spaces-cie-e2000--aces-13-rgc-colormanagement)
3. [Jakob-Hanika Spectral Uplifting, Real SPDs, Metamerism & Stokes Fluorescence (`SpectralEngine`)](#3-jakob-hanika-spectral-uplifting-real-spds-metamerism--stokes-fluorescence-spectralengine)
4. [HDR Display Mastering, Cinema ODTs, ASC-CDL/ACEScct, `.cube` 3D LUTs & Live 4K Scopes (`HdrDisplayAndGrading`)](#4-hdr-display-mastering-cinema-odts-asc-cdlacescct-cube-3d-luts--live-4k-scopes-hdrdisplayandgrading)
5. [Rec.709 Video-Range H.264 Output Bridge (`engine::core::MovieColor`)](#5-rec709-video-range-h264-output-bridge-enginecoremoviecolor)
6. [Apple M5 Max Roofline (`480.8 GB/s`), Exact VRAM Breakdown (`1.85 MiB`) & UE 5.9 Scorecard](#6-apple-m5-max-roofline-4808-gbs-exact-vram-breakdown-185-mib--ue-59-scorecard)
7. [Complete Mirrored Strict Configuration Reference (All 3 Color JSONs)](#7-complete-mirrored-strict-configuration-reference-all-3-color-jsons)
8. [Complete C++ & Metal API, Shader Kernel & Binding Reference Matrix](#8-complete-c--metal-api-shader-kernel--binding-reference-matrix)
9. [Live Header-vs-Config & Shader Parity Audit (`SpectralColorMasteringTest.mm` Proofs)](#9-live-header-vs-config--shader-parity-audit-spectralcolormasteringtestmm-proofs)
10. [Look-Dev Mastering Recipes, End-to-End Pipeline Code & Troubleshooting Playbook](#10-look-dev-mastering-recipes-end-to-end-pipeline-code--troubleshooting-playbook)
11. [Deep Mathematical Proofs, Bit-Exact Constants & Apple Silicon Micro-Architecture](#11-deep-mathematical-proofs-bit-exact-constants--apple-silicon-micro-architecture)
12. [Complete Mathematical Specifications: CIEDE2000 16-Case Metrology, Oklab/JzAzBz, ACEScct & HDR Transfer Curves](#12-complete-mathematical-specifications-ciede2000-16-case-metrology-oklabjzazbz-acescct--hdr-transfer-curves)
13. [Spectral Physics Deep Dive: SPD Emission Anatomy, Gram-Schmidt Metamerism, Gauss-Newton Solver & ARM64 NEON](#13-spectral-physics-deep-dive-spd-emission-anatomy-gram-schmidt-metamerism-gauss-newton-solver--arm64-neon)
14. [Apple Silicon 4K Scope Memory Architecture, Adobe `.cube` Specification & Production Mastering Matrix](#14-apple-silicon-4k-scope-memory-architecture-adobe-cube-specification--production-mastering-matrix)
15. [Class Architecture, Complete Enum/Struct Dictionaries & Zero-Copy Buffer Ownership](#15-class-architecture-complete-enumstruct-dictionaries--zero-copy-buffer-ownership)
16. [Production Metal & C++ Reference Snippets: Spectral Relighting, Look Authoring & Live Scope Readback](#16-production-metal--c-reference-snippets-spectral-relighting-look-authoring--live-scope-readback)
17. [Color Science Scaling Presets, Calibration Charts & Multi-Team Pipeline Checklists](#17-color-science-scaling-presets-calibration-charts--multi-team-pipeline-checklists)
18. [Complete C++ Configuration & Auxiliary Struct Field Dictionaries](#18-complete-c-configuration--auxiliary-struct-field-dictionaries)
19. [Cinema Tone-Mapper Comparative Matrix, 6-Tetrahedra Partition Table & ACEScct Shaper Bounds](#19-cinema-tone-mapper-comparative-matrix-6-tetrahedra-partition-table--acescct-shaper-bounds)
20. [Drop-In Metal Fragment & Compute Shaders for Custom Look-Dev & Spectral Materials](#20-drop-in-metal-fragment--compute-shaders-for-custom-look-dev--spectral-materials)
21. [Exact Published CIE Primaries, Bradford/CAT16 Matrices, Wyman CMF Lobes & `IlluminantSpdTables` Byte Map](#21-exact-published-cie-primaries-bradfordcat16-matrices-wyman-cmf-lobes--illuminantspdtables-byte-map)

---

## 1. Wide-Gamut Spectral Color Architecture, Decision Tree & 4K Pipeline

### 1.1 Why Engine-Wide Spectral + ACEScg + Live Composite-LUT Mastering Beats Legacy RGB / OCIO

Conventional game engines work in narrow Rec.709/sRGB RGB triples, approximate multi-bounce color bleeding by multiplying RGB channels (`RGB^4`, which washes out gold, skin, and dyes toward muddy desaturated hues), cannot reproduce true physical metamerism under sodium streetlamps or Welsbach gas mantles, and bolt on heavyweight OpenColorIO (OCIO) `65³ RGBA32F` CPU/GPU lookup caches consuming **`41.18+ MiB`** while still lacking real-time 4K broadcast scopes or live Apple XDR EDR headroom tracking.

OrraMetal solves the entire color pipeline from **photon wavelength (`380..780 nm`)** to **display code (`1,600-nit Apple XDR EDR`, `10,000-nit HDR10 PQ`, `BT.2100 HLG`, `DCI-P3`, `BT.1886`, `sRGB`, and `Rec.709 H.264`)** inside **`1.85 MiB`** total resident memory:

| Subsystem | Files & Mirrored Config | Core Physical / Mathematical Capability | Exact Resident Footprint | Verified Accuracy / Speed |
| --- | --- | --- | ---: | --- |
| **`ColorManagement`** | `ColorManagement.{h,hpp,metal}` · `color_management_config.json` | 10 bidirectional cinema/display spaces, Bradford & CAT16 whitepoint adaptation, Oklab/Oklch, JzAzBz (`10,000` nits), exact Sharma (2005) CIE ΔE2000, invertible ACES 1.3 RGC | **`1,152 B`** (`1.13 KiB` `ColorManagementTable`) | Round-trip `< 1e-5`; Sharma ΔE2000 **`4.12e-05`**; RGC in-gamut drift **`0.00`** (`< 1e-6`), inverse `< 1e-5` |
| **`SpectralEngine`** | `SpectralEngine.{h,hpp,metal}` · `spectral_engine_config.json` | `12 B` Jakob-Hanika sigmoid `SpectrumCoeffs`, `2.06 KiB` 9 real SPDs + Planck blackbody, 18-core ARM64 NEON + 40-core Metal uplift, true physical metamerism, `R(λ)^k` multi-bounce, `390 nm` UV Stokes-shift fluorescence | **`51,264 B`** (`2.06 KiB` SPDs + `48.0 KiB` `16³` seed LUT) | `ΔE2000 = 44.4` (Sodium Vapor) & `17.3` (Gas Mantle) from D65 match `< 1.0`; bitwise `1T == 18T` NEON uplift |
| **`HdrDisplayAndGrading`** | `HdrDisplayAndGrading.{h,hpp,metal}` · `hdr_display_and_grading_config.json` | Horner cancellation-free PQ ST-2084, HLG BT.2100 OETF/OOTF, Apple XDR `1,600`-nit EDR, ACES 2.0 / AgX / Khronos PBR Neutral, ASC-CDL / ACEScct log grade, `.cube` 6-tetrahedra 3D LUT, live `33³` composite bake + fused 4K scopes | **`1,885,776 B`** (`280.8 KiB` `.cube` + `280.8 KiB` `33³` master + `1.25 MiB` scopes) | PQ/HLG `< 1e-5`; 6-tet LUT `< 1e-4`; Fused 4K Grade+LUT+ODT+3-Scopes **`0.276 ms`** (**`480.8 GB/s`**) |
| **`MovieColor`** | `Engine/Core/MovieColor.hpp` | Hardware-accelerated Accelerate `vImage` BGRA $\to$ Rec.709 video-range (`16..235` / `16..240`) 4:2:0 NV12 `CVPixelBufferRef` with exact ITU-R BT.709 CV attachments | Transient `W × H × 4 B` staging | Zero chroma-range drift on H.264 capture plates |

### 1.2 Decision Tree: Choosing Color Space, Spectral vs. RGB & HDR ODT Target (`flowchart TD`)

```mermaid
flowchart TD
    Start["Color Pipeline Configuration Decision"] --> Q1{"Select Scene-Referred Working Space"}
    Q1 -->|"Cinema / Hero Lighting / Default"| AcesCg["ACEScg AP1 (D60) + ACES 1.3 RGC Pre-Grade"]
    Q1 -->|"Archival Exchange / EXR Master"| Ap0["ACES2065-1 AP0 (D60, Encompasses Full Spectral Locus)"]
    Q1 -->|"Camera Plate Ingest"| CamIn["ARRI Wide Gamut 4 OR REDWideGamutRGB -> Convert via CAT16/Bradford"]
    Q1 -->|"Legacy Texture / UI Albedo"| SrgbIn["Rec.709 / sRGB (D65) -> Convert via ColorManagementTable"]

    AcesCg --> Q2{"Does Surface Need Metamerism, Multi-Bounce Saturation, OR UV Fluorescence?"}
    Ap0 --> Q2
    CamIn --> Q2
    SrgbIn --> Q2

    Q2 -->|"Yes (Gas Mantle, Sodium Lamp, Textiles, Gold, UV Lace)"| Spec["SpectralEngine: Uplift RGB -> 12B SpectrumCoeffs + 32B FluorescentMaterial"]
    Q2 -->|"No (Standard Direct PBR / UI)"| RgbPath["Stay in Linear ACEScg (AP1) + Optional Oklch / JzAzBz Perceptual Blend"]

    Spec --> Q3{"Select Tone-Mapper Look"}
    RgbPath --> Q3

    Q3 -->|"Hero Cinema HDR/SDR Consistency"| TmAces["kToneMapperAces2_0 (CAM16/JMh Hue-Linear, 100..10000 nits)"]
    Q3 -->|"Soft Filmic Path-to-White (Blender 4+)"| TmAgx["kToneMapperAgX (Inset -> Log2 -> 6th-Order Sigmoid -> Outset)"]
    Q3 -->|"Exact PBR Albedo / Lookdev Metrology"| TmKh["kToneMapperKhronosPbrNeutral (Exact 0.18 -> 0.14 Mid-Grey, 1:1 Slope)"]
    Q3 -->|"Raw Reference / Calibration Chart"| TmNone["kToneMapperNone (Linear Pass-Through)"]

    TmAces --> Q4{"Select Physical Display / Delivery ODT Target"}
    TmAgx --> Q4
    TmKh --> Q4
    TmNone --> Q4

    Q4 -->|"MacBook Pro Liquid Retina XDR (Live EDR)"| OdtXdr["kDisplayAppleXdrEdr (Linear Extended Display P3, up to 1600 nits)"]
    Q4 -->|"HDR10 TV / Monitor / Mastering"| OdtPq["kDisplayHdr10PqRec2020 (Rec.2020 + Horner ST-2084 PQ, 1k/4k/10k nits)"]
    Q4 -->|"Broadcast HDR Live Feed"| OdtHlg["kDisplayHlgRec2020 (Rec.2020 + BT.2100 InvOOTF + HLG OETF)"]
    Q4 -->|"Digital Cinema Projector (D63)"| OdtDci["kDisplayDciP3Theater (DCI-P3 D63 + 2.6 Gamma)"]
    Q4 -->|"Rec.709 Reference Monitor / H.264 Capture"| Odt709["kDisplayRec709Bt1886 (2.4 Gamma) -> Optional engine::core::MovieColor"]
    Q4 -->|"Desktop Web / sRGB Display"| OdtSrgb["kDisplaySrgbIec (IEC 61966-2-1 OETF)"]

    OdtXdr --> Q5{"Need Live Waveform / RGB Parade / CIE xy Scopes OR Ultra-Fast 4K?"}
    OdtPq --> Q5
    OdtHlg --> Q5
    OdtDci --> Q5
    Odt709 --> Q5
    OdtSrgb --> Q5

    Q5 -->|"Yes (4K Production + Scopes @ 0.276 ms)"| Fused["encodeFusedGradeOdtAndScopes (33^3 Composite LUT Bake + Fused 16x4 Scopes)"]
    Q5 -->|"4K Grading Only (No Scopes)"| Comb["encodeGradeAndOdtCombined (33^3 Composite LUT -> ~0.27 ms)"]
    Q5 -->|"Negative OOG Inputs / Exact False-Color"| Anal["encodeGradeAndOdt (Per-Pixel Analytical Reference Kernel)"]
```

### 1.3 Fused 4K Grade + `33³` Composite LUT + ODT + 3-Scope GPU Pipeline (`flowchart LR` & `sequenceDiagram`)

```mermaid
flowchart LR
    subgraph Pre["Pass 0 (Same Encoder, ~12 us) — Live Composite LUT Bake + Scope Clear"]
        Bake["combineMasteringLut3DKernel (33x33x33 RGBA16F = 280.8 KiB)\nExposure + RGC + ACEScct Log + ASC-CDL + .cube TetLUT + ToneMap + ODT"]
        Clear["colorScopesClearKernel (Zeroes 1.25 MiB Waveform + Parade + CIE + Stats)"]
    end

    subgraph FusedPass["Pass 1 (Single 4K Pass @ 0.276 ms = 480.8 GB/s, 88% M5 Max UMA!)"]
        Read["16x4 Morton-Coalesced Read (srcHdrTex 3840x2160 RGBA16F = 66.36 MB)"]
        Tet["sampleCompositeMasteringLut33 (ACEScct Shaper + 6-Tetrahedra 4-Corner Read in L2)"]
        Write["16x4 Morton-Coalesced Write (dstDisplayTex 3840x2160 RGBA16F = 66.36 MB)"]
        Sram["Column-Owned 4 KiB Threadgroup SRAM Histograms + Vertical Run-Length Merging"]
        Simd["simd_sum Pixel Stats -> 1 Global Atomic per Column Bin & Strip"]
        Read --> Tet --> Write
        Tet --> Sram --> Simd
    end

    subgraph Outputs["Shared UMA Live Scopes (1.25 MiB Total, Zero CPU Copy!)"]
        Wave["lumaWaveformBuf_ (256x256 u32 = 256 KiB)"]
        Parade["rgbParadeBuf_ (3x256x256 u32 = 768 KiB)"]
        Cie["cieScopeBuf_ (256x256 u32 = 256 KiB)"]
        Stats["scopeStatsBuf_ (64B ScopeSummaryStats: 8,294,400 Exact px)"]
    end

    Bake -->|"MTLBarrierScopeTextures"| Tet
    Clear -->|"MTLBarrierScopeBuffers"| Sram
    Simd --> Wave
    Simd --> Parade
    Simd --> Cie
    Simd --> Stats
```

```mermaid
sequenceDiagram
    participant CPU as Mastering Host (CPU)
    participant Enc as Single MTLComputeCommandEncoder
    participant CLut as lutTex3D_ (.cube RGBA16Unorm)
    participant MLut as masterLutTex3D_ (33^3 RGBA16F L2)
    participant Scopes as Scope Buffers (1.25 MiB Shared)
    participant Dst as dstDisplayTex (4K RGBA16F)

    CPU->>CPU: buildHdrGradingUniforms() (Precompute 4 ColorMat3 + RGC Scales)
    opt rebakeMasterLut == true (Grade / ODT / EDR Headroom Changed)
        CPU->>Enc: Dispatch combineMasteringLut3DKernel (33x33x33, TG 8x8x4)
        CLut-->>Enc: 6-Tetrahedra Creative .cube Lookup in ACEScct
        Enc->>MLut: Write Full Baked Grade+ToneMap+ODT (~12 us)
    end
    CPU->>Enc: Dispatch colorScopesClearKernel (TG 256)
    Enc->>Scopes: Zero Waveform, Parade, CIE, Stats (minLuma = 0xFFFFFFFF)
    Enc->>Enc: memoryBarrierWithScope(Buffers + Textures)
    CPU->>Enc: Dispatch gradeOdtAndScopesKernel (256 cols x 34 strips, TG 16x4)
    MLut-->>Enc: L2-Resident 4-Corner Tetrahedral Sample per 4K Pixel
    Enc->>Dst: Morton-Coalesced 16x4 Tile Write (Display-Native Codes)
    Enc->>Scopes: RLE-Merged Column SRAM Flush + simd_sum Stats (Exact 8,294,400 px)
    CPU->>Scopes: Zero-Copy Readback (lumaWaveform / rgbParade / cieVectorscope / scopeSummary)
```

### 1.4 ACES / XDR HDR ODT & `.cube` Composite LUT Bake State Machine (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> IdentityDefault : initialize() (2^3 Identity lutTex3D_, Empty 33^3 masterLutTex3D_)

    IdentityDefault --> CreativeLutLoaded : uploadCubeLut3D(AdobeCubeLut3D) -> RGBA16Unorm 3D Morton Tex
    IdentityDefault --> AnalyticalDirect : encodeGradeAndOdt() (No 33^3 Bake, Negative OOG / False-Color Safe)
    CreativeLutLoaded --> AnalyticalDirect : encodeGradeAndOdt()

    IdentityDefault --> MasterLutBaked : encodeBakeMasterLutInEncoder() (Exposure+RGC+Log+CDL+ToneMap+ODT -> 33^3)
    CreativeLutLoaded --> MasterLutBaked : encodeBakeMasterLutInEncoder() (Includes .cube 6-Tet Lookup -> 33^3)

    state MasterLutBaked {
        [*] --> SteadyFrameApply : rebakeMasterLut = false (0 us Bake Cost!)
        SteadyFrameApply --> LiveRebake : Exposure / CDL / Log / ToneMap / Display / liveEdrHeadroom Changed
        LiveRebake --> SteadyFrameApply : combineMasteringLut3DKernel (~12 us) + Texture Barrier
    }

    MasterLutBaked --> DisplayXdrEdr : target = kDisplayAppleXdrEdr (Clamped [0..min(edrHeadroom, peak/sdr)])
    MasterLutBaked --> DisplayHdr10Pq : target = kDisplayHdr10PqRec2020 (Horner ST-2084 PQ [0..1])
    MasterLutBaked --> DisplayHlg : target = kDisplayHlgRec2020 (InvOOTF + ARIB STD-B67 HLG [0..1])
    MasterLutBaked --> DisplaySdrCinema : target = DCI-P3 (2.6) / BT.1886 (2.4) / sRGB IEC
    DisplaySdrCinema --> MovieColorEncode : Optional BGRA -> engine::core::MovieColor Rec.709 4:2:0 H.264
```

---

## 2. Wide-Gamut Color Management, Perceptual Spaces, CIE ΔE2000 & ACES 1.3 RGC (`ColorManagement`)

- **Files:** `Engine/Color/ColorManagement.h` (861 lines), `Engine/Color/ColorManagement.hpp` (524 lines), `Engine/Color/ColorManagement.metal` (74 lines)
- **Config:** `Engine/Config/Color/color_management_config.json`
- **Namespace:** `engine::color`

### 2.1 All 10 Bidirectional Cinema & Display Color Spaces (`ColorSpaceId`)

Every RGB-to-XYZ matrix is derived directly from exact published CIE 1931 $(x, y)$ primaries and whitepoints via `buildRgbToXyzFromPrimaries()` (`ColorManagement.h:394-412`), with `colorInvertMat3()` providing exact analytical inversion (`< 1e-5` max drift across a 6-hop multi-space ring under both Bradford and CAT16!). `ColorManagementTable` (`alignas(128)`, **`1,152 B` < `2 KiB`**) precomputes all 10 `rgbToXyz` and `xyzToRgb` matrices once for $O(1)$ lookups and 18-core parallel CPU batches (`convertBatchCpu` switches to `allCoreTeam().parallelForRangesDynamic(n, 1024)` for `n >= 4096`).

| `ColorSpaceId` | ID | Config String | Red $(x, y)$ | Green $(x, y)$ | Blue $(x, y)$ | Whitepoint $(x, y)$ | Standard Reference |
| --- | ---: | --- | --- | --- | --- | --- | --- |
| `kColorSpaceCieXyz` | `0` | `"cie_xyz"` | Identity | Identity | Identity | D65 (`0.31270, 0.32900`) | CIE 1931 2° XYZ |
| `kColorSpaceAces2065_1_Ap0` | `1` | `"aces2065_1_ap0"` | `(0.73470, 0.26530)` | `(0.00000, 1.00000)` | `(0.00010, -0.07700)` | ACES D60 (`0.32168, 0.33767`) | SMPTE ST 2065-1 |
| `kColorSpaceAcesCg_Ap1` | `2` | `"acescg_ap1"` | `(0.71300, 0.29300)` | `(0.16500, 0.83000)` | `(0.12800, 0.04400)` | ACES D60 (`0.32168, 0.33767`) | AMPAS S-2014-004 |
| `kColorSpaceRec2020` | `3` | `"rec2020"` | `(0.70800, 0.29200)` | `(0.17000, 0.79700)` | `(0.13100, 0.04600)` | D65 (`0.31270, 0.32900`) | ITU-R BT.2020 |
| `kColorSpaceDisplayP3_D65` | `4` | `"display_p3_d65"` | `(0.68000, 0.32000)` | `(0.26500, 0.69000)` | `(0.15000, 0.06000)` | D65 (`0.31270, 0.32900`) | Apple Display P3 |
| `kColorSpaceDciP3_D63` | `5` | `"dci_p3_d63"` | `(0.68000, 0.32000)` | `(0.26500, 0.69000)` | `(0.15000, 0.06000)` | DCI D63 (`0.31400, 0.35100`) | SMPTE RP 431-2 |
| `kColorSpaceRec709_sRgb` | `6` | `"rec709_srgb"` | `(0.64000, 0.33000)` | `(0.30000, 0.60000)` | `(0.15000, 0.06000)` | D65 (`0.31270, 0.32900`) | ITU-R BT.709 / IEC 61966-2-1 |
| `kColorSpaceArriWideGamut4` | `7` | `"arri_wide_gamut4"` | `(0.73470, 0.26530)` | `(0.14240, 0.85760)` | `(0.09910, -0.03080)` | D65 (`0.31270, 0.32900`) | ARRI LogC4 AWG4 |
| `kColorSpaceRedWideGamutRgb` | `8` | `"red_wide_gamut_rgb"` | `(0.780308, 0.304253)` | `(0.121595, 1.493994)` | `(0.095612, -0.084589)` | D65 (`0.31270, 0.32900`) | RED IPP2 RWG |
| `kColorSpaceProPhotoRgb` | `9` | `"prophoto_rgb"` | `(0.73470, 0.26530)` | `(0.15960, 0.84040)` | `(0.03660, 0.00010)` | D50 (`0.34567, 0.35850`) | ISO 22028-2 ROMM |

### 2.2 Bradford (Lam 1985) & CAT16 (Li et al. 2017) Chromatic Adaptation

When converting between spaces with distinct whitepoints (e.g., ACES D60 $\leftrightarrow$ Display P3 D65 $\leftrightarrow$ DCI D63 $\leftrightarrow$ ProPhoto D50, or arbitrary custom whitepoint `(x, y)`), `buildChromaticAdaptationMatrixXy(srcWhiteXy, dstWhiteXy, method)` computes the exact von Kries cone-domain transform $M_{\text{CAT}} = M_{\text{cone}}^{-1}\,\operatorname{diag}(L_d/L_s, M_d/M_s, S_d/S_s)\,M_{\text{cone}}$:
- **`kAdaptationBradford` (`1`):** Classic sharpened Bradford cone matrix (`bradfordConeMatrix()`), ICC & ACES 1.x standard.
- **`kAdaptationCat16` (`2`, default):** Modern CAM16/ACES 2.0 `cat16ConeMatrix()`, minimizing blue-violet cross-talk under wide whitepoint shifts.
- **`kAdaptationNone` (`0`):** Identity (skip adaptation, used for raw radiometric comparison).
- **6 Standard Whitepoints (`StandardWhitepointId`):** `D65 (0.31270, 0.32900)`, `D60 (0.32168, 0.33767)`, `D50 (0.34567, 0.35850)`, `D63 (0.31400, 0.35100)`, `EqualEnergyE (1/3, 1/3)`, `IlluminantA (0.44757, 0.40745)`.

### 2.3 Perceptually Uniform Spaces: Oklab/Oklch, HDR-Safe JzAzBz (`10,000` Nits) & CIE ΔE2000

1. **Björn Ottosson Oklab / Oklch (`ColorManagement.h:501-566`):**
   - `linearSrgbToOklab`, `oklabToLinearSrgb`, `xyzD65ToOklab`, `oklabToXyzD65`, `oklabToOklch`, `oklchToOklab`, plus `lerpOklchLinearSrgb(rgbA, rgbB, t)` which interpolates shortest-arc hue angle (`dh ∈ [-π, π]`), chroma $C$, and lightness $L$ to prevent muddy grey midpoints when blending vivid complementary hues (e.g., red $\to$ blue midpoint maintains chroma `C > 0.14`, verified in Suite 1D; round-trip error `< 1e-5` on GPU). Uses `colorSignedCbrt()` so out-of-gamut negative RGB channels remain continuous and invertible!
2. **Safdar et al. (2017) JzAzBz / JzCzhz (`ColorManagement.h:572-653`):**
   - Operates directly on **absolute CIE XYZ D65 in nits (`cd/m²`) up to `10,000` nits**, applying exact Safdar constants ($b = 1.15, g = 0.66, d = -0.56, d_0 = 1.62954995\times 10^{-11}$) and PQ-like cone nonlinearity ($p = 1.7 \times 2523 / 32 = 134.034375$). Verified across `{0.5, 18, 100, 1000, 4000, 10000}` nits on Metal GPU with relative round-trip error `< 2e-4`!
3. **CIE 1976 L\*a\*b\* & Exact Sharma, Wu & Dalal (2005) CIE ΔE2000 (`ColorManagement.h:658-775` & `ColorManagement.hpp:162-236`):**
   - Includes both shared CPU/Metal FP32 `cieDeltaE2000(lab1, lab2, kL, kC, kH)` AND CPU FP64 ground-truth metrology `cieDeltaE2000Double()`. Implements every published Sharma edge case (`G` $C^7/(C^7+25^7)$ chroma correction, zero-chroma $C_1' C_2' = 0$ hue-average branch, `T` 4-cosine hue rotation, $R_T$ blue-region interaction term). Verified across 16 published Sharma (2005) Table 1 reference pairs (`#1..#34`) achieving **`4.12e-05` max CPU error** (`< 1e-4`) and `< 1e-3` Metal GPU error!

### 2.4 Invertible AMPAS ACES 1.3 Reference Gamut Compression (`S-2021-004`)

Operating in **ACEScg (AP1)** linear space, `acesRgcForward()` / `acesRgcInverse()` (`ColorManagement.h:781-854`) and the CPU-precomputed-scale fast GPU variant `acesRgcForwardPrecomp()` (`HdrDisplayAndGrading.h:751-781`) smoothly compress negative/out-of-gamut spectral colors back into `[0, 1]` along achromatic distance lines $d_c = (a - c) / |a|$ where $a = \max(R, G, B)$:
- **Exact Published AMPAS Thresholds & Limits:**
  - `threshold = (0.815, 0.803, 0.880)` (cyan, magenta, yellow) — **exact `0.00` drift** on all in-gamut colors with $d_c \le \text{thr}_c$ (verified `< 1e-6` on skin tone `(0.45, 0.32, 0.28)`!).
  - `limit = (1.147, 1.264, 1.312)`, `power = 1.2`.
  - Smooth rational power curve: $d' = t + s\frac{\tilde{d}}{(1 + \tilde{d}^p)^{1/p}}$ with exact analytic inverse $d = t + s\frac{\tilde{d}'}{(1 - \tilde{d}'^p)^{1/p}}$ (round-trip inverse error `< 1e-5` on Metal GPU!).
  - Precomputing `rgcScaleInvPwr = (scl_x, scl_y, scl_z, 1/p)` on CPU inside `buildHdrGradingUniforms()` eliminates all per-pixel scale `pow()` calls and short-circuits in-gamut pixels in 3 float compares!

### 2.5 Exact Byte-Offset ASCII Memory Maps (`ColorManagement.h`)

```text
AcesRgcParams — 32 Bytes                      ColorBatchUniforms — 80 Bytes
Offset  Size   Field                          Offset  Size   Field
------  -----  -----------------------------  ------  -----  --------------------------------------------------
0x00    16 B   thresholdPower (c,m,y, pwr)    0x00    16 B   meta (count, srcSpace/mode, dstSpace, catMethod)
0x10    16 B   limitPad (limC,limM,limY,en)   0x10    16 B   extra (mode, kL, kC, kH)
Total = 32 B   (static_assert == 32)          0x20    16 B   whitePoint (xy, jzPeakNits, 0)
                                              0x30    32 B   rgc (AcesRgcParams)
                                              Total = 80 B   (static_assert == 80)

ColorManagementTable — 1,152 Bytes (alignas(128), strictly <= 2,048 B)
  rgbToXyz[10]    : 10 x 48 B = 480 B (10 x ColorMat3, each 3 x simd_float3 padded to 16 B)
  xyzToRgb[10]    : 10 x 48 B = 480 B
  whitepoints[10] : 10 x  8 B =  80 B
  config          : ColorManagementConfig (~64 B) + tail padding to 128 B boundary -> 1,152 B total
```

---

## 3. Jakob-Hanika Spectral Uplifting, Real SPDs, Metamerism & Stokes Fluorescence (`SpectralEngine`)

- **Files:** `Engine/Color/SpectralEngine.h` (544 lines), `Engine/Color/SpectralEngine.hpp` (845 lines), `Engine/Color/SpectralEngine.metal` (59 lines)
- **Config:** `Engine/Config/Color/spectral_engine_config.json`
- **Namespace:** `engine::color`

### 3.1 Compact `12 B` Jakob-Hanika (2019) Sigmoid Polynomial Uplifting & 18-Core NEON Acceleration

Any smooth, physically bounded diffuse reflectance curve $R(\lambda) \in (0, 1)$ across the visible spectrum $[380, 780]\text{ nm}$ is encoded in just **3 floats (`12 B` `SpectrumCoeffs`)** via Jakob & Hanika's (Eurographics 2019) algebraic sigmoid polynomial in normalized wavelength $u = (\lambda - 580) / 200 \in [-1, 1]$:
$$R(\lambda) = S\bigl(c_0 u^2 + c_1 u + c_2\bigr), \qquad S(x) = \frac{1}{2} + \frac{x}{2\sqrt{1 + x^2}}, \qquad S'(x) = \frac{1}{2(1 + x^2)^{3/2}}$$
Because $S(x) \in (0, 1)$ strictly for all finite $(c_0, c_1, c_2)$, **energy conservation ($0 \le R(\lambda) \le 1$) is mathematically impossible to violate**. (`spectrumCoeffsToWavelengthBasis()` converts normalized $u$-basis coefficients to raw $\lambda$-basis if external renderers expect $\text{nm}^2$ polynomials.)

#### Hybrid `16³` Seed LUT (`48 KiB`) + Damped Levenberg-Marquardt / Gauss-Newton Polish

- **Compact `16³` Seed LUT (`4,096 × 12 B = 49,152 B = 48.0 KiB`):** Built at initialization across all 18 Apple Silicon CPU cores (`allCoreTeam().parallelForRangesDynamic`, chunk size `64`) for any target color space (`Rec.709`, `Display P3`, `Rec.2020`, `ACEScg`).
- **MacAdam-Boundary Safety Guard (`polishSpectrumCoeffs32`):** Before iterating, compares the residual of the trilinear `16³` seed LUT lookup (`lookupSeedLutTrilinear`) against an analytic neutral grey seed `(0, 0, spectralInvSigmoid(avg))`, automatically choosing the lower-residual seed so steep MacAdam boundary colors never diverge!
- **Damped Gauss-Newton with Armijo Backtracking:** Solves the exact $3 \times 3$ normal equations $(J^T J + \lambda I)\,\Delta c = -J^T r$ over `kSpectralBins32 = 32` quadrature weights (`d65Weights32`), clamping step magnitude `<= 35.0`, running up to `5` halving line-search trials per iteration, and adapting damping $\lambda \leftarrow \max(0.35\lambda, 10^{-7})$ on accept or $\min(8\lambda, 10^2)$ on reject. Converges to `< 1e-3` on CPU and `< 2e-3` on GPU across all four color spaces!
- **18-Core ARM64 NEON Fast Path (`integrateD65ToUpliftRgbNeon` & `upliftBatchCpu`):** Processes 4 wavelengths per cycle using `vfmaq_f32` + `vsqrtq_f32` + `vdivq_f32` + `vaddvq_f32` over `alignas(16)` SoA arrays (`u32_`, `wR32_`, `wG32_`, `wB32_`). Batch uplifting of `16,384` colors via `upliftBatchCpu()` scales across all 18 cores with **exact bitwise `1T == 18T` determinism**!

### 3.2 `2.06 KiB` Physical Illuminant SPD Library (9 Real Tabulated SPDs + Analytic Planck)

`IlluminantSpdTables` (`2,112 B = 2.06 KiB`, strictly `< 4 KiB`!) stores **both** 81-bin (`5 nm` steps, `[380..780] nm`) AND 32-bin midpoint quadrature tables (`uint16_t` normalized `[0..65535]` × `float peakScale`) for all 9 real physical light sources, plus analytic `spectralPlanckBlackbodyRelative(lambdaNm, kelvin)` (`c2 = 1.4387768775e7 nm·K`, normalized at `560 nm`):

| `IlluminantId` | ID | Config String | Physical Emission Spectrum Model (`buildIlluminantSpdTables`) |
| --- | ---: | --- | --- |
| `kIlluminantCieD65` | `0` | `"cie_d65"` | `6504 K` daylight + UV atmospheric roll-off + O₂ `760/688 nm` absorption, solved via exact $3 \times 3$ Cramer calibration to hit CIE `(0.3127, 0.3290)` (`< 5e-4`) |
| `kIlluminantCieD50` | `1` | `"cie_d50"` | `5003 K` daylight calibrated identically to exact CIE/ICC `(0.34567, 0.35850)` (`< 5e-4`) |
| `kIlluminantCieA` | `2` | `"cie_a"` | `2856 K` tungsten filament Planckian radiator |
| `kIlluminantCieF11` | `3` | `"cie_f11"` | Narrow tri-band TL84 fluorescent (`436`, `544.5`, `611.5 nm` phosphor spikes) |
| `kIlluminantSodiumVaporLpsHps` | `4` | `"sodium_vapor_lps_hps"` | Intense monochromatic Sodium D-line doublet (`589.3 nm`, `σ = 3.8 nm`) + weak HPS wings (`568.8`, `615.4 nm`) |
| `kIlluminantGasMantleWelsbach` | `5` | `"gas_mantle_welsbach"` | Victorian Welsbach `99% ThO₂ + 1% CeO₂` selective rare-earth emitter (`~2350 K` Planck × strong `525/560 nm` green-yellow emission band) |
| `kIlluminantMercuryArc` | `6` | `"mercury_arc"` | Classic Hg vapor discharge lines (`404.7`, `435.8`, `546.1`, `578.0 nm`) |
| `kIlluminantWhiteLedPhosphor` | `7` | `"white_led_phosphor"` | `450 nm` InGaN blue pump spike + broad `565/608 nm` YAG:Ce yellow-amber phosphor dome |
| `kIlluminantCandleFlame` | `8` | `"candle_flame"` | `1900 K` incandescent carbon soot blackbody + `516.5 nm` C₂ Swan band |
| `kIlluminantPlanckBlackbody` | `9` | `"planck_blackbody"` | Exact analytic Planck radiation law $B(\lambda, T)$ for any $T \in [800, 30000]\text{ K}$ |

Every tabulated illuminant is pre-normalized so a flat white reflector ($R(\lambda) \equiv 1$) produces exact photometric luminance $Y = 1.0$.

### 3.3 True Physical Metamerism, 4-Bounce Spectral Chroma & `390 nm` UV Stokes-Shift Fluorescence

1. **True Physical Metamerism (`constructMetamericPair` — Verified `ΔE = 44.4` Sodium & `17.3` Gas Mantle):**
   RGB renderers can NEVER exhibit metamerism: two swatches with identical RGB under daylight remain identical under every colored light. `SpectralEngineCpu::constructMetamericPair()` builds an 81-bin Gram-Schmidt orthogonal complement to the 3D D65-weighted CIE CMF subspace $\operatorname{span}(I_{\text{D65}}\bar{x}, I_{\text{D65}}\bar{y}, I_{\text{D65}}\bar{z})$, injecting a dye perturbation with a deep absorption dip at `589.3 nm` (Sodium D-line) and reflectance peak at `536 nm` (Gas Mantle). The resulting physical textile pair (`0.02 <= R(λ) <= 0.98`) matches imperceptibly under D65 (`ΔE2000 < 0.05`) yet splits dramatically under **Sodium Vapor (`ΔE2000 = 44.4`)** and **Welsbach Gas Mantle (`ΔE2000 = 17.3`)**!
2. **Multi-Bounce Spectral Saturation (`R(λ)^k` vs. Naive `RGB^k`):**
   In `evalSpectralMaterialXyz32()`, `k` diffuse bounces integrate $R(\lambda)^k I(\lambda) \text{CMF}(\lambda)\,d\lambda$ directly in wavelength space. On rich gold ochre `(0.86, 0.72, 0.16)` after 4 bounces, true spectral transport preserves `> +10` higher CIELAB chroma $C^*$ than naive `RGB^4` (`ΔE2000 > 5.0`) while strictly conserving energy ($0 < Y_4 < Y_1$).
3. **Energy-Conserving Bispectral Stokes-Shift Fluorescence (`FluorescentMaterial`, `32 B`):**
   Models optical brighteners, bleached Victorian lace, glowing alchemical runes, and bioluminescent inks with Gaussian excitation band $(\mu_{\text{ex}}, \sigma_{\text{ex}})$, Gaussian emission band $(\mu_{\text{em}}, \sigma_{\text{em}})$, and quantum yield $\eta \in [0, 1]$ (`default 0.72`). Strictly enforces **Stokes' law** ($\lambda_{\text{em}} > \lambda_{\text{ex}} + 5\text{ nm}$) and exact photon-energy conservation factor $\lambda_{\text{ex}} / \lambda_{\text{em}} < 1.0$:
   $$L_{\text{fluor}}(\lambda) = \left[\eta\int I(\lambda') G_{\text{ex}}(\lambda')\,d\lambda'\right]\cdot \frac{\mu_{\text{ex}}}{\lambda}\cdot \hat{G}_{\text{em}}(\lambda), \qquad \lambda > \mu_{\text{ex}} + 5\text{ nm}$$
   Under pure `390 nm` UV excitation (where a dark non-fluorescent control emits `< 1e-4`), fluorescent lace emits bright visible `460–520 nm` cyan-blue radiance (`Y > 0.10`), while `650 nm` red light triggers exact zero anti-Stokes emission (`< 1e-4`), bit-matched between CPU and Metal GPU (`< 1e-5`)!

### 3.4 Exact Byte-Offset ASCII Memory Maps (`SpectralEngine.h`)

```text
SpectrumCoeffs — 12 Bytes                     FluorescentMaterial — 32 Bytes
Offset  Size   Field                          Offset  Size   Field
------  -----  -----------------------------  ------  -----  -----------------------------------------------
0x00     4 B   c0 (u^2 quadratic coeff)       0x00    12 B   baseReflectance (SpectrumCoeffs: c0, c1, c2)
0x04     4 B   c1 (u linear coeff)            0x0C     4 B   quantumYield (eta in [0, 1])
0x08     4 B   c2 (constant coeff)            0x10     4 B   exCenterNm (e.g. 395 nm UV excitation peak)
Total = 12 B   (static_assert == 12)          0x14     4 B   exSigmaNm (e.g. 14 nm excitation width)
                                              0x18     4 B   emCenterNm (e.g. 485 nm visible emission peak)
                                              0x1C     4 B   emSigmaNm (e.g. 22 nm emission width)
                                              Total = 32 B   (static_assert == 32)

IlluminantSpdTables — 2,112 Bytes (2.06 KiB, Strictly < 4 KiB!)
Offset  Size     Field                         Type / Packing
------  -------  ----------------------------  -------------------------------------------------------------
0x000   1,458 B  spd81[9][81]                  uint16_t normalized [0..65535] (380..780 nm @ 5 nm)
0x5B2     576 B  spd32[9][32]                  uint16_t normalized [0..65535] (32-bin midpoint quadrature)
0x7F2       6 B  padAlign[3]                   uint16_t padding to 4-byte boundary (offset 0x7F8 = 2,040 B)
0x7F8      36 B  peakScale81[9]                float peak multiplier recovering Y=1 normalized SPD
0x81C      36 B  peakScale32[9]                float peak multiplier recovering Y=1 normalized 32-bin SPD
Total = 2,112 B  (static_assert == 2112 && < 4096)

SpectralRelightQuery — 64 Bytes
Offset  Size   Field                          Layout
------  -----  -----------------------------  --------------------------------------------------------------
0x00    32 B   mat (FluorescentMaterial)      12 B SpectrumCoeffs + 20 B Stokes fluorescence params
0x20    16 B   flags (uint4)                  x=illuminantId, y=bounceCount, z=dstSpace, w=enableFluorescence
0x30    16 B   extra (float4)                 x=blackbodyKelvin, y=useMonoUv(0/1), z=monoLambdaNm, w=monoPower
Total = 64 B   (static_assert == 64)
```

---

## 4. HDR Display Mastering, Cinema ODTs, ASC-CDL/ACEScct, `.cube` 3D LUTs & Live 4K Scopes (`HdrDisplayAndGrading`)

- **Files:** `Engine/Color/HdrDisplayAndGrading.h` (897 lines), `Engine/Color/HdrDisplayAndGrading.hpp` (894 lines), `Engine/Color/HdrDisplayAndGrading.metal` (634 lines)
- **Config:** `Engine/Config/Color/hdr_display_and_grading_config.json`
- **Namespace:** `engine::color`

### 4.1 Six Display-Native Output Device Transforms (ODTs) & Cancellation-Free Horner PQ ST-2084

Every `DisplayTargetId` maps automatically to its native CIE primaries (`displayTargetNativeSpace()`), whitepoint adaptation (`CAT16` or `Bradford`), and exact electro-optical transfer function:

| `DisplayTargetId` | ID | Config String | Native Color Space | Peak Luminance / Transfer Function |
| --- | ---: | --- | --- | --- |
| `kDisplayAppleXdrEdr` | `0` | `"apple_xdr_edr"` | `Display P3 (D65)` | Linear Extended Display P3 EDR: clamped `[0 .. min(liveEdrHeadroom, xdrPeakNits / sdrRefNits)]` (up to `16.0` = `1,600 nits` on Liquid Retina XDR; adapts smoothly as macOS `maximumExtendedDynamicRangeColorComponentValue` changes live!) |
| `kDisplayHdr10PqRec2020` | `1` | `"hdr10_pq_rec2020"` | `Rec.2020 (D65)` | Scales `displayLin * sdrRefNits` into `[0 .. hdr10MasteringPeakNits]` (`1,000 / 4,000 / 10,000` nits) $\to$ exact Horner **SMPTE ST-2084 PQ OETF** |
| `kDisplayHlgRec2020` | `2` | `"hlg_rec2020"` | `Rec.2020 (D65)` | Scales to `[0 .. hlgSystemPeakNits]` $\to$ exact **BT.2100 Inverse OOTF** (`γ = 1.2 + 0.42·log10(L_w / 1000)`) $\to$ **ARIB STD-B67 HLG OETF** |
| `kDisplayDciP3Theater` | `3` | `"dci_p3_theater"` | `DCI-P3 (D63)` | Pure power `pow(c, 1 / 2.6)` (`dci_p3_gamma`) with D65 $\to$ D63 adaptation |
| `kDisplayRec709Bt1886` | `4` | `"rec709_bt1886"` | `Rec.709 (D65)` | Exact **ITU-R BT.1886** with black-level lift (`γ = 2.4`, `L_b = bt1886BlackLevelNits / sdrRefNits`, default `0.0005`) |
| `kDisplaySrgbIec` | `5` | `"srgb_iec"` | `Rec.709 (D65)` | Exact piecewise **IEC 61966-2-1 sRGB** (`12.92·c` for `c <= 0.0031308`, else `1.055·c^(1/2.4) - 0.055`) |

#### Cancellation-Free Horner SMPTE ST-2084 PQ (`HdrDisplayAndGrading.h:121-176`)

Naive FP32 ST-2084 PQ suffers catastrophic cancellation near `1.0` because $m_2 = 78.84375$ amplifies rounding errors in $\frac{c_1 + c_2 L^{m_1}}{1 + c_3 L^{m_1}}$ and $N^{1/m_2} - c_1$. OrraMetal exploits the exact rational identity:
$$c_2 - c_3 = 1 - c_1 = \frac{21}{128} = 0.1640625$$
rewriting the PQ OETF ratio as $1 - t$ where $t = \frac{(21/128)(1 - L^{m_1})}{1 + c_3 L^{m_1}} \in [0, 0.1640625]$ and evaluating $\exp(m_2 \ln(1 - t))$ via an 8-term Horner series `pqLog1pNeg(t)` accurate to full 24-bit FP32 epsilon! Conversely, `pqEotfToNits` computes $1 - N^{1/m_2} = 1 - \exp(\ln(N)/m_2)$ via a 6-term Horner series `pqNegExpm1(e)` for $|e| \le 0.25$. Result: **`< 1e-5` relative FP32 round-trip error across `[0.5 .. 10,000]` nits** on both CPU and Metal GPU!

### 4.2 Three Selectable Cinema & Look-Dev Tone-Mappers (`ToneMapperId`)

| `ToneMapperId` | ID | Operating Space | Mathematical Formulation & Key Properties |
| --- | ---: | --- | --- |
| **`kToneMapperAces2_0`** (`"aces_2_0"`) | `0` | Precomputed CAT16/CAM16 `JMh` appearance space (`toneMapAces2_0CamXyzD65`) | Zero per-pixel matrix inversion (hard-coded exact CAT16 & inverse CAT16 + D65 cone white!). Forward cone compression $v^{0.42}/(v^{0.42}+0.35)$ $\to$ opponent $(A, a, b)$ $\to$ Michaelis-Menten tone scale $Y_{\text{map}} = \frac{R_{\text{peak}} Y^{1.15}}{Y^{1.15} + k_{\text{half}}}$ locked at 14-nit mid-grey across `100..10,000` nits $\to$ smooth highlight chroma compression strictly along constant hue angle $h = \operatorname{atan2}(b, a)$! |
| **`kToneMapperAgX`** (`"agx"`) | `1` | Display-native linear (`toneMapAgX`) | Troy Sobotka / Blender 4.0+ AgX: scales by `1 / peakScale` $\to$ `inset` 3×3 matrix rotating primaries inward (zero Abney hue skew!) $\to$ `log2` shaper `[-12.47393 .. +4.026069]` EV $\to$ 6th-order contrast polynomial `agxDefaultContrastApprox` $\to$ `outset` 3×3 matrix $\to$ `pow(c, 2.2) * peakScale`. |
| **`kToneMapperKhronosPbrNeutral`** (`"khronos_pbr_neutral"`) | `2` | Display-native linear (`toneMapKhronosPbrNeutral`) | Exact 2024 Khronos PBR Neutral specification: Fresnel-offset shadow toe (`x < 0.08`), **exact 1:1 linear slope in `[0.08, 0.76 * peakScale]`** (`0.18 -> 0.14` exact achromatic mid-grey verified to `< 1e-6`!), hyperbolic highlight roll-off above `0.76 * peakScale` with gentle desaturation toward pure white. Ideal for asset look-dev & PBR albedo inspection. |
| **`kToneMapperNone`** (`"none"`) | `3` | Display-native linear | Direct linear pass-through for metrology charts & calibration targets. |

### 4.3 Cinema Grading Stack: ACEScct Log Lift/Gamma/Gain, ASC-CDL v1.2 & False-Color Diagnostics

Inside `evalFullMasteringPipeline()` (`HdrDisplayAndGrading.h:788-890`), each pixel traverses an exact 8-stage Hollywood DI order:
1. **Exposure & Working-Space Matrix:** `acesCg = workingToAcesCg * (sceneRgb * 2^exposureEv)`.
2. **Pre-Grade ACES 1.3 RGC (`kHdrFlagEnableRgc`):** `acesRgcForwardPrecomp()` using CPU-cached scale factors (`0` `pow()` calls on in-gamut pixels).
3. **ACEScct Log Lift / Gamma / Gain (`kHdrFlagEnableLogGrade`):** Automatically skipped when neutral (`lift=(0,0,0), gamma=(1,1,1), gain=(1,1,1)`). Transforms linear AP1 to exact **AMPAS S-2016-001 ACEScct** (`cutLin = 0.0078125`, `slope = 10.54023774`, `intercept = 0.07290553`, log branch `(log2(x) + 9.72) / 17.52`), applies Lift/Gain pivoted around **18% middle grey (`ACEScct(0.18) = 0.4135884`)**, applies Gamma `pivot * (logC / pivot)^(1/gamma)`, and transforms back via `acesCctToLinear3`.
4. **ASC-CDL v1.2 (`kHdrFlagEnableCdl`):** Automatically skipped when neutral (`slope=(1,1,1), offset=(0,0,0), power=(1,1,1), sat=1`). Evaluates `max(rgb * slope + offset, 0)^power` (skipping `pow` when `|power - 1| < 1e-6`), then saturation around exact **AP1 luminance weights** `(0.2722287, 0.6740818, 0.0536895)`.
5. **Creative `.cube` 3D Tetrahedral LUT in ACEScct (`kHdrFlagEnableLut`):** Converts to ACEScct log, samples `lutTex3D_` via exact 6-tetrahedra barycentric interpolation, and converts back to linear AP1.
6. **Tone-Mapper (`ACES 2.0` / `AgX` / `Khronos PBR Neutral` / `None`)** $\to$ display-native linear `displayLin` (`1.0 = sdrRefNits`).
7. **Optional False-Color Exposure / OOG Overlay (`kHdrFlagFalseColor`):** Immediately flags out-of-gamut pixels (`minC < -oogTol || maxC > peakLimit + oogTol`) in unmistakable cinema **magenta `(1.0, 0.0, 0.85)`**, and maps normalized IRE across 7 cinematographic exposure bands:
   - `< 2%` Purple (crushed black) · `2–12%` Blue (deep shadow) · `12–38%` Cyan-slate (low midtone) · **`38–48%` Neutral grey (18% middle grey)** · `48–62%` Green (skin / high midtone) · `62–88%` Yellow (bright highlight) · `>= 88%` Red (clipping alarm).
8. **Display-Native ODT (`XDR EDR` / `HDR10 PQ` / `HLG` / `DCI-P3` / `BT.1886` / `sRGB`)**.

### 4.4 Arbitrary Adobe `.cube` Parser, `6 B` Quantization & 6-Tetrahedra Barycentric Interpolation

- **Strict Adobe `.cube` 3D Parser (`parseAdobeCubeLut3D` / `loadAdobeCubeLut3DFile`, `HdrDisplayAndGrading.hpp:212-356`):**
  - Supports `17³`, `33³`, `65³`, and any arbitrary dimension `2 .. maxCubeLutDim` (default `256`, configurable up to `512`).
  - Strips `#` comments, parses `TITLE`, `LUT_3D_SIZE`, `DOMAIN_MIN`, `DOMAIN_MAX`, enforces R-fastest / G-middle / B-slowest entry ordering, validates exact `dim³` finite RGB triplets, and fails loudly on `LUT_1D_SIZE`, truncated files, inverted domains, or malformed lines.
  - Dynamically tracks `[outMin, outMax]` and packs CPU storage into **`6 B` `PackedLutEntry16`** (`33³ × 6 B = 215,622 B = 210.6 KiB`, `< 7.6e-6` max quantization error!). On GPU, `uploadCubeLut3D()` uploads into a hardware Morton-swizzled `MTLTextureType3D` `MTLPixelFormatRGBA16Unorm` texture (`33³ × 8 B = 287,496 B = 280.8 KiB` — `16×` smaller than UE 5.9 `65³ RGBA32F` `4.39 MiB`!).
- **Exact 6-Tetrahedra Barycentric Interpolation (`sampleLut3DTetrahedral` / `sampleLut3DTetrahedralTex` / `sampleCompositeMasteringLut33`):**
  Partitions each unit cube cell into 6 simplices sharing the neutral black-to-white diagonal (`c000 -> c111`), reading **only 4 corners instead of 8** (cutting 3D texture bandwidth in half!) while guaranteeing exact linearity along the neutral grey spine:

| Simplex | Fractional Condition | Intermediate Vertices `(cA, cB)` | Weights `(wA, wB, wC)` in `c000 + wA(cA-c000) + wB(cB-cA) + wC(c111-cB)` |
| ---: | --- | --- | --- |
| **T1** | `fx >= fy >= fz` | `(c100, c110)` | `(fx, fy, fz)` |
| **T2** | `fx >= fz > fy` | `(c100, c101)` | `(fx, fz, fy)` |
| **T3** | `fz > fx >= fy` | `(c001, c101)` | `(fz, fx, fy)` |
| **T4** | `fy > fx >= fz` | `(c010, c110)` | `(fy, fx, fz)` |
| **T5** | `fy >= fz > fx` | `(c010, c011)` | `(fy, fz, fx)` |
| **T6** | `fz > fy > fx` | `(c001, c011)` | `(fz, fy, fx)` |

Verified in `SpectralColorMasteringTest.mm` Suite 4E across 1,024 random interior coordinates against an exact affine 3×3 transform: GPU error `< 1e-4`, CPU-vs-GPU parity `< 1e-5`!

### 4.5 Live `33³` Composite Mastering LUT Baker & Zero-Contention 4K GPU Video Scopes

#### Live `33³` Composite Mastering LUT (`combineMasteringLut3DKernel`, `~12 µs`)
Instead of paying ~250 ALU cycles (RGC + ACEScct + CDL + `.cube` + ACES 2.0 CAM + ODT) on every one of `8,294,400` 4K pixels, `combineMasteringLut3DKernel` evaluates `evalFullMasteringPipeline()` once across `33 × 33 × 33 = 35,937` knots in `~12 µs` into a GPU-private `33³ RGBA16Float` texture (`280.8 KiB` — **100% resident in Apple M5 Max L2 cache!**). Input scene linear RGB `[0.0 .. 222.86]` maps through the ACEScct log shaper (`sceneLinearToMasteringLutUv`), allocating ultra-dense knots across shadows and skin midtones while covering 10+ stops of specular HDR highlights.

#### Zero-Contention 4K Live Video Scopes (`colorScopesKernel` & Fused `gradeOdtAndScopesKernel`)
Computing Luma Waveform, RGB Parade, AND CIE 1931 `xy` Vectorscope across `8,294,400` 4K pixels without destroying memory bandwidth requires eliminating global atomic contention completely:
1. **Column-Owned Threadgroup SRAM (`4 × 256 × 4 B = 4 KiB`):** Dispatches `scopeWidth (256)` threadgroups horizontally × `ceil(imgH / 64)` vertical strips (`34` strips @ 4K = `8,704` TGs — saturating all 40 M5 Max cores!). Each threadgroup owns ONE scope column `col = tgid.x` and accumulates `localLuma[256]`, `localR[256]`, `localG[256]`, `localB[256]` entirely in on-chip threadgroup SRAM when `scopeH <= 256` (gracefully falling back to direct global atomics when callers override `scope_height > 256`!).
2. **16×4 Morton-Coalesced Tile Bursts (`gradeOdtAndScopesKernel`):** Uses `threadsPerThreadgroup = (16, 4, 1)` so all 64 threads read/write contiguous `16×4` 2D blocks of `srcHdrTex` and `dstDisplayTex` — avoiding Apple Silicon lossless framebuffer-compression partial-block stalls!
3. **Per-Thread Run-Length Merging (RLE):** Tracks `(runL, cntL)`, `(runR, cntR)`, `(runG, cntG)`, `(runB, cntB)`, and `(runCie, cntCie)` in registers, flushing an atomic add ONLY when a pixel changes bin — cutting SRAM and CIE global atomics by `5–15×` on smooth gradients and sky!
4. **SIMD-Group Stat Reduction:** Aggregates `localTotal`, `localClip`, `localOog`, `localCrush` with `simd_sum()`, emitting only 2 threadgroup atomics per strip and 1 final global atomic per strip into `ScopeSummaryStats` (`totalPixels == 8,294,400` exact 100% accounting verified on every pass!).
5. **CIE 1931 `xy` Vectorscope Mapping:** Decodes display codes back to linear display RGB, transforms via CPU-precomputed `u.displayToXyzD65`, computes `(x, y) = (X, Y) / (X + Y + Z)`, and plots `cx = x * 1.25` (spanning `x ∈ [0, 0.8]`) and `cy = y / 0.90` (spanning `y ∈ [0, 0.9]`) into `cieScopeBuf_` (`256×256` `uint32_t`).

### 4.6 Exact Byte-Offset ASCII Memory Maps (`HdrDisplayAndGrading.h`)

```text
PackedLutEntry16 — 6 Bytes                    ScopeSummaryStats — 64 Bytes
Offset  Size   Field                          Offset  Size   Field
------  -----  -----------------------------  ------  -----  -----------------------------------------------
0x00     2 B   r (uint16_t [0..65535])        0x00     4 B   totalPixels (exact 8,294,400 @ 4K)
0x02     2 B   g (uint16_t [0..65535])        0x04     4 B   clippedPixels (maxC >= peakScale * 0.995)
0x04     2 B   b (uint16_t [0..65535])        0x08     4 B   outOfGamutPixels (minC < -tol || maxC > peak+tol)
Total =  6 B   (static_assert == 6)           0x0C     4 B   crushedBlackPixels (luma <= 0.015)
                                              0x10     4 B   minLumaFixed (16.16, reserved; cleared 0xFFFFFFFF)
                                              0x14     4 B   maxLumaFixed (16.16, reserved; cleared 0)
                                              0x18    40 B   pad[10] (cache-line alignment)
                                              Total = 64 B   (static_assert == 64)

HdrGradingUniforms — 480 Bytes (16-Byte Aligned, Zero Per-Pixel Matrix Builds on GPU)
Offset  Size   Field                Layout
------  -----  -------------------  -------------------------------------------------------------------------
0x000   16 B   dimsAndModes         uint4(width, height, DisplayTargetId, ToneMapperId)
0x010   16 B   flagsAndLut          uint4(workingSpace, lutDim, HdrGradingFlags, 0)
0x020   16 B   scopeDims            uint4(scopeWidth, scopeHeight, cieScopeRes, verticalStrips)
0x030   16 B   displayNits          float4(sdrRefNits, targetPeakNits, liveEdrHeadroom, displayGamma)
0x040   16 B   exposureMisc         float4(2^exposureEv, bt1886BlackNorm, oogTol, 0)
0x050   16 B   cdlSlopeSat          float4(slope.xyz, saturation)
0x060   16 B   cdlOffset            float4(offset.xyz, 0)
0x070   16 B   cdlPower             float4(power.xyz, 0)
0x080   16 B   logLift              float4(lift.xyz, 0)
0x090   16 B   logGamma             float4(gamma.xyz, 0)
0x0A0   16 B   logGain              float4(gain.xyz, 0)
0x0B0   16 B   lutDomainMin         float4(domainMin.xyz, 0)
0x0C0   16 B   lutDomainInv         float4(1 / (domainMax - domainMin), 0)
0x0D0   16 B   lutOutMin            float4(outMin.xyz, 0)
0x0E0   16 B   lutOutRange          float4(outRange.xyz, 0)
0x0F0   32 B   rgc                  AcesRgcParams (thresholdPower + limitPad)
0x110   16 B   rgcScaleInvPwr       float4(scl_x, scl_y, scl_z, 1 / pwr) [CPU-precomputed!]
0x120   48 B   workingToAcesCg      ColorMat3 (3 x float3 padded to 16 B)
0x150   48 B   acesCgToXyzD65       ColorMat3 (AP1 -> XYZ D60 -> CAT16/Bradford -> XYZ D65)
0x180   48 B   xyzD65ToDisplay      ColorMat3 (XYZ D65 -> display native whitepoint & primaries)
0x1B0   48 B   displayToXyzD65      ColorMat3 (exact inverse for CIE 1931 xy vectorscope)
Total = 480 B  (0x1E0)
```

---

## 5. Rec.709 Video-Range H.264 Output Bridge (`engine::core::MovieColor`)

- **Header:** `Engine/Core/MovieColor.hpp` (65 lines — note location in `Engine/Core/`, namespace `engine::core`)
- **Role:** Bridges finished display-coded 8-bit `BGRA` SDR Rec.709 frames from `HdrDisplayAndGrading` (`kDisplayRec709Bt1886` / `kDisplaySrgbIec`) directly into hardware-encoded H.264 `CVPixelBufferRef` frames (`kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange`, NV12) without double-gamma bugs or full-vs-limited range mismatches:
  - Enforces even dimensions `2 .. 8192` (`w % 2 == 0`, `h % 2 == 0`).
  - Pre-generates an Accelerate `vImage_ARGBToYpCbCr` conversion matrix using **`kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2`** and strict **Rec.709 video range** (`luma 16..235`, `chroma 16..240` centered at `128`, preserving full per-pixel luma while 2×2-averaging Cb/Cr chroma).
  - Swizzles `BGRA -> ARGB` via `permuteMap = {3, 2, 1, 0}` inside `vImageConvert_ARGB8888To420Yp8_CbCr8`.
  - Stamps all four authoritative CoreVideo NCLC color attachments (`kCVAttachmentMode_ShouldPropagate`): `ChromaLocationTopField = Center`, `ColorPrimaries = ITU_R_709_2`, `TransferFunction = ITU_R_709_2`, `YCbCrMatrix = ITU_R_709_2`.

---

## 6. Apple M5 Max Roofline (`480.8 GB/s`), Exact VRAM Breakdown (`1.85 MiB`) & UE 5.9 Scorecard

### 6.1 Exact Resident Memory Breakdown (`1.85 MiB` vs. UE 5.9 `41.18 MiB` = `22.3×` Less!)

| Resident Component | Exact Formula | Exact Bytes | KiB / MiB | Share |
| --- | --- | ---: | ---: | ---: |
| `ColorManagementTable` (`alignas(128)`) | 10× fwd/inv `ColorMat3` + whitepoints + config | `1,152 B` | `1.13 KiB` | `0.06%` |
| `IlluminantSpdTables` (9 real SPDs, 81+32 bin) | `9×81×2 + 9×32×2 + 6 + 9×4×2` | `2,112 B` | `2.06 KiB` | `0.11%` |
| Jakob-Hanika `16³` Seed LUT (`SpectrumCoeffs`) | `4,096 × 12 B` | `49,152 B` | `48.00 KiB` | `2.54%` |
| Adobe `.cube` `33³` GPU Texture (`RGBA16Unorm`) | `35,937 × 8 B` (`210.6 KiB` CPU packed) | `287,496 B` | `280.76 KiB` | `14.83%` |
| Composite `33³` Master LUT (`RGBA16Float`, Private) | `35,937 × 8 B` (fits in M5 Max L2!) | `287,496 B` | `280.76 KiB` | `14.83%` |
| Live GPU Scopes (Luma + RGB Parade + CIE + Stats) | `(1 + 3 + 1) × 256² × 4 B + 64 B` | `1,310,784 B` | `1.25 MiB` | `67.63%` |
| **TOTAL OrraMetal Color Stack** | Exact sum (`SpectralColorMasteringTest.mm:1112`) | **`1,938,192 B`** | **`1.85 MiB`** | **100.0%** |
| *UE 5.9 OCIO + PostProcess Baseline* | `3×65³ FP32 (13.18M) + OCIO (12M) + PP/Scopes (16M)` | `43,180,359 B` | `41.18 MiB` | **`22.28×` (`22.3×`) larger** |

### 6.2 Apple M5 Max 4K Roofline Bandwidth & Memory Charts (`xychart-beta`)

At 4K (`3840 × 2160` `RGBA16Float`), one frame surface is exactly `66.3552 MB`. The fused pass reads `hdrSrc4k` (`66.3552 MB`) and writes `dstDisplayTex` (`66.3552 MB`) = `132.7104 MB` of main UMA traffic while executing live `33³` tetrahedral lookup AND computing all three 4K broadcast video scopes:
$$\text{Effective Bandwidth} = \frac{2 \times 66.3552\text{ MB}}{0.276\text{ ms}} = \mathbf{480.8\text{ GB/s}} \quad (\mathbf{88\%}\text{ of Apple M5 Max } 546\text{ GB/s peak UMA!})$$

```mermaid
xychart-beta
    title "4K (3840x2160) Apple M5 Max GPU Latency (ms) vs Real-Time Targets"
    x-axis ["33^3 LUT Bake", "4K Scopes (3x)", "4K Grade+LUT+ODT", "4K Fused All-in-One", "Scopes Target", "Fused Target"]
    y-axis "GPU Latency (ms)" 0 --> 0.50
    bar [0.012, 0.170, 0.270, 0.276, 0.250, 0.450]
```

```mermaid
xychart-beta
    title "Resident Color Stack Memory (MiB) — 22.3x Smaller than UE 5.9 OCIO+PostProcess"
    x-axis ["ColorMgmt+SPDs+JH16", "33^3 .cube + Master", "Live 4K Scopes", "OrraMetal Total", "UE 5.9 OCIO+PP"]
    y-axis "Memory (MiB)" 0 --> 45
    bar [0.05, 0.55, 1.25, 1.85, 41.18]
```

---

## 7. Complete Mirrored Strict Configuration Reference (All 3 Color JSONs)

### 7.1 `Engine/Config/Color/color_management_config.json` (`ColorManagementConfig`)

| JSON Key | C++ Field | Valid Bounds | Shipped Default | Notes |
| --- | --- | --- | ---: | --- |
| `schema_version` | — | `1` | `1` | Strict schema check |
| `default_working_space` | `defaultWorkingSpace` | Any of 10 `ColorSpaceId` strings | `"acescg_ap1"` | Linear scene working space |
| `default_adaptation_method` | `defaultAdaptationMethod` | `"none"`, `"bradford"`, `"cat16"` | `"cat16"` | Whitepoint CAT method |
| `enable_aces_rgc` | `enableAcesRgc` | `bool` | `true` | Sets `AcesRgcParams::limitPad.w` |
| `rgc_threshold_rgb` | `rgcThresholdRgb` | `[0.001, 0.9999]` | `[0.815, 0.803, 0.880]` | AMPAS S-2021-004 cyan/mag/yel |
| `rgc_limit_rgb` | `rgcLimitRgb` | `[1.001, 64.0]` | `[1.147, 1.264, 1.312]` | AMPAS S-2021-004 limits |
| `rgc_power` | `rgcPower` | `[1.001, 16.0]` | `1.2` | Compression knee exponent |
| `jzazbz_reference_peak_nits` | `jzAzBzReferencePeakNits` | `[1.0, 1000000.0]` | `10000.0` | Passed in uniform; see **C-D3** |
| `delta_e2000_k_l` / `k_c` / `k_h` | `deltaE2000KL/KC/KH` | `[0.01, 100.0]` | `1.0 / 1.0 / 1.0` | Parametric CIEDE2000 weights |
| `gpu_batch_threadgroup_size` | `gpuBatchThreadgroupSize` | `[1, 1024]` | `256` | Clamped by PSO max TG size |
| `default_gpu_batch_capacity` | `defaultGpuBatchCapacity` | `[1, 16777216]` | `4096` | Auto-grows on demand |

### 7.2 `Engine/Config/Color/spectral_engine_config.json` (`SpectralEngineConfig`)

| JSON Key | C++ Field | Valid Bounds | JSON Default | C++ Default | Notes |
| --- | --- | --- | ---: | ---: | --- |
| `schema_version` | — | `1` | `1` | `1` | Strict schema check |
| `default_illuminant` | `defaultIlluminant` | Any of 10 `IlluminantId` strings | `"cie_d65"` | `kIlluminantCieD65` | Default SPD |
| `default_uplift_space` | `defaultUpliftSpace` | Any of 10 `ColorSpaceId` strings | `"rec709_srgb"` | `kColorSpaceRec709_sRgb` | Target gamut for `16³` seed LUT |
| `quadrature_bins` | `quadratureBins` | `[8, 1024]` | `32` | `32` | Runtime uses `kSpectralBins32` (**C-D2**) |
| `seed_lut_dim` | `seedLutDim` | `[2, 256]` | `16` | `16` | `16³ × 12 B = 48 KiB` |
| `gauss_newton_max_iters` | `gaussNewtonMaxIters` | `[1, 1024]` | `16` | `16` | CPU uplift & seed LUT build |
| `gpu_polish_iters` | `gpuPolishIters` | `[0, 256]` | **`10`** | **`3`** | **Delta C-D1** (see Section 9!) |
| `gauss_newton_tolerance` | `gaussNewtonTolerance` | `[1e-8, 1.0]` | `0.00001` | `1e-5f` | Residual norm stop threshold |
| `max_coeff_magnitude` | `maxCoeffMagnitude` | `[1.0, 100000.0]` | `180.0` | `180.0f` | Bounds `c0, c1, c2` |
| `default_multi_bounce_count` | `defaultMultiBounceCount` | `[1, 1024]` | `4` | `4` | Default `R(λ)^k` bounce count |
| `enable_fluorescence` | `enableFluorescence` | `bool` | `true` | `true` | Enables Stokes re-emission |
| `default_fluorescence_quantum_yield` | `defaultFluorescenceQuantumYield` | `[0.0, 1.0]` | `0.72` | `0.72f` | Default photon yield `eta` |
| `use_all_cores_for_lut_build` | `useAllCoresForLutBuild` | `bool` | `true` | `true` | 18-core parallel seed LUT build |
| `default_gpu_batch_capacity` | `defaultGpuBatchCapacity` | `[1, 16777216]` | `4096` | `4096` | Auto-grows on demand |

### 7.3 `Engine/Config/Color/hdr_display_and_grading_config.json` (`HdrDisplayAndGradingConfig`)

| JSON Key | C++ Field | Valid Bounds | Shipped Default | Notes |
| --- | --- | --- | ---: | --- |
| `schema_version` | — | `1` | `1` | Strict schema check |
| `default_display_target` | `defaultDisplayTarget` | 6 `DisplayTargetId` strings | `"apple_xdr_edr"` | Native MacBook Pro XDR target |
| `default_tonemapper` | `defaultToneMapper` | `"aces_2_0"`, `"agx"`, `"khronos_pbr_neutral"`, `"none"` | `"aces_2_0"` | Default cinema tone-mapper |
| `sdr_reference_white_nits` | `sdrReferenceWhiteNits` | `[1.0, 10000.0]` | `100.0` | Paper white (`1.0` linear SDR) |
| `xdr_peak_nits` | `xdrPeakNits` | `[100.0, 100000.0]` | `1600.0` | Liquid Retina XDR ceiling |
| `hdr10_mastering_peak_nits` | `hdr10MasteringPeakNits` | `[100.0, 100000.0]` | `1000.0` | `1000 / 4000 / 10000` nits |
| `hlg_system_peak_nits` | `hlgSystemPeakNits` | `[100.0, 100000.0]` | `1000.0` | Drives BT.2100 system gamma |
| `dci_p3_gamma` / `bt1886_gamma` | `dciP3Gamma` / `bt1886Gamma` | `[1.0, 6.0]` | `2.6` / `2.4` | Theater & broadcast gammas |
| `bt1886_black_level_nits` | `bt1886BlackLevelNits` | `[0.0, 100.0]` | `0.05` | Divided by `sdrReferenceWhiteNits` |
| `exposure_ev` | `exposureEv` | `[-32.0, 32.0]` | `0.0` | Multiplies scene by `2^ev` |
| `cdl_slope_rgb` / `offset` / `power` / `sat` | `cdl*` | `[0..64]`, `[-16..16]`, `[0.01..16]`, `[0..16]` | `[1,1,1]`, `[0,0,0]`, `[1,1,1]`, `1.0` | Auto-bypassed when neutral |
| `log_lift_rgb` / `gamma` / `gain` | `log*` | `[-8..8]`, `[0.01..16]`, `[0..64]` | `[0,0,0]`, `[1,1,1]`, `[1,1,1]` | ACEScct log grade; auto-bypassed |
| `enable_aces_rgc_pre_grade` / `enable_3d_lut` / `enable_false_color_overlay` | `enable*` | `bool` | `true` / `true` / `false` | Sets `HdrGradingFlags` bits |
| `scope_width` / `scope_height` / `cie_scope_resolution` | `scope*` / `cieScopeResolution` | `[16..8192]`, `[16..4096]`, `[16..4096]` | `256` / `256` / `256` | `<= 256` height uses 4 KiB SRAM fast path |
| `out_of_gamut_tolerance` | `outOfGamutTolerance` | `[0.0, 10.0]` | `0.001` | Margin for OOG magenta alarm & counter |
| `default_lut_batch_capacity` | `defaultLutBatchCapacity` | `[1, 16777216]` | `4096` | Auto-grows on batch LUT verification |
| `max_cube_lut_dim` | `maxCubeLutDim` | `[2, 512]` | `256` | Passed to `parseAdobeCubeLut3D` |

---

## 8. Complete C++ & Metal API, Shader Kernel & Binding Reference Matrix

### 8.1 All 13 Color & Mastering Metal Compute Kernels

| Metal File | Kernel Function | Threadgroup Size | Buffer Bindings (`[[buffer(N)]]`) | Texture Bindings (`[[texture(N)]]`) |
| --- | --- | --- | --- | --- |
| `ColorManagement.metal` | `colorSpaceConvertBatchKernel` | `(min(cfg.tg, maxTg), 1, 1)` | `0`: `ColorBatchUniforms` · `1`: `inBufA_` · `2`: `outBuf_` | None |
| `ColorManagement.metal` | `colorPerceptualRoundTripKernel` | `(min(cfg.tg, maxTg), 1, 1)` | `0`: `ColorBatchUniforms` · `1`: `inBufA_` · `2`: `outBuf_` | None |
| `ColorManagement.metal` | `colorDeltaE2000BatchKernel` | `(min(cfg.tg, maxTg), 1, 1)` | `0`: `ColorBatchUniforms` · `1`: `inBufA_` · `2`: `inBufB_` · `3`: `outBuf_` | None |
| `ColorManagement.metal` | `acesRgcBatchKernel` | `(min(cfg.tg, maxTg), 1, 1)` | `0`: `ColorBatchUniforms` · `1`: `inBufA_` · `2`: `outBuf_` | None |
| `SpectralEngine.metal` | `spectralUpliftBatchKernel` | `(64, 1, 1)` | `0`: `SpectralUpliftUniforms` · `1`: `seedLutBuf_` · `2`: `upliftInBuf_` · `3`: `upliftOutBuf_` | None |
| `SpectralEngine.metal` | `spectralRelightBatchKernel` | `(64, 1, 1)` | `0`: `SpectralUpliftUniforms` · `1`: `spdTableBuf_` · `2`: `relightQueryBuf_` · `3`: `relightOutBuf_` | None |
| `HdrDisplayAndGrading.metal` | `combineMasteringLut3DKernel` | `(8, 8, 4)` (`33×33×33` grid) | `0`: `HdrGradingUniforms` | `0`: `lutTex3D_` (`read`) · `1`: `masterLutTex3D_` (`write`) |
| `HdrDisplayAndGrading.metal` | `gradeAndOdtKernel` | `(32, 8, 1)` | `0`: `HdrGradingUniforms` | `0`: `srcHdrTex` · `1`: `dstDisplayTex` · `2`: `lutTex3D_` |
| `HdrDisplayAndGrading.metal` | `gradeAndOdtCombinedKernel` | `(32, 8, 1)` | `0`: `HdrGradingUniforms` | `0`: `srcHdrTex` · `1`: `dstDisplayTex` · `2`: `masterLutTex3D_` |
| `HdrDisplayAndGrading.metal` | `colorScopesClearKernel` | `(256, 1, 1)` | `0`: `uint4 counts` · `1`: `lumaWaveform` · `2`: `rgbParade` · `3`: `cieScope` · `4`: `scopeStats` | None |
| `HdrDisplayAndGrading.metal` | `colorScopesKernel` | `(64, 1, 1)` (`scopeW × strips` TGs) | `0`: `HdrGradingUniforms` · `1`: `lumaWaveform` · `2`: `rgbParade` · `3`: `cieScope` · `4`: `scopeStats` | `0`: `displayTex` (`read`) |
| `HdrDisplayAndGrading.metal` | `gradeOdtAndScopesKernel` | `(16, 4, 1)` (`scopeW × strips` TGs) | `0`: `HdrGradingUniforms` · `1`: `lumaWaveform` · `2`: `rgbParade` · `3`: `cieScope` · `4`: `scopeStats` | `0`: `srcHdrTex` · `1`: `dstDisplayTex` · `2`: `masterLutTex3D_` |
| `HdrDisplayAndGrading.metal` | `evalLutTetrahedralBatchKernel` | `(64, 1, 1)` | `0`: `HdrGradingUniforms` · `1`: `lutBatchInBuf_` · `2`: `lutBatchOutBuf_` | `0`: `lutTex3D_` (`read`) |

### 8.2 Complete C++ Public API Matrix

| Subsystem | Class / Namespace Function | Key Methods & Signatures |
| --- | --- | --- |
| `ColorManagement` | Space & CAT Math | `standardWhitepointXy`, `colorSpacePrimaries`, `colorSpaceRgbToXyzMatrix`, `colorSpaceXyzToRgbMatrix`, `colorSpaceLuminanceWeights`, `buildChromaticAdaptationMatrixXy`, `adaptXyzWhitepoint`, `buildColorSpaceConvertMatrix`, `convertColorSpace` |
| `ColorManagement` | Perceptual & Metrology | `linearSrgbToOklab`, `oklabToLinearSrgb`, `xyzD65ToOklab`, `oklabToXyzD65`, `oklabToOklch`, `oklchToOklab`, `lerpOklchLinearSrgb`, `xyzD65NitsToJzAzBz`, `jzAzBzToXyzD65Nits`, `jzAzBzToJzCzhz`, `jzCzhzToJzAzBz`, `xyzToCieLab`, `cieLabToXyz`, `cieDeltaE2000`, `cieDeltaE2000Double` |
| `ColorManagement` | ACES 1.3 RGC & Drivers | `makeDefaultAcesRgcParams`, `acesRgcCalcScale`, `acesRgcForward`, `acesRgcInverse`, `ColorManagementTable` (`rebuild`, `convertMatrix`, `convert`, `convertBatchCpu`, `residentBytes`), `ColorManagementGpuEngine` (`initialize`, `ensureBatchCapacity`, `encodeConvertBatch`, `encodePerceptualRoundTrip`, `encodeDeltaE2000Batch`, `encodeAcesRgcBatch`, `outputResults`) |
| `SpectralEngine` | Math & Tables | `spectralCie1931Cmf`, `spectralPlanckBlackbodyRelative`, `evalSigmoidReflectance`, `spectrumCoeffsToWavelengthBasis`, `buildIlluminantSpdTables`, `sampleIlluminantSpd32`, `sampleIlluminantSpd81`, `polishSpectrumCoeffs32`, `evalSpectralMaterialXyz32` |
| `SpectralEngine` | CPU & GPU Drivers | `SpectralEngineCpu` (`initialize`, `rebuildForSpace`, `upliftRgb`, `upliftBatchCpu`, `integrateD65ToUpliftRgbNeon`, `integrateCurve81ToXyz`, `evalMaterialXyz`, `illuminantChromaticityXy`, `constructMetamericPair`, `residentBytes`), `SpectralEngineGpu` (`initialize`, `ensureBatchCapacity`, `syncWeights`, `encodeUpliftBatch`, `encodeRelightBatch`, `upliftResults`, `relightResults`, `residentCoreBytes`) |
| `HdrDisplayAndGrading` | EOTF/OETF, Grading & LUTs | `pqOetfFromNits`, `pqEotfToNits`, `hlgOetf`, `hlgInvOetf`, `hlgOotfToNits`, `hlgInvOotfFromNits`, `srgbOetf`, `srgbEotf`, `bt1886Oetf`, `bt1886Eotf`, `dciP3Oetf`, `dciP3Eotf`, `linearToAcesCct`, `acesCctToLinear`, `applyAcesCctLogGrade`, `applyAscCdl`, `toneMapKhronosPbrNeutral`, `toneMapAgX`, `toneMapAces2_0CamXyzD65`, `evalFalseColorOverlay`, `evalFullMasteringPipeline`, `parseAdobeCubeLut3D`, `loadAdobeCubeLut3DFile`, `generateAdobeCubeLut3DText`, `buildHdrGradingUniforms` |
| `HdrDisplayAndGrading` | `HdrMasteringAndScopesEngine` | `initialize`, `uploadCubeLut3D`, `encodeBakeMasterLutInEncoder`, `encodeGradeAndOdt`, `encodeGradeAndOdtCombined`, `encodeClearScopes`, `encodeColorScopes`, `encodeFusedGradeOdtAndScopes`, `encodeLutTetrahedralBatch`, `lumaWaveform`, `rgbParade`, `cieVectorscope`, `scopeSummary`, `scopeBufferBytes`, `lutBufferBytes`, `masterLutBytes`, `residentTotalBytes` |
| `engine::core` | `MovieColor` | `MovieColor(w, h)`, `bgra()`, `rowBytes()`, `write(CVPixelBufferRef)` |

---

## 9. Live Header-vs-Config & Shader Parity Audit (`SpectralColorMasteringTest.mm` Proofs)

### 9.1 Verified Subtle Discrepancies Observed Across Live Disk Files

| ID | Files & Exact Lines | Discrepancy / Subtlety Observed | Practical Impact & Guidance |
| --- | --- | --- | --- |
| **C-D1** | `SpectralEngine.hpp:82,836` vs `spectral_engine_config.json:8` | C++ default is `gpuPolishIters = 3u` (`SpectralEngineGpu::gpuPolishIters_ = 3u`), while shipped JSON sets `"gpu_polish_iters": 10`. | Load via `SpectralEngineConfig::loadDefaultConfig(reg)` for the verified 10-iteration MacAdam-boundary GPU convergence (`< 2e-3`). |
| **C-D2** | `SpectralEngine.hpp:79,109` vs `SpectralEngine.h:43` | Config validates `quadrature_bins` in `[8, 1024]`, whereas runtime quadrature loops (`d65Weights32_`, `cmf32_`, `spd32`, NEON & Metal kernels) are compile-time fixed to `kSpectralBins32 = 32u`. | Keep `"quadrature_bins": 32`; changing it in JSON passes validation without altering the 32-bin quadrature count. |
| **C-D3** | `ColorManagement.hpp:98,134` vs `ColorManagement.h:583,594` | `ColorManagementConfig::jzAzBzReferencePeakNits` (`[1, 1000000]`) is stored in `ColorBatchUniforms::whitePoint.z`, while `jzPqForward()` / `jzPqInverse()` hard-code the Safdar (2017) `10,000`-nit PQ normalization (`0.0001f` / `10000.0f`). | Always supply `xyzD65NitsToJzAzBz()` inputs in absolute physical `cd/m²` (nits) per the Safdar specification. |
| **C-D4** | `HdrDisplayAndGrading.hpp:181` vs `HdrDisplayAndGrading.hpp:120,166,214` | Comment above `AdobeCubeLut3D` says `Any Valid 2..65`, whereas `maxCubeLutDim` defaults to `256` (config allows `[2, 512]`) and `parseAdobeCubeLut3D` defaults `maxAllowedDim = 256u`. | LUTs larger than `65³` (e.g., `129³` or `256³`) parse and upload cleanly when configured via `max_cube_lut_dim`. |
| **C-D5** | `HdrDisplayAndGrading.metal:61-63` vs `HdrDisplayAndGrading.h:257-264` | In `computeScopeBinsFast()`, `kDisplayRec709Bt1886` falls into the `else` branch and decodes linear RGB for the CIE 1931 `xy` vectorscope using `srgbEotf()` instead of `bt1886Eotf()`, whereas the ODT itself outputs exact `bt1886Oetf()`. | Expect a subtle dark-toe linearization difference on the CIE `xy` scope only (waveform, RGB parade, and output display pixels are exact BT.1886). |
| **C-D6** | `HdrDisplayAndGrading.metal:239,273,460` vs `HdrDisplayAndGrading.h:105-113` | `ScopeSummaryStats` reserves `minLumaFixed` (word 4, cleared to `0xFFFFFFFF`) and `maxLumaFixed` (word 5, cleared to `0`), while `colorScopesKernel` and `gradeOdtAndScopesKernel` populate only words `0..3` (`totalPixels`, `clippedPixels`, `outOfGamutPixels`, `crushedBlackPixels`). | Derive min/max luma distribution directly from the non-zero bin extents of `lumaWaveform()` (`256` bins). |
| **C-D7** | `HdrDisplayAndGrading.metal:100,174-185` vs `HdrDisplayAndGrading.h:851` | `combineMasteringLut3DKernel` + `sampleCompositeMasteringLut33()` clamp scene RGB to `[0.0 .. 222.86]` via the ACEScct shaper and linearly interpolate across `33³` knots. | Use analytical `encodeGradeAndOdt()` (NOT `encodeGradeAndOdtCombined()`) whenever evaluating **negative out-of-gamut working-space pixels** prior to RGC OR **hard-step false-color overlays** (`enable_false_color_overlay = true`). |
| **C-D8** | `SpectralEngine.hpp:558` vs `ColorManagementConfig::defaultAdaptationMethod` | `SpectralEngineCpu::buildQuadratureWeights()` adapts `D65 -> upliftSpace` whitepoint using **Bradford** unconditionally, independent of `ColorManagementConfig::defaultAdaptationMethod` (`cat16`). | When round-tripping spectral D65 uplifts in D60/D50 spaces (`ACEScg`, `ProPhoto`), pair with `kAdaptationBradford` for exact `< 1e-4` whitepoint match. |
| **C-D9** | `Engine/Core/MovieColor.hpp` vs `Engine/Color/` | `MovieColor.hpp` resides in `Engine/Core/` (`namespace engine::core`), not `Engine/Color/`. | Include `"Engine/Core/MovieColor.hpp"` for Rec.709 H.264 4:2:0 video-range encoding. |

### 9.2 Automated Apple M5 Max Proof Matrix (`tests/SpectralColorMasteringTest.mm`)

| Test Suite | Automated Proofs Executed Live on M5 Max (40C GPU + 18C CPU) | Verified Result |
| --- | --- | --- |
| **Suite 0** | Loads all 3 mirrored color JSONs; rejects `UnknownKey`, `SchemaVersionMismatch`, `RangeViolation`; verifies upward override (`scope=512×512`, `batch=65536`); compiles all 3 `.metal` files under `-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror` | **PASS** (0 warnings) |
| **Suite 1** | 10-space bidirectional chain & 6-hop ring under Bradford & CAT16 (`< 1e-5`); D65/D60/D50/D63/custom whitepoint CAT (`< 1e-5`); GPU auto-grow (`64 -> 512`); CPU==GPU parity (`< 1e-6`); Oklab GPU round-trip (`< 1e-5`) + Oklch midpoint chroma (`> 0.14`); JzAzBz GPU round-trip up to `10,000` nits (`< 2e-4`); 16 Sharma (2005) Table 1 ΔE2000 cases | CPU ΔE2000 **`4.12e-05`**; GPU `< 1e-3` |
| **Suite 2** | ACES 1.3 RGC compresses OOG spectral colors (`-0.25 -> > 0`) strictly inside `[0, 1]`; preserves positive channels; in-gamut skin tone untouched; GPU inverse round-trip | In-gamut drift **`0.00`** (`< 1e-6`); inverse `< 1e-5` |
| **Suite 3** | `sizeof(SpectrumCoeffs)==12`, `sizeof(IlluminantSpdTables)==2112 B` (`2.06 KiB < 4 KiB`); all 10 SPDs chromaticities verified (`D65`, `D50 < 5e-4`, `CIE A == Planck(2856 K)`); Jakob-Hanika uplift across Rec.709/P3/Rec.2020/ACEScg (`[0,1]` bounded, CPU `< 1e-3`, GPU `< 2e-3`); 18-core NEON `16,384` batch (`1T == 18T` bitwise); Metamerism (`D65 < 1.0`, Sodium **`44.4`**, Gas Mantle **`17.3`**); 4-bounce gold ochre chroma (`+10 C*`, `ΔE > 5.0`); `390 nm` UV fluorescence (`Y > 0.10` vs control `< 1e-4`, `650 nm` red `< 1e-4`, CPU==GPU `< 1e-5`) | **PASS** |
| **Suite 4** | Horner PQ ST-2084 (`0.5..10k nits`, `< 1e-5`); HLG OETF+OOTF (`< 1e-5`); Apple XDR `1x/2x/8x/16x` monotonic EDR headroom (`> 10`, `<= 16`); Khronos PBR Neutral `0.18 -> 0.14` (`< 1e-6`, `1:1` slope); ACES 2.0 neutral invariance; AgX path-to-white; `.cube` `17³/33³/65³` parse + negative controls + 1,024-pt GPU 6-tet LUT (`< 1e-4`, CPU==GPU `< 1e-5`); 4K Scopes (`< 0.25 ms`, `1.25 MiB`, exact `8,294,400` px) & Fused 4K (`< 0.45 ms`); memory `>= 10×` below UE 5.9 | Fused **`0.276 ms`** (**`480.8 GB/s`**); **`1.85 MiB`** (**`22.3×`** < UE 5.9) |

---

## 10. Look-Dev Mastering Recipes, End-to-End Pipeline Code & Troubleshooting Playbook

### 10.1 End-to-End 4K Apple XDR Mastering + Live Scopes + `.cube` Look Recipe

```objc
using namespace engine::core;
using namespace engine::color;

// 1. Load all 3 strict mirrored color configs
ConfigRegistry reg;
const auto cmCfg   = *ColorManagementConfig::loadDefaultConfig( reg ).value();
const auto specCfg = *SpectralEngineConfig::loadDefaultConfig( reg ).value();
const auto hdrCfg  = *HdrDisplayAndGradingConfig::loadDefaultConfig( reg ).value();

// 2. Initialize Spectral Engine (18-core parallel 16^3 seed LUT) & 4K HDR Mastering Engine
SpectralEngineCpu spectralCpu;
spectralCpu.initialize( specCfg, kColorSpaceAcesCg_Ap1 );
HdrMasteringAndScopesEngine mastering;
mastering.initialize( device, hdrLib, hdrCfg, cmCfg );

// 3. Load an arbitrary creative DaVinci Resolve / Baselight Adobe .cube 3D LUT
AdobeCubeLut3D filmPrintLut{};
std::string lutErr;
if ( loadAdobeCubeLut3DFile( "Lookdev/Kodak2383_ACEScct_33.cube", filmPrintLut, &lutErr, hdrCfg.maxCubeLutDim ) ) {
    mastering.uploadCubeLut3D( filmPrintLut, &lutErr );
}

// 4. Query live macOS Liquid Retina XDR headroom every frame (1.0 on SDR, up to 16.0 on 1600-nit XDR)
const float liveEdrHeadroom = float( window.screen.maximumExtendedDynamicRangeColorComponentValue );

// 5. Build CPU-precomputed HdrGradingUniforms (zero per-pixel matrix builds on GPU!)
HdrDisplayAndGradingConfig grade = hdrCfg;
grade.exposureEv    = +0.25f;
grade.cdlSlopeRgb   = { 1.03f, 1.00f, 0.97f }; // Subtle warm highlight balance
grade.cdlSaturation = 1.05f;
const HdrGradingUniforms u4k = buildHdrGradingUniforms(
    grade, cmCfg, 3840u, 2160u,
    kColorSpaceAcesCg_Ap1, kDisplayAppleXdrEdr, kToneMapperAces2_0,
    liveEdrHeadroom, &filmPrintLut, /*falseColor=*/false );

// 6. Execute Fused 4K Grading + 33^3 Composite LUT + ODT + ALL 3 Live Scopes in 0.276 ms (480.8 GB/s)!
//    Set rebakeMasterLut = false on frames where grade/ODT/headroom did not change!
mastering.encodeFusedGradeOdtAndScopes( cmd, sceneHdr4kTex, xdrDisplay4kTex, u4k, /*rebakeMasterLut=*/gradeDirty );
```

### 10.2 Studio Look-Dev Mastering Recipes

1. **Asset PBR Look-Dev Calibration (Nell Skin, Groom & Wardrobe):** Set `default_tonemapper = "khronos_pbr_neutral"`, `enable_3d_lut = false`, `exposure_ev = 0.0`, neutral CDL/Log. Mid-tones (`[0.08..0.76]`) stay exact `1:1` linear with zero hue distortion (`0.18 -> 0.140000`), and toggling `enable_false_color_overlay = true` with `encodeGradeAndOdt()` verifies skin sits cleanly in the `48–62%` IRE green band with zero magenta out-of-gamut pixels.
2. **Victorian Gaslight / Sodium Streetlamp Spectral Look-Dev:** Uplift Nell's textiles in `SpectralEngineCpu` (`SpectrumCoeffs`, `12 B`), author fluorescent optical brightener on bleached collar lace (`FluorescentMaterial`, `eta = 0.72`, `ex = 395 nm`, `em = 485 nm`), and relight under `kIlluminantGasMantleWelsbach` vs `kIlluminantSodiumVaporLpsHps` — capturing genuine rare-earth metamerism and warm 4-bounce fabric saturation impossible in RGB.
3. **Dual Delivery — Apple XDR Live Play + Rec.709 H.264 Review Movie:** Render live Yard gameplay with `kDisplayAppleXdrEdr` (`liveEdrHeadroom` up to `16.0`), and render dry comparison/review plates via `kDisplayRec709Bt1886` (`sdr_reference_white_nits = 100.0`, `bt1886_gamma = 2.4`) $\to$ 8-bit BGRA $\to$ `engine::core::MovieColor::write(cvPixelBuffer)` for bit-accurate ITU-R BT.709 limited-range H.264 encoding.

### 10.3 Troubleshooting Playbook (Symptom → Root Cause → Exact Fix)

| Symptom | Root Cause | Exact Engineering Fix |
| --- | --- | --- |
| **Negative spectral / neon pixels clip harshly in `encodeFusedGradeOdtAndScopes()`** | `sampleCompositeMasteringLut33()` clamps scene linear RGB to `>= 0.0` before ACEScct shaper lookup (**C-D7**). | Keep `enable_aces_rgc_pre_grade = true` and use analytical `encodeGradeAndOdt()` for extreme negative-channel spectral tests, OR apply `acesRgcForward()` before writing `srcHdrTex`. |
| **False-color bands look blurry / blended across edges** | `enable_false_color_overlay = true` was run through the `33³` interpolated composite LUT (`encodeGradeAndOdtCombined`) instead of the analytical kernel. | Always dispatch `encodeGradeAndOdt()` when `falseColor == true` so discrete IRE/OOG step thresholds stay razor-sharp. |
| **GPU Jakob-Hanika uplift has higher error than CPU (`> 2e-3`) near gamut corners** | `SpectralEngineConfig` was default-constructed in C++ (`gpuPolishIters = 3`) instead of loaded from `spectral_engine_config.json` (`gpu_polish_iters = 10`, **C-D1**). | Load via `SpectralEngineConfig::loadDefaultConfig(reg)` or set `gpuPolishIters = 10`. |
| **4K `colorScopesKernel` latency jumps above `0.25 ms`** | `scope_height` was overridden above `256` (e.g., `512`), disabling the `4 KiB` threadgroup SRAM histogram path (`useFastSram = (scopeH <= 256u)`). | Keep `scope_height <= 256` for `< 0.17 ms` SRAM-accelerated 4K live scopes. |
| **`.cube` file fails to parse with `LUT_1D_SIZE` or entry-count error** | File is a 1D shaper LUT, truncated, or exceeds `max_cube_lut_dim`. | Supply a 3D `.cube` (`LUT_3D_SIZE N` with exact `N³` RGB lines, R varying fastest) and raise `max_cube_lut_dim` (up to `512`) if `N > 256`. |
| **H.264 movie looks washed out or crushed compared to live Metal window** | Full-range `[0..255]` RGB was stuffed directly into H.264 without Rec.709 video-range matrix/attachments. | Route display-coded Rec.709 BGRA pixels through `engine::core::MovieColor::write(cvPixelBuffer)` (`16..235` luma, `16..240` chroma, ITU-R BT.709 CV attachments). |

---

## 11. Deep Mathematical Proofs, Bit-Exact Constants & Apple Silicon Micro-Architecture

### 11.1 Complete `HdrGradingFlags` Bitfield & Fast-Math SFU Rules

| Symbol (`HdrDisplayAndGrading.h:94`) | Bit | Exact Runtime Effect |
| --- | ---: | --- |
| `kHdrFlagEnableRgc` | `1 << 0` | Runs `acesRgcForwardPrecomp()` in linear ACEScg prior to grading |
| `kHdrFlagEnableLut` | `1 << 1` | Runs `sampleLut3DTetrahedralTex()` in ACEScct log space when `lutDim >= 2` |
| `kHdrFlagFalseColor` | `1 << 2` | Replaces display output with 7-band IRE + magenta OOG diagnostic overlay |
| `kHdrFlagEnableLogGrade` | `1 << 3` | Auto-set by `buildHdrGradingUniforms()` only when Lift/Gamma/Gain deviates `> 1e-6` from neutral |
| `kHdrFlagEnableCdl` | `1 << 4` | Auto-set by `buildHdrGradingUniforms()` only when Slope/Offset/Power/Sat deviates `> 1e-6` from neutral |
| `kHdrFlagScopeLinearInput` | `1 << 5` | Reserved flag for direct linear-input scope inspection |

#### Fast Positive-Base Power (`colorPosPow`) Under `-fmetal-math-mode=safe`
Metal's `-fmetal-math-mode=safe` expands `pow(x, y)` into a ~35-cycle software branch handling negative bases and NaN edge cases. Because ACES 2.0 cone curves (`v^0.42`, `v^2.38095238`, `Y^1.15`), AgX 2.2 decode, ASC-CDL power, and RGC compression operate strictly on non-negative bases, `ColorManagement.h:164-173` defines `colorPosPow(base, exp)`: returns `0.0f` for `base <= 1e-20f`, then calls **`fast::powr(base, exp)`** on Metal GPU (**3 hardware SFU cycles**, `< 1e-6` error — a `>10×` ALU speedup on 4K analytical passes!) and `std::exp2(exp * std::log2(base))` on CPU.

### 11.2 Exact CIE 1931 2° CMF Analytic Fit (`spectralCie1931Cmf`) & Bradford/CAT16 Matrices

- **Wyman, Sloan & Shirley (JCGT 2013) Multi-Lobe Piecewise Gaussian CMFs (`SpectralEngine.h:114-133`):** Evaluates $\bar{x}(\lambda), \bar{y}(\lambda), \bar{z}(\lambda)$ across $[380, 780]\text{ nm}$ in zero memory (pure register `exp()` lobes: 3 asymmetric Gaussians for $\bar{x}$, 2 for $\bar{y}$, 2 for $\bar{z}$), then `SpectralEngineCpu::buildQuadratureWeights()` computes an exact 3-channel normalization multiplier `cmfScale = d65WhiteXyz / sumXyz` so the 32-bin D65 quadrature integral reproduces exact CIE D65 `(0.95047, 1.00000, 1.08883)` with zero discretization whitepoint bias!
- **Exact Cone Adaptation Matrices (`ColorManagement.h:438-452`):**
  $$M_{\text{Bradford}} = \begin{bmatrix} 0.8951 & 0.2664 & -0.1614 \\ -0.7502 & 1.7135 & 0.0367 \\ 0.0389 & -0.0685 & 1.0296 \end{bmatrix}, \qquad M_{\text{CAT16}} = \begin{bmatrix} 0.401288 & 0.650173 & -0.051461 \\ -0.250268 & 1.204414 & 0.045854 \\ -0.002079 & 0.048952 & 0.953127 \end{bmatrix}$$
- **Exact ACES 2.0 Pre-Inverted Matrices (`HdrDisplayAndGrading.h:667-714`):** `toneMapAces2_0CamXyzD65()` hard-codes D65 cone scaling `(1.02507796, 0.98378433, 0.92167058)`, exact analytical inverse of opponent `(A, opA, opB)` (`[1, +0.32145403, +0.20527441]`, `[1, -0.63506771, -0.18602994]`, `[1, -0.15680684, -4.49037776]`), inverse D65 cone scaling `(0.97553556, 1.01648295, 1.08498635)`, and inverse CAT16 `LMS -> XYZ` — eliminating all matrix inversions inside both the `33³` LUT baker and the 4K analytical shader!

### 11.3 Dynamic Capacity Auto-Growth Across All 3 Color GPU Engines

Mirroring OrraMetal's zero-hard-cap guarantee, every GPU color batch engine grows its `MTLResourceStorageModeShared` staging buffers cleanly upward on demand without silent truncation:
- `ColorManagementGpuEngine::ensureBatchCapacity(needed)` (`ColorManagement.hpp:346-365`) grows `inBufA_`, `inBufB_`, `outBuf_` (verified `64 -> 512` in Suite 1C).
- `SpectralEngineGpu::ensureBatchCapacity(needed)` (`SpectralEngine.hpp:684-709`) grows `upliftInBuf_`, `upliftOutBuf_`, `relightQueryBuf_`, `relightOutBuf_`.
- `HdrMasteringAndScopesEngine::ensureLutBatchCapacity(needed)` (`HdrDisplayAndGrading.hpp:761-778`) grows `lutBatchInBuf_`, `lutBatchOutBuf_`.
- `HdrMasteringAndScopesEngine::uploadCubeLut3D()` allocates an exact `d × d × d` 3D Morton-swizzled `RGBA16Unorm` texture for any `.cube` up to `max_cube_lut_dim` (up to `512³`).

---

## 12. Complete Mathematical Specifications: CIEDE2000 16-Case Metrology, Oklab/JzAzBz, ACEScct & HDR Transfer Curves

### 12.1 Published Sharma, Wu & Dalal (2005) Table 1 CIEDE2000 Verification Suite (`SpectralColorMasteringTest.mm:383-427`)

OrraMetal verifies both its FP64 CPU metrology reference (`cieDeltaE2000Double`, achieving **`4.12e-05`** max error) and its shared FP32 CPU/Metal shader implementation (`cieDeltaE2000`, `< 1e-3` on GPU) against **16 adversarial published pairs** from Sharma, Wu & Dalal (2005), *Color Research & Application* 30(1):21–30. Every subtle edge case of the CIE ΔE2000 specification — including the $a'$ chroma rescaling factor $G$, the $180^\circ$ hue-difference branch, the $C_1' C_2' = 0$ achromatic hue-mean branch, and the $275^\circ$ blue-region rotation term $R_T$ — is covered:

| Sharma Pair ID | Reference `Lab1` $(L_1^*, a_1^*, b_1^*)$ | Reference `Lab2` $(L_2^*, a_2^*, b_2^*)$ | Published Expected $\Delta E_{00}$ | Exact Algorithmic Edge Case Exercised |
| ---: | --- | --- | ---: | --- |
| **#1** | `(50.0000, +2.6772, -79.7751)` | `(50.0000, +0.0000, -82.7485)` | `2.0425` | Blue-violet region rotation $R_T$ around $\bar{h}' \approx 275^\circ$ |
| **#2** | `(50.0000, +3.1571, -77.2803)` | `(50.0000, +0.0000, -82.7485)` | `2.8615` | High-chroma negative-$b^*$ $R_T$ interaction with $S_C, S_H$ |
| **#3** | `(50.0000, +2.8361, -74.0200)` | `(50.0000, +0.0000, -82.7485)` | `3.4412` | Larger chroma + hue step in blue quadrant |
| **#4** | `(50.0000, -1.3802, -84.2814)` | `(50.0000, +0.0000, -82.7485)` | `1.0000` | Exact unit threshold calibration across $a' = 0$ axis |
| **#7** | `(50.0000, +0.0000, +0.0000)` | `(50.0000, -1.0000, +2.0000)` | `2.3669` | **Zero-chroma singularity ($C_1' C_2' = 0$)**: $\Delta h' = 0$, $\bar{h}' = h_1' + h_2'$ |
| **#9** | `(50.0000, +2.4900, -0.0010)` | `(50.0000, -2.4900, +0.0009)` | `7.1792` | **Exact $180^\circ$ discontinuity**: $|h_1' - h_2'| > 180^\circ$, $h_1' + h_2' \ge 360^\circ$ branch |
| **#11** | `(50.0000, +2.4900, -0.0010)` | `(50.0000, -2.4900, +0.0011)` | `7.2195` | Opposite side of $180^\circ$ hue-mean branch (`dh = h2 - h1`) |
| **#13** | `(50.0000, -0.0010, +2.4900)` | `(50.0000, +0.0009, -2.4900)` | `4.8045` | Vertical $90^\circ \leftrightarrow 270^\circ$ low-chroma $G$-factor sensitivity |
| **#14** | `(50.0000, -0.0010, +2.4900)` | `(50.0000, +0.0011, -2.4900)` | `4.7461` | Vertical $180^\circ$ sign-flip check on $h_1' + h_2' < 360^\circ$ |
| **#15** | `(50.0000, +2.5000, +0.0000)` | `(50.0000, +0.0000, -2.5000)` | `4.3065` | $0^\circ \leftrightarrow 270^\circ$ wraparound (`dh = -90°`) |
| **#16** | `(50.0000, +2.5000, +0.0000)` | `(73.0000, +25.0000, -18.0000)` | `27.1492` | Large lightness + chroma + hue jump (`S_L` above $L^* = 50$) |
| **#18** | `(50.0000, +2.5000, +0.0000)` | `(56.0000, -27.0000, -3.0000)` | `31.9030` | Large opposing-hue chroma swing |
| **#25** | `(60.2574, -34.0099, +36.2677)` | `(60.4626, -34.1751, +39.4387)` | `1.2644` | Vivid green-yellow `T`-harmonic modulation |
| **#29** | `(22.7233, +20.0904, -46.6940)` | `(23.0331, +14.9730, -42.5619)` | `2.0373` | Dark purple-blue low-$L^*$ `S_L` + $R_T$ combination |
| **#31** | `(90.8027, -2.0831, +1.4410)` | `(91.1528, -1.6435, +0.0447)` | `1.4441` | High-key near-white `S_L` & low-$C^*$ $G \approx 0.5$ |
| **#34** | `(2.0776, +0.0795, -1.1350)` | `(0.9033, -0.0636, -0.5514)` | `0.9082` | Deep near-black threshold ($L^* \approx 1.5$) |

### 12.2 Exact Oklab (`ColorManagement.h:501-566`) & HDR-Safe JzAzBz (`ColorManagement.h:572-653`) Transforms

#### Björn Ottosson Oklab Forward & Inverse Pipeline
1. **Linear sRGB D65 $\to$ Oklab:**
   $$\begin{bmatrix} l \\ m \\ s \end{bmatrix} = \begin{bmatrix} 0.4122214708 & 0.5363325363 & 0.0514459929 \\ 0.2119034982 & 0.6806995451 & 0.1073969566 \\ 0.0883024619 & 0.2817188376 & 0.6299787005 \end{bmatrix} \begin{bmatrix} R \\ G \\ B \end{bmatrix}, \qquad (l', m', s') = \bigl(\operatorname{cbrt}_{\pm}(l),\; \operatorname{cbrt}_{\pm}(m),\; \operatorname{cbrt}_{\pm}(s)\bigr)$$
   $$\begin{bmatrix} L \\ a \\ b \end{bmatrix} = \begin{bmatrix} 0.2104542553 & 0.7936177850 & -0.0040720468 \\ 1.9779984951 & -2.4285922050 & 0.4505937099 \\ 0.0259040371 & 0.7827717662 & -0.8086757660 \end{bmatrix} \begin{bmatrix} l' \\ m' \\ s' \end{bmatrix}$$
2. **Oklab $\to$ Linear sRGB D65:**
   $$\begin{bmatrix} l' \\ m' \\ s' \end{bmatrix} = \begin{bmatrix} 1 & +0.3963377774 & +0.2158037573 \\ 1 & -0.1055613458 & -0.0638541728 \\ 1 & -0.0894841775 & -1.2914855480 \end{bmatrix} \begin{bmatrix} L \\ a \\ b \end{bmatrix}, \qquad (l, m, s) = (l'^3, m'^3, s'^3)$$
   $$\begin{bmatrix} R \\ G \\ B \end{bmatrix} = \begin{bmatrix} +4.0767416621 & -3.3077115913 & +0.2309699292 \\ -1.2684380046 & +2.6097574011 & -0.3413193965 \\ -0.0041960863 & -0.7034186147 & +1.7076147010 \end{bmatrix} \begin{bmatrix} l \\ m \\ s \end{bmatrix}$$
   Note that `colorSignedCbrt()` handles negative $l, m, s$ continuously on both CPU (`std::cbrt`) and Metal (`sign(x) * pow(fabs(x), 1/3)`), allowing out-of-gamut P3/Rec.2020 colors converted to sRGB to round-trip through Oklab/Oklch without clipping!

#### Safdar et al. (2017) JzAzBz Absolute-Luminance HDR Space (`0 .. 10,000 nits`)
- **Blue-Chroma Straightening Pre-Transform:** $X' = 1.15 X - 0.15 Z$, $Y' = 0.66 Y + 0.34 X$, $Z' = Z$ (exact inverse $X = (X' + 0.15 Z') / 1.15$, $Y = (Y' - 0.34 X) / 0.66$).
- **Cone Matrix (`XYZ' -> LMS`):**
  $$M_{\text{Jz}} = \begin{bmatrix} 0.41478972 & 0.57999900 & 0.01464800 \\ -0.20151000 & 1.12064900 & 0.05310080 \\ -0.01660080 & 0.26480000 & 0.66847990 \end{bmatrix}$$
- **Modified PQ Cone Nonlinearity:** $L' = \left(\frac{c_1 + c_2 (L/10000)^n}{1 + c_3 (L/10000)^n}\right)^p$ with $n = 2610/16384 = 0.15930176$, $p = 1.7 \times 2523/32 = 134.034375$, $c_1 = 3424/4096$, $c_2 = 2413/128$, $c_3 = 2392/128$.
- **Opponent & Lightness Scaling:** $I_z = 0.5(L' + M')$, $a_z = 3.524 L' - 4.066708 M' + 0.542708 S'$, $b_z = 0.199076 L' + 1.096799 M' - 1.295875 S'$, and $J_z = \frac{0.44\,I_z}{1 - 0.56\,I_z} - 1.62954995\times 10^{-11}$.

### 12.3 Exact ACEScct Shaper, SMPTE ST-2084 PQ & BT.2100 HLG Code-Value Reference Table

#### AMPAS S-2016-001 ACEScct Piecewise Log Curve (`HdrDisplayAndGrading.h:286-311`)
$$y = \begin{cases} 10.5402377416545\,x + 0.0729055341958355 & x \le 0.0078125 \\ \dfrac{\log_2(x) + 9.72}{17.52} & x > 0.0078125 \end{cases}$$
- **Toe Continuity Check:** At $x = 0.0078125 = 2^{-7}$, linear toe evaluates to `10.54023774 * 0.0078125 + 0.07290553 = 0.15525114`, matching `(-7 + 9.72) / 17.52 = 2.72 / 17.52 = 0.15525114` to full FP32 precision!
- **Composite `33³` Mastering LUT Shaper Range (`sceneLinearToMasteringLutUv`):** Maps `uv = (linearToAcesCct(max(x, 0)) - 0.07290553) / (1.0 - 0.07290553) ∈ [0, 1]`, corresponding exactly to scene linear **`x ∈ [0.0000 .. 222.861]`** (`2^(17.52 - 9.72) = 2^7.80 = 222.861`, over **10.2 stops above 18% middle grey**!), with `0.18` mid-grey landing cleanly at `uv = 0.3674` (nearly 12 full knots dedicated exclusively to shadow roll-off below mid-grey!).

#### Exact Transfer-Function Reference Values Across Physical Luminance

| Physical Luminance / Scene Linear | Horner ST-2084 PQ Code (`pqOetfFromNits`) | HLG Code @ 1,000 nit (`hlgOetf(InvOotf)`) | Apple XDR Linear EDR (`sdrRef=100`, `16×`) | sRGB IEC Code (`sdrRef=100`) | BT.1886 Code (`γ=2.4, L_b=0.05`) |
| ---: | ---: | ---: | ---: | ---: | ---: |
| `0.00 nits` (Black) | `0.000000` | `0.000000` | `0.0000` | `0.00000` | `0.00000` |
| `0.50 nits` (Deep shadow) | `0.090202` | `0.0548` | `0.0050` | `0.05851` | `0.0684` |
| `18.0 nits` (18% SDR grey) | `0.347120` | `0.3679` | `0.1800` | `0.46136` | `0.4682` |
| `100.0 nits` (100% SDR paper white) | `0.508078` | `0.5787` | `1.0000` | `1.00000` | `1.00000` |
| `400.0 nits` (+2 stops HDR) | `0.652579` | `0.8169` | `4.0000` | Clipped (`1.0`) | Clipped (`1.0`) |
| `1,000.0 nits` (HDR10 Mastering Peak) | `0.751827` | `1.0000` | `10.0000` | Clipped (`1.0`) | Clipped (`1.0`) |
| `1,600.0 nits` (Apple MacBook Pro XDR Peak) | `0.801235` | — (`L_w=1000`) | `16.0000` | Clipped (`1.0`) | Clipped (`1.0`) |
| `4,000.0 nits` (Dolby Vision Pulsar) | `0.902572` | `1.0000` (`L_w=4000`) | Clamped `16.0` | Clipped (`1.0`) | Clipped (`1.0`) |
| `10,000.0 nits` (ST-2084 Reference Ceiling) | `1.000000` | — | Clamped `16.0` | Clipped (`1.0`) | Clipped (`1.0`) |

---

## 13. Spectral Physics Deep Dive: SPD Emission Anatomy, Gram-Schmidt Metamerism, Gauss-Newton Solver & ARM64 NEON

### 13.1 Complete Spectral Emission Anatomy of All 9 Tabulated Illuminant SPDs (`SpectralEngine.hpp:163-266`)

Every tabulated light source in `IlluminantSpdTables` (`2,112 B`) is synthesized on the 81-bin (`5 nm`, `[380..780] nm`) physical grid, normalized so $\sum_{i=0}^{80} I(\lambda_i)\bar{y}(\lambda_i) = 1.0$, quantized to 16-bit `[0..65535]` with `float peakScale81[id]`, and resampled onto the 32-bin quadrature grid (`12.5 nm` midpoint bins) with matching exact `Y = 1.0` normalization and `peakScale32[id]`:

| `IlluminantId` | Base Continuum | Discrete Spectral Emission / Absorption Features | Verified Chromaticity Signature |
| --- | --- | --- | --- |
| **`CIE_D65`** (`0`) | `6504 K` Planck × UV logistic roll-off (`405 nm, w=14`) | O₂ atmospheric absorption dips (`-0.14 @ 760 nm σ=8`, `-0.08 @ 688 nm σ=7`) + 3-Gaussian Cramer whitepoint lock (`455/545/635 nm, σ=75`) | Exact `(0.3127, 0.3290)` (`< 5e-4`) |
| **`CIE_D50`** (`1`) | `5003 K` Planck × UV roll-off | Same atmospheric O₂ absorption + 3-Gaussian Cramer lock | Exact `(0.34567, 0.35850)` (`< 5e-4`) |
| **`CIE_A`** (`2`) | `2856 K` Planck blackbody | Pure incandescent tungsten continuum | Matches `PlanckBlackbody(2856 K)` (`< 1e-3`) |
| **`CIE_F11`** (`3`) | `0.04` continuum floor | 7 narrow phosphor peaks dominated by `436 nm (0.42)`, `544.5 nm (1.00)`, `611.5 nm (0.96)` + secondary lines `488/584/628/709 nm` | Tri-band TL84 (`x > 0.35`) |
| **`SodiumVapor_LPS_HPS`** (`4`) | `0.0015` near-zero continuum | Ultra-sharp Na-D doublet `589.3 nm (1.00, σ=3.8)` + weak HPS pressure wings `568.8 nm (0.075)` & `615.4 nm (0.065)` | Monochromatic amber (`x > 0.52, y > 0.40`); causes **`ΔE = 44.4`** metamerism split! |
| **`GasMantle_Welsbach`** (`5`) | `2350 K` Planck × selective emissivity | Rare-earth `99% ThO₂ + 1% CeO₂` selective green-yellow emission `0.85 @ 525 nm (σ=48)` + `0.42 @ 560 nm (σ=35)` − `0.04 @ 680 nm` | Authentic Victorian greenish-warm glow (`y > 0.46`); causes **`ΔE = 17.3`** metamerism split! |
| **`MercuryArc`** (`6`) | `0.015` weak continuum | 4 sharp Hg atomic lines: `404.7 nm (0.55)`, `435.8 nm (0.92)`, `546.1 nm (1.00)`, `578.0 nm (0.82)` (`σ = 4.5..5.0 nm`) | Cool cyan-green street/lab discharge (`y > 0.34`) |
| **`WhiteLED_Phosphor`** (`7`) | `0.005` dark floor | Sharp `450 nm (1.00, σ=11)` InGaN blue pump + broad `565 nm (0.72, σ=52)` & `608 nm (0.18, σ=36)` YAG:Ce phosphor | Classic cyan-dip white LED (`x > 0.31`) |
| **`CandleFlame`** (`8`) | `1900 K` incandescent soot | Adds `0.04 @ 516.5 nm (σ=8)` diatomic carbon $C_2$ Swan emission band | Deep warm amber (`x > 0.50`) |

### 13.2 Jakob-Hanika Hybrid Solver & Armijo Backtracking Decision Flow (`flowchart TD`)

```mermaid
flowchart TD
    In["Input Linear Target RGB (Rec.709 / Display P3 / Rec.2020 / ACEScg)"] --> Trivial{"Black (<=1e-6), White (>=1-1e-6), OR Grey (max-min < 1e-5)?"}
    Trivial -->|"Yes (Analytic O(1)) "| ExactFlat["Return (0, 0, +-maxCoeffMag) OR (0, 0, invSigmoid(avg))"]
    Trivial -->|"No (Chromatic)"| Seed["Trilinear Lookup in 16^3 Seed LUT (48 KiB) + Compute Analytic Neutral Seed"]

    Seed --> Guard{"Compare Residual^2(lutSeed) vs Residual^2(neutralSeed)"}
    Guard -->|"lutSeed Better"| PickLut["Start from lutSeed (Near-Converged Interior)"]
    Guard -->|"neutralSeed Better (MacAdam Boundary)"| PickNeut["Start from neutralSeed (Zero Boundary Overshoot!)"]

    PickLut --> Iter["Gauss-Newton Iteration it = 0 .. maxIters - 1 (lambda = 1e-4)"]
    PickNeut --> Iter

    Iter --> Jac["Integrate 32-Bin RGB + 3x3 Jacobian J wrt (c0, c1, c2)"]
    Jac --> Conv{"||res||^2 <= tol^2?"}
    Conv -->|"Yes"| Done["Return Converged 12B SpectrumCoeffs (c0, c1, c2)"]
    Conv -->|"No"| Solve["Solve 3x3 Normal Equations (J^T J + lambda*I) dc = -J^T res, Clamp Step <= 35"]

    Solve --> Armijo["Backtracking Line Search (Up to 5 Halving Trials, Clamp |c| <= maxCoeffMag)"]
    Armijo --> Acc{"Trial Residual^2 < Current errSq?"}
    Acc -->|"Accept"| Shrink["c = cand; lambda = max(0.35 * lambda, 1e-7)"]
    Acc -->|"Reject All 5"| Grow["lambda = min(8.0 * lambda, 100.0)"]
    Shrink --> NextIt{"More Iterations?"}
    Grow --> NextIt
    NextIt -->|"Yes"| Iter
    NextIt -->|"No"| Done
```

### 13.3 Metamerism Orthogonal-Nullspace Algebra & `SpectralUpliftUniforms` Memory Map

To construct a **physically valid metameric textile pair** (`constructMetamericPair()`, `SpectralEngine.hpp:458-538`), OrraMetal exploits the exact linear algebra of human trichromacy in $\mathbb{R}^{81}$:
1. Uplifts target D65 RGB to smooth broadband curve $R_A(\lambda) \in (0, 1)^{81}$.
2. Forms the 3 D65-weighted CIE CMF basis vectors $b_k[i] = I_{\text{D65}}(\lambda_i)\,\text{CMF}_k(\lambda_i)$ in $\mathbb{R}^{81}$ and orthonormalizes $\{b_0, b_1, b_2\}$ in FP64 via Modified Gram-Schmidt.
3. Synthesizes a targeted 4-lobe dye perturbation $M(\lambda)$ (`-1.0 @ 589.3 nm`, `+0.95 @ 536 nm`, `+0.55 @ 632 nm`, `-0.45 @ 468 nm`), then projects out the exact D65 CMF subspace:
   $$M_\perp = M - \sum_{k=0}^{2} \langle M, b_k\rangle\, b_k \implies \int M_\perp(\lambda)\,I_{\text{D65}}(\lambda)\,\text{CMF}(\lambda)\,d\lambda = 0 \quad (\sim 10^{-15}\text{ FP64!})$$
4. Computes the maximal physical box-constraint scale $\alpha_{\max} = \min_i \begin{cases}(0.98 - R_A[i])/M_\perp[i] & M_\perp[i] > 0 \\ (R_A[i] - 0.02)/(-M_\perp[i]) & M_\perp[i] < 0\end{cases}$ and sets $R_B = R_A + 0.95\,\alpha_{\max}\,M_\perp \in [0.02, 0.98]^{81}$. Under D65, $R_A$ and $R_B$ integrate to identical XYZ (`ΔE2000 < 0.05`); under narrow-band Sodium Vapor or Welsbach Gas Mantle, the orthogonal nullspace perturbation $M_\perp$ is exposed in full (`ΔE2000 = 44.4` and `17.3`)!

```text
SpectralUpliftUniforms — 1,088 Bytes (16-Byte Aligned GPU Dispatch Constant Buffer)
Offset   Size   Field               Layout
-------  -----  ------------------  -------------------------------------------------------------------------
0x000     16 B  meta                uint4(count, seedLutDim(16), polishIters(10), upliftSpace)
0x010     16 B  solverParams        float4(maxCoeffMag(180), tolerance(1e-5), bounceCount, blackbodyKelvin)
0x020     16 B  relightMeta         uint4(illuminantId, dstColorSpace, catMethod, enableFluorescence)
0x030     16 B  uvExcitation        float4(useMonoUv, monoLambdaNm, monoPower, 0)
0x040    512 B  d65Weights32[32]    32 x float4(rgbTargetWeight.xyz, u_i in [-1, 1])
0x240    512 B  cmf32[32]           32 x float4(scaledCie1931Cmf.xyz, lambda_i in [386.25..773.75] nm)
Total = 1,088 B (0x440 — fits comfortably inside Metal 4 KiB setBytes inline constant limit!)
```

#### ARM64 NEON 4-Wide Vectorized Spectral Integration (`integrateD65ToUpliftRgbNeon`)
`SpectralEngineCpu` mirrors `d65Weights32_` into four `alignas(16)` Structure-of-Arrays float buffers (`u32_[32]`, `wR32_[32]`, `wG32_[32]`, `wB32_[32]`). Each of the 8 loop iterations processes 4 wavelengths simultaneously on Apple Silicon NEON pipes:
1. Horner quadratic polynomial: `q = vfmaq_f32(vc2, u, vfmaq_f32(vc1, vc0, u))` (2 FMA ops).
2. Algebraic sigmoid: `r = vfmaq_f32(vHalf, vHalf, vdivq_f32(q, vsqrtq_f32(vfmaq_f32(vOne, q, q))))`.
3. Tri-channel accumulate: `accR/G/B = vfmaq_f32(acc, r, wR/G/B)`, finishing with 3 horizontal `vaddvq_f32` reductions.

---

## 14. Apple Silicon 4K Scope Memory Architecture, Adobe `.cube` Specification & Production Mastering Matrix

### 14.1 Why `(16, 4, 1)` Tile Bursts Hit `480.8 GB/s` (`88%` M5 Max Peak UMA)

Comparing `colorScopesKernel` (`HdrDisplayAndGrading.metal:250-426`) against fused `gradeOdtAndScopesKernel` (`HdrDisplayAndGrading.metal:434-617`) illuminates key Apple Silicon memory-subsystem rules:

| Micro-Architectural Dimension | Standalone `colorScopesKernel` (`~0.17 ms` @ 4K) | Fused `gradeOdtAndScopesKernel` (`0.276 ms` @ 4K = `480.8 GB/s`) |
| --- | --- | --- |
| **Grid & Threadgroup Geometry** | `(256, 34, 1)` TGs × `(64, 1, 1)` (1 row per lane) | `(256, 34, 1)` TGs × **`(16, 4, 1)`** (2D Morton-coalesced tile) |
| **DRAM Traffic @ 4K (`RGBA16F`)** | Read `66.36 MB` (`1×` surface) | Read `66.36 MB` + Write `66.36 MB` (`132.71 MB` = `2×` surfaces) |
| **Why Geometry Differs** | Read-only texture fetches tolerate 1D horizontal row scans cleanly across L1 texture cache (`15 px` per lane $\to$ long horizontal RLE streaks!). | Writing `dstDisplayTex` row-by-row with 64 threads scattered across 64 distinct Y rows triggers **Apple Silicon lossless texture-compression partial-block RMW stalls**. Switching to `(16, 4, 1)` writes full hardware-compressed 2D blocks in lockstep while keeping vertical RLE merging and `4 KiB` column-owned SRAM histograms! |
| **LUT Bandwidth Impact** | None (reads already-graded `displayTex`) | `masterLutTex3D_` (`33³ RGBA16F = 280.8 KiB`) stays **100% resident inside M5 Max L2 cache** after first strip $\to$ `0.0 MB` extra main UMA DRAM traffic! |
| **Atomic Contention Profile** | `4 KiB` threadgroup SRAM (`localLuma/R/G/B[256]`) flushed once per 64-row strip (`<= 34` global atomics per bin); RLE collapses `~8–12×` CIE global atomics; `simd_sum` collapses stats to `1` atomic/strip. | Identical `4 KiB` SRAM + vertical RLE + `simd_sum` stats, achieving **`0.276 ms` total** — virtually identical to standalone `gradeAndOdtCombinedKernel` (`~0.270 ms`), meaning **all three 4K broadcast scopes are effectively FREE (`~6 µs` overhead!)**. |

### 14.2 Adobe `.cube` 3D LUT Parser Grammar & Export Interop (`flowchart LR`)

```mermaid
flowchart LR
    File["Adobe .cube UTF-8 Text (DaVinci Resolve / Baselight / Nuke / generateAdobeCubeLut3DText)"] --> Strip["Strip '#' Comments & Trim CR/LF/Whitespace"]
    Strip --> Dir{"Parse Directive or RGB Triplet"}
    Dir -->|"TITLE"| Title["Capture Quoted Title String"]
    Dir -->|"LUT_1D_SIZE"| Fail1D["Fail Loudly (3D Parser Rejects 1D Shaper LUT)"]
    Dir -->|"LUT_3D_SIZE N"| Dim["Validate 2 <= N <= maxCubeLutDim (Default 256, Config up to 512)"]
    Dir -->|"DOMAIN_MIN / MAX"| Dom["Validate 3 Finite Floats & DOMAIN_MAX > DOMAIN_MIN"]
    Dir -->|"r g b"| Triplet["Append Finite ColorF3 (R Fastest, G Middle, B Slowest)"]
    Triplet --> Count{"rawEntries.size() == N^3?"}
    Count -->|"No"| FailCnt["Fail Loudly (Exact Expected vs Actual Count)"]
    Count -->|"Yes"| Quant["Compute Dynamic [outMin, outRange] -> Pack 6B PackedLutEntry16 (< 7.6e-6 Err)"]
    Quant --> Upload["uploadCubeLut3D(): Expand to RGBA16Unorm MTLTextureType3D (Morton Swizzled)"]
```

### 14.3 Production Mastering Delivery Matrix Across All 6 Display Targets

| Delivery Target | `DisplayTargetId` | Recommended `ToneMapperId` | `sdrRefNits` / `PeakNits` | Working Space | Output Surface / Encoder |
| --- | --- | --- | ---: | --- | --- |
| **MacBook Pro XDR Live Play** | `kDisplayAppleXdrEdr` | `kToneMapperAces2_0` | `100` / `min(100*edr, 1600)` | `ACEScg_AP1` | `CAMetalLayer` (`RGBA16Float`, `wantsExtendedDynamicRangeContent = YES`, `kCGColorSpaceExtendedLinearDisplayP3`) |
| **HDR10 Cinema Master (1k / 4k)** | `kDisplayHdr10PqRec2020` | `kToneMapperAces2_0` | `100` / `1000` or `4000` | `ACEScg_AP1` | 10-bit `BGR10A2` / `RGBA16F` PQ ST-2084 Rec.2020 (HEVC Main10 + SMPTE ST 2086 metadata) |
| **Broadcast Live HDR Feed** | `kDisplayHlgRec2020` | `kToneMapperAces2_0` | `100` / `1000` | `ACEScg_AP1` | 10-bit ARIB STD-B67 / ITU-R BT.2100 HLG Rec.2020 |
| **DCI-P3 Theater DCP** | `kDisplayDciP3Theater` | `kToneMapperAces2_0` / `AgX` | `48` / `48` (`γ = 2.6`) | `ACEScg_AP1` | 12-bit DCI-P3 D63 (`dci_p3_gamma = 2.6`) |
| **Rec.709 Review Movie / H.264** | `kDisplayRec709Bt1886` | `kToneMapperAces2_0` / `AgX` | `100` / `100` (`γ = 2.4, L_b=0.05`) | `ACEScg_AP1` | 8-bit `BGRA` $\to$ `engine::core::MovieColor::write(CVPixelBufferRef)` (NV12 `16..235`) |
| **Asset PBR Albedo Look-Dev** | `kDisplaySrgbIec` / `AppleXdr` | `kToneMapperKhronosPbrNeutral` | `100` / `100` (or live EDR) | `ACEScg_AP1` | Exact `0.18 -> 0.14` neutral mid-grey + analytical false-color IRE inspection |

---

## 15. Class Architecture, Complete Enum/Struct Dictionaries & Zero-Copy Buffer Ownership

### 15.1 Subsystem Class & Dataflow Ownership (`classDiagram`)

```mermaid
classDiagram
    class ColorManagementTable {
        +array~ColorMat3,10~ rgbToXyz
        +array~ColorMat3,10~ xyzToRgb
        +array~ColorF2,10~ whitepoints
        +ColorManagementConfig config
        +rebuild(ColorManagementConfig) void
        +convertMatrix(ColorSpaceId, ColorSpaceId, ChromaticAdaptationMethod) ColorMat3
        +convert(ColorF3, ColorSpaceId, ColorSpaceId) ColorF3
        +convertBatchCpu(span, span, ColorSpaceId, ColorSpaceId, ChromaticAdaptationMethod) void
        +residentBytes() size_t
    }

    class ColorManagementGpuEngine {
        -ColorManagementTable table_
        -id~MTLBuffer~ inBufA_
        -id~MTLBuffer~ inBufB_
        -id~MTLBuffer~ outBuf_
        -uint32_t maxBatch_
        +initialize(id~MTLDevice~, id~MTLLibrary~, ColorManagementConfig, uint32_t) bool
        +ensureBatchCapacity(uint32_t) bool
        +encodeConvertBatch(id~MTLCommandBuffer~, span, ColorSpaceId, ColorSpaceId, ChromaticAdaptationMethod) uint32_t
        +encodePerceptualRoundTrip(id~MTLCommandBuffer~, span, uint32_t) uint32_t
        +encodeDeltaE2000Batch(id~MTLCommandBuffer~, span, span) uint32_t
        +encodeAcesRgcBatch(id~MTLCommandBuffer~, span, bool) uint32_t
        +outputResults(uint32_t) span~ColorF4~
    }

    class SpectralEngineCpu {
        -SpectralEngineConfig cfg_
        -ColorSpaceId upliftSpace_
        -IlluminantSpdTables tables_
        -array~ColorF4,32~ d65Weights32_
        -array~ColorF4,32~ cmf32_
        -vector~SpectrumCoeffs~ seedLut_
        +initialize(SpectralEngineConfig, ColorSpaceId) void
        +rebuildForSpace(ColorSpaceId) void
        +upliftRgb(ColorF3) SpectrumCoeffs
        +upliftBatchCpu(span, span) void
        +integrateD65ToUpliftRgbNeon(SpectrumCoeffs) ColorF3
        +integrateCurve81ToXyz(SpectralCurve81, IlluminantId, float) ColorF3
        +evalMaterialXyz(FluorescentMaterial, uint32_t, IlluminantId, float, bool, bool, float, float) ColorF3
        +illuminantChromaticityXy(IlluminantId, float) ColorF2
        +constructMetamericPair(ColorF3, SpectralCurve81&, SpectralCurve81&) void
        +residentBytes() size_t
    }

    class SpectralEngineGpu {
        -id~MTLBuffer~ spdTableBuf_
        -id~MTLBuffer~ seedLutBuf_
        -id~MTLBuffer~ upliftInBuf_
        -id~MTLBuffer~ upliftOutBuf_
        -id~MTLBuffer~ relightQueryBuf_
        -id~MTLBuffer~ relightOutBuf_
        +initialize(id~MTLDevice~, id~MTLLibrary~, SpectralEngineCpu, uint32_t) bool
        +syncWeights(SpectralEngineCpu) void
        +encodeUpliftBatch(id~MTLCommandBuffer~, span~ColorF4~) uint32_t
        +encodeRelightBatch(id~MTLCommandBuffer~, span~SpectralRelightQuery~) uint32_t
        +upliftResults(uint32_t) span~ColorF4~
        +relightResults(uint32_t) span~ColorF4~
    }

    class AdobeCubeLut3D {
        +string title
        +uint32_t dim
        +ColorF3 domainMin
        +ColorF3 domainMax
        +ColorF3 outMin
        +ColorF3 outRange
        +vector~PackedLutEntry16~ packedEntries
        +valid() bool
        +gpuBufferBytes() size_t
        +sampleCpuTetrahedral(ColorF3) ColorF3
    }

    class HdrMasteringAndScopesEngine {
        -HdrDisplayAndGradingConfig cfg_
        -ColorManagementConfig cmCfg_
        -AdobeCubeLut3D lut_
        -id~MTLTexture~ lutTex3D_
        -id~MTLTexture~ masterLutTex3D_
        -id~MTLBuffer~ lumaWaveformBuf_
        -id~MTLBuffer~ rgbParadeBuf_
        -id~MTLBuffer~ cieScopeBuf_
        -id~MTLBuffer~ scopeStatsBuf_
        +initialize(id~MTLDevice~, id~MTLLibrary~, HdrDisplayAndGradingConfig, ColorManagementConfig) bool
        +uploadCubeLut3D(AdobeCubeLut3D) bool
        +encodeGradeAndOdt(id~MTLCommandBuffer~, id~MTLTexture~, id~MTLTexture~, HdrGradingUniforms) void
        +encodeGradeAndOdtCombined(id~MTLCommandBuffer~, id~MTLTexture~, id~MTLTexture~, HdrGradingUniforms, bool) void
        +encodeColorScopes(id~MTLCommandBuffer~, id~MTLTexture~, HdrGradingUniforms) void
        +encodeFusedGradeOdtAndScopes(id~MTLCommandBuffer~, id~MTLTexture~, id~MTLTexture~, HdrGradingUniforms, bool) void
        +encodeLutTetrahedralBatch(id~MTLCommandBuffer~, span~ColorF4~) uint32_t
        +lumaWaveform() span~uint32_t~
        +rgbParade() span~uint32_t~
        +cieVectorscope() span~uint32_t~
        +scopeSummary() ScopeSummaryStats
    }

    class MovieColor {
        +OSType format
        -size_t width
        -size_t height
        -unique_ptr~uint8_t[]~ pixels
        -vImage_ARGBToYpCbCr conversion
        +MovieColor(size_t, size_t)
        +bgra() uint8_t*
        +rowBytes() size_t
        +write(CVPixelBufferRef) void
    }

    ColorManagementGpuEngine "1" *-- "1" ColorManagementTable : owns
    SpectralEngineGpu ..> SpectralEngineCpu : syncs 16^3 LUT & SPDs
    HdrMasteringAndScopesEngine "1" *-- "0..1" AdobeCubeLut3D : caches CPU copy
    HdrMasteringAndScopesEngine ..> MovieColor : SDR Rec.709 BGRA -> NV12
```

### 15.2 Complete Enumeration & Constant Reference Dictionary (`ColorManagement.h`, `SpectralEngine.h`, `HdrDisplayAndGrading.h`)

| Header | Constant / Enum | Exact Value | Purpose |
| --- | --- | ---: | --- |
| `ColorManagement.h` | `kColorSpaceCount` | `10u` | Total bidirectional cinema & display spaces (`0..9`) |
| `ColorManagement.h` | `kAdaptationNone / Bradford / Cat16` | `0u / 1u / 2u` | Chromatic adaptation cone transforms |
| `ColorManagement.h` | `kWhitepointD65..IlluminantA` | `0u..5u` | `D65, D60, D50, D63, EqualEnergyE, IlluminantA` |
| `ColorManagement.h` | `kJzB / kJzG / kJzD` | `1.15 / 0.66 / -0.56` | Safdar (2017) JzAzBz blue-straightening & lightness constants |
| `ColorManagement.h` | `kJzN / kJzP` | `0.15930176 / 134.034375` | JzAzBz modified PQ exponents (`p = 1.7 * 2523 / 32`) |
| `ColorManagement.h` | `kJzD0` | `1.6295499532821566e-11f` | JzAzBz zero-black offset |
| `ColorManagement.h` | `kCieLabEps / kCieLabKappa` | `216/24389 / 24389/27` | Exact rational CIE 1976 L\*a\*b\* piecewise thresholds |
| `SpectralEngine.h` | `kSpectralMinNm / MaxNm / SpanNm` | `380 / 780 / 400 nm` | Visible spectral integration domain |
| `SpectralEngine.h` | `kSpectralMidNm / HalfSpanNm` | `580 / 200 nm` | Normalized polynomial domain `u = (λ - 580) / 200 ∈ [-1, 1]` |
| `SpectralEngine.h` | `kSpectralBins81 / kSpectralBins32` | `81u / 32u` | 5 nm fine SPD grid & 12.5 nm midpoint quadrature grid |
| `SpectralEngine.h` | `kTabulatedIlluminantCount / kIlluminantCount` | `9u / 10u` | 9 tabulated SPDs (`0..8`) + analytic `PlanckBlackbody` (`9`) |
| `HdrDisplayAndGrading.h` | `kPqM1 / kPqM2` | `0.1593017578125 / 78.84375` | Exact rational SMPTE ST-2084 PQ exponents |
| `HdrDisplayAndGrading.h` | `kPqC1 / kPqC2 / kPqC3` | `0.8359375 / 18.8515625 / 18.6875` | Exact rational ST-2084 PQ constants |
| `HdrDisplayAndGrading.h` | `kPqC2MinusC3` | `21.0 / 128.0` (`0.1640625`) | Exact identity `c2 - c3 == 1 - c1` enabling cancellation-free Horner PQ |
| `HdrDisplayAndGrading.h` | `kHlgA / kHlgB / kHlgC` | `0.17883277 / 0.28466892 / 0.55991073` | Exact ARIB STD-B67 / BT.2100 HLG OETF constants |
| `HdrDisplayAndGrading.h` | `kAcesCctCutLin / kAcesCctCutLog` | `0.0078125 / 0.155251141552511` | Exact AMPAS S-2016-001 ACEScct toe/log breakpoint |
| `HdrDisplayAndGrading.h` | `kAcesCctSlope / kAcesCctIntercept` | `10.5402377416545 / 0.0729055341958355` | Exact ACEScct linear toe slope and intercept |
| `MovieColor.hpp` | `MovieColor::format` | `kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange` | NV12 8-bit 4:2:0 video range (`Y: 16..235`, `CbCr: 16..240`) |

### 15.3 Exact Memory Allocation Lifecycle & Zero-Steady-State-Alloc Guarantee

| Engine / Object | Allocation Timing | Storage Mode | Auto-Growth Trigger | Per-Frame Steady Heap Allocs |
| --- | --- | --- | --- | ---: |
| `ColorManagementTable` | Stack/member (`1,152 B`) | CPU RAM (`alignas(128)`) | Fixed 10 spaces | **0** |
| `ColorManagementGpuEngine` | `initialize()` (`inBufA/B`, `outBuf`) | `MTLResourceStorageModeShared` | `ensureBatchCapacity(needed)` if `needed > maxBatch_` | **0** |
| `SpectralEngineCpu` | `initialize()` / `rebuildForSpace()` | CPU RAM (`48 KiB` `seedLut_`) | Rebuilt only on color-space switch | **0** |
| `SpectralEngineGpu` | `initialize()` (`spdTableBuf_`, `seedLutBuf_`, batch bufs) | `MTLResourceStorageModeShared` | `ensureBatchCapacity(needed)` if `needed > maxBatch_` | **0** |
| `HdrMasteringAndScopesEngine` | `initialize()` (scopes `1.25 MiB`, `masterLutTex3D_` `280.8 KiB`, default `2³` `lutTex3D_`) | Scopes `Shared`; `masterLutTex3D_` `Private`; `lutTex3D_` `Shared` | `uploadCubeLut3D()` allocates exact `d³`; `ensureLutBatchCapacity()` grows batch buffers | **0** |
| `MovieColor` | Constructor (`W × H × 4 B` BGRA staging) | CPU RAM (`unique_ptr<uint8_t[]>`) | Fixed per movie session (`2..8192` even) | **0** |

---

## 16. Production Metal & C++ Reference Snippets: Spectral Relighting, Look Authoring & Live Scope Readback

### 16.1 Complete C++ Authoring Recipe: Uplifting Materials to `SpectrumCoeffs`, Multi-Bounce Relighting & Metamerism Diagnostics

```cpp
using namespace engine::color;

// 1. Initialize SpectralEngineCpu for ACEScg (AP1) asset textures (parallel 18-core 16^3 seed LUT build)
SpectralEngineCpu spectral;
spectral.initialize( specCfg, kColorSpaceAcesCg_Ap1 );

// 2. Uplift a batch of 16,384 material base-color texels on 18 Apple Silicon CPU cores (bitwise 1T == 18T)
std::vector<SpectrumCoeffs> materialSpectra( baseColorsAcesCg.size() );
spectral.upliftBatchCpu( baseColorsAcesCg, materialSpectra );

// 3. Author a fluorescent Victorian lace collar (optical brightener excited by UV/daylight -> 485 nm glow)
FluorescentMaterial laceMat{};
laceMat.baseReflectance = spectral.upliftRgb( makeColorF3( 0.84f, 0.82f, 0.78f ) );
laceMat.quantumYield    = specCfg.defaultFluorescenceQuantumYield; // 0.72
laceMat.exCenterNm      = 395.0f;
laceMat.exSigmaNm       = 14.0f;
laceMat.emCenterNm      = 485.0f;
laceMat.emSigmaNm       = 22.0f;

// 4. Compare 4-bounce spectral bounce under Daylight D65 vs Victorian Welsbach Gas Mantle vs Sodium Vapor
const ColorF3 xyzD65    = spectral.evalMaterialXyz( laceMat, /*bounces=*/4u, kIlluminantCieD65 );
const ColorF3 xyzGas    = spectral.evalMaterialXyz( laceMat, /*bounces=*/4u, kIlluminantGasMantleWelsbach );
const ColorF3 xyzSodium = spectral.evalMaterialXyz( laceMat, /*bounces=*/4u, kIlluminantSodiumVaporLpsHps );

// Convert CIE XYZ to linear ACEScg WITHOUT chromatic adaptation so physical illuminant cast is preserved!
const ColorMat3 xyzToAp1 = colorSpaceXyzToRgbMatrix( kColorSpaceAcesCg_Ap1 );
const ColorF3 bounceD65Ap1    = colorMulMat3Vec( xyzToAp1, xyzD65 );
const ColorF3 bounceGasAp1    = colorMulMat3Vec( xyzToAp1, xyzGas );
const ColorF3 bounceSodiumAp1 = colorMulMat3Vec( xyzToAp1, xyzSodium );

// 5. Measure perceptual DeltaE2000 between two candidate textile dyes under Welsbach Gas Mantle
SpectralCurve81 woolDyeA{}, woolDyeB{};
spectral.constructMetamericPair( makeColorF3( 0.44f, 0.37f, 0.24f ), woolDyeA, woolDyeB );
const ColorF2 wpGas = spectral.illuminantChromaticityXy( kIlluminantGasMantleWelsbach );
const ColorF3 labA  = xyzToCieLab( spectral.integrateCurve81ToXyz( woolDyeA, kIlluminantGasMantleWelsbach ), wpGas );
const ColorF3 labB  = xyzToCieLab( spectral.integrateCurve81ToXyz( woolDyeB, kIlluminantGasMantleWelsbach ), wpGas );
const double deltaE = cieDeltaE2000Double( { labA.x, labA.y, labA.z }, { labB.x, labB.y, labB.z } );
// Expect ~17.3 DeltaE2000 under Welsbach Gas Mantle despite < 0.05 DeltaE2000 under CIE D65!
```

### 16.2 Generating & Exporting Custom Analytic Looks as Standard Adobe `.cube` Files (`DaVinci Resolve / Nuke / Blender` Interop)

```cpp
// Synthesize an exact 33^3 ACEScct cinema look .cube file (warm highlights + subtle teal shadows)
const std::string cubeText = generateAdobeCubeLut3DText(
    33u, "OrraMetal_NocturneGaslight_ACEScct",
    []( ColorF3 acescct ) noexcept -> ColorF3 {
        // Operate smoothly in ACEScct [0..1] log space around 18% grey pivot (0.4135884)
        const float pivot = 0.4135884f;
        const float hiMask = std::clamp( ( acescct.x + acescct.y + acescct.z ) / 3.0f - pivot, 0.0f, 1.0f );
        const float loMask = std::clamp( pivot - ( acescct.x + acescct.y + acescct.z ) / 3.0f, 0.0f, 1.0f );
        return makeColorF3(
            std::clamp( acescct.x + 0.030f * hiMask - 0.022f * loMask, 0.0f, 1.0f ),
            std::clamp( acescct.y + 0.010f * hiMask + 0.008f * loMask, 0.0f, 1.0f ),
            std::clamp( acescct.z - 0.025f * hiMask + 0.028f * loMask, 0.0f, 1.0f ) );
    } );

// Parse back into compact 6B PackedLutEntry16 + upload to GPU Morton-swizzled 3D RGBA16Unorm texture
AdobeCubeLut3D lookLut{};
std::string err;
if ( parseAdobeCubeLut3D( cubeText, lookLut, &err, hdrCfg.maxCubeLutDim ) ) {
    mastering.uploadCubeLut3D( lookLut, &err );
}
```

### 16.3 Zero-Copy Live Scope Readback & Real-Time QA Guardrail Example

```cpp
// Immediately after [cmd waitUntilCompleted] on encodeFusedGradeOdtAndScopes(...):
const ScopeSummaryStats stats = mastering.scopeSummary();
const double totalPx     = std::max( double( stats.totalPixels ), 1.0 );
const double clippedPct  = 100.0 * double( stats.clippedPixels ) / totalPx;
const double oogPct      = 100.0 * double( stats.outOfGamutPixels ) / totalPx;
const double crushedPct  = 100.0 * double( stats.crushedBlackPixels ) / totalPx;

// Zero-copy views into the 1.25 MiB Shared UMA scope histograms:
//   lumaWaveform[row * scopeW + col]               (row 0 = black, row scopeH-1 = peak white)
//   rgbParade[(ch * scopeH + row) * scopeW + col]  (ch 0 = R, 1 = G, 2 = B)
//   cieVectorscope[cy * cieRes + cx]               (cx = x * 1.25, cy = y / 0.90)
const auto waveform = mastering.lumaWaveform();
const auto parade   = mastering.rgbParade();
const auto ciePlot  = mastering.cieVectorscope();
```

### 16.4 End-to-End H.264 Rec.709 Review Plate Capture (`HdrDisplayAndGrading` → `engine::core::MovieColor`)

```objc
// 1. Render scene into 1920x1080 display-coded Rec.709 BT.1886 (or sRGB IEC) texture via HdrMasteringAndScopesEngine
const HdrGradingUniforms uRec709 = buildHdrGradingUniforms(
    hdrCfg, cmCfg, 1920u, 1080u, kColorSpaceAcesCg_Ap1,
    kDisplayRec709Bt1886, kToneMapperAces2_0, /*liveEdrHeadroom=*/1.0f, &activeLut, false );
mastering.encodeGradeAndOdtCombined( cmd, sceneHdrTex, rec709DisplayTex, uRec709, /*rebake=*/true );
// Blit / quantize rec709DisplayTex to 8-bit BGRA staging memory inside MovieColor::bgra()

// 2. Encode directly to VideoToolbox CVPixelBufferRef (NV12 Rec.709 video range 16..235 / 16..240 + exact NCLC tags)
engine::core::MovieColor movieColor( 1920u, 1080u );
// ... copy display-coded BGRA8 bytes into movieColor.bgra() with stride movieColor.rowBytes() ...
movieColor.write( cvPixelBufferRef ); // Throws loudly on layout/format mismatch; stamps ITU-R BT.709 attachments!
```

---

## 17. Color Science Scaling Presets, Calibration Charts & Multi-Team Pipeline Checklists

### 17.1 Recommended Configuration Scaling Tiers Across Hardware Profiles

| Config Knob (3 Color JSONs) | Compact / Handheld (`~0.86 MiB`) | **Default M5 Max Shipped (`1.85 MiB`)** | Broadcast QC Suite (`~4.9 MiB`) | Offline Metrology / Cinema (`~18.6 MiB`) |
| --- | ---: | ---: | ---: | ---: |
| `default_working_space` | `"acescg_ap1"` | **`"acescg_ap1"`** | `"acescg_ap1"` | `"aces2065_1_ap0"` |
| `default_adaptation_method` | `"cat16"` | **`"cat16"`** | `"cat16"` | `"cat16"` / `"bradford"` |
| `seed_lut_dim` (`SpectralEngine`) | `12` (`20.3 KiB`) | **`16` (`48.0 KiB`)** | `24` (`162.0 KiB`) | `32` (`384.0 KiB`) |
| `gpu_polish_iters` (`SpectralEngine`) | `6` | **`10`** | `12` | `16` |
| Creative `.cube` LUT dim | `17³` (`38.4 KiB`) | **`33³` (`280.8 KiB`)** | `65³` (`2.09 MiB`) | `129³` (`16.4 MiB`) |
| `scope_width × scope_height` | `128 × 128` (`256 KiB`) | **`256 × 256` (`1.00 MiB`, SRAM fast)** | `512 × 256` (`2.00 MiB`, SRAM fast!) | `512 × 512` (`4.00 MiB`, global atomics) |
| `cie_scope_resolution` | `128` (`64 KiB`) | **`256` (`256 KiB`)** | `256` (`256 KiB`) | `512` (`1.00 MiB`) |
| `default_tonemapper` | `"aces_2_0"` | **`"aces_2_0"`** | `"aces_2_0"` / `"khronos_pbr_neutral"` | `"aces_2_0"` / `"none"` |

> **Pro Performance Tip for Wide Scope Resolution:** Notice in `HdrDisplayAndGrading.metal:266,453` that the `4 KiB` threadgroup SRAM histogram path is gated strictly on **`scope_height <= 256`** (`useFastSram = (scopeH <= 256u)`), NOT on `scope_width`! Therefore you can double horizontal waveform/parade detail to `scope_width = 512, scope_height = 256` and retain 100% of the zero-contention on-chip SRAM fast path!

### 17.2 Pre-Shipping Color & HDR Mastering QA Checklist

1. **Working-Space Continuity:** Verify all lighting, PBR textures, and sky LUTs arrive in linear `ACEScg (AP1)` (`default_working_space = "acescg_ap1"`) with `enable_aces_rgc_pre_grade = true` so wide spectral emitters (`SodiumVapor`, `MercuryArc`, stained glass) never clip negative channels into harsh neon artifacts.
2. **XDR Headroom Live Polling:** Feed macOS's live `screen.maximumExtendedDynamicRangeColorComponentValue` into `buildHdrGradingUniforms(..., liveEdrHeadroom, ...)` whenever window/display brightness changes, triggering one `~12 µs` `combineMasteringLut3DKernel` rebake (`rebakeMasterLut = true`) so highlight roll-off adapts smoothly from `1.0×` (SDR) up to `16.0×` (`1,600` nits) without hard clipping!
3. **Neutral Look-Dev Gate:** Before approving any character shader or texture change (e.g., Nell's skin, freckles, leather gloves, or hair), inspect under `kToneMapperKhronosPbrNeutral` + `NeutralWhiteFurnace` and confirm zero magenta out-of-gamut pixels under analytical `encodeGradeAndOdt(..., falseColor = true)`.
4. **Comparison Plate Integrity:** For dry Blender-vs-Unreal RGB plate checks, keep `enable_3d_lut = false`, neutral CDL/Log, `exposure_ev = 0.0`, and never double-apply transfer curves before `engine::core::MovieColor::write()`.
5. **Spectral Energy Conservation:** Verify any custom authored `FluorescentMaterial` obeys `quantumYield ∈ [0, 1]` and `emCenterNm > exCenterNm + 5.0 nm`; anti-Stokes excitation (`lam <= exCenterNm + 5.0`) is automatically blocked in `evalSpectralMaterialXyz32()`.


---

## 18. Complete C++ Configuration & Auxiliary Struct Field Dictionaries

Every runtime tunable in the three color subsystems is owned by a strict mirrored config struct (`fromConfig()` + `finishStrict()` rejecting unknown keys, missing keys, wrong `schema_version`, or out-of-range values) alongside host-side utility structs. The dictionaries below document every field verbatim against `Engine/Color/{ColorManagement,SpectralEngine,HdrDisplayAndGrading}.hpp`.

### 18.1 `ColorManagementConfig` (`Engine/Color/ColorManagement.hpp:91-151`)

| C++ Field | C++ Type | C++ Default | Mirrored JSON Key | Strict Validation Range | Runtime Consumer |
| --- | --- | --- | --- | --- | --- |
| `defaultWorkingSpace` | `ColorSpaceId` | `kColorSpaceAcesCg_Ap1` (`1`) | `default_working_space` | 10 enum tokens via `parseColorSpaceId()` | `buildHdrGradingUniforms()` & scene ingest helpers |
| `defaultAdaptationMethod` | `ChromaticAdaptationMethod` | `kAdaptationCat16` (`2`) | `default_adaptation_method` | `"none"`, `"bradford"`, `"cat16"` | `buildColorManagementTable(cfg.defaultAdaptationMethod)` |
| `enableAcesRgc` | `bool` | `true` | `enable_aces_rgc` | Boolean | `toRgcParams().limitPad.w` (`1.0f` or `0.0f`) |
| `rgcThresholdRgb` | `ConfigVec3` | `{0.815, 0.803, 0.880}` | `rgc_threshold_rgb` | `[0.001, 0.9999]` per channel | `toRgcParams().thresholdPower.xyz` (ACES 1.3 Cyan/Magenta/Yellow thresholds) |
| `rgcLimitRgb` | `ConfigVec3` | `{1.147, 1.264, 1.312}` | `rgc_limit_rgb` | `[1.001, 64.0]` per channel | `toRgcParams().limitPad.xyz` (ACES 1.3 distance limits) |
| `rgcPower` | `float` | `1.2f` | `rgc_power` | `[1.001, 16.0]` | `toRgcParams().thresholdPower.w` (compression roll-off exponent $p$) |
| `jzAzBzReferencePeakNits` | `float` | `10000.0f` | `jzazbz_reference_peak_nits` | `[1.0, 1000000.0]` | Packed into `ColorBatchUniforms::whitePoint.z` (see §9.1 **C-D3**) |
| `deltaE2000KL` | `float` | `1.0f` | `delta_e2000_k_l` | `[0.01, 100.0]` | `ColorBatchUniforms::deltaEWeights.x` (CIEDE2000 lightness weight $k_L$) |
| `deltaE2000KC` | `float` | `1.0f` | `delta_e2000_k_c` | `[0.01, 100.0]` | `ColorBatchUniforms::deltaEWeights.y` (CIEDE2000 chroma weight $k_C$) |
| `deltaE2000KH` | `float` | `1.0f` | `delta_e2000_k_h` | `[0.01, 100.0]` | `ColorBatchUniforms::deltaEWeights.z` (CIEDE2000 hue weight $k_H$) |
| `gpuBatchThreadgroupSize` | `uint32_t` | `256u` | `gpu_batch_threadgroup_size` | `[1, 1024]` | Clamped to `pipeline.maxTotalThreadsPerThreadgroup` during 1D batch dispatches |
| `defaultGpuBatchCapacity` | `uint32_t` | `4096u` | `default_gpu_batch_capacity` | `[1, 16777216]` | Initial UMA buffer capacity in `ColorManagementGpu` (auto-grows dynamically on demand) |

### 18.2 `SpectralEngineConfig` (`Engine/Color/SpectralEngine.hpp:76-132`)

| C++ Field | C++ Type | C++ Default | Mirrored JSON Key | Strict Validation Range | Runtime Consumer |
| --- | --- | --- | --- | --- | --- |
| `defaultIlluminant` | `IlluminantId` | `kIlluminantCieD65` (`0`) | `default_illuminant` | 10 enum tokens via `parseIlluminantId()` | Default light SPD for `SpectralEngineCpu` / `SpectralEngineGpu` |
| `defaultUpliftSpace` | `ColorSpaceId` | `kColorSpaceRec709_sRgb` (`0`) | `default_uplift_space` | 10 enum tokens via `parseColorSpaceId()` | Gamut basis used to precompute the `seedLutDim³` Jakob-Hanika seed table |
| `quadratureBins` | `uint32_t` | `32u` | `quadrature_bins` | `[8, 1024]` | Declared quadrature budget (fixed 32-bin runtime loops; see §9.1 **C-D2**) |
| `seedLutDim` | `uint32_t` | `16u` | `seed_lut_dim` | `[2, 256]` | Dimension $D$ of `seedLut_` (`D³ × 12 B`, default `49,152 B` = `48.0 KiB`) |
| `gaussNewtonMaxIters` | `uint32_t` | `16u` | `gauss_newton_max_iters` | `[1, 1024]` | Max damped Gauss-Newton iterations per knot during 18-core NEON seed-LUT bake |
| `gpuPolishIters` | `uint32_t` | `3u` (JSON: **`10`**) | `gpu_polish_iters` | `[0, 256]` | Per-thread polish iterations inside `spectralUpliftBatchKernel` (see §9.1 **C-D1**) |
| `gaussNewtonTolerance` | `float` | `1e-5f` | `gauss_newton_tolerance` | `[1e-8, 1.0]` | Early-exit $\max|\Delta\text{RGB}|$ threshold in CPU & GPU Gauss-Newton polish |
| `maxCoeffMagnitude` | `float` | `180.0f` | `max_coeff_magnitude` | `[1.0, 100000.0]` | Symmetric clamp `[-M, +M]` on quadratic coefficients $(c_0, c_1, c_2)$ for numerical stability |
| `defaultMultiBounceCount` | `uint32_t` | `4u` | `default_multi_bounce_count` | `[1, 1024]` | Default bounce exponent $k$ for `R(λ)^k` spectral multi-bounce chroma evaluation |
| `enableFluorescence` | `bool` | `true` | `enable_fluorescence` | Boolean | Gates UV-to-visible Stokes-shift re-emission terms |
| `defaultFluorescenceQuantumYield` | `float` | `0.72f` | `default_fluorescence_quantum_yield` | `[0.0, 1.0]` | Default quantum efficiency $\eta$ when authoring glowing dyes/ink/reagents |
| `useAllCoresForLutBuild` | `bool` | `true` | `use_all_cores_for_lut_build` | Boolean | Enables 18-core `allCoreTeam().parallelForDeterministic()` for seed-LUT bake (`1T == 18T`) |
| `defaultGpuBatchCapacity` | `uint32_t` | `4096u` | `default_gpu_batch_capacity` | `[1, 16777216]` | Initial UMA buffer capacity in `SpectralEngineGpu` (auto-grows dynamically on demand) |

### 18.3 `HdrDisplayAndGradingConfig` (`Engine/Color/HdrDisplayAndGrading.hpp:94-178`)

| C++ Field | C++ Type | C++ Default | Mirrored JSON Key | Strict Validation Range | Runtime Consumer |
| --- | --- | --- | --- | --- | --- |
| `defaultDisplayTarget` | `DisplayTargetId` | `kDisplayAppleXdrEdr` (`0`) | `default_display_target` | 6 target tokens via `parseDisplayTargetId()` | Target gamut + transfer ODT in `HdrGradingUniforms::flags.y` |
| `defaultToneMapper` | `ToneMapperId` | `kToneMapperAces2_0` (`0`) | `default_tonemapper` | `"aces_2_0"`, `"agx"`, `"khronos_pbr_neutral"`, `"none"` | Cinema tone-mapping curve in `HdrGradingUniforms::flags.z` |
| `sdrReferenceWhiteNits` | `float` | `100.0f` | `sdr_reference_white_nits` | `[1.0, 10000.0]` | Reference diffuse white $L_{\text{white}}$ (`1.0` linear = `100` nits in XDR/PQ/HLG) |
| `xdrPeakNits` | `float` | `1600.0f` | `xdr_peak_nits` | `[100.0, 100000.0]` | Ceiling luminance when `liveEdrHeadroom` reports full MacBook Pro XDR `16.0×` |
| `hdr10MasteringPeakNits` | `float` | `1000.0f` | `hdr10_mastering_peak_nits` | `[100.0, 100000.0]` | Mastering display peak luminance for SMPTE ST-2084 PQ ODT roll-off |
| `hlgSystemPeakNits` | `float` | `1000.0f` | `hlg_system_peak_nits` | `[100.0, 100000.0]` | Reference peak $L_W$ controlling ITU-R BT.2100 HLG OOTF system gamma $\gamma = 1.2 + 0.42\log_{10}(L_W/1000)$ |
| `dciP3Gamma` | `float` | `2.6f` | `dci_p3_gamma` | `[1.0, 6.0]` | Theatrical DCI-P3 (D63) power-law OETF exponent (`1 / 2.6`) |
| `bt1886Gamma` | `float` | `2.4f` | `bt1886_gamma` | `[1.0, 6.0]` | Broadcast Rec.709 reference CRT/OLED power-law exponent |
| `bt1886BlackLevelNits` | `float` | `0.05f` | `bt1886_black_level_nits` | `[0.0, 100.0]` | Normalized black lift $L_B / L_W$ (`0.05 / 100.0 = 0.0005`) in `bt1886Oetf()` |
| `exposureEv` | `float` | `0.0f` | `exposure_ev` | `[-32.0, 32.0]` | Linear gain $2^{\text{exposureEv}}$ applied before ACES 1.3 RGC & grading |
| `cdlSlopeRgb` | `ConfigVec3` | `{1.0, 1.0, 1.0}` | `cdl_slope_rgb` | `[0.0, 64.0]` | ASC-CDL v1.2 Slope $S$ (`out = max(in * S + O, 0)^P`) |
| `cdlOffsetRgb` | `ConfigVec3` | `{0.0, 0.0, 0.0}` | `cdl_offset_rgb` | `[-16.0, 16.0]` | ASC-CDL v1.2 Offset $O$ |
| `cdlPowerRgb` | `ConfigVec3` | `{1.0, 1.0, 1.0}` | `cdl_power_rgb` | `[0.01, 16.0]` | ASC-CDL v1.2 Power $P$ |
| `cdlSaturation` | `float` | `1.0f` | `cdl_saturation` | `[0.0, 16.0]` | ASC-CDL v1.2 Saturation around AP1 luminance (`0.2722287, 0.6740818, 0.0536895`) |
| `logLiftRgb` | `ConfigVec3` | `{0.0, 0.0, 0.0}` | `log_lift_rgb` | `[-8.0, 8.0]` | ACEScct shadow lift pivoted around `0.4135884` (`18%` linear grey) |
| `logGammaRgb` | `ConfigVec3` | `{1.0, 1.0, 1.0}` | `log_gamma_rgb` | `[0.01, 16.0]` | ACEScct midtone power curve (`pivot * (logC / pivot)^(1 / gamma)`) |
| `logGainRgb` | `ConfigVec3` | `{1.0, 1.0, 1.0}` | `log_gain_rgb` | `[0.0, 64.0]` | ACEScct highlight gain around `18%` mid-grey pivot |
| `enableAcesRgcPreGrade` | `bool` | `true` | `enable_aces_rgc_pre_grade` | Boolean | Bit 0 of `flags.w`: applies invertible ACES 1.3 RGC in AP1 prior to grading |
| `enable3DLut` | `bool` | `true` | `enable_3d_lut` | Boolean | Bit 1 of `flags.w`: enables creative Adobe `.cube` 6-tetrahedra 3D LUT |
| `enableFalseColorOverlay` | `bool` | `false` | `enable_false_color_overlay` | Boolean | Bit 2 of `flags.w`: replaces output with IRE/nit exposure & gamut-warning overlay |
| `scopeWidth` | `uint32_t` | `256u` | `scope_width` | `[16, 8192]` | Horizontal resolution of Luma Waveform & RGB Parade histograms |
| `scopeHeight` | `uint32_t` | `256u` | `scope_height` | `[16, 4096]` | Vertical bin count (`<= 256` unlocks the zero-contention 4 KiB threadgroup SRAM fast path!) |
| `cieScopeResolution` | `uint32_t` | `256u` | `cie_scope_resolution` | `[16, 4096]` | Square grid resolution of the CIE 1931 `xy` chromaticity density histogram |
| `outOfGamutTolerance` | `float` | `0.001f` | `out_of_gamut_tolerance` | `[0.0, 10.0]` | Negative-channel margin below `-tol` counted as `outOfGamutPixels` |
| `defaultLutBatchCapacity` | `uint32_t` | `4096u` | `default_lut_batch_capacity` | `[1, 16777216]` | Initial UMA buffer capacity for 1D batch LUT / ODT verification dispatches |
| `maxCubeLutDim` | `uint32_t` | `256u` | `max_cube_lut_dim` | `[2, 512]` | Guardrail upper bound passed to `parseAdobeCubeLut3D()` |

### 18.4 Host Auxiliary Structs (`AdobeCubeLut3D`, `SpectralCurve81`, `FluorescentMaterial`, `ScopeSummaryStats`)

| Struct | Location | Exact Layout / Fields | Ownership & Usage Notes |
| --- | --- | --- | --- |
| **`AdobeCubeLut3D`** | `HdrDisplayAndGrading.hpp:184-210` | `std::string title`, `uint32_t dim`, `ColorF3 domainMin`, `domainMax`, `outMin`, `outRange`, `std::vector<PackedLutEntry16> packedEntries` | Parsed by `parseAdobeCubeLut3D()`; `packedEntries.size() == dim³` (`6 B` per knot = `210.6 KiB` for `33³`). Supports arbitrary negative or HDR `> 1.0` LUT outputs via `(outMin, outRange)` normalization. |
| **`SpectralCurve81`** | `SpectralEngine.hpp:138-140` | `std::array<float, 81> samples` (`324 B`) | Ground-truth 5 nm spectrophotometric reflectance curve across `380..780 nm` used for metamerism proofs, dye measurements, and downsampling to 32-bin quadrature. |
| **`FluorescentMaterial`** | `SpectralEngine.h:71-79` | `SpectrumCoeffs baseReflectance` (`12 B`), `float quantumYield` (`4 B`), `float exCenterNm` (`4 B`), `float exSigmaNm` (`4 B`), `float emCenterNm` (`4 B`), `float emSigmaNm` (`4 B`) (`32 B` total) | Encodes Stokes-shift re-emission: Gaussian UV/violet excitation band `(exCenterNm, exSigmaNm)` absorbs flux and re-emits into visible Gaussian `(emCenterNm, emSigmaNm)` scaled by `quantumYield ∈ [0, 1]`, strictly rejecting anti-Stokes (`lam <= exCenterNm + 5.0 nm`). |
| **`ScopeSummaryStats`** | `HdrDisplayAndGrading.h:76-83` | `uint32_t totalPixels`, `clippedPixels`, `outOfGamutPixels`, `crushedBlackPixels`, `minLumaFixed`, `maxLumaFixed`, `uint32_t pad[2]` (`32 B`) | Written via atomic increments by `colorScopesKernel` / `gradeOdtAndScopesKernel`; zeroed by `colorScopesClearKernel`. Words `0..3` live-updated; words `4..5` reserved (see §9.1 **C-D6**). |

---

## 19. Cinema Tone-Mapper Comparative Matrix, 6-Tetrahedra Partition Table & ACEScct Shaper Bounds

### 19.1 Side-by-Side Technical Comparison of the 4 Built-In Tone Mappers (`HdrDisplayAndGrading.h:586-729`)

| Behavior Axis | **`kToneMapperAces2_0` (Default Cinema)** | **`kToneMapperAgX` (Troy Sobotka Filmic)** | **`kToneMapperKhronosPbrNeutral` (Asset Truth)** | **`kToneMapperNone` (Linear Bypass)** |
| --- | --- | --- | --- | --- |
| **Working Gamut Entry** | `ACEScg (AP1)` linear | `ACEScg (AP1)` → inset matrix (`-10°..+12°` chroma inset) | Target display gamut (e.g., Rec.709 / P3) linear | Target display gamut linear |
| **Mid-Grey Anchor (`0.18`)** | Anchored at `~0.10..0.18` SDR (target-peak adaptive) | Log2 range `[-12.47393, +4.026069]` EV (`0.18` maps to `~0.50` log) | **Exact 1:1 identity** for all channel values $\le 0.80$ (`ks = 0.8 - 0.04`) | Exact 1:1 identity up to display peak |
| **Shadow Toe & Black Floor** | Subtle cinematic shadow contrast toe (preserves dark-room detail) | Smooth 6th-order polynomial S-curve (`agxDefaultContrastApprox`) | Pure linear toe minus `0.04` Fresnel offset (`x - min(x, 0.04)`), **zero toe crush** | Linear to `0.0` |
| **Highlight Desaturation** | Hue-preserving chromaticity roll-off toward D60/D65 white across SDR–HDR (`100..10,000` nits) | Natural filmic inset + outset matrix gently desaturates extreme fire/lasers without neon yellow-green clipping | Analytical hyperbolic compression `1 - (1 - ks)² / (peak + 1 - 2*ks)` + gentle desaturation factor `d = 0.15` | Hard clamp at peak (`1.0` SDR / `peakNits` HDR) |
| **Red / Skin / Fire Hue Stability** | High fidelity; immune to ACES 1.x "yellow-fire / purple-blue" skew when paired with ACES 1.3 RGC | Signature golden-orange fire & cream skin highlights; zero electric cyan/magenta clipping | Mathematically faithful base-color swatch parity for texture/albedo verification | Exact colorimetric identity within `[0, peak]` |
| **HDR Peak Adaptation (`100 → 10,000` nits)** | Native continuous peak-luminance parameterization (`peakNits / sdrWhite`) | Adapted to `peakNits / sdrWhite` headroom | Adapted to `peakNits / sdrWhite` headroom | Scales linear headroom directly |
| **Recommended Studio Use** | **Final game shipping look, films, Yard/City mastering, XDR/HDR10/HLG** | Stylized animation, high-intensity VFX explosions, neon/fire showcases | **Look-dev material inspection, Nell skin/textile Blender-vs-Unreal parity plates, PBR asset QA** | Reference test charts, raw EXR plate inspection, custom external 3D LUT doing its own ODT |

### 19.2 Complete 6-Tetrahedra Barycentric Partition Table (`HdrDisplayAndGrading.h:410-453`)

Unlike trilinear interpolation (8 texture reads, cross-axis color bleeding across the neutral grey diagonal $R = G = B$), OrraMetal partitions every LUT sub-cube $[0,1]^3$ into **6 exact Kuhn tetrahedra** sharing the main diagonal $(0,0,0) \to (1,1,1)$. Every single lookup reads **only 4 vertices** (`c000`, `cA`, `cB`, `c111`) and guarantees **exact neutral-grey spine invariance** (if $f_x = f_y = f_z$, then $c_A$ and $c_B$ terms cancel identically and only $(1-f_x)c_{000} + f_x c_{111}$ survives):

| Tetrahedron Index | Exact Fractional Ordering Condition | Vertex `cA` Offset | Vertex `cB` Offset | Weight `wA` | Weight `wB` | Weight `wC` | Interpolated Output Formula `c000 + wA*(cA-c000) + wB*(cB-cA) + wC*(c111-cB)` |
| :---: | --- | :---: | :---: | :---: | :---: | :---: | --- |
| **T1** | $f_x \ge f_y \ge f_z$ | `(1, 0, 0)` | `(1, 1, 0)` | $f_x$ | $f_y$ | $f_z$ | $(1-f_x)c_{000} + (f_x-f_y)c_{100} + (f_y-f_z)c_{110} + f_z c_{111}$ |
| **T2** | $f_x \ge f_z > f_y$ | `(1, 0, 0)` | `(1, 0, 1)` | $f_x$ | $f_z$ | $f_y$ | $(1-f_x)c_{000} + (f_x-f_z)c_{100} + (f_z-f_y)c_{101} + f_y c_{111}$ |
| **T3** | $f_z > f_x \ge f_y$ | `(0, 0, 1)` | `(1, 0, 1)` | $f_z$ | $f_x$ | $f_y$ | $(1-f_z)c_{000} + (f_z-f_x)c_{001} + (f_x-f_y)c_{101} + f_y c_{111}$ |
| **T4** | $f_z > f_y > f_x$ | `(0, 0, 1)` | `(0, 1, 1)` | $f_z$ | $f_y$ | $f_x$ | $(1-f_z)c_{000} + (f_z-f_y)c_{001} + (f_y-f_x)c_{011} + f_x c_{111}$ |
| **T5** | $f_y \ge f_z > f_x$ | `(0, 1, 0)` | `(0, 1, 1)` | $f_y$ | $f_z$ | $f_x$ | $(1-f_y)c_{000} + (f_y-f_z)c_{010} + (f_z-f_x)c_{011} + f_x c_{111}$ |
| **T6** | $f_y > f_x \ge f_z$ | `(0, 1, 0)` | `(1, 1, 0)` | $f_y$ | $f_x$ | $f_z$ | $(1-f_y)c_{000} + (f_y-f_x)c_{010} + (f_x-f_z)c_{110} + f_z c_{111}$ |

### 19.3 Composite `33³` Mastering LUT ACEScct Shaper Domain Bounds (`HdrDisplayAndGrading.h:286-376`)

Because the live `33³` composite mastering texture (`RGBA16F`, `280.8 KiB`) collapses **Exposure + ACES 1.3 RGC + ASC-CDL + ACEScct Log + Creative `.cube` LUT + Tone Mapper + Display ODT** into a single 4-read tetrahedral lookup during the 4K fused pass, its UV shaper maps scene-linear working RGB onto `[0.0, 1.0]` using AMPAS S-2016-001 ACEScct:

| Scene-Linear Value `x` | ACEScct Value `y` | Normalized Shaper UV `u = (y - 0.0729055) / (1 - 0.0729055)` | `33³` Knot Index `u * 32` | Region & Precision Notes |
| ---: | ---: | ---: | ---: | --- |
| `0.000000` (Black) | `0.0729055` | `0.00000` | `0.00` | Exact knot `0`; linear toe prevents log singularity |
| `0.0078125` (`2⁻⁷` Toe Cut) | `0.1552511` | `0.08882` | `2.84` | Exact $C^1$ join between linear toe (`10.5402377 * x + 0.0729055`) and $\log_2$ curve |
| `0.180000` (`18%` Mid-Grey) | `0.4135884` | `0.36747` | `11.76` | Almost `12` full knots dedicated exclusively to shadows below mid-grey! |
| `1.000000` (Diffuse White) | `0.5547945` | `0.51978` | `16.63` | Mid-grid sweet spot (`~15.4` knots remain above diffuse white for HDR speculars) |
| `16.000000` (`1,600` nits XDR) | `0.7831050` | `0.76604` | `24.51` | `+4` stops above white well inside knot interior |
| `100.000000` (`10,000` nits PQ) | `0.9334385` | `0.92820` | `29.70` | `+6.64` stops above white cleanly resolved |
| **`222.860944` (`2^(17.52-9.72)`)** | **`1.0000000`** | **`1.00000`** | **`32.00`** | Exact upper ceiling (`+7.8` stops above diffuse white / `22,286` nits at `100`-nit white) |

> **Engineering Takeaway:** Whenever a shot contains extreme negative working-space excursion (e.g., wide-gamut laser probes before RGC) or pixel-crisp step discontinuities such as `enableFalseColorOverlay == true`, automatically route through `encodeGradeAndOdt()` (the analytical path) rather than `encodeGradeAndOdtCombined()` (the `33³` composite LUT path).

---

## 20. Drop-In Metal Fragment & Compute Shaders for Custom Look-Dev & Spectral Materials

Because `ColorManagement.h`, `SpectralEngine.h`, and `HdrDisplayAndGrading.h` are pure dual-compiled C++20 / Metal 3.2 headers (`#ifdef __METAL_VERSION__`), any custom OrraMetal material, lighting, or post-process shader can include them directly with zero duplicated math.

### 20.1 In-Shader Oklch Hue-Preserving Albedo Tinting + ACES 1.3 RGC Guard (`Metal 3.2`)

```metal
#include <metal_stdlib>
#include "Engine/Color/ColorManagement.h"
using namespace metal;
using namespace engine::color;

// Perceptually uniform cloth/hair tinting in Oklch (zero hue shift across lightness!),
// returning linear ACEScg safely guarded by ACES 1.3 Reference Gamut Compression.
inline float3 applyPerceptualClothTintAcesCg(
    float3 baseAlbedoAcesCg,
    float  hueShiftRad,
    float  chromaScale,
    float  lightnessOffset,
    AcesRgcParams rgcParams )
{
    // 1. Convert linear ACEScg (AP1 D60) -> linear Rec.709/sRGB (D65 via CAT16) -> Oklab -> Oklch
    const float3 linSrgb = convertColorSpace(
        baseAlbedoAcesCg, kColorSpaceAcesCg_Ap1, kColorSpaceRec709_sRgb, kAdaptationCat16 );
    float3 lch = oklabToOklch( linearSrgbToOklab( linSrgb ) );

    // 2. Apply perceptual edits without blue->purple skew or muddy desaturation
    lch.x = clamp( lch.x + lightnessOffset, 0.0f, 1.0f );
    lch.y = max( 0.0f, lch.y * chromaScale );
    lch.z = lch.z + hueShiftRad;

    // 3. Convert back Oklch -> Oklab -> linear Rec.709/sRGB -> ACEScg (AP1 D60 via CAT16)
    const float3 editedSrgb   = oklabToLinearSrgb( oklchToOklab( lch ) );
    const float3 editedAcesCg = convertColorSpace(
        editedSrgb, kColorSpaceRec709_sRgb, kColorSpaceAcesCg_Ap1, kAdaptationCat16 );

    // 4. Smoothly pull any out-of-AP1 chroma spikes inside gamut with 0.00 in-gamut drift
    return acesRgcForward( editedAcesCg, rgcParams );
}
```

### 20.2 Physically Exact Multi-Bounce Spectral Metal/Silk Shading Under Named Physical SPDs (`Metal 3.2`)

```metal
#include <metal_stdlib>
#include "Engine/Color/SpectralEngine.h"
using namespace metal;
using namespace engine::color;

// Evaluates k-bounce spectral reflectance R(lambda)^k (plus optional UV Stokes-shift fluorescence)
// under any of the 9 tabulated physical illuminant SPDs (e.g., kIlluminantSodiumVaporLpsHps or
// kIlluminantGasMantleWelsbach) or a live Planck blackbody temperature, returning linear ACEScg (AP1).
inline float3 evalSpectralMultiBounceAcesCg(
    FluorescentMaterial            mat,
    uint32_t                       bounceCount,
    uint32_t                       illuminantId,
    float                          planckKelvin,
    bool                           enableFluorescence,
    constant IlluminantSpdTables&  spdTables,
    constant ColorF4*              cmf32 )
{
    // Exact 32-bin quadrature integration: R(lambda)^k * SPD(lambda) + Stokes-shift emission -> CIE XYZ
    const float3 xyz = evalSpectralMaterialXyz32(
        mat, bounceCount, illuminantId, planckKelvin,
        enableFluorescence, /*useMonoUv=*/false, 390.0f, 0.0f,
        spdTables, cmf32 );

    // Chromatically adapt from CIE XYZ (D65 reference) -> linear ACEScg (AP1 D60)
    return convertColorSpace( xyz, kColorSpaceCieXyz, kColorSpaceAcesCg_Ap1, kAdaptationCat16 );
}
```

### 20.3 Direct Hardware-Texture 6-Tetrahedra Look LUT Sampling in Custom Post Passes (`Metal 3.2`)

```metal
#include <metal_stdlib>
#include "Engine/Color/HdrDisplayAndGrading.h"
using namespace metal;
using namespace engine::color;

// Sample a live-baked 33^3 RGBA16F composite mastering texture inside any custom
// fullscreen compute or fragment pass with exact 4-read 6-tetrahedra interpolation.
inline float3 sampleCustomMasteringPass(
    float3 sceneLinearAcesCg,
    texture3d<float, access::read> masterLut33 )
{
    // Exact ACEScct shaper [0.0 .. 222.86 linear] -> [0.0 .. 1.0] UV
    const float3 uv = sceneLinearToMasteringLutUv( sceneLinearAcesCg );
    return sampleLut3DTetrahedralTex(
        masterLut33,
        kMasteringLutDim,        // 33u
        uv,
        float3( 0.0f ),          // domainMin
        float3( 1.0f ),          // domainInvRange
        float3( 0.0f ),          // outMin
        float3( 1.0f ) );        // outRange (already stores final display-coded/XDR-EDR float3)
}
```


---

## 21. Exact Published CIE Primaries, Bradford/CAT16 Matrices, Wyman CMF Lobes & `IlluminantSpdTables` Byte Map

### 21.1 Complete Published CIE 1931 2° Chromaticity Primaries & Standard Whitepoints (`ColorManagement.h:288-392`)

Every `RGB ↔ XYZ` conversion matrix in `ColorManagementTable` is derived analytically at initialization from the exact published CIE 1931 2° chromaticities below (`buildRgbToXyzFromPrimaries()`), guaranteeing bit-identical forward and inverted transforms across CPU and Metal GPU:

| `ColorSpaceId` | Standard / Spec | Red Primary $(x_R, y_R)$ | Green Primary $(x_G, y_G)$ | Blue Primary $(x_B, y_B)$ | Native Whitepoint $(x_W, y_W)$ |
| --- | --- | :---: | :---: | :---: | :---: |
| `kColorSpaceRec709_sRgb` (`0`) | ITU-R BT.709 / IEC 61966-2-1 | `(0.64000, 0.33000)` | `(0.30000, 0.60000)` | `(0.15000, 0.06000)` | **D65** `(0.31270, 0.32900)` |
| `kColorSpaceAcesCg_Ap1` (`1`) | AMPAS S-2014-004 ACEScg | `(0.71300, 0.29300)` | `(0.16500, 0.83000)` | `(0.12800, 0.04400)` | **D60** `(0.32168, 0.33767)` |
| `kColorSpaceAces2065_1_Ap0` (`2`) | SMPTE ST 2065-1 AP0 | `(0.73470, 0.26530)` | `(0.00000, 1.00000)` | `(0.00010, -0.07700)` | **D60** `(0.32168, 0.33767)` |
| `kColorSpaceRec2020` (`3`) | ITU-R BT.2020 | `(0.70800, 0.29200)` | `(0.17000, 0.79700)` | `(0.13100, 0.04600)` | **D65** `(0.31270, 0.32900)` |
| `kColorSpaceDisplayP3_D65` (`4`) | Apple Display P3 | `(0.68000, 0.32000)` | `(0.26500, 0.69000)` | `(0.15000, 0.06000)` | **D65** `(0.31270, 0.32900)` |
| `kColorSpaceDciP3_D63` (`5`) | SMPTE RP 431-2 Theater | `(0.68000, 0.32000)` | `(0.26500, 0.69000)` | `(0.15000, 0.06000)` | **D63** `(0.31400, 0.35100)` |
| `kColorSpaceArriWideGamut4` (`6`) | ARRI Wide Gamut 4 (LogC4) | `(0.73470, 0.26530)` | `(0.14240, 0.85760)` | `(0.09910, -0.03080)` | **D65** `(0.31270, 0.32900)` |
| `kColorSpaceRedWideGamutRgb` (`7`) | RED IPP2 WideGamutRGB | `(0.780308, 0.304253)` | `(0.121595, 1.493994)` | `(0.095612, -0.084589)` | **D65** `(0.31270, 0.32900)` |
| `kColorSpaceProPhotoRgb` (`8`) | ISO 22028-2 ROMM RGB | `(0.73470, 0.26530)` | `(0.15960, 0.84040)` | `(0.03660, 0.00010)` | **D50** `(0.34567, 0.35850)` |
| `kColorSpaceCieXyz` (`9`) | CIE 1931 2° Tristimulus | Identity $I_3$ | Identity $I_3$ | Identity $I_3$ | Reference (`D65` default) |

Additional standard reference whitepoints registered in `standardWhitepointXy()` (`ColorManagement.h:288-305`):
- **CIE Equal-Energy `E` (`kWhitepointEqualEnergyE`):** `(0.3333333, 0.3333333)`
- **CIE Illuminant `A` (`2856 K`, `kWhitepointIlluminantA`):** `(0.44757, 0.40745)`

### 21.2 Exact Bradford & CAT16 Von Kries Cone-Response Matrices (`ColorManagement.h:438-469`)

Chromatic adaptation between distinct whitepoints (e.g., `ACEScg D60 ↔ Display P3 D65`, `ProPhoto D50 ↔ Rec.2020 D65`, `DCI-P3 D63 ↔ D65`) evaluates $\mathbf{M}_{\text{CAT}} = \mathbf{M}_{\text{cone}}^{-1}\,\text{diag}\!\left(\mathbf{LMS}_{\text{dst}} / \mathbf{LMS}_{\text{src}}\right)\mathbf{M}_{\text{cone}}$ using one of the two exact cone-response matrices below:

| Cone-Response Transform | Row 0 ($L$ Cone Weights) | Row 1 ($M$ Cone Weights) | Row 2 ($S$ Cone Weights) | Studio Recommendation |
| --- | --- | --- | --- | --- |
| **`kAdaptationBradford` (`1`)** | `[ +0.8951000, +0.2664000, -0.1614000 ]` | `[ -0.7502000, +1.7135000, +0.0367000 ]` | `[ +0.0389000, -0.0685000, +1.0296000 ]` | Legacy ICC v4 / ACES 1.x / sRGB D50 interoperability |
| **`kAdaptationCat16` (`2`, Default)** | `[ +0.4012880, +0.6501730, -0.0514610 ]` | `[ -0.2502680, +1.2044140, +0.0458540 ]` | `[ -0.0020790, +0.0489520, +0.9531270 ]` | **Default** — CIE CAM16 improved blue-lobe stability under wide-gamut AP0/AP1/AWG4 primaries |

### 21.3 Analytic CIE 1931 2° Color Matching Function Gaussian Fit (`SpectralEngine.h:114-133`)

Both CPU 81-bin quadrature and GPU 32-bin quadrature evaluate the published Wyman, Sloan & Shirley (JCGT 2013) piecewise-asymmetric Gaussian fit to the CIE 1931 2° standard observer across `[380, 780] nm`:

| CMF Channel | Lobe | Peak Weight $a_k$ | Center $\mu_k$ (nm) | Left Slope $\tau_{L,k}$ ($\lambda < \mu_k$) | Right Slope $\tau_{R,k}$ ($\lambda \ge \mu_k$) |
| :---: | :---: | ---: | ---: | ---: | ---: |
| $\bar{x}(\lambda)$ | Lobe 1 (blue-red secondary) | `+0.362` | `442.0` | `0.0624` | `0.0374` |
| $\bar{x}(\lambda)$ | Lobe 2 (primary red) | `+1.056` | `599.8` | `0.0264` | `0.0323` |
| $\bar{x}(\lambda)$ | Lobe 3 (negative cyan notch) | `-0.065` | `501.1` | `0.0490` | `0.0382` |
| $\bar{y}(\lambda)$ | Lobe 1 (primary photopic green) | `+0.821` | `568.8` | `0.0213` | `0.0247` |
| $\bar{y}(\lambda)$ | Lobe 2 (blue-green shoulder) | `+0.286` | `530.9` | `0.0613` | `0.0322` |
| $\bar{z}(\lambda)$ | Lobe 1 (violet peak) | `+1.217` | `437.0` | `0.0845` | `0.0278` |
| $\bar{z}(\lambda)$ | Lobe 2 (blue tail) | `+0.681` | `459.0` | `0.0385` | `0.0725` |

Each channel clamps at `max(raw, 0.0f)` and returns `0.0f` outside `[380, 780] nm`. Under `kIlluminantPlanckBlackbody`, analytic radiation uses exact SI second radiation constant $c_2 = hc/k_B = 1.4387768775 \times 10^7\text{ nm}\cdot\text{K}$ normalized at $\lambda_{\text{ref}} = 560\text{ nm}$ (`spectralPlanckBlackbodyRelative()`, `SpectralEngine.h:139-151`) with clamped $T \in [800, 30000]\text{ K}$.

### 21.4 Exact Byte-Offset Memory Map of `IlluminantSpdTables` (`2,112 B` = `2.06 KiB`) & `SpectralRelightQuery` (`64 B`)

```text
IlluminantSpdTables (exact 2,112 bytes, static_assert == 2112 && < 4096, Engine/Color/SpectralEngine.h:83-91)
+---------------------------------------------------------------------------------------------------+
| Offset    0 .. 1457  (1,458 B) | uint16_t spd81[9][81]     | 9 tabulated SPDs @ 5 nm (380..780nm) |
| Offset 1458 .. 2033  (  576 B) | uint16_t spd32[9][32]     | 9 tabulated SPDs @ 32-bin quadrature |
| Offset 2034 .. 2039  (    6 B) | uint16_t padAlign[3]      | 4-byte float alignment padding       |
| Offset 2040 .. 2075  (   36 B) | float    peakScale81[9]   | Dequantization multiplier / 65535.0f |
| Offset 2076 .. 2111  (   36 B) | float    peakScale32[9]   | Dequantization multiplier / 65535.0f |
+---------------------------------------------------------------------------------------------------+
Total = 2,112 bytes (fits inside 17 Apple Silicon 128 B L1 cache lines for ALL 9 physical light SPDs!)

SpectralRelightQuery (exact 64 bytes, static_assert == 64, Engine/Color/SpectralEngine.h:104-109)
+---------------------------------------------------------------------------------------------------+
| Offset  0 .. 11  (12 B) | SpectrumCoeffs mat.baseReflectance | Jakob-Hanika (c0, c1, c2) u-basis  |
| Offset 12 .. 15  ( 4 B) | float          mat.quantumYield    | Stokes fluorescence yield [0..1]   |
| Offset 16 .. 19  ( 4 B) | float          mat.exCenterNm      | UV excitation center (e.g. 395 nm) |
| Offset 20 .. 23  ( 4 B) | float          mat.exSigmaNm       | UV excitation Gaussian sigma (nm)  |
| Offset 24 .. 27  ( 4 B) | float          mat.emCenterNm      | Visible emission peak (e.g. 485nm) |
| Offset 28 .. 31  ( 4 B) | float          mat.emSigmaNm       | Visible emission Gaussian sigma    |
| Offset 32 .. 47  (16 B) | ColorU4        flags               | {illumId, bounces, dstSpace, fluo} |
| Offset 48 .. 63  (16 B) | ColorF4        extra               | {kelvin, useMonoUv, monoNm, power} |
+---------------------------------------------------------------------------------------------------+
Total = 64 bytes (2 queries packed cleanly per 128 B Apple M5 Max UMA cache line!)
```

### 21.5 Summary of All 10 Physical Illuminants & Their Spectral Signatures (`SpectralEngine.h:45-58`)

| Enum `IlluminantId` | JSON Token | Storage | Dominant Spectral Features & Metamerism Role |
| --- | --- | --- | --- |
| `kIlluminantCieD65` (`0`) | `"cie_d65"` | Tabulated (`spd81/32`) | Standard 6504 K daylight continuum; canonical D65 uplift & metamerism reference white |
| `kIlluminantCieD50` (`1`) | `"cie_d50"` | Tabulated (`spd81/32`) | Horizon / warm 5003 K graphic-arts & print daylight |
| `kIlluminantCieA` (`2`) | `"cie_a"` | Tabulated (`spd81/32`) | Smooth 2856 K tungsten incandescent filament (strong red/IR slope, weak blue) |
| `kIlluminantCieF11` (`3`) | `"cie_f11"` | Tabulated (`spd81/32`) | Narrow tri-band TL84 fluorescent phosphor spikes (`436 / 545 / 611 nm`) |
| `kIlluminantSodiumVaporLpsHps` (`4`) | `"sodium_vapor"` | Tabulated (`spd81/32`) | Extreme `589 nm` Na-D doublet; triggers dramatic physical metamerism (**`ΔE2000 = 44.4`**!) |
| `kIlluminantGasMantleWelsbach` (`5`) | `"gas_mantle"` | Tabulated (`spd81/32`) | Victorian `ThO₂/CeO₂` rare-earth mantle emission; greenish-amber nocturnal metamerism (**`ΔE2000 = 17.3`**!) |
| `kIlluminantMercuryArc` (`6`) | `"mercury_arc"` | Tabulated (`spd81/32`) | Discrete Hg discharge lines (`405 / 436 / 546 / 578 nm`) with deep red deficiency & strong UV pump |
| `kIlluminantWhiteLedPhosphor` (`7`) | `"white_led"` | Tabulated (`spd81/32`) | Sharp `450 nm` InGaN blue pump + broad `565 nm` YAG:Ce yellow phosphor + cyan valley at `480 nm` |
| `kIlluminantCandleFlame` (`8`) | `"candle_flame"` | Tabulated (`spd81/32`) | Warm `1900 K` incandescent soot blackbody + faint `516 nm` $C_2$ Swan emission band |
| `kIlluminantPlanckBlackbody` (`9`) | `"planck_blackbody"` | Analytic `B(λ, T)` | Continuous physical radiator for any `kelvin ∈ [800, 30000] K` normalized to `Y = 1.0` on flat white |
