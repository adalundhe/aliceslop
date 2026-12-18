---
name: frontier-weather-and-openworld
description: "Use when building or tuning open-world landscapes, weather, precipitation, snow deformation, lightning, rivers/oceans, biomes, foliage, desire paths, or PCG splines through WorldAndWeatherStudio and PhysicalFieldBus. Covers Decima open-world layers, stampTraversal(), and live cross-studio weather/water/foliage coupling."
---

# Frontier weather and open-world crafting

`engine::api::WorldAndWeatherStudio` (`OrraMetal/Engine/API/WorldAndWeatherStudio.hpp`, config `OrraMetal/Engine/Config/API/world_and_weather_studio_config.json`) unifies 14 strictly opt-in world, weather, hydrology, foliage, PCG, ecology, and destruction subsystems under one deterministic `step()` call and `PhysicalFieldBus` bridge.

## Subsystems and headers

| Area | Module (`OrraMetal/Engine/World/`) | Config (`Engine/Config/World/`) |
|---|---|---|
| Weather Core | `Weather/Frontier/AtmosphericWeatherCore.hpp` (`AtmosphericWeatherDirector`) | `Weather/Frontier/atmospheric_weather_core_config.json` |
| Precipitation & Snow | `Weather/Frontier/PrecipitationSnowAndLensOptics.hpp` (`PrecipitationSnowAndLensEngine`) | `Weather/Frontier/precipitation_snow_and_lens_optics_config.json` |
| Lightning & Thunder | `Weather/Frontier/AtmosphericElectricityAndThunder.hpp` (`AtmosphericElectricityEngine`) | `Weather/Frontier/atmospheric_electricity_and_thunder_config.json` |
| Landscape Layers | `OpenWorld/LandscapeLayersAndTerrainMeshBlend.hpp` (`LandscapeLayerStackEngine`) | `OpenWorld/landscape_layers_and_terrain_mesh_blend_config.json` |
| Data Layers & Desire Paths | `OpenWorld/WorldDataLayersOfpaAndDesirePaths.hpp` | `OpenWorld/world_data_layers_ofpa_and_desire_paths_config.json` |
| Hydrology & Water | `OpenWorld/HydrologicalWaterBodiesEngine.hpp` (`HydrologicalWaterSystem`) | `OpenWorld/hydrological_water_bodies_engine_config.json` |
| Biomes & Vistas | `OpenWorld/BiomeComposerVistaDirectorAndZoneVolumes.hpp` (`OpenWorldCraftingDirector`) | `OpenWorld/biome_composer_vista_director_and_zone_volumes_config.json` |
| Foliage & Vegetation | `Foliage/FoliageAndVegetationEngine.hpp` (`FoliageAndVegetationSystem`) | `Foliage/foliage_and_vegetation_engine_config.json` |
| PCG & Splines | `PCG/WorldPcgAndSplineGraph.hpp` (`SplineNetworkAndCarver`) | `PCG/world_pcg_and_spline_graph_config.json` |
| Ecology / Erosion / Placement / Arch / Destruction | `Planetary/`, `Terrain/Volumetric/TerrainSvtAndErosion.hpp`, `Placement/`, `Architecture/`, `Destruction/` | Mirrored configs under `World/` |

## Enabling groups cleanly

All 14 toggles default to `false` (`0 B` until enabled). Enable single subsystems (`enableWeatherCore()`, `enableHydrology()`, `enableFoliage()`, etc.) or use the composite helpers:

- `enableFullWeather()` — enables `AtmosphericWeatherCore`, `PrecipitationSnowAndLensOptics`, and `AtmosphericElectricityAndThunder`.
- `enableFullOpenWorld()` — enables `LandscapeLayersAndTerrainMeshBlend`, `WorldDataLayersOfpaAndDesirePaths`, `HydrologicalWaterBodiesEngine`, `BiomeComposerVistaDirectorAndZoneVolumes`, `FoliageAndVegetationEngine`, and `WorldPcgAndSplineGraph`.
- `enableLivingWorld()` — enables full weather, full open world, planetary ecology, terrain erosion, procedural placement, load-bearing architecture, and destruction.

