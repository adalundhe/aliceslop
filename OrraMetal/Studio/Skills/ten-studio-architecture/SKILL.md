---
name: ten-studio-architecture
description: "Use when composing OrraMetal through OrraEngine and its 10 unified domain Studios (Core, Visuals, Audio, Physics, AI, MotionAndBio, WorldAndWeather, CinemaAndAutomation, ProductionAndPlatform, FrontierRender). Covers builder profiles, the deterministic 8-phase stepFrame() pipeline, automatic PhysicalFieldBus and EventBus binding, and zero-cost std::unique_ptr opt-in contracts."
---

# OrraEngine and the 10-Studio architecture

`engine::api::OrraEngine` (`OrraMetal/Engine/API/OrraEngine.hpp`) is the unified C++20 aggregate root over OrraMetal's 10 domain Studios. Everything loads from mirrored Engine-only JSON under `OrraMetal/Engine/Config/API/`, shares one `ConfigRegistry`, and allocates zero bytes for disabled domains.

## The 10 domain Studios

| Studio | Header (`OrraMetal/Engine/API/`) | Config (`Engine/Config/API/`) | Default |
|---|---|---|---|
| `CoreStudio` | `CoreAndStreamingStudio.hpp` | `core_and_streaming_studio_config.json` | Always on |
| `VisualsAndMaterialsStudio` | `VisualsAndMaterialsStudio.hpp` | `visuals_and_materials_studio_config.json` | On (`enable_visuals: true`) |
| `AudioStudio` | `AudioStudio.hpp` | `audio_studio_config.json` | Opt-in (`nullptr`) |
| `PhysicsStudio` | `PhysicsStudio.hpp` | `physics_studio_config.json` | Opt-in (`nullptr`) |
| `AiAndGameplayStudio` | `AiAndGameplayStudio.hpp` | `ai_and_gameplay_studio_config.json` | Opt-in (`nullptr`) |
| `CharacterMotionAndBioStudio` | `CharacterMotionAndBioStudio.hpp` | `character_motion_and_bio_studio_config.json` | Opt-in (`nullptr`) |
| `WorldAndWeatherStudio` | `WorldAndWeatherStudio.hpp` | `world_and_weather_studio_config.json` | Opt-in (`nullptr`) |
| `CinemaAndAutomationStudio` | `CinemaAndAutomationStudio.hpp` | `cinema_and_automation_studio_config.json` | Opt-in (`nullptr`) |
| `FrontierRenderStudio` | `FrontierRenderStudio.hpp` | `frontier_render_studio_config.json` | Opt-in (`nullptr`) |
| `ProductionAndPlatformStudio` | `ProductionAndPlatformStudio.hpp` | `production_and_platform_studio_config.json` | Opt-in (`nullptr`) |

Master engine config: `OrraMetal/Engine/Config/API/orra_engine_config.json` (`API/OrraEngine`).

## Builder profiles

Use `OrraEngine::builder()` to pick a profile, layer individual Studios or presets, and initialize cleanly with `StudioResult<engine::fx::Unit>`:

| Profile | Enabled Studios |
|---|---|
| `.headless()` | `Core` only (explicitly opts out of `Visuals`) |
| `.playableGame()` | `Core`, `Visuals`, `Audio`, `Physics`, `AI`, `MotionAndBio` |
| `.openWorldSandbox()` | `playableGame()` + `WorldAndWeather`, `FrontierRender` |
| `.cinematicProduction()` | `Core`, `Visuals`, `Audio`, `Physics`, `MotionAndBio`, `WorldAndWeather`, `CinemaAndAutomation`, `FrontierRender`, `ProductionAndPlatform` |
| `.fullStudio()` | All 10 Studios with `autoWireSharedBuses = true` |

```cpp
#include "Engine/API/OrraEngine.hpp"
using namespace engine::api;

OrraEngine engine;
auto res = OrraEngine::builder()
    .openWorldSandbox()
    .withCinemaAndAutomation(true)
    .withPreset("Performance/AppleSilicon_M5Max_60fps")
    .build(engine);
if (!res) { /* inspect res.error().format() */ }
```

You can also enable any Studio lazily after boot (`engine.enablePhysics()`, `engine.enableWorldAndWeather()`, `engine.enableFrontierRender()`, etc.), or enable standalone orchestrators (`enableFramePacer()`, `enablePhysicalFieldBus()`, `enableCameraTrackAutomation()`, `enableLightingTrackAutomation()`, `enableUniversalAutomation()`, and in Objective-C++ `enableFrameRenderer(device)`).

