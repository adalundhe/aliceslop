#pragma once

#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Core/Units.hpp"

// Frontier Weather (3)
#include "Engine/World/Weather/Frontier/AtmosphericElectricityAndThunder.hpp"
#include "Engine/World/Weather/Frontier/AtmosphericWeatherCore.hpp"
#include "Engine/World/Weather/Frontier/PrecipitationSnowAndLensOptics.hpp"

// Decima-Class Open-World Crafting (4)
#include "Engine/World/OpenWorld/BiomeComposerVistaDirectorAndZoneVolumes.hpp"
#include "Engine/World/OpenWorld/HydrologicalWaterBodiesEngine.hpp"
#include "Engine/World/OpenWorld/LandscapeLayersAndTerrainMeshBlend.hpp"
#include "Engine/World/OpenWorld/WorldDataLayersOfpaAndDesirePaths.hpp"

// Foliage, PCG, Planetary Ecology, Volumetric Terrain/Erosion, Placement, Architecture & Destruction (7)
#include "Engine/World/Architecture/LoadBearingArchitecture.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"
#include "Engine/World/Foliage/FoliageAndVegetationEngine.hpp"
#include "Engine/World/PCG/WorldPcgAndSplineGraph.hpp"
#include "Engine/World/Placement/ProceduralPlacement.h"
#if defined( __OBJC__ ) && defined( __APPLE__ )
#include "Engine/World/Placement/ProceduralPlacement.hpp"
#endif
#include "Engine/World/Planetary/PlanetaryAndLivingEcology.hpp"
#include "Engine/World/Terrain/Volumetric/TerrainSvtAndErosion.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <limits>
#include <memory>
#include <simd/simd.h>
#include <string>
#include <string_view>
#include <utility>

namespace engine::api {

// ============================================================================
// Strict Engine-Only Config Schema
// (`Engine/Config/API/world_and_weather_studio_config.json`)
// ============================================================================
struct WorldAndWeatherStudioConfig {
	uint32_t schemaVersion = 1u;
	uint64_t defaultWorldSeed = 1337u;
	float defaultDesirePathDaysPerSimSec = 0.001f;
	float defaultStormCloudAltitudeM = 4500.0f;
	float defaultTrampleReferenceLoadKg = 75.0f;
	float defaultSnowStampMaxDepthM = 0.14f;
	float defaultSnowStampRimRatio = 0.55f;
	float defaultFoliageTrampleVelocityMps = 2.2f;
	bool syncWeatherToPrecipitation = true;
	bool syncWeatherToLightning = true;
	bool syncWeatherToFoliage = true;
	bool publishToPhysicalFieldBus = true;
	bool clearTransientStampsAfterStep = true;
	bool enableWeatherCore = false;
	bool enablePrecipitation = false;
	bool enableLightning = false;
	bool enableLandscape = false;
	bool enableWorldDataLayers = false;
	bool enableHydrology = false;
	bool enableBiomes = false;
	bool enableFoliage = false;
	bool enableWorldPcg = false;
	bool enablePlanetaryEcology = false;
	bool enableTerrainErosion = false;
	bool enableProceduralPlacement = false;
	bool enableArchitecture = false;
	bool enableDestruction = false;

	[[nodiscard]] static engine::core::ConfigResult<WorldAndWeatherStudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		WorldAndWeatherStudioConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.defaultWorldSeed = static_cast<uint64_t>(
			r.requireInt64( "default_world_seed", 0ll, std::numeric_limits<int64_t>::max() ) );
		cfg.defaultDesirePathDaysPerSimSec =
			r.requireFloat( "default_desire_path_days_per_sim_sec", 0.0f, 10.0f );
		cfg.defaultStormCloudAltitudeM = r.requireFloat( "default_storm_cloud_altitude_m", 100.0f, 20000.0f );
		cfg.defaultTrampleReferenceLoadKg =
			r.requireFloat( "default_trample_reference_load_kg", 1.0f, 100000.0f );
		cfg.defaultSnowStampMaxDepthM = r.requireFloat( "default_snow_stamp_max_depth_m", 0.005f, 4.0f );
		cfg.defaultSnowStampRimRatio = r.requireFloat( "default_snow_stamp_rim_ratio", 0.0f, 2.0f );
		cfg.defaultFoliageTrampleVelocityMps =
			r.requireFloat( "default_foliage_trample_velocity_mps", 0.0f, 50.0f );
		cfg.syncWeatherToPrecipitation = r.requireBool( "sync_weather_to_precipitation" );
		cfg.syncWeatherToLightning = r.requireBool( "sync_weather_to_lightning" );
		cfg.syncWeatherToFoliage = r.requireBool( "sync_weather_to_foliage" );
		cfg.publishToPhysicalFieldBus = r.requireBool( "publish_to_physical_field_bus" );
		cfg.clearTransientStampsAfterStep = r.requireBool( "clear_transient_stamps_after_step" );
		cfg.enableWeatherCore = r.requireBool( "enable_weather_core" );
		cfg.enablePrecipitation = r.requireBool( "enable_precipitation" );
		cfg.enableLightning = r.requireBool( "enable_lightning" );
		cfg.enableLandscape = r.requireBool( "enable_landscape" );
		cfg.enableWorldDataLayers = r.requireBool( "enable_world_data_layers" );
		cfg.enableHydrology = r.requireBool( "enable_hydrology" );
		cfg.enableBiomes = r.requireBool( "enable_biomes" );
		cfg.enableFoliage = r.requireBool( "enable_foliage" );
		cfg.enableWorldPcg = r.requireBool( "enable_world_pcg" );
		cfg.enablePlanetaryEcology = r.requireBool( "enable_planetary_ecology" );
		cfg.enableTerrainErosion = r.requireBool( "enable_terrain_erosion" );
		cfg.enableProceduralPlacement = r.requireBool( "enable_procedural_placement" );
		cfg.enableArchitecture = r.requireBool( "enable_architecture" );
		cfg.enableDestruction = r.requireBool( "enable_destruction" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<WorldAndWeatherStudioConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<WorldAndWeatherStudioConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const WorldAndWeatherStudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<WorldAndWeatherStudioConfig>( "API/WorldAndWeatherStudio" );
	}
};

#if !( defined( __OBJC__ ) && defined( __APPLE__ ) )
// Pure-C++20 host state mirror for ProceduralPlacement when Metal/ObjC++ headers are unavailable.
struct ProceduralPlacementHostState {
	uint32_t gridRes = 32u;
	uint32_t maxActiveCells = 128u;
	uint32_t maxLayers = 8u;
	uint32_t maxTotalInstances = 131072u;
	uint32_t maxReadback = 4096u;
	bool initialized = false;

	[[nodiscard]] static engine::core::ConfigResult<ProceduralPlacementHostState>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		ProceduralPlacementHostState cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.gridRes = r.requireUint( "grid_res", 4u, 256u );
		cfg.maxActiveCells = r.requireUint( "max_active_cells", 1u, 4096u );
		cfg.maxLayers = r.requireUint( "max_layers", 1u, engine::world::placement::kPlacementMaxLayers );
		cfg.maxTotalInstances = r.requireUint( "max_total_instances", 64u, 4194304u );
		cfg.maxReadback = r.requireUint( "max_readback", 16u, 65536u );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ProceduralPlacementHostState>( std::move( st ).error() );
		}
		cfg.initialized = true;
		return engine::core::configOk<ProceduralPlacementHostState>( cfg );
	}
};
#endif

// ============================================================================
// Unit-Safe Step, Query, Storm, Traversal & Lightning Value Types
// ============================================================================
struct WorldStepInput {
	engine::units::Pos3Meters focusPosM{ 0.0f, 0.0f, 1.7f };
	simd_float3 cameraForward{ 1.0f, 0.0f, 0.0f };
	simd_float3 cameraUp{ 0.0f, 0.0f, 1.0f };
	float desirePathDeltaDaysOverride = -1.0f; // < 0 uses dt * config.defaultDesirePathDaysPerSimSec
	float groundHeightFallbackM = 0.0f;
	bool advanceHydrology = true;
	bool advancePlanetary = true;
	bool publishToFieldBus = true;
};

struct WorldStepSummary {
	bool stepped = false;
	float dtSec = 0.0f;
	double totalSimTimeSec = 0.0;
	bool weatherCoreStepped = false;
	bool precipitationStepped = false;
	bool lightningStepped = false;
	bool hydrologyStepped = false;
	bool foliageStepped = false;
	bool desirePathsStepped = false;
	bool planetaryStepped = false;
	bool destructionUpdated = false;
	uint32_t weatherBusImpulsesPushed = 0u;
	uint32_t precipHailImpacts = 0u;
	uint32_t precipRainDeposits = 0u;
	double precipMeltwaterExportedLiters = 0.0;
	uint32_t activeLightningBolts = 0u;
	uint32_t lightningBusImpulsesPushed = 0u;
	uint32_t hydrologyShorelineDepositsPushed = 0u;
	uint32_t hydrologyWaterfallImpulsesPushed = 0u;
	uint32_t landscapeDirtyTiles = 0u;
	uint32_t desirePathStampsApplied = 0u;
	uint32_t planetarySubsteps = 0u;
	uint32_t destructionStructureCount = 0u;
};

struct WorldEnvironmentSample {
	engine::units::Pos3Meters queryPosM{};

	// Atmosphere, Wind, Precipitation & Shelter
	bool hasWeather = false;
	engine::units::Vel3Mps windMps = engine::units::Vel3Mps::zero();
	float gustTurbulenceMps = 0.0f;
	float temperatureK = 288.15f;
	float dewPointK = 280.0f;
	float relativeHumidity01 = 0.5f;
	float barometricPressurePa = 101325.0f;
	float rainRateMmHr = 0.0f;
	float snowRateMmHr = 0.0f;
	float hailRateMmHr = 0.0f;
	float fogExtinctionPerM = 0.0f;
	float visibilityM = 50000.0f;
	float skyExposure01 = 1.0f;
	float canopyPorosity01 = 1.0f;
	float windbreakShelter01 = 0.0f;
	bool isIndoorSheltered = false;
	engine::world::weather::WeatherStateKind weatherState = engine::world::weather::kWeatherStateClear;
	engine::world::weather::FogRegime fogRegime = engine::world::weather::kFogRegimeClear;

	// Deformable Snow & Glaze Ice Surface
	bool hasSnowSurface = false;
	float snowDepthM = 0.0f;
	float snowCompactedDepthM = 0.0f;
	float snowDensityKgM3 = 100.0f;
	float glazeIceMm = 0.0f;
	float snowFootingFriction = 0.75f;

	// Hydrological Water Body Flow & Shoreline Wetness
	bool hasWater = false;
	bool isSubmerged = false;
	float waterSurfaceZM = 0.0f;
	float waterDepthM = 0.0f;
	simd_float2 waterVelocityMps{ 0.0f, 0.0f };
	float waterFoam01 = 0.0f;
	float wetShoreline01 = 0.0f;
	uint32_t waterBodyKind = engine::world::openworld::kWaterBodyNone;

	// Terrain Elevation & Narrow-Band SDF
	bool hasTerrain = false;
	float terrainHeightM = 0.0f;
	float terrainSdf3DM = 0.0f;
	uint32_t terrainMaterialId = 0u;

	// Biome, Ecotone & Environment Soundscape Zone
	bool hasBiome = false;
	uint32_t primaryBiomeId = 0u;
	uint32_t secondaryBiomeId = 0u;
	float primaryBiomeWeight01 = 1.0f;
	float ecotoneBlend01 = 0.0f;
	bool isInEcotone = false;
	uint32_t primarySoundscapeId = 1u;
	uint32_t secondarySoundscapeId = 1u;
	float soundscapeBlend01 = 0.0f;
	float reverbRt60Sec = 0.35f;
	float reverbWet01 = 0.12f;

	// Desire-Path Wear & Foliage Trample
	bool hasDesirePath = false;
	float desirePathWear01 = 0.0f;
	float desirePathRutDepthM = 0.0f;
	float desirePathTraction = 0.95f;
	uint32_t footstepSurfaceTag = engine::world::openworld::kSurfGrass;

