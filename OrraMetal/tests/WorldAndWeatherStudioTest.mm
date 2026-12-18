#import <Foundation/Foundation.h>

#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/API/WorldAndWeatherStudio.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Core/Units.hpp"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>

namespace {

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( std::fabs( _a - _b ) > _e ) {                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

// ============================================================================
// 1. Strict Engine-Only Config Loading, Positive Overrides & Negative Controls
// ============================================================================
void testStrictConfigAndNegativeControls() {
	using namespace engine::api;
	using namespace engine::core;

	// Default strict Engine config load via ConfigBootstrap & WorldAndWeatherStudioConfig
	{
		ConfigRegistry reg;
		auto cfgRes = loadConfig<WorldAndWeatherStudioConfig>( reg );
		CHECK( static_cast<bool>( cfgRes ) );
		if ( cfgRes ) {
			const auto& cfg = cfgRes.value();
			CHECK( cfg.schemaVersion == 1u );
			CHECK( cfg.defaultWorldSeed == 1337u );
			CHECK( cfg.syncWeatherToPrecipitation );
			CHECK( cfg.syncWeatherToLightning );
			CHECK( cfg.syncWeatherToFoliage );
			CHECK( cfg.publishToPhysicalFieldBus );
			CHECK( cfg.clearTransientStampsAfterStep );
			// Zero-cost opt-in defaults: all heavy subsystems start disabled
			CHECK( !cfg.enableWeatherCore );
			CHECK( !cfg.enablePrecipitation );
			CHECK( !cfg.enableLightning );
			CHECK( !cfg.enableLandscape );
			CHECK( !cfg.enableWorldDataLayers );
			CHECK( !cfg.enableHydrology );
			CHECK( !cfg.enableBiomes );
			CHECK( !cfg.enableFoliage );
			CHECK( !cfg.enableWorldPcg );
			CHECK( !cfg.enablePlanetaryEcology );
			CHECK( !cfg.enableTerrainErosion );
			CHECK( !cfg.enableProceduralPlacement );
			CHECK( !cfg.enableArchitecture );
			CHECK( !cfg.enableDestruction );
		}
	}

	// Positive JSON override driving config-controlled opt-in boot
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson(
			"API/WorldAndWeatherStudio",
			R"({"default_world_seed": 4242, "enable_weather_core": true, "enable_landscape": true})" );
		WorldAndWeatherStudio studio;
		auto initRes = studio.initialize( reg );
		CHECK( static_cast<bool>( initRes ) );
		CHECK( studio.isInitialized() );
		CHECK( studio.config().defaultWorldSeed == 4242u );
		CHECK( studio.hasWeatherCore() );
		CHECK( studio.hasLandscape() );
		CHECK( !studio.hasPrecipitation() );
		CHECK( !studio.hasLightning() );
		CHECK( !studio.hasHydrology() );
		CHECK( studio.activeSubsystemCount() == 2u );
	}

	// Negative Control A: unknown key rejected by finishStrict()
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "API/WorldAndWeatherStudio", R"({"unexpected_knob": 99})" );
		WorldAndWeatherStudio studio;
		auto initRes = studio.initialize( reg );
		CHECK( !initRes );
		if ( !initRes ) {
			CHECK( initRes.error().code == StudioErrorCode::ConfigFailure );
		}
		CHECK( !studio.isInitialized() );
	}

	// Negative Control B: wrong schema_version rejected
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "API/WorldAndWeatherStudio", R"({"schema_version": 99})" );
		WorldAndWeatherStudio studio;
		auto initRes = studio.initialize( reg );
		CHECK( !initRes );
		if ( !initRes ) {
			CHECK( initRes.error().code == StudioErrorCode::ConfigFailure );
		}
	}

	// Negative Control C: out-of-range numeric parameter rejected
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "API/WorldAndWeatherStudio", R"({"default_storm_cloud_altitude_m": -50.0})" );
		WorldAndWeatherStudio studio;
		auto initRes = studio.initialize( reg );
		CHECK( !initRes );
		if ( !initRes ) {
			CHECK( initRes.error().code == StudioErrorCode::ConfigFailure );
		}
	}

	// Negative Control D: malformed JSON rejected
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "API/WorldAndWeatherStudio", R"({bad_json)" );
		WorldAndWeatherStudio studio;
		auto initRes = studio.initialize( reg );
		CHECK( !initRes );
		if ( !initRes ) {
			CHECK( initRes.error().code == StudioErrorCode::ConfigFailure );
		}
	}
}

