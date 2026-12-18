# OrraMetal Cinema Lab: Optical Bench, MTF Analyzer, Photochemical Film & Filter Lab, and Fluent CinemaCameraController Manual

> **Scope:** Complete studio-encyclopedic technical reference for OrraMetal's `engine::camera::lab` optical engineering bench, spectral photochemical/matte-box laboratory, and unified cinematographer-native fluent controller:
> - **Optical Bench, Schott/Ohara Sellmeier Catalog, Abeles Multi-Layer Thin-Film Coatings, Vintage Flaws & MTF Lab:** [OpticalBenchAndMtfLab.hpp](../../Camera/CinemaLab/OpticalBenchAndMtfLab.hpp) · [optical_bench_and_mtf_lab_config.json](../../Config/Camera/CinemaLab/optical_bench_and_mtf_lab_config.json)
> - **3-Layer CMY Spectral Emulsion Lab & 28-Filter 32-Band Physical Matte-Box Catalog:** [PhotochemicalFilmAndFilterLab.hpp](../../Camera/CinemaLab/PhotochemicalFilmAndFilterLab.hpp) · [photochemical_film_and_filter_lab_config.json](../../Config/Camera/CinemaLab/photochemical_film_and_filter_lab_config.json)
> - **Unified Zero-Alloc Fluent `CinemaCameraController` & `CinemaCameraBuilder`:** [CinemaCameraController.hpp](../../Camera/CinemaLab/CinemaCameraController.hpp) · [cinema_camera_controller_config.json](../../Config/Camera/CinemaLab/cinema_camera_controller_config.json)
> - **Target Runtime GPU Optics ABI:** [CameraOptics.h](../../Camera/CameraOptics.h) (`512 B` `CameraOpticsUniforms`, `64 B` `CameraOpticsBlurUniforms`, `32 B` `CameraOpticsPrefilterUniforms`)
> - **Curated CinemaLab Preset Stack:** `Engine/Presets/Subsystems/CinemaLab/{OpticalBench_VintageDecentered, FilmLab_Technicolor_WetGate, Controller_AutoND_AperturePriority, Controller_CombatCrisp_1over500}/`
> - **Verification & Telemetry Suite:** [CinemaLabAndControllerTest.cpp](../../../tests/CinemaLabAndControllerTest.cpp) (all 5 suites passing: **`0` heap allocations** and **`< 2.0 us/frame`** over 20,000 hot-loop iterations on Apple Silicon).
> - **Companion Manuals:** [Cinema Camera Optics & Film](CinemaCameraOpticsAndFilm.md) · [Cinema Frontier: Multi-Element Optics, Sensor, Print & Rigs](CinemaFrontierLensSensorPrintAndRigs.md) · [Tracks, Smart Follow & One-Shot Director](TracksSmartFollowAndOneShotDirector.md) · [StageCraft, Gaffer Haze & Corneal Optics](../Render/StageCraftGafferHazeAndCornealOptics.md)

---

## Table of Contents