	bool hasFoliage = false;
	float foliageBend01 = 0.0f;
	float foliageCrushPermanent01 = 0.0f;
	float foliageScorch01 = 0.0f;
};

struct StormProfile {
	engine::world::weather::WeatherStateKind state = engine::world::weather::kWeatherStateSupercellThunderstorm;
	engine::world::weather::FogRegime fogRegime = engine::world::weather::kFogRegimeClear;
	bool overrideFogRegime = false;
	bool useExplicitForcing = false;
	engine::units::Vel3Mps windMps = engine::units::Vel3Mps::zero();
	float temperatureK = 285.15f;
	float relativeHumidity01 = 0.88f;
	float barometricPressurePa = 99400.0f;
	float rainRateMmHr = 24.0f;
	float snowRateMmHr = 0.0f;
	float hailRateMmHr = 2.0f;
	float cloudCoverage01 = 0.95f;
	float lightningChargeScale = 1.0f;
	engine::units::Pos3Meters stormCenterM{};

	[[nodiscard]] static StormProfile clearSkies() noexcept {
		StormProfile p{};
		p.state = engine::world::weather::kWeatherStateClear;
		p.fogRegime = engine::world::weather::kFogRegimeClear;
		p.lightningChargeScale = 0.05f;
		return p;
	}

	[[nodiscard]] static StormProfile coastalDownpour() noexcept {
		StormProfile p{};
		p.state = engine::world::weather::kWeatherStateDownpour;
		p.fogRegime = engine::world::weather::kFogRegimeAdvectionSeaFog;
		p.overrideFogRegime = true;
		p.lightningChargeScale = 0.65f;
		return p;
	}

	[[nodiscard]] static StormProfile supercellThunderstorm() noexcept {
		StormProfile p{};
		p.state = engine::world::weather::kWeatherStateSupercellThunderstorm;
		p.fogRegime = engine::world::weather::kFogRegimeClear;
		p.lightningChargeScale = 1.35f;
		return p;
	}

	[[nodiscard]] static StormProfile winterBlizzard() noexcept {
		StormProfile p{};
		p.state = engine::world::weather::kWeatherStateWhiteoutBlizzard;
		p.fogRegime = engine::world::weather::kFogRegimeWhiteoutBlizzard;
		p.lightningChargeScale = 0.15f;
		return p;
	}

	[[nodiscard]] static StormProfile
	customForcing( engine::units::Vel3Mps wind, float tempK, float rh01, float pressurePa, float rainMmHr,
				   float snowMmHr = 0.0f, float hailMmHr = 0.0f, float cloudCover01 = 0.85f,
				   engine::world::weather::FogRegime fog = engine::world::weather::kFogRegimeClear,
				   float chargeScale = 1.0f,
				   engine::units::Pos3Meters stormCenter = engine::units::Pos3Meters::origin() ) noexcept {
		StormProfile p{};
		p.useExplicitForcing = true;
		p.windMps = wind;
		p.temperatureK = tempK;
		p.relativeHumidity01 = rh01;
		p.barometricPressurePa = pressurePa;
		p.rainRateMmHr = rainMmHr;
		p.snowRateMmHr = snowMmHr;
		p.hailRateMmHr = hailMmHr;
		p.cloudCoverage01 = cloudCover01;
		p.fogRegime = fog;
		p.lightningChargeScale = chargeScale;
		p.stormCenterM = stormCenter;
		return p;
	}
};

struct TraversalStampReport {
	bool snowStamped = false;
	bool desirePathStamped = false;
	bool foliageStamped = false;
	uint32_t subsystemsStamped = 0u;
};

struct LightningStrikeResult {
	uint32_t boltId = engine::world::weather::kAeInvalidBoltId;
	float peakCurrentKA = 0.0f;
	float blastEnergyJ = 0.0f;
	uint32_t segmentCount = 0u;
	bool pushedPressureImpulseToBus = false;
};

// ============================================================================
// WorldAndWeatherStudio: Studio #7 — Unified Zero-Cost Opt-In Facade Over
// Weather, Open-World Crafting, Foliage, PCG, Planetary Ecology, Volumetric
// Terrain/Erosion, Procedural Placement, Load-Bearing Architecture & Destruction
// ============================================================================
class WorldAndWeatherStudio {
	WorldAndWeatherStudioConfig studioCfg_{};
	engine::core::ConfigRegistry* registry_ = nullptr;
	engine::core::fields::PhysicalFieldBus* bus_ = nullptr;
	bool initialized_ = false;
	double simTimeSec_ = 0.0;
	uint32_t lastPublishedBoltId_ = 0u;
	float precipSnowOriginX_ = -32.0f;
	float precipSnowOriginY_ = -32.0f;

	// Loaded subsystem configs (populated lazily upon enable*())
	engine::world::weather::AtmosphericWeatherCoreConfig weatherCoreCfg_{};
	engine::world::weather::PrecipitationSnowAndLensConfig precipCfg_{};
	engine::world::weather::AtmosphericElectricityConfig lightningCfg_{};
	engine::world::openworld::LandscapeLayersAndTerrainMeshBlendConfig landscapeCfg_{};
	engine::world::openworld::WorldDataLayersOfpaConfig worldDataLayersCfg_{};
	engine::world::openworld::HydrologicalWaterConfig hydrologyCfg_{};
	engine::world::openworld::OpenWorldCraftingConfig biomesCfg_{};
	engine::world::foliage::FoliageAndVegetationConfig foliageCfg_{};
	engine::world::pcg::WorldPcgAndSplineGraphConfig worldPcgCfg_{};
	engine::world::planetary::PlanetaryAndLivingEcologyConfig planetaryCfg_{};
	engine::world::terrain::volumetric::TerrainSvtAndErosionConfig terrainErosionCfg_{};
#if defined( __OBJC__ ) && defined( __APPLE__ )
	engine::world::placement::ProceduralPlacementConfig proceduralPlacementCfg_{};
	bool proceduralPlacementGpuReady_ = false;
#endif
	engine::world::architecture::LoadBearingArchitectureConfig architectureCfg_{};
	engine::world::destruction::DestructionSystemConfig destructionCfg_{};

	// Strictly zero-cost opt-in subsystem slots (nullptr = 0 B allocated, 0 tick cycles)
	std::unique_ptr<engine::world::weather::AtmosphericWeatherDirector> weatherCore_{};
	std::unique_ptr<engine::world::weather::PrecipitationSnowAndLensEngine> precipitation_{};
	std::unique_ptr<engine::world::weather::AtmosphericElectricityEngine> lightning_{};
	std::unique_ptr<engine::world::openworld::LandscapeLayerStackEngine> landscape_{};
	std::unique_ptr<engine::world::openworld::OfpaActorStoreAndDataLayerManager> worldDataLayers_{};
	std::unique_ptr<engine::world::openworld::LivingWorldDesirePathAndCampEngine> desirePaths_{};
	std::unique_ptr<engine::world::openworld::HydrologicalWaterSystem> hydrology_{};
	std::unique_ptr<engine::world::openworld::OpenWorldCraftingDirector> biomes_{};
	std::unique_ptr<engine::world::foliage::FoliageAndVegetationSystem> foliage_{};
	std::unique_ptr<engine::world::pcg::SplineNetworkAndCarver> worldPcg_{};
	std::unique_ptr<engine::world::pcg::WaveFunctionCollapse3D> wfcSolver_{};
	std::unique_ptr<engine::world::pcg::CityBlockPcgSubdivider> cityBlockSubdivider_{};
	std::unique_ptr<engine::world::planetary::PlanetaryAndLivingEcologySystem> planetary_{};
	std::unique_ptr<engine::world::terrain::volumetric::SvtPageCache> terrainErosion_{};
#if defined( __OBJC__ ) && defined( __APPLE__ )
	std::unique_ptr<engine::world::placement::ProceduralPlacementPipeline> proceduralPlacement_{};
#else
	std::unique_ptr<ProceduralPlacementHostState> proceduralPlacement_{};
#endif
	std::unique_ptr<engine::world::architecture::LoadBearingArchitectureEngine> architecture_{};
	std::unique_ptr<engine::world::destruction::DestructionWorld> destruction_{};

	[[nodiscard]] static bool isFinite3( simd_float3 v ) noexcept {
		return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
	}

	template <class T> [[nodiscard]] StudioResult<T> notInitializedErr( std::string_view sub ) const {
		return studioErr<T>( StudioError{
			StudioErrorCode::NotInitialized,
			std::string( sub ),
			"WorldAndWeatherStudio::initialize() must succeed before calling this API",
		} );
	}

	void detachAllFromPhysicalFieldBus() noexcept {
		if ( weatherCore_ != nullptr ) {
			weatherCore_->detachFromBus();
		}
		if ( hydrology_ != nullptr ) {
			hydrology_->detachFromPhysicalFieldBus();
		}
		if ( planetary_ != nullptr ) {
			planetary_->detachFromFieldBus();
		}
	}

	void attachAllActiveToPhysicalFieldBus() noexcept {
		if ( bus_ == nullptr ) {
			return;
		}
		if ( weatherCore_ != nullptr && weatherCore_->isActive() ) {
			(void)weatherCore_->attachToBus( *bus_ );
		}
		if ( hydrology_ != nullptr && hydrology_->isEnabled() ) {
			(void)hydrology_->attachToPhysicalFieldBus( *bus_ );
		}
		if ( planetary_ != nullptr && planetary_->isEnabled() ) {
			(void)planetary_->attachToFieldBus( *bus_ );
		}
	}

	void syncSnowGridOriginFromConfig() noexcept {
		if ( precipitation_ == nullptr ) {
			return;
		}
		const auto u = engine::world::weather::makeDefaultStepUniforms( precipitation_->config() );
		precipSnowOriginX_ = u.snowOriginX;
		precipSnowOriginY_ = u.snowOriginY;
	}

public:
	WorldAndWeatherStudio() noexcept = default;
	WorldAndWeatherStudio( const WorldAndWeatherStudio& ) = delete;
	WorldAndWeatherStudio& operator=( const WorldAndWeatherStudio& ) = delete;
	WorldAndWeatherStudio( WorldAndWeatherStudio&& ) = delete;
	WorldAndWeatherStudio& operator=( WorldAndWeatherStudio&& ) = delete;

	~WorldAndWeatherStudio() noexcept { shutdown(); }

