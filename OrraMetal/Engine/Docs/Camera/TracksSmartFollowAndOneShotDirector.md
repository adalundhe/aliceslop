# Tracks, Smart Follow & One-Shot Director (`engine::camera::tracks`)

> **Scope:** Authoritative architectural, mathematical, and operational manual for OrraMetal's opt-in gameplay & set-piece camera stack (`OrraMetal/Engine/Camera/TracksAndFollow/`): arc-length parameterized splines, subject-projected dolly carts, synchronized dual aim-rails, articulated crane/vista booms (`CameraTrackSystem.hpp`), predictive multi-whisker anti-occlusion, screen-space follow framing, survival-horror OTS↔first-person tension rigs, multi-target towering boss lock-on with carried-mass stride sway (`SmartFollowAndFraming.hpp`), and feathered SDF spatial camera zones, double-precision $C^2$ quintic Hermite one-shot cutscene bridges, and 180°/30°/eye-line continuity verification (`CameraZonesAndOneShotDirector.hpp`).
>
> **Mirrored Source Files:**
> - [CameraTrackSystem.hpp](../../Camera/TracksAndFollow/CameraTrackSystem.hpp)
> - [SmartFollowAndFraming.hpp](../../Camera/TracksAndFollow/SmartFollowAndFraming.hpp)
> - [CameraZonesAndOneShotDirector.hpp](../../Camera/TracksAndFollow/CameraZonesAndOneShotDirector.hpp)
> - [CameraDirector.hpp](../../Camera/CameraDirector.hpp) (host priority blend stack & `CameraPose` / `CameraLens` / `CameraCollisionQuery`)
> - [camera_track_system_config.json](../../Config/Camera/TracksAndFollow/camera_track_system_config.json)
> - [smart_follow_and_framing_config.json](../../Config/Camera/TracksAndFollow/smart_follow_and_framing_config.json)
> - [camera_zones_and_one_shot_director_config.json](../../Config/Camera/TracksAndFollow/camera_zones_and_one_shot_director_config.json)
> - [CameraTracksAndFollowTest.cpp](../../../tests/CameraTracksAndFollowTest.cpp) (5-proof verification & `< 5.0 µs/frame` zero-alloc benchmark)
> - Curated Studio Presets: `OrraMetal/Engine/Presets/Subsystems/CameraTracksAndFollow/` (5 complete AAA presets)
>
> **Related Manuals:**
> - [CinemaCameraOpticsAndFilm.md](CinemaCameraOpticsAndFilm.md) — host `CameraDirector`, `PhysicalLensState`, `OpticalFilterStack`, `FilmStockState`, `AutofocusPuller`
> - [CinemaFrontierLensSensorPrintAndRigs.md](CinemaFrontierLensSensorPrintAndRigs.md) — multi-element raytraced optics, cinema sensor/print pipeline, Steadicam/handheld rigs
> - [OpticalBenchFilmFilterLabAndFluentController.md](OpticalBenchFilmFilterLabAndFluentController.md) — optical bench MTF calibration, photochemical film lab & fluent `CinemaCameraController`

---

## Table of Contents