1. [Executive Overview, Cinematographer-First Philosophy & Roofline Comparison vs. UE 5.9](#1-executive-overview-cinematographer-first-philosophy--roofline-comparison-vs-ue-59)
2. [`OpticalBenchAndMtfLab`: Schott/Ohara Sellmeier Catalog, Abeles Thin-Film Solver, Vintage Flaws & 3D Skew-Ray MTF Lab](#2-opticalbenchandmtflab-schottohara-sellmeier-catalog-abeles-thin-film-solver-vintage-flaws--3d-skew-ray-mtf-lab)
3. [`PhotochemicalFilmAndFilterLab`: 3-Layer Spectral CMY Dye Emulsions & 28-Glass 32-Band Matte-Box Catalog](#3-photochemicalfilmandfilterlab-3-layer-spectral-cmy-dye-emulsions--28-glass-32-band-matte-box-catalog)
4. [`CinemaCameraController` & `CinemaCameraBuilder`: Fluent Verbs, AutoND Exposure Triangle, Dolly-Zoom & Shot Transitions](#4-cinemacameracontroller--cinemacamerabuilder-fluent-verbs-autond-exposure-triangle-dolly-zoom--shot-transitions)
5. [Exact CPU/GPU ABI Byte-Offset Maps, Compilation Contracts & Metal Binding Hygiene](#5-exact-cpugpu-abi-byte-offset-maps-compilation-contracts--metal-binding-hygiene)
6. [Complete Annotated JSON Configuration Reference, Upward Overrides & 4 Curated Presets](#6-complete-annotated-json-configuration-reference-upward-overrides--4-curated-presets)
7. [Compilable End-to-End C++20 Production Cookbooks](#7-compilable-end-to-end-c20-production-cookbooks)
8. [Optical & Photometric Equations, Test Invariant Matrix & Troubleshooting Runbook](#8-optical--photometric-equations-test-invariant-matrix--troubleshooting-runbook)
9. [Surface-by-Surface Bench Prescriptions, 3×3 Emulsion DIR Matrices & Detailed Filter Telemetry](#9-surface-by-surface-bench-prescriptions-33-emulsion-dir-matrices--detailed-filter-telemetry)
10. [Worked Lab Derivations & Numerical Calibration Tables](#10-worked-lab-derivations--numerical-calibration-tables)
11. [CPU Struct Memory Footprints, Emulsion Compilation Mapping & Zero-Alloc Contract](#11-cpu-struct-memory-footprints-emulsion-compilation-mapping--zero-alloc-contract)
12. [Complete Curated Preset Recipes, Overlay Audit Rules & Cross-Subsystem Composition](#12-complete-curated-preset-recipes-overlay-audit-rules--cross-subsystem-composition)
13. [Field-by-Field Struct API Reference & Optical Bench Diagnostic Interpretation Guide](#13-field-by-field-struct-api-reference--optical-bench-diagnostic-interpretation-guide)

---

## 1. Executive Overview, Cinematographer-First Philosophy & Roofline Comparison vs. UE 5.9

### 1.1 Bridging Optical Laboratory Physics and Effortless Set-Ready Ergonomics

Real motion-picture camera departments operate across two distinct domains that most real-time engines fail to unify:

1. **The Optical & Photochemical Lab (Offline / On-Demand Characterization):** Lens technicians test glass elements on an optical bench — measuring Schott/Ohara refractive dispersion, multi-layer anti-reflective coating reflectance curves, longitudinal spherical aberration (LSA), longitudinal chromatic aberration (LoCA), off-axis coma asymmetry from element decentering, and sagittal/tangential Modulation Transfer Function (MTF) at `10 / 30 / 50 / 100 lp/mm`. Film lab colorists calibrate 3-layer silver-halide spectral sensitivities, CMY subtractive dye absorption spectra, DIR dye-coupler matrices, ECN-2/C-41/E-6/Technicolor bath chemistry, bleach-bypass silver retention, wet-gate immersion, and measured 32-band matte-box glass filters (Didymium red-enhancers, Black vs. White Pro-Mist diffusion, cross-polarizers, diopters, prisms).
2. **The Production Camera Operator Floor (Zero-Alloc Real-Time Control):** On set, a Director of Photography does not juggle raw shader uniforms or disconnected post-process volumes. They speak in **cinematographer verbs**: *"1/48s at 24 fps (`180°`), Aperture-Priority Auto-ND, pull smoothly from `T/4.0` to `T/1.4` over 1.0 s without shifting scene exposure by a thousandth of a stop, mount Black Pro-Mist 1/4 + Didymium, execute a 35→105 mm Hitchcock dolly-zoom keeping the hero locked at identical angular screen height, and cross-fade to our saved `CloseUp` bookmark."*

`engine::camera::lab` connects both worlds cleanly with **strict zero-allocation compilation**:
- **Lab tier (`OpticalBenchAnalyzer`, `FilmEmulsionLab`, `PhysicalFilterCatalog`):** Performs full 64-bit IEEE double-precision 3D skew-ray tracing, complex-valued Abeles $2 \times 2$ thin-film interference matrices, 32-band Beer-Lambert CMY spectral integration (`380–780 nm`), and DFT MTF computation, then **exports** compact POD profiles (`PhysicalLensState`, `OpticalFilterStack`, `FilmStockState`).
- **Controller tier (`CinemaCameraController`, `CinemaCameraBuilder`):** Wraps those compiled POD profiles plus `AutofocusPuller`, NEON `AutoExposureMeter`, fixed-capacity `PhysicalFilterTray`, electronic variable ND (`eND`), smooth log₂ aperture pulls, rotary shutter pulls, focus-breathing-compensated dolly-zoom, and 16 zero-alloc named shot bookmarks (`SavedShot`) — executing `step()` + `buildGpuOpticsPacket()` in **`< 2.0 µs/frame`** with **exact `0` heap allocations** verified across 20,000 continuous frames!

### 1.2 Opt-In Composition & Footprint Scorecard vs. Unreal Engine 5.9

| Capability / Metric | OrraMetal `CinemaLab` (`engine::camera::lab`) | Unreal Engine 5.9 (`UCineCameraComponent` + Sequencer + PostProcessVolume) | Engineering Advantage |
| --- | --- | --- | --- |
| **Per-Frame Controller + GPU Packet CPU Time** | **`< 2.0 µs/frame`** verified over 20,000 iterations (`CinemaLabAndControllerTest.cpp` `4e`) | ~40–120 µs across Blueprint/C++ camera modifiers, post-process blending & scene-view proxies | **20×–60× lower CPU overhead** |
| **Steady-State Heap Allocations** | **`0` bytes/frame** (all verbs, `step()`, `saveShot()`, `transitionToShot()`, `buildGpuOpticsPacket()`) | Dynamic modifier arrays, `FPostProcessSettings` merges & GC pressure | Hard real-time 120 Hz safe |
| **GPU Packet Uniform ABI** | **`512 B`** `CameraOpticsUniforms` + `64 B` blur + `32 B` prefilter (targets `6.08 MiB` 4K `CameraOpticsPipeline`) | Scattered multi-KiB post-process uniform blocks (`~160 MiB` 4K RTs) | **26.3× less 4K GPU VRAM** |
| **Optical Bench & MTF Lab** | Built-in 10-glass Schott/Ohara Sellmeier catalog + arbitrary custom glasses, Abeles $N$-layer thin-film solver, 3D skew-ray spot diagrams & 10/30/50/100 lp/mm MTF | None (requires external Zemax/Code V authoring) | End-to-end physical lens calibration |
| **Electronic Variable ND (eND) Triangle Lock** | Built-in `AperturePriority_AutoND` & `ShutterPriority_AutoND` holding `EV100` & GPU `exposureGain` invariant to **`< 10⁻⁴`** during live T-stop pulls | Manual exposure-compensation scripting; no native electronic ND filter stage | Authentic ARRI/VENICE cinema workflow |
| **Hitchcock / Vertigo Dolly-Zoom** | Single-verb `dollyZoom()` solving focus-breathing-exact framing invariant to **`< 0.1%`** angular height error | Manual Sequencer focal + transform curves (easily drifts with focus breathing) | Mathematically exact constant framing |
| **Custom Glass & Emulsion Limits** | **Zero arbitrary hard caps** (`OpticalGlassCatalog::registerCustomGlass`, `FilmEmulsionLab::createCustomEmulsion`) | Fixed dropdown enums | Unbounded lab extensibility |

---

### 1.3 Cinematography Lab Decision Tree (`flowchart TD`)

```mermaid
flowchart TD
    Start["CinemaLab Workflow Entry"] --> TaskQ{"Primary Engineering or\nCinematography Task?"}

    TaskQ -- "Design & Measure Physical Glass" --> Bench["OpticalBenchAnalyzer\n(OpticalBenchAndMtfLab.hpp)"]
    TaskQ -- "Calibrate Film Emulsion &\n32-Band Matte-Box Glass" --> Lab["FilmEmulsionLab & PhysicalFilterTray\n(PhotochemicalFilmAndFilterLab.hpp)"]
    TaskQ -- "Real-Time Camera Control,\nShutter/ND/Dolly-Zoom & Shots" --> Ctrl["CinemaCameraBuilder -> CinemaCameraController\n(CinemaCameraController.hpp)"]

    Bench --> GlassQ{"Target Optical Architecture?"}
    GlassQ -- "Single-Element Reference" --> BSing["makeCrownSinglet()\nHigh LSA + High LoCA"]
    GlassQ -- "Primary Color-Corrected" --> BDbl["makeAchromaticDoublet()\nN-BK7 + N-SF11 (> 4x LoCA cut)"]
    GlassQ -- "Cinema Spherical Prime" --> BDG["makeDoubleGauss50mm()\n6-Elem / 4-Group Cinema Prime"]
    GlassQ -- "Swirly Vintage Portrait" --> BPetz["makePetzval85mm()\nStrong Field Curvature Swirl"]
    GlassQ -- "2x Anamorphic Scope" --> BAnam["makeAnamorphic40mm()\nToroidal X vs Y Focal Power"]

    BSing --> ExportL["analyze() -> OpticalBenchReport\n-> applyOpticalBenchProfile()"]
    BDbl --> ExportL
    BDG --> ExportL
    BPetz --> ExportL
    BAnam --> ExportL

    Lab --> ChemQ{"Photochemical Process?"}
    ChemQ -- "ECN-2 Cinema Negative" --> C1["KodakVision3_500T_5219 / 250D_5207"]
    ChemQ -- "C-41 Portrait Negative" --> C2["KodakPortra_400_C41"]
    ChemQ -- "E-6 Slide Reversal" --> C3["FujiVelvia_50_E6 / Ektachrome_100D_E6"]
    ChemQ -- "Imbibition Dye-Transfer" --> C4["Technicolor_3Strip_IV + Wet-Gate"]
    ChemQ -- "Silver-Gelatin B&W" --> C5["KodakDoubleX_5222 / IlfordHP5_Plus_400"]

    C1 --> FiltQ{"Matte-Box Diffusion / Spectral Glass?"}
    C2 --> FiltQ
    C3 --> FiltQ
    C4 --> FiltQ
    C5 --> FiltQ
    FiltQ -- "Preserve Deep Blacks" --> FBpm["BlackProMist (1/8..1) / ClassicSoft / Satin"]
    FiltQ -- "Dreamy Lifted Veil" --> FWpm["WhiteProMist (1/4, 1/2) / Pearlescent / Glimmerglass"]
    FiltQ -- "Spectral / Technical" --> FSpec["Didymium 585nm Notch / CrossPolarizer /\nIR 720/850 / UV 365 / Diopter / Prism"]

    Ctrl --> ExpQ{"Exposure Triangle Lock Mode?"}
    ExpQ -- "Live T-Stop Pulls, Fixed EV100" --> M1["AperturePriority_AutoND\n(ARRI/VENICE Internal eND 0..10 stops)"]
    ExpQ -- "Low-Light T-Stop Pulls" --> M2["AperturePriority_AutoISO\n(Auto ISO within min/maxAutoIso)"]
    ExpQ -- "High-Speed Action Shutter (1/500s)" --> M3["ShutterPriority_AutoND\n(Holds EV100 as shutter ramps)"]
    ExpQ -- "Dynamic Exterior/Interior Metering" --> M4["AutoMeteredEV\n(NEON AutoExposureMeter + Base ISO + eND)"]
    ExpQ -- "Direct Stage Lighting Lock" --> M5["FullManual\n(Independent T-Stop, Shutter, ISO, ND)"]
```

---

### 1.4 `CinemaCameraController` Runtime Mode & Priority State Machine (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> BuilderConfig: "CinemaCameraBuilder() / applyConfig()\n(FullManual staging during build)"
    BuilderConfig --> SteadyInteractive: "build() -> lockExposureNow()\n(Activates desired ExposureTriangleMode)"

    state "Active Per-Frame step(dtSec, meteredLuma)" as SteadyInteractive {
        [*] --> PriorityCheck
        PriorityCheck --> ShotTransition: "shotTransitionActive_ == true\n(Highest Priority: C2 quintic blend\npose + lens + filterStack + film + eND)"
        PriorityCheck --> DollyZoomMove: "dollyZoomActive_ == true\n(Log2 focal ramp + 4-iter breathing-exact\ndistance solve + locked subject focus)"
        PriorityCheck --> StandardRigOps: "Normal Interactive / Sequenced Frame"

        state StandardRigOps {
            [*] --> ZoomAndFocus
            ZoomAndFocus: "lens_.stepZoom(dtSec) +\nautofocus_.step(dtSec) if AF != Manual"
            ZoomAndFocus --> ApertureShutterPulls
            ApertureShutterPulls: "Optional log2 T-stop ramp (aperturePullActive_)\nOptional rotary shutter ramp (shutterPullActive_)"
            ApertureShutterPulls --> ExposureSolve
            ExposureSolve: "AutoMeteredEV meter step (if enabled)\n-> rebalanceExposureTriangle()\n-> syncPoseLens()"
        }

        ShotTransition --> ApplySavedTarget: "u >= 1.0 -> applySavedShot(dst)"
        DollyZoomMove --> StandardRigOps: "u >= 1.0 -> dollyZoomActive_ = false"
    }

    SteadyInteractive --> GpuPacketCompiled: "buildGpuOpticsPacket(w, h, ctx)\n(Fuses matte-box + internal eND -> 512 B ABI)"
    SteadyInteractive --> DirectorSynced: "syncToDirector(director, layer)"
    GpuPacketCompiled --> SteadyInteractive: "Next Frame (0 Heap Allocs)"
```

---

### 1.5 End-to-End Lab Compilation Pipeline & Sequence Timeline (`flowchart LR` & `sequenceDiagram`)

```mermaid
flowchart LR
    subgraph OfflineLab["Lab Characterization Tier (Offline / On-Demand)"]
        GLASS["OpticalGlassCatalog\n(10 Schott/Ohara/Crystal +\nCustom Sellmeier)"]
        COAT["CoatingStack\n(Abeles 2x2 N-Layer TE/TM)"]
        DESIGN["BenchLensDesign\n+ LensCharacterFlaws"]
        BENCH["OpticalBenchAnalyzer\n3D Skew-Ray Trace ->\nSpot Diagram & DFT MTF"]
        EMUL["FilmEmulsionLab\n(8 Stocks + Custom\n32-Band CMY Spectral)"]
        FCAT["PhysicalFilterCatalog\n(28 Measured 32-Band\nDiffusion & Spectral Glasses)"]
    end

    subgraph RuntimeCtrl["Zero-Alloc Runtime Tier (< 2 us/frame, 0 Heap Allocs)"]
        TRAY["PhysicalFilterTray\n(kMaxOpticalFilters slots)\ncompile() -> CompiledFilterTray"]
        CTRL["CinemaCameraController\nPhysicalLensState + AF + NEON AE +\neND Triangle Lock + 16 SavedShots"]
    end

    subgraph EngineOut["Engine Execution Targets"]
        DIR["CameraDirector\n(Multi-Layer Priority Blender)"]
        PKT["CameraOpticsGpuPacket\n(512 B Uniforms -> 4K Metal Pipeline)"]
    end

    GLASS --> BENCH
    COAT --> BENCH
    DESIGN --> BENCH
    BENCH -->|"exportPhysicalLensState()\n+ BokehProfileSummary"| CTRL
    EMUL -->|"compileToFilmStockState()\n(FilmStockState 52 B)"| CTRL
    FCAT --> TRAY
    TRAY -->|"OpticalFilterStack (264 B)\n+ totalStopLoss"| CTRL
    CTRL -->|"syncToDirector()"| DIR
    CTRL -->|"buildGpuOpticsPacket()"| PKT
```

```mermaid
sequenceDiagram
    autonumber
    participant App as "Application / Look-Dev Setup"
    participant Bench as "OpticalBenchAnalyzer"
    participant Lab as "FilmEmulsionLab & PhysicalFilterCatalog"
    participant Ctrl as "CinemaCameraController (0 Allocs)"
    participant Dir as "CameraDirector / Metal Pipeline"

    App->>Bench: analyze(BenchLensDesign + LensCharacterFlaws)
    Bench-->>App: OpticalBenchReport (EFL, LoCA, LSA, RMS spot, MTF 10/30/50/100, BokehProfileSummary)
    App->>Ctrl: CinemaCameraBuilder().fromOpticalBench(rep, design).mountFilter(...).emulsion(...).build()
    Ctrl->>Lab: compile PhysicalFilterTray -> OpticalFilterStack & compile Emulsion -> FilmStockState
    Ctrl->>Ctrl: lockExposureNow() (anchors lockedTargetEv100_)
    loop Every Frame @ 60/120 Hz (0 Heap Allocs, < 2 us)
        App->>Ctrl: optional verbs: pullApertureTStop() / rackFocusTo() / dollyZoom() / transitionToShot()
        App->>Ctrl: stepWithLumaGrid(dt, lumaGrid, 64, 36) or step(dt)
        Ctrl->>Ctrl: advance pulls/AF/dollyZoom -> rebalanceExposureTriangle() (adjusts eND or ISO)
        App->>Ctrl: buildGpuOpticsPacket(3840, 2160, ctx)
        Ctrl-->>Dir: 512 B CameraOpticsUniforms (matte-box ND + internal eND fused!)
    end
```

---

### 1.6 `engine::camera::lab` Complete Class Architecture (`classDiagram`)

```mermaid
classDiagram
    class OpticalGlassCatalog {
        +defaultCatalog() OpticalGlassCatalog
        +registerCustomGlass(OpticalGlassData) uint32_t
        +refractiveIndex(handle, wavelengthNm) double
        +abbeNumberVd(handle) double
        +findByName(name) int32_t
    }

    class CoatingStack {
        +addLayer(CoatingLayer) void
        +addQuarterWave(mat, designLambdaNm, mult) void
        +evaluate(nInc, nSub, wavelengthNm, angleRad) CoatingEvalResult
        +spectralReflectionTintRgb(substrate, angleRad) simd_float3
        +preset(CoatingPresetId, designLambdaNm) CoatingStack
    }

    class OpticalBenchAnalyzer {
        +traceSkewRay(design, catalog, origin, dir, lambdaNm, outZ) Ray3d
        +analyze(design, catalog) OpticalBenchReport
        +exportPhysicalLensState(rep, design, catalog) PhysicalLensState
    }

    class FilmEmulsionLab {
        +defaultLab() FilmEmulsionLab
        +createCustomEmulsion(PhotochemicalEmulsion) uint32_t
        +evaluateSpectralFilmRgb(linearRgb, em, overrides) EmulsionEvaluationResult
        +compileToFilmStockState(em, sensor, activeIso, blendWeight) FilmStockState
    }

    class PhysicalFilterCatalog {
        +defaultCatalog() PhysicalFilterCatalog
        +get(PhysicalFilterId) PhysicalFilterSpec
    }

    class PhysicalFilterTray {
        +mount(PhysicalFilterId, strength, param0, param1) bool
        +clear() void
        +compile(catalog) CompiledFilterTray
    }

    class CinemaCameraController {
        +applyConfig(CinemaCameraControllerConfig) void
        +setExposureMode(mode, lockCurrent) CinemaCameraController
        +pullApertureTStop(targetTStop, durationSec) CinemaCameraController
        +snapShutterFraction(num, den) CinemaCameraController
        +pullShutterAngleDeg(targetDeg, durationSec) CinemaCameraController
        +focusOnWorldPoint(worldPosCm, mode) CinemaCameraController
        +focusAtHyperfocal() CinemaCameraController
        +rackFocusTo(targetDistM, durationSec) CinemaCameraController
        +dollyZoom(subjectCm, fromMm, toMm, durSec) CinemaCameraController
        +saveShot(name) bool
        +transitionToShot(name, durationSec) bool
        +step(dtSec, meteredLuma) CameraPose
        +stepWithLumaGrid(dtSec, grid, w, h) CameraPose
        +syncToDirector(director, layer) void
        +buildGpuOpticsPacket(w, h, ctx) CameraOpticsGpuPacket
    }

    class CinemaCameraBuilder {
        +fromConfig(CinemaCameraControllerConfig) CinemaCameraBuilder
        +fromOpticalBench(rep, design, catalog) CinemaCameraBuilder
        +mountFilter(id, strength, p0, p1) CinemaCameraBuilder
        +emulsion(id, pushPull, bleach, wetGate, blend) CinemaCameraBuilder
        +build() CinemaCameraController
    }

    OpticalBenchAnalyzer ..> OpticalGlassCatalog : "queries n(lambda)"
    OpticalBenchAnalyzer ..> CoatingStack : "evaluates R/T(theta, lambda)"
    PhysicalFilterTray ..> PhysicalFilterCatalog : "compiles 32-band tray"
    CinemaCameraController *-- PhysicalFilterTray
    CinemaCameraController ..> FilmEmulsionLab : "compiles FilmStockState"
    CinemaCameraController ..> OpticalBenchAnalyzer : "applyOpticalBenchProfile()"
    CinemaCameraBuilder ..> CinemaCameraController : "fluent builder"
```

---

## 2. `OpticalBenchAndMtfLab`: Schott/Ohara Sellmeier Catalog, Abeles Thin-Film Solver, Vintage Flaws & 3D Skew-Ray MTF Lab

**Source File:** [OpticalBenchAndMtfLab.hpp](../../Camera/CinemaLab/OpticalBenchAndMtfLab.hpp)

### 2.1 Optical Bench Sign Conventions & Fraunhofer Reference Lines

- **Coordinate System:** Millimetres ($\text{mm}$), $+Z$ optical axis pointing from object ($z = -\infty$) through lens vertices toward the image sensor ($+Z$).
- **Curvature Sign:** $R > 0$ places the center of curvature to the right ($+Z$, convex facing incoming light); $R < 0$ places center of curvature to the left ($-Z$); $R = 0$ is planar.
- **Fraunhofer Wavelengths:**
  - `kFraunhoferG_Nm = 435.8343` ($g$-line, violet mercury — used for apochromatic partial dispersion $P_{g,F}$)
  - `kFraunhoferF_Nm = 486.1327` ($F$-line, blue hydrogen)
  - `kDesignGreenNm = 550.0` (Design photopic green reference)
  - `kFraunhoferD_Nm = 587.5618` ($d$-line, yellow helium)
  - `kFraunhoferC_Nm = 656.2725` ($C$-line, red hydrogen)
- **Reporting Units:** Spot radii in micrometres ($\mu\text{m}$); spatial frequency MTF in line pairs per millimetre ($\text{lp/mm}$).

### 2.2 Complete 10-Glass Built-In Schott / Ohara / Crystal Catalog (`OpticalGlassCatalog`)

`OpticalGlassData` implements the exact 6-coefficient Sellmeier formula in double precision:

$$n^2(\lambda) = 1 + \frac{B_1 \lambda^2}{\lambda^2 - C_1} + \frac{B_2 \lambda^2}{\lambda^2 - C_2} + \frac{B_3 \lambda^2}{\lambda^2 - C_3}$$

along with exact Abbe dispersion number $V_d = \dfrac{n_d - 1}{n_F - n_C}$ (`abbeNumberVd()`) and relative partial dispersion $P_{g,F} = \dfrac{n_g - n_F}{n_F - n_C}$ (`partialDispersionPgF()`) for apochromatic lens design.

| `GlassId` | Name | Manufacturer | $B_1, B_2, B_3$ | $C_1, C_2, C_3$ ($\mu\text{m}^2$) | Approx. $n_d$ | Approx. $V_d$ | $T_{10\text{mm}}$ | Density ($\text{g/cm}^3$) |
| ---: | --- | --- | --- | --- | ---: | ---: | ---: | ---: |
| `0` | `Air` | Ambient | `0, 0, 0` | `0, 0, 0` | `1.0000` | `0.00` | `1.0000` | `0.0012` |
| `1` | `N_BK7` | Schott | `1.03961212, 0.231792344, 1.01046945` | `0.00600069867, 0.0200179144, 103.560653` | `1.5168` | `64.17` | `0.9990` | `2.51` |
| `2` | `N_SF11` | Schott | `1.73759695, 0.313747346, 1.89878101` | `0.0131887070, 0.0623068142, 155.236290` | `1.7847` | `25.68` | `0.9960` | `3.22` |
| `3` | `N_LAF2` | Schott | `1.80984227, 0.15729555, 1.0930037` | `0.0101711622, 0.0442431765, 100.687748` | `1.7440` | `44.85` | `0.9950` | `4.30` |
| `4` | `N_SK16` | Schott | `1.34317774, 0.241144399, 0.994317969` | `0.00704687339, 0.0229005000, 92.7508526` | `1.6204` | `60.32` | `0.9980` | `3.58` |
| `5` | `N_FK51A_ED` | Schott | `0.971247817, 0.216901417, 0.904651666` | `0.00472301995, 0.0153575612, 168.681330` | `1.4866` | `84.47` | `0.9990` | `3.68` |
| `6` | `CaF2_Fluorite` | Crystal | `0.5675888, 0.4710914, 3.8484723` | `0.0025264300, 0.0100783328, 1200.55597` | `1.4339` | `95.00` | `0.9995` | `3.18` |
| `7` | `FusedSilica` | Synthetic | `0.6961663, 0.4079426, 0.8974794` | `0.00467914826, 0.0135120631, 97.9340025` | `1.4585` | `67.82` | `0.9998` | `2.20` |
| `8` | `N_LASF9` | Schott | `2.00029547, 0.298926886, 1.80691843` | `0.0121426017, 0.0538736236, 156.530829` | `1.8503` | `32.17` | `0.9920` | `4.44` |
| `9` | `S_FPL53` | Ohara | `0.983532327, 0.0695688140, 1.11409238` | `0.00492234955, 0.0193581091, 264.275294` | `1.4388` | `94.95` | `0.9990` | `3.62` |

`OpticalGlassCatalog::registerCustomGlass(OpticalGlassData)` appends arbitrary new glass entries dynamically with **zero artificial capacity cap** (`CinemaLabAndControllerTest.cpp` verifies 32 custom additions cleanly).

### 2.3 Exact Abeles $2 \times 2$ Multi-Layer Thin-Film Coating Solver (`CoatingStack`)

Unlike simplified Fresnel approximations, `CoatingStack::evaluateSpan(...)` evaluates the exact complex $2 \times 2$ Abeles characteristic transfer matrix over **arbitrary $0 \dots N$ dielectric or slightly absorbing (`extinctionK >= 0`) layers** at arbitrary oblique incidence $\theta_0$ for both $s$-polarization (TE) and $p$-polarization (TM), strictly enforcing:
- **Physical evanescent branch:** $\operatorname{Re}(\cos\theta_j) \ge 0$, and $\operatorname{Im}(\cos\theta_j) \le 0$ when $\operatorname{Re} = 0$.
- **Exact lossless energy conservation:** $R + T = 1.0$ to $< 10^{-12}$ across all incidence angles and wavelengths.
- **Exact oblique Brewster angle:** For uncoated `N_BK7` at $\theta_B = \arctan(n_{\text{sub}})$, $R_p < 10^{-10}$ while $R_s > 0.14$ (`Test 1`).
- **Reverse traversal on glass→air exits:** `evalPresetCoatingTransmittance` automatically reverses the thin-film stack order when exiting glass back into air (`nInc > nSub`).

#### Built-In Thin-Film Materials (`CoatingMaterialId`) & Presets (`CoatingPresetId`)

| `CoatingMaterialId` | $n(550\text{ nm})$ | Cauchy Dispersion Slope ($\mu\text{m}^2$) | Optical Role |
| --- | ---: | ---: | --- |
| `MgF2` | `1.3800` | `0.0022` | Classic low-index outer AR layer |
| `SiO2` | `1.4600` | `0.0035` | Low-index dielectric spacer |
| `Al2O3` | `1.6850` | `0.0055` | Mid-index substrate-matching layer |
| `ZrO2` | `2.0600` | `0.0150` | High-index half-wave flattening layer |
| `TiO2` | `2.3800` | `0.0320` | Ultra-high-index multi-layer film |
| `Custom` | `customN550` | `customCauchyB` | User-specified complex index $n - i k$ |

| `CoatingPresetId` / JSON Token | Stack Composition (Air → Glass) | N-BK7 @ 550 nm Performance |
| --- | --- | --- |
| `Uncoated` (`uncoated`) | 0 layers | `4.24%` Fresnel reflection |
| `SingleLayer_MgF2` (`single_layer_mgf2`) | `1.00 QW MgF2 @ 550 nm` | `~1.26%` @ 550 nm (magenta sheen) |
| `BroadbandAR_3Layer_QHQ` (`broadband_ar_3layer_qhq`) | `1.00 QW MgF2` \| `2.00 QW ZrO2` \| `1.00 QW Al2O3` | **`< 0.5%`** across entire `450–650 nm` |
| `CinemaMultiCoat_5Layer` (`cinema_multicoat_5layer`) | `1.00 MgF2` \| `1.92 ZrO2` \| `0.22 SiO2` \| `0.30 ZrO2` \| `0.88 Al2O3` | **`< 0.3%`** across `430–670 nm` |
| `VintageAmber_SingleCoat` (`vintage_amber_single_coat`) | `1.00 QW MgF2 @ 475 nm` | Minimizes blue → warm amber/gold vintage flare sheen |

`CoatingStack::spectralReflectionTintRgb(substrate, angleRad)` integrates $R(\lambda) \cdot \text{D65}(\lambda) \cdot \overline{xyz}(\lambda)$ across all 32 spectral bins (`380–780 nm`), transforms CIE XYZ to peak-normalized Linear Rec. 709 RGB, and exports authentic physically derived flare/coating tint.

### 2.4 Vintage Lens Character Flaws (`LensCharacterFlaws`)

`LensCharacterFlaws` injects real mechanical manufacturing tolerances directly into the 3D skew-ray tracer (`traceSkewRay`) rather than faking them in post:
- **`decenterXMm`, `decenterYMm` & `tiltXRad`, `tiltYRad`:** Applied to surface `decenteredSurfaceIndex` via exact world-to-surface-local inverse $XY$ rotation (`rotateInverseXY`) and vertex translation, then rotated back (`rotateForwardXY`) after Snell refraction. Induces genuine asymmetric off-axis coma (`comaAsymmetryUm > 15 um` when decentered `0.65 mm`, vs `< 1e-3 um` centered!).
- **`internalBalsamHaze` (`0..1`):** Attenuates bulk ray transmission by `(1 - 0.12 * haze)` and exports `BokehProfileSummary::hazeVeil`.
- **`microScratchFlare`, `microScratchAngleRad`:** Exports directional cleaning-mark micro-scratch streak intensity and orientation into `BokehProfileSummary`.
- **`apertureBladeAsymmetry`, `apertureAsymmetryAngleRad`:** Perturbs the mechanical clear aperture at `surf.isStop == true` azimuthally via `rLimit *= max(1.0 - 0.18 * asym * cos(phi - angle), 0.5)`.

### 2.5 The 5 Built-In Optical Assemblies (`BenchLensDesign`)

| Factory Method | Surfaces | Glass Mix | Optical Character & Primary Diagnostic Use |
| --- | ---: | --- | --- |
| `makeCrownSinglet(focalMm, fNumber, coating)` | 2 | `N_BK7` | Best-form infinity singlet ($R_1 = +30.8$, $R_2 = -180.0$); high LSA + high LoCA baseline reference |
| `makeAchromaticDoublet(focalMm, fNumber, coating)` | 3 | `N_BK7` + `N_SF11` | Fraunhofer cemented doublet ($R = +32.0, -28.8, -59.5$); cuts LoCA by **`> 4×`** (typically `> 6×`), slashes RMS spot `< 50%`, lifts 30 lp/mm MTF by `> +0.15` |
| `makeDoubleGauss50mm(fNumber, coating)` | 11 | `N_SK16` + `N_LAF2` + `N_SF11` | Classic 6-element / 4-group cinema prime, 9 blades ($c = 0.55$), 5-layer cinema AR |
| `makePetzval85mm(fNumber, coating)` | 8 | `N_BK7` + `N_SF11` | Classic 1840s Petzval portrait layout, 12 blades ($c = 0.70$), strong off-axis field curvature & tangential swirl |
| `makeAnamorphic40mm(squeeze, fNumber, coating)` | 7 (4 cyl + 3 rear) | `N_BK7` + `N_SF11` | Front Galilean cylindrical afocal attachment (`cylindricalRadiusYMm = 1e9` flat in $Y$) + 40 mm rear achromat; yields distinct `effectiveFocalLengthMm` vs `effectiveFocalLengthYMm` ($|\Delta f| > 5\text{ mm}$) |

### 2.6 Closed-Form Minimum-RMS Focus Plane, Spot Diagrams & DFT MTF (`OpticalBenchAnalyzer::analyze`)

1. **Paraxial X/Y EFL, BFL, LSA & LoCA:** Traces paraxial rays ($h = \max(0.04\,r_{\text{ep}}, 0.15\text{ mm})$) in $X$ and $Y$ at $\lambda_d$, marginal ray ($h = 0.85\,r_{\text{ep}}$) for $\text{LSA} = z_{\text{marg}} - z_{\text{parax}}$, and chromatic rays at $\lambda_F, \lambda_C$ for $\text{LoCA} = z_F - z_C$.
2. **Polychromatic Pupil Bundle:** Traces `pupil_grid_resolution × pupil_grid_resolution` circularly masked entrance-pupil rays across 3 weighted Fraunhofer wavelengths ($\{F, d, C\}$ with weights $\{0.25, 0.50, 0.25\}$), weighting each surviving ray by `waveWeight * ray.transmission` (Abeles thin-film + Beer-Lambert bulk glass absorption `t10^(thickness/10)`).
3. **Closed-Form Best Focus Plane $z^*$:** Solves $\dfrac{d}{dz}\sum_i w_i \left[(x_i(z) - \bar{x}(z))^2 + (y_i(z) - \bar{y}(z))^2\right] = 0$ analytically in one linear pass (`bestFocusImageZMm`) — zero iterative focus search!
4. **Effective $f/\#$ & True T-Stop:** $f/\#_{\text{eff}} = \text{EFL} / (2 r_{\text{ep}})$ and $T_{\text{eff}} = f/\#_{\text{eff}} / \sqrt{\overline{T}_{\text{coating}}}$.
5. **1D Line-Spread Function (LSF) → DFT MTF × Circular Aperture Diffraction Envelope:** Bins projected spot samples onto `psf_histogram_bins` (power-of-two `32..1024`) with linear splatting, evaluates the exact Fourier transform magnitude at `10, 30, 50, 100 lp/mm`, and multiplies by the exact circular-aperture incoherent diffraction MTF:
   $$\text{MTF}_{\text{diff}}(\nu) = \frac{2}{\pi}\left(\arccos u - u\sqrt{1 - u^2}\right), \qquad u = \frac{\nu}{\nu_c}, \qquad \nu_c = \frac{1}{\lambda_{\text{mm}} \, N_{\text{eff}}}$$
6. **Symmetric ±Field Coma Asymmetry Proof:** Traces both `+off_axis_field_angle_deg` and `-off_axis_field_angle_deg` bundles and measures `comaAsymmetryUm = |RMS(+field) - RMS(-field)| + 0.5 * |centroidX(+field) + centroidX(-field)| * 1000`.

```mermaid
xychart-beta
    title "On-Axis MTF Response vs. Spatial Frequency (50mm f/4.0): Singlet vs. Achromatic Doublet vs. Diffraction Limit"
    x-axis "Spatial Frequency (lp/mm)" ["10", "30", "50", "100"]
    y-axis "Modulation Transfer (MTF)" 0 --> 1
    line "Diffraction Limit (550nm, f/4)" [0.97, 0.92, 0.86, 0.72]
    line "Achromatic Doublet (N-BK7 + N-SF11)" [0.89, 0.68, 0.49, 0.24]
    line "N-BK7 Crown Singlet (Uncorrected LoCA/LSA)" [0.58, 0.21, 0.10, 0.03]
```

---

## 3. `PhotochemicalFilmAndFilterLab`: 3-Layer Spectral CMY Dye Emulsions & 28-Glass 32-Band Matte-Box Catalog

**Source File:** [PhotochemicalFilmAndFilterLab.hpp](../../Camera/CinemaLab/PhotochemicalFilmAndFilterLab.hpp)

### 3.1 32-Band Spectral Infrastructure (`380–780 nm`)

Both the emulsion lab and the physical filter catalog share OrraMetal's 32-bin spectral grid from `Engine/Color/SpectralEngine.h`:
- Range: `kSpectralMinNm = 380.0f`, `kSpectralSpanNm = 400.0f`, `kLabSpectralBins = 32u` → bin spacing **`12.5 nm`**, bin centers `labBinCenterNm(i) = 386.25 + 12.5 * i`.
- Continuous interpolation via `sampleSpectrum32(spec, wavelengthNm)`.

### 3.2 All 8 Built-In Photochemical Emulsions (`FilmEmulsionLab`) & 5 Process Chemistries

`FilmEmulsionLab::evaluateSpectralFilmRgb(linearRgb, em, overrides)` executes a full 5-stage physical photochemical model:
1. **32-Band Scene SPD Reconstruction:** Uplifts linear Rec. 709 RGB via smooth Gaussian spectral bases centered at `(452 nm σ=32, 542 nm σ=38, 632 nm σ=42)`.
2. **3-Layer Silver-Halide Spectral Exposure:** Integrates `sceneSpd` against `sensitivity{Red,Green,Blue}32` normalized to white, scaled by push/pull exposure gain $2^{\Delta\text{stops}}$.
3. **Asymmetric Hurter-Driffield Density Curve:** Computes positive print dye densities $(D_C, D_M, D_Y)$ with push/pull contrast boost `(1 + 0.14 * pushPull) * contrastMult` and base-fog lift `max(pushPull, 0) * 0.015`. For `ProcessChemistry::SilverGelatin_BW`, integrates panchromatic luminance `0.26 R + 0.56 G + 0.18 B`, outputs strictly monochrome transmittance $10^{-D_{\text{Ag}}}$ plus dry/wet scratch veil.
4. **$3 \times 3$ DIR Dye-Coupler Crosstalk & Bleach-Bypass Silver Retention:** Applies `dirRow0..2`, computes neutral metallic silver density `silverD = bleachMix * meanD * 0.72`, and attenuates dye clouds `dyeD *= (1 - 0.42 * bleachMix)`.
5. **32-Band Beer-Lambert Spectral Dye Absorption & Wet-Gate Healing:** Evaluates $T(\lambda) = 10^{-(D_C \alpha_C(\lambda) + D_M \alpha_M(\lambda) + D_Y \alpha_Y(\lambda) + D_{\text{silver}})}$ under a `6504 K` D65 projector integrated with CIE 1931 CMFs, converts XYZ → D65-balanced linear Rec. 709, applies bleach-bypass silver contrast/desaturation reinforcement, and attenuates dry-gate base scratch veil by `residualScratchScatter = baseScratchScatter * (1 - wetGateScratchHealing)` (`wetGate = 1.0` completely eliminates scratch scatter and deepens blacks!).

| `EmulsionStockId` / JSON Token | Chemistry | Native ISO / WB | $\gamma_{\text{RGB}}$ | $D_{\max,\text{RGB}}$ | Grain Clump / Ref Gate | Halation Str / Thresh | Signature Color Science |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `KodakVision3_500T_5219` (`kodak_vision3_500t_5219`) | `ECN2_CinemaNeg` | `500` / `3200 K` | `0.68, 0.70, 0.72` | `2.30, 2.26, 2.22` | `13.5 µm` / S35 | `0.28` / `1.10` | Warm tungsten cinema negative, rich halation |
| `KodakVision3_250D_5207` (`kodak_vision3_250d_5207`) | `ECN2_CinemaNeg` | `250` / `5500 K` | `0.72, 0.73, 0.74` | `2.38, 2.36, 2.34` | `10.0 µm` / S35 | `0.16` / `1.30` | Clean daylight cinema negative, finer grain |
| `KodakPortra_400_C41` (`kodak_portra_400_c41`) | `C41_ColorNeg` | `400` / `5500 K` | `0.62, 0.64, 0.65` | `2.15, 2.12, 2.10` | `10.5 µm` / FF | `0.14` / `1.15` | Low-contrast portrait negative, creamy rolled highlights (`shoulder = 1.15`) |
| `FujiVelvia_50_E6` (`fuji_velvia_50_e6`) | `E6_SlideReversal` | `50` / `5500 K` | `1.12, 1.10, 1.08` | `3.10, 3.05, 3.00` | `7.5 µm` / FF | `0.05` / `1.15` | Ultra-fine reversal slide, steep gamma, deep blacks, vivid DIR chroma (`1.28`) |
| `KodakEktachrome_100D_E6` (`kodak_ektachrome_100d_e6`) | `E6_SlideReversal` | `100` / `5500 K` | `1.02, 1.02, 1.04` | `2.95, 2.95, 2.90` | `8.5 µm` / S35 | `0.06` / `1.15` | Crisp cool neutral cinema reversal |
| `Technicolor_3Strip_IV` (`technicolor_3strip_iv`) | `Technicolor_3Strip_DyeTransfer` | `100` / `5500 K` | `0.96, 0.92, 0.94` | `2.85, 2.75, 2.80` | `10.5 µm` / S35 | `0.12` / `1.15` | Narrow prism sensitivity + ultra-low side-absorption (`0.22`) imbibition dyes → iconic crimson/cyan separation |
| `KodakDoubleX_5222_BW` (`kodak_double_x_5222_bw`) | `SilverGelatin_BW` | `250` / `5500 K` | `0.86` (mono) | `2.55` | `14.5 µm` / S35 | `0.10` (neutral) | High-contrast panchromatic cinema B&W |
| `IlfordHP5_Plus_400_BW` (`ilford_hp5_plus_400_bw`) | `SilverGelatin_BW` | `400` / `5500 K` | `0.72` (mono) | `2.25` | `15.5 µm` / FF | `0.08` (neutral) | Wide-latitude classic documentary silver-gelatin B&W |

**Format-Scaled Multi-Octave Silver Grain (`SilverGrainSpec::formatScaledAmplitude`):**
$$A_{\text{grain}} = (a_{\text{fine}} + 0.75\,a_{\text{mid}} + 0.50\,a_{\text{coarse}}) \cdot \text{clamp}\!\left(\sqrt{\frac{W_{\text{ref}}}{W_{\text{gate}}}} \cdot \sqrt{\frac{\text{ISO}}{\text{ISO}_{\text{native}}}} \cdot 2^{0.22\,\Delta\text{stops}},\; 0.25,\; 4.0\right)$$
Larger formats (Full Frame `36 mm`, IMAX 15-perf `70.41 mm`) automatically shrink relative silver-halide grain amplitude (`grainImax < 0.65 * grainS35`, `Test 3`).

### 3.3 Complete 28-Entry Physical Optical Filter Catalog (`PhysicalFilterCatalog`)

#### A. Diffusion Glass Family (`PhysicalFilterId` `0..9`)

| `PhysicalFilterId` | Trans | `psfBloomStrength` | `psfThreshold` | `psfShadowLift` | `psfMicroContrastLoss` | `psfRadiusScale` | Black-Floor Behavior |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| `BlackProMist_1_8` | `0.96` | `0.16` | `0.85` | **`0.01`** | `0.04` | `0.65` | Ultra-clean subtle highlight glow, deep blacks preserved |
| `BlackProMist_1_4` | `0.95` | `0.30` | `0.75` | **`0.02`** | `0.08` | `0.85` | Standard cinema DP halation softener |
| `BlackProMist_1_2` | `0.93` | `0.50` | `0.65` | **`0.04`** | `0.14` | `1.05` | Pronounced halation with `< 0.25×` shadow veil vs White Pro-Mist |
| `BlackProMist_1` | `0.91` | `0.74` | `0.55` | **`0.06`** | `0.22` | `1.30` | Heavy neon bloom while retaining black anchor |
| `WhiteProMist_1_4` | `0.94` | `0.32` | `0.62` | **`0.22`** | `0.18` | `0.95` | Noticeable pastel shadow veil & contrast lift |
| `WhiteProMist_1_2` | `0.92` | `0.54` | `0.50` | **`0.36`** | `0.28` | `1.20` | Strong milky atmospheric shadow lift (`simulateShadowLuma`) |
| `Satin_1_2` | `0.94` | `0.38` | `0.68` | `0.09` | `0.12` | `0.90` | Smooth portrait skin-texture softening |
| `Glimmerglass_1_2` | `0.95` | `0.40` | `0.60` | `0.18` | `0.10` | `0.95` | Sparkle highlight glow with clean detail core |
| `Pearlescent_1_2` | `0.93` | `0.44` | `0.58` | `0.24` | `0.16` | `1.10` | Ethereal pearlescent highlight spread |
| `ClassicSoft_1_2` | `0.96` | `0.36` | `0.72` | `0.06` | `0.06` | `1.15` | Micro-lenslet sharp core + soft secondary halo |

#### B. Spectral, Dichroic, Polarization, Diopter, Streak & Prism Glass (`PhysicalFilterId` `10..27`)

| `PhysicalFilterId` | Spectral / Optical Mechanics | Nominal Stop Loss / Key Parameters |
| --- | --- | --- |
| `DayForNight_Blue` (`10`) | Cool moonlight blue pass (`455 nm σ=65`) attenuating warm red wavelengths | Photometric CIE $V(\lambda)$ integrated stop loss |
| `IR_720nm` (`11`) | Hoya R72 / Wratten 89B logistic cut-on at `720 nm` (`0.88 / (1 + exp(-(lam-720)*0.14))`) | `4.0` stops; compiles to `IrUvPreset::IR_720nm_Wood` |
| `IR_850nm` (`12`) | Deep monochrome near-IR pass (`775 nm` cut-on) | `5.5` stops; compiles to `IrUvPreset::IR_850nm_Mono` |
| `UV_365nm` (`13`) | Wood's glass UV pass peaking `375 nm σ=18` blocking visible `430–700 nm` | `4.5` stops; compiles to `IrUvPreset::UV_Pass_365nm` |
| `Didymium_RedEnhancer` (`14`) | Rare-earth $\text{Nd}^{3+}/\text{Pr}^{3+}$ glass: **`> 75%` sharp notch attenuation at `585 nm` sodium-D line** while transmitting **`> 80%` at `640 nm`** | Computes exact CIE $V(\lambda)$ stop loss + RGB gel tint |
| `VariableCrossPolarizer` (`15`) | PVA-iodine dichroic sheet (`~42%` unpolarized baseline + Malus transmission `polarizerMalusTransmission(angle, eff)`) | `polarizerEfficiency = 0.96`; compiles to `FilterKind::Polarizer` |
| `Diopter_Plus0_5` / `Plus1_0` / `Plus2_0` / `Plus4_0` (`16..19`) | Full-frame macro close-up glass (`97.5%` AR transmission) | Accumulates `totalFullDiopterShift` (`+0.5 / +1.0 / +2.0 / +4.0 D`) |
| `SplitDiopter` (`20`) | Half-frame close-up diopter (`param0 = power`, `param1 = splitPos`) | Compiles to `OpticalFilterSlot::makeSplitDiopter(...)` |
| `AnamorphicStreak_Blue` / `Amber` (`21..22`) | Fine linear-etched cylindrical streak glass (`streakIntensity = 0.55`, `param0 = angle`) | Compiles to `StreakPreset::AnamorphicBlue / Amber` |
| `Starburst_4Pt` / `6Pt` / `8Pt` (`23..25`) | Cross-screen diffraction grating (`4 / 6 / 8` points, intensity `0.45 / 0.48 / 0.52`) | Compiles to `StreakPreset::Starburst4Pt / 6Pt / 8Pt` |
| `PrismKaleidoscope` (`26`) | Multi-facet glass prism (`facetCount = 6` default or `param1 >= 2`, `refractionOffsetNdc = 0.085`, `dispersionStrength = 0.35`, `angleRad = param0`) | Exported in `CompiledFilterTray::prism` |
| `NeutralDensity` (`27`) | Uniform optical density (`m.strength` = ND stops clamped `[0, 10]`, `od = stops * kNdDensityPerStop`) | Accumulates exact `combinedNdOd` into single `FilterKind::NeutralDensity` slot |

```mermaid
xychart-beta
    title "Didymium Red-Enhancer 32-Band Spectral Transmittance (380-780 nm): Sharp 585 nm Sodium Notch"
    x-axis "Wavelength (nm)" ["400", "450", "500", "525", "550", "575", "585 (Na-D)", "600", "640 (Red)", "700", "748", "775"]
    y-axis "Transmittance" 0 --> 1
    line "Didymium_RedEnhancer T(lambda)" [0.92, 0.92, 0.91, 0.69, 0.91, 0.38, 0.14, 0.48, 0.92, 0.92, 0.54, 0.89]
```

### 3.4 Zero-Allocation Matte-Box Compiler (`PhysicalFilterTray::compile`)

`PhysicalFilterTray` holds a fixed-size inline array `std::array<MountedPhysicalFilter, kMaxOpticalFilters>` (zero heap allocation). `compile(catalog)` multiplies all 32 spectral bins across active filters, collapses all uniform ND stops into one combined `NeutralDensity` slot, merges all spectral tints into one `ColorConversionGel` slot, computes exact combined photometric stop loss $-\log_2\!\left(\frac{\sum T(\lambda)\,\text{D65}(\lambda)\,V(\lambda)}{\sum \text{D65}(\lambda)\,V(\lambda)}\right)$ and RGB transmission, and populates `CompiledFilterTray` (`OpticalFilterStack` `264 B` + telemetry).

---

## 4. `CinemaCameraController` & `CinemaCameraBuilder`: Fluent Verbs, AutoND Exposure Triangle, Dolly-Zoom & Shot Transitions

**Source File:** [CinemaCameraController.hpp](../../Camera/CinemaLab/CinemaCameraController.hpp)

### 4.1 Shutter Speed ↔ Shutter Angle Exact Unity

Cinema cameras define motion blur in rotary **shutter angle** $\theta_{\text{deg}}$, whereas still photographers and high-speed action directors think in **shutter fractions** ($1 / N\text{ s}$). `CinemaCameraController` enforces exact algebraic unity between both representations:

$$\theta_{\text{deg}} = 360^\circ \cdot \text{fps} \cdot t_{\text{sec}}, \qquad t_{\text{sec}} = \frac{\theta_{\text{deg}}}{360^\circ \cdot \text{fps}}$$

| Frame Rate | Shutter Call | Exact Angle (`angleDeg`) | Exact Time (`seconds`) | Visual Character |
| ---: | --- | ---: | ---: | --- |
| `24 fps` | `snapShutterFraction(1, 48)` | **`180.00°`** | `0.020833 s` | Classic motion-picture 180° filmic motion cadence |
| `24 fps` | `snapShutterFraction(1, 500)` | **`17.28°`** | `0.002000 s` | Saving Private Ryan / crisp high-speed action cadence |
| `60 fps` | `snapShutterSeconds(1.0f / 120.0f)` | **`180.00°`** | `0.008333 s` | Smooth 60 Hz 180° gameplay motion blur |
| Any | `pullShutterAngleDeg(targetDeg, dur)` | $C^2$ quintic ramp | Auto-rebalanced | Smooth live shutter ramp (`rebalanceExposureTriangle()` holds EV100!) |

### 4.2 Exposure Triangle Lock & Electronic Variable ND (`ExposureTriangleMode`)

Every exposure readout uses the ISO 2720 physical photometric equation in **T-stop** space (`T = f / sqrt(opticalTransmission)`):

$$\text{EV}_{100} = \log_2\!\left(\frac{T^2}{t_{\text{sec}}}\right) - \log_2\!\left(\frac{\text{ISO}}{100}\right) + \text{ND}_{\text{matteBox}} + \text{ND}_{\text{internal}} - \text{bias}_{\text{EV}}$$

$$\text{exposureGain} = \frac{1}{k_{\text{ISO2720}} \cdot 2^{\text{EV}_{100}}}$$

When `lockExposureNow()` (or `CinemaCameraBuilder::build()`) anchors `lockedTargetEv100_`, `rebalanceExposureTriangle()` maintains exact photometric invariance across every aperture, shutter, or filter change:

| `ExposureTriangleMode` / JSON Token | What User Controls | What Automatically Balances | Production Use Case |
| --- | --- | --- | --- |
| `FullManual` (`full_manual`) | T-stop, shutter, ISO, internal eND independently | Nothing (updates `lockedTargetEv100_` on ISO/ND edits) | Controlled soundstage lighting |
| `AperturePriority_AutoND` (`aperture_priority_auto_nd`) | T-stop (`setApertureTStop` / `pullApertureTStop`), shutter, ISO | **`internalNdStops_`** clamped `[0, maxInternalNdStops_]` | ARRI ALEXA Mini LF / Sony VENICE live DoF pulls (`T/4 → T/1.414` injects exact `+3.000` stops eND with `< 10⁻⁴` exposure error!) |
| `AperturePriority_AutoISO` (`aperture_priority_auto_iso`) | T-stop, shutter, internal eND | **`lens_.iso`** clamped `[minAutoIso_, maxAutoIso_]` | Low-light aperture pulls without ND headroom |
| `ShutterPriority_AutoND` (`shutter_priority_auto_nd`) | Shutter angle/fraction (`1/500 s`), T-stop, ISO | **`internalNdStops_`** clamped `[0, maxInternalNdStops_]` | Action shutter-angle ramps with constant exposure |
| `AutoMeteredEV` (`auto_metered_ev`) | T-stop, shutter, exposure bias; feeds 2D luma grid to NEON `AutoExposureMeter` | Prefers `sensor.baseIso + internalNdStops_` in bright light; drops eND to `0` and raises ISO smoothly in low light | Seamless interior-to-exterior real-time gameplay transitions |

> **Important GPU Fusion Detail:** `buildCombinedFilterStack()` automatically folds `internalNdStops_ * kNdDensityPerStop` into the `OpticalFilterStack`'s `NeutralDensity` slot before `buildCameraOpticsGpuPacket()` runs — guaranteeing both CPU `totalExposureMultiplier()` AND GPU `pkt.composite.exposureAndSplit0.x` stay invariant to `< 10⁻⁴` (`Test 4b`)!

### 4.3 Focus Verbs & Focus-Breathing-Exact Hitchcock / Vertigo Dolly-Zoom

- **`focusOnWorldPoint(worldPosCm, mode)`:** Projects world point onto camera forward axis (`simd_dot(worldPosCm - eye, forward)` with Euclidean distance fallback), converting cm → m and either snapping manually (`AutofocusMode::Manual`) or steering `AutofocusPuller` (`ContinuousPhaseDetectAF`, etc.).
- **`focusAtHyperfocal()`:** Snaps focus to exact `lens_.hyperfocalDistanceM()` so `farSharpM() == +inf` and `nearSharpM() ≈ H / 2` (`Test 4d`).
- **`rackFocusTo(targetDistM, durationSec)`:** Triggers smooth diopter-space rack focus on `AutofocusPuller::beginRackFocus(...)` (or instant snap when `durationSec <= 1e-5f`).
- **`dollyZoom(subjectWorldCm, fromFocalMm, toFocalMm, durationSec, rollRad)`:** Executes an exact constant-subject-framing Hitchcock/Vertigo move:
  1. Computes framing invariant $K_0 = d_0 \tan\!\left(\frac{\text{vFOV}(f_0, d_0)}{2}\right)$ at $t = 0$.
  2. Advances focal length smoothly in **log₂ space** (`f(t) = exp2(lerp(log2(f0), log2(f1), quinticSmooth(u)))`) so perceived zoom speed stays perceptually uniform.
  3. Runs a **4-iteration fixed-point solve** (`distCm = K0 / tan(0.5 * lens_.sensorVerticalFovRad())`, updating `lens_.focusDistanceM = distCm * 0.01` each iteration) so **real lens focus breathing is compensated exactly** — holding subject angular screen height invariant to **`< 0.001%` (`< 0.1%` threshold verified across `35 → 105 mm` in `Test 4c`)** while keeping the subject tack-sharp on every frame!

### 4.4 `BokehStyle` Presets & Zero-Allocation Named Shot Bookmarks

| `BokehStyle` / JSON Token | `rimIntensity` | `apodization` | `swirlStrength` | Lens Coupling (`PhysicalLensState`) |
| --- | ---: | ---: | ---: | --- |
| `NeutralRound` (`neutral_round`) | `0.15` | `0.00` | `0.00` | `anamorphicSqueeze = 1.0`, `anamorphicMumps = 0.0` |
| `CreamyApodized` (`creamy_apodized`) | `0.02` | `0.85` | `0.00` | Forces `irisBladeCurvature >= 0.80`, circular soft edge |
| `CookeSoapBubble` (`cooke_soap_bubble`) | `0.88` | `0.00` | `0.12` | Bright spherical-aberration rim ring |
| `SwirlyPetzval` (`swirly_petzval`) | `0.42` | `0.00` | `0.90` | Forces `mechanicalVignetteStrength >= 0.85`, `exitPupilOffsetMm >= 28.0` |
| `AnamorphicOval` (`anamorphic_oval`) | `0.30` | `0.00` | `0.15` | Sets `anamorphicSqueeze = 2.0`, `anamorphicMumps = 0.16` |

**Named Shot Bookmarks (`kMaxSavedShots = 16`, `kMaxShotNameChars = 32`):**
- `saveShot(name)` snapshots pose, `PhysicalLensState`, `shutterAngleDeg`, `PhysicalFilterTray`, compiled `OpticalFilterStack`, `FilmStockState`, `BokehStyleSettings`, `ExposureTriangleMode`, `lockedTargetEv100`, and `internalNdStops` into fixed-size inline storage (`0` heap allocations).
- `transitionToShot(name, durationSec)` smoothly blends every camera, optical, filter, film, and exposure property along a $C^2$ quintic minimum-jerk curve (`quinticSmooth(u)`) and atomically installs exact destination tray/mode on completion.

### 4.5 `CinemaCameraBuilder` Construction Order Guarantee

`CinemaCameraBuilder` intentionally stages the controller in `ExposureTriangleMode::FullManual` while chained setup methods (`.focalMm()`, `.tStop()`, `.shutterFraction()`, `.iso()`, `.mountFilter()`, `.emulsion()`, `.lookAtCm()`) execute, and only enables `desiredMode_` with `lockCurrentExposure = true` inside `.build()`. This guarantees the builder's initial exposure triangle is locked cleanly at the final authored state regardless of method call order!

---

## 5. Exact CPU/GPU ABI Byte-Offset Maps, Compilation Contracts & Metal Binding Hygiene

`CinemaCameraController::buildGpuOpticsPacket(width, height, ctx)` compiles the full controller state into OrraMetal's shared C++20/Metal ABI (`Engine/Camera/CameraOptics.h`) with **zero heap allocations**.

### 5.1 Target GPU Uniform ABI Layouts (`CameraOptics.h`)

```text
CameraOpticsPrefilterUniforms (32 B):
0x00 ( 0): [srcWidth:u32][srcHeight:u32][dstWidth:u32][dstHeight:u32]
0x10 (16): [activeFlags:u32][pad0:u32][pad1:u32][pad2:u32]

CameraOpticsBlurUniforms (64 B):
0x00 ( 0): [dstWidth:u32][dstHeight:u32][streakMode:u32][starPointCount:u32]
0x10 (16): [invSrcSize.x:f32][invSrcSize.y:f32][blurRadius:f32][streakLength:f32]
0x20 (32): [cosStreakAngle:f32][sinStreakAngle:f32][streakBoost:f32][applyExtractFlags:u32]
0x30 (48): [linearExposureGain:f32][glareThreshold:f32][halationThreshold:f32][diffusionLift:f32]

CameraOpticsUniforms (512 B = 4 x 128 B Apple Silicon Cache Lines):
Offset (B)   Size   Field               Type    Key CinemaLab Mapping
-----------  -----  ------------------  ------  --------------------------------------------------------------------
0x000 (  0)  16 B   width..activeFlags  uint4   width | height | frameIndex | OpticsActiveFlags bitmask
0x010 ( 16)  16 B   lensDof0            float4  invDepthA | invDepthB | focusCm | dofCoeffPx
0x020 ( 32)  16 B   lensDof1            float4  maxCocPx | bokehAspect (1.0/2.0) | irisBlades | irisCurvature
0x030 ( 48)  16 B   distortion0         float4  k1 | k2 | k3 | p1 (from PhysicalLensState / Bench export)
0x040 ( 64)  16 B   distortion1         float4  p2 | rollingSkewU | rollingSkewV | viewportAspect
0x050 ( 80)  16 B   caAndWeave          float4  caRedScale | caBlueScale | gateWeaveU | gateWeaveV
0x060 ( 96)  16 B   vignetteParams      float4  naturalStr | mechStr (catsEye) | halfDiagOverFocal | catsEyeScale
0x070 (112)  16 B   exposureAndSplit0   float4  x=linearExposureGain (AutoND invariant!) | nearFocusCm | nearDof | splitPos
0x080 (128)  16 B   splitDiopter1       float4  cosAngle | sinAngle | invSeamSoftness | nearSideSign
0x090 (144)  16 B   gndParams           float4  gndStops | horizonElev | cosRoll | sinRoll
0x0A0 (160)  16 B   gndAndPol0          float4  invGndFeather | cos2Pol | invIor2 | polSkyFactor
0x0B0 (176)  16 B   pol1                float4  polGlareFactor | polIor | irUvModeF | irUvStrength
0x0C0 (192)  16 B   irUvParams          float4  woodGain | skyDarken | falseColorShift | filmBlendWeight
0x0D0 (208)  16 B   camForwardAndTanH   float4  xyz=pose_.forward() | w=tanHalfHFov
0x0E0 (224)  16 B   camRightAndTanV     float4  xyz=pose_.right()*tanH | w=tanHalfVFov
0x0F0 (240)  16 B   camUpAndEdr         float4  xyz=pose_.up()*tanV | w=edrHeadroom
0x100 (256)  16 B   sunDirAndSpace      float4  xyz=unitSunDir | w=outputColorSpace (0=Rec709, 1=P3)
0x110 (272)  16 B   gelRow0             float4  xyz=Didymium/DayForNight 3x3 gel row0 * expGain | w=gelFactorGain
0x120 (288)  16 B   gelRow1             float4  xyz=gel row1 * expGain | w=diffusionStrength (BPM/WPM)
0x130 (304)  16 B   gelRow2             float4  xyz=gel row2 * expGain | w=diffusionShadowLift (BPM << WPM!)
0x140 (320)  16 B   glareWeights        float4  qW | eW | sW | streakIntensity (Blue/Amber/Starburst)
0x150 (336)  16 B   streakTintAndHalStr float4  xyz=streakTintRgb | w=halationStrength (from FilmEmulsionLab)
0x160 (352)  16 B   halTintAndGrainAmp  float4  xyz=halationTintRgb | w=format-scaled silver grain amplitude
0x170 (368)  16 B   grainAndFilm0       float4  grainScalePx | midLog2E | toeSlopeLog2 | shoulderSlopeLog2
0x180 (384)  16 B   filmGammaAndDmin    float4  xyz=gammaRgb*contrast (push/bleach scaled) | w=dMin (wet-gate!)
0x190 (400)  16 B   filmDmaxAndSat      float4  xyz=dMaxRgb-dMin | w=saturation (bleach/BW scaled)
0x1A0 (416)  16 B   filmMatRow0         float4  xyz=satBakedFilmMatRow0 | w=transferModeF
0x1B0 (432)  16 B   filmMatRow1         float4  xyz=satBakedFilmMatRow1 | w=monoWeightR
0x1C0 (448)  16 B   filmMatRow2         float4  xyz=satBakedFilmMatRow2 | w=monoWeightG
0x1D0 (464)  16 B   filmExtras          float4  monoWeightB | printContrast | halationThreshold | splitSeamBlurPx
0x1E0 (480)  16 B   irisWeights0        float4  CPU-prebaked N-blade polygonal iris taps 0..3
0x1F0 (496)  16 B   irisWeights1        float4  CPU-prebaked N-blade polygonal iris taps 4..7
-----------  -----
Total:       512 B  static_assert(sizeof(CameraOpticsUniforms) == 512u)
```

### 5.2 Target Metal Binding Table & Collaborator Binding Hygiene

`CinemaCameraController` compiles into `CameraOpticsGpuPacket`, dispatched by `CameraOpticsPipeline` in its own dedicated `MTLComputeCommandEncoder` (`buffer(0..1)`, `texture(0..4)`). Because it never shares a graphics encoder with forward/deferred geometry passes, it has **zero collision** with reserved collaborator slots:
- Reserved fragment `buffer(15)` & `buffer(24)` — untouched.
- Reserved vertex `buffer(17)` & `buffer(18)` — untouched.
- Reserved textures `48–51` — untouched.

### 5.3 Lab-to-Runtime Configuration & Entity Relationship Graph (`erDiagram`)

```mermaid
erDiagram
    CONFIG_REGISTRY ||--o{ CINEMA_LAB_PRESET : "layers sparse JSON overrides"
    CINEMA_LAB_PRESET ||--o| BENCH_CONFIG : "optical_bench_and_mtf_lab_config.json"
    CINEMA_LAB_PRESET ||--o| FILM_LAB_CONFIG : "photochemical_film_and_filter_lab_config.json"
    CINEMA_LAB_PRESET ||--o| CONTROLLER_CONFIG : "cinema_camera_controller_config.json"
    BENCH_CONFIG ||--|| OPTICAL_BENCH_ANALYZER : "configures grid/bins/angle/flaws"
    OPTICAL_BENCH_ANALYZER ||--|| OPTICAL_BENCH_REPORT : "analyze(BenchLensDesign)"
    OPTICAL_BENCH_REPORT ||--|| PHYSICAL_LENS_STATE : "exportPhysicalLensState()"
    FILM_LAB_CONFIG ||--|| FILM_EMULSION_LAB : "default stock & lab process"
    FILM_LAB_CONFIG ||--|| PHYSICAL_FILTER_TRAY : "default diffusion & polarizer"
    PHYSICAL_FILTER_TRAY ||--|| COMPILED_FILTER_TRAY : "compile() -> OpticalFilterStack (264 B)"
    CONTROLLER_CONFIG ||--|| CINEMA_CAMERA_CONTROLLER : "applyConfig()"
    CINEMA_CAMERA_CONTROLLER ||--|{ SAVED_SHOT : "up to 16 inline bookmarks (0 allocs)"
    CINEMA_CAMERA_CONTROLLER ||--|| CAMERA_OPTICS_GPU_PACKET : "buildGpuOpticsPacket() (512 B)"
    CINEMA_CAMERA_CONTROLLER ||--o| CAMERA_DIRECTOR : "syncToDirector()"
```

---

## 6. Complete Annotated JSON Configuration Reference, Upward Overrides & 4 Curated Presets

All three `CinemaLab` configuration schemas require `"schema_version": 1` and validate strictly via `ConfigReader::finishStrict()` (`ConfigErrorCode::SchemaVersionMismatch`, `ConfigErrorCode::UnknownKey`, and `ConfigErrorCode::RangeViolation` are all verified by negative controls in `CinemaLabAndControllerTest.cpp`).

### 6.1 `optical_bench_and_mtf_lab_config.json`

**Registry Path:** `Camera/CinemaLab/OpticalBenchAndMtfLab` → `Engine/Config/Camera/CinemaLab/optical_bench_and_mtf_lab_config.json`

| JSON Key Path | Type | Valid Range / Allowed Tokens | Default | Meaning |
| --- | --- | --- | ---: | --- |
| `schema_version` | `uint` | `1` | `1` | Strict schema version |
| `analyzer.pupil_grid_resolution` | `uint` | `[5, 65]` | `17` | $N \times N$ entrance-pupil ray grid per Fraunhofer wavelength |
| `analyzer.psf_histogram_bins` | `uint` (PoT) | Power of two `[32, 1024]` | `128` | 1D Line-Spread Function histogram bins for DFT MTF |
| `analyzer.off_axis_field_angle_deg` | `float` | `[0.5, 35.0]` | `7.5` | Symmetric $\pm\theta_X$ field angle for sagittal/tangential & coma analysis |
| `analyzer.design_wavelength_nm` | `float` | `[400.0, 700.0]` | `550.0` | Coating design & diffraction-cutoff reference wavelength (nm) |
| `analyzer.include_diffraction_envelope` | `bool` | `true \| false` | `true` | Multiplies geometric DFT MTF by circular-aperture diffraction MTF |
| `analyzer.default_coating_preset` | `string` | `uncoated`, `single_layer_mgf2`, `broadband_ar_3layer_qhq`, `cinema_multicoat_5layer`, `vintage_amber_single_coat` | `"broadband_ar_3layer_qhq"` | Default thin-film AR coating stack |
| `vintage_flaws.decenter_x_mm` | `float` | `[-5.0, 5.0]` | `0.0` | Lateral element decenter along $X$ (mm) |
| `vintage_flaws.decenter_y_mm` | `float` | `[-5.0, 5.0]` | `0.0` | Lateral element decenter along $Y$ (mm) |
| `vintage_flaws.tilt_x_rad` | `float` | `[-0.2, 0.2]` | `0.0` | Element tilt around $X$ axis (rad) |
| `vintage_flaws.tilt_y_rad` | `float` | `[-0.2, 0.2]` | `0.0` | Element tilt around $Y$ axis (rad) |
| `vintage_flaws.internal_balsam_haze` | `float` | `[0.0, 1.0]` | `0.0` | Internal optical-cement balsam veiling haze |
| `vintage_flaws.micro_scratch_flare` | `float` | `[0.0, 1.0]` | `0.0` | Directional cleaning-mark streak intensity |
| `vintage_flaws.micro_scratch_angle_rad` | `float` | `[-π, +π]` | `0.0` | Micro-scratch orientation angle (rad) |
| `vintage_flaws.aperture_blade_asymmetry` | `float` | `[0.0, 1.0]` | `0.0` | Mechanical iris blade play asymmetry |
| `vintage_flaws.aperture_asymmetry_angle_rad` | `float` | `[-π, +π]` | `0.0` | Azimuthal orientation of aperture asymmetry (rad) |
| `vintage_flaws.decentered_surface_index` | `uint` | `[0, 64]` | `0` | Surface index receiving `LensCharacterFlaws` decenter/tilt |

### 6.2 `photochemical_film_and_filter_lab_config.json`

**Registry Path:** `Camera/CinemaLab/PhotochemicalFilmAndFilterLab` → `Engine/Config/Camera/CinemaLab/photochemical_film_and_filter_lab_config.json`

| JSON Key Path | Type | Valid Range / Allowed Tokens | Default | Meaning |
| --- | --- | --- | ---: | --- |
| `schema_version` | `uint` | `1` | `1` | Strict schema version |
| `emulsion_lab.default_emulsion` | `string` | `kodak_vision3_500t_5219`, `kodak_vision3_250d_5207`, `kodak_portra_400_c41`, `fuji_velvia_50_e6`, `kodak_ektachrome_100d_e6`, `technicolor_3strip_iv`, `kodak_double_x_5222_bw`, `ilford_hp5_plus_400_bw` | `"kodak_vision3_500t_5219"` | Default calibrated photochemical emulsion |
| `emulsion_lab.push_pull_stops` | `float` | `[-2.0, 2.0]` | `0.0` | Chemical bath push/pull processing stops |
| `emulsion_lab.bleach_bypass_mix` | `float` | `[0.0, 1.0]` | `0.0` | Metallic silver retention mix |
| `emulsion_lab.wet_gate_scratch_healing` | `float` | `[0.0, 1.0]` | `0.0` | Perchloroethylene wet-gate immersion healing (`1.0` = zero scatter) |
| `emulsion_lab.film_blend_weight` | `float` | `[0.0, 1.0]` | `1.0` | Film stock look blend weight |
| `filter_catalog.default_diffusion_filter` | `string` | `black_pro_mist_1_8`, `black_pro_mist_1_4`, `black_pro_mist_1_2`, `black_pro_mist_1`, `white_pro_mist_1_4`, `white_pro_mist_1_2`, `satin_1_2`, `glimmerglass_1_2`, `pearlescent_1_2`, `classic_soft_1_2`, `day_for_night_blue`, `didymium_red_enhancer` | `"black_pro_mist_1_4"` | Default matte-box glass filter |
| `filter_catalog.default_diffusion_strength` | `float` | `[0.0, 2.0]` | `0.0` | Default mounted diffusion intensity |
| `filter_catalog.default_polarizer_efficiency` | `float` | `[0.0, 1.0]` | `0.96` | Default cross-polarizer dichroic extinction efficiency |
| `filter_catalog.default_prism_facets` | `uint` | `[2, 24]` | `6` | Default kaleidoscope prism facet count |

### 6.3 `cinema_camera_controller_config.json`

**Registry Path:** `Camera/CinemaLab/CinemaCameraController` → `Engine/Config/Camera/CinemaLab/cinema_camera_controller_config.json`

| JSON Key Path | Type | Valid Range / Allowed Tokens | Default | Meaning |
| --- | --- | --- | ---: | --- |
| `schema_version` | `uint` | `1` | `1` | Strict schema version |
| `camera.sensor_format` | `string` | Valid `PhysicalLensConfig::parseSensorFormat` token (e.g. `full_frame_36x24`, `super35_3perf`, `imax70mm_15perf`) | `"full_frame_36x24"` | Active cinema gate dimensions |
| `camera.focal_length_mm` | `float` | `[kLensMinFocalMm, kLensMaxFocalMm]` | `35.0` | Starting focal length (mm) |
| `camera.min_focal_mm` | `float` | `[kLensMinFocalMm, kLensMaxFocalMm]` | `12.0` | Continuous zoom wide stop (mm) |
| `camera.max_focal_mm` | `float` | `[kLensMinFocalMm, kLensMaxFocalMm]` | `600.0` | Continuous zoom tele stop (mm) |
| `camera.t_stop` | `float` | `[0.7, 64.0]` | `2.0` | Initial photometric T-stop |
| `camera.optical_transmission` | `float` | `[0.25, 1.0]` | `0.92` | Lens glass transmission ratio ($T = f / \sqrt{\tau}$) |
| `camera.focus_distance_m` | `float` | `[0.1, 10000.0]` | `3.5` | Initial focus plane distance (m) |
| `camera.focus_breathing_strength` | `float` | `[-0.5, 1.5]` | `0.35` | Physical focal-length breathing with close focus |
| `camera.frame_rate_fps` | `float` | `[1.0, 480.0]` | `24.0` | Cinema capture frame rate (fps) |
| `camera.shutter_angle_deg` | `float` | `[0.5, 360.0]` | `180.0` | Rotary shutter opening angle (`180°` @ 24 fps = `1/48 s`) |
| `exposure_triangle.mode` | `string` | `full_manual`, `aperture_priority_auto_nd`, `aperture_priority_auto_iso`, `shutter_priority_auto_nd`, `auto_metered_ev` | `"aperture_priority_auto_nd"` | Active exposure lock behavior |
| `exposure_triangle.iso` | `float` | `[25.0, 409600.0]` | `800.0` | Initial sensor ISO |
| `exposure_triangle.exposure_bias_ev` | `float` | `[-10.0, 10.0]` | `0.0` | Exposure compensation bias (EV) |
| `exposure_triangle.max_internal_nd_stops` | `float` | `[0.0, 16.0]` | `10.0` | Electronic variable ND ceiling (stops) |
| `exposure_triangle.min_auto_iso` | `float` | `[25.0, 102400.0]` | `100.0` | Floor for AutoISO / AutoMeteredEV |
| `exposure_triangle.max_auto_iso` | `float` | `[50.0, 409600.0]` | `12800.0` | Ceiling for AutoISO / AutoMeteredEV |
| `look.bokeh_style` | `string` | `neutral_round`, `creamy_apodized`, `cooke_soap_bubble`, `swirly_petzval`, `anamorphic_oval` | `"neutral_round"` | Bokeh character preset |
| `look.iris_blades` | `uint` | `[0, 15]` | `9` | Diaphragm blade count |
| `look.iris_blade_curvature` | `float` | `[0.0, 1.0]` | `0.45` | Diaphragm blade curvature (`1.0` = circular) |
| `look.cats_eye_strength` | `float` | `[0.0, 1.5]` | `0.25` | Off-axis exit-pupil mechanical cat's-eye clipping |
| `look.default_emulsion` | `string` | Any `PhotochemicalFilmAndFilterLabConfig::parseEmulsionStock` token | `"kodak_vision3_500t_5219"` | Default emulsion compiled when `film_blend_weight > 0` |
| `look.film_blend_weight` | `float` | `[0.0, 1.0]` | `0.0` | Initial film stock blend (`0.0` = `NeutralLinear` bypass) |
| `look.dof_max_coc_px` | `float` | `[0.0, 48.0]` | `14.0` | Default maximum DoF CoC radius (px) when caller omits it |

### 6.4 All 4 Curated CinemaLab Presets (`Engine/Presets/Subsystems/CinemaLab/`)

| Preset ID | Layer | Overridden Module | Exact Key Overrides | Production Intent |
| --- | ---: | --- | --- | --- |
| `OpticalBench_VintageDecentered` | `3` | `optical_bench_and_mtf_lab_config.json` | `pupil_grid_resolution: 19`, `off_axis_field_angle_deg: 9.0`, `default_coating_preset: "vintage_amber_single_coat"`, `decenter_x_mm: 0.45`, `decenter_y_mm: -0.18`, `tilt_x_rad: 0.008`, `tilt_y_rad: -0.012`, `internal_balsam_haze: 0.24`, `micro_scratch_flare: 0.35`, `micro_scratch_angle_rad: 0.42`, `aperture_blade_asymmetry: 0.22`, `aperture_asymmetry_angle_rad: 0.65` | Mid-century weathered vintage prime with asymmetric off-axis coma, warm amber AR sheen, and mild balsam veil |
| `FilmLab_Technicolor_WetGate` | `3` | `photochemical_film_and_filter_lab_config.json` | `default_emulsion: "technicolor_3strip_iv"`, `push_pull_stops: 0.25`, `bleach_bypass_mix: 0.0`, `wet_gate_scratch_healing: 1.0`, `film_blend_weight: 1.0`, `default_diffusion_filter: "black_pro_mist_1_8"`, `default_diffusion_strength: 0.65` | Iconic 3-strip crimson/cyan imbibition dye separation with 100% wet-gate scratch immersion and subtle BPM 1/8 bloom |
| `Controller_AutoND_AperturePriority` | `3` | `cinema_camera_controller_config.json` | `focal_length_mm: 50.0`, `t_stop: 4.0`, `frame_rate_fps: 24.0`, `shutter_angle_deg: 180.0`, `mode: "aperture_priority_auto_nd"`, `iso: 800.0`, `max_internal_nd_stops: 10.0`, `bokeh_style: "cooke_soap_bubble"`, `iris_blades: 9`, `iris_blade_curvature: 0.55`, `default_emulsion: "kodak_vision3_500t_5219"`, `film_blend_weight: 0.85`, `dof_max_coc_px: 18.0` | ARRI/VENICE live T-stop depth-of-field rack workflow holding EV100 invariant |
| `Controller_CombatCrisp_1over500` | `2` | `cinema_camera_controller_config.json` | `focal_length_mm: 35.0`, `t_stop: 2.8`, `frame_rate_fps: 24.0`, **`shutter_angle_deg: 17.28`** (exact `1/500 s`!), `mode: "shutter_priority_auto_nd"`, `iso: 1600.0`, `bokeh_style: "neutral_round"`, `iris_blades: 11`, `iris_blade_curvature: 0.65`, `default_emulsion: "kodak_vision3_250d_5207"`, `film_blend_weight: 0.35`, `dof_max_coc_px: 10.0` | High-speed crisp action cadence with minimal motion blur smear and photometric eND stability |

---

## 7. Compilable End-to-End C++20 Production Cookbooks

### 7.1 Optical Bench MTF/Cat's-Eye Calibration → Fluent `CinemaCameraBuilder` → Live AutoND Aperture Pull

```cpp
#include "Engine/Camera/CinemaLab/CinemaCameraController.hpp"
#include "Engine/Camera/CinemaLab/OpticalBenchAndMtfLab.hpp"
#include "Engine/Camera/CinemaLab/PhotochemicalFilmAndFilterLab.hpp"
#include "Engine/Core/Config.hpp"

#include <cstdio>

void runBenchCalibratedAutoNdAperturePull() {
    using namespace engine::camera;
    using namespace engine::camera::lab;

    // 1. Characterize a vintage decentered 50mm Double-Gauss on the optical bench
    OpticalBenchAnalyzer bench{};
    BenchLensDesign design = BenchLensDesign::makeDoubleGauss50mm( 2.0f, CoatingPresetId::VintageAmber_SingleCoat );
    design.flaws.decenterXMm = 0.35f;
    design.flaws.internalBalsamHaze = 0.18f;
    design.flaws.apertureBladeAsymmetry = 0.15f;

    const OpticalBenchReport report = bench.analyze( design );
    std::printf( "Bench EFL=%.2fmm | T-Stop=%.2f | MTF@30=%.3f | ComaAsym=%.1fum\n",
                 report.effectiveFocalLengthMm, report.effectiveTStop,
                 report.onAxisMtf.mtf30LpMm, report.comaAsymmetryUm );

    // 2. Build a zero-alloc fluent CinemaCameraController importing bench optics + matte-box + film lab
    CinemaCameraController cam =
        CinemaCameraBuilder()
            .fromOpticalBench( report, design )
            .tStop( 4.0f )
            .frameRateFps( 24.0f )
            .shutterFraction( 1u, 48u ) // Exact 180.0 deg
            .iso( 800.0f )
            .exposureMode( ExposureTriangleMode::AperturePriority_AutoND )
            .maxInternalNdStops( 10.0f )
            .mountFilter( PhysicalFilterId::BlackProMist_1_4, 1.0f )
            .mountFilter( PhysicalFilterId::Didymium_RedEnhancer, 0.85f )
            .emulsion( EmulsionStockId::KodakVision3_500T_5219, /*pushPull=*/0.0f, /*bleach=*/0.20f, /*wetGate=*/1.0f )
            .lookAtCm( simd_float3{ -350.0f, 0.0f, 160.0f }, simd_float3{ 0.0f, 0.0f, 160.0f } )
            .build();

    // 3. Smoothly pull aperture from T/4.0 -> T/1.4142 over 1.0 s while AutoND injects +3.000 stops!
    cam.pullApertureTStop( 1.41421356f, 1.0f );
    for ( uint32_t frame = 0u; frame < 60u; ++frame ) {
        (void)cam.step( 1.0f / 60.0f );
        const CameraOpticsGpuPacket pkt = cam.buildGpuOpticsPacket( 3840u, 2160u );
        (void)pkt;
    }
    // cam.internalNdStops() ~= 3.000 stops; totalExposureMultiplier() unchanged within < 1e-4!
}
```

### 7.2 Focus-Breathing-Exact Hitchcock Dolly-Zoom, Named Shot Blending & NEON Auto-Metering

```cpp
#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/CinemaLab/CinemaCameraController.hpp"

#include <array>

void runDollyZoomShotsAndMetering() {
    using namespace engine::camera;
    using namespace engine::camera::lab;

    const simd_float3 subjectCm{ 0.0f, 0.0f, 160.0f };
    CinemaCameraController cam =
        CinemaCameraBuilder()
            .sensor( SensorFormatId::FullFrame_36x24 )
            .focalMm( 35.0f )
            .tStop( 2.8f )
            .frameRateFps( 24.0f )
            .shutterFraction( 1u, 48u )
            .lookAtCm( simd_float3{ -300.0f, 0.0f, 160.0f }, subjectCm )
            .build();

    // Save Shot A ("WideEstablishing") at hyperfocal distance (0 heap allocations)
    cam.focusAtHyperfocal();
    (void)cam.saveShot( "WideEstablishing" );

    // Configure Shot B ("TechnicolorCloseUp") and save
    cam.zoomToMm( 85.0f, /*instant=*/true )
       .setApertureTStop( 1.4f )
       .setBokehStyle( BokehStyle::CookeSoapBubble, 9u, 0.45f, 0.35f )
       .mountFilter( PhysicalFilterId::BlackProMist_1_8, 0.65f )
       .loadEmulsion( EmulsionStockId::Technicolor_3Strip_IV, 0.25f, 0.0f, 1.0f, 1.0f )
       .focusOnWorldPoint( subjectCm, AutofocusMode::Manual );
    (void)cam.saveShot( "TechnicolorCloseUp" );

    // Execute a 2.0-second Hitchcock / Vertigo Dolly-Zoom (35mm -> 105mm, < 0.1% subject height error)
    (void)cam.transitionToShot( "WideEstablishing", 0.0f );
    cam.dollyZoom( subjectCm, 35.0f, 105.0f, 2.0f );
    for ( uint32_t f = 0u; f < 120u; ++f ) {
        (void)cam.step( 1.0f / 60.0f );
    }

    // Smoothly blend over 1.2 s into "TechnicolorCloseUp" (blends pose, lens, filters, film & eND!)
    (void)cam.transitionToShot( "TechnicolorCloseUp", 1.2f );
    for ( uint32_t f = 0u; f < 72u; ++f ) {
        (void)cam.step( 1.0f / 60.0f );
    }

    // Switch to AutoMeteredEV with a 64x36 linear scene luminance grid and sync into CameraDirector
    cam.setExposureMode( ExposureTriangleMode::AutoMeteredEV, false );
    std::array<float, 64u * 36u> lumaGrid{};
    lumaGrid.fill( 14.0f );
    (void)cam.stepWithLumaGrid( 1.0f / 60.0f, lumaGrid, 64u, 36u );

    CameraDirector director{};
    cam.syncToDirector( director, CameraLayerKind::CinematicRail );
}
```

### 7.3 Spectral Emulsion Evaluation, Custom Sellmeier Glass & Custom Film Stock Registration

```cpp
#include "Engine/Camera/CinemaLab/OpticalBenchAndMtfLab.hpp"
#include "Engine/Camera/CinemaLab/PhotochemicalFilmAndFilterLab.hpp"

void authorCustomGlassAndEmulsion() {
    using namespace engine::camera::lab;

    // 1. Register a custom fluorophosphate glass (zero artificial cap)
    OpticalGlassCatalog glassCatalog{};
    OpticalGlassData customEd{};
    customEd.name = "Lab_ED_Custom1";
    customEd.manufacturer = "CustomFoundry";
    customEd.b1 = 0.985;
    customEd.b2 = 0.145;
    customEd.b3 = 1.020;
    customEd.c1 = 0.0048;
    customEd.c2 = 0.0172;
    customEd.c3 = 210.0;
    const uint32_t customGlassHandle = glassCatalog.registerCustomGlass( customEd );
    const double vd = glassCatalog.abbeNumberVd( customGlassHandle );
    (void)vd;

    // 2. Create a custom pushed tungsten emulsion and evaluate 32-band Beer-Lambert CMY spectral response
    FilmEmulsionLab filmLab{};
    PhotochemicalEmulsion stock = filmLab.get( EmulsionStockId::KodakVision3_500T_5219 );
    stock.name = "CustomCinema_1600T_Pushed";
    stock.pushPullStops = 1.5f;
    stock.bleachBypassMix = 0.45f;
    stock.wetGateScratchHealing = 1.0f;
    const uint32_t handle = filmLab.createCustomEmulsion( stock );

    const EmulsionEvaluationResult sample =
        FilmEmulsionLab::evaluateSpectralFilmRgb( simd_float3{ 0.65f, 0.25f, 0.18f }, filmLab.get( handle ) );
    (void)sample;
}
```

---

## 8. Optical & Photometric Equations, Test Invariant Matrix & Troubleshooting Runbook

### 8.1 Master Mathematical Reference Summary

| Phenomenon | Exact Formula Implemented in `engine::camera::lab` | Source Location |
| --- | --- | --- |
| **6-Coeff Sellmeier Dispersion** | $n(\lambda) = \sqrt{1 + \sum_{k=1}^{3} \frac{B_k \lambda_{\mu\text{m}}^2}{\lambda_{\mu\text{m}}^2 - C_k}}$ | `OpticalBenchAndMtfLab.hpp:76` |
| **Abbe Number & Partial Dispersion** | $V_d = \frac{n_d - 1}{n_F - n_C}$, $\; P_{g,F} = \frac{n_g - n_F}{n_F - n_C}$ | `OpticalBenchAndMtfLab.hpp:93–114` |
| **Quarter-Wave Coating Thickness** | $d_j = \frac{m_{\text{QW}} \cdot \lambda_{\text{design}}}{4 \, \operatorname{Re}(n_j(\lambda_{\text{design}}))}$ | `OpticalBenchAndMtfLab.hpp:276` |
| **Abeles Layer Matrix** | $\mathbf{A}_j = \begin{pmatrix} \cos\delta_j & i\sin\delta_j/\eta_j \\ i\eta_j\sin\delta_j & \cos\delta_j \end{pmatrix}$, $\; \delta_j = \frac{2\pi}{\lambda} \tilde{n}_j d_j \cos\theta_j$ | `OpticalBenchAndMtfLab.hpp:338–359` |
| **Incoherent Diffraction MTF** | $\text{MTF}_{\text{diff}}(\nu) = \frac{2}{\pi}(\arccos u - u\sqrt{1-u^2})$, $\; u = \nu \lambda_{\text{mm}} N_{\text{eff}}$ | `OpticalBenchAndMtfLab.hpp:1404` |
| **Beer-Lambert Spectral CMY Dye** | $T(\lambda) = 10^{-\text{clamp}(D_C \alpha_C(\lambda) + D_M \alpha_M(\lambda) + D_Y \alpha_Y(\lambda) + D_{\text{silver}},\, 0,\, 6)}$ | `PhotochemicalFilmAndFilterLab.hpp:286` |
| **Photometric Filter Stop Loss** | $\Delta\text{EV} = -\log_2\!\left(\frac{\sum T_i \, \text{D65}_i \, \bar{y}_i}{\sum \text{D65}_i \, \bar{y}_i}\right)$ | `PhotochemicalFilmAndFilterLab.hpp:667` |
| **Shutter Angle ↔ Seconds** | $\theta_{\text{deg}} = 360 \cdot \text{fps} \cdot t_{\text{sec}}$ | `CinemaCameraController.hpp:302` |
| **Exposure Triangle $\text{EV}_{100}$** | $\text{EV}_{100} = \log_2(T^2 / t_{\text{sec}}) - \log_2(\text{ISO}/100) + \text{ND}_{\text{tray}} + \text{ND}_{\text{int}} - \text{bias}_{\text{EV}}$ | `CinemaCameraController.hpp:860` |
| **Dolly-Zoom Framing Invariant** | $d(t) \cdot \tan\!\left(\frac{1}{2}\text{vFOV}(f(t), d(t))\right) = K_0$ (4-iteration fixed-point solve) | `CinemaCameraController.hpp:1029` |

### 8.2 Verified Invariant Matrix (`CinemaLabAndControllerTest.cpp`)

| Suite | Verified Property | Exact Passing Threshold |
| --- | --- | --- |
| **Suite 1** | Schott/Ohara Sellmeier & Abeles Thin-Film | `N_BK7`: $n_d = 1.5168 \pm 0.0005$, $V_d = 64.17 \pm 0.5$; `N_SF11`: $n_d = 1.7847$, $V_d = 25.7$; `CaF2`/`S_FPL53` $V_d > 94$; Uncoated `~4.24%` → 1L $\text{MgF}_2$ `~1.265%` → 3L QHQ **`< 0.5%`** across `450–650 nm`; $R + T = 1.0 \pm 10^{-12}$; Brewster $R_p < 10^{-10}$, $R_s > 0.14$ |
| **Suite 2** | 3D Skew-Ray Tracer, LoCA, Decentering & MTF | Doublet cuts LoCA **`> 4×`** vs singlet, raises 30 lp/mm MTF by **`> +0.15`**, cuts RMS spot **`< 50%`**; Anamorphic $|\text{EFL}_Y - \text{EFL}_X| > 5\text{ mm}$; Centered doublet `comaAsymmetryUm < 1e-3`, Decentered `0.65 mm` **`> 15 um`**; Balsam haze reduces `meanCoatingTransmission` |
| **Suite 3** | Photochemical Lab & 28-Filter Catalog | Didymium `T(640nm) > 80%`, `585nm atten > 75%`; `BlackProMist_1_2` shadow lift `< 0.25×` `WhiteProMist_1_2`; Bleach bypass increases contrast `> 1.4×` & cuts chroma `< 0.75×`; Technicolor beats Portra on crimson & cyan chroma; Wet-gate eliminates scratch scatter (`< 1e-5`); B&W strictly monochrome; IMAX grain `< 0.65×` S35 |
| **Suite 4a–d** | Fluent Controller Physics | `1/48 s @ 24 fps == 180.0°`, `1/500 s @ 24 fps == 17.28°`, `1/120 s @ 60 fps == 180.0°`; AutoND `T/4 → T/1.4142`: `internalND == +3.000 ± 0.002`, CPU & GPU exposure relErr **`< 10⁻⁴`**, CoC bloom `~2.83×`; Dolly-Zoom `35→105 mm`: height error **`< 0.1%`**, dolly distance `~3×`, locked focus; Hyperfocal `farSharpM == +inf`, `nearSharpM ≈ H/2`; Named shot transition & NEON `AutoMeteredEV` convergence |
| **Suite 4e** | Zero-Alloc & Apple Silicon Speed | **`0` heap allocations** across `20,000` hot-loop frames (`step` + `buildGpuOpticsPacket` + aperture/focus pulls) & **`< 2.0 µs/frame`** |
| **Suite 5** | Strict Configs, Upward Overrides & 4 Presets | All 3 base configs, sparse temp upward override preserving untouched fields, all 4 CinemaLab preset manifests + overlay subset audit + negative controls (`SchemaVersionMismatch`, `UnknownKey`, `RangeViolation`) |

### 8.3 Production Failure Modes & Troubleshooting Runbook

| Symptom | Root Cause | Diagnostic Check | Resolution |
| --- | --- | --- | --- |
| **AutoND clips during wide aperture pull (exposure shifts)** | Needed internal ND exceeds `maxInternalNdStops_` (default `10.0`) or drops below `0.0` (stopping *down* past zero ND) | Compare `internalNdStops()` against `0.0f` and `maxInternalNdStops_` | Start with `internalNdStops` headroom (e.g. `3.0` stops when planning to stop down) or raise `max_internal_nd_stops` up to `16.0` |
| **Builder initial exposure jumps unexpectedly after `.build()`** | Mutating `physicalLensMutable()` directly after `.build()` without calling `lockExposureNow()` or `rebalanceExposureTriangle()` | Inspect `currentEv100()` before and after mutation | Use fluent setter verbs (`setApertureTStop`, `setIso`, `snapShutterFraction`) rather than raw `physicalLensMutable()` mutations during live playback |
| **Optical bench MTF reports `0` or low `raysTransmitted`** | Surface `semiDiameterMm` too small for `offAxisFieldAngleDeg`, or steep curvature causes total internal reflection (`sin2T >= 1.0`) or invalid conic `disc <= 0` | Inspect `rep.raysTransmitted / rep.raysTraced` and check each surface `radiusMm` vs `semiDiameterMm` | Widen clear apertures or reduce curvature/off-axis angle; verify $R$ sign convention ($R > 0$ convex toward $-Z$) |
| **`saveShot()` returns `false`** | All `kMaxSavedShots` (`16`) inline slots occupied with distinct names, or `name.empty()` | Track active shot slot names | Reuse an existing shot name to overwrite in-place (zero allocation) |
| **`mountFilter()` returns `false`** | Matte-box tray already holds `kMaxOpticalFilters` mounted slots | Check `filterTray_.count()` | Call `clearFilters()` before remounting a new look or consolidate redundant ND slots |
| **`loadEmulsion()` has no visible look on GPU** | `film_blend_weight` defaulted to `0.0` in `cinema_camera_controller_config.json` | Check `filmStock().blendWeight` | Pass non-zero `blendWeight` (e.g. `1.0f`) to `.emulsion(...)` / `loadEmulsion(...)` or set `"film_blend_weight": 0.85` in JSON |
| **Dolly-zoom jumps at start frame** | Camera eye was within `<= 1.0 cm` of `subjectWorldCm` | Check `simd_length(pose.positionCm - subjectCm)` | Ensure initial eye is positioned at a valid shooting distance (fallback automatically offsets `-300 cm` along `-X`) |

---

## 9. Surface-by-Surface Bench Prescriptions, 3×3 Emulsion DIR Matrices & Detailed Filter Telemetry

### 9.1 Exact Built-In Optical Bench Prescriptions (`BenchLensDesign`)

#### A. 6-Element / 4-Group Cinema Double-Gauss 50mm (`makeDoubleGauss50mm`)

| Surf # | $R$ (mm) | Thickness $t$ (mm) | Semi-Diam (mm) | Glass After | Coating Preset | Stop |
| ---: | ---: | ---: | ---: | --- | --- | :---: |
| `0` | `+36.2` | `4.4` | `16.5` | `N_SK16` | `CinemaMultiCoat_5Layer` | No |
| `1` | `+112.0` | `0.6` | `16.0` | `Air` | `CinemaMultiCoat_5Layer` | No |
| `2` | `+22.8` | `5.2` | `14.2` | `N_LAF2` | `CinemaMultiCoat_5Layer` | No |
| `3` | `-95.0` | `1.8` | `12.6` | `N_SF11` | `Uncoated` (cemented) | No |
| `4` | `+16.4` | `5.5` | `10.8` | `Air` | `CinemaMultiCoat_5Layer` | No |
| `5` | `0.0` (Planar) | `5.8` | `10.2` | `Air` | `Uncoated` | **Yes** |
| `6` | `-17.5` | `1.8` | `11.2` | `N_SF11` | `CinemaMultiCoat_5Layer` | No |
| `7` | `+85.0` | `5.4` | `13.5` | `N_LAF2` | `Uncoated` (cemented) | No |
| `8` | `-24.5` | `0.6` | `14.5` | `Air` | `CinemaMultiCoat_5Layer` | No |
| `9` | `+95.0` | `4.0` | `15.5` | `N_SK16` | `CinemaMultiCoat_5Layer` | No |
| `10` | `-42.0` | `35.0` | `15.5` | `Air` | `CinemaMultiCoat_5Layer` | No |

#### B. Classic Petzval 85mm Portrait Assembly (`makePetzval85mm`)

| Surf # | $R$ (mm) | Thickness $t$ (mm) | Semi-Diam (mm) | Glass After | Coating Preset | Stop |
| ---: | ---: | ---: | ---: | --- | --- | :---: |
| `0` | `+58.0` | `6.5` | `22.0` | `N_BK7` | `VintageAmber_SingleCoat` | No |
| `1` | `-52.0` | `3.0` | `22.0` | `N_SF11` | `Uncoated` (cemented) | No |
| `2` | `-180.0` | `24.0` | `21.0` | `Air` | `VintageAmber_SingleCoat` | No |
| `3` | `0.0` (Planar) | `22.0` | `18.0` | `Air` | `Uncoated` | **Yes** |
| `4` | `+68.0` | `5.5` | `19.5` | `N_BK7` | `VintageAmber_SingleCoat` | No |
| `5` | `-75.0` | `2.0` | `19.0` | `Air` | `VintageAmber_SingleCoat` | No |
| `6` | `-62.0` | `2.8` | `18.5` | `N_SF11` | `VintageAmber_SingleCoat` | No |
| `7` | `+220.0` | `52.0` | `18.5` | `Air` | `VintageAmber_SingleCoat` | No |

#### C. Front Cylindrical Anamorphic 40mm Assembly (`makeAnamorphic40mm`)

| Surf # | $R_x$ (mm) | $R_y$ (mm) | Thickness $t$ (mm) | Semi-Diam (mm) | Glass After | Coating Preset | Stop |
| ---: | ---: | ---: | ---: | ---: | --- | --- | :---: |
| `0` | `-42.0` | `1e9` (flat $Y$) | `3.0` | `18.0` | `N_BK7` | `SingleLayer_MgF2` | No |
| `1` | `0.0` | `1e9` (flat $Y$) | `12.0` | `18.0` | `Air` | `SingleLayer_MgF2` | No |
| `2` | `+68.0` | `1e9` (flat $Y$) | `4.5` | `18.0` | `N_BK7` | `SingleLayer_MgF2` | No |
| `3` | `0.0` | `1e9` (flat $Y$) | `6.0` | `18.0` | `Air` | `SingleLayer_MgF2` | No |
| `4` | `+25.6` | `0.0` (sphere) | `3.8` | `12.0` | `N_BK7` | `SingleLayer_MgF2` | **Yes** |
| `5` | `-23.0` | `0.0` (sphere) | `2.0` | `12.0` | `N_SF11` | `Uncoated` | No |
| `6` | `-47.6` | `0.0` (sphere) | `36.0` | `12.0` | `Air` | `SingleLayer_MgF2` | No |

### 9.2 Exact 3×3 DIR Inter-Image Matrices & Spectral Peaks of Built-In Emulsions

| Emulsion Stock | Ag-Halide Sensitivity Peaks $(B, G, R)$ nm | CMY Side-Absorption Scale | `dirRow0` (Cyan) | `dirRow1` (Magenta) | `dirRow2` (Yellow) |
| --- | --- | ---: | --- | --- | --- |
| `KodakVision3_500T_5219` | `445 / 546 / 642` ($\sigma$: `28/32/30`) | `0.85` | `[+1.12, -0.08, -0.04]` | `[-0.05, +1.10, -0.05]` | `[-0.03, -0.06, +1.09]` |
| `KodakVision3_250D_5207` | `446 / 545 / 638` ($\sigma$: `28/32/30`) | `0.80` | `[+1.10, -0.06, -0.04]` | `[-0.04, +1.09, -0.05]` | `[-0.03, -0.05, +1.08]` |
| `KodakPortra_400_C41` | `444 / 542 / 634` ($\sigma$: `28/32/30`) | `0.90` | `[+1.06, -0.04, -0.02]` | `[-0.03, +1.07, -0.04]` | `[-0.02, -0.04, +1.06]` |
| `FujiVelvia_50_E6` | `442 / 544 / 644` ($\sigma$: `24/26/24`) | `0.45` | `[+1.28, -0.16, -0.12]` | `[-0.10, +1.24, -0.14]` | `[-0.08, -0.12, +1.22]` |
| `KodakEktachrome_100D_E6` | `445 / 545 / 640` ($\sigma$: `26/28/26`) | `0.60` | `[+1.18, -0.10, -0.08]` | `[-0.07, +1.16, -0.09]` | `[-0.05, -0.08, +1.15]` |
| `Technicolor_3Strip_IV` | `448 / 540 / 642` ($\sigma$: `22/24/22`) | **`0.22`** | `[+1.32, -0.18, -0.14]` | `[-0.12, +1.24, -0.12]` | `[-0.10, -0.14, +1.26]` |
| `KodakDoubleX_5222_BW` | `440 / 545 / 628` (Panchromatic mono) | `1.00` (N/A) | Monochrome $0.26 R + 0.56 G + 0.18 B$ | — | — |
| `IlfordHP5_Plus_400_BW` | `442 / 545 / 635` (Panchromatic mono) | `1.00` (N/A) | Monochrome $0.26 R + 0.56 G + 0.18 B$ | — | — |

### 9.3 Complete Fluent Verb & Query Reference Matrix (`CinemaCameraController`)

| Category | Method Signature | Effect & Zero-Alloc Guarantee |
| --- | --- | --- |
| **Pose & Framing** | `setPose(pose)` · `lookAt(eyeCm, targetCm, rollRad)` | Updates world pose & syncs optical `CameraLens` (`0` allocs) |
| **Shutter** | `setFrameRateFps(fps)` · `snapShutterAngleDeg(deg)` · `snapShutterSeconds(sec)` · `snapShutterFraction(num, den)` · `pullShutterAngleDeg(deg, dur)` | Enforces exact $\theta = 360 \cdot \text{fps} \cdot t$ & rebalances exposure triangle |
| **Aperture & EV** | `setExposureMode(mode, lock)` · `setApertureTStop(t)` · `setApertureFStop(f)` · `pullApertureTStop(t, dur)` · `setIso(iso)` · `setExposureBiasEv(ev)` · `setInternalNdStops(stops)` · `setMaxInternalNdStops(max)` · `lockExposureNow()` | Log₂ smooth T-stop pulls, ARRI/VENICE eND invariance, AutoISO & AutoMeteredEV |
| **Focus & Zoom** | `focusOnWorldPoint(posCm, mode)` · `focusAtHyperfocal()` · `rackFocusTo(distM, dur)` · `zoomToMm(mm, instant)` · `dollyZoom(subjCm, f0, f1, dur, roll)` | Motorized zoom, AF/rack focus & focus-breathing-exact Vertigo dolly-zoom |
| **Bench, Bokeh, Filters & Film** | `setBokehStyle(style, blades, curv, catsEye)` · `applyOpticalBenchProfile(rep, design, cat)` · `mountFilter(id, str, p0, p1)` · `clearFilters()` · `loadEmulsion(id, push, bleach, wet, blend)` · `loadCustomEmulsion(em, blend)` | Compiles bench report, 32-band filter tray & film stock directly into runtime PODs |
| **Saved Shots** | `saveShot(name)` · `transitionToShot(name, dur)` | 16 inline named bookmarks (`32 B` names); $C^2$ quintic multi-domain blend |
| **Stepping & Export** | `step(dt, meteredLuma)` · `stepWithLumaGrid(dt, grid, w, h)` · `syncToDirector(dir, layer)` · `buildGpuOpticsPacket(w, h, ctx)` | `< 2.0 µs/frame`, `0` heap allocations; folds internal eND into GPU packet |
| **DP Readouts** | `nearSharpM()` · `farSharpM()` · `hyperfocalM()` · `depthOfFieldM()` · `effectiveShutterSeconds()` · `effectiveShutterFraction()` · `matteBoxNdStops()` · `internalNdStops()` · `currentNdStops()` · `currentEv100()` · `totalExposureMultiplier()` | Real-time slate & viewfinder telemetry |

### 9.4 Sparse Project Override Example (`Camera/CinemaLab/cinema_camera_controller_config.json`)

```json
{
  "schema_version": 1,
  "camera": {
    "focal_length_mm": 85.0,
    "t_stop": 1.4
  },
  "exposure_triangle": {
    "mode": "aperture_priority_auto_nd",
    "max_internal_nd_stops": 12.0
  }
}
```

When layered via `ConfigRegistry::addOverrideSearchRoot(overrideRoot)`, all untouched keys (`sensor_format`, `shutter_angle_deg`, `frame_rate_fps`, `look.*`, etc.) inherit cleanly from the base engine configuration while preserving strict schema enforcement.

---

## 10. Worked Lab Derivations & Numerical Calibration Tables

### 10.1 Quarter-Half-Quarter (`BroadbandAR_3Layer_QHQ`) Coating Thickness Derivation @ `550 nm`

`CoatingStack::preset(CoatingPresetId::BroadbandAR_3Layer_QHQ, 550.0)` builds the canonical 3-layer broadband cinema anti-reflection stack (`Air | MgF2 (1×QW) | ZrO2 (2×QW) | Al2O3 (1×QW) | Glass`):

1. **Layer 1 — $\text{MgF}_2$ (`quarterWaveMultiple = 1.0`, $n(550) = 1.3800$):**
   $$d_1 = \frac{1.0 \times 550.0}{4 \times 1.3800} = \mathbf{99.638\text{ nm}}$$
2. **Layer 2 — $\text{ZrO}_2$ (`quarterWaveMultiple = 2.0` half-wave flattener, $n(550) = 2.0600$):**
   $$d_2 = \frac{2.0 \times 550.0}{4 \times 2.0600} = \mathbf{133.495\text{ nm}}$$
3. **Layer 3 — $\text{Al}_2\text{O}_3$ (`quarterWaveMultiple = 1.0` substrate coupler, $n(550) = 1.6850$):**
   $$d_3 = \frac{1.0 \times 550.0}{4 \times 1.6850} = \mathbf{81.602\text{ nm}}$$

Because the middle half-wave $\text{ZrO}_2$ layer is optically "absent" at $\lambda_0 = 550\text{ nm}$ ($\delta_2 = \pi$) while introducing compensating phase dispersion away from $550\text{ nm}$, reflectance on Schott `N_BK7` stays strictly **$< 0.5\%$** across the entire `450–650 nm` visible spectrum (vs. `4.24%` uncoated and `1.265%` single-layer $\text{MgF}_2$).

### 10.2 Fraunhofer Cemented Achromatic Doublet (`N_BK7` + `N_SF11`) Power Split

For an achromatic doublet of focal length $f = 50.0\text{ mm}$ ($\phi = 0.02\text{ mm}^{-1}$) combining `N_BK7` ($V_1 = 64.17$, $n_1 = 1.5168$) and `N_SF11` ($V_2 = 25.68$, $n_2 = 1.7847$):

$$\phi_1 = \phi \frac{V_1}{V_1 - V_2} = 0.02 \times \frac{64.17}{38.49} = +0.03334\text{ mm}^{-1}, \qquad \phi_2 = -\phi \frac{V_2}{V_1 - V_2} = -0.01334\text{ mm}^{-1}$$

Dividing by $(n_k - 1)$ yields the curvature differences:
$$c_1 - c_2 = \frac{\phi_1}{0.5168} = +0.06451\text{ mm}^{-1}, \qquad c_2 - c_3 = \frac{\phi_2}{0.7847} = -0.01700\text{ mm}^{-1}$$

`BenchLensDesign::makeAchromaticDoublet(50.0)` refines the thick-glass Fraunhofer zero-spherical bending to $R_1 = +32.0\text{ mm}$, $R_2 = -28.8\text{ mm}$ (cemented interface), $R_3 = -59.5\text{ mm}$ — cutting longitudinal chromatic aberration `|zFocusF - zFocusC|` by **`> 4×`** (typically `> 6×`) while halving the polychromatic RMS spot radius relative to `makeCrownSinglet(50.0)`.

### 10.3 Electronic Variable ND (`AperturePriority_AutoND`) Exact `T/4.0 → T/1.4142` Pull Derivation

Consider `CinemaCameraController` anchored at `T/4.0`, `1/48 s` (`180°` @ 24 fps), `ISO 800`, `matteBoxND = 0`, `internalND = 0`:
1. **Initial $\text{EV}_{100}$:**
   $$\text{EV}_{100,\text{init}} = \log_2\!\left(\frac{4.0^2}{1/48}\right) - \log_2\!\left(\frac{800}{100}\right) = \log_2(768) - 3.0 = 9.58496 - 3.0 = \mathbf{6.58496}$$
2. **Pulling Aperture to $T = \sqrt{2} = 1.41421356$ (`pullApertureTStop(kSqrt2, 1.0f)`):**
   - Optical opening increases by $\log_2(4.0^2 / 2.0) = \log_2(8) = \mathbf{+3.000\text{ stops}}$ of light!
   - `rebalanceExposureTriangle()` computes `evWithoutIntNd = 6.58496 - 3.000 = 3.58496`.
   - `neededNd = lockedTargetEv100_ - evWithoutIntNd = +3.000` stops → `internalNdStops_ = 3.000`.
   - `buildCombinedFilterStack()` adds `3.000 * kNdDensityPerStop` (`0.90309 OD`) to the GPU `NeutralDensity` filter slot.
   - Result: both CPU `totalExposureMultiplier()` and GPU `pkt.composite.exposureAndSplit0.x` remain invariant to **`< 10⁻⁴`** on all 60 frames, while background Circle of Confusion at `10.0 m` (focused at `2.5 m`) blooms by exact factor $4.0 / \sqrt{2} = \mathbf{2.8284\times}$!

### 10.4 Hitchcock / Vertigo Dolly-Zoom (`35 mm → 105 mm` over `2.0 s`) Worked Progression

Starting at $d_0 = 300\text{ cm}$ ($3.0\text{ m}$) with Full Frame `36×24 mm` sensor and `focusBreathingStrength = 0.35`:

| Time $t$ (s) | Quintic $s(u)$ | Nominal Focal $f(t)$ (mm) | Compensated Distance $d(t)$ (cm) | Focus Lock $z_{\text{focus}}$ (m) | Subject Angular Height Error |
| ---: | ---: | ---: | ---: | ---: | ---: |
| `0.00` | `0.0000` | `35.00` | `300.0` | `3.00` | `0.00000%` |
| `0.50` | `0.1035` | `39.22` | `~336.1` | `~3.36` | `< 0.001%` |
| `1.00` | `0.5000` | `60.62` | `~519.6` | `~5.20` | `< 0.001%` |
| `1.50` | `0.8965` | `93.71` | `~803.2` | `~8.03` | `< 0.001%` |
| `2.00` | `1.0000` | `105.00` | `~900.0` (`~3.0×`) | `~9.00` | `< 0.001%` |

Note that interpolating focal length in **$\log_2$ space** (`exp2(lerp(log2(35), log2(105), s))`) produces geometric midpoint $\sqrt{35 \times 105} = 60.62\text{ mm}$ at $t = 1.0\text{ s}$ instead of arithmetic `70 mm`, ensuring constant perceived magnification rate throughout the move.

### 10.5 Diffusion Black-Floor Comparison (`PhysicalFilterSpec::simulateShadowLuma`)

Evaluating `simulateShadowLuma(darkLuma = 0.02, surroundLuma = 1.00)` (`darkLuma + psfShadowLift * 0.22 * (surround - dark) + psfBloomStrength * psfShadowLift * 0.08 * surround`):

| Filter Preset | `psfBloomStrength` | `psfShadowLift` | Resulting Dark Shadow Luma (from `0.020`) | Shadow Lift Delta |
| --- | ---: | ---: | ---: | ---: |
| `BlackProMist_1_8` | `0.16` | `0.01` | `0.0223` | `+0.0023` (blacks intact) |
| `BlackProMist_1_4` | `0.30` | `0.02` | `0.0248` | `+0.0048` |
| `BlackProMist_1_2` | `0.50` | `0.04` | **`0.0302`** | **`+0.0102`** |
| `Satin_1_2` | `0.38` | `0.09` | `0.0422` | `+0.0222` |
| `Glimmerglass_1_2` | `0.40` | `0.18` | `0.0646` | `+0.0446` |
| `WhiteProMist_1_4` | `0.32` | `0.22` | `0.0731` | `+0.0531` |
| `WhiteProMist_1_2` | `0.54` | `0.36` | **`0.1132`** | **`+0.0932`** (`> 9×` higher lift!) |

---

## 11. CPU Struct Memory Footprints, Emulsion Compilation Mapping & Zero-Alloc Contract

### 11.1 Runtime Struct Footprints & Zero-Allocation Design Invariants

Every runtime object touched inside `CinemaCameraController::step(...)`, `saveShot(...)`, `transitionToShot(...)`, `mountFilter(...)`, `loadEmulsion(...)`, and `buildGpuOpticsPacket(...)` avoids `std::string`, `std::vector`, and heap indirections entirely:

| Struct / Class | Key Inline Storage | Steady-State Heap Allocations | Notes |
| --- | --- | ---: | --- |
| `MountedPhysicalFilter` | `PhysicalFilterId` + 3 `uint8_t` pads + 3 `float`s (`16 B`) | `0` | Trivially copyable fixed matte-box slot |
| `PhysicalFilterTray` | `std::array<MountedPhysicalFilter, kMaxOpticalFilters>` + `uint32_t count_` | `0` | Inline fixed tray, `compile()` returns POD by value |
| `CompiledFilterTray` | `OpticalFilterStack` (`264 B`) + `float[32]` (`128 B`) + `simd_float3` + 5 `float`s + `PrismEffectParams` (`16 B`) | `0` | Complete 32-band spectral & GPU filter cache |
| `BokehStyleSettings` | `BokehStyle` + `uint8_t blades` + 5 `float`s (`24 B`) | `0` | Trivially copyable POD |
| `ShutterFraction` | 4 `float`s (`16 B`) | `0` | `numerator`, `denominator`, `seconds`, `angleDeg` |
| `CinemaCameraController::SavedShot` | `std::array<char, 32>` fixed name + `CameraPose` + `PhysicalLensState` + `PhysicalFilterTray` + `OpticalFilterStack` + `FilmStockState` + `BokehStyleSettings` + exposure state | `0` | Stored inline in `std::array<SavedShot, 16>` — `saveShot()` & `transitionToShot()` use `std::memcpy` with zero allocations! |
| `CinemaCameraController::rebuildFilmStockFromActiveEmulsion()` | Reads `const PhotochemicalEmulsion&` by reference without copying its `std::string name` | `0` | Explicitly avoids temporary `PhotochemicalEmulsion` copies on hot-path `loadEmulsion()` calls |

### 11.2 Exact Emulsion-to-`FilmStockState` Compilation Mapping (`FilmEmulsionLab::compileToFilmStockState`)

When `CinemaCameraController::loadEmulsion(...)` or `FilmEmulsionLab::compileToFilmStockState(...)` compiles a lab emulsion into the `52 B` runtime `FilmStockState`, every laboratory process parameter maps deterministically:

| `FilmStockState` Field | Compilation Formula from `PhotochemicalEmulsion` + `SensorGate` | Clamp Range |
| --- | --- | --- |
| `stockId` | `em.gpuFallbackStock` (`KodakVision3_500T`, `KodakVision3_250D`, `FujiEterna_500T`, `Kodachrome_64`, `Technicolor_3Strip`, `KodakDoubleX_5222`) | Enum |
| `blendWeight` | `blendWeight` | `[0.0, 1.0]` |
| `midExposureShiftEv` | `pushPullStops` | `[-2.0, +2.0]` |
| `printContrastScale` | `(1.0 + 0.14 * push) * (1.0 + 0.45 * bleach)` | `[0.35, 2.80]` |
| `saturationScale` | `0.0` if `SilverGelatin_BW`, else `1.0 - 0.55 * bleach` | `[0.10, 2.20]` (color) |
| `dMinOffset` | `max(push, 0.0) * 0.004 + baseScratchScatter * (1.0 - wetGate) * 0.015` | `>= 0.0` |
| `halationStrength` | `em.halationStrength * 4.0` (`enableHalation = halationStrength > 1e-4`) | `[0.0, 4.0]` |
| `halationThreshold` | `max(em.halationThreshold, 0.1)` | `>= 0.1` |
| `grainStrength` | `em.grain.formatScaledAmplitude(sensor, activeIso, em.nativeIso, push) / 0.030` | `[0.0, 4.0]` |
| `grainScale` | `(clumpSizeUm / 12.0) * (referenceGateWidthMm / max(sensor.widthMm, 8.0))` | `[0.5, 3.5]` |

---

## 12. Complete Curated Preset Recipes, Overlay Audit Rules & Cross-Subsystem Composition

### 12.1 Reference Preset JSONs (`Engine/Presets/Subsystems/CinemaLab/`)

#### `OpticalBench_VintageDecentered`
```json
{
  "schema_version": 1,
  "analyzer": {
    "pupil_grid_resolution": 19,
    "off_axis_field_angle_deg": 9.0,
    "default_coating_preset": "vintage_amber_single_coat"
  },
  "vintage_flaws": {
    "decenter_x_mm": 0.45,
    "decenter_y_mm": -0.18,
    "tilt_x_rad": 0.008,
    "tilt_y_rad": -0.012,
    "internal_balsam_haze": 0.24,
    "micro_scratch_flare": 0.35,
    "micro_scratch_angle_rad": 0.42,
    "aperture_blade_asymmetry": 0.22,
    "aperture_asymmetry_angle_rad": 0.65,
    "decentered_surface_index": 0
  }
}
```

#### `FilmLab_Technicolor_WetGate`
```json
{
  "schema_version": 1,
  "emulsion_lab": {
    "default_emulsion": "technicolor_3strip_iv",
    "push_pull_stops": 0.25,
    "bleach_bypass_mix": 0.0,
    "wet_gate_scratch_healing": 1.0,
    "film_blend_weight": 1.0
  },
  "filter_catalog": {
    "default_diffusion_filter": "black_pro_mist_1_8",
    "default_diffusion_strength": 0.65
  }
}
```

#### `Controller_CombatCrisp_1over500`
```json
{
  "schema_version": 1,
  "camera": {
    "sensor_format": "full_frame_36x24",
    "focal_length_mm": 35.0,
    "t_stop": 2.8,
    "frame_rate_fps": 24.0,
    "shutter_angle_deg": 17.28
  },
  "exposure_triangle": {
    "mode": "shutter_priority_auto_nd",
    "iso": 1600.0,
    "max_internal_nd_stops": 10.0
  },
  "look": {
    "bokeh_style": "neutral_round",
    "iris_blades": 11,
    "iris_blade_curvature": 0.65,
    "default_emulsion": "kodak_vision3_250d_5207",
    "film_blend_weight": 0.35,
    "dof_max_coc_px": 10.0
  }
}
```

### 12.2 Strict Overlay Subset Audit Contract

Every preset directory under `Engine/Presets/Subsystems/CinemaLab/` is continuously audited by `CinemaLabAndControllerTest.cpp` (`Suite 5c`) against three invariants:
1. **Strict Manifest Identity:** `preset_manifest.json` must parse cleanly with `schema_version == 1`, `id == "Subsystems/CinemaLab/<PresetName>"`, and non-empty `overridden_modules`.
2. **Exact Subset & Kind Parity:** Every JSON key in every sparse overlay file must exist in the corresponding base `Engine/Config/` schema with identical JSON value kind (object, number, string, bool) — catching typos or stale schema keys immediately.
3. **Live Registry Convergence:** Applying `ConfigRegistry::addOverrideSearchRoot(presetDir)` must parse cleanly through `fromConfig()` and drive observable runtime metrics (e.g., `Controller_CombatCrisp_1over500` constructs a `CinemaCameraController` whose `effectiveShutterFraction().denominator == 500.0f ± 0.1f`).

### 12.3 Composing `CinemaLab` with `CinemaFrontier` and `TracksAndFollow`

- **With `CameraDirector` (`Engine/Camera/CameraDirector.hpp`):** Call `ctrl.syncToDirector(director, CameraLayerKind::CinematicRail)` to push pose, `PhysicalLensState`, combined matte-box + eND `OpticalFilterStack`, and `FilmStockState` seamlessly into OrraMetal's multi-layer priority director.
- **With `TracksAndFollow` (`Engine/Camera/TracksAndFollow/`):** Let `OneShotCameraDirector` own world-space camera pose (`CameraPose`), feed that pose into `ctrl.setPose(evaluatedPose)`, and let `CinemaCameraController` own shutter cadence, electronic variable ND, matte-box glass, and film emulsion — keeping spatial camera choreography cleanly decoupled from optical and photometric craft.
- **With `CinemaFrontier` (`Engine/Camera/CinemaFrontier/`):** Use `OpticalBenchAnalyzer` to verify glass dispersion, coating stacks, and MTF curves before authoring custom `LensPrescription` surfaces for `MultiElementLensPipeline`.

---

## 13. Field-by-Field Struct API Reference & Optical Bench Diagnostic Interpretation Guide

### 13.1 `OpticalBenchReport` & `BokehProfileSummary` Field Reference (`OpticalBenchAndMtfLab.hpp`)

| Struct & Member | Type | Unit | Exact Meaning & Physical Derivation |
| --- | --- | --- | --- |
| `OpticalBenchReport::effectiveFocalLengthMm` | `double` | `mm` | Horizontal ($X$-meridian) paraxial focal length at Fraunhofer $d$-line (`587.56 nm`) |
| `OpticalBenchReport::effectiveFocalLengthYMm` | `double` | `mm` | Vertical ($Y$-meridian) paraxial focal length (differs from $X$ on cylindrical anamorphics!) |
| `OpticalBenchReport::backFocalLengthMm` | `double` | `mm` | Axial distance from last surface vertex to paraxial focus $z_{\text{parax},d}$ |
| `OpticalBenchReport::bestFocusImageZMm` | `double` | `mm` | Closed-form polychromatic minimum-RMS image plane $z^*$ along $+Z$ |
| `OpticalBenchReport::effectiveFNumber` | `double` | `f/#` | Geometric aperture ratio $\text{EFL} / (2 \, r_{\text{ep}})$ |
| `OpticalBenchReport::effectiveTStop` | `double` | `T/#` | Photometric speed $f/\#_{\text{eff}} / \sqrt{\overline{T}_{\text{coating}}}$ |
| `OpticalBenchReport::meanCoatingTransmission` | `double` | `[0.1, 1.0]` | Mean ray transmission across Abeles thin-film interfaces + Beer-Lambert glass + balsam haze |
| `OpticalBenchReport::longitudinalSphericalMm` | `double` | `mm` | Marginal ($0.85\,r_{\text{ep}}$) focus minus paraxial ($0.04\,r_{\text{ep}}$) focus ($z_{\text{marg}} - z_{\text{parax}}$) |
| `OpticalBenchReport::longitudinalChromaticMm` | `double` | `mm` | Primary axial color shift $z_{\text{focus}}(486.13\text{ nm}) - z_{\text{focus}}(656.27\text{ nm})$ |
| `OpticalBenchReport::rmsSpotRadiusOnAxisUm` | `double` | `µm` | Weighted polychromatic RMS spot radius at `bestFocusImageZMm` |
| `OpticalBenchReport::geoSpotRadiusOnAxisUm` | `double` | `µm` | Maximum geometric ray radius from spot centroid at `bestFocusImageZMm` |
| `OpticalBenchReport::rmsSpotRadiusSagittalUm` | `double` | `µm` | Off-axis ($+\theta_X$) RMS spot spread along $Y$ (sagittal plane) |
| `OpticalBenchReport::rmsSpotRadiusTangentialUm` | `double` | `µm` | Off-axis ($+\theta_X$) RMS spot spread along $X$ (tangential/meridional plane) |
| `OpticalBenchReport::offAxisPlusFieldRmsUm` | `double` | `µm` | Total RMS spot radius at $+\theta_X$ |
| `OpticalBenchReport::offAxisMinusFieldRmsUm` | `double` | `µm` | Total RMS spot radius at $-\theta_X$ |
| `OpticalBenchReport::comaAsymmetryUm` | `double` | `µm` | $|\text{RMS}_+ - \text{RMS}_-| + 0.5\,|\bar{x}_+ + \bar{x}_-| \times 1000$ (detects decentering & tilt!) |
| `OpticalBenchReport::onAxisMtf` | `MtfBandMetrics` | `[0, 1]` | On-axis MTF at `10`, `30`, `50`, and `100 lp/mm` (with optional diffraction envelope) |
| `OpticalBenchReport::offAxisSagittalMtf` | `MtfBandMetrics` | `[0, 1]` | Off-axis sagittal ($Y$) MTF at `10 / 30 / 50 / 100 lp/mm` |
| `OpticalBenchReport::offAxisTangentialMtf` | `MtfBandMetrics` | `[0, 1]` | Off-axis tangential ($X$) MTF at `10 / 30 / 50 / 100 lp/mm` |
| `OpticalBenchReport::coatingReflectionTintRgb` | `simd_float3` | Linear RGB | Peak-normalized D65 CIE 1931 reflection sheen of front element coating |
| `OpticalBenchReport::raysTraced` / `raysTransmitted` | `uint32_t` | count | Polychromatic entrance-pupil ray trace & aperture transmission totals |
| `BokehProfileSummary::ringIntensity` | `float` | `[0.05, 1.0]` | Derived from `abs(longitudinalSphericalMm) * 0.45` — drives soap-bubble rim strength |
| `BokehProfileSummary::swirlStrength` | `float` | `[0.0, 1.0]` | Derived from off-axis sagittal/tangential astigmatism ratio `1.5 * |rmsTan - rmsSag| / (rmsTan + rmsSag)` |
| `BokehProfileSummary::catsEyeVignette` | `float` | `[0.0, 1.0]` | Mechanical exit-pupil clipping `0.20 + 0.35 * (2.0 / max(effectiveFNumber, 1.0))` |
| `BokehProfileSummary::anamorphicRatio` | `float` | `[1.0, 3.0]` | Max of authored `anamorphicSqueeze` and measured `effectiveFocalLengthYMm / effectiveFocalLengthMm` |

### 13.2 `OpticalBenchAnalyzer::exportPhysicalLensState` Mapping Rules

| Exported `PhysicalLensState` Field | Derivation from `OpticalBenchReport` & `BenchLensDesign` |
| --- | --- |
| `focalLengthMm`, `minFocalMm`, `maxFocalMm`, `targetFocalMm` | Clamped `rep.effectiveFocalLengthMm` into `[kLensMinFocalMm, kLensMaxFocalMm]` |
| `apertureFStop` | Clamped `rep.effectiveFNumber` into `[0.7, 64.0]` |
| `opticalTransmission` | Clamped `rep.meanCoatingTransmission` into `[0.2, 1.0]` |
| `anamorphicSqueeze` | Clamped `rep.bokehSummary.anamorphicRatio` into `[1.0, 3.0]` |
| `mechanicalVignetteStrength` | Clamped `rep.bokehSummary.catsEyeVignette` into `[0.0, 1.5]` |
| `abbeNumberVd` | Arithmetic mean of `catalog.abbeNumberVd(surf.glassAfter)` across all non-air surfaces (`64.17` fallback) |
| `longitudinalCaStrength` | `clamp((|longitudinalChromaticMm| / max(EFL, 1.0)) * 25.0, 0.02, 2.5)` |
| `lateralCaStrength` | `clamp((|longitudinalChromaticMm| / max(EFL, 1.0)) * 18.0 + 0.05, 0.02, 2.5)` |

### 13.3 Optical Bench Diagnostic Interpretation Bands (Cinema Production Reference)

| Bench Metric | Modern Apochromatic Cine Prime | Classic Vintage Cinema Prime | Uncorrected / Flawed Experimental Glass |
| --- | --- | --- | --- |
| **On-Axis `MTF @ 30 lp/mm`** | `> 0.70` (razor 4K/6K bite) | `0.45 – 0.68` (organic skin rendering) | `< 0.35` (dreamy spherical glow) |
| **On-Axis `RMS Spot Radius`** | `< 12 µm` (sub-2-pixel on 35mm 4K) | `15 – 45 µm` | `> 60 µm` (pronounced spherical halo) |
| **`|longitudinalChromaticMm|`** | `< 0.05 mm` (ED / `CaF2` apochromat) | `0.08 – 0.25 mm` (classic achromat) | `> 0.60 mm` (uncorrected crown singlet) |
| **`comaAsymmetryUm`** | `< 0.1 µm` (centered tolerance) | `2 – 15 µm` (gentle vintage wear) | `> 15 µm` (visibly decentered / tilted element) |
| **`meanCoatingTransmission`** | `> 0.94` (3-layer QHQ / 5-layer MC) | `0.84 – 0.92` (single-layer $\text{MgF}_2$) | `< 0.80` (uncoated / heavy balsam haze) |
| **`T-Stop - f-Stop` Gap** | `< 0.10` stops | `0.15 – 0.35` stops | `> 0.40` stops |

### 13.4 `PhotochemicalEmulsion` & `EmulsionEvaluationResult` Reference (`PhotochemicalFilmAndFilterLab.hpp`)

| Member | Type | Role in 32-Band Spectral Evaluation |
| --- | --- | --- |
| `sensitivity{Blue,Green,Red}32` | `std::array<float, 32>` | Silver-halide spectral sensitization curves across `380–780 nm` (`12.5 nm` steps) |
| `dyeAbsorption{Cyan,Magenta,Yellow}32` | `std::array<float, 32>` | Beer-Lambert subtractive dye absorption cross-sections (lower side-absorption = purer separation, e.g. `0.22` for Technicolor 3-Strip) |
| `dMinRgb`, `dMaxRgb`, `gammaRgb`, `midLogERgb` | `simd_float3` | Per-layer Hurter-Driffield characteristic density curve anchors |
| `toeStrengthRgb`, `shoulderStrengthRgb` | `simd_float3` | Asymmetric shadow-toe and highlight-shoulder slope softening factors |
| `dirRow0`, `dirRow1`, `dirRow2` | `simd_float3` | $3 \times 3$ Developer Inhibitor Releasing (DIR) dye-coupler inter-image matrix |
| `pushPullStops`, `bleachBypassMix`, `wetGateScratchHealing` | `float` | Default bath overrides (superseded when `LabProcessOverrides::useOverrides == true`) |
| `EmulsionEvaluationResult::linearRgb` | `simd_float3` | D65-balanced positive projected linear Rec. 709 RGB |
| `EmulsionEvaluationResult::cmyDyeDensities` | `simd_float3` | Post-DIR, post-bleach attenuated `(D_C, D_M, D_Y)` dye densities |
| `EmulsionEvaluationResult::silverRetentionDensity` | `float` | Retained neutral metallic silver density $D_{\text{Ag}}$ from bleach bypass (or full B&W density) |
| `EmulsionEvaluationResult::residualScratchScatter` | `float` | Remaining dry-gate base scatter `baseScratchScatter * (1 - wetGateScratchHealing)` |

### 13.5 `AutoMeteredEV` Split-Range Strategy (Base-ISO + Electronic Variable ND vs. Low-Light Auto-ISO)

When `ExposureTriangleMode::AutoMeteredEV` is active, `rebalanceExposureTriangle()` implements authentic digital cinema camera auto-exposure discipline — never raising sensor ISO above `sensor.baseIso` while bright daylight can be absorbed cleanly by electronic variable ND, and only ramping ISO smoothly up to `maxAutoIso` after internal eND drops to `0.0`:

```mermaid
xychart-beta
    title "AutoMeteredEV Electronic ND (Stops) vs. Scene EV100 (T/2.0, 1/48s, Base ISO 800)"
    x-axis "Metered Scene EV100" ["0", "2", "4", "6", "8", "10", "12", "14", "16"]
    y-axis "Internal eND (Stops)" 0 --> 12
    line "Internal eND Stops (0..10)" [0.0, 0.0, 0.0, 1.4, 3.4, 5.4, 7.4, 9.4, 10.0]
```

| Scene Luminance Regime (`EV100` at `T/2.0, 1/48s, Base ISO 800`) | `internalNdStops_` | Active `lens_.iso` | Photometric Behavior |
| --- | ---: | ---: | --- |
| **Deep Night / Candlelight (`EV100 < 4.58`)** | `0.00 stops` | `800 -> 12800` (`minAutoIso..maxAutoIso`) | Zero ND light loss; ISO climbs smoothly to preserve target exposure |
| **Native Base Point (`EV100 = 4.58`)** | `0.00 stops` | `800` (`sensor.baseIso`) | Exact native base ISO with clean unobstructed optical path |
| **Overcast to Bright Sun (`4.58 < EV100 <= 14.58`)** | `0.0 -> 10.0 stops` | Locked at `800` (`baseIso`) | Preserves shallow `T/2.0` depth of field & `180°` motion blur without blowing highlights |
| **Extreme Glare (`EV100 > 14.58`)** | Clamped at `maxInternalNdStops_` (`10.0`) | `800` (locked) | Mount external matte-box `PhysicalFilterId::NeutralDensity` or stop down aperture |

### 13.6 `OpticalSurface` & `PhysicalFilterSpec` Complete Member Reference

| Struct & Member | Type | Default | Role |
| --- | --- | ---: | --- |
| `OpticalSurface::radiusMm` | `double` | `0.0` | $X$-meridian curvature radius ($0$ = planar, $>0$ center to $+Z$, $<0$ center to $-Z$) |
| `OpticalSurface::cylindricalRadiusYMm` | `double` | `0.0` | $0$ = rotationally symmetric; non-zero = toroidal/cylindrical (`1e9` = flat in $Y$) |
| `OpticalSurface::conicK` | `double` | `0.0` | Conic constant ($0$ sphere, $-1$ paraboloid, $<-1$ hyperboloid, $>0$ oblate ellipsoid) |
| `OpticalSurface::asphericA4` / `asphericA6` | `double` | `0.0` | Even polynomial aspheric sag coefficients ($r^4$ and $r^6$ terms) |
| `OpticalSurface::thicknessMm` | `double` | `5.0` | Axial vertex-to-vertex spacing to next surface (mm) |
| `OpticalSurface::semiDiameterMm` | `double` | `15.0` | Clear physical mechanical radius (mm) |
| `OpticalSurface::glassAfter` | `uint32_t` | `GlassId::Air` | Handle into `OpticalGlassCatalog` for the medium after this surface |
| `OpticalSurface::coatingPreset` | `CoatingPresetId` | `BroadbandAR_3Layer_QHQ` | Abeles multi-layer thin-film coating preset applied at this interface |
| `OpticalSurface::isStop` | `bool` | `false` | Marks mechanical iris stop (applies `apertureBladeAsymmetry` azimuthal clipping) |
| `OpticalSurface::decenterXMm` / `decenterYMm` | `double` | `0.0` | Per-surface lateral element decentering (mm), additive with `LensCharacterFlaws` |
| `OpticalSurface::tiltXRad` / `tiltYRad` | `double` | `0.0` | Per-surface angular tilt (rad), additive with `LensCharacterFlaws` |
| `PhysicalFilterSpec::transmission32` | `std::array<float, 32>` | — | Measured spectral transmittance across `380–780 nm` (`12.5 nm` bins) |
| `PhysicalFilterSpec::psfBloomStrength` / `psfThreshold` | `float` | `0.0 / 0.85` | Highlight diffusion halo gain and extraction knee |
| `PhysicalFilterSpec::psfShadowLift` / `psfMicroContrastLoss` | `float` | `0.0 / 0.0` | Veiling black-floor lift and core edge micro-contrast attenuation |
| `PhysicalFilterSpec::nominalStopLoss` / `diopterPower` | `float` | `0.0 / 0.0` | CIE $V(\lambda)$ photometric stop loss and close-up diopter power ($D = 1/f_m$) |
| `PhysicalFilterSpec::polarizerEfficiency` | `float` | `0.94` | Dichroic cross-polarizer Malus extinction efficiency |
| `PhysicalFilterSpec::streakIntensity` / `starPoints` | `float / uint32_t` | `0.0 / 0` | Cylindrical streak glass intensity and starburst diffraction point count (`4/6/8`) |
| `PhysicalFilterSpec::prism` | `PrismEffectParams` | `{0, 0, 0, 0}` | Kaleidoscope facet count, NDC refraction offset, spectral dispersion & rotation angle |



