#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/API/OrraEngine.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Core/Units.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <new>
#include <pthread.h>
#include <string>
#include <vector>

// ============================================================================
// Thread-Scoped Global Allocation Counter (Proves 0 Steady-State Allocs!)
// ============================================================================
namespace {

std::atomic<pthread_t> gTrackThread{ nullptr };
std::atomic<uint64_t> gAllocCount{ 0u };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	const pthread_t target = gTrackThread.load( std::memory_order_relaxed );
	if ( target != nullptr && pthread_equal( pthread_self(), target ) != 0 ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0u, std::memory_order_relaxed );
		gTrackThread.store( pthread_self(), std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackThread.store( nullptr, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t sz ) {
	return trackedAlloc( sz, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t sz ) {
	return trackedAlloc( sz, alignof( std::max_align_t ) );
}
void* operator new( std::size_t sz, std::align_val_t al ) {
	return trackedAlloc( sz, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t sz, std::align_val_t al ) {
	return trackedAlloc( sz, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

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
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

// ============================================================================
// 1. Strict `OrraEngineConfig` Defaults, Sparse Back-Compat, Overrides & Negatives
// ============================================================================
void testOrraEngineConfigDefaultsOverridesAndNegatives() {
	using namespace engine::api;
	using namespace engine::core;

	// A. Canonical default load from `Engine/Config/API/orra_engine_config.json`
	{
		ConfigRegistry reg;
		auto cfgRes = loadConfig<OrraEngineConfig>( reg );
		CHECK( static_cast<bool>( cfgRes ) );
		if ( cfgRes ) {
			const auto& c = cfgRes.value();
			CHECK( c.schemaVersion == 1u );
			CHECK( c.enableVisuals );
			CHECK( !c.enableAudio );
			CHECK( !c.enablePhysics );
			CHECK( !c.enableAi );
			CHECK( !c.enableMotionAndBio );
			CHECK( !c.enableWorldAndWeather );
			CHECK( !c.enableCinemaAndAutomation );
			CHECK( !c.enableFrontierRender );
			CHECK( !c.enableProductionAndPlatform );
			CHECK( c.autoWireSharedBuses );
			CHECK_NEAR( c.defaultFixedDtHz, 60.0f, 1e-5 );
			CHECK( c.resetFrameArenaEachTick );
		}
	}

	// B. Sparse legacy JSON fixture (without the 5 new keys) remains 100% valid
	{
		ConfigRegistry reg;
		auto sparseRes = reg.loadFromMemory<OrraEngineConfig>( "sparse/legacy_orra_engine",
															   R"({
				"schema_version": 1,
				"enable_visuals": true,
				"enable_audio": false,
				"enable_physics": true,
				"enable_ai": false,
				"enable_motion_and_bio": false,
				"default_fixed_dt_hz": 120.0,
				"reset_frame_arena_each_tick": true
			})" );
		CHECK( static_cast<bool>( sparseRes ) );
		if ( sparseRes && sparseRes.value() != nullptr ) {
			const auto& c = *sparseRes.value();
			CHECK( c.enableVisuals && c.enablePhysics );
			CHECK( !c.enableWorldAndWeather );
			CHECK( !c.enableCinemaAndAutomation );
			CHECK( !c.enableFrontierRender );
			CHECK( !c.enableProductionAndPlatform );
			CHECK( c.autoWireSharedBuses );
			CHECK_NEAR( c.defaultFixedDtHz, 120.0f, 1e-5 );
		}
	}

	// C. Positive overrides activating the 4 new studios & toggling auto_wire_shared_buses
	{
		ConfigRegistry reg;
		setEngineOverrideJsonFor<OrraEngineConfig>( reg,
													R"({
														"enable_world_and_weather": true,
														"enable_cinema_and_automation": true,
														"enable_frontier_render": true,
														"enable_production_and_platform": true,
														"auto_wire_shared_buses": false
													})" );
		OrraEngine engine;
		auto initRes = engine.initialize( reg );
		CHECK( static_cast<bool>( initRes ) );
		CHECK( engine.isInitialized() );
		CHECK( engine.hasVisuals() );
		CHECK( engine.hasWorldAndWeather() );
		CHECK( engine.hasCinemaAndAutomation() );
		CHECK( engine.hasFrontierRender() );
		CHECK( engine.hasProductionAndPlatform() );
		CHECK( !engine.hasAudio() );
		CHECK( !engine.hasPhysics() );
		CHECK( !engine.hasAi() );
		CHECK( !engine.hasMotionAndBio() );
		CHECK( !engine.autoWireSharedBuses() );
		CHECK( !engine.hasPhysicalFieldBus() );
	}

	// D. Negative controls: UnknownKey, SchemaVersionMismatch, RangeViolation, ParseError
	{
		ConfigRegistry negReg;

		negReg.setEngineOverrideJson( "API/OrraEngine", R"({"enable_magic_studio": true})" );
		auto rUnknown = loadConfig<OrraEngineConfig>( negReg );
		CHECK( !static_cast<bool>( rUnknown ) );
		CHECK( rUnknown.error().code == ConfigErrorCode::UnknownKey );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/OrraEngine", R"({"schema_version": 99})" );
		auto rSchema = loadConfig<OrraEngineConfig>( negReg );
		CHECK( !static_cast<bool>( rSchema ) );
		CHECK( rSchema.error().code == ConfigErrorCode::SchemaVersionMismatch );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/OrraEngine", R"({"default_fixed_dt_hz": 0.0})" );
		auto rRange = loadConfig<OrraEngineConfig>( negReg );
		CHECK( !static_cast<bool>( rRange ) );
		CHECK( rRange.error().code == ConfigErrorCode::RangeViolation );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/OrraEngine", R"({"default_fixed_dt_hz": NaN})" );
		auto rParse = loadConfig<OrraEngineConfig>( negReg );
		CHECK( !static_cast<bool>( rParse ) );
		CHECK( rParse.error().code == ConfigErrorCode::ParseError );

		// OrraEngine::initialize() surfaces ConfigFailure cleanly and leaves engine uninitialized
		OrraEngine badEngine;
		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/OrraEngine", R"({"bogus_key": 123})" );
		auto badInit = badEngine.initialize( negReg );
		CHECK( !static_cast<bool>( badInit ) );
		if ( !badInit ) {
			CHECK( badInit.error().code == StudioErrorCode::ConfigFailure );
		}
		CHECK( !badEngine.isInitialized() );
		CHECK( badEngine.activeStudioCount() == 0u );
	}

	std::cout << "[PASS] 1. OrraEngineConfig defaults, sparse back-compat, overrides & negative controls\n";
}

// ============================================================================
// 2. All 5 Ergonomic Builder Profiles & Lazy Shared-Bus Auto-Wiring
// ============================================================================
void testAllFiveErgonomicBuilderProfilesAndLazyAutoWiring() {
	using namespace engine::api;

	// Profile 1: headless() -> CoreStudio only (0 optional studios, 0 B PhysicalFieldBus)
	{
		OrraEngine engine;
		CHECK( static_cast<bool>( OrraEngine::builder().headless().build( engine ) ) );
		CHECK( engine.isInitialized() );
		CHECK( engine.activeStudioCount() == 1u );
		CHECK( !engine.hasVisuals() && !engine.hasAudio() && !engine.hasPhysics() && !engine.hasAi() );
		CHECK( !engine.hasMotionAndBio() && !engine.hasWorldAndWeather() && !engine.hasCinemaAndAutomation() );
		CHECK( !engine.hasFrontierRender() && !engine.hasProductionAndPlatform() );
		CHECK( !engine.hasPhysicalFieldBus() );
	}

	// Profile 2: playableGame() -> Core + Visuals + Audio + Physics + AI + MotionAndBio (6 studios)
	{
		OrraEngine engine;
		CHECK( static_cast<bool>( OrraEngine::builder().playableGame().build( engine ) ) );
		CHECK( engine.activeStudioCount() == 6u );
		CHECK( engine.hasVisuals() && engine.hasAudio() && engine.hasPhysics() && engine.hasAi() &&
			   engine.hasMotionAndBio() );
		CHECK( !engine.hasWorldAndWeather() && !engine.hasCinemaAndAutomation() &&
			   !engine.hasFrontierRender() && !engine.hasProductionAndPlatform() );
		CHECK( engine.hasPhysicalFieldBus() );
		CHECK( engine.physics()->physicalFieldBus() == engine.physicalFieldBus() );
		CHECK( engine.motionAndBio()->physicalFieldBus() == engine.physicalFieldBus() );
	}

	// Profile 3: openWorldSandbox() -> + WorldAndWeather + FrontierRender (8 studios)
	{
		OrraEngine engine;
		CHECK( static_cast<bool>( OrraEngine::builder().openWorldSandbox().build( engine ) ) );
		CHECK( engine.activeStudioCount() == 8u );
		CHECK( engine.hasVisuals() && engine.hasAudio() && engine.hasPhysics() && engine.hasAi() &&
			   engine.hasMotionAndBio() && engine.hasWorldAndWeather() && engine.hasFrontierRender() );
		CHECK( !engine.hasCinemaAndAutomation() && !engine.hasProductionAndPlatform() );
		CHECK( engine.hasPhysicalFieldBus() );
		CHECK( engine.world()->physicalFieldBus() == engine.physicalFieldBus() );
		CHECK( engine.physics()->physicalFieldBus() == engine.physicalFieldBus() );
		CHECK( engine.motionAndBio()->physicalFieldBus() == engine.physicalFieldBus() );
	}

	// Profile 4: cinematicProduction() -> Core + Visuals + Audio + Physics + Motion + World + Cinema +
	//            FrontierRender + Production (9 studios; AI opt-in)
	{
		OrraEngine engine;
		CHECK( static_cast<bool>( OrraEngine::builder().cinematicProduction().build( engine ) ) );
		CHECK( engine.activeStudioCount() == 9u );
		CHECK( engine.hasVisuals() && engine.hasAudio() && engine.hasPhysics() && !engine.hasAi() );
		CHECK( engine.hasMotionAndBio() && engine.hasWorldAndWeather() && engine.hasCinemaAndAutomation() &&
			   engine.hasFrontierRender() && engine.hasProductionAndPlatform() );
		CHECK( engine.hasPhysicalFieldBus() );
		CHECK( engine.world()->physicalFieldBus() == engine.physicalFieldBus() );
		CHECK( engine.cinema()->physicalFieldBus() == engine.physicalFieldBus() );
		CHECK( engine.cinema()->eventBus() == &engine.core().events() );
	}

	// Profile 5: fullStudio() -> ALL 10 Studios + auto-wired PhysicalFieldBus & EventBus!
	{
		OrraEngine engine;
		CHECK( static_cast<bool>( OrraEngine::builder().fullStudio().build( engine ) ) );
		CHECK( engine.activeStudioCount() == 10u );
		CHECK( engine.hasVisuals() && engine.visuals() != nullptr );
		CHECK( engine.hasAudio() && engine.audio() != nullptr );
		CHECK( engine.hasPhysics() && engine.physics() != nullptr );
		CHECK( engine.hasAi() && engine.ai() != nullptr );
		CHECK( engine.hasMotionAndBio() && engine.motionAndBio() != nullptr );
		CHECK( engine.hasWorldAndWeather() && engine.world() != nullptr );
		CHECK( engine.hasCinemaAndAutomation() && engine.cinema() != nullptr );
		CHECK( engine.hasFrontierRender() && engine.frontierRender() != nullptr );
		CHECK( engine.hasProductionAndPlatform() && engine.production() != nullptr );
		CHECK( engine.hasPhysicalFieldBus() && engine.physicalFieldBus() != nullptr );

		auto* const bus = engine.physicalFieldBus();
		CHECK( engine.world()->physicalFieldBus() == bus );
		CHECK( engine.physics()->physicalFieldBus() == bus );
		CHECK( engine.motionAndBio()->physicalFieldBus() == bus );
		CHECK( engine.cinema()->physicalFieldBus() == bus );
		CHECK( engine.cinema()->eventBus() == &engine.core().events() );
	}

	// Lazy runtime opt-in on a default engine automatically initializes & binds shared PhysicalFieldBus
	{
		OrraEngine engine;
		CHECK( static_cast<bool>( engine.initialize() ) );
		CHECK( engine.hasVisuals() );
		CHECK( !engine.hasWorldAndWeather() );
		CHECK( !engine.hasPhysicalFieldBus() );

		auto wRes = engine.enableWorldAndWeather();
		CHECK( static_cast<bool>( wRes ) && engine.hasWorldAndWeather() );
		CHECK( engine.hasPhysicalFieldBus() );
		CHECK( wRes.value()->physicalFieldBus() == engine.physicalFieldBus() );

		auto cRes = engine.enableCinemaAndAutomation();
		CHECK( static_cast<bool>( cRes ) && engine.hasCinemaAndAutomation() );
		CHECK( cRes.value()->physicalFieldBus() == engine.physicalFieldBus() );
		CHECK( cRes.value()->eventBus() == &engine.core().events() );

		auto fRes = engine.enableFrontierRender();
		CHECK( static_cast<bool>( fRes ) && engine.hasFrontierRender() );
		CHECK( engine.lastFrontierFramePlan() != nullptr );

		auto pRes = engine.enableProductionAndPlatform();
		CHECK( static_cast<bool>( pRes ) && engine.hasProductionAndPlatform() );
	}

	// Explicit opt-out of auto shared-bus wiring keeps PhysicalFieldBus nullptr (0 B!)
	{
		OrraEngine engine;
		CHECK( static_cast<bool>( OrraEngine::builder()
									  .headless()
									  .withWorldAndWeather()
									  .withPhysics()
									  .withAutoWireSharedBuses( false )
									  .build( engine ) ) );
		CHECK( engine.hasWorldAndWeather() && engine.hasPhysics() );
		CHECK( !engine.hasPhysicalFieldBus() );
		CHECK( engine.world()->physicalFieldBus() == nullptr );
		CHECK( engine.physics()->physicalFieldBus() == nullptr );
	}

	std::cout << "[PASS] 2. All 5 ergonomic builder profiles & lazy shared-bus auto-wiring\n";
}

// ============================================================================
// 3. Real End-to-End Closed-Loop All-10-Studios Cross-Domain `stepFrame()`
// ============================================================================
void testEndToEndAll10StudiosClosedLoopStepFrame() {
	using namespace engine::api;
	using namespace engine::units;
	using namespace engine::units::literals;

	OrraEngine engine;
	auto buildRes = OrraEngine::builder().fullStudio().build( engine );
	CHECK( static_cast<bool>( buildRes ) );
	if ( !buildRes ) {
		std::cerr << "fullStudio build failed: " << buildRes.error().format() << "\n";
		return;
	}
	CHECK( engine.activeStudioCount() == 10u );
	CHECK( engine.hasPhysicalFieldBus() );

	// --- Studio 1 (Core): live ECS hero entity ---
	const auto hero = engine.core()
						  .spawnEntity()
						  .named( 1001u )
						  .at( Pos3Meters( 0.0_m, 0.0_m, 1.7_m ) )
						  .withVelocity( Vel3Mps( 1.5_mps, 0.0_mps, 0.0_mps ) )
						  .finish();
	CHECK( engine.core().registry().alive( hero ) );

	// --- Studio 2 (Visuals & Materials): AgX + Golden-Hour Sky ---
	engine.visuals()->setToneMapper( ToneMapperKind::AgX );
	const auto skyU = engine.visuals()->setSkyTimeOfDay( 16.5f, 51.5_deg, 172.0f );
	CHECK( std::isfinite( skyU.sunDirAndLux.x ) );

	// --- Studio 7 (World & Weather): Living World + Flowing River + Storm + Lightning ---
	CHECK( static_cast<bool>( engine.world()->enableLivingWorld() ) );
	CHECK( engine.world()->weatherCore()->isAttachedToBus() );
	CHECK( engine.world()->planetaryEcology()->isAttachedToFieldBus() );

	// Author a flowing river through (0, 0) with surface at Z ~ 4.0 m and depth 2.5 m
	{
		using namespace engine::world::openworld;
		auto* hydro = engine.world()->hydrology();
		CHECK( hydro != nullptr );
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
	}

	// --- Studio 4 (Physics): Rigid Body + Ballistics + Explosions + SurfaceLiquid + Decay + Blast ---
	CHECK( static_cast<bool>( engine.physics()->enableExplosionsAndFragmentation() ) );
	CHECK( static_cast<bool>( engine.physics()->enableBallisticsAndFirearms() ) );
	CHECK( static_cast<bool>( engine.physics()->enableSurfaceLiquidField() ) );
	CHECK( static_cast<bool>( engine.physics()->enableDecayAndAging() ) );
	CHECK( static_cast<bool>( engine.physics()->enableCompressibleBlastField() ) );
	CHECK( static_cast<bool>( engine.physics()->enableAeroVortexField() ) );

	auto rigidBodyRes = engine.physics()
							->spawnRigidBody()
							.sphere( 0.35_m )
							.at( Pos3Meters( 0.0_m, 0.0_m, 10.0_m ) )
							.withMass( 4.0_kg )
							.finish();
	CHECK( static_cast<bool>( rigidBodyRes ) && rigidBodyRes.value().valid() );

	{
		using namespace engine::physics::deformation::multiscale;
		DecayEnvironmentCatalyst cat{};
		cat.wetness01 = 0.85f;
		cat.temperatureC = 14.0f;
		(void)engine.physics()->decayField()->addDecayZone(
			DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 1.5f,
			static_cast<uint32_t>( IronRedRustFlaking ), *engine.physics()->decayCatalog(), 10.0f, 0.25f, 1.0f,
			cat, 7u );
		CHECK( engine.physics()->decayField()->stampCount() == 1u );
	}
	CHECK( static_cast<bool>( engine.physics()->depositSurfaceLiquid(
		Pos3Meters( 0.0_m, 0.0_m, 0.0_m ), engine::physics::thermo::kLiquidSpeciesFreshWater, 120.0f ) ) );
	CHECK( static_cast<bool>( engine.physics()->fireBallisticRound(
		engine::combat::ballistics::FirearmPresetId::FlintlockMusket, Pos3Meters( 0.0_m, 0.0_m, 1.5_m ),
		simd_float3{ 1.0f, 0.0f, 0.0f } ) ) );

	// --- Studio 5 (AI & Gameplay): Composed Mind + Universal Narrative Trigger ---
	auto trigRes = engine.ai()->enableUniversalTriggers();
	CHECK( static_cast<bool>( trigRes ) && trigRes.value() != nullptr );
	if ( trigRes ) {
		using namespace engine::ai::choreography;
		const auto rule = TriggerBuilder( "StormAmbushNarrativeBeat" )
							  .whenSignal( "AmbushStarted" )
							  .thenSetBlackboardFloat( "narrative.tension", 0.88f )
							  .thenTransitionPhase( EncounterPhaseId::Ambush )
							  .build();
		CHECK( trigRes.value()->addTrigger( rule ) != kInvalidIndex );
		trigRes.value()->prepareForExecution();
	}
	const auto mindHandle =
		engine.ai()
			->composeMind( engine.core().registry(), hero )
			.at( Pos3Meters( 0.0_m, 0.0_m, 1.7_m ), simd_float3{ 1.0f, 0.0f, 0.0f }, Vel3Mps::zero(), 1u )
			.withSight()
			.withHearing()
			.withSensoryCortex()
			.withPersonality( engine::ai::character::PersonalityArchetype::StoicVeteran, 42u )
			.finish();
	CHECK( mindHandle.valid() );
	CHECK( engine.ai()->fireTriggerEvent( "AmbushStarted", 1.0f ) );

	// --- Studio 6 (Character Motion & Bio): Groom & Hair with 4 Blender Guide Curves ---
	auto groomRes = engine.motionAndBio()->enableGroomAndHair();
	CHECK( static_cast<bool>( groomRes ) && groomRes.value() != nullptr );
	if ( groomRes ) {
		engine::rigging::groom::BlenderCurveGroomData groomData{};
		constexpr uint32_t kStrands = 4u;
		constexpr uint32_t kVertsPerStrand = 6u;
		groomData.curveOffsets.push_back( 0u );
		for ( uint32_t s = 0u; s < kStrands; ++s ) {
			const float ox = -0.06f + 0.04f * static_cast<float>( s );
			for ( uint32_t v = 0u; v < kVertsPerStrand; ++v ) {
				const float z = 1.72f - 0.045f * static_cast<float>( v );
				groomData.positionsM.push_back( simd_make_float3( ox, 0.0f, z ) );
			}
			groomData.curveOffsets.push_back( static_cast<uint32_t>( groomData.positionsM.size() ) );
			groomData.clumpIds.push_back( 0u );
		}
		std::string groomErr{};
		CHECK( groomRes.value()->ingestBlenderCurveGroom( groomData, &groomErr ) );
		CHECK( groomRes.value()->guideCount() == kStrands );
	}

	// --- Studio 3 (Audio): Generative Music Clock + Live Lip-Sync + Medium DSP ---
	auto genAudioRes = engine.audio()->enableGenerativeMusicAndLipSync();
	CHECK( static_cast<bool>( genAudioRes ) && engine.audio()->hasGenerativeMusicAndLipSync() );
	engine.audio()->setMixSnapshot( MixSnapshot::combatFocus() );
	{
		std::array<float, 256> outL{};
		std::array<float, 256> outR{};
		for ( int blk = 0; blk < 12; ++blk ) {
			const auto rep = engine.audio()->processRtBlock( outL.data(), outR.data(), 256u );
			CHECK( rep.framesRendered == 256u );
		}
		std::array<float, 512> dialoguePcm{};
		for ( size_t i = 0u; i < dialoguePcm.size(); ++i ) {
			const float t = static_cast<float>( i ) / 48000.0f;
			dialoguePcm[i] = 0.50f * std::sin( 2.0f * 3.14159265f * 320.0f * t ) +
							 0.20f * std::sin( 2.0f * 3.14159265f * 960.0f * t );
		}
		const auto lipSample = engine.audio()->analyzeDialogueBlock( dialoguePcm );
		CHECK( lipSample.active && lipSample.rmsEnergy > 0.10f );
	}
	CHECK( engine.audio()->listenerMediumKind() == engine::audio::frontier::AcousticMediumKind::Air );

	// --- Studio 8 (Cinema & Automation): Cinema Frontier Suite + LiveLink + Shot Recipe ---
	CHECK( static_cast<bool>( engine.cinema()->enableCinemaFrontierSuite() ) );
	CHECK( static_cast<bool>( engine.cinema()->enableLiveLink() ) );
	auto shotRes = engine.cinema()
					   ->composeShot()
					   .focusAt( 2.5_m )
					   .apertureTStop( 2.0f )
					   .focalLengthMm( 50.0f )
					   .withIntent( "storm dread" )
					   .withKeyToFillRatio( 6.0f )
					   .apply();
	CHECK( static_cast<bool>( shotRes ) );

	// --- Studio 9 (Production & Platform): Perfetto Diagnostics + Media/Thermal Governor ---
	CHECK( static_cast<bool>( engine.production()->enableDiagnostics() ) );
	CHECK( static_cast<bool>( engine.production()->enableMediaAndPlatform() ) );
	CHECK( engine.production()->recordDiagnosticBreadcrumb( "engine", "pre_step_frame" ) > 0ull );

	// --- Studio 10 (Frontier Render): Pre-warmed Offline RenderGraph Plan ---
	CHECK( engine.lastFrontierFramePlan() != nullptr );
	if ( const auto* plan = engine.lastFrontierFramePlan() ) {
		CHECK( plan->compileReport.executedPassCount > 0u );
	}

	// ========================================================================
	// Trigger Simultaneous Cross-Domain Events -> Execute ONE `stepFrame()`!
	// ========================================================================
	engine.physicalFieldBus()->beginFrame();

	CHECK( static_cast<bool>( engine.world()->setStormProfile( StormProfile::customForcing(
		Vel3Mps( 15.0f, 3.0f, 0.0f ), 284.15f, 0.90f, 99400.0f, 24.0f, 0.0f, 2.0f, 0.95f ) ) ) );

	auto strikeRes = engine.world()->triggerLightningStrike( Pos3Meters( 4.0_m, -2.0_m, 0.0_m ) );
	CHECK( static_cast<bool>( strikeRes ) );
	if ( strikeRes ) {
		CHECK( strikeRes.value().pushedPressureImpulseToBus );
	}

	auto detRes = engine.physics()->detonate(
		Pos3Meters( 2.0_m, 0.0_m, 1.0_m ), 2.5_kg, engine::combat::ballistics::kExplosiveTNT,
		engine::combat::ballistics::kCasingCylindricalShell, 1.5_kg, 12u );
	CHECK( static_cast<bool>( detRes ) );
	if ( detRes ) {
		CHECK( detRes.value().injectedIntoExplosionEngine );
		CHECK( detRes.value().injectedIntoBlastField );
		CHECK( detRes.value().triggeredAeroShockwave );
	}

	std::array<engine::cinematics::cinema_frontier::ActorStagePose, 1> stageActors{};
	stageActors[0].actorId = 1001u;
	stageActors[0].worldPos = simd_make_float3( 0.0f, 0.0f, 0.0f );
	stageActors[0].eyePos = simd_make_float3( 0.0f, 0.0f, 1.65f );
	stageActors[0].lookDir = simd_make_float3( 0.0f, -1.0f, 0.0f );
	stageActors[0].speakingWeight01 = 0.85f;
	stageActors[0].threatWeight01 = 0.75f;

	OrraFrameContext frameCtx{};
	frameCtx.worldInput.focusPosM = Pos3Meters( 0.0_m, 0.0_m, 1.7_m );
	frameCtx.aiCtx.sensoryEnv.ambientLightLux = 180.0f;
	frameCtx.aiCtx.maxThreads = 1u;
	frameCtx.groomWorldPosM = Pos3Meters( 0.0_m, 0.0_m, 1.7_m );
	frameCtx.listenerWorldPosM =
		Pos3Meters( 0.0_m, 0.0_m, 2.0_m ); // Submerged in Hydrology river (Z in [1.5, 4.0])!
	frameCtx.enableAutoMediumSync = true;
	frameCtx.cinemaInput.cameraPosM = Pos3Meters( 0.0_m, -3.5_m, 1.7_m );
	frameCtx.cinemaInput.subjectPosM = Pos3Meters( 0.0_m, 0.0_m, 1.65_m );
	frameCtx.cinemaInput.actors = stageActors;
	frameCtx.cinemaInput.requestedStrobeRateHz = 18.0f; // Must be clamped <= 3.0 Hz by WCAG/BT.1702 governor!
	frameCtx.cinemaInput.audioPeakSplDb = 112.0f;		// Must be clamped <= 98.0 dB SPL!
	frameCtx.replanFrontierFrame = true;

	const Seconds dt = engine.defaultFixedDt();
	const OrraFrameSummary sum = engine.stepFrame( dt, frameCtx );

	// --- Verify ALL 8 Phases Executed Coherently in ONE `stepFrame()` Call! ---
	// Phase 1: Core
	CHECK( sum.coreAdvance.simTimeNs > 0u );

	// Phase 2: World & Weather
	CHECK( sum.worldStepped );
	CHECK( sum.worldSummary.weatherCoreStepped );
	CHECK( sum.worldSummary.precipitationStepped );
	CHECK( sum.worldSummary.lightningStepped );
	CHECK( sum.worldSummary.hydrologyStepped );
	CHECK( sum.worldSummary.foliageStepped );
	CHECK( sum.worldSummary.planetaryStepped );

	// Phase 3: Physics (rigid body fell + detonation & decay stepped)
	CHECK( sum.physicsStepped );
	CHECK( engine.physics()->bodyPosition( rigidBodyRes.value() ).raw().z < 10.0f );

	// Phase 4: AI & Narrative Trigger -> Tension
	CHECK( sum.aiStepped );
	CHECK( sum.aiSummary.triggersStepped );
	CHECK( sum.aiSummary.firedTriggerActions >= 1u );
	CHECK( sum.narrativeTension >= 0.85f );

	// Phase 5: Character Motion & Bio + Live PhysicalFieldBus -> Groom Wind/Wetness
	CHECK( sum.motionAndBioStepped );
	CHECK( sum.motionAndBioReport.biomechanics.physiologyStepped );
	CHECK( sum.motionAndBioReport.fieldBusSampled );
	CHECK( sum.motionAndBioReport.groomStepped );
	CHECK( simd_length( sum.motionAndBioReport.sampledWindMps ) > 3.0f );
	CHECK( sum.motionAndBioReport.sampledWetness01 > 0.30f );

	// Phase 6: Audio Hydrology Submersion -> Auto Water Medium + Musical Clock
	CHECK( sum.listenerSubmerged );
	CHECK( engine.audio()->listenerMediumKind() == engine::audio::frontier::AcousticMediumKind::Water );
	CHECK( engine.audio()->isListenerMediumActive() );
	CHECK( sum.musicalBeatPhase >= 0.0f && sum.musicalBeatPhase < 1.0f );

	// Phase 7: Cinema & Automation + PhysicalFieldBus + AI Tension + Audio LipSync + WCAG Safety Governor
	CHECK( sum.cinemaEvaluated );
	CHECK( sum.cinemaOutput.fieldBusSampled );
	CHECK( sum.cinemaOutput.sampledWindSpeedMps > 3.0f );
	CHECK( sum.cinemaOutput.sampledRainRateMmHr > 10.0f );
	CHECK( sum.cinemaOutput.sampledBlastOverpressurePa > 1000.0f );
	CHECK( sum.cinemaOutput.effectiveSpeechRms01 > 0.10f );
	CHECK( sum.cinemaOutput.waveOpticsRan );
	CHECK( sum.cinemaOutput.autonomousDirectorRan );
	CHECK( sum.cinemaOutput.masterGafferRan );
	CHECK( sum.cinemaOutput.universalAutomationRan );
	CHECK( sum.cinemaOutput.safety.strobeRateClamped );
	CHECK( sum.cinemaOutput.resolvedStrobeRateHz <= 3.0001f );
	CHECK( sum.cinemaOutput.safety.audioSplClamped );
	CHECK( sum.cinemaOutput.safety.compliant );

	// Phase 8: Production/Perfetto Diagnostics + FrontierRender Frame Plan
	CHECK( sum.productionStepped );
	CHECK( sum.productionSummary.diagnosticsStepped );
	CHECK( sum.productionSummary.platformThermalStepped );
	CHECK( sum.productionSummary.perfettoEventsTotal > 0ull );
	CHECK( sum.productionSummary.flightRecorderBreadcrumbsTotal > 0ull );
	CHECK( sum.frontierRenderPlanned );
	CHECK( engine.lastFrontierFramePlan() != nullptr );
	if ( const auto* plan = engine.lastFrontierFramePlan() ) {
		CHECK( plan->compileReport.executedPassCount > 0u );
	}

	// Verify master Perfetto frame zone ("OrraEngine.StepFrame") was recorded in Chrome Trace JSON!
	auto diagSnapRes = engine.production()->exportDiagnosticsSnapshot();
	CHECK( static_cast<bool>( diagSnapRes ) );
	if ( diagSnapRes ) {
		CHECK( diagSnapRes.value().perfettoChromeTraceJson.find( "OrraEngine.StepFrame" ) !=
			   std::string::npos );
	}

	// Second step with listener ABOVE the river surface -> automatic Water -> Air medium restoration!
	frameCtx.listenerWorldPosM = Pos3Meters( 0.0_m, 0.0_m, 10.0_m );
	frameCtx.replanFrontierFrame = false;
	const OrraFrameSummary sumAir = engine.stepFrame( dt, frameCtx );
	CHECK( !sumAir.listenerSubmerged );
	CHECK( engine.audio()->listenerMediumKind() == engine::audio::frontier::AcousticMediumKind::Air );
	CHECK( sumAir.frontierRenderPlanned );

	std::cout << "[PASS] 3. End-to-end all-10-studios closed-loop 8-phase stepFrame() verified\n";
}

// ============================================================================
// 4. Zero Steady-State Allocations Across All 10 Studios in `stepFrame()`
// ============================================================================
void testSteadyStateZeroAllocFullStudioStepFrame() {
	using namespace engine::api;
	using namespace engine::units;

	OrraEngine engine;
	CHECK( static_cast<bool>( OrraEngine::builder().fullStudio().build( engine ) ) );
	CHECK( engine.activeStudioCount() == 10u );

	const Seconds dt = engine.defaultFixedDt();
	OrraFrameContext ctx{};
	ctx.aiCtx.sensoryEnv.ambientLightLux = 350.0f;

	// Warm-up 1 frame before zero-alloc probe
	const OrraFrameSummary warm = engine.stepFrame( dt, ctx );
	CHECK( warm.worldStepped && warm.physicsStepped && warm.aiStepped && warm.motionAndBioStepped &&
		   warm.cinemaEvaluated && warm.productionStepped && warm.frontierRenderPlanned );

	{
		ScopedZeroAllocProbe probe;
		for ( int i = 0; i < 10; ++i ) {
			ctx.aiCtx.sensoryEnv.simTimeSec += dt.raw();
			const OrraFrameSummary f = engine.stepFrame( dt, ctx );
			CHECK( f.worldStepped && f.physicsStepped && f.aiStepped && f.motionAndBioStepped &&
				   f.cinemaEvaluated && f.productionStepped && f.frontierRenderPlanned );
		}
		CHECK( probe.allocations() == 0u );
	}

	std::cout << "[PASS] 4. Zero steady-state heap allocations across all 10 studios in stepFrame()\n";
}

// ============================================================================
// 5. Clean RAII Shutdown & Rebuild Without Dangling `PhysicalFieldBus` Producers
// ============================================================================
void testCleanRaiiShutdownAndRebuildWithoutDanglingBusProducers() {
	using namespace engine::api;
	using namespace engine::core;
	using namespace engine::core::fields;

	// A. Rebuild live fullStudio() -> headless() -> fullStudio() cleanly with active producers
	{
		OrraEngine engine;
		CHECK( static_cast<bool>( OrraEngine::builder().fullStudio().build( engine ) ) );
		CHECK( static_cast<bool>( engine.world()->enableWeatherCore() ) );
		CHECK( static_cast<bool>( engine.world()->enableHydrology() ) );
		CHECK( static_cast<bool>( engine.world()->enablePlanetaryEcology() ) );
		CHECK( static_cast<bool>( engine.physics()->enableSurfaceLiquidField() ) );
		CHECK( static_cast<bool>( engine.physics()->enableCompressibleBlastField() ) );
		CHECK( static_cast<bool>( engine.physics()->enableAeroVortexField() ) );
		CHECK( static_cast<bool>( engine.physics()->enableExplosionsAndFragmentation() ) );

		auto* bus = engine.physicalFieldBus();
		CHECK( bus != nullptr );
		if ( bus != nullptr ) {
			CHECK( bus->anyProducerAttached() );
			CHECK( bus->velocityPressure().producerCount() >= 4u );
			CHECK( bus->thermalPhase().producerCount() >= 2u );
			CHECK( bus->surfaceLiquid().producerCount() >= 2u );
		}

		// Rebuild to headless -> must cleanly detach & destroy all studios BEFORE bus reset!
		CHECK( static_cast<bool>( OrraEngine::builder().headless().build( engine ) ) );
		CHECK( engine.activeStudioCount() == 1u );
		CHECK( !engine.hasPhysicalFieldBus() );

		// Rebuild back to fullStudio -> fresh PhysicalFieldBus wired cleanly
		CHECK( static_cast<bool>( OrraEngine::builder().fullStudio().build( engine ) ) );
		CHECK( engine.activeStudioCount() == 10u );
		CHECK( engine.hasPhysicalFieldBus() );
		CHECK( engine.world()->physicalFieldBus() == engine.physicalFieldBus() );
		CHECK( engine.physics()->physicalFieldBus() == engine.physicalFieldBus() );
		CHECK( engine.cinema()->physicalFieldBus() == engine.physicalFieldBus() );
	}

	// B. External PhysicalFieldBus outlives OrraEngine -> destructor MUST leave strictly 0 dangling producers!
	{
		ConfigRegistry reg;
		auto busCfgRes = loadConfig<PhysicalFieldBusConfig>( reg );
		CHECK( static_cast<bool>( busCfgRes ) );
		if ( !busCfgRes ) {
			return;
		}
		PhysicalFieldBus externalBus;
		externalBus.initialize( busCfgRes.value() );
		CHECK( !externalBus.anyProducerAttached() );

		{
			OrraEngine engine;
			CHECK( static_cast<bool>(
				OrraEngine::builder().fullStudio().withAutoWireSharedBuses( false ).build( engine ) ) );
			CHECK( static_cast<bool>( engine.world()->enableWeatherCore() ) );
			CHECK( static_cast<bool>( engine.world()->enableHydrology() ) );
			CHECK( static_cast<bool>( engine.physics()->enableSurfaceLiquidField() ) );
			CHECK( static_cast<bool>( engine.physics()->enableCompressibleBlastField() ) );
			CHECK( static_cast<bool>( engine.physics()->enableExplosionsAndFragmentation() ) );

			engine.world()->bindPhysicalFieldBus( &externalBus );
			engine.physics()->bindPhysicalFieldBus( &externalBus );
			engine.motionAndBio()->bindPhysicalFieldBus( &externalBus );
			engine.cinema()->bindBuses( &externalBus, &engine.core().events() );

			CHECK( externalBus.anyProducerAttached() );
			CHECK( externalBus.velocityPressure().producerCount() >= 3u );
			CHECK( externalBus.thermalPhase().producerCount() >= 1u );
			CHECK( externalBus.surfaceLiquid().producerCount() >= 2u );
		}

		// After ~OrraEngine(), externalBus MUST have strictly 0 attached producers!
		CHECK( !externalBus.anyProducerAttached() );
		CHECK( externalBus.velocityPressure().producerCount() == 0u );
		CHECK( externalBus.thermalPhase().producerCount() == 0u );
		CHECK( externalBus.surfaceLiquid().producerCount() == 0u );
	}

	std::cout << "[PASS] 5. Clean RAII shutdown & rebuild with 0 dangling PhysicalFieldBus producers\n";
}

} // namespace

int main() {
	@autoreleasepool {
		testOrraEngineConfigDefaultsOverridesAndNegatives();
		testAllFiveErgonomicBuilderProfilesAndLazyAutoWiring();
		testEndToEndAll10StudiosClosedLoopStepFrame();
		testSteadyStateZeroAllocFullStudioStepFrame();
		testCleanRaiiShutdownAndRebuildWithoutDanglingBusProducers();
	}

	if ( gFailures != 0 ) {
		std::cerr << "\n=== OrraEngineFullIntegrationTest FAILED (" << gFailures << " failure(s)) ===\n";
		return 1;
	}
	std::cout << "\n=== OrraEngineFullIntegrationTest ALL PASSED (0 failures) ===\n";
	return 0;
}