	// ========================================================================
	// Lifecycle & PhysicalFieldBus Wiring (RAII Detachment Guaranteed)
	// ========================================================================

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( engine::core::ConfigRegistry& registry ) {
		shutdown();
		auto cfgRes = WorldAndWeatherStudioConfig::loadDefaultConfig( registry );
		if ( !cfgRes ) {
			return studioConfigErr<engine::fx::Unit>( "WorldAndWeatherStudio", std::move( cfgRes ).error() );
		}

		studioCfg_ = *cfgRes.value();
		registry_ = &registry;
		initialized_ = true;
		simTimeSec_ = 0.0;
		lastPublishedBoltId_ = 0u;

		auto bootFlag = [&]( bool enabled, auto&& fn ) -> StudioResult<engine::fx::Unit> {
			if ( !enabled ) {
				return studioOk( engine::fx::Unit{} );
			}
			auto r = fn();
			if ( !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
			return studioOk( engine::fx::Unit{} );
		};

		if ( auto r = bootFlag( studioCfg_.enableWeatherCore, [&] { return enableWeatherCore(); } ); !r ) {
			return r;
		}
		if ( auto r = bootFlag( studioCfg_.enablePrecipitation, [&] { return enablePrecipitation(); } ); !r ) {
			return r;
		}
		if ( auto r = bootFlag( studioCfg_.enableLightning, [&] { return enableLightning(); } ); !r ) {
			return r;
		}
		if ( auto r = bootFlag( studioCfg_.enableLandscape, [&] { return enableLandscape(); } ); !r ) {
			return r;
		}
		if ( auto r = bootFlag( studioCfg_.enableWorldDataLayers, [&] { return enableWorldDataLayers(); } );
			 !r ) {
			return r;
		}
		if ( auto r = bootFlag( studioCfg_.enableHydrology, [&] { return enableHydrology(); } ); !r ) {
			return r;
		}
		if ( auto r = bootFlag( studioCfg_.enableBiomes, [&] { return enableBiomes(); } ); !r ) {
			return r;
		}
		if ( auto r = bootFlag( studioCfg_.enableFoliage, [&] { return enableFoliage(); } ); !r ) {
			return r;
		}
		if ( auto r = bootFlag( studioCfg_.enableWorldPcg, [&] { return enableWorldPcg(); } ); !r ) {
			return r;
		}
		if ( auto r = bootFlag( studioCfg_.enablePlanetaryEcology, [&] { return enablePlanetaryEcology(); } );
			 !r ) {
			return r;
		}
		if ( auto r = bootFlag( studioCfg_.enableTerrainErosion, [&] { return enableTerrainErosion(); } ); !r ) {
			return r;
		}
		if ( auto r = bootFlag( studioCfg_.enableProceduralPlacement, [&] { return enableProceduralPlacement(); } );
			 !r ) {
			return r;
		}
		if ( auto r = bootFlag( studioCfg_.enableArchitecture, [&] { return enableArchitecture(); } ); !r ) {
			return r;
		}
		if ( auto r = bootFlag( studioCfg_.enableDestruction, [&] { return enableDestruction(); } ); !r ) {
			return r;
		}

		return studioOk( engine::fx::Unit{} );
	}

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( CoreStudio& core ) {
		if ( !core.isInitialized() ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::NotInitialized,
				"WorldAndWeatherStudio",
				"CoreStudio must be initialized before initializing WorldAndWeatherStudio",
			} );
		}
		return initialize( core.configs() );
	}

	void shutdown() noexcept {
		detachAllFromPhysicalFieldBus();
		bus_ = nullptr;

		destruction_.reset();
		architecture_.reset();
		proceduralPlacement_.reset();
#if defined( __OBJC__ ) && defined( __APPLE__ )
		proceduralPlacementGpuReady_ = false;
#endif
		terrainErosion_.reset();
		if ( planetary_ != nullptr ) {
			planetary_->shutdown();
			planetary_.reset();
		}
		cityBlockSubdivider_.reset();
		wfcSolver_.reset();
		worldPcg_.reset();
		foliage_.reset();
		biomes_.reset();
		hydrology_.reset();
		desirePaths_.reset();
		worldDataLayers_.reset();
		landscape_.reset();
		lightning_.reset();
		if ( precipitation_ != nullptr ) {
			precipitation_->shutdown();
			precipitation_.reset();
		}
		if ( weatherCore_ != nullptr ) {
			weatherCore_->shutdown();
			weatherCore_.reset();
		}

		registry_ = nullptr;
		initialized_ = false;
		simTimeSec_ = 0.0;
		lastPublishedBoltId_ = 0u;
	}

	// Binds (or unbinds with nullptr) the shared PhysicalFieldBus across all active bus-capable
	// subsystems and remembers the bus so subsystems enabled later auto-attach seamlessly.
	void bindPhysicalFieldBus( engine::core::fields::PhysicalFieldBus* bus ) noexcept {
		detachAllFromPhysicalFieldBus();
		bus_ = bus;
		attachAllActiveToPhysicalFieldBus();
	}

	[[nodiscard]] engine::core::fields::PhysicalFieldBus* physicalFieldBus() noexcept { return bus_; }
	[[nodiscard]] const engine::core::fields::PhysicalFieldBus* physicalFieldBus() const noexcept { return bus_; }
	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] double simulationTimeSec() const noexcept { return simTimeSec_; }
	[[nodiscard]] const WorldAndWeatherStudioConfig& config() const noexcept { return studioCfg_; }

	[[nodiscard]] uint32_t activeSubsystemCount() const noexcept {
		uint32_t n = 0u;
		n += static_cast<uint32_t>( hasWeatherCore() );
		n += static_cast<uint32_t>( hasPrecipitation() );
		n += static_cast<uint32_t>( hasLightning() );
		n += static_cast<uint32_t>( hasLandscape() );
		n += static_cast<uint32_t>( hasWorldDataLayers() );
		n += static_cast<uint32_t>( hasHydrology() );
		n += static_cast<uint32_t>( hasBiomes() );
		n += static_cast<uint32_t>( hasFoliage() );
		n += static_cast<uint32_t>( hasWorldPcg() );
		n += static_cast<uint32_t>( hasPlanetaryEcology() );
		n += static_cast<uint32_t>( hasTerrainErosion() );
		n += static_cast<uint32_t>( hasProceduralPlacement() );
		n += static_cast<uint32_t>( hasArchitecture() );
		n += static_cast<uint32_t>( hasDestruction() );
		return n;
	}

	// ========================================================================
	// Zero-Cost Opt-In Lazy Subsystem Activators (Idempotent, Strict Config)
	// ========================================================================

	// 1. Atmospheric Weather Core
	[[nodiscard]] StudioResult<engine::world::weather::AtmosphericWeatherDirector*> enableWeatherCore() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::weather::AtmosphericWeatherDirector*>(
				"WorldAndWeatherStudio.WeatherCore" );
		}
		if ( weatherCore_ != nullptr ) {
			return studioOk( weatherCore_.get() );
		}
		auto cfgRes = engine::world::weather::AtmosphericWeatherCoreConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::weather::AtmosphericWeatherDirector*>(
				"WorldAndWeatherStudio.WeatherCore", std::move( cfgRes ).error() );
		}
		if ( !cfgRes.value()->enabled ) {
			return studioErr<engine::world::weather::AtmosphericWeatherDirector*>( StudioError{
				StudioErrorCode::WeatherFailure,
				"WorldAndWeatherStudio.WeatherCore",
				"AtmosphericWeatherCore config has enabled=false",
			} );
		}
		weatherCoreCfg_ = *cfgRes.value();
		auto ptr = std::make_unique<engine::world::weather::AtmosphericWeatherDirector>();
		ptr->initialize( weatherCoreCfg_ );
		if ( !ptr->isActive() ) {
			return studioErr<engine::world::weather::AtmosphericWeatherDirector*>( StudioError{
				StudioErrorCode::WeatherFailure,
				"WorldAndWeatherStudio.WeatherCore",
				"AtmosphericWeatherDirector failed to activate",
			} );
		}
		if ( bus_ != nullptr ) {
			(void)ptr->attachToBus( *bus_ );
		}
		weatherCore_ = std::move( ptr );
		return studioOk( weatherCore_.get() );
	}

	// 2. Precipitation, Deformable Snow, Glaze Ice & Lens Optics
	[[nodiscard]] StudioResult<engine::world::weather::PrecipitationSnowAndLensEngine*> enablePrecipitation() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::weather::PrecipitationSnowAndLensEngine*>(
				"WorldAndWeatherStudio.Precipitation" );
		}
		if ( precipitation_ != nullptr ) {
			return studioOk( precipitation_.get() );
		}
		auto cfgRes = engine::world::weather::PrecipitationSnowAndLensConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::weather::PrecipitationSnowAndLensEngine*>(
				"WorldAndWeatherStudio.Precipitation", std::move( cfgRes ).error() );
		}
		if ( !cfgRes.value()->enabled ) {
			return studioErr<engine::world::weather::PrecipitationSnowAndLensEngine*>( StudioError{
				StudioErrorCode::WeatherFailure,
				"WorldAndWeatherStudio.Precipitation",
				"PrecipitationSnowAndLensOptics config has enabled=false",
			} );
		}
		precipCfg_ = *cfgRes.value();
		auto ptr = std::make_unique<engine::world::weather::PrecipitationSnowAndLensEngine>();
		ptr->initialize( precipCfg_ );
		if ( !ptr->isActive() ) {
			return studioErr<engine::world::weather::PrecipitationSnowAndLensEngine*>( StudioError{
				StudioErrorCode::WeatherFailure,
				"WorldAndWeatherStudio.Precipitation",
				"PrecipitationSnowAndLensEngine failed to activate",
			} );
		}
		precipitation_ = std::move( ptr );
		syncSnowGridOriginFromConfig();
		return studioOk( precipitation_.get() );
	}

	// 3. Atmospheric Electricity, Stepped-Leader Lightning & Nonlinear Thunder
	[[nodiscard]] StudioResult<engine::world::weather::AtmosphericElectricityEngine*> enableLightning() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::weather::AtmosphericElectricityEngine*>(
				"WorldAndWeatherStudio.Lightning" );
		}
		if ( lightning_ != nullptr ) {
			return studioOk( lightning_.get() );
		}
		auto cfgRes = engine::world::weather::AtmosphericElectricityConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::weather::AtmosphericElectricityEngine*>(
				"WorldAndWeatherStudio.Lightning", std::move( cfgRes ).error() );
		}
		if ( !cfgRes.value()->enabled ) {
			return studioErr<engine::world::weather::AtmosphericElectricityEngine*>( StudioError{
				StudioErrorCode::WeatherFailure,
				"WorldAndWeatherStudio.Lightning",
				"AtmosphericElectricityAndThunder config has enabled=false",
			} );
		}
		lightningCfg_ = *cfgRes.value();
		auto ptr = std::make_unique<engine::world::weather::AtmosphericElectricityEngine>();
		ptr->init( lightningCfg_ );
		if ( !ptr->isEnabled() ) {
			return studioErr<engine::world::weather::AtmosphericElectricityEngine*>( StudioError{
				StudioErrorCode::WeatherFailure,
				"WorldAndWeatherStudio.Lightning",
				"AtmosphericElectricityEngine failed to activate",
			} );
		}
		lightning_ = std::move( ptr );
		return studioOk( lightning_.get() );
	}

	// 4. Non-Destructive Landscape Layers & Terrain Mesh Skirt Blending
	[[nodiscard]] StudioResult<engine::world::openworld::LandscapeLayerStackEngine*> enableLandscape() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::openworld::LandscapeLayerStackEngine*>(
				"WorldAndWeatherStudio.Landscape" );
		}
		if ( landscape_ != nullptr ) {
			return studioOk( landscape_.get() );
		}
		auto cfgRes =
			engine::world::openworld::LandscapeLayersAndTerrainMeshBlendConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::openworld::LandscapeLayerStackEngine*>(
				"WorldAndWeatherStudio.Landscape", std::move( cfgRes ).error() );
		}
		if ( !cfgRes.value()->enabled ) {
			return studioErr<engine::world::openworld::LandscapeLayerStackEngine*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.Landscape",
				"LandscapeLayersAndTerrainMeshBlend config has enabled=false",
			} );
		}
		landscapeCfg_ = *cfgRes.value();
		auto ptr = std::make_unique<engine::world::openworld::LandscapeLayerStackEngine>();
		ptr->configure( landscapeCfg_ );
		if ( !ptr->isEnabled() ) {
			return studioErr<engine::world::openworld::LandscapeLayerStackEngine*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.Landscape",
				"LandscapeLayerStackEngine failed to activate",
			} );
		}
		(void)ptr->initDefaultOrderedStack();
		landscape_ = std::move( ptr );
		return studioOk( landscape_.get() );
	}

	// 5. World Data Layers, OFPA Actor Store & Living Desire Paths / Settlements
	[[nodiscard]] StudioResult<engine::world::openworld::OfpaActorStoreAndDataLayerManager*>
	enableWorldDataLayers() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::openworld::OfpaActorStoreAndDataLayerManager*>(
				"WorldAndWeatherStudio.WorldDataLayers" );
		}
		if ( worldDataLayers_ != nullptr ) {
			return studioOk( worldDataLayers_.get() );
		}
		auto cfgRes = engine::world::openworld::WorldDataLayersOfpaConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::openworld::OfpaActorStoreAndDataLayerManager*>(
				"WorldAndWeatherStudio.WorldDataLayers", std::move( cfgRes ).error() );
		}
		if ( !cfgRes.value()->enabled ) {
			return studioErr<engine::world::openworld::OfpaActorStoreAndDataLayerManager*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.WorldDataLayers",
				"WorldDataLayersOfpaAndDesirePaths config has enabled=false",
			} );
		}
		worldDataLayersCfg_ = *cfgRes.value();
		auto ofpaPtr = std::make_unique<engine::world::openworld::OfpaActorStoreAndDataLayerManager>();
		ofpaPtr->init( worldDataLayersCfg_ );
		auto desirePtr = std::make_unique<engine::world::openworld::LivingWorldDesirePathAndCampEngine>();
		desirePtr->init( worldDataLayersCfg_ );
		if ( !ofpaPtr->isEnabled() || !desirePtr->isEnabled() ) {
			return studioErr<engine::world::openworld::OfpaActorStoreAndDataLayerManager*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.WorldDataLayers",
				"OFPA / DesirePath engines failed to activate",
			} );
		}
		worldDataLayers_ = std::move( ofpaPtr );
		desirePaths_ = std::move( desirePtr );
		return studioOk( worldDataLayers_.get() );
	}

	// 6. Connected Open-World Hydrological Water Bodies (Rivers, Lakes, Waterfalls, Ocean Swash)
	[[nodiscard]] StudioResult<engine::world::openworld::HydrologicalWaterSystem*> enableHydrology() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::openworld::HydrologicalWaterSystem*>(
				"WorldAndWeatherStudio.Hydrology" );
		}
		if ( hydrology_ != nullptr ) {
			return studioOk( hydrology_.get() );
		}
		auto cfgRes = engine::world::openworld::HydrologicalWaterConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::openworld::HydrologicalWaterSystem*>(
				"WorldAndWeatherStudio.Hydrology", std::move( cfgRes ).error() );
		}
		if ( !cfgRes.value()->enabled ) {
			return studioErr<engine::world::openworld::HydrologicalWaterSystem*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.Hydrology",
				"HydrologicalWaterBodiesEngine config has enabled=false",
			} );
		}
		hydrologyCfg_ = *cfgRes.value();
		auto ptr = std::make_unique<engine::world::openworld::HydrologicalWaterSystem>();
		ptr->configure( hydrologyCfg_ );
		if ( !ptr->isEnabled() ) {
			return studioErr<engine::world::openworld::HydrologicalWaterSystem*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.Hydrology",
				"HydrologicalWaterSystem failed to activate",
			} );
		}
		if ( bus_ != nullptr ) {
			(void)ptr->attachToPhysicalFieldBus( *bus_ );
		}
		hydrology_ = std::move( ptr );
		return studioOk( hydrology_.get() );
	}

	// 7. Biome Composer, Soft Ecotones, Vista Sightlines & Priority Environment Zone Volumes
	[[nodiscard]] StudioResult<engine::world::openworld::OpenWorldCraftingDirector*> enableBiomes() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::openworld::OpenWorldCraftingDirector*>(
				"WorldAndWeatherStudio.Biomes" );
		}
		if ( biomes_ != nullptr ) {
			return studioOk( biomes_.get() );
		}
		auto cfgRes = engine::world::openworld::OpenWorldCraftingConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::openworld::OpenWorldCraftingDirector*>(
				"WorldAndWeatherStudio.Biomes", std::move( cfgRes ).error() );
		}
		if ( !cfgRes.value()->enabled ) {
			return studioErr<engine::world::openworld::OpenWorldCraftingDirector*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.Biomes",
				"BiomeComposerVistaDirectorAndZoneVolumes config has enabled=false",
			} );
		}
		biomesCfg_ = *cfgRes.value();
		auto ptr = std::make_unique<engine::world::openworld::OpenWorldCraftingDirector>();
		ptr->init( biomesCfg_ );
		if ( !ptr->isEnabled() ) {
			return studioErr<engine::world::openworld::OpenWorldCraftingDirector*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.Biomes",
				"OpenWorldCraftingDirector failed to activate",
			} );
		}
		biomes_ = std::move( ptr );
		return studioOk( biomes_.get() );
	}

	// 8. Interactive Pivot-Painter Foliage, Trample Spring-Back, Fire & Octahedral Impostors
	[[nodiscard]] StudioResult<engine::world::foliage::FoliageAndVegetationSystem*> enableFoliage() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::foliage::FoliageAndVegetationSystem*>(
				"WorldAndWeatherStudio.Foliage" );
		}
		if ( foliage_ != nullptr ) {
			return studioOk( foliage_.get() );
		}
		auto cfgRes = engine::world::foliage::FoliageAndVegetationConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::foliage::FoliageAndVegetationSystem*>(
				"WorldAndWeatherStudio.Foliage", std::move( cfgRes ).error() );
		}
		if ( !cfgRes.value()->enabled ) {
			return studioErr<engine::world::foliage::FoliageAndVegetationSystem*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.Foliage",
				"FoliageAndVegetationEngine config has enabled=false",
			} );
		}
		foliageCfg_ = *cfgRes.value();
		auto ptr = std::make_unique<engine::world::foliage::FoliageAndVegetationSystem>();
		ptr->init( foliageCfg_ );
		if ( !ptr->isEnabled() ) {
			return studioErr<engine::world::foliage::FoliageAndVegetationSystem*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.Foliage",
				"FoliageAndVegetationSystem failed to activate",
			} );
		}
		foliage_ = std::move( ptr );
		return studioOk( foliage_.get() );
	}

	// 9. World PCG: Spline Network Carver, 3D WFC Solver & OBB City-Block Subdivider
	[[nodiscard]] StudioResult<engine::world::pcg::SplineNetworkAndCarver*> enableWorldPcg() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::pcg::SplineNetworkAndCarver*>(
				"WorldAndWeatherStudio.WorldPcg" );
		}
		if ( worldPcg_ != nullptr ) {
			return studioOk( worldPcg_.get() );
		}
		auto cfgRes = engine::world::pcg::WorldPcgAndSplineGraphConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::pcg::SplineNetworkAndCarver*>(
				"WorldAndWeatherStudio.WorldPcg", std::move( cfgRes ).error() );
		}
		if ( !cfgRes.value()->enabled ) {
			return studioErr<engine::world::pcg::SplineNetworkAndCarver*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.WorldPcg",
				"WorldPcgAndSplineGraph config has enabled=false",
			} );
		}
		worldPcgCfg_ = *cfgRes.value();
		auto splinePtr = std::make_unique<engine::world::pcg::SplineNetworkAndCarver>();
		splinePtr->initialize( worldPcgCfg_ );
		auto wfcPtr = std::make_unique<engine::world::pcg::WaveFunctionCollapse3D>();
		wfcPtr->initialize( worldPcgCfg_ );
		auto cityPtr = std::make_unique<engine::world::pcg::CityBlockPcgSubdivider>();
		cityPtr->initialize( worldPcgCfg_ );
		if ( !splinePtr->isEnabled() || !wfcPtr->isEnabled() || !cityPtr->isEnabled() ) {
			return studioErr<engine::world::pcg::SplineNetworkAndCarver*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.WorldPcg",
				"World PCG solvers failed to activate",
			} );
		}
		worldPcg_ = std::move( splinePtr );
		wfcSolver_ = std::move( wfcPtr );
		cityBlockSubdivider_ = std::move( cityPtr );
		return studioOk( worldPcg_.get() );
	}

	// 10. 64-Bit Planetary Large-World, Mesoscale Fronts & Living Ecology
	[[nodiscard]] StudioResult<engine::world::planetary::PlanetaryAndLivingEcologySystem*>
	enablePlanetaryEcology() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::planetary::PlanetaryAndLivingEcologySystem*>(
				"WorldAndWeatherStudio.PlanetaryEcology" );
		}
		if ( planetary_ != nullptr ) {
			return studioOk( planetary_.get() );
		}
		auto cfgRes =
			engine::world::planetary::PlanetaryAndLivingEcologyConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::planetary::PlanetaryAndLivingEcologySystem*>(
				"WorldAndWeatherStudio.PlanetaryEcology", std::move( cfgRes ).error() );
		}
		if ( !cfgRes.value()->enabled ) {
			return studioErr<engine::world::planetary::PlanetaryAndLivingEcologySystem*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.PlanetaryEcology",
				"PlanetaryAndLivingEcology config has enabled=false",
			} );
		}
		planetaryCfg_ = *cfgRes.value();
		auto ptr = std::make_unique<engine::world::planetary::PlanetaryAndLivingEcologySystem>();
		ptr->initialize( planetaryCfg_ );
		if ( !ptr->isEnabled() ) {
			return studioErr<engine::world::planetary::PlanetaryAndLivingEcologySystem*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.PlanetaryEcology",
				"PlanetaryAndLivingEcologySystem failed to activate",
			} );
		}
		if ( bus_ != nullptr ) {
			(void)ptr->attachToFieldBus( *bus_ );
		}
		planetary_ = std::move( ptr );
		return studioOk( planetary_.get() );
	}

	// 11. Volumetric Sparse Virtual Texture Terrain & Hydro-Thermal Erosion
	[[nodiscard]] StudioResult<engine::world::terrain::volumetric::SvtPageCache*> enableTerrainErosion() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::terrain::volumetric::SvtPageCache*>(
				"WorldAndWeatherStudio.TerrainErosion" );
		}
		if ( terrainErosion_ != nullptr ) {
			return studioOk( terrainErosion_.get() );
		}
		auto cfgRes =
			engine::world::terrain::volumetric::TerrainSvtAndErosionConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::terrain::volumetric::SvtPageCache*>(
				"WorldAndWeatherStudio.TerrainErosion", std::move( cfgRes ).error() );
		}
		terrainErosionCfg_ = *cfgRes.value();
		auto ptr = std::make_unique<engine::world::terrain::volumetric::SvtPageCache>();
		ptr->reset( terrainErosionCfg_ );
		terrainErosion_ = std::move( ptr );
		return studioOk( terrainErosion_.get() );
	}

	// 12. Blue-Noise GPU Procedural Placement (ObjC++/Metal pipeline or pure-C++20 host state)