## Stepping and sampling the environment

```cpp
#include "Engine/API/WorldAndWeatherStudio.hpp"
using namespace engine::api;

WorldAndWeatherStudio world;
(void)world.initialize(configs);
(void)world.enableFullWeather();
(void)world.enableFullOpenWorld();
world.bindPhysicalFieldBus(&fieldBus);

WorldStepInput in{};
in.focusPosM = engine::units::Pos3Meters{ 120.0f, 45.0f, 1.7f };
WorldStepSummary summary = world.step(engine::units::Seconds{ 1.0f / 60.0f }, in);

// Unified point query across weather, snow, water flow, biome, foliage & terrain:
WorldEnvironmentSample env = world.sampleEnvironment(in.focusPosM);
```

When `sync_weather_to_precipitation`, `sync_weather_to_lightning`, and `sync_weather_to_foliage` are true, `world.step()` automatically synchronizes wind, rain rate, temperature, storm charge, and gusts across all active weather and vegetation systems.

## Single-call traversal fan-out (`stampTraversal()`)

Record footsteps, hooves, or vehicle wheels once and fan out into deformable snow, persistent desire-path wear, and interactive foliage trampling:

```cpp
auto rep = world.stampTraversal(
    engine::units::Pos3Meters{ 120.0f, 45.0f, 0.0f },
    engine::units::Meters{ 0.18f },
    /*loadKg=*/ 62.0f,
    /*isFootstep=*/ true,
    /*velocityMps=*/ simd_float2{ 3.2f, 0.0f });
```

`stampTraversal()` reads live rain/shoreline wetness and local temperature from `WeatherCore` and `Hydrology`, scales snow compression depth by `sqrt(loadKg / default_trample_reference_load_kg)`, stamps `kStampFoot` or `kStampWheel` into desire paths, and pushes a crush/bend stamper into `FoliageAndVegetationSystem`.

For directed weather events, call `triggerLightningStrike(targetPosM, ...)` when `AtmosphericElectricityEngine` is active; it injects electromagnetic and acoustic blast impulses onto `PhysicalFieldBus`.

## `PhysicalFieldBus` weather, water, and foliage coupling

With `publish_to_physical_field_bus: true` and `bindPhysicalFieldBus(&bus)` (wired automatically by `OrraEngine`), `WorldAndWeatherStudio` publishes to three shared channels every step:

- `pfb.velocity_pressure`: storm gusts, vortex winds, lightning shock impulses, and waterfall mist/drag impulses.
- `pfb.thermal_phase`: ambient temperature (K), rain rate (mm/hr), and wind speed for AI senses, Groom wetness, and 48-mode physical decay catalysts.
- `pfb.surface_liquid`: rain deposits, snowmelt runoff liters, and river/coastal shoreline wetting.

Downstream Studios consume these automatically during `OrraEngine::stepFrame()`: `PhysicsStudio` reads wind/liquid/decay catalysts, `CharacterMotionAndBioStudio` drives wet/windy hair in `GroomAndHairEngine`, `AiAndGameplayStudio` dampens sight/hearing in storms, and `AudioStudio` switches `Air` <-> `Water`/`Seawater` when the listener submerges below `HydrologicalWaterSystem::sampleFlowAtWorldXY`.

## Testing and benching

- Interactive bench lab (no game launch required): `bench { lab: "weather", settings: true }`.
- Engine tests: `WorldAndWeatherStudioTest`, `AtmosphericWeatherCoreTest`, `PrecipitationSnowAndLensOpticsTest`, `AtmosphericElectricityAndThunderTest`, `LandscapeLayersAndTerrainMeshBlendTest`, `WorldDataLayersOfpaAndDesirePathsTest`, `HydrologicalWaterBodiesEngineTest`, `BiomeComposerVistaDirectorAndZoneVolumesTest`, `FoliageAndVegetationEngineTest`, `WorldPcgAndSplineGraphTest`.
- For Saint Orra's live city coordinates, review-session clock, and street probes, see the `city-and-weather` skill.