// ============================================================================
// 2. Zero-Cost Opt-In, Lazy Idempotent enable*() Across All 14 Subsystems
// ============================================================================
void testZeroCostOptInAndLazyEnableAll14() {
	using namespace engine::api;
	using namespace engine::core;

	ConfigRegistry reg;
	WorldAndWeatherStudio studio;
	auto initRes = studio.initialize( reg );
	CHECK( static_cast<bool>( initRes ) );
	CHECK( studio.isInitialized() );
	CHECK( studio.activeSubsystemCount() == 0u );

	// Every single slot MUST be strictly nullptr when not opted in
	CHECK( studio.weatherCore() == nullptr && !studio.hasWeatherCore() );
	CHECK( studio.precipitation() == nullptr && !studio.hasPrecipitation() );
	CHECK( studio.lightning() == nullptr && !studio.hasLightning() );
	CHECK( studio.landscape() == nullptr && !studio.hasLandscape() );
	CHECK( studio.worldDataLayers() == nullptr && !studio.hasWorldDataLayers() );
	CHECK( studio.desirePaths() == nullptr && !studio.hasDesirePaths() );
	CHECK( studio.hydrology() == nullptr && !studio.hasHydrology() );
	CHECK( studio.biomes() == nullptr && !studio.hasBiomes() );
	CHECK( studio.foliage() == nullptr && !studio.hasFoliage() );
	CHECK( studio.worldPcg() == nullptr && !studio.hasWorldPcg() );
	CHECK( studio.wfcSolver() == nullptr );
	CHECK( studio.cityBlockSubdivider() == nullptr );
	CHECK( studio.planetaryEcology() == nullptr && !studio.hasPlanetaryEcology() );
	CHECK( studio.terrainErosion() == nullptr && !studio.hasTerrainErosion() );
	CHECK( studio.proceduralPlacement() == nullptr && !studio.hasProceduralPlacement() );
	CHECK( studio.architecture() == nullptr && !studio.hasArchitecture() );
	CHECK( studio.destruction() == nullptr && !studio.hasDestruction() );

	// Stepping with 0 active subsystems succeeds cleanly and touches 0 engines
	auto idleStep = studio.step( engine::units::Seconds( 1.0f / 60.0f ) );
	CHECK( idleStep.stepped );
	CHECK( !idleStep.weatherCoreStepped );
	CHECK( !idleStep.precipitationStepped );
	CHECK( !idleStep.lightningStepped );
	CHECK( !idleStep.hydrologyStepped );
	CHECK( !idleStep.foliageStepped );
	CHECK( !idleStep.desirePathsStepped );
	CHECK( !idleStep.planetaryStepped );
	CHECK( !idleStep.destructionUpdated );

	// Enable all 14 lazily and verify idempotency (second call returns identical pointer)
	auto w1 = studio.enableWeatherCore();
	auto w2 = studio.enableWeatherCore();
	CHECK( static_cast<bool>( w1 ) && static_cast<bool>( w2 ) && w1.value() == w2.value() &&
		   w1.value() != nullptr && studio.hasWeatherCore() );

	auto p1 = studio.enablePrecipitation();
	auto p2 = studio.enablePrecipitation();
	CHECK( static_cast<bool>( p1 ) && static_cast<bool>( p2 ) && p1.value() == p2.value() &&
		   studio.hasPrecipitation() );

	auto l1 = studio.enableLightning();
	auto l2 = studio.enableLightning();
	CHECK( static_cast<bool>( l1 ) && static_cast<bool>( l2 ) && l1.value() == l2.value() &&
		   studio.hasLightning() );

	auto ls1 = studio.enableLandscape();
	auto ls2 = studio.enableLandscape();
	CHECK( static_cast<bool>( ls1 ) && static_cast<bool>( ls2 ) && ls1.value() == ls2.value() &&
		   studio.hasLandscape() );

	auto dl1 = studio.enableWorldDataLayers();
	auto dl2 = studio.enableWorldDataLayers();
	CHECK( static_cast<bool>( dl1 ) && static_cast<bool>( dl2 ) && dl1.value() == dl2.value() &&
		   studio.hasWorldDataLayers() && studio.hasDesirePaths() && studio.desirePaths() != nullptr );

	auto hy1 = studio.enableHydrology();
	auto hy2 = studio.enableHydrology();
	CHECK( static_cast<bool>( hy1 ) && static_cast<bool>( hy2 ) && hy1.value() == hy2.value() &&
		   studio.hasHydrology() );

	auto bi1 = studio.enableBiomes();
	auto bi2 = studio.enableBiomes();
	CHECK( static_cast<bool>( bi1 ) && static_cast<bool>( bi2 ) && bi1.value() == bi2.value() &&
		   studio.hasBiomes() );

	auto fo1 = studio.enableFoliage();
	auto fo2 = studio.enableFoliage();
	CHECK( static_cast<bool>( fo1 ) && static_cast<bool>( fo2 ) && fo1.value() == fo2.value() &&
		   studio.hasFoliage() );

	auto pcg1 = studio.enableWorldPcg();
	auto pcg2 = studio.enableWorldPcg();
	CHECK( static_cast<bool>( pcg1 ) && static_cast<bool>( pcg2 ) && pcg1.value() == pcg2.value() &&
		   studio.hasWorldPcg() && studio.wfcSolver() != nullptr && studio.cityBlockSubdivider() != nullptr );

	auto pl1 = studio.enablePlanetaryEcology();
	auto pl2 = studio.enablePlanetaryEcology();
	CHECK( static_cast<bool>( pl1 ) && static_cast<bool>( pl2 ) && pl1.value() == pl2.value() &&
		   studio.hasPlanetaryEcology() );

	auto te1 = studio.enableTerrainErosion();
	auto te2 = studio.enableTerrainErosion();
	CHECK( static_cast<bool>( te1 ) && static_cast<bool>( te2 ) && te1.value() == te2.value() &&
		   studio.hasTerrainErosion() );
	if ( te1 ) {
		const auto budget = te1.value()->computeMemoryBudget();
		CHECK( budget.totalSvtVramBytes > 0u );
		CHECK( budget.equivalentDenseVirtualBytes > budget.totalSvtVramBytes );
	}

	// Host-staged procedural placement (zero GPU dependency in headless unit test)
	auto pp1 = studio.enableProceduralPlacement();
	auto pp2 = studio.enableProceduralPlacement();
	CHECK( static_cast<bool>( pp1 ) && static_cast<bool>( pp2 ) && pp1.value() == pp2.value() &&
		   studio.hasProceduralPlacement() );

	auto ar1 = studio.enableArchitecture();
	auto ar2 = studio.enableArchitecture();
	CHECK( static_cast<bool>( ar1 ) && static_cast<bool>( ar2 ) && ar1.value() == ar2.value() &&
		   studio.hasArchitecture() );
	if ( ar1 ) {
		engine::world::architecture::BuildingSpec spec{};
		spec.baysX = 2u;
		spec.baysY = 2u;
		spec.stories = 2u;
		CHECK( ar1.value()->generateBuilding( spec ) == engine::world::architecture::ArchErrNone );
		const auto eq = ar1.value()->solveStaticEquilibrium();
		CHECK( eq.totalMembers > 0u );
		CHECK( eq.inEquilibrium != 0u );
	}

	auto ds1 = studio.enableDestruction();
	auto ds2 = studio.enableDestruction();
	CHECK( static_cast<bool>( ds1 ) && static_cast<bool>( ds2 ) && ds1.value() == ds2.value() &&
		   studio.hasDestruction() );
	if ( ds1 ) {
		auto pillar = engine::world::destruction::buildMasonryPillar(
			77u, engine::core::V3{ 0.0f, 0.0f, 0.0f }, 60.0f, 240.0f, 6u, 101u );
		auto addRes = studio.addDestructibleStructure( pillar );
		CHECK( static_cast<bool>( addRes ) && addRes.value() == 77u );
		CHECK( studio.destruction()->size() == 1u );
	}

	CHECK( studio.activeSubsystemCount() == 14u );

	studio.shutdown();
	CHECK( !studio.isInitialized() );
	CHECK( studio.activeSubsystemCount() == 0u );
}

