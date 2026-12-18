# 4-Pillar Camera & Lighting Automation Engines and Unified 12-Domain `UniversalAutomationDirector`

> **Domains:** `OrraMetal/Engine/Camera/TracksAndFollow/` · `OrraMetal/Engine/Render/Lighting/TracksAndAutomation/` · `OrraMetal/Engine/Core/Automation/`  
> **Namespaces:** `engine::camera::tracks` · `engine::render::lighting::tracks` · `engine::core::automation`  
> **Mirrored Source Files:**
> - [`Engine/Camera/TracksAndFollow/CameraTrackAutomation.h`](../../Camera/TracksAndFollow/CameraTrackAutomation.h) & [`CameraTrackAutomation.hpp`](../../Camera/TracksAndFollow/CameraTrackAutomation.hpp)
> - [`Engine/Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.h`](../../Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.h) & [`LightingTrackAndAutomation.hpp`](../../Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.hpp)
> - [`Engine/Core/Automation/UniversalAutomationDirector.h`](../../Core/Automation/UniversalAutomationDirector.h) & [`UniversalAutomationDirector.hpp`](../../Core/Automation/UniversalAutomationDirector.hpp)
> - [`Engine/API/OrraEngine.hpp`](../../API/OrraEngine.hpp) (strictly opt-in lazy `std::unique_ptr` ownership) · [`Engine/Core/ConfigBootstrap.hpp`](../../Core/ConfigBootstrap.hpp) (schema trait registration)
> - [`Engine/Render/Lighting/AreaIesGoboLights.h`](../../Render/Lighting/AreaIesGoboLights.h) (`AreaLightGpu` 128 B ABI) · [`Engine/Core/PhysicalFieldBus.h`](../../Core/PhysicalFieldBus.h) (`SpectralIlluminantSample` 32 B ABI)
>
> **Mirrored JSON Configs (`schema_version = 1`, strict fail-loudly validation):**
> - [`Engine/Config/Camera/TracksAndFollow/camera_track_automation_config.json`](../../Config/Camera/TracksAndFollow/camera_track_automation_config.json) (Registry Key: `"Camera/TracksAndFollow/CameraTrackAutomation"`, `43` leaf keys)
> - [`Engine/Config/Render/Lighting/TracksAndAutomation/lighting_track_and_automation_config.json`](../../Config/Render/Lighting/TracksAndAutomation/lighting_track_and_automation_config.json) (Registry Key: `"Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation"`, `63` leaf keys)
> - [`Engine/Config/Core/Automation/universal_automation_director_config.json`](../../Config/Core/Automation/universal_automation_director_config.json) (Registry Key: `"Core/Automation/UniversalAutomationDirector"`, `57` leaf keys)
>
> **Verification Suites (`36` combined suites, `0` steady-state heap allocations, `0 NaN/Inf`):**
> - [`OrraMetal/tests/CameraTrackAutomationTest.mm`](../../../tests/CameraTrackAutomationTest.mm) (`14` suites, `1,000`-frame zero-alloc stress)
> - [`OrraMetal/tests/LightingTrackAndAutomationTest.mm`](../../../tests/LightingTrackAndAutomationTest.mm) (`8` suites incl. Batch 5 blind adversarial regressions, `2,000`-frame zero-alloc stress)
> - [`OrraMetal/tests/UniversalAutomationDirectorTest.mm`](../../../tests/UniversalAutomationDirectorTest.mm) (`14` suites incl. Batch 6 16-regression hardening suite, `500`-frame zero-alloc stress)
>
> **Companion Manuals:**
> - [TracksSmartFollowAndOneShotDirector.md](../Camera/TracksSmartFollowAndOneShotDirector.md) — `CameraSplineTrack` (5-point Gauss-Legendre arc-length splines), `CameraTrackCart`, `OneShotCutsceneDirector`
> - [CinemaCameraOpticsAndFilm.md](../Camera/CinemaCameraOpticsAndFilm.md) — `PhysicalLensState`, `CameraDirector`, ISO 2720 EV100 photometry
> - [CinemaFrontierLensSensorPrintAndRigs.md](../Camera/CinemaFrontierLensSensorPrintAndRigs.md) — `cinema_frontier::ScheimpflugFocusPlane` & cinema rig optics
> - [LightStudioAndPhysicalSky.md](../Render/LightStudioAndPhysicalSky.md) — `LightStudio`, `AreaIesGoboLightSystem`, Planckian CCT/Duv, gaffer flags & bounce cards
> - [StageCraftGafferHazeAndCornealOptics.md](../Render/StageCraftGafferHazeAndCornealOptics.md) — virtual production LED stages, gaffer rigs, catchlights
> - [FrameSyncRingPacerAndEngineFrameRenderer.md](../Render/FrameSyncRingPacerAndEngineFrameRenderer.md) — `FramePacer`, `EngineFrameRenderer`, TAA/ReSTIR history sync
> - [EffectsEventBusAndScheduling.md](EffectsEventBusAndScheduling.md) — lock-free `EventBus` ring transport & deterministic scheduling
> - [ConfigAndOverrideManual.md](ConfigAndOverrideManual.md) — `ConfigRegistry`, strict schema parsing & typed `ConfigErrorCode` semantics
> - [UnitsConfigBootstrapAndStudioFacades.md](../API/UnitsConfigBootstrapAndStudioFacades.md) — `OrraEngine` lazy facade wiring & world-space units

---

## Table of Contents

