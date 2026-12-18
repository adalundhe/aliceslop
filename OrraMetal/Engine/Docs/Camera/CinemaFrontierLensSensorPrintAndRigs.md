# OrraMetal Cinema Frontier: Multi-Element Optics, Dual-Gain Sensor, Two-Stage Print & Physical Rigs Manual

> **Scope:** Complete studio-encyclopedic technical reference for OrraMetal's `engine::camera::cinema_frontier` architecture — bridging physical multi-element optical design, thin-film interference coatings, dual-gain cinema sensors, true two-stage negative-to-print photochemical sensitometry, Scheimpflug tilt-shift focus geometry, and mass-inertia camera rigs:
> - **Multi-Element Optical Ray Tracer, 4D Transfer Fit & Pairwise Coating Ghosts:** [MultiElementLensOptics.h](../../Camera/CinemaFrontier/MultiElementLensOptics.h) · [MultiElementLensOptics.hpp](../../Camera/CinemaFrontier/MultiElementLensOptics.hpp) · [MultiElementLensOptics.metal](../../Camera/CinemaFrontier/MultiElementLensOptics.metal) · [multi_element_lens_optics_config.json](../../Config/Camera/CinemaFrontier/multi_element_lens_optics_config.json)
> - **Dual-Gain Sensor, ARRI Sensor Textures, Hasselblad HNCS & Negative-to-Print Pipeline:** [CinemaSensorAndPrint.h](../../Camera/CinemaFrontier/CinemaSensorAndPrint.h) · [CinemaSensorAndPrint.hpp](../../Camera/CinemaFrontier/CinemaSensorAndPrint.hpp) · [CinemaSensorAndPrint.metal](../../Camera/CinemaFrontier/CinemaSensorAndPrint.metal) · [cinema_sensor_and_print_config.json](../../Config/Camera/CinemaFrontier/cinema_sensor_and_print_config.json)
> - **Physical Camera Mount Dynamics, Scheimpflug 3D Focal Plane, Follow-Focus Servo & Bolt Robot:** [CinemaRigAndMotionControl.hpp](../../Camera/CinemaFrontier/CinemaRigAndMotionControl.hpp) · [cinema_rig_and_motion_control_config.json](../../Config/Camera/CinemaFrontier/cinema_rig_and_motion_control_config.json)
> - **Curated DP Preset Stack:** `Engine/Presets/Subsystems/CinemaCameraFrontier/{ARRI_Alexa35_K445_Anamorphic, Cooke_SpeedPanchro_SoapBubble, Hasselblad_MediumFormat_HNCS, Hoytema_Scheimpflug_BleachBypass, IMAX_15Perf_70mm_Print2383}/`
> - **End-to-End Verification Suite:** [CinemaCameraFrontierTest.mm](../../../tests/CinemaCameraFrontierTest.mm) (CPU + live Apple Silicon Metal 3/4 4K GPU proofs compiled with `MTLMathModeSafe`, `MTLMathFloatingPointFunctionsFast`, zero warnings).
> - **Companion Manuals:** [Cinema Camera Optics & Film](CinemaCameraOpticsAndFilm.md) · [Optical Bench, Film Lab & Fluent Controller](OpticalBenchFilmFilterLabAndFluentController.md) · [Tracks, Smart Follow & One-Shot Director](TracksSmartFollowAndOneShotDirector.md) · [StageCraft, Gaffer Haze & Corneal Optics](../Render/StageCraftGafferHazeAndCornealOptics.md)

---

## Table of Contents