#if defined( __OBJC__ ) && defined( __APPLE__ )
	[[nodiscard]] StudioResult<engine::world::placement::ProceduralPlacementPipeline*>
	enableProceduralPlacement( id<MTLDevice> gpu = nil, id<MTLLibrary> shaderLib = nil ) {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::placement::ProceduralPlacementPipeline*>(
				"WorldAndWeatherStudio.ProceduralPlacement" );
		}
		if ( ( gpu != nil ) != ( shaderLib != nil ) ) {
			return studioErr<engine::world::placement::ProceduralPlacementPipeline*>( StudioError{
				StudioErrorCode::InvalidArgument,
				"WorldAndWeatherStudio.ProceduralPlacement",
				"enableProceduralPlacement() requires both gpu and shaderLib to be non-nil, or both nil for host-only staging",
			} );
		}
		if ( proceduralPlacement_ != nullptr ) {
			if ( gpu != nil && shaderLib != nil && !proceduralPlacementGpuReady_ ) {
				try {
					proceduralPlacement_->initialize( gpu, shaderLib, proceduralPlacementCfg_ );
					proceduralPlacementGpuReady_ = true;
				} catch ( const std::exception& ex ) {
					return studioErr<engine::world::placement::ProceduralPlacementPipeline*>( StudioError{
						StudioErrorCode::WorldFailure,
						"WorldAndWeatherStudio.ProceduralPlacement",
						ex.what(),
					} );
				}
			}
			return studioOk( proceduralPlacement_.get() );
		}
		auto cfgRes = engine::world::placement::ProceduralPlacementConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::placement::ProceduralPlacementPipeline*>(
				"WorldAndWeatherStudio.ProceduralPlacement", std::move( cfgRes ).error() );
		}
		proceduralPlacementCfg_ = *cfgRes.value();
		auto ptr = std::make_unique<engine::world::placement::ProceduralPlacementPipeline>();
		bool gpuReady = false;
		if ( gpu != nil && shaderLib != nil ) {
			try {
				ptr->initialize( gpu, shaderLib, proceduralPlacementCfg_ );
				gpuReady = true;
			} catch ( const std::exception& ex ) {
				return studioErr<engine::world::placement::ProceduralPlacementPipeline*>( StudioError{
					StudioErrorCode::WorldFailure,
					"WorldAndWeatherStudio.ProceduralPlacement",
					ex.what(),
				} );
			}
		}
		proceduralPlacement_ = std::move( ptr );
		proceduralPlacementGpuReady_ = gpuReady;
		return studioOk( proceduralPlacement_.get() );
	}
