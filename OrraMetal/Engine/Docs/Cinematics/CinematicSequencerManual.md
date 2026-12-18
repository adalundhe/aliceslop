# OrraMetal Cinematic Sequencer & Facial Performance Runtime Reference Manual

> **Scope:** Authoritative studio reference for `Engine/Cinematics/Sequencer.hpp`, its mirrored strict JSON configuration `Engine/Config/Cinematics/sequencer_config.json`, direct `Engine/Camera/CameraDirector.hpp` & `Engine/Camera/OpticalFiltersAndFilm.hpp` lens/filter/film-stock coupling, `Engine/Core/EventBus.hpp` typed dispatch, and full verification suite `tests/CinematicsPartitionTest.cpp`.
>
> **Build & Include Contract:** C++20 (`-std=c++20 -O3 -Wall -Wextra -Werror`) with `-IOrraMetal`, `-IOrraMetal/Engine/Core`, `-IOrraMetal/Engine/Compat`, and `-IAliceSlop/Source/AliceSlop`. Strictly opt-in (`0` bytes when uninstantiated), zero `Game/` dependencies, Decima immutable-resource (`SequenceAsset`) / lightweight-instance (`SequencePlayer`) split, and strictly `0` steady-state heap allocations in `seek()`, `step()`, and `evaluate()` after `SequencePlayer::prepare()`.
>
> **Hardware & Memory Baseline:** Verified live on Apple M5 Max (18 cores: 6 Super + 12 Perf, ARM64 LP64, hardware CRC32, 128-byte cache lines). Exact live sizes: `FacsKeyframe == 8 B` (12-bit channel ID up to `4,095`), `CameraTrackKey == 88 B`, `ActorTransformKey == 64 B`, `SequenceBinaryHeader == 104 B`, `SequencePlayer == 320 B` (`328 B` on 60 s cutscene). Realistic 60-second AAA dialogue cutscene (`1,184` keys): **`12.15 B/keyframe`**, **`14.83 KiB`** shared `SequenceAsset` + **`328 B`** `SequencePlayer` (**`> 15–25×` smaller than UE 5.9 `ULevelSequence`**). Evaluation throughput: **`444.6 ns/eval`** pre-dynamic baseline / **`612.8 ns/eval`** (`1.63 M evals/s`) live on disk with unbounded dynamic `SequenceEvaluation` vectors (`0` allocs).

---

## Table of Contents

