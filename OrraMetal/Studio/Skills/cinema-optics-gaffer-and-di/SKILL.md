---
name: cinema-optics-gaffer-and-di
description: "Use when configuring physical cinema lenses, photochemical sensors, autonomous multi-cam directing, Master Gaffer lighting, StageCraft LED volumes, ACES 2.0 DI color finishing, Power Windows, negative fill, portrait lighting goal seekers, or ShotComposer through CinemaAndAutomationStudio and bench(lab: \"cinema\")."
---

# Cinema optics, Master Gaffer, StageCraft, and DI color

`engine::api::CinemaAndAutomationStudio` (`OrraMetal/Engine/API/CinemaAndAutomationStudio.hpp`, config `OrraMetal/Engine/Config/API/cinema_and_automation_studio_config.json`) integrates 22 strictly opt-in cinema camera, directing, lighting, LED volume, color finishing, virtual production, and show-control subsystems. Every optional subsystem lives in a `std::unique_ptr<T>` and allocates zero bytes until enabled.

## Core cinema subsystems

| Domain | Header (`OrraMetal/Engine/`) | What it solves |
|---|---|---|
| Wave Optics & Sensor | `Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.hpp` | Spectral multi-element ghost tracing, anamorphic/specialty lenses, rolling/rotary shutter & flash banding, analog darkroom emulsion & digital sensor noise/bloom |
| Multi-Element & Print | `Camera/CinemaFrontier/MultiElementLensOptics.hpp`, `CinemaSensorAndPrint.hpp`, `CinemaRigAndMotionControl.hpp` | 4D optical transfer fits, custom film stocks, physical motion-control rigs |
| Autonomous Director & Editorial | `Cinematics/CinemaFrontier/AutonomousDirectorAndMultiCamEditorial.hpp` | 180-deg line-of-action & 30-deg jump-cut DP solver, multi-actor ensemble framing, Virtual 1st AC torque-limited follow-focus, 7 physical operator rigs, A/B/C/D live switcher (J/L cuts, hidden-cut oners), CMX 3600 EDL / `.otio` / FCPXML 1.10 conform |
| Master Gaffer, Grip & DI | `Render/Lighting/CinemaFrontier/MasterGafferGripAndDiColorFinishing.hpp` | Practical lights, negative fill & physical grip flags/silks/diffusion, moving-head DMX fixtures, closed-loop portrait lighting goal seekers (Rembrandt/Butterfly/Loop/Split key-to-fill ratios), ACES 2.0 DI grading, 3D Power Windows, chroma qualifiers, waveform & vectorscope |
| StageCraft LED Volume | `Render/Lighting/CinemaFrontier/StageCraftLedVolume.hpp` | 270-deg LED wall + ceiling dome (`RG11B10F`), inner frustum overscan & feathering, Gaffer cards, LED pixel-pitch moire & off-axis color shift |
| Light Shaping & LookDev | `Render/Lighting/CinemaFrontier/CinematicLightShaping.hpp`, `HeroLookDevOptics.hpp` | Barn doors, gobos, haze scatter, eye/corneal specular look-dev |

## Composing shots with `ShotComposer`

Use `studio.composeShot()` for a fluent, unit-safe shot recipe that coordinates lens, shutter, operator rig, gaffer ratio, portrait style, color temperature, aspect matte, and director intent:

```cpp
#include "Engine/API/CinemaAndAutomationStudio.hpp"
using namespace engine::api;

CinemaAndAutomationStudio cinema;
(void)cinema.initialize(configs);

auto shot = cinema.composeShot()
    .focalLengthMm(50.0f)
    .apertureTStop(2.0f)
    .focusAt(engine::units::Meters{ 3.5f })
    .shutterAngleDeg(180.0f)
    .withKeyToFillRatio(4.0f)
    .withPortraitStyle(engine::render::lighting::cinema_frontier::PortraitStyleKind::Rembrandt)
    .withColorTempKelvin(3200.0f)
    .withAspectPreset(engine::cinematics::cinema_frontier::AspectRatioPreset::Scope_2_39)
    .withIntent("tense_intimate_closeup")
    .withIntentIntensity(0.75f)
    .apply();
```

Then evaluate each frame cleanly (zero steady-state heap allocations; DI scratch buffer is pre-sized):

```cpp
CinemaFrameInput in{};
in.targetTension01 = 0.65f;
in.musicalBpm = 112.0f;
auto frame = cinema.evaluateFrame(engine::units::Seconds{ 1.0f / 24.0f }, in);
```

## Tone-mapper enum safety

When crossing between `PostProcess` and `HdrDisplayAndGrading` in `VisualsAndMaterialsStudio`, always use the canonical `engine::api::ToneMapperKind` (`AgX`, `Aces2`, `KhronosPbrNeutral`, `LinearNone`) with `toPostProcessToneMapper()` / `toHdrGradingToneMapper()`. Underlying `PostProcess.h` (`AgX = 0, ACES2 = 1`) and `HdrDisplayAndGrading.h` (`ACES2 = 0, AgX = 1`) historically inverted 0 and 1; the unified adapters eliminate that trap at compile time.

## Non-bypassable safety governor

Every `CinemaAndAutomationStudio::evaluateFrame()` output passes through the final-stage WCAG 2.3.1 / ITU-R BT.1702 photosensitive and reduced-motion governor (`default_max_flashes_per_sec <= 3.0`, luminance delta threshold `0.10`, audio peak SPL clamp, reduced-motion Dutch roll/FOV warp/trauma ceilings). Even aggressive strobe cues, practical surges, or handheld trauma are clamped before reaching lighting or camera output.

## Bench labs and verification

Try cinema optics, film stock, and gaffer solvers without launching the game:

```
bench { lab: "cinema", settings: true }
bench { lab: "lens", set: { design: "petzval", fNumber: 2 } }
bench { lab: "film", settings: true }
```

Run the native engine test suites to validate CPU/GPU parity and editorial conform:
- `CinemaAndAutomationStudioTest`
- `WaveOpticsLensesAndPhotochemicalSensorTest`
- `AutonomousDirectorAndMultiCamEditorialTest`
- `MasterGafferGripAndDiColorFinishingTest`
- `CinemaCameraOpticsTest`, `CinemaCameraFrontierTest`, `CinemaLightingFrontierTest`