#else
	[[nodiscard]] StudioResult<ProceduralPlacementHostState*> enableProceduralPlacement() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<ProceduralPlacementHostState*>(
				"WorldAndWeatherStudio.ProceduralPlacement" );
		}
		if ( proceduralPlacement_ != nullptr ) {
			return studioOk( proceduralPlacement_.get() );
		}
		auto cfgRes =
			registry_->loadEngine<ProceduralPlacementHostState>( "World/Placement/ProceduralPlacement" );
		if ( !cfgRes ) {
			return studioConfigErr<ProceduralPlacementHostState*>(
				"WorldAndWeatherStudio.ProceduralPlacement", std::move( cfgRes ).error() );
		}
		proceduralPlacement_ = std::make_unique<ProceduralPlacementHostState>( *cfgRes.value() );
		return studioOk( proceduralPlacement_.get() );
	}
#endif

	// 13. Load-Bearing Procedural Architecture & Progressive Collapse Engine
	[[nodiscard]] StudioResult<engine::world::architecture::LoadBearingArchitectureEngine*>
	enableArchitecture() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::architecture::LoadBearingArchitectureEngine*>(
				"WorldAndWeatherStudio.Architecture" );
		}
		if ( architecture_ != nullptr ) {
			return studioOk( architecture_.get() );
		}
		auto cfgRes =
			engine::world::architecture::LoadBearingArchitectureConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::architecture::LoadBearingArchitectureEngine*>(
				"WorldAndWeatherStudio.Architecture", std::move( cfgRes ).error() );
		}
		if ( !cfgRes.value()->enabled ) {
			return studioErr<engine::world::architecture::LoadBearingArchitectureEngine*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.Architecture",
				"LoadBearingArchitecture config has enabled=false",
			} );
		}
		architectureCfg_ = *cfgRes.value();
		auto ptr = std::make_unique<engine::world::architecture::LoadBearingArchitectureEngine>();
		const auto err = ptr->configure( architectureCfg_ );
		if ( err != engine::world::architecture::ArchErrNone || !ptr->isEnabled() ) {
			return studioErr<engine::world::architecture::LoadBearingArchitectureEngine*>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.Architecture",
				"LoadBearingArchitectureEngine::configure failed",
			} );
		}
		architecture_ = std::move( ptr );
		return studioOk( architecture_.get() );
	}

	// 14. Anisotropic Structural Fracture & Destructible Environment World
	[[nodiscard]] StudioResult<engine::world::destruction::DestructionWorld*> enableDestruction() {
		if ( !initialized_ || registry_ == nullptr ) {
			return notInitializedErr<engine::world::destruction::DestructionWorld*>(
				"WorldAndWeatherStudio.Destruction" );
		}
		if ( destruction_ != nullptr ) {
			return studioOk( destruction_.get() );
		}
		auto cfgRes = engine::world::destruction::DestructionSystemConfig::loadDefaultConfig( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::world::destruction::DestructionWorld*>(
				"WorldAndWeatherStudio.Destruction", std::move( cfgRes ).error() );
		}
		destructionCfg_ = *cfgRes.value();
		destruction_ = std::make_unique<engine::world::destruction::DestructionWorld>();
		return studioOk( destruction_.get() );
	}

	// ========================================================================
	// Ergonomic Bundle Presets
	// ========================================================================

	// Enables Frontier Weather Core + Precipitation/Snow/Lens + Atmospheric Electricity/Thunder.
	[[nodiscard]] StudioResult<engine::fx::Unit> enableFullWeather() {
		if ( !initialized_ ) {
			return notInitializedErr<engine::fx::Unit>( "WorldAndWeatherStudio.FullWeather" );
		}
		if ( auto r = enableWeatherCore(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		if ( auto r = enablePrecipitation(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		if ( auto r = enableLightning(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		return studioOk( engine::fx::Unit{} );
	}

	// Enables Decima Open-World Crafting: Landscape + OFPA/DesirePaths + Hydrology + Biomes/Zones.
	[[nodiscard]] StudioResult<engine::fx::Unit> enableFullOpenWorld() {
		if ( !initialized_ ) {
			return notInitializedErr<engine::fx::Unit>( "WorldAndWeatherStudio.FullOpenWorld" );
		}
		if ( auto r = enableLandscape(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		if ( auto r = enableWorldDataLayers(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		if ( auto r = enableHydrology(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		if ( auto r = enableBiomes(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		return studioOk( engine::fx::Unit{} );
	}

	// Enables Full Weather + Full Open World + Interactive Foliage + Planetary Living Ecology.
	[[nodiscard]] StudioResult<engine::fx::Unit> enableLivingWorld() {
		if ( !initialized_ ) {
			return notInitializedErr<engine::fx::Unit>( "WorldAndWeatherStudio.LivingWorld" );
		}
		if ( auto r = enableFullWeather(); !r ) {
			return r;
		}
		if ( auto r = enableFullOpenWorld(); !r ) {
			return r;
		}
		if ( auto r = enableFoliage(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		if ( auto r = enablePlanetaryEcology(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		return studioOk( engine::fx::Unit{} );
	}

	// ========================================================================
	// Deterministic Unified Step Cascade (Steps ONLY Active Subsystems!)
	// ========================================================================
	WorldStepSummary step( engine::units::Seconds dt, const WorldStepInput& input = {} ) noexcept {
		WorldStepSummary summary{};
		const float dtSec = dt.raw();
		if ( !initialized_ || !std::isfinite( dtSec ) || dtSec <= 0.0f ) {
			return summary;
		}

		simTimeSec_ += static_cast<double>( dtSec );
		summary.stepped = true;
		summary.dtSec = dtSec;
		summary.totalSimTimeSec = simTimeSec_;

		const bool useBus =
			( bus_ != nullptr ) && studioCfg_.publishToPhysicalFieldBus && input.publishToFieldBus;
		const simd_float3 focus =
			isFinite3( input.focusPosM.raw() ) ? input.focusPosM.raw() : simd_float3{ 0.0f, 0.0f, 1.7f };

		// 1. Baroclinic AtmosphericWeatherCore
		bool haveLiveWeather = false;
		engine::world::weather::WeatherSample3D liveWeather{};
		if ( weatherCore_ != nullptr && weatherCore_->isActive() ) {
			weatherCore_->stepFixed( dtSec );
			summary.weatherCoreStepped = true;
			if ( useBus ) {
				summary.weatherBusImpulsesPushed = weatherCore_->publishToPhysicalFieldBus( *bus_, focus );
			}
			liveWeather = weatherCore_->sampleWeather3D( focus );
			haveLiveWeather = true;
		}

		// 2. Precipitation, Deformable Snow, Glaze Ice & Lens Optics
		if ( precipitation_ != nullptr && precipitation_->isActive() ) {
			auto u = engine::world::weather::makeDefaultStepUniforms( precipitation_->config() );
			u.dtS = dtSec;
			u.simTimeSec = static_cast<float>( simTimeSec_ );
			u.snowOriginX = precipSnowOriginX_;
			u.snowOriginY = precipSnowOriginY_;
			u.camPosX = focus.x;
			u.camPosY = focus.y;
			u.camPosZ = focus.z;
			if ( isFinite3( input.cameraForward ) ) {
				u.camFwdX = input.cameraForward.x;
				u.camFwdY = input.cameraForward.y;
				u.camFwdZ = input.cameraForward.z;
			}
			if ( isFinite3( input.cameraUp ) ) {
				u.camUpX = input.cameraUp.x;
				u.camUpY = input.cameraUp.y;
				u.camUpZ = input.cameraUp.z;
			}
			if ( landscape_ != nullptr && landscape_->isEnabled() ) {
				u.groundHeightZ = landscape_->samplePointHeightAndSdfCpu( focus.x, focus.y, focus.z ).heightM;
			} else if ( std::isfinite( input.groundHeightFallbackM ) ) {
				u.groundHeightZ = input.groundHeightFallbackM;
			}
			if ( studioCfg_.syncWeatherToPrecipitation && haveLiveWeather ) {
				u.windX = liveWeather.windXMps;
				u.windY = liveWeather.windYMps;
				u.windZ = liveWeather.windZMps;
				u.gustAmpMps = liveWeather.gustTurbulenceMps;
				u.temperatureK = liveWeather.temperatureK;
				u.relativeHumidity01 = engine::world::weather::weatherSampleRelativeHumidity01( liveWeather );
				u.rainRateMmHr = liveWeather.rainRateMmHr;
				u.snowRateMmHr = liveWeather.snowRateMmHr;
				u.hailRateMmHr = liveWeather.hailRateMmHr;
				if ( weatherCore_->currentState() == engine::world::weather::kWeatherStateSleetFreezingRain ) {
					u.freezingRainRateMmHr = liveWeather.rainRateMmHr;
				}
			}

			precipitation_->stepAllCpu( u, useBus ? bus_ : nullptr );
			if ( useBus ) {
				summary.precipMeltwaterExportedLiters = precipitation_->exportMeltwaterToBus( *bus_, u );
			}
			if ( studioCfg_.clearTransientStampsAfterStep && !precipitation_->deformStamps().empty() ) {
				precipitation_->clearDeformStamps();
			}
			summary.precipitationStepped = true;
			summary.precipHailImpacts = precipitation_->lastStepHailImpacts();
			summary.precipRainDeposits = precipitation_->lastStepRainDeposits();
		}

		// 3. Atmospheric Electricity & Thunder
		if ( lightning_ != nullptr && lightning_->isEnabled() ) {
			if ( studioCfg_.syncWeatherToLightning && haveLiveWeather ) {
				lightning_->setAtmosphere(
					liveWeather.temperatureK, liveWeather.barometricPressurePa,
					engine::world::weather::weatherSampleRelativeHumidity01( liveWeather ),
					liveWeather.windXMps, liveWeather.windYMps, liveWeather.windZMps );
			}
			lightning_->step( dtSec );
			summary.lightningStepped = true;
			summary.activeLightningBolts = static_cast<uint32_t>( lightning_->activeBolts().size() );

			if ( useBus && bus_->velocityPressure().isEnabled() ) {
				for ( const auto& pkt : lightning_->couplingPackets() ) {
					if ( pkt.boltId == engine::world::weather::kAeInvalidBoltId ||
						 pkt.boltId <= lastPublishedBoltId_ ) {
						continue;
					}
					const auto impulse = engine::world::weather::toPressureImpulseEvent(
						pkt, pkt.strikeX, pkt.strikeY, pkt.strikeZ );
					if ( bus_->velocityPressure().pushPressureImpulse( impulse ) ) {
						++summary.lightningBusImpulsesPushed;
					}
					lastPublishedBoltId_ = std::max( lastPublishedBoltId_, pkt.boltId );
				}
			}
		}

		// 4. Hydrological Water Bodies (Rivers, Lakes, Waterfalls, Coastal Swash)
		if ( hydrology_ != nullptr && hydrology_->isEnabled() && input.advanceHydrology ) {
			hydrology_->step( dtSec );
			summary.hydrologyStepped = true;
			if ( useBus ) {
				summary.hydrologyShorelineDepositsPushed =
					hydrology_->exportWetShorelineToPhysicalFieldBus( *bus_ );
				summary.hydrologyWaterfallImpulsesPushed =
					hydrology_->exportWaterfallAcousticImpulsesToBus( *bus_ );
			}
		}

		// 5. Foliage & Vegetation (Wind Bend, Trample Spring-Back, Fire Propagation)
		if ( foliage_ != nullptr && foliage_->isEnabled() ) {
			foliage_->setCamera( focus.x, focus.y, focus.z );
			if ( studioCfg_.syncWeatherToFoliage ) {
				if ( bus_ != nullptr &&
					 ( bus_->velocityPressure().hasProducers() || bus_->thermalPhase().hasProducers() ) ) {
					const auto vp = bus_->velocityPressure().sampleVelocityPressure( focus );
					const auto th = bus_->thermalPhase().sampleThermal( focus );
					foliage_->applyFieldBusSamples( vp, th );
				} else if ( haveLiveWeather ) {
					foliage_->setWind( liveWeather.windXMps, liveWeather.windYMps, liveWeather.windZMps );
					foliage_->setWeather(
						liveWeather.temperatureK,
						engine::world::weather::weatherSampleRelativeHumidity01( liveWeather ),
						liveWeather.rainRateMmHr );
				}
			}
			foliage_->stepTrampleAndFireCpu( dtSec );
			if ( !foliage_->vertices().empty() ) {
				foliage_->evaluatePivotVerticesCpu();
			}
			if ( !foliage_->instances().empty() ) {
				foliage_->evaluateImpostorAndSssCpu();
			}
			if ( studioCfg_.clearTransientStampsAfterStep && !foliage_->stampers().empty() ) {
				foliage_->clearStampers();
			}
			summary.foliageStepped = true;
		}

		// 6. World Data Layers, Desire-Path Traversal / Regrowth & Landscape Dirty Tracking
		if ( desirePaths_ != nullptr && desirePaths_->isEnabled() ) {
			summary.desirePathStampsApplied = static_cast<uint32_t>( desirePaths_->pendingStamps().size() );
			if ( summary.desirePathStampsApplied > 0u ) {
				(void)desirePaths_->applyPendingTraversalsCpu( true );
			}
			const float deltaDays =
				( input.desirePathDeltaDaysOverride >= 0.0f &&
				  std::isfinite( input.desirePathDeltaDaysOverride ) )
					? input.desirePathDeltaDaysOverride
					: ( dtSec * studioCfg_.defaultDesirePathDaysPerSimSec );
			const float rainMmHr = haveLiveWeather ? liveWeather.rainRateMmHr : 0.0f;
			if ( deltaDays > 0.0f ) {
				(void)desirePaths_->stepRegrowthCpu( deltaDays, rainMmHr );
				desirePaths_->stepSettlements( deltaDays );
			}
			summary.desirePathsStepped = true;
		}
		if ( landscape_ != nullptr && landscape_->isEnabled() ) {
			summary.landscapeDirtyTiles = landscape_->dirtyTileCount();
		}

		// 7. Planetary Large-World Ecology & Destructible Environment Observer Update
		if ( planetary_ != nullptr && planetary_->isEnabled() && input.advancePlanetary ) {
			summary.planetarySubsteps = planetary_->step( static_cast<double>( dtSec ) );
			summary.planetaryStepped = true;
		}
		if ( destruction_ != nullptr ) {
			destructionCfg_.debrisBudget.observerPosCm = engine::units::Pos3Meters( focus ).toCm().raw();
			summary.destructionStructureCount = destruction_->size();
			summary.destructionUpdated = true;
		}

		return summary;
	}

	// ========================================================================
	// Intuitive Unit-Safe Fluent Recipes
	// ========================================================================

	// Aggregates live environmental conditions at `posM` across whichever subsystems are active.
	[[nodiscard]] WorldEnvironmentSample sampleEnvironment( engine::units::Pos3Meters posM ) const noexcept {
		WorldEnvironmentSample out{};
		out.queryPosM = posM;
		const simd_float3 p = posM.raw();
		if ( !initialized_ || !isFinite3( p ) ) {
			return out;
		}

		// 1. Terrain Height & 3D Narrow-Band SDF
		if ( landscape_ != nullptr && landscape_->isEnabled() ) {
			const auto lp = landscape_->samplePointHeightAndSdfCpu( p.x, p.y, p.z );
			out.hasTerrain = true;
			out.terrainHeightM = lp.heightM;
			out.terrainSdf3DM = lp.sdf3DM;
			out.terrainMaterialId = lp.materialId;
		} else if ( hydrology_ != nullptr && hydrology_->isEnabled() && hydrology_->hasTerrainHeightfield() ) {
			out.hasTerrain = true;
			out.terrainHeightM = hydrology_->sampleTerrainHeightAtWorldXY( p.x, p.y );
			out.terrainSdf3DM = p.z - out.terrainHeightM;
		}

		// 2. Atmosphere, Wind, Precipitation & Shelter
		if ( weatherCore_ != nullptr && weatherCore_->isActive() ) {
			const auto ws = weatherCore_->sampleWeather3D( p );
			out.hasWeather = true;
			out.windMps = engine::units::Vel3Mps( ws.windXMps, ws.windYMps, ws.windZMps );
			out.gustTurbulenceMps = ws.gustTurbulenceMps;
			out.temperatureK = ws.temperatureK;
			out.dewPointK = ws.dewPointK;
			out.relativeHumidity01 = engine::world::weather::weatherSampleRelativeHumidity01( ws );
			out.barometricPressurePa = ws.barometricPressurePa;
			out.rainRateMmHr = ws.rainRateMmHr;
			out.snowRateMmHr = ws.snowRateMmHr;
			out.hailRateMmHr = ws.hailRateMmHr;
			out.fogExtinctionPerM = ws.fogExtinctionPerM;
			out.visibilityM = ws.visibilityM;
			out.skyExposure01 = engine::world::weather::weatherSampleSkyExposure01( ws );
			out.canopyPorosity01 = engine::world::weather::weatherSampleCanopyPorosity01( ws );
			out.windbreakShelter01 = engine::world::weather::weatherSampleWindbreakShelter01( ws );
			out.isIndoorSheltered = ( out.skyExposure01 < 0.25f );
			out.weatherState = weatherCore_->currentState();
			out.fogRegime = weatherCore_->currentFogRegime();
		} else if ( planetary_ != nullptr && planetary_->isEnabled() ) {
			const auto pw = planetary_->sampleWeatherAtLocalMeters( p );
			out.hasWeather = true;
			out.windMps = engine::units::Vel3Mps( pw.windEastMps, pw.windNorthMps, pw.verticalVelMps );
			out.temperatureK = pw.temperatureK;
			out.relativeHumidity01 = pw.relativeHumidity01;
			out.barometricPressurePa = pw.pressurePa;
			out.rainRateMmHr = std::max( 0.0f, pw.precipRateMmHr - pw.snowRateMmHr );
			out.snowRateMmHr = pw.snowRateMmHr;
		}

		// 3. Snowpack Depth, Compaction, Glaze Ice & Footing Friction
		if ( precipitation_ != nullptr && precipitation_->isActive() ) {
			const auto& pcfg = precipitation_->config();
			const float invCell = 1.0f / std::max( pcfg.snowCellSizeM, 1.0e-4f );
			const float fx = ( p.x - precipSnowOriginX_ ) * invCell;
			const float fy = ( p.y - precipSnowOriginY_ ) * invCell;
			if ( fx >= 0.0f && fy >= 0.0f && fx < static_cast<float>( pcfg.snowGridDimX ) &&
				 fy < static_cast<float>( pcfg.snowGridDimY ) ) {
				const uint32_t sx = std::min( pcfg.snowGridDimX - 1u, static_cast<uint32_t>( fx ) );
				const uint32_t sy = std::min( pcfg.snowGridDimY - 1u, static_cast<uint32_t>( fy ) );
				const auto& sc = precipitation_->snowCell( sx, sy );
				out.hasSnowSurface = true;
				out.snowDepthM = sc.snowDepthM;
				out.snowCompactedDepthM = sc.compactedDepthM;
				out.snowDensityKgM3 = sc.snowDensityKgM3;
				out.glazeIceMm = sc.glazeIceMm;
				out.snowFootingFriction = sc.footingFriction;
			}
		}

		// 4. Hydrological Water Flow & Shoreline Wetness
		if ( hydrology_ != nullptr && hydrology_->isEnabled() ) {
			const auto wf = hydrology_->sampleFlowAtWorldXY( p.x, p.y );
			out.hasWater = true;
			out.waterSurfaceZM = wf.waterSurfaceZ;
			out.waterDepthM = wf.waterDepthM;
			out.isSubmerged = ( wf.waterDepthM > 1.0e-4f ) && ( p.z <= wf.waterSurfaceZ );
			out.waterVelocityMps = simd_float2{ wf.velocityXY.x, wf.velocityXY.y };
			out.waterFoam01 = wf.foamWhitewater01;
			out.wetShoreline01 = wf.wetShoreline01;
			out.waterBodyKind = engine::world::openworld::unpackWaterCellKind( wf.bodyKindAndFlags );
		}

		// 5. Biome, Ecotone & Priority Environment Soundscape Zones
		if ( biomes_ != nullptr && biomes_->isEnabled() ) {
			engine::world::openworld::BiomeTerrainSampleGpu bs{};
			const float altM = out.hasTerrain ? out.terrainHeightM : p.z;
			bs.worldPosM = engine::world::openworld::OpenWorldVec3{ p.x, p.y, altM };
			bs.temperatureK = out.temperatureK;
			if ( out.hasWeather ) {
				const float instPrecip = out.rainRateMmHr + out.snowRateMmHr;
				bs.precipMmYr =
					std::clamp( 350.0f + 1200.0f * out.relativeHumidity01 + 45.0f * instPrecip, 50.0f, 4000.0f );
			}
			bs.waterDistM = ( out.waterDepthM > 1.0e-4f ) ? 0.0f
														  : ( ( out.wetShoreline01 > 0.05f ) ? 3.0f : 250.0f );
			const auto br = biomes_->resolveBiomeSingleCpu( bs );
			out.hasBiome = true;
			out.primaryBiomeId = br.primaryBiomeId;
			out.secondaryBiomeId = br.secondaryBiomeId;
			out.primaryBiomeWeight01 = br.primaryWeight01;
			out.ecotoneBlend01 = br.ecotoneBlend01;
			out.isInEcotone = biomes_->isInEcotone( br );

			engine::world::openworld::EnvironmentZoneQueryGpu zq{};
			zq.worldPosM = engine::world::openworld::OpenWorldVec3{ p.x, p.y, p.z };
			zq.timeOfDay01 =
				( weatherCore_ != nullptr && weatherCore_->isActive() )
					? std::clamp( static_cast<float>( weatherCore_->timeOfDayHours() / 24.0 ), 0.0f, 1.0f )
					: 0.5f;
			zq.weatherIntensity01 =
				std::clamp( ( out.rainRateMmHr + out.snowRateMmHr + out.hailRateMmHr ) / 30.0f, 0.0f, 1.0f );
			const auto zr = biomes_->resolveEnvironmentZoneSingleCpu( zq );
			out.primarySoundscapeId = zr.primarySoundscapeId;
			out.secondarySoundscapeId = zr.secondarySoundscapeId;
			out.soundscapeBlend01 = zr.soundscapeBlend01;
			out.reverbRt60Sec = zr.reverbRt60Sec;
			out.reverbWet01 = zr.reverbWet01;
		}

		// 6. Desire-Path Wear, Rutting & Traction
		if ( desirePaths_ != nullptr && desirePaths_->isEnabled() ) {
			const auto dp = desirePaths_->sampleAtWorldXY( p.x, p.y );
			out.hasDesirePath = true;
			out.desirePathWear01 = dp.traversalWear01;
			out.desirePathRutDepthM = dp.rutDepthM;
			out.desirePathTraction = dp.tractionMultiplier;
			out.footstepSurfaceTag = dp.footstepSurfaceTag;
		}

		// 7. Interactive Foliage Trample & Scorch
		if ( foliage_ != nullptr && foliage_->isEnabled() && foliage_->gridDim() > 0u ) {
			const auto fu = foliage_->buildUniforms( 0.0f );
			if ( fu.gridDim > 0u && fu.gridSpanM > 0.0f ) {
				const float fx = ( p.x - fu.gridOriginX ) / fu.gridSpanM;
				const float fy = ( p.y - fu.gridOriginY ) / fu.gridSpanM;
				if ( fx >= 0.0f && fx < 1.0f && fy >= 0.0f && fy < 1.0f ) {
					const uint32_t cx =
						std::min( fu.gridDim - 1u, static_cast<uint32_t>( fx * static_cast<float>( fu.gridDim ) ) );
					const uint32_t cy =
						std::min( fu.gridDim - 1u, static_cast<uint32_t>( fy * static_cast<float>( fu.gridDim ) ) );
					const auto& fc = foliage_->cellAt( cx, cy );
					out.hasFoliage = true;
					out.foliageBend01 = fc.bendMagnitude01;
					out.foliageCrushPermanent01 = fc.crushPermanent01;
					out.foliageScorch01 = fc.scorchChar01;
				}
			}
		}

		return out;
	}

	// Single-call traversal fan-out into Snow Deformation + Desire Paths + Interactive Foliage Trample!
	[[nodiscard]] StudioResult<TraversalStampReport>
	stampTraversal( engine::units::Pos3Meters posM, engine::units::Meters radiusM, float loadKg,
					bool isFootstep = true, simd_float2 velocityMps = simd_float2{ 0.0f, 0.0f } ) {
		if ( !initialized_ ) {
			return notInitializedErr<TraversalStampReport>( "WorldAndWeatherStudio.Traversal" );
		}
		const simd_float3 p = posM.raw();
		const float rM = radiusM.raw();
		if ( !isFinite3( p ) || !std::isfinite( rM ) || rM <= 0.0f || !std::isfinite( loadKg ) ||
			 loadKg <= 0.0f || !std::isfinite( velocityMps.x ) || !std::isfinite( velocityMps.y ) ) {
			return studioErr<TraversalStampReport>( StudioError{
				StudioErrorCode::InvalidArgument,
				"WorldAndWeatherStudio.Traversal",
				"stampTraversal() requires finite position/velocity and positive radiusM & loadKg",
			} );
		}

		const float refLoad = std::max( studioCfg_.defaultTrampleReferenceLoadKg, 1.0f );
		const float loadRatio = std::clamp( loadKg / refLoad, 0.1f, 8.0f );
		const float speedMps = std::hypot( velocityMps.x, velocityMps.y );
		const float effSpeed =
			( speedMps > 1.0e-3f ) ? speedMps : studioCfg_.defaultFoliageTrampleVelocityMps;

		float wetness01 = 0.0f;
		float localTempK = engine::world::foliage::kFoliageAmbientTempKelvin;
		if ( weatherCore_ != nullptr && weatherCore_->isActive() ) {
			const auto ws = weatherCore_->sampleWeather3D( p );
			localTempK = ws.temperatureK;
			wetness01 = std::clamp( ws.rainRateMmHr / 25.0f, 0.0f, 1.0f );
		}
		if ( hydrology_ != nullptr && hydrology_->isEnabled() ) {
			const auto wf = hydrology_->sampleFlowAtWorldXY( p.x, p.y );
			wetness01 = std::max( wetness01, std::clamp( wf.wetShoreline01, 0.0f, 1.0f ) );
		}

		TraversalStampReport report{};

		// 1. Deformable Snow Stamp
		if ( precipitation_ != nullptr && precipitation_->isActive() ) {
			const float depthM = std::clamp( studioCfg_.defaultSnowStampMaxDepthM * std::sqrt( loadRatio ),
											 0.01f, precipitation_->config().maxSnowDepthM );
			const uint32_t snowFlags = isFootstep ? engine::world::weather::kSnowStampFootprint
												  : engine::world::weather::kSnowStampTire;
			const auto snowStamp = engine::world::weather::makeSnowDeformStamp(
				p.x, p.y, p.z, rM, depthM, velocityMps.x, velocityMps.y, studioCfg_.defaultSnowStampRimRatio,
				0.0f, snowFlags );
			report.snowStamped = precipitation_->enqueueDeformStamp( snowStamp );
		}

		// 2. Persistent Desire-Path Traversal Wear Stamp
		if ( desirePaths_ != nullptr && desirePaths_->isEnabled() ) {
			engine::world::openworld::TraversalStampGpu ds{};
			ds.worldPosX = p.x;
			ds.worldPosY = p.y;
			ds.radiusM = rM;
			ds.agentWeightKg = loadKg;
			ds.speedMps = effSpeed;
			ds.wetness01 = wetness01;
			ds.stampKind =
				isFootstep ? engine::world::openworld::kStampFoot : engine::world::openworld::kStampWheel;
			ds.flags = engine::world::openworld::kStampFlagActive |
					   ( loadRatio >= 1.5f ? engine::world::openworld::kStampFlagHeavyLoad : 0u ) |
					   ( effSpeed >= 4.5f ? engine::world::openworld::kStampFlagSprinting : 0u );
			report.desirePathStamped = desirePaths_->enqueueTraversalStamp( ds );
		}

		// 3. Interactive Foliage Trample Stamper
		if ( foliage_ != nullptr && foliage_->isEnabled() ) {
			const float crush01 =
				std::clamp( ( isFootstep ? 0.35f : 0.65f ) * std::sqrt( loadRatio ), 0.10f, 1.0f );
			const uint32_t fFlags =
				engine::world::foliage::kStamperFlagActive |
				( isFootstep ? engine::world::foliage::kStamperFlagFootstep
							 : engine::world::foliage::kStamperFlagVehicleWheel ) |
				( loadRatio >= 2.0f ? engine::world::foliage::kStamperFlagPermanentCrush : 0u );
			const float vx = ( speedMps > 1.0e-3f ) ? velocityMps.x : studioCfg_.defaultFoliageTrampleVelocityMps;
			const float vy = ( speedMps > 1.0e-3f ) ? velocityMps.y : 0.0f;
			const auto fStamp = engine::world::foliage::makeTrampleStamper(
				p.x, p.y, p.z, rM, vx, vy, crush01, 0.0f, localTempK, fFlags );
			report.foliageStamped = foliage_->pushStamper( fStamp );
		}

		report.subsystemsStamped = static_cast<uint32_t>( report.snowStamped ) +
								   static_cast<uint32_t>( report.desirePathStamped ) +
								   static_cast<uint32_t>( report.foliageStamped );
		return studioOk( report );
	}

	// Fluent weather & storm profile director synchronized across WeatherCore, Lightning & Foliage.
	[[nodiscard]] StudioResult<engine::fx::Unit> setStormProfile( const StormProfile& profile ) {
		if ( !initialized_ ) {
			return notInitializedErr<engine::fx::Unit>( "WorldAndWeatherStudio.StormProfile" );
		}
		if ( weatherCore_ == nullptr || !weatherCore_->isActive() ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::WeatherFailure,
				"WorldAndWeatherStudio.StormProfile",
				"AtmosphericWeatherCore must be enabled before calling setStormProfile()",
			} );
		}
		if ( !std::isfinite( profile.lightningChargeScale ) || profile.lightningChargeScale < 0.0f ||
			 !isFinite3( profile.stormCenterM.raw() ) ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::InvalidArgument,
				"WorldAndWeatherStudio.StormProfile",
				"StormProfile contains non-finite storm center or negative lightningChargeScale",
			} );
		}
		if ( profile.useExplicitForcing ) {
			if ( !isFinite3( profile.windMps.raw() ) || !std::isfinite( profile.temperatureK ) ||
				 profile.temperatureK < 150.0f || !std::isfinite( profile.relativeHumidity01 ) ||
				 !std::isfinite( profile.barometricPressurePa ) || profile.barometricPressurePa <= 0.0f ||
				 !std::isfinite( profile.rainRateMmHr ) || profile.rainRateMmHr < 0.0f ||
				 !std::isfinite( profile.snowRateMmHr ) || profile.snowRateMmHr < 0.0f ||
				 !std::isfinite( profile.hailRateMmHr ) || profile.hailRateMmHr < 0.0f ||
				 !std::isfinite( profile.cloudCoverage01 ) ) {
				return studioErr<engine::fx::Unit>( StudioError{
					StudioErrorCode::InvalidArgument,
					"WorldAndWeatherStudio.StormProfile",
					"StormProfile explicit forcing contains invalid or out-of-range meteorological fields",
				} );
			}
			weatherCore_->clearAutomationOverride();
			weatherCore_->setSynopticForcingImmediate(
				profile.windMps.raw(), profile.temperatureK, profile.relativeHumidity01,
				profile.barometricPressurePa, profile.rainRateMmHr, profile.snowRateMmHr, profile.hailRateMmHr,
				profile.cloudCoverage01, profile.fogRegime );
		} else {
			if ( profile.state >= engine::world::weather::kWeatherStateCount ) {
				return studioErr<engine::fx::Unit>( StudioError{
					StudioErrorCode::InvalidArgument,
					"WorldAndWeatherStudio.StormProfile",
					"StormProfile WeatherStateKind is out of range",
				} );
			}
			weatherCore_->clearAutomationOverride();
			weatherCore_->setWeatherStateImmediate( profile.state );
			if ( profile.overrideFogRegime && profile.fogRegime < engine::world::weather::kFogRegimeCount ) {
				engine::world::weather::AutomationWeatherOverride ov{};
				ov.blendWeight01 = 1.0f;
				ov.overrideFogRegime = true;
				ov.targetFogRegime = profile.fogRegime;
				weatherCore_->setAutomationOverride( ov );
			}
		}

		const simd_float3 refPos = profile.stormCenterM.raw();
		const auto ws = weatherCore_->sampleWeather3D( refPos );
		const float rh01 = engine::world::weather::weatherSampleRelativeHumidity01( ws );

		if ( lightning_ != nullptr && lightning_->isEnabled() ) {
			lightning_->setStormCenter( refPos.x, refPos.y );
			const auto& tripole = lightning_->config().cloudTripole;
			lightning_->setStormCharges( tripole.upperPosChargeC * profile.lightningChargeScale,
										 tripole.mainNegChargeC * profile.lightningChargeScale,
										 tripole.lowerPosChargeC * profile.lightningChargeScale );
			lightning_->setAtmosphere( ws.temperatureK, ws.barometricPressurePa, rh01, ws.windXMps, ws.windYMps,
									   ws.windZMps );
		}
		if ( foliage_ != nullptr && foliage_->isEnabled() && studioCfg_.syncWeatherToFoliage ) {
			foliage_->setWind( ws.windXMps, ws.windYMps, ws.windZMps );
			foliage_->setWeather( ws.temperatureK, rh01, ws.rainRateMmHr );
		}
		if ( bus_ != nullptr && studioCfg_.publishToPhysicalFieldBus ) {
			(void)weatherCore_->publishToPhysicalFieldBus( *bus_, refPos );
		}
		return studioOk( engine::fx::Unit{} );
	}

	// Triggers a deterministic Lichtenberg stepped-leader lightning bolt to `targetPosM` and
	// immediately pushes its cylindrical shockwave pressure impulse to PhysicalFieldBus when bound.
	[[nodiscard]] StudioResult<LightningStrikeResult>
	triggerLightningStrike( engine::units::Pos3Meters targetPosM,
							engine::world::weather::LightningBoltKind kind =
								engine::world::weather::kBoltCloudToGroundNeg,
							float cloudAltitudeM = -1.0f, float peakCurrentOverrideKA = 0.0f ) {
		if ( !initialized_ ) {
			return notInitializedErr<LightningStrikeResult>( "WorldAndWeatherStudio.Lightning" );
		}
		if ( lightning_ == nullptr || !lightning_->isEnabled() ) {
			return studioErr<LightningStrikeResult>( StudioError{
				StudioErrorCode::WeatherFailure,
				"WorldAndWeatherStudio.Lightning",
				"AtmosphericElectricityEngine must be enabled before calling triggerLightningStrike()",
			} );
		}
		const simd_float3 p = targetPosM.raw();
		if ( !isFinite3( p ) || !std::isfinite( peakCurrentOverrideKA ) || peakCurrentOverrideKA < 0.0f ||
			 ( cloudAltitudeM > 0.0f && !std::isfinite( cloudAltitudeM ) ) ) {
			return studioErr<LightningStrikeResult>( StudioError{
				StudioErrorCode::InvalidArgument,
				"WorldAndWeatherStudio.Lightning",
				"triggerLightningStrike() received non-finite coordinates or negative current override",
			} );
		}

		const float originZ = ( cloudAltitudeM > 0.0f )
								  ? cloudAltitudeM
								  : std::max( p.z + 50.0f, studioCfg_.defaultStormCloudAltitudeM );
		const uint32_t boltId = lightning_->triggerStrike(
			kind, p.x, p.y, originZ, p.x, p.y, p.z, engine::world::weather::kAeInvalidConductorIndex,
			peakCurrentOverrideKA );
		if ( boltId == engine::world::weather::kAeInvalidBoltId ) {
			return studioErr<LightningStrikeResult>( StudioError{
				StudioErrorCode::WeatherFailure,
				"WorldAndWeatherStudio.Lightning",
				"AtmosphericElectricityEngine::triggerStrike() failed to emit bolt",
			} );
		}

		LightningStrikeResult out{};
		out.boltId = boltId;
		for ( const auto& bolt : lightning_->activeBolts() ) {
			if ( bolt.boltId == boltId ) {
				out.peakCurrentKA = bolt.peakCurrentKA;
				out.blastEnergyJ = bolt.blastEnergyJ;
				out.segmentCount = bolt.segmentCount;
				break;
			}
		}

		if ( bus_ != nullptr && studioCfg_.publishToPhysicalFieldBus && bus_->velocityPressure().isEnabled() ) {
			for ( const auto& pkt : lightning_->couplingPackets() ) {
				if ( pkt.boltId == boltId ) {
					const auto impulse =
						engine::world::weather::toPressureImpulseEvent( pkt, p.x, p.y, p.z );
					out.pushedPressureImpulseToBus = bus_->velocityPressure().pushPressureImpulse( impulse );
					lastPublishedBoltId_ = std::max( lastPublishedBoltId_, boltId );
					break;
				}
			}
		}
		return studioOk( out );
	}

	// Convenience helper for registering a destructible structure with checked error reporting.
	[[nodiscard]] StudioResult<uint32_t>
	addDestructibleStructure( const engine::world::destruction::DestructibleStructure& structure ) {
		if ( !initialized_ ) {
			return notInitializedErr<uint32_t>( "WorldAndWeatherStudio.Destruction" );
		}
		if ( destruction_ == nullptr ) {
			return studioErr<uint32_t>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.Destruction",
				"DestructionWorld must be enabled before calling addDestructibleStructure()",
			} );
		}
		if ( !destruction_->addStructure( structure ) ) {
			return studioErr<uint32_t>( StudioError{
				StudioErrorCode::WorldFailure,
				"WorldAndWeatherStudio.Destruction",
				"DestructionWorld reached maximum structure capacity",
			} );
		}
		return studioOk( structure.id );
	}

	// Allows shifting the deformable snow grid origin when streaming across world sectors.
	void setSnowGridOrigin( float originXM, float originYM ) noexcept {
		if ( std::isfinite( originXM ) && std::isfinite( originYM ) ) {
			precipSnowOriginX_ = originXM;
			precipSnowOriginY_ = originYM;
		}
	}

	// ========================================================================
	// Presence Predicates (`has*()`) & Direct Subsystem Escape Hatches
	// (Strictly nullptr when disabled -> zero-cost opt-in!)
	// ========================================================================

	[[nodiscard]] bool hasWeatherCore() const noexcept { return weatherCore_ != nullptr; }
	[[nodiscard]] bool hasPrecipitation() const noexcept { return precipitation_ != nullptr; }
	[[nodiscard]] bool hasLightning() const noexcept { return lightning_ != nullptr; }
	[[nodiscard]] bool hasLandscape() const noexcept { return landscape_ != nullptr; }
	[[nodiscard]] bool hasWorldDataLayers() const noexcept { return worldDataLayers_ != nullptr; }
	[[nodiscard]] bool hasDesirePaths() const noexcept { return desirePaths_ != nullptr; }
	[[nodiscard]] bool hasHydrology() const noexcept { return hydrology_ != nullptr; }
	[[nodiscard]] bool hasBiomes() const noexcept { return biomes_ != nullptr; }
	[[nodiscard]] bool hasFoliage() const noexcept { return foliage_ != nullptr; }
	[[nodiscard]] bool hasWorldPcg() const noexcept { return worldPcg_ != nullptr; }
	[[nodiscard]] bool hasPlanetaryEcology() const noexcept { return planetary_ != nullptr; }
	[[nodiscard]] bool hasTerrainErosion() const noexcept { return terrainErosion_ != nullptr; }
	[[nodiscard]] bool hasProceduralPlacement() const noexcept { return proceduralPlacement_ != nullptr; }
	[[nodiscard]] bool hasArchitecture() const noexcept { return architecture_ != nullptr; }
	[[nodiscard]] bool hasDestruction() const noexcept { return destruction_ != nullptr; }

	[[nodiscard]] engine::world::weather::AtmosphericWeatherDirector* weatherCore() noexcept {
		return weatherCore_.get();
	}
	[[nodiscard]] const engine::world::weather::AtmosphericWeatherDirector* weatherCore() const noexcept {
		return weatherCore_.get();
	}

	[[nodiscard]] engine::world::weather::PrecipitationSnowAndLensEngine* precipitation() noexcept {
		return precipitation_.get();
	}
	[[nodiscard]] const engine::world::weather::PrecipitationSnowAndLensEngine* precipitation() const noexcept {
		return precipitation_.get();
	}

	[[nodiscard]] engine::world::weather::AtmosphericElectricityEngine* lightning() noexcept {
		return lightning_.get();
	}
	[[nodiscard]] const engine::world::weather::AtmosphericElectricityEngine* lightning() const noexcept {
		return lightning_.get();
	}

	[[nodiscard]] engine::world::openworld::LandscapeLayerStackEngine* landscape() noexcept {
		return landscape_.get();
	}
	[[nodiscard]] const engine::world::openworld::LandscapeLayerStackEngine* landscape() const noexcept {
		return landscape_.get();
	}

	[[nodiscard]] engine::world::openworld::OfpaActorStoreAndDataLayerManager* worldDataLayers() noexcept {
		return worldDataLayers_.get();
	}
	[[nodiscard]] const engine::world::openworld::OfpaActorStoreAndDataLayerManager*
	worldDataLayers() const noexcept {
		return worldDataLayers_.get();
	}

	[[nodiscard]] engine::world::openworld::LivingWorldDesirePathAndCampEngine* desirePaths() noexcept {
		return desirePaths_.get();
	}
	[[nodiscard]] const engine::world::openworld::LivingWorldDesirePathAndCampEngine*
	desirePaths() const noexcept {
		return desirePaths_.get();
	}

	[[nodiscard]] engine::world::openworld::HydrologicalWaterSystem* hydrology() noexcept {
		return hydrology_.get();
	}
	[[nodiscard]] const engine::world::openworld::HydrologicalWaterSystem* hydrology() const noexcept {
		return hydrology_.get();
	}

	[[nodiscard]] engine::world::openworld::OpenWorldCraftingDirector* biomes() noexcept {
		return biomes_.get();
	}
	[[nodiscard]] const engine::world::openworld::OpenWorldCraftingDirector* biomes() const noexcept {
		return biomes_.get();
	}

	[[nodiscard]] engine::world::foliage::FoliageAndVegetationSystem* foliage() noexcept {
		return foliage_.get();
	}
	[[nodiscard]] const engine::world::foliage::FoliageAndVegetationSystem* foliage() const noexcept {
		return foliage_.get();
	}

	[[nodiscard]] engine::world::pcg::SplineNetworkAndCarver* worldPcg() noexcept { return worldPcg_.get(); }
	[[nodiscard]] const engine::world::pcg::SplineNetworkAndCarver* worldPcg() const noexcept {
		return worldPcg_.get();
	}
	[[nodiscard]] engine::world::pcg::WaveFunctionCollapse3D* wfcSolver() noexcept { return wfcSolver_.get(); }
	[[nodiscard]] const engine::world::pcg::WaveFunctionCollapse3D* wfcSolver() const noexcept {
		return wfcSolver_.get();
	}
	[[nodiscard]] engine::world::pcg::CityBlockPcgSubdivider* cityBlockSubdivider() noexcept {
		return cityBlockSubdivider_.get();
	}
	[[nodiscard]] const engine::world::pcg::CityBlockPcgSubdivider* cityBlockSubdivider() const noexcept {
		return cityBlockSubdivider_.get();
	}

	[[nodiscard]] engine::world::planetary::PlanetaryAndLivingEcologySystem* planetaryEcology() noexcept {
		return planetary_.get();
	}
	[[nodiscard]] const engine::world::planetary::PlanetaryAndLivingEcologySystem*
	planetaryEcology() const noexcept {
		return planetary_.get();
	}

	[[nodiscard]] engine::world::terrain::volumetric::SvtPageCache* terrainErosion() noexcept {
		return terrainErosion_.get();
	}
	[[nodiscard]] const engine::world::terrain::volumetric::SvtPageCache* terrainErosion() const noexcept {
		return terrainErosion_.get();
	}

#if defined( __OBJC__ ) && defined( __APPLE__ )
	[[nodiscard]] engine::world::placement::ProceduralPlacementPipeline* proceduralPlacement() noexcept {
		return proceduralPlacement_.get();
	}
	[[nodiscard]] const engine::world::placement::ProceduralPlacementPipeline*
	proceduralPlacement() const noexcept {
		return proceduralPlacement_.get();
	}
	[[nodiscard]] bool isProceduralPlacementGpuReady() const noexcept { return proceduralPlacementGpuReady_; }
	[[nodiscard]] const engine::world::placement::ProceduralPlacementConfig&
	proceduralPlacementConfig() const noexcept {
		return proceduralPlacementCfg_;
	}
#else
	[[nodiscard]] ProceduralPlacementHostState* proceduralPlacement() noexcept {
		return proceduralPlacement_.get();
	}
	[[nodiscard]] const ProceduralPlacementHostState* proceduralPlacement() const noexcept {
		return proceduralPlacement_.get();
	}
#endif

	[[nodiscard]] engine::world::architecture::LoadBearingArchitectureEngine* architecture() noexcept {
		return architecture_.get();
	}
	[[nodiscard]] const engine::world::architecture::LoadBearingArchitectureEngine*
	architecture() const noexcept {
		return architecture_.get();
	}

	[[nodiscard]] engine::world::destruction::DestructionWorld* destruction() noexcept {
		return destruction_.get();
	}
	[[nodiscard]] const engine::world::destruction::DestructionWorld* destruction() const noexcept {
		return destruction_.get();
	}

	// Loaded Config Inspection
	[[nodiscard]] const engine::world::weather::AtmosphericWeatherCoreConfig&
	weatherCoreConfig() const noexcept {
		return weatherCoreCfg_;
	}
	[[nodiscard]] const engine::world::weather::PrecipitationSnowAndLensConfig&
	precipitationConfig() const noexcept {
		return precipCfg_;
	}
	[[nodiscard]] const engine::world::weather::AtmosphericElectricityConfig&
	lightningConfig() const noexcept {
		return lightningCfg_;
	}
	[[nodiscard]] const engine::world::openworld::LandscapeLayersAndTerrainMeshBlendConfig&
	landscapeConfig() const noexcept {
		return landscapeCfg_;
	}
	[[nodiscard]] const engine::world::openworld::WorldDataLayersOfpaConfig&
	worldDataLayersConfig() const noexcept {
		return worldDataLayersCfg_;
	}
	[[nodiscard]] const engine::world::openworld::HydrologicalWaterConfig& hydrologyConfig() const noexcept {
		return hydrologyCfg_;
	}
	[[nodiscard]] const engine::world::openworld::OpenWorldCraftingConfig& biomesConfig() const noexcept {
		return biomesCfg_;
	}
	[[nodiscard]] const engine::world::foliage::FoliageAndVegetationConfig& foliageConfig() const noexcept {
		return foliageCfg_;
	}
	[[nodiscard]] const engine::world::pcg::WorldPcgAndSplineGraphConfig& worldPcgConfig() const noexcept {
		return worldPcgCfg_;
	}
	[[nodiscard]] const engine::world::planetary::PlanetaryAndLivingEcologyConfig&
	planetaryEcologyConfig() const noexcept {
		return planetaryCfg_;
	}
	[[nodiscard]] const engine::world::terrain::volumetric::TerrainSvtAndErosionConfig&
	terrainErosionConfig() const noexcept {
		return terrainErosionCfg_;
	}
	[[nodiscard]] const engine::world::architecture::LoadBearingArchitectureConfig&
	architectureConfig() const noexcept {
		return architectureCfg_;
	}
	[[nodiscard]] const engine::world::destruction::DestructionSystemConfig&
	destructionConfig() const noexcept {
		return destructionCfg_;
	}
	[[nodiscard]] engine::world::destruction::DebrisLodBudget& mutableDestructionBudget() noexcept {
		return destructionCfg_.debrisBudget;
	}
};

} // namespace engine::api