// ============================================================================
// 3. Ergonomic Bundle Presets (`enableFullWeather`, `enableFullOpenWorld`, `enableLivingWorld`)
// ============================================================================
void testBundlePresets() {
	using namespace engine::api;
	using namespace engine::core;

	ConfigRegistry reg;

	{
		WorldAndWeatherStudio studio;
		CHECK( static_cast<bool>( studio.initialize( reg ) ) );
		CHECK( static_cast<bool>( studio.enableFullWeather() ) );
		CHECK( studio.hasWeatherCore() && studio.hasPrecipitation() && studio.hasLightning() );
		CHECK( !studio.hasLandscape() && !studio.hasHydrology() && !studio.hasFoliage() );
		CHECK( studio.activeSubsystemCount() == 3u );
	}

	{
		WorldAndWeatherStudio studio;
		CHECK( static_cast<bool>( studio.initialize( reg ) ) );
		CHECK( static_cast<bool>( studio.enableFullOpenWorld() ) );
		CHECK( studio.hasLandscape() && studio.hasWorldDataLayers() && studio.hasDesirePaths() &&
			   studio.hasHydrology() && studio.hasBiomes() );
		CHECK( !studio.hasWeatherCore() && !studio.hasFoliage() );
		CHECK( studio.activeSubsystemCount() == 4u );
	}

	{
		WorldAndWeatherStudio studio;
		CHECK( static_cast<bool>( studio.initialize( reg ) ) );
		CHECK( static_cast<bool>( studio.enableLivingWorld() ) );
		CHECK( studio.hasWeatherCore() && studio.hasPrecipitation() && studio.hasLightning() );
		CHECK( studio.hasLandscape() && studio.hasWorldDataLayers() && studio.hasDesirePaths() &&
			   studio.hasHydrology() && studio.hasBiomes() );
		CHECK( studio.hasFoliage() && studio.hasPlanetaryEcology() );
		CHECK( studio.activeSubsystemCount() == 9u );
	}
}