1. [Executive Overview & Why 4-Pillar + Universal Show-Control Exists](#1-executive-overview--why-4-pillar--universal-show-control-exists)
2. [Architecture, Synergy & State Machine Diagrams](#2-architecture-synergy--state-machine-diagrams)
   - [2.1 Decision Tree: Standalone Engines vs. Unified 12-Domain Director](#21-decision-tree-standalone-engines-vs-unified-12-domain-director)
   - [2.2 End-to-End 4-Pillar Pipeline, Predictive Horizon, Safety Governor & 12 Domain Ports](#22-end-to-end-4-pillar-pipeline-predictive-horizon-safety-governor--12-domain-ports)
   - [2.3 Closed-Loop Blast Synergy Across Camera, Lighting, Audio, Haptics, AI & Ragdoll](#23-closed-loop-blast-synergy-across-camera-lighting-audio-haptics-ai--ragdoll)
   - [2.4 Continuous Subject AF (`AfTrackingState`) & Preston FIZ Focus Servo State Machine](#24-continuous-subject-af-aftrackingstate--preston-fiz-focus-servo-state-machine)
   - [2.5 DMX-512 Cue Stack, Preemption, Auto-Follow & Blackout State Machine](#25-dmx-512-cue-stack-preemption-auto-follow--blackout-state-machine)
   - [2.6 Cross-Engine Class Composition & Zero-Copy Data Contracts](#26-cross-engine-class-composition--zero-copy-data-contracts)
3. [`CameraTrackAutomation`: 4-Pillar Cinema Camera Parameter & Focus Suite](#3-cameratrackautomation-4-pillar-cinema-camera-parameter--focus-suite)
   - [3.1 Unified 21-Parameter Catalog & Perceptual Blending Laws](#31-unified-21-parameter-catalog--perceptual-blending-laws)
   - [3.2 Diopter-Linear Focus Pulls, LogStops & Multi-Driver Curves/Modulators](#32-diopter-linear-focus-pulls-logstops--multi-driver-curvesmodulators)
   - [3.3 Preston / Cmotion Physical Focus Motor Servo & Breathing Compensation](#33-preston--cmotion-physical-focus-motor-servo--breathing-compensation)
   - [3.4 Occlusion-Safe Continuous AF, Dual-Subject Split-Focus & Auto 3-Point Scheimpflug](#34-occlusion-safe-continuous-af-dual-subject-split-focus--auto-3-point-scheimpflug)
   - [3.5 Dolly-Zoom Vertigo Solver & EV-Locked Constant-Exposure Coupling](#35-dolly-zoom-vertigo-solver--ev-locked-constant-exposure-coupling)
   - [3.6 4-Pillar Blending, Bidirectional Cue Bus & Track Cart Composition](#36-4-pillar-blending-bidirectional-cue-bus--track-cart-composition)
4. [`LightingTrackAndAutomation`: Soundstage Tracking, Photometrics & DMX-512 Show Control](#4-lightingtrackandautomation-soundstage-tracking-photometrics--dmx-512-show-control)
   - [4.1 All 12 Spatial Lighting Rigs, 4 Gaffer Modifiers & 2-Pass Kinematics](#41-all-12-spatial-lighting-rigs-4-gaffer-modifiers--2-pass-kinematics)
   - [4.2 Discrete-Time Moving-Head Yoke Servo & Shortest-Arc Multi-Turn Pan Wrap](#42-discrete-time-moving-head-yoke-servo--shortest-arc-multi-turn-pan-wrap)
   - [4.3 Lamp Emitter Technologies & Tungsten Dim-to-Warm Thermal Filament Lag](#43-lamp-emitter-technologies--tungsten-dim-to-warm-thermal-filament-lag)
   - [4.4 Calibrated 12-Gel Rosco/Lee Cinema Library & Log-Transmission Crossfade](#44-calibrated-12-gel-roscolee-cinema-library--log-transmission-crossfade)
   - [4.5 Inverse-Square Constant-Illuminance Lock & 4:1 Key-to-Fill Ratio Lock](#45-inverse-square-constant-illuminance-lock--41-key-to-fill-ratio-lock)
   - [4.6 DMX-512 Cue Stack, Submasters, Preemption & 7 Practical Fixture Modulators](#46-dmx-512-cue-stack-submasters-preemption--7-practical-fixture-modulators)
   - [4.7 26 Automated Lighting Parameters & Direct 128-Byte `AreaLightGpuRecord` Packing](#47-26-automated-lighting-parameters--direct-128-byte-arealightgpurecord-packing)
5. [`UniversalAutomationDirector`: Unified 12-Domain Show-Control Fabric](#5-universalautomationdirector-unified-12-domain-show-control-fabric)
   - [5.1 All 12 Opt-In Typed Domains & Complete 98-Parameter Catalog](#51-all-12-opt-in-typed-domains--complete-98-parameter-catalog)
   - [5.2 Sample-Accurate 0-Drift `MusicalBeatBarClock` & Quantized `MasterCue` Desk](#52-sample-accurate-0-drift-musicalbeatbarclock--quantized-mastercue-desk)
   - [5.3 Signal Conditioners, Built-In Physical Couplings & Sidechain Ducking](#53-signal-conditioners-built-in-physical-couplings--sidechain-ducking)
   - [5.4 Closed-Loop Goal Seekers (Middle-Gray PID, Silhouette Contrast, Attention AF, Budget Governor)](#54-closed-loop-goal-seekers-middle-gray-pid-silhouette-contrast-attention-af-budget-governor)
   - [5.5 2.0 s Predictive Look-Ahead Horizon & Single-Frame Temporal Cut Flush](#55-20-s-predictive-look-ahead-horizon--single-frame-temporal-cut-flush)
   - [5.6 Non-Bypassable Final-Stage Safety & Accessibility Governor (ITU-R BT.1702 / WCAG 2.3.1)](#56-non-bypassable-final-stage-safety--accessibility-governor-itu-r-bt1702--wcag-231)
   - [5.7 Domain 12: GGPO Rollback, 624 B Persistence Delta, Remote Desk, VM Bridge, Take-Capture & A/B Harness](#57-domain-12-ggpo-rollback-624-b-persistence-delta-remote-desk-vm-bridge-take-capture--ab-harness)
6. [Complete Mirrored JSON Configuration Reference Tables](#6-complete-mirrored-json-configuration-reference-tables)
   - [6.1 `camera_track_automation_config.json` (`"Camera/TracksAndFollow/CameraTrackAutomation"`)](#61-camera_track_automation_configjson-cameratracksandfollowcameratrackautomation)
   - [6.2 `lighting_track_and_automation_config.json` (`"Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation"`)](#62-lighting_track_and_automation_configjson-renderlightingtracksandautomationlightingtrackandautomation)
   - [6.3 `universal_automation_director_config.json` (`"Core/Automation/UniversalAutomationDirector"`)](#63-universal_automation_director_configjson-coreautomationuniversalautomationdirector)
   - [6.4 Fail-Loudly Override Rules & `ConfigErrorCode` Contract](#64-fail-loudly-override-rules--configerrorcode-contract)
7. [Copy-Pasteable C++20 Production Cookbooks](#7-copy-pasteable-c20-production-cookbooks)
   - [7.1 Recipe A: Cinematic Dolly-Zoom + Preston Split-Focus + Moving-Head Key-to-Fill Lock](#71-recipe-a-cinematic-dolly-zoom--preston-split-focus--moving-head-key-to-fill-lock)
   - [7.2 Recipe B: Bar-Quantized Boss Phase 2 `MasterCue` Across All 12 Domains](#72-recipe-b-bar-quantized-boss-phase-2-mastercue-across-all-12-domains)
   - [7.3 Recipe C: Closed-Loop Explosion Blast Reaction Across Camera, Lighting, Audio, Haptics & AI](#73-recipe-c-closed-loop-explosion-blast-reaction-across-camera-lighting-audio-haptics--ai)
   - [7.4 Recipe D: Safety-Governed Take-Capture, GGPO Rollback & 624 B Persistence Delta](#74-recipe-d-safety-governed-take-capture-ggpo-rollback--624-b-persistence-delta)
   - [7.5 Lazy Opt-In Activation via `OrraEngine`](#75-lazy-opt-in-activation-via-orraengine)
8. [Memory Footprint, Zero-Alloc Guarantees, Live Apple M5 Max Verification Scorecard & Troubleshooting](#8-memory-footprint-zero-alloc-guarantees-live-apple-m5-max-verification-scorecard--troubleshooting)

---

## 1. Executive Overview & Why 4-Pillar + Universal Show-Control Exists

Modern real-time cinematography, stage lighting, acoustics, physiology, streaming, and gameplay fail when each department maintains ad-hoc, single-axis scripting curves. A cutscene spline that ignores live combat blasts feels dead; a lighting cue that pops across a hard camera cut corrupts TAA and ReSTIR radiance history; an uncoordinated strobe or FOV warp violates photosensitive epilepsy and motion-sickness limits; and per-frame string lookups or heap allocations cause `120 Hz` frame-time spikes.

OrraMetal solves this with **three composable, strictly opt-in, pure C++20 automation engines** built on one shared **Four-Pillar Automation Model**:

| Pillar | What Drives It | Canonical Authoring Primitives | Typical Production Responsibility |
| :--- | :--- | :--- | :--- |
| **1. Location-Based** | World position (`cm`, right-handed Z-up), track arc length `s`, normalized spline progress `u`, landmark proximity (`m`), camera altitude (`cm`) | 5 feathered 3D SDF shapes (`Sphere`, `Box` OBB, `Capsule`, `SplineCorridor`, `AltitudeBand`), `CameraSplineTrack` 5-pt Gauss-Legendre curves, `LandmarkDesc` | Interior↔exterior WB/CCT shift, corridor volumetric haze, altitude ND ramp, vista pullback focal opening, overhead truss cart projection |
| **2. Event / Trigger-Based** | Discrete state transitions & integer FNV-1a signals | Zone enter/exit (with hysteresis), forward/reverse track markers, named events, bidirectional cue bus, Schmitt threshold crossings, conflict policies (`Interrupt`, `Queue`, `BlendAdditive`, `IgnoreIfActive`) | Dialogue rack-focus pulls, boss phase `MasterCue` launch, hit-stop injection, blackout/gel shift, searchlight lock-on, one-shot collapse triggers |
| **3. Temporal / Time-Based** | Multi-clock deterministic time | Shot timeline (`Playing`/`Paused`/`Stopped`/`Reversed`, `timeScale`, scrubbing), 24 h diurnal `WorldTimeOfDayHours`, trigger local age, sample-accurate `MusicalBeatBarClock` (`48 kHz` BPM/bar/subdivision), LFOs & extrapolation (`Clamp`/`Loop`/`PingPong`) | Bar-quantized lighting/music drops, golden-hour CCT curves, beat-locked Dutch roll or gobo spins, bit-exact timeline scrub parity |
| **4. Effect-Based** | Live continuous physical, acoustic, physiological & performance telemetry | Transfer curves (`Linear`, `Smoothstep`, `Power`, `Log`, `ThresholdKnee`), asymmetric attack/release envelopes, spring recoil / critically-damped springs, 1D Kalman filters, Schmitt gates, quantization, sidechain ducking, closed-loop Goal Seekers | Blast overpressure trauma/pendulum/brownout/haptics fan-out, speech RMS ducking music & boosting eye catchlights, pupillary light reflex, 18% middle-gray PID, GPU frame-budget VRS/LOD governor |

### Clean Composition & Strict `0 B` Opt-In Overhead

Each engine operates independently or composes cleanly with the others, with **zero mandatory overhead**:

| Engine | Primary Header | Parameters / Rigs | Specialized Solvers | `0 B` Opt-In Guarantee | Steady-State Heap Allocs |
| :--- | :--- | :--- | :--- | :--- | :---: |
| **`CameraTrackAutomationEngine`** | [`CameraTrackAutomation.hpp`](../../Camera/TracksAndFollow/CameraTrackAutomation.hpp) | `21` `CameraParamId` channels | Diopter-linear focus, `PrestonFocusServo` (vel/accel/backlash + breathing), Occlusion-Safe Continuous AF, Dual-Subject Split-Focus, 3-Point Auto-Scheimpflug, Dolly-Zoom Vertigo, ISO 2720 EV-Lock | `OrraEngine::cameraTrackAutomation_` is `nullptr` (`0 B`) until `enableCameraTrackAutomation()`; `setEnabled(false)` short-circuits all 4 pillars to unmodified `baseParams_` | **`0`** (`1,000` frames verified) |
| **`LightingTrackAndAutomationEngine`** | [`LightingTrackAndAutomation.hpp`](../../Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.hpp) | `26` `LightingParamId` channels × `N` rigs (`12` `LightingRigKind`) | 12 spatial/follow/pendulum/gaffer rigs, discrete-time `MovingHeadYokeServo`, Tungsten dim-to-warm filament lag, 12 Rosco/Lee gels, Inverse-Square Constant-Lux, 4:1 Key-to-Fill lock, DMX-512 cue stack, 7 practical modulators, 128 B `AreaLightGpuRecord` packing | `OrraEngine::lightingTrackAutomation_` is `nullptr` (`0 B`) until `enableLightingTrackAutomation()` | **`0`** (`2,000` frames verified) |
| **`UniversalAutomationDirector`** | [`UniversalAutomationDirector.hpp`](../../Core/Automation/UniversalAutomationDirector.hpp) | `98` `AutomationParamId` channels across `12` typed `AutomationDomain` ports | Sample-accurate `MusicalBeatBarClock`, 6-stage `SignalConditioner`, `SidechainDucker`, 4 closed-loop Goal Seekers, 2.0 s Predictive Horizon + single-frame TAA/ReSTIR/NRC cut flush, Non-Bypassable ITU-R BT.1702 / WCAG 2.3.1 Safety Governor, GGPO Rollback (FNV-64), 624 B Persistence Delta, Remote Desk, Sandboxed VM Bridge, Take-Capture, `OrraDag` A/B | `OrraEngine::universalAutomation_` is `nullptr` (`0 B`) until `enableUniversalAutomation()`; `initialize(cfg)` with `cfg.enabled == false` yields `allocatedBytes() == 0u` & `0` allocs; unbound domains in `boundDomainMask_` skip packing & sink dispatch | **`0`** (`500` frames verified) |

**Coordinate & Unit Contract (All 3 Engines):** Right-handed Z-up (`+X` forward, `+Y` left, `+Z` up). World positions, spline lengths, and volume dimensions use centimetres (`cm`), except optical focus/subject distances and prefetch radii which use metres (`m`), focal length/sensor/CoC in millimetres (`mm`), photometric outputs in SI lumens (`lm`), candela (`cd`), lux (`lx`), and nits (`cd/m²`), and colour temperature in Kelvin (`K`) plus CIE 1960 $\Delta_{uv}$.

---

## 2. Architecture, Synergy & State Machine Diagrams

### 2.1 Decision Tree: Standalone Engines vs. Unified 12-Domain Director

```mermaid
flowchart TD
    Start["Automation or Tracking Requirement"] --> Q1{"Only Cinema Camera Optics, Focus Servo, or Dolly-Zoom?"}
    Q1 -- "Yes" --> CamOnly["Use standalone CameraTrackAutomationEngine\n21 params, Preston FIZ, Split-Focus, Scheimpflug, EV-Lock"]
    Q1 -- "No" --> Q2{"Only Soundstage Lights, Moving Heads, Gels, or DMX-512?"}
    Q2 -- "Yes" --> LightOnly["Use standalone LightingTrackAndAutomationEngine\n12 rigs, Yoke Servo, Tungsten lag, 12 gels, 128 B AreaLightGpuRecord"]
    Q2 -- "No" --> Q3{"Need Camera + Lighting Sync Only, No Cross-Engine Domains?"}
    Q3 -- "Yes" --> Pair["Compose CameraTrackAutomationEngine + LightingTrackAndAutomationEngine\nBridge via EventBus AutomationCueEvent / LightingCueEvent"]
    Q3 -- "No" --> Q4{"Need Multi-Domain Show Control, Safety Governor, GGPO Rollback, or Prefetch?"}
    Q4 -- "Yes" --> Uni["Use UniversalAutomationDirector\n98 params, 12 opt-in typed ports, MasterCue, BT.1702 Safety"]
    Uni --> Q5{"Also Need Hardware Focus Barrel, Scheimpflug, or 128 B GPU Light Packing?"}
    Q5 -- "Yes" --> Hybrid["Bind Domain1ChoreographyOutput sink into\nCameraTrackAutomationEngine + LightingTrackAndAutomationEngine"]
    Q5 -- "No" --> PortsOnly["Consume Domain1..Domain12 typed outputs directly"]
```

### 2.2 End-to-End 4-Pillar Pipeline, Predictive Horizon, Safety Governor & 12 Domain Ports

```mermaid
flowchart LR
    subgraph Pillars["Four Composable Automation Pillars + Control Layers"]
        P1["Pillar 1: Location\n5 SDF Shapes + Landmarks"]
        P2["Pillar 2: Event / Trigger\nMarkers, Zones, Schmitt, Events"]
        P3["Pillar 3: Temporal\nShot, 24h ToD, 48kHz Beat/Bar, LFO"]
        P4["Pillar 4: Effect\nConditioners, Blast Fan-Out, Pupil, Ducking"]
        GS["4 Closed-Loop Goal Seekers\n18% PID, 3.5:1 Contrast, AF, Budget"]
        MC["MasterCue Desk + Remote + VM + A/B\nQuantized Bar/Beat + Pre-Roll"]
    end

    subgraph Core["Deterministic Zero-Alloc Resolution"]
        BS["Unified Blend Stack\nstd::sort by param, priority, orderKey\nDiopter / LogStops / Linear"]
        PH["2.0s Predictive Look-Ahead Horizon\npredictHorizon -> Chunk, PSO, Cut Flush, Pacer"]
        SG["NON-BYPASSABLE Safety Governor\nBT.1702 / WCAG <= 3 flash/s\nReduced-Motion, SPL <= 98dB, CVD"]
        CH["FNV-64 Rollback Checksum\n& Zero-Alloc Take Frame"]
    end

    subgraph Ports["12 Opt-In Typed Domain Ports (Gated by boundDomainMask_)"]
        D14["D1 Choreography · D2 VP/Optics\nD3 Wave/GI/Sky · D4 Stream/LOD/Pacer"]
        D58["D5 5-Sense AI · D6 Bio/FACS/Pupil\nD7 Combat/HitStop · D8 Ocean/EM/Grid"]
        D912["D9 RT Audio/Music · D10 Decay/Sensor\nD11 Haptics/Safety · D12 Rollback/Remote/AB"]
    end

    P1 & P2 & P3 & P4 & GS & MC --> BS
    MC --> PH
    PH -. "cutFlushThisFrame_ (1 frame)" .-> BS
    BS --> SG --> CH
    CH --> D14 & D58 & D912
    PH -. "Prefetch / PSO / Pacer" .-> D14
```

### 2.3 Closed-Loop Blast Synergy Across Camera, Lighting, Audio, Haptics, AI & Ragdoll

```mermaid
sequenceDiagram
    participant Phys as "Explosion / PhysicalFieldBus"
    participant UAD as "UniversalAutomationDirector"
    participant Safe as "Safety Governor (Step 14)"
    participant Cam as "Domain 1 / CameraTrackAutomation"
    participant Lgt as "Domain 1 & 8 / LightingTrackAndAutomation"
    participant Aud as "Domain 9 / RT Audio & Music"
    participant Hap as "Domain 11 / Haptics & Triggers"
    participant AI as "Domain 5 & 6 / AI Senses & Ragdoll"

    Phys->>UAD: DirectorFrameInput.effects.blastOverpressurePa = 12000 Pa
    Note over UAD: Built-in Blast Fan-Out computes b = clamp01((P - 500) / (15000 - 500)) = 0.793
    UAD->>UAD: Push 14 priority-85 contributions + Sidechain Duckers + Resolve Blend Stack
    UAD->>Safe: applyFinalSafetyGovernor() [Strobe<=3Hz, Flash Pair Limit, Motion Clamp, SPL<=98dB]
    Safe-->>UAD: Clamped safe resolvedParams_[0..97]

    par "Domain 1 Camera Reaction"
        UAD->>Cam: cameraHandheldTrauma01 (+recoil) + focus/exposure update
    and "Domain 1 & 8 Lighting Brownout & Swing"
        UAD->>Lgt: lightingPendulumImpulse, keyDimmer dip, powerGridVoltage01 sag, emArcDischarge01
        Note over Lgt: Tungsten filament lags cool (tau=0.28s -> 2200K warm sag) & Lantern pendulum swings
    and "Domain 9 Audio SPL & Duck"
        UAD->>Aud: audioMasterPeakSplDb (clamped <= 98 dB) + sidechain music duck
    and "Domain 11 Haptics Impulse"
        UAD->>Hap: hapticRumbleIntensity01 + adaptiveTriggerResist01
    and "Domain 5 & 6 AI Sensory Mask & Ragdoll"
        UAD->>AI: aiHearingMaskingDb, crowdPanicWave01, suspicionBias, ragdollStumbleImpulseNs
    end
```

### 2.4 Continuous Subject AF (`AfTrackingState`) & Preston FIZ Focus Servo State Machine

Uses the exact `AfTrackingState` enum defined in [`CameraTrackAutomation.h`](../../Camera/TracksAndFollow/CameraTrackAutomation.h#L495-L500) (`Unlocked`, `LockedOnSubject`, `OcclusionGraceHold`, `HandoffToSpline`):

```mermaid
stateDiagram-v2
    [*] --> Unlocked: "Reset or non-AF FocusAutomationMode"

    Unlocked --> LockedOnSubject: "hasSubject && !occludedNow (initialAcquire snaps diopter)"
    Unlocked --> OcclusionGraceHold: "hasSubject && occludedNow (start grace timer)"

    state LockedOnSubject {
        [*] --> TrackDiopter: "predPos = pos + vel * predictiveLeadSec"
        TrackDiopter --> TrackDiopter: "1/d += (1 - exp(-trackingOmega * dt)) * deltaD"
    }

    LockedOnSubject --> OcclusionGraceHold: "subjectOccluded || |measuredDepth - predDist| > jumpThreshold"
    LockedOnSubject --> Unlocked: "!hasSubject (fallback to curveFocusM)"

    state OcclusionGraceHold {
        [*] --> HoldLastValid: "targetFocusM = afLastValidDistM_ (no hunting)"
        HoldLastValid --> HoldLastValid: "afOcclusionTimerSec_ <= occlusionGraceHoldSec"
    }

    OcclusionGraceHold --> LockedOnSubject: "!occludedNow (re-acquire immediately, reset timer)"
    OcclusionGraceHold --> HandoffToSpline: "afOcclusionTimerSec_ > occlusionGraceHoldSec"

    state HandoffToSpline {
        [*] --> QuinticBlend: "afHandoffStartDiopter_ -> 1 / curveFocusM"
        QuinticBlend --> QuinticBlend: "quinticSmoothstep01(elapsed / splineHandoffDurationSec)"
    }

    HandoffToSpline --> LockedOnSubject: "!occludedNow (smooth re-acquire onto subject)"
    HandoffToSpline --> Unlocked: "!hasSubject"
```

*Downstream Motor Stage:* In `ManualOrCurve`, `ProgrammedRackFocus`, and `ContinuousSubjectAF`, `targetFocusM` feeds `PrestonFocusServo::stepToTargetDistanceM(targetFocusM, dt)` enforcing `maxGearVelocityDegPerSec`, `maxGearAccelDegPerSec2`, and `gearBacklashDeg`. Analytical exact modes (`DualSubjectSplitFocus` and `AutoScheimpflug3Point`) intentionally bypass `PrestonFocusServo` lag so calculated Circles of Confusion remain exact.

### 2.5 DMX-512 Cue Stack, Preemption, Auto-Follow & Blackout State Machine

```mermaid
stateDiagram-v2
    [*] --> IdleNoCue: "activeCueIndex_ == kInvalidLightRigId"

    IdleNoCue --> DelayWait: "goDmxCue(id) [snapshot current* -> start*]"

    state DelayWait {
        [*] --> Waiting: "cueElapsedSec_ < cue.delaySec (activeT = 0)"
    }

    DelayWait --> Crossfading: "cueElapsedSec_ >= cue.delaySec"
    DelayWait --> DelayWait: "Preempted by new goDmxCue(nextId) [live snapshot, 0 pop]"

    state Crossfading {
        [*] --> SplitFade: "Up targets use upFadeSec; Down targets use downFadeSec"
        SplitFade --> SplitFade: "Dimmer via cue.dimmerCurve; CCT/Gel/Cone via SCurve"
    }

    Crossfading --> CueHeld: "activeT >= max(upFadeSec, downFadeSec)"
    Crossfading --> AutoFollowChain: "allowAutoFollow && cueElapsedSec_ >= autoFollowSec"
    Crossfading --> DelayWait: "Preempted by new goDmxCue(nextId) [seamless mid-fade redirect]"

    CueHeld --> AutoFollowChain: "allowAutoFollow && cueElapsedSec_ >= autoFollowSec"
    CueHeld --> DelayWait: "goDmxCue(nextId)"

    AutoFollowChain --> DelayWait: "cueAutoFollowFired_ = true; goDmxCue(autoFollowNextCueId)"

    note right of Crossfading
        Final output = automatedIntensity * dmxDimmer * groupSubmaster * masterGate
        where masterGate = 0 during Blackout, else grandMaster01_.
        Blackout & Submasters gate output non-destructively without losing cue targets.
    end note
```

### 2.6 Cross-Engine Class Composition & Zero-Copy Data Contracts

```mermaid
classDiagram
    class OrraEngine {
        -unique_ptr~CameraTrackAutomationEngine~ cameraTrackAutomation_
        -unique_ptr~LightingTrackAndAutomationEngine~ lightingTrackAutomation_
        -unique_ptr~UniversalAutomationDirector~ universalAutomation_
        +enableCameraTrackAutomation()
        +enableLightingTrackAutomation()
        +enableUniversalAutomation()
    }

    class CameraTrackAutomationEngine {
        -PrestonFocusServo focusServo_
        -DollyZoomDesc dollyZoom_
        -ExposureLockDesc exposureLock_
        -TemporalClockState clocks_
        +step(input, eventBus) AutomatedCameraRigState
        +evaluateDeterministic(input, t, tod, beat) AutomatedCameraRigState
        +stepWithTrackCart(cart, track, input, speed, outPose, bus) AutomatedCameraRigState
    }

    class LightingTrackAndAutomationEngine {
        -vector~RigSlot~ rigs_
        -vector~DmxCueDescriptor~ dmxCues_
        -float[6] groupSubmasters_
        +evaluateFrame(scene)
        +scrubToTime(tSec, scene)
        +goDmxCue(cueId, fadeOverrideSec) bool
        +packAreaLightGpuRecords(outSpan) size_t
        +exportSpectralIlluminants(outSpan) size_t
    }

    class UniversalAutomationDirector {
        -TemporalMultiClockState clocks_
        -SafetyGovernorProfile safetyProfile_
        -uint16_t boundDomainMask_
        -float[98] resolvedParams_
        +initialize(cfg)
        +step(input) DirectorStepSummary
        +predictHorizon(sec, outSpan) uint32_t
        +captureRollbackSnapshot(out)
        +restoreRollbackSnapshot(snap) bool
        +exportPersistenceDelta(out)
    }

    class CameraSplineTrack {
        +sampleAtArcLength(sCm) SplineTrackSample
        +projectPointWindowedArcCm(pos, hint, win) double
    }

    class AreaLightGpuRecord {
        +float4 posRadiusCm
        +float4 tangentHalfW
        +float4 bitangentHalfH
        +float4 normalPeak
        +float4 colorScale
        +float4 barnDoorsRad
        +uint4 meta
        +uint32 channelMaskLo
        +uint32 channelMaskHi
        +float goboTanHalfFov
        +float flickerSeed
    }

    class AutomationRollbackSnapshot {
        +uint32 magic
        +uint32 frameIndex
        +TemporalMultiClockState clocks
        +SafetyFlashRuntimeState safetyState
        +float[98] resolvedParams
        +uint64 checksumFnv64
    }

    OrraEngine *-- CameraTrackAutomationEngine
    OrraEngine *-- LightingTrackAndAutomationEngine
    OrraEngine *-- UniversalAutomationDirector
    CameraTrackAutomationEngine ..> CameraSplineTrack : "SplineCorridor & Cart"
    LightingTrackAndAutomationEngine ..> CameraSplineTrack : "ArcLengthSpline alias"
    LightingTrackAndAutomationEngine ..> AreaLightGpuRecord : "128 B zero-alloc pack"
    UniversalAutomationDirector ..> AutomationRollbackSnapshot : "FNV-64 GGPO sync"
    UniversalAutomationDirector ..> CameraTrackAutomationEngine : "Domain1 sink optional"
    UniversalAutomationDirector ..> LightingTrackAndAutomationEngine : "Domain1/8 sink optional"
```

---

## 3. `CameraTrackAutomation`: 4-Pillar Cinema Camera Parameter & Focus Suite

**Sources:** [`CameraTrackAutomation.h`](../../Camera/TracksAndFollow/CameraTrackAutomation.h) · [`CameraTrackAutomation.hpp`](../../Camera/TracksAndFollow/CameraTrackAutomation.hpp) · [`CameraTrackAutomationTest.mm`](../../../tests/CameraTrackAutomationTest.mm)

### 3.1 Unified 21-Parameter Catalog & Perceptual Blending Laws

`CameraTrackAutomationEngine` evaluates all `21` parameters of `CameraParamId` (`kCameraParamCount = 21`) into a flat `std::array<float, 21>` plus mirrored named fields on `AutomatedCameraRigState`. Every `Override` or `PriorityWeighted` blend routes through `detail::blendCameraParamValue()`, which automatically selects the physically linear domain declared by `cameraParamTraits(id)`:

| ID | `CameraParamId` Enum | Min | Max | Default | Blend Space | Notes / Interop Target |
| :---: | :--- | ---: | ---: | ---: | :--- | :--- |
| `0` | `FocusDistanceM` | `0.05` | `10000.0` | `3.5` | **Diopter ($1/d$)** | Converted to `cm` (`* 100`) on `CameraPose::lens` |
| `1` | `FocalLengthMm` | `8.0` | `600.0` | `35.0` | **$\log_2$ Stops** | Nominal focal length; breathing yields `effectiveFocalLengthMm` |
| `2` | `ApertureFStop` | `0.7` | `64.0` | `2.8` | **$\log_2$ Stops** | Geometric $f$-number; `apertureTStop = fStop / sqrt(tau)` |
| `3` | `ShutterAngleDeg` | `0.1` | `360.0` | `180.0` | **$\log_2$ Stops** | Rotary shutter (`180°` = $1/(2\cdot\text{fps})$) |
| `4` | `IsoSensitivity` | `12.5` | `409600.0` | `800.0` | **$\log_2$ Stops** | Exposure sensitivity (ISO 2720) |
| `5` | `ExposureBiasEv` | `-12.0` | `+12.0` | `0.0` | Linear | Exposure compensation in stops |
| `6` | `VariableNdStops` | `0.0` | `12.0` | `0.0` | Linear | Converted to ND optical density via `* kNdDensityPerStop` |
| `7` | `AnamorphicSqueeze` | `1.0` | `2.5` | `1.0` | Linear | Anamorphic horizontal squeeze factor |
| `8` | `ScheimpflugTiltDeg` | `-25.0` | `+25.0` | `0.0` | Linear | Vertical lens tilt (`cinema_frontier::ScheimpflugFocusPlane`) |
| `9` | `ScheimpflugSwingDeg` | `-25.0` | `+25.0` | `0.0` | Linear | Horizontal lens swing (`cinema_frontier::ScheimpflugFocusPlane`) |
| `10` | `WhiteBalanceKelvin` | `1500.0` | `25000.0` | `5600.0` | Linear | Camera white balance CCT (`K`) |
| `11` | `WhiteBalanceTint` | `-100.0` | `+100.0` | `0.0` | Linear | Green-magenta WB tint |
| `12` | `DutchRollDeg` | `-180.0` | `+180.0` | `0.0` | Linear | Applied around local `+Z` in `applyAutomationStateToCameraPose()` |
| `13` | `TrackSpeedMultiplier` | `0.0` | `20.0` | `1.0` | Linear | Scales `baseDollySpeedCmPerSec` in `stepWithTrackCart()` |
| `14` | `AimLeadDistanceCm` | `-5000.0` | `+5000.0` | `0.0` | Linear | Shifts look target along `sample.tangentDir` |
| `15` | `OpticalFilterStrength` | `0.0` | `1.0` | `0.0` | Linear | Generic optical filter stack weight |
| `16` | `ProMistStrength` | `0.0` | `1.0` | `0.0` | Linear | Halation / Pro-Mist diffusion filter weight |
| `17` | `HandheldTraumaAmplitude` | `0.0` | `2.0` | `0.0` | Linear | Trauma amplitude for handheld camera shake |
| `18` | `LookAtBlendWeight` | `0.0` | `1.0` | `1.0` | Linear | Blends spline `lookAtHintCm` (`0`) vs `subjectPosCm` (`1`) |
| `19` | `SubjectScreenOffsetX` | `-0.5` | `+0.5` | `0.0` | Linear | Maps to `PhysicalLensState::lensShiftNdcX` |
| `20` | `SubjectScreenOffsetY` | `-0.5` | `+0.5` | `0.0` | Linear | Maps to `PhysicalLensState::lensShiftNdcY` |

### 3.2 Diopter-Linear Focus Pulls, LogStops & Multi-Driver Curves/Modulators

Each `AutomationCurveLane` evaluates keyframes in $O(\log K)$ via `std::upper_bound` with zero heap allocations, driven by any of `13` `AutomationDriverDomain` sources (`TrackArcLengthCm`, `NormalizedTrackU`, `ElapsedTimeSec`, `SubjectDistanceM`, `SubjectSpeedMps`, `ExternalScalarSignal`, `WorldTimeOfDayHours`, `TriggerLocalAgeSec`, `MusicalBeatPhase`, `LandmarkProximityM`, `CameraAltitudeCm`, `SpatialVolumeWeight`, `EffectChannelValue`) and `3` extrapolation modes (`Clamp`, `Loop`, `PingPong`).

**1. Diopter-Linear Focus Interpolation (`CurveInterpMode::DiopterLinear`):**
In thin-lens optics, focal plane motion on the helicoid barrel is proportional to optical power (diopters $D = 1/d$), not metric distance $d$. Linear interpolation in metres whips rapidly across close-focus marks and crawls near infinity. Diopter-linear interpolation holds $\frac{d(1/d)}{du}$ strictly constant:

$$
D(u) = \frac{1}{\max(d_0, 10^{-4})} + \left(\frac{1}{\max(d_1, 10^{-4})} - \frac{1}{\max(d_0, 10^{-4})}\right) u, \qquad
d(u) = \frac{1}{\max(D(u), 10^{-6})}.
$$

*Verified numerical oracle (`CameraTrackAutomationTest` Suite 2):* Pulling from $d_0 = 1.0\,\text{m}$ ($1.0\,\text{D}$) to $d_1 = 10.0\,\text{m}$ ($0.1\,\text{D}$) yields $D(0.5) = 0.55\,\text{D} \implies d(0.5) = 1.81818\,\text{m}$ (vs. $5.5\,\text{m}$ linear), with a constant step of $-0.09\,\text{D}$ per $0.1\,u$.

**2. Perceptual Log-Stops Interpolation (`CurveInterpMode::LogStops`):**
Interpolates focal length, aperture, shutter angle, or ISO in perceptual $\log_2$ space:

$$
v(u) = 2^{\log_2(\max(v_0, 10^{-6})) + (\log_2(\max(v_1, 10^{-6})) - \log_2(\max(v_0, 10^{-6})))\,u}.
$$

*Verified oracle:* Midpoint between $f/1.4$ and $f/5.6$ is exact $f/2.8$ ($\sqrt{1.4 \times 5.6} = 2.8$).

**3. Additional Curve Modes & 7 Lane Modulators:**
- Remaining curve modes: `Step`, `Linear`, `CubicHermite` (using explicit `outTangent`/`inTangent` scaled by segment span `dx`), and `CatmullRom` (chordal secant slopes from neighbor keyframes).
- Post-curve `LaneModulatorDesc` (`ModulatorType`): `None`, `SineLfo`, `TriangleLfo`, `MultiOctaveOrganicNoise` (`1..8` octaves using `gradientNoise1D` with `oct * 7919` seed stride), `AdsrEnvelope` (`evaluateAdsrEnvelopeValue`), `SpringDamperFollower` (up to `16` substeps, bypassed in stateless scrub mode), and `ExpressionRemap` (`Clamp`, `Smoothstep`, `Pow`, `Inverse`). Setting `beatSynced = true` clocks LFO/noise/ADSR directly from `musicalBeatPhase`; setting `multiplicative = true` applies `baseVal * (1 + modSignal)` instead of `baseVal + modSignal`.

### 3.3 Preston / Cmotion Physical Focus Motor Servo & Breathing Compensation

`PrestonFocusServo` (`CameraTrackAutomation.hpp:802-896`) models a real FIZ (Focus/Iris/Zoom) cine lens motor driving a geared helicoid barrel:

1. **Diopter-to-Barrel-Angle Mapping:**
   $$\theta(d) = \operatorname{clamp}\!\left(\frac{\frac{1}{\max(d, 0.05)} - D_{\min}}{D_{\max} - D_{\min}},\, 0,\, 1\right) \cdot \theta_{\text{sweep}}$$
   with defaults `barrelTotalSweepDeg = 270.0°`, `barrelMinDiopter = 0.0 D` ($\infty$), `barrelMaxDiopter = 4.0 D` ($0.25\,\text{m}$).
2. **Time-Optimal Velocity/Acceleration-Clamped Slew:**
   Given angular error $e = \theta_{\text{target}} - \theta_{\text{motor}}$, braking velocity is $v_{\text{brake}} = \sqrt{2 a_{\max} |e|}$ and desired velocity is $v_{\text{des}} = \operatorname{sgn}(e)\min(v_{\max}, v_{\text{brake}})$. Velocity changes are clamped to $\Delta v \in [-a_{\max}\Delta t, +a_{\max}\Delta t]$ and integrated trapezoidally:
   $$\theta_{n+1} = \theta_n + \tfrac{1}{2}(v_n + v_{n+1})\Delta t.$$
   When a step crosses the target mark ($e \cdot e_{\text{new}} \le 0$) with $|v_{n+1}| \le 1.05\,a_{\max}\Delta t$, the motor snaps cleanly to $\theta_{\text{target}}$ with $v_{n+1} = 0$ to eliminate hunting.
3. **Mechanical Gear Backlash Deadband:**
   With half-backlash $h = \tfrac{1}{2}\text{gearBacklashDeg}$ (default $0.35^\circ \implies h = 0.175^\circ$), the optical barrel only engages outside the play band:
   $$\theta_{\text{barrel}} \leftarrow \begin{cases} \theta_{\text{motor}} - h & \text{if } \theta_{\text{motor}} > \theta_{\text{barrel}} + h, \\ \theta_{\text{motor}} + h & \text{if } \theta_{\text{motor}} < \theta_{\text{barrel}} - h, \\ \theta_{\text{barrel}} & \text{otherwise (deadband holds steady on tiny reversals).} \end{cases}$$
4. **Focus Breathing Forward & Exact Quadratic Inverse Compensation:**
   Close-focusing shifts effective FOV according to `computeEffectiveFocalWithBreathing`:
   $$f_{\text{eff}} = f \left(1 + b \frac{f \cdot 10^{-3}}{d}\right), \quad d = \max(d_{\text{focus}},\, 1.05 f \cdot 10^{-3}).$$
   When `compensateFocusBreathing == true`, `solveBreathingCompensatedFocalMm` inverts the quadratic exactly with $k = \frac{b \cdot 10^{-3}}{\max(d, 0.05)}$:
   $$f_{\text{nom}} = \frac{2 f_{\text{eff}}}{1 + \sqrt{\max(1 + 4 k f_{\text{eff}},\, 1)}}.$$

### 3.4 Occlusion-Safe Continuous AF, Dual-Subject Split-Focus & Auto 3-Point Scheimpflug

`CameraTrackAutomationEngine` supports `5` `FocusAutomationMode` modes:

1. **`ManualOrCurve` (`0`):** Uses blended 4-pillar `FocusDistanceM` directly through `PrestonFocusServo`.
2. **`ProgrammedRackFocus` (`1`):** `startRackFocusPull(startM, targetM, durationSec, useCurrentAsStart)` pulls smoothly in diopter space using quintic smoothstep $s(u) = 6u^5 - 15u^4 + 10u^3$.
3. **`ContinuousSubjectAF` (`2`):**
   - Computes velocity-led subject distance $d_{\text{pred}} = \|\mathbf{p}_{\text{subj}} + \mathbf{v}_{\text{subj}} t_{\text{lead}} - \mathbf{p}_{\text{cam}}\| \cdot 0.01$.
   - Declares occlusion if `input.subjectOccluded == true` OR depth-sensor jump exceeds `occlusionDepthJumpThresholdM` ($1.0\,\text{m}$ default): `measuredDepthSensorM > 0.05 && |measuredDepthSensorM - d_pred| > threshold`.
   - When unoccluded: enters `LockedOnSubject`, snapping diopter on initial acquire from `Unlocked` and smoothing subsequent frames via $\alpha = 1 - e^{-\omega_{\text{track}} \Delta t}$ (`tracking_omega = 16.0`).
   - When occluded: enters `OcclusionGraceHold` and holds `afLastValidDistM_` for up to `occlusionGraceHoldSec` ($0.25\,\text{s}$ default — immune to `200 ms` foreground pass-bys). If occlusion persists past grace, enters `HandoffToSpline` and blends in diopter space with quintic smoothstep over `splineHandoffDurationSec` ($0.45\,\text{s}$) back to the curve/spline focus.
4. **`DualSubjectSplitFocus` (`3` — `solveDualSubjectSplitFocus`):**
   Given near subject $d_{\text{near}}$, far subject $d_{\text{far}}$, focal length $f$ (`mm`), and maximum permissible Circle of Confusion $c_{\max}$ (`mm`, default `0.029 mm`), solves the exact thin-lens split-focus distance (harmonic mean) and minimum required aperture $N_{\text{req}}$ that equalizes $|\text{CoC}(d_{\text{near}})| = |\text{CoC}(d_{\text{far}})| \le c_{\max}$:
   $$d_{\text{opt}} = \frac{2\,d_{\text{near}}\,d_{\text{far}}}{d_{\text{near}} + d_{\text{far}}}, \qquad
   N_{\text{req}} = \frac{f^2 s_o}{c_{\max}(s_o - f)} \cdot \frac{1}{2}\left(\frac{1}{z_{\text{near}}} - \frac{1}{z_{\text{far}}}\right) \cdot (1 + 10^{-5})$$
   where $s_o = \max(1000\,d_{\text{opt}},\, 1.02\,f)$ and $z_{\text{near/far}} = 1000\,d_{\text{near/far}}$ (`mm`). `ApertureFStop` is automatically stopped down to $\max(N_{\text{current}}, N_{\text{req}})$ and `DualSubjectSplitResult::withinLensApertureLimits` reports whether $N_{\text{req}} \le N_{\max}$.
5. **`AutoScheimpflug3Point` (`4` — `solveAutoScheimpflugThreePoints`):**
   Given 3 non-coplanar camera-space 3D points $\mathbf{p}_0, \mathbf{p}_1, \mathbf{p}_2$ (`+X` right, `+Y` up, `+Z` forward, in metres), solves the plane equation in double precision via partial-pivoted Gaussian elimination (`detail::solveLinear3x3Double`):
   $$k_x x_i + k_y y_i + k_z z_i = 1, \quad i \in \{0, 1, 2\}.$$
   Rejects points behind the lens ($z_i \le 0.02\,\text{m}$), near-singular/collinear configurations ($|\det(A)| < \text{minDeterminant} = 10^{-7}$), or invalid depth ($k_z \le 10^{-5}$) cleanly with `valid == false` and zero NaNs. Converts plane coefficients to lens tilt, swing, and focus distance:
   $$\theta_{\text{swing}} = \arctan(k_x f_m) \cdot \frac{180}{\pi}, \qquad
   \theta_{\text{tilt}} = \arctan(k_y f_m) \cdot \frac{180}{\pi}, \qquad
   d_{\text{focus}} = \frac{1}{k_z}, \quad (f_m = f_{\text{mm}} \cdot 10^{-3}).$$
   Validates exact signed CoC against `cinema_frontier::ScheimpflugFocusPlane::signedCocMmForCameraPoint()` ($< 10^{-3}\,\text{mm}$ across all 3 target points in Suite 6).

### 3.5 Dolly-Zoom Vertigo Solver & EV-Locked Constant-Exposure Coupling

**Dolly-Zoom (Vertigo) Automatic Solver (`DollyZoomDesc`, `solveDollyZoomFocalLengthMm`):**
Lock subject screen height either from a reference shot (`lockFromReference(fRefMm, dRefM)` $\implies K = f_{\text{ref}} / d_{\text{ref}}$) or a desired vertical screen fraction (`lockFromSubjectHeightFraction(subjHeightM, targetFrac, sensorHeightMm)` $\implies K = (\text{frac} \cdot H_{\text{sensor}}) / H_{\text{subj}}$). Every frame evaluates:

$$
f_{\text{eff}} = K \cdot d_{\text{subject}},
$$

using Euclidean distance or axial camera-forward depth (`useAxialCameraDepth = true`), optionally inverted through `solveBreathingCompensatedFocalMm()` when `compensateFocusBreathing == true`, and clamped to `[minFocalLengthMm, maxFocalLengthMm]`. Verified at `< 0.1%` projected NDC subject-height drift across an `8 m` Catmull-Rom track (`28 -> 118+ mm`).

**EV-Locked Constant-Exposure Coupling (`computeRigEv100`, `applyExposureLockCoupling`):**
Matches `PhysicalLensState::computeEv100` to `< 1e-4` stops using ISO 2720 photometry:

$$
T = \frac{N}{\sqrt{\tau}}, \qquad
t = \frac{\theta_{\text{shutter}} / 360}{\text{fps}}, \qquad
\text{EV}_{100} = \log_2\!\left(\frac{T^2}{t}\right) - \log_2\!\left(\frac{\text{ISO}}{100}\right) + \text{ND}_{\text{stops}} - \text{bias}_{\text{EV}}.
$$

Calling `lockExposureAtCurrentBase(tau, fps)` latches `targetEv100`. When aperture or exposure bias changes (e.g., an automated `T1.4 -> T8.0` rack or Dual-Subject Split-Focus stop-down), `applyExposureLockCoupling` walks the 3-slot `priorityChain` (default: `["iso", "variable_nd", "shutter_angle"]`), cascading leftover $\Delta\text{EV} = \text{EV}_{\text{cur}} - \text{EV}_{\text{target}}$ whenever a compensator hits its hardware rail:
- `IsoSensitivity`: $\text{ISO}' = \operatorname{clamp}(\text{ISO} \cdot 2^{\Delta\text{EV}}, \text{minIso}, \text{maxIso})$, absorbs $\log_2(\text{ISO}'/\text{ISO})$.
- `VariableNdStops`: $\text{ND}' = \operatorname{clamp}(\text{ND} - \Delta\text{EV}, \text{minNd}, \text{maxNd})$, absorbs $\text{ND} - \text{ND}'$.
- `ShutterAngleDeg`: $\theta' = \operatorname{clamp}(\theta \cdot 2^{\Delta\text{EV}}, \text{minShutter}, \text{maxShutter})$, absorbs $\log_2(\theta'/\theta)$.

### 3.6 4-Pillar Blending, Bidirectional Cue Bus & Track Cart Composition

- **Unified Priority Blend Stack (`applyContributions`):** Gathers all curve lanes, feathered 3D SDF spatial volumes (`Sphere`, `Box` OBB, `Capsule`, `SplineCorridor`, `AltitudeBand` with quintic smoothstep feather and `CameraPosition` / `SubjectPosition` / `MaxOfCameraOrSubject` probe), active trigger actions (`RackFocusPull`, `AdsrParamPulse`, `TrackSpeedRamp`, plus latched completed rack-focus at priority `90`), and Pillar-4 effect bindings (`12` `CameraEffectChannel` sources including `16` custom slots, `5` `EffectTransferCurve` laws, asymmetric attack/release, spring recoil impulse, and pulse oscillator). Sorts in-place by `(param, priority, orderKey)` via zero-alloc `std::sort`. `PriorityWeighted` groups weight entries by $w \cdot 2^{0.25 \cdot \operatorname{clamp}(p, -16, 16)}$.
- **Bidirectional Cue Bus:** Crossing a `SpatialTrackMarkerDesc` (with directional hysteresis re-arm) or firing `TriggerActionKind::EmitCue` emits a trivially-copyable `AutomationCueEvent` (`kRingCapacity = 128`) simultaneously to `emittedCues()`, optional `CueCallback`, and `engine::events::EventBus::publishImmediate()`. External subsystems (such as `LightingTrackAndAutomationEngine`) push cues back via `pushIncomingCue(ev)` to trigger `AutomationTriggerKind::OnCueReceived` rules.
- **Direct Track Composition & Scrub Parity:** `stepWithTrackCart(cart, track, input, baseDollySpeedCmPerSec, &outPose, &bus)` scales `CameraTrackCart` speed by `trackSpeedMultiplier`, blends look-at via `lookAtBlendWeight` + `aimLeadDistanceCm`, and applies optics + `dutchRollDeg` via `applyAutomationStateToCameraPose()`. `evaluateDeterministic(input, shotTimeSec, todHours, beatPhase)` is `const`, stack-buffered, thread-safe, and bit-exact for random-access scrubbing.

---

## 4. `LightingTrackAndAutomation`: Soundstage Tracking, Photometrics & DMX-512 Show Control

**Sources:** [`LightingTrackAndAutomation.h`](../../Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.h) · [`LightingTrackAndAutomation.hpp`](../../Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.hpp) · [`LightingTrackAndAutomationTest.mm`](../../../tests/LightingTrackAndAutomationTest.mm)

### 4.1 All 12 Spatial Lighting Rigs, 4 Gaffer Modifiers & 2-Pass Kinematics

`LightingTrackAndAutomationEngine` directly reuses `engine::camera::tracks::CameraSplineTrack` (`using ArcLengthSpline`) for `< 0.01 cm` 5-point Gauss-Legendre arc-length precision. Kinematics execute in **2 passes**: Pass 1 resolves all primary light rigs (`0..10`), and Pass 2 resolves `GafferFlagOrBounceRig` (`11`) relative to the updated world position of its `masterKeyRigId`:

| ID | `LightingRigKind` | Motion / Tracking Mechanics | Key Descriptor Controls |
| :---: | :--- | :--- | :--- |
| `0` | `StaticFixture` | Fixed `basePositionCm` & `baseAimTargetCm` (optional motorized yoke servo) | `basePositionCm`, `baseAimTargetCm` |
| `1` | `TimeSpeedTrolley` | Overhead truss dolly at `trolleySpeedCmPerSec * speedMult * cur.speedScale`, or trapezoidal eased normalized time (`easeInFraction`, `easeOutFraction`) with `Clamp`/`Loop`/`PingPong` | `primarySpline`, `trolleySpeedCmPerSec`, `useEasedNormalizedTime`, `easedDurationSec` |
| `2` | `SubjectProjectedOverheadCart` | Hairpin-safe windowed golden-section projection (`projectPointWindowedArcCm`) with deadband (`3 cm`), critically-damped spring (`omega = 10`), and per-frame step clamp (`45 cm`) | `primarySpline`, `projectedSubjectLookBlend` |
| `3` | `DualPathAimRail` | Synchronizes `primarySpline` lamp trolley with `aimSpline` aim point by arc-length fraction (plus `dualRailAimLeadCm`) or normalized parameter | `primarySpline`, `aimSpline`, `dualRailSyncByArcFraction`, `dualRailAimLeadCm` |
| `4` | `CondorCraneBoomRig` | Critically-damped quintic extension (`craneExtension01`) interpolating arm length, elevation, and pitch; enforces `groundHeightCm + craneMinGroundClearanceCm` | `craneAnchorToSubject`, `craneBaseArmCm`..`craneExtendedElevationCm` |
| `5` | `RembrandtKeyFollow` | Maintains classic `45°` azimuth / `35°` elevation key around subject (camera-relative or subject-facing), with collision raycast pull-in (`collisionPullInMarginCm`, `minStandoffDistanceCm`) and critically-damped 3D spring (`followOmega = 0` locks kinematically) | `rembrandtRelativeToCamera`, `followAzimuthDeg`, `followElevationDeg`, `followStandoffCm`, `followSideSign` |
| `6` | `RimBacklightFollow` | Camera-opposed backlight (`155°` azimuth, `30°` elevation) separating subject silhouette from background; wall-safe collision pull-in | `followAzimuthDeg`, `followElevationDeg`, `followStandoffCm` |
| `7` | `EyeCatchlightFollow` | Camera-local eye sparkle disk; `addRig()` automatically links `channelMask = kHeroEyeChannel` (`1ULL << 2`) and forces `castsShadows = false` | `eyeCatchlightLocalOffsetCm`, `baseDiskRadiusCm` |
| `8` | `SearchlightSweepRig` | Sinusoidal patrol sweep (`sweepCenterYawDeg ± sweepHalfAngleDeg`) that auto-acquires subject inside `(searchlightLockOnRangeCm, searchlightLockOnConeDeg)` with predictive velocity lead (`searchlightPredictiveLeadSec`) or trigger lock-on | `sweepFreqHz`, `searchlightLockOnRangeCm`, `searchlightLockOnConeDeg`, `searchlightPredictiveLeadSec` |
| `9` | `PassingVehicleOrTrainSweep` | Linearly sweeps from `base + sweepStartOffsetCm` to `base + sweepEndOffsetCm` periodically (`sweepPeriodSec`) or on trigger (`sweepTriggerOnly`) | `sweepStartOffsetCm`, `sweepEndOffsetCm`, `sweepSpeedCmPerSec`, `sweepPeriodSec` |
| `10` | `HandheldLanternPendulum` | Physical 2D damped pendulum driven by carrier acceleration, walk bob (`walkBobAmplitudeCm`, `walkBobFreqHz`), and blast/effect `pendingImpulseX/Y` (4 substeps/frame) | `carrierHandOffsetCm`, `pendulumLengthCm`, `pendulumDampingRatio`, `pendulumMaxAngleDeg` |
| `11` | `GafferFlagOrBounceRig` | Pass-2 grip rig tracking `masterKeyRigId`: `SilkScrim` positions between subject & key (`scrimDistanceFraction01`); `NegativeFillFlag`, `BounceCard`, and `CutterFlag` track opposite the key (`-keyDirXY` rotated by `gafferAzimuthOffsetDeg`) | `gafferKind`, `masterKeyRigId`, `gafferDistanceCm`, `negativeFillAbsorption01`, `bounceReflectance01` |

**2D Handheld Lantern Pendulum ODE (`LightingTrackAndAutomation.hpp:2539-2592`):**
With rod length $L = \max(\text{pendulumLengthCm}, 5.0)$, gravity $g = 980.665\,\text{cm/s}^2$, natural frequency $\omega_0 = \sqrt{g / L}$, and damping ratio $\zeta$, integrated over `4` substeps per frame ($\Delta t_{\text{sub}} = \Delta t / 4$) after injecting blast impulse $(\Delta\dot{\theta}_x, \Delta\dot{\theta}_y)$:

$$
\ddot{\theta}_x = -\omega_0^2 \sin\theta_x - 2\zeta\omega_0 \dot{\theta}_x - \frac{a_{\text{carrier},x}}{L}\cos\theta_x, \qquad
\ddot{\theta}_y = -\omega_0^2 \sin\theta_y - 2\zeta\omega_0 \dot{\theta}_y - \frac{a_{\text{carrier},y}}{L}\cos\theta_y.
$$

### 4.2 Discrete-Time Moving-Head Yoke Servo & Shortest-Arc Multi-Turn Pan Wrap

`MovingHeadYokeServo` (`LightingTrackAndAutomation.hpp:889-1027`) drives motorized pan/tilt fixtures with exact discrete-time zero-overshoot braking and hardware travel stops:

1. **Exact Discrete-Time Braking Velocity (`stepAxis`):**
   Solving the discrete stopping distance equation $v\Delta t + \frac{v^2}{2 a_{\max}} = |e|$ for $v$ yields:
   $$v_{\text{brake}} = -a_{\max}\Delta t + \sqrt{(a_{\max}\Delta t)^2 + 2 a_{\max} |e|}, \qquad
   v_{\text{des}} = \operatorname{sgn}(e)\min\!\left(v_{\max},\, v_{\text{brake}},\, \frac{|e|}{\Delta t}\right).$$
   Acceleration per step is strictly bounded by $|\Delta v| \le a_{\max}\Delta t$ and velocity by $|v| \le v_{\max}$, clamping cleanly at `[panLimitMinDeg, panLimitMaxDeg]` (`[-270°, +270°]`) and `[tiltLimitMinDeg, tiltLimitMaxDeg]` (`[-120°, +120°]`) while flagging `yokeTravelClamped`.
2. **Shortest-Arc Multi-Turn Wrap & Nadir Pan-Whip Immunity:**
   When `allowMultiTurnWrap == true`, candidate yaw angles $\psi_{\text{cand}} = \psi_{\text{target}} + 360^\circ k$ for $k \in [\operatorname{round}((\psi - \psi_{\text{target}})/360) - 2,\, +2]$ are tested inside `[panLimitMinDeg, panLimitMaxDeg]`, picking the minimum $|\psi_{\text{cand}} - \psi|$. Moving from `+170°` to `-170°` slews `+20°` to `+190°` rather than spinning `-340°` through the cable stop.
   - **Batch 5 Hardening:** When aiming near straight down/up ($\operatorname{hypot}(x, y) < 10^{-4}$), `MovingHeadYokeServo` preserves the prior `yawDeg` instead of snapping azimuth across the nadir singularity; passing `dt == 0` with `isScrub == false` holds current angles across crane, follow, searchlight, and yoke rigs (zero teleport); and the 2D lantern pendulum remains strictly bounded and finite even at extreme `dt = 0.5 s`, $\zeta = 5.0$, and $L = 5\,\text{cm}$.

### 4.3 Lamp Emitter Technologies & Tungsten Dim-to-Warm Thermal Filament Lag

`LampEmitterTechnology` determines electrical-to-photonic lag and blackbody colour shift:

| `LampEmitterTechnology` | Thermal / Ballast Dynamics | Intensity & CCT Law |
| :--- | :--- | :--- |
| **`TungstenIncandescent`** | Asymmetric first-order thermal state $h \in [0, 1]$ with heating $\tau_{\text{heat}} = 0.085\,\text{s}$ and cooling $\tau_{\text{cool}} = 0.28\,\text{s}$ ($\alpha = 1 - e^{-\Delta t/\tau}$; bypassed on `isScrub`) | $I = h^{1.25} \cdot g_{\text{excess}}$; $\text{CCT}(h) = T_{\min} + (T_{\text{full}} - T_{\min}) h^{\gamma}$ ($1850\,\text{K} \dots 3200\,\text{K}$, $\gamma = 0.65$) |
| **`HmiDischarge`** | Symmetric arc-discharge ballast ramp $\tau_{\text{HMI}} = 0.35\,\text{s}$ | $I = h \cdot g_{\text{excess}}$ at constant daylight CCT |
| **`LedSolidState` / `FluorescentTube` / `OpenFlamePractical`** | Instantaneous dimmer response ($h = \operatorname{clamp01}(u_{\text{dim}})$) | $I = u_{\text{dim}}$ (hits `0.0` on frame 1 of a cut; CCT invariant unless modulated) |

### 4.4 Calibrated 12-Gel Rosco/Lee Cinema Library & Log-Transmission Crossfade

`kCinemaGelTable` (`LightingTrackAndAutomation.h:129-142`) stores `12` optical transmission filters with calibrated Mired shifts and CIE 1960 $\Delta_{uv}$ offsets:

| ID | `CinemaGelId` | `transmissionR` | `transmissionG` | `transmissionB` | `luminousTransmission` | `miredShift` | `duvShift` |
| :---: | :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| `0` | `None` | `1.000` | `1.000` | `1.000` | `1.000` | `0.0` | `0.000` |
| `1` | `FullCTO` | `1.000` | `0.625` | `0.255` | `0.550` | `+159.0` | `0.000` |
| `2` | `HalfCTO` | `1.000` | `0.780` | `0.500` | `0.710` | `+109.0` | `0.000` |
| `3` | `FullCTB` | `0.340` | `0.665` | `1.000` | `0.360` | `-137.0` | `0.000` |
| `4` | `HalfCTB` | `0.585` | `0.815` | `1.000` | `0.550` | `-78.0` | `0.000` |
| `5` | `PlusGreen` | `0.725` | `1.000` | `0.765` | `0.810` | `0.0` | `+0.015` |
| `6` | `MinusGreen` | `1.000` | `0.610` | `0.945` | `0.620` | `0.0` | `-0.015` |
| `7` | `SteelBlue` | `0.430` | `0.740` | `1.000` | `0.560` | `-95.0` | `+0.003` |
| `8` | `BastardAmber` | `1.000` | `0.775` | `0.560` | `0.780` | `+72.0` | `-0.004` |
| `9` | `SodiumVapor` | `1.000` | `0.530` | `0.075` | `0.470` | `+210.0` | `+0.008` |
| `10` | `MoonlightCyan` | `0.220` | `0.720` | `1.000` | `0.340` | `-150.0` | `+0.006` |
| `11` | `DeepCrimson` | `1.000` | `0.055` | `0.035` | `0.120` | `+180.0` | `-0.018` |

**Perceptual Log-Transmission Crossfade (`evaluateCinemaGelCrossfade`) & Mired Shift (`applyMiredShiftToKelvin`):**

$$
T_{\text{mix}}(t) = \exp\!\big((1 - t)\ln T_A + t \ln T_B\big), \qquad
\text{CCT}' = \operatorname{clamp}\!\left(\frac{10^6}{\frac{10^6}{\text{CCT}} + \Delta M \cdot \text{gelMix}},\, T_{\min},\, T_{\max}\right).
$$

Final chromaticity multiplies un-gelled lamp Planckian RGB (`areaKelvinDuvToLinearRgb(cctK, duv)`) **once** by the linear-mixed gel filter and practical modulator tint, then luminance-normalizes via `areaLuminance()` — guaranteeing exact base-gel vs. DMX-gel parity with **zero double-warming**. Calibrated gel luminous transmission scales effective flux and illuminance by $1 + (T_{\text{lum}} - 1)\cdot \text{gelMix}$ while reporting Mired-shifted CCT and $\Delta_{uv}$ as metadata.

### 4.5 Inverse-Square Constant-Illuminance Lock & 4:1 Key-to-Fill Ratio Lock

1. **Inverse-Square Constant-Illuminance Lock (Pass 1, `lockConstantIlluminanceLux > 0`, Batch 5 Shape-Aware 4× Area Fix):**
   Holds subject illuminance $E_{\text{target}}$ (`lux`) invariant as the fixture or actor moves across distance $d$ (`m`) with shape-aware emitter area $A_{\text{m}^2}$ (`Rect` $= W \cdot H$, `Disk` $= \pi r^2$, `Tube` $= 2\pi r L + 4\pi r^2$):
   $$I_{\text{req}} = \frac{E_{\text{target}} \cdot d^2}{\rho_{\text{bounce}}}, \qquad
   I_{\text{cd}} = \min(I_{\text{req}},\, I_{\max} \cdot T_{\text{gel}}), \qquad
   L_{\text{nits}} = \frac{I_{\text{cd}}}{A_{\text{m}^2}}, \qquad
   \Phi_{\text{lm}} = \begin{cases} \pi I_{\text{cd}} & \text{(Lambertian area: Rect / Disk / Tube / BounceCard)}, \\ 4\pi I_{\text{cd}} & \text{(isotropic Point / Spot)}. \end{cases}$$
   When $I_{\text{req}} > I_{\max} \cdot T_{\text{gel}}$ (default `maxFixtureCandela = 500,000 cd`), clamps cleanly and sets `constantIlluminanceClamped = true`. Verified `< 0.1%` illuminance error across $2\,\text{m} \to 6\,\text{m}$ (Suite 4A) and exact `1000 nits` / `1000*pi lm` on a $1\,\text{m}^2$ `250 lux` locked softbox at $2\,\text{m}$ (Suite 8A).
2. **Automated Key-to-Fill Contrast Ratio Lock (Pass 2, `contrastLockMasterRigId != kInvalidLightRigId`):**
   Runs after Pass 1 finishes all key fixtures. Reads master key illuminance $E_{\text{key}}$ and solves slave fill candela to hold target ratio $R$ (default `4.0:1`):
   - `ContrastRatioConvention::DirectKeyToFill` ($E_{\text{key}} / E_{\text{fill}} = R$): $E_{\text{fill}} = E_{\text{key}} / R$.
   - `ContrastRatioConvention::CombinedHighlightToShadow` ($(E_{\text{key}} + E_{\text{fill}}) / E_{\text{fill}} = R$): $E_{\text{fill}} = E_{\text{key}} / \max(R - 1, 10^{-4})$.
   Applies `fillGate = enabled ? groupSubmaster * grandMaster01_ * blackoutGain_ : 0` and `effectiveGate = fillGate * bounceRefl`, solving $I_{\text{fill}} = \min(E_{\text{fill}} d_{\text{fill}}^2 / \text{effectiveGate},\, I_{\max} \cdot T_{\text{gel}})$ with exact 1:1 CPU/GPU 4:1 irradiance parity across Spot Key, Rect Fill, and `BounceCard` at arbitrary Grand Master levels (`1.0` and `0.5`).

### 4.6 DMX-512 Cue Stack, Submasters, Preemption & 7 Practical Fixture Modulators

**DMX-512 Show Control (`addDmxCue`, `goDmxCue`, `stepDmxCueStack`, `releaseDmxChannel`, `resetDmxCueStack`):**
- Each `DmxCueDescriptor` supports independent `upFadeSec` (`2.0 s`), `downFadeSec` (`3.0 s`), pre-fade `delaySec` (strictly holding prior values before even `0`-fade snaps), optional `autoFollowSec -> autoFollowNextCueId` chaining, and `4` `DimmerCurveProfile` laws: `Linear`, `SCurve` (quintic), `SquareLaw` ($u^2$), and `Cie1931Perceptual` (IEC 62386):
  $$Y(u) = \begin{cases} \frac{100u}{903.296296}, & 100u \le 8, \\ \left(\frac{100u + 16}{116}\right)^3, & 100u > 8. \end{cases}$$
- **Seamless Tracking Preemption & Channel Release (Batch 5 Hardened):** Calling `goDmxCue(nextId)` snapshots every targeted rig's live `current*` dimmer/CCT/gel/cone into `start*` before applying the new cue targets — zero luminance pops mid-fade. Untargeted rigs preserve their tracked DMX state, omitted per-channel targets (`CCT <= 0`, `gelMix < 0`, `cone <= 0`) preserve live values, and asymmetric Up/Down fades never snap color on frame 0. Call `releaseDmxChannel(rigId)` or `resetDmxCueStack()` to hand fixtures back to their base descriptors.
- **Hierarchy, Smooth Blackout Ramp & Deterministic Scrub:** Final dimmer command multiplies `automatedIntensity * dmxDimmer * groupSubmaster(groupId) * grandMaster01_ * blackoutGain_` across 6 `LightGroupId` submasters (`Key`, `Fill`, `Rim`, `Practicals`, `Atmosphere`, `Effects`). When `dmx_show_control.blackout_fade_sec > 0`, `blackoutGain_` ramps linearly between `1.0` and `0.0` (and back up on release) instead of hard-cutting. Calling `pause()` freezes kinematics, DMX fades, tungsten thermal decay, and gobo spin identically; calling `scrubToTime(targetTimeSec, scene)` evaluates all tracks, lanes, gobos, and modulators deterministically at `dt = 0` (`memcmp`-identical across `AutomatedLightRigState`). For full stateful GGPO rollback of cue/show state, compose with `UniversalAutomationDirector::captureRollbackSnapshot()`.

**All 7 Procedural Practical Fixture Modulators (`evaluatePracticalModulator`):**

| ID | `PracticalModulatorKind` | Physical Waveform Model | Intensity Range | Colour / CCT / Rotation Side Effects |
| :---: | :--- | :--- | :---: | :--- |
| `1` | `FireCandlePlume` | 3 inharmonic plume sines (`10.68`, `27.02`, `57.18 rad/s`) + slow draft gust dip | `[0.30, 1.32]` | Warm dip: `cctDeltaK = -650 * max(0, 1 - mult)` |
| `2` | `FluorescentBallastFault` | `120 Hz` + `60 Hz` mains hum + stochastic `3.5 Hz` stutter dropouts | `[0.08, 1.18]` | Green mercury shift: `duvDelta = +0.008 * depth` |
| `3` | `ArcWelderStrobe` | `48 Hz` interpolated hash noise gated by `6.2 rad/s` arc burst envelope | `[0.02, 2.60]` | Blue-white plasma spike: up to `+3500 K` when `mult > 1.1` |
| `4` | `LightningStormPulse` | Triple-stroke double-exponential decay (`t=0`, `+0.11 s`, `+0.23 s`), `4 s` period or trigger-aged (`triggerAgeSec >= 0`) | `[0.00, 1.85]` | Cool lightning flash: `cctDeltaK = +2800 * min(env, 1) * depth` |
| `5` | `PassingTrainWindows` | `4.2 s` car cycle with `6` smoothstepped illuminated windows (`78.57%` duty) + dark coupler gap | `[0.04, 1.00]` | Clean intensity shutter mask |
| `6` | `WaterCausticBounce` | 3-wave interference caustic `((w1*w2 + w2*w3 + w3*w1)/3)^1.6` | `[0.35, 1.75]` | Aqua tint: `rgb = (1 - 0.14d, 1 - 0.02d, 1 + 0.08d)` |
| `7` | `EmergencyDualBeacon` | `2.2 Hz` dual opposing `cos^6` rotating reflector lobes | `[0.05, 1.80]` | Red `(1.0, 0.08, 0.05)` / Blue `(0.08, 0.38, 1.0)` swap + `360°` gobo rotation |

### 4.7 26 Automated Lighting Parameters & Direct 128-Byte `AreaLightGpuRecord` Packing

`LightingTrackAndAutomationEngine` automates all `26` `LightingParamId` channels (`IntensityScalar`, `LuminousFluxLm`, `ExposureOffsetEv`, `ColorTemperatureK`, `DuvTint`, `GelTintR`, `GelTintG`, `GelTintB`, `GelMix01`, `SpotInnerConeDeg`, `SpotOuterConeDeg`, `SoftboxWidthCm`, `SoftboxHeightCm`, `DiffusionFrost01`, `BarnDoorTopDeg`, `BarnDoorBottomDeg`, `BarnDoorLeftDeg`, `BarnDoorRightDeg`, `GoboRotationDeg`, `GoboRotationSpeedDps`, `GoboFocusBlur01`, `VolumetricScatterGain`, `ShadowSoftnessRadiusCm`, `StrobeRateHz`, `TrackSpeedMultiplier`, `KeyToFillContrastRatio`) across `11` `AutomationDriverKind` sources, `6` `AutomationInterpMode` modes (including `PerceptualSquareDimmer` and `LogStops`), `5` `LightingVolumeShape` SDF volumes (with zero-quaternion NaN safety on `Box`), `7` `LightingTriggerKind` / `9` `TriggerActionKind` rules (with looped-spline seam-aware `OnTrackMarker` wrap crossing and genuine multi-instance `BlendAdditive` superposition), genuine $2^p$ `PriorityWeighted` blending, strict config cap + duplicate ID + NaN keyframe rejection, and `10` `EffectChannelKind` effect bindings (including power-grid brownout and blast pendulum impulse injection).

**Direct 128-Byte `AreaLightGpuRecord` Packing (`packAreaLightGpuRecords` -> `AreaIesGoboLightSystem::uploadLights`):**
`using AreaLightGpuRecord = engine::render::lighting::AreaLightGpu` (`static_assert(sizeof == 128u)` — 1 exact Apple Silicon cache line) packs zero-alloc from `AutomatedLightRigState::toAreaLightGpuRecord()`, automatically setting `kAreaFlagTexturedEmitter` when `emitterTexSlice > 0` and encoding `kAreaShapeTube` endpoints directly (`posRadiusCm.xyz = tubeA`, `tangentHalfW = (tubeB, radiusCm)`, `bitangentHalfH = (unitAxis, halfLenCm)`) to match `AreaIesGoboLights.metal`:

```text
AreaLightGpuRecord (sizeof = 128 bytes, alignof = 16) — Engine/Render/Lighting/AreaIesGoboLights.h
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x0F: float4 posRadiusCm    (xyz = positionCm, w = influenceRadiusCm)                                                   |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x10..0x1F: float4 tangentHalfW   (xyz = orthonormal tangent T, w = halfW / diskRadius / cosInnerCone)                        |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x20..0x2F: float4 bitangentHalfH (xyz = orthonormal bitangent B, w = halfH / diskRadius / cosOuterCone)                      |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x30..0x3F: float4 normalPeak     (xyz = unit forwardDir N, w = luminanceNits or peakCandela [Spot/Point])                    |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x40..0x4F: float4 colorScale     (rgb = linear color * bounceRefl, w = intensityScalar or -negFillAbsorption01)              |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x50..0x5F: float4 barnDoorsRad   (x = left, y = right, z = top, w = bottom inward angles in radians [0..85 deg])             |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x60..0x6F: uint4  meta           (x = shape|(gpuFlags<<8), y = iesSlice|(goboSlice<<16), z = 0, w = emitterSlice|(flicker<<16))|
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x70..0x73: channelMaskLo     | 0x74..0x77: channelMaskHi     | 0x78..0x7B: goboTanHalfFov    | 0x7C..0x7F: flickerSeed       |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
```

`exportSpectralIlluminants(std::span<SpectralIlluminantSample>)` concurrently emits `32`-byte `PhysicalFieldBus` spectral illuminant records (flagging the brightest active rig with `kIlluminantFlagDominant` and flipping `-forwardDir` to match `PhysicalFieldBus`'s subject-to-light convention) so `LightStudio`, skin SSS, hair, and optics consume live lighting automatically.

---

## 5. `UniversalAutomationDirector`: Unified 12-Domain Show-Control Fabric

**Sources:** [`UniversalAutomationDirector.h`](../../Core/Automation/UniversalAutomationDirector.h) · [`UniversalAutomationDirector.hpp`](../../Core/Automation/UniversalAutomationDirector.hpp) · [`UniversalAutomationDirectorTest.mm`](../../../tests/UniversalAutomationDirectorTest.mm)

### 5.1 All 12 Opt-In Typed Domains & Complete 98-Parameter Catalog

`UniversalAutomationDirector` resolves **`98` parameters** (`AutomationParamId`, IDs `0..97`) into `12` trivially-copyable typed port structs (`Domain1ChoreographyOutput` .. `Domain12SyncControlOutput`). Each domain is strictly opt-in via `bindDomainNPort(fn, ctx)`, `enableDomainPortPull(domain)`, or `setBoundDomainMask(mask)` — unbound domains skip packing and sink invocation completely (`0` overhead).

#### Domain 1 — `ChoreographyAndTracks` (`Domain1ChoreographyOutput`, `bindDomain1Port`) — 17 Params (`0..16`)
| ID | `AutomationParamId` | Range | Default | Blend | Output Field (+ Extras) |
| :---: | :--- | :---: | :---: | :--- | :--- |
| `0` | `CameraFocusDistanceM` | `[0.05, 10000.0]` | `3.5` | Diopter | `cameraFocusDistanceM` |
| `1` | `CameraFocalLengthMm` | `[8.0, 600.0]` | `35.0` | LogStops | `cameraFocalLengthMm` |
| `2` | `CameraApertureFStop` | `[0.7, 64.0]` | `2.8` | LogStops | `cameraApertureFStop` |
| `3` | `CameraExposureBiasEv` | `[-12.0, 12.0]` | `0.0` | Linear | `cameraExposureBiasEv` |
| `4` | `CameraDutchRollDeg` | `[-180.0, 180.0]` | `0.0` | Linear | `cameraDutchRollDeg` *(Safety Reduced-Motion clamped)* |
| `5` | `CameraFovWarpFactor` | `[0.5, 2.0]` | `1.0` | Linear | `cameraFovWarpFactor` *(Safety Reduced-Motion clamped)* |
| `6` | `CameraHandheldTrauma01` | `[0.0, 2.0]` | `0.0` | Linear | `cameraHandheldTrauma01` *(Safety Reduced-Motion clamped)* |
| `7` | `CameraTrackSpeedMult` | `[0.0, 20.0]` | `1.0` | Linear | `cameraTrackSpeedMult` |
| `8` | `LightingKeyDimmer01` | `[0.0, 4.0]` | `1.0` | Linear | `lightingKeyDimmer01` *(Safety Flash-Pair governed)* |
| `9` | `LightingFillDimmer01` | `[0.0, 4.0]` | `0.5` | Linear | `lightingFillDimmer01` *(Safety Flash-Pair governed)* |
| `10` | `LightingRimDimmer01` | `[0.0, 6.0]` | `0.5` | Linear | `lightingRimDimmer01` |
| `11` | `LightingNegativeFill01` | `[0.0, 1.0]` | `0.0` | Linear | `lightingNegativeFill01` |
| `12` | `LightingCctKelvin` | `[1500.0, 25000.0]` | `5600.0` | Linear | `lightingCctKelvin` |
| `13` | `LightingStrobeRateHz` | `[0.0, 60.0]` | `0.0` | Linear | `lightingStrobeRateHz` *(Safety Hard-Clamped `<= 3.0 Hz`)* |
| `14` | `LightingPendulumImpulse` | `[-10.0, 10.0]` | `0.0` | Linear | `lightingPendulumImpulse` |
| `15` | `NpcBlockingSpeedScale` | `[0.0, 5.0]` | `1.0` | Linear | `npcBlockingSpeedScale` |
| `16` | `EncounterIntensity01` | `[0.0, 1.0]` | `0.0` | Linear | `encounterIntensity01` *(+ `attentionFocusActorId`, `attentionAimTargetCm`)* |

#### Domain 2 — `VirtualProductionAndOptics` (`Domain2VirtualProductionOpticsOutput`, `bindDomain2Port`) — 15 Params (`17..31`)
| ID | `AutomationParamId` | Range | Default | Output Field |
| :---: | :--- | :---: | :---: | :--- |
| `17` | `LedWallRotationDeg` | `[-180.0, 180.0]` | `0.0` | `ledWallRotationDeg` |
| `18` | `LedWallBrightnessScale` | `[0.0, 4.0]` | `1.0` | `ledWallBrightnessScale` *(Safety Flash-Pair governed)* |
| `19` | `LedCeilingSoftbox01` | `[0.0, 2.0]` | `0.5` | `ledCeilingSoftbox01` |
| `20` | `HeroEyeCatchlightBoost` | `[0.0, 4.0]` | `1.0` | `heroEyeCatchlightBoost` |
| `21` | `HeroRimAccent01` | `[0.0, 2.0]` | `0.35` | `heroRimAccent01` |
| `22` | `HeroSssScatterScale` | `[0.2, 3.0]` | `1.0` | `heroSssScatterScale` |
| `23` | `LensAnamorphicBreathing01` | `[0.0, 1.0]` | `0.0` | `lensAnamorphicBreathing01` |
| `24` | `LensPetzvalSwirl01` | `[0.0, 1.0]` | `0.0` | `lensPetzvalSwirl01` |
| `25` | `LensGlareIntensity01` | `[0.0, 2.0]` | `0.15` | `lensGlareIntensity01` |
| `26` | `CinemaHalation01` | `[0.0, 2.0]` | `0.1` | `cinemaHalation01` |
| `27` | `CinemaFilmGrain01` | `[0.0, 2.0]` | `0.15` | `cinemaFilmGrain01` |
| `28` | `CinemaDualIsoGainEv` | `[-4.0, 6.0]` | `0.0` | `cinemaDualIsoGainEv` |
| `29` | `FilterPolarizerAngleDeg` | `[0.0, 180.0]` | `0.0` | `filterPolarizerAngleDeg` |
| `30` | `FilterProMist01` | `[0.0, 1.0]` | `0.0` | `filterProMist01` |
| `31` | `FilterAnamorphicStreak01` | `[0.0, 1.0]` | `0.0` | `filterAnamorphicStreak01` |

#### Domain 3 — `WaveOpticsGiSkyClouds` (`Domain3WaveOpticsGiSkyOutput`, `bindDomain3Port`) — 9 Params (`32..40`)
| ID | `AutomationParamId` | Range | Default | Output Field (+ Derived Flags) |
| :---: | :--- | :---: | :---: | :--- |
| `32` | `GlintPolarizerAngleDeg` | `[0.0, 180.0]` | `0.0` | `glintPolarizerAngleDeg` |
| `33` | `VrsFoveationStrength01` | `[0.0, 1.0]` | `0.0` | `vrsFoveationStrength01` |
| `34` | `NubisCloudCoverage01` | `[0.0, 1.0]` | `0.4` | `nubisCloudCoverage01` |
| `35` | `NubisGodRayGapAlign01` | `[0.0, 1.0]` | `0.0` | `nubisGodRayGapAlign01` |
| `36` | `SkyOzoneScale` | `[0.0, 4.0]` | `1.0` | `skyOzoneScale` |
| `37` | `SkyTurbidity` | `[1.0, 20.0]` | `2.5` | `skyTurbidity` |
| `38` | `SkyAuroraIntensity01` | `[0.0, 2.0]` | `0.0` | `skyAuroraIntensity01` |
| `39` | `GiFastAdaptationRate` | `[0.05, 20.0]` | `1.0` | `giFastAdaptationRate` *(boosted `>= 12.0` on cut frame)* |
| `40` | `TemporalHistoryResetFlag` | `[0.0, 1.0]` | `0.0` | Sets `taaHistoryReset`, `restirHistoryFlush`, `nrcFastAdaptationFlush` (`1` on cut frame) |

#### Domain 4 — `StreamingLodAndPacer` (`Domain4StreamingLodPacerOutput`, `bindDomain4Port`) — 5 Params (`41..45`)
| ID | `AutomationParamId` | Range | Default | Output Field (+ Horizon Extras) |
| :---: | :--- | :---: | :---: | :--- |
| `41` | `StreamPrefetchRadiusM` | `[10.0, 2000.0]` | `150.0` | `streamPrefetchRadiusM` |
| `42` | `ClusterLodBias` | `[-2.0, 4.0]` | `0.0` | `clusterLodBias` |
| `43` | `DynamicResScale` | `[0.5, 1.0]` | `1.0` | `dynamicResScale` |
| `44` | `FramePacerTargetFps` | `[24.0, 120.0]` | `60.0` | `framePacerTargetFps` |
| `45` | `PsoWarmPriorityMask` | `[0.0, 65535.0]` | `0.0` | `psoWarmPriorityMask` *(OR'd with Horizon PSO masks; + `nextPrefetchChunkId`, `nextPrefetchPosCm`, `activePrefetchCount`)* |

#### Domain 5 — `AiSensesMindNemesisCrowds` (`Domain5AiSensesMindOutput`, `bindDomain5Port`) — 6 Params (`46..51`)
| ID | `AutomationParamId` | Range | Default | Output Field |
| :---: | :--- | :---: | :---: | :--- |
| `46` | `AiSightVisibilityMult` | `[0.05, 2.0]` | `1.0` | `sightVisibilityMult` |
| `47` | `AiHearingMaskingDb` | `[0.0, 90.0]` | `0.0` | `hearingMaskingDb` |
| `48` | `AiSmellPlumeGain` | `[0.0, 4.0]` | `1.0` | `smellPlumeGain` |
| `49` | `AiSuspicionBias` | `[-1.0, 1.0]` | `0.0` | `suspicionBias` |
| `50` | `AiCrowdPanicWave01` | `[0.0, 1.0]` | `0.0` | `crowdPanicWave01` |
| `51` | `AiNemesisPresence01` | `[0.0, 1.0]` | `0.0` | `nemesisPresence01` |

#### Domain 6 — `BiomechanicsPhysiologyFacs` (`Domain6BiomechanicsPhysiologyOutput`, `bindDomain6Port`) — 8 Params (`52..59`)
| ID | `AutomationParamId` | Range | Default | Output Field (+ Extras) |
| :---: | :--- | :---: | :---: | :--- |
| `52` | `PupilDiameterMm` | `[1.5, 9.0]` | `4.2` | `pupilDiameterMm` *(driven by built-in Hill Pupillary Reflex)* |
| `53` | `FacsIntensityScale` | `[0.0, 2.0]` | `1.0` | `facsIntensityScale` |
| `54` | `FacsBrowFurrow01` | `[0.0, 1.0]` | `0.0` | `facsBrowFurrow01` |
| `55` | `FacsBlinkRateHz` | `[0.05, 2.0]` | `0.25` | `facsBlinkRateHz` |
| `56` | `SweatSheen01` | `[0.0, 1.0]` | `0.0` | `sweatSheen01` |
| `57` | `CreatureGaitTempoMult` | `[0.1, 3.0]` | `1.0` | `creatureGaitTempoMult` |
| `58` | `SteppedAnimationRateFps` | `[0.0, 60.0]` | `0.0` | `steppedAnimationRateFps` |
| `59` | `RagdollStumbleImpulseNs` | `[0.0, 500.0]` | `0.0` | `ragdollStumbleImpulseNs` *(+ `ragdollImpulseDir`)* |

#### Domain 7 — `CombatHitStopAndBlasts` (`Domain7CombatHitStopOutput`, `bindDomain7Port`) — 5 Params (`60..64`)
| ID | `AutomationParamId` | Range | Default | Output Field |
| :---: | :--- | :---: | :---: | :--- |
| `60` | `CombatTimeDilation` | `[0.01, 2.0]` | `1.0` | `combatTimeDilation` *(clamped to `<= 0.05` during Hit-Stop)* |
| `61` | `HitStopRemainingMs` | `[0.0, 500.0]` | `0.0` | `hitStopRemainingMs` |
| `62` | `ActionPhaseLockWeight01` | `[0.0, 1.0]` | `0.0` | `actionPhaseLockWeight01` |
| `63` | `BlastShockwaveFanout01` | `[0.0, 1.0]` | `0.0` | `blastShockwaveFanout01` |
| `64` | `BloodSplatterRateScale` | `[0.0, 4.0]` | `1.0` | `bloodSplatterRateScale` |

#### Domain 8 — `WorldContinuumEmCollapse` (`Domain8WorldContinuumEmOutput`, `bindDomain8Port`) — 8 Params (`65..72`)
| ID | `AutomationParamId` | Range | Default | Output Field |
| :---: | :--- | :---: | :---: | :--- |
| `65` | `OceanBeaufortScale` | `[0.0, 12.0]` | `2.0` | `oceanBeaufortScale` |
| `66` | `TerrainBekkerSoftening01` | `[0.0, 1.0]` | `0.0` | `terrainBekkerSoftening01` |
| `67` | `MpmThermalMeltFreeze` | `[-1.0, 1.0]` | `0.0` | `mpmThermalMeltFreeze` |
| `68` | `PowerGridVoltage01` | `[0.0, 1.2]` | `1.0` | `powerGridVoltage01` |
| `69` | `EmArcDischarge01` | `[0.0, 1.0]` | `0.0` | `emArcDischarge01` |
| `70` | `MachineryWinchSpeedMps` | `[-20.0, 20.0]` | `0.0` | `machineryWinchSpeedMps` |
| `71` | `StructuralDecayRateKt` | `[0.0, 100.0]` | `0.0` | `structuralDecayRateKt` |
| `72` | `CollapseTrigger01` | `[0.0, 1.0]` | `0.0` | `collapseTrigger01` |

#### Domain 9 — `AcousticsVocalFoleyMusic` (`Domain9AcousticsMusicOutput`, `bindDomain9Port`) — 9 Params (`73..81`)
| ID | `AutomationParamId` | Range | Default | Output Field (+ Clock Extras) |
| :---: | :--- | :---: | :---: | :--- |
| `73` | `AcousticPortalAperture01` | `[0.0, 1.0]` | `1.0` | `acousticPortalAperture01` |
| `74` | `AcousticRt60Scale` | `[0.2, 4.0]` | `1.0` | `acousticRt60Scale` |
| `75` | `VocalBreathiness01` | `[0.0, 1.0]` | `0.05` | `vocalBreathiness01` |
| `76` | `FoleyWetMossBlend01` | `[0.0, 1.0]` | `0.0` | `foleyWetMossBlend01` |
| `77` | `MusicIntensity01` | `[0.0, 1.0]` | `0.0` | `musicIntensity01` |
| `78` | `MusicStemMasterGain01` | `[0.0, 1.5]` | `1.0` | `musicStemMasterGain01` |
| `79` | `MusicTargetSectionId` | `[0.0, 6.0]` | `0.0` | `musicTargetSectionId` (`uint8_t`, rounded `[0..6]`) |
| `80` | `AudioMediumSubmersion01` | `[0.0, 1.0]` | `0.0` | `audioMediumSubmersion01` |
| `81` | `AudioMasterPeakSplDb` | `[0.0, 130.0]` | `75.0` | `audioMasterPeakSplDb` *(Safety Clamped `<= 98 dB`; + `musicSamplePosition`, `musicBarIndex`, `musicBeatInBar`)* |

#### Domain 10 — `MaterialsDecayExoticSensor` (`Domain10MaterialsSensorOutput`, `bindDomain10Port`) — 8 Params (`82..89`)
| ID | `AutomationParamId` | Range | Default | Output Field |
| :---: | :--- | :---: | :---: | :--- |
| `82` | `MaterialDecayTimelapseMult` | `[0.0, 10000.0]` | `1.0` | `materialDecayTimelapseMult` *(integrates `accumulatedDecaySec_`)* |
| `83` | `SurfaceWetnessAccel` | `[0.0, 100.0]` | `1.0` | `surfaceWetnessAccel` |
| `84` | `ExoticEmulsionBlend01` | `[0.0, 1.0]` | `0.0` | `exoticEmulsionBlend01` |
| `85` | `ExoticEmulsionPresetId` | `[0.0, 8.0]` | `0.0` | `exoticEmulsionPresetId` (`uint8_t`, rounded `[0..8]`) |
| `86` | `MultiSensorModeId` | `[0.0, 6.0]` | `0.0` | `multiSensorModeId` (`uint8_t`, rounded `[0..6]`) |
| `87` | `MultiSensorSweep01` | `[0.0, 1.0]` | `0.0` | `multiSensorSweep01` |
| `88` | `VolumetricBeamIntensity01` | `[0.0, 2.0]` | `0.0` | `volumetricBeamIntensity01` |
| `89` | `EnergyShieldRipple01` | `[0.0, 1.0]` | `0.0` | `energyShieldRipple01` |

#### Domain 11 — `GameplayHapticsSafety` (`Domain11GameplaySafetyOutput`, `bindDomain11Port`) — 6 Params (`90..95`)
| ID | `AutomationParamId` | Range | Default | Output Field (+ Telemetry) |
| :---: | :--- | :---: | :---: | :--- |
| `90` | `GasStatusIntensity01` | `[0.0, 1.0]` | `0.0` | `gasStatusIntensity01` |
| `91` | `PuzzleMechanismSignal01` | `[0.0, 1.0]` | `0.0` | `puzzleMechanismSignal01` |
| `92` | `HapticRumbleIntensity01` | `[0.0, 1.0]` | `0.0` | `hapticRumbleIntensity01` |
| `93` | `AdaptiveTriggerResist01` | `[0.0, 1.0]` | `0.0` | `adaptiveTriggerResist01` |
| `94` | `DiegeticUiOpacity01` | `[0.0, 1.0]` | `1.0` | `diegeticUiOpacity01` |
| `95` | `CvdDaltonizeStrength01` | `[0.0, 1.0]` | `0.0` | `cvdDaltonizeStrength01` *(Safety Forced when `cvdMode != None`; + `cvdMode`, `SafetyGovernorTelemetry safety`)* |

#### Domain 12 — `SyncPersistenceRemoteDag` (`Domain12SyncControlOutput`, `bindDomain12Port`) — 2 Params (`96..97`)
| ID | `AutomationParamId` | Range | Default | Output Field (+ Sync Telemetry) |
| :---: | :--- | :---: | :---: | :--- |
| `96` | `TakeCaptureActive01` | `[0.0, 1.0]` | `0.0` | `takeRecordingActive` |
| `97` | `AbProfileBlend01` | `[0.0, 1.0]` | `0.0` | `abProfileBlend01` *(+ `frameIndex`, `recordedTakeFrames`, `stateChecksumFnv64`, `remoteOverridesActive`, `vmGasConsumedFrame`, `abMaxParamDelta`)* |

**Contribution Lanes (`AutomationPillar`) & Curve Driver Domains (`TemporalDriverDomain`):**
Every contribution into `resolveBlendStack()` carries an `AutomationPillar` provenance tag (`Location`, `EventTrigger`, `Temporal`, `Effect`, `MasterCue`, `GoalSeeker`, `RemoteOrVm`) and a `BlendMode` (`Override`, `Additive`, `Multiply`, `Min`, `Max`, `Hold`). Temporal automation curves (`TemporalCurveDesc`) evaluate piecewise Hermite/Catmull-Rom/Linear/Step tracks over any of `7` `TemporalDriverDomain` abscissas: `ShotTimelineSec`, `WorldTimeOfDayHours`, `TriggerLocalAgeSec`, `MusicalBeatPhase`, `TrackArcLengthCm`, `NormalizedTrackU`, or `LandmarkProximityM`.

### 5.2 Sample-Accurate 0-Drift `MusicalBeatBarClock` & Quantized `MasterCue` Desk

`MusicalBeatBarClock` (`UniversalAutomationDirector.h:839-918`) tracks integer `uint64_t samplePosition` at `sampleRateHz` (`48000 Hz` default) with a double-precision `fractionalSampleRemainder` accumulator so floating-point frame deltas never drift over hours of gameplay:

$$
S_{\text{beat}} = \frac{f_s \cdot 60}{\text{BPM}}, \qquad
S_{\text{bar}} = S_{\text{beat}} \cdot B_{\text{bar}}, \qquad
S_{\text{sub}} = \frac{S_{\text{beat}}}{N_{\text{sub}}}.
$$

Next quantized boundaries are computed via exact integer rounding $N_{\text{next}} = \operatorname{llround}((k + 1) \cdot S_{\text{period}})$ with zero beat-phase discontinuity across exact integer boundaries (verified at `140 BPM @ 48 kHz` across beat 7 sample `144,000`) and NaN-safe BPM guarding. Passing `DirectorFrameInput::explicitAudioSampleDelta > 0` locks the director sample-for-sample to the audio render callback (e.g., `800` samples/frame at `60 fps` / `48 kHz` hits Bar `1` at exact sample `96,000` and Bar `10` at exact sample `960,000` with **`0`-sample drift**).

**`MasterCueDesc` & Per-Channel Pre-Roll / Lag (`MasterCueChannelTarget`):**
- `QuantizeGrid`: `Immediate`, `NextSubdivision`, `NextBeat`, or `NextBar`.
- **Negative Lead (Pre-Roll):** While `armedWaitingForGrid == 1`, any channel with `leadOrDelaySec < 0` begins easing via `CueEaseCurve` (`Linear`, `Smoothstep`, `CubicInOut`, `Cie1931Perceptual`, `Step`) once `secBeforeAnchor <= -leadOrDelaySec` (e.g., dimming house lights `-0.25 s` before a bar drop).
- **Positive Delay, Same-Frame `0 s` Auto-Follow & Cut Semantics (Batch 6 Hardened):** Channels with `leadOrDelaySec > 0` begin after `elapsedSinceFireSec >= leadOrDelaySec`. Setting `autoFollowDelaySec == 0.0` triggers `autoFollowNextCueId` on the exact same frame (`0`-frame delay); quantized shot-scheduled hard-cut cues flush strictly once on the musical grid boundary (with zero premature/double flush); `t == 0.0` cues fire cleanly even when the first `frameIndex > 0`; explicit `setShotTimeSec()` onto a cut flushes once; and looped shot timelines catch wraparound crossings on `(prev, dur] ∪ [0, cur]`. `triggerMasterCue()` returns `false` cleanly when `max_active_master_cues` is full.

### 5.3 Signal Conditioners, Built-In Physical Couplings & Sidechain Ducking

**6-Stage `SignalConditionerDesc` (`detail::stepSignalConditioner`):**
Every `EffectRouteDesc` (reading `19` `EffectChannelId` sources including `16` custom slots) processes signals in strict deterministic order:
1. **Transfer Curve (`evaluateTransferCurve`):** Normalizes $u = \operatorname{clamp01}((x - x_{\min})/(x_{\max} - x_{\min}))$ through `Linear`, `Smoothstep`, `Power` ($u^p$), `Log` ($\log_{10}(1 + 9u)$), or `ThresholdKnee` (quadratic soft-knee transition), then maps to `[outputMin, outputMax]`.
2. **1D Kalman Filter (`enableKalman`):** $P^- = P + Q$, $K = P^- / (P^- + R)$, $\hat{x} \leftarrow \hat{x} + K(z - \hat{x})$, $P \leftarrow (1 - K)P^-$. Cuts high-frequency sensor variance by `> 75%` (Suite 3D).
3. **Asymmetric Attack/Release Envelope (`enableEnvelope`):** $\alpha = 1 - e^{-\Delta t / \tau}$ using `attackTimeSec` when rising and `releaseTimeSec` when falling.
4. **Exact Analytical Critically-Damped 2nd-Order Spring (`enableSpring`, $\zeta = 1.0$, strictly zero overshoot):**
   $$e = e^{-\omega \Delta t}, \quad d_0 = x - x_{\text{target}}, \quad c_2 = v + \omega d_0, \quad
   x' = x_{\text{target}} + (d_0 + c_2 \Delta t) e, \quad v' = (c_2 - \omega(d_0 + c_2 \Delta t)) e.$$
5. **Schmitt Hysteresis Gate (`enableSchmittGate`):** Latches high at `>= schmittRise`, drops low at `<= schmittFall`.
6. **Quantization (`quantizeStep > 1e-6`):** Snaps to `round(val / step) * step`.

**Sidechain Ducking (`SidechainDuckerDesc`):**
Computes overdrive $\text{norm} = \operatorname{clamp01}\!\left(\frac{\max(\text{raw} - \text{threshold}, 0) \cdot \text{ratio}}{\max(1 - \text{threshold}, 0.05)}\right)$, smooths via asymmetric `attackTimeSec` / `releaseTimeSec` into `duckerEnvelopes_[i]`, and applies `delta = env * maxDuckOrBoostAmount`:
- `invertToBoost == 0`: ducks target (`Multiply` by `1 - delta`, or adds `-delta`).
- `invertToBoost == 1`: boosts target (`Multiply` by `1 + delta`, or adds `+delta`).
*Suite 6 proof:* Live `SpeechRms01 = 0.65` simultaneously ducks `MusicStemMasterGain01` (`< 0.45`), boosts `HeroEyeCatchlightBoost` (`> 1.65`), and calms `CameraHandheldTrauma01` (`0.8 -> < 0.30`).

**Built-In Physical Couplings:**
1. **Pupillary Light Reflex (`pupillary_reflex`, Domain 6):** Hill equation $D_{\text{target}} = D_{\min} + \frac{D_{\max} - D_{\min}}{1 + (L_{\text{corneal}} / L_{50})^n}$ ($D_{\min}=2.0\,\text{mm}$, $D_{\max}=7.5\,\text{mm}$, $L_{50}=30\,\text{lux}$, $n=0.45$), filtered with physiological asymmetry $\tau_{\text{constrict}} = 0.25\,\text{s}$ vs. $\tau_{\text{dilate}} = 1.2\,\text{s}$.
2. **Closed-Loop Blast Fan-Out (`blast_fanout`, Domains 1, 5, 6, 7, 8, 9, 11):** When `blastOverpressurePa > 500 Pa`, computes $b = \operatorname{clamp01}((P - 500)/(15000 - 500))$ and pushes `14` synchronized priority-`85` contributions across camera trauma, lighting pendulum impulse, key brownout (`1 - 0.5 b * gridBrownoutDrop`), power-grid voltage drop, EM arc discharge, audio peak SPL boost, haptic rumble, adaptive trigger resistance (`0.85 b`), AI hearing masking, crowd panic, suspicion bias (`0.9 b`), ragdoll stumble impulse, shockwave fan-out, and blood splatter rate (`1 + 2b`).

### 5.4 Closed-Loop Goal Seekers (Middle-Gray PID, Silhouette Contrast, Attention AF, Budget Governor)

All `4` closed-loop controllers (`GoalSeekerKind`) run at Step 8 before `resolveBlendStack()`, with Batch 6 hardening ensuring complete NaN-frame immunity (poisoned `DirectorFrameInput` telemetry never corrupts PID/AF/VRS integrator state), `dt == 0` state hold across pupillary & sidechain envelopes, and `MiddleGrayExposurePid` numerical stability at large timesteps (`dt = 0.20 s`, beyond the `0.153 s` explicit Euler limit) plus clean anti-windup recovery from `+6.0 EV` saturation:

| `GoalSeekerKind` | Feedback Signal(s) | Control Law | Actuated Parameters | Verified Convergence |
| :--- | :--- | :--- | :--- | :--- |
| **`MiddleGrayExposurePid`** | `subjectLuminanceNits` | Velocity-form PID on EV error $\text{err}_{\text{EV}} = \log_2\!\left(\frac{0.18 \cdot L_{\text{white}}}{L_{\text{subj}} \cdot 2^{u}}\right)$ with anti-windup saturation guard (`Kp=10.5`, `Ki=25.0`, `Kd=0.05`, clamp `±6 EV`) | `CameraExposureBiasEv` (`Override`) | Converges to **`18% ± 0.5%`** on both +2 EV bright and -2 EV dim scenes |
| **`SilhouetteContrastSeeker`** | `subjectLuminanceNits`, `backgroundLuminanceNits` | Computes $R = \frac{L_{\text{subj}}(1 + 0.75\Delta_{\text{rim}})}{L_{\text{bg}}(1 - 0.65\Delta_{\text{neg}})}$; integrates rim & negative fill upward when $R < R_{\text{target}}$, relaxes when $R > R_{\text{target}} + 0.25$ | `LightingRimDimmer01` (`Additive`), `HeroRimAccent01` (`Additive`), `LightingNegativeFill01` (`Max`) | Holds effective contrast **`>= 3.5:1`** from flat `1.25:1` input |
| **`AttentionAutoFocusAutoKey`** | `attentionCandidates[0..15]` | Scores $(w_{\text{speech}}\text{speech} + w_{\text{combat}}\text{telegraph})\cdot\text{weight}$; enforces human `reactionLagSec` (`0.18 s`) & `minSwitchHoldSec` (`0.30 s`) before switching; slews distance via $1 - e^{-\omega\Delta t}$ | `CameraFocusDistanceM` (`Override`) + `Domain1::attentionFocusActorId`, `attentionAimTargetCm` | Zero premature snap `< 0.18 s`; smooth handoff between speakers & combat telegraphs |
| **`FrameBudgetLodVrsGovernor`** | `gpuFrameTimeMs`, `targetFrameBudgetMs` | Exponentially smoothed GPU time ($\tau = 0.08\,\text{s}$); ramps `governorPressure01` up at `overRatio > 0.02` (`rate = 2.5`) and relaxes at `overRatio < -0.05` (`rate = 0.6`) | `VrsFoveationStrength01` (`Max`), `ClusterLodBias` (`Additive`), `DynamicResScale` (`Min`) | Smoothly engages under `24 ms > 16.67 ms` load and releases at `9 ms` |

### 5.5 2.0 s Predictive Look-Ahead Horizon & Single-Frame Temporal Cut Flush

`predictHorizon(lookAheadSec, outDirectives)` (`UniversalAutomationDirector.hpp:2165-2276`) inspects both shot-timeline-scheduled `MasterCueDesc` entries (`delta = tEvent - shotTimelineSec <= 2.0 s`) and musical-grid-armed cues (`(scheduledFireSample - samplePosition) / sampleRateHz <= 2.0 s`). It emits zero-alloc `PredictivePrefetchDirective` items of `4` kinds:
1. **`PrefetchWorldChunkAndMips`:** Emitted `2.0 s` before cut with `destinationChunkId` and `destinationPosCm` (`executeThisFrame = 0`), populating `Domain4::nextPrefetchChunkId`, `nextPrefetchPosCm`, and `activePrefetchCount`.
2. **`PrewarmShaderPso`:** ORs `requiredPsoMask` into `Domain4::psoWarmPriorityMask` ahead of the cut so Metal PSO compilation never stalls the cut frame.
3. **`FlushTemporalAndGiHistory`:** Only when `isExactCutFrame == true` (`prevShotTimeSec_ < tEvent && shotTimelineSec >= tEvent`, or immediate/grid-fired `isHardCut == 1`), sets `cutFlushThisFrame_ = true` for **strictly 1 single frame**, asserting `Domain3::taaHistoryReset = 1`, `restirHistoryFlush = 1`, `nrcFastAdaptationFlush = 1`, `giFastAdaptationRate >= 12.0`, and `DirectorStepSummary::cutFlushFrame = 1`.
4. **`TransitionFramePacer`:** Plans upcoming `24 / 60 / 120 fps` cadence transitions (`targetFramePacerFps`) and switches `Domain4::framePacerTargetFps` on the exact cut frame.

### 5.6 Non-Bypassable Final-Stage Safety & Accessibility Governor (ITU-R BT.1702 / WCAG 2.3.1)

`applyFinalSafetyGovernor()` (`UniversalAutomationDirector.hpp:1309-1519`) executes at **Step 14 — unconditionally AFTER Step 13 (`resolveBlendStack`)**. No spatial volume, `MasterCue`, high-priority Remote override (`priority = 500`), or sandboxed VM proposal can override it. Even `setSafetyProfile()` sanitizes all NaN fields to clinical defaults and clamps `maxFlashesPerSec` to `[0.5, 3.0]`.

1. **Photosensitive Strobe & Full-Channel Luminance Flash-Pair Limiter (ITU-R BT.1702 / WCAG 2.3.1, Batch 6 Hardened):**
   - Clamps `LightingStrobeRateHz <= maxFlashesPerSec` (`<= 3.0 Hz`).
   - Evaluates Reinhard-mapped composite luminance $L = \frac{E}{1 + E}$ across all luminous and exposure channels:
     $$E = (0.65\,k + 0.20\,f + 0.15\,w + 0.08\,r + 0.08\,c + 0.08\,b) \cdot 2^{\text{expBias} + \text{dualIsoGain}}$$
     ($k = \text{KeyDimmer}$, $f = \text{FillDimmer}$, $w = \text{LedWallBrightness}$, $r = \text{RimDimmer}$, $c = \text{LedCeilingSoftbox}$, $b = \text{VolumetricBeamIntensity}$, plus unclamped full-trait `CameraExposureBiasEv + CinemaDualIsoGainEv` covering adversarial `+4 <-> -4 EV` and `+4 <-> +12 EV` exposure strobes).
   - Tracks opposing luminance transitions $|\Delta L| \ge \text{flashLuminanceDeltaThreshold}$ (`0.10`) in a `64`-slot rolling ring buffer (`SafetyFlashRuntimeState`) with window length `flashWindowSec = (maxFlashes < 1.0) ? (1.0 / maxFlashes) : 1.0` so sub-1 Hz limits (e.g. `0.5 flashes/sec`) genuinely enforce `<= 1` flash per `2.0 s` window.
   - Whenever `flashesInWindow >= maxFlashesInt`, hard-clamps emitted composite luminance within $\pm 0.45 \cdot \text{threshold}$ of `prevCompositeLum01` by proportionally scaling lighting channels and, if light channels hit trait rails, backing off `CameraExposureBiasEv` and `CinemaDualIsoGainEv`. Verified in Suite 10 & Suite 14 against adversarial `15 Hz` key strobes and `30 Hz` exposure strobes: every sliding window emits `<= 3` flash pairs.
2. **Reduced-Motion Vestibular Clamp (`userReducedMotionFloor_ || remoteReducedMotionRequested_`):**
   - Remote Desk `SetSafetyReducedMotion = 0` can **never** disable an active user `reducedMotionEnabled = 1` accessibility floor (`userReducedMotionFloor_`).
   - `|CameraDutchRollDeg| <= reducedMotionMaxDutchRollDeg` (default `3.0°`)
   - `CameraFovWarpFactor ∈ [1.0 - maxFovWarpDelta, 1.0 + maxFovWarpDelta]` (default `[0.95, 1.05]`)
   - `CameraHandheldTrauma01 <= reducedMotionMaxTrauma01` (default `0.15`)
3. **Ear-Protection Peak-SPL Limiter:** Clamps `AudioMasterPeakSplDb <= maxAudioPeakSplDb` (default `98.0 dB`, valid range `[60, 105]`).
4. **Forced CVD Daltonization Override:** When `cvdMode != CvdAccessibilityMode::None` (`Protanopia`, `Deuteranopia`, `Tritanopia`), unconditionally forces `CvdDaltonizeStrength01 = clamp01(cvdStrength01)` and sets `SafetyGovernorTelemetry::cvdOverrideForced = 1`.

### 5.7 Domain 12: GGPO Rollback, 624 B Persistence Delta, Remote Desk, VM Bridge, Take-Capture & A/B Harness

1. **Deterministic GGPO Rollback Snapshot (`AutomationRollbackSnapshot`, Batch 6 Hardened):**
   `captureRollbackSnapshot(snap)` packs frame index, `totalSimTimeSec`, `TemporalMultiClockState`, volume/marker/trigger bitmasks (`kMaxRollback* = 64`), cooldowns, active trigger actions (`32`), signal conditioner states (`64`), ducker envelopes (`16`), goal-seeker states (`16`, including `smoothedGpuMs`), active MasterCues (`16`), active `remoteOverrides_` and `abProfile_.blend01`, pupillary/hit-stop/decay/track/attention state, `SafetyFlashRuntimeState`, and all `98` `resolvedParams`, sealed by a canonicalized FNV-1a 64-bit checksum (`-0.0` normalized to `+0.0`, covering `shotTimeScale`, `goalSeekerStates`, and `safetyState.initialized`). `restoreRollbackSnapshot(snap)` verifies `magic == 0x5341524Fu` (`'ORAS'`), `version == 1`, checksum, and bounds on `ringHead`, `ringCount`, `activeCueCount`, `activeTriggerActionCount`, and `remoteOverrideCount` before mutating state — corrupted/OOB snapshots return `false` untouched, and valid restores flush pending remote command queues and VM proposals so future state never leaks backward.
2. **624-Byte Little-Endian Persistence Delta (`AutomationPersistenceDelta`, `kPersistenceDeltaWireBytes = 624u`):**
   Zero-allocation wire format for `AtomicSaveJournal` / save-game integration (`exportPersistenceDelta`, `importPersistenceDelta`, `serializePersistenceDelta`, `deserializePersistenceDelta`); `importPersistenceDelta` validates checksum integrity and rejects non-finite blackboard entries:

   | Byte Offset | Size | Field | Type | Semantics |
   | :---: | ---: | :--- | :--- | :--- |
   | `0x000..0x003` | `4 B` | `magic` | `uint32_t` LE | `0x4441524Fu` (`'ORAD'`) |
   | `0x004..0x007` | `4 B` | `version`, `flags` | `2 × uint16_t` LE | `version = 1u`, reserved flags |
   | `0x008..0x027` | `32 B` | `oneShotTriggerFiredBits[4]` | `4 × uint64_t` LE | Persistent 256-bit one-shot trigger fired mask |
   | `0x028..0x047` | `32 B` | `oneShotMarkerFiredBits[4]` | `4 × uint64_t` LE | Persistent 256-bit one-shot marker fired mask |
   | `0x048..0x057` | `16 B` | `worldTimeOfDayHours`, `accumulatedDecaySec` | `2 × double` LE | Diurnal clock & accumulated material decay seconds |
   | `0x058..0x063` | `12 B` | `savedWetness01`, `savedOceanBeaufort`, `savedPowerGridVoltage01` | `3 × float` LE | Environmental continuity state |
   | `0x064..0x067` | `4 B` | `blackboardCount` | `uint32_t` LE | Active entries `[0..32]` |
   | `0x068..0x267` | `512 B` | `blackboard[32]` | `32 × 16 B` LE | `keyHash (8 B)` + `value (4 B)` + `flags (4 B)`; unused slots zeroed |
   | `0x268..0x26F` | `8 B` | `checksumFnv64` | `uint64_t` LE | FNV-1a 64-bit over bytes `0x000..0x267` (`616 B`) |

3. **Live `Engine/Remote` Show-Control Desk (`parseRemoteCommandText`, Batch 6 Hardened):**
   Zero-allocation stack-only command parser enforcing exact token arity and rejecting `+Inf` float narrowing (`1e300`), supporting `8` text verbs (plus programmatic `SetSafetyReducedMotion` subject to `userReducedMotionFloor_`):
   - `SET_PARAM <paramIdx 0..97> <floatVal>` (installs priority `220` override)
   - `CLEAR_PARAM <paramIdx>` · `CLEAR_OVERRIDES`
   - `FIRE_CUE <cueId>` · `INTERRUPT_CUE <cueId>`
   - `SCRUB <sec >= 0>` · `TIME_SCALE <scale >= 0>` · `AB_BLEND <blend01>`
4. **Sandboxed Modding VM Bridge (`submitVmProposal`, Batch 6 Hardened):**
   Validates (1) `vmBridge.enabled`, (2) `VmAutomationCap::WriteAutomationSignal` bit present and all requested bits subset of `allowedCapabilityMask` (valid range `[0, 7]`, default `7 = Write | TriggerCue | ReadTelemetry`), (3) `param < 98` and not one of the 5 blocked engine-control parameters (`TemporalHistoryResetFlag`, `FramePacerTargetFps`, `DynamicResScale`, `HitStopRemainingMs`, `TakeCaptureActive01`, rejected with `CapabilityDenied`), (4) valid `BlendMode` enum, finite `value`, and `weight ∈ [0, 1]`, (5) overflow-safe per-frame gas metering (`cost <= gasBudgetPerFrame - vmGasConsumedFrame_`, rejecting `UINT32_MAX` wraparound attacks with `OutOfGas`), and (6) `vmProposals_.size() < maxVmProposalsPerFrame` (`32`). Clamps VM priority to `<= 150` (strictly below Remote Desk priority `200`). Returns typed `VmBridgeStatus` (`Ok`, `Disabled`, `CapabilityDenied`, `OutOfGas`, `NonFiniteRejected`, `InvalidParam`, `QueueFull`). Gas resets to `0` at end of every `step()`, and `unbindDomainPort()` / `shutdown()` cleanly null callback pointers and reset take-capture / gas state.
5. **Zero-Alloc Take-Capture & Scrubbing:** `beginTakeRecording()` / `endTakeRecording()` captures up to `max_take_frames` (`600`) `AutomationTakeFrame` records (timestamp, `musicSamplePos`, `stateChecksumFnv64`, all `98` params). `replayTakeFrame(idx, out)` and `scrubTakeToTime(sec, out)` retrieve bit-exact recorded frames with zero allocations.
6. **`OrraDag` A/B Look Comparison Harness (`AbAutomationProfileSpec`):** Supports `Off`, `ProfileA`, `ProfileB`, and `Crossfade` (`blend01 ∈ [0, 1]`, up to `16` entries per profile), blending physically via `blendScalarPhysical()` and reporting `abMaxParamDelta` in `Domain12SyncControlOutput`.

---

## 6. Complete Mirrored JSON Configuration Reference Tables

All three schemas are registered via `ORRA_REGISTER_CONFIG_SCHEMA_TRAITS` in [`ConfigBootstrap.hpp`](../../Core/ConfigBootstrap.hpp) and parsed strictly by `engine::core::ConfigReader` with `r.finishStrict()`.

### 6.1 `camera_track_automation_config.json` (`"Camera/TracksAndFollow/CameraTrackAutomation"`)

File: [`OrraMetal/Engine/Config/Camera/TracksAndFollow/camera_track_automation_config.json`](../../Config/Camera/TracksAndFollow/camera_track_automation_config.json) (`43` leaf keys)

| JSON Path | C++ Field (`CameraTrackAutomationConfig`) | Type | Default | Valid Range / Invariant | Runtime Effect |
| :--- | :--- | :--- | :---: | :--- | :--- |
| `schema_version` | `schemaVersion` | `uint32_t` | `1` | Exact `1` | Strict schema check |
| `enabled_by_default` | `enabledByDefault` | `bool` | `true` | `bool` | Initial `enabled_` gate |
| `capacities.max_lanes` | `capacities.maxLanes` | `uint32_t` | `64` | `>= 1` | Pre-reserved curve lane cap |
| `capacities.max_keyframes_per_lane` | `capacities.maxKeyframesPerLane` | `uint32_t` | `256` | `>= 2` | Pre-reserved keyframes per lane |
| `capacities.max_spatial_volumes` | `capacities.maxSpatialVolumes` | `uint32_t` | `64` | `>= 1` | Pre-reserved 3D SDF volumes |
| `capacities.max_track_markers` | `capacities.maxTrackMarkers` | `uint32_t` | `128` | `>= 1` | Pre-reserved spline/time markers |
| `capacities.max_trigger_rules` | `capacities.maxTriggerRules` | `uint32_t` | `64` | `>= 1` | Pre-reserved event/trigger rules |
| `capacities.max_active_trigger_actions` | `capacities.maxActiveTriggerActions` | `uint32_t` | `32` | `>= 1` | Concurrent timed trigger actions |
| `capacities.max_effect_bindings` | `capacities.maxEffectBindings` | `uint32_t` | `64` | `>= 1` | Pre-reserved Pillar-4 effect bindings |
| `capacities.cue_queue_capacity` | `capacities.cueQueueCapacity` | `uint32_t` | `128` | `>= 4` | Capacity for emitted/incoming cues & named events |
| `focus_servo.enable_servo_dynamics` | `focusServo.enableServoDynamics` | `bool` | `true` | `bool` | Enables Preston FIZ motor slew & backlash |
| `focus_servo.barrel_total_sweep_deg` | `focusServo.barrelTotalSweepDeg` | `float` | `270.0` | `[10.0, 1080.0]` | Total mechanical focus ring rotation (`deg`) |
| `focus_servo.barrel_min_diopter` | `focusServo.barrelMinDiopter` | `float` | `0.0` | `[0.0, 10.0]`, `< max` | Far-stop diopter ($0 = \infty$) |
| `focus_servo.barrel_max_diopter` | `focusServo.barrelMaxDiopter` | `float` | `4.0` | `[0.1, 20.0]`, `> min` | Close-focus diopter ($4.0\,\text{D} = 0.25\,\text{m}$) |
| `focus_servo.max_gear_velocity_deg_per_sec` | `focusServo.maxGearVelocityDegPerSec` | `float` | `360.0` | `[1.0, 7200.0]` | Maximum motor angular speed (`deg/s`) |
| `focus_servo.max_gear_accel_deg_per_sec2` | `focusServo.maxGearAccelDegPerSec2` | `float` | `1800.0` | `[1.0, 100000.0]` | Maximum motor angular acceleration (`deg/s²`) |
| `focus_servo.gear_backlash_deg` | `focusServo.gearBacklashDeg` | `float` | `0.35` | `[0.0, 15.0]` | Full mechanical gear play deadband (`deg`) |
| `focus_servo.focus_breathing_coeff` | `focusServo.focusBreathingCoeff` | `float` | `0.0` | `[0.0, 5.0]` | Breathing gain $b$ in $f(1 + b f_m / d_m)$ |
| `focus_servo.compensate_focus_breathing` | `focusServo.compensateFocusBreathing` | `bool` | `false` | `bool` | Auto-inverts breathing on nominal focal length |
| `autofocus.predictive_lead_sec` | `autofocus.predictiveLeadSec` | `float` | `0.06` | `[0.0, 1.0]` | Velocity lead horizon for `ContinuousSubjectAF` |
| `autofocus.occlusion_grace_hold_sec` | `autofocus.occlusionGraceHoldSec` | `float` | `0.25` | `[0.0, 5.0]` | Hold window preventing hunting on pass-by occluders |
| `autofocus.occlusion_depth_jump_threshold_m` | `autofocus.occlusionDepthJumpThresholdM` | `float` | `1.0` | `[0.05, 100.0]` | Depth-sensor delta flagging foreground occlusion |
| `autofocus.spline_handoff_duration_sec` | `autofocus.splineHandoffDurationSec` | `float` | `0.45` | `[0.01, 10.0]` | Quintic diopter handoff duration to spline focus |
| `autofocus.tracking_omega` | `autofocus.trackingOmega` | `float` | `16.0` | `[0.5, 120.0]` | Exponential diopter tracking bandwidth (`rad/s`) |
| `scheimpflug.max_tilt_deg` | `scheimpflug.maxTiltDeg` | `float` | `25.0` | `[0.5, 60.0]` | Vertical lens tilt clamp (`±deg`) |
| `scheimpflug.max_swing_deg` | `scheimpflug.maxSwingDeg` | `float` | `25.0` | `[0.5, 60.0]` | Horizontal lens swing clamp (`±deg`) |
| `scheimpflug.min_determinant` | `scheimpflug.minDeterminant` | `double` | `1e-7` | `[1e-12, 1e-2]` | Singularity guard rejecting collinear 3-pt inputs |
| `dolly_zoom.min_focal_length_mm` | `dollyZoom.minFocalLengthMm` | `float` | `12.0` | `[8.0, 600.0]`, `<= max` | Lower focal length rail for Vertigo solver |
| `dolly_zoom.max_focal_length_mm` | `dollyZoom.maxFocalLengthMm` | `float` | `600.0` | `[8.0, 600.0]`, `>= min` | Upper focal length rail for Vertigo solver |
| `exposure_lock.default_optical_transmission` | `exposureLock.opticalTransmission` | `float` | `0.92` | `[0.25, 1.0]` | Lens transmission $\tau$ for $T = N / \sqrt{\tau}$ |
| `exposure_lock.default_frame_rate_fps` | `exposureLock.frameRateFps` | `float` | `24.0` | `[1.0, 240.0]` | Frame rate for shutter exposure time $t$ |
| `exposure_lock.min_iso` | `exposureLock.minIso` | `float` | `50.0` | `[12.5, 409600.0]`, `<= max` | Lower ISO rail for EV-lock cascade |
| `exposure_lock.max_iso` | `exposureLock.maxIso` | `float` | `102400.0` | `[12.5, 409600.0]`, `>= min` | Upper ISO rail for EV-lock cascade |
| `exposure_lock.min_nd_stops` | `exposureLock.minNdStops` | `float` | `0.0` | `[0.0, 12.0]`, `<= max` | Lower variable ND rail (stops) |
| `exposure_lock.max_nd_stops` | `exposureLock.maxNdStops` | `float` | `10.0` | `[0.0, 12.0]`, `>= min` | Upper variable ND rail (stops) |
| `exposure_lock.min_shutter_angle_deg` | `exposureLock.minShutterAngleDeg` | `float` | `11.25` | `[0.1, 360.0]`, `<= max` | Lower rotary shutter rail (`deg`) |
| `exposure_lock.max_shutter_angle_deg` | `exposureLock.maxShutterAngleDeg` | `float` | `360.0` | `[0.1, 360.0]`, `>= min` | Upper rotary shutter rail (`deg`) |
| `exposure_lock.priority_chain` | `exposureLock.priorityChain` | `string[3]` | `["iso","variable_nd","shutter_angle"]` | Length `3`; values in `{"none","iso","variable_nd","shutter_angle"}` | Ordered EV-lock compensator cascade |
| `spatial_volumes.default_feather_margin_cm` | `spatialVolumes.defaultFeatherMarginCm` | `float` | `150.0` | `[0.0, 10000.0]` | Default volume feather width (`cm`) |
| `spatial_volumes.activation_epsilon` | `spatialVolumes.activationEpsilon` | `float` | `0.0001` | `[1e-7, 0.25]` | Weight threshold for volume enter/exit & blending |
| `spatial_volumes.default_corridor_samples` | `spatialVolumes.defaultCorridorSamples` | `uint32_t` | `24` | `>= 4` | Coarse spline samples for `SplineCorridor` SDF |
| `temporal.default_bpm` | `temporal.defaultBpm` | `float` | `120.0` | `[10.0, 400.0]` | Default musical beat clock BPM |
| `temporal.default_time_of_day_hours` | `temporal.defaultTimeOfDayHours` | `double` | `12.0` | `[0.0, 24.0]` | Initial 24 h diurnal clock |

### 6.2 `lighting_track_and_automation_config.json` (`"Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation"`)

File: [`OrraMetal/Engine/Config/Render/Lighting/TracksAndAutomation/lighting_track_and_automation_config.json`](../../Config/Render/Lighting/TracksAndAutomation/lighting_track_and_automation_config.json) (`63` leaf keys)

| JSON Path | C++ Field (`LightingTrackAndAutomationConfig`) | Type | Default | Valid Range / Invariant | Runtime Effect |
| :--- | :--- | :--- | :---: | :--- | :--- |
| `schema_version` | *(checked)* | `uint32_t` | `1` | Exact `1` | Strict schema check |
| `max_rigs` | `maxRigs` | `uint32_t` | `128` | `>= 1` | Pre-reserved lighting rigs, states & DMX channels |
| `max_automation_lanes` | `maxAutomationLanes` | `uint32_t` | `256` | `>= 1` | Pre-reserved keyframe lanes |
| `max_spatial_volumes` | `maxSpatialVolumes` | `uint32_t` | `64` | `>= 1` | Pre-reserved 3D SDF lighting volumes |
| `max_triggers` | `maxTriggers` | `uint32_t` | `128` | `>= 1` | Pre-reserved trigger rules |
| `max_dmx_cues` | `maxDmxCues` | `uint32_t` | `128` | `>= 1` | Pre-reserved DMX cues (`4×` target slots reserved) |
| `max_effect_bindings` | `maxEffectBindings` | `uint32_t` | `128` | `>= 1` | Pre-reserved Pillar-4 effect bindings |
| `max_cue_event_queue` | `maxCueEventQueue` | `uint32_t` | `128` | `>= 4` | Pre-reserved emitted cue event queue |
| `track_rig.default_trolley_speed_cm_per_sec` | `trackRig.defaultTrolleySpeedCmPerSec` | `float` | `150.0` | `[0.1, 50000.0]` | Default dolly/trolley speed (`cm/s`) |
| `track_rig.ease_in_fraction` | `trackRig.easeInFraction` | `float` | `0.15` | `[0.0, 0.49]`, `in+out <= 0.98` | Eased normalized trolley acceleration fraction |
| `track_rig.ease_out_fraction` | `trackRig.easeOutFraction` | `float` | `0.15` | `[0.0, 0.49]`, `in+out <= 0.98` | Eased normalized trolley deceleration fraction |
| `track_rig.projected_search_window_cm` | `trackRig.projectedSearchWindowCm` | `float` | `350.0` | `[10.0, 50000.0]` | Hairpin-safe windowed projection half-span (`cm`) |
| `track_rig.projected_coarse_samples` | `trackRig.projectedCoarseSamples` | `uint32_t` | `24` | `>= 4` | Coarse Hermite samples inside search window |
| `track_rig.projected_golden_iterations` | `trackRig.projectedGoldenIterations` | `uint32_t` | `12` | `>= 2` | Golden-section refinement steps |
| `track_rig.projected_max_step_cm` | `trackRig.projectedMaxStepCm` | `float` | `45.0` | `[1.0, 5000.0]` | Max overhead cart displacement per frame (`cm`) |
| `track_rig.projected_tracking_omega` | `trackRig.projectedTrackingOmega` | `float` | `10.0` | `[0.5, 100.0]` | Critically-damped cart tracking bandwidth (`rad/s`) |
| `track_rig.projected_deadband_cm` | `trackRig.projectedDeadbandCm` | `float` | `3.0` | `[0.0, 200.0]` | Idle micro-chatter deadband (`cm`) |
| `track_rig.crane_min_ground_clearance_cm` | `trackRig.craneMinGroundClearanceCm` | `float` | `60.0` | `[5.0, 1000.0]` | Minimum Condor crane height above `groundHeightCm` |
| `track_rig.crane_blend_omega` | `trackRig.craneBlendOmega` | `float` | `3.0` | `[0.1, 50.0]` | Condor crane extension spring bandwidth (`rad/s`) |
| `follow_rig.default_rembrandt_azimuth_deg` | `followRig.defaultRembrandtAzimuthDeg` | `float` | `45.0` | `[-180.0, 180.0]` | Default Rembrandt key azimuth (`deg`) |
| `follow_rig.default_rembrandt_elevation_deg` | `followRig.defaultRembrandtElevationDeg` | `float` | `35.0` | `[-85.0, 85.0]` | Default Rembrandt key elevation (`deg`) |
| `follow_rig.default_rembrandt_distance_cm` | `followRig.defaultRembrandtDistanceCm` | `float` | `240.0` | `[20.0, 10000.0]` | Default Rembrandt standoff (`cm`) |
| `follow_rig.default_rim_azimuth_offset_deg` | `followRig.defaultRimAzimuthOffsetDeg` | `float` | `155.0` | `[-180.0, 180.0]` | Default rim backlight azimuth offset (`deg`) |
| `follow_rig.default_rim_elevation_deg` | `followRig.defaultRimElevationDeg` | `float` | `30.0` | `[-85.0, 85.0]` | Default rim elevation (`deg`) |
| `follow_rig.default_rim_distance_cm` | `followRig.defaultRimDistanceCm` | `float` | `220.0` | `[20.0, 10000.0]` | Default rim standoff (`cm`) |
| `follow_rig.default_eye_catchlight_distance_cm` | `followRig.defaultEyeCatchlightDistanceCm` | `float` | `140.0` | `[15.0, 5000.0]` | Reference catchlight standoff (`cm`) |
| `follow_rig.default_follow_omega` | `followRig.defaultFollowOmega` | `float` | `12.0` | `[0.0, 200.0]` | Follow rig spring bandwidth (`0` = kinematic lock) |
| `follow_rig.collision_pull_in_margin_cm` | `followRig.collisionPullInMarginCm` | `float` | `20.0` | `[0.0, 500.0]` | Wall clearance margin on collision pull-in (`cm`) |
| `follow_rig.min_standoff_distance_cm` | `followRig.minStandoffDistanceCm` | `float` | `35.0` | `[5.0, 1000.0]` | Minimum safe distance from subject (`cm`) |
| `follow_rig.pendulum_length_cm` | `followRig.pendulumLengthCm` | `float` | `45.0` | `[5.0, 1000.0]` | Default lantern pendulum rod length (`cm`) |
| `follow_rig.pendulum_damping_ratio` | `followRig.pendulumDampingRatio` | `float` | `0.18` | `[0.01, 5.0]` | Pendulum viscous damping ratio $\zeta$ |
| `follow_rig.pendulum_max_angle_deg` | `followRig.pendulumMaxAngleDeg` | `float` | `55.0` | `[5.0, 89.0]` | Maximum pendulum swing clamp (`±deg`) |
| `yoke_servo.default_max_pan_speed_deg_per_sec` | `yokeServo.defaultMaxPanSpeedDegPerSec` | `float` | `180.0` | `[1.0, 2000.0]` | Default moving-head pan speed cap (`deg/s`) |
| `yoke_servo.default_max_tilt_speed_deg_per_sec` | `yokeServo.defaultMaxTiltSpeedDegPerSec` | `float` | `150.0` | `[1.0, 2000.0]` | Default moving-head tilt speed cap (`deg/s`) |
| `yoke_servo.default_max_pan_accel_deg_per_sec2` | `yokeServo.defaultMaxPanAccelDegPerSec2` | `float` | `540.0` | `[1.0, 20000.0]` | Default moving-head pan accel cap (`deg/s²`) |
| `yoke_servo.default_max_tilt_accel_deg_per_sec2` | `yokeServo.defaultMaxTiltAccelDegPerSec2` | `float` | `480.0` | `[1.0, 20000.0]` | Default moving-head tilt accel cap (`deg/s²`) |
| `yoke_servo.default_pan_limit_min_deg` | `yokeServo.defaultPanLimitMinDeg` | `float` | `-270.0` | `[-720.0, 0.0]` | Lower yoke pan hard stop (`deg`) |
| `yoke_servo.default_pan_limit_max_deg` | `yokeServo.defaultPanLimitMaxDeg` | `float` | `270.0` | `[0.0, 720.0]` | Upper yoke pan hard stop (`deg`) |
| `yoke_servo.default_tilt_limit_min_deg` | `yokeServo.defaultTiltLimitMinDeg` | `float` | `-120.0` | `[-180.0, 0.0]` | Lower yoke tilt hard stop (`deg`) |
| `yoke_servo.default_tilt_limit_max_deg` | `yokeServo.defaultTiltLimitMaxDeg` | `float` | `120.0` | `[0.0, 180.0]` | Upper yoke tilt hard stop (`deg`) |
| `photometrics.tungsten_tau_heat_sec` | `photometrics.tungstenTauHeatSec` | `float` | `0.085` | `[0.001, 10.0]` | Tungsten filament heat-up time constant (`s`) |
| `photometrics.tungsten_tau_cool_sec` | `photometrics.tungstenTauCoolSec` | `float` | `0.28` | `[0.001, 10.0]` | Tungsten filament cooling afterglow constant (`s`) |
| `photometrics.tungsten_full_cct_k` | `photometrics.tungstenFullCctK` | `float` | `3200.0` | `[2000.0, 6500.0]`, `> minGlow` | Full-power tungsten CCT (`K`) |
| `photometrics.tungsten_min_glow_cct_k` | `photometrics.tungstenMinGlowCctK` | `float` | `1850.0` | `[1200.0, 3000.0]`, `< full` | Low-ember dimmed tungsten CCT (`K`) |
| `photometrics.tungsten_warm_shift_exponent` | `photometrics.tungstenWarmShiftExponent` | `float` | `0.65` | `[0.1, 3.0]` | Filament dim-to-warm curve exponent $\gamma$ |
| `photometrics.hmi_ramp_tau_sec` | `photometrics.hmiRampTauSec` | `float` | `0.35` | `[0.001, 30.0]` | HMI discharge ballast ramp constant (`s`) |
| `photometrics.default_max_fixture_candela` | `photometrics.defaultMaxFixtureCandela` | `float` | `500000.0` | `[1.0, 1e9]` | Hardware ceiling for constant-lux & ratio locks (`cd`) |
| `photometrics.default_key_to_fill_ratio` | `photometrics.defaultKeyToFillRatio` | `float` | `4.0` | `[1.0, 64.0]` | Default contrast ratio lock ($4:1$) |
| `photometrics.min_color_temp_k` | `photometrics.minColorTempK` | `float` | `1800.0` | `[1000.0, 5000.0]`, `< max` | Lower global CCT clamp (`K`) |
| `photometrics.max_color_temp_k` | `photometrics.maxColorTempK` | `float` | `15000.0` | `[6000.0, 30000.0]`, `> min` | Upper global CCT clamp (`K`) |
| `dmx_show_control.default_up_fade_sec` | `dmxShowControl.defaultUpFadeSec` | `float` | `2.0` | `[0.0, 600.0]` | Default cue UpFade duration (`s`) |
| `dmx_show_control.default_down_fade_sec` | `dmxShowControl.defaultDownFadeSec` | `float` | `3.0` | `[0.0, 600.0]` | Default cue DownFade duration (`s`) |
| `dmx_show_control.default_dimmer_curve` | `dmxShowControl.defaultDimmerCurve` | `string` | `"cie_1931_perceptual"` | `"linear"`, `"s_curve"`, `"cie_1931_perceptual"`, `"square_law"` | Default DMX dimmer transfer curve |
| `dmx_show_control.allow_auto_follow` | `dmxShowControl.allowAutoFollow` | `bool` | `true` | `bool` | Enables automatic `autoFollowSec -> nextCueId` chaining |
| `dmx_show_control.blackout_fade_sec` | `dmxShowControl.blackoutFadeSec` | `float` | `0.0` | `[0.0, 60.0]` | Linear ramp duration for `blackoutGain_` down/up transitions (`s`; `0.0` = instant cut) |
| `spatial_volumes.default_feather_margin_cm` | `spatialVolumes.defaultFeatherMarginCm` | `float` | `150.0` | `[0.0, 10000.0]` | Default lighting volume feather width (`cm`) |
| `spatial_volumes.blend_epsilon` | `spatialVolumes.blendEpsilon` | `float` | `0.0001` | `[1e-7, 0.1]` | Minimum weight to emit volume param blend op |
| `spatial_volumes.corridor_projection_samples` | `spatialVolumes.corridorProjectionSamples` | `uint32_t` | `24` | `>= 4` | Coarse samples for `SplineCorridor` volume SDF |
| `effect_automation.default_attack_sec` | `effectAutomation.defaultAttackSec` | `float` | `0.05` | `[0.0, 30.0]` | Default Pillar-4 envelope attack time (`s`) |
| `effect_automation.default_release_sec` | `effectAutomation.defaultReleaseSec` | `float` | `0.35` | `[0.0, 60.0]` | Default Pillar-4 envelope release time (`s`) |
| `effect_automation.brownout_nominal_voltage_01` | `effectAutomation.brownoutNominalVoltage01` | `float` | `1.0` | `[0.5, 1.5]`, `> critical` | Nominal power-grid reference voltage |
| `effect_automation.brownout_critical_voltage_01` | `effectAutomation.brownoutCriticalVoltage01` | `float` | `0.65` | `[0.05, 0.99]`, `< nominal` | Critical brownout voltage reference |
| `effect_automation.blast_impulse_scale` | `effectAutomation.blastImpulseScale` | `float` | `0.00018` | `[0.0, 1.0]` | Scales blast Pa surges into pendulum angular velocity |

### 6.3 `universal_automation_director_config.json` (`"Core/Automation/UniversalAutomationDirector"`)

File: [`OrraMetal/Engine/Config/Core/Automation/universal_automation_director_config.json`](../../Config/Core/Automation/universal_automation_director_config.json) (`57` leaf keys)

| JSON Path | C++ Field (`UniversalAutomationDirectorConfig`) | Type | Default | Valid Range / Invariant | Runtime Effect |
| :--- | :--- | :--- | :---: | :--- | :--- |
| `schema_version` | `schemaVersion` | `uint32_t` | `1` | Exact `1` | Strict schema check |
| `enabled` | `enabled` | `bool` | `true` | `bool` | `false` skips all arena reserves (`0 B`, `0` allocs) |
| `capacities.max_spatial_volumes` | `capacities.maxSpatialVolumes` | `uint32_t` | `64` | `[1, 1024]` | Pre-reserved Pillar-1 volumes |
| `capacities.max_landmarks` | `capacities.maxLandmarks` | `uint32_t` | `32` | `[1, 1024]` | Pre-reserved world landmarks |
| `capacities.max_track_markers` | `capacities.maxTrackMarkers` | `uint32_t` | `64` | `[1, 1024]` | Pre-reserved track/time markers |
| `capacities.max_trigger_rules` | `capacities.maxTriggerRules` | `uint32_t` | `64` | `[1, 1024]` | Pre-reserved trigger rules (`pendingEvents_` reserves `max(2×, 64)`) |
| `capacities.max_active_trigger_actions` | `capacities.maxActiveTriggerActions` | `uint32_t` | `32` | `[1, 512]` | Concurrent active trigger envelopes |
| `capacities.max_timeline_lanes` | `capacities.maxTimelineLanes` | `uint32_t` | `64` | `[1, 1024]` | Pre-reserved Pillar-3 timeline lanes |
| `capacities.max_keyframes_per_lane` | `capacities.maxKeyframesPerLane` | `uint32_t` | `128` | `[2, 4096]` | Contiguous keyframe stride per lane |
| `capacities.max_effect_routes` | `capacities.maxEffectRoutes` | `uint32_t` | `64` | `[1, 1024]` | Pre-reserved Pillar-4 signal routes |
| `capacities.max_sidechain_duckers` | `capacities.maxSidechainDuckers` | `uint32_t` | `16` | `[1, 256]` | Pre-reserved sidechain duckers/boosters |
| `capacities.max_goal_seekers` | `capacities.maxGoalSeekers` | `uint32_t` | `16` | `[1, 128]` | Pre-reserved closed-loop Goal Seekers |
| `capacities.max_master_cues` | `capacities.maxMasterCues` | `uint32_t` | `32` | `[1, 512]` | Pre-reserved `MasterCueDesc` descriptors |
| `capacities.max_master_cue_targets` | `capacities.maxMasterCueTargets` | `uint32_t` | `256` | `[1, 8192]` | Flat channel target pool across all MasterCues |
| `capacities.max_active_master_cues` | `capacities.maxActiveMasterCues` | `uint32_t` | `16` | `[1, 128]` | Concurrent armed or active MasterCues |
| `capacities.max_horizon_directives` | `capacities.maxHorizonDirectives` | `uint32_t` | `32` | `[1, 512]` | Max predictive directives emitted per frame |
| `capacities.max_blend_contributions` | `capacities.maxBlendContributions` | `uint32_t` | `512` | `[16, 16384]` | Blend-stack scratch cap per frame |
| `capacities.max_remote_overrides` | `capacities.maxRemoteOverrides` | `uint32_t` | `32` | `[1, 512]` | Max active Remote Desk overrides & queue depth |
| `capacities.max_vm_proposals_per_frame` | `capacities.maxVmProposalsPerFrame` | `uint32_t` | `32` | `[1, 512]` | Max sandboxed VM proposals queued per frame |
| `capacities.max_take_frames` | `capacities.maxTakeFrames` | `uint32_t` | `600` | `[1, 36000]` | Pre-reserved zero-alloc Take-Capture ring (`10 s @ 60 fps`) |
| `temporal.default_bpm` | `temporal.defaultBpm` | `float` | `120.0` | `[20.0, 360.0]` | Initial musical clock tempo (BPM) |
| `temporal.default_sample_rate_hz` | `temporal.defaultSampleRateHz` | `uint32_t` | `48000` | `[8000, 384000]` | Audio clock sample rate (`Hz`) |
| `temporal.default_beats_per_bar` | `temporal.defaultBeatsPerBar` | `uint32_t` | `4` | `[1, 16]` | Time-signature numerator (beats per bar) |
| `temporal.default_subdivisions_per_beat` | `temporal.defaultSubdivisionsPerBeat` | `uint32_t` | `4` | `[1, 16]` | Subdivisions per beat (`4` = 16th notes) |
| `temporal.default_world_time_of_day_hours` | `temporal.defaultWorldTimeOfDayHours` | `double` | `12.0` | `[0.0, 24.0]` | Initial 24 h diurnal clock |
| `temporal.default_look_ahead_horizon_sec` | `temporal.defaultLookAheadHorizonSec` | `double` | `2.0` | `[0.05, 30.0]` | Predictive prefetch & PSO warm look-ahead window (`s`) |
| `pupillary_reflex.enabled` | `pupillaryReflex.enabled` | `bool` | `true` | `bool` | Enables built-in Domain-6 Hill pupillary reflex |
| `pupillary_reflex.min_diameter_mm` | `pupillaryReflex.minDiameterMm` | `float` | `2.0` | `[1.5, 6.0]`, `< max` | Bright-adapted constricted pupil diameter (`mm`) |
| `pupillary_reflex.max_diameter_mm` | `pupillaryReflex.maxDiameterMm` | `float` | `7.5` | `[3.0, 9.0]`, `> min` | Dark-adapted dilated pupil diameter (`mm`) |
| `pupillary_reflex.half_saturation_lux` | `pupillaryReflex.halfSaturationLux` | `float` | `30.0` | `[0.1, 10000.0]` | Hill midpoint illuminance $L_{50}$ (`lux`) |
| `pupillary_reflex.hill_exponent` | `pupillaryReflex.hillExponent` | `float` | `0.45` | `[0.1, 3.0]` | Hill slope exponent $n$ |
| `pupillary_reflex.constrict_tau_sec` | `pupillaryReflex.constrictTauSec` | `float` | `0.25` | `[0.02, 5.0]` | Fast constriction time constant (`s`) |
| `pupillary_reflex.dilate_tau_sec` | `pupillaryReflex.dilateTauSec` | `float` | `1.2` | `[0.05, 15.0]` | Slow dark-adaptation dilation constant (`s`) |
| `blast_fanout.enabled` | `blastFanout.enabled` | `bool` | `true` | `bool` | Enables built-in 14-channel closed-loop blast fan-out |
| `blast_fanout.overpressure_threshold_pa` | `blastFanout.overpressureThresholdPa` | `float` | `500.0` | `[1.0, 100000.0]`, `< ref` | Activation threshold (`Pa`) |
| `blast_fanout.overpressure_reference_pa` | `blastFanout.overpressureReferencePa` | `float` | `15000.0` | `[10.0, 500000.0]`, `> thresh` | Full-scale `b = 1.0` reference pressure (`Pa`) |
| `blast_fanout.camera_trauma_gain` | `blastFanout.cameraTraumaGain` | `float` | `1.25` | `[0.0, 5.0]` | Additive `CameraHandheldTrauma01` gain |
| `blast_fanout.lighting_pendulum_gain` | `blastFanout.lightingPendulumGain` | `float` | `6.5` | `[0.0, 20.0]` | Additive `LightingPendulumImpulse` gain |
| `blast_fanout.grid_brownout_drop` | `blastFanout.gridBrownoutDrop` | `float` | `0.55` | `[0.0, 1.0]` | Power-grid drop & half-scale key dimmer sag |
| `blast_fanout.em_arc_gain` | `blastFanout.emArcGain` | `float` | `0.9` | `[0.0, 2.0]` | `EmArcDischarge01` surge gain |
| `blast_fanout.audio_spl_boost_db` | `blastFanout.audioSplBoostDb` | `float` | `35.0` | `[0.0, 80.0]` | Additive `AudioMasterPeakSplDb` boost (subject to Safety cap) |
| `blast_fanout.haptic_rumble_gain` | `blastFanout.hapticRumbleGain` | `float` | `1.0` | `[0.0, 2.0]` | `HapticRumbleIntensity01` impulse gain |
| `blast_fanout.ai_hearing_mask_db` | `blastFanout.aiHearingMaskDb` | `float` | `60.0` | `[0.0, 90.0]` | `AiHearingMaskingDb` masking surge |
| `blast_fanout.ai_crowd_panic_gain` | `blastFanout.aiCrowdPanicGain` | `float` | `0.95` | `[0.0, 2.0]` | `AiCrowdPanicWave01` panic wave gain |
| `blast_fanout.ragdoll_stumble_ns` | `blastFanout.ragdollStumbleNs` | `float` | `320.0` | `[0.0, 500.0]` | `RagdollStumbleImpulseNs` physics knockback (`N·s`) |
| `safety_governor.max_flashes_per_sec` | `safetyGovernor.maxFlashesPerSec` | `float` | `3.0` | `[0.5, 3.0]` | Hard ITU-R BT.1702 / WCAG 2.3.1 ceiling |
| `safety_governor.flash_luminance_delta_threshold` | `safetyGovernor.flashLuminanceDeltaThreshold` | `float` | `0.1` | `[0.02, 0.5]` | Opposing luminance delta defining a flash pair |
| `safety_governor.max_audio_peak_spl_db` | `safetyGovernor.maxAudioPeakSplDb` | `float` | `98.0` | `[60.0, 105.0]` | Hard ear-protection SPL ceiling (`dB`) |
| `safety_governor.reduced_motion_default` | `safetyGovernor.reducedMotionDefault` | `bool` | `false` | `bool` | Default vestibular reduced-motion mode |
| `safety_governor.reduced_motion_max_dutch_roll_deg` | `safetyGovernor.reducedMotionMaxDutchRollDeg` | `float` | `3.0` | `[0.0, 30.0]` | Reduced-motion Dutch roll ceiling (`±deg`) |
| `safety_governor.reduced_motion_max_fov_warp_delta` | `safetyGovernor.reducedMotionMaxFovWarpDelta` | `float` | `0.05` | `[0.0, 0.5]` | Reduced-motion FOV warp band `1 ± delta` |
| `safety_governor.reduced_motion_max_trauma_01` | `safetyGovernor.reducedMotionMaxTrauma01` | `float` | `0.15` | `[0.0, 1.0]` | Reduced-motion handheld trauma ceiling |
| `safety_governor.default_cvd_mode` | `safetyGovernor.defaultCvdMode` | `string` | `"none"` | `"none"`, `"protanopia"`, `"deuteranopia"`, `"tritanopia"` | Default forced CVD accessibility mode |
| `safety_governor.default_cvd_strength_01` | `safetyGovernor.defaultCvdStrength01` | `float` | `0.0` | `[0.0, 1.0]` (`0.0` required when `default_cvd_mode == "none"`) | Default forced Daltonization strength |
| `vm_bridge.enabled` | `vmBridge.enabled` | `bool` | `true` | `bool` | Enables sandboxed Mod VM signal submissions |
| `vm_bridge.gas_budget_per_frame` | `vmBridge.gasBudgetPerFrame` | `uint32_t` | `1000` | `[1, 1000000]` | Per-frame VM proposal gas cap |
| `vm_bridge.allowed_capability_mask` | `vmBridge.allowedCapabilityMask` | `uint32_t` | `7` | `[0, 7]` | Allowed `VmAutomationCap` bitmask (`1\|2\|4 = 7`) |

### 6.4 Fail-Loudly Override Rules & `ConfigErrorCode` Contract

All three configs support partial JSON patches via `ConfigRegistry::setEngineOverrideJson(key, patch)` while strictly rejecting malformed overrides with typed `engine::core::ConfigErrorCode` values (proven by `6+` negative override tests in each test binary):
- **`SchemaVersionMismatch`:** Any `schema_version != 1`.
- **`UnknownKey`:** Any unrecognized field at root or nested object level (`finishStrict()` catches typos immediately — never silently ignored).
- **`MissingRequiredKey`:** Loading a raw JSON document missing required schema objects/keys.
- **`TypeMismatch`:** Supplying string/bool where numeric or integer is required (e.g., `"max_lanes": "not_a_number"`).
- **`RangeViolation`:** Out-of-bounds scalars, unknown enum strings (e.g., `"default_cvd_mode": "ultraviolet"` or `"max_flashes_per_sec": 12.0`), or inverted cross-field bounds (`barrel_min_diopter >= barrel_max_diopter`, `min_iso > max_iso`, `ease_in + ease_out > 0.98`, `tungsten_min_glow >= tungsten_full`, `min_diameter_mm >= max_diameter_mm`, `overpressure_threshold >= overpressure_reference`).

---

## 7. Copy-Pasteable C++20 Production Cookbooks

### 7.1 Recipe A: Cinematic Dolly-Zoom + Preston Split-Focus + Moving-Head Key-to-Fill Lock

Composes `CameraTrackAutomationEngine` + `CameraSplineTrack` + `CameraTrackCart` with `LightingTrackAndAutomationEngine`, packing 128 B `AreaLightGpuRecord` entries and 32 B `SpectralIlluminantSample` records with zero steady-state heap allocations:

```cpp
#include "Engine/Camera/TracksAndFollow/CameraTrackAutomation.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.hpp"
#include <array>

void runDollyZoomSplitFocusAndKeyFillLock( engine::core::ConfigRegistry& configs ) {
	using namespace engine::camera;
	using namespace engine::camera::tracks;
	using namespace engine::render::lighting;
	using namespace engine::render::lighting::tracks;

	// 1. Load strict mirrored JSON configs (fail-loudly on schema errors)
	const auto camCfg = *engine::core::requireConfigOrThrow(
		CameraTrackAutomationConfig::loadDefaultConfig( configs ) );
	const auto lgtCfg = *engine::core::requireConfigOrThrow(
		LightingTrackAndAutomationConfig::loadDefaultConfig( configs ) );

	// 2. Build 8 m Centripetal Catmull-Rom dolly track
	CameraSplineTrack track{};
	track.setCurveType( SplineCurveType::CentripetalCatmullRom );
	const simd_float3 subjectCm{ 0.0f, 0.0f, 155.0f };
	track.addKnot( SplineTrackKnot{ simd_float3{ 250.0f, 0.0f, 155.0f }, subjectCm } );
	track.addKnot( SplineTrackKnot{ simd_float3{ 650.0f, 35.0f, 160.0f }, subjectCm } );
	track.addKnot( SplineTrackKnot{ simd_float3{ 1050.0f, 0.0f, 155.0f }, subjectCm } );
	track.rebuildArcLengthTable();

	CameraTrackCart cart{};
	cart.attachPrimaryTrack( &track );

	// 3. Configure CameraTrackAutomation: Vertigo Dolly-Zoom + Dual-Subject Split-Focus + EV-Lock
	CameraTrackAutomationEngine camAuto( camCfg );
	camAuto.setBaseParam( CameraParamId::ApertureFStop, 2.0f );
	camAuto.setBaseParam( CameraParamId::IsoSensitivity, 400.0f );
	camAuto.lockExposureAtCurrentBase( 0.92f, 24.0f );
	camAuto.dollyZoom().lockFromReference( 28.0f, 2.5f ); // Locks focal/dist = 11.2 mm/m
	camAuto.setFocusMode( FocusAutomationMode::DualSubjectSplitFocus );

	// Track marker at s = 300 cm emits cue 7001 to lighting via EventBus
	SpatialTrackMarkerDesc mk{};
	mk.markerId = 1u;
	mk.cueId = 7001u;
	mk.domain = TrackMarkerDomain::ArcLengthCm;
	mk.triggerValue = 300.0;
	mk.hysteresis = 25.0;
	(void)camAuto.addTrackMarker( mk );

	// 4. Configure Lighting: Tungsten Rembrandt Key + Moving-Head Yoke + 4:1 Locked Fill + Eye Catchlight
	LightingTrackAndAutomationEngine lgtAuto( lgtCfg );

	LightingRigDesc keyRig{};
	keyRig.rigId = 100u;
	keyRig.rigKind = LightingRigKind::RembrandtKeyFollow;
	keyRig.emitterTech = LampEmitterTechnology::TungstenIncandescent;
	keyRig.groupId = LightGroupId::Key;
	keyRig.baseColorTemperatureK = 3200.0f;
	keyRig.baseLuminousFluxLm = 12000.0f;
	keyRig.lockConstantIlluminanceLux = 250.0f; // Holds 250 lux across distance
	keyRig.yoke.enabled = true;
	keyRig.yoke.allowMultiTurnWrap = true;
	lgtAuto.addRig( keyRig );

	LightingRigDesc fillRig{};
	fillRig.rigId = 101u;
	fillRig.rigKind = LightingRigKind::GafferFlagOrBounceRig;
	fillRig.gafferKind = GafferModifierKind::BounceCard;
	fillRig.groupId = LightGroupId::Fill;
	fillRig.masterKeyRigId = 100u;
	fillRig.contrastLockMasterRigId = 100u;
	fillRig.targetKeyToFillRatio = 4.0f;
	fillRig.contrastConvention = ContrastRatioConvention::DirectKeyToFill;
	lgtAuto.addRig( fillRig );

	LightingRigDesc eyeRig{};
	eyeRig.rigId = 102u;
	eyeRig.rigKind = LightingRigKind::EyeCatchlightFollow; // Auto kHeroEyeChannel & shadowless
	eyeRig.shape = kAreaShapeDisk;
	lgtAuto.addRig( eyeRig );

	// 5. Hot-path frame loop (0 steady-state heap allocations)
	engine::events::EventBus bus{};
	bus.registerEvent<AutomationCueEvent>();
	auto cueCursor = bus.subscribe<AutomationCueEvent>();
	std::array<AreaLightGpuRecord, 8> gpuLights{};
	std::array<engine::core::fields::SpectralIlluminantSample, 8> spectralOut{};

	for ( uint32_t frame = 0u; frame < 120u; ++frame ) {
		AutomationFrameInput camIn{};
		camIn.dtSec = 1.0f / 60.0f;
		camIn.frameIndex = frame;
		camIn.subjectPosCm = subjectCm;
		camIn.hasSubject = true;
		camIn.hasDualSubjects = true;
		camIn.nearSubjectDistanceM = 2.0f;
		camIn.farSubjectDistanceM = 6.0f;
		camIn.permissibleCocMm = 0.030f;

		CameraPose pose{};
		const AutomatedCameraRigState camState =
			camAuto.stepWithTrackCart( cart, track, camIn, 180.0f, &pose, &bus );

		// Forward any camera cues into LightingTrackAndAutomationEngine
		for ( const auto& ev : bus.drain<AutomationCueEvent>( cueCursor ) ) {
			LightingCueEvent lEv{};
			lEv.cueId = ev.payload.cueId;
			lEv.fadeDurationSec = ev.payload.fadeDurationSec;
			lEv.payloadValue = ev.payload.payloadValue;
			(void)lgtAuto.pushCameraCueEvent( lEv );
		}

		LightingSceneFrameInput lgtIn{};
		lgtIn.dtSec = 1.0f / 60.0f;
		lgtIn.frameIndex = frame;
		lgtIn.subjectPosCm = simd_float3{ 0.0f, 0.0f, 0.0f };
		lgtIn.cameraPosCm = pose.positionCm;
		lgtIn.cameraForwardDir = pose.forward();
		lgtIn.cameraRightDir = pose.right();
		lgtIn.cameraUpDir = pose.up();
		lgtAuto.evaluateFrame( lgtIn );

		const size_t packedLights = lgtAuto.packAreaLightGpuRecords( gpuLights );
		const size_t packedSpectral = lgtAuto.exportSpectralIlluminants( spectralOut );
		(void)camState;
		(void)packedLights;
		(void)packedSpectral;
	}
}
```

### 7.2 Recipe B: Bar-Quantized Boss Phase 2 `MasterCue` Across All 12 Domains

Schedules a sample-accurate (`0`-sample drift) `NextBar` boss phase transition with `-0.25 s` pre-roll lighting shift, `2.0 s` predictive chunk/PSO warm, single-frame TAA/ReSTIR/NRC cut flush, and `autoFollowNextCueId` across all `12` typed domain ports:

```cpp
#include "Engine/Core/Automation/UniversalAutomationDirector.hpp"
#include "Engine/Core/Config.hpp"
#include <array>

void runBossPhase2BarQuantizedMasterCue( engine::core::ConfigRegistry& configs ) {
	using namespace engine::core::automation;

	const auto cfg = *engine::core::requireConfigOrThrow(
		UniversalAutomationDirectorConfig::loadDefaultConfig( configs ) );

	UniversalAutomationDirector dir{};
	dir.initialize( cfg );
	dir.configureMusicalClock( 120.0f, 48000u, 4u, 4u ); // 96,000 samples/bar = exact 120 frames @ 800 smp/f
	dir.setBoundDomainMask( kAllAutomationDomainsMask );

	// Phase 2 MasterCue touching all 12 domains + hard cut prefetch & PSO warm
	const std::array<MasterCueChannelTarget, 12> phase2Targets = {
		MasterCueChannelTarget{ AutomationParamId::LightingCctKelvin, BlendMode::Override, CueEaseCurve::Linear,
								110, -0.25f, 0.25f, 2800.0f }, // Pre-roll: warms lights 0.25s BEFORE bar drop!
		MasterCueChannelTarget{ AutomationParamId::LedWallRotationDeg, BlendMode::Override,
								CueEaseCurve::Smoothstep, 110, 0.0f, 0.50f, 45.0f },
		MasterCueChannelTarget{ AutomationParamId::NubisCloudCoverage01, BlendMode::Override,
								CueEaseCurve::Smoothstep, 110, 0.0f, 1.00f, 0.92f },
		MasterCueChannelTarget{ AutomationParamId::StreamPrefetchRadiusM, BlendMode::Override,
								CueEaseCurve::Step, 110, 0.0f, 0.0f, 450.0f },
		MasterCueChannelTarget{ AutomationParamId::AiNemesisPresence01, BlendMode::Override,
								CueEaseCurve::Smoothstep, 110, 0.0f, 0.40f, 1.0f },
		MasterCueChannelTarget{ AutomationParamId::FacsIntensityScale, BlendMode::Override,
								CueEaseCurve::Smoothstep, 110, 0.0f, 0.25f, 1.45f },
		MasterCueChannelTarget{ AutomationParamId::ActionPhaseLockWeight01, BlendMode::Override,
								CueEaseCurve::Step, 110, 0.0f, 0.0f, 0.90f },
		MasterCueChannelTarget{ AutomationParamId::OceanBeaufortScale, BlendMode::Override,
								CueEaseCurve::Smoothstep, 110, 0.0f, 1.50f, 9.0f },
		MasterCueChannelTarget{ AutomationParamId::MusicIntensity01, BlendMode::Override,
								CueEaseCurve::Linear, 110, 0.0f, 0.15f, 1.0f },
		MasterCueChannelTarget{ AutomationParamId::ExoticEmulsionBlend01, BlendMode::Override,
								CueEaseCurve::Smoothstep, 110, 0.25f, 0.50f, 0.65f },
		MasterCueChannelTarget{ AutomationParamId::DiegeticUiOpacity01, BlendMode::Override,
								CueEaseCurve::Smoothstep, 110, 0.0f, 0.30f, 0.85f },
		MasterCueChannelTarget{ AutomationParamId::AbProfileBlend01, BlendMode::Override,
								CueEaseCurve::Step, 110, 0.0f, 0.0f, 0.0f },
	};

	MasterCueDesc phase2{};
	phase2.cueId = 2001u;
	phase2.quantizeGrid = QuantizeGrid::NextBar;
	phase2.isHardCut = 1u;
	phase2.destinationChunkId = 0xB0550002ull;
	phase2.destinationPosCm = Vec3f{ 4200.0f, -800.0f, 165.0f };
	phase2.requiredPsoMask = 0x001Fu;
	phase2.targetFramePacerFps = 60.0f;
	phase2.autoFollowDelaySec = 2.0f;
	phase2.autoFollowNextCueId = 2002u;
	(void)dir.addMasterCue( phase2, phase2Targets );

	// Step 10 frames into Bar 0, then trigger -> fires at exact sample 96,000 (0-sample drift)
	DirectorFrameInput in{};
	in.dtSec = 1.0f / 60.0f;
	in.explicitAudioSampleDelta = 800ull;

	for ( uint32_t f = 0u; f < 130u; ++f ) {
		in.frameIndex = f;
		if ( f == 10u ) {
			(void)dir.triggerMasterCue( 2001u );
		}
		const DirectorStepSummary sum = dir.step( in );
		// Before bar 1: Domain4 receives PrefetchWorldChunkAndMips + PrewarmShaderPso (horizon)
		// On exact sample 96000: sum.cutFlushFrame == 1 -> Domain3 flushes TAA/ReSTIR/NRC once!
		(void)sum;
		(void)dir.domain3Output().taaHistoryReset;
		(void)dir.domain4Output().nextPrefetchChunkId;
	}
}
```

### 7.3 Recipe C: Closed-Loop Explosion Blast Reaction Across Camera, Lighting, Audio, Haptics & AI

Combines `UniversalAutomationDirector`'s built-in 14-channel blast fan-out, speech/blast sidechain ducking, and `MiddleGrayExposurePid` + `SilhouetteContrastSeeker` closed-loop goal seekers:

```cpp
#include "Engine/Core/Automation/UniversalAutomationDirector.hpp"
#include "Engine/Core/Config.hpp"

void runClosedLoopBlastSynergy( engine::core::ConfigRegistry& configs ) {
	using namespace engine::core::automation;

	const auto cfg = *engine::core::requireConfigOrThrow(
		UniversalAutomationDirectorConfig::loadDefaultConfig( configs ) );

	UniversalAutomationDirector dir{};
	dir.initialize( cfg );
	dir.setBoundDomainMask( kAllAutomationDomainsMask );

	// Speech / Blast sidechain ducking: ducks music stem while boosting hero eye catchlight
	SidechainDuckerDesc duckMusic{};
	duckMusic.duckerId = 1u;
	duckMusic.sidechainChannel = EffectChannelId::AudioSplDb;
	duckMusic.targetParam = AutomationParamId::MusicStemMasterGain01;
	duckMusic.blendMode = BlendMode::Multiply;
	duckMusic.invertToBoost = 0u;
	duckMusic.threshold = 80.0f;
	duckMusic.ratio = 2.0f;
	duckMusic.maxDuckOrBoostAmount = 0.60f;
	duckMusic.attackTimeSec = 0.015f;
	duckMusic.releaseTimeSec = 0.45f;
	(void)dir.addSidechainDucker( duckMusic );

	// Closed-loop 18% Middle-Gray PID + >=3.5:1 Silhouette Contrast Seeker
	GoalSeekerDesc exposurePid{};
	exposurePid.seekerId = 1u;
	exposurePid.kind = GoalSeekerKind::MiddleGrayExposurePid;
	(void)dir.addGoalSeeker( exposurePid );

	GoalSeekerDesc contrastSeeker{};
	contrastSeeker.seekerId = 2u;
	contrastSeeker.kind = GoalSeekerKind::SilhouetteContrastSeeker;
	contrastSeeker.targetContrastRatio = 3.5f;
	(void)dir.addGoalSeeker( contrastSeeker );

	// Trigger Hit-Stop (40 ms) whenever blast crosses 1000 Pa (Schmitt re-arms below 300 Pa)
	TriggerRuleDesc hitStopRule{};
	hitStopRule.ruleId = 1u;
	hitStopRule.eventKind = TriggerEventKind::OnThresholdCross;
	hitStopRule.thresholdChannel = EffectChannelId::BlastOverpressurePa;
	hitStopRule.riseThreshold = 1000.0f;
	hitStopRule.fallThreshold = 300.0f;
	hitStopRule.actionType = TriggerActionType::TriggerHitStopMs;
	hitStopRule.hitStopDurationMs = 40.0f;
	(void)dir.addTriggerRule( hitStopRule );

	DirectorFrameInput in{};
	in.dtSec = 1.0f / 60.0f;
	for ( uint32_t f = 0u; f < 60u; ++f ) {
		in.frameIndex = f;
		in.effects.blastOverpressurePa = ( f >= 10u && f <= 13u ) ? 12000.0f : 0.0f;
		in.effects.blastImpulseDir = Vec3f{ 0.0f, 1.0f, 0.0f };
		in.effects.audioSplDb = ( f >= 10u && f <= 16u ) ? 105.0f : 52.0f;
		in.effects.subjectLuminanceNits = ( f >= 10u && f <= 14u ) ? 90.0f : 20.0f;
		in.effects.backgroundLuminanceNits = 16.0f;
		in.effects.ambientCornealLux = ( f >= 10u && f <= 14u ) ? 12000.0f : 250.0f;

		(void)dir.step( in );
		// Read safe, clamped outputs across all coupled subsystems:
		const auto& d1 = dir.domain1Output();  // cameraHandheldTrauma01, lightingPendulumImpulse, keyDimmer
		const auto& d5 = dir.domain5Output();  // hearingMaskingDb, crowdPanicWave01, suspicionBias
		const auto& d6 = dir.domain6Output();  // pupilDiameterMm (fast 0.25s constriction), ragdollStumbleImpulseNs
		const auto& d7 = dir.domain7Output();  // combatTimeDilation (0.05 during hit-stop), blastShockwaveFanout01
		const auto& d8 = dir.domain8Output();  // powerGridVoltage01 sag, emArcDischarge01
		const auto& d9 = dir.domain9Output();  // audioMasterPeakSplDb (<= 98 dB safety cap!), musicStemMasterGain01
		const auto& d11 = dir.domain11Output();// hapticRumbleIntensity01, adaptiveTriggerResist01
		(void)d1; (void)d5; (void)d6; (void)d7; (void)d8; (void)d9; (void)d11;
	}
}
```

### 7.4 Recipe D: Safety-Governed Take-Capture, GGPO Rollback & 624 B Persistence Delta

```cpp
#include "Engine/Core/Automation/UniversalAutomationDirector.hpp"
#include "Engine/Core/Config.hpp"
#include <array>
#include <cassert>
#include <cstring>

void runSafetyGovernedTakeRollbackAndPersistence( engine::core::ConfigRegistry& configs ) {
	using namespace engine::core::automation;

	const auto cfg = *engine::core::requireConfigOrThrow(
		UniversalAutomationDirectorConfig::loadDefaultConfig( configs ) );

	UniversalAutomationDirector dir{};
	dir.initialize( cfg );
	dir.setBoundDomainMask( kAllAutomationDomainsMask );

	// 1. Configure Non-Bypassable ITU-R BT.1702 / WCAG 2.3.1 + Accessibility Safety Profile
	SafetyGovernorProfile safe = dir.safetyProfile();
	safe.maxFlashesPerSec = 3.0f;
	safe.maxAudioPeakSplDb = 98.0f;
	safe.reducedMotionEnabled = 1u;
	safe.reducedMotionMaxDutchRollDeg = 3.0f;
	safe.reducedMotionMaxFovWarpDelta = 0.05f;
	safe.reducedMotionMaxTrauma01 = 0.15f;
	safe.cvdMode = CvdAccessibilityMode::Deuteranopia;
	safe.cvdStrength01 = 0.85f;
	dir.setSafetyProfile( safe );

	// 2. Record zero-alloc Take + capture GGPO Rollback Snapshot at frame 30
	dir.beginTakeRecording();
	AutomationRollbackSnapshot snap30{};
	DirectorFrameInput in{};
	in.dtSec = 1.0f / 60.0f;
	in.explicitAudioSampleDelta = 800ull;

	for ( uint32_t f = 0u; f < 60u; ++f ) {
		in.frameIndex = f;
		in.effects.blastOverpressurePa = ( f == 20u ) ? 14000.0f : 0.0f;
		const DirectorStepSummary sum = dir.step( in );
		assert( dir.domain1Output().lightingStrobeRateHz <= 3.0001f );
		assert( dir.domain9Output().audioMasterPeakSplDb <= 98.0001f );
		assert( dir.domain11Output().cvdDaltonizeStrength01 >= 0.849f );
		if ( f == 30u ) {
			dir.captureRollbackSnapshot( snap30 );
		}
		(void)sum;
	}
	dir.endTakeRecording();

	const uint64_t refChecksum = dir.computeStateChecksum();
	const auto refParams = dir.resolvedParams();

	// 3. Roll back to frame 30 and re-simulate frames 31..59 -> bit-exact checksum & params!
	assert( dir.restoreRollbackSnapshot( snap30 ) );
	for ( uint32_t f = 31u; f < 60u; ++f ) {
		in.frameIndex = f;
		in.effects.blastOverpressurePa = 0.0f;
		(void)dir.step( in );
	}
	assert( dir.computeStateChecksum() == refChecksum );
	assert( std::memcmp( dir.resolvedParams().data(), refParams.data(), sizeof( refParams ) ) == 0 );

	// 4. Scrub recorded take directly by shot time
	AutomationTakeFrame scrubbed{};
	assert( dir.scrubTakeToTime( 0.5, scrubbed ) );

	// 5. Export & serialize exact 624-byte Persistence Delta for AtomicSaveJournal
	(void)dir.setPersistentBlackboard( hashAutomationId64( "boss_gate_destroyed" ), 1.0f );
	AutomationPersistenceDelta deltaOut{};
	dir.exportPersistenceDelta( deltaOut );
	std::array<uint8_t, kPersistenceDeltaWireBytes> wire{};
	assert( UniversalAutomationDirector::serializePersistenceDelta( deltaOut, wire ) == 624u );

	AutomationPersistenceDelta parsed{};
	assert( UniversalAutomationDirector::deserializePersistenceDelta( wire, parsed ) );
	assert( dir.importPersistenceDelta( parsed ) );
}
```

### 7.5 Lazy Opt-In Activation via `OrraEngine`

When using the top-level [`OrraEngine`](../../API/OrraEngine.hpp) facade, all three automation engines consume **`0 B`** until explicitly enabled:

```cpp
#include "Engine/API/OrraEngine.hpp"

void enableOptionalAutomationOnEngine( engine::api::OrraEngine& engine ) {
	// Only pay for what this project uses — each returns StudioResult<T*> and loads its mirrored JSON config:
	auto camAutoRes = engine.enableCameraTrackAutomation();
	auto lgtAutoRes = engine.enableLightingTrackAutomation();
	auto uniAutoRes = engine.enableUniversalAutomation();
	if ( camAutoRes && lgtAutoRes && uniAutoRes ) {
		auto* cam = camAutoRes.value();
		auto* lgt = lgtAutoRes.value();
		auto* uni = uniAutoRes.value();
		(void)cam; (void)lgt; (void)uni;
	}
}
```

---

## 8. Memory Footprint, Zero-Alloc Guarantees, Live Apple M5 Max Verification Scorecard & Troubleshooting

### 8.1 Memory Footprint & Pre-Allocated Arena Budgets

All three engines pre-reserve every `std::vector` container inside `configure()` / `initialize()` so steady-state frame execution performs **exact `0` heap allocations**:

| Subsystem / State | Unattached / Disabled Footprint | Default Enabled Pre-Reserved Footprint | Largest Contributors & Notes |
| :--- | :---: | :---: | :--- |
| **`CameraTrackAutomationEngine`** | **`0 B`** (`OrraEngine` `nullptr`) | **`~45 KiB`** (plus `~6.4 KiB` per registered lane with `256` keyframes) | `64` volumes (`~16 KiB`), `128` markers, `64` rules, `64` effect bindings, `128` cue queues, `contribScratch_` (`~18 KiB`). Note: `addLane()` reserves `max_keyframes_per_lane` (`256 × 24 B`) per added lane at author time. |
| **`LightingTrackAndAutomationEngine`** | **`0 B`** (`OrraEngine` `nullptr`) | **`~150 KiB`** | `128` `RigSlot` + `AutomatedLightRigState` + `DmxRigChannelState` (`~85 KiB`), `256` lane headers, `64` volumes, `128` triggers, `128` DMX cues + `512` cue targets, `128` effect bindings, `paramOpsScratch_`. |
| **`UniversalAutomationDirector`** | **`0 B`** (`allocatedBytes() == 0u` when `enabled == false` or `nullptr`) | **`~535 KiB`** (or **`~285 KiB`** with `max_take_frames = 1`) | Contiguous `laneKeyframes_` (`64 × 128 × 24 B = 192 KiB`) and `takeFrames_` (`600 × 416 B = ~244 KiB`), plus `volumes_`, `effectRoutes_`, `masterCues_`, `contributions_`, `horizonDirectives_`. |
| **`AreaLightGpuRecord`** | — | **`128 B` / light** | Exact Apple Silicon L1/L2 cache line (`static_assert(sizeof == 128u)`). |
| **`AutomationPersistenceDelta` Wire** | — | **`624 B` fixed** | `kPersistenceDeltaWireBytes = 624u` (little-endian + trailing FNV-64 checksum). |

### 8.2 Live Apple M5 Max Verification Scorecard (All 36 Passing Suites)

All three verification binaries compile with `-std=c++20 -O3 -Wall -Wextra -Werror` and execute live on **Apple M5 Max** with **`0` failures**, **`0` steady-state heap allocations**, and **`0 NaN/Inf`**:

#### A. `CameraTrackAutomationTest.mm` (`batch3_verify/Lane24_CameraTrackAutomation.log` — `14/14` Suites PASS)

| Gate / Suite | Live Apple M5 Max Verbatim Telemetry | Status |
| :--- | :--- | :---: |
| **Config Mirror & Boundary Check** | `checked=272 (Engine=233, Game=39), violations=0`; `scanned=1978 (Engine=435), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0` | **PASS** |
| **Pure C++20 Syntax Gate** | `-fsyntax-only` without `__OBJC__` or `Game/` includes | **PASS** |
| **Suites 1–4 (Config, Curves, Preston Servo, Continuous AF)** | Mirrored JSON + valid override + `6` typed negative overrides rejected; diopter-linear vs linear pull, `LogStops`, extrapolation & modulators; Preston servo slew/accel/backlash + breathing compensation; predictive AF lead, `200 ms` occlusion hold & smooth spline handoff | **PASS** |
| **Suite 5: Dual-Subject Split-Focus** | `d_opt=3 m`, `N_req=f/14.1244`, `cocNear=0.0299997 mm`, `cocFar=0.0299997 mm` | **PASS** |
| **Suite 6: Auto 3D Scheimpflug (3-Point)** | `tilt=-4.03939 deg`, `swing=0.114783 deg`, `max\|CoC\|=7.46252e-08 mm` | **PASS** |
| **Suite 7: Dolly-Zoom (`8 m` Catmull-Rom Track)** | `focal 28->117.6 mm`, `maxHeightDrift=0.00320766%` | **PASS** |
| **Suite 8: EV-Locked Exposure Coupling** | `T1.4->T8.0` ISO & ISO→ND cascade, `< 1e-4 EV` error | **PASS** |
| **Suites 9–14: 4-Pillar Composition & Zero-Alloc Stress** | Simultaneous 5-driver automation; all 6 Pillar-1 shapes/landmarks; Pillar-2 hysteresis/conflict/cue bus; Pillar-3 shot/24h ToD/BPM; Pillar-4 effect + 4-pillar composition; random-access scrub parity, stateful replay, opt-in zero-cost, **`0 allocs / 1000 frames`**, **`0 NaN/Inf`** | **PASS** |

#### B. `LightingTrackAndAutomationTest.mm` (`batch5_verify/LightingTrackAndAutomationTest.log` — `8/8` Suites PASS)

| Suite | Live Apple M5 Max Verbatim Telemetry | Status |
| :--- | :--- | :---: |
| **Suite 1: Mirrored Config** | Mirrored JSON config + upward override + `6` typed negative overrides | **PASS** |
| **Suite 2: Spatial Lighting Tracks** | `maxArcErr=0.00475253 cm`, overhead cart `maxStep=23.4308 cm`, `DualPathAimRail`, `CondorCrane` | **PASS** |
| **Suite 3: Follow Rigs, Gaffer & Yoke Servo** | Rembrandt `45/35 deg` + Rim + `EyeCatchlight` + Gaffer + Yoke Servo (`maxSpd=90.0002 dps`, `maxAcc=180.004 dps2`) + Pendulum/Searchlight | **PASS** |
| **Suite 4: Photometric Solvers & Gels** | Constant-Illuminance Lock (`<0.1% err`), `4:1` Contrast Lock, Tungsten Lag (`cooled CCT=2086.7 K`), `12`-gel crossfade library | **PASS** |
| **Suite 5: DMX Cue Stack & Practical Modulators** | Split Up/Down fade, `AutoFollow`, Submasters, Blackout + `7` Modulators | **PASS** |
| **Suite 6: All 4 Automation Pillars** | Location + Event/Trigger + Temporal + Effect standalone & composed | **PASS** |
| **Suite 7: GPU Packing & Zero-Alloc Stress** | `AreaLightGpuRecord (128B)` + `SpectralIlluminantSample (32B)` packing, **`steadyAllocs=0` (`EXACT 0` across `2000` frames)**, **`0 NaN/Inf`** | **PASS** |
| **Suite 8: Batch 5 Blind Adversarial Review Regressions** | **P0:** ABI / `4x` Lambertian area-luminance / Disk (`5.09x` area) / Tube endpoint packing / `kAreaFlagTexturedEmitter`; **P1:** CPU/GPU 4:1 Contrast parity / DMX tracking preemption & release / Gel single-application + luminous transmission / Pendulum high-`dt`/high-$\zeta$ / `dt==0` hold / Nadir yaw immunity / Box zero-quat NaN / Loop-wrap marker; **P2:** Config caps & duplicate IDs / `PriorityWeighted` / `BlendAdditive` / `Paused` freeze / `blackoutFadeSec` ramp | **PASS** |

#### C. `UniversalAutomationDirectorTest.mm` (`batch6_verify/UniversalAutomationDirectorTest.log` — `14/14` Suites PASS)

| Suite | Live Apple M5 Max Verbatim Telemetry | Status |
| :--- | :--- | :---: |
| **Suite 1: Mirrored Config** | Mirrored JSON config + valid override + `6` typed negative overrides | **PASS** |
| **Suite 2: Opt-In Zero-Cost** | **`0 B` footprint, `0` heap allocs** when disabled | **PASS** |
| **Suite 3: 4-Pillar Composition** | All `4` pillars standalone + simultaneous 4-pillar blend composition verified | **PASS** |
| **Suite 4: Sample-Accurate MasterCue** | Bar-quantized `MasterCue` fired on **exact sample `96000` (`0-sample drift`)** + lead/delay + auto-follow | **PASS** |
| **Suite 5: Predictive Look-Ahead Horizon** | `2.0s` prefetch/PSO warm + single exact cut-frame TAA/ReSTIR/NRC flush | **PASS** |
| **Suite 6: Sidechain Ducking** | Speech ducks music, boosts eye catchlight, calms handheld sway | **PASS** |
| **Suite 7: All 4 Closed-Loop Goal Seekers** | Middle-Gray `18%+/-0.5%`, Contrast `>=3.5:1`, Attention AF, Budget Gov | **PASS** |
| **Suite 8: Physical Couplings** | Closed-loop 14-channel blast fan-out + physiological pupillary light reflex verified | **PASS** |
| **Suite 9: All 12 Typed Opt-In Domain Ports** | ALL `12` typed opt-in domain ports received verified non-zero physical updates | **PASS** |
| **Suite 10: Non-Bypassable Safety Governor** | Clamped `15Hz` burst to **`3 flashes/sec (<=3)`**, Dutch roll `<=3deg`, SPL `<=98dB`, CVD forced | **PASS** |
| **Suite 11: GGPO Rollback & Persistence** | GGPO Rollback bit-exact checksum & `624 B` Persistence Delta binary round-trip verified | **PASS** |
| **Suite 12: Remote Desk, VM, A/B & Take** | Remote desk, sandboxed VM bridge, `OrraDag` A/B crossfade & bit-exact Take scrub replay verified | **PASS** |
| **Suite 13: 500-Frame Zero-Alloc Stress** | `500` full steady-state frames completed with **`0` heap allocations**, **`0 NaN/Inf`**, **`checksum=0x957d5a70017bfc33`** | **PASS** |
| **Suite 14: Batch 6 Blind Adversarial Review Regressions** | All **`16` P0/P1/P2 regressions verified** (VM `UINT32_MAX` gas overflow, blocked engine-control params, priority `<= 150`, rollback OOB ring/cue/action guards & override isolation, BT.1702 exposure `+4<->-4`/`+4<->+12 EV` & `0.5 Hz` window, NaN-safe clamp/safety/Goal Seekers, user reduced-motion floor, `unbindDomainPort`/`shutdown` cleanup, `dt=0` hold & `dt=0.20s` PID stability, `140 BPM` beat-7 phase continuity, quantized MasterCue lookahead/cut-flush/wraparound, exact parser arity, persistence NaN check, marker hysteresis, config `allowed_capability_mask <= 7` & CVD none/strength check) | **PASS** |

### 8.3 Troubleshooting & Failure Modes Runbook

| Symptom / Failure Mode | Root Cause | Concrete Fix |
| :--- | :--- | :--- |
| **`UniversalAutomationDirector::step()` reports `domainsDispatchedCount == 0` and domain outputs stay at defaults** | `boundDomainMask_` starts at `0u` by design (opt-in zero-cost). Calling `step()` updates `resolvedParams_`, but only domains enabled in `boundDomainMask_` pack and dispatch their typed output structs. | Call `bindDomainNPort(fn, ctx)`, `enableDomainPortPull(domain)`, or `setBoundDomainMask(kAllAutomationDomainsMask)`. |
| **Config load fails with `UnknownKey` or `RangeViolation` on override** | Strict `ConfigReader::finishStrict()` rejects unknown keys, wrong types, `max_flashes_per_sec > 3.0`, or inverted min/max bounds (`barrel_min_diopter >= barrel_max_diopter`, `ease_in + ease_out > 0.98`, etc.). | Check the exact JSON path and valid bounds in [Section 6](#6-complete-mirrored-json-configuration-reference-tables); inspect `res.error().format()`. |
| **Remote Desk or Modding VM override is ignored for strobe rate, Dutch roll, SPL, or CVD** | `applyFinalSafetyGovernor()` runs unconditionally at Step 14 *after* `resolveBlendStack()`. Safety bounds are intentionally non-bypassable. | Inspect `dir.safetyTelemetry()` (`strobeRateClamped`, `luminanceTransitionClamped`, `reducedMotionClamped`, `audioSplClamped`, `cvdOverrideForced`). Adjust `SafetyGovernorProfile` only within permitted clinical bounds (`maxFlashesPerSec <= 3.0`). |
| **`addLane` / `addSpatialVolume` / `addMasterCue` returns `RangeViolation` or `kInvalidAutomationHandle`** | Authoring exceeded pre-reserved capacity in `capacities.*` (prevents hidden runtime reallocations). | Increase the corresponding `capacities.*` key via JSON override before calling `configure()` / `initialize()`. |
| **High-count GGPO rollback drops state past index `63` (volumes/markers/triggers/routes) or `15` (duckers/seekers/cues)** | `AutomationRollbackSnapshot` is a fixed trivially-copyable POD capped by `kMaxRollbackVolumes/Markers/Triggers/EffectRoutes = 64`, `kMaxRollbackActiveActions = 32`, `kMaxRollbackDuckers/GoalSeekers/ActiveCues = 16`. | Keep rollback-authoritative simulation graphs within `kMaxRollback*` limits, or partition deterministic gameplay scenes per zone. |
| **`solveAutoScheimpflugThreePoints` returns `valid == false`** | Input points are collinear, behind camera (`z <= 0.02 m`), or produce `|det(A)| < scheimpflug.min_determinant` (`1e-7`) or `k_z <= 1e-5`. | Ensure 3 distinct non-coplanar target points in camera space (`+Z` forward, metres); fallback cleanly to `ManualOrCurve` or `DualSubjectSplitFocus` when `valid == false`. |
| **Focus jumps instantly in `DualSubjectSplitFocus` or `AutoScheimpflug3Point` despite `enableServoDynamics == true`** | Intentional design (`CameraTrackAutomation.hpp:2670-2675`): analytical optical-plane modes bypass servo lag so computed CoC invariants remain exact. | Switch to `ProgrammedRackFocus` or `ContinuousSubjectAF` when physical Preston motor slew inertia is desired. |
| **4:1 Key-to-Fill slave outputs `0.0` flux even with active key** | `fillGate = (enabled && !blackoutActive_) ? groupSubmaster * grandMaster01_ : 0`, or `contrastLockMasterRigId` does not match an existing rig ID (or self-references). | Verify `blackoutActive_ == false`, `groupSubmaster(LightGroupId::Fill) > 0`, `grandMaster() > 0`, and `contrastLockMasterRigId` points to the exact master key `rigId`. |
| **Modding VM proposal returns `CapabilityDenied` or `OutOfGas`** | Proposal lacked `VmAutomationCap::WriteAutomationSignal`, requested bits outside `vm_bridge.allowed_capability_mask`, or exhausted `vm_bridge.gas_budget_per_frame` (`1000`). | Grant required mask bit in config or lower per-frame proposal volume/gas cost; gas resets automatically at the end of every `step()`. |
| **Persistence delta `deserializePersistenceDelta` returns `false`** | Buffer smaller than `624` bytes, magic/version mismatch (`'ORAD'` v1), corrupted byte failing FNV-64 checksum, `blackboardCount > 32`, or non-finite float/double payload. | Ensure exact `kPersistenceDeltaWireBytes` (`624 B`) framing in `AtomicSaveJournal` and verify checksum before applying state. |