1. [Executive Overview, Cinematography Philosophy & Architectural Roofline](#1-executive-overview-cinematography-philosophy--architectural-roofline)
2. [`MultiElementLensOptics`: Sellmeier Glass, Abeles Thin-Film AR, 3D Ray Tracing, 4D Transfer Fit & Pairwise Ghosts](#2-multielementlensoptics-sellmeier-glass-abeles-thin-film-ar-3d-ray-tracing-4d-transfer-fit--pairwise-ghosts)
3. [`CinemaSensorAndPrint`: Dual-Gain 17-Stop ALEV 4, Sensor Textures, HNCS, Two-Stage Print & Selwyn Granularity](#3-cinemasensorandprint-dual-gain-17-stop-alev-4-sensor-textures-hncs-two-stage-print--selwyn-granularity)
4. [`CinemaRigAndMotionControl`: Scheimpflug 3D Focal Plane, 6 Physical Mounts, Bolt Robot & Follow-Focus Servo](#4-cinemarigandmotioncontrol-scheimpflug-3d-focal-plane-6-physical-mounts-bolt-robot--follow-focus-servo)
5. [Exact GPU Struct Byte-Offset Layouts, Metal Binding Tables & Private `MTLHeap` Architecture](#5-exact-gpu-struct-byte-offset-layouts-metal-binding-tables--private-mtlheap-architecture)
6. [Complete Annotated JSON Configuration Reference, Upward Overrides & 5 Curated DP Presets](#6-complete-annotated-json-configuration-reference-upward-overrides--5-curated-dp-presets)
7. [Compilable End-to-End C++20 & Objective-C++ Production Examples](#7-compilable-end-to-end-c20--objective-c-production-examples)
8. [Optical Physics Equations, Invariants, Verification Matrix & Troubleshooting Runbook](#8-optical-physics-equations-invariants-verification-matrix--troubleshooting-runbook)
9. [Exact Surface-by-Surface Prescription Tables, 3×3 DIR Matrices & CPU Struct Byte Maps](#9-exact-surface-by-surface-prescription-tables-33-dir-matrices--cpu-struct-byte-maps)
10. [Deep GPU Kernel Micro-Architecture, Concentric Tap Geometry & Configuration ER Graph](#10-deep-gpu-kernel-micro-architecture-concentric-tap-geometry--configuration-er-graph)
11. [Worked Analytical Derivations, Upward Override Recipes & Curated Preset JSON Snippets](#11-worked-analytical-derivations-upward-override-recipes--curated-preset-json-snippets)

---

## 1. Executive Overview, Cinematography Philosophy & Architectural Roofline

### 1.1 Why First-Principles Cinema Engineering Replaces Generic Post-Processing

Conventional real-time game cameras approximate cinematography with ad-hoc screen-space heuristics: thin-lens radial blur, hand-tinted bloom quads, single-stage S-curve LUTs, uniform Gaussian grain, and spring-arm camera transforms that lack mass or optical coupling. Those approximations break under scrutiny whenever a Director of Photography (DP) asks for authentic cinema behavior:

- **Glass dictates aberrations, not sliders.** Real Cooke Speed Panchro Double-Gauss primes exhibit crown-flint secondary spectrum (`BFL(656 nm) ≈ BFL(486 nm) > BFL(550 nm)`), producing **green longitudinal chromatic aberration (LoCA) behind focus** and **magenta LoCA in front of focus**, paired with under-corrected spherical aberration **soap-bubble caustic bokeh rims** and **magenta-tinted single-layer $\text{MgF}_2$ reflection ghosts**. Modern apochromatic fluorite ($\text{CaF}_2$) primes with 2-layer broadband $\text{MgF}_2/\text{ZrO}_2$ coatings suppress those exact phenomena naturally.
- **Format size dictates physical granularity and depth geometry.** A 15-perf 65mm/70mm IMAX gate ($70.41 \times 52.63\text{ mm}$) carries $2.83\times$ the linear width of 3-perf Super35 ($24.89\text{ mm}$) and $5.62\times$ the width of Super16 ($12.52\text{ mm}$). By **Selwyn's granularity law**, silver-halide RMS grain amplitude and clump diameter scale inversely with linear film gate width — never as a static screen-space constant.
- **Color pipelines are physical chemistry or chromaticity-locked transforms.** Photochemical cinema is a **two-stage optical printing process**: scene exposure (plus red/green film-base halation) develops on a low-gamma negative emulsion ($\gamma \approx 0.60$) with $3 \times 3$ Developer Inhibitor Releasing (DIR) dye-coupler inter-image crosstalk, optionally push/pull processed in ECN-2 chemistry, then contact-printed through negative transmittance $10^{-D_{\text{neg}}}$ onto a high-gamma print stock ($\gamma \approx 2.70$) with optional metallic silver retention (**ENR bleach bypass**). Conversely, Hasselblad Medium Format digital capture (**HNCS**) requires strict **chromaticity-locked highlight rolloff** so skin hues drift $< 1.5^\circ$ across an 8-stop exposure sweep.
- **Physical rigs obey Newtonian inertia and Merklinger optics.** A Steadicam sled ($14.5\text{ kg}$, $0.34\text{ m}$ pendulum arm) attenuates $5.5\text{ Hz}$ operator stride jitter via iso-elastic translational damping and pendulum restoring torque; a Bolt Motion-Control Robot executes $C^2$ quintic trajectories with bit-exact ($0.000000\text{ mm}$) multi-pass VFX repeatability; and a tilted lens standard obeys the **Scheimpflug principle**, keeping a $1.5\text{ m}$ foreground and $40\text{ m}$ horizon simultaneously tack-sharp ($|\text{CoC}| < 0.005\text{ mm}$).

### 1.2 Opt-In Composition & Memory Footprint vs. Unreal Engine 5.9

Every pillar of `engine::camera::cinema_frontier` is **strictly opt-in** and independently composable:
1. Run `MultiElementLensPipeline::encodeStandalone(...)` alone when only physical lens aberrations, LoCA bokeh, Scheimpflug tilt, and pairwise ghosts are desired.
2. Run `CinemaSensorAndPrintPipeline::encodeStandalone(...)` alone when only dual-gain sensor noise, ARRI textures, HNCS, or two-stage photochemical printing is desired.
3. Fuse both via `CinemaSensorAndPrintPipeline::encodeCombinedWithLens(...)` so **zero additional 4K intermediate render targets** are allocated — Wave 1 (`lensPipe.encodePrefilter`) is gated by `needPrefilter = lensPkt.needsQuarterPass || sensorPkt.needsHalationPass || needMicroContrast`, where `needMicroContrast = ((sensorPkt.uniforms.activeFlags & kSensorFlagSensorTexture) != 0u) && (std::abs(sensorPkt.uniforms.sensorQeAndTex.w) > 1e-4f)` ensures ARRI sensor micro-contrast always has a live quarter-res `texQuarterColor` reference even when bokeh and halation are disabled! Wave 2 runs `QuarterBokeh`, `EighthGhostsAndGlare`, and `EighthDualLayerHalation` **concurrently** inside a single `MTLDispatchTypeConcurrent` compute encoder, followed by one fused 4K composite (`frontierCinemaCombinedComposite`).

| Architectural Dimension | OrraMetal `CinemaFrontier` (Verified Target & ABI) | Unreal Engine 5.9 (`CineCamera` + DiaphragmDoF + Bloom + Tonemap) | Advantage |
| --- | --- | --- | --- |
| **4K Working GPU VRAM (`3840×2160`)** | **`~9.98 MiB` total** (`MultiElementLensPipeline` + `CinemaSensorAndPrintPipeline` private placement `MTLHeap`s with Wave-2 aliased 3-level bokeh pyramid `texBokehPyramid_` + shared `GhostPairGpu` buffer; zero steady-state VRAM leaks via pre-built `texBokehPyramidViews_[0..2]`) | **~160 MiB** across multi-pass DoF, half/quarter bloom chains, lens flare & tonemap working RTs | **`16.0×` leaner** (`CinemaCameraFrontierTest.mm` enforces `>= 15×`) |
| **4K Combined GPU Latency (Apple M5 Max)** | **`0.478 ms` p50 live M5 Max** (`CinemaCameraFrontierTest.mm` enforces `p50 < 0.50 ms` on live 4K `RG11B10F` full stack) | **3.0–6.0 ms** across 10–14 disconnected full-res/half-res passes | **~6.3×–12.5× faster** |
| **4D Optical Transfer Fit Footprint** | **`1,152 B`** (`static_assert(sizeof(OpticalTransferFit4D) < 32768u)`) — fits cleanly inside L1 data cache | Not natively supported (no sequential multi-element ray tracer) | L1-resident optical twin |
| **GPU Uniform ABI Footprint** | `MultiElementLensUniforms` = **`320 B`** (2.5 Apple Silicon 128 B cache lines) + `CinemaSensorAndPrintUniforms` = **`384 B`** (3 cache lines) + `GhostPairGpu` = **`48 B/pair`** | Multi-KiB scattered uniform buffers + shader permutations | Constant-buffer zero-copy `setBytes` |
| **Steady-State CPU Heap Allocations** | **`0` bytes / frame** verified over 360-frame stepping of `CinemaRigController::stepMount`, `FollowFocusServo::step`, `evaluateBoltRobotExact`, and both GPU packet builders | Dynamic scene-view proxy & component allocations | Guaranteed 0-alloc hot path |
| **Hard Caps on Optical/Rig Entities** | **Zero arbitrary hard caps** — `max_surfaces_per_lens` (up to `4096`), `max_ghost_pairs` (up to `16384`), `max_custom_film_stocks` (up to `16384`), `max_follow_focus_marks` (up to `65536`), `max_motion_keyframes` (up to `262144`) | Fixed compile-time array caps in post-process structs | Strict upward-configurable schemas |

---

### 1.3 Cinematography Decision Tree: Lens Family, Bokeh, Color Pipeline & Rig Selection (`flowchart TD`)

```mermaid
flowchart TD
    Start["Start CinemaFrontier Look-Dev Session"] --> FormatQ{"Target Sensor Gate &\nOptical Character?"}

    FormatQ -- "Classic 35mm Warmth /\nSoap-Bubble Bokeh" --> LCooke["CookeSpeedPanchro_50mm_T2\n36x24mm | 9-blade | MgF2 1-layer AR\nBokeh: kBokehSoapBubble"]
    FormatQ -- "2.39:1 Scope Widescreen /\nHorizontal Streaks & Oval Bokeh" --> LPana["PanavisionCSeries_40mm_Anamorphic\n24.89x18.66mm | 7-blade | 2.0x Cyl Galilean\nStreaks: Cyan/Amber"]
    FormatQ -- "Modern Apochromatic Neutral /\nClean Large Format" --> LArri["ArriSignaturePrime_47mm_T1_8\n36.7x25.54mm | 11-blade | CaF2 + MgF2/ZrO2\nBokeh: kBokehNeutralModern"]
    FormatQ -- "Medium Format Portrait /\nCreamy Gaussian Bokeh" --> LHass["HasselbladHC_80mm_F2_8_Apodized\n53.4x40mm | 9-blade | Radial ND Apodizer\nBokeh: kBokehApodizedGaussian"]
    FormatQ -- "15-Perf 70mm Epic Scale /\nUltra-Fine Granularity" --> LImax["Imax15Perf_40mm_65mmFormat\n70.41x52.63mm | 11-blade | Retrofocus CaF2\nBokeh: kBokehNeutralModern"]
    FormatQ -- "Bespoke Glass Prescription" --> LCustom["buildCustomPrescription()\nCustom OpticalSurface span\nUp to max_surfaces_per_lens"]

    LCooke --> ColorQ{"Color Science &\nPrint Pipeline Mode?"}
    LPana --> ColorQ
    LArri --> ColorQ
    LHass --> ColorQ
    LImax --> ColorQ
    LCustom --> ColorQ

    ColorQ -- "Two-Stage Negative -> Print\n(Kodak 5219/5207/5222 / Fuji Eterna)" --> PNeg["kColorPipelineNegativeToPrint\nDual-Layer Halation -> Neg H&D -> 3x3 DIR\n-> Print H&D -> Optional Bleach Bypass -> Selwyn Grain"]
    ColorQ -- "Zero Hue-Shift Digital Medium Format\n(Skin Hue Drift < 1.5 deg / 8 stops)" --> PHncs["kColorPipelineHncs\nChromaticity-Locked Radial Clamp\n+ Central Leaf Shutter (0 Rolling Skew)"]
    ColorQ -- "17-Stop Digital Cinema EDR\n(ARRI ALEXA 35 Dual-Gain)" --> PReveal["kColorPipelineArriRevealDualGain\nLogC4 -> Reveal Shoulder + EDR Headroom\n+ Sensor Texture (K445/P429/G522/F568)"]
    ColorQ -- "Diagnostic / Linear Pass-Through" --> PLin["kColorPipelineLinearBypass\nPure Dual-Gain Shot/Read Noise & PRNU"]

    PNeg --> RigQ{"Camera Support &\nFocus Geometry?"}
    PHncs --> RigQ
    PReveal --> RigQ
    PLin --> RigQ

    RigQ -- "Operator Walking / Stride Isolation" --> RSteady["SteadicamGimbal\n14.5kg Sled + Pendulum Roll Inertia"]
    RigQ -- "Sweeping Arcs / Vertical Elevation" --> RCrane["TechnocraneJib\n1.8-9.5m Boom + Libra Remote Head"]
    RigQ -- "Smooth Linear Track + Wheel Chatter" --> RDolly["DollyTrack\n145kg Mass + Rail Joint Impulse"]
    RigQ -- "Visceral Handheld + Tilted PoSF" --> RShould["HeavyShoulderRig_18kg\nDual-Harmonic Breath + Scheimpflug Tilt"]
    RigQ -- "High-Speed Vehicle Chase" --> RPursuit["PursuitArm\nGyro Horizon Lock + Accel Lag"]
    RigQ -- "Multi-Pass Bit-Exact VFX Plates" --> RBolt["BoltMotionControlRobot\nC2 Quintic Keyframes (0.000000 mm diff)"]
```

---

### 1.4 End-to-End Lifecycle State Machine (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> ConfigLoaded: "ConfigRegistry::loadEngine()\n(Strict schema_version=1 + optional Preset Layer)"

    state "CPU Optical Precompute (On Lens/Aperture Change)" as Precompute {
        ConfigLoaded --> PrescriptionBuilt: "LensPrescriptionLibrary / buildCustomPrescription()"
        PrescriptionBuilt --> ParaxialSolved: "computeParaxialMetrics() (ABCD X/Y + R/G/B)"
        ParaxialSolved --> Fit4DCompiled: "fitOpticalTransfer4D() (< 32 KiB POD)"
        Fit4DCompiled --> GhostsTraced: "tracePairwiseCoatingGhosts() (i > j 2-bounce)"
        GhostsTraced --> GhostsUploaded: "uploadGhostPairs() -> MTLBuffer (Shared)"
    }

    state "Zero-Alloc Per-Frame Hot Path (0 Heap Bytes)" as PerFrame {
        GhostsUploaded --> RigStepped: "CinemaRigController::stepMount() / evaluateBoltRobotExact()"
        RigStepped --> FocusResolved: "FollowFocusServo::step() + ScheimpflugFocusPlane"
        FocusResolved --> PacketsBuilt: "buildMultiElementLensGpuPacket() + buildCinemaSensorAndPrintGpuPacket()"

        state "Single Concurrent MTLComputeCommandEncoder" as GpuWaves {
            PacketsBuilt --> Wave1Prefilter: "Wave 1: frontierLensPrefilter (1/4-res HDR + SignedCoC)"
            Wave1Prefilter --> Wave2Concurrent: "MTLBarrierScopeTextures"
            Wave2Concurrent --> Wave3Composite: "MTLBarrierScopeTextures\n(QuarterBokeh || GhostsGlare || DualLayerHalation done)"
            Wave3Composite --> DisplayOut: "frontierCinemaCombinedComposite (4K, FC0 DP Overlays)"
        }
    }

    DisplayOut --> RigStepped: "Next Frame (Zero Re-Trace)"
    DisplayOut --> PrescriptionBuilt: "Lens Swap / Aperture Change / Custom Stock Registration"
```

---

### 1.5 Fused 3-Wave Concurrent Metal Compute Graph & Sequence Timeline (`flowchart LR` & `sequenceDiagram`)

```mermaid
flowchart LR
    subgraph Inputs["4K Scene Inputs (3840x2160)"]
        HDR["texHdrIn\n(RG11B10F / RGBA16F)"]
        DEP["texDepthIn\n(R32Float Reversed-Z)"]
        GHOSTBUF["bufGhostPairs_\n(Shared MTLBuffer, 48 B/pair)"]
    end

    subgraph Wave1["Wave 1: 1/4-Res Optical Prefilter & CoC-Gated Bokeh Pyramid (960x540 -> 240x135, 16x8 TG)"]
        PRE["frontierLensPrefilter\n4x Bilinear (16/16 HDR) + 4x Hardware depth.gather() (16/16 CoC)\n-> RGBA16F texQuarterColor_ (.rgb HDR, .a SignedCoC)"]
        PYR["Wave 1b: frontierLensBokehMip0 + frontierLensBokehDownsample\nCoC-Gated Depth-Aware 3-Level RG11B10F Pyramid\n(Aliased at offWave2 in Private Placement MTLHeap)"]
    end

    subgraph Wave2["Wave 2: Placement-Aliased Bokeh -> Ghosts/Veil || Concurrent Halation"]
        BOK["Wave 2a: frontierLensQuarterBokeh\n(960x540, 16x8 TG)\n21-Tap (1+4+16) Exact 8-Fold Iris Nyquist Mip-Biased Bokeh\n+ 2-Band LoCA + Dual-Baffle Cat's-Eye + Swirl"]
        GHO["Wave 2b: frontierLensGhostsAndGlare\n(480x270, 16x8 TG, runs after QuarterBokeh barrier)\nPairwise (i,j) AR Ghosts + Integrated Veil + Streaks"]
        HAL["Wave 2c: frontierSensorHalationExtract\n(480x270, 16x8 TG)\nTight Green + Wide Red Polyester-Base Scatter"]
    end

    subgraph Wave3["Wave 3: Fused 4K Composite (3840x2160, 16x8 TG)"]
        CMP["frontierCinemaCombinedComposite\nFC0..3 Specialized (objective::project + Sensor Core)\n4D Dist + Lateral CA + Full-Res Small/Med Bokeh (< 3.75 px)\n+ 1x L2 Quarter-CoC gather() & 2x2 Depth-Bilateral Edge Upsample\n-> In-Focus-Gated Micro-Contrast + Post-Distortion Halation (uvG)\n-> PRNU + Dual-Gain Noise -> HNCS / Neg->DIR->Bleach->Print / Reveal\n-> Selwyn Grain + Optional DP Assist/Matte"]
    end

    OUT["texOut\n(3840x2160 RG11B10F / RGBA16F)"]

    HDR --> PRE
    DEP --> PRE
    PRE -->|"Barrier: texQuarterColor_"| PYR
    HDR --> PYR
    DEP --> PYR
    PYR -->|"Barrier: texBokehPyramid_"| BOK
    PRE -->|"texQuarterColor_ (nearest CoC)"| BOK
    PRE -->|"Barrier: texQuarterColor_"| GHO
    BOK -->|"Heap-Alias Barrier (offWave2)"| GHO
    GHOSTBUF --> GHO
    PRE -->|"Barrier: texQuarterColor_"| HAL
    BOK -->|"Barrier: texQuarterBokeh_"| CMP
    GHO -->|"Barrier: texEighthGhosts_"| CMP
    HAL -->|"Barrier: texEighthHalation_"| CMP
    PRE -->|"texQuarterColor_ (L2 CoC Gather + In-Focus Micro-Contrast)"| CMP
    HDR --> CMP
    DEP --> CMP
    CMP --> OUT
```

```mermaid
sequenceDiagram
    autonumber
    participant CPU as "Host CPU (0 Allocs Hot Path)"
    participant Enc as "MTLComputeCommandEncoder (MTLDispatchTypeConcurrent)"
    participant W1 as "Wave 1: frontierLensPrefilter (960x540)"
    participant W2a as "Wave 2a: frontierLensQuarterBokeh (960x540)"
    participant W2b as "Wave 2b: frontierLensGhostsAndGlare (480x270)"
    participant W2c as "Wave 2c: frontierSensorHalationExtract (480x270)"
    participant W3 as "Wave 3: frontierCinemaCombinedComposite (3840x2160)"

    CPU->>CPU: stepMount() + FollowFocus::step() + buildMultiElementLensGpuPacket() + buildCinemaSensorAndPrintGpuPacket()
    CPU->>Enc: computeCommandEncoderWithDispatchType:MTLDispatchTypeConcurrent
    opt lensPkt.needsQuarterPass || sensorPkt.needsHalationPass || needMicroContrast
        Enc->>W1: Dispatch 60x68 TGs (16x8) -> texQuarterColor_ (RGBA16F: 16/16 HDR + 16/16 SignedCoC)
        Enc->>Enc: memoryBarrierWithScope:MTLBarrierScopeTextures
    end
    par Bokeh Pyramid + QuarterBokeh -> Heap-Aliased Ghosts || Concurrent Halation
        opt lensPkt.needsBokehPass
            Enc->>W2a: Wave 1b BokehMip0 + Downsample (3-mip RG11B10F @ offWave2) -> Barrier -> 21-tap QuarterBokeh
        end
        opt lensPkt.needsGhostGlarePass
            Enc->>Enc: memoryBarrierWithScope:MTLBarrierScopeTextures (reuses offWave2 after QuarterBokeh)
            Enc->>W2b: VeilMeasure/Integrate + Dispatch 30x34 TGs (reads bufGhostPairs_) -> texEighthGhosts_
        end
    and
        opt sensorPkt.needsHalationPass
            Enc->>W2c: Dispatch 30x34 TGs (reads texQuarterColor_) -> texEighthHalation_ (RG11B10F)
        end
    end
    opt wave2Ran
        Enc->>Enc: memoryBarrierWithScope:MTLBarrierScopeTextures
    end
    Enc->>W3: Dispatch 240x270 TGs (FC0..3 specialized) -> texOut
    Enc-->>CPU: endEncoding (~9.98 MiB total aliased private heaps, 16.0x leaner than UE 5.9)
```

---

### 1.6 Core Class & Data Architecture (`classDiagram`)

```mermaid
classDiagram
    class OpticalGlass {
        +float sellmeierB[3]
        +float sellmeierC[3]
        +float nd
        +float vd
        +refractiveIndexAtNm(double lambdaNm) double
        +measuredAbbeVd() double
        +schottN_BK7() OpticalGlass
        +schottN_SK16() OpticalGlass
        +schottN_SSK2() OpticalGlass
        +schottN_LAK9() OpticalGlass
        +schottN_F2() OpticalGlass
        +schottN_SF11() OpticalGlass
        +fluoriteCaF2() OpticalGlass
    }

    class OpticalSurface {
        +float radiusMm
        +float radiusYmm
        +float thicknessMm
        +float semiApertureMm
        +float conicK
        +float asphericA4
        +float asphericA6
        +OpticalGlass glass
        +float coatingThicknessNm
        +float coatingIor
        +float coatingLayer2ThicknessNm
        +float coatingLayer2Ior
        +float apodizationStrength
        +uint8_t isApertureStop
        +uint8_t isCylindricalAnamorphic
        +uint8_t isApodizationElement
        +sagAt(double x, double y) double
        +unitNormalAt(double x, double y) simd_double3
    }

    class LensPrescription {
        +string name
        +LensPrescriptionId id
        +vector~OpticalSurface~ surfaces
        +float sensorWidthMm
        +float sensorHeightMm
        +float targetFocalLengthMm
        +BokehCharacterMode bokehMode
        +computeParaxialMetrics() ParaxialLensMetrics
        +scaleToTargetEfl(float desiredEflYMm) bool
        +traceRay3D(origin, dir, lambdaNm, focusExtMm) TracedRay3D
    }

    class OpticalTransferFit4D {
        +array polyX[3][16]
        +array polyY[3][16]
        +array bokehRadialPsf[64]
        +array catsEyeTransmission[64]
        +OpticalTransferFit4DGpu gpuFit
        +ParaxialLensMetrics paraxial
        +evaluate4D(bandIdx, hx, hy, pu, pv) simd_float2
    }

    class MultiElementLensPipeline {
        +initialize(device, lensLib, w, h, maxGhostPairs) bool
        +uploadGhostPairs(span~GhostPairGpu~) bool
        +encodeOpticalPreparation(enc, pkt, hdr, depth) void
        +encodeStandalone(cmd, pkt, hdr, depth, out) void
        +heapAllocatedBytes() size_t
    }

    class CinemaSensorAndPrintPipeline {
        +initialize(device, sensorLib, w, h) bool
        +encodeStandalone(cmd, pkt, hdr, out) void
        +encodeCombinedWithLens(cmd, lensPipe, lensPkt, sensorPkt, hdr, depth, out) void
        +heapAllocatedBytes() size_t
    }

    class CinemaRigController {
        +applyConfig(CinemaRigAndMotionControlConfig) void
        +stepMount(input, dtSec, boltPassTimeSec) CinemaCameraPose
        +evaluateBoltRobotExact(double passTimeSec) CinemaCameraPose
        +addBoltKeyframe(MotionControlKeyframe) ConfigResult
        +scheimpflug() ScheimpflugFocusPlane
        +followFocus() FollowFocusServo
    }

    class ScheimpflugFocusPlane {
        +float focusDistanceM
        +float focalLengthMm
        +float tiltDeg
        +float swingDeg
        +hingeDistanceM() float
        +signedCocMmForCameraPoint(simd_float3) float
        +solveVerticalTiltForTwoUvDepths(nearV, nearD, farV, farD) void
        +solveFull3DPlaneForThreePoints(p0, p1, p2) bool
    }

    class FollowFocusServo {
        +addMark(FollowFocusMark) ConfigResult
        +configureMotor(maxSpd, omega, damp, huntAmp, huntHz) void
        +step(float dtSec) float
    }

    OpticalSurface *-- OpticalGlass
    LensPrescription *-- OpticalSurface
    LensPrescription ..> OpticalTransferFit4D : "fitOpticalTransfer4D()"
    MultiElementLensPipeline ..> OpticalTransferFit4D : "buildMultiElementLensGpuPacket()"
    CinemaSensorAndPrintPipeline ..> MultiElementLensPipeline : "encodeCombinedWithLens()"
    CinemaRigController *-- ScheimpflugFocusPlane
    CinemaRigController *-- FollowFocusServo
```

---

## 2. `MultiElementLensOptics`: Sellmeier Glass, Abeles Thin-Film AR, 3D Ray Tracing, 4D Transfer Fit & Pairwise Ghosts

**Source Files:** [MultiElementLensOptics.h](../../Camera/CinemaFrontier/MultiElementLensOptics.h), [MultiElementLensOptics.hpp](../../Camera/CinemaFrontier/MultiElementLensOptics.hpp), [MultiElementLensOptics.metal](../../Camera/CinemaFrontier/MultiElementLensOptics.metal)

### 2.1 Unit & Reference Wavelength Conventions

Every physical computation in `MultiElementLensOptics.hpp` maintains explicit SI-consistent units:
- **Optical radii, element thicknesses, clear semi-apertures, focal lengths, CoC:** millimetres ($\text{mm}$).
- **Wavelengths:** nanometres ($\text{nm}$) in public APIs; automatically converted to micrometres ($\mu\text{m}$) inside the Schott Sellmeier dispersion formula.
- **Scene/World Distances:** metres ($\text{m}$) in public configs and `MultiElementLensSceneContext`, explicitly converted to centimetres ($\text{cm}$) when building reversed-Z inverse-depth constants for Metal depth buffers.
- **Fraunhofer Spectral Reference Constants:**
  - `kLambdaF_Nm = 486.1327` (Fraunhofer F-line, blue)
  - `kLambdaE_Nm = 546.0740` (Fraunhofer e-line, green mercury)
  - `kLambdaGreenRef_Nm = 550.0` (Design green reference)
  - `kLambdaD_Nm = 587.5618` (Fraunhofer d-line, helium yellow)
  - `kLambdaC_Nm = 656.2725` (Fraunhofer C-line, red)

### 2.2 Schott / Ohara `OpticalGlass` Catalog (3-Term Sellmeier + Cauchy Fallback)

`OpticalGlass::refractiveIndexAtNm(double lambdaNm)` evaluates the exact 3-term Schott Sellmeier dispersion equation for $\lambda_{\mu\text{m}} = \text{clamp}(\lambda_{\text{nm}}, 300, 2000) \times 10^{-3}$:

$$n^2(\lambda) = 1 + \sum_{k=0}^{2} \frac{B_k \, \lambda^2}{\lambda^2 - C_k}$$

When a custom glass provides only $(n_d, V_d)$ with all $B_k = 0$, the evaluator automatically falls back to an exact 2-term Cauchy law calibrated to $(n_d, V_d)$:

$$B_{\text{Cauchy}} = \frac{n_d - 1}{V_d \left(\lambda_F^{-2} - \lambda_C^{-2}\right)}, \qquad A_{\text{Cauchy}} = n_d - B_{\text{Cauchy}}\,\lambda_d^{-2}, \qquad n(\lambda) = A_{\text{Cauchy}} + \frac{B_{\text{Cauchy}}}{\lambda^2}$$

| Factory Helper | Glass Type | $n_d$ (`587.56 nm`) | Abbe $V_d$ | $B_1, B_2, B_3$ | $C_1, C_2, C_3$ ($\mu\text{m}^2$) | Optical Role |
| --- | --- | ---: | ---: | --- | --- | --- |
| `OpticalGlass::air()` | Air | `1.00000` | `0.00` | `0, 0, 0` | `0, 0, 0` | Air gaps & final BFL medium |
| `OpticalGlass::schottN_BK7()` | Borosilicate Crown | `1.51680` | `64.17` | `1.03961212, 0.231792344, 1.01046945` | `0.00600069867, 0.0200179144, 103.560653` | Rear positive anamorphic cylinder, classic crown |
| `OpticalGlass::schottN_SK16()` | Dense Barium Crown | `1.62041` | `60.32` | `1.34317774, 0.241144399, 0.994317969` | `0.00704687339, 0.0229005000, 92.7508526` | Cooke Speed Panchro / Hasselblad Double-Gauss crown |
| `OpticalGlass::schottN_SSK2()` | Extra-Dense Barium Crown | `1.62229` | `53.27` | `1.4306027, 0.153150554, 1.01390904` | `0.00823982975, 0.0333736841, 106.870822` | High-index crown alternative |
| `OpticalGlass::schottN_LAK9()` | Lanthanum Crown | `1.69100` | `54.71` | `1.46231905, 0.344399589, 1.15508372` | `0.00724270156, 0.0243353131, 85.4686868` | Modern ARRI Signature / IMAX / Hasselblad high-index outer shells |
| `OpticalGlass::schottN_F2()` | Lead-Free Flint | `1.62004` | `36.37` | `1.34533359, 0.209073176, 0.937357162` | `0.00997743871, 0.0470450767, 111.886764` | Cemented doublet achromatic negative flint & front anamorphic cylinder |
| `OpticalGlass::schottN_SF11()` | Dense Flint | `1.78472` | `25.68` | `1.73759695, 0.313747346, 1.89878101` | `0.0131887070, 0.0623068142, 155.236290` | High-dispersion strong-correction flint |
| `OpticalGlass::fluoriteCaF2()` | Calcium Fluorite | `1.43385` | `95.00` | `0.5675888, 0.4710914, 3.8484723` | `0.00252643, 0.01007833, 1200.556` | Ultra-low-dispersion apochromatic secondary-spectrum suppression (ARRI Signature, IMAX) |

All 7 glasses satisfy monotonic normal dispersion $n(\lambda_F) > n(\lambda_d) > n(\lambda_C) > 1.35$ and match their catalog $(n_d, V_d)$ within tolerances verified in `CinemaCameraFrontierTest.mm` (`Test 1A`).

### 2.3 `OpticalSurface` Geometry & Exact 2×2 Abeles Thin-Film AR Transfer Matrix

Each `OpticalSurface` defines a physical refractive interface (with `glass` specifying the medium *after* the surface):
- **Rotationally Symmetric Conic + Even Asphere** (`isCylindricalAnamorphic == 0`):
  $$z_{\text{sag}}(r) = \frac{c \, r^2}{1 + \sqrt{1 - (1 + K)\, c^2 r^2}} + A_4 \, r^4 + A_6 \, r^6, \qquad c = \frac{1}{R}, \quad r^2 = x^2 + y^2$$
- **Cylindrical / Toric Anamorphic Meridian** (`isCylindricalAnamorphic != 0`): Evaluates independent $X$-meridian curvature $c_x = 1/R_x$ (`radiusMm`) and $Y$-meridian curvature $c_y = 1/R_y$ (`radiusYmm`, where `0` = flat in $Y$):
  $$z_{\text{sag}}(x,y) = \frac{c_x x^2}{1 + \sqrt{1 - (1+K) c_x^2 x^2}} + \frac{c_y y^2}{1 + \sqrt{1 - (1+K) c_y^2 y^2}}$$
- **Surface Normal:** Implicit surface $F(x,y,z) = z - z_{\text{sag}}(x,y) = 0$ yields outward unit normal pointing toward $-z$ (incoming light): $\mathbf{n} = \text{normalize}(\partial z/\partial x,\; \partial z/\partial y,\; -1)$.
- **Aperture Stop & Radial ND Apodizer:** Flagged by `isApertureStop` and `isApodizationElement`. At an apodizer surface, ray transmittance attenuates by $T_{\text{apod}}(r) = \exp\!\left(-\alpha_{\text{apod}}\,(r / r_{\max})^2\right)$ (e.g. `apodizationStrength = 2.85` on Hasselblad HC 80mm f/2.8 Apodized).

#### Abeles $2 \times 2$ Characteristic Transfer-Matrix Coating Solver

`computeThinFilmReflectance(nIncident, nSubstrate, cosThetaI, lambdaNm, surf)` evaluates exact unpolarized reflectance $R = \frac{1}{2}(R_s + R_p)$ across uncoated Fresnel, single-layer $\text{MgF}_2$, and 2-layer broadband $\text{MgF}_2 / \text{ZrO}_2$ coatings. Layer traversal automatically reverses order when light propagates from glass back into air (`n0 > ns`). For each film layer $k$ with thickness $d_k$ ($\text{nm}$) and index $n_k$:

$$\delta_k = \frac{2\pi \, n_k \, d_k \, \cos\theta_k}{\lambda}, \qquad \mathbf{M}_k = \begin{pmatrix} \cos\delta_k & -\dfrac{i \sin\delta_k}{Y_k} \\[6pt] -i Y_k \sin\delta_k & \cos\delta_k \end{pmatrix}$$

where optical admittance is $Y_k = n_k \cos\theta_k$ ($s$-polarization) or $Y_k = n_k / \cos\theta_k$ ($p$-polarization). Multiplying $\mathbf{M} = \prod_k \mathbf{M}_k$ yields the complex amplitude reflection ratio:

$$R_{\text{pol}} = \left|\frac{Y_0 M_{00} + Y_0 Y_s M_{01} - M_{10} - Y_s M_{11}}{Y_0 M_{00} + Y_0 Y_s M_{01} + M_{10} + Y_s M_{11}}\right|^2$$

```mermaid
xychart-beta
    title "Thin-Film AR Coating Reflectance (%) on Schott N-BK7 Across Visible Spectrum"
    x-axis "Wavelength (nm)" ["450", "486 (F)", "520", "550 (Ref)", "588 (d)", "620", "656 (C)"]
    y-axis "Reflectance (%)" 0 --> 5
    line "Uncoated N-BK7 (~4.2%)" [4.33, 4.29, 4.25, 4.22, 4.19, 4.17, 4.15]
    line "Single-Layer MgF2 99.64nm (Magenta R+B > G)" [2.05, 1.65, 1.38, 1.26, 1.35, 1.54, 1.82]
    line "2-Layer Broadband MgF2/ZrO2 (99.6/131.0nm)" [0.78, 0.55, 0.42, 0.35, 0.41, 0.52, 0.68]
```

> **Physical Signature:** Quarter-wave $\text{MgF}_2$ ($d = 550 / (4 \times 1.38) = 99.64\text{ nm}$) minimizes green reflectance at $550\text{ nm}$ ($< 1.5\%$) while leaving red ($656\text{ nm}$) and blue ($486\text{ nm}$) higher — naturally creating vintage **magenta-tinted reflection ghosts** without any hard-coded color tint!

### 2.4 Paraxial ABCD Matrix Solver, Non-Paraxial 3D Ray Tracer & Uniform Scaling

- **`traceParaxialMeridian(lambdaNm, meridianY, outEfl, outBfl, outTotalLen)`:** Propagates a paraxial collimated marginal ray $(y_0 = 1, u_0 = 0)$ through all optical surfaces via exact paraxial refraction $u' = (n u - (n' - n) c y) / n'$ and free-space transfer $y' = y + t u'$. Yields `efl = -1 / u`, `bfl = -y / u`, and `anamorphicSqueezeRatio = eflY / eflX`.
- **`computeParaxialMetrics()`:** Traces $X$ and $Y$ meridians at $\lambda_d$, plus chromatic $Y$-meridian BFLs at $\lambda_C$ (red), $550\text{ nm}$ (green), and $\lambda_F$ (blue) to obtain exact `dfRedMm`, `dfBlueMm`, `secondarySpectrumMm = 0.5*(bflR + bflB) - bflG`, `meanCoatingReflectance550`, and `totalTransmission550`.
- **`scaleToTargetEfl(desiredEflYMm)`:** Uniformly scales all non-planar radii, thicknesses, semi-apertures by $s = f_{\text{target}} / f_Y$, and scales even aspheric terms by $A_4 \cdot s^{-3}$ and $A_6 \cdot s^{-5}$ — preserving dimensionless optical aberrations and $f/\#$ identically while locking final `surfaces.back().thicknessMm` to exact `bflY_Mm`.
- **`traceRay3D(originMm, dir, lambdaNm, focusExtensionMm)`:** Non-paraxial 3D sequential ray trace using 6-iteration Newton-Raphson intersection against $F(\mathbf{p}) = (p_z - z_{\text{vertex}}) - z_{\text{sag}}(p_x, p_y) = 0$ (stopping when $|f| < 10^{-8}\text{ mm}$), clear aperture & variable iris stop clipping (`stopScale = clamp(maxFStop / max(currentFStop, maxFStop), 0.05, 1.0)`), apodizer transmission, exact vector Snell refraction (detecting total internal reflection `k < 0`), thin-film Fresnel transmission $(1 - R)$, and optical path length accumulation to `zSensor = zVertex + focusExtensionMm`.

### 2.5 Pairwise $(i, j)$ 2-Bounce Internal Coating Ghost Tracer

`tracePairwiseCoatingGhosts(lens, maxGhostPairs)` exhaustively enumerates every reflective glass-air pair $(i, j)$ with $i > j$ (`isApertureStop == 0` and $|\Delta n_G| > 0.02$):
1. Traces a **chief ray** $(y_0 = 0, u_0 = 0.1)$ and **marginal ray** $(y_0 = 0.5 \cdot r_{\text{stop}}, u_0 = 0)$ along the 3-segment 2-bounce path: forward $0 \dots i$ (paraxial reflection $u' = -u + 2 c_i y$), backward $i-1 \dots j$ (reverse thickness $-u$, reflection at $j$), and forward $j+1 \dots \text{sensor}$.
2. Computes chief-ray ghost magnification $m_k = y_{\text{chief}} / |f_Y \cdot 0.1|$ (negative $m_k$ flips the ghost diagonally across the optical center!), defocused iris ghost radius in UV, and exact spectral pair reflectance:
   $$\mathbf{R}_{i,j}(\lambda) = \mathbf{R}_i(\lambda) \odot \mathbf{R}_j(\lambda) \cdot \frac{85.0}{\max(0.02 + 14 \, r_{\text{UV}}, 0.05)}$$
3. Sorts candidates by Rec. 709 luminance descending and packs up to `maxGhostPairs` into `GhostPairGpu` (`48 B` each) for direct GPU upload via `MultiElementLensPipeline::uploadGhostPairs(...)`.

### 2.6 L1-Resident `< 32 KiB` 4D Polynomial Optical Transfer Fit (`OpticalTransferFit4D`)

`fitOpticalTransfer4D(lens, rayGridRings)` compiles the full multi-element lens into a **`1,152 B` POD struct** (`static_assert(sizeof(OpticalTransferFit4D) < 32768u)`):
1. **Per-Wavelength Distortion & Lateral CA ($R = 656.27\text{ nm}, G = 550.0\text{ nm}, B = 486.13\text{ nm}$):** Traces chief rays across `rayGridRings` field heights $h \in (0, 0.88]$ and solves the $3 \times 3$ least-squares normal equations for $y_{\text{actual}} / y_{\text{paraxial}} = c_1 + c_3 h^2 + c_5 h^4$, packing `(c1, c3, c5, anamScaleX)` into `radialDistPoly{R,G,B}` and populating the 16-term 4D degree-3 polynomial basis `(polyX[3][16], polyY[3][16])` for CPU `evaluate4D(bandIdx, hx, hy, pu, pv)` parity.
2. **Mechanical Cat's-Eye Vignetting Curve:** Traces an $11 \times 11$ pupil bundle grid across 64 normalized field heights $h \in [0, 1]$ (`catsEyeTransmission[64]`) and extracts the smooth exit-pupil baffle shift vector `catsEyeCurve0 = (vigDrop * 0.72, vigDrop * 0.45, 1.02, 0.55)`.
3. **Bokeh Radial PSF Energy Profile (`BokehCharacterMode`):** Evaluates 64 radial samples (`bokehRadialPsf[64]`) and packs piecewise-linear knots at $r \in \{0.00, 0.28, 0.54, 0.76, 0.88, 0.96, 1.00\}$ into `bokehRadialWeights0` and `bokehRadialWeights1`:
   - `kBokehNeutralModern` (`0`): Flat modern cine disk ($1.0$ for $r < 0.94$, soft edge falloff).
   - `kBokehSoapBubble` (`1`): Under-corrected spherical aberration rim caustic (`0.28 + (1.85 + soapBubbleEdgeBoost) * exp(-(r - 0.90)^2 / 0.032)`) — **outer rim strongly exceeds center**.
   - `kBokehApodizedGaussian` (`2`): Hasselblad/STF Gaussian apodizer (`exp(-max(apodStr, 2.6) * r^2)`) — **center strongly exceeds outer rim**.
   - `kBokehSwirlyPetzval` (`3`): Moderate bright edge (`0.55 + 0.95 * exp(-(r - 0.84)^2 / 0.06)`) paired with tangential pupil swirl `petzvalSwirlStrength * fieldH^2`.
   - `kBokehOnionRing` (`4`): Aspheric CNC-polishing modulation `(0.45 + 1.25 * rim) * (1 + onionRingAmplitude * sin(28 r))`.
4. **Longitudinal Chromatic Aberration (LoCA):** Packs exact `(dfRedMm, dfGreenMm, dfBlueMm, spherochromatismGain / fStop)` into `locaFocusShift` (`spherochromatismGain = 6.5` for soap-bubble/onion-ring spherical designs, `2.2` for modern neutral/apodized designs).

### 2.7 The 5 Calibrated Iconic Cinema Lens Prescriptions & Custom Builder

All five built-in prescriptions in `LensPrescriptionLibrary` are built atop an authentic 11-surface 6-element Double-Gauss optical core (`makeDoubleGaussCore`) plus prescription-specific front groups:

| `LensPrescriptionId` / JSON Token | Surfaces | Gate ($\text{mm}$) | Target EFL & Squeeze | Glass Stack & AR Coating | Iris & Bokeh Character |
| --- | ---: | --- | --- | --- | --- |
| `CookeSpeedPanchro_50mm_T2` (`cooke_speed_panchro_50mm_t2`) | 11 | $36.0 \times 24.0$ | $50.0\text{ mm}$, $1.00\times$ | `N-SK16` + `N-F2` flint; single-layer $99.64\text{ nm}$ $\text{MgF}_2$ ($n = 1.38$) | 9 blades ($c = 0.30$), `kBokehSoapBubble` (`edgeBoost = 0.65`, `onionRing = 0.06`) |
| `PanavisionCSeries_40mm_Anamorphic` (`panavision_c_series_40mm_anamorphic`) | 15 (4 cyl + 11 DG) | $24.89 \times 18.66$ (S35 4-perf) | $40.0\text{ mm}$ ($f_X = 20\text{ mm}$), **`2.00×`** | Front afocal Galilean cylinders (`N-F2` $R_x = -24.8016\text{ mm}$, `N-BK7` $R_x = +41.3440\text{ mm}$, $40\text{ mm}$ optical gap) + `92/108/96 nm` $\text{MgF}_2$ | 7 blades ($c = 0.22$), `kBokehSoapBubble`, blue-cyan streaks (`0.32, 0.78, 1.0`, `str = 0.85`) |
| `ArriSignaturePrime_47mm_T1_8` (`arri_signature_prime_47mm_t1_8`) | 11 | $36.70 \times 25.54$ (ARRI LF) | $47.0\text{ mm}$, $1.00\times$ | `N-LAK9` + apochromatic `CaF2` + `N-F2`; 2-layer broadband $\text{MgF}_2/\text{ZrO}_2$ ($99.64 / 130.95\text{ nm}$) + even aspheres | 11 blades ($c = 0.55$), `kBokehNeutralModern` |
| `HasselbladHC_80mm_F2_8_Apodized` (`hasselblad_hc_80mm_f2_8_apodized`) | 11 | $53.40 \times 40.00$ (645 MF) | $80.0\text{ mm}$, $1.00\times$ | `N-LAK9` + `N-SK16` + `N-F2`; 2-layer $\text{MgF}_2/\text{ZrO}_2$ + radial ND apodizer at stop (`strength = 2.85`) | 9 blades ($c = 0.65$), `kBokehApodizedGaussian` |
| `Imax15Perf_40mm_65mmFormat` (`imax_15perf_40mm_65mm`) | 13 (2 retro + 11 DG) | $70.41 \times 52.63$ (15-perf 70mm) | $40.0\text{ mm}$, $1.00\times$ | Front retrofocus `N-LAK9` meniscus ($R = +85/+42\text{ mm}$) + `CaF2` Double-Gauss ($1.45\times$ enlarged image circle); 2-layer $\text{MgF}_2/\text{ZrO}_2$ | 11 blades ($c = 0.60$), `kBokehNeutralModern` |

**Custom Prescription API:** `buildCustomPrescription(name, surfacesSpan, sensorW, sensorH, maxFStop, irisBlades, bokehMode, maxSurfacesAllowed)` validates non-empty surfaces, enforces configurable `max_surfaces_per_lens` (rejecting violations with `ConfigErrorCode::RangeViolation`), verifies valid converging paraxial `EFL > 1 mm` and `BFL > 0.5 mm`, and returns `ConfigResult<LensPrescription>`.

---

## 3. `CinemaSensorAndPrint`: Dual-Gain 17-Stop ALEV 4, Sensor Textures, HNCS, Two-Stage Print & Selwyn Granularity

**Source Files:** [CinemaSensorAndPrint.h](../../Camera/CinemaFrontier/CinemaSensorAndPrint.h), [CinemaSensorAndPrint.hpp](../../Camera/CinemaFrontier/CinemaSensorAndPrint.hpp), [CinemaSensorAndPrint.metal](../../Camera/CinemaFrontier/CinemaSensorAndPrint.metal)

### 3.1 ARRI ALEXA 35 Dual-Gain (HCG/LCG) 17-Stop Sensor Physics & PRNU

`DualGainSensorState` models physical photosite electron physics directly in `frontierSensorAndPrintStandalone` and `frontierCinemaCombinedComposite`:
1. **Static PRNU (Photo-Response Non-Uniformity):** Per-pixel fixed-pattern gain variation `c *= (1 + unitNoise3(gid, 0, 73) * prnuSigma)` (default `prnuSigma = 0.0035`, i.e., $0.35\%$). Uses `frameIndex = 0` so PRNU remains temporally locked to the physical photosite.
2. **Electrons-Per-Unit & Dual-Gain Read Noise Crossover:**
   $$e_{\text{perUnit}} = \frac{\text{FWC} \cdot \mathbf{QE}_{\text{RGB}}}{\text{isoGain}}, \qquad \text{isoGain} = \max\!\left(\frac{\text{ISO}}{\text{baseISO}}, 0.125\right), \qquad S_e = c \cdot e_{\text{perUnit}}$$
   With `kSensorFlagDualGain` active, the read-noise floor transitions smoothly via `smoothstep(0.5 * cross, 1.5 * cross, luma)` from the High-Conversion-Gain (HCG) shadow readout (`lowGainReadNoiseE = 1.20 e-`) to the Low-Conversion-Gain (LCG) highlight readout (`highGainReadNoiseE = 7.80 e-`) around `dualGainCrossoverLin = 0.055` ($\approx 4.2$ stops below clip).
3. **Combined Dynamic Range & Total Shot + Read Noise:**
   $$\text{DR}_{\text{stops}} = \log_2\!\left(\frac{\text{FWC}}{\sigma_{\text{read,active}}}\right) = \log_2\!\left(\frac{160000}{1.20}\right) = \mathbf{17.02\text{ stops}}$$
   $$\sigma_e = \sqrt{\max(S_e, 0) + \sigma_{\text{read}}^2} \cdot m_{\text{tex}}, \qquad c' = \max\!\left(c + \frac{\mathbf{n}_{\text{unit}} \cdot \sigma_e}{e_{\text{perUnit}}},\; 0\right)$$
   where $\mathbf{n}_{\text{unit}} = (u_0 - u_1)\sqrt{6}$ is an exact zero-mean, unit-variance ($\sigma = 1.0$) triangular-Gaussian 3D PCG hash requiring zero lookup textures. In deep shadows (`linear = 0.00018`, ISO `3200`), dual-gain beats single-gain LCG SNR by **$> 6\text{ dB}$** (`CinemaCameraFrontierTest.mm` `Test 3A`).

### 3.2 ARRI-Style Sensor Textures (`SensorTextureProfile`)

Sensor textures modulate local micro-contrast (`c += (c - localAvgRef) * (microContrast - 1.0) * microContrastWeight`), tonal shadow/highlight grain weighting, subtle shadow lift, and warmth *before* color science — reusing Wave 1's `texQuarterColor_` sampled at the distorted lens coordinate `uvG = objectiveSample.field` in fused mode for zero extra full-res texture reads! Crucially, `frontierCinemaCombinedComposite` gates `kSensorFlagMicroContrast` strictly to in-focus pixels via:

$$w_{\text{micro}} = 1.0 - \operatorname{smoothstep}\!\left(0.5,\; 2.5,\; |\text{signedCocPx}|\right)$$

so defocused bokeh disks are **never** artificially re-sharpened or haloed, and skips the `texQuarterColor` read entirely when $w_{\text{micro}} \le 10^{-4}$. Likewise, `texEighthHalation` is sampled at the post-distortion lens coordinate `uvG` (not undistorted `uvBase`), ensuring dual-layer polyester-base halation stays geometrically registered to wide-angle barrel or anamorphic lens distortion.

| `SensorTextureId` / JSON Token | `microContrast` | `shadowGrainMult` | `highlightGrainMult` | `shadowLift` | `warmthShift` | Visual Character |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| `kSensorTexP429_Nostalgic` (`p429_nostalgic`) | `0.84` | `1.18` | `1.32` | `+0.006` | `+0.03` | Softened micro-contrast, lifted warm shadows, richer organic grain |
| `kSensorTexK445_Default` (`k445_default`) | `1.00` | `1.00` | `1.00` | `0.000` | `0.00` | Neutral ARRI ALEXA 35 default baseline |
| `kSensorTexG522_Shadow` (`g522_shadow`) | `1.18` | `0.78` | `0.96` | `-0.004` | `-0.01` | Crisp edge micro-contrast, cleaner deep shadows, cooler black anchor |
| `kSensorTexF568_Deep` (`f568_deep`) | `1.26` | `1.08` | `1.16` | `-0.002` | `+0.01` | Maximum micro-contrast bite for large-format/IMAX dimensionality |

Measured edge micro-contrast strictly orders `P429 < K445 < G522 < F568` on live GPU (`Test 3A`).

### 3.3 Shutter Physics (`CinemaShutterType`)

- **`kShutterLeaf` (`leaf`):** Central lens leaf shutter — `buildCinemaSensorAndPrintGpuPacket` **strictly clears `kSensorFlagRollingShutterSkew` and forces `sensorNoise1.w = 0.0f`**, guaranteeing zero geometric shear regardless of camera pan rate or `rollingSkewUvPerRow`.
- **`kShutterRotary180` (`rotary_180`):** Mechanical $180^\circ$ cinema mirror shutter (`shutterAngleDeg` in `[11.25, 360.0]`).
- **`kShutterElectronicRolling` (`electronic_rolling`):** Row-progressive electronic rolling shutter (`rollingReadoutMs` in `[0.0, 40.0]`, applying horizontal row skew `uv.x += (uv.y - 0.5) * rollingSkewUvPerRow`).

### 3.4 Hasselblad Natural Color Solution (`HNCS`) Chromaticity-Locked Highlight Rolloff

`HncsColorState` (mode `kColorPipelineHncs`) preserves exact perceptual hue angle across extreme highlight compression:
1. Apply calibrated $3 \times 3$ medium-format color matrix (`matrixRow0..2`) to linear RGB → $\mathbf{c}_{\text{cal}}$, compute Rec. 709 luminance $Y_{\text{in}}$.
2. Compress luminance monotonically using the smooth medium-format shoulder with `k = 0.62`:
   $$Y_{\text{out}} = \text{saturate}\!\left(\frac{Y_{\text{in}}^p}{Y_{\text{in}}^p + 0.62} \cdot \frac{W^p + 0.62}{W^p}\right)$$
3. Decompose chromaticity vector $\mathbf{d} = \mathbf{c}_{\text{cal}} - Y_{\text{in}}\mathbf{1}$ and apply uniform radial scaling $s = \frac{Y_{\text{out}}}{Y_{\text{in}}} \cdot \frac{1}{1 + r_{\text{desat}}\max(Y_{\text{in}} - 0.35, 0)}$.
4. **Gamut-Preserving Constant-Hue Clamp:** Clamp $s$ uniformly across all 3 channels so $Y_{\text{out}} + s \, d_c \in [0, 1]$ without any single RGB channel clipping independently! Because opponent hue angle $\theta = \operatorname{atan2}(\sqrt{3}(G - B),\; 2R - G - B)$ is mathematically invariant under positive scalar multiplication of $\mathbf{d}$, skin tones maintain **`< 1.5°` hue drift across an 8-stop ($0.25\times \to 64\times$) exposure sweep** (`Test 3B`).

### 3.5 ARRI Reveal Dual-Gain (`kColorPipelineArriRevealDualGain`)

Encodes linear scene light into exact ARRI LogC4 (`a = 2231.8263090676883`, `b = 0.9071358748778103`, `cOff = 0.09286412512218964`), shapes the Reveal display S-shoulder (`mix(t, smoothstep(t), 0.55)`), and smoothly unlocks extended Apple XDR / EDR headroom when `edrHeadroom > 1.001f`.

### 3.6 True Two-Stage Negative → DIR → Push/Pull → Bleach Bypass → Contact Print Pipeline

When `colorPipelineMode == kColorPipelineNegativeToPrint`, `evalNegativeToPrint` executes physical laboratory chemistry in order:

1. **Dual-Layer Spectral Halation (Pre-Development!):** `frontierSensorHalationExtract` (Wave 2c, $1/8$-res) extracts soft-knee highlight flux into a **tight inner scatter** ($1.6\times$ source texel cross) and a **wide outer scatter** ($4.2\times$ source texel diagonals), modeling light passing through the top blue/green emulsion layers, reflecting off the polyester/triacetate film base, and re-exposing the bottom red-sensitive layer strongly (`redHalo = (0.42*inner + 0.58*outer) * redStrength`), middle green weakly (`greenHalo = inner * greenStrength`), and blue minimally (`0.12 * greenStrength`). Crucially, halation is added **before** negative H&D curve evaluation so halos acquire authentic emulsion shoulder compression and DIR dye interaction.
2. **ECN-2 Push/Pull Processing (`pushPullStops` $\in [-2, +2]$):**
   - Exposure gain: $g_{\text{push}} = 2^{\Delta\text{stops}}$
   - Negative gamma scaling: $\gamma_{\text{eff}} = \gamma_{\text{neg}} \cdot \max(1 + 0.12\,\Delta\text{stops}, 0.65)$
   - Base fog lift: $D_{\min,\text{eff}} = \max(D_{\min} + 0.025 \max(\Delta\text{stops}, 0), 0.05)$
   - Grain boost: $m_{\text{grain}} = \max(1 + 0.18\,\Delta\text{stops}, 0.60)$
3. **Stage 1 — Negative Emulsion Asymmetric Hurter-Driffield (H&D) Density Curve:**
   $$\Delta\log_{10} E = \log_{10}(\mathbf{c} \cdot g_{\text{push}}) - \log_{10}(0.18)$$
   $$D_{\text{neg,rel}} = \Delta D_{\text{neg}} \cdot \sigma\!\left(\frac{4 \, \boldsymbol{\gamma}_{\text{eff}} \, \Delta\log_{10} E}{\Delta D_{\text{neg}}\,(1 + k_{\text{asym}} |\Delta\log_{10} E|)}\right)$$
   where $k_{\text{asym}} = k_{\text{toe}}$ for $\Delta\log_{10} E < 0$ and $k_{\text{shoulder}}$ otherwise, preserving exact midpoint slope $dD / d(\log_{10} E)\big|_0 = \boldsymbol{\gamma}_{\text{eff}}$.
4. **3×3 DIR (Developer Inhibitor Releasing) Dye-Coupler Inter-Image Matrix:** Applies row-normalized $3 \times 3$ crosstalk $\mathbf{D}_{\text{DIR}} = \max(\mathbf{M}_{\text{DIR}} \, \mathbf{D}_{\text{neg,rel}}, \mathbf{0})$ (skipped for monochrome stocks). Positive diagonal ($1.14\text{--}1.19$) and negative off-diagonals ($-0.05\text{ to }-0.12$) reproduce authentic photochemical color separation.
5. **Stage 2 — Optical Contact Printing onto Print Emulsion:** Illuminates the print stock through negative transmittance $10^{-D_{\text{DIR}}}$, centering the negative midpoint onto the print 18%-gray pivot density (`midDensityPivot = 0.745 = -log10(0.18)`):
   $$\Delta\log_{10} E_{\text{print}} = \left(0.5\,\Delta\mathbf{D}_{\text{neg}} - \mathbf{D}_{\text{DIR}}\right) + \Delta_{\text{printerLight}}$$
   Evaluates the steep print H&D curve ($\gamma_{\text{print}} \approx 2.55\text{--}2.90$, $\text{pivotLogit} = \ln(\text{pivotFrac} / (1 - \text{pivotFrac}))$) to produce positive optical density $\mathbf{D}_{\text{print,rel}}$.
6. **ENR Bleach Bypass (Silver Retention):** Blends monochrome metallic silver density $D_{\text{silver}} = \text{luma}(\mathbf{D}_{\text{print,rel}})$ back into dye density and pivots contrast around $D_{\text{pivot}}$:
   $$\mathbf{D}_{\text{mixed}} = \text{mix}(\mathbf{D}_{\text{print,rel}}, D_{\text{silver}}\mathbf{1}, b \cdot k_{\text{desat}}), \qquad \mathbf{D}' = \max\!\left(D_{\text{pivot}} + (\mathbf{D}_{\text{mixed}} - D_{\text{pivot}})(1 + b \cdot k_{\text{contrast}}),\; 0\right)$$
7. **Projected Positive Transmittance:** $\mathbf{T}_{\text{pos}} = \text{saturate}\!\left(10^{-\mathbf{D}'} \odot \mathbf{w}_{\text{printWB}}\right)$.

#### Calibrated Built-In Negative & Contact Print Stocks (`NegativeEmulsionProfile` / `PrintEmulsionProfile`)

| Negative Stock (`NegativeStockId`) | $\gamma_{\text{RGB}}$ | $D_{\min}$ | $D_{\max,\text{RGB}}$ | Base Grain Amp / Clump (S35) | Halation R / G / Thresh | Character |
| --- | --- | ---: | --- | --- | --- | --- |
| `Kodak5219_500T` (`kodak_5219_500t`) | `0.63, 0.61, 0.59` | `0.18` | `2.18, 2.22, 2.26` | `0.026` / `1.40 px` | `0.36 / 0.11 / 1.10` | Warm Vision3 tungsten workhorse, strong red halation |
| `Kodak5207_250D` (`kodak_5207_250d`) | `0.64, 0.64, 0.63` | `0.16` | `2.24, 2.25, 2.27` | `0.018` / `1.15 px` | `0.24 / 0.07 / 1.25` | Fine-grain daylight Vision3 (IMAX/outdoor flagship) |
| `Kodak5222_DoubleX` (`kodak_5222_doublex`) | `0.72, 0.72, 0.72` | `0.14` | `2.34, 2.34, 2.34` | `0.032` / `1.50 px` | `0.14 / 0.14 / 1.35` | Panchromatic B&W (`0.24, 0.62, 0.14` weights), crisp grain |
| `FujiEterna500T` (`fuji_eterna_500t`) | `0.58, 0.60, 0.61` | `0.19` | `2.12, 2.18, 2.20` | `0.023` / `1.30 px` | `0.26 / 0.09 / 1.20` | Pastel green-channel separation, gentler toe |

| Print Stock (`PrintStockId`) | $\gamma_{\text{RGB}}$ | $D_{\min}$ | $D_{\max,\text{RGB}}$ | White-Balance Tint | Character |
| --- | --- | ---: | --- | --- | --- |
| `Kodak2383_D65` (`kodak_2383_d65`) | `2.75, 2.72, 2.66` | `0.05` | `3.30, 3.26, 3.20` | `1.000, 0.995, 0.985` | Neutral D65 theatrical print standard (rich teal-shadow / warm-highlight S-curve) |
| `Kodak2383_D55` (`kodak_2383_d55`) | `2.78, 2.73, 2.64` | `0.05` | `3.32, 3.28, 3.18` | `1.040, 0.990, 0.920` | Warm tungsten-balanced archival 2383 theatrical print |
| `Fuji3513` (`fuji_3513`) | `2.55, 2.60, 2.62` | `0.07` | `3.10, 3.16, 3.18` | `0.970, 1.010, 1.000` | Cooler emerald-cyan shadows, lower contrast |
| `SilverGelatin_BW` (`silver_gelatin_bw`) | `2.90, 2.90, 2.90` | `0.04` | `3.45, 3.45, 3.45` | `1.000, 1.000, 1.000` | High-$D_{\max}$ monochrome darkroom silver-gelatin paper |

**`CustomFilmStockRegistry`:** Registers arbitrary user-authored `NegativeEmulsionProfile` and `PrintEmulsionProfile` definitions bounded solely by `max_custom_film_stocks` (default `32`, upward-overridable up to `16384`).

### 3.7 Selwyn Format-Accurate Silver-Halide Granularity Law

`filmFormatSelwynGrainScale(FilmFormatGateId)` computes $S_{\text{Selwyn}} = 24.89 / W_{\text{gate,mm}}$ so both RMS amplitude (`grainAmp = baseAmp * selwynScale * pushGrainMult * grainScaleMultiplier`) and dye-cloud spatial clump diameter (`grainClumpPx = max(baseClump * selwynScale, 0.35)`) track physical film gauge accurately, shaped by a midtone bell envelope `bell = 0.25 + 0.75 * (4 * L * (1 - L))`:

```mermaid
xychart-beta
    title "Selwyn Relative Silver-Halide Granularity Multiplier vs. Film Gate Gauge (Super35 = 1.00x)"
    x-axis "Film Format Gate" ["IMAX 15-Perf 65mm", "Medium Format 645", "Full Frame 36x24", "Super35 3-Perf", "Super16"]
    y-axis "Selwyn Grain Scale (x)" 0 --> 2.2
    bar [0.354, 0.466, 0.691, 1.000, 1.988]
```

### 3.8 Live DP Assist Overlays & Cinema Aspect Mattes

Specialized via Metal `[[function_constant(0)]]` (`kFrontierEnableDpOverlays`) so production gameplay pays **zero ALU overhead** when overlays and mattes are off (`psoCombinedLean_`):
- **`kDpOverlayFalseColorIre`:** 11-zone ARRI / SmallHD IRE monitor scale — `< 2.5` IRE clipped black (purple), `2.5–10` deep shadow (blue), `10–20` low shadow (cyan), `38–42.5` 18% middle gray (green), `52–58` skin key (pink), `85–96` highlight warning (yellow), `>= 96` clipped white (red), grayscale elsewhere.
- **`kDpOverlayZebra70` / `kDpOverlayZebra95`:** Animated diagonal yellow stripes across `[zebraLowIre, zebraLowIre + 5]` (skin exposure band) or `>= zebraHighIre` (clipping threshold).
- **`kDpOverlayFocusPeaking`:** Green edge/in-focus highlight mask blended with `saturate(focusSharpMask * 0.45 * focusPeakingGain)`:
  - **Depth/CoC Peaking (combined pass whenever `abs(lu.depthDof0.w) > 1e-4f`, including when `kLensFlagBokehPsf` bokeh is OFF!):** `frontierCinemaCombinedComposite` still samples `texDepth` and evaluates `evalCombinedCocPx(rz, uv, lu)` when `doFocusPeaking && hasDepthCoc`, producing `focusSharpMask = 1 - smoothstep(0.15, 1.25, abs(cocPx))` so DP focus peaking remains accurate even with DoF bokeh toggled off.
  - **Standalone / Depth-Free Image Laplacian Peaking (`frontierSensorAndPrintStandalone` or combined pass with `!hasDepthCoc`):** Calls `evalImageFocusPeakingMaskH(texHdr, linSampler, uv, invSize, exposureGain)` — computes tonemapped Rec.709 luma $L / (1 + L)$ at center and 4-connected neighbors `(L, R, U, D)` and maps the discrete Laplacian $|L_C - \tfrac{1}{4}(L_L + L_R + L_U + L_D)|$ through `smoothstep(0.025, 0.12, laplacian)`.
- **Aspect Mattes (`AspectMatteId`):** `None_FullGate` (`0.0`), `ImaxGT_1_43` (`1.43`, pillarboxes on 16:9), `ImaxDigital_1_90` (`1.90`), `Scope_2_39` (`2.39`, letterboxes on 16:9), `Flat_1_85` (`1.85`), `Hasselblad_4_3` (`1.333`, pillarboxes on 16:9).

---

## 4. `CinemaRigAndMotionControl`: Scheimpflug 3D Focal Plane, 6 Physical Mounts, Bolt Robot & Follow-Focus Servo

**Source File:** [CinemaRigAndMotionControl.hpp](../../Camera/CinemaFrontier/CinemaRigAndMotionControl.hpp)

### 4.1 Exact 3D Scheimpflug / Merklinger Tilted Focal Plane (`ScheimpflugFocusPlane`)

In camera space (`+X` right, `+Y` up, `+Z` forward, metres) with normalized screen coordinates $(u, v) \in [0, 1]^2$ ($v$ top-to-bottom), tilting the lens standard vertically by $\theta_{\text{tilt}}$ around $X$ and swinging horizontally by $\theta_{\text{swing}}$ around $Y$ rotates the **Plane of Sharp Focus (PoSF)** into a true 3D plane passing through the **Merklinger hinge line**:

$$\frac{1}{z_{\text{focus}}(t_x, t_y)} = \frac{1}{z_0} + \frac{\tan\theta_{\text{swing}}}{f_m} \, t_x + \frac{\tan\theta_{\text{tilt}}}{f_m} \, t_y$$

where ray slopes are $t_x = x/z = (2u - 1)\frac{W_{\text{sensor}}}{2 f}$ and $t_y = y/z = (1 - 2v)\frac{H_{\text{sensor}}}{2 f}$. Multiplying through by $z_{\text{focus}}$ recovers the exact Cartesian 3D plane equation:

$$\left(\frac{\tan\theta_{\text{swing}}}{f_m}\right) x + \left(\frac{\tan\theta_{\text{tilt}}}{f_m}\right) y + \left(\frac{1}{z_0}\right) z = 1$$

Key methods on `ScheimpflugFocusPlane`:
- **`hingeDistanceM()`:** Exact Merklinger hinge distance $J = f_m / \sin\psi$, where $\cos\psi = \cos\theta_{\text{tilt}}\cos\theta_{\text{swing}}$ (returns `1e9f` when planar).
- **`signedCocMmForCameraPoint(pointCameraM)` / `signedCocMmAtUvDepth(u, v, zM)`:** Exact thin-lens physical signed Circle of Confusion in millimetres:
  $$c_{\text{mm}} = \frac{f_{\text{mm}}^2}{N \left(1 - f_{\text{mm}} / z_{\text{focus,mm}}\right)} \left(\frac{1}{z_{\text{focus,mm}}} - \frac{1}{z_{\text{mm}}}\right)$$
  Positive = behind PoSF, Negative = in front of PoSF, `0.0` = tack-sharp on the tilted plane.
- **`solveVerticalTiltForTwoUvDepths(nearV, nearDepthM, farV, farDepthM)`:** Closed-form solver placing two vertical UV rows (e.g., `v = 0.85` at `1.5 m` and `v = 0.15` at `40.0 m`) simultaneously on the PoSF with **`|CoC| < 0.005 mm`** on both CPU and live Metal GPU (`Test 4A` & `4A-GPU`) — something geometrically impossible with planar focus (`|CoC| > 0.15 mm`).
- **`solveFull3DPlaneForThreePoints(p0, p1, p2)`:** Solves the $3 \times 3$ linear system $\mathbf{M}\,\mathbf{k} = \mathbf{1}$ to extract exact `(focusDistanceM, tiltDeg, swingDeg)` placing three arbitrary non-collinear 3D camera-space points on the PoSF.
- **GPU Fast-Path Coupling:** `buildMultiElementLensGpuPacket` precomputes exact screen-UV inverse-depth slopes (`invFocusSlopeU`, `invFocusSlopeV` in $\text{cm}^{-1}$) into `scheimpflug0.xy`, so Wave 1 & Wave 3 compute exact 3D tilted focus with **two FMAs and zero extra texture reads**.

### 4.2 Follow-Focus Diopter-Linear Servo (`FollowFocusServo`)

Cinema FIZ focus gears are mechanically linear in **diopters** ($D = 1 / z_{\text{m}}$), not metres. `FollowFocusServo` maintains a sorted list of cue marks (`FollowFocusMark { markId, distanceM, cueTimeSec, rampDurationSec }`, bounded only by configurable `max_follow_focus_marks`):
- Interpolates between cue marks using a $C^2$ quintic minimum-jerk curve $s(u) = u^3(u(6u - 15) + 10)$ in diopter space.
- Drives a second-order motor ODE $\ddot{D} = \omega_n^2 (D_{\text{target}} - D) - 2 \zeta \omega_n \dot{D}$ with symmetric motor slew clamping `[-maxSpeedDioptersPerSec, +maxSpeedDioptersPerSec]`.
- Optional **human 1st AC focus-puller hunting** (`humanHuntingAmpDiopters > 0`) adds sinusoidal micro-hunting modulated by active focus error and pull velocity (`0.25 + 0.75 * activity`) that naturally settles once the subject stops moving.

### 4.3 All 6 Physical Camera Mounts (`CameraMountType`) & Bolt Multi-Pass Determinism

`CinemaRigController::stepMount(input, dtSec, boltPassTimeSec)` advances one of six distinct mass-inertia mounts with **`0` heap allocations** and `dt` clamped to `[0.0, 0.05]` seconds:

| `CameraMountType` / JSON Token | Physical Model & Equations | Key Parameters | Signature Cinema Behavior |
| --- | --- | --- | --- |
| `SteadicamGimbal` (`steadicam_gimbal`) | Iso-elastic 2nd-order translational arm ($\omega_n, \zeta$) + physical pendulum roll/pitch inertia: $I \ddot{\theta} + c \dot{\theta} + m g L \sin\theta = \tau_{\text{op}} + 0.12\,m L a_x$ | `sledMass=14.5 kg`, `pendulumArm=0.34 m`, `rollInertia=1.65 kg·m²`, `rollDamping=3.8`, `posOmega=5.2`, `posDamping=0.96` | Attenuates $5.5\text{ Hz}$ stride jitter RMS by **$> 75\%$** (`outRms < 0.25 * inRms`, `Test 4C`); authentic centrifugal horizon roll lag on hard turns |
| `TechnocraneJib` (`technocrane_jib`) | 2nd-order spherical pivot kinematics $(\text{az}, \text{el}, L)$ around `cranePivotWorldM` + boom tip flex resonance `0.004 * elVel * sin(2π * flexHz * t)` + $1.8\omega_n$ Libra remote head | `boomMin=1.8 m`, `boomMax=9.5 m`, `pivotOmega=4.2`, `pivotDamping=0.92`, `boomFlexHz=2.8 Hz` | Smooth sweeping elevation arcs with realistic vertical boom whip on sudden stops |
| `DollyTrack` (`dolly_track`) | 1D rail carriage mass-spring-damper ($k = 8 m$, drag $c$) along `dollyStartM -> dollyEndM` + speed-scaled rail-joint wheel chatter $\propto |\dot{s}| \sin^6(2\pi s / d_{\text{joint}})$ | `dollyMass=145 kg`, `dragCoeff=220`, `jointSpacing=2.4 m`, `chatterAmp=0.45 mm` | Heavy momentum start/stop on steel track with subtle periodic rail-seam micro-impulse |
| `HeavyShoulderRig_18kg` (`heavy_shoulder_18kg`) | Mass-scaled angular/linear inertia ($\omega = \omega_0 \sqrt{18 / m}$) + dual-harmonic operator breathing sway ($\sin\phi + 0.25\sin 2\phi$ vertical, coupled pitch & $0.7\times$ roll) | `shoulderMass=18.0 kg`, `breathFreq=0.22 Hz`, `breathPitch=0.0045 rad`, `breathVert=8 mm`, `omega=6.5`, `damping=0.85` | Grounded handheld documentary/large-format cinema weight (used in Hoytema preset) |
| `PursuitArm` (`pursuit_arm`) | High-speed vehicle chase arm with longitudinal acceleration lag `-0.015 * externalAccelMps2` + active gyro horizon stiffness/damping | `horizonStiffness=45`, `horizonDamping=12`, `accelLag=0.14 s` | Tight horizon lock while visibly "pulling back" on hard vehicle launches |
| `BoltMotionControlRobot` (`bolt_motion_control`) | Stateless binary-search $C^2$ quintic minimum-jerk evaluation over sorted `MotionControlKeyframe` timestamps (`evaluateBoltRobotExact(passTimeSec)`) | `max_motion_keyframes` (default `512`, up to `262144`) | **Bit-exact (`memcmp == 0`, `0.000000 mm` diff)** across unlimited repeated VFX multi-pass captures (`Test 4B`) |

---

## 5. Exact GPU Struct Byte-Offset Layouts, Metal Binding Tables & Private `MTLHeap` Architecture

### 5.1 `GhostPairGpu` (`48 B`, 16-Byte Aligned)

```text
Offset (B)  Size   Field                Type      Component Packing
----------  -----  -------------------  --------  ----------------------------------------------------------------
0x00 (  0)  16 B   geom0                float4    x=chiefMag m_k | y=ghostRadiusUv | z=anamSqueeze | w=vigCutoffR
0x10 ( 16)  16 B   spectralTint         float4    xyz=R_i(lam)*R_j(lam)*energyScale | w=irisEdgeSharpness
0x20 ( 32)  16 B   meta                 float4    x=surfIdx_i | y=surfIdx_j | z=rimBoost | w=dispersionShift
----------  -----
Total:      48 B   static_assert(sizeof(GhostPairGpu) == 48u)
```

### 5.2 `OpticalTransferFit4DGpu` (`128 B` = 1 Apple Silicon Cache Line)

```text
Offset (B)  Size   Field                Type      Component Packing
----------  -----  -------------------  --------  ----------------------------------------------------------------
0x00 (  0)  16 B   radialDistPolyR      float4    (c1_R, c3_R, c5_R, anamScaleX)
0x10 ( 16)  16 B   radialDistPolyG      float4    (c1_G, c3_G, c5_G, anamScaleX)
0x20 ( 32)  16 B   radialDistPolyB      float4    (c1_B, c3_B, c5_B, anamScaleX)
0x30 ( 48)  16 B   comaAstigPoly        float4    x=petzvalSwirl | y=tangAstig | z=sagAstig | w=coma
0x40 ( 64)  16 B   bokehRadialWeights0  float4    PSF weights at r = {0.00, 0.28, 0.54, 0.76}
0x50 ( 80)  16 B   bokehRadialWeights1  float4    PSF weights at r = {0.88, 0.96, 1.00} | w=onionRingAmp
0x60 ( 96)  16 B   catsEyeCurve0        float4    x=shiftLinear | y=shiftQuad | z=baffleRadius | w=cos4Str
0x70 (112)  16 B   locaFocusShift       float4    x=dfRedMm | y=dfGreenMm | z=dfBlueMm | w=cocPxPerMm
----------  -----
Total:     128 B   static_assert(sizeof(OpticalTransferFit4DGpu) == 128u)
```

### 5.3 `MultiElementLensPrefilterUniforms` (`32 B`) & `MultiElementLensUniforms` (`320 B`)

```text
MultiElementLensPrefilterUniforms (32 B):
0x00 ( 0): [srcWidth:u32][srcHeight:u32][dstWidth:u32][dstHeight:u32]
0x10 (16): [activeFlags:u32][ghostPairCount:u32][irisBladeCount:u32][bokehMode:u32]

MultiElementLensUniforms (320 B = 2.5 x 128 B Apple Silicon Cache Lines):
Offset (B)  Size   Field                Type      Component Packing
----------  -----  -------------------  --------  ----------------------------------------------------------------
0x000 (  0) 16 B   width..activeFlags   uint4     width | height | frameIndex | activeFlags (LensOpticsFeatureFlags)
0x010 ( 16) 16 B   ghost..pad0          uint4     ghostPairCount | irisBladeCount | bokehMode | pad0
0x020 ( 32) 16 B   depthDof0            float4    x=invDepthA | y=invDepthB | z=invFocusCenterCm | w=dofCoeffPx
0x030 ( 48) 16 B   scheimpflug0         float4    x=d(invFocusCm)/dU | y=d(invFocusCm)/dV | z=maxCocPx | w=anamAspect
0x040 ( 64) 16 B   irisParams           float4    x=bladeCurvature | y=irisRotRad | z=viewportAspect | w=locaStrength
0x050 ( 80) 16 B   glareAndGhost0       float4    x=ghostIntensity | y=ghostThresh | z=veilingStr | w=veilingThresh
0x060 ( 96) 16 B   streakParams         float4    xyz=anamorphicStreakTintRgb | w=anamorphicStreakStrength
0x070 (112) 16 B   streakGeom           float4    x=cosStreakAng | y=sinStreakAng | z=streakLenUv | w=exposureGain
0x080 (128) 128 B  fit4d                Struct    OpticalTransferFit4DGpu (bytes 128..255)
0x100 (256) 16 B   irisRingWeights0     float4    CPU-prebaked polygonal iris weights [0..3] (0 GPU trig!)
0x110 (272) 16 B   irisRingWeights1     float4    CPU-prebaked polygonal iris weights [4..7]
0x120 (288) 16 B   irisRingWeights2     float4    CPU-prebaked polygonal iris weights [8..11]
0x130 (304) 16 B   lensMeta             float4    x=nearPlaneCm | y=farPlaneCm | z=focusDistCm | w=eflMm
----------  -----
Total:     320 B   static_assert(sizeof(MultiElementLensUniforms) == 320u)
```

### 5.4 `CinemaHalationExtractUniforms` (`32 B`) & `CinemaSensorAndPrintUniforms` (`384 B` = 3 × 128 B Cache Lines)

```text
CinemaHalationExtractUniforms (32 B):
0x00 ( 0): [srcWidth:u32][srcHeight:u32][dstWidth:u32][dstHeight:u32]
0x10 (16): [exposureGain:f32][halationThreshold:f32][redStrength:f32][greenStrength:f32]

CinemaSensorAndPrintUniforms (384 B = 3 x 128 B Apple Silicon Cache Lines):
Offset (B)  Size   Field                Type      Component Packing
----------  -----  -------------------  --------  ----------------------------------------------------------------
0x000 (  0) 16 B   width..activeFlags   uint4     width | height | frameIndex | activeFlags (CinemaSensorFeatureFlags)
0x010 ( 16) 16 B   mode..shutterType    uint4     colorPipelineMode | sensorTextureId | dpOverlayMode | shutterType
0x020 ( 32) 16 B   sensorNoise0         float4    x=fullWellE | y=lowGainReadE | z=highGainReadE | w=crossoverLin
0x030 ( 48) 16 B   sensorNoise1         float4    x=prnuSigma | y=rollingSkewV | z=exposureGain | w=rollingSkewU
0x040 ( 64) 16 B   sensorQeAndTex       float4    xyz=quantumEfficiencyRgb | w=(microContrast - 1.0)
0x050 ( 80) 16 B   textureGrainParams   float4    x=shadowGrainMult | y=highlightGrainMult | z=shadowLift | w=warmthShift
0x060 ( 96) 16 B   hncsParams0          float4    x=whitePoint | y=shoulderPower | z=desatRate | w=toeStrength
0x070 (112) 16 B   hncsMatRow0          float4    xyz=hncsMatRow0 | w=hncsMix
0x080 (128) 16 B   hncsMatRow1          float4    xyz=hncsMatRow1 | w=edrHeadroom
0x090 (144) 16 B   hncsMatRow2          float4    xyz=hncsMatRow2 | w=noiseSeedSalt
0x0A0 (160) 16 B   negCurve0            float4    xyz=effNegGammaRgb | w=pushDmin
0x0B0 (176) 16 B   negCurve1            float4    xyz=(negDmaxRgb - pushDmin) | w=negMidLog10E
0x0C0 (192) 16 B   negCurve2            float4    x=toeSoftness | y=shoulderSoftness | z=pushExpGain | w=bleachBypassMix
0x0D0 (208) 16 B   dirMatRow0           float4    xyz=dirRow0 | w=bleachContrastBoost
0x0E0 (224) 16 B   dirMatRow1           float4    xyz=dirRow1 | w=bleachDesatStrength
0x0F0 (240) 16 B   dirMatRow2           float4    xyz=dirRow2 | w=printExposureOffsetLog10
0x100 (256) 16 B   printCurve0          float4    xyz=printGammaRgb | w=printDmin
0x110 (272) 16 B   printCurve1          float4    xyz=(printDmaxRgb - printDmin) | w=printMidDensityPivot
0x120 (288) 16 B   printTintAndToe      float4    xyz=printWhiteBalanceTintRgb | w=printToeSoftness
0x130 (304) 16 B   monoWeightsAndGrain  float4    xyz=bwSpectralWeights | w=selwynGrainAmplitude
0x140 (320) 16 B   grainAndHalation0    float4    x=grainClumpPx | y=grainMidtonePeak(0.22) | z=halRedStr | w=halGreenStr
0x150 (336) 16 B   halationParams1      float4    x=halThreshold | y=halRedRadPx(22) | z=halGreenRadPx(9.5) | w=chromaRatio
0x160 (352) 16 B   aspectMatteRect      float4    (minU, minV, maxU, maxV)
0x170 (368) 16 B   dpAssistParams       float4    x=matteOpacity | y=zebraLowIre | z=zebraHighIre | w=focusPeakingGain
----------  -----
Total:     384 B   static_assert(sizeof(CinemaSensorAndPrintUniforms) == 384u)
```

### 5.5 Feature Flag Bitmasks (`LensOpticsFeatureFlags` & `CinemaSensorFeatureFlags`)

| Bit | `LensOpticsFeatureFlags` | `CinemaSensorFeatureFlags` |
| --- | --- | --- |
| `1u << 0` | `kLensFlagDistortion4D` | `kSensorFlagShotAndReadNoise` |
| `1u << 1` | `kLensFlagLateralCa` | `kSensorFlagDualGain` |
| `1u << 2` | `kLensFlagLongitudinalCa` | `kSensorFlagPrnu` |
| `1u << 3` | `kLensFlagBokehPsf` | `kSensorFlagSensorTexture` |
| `1u << 4` | `kLensFlagCatsEyeVignette` | `kSensorFlagHncs` |
| `1u << 5` | `kLensFlagPairwiseGhosts` | `kSensorFlagPhotochemicalPrint` |
| `1u << 6` | `kLensFlagVeilingGlare` | `kSensorFlagDualLayerHalation` |
| `1u << 7` | `kLensFlagAnamorphicStreaks` | `kSensorFlagSilverHalideGrain` |
| `1u << 8` | `kLensFlagScheimpflugTilt` | `kSensorFlagMonochromeStock` |
| `1u << 9` | `kLensFlagNaturalVignette` | `kSensorFlagAspectMatte` |
| `1u << 10` | `kLensFlagSignedDepthAlpha` | `kSensorFlagDpAssistOverlay` |
| `1u << 11` | — | `kSensorFlagRollingShutterSkew` |
| `1u << 12` | — | `kSensorFlagMicroContrast` |

### 5.6 Complete Metal Compute Binding Table & Collaborator Binding Hygiene

All 9 compute kernels run inside dedicated `MTLComputeCommandEncoder` passes with `16×8` threadgroups (`128` threads/TG = 4 SIMD-groups on Apple Silicon), strictly using compute `buffer(0..2)` and `texture(0..6)`. This guarantees **zero conflict** with reserved collaborator graphics-pass slots (fragment `buffer(15)` / `buffer(24)`, vertex `buffer(17)` / `buffer(18)`, and textures `48–51`).

| Kernel Name | Shader File | Dispatch Grid (4K) | `buffer(...)` Bindings | `texture(...)` Bindings | Function Constants |
| --- | --- | --- | --- | --- | --- |
| `frontierLensPrefilter` | `MultiElementLensOptics.metal` | `960×540` (`60×68` TG) | `0`: Prefilter (`32 B`) · `1`: Lens (`320 B`) | `0`: `texHdr` · `1`: `texDepth` · `2`: `texQuarterColor_` (`RGBA16F`, 16/16 color + 16/16 `gather()` CoC) | None |
| `frontierLensBokehMip0` | `MultiElementLensOptics.metal` | `960×540` (`60×68` TG) | `0`: Prefilter (`32 B`) · `1`: Lens (`320 B`) | `0`: `texQuarterColor_` · `1`: `texBokehPyramidViews_[0]` · `2`: `texHdr` · `3`: `texDepth` | None (CoC-gated 3×3 + full-res edge isolation) |
| `frontierLensBokehDownsample` | `MultiElementLensOptics.metal` | `480×270` → `240×135` | `0`: `uint4(mipW, mipH, lvl, 0)` | `0`: `texBokehPyramidViews_[lvl-1]` · `1`: `texBokehPyramidViews_[lvl]` · `2`: `texQuarterColor_` | None (`[1,3,3,1]/8` depth-aware on mip 1) |
| `frontierLensQuarterBokeh` | `MultiElementLensOptics.metal` | `960×540` (`60×68` TG) | `0`: Prefilter (`32 B`) · `1`: Lens (`320 B`) | `0`: `texQuarterColor_` · `1`: `texQuarterBokeh_` · `2`: `texBokehPyramid_` (3-mip) | None (21-tap `1+4+16` 8-fold Nyquist) |
| `frontierLensVeilMeasure` | `MultiElementLensOptics.metal` | One group per flux node | `0`: Lens (`320 B`) | `0`: `texQuarterColor_` · `1`: `flux_` | Bright-source integration |
| `frontierLensVeilIntegrate` | `MultiElementLensOptics.metal` | One thread per node, twice | `0`: `sigma` · `1`: `vertical` | `flux_` ↔ `scattering_` | Resource barrier between axes |
| `frontierLensGhostsAndGlare` | `MultiElementLensOptics.metal` | `480×270` (`30×34` TG) | `0`: Prefilter · `1`: Lens · `2`: `bufGhostPairs_` | `0`: `texQuarterColor_` · `1`: `texEighthGhosts_` · `2`: `flux_` | Reads completed veil (aliased at `offWave2`) |
| `frontierLensStandaloneComposite` | `MultiElementLensOptics.metal` | `3840×2160` (`240×270` TG) | `0`: Lens (`320 B`) | `0`: `texHdr` · `1`: `texDepth` · `2`: `texQuarterBokeh_` · `3`: `texEighthGhosts_` · `4`: `texOut` · `5`: `texQuarterColor_` | None (calls `objective::project`) |
| `frontierSensorHalationExtract` | `CinemaSensorAndPrint.metal` | `480×270` (`30×34` TG) | `0`: Halation (`32 B`) | `0`: `texSrc` (sample) · `1`: `texHalationOut` (write) | None |
| `frontierSensorAndPrintStandalone` | `CinemaSensorAndPrint.metal` | `3840×2160` (`240×270` TG) | `0`: Sensor (`384 B`) | `0`: `texHdr` · `1`: `texEighthHalation_` · `2`: `texOut` | None |
| `frontierCinemaCombinedComposite` | `CinemaSensorAndPrint.metal` | `3840×2160` (`240×270` TG) | `0`: Lens (`320 B`) · `1`: Sensor (`384 B`) | `0`: `texHdr` · `1`: `texDepth` · `2`: `texQuarterBokeh_` · `3`: `texEighthGhosts_` · `4`: `texEighthHalation_` · `5`: `texQuarterColor_` · `6`: `texOut` | `FC(0..3)`: `kFrontierEnableDpOverlays`, `kFrontierFilmOnlyFastPath`, `kFrontierLensFlags`, `kFrontierSensorFlags` |

### 5.7 Private Placement `MTLHeap` Allocation & Aliasing Map at 4K (`3840×2160`)

`MultiElementLensPipeline::initialize()` packs the entire optical pyramid inside a single `MTLHeapTypePlacement` (`MTLStorageModePrivate`, `MTLHazardTrackingModeUntracked`) heap and **aliases** the 3-level mipmapped bokeh pyramid (`texBokehPyramid_`, dead once `frontierLensQuarterBokeh` completes) at offset `offWave2` with Branch B (`texEighthGhosts_` + `flux_` + `scattering_`), separated by an explicit `MTLBarrierScopeTextures` barrier. Pre-built per-level views (`texBokehPyramidViews_[0..2]`) are created once during `initialize()`, guaranteeing **zero steady-state VRAM leaks**:

| Owner Pipeline | Resource | Resolution | `MTLPixelFormat` | Heap Slot / Aliasing | Storage / Usage |
| --- | --- | --- | --- | --- | --- |
| `MultiElementLensPipeline` | `texQuarterColor_` | `960 × 540` | `RGBA16Float` (8 B/px) | `offQCol` (`~3.98 MiB`: `.rgb` 16-px HDR, `.a` 16-px SignedCoC) | `MTLHeapTypePlacement` (`Private`) |
| `MultiElementLensPipeline` | `texQuarterBokeh_` | `960 × 540` | `RG11B10Float` (4 B/px) | `offQBok` (`~2.11 MiB`: 21-tap Nyquist LoCA bokeh output) | Same `MTLHeap` (`alignUp` offset) |
| `MultiElementLensPipeline` | `texBokehPyramid_` (`Views_[0..2]`) | `960×540` 3-mip (`1/4 → 1/16`) | `RG11B10Float` (4 B/px) | **`offWave2` Branch A** (`~2.92 MiB`; dead after `QuarterBokeh`) | Aliased in `MTLHeap` (`0` steady leaks) |
| `MultiElementLensPipeline` | `texEighthGhosts_` + `flux_` + `scattering_` | `480×270` + veil lattice | `RG11B10F` + `RGBA16F` | **`offWave2` Branch B** (`~0.81 MiB`; written after `QuarterBokeh` barrier) | Aliased atop `texBokehPyramid_` |
| `MultiElementLensPipeline` | `bufGhostPairs_` | Dynamic (`64` default) | `GhostPairGpu[N]` | Immutable swap on `uploadGhostPairs()` | `MTLResourceStorageModeShared` |
| `CinemaSensorAndPrintPipeline` | `texEighthHalation_` | `480 × 270` | `RG11B10Float` (4 B/px) | Dedicated placement heap (`~0.6 MiB`) | `MTLHeapTypePlacement` (`Private`) |
| **Combined 4K Total** | — | — | — | **`~9.98 MiB` total live Metal allocated** | **`16.0×` leaner than UE 5.9 (`~160 MiB`, passes `>= 15×` gate)** |

---

## 6. Complete Annotated JSON Configuration Reference, Upward Overrides & 5 Curated DP Presets

All three CinemaFrontier schemas enforce `schema_version == 1` and `ConfigReader::finishStrict()` — unknown keys, missing required fields, or range violations fail loudly with `ConfigError`.

### 6.1 `multi_element_lens_optics_config.json`

**Registry Path:** `Camera/CinemaFrontier/MultiElementLensOptics` → `Engine/Config/Camera/CinemaFrontier/multi_element_lens_optics_config.json`

| JSON Key Path | Type | Valid Range / Allowed Tokens | Default | Physical Meaning |
| --- | --- | --- | ---: | --- |
| `schema_version` | `uint` | `1` | `1` | Strict config schema version |
| `limits.max_surfaces_per_lens` | `uint` | `[2, 4096]` | `32` | Upward-configurable optical surface cap for custom lenses |
| `limits.max_ghost_pairs` | `uint` | `[1, 16384]` | `24` | Max pairwise $(i,j)$ thin-film ghosts uploaded to GPU |
| `limits.ray_grid_rings` | `uint` | `[2, 256]` | `10` | Radial chief-ray rings used by `fitOpticalTransfer4D` |
| `optics.default_prescription` | `string` | `cooke_speed_panchro_50mm_t2`, `panavision_c_series_40mm_anamorphic`, `arri_signature_prime_47mm_t1_8`, `hasselblad_hc_80mm_f2_8_apodized`, `imax_15perf_40mm_65mm`, `custom` | `"cooke_speed_panchro_50mm_t2"` | Initial multi-element glass prescription |
| `optics.bokeh_character` | `string` | `neutral_modern`, `soap_bubble`, `apodized_gaussian`, `swirly_petzval`, `onion_ring` | `"soap_bubble"` | Radial bokeh PSF energy distribution mode |
| `optics.focus_distance_m` | `float` | `[0.1, 10000.0]` | `3.5` | Nominal on-axis focus distance (m) |
| `optics.aperture_fstop` | `float` | `[0.7, 64.0]` | `2.0` | Operating lens aperture $f/\#$ |
| `optics.iris_blade_count` | `uint` | `[3, 18]` | `9` | Diaphragm blade count (pre-baked into 12 outer weights on CPU) |
| `optics.iris_blade_curvature` | `float` | `[0.0, 1.0]` | `0.28` | `0.0` = straight polygon blades, `1.0` = circular aperture |
| `optics.iris_rotation_rad` | `float` | `[-π, +π]` | `0.0` | Aperture polygon orientation angle (rad) |
| `optics.max_coc_px` | `float` | `[0.0, 128.0]` | `18.0` | Maximum signed Circle of Confusion clamp (full-res px) |
| `optics.loca_strength` | `float` | `[0.0, 8.0]` | `1.0` | Longitudinal chromatic aberration multiplier (`0` disables LoCA) |
| `optics.lateral_ca_strength` | `float` | `[0.0, 4.0]` | `1.0` | Per-wavelength lateral CA multiplier (`0` uses green UV only) |
| `optics.distortion_strength` | `float` | `[0.0, 4.0]` | `1.0` | Scales 4D polynomial $c_3, c_5$ radial distortion terms |
| `optics.cats_eye_strength` | `float` | `[0.0, 2.0]` | `1.0` | Off-axis mechanical exit-pupil baffle shift scale |
| `optics.natural_vignette_strength` | `float` | `[0.0, 2.0]` | `0.55` | $\cos^4(\theta)$ natural illumination falloff weight |
| `optics.scheimpflug_tilt_deg` | `float` | `[-25.0, 25.0]` | `0.0` | Vertical lens standard tilt around camera $X$ axis (deg) |
| `optics.scheimpflug_swing_deg` | `float` | `[-25.0, 25.0]` | `0.0` | Horizontal lens standard swing around camera $Y$ axis (deg) |
| `ghosts_and_glare.enable_pairwise_ghosts` | `bool` | `true \| false` | `true` | Enables Wave 2b pairwise $(i,j)$ AR coating ghost rendering |
| `ghosts_and_glare.ghost_intensity` | `float` | `[0.0, 10.0]` | `1.0` | Radiant intensity multiplier for traced ghosts |
| `ghosts_and_glare.ghost_threshold` | `float` | `[0.05, 100.0]` | `1.4` | HDR highlight soft-knee extraction threshold for ghosts/streaks |
| `ghosts_and_glare.enable_veiling_glare` | `bool` | `true \| false` | `true` | Enables continuous barrel + multi-surface wide-angle glare |
| `ghosts_and_glare.veiling_glare_strength` | `float` | `[0.0, 4.0]` | `0.14` | Veiling glare additive gain |
| `ghosts_and_glare.veiling_glare_sigma_fraction` | `float` | `[0.025, 0.5]` | `0.068` | Gaussian sigma as a fraction of the shorter image dimension |
| `ghosts_and_glare.veiling_glare_threshold` | `float` | `[0.05, 100.0]` | `1.2` | Soft-knee threshold for veiling glare |
| `ghosts_and_glare.enable_anamorphic_streaks` | `bool` | `true \| false` | `false` | Enables cylindrical horizontal flare streaks |
| `ghosts_and_glare.anamorphic_streak_strength` | `float` | `[0.0, 4.0]` | `0.35` | Streak additive strength |
| `ghosts_and_glare.anamorphic_streak_tint_rgb` | `vec3` | `[0.0, 4.0]^3` | `[0.35, 0.78, 1.0]` | Spectral tint of cylindrical flare streaks |

### 6.2 `cinema_sensor_and_print_config.json`

**Registry Path:** `Camera/CinemaFrontier/CinemaSensorAndPrint` → `Engine/Config/Camera/CinemaFrontier/cinema_sensor_and_print_config.json`

| JSON Key Path | Type | Valid Range / Allowed Tokens | Default | Physical Meaning |
| --- | --- | --- | ---: | --- |
| `schema_version` | `uint` | `1` | `1` | Strict config schema version |
| `limits.max_custom_film_stocks` | `uint` | `[1, 16384]` | `32` | Upward-configurable cap for `CustomFilmStockRegistry` |
| `sensor.color_pipeline_mode` | `string` | `linear_bypass`, `hncs`, `negative_to_print`, `arri_reveal_dual_gain` | `"negative_to_print"` | Active color science & print pipeline |
| `sensor.sensor_texture` | `string` | `k445_default`, `p429_nostalgic`, `g522_shadow`, `f568_deep` | `"k445_default"` | ARRI-style sensor micro-contrast & organic grain texture |
| `sensor.shutter_type` | `string` | `leaf`, `rotary_180`, `electronic_rolling` | `"rotary_180"` | Shutter geometry (`leaf` enforces strictly zero skew) |
| `sensor.full_well_capacity_e` | `float` | `[1000.0, 1000000.0]` | `160000.0` | Photosite full-well capacity ($e^-$) |
| `sensor.low_gain_read_noise_e` | `float` | `[0.1, 50.0]` | `1.2` | HCG shadow-branch read noise floor ($e^-$) |
| `sensor.high_gain_read_noise_e` | `float` | `[0.5, 200.0]` | `7.8` | LCG highlight/single-gain read noise floor ($e^-$) |
| `sensor.dual_gain_crossover_lin` | `float` | `[0.002, 0.5]` | `0.055` | Linear luminance crossover from HCG to LCG |
| `sensor.prnu_sigma` | `float` | `[0.0, 0.05]` | `0.0035` | Fixed-pattern photosite gain standard deviation |
| `sensor.iso` | `float` | `[25.0, 409600.0]` | `800.0` | Current exposure index ISO |
| `sensor.base_iso` | `float` | `[25.0, 12800.0]` | `800.0` | Native sensor base ISO |
| `sensor.shutter_angle_deg` | `float` | `[11.25, 360.0]` | `180.0` | Rotary shutter opening angle (deg) |
| `sensor.rolling_readout_ms` | `float` | `[0.0, 40.0]` | `0.0` | Sensor rolling scanout time (ms) |
| `sensor.enable_dual_gain` | `bool` | `true \| false` | `true` | Enables dual-gain HCG/LCG noise floor switching |
| `sensor.enable_shot_read_noise` | `bool` | `true \| false` | `true` | Enables physical Poisson shot + Gaussian read noise |
| `sensor.enable_prnu` | `bool` | `true \| false` | `true` | Enables static PRNU fixed pattern |
| `sensor.enable_sensor_texture` | `bool` | `true \| false` | `true` | Enables ARRI-style sensor texture micro-contrast/grain |
| `hncs.white_point` | `float` | `[2.0, 256.0]` | `16.0` | Extended medium-format linear white ceiling |
| `hncs.shoulder_power` | `float` | `[0.5, 3.0]` | `1.18` | Highlight shoulder rolloff power $p$ |
| `hncs.desat_rate` | `float` | `[0.0, 2.0]` | `0.22` | Constant-hue specular highlight desaturation rate |
| `hncs.toe_strength` | `float` | `[0.0, 0.5]` | `0.04` | Shadow toe softness |
| `hncs.mix_weight` | `float` | `[0.0, 1.0]` | `1.0` | Wet/dry HNCS mix |
| `photochemical.negative_stock` | `string` | `kodak_5219_500t`, `kodak_5207_250d`, `kodak_5222_doublex`, `fuji_eterna_500t` | `"kodak_5219_500t"` | Stage 1 camera negative emulsion |
| `photochemical.print_stock` | `string` | `kodak_2383_d65`, `kodak_2383_d55`, `fuji_3513`, `silver_gelatin_bw` | `"kodak_2383_d65"` | Stage 2 optical contact print emulsion |
| `photochemical.film_format_gate` | `string` | `imax_15perf_65mm`, `medium_format_645`, `full_frame_36x24`, `super35_3perf`, `super16` | `"super35_3perf"` | Physical gate controlling Selwyn grain scale |
| `photochemical.push_pull_stops` | `float` | `[-2.0, 2.0]` | `0.0` | ECN-2 bath push/pull stops |
| `photochemical.bleach_bypass_mix` | `float` | `[0.0, 1.0]` | `0.0` | ENR metallic silver retention mix |
| `photochemical.bleach_contrast_boost` | `float` | `[0.0, 2.0]` | `0.62` | Density contrast boost per unit `bleach_bypass_mix` |
| `photochemical.bleach_desat_strength` | `float` | `[0.0, 1.0]` | `0.72` | Chroma desaturation per unit `bleach_bypass_mix` |
| `photochemical.print_exposure_offset_log10` | `float` | `[-1.5, 1.5]` | `0.0` | Printer-light contact print exposure offset ($\log_{10}$) |
| `photochemical.grain_scale_multiplier` | `float` | `[0.0, 5.0]` | `1.0` | Artistic multiplier atop Selwyn gate scaling |
| `photochemical.enable_halation` | `bool` | `true \| false` | `true` | Enables Wave 2c dual-layer red/green film-base halation |
| `photochemical.enable_silver_grain` | `bool` | `true \| false` | `true` | Enables format-accurate silver-halide dye-cloud grain |
| `dp_assist.aspect_matte_opacity` | `float` | `[0.0, 1.0]` | `0.0` | Opacity of letterbox/pillarbox matte outside safe rect |
| `dp_assist.zebra_low_ire` | `float` | `[10.0, 95.0]` | `68.0` | Skin-key zebra lower IRE threshold (`[low, low+5]`) |
| `dp_assist.zebra_high_ire` | `float` | `[50.0, 105.0]` | `95.0` | Highlight-clipping zebra IRE threshold |

### 6.3 `cinema_rig_and_motion_control_config.json`

**Registry Path:** `Camera/CinemaFrontier/CinemaRigAndMotionControl` → `Engine/Config/Camera/CinemaFrontier/cinema_rig_and_motion_control_config.json`

| JSON Key Path | Type | Valid Range / Allowed Tokens | Default | Physical Meaning |
| --- | --- | --- | ---: | --- |
| `schema_version` | `uint` | `1` | `1` | Strict config schema version |
| `limits.max_follow_focus_marks` | `uint` | `[1, 65536]` | `64` | Upward-configurable `FollowFocusServo` cue mark limit |
| `limits.max_motion_keyframes` | `uint` | `[2, 262144]` | `512` | Upward-configurable Bolt Motion-Control keyframe cap |
| `limits.max_dolly_track_points` | `uint` | `[2, 65536]` | `256` | Upward-configurable dolly track waypoint cap |
| `mount.default_mount` | `string` | `steadicam_gimbal`, `technocrane_jib`, `dolly_track`, `heavy_shoulder_18kg`, `pursuit_arm`, `bolt_motion_control` | `"steadicam_gimbal"` | Active physical camera mount |
| `mount.steadicam_sled_mass_kg` | `float` | `[2.0, 60.0]` | `14.5` | Steadicam sled mass $m$ (kg) |
| `mount.steadicam_pendulum_arm_m` | `float` | `[0.05, 1.5]` | `0.34` | Gimbal-to-CG pendulum arm $L$ (m) |
| `mount.steadicam_roll_inertia_kg_m2` | `float` | `[0.1, 20.0]` | `1.65` | Roll moment of inertia $I$ ($\text{kg}\cdot\text{m}^2$) |
| `mount.steadicam_roll_damping` | `float` | `[0.2, 40.0]` | `3.8` | Angular gimbal viscous damping $c$ |
| `mount.steadicam_pos_omega` | `float` | `[0.5, 40.0]` | `5.2` | Iso-elastic arm translational natural frequency $\omega_n$ |
| `mount.steadicam_pos_damping` | `float` | `[0.3, 2.0]` | `0.96` | Iso-elastic arm damping ratio $\zeta$ |
| `mount.crane_boom_min_length_m` | `float` | `[0.5, 10.0]` | `1.8` | Minimum telescoping Technocrane boom length (m) |
| `mount.crane_boom_max_length_m` | `float` | `[1.0, 40.0]` | `9.5` | Maximum telescoping Technocrane boom length (m) |
| `mount.dolly_mass_kg` | `float` | `[20.0, 1000.0]` | `145.0` | Dolly carriage + operator mass (kg) |
| `mount.dolly_joint_spacing_m` | `float` | `[0.5, 10.0]` | `2.4` | Track segment joint spacing (m) |
| `mount.dolly_chatter_amplitude_m` | `float` | `[0.0, 0.02]` | `0.00045` | Vertical rail-seam wheel impulse amplitude (m) |
| `mount.shoulder_mass_kg` | `float` | `[2.0, 40.0]` | `18.0` | Cinema shoulder rig mass (kg) |
| `mount.shoulder_breath_freq_hz` | `float` | `[0.05, 1.0]` | `0.22` | Operator breathing cycle frequency (Hz) |
| `scheimpflug.focus_distance_m` | `float` | `[0.1, 10000.0]` | `3.5` | On-axis focus distance $z_0$ (m) |
| `scheimpflug.focal_length_mm` | `float` | `[8.0, 600.0]` | `50.0` | Lens focal length $f$ (mm) |
| `scheimpflug.aperture_fstop` | `float` | `[0.7, 64.0]` | `2.8` | Aperture $N$ for Scheimpflug CoC |
| `scheimpflug.sensor_width_mm` | `float` | `[4.0, 100.0]` | `36.0` | Sensor width (mm) |
| `scheimpflug.sensor_height_mm` | `float` | `[3.0, 80.0]` | `24.0` | Sensor height (mm) |
| `scheimpflug.tilt_deg` | `float` | `[-25.0, 25.0]` | `0.0` | Vertical standard tilt (deg) |
| `scheimpflug.swing_deg` | `float` | `[-25.0, 25.0]` | `0.0` | Horizontal standard swing (deg) |
| `follow_focus.max_speed_diopters_per_sec` | `float` | `[0.1, 30.0]` | `5.0` | Maximum FIZ motor slew rate (diopters/s) |
| `follow_focus.natural_omega` | `float` | `[0.5, 100.0]` | `14.0` | Motor 2nd-order natural frequency |
| `follow_focus.damping_ratio` | `float` | `[0.35, 2.0]` | `0.95` | Motor damping ratio |
| `follow_focus.human_hunting_amp_diopters` | `float` | `[0.0, 0.35]` | `0.0` | Optional 1st AC focus-puller hunting amplitude |
| `follow_focus.human_hunting_hz` | `float` | `[0.5, 12.0]` | `3.2` | Optional 1st AC hunting oscillation frequency (Hz) |
| `framing_and_assist.default_aspect_matte` | `string` | `none_full_gate`, `imax_gt_1_43`, `imax_digital_1_90`, `scope_2_39`, `flat_1_85`, `hasselblad_4_3` | `"scope_2_39"` | Active aspect ratio matte |
| `framing_and_assist.default_dp_overlay` | `string` | `off`, `false_color_ire`, `zebra_70`, `zebra_95`, `focus_peaking` | `"off"` | Active DP exposure/focus assist overlay |

### 6.4 Curated DP Camera Preset Catalog (`Engine/Presets/Subsystems/CinemaCameraFrontier/`)

Every preset carries an 11-key RFC 8259 `preset_manifest.json` (`recommended_stack_layer: 5`) and deep-JSON sparse overlays across all three modules (`ConfigRegistry::addOverrideSearchRoot(presetDir)`):

| Preset ID | Prescription & Bokeh | Color Science & Print | Sensor Texture / Shutter / ISO | Rig Mount / Scheimpflug / Matte |
| --- | --- | --- | --- | --- |
| `ARRI_Alexa35_K445_Anamorphic` | `panavision_c_series_40mm_anamorphic`, `soap_bubble`, `T/2.0`, 7 blades, cyan streaks (`0.65`) | `arri_reveal_dual_gain` (halation/grain off) | `k445_default`, `rotary_180`, ISO `800/800`, 17-stop dual-gain | `pursuit_arm`, $24.89 \times 18.66\text{ mm}$, `scope_2_39` |
| `Cooke_SpeedPanchro_SoapBubble` | `cooke_speed_panchro_50mm_t2`, `soap_bubble`, `T/2.0`, 9 blades, LoCA `1.35`, ghosts `1.25` | `negative_to_print`: `kodak_5219_500t` → `kodak_2383_d55`, S35 3-perf | `p429_nostalgic`, `rotary_180`, ISO `500/500` | `steadicam_gimbal`, 1st AC hunting `0.015 D`, `flat_1_85` |
| `Hasselblad_MediumFormat_HNCS` | `hasselblad_hc_80mm_f2_8_apodized`, `apodized_gaussian`, `f/2.8`, 9 blades ($c=0.65$), ghosts `0.35` | `hncs` (`white_point=24.0`, `shoulder=1.15`, `desat=0.20`), `medium_format_645` | `k445_default`, **`leaf`** (`0 ms` skew), ISO `100/100` | `dolly_track`, $53.4 \times 40.0\text{ mm}$, `hasselblad_4_3` |
| `Hoytema_Scheimpflug_BleachBypass` | `imax_15perf_40mm_65mm`, `neutral_modern`, `f/2.8`, 11 blades, **tilt `-5.1°`** | `negative_to_print`: `kodak_5219_500t` (`push +1.0`) → `kodak_2383_d65`, **65% ENR bleach bypass**, IMAX 15-perf | `g522_shadow`, `rotary_180`, ISO `1000/500` | `heavy_shoulder_18kg`, $70.41 \times 52.63\text{ mm}$, `imax_gt_1_43` |
| `IMAX_15Perf_70mm_Print2383` | `imax_15perf_40mm_65mm`, `neutral_modern`, `f/2.8`, 11 blades ($c=0.60$), LoCA `0.20` | `negative_to_print`: `kodak_5207_250d` → `kodak_2383_d65`, **IMAX 15-perf** ultra-fine Selwyn grain | `f568_deep`, `rotary_180`, ISO `250/250` | `technocrane_jib`, $70.41 \times 52.63\text{ mm}$, `imax_gt_1_43` |

---

## 7. Compilable End-to-End C++20 & Objective-C++ Production Examples

### 7.1 Loading a DP Preset, Solving 3D Scheimpflug Focus & Compiling the Fused 4K Metal Frame

```cpp
#include "Engine/Camera/CinemaFrontier/CinemaRigAndMotionControl.hpp"
#include "Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.hpp"
#include "Engine/Camera/CinemaFrontier/MultiElementLensOptics.hpp"
#include "Engine/Core/Config.hpp"

#include <filesystem>
#include <stdexcept>
#include <vector>

namespace demo {

using namespace engine::camera::cinema_frontier;
using namespace engine::core;

struct CinemaFrontierSession {
    LensPrescription lens{};
    OpticalTransferFit4D fit4d{};
    std::vector<GhostPairGpu> ghosts{};
    DualGainSensorState sensor{};
    HncsColorState hncs{};
    PhotochemicalFilmState film{};
    CinemaColorPipelineMode colorMode = kColorPipelineNegativeToPrint;
    CinemaRigController rig{};

    void loadWithPreset( const std::string& engineRoot, const std::string& presetId ) {
        ConfigRegistry reg( engineRoot );
        if ( !presetId.empty() ) {
            const std::filesystem::path presetDir =
                std::filesystem::path( engineRoot ) / "Engine" / "Presets" / presetId;
            reg.addOverrideSearchRoot( presetDir );
        }

        auto lensCfg = MultiElementLensOpticsConfig::loadDefaultConfig( reg );
        auto sensCfg = CinemaSensorAndPrintConfig::loadDefaultConfig( reg );
        auto rigCfg  = CinemaRigAndMotionControlConfig::loadDefaultConfig( reg );
        if ( !lensCfg || !sensCfg || !rigCfg ) {
            throw std::runtime_error( "Failed loading strict CinemaFrontier configs" );
        }

        lens = LensPrescriptionLibrary::fromPresetId( lensCfg.value()->defaultPrescription );
        lens.bokehMode = lensCfg.value()->bokehMode;
        lens.currentApertureFStop = lensCfg.value()->apertureFStop;
        lens.irisBladeCount = lensCfg.value()->irisBladeCount;
        lens.irisBladeCurvature = lensCfg.value()->irisBladeCurvature;

        // Precompute < 32 KiB 4D optical transfer fit & pairwise thin-film AR ghosts off hot path
        fit4d  = fitOpticalTransfer4D( lens, lensCfg.value()->rayGridRings );
        ghosts = tracePairwiseCoatingGhosts( lens, lensCfg.value()->maxGhostPairs );

        colorMode = sensCfg.value()->colorPipelineMode;
        sensor    = sensCfg.value()->sensor;
        hncs      = sensCfg.value()->hncs;
        film      = sensCfg.value()->film;

        rig.applyConfig( *rigCfg.value() );

        // Optional: Solve exact 3D Scheimpflug vertical tilt for simultaneous 1.5 m foreground & 40 m horizon!
        rig.scheimpflug().solveVerticalTiltForTwoUvDepths( 0.85f, 1.5f, 0.15f, 40.0f );
    }
};

#ifdef __OBJC__
// Zero-allocation per-frame fused 4K Metal execution (~9.98 MiB total aliased private heaps, < 0.50 ms p50 target)
void encodeCinemaFrontierFrame( CinemaFrontierSession& s,
                                MultiElementLensPipeline& lensPipe,
                                CinemaSensorAndPrintPipeline& sensorPipe,
                                id<MTLCommandBuffer> cmd,
                                id<MTLTexture> texHdr4k,
                                id<MTLTexture> texDepth4k,
                                id<MTLTexture> texOut4k,
                                const CameraMountTargetInput& rigInput,
                                double dtSec,
                                uint32_t frameIndex ) noexcept {
    // 1. Step physical mount & follow-focus servo (0 heap allocations!)
    const CinemaCameraPose& pose = s.rig.stepMount( rigInput, dtSec );

    // 2. Build compact GPU packets (320 B + 384 B, 0 heap allocations!)
    MultiElementLensSceneContext lCtx{};
    lCtx.focusDistanceM          = static_cast<float>( pose.focusDistanceM );
    lCtx.apertureFStop           = static_cast<float>( pose.apertureFStop );
    lCtx.scheimpflugTiltDeg      = s.rig.scheimpflug().tiltDeg;
    lCtx.scheimpflugSwingDeg     = s.rig.scheimpflug().swingDeg;
    lCtx.enableAnamorphicStreaks = ( s.lens.anamorphicStreakStrength > 1e-4f );
    lCtx.anamorphicStreakStrength = s.lens.anamorphicStreakStrength;
    lCtx.anamorphicStreakTintRgb = s.lens.anamorphicStreakTint;
    lCtx.frameIndex              = frameIndex;

    CinemaSensorSceneContext sCtx{};
    sCtx.aspectMatteRect    = computeAspectMatteRect( s.rig.aspectMatte(), 3840.0f / 2160.0f );
    sCtx.aspectMatteOpacity = ( s.rig.aspectMatte() != AspectMatteId::None_FullGate ) ? 1.0f : 0.0f;
    sCtx.dpOverlayMode      = s.rig.dpOverlay();
    sCtx.frameIndex         = frameIndex;

    const MultiElementLensGpuPacket lensPkt = buildMultiElementLensGpuPacket(
        s.lens, s.fit4d, static_cast<uint32_t>( s.ghosts.size() ), 3840u, 2160u, lCtx );
    const CinemaSensorAndPrintGpuPacket sensPkt = buildCinemaSensorAndPrintGpuPacket(
        s.colorMode, s.sensor, s.hncs, s.film, 3840u, 2160u, sCtx );

    // 3. Single concurrent MTLComputeCommandEncoder: Wave 1 -> Wave 2 (3-way parallel) -> Fused 4K Wave 3!
    sensorPipe.encodeCombinedWithLens( cmd, lensPipe, lensPkt, sensPkt, texHdr4k, texDepth4k, texOut4k );
}
#endif

} // namespace demo
```

### 7.2 Custom Multi-Element Prescription, Custom Film Stock Registration & Bolt Multi-Pass Capture

```cpp
#include "Engine/Camera/CinemaFrontier/CinemaRigAndMotionControl.hpp"
#include "Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.hpp"
#include "Engine/Camera/CinemaFrontier/MultiElementLensOptics.hpp"

#include <array>

void authorCustomOpticsStockAndBoltPass() {
    using namespace engine::camera::cinema_frontier;

    // 1. Author a custom coated biconvex crown element (bounded by max_surfaces_per_lens)
    std::array<OpticalSurface, 2> surfs{};
    surfs[0].radiusMm = +55.0f;
    surfs[0].thicknessMm = 6.0f;
    surfs[0].semiApertureMm = 18.0f;
    surfs[0].glass = OpticalGlass::schottN_BK7();
    surfs[0].coatingThicknessNm = 99.64f;
    surfs[0].coatingIor = 1.38f;

    surfs[1].radiusMm = -55.0f;
    surfs[1].thicknessMm = 50.0f;
    surfs[1].semiApertureMm = 18.0f;
    surfs[1].glass = OpticalGlass::air();
    surfs[1].coatingThicknessNm = 99.64f;
    surfs[1].coatingIor = 1.38f;

    auto customLens = buildCustomPrescription(
        "LabBiconvex_54mm", surfs, 36.0f, 24.0f, 2.0f, 9u, kBokehSwirlyPetzval, /*maxSurfacesAllowed=*/64u );
    if ( customLens ) {
        const ParaxialLensMetrics pm = customLens.value().computeParaxialMetrics();
        const OpticalTransferFit4D fit = fitOpticalTransfer4D( customLens.value(), 12u );
        (void)pm;
        (void)fit;
    }

    // 2. Register a custom emulsion above the default 32-stock limit (upward override)
    CustomFilmStockRegistry stockReg( 128u );
    NegativeEmulsionProfile customNeg = NegativeEmulsionProfile::preset( NegativeStockId::Kodak5219_500T );
    customNeg.name = "CustomTungsten_800T";
    customNeg.baseGrainAmplitude = 0.031f;
    auto stockIdx = stockReg.registerNegativeStock( std::move( customNeg ) );
    (void)stockIdx;

    // 3. Program a bit-exact multi-pass Bolt Motion-Control Robot trajectory
    CinemaRigController bolt{};
    bolt.setMountType( CameraMountType::BoltMotionControlRobot );
    (void)bolt.addBoltKeyframe( MotionControlKeyframe{
        0.0, CinemaCameraPose{ simd_make_double3( 0.0, 0.0, 1.5 ), simd_make_double3( 0.0, 0.0, 0.0 ), 35.0, 2.0, 2.0 } } );
    (void)bolt.addBoltKeyframe( MotionControlKeyframe{
        1.5, CinemaCameraPose{ simd_make_double3( 3.0, -1.2, 2.4 ), simd_make_double3( -0.1, 0.5, 0.0 ), 50.0, 4.0, 2.8 } } );

    // Repeated passes at identical timestamps yield memcmp-identical poses (0.000000 mm diff)
    const CinemaCameraPose plateA = bolt.evaluateBoltRobotExact( 0.75 );
    const CinemaCameraPose plateB = bolt.evaluateBoltRobotExact( 0.75 );
    (void)plateA;
    (void)plateB;
}
```

---

## 8. Optical Physics Equations, Invariants, Verification Matrix & Troubleshooting Runbook

### 8.1 Master Mathematical Invariants Verified by `CinemaCameraFrontierTest.mm`

| Suite | Live Proof Target | Mathematical Invariant / Pass Threshold | Negative Control |
| --- | --- | --- | --- |
| **Test 1A** | Sellmeier & Cauchy Dispersion | $n(486.13) > n(587.56) > n(656.27) > 1.35$; $|n_d - \text{catalog}| \le 0.002$; $|V_d - \text{catalog}| \le 0.6$ | Custom Cauchy `(nd, vd)` fallback |
| **Test 1B** | Abeles Thin-Film AR Coatings | Uncoated N-BK7 $\in (4.0\%, 4.5\%)$; $\text{MgF}_2$ @ $550\text{ nm} < 1.5\%$ with $R(486), R(656) > R(550)$; 2-layer $\text{MgF}_2/\text{ZrO}_2 < 0.8\%$ | Uncoated Fresnel baseline |
| **Test 1C–D** | All 5 Prescriptions + Custom API | Paraxial EFL within $\pm 0.35\text{ mm}$; Panavision squeeze $= 2.00 \pm 0.08\times$; `sizeof(OpticalTransferFit4D) < 32768`; Cooke `meanRefl > 2× ARRI`; `secSpec > 0.005 mm` | Empty surfaces & exceeding `maxSurfacesAllowed` rejected |
| **Test 2A (GPU)** | Longitudinal CA (LoCA) | Behind focus ($5.0\text{ m}$): $(G - M) > +0.03$ (green halo); In front ($0.68\text{ m}$): $(G - M) < -0.03$ (magenta halo) | `locaStrength = 0` gives $|G - M| < 10^{-3}$ |
| **Test 2B (GPU)** | Bokeh Character & Cat's-Eye | Cooke SoapBubble `rim > 1.35 * center`; Hasselblad Apodized `center > 2.0 * rim`; Corner Cat's-Eye `tangRim > 1.15 * radClippedRim` | Distinct optical prescriptions |
| **Test 2C (GPU)** | Pairwise $(i,j)$ Ghosts & Veiling Glare | Opposite-quadrant ghost lum `> 0.02`; $\text{MgF}_2$ tint `(R+B)/2 > 1.15 * G`; Veiling scatter `> 0.5` | Both disabled leaks `< 10^{-4}` |
| **Test 3A (GPU)** | Dual-Gain SNR, 4 Textures & Leaf Shutter | $\text{DR} \ge 17.0$ stops; Dual-Gain shadow SNR beats Single-Gain by `$> 6.0\text{ dB}$`; Micro-contrast `P429 < K445 < G522 < F568` | `kShutterLeaf` forces `rollingSkewUvPerRow == 0` |
| **Test 3B (GPU)** | Hasselblad HNCS Skin Hue Lock | Strictly monotonic luma across 8 stops ($2^{-2} \to 2^{+6}$); max opponent hue drift **`< 1.5°`** | Full 8-stop saturation sweep |
| **Test 3C (GPU)** | 5219 → DIR → Bleach → 2383 + Halation | Bleach contrast ratio `> 1.35×` std & red chroma `< 0.85×` std; Push `+1.5` brightens midtone `> 1.4×`; Halation `R > G > B`; Double-X monochrome `R == G == B` | Halation off & monochrome controls |
| **Test 3D (GPU)** | Selwyn Film-Format Grain | `rmsImax > 0.002`, `rmsImax < 0.65 * rmsS35`, `rmsS35 < 0.70 * rmsS16` | `enableSilverGrain = false` gives `RMS < 10^{-5}` |
| **Test 4A (CPU+GPU)** | Scheimpflug Dual-Depth Sharpness | CPU `|CoC| < 0.005 mm` simultaneously at `1.5 m` (bottom) & `40 m` (top) and 3D 3-point plane; GPU checker contrast `> 0.80` on both strips | Planar (`tilt=0`) blurs both (`|CoC| > 0.15 mm`, GPU contrast `< 0.45`) |
| **Test 4B–C** | Bolt Repeatability, Steadicam & 0-Alloc | Bolt 2-pass `memcmp == 0` (`0.000000 mm`); Steadicam $5.5\text{ Hz}$ jitter `outRms < 0.25 * inRms`; **`hotAllocs == 0`** across 360 frames | — |
| **Test 5 (4K GPU)** | 4K M5 Max Latency & VRAM vs UE 5.9 | Fused 4K `RG11B10F` `p50 < 0.50 ms`; total working VRAM `>= 15×` leaner than UE 5.9 (`~160 MiB`) | Warm-clock steady-state batching |
| **Test 6** | Strict JSON, Upward Overrides & 5 Presets | All 3 strict configs + all 5 11-key manifests + overlay verification + upward overrides (`40` stocks, `100` FF marks, `600` Bolt keys) | Rogue key & `schema_version: 2` rejected |

### 8.2 Failure Modes & Production Troubleshooting Runbook

| Symptom | Root Cause | Diagnostic Check | Resolution |
| --- | --- | --- | --- |
| **Pairwise ghosts do not appear in opposite quadrant** | `uploadGhostPairs()` was not called after `tracePairwiseCoatingGhosts()`, or `ghost_threshold` is higher than HDR peak × `exposureGain` | Inspect `pkt.uniforms.ghostPairCount > 0` and verify `texHdrIn` peak radiance exceeds `glareAndGhost0.y / streakGeom.w` | Call `lensPipe.uploadGhostPairs(ghosts)` on lens change; verify HDR light radiance and `ghost_threshold` |
| **LoCA halo colors look inverted or absent** | `loca_strength == 0`, or apochromatic fluorite lens (`ArriSignaturePrime` / `Imax15Perf`) has minimal secondary spectrum | Check `fit.paraxial.secondarySpectrumMm` and `pkt.uniforms.activeFlags & kLensFlagLongitudinalCa` | For vintage green/magenta bokeh fringing, use crown+flint glass (`CookeSpeedPanchro` / `PanavisionCSeries`) with `loca_strength >= 1.0` |
| **Scheimpflug tilted focus blurs near or far plane** | Sign convention flipped (`v = 0` is top of screen, `v = 1` is bottom), or `focusDistanceM` was not updated alongside `tiltDeg` | Verify `signedCocMmAtUvDepth(0.5f, nearV, nearD)` and `(0.5f, farV, farD)` are both `< 0.005f` | Always use `solveVerticalTiltForTwoUvDepths()` or `solveFull3DPlaneForThreePoints()` to set coupled `(focusDistanceM, tiltDeg, swingDeg)` together |
| **Leaf shutter still shows motion skew** | `sensor.shutterType` left on `kShutterRotary180` or `kShutterElectronicRolling` | Check `pkt.uniforms.shutterType == kShutterLeaf` and `pkt.uniforms.sensorNoise1.w == 0.0f` | Set `"shutter_type": "leaf"` in JSON or `sensor.shutterType = kShutterLeaf` |
| **Fused 4K pass misses DP False-Color / Zebra / Matte** | `aspectMatteOpacity == 0` and `dpOverlayMode == kDpOverlayOff` causes `encodeCombinedWithLens` to select `psoCombinedLean_` (`kFrontierEnableDpOverlays = false`) | Check `sensorPkt.uniforms.activeFlags & (kSensorFlagAspectMatte | kSensorFlagDpAssistOverlay)` | Set non-zero `aspectMatteOpacity` or non-`Off` `dpOverlayMode` in `CinemaSensorSceneContext` |
| **Custom prescription or film stock rejected at runtime** | Exceeded default `max_surfaces_per_lens (32)` / `max_custom_film_stocks (32)` / `max_motion_keyframes (512)`, or diverging surface radii (`eflY <= 1.0 mm`) | Read exact `ConfigError::format()` string from `ConfigResult` | Raise the limit key in JSON `limits` object (or call `setMaxCustomStocks()` / `setMaxMotionKeyframes()` / pass `maxSurfacesAllowed`); verify converging paraxial `EFL > 1 mm` and `BFL > 0.5 mm` |
| **Excessive GPU shadow noise at high ISO** | `enable_dual_gain` disabled, locking read noise to LCG `7.8 e-` instead of HCG `1.2 e-` | Verify `sensor.enableDualGain == true` and `dynamicRangeStops() >= 17.0f` | Enable `"enable_dual_gain": true` and tune `dual_gain_crossover_lin` (`0.055` default) |
| **Metal shader fails compilation under `-Werror`** | Header `#pragma once` or duplicate include when assembling runtime source strings | Check `preprocessMetalSource` order (`MultiElementLensOptics.h` before `CinemaSensorAndPrint.h`) | Include `MultiElementLensOptics.h` first when compiling `CinemaSensorAndPrint.metal` |

---

## 9. Exact Surface-by-Surface Prescription Tables, 3×3 DIR Matrices & CPU Struct Byte Maps

### 9.1 11-Surface Double-Gauss Master Core (`LensPrescriptionLibrary::makeDoubleGaussCore`)

Every built-in spherical prime (and the rear master prime of both the Panavision 40mm 2× Anamorphic and the IMAX 15-Perf 40mm Retrofocus) originates from the unscaled 11-surface Mandler/Cooke Double-Gauss topology below before `scaleToTargetEfl(desiredEflYMm)` scales all curvatures, thicknesses, semi-apertures, and aspheres uniformly:

| Surf # | Radius $R_x$ (mm) | Thickness $t$ (mm) | Semi-Ap (mm) | Medium After | Coated | Flags / Notes |
| ---: | ---: | ---: | ---: | --- | :---: | --- |
| `0` | `+36.85` | `4.40` | `16.8` | `crownFront` | Yes | Front positive meniscus (`asphericA4 = +asphericA4`) |
| `1` | `+128.40` | `0.25` | `16.2` | `Air` | Yes | Air gap to front doublet |
| `2` | `+22.85` | `6.20` | `14.8` | `crownMid` | Yes | Front cemented doublet crown |
| `3` | `+62.50` | `2.10` | `13.4` | `flint` | No | Cemented doublet boundary (index-matched optical cement) |
| `4` | `r4FlintAir` (`+17.20` std) | `6.60` | `11.2` | `Air` | Yes | Inner concave flint facing iris (`+16.70` ARRI, `+14.20` Hasselblad, `+17.80` IMAX) |
| `5` | `0.00` (Planar) | `6.40` | `10.6` | `Air` | No | **`isApertureStop = 1`** (+ `isApodizationElement = 1` if `apodStrength > 0`) |
| `6` | `r6FlintAir` (`-18.06` std) | `1.95` | `11.2` | `flint` | Yes | Rear concave flint (`-17.54` ARRI, `-14.91` Hasselblad, `-18.69` IMAX) |
| `7` | `+66.00` | `5.80` | `13.5` | `crownRear` | No | Rear cemented doublet boundary |
| `8` | `-21.85` | `0.25` | `14.8` | `Air` | Yes | Air gap to rear singlet |
| `9` | `+145.00` | `4.10` | `16.2` | `crownRear` | Yes | Rear positive singlet front face |
| `10` | `-38.50` | `38.00` (reset to `bflY`) | `16.4` | `Air` | Yes | Rear exit face (`asphericA4 = -0.5 * asphericA4`) |

### 9.2 Front Cylindrical Galilean Anamorphic Expander (`PanavisionCSeries_40mm_Anamorphic`, Surfaces `0..3`)

Prepended directly in front of the 40 mm scaled Double-Gauss prime, all four front surfaces set `isCylindricalAnamorphic = 1` and `radiusYmm = 0.0` (strictly planar in $Y$ so vertical focal length remains $40.0\text{ mm}$ while horizontal power doubles to $f_X = 20.0\text{ mm}$):

| Surf # | $R_x$ (mm) | $R_y$ (mm) | Thickness (mm) | Semi-Ap (mm) | Glass | Coating (nm / IOR) | Optical Role |
| ---: | ---: | ---: | ---: | ---: | --- | --- | --- |
| `0` | `-24.8016` | `0.0` | `3.2` | `28.0` | `schottN_F2` | `92.0 nm` / `1.38` | Front negative cylindrical flint ($f_{1x} = -40\text{ mm}$); blue/cyan-shifted vintage AR |
| `1` | `0.0` | `0.0` | `38.0` | `28.0` | `Air` | `108.0 nm` / `1.38` | Amber-shifted opposing face; glass reduced thickness $3.2 / 1.62 \approx 2.0\text{ mm} \Rightarrow 40\text{ mm}$ optical gap |
| `2` | `+41.3440` | `0.0` | `4.5` | `32.0` | `schottN_BK7` | `96.0 nm` / `1.38` | Rear positive cylindrical crown ($f_{2x} = +80\text{ mm}$); completes $2.00\times$ afocal Galilean telescope |
| `3` | `0.0` | `0.0` | `4.0` | `30.0` | `Air` | `96.0 nm` / `1.38` | Coupling gap into 40 mm spherical Double-Gauss master prime |

### 9.3 Front Retrofocus Meniscus (`Imax15Perf_40mm_65mmFormat`, Surfaces `0..1`)

Prepended in front of the `CaF2` apochromatic Double-Gauss core (with all core semi-apertures multiplied by `1.45` to cover the $88\text{ mm}+$ image circle of the $70.41 \times 52.63\text{ mm}$ 15-perf 65mm/70mm gate), then scaled uniformly to `40.0 mm` vertical EFL:

| Surf # | $R_x$ (mm) | Thickness (mm) | Semi-Ap (mm) | Glass | 2-Layer AR Coating | Optical Role |
| ---: | ---: | ---: | ---: | --- | --- | --- |
| `0` | `+85.0` | `4.5` | `38.0` | `schottN_LAK9` | `99.64 nm` ($1.38$) + `130.95 nm` ($2.10$) | Wide-angle retrofocus front negative meniscus outer shell |
| `1` | `+42.0` | `14.0` | `30.0` | `Air` | `99.64 nm` ($1.38$) + `130.95 nm` ($2.10$) | Diverging inner meniscus extending back focal clearance for 65mm mirror shutter |

### 9.4 Exact 3×3 DIR (Developer Inhibitor Releasing) Dye-Coupler Inter-Image Matrices

All color negative stocks enforce row sums $= 1.000$ so neutral gray density passes through unchanged while saturated primary dye formation chemically inhibits neighboring emulsion layers:

| Negative Stock | Row 0 (Cyan/Red Coupler) | Row 1 (Magenta/Green Coupler) | Row 2 (Yellow/Blue Coupler) |
| --- | --- | --- | --- |
| `Kodak5219_500T` | `[ +1.19, -0.12, -0.07 ]` | `[ -0.08, +1.17, -0.09 ]` | `[ -0.05, -0.11, +1.16 ]` |
| `Kodak5207_250D` | `[ +1.15, -0.09, -0.06 ]` | `[ -0.07, +1.14, -0.07 ]` | `[ -0.04, -0.08, +1.12 ]` |
| `FujiEterna500T` | `[ +1.14, -0.09, -0.05 ]` | `[ -0.06, +1.18, -0.12 ]` | `[ -0.05, -0.08, +1.13 ]` |
| `Kodak5222_DoubleX` | `[ +1.00,  0.00,  0.00 ]` | `[  0.00, +1.00,  0.00 ]` | `[  0.00,  0.00, +1.00 ]` |

### 9.5 Exact 16-Term 4D Polynomial Basis & CPU Memory Layout of `OpticalTransferFit4D` (`1,152 B`)

`OpticalTransferFit4D::evaluate4D(bandIdx, hx, hy, pu, pv)` maps normalized field coordinates $(h_x, h_y)$ and normalized pupil coordinates $(p_u, p_v)$ (with $r^2 = h_x^2 + h_y^2$, $p^2 = p_u^2 + p_v^2$, and $hp = h_x p_u + h_y p_v$) using the 16-term odd-order degree-3 Seidel optical aberration basis:

```text
Index  Basis Term       Primary Optical Aberration Physical Meaning
-----  ---------------  -----------------------------------------------------------
[ 0]   hx               Paraxial X magnification (c1 * halfSensorW / anamX)
[ 1]   hy               Paraxial Y magnification (c1 * halfSensorH)
[ 2]   pu               Defocus / axial chromatic pupil slope X (df_band * r_ep / f)
[ 3]   pv               Defocus / axial chromatic pupil slope Y (df_band * r_ep / f)
[ 4]   hx * r2          3rd-order radial distortion X (c3 * halfSensorW / anamX)
[ 5]   hy * r2          3rd-order radial distortion Y (c3 * halfSensorH)
[ 6]   pu * p2          3rd-order spherical aberration X
[ 7]   pv * p2          3rd-order spherical aberration Y
[ 8]   hx * p2          Sagittal coma X
[ 9]   hy * p2          Sagittal coma Y
[10]   pu * r2          Field curvature / sagittal astigmatism X
[11]   pv * r2          Field curvature / sagittal astigmatism Y
[12]   hx * hp          Tangential coma cross-term X
[13]   hy * hp          Tangential coma cross-term Y
[14]   pu * hp          Tangential astigmatism cross-term X
[15]   pv * hp          Tangential astigmatism cross-term Y
```

```text
OpticalTransferFit4D CPU POD Memory Map (1,152 B total, strictly < 32,768 B):
Offset (B)   Size     Field                     Type
-----------  -------  ------------------------  -----------------------------------
0x000 (  0)  192 B    polyX                     std::array<std::array<float,16>, 3>
0x0C0 (192)  192 B    polyY                     std::array<std::array<float,16>, 3>
0x180 (384)  256 B    bokehRadialPsf            std::array<float, 64>
0x280 (640)  256 B    catsEyeTransmission       std::array<float, 64>
0x380 (896)  128 B    gpuFit                    OpticalTransferFit4DGpu (16 B align)
0x400 (1024) 120 B    paraxial                  ParaxialLensMetrics (14*double + bool + 7 B pad)
0x478 (1144)   8 B    tail alignment padding    (struct aligned to 16 B boundary)
-----------  -------
Total:       1,152 B  (9 Apple Silicon 128 B L1 cache lines!)
```

---

## 10. Deep GPU Kernel Micro-Architecture, Concentric Tap Geometry & Configuration ER Graph

### 10.1 DS2 / Decima-Class Optics & Zero-Trig Concentric Bokeh Architecture (`MultiElementLensOptics.metal` & `.h`)

To deliver zero-compromise silhouette stability and firefly-free bokeh without GPU Special Function Unit (`sin`/`cos`) stalls, the Frontier DoF pipeline spans four tightly coupled stages:

1. **Wave 1 (`frontierLensPrefilter` — Exact 16/16 Color + 16/16 Hardware `gather()` Depth):**
   - Evaluates **all 4 quadrant bilinear taps** (`uv ± invSrc`, `uv ± crossStep`) summed in `float3` for exact 16/16 pixel energy coverage (eliminating 50% diagonal quadrant skips and aliasing shimmer).
   - Executes **4 hardware `texDepth.gather(nearSampler, uv0..3, int2(0), component::x / w)`** instructions covering all 16 source pixels inside every `4×4` tile (zero 1-of-16 depth snapping!). `accumCocQuad` separates foreground (`c < 0`) and background (`c >= 0`) signed CoCs, preserving foreground dominance (`fgFrac >= 0.25 || |fgMean| >= bgMean`) on straddling silhouettes (`|fgMin| > 0.75 && bgMax > 0.75`) and writing packed `RGBA16F` (`.rgb` = 16-px HDR, `.a` = 16-px `SignedCoC`).
2. **Wave 1b (`frontierLensBokehMip0` + `frontierLensBokehDownsample` — CoC-Gated Depth-Aware 3-Level Bokeh Pyramid):**
   - On uniform-depth tiles (`maxCoc - minCoc <= 1.5 px`, ~98% of screen), `frontierLensBokehMip0` runs an exact separable `[1,2,1;2,4,2;1,2,1]/16` Gaussian in 4 hardware bilinear fetches, and `frontierLensBokehDownsample` uses `±0.75 * invSrc` bilinear taps for exact `[1,3,3,1]/8` anti-aliased mip levels (`Mip 0 = 1/4`, `Mip 1 = 1/8`, `Mip 2 = 1/16`, zero boxcar sidelobes).
   - On depth discontinuities (`> 1.5 px` CoC span), `frontierLensBokehMip0` applies CoC-weighted `3×3` filtering that excludes straddling cells from pure defocused neighbors AND runs full-res `4×4` pure-defocused isolation (`|pCoc| >= 0.75 && pCoc * centerCoc >= 0`) on straddling cells so crisp in-focus edges never contaminate bokeh radiance; `frontierLensBokehDownsample` (`mipLevel == 1`) filters only same-side defocused cells (`|qcVal| >= 0.10 px`).
3. **Wave 2a (`frontierLensQuarterBokeh` — 21-Tap Exact 8-Fold Iris Nyquist Mip-Biased Gather):**
   - Samples `centerSignedCoc` strictly with `filter::nearest` (so foreground `< 0` and background `> 0` never cancel through `0`), skips pixels with `baseRadiusPx < 2.25 px` (handled at full 4K resolution in Wave 3), and selects anti-aliased pyramid LOD via `baseLod = clamp(log2(max(0.40 * baseRadiusPx * 0.25, 1.0)), 0.0, 2.0)`.
   - Evaluates **21 concentric taps** (`1` center + `kBokehRing4` 4 diagonal inner taps at $r = 0.48$ + `kBokehRing16` 16 outer polygonal iris taps at $r = 0.94 \cdot w_{\text{iris}}$ — exact `2 × 8` 8-fold iris Nyquist symmetry, zero GPU trig!) with CPU-prebaked `irisRingWeights0..1`:
     - **Dual-Baffle Mechanical Cat's-Eye:** Symmetric pupil clipping `dBaf = max(length(pDisk - halfShift), length(pDisk + halfShift))` with smooth edge falloff (`catsEyeCurve0`).
     - **Petzval Tangential Swirl:** `pDisk += tangDir * (dot(pDisk, tangDir) * swirlStr)` when `bokehMode == kBokehSwirlyPetzval`.
     - **Anamorphic Horizontal Squeeze:** Scales horizontal disk offset by $1 / \text{anamorphicBokehAspect}$.
     - **2-Band Achromatic LoCA (`locaOuter`):** Splits outer-ring taps into `radRB` / `lodRB` and `radG` / `lodG` (`s = clamp((df - midDf) * scale, ±0.36 * baseRadiusPx)`) so background highlights bloom green rims and foreground highlights bloom magenta rims.
     - **CoC Overlap Occlusion (`evalBokehOcclusionH`):** Prevents crisp foreground silhouettes from leaking into defocused background bokeh while preserving soft foreground bleed.
4. **Wave 3 (`objective::project` in `MultiElementLensOptics.h` + `frontierCinemaCombinedComposite`):**
   - **Full-Res Depth-Aware Small/Medium Bokeh (`0.25 < radius < 3.75 px`):** `sampleFullResSmallMediumBokeh` executes a single-loop, zero-stack-array 1+8 concentric full-resolution gather (`kObjectiveRing8`) with per-tap depth-tested `evalBokehOcclusionH`, smoothly blended into quarter bokeh over `[2.50, 3.75] px` — completely eliminating small-blur (`~1.56 px`) brightness swings while maintaining peak Apple Silicon VGPR occupancy.
   - **Single L2-Cached Quarter-CoC `gather()` + 2×2 Depth-Bilateral Edge Upsampling:** For deep bokeh (`radius >= 3.75 px` and the `[2.50, 3.75] px` blend zone), a single L2-cached `texQuarterColorCoc.gather(nearSampler, uvG, int2(0), component::w)` replaces 4 full-res 4K DRAM depth reads. Uniform deep bokeh (95%+ of screen) takes 1 fast `texQuarterBokeh` fetch; whenever `maxEdge > 2.0 px` on a depth silhouette, `sampleQuarterBokehDepthBilateral` performs a zero-local-array 2×2 depth-bilateral edge upsample.
   - **In-Focus-Gated Micro-Contrast & Post-Distortion Halation:** `frontierCinemaCombinedComposite` gates `kSensorFlagMicroContrast` by `1.0f - smoothstep(0.5f, 2.5f, abs(objectiveSample.signedCocPx))` and samples `texEighthHalation` at distorted `uvG = objectiveSample.field`.

### 10.2 Pairwise $(i,j)$ Ghost Footprint & Soft-Knee Highlight Extraction

Inside `frontierLensGhostsAndGlare` (Wave 2b, $1/8$-res):
- **Soft-Knee Bright Flux Extraction (`extractBrightFlux`):** Prevents harsh temporal flickering when specular highlights cross threshold $T$:
  $$\text{knee} = \max(0.35\,T, 10^{-4}), \qquad \text{soft} = \frac{\text{clamp}(\text{peak} - T + \text{knee}, 0, 2\,\text{knee})^2}{4\,\text{knee}}, \qquad g = \frac{\max(\text{soft}, \text{peak} - T)}{\max(\text{peak}, 10^{-4})}$$
- **Iris ghosts** use the three offsets in `kGhostIris3` for each projected coating pair. Magnification, housing and spectral coating weights come from the objective.
- **Veiling glare** integrates the soft-knee highlight flux on a sensor grid. Two one-dimensional Gaussian integrations distribute this energy over the film before compositing. The earlier diagonal reads made four moving copies of each lamp. The veil affects only scattered highlights. Coating reflections, streaks and the primary image keep their own transfer. Studio lists both intermediate textures.
- **6-Tap Anamorphic Horizontal Streaks:** Samples symmetric pairs along `streakGeom.xy * streakGeom.z` at offsets `±0.25` (`0.30`), `±0.65` (`0.18`), and `±1.15` (`0.10`).

### 10.3 Clumped Silver-Halide Dye-Cloud Grain (`sampleClumpedSilverGrain`)

`CinemaSensorAndPrint.metal` synthesizes spatially coherent silver-halide grain clouds with zero tile repetition and zero noise textures:
1. Divides pixel coordinates by `clumpPx` (scaled by Selwyn gate width: `~0.50 px` on IMAX 65mm vs `1.40 px` on Super35 vs `2.78 px` on Super16) and interpolates 4 corner `unitNoise3` lattice hashes with Hermite smoothstep weights, renormalizing interpolation variance by `1.38f`.
2. Blends fine single-pixel grain (`salt = 313`) with clumped grain (`salt = 101`) using `saturate((clumpPx - 0.5) * 0.75)` so IMAX preserves crisp high-frequency micro-grain while Super16 forms visible organic dye clouds.
3. Separates luminance vs. chromatic dye-cloud variance via `mix(float3(mono), raw, grainChromaRatio)` (forcing pure monochrome when `kSensorFlagMonochromeStock` is set), and shapes amplitude with the midtone H&D grain bell `0.25 + 0.75 * (4 * L * (1 - L))`.

### 10.4 Configuration, Preset Layering & Runtime Ownership Graph (`erDiagram`)

```mermaid
erDiagram
    CONFIG_REGISTRY ||--o{ PRESET_MANIFEST : "layers sparse JSON overrides"
    PRESET_MANIFEST ||--|| LENS_CONFIG : "Camera/CinemaFrontier/multi_element_lens_optics_config.json"
    PRESET_MANIFEST ||--|| SENSOR_CONFIG : "Camera/CinemaFrontier/cinema_sensor_and_print_config.json"
    PRESET_MANIFEST ||--|| RIG_CONFIG : "Camera/CinemaFrontier/cinema_rig_and_motion_control_config.json"
    LENS_CONFIG ||--|| LENS_PRESCRIPTION : "selects prescription & bokehMode"
    LENS_PRESCRIPTION ||--|{ OPTICAL_SURFACE : "ordered front-to-sensor elements"
    OPTICAL_SURFACE }o--|| OPTICAL_GLASS : "Sellmeier/Cauchy n(lambda)"
    LENS_PRESCRIPTION ||--|| OPTICAL_TRANSFER_FIT_4D : "fitOpticalTransfer4D() (1,152 B)"
    LENS_PRESCRIPTION ||--o{ GHOST_PAIR_GPU : "tracePairwiseCoatingGhosts() (48 B each)"
    SENSOR_CONFIG ||--|| DUAL_GAIN_SENSOR_STATE : "ALEV 4 FWC / HCG / LCG / Texture"
    SENSOR_CONFIG ||--|| HNCS_COLOR_STATE : "chromaticity-locked 3x3 + shoulder"
    SENSOR_CONFIG ||--|| PHOTOCHEMICAL_FILM_STATE : "Negative + Print + FormatGate"
    RIG_CONFIG ||--|| CINEMA_RIG_CONTROLLER : "Mount + Scheimpflug + FollowFocus"
    OPTICAL_TRANSFER_FIT_4D ||--|| LENS_GPU_PACKET : "buildMultiElementLensGpuPacket() (320 B)"
    PHOTOCHEMICAL_FILM_STATE ||--|| SENSOR_GPU_PACKET : "buildCinemaSensorAndPrintGpuPacket() (384 B)"
    LENS_GPU_PACKET ||--|| COMBINED_COMPOSITE : "buffer(0) + Wave 1/2a/2b"
    SENSOR_GPU_PACKET ||--|| COMBINED_COMPOSITE : "buffer(1) + Wave 2c + Wave 3 4K"
```

---

## 11. Worked Analytical Derivations, Upward Override Recipes & Curated Preset JSON Snippets

### 11.1 Worked Analytical Calculations

#### A. Panavision C-Series Exact `2.00×` Galilean Cylindrical Squeeze Verification
- Front negative cylinder (`N-F2`, $n_d = 1.62004$): $R_{1x} = -24.8016\text{ mm} \Rightarrow f_{1x} = \dfrac{R_{1x}}{n_d - 1} = \dfrac{-24.8016}{0.62004} = -40.000\text{ mm}$.
- Rear positive cylinder (`N-BK7`, $n_d = 1.51680$): $R_{2x} = +41.3440\text{ mm} \Rightarrow f_{2x} = \dfrac{R_{2x}}{n_d - 1} = \dfrac{+41.3440}{0.51680} = +80.000\text{ mm}$.
- Optical separation $d_{\text{opt}} = \dfrac{3.2}{1.62004} + 38.0 = 39.975\text{ mm} \approx f_{1x} + f_{2x} = 40.0\text{ mm}$ (afocal condition!).
- Angular magnification in $X$: $M_x = -f_{2x} / f_{1x} = 80 / 40 = 2.000\times \Rightarrow f_{\text{eff},X} = 40 / 2.000 = 20.0\text{ mm}$, $f_{\text{eff},Y} = 40.0\text{ mm}$, **squeeze $= 2.00\times$**.

#### B. Scheimpflug Simultaneous `1.5 m` Bottom (`v = 0.85`) & `40 m` Top (`v = 0.15`) Solve (`50 mm`, `36×24 mm`)
- Ray vertical slopes:
  $$t_{y,\text{near}} = (1 - 2 \times 0.85)\frac{24}{2 \times 50} = -0.168, \qquad t_{y,\text{far}} = (1 - 2 \times 0.15)\frac{24}{2 \times 50} = +0.168$$
- Inverse depths: $1/z_{\text{near}} = 0.6667\text{ D}$, $1/z_{\text{far}} = 0.0250\text{ D}$.
- Vertical diopter gradient: $k_y = (0.0250 - 0.6667) / (+0.168 - (-0.168)) = -1.9097\text{ m}^{-1}$.
- Standard tilt angle: $\theta_{\text{tilt}} = \arctan(k_y \cdot 0.050) = \arctan(-0.09549) = \mathbf{-5.45^\circ}$.
- On-axis focus distance: $1/z_0 = 0.6667 - (-1.9097)(-0.168) = 0.3458\text{ D} \Rightarrow z_0 = \mathbf{2.89\text{ m}}$.
- Merklinger hinge distance below optical axis: $J = 0.050 / \sin(5.45^\circ) = \mathbf{0.526\text{ m}}$.
- Resulting Circle of Confusion at both `(0.5, 0.85, 1.5 m)` and `(0.5, 0.15, 40 m)` is **$< 0.005\text{ mm}$** (while planar focus at $2.89\text{ m}$ blurs both beyond $0.15\text{ mm}$!).

#### C. Quarter-Wave Single-Layer $\text{MgF}_2$ Coating Thickness
- At design wavelength $\lambda_0 = 550.0\text{ nm}$ and $\text{MgF}_2$ refractive index $n_1 = 1.38$:
  $$d_1 = \frac{\lambda_0}{4 \, n_1} = \frac{550.0}{4 \times 1.38} = \mathbf{99.6377\text{ nm}} \approx 99.64\text{ nm}$$
- Ideal substrate index for zero reflection would be $n_s = n_1^2 = 1.9044$; on `N-BK7` ($n_s = 1.5185$), single-layer $\text{MgF}_2$ drops $550\text{ nm}$ reflectance from `4.22%` to **`1.26%`** ($< 1.5\%$), while adding a high-index $\text{ZrO}_2$ half-wave inner layer ($d_2 = 130.95\text{ nm}$, $n_2 = 2.10$) drops it further below **`0.8%`**.

### 11.2 Upward Limit Override Example (Raising Zero-Hard-Cap Limits Above Defaults)

Place a sparse project override file in your override search root (e.g., `ConfigOverrides/Camera/CinemaFrontier/multi_element_lens_optics_config.json`) to scale complex zoom lenses, ghost pair budgets, or Bolt VFX takes beyond factory defaults:

```json
{
  "schema_version": 1,
  "limits": {
    "max_surfaces_per_lens": 64,
    "max_ghost_pairs": 128,
    "ray_grid_rings": 24
  }
}
```

And correspondingly for long-take Bolt motion control (`cinema_rig_and_motion_control_config.json`):

```json
{
  "schema_version": 1,
  "limits": {
    "max_follow_focus_marks": 256,
    "max_motion_keyframes": 4096,
    "max_dolly_track_points": 1024
  }
}
```

### 11.3 Reference Sparse Override Snippet: `Hoytema_Scheimpflug_BleachBypass`

From `Engine/Presets/Subsystems/CinemaCameraFrontier/Hoytema_Scheimpflug_BleachBypass/Camera/CinemaFrontier/cinema_sensor_and_print_config.json`:

```json
{
  "schema_version": 1,
  "sensor": {
    "color_pipeline_mode": "negative_to_print",
    "sensor_texture": "g522_shadow",
    "shutter_type": "rotary_180",
    "iso": 1000.0,
    "base_iso": 500.0
  },
  "photochemical": {
    "negative_stock": "kodak_5219_500t",
    "print_stock": "kodak_2383_d65",
    "film_format_gate": "imax_15perf_65mm",
    "push_pull_stops": 1.0,
    "bleach_bypass_mix": 0.65,
    "bleach_contrast_boost": 0.68,
    "bleach_desat_strength": 0.72,
    "enable_halation": true,
    "enable_silver_grain": true
  }
}
```