// ============================================================================
// 4. PhysicalFieldBus Auto-Wiring, Late-Enable Auto-Attach & RAII Teardown
// ============================================================================
void testPhysicalFieldBusAutoWiringAndRaiiTeardown() {
	using namespace engine::api;
	using namespace engine::core;
	using namespace engine::core::fields;
	using namespace engine::units;

	ConfigRegistry reg;
	auto busCfgRes = PhysicalFieldBusConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( busCfgRes ) );
	if ( !busCfgRes ) {
		return;
	}

	PhysicalFieldBus bus;
	bus.initialize( *busCfgRes.value() );
	CHECK( !bus.anyProducerAttached() );

	{
		WorldAndWeatherStudio studio;
		CHECK( static_cast<bool>( studio.initialize( reg ) ) );

		// Bind bus BEFORE enabling subsystems: late-enabled subsystems MUST auto-attach!
		studio.bindPhysicalFieldBus( &bus );
		CHECK( studio.physicalFieldBus() == &bus );
		CHECK( !bus.anyProducerAttached() );

		// 1. WeatherCore registers VelocityPressure + ThermalPhase producers
		CHECK( static_cast<bool>( studio.enableWeatherCore() ) );
		CHECK( studio.weatherCore()->isAttachedToBus() );
		CHECK( bus.velocityPressure().producerCount() == 1u );
		CHECK( bus.thermalPhase().producerCount() == 1u );

		// 2. Hydrology registers VelocityPressure + SurfaceLiquid producers
		CHECK( static_cast<bool>( studio.enableHydrology() ) );
		CHECK( bus.velocityPressure().producerCount() == 2u );
		CHECK( bus.surfaceLiquid().producerCount() == 1u );

		// 3. PlanetaryEcology registers VelocityPressure + ThermalPhase producers
		CHECK( static_cast<bool>( studio.enablePlanetaryEcology() ) );
		CHECK( studio.planetaryEcology()->isAttachedToFieldBus() );
		CHECK( bus.velocityPressure().producerCount() == 3u );
		CHECK( bus.thermalPhase().producerCount() == 2u );

		// 4. Enable Precipitation, Lightning & Foliage; push real storm + lightning -> bus
		CHECK( static_cast<bool>( studio.enablePrecipitation() ) );
		CHECK( static_cast<bool>( studio.enableLightning() ) );
		CHECK( static_cast<bool>( studio.enableFoliage() ) );

		bus.beginFrame();
		auto stormRes = studio.setStormProfile( StormProfile::customForcing(
			Vel3Mps( 14.0f, 3.0f, 0.0f ), 284.15f, 0.90f, 99600.0f, 22.0f, 0.0f, 3.0f, 0.95f ) );
		CHECK( static_cast<bool>( stormRes ) );

		auto strikeRes = studio.triggerLightningStrike( Pos3Meters{ 5.0f, -4.0f, 0.0f } );
		CHECK( static_cast<bool>( strikeRes ) );
		if ( strikeRes ) {
			CHECK( strikeRes.value().boltId != engine::world::weather::kAeInvalidBoltId );
			CHECK( strikeRes.value().peakCurrentKA > 1.0f );
			CHECK( strikeRes.value().segmentCount > 0u );
			CHECK( strikeRes.value().pushedPressureImpulseToBus );
		}

		// Step cascade: Foliage pulls wind/weather via PhysicalFieldBus, Precipitation runs with bus
		auto sum = studio.step( Seconds( 1.0f / 60.0f ) );
		CHECK( sum.stepped );
		CHECK( sum.weatherCoreStepped );
		CHECK( sum.precipitationStepped );
		CHECK( sum.lightningStepped );
		CHECK( sum.hydrologyStepped );
		CHECK( sum.foliageStepped );
		CHECK( sum.planetaryStepped );

		// Verify PhysicalFieldBus received the lightning pressure impulse & live wind/thermal probes
		const auto impulses = bus.velocityPressure().drainPressureImpulses();
		CHECK( !impulses.empty() );
		const auto vpSample = bus.velocityPressure().sampleVelocityPressure( Pos3Meters{ 0.0f, 0.0f, 10.0f } );
		CHECK( std::hypot( vpSample.velX, vpSample.velY ) > 5.0f );
		const auto thSample = bus.thermalPhase().sampleThermal( Pos3Meters{ 0.0f, 0.0f, 2.0f } );
		CHECK( thSample.rainRateMmHr > 10.0f );

		// Verify Foliage ingested wind & rain from the bus into its live uniforms
		const auto foliageU = studio.foliage()->buildUniforms( 0.0f );
		CHECK( std::hypot( foliageU.windX, foliageU.windY ) > 3.0f );
		CHECK( foliageU.rainRateMmHr > 10.0f );

		// Detach explicitly -> 0 producers remain attached
		studio.bindPhysicalFieldBus( nullptr );
		CHECK( studio.physicalFieldBus() == nullptr );
		CHECK( !studio.weatherCore()->isAttachedToBus() );
		CHECK( !studio.planetaryEcology()->isAttachedToFieldBus() );
		CHECK( !bus.anyProducerAttached() );
		CHECK( bus.velocityPressure().producerCount() == 0u );
		CHECK( bus.thermalPhase().producerCount() == 0u );
		CHECK( bus.surfaceLiquid().producerCount() == 0u );

		// Re-bind right before scope exit to prove RAII destructor detaches ALL producers cleanly
		studio.bindPhysicalFieldBus( &bus );
		CHECK( bus.velocityPressure().producerCount() == 3u );
		CHECK( bus.thermalPhase().producerCount() == 2u );
		CHECK( bus.surfaceLiquid().producerCount() == 1u );
	}

	// After studio destruction, bus MUST have strictly 0 dangling producers
	CHECK( !bus.anyProducerAttached() );
	CHECK( bus.velocityPressure().producerCount() == 0u );
	CHECK( bus.thermalPhase().producerCount() == 0u );
	CHECK( bus.surfaceLiquid().producerCount() == 0u );
}