1. [Architecture Overview, Decima Resource/Instance Split & Execution Pipeline](#1-architecture-overview-decima-resourceinstance-split--execution-pipeline)
2. [Exact Rational Timebase (`24,000,000` Ticks/s), `compact60k` & Midpoint Time Dilation](#2-exact-rational-timebase-24000000-tickss-compact60k--midpoint-time-dilation)
3. [`SequencePlayer` Lifecycle, Playback Folding & Seamless C1/C2 Gameplay ↔ Cutscene Handoffs](#3-sequenceplayer-lifecycle-playback-folding--seamless-c1c2-gameplay--cutscene-handoffs)
4. [Camera Track Interpolation, Shot Isolation & Direct `CameraDirector` Lens/Filter/Film-Stock Coupling](#4-camera-track-interpolation-shot-isolation--direct-cameradirector-lensfilterfilm-stock-coupling)
5. [Unbounded FACS (`0..4095`), Co-Articulated 25-Viseme Lip-Sync, Blink-Masked Gaze & Independent Resting Micro-Timing](#5-unbounded-facs-04095-co-articulated-25-viseme-lip-sync-blink-masked-gaze--independent-resting-micro-timing)
6. [Multi-Actor Transform/Clip Blending & Circular-Midnight Atmosphere Overrides](#6-multi-actor-transformclip-blending--circular-midnight-atmosphere-overrides)
7. [Exact Once-Per-Crossing `EventBus` Dispatch & `ORRA_SEQUENCER_EVENT_RING_CAPACITY`](#7-exact-once-per-crossing-eventbus-dispatch--orra_sequencer_event_ring_capacity)
8. [`OSQ1` v3 Binary Format (ARM64 4-Way CRC32) & Strict RFC 8259 JSON Serialization](#8-osq1-v3-binary-format-arm64-4-way-crc32--strict-rfc-8259-json-serialization)
9. [Exact ARM64 LP64 Byte-Offset Layouts & 8 B `FacsKeyframe` Bit Map](#9-exact-arm64-lp64-byte-offset-layouts--8-b-facskeyframe-bit-map)
10. [Unbounded Config-Driven Scaling & `SequencePlayer::prepare()` Zero-Alloc Contract](#10-unbounded-config-driven-scaling--sequenceplayerprepare-zero-alloc-contract)
11. [Complete API Reference Catalog](#11-complete-api-reference-catalog)
12. [Mirrored Strict JSON Configuration Reference (`sequencer_config.json`)](#12-mirrored-strict-json-configuration-reference-sequencer_configjson)
13. [Worked Timebase, Viseme Projection, Cut Isolation & Quantization Precision Tables](#13-worked-timebase-viseme-projection-cut-isolation--quantization-precision-tables)
14. [Production C++20 Engineering Recipes](#14-production-c20-engineering-recipes)
15. [Apple M5 Max Roofline, Throughput & UE 5.9 `ULevelSequence` Memory Scorecard](#15-apple-m5-max-roofline-throughput--ue-59-ulevelsequence-memory-scorecard)
16. [Concurrency Contract, Discrepancies, Edge-Case Nuances & Troubleshooting Playbook](#16-concurrency-contract-discrepancies-edge-case-nuances--troubleshooting-playbook)
17. [Automated Verification & Regression Matrix (`tests/CinematicsPartitionTest.cpp`)](#17-automated-verification--regression-matrix-testscinematicspartitiontestcpp)
18. [Complete `SequenceBuilder` Fluent Method & Parameter Reference](#18-complete-sequencebuilder-fluent-method--parameter-reference)
19. [Complete Evaluation Output POD Contract (`SequenceEvaluation` Family)](#19-complete-evaluation-output-pod-contract-sequenceevaluation-family)
20. [Strict RFC 8259 JSON Schema Reference, Annotated Example & `OSQ1` v3 Coverage Matrix](#20-strict-rfc-8259-json-schema-reference-annotated-example--osq1-v3-coverage-matrix)
21. [`CameraDirector` Optical Filter & Photochemical Film-Stock Shot-Look Reference](#21-cameradirector-optical-filter--photochemical-film-stock-shot-look-reference)
22. [Facial Performance Deep-Dive: 25-Viseme Phoneme Atlas, Co-Articulation Envelopes & Head-Local Gaze Math](#22-facial-performance-deep-dive-25-viseme-phoneme-atlas-co-articulation-envelopes--head-local-gaze-math)
23. [Closed-Form `OSQ1` v3 Asset, `SequenceEvaluation` & `EventBus` Ring Sizing Calculator](#23-closed-form-osq1-v3-asset-sequenceevaluation--eventbus-ring-sizing-calculator)
24. [Multi-Shot `OSQ1` v3 Synchronization Sequence, Production Checklist & Cross-Manual Index](#24-multi-shot-osq1-v3-synchronization-sequence-production-checklist--cross-manual-index)

---

## 1. Architecture Overview, Decima Resource/Instance Split & Execution Pipeline

Unreal Engine 5.9's `ULevelSequence` + `UMovieScene` + `ULevelSequencePlayer` stack allocates dozens of `UObject` track/section wrappers (`~25 KiB` per camera track alone, `~416 B` per full camera key across 13 separate curve channels, `~250–400 KiB` for a 60-second dialogue cutscene plus `~150+ KiB` per active player), evaluates tracks through virtual dispatch and `FMovieSceneEvaluationTemplate` caches, and suffers float drift or double-fired events when scrubbing across 24 fps film and 60 fps gameplay.

OrraMetal's `Engine/Cinematics/Sequencer.hpp` (`namespace engine::cinematics`) enforces a ruthless **Decima Resource / Instance separation**:

| Architectural Layer | Exact Type | Footprint (Live ARM64 LP64) | Mutability & Ownership |
|---|---|---|---|
| **Authored Builder** | `SequenceBuilder` | Transient (build-time only) | Accumulates unsorted keys & per-actor clips, flattens & calls `finalizeTracks()` + `shrink_to_fit()` |
| **Shared Immutable Asset** | `SequenceAsset` | **`352 B`** header + flat POD arrays (`14.83 KiB` for 1,184-key 60 s cutscene; **`12.15 B/keyframe`**) | Read-only once cooked/deserialized; zero nested per-actor/per-channel heap vectors |
| **Per-Playback Instance** | `SequencePlayer` | **`320 B`** + fired-event bitmasks (`328 B` on 60 s cutscene) | Lightweight playback cursor, handoff spring/quintic state, independent `restingClockSec_` |
| **Pre-Reserved Eval Buffer** | `SequenceEvaluation` (`SequenceEvalFrame`) | Sized once by `player.prepare(eval)` | Reusable per-frame output buffer for camera, FACS/viseme/gaze, atmosphere, actors, fired events — **`0` steady-state allocs** |
| **Serialized Containers** | `OSQ1` v3 binary + RFC 8259 JSON | `104 B` `SequenceBinaryHeader` + raw POD tracks + ARM64 CRC32 | Lossless 10-track binary round-trip; strict `ConfigReader` JSON interchange |

> **Sibling Header Disambiguation (`engine::camera::CinematicSequencer` vs. `engine::cinematics::SequencePlayer`):** `Engine/Camera/CameraDirector.hpp:588-801` contains a small embedded 3-track camera-rail helper (`engine::camera::CinematicSequencer` driving `CameraLayerKind::CinematicRail` with `CinematicCueEvent`). **All full AAA cutscenes, multi-actor clips, FACS/lip-sync/gaze, atmosphere overrides, `OSQ1` v3 binary assets, and C1/C2 gameplay handoffs use `engine::cinematics::SequencePlayer`** pushing onto a high-priority `CameraDirector::addCustomLayer(...)` slot via `SequencePlayer::applyToCameraDirector()`.

### 1.1 End-to-End `OSQ1` v3 Sequencer → `CameraDirector` + `EventBus` Pipeline (`flowchart LR`)

```mermaid
flowchart LR
    DISK["OSQ1 v3 Binary Blob\n(104 B Header + Flat PODs\n+ ARM64 4-Way CRC32)"] -->|"deserializeSequenceBinary()"| ASSET["Immutable SequenceAsset\n(12.15 B/keyframe avg,\nShot-Isolated Tangents + SQUAD)"]
    JSON["Strict RFC 8259 JSON\n(Camera / Viseme / Triggers)"] -->|"deserializeSequenceJson()"| ASSET
    CFG["sequencer_config.json\n(Unbounded 0-Caps +\nRing Capacity + Timing)"] --> PLAYER["SequencePlayer\n(320 B + Event Bitmasks)"]
    ASSET -->|"bind() [1x bitmask alloc]"| PLAYER

    LIVE["LiveCameraInput\n(Gameplay Pose + Vel + FocalVel)"] -->|"playWithBlendIn() / step()"| PLAYER
    PLAYER -->|"prepare(eval) [1x reserve]"| EVAL["SequenceEvaluation\n(0 Steady-State Allocs:\n612.8 ns/eval live)"]

    EVAL -->|"applyToCameraDirector()\n(Pose + CameraLens + BlendW)"| DIR["CameraDirector\n(Priority Layer Stack +\nsetLayerOptics Filter/Film)"]
    DIR -->|"buildGpuOpticsPacket()"| GPU["Metal Renderer / PostProcess\n(CoC + Diffusion + Film Stock)"]
    EVAL -->|"blendAtmosphereWithWorld()"| ATMO["World Atmosphere & Weather\n(Circular 24h ToD, Clean Dry Exit)"]
    EVAL -->|"FacialEvalSample\n(53..4095 FACS + 25 Visemes + Gaze)"| RIG["Character Facial Rig\n(Blendshapes + Eyelids + Eyes)"]
    EVAL -->|"ActorEvalSample[]\n(Hermite/SQUAD + Clip Crossfade)"| ANIM["Animation / Motion Matching\n(Skeletal Clip Playback)"]
    PLAYER -->|"stepWithRingCapacity()\nStaged tryPublish / Immediate"| BUS["EventBus\n(SequenceAudioCueEvent 56 B +\nSequenceTriggerEvent 40 B)"]
    BUS --> AUDIO["SpatialAudioEngine &\nGameplay Event Handlers"]
```

### 1.2 Sequencer Track & Camera Blend Selection Decision Tree (`flowchart TD`)

```mermaid
flowchart TD
    START["SequencePlayer::step(dt, eval, &bus, &liveCam)"] --> CAMQ{"Camera Segment:\nk0.mode == HardCut OR k1.isCutBoundary != 0?"}
    CAMQ -->|"Yes (Cut Boundary)"| HCUT["Hold k0 Exactly (0 Wall-Clip Interp)\nSet cutOccurred = true on boundary / shotId change"]
    CAMQ -->|"No (Same Shot)"| MODEQ{"k0.interpMode"}
    MODEQ -->|"Linear (2)"| CLIN["Linear pos + simd_slerp rot +\nlerpLens + linear exposure"]
    MODEQ -->|"CatmullRom (0) / CubicHermite (1)"| CHERM["Cubic Hermite pos & analytic vel +\nShoemake SQUAD rot & finite-diff angVel +\nHermite focalLength + Smoothstep lens/EV"]

    HCUT & CLIN & CHERM --> HANDQ{"handoffPhase_ & liveCam != nullptr?"}
    HANDQ -->|"CutsceneFull / liveCam==null"| RAW["Emit Raw Cutscene Pose (blendWeight = 1.0)"]
    HANDQ -->|"Inactive"| GAME["Pass Through LiveCameraInput (blendWeight = 0.0)"]
    HANDQ -->|"BlendingIn (InertialSpringC1)"| SPR["Add Critically-Damped Spring Offsets\n(omega = handoffSpringOmega, C1 start vel match)"]
    HANDQ -->|"BlendingIn (QuinticC2) OR BlendingOut"| QUIN["Quintic Smoothstep 6u^5 - 15u^4 + 10u^3\nAnalytic dw/dt Vel + FocalVel + SLERP + lerpLens"]

    RAW & GAME & SPR & QUIN --> OPTQ{"Shot requires custom OpticalFilterStack\nor FilmStockState (e.g., 500T / Pro-Mist)?"}
    OPTQ -->|"No (Lens + EV Only)"| OPTD["applyToCameraDirector(dir, slot, eval.camera)\nCameraDirector auto-maps CameraLens -> PhysicalLens"]
    OPTQ -->|"Yes (Shot Look Override)"| OPTO["director.setLayerOptics(slot, shotOptics)\n+ applyToCameraDirector(dir, slot, eval.camera)"]

    START --> EVQ{"Crossing AudioCue / EventTrigger in window?"}
    EVQ -->|"reversed_ == true (PingPong Back)"| EVSKIP["Suppress All Event Firing"]
    EVQ -->|"Forward Crossing & !testBit(idx)"| EVPOL{"EventFirePolicy"}
    EVPOL -->|"OncePerRun (0)"| EVRUN["Set bit; never re-armed on seek() until reset()"]
    EVPOL -->|"OncePerForwardCrossing (1)"| EVCROSS["Set bit; re-armed on seek() < time OR Loop wrap"]
    EVRUN & EVCROSS --> DISPQ{"EventDispatchMode"}
    DISPQ -->|"Staged (0)"| STG["bus->tryPublish<T, RingCapacity>() (0 allocs)"]
    DISPQ -->|"Immediate (1)"| IMM["bus->publishImmediate<T, RingCapacity>()"]
```

---

## 2. Exact Rational Timebase (`24,000,000` Ticks/s), `compact60k` & Midpoint Time Dilation

### 2.1 Dual-Resolution Integer Tick System

To eliminate floating-point drift across feature-length cutscenes while keeping dense animation keyframes razor-compact, `Sequencer.hpp:50-190` pairs two exact integer timebases verified at compile time with `static_assert`:

| Timebase Constant | Value | Storage Type | Max Range | Exact Divisors | Used By |
|---|---:|---|---|---|---|
| **`kTicksPerSecond`** | **`24,000,000`** ticks/s | `int64_t` (`SequenceTick`) | `±12,193` years (`int64_t/4` clamp = `>3,000` yrs) | `24`, `25`, `30`, `48`, `50`, `60`, `120` (`SimulationHz`), `240`, `1000`, NTSC `23.976` (`24000/1001` → exact `1,001,000` ticks/frame!), `59.94` (`60000/1001` → exact `400,400` ticks/frame!) | `SequencePlayer` cursors, `SequenceAsset::duration`, `CameraTrackKey`, `AudioCueKey`, `EventTriggerKey` |
| **`kCompactTicksPerSecond`** | **`60,000`** ticks/s (`1` compact tick = `400` full ticks) | `uint32_t` (`time60k`) | **`71,582.78 s`** (`19.88` continuous hours!) | `24` (`2,500`), `25` (`2,400`), `30` (`2,000`), `48` (`1,250`), `50` (`1,200`), `60` (`1,000`), `120` (`500`), `240` (`250`), `1000` (`60`) | `TimeDilationKey`, `FacsKeyframe`, `VisemeKeyframe`, `GazeKeyframe`, `AtmosphereKeyframe`, `ActorTransformKey`, `ActorClipSegment` |

### 2.2 128-Bit Exact Rational Arithmetic (`SequenceTick` & `FrameRate`)

- **`SequenceTick::fromFrame(frameIndex, rate)`:** Computes `(frameIndex * 24,000,000 * rate.denominator ± rate.numerator/2) / rate.numerator` using `__int128` — zero overflow and exact nearest-tick rounding.
  - `fromFrame(24, FrameRate::fps24()).value == 24,000,000`.
  - `fromFrame(60, FrameRate::fps60()).value == 24,000,000`.
  - `fromFrame(1, FrameRate::fps23_976()).value == 1,001,000` (exact!).
  - `fromSimTicks(120).value == 24,000,000` (`200,000` sequence ticks per 120 Hz simulation tick).
- **`SequenceTick::toSimTimeNs()`:** Computes `(value * 125) / 3` in `__int128` (since $10^9 / 24\times 10^6 = 125/3$), converting `24` frames at `24 fps` to **exact `1,000,000,000 ns`** for `EventBus` timestamps!
- **`SequenceTick::toFrameFloor(rate)`:** Uses floor division (`(num - den + 1) / den` for negatives) so `seekFrame(f, rate)` → `toFrameFloor(rate)` round-trips identically for both 24 fps film and 60 fps gameplay.

### 2.3 2nd-Order Midpoint Time Dilation (`TimeDilationKey`)

During `SequencePlayer::stepWithRingCapacity()` (`Sequencer.hpp:3209-3217`), timeline speed ramps are integrated using **2nd-order midpoint Runge–Kutta** rather than noisy Euler steps:
1. Evaluate dilation $d_0 = \text{evaluateTimeDilationAt}(\text{currentTick})$, clamped to `[minTimeDilation, maxTimeDilation]` (`[0.05, 4.0]` default).
2. Advance a trial half-step `halfTick = rawTick + fromSeconds(0.5 * dt * d0)` and fold it through `foldRawTick()` to `midFolded`.
3. Evaluate midpoint dilation $d_{\text{mid}} = \text{evaluateTimeDilationAt}(\text{midFolded})$.
4. Advance the real sequence cursor by `deltaTicks = fromSeconds(dt * dMid)`.

> **Crucial Decoupling Invariant:** Both **`restingClockSec_`** (autonomous breathing and spontaneous blinks) and **`handoffElapsedTicks_`** / **`advanceInertialSpring()`** (gameplay ↔ cutscene camera handoffs) advance on **undilated `clampedDt` real-time seconds**, so a 0.15× bullet-time climax never freezes Nell's resting eye life or stalls a camera blend-out!

---

## 3. `SequencePlayer` Lifecycle, Playback Folding & Seamless C1/C2 Gameplay ↔ Cutscene Handoffs

### 3.1 `SequencePlayer` & `HandoffPhase` State Machine (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> Unbound
    Unbound --> BoundIdle : "bind(SequenceAsset)\n(allocates fired*Bits_ once)"

    state BoundIdle {
        [*] --> Inactive
        note right of Inactive
            playing_ = false
            handoffPhase_ = Inactive
            currentTick_ = 0
        end note
    }

    BoundIdle --> BlendingIn : "playWithBlendIn(liveCam, dur > 1e-4)\n[Captures InertialSpringC1 offsets if Spring mode]"
    BoundIdle --> CutsceneFull : "playImmediate(autoBlendOut) OR\nplayWithBlendIn(dur <= 1e-4)"

    BlendingIn --> CutsceneFull : "handoffElapsedTicks_ >= handoffDurationTicks_"
    BlendingIn --> BlendingOut : "beginBlendOut(dur > 1e-4)"

    CutsceneFull --> BlendingOut : "autoBlendOut_ && PlaybackMode::Once &&\n(duration - currentTick_) <= blendOutDurationSec\nOR manual beginBlendOut()"
    CutsceneFull --> FinishedStopped : "finished_ && !autoBlendOut_ (Once)\nplaying_ = false"
    CutsceneFull --> CutsceneFull : "PlaybackMode::Loop (wraps & re-arms OncePerForwardCrossing)\nPlaybackMode::PingPong (reverses, suppresses events)\nPlaybackMode::HoldEnd (clamps at duration)"

    BlendingOut --> BoundIdle : "handoffElapsedTicks_ >= handoffDurationTicks_\nhandoffPhase_ = Inactive, playing_ = false"
    FinishedStopped --> BoundIdle : "reset() OR beginBlendOut(0)"
    CutsceneFull --> CutsceneFull : "seekTick() / seek() / seekFrame()\n(re-arms OncePerForwardCrossing cues > targetTick)"
```

### 3.2 Playback Folding Rules (`PlaybackMode`)

`foldRawTick()` (`Sequencer.hpp:2237-2278`) maps monotonically advancing `rawTick_` (`>= 0`) onto `[0, duration]`:
- **`PlaybackMode::Once` (`0`):** Clamps at `duration` and sets `finished = true`. If `autoBlendOut == false`, `step()` sets `playing_ = false` once `finished_ && handoffPhase_ == CutsceneFull`.
- **`PlaybackMode::HoldEnd` (`3`):** Clamps at `duration` with `finished = false` (`playing_` stays `true` indefinitely on the final pose until caller calls `beginBlendOut()` or `reset()`).
- **`PlaybackMode::Loop` (`1`):** `loopCount = raw / dur`, `folded = raw % dur`. When `loopCount_ > prevLoop`, `dispatchCrossingEvents()` clears `fired*Bits_` for all `OncePerForwardCrossing` cues and checks both `(prevTick, duration]` and `[0, currTick]` so cues on the seam never drop!
- **`PlaybackMode::PingPong` (`2`):** `period = 2 * dur`, `rem = raw % period`. Forward when `rem <= dur` (`reversed = false`); backward (`period - rem`, `reversed = true`) on the return sweep, during which `dispatchCrossingEvents()` suppresses all event firing.

### 3.3 Seamless C1/C2 Camera Handoff Equations (`QuinticC2` & `InertialSpringC1`)

Both handoff modes track elapsed time in exact `int64_t` `SequenceTick` (`handoffElapsedTicks_`, `handoffDurationTicks_`) so blend curves never suffer float32 accumulation drift:

1. **`HandoffBlendMode::QuinticC2` (`0` — used for `BlendingIn` and always for `BlendingOut`):**
   With normalized progress $u = \text{clamp}(\text{elapsed} / \text{dur}, 0, 1)$, quintic smoothstep $q(u) = 6u^5 - 15u^4 + 10u^3$ satisfies $q(0)=0, q(1)=1, q'(0)=q'(1)=0, q''(0)=q''(1)=0$ (zero velocity jump AND zero acceleration jerk!).
   For `BlendingIn`, $w = q(u)$ and $\dot{w} = q'(u)/\text{dur}$ where $q'(u) = 30u^2(1-u)^2$; for `BlendingOut`, $w = 1 - q(u)$ and $\dot{w} = -q'(u)/\text{dur}$.
   Position and analytical velocity are blended cleanly:
   $$\mathbf{p}(t) = (1 - w)\mathbf{p}_{\text{game}} + w\mathbf{p}_{\text{cine}}$$
   $$\mathbf{v}(t) = (1 - w)\mathbf{v}_{\text{game}} + w\mathbf{v}_{\text{cine}} + (\mathbf{p}_{\text{cine}} - \mathbf{p}_{\text{game}})\dot{w}$$
   Rotation uses hemisphere-aligned `simd_slerp`, lens uses `engine::camera::lerpLens()`, and focal-length velocity uses the identical product-rule derivative!
2. **`HandoffBlendMode::InertialSpringC1` (`1` — Bollo Critically-Damped Inertial Spring for `BlendingIn`):**
   On `playWithBlendIn()`, captures exact position, velocity, focal-length, focal-velocity, and rotation offsets relative to the cutscene's `t = 0` pose (`inertialPosOffsetCm_ = livePos - cinePos0`, `inertialPosVelCm_ = liveVel - cineVel0`, `inertialRotWeight_ = 1.0`). Each tick `advanceInertialSpring(dt)` decays all three offsets smoothly toward `0` via `stepCriticallyDampedSpring` at natural frequency `omega = sequence->handoffSpringOmega` (`11.0 rad/s` default), preserving exact $C^1$ position and velocity continuity at $t = 0$ even when the gameplay camera is sprinting sideways!

---

## 4. Camera Track Interpolation, Shot Isolation & Direct `CameraDirector` Lens/Filter/Film-Stock Coupling

### 4.1 Shot-Isolated Tangents & Shoemake SQUAD (`finalizeTracks`)

`SequenceAsset::finalizeTracks()` (`Sequencer.hpp:1417-1480`) partitions `cameraKeys` into strictly isolated **shots** split wherever `cameraKeys[i].isCutBoundary != 0` or `cameraKeys[i - 1].mode() == CameraInterpMode::HardCut`:
- **Hemisphere Alignment:** Aligns consecutive quaternion signs (`alignHemisphere`) within each shot ONLY — never across a cut boundary.
- **Bessel Tangents (`CatmullRom`):** Computes non-uniform time-weighted Bessel tangents (`besselTangent3` for 3D position, `besselTangent1` for `focalLengthMm`) strictly from same-shot neighbors, preventing spline overshoot across cuts and preserving exact explicit tangents on `CameraInterpMode::CubicHermite` keys!
- **Shoemake SQUAD Control Quaternions:** Precomputes `k.squadTangent = PackedQuat64::pack(squadIntermediate(qPrev, qCurr, qNext))` per keyframe so runtime `evaluateRawCamera()` evaluates smooth $C^1$ spherical cubic rotation in 3 SLERPs with zero neighbor lookups.
- **Cut Detection (`cutOccurred`):** `evaluateRawCamera()` sets `cutOccurred = (tick == k0.time() && k0.isCutBoundary != 0)`, and `stepWithRingCapacity()` additionally sets `out.camera.cutOccurred = true` whenever `!wasFirstEval && out.camera.shotId != lastShotId_` so renderers immediately reset TAA/motion-vector history on every camera cut!

### 4.2 Direct `CameraDirector` Lens, Matte-Box Optical Filter & Film-Stock Track Coupling

`Engine/Cinematics/Sequencer.hpp` integrates directly with `Engine/Camera/CameraDirector.hpp` (`CameraDirector`, `CinemaCameraRigOptics`, `PhysicalLensState`, `OpticalFilterStack`, `FilmStockState`):

```mermaid
sequenceDiagram
    participant Game as "Game Frame Loop"
    participant Player as "SequencePlayer"
    participant Dir as "CameraDirector"
    participant Optics as "CinemaCameraRigOptics\n(PhysicalLens + Filters + Film)"
    participant GPU as "buildGpuOpticsPacket()"

    Game->>Player: step(dt, eval, &bus, &liveCam)
    Player-->>Game: eval.camera (pose + CameraLens + exposureEv100 + shotId + cutOccurred + blendWeight)
    opt eval.camera.cutOccurred (New Shot Look)
        Game->>Optics: Select shot OpticalFilterStack (Pro-Mist / ND / Polarizer) & FilmStockState (e.g. KodakVision3_500T)
        Game->>Dir: setLayerOptics(cineSlot, shotOptics)
    end
    Game->>Player: SequencePlayer::applyToCameraDirector(dir, cineSlot, eval.camera)
    Player->>Dir: dir.setLayerPose(cineSlot, camSample.pose, camSample.blendWeight)
    Game->>Dir: dir.update(updateInputs)
    Note over Dir: Priority-blends FollowSpringArm (10) -> CombatLockOn (20) ->\nAimOverShoulder (30) -> Cinematic Custom Layer (120)\nvia blendCameraPose() + blendCinemaRigOptics()
    Game->>Dir: dir.buildGpuOpticsPacket(width, height, sunDir, frameIdx, eval.camera.angularVelocityRadPerSec)
    Dir-->>GPU: CameraOpticsGpuPacket (CoC, breathing, grain, halation, ND/gel matrices)
```

#### Exact Division of Optical Ownership (Verified on Live Disk)

| Optical Parameter | Authored Directly in `CameraTrackKey` (`OSQ1` v3)? | How It Reaches `CameraDirector` & Metal GPU |
|---|---|---|
| **Pose (`positionCm`, `rotation`, `velocity`, `angularVel`)** | **Yes** (`posCm`, `in/outTan`, `PackedQuat64`, `squadTangent`) | `SequencePlayer::applyToCameraDirector()` → `director.setLayerPose(slot, pose, blendWeight)` |
| **Core Cinema Lens (`focalLengthMm`, `sensorWidthMm`, `apertureFStop`, `focusDistanceCm`, `nearPlaneCm`, `farPlaneCm`)** | **Yes** (`CameraTrackKey::setLens` / `lens()`, quantized to 16-bit fixed point + float `focusDistanceCm` + Hermite focal tangents) | Automatically converted inside `CameraDirector::update()` via `slot.pose.lens.toPhysicalLens(baseOptics_.lens)` when `opticsPoolIndex < 0`, OR synced into `shotOptics.lens` when using `setLayerOptics()` |
| **Exposure (`exposureEv100`)** | **Yes** (`int16_t exposure_x1024`, `[-32, +32]` EV at `0.000976` EV precision) | Read `eval.camera.exposureEv100` → pass as exposure override / EV bias to `buildGpuOpticsPacket()` or renderer |
| **Matte-Box Filters (`OpticalFilterStack`: up to `8` `OpticalFilterSlot`s — ND, GradND, Polarizer, Black Pro-Mist / Glimmerglass, Wratten 85B/80A/81EF, IR/UV, Anamorphic Streak, Split Diopter)** | **Via `CameraDirector` Layer Pool** (not a separate binary track in `OSQ1` v3) | Attach per-shot `CinemaCameraRigOptics` via `director.setLayerOptics(cineSlot, shotOptics)` on `eval.camera.shotId` / `cutOccurred` or `SequenceTriggerEvent` cues! (`kMaxOpticalOverrideSlots = 8` pooled slots, `<= 512 B` each, smoothly blended by `blendCinemaRigOptics()`) |
| **Photochemical Film Stock (`FilmStockState`: `KodakVision3_500T`, `250D`, `DoubleX_5222`, `FujiEterna_500T`, `Kodachrome_64`, `Technicolor_3Strip`, `ArriLogC4`, `RedIPP2`, `NeutralLinear`)** | **Via `CameraDirector` Layer Pool** | Set `shotOptics.film = FilmStockState::preset(stockId, blendW)` and call `director.setLayerOptics(cineSlot, shotOptics)` or `director.setFilmStock(...)` |

> **Important Nuance When Combining `setLayerOptics()` With Keyframed `CameraTrackKey::lens()`:** In `CameraDirector::update()` (`CameraDirector.hpp:1323-1332`), if `slot.opticsPoolIndex >= 0` (i.e. `setLayerOptics()` was called for that layer), `CameraDirector` uses `layerOpticsPool_[poolIdx].lens` verbatim instead of reading `slot.pose.lens`! Therefore, whenever you attach custom filters or film stock to a cinematic layer, synchronize the evaluated keyframed lens into your `CinemaCameraRigOptics` before calling `director.setLayerOptics(cineSlot, shotOptics)` each frame:
> `shotOptics.lens = eval.camera.pose.lens.toPhysicalLens(shotOptics.lens);`
> `director.setLayerOptics(cineSlot, shotOptics);`

---

## 5. Unbounded FACS (`0..4095`), Co-Articulated 25-Viseme Lip-Sync, Blink-Masked Gaze & Independent Resting Micro-Timing

`SequencePlayer::evaluateFacialTrack()` (`Sequencer.hpp:2465-2694`) synthesizes four layered facial performances in a deterministic, zero-allocation pass preserving Nell's authored resting performance and independent facial timing:

### 5.1 53 Built-In `FacsChannel` Vocabulary + Custom Channels (`53 .. 4095`)

| Range | Built-In `FacsChannel` Enumerators (`Sequencer.hpp:406-460`) |
|---|---|
| `0 .. 4` | `BrowInnerUp(0)`, `BrowDownLeft(1)`, `BrowDownRight(2)`, `BrowOuterUpLeft(3)`, `BrowOuterUpRight(4)` |
| `5 .. 18` | `EyeBlinkLeft(5)`, `EyeBlinkRight(6)`, `EyeWideLeft(7)`, `EyeWideRight(8)`, `EyeSquintLeft(9)`, `EyeSquintRight(10)`, `EyeLookUpLeft(11)`, `EyeLookUpRight(12)`, `EyeLookDownLeft(13)`, `EyeLookDownRight(14)`, `EyeLookInLeft(15)`, `EyeLookInRight(16)`, `EyeLookOutLeft(17)`, `EyeLookOutRight(18)` |
| `19 .. 23` | `CheekPuff(19)`, `CheekSquintLeft(20)`, `CheekSquintRight(21)`, `NoseSneerLeft(22)`, `NoseSneerRight(23)` |
| `24 .. 27` | `JawOpen(24)`, `JawForward(25)`, `JawLeft(26)`, `JawRight(27)` |
| `28 .. 50` | `MouthClose(28)`, `MouthFunnel(29)`, `MouthPucker(30)`, `MouthLeft(31)`, `MouthRight(32)`, `MouthSmileLeft(33)`, `MouthSmileRight(34)`, `MouthFrownLeft(35)`, `MouthFrownRight(36)`, `MouthDimpleLeft(37)`, `MouthDimpleRight(38)`, `MouthStretchLeft(39)`, `MouthStretchRight(40)`, `MouthRollLower(41)`, `MouthRollUpper(42)`, `MouthShrugLower(43)`, `MouthShrugUpper(44)`, `MouthPressLeft(45)`, `MouthPressRight(46)`, `MouthLowerDownLeft(47)`, `MouthLowerDownRight(48)`, `MouthUpperUpLeft(49)`, `MouthUpperUpRight(50)` |
| `51 .. 52` | `NostrilFlare(51)`, `TongueOut(52)` |
| `53 .. 4095` | Custom artist corrective/wrinkle/micro-blendshape channels authored via `addFacsChannelKey(timeSec, channelIdx, val, ovWeight, smooth)` (stored in the same 8 B `FacsKeyframe` via its 12-bit channel ID!) |

In `finalizeTracks()`, `facsKeys` is stably sorted by `(channel, time60k)` and indexed by `facsSlices[ch] = { offset, count }`. At evaluation time, each non-empty slice runs a single `std::upper_bound` binary search and interpolates `value` + `overrideWeight` via either linear or `cubicSmoothstep(u)` (`k0.smooth()`).

### 5.2 Co-Articulated 25-Viseme Lip-Sync & Bilabial Closure Dominance

`Viseme` (`Sequencer.hpp:462-490`) defines 25 speech shapes (`Silence(0)`, `AA(1)`, `AE(2)`, `AH(3)`, `AO(4)`, `AW(5)`, `AY(6)`, `BMP(7)`, `ChJSh(8)`, `DTN(9)`, `EH(10)`, `ER(11)`, `FV(12)`, `GKNG(13)`, `IH(14)`, `IY(15)`, `L(16)`, `OW(17)`, `OY(18)`, `R(19)`, `SZ(20)`, `TH(21)`, `UH(22)`, `UW(23)`, `W(24)`).

For every viseme key overlapping `[onset - ant, onset + hold + rel]` (defaulting `ant = 55 ms`, `rel = 75 ms` when key stores `0`):
1. **Smooth Envelope:** Cubic smoothstep rise over `[onset - ant, onset]`, flat `1.0` over `[onset, holdEnd]`, smoothstep decay over `[holdEnd, holdEnd + rel]`.
2. **Bilabial & Labiodental Dominance (`Viseme::BMP` and `Viseme::FV`):**
   - Multiplies closure contribution by `cfg.bilabialDominanceBoost` (`1.65×` default) and records `closureDominance = max(closureDominance, env * intensity)`.
   - If `closureDominance > 0.01f`, suppresses all non-closure vowels by:
     $$\text{vowelSuppress} = 1.0 - \operatorname{clamp}(\text{closureDominance} \times 0.72,\; 0.0,\; 0.85)$$
     guaranteeing lips seal crisply on *p/b/m/f/v* instead of mumbling through adjacent open vowels!
3. **Normalization & Projection:** Normalizes weights if `totalWeight > 1.0`, records `dominantViseme`, and runs `detail::projectVisemesToLipFacs()` into lower-face FACS channels (`JawOpen` through `TongueOut`), blending over authored FACS keys via:
   $$w_{\text{out}}[ch] = \operatorname{clamp}\big(w_{\text{auth}}[ch] \cdot m_{\text{auth}} + w_{\text{lip}}[ch] \cdot (1 - 0.5\,m_{\text{auth}}),\; 0,\; 1\big)$$
   and raising `facsAuthoringMask[ch] = max(facsAuthoringMask[ch], speechActivity)`.

### 5.3 Autonomous Resting Micro-Timing (`restingClockSec_`)

Driven strictly by real-time `restingClockSec_` (immune to camera cuts and slow-motion):
- **Breathing Wave:** `breathPhase = fmod(restingClockSec_ * restingBreathHz, 1.0)` (`0.24 Hz` ≈ `4.17 s` breath cycle), `breathWave = 0.5 - 0.5 * cos(2π * breathPhase)` → adds `breathWave * 0.08` to `NostrilFlare` and `breathWave * 0.025` to `JawOpen`.
- **Spontaneous Blink:** Every `restingBlinkIntervalSec` (`3.8 s`), fires a `restingBlinkDurationSec` (`0.16 s`) asymmetric blink (fast 35% close = `56 ms`, gentler 65% open = `104 ms`) into `EyeBlinkLeft` & `EyeBlinkRight`.
- **Non-Destructive Masking:** Every resting channel scales by `restMask = 1.0 - clamp(facsAuthoringMask[ch], 0, 1)`, so artist-keyed blinks (`overrideWeight = 1.0`) or active speech completely override resting micro-motion without fighting it!

### 5.4 Blink-Masked World Eye Gaze & Eyelid Coupling (`GazeKeyframe`)

1. Interpolates `targetWorldPosCm`, `gazeWeight`, `headFollowWeight`, and `blinkMaskStrength` across `gazeKeys` (holding `k0` across `k1.isCutBoundary != 0` so eyes never whip across a scene cut).
2. Computes `maxBlink = max(EyeBlinkLeft, EyeBlinkRight)` (including BOTH authored and spontaneous blinks!) and `blinkMaskFactor = cubicSmoothstepRange(blinkMaskThreshold, 1.0, maxBlink) * blinkMaskStr`.
3. Attenuates gaze cleanly during blinks: `effectiveGazeWeight = gazeW * (1 - blinkMaskFactor)` and `headFollowWeight *= (1 - 0.5 * blinkMaskFactor)` — naturally concealing eye saccades behind blinks.
4. Transforms `targetPos - headWorldPosCm` into head-local space (`simd_act(simd_inverse(headWorldRot), deltaWorld)` where head-local `+X` is forward, `+Y` is left, `+Z` is up), clamps to anatomical eyeball bounds (`maxEyeYawDeg = 35°`, `maxEyePitchUpDeg = 20°`, `maxEyePitchDownDeg = 25°`), drives `EyeLookUp/Down/In/Out` FACS weights, and adds downward-gaze upper eyelid droop `lidDrop = pitchDownNorm * eyelidGazeCoupling` (`0.32`) into `EyeBlinkLeft`/`EyeBlinkRight` via `std::max`.

---

## 6. Multi-Actor Transform/Clip Blending & Circular-Midnight Atmosphere Overrides

### 6.1 Flat Contiguous Multi-Actor Slices (`ActorTrackSlice`, `ActorTransformKey`, `ActorClipSegment`)

`SequenceBuilder::build()` sorts actors by `actorId` and packs every actor's transforms and skeletal animation clips into **two single contiguous flat arrays** (`actorTransformKeys`, `actorClips`) indexed by `20 B` `ActorTrackSlice { actorId, transformOffset, transformCount, clipOffset, clipCount }` — **zero per-actor heap allocations**.
- **Transforms (`ActorTransformKey`, `64 B`):** Segment-isolated across `isCutBoundary`, evaluated via Cubic Hermite position + analytical `velocityCmPerSec` + Shoemake SQUAD quaternion rotation + linear 3-axis scale (`scale_x256`, precision `1/256`, max `255.996×`).
- **Overlapping Clip Blending (`ActorClipSegment`, `44 B`):** Evaluates all segments covering `tick ∈ [startTick, endTick]` (up to `resolvedMaxClipsForActor`):
  - `fadeIn = cubicSmoothstep(localElapsed / blendInSec)`, `fadeOut = cubicSmoothstep((segEnd - timeSec) / blendOutSec)`.
  - `blendWeight = clamp(seg.weight() * fadeIn * fadeOut, 0, 1)`.
  - `clipTimeSec = clipStartSec + localElapsed * playRate` (wrapped modulo `segLen` when `looping != 0`).

### 6.2 Circular-Midnight Atmosphere Overrides (`AtmosphereKeyframe`, `40 B`)

`AtmosphereKeyframe` encodes 11 atmospheric fields plus `overrideWeight` and a 5-bit `domainMask` (`kAtmoMaskTimeOfDay = 1<<0`, `kAtmoMaskSunSky = 1<<1`, `kAtmoMaskFog = 1<<2`, `kAtmoMaskWeather = 1<<3`, `kAtmoMaskWetness = 1<<4`, `kAtmoMaskAll = 0x1F`) into exactly `40` bytes.
- **Shortest-Arc 24-Hour Clock (`lerpHoursShortest24`):** Normalizes `a` and `b` into `[0, 24)`, wraps `delta = wb - wa` into `[-12, +12]`, and wraps the interpolated result back into `[0, 24)`. Transitioning from `23:30` (`23.5`) to `00:30` (`0.5`) crosses midnight (`0.0`) smoothly instead of whipping backwards through `12:00` noon!
- **Bit-Identical Dry World Restoration (`blendAtmosphereWithWorld`):** When `!overrideSample.valid || overrideSample.overrideWeight <= 0.0f || overrideSample.domainMask == 0u`, returns `liveWorld` verbatim (`memcmp == 0`), guaranteeing rain/wetness cutscene overrides **never** leak onto Nell's clothing or gameplay after a cutscene ends!


---

## 7. Exact Once-Per-Crossing `EventBus` Dispatch & `ORRA_SEQUENCER_EVENT_RING_CAPACITY`

### 7.1 `ORRA_SEQUENCER_EVENT_RING_CAPACITY` & Compile-Time Ring Sizing

`Sequencer.hpp:71-74` defines the compile-time default `EventBus` ring buffer capacity for both `SequenceAudioCueEvent` and `SequenceTriggerEvent`:

```cpp
#ifndef ORRA_SEQUENCER_EVENT_RING_CAPACITY
#define ORRA_SEQUENCER_EVENT_RING_CAPACITY 256u
#endif
inline constexpr size_t kDefaultEventRingCapacity = ORRA_SEQUENCER_EVENT_RING_CAPACITY;
```

Three complementary override paths exist for cutscenes with dense bursts (e.g., 80–512+ simultaneous crowd audio/VFX cues in a single frame):
1. **Config-Driven Runtime Ring Capacity (`registerEventChannels(bus, cfg)` / `player.registerEventChannelsForConfig(bus)`):** Preferred path for mirrored JSON overrides (`sequencer_config.json` `event_ring_capacity`, validated power-of-two in `[16, 65536]`). `SequencePlayer::registerEventChannels(bus, cfg, policy)` (and the convenience member `player.registerEventChannelsForConfig(bus, policy)`) registers both `SequenceAudioCueEvent` and `SequenceTriggerEvent` using `cfg.eventRingCapacity`, and `step()` automatically routes publishes through `tryPublishMatchingRing(*bus, cfg_.eventRingCapacity, ...)` when the channel capacity matches `cfg_.eventRingCapacity`!
2. **Compile-Time Project Default (`-DORRA_SEQUENCER_EVENT_RING_CAPACITY=512u`):** Updates `SequenceAudioCueEvent::kRingCapacity`, `SequenceTriggerEvent::kRingCapacity`, and `kDefaultEventRingCapacity` globally across the translation unit.
3. **Per-Call Template Override (`registerEventChannels<RingCapacity>` + `stepWithRingCapacity<RingCapacity>`):** Allows specialized callers to pin an explicit compile-time power-of-two ring capacity (matching `<Cap>` across registration and `stepWithRingCapacity<Cap>()`).

### 7.2 Exact Crossing-Window Semantics & Anti-Double-Fire Bitmasks

During `SequencePlayer::bind(sequence)`, two compact 64-bit word bitmasks (`firedAudioBits_`, `firedTriggerBits_`, sized `(N + 63) >> 6` words with `shrink_to_fit()`) are allocated **once**. On every `stepWithRingCapacity()` call (`Sequencer.hpp:2827-2926`):

1. **Loop Re-Arming:** If `loopedForward` (`PlaybackMode::Loop && loopCount_ > prevLoop`), clears bits strictly for keys with `EventFirePolicy::OncePerForwardCrossing` (`1`); `OncePerRun` (`0`) bits remain permanently set until `reset()`.
2. **Backward / Stationary Guard:** If `!isFirstEval && !loopedForward && currTick <= prevTick`, returns immediately with `0` events fired — guaranteeing zero double-fire on `dt == 0` pause frames or backward scrubs!
3. **Half-Open Crossing Window (`matchesWindow`):**
   - **First eval (`wasFirstEval == true`):** closed `[prevTick, currTick]` so cues placed at exact `t = 0.0` fire on frame 0.
   - **Normal forward step:** half-open `(prevTick, currTick]` — exact once-per-crossing semantics even if a step lands precisely on a cue's tick.
   - **Forward loop wrap (`loopedForward == true`):** `(prevTick, duration] ∪ [0, currTick]`.
   - **Reverse sweep (`reversed_ == true` in `PingPong`):** suppressed completely at `Sequencer.hpp:3280-3288`.
4. **Scrub-Back Re-Arming (`seekTick`):** Calling `seekTick(targetTick)` / `seek(sec)` / `seekFrame(f)` clears `fired*Bits_` ONLY for `OncePerForwardCrossing` keys strictly with `key.time() > currentTick_`. `OncePerRun` keys stay fired; cues at or before `targetTick` stay fired so pausing at `t = 0.50` after `seek(0.50)` fires zero times.
5. **Dispatch Routing (`EventDispatchMode`):**
   - **`EventDispatchMode::Staged` (`0`, default):** Calls `bus->tryPublish<T, RingCapacity>(cue.time().toSimTimeNs(), cfg_.eventSourceDomain, ev, Entity{}, seqIndex)` (`0` heap allocs on pre-registered channels; subscribers receive events after `bus.flush()`).
   - **`EventDispatchMode::Immediate` (`1`):** Calls `bus->publishImmediate<T, RingCapacity>(simNs, cfg_.eventSourceDomain, ev)`.

---

## 8. `OSQ1` v3 Binary Format (ARM64 4-Way CRC32) & Strict RFC 8259 JSON Serialization

### 8.1 `OSQ1` v3 Binary Container Wire Format (`Sequencer.hpp:1869-2035`)

`serializeSequenceBinary(const SequenceAsset&)` writes a single zero-padding flat byte stream with **zero nested chunk framing overhead**, guarded by an ARM64 hardware-accelerated 4-way CRC32 (`engine::core::fastCrc32`):

```text
+=======================================================================+
| Section 0 : SequenceBinaryHeader (EXACTLY 104 bytes, offset 0x00..67) |
|   magic = 0x3151534F ("OSQ1" LE) | version = 3 | totalBytes | crc32   |
+-----------------------------------------------------------------------+
| Section 1 : UTF-8 sequence name (hdr.nameBytes bytes, un-null-term)   |
+-----------------------------------------------------------------------+
| Section 2 : TimeDilationKey[timeDilationCount]       ( 8 B each)      |
| Section 3 : CameraTrackKey[cameraKeyCount]           (88 B each)      |
| Section 4 : FacsKeyframe[facsKeyCount]               ( 8 B each)      |
| Section 5 : VisemeKeyframe[visemeKeyCount]           (12 B each)      |
| Section 6 : GazeKeyframe[gazeKeyCount]               (24 B each)      |
| Section 7 : AtmosphereKeyframe[atmosphereKeyCount]   (40 B each)      |
| Section 8 : AudioCueKey[audioCueCount]               (40 B each)      |
| Section 9 : EventTriggerKey[eventTriggerCount]       (32 B each)      |
| Section 10: ActorTrackSlice[actorSliceCount]         (20 B each)      |
| Section 11: ActorTransformKey[actorTransformCount]   (64 B each)      |
| Section 12: ActorClipSegment[actorClipCount]         (44 B each)      |
+=======================================================================+
```

#### Zero-Copy Split-Combine Checksum Verification (`deserializeSequenceBinary`)

To validate the CRC32 on an immutable `std::span<const uint8_t>` **without copying or mutating the input buffer**, `deserializeSequenceBinary()` computes:
1. `cHead = checksumUpdate(0, blob.data(), offsetof(crc32))` (`12` bytes: `magic`, `version`, `totalBytes`)
2. `cZero = checksumUpdate(cHead, &kZero, 4)` (treats the 4-byte `crc32` field as `0x00000000`)
3. `cTail = fastCrc32Update(0, blob.data() + 16, blob.size() - 16)` (hardware 4-way ARM64 CRC32 over header tail + all track payloads)
4. `computedCrc = fastCrc32Combine(cZero, cTail, tailBytes)`

Any validation failure returns an exact `SequencerError`:
- `TruncatedBuffer` (`3`): `blob.size() < 104`, `hdr.totalBytes != blob.size()`, or any section overruns `blob.size()`.
- `BadMagic` (`1`): `hdr.magic != 0x3151534F`.
- `UnsupportedVersion` (`2`): `hdr.version != 3`.
- `CorruptChecksum` (`4`): `computedCrc != hdr.crc32`.
- `InvalidTrackData` (`5`): trailing unread bytes (`cursor != blob.size()`) OR any `ActorTrackSlice` has `transformOffset + transformCount > actorTransformKeys.size()` or `clipOffset + clipCount > actorClips.size()`.

On success, `deserializeSequenceBinary()` calls `seq.finalizeTracks()` (rebuilding `facsSlices`, shot-isolated Bessel tangents, and SQUAD tangents + `shrink_to_fit()`) and returns `fx::Result<SequenceAsset, SequencerError>::success(...)`.

### 8.2 Strict RFC 8259 JSON Serialization (`serializeSequenceJson` / `deserializeSequenceJson`)

`serializeSequenceJson()` / `deserializeSequenceJson()` (`Sequencer.hpp:2037-2169`) provide human-readable authoring/diff interchange validated by `ConfigReader::finishStrict()` (`schema_version == 1`):
- **Header Keys:** `schema_version`, `sequence_id`, `name`, `fps_num`, `fps_den`, `duration_ticks`, `playback_mode`, `blend_in_sec`, `blend_out_sec`, `handoff_spring_omega`.
- **Track Arrays Serialized in JSON:**
  1. `camera_keys[]`: `tick`, `shot_id`, `interp`, `cut`, `pos[3]`, `rot[4]`, `focal_mm` (`[8, 400]`), `fstop` (`[0.7, 32]`), `focus_cm` (`[1, 1e7]`), `exposure` (`[-20, 20]`).
  2. `viseme_keys[]`: `tick`, `viseme` (`[0, 24]`), `intensity`, `hold_sec` (`[0, 6.5]`), `anticipation_sec` (`[0, 2]`), `release_sec` (`[0, 2]`).
  3. `event_triggers[]`: `tick`, `event_id`, `category_id`, `actor_id`, `policy` (`[0, 1]`), `p0`, `p1`, `p2`, `flags`.
- **Critical Format Boundary (Audit Note):** JSON serialization intentionally exports **only** header metadata + `camera_keys` + `viseme_keys` + `event_triggers` (it does *not* serialize `facsKeys`, `gazeKeys`, `atmosphereKeys`, `timeDilationKeys`, `audioCues`, `actorSlices`, `actorTransformKeys`, `actorClips`, `blendInMode`, or `blendOutMode`, nor custom `sensorWidthMm`/`nearPlaneCm`/`farPlaneCm` inside `camera_keys`). **Always use `OSQ1` v3 binary (`serializeSequenceBinary` / `deserializeSequenceBinary`) for lossless 10-track asset storage and runtime loading!**

---

## 9. Exact ARM64 LP64 Byte-Offset Layouts & 8 B `FacsKeyframe` Bit Map

All offsets below are verified directly against live ARM64 LP64 `static_assert`s and compiler `sizeof()`/`offsetof()` probes.

### 9.1 8-Byte `FacsKeyframe` Exact Bit/Byte Map (`static_assert(sizeof == 8)`)

```text
FacsKeyframe (8 bytes, align 4 — supports 4,096 FACS channels 0..4095!)
Byte 0..3 (uint32_t time60k): Compact timestamp at 60,000 ticks/sec (19.88 hr max)
Byte 4..7 (uint32_t packedPayload):
+-------------------------------+-------------------+-----+-----------------------+
| Bits 31 .................. 20 | Bits 19 ...... 13 | 12  | Bits 11 ........... 0 |
|   value12 (12 bits: 0..4095)  | overrideWeight7   | sm  | channelId12 (0..4095) |
|   val = value12 / 4095.0f     | (7 bits: 0..127)  | 1b  | 0..52 = FacsChannel   |
|   max err < 0.000122 (<0.013%)| ov = ov7 / 127.0f | lin/| 53..4095 = custom     |
|                               |                   | sm  | artist blendshapes    |
+-------------------------------+-------------------+-----+-----------------------+
Bit mask extraction:
  channel()        = (packedPayload & 0x0FFFu)              // 12-bit channel ID
  smooth()         = ((packedPayload >> 12u) & 1u) != 0u    // 0=Linear, 1=CubicSmoothstep
  overrideWeight() = ((packedPayload >> 13u) & 0x7Fu) / 127.0f
  value()          = ((packedPayload >> 20u) & 0xFFFu) / 4095.0f
```

### 9.2 `OSQ1` v3 `SequenceBinaryHeader` (`104 B`, `offsetof` Verified)

```text
SequenceBinaryHeader (104 bytes, align 8)
+-------+-------+-------+-------+-------+-------+-------+-------+
|0x00..0x03: u32 magic ("OSQ1") | 0x04..0x07: u32 version (3)   |
|0x08..0x0B: u32 totalBytes     | 0x0C..0x0F: u32 crc32 (ARM64) |
|0x10..0x13: u32 sequenceId     | 0x14..0x17: u32 nameBytes     |
|0x18..0x1B: u32 fpsNum         | 0x1C..0x1F: u32 fpsDen        |
|0x20..0x27: int64_t durationTicks (24,000,000 ticks/sec)       |
|0x28: playMode | 0x29: inMode  | 0x2A: outMode | 0x2B: pad0    |
|0x2C..0x2F: float blendInDurationSec                           |
|0x30..0x33: float blendOutDurationSec                          |
|0x34..0x37: float handoffSpringOmega                           |
|0x38..0x3B: u32 timeDilationCnt| 0x3C..0x3F: u32 cameraKeyCnt  |
|0x40..0x43: u32 facsKeyCnt     | 0x44..0x47: u32 visemeKeyCnt  |
|0x48..0x4B: u32 gazeKeyCnt     | 0x4C..0x4F: u32 atmosphereCnt |
|0x50..0x53: u32 audioCueCnt    | 0x54..0x57: u32 eventTrigCnt  |
|0x58..0x5B: u32 actorSliceCnt  | 0x5C..0x5F: u32 actorXformCnt |
|0x60..0x63: u32 actorClipCnt   | 0x64..0x67: tail align pad    |
+-------+-------+-------+-------+-------+-------+-------+-------+
```

### 9.3 Complete Flat Keyframe & EventBus POD Byte Maps (All 12 `static_assert` Structs)

```text
PackedQuat64 (8 B, smallest-three 20-bit unit quat, < 0.0003 deg max err across all SO(3))
|0x00..0x03: u32 lo | 0x04..0x07: u32 hi (bits 0..1: largestIdx; bits 2..21/22..41/42..61: 3x s20 in [-524287,+524287])|

TimeDilationKey (8 B)
|0x00..0x03: u32 time60k | 0x04..0x05: u16 scale_x1024 | 0x06: smooth | 0x07: pad|

VisemeKeyframe (12 B)
|0x00..0x03: u32 time60k | 0x04: viseme | 0x05: intU8 | 0x06..0x07: hold0.1ms|
|0x08..0x09: ant0.1ms    | 0x0A..0x0B: rel0.1ms                              |

ActorTrackSlice (20 B)
|0x00..0x03: actorId | 0x04..0x07: xformOff | 0x08..0x0B: xformCnt | 0x0C..0x0F: clipOff | 0x10..0x13: clipCnt|

GazeKeyframe (24 B)
|0x00..0x03: u32 time60k | 0x04..0x0F: float targetWorldPosCm[3] (12 B)      |
|0x10..0x11: gazeW_u16   | 0x12..0x13: headFollow_u16 | 0x14: blinkU8 | 0x15: cut | 0x16..17: pad|

EventTriggerKey (32 B)
|0x00..0x07: int64_t timeTicks (exact 24M/s)                                 |
|0x08..0x0B: u32 eventId | 0x0C..0x0F: float param0                          |
|0x10..0x13: float param1| 0x14..0x17: float param2                          |
|0x18..0x19: u16 catId   | 0x1A..0x1B: u16 actorId | 0x1C..0x1D: flags | 0x1E: policy | 0x1F: pad|

AtmosphereKeyframe (40 B)
|0x00..0x03: u32 time60k | 0x04..0x05: tod_x1024 | 0x06..0x07: sunInt_x1024  |
|0x08..0x0D: u16 sunColor_x4096[3] | 0x0E..0x13: u16 skyMood_x4096[3]        |
|0x14..0x15: fogDens_x4096 | 0x16..0x17: fogFall_x4096 | 0x18..0x19: rainU16 |
|0x1A..0x1B: stormU16    | 0x1C..0x1D: wind_x256 | 0x1E..0x1F: cloudU16      |
|0x20..0x21: wetU16      | 0x22..0x23: ovW_u16   | 0x24: domainMask | 0x25..27: pad|

AudioCueKey (40 B)
|0x00..0x07: int64_t timeTicks (exact 24M/s)                                 |
|0x08..0x0F: uint64_t audioAssetHash                                         |
|0x10..0x1B: float worldPosCm[3] (12 B)                                      |
|0x1C..0x1F: u32 cueId   | 0x20..0x21: u16 actorId | 0x22..0x23: vol_x4096   |
|0x24..0x25: pitch_x4096 | 0x26: spatialU8 | 0x27: firePolicy                |

ActorClipSegment (44 B)
|0x00..0x0F: engine::core::Uuid clipUuid (16 B)                              |
|0x10..0x13: startTick60k| 0x14..0x17: endTick60k | 0x18..0x1B: u32 clipId   |
|0x1C..0x1F: float clipStartSec                                              |
|0x20..0x21: rate_x1024  | 0x22..0x23: blendInMs  | 0x24..0x25: blendOutMs   |
|0x26..0x27: weightU16   | 0x28: looping | 0x29..0x2B: pad[3]                |

ActorTransformKey (64 B = 1/2 Apple M5 Max cache line!)
|0x00..0x03: u32 time60k | 0x04..0x0F: float posCm[3] (12 B)                 |
|0x10..0x1B: float inTanCmPerSec[3] (12 B)                                   |
|0x1C..0x27: float outTanCmPerSec[3] (12 B)                                  |
|0x28..0x2F: PackedQuat64 rotation (8 B)                                     |
|0x30..0x37: PackedQuat64 squadTangent (8 B)                                 |
|0x38..0x3D: u16 scale_x256[3] (6 B) | 0x3E: isCutBoundary | 0x3F: pad       |

CameraTrackKey (88 B vs UE 5.9 416 B + ~25 KiB UObjects!)
|0x00..0x07: int64_t timeTicks (exact 24M/s)                                 |
|0x08..0x13: float posCm[3] (12 B)                                           |
|0x14..0x1F: float inTanCmPerSec[3] (12 B)                                   |
|0x20..0x2B: float outTanCmPerSec[3] (12 B)                                  |
|0x2C..0x33: PackedQuat64 rotation (8 B)                                     |
|0x34..0x3B: PackedQuat64 squadTangent (8 B)                                 |
|0x3C..0x3F: float focusDistanceCm                                           |
|0x40..0x43: float focalInTanMmPerSec  | 0x44..0x47: float focalOutTanMmPerS |
|0x48..0x49: focalLen_x64| 0x4A..0x4B: sensorW_x256 | 0x4C..0x4D: fstop_x1024|
|0x4E..0x4F: expEv_x1024 | 0x50..0x51: nearCm_x64   | 0x52..0x53: far10m     |
|0x54..0x55: u16 shotId  | 0x56: interpMode         | 0x57: isCutBoundary    |

EventBus POD Ring Payloads (kRingCapacity = ORRA_SEQUENCER_EVENT_RING_CAPACITY = 256):
SequenceAudioCueEvent (56 B, align 8):
|0x00..0x03: seqId | 0x04..0x07: cueId | 0x08..0x0F: u64 audioAssetHash      |
|0x10..0x13: actorId | 0x14..0x17: pad | 0x18..0x1F: int64_t sequenceTick    |
|0x20..0x23: volume | 0x24..0x27: pitch | 0x28..0x2B: spatialBlend           |
|0x2C..0x37: float worldPosCm[3] (12 B)                                      |

SequenceTriggerEvent (40 B, align 8):
|0x00..0x03: seqId | 0x04..0x07: eventId | 0x08..0x0B: catId | 0x0C..0x0F: actorId|
|0x10..0x17: int64_t sequenceTick                                            |
|0x18..0x1B: param0 | 0x1C..0x1F: param1 | 0x20..0x23: param2 | 0x24..0x27: flags|

EventBus Lock-Free Ring Footprint (Default 256-Slot Rings):
  Audio ring  : 256 x (EventEnvelope header + 56 B SequenceAudioCueEvent)  ~ 24 KiB
  Trigger ring: 256 x (EventEnvelope header + 40 B SequenceTriggerEvent)   ~ 20 KiB
```

---

## 10. Unbounded Config-Driven Scaling & `SequencePlayer::prepare()` Zero-Alloc Contract

In `Sequencer.hpp`, **all four historical compile-time ceilings have been eliminated** and replaced by config-driven initial reserves plus optional upper caps (`0` = unbounded!):

| Dimension | Default Reserve (`initial_*` / `default_*`) | Default Max Cap (`max_*`) | Hard ABI Ceiling | Resolution Rule (`Sequencer.hpp:2401-2428`) |
|---|---:|---:|---:|---|
| **FACS Channels** | `64` (`default_facs_channels`) | `0` (**unbounded**) | `4,096` (12-bit `FacsKeyframe`) | `min(max(53, defaultFacs, seq.facsChannelCount()), maxFacs ? max(53, maxFacs) : 4096)` |
| **Simultaneous Actors** | `32` (`initial_sequence_actors`) | `0` (**unbounded**) | `1,048,576` (config cap) | `maxActors ? min(seqActors, maxActors) : seqActors` |
| **Active Clips / Actor** | `4` (`initial_active_clips_per_actor`) | `0` (**unbounded**) | `65,536` (config cap) | `maxClips ? min(sliceClips, maxClips) : sliceClips` |
| **Fired Events / Step** | `32` (`initial_events_per_step`) | `0` (**unbounded**) | `1,048,576` (config cap) | `maxEvents ? maxEvents : UINT32_MAX`; reserves `max(init, min(trackCount, cap))` |

### 10.1 The Two-Step Zero-Allocation Initialization Contract

1. **Bind once at cutscene load:** `player.bind(asset);` — sizes `firedAudioBits_` and `firedTriggerBits_` once and shrinks to fit.
2. **Prepare once before frame 0:** `player.prepare(eval);` (alias `player.prepareEvaluation(eval)`) — invokes `ensureEvaluationPrepared(eval)` (`Sequencer.hpp:2430-2463`), pre-sizing `eval.facial.facsWeights`, `eval.facial.facsAuthoringMask`, `eval.actors`, every `eval.actors[a].activeClips`, `eval.firedAudioCues`, and `eval.firedTriggers` to the **exact worst-case capacity required by `asset` + `cfg`**.
3. **Steady-State Loop:** Every subsequent `seek()`, `seekTick()`, `seekFrame()`, `evaluate()`, and `step()` / `stepWithRingCapacity()` reuses existing vector capacities (`resetPreservingCapacity()`, `.clear()`, `.push_back()` within reserved capacity), executing with **strictly `0` heap allocations** — proven in `CinematicsPartitionTest::testSequencerConfigLimitsAndZeroAllocScale` at **256 FACS channels, 200 actors, 16 concurrent clips, and 80 simultaneous events in a single 50 ms step**!

---

## 11. Complete API Reference Catalog

### 11.1 Architectural Class Diagram (`classDiagram`)

```mermaid
classDiagram
    class SequenceBuilder {
        +setFrameRate(FrameRate) SequenceBuilder&
        +setDurationSeconds(double) SequenceBuilder&
        +setPlaybackMode(PlaybackMode) SequenceBuilder&
        +setBlendIn(float, HandoffBlendMode) SequenceBuilder&
        +setBlendOut(float, HandoffBlendMode) SequenceBuilder&
        +addTimeDilationKey(double, float, bool) SequenceBuilder&
        +addCameraLookAt(...) SequenceBuilder&
        +addCameraCut(...) SequenceBuilder&
        +addCameraHermiteKey(...) SequenceBuilder&
        +addFacsKey(double, FacsChannel, float, float, bool) SequenceBuilder&
        +addFacsChannelKey(double, uint32_t, float, float, bool) SequenceBuilder&
        +addViseme(...) SequenceBuilder&
        +addGazeKey(...) SequenceBuilder&
        +addAtmosphereKey(...) SequenceBuilder&
        +addAudioCue(...) SequenceBuilder&
        +addEventTrigger(...) SequenceBuilder&
        +addActorTransformKey(...) SequenceBuilder&
        +addActorClip(...) SequenceBuilder&
        +build() SequenceAsset
    }
    class SequenceAsset {
        +uint32_t sequenceId
        +FrameRate frameRate
        +SequenceTick duration
        +vector~CameraTrackKey~ cameraKeys
        +vector~FacsKeyframe~ facsKeys
        +vector~FacsChannelSlice~ facsSlices
        +vector~VisemeKeyframe~ visemeKeys
        +vector~GazeKeyframe~ gazeKeys
        +vector~AtmosphereKeyframe~ atmosphereKeys
        +vector~AudioCueKey~ audioCues
        +vector~EventTriggerKey~ eventTriggers
        +vector~ActorTrackSlice~ actorSlices
        +vector~ActorTransformKey~ actorTransformKeys
        +vector~ActorClipSegment~ actorClips
        +finalizeTracks() void
        +memoryFootprintBytes() size_t
        +averageBytesPerKeyframe() double
    }
    class SequencePlayer {
        +registerEventChannels(EventBus&, OverflowPolicy)$ void
        +bind(const SequenceAsset&) void
        +prepare(SequenceEvaluation&) void
        +reset() void
        +playWithBlendIn(const LiveCameraInput&, float, bool) void
        +playImmediate(bool) void
        +beginBlendOut(float) void
        +seek(double) void
        +seekTick(SequenceTick) void
        +seekFrame(int64_t, FrameRate) void
        +evaluate(SequenceEvaluation&, const LiveCameraInput*, ...) void
        +step(double, SequenceEvaluation&, EventBus*, ...) void
        +stepWithRingCapacity(double, SequenceEvaluation&, EventBus*, ...) void
        +applyToCameraDirector(CameraDirector&, uint32_t, CameraEvalSample)$ void
        +instanceMemoryBytes() size_t
    }
    class SequenceEvaluation {
        +CameraEvalSample camera
        +FacialEvalSample facial
        +AtmosphereEvalSample atmosphere
        +vector~ActorEvalSample~ actors
        +vector~SequenceAudioCueEvent~ firedAudioCues
        +vector~SequenceTriggerEvent~ firedTriggers
        +prepare(uint32_t, uint32_t, uint32_t, uint32_t) void
        +findActor(uint32_t actorId) const ActorEvalSample*
    }
    class CameraDirector {
        +addCustomLayer(int32_t, BlendTransitionMode, float) uint32_t
        +setLayerPose(uint32_t, CameraPose, float) void
        +setLayerOptics(uint32_t, CinemaCameraRigOptics) bool
        +update(UpdateInputs) CameraPose
        +buildGpuOpticsPacket(...) CameraOpticsGpuPacket
    }

    SequenceBuilder ..> SequenceAsset : "builds & cooks"
    SequencePlayer --> SequenceAsset : "borrows immutable"
    SequencePlayer --> SequenceEvaluation : "writes 0-alloc frame"
    SequencePlayer ..> CameraDirector : "applyToCameraDirector()"
```

### 11.2 Free Functions & Enumerations Reference

| Symbol | Exact Signature / Values | Notes |
|---|---|---|
| `SequencerError` (`uint8_t`) | `None(0)`, `BadMagic(1)`, `UnsupportedVersion(2)`, `TruncatedBuffer(3)`, `CorruptChecksum(4)`, `InvalidTrackData(5)`, `JsonParseError(6)`, `UnboundSequence(7)` | Returned by binary/JSON deserializers |
| `PlaybackMode` (`uint8_t`) | `Once(0)`, `Loop(1)`, `PingPong(2)`, `HoldEnd(3)` | Controls `foldRawTick()` |
| `CameraInterpMode` (`uint8_t`) | `CatmullRom(0)`, `CubicHermite(1)`, `Linear(2)`, `HardCut(3)` | Stored per `CameraTrackKey` |
| `HandoffBlendMode` (`uint8_t`) | `QuinticC2(0)`, `InertialSpringC1(1)` | `BlendingOut` always evaluates `QuinticC2` (`Sequencer.hpp:2964`) |
| `HandoffPhase` (`uint8_t`) | `Inactive(0)`, `BlendingIn(1)`, `CutsceneFull(2)`, `BlendingOut(3)` | Queryable via `player.handoffPhase()` & `eval.camera.handoffPhase` |
| `EventFirePolicy` (`uint8_t`) | `OncePerRun(0)`, `OncePerForwardCrossing(1)` | Stored per `AudioCueKey` / `EventTriggerKey` |
| `EventDispatchMode` (`uint8_t`) | `Staged(0)`, `Immediate(1)` | Passed to `step()` / `stepWithRingCapacity()` |
| `blendAtmosphereWithWorld(liveWorld, overrideSample)` | `inline AtmosphereState (...) noexcept` | Bit-exact `liveWorld` identity when `overrideWeight <= 0` |
| `serializeSequenceBinary(const SequenceAsset&)` | `std::vector<uint8_t>` | Writes `OSQ1` v3 + ARM64 4-way CRC32 |
| `deserializeSequenceBinary(std::span<const uint8_t>)` | `fx::Result<SequenceAsset, SequencerError>` | Verifies magic, version `3`, size, CRC32, slice bounds, calls `finalizeTracks()` |
| `serializeSequenceJson(const SequenceAsset&)` | `std::string` | Emits RFC 8259 JSON (`camera_keys`, `viseme_keys`, `event_triggers`) |
| `deserializeSequenceJson(std::string_view)` | `fx::Result<SequenceAsset, SequencerError>` | Strict `ConfigReader::finishStrict()` parse + `finalizeTracks()` |

---

## 12. Mirrored Strict JSON Configuration Reference (`sequencer_config.json`)

Loaded via `SequencerConfig::loadDefaultConfig(registry)` (engine config path `"Cinematics/Sequencer"`, file `Engine/Config/Cinematics/sequencer_config.json`). Validated strictly via `ConfigReader::finishStrict()` with cross-field invariants: `min_time_dilation <= max_time_dilation`, non-zero `max_facs_channels >= 53`, and `event_ring_capacity` must be an exact power of two!

| JSON Key | Default | Exact Validation Range (`Sequencer.hpp:350-391`) | C++ Field & Semantics |
|---|---:|---|---|
| `schema_version` | `1` | Must equal `1` | Strict schema version |
| `default_fps_num` | `60` | `[1, 120000]` | `defaultFpsNum` |
| `default_fps_den` | `1` | `[1, 10000]` | `defaultFpsDen` |
| `default_blend_in_sec` | `0.65` | `[0.0, 30.0]` | `defaultBlendInSec` |
| `default_blend_out_sec` | `0.75` | `[0.0, 30.0]` | `defaultBlendOutSec` |
| `default_handoff_spring_omega` | `11.0` | `[0.5, 100.0]` | `defaultHandoffSpringOmega` (rad/s) |
| `min_time_dilation` | `0.05` | `[0.001, 1.0]` (`<= max`) | `minTimeDilation` |
| `max_time_dilation` | `4.0` | `[1.0, 32.0]` (`>= min`) | `maxTimeDilation` |
| `default_viseme_anticipation_sec` | `0.055` | `[0.005, 0.5]` | `defaultVisemeAnticipationSec` |
| `default_viseme_release_sec` | `0.075` | `[0.005, 0.5]` | `defaultVisemeReleaseSec` |
| `bilabial_dominance_boost` | `1.65` | `[0.5, 4.0]` | `bilabialDominanceBoost` (`BMP` / `FV` boost) |
| `max_eye_yaw_deg` | `35.0` | `[5.0, 60.0]` | `maxEyeYawDeg` |
| `max_eye_pitch_up_deg` | `20.0` | `[5.0, 45.0]` | `maxEyePitchUpDeg` |
| `max_eye_pitch_down_deg` | `25.0` | `[5.0, 45.0]` | `maxEyePitchDownDeg` |
| `blink_mask_threshold` | `0.35` | `[0.05, 0.95]` | `blinkMaskThreshold` |
| `eyelid_gaze_coupling` | `0.32` | `[0.0, 1.0]` | `eyelidGazeCoupling` |
| `resting_blink_interval_sec` | `3.8` | `[0.5, 20.0]` | `restingBlinkIntervalSec` |
| `resting_blink_duration_sec` | `0.16` | `[0.05, 1.0]` | `restingBlinkDurationSec` |
| `resting_breath_hz` | `0.24` | `[0.05, 2.0]` | `restingBreathHz` |
| `default_facs_channels` | `64` | `[53, 4096]` | `defaultFacsChannels` |
| `max_facs_channels` | `0` | `0` (unbounded) OR `[53, 4096]` | `maxFacsChannels` |
| `initial_sequence_actors` | `32` | `[1, 65536]` | `initialSequenceActors` |
| `max_sequence_actors` | `0` | `[0, 1048576]` (`0` = unbounded) | `maxSequenceActors` |
| `initial_active_clips_per_actor` | `4` | `[1, 1024]` | `initialActiveClipsPerActor` |
| `max_active_clips_per_actor` | `0` | `[0, 65536]` (`0` = unbounded) | `maxActiveClipsPerActor` |
| `initial_events_per_step` | `32` | `[1, 65536]` | `initialEventsPerStep` |
| `max_events_per_step` | `0` | `[0, 1048576]` (`0` = unbounded) | `maxEventsPerStep` |
| `event_ring_capacity` | `256` | `[16, 65536]`, **power of two** | `eventRingCapacity` |
| `event_source_domain` | `9` | `[0, 63]` | `eventSourceDomain` (`DomainId`) |


---

## 13. Worked Timebase, Viseme Projection, Cut Isolation & Quantization Precision Tables

### 13.1 Exact Rational Frame-to-Tick Conversion Table (`kTicksPerSecond = 24,000,000`)

| `FrameRate` Preset | Rational Ratio | Exact Ticks / Frame | Compact `60k` Ticks / Frame | Exact `SimTimeNs` / Frame |
|---|---|---:|---:|---:|
| `FrameRate::fps24()` | `24 / 1` | `1,000,000` (exact) | `2,500` (exact) | `41,666,666` (`24` f = `1,000,000,000 ns`) |
| `FrameRate::fps23_976()` | `24000 / 1001` | **`1,001,000`** (exact!) | `2,502.5` (rounds on compact tracks) | `41,708,333` (`24,000` f = `1,001 s` exact) |
| `FrameRate::fps30()` | `30 / 1` | `800,000` (exact) | `2,000` (exact) | `33,333,333` (`30` f = `1,000,000,000 ns`) |
| `FrameRate::fps60()` | `60 / 1` | `400,000` (exact) | `1,000` (exact) | `16,666,666` (`60` f = `1,000,000,000 ns`) |
| `FrameRate::fps59_94()` | `60000 / 1001` | **`400,400`** (exact!) | `1,001` (exact!) | `16,683,333` |
| `FrameRate::sim120Hz()` | `120 / 1` | `200,000` (exact) | `500` (exact) | `8,333,333` (`120` f = `1,000,000,000 ns`) |

### 13.2 Exact `projectVisemesToLipFacs()` Linear Weight Matrix (`Sequencer.hpp:1167-1221`)

Every non-zero speech frame projects the 25 normalized viseme weights into 14 lower-face FACS channels (`std::clamp(..., 0, 1)`):

| Target `FacsChannel` | Exact Formula in `detail::projectVisemesToLipFacs()` |
|---|---|
| `JawOpen` (`24`) | `0.78*AA + 0.56*AE + 0.62*AH + 0.66*AO + 0.64*AW + 0.52*AY + 0.44*EH + 0.34*ER + 0.36*GKNG + 0.28*IH + 0.22*IY + 0.30*L + 0.48*OW + 0.52*OY + 0.26*R + 0.22*DTN + 0.16*SZ + 0.24*TH + 0.34*UH + 0.24*UW - 0.85*BMP - 0.45*FV` |
| `MouthClose` (`28`) | `0.95*BMP + 0.42*FV` |
| `MouthPressLeft/Right` (`45`/`46`) | `0.85*BMP` |
| `MouthRollLower` (`41`) | `0.82*FV + 0.20*BMP` |
| `MouthFunnel` (`29`) | `0.65*AO + 0.78*OW + 0.72*ChJSh + 0.46*R + 0.42*ER` |
| `MouthPucker` (`30`) | `0.88*UW + 0.92*W + 0.55*OY + 0.42*OW` |
| `MouthStretchLeft/Right` (`39`/`40`) | `0.74*IY + 0.45*AE + 0.35*EH + 0.42*SZ + 0.38*IH` |
| `MouthUpperUpLeft/Right` (`49`/`50`) | `0.36*FV + 0.25*SZ + 0.22*AE` |
| `MouthLowerDownLeft/Right` (`47`/`48`) | `0.42*AA + 0.32*AH + 0.24*TH` |
| `TongueOut` (`52`) | `0.55*TH + 0.28*L` |

### 13.3 Complete Keyframe Quantization Precision & Range Audit Table

| Struct & Field | Storage Format | Physical Range | Quantization Step | Max Absolute Error |
|---|---|---|---|---|
| `PackedQuat64` | 3× signed 20-bit + 2-bit `largestIdx` (64-bit) | Full $SO(3)$ unit sphere | `0.7071 / 524287 ≈ 1.35e-6` | **`< 0.0003°`** (`0°` at identity) |
| `FacsKeyframe::value()` | 12-bit unsigned (`0..4095`) | `[0.0, 1.0]` | `1 / 4095 = 0.000244` | **`0.000122`** (`< 0.013%`) |
| `FacsKeyframe::overrideWeight()` | 7-bit unsigned (`0..127`) | `[0.0, 1.0]` | `1 / 127 = 0.00787` | `0.00394` |
| `TimeDilationKey::scale()` | `uint16_t` (`×1024`) | `[0.0, 63.999×]` | `1 / 1024 = 0.000977×` | `0.000488×` |
| `CameraTrackKey::focalLength_x64` | `uint16_t` (`×64`) | `[0.0, 1023.98 mm]` | `0.015625 mm` | `0.0078 mm` |
| `CameraTrackKey::sensorWidth_x256` | `uint16_t` (`×256`) | `[0.0, 255.996 mm]` | `0.003906 mm` | `0.00195 mm` |
| `CameraTrackKey::aperture_x1024` | `uint16_t` (`×1024`) | `[0.0, f/63.999]` | `0.000977` f-stop | `0.000488` f-stop |
| `CameraTrackKey::exposure_x1024` | `int16_t` (`×1024`) | `[-32.0, +31.999 EV]` | `0.000977 EV` | `0.000488 EV` |
| `CameraTrackKey::nearCm_x64` / `far10m` | `uint16_t` (`×64`) / `uint16_t` (`×1000 cm`) | `[0, 1024 cm]` / `[0, 655.35 km]` | `0.0156 cm` / `10 m` | `0.0078 cm` / `5 m` |
| `VisemeKeyframe::hold/ant/rel` | `uint16_t` (`0.1 ms` units) | `[0.0, 6.5535 s]` | `0.0001 s` (`100 µs`) | `50 µs` |
| `AtmosphereKeyframe::timeOfDay_x1024` | `uint16_t` (`×1024`) | `[0.0, 24.0 h)` | `3.5156 s` | `1.76 s` |
| `AtmosphereKeyframe::sunColor/skyMood/fog` | `uint16_t` (`×4096`) | `[0.0, 15.999]` (HDR tint!) | `0.000244` | `0.000122` |
| `AudioCueKey::volume_x4096` / `pitch_x4096` | `uint16_t` (`×4096`) | `[0, 16×]` / `[0.1, 4.0×]` | `0.000244` | `0.000122` |
| `ActorTransformKey::scale_x256[3]` | 3× `uint16_t` (`×256`) | `[0.0, 255.996×]` | `0.003906×` | `0.00195×` |
| `ActorClipSegment::blendInMs/OutMs` | `uint16_t` (`1 ms` units) | `[0.0, 65.535 s]` | `1 ms` | `0.5 ms` |

---

## 14. Production C++20 Engineering Recipes

### 14.1 Recipe 1: Multi-Actor Dialogue Cutscene With `CameraDirector` Lens + Pro-Mist Diffusion + Kodak 500T Per-Shot Optics

```cpp
#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Cinematics/Sequencer.hpp"

using namespace engine::cinematics;
using namespace engine::camera;

struct ShotLookPreset {
    uint32_t shotId = 0u;
    CinemaCameraRigOptics optics{};
};

void playYardDialogueCutscene( engine::core::ConfigRegistry& cfgReg,
                               CameraDirector& director,
                               engine::events::EventBus& bus,
                               const AtmosphereState& liveWorldAtmo,
                               const LiveCameraInput& liveGameCam,
                               const engine::core::Uuid& clipListenUuid,
                               const engine::core::Uuid& clipSpeakUuid ) {
    const SequencerConfig cfg = *SequencerConfig::loadDefaultConfig( cfgReg ).value();
    SequencePlayer::registerEventChannels( bus );

    // 1. Author 2-actor cutscene with wide establishing Shot 0 -> hard-cut close-up Shot 1
    CameraLens wideLens{ 28.0f, 36.0f, 2.8f, 340.0f, 2.0f, 100000.0f };
    CameraLens closeLens{ 65.0f, 36.0f, 1.8f, 145.0f, 2.0f, 100000.0f };

    AtmosphereState blueHour{};
    blueHour.timeOfDayHours = 23.75f;
    blueHour.fogDensity = 0.018f;
    blueHour.rainIntensity = 0.0f; // Keep Yard dry unless explicitly authored!
    blueHour.wetness = 0.0f;

    SequenceAsset seq =
        SequenceBuilder( 3001u, "YardDialogue_Nell_Watcher" )
            .setFrameRate( FrameRate::fps24() )
            .setDurationSeconds( 8.0 )
            .setPlaybackMode( PlaybackMode::Once )
            .setBlendIn( 0.65f, HandoffBlendMode::InertialSpringC1 )
            .setBlendOut( 0.75f, HandoffBlendMode::QuinticC2 )
            .setHandoffSpringOmega( cfg.defaultHandoffSpringOmega )
            // Shot 0: establishing push (0.0 -> 3.9s)
            .addCameraLookAt( 0.0, { -260.f, -150.f, 170.f }, { 0.f, 0.f, 152.f }, wideLens, 0.f, 0.0f, 0u )
            .addCameraLookAt( 3.9, { -180.f, -95.f, 162.f },  { 0.f, 0.f, 155.f }, wideLens, 0.f, 0.2f, 0u )
            // Shot 1: hard cut to 65 mm f/1.8 portrait close-up on Nell (4.0 -> 8.0s)
            .addCameraCut(    4.0, { -85.f, 24.f, 159.f },    { 0.f, 0.f, 158.f }, /*shotId=*/1u, closeLens, 0.f, 0.35f )
            .addCameraLookAt( 8.0, { -78.f, 18.f, 159.f },    { 0.f, 0.f, 158.f }, closeLens, 0.f, 0.35f, 1u )
            // Facial performance: authored brow & speech co-articulation; resting blinks stay active during pauses
            .addFacsKey( 4.10, FacsChannel::BrowInnerUp, 0.42f, 1.0f )
            .addViseme( 4.25, Viseme::BMP, 1.00f, 0.05f )
            .addViseme( 4.34, Viseme::AA,  0.90f, 0.14f )
            .addViseme( 4.55, Viseme::UW,  0.85f, 0.12f )
            .addGazeKey( 4.00, { -85.f, 24.f, 159.f }, 1.0f, 0.35f, 0.90f, /*cut=*/true )
            // Two synchronized actors (Actor 1 = Nell, Actor 2 = Companion)
            .addActorTransformKey( 1u, 0.0, { 0.f, 0.f, 0.f }, simd_quaternion( 0.f, 0.f, 0.f, 1.f ) )
            .addActorTransformKey( 1u, 8.0, { 35.f, 0.f, 0.f }, simd_quaternion( 0.f, 0.f, 0.f, 1.f ) )
            .addActorClip( 1u, 10u, clipListenUuid, 0.0, 4.3, 0.f, 1.f, 0.25f, 0.35f, 1.f, true )
            .addActorClip( 1u, 11u, clipSpeakUuid,  3.95, 8.0, 0.f, 1.f, 0.35f, 0.25f, 1.f, false )
            .addActorTransformKey( 2u, 0.0, { 140.f, 20.f, 0.f }, simd_quaternion( kSeqPi, simd_float3{ 0, 0, 1 } ) )
            // Atmosphere fades out cleanly to 0.0 at t=8.0 -> exact liveWorldAtmo restoration
            .addAtmosphereKey( 0.0, blueHour, 0.0f, kAtmoMaskTimeOfDay | kAtmoMaskFog )
            .addAtmosphereKey( 1.0, blueHour, 0.85f, kAtmoMaskTimeOfDay | kAtmoMaskFog )
            .addAtmosphereKey( 7.0, blueHour, 0.85f, kAtmoMaskTimeOfDay | kAtmoMaskFog )
            .addAtmosphereKey( 8.0, blueHour, 0.0f, kAtmoMaskTimeOfDay | kAtmoMaskFog )
            // Audio dialogue cue + gameplay trigger
            .addAudioCue( 4.20, 9001u, 0xFACE1001ull, 1u, 1.0f, 1.0f, { 0.f, 0.f, 158.f } )
            .addEventTrigger( 7.25, 4200u, 1u, 1u, 1.f, 0.f, 0.f, 0u, EventFirePolicy::OncePerRun )
            .build();

    // 2. Define per-shot CinemaCameraRigOptics (matte-box filters + photochemical film stocks)
    CinemaCameraRigOptics shot0Optics{};
    shot0Optics.film = FilmStockState::preset( FilmStockId::KodakVision3_250D, 0.85f );
    shot0Optics.filters.push( OpticalFilterSlot::makeNeutralDensity( 0.3f ) );

    CinemaCameraRigOptics shot1Optics{};
    shot1Optics.film = FilmStockState::preset( FilmStockId::KodakVision3_500T, 0.90f );
    shot1Optics.filters.push( OpticalFilterSlot::makeDiffusion( DiffusionPreset::BlackProMist_1_4, 1.0f ) );

    const uint32_t cineLayer = director.addCustomLayer( 120, BlendTransitionMode::CubicSmoothstep, 20.0f );

    // 3. Bind & prepare ONCE before playback loop -> strictly 0 steady-state heap allocations!
    SequencePlayer player( cfg );
    player.bind( seq );
    SequenceEvaluation eval{};
    player.prepare( eval );
    player.playWithBlendIn( liveGameCam, -1.0f, /*autoBlendOut=*/true );

    const double dtSec = 1.0 / 60.0;
    uint32_t frameIdx = 0u;
    while ( player.isPlaying() ) {
        player.step( dtSec, eval, &bus, &liveGameCam, EventDispatchMode::Staged );

        // Couple CameraTrackKey lens into active shot's matte-box filter & film-stock optics!
        CinemaCameraRigOptics activeOptics = ( eval.camera.shotId == 1u ) ? shot1Optics : shot0Optics;
        activeOptics.lens = eval.camera.pose.lens.toPhysicalLens( activeOptics.lens );
        director.setLayerOptics( cineLayer, activeOptics );
        SequencePlayer::applyToCameraDirector( director, cineLayer, eval.camera );

        CameraDirector::UpdateInputs camIn{};
        camIn.dtSec = static_cast<float>( dtSec );
        (void)director.update( camIn );
        const auto gpuOptics = director.buildGpuOpticsPacket(
            1920u, 1080u, { 0.4f, 0.3f, 0.866f }, frameIdx++,
            eval.camera.angularVelocityRadPerSec, eval.camera.exposureEv100 );
        const AtmosphereState finalAtmo = blendAtmosphereWithWorld( liveWorldAtmo, eval.atmosphere );
        (void)gpuOptics;
        (void)finalAtmo;
    }
}
```

### 14.2 Recipe 2: Massive Crowd / High-Channel FACS Cutscene (`256` FACS, `200` Actors, `512`-Slot Ring, `OSQ1` v3)

```cpp
#include "Engine/Cinematics/Sequencer.hpp"

using namespace engine::cinematics;

void runHighScaleCutsceneFromBinary( std::span<const uint8_t> osq1Bytes,
                                     const SequencerConfig& cfg,
                                     engine::events::EventBus& bus ) {
    constexpr size_t kHighRingCap = 512u; // Must match registerEventChannels & stepWithRingCapacity!
    SequencePlayer::registerEventChannels<kHighRingCap>( bus );

    auto loaded = deserializeSequenceBinary( osq1Bytes );
    if ( !loaded )
        return; // Handle SequencerError::CorruptChecksum / UnsupportedVersion / BadMagic cleanly

    const SequenceAsset& asset = loaded.value();
    SequencePlayer player( cfg );
    player.bind( asset );
    player.playImmediate( false );

    SequenceEvalFrame eval{};
    player.prepare( eval ); // Pre-reserves 256 FACS, 200 actors, 16 clips/actor, 80+ events/step ONCE!

    // Steady-state loop: 0 allocations across all 256 FACS channels & 200 actors!
    for ( uint32_t f = 0u; f < 240u && player.isPlaying(); ++f ) {
        player.stepWithRingCapacity<kHighRingCap>( 1.0 / 60.0, eval, &bus, nullptr,
                                                   EventDispatchMode::Staged );
    }
}
```

### 14.3 Recipe 3: Bit-Exact 24 fps / 60 fps Offline Film Capture Scrubber

```cpp
// Guarantees frame `f` produces BIT-IDENTICAL camera, FACS, viseme, gaze & actor output
// whether scrubbed randomly, rendered in reverse, or stepped forward at 24 fps or 60 fps!
void evaluateDeterministicFilmFrame( SequencePlayer& player, SequenceEvaluation& eval,
                                     int64_t frameIndex, FrameRate captureRate,
                                     simd_float3 headPosCm, simd_quatf headRot ) noexcept {
    player.seekFrame( frameIndex, captureRate );
    player.setRestingClockSeconds( static_cast<double>( frameIndex ) * captureRate.frameDurationSec() );
    player.evaluate( eval, nullptr, headPosCm, headRot );
}
```

---

## 15. Apple M5 Max Roofline, Throughput & UE 5.9 `ULevelSequence` Memory Scorecard

### 15.1 M5 Max Evaluation Latency & Compact Storage Charts (`xychart-beta`)

```mermaid
xychart-beta
    title "Bytes per Keyframe & 60s Cutscene Asset RAM vs UE 5.9 (Lower is Better)"
    x-axis ["FacsKey (Orra)", "Avg Key (Orra)", "CameraKey (Orra)", "Avg Key (UE 5.9)", "CameraKey (UE 5.9)"]
    y-axis "Bytes per Keyframe (OrraMetal 12.15 B avg vs UE 5.9 ~220-416 B)" 0 --> 440
    bar [8.0, 12.15, 88.0, 220.0, 416.0]
```

```mermaid
xychart-beta
    title "60-Second AAA Dialogue Cutscene Total Resident RAM (KiB — 15x to 25x Smaller Than UE 5.9)"
    x-axis ["Orra Player (0.32 KiB)", "Orra Asset (14.83 KiB)", "Orra Total (15.15 KiB)", "UE Player (~150 KiB)", "UE Asset (~320 KiB)"]
    y-axis "Resident Memory (KiB)" 0 --> 350
    bar [0.32, 14.83, 15.15, 150.0, 320.0]
```

### 15.2 Complete Performance & Memory Scorecard (Live M5 Max Measurements vs. UE 5.9)

| Metric | OrraMetal (`Sequencer.hpp`) | UE 5.9 `ULevelSequence` Equivalent | Advantage | Alloc Guard |
|---|---:|---:|---:|---|
| **`FacsKeyframe` (12-bit ch `0..4095`, 12-bit val, 7-bit mask)** | **`8 B`** (`static_assert == 8`) | `~32–48 B` (`FMovieSceneFloatValue` + UObject track) | **`4–6×` smaller** | `0` |
| **`CameraTrackKey` (exact 24M tick, Hermite, SQUAD, `CameraLens`, EV)** | **`88 B`** (`static_assert == 88`) | `~416 B` across 13 channels + `~25 KiB` UObject tracks | **`4.7×` / `>25×` smaller** | `0` |
| **Average Bytes / Keyframe (60 s 1,184-key AAA Dialogue)** | **`12.15 B/keyframe`** (live measured!) | `~220–340 B/keyframe` (incl. UObject/template overhead) | **`18–28×` smaller** | `0` |
| **60 s AAA Dialogue Shared Asset (`SequenceAsset`, 1,184 keys)** | **`14.83 KiB`** (live measured!) | `~250–400 KiB` (`ULevelSequence` + `UMovieScene`) | **`17–27×` smaller** | `0` (`shrink_to_fit`) |
| **Per-Playback Player Instance (`SequencePlayer`)** | **`328 B`** (`320 B` struct + `8 B` bitmasks) | `~150+ KiB` (`ULevelSequencePlayer` + eval template) | **`> 450×` smaller** | `0` after `bind()` |
| **Full Multi-Track Evaluation (`step` + `evaluate`, M5 Max)** | **`444.6 ns/eval`** baseline / **`612.8 ns/eval`** live (`1.63 M evals/s`) | `~12,000–35,000 ns/eval` (UObject graph eval) | **`20–57×` faster** | **`0` allocs** |
| **Seamless C1/C2 Handoff Integration Error @ 60 fps** | **`0.028 cm`** pos err, `73.6 cm/s` vel step, `1.04 mm` focal step | Variable / manual blend curves | Smooth $C^1/C^2$ | `0` allocs |
| **High-Scale Stress (`256` FACS, `200` Actors, `16` Clips, `80` Events)** | **`0` steady-state heap allocs** after `prepare()` | Dynamic GC allocations & frame spikes | Unbounded & `0`-alloc | **`0` allocs** |

---

## 16. Concurrency Contract, Discrepancies, Edge-Case Nuances & Troubleshooting Playbook

### 16.1 Threading & Mutation Rules

- **`SequenceAsset`:** Strictly immutable after `SequenceBuilder::build()` / `deserializeSequenceBinary()` / `deserializeSequenceJson()`. Unlimited `SequencePlayer` instances on parallel threads may bind and evaluate the same `const SequenceAsset&` concurrently with zero locks.
- **`SequencePlayer` & `SequenceEvaluation`:** One player owns its mutable cursor, handoff state, and `fired*Bits_`. Call `step()` on the owning gameplay/cinematic thread (or on disjoint players in parallel). `evaluate()` is `const noexcept` (safe concurrently if callers pass distinct pre-prepared `SequenceEvaluation` buffers!).
- **`EventBus`:** When using `EventDispatchMode::Staged` across parallel cutscene players, ensure `EventBus::registerEventChannels` ran before parallel steps and call `bus.flush()` at the frame synchronization point.

### 16.2 Live Codebase Audit & Discrepancy Register

1. **Throughput Measurement Delta (`444.6 ns/eval` vs. Live `612.8 ns/eval`):** The original fixed-array `SequenceEvaluation` baseline achieved `444.6 ns/eval` on M5 Max. After Limit-Eliminator converted `SequenceEvaluation` (`facsWeights`, `facsAuthoringMask`, `actors`, `activeClips`, `firedAudioCues`, `firedTriggers`) to unbounded config-driven `std::vector`s with `ensureEvaluationPrepared()` guards, live `CinematicsPartitionTest` Test 7 measures **`612.8 ns/eval`** (`1.63 M evals/s`) with **`0` heap allocations** and **`12.15 B/keyframe`** (`14.83 KiB` asset + `328 B` player).
2. **`CameraDirector` Filter & Film-Stock Coupling Scope:** `CameraTrackKey` in `OSQ1` v3 stores full `CameraLens` (`focalLengthMm`, `sensorWidthMm`, `apertureFStop`, `focusDistanceCm`, `nearPlaneCm`, `farPlaneCm`) and `exposureEv100`, pushed directly into `CameraDirector` via `SequencePlayer::applyToCameraDirector()`. Matte-box filters (`OpticalFilterStack`) and film stocks (`FilmStockState`) are **not** separate binary keyframe tracks inside `Sequencer.hpp`; couple them per shot via `CameraDirector::setLayerOptics(cineSlot, shotOptics)` (synchronizing `shotOptics.lens = eval.camera.pose.lens.toPhysicalLens(...)` so keyframed focal pulls aren't masked!).
3. **JSON vs. `OSQ1` v3 Track Scope:** `serializeSequenceJson()` / `deserializeSequenceJson()` round-trips only header metadata, `camera_keys`, `viseme_keys`, and `event_triggers`. Use `OSQ1` v3 binary (`serializeSequenceBinary` / `deserializeSequenceBinary`) for all 10 tracks (`FACS`, `Gaze`, `Atmosphere`, `TimeDilation`, `AudioCues`, `ActorTransforms`, `ActorClips`).
4. **`BlendingOut` Always Uses `QuinticC2`:** Even if `setBlendOut(dur, HandoffBlendMode::InertialSpringC1)` is specified, `blendCameraHandoff()` (`Sequencer.hpp:2964`) evaluates `QuinticC2` whenever `handoffPhase_ == HandoffPhase::BlendingOut` (guaranteeing exact finite-time convergence back to the live gameplay camera!).

### 16.3 Troubleshooting Playbook

| Symptom | Root Cause | Diagnostic Check | Production Fix |
|---|---|---|---|
| Heap allocations detected inside `ZeroAllocScope` during `step()` or `evaluate()` | Forgot to call `player.prepare(eval)` once after `player.bind(asset)`, OR passed a freshly constructed `SequenceEvaluation{}` each frame | Check `eval.actors.capacity()` and `eval.facial.facsWeights.size()` before loop | Allocate one reusable `SequenceEvaluation eval;` and call `player.prepare(eval)` once after `player.bind(asset)` |
| `EventBus` never delivers `SequenceAudioCueEvent` / `SequenceTriggerEvent` | Forgot `SequencePlayer::registerEventChannels(bus, cfg)` / `player.registerEventChannelsForConfig(bus)`, `RingCapacity` mismatch between register & `stepWithRingCapacity`, or forgot `bus.flush()` for `EventDispatchMode::Staged` | Check `eval.firedAudioCueCount` vs `bus.drain(cursor).size()` | Call `player.registerEventChannelsForConfig(bus)` (or `SequencePlayer::registerEventChannels(bus, cfg)`) once at startup so channels honor `cfg_.eventRingCapacity`, and call `bus.flush()` |
| Camera keyframed focal pull stops working after adding a Black Pro-Mist filter or Film Stock | `director.setLayerOptics(slot, opt)` sets `opticsPoolIndex >= 0`, causing `CameraDirector::update()` to read `opt.lens` instead of `slot.pose.lens` | Inspect `director.currentLens().focalLengthMm` vs `eval.camera.pose.lens.focalLengthMm` | Copy `opt.lens = eval.camera.pose.lens.toPhysicalLens(opt.lens)` before calling `director.setLayerOptics(slot, opt)` each frame |
| Camera interpolates through a wall between Shot 0 and Shot 1 | Missing `isCutBoundary = true` (or `addCameraCut()`) on the first keyframe of Shot 1 | Check `cameraKeys[i].isCutBoundary` and `eval.camera.cutOccurred` | Use `SequenceBuilder::addCameraCut()` (or set `isCutBoundary = true` / `CameraInterpMode::HardCut`) on shot boundaries |
| Rain or wetness persists on Nell after a flashback cutscene ends | Final `AtmosphereKeyframe` left `overrideWeight > 0` or `blendAtmosphereWithWorld()` was skipped | Inspect `eval.atmosphere.overrideWeight` at `t == duration` | Key `overrideWeight = 0.0f` at the end of the atmosphere track so `blendAtmosphereWithWorld()` returns `liveWorld` bit-for-bit |
| `deserializeSequenceBinary()` returns `SequencerError::UnsupportedVersion` or `CorruptChecksum` | Loading a pre-v3 blob (`version != 3`) or corrupted byte stream | Inspect `hdr.version` and `hdr.totalBytes` vs `blob.size()` | Re-cook asset via `serializeSequenceBinary()` (`OSQ1` v3) and verify binary transfer integrity |
| `SequencerConfig::fromConfig()` rejects `sequencer_config.json` with `RangeViolation` | `event_ring_capacity` is not a power of two (e.g. `300`), `min_time_dilation > max_time_dilation`, or non-zero `max_facs_channels < 53` | Read `ConfigError::field` and `message` | Ensure `event_ring_capacity` is a power of two in `[16, 65536]` and non-zero `max_facs_channels >= 53` |
| Cutscene skips custom FACS channels `>= 64` or truncates actors at `32` | External `sequencer_config.json` set a non-zero `max_facs_channels` / `max_sequence_actors` cap below the asset's channel/actor count | Check `cfg.maxFacsChannels` and `cfg.maxSequenceActors` | Set `max_facs_channels: 0`, `max_sequence_actors: 0`, `max_active_clips_per_actor: 0`, `max_events_per_step: 0` for unbounded scaling |

---

## 17. Automated Verification & Regression Matrix (`tests/CinematicsPartitionTest.cpp`)

All Sequencer tests compile cleanly with `-std=c++20 -O3 -Wall -Wextra -Werror` and **pass 100% live on Apple M5 Max**:

| Test Function | Verified Subsystems & Invariants | Live Measured Result |
|---|---|---|
| **Test 1** (`testMirroredConfigs`) | Loads `Cinematics/Sequencer` (`sequencer_config.json`); verifies `60/1` fps, `0.65`/`0.75 s` blend, `64/0` FACS, `32/0` actors, `4/0` clips, `32/0` events, `256` ring; rejects unknown key & `schema_version == 99` | **PASS** |
| **Test 2** (`testSequencerTimebaseAndScrubbing`) | Exact `24/60/120/23.976` tick math (`1,001,000` ticks/frame NTSC, `1e9 ns` exact); random-order 24 fps & 60 fps scrubbing bitwise identical (`memcmp == 0`) to forward stepping; hard-cut shot isolation (`Shot 0 +X` → `Shot 1 -X`, zero wall-clip); 0.25× slow-mo midpoint integration; `Loop` & `PingPong` folding | **PASS** |
| **Test 3** (`testSeamlessCameraHandoff`) | `QuinticC2` + `InertialSpringC1` gameplay ↔ cutscene ↔ gameplay handoff into `CameraDirector::addCustomLayer(120)`; exact pose/vel/FOV match at $t = 0$ and end; `maxPosErr = 0.028 cm`, `maxVelJump = 73.6 cm/s`, `maxFovJump = 1.04 mm` | **PASS** |
| **Test 4** (`testFacialLipSyncGazeAndResting`) | Authored FACS (`BrowInnerUp`, blinks), viseme anticipation (`AA`), bilabial `BMP` vowel suppression (`MouthClose > 0.65`), `UW` `MouthPucker`, `+30°` gaze accuracy (`< 0.03 rad`), blink-masked gaze (`< 0.10` during blink), independent `restingClockSec_` blink & breath | **PASS** |
| **Test 5** (`testAtmosphereOverrideBlendOut`) | Circular midnight `23.5 h → 0.5 h` hits `~0.0 h` (never noon!); `overrideWeight == 0.0` restores `liveDryWorld` bit-for-bit (`memcmp == 0`, zero stuck wetness) | **PASS** |
| **Test 6** (`testExactOncePerCrossingEvents`) | `EventBus` `OncePerRun` vs `OncePerForwardCrossing`: fires once on forward pass, `0` on stationary `dt == 0`, `0` on backward scrub; forward replay skips `OncePerRun` (`== 1`) and cleanly re-fires `OncePerForwardCrossing` | **PASS** |
| **Test 7** (`testSequencerActorsSerializationAndZeroAllocBench`) | Overlapping actor clip cross-fade; `OSQ1` v3 binary round-trip + negative controls (`CorruptChecksum`, `BadMagic`, `TruncatedBuffer`); strict JSON round-trip + invalid JSON rejection; `10,000` iter bench: **`612.8 ns/eval`** (`1.63 M evals/s`, **`0` allocs**), **`12.15 B/keyframe`**, **`14.83 KiB`** asset (`1,184` keys) + **`328 B`** player | **PASS (`0 allocs`)** |
| **Test 9** (`testSequencerConfigLimitsAndZeroAllocScale`) | Unbounded stress test: **`256` FACS channels**, **`200` actors**, **`16` concurrent clips/actor**, **`80` AudioCues + `80` EventTriggers in 1 step**; `OSQ1` v3 binary round-trip; `prepare(eval)` + `ZeroAllocScope` = **`0` allocs**; external JSON cap overrides (`128/64/8/48/512`) & non-power-of-two ring (`300`) `RangeViolation` rejection | **PASS (`0 allocs`)** |


---

## 18. Complete `SequenceBuilder` Fluent Method & Parameter Reference

`SequenceBuilder` (`Sequencer.hpp:1594-1864`) accumulates unsorted timeline data and compiles it via `build()` into a flat, zero-slack, `shrink_to_fit()` `SequenceAsset` with shot-isolated tangents, SQUAD intermediates, and sorted `facsSlices`. Every setter returns `SequenceBuilder&` for fluent chaining.

| Builder Method | Exact Signature & Defaults (`Sequencer.hpp:1615-1864`) | Quantization / Clamping Behavior |
|---|---|---|
| `SequenceBuilder(id, name)` | `explicit SequenceBuilder(uint32_t sequenceId, std::string name = {})` | Initializes asset ID & UTF-8 name |
| `setId` / `setName` | `setId(uint32_t)` / `setName(std::string)` | Updates `asset_.sequenceId` / `asset_.name` |
| `setFrameRate` | `setFrameRate(FrameRate rate)` | Sets exact rational timebase (`fps24`, `fps23_976`, `fps30`, `fps60`, `fps59_94`, `sim120Hz`) |
| `setDurationSeconds` | `setDurationSeconds(double seconds)` | `SequenceTick::fromSeconds(max(seconds, 0.0))` (auto-bumped by `finalizeTracks()` if any key exceeds it) |
| `setDurationFrames` | `setDurationFrames(int64_t frames)` | `SequenceTick::fromFrame(max(frames, 0), asset_.frameRate)` |
| `setPlaybackMode` | `setPlaybackMode(PlaybackMode mode)` | `Once(0)`, `Loop(1)`, `PingPong(2)`, `HoldEnd(3)` |
| `setBlendIn` | `setBlendIn(float durationSec, HandoffBlendMode mode = QuinticC2)` | Clamps `durationSec >= 0`; sets `blendInMode` (`QuinticC2` or `InertialSpringC1`) |
| `setBlendOut` | `setBlendOut(float durationSec, HandoffBlendMode mode = QuinticC2)` | Clamps `durationSec >= 0`; sets `blendOutMode` *(note: runtime `BlendingOut` evaluates `QuinticC2`)* |
| `setHandoffSpringOmega` | `setHandoffSpringOmega(float omega)` | Clamps `omega >= 0.5f` rad/s |
| `addTimeDilationKey` | `addTimeDilationKey(double timeSec, float scale, bool smooth = true)` | Packs `TimeDilationKey` (`8 B`, `scale_x1024`) |
| `addCameraKey` | `addCameraKey(double timeSec, simd_float3 posCm, simd_quatf rot, CameraLens lens = {}, float exposureEv100 = 0, uint32_t shotId = 0, CameraInterpMode mode = CatmullRom, bool isCutBoundary = false)` | Packs `CameraTrackKey` (`88 B`, exact 24M tick, `PackedQuat64`, quantized `CameraLens` & EV) |
| `addCameraHermiteKey` | `addCameraHermiteKey(double timeSec, simd_float3 posCm, simd_float3 inTan, simd_float3 outTan, simd_quatf rot, CameraLens lens = {}, float exposureEv100 = 0, uint32_t shotId = 0, bool isCutBoundary = false)` | Forces `CameraInterpMode::CubicHermite`; explicit `in/outTanCmPerSec` preserved verbatim by `finalizeTracks()` |
| `addCameraLookAt` | `addCameraLookAt(double timeSec, simd_float3 eyeCm, simd_float3 targetCm, CameraLens lens = {}, float rollRad = 0, float exposureEv100 = 0, uint32_t shotId = 0, CameraInterpMode mode = CatmullRom, bool isCutBoundary = false)` | Computes `CameraPose::lookRotation(eyeCm, targetCm, rollRad)` and delegates to `addCameraKey()` |
| `addCameraCut` | `addCameraCut(double timeSec, simd_float3 eyeCm, simd_float3 targetCm, uint32_t newShotId, CameraLens lens = {}, float rollRad = 0, float exposureEv100 = 0)` | Calls `addCameraLookAt(..., newShotId, CatmullRom, /*isCutBoundary=*/true)` — isolates shot tangents & SQUAD |
| `addFacsKey` | `addFacsKey(double timeSec, FacsChannel ch, float value, float overrideWeight = 1.0f, bool smooth = true)` | Built-in channels `0..52`; delegates to `addFacsChannelKey()` |
| `addFacsChannelKey` | `addFacsChannelKey(double timeSec, uint32_t chIdx, float value, float overrideWeight = 1.0f, bool smooth = true)` | Silently ignores `chIdx >= 4096`; packs `8 B` `FacsKeyframe` (`12`-bit ch, `12`-bit val, `7`-bit ovW, `1`-bit smooth) |
| `addViseme` | `addViseme(double timeSec, Viseme viseme, float intensity = 1.0f, float holdSec = 0.045f, float anticipationSec = 0.0f, float releaseSec = 0.0f)` | Packs `12 B` `VisemeKeyframe` (`0.1 ms` units; `0` ant/rel uses config defaults `55 ms` / `75 ms`) |
| `addGazeKey` | `addGazeKey(double timeSec, simd_float3 targetWorldPosCm, float gazeWeight = 1.0f, float headFollowWeight = 0.35f, float blinkMaskStrength = 0.90f, bool isCutBoundary = false)` | Packs `24 B` `GazeKeyframe` |
| `addAtmosphereKey` | `addAtmosphereKey(double timeSec, const AtmosphereState& state, float overrideWeight = 1.0f, uint32_t domainMask = kAtmoMaskAll)` | Wraps `timeOfDayHours` into `[0, 24)`; packs `40 B` `AtmosphereKeyframe` |
| `addAudioCue` | `addAudioCue(double timeSec, uint32_t cueId, uint64_t audioAssetHash, uint32_t actorId = 0, float volume = 1, float pitch = 1, simd_float3 worldPosCm = {0,0,0}, float spatialBlend = 1, EventFirePolicy policy = OncePerForwardCrossing)` | Clamps `pitch` to `[0.1, 4.0]`; packs `40 B` `AudioCueKey` at exact 24M tick |
| `addEventTrigger` | `addEventTrigger(double timeSec, uint32_t eventId, uint32_t categoryId = 0, uint32_t actorId = 0, float p0 = 0, float p1 = 0, float p2 = 0, uint32_t flags = 0, EventFirePolicy policy = OncePerRun)` | Packs `32 B` `EventTriggerKey` at exact 24M tick |
| `addActorTransformKey` | `addActorTransformKey(uint32_t actorId, double timeSec, simd_float3 posCm, simd_quatf rot, simd_float3 scale = {1,1,1}, bool isCutBoundary = false)` | Appends `64 B` `ActorTransformKey` into actor's staging bucket |
| `addActorClip` | `addActorClip(uint32_t actorId, uint32_t clipId, Uuid clipUuid, double startSec, double endSec, float clipStartSec = 0, float playRate = 1, float blendInSec = 0.15f, float blendOutSec = 0.15f, float weight = 1, bool looping = false)` | Clamps `endSec >= startSec`; appends `44 B` `ActorClipSegment` |
| `build()` | `[[nodiscard]] SequenceAsset build()` | Sorts actors by `actorId`, flattens `actorSlices`/`actorTransformKeys`/`actorClips`, calls `finalizeTracks()` + `shrink_to_fit()` |

---

## 19. Complete Evaluation Output POD Contract (`SequenceEvaluation` Family)

All live ARM64 LP64 struct sizes below were verified directly via compiler `sizeof()` probe:

| Output Struct | Live `sizeof` (ARM64) | Exact Fields & Reset Semantics (`Sequencer.hpp:881-1022`) |
|---|---:|---|
| **`CameraEvalSample`** | **`128 B`** | `CameraPose pose` (pos + rot + `CameraLens`), `simd_float3 velocityCmPerSec`, `simd_float3 angularVelocityRadPerSec`, `float focalLengthVelMmPerSec`, `float exposureEv100`, `uint32_t shotId`, `float blendWeight`, `HandoffPhase handoffPhase`, `bool valid`, `bool cutOccurred` |
| **`FacialEvalSample`** | `176 B` inline + `8 * facsCount` B | `vector<float> facsWeights`, `vector<float> facsAuthoringMask`, `array<float, 25> visemeWeights`, `simd_float3 gazeTargetWorldCm`, `float eyeYawRad`, `float eyePitchRad`, `float effectiveGazeWeight`, `float headFollowWeight`, `float blinkMaskFactor`, `float restingBreathPhase`, `float restingBlinkWeight`, `Viseme dominantViseme`, `bool valid`. `resetPreservingCapacity(n)` zeroes weights without freeing capacity! |
| **`AtmosphereEvalSample`** | **`96 B`** | `AtmosphereState state`, `float overrideWeight`, `uint32_t domainMask`, `bool valid` |
| **`ActiveClipEval`** | **`28 B`** | `Uuid clipUuid` (`16 B`), `uint32_t clipId`, `float clipTimeSec`, `float blendWeight` |
| **`ActorEvalSample`** | **`112 B`** inline + `28 * clipCap` B | `uint32_t actorId`, `simd_float3 positionCm`, `simd_quatf rotation`, `simd_float3 scale`, `simd_float3 velocityCmPerSec`, `vector<ActiveClipEval> activeClips`, `uint32_t activeClipCount`, `bool cutOccurred`. `resetPreservingCapacity()` calls `activeClips.clear()` (keeps reserved capacity!) |
| **`SequenceEvaluation`** (`SequenceEvalFrame`) | Header + pre-reserved vectors | `sequenceId`, `sequenceTick`, `sequenceTimeSec`, `frameIndex`, `timeDilation`, `loopCount`, `finished`, `reversedDirection`, `camera`, `facial`, `atmosphere`, `actors` (`actorCount`), `firedAudioCues` (`firedAudioCueCount`), `firedTriggers` (`firedTriggerCount`). Lookup helper: `findActor(uint32_t actorId)` scans `0 .. actorCount - 1` in $O(A)$ with zero allocations |

---

## 20. Strict RFC 8259 JSON Schema Reference, Annotated Example & `OSQ1` v3 Coverage Matrix

### 20.1 `deserializeSequenceJson()` Exact Strict Validation Contract (`Sequencer.hpp:2097-2169`)

| JSON Path | Type | Exact Allowed Range | Maps To |
|---|---|---|---|
| `schema_version` | `uint` | Must equal `1` | Schema gate |
| `sequence_id` | `uint` | `[0, UINT32_MAX]` | `SequenceAsset::sequenceId` |
| `name` | `string` | `allowEmpty = true` | `SequenceAsset::name` |
| `fps_num` / `fps_den` | `uint` / `uint` | `[1, 120000]` / `[1, 10000]` | `SequenceAsset::frameRate` |
| `duration_ticks` | `int64` | `[0, INT64_MAX / 4]` | `SequenceAsset::duration` |
| `playback_mode` | `uint` | `[0, 3]` (`Once..HoldEnd`) | `SequenceAsset::playbackMode` |
| `blend_in_sec` / `blend_out_sec` | `float` | `[0.0, 30.0]` | `blendInDurationSec` / `blendOutDurationSec` |
| `handoff_spring_omega` | `float` | `[0.5, 100.0]` | `handoffSpringOmega` |
| `camera_keys[].tick` | `int64` | `[0, INT64_MAX / 4]` | `CameraTrackKey::timeTicks` |
| `camera_keys[].shot_id` | `uint` | `[0, 65535]` | `CameraTrackKey::shotId` |
| `camera_keys[].interp` | `uint` | `[0, 3]` (`CatmullRom..HardCut`) | `CameraTrackKey::interpMode` |
| `camera_keys[].cut` | `bool` | Required boolean | `CameraTrackKey::isCutBoundary` |
| `camera_keys[].pos` / `rot` | `float[3]` / `float[4]` | `[-1e8, 1e8]` / `[-2, 2]` (packed to `PackedQuat64`) | `posCm` / `rotation` |
| `camera_keys[].focal_mm` / `fstop` / `focus_cm` / `exposure` | `float` | `[8, 400]` / `[0.7, 32]` / `[1, 1e7]` / `[-20, 20]` | `CameraLens` & `exposure_x1024` |
| `viseme_keys[].tick` / `viseme` | `int64` / `uint` | `[0, INT64_MAX/4]` / `[0, 24]` | `VisemeKeyframe` |
| `viseme_keys[].intensity` / `hold_sec` / `anticipation_sec` / `release_sec` | `float` | `[0, 1]` / `[0, 6.5]` / `[0, 2]` / `[0, 2]` | `VisemeKeyframe` |
| `event_triggers[].tick` / `event_id` / `category_id` / `actor_id` / `policy` | int/uint | `[0, INT64_MAX/4]`, `[0, U32_MAX]`, `[0, 65535]`, `[0, 65535]`, `[0, 1]` | `EventTriggerKey` |
| `event_triggers[].p0` / `p1` / `p2` / `flags` | `float` / `uint` | `[-1e9, 1e9]` / `[0, 65535]` | `EventTriggerKey` |

### 20.2 Annotated Valid JSON Interchange Example

```json
{
  "schema_version": 1,
  "sequence_id": 42,
  "name": "HarborOpeningShot",
  "fps_num": 24,
  "fps_den": 1,
  "duration_ticks": 48000000,
  "playback_mode": 0,
  "blend_in_sec": 0.65,
  "blend_out_sec": 0.75,
  "handoff_spring_omega": 11.0,
  "camera_keys": [
    {"tick":0,"shot_id":0,"interp":0,"cut":false,"pos":[0,-300,160],"rot":[0,0,0,1],"focal_mm":28,"fstop":2.8,"focus_cm":340,"exposure":0},
    {"tick":24000000,"shot_id":1,"interp":0,"cut":true,"pos":[-90,25,158],"rot":[0,0,0.70710677,0.70710677],"focal_mm":65,"fstop":1.8,"focus_cm":145,"exposure":0.35}
  ],
  "viseme_keys": [
    {"tick":26400000,"viseme":7,"intensity":1,"hold_sec":0.05,"anticipation_sec":0.055,"release_sec":0.06},
    {"tick":28800000,"viseme":1,"intensity":0.9,"hold_sec":0.14,"anticipation_sec":0.055,"release_sec":0.075}
  ],
  "event_triggers": [
    {"tick":24000000,"event_id":900,"category_id":1,"actor_id":1,"policy":0,"p0":1,"p1":0,"p2":0,"flags":0}
  ]
}
```

### 20.3 Track Preservation Matrix: `OSQ1` v3 Binary vs. Strict JSON

| Track / Metadata | `OSQ1` v3 Binary (`serializeSequenceBinary`) | Strict RFC 8259 JSON (`serializeSequenceJson`) |
|---|---|---|
| Sequence Header (`id`, `name`, `fps`, `duration`, `playbackMode`, `blendIn/OutSec`, `omega`) | **Full Lossless** (`+ blendInMode` / `blendOutMode`) | **Yes** (`blendInMode` / `blendOutMode` default to `QuinticC2`) |
| `cameraKeys` (`pos`, `rot`, `focal`, `fstop`, `focus`, `EV`, `shot`, `interp`, `cut`) | **Full Lossless** (`+ sensorWidth`, `near`, `far`, Hermite tangents) | **Yes** (`sensorWidth=36`, `near=2`, `far=100000`; Hermite tangents rebuilt via `finalizeTracks`) |
| `visemeKeys` & `eventTriggers` | **Full Lossless** | **Full Lossless** |
| `facsKeys` (`0..4095`), `gazeKeys`, `atmosphereKeys`, `timeDilationKeys`, `audioCues`, `actorSlices`, `actorTransformKeys`, `actorClips` | **Full Lossless (ARM64 CRC32 verified)** | **Not serialized in JSON** — always cook to `OSQ1` v3 binary for full cutscenes! |

---

## 21. `CameraDirector` Optical Filter & Photochemical Film-Stock Shot-Look Reference

When pairing `SequencePlayer::applyToCameraDirector()` with `CameraDirector::setLayerOptics(customLayerSlot, shotOptics)` (`CameraDirector.hpp:1173-1196`, up to `kMaxOpticalOverrideSlots = 8` active pooled layer overrides, `sizeof(CinemaCameraRigOptics) <= 512 B`, `sizeof(CinemaCameraRig) <= 1,024 B`), every `OpticalFilterStack` (up to `8` inline `32 B` `OpticalFilterSlot`s) and `FilmStockState` preset blends seamlessly across gameplay ↔ cutscene transitions via `blendCinemaRigOptics()`.

### 21.1 Built-In Photochemical & Digital Cinema Film Stocks (`OpticalFiltersAndFilm.hpp:75-85`)

| `FilmStockId` Enumerator | Id | Emulated Cinema Stock / Sensor Profile | Typical Cutscene Usage |
|---|---:|---|---|
| `KodakVision3_500T` | `0` | 5219 Tungsten cinema negative | Nighttime courtyard / tungsten lantern dialogue close-ups |
| `KodakVision3_250D` | `1` | 5207 Daylight cinema negative | Exterior overcast / daylight establishing shots |
| `KodakDoubleX_5222` | `2` | Classic panchromatic B&W cinema negative | Flashbacks / dream sequences |
| `FujiEterna_500T` | `3` | 8573 Pastel greens, soft skin highlight rolloff | Intimate skin-tone portraits (Nell dialogue close-ups) |
| `Kodachrome_64` | `4` | High-contrast archival reversal slide film | Stylized memory plates |
| `Technicolor_3Strip` | `5` | 3-strip dye-transfer crimson/teal/gold look | Theatrical / heightened dream cuts |
| `ArriLogC4` | `6` | ARRI Alexa 35 LogC4 digital cinema sensor | Wide-latitude daylight/shadow Yard cinematography |
| `RedIPP2` | `7` | RED IPP2 smooth highlight rolloff | High-contrast action cutscenes |
| `NeutralLinear` | `8` | Neutral linear digital sensor passthrough | Default ungraded reference / dry Blender-parity plates |

### 21.2 Calibrated Matte-Box `OpticalFilterSlot` Factories & Diffusion Presets (`OpticalFiltersAndFilm.hpp:30-185`)

| `FilterKind` / Factory | Calibrated Parameters & Optical Model |
|---|---|
| `makeNeutralDensity(opticalDensity)` | Uniform ND `0.0..3.0` OD (`10^-OD` light attenuation) |
| `makeGraduatedNd(od, horizonElev, rollRad, feather)` | Horizon GND with roll tilt & feather (`0.18` default) |
| `makePolarizer(rotRad, eff=0.94, sky=0.65, glare=0.90, ior=1.333)` | Malus + Fresnel Brewster + Rayleigh sky glare cut |
| `makeDiffusion(DiffusionPreset, strengthScale=1.0)` | **Exact Presets:**<br>• `BlackProMist_1_8`: strength `0.14`, thresh `0.85`, shadowLift `0.00`, radius `0.60`<br>• `BlackProMist_1_4`: strength `0.28`, thresh `0.75`, shadowLift `0.00`, radius `0.80`<br>• `BlackProMist_1_2`: strength `0.48`, thresh `0.65`, shadowLift `0.00`, radius `1.00`<br>• `BlackProMist_1`: strength `0.72`, thresh `0.55`, shadowLift `0.02`, radius `1.25`<br>• `Glimmerglass`: strength `0.36`, thresh `0.60`, shadowLift `0.25`, radius `0.90`<br>• `HollywoodBlackmagic`: strength `0.42`, thresh `0.70`, shadowLift `0.08`, radius `1.10` |
| `makeColorGel(ColorGelPreset, strength, cc, filterLoss)` | `Wratten85B` (+131 mired warm), `Wratten80A` (-131 mired cool), `Wratten81EF` (+52 mired golden skin), `FluorescentFL_D`, `CC_MagentaGreen`, `CustomTint` |
| `InfraredUvPass` / `StreakStarburst` / `SplitDiopter` | `IR_720nm_Wood` / `IR_850nm_Mono` / `UV_Pass_365nm`; `AnamorphicBlue/Amber/Neutral` & `Starburst4/6/8Pt`; dual near+far focal plane split diopter |

> **Dry Comparison Rule Reminder (`AGENTS.md`):** When filming **Listening, Glove, or Strands** dry reference comparison plates against Blender (`Saved/NellDry`), always keep `FilmStockId::NeutralLinear` (`blendWeight = 0.0f`), an empty `OpticalFilterStack`, and `AtmosphereState::rainIntensity = wetness = 0.0f` so no temporal grading, halation, or wet fixture contaminates pixel-parity checks!


---

## 22. Facial Performance Deep-Dive: 25-Viseme Phoneme Atlas, Co-Articulation Envelopes & Head-Local Gaze Math

### 22.1 ASCII Co-Articulation Timeline Diagram (`AA` → `BMP` Closure → `UW`)

The diagram below illustrates exact envelope overlap and bilabial closure suppression verified in `CinematicsPartitionTest::testFacialLipSyncGazeAndResting` (`CinematicsPartitionTest.cpp:490-534`):

```text
Time (ms): 140   170   200   250   320   340   360   390   420   460   520   600   680
            |     |     |     |     |     |     |     |     |     |     |     |     |
AA (0.95)   /-----=============-----\                         onset=200, hold=120, ant=60, rel=80
  env:     0.0   0.5   1.0   1.0   1.0   0.75  0.50  0.05  0.0
                                          |
BMP (1.00)                         /-----=======-----\        onset=360, hold=60, ant=50, rel=60
  x1.65:                          0.0   1.65  1.65  0.0       (Bilabial closure dominance!)
  suppress:                            [vowels * 0.28]        1 - clamp(1.0 * 0.72, 0, 0.85) = 0.28!
                                                |
UW (0.90)                                /------===============-----\  onset=460, hold=140, ant=60, rel=80
  env:                                  0.0    0.5    1.0    1.0    0.0

Projected Lower-Face FACS Response:
  t=170ms (Ant): Viseme::AA > 0.25 -> Jaw opens smoothly BEFORE acoustic vowel onset!
  t=250ms (AA) : dominant=AA,  JawOpen > 0.50, BrowInnerUp preserved (upper-face isolated)
  t=390ms (BMP): dominant=BMP, MouthClose > 0.65, JawOpen drops < 40% of AA peak (clean lip seal!)
  t=520ms (UW) : dominant=UW,  MouthPucker > 0.55
```

### 22.2 Complete 25-`Viseme` Phoneme Mapping Atlas (`Sequencer.hpp:462-490`, `1167-1221`)

| `Viseme` ID | Enumerator | Representative Phonemes (ARPAbet / English) | Closure Boost? | Primary Driven FACS Channels |
|---:|---|---|---|----|
| `0` | `Silence` | Rest / pause | No | None (`0` speech activity; allows resting breath/blink) |
| `1` | `AA` | *father, balm* | No | `JawOpen` (`0.78`), `MouthLowerDownL/R` (`0.42`) |
| `2` | `AE` | *cat, bat* | No | `JawOpen` (`0.56`), `MouthStretchL/R` (`0.45`), `MouthUpperUpL/R` (`0.22`) |
| `3` | `AH` | *but, cut* | No | `JawOpen` (`0.62`), `MouthLowerDownL/R` (`0.32`) |
| `4` | `AO` | *caught, law* | No | `JawOpen` (`0.66`), `MouthFunnel` (`0.65`) |
| `5` | `AW` | *cow, out* | No | `JawOpen` (`0.64`) |
| `6` | `AY` | *hide, my* | No | `JawOpen` (`0.52`) |
| `7` | `BMP` | *p, b, m* (bilabial stop/nasal) | **Yes (`×1.65`)** | `MouthClose` (`0.95`), `MouthPressL/R` (`0.85`), `MouthRollLower` (`0.20`), **`JawOpen` (`-0.85`)** |
| `8` | `ChJSh` | *ch, j, sh, zh* | No | `MouthFunnel` (`0.72`) |
| `9` | `DTN` | *d, t, n* (alveolar) | No | `JawOpen` (`0.22`) |
| `10` | `EH` | *bed, red* | No | `JawOpen` (`0.44`), `MouthStretchL/R` (`0.35`) |
| `11` | `ER` | *bird, hurt* | No | `MouthFunnel` (`0.42`), `JawOpen` (`0.34`) |
| `12` | `FV` | *f, v* (labiodental) | **Yes (`×1.65`)** | `MouthRollLower` (`0.82`), `MouthClose` (`0.42`), `MouthUpperUpL/R` (`0.36`), **`JawOpen` (`-0.45`)** |
| `13` | `GKNG` | *g, k, ng* (velar) | No | `JawOpen` (`0.36`) |
| `14` | `IH` | *bit, sit* | No | `MouthStretchL/R` (`0.38`), `JawOpen` (`0.28`) |
| `15` | `IY` | *see, bee* | No | `MouthStretchL/R` (`0.74`), `JawOpen` (`0.22`) |
| `16` | `L` | *l* (lateral) | No | `JawOpen` (`0.30`), `TongueOut` (`0.28`) |
| `17` | `OW` | *go, boat* | No | `MouthFunnel` (`0.78`), `JawOpen` (`0.48`), `MouthPucker` (`0.42`) |
| `18` | `OY` | *boy, toy* | No | `MouthPucker` (`0.55`), `JawOpen` (`0.52`) |
| `19` | `R` | *r* (rhotic) | No | `MouthFunnel` (`0.46`), `JawOpen` (`0.26`) |
| `20` | `SZ` | *s, z* (sibilant) | No | `MouthStretchL/R` (`0.42`), `MouthUpperUpL/R` (`0.25`), `JawOpen` (`0.16`) |
| `21` | `TH` | *th, dh* (dental) | No | `TongueOut` (`0.55`), `JawOpen` (`0.24`), `MouthLowerDownL/R` (`0.24`) |
| `22` | `UH` | *book, could* | No | `JawOpen` (`0.34`) |
| `23` | `UW` | *boot, two* | No | `MouthPucker` (`0.88`), `JawOpen` (`0.24`) |
| `24` | `W` | *w* (labial-velar glide) | No | `MouthPucker` (`0.92`) |

### 22.3 Head-Local Eye Gaze Coordinate Frame & Anatomical Limits (`Sequencer.hpp:2654-2693`)

`evaluateFacialTrack()` takes the character's live `headWorldPosCm` and `headWorldRot` (convention: head-local **`+X` forward**, **`+Y` left**, **`+Z` up**) and resolves eye rotation and eyelid coupling analytically:

$$
\mathbf{d}_{\text{local}} = \mathbf{q}_{\text{head}}^{-1} \cdot (\mathbf{p}_{\text{target}} - \mathbf{p}_{\text{head}}), \qquad
r_{xy} = \sqrt{d_x^2 + d_y^2}
$$

$$
\psi_{\text{raw}} = \operatorname{atan2}(d_y,\; d_x), \qquad
\theta_{\text{raw}} = \operatorname{atan2}(d_z,\; r_{xy})
$$

$$
\psi_{\text{eye}} = \operatorname{clamp}(\psi_{\text{raw}},\; -35^\circ,\; +35^\circ) \cdot w_{\text{gaze,eff}}, \qquad
\theta_{\text{eye}} = \operatorname{clamp}(\theta_{\text{raw}},\; -25^\circ,\; +20^\circ) \cdot w_{\text{gaze,eff}}
$$

- **Left vs. Right Eye Saccade Mapping:** Positive `yawNorm` (looking left, `+Y`) drives `EyeLookOutLeft` and `EyeLookInRight`; negative `yawNorm` (looking right, `-Y`) drives `EyeLookInLeft` and `EyeLookOutRight`.
- **Upper-Eyelid Downward Coupling:** `lidDrop = max(0, -eyePitchRad / maxEyePitchDownRad) * eyelidGazeCoupling` (`0.32`), combined via `std::max` into both `EyeBlinkLeft` and `EyeBlinkRight` so the upper lid tracks downward gaze naturally without popping!

---

## 23. Closed-Form `OSQ1` v3 Asset, `SequenceEvaluation` & `EventBus` Ring Sizing Calculator

### 23.1 Exact Disk & Resident RAM Equations

For any cutscene asset with track counts $(N_{\text{td}}, N_{\text{cam}}, N_{\text{facs}}, N_{\text{vis}}, N_{\text{gaze}}, N_{\text{atmo}}, N_{\text{aud}}, N_{\text{trig}}, N_{\text{act}}, N_{\text{xform}}, N_{\text{clip}})$ and name length $L_{\text{name}}$:

$$
\text{OSQ1Bytes} = 104 + L_{\text{name}} + 8 N_{\text{td}} + 88 N_{\text{cam}} + 8 N_{\text{facs}} + 12 N_{\text{vis}} + 24 N_{\text{gaze}} + 40 N_{\text{atmo}} + 40 N_{\text{aud}} + 32 N_{\text{trig}} + 20 N_{\text{act}} + 64 N_{\text{xform}} + 44 N_{\text{clip}}
$$

$$
\text{PlayerBytes} = 320 + 8 \cdot \left(\left\lceil \frac{N_{\text{aud}}}{64} \right\rceil + \left\lceil \frac{N_{\text{trig}}}{64} \right\rceil\right)
$$

$$
\text{EvalScratchBytes} \approx 512 + 8 \cdot C_{\text{facs}} + A_{\text{cap}} \cdot \left(112 + 28 \cdot K_{\text{clips}}\right) + 96 \cdot E_{\text{step}}
$$

### 23.2 Worked Cutscene Scale Budget Table (Apple M5 Max)

| Cutscene Profile | Total Keys | `OSQ1` v3 Blob Size | Resident `SequenceAsset` RAM | `SequencePlayer` RAM | Pre-Prepared `SequenceEvaluation` RAM |
|---|---:|---:|---:|---:|---:|
| **60 s AAA Dialogue (`CinematicsPartitionTest` Test 7)** (`30` cam, `1,040` FACS, `60` vis, `30` xform, `24` trig) | `1,184` | **`~14.4 KiB`** | **`14.83 KiB`** (`12.15 B/key`) | **`328 B`** | `~5.8 KiB` (`64` FACS, `32` actors) |
| **5-Minute Feature Dialogue** (`150` cam, `6,000` FACS, `400` vis, `150` gaze, `4` actors × `150` xform, `120` cues) | `7,420` | **`~116 KiB`** | **`~117 KiB`** (`15.7 B/key`) | **`336 B`** | `~6.4 KiB` (`64` FACS, `32` actors) |
| **Massive Crowd Cinematics (`Test 9` Stress)** (`256` FACS, `200` actors, `16` clips, `80+80` burst events) | `1,090` | **`~36.7 KiB`** | **`~39.6 KiB`** | **`352 B`** | **`~127 KiB`** (`0` steady-state allocs!) |
| **30-Minute Feature Film Sequence** (`900` cam, `60,000` FACS, `3,600` vis, `10` actors × `900` xform, `600` cues) | `74,100` | **`~1.17 MiB`** | **`~1.18 MiB`** (`16.7 B/key`) | **`480 B`** | `~11 KiB` (vs UE 5.9 **`> 40 MiB`**!) |

### 23.3 `EventBus` Ring Sizing Guidance (`ORRA_SEQUENCER_EVENT_RING_CAPACITY`)

| Workload | Recommended `event_ring_capacity` / `RingCapacity` | Combined Audio + Trigger Ring RAM | Notes |
|---|---:|---:|---|
| Standard dialogue & Yard cutscenes | `256` (default `ORRA_SEQUENCER_EVENT_RING_CAPACITY`) | `~44 KiB` | Handles up to `256` audio + `256` trigger events between `bus.flush()` calls |
| Boss battle & crowd sequences (`Test 9` override) | `512` (`stepWithRingCapacity<512>()`) | `~88 KiB` | Must pass matching `<512>` to `registerEventChannels<512>(bus)` |
| Massive multi-sequence parallel playback | `1024` or `2048` (power-of-two enforced!) | `~176–352 KiB` | Keep `OverflowPolicy::DropOldestCounted` or drain every frame at 60 Hz |


---

## 24. Multi-Shot `OSQ1` v3 Synchronization Sequence, Production Checklist & Cross-Manual Index

### 24.1 Complete Multi-Shot Cutscene Runtime Sequence (`sequenceDiagram`)

```mermaid
sequenceDiagram
    participant Loader as "Asset Loader / Cook"
    participant Asset as "Immutable SequenceAsset\n(OSQ1 v3, 12.15 B/key)"
    participant Player as "SequencePlayer (328 B)\n+ SequenceEvaluation"
    participant CamDir as "CameraDirector\n(Priority Stack + Optics)"
    participant Facial as "Facial Rig & Actors\n(FACS + Visemes + Clips)"
    participant World as "Atmosphere & Weather\n(Live World State)"
    participant Bus as "EventBus\n(RingCapacity = 256/512)"

    Loader->>Asset: deserializeSequenceBinary(osq1Span) -> CRC32 + finalizeTracks()
    Loader->>Player: player.bind(asset) + player.prepare(eval) [1x reserve]
    Loader->>Bus: SequencePlayer::registerEventChannels<Cap>(bus)
    Loader->>Player: player.playWithBlendIn(liveGameCam, -1.0f, autoBlendOut=true)

    loop Every 60 Hz Simulation / Render Frame (0 Heap Allocs!)
        Player->>Player: stepWithRingCapacity<Cap>(dt, eval, &bus, &liveGameCam)
        Note over Player: Midpoint time-dilation, real-time restingClockSec_, exact int64 handoffTicks_, shot-isolated tracks
        Player->>CamDir: Sync shotOptics.lens = eval.camera.pose.lens.toPhysicalLens()
        opt eval.camera.cutOccurred (New Shot Boundary)
            Player->>CamDir: director.setLayerOptics(cineSlot, shotOptics) [Reset TAA history!]
        end
        Player->>CamDir: SequencePlayer::applyToCameraDirector(dir, cineSlot, eval.camera)
        Player->>Facial: Apply eval.facial.facsWeights[0..N-1], gaze, & eval.actors[0..A-1]
        Player->>World: finalAtmo = blendAtmosphereWithWorld(liveWorld, eval.atmosphere)
        Bus->>Bus: bus.flush() -> drain SequenceAudioCueEvent & SequenceTriggerEvent
    end

    Note over Player,World: Final frame: handoffPhase == Inactive (exact liveGameCam) and overrideWeight == 0.0 (bit-exact liveWorld)
```

### 24.2 Studio Production Integration & Release Checklist

1. **Always Cook Full Cutscenes to `OSQ1` v3 Binary:** Use `serializeSequenceBinary()` / `deserializeSequenceBinary()` for runtime assets so all 10 tracks (`FACS`, `Viseme`, `Gaze`, `Atmosphere`, `TimeDilation`, `AudioCue`, `EventTrigger`, `ActorTransform`, `ActorClip`, `Camera`) plus ARM64 4-way CRC32 integrity are preserved; reserve JSON for camera/viseme/trigger authoring interchange.
2. **Enforce Two-Step Zero-Alloc Setup:** Call `player.bind(asset)` once on load and `player.prepare(eval)` once before frame 0; reuse `eval` across all frames so `step()` and `evaluate()` execute with strictly `0` allocations.
3. **Match `RingCapacity` Across Registration & Dispatch:** When overriding `ORRA_SEQUENCER_EVENT_RING_CAPACITY` via template parameters (`512`, `1024`, etc.), pass the exact same power-of-two `RingCapacity` to both `SequencePlayer::registerEventChannels<Cap>(bus)` and `player.stepWithRingCapacity<Cap>(...)`.
4. **Always Flush Staged `EventBus` Channels:** Default `EventDispatchMode::Staged` uses zero-alloc `bus->tryPublish()`; invoke `bus.flush()` at the frame boundary before audio/gameplay subscribers drain `SequenceAudioCueEvent` and `SequenceTriggerEvent`.
5. **Isolate Every Camera Cut Explicitly:** Use `SequenceBuilder::addCameraCut()` (setting `isCutBoundary = true`) on every shot boundary so `finalizeTracks()` isolates Bessel tangents & SQUAD quaternions and sets `eval.camera.cutOccurred = true` for TAA/motion-vector history resets.
6. **Synchronize Lens Into `setLayerOptics()` When Using Matte-Box Filters or Film Stock:** If a cinematic layer uses `CameraDirector::setLayerOptics(slot, optics)` for `BlackProMist` or `KodakVision3_500T`, copy `eval.camera.pose.lens.toPhysicalLens(optics.lens)` into `optics.lens` every frame so keyframed focal pulls and aperture racks stay live.
7. **Fade Atmosphere `overrideWeight` Back to `0.0f`:** Key the final `AtmosphereKeyframe` with `overrideWeight = 0.0f` so `blendAtmosphereWithWorld()` returns `liveWorld` bit-for-bit identical (`memcmp == 0`) with zero residual cutscene rain or wetness.
8. **Preserve Independent Resting Facial Timing:** Never reset `restingClockSec_` on camera cuts or time-dilation changes during live playback; set it deterministically via `setRestingClockSeconds(frame * rate.frameDurationSec())` only when scrubbing offline film captures!
9. **Keep `max_*` Caps at `0` Unless Memory-Bounding:** In `sequencer_config.json`, `0` means unbounded growth up to ABI limits (`4,096` FACS channels via 12-bit keys); set non-zero `max_*` only when enforcing strict platform ceilings.
10. **Verify Both `24 fps` and `60 fps` Scrub Parity:** Run random-order `seekFrame(f, rate)` checks against forward playback whenever adding new tracks or custom post-eval hooks.
11. **Honor Dry Reference Plate Rules:** For Listening, Glove, and Strands pixel-parity film captures, keep `FilmStockId::NeutralLinear` (`blendWeight = 0.0f`), empty `OpticalFilterStack`, and dry `AtmosphereState`.
12. **Verify Zero-Alloc Under High-Scale Stress:** Regression-test large crowd cutscenes with `ZeroAllocScope` matching `CinematicsPartitionTest::testSequencerConfigLimitsAndZeroAllocScale` (`256` FACS, `200` actors, `16` clips, `80` events/step).

### 24.3 Cross-Manual Reference Index

- **Spatial Audio & Acoustic Propagation (Consuming `SequenceAudioCueEvent`):** [SpatialAudioAndAcousticPropagation.md](../Audio/SpatialAudioAndAcousticPropagation.md)
- **HRTF Ambisonics, DSP, Procedural Foley & Adaptive Music (Cutscene Mix Snapshots & Stems):** [HrtfAmbisonicsDspFoleyAndMix.md](../Audio/HrtfAmbisonicsDspFoleyAndMix.md)
- **Combat Timelines, Posture, Part-Break & Inspector (Riposte / Execution Cutscene Handoffs):** [CombatTimelinePostureAndPartBreak.md](../Combat/CombatTimelinePostureAndPartBreak.md)
- **Gameplay Ability System, Tags & Environmental Synergies (`AtmosphereState` Weather Coupling):** [AbilitySystemManual.md](../Gameplay/AbilitySystemManual.md)


### 24.4 Complete `SequencerError` Diagnostic & Recovery Matrix (`Sequencer.hpp:84-93`)

| Code | `SequencerError` | Exact Trigger Sites (`Sequencer.hpp`) | Root Cause | Recovery / Action |
|---:|---|---|---|---|
| `0` | `None` | `85` | No error | — |
| `1` | `BadMagic` | `1964-1965` | First 4 bytes != `0x3151534F` (`"OSQ1"` LE) | Reject non-OSQ1 file or verify asset path/endianness |
| `2` | `UnsupportedVersion` | `1966-1967` | `hdr.version != 3` (`kSequenceBinaryVersion`) | Re-cook legacy v1/v2 asset through `SequenceBuilder` + `serializeSequenceBinary()` |
| `3` | `TruncatedBuffer` | `1959-1960`, `1968-1969`, `1994-1995`, `2019` | `blob.size() < 104`, `hdr.totalBytes != blob.size()`, or track section overruns EOF | Re-read complete file / check streaming I/O completion |
| `4` | `CorruptChecksum` | `1979-1980` | ARM64 4-way split-combine CRC32 mismatch | Discard corrupt cache / re-fetch cooked `.osq1` asset |
| `5` | `InvalidTrackData` | `2022-2030` | Trailing bytes after final section OR `ActorTrackSlice` offset+count exceeds flat array | Re-cook from validated `SequenceBuilder` source |
| `6` | `JsonParseError` | `2101-2102`, `2164-2165` | Invalid RFC 8259 syntax, wrong `schema_version`, unknown key, or range violation | Inspect `ConfigReader` strict schema in Section 20.1 |
| `7` | `UnboundSequence` | `92` | Reserved sentinel for callers checking unbound player state | Call `player.bind(asset)` before stepping |

### 24.5 `engine::cinematics::SequencePlayer` vs. `engine::camera::CinematicSequencer` Ownership Matrix

To prevent accidental mixing of OrraMetal's two sequencer types across gameplay and cutscene code, use this ownership matrix:

| Capability | `engine::cinematics::SequencePlayer` (`Engine/Cinematics/Sequencer.hpp`) | `engine::camera::CinematicSequencer` (`Engine/Camera/CameraDirector.hpp:588-801`) |
|---|---|---|
| **Primary Use Case** | Full AAA cutscenes, multi-actor dialogue, FACS/lip-sync/gaze, weather overrides, `OSQ1` v3 cooked assets | Simple in-engine camera rails on `CameraLayerKind::CinematicRail` (priority `100`) |
| **Timebase** | Exact rational `24,000,000` ticks/s (`int64_t`) + `60,000` compact ticks | `double` seconds (`evaluateAtTime` / `evaluateAtFrame`) |
| **Camera Cuts & Handoffs** | Shot-isolated Bessel + SQUAD, `QuinticC2` & `InertialSpringC1` gameplay handoffs | Continuous Catmull-Rom + SQUAD (no cut boundaries or velocity-matched handoff) |
| **Tracks Supported** | All 10 tracks: Camera, TimeDilation, FACS (`0..4095`), Viseme (`25`), Gaze, Atmosphere, AudioCue, EventTrigger, ActorTransform, ActorClip | 3 tracks only: Camera, Lens, `CinematicCueEvent` |
| **Serialization** | `OSQ1` v3 binary (ARM64 CRC32) + strict RFC 8259 JSON | In-memory only |
| **How It Drives `CameraDirector`** | `SequencePlayer::applyToCameraDirector(director, customLayerSlot, eval.camera)` + optional `director.setLayerOptics(customLayerSlot, shotOptics)` | Embedded directly inside `CameraDirector::sequencer()` (`CameraLayerKind::CinematicRail`) |
| **EventBus Payloads** | `SequenceAudioCueEvent` (`56 B`) & `SequenceTriggerEvent` (`40 B`) with `OncePerRun` / `OncePerForwardCrossing` anti-double-fire bitmasks | `CinematicCueEvent` (`24 B`, `publishImmediate`) |

### 24.6 Live Header, Config & Verification Inventory

| File | Exact Path | Role |
|---|---|---|
| Primary Header | `OrraMetal/Engine/Cinematics/Sequencer.hpp` | `SequenceTick`, `FrameRate`, `PackedQuat64`, 10 track structs, `SequenceAsset`, `SequenceBuilder`, `OSQ1` v3 + JSON, `SequencePlayer` |
| Mirrored Config JSON | `OrraMetal/Engine/Config/Cinematics/sequencer_config.json` | Strict mirrored schema (`"Cinematics/Sequencer"`) |
| Camera Integration Headers | `OrraMetal/Engine/Camera/CameraDirector.hpp`, `OpticalFiltersAndFilm.hpp`, `PhysicalLens.hpp` | `CameraDirector`, `CinemaCameraRigOptics`, `OpticalFilterStack`, `FilmStockState`, `buildGpuOpticsPacket()` |
| Verification Suite | `OrraMetal/tests/CinematicsPartitionTest.cpp` | Tests 1–7 & Test 9 (all passing 100% live on M5 Max, `0` steady-state allocations) |


### 24.7 Complete `SequencePlayer` Public Method Quick-Reference (`Sequencer.hpp:3012-3313`)

| Method | Signature Summary | Allocates? | Purpose |
|---|---|---:|---|
| `SequencePlayer()` / `(cfg)` | Default or explicit `const SequencerConfig&` | `0` | Constructs lightweight `320 B` playback instance |
| `registerEventChannels` / `registerEventChannelsForConfig` | `static void (EventBus&, const SequencerConfig&, OverflowPolicy)` / `void (EventBus&, OverflowPolicy) const` / template `<Cap>` | Setup only | Pre-registers `SequenceAudioCueEvent` & `SequenceTriggerEvent` rings sized from `cfg.eventRingCapacity` (or explicit `<Cap>`) |
| `setConfig` / `config` | `void setConfig(cfg)` / `const SequencerConfig& config()` | `0` | Hot-swaps runtime config (call `prepare()` again if raising reserves) |
| `prepare` / `prepareEvaluation` | `void prepare(SequenceEvaluation& out) const` | Setup only | Pre-sizes & pre-reserves all dynamic output vectors once |
| `instanceMemoryBytes` | `size_t () const noexcept` | `0` | Exact resident footprint: `sizeof(SequencePlayer) + bitmask capacity bytes` |
| `bind` | `void bind(const SequenceAsset&)` | Setup only | Binds immutable asset, allocates `firedAudioBits_`/`firedTriggerBits_`, calls `reset()` |
| `reset` | `void reset() noexcept` | `0` | Resets ticks, loop/shot state, handoff phase to `Inactive`, clears all fired event bits |
| `playWithBlendIn` | `void (const LiveCameraInput&, float durOverride = -1, bool autoBlendOut = true)` | `0` | Resets, starts playback, enters `BlendingIn` (captures `InertialSpringC1` offsets if Spring mode) |
| `playImmediate` | `void (bool autoBlendOut = false)` | `0` | Resets and enters `CutsceneFull` immediately at tick `0` |
| `beginBlendOut` | `void (float durOverride = -1)` | `0` | Manually triggers `QuinticC2` `BlendingOut` (or stops immediately if `dur <= 1e-4`) |
| `seekTick` / `seek` | `void (SequenceTick)` / `void (double sec)` | `0` | Scrubs exact tick & re-arms `OncePerForwardCrossing` cues strictly `> targetTick` |
| `seekFrame` | `void (int64_t frame, FrameRate)` / `void (int64_t frame)` | `0` | Exact rational frame seek via `SequenceTick::fromFrame()` |
| `setRestingClockSeconds` / `restingClockSeconds` | `void (double)` / `double () const` | `0` | Overrides/reads autonomous breathing & blink clock (essential for deterministic film scrub!) |
| `currentTick` / `currentTimeSeconds` | `SequenceTick ()` / `double ()` | `0` | Current folded timeline position |
| `handoffPhase` / `isPlaying` / `isFinished` | `HandoffPhase ()` / `bool ()` / `bool ()` | `0` | Live state inspection for game state machines & HUD fade-out |
| `evaluate` | `void (SequenceEvaluation&, const LiveCameraInput* = null, headPos, headRot) const` | `0` (after `prepare`) | Pure `const` multi-track evaluation without advancing time or dispatching events |
| `step` / `stepWithRingCapacity<Cap>` | `void (double realDtSec, SequenceEvaluation&, EventBus* = null, ...)` | `0` (after `prepare`) | Advances midpoint-dilated timeline + real-time resting/handoff clocks, evaluates all tracks, dispatches crossing events |
| `applyToCameraDirector` | `static void (CameraDirector&, uint32_t customSlot, const CameraEvalSample&)` | `0` | Guards `director.isValidLayerHandle(customSlot)` (no-op on `engine::camera::kInvalidCameraLayer` / out-of-range handles), then pushes evaluated pose, `CameraLens`, and `blendWeight` directly into `CameraDirector` |


### 24.8 `SequenceAsset` Inspection & Cooking Methods (`Sequencer.hpp:1334-1589`)

| Method | Signature | Behavior |
|---|---|---|
| `durationSeconds()` | `double () const noexcept` | Exact `duration.toSeconds()` (`duration.value / 24,000,000.0`) |
| `totalFrames()` | `int64_t () const noexcept` | `duration.toFrameFloor(frameRate)` using exact 128-bit integer division |
| `totalEventCount()` | `size_t () const noexcept` | `audioCues.size() + eventTriggers.size()` |
| `facsChannelCount()` | `uint32_t () const noexcept` | `facsSlices.size()` (`0` if empty, else `maxCh + 1`, up to `4,096`) |
| `totalKeyframeCount()` | `size_t () const noexcept` | Sum across all 10 flat keyframe/segment vectors |
| `trackPayloadBytes()` | `size_t () const noexcept` | Exact sum of `vec.size() * sizeof(Elem)` across all 11 flat storage arrays (incl. `actorSlices`) |
| `memoryFootprintBytes()` | `size_t () const noexcept` | `sizeof(SequenceAsset)` (`352 B`) + `name.capacity()` + `capacity() * sizeof(Elem)` across all 12 vectors |
| `averageBytesPerKeyframe()` | `double () const noexcept` | `trackPayloadBytes() / totalKeyframeCount()` (`12.15 B/key` on 60 s AAA dialogue) |
| `finalizeTracks()` | `void ()` | Stable-sorts all tracks, builds `facsSlices`, precomputes shot-isolated Bessel/SQUAD tangents, bumps `duration`, calls `shrink_to_fit()` on all 13 containers |