## Zero-cost `std::unique_ptr` opt-in contract

- Every optional Studio and every optional subsystem inside a Studio lives in `std::unique_ptr<T>`. When disabled (`nullptr`), it allocates **0 B** of CPU/GPU memory and consumes **0 tick cycles**.
- Check presence with `hasVisuals()`, `hasAudio()`, `hasPhysics()`, `hasAi()`, `hasMotionAndBio()`, `hasWorldAndWeather()`, `hasCinemaAndAutomation()`, `hasFrontierRender()`, `hasProductionAndPlatform()`, and reach the underlying Studio directly via `world()`, `physics()`, `cinema()`, etc.
- `OrraEngine` is non-copyable and non-movable so cross-studio bus pointers never dangle. On teardown or rebuild (`invalidateForRebuild()`), every Studio unbinds its bus pointers and resets **before** `physicalFieldBus_` and `CoreStudio::EventBus` are destroyed.

## Automatic shared-bus binding

When `auto_wire_shared_buses` is true (default), `syncSharedBusBindings()` lazily creates `PhysicalFieldBus` as soon as any bus participant (`WorldAndWeather`, `Physics`, `MotionAndBio`, or `CinemaAndAutomation`) is active and binds:

- `world_->bindPhysicalFieldBus(bus)`
- `physics_->bindPhysicalFieldBus(bus)`
- `motionAndBio_->bindPhysicalFieldBus(bus)`
- `cinema_->bindBuses(bus, &core_.events())`
- `SensoryCortexSystem::registerEvents(core_.events())` when `AI` is enabled

This wiring is idempotent and safe whether Studios are enabled at build time or lazily later.

## Deterministic 8-phase `stepFrame()`

`OrraFrameSummary summary = engine.stepFrame(dt, ctx);` executes one zero-steady-state-allocation frame in strict causal order:

1. **Core & telemetry**: optional frame-arena reset (`reset_frame_arena_each_tick`), optional RAII Perfetto master zone (`OrraEngine.StepFrame`), and `core_.stepFrame(dt)`.
2. **World & weather**: `world_->step(dt, ctx.worldInput)` (Weather -> Precipitation -> Lightning -> Hydrology -> Foliage -> DesirePaths -> Planetary -> publishes into `PhysicalFieldBus`).
3. **Physics**: `physics_->step(dt)` (reads `PhysicalFieldBus` wind/liquid/blast, steps rigid/fluids/decay/ballistics, publishes impulses and deposits back).
4. **AI & gameplay**: auto-fills `SensoryEnvironment` from live `AtmosphericWeatherCore` if caller left weather fields zero, runs `ai_->tick(core_.registry(), dt, aiCtx)`, and reads `narrativeTension`.
5. **Character motion & bio**: `motionAndBio_->stepMotionAndGroom(dt, ctx.groomWorldPosM, ...)` streaming live wind and wetness from `PhysicalFieldBus` into Groom.
6. **Audio sync**: checks listener submersion against `HydrologicalWaterSystem` to switch `Air` <-> `Water`/`Seawater` (`setListenerMedium()`), then samples `sampleMusicalClock()` and `sampleLipSyncEnvelope()`.
7. **Cinema & automation**: merges `narrativeTension`, musical BPM/beat pulses, and speech RMS into `CinemaFrameInput`, then evaluates `cinema_->evaluateFrame(dt, mergedCinema)` through the non-bypassable WCAG/BT.1702 safety governor.
8. **Production & frontier render**: steps `production_->step(dt, ctx.productionInput)` and refreshes or reuses the cached `FrontierRenderStudio::planFrame()` (`EngineFramePlan`).

## Inspecting and verifying

- In code mode (`search`), inspect `spec.studios` and `spec.modules` to see each Studio's headers, configs, and opt-in sub-modules.
- Run `test { name: "OrraEngineFullIntegrationTest" }` or `test { name: "FullEngineStudioApiTest" }` to verify all 10 Studios, bus bindings, and 8-phase stepping end-to-end.
- Keep `Engine/` free of `Game/` includes; verify with `python3 -B Tools/check-config-mirror.py --check-boundaries`.