// ============================================================================
// 5. Full Step Cascade & Aggregated `sampleEnvironment()` Multi-System Query
// ============================================================================
void testUnifiedStepCascadeAndEnvironmentSampling() {
	using namespace engine::api;
	using namespace engine::core;
	using namespace engine::units;
	using namespace engine::world::openworld;
	using namespace engine::world::weather;

	ConfigRegistry reg;
	WorldAndWeatherStudio studio;
	CHECK( static_cast<bool>( studio.initialize( reg ) ) );
	CHECK( static_cast<bool>( studio.enableLivingWorld() ) );
	CHECK( static_cast<bool>( studio.enableDestruction() ) );

	// 1. Author indoor shelter rect in WeatherCore at X in [15, 35], Y in [-10, 10]
	ShelterCellGpu roof = makeOpenSkyShelterCell();
	roof.topOccluderHeightM = 6.0f;
	roof.overhangCeilingHeightM = 4.0f;
	roof.windbreakHeightM = 4.0f;
	roof.porosityAndFlags =
		packShelterPorosityAndFlags( 0.0f, kShelterHasRoof | kShelterIndoorEnclosed | kShelterHasWindbreak );
	studio.weatherCore()->paintShelterRectWorld( 15.0f, 35.0f, -10.0f, 10.0f, roof );
	studio.weatherCore()->rebuildShelterAux();

	// Apply strong rainy synoptic forcing
	CHECK( static_cast<bool>( studio.setStormProfile( StormProfile::customForcing(
		Vel3Mps( 12.0f, 0.0f, 0.0f ), 286.15f, 0.88f, 100200.0f, 18.0f, 0.0f, 0.0f, 0.90f ) ) ) );

	// 2. Author a flowing river through (0, 0) in Hydrology
	auto* hydro = studio.hydrology();
	const uint32_t spId = hydro->beginRiverSpline();
	RiverNodeGpu n0{};
	n0.worldPosM = HydroVec3{ -40.0f, 0.0f, 5.0f };
	n0.widthM = 16.0f;
	n0.bedDepthM = 2.5f;
	n0.dischargeM3S = 40.0f;
	n0.splineId = spId;
	n0.bodyKind = kWaterRiver;
	n0.flags = kRiverNodeFlagActive | kRiverNodeFlagSplineStart;
	RiverNodeGpu n1{};
	n1.worldPosM = HydroVec3{ 40.0f, 0.0f, 3.0f };
	n1.widthM = 16.0f;
	n1.bedDepthM = 2.5f;
	n1.dischargeM3S = 40.0f;
	n1.splineId = spId;
	n1.bodyKind = kWaterRiver;
	n1.flags = kRiverNodeFlagActive | kRiverNodeFlagSplineEnd;
	const uint32_t idx0 = hydro->addRiverNode( n0 );
	const uint32_t idx1 = hydro->addRiverNode( n1 );
	CHECK( hydro->connectRiverNodes( idx0, idx1 ) );
	hydro->solveNetwork();

	// 3. Author overlapping Biomes + an Environment Soundscape Zone at (0, 0)
	auto* bio = studio.biomes();
	BiomeRuleProfileGpu temperateForest{};
	temperateForest.biomeId = 10u;
	temperateForest.altMinM = -50.0f;
	temperateForest.altMaxM = 800.0f;
	temperateForest.tempMinK = 270.0f;
	temperateForest.tempMaxK = 305.0f;
	temperateForest.precipMinMmYr = 200.0f;
	temperateForest.precipMaxMmYr = 3500.0f;
	temperateForest.priority = 1.0f;
	temperateForest.flags = kBiomeFlagActive;
	CHECK( bio->registerBiomeRule( temperateForest ) != kOwInvalidIndex );

	BiomeRuleProfileGpu riverWetland = temperateForest;
	riverWetland.biomeId = 20u;
	riverWetland.waterProxMaxM = 30.0f;
	riverWetland.priority = 1.15f;
	CHECK( bio->registerBiomeRule( riverWetland ) != kOwInvalidIndex );

	EnvironmentZoneVolumeGpu hallZone{};
	hallZone.zoneId = 7u;
	hallZone.centerM = OpenWorldVec3{ 0.0f, 0.0f, 0.0f };
	hallZone.shapeKind = kZoneSphere;
	hallZone.halfExtentsOrRadius = OpenWorldVec3{ 20.0f, 20.0f, 20.0f };
	hallZone.blendMarginM = 4.0f;
	hallZone.priority = 5;
	hallZone.soundscapeId = 42u;
	hallZone.reverbRt60Sec = 2.2f;
	hallZone.reverbWet01 = 0.65f;
	hallZone.flags = kZoneFlagActive;
	CHECK( bio->registerEnvironmentZone( hallZone ) != kOwInvalidIndex );

	// Step all active systems cleanly
	WorldStepInput stepIn{};
	stepIn.focusPosM = Pos3Meters{ 0.0f, 0.0f, 2.0f };
	const auto sum = studio.step( Seconds( 1.0f / 30.0f ), stepIn );
	CHECK( sum.stepped );
	CHECK( sum.weatherCoreStepped );
	CHECK( sum.precipitationStepped );
	CHECK( sum.lightningStepped );
	CHECK( sum.hydrologyStepped );
	CHECK( sum.foliageStepped );
	CHECK( sum.desirePathsStepped );
	CHECK( sum.planetaryStepped );
	CHECK( sum.destructionUpdated );

	// Sample open-sky river point (0, 0, 2.0)
	const auto openSample = studio.sampleEnvironment( Pos3Meters{ 0.0f, 0.0f, 2.0f } );
	CHECK( openSample.hasWeather );
	CHECK( openSample.windMps.speed().raw() > 5.0f );
	CHECK( openSample.rainRateMmHr > 10.0f );
	CHECK( !openSample.isIndoorSheltered );
	CHECK( openSample.skyExposure01 > 0.85f );
	CHECK_NEAR( openSample.temperatureK, 286.15f, 3.0f );

	CHECK( openSample.hasWater );
	CHECK( openSample.waterDepthM > 0.5f );
	CHECK( openSample.isSubmerged );
	CHECK( openSample.waterVelocityMps.x > 0.1f );
	CHECK( openSample.waterBodyKind == kWaterRiver );

	CHECK( openSample.hasTerrain );
	CHECK( std::isfinite( openSample.terrainHeightM ) );

	CHECK( openSample.hasBiome );
	CHECK( openSample.primaryBiomeId == 20u || openSample.primaryBiomeId == 10u );
	CHECK( openSample.primarySoundscapeId == 42u );
	CHECK( openSample.reverbRt60Sec > 1.5f );

	// Sample indoor sheltered point (25, 0, 1.7)
	const auto indoorSample = studio.sampleEnvironment( Pos3Meters{ 25.0f, 0.0f, 1.7f } );
	CHECK( indoorSample.hasWeather );
	CHECK( indoorSample.isIndoorSheltered );
	CHECK( indoorSample.skyExposure01 < 0.15f );
	CHECK( indoorSample.rainRateMmHr < openSample.rainRateMmHr );
}