1. [Executive Overview, AAA Camera Craft & Opt-In Footprint vs. UE 5.9](#1-executive-overview-aaa-camera-craft--opt-in-footprint-vs-ue-59)
2. [Core Data Structures, ARM64 Byte-Offset Layouts & Metal Binding Hygiene](#2-core-data-structures-arm64-byte-offset-layouts--metal-binding-hygiene)
3. [CameraTrackSystem: Arc-Length Splines, Carts, Dual Rails & Vista Cranes](#3-cameratracksystem-arc-length-splines-carts-dual-rails--vista-cranes)
4. [SmartFollowAndFraming: Multi-Whisker Occlusion, Follow, Horror & Boss Lock-On](#4-smartfollowandframing-multi-whisker-occlusion-follow-horror--boss-lock-on)
5. [CameraZonesAndOneShotDirector: Feathered SDF Zones, C2 Bridges & Continuity Guard](#5-camerazonesandoneshotdirector-feathered-sdf-zones-c2-bridges--continuity-guard)
6. [Complete Annotated JSON Configuration Reference & Studio Preset Catalog](#6-complete-annotated-json-configuration-reference--studio-preset-catalog)
7. [End-to-End Compilable C++20 Integration Recipes](#7-end-to-end-compilable-c20-integration-recipes)
8. [Verification Matrix, Mathematical Invariants & Troubleshooting Runbook](#8-verification-matrix-mathematical-invariants--troubleshooting-runbook)

---

## 1. Executive Overview, AAA Camera Craft & Opt-In Footprint vs. UE 5.9

### 1.1 Cinematography Philosophy: Five AAA Camera Disciplines Unified

Game cameras live at the intersection of theatrical cinematography and high-frequency tactile control. A camera that behaves like a rigid spring arm feels mechanical and breaks sightlines in tight architecture; a camera driven purely by scripted curves feels unresponsive and fights player input. The `engine::camera::tracks` module distills five gold-standard modern AAA camera disciplines into one zero-allocation, strictly opt-in C++20 suite:

| Signature Craft Discipline | Reference Film / Game Craft | Primary Subsystem & Solver | Defining Optical & Kinetic Invariant |
| :--- | :--- | :--- | :--- |
| **Monumental Vista Pullback & Carried Mass** | *Death Stranding 2* ridge-crest traversal | `CameraTrackCart::stepCraneJibAndVista` + `PrecisionBossLockOnRig` stride sway | $C^2$ quintic pullback (`310→920 cm` arm, `162→420 cm` elevation), $\log_2$ wide-angle opening (`35→21 mm`), ground-clearance probe, hysteresis `CinematicCueEvent` musical trigger, and backpack mass stride sway (`carriedMassKg`). |
| **Claustrophobic OTS ↔ True First-Person** | *Resident Evil Requiem* survival horror | `SurvivalHorrorCameraRig` + 9-whisker `MultiWhiskerOcclusionSolver` | Single continuous `perspectiveBlend01` (`0.0 = OTS ↔ 1.0 = FP eye mount`) with zero seam/pop, $\log_2$ `50→26 mm` lens shift, critically-damped flashlight/aim micro-lag, heart-rate breathing sway + tension Dutch cant, raycast corridor shoulder compression, and wall-safe corner lean/peek. |
| **Precision Towering Boss Lock-On** | *Lies of P* / high-precision melee combat | `PrecisionBossLockOnRig` + `MultiWhiskerOcclusionSolver` | Dynamic $1\ldots N$ target bounding-frustum solver framing player + `4.5 m+` leaping bosses + flankers inside `[-frustumFillMargin, +frustumFillMargin]`, overhead zenith cone anti-whip-pan yaw attenuation, asymmetric parry/fatal micro-zoom punch (`u_peak = 0.22`), and thin-pillar lamppost rejection. |
| **Unbroken Single-Take One-Shot** | *God of War* continuous shot | `OneShotCutsceneDirector` + `ScreenSpaceFollowController` + `CinematographyContinuityGuard` | Double-precision $C^2$ quintic Hermite bridge matching position, velocity, acceleration, $\mathrm{SO}(3)$ rotation/angular velocity, and $\log_2$/diopter lens on BOTH entry and exit (`0.000 mm` position jump, `0.000 cm/s` velocity jump), paired with predictive lateral corner slide. |
| **Hairpin-Safe Set-Piece Dolly Rail** | *Uncharted* dynamic set-pieces | `CameraSplineTrack` + `CameraTrackCart::stepSubjectProjectedCart` / `evaluateDualPathRail` | 5-point Gauss-Legendre arc-length quadrature + safeguarded Newton inversion (`< 0.001 mm` on tight S-bends), windowed monotonic golden-section subject projection immune to hairpin snapping, hysteresis deadband + per-frame displacement clamp, and arc-ratio-synchronized dual camera/aim splines. |

### 1.2 Coordinate System & Physical Units Contract

Every solver in `engine::camera::tracks` obeys exact OrraMetal world-space parity with [CameraDirector.hpp](../../Camera/CameraDirector.hpp):

- **World Space:** Right-handed Z-up (`+X` forward at yaw `0`, `+Y` left/right per right-handed rule with yaw `+\pi/2` pointing along `+Y`, `+Z` up).
- **Camera Local Basis:** `+X` right, `+Y` up, `+Z` forward (`CameraPose::right()`, `up()`, `forward()`), matching `GpuVisibility.hpp` and reversed-Z perspective (`near -> 1.0`, `far -> 0.0`).
- **Linear Distances:** Centimetres (`cm`) everywhere in world space (`positionCm`, `desiredArmLengthCm`, `featherMarginCm`), EXCEPT knot `focusDistanceM` which is authored in metres (`m`) and converted via `focusDistanceM * 100.0f` when building `CameraLens`.
- **Optical Quantities:** Focal length (`mm`) and aperture (`f`-stop / `T`-stop) are ALWAYS blended in $\log_2$ space (perceptually uniform FOV and exposure stops); focus distance is ALWAYS blended in diopter space ($1 / d$) so rack-focus speed feels optically linear across foreground and infinity.
- **Angles & Rates:** Radians (`rad`) and radians per second (`rad/s`) internally; continuity guard rule thresholds (`minCutAngleDeg`, `eyeLineMatchToleranceDeg`) are authored in degrees (`deg`) and converted via `kZoneDegToRad` / `kZoneRadToDeg`.

### 1.3 Strictly Opt-In Composition & Footprint vs. Unreal Engine 5.9

`engine::camera::tracks` is completely decoupled from `CameraDirector`. Projects that only need basic spring-arm follow pay **literally `0 B`** of memory and **`0 ns`** of CPU time because `CameraDirector` holds no member of type `TracksAndFollowSuite`. When attached via `CameraDirector::addCustomLayer(...)` + `setLayerPose(...)`, the entire 7-subsystem suite pre-reserves flat `std::vector` scratch buffers during `configure(...)` and executes **zero heap allocations (`0` calls to `operator new`)** during steady-state playback.

| Architecture Dimension | OrraMetal `engine::camera::tracks` | Unreal Engine 5.9 (`USpringArmComponent` + `USplineComponent` + `LevelSequencer` + Gameplay Camera Rig) | Engineering Advantage |
| :--- | :--- | :--- | :--- |
| **Unattached Overhead** | **`0 B`**, `0` ticks, `0` `UObject` registrations | Actor/Component reflection metadata + `APlayerCameraManager` tick graph | Pay strictly for the camera disciplines active in the project. |
| **Attached Memory (Default)** | **`< 24 KiB`** (`128` spline knots + `64` spatial zones + `8` group targets + `7` whiskers) | ~`1.5–4.0 MiB` across `USplineComponent` LUTs, `UCameraComponent` UObjects, Sequencer evaluation templates, and blueprint VM nodes | Fits completely inside Apple Silicon L1/L2 cache (`192 KiB` P-core L1D). |
| **Steady-State Heap Allocs** | **Exact `0` allocs/frame** (proven over `10,000` frames with global `operator new` trap) | Periodic `TArray` reallocations, Sequencer blend token buffers, collision hit arrays | Zero frame-time spikes or allocator lock contention at `120 Hz`. |
| **Full-Stack CPU Budget (M5 Max)** | **`< 3.0 µs/frame`** typical (`< 5.0 µs/frame` hard CI gate across all 7 solvers simultaneously) | `80–350 µs/frame` across Blueprint tick, Chaos sweep queries, and Sequencer blending | `> 30×` faster; leaves full frame budget for Metal raytracing & physics. |
| **Arbitrary Hard Caps** | **Zero hard caps** — JSON-configured initial capacity (`max_spline_knots`, `max_group_targets`, `whisker_count`, `max_zones`) scales upward cleanly (`1024` knots / `32` targets / `13` whiskers / `256` zones tested at `0` steady allocs) | Fixed Blueprint array defaults or editor-time spline re-bake limits | Scales effortlessly from intimate corridors to open-world mountain tracks. |
| **Arc-Length Accuracy** | **`< 0.001 mm`** (`5`-point Gauss-Legendre quadrature + safeguarded Newton-Raphson) | Linear polyline LUT (`ReparamStepsPerSegment = 10`), chord-length error up to several cm on tight bends | Perfectly constant dolly speed (`cm/s`) with zero velocity pulsing on S-bends. |
| **Anti-Occlusion Craft** | Configurable $N$-whisker cone (`3..9+`) + lamppost grace rejection + predictive lateral/vertical corner slide + smootherstep near-clip fade | Single `ProbeSize` sphere sweep (`USpringArmComponent`) that head-slams camera into character neck on lampposts & corners | Preserves composition around doorframes and ignores thin street furniture. |
| **Cutscene Handoff Continuity** | **Exact $C^2$ Quintic Hermite** (matches position, velocity, acceleration, $\mathrm{SO}(3)$ angular velocity, $\log_2$ lens; `0.000 mm` & `0.000 cm/s` boundary jump) | `SetViewTargetWithBlend` (cubic ease on position only; velocity kink on moving gameplay exit) | True unbroken single-take transitions matching *God of War* & *Death Stranding 2*. |
| **Cinematography Rule Enforcement** | Built-in `CinematographyContinuityGuard` (`180°` auto-mirror, `30°` side-preserving rotation, eye-line height matching) | None built-in; requires custom Blueprint/C++ game code | Prevents disorienting axis flips and jump cuts in dynamic dialogue & boss finishers. |

### 1.4 Decision Tree: Choosing the Right Camera Solver & Mode

```mermaid
flowchart TD
    Start["Camera Framing Requirement"] --> Q1{"Scripted or Spatial Path Driven?"}
    Q1 -- "Yes" --> Q2{"Driven by Time or Live Subject?"}
    Q2 -- "Time / Constant Speed" --> M1["CameraTrackCart: TimeSpeedDolly or evaluateEasedNormalizedDolly"]
    Q2 -- "Live Subject Position" --> Q3{"Need Independent Aim Path?"}
    Q3 -- "No (Single Track)" --> M2["CameraTrackCart: SubjectProjectedCart (Uncharted Rail)"]
    Q3 -- "Yes (Camera + Aim)" --> M3["CameraTrackCart: DualPathLookAtRail (Arc-Ratio Sync)"]
    Q2 -- "Ridge / Vista Reveal" --> M4["CameraTrackCart: CraneJibAndVistaRig (Death Stranding 2)"]

    Q1 -- "No (Dynamic Gameplay)" --> Q4{"Primary Gameplay Discipline?"}
    Q4 -- "Exploration / Traversal" --> G1["ScreenSpaceFollowController (Dead-Zone + Soft-Zone + Slope Pitch)"]
    Q4 -- "Survival Horror / Tight Interiors" --> G2["SurvivalHorrorCameraRig (OTS to FP Blend + Aim Lag + Corridor Compress)"]
    Q4 -- "Melee Boss / Multi-Enemy Combat" --> G3["PrecisionBossLockOnRig (Bounding Frustum + Zenith Guard + Parry Punch)"]

    M1 & M2 & M3 & M4 & G1 & G2 & G3 --> Q5{"Spatial Overrides Needed?"}
    Q5 -- "Yes" --> Z1["CameraZoneBlender (Box / Sphere / Capsule / SplineCorridor SDF)"]
    Q5 -- "No" --> Q6{"Transitioning Into or Out of Cutscene?"}
    Z1 --> Q6
    Q6 -- "Unbroken Single Take" --> O1["OneShotCutsceneDirector (Double-Precision C2 Quintic Hermite)"]
    Q6 -- "Hard Cut / Reverse Shot" --> O2["CinematographyContinuityGuard (180 deg / 30 deg / Eye-Line Guard)"]
    Q6 -- "Stay Live" --> Out["CameraDirector::setLayerPose -> CameraDirector::update"]
    O1 & O2 --> Out
```

### 1.5 Unified Director, Zone & One-Shot State Machine

```mermaid
stateDiagram-v2
    [*] --> Unattached: "Zero overhead (0 B in CameraDirector)"
    Unattached --> LiveGameplay: "configureAll() + addCustomLayer()"

    state LiveGameplay {
        [*] --> SmartFollow
        SmartFollow --> SurvivalHorror: "Interior / horror zone (perspectiveBlend01)"
        SurvivalHorror --> SmartFollow: "Exit interior zone"
        SmartFollow --> BossLockOn: "Lock-on engaged (1..N targets)"
        BossLockOn --> CombatPunch: "triggerCombatPunch() (parry / fatal)"
        CombatPunch --> BossLockOn: "punchElapsedSec >= punchDurationSec"
        BossLockOn --> SmartFollow: "Lock-on released"
        SmartFollow --> TrackOrVista: "Enter spline rail or ridge vista zone"
        TrackOrVista --> VistaCueFired: "vistaWeight >= vistaCueThreshold"
        VistaCueFired --> TrackOrVista: "vistaWeight <= threshold - hysteresis (re-armed)"
        TrackOrVista --> SmartFollow: "Exit rail / vista"
    }

    LiveGameplay --> OneShotEntryBridge: "beginOneShotInto(livePose, liveVel, cutPose, cutVel)"
    OneShotEntryBridge --> ActiveCutscene: "elapsedSec >= durationSec (0.000 mm / 0.000 cm/s seam)"

    state ActiveCutscene {
        [*] --> ShotRunning
        ShotRunning --> ContinuityCheck: "Cut to reverse / next shot"
        ContinuityCheck --> ShotRunning: "evaluateCut() clean or auto-corrected"
    }

    ActiveCutscene --> OneShotExitBridge: "beginOneShotOutOf(cutPose, cutVel, livePose, liveVel)"
    OneShotExitBridge --> OneShotExitBridge: "updateTargetBoundary() tracks moving player"
    OneShotExitBridge --> LiveGameplay: "elapsedSec >= durationSec (exact C2 handoff)"
```

### 1.6 End-to-End Per-Frame Pipeline into `CameraDirector` & Metal

```mermaid
flowchart LR
    subgraph Inputs["Per-Frame World & Gameplay Inputs"]
        I1["Subject Pose & Velocity (cm, cm/s)"]
        I2["World Collision Callback (CameraCollisionQuery)"]
        I3["Combat Targets (std::span FramingTarget)"]
        I4["Zone Profiles & Vista Openness"]
    end

    subgraph Suite["engine::camera::tracks::TracksAndFollowSuite (CPU, < 3 us, 0 Allocs)"]
        Z["CameraZoneBlender::evaluate()"]
        T["CameraTrackCart (Dolly / Projected / Dual / Crane)"]
        F["SmartFollow / SurvivalHorror / BossLockOn"]
        W["MultiWhiskerOcclusionSolver (N Whiskers)"]
        O["OneShotCutsceneDirector (C2 Quintic Bridge)"]
        C["CinematographyContinuityGuard (180/30/Eye)"]
        Z --> T
        Z --> F
        F --> W
        T --> O
        W --> O
        O --> C
    end

    subgraph Host["engine::camera::CameraDirector & Render Submission"]
        L["addCustomLayer() / setLayerPose()"]
        D["CameraDirector::update() (Priority Blend + AF + TraumaShake)"]
        G["buildGpuOpticsPacket() & CameraPose::viewProjMatrix()"]
        E["engine::events::EventBus (CinematicCueEvent)"]
        L --> D --> G
    end

    I1 & I4 --> Z
    I1 & I2 --> T
    I1 & I2 & I3 --> F
    T -. "Vista Crest Cue" .-> E
    C --> L
```

---

## 2. Core Data Structures, ARM64 Byte-Offset Layouts & Metal Binding Hygiene

### 2.1 Complete Class & Composition Hierarchy

```mermaid
classDiagram
    class TracksAndFollowSuite {
        +CameraTrackCart trackCart
        +ScreenSpaceFollowController smartFollow
        +SurvivalHorrorCameraRig survivalHorror
        +PrecisionBossLockOnRig bossLockOn
        +CameraZoneBlender zoneBlender
        +OneShotCutsceneDirector oneShotDirector
        +CinematographyContinuityGuard continuityGuard
        +configureAll(trackCfg, followCfg, zoneCfg)
    }

    class CameraSplineTrack {
        -vector~SplineTrackKnot~ knots_
        -vector~HermiteSegment~ segments_
        -vector~double~ lutArcCm_
        -SplineCurveType curveType_
        -bool closedLoop_
        +configure(cfg)
        +addKnot(knot)
        +rebuildArcLengthTable()
        +sampleAtArcLength(sCm) SplineTrackSample
        +sampleAtArcFraction(sNorm) SplineTrackSample
        +projectPointGlobalArcCm(pos) double
        +projectPointWindowedArcCm(pos, hint, halfWin) double
    }

    class CameraTrackCart {
        -CameraSplineTrack* primaryTrack_
        -CameraSplineTrack* aimTrack_
        -TrackDriveMode mode_
        +stepTimeSpeedDolly(dt) CameraPose
        +evaluateEasedNormalizedDolly(t01) CameraPose
        +stepSubjectProjectedCart(pos, dt) CameraPose
        +evaluateDualPathRail(p01, dt) CameraPose
        +stepCraneJibAndVista(in, dt, bus, frame) CraneVistaResult
    }

    class MultiWhiskerOcclusionSolver {
        -vector~WhiskerSpec~ whiskers_
        -float currentArmDistCm_
        -float currentLateralSlideCm_
        -float currentVerticalSlideCm_
        -float thinHitDurationSec_
        +configure(cfg)
        +solve(pivot, eye, right, up, minArm, dt, col) OcclusionSolveResult
    }

    class ScreenSpaceFollowController {
        -MultiWhiskerOcclusionSolver occlusion_
        -simd_float3 trackedPivotCm_
        -simd_float3 lookAheadOffsetCm_
        +update(in, dt) SmartFollowResult
    }

    class SurvivalHorrorCameraRig {
        -MultiWhiskerOcclusionSolver occlusion_
        -float currentPerspectiveBlend_
        -float camYawRad_
        -float breathPhaseRad_
        +update(in, dt) SurvivalHorrorResult
    }

    class PrecisionBossLockOnRig {
        -MultiWhiskerOcclusionSolver occlusion_
        -vector~FramingTarget~ scratchTargets_
        -float currentYawRad_
        -float currentArmLenCm_
        +triggerCombatPunch(zoomMm, pullCm, durSec)
        +update(in, dt) BossLockOnResult
    }

    class CameraZoneBlender {
        -vector~CameraZoneVolume~ zones_
        -vector~ActiveEntry~ activeScratch_
        +addZone(zone)
        +setZoneEnabled(id, enabled) bool
        +evaluate(pos, baseProfile) ZoneBlendResult
    }

    class CameraZoneVolume {
        +uint32_t zoneId
        +int32_t priority
        +CameraZoneShape shape
        +float featherMarginCm
        +CameraZoneProfile profile
        +signedDistanceCm(pos, samples) float
        +evaluateWeight(pos, samples) float
    }

    class OneShotCutsceneDirector {
        -simd_double3 p0_, v0_, a0_, p1_, v1_, a1_
        -simd_quatf q0_, q1_
        -CameraLens lens0_, lens1_
        +beginOneShotInto(...)
        +beginOneShotOutOf(...)
        +updateTargetBoundary(pose, vel)
        +evaluateAtTime(t) OneShotSample
        +step(dt) OneShotSample
    }

    class CinematographyContinuityGuard {
        -LineOfActionState axis_
        +establishLineOfAction(a, b, cam) bool
        +computeEyeLineMatchPitchRad(cam, subjEye, otherEye) float
        +evaluateCut(req) ContinuityCheckResult
    }

    TracksAndFollowSuite *-- CameraTrackCart
    TracksAndFollowSuite *-- ScreenSpaceFollowController
    TracksAndFollowSuite *-- SurvivalHorrorCameraRig
    TracksAndFollowSuite *-- PrecisionBossLockOnRig
    TracksAndFollowSuite *-- CameraZoneBlender
    TracksAndFollowSuite *-- OneShotCutsceneDirector
    TracksAndFollowSuite *-- CinematographyContinuityGuard
    CameraTrackCart o-- CameraSplineTrack : "primaryTrack_ & aimTrack_"
    ScreenSpaceFollowController *-- MultiWhiskerOcclusionSolver
    SurvivalHorrorCameraRig *-- MultiWhiskerOcclusionSolver
    PrecisionBossLockOnRig *-- MultiWhiskerOcclusionSolver
    CameraZoneBlender *-- CameraZoneVolume
    CameraZoneVolume o-- CameraSplineTrack : "corridorSpline (SplineCorridor)"
```

### 2.2 Exact ARM64 / Apple Silicon CPU Struct Byte-Offset Layouts

All primary value structs are aligned for Apple Silicon NEON (`simd_float3` = `16 B`, `alignof == 16`; `simd_quatf` = `16 B`, `alignof == 16`; `double` = `8 B`, `alignof == 8`) so camera pose exchange and spline knot iteration stream cleanly in single or dual `64 B` cache lines.

#### A. `CameraPose` (`64 B`, `alignof == 16`, 1 Apple Silicon Cache Line) & `CameraLens` (`24 B`, `alignof == 4`)

```text
CameraPose (sizeof = 64 bytes, alignof = 16) — Engine/Camera/CameraDirector.hpp
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x0F: simd_float3 positionCm (16 B: x, y, z, pad3)                                                                      |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x10..0x1F: simd_quatf  rotation   (16 B: vector.x, vector.y, vector.z, vector.w)                                             |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x20..0x23: lens.focalLengthMm| 0x24..0x27: lens.sensorWidthMm| 0x28..0x2B: lens.apertureFStop| 0x2C..0x2F: lens.focusDistCm  |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x30..0x33: lens.nearPlaneCm  | 0x34..0x37: lens.farPlaneCm   | 0x38..0x3F: 8 B tail padding (16-byte struct alignment)       |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
```

#### B. `SplineTrackKnot` (`80 B`, `alignof == 16`) & `SplineTrackSample` (`96 B`, `alignof == 16`)

```text
SplineTrackKnot (sizeof = 80 bytes, alignof = 16) — Engine/Camera/TracksAndFollow/CameraTrackSystem.hpp
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x0F: simd_float3 positionCm     (16 B: world knot position in cm)                                                      |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x10..0x1F: simd_float3 lookAtHintCm   (16 B: world aim hint in cm)                                                           |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x20..0x23: float rollRad     | 0x24..0x27: float focalLength | 0x28..0x2B: float apertureTStp| 0x2C..0x2F: float focusDistM  |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x30..0x33: float speedScale  | 0x34..0x37: float tension     | 0x38..0x3B: float continuity  | 0x3C..0x3F: float bias        |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x40: bool useCustomTcb (1 B) | 0x41..0x4F: 15 B tail padding (16-byte struct alignment)                                      |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+

SplineTrackSample (sizeof = 96 bytes, alignof = 16) — Engine/Camera/TracksAndFollow/CameraTrackSystem.hpp
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x0F: simd_float3 positionCm     (16 B: evaluated world position in cm)                                                 |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x10..0x1F: simd_float3 tangentDir     (16 B: unit forward tangent along spline)                                              |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x20..0x2F: simd_float3 lookAtHintCm   (16 B: Hermite-interpolated look-at hint in cm)                                        |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x30..0x33: float rollRad     | 0x34..0x37: float focalLength | 0x38..0x3B: float apertureTStp| 0x3C..0x3F: float focusDistM  |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x40..0x43: float speedScale  | 0x44..0x47: 4 B align pad     | 0x48..0x4F: double arcLengthCm (8 B)                          |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x50..0x57: double normalizedProgress (8 B, [0..1])           | 0x58..0x5B: uint32 segmentIdx | 0x5C..0x5F: float segmentU    |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
```

#### C. `CameraZoneVolume` (`112 B`, `alignof == 16`) & `CameraZoneProfile` (`32 B`, `alignof == 4`)

```text
CameraZoneVolume (sizeof = 112 bytes, alignof = 16) — Engine/Camera/TracksAndFollow/CameraZonesAndOneShotDirector.hpp
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x03: uint32 zoneId     | 0x04..0x07: int32 priority    | 0x08: shape|0x09:en|0x0A:pad2 | 0x0C..0x0F: float featherCm   |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x10..0x1F: simd_float3 centerCm            (16 B: Box/Sphere center or Capsule pointA)                                       |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x20..0x2F: simd_float3 halfExtentsOrEndCm  (16 B: Box halfExtents or Capsule pointB)                                         |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x30..0x3F: simd_quatf  rotation            (16 B: Oriented Box rotation quaternion)                                          |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x40..0x43: float radiusCm    | 0x44..0x47: 4 B align pad     | 0x48..0x4F: const CameraSplineTrack* corridorSpline (8 B)     |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x50..0x53: prof.desiredArmCm | 0x54..0x57: prof.shoulderCm   | 0x58..0x5B: prof.focalLengthMm| 0x5C..0x5F: prof.apertureFStop|
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x60..0x63: prof.pitchOffRad  | 0x64..0x67: prof.perspBlend01 | 0x68..0x6B: prof.vistaOpen01  | 0x6C..0x6F: prof.corridorW_Cm |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
```

#### D. `OneShotSample` (`128 B`, `alignof == 16`, 2 Cache Lines) & `OcclusionSolveResult` (`48 B`, `alignof == 16`)

```text
OneShotSample (sizeof = 128 bytes, alignof = 16) — Engine/Camera/TracksAndFollow/CameraZonesAndOneShotDirector.hpp
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x3F: CameraPose  pose                  (64 B: exact evaluated world pose, rotation & C2 blended CameraLens)            |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x40..0x4F: simd_float3 linearVelCmPerSec     (16 B: analytical 1st derivative dP/dt in cm/s)                                 |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x50..0x5F: simd_float3 linearAccelCmPerSec2  (16 B: analytical 2nd derivative d2P/dt2 in cm/s^2)                             |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x60..0x6F: simd_float3 angularVelRadPerSec   (16 B: analytical tangent-space SO(3) angular velocity in rad/s)                |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x70..0x77: double normalizedT (8 B, u in [0..1])             |0x78:act|0x79:cmp| 0x7A..0x7F: 6 B tail padding                |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+

OcclusionSolveResult (sizeof = 48 bytes, alignof = 16) — Engine/Camera/TracksAndFollow/SmartFollowAndFraming.hpp
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x0F: simd_float3 resolvedEyeCm         (16 B: final collision-safe eye position in cm)                                 |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x10..0x13: effectiveArmLenCm | 0x14..0x17: lateralSlideCm    | 0x18..0x1B: verticalSlideCm   | 0x1C..0x1F: subjectFadeAlpha  |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x20:thinRej|0x21:ctrHit|pad2 | 0x24..0x27: leftBlockedCount  | 0x28..0x2B: rightBlockedCount | 0x2C..0x2F: whiskersFired     |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
```

#### E. `CameraCollisionQuery` (`16 B`, `alignof == 8`)

```text
CameraCollisionQuery (sizeof = 16 bytes, alignof = 8) — Engine/Camera/CameraDirector.hpp
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
| 0x00..0x07: CastFn cast (8 B, noexcept function pointer)      | 0x08..0x0F: const void* context (8 B, non-owning world ptr)   |
+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+-------+
```
Using a raw `noexcept` function pointer + opaque `const void*` instead of `std::function` guarantees **zero type-erasure heap allocations** and permits direct devirtualization across every whisker cast (`7..13+` casts/frame).

### 2.3 Metal Resource Binding Hygiene & Zero-Conflict Contract

`engine::camera::tracks` is a **pure CPU kinematic & geometric cinematography module**. It consumes zero Metal buffers, zero Metal textures, and zero compute pipelines directly. Instead, its evaluated `CameraPose` flows cleanly into `CameraDirector::setLayerPose(...)`, which then constructs the reversed-Z `viewProjMatrix(aspect)` and `CameraOpticsGpuPacket` (`buildGpuOpticsPacket(...)`) for downstream renderers and post-process passes.

| Pipeline Stage / Binding Slot | Owner | Used by `engine::camera::tracks`? | Reserved Collaborator Protection Status |
| :--- | :--- | :--- | :--- |
| **Vertex `buffer(17)` / `buffer(18)`** | Reserved Engine Collaborator Geometry / Skinning | **No (CPU-only)** | **Zero conflict** — untouched by tracks/follow/zones. |
| **Fragment `buffer(15)` / `buffer(24)`** | Reserved Engine Collaborator Lighting / Post | **No (CPU-only)** | **Zero conflict** — untouched by tracks/follow/zones. |
| **Textures `48–51`** | Reserved Engine Collaborator Shadow / Look-Dev Maps | **No (CPU-only)** | **Zero conflict** — untouched by tracks/follow/zones. |
| **Post-Process `CameraOpticsGpuPacket`** | `CameraDirector::buildGpuOpticsPacket()` (host) | Indirectly driven via `CameraPose::lens` (`focalLengthMm`, `apertureFStop`, `focusDistanceCm`) | Reuses standard host `CameraOptics.h` contract; `subjectFadeAlpha` feeds character dither/opacity material uniform separately. |
| **Audio / Gameplay Events** | `engine::events::EventBus` | Emits `CinematicCueEvent` (ring capacity `128`) on vista crest threshold | Lock-free ring publish (`publishImmediate(0u, kGlobalDomain, ev)`), zero GPU state mutation. |

---

## 3. CameraTrackSystem: Arc-Length Splines, Carts, Dual Rails & Vista Cranes

Source: [CameraTrackSystem.hpp](../../Camera/TracksAndFollow/CameraTrackSystem.hpp)

### 3.1 Spline Curve Formulations (`SplineCurveType`)

`CameraSplineTrack` converts authored `SplineTrackKnot` arrays into double-precision cubic Hermite segments (`HermiteSegment`) for BOTH camera position (`p0, p1, m0, m1`) and look-at hint (`aimP0, aimP1, aimM0, aimM1`):

$$
\mathbf{P}(u) = h_{00}(u)\,\mathbf{p}_0 + h_{10}(u)\,\mathbf{m}_0 + h_{01}(u)\,\mathbf{p}_1 + h_{11}(u)\,\mathbf{m}_1, \quad u \in [0, 1]
$$

where the cubic Hermite basis polynomials and derivatives are:

$$
\begin{aligned}
h_{00}(u) &= 2u^3 - 3u^2 + 1, & h'_{00}(u) &= 6u^2 - 6u, \\
h_{10}(u) &= u^3 - 2u^2 + u, & h'_{10}(u) &= 3u^2 - 4u + 1, \\
h_{01}(u) &= -2u^3 + 3u^2, & h'_{01}(u) &= -6u^2 + 6u, \\
h_{11}(u) &= u^3 - u^2, & h'_{11}(u) &= 3u^2 - 2u.
\end{aligned}
$$

Three tangent parameterizations are supported via `SplineCurveType`:

1. **`CentripetalCatmullRom` (Default — $\alpha = 0.5$, Guaranteed Zero Cusps & Zero Self-Intersections):**
   Given four consecutive knot positions $(\mathbf{p}_0, \mathbf{p}_1, \mathbf{p}_2, \mathbf{p}_3)$, define centripetal knot intervals $d_k = \sqrt{\max(\|\mathbf{p}_{k+1} - \mathbf{p}_k\|, 10^{-12})}$. Exact Barry-Goldman first derivatives at $t_1$ and $t_2$ are rescaled by $d_1$ onto $u \in [0, 1]$:
   $$
   \mathbf{m}_1 = d_1 \left( \frac{\mathbf{p}_1 - \mathbf{p}_0}{d_0} - \frac{\mathbf{p}_2 - \mathbf{p}_0}{d_0 + d_1} + \frac{\mathbf{p}_2 - \mathbf{p}_1}{d_1} \right), \quad
   \mathbf{m}_2 = d_1 \left( \frac{\mathbf{p}_2 - \mathbf{p}_1}{d_1} - \frac{\mathbf{p}_3 - \mathbf{p}_1}{d_1 + d_2} + \frac{\mathbf{p}_3 - \mathbf{p}_2}{d_2} \right).
   $$
   Unlike uniform Catmull-Rom, centripetal parameterization eliminates loops and overshoots when artists place closely spaced detail knots next to wide vista spans.
2. **`KochanekBartelsTcb` (Tension / Continuity / Bias):**
   Per-knot custom `(tension, continuity, bias)` when `knot.useCustomTcb == true`, otherwise track defaults (`defaultTcbTension`, `defaultTcbContinuity`, `defaultTcbBias`). Outgoing tangent $\mathbf{m}_i^{\text{out}}$ (for segment $i \to i+1$) and incoming tangent $\mathbf{m}_j^{\text{in}}$ (for segment $j-1 \to j$) follow:
   $$
   \begin{aligned}
   \mathbf{m}^{\text{out}} &= \tfrac{1}{2}(1-T)(1+C)(1+B)(\mathbf{p}_{\text{curr}} - \mathbf{p}_{\text{prev}}) + \tfrac{1}{2}(1-T)(1-C)(1-B)(\mathbf{p}_{\text{next}} - \mathbf{p}_{\text{curr}}), \\
   \mathbf{m}^{\text{in}}  &= \tfrac{1}{2}(1-T)(1-C)(1+B)(\mathbf{p}_{\text{curr}} - \mathbf{p}_{\text{prev}}) + \tfrac{1}{2}(1-T)(1+C)(1-B)(\mathbf{p}_{\text{next}} - \mathbf{p}_{\text{curr}}).
   \end{aligned}
   $$
   Use $T \to +1$ to tighten corners into crisp linear pans, $C < 0$ for intentional corner breaks, and $B \neq 0$ to overshoot/undershoot ahead of an action beat.
3. **`UniformCatmullRom`:** Standard central differences $\mathbf{m}_0 = \tfrac{1}{2}(\mathbf{p}_2 - \mathbf{p}_0)$, $\mathbf{m}_1 = \tfrac{1}{2}(\mathbf{p}_3 - \mathbf{p}_1)$ (identical to TCB at $T=C=B=0$).

**Boundary Handling:**
- **Open Splines (`closedLoop_ == false`):** Phantom endpoints are linearly reflected (`fetchPos(-1) = 2*p[0] - p[1]`, `fetchPos(n) = 2*p[n-1] - p[n-2]`), yielding natural zero-curvature end tangents.
- **Closed Loops (`closedLoop_ == true`):** Indices wrap modulo $n$; a degenerate 2-knot loop automatically degrades safely to an open segment during `rebuildArcLengthTable()`.

### 3.2 Exact 5-Point Gauss-Legendre Arc-Length Quadrature & Safeguarded Newton Inversion

Evaluating a cubic Hermite spline uniformly in parameter $u$ causes visible speed surging because $\|\mathbf{P}'(u)\|$ varies across curved segments. `CameraSplineTrack::rebuildArcLengthTable()` subdivides each segment into `substepsPerSegment_` sub-intervals (default `32`) and integrates exact physical arc length over each $[u_A, u_B]$ via **5-point Gauss-Legendre quadrature** (exact for polynomials up to degree 9):

$$
\Delta s(u_A, u_B) = \int_{u_A}^{u_B} \|\mathbf{P}'(u)\|\,du \approx \frac{u_B - u_A}{2} \sum_{k=0}^{4} w_k \left\|\mathbf{P}'\!\left(\frac{u_A + u_B}{2} + \frac{u_B - u_A}{2}\,x_k\right)\right\|
$$

| Node Index $k$ | Gauss-Legendre Abscissa `kGlNodes[k]` | Gauss-Legendre Weight `kGlWeights[k]` |
| :---: | :---: | :---: |
| `0` | `-0.90617984593866399280` | `0.23692688505618908751` |
| `1` | `-0.53846931010568309104` | `0.47862867049936646804` |
| `2` | ` 0.00000000000000000000` | `0.56888888888888888889` |
| `3` | `+0.53846931010568309104` | `0.47862867049936646804` |
| `4` | `+0.90617984593866399280` | `0.23692688505618908751` |

**Arc-Length Inversion (`mapArcLengthToSegmentU(sCm, outSeg, outU)`):**
1. Normalize `sCm` (modulo `totalLengthCm_` for closed loops, clamp `[0, totalLengthCm_]` for open splines).
2. Binary search (`std::upper_bound`) in `lutArcCm_` in $O(\log(N \cdot M))$ time to bracket `[lo, hi] = [uBase, uBase + du]` with `sBase = lutArcCm_[idxLo]`.
3. Initialize $u$ via linear interpolation inside the sub-interval.
4. Run up to `newtonIterations_` (default `6`) safeguarded Newton-Raphson iterations using exact GL5 evaluation:
   $$
   e(u) = \Delta s_{\text{GL5}}(u_{\text{base}}, u) - (s_{\text{target}} - s_{\text{base}}), \qquad
   u_{\text{next}} = u - \frac{e(u)}{\|\mathbf{P}'(u)\|}.
   $$
   If $|e(u)| \le \text{arcLengthToleranceCm}$ (default `0.005 cm` = `0.05 mm`), terminate early. If a Newton step exits the shrinking bracket `(lo, hi)` or encounters a near-zero derivative (`spd <= 1e-9`), fall back cleanly to bisection `0.5 * (lo + hi)`. On tight S-bends this achieves **`< 0.001 mm`** reparameterization error with zero allocations.

### 3.3 Optical Knot Interpolation (`assembleSample` & `toCameraPose`)

Within each segment, scalar knot attributes blend via $C^1$ cubic smoothstep $s(u) = u^2(3 - 2u)$ using physically correct perceptual spaces:

| Attribute | Interpolation Space | Exact Formula | `CameraLens` Conversion (`toCameraPose`) |
| :--- | :--- | :--- | :--- |
| `rollRad` | Linear | $r_0 + (r_1 - r_0)\,s$ | Passed to `CameraPose::lookAt(..., rollRad)` |
| `focalLengthMm` | $\log_2$ (perceptual zoom) | $\exp_2(\log_2 f_0 + (\log_2 f_1 - \log_2 f_0)\,s)$ | Clamped to `[kLensMinFocalMm, kLensMaxFocalMm]` |
| `apertureTStop` | $\log_2$ (exposure stops) | $\exp_2(\log_2 T_0 + (\log_2 T_1 - \log_2 T_0)\,s)$ | Converted to geometric $f$-number via $N = T \sqrt{\tau}$ (`tau = defaultOpticalTransmission`) |
| `focusDistanceM` | Diopter ($1/d$) | $1 / \max\!\big(\frac{1}{d_0} + (\frac{1}{d_1} - \frac{1}{d_0})s,\, 10^{-4}\big)$ | `focusDistanceCm = max(focusDistanceM * 100.0f, 10.0f)` |
| `speedScale` | Linear | $\max(v_0 + (v_1 - v_0)\,s,\, 0.01)$ | Multiplies `dollySpeedCmPerSec_` in `TimeSpeedDolly` |

### 3.4 Hairpin-Safe Windowed Monotonic Projection (`projectPointWindowedArcCm`)

Global nearest-point projection (`projectPointGlobalArcCm`) catastrophically snaps a dolly camera across switchbacks or hairpin corridors when the player walks near an adjacent leg of the spline. `projectPointWindowedArcCm` solves this permanently in $O(1)$ per-sample time (~15× faster than arc-space searching):

1. Bracket an arc-length window `[hintArcCm - halfWindowCm, hintArcCm + halfWindowCm]` around the cart's current position (unwrapping cycle offsets for closed loops).
2. Map ONLY the two window endpoints to unwrapped global Hermite parameter `[tLo, tHi]` via fast $O(\log N)$ `mapArcLengthToSegmentUApprox` (zero GL5 Newton inside the search loop!).
3. Evaluate `coarseSamples + 1` (default `24`) direct cubic Hermite positions in `[tLo, tHi]` to find the closest bracket `[bestT - step, bestT + step]`.
4. Refine to sub-millimetre precision with `goldenIters` (default `12`) golden-section iterations (`kTrackGoldenRatioInv = 0.61803398874989484820`).
5. Convert the single winning `refinedT` back to exact arc length via `arcLengthAtGlobalParam(refinedT)`.

### 3.5 The Four `CameraTrackCart` Drive Modes

1. **Mode 1A — `stepTimeSpeedDolly(dtSec)` (`TrackDriveMode::TimeSpeedDolly`):**
   Advances `currentArcCm_` by `dollySpeedCmPerSec_ * curSample.speedScale * dtSec * dollyDirection_`. Supports `DollyPlaybackWrap::Clamp`, `Loop` (also forced automatically on closed tracks), and `PingPong` (exact reflection at `0` and `totalL` with direction inversion).
2. **Mode 1B — `evaluateEasedNormalizedDolly(normalizedTime01)`:**
   Stateless deterministic evaluation along a $C^1/C^2$ smooth trapezoidal velocity profile with configurable `easeInFraction` ($e_{\text{in}} \in [0, 0.49]$) and `easeOutFraction` ($e_{\text{out}} \in [0, 0.49]$). Let $\text{plateau} = \max(1 - e_{\text{in}} - e_{\text{out}}, 0)$ and $\text{normArea} = \tfrac{1}{2}e_{\text{in}} + \text{plateau} + \tfrac{1}{2}e_{\text{out}}$. Integrating the cubic smoothstep velocity ramp $v(r) = 3r^2 - 2r^3$ gives exact displacement integral $I(r) = r^3(1 - 0.5 r)$:
   $$
   s_{\text{frac}}(t) =
   \begin{cases}
   \dfrac{e_{\text{in}}\, I(t / e_{\text{in}})}{\text{normArea}}, & t < e_{\text{in}}, \\[8pt]
   \dfrac{0.5\,e_{\text{in}} + (t - e_{\text{in}})}{\text{normArea}}, & e_{\text{in}} \le t \le 1 - e_{\text{out}}, \\[8pt]
   1 - \dfrac{e_{\text{out}}\, I((1 - t) / e_{\text{out}})}{\text{normArea}}, & t > 1 - e_{\text{out}}.
   \end{cases}
   $$
3. **Mode 2 — `stepSubjectProjectedCart(subjectPosCm, dtSec, subjectAimOffsetCm)` (`TrackDriveMode::SubjectProjectedCart`):**
   Projects `subjectPosCm` inside `±searchWindowCm` around `currentArcCm_`, computes shortest signed arc delta `deltaS` (wrapping across `±totalL/2` on closed loops), suppresses idle micro-chatter when `|deltaS| <= hysteresisDeadbandCm` (exponentially bleeding `arcVelCmPerSec_`), and otherwise steps a critically-damped spring (`trackingOmega`) while **strictly clamping applied per-frame displacement** to `±maxStepPerFrameCm` and velocity to `±maxStepPerFrameCm / dtSec`. Finally blends look target between the spline's authored `lookAtHintCm` and `subjectPosCm + subjectAimOffsetCm` using `subjectLookBlend`.
4. **Mode 3 — `evaluateDualPathRail(progress01, dtSec)` (`TrackDriveMode::DualPathLookAtRail`):**
   Evaluates `primaryTrack_` (camera eye) and `aimTrack_` (independent look target) in lockstep either by physical arc-length fraction (`syncByArcLengthRatio == true`, plus optional signed `aimLeadDistanceCm`) or by normalized knot parameter `u`. Applies critically-damped roll smoothing (`rollDampingOmega`) and auto-updates `focusDistanceCm = max(||aimPos - camPos||, 25 cm)`.
5. **Mode 4 — `stepCraneJibAndVista(in, dtSec, eventBus, frameIndex)` (`TrackDriveMode::CraneJibAndVistaRig`):**
   Signature *Death Stranding 2* monumental ridge-crest boom:
   - Tracks `in.vistaOpenness01` via critically-damped spring (`vistaBlendOmega`), then shapes the scalar weight with $C^2$ quintic smootherstep $w_s = w^3(w(6w - 15) + 10)$.
   - Sweeps arm length (`baseArmLengthCm → vistaArmLengthCm + craneArmOffsetCm`), boom elevation (`baseElevationCm → vistaElevationCm`), pitch (`basePitchRad → vistaPitchRad + cranePitchOffsetRad`), and $\log_2$ focal length (`baseFocalLengthMm → vistaFocalLengthMm`, e.g., `35 mm → 21 mm`).
   - Enforces `minGroundClearanceCm` above `in.groundHeightCm`, plus an optional `800 cm` downward raycast launched from `eye.z + 300 cm` when `in.useGroundRaycast == true`. Sets `groundClearanceClamped = true` if raised.
   - Emits a single musical/UI cue (`VistaCueCallback` + `CinematicCueEvent` on `eventBus`, carrying `param0 = vistaWeight_`, `param1 = focalMm`) when `vistaWeight_ >= vistaCueThreshold`, and re-arms ONLY after `vistaWeight_ <= vistaCueThreshold - vistaCueHysteresis` (zero cue chatter at ridge edges!).

```mermaid
xychart-beta
    title "Eased Dolly Velocity (e_in=0.15, e_out=0.15) & Vista Quintic Focal Opening (35mm to 21mm)"
    x-axis "Normalized Progress t / Vista Weight w" [0.0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0]
    y-axis "Normalized Dolly Speed / Focal Length (mm)" 0 --> 40
    line "Dolly Speed Profile (x20 scale)" [0.0, 14.8, 20.0, 20.0, 20.0, 20.0, 20.0, 20.0, 20.0, 14.8, 0.0]
    line "DS2 Vista Focal Length (mm, log2 quintic)" [35.0, 34.8, 33.9, 32.1, 29.6, 27.1, 24.8, 23.0, 21.8, 21.1, 21.0]
```

---

## 4. SmartFollowAndFraming: Multi-Whisker Occlusion, Follow, Horror & Boss Lock-On

Source: [SmartFollowAndFraming.hpp](../../Camera/TracksAndFollow/SmartFollowAndFraming.hpp)

### 4.1 `MultiWhiskerOcclusionSolver`: Predictive Anti-Occlusion Without Head-Slamming

A traditional single-ray spring arm slams the camera forward into the character's head whenever the player brushes past a lamppost, doorway frame, or corridor pillar. `MultiWhiskerOcclusionSolver` replaces single-ray pull-in with a four-stage spatial sensing pipeline that runs in zero heap allocations:

#### Stage 1: Configurable $N$-Whisker Cone Topology (`rebuildWhiskerLayout`)

`whiskerCount` has **no arbitrary upper cap** (`requireUintAtLeast("whisker_count", 3u)`). Default is `7`; *Resident Evil Requiem* uses `9`; upward overrides (`13+`) automatically populate an outer circumferential ring:

| Whisker Index | Role | Origin Scale `(lat, vert)` | Angular Spread `(yaw, pitch)` | Side Tags `(lat, vert)` | `isInnerFlank` |
| :---: | :--- | :---: | :---: | :---: | :---: |
| `0` | Center primary line-of-sight probe | `(0.0, 0.0)` | `(0.0, 0.0)` | `(0, 0)` | `false` |
| `1` | Inner left flank (spans `minOccluderWidthCm`) | `(-1.0 * innerOffset, 0.0)` | `(-0.35, 0.0)` | `(-1, 0)` | **`true`** |
| `2` | Inner right flank (spans `minOccluderWidthCm`) | `(+1.0 * innerOffset, 0.0)` | `(+0.35, 0.0)` | `(+1, 0)` | **`true`** |
| `3` (`count >= 5`) | Outer left predictive corner probe | `(-1.25, 0.0)` | `(-1.0, 0.0)` | `(-1, 0)` | `false` |
| `4` (`count >= 5`) | Outer right predictive corner probe | `(+1.25, 0.0)` | `(+1.0, 0.0)` | `(+1, 0)` | `false` |
| `5` (`count >= 7`) | Upper ceiling / lintel clearance probe | `(0.0, +1.0)` | `(0.0, +0.75)` | `(0, +1)` | `false` |
| `6` (`count >= 7`) | Lower floor / railing clearance probe | `(0.0, -1.0)` | `(0.0, -0.75)` | `(0, -1)` | `false` |
| `7` (`count >= 9`) | Upper-left diagonal doorway probe | `(-0.9, +0.8)` | `(-0.75, +0.60)` | `(-1, +1)` | `false` |
| `8` (`count >= 9`) | Upper-right diagonal doorway probe | `(+0.9, +0.8)` | `(+0.75, +0.60)` | `(+1, +1)` | `false` |
| `9..N-1` (`count > 9`) | Dynamic extra ring at $\theta_i = (i + 0.5)\frac{2\pi}{N-9}$ | `(1.1 cos θ, 1.1 sin θ)` | `(0.9 cos θ, 0.9 sin θ)` | sign($\cos\theta$, $\sin\theta$, `±0.2` deadband) | `false` |

Here `innerOffset = max(whiskerLateralOffsetCm, 0.5 * minOccluderWidthCm + 2.0)` guarantees the two inner flanking rays bracket any streetlamp, tree trunk, or column narrower than `minOccluderWidthCm` (default `32 cm`). Each ray has direction `normalize(armDir + rightDir * tan(yawAngle) + upDir * tan(pitchAngle))` and length `desiredDist + probeRadiusCm`, contributing a normalized occlusion pressure:
$$
p_i = \operatorname{clamp}\!\left(1 - \frac{d_{\text{hit}, i} - r_{\text{probe}}}{\max(d_{\text{desired}}, 1)},\, 0,\, 1\right).
$$

#### Stage 2: Thin-Obstacle / Lamppost Rejection
If whisker `0` hits at `centerHitDist`, the solver checks whether BOTH inner flanking probes (`1` and `2`) either miss completely OR pass cleanly beyond `centerHitDist + 2 * probeRadiusCm`. If both pass past, `thinHitDurationSec_` accumulates `dtSec`. While `thinHitDurationSec_ <= thinObstacleGraceSec` (default `0.28 s`), `thinRejected = true` — the camera glides straight past the thin post without bouncing! If the player stops behind a pillar longer than `thinObstacleGraceSec`, rejection expires and the solver smoothly slides or pulls in so the character never remains hidden.

#### Stage 3: Predictive Lateral & Vertical Corner Slide + Slid Verification Cast
Directional pressures average per side (`leftPressure`, `rightPressure`, `topPressure`, `bottomPressure`). When an asymmetric obstacle appears (`leftBlocked > 0 && rightBlocked == 0`, vice versa, or `|leftPressure - rightPressure| > 0.15`), the solver computes a target lateral slide away from the wall:
$$
\Delta_{\text{lat}} = \operatorname{sign}(p_L - p_R) \cdot \max\!\big(\operatorname{clamp}(1.45\,|p_L - p_R|, 0, 1),\; b_{\text{corner}}\big) \cdot \Delta_{\text{lat,max}},
$$
where `b_corner = 0.45` whenever one entire side is unobstructed. Vertical bias `bottomPressure - topPressure` similarly lifts the camera off sloped floors or ducks under low lintels up to `±maxVerticalSlideCm`. Both slides advance via critically-damped springs (`slideOmega`).

Critically, **Stage 3 never trusts the slid position blindly**: it fires a verification ray from `pivotCm` to `slidDesiredEye = desiredEyeCm + rightDir * currentLateralSlideCm_ + upDir * currentVerticalSlideCm_`. If the slid sightline is unobstructed, the camera keeps its full arm length! Only if the slid ray STILL hits solid geometry does `allowedDist` pull inward (`pullInOmega`, snapping immediately on direct `centerHit` for zero wall-clipping frames) and later recover via critically-damped spring (`recoverOmega`).

#### Stage 4: Near-Clip Subject Fade Signal (`subjectFadeAlpha`)
In cramped closets or dead-end corners where `effectiveDist` compresses below `nearFadeStartCm` (`85 cm`), `subjectFadeAlpha` ramps smoothly from `1.0` to `0.0` at `nearFadeEndCm` (`28 cm`) using $C^2$ quintic smootherstep:
$$
\alpha_{\text{fade}} = S_5\!\left(\frac{d_{\text{eff}} - d_{\text{end}}}{\max(d_{\text{start}} - d_{\text{end}},\, 1)}\right), \qquad S_5(u) = u^3(u(6u - 15) + 10).
$$
Bind `occlusion.subjectFadeAlpha` to your character shader's screen-door dither or alpha-clip threshold so the camera never reveals hollow inside-head polygons.

```mermaid
xychart-beta
    title "Near-Clip Subject Fade Alpha (85->28cm) & Parry Micro-Zoom Punch Envelope (u_peak=0.22)"
    x-axis "Normalized Input u (Fade Distance Ratio / Punch Time Ratio)" [0.0, 0.1, 0.22, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0]
    y-axis "Normalized Weight [0.0 .. 1.0]" 0.0 --> 1.05
    line "subjectFadeAlpha S5(u) (0 at 28cm -> 1 at 85cm)" [0.00, 0.01, 0.08, 0.16, 0.32, 0.50, 0.68, 0.84, 0.94, 0.99, 1.00]
    line "Parry Punch Envelope evalPunchEnvelope(u)" [0.00, 0.42, 1.00, 0.99, 0.92, 0.75, 0.52, 0.29, 0.12, 0.02, 0.00]
```

### 4.2 `ScreenSpaceFollowController`: Dead-Zone, Soft-Zone, Look-Ahead & Slope Framing

`ScreenSpaceFollowController` provides Cinemachine-grade screen-space composition with zero-allocation C++20 springs:

1. **Velocity Look-Ahead Spring:** Projects `rawLookAhead = subjectVelCmPerSec * velocityLookAheadSec`, clamps magnitude to `maxLookAheadCm` (default `95 cm`), and tracks it via `stepCriticallyDampedSpring3` (`lookAheadOmega = 6.0`).
2. **Smooth Shoulder Swap & Slope Pitch Bias:** Springs `currentShoulderSide_` (`-1` left ↔ `+1` right, `shoulderSwapOmega = 10.0`) and `currentSlopePitchBias_` (`clamp(groundSlopeRad * slopePitchGain, ±slopePitchMaxRad)`, `slopePitchOmega = 5.0`) so climbing stairs automatically tilts up to reveal threats ahead, while descending hills pitches down to show footholds.
3. **Shoulder-Anchored NDC Dead-Zone / Soft-Zone / Hard-Edge Composition:**
   Projects `anchoredSubjectPivot = rawPivot + lastPose_.right() * (currentShoulderSide_ * shoulderOffsetCm)` into `lastPose_` NDC (`[-1, +1]`) via `follow_detail::projectToNdc`. Anchoring by the shoulder offset ensures the dead-zone sits squarely on the character's authored screen rest position even in asymmetric OTS framing!
   - **Inside Dead-Zone (`|x| <= deadZoneNdcX`, `|y| <= deadZoneNdcY`, speed `< 1 cm/s`):** `insideDeadZone = true`; camera stays rock-steady while gently decaying residual pivot velocity (`exp(-softZoneTrackingOmega * dtSec)`).
   - **Inside Soft-Zone (`deadZone < |coord| <= softZone`):** Weight ramps smoothly via $S_5((|c| - d) / (s - d))$, combined with velocity drive `min(|v|/150, 1) * 0.65`; tracking stiffness scales gently as `softZoneTrackingOmega * max(effectiveW, 0.15)`.
   - **Past Soft-Zone / Hard Edge (`|coord| > softZone` or behind near plane):** Tracking snaps up to `hardEdgeTrackingOmega` (`24.0`) so the subject can never sprint off-screen.
4. **Anti-Occlusion & Focus Coupling:** Hands `(shoulderPivot, desiredEye)` to `MultiWhiskerOcclusionSolver`, sets `lens.focusDistanceCm = max(effectiveArmLengthCm, 25 cm)`, and caches `lastPose_` for next frame's NDC projection.

### 4.3 `SurvivalHorrorCameraRig`: *Resident Evil Requiem* Tension Craft

Built for claustrophobic corridors, sudden dread, and continuous perspective shifts:

1. **Zero-Seam OTS ↔ True First-Person Blend (`perspectiveBlend01`):**
   Tracks `in.perspectiveBlend01` via a single critically-damped spring (`perspectiveBlendOmega = 11.0`, already $C^2$ smooth — deliberately avoiding a redundant second S-curve that would spike mid-transition velocity!). Blends eye position continuously from `otsResolvedEye` (`135 cm` behind shoulder, `45 mm` lens) directly into `fpEye` (`headWorldPosCm + lookDir * fpEyeForwardCm`, `28 mm` lens), with focal length interpolated in $\log_2$ space. Anti-occlusion smoothly disengages once `pBlend >= 0.999f`.
2. **Weighted Flashlight / Aim Micro-Lag:**
   Camera yaw and pitch chase `in.aimYawRad` / `in.aimPitchRad` through critically-damped springs (`aimLagOmega = 14.0`, `10.5` in the *RE Requiem* preset), clamped strictly within `±aimLagMaxRad` (`0.18 rad ≈ 10.3°`, `0.22 rad` in preset) so sharp flick turns carry heavy analog camera inertia without ever losing sight of the reticle. Exposes `out.aimLagYawRad` and `out.aimLagPitchRad` for weapon/flashlight rig coupling.
3. **Heart-Rate Breathing Sway & Tension Dutch Cant:**
   Frequency scales linearly with `fearIntensity01` from `fearBreathingBaseHz` (`0.28 Hz`) to `fearBreathingMaxHz` (`0.95 Hz`), modulating pitch (`sin(phase)`), yaw (`cos(0.5 * phase)`), and a creeping Dutch cant roll (`(0.65 + 0.35 * sin(0.35 * phase)) * fearDutchMaxRad * fear`).
4. **Tight-Corridor Graceful Shoulder Compression:**
   Measures corridor width either from `in.corridorWidthCm` or dynamically via opposing left/right wall raycasts (`in.probeCorridorWalls == true`), computing `shoulderScale = lerp(corridorMinShoulderScale, 1.0, S5(measuredW / corridorCompressWidthCm))`. Narrow hallways smoothly center the OTS camera behind the spine instead of slamming into drywall.
5. **Wall-Safe Corner Lean / Peek:**
   `in.leanAmount` (`[-1..+1]`) springs lateral offset (`±cornerLeanOffsetCm`) and head roll (`±cornerLeanRollRad`). Even in pure first-person (`pBlend == 1.0`), a dedicated lateral raycast from `fpBaseEye` enforces a `12 cm` wall buffer so leaning beside a doorframe can never clip through geometry to reveal the next room.

### 4.4 `PrecisionBossLockOnRig`: *Lies of P* Multi-Target Lock-On & *Death Stranding 2* Carried Mass

1. **Zero-Cap Multi-Target Framing (`scratchTargets_`):**
   Pre-reserves `maxGroupTargets` (default `8`, `16` in *Lies of P* preset, `32` tested at zero steady-state allocations). Computes a priority-weighted centroid (`weightedCenter`) AND exact bounding spans (`minZ..maxZ`, `minHorizX..maxHorizX`, `minAlongFwd..maxAlongFwd`) covering BOTH the player (`playerHeightCm`) and every active target (`tgt.heightCm`, `tgt.boundingRadiusCm`).
2. **Dynamic Bounding-Frustum Arm Length & Pitch Elevation:**
   From active focal length `focalMm = baseFocalLengthMm_ + activePunchZoomMm`, computes usable horizontal and vertical half-tangents scaled by `frustumFillMargin` (`0.78`):
   $$
   \tan_{\text{usable}, H} = \frac{f_{\text{margin}}}{s_x}, \qquad
   \tan_{\text{usable}, V} = \frac{f_{\text{margin}}}{s_x \cdot \text{aspect}}, \qquad
   d_{\text{req}} = \max\!\left(d_{\text{base}},\; \frac{H_{\text{half}}}{\tan_{\text{usable}, V}} - c_{\text{fwd}} + 75,\; \frac{W_{\text{half}}}{\tan_{\text{usable}, H}} - c_{\text{fwd}} + 75\right).
   $$
   When a `4.5 m` boss leaps into the air or flankers spread wide, `currentArmLenCm_` pulls back smoothly (up to `maxArmLengthCm = 760 cm`, `820 cm` in *Lies of P* preset) and `currentPitchRad_` tilts upward (rate-limited to `maxPitchRateRadPerSec`) toward `groupFocusPoint = 0.75 * boxFocusPoint + 0.25 * weightedCenter`. Every frame also verifies `out.allTargetsInsideFrustum` by projecting every target's midpoint and crown (`heightCm`) into final NDC.
3. **Anti-Whip-Pan Overhead Zenith Guard:**
   When a towering boss leaps nearly directly above the player, `atan2(toPrimary.y, toPrimary.x)` would ordinarily spin `180°` in one frame! `PrecisionBossLockOnRig` measures elevation angle $\theta_{\text{elev}} = \operatorname{atan2}(|\Delta z|, \max(d_{\text{flat}}, 1))$ against `zenithThreshold = π/2 - overheadZenithConeRad` (`0.42 rad ≈ 24°`). Inside the zenith cone, yaw tracking gain attenuates via $1 - S_5((\theta_{\text{elev}} - \theta_{\text{thresh}}) / \theta_{\text{cone}})$, and total yaw step is **strictly hard-clamped** to `±maxYawRateRadPerSec * dtSec` (`3.2 rad/s`, `2.8 rad/s` in *Lies of P* preset).
4. **Asymmetric Parry / Fatal-Attack Micro-Zoom Punch-In (`triggerCombatPunch`):**
   Triggers a snappy asymmetric envelope peaking at $u_{\text{peak}} = 0.22$ (first `22%` of `durationSec` punches in via $S_5(u/0.22)$; remaining `78%` eases out via $1 - S_5((u-0.22)/0.78)$). Simultaneously adds `+punchZoomDeltaMm` focal compression and pulls arm length inward by `-punchPullCm` (clamped at `0.65 * baseArmLengthCm`), delivering unmistakable visceral weight on perfect parries without breaking lock-on framing.
5. **Soft Strafe Auto-Recenter & Heavy Carried-Mass Stride Sway:**
   Lateral player velocity perpendicular to camera forward adds gentle yaw bias `(strafeSpeed / max(flatDist, 150)) * strafeRecenterBias`. Simultaneously, if `in.carriedMassKg > 0` and horizontal speed exceeds `4.4 cm/s`, `stridePhaseRad_` advances at `carriedMassStrideHz * speedFactor` to inject physical backpack inertia:
   - Lateral bob: $\sin(\phi) \cdot \text{carriedMassMaxSwayCm} \cdot (\text{massFactor} \cdot \text{speedFactor})$
   - Vertical footstep dip: $-|\cos(\phi)| \cdot 0.55 \cdot \text{carriedMassMaxSwayCm} \cdot (\text{massFactor} \cdot \text{speedFactor})$
   - Stride roll: $\sin(\phi) \cdot \text{carriedMassMaxRollRad} \cdot (\text{massFactor} \cdot \text{speedFactor})$

---

## 5. CameraZonesAndOneShotDirector: Feathered SDF Zones, C2 Bridges & Continuity Guard

Source: [CameraZonesAndOneShotDirector.hpp](../../Camera/TracksAndFollow/CameraZonesAndOneShotDirector.hpp)

### 5.1 Feathered Spatial Camera Zones (`CameraZoneVolume` & `CameraZoneBlender`)

Level designers author spatial camera behavior overrides (narrow alleys, boss arenas, panoramic lookouts, curved tunnels) using four exact signed-distance primitives (`CameraZoneShape`):

| `CameraZoneShape` | Factory Helper | Exact Signed Distance $\mathrm{SDF}(\mathbf{x})$ (cm, $\le 0$ inside core) |
| :--- | :--- | :--- |
| `Box` | `CameraZoneVolume::makeBox(id, prio, center, halfExt, feather, prof, rot)` | $\mathbf{p} = \mathbf{q}^{-1}(\mathbf{x} - \mathbf{c}),\;\mathbf{d} = |\mathbf{p}| - \mathbf{h},\;\|\max(\mathbf{d}, \mathbf{0})\| + \min(\max(d_x, d_y, d_z), 0)$ |
| `Sphere` | `CameraZoneVolume::makeSphere(id, prio, center, radius, feather, prof)` | $\|\mathbf{x} - \mathbf{c}\| - R$ |
| `Capsule` | `CameraZoneVolume::makeCapsule(id, prio, ptA, ptB, radius, feather, prof)` | $t = \operatorname{clamp}\!\left(\frac{(\mathbf{x}-\mathbf{a})\cdot(\mathbf{b}-\mathbf{a})}{\|\mathbf{b}-\mathbf{a}\|^2}, 0, 1\right),\;\|\mathbf{x} - (\mathbf{a} + t(\mathbf{b}-\mathbf{a}))\| - R$ |
| `SplineCorridor` | `CameraZoneVolume::makeSplineCorridor(id, prio, splinePtr, radius, feather, prof)` | `projectPointGlobalArcCm(x, corridorSamples, 8, &distCm)` $\implies \text{distCm} - R$ |

**$C^2$ Quintic Feathering (`evaluateWeight`):**
Inside the core ($\mathrm{SDF} \le 0$), weight is `1.0`. Beyond `featherMarginCm` ($\mathrm{SDF} \ge F$), weight is `0.0`. Inside the feather band $0 < \mathrm{SDF} < F$, let $u = 1 - \mathrm{SDF}/F$:
$$
w(\mathbf{x}) = S_5(u) = u^3\big(u(6u - 15) + 10\big), \qquad w'(0) = w'(1) = w''(0) = w''(1) = 0.
$$
Because both the first and second spatial derivatives vanish identically at the core boundary and outer margin, walking across overlapping zones never creates acceleration kinks or lens-zoom pops.

**Priority Stack Compositing (`CameraZoneBlender::evaluate`):**
1. Evaluates all zones into pre-reserved `activeScratch_` (`0` allocations), keeping entries with `w > blendEpsilon` (`1e-4`).
2. Sorts ascending by `(priority, zoneId)` so higher-priority volumes composite cleanly on top of ambient macro zones.
3. Caps active compositing to the top `maxActiveBlendStack` (`16`) highest-priority contributors and folds them sequentially via `blendCameraZoneProfiles(accum, zone.profile, weight)` — blending `focalLengthMm` and `apertureFStop` in $\log_2$ space while linearly blending `desiredArmLengthCm`, `shoulderOffsetCm`, `pitchOffsetRad`, `perspectiveBlend01`, `vistaOpenness01`, and `corridorWidthHintCm`.

### 5.2 Double-Precision $C^2$ Quintic Hermite One-Shot Director (`OneShotCutsceneDirector`)

Hard-cutting from gameplay to a cutscene shatters immersion; blending with naive linear or cubic smoothstep creates a noticeable velocity hitch whenever the player or cutscene camera is already moving. `OneShotCutsceneDirector` achieves *God of War* / *Death Stranding 2* single-take continuity by solving an exact **5th-degree ($C^2$) Quintic Hermite** boundary-value problem in `double` precision (`simd_double3`) over normalized bridge time $u = t / T \in [0, 1]$:

Let $\mathbf{m}_0 = \mathbf{v}_0 T$, $\mathbf{m}_1 = \mathbf{v}_1 T$, $\mathbf{k}_0 = \mathbf{a}_0 T^2$, $\mathbf{k}_1 = \mathbf{a}_1 T^2$. The six exact quintic Hermite basis polynomials and their first and second derivatives with respect to $u$ are:

$$
\begin{aligned}
h_{00}(u) &= 1 - 10u^3 + 15u^4 - 6u^5, & h'_{00}(u) &= -30u^2 + 60u^3 - 30u^4, & h''_{00}(u) &= -60u + 180u^2 - 120u^3, \\
h_{10}(u) &= u - 6u^3 + 8u^4 - 3u^5, & h'_{10}(u) &= 1 - 18u^2 + 32u^3 - 15u^4, & h''_{10}(u) &= -36u + 96u^2 - 60u^3, \\
h_{20}(u) &= \tfrac{1}{2}u^2 - \tfrac{3}{2}u^3 + \tfrac{3}{2}u^4 - \tfrac{1}{2}u^5, & h'_{20}(u) &= u - \tfrac{9}{2}u^2 + 6u^3 - \tfrac{5}{2}u^4, & h''_{20}(u) &= 1 - 9u + 18u^2 - 10u^3, \\
h_{01}(u) &= 10u^3 - 15u^4 + 6u^5, & h'_{01}(u) &= 30u^2 - 60u^3 + 30u^4, & h''_{01}(u) &= 60u - 180u^2 + 120u^3, \\
h_{11}(u) &= -4u^3 + 7u^4 - 3u^5, & h'_{11}(u) &= -12u^2 + 28u^3 - 15u^4, & h''_{11}(u) &= -24u + 84u^2 - 60u^3, \\
h_{21}(u) &= \tfrac{1}{2}u^3 - u^4 + \tfrac{1}{2}u^5, & h'_{21}(u) &= \tfrac{3}{2}u^2 - 4u^3 + \tfrac{5}{2}u^4, & h''_{21}(u) &= 3u - 12u^2 + 10u^3.
\end{aligned}
$$

Evaluating position, analytical velocity, and analytical acceleration:
$$
\begin{aligned}
\mathbf{P}(u) &= \mathbf{p}_0 h_{00} + \mathbf{m}_0 h_{10} + \mathbf{k}_0 h_{20} + \mathbf{p}_1 h_{01} + \mathbf{m}_1 h_{11} + \mathbf{k}_1 h_{21}, \\
\mathbf{V}(u) &= \frac{1}{T}\big(\mathbf{p}_0 h'_{00} + \mathbf{m}_0 h'_{10} + \mathbf{k}_0 h'_{20} + \mathbf{p}_1 h'_{01} + \mathbf{m}_1 h'_{11} + \mathbf{k}_1 h'_{21}\big), \\
\mathbf{A}(u) &= \frac{1}{T^2}\big(\mathbf{p}_0 h''_{00} + \mathbf{m}_0 h''_{10} + \mathbf{k}_0 h''_{20} + \mathbf{p}_1 h''_{01} + \mathbf{m}_1 h''_{11} + \mathbf{k}_1 h''_{21}\big).
\end{aligned}
$$

- **Boundary Exactness Proof:**
  - At $u = 0$: $\mathbf{P}(0) = \mathbf{p}_0$, $\mathbf{V}(0) = \mathbf{v}_0$, $\mathbf{A}(0) = \mathbf{a}_0$ (**`0.000 mm`** position jump, **`0.000 cm/s`** velocity jump).
  - At $u = 1$: $\mathbf{P}(1) = \mathbf{p}_1$, $\mathbf{V}(1) = \mathbf{v}_1$, $\mathbf{A}(1) = \mathbf{a}_1$ (**`0.000 mm`** position jump, **`0.000 cm/s`** velocity jump).

#### Analytical Basis Checkpoint Table ($u \in \{0.00, 0.25, 0.50, 0.75, 1.00\}$)

| Basis / Derivative | $u = 0.00$ | $u = 0.25$ | $u = 0.50$ | $u = 0.75$ | $u = 1.00$ | Boundary Property Proven |
| :--- | :---: | :---: | :---: | :---: | :---: | :--- |
| $h_{00}(u)$ (start pos) | `1.0000` | `0.8965` | `0.5000` | `0.1035` | `0.0000` | Exact start position $\mathbf{p}_0$ at $u=0$, `0` at $u=1$ |
| $h_{10}(u)$ (start vel $\cdot T$) | `0.0000` | `0.1846` | `0.1563` | `0.0459` | `0.0000` | $h'_{10}(0) = 1.0$, $h'_{10}(1) = 0.0$ |
| $h_{20}(u)$ (start acc $\cdot T^2$) | `0.0000` | `0.0132` | `0.0156` | `0.0044` | `0.0000` | $h''_{20}(0) = 1.0$, $h''_{20}(1) = 0.0$ |
| $h_{01}(u)$ (end pos) | `0.0000` | `0.1035` | `0.5000` | `0.8965` | `1.0000` | Exact end position $\mathbf{p}_1$ at $u=1$, `0` at $u=0$ |
| $h_{11}(u)$ (end vel $\cdot T$) | `0.0000` | `-0.0459` | `-0.1563` | `-0.1846` | `0.0000` | $h'_{11}(0) = 0.0$, $h'_{11}(1) = 1.0$ |
| $h_{21}(u)$ (end acc $\cdot T^2$) | `0.0000` | `0.0044` | `0.0156` | `0.0132` | `0.0000` | $h''_{21}(0) = 0.0$, $h''_{21}(1) = 1.0$ |
| $h'_{00}(u) / h'_{01}(u)$ | `0 / 0` | `-1.0547 / +1.0547` | `-1.8750 / +1.8750` | `-1.0547 / +1.0547` | `0 / 0` | Zero spurious velocity injection at endpoints |
| $h''_{00}(u) / h''_{01}(u)$ | `0 / 0` | `-5.6250 / +5.6250` | `0.0000 / 0.0000` | `+5.6250 / -5.6250` | `0 / 0` | Zero spurious acceleration kink at endpoints |

**$\mathrm{SO}(3)$ Rotational & Optical Blending:**
- Hemisphere-aligns $\mathbf{q}_1$ to $\mathbf{q}_0$ and lifts relative rotation $\mathbf{q}_0^{-1}\mathbf{q}_1$ into tangent-space axis-angle vector $\Delta\boldsymbol{\theta} \in \mathbb{R}^3$ via `quatToAxisAngle`.
- Solves the exact same Quintic Hermite curve from $(\mathbf{0}, \boldsymbol{\omega}_0, \mathbf{0}) \to (\Delta\boldsymbol{\theta}, \boldsymbol{\omega}_1, \mathbf{0})$ and exponentiates back onto $\mathrm{SO}(3)$: $\mathbf{q}(u) = \operatorname{normalize}(\mathbf{q}_0 \cdot \exp(\tfrac{1}{2}\boldsymbol{\theta}(u)))$.
- Blends `CameraLens` via `blendLensC2` ($C^2$ quintic weight $S_5(u)$ across $\log_2$ focal length, $\log_2$ aperture f-stop, and diopter $1/d$ focus distance).
- **Dynamic Live-Exit Tracking (`updateTargetBoundary`):** If the player starts walking or panning before the exit bridge completes, calling `updateTargetBoundary(newGameplayPose, newGameplayVel)` each tick seamlessly updates $(\mathbf{p}_1, \mathbf{v}_1, \mathbf{q}_1, \Delta\boldsymbol{\theta}, \text{lens}_1)$ so control returns cleanly without snapping back to a stale exit point!
- If `use_quintic_c2_hermite == false`, falls back cleanly to $C^1$ cubic Hermite (`evalCubicHermite3`); if `match_start_end_acceleration == false`, clamps $\mathbf{a}_0 = \mathbf{a}_1 = \mathbf{0}$ (natural inflection boundaries).

### 5.3 `CinematographyContinuityGuard`: Classical Film Grammar Verification

For scenes that DO employ editorial cuts (multi-angle dialogue, boss phase reveals, reverse-shot finishers), `CinematographyContinuityGuard` verifies three classical film-grammar invariants in zero heap allocations and produces an auto-corrected `ContinuityCheckResult::correctedPose`:

1. **180° Line-of-Action Rule (`LineOfActionCrossed`, bit `0`):**
   `establishLineOfAction(actorA, actorB, establishingCam)` defines the horizontal axis $\hat{\mathbf{a}} = \text{normalize}_{XY}(\mathbf{B} - \mathbf{A})$ (requiring length $\ge \text{minAxisLengthCm}$), perpendicular normal $\hat{\mathbf{n}} = (-a_y, a_x, 0)$, midpoint $\mathbf{M} = \tfrac{1}{2}(\mathbf{A}+\mathbf{B})$, and established side sign $s_{\text{est}} = \operatorname{sign}((\mathbf{C}_{\text{est}} - \mathbf{M})\cdot\hat{\mathbf{n}})$.
   For every subsequent cut, `signedSide = ((C_prop - M) · n) * s_est`. If `signedSide < -lineOfActionMarginCm` (`-10 cm`), `LineOfActionCrossed` fires; when `autoMirrorOn180Violation == true`, the camera position is reflected directly across the vertical Line-of-Action plane:
   $$
   \mathbf{C}_{\text{mirrored}} = \mathbf{C}_{\text{prop}} - 2\big((\mathbf{C}_{\text{prop}} - \mathbf{M})\cdot\hat{\mathbf{n}}\big)\,\hat{\mathbf{n}}.
   $$
2. **30° Jump-Cut Prevention (`JumpCutWarning`, bit `1`):**
   Given `previousPose` and `proposedPose` framing `primarySubjectPosCm`, computes the horizontal angle $\Delta\psi = \arccos(\hat{\mathbf{v}}_{\text{prev},XY} \cdot \hat{\mathbf{v}}_{\text{prop},XY})$. If $\Delta\psi < \text{minCutAngleDeg}$ (default `30.0°`), `JumpCutWarning` fires and the solver rotates `workingPos` horizontally around the subject by `minCutAngleDeg + 2.0°` choosing whichever rotation sign (`+` or `-`) stays strictly deeper on the established side of the 180° Line-of-Action!
3. **Eye-Line Height Matching (`EyeLineMismatch`, bit `2`):**
   `computeEyeLineMatchPitchRad(camPos, subjectEye, counterpartEye)` aligns the camera pitch toward the speaker's eyes plus a `0.25×` elevation differential bias capturing height power dynamics between tall and short actors:
   $$
   \theta_{\text{eye}} = \operatorname{clamp}\!\left(
   \operatorname{atan2}\!\big(z_{\text{subj}} - z_{\text{cam}},\, \max(d_{XY}(\text{cam}, \text{subj}), 10)\big)
   + 0.25\,\operatorname{atan2}\!\big(z_{\text{subj}} - z_{\text{other}},\, \max(d_{XY}(\text{subj}, \text{other}), 25)\big),\;
   -1.35,\; +1.35\right).
   $$
   When `checkEyeLineMatch == true` and $|\theta_{\text{proposed}} - \theta_{\text{eye}}| > \text{eyeLineMatchToleranceDeg}$ (default `4.0°`), `EyeLineMismatch` fires and `correctedPose` re-aims cleanly at the matched eye-line pitch.

### 5.4 Sequence Diagram: One-Shot Entry, Continuity Cut & Moving-Player Exit

```mermaid
sequenceDiagram
    participant Game as Gameplay Loop
    participant Follow as ScreenSpaceFollowController
    participant OneShot as OneShotCutsceneDirector
    participant Guard as CinematographyContinuityGuard
    participant Dir as CameraDirector

    Game->>Follow: update(smartInputs, dt)
    Follow-->>Game: livePose + liveVel (cm/s)
    Note over Game,OneShot: Cutscene Triggered (Unbroken Single Take)
    Game->>OneShot: beginOneShotInto(livePose, liveVel, cutEntryPose, cutEntryVel, 1.35s)
    loop Every Frame while oneShot.isActive()
        Game->>OneShot: step(dt)
        OneShot-->>Game: OneShotSample (C2 Quintic pos, SO(3) rot, log2 lens)
        Game->>Dir: setLayerPose(oneShotSlot, sample.pose, 1.0)
        Game->>Dir: update(dirInputs)
    end
    Note over OneShot,Dir: Seam Proof: 0.000 mm pos jump & 0.000 cm/s vel jump
    opt Editorial Reverse Cut Inside Scene
        Game->>Guard: establishLineOfAction(actorA, actorB, establishingCam)
        Game->>Guard: evaluateCut(ContinuityCheckRequest)
        Guard-->>Game: ContinuityCheckResult (correctedPose if 180/30/Eye violated)
    end
    Note over Game,OneShot: Return to Live Gameplay (Player Already Moving!)
    Game->>OneShot: beginOneShotOutOf(cutExitPose, cutExitVel, livePose, liveVel, 1.35s)
    loop Every Frame During Exit Bridge
        Game->>Follow: update(movingPlayerInputs, dt)
        Follow-->>Game: updatedLivePose + updatedLiveVel
        Game->>OneShot: updateTargetBoundary(updatedLivePose, updatedLiveVel)
        Game->>OneShot: step(dt)
        OneShot-->>Game: OneShotSample (tracks moving exit seamlessly)
        Game->>Dir: setLayerPose(oneShotSlot, sample.pose, 1.0)
    end
```

### 5.5 Entity-Relationship Diagram: Suite, Configs, Presets, Zones & Events

```mermaid
erDiagram
    CONFIG_REGISTRY ||--|| CAMERA_TRACK_SYSTEM_CONFIG : "loads strict JSON (schema v1)"
    CONFIG_REGISTRY ||--|| SMART_FOLLOW_AND_FRAMING_CONFIG : "loads strict JSON (schema v1)"
    CONFIG_REGISTRY ||--|| CAMERA_ZONES_AND_ONESHOT_CONFIG : "loads strict JSON (schema v1)"
    STUDIO_PRESET ||--o{ CONFIG_REGISTRY : "adds sparse override search root"

    TRACKS_AND_FOLLOW_SUITE ||--|| CAMERA_TRACK_CART : "owns"
    TRACKS_AND_FOLLOW_SUITE ||--|| SCREEN_SPACE_FOLLOW : "owns"
    TRACKS_AND_FOLLOW_SUITE ||--|| SURVIVAL_HORROR_RIG : "owns"
    TRACKS_AND_FOLLOW_SUITE ||--|| PRECISION_BOSS_LOCKON : "owns"
    TRACKS_AND_FOLLOW_SUITE ||--|| CAMERA_ZONE_BLENDER : "owns"
    TRACKS_AND_FOLLOW_SUITE ||--|| ONESHOT_DIRECTOR : "owns"
    TRACKS_AND_FOLLOW_SUITE ||--|| CONTINUITY_GUARD : "owns"

    CAMERA_TRACK_CART }o--o| CAMERA_SPLINE_TRACK : "primaryTrack & aimTrack"
    CAMERA_SPLINE_TRACK ||--|{ SPLINE_TRACK_KNOT : "authored knots (no cap)"
    CAMERA_ZONE_BLENDER ||--o{ CAMERA_ZONE_VOLUME : "spatial SDF volumes (no cap)"
    CAMERA_ZONE_VOLUME ||--|| CAMERA_ZONE_PROFILE : "blends optical & rig overrides"
    CAMERA_ZONE_VOLUME }o--o| CAMERA_SPLINE_TRACK : "corridorSpline (SplineCorridor)"
    CAMERA_TRACK_CART ||--o{ CINEMATIC_CUE_EVENT : "publishes vista crest cue"
    TRACKS_AND_FOLLOW_SUITE ||--o{ CAMERA_POSE : "submits to CameraDirector custom layer"
```

### 5.6 Camera Jitter Elimination: Cut History Invalidation, Occlusion Rebase & Sub-Tick Presentation

Hard editorial cuts, teleports, floating-origin rebases, and mismatched fixed-tick vs. display-refresh cadences are the three primary sources of micro-jitter in production action cameras. `engine::camera::tracks` integrates cleanly with `CameraDirector.hpp` to eliminate all three with **zero heap allocations**:

1. **Stale History Reset Across Cuts (`CameraDirector::notifyCameraCut`, `setLayerPose(..., cut)`, `cutPending_`):**
   - Pass `cut = true` to `CameraDirector::setLayerPose(slotIdx, safeCutPose, 1.0f, /*cut=*/true)` (or call `director.notifyCameraCut()` directly) whenever `CinematographyContinuityGuard::evaluateCut()` executes a hard cut or a teleport/zone snap occurs.
   - `CameraDirector` immediately snaps `weight = targetWeight`, clears `weightVel = 0`, flushes `TraumaShake::reset()`, invalidates `followRig_.initialized = false`, bypasses distant-coordinate blend cancellation (`if (w >= 1.0f)`), and snaps `AutofocusPuller::snapToDistanceM(...)` on the next `update()` via `cutPending_`.
   - Simultaneously reset any active stateful rig (`ScreenSpaceFollowController::reset(...)`, `SurvivalHorrorCameraRig::reset(...)`, `PrecisionBossLockOnRig::reset(...)`, `CameraTrackCart::resetSubjectProjection(...)`, `OneShotCutsceneDirector::reset()`) — each resets its embedded `MultiWhiskerOcclusionSolver::reset(initialArmDistCm)` (`pendingReset_ = true`), forcing immediate clearance enforcement on the very first post-cut tick. For non-cut tighter scene casts, `MultiWhiskerOcclusionSolver::acceptClearance(pivotCm, eyeCm, contact, commit)` rebases *only* the axial spring while preserving corner-slide and thin-hit grace history.
2. **Sub-Tick Presentation Interpolation (`FixedTickCameraInterpolator` & `OrbitInputFilter`, `CameraDirector.hpp`):**
   - Feed every fixed simulation tick's solved `CameraPose` into `FixedTickCameraInterpolator::pushTickPose(pose, cut)` (or `updateCurrentTickPose(pose)` for same-tick refinement, and `shiftOrigin(deltaCm)` on floating-origin shifts).
   - At display presentation time, call `present(alpha, frameDtSec, cut, outAngularVelRadPerSec)`: interpolates smoothly between `prevTickPose()` and `currTickPose()` via `blendCameraPose` for `alpha ∈ (0, 1)`, returns bit-exact `currTickPose()` for `alpha >= 1.0f` (deterministic replay parity), and **strictly zeroes `outAngularVelRadPerSec`** on cut frames so rolling-shutter skew and motion blur never spike across cuts.
   - Filter raw mouse/trackpad orbit deltas through `OrbitInputFilter` (`omega = 28.0f` critically-damped spring) before feeding `yawRad`/`pitchRad` into `ScreenSpaceFollowController` or `SurvivalHorrorCameraRig` to eliminate HID burst stair-stepping with zero overshoot.

---

## 6. Complete Annotated JSON Configuration Reference & Studio Preset Catalog

Every configuration file uses `schema_version: 1` and strict `ConfigReader::finishStrict()` parsing. Unknown keys, mismatched types, out-of-range numbers, missing required fields, or wrong schema versions fail deterministically at load time.

### 6.1 `camera_track_system_config.json`

**Engine Registry Key:** `"Camera/TracksAndFollow/CameraTrackSystem"`  
**File Path:** [camera_track_system_config.json](../../Config/Camera/TracksAndFollow/camera_track_system_config.json)

| JSON Path | C++ Field (`CameraTrackSystemConfig`) | Type | Default | Strict Bounds | Operational Meaning & Tuning |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `schema_version` | *(validated)* | `uint` | `1` | `== 1` | Strict schema contract version. |
| `max_spline_knots` | `maxSplineKnots` | `uint` | `128` | `>= 4` | Pre-reserved knot capacity (zero hard cap; override upward e.g. `1024`). |
| `arc_length_lut_substeps_per_segment` | `arcLengthLutSubstepsPerSegment` | `uint` | `32` | `>= 4` | GL5 cumulative LUT samples per Hermite segment (`40` in *Uncharted* preset). |
| `arc_length_newton_iterations` | `arcLengthNewtonIterations` | `uint` | `6` | `>= 1` | Safeguarded Newton-Raphson inversion iterations per query. |
| `arc_length_tolerance_cm` | `arcLengthToleranceCm` | `float` | `0.005` | `[1e-5, 10.0]` | Early-exit arc-length inversion error tolerance (`0.05 mm`). |
| `default_spline_type` | `defaultSplineType` | `string` | `"centripetal_catmull_rom"` | `"centripetal_catmull_rom"`, `"kochanek_bartels_tcb"`, `"uniform_catmull_rom"` | Default curve formulation when configuring `CameraSplineTrack`. |
| `default_tcb_tension` | `defaultTcbTension` | `float` | `0.0` | `[-1.0, 1.0]` | Kochanek-Bartels tension ($+1$ tightens straight chords, $-1$ loosens). |
| `default_tcb_continuity` | `defaultTcbContinuity` | `float` | `0.0` | `[-1.0, 1.0]` | Kochanek-Bartels corner continuity ($0$ smooth $C^1$, $-1$ sharp corners). |
| `default_tcb_bias` | `defaultTcbBias` | `float` | `0.0` | `[-1.0, 1.0]` | Kochanek-Bartels tangent bias ($+1$ favors incoming chord, $-1$ outgoing). |
| `dolly.default_speed_cm_per_sec` | `dolly.defaultSpeedCmPerSec` | `float` | `180.0` | `[0.1, 50000.0]` | Physical dolly cart velocity along arc length (`cm/s`). |
| `dolly.ease_in_fraction` | `dolly.easeInFraction` | `float` | `0.15` | `[0.0, 0.49]` | Normalized start ease-in fraction for `evaluateEasedNormalizedDolly`. |
| `dolly.ease_out_fraction` | `dolly.easeOutFraction` | `float` | `0.15` | `[0.0, 0.49]` | Normalized end ease-out fraction for `evaluateEasedNormalizedDolly`. |
| `dolly.default_sensor_width_mm` | `dolly.defaultSensorWidthMm` | `float` | `36.0` | `[8.0, 100.0]` | Default horizontal sensor gate width (`36 mm` full-frame). |
| `dolly.default_optical_transmission` | `dolly.defaultOpticalTransmission` | `float` | `0.92` | `[0.25, 1.0]` | Lens transmission $\tau$ converting knot T-stops to geometric f-stops ($N = T\sqrt{\tau}$). |
| `dolly.default_near_plane_cm` | `dolly.defaultNearPlaneCm` | `float` | `2.0` | `[0.1, 1000.0]` | Reversed-Z near clip plane (`cm`). |
| `dolly.default_far_plane_cm` | `dolly.defaultFarPlaneCm` | `float` | `100000.0` | `[100.0, 1e7]` | Reversed-Z far clip plane (`cm`, `1 km` default). |
| `subject_projected_cart.search_window_cm` | `subjectProjectedCart.searchWindowCm` | `float` | `350.0` | `[10.0, 50000.0]` | Half-width of monotonic arc search window (`±3.5 m`) preventing hairpin snaps. |
| `subject_projected_cart.coarse_window_samples` | `subjectProjectedCart.coarseWindowSamples` | `uint` | `24` | `>= 4` | Coarse direct-Hermite samples across the search window. |
| `subject_projected_cart.golden_section_iterations` | `subjectProjectedCart.goldenSectionIterations` | `uint` | `12` | `>= 2` | Golden-section local minimization refinements (`0.618^12 ≈ 0.3%` of coarse cell). |
| `subject_projected_cart.max_step_per_frame_cm` | `subjectProjectedCart.maxStepPerFrameCm` | `float` | `45.0` | `[1.0, 5000.0]` | Hard ceiling on applied arc-length movement per tick (`cm/frame`). |
| `subject_projected_cart.tracking_omega` | `subjectProjectedCart.trackingOmega` | `float` | `10.0` | `[0.5, 100.0]` | Critically-damped spring frequency (`rad/s`) chasing projected arc length. |
| `subject_projected_cart.hysteresis_deadband_cm` | `subjectProjectedCart.hysteresisDeadbandCm` | `float` | `4.0` | `[0.0, 200.0]` | Deadband ignoring tiny idle footsteps so rail never chatters. |
| `subject_projected_cart.subject_look_blend` | `subjectProjectedCart.subjectLookBlend` | `float` | `0.75` | `[0.0, 1.0]` | `0` = spline `lookAtHintCm`, `1` = direct subject aim. |
| `dual_path_rail.sync_by_arc_length_ratio` | `dualPathRail.syncByArcLengthRatio` | `bool` | `true` | `bool` | `true` syncs camera & aim tracks by normalized physical arc length; `false` by knot `u`. |
| `dual_path_rail.aim_lead_distance_cm` | `dualPathRail.aimLeadDistanceCm` | `float` | `0.0` | `[-5000.0, 5000.0]` | Signed physical arc lead (`+` ahead, `-` trailing) on `aimTrack_`. |
| `dual_path_rail.roll_damping_omega` | `dualPathRail.rollDampingOmega` | `float` | `10.0` | `[0.5, 100.0]` | Critically-damped spring frequency smoothing Dutch roll along dual rails. |
| `crane_vista_rig.base_arm_length_cm` | `craneVistaRig.baseArmLengthCm` | `float` | `260.0` | `[20.0, 5000.0]` | Intimate traversal arm length at `vistaOpenness01 = 0`. |
| `crane_vista_rig.vista_arm_length_cm` | `craneVistaRig.vistaArmLengthCm` | `float` | `780.0` | `[20.0, 10000.0]` | Monumental ridge pullback arm length at `vistaOpenness01 = 1`. |
| `crane_vista_rig.base_elevation_cm` | `craneVistaRig.baseElevationCm` | `float` | `155.0` | `[0.0, 2000.0]` | Pivot height above subject base at `vistaOpenness01 = 0`. |
| `crane_vista_rig.vista_elevation_cm` | `craneVistaRig.vistaElevationCm` | `float` | `340.0` | `[0.0, 5000.0]` | Elevated crane boom height at `vistaOpenness01 = 1`. |
| `crane_vista_rig.base_pitch_rad` | `craneVistaRig.basePitchRad` | `float` | `-0.14` | `[-1.45, 1.45]` | Intimate downward pitch (`rad`). |
| `crane_vista_rig.vista_pitch_rad` | `craneVistaRig.vistaPitchRad` | `float` | `-0.05` | `[-1.45, 1.45]` | Horizon-level vista pitch (`rad`). |
| `crane_vista_rig.base_focal_length_mm` | `craneVistaRig.baseFocalLengthMm` | `float` | `35.0` | `[12.0, 600.0]` | Intimate lens focal length (`mm`). |
| `crane_vista_rig.vista_focal_length_mm` | `craneVistaRig.vistaFocalLengthMm` | `float` | `24.0` | `[12.0, 600.0]` | Wide-angle vista focal length (`21 mm` in *DS2* preset, blended in $\log_2$). |
| `crane_vista_rig.min_ground_clearance_cm` | `craneVistaRig.minGroundClearanceCm` | `float` | `45.0` | `[5.0, 500.0]` | Minimum eye height above terrain/raycast hit. |
| `crane_vista_rig.vista_blend_omega` | `craneVistaRig.vistaBlendOmega` | `float` | `2.5` | `[0.1, 50.0]` | Slow majestic pullback spring frequency (`1.6` in *DS2* preset). |
| `crane_vista_rig.vista_cue_threshold` | `craneVistaRig.vistaCueThreshold` | `float` | `0.65` | `[0.05, 0.99]` | `vistaWeight_` level firing the musical/title cue. |
| `crane_vista_rig.vista_cue_hysteresis` | `craneVistaRig.vistaCueHysteresis` | `float` | `0.15` | `[0.01, 0.5]` | Required drop below threshold before re-arming the vista cue. |
| `crane_vista_rig.vista_cue_id` | `craneVistaRig.vistaCueId` | `uint` | `1001` | `>= 0` | `CinematicCueEvent::cueId` dispatched on `EventBus` & callback. |

### 6.2 `smart_follow_and_framing_config.json`

**Engine Registry Key:** `"Camera/TracksAndFollow/SmartFollowAndFraming"`  
**File Path:** [smart_follow_and_framing_config.json](../../Config/Camera/TracksAndFollow/smart_follow_and_framing_config.json)

#### Top-Level & `follow_framing` (21 Keys)

| JSON Path | C++ Field (`SmartFollowAndFramingConfig`) | Type | Default | Strict Bounds | Operational Meaning |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `schema_version` | *(validated)* | `uint` | `1` | `== 1` | Strict schema version. |
| `max_group_targets` | `maxGroupTargets` | `uint` | `8` | `>= 1` | Pre-reserved `PrecisionBossLockOnRig` target buffer (grows cleanly if exceeded). |
| `follow_framing.desired_arm_length_cm` | `followFraming.desiredArmLengthCm` | `float` | `300.0` | `[20.0, 5000.0]` | Resting third-person arm distance behind shoulder pivot. |
| `follow_framing.min_arm_length_cm` | `followFraming.minArmLengthCm` | `float` | `38.0` | `[5.0, 1000.0]` | Minimum compressed arm length during tight wall collision. |
| `follow_framing.pivot_height_cm` | `followFraming.pivotHeightCm` | `float` | `148.0` | `[0.0, 1000.0]` | Vertical pivot offset above subject feet. |
| `follow_framing.shoulder_offset_cm` | `followFraming.shoulderOffsetCm` | `float` | `36.0` | `[0.0, 300.0]` | Lateral over-the-shoulder offset (`cm`). |
| `follow_framing.shoulder_swap_omega` | `followFraming.shoulderSwapOmega` | `float` | `10.0` | `[0.5, 100.0]` | Critically-damped spring frequency when flipping left/right shoulder. |
| `follow_framing.dead_zone_ndc_x` | `followFraming.deadZoneNdcX` | `float` | `0.12` | `[0.0, 0.85]` | Horizontal NDC half-width where idle subject causes zero camera drift. |
| `follow_framing.dead_zone_ndc_y` | `followFraming.deadZoneNdcY` | `float` | `0.10` | `[0.0, 0.85]` | Vertical NDC half-height of dead-zone. |
| `follow_framing.soft_zone_ndc_x` | `followFraming.softZoneNdcX` | `float` | `0.42` | `[0.01, 0.98]` | Outer horizontal NDC boundary transitioning from soft to hard tracking. |
| `follow_framing.soft_zone_ndc_y` | `followFraming.softZoneNdcY` | `float` | `0.38` | `[0.01, 0.98]` | Outer vertical NDC boundary of soft-zone. |
| `follow_framing.soft_zone_tracking_omega` | `followFraming.softZoneTrackingOmega` | `float` | `9.0` | `[0.5, 100.0]` | Smooth tracking spring stiffness inside soft-zone. |
| `follow_framing.hard_edge_tracking_omega` | `followFraming.hardEdgeTrackingOmega` | `float` | `24.0` | `[0.5, 200.0]` | High-stiffness catch-up spring outside soft-zone. |
| `follow_framing.velocity_look_ahead_sec` | `followFraming.velocityLookAheadSec` | `float` | `0.28` | `[0.0, 3.0]` | Lead time multiplying `subjectVelCmPerSec` into look-ahead offset. |
| `follow_framing.max_look_ahead_cm` | `followFraming.maxLookAheadCm` | `float` | `95.0` | `[0.0, 1000.0]` | Maximum look-ahead lead distance (`cm`). |
| `follow_framing.look_ahead_omega` | `followFraming.lookAheadOmega` | `float` | `6.0` | `[0.5, 100.0]` | Spring smoothing rate on velocity look-ahead. |
| `follow_framing.slope_pitch_gain` | `followFraming.slopePitchGain` | `float` | `0.45` | `[0.0, 2.0]` | Multiplier converting `groundSlopeRad` into upward/downward pitch bias. |
| `follow_framing.slope_pitch_max_rad` | `followFraming.slopePitchMaxRad` | `float` | `0.35` | `[0.0, 1.2]` | Clamp on slope-induced pitch bias (`±20°`). |
| `follow_framing.slope_pitch_omega` | `followFraming.slopePitchOmega` | `float` | `5.0` | `[0.5, 100.0]` | Spring damping on terrain slope pitch transitions. |
| `follow_framing.base_focal_length_mm` | `followFraming.baseFocalLengthMm` | `float` | `35.0` | `[12.0, 600.0]` | Base lens focal length shared by `ScreenSpaceFollowController` & `PrecisionBossLockOnRig`. |
| `follow_framing.base_aperture_fstop` | `followFraming.baseApertureFStop` | `float` | `2.8` | `[0.7, 64.0]` | Base aperture f-number (`f/2.8`). |
| `follow_framing.sensor_width_mm` | `followFraming.sensorWidthMm` | `float` | `36.0` | `[8.0, 100.0]` | Sensor gate width shared across all follow/horror/boss rigs. |

#### `multi_whisker_occlusion` (14 Keys)

| JSON Path | C++ Field | Type | Default | Strict Bounds | Operational Meaning |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `multi_whisker_occlusion.whisker_count` | `whiskerCount` | `uint` | `7` | `>= 3` | Total occlusion probe rays (`7` standard, `9` horror, `13+` custom ring). |
| `multi_whisker_occlusion.whisker_spread_rad` | `whiskerSpreadRad` | `float` | `0.24` | `[0.02, 1.2]` | Base cone angular spread (`rad`) scaled by per-whisker factors. |
| `multi_whisker_occlusion.whisker_lateral_offset_cm` | `whiskerLateralOffsetCm` | `float` | `22.0` | `[1.0, 200.0]` | Base lateral ray origin offset from pivot. |
| `multi_whisker_occlusion.whisker_vertical_offset_cm` | `whiskerVerticalOffsetCm` | `float` | `18.0` | `[1.0, 200.0]` | Base vertical ray origin offset from pivot. |
| `multi_whisker_occlusion.probe_radius_cm` | `probeRadiusCm` | `float` | `15.0` | `[1.0, 150.0]` | Safety buffer pulled forward from solid wall hit points (`cm`). |
| `multi_whisker_occlusion.thin_obstacle_grace_sec` | `thinObstacleGraceSec` | `float` | `0.28` | `[0.0, 5.0]` | Maximum duration thin poles/lampposts are ignored while flanks stay clear. |
| `multi_whisker_occlusion.min_occluder_width_cm` | `minOccluderWidthCm` | `float` | `32.0` | `[2.0, 300.0]` | Obstacles narrower than this span trigger thin-obstacle rejection. |
| `multi_whisker_occlusion.max_lateral_slide_cm` | `maxLateralSlideCm` | `float` | `65.0` | `[0.0, 400.0]` | Maximum predictive sideways slide around wall corners (`cm`). |
| `multi_whisker_occlusion.max_vertical_slide_cm` | `maxVerticalSlideCm` | `float` | `35.0` | `[0.0, 300.0]` | Maximum predictive vertical clearance slide (`cm`). |
| `multi_whisker_occlusion.slide_omega` | `slideOmega` | `float` | `14.0` | `[0.5, 100.0]` | Critically-damped spring rate for lateral/vertical corner slide. |
| `multi_whisker_occlusion.pull_in_omega` | `pullInOmega` | `float` | `40.0` | `[1.0, 200.0]` | Fast compression rate when soft collision shortens arm (`>= 150` snaps). |
| `multi_whisker_occlusion.recover_omega` | `recoverOmega` | `float` | `7.5` | `[0.5, 100.0]` | Smooth arm extension rate after clearing an obstruction. |
| `multi_whisker_occlusion.near_fade_start_cm` | `nearFadeStartCm` | `float` | `85.0` | `[10.0, 500.0]` | Distance at which `subjectFadeAlpha` begins dropping below `1.0`. |
| `multi_whisker_occlusion.near_fade_end_cm` | `nearFadeEndCm` | `float` | `28.0` | `[1.0, 400.0]` | Distance at which `subjectFadeAlpha` reaches `0.0` (fully faded). |

#### `survival_horror` (20 Keys)

| JSON Path | C++ Field | Type | Default | Strict Bounds | Operational Meaning |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `survival_horror.ots_arm_length_cm` | `otsArmLengthCm` | `float` | `135.0` | `[25.0, 1000.0]` | Intimate over-the-shoulder arm length at `perspectiveBlend01 = 0`. |
| `survival_horror.ots_shoulder_right_cm` | `otsShoulderRightCm` | `float` | `44.0` | `[-200.0, 200.0]` | OTS lateral shoulder offset (`cm`). |
| `survival_horror.ots_pivot_height_cm` | `otsPivotHeightCm` | `float` | `154.0` | `[0.0, 500.0]` | OTS vertical pivot height above character base. |
| `survival_horror.ots_focal_length_mm` | `otsFocalLengthMm` | `float` | `45.0` | `[12.0, 600.0]` | Tight compressed OTS cinema prime (`50 mm` in *RE Requiem*). |
| `survival_horror.fp_eye_height_cm` | `fpEyeHeightCm` | `float` | `164.0` | `[50.0, 400.0]` | First-person eye height fallback when `useExplicitHeadPos == false`. |
| `survival_horror.fp_eye_forward_cm` | `fpEyeForwardCm` | `float` | `8.0` | `[-50.0, 50.0]` | Forward eye-socket offset ahead of neck/head pivot. |
| `survival_horror.fp_focal_length_mm` | `fpFocalLengthMm` | `float` | `28.0` | `[12.0, 600.0]` | First-person wide-angle focal length (`26 mm` in *RE Requiem*). |
| `survival_horror.perspective_blend_omega` | `perspectiveBlendOmega` | `float` | `11.0` | `[0.5, 100.0]` | Critically-damped spring frequency for OTS↔FP transition. |
| `survival_horror.aim_lag_omega` | `aimLagOmega` | `float` | `14.0` | `[0.5, 100.0]` | Camera rotational chase stiffness behind weapon/flashlight aim. |
| `survival_horror.aim_lag_max_rad` | `aimLagMaxRad` | `float` | `0.18` | `[0.0, 1.0]` | Maximum rotational lag angle (`rad`) capping fast flick turns. |
| `survival_horror.fear_breathing_base_hz` | `fearBreathingBaseHz` | `float` | `0.28` | `[0.05, 5.0]` | Calm resting breathing frequency (`~17 breaths/min`). |
| `survival_horror.fear_breathing_max_hz` | `fearBreathingMaxHz` | `float` | `0.95` | `[0.1, 10.0]` | High-panic breathing frequency (`~57 breaths/min`). |
| `survival_horror.fear_sway_pitch_rad` | `fearSwayPitchRad` | `float` | `0.018` | `[0.0, 0.3]` | Peak vertical breathing sway amplitude (`rad`). |
| `survival_horror.fear_sway_yaw_rad` | `fearSwayYawRad` | `float` | `0.014` | `[0.0, 0.3]` | Peak horizontal subharmonic sway amplitude (`rad`). |
| `survival_horror.fear_dutch_max_rad` | `fearDutchMaxRad` | `float` | `0.065` | `[0.0, 0.5]` | Peak tension Dutch cant angle (`~3.7°`, `~4.9°` in *RE Requiem*). |
| `survival_horror.corridor_compress_width_cm` | `corridorCompressWidthCm` | `float` | `160.0` | `[40.0, 1000.0]` | Corridor width below which OTS shoulder smoothly compresses inward. |
| `survival_horror.corridor_min_shoulder_scale` | `corridorMinShoulderScale` | `float` | `0.25` | `[0.0, 1.0]` | Minimum shoulder multiplier in tightest passageways. |
| `survival_horror.corner_lean_offset_cm` | `cornerLeanOffsetCm` | `float` | `42.0` | `[0.0, 150.0]` | Lateral peek displacement at `leanAmount = ±1.0`. |
| `survival_horror.corner_lean_roll_rad` | `cornerLeanRollRad` | `float` | `0.11` | `[0.0, 0.5]` | Camera head-tilt roll at full corner lean (`~6.3°`). |
| `survival_horror.corner_lean_omega` | `cornerLeanOmega` | `float` | `12.0` | `[0.5, 100.0]` | Critically-damped lean/peek spring frequency. |

#### `boss_lock_on` (17 Keys)

| JSON Path | C++ Field | Type | Default | Strict Bounds | Operational Meaning |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `boss_lock_on.base_arm_length_cm` | `baseArmLengthCm` | `float` | `330.0` | `[40.0, 5000.0]` | Minimum combat lock-on arm length (`cm`). |
| `boss_lock_on.max_arm_length_cm` | `maxArmLengthCm` | `float` | `760.0` | `[40.0, 10000.0]` | Maximum bounding-frustum pullback for colossal bosses (`820 cm` in *Lies of P*). |
| `boss_lock_on.camera_height_offset_cm` | `cameraHeightOffsetCm` | `float` | `175.0` | `[0.0, 1000.0]` | Elevated combat camera pivot height above player feet. |
| `boss_lock_on.frustum_fill_margin` | `frustumFillMargin` | `float` | `0.78` | `[0.35, 0.96]` | Fraction of NDC half-extent kept free as safe framing headroom. |
| `boss_lock_on.max_yaw_rate_rad_per_sec` | `maxYawRateRadPerSec` | `float` | `3.2` | `[0.2, 30.0]` | Hard ceiling on lock-on yaw velocity (`rad/s`) defeating whip-pan nausea. |
| `boss_lock_on.max_pitch_rate_rad_per_sec` | `maxPitchRateRadPerSec` | `float` | `2.8` | `[0.2, 30.0]` | Hard ceiling on lock-on pitch rate (`rad/s`). |
| `boss_lock_on.min_pitch_rad` | `minPitchRad` | `float` | `-0.65` | `[-1.45, 0.0]` | Lowest downward pitch clamp (`rad`). |
| `boss_lock_on.max_pitch_rad` | `maxPitchRad` | `float` | `0.85` | `[0.0, 1.45]` | Highest upward pitch clamp (`+48.7°`, `+52.7°` in *Lies of P*) for leaping bosses. |
| `boss_lock_on.overhead_zenith_cone_rad` | `overheadZenithConeRad` | `float` | `0.42` | `[0.05, 1.2]` | Overhead cone half-angle attenuating yaw tracking during overhead leaps. |
| `boss_lock_on.strafe_recenter_bias` | `strafeRecenterBias` | `float` | `0.35` | `[0.0, 2.0]` | Gentle yaw drift helping circle-strafe around locked target. |
| `boss_lock_on.default_punch_zoom_mm` | `defaultPunchZoomMm` | `float` | `10.0` | `[0.0, 100.0]` | Default focal compression added at peak of `triggerDefaultCombatPunch()`. |
| `boss_lock_on.default_punch_pull_cm` | `defaultPunchPullCm` | `float` | `48.0` | `[0.0, 300.0]` | Default forward arm pull-in during parry/fatal punch (`cm`). |
| `boss_lock_on.default_punch_duration_sec` | `defaultPunchDurationSec` | `float` | `0.38` | `[0.05, 3.0]` | Total asymmetric punch envelope duration (`s`). |
| `boss_lock_on.carried_mass_ref_kg` | `carriedMassRefKg` | `float` | `60.0` | `[1.0, 500.0]` | Reference backpack mass achieving `massFactor = 1.0`. |
| `boss_lock_on.carried_mass_max_sway_cm` | `carriedMassMaxSwayCm` | `float` | `7.5` | `[0.0, 50.0]` | Peak lateral stride displacement at reference mass & run speed (`cm`). |
| `boss_lock_on.carried_mass_max_roll_rad` | `carriedMassMaxRollRad` | `float` | `0.032` | `[0.0, 0.3]` | Peak stride roll oscillation (`~1.8°`). |
| `boss_lock_on.carried_mass_stride_hz` | `carriedMassStrideHz` | `float` | `1.85` | `[0.2, 10.0]` | Base footstep cycle frequency (`Hz`) scaled by movement speed. |

### 6.3 `camera_zones_and_one_shot_director_config.json`

**Engine Registry Key:** `"Camera/TracksAndFollow/CameraZonesAndOneShotDirector"`  
**File Path:** [camera_zones_and_one_shot_director_config.json](../../Config/Camera/TracksAndFollow/camera_zones_and_one_shot_director_config.json)

| JSON Path | C++ Field (`CameraZonesAndOneShotDirectorConfig`) | Type | Default | Strict Bounds | Operational Meaning |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `schema_version` | *(validated)* | `uint` | `1` | `== 1` | Strict schema version. |
| `max_zones` | `maxZones` | `uint` | `64` | `>= 1` | Pre-reserved zone capacity (zero hard cap; override upward e.g. `256`). |
| `zones.default_feather_margin_cm` | `zones.defaultFeatherMarginCm` | `float` | `150.0` | `[0.0, 10000.0]` | Default $C^2$ outer blend band (`280 cm` in *DS2*, `85 cm` in *RE Requiem*). |
| `zones.blend_epsilon` | `zones.blendEpsilon` | `float` | `0.0001` | `[1e-7, 0.1]` | Minimum zone weight considered active. |
| `zones.max_active_blend_stack` | `zones.maxActiveBlendStack` | `uint` | `16` | `>= 2` | Maximum top-priority overlapping zones composited simultaneously. |
| `zones.corridor_projection_samples` | `zones.corridorProjectionSamples` | `uint` | `24` | `>= 4` | Coarse projection sample count for `CameraZoneShape::SplineCorridor`. |
| `one_shot_director.default_handoff_duration_sec` | `oneShotDirector.defaultHandoffDurationSec` | `float` | `1.25` | `[0.05, 30.0]` | Default $C^2$ bridge length when `durationSec <= 0` (`2.0s` *DS2*, `1.35s` *GoW*). |
| `one_shot_director.min_handoff_duration_sec` | `oneShotDirector.minHandoffDurationSec` | `float` | `0.15` | `[0.01, 10.0]` | Minimum bridge clamp preventing explosive velocity spikes. |
| `one_shot_director.max_handoff_duration_sec` | `oneShotDirector.maxHandoffDurationSec` | `float` | `15.0` | `[0.1, 120.0]` | Maximum allowed single-bridge duration. |
| `one_shot_director.max_bridge_speed_cm_per_sec` | `oneShotDirector.maxBridgeSpeedCmPerSec` | `float` | `2500.0` | `[10.0, 100000.0]` | Configured reference speed ceiling for director authoring tools. |
| `one_shot_director.use_quintic_c2_hermite` | `oneShotDirector.useQuinticC2Hermite` | `bool` | `true` | `bool` | `true` = exact $C^2$ 5th-order Hermite; `false` = $C^1$ cubic fallback. |
| `one_shot_director.match_start_end_acceleration` | `oneShotDirector.matchStartEndAcceleration` | `bool` | `true` | `bool` | `true` honors supplied `a0`/`a1`; `false` zeroes endpoint accelerations. |
| `continuity_guard.enable_180_rule` | `continuityGuard.enable180Rule` | `bool` | `true` | `bool` | Enables Line-of-Action side verification. |
| `continuity_guard.enable_30_degree_rule` | `continuityGuard.enable30DegreeRule` | `bool` | `true` | `bool` | Enables minimum cut-angle jump-cut guard. |
| `continuity_guard.min_cut_angle_deg` | `continuityGuard.minCutAngleDeg` | `float` | `30.0` | `[5.0, 89.0]` | Minimum horizontal camera orbit change across shared-subject cuts. |
| `continuity_guard.min_axis_length_cm` | `continuityGuard.minAxisLengthCm` | `float` | `25.0` | `[1.0, 1000.0]` | Minimum horizontal separation between Actor A & B to establish an axis. |
| `continuity_guard.line_of_action_margin_cm` | `continuityGuard.lineOfActionMarginCm` | `float` | `10.0` | `[0.0, 500.0]` | Signed grace distance across the axis before flagging `LineOfActionCrossed`. |
| `continuity_guard.auto_mirror_on_180_violation` | `continuityGuard.autoMirrorOn180Violation` | `bool` | `true` | `bool` | Automatically reflects violating cuts back to the established side. |
| `continuity_guard.eye_line_match_tolerance_deg` | `continuityGuard.eyeLineMatchToleranceDeg` | `float` | `4.0` | `[0.1, 45.0]` | Max vertical pitch deviation from ideal eye-line match (`3.5°` in *GoW*). |
| `continuity_guard.default_actor_eye_height_cm` | `continuityGuard.defaultActorEyeHeightCm` | `float` | `162.0` | `[50.0, 350.0]` | Default standing eye elevation when `checkEyeLineMatch == false`. |

### 6.4 Curated Studio Preset Catalog (`OrraMetal/Engine/Presets/Subsystems/CameraTracksAndFollow/`)

All five presets sit at `recommended_stack_layer: 5`, override all three TracksAndFollow modules via sparse deep-subset JSON overlays validated in CI (`CameraTracksAndFollowTest.cpp` Proof 5C), and add zero steady-state heap allocations:

| Preset Folder ID | Signature Key Overrides | Frame & Memory Budget | Best Production Use Case |
| :--- | :--- | :--- | :--- |
| **`DeathStranding2_VistaPullback_OneShot`** | `vista_arm_length_cm: 920`, `vista_elevation_cm: 420`, `vista_focal_length_mm: 21`, `vista_blend_omega: 1.6`, `vista_cue_id: 2001`, `default_feather_margin_cm: 280`, `default_handoff_duration_sec: 2.0`, `carried_mass_max_sway_cm: 9.5`, `carried_mass_max_roll_rad: 0.038` | `< 3.0 µs/frame`, `< 24 KiB` (`128` knots / `64` zones) | Open-world mountain/valley ridge reveals, backpack weight traversal, majestic 2 s one-shot story handoffs. |
| **`ResidentEvilRequiem_ClaustrophobicOTS_FP`** | `whisker_count: 9`, `whisker_spread_rad: 0.28`, `ots_arm_length_cm: 112`, `ots_focal_length_mm: 50`, `fp_focal_length_mm: 26`, `aim_lag_omega: 10.5`, `aim_lag_max_rad: 0.22`, `fear_breathing_max_hz: 1.15`, `fear_dutch_max_rad: 0.085`, `corridor_compress_width_cm: 145`, `corner_lean_offset_cm: 46` | `< 3.2 µs/frame`, `< 24 KiB` (`9` whiskers) | Survival horror interiors, flashlight aim tension, seamless OTS↔first-person aiming, tight hallways & closets. |
| **`LiesOfP_PrecisionBossLockOn_ParryPunch`** | `max_group_targets: 16`, `thin_obstacle_grace_sec: 0.34`, `min_occluder_width_cm: 36`, `max_lateral_slide_cm: 72`, `max_arm_length_cm: 820`, `max_yaw_rate_rad_per_sec: 2.8`, `max_pitch_rad: 0.92`, `overhead_zenith_cone_rad: 0.48`, `default_punch_zoom_mm: 14`, `default_punch_pull_cm: 62`, `default_punch_duration_sec: 0.34` | `< 3.0 µs/frame`, `< 24 KiB` (`16` group targets) | Souls-like / action-RPG towering multi-phase bosses, perfect-parry impact punches, arena pillars. |
| **`GodOfWar_IntimateOneShot_OverShoulder`** | `desired_arm_length_cm: 195`, `shoulder_offset_cm: 42`, `dead_zone_ndc_x: 0.08`, `soft_zone_ndc_x: 0.32`, `base_focal_length_mm: 40`, `base_aperture_fstop: 2.2`, `max_lateral_slide_cm: 75`, `default_handoff_duration_sec: 1.35`, `eye_line_match_tolerance_deg: 3.5` | `< 2.8 µs/frame`, `< 24 KiB` | Unbroken single-take narrative action-adventure, close emotional OTS framing, aggressive corner glide. |
| **`Uncharted_SubjectProjected_DollyRail`** | `max_spline_knots: 256`, `arc_length_lut_substeps_per_segment: 40`, `default_speed_cm_per_sec: 240`, `search_window_cm: 420`, `coarse_window_samples: 32`, `golden_section_iterations: 14`, `max_step_per_frame_cm: 38`, `aim_lead_distance_cm: 45`, `velocity_look_ahead_sec: 0.35`, `base_focal_length_mm: 32` | `< 3.0 µs/frame`, `< 32 KiB` (`256` knots) | High-speed set-piece escapes, hairpin climbing rails, dual camera/aim spectacle tracking. |

#### Exact Sparse Overlay Excerpts (Verified Against Disk)

**1. `DeathStranding2_VistaPullback_OneShot` (`camera_track_system_config.json` + `smart_follow_and_framing_config.json`):**
```json
{
  "schema_version": 1,
  "crane_vista_rig": {
    "base_arm_length_cm": 310.0, "vista_arm_length_cm": 920.0,
    "base_elevation_cm": 162.0, "vista_elevation_cm": 420.0,
    "base_pitch_rad": -0.12, "vista_pitch_rad": -0.04,
    "base_focal_length_mm": 35.0, "vista_focal_length_mm": 21.0,
    "min_ground_clearance_cm": 55.0, "vista_blend_omega": 1.6,
    "vista_cue_threshold": 0.6, "vista_cue_hysteresis": 0.18, "vista_cue_id": 2001
  }
}
```
```json
{
  "schema_version": 1,
  "boss_lock_on": {
    "carried_mass_ref_kg": 55.0, "carried_mass_max_sway_cm": 9.5,
    "carried_mass_max_roll_rad": 0.038, "carried_mass_stride_hz": 1.65
  }
}
```

**2. `ResidentEvilRequiem_ClaustrophobicOTS_FP` (`smart_follow_and_framing_config.json`):**
```json
{
  "schema_version": 1,
  "multi_whisker_occlusion": {
    "whisker_count": 9, "whisker_spread_rad": 0.28, "probe_radius_cm": 14.0,
    "max_lateral_slide_cm": 52.0, "near_fade_start_cm": 78.0, "near_fade_end_cm": 24.0
  },
  "survival_horror": {
    "ots_arm_length_cm": 112.0, "ots_shoulder_right_cm": 38.0, "ots_focal_length_mm": 50.0,
    "fp_eye_height_cm": 164.0, "fp_eye_forward_cm": 9.0, "fp_focal_length_mm": 26.0,
    "perspective_blend_omega": 10.5, "aim_lag_omega": 10.5, "aim_lag_max_rad": 0.22,
    "fear_breathing_base_hz": 0.32, "fear_breathing_max_hz": 1.15,
    "fear_sway_pitch_rad": 0.022, "fear_sway_yaw_rad": 0.017, "fear_dutch_max_rad": 0.085,
    "corridor_compress_width_cm": 145.0, "corridor_min_shoulder_scale": 0.2,
    "corner_lean_offset_cm": 46.0, "corner_lean_roll_rad": 0.13, "corner_lean_omega": 11.0
  }
}
```

**3. `LiesOfP_PrecisionBossLockOn_ParryPunch` (`smart_follow_and_framing_config.json`):**
```json
{
  "schema_version": 1,
  "max_group_targets": 16,
  "multi_whisker_occlusion": {
    "whisker_count": 7, "thin_obstacle_grace_sec": 0.34,
    "min_occluder_width_cm": 36.0, "max_lateral_slide_cm": 72.0, "slide_omega": 16.0
  },
  "boss_lock_on": {
    "base_arm_length_cm": 340.0, "max_arm_length_cm": 820.0, "camera_height_offset_cm": 182.0,
    "frustum_fill_margin": 0.76, "max_yaw_rate_rad_per_sec": 2.8, "max_pitch_rate_rad_per_sec": 2.6,
    "min_pitch_rad": -0.6, "max_pitch_rad": 0.92, "overhead_zenith_cone_rad": 0.48,
    "strafe_recenter_bias": 0.42, "default_punch_zoom_mm": 14.0,
    "default_punch_pull_cm": 62.0, "default_punch_duration_sec": 0.34
  }
}
```

**4. `GodOfWar_IntimateOneShot_OverShoulder` (`camera_zones_and_one_shot_director_config.json` + `smart_follow_and_framing_config.json`):**
```json
{
  "schema_version": 1,
  "zones": { "default_feather_margin_cm": 165.0 },
  "one_shot_director": {
    "default_handoff_duration_sec": 1.35, "min_handoff_duration_sec": 0.2,
    "use_quintic_c2_hermite": true, "match_start_end_acceleration": true
  },
  "continuity_guard": {
    "enable_180_rule": true, "enable_30_degree_rule": true, "min_cut_angle_deg": 30.0,
    "auto_mirror_on_180_violation": true, "eye_line_match_tolerance_deg": 3.5
  }
}
```

**5. `Uncharted_SubjectProjected_DollyRail` (`camera_track_system_config.json`):**
```json
{
  "schema_version": 1,
  "max_spline_knots": 256, "arc_length_lut_substeps_per_segment": 40,
  "default_spline_type": "centripetal_catmull_rom",
  "dolly": { "default_speed_cm_per_sec": 240.0, "ease_in_fraction": 0.12, "ease_out_fraction": 0.12 },
  "subject_projected_cart": {
    "search_window_cm": 420.0, "coarse_window_samples": 32, "golden_section_iterations": 14,
    "max_step_per_frame_cm": 38.0, "tracking_omega": 11.5,
    "hysteresis_deadband_cm": 3.5, "subject_look_blend": 0.82
  },
  "dual_path_rail": { "sync_by_arc_length_ratio": true, "aim_lead_distance_cm": 45.0, "roll_damping_omega": 12.0 }
}
```

### 6.5 Upward JSON Overrides & Strict Negative Schema Controls

Never hard-code higher capacities in C++. Override upward through `ConfigRegistry::setEngineOverrideJson(...)` or project overlay directories — the runtime pre-reserves the larger vectors once at configure time and still executes with **exact `0` steady-state heap allocations**:

```json
// Example project override raising spline knots, group targets, whisker count & spatial zones:
// Camera/TracksAndFollow/camera_track_system_config.json
{ "schema_version": 1, "max_spline_knots": 1024 }

// Camera/TracksAndFollow/smart_follow_and_framing_config.json
{ "schema_version": 1, "max_group_targets": 32, "multi_whisker_occlusion": { "whisker_count": 13 } }

// Camera/TracksAndFollow/camera_zones_and_one_shot_director_config.json
{ "schema_version": 1, "max_zones": 256 }
```

| Negative Schema Fault | Example Invalid JSON | Guaranteed `ConfigErrorCode` |
| :--- | :--- | :--- |
| Unrecognized key | `{"bogus_unknown_key": 42}` | `ConfigErrorCode::UnknownKey` |
| Wrong schema version | `{"schema_version": 99}` | `ConfigErrorCode::SchemaVersionMismatch` |
| Out-of-bounds parameter | `{"follow_framing": {"dead_zone_ndc_x": 5.0}}` | `ConfigErrorCode::RangeViolation` |
| Wrong JSON value type | `{"max_zones": "not_an_integer"}` | `ConfigErrorCode::TypeMismatch` |
| Incomplete root object | `{"schema_version": 1}` | `ConfigErrorCode::MissingRequiredKey` |

---

## 7. End-to-End Compilable C++20 Integration Recipes

All examples below use strictly generic `engine::*` symbols and verified headers on disk.

### 7.1 Recipe A: Bootstrapping `TracksAndFollowSuite` with a Studio Preset & `CameraDirector`

```cpp
#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/TracksAndFollow/CameraZonesAndOneShotDirector.hpp"
#include "Engine/Core/Config.hpp"

#include <filesystem>

struct WorldCollisionContext {
	static bool raycast( const void* ctx, simd_float3 originCm, simd_float3 unitDir, float maxDistCm,
						 float& outHitDistCm ) noexcept {
		(void)ctx; (void)originCm; (void)unitDir; (void)maxDistCm; (void)outHitDistCm;
		return false; // Replace with your physics broadphase/BVH raycast
	}
};

void bootstrapCameraStack( const std::filesystem::path& engineRoot ) {
	using namespace engine::core;
	using namespace engine::camera;
	using namespace engine::camera::tracks;

	ConfigRegistry registry( engineRoot );
	registry.addOverrideSearchRoot( engineRoot / "Engine" / "Presets" / "Subsystems" /
									"CameraTracksAndFollow" / "GodOfWar_IntimateOneShot_OverShoulder" );

	const auto trackCfg = CameraTrackSystemConfig::loadDefaultConfig( registry );
	const auto followCfg = SmartFollowAndFramingConfig::loadDefaultConfig( registry );
	const auto zoneCfg = CameraZonesAndOneShotDirectorConfig::loadDefaultConfig( registry );
	if ( !trackCfg || !followCfg || !zoneCfg ) {
		return;
	}

	TracksAndFollowSuite suite{};
	suite.configureAll( *trackCfg.value(), *followCfg.value(), *zoneCfg.value() );

	// Host CameraDirector remains 0 B heavier unless we register a custom layer slot!
	CameraDirector director{};
	const uint32_t tracksLayer =
		director.addCustomLayer( /*priority=*/50, BlendTransitionMode::CriticallyDampedSpring, /*rate=*/10.0f );

	WorldCollisionContext world{};
	CameraCollisionQuery collision{ &WorldCollisionContext::raycast, &world };

	SmartFollowInputs followIn{};
	followIn.subjectPosCm = simd_float3{ 0.0f, 0.0f, 0.0f };
	followIn.subjectVelCmPerSec = simd_float3{ 240.0f, 0.0f, 0.0f };
	followIn.collision = collision;

	const float dt = 1.0f / 60.0f;
	const SmartFollowResult followRes = suite.smartFollow.update( followIn, dt );
	director.setLayerPose( tracksLayer, followRes.pose, /*targetWeight=*/1.0f );

	CameraDirector::UpdateInputs dirIn{};
	dirIn.playerPosCm = followIn.subjectPosCm;
	dirIn.dtSec = dt;
	dirIn.collision = collision;
	const CameraPose finalPose = director.update( dirIn );
	const simd_float4x4 viewProj = finalPose.viewProjMatrix( 16.0f / 9.0f );
	(void)viewProj;
}
```

### 7.2 Recipe B: *Death Stranding 2* Monumental Ridge Vista Crane + `EventBus` Musical Cue

```cpp
#include "Engine/Camera/TracksAndFollow/CameraTrackSystem.hpp"
#include "Engine/Camera/TracksAndFollow/CameraZonesAndOneShotDirector.hpp"
#include "Engine/Core/EventBus.hpp"

void runVistaRidgeSweep( engine::camera::tracks::TracksAndFollowSuite& suite,
						 engine::events::EventBus& eventBus,
						 const engine::camera::CameraCollisionQuery& collision ) {
	using namespace engine::camera;
	using namespace engine::camera::tracks;

	// Define a feathered spherical vista trigger at the mountain crest
	CameraZoneProfile baseProf{};
	CameraZoneProfile crestProf{};
	crestProf.vistaOpenness01 = 1.0f;
	crestProf.focalLengthMm = 21.0f;
	suite.zoneBlender.addZone( CameraZoneVolume::makeSphere(
		/*id=*/42u, /*priority=*/100, simd_float3{ 1200.0f, 0.0f, 450.0f }, /*radius=*/250.0f,
		/*feather=*/280.0f, crestProf ) );

	suite.trackCart.setVistaCueCallback(
		[]( void*, uint32_t cueId, float vistaWeight, simd_float3 camPos ) noexcept {
			(void)cueId; (void)vistaWeight; (void)camPos; // Trigger adaptive music stem
		},
		nullptr );
	suite.trackCart.resetCraneVista( 0.0f );

	const simd_float3 subjectPos{ 1180.0f, 0.0f, 450.0f };
	const ZoneBlendResult zRes = suite.zoneBlender.evaluate( subjectPos, baseProf );

	CameraTrackCart::CraneVistaInputs vistaIn{};
	vistaIn.subjectPosCm = subjectPos;
	vistaIn.yawRad = 0.12f;
	vistaIn.vistaOpenness01 = zRes.profile.vistaOpenness01;
	vistaIn.groundHeightCm = 450.0f;
	vistaIn.useGroundRaycast = true;
	vistaIn.collision = collision;

	const auto vistaRes = suite.trackCart.stepCraneJibAndVista( vistaIn, 1.0f / 60.0f, &eventBus, /*frame=*/1u );
	// vistaRes.pose smoothly pulls back up to 920 cm & opens lens to 21 mm;
	// vistaRes.vistaCueTriggered fires exactly once with hysteresis re-arming!
	(void)vistaRes;
}
```

### 7.3 Recipe C: *Resident Evil Requiem* Claustrophobic OTS ↔ First-Person & Wall-Safe Peek

```cpp
#include "Engine/Camera/TracksAndFollow/SmartFollowAndFraming.hpp"

engine::camera::tracks::SurvivalHorrorResult
stepSurvivalHorrorFrame( engine::camera::tracks::SurvivalHorrorCameraRig& rig,
						 simd_float3 actorPosCm, float aimYawRad, float aimPitchRad,
						 bool aimingDownSights, float heartRateStress01, float peekAxis,
						 const engine::camera::CameraCollisionQuery& collision, float dtSec ) {
	engine::camera::tracks::SurvivalHorrorInputs in{};
	in.characterPosCm = actorPosCm;
	in.aimYawRad = aimYawRad;
	in.aimPitchRad = aimPitchRad;
	in.perspectiveBlend01 = aimingDownSights ? 1.0f : 0.0f; // Seamless OTS (50mm) <-> FP (26mm)
	in.shoulderSide = 1.0f;
	in.fearIntensity01 = heartRateStress01;
	in.leanAmount = peekAxis;          // [-1..+1] wall-safe corner lean
	in.probeCorridorWalls = true;      // Auto-compress shoulder inside tight corridors
	in.collision = collision;
	return rig.update( in, dtSec );
}
```

### 7.4 Recipe D: *Lies of P* Towering Boss Lock-On + Parry Micro-Zoom + *Uncharted* Hairpin Rail

```cpp
#include "Engine/Camera/TracksAndFollow/CameraTrackSystem.hpp"
#include "Engine/Camera/TracksAndFollow/SmartFollowAndFraming.hpp"

#include <array>

void stepCombatAndHairpinRail( engine::camera::tracks::PrecisionBossLockOnRig& bossRig,
							   engine::camera::tracks::CameraTrackCart& railCart,
							   bool perfectParryJustLanded, float dtSec,
							   const engine::camera::CameraCollisionQuery& collision ) {
	using namespace engine::camera::tracks;

	// 1. Towering 4.5 m leaping boss + agile flanker framed simultaneously
	std::array<FramingTarget, 2> targets = {
		FramingTarget{ simd_float3{ 420.0f, 35.0f, 180.0f }, /*heightCm=*/450.0f, /*radius=*/95.0f, 1.0f },
		FramingTarget{ simd_float3{ 310.0f, -150.0f, 0.0f }, /*heightCm=*/185.0f, /*radius=*/48.0f, 0.55f },
	};
	if ( perfectParryJustLanded ) {
		bossRig.triggerDefaultCombatPunch(); // Snappy +14 mm zoom / -62 cm pull peaking at u = 0.22
	}

	BossLockOnInputs bossIn{};
	bossIn.playerPosCm = simd_float3{ 0.0f, 0.0f, 0.0f };
	bossIn.playerVelCmPerSec = simd_float3{ 0.0f, 180.0f, 0.0f }; // Circle-strafing right
	bossIn.carriedMassKg = 35.0f;                                 // Physical backpack stride sway
	bossIn.targets = targets;
	bossIn.collision = collision;
	const BossLockOnResult bossRes = bossRig.update( bossIn, dtSec );
	(void)bossRes;

	// 2. Hairpin-safe Uncharted subject-projected cart (never snaps across switchbacks)
	const engine::camera::CameraPose railPose =
		railCart.stepSubjectProjectedCart( bossIn.playerPosCm, dtSec );
	(void)railPose;
}
```

### 7.5 Recipe E: *God of War* $C^2$ Quintic One-Shot Handoff + 180°/30° Continuity Validation

```cpp
#include "Engine/Camera/TracksAndFollow/CameraZonesAndOneShotDirector.hpp"

void runOneShotAndContinuity( engine::camera::tracks::OneShotCutsceneDirector& oneShot,
							  engine::camera::tracks::CinematographyContinuityGuard& guard,
							  const engine::camera::CameraPose& livePose, simd_float3 liveVel,
							  const engine::camera::CameraPose& cutEntryPose, simd_float3 cutEntryVel ) {
	using namespace engine::camera;
	using namespace engine::camera::tracks;

	// Synthesize exact C2 Quintic Hermite bridge (0.000 mm pos jump & 0.000 cm/s vel jump!)
	oneShot.beginOneShotInto( livePose, liveVel, cutEntryPose, cutEntryVel, /*durationSec=*/1.35f );
	const OneShotSample s0 = oneShot.evaluateAtTime( 0.0 );
	const OneShotSample sMid = oneShot.evaluateAtTime( 0.675 );
	const OneShotSample sEnd = oneShot.evaluateAtTime( 1.35 );
	(void)s0; (void)sMid; (void)sEnd;

	// Validate an editorial reverse-shot cut against 180 deg, 30 deg & Eye-Line rules
	(void)guard.establishLineOfAction( simd_float3{ 0.0f, 0.0f, 0.0f },
									   simd_float3{ 240.0f, 0.0f, 0.0f },
									   simd_float3{ 120.0f, -220.0f, 162.0f } );
	ContinuityCheckRequest req{};
	req.hasPreviousPose = true;
	req.previousPose = CameraPose::lookAt( { 120.0f, -220.0f, 162.0f }, { 0.0f, 0.0f, 162.0f } );
	req.proposedPose = CameraPose::lookAt( { 130.0f, +210.0f, 162.0f }, { 0.0f, 0.0f, 162.0f } ); // Crossed 180!
	req.primarySubjectPosCm = simd_float3{ 0.0f, 0.0f, 162.0f };
	req.subjectEyePosCm = simd_float3{ 0.0f, 0.0f, 162.0f };
	req.counterpartEyePosCm = simd_float3{ 240.0f, 0.0f, 162.0f };
	req.checkEyeLineMatch = true;

	const ContinuityCheckResult res = guard.evaluateCut( req );
	const CameraPose safeCutPose = res.wasAutoCorrected ? res.correctedPose : req.proposedPose;
	(void)safeCutPose;
}
```

---

## 8. Verification Matrix, Mathematical Invariants & Troubleshooting Runbook

### 8.1 Automated Proof Matrix (`OrraMetal/tests/CameraTracksAndFollowTest.cpp`)

| Proof | Test Function | Verified Quantitative Invariants |
| :---: | :--- | :--- |
| **Proof 1** | `testTrackSystemAndVista` | Centripetal Catmull-Rom vs. TCB/Uniform; GL5 + Newton arc-length speed constancy (`< 0.001 mm` accuracy on tight S-bends); closed loops & eased dolly; hairpin-safe `projectPointWindowedArcCm` (zero snap across parallel switchbacks + `maxStepPerFrameCm` compliance); dual-path arc-ratio sync; crane vista pullback + ground clearance clamp + single hysteresis `CinematicCueEvent` emission on `EventBus`. |
| **Proof 2** | `testMultiWhiskerAndSmartFollow` | 7-whisker lamppost rejection (`thinObstacleRejected == true` within `0.28 s` grace); predictive lateral corner slide avoiding arm collapse; near-clip `subjectFadeAlpha` smootherstep (`1.0 → 0.0` across `85 → 28 cm`); NDC dead-zone stability, soft-zone ramp, velocity look-ahead, shoulder swap, and terrain slope pitch bias. |
| **Proof 3** | `testSurvivalHorrorAndBossLockOn` | Continuous OTS↔FP `perspectiveBlend01` (`45 → 28 mm` $\log_2$, zero pop); aim micro-lag bounded by `aimLagMaxRad`; fear breathing & Dutch cant scaling; raycast tight-corridor shoulder compression; wall-safe corner lean; towering `4.5 m` leaping boss + multi-target `allTargetsInsideFrustum == true`; overhead zenith anti-whip-pan (`yawRateRadPerSec <= maxYawRateRadPerSec`); parry punch peak at `u = 0.22`; carried-mass stride sway. |
| **Proof 4** | `testZonesOneShotAndContinuity` | Exact SDF weights for `Box` (oriented), `Sphere`, `Capsule`, and `SplineCorridor`; priority stacking & $\log_2$ focal blending; `OneShotCutsceneDirector` $C^2$ quintic entry & exit proofs (`0.00000 cm` pos jump, `0.00000 cm/s` vel jump) + `updateTargetBoundary`; `CinematographyContinuityGuard` 180° auto-mirror, 30° side-preserving orbit fix, and eye-line mismatch detection. |
| **Proof 5** | `testZeroAllocsPerfOverridesAndPresets` | Upward JSON overrides (`1024` knots, `32` group targets, `13` whiskers, `256` zones) with **exact `0` steady-state heap allocations**; all 5 negative schema controls (`UnknownKey`, `SchemaVersionMismatch`, `RangeViolation`, `TypeMismatch`, `MissingRequiredKey`); strict deep-subset manifest & live load validation of all **5/5 studio presets**; full 7-solver stack benchmarked over `10,000` frames at **exact `0` allocs** and **`< 5.0 µs/frame`** on Apple M5 Max. |

### 8.2 Public API Quick-Reference Matrix (`engine::camera::tracks`)

| Class / Struct | Key Methods | Allocates at Steady State? | Primary Return / Output |
| :--- | :--- | :---: | :--- |
| `CameraSplineTrack` | `configure`, `reserveKnots`, `setCurveType`, `setClosedLoop`, `addKnot`, `setKnots`, `rebuildArcLengthTable`, `mapArcLengthToSegmentU`, `arcLengthAtSegmentU`, `sampleAtArcLength`, `sampleAtArcFraction`, `sampleAtNormalizedParam`, `positionAtArcLength`, `projectPointGlobalArcCm`, `projectPointWindowedArcCm` | **No (`0` allocs after `rebuildArcLengthTable`)** | `SplineTrackSample` (`96 B`), exact arc-length `double` |
| `CameraTrackCart` | `configure`, `attachPrimaryTrack`, `attachAimTrack`, `setDriveMode`, `setDollySpeedCmPerSec`, `setDollyWrap`, `setVistaCueCallback`, `resetArcLength`, `resetSubjectProjection`, `resetCraneVista`, `stepTimeSpeedDolly`, `evaluateEasedNormalizedDolly`, `stepSubjectProjectedCart`, `evaluateDualPathRail`, `stepCraneJibAndVista` | **No (`0` allocs)** | `CameraPose` (`64 B`) or `CraneVistaResult` |
| `MultiWhiskerOcclusionSolver` | `configure`, `reset`, `acceptClearance`, `whiskerCount`, `solve` | **No (`0` allocs after `configure`)** | `OcclusionSolveResult` (`48 B`, includes `subjectFadeAlpha`) |
| `ScreenSpaceFollowController` | `configure`, `reset`, `occlusionSolver`, `update` | **No (`0` allocs)** | `SmartFollowResult` (pose, occlusion, NDC, dead-zone flag) |
| `SurvivalHorrorCameraRig` | `configure`, `reset`, `update` | **No (`0` allocs)** | `SurvivalHorrorResult` (pose, blend, aim lag, Dutch roll, corridor scale) |
| `PrecisionBossLockOnRig` | `configure`, `reset`, `triggerCombatPunch`, `triggerDefaultCombatPunch`, `isCombatPunchActive`, `update` | **No (`0` allocs for `<= maxGroupTargets`)** | `BossLockOnResult` (pose, arm length, yaw rate, punch deltas, frustum proof) |
| `CameraZoneVolume` | `makeBox`, `makeSphere`, `makeCapsule`, `makeSplineCorridor`, `signedDistanceCm`, `evaluateWeight` | **No (`0` allocs)** | Signed distance (`cm`) & $C^2$ quintic weight `[0..1]` |
| `CameraZoneBlender` | `configure`, `reserve`, `clear`, `addZone`, `setZoneEnabled`, `zoneCount`, `evaluate` | **No (`0` allocs after `addZone`)** | `ZoneBlendResult` (blended `CameraZoneProfile`, dominant zone ID/weight) |
| `OneShotCutsceneDirector` | `configure`, `reset`, `isActive`, `durationSec`, `elapsedSec`, `beginOneShotInto`, `beginOneShotOutOf`, `updateTargetBoundary`, `evaluateAtTime`, `step` | **No (`0` allocs)** | `OneShotSample` (`128 B`, exact pose, vel, accel, angVel) |
| `CinematographyContinuityGuard` | `configure`, `clearLineOfAction`, `lineOfAction`, `establishLineOfAction`, `computeEyeLineMatchPitchRad`, `evaluateCut` | **No (`0` allocs)** | `ContinuityCheckResult` (bitflags, angles, `correctedPose`) |
| `TracksAndFollowSuite` | `configureAll` | **No (`0` allocs)** | Unified opt-in container owning all 7 runtime controllers |

### 8.3 Mathematical & Real-Time Invariants Summary

1. **Zero Heap Allocations After Configuration:** Every `std::vector` (`knots_`, `segments_`, `lutArcCm_`, `whiskers_`, `scratchTargets_`, `zones_`, `activeScratch_`) is reserved in `configure(...)` / `reserve(...)`. Never call `addKnot` or `addZone` inside the render/update tick unless initial capacity was pre-reserved to match.
2. **Perceptual Optical Linearity:** Focal lengths (`focalLengthMm`) and apertures (`apertureFStop` / `apertureTStop`) ALWAYS interpolate in $\log_2$ space; focus distances ALWAYS interpolate in diopters ($1/d$). Never linearly blend `mm` or `cm` focus distance across wide focal/depth ranges.
3. **Strict Monotonic Arc-Length LUT:** `rebuildArcLengthTable()` must be invoked once after batching `addKnot(...)` calls (`setKnots(...)` calls it automatically).
4. **Quaternion Hemisphere Continuity:** Both `CameraDirector` and `OneShotCutsceneDirector` run `alignHemisphere(q0, q1)` before axis-angle lift or slerp so `179°` transitions never invert around the long `360° - θ` arc.

### 8.4 Failure Modes & Troubleshooting Runbook

| # | Symptom / Failure Mode | Root Cause | Concrete Fix |
| :---: | :--- | :--- | :--- |
| **1** | Subject-projected dolly cart snaps abruptly onto the wrong corridor on a switchback | `search_window_cm` exceeds half the arc-length separation between parallel hairpin legs, or `resetSubjectProjection` is being called every frame | Keep `search_window_cm` strictly smaller than the hairpin loop perimeter (e.g., `220–420 cm`); call `resetSubjectProjection` ONLY on initial spawn/teleport. |
| **2** | Camera speed surges slightly on tight S-bends | `arc_length_lut_substeps_per_segment` lowered too far or `sampleAtNormalizedParam` called instead of `sampleAtArcLength` | Use `sampleAtArcLength` / `sampleAtArcFraction` with `substeps >= 32` (`40` for high-speed rails) and `arc_length_newton_iterations >= 6`. |
| **3** | Camera bounces forward when walking past thin streetlamps or railings | `min_occluder_width_cm` is narrower than the pole diameter, or `thin_obstacle_grace_sec` is `0.0` | Set `min_occluder_width_cm` ~`4–8 cm` wider than thin props (`32–36 cm`) and `thin_obstacle_grace_sec` to `0.28–0.35 s`. |
| **4** | Camera slams into character back at doorways instead of gliding smoothly | `max_lateral_slide_cm` is `0` or `whisker_count < 5` (outer corner probes disabled) | Use `whisker_count >= 7` (`9` in cramped interiors) and `max_lateral_slide_cm` in `52–75 cm`. |
| **5** | Character head interior becomes visible when backed into a closet corner | Renderer ignored `OcclusionSolveResult::subjectFadeAlpha` or `near_fade_start_cm <= min_arm_length_cm` | Wire `subjectFadeAlpha` into screen-door dither transparency and keep `near_fade_start_cm > near_fade_end_cm` (e.g., `85 → 28 cm`). |
| **6** | Boss lock-on violently whips 180° when a colossal boss jumps directly over the player | `overhead_zenith_cone_rad` too small or `max_yaw_rate_rad_per_sec` set too high | Keep `overhead_zenith_cone_rad` at `0.42–0.50 rad` (`24°–29°`) and cap `max_yaw_rate_rad_per_sec` at `2.8–3.2 rad/s`. |
| **7** | Boss head clips top edge of screen during leap attack | `max_arm_length_cm` too short, `max_pitch_rad` too low, or `FramingTarget::heightCm` set to torso instead of crown | Pass full standing/leaping stature in `heightCm` (`450 cm+`), raise `max_arm_length_cm` to `760–820 cm`, and set `max_pitch_rad >= 0.85`. |
| **8** | Visible velocity hitch at the start or end of a one-shot cutscene bridge | Passed zero velocity `{0, 0, 0}` instead of actual live/cutscene velocity, or disabled `use_quintic_c2_hermite` | Estimate live linear velocity `(pos - prevPos) / dt`, enable `use_quintic_c2_hermite: true`, and call `updateTargetBoundary` each frame during exit. |
| **9** | First-person corner lean peeks through solid walls into the next room | `SurvivalHorrorInputs::collision` left null (`cast == nullptr`) | Populate `in.collision` with the world raycast callback so `SurvivalHorrorCameraRig` enforces its `12 cm` FP lean wall buffer. |
| **10** | Vista musical cue retriggers repeatedly while standing near a ridge edge | `vista_cue_hysteresis` is too narrow relative to terrain sway noise | Raise `vista_cue_hysteresis` (`0.15–0.20`) so `vistaWeight` must drop meaningfully below `vista_cue_threshold` before re-arming. |
| **11** | Dialogue reverse-shot feels spatially backwards or jumps awkwardly | Cut crossed the 180° Line-of-Action or shifted angle by `< 30°` | Establish axis once via `establishLineOfAction(A, B, establishingCam)` and pass every cut through `evaluateCut()`, applying `res.correctedPose` when `wasAutoCorrected == true`. |
| **12** | Unexpected heap allocation during gameplay profiling | Runtime exceeded `max_group_targets`, `max_zones`, or `max_spline_knots` mid-frame | Raise the initial capacity in the module JSON override (`max_spline_knots`, `max_group_targets`, `max_zones`) so steady-state vectors never reallocate. |
