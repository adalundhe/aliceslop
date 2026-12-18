# OrraMetal Cinema Camera, Physical Optics, Matte-Box Filters & Film Emulation Reference Manual

> **Scope:** Complete studio-encyclopedic technical reference for OrraMetal's physically grounded cinema camera, lens optics, composable matte-box optical filter stack, photochemical film emulation, and multi-layer camera director:
> - **Physical Cinema Lens, Sensor Gates, Autofocus FIZ Puller & NEON Auto-Exposure:** `Engine/Camera/PhysicalLens.hpp` + `Engine/Config/Camera/physical_lens_config.json`
> - **Composable 264 B Matte-Box Filter Stack, 9 Film Stocks & 3-Wave Metal Pipeline:** `Engine/Camera/OpticalFiltersAndFilm.hpp` + `Engine/Config/Camera/optical_filters_and_film_config.json`
> - **Shared C++20 / Metal ABI (`512 B` Uniforms) & 4K Roofline Compute Shaders:** `Engine/Camera/CameraOptics.h` + `Engine/Camera/CameraOptics.metal`
> - **Multi-Layer Priority Camera Director, Trauma Shake & Deterministic Sequencer:** `Engine/Camera/CameraDirector.hpp` + `Engine/Config/Camera/camera_director_config.json`
> - Verified end-to-end on live **Apple M5 Max (40-core Metal 3/4 GPU)** in `OrraMetal/tests/CinemaCameraOpticsTest.mm` (all 6 CPU & 4K GPU suites passing with `-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror`).
>
> **Verified M5 Max Telemetry:**
> - **CPU Hot Path (`CameraDirector::update` + NEON AE + `buildGpuOpticsPacket`):** **`732 ns/frame`**, **`0` heap allocations** verified over 10,000 frames; standalone `CinemaCameraRig` = **`672 B`** (**`48.8×` leaner** than UE 5.9 `UCineCameraComponent` ~32 KiB!).
> - **4K (`3840×2160`) Metal GPU Execution (`RG11B10F` UE 5.9 parity):** **`0.313 ms`** Full Cinema Stack (Distortion + Abbe CA + Polygonal Anamorphic DoF + 6 Matte-Box Filters + Red-Base Halation + Kodak Vision3 500T + Silver-Halide Grain + Vignette) | **`0.187 ms`** Lean Gameplay Optics!
> - **4K Working GPU VRAM:** Single private placement `MTLHeap` = **`~6.39 MiB`** (**`25.0×` leaner** than UE 5.9's `~160 MiB` 4K DiaphragmDoF + Bloom/Flare + Tonemap working buffers!) with Wave-2 placement aliasing (`texBokehHalfPyramid_` aliases `texGlareCombined_`) and zero steady-state VRAM leaks via pre-built mip views (`texBokehHalfViews_[0..1]`).
> - **Companion Manuals:** [Core RenderGraph, Visibility, TAA & Post](../Render/RenderGraphVisibilityAndTaa.md) · [Default Hybrid Reflections & AAA Visuals](../Render/DefaultHybridReflectionsAndVisuals.md) · [Frontier Lighting & GI](../Render/FrontierLightingAndGi.md) · [Frontier Visuals 2030](../Render/FrontierVisuals2030.md)

---

## Table of Contents

1. [Cinema Camera Architecture, PSO/Filter Decision Tree & 3-Wave Concurrent GPU Graph](#1-cinema-camera-architecture-psofilter-decision-tree--3-wave-concurrent-gpu-graph)
2. [`PhysicalLens`: Cinema Sensors, Continuous Zoom, Focus Breathing, Aberrations, FIZ AF & NEON AE](#2-physicallens-cinema-sensors-continuous-zoom-focus-breathing-aberrations-fiz-af--neon-ae)
3. [`OpticalFiltersAndFilm`: 264 B Zero-Alloc Matte-Box Stack & 9 Photochemical Film Stocks](#3-opticalfiltersandfilm-264-b-zero-alloc-matte-box-stack--9-photochemical-film-stocks)
4. [`CameraDirector`: Multi-Layer Priority Blending, Trauma Shake & Deterministic Sequencer](#4-cameradirector-multi-layer-priority-blending-trauma-shake--deterministic-sequencer)
5. [`CameraOptics.metal`: Deep GPU Micro-Architecture, `~6.39 MiB` Aliased `MTLHeap` Layout & 512 B ABI](#5-cameraopticsmetal-deep-gpu-micro-architecture-639-mib-aliased-mtlheap-layout--512-b-abi)
6. [Complete Production Obj-C++ Integration Recipe & Public C++ API Reference Matrix](#6-complete-production-obj-c-integration-recipe--public-c-api-reference-matrix)
7. [Apple M5 Max 4K Verified Latency & VRAM Scorecard vs. UE 5.9](#7-apple-m5-max-4k-verified-latency--vram-scorecard-vs-ue-59)
8. [Cinematographer Look-Dev Cookbooks](#8-cinematographer-look-dev-cookbooks)
9. [Live Header-vs-Config Audit, Automated GPU Proofs & Troubleshooting Playbook](#9-live-header-vs-config-audit-automated-gpu-proofs--troubleshooting-playbook)
10. [Deep Optical Physics, Color-Science Matrices, Sequencer Math & Worked Reference Tables](#10-deep-optical-physics-color-science-matrices-sequencer-math--worked-reference-tables)
11. [Exact CPU Struct Byte-Offset Maps, Collision/Layer Resolution & Cross-Engine Integration Contracts](#11-exact-cpu-struct-byte-offset-maps-collisionlayer-resolution--cross-engine-integration-contracts)
12. [Inline MSL & CPU Analytical Reference Library + Optical Sign Conventions Cheat Sheet](#12-inline-msl--cpu-analytical-reference-library--optical-sign-conventions-cheat-sheet)

---

## 1. Cinema Camera Architecture, PSO/Filter Decision Tree & 3-Wave Concurrent GPU Graph

### 1.1 Physical Cinema Optics Without Game-Engine Post-Process Bloat

Conventional game engines bolt filmic looks on as a sprawling chain of 10–14 disconnected full-resolution post-processing passes (separate chromatic aberration, separate distortion, multi-pass gather/scatter DiaphragmDoF, 6-level bloom chain, separate streak pass, separate halation pass, separate 3D LUT + grain pass) consuming **`160+ MiB`** of intermediate 4K render targets and **`3–6 ms`** of GPU time, backed by bloated **`32+ KiB`** actor/component trees on CPU.

OrraMetal rebuilds the entire camera pipeline from **first-principles physical optics** and **Apple Silicon roofline engineering**:

| Pillar | Hardware-First Design | Verified M5 Max Result |
| --- | --- | --- |
| **Compact Zero-Alloc CPU State** | Trivially copyable POD structs: `SensorGate` (`28 B`), `PhysicalLensState` (`<= 256 B`), `OpticalFilterStack` (`264 B`), `FilmStockState` (`52 B`), `AutofocusPuller` (`60 B`), `AutoExposureMeter` (`48 B`) | Standalone `CinemaCameraRig` = **`672 B`** (**`48.8×` < UE 5.9**); full update + NEON AE + GPU packet = **`732 ns/frame`**, **`0` heap allocs** |
| **CPU Pre-Baking Eliminates GPU SFUs** | Precomputes 8-tap N-blade polygonal iris weights (`0` GPU trig), `invDepth = fma(revZ, A, B)` (`0` GPU divs), Malus `cos²/sin²` polarizer factors, exposure-fused 3×3 color gel matrix, log2-space H&D constants, and saturation-fused 3×3 film emulsion matrix on CPU! | Single `512 B` (`4`-cache-line) `CameraOpticsUniforms` struct |
| **Single Private Placement `MTLHeap`** | 5 compact sub-resolution textures (`1/4-res RG11B10F` color + `R16F` signed CoC + `RG11B10F` bokeh + Wave-2 aliased `1/8+1/16` `RG11B10F` bokeh mip pyramid / `1/8-res RG11B10F` fused glare) sub-allocated from ONE `MTLHeapTypePlacement` (`0` steady-state leaks) | **`~6.39 MiB` total at 4K (`3840×2160`)** — **`25.0×` less VRAM** than UE 5.9 (`~160 MiB`) |
| **No-Compromise Multi-Wave Metal Compute** | Single `MTLDispatchTypeConcurrent` compute encoder: Wave 1 (`16/16` color + `16/16` `gather()` depth) → Wave 1b (CoC-gated depth-aware `1/8+1/16` bokeh mip pyramid) → Wave 2a (`25-tap` `1+8+16` 8-fold iris Nyquist bokeh) → heap-aliased Wave 2b (`GlareFused`) → Wave 3 (`[[function_constant]]`-specialized 4K composite with full-res small/med bokeh, single L2 quarter-CoC `gather()`, and `2×2` depth-bilateral edge upsampling) | **`0.313 ms`** 4K Full Cinema Stack \| **`0.187 ms`** 4K Lean Gameplay Optics! |

### 1.2 Decision Tree: Choosing `CameraOptics` PSO Specialization & Matte-Box Filter Ordering (`flowchart TD`)

`CameraOpticsPipeline::encodeComposite()` (`OpticalFiltersAndFilm.hpp:1530–1558`) automatically selects one of three Metal `[[function_constant]]`-specialized PSOs every frame with **zero shader recompilation** and **zero dead-branch register pressure**, while `cameraOpticsComposite` applies optical effects in exact physical front-of-lens to emulsion order:

```mermaid
flowchart TD
    Start["Frame Ready: CameraOpticsGpuPacket compiled on CPU\n(activeFlags bitmask + 512 B CameraOpticsUniforms)"] --> CheckExt{"Any Extended Mode Active?\n(Split-Diopter OR IR/UV OR B&W Double-X\nOR EDR > 1.001 OR Display P3\nOR ARRI LogC4 / RED IPP2)"}

    CheckExt -- "YES" --> PsoFull["Select psoCompositeFull_\n(kFcExtendedModes=true, kFcCinemaLayers=true)\n4K Full Cinema + Extended (~0.313 ms)"]
    CheckExt -- "NO" --> CheckCine{"Any Cinema Layer Active?\n(DoF OR Polarizer OR GND OR Color Gel\nOR Diffusion OR Streak/Star OR Halation)"}

    CheckCine -- "YES" --> PsoCine["Select psoCompositeCinema_\n(kFcExtendedModes=false, kFcCinemaLayers=true)\n4K Cinema Optics (~0.26-0.31 ms)"]
    CheckCine -- "NO" --> PsoLean["Select psoCompositeLean_\n(kFcExtendedModes=false, kFcCinemaLayers=false)\n4K Lean Gameplay (Distortion+CA+H&D+Grain+Vig: ~0.187 ms!)"]

    PsoFull --> Order["Canonical Physical Light-Path Evaluation Order inside Wave 3"]
    PsoCine --> Order
    PsoLean --> Order

    Order --> S1["1. Gate Weave + Rolling Shutter Skew + Brown-Conrady Distortion"]
    S1 --> S2["2. Reversed-Z InvDepth + Physical/Split-Diopter CoC"]
    S2 --> S3["3. Adaptive Abbe Lateral CA (>= 0.25 px) + Full-Res Small/Med Bokeh (< 4.25 px) + 1x L2 Quarter-CoC Gather & 2x2 Bilateral Deep Bokeh"]
    S3 --> S4["4. Matte-Box Polarizer (Rayleigh Sky + Brewster Fresnel Glare)"]
    S4 --> S5["5. Graduated Neutral Density (Horizon Roll + Smoothstep Feather)"]
    S5 --> S6["6. Photometric EV100 + Uniform ND + 3x3 Spectral Color Gel (Fused!)"]
    S6 --> S7["7. Infrared 720/850 nm Wood-Effect OR 365 nm UV-Pass"]
    S7 --> S8["8. Single Pre-Combined Fetch: Diffusion + Anamorphic Streak/Star + Red Halation"]
    S8 --> S9["9. Natural cos^4(theta) + 0-acos Cat's-Eye Exit-Pupil Vignette"]
    S9 --> S10["10. Photochemical Film Stock (H&D D-LogE / LogC4 / IPP2) + Emulsion 3x3"]
    S10 --> S11["11. ISO-Scaled Triangular Silver-Halide Dye-Cloud Grain + Optional Display P3"]
```

### 1.3 3-Wave Concurrent 40-Core Metal GPU Graph & Sequence Timeline (`flowchart LR` & `sequenceDiagram`)

```mermaid
flowchart LR
    subgraph In["4K Full-Res Inputs (3840x2160)"]
        HDR["texHdrIn\n(RG11B10F or RGBA16F)"]
        DEP["texDepthIn\n(R32Float Reversed-Z)"]
    end

    subgraph W1["Wave 1 & 1b: 1/4-Res Prefilter + CoC-Gated Bokeh Mip Pyramid (960x540 -> 240x135, 16x8 TG)"]
        PRE["cameraOpticsPrefilter\n4x Bilinear (16/16 HDR) -> RG11B10F\n4x Hardware depth.gather() (16/16 CoC) -> R16F SignedCoC"]
        PYR["Wave 1b: cameraOpticsBuildMipPyramid\nCoC-Gated 4x4 [1,3,3,1]/8 Depth-Aware Mips (1/8 + 1/16)\nAliased at offComb in Private Placement MTLHeap"]
    end

    subgraph W2["Wave 2: Placement-Aliased Bokeh -> Fused Glare/Halation"]
        BOK["Wave 2a: cameraOpticsQuarterBokeh\n(960x540, 16x8 TG)\n25-Tap (1+8+16) Exact 8-Fold Iris Nyquist Mip-Biased Bokeh\n+ nearest CoC + Overlap Occlusion"]
        GLA["Wave 2b: cameraOpticsGlareFused\n(480x270, 16x8 TG, runs after QuarterBokeh barrier)\n9-tap Jimenez Dual-Radius + Anamorphic Streak/Star + Red Halation"]
    end

    subgraph W3["Wave 3: Specialized 4K Composite (3840x2160, 16x8 TG)"]
        CMP["cameraOpticsComposite\n(psoCompositeFull_ / Cinema_ / Lean_)\nFull-Res Small/Med Bokeh (< 4.25 px) + 1x L2 Quarter-CoC Gather\n+ 2x2 Depth-Bilateral Edge Upsample + Post-Distortion Glare/Halation"]
    end

    Out["texDisplayOut\n(3840x2160 RG11B10F / RGBA16F)"]

    HDR --> PRE
    DEP --> PRE
    PRE -->|"Barrier (Textures)\ntexGlareQuarter_ + texQuarterCoc_"| PYR
    HDR --> PYR
    DEP --> PYR
    PYR -->|"Barrier (Textures)\ntexBokehHalfPyramid_"| BOK
    PRE -->|"texGlareQuarter_ + texQuarterCoc_"| BOK
    PRE -->|"texGlareQuarter_"| GLA
    BOK -->|"Heap-Alias Barrier (offComb)"| GLA
    BOK -->|"Barrier (Textures)\ntexQuarterBokeh_"| CMP
    GLA -->|"Barrier (Textures)\ntexGlareCombined_"| CMP
    PRE -->|"texQuarterCoc_ (1x L2 Gather)"| CMP
    HDR --> CMP
    DEP --> CMP
    CMP --> Out
```

```mermaid
sequenceDiagram
    autonumber
    participant CPU as "Host CPU (732 ns, 0 allocs)"
    participant Enc as "MTLComputeCommandEncoder (MTLDispatchTypeConcurrent)"
    participant W1 as "Wave 1: cameraOpticsPrefilter (960x540)"
    participant W2a as "Wave 2a: cameraOpticsQuarterBokeh (960x540)"
    participant W2b as "Wave 2b: cameraOpticsGlareFused (480x270)"
    participant W3 as "Wave 3: cameraOpticsComposite (3840x2160)"

    CPU->>CPU: CameraDirector::update() + NEON AE + buildCameraOpticsGpuPacket() (512 B)
    CPU->>Enc: computeCommandEncoderWithDispatchType:MTLDispatchTypeConcurrent
    alt pkt.needsQuarterPass (DoF OR Diffusion OR Streak OR Halation)
        Enc->>W1: Dispatch 60x68 TGs (16x8) -> 16/16 HDR texGlareQuarter_ & 16/16 gather() texQuarterCoc_
        Enc->>Enc: memoryBarrierWithScope:MTLBarrierScopeTextures
    end
    opt dofActive (kOpticsFlagDof)
        Enc->>W2a: Wave 1b BuildMipPyramid (1/8 + 1/16 @ offComb) -> Barrier -> 25-tap QuarterBokeh
        opt pkt.needsGlarePyramid
            Enc->>Enc: memoryBarrierWithScope:MTLBarrierScopeTextures (reuses offComb slot)
        end
    end
    opt pkt.needsGlarePyramid (Diffusion | StreakStar | Halation)
        Enc->>W2b: Dispatch 30x34 TGs -> writes texGlareCombined_ (RG11B10F @ offComb)
    end
    opt dofActive || pkt.needsGlarePyramid
        Enc->>Enc: memoryBarrierWithScope:MTLBarrierScopeTextures
    end
    Enc->>W3: Dispatch 240x270 TGs (Full/Cinema/Lean PSO) -> writes texDisplayOut
    Enc-->>CPU: endEncoding (Aliased 4K Heap ~6.39 MiB, 25.0x leaner than UE 5.9)
```

### 1.4 Collaborator Metal Binding Hygiene (`Runtime.mm`)

`CameraOpticsPipeline` executes strictly in its own dedicated `MTLComputeCommandEncoder` (`buffer(0..1)`, `texture(0..4)`), so it has **zero binding collision** with `Runtime.mm`'s forward/deferred geometry encoders. When routing `CameraOpticsPipeline` inside the full engine frame graph, respect all collaborator binding reservations:
- **Fragment `buffer(15)`** — Reserved (Sky/Atmosphere uniforms).
- **Fragment `buffer(24)`** — Reserved (District lighting uniforms).
- **Vertex `buffer(17)` and `buffer(18)` (`V17/18`)** — Reserved (Geometry/Skinning vertex buffers).
- **Textures `48–51`** — Reserved (Atmosphere/District slots; safe lighting/camera textures in `Runtime.mm` use `0, 29..36, 39..46`).

---

## 2. `PhysicalLens`: Cinema Sensors, Continuous Zoom, Focus Breathing, Aberrations, FIZ AF & NEON AE

**Source Files:** [PhysicalLens.hpp](../../Camera/PhysicalLens.hpp), [physical_lens_config.json](../../Config/Camera/physical_lens_config.json)

All world-space positions in OrraMetal are **Right-Handed Z-Up in centimetres (`cm`)**; optical focus distances in `PhysicalLensState` and `AutofocusPuller` are expressed in **metres (`m`)** with explicit `cm` conversion inside projection/GPU builders; focal lengths and sensor dimensions are in **millimetres (`mm`)**; pixel pitch is in **micrometres (`µm`)**; depth projection is **Reversed-Z (`near -> 1.0`, `far/+∞ -> 0.0`)**.

### 2.1 All 7 Cinema & Still Sensor Gates (`SensorGate`, `28 bytes`)

`SensorGate::fromFormat(SensorFormatId)` (`PhysicalLens.hpp:118–146`) provides exact physical gate measurements for 6 industry-standard cinema/still formats plus `SensorFormatId::Custom`:

| `SensorFormatId` (JSON Key) | Gate `W × H` (mm) | Diagonal (mm) | 35mm Crop Factor | Pixel Pitch (µm) | Base ISO | DR (Stops) | Readout (ms) | Default Shutter Mode | `standardCocMm()` |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | --- | ---: |
| `MicroFourThirds` (`micro_four_thirds`) | `17.30 × 13.00` | `21.64` | `1.999×` | `3.75` | `400` | `13.5` | `10.5` | `RollingTopToBottom` | `0.0144 mm` |
| `Super35_3Perf` (`super35_3perf`) | `24.89 × 13.86` | `28.49` | `1.519×` | `6.48` | `800` | `15.0` | `6.9` | `RollingTopToBottom` | `0.0190 mm` |
| `FullFrame_36x24` (`full_frame_36x24`) | `36.00 × 24.00` | `43.27` | `1.000×` | `5.95` | `800` | `15.5` | `8.0` | **`Global`** | `0.0288 mm` |
| `VistaVision` (`vista_vision`) | `37.72 × 25.17` | `45.35` | `0.954×` | `5.00` | `800` | `16.0` | `7.5` | `RollingTopToBottom` | `0.0302 mm` |
| `ArriAlexa65` (`arri_alexa_65`) | `54.12 × 25.58` | `59.86` | `0.723×` | `8.25` | `800` | `14.5` | `6.5` | `RollingTopToBottom` | `0.0399 mm` |
| `Imax70mm_15Perf` (`imax_70mm_15perf`) | `70.41 × 52.63` | `87.91` | `0.492×` | `4.50` | `500` | `15.5` | `0.0` | **`Global`** | `0.0586 mm` |
| `Custom` (`custom`) | User (`>= 4×3`) | `hypot(W,H)` | `43.27/D` | User (`>=0.5`) | `800` | `15.5` | User | `Rolling` if `ms > 0` | `max(D/1500, 2p)` |

- **Perceptual Standard CoC (`standardCocMm()`, `L112–116`):** Computes the Zeiss $d / 1500$ bound floored by the sensor's 2-pixel Nyquist sampling limit: $c = \max(\text{diagonalMm}/1500,\; 2 \cdot \text{pixelPitchUm} \times 10^{-3})$.

### 2.2 Continuous `12–600 mm` Zoom (Parfocal vs. Varifocal) & Gaussian Focus Breathing

1. **Gaussian Thin/Thick-Lens Focus Breathing (`effectiveFocalMm`, `PhysicalLens.hpp:231–244`):**
   Real unit-focusing lenses rack the optical group away from the sensor to focus closer, narrowing the field of view ("focus breathing"). Applying the Gaussian thick-lens law $\frac{1}{f} = \frac{1}{s_o} + \frac{1}{s_i}$ with principal plane separation $H$ (`principalPlaneSepMm`):
   $$s_o = \max(1000\,d_{\text{focus,m}} - H,\; 1.02\,f), \qquad s_i = \frac{f\,s_o}{s_o - f}, \qquad f_{\text{eff}} = f + \beta_{\text{breath}}\,(s_i - f)$$
   - `focusBreathingStrength = 0.0`: Zero-breathing telecentric cinema prime (e.g., `MasterPrime35mmT1_3` uses `0.05`).
   - `focusBreathingStrength = 1.0`: Full unit-focus breathing (strictly monotonically increasing $f_{\text{eff}}$ as $d_{\text{focus}} \to f$; verified in `CinemaCameraOpticsTest.mm:292–303`).
   - Negative breathing (`[-0.5, 0.0)`) is supported for internal-focusing modern mirrorless lenses that widen slightly at close focus!

2. **Critically-Damped Motorized Continuous Zoom (`stepZoom`, `L268–289`):**
   Zooms smoothly from `focalLengthMm` toward `targetFocalMm` clamped to `[minFocalMm, maxFocalMm] ⊆ [12, 600] mm` using an analytical critically-damped spring with bandwidth $\omega = \max(\text{zoomOmega}, 0.25)$:
   $$d_{t+\Delta t} = \left(d_t + (v_t + \omega d_t)\Delta t\right)e^{-\omega \Delta t}, \qquad v_{t+\Delta t} = \left(v_t - (v_t + \omega d_t)\omega \Delta t\right)e^{-\omega \Delta t}$$
   - **`ZoomOpticalModel::Parfocal`:** Holds `focusDistanceM` mathematically constant throughout zoom travel (`24 → 70 mm` cinema zooms).
   - **`ZoomOpticalModel::Varifocal`:** Applies realistic back-focal diopter drift proportional to fractional focal change:
     $$D_{\text{next}} = \operatorname{clamp}\!\left(\frac{1}{d_{\text{focus}}} + k_{\text{varifocal}} \cdot \frac{\Delta f}{f_{\text{prev}}},\; 10^{-4},\; 10.0\right), \qquad d_{\text{next}} = \frac{1}{D_{\text{next}}}$$

### 2.3 Anamorphic Squeeze, Close-Focus Mumps & Reversed-Z Finite/Infinite Projections

- **Front-Anamorphic Squeeze & Close-Focus Mumps (`effectiveAnamorphicSqueeze`, `L294–303`):**
  Classic front-cylinder anamorphics (e.g., Panavision C-Series / Hawk V-Lite) lose horizontal squeeze factor at close focus ("anamorphic mumps"):
  $$m = \frac{f}{\max(1000\,d_{\text{focus}} - f,\; 0.5\,f)}, \qquad S_{\text{eff}} = 1 + \frac{S - 1}{1 + k_{\text{mumps}} \cdot m}$$
  This drives BOTH the horizontal field of view (`effectiveSensorWidthMm() = sensor.widthMm * S_eff`) AND the elliptical vertical bokeh elongation (`bokehAspectRatio() = S_eff`, squeezing horizontal bokeh disk offsets by `1 / S_eff` in `cameraOpticsQuarterBokeh:249`!).
- **Exact Reversed-Z Projections (`L334–358`, Near $\to 1.0$, Far/$+\infty \to 0.0$):**
  With horizontal focal scale $s_x = \frac{2\,f_{\text{eff}}}{W_{\text{sensor,eff}}}$, aspect $A$, optional NDC lens shift $(L_x, L_y)$ (for TAA jitter, architectural tilt-shift, or mechanical gate weave):
  $$\mathbf{P}_{\text{finite}} = \begin{pmatrix} s_x & 0 & L_x & 0 \\ 0 & s_x A & L_y & 0 \\ 0 & 0 & q & -F\,q \\ 0 & 0 & 1 & 0 \end{pmatrix}\quad \left(q = \frac{-N}{F - N}\right), \qquad \mathbf{P}_{\infty} = \begin{pmatrix} s_x & 0 & L_x & 0 \\ 0 & s_x A & L_y & 0 \\ 0 & 0 & 0 & N \\ 0 & 0 & 1 & 0 \end{pmatrix}$$
  (Stored column-major in `simd_float4x4`; camera local basis is $+X$ right, $+Y$ up, $+Z$ forward matching `GpuVisibility.hpp`.)

### 2.4 Brown-Conrady Distortion, Abbe-Number Dispersion & Physical Vignetting

1. **Brown-Conrady Radial + Tangential Distortion (`distortNormalized` / `undistortNormalized`, `L446–468`):**
   For aspect-corrected centered coordinates $\mathbf{p} = (x, y)$, $r^2 = x^2 + y^2$:
   $$x_d = x\,(1 + k_1 r^2 + k_2 r^4 + k_3 r^6) + 2 p_1 x y + p_2(r^2 + 2x^2)$$
   $$y_d = y\,(1 + k_1 r^2 + k_2 r^4 + k_3 r^6) + p_1(r^2 + 2y^2) + 2 p_2 x y$$
   `undistortNormalized(distorted, iters=6)` performs damped fixed-point inversion (`p += (distorted - est) * 0.85`, early exit `< 1e-12`), achieving `< 1e-5` round-trip error in 12 iterations.
2. **Abbe-Number ($V_d$) Chromatic Dispersion (`L471–483`):**
   Using real glass Abbe numbers (BK7 crown `64.17`, F2 flint `36.4`, $\text{CaF}_2$ apochromat `92–95`):
   - **Lateral CA Radial UV Scales (R 656.3 nm / G 587.6 nm / B 486.1 nm):**
     $$(s_R, s_G, s_B) = \left(1 + 0.45\,\frac{k_{\text{lat}}}{V_d},\; 1.0,\; 1 - 0.55\,\frac{k_{\text{lat}}}{V_d}\right)$$
   - **Longitudinal CA Axial Focus Shifts (mm, CPU helper):**
     $$(\Delta f_R, \Delta f_G, \Delta f_B) = \left(+0.45,\; 0,\; -0.55\right) \cdot k_{\text{long}}\,\frac{f_{\text{eff}}}{V_d}$$
3. **Physical $\cos^4\theta$ Natural Vignetting + Overlapping-Circle Cat's-Eye (`L486–514`):**
   - **Natural Illumination Falloff:** For normalized sensor radius $r_{\text{norm}} \in [0, 1]$, $r_{\text{mm}} = r_{\text{norm}} \cdot \frac{D}{2}$, $\cos\theta = f_{\text{eff}} / \sqrt{f_{\text{eff}}^2 + r_{\text{mm}}^2}$, giving $V_{\text{nat}} = \operatorname{clamp}(1 - k_{\text{nat}}(1 - \cos^4\theta), 0, 1)$.
   - **Mechanical Cat's-Eye Exit-Pupil Occlusion:** Two circular barrel apertures separated by $s = \operatorname{clamp}(r_{\text{norm}} \cdot (\text{exitPupilOffsetMm}/30) \cdot (2/N) \cdot k_{\text{mech}}, 0, 1.98)$ have exact normalized intersection area ($h = s/2$):
     $$V_{\text{cat}} = \frac{2}{\pi}\left(\arccos(h) - h\sqrt{1 - h^2}\right)$$
     Crucially, because $s \propto 2/N$, **stopping down the lens from `f/1.4` to `f/8` automatically reduces cat's-eye mechanical vignetting** — verified in `CinemaCameraOpticsTest.mm:326–333`! (On GPU, `CameraOptics.metal:529` replaces `acos` with a 0-SFU rational polynomial accurate to `< 0.002`!)

### 2.5 T-Stop vs. f-Stop, Physical CoC, Hyperfocal Distance & Fraunhofer Diffraction

- **T-Stop vs. f-Stop (`L363–375`):**
  $$T = \frac{N}{\sqrt{\tau}}, \qquad N = T\sqrt{\tau}$$
  Geometric f-number $N$ (`apertureFStop`) governs entrance pupil diameter ($f_{\text{eff}}/N$), CoC size, hyperfocal distance, and cat's-eye vignetting; photometric **T-stop** $T$ (`tStop()`) accounts for internal glass reflection/absorption (`opticalTransmission` $\tau \in [0.25, 1.0]$; prime `0.92–0.96`, 18-element zoom `0.82–0.88`) and governs **exact EV100 exposure**!
- **Signed Circle-of-Confusion & Depth-of-Field Limits (`L378–423`):**
  $$\operatorname{CoC}_{\text{mm}}(z) = \frac{f_{\text{eff}}}{N} \cdot \frac{f_{\text{eff}}}{s_o - f_{\text{eff}}} \cdot \frac{z - s_o}{z} \qquad (<0\text{ foreground},\; 0\text{ focal plane},\; >0\text{ background})$$
  $$H = \frac{f_{\text{eff}}^2}{N\,c} + f_{\text{eff}}, \qquad D_{\text{near}} = \frac{H\,s_o}{H + (s_o - f_{\text{eff}})}, \qquad D_{\text{far}} = \begin{cases} +\infty & s_o \ge H \\ \frac{H\,s_o}{H - (s_o - f_{\text{eff}})} & s_o < H \end{cases}$$
- **Fraunhofer Polygonal Iris Diffraction (`diffractionPsf`, `L426–441`):**
  Airy disk first-zero radius at Fraunhofer $d$-line ($\lambda = 0.55\text{ µm}$): $r_{\text{Airy}} = 1.22\,\lambda\,N\text{ µm}$.
  Aperture diffraction starburst spike parity follows exact Fourier optics: **even $B$-blade iris $\implies B$ spikes; odd $B$-blade iris $\implies 2B$ spikes** (e.g., 7-blade iris produces 14 spikes, 8-blade produces 8 spikes — verified in `CinemaCameraOpticsTest.mm:352–357`), with intensity modulated by blade straightness `(1 - irisBladeCurvature)` and stop-down factor `(N - 2) / 14`.

### 2.6 Global vs. Rolling Shutter & Exact ISO 2720 EV100 Photometry

- **Rotary Mechanical Shutter (`L519–526`):** $t_{\text{shutter}} = \frac{\theta_{\text{shutter}}}{360^\circ \cdot \text{FPS}}$ (`180° @ 24 fps = 1/48 s`; `180° @ 60 fps = 1/120 s`).
- **Rolling-Shutter Top-to-Bottom Skew (`rollingShutterSkewUv`, `L529–541`):**
  When `sensor.shutterMode == ShutterReadoutMode::RollingTopToBottom` and `readoutTimeMs > 0`, camera angular velocity $\boldsymbol{\omega}_{\text{cam}}$ induces scanline UV shear:
  $$\Delta u = \operatorname{clamp}\!\left(\frac{\omega_y \cdot t_{\text{readout}}}{\operatorname{HFoV}},\; -0.25,\; +0.25\right), \qquad \Delta v = \operatorname{clamp}\!\left(\frac{\omega_x \cdot t_{\text{readout}}}{\operatorname{VFoV}},\; -0.25,\; +0.25\right)$$
  Global shutter returns `(0, 0)` identically.
- **Exact ISO 2720 EV100 Photometry (`computeEv100` / `linearExposureMultiplier`, `L543–562`):**
  $$\operatorname{EV}_{100} = \log_2\!\left(\frac{T^2}{t_{\text{shutter}}}\right) - \log_2\!\left(\frac{\text{ISO}}{100}\right) + \frac{\operatorname{OD}_{\text{ND}}}{0.3} - \text{bias}_{\text{EV}}, \qquad G_{\text{lin}} = \frac{1}{1.2 \cdot 2^{\operatorname{EV}_{100}}}$$
  Every photographic law holds to machine precision (`CinemaCameraOpticsTest.mm:400–444`):
  - Doubling ISO (`100 -> 200`) $\implies \Delta\text{EV}_{100} = -1.000$ ($G_{\text{lin}} \times 2.000$).
  - Opening 1 T-stop (`T4.0 -> T2.828`) $\implies \Delta\text{EV}_{100} = -1.000$ ($G_{\text{lin}} \times 2.000$).
  - Inserting cinema **ND 0.3** (`0.3 / 0.3 = 1 stop`) $\implies \Delta\text{EV}_{100} = +1.000$ ($G_{\text{lin}} \times 0.500$).
  - Halving shutter angle (`180° -> 90°`) $\implies \Delta\text{EV}_{100} = +1.000$ ($G_{\text{lin}} \times 0.500$).

### 2.7 Diopter-Space Motorized `AutofocusPuller` (`60 bytes`, `stateDiagram-v2`)

Operating in **diopter space ($D = 1 / d_{\text{focus,m}}$)** rather than metres ensures uniform optical blur velocity across near-macro (`0.25 m`) and far-landscape (`50 m`) pulls — matching real Preston/ARRI cforce FIZ lens motors!

```mermaid
stateDiagram-v2
    [*] --> Manual : "Default init (locked = 1)"

    Manual --> Manual : "step(dt): currentDiopter = clamp(targetDiopter), vel = 0"
    Manual --> RackFocus : "beginRackFocus(fromM, toM, durationSec)"
    Manual --> PhaseDetectAF : "setTargetDistanceM(distM, ContinuousPhaseDetectAF)"
    Manual --> ContrastDetectAF : "setTargetDistanceM(distM, ContrastDetectAF)"

    state RackFocus {
        [*] --> Racking : "locked = 0, rackElapsed = 0"
        Racking --> Racking : "u = elapsed/dur, C2 quintic 6u^5-15u^4+10u^3 in diopter space"
        Racking --> RackLocked : "u >= 1.0 - 1e-6 -> locked = 1"
    }

    state PhaseDetectAF {
        [*] --> ServoTracking : "locked = 0 (deltaTarget > 5e-3 D)"
        ServoTracking --> ServoTracking : "2 or 4 substeps: torque-limited 2nd-order servo (maxAccel=36 D/s^2, maxSpeed=4.5 D/s)"
        ServoTracking --> PdLocked : "|err| < 2e-3 D AND |vel| < 5e-3 D/s -> locked = 1"
        PdLocked --> ServoTracking : "Target moves > 5e-3 D (eye-AF / lock-on follow)"
    }

    state ContrastDetectAF {
        [*] --> Hunting : "locked = 0, contrastHuntPhase = 0"
        Hunting --> Hunting : "desired = target + amp * exp(-6t) * sin(24t) + torque-limited servo"
        Hunting --> CdLocked : "|err| < 2e-3 D AND |vel| < 5e-3 D/s AND phase > 0.25s -> locked = 1"
        CdLocked --> Hunting : "Target moves > 5e-3 D"
    }

    RackFocus --> Manual : "snapToDistanceM(distM)"
    PhaseDetectAF --> RackFocus : "beginRackFocus(...)"
    ContrastDetectAF --> PhaseDetectAF : "setTargetDistanceM(..., ContinuousPhaseDetectAF)"
```

### 2.8 ARM64 NEON-Accelerated `AutoExposureMeter` (`48 bytes`, `stateDiagram-v2`)

`AutoExposureMeter::measureGridLuminance()` (`PhysicalLens.hpp:1050–1152`) processes a 2D downsampled linear-luminance grid (e.g., `64×36 = 2,304` tiles) with **zero heap allocations** and **4-wide ARM64 NEON vectorization (`float32x4_t`)** using rational radial weights $w(r^2) = \frac{1}{1 + k\,r^2}$ (`k = 1.8` for `CenterWeighted`, `k = 0.45` for `MatrixEvaluative`, zero `exp()` calls!), plus a 64-bin stack histogram spanning $\log_2 L \in [-10, +16]$ for `HistogramTrimmed` (`lowPercentile=0.10`, `highPercentile=0.95` trims bright sun/sky outliers!).

```mermaid
stateDiagram-v2
    [*] --> Uninitialized : "initialized = 0, adaptedEv100 = 8.0"

    Uninitialized --> Adapted : "First step(luma, dt) OR dt <= 0 -> snap adaptedEv100 = targetEv100, initialized = 1"
    Uninitialized --> ManualHold : "mode == ExposureMeterMode::Manual"

    state Adapted {
        [*] --> EvaluateTarget : "targetEv100 = clamp(log2(L_avg * 8 * 0.18/key) - compEv, minEv, maxEv)"
        EvaluateTarget --> DarkToBright : "targetEv100 > adaptedEv100 (entering sunlight)"
        EvaluateTarget --> BrightToDark : "targetEv100 <= adaptedEv100 (entering shadow)"
        DarkToBright --> UpdateEv : "speed = adaptSpeedDarkToBright (3.5/s — fast pupil constriction)"
        BrightToDark --> UpdateEv : "speed = adaptSpeedBrightToDark (1.6/s — slower dark adaptation)"
        UpdateEv --> EvaluateTarget : "alpha = 1 - exp(-speed * dt); adapted += (target - adapted) * alpha"
    }

    Adapted --> ManualHold : "Switch to ExposureMeterMode::Manual (holds adaptedEv100)"
    ManualHold --> Adapted : "Switch to Spot / CenterWeighted / MatrixEvaluative / HistogramTrimmed"
```

### 2.9 All 6 Iconic Cinema Lens Presets (`LensPresetId`) & Optical Blending

| `LensPresetId` | Sensor Gate | Focal Range (mm) | T-Stop / $\tau$ | Iris (Blades / Curv) | Anamorphic / Mumps | Distortion `k1, k2` | Abbe $V_d$ / Lat CA | Vignette (`cos4 / cat`) | Breathing |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | ---: |
| `Anamorphic40mmT2` | `Super35_3Perf` | `40` prime | `T2.0` / `0.88` | `7` / `0.15` (14 spikes) | **`2.0×`** / `0.18` | `-0.055, +0.012` | `48.0` / `0.45` | `0.75 / 0.55` (`24mm`) | `0.85` |
| `CookeS4_50mmT2` | `FullFrame_36x24` | `50` prime | `T2.0` / `0.93` | `8` / `0.45` (8 spikes) | `1.0×` / `0.0` | `-0.012, 0.0` | `64.17` / `0.20` | `0.55 / 0.25` | `0.20` |
| `MasterPrime35mmT1_3` | `FullFrame_36x24` | `35` prime | **`T1.3`** / `0.96` | `9` / `0.65` (18 spikes) | `1.0×` / `0.0` | `-0.004, 0.0` | **`92.0`** (APO) / `0.06` | `0.45 / 0.15` | **`0.05`** |
| `ParfocalZoom24_70T2_8` | `FullFrame_36x24` | `24–70` Parfocal | `T2.8` / `0.85` | `9` / `0.40` | `1.0×` / `0.0` | `-0.025, 0.0` | `60.0` / `0.25` | `0.65 / 0.25` | `0.55` |
| `Telephoto70_200T2_8` | `FullFrame_36x24` | `70–200` (`135` def) | `T2.8` / `0.84` | `11` / `0.55` | `1.0×` / `0.0` | **`+0.018`** (pincushion) | `78.0` / `0.15` | `0.40 / 0.30` | `0.40` |
| `UltraWide16mmT2_8` | `FullFrame_36x24` | `16` prime | `T2.8` / `0.90` | `9` / `0.35` | `1.0×` / `0.0` | **`-0.095, +0.022`** (barrel) | `55.0` / `0.40` | **`0.90`** / `0.25` | `0.35` |

- **Physically Uniform Lens Blending (`blendPhysicalLens`, `PhysicalLens.hpp:686–745`):** Never naively lerps focal length, focus distance, f-stop, or ISO! Instead it blends:
  - **Focal length** in **`log2` space** (perceptually constant zoom speed),
  - **Focus distance** in **diopter (`1/z`) space** (optically constant blur pull velocity),
  - **Aperture f-stop & ISO** in **`log2` stop space** (perceptually constant exposure rate).

### 2.10 Complete Configuration Reference (`Engine/Config/Camera/physical_lens_config.json`)

| Section & JSON Key | C++ Field (`PhysicalLensConfig`) | JSON Default | C++ Default | Valid Range |
| --- | --- | ---: | ---: | --- |
| `sensor.format` | `defaultLens.sensor.formatId` | `"full_frame_36x24"` | `FullFrame_36x24` | 7 format strings |
| `sensor.width_mm` / `height_mm` | `.widthMm` / `.heightMm` | `36.0` / `24.0` | `36.0` / `24.0` | `[4, 100]` / `[3, 80]` |
| `sensor.pixel_pitch_um` / `base_iso` | `.pixelPitchUm` / `.baseIso` | `5.95` / `800.0` | `5.95` / `800.0` | `[0.5, 30]` / `[25, 102400]` |
| `sensor.dynamic_range_stops` / `readout_time_ms` | `.dynamicRangeStops` / `.readoutTimeMs` | `15.5` / `8.0` | `15.5` / `8.0` | `[6, 24]` / `[0, 50]` |
| `sensor.shutter_readout_mode` | `.shutterMode` | `"global"` | `Global` | `"global"` or `"rolling"` |
| `optics.focal_length_mm` / `min` / `max` | `.focalLengthMm` / `min` / `max` | `35.0` / `12.0` / `600.0` | `35.0` / `12.0` / `600.0` | `[12, 600]` |
| `optics.zoom_omega` / `zoom_model` | `.zoomOmega` / `.zoomModel` | `10.0` / `"parfocal"` | `10.0` / `Parfocal` | `[0.5, 100]` / `"parfocal"\|"varifocal"` |
| `optics.focus_distance_m` / `focus_breathing_strength` | `.focusDistanceM` / `.focusBreathingStrength` | `3.5` / `0.65` | `3.5` / `0.65` | `[0.1, 10000]` / `[-0.5, 1.5]` |
| `optics.principal_plane_sep_mm` / `varifocal_shift_coeff` | `.principalPlaneSepMm` / `.varifocalShiftCoeff` | `0.0` / `0.08` | `0.0` / `0.08` | `[-50, 100]` / `[-1, 1]` |
| `optics.near_plane_cm` / `far_plane_cm` / `use_infinite_far_plane` | `.nearPlaneCm` / `.farPlaneCm` / `.useInfiniteFarPlane` | `2.0` / `100000.0` / `false` | `2.0` / `100000.0` / `0` | `[0.1, 1000]` / `[100, 1e7]` / `bool` |
| `optics.aperture_fstop` / `optical_transmission` | `.apertureFStop` / `.opticalTransmission` | `2.0` / `0.92` | `2.0` / `0.92` | `[0.7, 64]` / `[0.25, 1.0]` |
| `optics.iris_blade_count` / `curvature` / `rotation_rad` | `.irisBladeCount` / `Curvature` / `RotationRad` | `9` / `0.25` / `0.0` | `9` / `0.25` / `0.0` | `[0, 15]` / `[0, 1]` / `[-\pi, \pi]` |
| `optics.anamorphic_squeeze` / `anamorphic_mumps` | `.anamorphicSqueeze` / `.anamorphicMumps` | `1.0` / `0.0` | `1.0` / `0.0` | `[1.0, 3.0]` / `[0.0, 1.0]` |
| `optics.distortion_k1`..`k3` / `p1`..`p2` | `.distortionK1`..`P2` | `0.0` | `0.0` | `[-1, 1]` / `[-0.5, 0.5]` |
| `optics.abbe_number_vd` / `lateral_ca` / `longitudinal_ca` | `.abbeNumberVd` / `lateralCa` / `longitudinalCa` | `64.17` / `0.25` / `0.15` | `64.17` / `0.25` / `0.15` | `[15, 120]` / `[0, 4]` / `[0, 4]` |
| `optics.natural_vignette` / `mechanical_vignette` / `exit_pupil_offset_mm` | `.naturalVignette` / `mechanical` / `exitPupilOffsetMm` | `0.65` / `0.25` / `18.0` | `0.65` / `0.25` / `18.0` | `[0, 1.5]` / `[0, 1.5]` / `[0, 100]` |
| `optics.shutter_angle_deg` / `frame_rate_fps` / `iso` / `exposure_bias_ev` | `.shutterAngleDeg` / `.frameRateFps` / `.iso` / `.exposureBiasEv` | `180.0` / **`60.0`** / `800.0` / `0.0` | `180.0` / **`24.0`** / `800.0` / `0.0` | `[11.25, 360]` / `[1, 480]` / `[25, 409600]` / `[-10, 10]` |
| `autofocus.*` (`max_speed`, `max_accel`, `omega`, `damping`, `min/max_focus_m`, `contrast_hunt_amp`) | `defaultAutofocus.*` | `4.5`, `36.0`, `14.0`, `1.0`, `0.25`, `1000.0`, `0.015` | Identical | `[0.1,30]`, `[0.5,200]`, `[0.5,100]`, `[0.35,2]`, `[0.05,10]`, `[10,1e5]`, `[0,0.25]` |
| `auto_exposure.*` (`min/max_ev100`, `adapt_b2d/d2b`, `key`, `comp`, `low/high_pct`, `spot_r`) | `defaultExposureMeter.*` | `-4.0`, `18.0`, `1.6`, `3.5`, `0.18`, `0.0`, `0.10`, `0.95`, `0.12` | Identical | `[-16,20]`, `[-12,24]`, `[0.05,30]`, `[0.01,2]`, `[-10,10]`, `[0,0.95]`, `[0.05,1]`, `[0.01,0.9]` |

---

## 3. `OpticalFiltersAndFilm`: 264 B Zero-Alloc Matte-Box Stack & 9 Photochemical Film Stocks

**Source Files:** [OpticalFiltersAndFilm.hpp](../../Camera/OpticalFiltersAndFilm.hpp), [optical_filters_and_film_config.json](../../Config/Camera/optical_filters_and_film_config.json)

### 3.1 `264-Byte` Zero-Allocation Matte-Box Stack (`OpticalFilterStack`)

Real cinema matte boxes hold up to 3–4 physical glass trays plus screw-in diopters/ND wheels. `OpticalFilterStack` (`static_assert(sizeof == 264u)`) stores up to **`kMaxOpticalFilters = 8`** inline `32-byte` `OpticalFilterSlot` records (`8 × 32 B = 256 B`, plus `count`, padding, and `masterBlendWeight` = `8 B`) with **zero heap allocation**.

`blendOpticalFilterStacks(a, b, t)` (`L353–427`) smoothly interpolates two arbitrarily different matte-box setups during camera layer transitions:
- Matching `FilterKind` slots interpolate all seven floats `p0..p6` linearly.
- Filters present only in `A` smoothly attenuate (`p1` efficiency for `Polarizer`, `p0` power/density/strength for all others) by `(1 - t)` and drop below `1e-3`.
- Filters present only in `B` smoothly fade in by `t`.

### 3.2 Complete Reference of All 8 Matte-Box Filter Kinds

| `FilterKind` | Factory Method (`OpticalFilterSlot::*`) | Packed Slot Parameters (`p0..p6`) | Physical Law / Model |
| --- | --- | --- | --- |
| **`NeutralDensity` (1)** | `makeNeutralDensity(opticalDensity)` | `p0 = OD [0..3.0]` | Multiple ND trays stack physically by summing optical density (`OD = 0.3` = exact `1.000` stop; `OD 3.0` = `10` stops!). |
| **`GraduatedND` (2)** | `makeGraduatedNd(od, horizonElev, rollRad, feather)` | `p0=OD`, `p1=elev [-1,1]`, `p2=roll`, `p3=feather [0.01,1]` | Smoothstep horizon mask rotated by `rollRad` attenuating upper sky by $2^{-\text{stops}\cdot m}$. |
| **`Polarizer` (3)** | `makePolarizer(rotRad, eff, skyStr, glareStr, ior)` | `p0=rot`, `p1=eff`, `p2=skyStr`, `p3=glareStr`, `p4=IOR` | Malus's law ($\cos^2\theta$/$\sin^2\theta$), exact Fresnel DoLP $(R_s - R_p)/(R_s + R_p) \equiv 1$ at Brewster's angle $\arctan(n)$, and Rayleigh sky DoLP $\sin^2\gamma/(1+\cos^2\gamma)$. |
| **`DiffusionGlass` (4)** | `makeDiffusion(preset, strengthScale)` | `p0=str`, `p1=thresh`, `p2=shadowLift`, `p3=radiusScale` | **6 Presets:** `BlackProMist_1_8` (`0.14 / 0.85 / 0.0 / 0.60`), `1_4` (`0.28 / 0.75 / 0.0 / 0.80`), `1_2` (`0.48 / 0.65 / 0.0 / 1.00`), `1` (`0.72 / 0.55 / 0.02 / 1.25`), `Glimmerglass` (`0.36 / 0.60 / 0.25 / 0.90`), `HollywoodBlackmagic` (`0.42 / 0.70 / 0.08 / 1.10`). Notice BPM preserves rich blacks (`shadowLift = 0`) while Glimmerglass lifts shadows! |
| **`ColorConversionGel` (5)** | `makeColorGel(preset, str, ccMG, filterLoss)` / `makeCustomColorGel(rgb, str)` | `p0=str`, `p1=ccMG [-1,1]`, `p2..p4=RGB`, `flags=loss` | **6 Presets** compiled into a 3×3 CIE/Rec.709 spectral matrix **fused with EV100 exposure on CPU**: `Wratten85B` (`+131` mired warm amber, `0.67` stop), `Wratten80A` (`-131` mired cool blue, `2.0` stops), `Wratten81EF` (`+52` mired skin gold, `0.67` stop), `FluorescentFL_D` (`546 nm` green notch, `1.0` stop), `CC_MagentaGreen`, `CustomTint`. |
| **`InfraredUvPass` (6)** | `makeInfraredUv(preset, mix, woodGain, skyDark, shift)` | `p0=mix`, `p1=wood [0,4]`, `p2=skyDark [0,1.5]`, `p3=shift` | **3 Presets:** `IR_720nm_Wood` (chlorophyll brightens foliage dramatically, Rayleigh blue sky turns pitch black, false-color tint), `IR_850nm_Mono` (pure B&W near-infrared), `UV_Pass_365nm` (violet/UV-weighted response). |
| **`StreakStarburst` (7)** | `makeStreakOrStarburst(preset, intensity, angle, len)` | `p0=int`, `p1=angle`, `p2=len [0.5,12]`, `p3..5=RGB`, `p6=pts` | **6 Presets:** `AnamorphicBlue` `(0.32,0.68,1.0)`, `AnamorphicAmber` `(1.0,0.62,0.22)`, `AnamorphicNeutral` `(1.0,0.98,0.95)`, `Starburst4Pt`, `Starburst6Pt`, `Starburst8Pt`. |
| **`SplitDiopter` (8)** | `makeSplitDiopter(diopter, pos, angle, soft, side)` | `p0=D [0.25,6]`, `p1=pos`, `p2=angle`, `p3=soft`, `p4=side`, `p5=2.5px` | Exact dual-focus lens physics: $\frac{1}{s_{\text{near}}} = \frac{1}{s_{\text{far}}} + D$! Keeps both close foreground (`0.45 m`) and far background (`5.0 m`) simultaneously tack-sharp across a rotatable soft optical seam (`p5 = 2.5 px` seam blur boost). |

### 3.3 All 9 Photochemical Film Stocks & Digital Cinema Sensors (`FilmStockId`)

Every stock in `filmStockProfile()` (`OpticalFiltersAndFilm.hpp:570–722`) encodes measured photochemical/sensor characteristics verified strictly monotonic across linear exposure `[0 .. 1000]` with zero NaNs (`CinemaCameraOpticsTest.mm:507–531`):

| `FilmStockId` (JSON Key) | Transfer Mode | $\gamma_{\text{RGB}}$ | $D_{\min}$ / $D_{\max}$ | `midLogE` | Toe / Shoulder | Print Contr. / Sat | Default Halation (`str / thresh / RGB`) | Default Grain (`amp / scale`) | Native ISO |
| --- | --- | --- | --- | ---: | --- | --- | --- | --- | ---: |
| **`KodakVision3_500T`** (`kodak_vision3_500t`) | `HD` | `0.68, 0.70, 0.73` | `0.006` / `1.03,1.01,0.99` | `-0.40` | `0.70 / 0.95` | `1.14` / `1.06` | **`0.28`** / `1.10` / `(1.0, 0.08, 0.008)` | `0.036` / `1.75 px` | `500` |
| **`KodakVision3_250D`** (`kodak_vision3_250d`) | `HD` | `0.72, 0.73, 0.74` | `0.004` / `1.01,1.01,1.00` | `-0.32` | `0.62 / 0.90` | `1.10` / `1.03` | `0.16` / `1.30` / `(1.0, 0.10, 0.010)` | `0.022` / `1.35 px` | `250` |
| **`KodakDoubleX_5222`** (`kodak_double_x_5222`) | `HD` (**Mono**) | `0.82` (uniform) | `0.003` / `1.02` | `-0.38` | `0.55 / 0.80` | `1.24` / `0.00` | `0.10` / `1.25` / `(0.85, 0.85, 0.85)` | **`0.042`** / `1.85 px` | `250` |
| **`FujiEterna_500T`** (`fuji_eterna_500t`) | `HD` | `0.64, 0.66, 0.67` | `0.012` / `0.99,1.01,1.01` | `-0.42` | **`0.88 / 1.15`** | `1.02` / `0.94` | `0.18` / `1.20` / `(1.0, 0.11, 0.012)` | `0.028` / `1.55 px` | `500` |
| **`Kodachrome_64`** (`kodachrome_64`) | `HD` | `0.90, 0.88, 0.86` | `0.001` / `1.04,1.01,0.98` | `-0.28` | `0.40 / 0.70` | **`1.28`** / `1.18` | `0.06` / `1.60` / `(1.0, 0.25, 0.04)` | `0.014` / `1.05 px` | `64` |
| **`Technicolor_3Strip`** (`technicolor_3strip`) | `HD` | `0.86, 0.82, 0.84` | `0.004` / `1.05,1.00,1.02` | `-0.30` | `0.50 / 0.78` | `1.22` / **`1.24`** | `0.12` / `1.35` / `(1.0, 0.35, 0.08)` | `0.024` / `1.30 px` | `100` |
| **`ArriLogC4`** (`arri_logc4`) | `ArriLogC4` | LogC4 official | — | — | Smooth S-roll | `1.00` / `1.00` | `0.00` | `0.008` / `1.00 px` | `800` |
| **`RedIPP2`** (`red_ipp2`) | `RedIPP2` | $v^c / (v^c + 0.55)$ | — | — | Smooth IPP2 | `1.12` / `1.04` | `0.00` | `0.010` / `1.00 px` | `800` |
| **`NeutralLinear`** (`neutral_linear`) | `Linear` | `1:1` | — | — | None | `1.00` / `1.00` | `0.00` | `0.000` / `1.00 px` | `800` |

### 3.4 Sensitometric Math, Red-Base Halation, Silver-Halide Grain & Gate Weave

1. **Exact Hurter–Driffield (`D-LogE`) Photochemical Curve (`evaluateFilmStockCpu` & `evalHurterDriffieldH`):**
   With $\log_{10} E = \log_2(\max(E, 10^{-6})) \cdot \log_{10} 2$ and $\Delta = \log_{10} E - \text{midLogE}_{\text{shifted}}$:
   $$m(\Delta) = \begin{cases} \frac{1}{1 + 0.35\,S_{\text{shoulder}}\,\Delta} & \Delta \ge 0 \\ \frac{1}{1 + 0.35\,S_{\text{toe}}\,(-\Delta)} & \Delta < 0 \end{cases}, \qquad D(E) = D_{\min} + (D_{\max} - D_{\min})\,\sigma\!\left(\ln 10 \cdot \gamma\,C_{\text{print}}\,m(\Delta)\,\Delta\right)$$
   - **CPU Log2 Algebraic Identity (`OpticalFiltersAndFilm.hpp:1158–1160`):** Because $\ln(10)\cdot\log_{10}(E) \equiv \ln(2)\cdot\log_2(E)$ and $e^{-x} \equiv 2^{-x/\ln 2}$, pre-baking `midLog2E = midLogE / log10(2)` and `slopeLog2 = slope * 0.35 * log10(2)` lets `CameraOptics.metal:98–106` evaluate the **exact same curve** natively in FP16 `log2`/`exp2` with zero base-conversion multiplies!
   - **Panchromatic Monochrome (`KodakDoubleX_5222`):** Projects linear RGB via silver-halide panchromatic weights `(0.26, 0.56, 0.18)` BEFORE H&D tone mapping so green foliage renders brighter than red/blue and output is guaranteed `R == G == B` to `1e-6`!
   - **Apple XDR EDR Headroom (`edrHeadroom > 1.001`):** Smoothly extends specular luminance above `1.0` by $1 + (H - 1)\frac{\max(L_{\text{in}} - 1, 0)}{\max(L_{\text{in}} - 1, 0) + H}$ and clamps to `[0, headroom]`.
2. **Multi-Layer Emulsion Halation (`CameraOptics.metal:342–347`):** Simulates intense specular light passing through the blue/green/red layers, bouncing off the film base back into the **red-sensitive bottom emulsion layer** (`Vision3 500T halationRgb = (1.00, 0.08, 0.008)`), using a dual-radius tight (`45%`) + wide (`55%`) scatter kernel in Wave 2b.
3. **ISO-Responsive Triangular Silver-Halide Dye-Cloud Grain (`L1146–1150`, `.metal:574–587`):**
   Amplitude scales physically with $\sqrt{\text{ISO} / \text{nativeISO}}$ (clamped `[0.35, 3.5]`) and peaks in midtones via the parabolic density envelope $4\,L\,(1 - L) + 0.08$ (silencing grain in pure black and clipped highlights!). A single `pcg3dHalf` hash per quantized dye-cloud cell produces zero-tiling triangular-PDF luminance grain `(rnd.x + rnd.y) - 1.0` plus subtle 3-layer color dye-cloud chroma variation (`0.22×`, disabled for B&W Double-X!).
4. **Mechanical Film-Gate Weave (`computeGateWeaveUv`, `L777–794`):** Low-pass filtered two-tap deterministic hash (`0.65 * h(2f+11) + 0.35 * h(2f+9)`) introducing `<= 0.45 px` horizontal and `<= 0.35 px` vertical registration shimmer at `strength = 1.0`.

### 3.5 Configuration Reference (`Engine/Config/Camera/optical_filters_and_film_config.json`)

| Section & JSON Key | C++ Field (`OpticalFiltersAndFilmConfig`) | Default | Valid Range |
| --- | --- | ---: | --- |
| `film_stock.default_stock` | `defaultFilm.stockId` | `"kodak_vision3_500t"` | 9 stock strings |
| `film_stock.blend_weight` | `defaultFilm.blendWeight` | `1.0` | `[0.0, 1.0]` |
| `film_stock.enable_halation` / `halation_strength` / `halation_threshold` | `enableHalation` / `Strength` / `Threshold` | `true` / `1.0` / `1.15` | `bool` / `[0, 4]` / `[0.1, 32]` |
| `film_stock.enable_grain` / `grain_strength` / `grain_scale` | `enableGrain` / `Strength` / `Scale` | `true` / `1.0` / `1.0` | `bool` / `[0, 4]` / `[0.5, 4]` |
| `film_stock.gate_weave_strength` | `defaultFilm.gateWeaveStrength` | `0.0` | `[0.0, 2.0]` |
| `film_stock.print_contrast_scale` / `saturation_scale` | `printContrastScale` / `saturationScale` | `1.0` / `1.0` | `[0.25, 3.0]` / `[0.0, 2.5]` |
| `film_stock.edr_headroom` / `output_display_p3` | `edrHeadroom` / `outputDisplayP3` | `1.0` / `false` | `[1.0, 16.0]` / `bool` |
| `matte_box_defaults.nd_optical_density` | `defaultNdOpticalDensity` | `0.0` | `[0.0, 3.0]` |
| `matte_box_defaults.polarizer_efficiency` / `sky_strength` / `glare_strength` / `surface_ior` | `defaultPolarizer*` | `0.94` / `0.65` / `0.90` / `1.333` | `[0,1]` / `[0,1]` / `[0,1]` / `[1.05,2.5]` |
| `matte_box_defaults.split_diopter_power` / `seam_softness` | `defaultSplitDiopter*` | `2.0` / `0.06` | `[0.25, 6.0]` / `[0.01, 0.35]` |
| `gpu_budget.dof_max_coc_px` / `glare_pyramid_divisor` | `defaultDofMaxCocPx` / `glarePyramidDivisor` | `12.0` / `4` | `[0, 48]` / `[2, 8]` *(divisor hardcoded `4` on GPU — see Audit #5!)* |

---

## 4. `CameraDirector`: Multi-Layer Priority Blending, Trauma Shake & Deterministic Sequencer

**Source Files:** [CameraDirector.hpp](../../Camera/CameraDirector.hpp), [camera_director_config.json](../../Config/Camera/camera_director_config.json)

`CameraDirector` orchestrates up to **`kMaxCameraLayers = 16`** priority-ordered camera layers plus **`kMaxOpticalOverrideSlots = 8`** full `CinemaCameraRigOptics` overrides (`PhysicalLensState` + `OpticalFilterStack` + `FilmStockState`) with **zero heap allocations per frame** (`732 ns/frame` verified across 10,000 updates including NEON AE + GPU packet compilation!).

### 4.1 Multi-Layer Blend State Transitions & Priority Stack (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> FollowSpringArm : "Priority 10 (Base Layer, weight=1.0, active=true)"

    state "Active Priority Blend Stack (Sorted Ascending)" as Stack {
        FollowSpringArm --> CombatLockOn : "hasLockOnTarget=true -> Priority 20 targetW=1.0"
        CombatLockOn --> FollowSpringArm : "hasLockOnTarget=false -> spring/cubic fade to 0.0"

        FollowSpringArm --> AimOverShoulder : "isAiming=true -> Priority 30 targetW=1.0"
        CombatLockOn --> AimOverShoulder : "isAiming=true -> Priority 30 overrides P20"
        AimOverShoulder --> FollowSpringArm : "isAiming=false -> spring/cubic fade to 0.0"

        FollowSpringArm --> CinematicRail : "cinematicActive=true -> Priority 100 targetW=1.0"
        CombatLockOn --> CinematicRail : "cinematicActive=true -> Priority 100 overrides gameplay"
        AimOverShoulder --> CinematicRail : "cinematicActive=true -> Priority 100 overrides aim"
        CinematicRail --> FollowSpringArm : "cinematicActive=false -> seamless spring handoff back!"

        FollowSpringArm --> CustomLayer : "addCustomLayer(priority, mode, rate) + setLayerPose()"
    }

    Stack --> OpticalBlend : "For k=1..activeCount-1: blendCameraPose() + blendCinemaRigOptics()"
    OpticalBlend --> ZoomAndAF : "Optional stepZoom(dt) + AutofocusPuller::step(dt)"
    ZoomAndAF --> ShakePost : "TraumaShake::step(dt) -> applyToPose(blended)"
    ShakePost --> [*] : "Output currentPose() + currentOptics() -> buildGpuOpticsPacket()"
```

**Canonical Pre-Registered Layers (`CameraDirector::CameraDirector()`, `CameraDirector.hpp:1038–1063`):**
1. **Slot 0 — `FollowSpringArm` (Priority `10`):** Critically-damped pivot tracking (`followOmega = 14.0`) + right-shoulder offset (`28 cm`) + raycast collision probe (`probeRadius = 18 cm`). **Instant collision pull-in** (`allowedLength < currentArmLengthCm` snaps immediately with `armVel = 0`, guaranteeing **zero frames of geometry clipping!**) paired with critically-damped smooth arm recovery (`armRecoverOmega = 10.0`).
2. **Slot 1 — `CombatLockOn` (Priority `20`):** Dynamically scales arm length (`clamp(340 + 0.22*dist, 340, 520) cm`), applies `+65 cm` rule-of-thirds right offset and looks at `0.38 * playerFocus + 0.62 * targetFocus` so both combatants stay cleanly framed, with collision pull-in (`>= 55 cm`).
3. **Slot 2 — `AimOverShoulder` (Priority `30`):** Tight `65 mm f/2.0` over-the-shoulder framing (`back=135 cm, right=52 cm, height=158 cm, probe=14 cm`, pull-in `>= 35 cm`).
4. **Slot 3 — `CinematicRail` (Priority `100`):** Driven by `CinematicSequencer::evaluateAtTime(in.cinematicTimeSec)` — seamlessly blends in/out of gameplay with full lens, filter, and film stock interpolation!
5. **Slots `4..15` — `Custom`:** Added dynamically via `addCustomLayer(priority, BlendTransitionMode, blendRate)` and optionally bound to an optical rig profile via `setLayerOptics(slotIdx, CinemaCameraRigOptics)`.

### 4.2 Ultra-Compact `672 B` `CinemaCameraRig` Memory Footprint vs. UE 5.9 (`32 KiB`)

```text
Standalone CinemaCameraRig Memory Layout (672 bytes <= 1 KiB — 48.8x leaner than UE 5.9 32 KiB!)
====================================================================================================
+--------------------------------------------------------------------------------------------------+
| CameraPose pose                  (~64 B)  : positionCm (16B), quat rotation (16B), CameraLens    |
| CinemaCameraRigOptics optics    (<=512 B) :                                                      |
|   |-- PhysicalLensState lens    (<=256 B) : SensorGate (28B) + 12..600mm + DoF + CA + Vignette   |
|   |-- OpticalFilterStack filters (264 B)  : 8 inline 32B OpticalFilterSlot + count + masterW     |
|   |-- FilmStockState film         (52 B)  : stockId, halation, grain, gateWeave, EDR, P3         |
| AutofocusPuller autofocus         (60 B)  : diopter servo state + rack timer + hunt phase        |
| AutoExposureMeter exposureMeter   (48 B)  : EV100 adaptation + percentile/spot metering config   |
+--------------------------------------------------------------------------------------------------+
Full 16-Layer CameraDirector (16 layers + 8 optical override slots + 3 rigs + shake + sequencer)
remains compact and stack/member-embeddable with ZERO dynamic allocations during steady-state play!
```

### 4.3 `TraumaShake` & `EventBus` Integration (`CameraDirector.hpp:473–578`)

- **Trauma² Response Curve:** Effective shake intensity is $I = \tau^2$ (`trauma_ * trauma_`), giving crisp, punchy micro-impacts without camera nausea!
- **Monotonic Finite Convergence:** Every step decays trauma via $\tau_{t+\Delta t} = \max(0,\; \tau_t\,e^{-\lambda_{\text{exp}}\Delta t} - \lambda_{\text{lin}}\Delta t)$ (`expDecayRate=2.4`, `linearDecayRate=0.35`) so trauma reaches exact `0.0` cleanly.
- **6-DOF Quintic C2 Gradient Noise + Recoil Spring:** Samples `gradientNoise1D(time * 14.0 Hz, seed)` across 6 decorrelated prime seeds (`101, 211, 307` pitch/yaw/roll; `409, 521, 631` XYZ local translation) and layers a critically-damped 3-axis directional recoil spring (`recoilOmega = 26.0`).
- **Direct `EventBus` Consumption (`consumeEvents`, `L502–531`):**
  - `CombatImpactEvent`: Linear distance falloff over `falloffRadiusCm` (`1500 cm`), `energyNorm = clamp(energyJ / 400, 0.05, 1.0)`, parry attenuation (`0.65×`), adds `0.55 * energyNorm * att * parryScale` trauma + upward pitch recoil impulse `0.12 * energyNorm * att`.
  - `MemberDetachedEvent`: Scales by `clamp(massKg / 120, 0.1, 1.0)`, adds `0.70 * massScale * att` trauma.

### 4.4 `CinematicSequencer`: Bit-Exact Deterministic 60 fps Film Scrubbing (`CameraDirector.hpp:588–801`)

`CinematicSequencer` supports three sorted keyframe tracks evaluated purely statelessly at arbitrary `double timeSec` or integer frame `evaluateAtFrame(frameIndex, fps=60)`:
1. **Camera Position Track:** Uniform cubic **Catmull-Rom spline** (`samplePositionCatmullRom`) with clamped endpoint tangents (`i0 = max(seg-1, 0)`, `i3 = min(seg+2, N-1)`).
2. **Camera Rotation Track:** Hemisphere-aligned **Shoemake Quaternion SQUAD** (`squadIntermediate` + `squadInterpolate`) yielding $C^1$-continuous angular velocity with zero gimbal lock or slerp corner snaps!
3. **Lens / DoF Focus Pull Track:** Cubic smoothstep interpolation (`smoothstepCubic`) of `CameraLens` (`focalLengthMm`, `apertureFStop`, `focusDistanceCm`).
4. **Timed `EventBus` Cue Track (`stepFrame`, `L657–686`):** Publishes `CinematicCueEvent` (`sequenceId`, `cueId`, `frameIndex`, `param0`, `param1`, `timeSec`) immediately on `bus` for every cue in `(prevTime, currTime]`. Because `evaluateAtFrame(k, 60)` is pure and stateless, **random-access scrubbing produces bit-identical camera poses to linear 60 fps film capture!**

### 4.5 Camera Jitter Elimination: Cut History Invalidation, Sub-Tick Interpolation & Orbit Input Filtering

To eliminate cadence beat jitter between fixed simulation ticks and variable display refresh intervals, HID input burst stair-stepping, and stale shake/follow/autofocus carry-over across hard cuts, `CameraDirector.hpp` provides three zero-allocation mechanisms:

1. **Stale History Reset Across Cuts (`CameraDirector::notifyCameraCut`, `setLayerPose(..., bool cut)`, `cutPending_`):**
   - Calling `notifyCameraCut()` — or passing `cut = true` to `setLayerPose(slotIdx, pose, targetWeight, cut)` when `targetWeight >= 1.0f` — immediately snaps `slot.weight = slot.targetWeight`, clears `slot.weightVel = 0.0f`, flushes `shake_.reset()`, invalidates `followRig_.initialized = false`, and sets `cutPending_ = true`.
   - On the next `CameraDirector::update()`, `if (w >= 1.0f)` bypasses pose blending cleanly (preventing floating-point cancellation across cuts between distant world coordinates), and `if (cutPending_)` executes `autofocus_.snapToDistanceM(blendedOptics.lens.focusDistanceM)` before clearing `cutPending_ = false` so no stale focus pull or trauma impulse bleeds across the cut!
2. **Sub-Tick Presentation Smoother (`FixedTickCameraInterpolator`, `CameraDirector.hpp:1465–1561`):**
   - Eliminates cadence beat jitter between fixed simulation ticks (e.g. `60 Hz`) and variable ProMotion / high-refresh presentation intervals while keeping `alpha >= 1.0f` **bit-exact** (`currPose_`) for deterministic replay.
   - `pushTickPose(pose, cut)`: Advances `prevPose_ = currPose_; currPose_ = pose;` on continuous ticks, or calls `reset(pose)` (snapping `prevPose_`, `currPose_`, `lastPresentedPose_` and zeroing `lastAngularVelRadPerSec_`) on `cut == true` or first initialization.
   - `updateCurrentTickPose(pose)`: Refreshes `currPose_` in place for same-tick pose refinement without shifting `prevPose_`.
   - `shiftOrigin(deltaCm)`: Translates `prevPose_`, `currPose_`, and `lastPresentedPose_` together on floating-origin rebases so sub-tick interpolation never pops.
   - `sampleAtAlpha(alpha)` & `present(alpha, frameDtSec, cut, outAngularVelRadPerSec)`: Interpolates via `blendCameraPose(prevPose_, currPose_, alpha)` for `alpha ∈ (0, 1)`, returns exact `currPose_` when `!(alpha < 1.0f)`, computes local angular velocity from `lastPresentedPose_.rotation -> presented.rotation` over `frameDtSec`, and **strictly zeroes `outAngularVelRadPerSec`** on cuts or degenerate `frameDtSec <= 1e-6f` so rolling-shutter skew and motion vectors never spike on a cut frame!
3. **Critically-Damped HID Orbit Smoother (`OrbitInputFilter`, `CameraDirector.hpp:1567–1636`):**
   - Smooths bursty mouse/trackpad deltas (`addDeltas`, `setTargets`, `snap`, `step(dtSec)`) through an analytical critically-damped spring (`omega = 28.0f` default) with zero overshoot and zero allocations.

### 4.6 Configuration Reference (`Engine/Config/Camera/camera_director_config.json`)

| Section & JSON Keys | C++ Field (`CameraDirectorConfig`) | Default | Valid Range |
| --- | --- | ---: | --- |
| `default_blend_rate` / `default_fps` | `defaultBlendRate` / `defaultFps` | `8.0` / `60` | `[0.1, 100]` / `[1, 480]` |
| `follow_spring_arm.*` (`desired/min_arm`, `probe`, `pivot_h`, `shoulder_r`, `pitch`, `follow/recover_omega`, `lens.*`) | `followSpringArm.*` | `320, 45, 18, 145, 28, -0.18, 14, 10` (`35mm f/2.8 @ 320cm`) | Strict bounds (`L955–967`) |
| `combat_lock_on.*` (`base/max_arm`, `height`, `rule_of_thirds_r`, `probe`, `lens.*`) | `combatLockOn.*` | `340, 520, 185, 65, 18` (`32mm f/2.8 @ 400cm`) | Strict bounds (`L968–977`) |
| `aim_over_shoulder.*` (`back`, `right`, `height`, `probe`, `lens.*`) | `aimOverShoulder.*` | `135, 52, 158, 14` (`65mm f/2.0 @ 600cm`) | Strict bounds (`L978–986`) |
| `trauma_shake.*` (`max_pitch/yaw/roll/trans`, `freq`, `exp/lin_decay`, `recoil_omega`, `event_falloff_radius_cm`) | `traumaShake.*` | `0.045, 0.04, 0.055, 6.5, 14.0, 2.4, 0.35, 26.0, 1500.0` | Strict bounds (`L987–998`) |
| `cinema_optics.*` (`sensor_format`, `default_film_stock`, `film_blend_weight`, `shutter_angle_deg`, `iso`, `optical_transmission`, `focus_breathing_strength`, `anamorphic_squeeze`, `nd_optical_density`, `autofocus_omega`, `autofocus_damping_ratio`) | `cinemaOptics.*` | `"full_frame_36x24"`, `"neutral_linear"`, `0.0`, `180.0`, `800.0`, `0.92`, `0.65`, `1.0`, `0.0`, `14.0`, `1.0` | Strict bounds (`L999–1024`) |


---

## 5. `CameraOptics.metal`: Deep GPU Micro-Architecture, `~6.39 MiB` Aliased `MTLHeap` Layout & 512 B ABI

**Source Files:** [CameraOptics.h](../../Camera/CameraOptics.h), [CameraOptics.metal](../../Camera/CameraOptics.metal), [OpticalFiltersAndFilm.hpp](../../Camera/OpticalFiltersAndFilm.hpp)

### 5.1 Single Private Placement `MTLHeap` Layout (`~6.39 MiB` @ 4K vs. UE 5.9 `160 MiB`)

Instead of scattering dozens of full-resolution `RGBA16Float` render targets across VRAM (`~160 MiB` in UE 5.9 for DiaphragmDoF `~110 MiB` + 6-level Bloom/Flare `~45 MiB` + CA/Film intermediates), `CameraOpticsPipeline::initialize()` (`OpticalFiltersAndFilm.hpp:1415–1503`) sub-allocates **all 5 intermediate working textures** from a single `MTLHeapTypePlacement` (`MTLStorageModePrivate`, `MTLHazardTrackingModeUntracked`) heap using `heapTextureSizeAndAlignWithDescriptor`, **aliasing** `texBokehHalfPyramid_` (`1/8 + 1/16` 2-mip `RG11B10Float`, dead after `QuarterBokeh`) with `texGlareCombined_` (`1/8` `RG11B10Float`, written after `QuarterBokeh`) at `offComb`, with pre-built per-level mip views `texBokehHalfViews_[0..1]` eliminating steady-state VRAM leaks:

```text
CameraOpticsPipeline Private Placement MTLHeap @ 4K (3840x2160)
====================================================================================================
Apple Silicon MTLHeap : ~6.39 MiB    [tile-aligned placement heap w/ Wave-2 aliasing, < 6.5 MiB gate]
UE 5.9 4K Equivalent  : ~160.00 MiB  (DiaphragmDoF ~110 MiB + Bloom/Flare ~45 MiB + Tonemap ~5+ MiB)
VRAM Reduction Factor : 25.0x LESS WORKING GPU MEMORY! (Passes >= 24.0x CI gate)

Heap Offset Order (Aliased Wave-2 Slot @ offComb -> Zero Extra Heap Growth for Mip Pyramid!)
+--------------------------------------------------------------------------------------------------+
| Slot 0 (offQCol): texGlareQuarter_     [960 x 540 | RG11B10Float (32 bpp) | ~2.11 MiB aligned]   |
|                   Wave 1 (W) -> Barrier -> Wave 1b/2a (R) -> Wave 2b (R)                         |
|                   Role: Exact 16/16 4-quadrant bilinear linear HDR downsample (float3 sum)       |
+--------------------------------------------------------------------------------------------------+
| Slot 1 (offQCoc): texQuarterCoc_       [960 x 540 | R16Float     (16 bpp) | ~1.12 MiB aligned]   |
|                   Wave 1 (W) -> Barrier -> Wave 1b/2a (R) -> Wave 3 (1x L2 gather() edge probe)  |
|                   Role: 16/16 hardware gather() Signed CoC (<0 fg, 0 focal, >0 bg + Split)       |
+--------------------------------------------------------------------------------------------------+
| Slot 2 (offQBok): texQuarterBokeh_     [960 x 540 | RG11B10Float (32 bpp) | ~2.11 MiB aligned]   |
|                   Wave 2a (W) -> Barrier -> Wave 3 (R)                                           |
|                   Role: 25-tap (1+8+16) exact 8-fold iris Nyquist mip-biased anamorphic bokeh    |
+--------------------------------------------------------------------------------------------------+
| Slot 3 (offComb): ALIASED WAVE-2 BLOCK (~0.81 MiB max, separated by MTLBarrierScopeTextures)     |
|   Branch A (live Wave 1b -> Wave 2a): texBokehHalfPyramid_ [480x270 2-mip RG11B10F, Views[0..1]] |
|   Branch B (live Wave 2b -> Wave 3):  texGlareCombined_    [480x270 1-mip RG11B10F]              |
+--------------------------------------------------------------------------------------------------+

Wave Residency Timeline (Single MTLDispatchTypeConcurrent Compute Encoder):
  Resource             | Wave 1 (Pre) | B | Wave 1b (Mips) | B | Wave 2a (Bok) | B | Wave 2b (Glare) | B | Wave 3 (4K)
  ---------------------+--------------+---+----------------+---+---------------+---+-----------------+---+------------
  texGlareQuarter_     | [== WRITE ==]| | | [=== READ ===] | | | [=== READ ===]| | | [==== READ ===] | | | (dead)
  texQuarterCoc_       | [== WRITE ==]| | | [=== READ ===] | | | [=== READ ===]| | |                 | | | [1x gather]
  texBokehHalfPyramid_ |              | | | [=== WRITE ==] | | | [=== READ ===]| | | (aliased!)      | | | (dead)
  texQuarterBokeh_     |              | | |                | | | [=== WRITE ==]| | |                 | | | [== READ ==]
  texGlareCombined_    |              | | |                | | |               | | | [=== WRITE ===] | | | [== READ ==]
```

> **Why `RG11B10Float` (32 bpp) + `R16Float` (16 bpp) Instead of `RGBA16Float` (64 bpp)?**
> On Apple M5 Max, 32-bit `RG11B10Float` runs at **full TMU bilinear filter rate** (2× the throughput of 64-bit `RGBA16Float`!) and cuts Wave 1/2/3 texture bandwidth in half with zero alpha channel waste, while `R16Float` preserves exact signed negative/positive CoC values cleanly (which unsigned `RG11B10Float` cannot represent). Combined with Wave 3's single `texGlareCombined_` fetch, 4K Full Cinema finishes in **`0.313 ms`**!

---

### 5.2 Exact GPU Struct Byte-Offset Maps (`CameraOptics.h`) & `OpticsActiveFlags`

```text
1. CameraOpticsPrefilterUniforms (32 bytes — Wave 1 & Wave 2a [[buffer(0)]])
====================================================================================================
Offset  0..15  : uint32 srcWidth, srcHeight, dstWidth, dstHeight
Offset 16..31  : uint32 activeFlags, pad0, pad1, pad2

2. CameraOpticsBlurUniforms (64 bytes — Wave 2b [[buffer(0)]])
====================================================================================================
Offset  0..15  : uint32 dstWidth, dstHeight, streakMode (OpticsStreakMode), starPointCount
Offset 16..31  : float2 invSrcSize (1/qW, 1/qH), float blurRadius (1.35), float streakLength
Offset 32..47  : float  cosStreakAngle, sinStreakAngle, streakBoost, uint32 applyExtractFlags
Offset 48..63  : float  linearExposureGain, glareThreshold, halationThreshold, diffusionLift

3. CameraOpticsUniforms (512 bytes = EXACTLY 4 x 128-byte Apple Silicon Cache Lines!)
   Bound at [[buffer(1)]] in Waves 1, 2a, 2b and [[buffer(0)]] in Wave 3
====================================================================================================
--- Cache Line 0 (Bytes 0..127): Frame, DoF, Distortion, CA, Weave & Vignette ---
Offset   0..15  : uint4  (width, height, frameIndex, activeFlags)
Offset  16..31  : float4 lensDof0         (x=invDepthA, y=invDepthB, z=focusCm, w=dofCoeffPx)
Offset  32..47  : float4 lensDof1         (x=maxCocPx, y=bokehAspect, z=irisBlades, w=irisCurvature)
Offset  48..63  : float4 distortion0      (x=k1, y=k2, z=k3, w=p1)
Offset  64..79  : float4 distortion1      (x=p2, y=rollingSkewU, z=rollingSkewV, w=viewportAspect)
Offset  80..95  : float4 caAndWeave       (x=caRedScale, y=caBlueScale, z=gateWeaveU, w=gateWeaveV)
Offset  96..111 : float4 vignetteParams   (x=naturalStr, y=mechStr, z=halfDiagOverF, w=catsEyeScale)
Offset 112..127 : float4 exposureAndSplit0(x=linearExpGain, y=nearFocusCm, z=nearDofCoeffPx, w=splitPos)

--- Cache Line 1 (Bytes 128..255): Split-Diopter, GND, Polarizer, IR/UV & Camera Basis ---
Offset 128..143 : float4 splitDiopter1    (x=cosAngle, y=sinAngle, z=invSeamSoft, w=nearSideSign)
Offset 144..159 : float4 gndParams        (x=gndStops, y=horizonElev, z=cosRoll, w=sinRoll)
Offset 160..175 : float4 gndAndPol0       (x=invGndFeather, y=cos2Pol, z=invIor2, w=polSkyFactor)
Offset 176..191 : float4 pol1             (x=polGlareFactor, y=polIor, z=irUvModeF, w=irUvStrength)
Offset 192..207 : float4 irUvParams       (x=woodGain, y=skyDarken, z=falseColorShift, w=filmBlendW)
Offset 208..223 : float4 camForwardAndTanH(xyz=unitCamForward, w=tanHalfHFov)
Offset 224..239 : float4 camRightAndTanV  (xyz=unitCamRight*tanHalfHFov, w=tanHalfVFov)
Offset 240..255 : float4 camUpAndEdr      (xyz=unitCamUp*tanHalfVFov, w=edrHeadroom)

--- Cache Line 2 (Bytes 256..383): Sun/ColorSpace, Exposure-Fused Gel, Glare, Halation & Grain ---
Offset 256..271 : float4 sunDirAndSpace   (xyz=unitSunDir, w=outputColorSpace [0=Rec709, 1=P3])
Offset 272..287 : float4 gelRow0          (xyz=gelMatRow0*(exp*gelGain), w=gelFactorGain)
Offset 288..303 : float4 gelRow1          (xyz=gelMatRow1*(exp*gelGain), w=diffusionStrength)
Offset 304..319 : float4 gelRow2          (xyz=gelMatRow2*(exp*gelGain), w=diffusionShadowLift)
Offset 320..335 : float4 glareWeights     (x=qW [0.35], y=eW, z=sW, w=streakIntensity)
Offset 336..351 : float4 streakTintAndHalStr (xyz=streakTintRgb, w=halationStrength)
Offset 352..367 : float4 halTintAndGrainAmp  (xyz=halationTintRgb, w=grainAmplitude)
Offset 368..383 : float4 grainAndFilm0    (x=grainScalePx, y=midLog2E, z=toeSlopeLog2, w=shoulderSlopeLog2)

--- Cache Line 3 (Bytes 384..511): Log2 H&D Emulsion Matrix & CPU-Baked Iris Bokeh Weights ---
Offset 384..399 : float4 filmGammaAndDmin (xyz=gammaRgb*printContrast, w=dMin)
Offset 400..415 : float4 filmDmaxAndSat   (xyz=dMaxRgb - dMin, w=saturation)
Offset 416..431 : float4 filmMatRow0      (xyz=satBakedFilmMatRow0, w=transferModeF [0..3])
Offset 432..447 : float4 filmMatRow1      (xyz=satBakedFilmMatRow1, w=monoWeightR [0.26])
Offset 448..463 : float4 filmMatRow2      (xyz=satBakedFilmMatRow2, w=monoWeightG [0.56])
Offset 464..479 : float4 filmExtras       (x=monoWeightB [0.18], y=printContrast, z=halThresh, w=splitSeamPx)
Offset 480..495 : float4 irisWeights0     (Vogel disk taps 0..3 polygonal iris aperture weights)
Offset 496..511 : float4 irisWeights1     (Vogel disk taps 4..7 polygonal iris aperture weights)
```

#### `OpticsActiveFlags` 16-Bit SIMD-Coherent Bitmask (`CameraOptics.h:35–52`)

Because every thread in the 4K grid evaluates the exact same uniform `activeFlags`, all branches on `flags & kOpticsFlag*` are **100% SIMD-coherent** (zero warp divergence!):

| Bit | Enum Constant | Set Condition in `buildCameraOpticsGpuPacket()` | Triggers Wave 1/2? | Triggers PSO Tier |
| :---: | --- | --- | --- | --- |
| `0` | `kOpticsFlagDistortion` | Any `k1..k3`, `p1..p2`, rolling skew, or gate weave `> 1e-6` | No | `Lean` |
| `1` | `kOpticsFlagChromaticAberration` | `|caRed - 1| > 1e-5 || |caBlue - 1| > 1e-5` | No | `Lean` |
| `2` | `kOpticsFlagDof` | `ctx.enableDof && dofMaxCocPx >= 0.75 && dofCoeffPx > 1e-3` (or Split-Diopter w/ DoF) | **Wave 1 + Wave 2a** | `Cinema` |
| `3` | `kOpticsFlagSplitDiopter` | Active `SplitDiopter` slot with `diopter * stackWeight > 0.05` | Wave 1 + Wave 2a (if DoF) | **`Full`** |
| `4` | `kOpticsFlagGraduatedNd` | Active `GraduatedND` slot with `stops > 1e-4` | No | `Cinema` |
| `5` | `kOpticsFlagPolarizer` | Active `Polarizer` slot with `eff * stackWeight > 1e-4` | No | `Cinema` |
| `6` | `kOpticsFlagColorGel` | Active `ColorConversionGel` slot with `str * stackWeight > 1e-4` | No | `Cinema` |
| `7` | `kOpticsFlagIrUv` | Active `InfraredUvPass` slot with `mix * stackWeight > 1e-4` | No | **`Full`** |
| `8` | `kOpticsFlagDiffusion` | Active `DiffusionGlass` slot with `str * stackWeight > 1e-4` | **Wave 1 + Wave 2b** | `Cinema` |
| `9` | `kOpticsFlagStreakStar` | Active `StreakStarburst` slot with `intensity * stackWeight > 1e-4` | **Wave 1 + Wave 2b** | `Cinema` |
| `10` | `kOpticsFlagHalation` | `enableHalation && defaultHalStr * halStr * filmBlend > 1e-4` | **Wave 1 + Wave 2b** | `Cinema` |
| `11` | `kOpticsFlagFilmStock` | `filmBlend > 1e-4 && transferMode != kFilmTransferLinear` | No | `Lean` (H&D) / **`Full`** (LogC4/IPP2) |
| `12` | `kOpticsFlagFilmGrain` | `enableGrain && grainAmp > 1e-5` | No | `Lean` |
| `13` | `kOpticsFlagVignette` | `naturalVignette > 1e-4 || mechanicalVignette > 1e-4` | No | `Lean` |
| `14` | `kOpticsFlagInfiniteFar` | `lens.useInfiniteFarPlane != 0` | No | Any |
| `15` | `kOpticsFlagMonochromeStock` | `prof.isMonochrome` (`KodakDoubleX_5222`) | No | **`Full`** |
| `16` | `kOpticsFlagSignedDepthAlpha` | Post-temporal linear HDR carrying signed camera-axis travel in alpha | Wave 1 / 1b / 3 | Any |

---

### 5.3 Wave-by-Wave DS2 / Decima-Class Shader Micro-Architecture & Roofline Tricks (`CameraOptics.metal`)

1. **Wave 1 (`cameraOpticsPrefilter` — `960×540`, Exact 16/16 Color + 16/16 Hardware `gather()` Depth):**
   - **4-Quadrant Exact 16/16 Bilinear Downsample:** Evaluates all 4 quadrant taps (`uv ± step`, `uv ± crossStep`) summed in `float3` with exact `1/16` pixel coverage (zero 50% diagonal quadrant skip, zero bright-highlight aliasing).
   - **16/16 Hardware `texDepth.gather()` CoC Separation:** Runs 4 hardware `texDepth.gather(nearSampler, uv0..3, int2(0), component::x / w)` calls via `accumOpticsCocQuad` (zero 1-of-16 depth snapping!), supporting both zero-division Reversed-Z (`invDepth = fma(revZ, A, B)`) and `kOpticsFlagSignedDepthAlpha`, plus Split-Diopter dual-plane focus. Separates foreground (`c < 0`) and background (`c >= 0`) populations so foreground edges dominate straddling tiles cleanly (`fgFrac >= 0.25 || |fgMean| >= bgMean`).
2. **Wave 1b (`cameraOpticsBuildMipPyramid` — CoC-Gated Depth-Aware `1/8 + 1/16` Bokeh Pyramid):**
   - On uniform-depth tiles (`maxC - minC <= 1.5 px` across 4 quarter-CoC hardware `gather()` probes), evaluates exact separable `[1,3,3,1]/8` Gaussian downsampling via 4 bilinear taps at `±0.75 * invSrc`.
   - On depth discontinuities (`< 2%` of screen), averages only pure same-side defocused quarter cells (`|qcVal| >= max(0.85 * maxAbs, 0.75)`) in the `4×4` Gaussian support — with a full-res `4×4` slit fallback (`wSum <= 1e-4`) so sharp in-focus silhouettes never bleed into `texBokehHalfPyramid_` (`Mip 0 = 1/8`, `Mip 1 = 1/16`, aliased at `offComb`).
3. **Wave 2a (`cameraOpticsQuarterBokeh` — `960×540`, 25-Tap Exact 8-Fold Iris Nyquist Mip-Biased Bokeh):**
   - Samples `centerSignedCoc` strictly with `filter::nearest` (zero foreground/background sign cancellation), bypasses pixels `< 2.25 px` (resolved at full 4K in Wave 3), and selects anti-aliased pyramid LOD (`sampleOpticsPyramid`) via `lod = clamp(log2(max(tapSpacingQ * 1.4, 1.0)), 0, 2)` with `forceSmooth` background guard.
   - Evaluates **25 concentric taps** (`1` center + `kOpticsRing8` 8 inner taps at $r = 0.48$ + `kOpticsRing16` 16 outer polygonal iris taps at $r = 0.94 \cdot w_{\text{iris}}$ — exact `2 × 8` 8-fold iris Nyquist symmetry, zero GPU trig!) using CPU-prebaked `u.irisWeights0/1`, horizontal anamorphic scaling `1 / effectiveAnamorphicSqueeze()`, and physically accurate CoC overlap occlusion (`evalOpticsBokehOcclusionH`).
4. **Wave 2b (`cameraOpticsGlareFused` — `480×270`, Heap-Aliased After `QuarterBokeh` Barrier):**
   - **3-in-1 Fused Optical Glare Kernel:** Replaces three separate serial bloom/streak/halation pyramids with ONE `480×270` dispatch writing `texGlareCombined_` (aliased atop `texBokehHalfPyramid_` at `offComb` after `MTLBarrierScopeTextures`).
   - Evaluates a **9-tap Jimenez Dual-Radius Kernel** (`5-tap` cardinal tight + `4-tap` diagonal wide) with soft-knee threshold extraction (`extractGlareSample`), **Anamorphic Streaks** / **N-Point Diffraction Starbursts**, and **Red-Base Emulsion Halation** (`halEnergy = 0.45*gTight + 0.55*gWide`) all in registers before a single write.
5. **Wave 3 (`cameraOpticsComposite` — `3840×2160`, `[[function_constant]]`-Specialized):**
   - **Full-Res Depth-Aware Small/Medium Bokeh (`0.25 < centerAbsCoc < 4.25 px`):** `sampleOpticsFullResSmallMediumBokeh` executes an 8-tap (`<= 2.75 px`) or 12-tap (`4 + 8` for `2.75..4.25 px`) depth-tested full-resolution gather with `evalOpticsBokehOcclusionH`, smoothly cross-faded into quarter bokeh over `[2.75, 4.25] px` — completely eliminating small-blur (`~1.56 px`) brightness swings!
   - **Single L2-Cached Quarter-CoC `gather()` + 2×2 Depth-Bilateral Edge Upsampling:** For deep bokeh (`>= 4.25 px`) and transition pixels (`> 2.75 px`), one L2-cached `texQuarterCoc.gather(nearSampler, clampedUv, int2(0), component::x)` detects silhouettes (`maxEdge > 2.0 px`). Uniform bokeh takes 1 fast `texQuarterBokeh` fetch; depth discontinuities invoke `sampleOpticsQuarterBokehBilateral` (2×2 depth-bilateral edge upsampling with exact depth/CoC agreement).
   - **Post-Distortion Glare & Halation:** Samples `texGlareCombined` at Brown-Conrady distorted `clampedUv`, keeping halation, diffusion, and streaks locked to distorted highlights.
   - **Adaptive Sub-0.25-px Lateral CA Early-Out:** Skips R/B fetches near the optical center whenever radial pixel separation `< 0.25 px`.
   - **1-Division Algebraic FP16 Fresnel DoLP (`fresnelDolpH`), 0-`sqrt` $\cos^4\theta$ & 0-`acos` Cat's-Eye Vignette, Exposure-Fused Gel & Saturation-Fused Emulsion 3×3, and `[[function_constant(0/1)]]` Dead-Code Elimination:** Keeps `psoCompositeLean_` at minimal live VGPRs for peak 40-core occupancy (**`0.187 ms` at 4K**).

*(For the general post-process pass `PostProcess.metal` when `CameraOpticsPipeline` is bypassed, `postCompositeKernel` also uses a full-tile `uniformDepthTile` 16-byte dual-ring halo probe + 9/19/37-tap Nyquist DoF and 8-tap symmetric depth-aware velocity motion blur — see [RenderGraphVisibilityAndTaa.md](../Render/RenderGraphVisibilityAndTaa.md#6-physically-based-hdredr-post-processing--froxel-volumetric-fog-postprocesspipeline).)*

### 5.4 Complete Metal Compute Kernel ABI Table (`CameraOptics.metal`)

| Kernel (`CameraOptics.metal`) | Specialization (`FC0 / FC1`) | Dispatch Grid / TG | Buffer Bindings | Texture Bindings |
| --- | --- | --- | --- | --- |
| `cameraOpticsPrefilter` | None | `ceil(qW/16) × ceil(qH/8)` / `16×8×1` | `0`: `CameraOpticsPrefilterUniforms` (`32 B`); `1`: `CameraOpticsUniforms` (`512 B`) | `0`: `texHdr` (`half` S); `1`: `texDepth` (`float` S); `2`: `texQuarterColorOut` (W); `3`: `texQuarterCocOut` (W) |
| `cameraOpticsBuildMipPyramid` | None (`pad0=0/1`) | `ceil(eW/16) × ceil(eH/8)` → `1/16` / `16×8×1` | `0`: `CameraOpticsPrefilterUniforms`; `1`: `CameraOpticsUniforms` | `0`: `texSrc` (S); `1`: `texQuarterCoc` (S); `2`: `texDst` (W); `3`: `texHdr` (S); `4`: `texDepth` (S) |
| `cameraOpticsQuarterBokeh` | None | `ceil(qW/16) × ceil(qH/8)` / `16×8×1` | `0`: `CameraOpticsPrefilterUniforms`; `1`: `CameraOpticsUniforms` | `0`: `texQuarterColor` (S); `1`: `texQuarterCoc` (S); `2`: `texBokehOut` (W); `3`: `texBokehHalfPyramid` (S) |
| `cameraOpticsGlareFused` | None | `ceil(eW/16) × ceil(eH/8)` / `16×8×1` | `0`: `CameraOpticsBlurUniforms` (`64 B`); `1`: `CameraOpticsUniforms` | `0`: `texQuarterColor` (S); `1`: `texGlareCombinedOut` (W) |
| `cameraOpticsComposite` (`Full`) | `FC0=true, FC1=true` | `ceil(W/16) × ceil(H/8)` / `16×8×1` | `0`: `CameraOpticsUniforms` (`512 B`) | `0`: `texHdr` (S); `1`: `texDepth` (S); `2`: `texQuarterBokeh` (S); `3`: `texGlareCombined` (S); `4`: `texOut` (W); `5`: `texQuarterCoc` (S) |
| `cameraOpticsComposite` (`Cinema`) | `FC0=false, FC1=true` | `ceil(W/16) × ceil(H/8)` / `16×8×1` | `0`: `CameraOpticsUniforms` (`512 B`) | Same `0..5` (`texHdr..texQuarterCoc`) |
| `cameraOpticsComposite` (`Lean`) | `FC0=false, FC1=false` | `ceil(W/16) × ceil(H/8)` / `16×8×1` | `0`: `CameraOpticsUniforms` (`512 B`) | Same `0..5` (compiler strips unused texture reads!) |

---

## 6. Complete Production Obj-C++ Integration Recipe & Public C++ API Reference Matrix

### 6.1 End-to-End Zero-Allocation Production Integration Recipe

This snippet wires `CameraDirector`, strict JSON configs, `EventBus` trauma shake, NEON auto-exposure, `CameraOpticsPipeline`, and cross-engine VRS/Polarizer sync cleanly into an OrraMetal 4K frame loop:

```objc
#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/OpticalFiltersAndFilm.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Core/Config.hpp"

using namespace engine::camera;
using namespace engine::core;

struct CinemaCameraSystem {
    CameraDirector director;
    CameraOpticsPipeline gpuPipeline;
    uint32_t frameIndex = 0u;
    simd_quatf prevRotation = simd_quaternion(0.0f, 0.0f, 0.0f, 1.0f);

    bool initialize(id<MTLDevice> device,
                    id<MTLLibrary> cameraOpticsLib,
                    ConfigRegistry& registry,
                    uint32_t displayW,
                    uint32_t displayH,
                    std::string& err) {
        auto dirCfg  = CameraDirectorConfig::loadDefaultConfig(registry);
        auto lensCfg = PhysicalLensConfig::loadDefaultConfig(registry);
        auto filmCfg = OpticalFiltersAndFilmConfig::loadDefaultConfig(registry);
        if (!dirCfg)  { err = dirCfg.error().format();  return false; }
        if (!lensCfg) { err = lensCfg.error().format(); return false; }
        if (!filmCfg) { err = filmCfg.error().format(); return false; }

        director = CameraDirector(**dirCfg);
        director.exposureMeter() = (*lensCfg)->defaultExposureMeter;

        // Bind a cinematic 2x Anamorphic Vision3 500T rig to the CinematicRail layer (Priority 100)
        CinemaCameraRigOptics cineOpt{};
        cineOpt.lens = PhysicalLensState::preset(LensPresetId::Anamorphic40mmT2);
        cineOpt.filters.push(OpticalFilterSlot::makeDiffusion(DiffusionPreset::BlackProMist_1_4));
        cineOpt.filters.push(OpticalFilterSlot::makeStreakOrStarburst(StreakPreset::AnamorphicBlue, 0.35f));
        cineOpt.film = FilmStockState::preset(FilmStockId::KodakVision3_500T, 1.0f);
        cineOpt.film.gateWeaveStrength = 0.25f;
        director.setLayerOptics(CameraLayerKind::CinematicRail, cineOpt);

        return gpuPipeline.initialize(device, cameraOpticsLib, displayW, displayH, &err);
    }

    // Call once per frame on CPU (0 heap allocations, ~732 ns!)
    CameraOpticsGpuPacket tickAndBuildPacket(
        const CameraDirector::UpdateInputs& inputs,
        std::span<const float> downsampledLuma64x36,
        uint32_t displayW,
        uint32_t displayH,
        simd_float3 unitSunDir,
        bool useAutoExposure) {
        // 1. Update multi-layer priority blend, motorized zoom, FIZ autofocus & trauma shake
        const CameraPose pose = director.update(inputs);

        // 2. Estimate camera local angular velocity for Rolling-Shutter skew (Global -> 0)
        const simd_quatf dq = simd_mul(simd_inverse(prevRotation), pose.rotation);
        const simd_float3 angVel = (inputs.dtSec > 1e-5f)
            ? (simd_float3{dq.vector.x, dq.vector.y, dq.vector.z} * (2.0f / inputs.dtSec))
            : simd_float3{0.0f, 0.0f, 0.0f};
        prevRotation = pose.rotation;

        // 3. Optional NEON-accelerated photometric Auto-Exposure metering
        float expOverride = 0.0f;
        if (useAutoExposure) {
            const float avgLuma = director.exposureMeter().measureGridLuminance(downsampledLuma64x36, 64u, 36u);
            (void)director.exposureMeter().step(avgLuma, inputs.dtSec);
            expOverride = director.exposureMeter().linearExposureMultiplier();
        }

        // 4. Compile 512 B CameraOpticsUniforms + Wave 1/2 uniforms (0 allocations!)
        return director.buildGpuOpticsPacket(displayW, displayH, unitSunDir, frameIndex++, angVel, expOverride);
    }

    // Call on GPU after HDR lighting & before UI/Swapchain presentation (~0.313 ms @ 4K!)
    void encodeGpu(id<MTLCommandBuffer> cmd,
                   const CameraOpticsGpuPacket& pkt,
                   id<MTLTexture> texHdrIn,
                   id<MTLTexture> texDepthIn,
                   id<MTLTexture> texDisplayOut) const noexcept {
        gpuPipeline.encode(cmd, pkt, texHdrIn, texDepthIn, texDisplayOut);
    }
};
```

> **Cross-Engine Handoff Note (`PhysicalLens` → `GlintPolarizedVrsEngine`):** After `tickAndBuildPacket()`, feed `director.currentLens().effectiveFocalMm()`, `apertureFStop`, `focusDistanceM * 100.0f`, and `sensor.heightMm` directly into `GlintPolarizedVrsConfig` to drive hardware DoF VRS (`MTLRasterizationRateMap`, **`2.53×` live GPU shading speedup** — see [FrontierVisuals2030.md](../Render/FrontierVisuals2030.md#103-handoff-3-glintpolarizedvrsengine--physicallens--opticalfiltersandfilm))!

### 6.2 Complete Public C++ API Reference Matrix

| Header & Type | Key Methods / Factories | Purpose & Contract |
| --- | --- | --- |
| `PhysicalLens.hpp` — `SensorGate` (`28 B`) | `fromFormat(SensorFormatId)`, `diagonalMm()`, `aspectRatio()`, `cropFactor35mm()`, `standardCocMm()` | Exact physical gate geometry, crop factor & Zeiss/Nyquist CoC |
| `PhysicalLens.hpp` — `PhysicalLensState` (`<= 256 B`) | `preset(LensPresetId)`, `effectiveFocalMm()`, `setFocalLengthMm()`, `setZoomTargetMm()`, `stepZoom(dt)`, `effectiveAnamorphicSqueeze()`, `bokehAspectRatio()`, `horizontal/vertical/diagonalFovRad()`, `reversedZFinite/Infinite/ProjMatrix()`, `tStop()`, `setTStop()`, `signedCocMm()`, `signedCocRadiusPx()`, `hyperfocalDistanceM()`, `near/farDofLimitM()`, `diffractionPsf()`, `distort/undistortNormalized()`, `lateral/longitudinalCa*()`, `naturalCos4Vignette()`, `catsEyeExitPupilFraction()`, `rollingShutterSkewUv()`, `computeEv100()`, `linearExposureMultiplier()` | Complete physical lens, projection, aberration, shutter & ISO 2720 photometry |
| `PhysicalLens.hpp` — `PhysicalLensBuilder` | Fluent `.sensor()`, `.customSensor()`, `.focalMm()`, `.zoomRangeMm()`, `.varifocal()`, `.focusDistanceM()`, `.focusBreathing()`, `.fStop()`, `.tStop()`, `.transmission()`, `.irisBlades()`, `.anamorphic()`, `.distortion()`, `.abbeNumber()`, `.vignetting()`, `.shutterAngle()`, `.rollingShutterMs()`, `.globalShutter()`, `.iso()`, `.infiniteFarPlane()`, `.build()` | Ergonomic zero-allocation lens construction |
| `PhysicalLens.hpp` — `AutofocusPuller` (`60 B`) | `snapToDistanceM()`, `beginRackFocus(from, to, dur)`, `setTargetDistanceM()`, `setTargetWorldPoint()`, `step(dt)`, `currentFocusDistanceM()` | Diopter-space C2 quintic rack focus & torque-limited Phase/Contrast AF servo |
| `PhysicalLens.hpp` — `AutoExposureMeter` (`48 B`) | `ev100FromSceneLuminance()`, `measureGridLuminance(span, w, h)`, `step(luma, dt)`, `linearExposureMultiplier()` | 4-wide ARM64 NEON metering (`Spot`/`Center`/`Matrix`/`HistogramTrimmed`) + asymmetric adaptation |
| `OpticalFiltersAndFilm.hpp` — `OpticalFilterSlot` (`32 B`) | `makeNeutralDensity()`, `makeGraduatedNd()`, `makePolarizer()`, `makeDiffusion()`, `makeColorGel()`, `makeCustomColorGel()`, `makeInfraredUv()`, `makeStreakOrStarburst()`, `makeSplitDiopter()` | All 8 matte-box filter types with physical clamping |
| `OpticalFiltersAndFilm.hpp` — `OpticalFilterStack` (`264 B`) | `clear()`, `push()`, `findFirst()`, `findFirstMutable()`, `totalNeutralDensityOd()`, `totalNeutralDensityStops()` + `blendOpticalFilterStacks()` | Up to 8 inline filters, additive ND stacking, smooth cross-rig blending |
| `OpticalFiltersAndFilm.hpp` — `FilmStockState` (`52 B`) | `preset(FilmStockId, blend)`, `filmStockProfile(FilmStockId)`, `evaluateFilmStockCpu()`, `blendFilmStockState()`, `computeGateWeaveUv()` | All 9 photochemical/digital stocks + exact CPU H&D parity |
| `OpticalFiltersAndFilm.hpp` — `CameraOpticsPipeline` | `initialize(dev, lib, w, h, err)`, `encode(cmd, pkt, hdr, depth, out)`, `encodePrefilter/BokehMipPyramid/QuarterBokeh/GlareFused/Composite()`, `heapAllocatedBytes()`, `logicalPyramidBytes()` | Single-heap `~6.39 MiB` aliased multi-wave 4K Metal compute pipeline |
| `CameraDirector.hpp` — `CameraPose` & Rigs | `CameraPose::lookAt/lookRotation/viewMatrix/reversedZProjMatrix/viewProjMatrix()`, `FollowSpringArmRig`, `CombatLockOnRig`, `AimOverShoulderRig` | Zero-clip spring arm, 38/62 combat lock-on & over-shoulder aim |
| `CameraDirector.hpp` — `TraumaShake` | `reset()`, `addTrauma()`, `addRecoilImpulse()`, `consumeEvents(bus, ...)`, `step(dt)`, `applyToPose()` | Trauma² C2 quintic noise + directional recoil spring |
| `CameraDirector.hpp` — `CinematicSequencer` | `addCameraKeyframe/LookAtKeyframe()`, `addLensKeyframe()`, `addEventCue()`, `evaluateAtTime()`, `evaluateAtFrame()`, `stepFrame()` | Bit-exact deterministic Catmull-Rom + SQUAD + cue sequencer |
| `CameraDirector.hpp` — `CameraDirector` | `CameraDirector(cfg)`, `setLayerOptics()`, `addCustomLayer()`, `setLayerTargetWeight()`, `setLayerPose(slot, pose, w, cut)`, `notifyCameraCut()`, `setZoomTargetMm()`, `beginRackFocus()`, `setFilmStock()`, `update(inputs)`, `buildGpuOpticsPacket()`, `currentPose/Optics/Lens/Filters/Film()` | 16-layer priority orchestrator with 8 optical rig override slots + cut history invalidation (`0` allocs!) |
| `CameraDirector.hpp` — `FixedTickCameraInterpolator` & `OrbitInputFilter` | `reset()`, `pushTickPose(pose, cut)`, `updateCurrentTickPose()`, `shiftOrigin()`, `sampleAtAlpha()`, `present(alpha, frameDtSec, cut, outAngVel)` · `OrbitInputFilter::snap/setTargets/addDeltas/step()` | Sub-tick cadence-beat jitter elimination (bit-exact `alpha >= 1`) & critically-damped HID orbit smoothing (`0` allocs!) |

---

## 7. Apple M5 Max 4K Verified Latency & VRAM Scorecard vs. UE 5.9

All telemetry below is measured directly on live **Apple M5 Max (40-core Metal 3/4 GPU)** by `CinemaCameraOpticsTest.mm` (`Test 5` & `Test 6F`, steady-state 4-frame pipelined batch after 24-frame DVFS warmup, median of 12 runs at full **`3840×2160` 4K**):

### 7.1 Complete CPU & 4K Metal GPU Scorecard

| Benchmark Metric | Workload / Configuration | OrraMetal (Apple M5 Max) | UE 5.9 Equivalent Ref | Advantage |
| --- | --- | ---: | ---: | ---: |
| **Standalone Camera Rig CPU RAM** | `sizeof(CinemaCameraRig)` (Pose + Lens + 8 Filters + Film + AF + AE) | **`672 B`** (`<= 1 KiB`) | `~32,768 B` (`ACineCamera` + PostSettings) | **`48.8×` leaner** |
| **CPU Per-Frame Hot Path** | `CameraDirector::update` + NEON `64×36` AE + `buildGpuOpticsPacket` (10K iters) | **`732 ns/frame` (`0` allocs!)** | `~25–60 µs` (`UObject` + Post blend) | **`> 34×` faster** |
| **4K Working GPU VRAM** | Private `MTLHeap` (`texGlareQuarter` + `Coc` + `Bokeh` + Wave-2 aliased `BokehHalfPyramid`/`GlareCombined`) | **`~6.39 MiB`** (`< 6.5 MiB` CI gate) | **`~160.0 MiB`** (DiaphragmDoF + Bloom/Flare) | **`25.0×` leaner** |
| **4K Full Cinema (`RG11B10F` → `RG11B10F`)** | Distortion + CA + Polygonal Anamorphic DoF + **6 Filters** (ND, GND, Pol, BPM 1/4, 81EF Gel, Blue Streak) + Halation + **Vision3 500T** + Grain + Vignette | **`0.313 ms`** (`p50`, `< 0.50 ms` CI gate!) | `~3.80–5.50 ms` | **`12–17×` faster** |
| **4K Lean Gameplay (`RG11B10F` → `RG11B10F`)** | Distortion + CA + Vision3 250D + Silver Grain + Vignette (`psoCompositeLean_`) | **`0.187 ms`** (`p50`) | `~1.40–2.10 ms` | **`7.5–11×` faster** |
| **4K Bandwidth Roofline (`RG11B10F` 32 bpp)** | `3840×2160 × 4 B` R + `4 B` W + `4 B` depth R + `1/4`-res reads (`~115 MiB/frame`) | **`~367 GB/s`** effective throughput @ `0.313 ms` | Multi-pass `> 1.1 GiB/frame` | **`~10×` less DRAM traffic** |

### 7.2 Visual Benchmark Charts (`xychart-beta`)

```mermaid
xychart-beta
    title "4K (3840x2160) Camera Optics Working GPU VRAM (MiB, Lower Is Better)"
    x-axis ["OrraMetal Private Heap", "UE 5.9 DiaphragmDoF+Bloom"]
    y-axis "Working GPU VRAM (MiB)" 0 --> 170
    bar [6.39, 160.0]
```

```mermaid
xychart-beta
    title "4K (3840x2160) Camera Optics GPU Latency on Apple M5 Max (ms, Lower Is Better)"
    x-axis ["OrraMetal 4K Lean", "OrraMetal 4K Full Cinema", "UE 5.9 4K Cine Post Ref"]
    y-axis "GPU Frame Time (ms)" 0 --> 4.5
    bar [0.187, 0.313, 4.0]
```

```mermaid
xychart-beta
    title "Standalone Cinema Camera Rig CPU Memory Footprint (KiB, Lower Is Better)"
    x-axis ["OrraMetal CinemaCameraRig", "UE 5.9 UCineCameraComponent"]
    y-axis "CPU RAM Footprint (KiB)" 0 --> 35
    bar [0.656, 32.0]
```

---

## 8. Cinematographer Look-Dev Cookbooks

### Cookbook 1: Neo-Noir 2× Scope Anamorphic on Kodak Vision3 500T (`~0.313 ms` @ 4K)
- **Lens:** `PhysicalLensState::preset(LensPresetId::Anamorphic40mmT2)` (`Super35_3Perf`, `40 mm T2.0`, `2.0×` anamorphic squeeze + `0.18` close-focus mumps, `7`-blade iris, `-0.055` barrel distortion, `V_d = 48` vintage glass CA, strong `0.75/0.55` cos⁴+cat's-eye vignette).
- **Matte Box:** `BlackProMist_1_4` (blooms neon highlights while preserving deep noir blacks) + `AnamorphicBlue` streak (`intensity = 0.35`, `angle = 0.0`, `length = 3.5`).
- **Film Stock:** `KodakVision3_500T` (`blendWeight = 1.0`, `enableHalation = 1` for crimson halation around sodium streetlamps, `gateWeaveStrength = 0.25`, `iso = 800` for organic midtone grain).

### Cookbook 2: Brian De Palma Dual-Plane Split-Diopter Tension Shot
- **Lens:** `PhysicalLensBuilder().sensor(FullFrame_36x24).focalMm(50.0f).fStop(1.4f).focusDistanceM(5.0f).build()` (far actor at `5.0 m` tack-sharp; normal foreground at `0.45 m` heavily blurred).
- **Matte Box:** `OpticalFilterSlot::makeSplitDiopter(/*diopter=*/2.0f, /*pos=*/0.0f, /*angle=*/0.0f, /*soft=*/0.05f, /*nearSide=*/-1.0f)`. Exact physics places the left-half focal plane at $1 / (1/5.0 + 2.0) = 0.4545\text{ m}$ (`45.5 cm`), rendering **both** the foreground whispering face on the left AND the approaching danger at `5.0 m` on the right simultaneously tack-sharp across a subtle `2.5 px` optical seam!

### Cookbook 3: Wet-Street Brewster Glare Cut & Golden-Hour Sky Control
- **Lens:** `PhysicalLensState::preset(LensPresetId::CookeS4_50mmT2)` (`FullFrame_36x24`, warm clean S4 rendering).
- **Matte Box:** `makeGraduatedNd(0.6f, /*horizon=*/0.10f, /*roll=*/0.0f, /*feather=*/0.18f)` (`2` stops sky pull-down) + `makePolarizer(kLensPi * 0.5f, 0.96f, 0.70f, 0.95f, 1.333f)` (cuts wet pavement Brewster glare at `90°` while keeping `makeColorGel(Wratten81EF, 0.40f)` golden skin warmth).
- **Film Stock:** `KodakVision3_250D` (`nativeIso = 250`, crisp fine daylight grain) or `FujiEterna_500T` (pastel greens and gentle `1.15` highlight rolloff).

### Cookbook 4: Classic 35mm Black-and-White Noir (`Kodak Double-X 5222`)
- **Lens:** `MasterPrime35mmT1_3` stopped to `T2.8` with `irisBlades(7, 0.0f)` for crisp 14-point streetlamp diffraction stars.
- **Film Stock:** `FilmStockState::preset(FilmStockId::KodakDoubleX_5222, 1.0f)` (`enableGrain = 1`, `grainStrength = 1.25`, `gateWeaveStrength = 0.35`). Automatically triggers `kOpticsFlagMonochromeStock` (`psoCompositeFull_`), projecting scene luminance through panchromatic `(0.26, 0.56, 0.18)` silver-halide sensitivity so output is guaranteed exact `R == G == B` with zero chroma grain!

### Cookbook 5: Surreal 720 nm Infrared Wood-Effect Dream Sequence
- **Matte Box:** `OpticalFilterSlot::makeInfraredUv(IrUvPreset::IR_720nm_Wood, /*mix=*/1.0f, /*woodGain=*/1.8f, /*skyDarken=*/0.9f, /*shift=*/0.4f)`. Chlorophyll foliage erupts into luminous white/rose while Rayleigh blue skies turn dramatic obsidian — seamlessly cross-faded in/out via `CameraDirector` `blendOpticalFilterStacks()` during dream-state transitions!

### Cookbook 6: Locked 120 Hz Gameplay (`0.187 ms` @ 4K Lean) + Seamless Cutscene Takeover
- **Gameplay Layer (`FollowSpringArm`, Priority `10`):** Disable DoF (`enableDof = false`), clear matte-box filters, use `KodakVision3_250D` with `enableHalation = 0`, `edrHeadroom = 1.0`, `outputDisplayP3 = 0`. `CameraOpticsPipeline` automatically routes to **`psoCompositeLean_`** (`0.187 ms` at 4K, skips Waves 1 & 2 completely!).
- **Cutscene Layer (`CinematicRail`, Priority `100`):** Bind Anamorphic + Black Pro-Mist + Vision3 500T + DoF via `setLayerOptics(CameraLayerKind::CinematicRail, cineOpt)`. When `in.cinematicActive` flips `true`, `CameraDirector` smoothly spring-interpolates focal length (log2), focus (diopter), aperture (stops), ND, filters, and film stock with zero pops or allocations — automatically stepping up from `Lean` → `Cinema`/`Full` PSO seamlessly!

---

## 9. Live Header-vs-Config Audit, Automated GPU Proofs & Troubleshooting Playbook

### 9.1 Live Header-vs-Config & Shader Discrepancy Audit

Line-by-line verification across all 5 Camera source files and all 3 JSON configs uncovered **11 subtle discrepancies** engineers should be aware of:

| # | File(s) & Exact Lines | Discrepancy Observed | Engineering Impact & Guidance |
| :---: | --- | --- | --- |
| **1** | `PhysicalLens.hpp:87` vs `:148` | Comment says `SensorGate (32 bytes)`, whereas `static_assert(sizeof(SensorGate) == 28u)`. | Use `sizeof(SensorGate)` (`28 B`), never assume 32 B. |
| **2** | `PhysicalLens.hpp:884` vs `:1018` | Comment says `AutofocusPuller (64 B)`, whereas `static_assert(sizeof(AutofocusPuller) == 60u)`. | Actual struct is 4 bytes leaner (`60 B`). |
| **3** | `PhysicalLens.hpp:214` vs `physical_lens_config.json:45` | C++ `PhysicalLensState::frameRateFps = 24.0f`, whereas `physical_lens_config.json` sets `"frame_rate_fps": 60.0`. | Default-constructing `PhysicalLensState{}` vs loading JSON changes `shutterSpeedSec()` (`1/48 s` vs `1/120 s`) and shifts `computeEv100()` by **`+1.322 EV`**! Always explicitly set FPS or load `PhysicalLensConfig`. |
| **4** | `OpticalFiltersAndFilm.hpp:1421` vs live `MTLHeap` (`~6.39 MiB`) | Header comment cites `~6.27 MiB @ 4K` before tile-alignment overhead of the Wave-2 aliased `texBokehHalfPyramid_` / `texGlareCombined_` slot, whereas live Apple Silicon `MTLHeap` allocation is **`~6.39 MiB`** (`25.0×` < UE 5.9 `160 MiB`). | Budget `6.5 MiB` (matching `CinemaCameraOpticsTest.mm:1280`) for 4K tile-aligned private `MTLHeap`. |
| **5** | `OpticalFiltersAndFilm.hpp:1273, 1339` vs `:1208, 1386` | `optical_filters_and_film_config.json` validates `"glare_pyramid_divisor": 4` (`[2, 8]`) into `OpticalFiltersAndFilmConfig::glarePyramidDivisor`, **but `buildCameraOpticsGpuPacket()` and `CameraOpticsPipeline::initialize()` both hardcode `/ 4u` (`1/4-res`)**. | Changing `glare_pyramid_divisor` in JSON currently has no GPU effect unless wired through `initialize()`. |
| **6** | `PhysicalLens.hpp:478` vs `OpticalFiltersAndFilm.hpp:926–931` | `longitudinal_ca_strength` is parsed from JSON and `longitudinalCaFocusShiftMm()` exists on CPU, **but `buildCameraOpticsGpuPacket()` and `CameraOptics.metal` only apply lateral CA (`caAndWeave.xy`)**. | Axial (longitudinal) bokeh color fringing (green background / magenta foreground) is CPU-computed only; keep `lateral_ca_strength` as the active GPU control. |
| **7** | `OpticalFiltersAndFilm.hpp:1010–1018` vs `CameraOptics.metal:443–462` | Post-process `cameraOpticsComposite` polarizer models horizontal surfaces (`cosI = abs(rawV.z * invLen)`) with a luminance heuristic (`specMask = luma/(luma+0.35)`) and ties sky darkening to `cos²(θ)` (`0°`) vs. glare cancellation to `sin²(θ)` (`90°`), because it has no G-buffer normal/roughness input. | For exact per-pixel tilted-surface Stokes–Mueller polarization (e.g., curved car hoods & vertical wet walls), route through `GlintPolarizedVrsEngine`'s `2 B/px` `RG8Snorm` Stokes pass (see [FrontierVisuals2030.md](../Render/FrontierVisuals2030.md#42-compact-2-channel-stokesmueller-polarized-light-transport-2-bpx-9990-glare-cut)). |
| **8** | `OpticalFiltersAndFilm.hpp:1241–1255` vs `:1451–1486` | `CameraOpticsGpuPacket` populates `CameraOpticsBlurUniforms blurSixteenth` (`1/16-res`), **but `CameraOpticsPipeline::encode()` replaced the 2-step `1/8 -> 1/16` pyramid with single-pass `cameraOpticsGlareFused`**, leaving `blurSixteenth` unused on GPU. | Harmless `64 B` stack field; no wasted GPU memory or dispatch! |
| **9** | `CameraOptics.h:74` vs `CameraOptics.metal:189–223` | Comment says `1/4-res RGBA16Float Unified Scene+SignedCoC Prefilter`, whereas the live pipeline uses **two textures**: `RG11B10Float` (`texGlareQuarter_`) + `R16Float` (`texQuarterCoc_`). | Split format enables full-rate 32-bit bilinear filtering on color and signed FP16 CoC. |
| **10** | `CameraDirector.hpp:996, 1092–1099, 1359–1371` | (a) `CameraDirector(cfg)` does not store `traumaShake.eventFalloffRadiusCm` (caller passes it to `consumeEvents()`). (b) `CameraDirector::update()` does not step `exposureMeter_` automatically — callers invoke `exposureMeter().measureGridLuminance()` + `.step()` explicitly and pass `exposureOverrideGain` to `buildGpuOpticsPacket()`. | Always pass `cfg.traumaShake.eventFalloffRadiusCm` to `consumeEvents()` and explicitly tick `exposureMeter()` when AE is active (as in Section 6.1). |
| **11** | `PhysicalLens.hpp:1236–1309` | `PhysicalLensConfig::fromConfig()` validates per-field bounds, **but does not cross-check `max_focal_mm >= min_focal_mm`, `max_focus_m >= min_focus_m`, `max_ev100 >= min_ev100`, or `high_percentile > low_percentile`**. | Runtime helpers clamp defensively (`std::max`), so crashes won't occur, but keep authored JSON pairs strictly ordered `min <= max`. |

### 9.2 Automated CPU & 4K GPU Proof Matrix (`tests/CinemaCameraOpticsTest.mm`)

| Test Suite | Verified Physical & Engineering Invariants | Hard CI Gates |
| --- | --- | --- |
| **Test 1** | Strict mirrored JSON loading (`PhysicalLens`, `OpticalFiltersAndFilm`, `CameraDirector`) + unknown-key rejection | All 3 JSON configs load cleanly; unknown keys rejected by `finishStrict()` |
| **Test 2** | All 6 sensor gates ordering, `12..600 mm` monotonic FoV + Reversed-Z finite/infinite projections, Parfocal vs. Varifocal drift, exact Gaussian focus breathing, 2× anamorphic + mumps, Brown-Conrady round-trip (`< 1e-5`), Abbe CA ordering, cat's-eye stopping down, CoC/hyperfocal (`far == +inf`, `near ~= H/2`), odd/even iris diffraction spikes (`14` vs `8`), FIZ Rack/Phase AF, Global vs. Rolling shutter | All physical equations verified within `1e-4 .. 1e-5` tolerance |
| **Test 3** | Exact ISO 2720 EV100 (`ISO ×2 = -1 EV`, `T-stop +1 = -1 EV`, `ND 0.3 = +1 EV`, `ND 0.9 = +3 EV`, `Shutter 180°->90° = +1 EV`) + NEON `64×36` AE mode ordering (`Spot > Center > Matrix`; `HistogramTrimmed` outlier rejection) + smooth temporal adaptation | Exact `±1.000 EV` within `1e-5`, exact `2.0× / 0.5×` linear gain within `1e-4` |
| **Test 4** | Malus `cos²(θ)`, Brewster `DoLP == 1.000`, Rayleigh `90° == 1.0` / `0° == 0.0`, Split-Diopter `1/s_near = 1/s_far + D`, all 9 film stocks monotonic across `[0..1000]`, zero NaN, `KodakDoubleX_5222` exact `R == G == B` & green `>` red panchromatic ordering | All 9 stocks strictly monotonic & NaN-free |
| **Test 5** | `CameraDirector` multi-layer optical blending (`35 mm T2.8 ND0 Linear` → `85 mm T1.4 ND0.6 BPM Vision3 500T`), global `operator new` hook verifying **`0` heap allocations** across 10,000 frames, CPU timing (`732 ns/frame`), `sizeof(CinemaCameraRig) <= 1024 B` (`672 B` = **`48.8×`** < UE 5.9 `32 KiB`) | **`hotAllocs == 0`**, `rigBytes <= 1024`, `cpuMemRatio >= 30.0×` |
| **Test 6A–6E** | Live GPU (`512×256` readback): Red-dominant Vision3 500T halation halo (`delta.r > 1.4*delta.g`), Polarizer `90°` Brewster glare extinction & `0°` Rayleigh sky deepening, Split-Diopter dual-plane sharpness (`leftNear > 0.75 && rightFar > 0.75` vs control `nearLeft < 0.40`), Abbe lateral CA (`edge > 0.80`, `center < 1e-3`), IR 720 nm Wood foliage/sky, GND 0.9 + 85B Gel, Double-X B&W + temporal silver-halide grain | All 7 live GPU physical image tests pass with `-Werror` Metal compile |
| **Test 6F** | Full **`3840×2160` 4K** Apple M5 Max benchmark (`RG11B10F` & `RGBA16F`, per-wave breakdown, Full vs. Lean) + private `MTLHeap` VRAM audit vs. UE 5.9 (`160 MiB`) | **`gpuHeapMiB < 6.5` (`~6.39 MiB`)**, **`gpuVramRatio >= 24×` (`25.0×`)**, **`medFullRg11 < 0.50 ms` (`0.313 ms`)** |

### 9.3 Symptom-to-Root-Cause Troubleshooting Playbook

| Symptom | Most Likely Root Cause | Concrete Fix |
| --- | --- | --- |
| **4K Frame suddenly appears ~1.3 stops darker or brighter after switching from C++ defaults to JSON** | `PhysicalLensState::frameRateFps` defaults to `24.0` in C++ vs. `60.0` in `physical_lens_config.json`, shifting shutter speed (`1/48 s` vs `1/120 s`) and EV100 by `+1.322` stops. | Sync `lens.frameRateFps` explicitly to your live render/capture cadence (or drive `exposureOverrideGain` from `AutoExposureMeter`). |
| **DoF bokeh is completely absent even at `f/1.4`** | `CameraOpticsSceneContext::enableDof` was left `false`, `dofMaxCocPx < 0.75`, or `texDepthIn` is standard-Z (`near -> 0, far -> 1`) instead of OrraMetal Reversed-Z (`near -> 1, far -> 0`). | Set `ctx.enableDof = true`, `dofMaxCocPx = 10..14`, and verify `texDepthIn` uses Reversed-Z (`near = 1.0`, `far = 0.0`). |
| **Split-Diopter leaves near side blurry or places sharp zone on wrong half** | `nearSideSign` has opposite sign (`-1.0` = left half near, `+1.0` = right half near) or `diopterPower` was set too weak for the near subject distance (`1/s_near = 1/s_far + D`). | Solve required diopter power directly: $D = 1/s_{\text{near,m}} - 1/s_{\text{far,m}}$, and verify `nearSideSign` and `splitPosition` (`[-0.75, +0.75]`). |
| **Heavy distortion (`UltraWide16mm` `k1 = -0.095`) shows black corner borders** | `cameraOpticsComposite:381, 413` intentionally masks out-of-frame distorted UVs (`!uvInFrame`) to black (`0.0h`) rather than smearing clamped edge pixels. | Slightly overscan the input HDR render target (`~3–5%`) or reduce `distortionK1` when rendering full-bleed 16 mm shots. |
| **Film halation halo looks faint or misses bright streetlamps** | Scene HDR highlights are below `halationThreshold` (default `1.10–1.30`) AFTER `linearExposureGain` scaling inside `extractGlareSample()`. | Check post-exposure linear luminance of emissive lamps (`rawHdr * linearExposureGain > halationThreshold`), or lower `film.halationThreshold` to `0.85–1.0`. |
| **Auto-Exposure pumps or flickers rapidly on sunlit doorway transitions** | `adaptSpeedDarkToBright` (`3.5`) or `adaptSpeedBrightToDark` (`1.6`) set too high, or `ExposureMeterMode::Spot` is bouncing across bright specular slivers. | Use `ExposureMeterMode::HistogramTrimmed` (`lowPercentile=0.10`, `highPercentile=0.95`) or `CenterWeighted`, and keep adaptation speeds in `[1.0, 3.5]`. |
| **4K GPU camera time exceeds `0.50 ms` on Apple M5 Max** | Input/output textures are 64-bit `RGBA16Float` instead of 32-bit `RG11B10Float`, OR unnecessary Extended Mode features (e.g., `edrHeadroom = 1.01` on an SDR target) prevented routing to `psoCompositeCinema_`/`psoCompositeLean_`. | Use `MTLPixelFormatRG11B10Float` for 4K HDR scene/display buffers when alpha is unused, and keep `edrHeadroom = 1.0f` on SDR displays so `psoCompositeLean_` (`0.187 ms`) and `psoCompositeCinema_` (`0.313 ms`) engage automatically! |
| **Camera clips through walls for 1 frame during tight alley turns** | `CameraCollisionQuery::cast` callback in `UpdateInputs::collision` was left `nullptr`, or `probeRadiusCm` is smaller than `lens.nearPlaneCm`. | Wire your physics sphere-cast/raycast into `UpdateInputs::collision` and maintain `probeRadiusCm >= 4 * nearPlaneCm` (`18 cm` vs `2 cm`). |


---

## 10. Deep Optical Physics, Color-Science Matrices, Sequencer Math & Worked Reference Tables

This reference section documents every exact matrix constant, Vogel disk coordinate, spline/quaternion equation, and worked optical table verified directly against `PhysicalLens.hpp`, `OpticalFiltersAndFilm.hpp`, `CameraDirector.hpp`, and `CameraOptics.metal`.

### 10.1 Exact 3×3 Spectral Color Conversion Gel Matrices (`buildColorGelMatrix`, `OpticalFiltersAndFilm.hpp:482–542`)

Every physical glass/polyester color-conversion gel is blended linearly from the identity matrix $\mathbf{I}_3$ toward its full-strength matrix $\mathbf{M}_{\text{preset}}$ by `str = clamp(slot.p0 * stackWeight, 0, 1)`:
$$\mathbf{M}_{\text{gel}} = (1 - s)\,\mathbf{I}_3 + s\,\mathbf{M}_{\text{preset}}, \qquad g_{\text{factor}} = \begin{cases} 2^{-\text{stopsLoss}\cdot s} & \text{if } \texttt{applyFilterFactorLoss} \\ 1.0 & \text{otherwise} \end{cases}$$
On CPU (`L1043–1050`), OrraMetal pre-fuses the photometric exposure gain into the matrix (`u.gelRow[0..2].xyz = M_gel.row[0..2] * exposureGain * g_factor`) so Wave 3 executes exposure + ND + spectral gel in **three FP16 `dot()` instructions**:

| `ColorGelPreset` | Mired / Optical Purpose | Row 0 (`R_out`) | Row 1 (`G_out`) | Row 2 (`B_out`) | Physical Stop Loss |
| --- | --- | --- | --- | --- | ---: |
| **`Wratten85B`** (`0`) | Daylight `5500 K` $\to$ Tungsten `3200 K` (`+131` mired warm amber) | `( 1.18,  0.08, -0.02)` | `( 0.03,  0.95,  0.02)` | `(-0.01,  0.04,  0.56)` | `0.67 EV` (`2/3` stop) |
| **`Wratten80A`** (`1`) | Tungsten `3200 K` $\to$ Daylight `5500 K` (`-131` mired cool blue) | `( 0.58,  0.04,  0.01)` | `( 0.02,  0.94,  0.04)` | `(-0.02,  0.07,  1.38)` | `2.00 EV` (`2` stops) |
| **`Wratten81EF`** (`2`) | Subtle golden portrait/skin warming (`+52` mired) | `( 1.10,  0.04,  0.00)` | `( 0.02,  0.97,  0.01)` | `( 0.00,  0.02,  0.78)` | `0.67 EV` (`2/3` stop) |
| **`FluorescentFL_D`** (`3`) | Suppresses `546 nm` green mercury-vapor fluorescent spike | `( 1.08,  0.02,  0.02)` | `( 0.01,  0.76,  0.02)` | `( 0.02,  0.03,  1.10)` | `1.00 EV` (`1` stop) |
| **`CC_MagentaGreen`** (`4`) | Continuous magenta (`mg > 0`) / green (`mg < 0`) CC axis (`mg ∈ [-1,1]`) | `(1+0.14mg, 0, 0)` | `(0, 1-0.28mg, 0)` | `(0, 0, 1+0.14mg)` | `0.50 * |mg| EV` |
| **`CustomTint`** (`5`) | Direct RGB linear transmission gains `(p2, p3, p4)` | `(p2, 0, 0)` | `(0, p3, 0)` | `(0, 0, p4)` | `0.00 EV` |

### 10.2 Exact 3×3 Photochemical Emulsion Crosstalk, Digital Curves & Display P3 Matrices

#### A. Emulsion Inter-Image Crosstalk Matrices (`filmStockProfile`, `OpticalFiltersAndFilm.hpp:570–722`)

Real silver-halide color negatives exhibit chemical inter-image effects (DIR couplers) where developing one dye layer inhibits adjacent layers, increasing color separation and giving each stock its signature palette:

| `FilmStockId` | Row 0 (`R_out`) | Row 1 (`G_out`) | Row 2 (`B_out`) | Signature Palette Behavior |
| --- | --- | --- | --- | --- |
| **`KodakVision3_500T`** | `( 1.06, -0.04, -0.02)` | `(-0.02,  1.04, -0.02)` | `(-0.01,  0.02,  0.99)` | Crisp warm tungsten reds + rich cyan-leaning blues |
| **`KodakVision3_250D`** | `( 1.03, -0.02, -0.01)` | `(-0.01,  1.02, -0.01)` | `(-0.01, -0.01,  1.02)` | Neutral, accurate daylight cinema negative |
| **`FujiEterna_500T`** | `( 0.98,  0.03, -0.01)` | `(-0.02,  1.04, -0.02)` | `(-0.01,  0.04,  0.97)` | Iconic Fuji pastel emerald greens & soft skin warmth |
| **`Kodachrome_64`** | `( 1.10, -0.06, -0.04)` | `(-0.02,  1.04, -0.02)` | `(-0.03, -0.02,  1.05)` | Punchy reversal slide reds, deep skies, crisp micro-contrast |
| **`Technicolor_3Strip`** | `( 1.16, -0.10, -0.06)` | `(-0.05,  1.02,  0.03)` | `(-0.06,  0.14,  0.92)` | Classic 3-strip dye-transfer crimson/teal/gold separation! |
| **`KodakDoubleX_5222`** | Monochrome (`0.26, 0.56, 0.18`) | Monochrome | Monochrome | Exact panchromatic silver-halide B&W (`R == G == B`) |

#### B. CPU Saturation-Fused Emulsion Matrix Identity (`OpticalFiltersAndFilm.hpp:1162–1166`)

Instead of applying $\mathbf{y} = \mathbf{M}\mathbf{x}$ and then computing Rec.709 luminance `l = dot(y, w)` and blending `mix(l, y, sat)` on every 4K pixel, the CPU exploits linearity of matrix multiplication:
$$\mathbf{r}_{\text{luma}} = (1 - \text{sat})\left(0.2126\,\mathbf{m}_0 + 0.7152\,\mathbf{m}_1 + 0.0722\,\mathbf{m}_2\right), \qquad \mathbf{m}_k^{\text{baked}} = \text{sat}\cdot\mathbf{m}_k + \mathbf{r}_{\text{luma}}$$
Every row of `u.filmMatRow0..2.xyz` reproduces the **exact** crosstalk + saturation transform in just 3 FP16 dot products!

#### C. Official Digital Cinema Transfer Functions & Linear Rec.709 → Display P3 Matrix (`CameraOptics.metal:109–142`)

- **ARRI Alexa 35 LogC4 (`evalArriLogC4H`, `L109–123`):**
  $$a = 2231.8263090676883,\qquad b = 0.9071358748778103,\qquad c_{\text{off}} = 0.09286412512218964$$
  $$\operatorname{LogC4}(v) = \frac{\log_2(a\max(v,0) + 64) - 6}{14}\cdot b + c_{\text{off}}, \qquad t = \operatorname{saturate}\!\left(\frac{\operatorname{LogC4}(v) - 0.09286}{0.90714}\right)$$
  $$y = \operatorname{mix}\!\left(t,\; t^2(3 - 2t),\; 0.55\right)$$
- **RED IPP2 (`evalRedIpp2H`, `L126–135`):**
  $$s = \max(v, 10^{-4})^{C_{\text{print}}}, \qquad y = 1.05\cdot\frac{s}{s + 0.55}$$
- **Linear Rec.709 $\to$ Apple Display P3 (`linearRec709ToDisplayP3H`, `L137–142`, Metal column-major constructors):**
  $$\mathbf{M}_{\text{709}\to\text{P3}} = \begin{pmatrix} 0.8225 & 0.1775 & 0.0000 \\ 0.0332 & 0.9668 & 0.0000 \\ 0.0171 & 0.0724 & 0.9105 \end{pmatrix}$$
  (Note every row sums to exact `1.0000` so D65 neutral white `(1, 1, 1)` maps identically to `(1, 1, 1)`!)

### 10.3 Exact 8-Tap Golden-Angle Vogel Disk & CPU Polygonal Iris Weights (`kCamVogelDisk8`, `OpticalFiltersAndFilm.hpp:1184–1205`)

Wave 2a (`cameraOpticsQuarterBokeh`) samples the 8 Golden-Angle Vogel disk taps below (`r_i = sqrt((i + 0.5) / 8)`, $\theta_i = i \cdot 2.39996323\text{ rad}$ wrapped to $[-\pi, +\pi]$) with zero GPU trig:

| Tap `i` | `kCamVogelDisk8[i].x` | `kCamVogelDisk8[i].y` | Radius $r_i$ (`kR8`) | Angle $\theta_i$ (`kA8`, rad) | Weight (`7-blade, curv=0.15`) | Weight (`9-blade, curv=0.65`) |
| :---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `0` | `+0.25000000` | `+0.00000000` | `0.25000000` | `+0.00000000` | `1.000` | `1.000` |
| `1` | `-0.31926552` | `+0.29252271` | `0.43301270` | `+2.39996323` | `1.000` | `1.000` |
| `2` | `+0.04885712` | `-0.55667628` | `0.55881568` | `-1.48325885` | `1.000` | `1.000` |
| `3` | `+0.40206840` | `+0.52520549` | `0.66143783` | `+0.91670438` | `1.000` | `1.000` |
| `4` | `-0.73727262` | `-0.13099212` | `0.74881897` | `-2.96651770` | `1.000` | `1.000` |
| `5` | `+0.69653283` | `-0.44976524` | `0.82915620` | `-0.56655447` | `1.000` | `1.000` |
| `6` | `-0.23262281` | `+0.86875251` | `0.89935762` | `+1.83340876` | `0.713` *(clipped by heptagon flat!)* | `0.978` |
| `7` | `-0.44261579` | `-0.85335733` | `0.96131424` | `-2.04981332` | `0.290` *(sharp polygonal facet!)* | `0.728` |

For $B \ge 3$ blades and curvature $c \in [0, 1)$, CPU `buildCameraOpticsGpuPacket()` evaluates:
$$\phi_{\text{sec}} = \frac{2\pi}{B}, \qquad \phi_{\text{loc}} = \left|\operatorname{fmod}\!\left(|\theta_i + \theta_{\text{rot}}| + \tfrac{1}{2}\phi_{\text{sec}},\; \phi_{\text{sec}}\right) - \tfrac{1}{2}\phi_{\text{sec}}\right|$$
$$R_{\text{poly}} = \frac{\cos(\tfrac{1}{2}\phi_{\text{sec}})}{\max(\cos \phi_{\text{loc}},\, 0.25)}, \qquad R_{\text{target}} = R_{\text{poly}} + (1 - R_{\text{poly}})\,c, \qquad w_i = \operatorname{clamp}\!\left(8(R_{\text{target}} - r_i) + 0.5,\; 0,\; 1\right)$$
When `irisBladeCount < 3` or `irisBladeCurvature >= 0.99`, all 8 weights equal `1.0` (pure circular bokeh).

### 10.4 `CameraDirector` & `CinematicSequencer` Mathematical Reference (`CameraDirector.hpp:115–211, 705–794`)

1. **Uniform Cubic Catmull-Rom Position Spline (`L735–738`):**
   Given four control points $(\mathbf{p}_0, \mathbf{p}_1, \mathbf{p}_2, \mathbf{p}_3)$ and segment parameter $u \in [0, 1]$:
   $$\mathbf{p}(u) = \frac{1}{2}\Big[2\mathbf{p}_1 + (-\mathbf{p}_0 + \mathbf{p}_2)u + (2\mathbf{p}_0 - 5\mathbf{p}_1 + 4\mathbf{p}_2 - \mathbf{p}_3)u^2 + (-\mathbf{p}_0 + 3\mathbf{p}_1 - 3\mathbf{p}_2 + \mathbf{p}_3)u^3\Big]$$
   Interpolates every camera keyframe position **exactly** ($\mathbf{p}(0) = \mathbf{p}_1, \mathbf{p}(1) = \mathbf{p}_2$) with $C^1$-continuous tangent velocity.

2. **Hemisphere-Aligned Shoemake Quaternion SQUAD (`L145–191, 741–774`):**
   Before computing tangents, `sampleRotationSquad()` aligns every consecutive keyframe quaternion onto the same unit-hypersphere hemisphere ($\mathbf{q}_k \cdot \mathbf{q}_{k-1} \ge 0$) so rotations never take the long 360° path. Inner control tangents use the exact Lie-algebra log/exp map on $SO(3)$:
   $$\mathbf{s}_i = \mathbf{q}_i \cdot \exp\!\left(-\frac{\log(\mathbf{q}_i^{-1}\mathbf{q}_{i+1}) + \log(\mathbf{q}_i^{-1}\mathbf{q}_{i-1})}{4}\right)$$
   $$\operatorname{SQUAD}(\mathbf{q}_1, \mathbf{q}_2, \mathbf{s}_1, \mathbf{s}_2; u) = \operatorname{slerp}\!\Big(\operatorname{slerp}(\mathbf{q}_1, \mathbf{q}_2, u),\; \operatorname{slerp}(\mathbf{s}_1, \mathbf{s}_2, u),\; 2u(1 - u)\Big)$$
   Guarantees $C^1$-smooth angular velocity across all multi-keyframe camera sweeps with zero slerp corner kinks!

3. **Deterministic 60 fps Film Capture Loop Pattern:**
   ```cpp
   // Bit-exact deterministic offline or real-time 60 fps film sequencer capture:
   auto& seq = director.sequencer();
   seq.clear();
   seq.setSequenceId(42u);
   seq.addCameraLookAtKeyframe(0.0, simd_float3{-220.f, -80.f, 155.f}, simd_float3{0.f, 0.f, 145.f});
   seq.addCameraLookAtKeyframe(2.0, simd_float3{-140.f,  60.f, 162.f}, simd_float3{0.f, 0.f, 150.f});
   seq.addLensKeyframe(0.0, CameraLens{35.f, 36.f, 2.0f, 240.f, 2.f, 100000.f});
   seq.addLensKeyframe(2.0, CameraLens{85.f, 36.f, 1.4f, 165.f, 2.f, 100000.f});
   seq.addEventCue(1.0, /*cueId=*/1001u, /*param0=*/0.5f, 0.0f);

   // Frame k scrubbed randomly OR stepped linearly produces bit-identical CameraPose!
   for (uint32_t frame = 0u; frame <= 120u; ++frame) {
       const CameraPose p = seq.stepFrame(frame, 60u, &eventBus);
       // Feed frame / 60.0 into CameraDirector::UpdateInputs{ .cinematicTimeSec = frame / 60.0, .cinematicActive = true }
   }
   ```

4. **Exact Analytical Critically-Damped Spring (`stepCriticallyDampedSpring`, `L115–127`):**
   Used uniformly across `PhysicalLensState::stepZoom`, `FollowSpringArmRig` pivot & arm recovery, `TraumaShake` recoil spring, and `CameraDirector` layer blend weights. Being the closed-form solution to $\ddot{x} + 2\omega\dot{x} + \omega^2(x - x_{\text{target}}) = 0$, it is **unconditionally stable at arbitrary `dtSec`** (even 100 ms hitch spikes!) with **zero overshoot** and exact convergence.

### 10.5 Worked Optical & Photometric Reference Tables (Exact Live Formula Values)

#### A. ISO 2720 EV100 & Linear Exposure Gain Table (`PhysicalLensState::computeEv100`, `180°` Shutter @ `24 fps` = `1/48 s`)

| Aperture (`T-Stop`) | ISO | ND Optical Density (`Stops`) | Exact `EV100` | `linearExposureMultiplier()` | Real-World Lighting Regime |
| --- | ---: | --- | ---: | ---: | --- |
| `T1.4` | `3200` | `0.0` (`0` stops) | **`+1.555`** | `0.2837` | Moonlit alley / candlelit interior |
| `T2.0` | `800` | `0.0` (`0` stops) | **`+4.585`** | `0.0347` | Night sodium streetlamps (Vision3 500T sweet spot) |
| `T2.8` | `800` | `0.0` (`0` stops) | **`+5.555`** | `0.0177` | Dim twilight / interior practicals |
| `T2.8` | `400` | `0.9` (`3` stops) | **`+9.555`** | `0.001109` | Overcast daylight exterior wide-open DoF! |
| `T2.0` | `800` | `1.8` (`6` stops) | **`+10.585`** | `0.000543` | Bright sunlit street shot wide open at `T2.0`! |
| `T8.0` | `100` | `0.0` (`0` stops) | **`+11.585`** | `0.000271` | Bright afternoon overcast / deep focus |
| `T16.0` | `100` | `0.0` (`0` stops) | **`+13.585`** | `0.0000678` | Sunny-16 direct midday sunlight |

*(Note: Switching from `24 fps` to `60 fps` at the same `180°` shutter shifts every row by exact `+\log_2(60/24) = +1.322 EV`, halving exposure ~`0.40×`!)*

#### B. Hyperfocal Distance & Depth-of-Field Limits (`FullFrame_36x24`, $c = 0.02884\text{ mm}$, Breathing = `0.0`)

| Lens (`Focal / f-Stop`) | Hyperfocal $H$ (m) | Focus `2.0 m` (`Near .. Far`) | Focus `5.0 m` (`Near .. Far`) | Focus `H` (`Near .. Far`) |
| --- | ---: | --- | --- | --- |
| **`16 mm f/2.8`** (`UltraWide16mm`) | `3.19 m` | `1.23 m .. 5.33 m` | `1.95 m .. +∞` | `1.60 m .. +∞` |
| **`35 mm f/1.4`** (`MasterPrime` class) | `30.38 m` | `1.88 m .. 2.14 m` | `4.30 m .. 5.98 m` | `15.21 m .. +∞` |
| **`50 mm f/2.0`** (`CookeS4_50mm`) | `43.39 m` | `1.91 m .. 2.09 m` | `4.49 m .. 5.64 m` | `21.72 m .. +∞` |
| **`85 mm f/1.4`** (Portrait / VRS Hero) | `179.05 m` | `1.98 m .. 2.02 m` | `4.87 m .. 5.14 m` | `89.57 m .. +∞` |
| **`135 mm f/2.8`** (`Telephoto70_200`) | `225.73 m` | `1.98 m .. 2.02 m` | `4.90 m .. 5.11 m` | `112.93 m .. +∞` |

#### C. Split-Diopter Exact Dual-Focus Pairing Chart (`splitDiopterNearFocusM`, `1/s_near = 1/s_far + D`)

| Far Subject Focus ($s_{\text{far}}$) | `+0.5 D` Near Focus | `+1.0 D` Near Focus | `+2.0 D` Near Focus | `+3.0 D` Near Focus | `+4.0 D` Near Focus |
| --- | ---: | ---: | ---: | ---: | ---: |
| **`2.0 m`** (`0.50 D`) | `1.00 m` | `0.667 m` | `0.400 m` | `0.286 m` | `0.222 m` |
| **`5.0 m`** (`0.20 D`) | `1.429 m` | `0.833 m` | **`0.455 m`** *(Test 6C!)* | `0.313 m` | `0.238 m` |
| **`10.0 m`** (`0.10 D`) | `1.667 m` | `0.909 m` | `0.476 m` | `0.323 m` | `0.244 m` |
| **`∞`** (`0.00 D`) | `2.000 m` | `1.000 m` | `0.500 m` | `0.333 m` | `0.250 m` |

### 10.6 Studio Hardware & Quality Scaling Preset Matrix

| Deployment Profile | Resolution & HDR Format | Active PSO Tier (`FC0 / FC1`) | Active Waves | Private `MTLHeap` | Est. Apple M5 Max GPU |
| --- | --- | --- | --- | ---: | ---: |
| **Action Gameplay 120 Hz (Lean)** | `3840×2160` `RG11B10F` | `psoCompositeLean_` (`0 / 0`) | Wave 3 only | `0 B` active (`~6.39 MiB` reserved) | **`0.187 ms`** |
| **Hero Gameplay / Dialogue 60 Hz (Cinema)** | `3840×2160` `RG11B10F` | `psoCompositeCinema_` (`0 / 1`) | Waves 1 + 1b + 2a → 2b + 3 | **`~6.39 MiB`** | **`0.27–0.31 ms`** |
| **Full Cinema / XDR EDR / Split-Diopter / B&W** | `3840×2160` `RG11B10F` | `psoCompositeFull_` (`1 / 1`) | Waves 1 + 1b + 2a → 2b + 3 | **`~6.39 MiB`** | **`0.313 ms`** |
| **64-Bit Linear Studio Mastering (`RGBA16F`)** | `3840×2160` `RGBA16Float` | `psoCompositeFull_` (`1 / 1`) | Waves 1 + 1b + 2a → 2b + 3 | **`~6.39 MiB`** | **`~0.42–0.49 ms`** |
| **Portable / 1080p High-FPS (`1920×1080`)** | `1920×1080` `RG11B10F` | `psoCompositeCinema_` / `Lean_` | Waves 1 + 2 + 3 | **`~1.62 MiB`** | **`< 0.11 ms`** |


---

## 11. Exact CPU Struct Byte-Offset Maps, Collision/Layer Resolution & Cross-Engine Integration Contracts

Every hot-path camera struct in OrraMetal is **trivially copyable POD** with explicit `static_assert` size caps so that full camera rigs, matte-box stacks, autofocus servos, and auto-exposure meters fit inside a handful of ARM64 cache lines (`128 B` on Apple Silicon) with **zero pointer chasing and zero heap allocations**.

### 11.1 Exact CPU Struct Byte-Offset Layouts (`PhysicalLens.hpp`, `OpticalFiltersAndFilm.hpp`, `CameraDirector.hpp`)

```text
1. SensorGate (28 bytes — PhysicalLens.hpp:89-148)
====================================================================================================
Offset  0..3   : float widthMm             (36.0 mm Full Frame)
Offset  4..7   : float heightMm            (24.0 mm Full Frame)
Offset  8..11  : float pixelPitchUm        (5.95 um)
Offset 12..15  : float baseIso             (800.0)
Offset 16..19  : float dynamicRangeStops   (15.5 stops)
Offset 20..23  : float readoutTimeMs       (8.0 ms; 0.0 for global/IMAX)
Offset 24      : SensorFormatId formatId   (uint8_t: 0..6)
Offset 25      : ShutterReadoutMode mode   (uint8_t: 0=Global, 1=RollingTopToBottom)
Offset 26..27  : uint8_t pad0, pad1

2. AutofocusPuller (60 bytes — PhysicalLens.hpp:886-1018)
====================================================================================================
Offset  0..23  : float currentDiopter, diopterVel, targetDiopter, rackStartDiopter,
                       rackElapsedSec, rackDurationSec
Offset 24..55  : float maxSpeedDioptersPerSec (4.5), maxAccelDioptersPerSec2 (36.0),
                       naturalOmega (14.0), dampingRatio (1.0), minFocusM (0.25),
                       maxFocusM (1000.0), contrastHuntPhase (0.0), contrastHuntAmp (0.015)
Offset 56      : AutofocusMode mode        (uint8_t: 0=Manual, 1=Rack, 2=PhaseAF, 3=ContrastAF)
Offset 57      : uint8_t locked            (1=locked, 0=moving/hunting)
Offset 58..59  : uint8_t pad0, pad1

3. AutoExposureMeter (48 bytes — PhysicalLens.hpp:1023-1174)
====================================================================================================
Offset  0..43  : float adaptedEv100 (8.0), targetEv100 (8.0), minEv100 (-4.0), maxEv100 (18.0),
                       adaptSpeedBrightToDark (1.6), adaptSpeedDarkToBright (3.5),
                       keyValue (0.18), exposureCompEv (0.0), lowPercentile (0.10),
                       highPercentile (0.95), spotRadiusNorm (0.12)
Offset 44      : ExposureMeterMode mode    (uint8_t: 0=Manual, 1=Spot, 2=Center, 3=Matrix, 4=Hist)
Offset 45      : uint8_t initialized       (0=cold snap on first step, 1=active temporal adapt)
Offset 46..47  : uint8_t pad0, pad1

4. OpticalFilterSlot (32 bytes) & OpticalFilterStack (264 bytes — OpticalFiltersAndFilm.hpp:90-350)
====================================================================================================
OpticalFilterSlot (32 bytes):
Offset  0      : FilterKind kind           (uint8_t: 0..8)
Offset  1      : uint8_t subtype           (Preset enum ID for Diffusion/Gel/IR/Streak)
Offset  2      : uint8_t enabled           (1=active, 0=bypassed)
Offset  3      : uint8_t flags             (bit 0: applyFilterFactorLoss for ColorGel)
Offset  4..31  : float p0, p1, p2, p3, p4, p5, p6 (7 kind-specific physical parameters)

OpticalFilterStack (264 bytes):
Offset  0..255 : OpticalFilterSlot slots[8] (8 x 32 B inline matte-box tray storage!)
Offset 256     : uint8_t count             (active slots 0..8)
Offset 257..259: uint8_t pad0, pad1, pad2
Offset 260..263: float masterBlendWeight   (global fade multiplier [0..1] for rig cross-fades)

5. FilmStockState (52 bytes — OpticalFiltersAndFilm.hpp:725-755)
====================================================================================================
Offset  0      : FilmStockId stockId       (uint8_t: 0..8)
Offset  1      : uint8_t outputDisplayP3   (0=Rec.709, 1=Apple Display P3)
Offset  2      : uint8_t enableHalation    (0/1)
Offset  3      : uint8_t enableGrain       (0/1)
Offset  4..51  : float blendWeight, grainStrength, grainScale, halationStrength, halationThreshold,
                       gateWeaveStrength, printContrastScale, saturationScale, edrHeadroom,
                       dMinOffset, midExposureShiftEv, pad0
```

#### Exact `PhysicalLensState` Field Layout (`180 bytes <= 256 B`, `PhysicalLens.hpp:164–227`)

| Byte Range | Fields | Count / Type | Subsystem |
| --- | --- | --- | --- |
| `0 .. 27` | `sensor` (`SensorGate`) | `28 B` | Sensor gate dimensions, pixel pitch, base ISO, DR, readout ms & shutter mode |
| `28 .. 51` | `focalLengthMm`, `minFocalMm`, `maxFocalMm`, `targetFocalMm`, `zoomVelMmPerSec`, `zoomOmega` | `6 × float` | Continuous `12..600 mm` zoom & critically-damped servo |
| `52 .. 67` | `focusDistanceM`, `focusBreathingStrength`, `principalPlaneSepMm`, `varifocalShiftCoeff` | `4 × float` | Gaussian focus breathing & varifocal diopter drift |
| `68 .. 75` | `nearPlaneCm`, `farPlaneCm` | `2 × float` | Reversed-Z near/far planes in cm |
| `76 .. 91` | `apertureFStop`, `opticalTransmission`, `irisBladeCurvature`, `irisRotationRad` | `4 × float` | Geometric f-stop, T-stop transmission & iris geometry |
| `92 .. 99` | `anamorphicSqueeze`, `anamorphicMumps` | `2 × float` | Front-anamorphic squeeze (`1..3×`) & close-focus mumps |
| `100 .. 119` | `distortionK1`, `distortionK2`, `distortionK3`, `distortionP1`, `distortionP2` | `5 × float` | Brown-Conrady radial + tangential distortion |
| `120 .. 131` | `abbeNumberVd`, `lateralCaStrength`, `longitudinalCaStrength` | `3 × float` | Abbe-number chromatic dispersion |
| `132 .. 143` | `naturalVignetteStrength`, `mechanicalVignetteStrength`, `exitPupilOffsetMm` | `3 × float` | $\cos^4\theta$ natural + cat's-eye exit-pupil vignetting |
| `144 .. 159` | `shutterAngleDeg`, `frameRateFps`, `iso`, `exposureBiasEv` | `4 × float` | Rotary shutter & ISO 2720 photometry |
| `160 .. 167` | `lensShiftNdcX`, `lensShiftNdcY` | `2 × float` | Sub-pixel TAA jitter / tilt-shift / optical center offset |
| `168 .. 171` | `irisBladeCount`, `zoomModel`, `useInfiniteFarPlane`, `pad0` | `4 × uint8_t` | Blade count (`0` or `5..15`), Parfocal/Varifocal, Infinite Far flag |

*(Total `PhysicalLensState` = **`172 bytes`**! Combined inside `CinemaCameraRigOptics`: `172 + 264 + 52` = **`488 bytes <= 512 B`**, and inside `CinemaCameraRig` with 16-byte SIMD alignment for `CameraPose`: **`672 bytes <= 1 KiB`** — verified verbatim by `CinemaCameraOpticsTest.mm:631–640`!)*

---

### 11.2 Deep Walkthrough: `CameraDirector::update()` Layer Resolution, Optical Inheritance & Collision Guarantees

Every call to `CameraDirector::update(const UpdateInputs& in)` (`CameraDirector.hpp:1262–1381`) executes six deterministic, allocation-free stages in strict order:

1. **Canonical Target Weight Assignment (`L1263–1266`):** Sets `targetWeight = 1.0` for `FollowSpringArm`, and `1.0` or `0.0` for `CombatLockOn` (`in.hasLockOnTarget`), `AimOverShoulder` (`in.isAiming`), and `CinematicRail` (`in.cinematicActive`). Any custom layers added via `addCustomLayer()` preserve their explicit `setLayerPose()` target weights.
2. **Per-Slot Weight Integration & Rig Evaluation (`L1269–1306`):**
   - `BlendTransitionMode::CriticallyDampedSpring`: Advances `(weight, weightVel)` toward `targetWeight` with analytical frequency `blendRate` (`omega`, default `8.0 rad/s`), clamping `weight` to `[0, 1]`.
   - `BlendTransitionMode::CubicSmoothstep`: Advances linear parameter `weight` at rate `blendRate` (`1 / durationSec`), then applies `smoothstepCubic(weight)` during blending (`L1340`).
   - **Zero-Cost Inactive Skip (`L1285`):** Any layer with `weight <= 1e-4 && targetWeight <= 1e-4` skips rig evaluation and collision raycasts completely!
3. **Stack-Only Ascending Priority Sort (`L1309–1317`):** Collects indices of all active layers with `weight > 1e-4` into a stack `std::array<uint32_t, 16>` and sorts by ascending `priority` (`P10 Follow < P20 Combat < P30 Aim < P100 Cinematic`).
4. **Hierarchical Pose & Full Optical Stack Blending (`L1319–1346`):**
   - For each layer `slot`, `resolveLayerOptics(slot)` checks `slot.opticsPoolIndex`:
     - If `>= 0` (explicitly bound via `setLayerOptics()`), loads the full `CinemaCameraRigOptics` from `layerOpticsPool_[idx]` (preserving its custom lens preset, matte-box filter stack, and film stock!) and sets `anyLayerOpticsOverride = true`.
     - If `-1` (default), inherits `baseOptics_` and syncs the simple geometric `slot.pose.lens` (`focalLengthMm`, `sensorWidthMm`, `apertureFStop`, `focusDistanceCm`, `near/far`) into `fallback.lens` via `toPhysicalLens(baseOptics_.lens)`.
   - Starting from the lowest-priority active layer `order[0]`, each higher-priority layer `order[k]` blends **both** `blendCameraPose(blended, slot.pose, w)` (linear position + hemisphere-aligned `simd_slerp` rotation) AND `blendCinemaRigOptics(blendedOptics, slotOpt, w)` (log2 focal length, diopter focus, stop-space aperture/ISO, filter stack cross-fade, film stock blend)!
5. **Motorized Zoom & Diopter Autofocus Arbitration (`L1349–1375`):**
   - If `zoomOverrideActive_` was triggered via `setZoomTargetMm()`, `baseOptics_.lens.stepZoom(in.dtSec)` steps the motorized zoom; when no explicit per-layer optical override is active, the zoomed focal length and any varifocal focus drift overwrite `blendedOptics.lens` and `blended.lens`.
   - If `autofocus_.mode != AutofocusMode::Manual`:
     - When `in.hasLockOnTarget` is true and mode is `ContinuousPhaseDetectAF` or `ContrastDetectAF`, automatically aims the FIZ focus puller at the locked enemy's chest/head (`in.lockOnTargetCm + (0, 0, 135) cm`) projected along `blended.forward()`!
     - Steps `autofocus_.step(in.dtSec)` and writes the resulting focus distance into both `blendedOptics.lens.focusDistanceM` and `blended.lens.focusDistanceCm`.
   - If `autofocus_.mode == AutofocusMode::Manual`, snaps `autofocus_` silently to `blendedOptics.lens.focusDistanceM` so switching into `RackFocus` or `PhaseDetectAF` later starts smoothly from the exact current focal plane with **zero focus jump**!
6. **Post-Blend Trauma Shake Application (`L1377–1380`):** Stores `currentOptics_ = blendedOptics`, steps `shake_.step(in.dtSec)`, and applies 6-DOF Trauma² noise + recoil spring to produce `currentPose_` — ensuring trauma shake is **never damped away or doubled by camera layer blends**!

---

### 11.3 Cross-Engine Integration Contracts Across All OrraMetal Rendering Pillars

The Cinema Camera sits at **both ends** of the OrraMetal frame graph: its projection/view/jitter matrices drive the beginning of the frame (`GpuVisibility`, `ClusteredPBR`, `CheckerboardTAA`, `GlintPolarizedVrs`), and its 3-wave `CameraOpticsPipeline` finishes the frame into the display buffer!

```mermaid
flowchart LR
    CD["CameraDirector\n(currentPose + currentOptics)"] -->|"viewMatrix() +\nreversedZProjMatrix()\n(+ lensShiftNdcX/Y TAA jitter!)"| VIS["GpuVisibility & G-Buffer\n(2-Phase Hi-Z Occlusion)"]
    CD -->|"focalMm, fStop,\nfocusCm, sensorHMm"| VRS["GlintPolarizedVrs\n(16x16 CoC VRS + MTLRateMap\n2.53x Shading Speedup!)"]
    CD -->|"Polarizer rotationDeg\n(if active in Matte Box)"| POL["GlintPolarizedVrs\n(2 B/px RG8Snorm Stokes\n99.90% Brewster Glare Cut)"]
    CD -->|"motionBlurShutterFraction()\n(shutterAngleDeg / 360)"| TSR["GtaoAndTemporalVisuals /\nCheckerboardTAA\n(Reactive Mask + Motion Blur)"]
    VIS --> HDR["Linear HDR Scene\n(RG11B10F 3840x2160)\n+ Reversed-Z Depth (R32F)"]
    VRS --> HDR
    POL --> HDR
    TSR --> HDR
    HDR -->|"Downsampled 64x36 Luma"| AE["AutoExposureMeter\n(ARM64 NEON EV100)"]
    AE -->|"linearExposureMultiplier()"| OPT["CameraOpticsPipeline\n(3-Wave 4K Compute\n0.313 ms Full / 0.187 ms Lean)"]
    HDR --> OPT
    CD -->|"512 B CameraOpticsUniforms"| OPT
    OPT --> DISP["Final Display / Apple XDR EDR\n(Rec.709 or Display P3)"]
```

#### Critical Cross-Engine Invariants (Prevent Double-Application!)

| Handoff Boundary | Contract to Enforce | What Breaks If Violated |
| --- | --- | --- |
| **`CameraOpticsPipeline` vs. `PostProcess.hpp` ACES Tonemap** | When a photochemical film stock (`Vision3 500T`, `250D`, `Double-X`, `Fuji Eterna`, `Kodachrome`, `Technicolor`, `LogC4`, `RED IPP2`) is active (`blendWeight > 0`), **bypass `PostProcess`'s ACES filmic tonemapper** — let `CameraOpticsPipeline` own the entire linear-HDR-to-display sensitometric curve! Conversely, when using `PostProcess`'s ACES pipeline, set `FilmStockId::NeutralLinear` (`blendWeight = 0`). | Double S-curve compression crushes shadows below `0.02`, clips midtone skin contrast, and ruins sensitometric calibration! |
| **`CameraOpticsPipeline` vs. `PostProcess.hpp` Bloom** | When `DiffusionGlass` (Black Pro-Mist / Glimmerglass), `StreakStarburst`, or `enableHalation` is active inside `CameraOpticsPipeline`, disable or attenuate `PostProcess`'s legacy Gaussian bloom so bright highlights don't double-halo! | Exaggerated hazy washout and wasted GPU bloom passes. |
| **`CameraOpticsPipeline` Polarizer vs. `GlintPolarizedVrsEngine` Polarizer** | Use **ONE** polarizer stage per frame! When `GlintPolarizedVrsEngine`'s per-pixel `RG8Snorm` Stokes–Mueller polarizer is active (recommended for wet streets/curved glass with exact surface normals), pass `polarizerAngleDeg` from the matte-box slot to `GlintPolarizedVrsEngine` and disable `slot.enabled = 0` inside `CameraOpticsPipeline` (or vice versa when running without Stokes buffers). | Applying both polarizers squares Malus attenuation and over-darkens 90° Rayleigh skies! |
| **TAA Sub-Pixel Jitter (`lensShiftNdcX / Y`)** | Feed `CheckerboardTAA`'s Halton jitter offsets into `PhysicalLensState::lensShiftNdcX/Y` BEFORE calling `reversedZProjMatrix()` so frustum culling (`GpuVisibility`) and G-buffer rasterization share the exact jittered projection matrix, while keeping `gateWeaveStrength` applied strictly in Wave 3 post-TAA (`cameraOpticsComposite:378`) so TAA doesn't smear mechanical gate weave out! | Applying gate weave pre-TAA causes TAA's neighborhood clamp to reject valid pixels and shimmer! |
| **Reversed-Z Depth Contract** | `PhysicalLensState::reversedZFiniteProjMatrix()` and `reversedZInfiniteProjMatrix()` both map `near -> 1.0`, `far/+∞ -> 0.0`, matching `CameraOptics.metal:47–49` (`invDepth = fma(revZ, A, B)`), `GpuVisibility`, `HiZPyramid`, and `HybridReflections`. Never bind a forward-Z depth buffer into `CameraOpticsPipeline`! | Inverted DoF (sharp background, blurred focal subject) and sky falsely treated as foreground! |

#### Final Pre-Shipping Verification Checklist for Camera & Optics Changes

1. **Compile & Execute `OrraMetal/tests/CinemaCameraOpticsTest.mm`** on Apple Silicon: confirms strict `-Werror` Metal compilation (`MTLMathModeSafe` + `MTLMathFloatingPointFunctionsFast`), all 6 CPU & 4K GPU suites passing, **`0` heap allocations** in the 10,000-frame CPU loop, **`gpuHeapMiB < 6.5` (`~6.39 MiB`, `25.0×` leaner)**, and **`medFullRg11 < 0.50 ms` (`0.313 ms`)**.
2. **Verify Static Footprint Assertions:** Never relax `static_assert(sizeof(PhysicalLensState) <= 256u)`, `static_assert(sizeof(OpticalFilterStack) == 264u)`, `static_assert(sizeof(CinemaCameraRigOptics) <= 512u)`, `static_assert(sizeof(CinemaCameraRig) <= 1024u)`, or `static_assert(sizeof(CameraOpticsUniforms) == 512u)` — keeping the GPU uniform struct aligned to exactly **4 Apple Silicon cache lines** is essential to Wave 3's `0.187–0.313 ms` 4K roofline!
3. **Verify Mirrored JSON Parity:** Every new parameter added to `PhysicalLensConfig`, `OpticalFiltersAndFilmConfig`, or `CameraDirectorConfig` must be mirrored verbatim in `Engine/Config/Camera/*.json` with explicit min/max bounds and validated by `r.finishStrict()`.


---

## 12. Inline MSL & CPU Analytical Reference Library + Optical Sign Conventions Cheat Sheet

### 12.1 Inline MSL Helper Library (`cam_optics_detail` in `CameraOptics.metal:29–184`)

Engineers extending `CameraOptics.metal` or building custom lens diagnostics, cinema scopes, or viewport overlays can reuse these exact verified FP16/FP32 Metal functions directly:

| Function (`cam_optics_detail::*`) | Exact MSL Signature | Precision & Performance Contract |
| --- | --- | --- |
| `luminanceRec709H` | `half luminanceRec709H(half3 c)` | `dot(c, half3(0.2126h, 0.7152h, 0.0722h))` — single FP16 dot3 |
| `sanitizeHdrH` | `half3 sanitizeHdrH(half3 c)` | Replaces NaN/Inf via `select(0, c, isfinite(c))` and clamps `>= 0` (guaranteed safe under `-fmetal-math-mode=safe`) |
| `reconstructInvDepthCm` | `float reconstructInvDepthCm(float revZ, float invDepthA, float invDepthB)` | `clamp(fma(clamp(revZ,0,1), A, B), 1e-7, 1.0)` — **0 GPU divisions** for both finite & infinite Reversed-Z! |
| `computeSignedCocPx` | `float computeSignedCocPx(float invDepthCm, float2 baseUv, constant CameraOpticsUniforms& u, bool splitActive, thread float& outSeamBoost)` | Evaluates signed CoC (`< 0` fg, `> 0` bg), optional rotatable split-diopter near/far smoothstep mix, and `4*m*(1-m)*splitSeamBlurPx` glass-edge blur boost |
| `applyBrownConradyDistortion` | `float2 applyBrownConradyDistortion(float2 uv, float4 d0, float4 d1)` | Aspect-corrected `k1, k2, k3` radial + `p1, p2` tangential distortion around `(0.5, 0.5)` using nested `fma()` |
| `fresnelDolpH` | `half fresnelDolpH(half cosI, half ior, half invIor2)` | Exact 1-division FP16 Fresnel Degree of Linear Polarization (`1.0` at Brewster angle $\arctan(n)$) |
| `evalHurterDriffieldH` | `half3 evalHurterDriffieldH(half3 expRgb, half3 gammaC, half dMin, half3 dSpan, half midLog2E, half toeLog2, half shoulderLog2)` | Native FP16 `log2`/`exp2` Hurter–Driffield sensitometric curve matching CPU `evaluateFilmStockCpu` bit-behavior |
| `evalArriLogC4H` | `half3 evalArriLogC4H(half3 linRgb, half headroom)` | Official ARRI Alexa 35 LogC4 curve + smooth S-roll display response + optional Apple XDR EDR extension |
| `evalRedIpp2H` | `half3 evalRedIpp2H(half3 linRgb, half contrast, half headroom)` | RED IPP2 smooth highlight rolloff `powr(c, contrast) / (s + 0.55) * 1.05` + EDR headroom |
| `linearRec709ToDisplayP3H` | `half3 linearRec709ToDisplayP3H(half3 c)` | Exact D65 white-preserving `half3x3` gamut conversion from Linear Rec.709 to Apple Display P3 |
| `pcg3dHalf` | `half3 pcg3dHalf(uint3 v)` | Single-pass 3D integer PCG hash returning `[0, 1)^3` FP16 variates for zero-tiling triangular silver-halide grain |
| `extractGlareSample` | `half3 extractGlareSample(texture2d<half, access::sample> src, sampler s, float2 uv, constant CameraOpticsBlurUniforms& b)` | Post-exposure soft-knee quadratic threshold extractor gating Diffusion/Streak (`glareThreshold`) and Halation (`halationThreshold`) independently |

### 12.2 CPU Analytical Verification Reference Functions (`OpticalFiltersAndFilm.hpp:433–867`)

Every physical optical equation executed on Apple M5 Max has an exact, dependency-free C++20 twin used by CI unit tests, authoring tools, and offline look-dev scripts:

| C++ Helper (`engine::camera::*`) | Exact Formula / Behavior | Primary Caller / Test |
| --- | --- | --- |
| `splitDiopterNearFocusM(farFocusM, diopterPower)` | `1.0 / max(1/max(farFocusM, 0.1) + max(diopterPower, 0), 1e-4)` | `buildCameraOpticsGpuPacket()` & Test 4b / 6C |
| `polarizerMalusTransmission(angleRad, efficiency)` | `(1 - eff) + eff * cos²(angleRad)` | Test 4a (`0°=1.0`, `45°=0.5`, `90°=0.0`) |
| `brewsterAngleRad(surfaceIor)` | `atan(max(surfaceIor, 1.01))` (`53.123°` for water `1.333`) | Test 4a |
| `fresnelSurfaceDolp(incidenceAngleRad, surfaceIor)` | Exact unpolarized Fresnel $(R_s - R_p) / (R_s + R_p) \equiv 1.0000$ at Brewster's angle | Test 4a |
| `rayleighSkyDolp(viewDir, sunDir)` | $\sin^2\gamma / (1 + \cos^2\gamma)$ (`1.0` at `90°`, `0.0` at `0°`) | Test 4a |
| `buildColorGelMatrix(slot)` | Blends identity toward 6 Wratten/FL-D/CC/Custom 3×3 matrices + computes `exp2(-stopsLoss * str)` | `buildCameraOpticsGpuPacket()` |
| `computeGateWeaveUv(frameIdx, strength, W, H)` | Two-tap low-pass PCG hash (`<= 0.45 px` X, `<= 0.35 px` Y) divided by `(W, H)` | `buildCameraOpticsGpuPacket()` |
| `evaluateFilmStockCpu(linearRgb, state)` | Exact CPU twin of H&D, ARRI LogC4, RED IPP2, Monochrome Double-X & EDR headroom | Test 4c (monotonicity across `[0..1000]` for all 9 stocks!) |
| `blendPhysicalLens(a, b, t)` / `blendOpticalFilterStacks(a, b, t)` / `blendFilmStockState(a, b, t)` / `blendCinemaRigOptics(a, b, t)` | Zero-alloc log2 focal, diopter focus, stop-space aperture/ISO & filter fade blending | `CameraDirector::update()` & Test 5 |

### 12.3 Master Coordinate Basis & Optical Sign Conventions Cheat Sheet

A single sign flip between world space, camera space, depth, or screen UV can silently invert DoF, GND horizon masks, rolling shutter, or split-diopter focus. Verify every caller against this table:

| Quantity | OrraMetal Exact Convention | Source of Truth |
| --- | --- | --- |
| **World Coordinate Space** | Right-handed **Z-up** (`+Z` zenith/up, `+X` forward at `yaw = 0`, `+Y` lateral), units in **centimetres (`cm`)** | `PhysicalLens.hpp:26`, `CameraDirector.hpp:26` |
| **Camera Local Basis** | **`+X` Right, `+Y` Up, `+Z` Forward** (row order of `CameraPose::viewMatrix()`, matches `GpuVisibility.hpp`) | `CameraDirector.hpp:27, 223–262` |
| **Camera Angular Velocity** | Local basis: `omega.x` = **pitch** rate (around `+X` right), `omega.y` = **yaw** rate (around `+Y` up), `omega.z` = **roll** rate | `PhysicalLens.hpp:537–540` |
| **Reversed-Z Depth Buffer** | **`nearPlaneCm -> 1.0`**, **`farPlaneCm` (or `+∞`) `-> 0.0`**; sky threshold `revZ <= 5e-4` | `PhysicalLens.hpp:333–358`, `CameraOptics.metal:47, 449` |
| **Screen UV Space (Metal)** | `uv.x = 0` Left $\to$ `1` Right; `uv.y = 0` **Top** $\to$ `1` **Bottom** (`ndc.y = 1 - 2*uv.y`) | `CameraOptics.metal:372, 444, 467` |
| **Signed Circle of Confusion** | **`< 0` Foreground** (closer than focal plane), **`0.0` Exact Focus**, **`> 0` Background** (farther than focal plane) | `PhysicalLens.hpp:377`, `CameraOptics.metal:53, 262` |
| **Split-Diopter `nearSideSign`** | **`-1.0`** = Left half (`uv.x < 0.5`) focused near; **`+1.0`** = Right half (`uv.x > 0.5`) focused near | `OpticalFiltersAndFilm.hpp:284`, `CameraOptics.metal:56–60` |
| **GND `horizonElevation`** | Positive `elev = (0.5 - uv.y)*cos(roll) + (uv.x - 0.5)*sin(roll) - horizonElev` attenuates the **upper sky half** (`uv.y < 0.5`) | `CameraOptics.metal:467–471` |
| **Polarizer Angle `p0`** | **`0 rad (0°)`** maximizes Rayleigh sky darkening (`cos²θ`); **`π/2 rad (90°)`** maximizes horizontal Brewster surface glare extinction (`sin²θ`) | `OpticalFiltersAndFilm.hpp:1010–1018`, `CinemaCameraOpticsTest.mm:843–860` |
| **Brown-Conrady `distortionK1`** | **`k1 < 0`** = Barrel distortion (wide-angle `16 mm`, anamorphic); **`k1 > 0`** = Pincushion distortion (`70–200 mm` telephoto) | `PhysicalLens.hpp:655, 672` |
| **Optical Focus Units** | `PhysicalLensState` / `AutofocusPuller` use **metres (`m`)**; `CameraLens` / `CameraPose` / `CameraOpticsUniforms` use **centimetres (`cm`)** (`1 m = 100 cm`) | `PhysicalLens.hpp:27`, `CameraDirector.hpp:51` |


### 12.4 `CameraDirector` Class Architecture (`classDiagram`) & `EventBus` Integration Reference

```mermaid
classDiagram
    class CameraDirector {
        -array~CameraLayerSlot, 16~ layers_
        -array~CinemaCameraRigOptics, 8~ layerOpticsPool_
        -FollowSpringArmRig followRig_
        -CombatLockOnRig combatRig_
        -AimOverShoulderRig aimRig_
        -TraumaShake shake_
        -CinematicSequencer sequencer_
        -CinemaCameraRigOptics baseOptics_
        -CinemaCameraRigOptics currentOptics_
        -AutofocusPuller autofocus_
        -AutoExposureMeter exposureMeter_
        +update(inputs) CameraPose
        +setLayerOptics(kind, optics) bool
        +buildGpuOpticsPacket(w, h, sun, frame, angVel, expGain) CameraOpticsGpuPacket
    }
    class CinemaCameraRig {
        +CameraPose pose
        +CinemaCameraRigOptics optics
        +AutofocusPuller autofocus
        +AutoExposureMeter exposureMeter
    }
    class CinemaCameraRigOptics {
        +PhysicalLensState lens
        +OpticalFilterStack filters
        +FilmStockState film
    }
    class PhysicalLensState {
        +SensorGate sensor
        +effectiveFocalMm() float
        +reversedZProjMatrix(aspect) float4x4
        +computeEv100(ndOd) float
        +stepZoom(dtSec) void
    }
    class OpticalFilterStack {
        +array~OpticalFilterSlot, 8~ slots
        +push(slot) bool
        +totalNeutralDensityOd() float
    }
    class FilmStockState {
        +FilmStockId stockId
        +float blendWeight
        +float halationStrength
        +float grainStrength
    }
    class CameraOpticsPipeline {
        -id~MTLHeap~ glareHeap_
        +initialize(dev, lib, w, h) bool
        +encode(cmd, pkt, hdr, depth, out) void
        +heapAllocatedBytes() size_t
    }

    CameraDirector *-- CinemaCameraRigOptics : "base + current + 8 overrides"
    CinemaCameraRig *-- CinemaCameraRigOptics : "672 B total"
    CinemaCameraRigOptics *-- PhysicalLensState : "172 B"
    CinemaCameraRigOptics *-- OpticalFilterStack : "264 B"
    CinemaCameraRigOptics *-- FilmStockState : "52 B"
    CameraDirector ..> CameraOpticsPipeline : "emits 512 B CameraOpticsUniforms"
```

#### `EventBus` Producer & Consumer Contracts (`CameraDirector.hpp:36–44, 502–531, 657–686`)

| Event Type | Direction | Ring Cap / Trigger | Exact Formula / Fields Mapped |
| --- | --- | --- | --- |
| **`CinematicCueEvent`** | **Produced** by `CinematicSequencer::stepFrame()` | `kRingCapacity = 128`; fired whenever `cue.timeSec ∈ (prevTime, currTime]` | `sequenceId`, `cueId`, `frameIndex`, `param0`, `param1`, `timeSec` (timestamped in `SimTimeNs = currTime * 1e9`) |
| **`events::CombatImpactEvent`** | **Consumed** by `TraumaShake::consumeEvents()` | Drained via `EventCursor<CombatImpactEvent>` each tick | `att = saturate(1 - dist / falloffRadiusCm)`; `e = clamp(energyJ / 400, 0.05, 1.0)`; `p = parried ? 0.65 : 1.0`; adds `0.55 * e * att * p` trauma + `(+0.12 * e * att, 0, 0)` pitch recoil velocity! |
| **`events::MemberDetachedEvent`** | **Consumed** by `TraumaShake::consumeEvents()` | Drained via `EventCursor<MemberDetachedEvent>` each tick | `att = saturate(1 - dist / falloffRadiusCm)`; `m = clamp(massKg / 120, 0.1, 1.0)`; adds `0.70 * m * att` trauma |

#### `TraumaShake` Decay Timing Quick Reference (`expDecayRate = 2.4`, `linearDecayRate = 0.35`)

Because `TraumaShake::step(dt)` combines exponential decay ($\tau \cdot e^{-2.4 \Delta t}$) with a linear tail subtraction ($-0.35 \Delta t$), shake energy ($I = \tau^2$) drops sharply out of the impact punch and settles cleanly to **exact `0.0000`** with zero asymptotic lingering:

| Initial Trauma $\tau_0$ | Initial Shake $\tau_0^2$ | Remaining $\tau$ at `0.15 s` | Remaining $\tau^2$ at `0.15 s` | Time to Exact Zero (`tau == 0.0`) | Typical Gameplay Event |
| ---: | ---: | ---: | ---: | ---: | --- |
| `0.25` | `0.0625` | `0.129` | `0.0166` | **`~0.39 s`** | Light sword parry (`parryScale = 0.65`) |
| `0.55` | `0.3025` | `0.338` | `0.1144` | **`~0.64 s`** | Heavy unparried melee blow (`400 J` close range) |
| `0.70` | `0.4900` | `0.443` | `0.1960` | **`~0.73 s`** | Heavy structural collapse / `MemberDetachedEvent` (`120 kg`) |
| `1.00` (clamped max) | `1.0000` | `0.652` | `0.4254` | **`~0.88 s`** | Stacked explosion + critical blow (never exceeds `2.6°` pitch / `6.5 cm` translate!) |

#### Quick Copy-Paste C++ Snippets for Common Director Transitions

```cpp
// 1. Trigger a 0.65 s C2 quintic rack focus from foreground subject (0.85 m) to rival (6.2 m)
director.beginRackFocus(0.85f, 6.2f, 0.65f);

// 2. Smoothly zoom a 24-70 mm Parfocal cinema lens from 28 mm to 65 mm at omega = 8 rad/s
director.physicalLens() = PhysicalLensState::preset(LensPresetId::ParfocalZoom24_70T2_8);
director.physicalLens().setFocalLengthMm(28.0f, false);
director.physicalLens().zoomOmega = 8.0f;
director.setZoomTargetMm(65.0f);

// 3. Register a custom high-priority Death/Execution Cam (Priority 80) with Kodak Double-X B&W
const uint32_t execSlot = director.addCustomLayer(80, BlendTransitionMode::CubicSmoothstep, 4.0f);
CinemaCameraRigOptics bwOpt{};
bwOpt.lens = PhysicalLensState::preset(LensPresetId::MasterPrime35mmT1_3);
bwOpt.film = FilmStockState::preset(FilmStockId::KodakDoubleX_5222, 1.0f);
director.setLayerOptics(execSlot, bwOpt);
director.setLayerPose(execSlot, CameraPose::lookAt(eyeCm, targetCm), /*targetWeight=*/1.0f);
```