// ============================================================================
// 6. Unified `stampTraversal()` Fan-Out -> Snow + DesirePaths + Foliage!
// ============================================================================
void testUnifiedTraversalStampFanOut() {
	using namespace engine::api;
	using namespace engine::core;
	using namespace engine::units;

	ConfigRegistry reg;
	WorldAndWeatherStudio studio;
	CHECK( static_cast<bool>( studio.initialize( reg ) ) );
	CHECK( static_cast<bool>( studio.enablePrecipitation() ) );
	CHECK( static_cast<bool>( studio.enableWorldDataLayers() ) );
	CHECK( static_cast<bool>( studio.enableFoliage() ) );

	// Seed uniform 40 cm powder snowpack across the snow grid
	studio.precipitation()->fillSnowDepth( 0.40f, 140.0f );

	const Pos3Meters stepPos{ 2.0f, 2.0f, 0.0f };
	const auto before = studio.sampleEnvironment( stepPos );
	CHECK( before.hasSnowSurface );
	CHECK_NEAR( before.snowDepthM, 0.40f, 0.005f );
	CHECK_NEAR( before.snowCompactedDepthM, 0.0f, 1.0e-4f );
	CHECK( before.hasDesirePath );
	CHECK_NEAR( before.desirePathWear01, 0.0f, 1.0e-4f );
	CHECK( before.hasFoliage );
	CHECK_NEAR( before.foliageBend01, 0.0f, 1.0e-4f );

	// ONE unified call fans out into Snow Deformation + Desire Paths + Foliage Trample!
	auto repRes = studio.stampTraversal( stepPos, Meters( 1.25f ), 90.0f, true, simd_float2{ 2.8f, 0.4f } );
	CHECK( static_cast<bool>( repRes ) );
	if ( repRes ) {
		CHECK( repRes.value().snowStamped );
		CHECK( repRes.value().desirePathStamped );
		CHECK( repRes.value().foliageStamped );
		CHECK( repRes.value().subsystemsStamped == 3u );
	}

	// Step once -> all three grids ingest the stamped contact coherently
	WorldStepInput stepIn{};
	stepIn.focusPosM = stepPos;
	stepIn.desirePathDeltaDaysOverride = 0.0f; // hold regrowth at 0 so immediate wear is measured cleanly
	const auto sum = studio.step( Seconds( 1.0f / 30.0f ), stepIn );
	CHECK( sum.stepped );
	CHECK( sum.precipitationStepped );
	CHECK( sum.foliageStepped );
	CHECK( sum.desirePathsStepped );
	CHECK( sum.desirePathStampsApplied == 1u );

	// Transient stamps should be cleared automatically after step
	CHECK( studio.precipitation()->deformStamps().empty() );
	CHECK( studio.desirePaths()->pendingStamps().empty() );
	CHECK( studio.foliage()->stampers().empty() );

	// Verify ALL THREE physical fields responded coherently at `stepPos`!
	const auto after = studio.sampleEnvironment( stepPos );
	CHECK( after.snowDepthM < before.snowDepthM - 0.02f );
	CHECK( after.snowCompactedDepthM > 0.005f );
	CHECK( after.desirePathWear01 > 0.01f );
	CHECK( after.foliageBend01 > 0.05f );
}

// ============================================================================
// 7. Storm Profiles, Lightning Strikes & StudioErrorCode Negative Controls
// ============================================================================
void testStormProfileLightningAndErrorPaths() {
	using namespace engine::api;
	using namespace engine::core;
	using namespace engine::units;

	// A. NotInitialized errors before initialize()
	{
		WorldAndWeatherStudio uninit;
		auto e1 = uninit.enableWeatherCore();
		CHECK( !e1 && e1.error().code == StudioErrorCode::NotInitialized );

		auto e2 = uninit.enableFullWeather();
		CHECK( !e2 && e2.error().code == StudioErrorCode::NotInitialized );

		auto e3 = uninit.enableFullOpenWorld();
		CHECK( !e3 && e3.error().code == StudioErrorCode::NotInitialized );

		auto e4 = uninit.enableLivingWorld();
		CHECK( !e4 && e4.error().code == StudioErrorCode::NotInitialized );

		auto e5 = uninit.setStormProfile( StormProfile::supercellThunderstorm() );
		CHECK( !e5 && e5.error().code == StudioErrorCode::NotInitialized );

		auto e6 = uninit.triggerLightningStrike( Pos3Meters::origin() );
		CHECK( !e6 && e6.error().code == StudioErrorCode::NotInitialized );

		auto e7 = uninit.stampTraversal( Pos3Meters::origin(), Meters( 0.5f ), 70.0f );
		CHECK( !e7 && e7.error().code == StudioErrorCode::NotInitialized );

		auto pillar = engine::world::destruction::buildMasonryPillar( 1u, engine::core::V3{ 0.0f, 0.0f, 0.0f } );
		auto e8 = uninit.addDestructibleStructure( pillar );
		CHECK( !e8 && e8.error().code == StudioErrorCode::NotInitialized );
	}

	// B. WeatherFailure & WorldFailure when target subsystem is not enabled or disabled via config
	{
		ConfigRegistry reg;
		WorldAndWeatherStudio studio;
		CHECK( static_cast<bool>( studio.initialize( reg ) ) );

		auto stormFail = studio.setStormProfile( StormProfile::winterBlizzard() );
		CHECK( !stormFail && stormFail.error().code == StudioErrorCode::WeatherFailure );

		auto boltFail = studio.triggerLightningStrike( Pos3Meters{ 10.0f, 10.0f, 0.0f } );
		CHECK( !boltFail && boltFail.error().code == StudioErrorCode::WeatherFailure );

		auto pillar = engine::world::destruction::buildMasonryPillar( 2u, engine::core::V3{ 0.0f, 0.0f, 0.0f } );
		auto destFail = studio.addDestructibleStructure( pillar );
		CHECK( !destFail && destFail.error().code == StudioErrorCode::WorldFailure );

		// Config-disabled subsystem produces WeatherFailure / WorldFailure cleanly
		ConfigRegistry disabledReg;
		disabledReg.setEngineOverrideJson( "World/Weather/Frontier/AtmosphericWeatherCore",
										   R"({"enabled": false})" );
		disabledReg.setEngineOverrideJson( "World/OpenWorld/LandscapeLayersAndTerrainMeshBlend",
										   R"({"enabled": false})" );
		WorldAndWeatherStudio disabledStudio;
		CHECK( static_cast<bool>( disabledStudio.initialize( disabledReg ) ) );

		auto weatherDisabled = disabledStudio.enableWeatherCore();
		CHECK( !weatherDisabled && weatherDisabled.error().code == StudioErrorCode::WeatherFailure );

		auto landscapeDisabled = disabledStudio.enableLandscape();
		CHECK( !landscapeDisabled && landscapeDisabled.error().code == StudioErrorCode::WorldFailure );
	}

	// C. InvalidArgument errors & fluent StormProfile preset transitions
	{
		ConfigRegistry reg;
		WorldAndWeatherStudio studio;
		CHECK( static_cast<bool>( studio.initialize( reg ) ) );
		CHECK( static_cast<bool>( studio.enableFullWeather() ) );

		const float nanVal = std::numeric_limits<float>::quiet_NaN();
		auto badStamp1 = studio.stampTraversal( Pos3Meters::origin(), Meters( -0.5f ), 70.0f );
		CHECK( !badStamp1 && badStamp1.error().code == StudioErrorCode::InvalidArgument );

		auto badStamp2 = studio.stampTraversal( Pos3Meters{ nanVal, 0.0f, 0.0f }, Meters( 0.5f ), 70.0f );
		CHECK( !badStamp2 && badStamp2.error().code == StudioErrorCode::InvalidArgument );

		auto badStrike = studio.triggerLightningStrike( Pos3Meters{ 0.0f, 0.0f, 0.0f },
														engine::world::weather::kBoltCloudToGroundNeg, -1.0f, -5.0f );
		CHECK( !badStrike && badStrike.error().code == StudioErrorCode::InvalidArgument );

		StormProfile badStorm = StormProfile::supercellThunderstorm();
		badStorm.lightningChargeScale = -1.0f;
		auto badStormRes = studio.setStormProfile( badStorm );
		CHECK( !badStormRes && badStormRes.error().code == StudioErrorCode::InvalidArgument );

		// Valid preset storm transitions: clear -> blizzard -> supercell thunderstorm + strike
		CHECK( static_cast<bool>( studio.setStormProfile( StormProfile::clearSkies() ) ) );
		const auto clearEnv = studio.sampleEnvironment( Pos3Meters{ 0.0f, 0.0f, 2.0f } );
		CHECK( clearEnv.weatherState == engine::world::weather::kWeatherStateClear );
		CHECK_NEAR( clearEnv.rainRateMmHr, 0.0f, 0.05f );

		CHECK( static_cast<bool>( studio.setStormProfile( StormProfile::winterBlizzard() ) ) );
		const auto blizEnv = studio.sampleEnvironment( Pos3Meters{ 0.0f, 0.0f, 2.0f } );
		CHECK( blizEnv.weatherState == engine::world::weather::kWeatherStateWhiteoutBlizzard );
		CHECK( blizEnv.snowRateMmHr > 1.0f );

		CHECK( static_cast<bool>( studio.setStormProfile( StormProfile::supercellThunderstorm() ) ) );
		auto strikeOk = studio.triggerLightningStrike(
			Pos3Meters{ 0.0f, 0.0f, 0.0f }, engine::world::weather::kBoltCloudToGroundPos, 5000.0f, 120.0f );
		CHECK( static_cast<bool>( strikeOk ) );
		if ( strikeOk ) {
			CHECK( strikeOk.value().boltId != engine::world::weather::kAeInvalidBoltId );
			CHECK_NEAR( strikeOk.value().peakCurrentKA, 120.0f, 1.0f );
			CHECK( strikeOk.value().blastEnergyJ > 0.0f );
			CHECK( strikeOk.value().segmentCount > 0u );
		}
		CHECK( !studio.lightning()->acousticWaves().empty() );
	}
}

} // namespace

int main() {
	@autoreleasepool {
		testStrictConfigAndNegativeControls();
		testZeroCostOptInAndLazyEnableAll14();
		testBundlePresets();
		testPhysicalFieldBusAutoWiringAndRaiiTeardown();
		testUnifiedStepCascadeAndEnvironmentSampling();
		testUnifiedTraversalStampFanOut();
		testStormProfileLightningAndErrorPaths();
	}

	if ( gFailures > 0 ) {
		std::cerr << "[WorldAndWeatherStudioTest] FAILED with " << gFailures << " failure(s)\n";
		return 1;
	}
	std::cout << "[WorldAndWeatherStudioTest] ALL PASSED\n";
	return 0;
}
