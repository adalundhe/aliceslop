#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/AI/HTN/Trace.hpp"
#include "Engine/AI/HTN/WorldState.hpp"
#include "Engine/AI/HtnRelationRegistry.hpp"
#include "Engine/API/AudioStudio.hpp"
#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/API/VisualsAndMaterialsStudio.hpp"
#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Physics/Collision/GjkEpa.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Engine/Physics/IK/TerrainIK.hpp"
#include "Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp"
#include "Engine/Physics/Rigid/Joints.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"
#include "Engine/World/Clouds/NubisClouds.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"
#include "Engine/World/GI/VoxelIrradiance.hpp"
#include "Engine/World/Placement/ProceduralPlacement.hpp"
#include "Engine/World/Terrain/TerrainClipmap.hpp"

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <string>
#include <type_traits>
#include <vector>

// ============================================================================
// Scoped Global Allocation Counter (Proves Strictly 0 RT Heap Allocations!)
// ============================================================================
namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0u, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }
	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	void* p = std::malloc( sz == 0u ? 1u : sz );
	if ( !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	void* p = nullptr;
	const std::size_t align = std::max<std::size_t>( static_cast<std::size_t>( al ), sizeof( void* ) );
	const std::size_t bytes = ( sz == 0u ) ? align : sz;
	if ( posix_memalign( &p, align, bytes ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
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
		if ( std::fabs( _a - _b ) > _e ) {                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

// ============================================================================
// 1. Units.hpp: Zero-Cost Compile-Time Physical Unit Safety Proofs
// ============================================================================
void testUnits() {
	using namespace engine::units;
	using namespace engine::units::literals;

	// Zero-overhead sizeof == 4 and trivial copyability
	static_assert( sizeof( Meters ) == 4u );
	static_assert( sizeof( Centimeters ) == 4u );
	static_assert( sizeof( Millimeters ) == 4u );
	static_assert( sizeof( Kilometers ) == 4u );
	static_assert( sizeof( Degrees ) == 4u );
	static_assert( sizeof( Radians ) == 4u );
	static_assert( sizeof( Seconds ) == 4u );
	static_assert( sizeof( Milliseconds ) == 4u );
	static_assert( sizeof( engine::units::Microseconds ) == 4u );
	static_assert( sizeof( Hertz ) == 4u );
	static_assert( sizeof( Kilograms ) == 4u );
	static_assert( sizeof( Newtons ) == 4u );
	static_assert( sizeof( NewtonMeters ) == 4u );
	static_assert( sizeof( Joules ) == 4u );
	static_assert( sizeof( MetersPerSecond ) == 4u );
	static_assert( sizeof( CentimetersPerSecond ) == 4u );
	static_assert( sizeof( Pascals ) == 4u );
	static_assert( sizeof( Kelvin ) == 4u );
	static_assert( sizeof( Lux ) == 4u );
	static_assert( sizeof( Candelas ) == 4u );
	static_assert( sizeof( Lumens ) == 4u );
	static_assert( sizeof( Nits ) == 4u );
	static_assert( sizeof( Ev100 ) == 4u );
	static_assert( sizeof( Decibels ) == 4u );
	static_assert( sizeof( LinearGain ) == 4u );

	// Type safety: prevents silent raw-float and cross-unit mixups!
	static_assert( !std::is_convertible_v<Meters, Centimeters> );
	static_assert( !std::is_convertible_v<Centimeters, Meters> );
	static_assert( !std::is_convertible_v<Meters, float> );
	static_assert( !std::is_convertible_v<float, Meters> );
	static_assert( !std::is_convertible_v<Degrees, Radians> );
	static_assert( !std::is_convertible_v<Pos3Meters, Pos3Cm> );
	static_assert( !std::is_convertible_v<Pos3Cm, Pos3Meters> );
	static_assert( !std::is_convertible_v<Decibels, LinearGain> );

	// Compile-time constexpr conversions & comparisons
	static_assert( 12.5_m == 1250_cm );
	static_assert( 180_cm == 1.8_m );
	static_assert( 50_mm == 5_cm );
	static_assert( 1.5_km == 1500_m );
	static_assert( 180_deg == pi_rad );
	static_assert( ( 45_deg ).toRadians().approxEqual( Radians( kPi * 0.25f ), 1e-6f ) );
	static_assert( ( 120_Hz ).dt().toMilliseconds().approxEqual( 8.333333_ms, 1e-4f ) );
	static_assert( ( 16.67_ms ).toSeconds().approxEqual( 0.01667_s, 1e-6f ) );
	static_assert( ( 10_m / 2_s ) == 5_mps );
	static_assert( ( 5_mps ) == 500_cmps );
	static_assert( ( 230_N * 2_m ) == 460_J );
	static_assert( ( 5600_K ).celsius() > 5326.0f );

	// GravityVector signed vs positive magnitude
	constexpr GravityVector g = GravityVector::earthStandard();
	static_assert( g.signedCmPerSec2() == -980.665f );
	static_assert( g.signedMps2() == -9.80665f );
	static_assert( g.positiveMagnitudeMps2() == 9.80665f );
	static_assert( g.positiveMagnitudeCmPerSec2() == 980.665f );
	static_assert( g.vectorMps2().z == -9.80665f );
	static_assert( g.vectorCmPerSec2().z == -980.665f );

	// 3D Pos3Meters <-> Pos3Cm exact round-trip
	constexpr Pos3Meters pM( 12.5_m, 1.8_m, 0.5_m );
	constexpr Pos3Cm pCm = pM.toCm();
	static_assert( pCm.x() == 1250_cm );
	static_assert( pCm.y() == 180_cm );
	static_assert( pCm.z() == 50_cm );
	static_assert( pCm.toMeters() == pM );

	// Strong ordering & runtime audio/mechanics conversions
	static_assert( strongCompare( 1.0_m, 2.0_m ) == std::strong_ordering::less );
	static_assert( strongCompare( 2.0_m, 2.0_m ) == std::strong_ordering::equal );
	CHECK_NEAR( ( -6_dB ).toLinearGain().raw(), 0.5011872f, 1e-4 );
	CHECK_NEAR( ( -6_dB ).toLinearGain().toDecibels().raw(), -6.0f, 1e-4 );
	CHECK_NEAR( ( 85_kg ).weightOnEarth().raw(), 85.0 * 9.80665, 1e-3 );
	CHECK_NEAR( ( 1000_lx ).raw(), 1000.0f, 1e-5 );
	CHECK_NEAR( ( 42_J ).raw(), 42.0f, 1e-5 );
	CHECK_NEAR( ( 405_deg ).wrap360().raw(), 45.0f, 1e-4 );
	CHECK_NEAR( ( 270_deg ).wrap180().raw(), -90.0f, 1e-4 );

	// Half-open [lo, hi) wrap edge cases & large-magnitude finite inputs (no int64_t UB)
	const float tinyNegWrap = engine::units::detail::wrapRangeConstexpr( -1.0e-9f, 0.0f, 360.0f );
	CHECK( tinyNegWrap >= 0.0f && tinyNegWrap < 360.0f );
	const float hugeWrap = engine::units::detail::wrapRangeConstexpr( 1.0e25f, 0.0f, 360.0f );
	CHECK( std::isfinite( hugeWrap ) && hugeWrap >= 0.0f && hugeWrap < 360.0f );
	CHECK( Seconds( std::numeric_limits<float>::quiet_NaN() ).toNanoseconds() == 0ull );
	CHECK( Seconds( -5.0f ).toNanoseconds() == 0ull );
	CHECK( Seconds( std::numeric_limits<float>::infinity() ).toNanoseconds() ==
		   std::numeric_limits<uint64_t>::max() );

	std::cout << "[PASS] 1. Units.hpp zero-cost constexpr & type-safety proofs\n";
}

// ============================================================================
// 2. ConfigBootstrap.hpp: Universal 1-Liner Across Legacy + Modern + Frontier
// ============================================================================
void testConfigBootstrap() {
	engine::core::ConfigRegistry reg;

	// Legacy configs that lacked T::loadDefaultConfig(registry)
	CHECK( static_cast<bool>( engine::core::loadConfig<engine::physics::rigid::ParallelSolverConfig>( reg ) ) );
	CHECK( static_cast<bool>( engine::core::loadConfig<engine::physics::rigid::JointsConfig>( reg ) ) );
	CHECK( static_cast<bool>( engine::core::loadConfig<engine::physics::collision::Qbvh4Config>( reg ) ) );
	CHECK( static_cast<bool>( engine::core::loadConfig<engine::physics::collision::GjkEpaConfig>( reg ) ) );
	CHECK( static_cast<bool>(
		engine::core::loadConfig<engine::physics::ragdoll::ArticulatedRagdollConfig>( reg ) ) );
	CHECK( static_cast<bool>( engine::core::loadConfig<engine::physics::ik::TerrainIkConfig>( reg ) ) );
	CHECK( static_cast<bool>( engine::core::loadConfig<engine::world::gi::VoxelIrradianceConfig>( reg ) ) );
	CHECK( static_cast<bool>( engine::core::loadConfig<engine::world::terrain::TerrainClipmapConfig>( reg ) ) );
	CHECK( static_cast<bool>( engine::core::loadConfig<engine::world::clouds::NubisCloudConfig>( reg ) ) );
	CHECK( static_cast<bool>(
		engine::core::loadConfig<engine::world::destruction::DestructionSystemConfig>( reg ) ) );
	CHECK( static_cast<bool>(
		engine::core::loadConfig<engine::world::placement::ProceduralPlacementConfig>( reg ) ) );
	CHECK( static_cast<bool>( engine::core::loadConfig<engine::animation::AnimationRuntimeConfig>( reg ) ) );
	CHECK( static_cast<bool>( engine::core::loadConfig<engine::ai::htn::WorldStateConfig>( reg ) ) );
	CHECK( static_cast<bool>( engine::core::loadConfig<engine::ai::htn::TraceConfig>( reg ) ) );
	CHECK( static_cast<bool>( engine::core::loadConfig<engine::combat::DamageModelConfig>( reg ) ) );

	// Modern & Frontier configs (delegating automatically via C++20 requires to T::loadDefaultConfig)
	CHECK( static_cast<bool>( engine::core::loadConfig<engine::core::AllCoreRuntimeConfig>( reg ) ) );
	CHECK( static_cast<bool>(
		engine::core::loadConfig<engine::render::visuals::HybridReflectionsConfig>( reg ) ) );
	CHECK( static_cast<bool>(
		engine::core::loadConfig<engine::audio::frontier::HardwareRtAcousticsConfig>( reg ) ) );
	CHECK( static_cast<bool>(
		engine::core::loadConfig<engine::audio::frontier::PartitionedConvolutionAndVocalSynthConfig>( reg ) ) );
	CHECK( static_cast<bool>(
		engine::core::loadConfig<engine::persistence::frontier::AtomicSaveJournalConfig>( reg ) ) );
	CHECK( static_cast<bool>(
		engine::core::loadConfig<engine::network::frontier::EncryptedDeltaReplicationConfig>( reg ) ) );
	CHECK( static_cast<bool>(
		engine::core::loadConfig<engine::graph::frontier::NodeGraphDebuggerAndGpuBackendConfig>( reg ) ) );

	// Our 3 new API Studio mirrored configs
	auto coreStudioCfg = engine::core::loadConfig<engine::api::CoreAndStreamingStudioConfig>( reg );
	auto audioStudioCfg = engine::core::loadConfig<engine::api::AudioStudioConfig>( reg );
	auto visualsStudioCfg = engine::core::loadConfig<engine::api::VisualsAndMaterialsStudioConfig>( reg );
	CHECK( static_cast<bool>( coreStudioCfg ) );
	CHECK( static_cast<bool>( audioStudioCfg ) );
	CHECK( static_cast<bool>( visualsStudioCfg ) );
	if ( coreStudioCfg ) {
		CHECK( coreStudioCfg.value().defaultEntityReserve == 1024u );
	}
	if ( audioStudioCfg ) {
		CHECK( audioStudioCfg.value().sampleRateHz == 48000u );
	}
	if ( visualsStudioCfg ) {
		CHECK( visualsStudioCfg.value().defaultToneMapper == engine::api::ToneMapperKind::AgX );
	}

	// Programmatic override using type-safe module path traits
	engine::core::setEngineOverrideJsonFor<engine::world::clouds::NubisCloudConfig>( reg,
																					 R"({"coverage": 0.77})" );
	auto reloadedClouds = engine::core::loadConfig<engine::world::clouds::NubisCloudConfig>( reg );
	CHECK( static_cast<bool>( reloadedClouds ) );
	if ( reloadedClouds ) {
		CHECK_NEAR( reloadedClouds.value().coverage, 0.77f, 1e-5 );
	}

	// Negative controls on new mirrored studio configs (unknown key, wrong schema_version, range violation)
	{
		engine::core::ConfigRegistry negReg;
		auto badSchema =
			negReg.loadFromMemory<engine::api::AudioStudioConfig>( "neg/schema", R"({"schema_version": 99})" );
		CHECK( !static_cast<bool>( badSchema ) );
		CHECK( badSchema.error().code == engine::core::ConfigErrorCode::SchemaVersionMismatch );

		negReg.setEngineOverrideJson( "API/VisualsAndMaterialsStudio", R"({"nonexistent_key": true})" );
		auto badUnknown = engine::core::loadConfig<engine::api::VisualsAndMaterialsStudioConfig>( negReg );
		CHECK( !static_cast<bool>( badUnknown ) );
		CHECK( badUnknown.error().code == engine::core::ConfigErrorCode::UnknownKey );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/CoreAndStreamingStudio", R"({"default_entity_reserve": 0})" );
		auto badRange = engine::core::loadConfig<engine::api::CoreAndStreamingStudioConfig>( negReg );
		CHECK( !static_cast<bool>( badRange ) );
		CHECK( badRange.error().code == engine::core::ConfigErrorCode::RangeViolation );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/AudioStudio", R"({"sample_rate_hz": NaN})" );
		auto badNan = engine::core::loadConfig<engine::api::AudioStudioConfig>( negReg );
		CHECK( !static_cast<bool>( badNan ) );
		CHECK( badNan.error().code == engine::core::ConfigErrorCode::ParseError );
	}

	std::cout << "[PASS] 2. ConfigBootstrap.hpp legacy + modern + frontier + negative controls\n";
}

// ============================================================================
// 3. HtnRelationRegistry.hpp: Zero Relation-ID Overlap Across All 6 AI Systems
// ============================================================================
void testHtnRelationRegistry() {
	using namespace engine::ai;

	// Verify canonical range boundaries & ownership lookup
	CHECK( HtnRelationRegistry::ownerOf( 12u ) == "Perception" );
	CHECK( HtnRelationRegistry::ownerOf( 21u ) == "Squad" );
	CHECK( HtnRelationRegistry::ownerOf( 30u ) == "Utility" );
	CHECK( HtnRelationRegistry::ownerOf( 42u ) == "Affordances" );
	CHECK( HtnRelationRegistry::ownerOf( 52u ) == "Social" );
	CHECK( HtnRelationRegistry::ownerOf( 63u ) == "SensoryCortex" );
	CHECK( HtnRelationRegistry::ownerOf( 75u ) == "Character" );
	CHECK( HtnRelationRegistry::ownerOf( 95u ) == "Choreography" );
	CHECK( HtnRelationRegistry::ownerOf( 256u ) == "GameCustom" );

	// Custom relation allocator starts strictly at 256+
	HtnCustomRelationAllocator customAlloc;
	auto c0 = customAlloc.allocate();
	auto c1 = customAlloc.allocate();
	CHECK( c0.has_value() && *c0 == 256u );
	CHECK( c1.has_value() && *c1 == 257u );

	// Populate ALL 6 AI systems into ONE shared UnifiedHtnWorldState (512 relations)
	const auto rels = makeUnifiedHtnRelationSet();
	UnifiedHtnWorldState unifiedWs;

	// 1) Perception (10..13)
	CHECK( unifiedWs.assertFact( rels.perception.seesTarget, 2u, 1u, 99u ) );
	CHECK( unifiedWs.assertFact( rels.perception.alertState, 2u, 1u, 2u ) );
	// 2) Squad (20..22)
	CHECK( unifiedWs.assertFact( rels.squad.hasRole, 2u, 1u, 1u ) );
	CHECK( unifiedWs.assertFact( rels.squad.hasAttackToken, 2u, 1u, 1u ) );
	// 3) Utility (30)
	CHECK( unifiedWs.assertFact( rels.utility.activeGoal, 3u, 1u, 7u, 850u ) );
	// 4) Affordances (40..43)
	CHECK( unifiedWs.assertFact( rels.affordances.bestAffordance, 4u, 1u, 11u, 3u, 910u ) );
	// 5) Social (50..53 — previously collided with Utility 30!)
	CHECK( unifiedWs.assertFact( rels.social.moraleState, 2u, 1u, 4u ) );
	CHECK( unifiedWs.assertFact( rels.social.knownRumor, 2u, 1u, 17u ) );
	// 6) SensoryCortex (60..64 — previously collided with Squad 20..24!)
	CHECK( unifiedWs.assertFact( rels.cortex.perceivesSource, 4u, 1u, 99u, 3u, 920u ) );
	CHECK( unifiedWs.assertFact( rels.cortex.avoidsChemical, 2u, 1u, 42u ) );
	// 7) Game custom (256+)
	CHECK( unifiedWs.assertFact( *c0, 2u, 1u, 777u ) );

	// Retracting Social/Cortex facts must NEVER disturb Utility or Squad!
	CHECK( unifiedWs.retractMatching( rels.social.moraleState, 2u ) == 1u );
	CHECK( unifiedWs.retractMatching( rels.cortex.perceivesSource, 4u ) == 1u );
	CHECK( unifiedWs.containsExact<3u>( rels.utility.activeGoal, 1u, 7u, 850u ) );
	CHECK( unifiedWs.containsExact<2u>( rels.squad.hasRole, 1u, 1u ) );
	CHECK( unifiedWs.containsExact<2u>( rels.squad.hasAttackToken, 1u, 1u ) );
	CHECK( unifiedWs.containsExact<2u>( rels.perception.seesTarget, 1u, 99u ) );
	CHECK( unifiedWs.containsExact<2u>( rels.cortex.avoidsChemical, 1u, 42u ) );
	CHECK( unifiedWs.containsExact<2u>( *c0, 1u, 777u ) );

	// Also prove Compact-64 layout populates default 64-relation htn::WorldState across all 6 systems!
	const auto compact = makeCompact64HtnRelationSet();
	htn::WorldState defaultWs;
	CHECK( defaultWs.assertFact( compact.perception.seesTarget, 2u, 1u, 2u ) );
	CHECK( defaultWs.assertFact( compact.squad.hasRole, 2u, 1u, 3u ) );
	CHECK( defaultWs.assertFact( compact.utility.activeGoal, 3u, 1u, 5u, 900u ) );
	CHECK( defaultWs.assertFact( compact.affordances.bestAffordance, 4u, 1u, 8u, 1u, 800u ) );
	CHECK( defaultWs.assertFact( compact.social.moraleState, 2u, 1u, 2u ) );
	CHECK( defaultWs.assertFact( compact.cortex.perceivesSource, 4u, 1u, 2u, 1u, 950u ) );
	CHECK( defaultWs.assertFact( compact.cortex.avoidsChemical, 2u, 1u, 19u ) );
	CHECK( defaultWs.count( compact.squad.hasRole ) == 1u );
	CHECK( defaultWs.count( compact.utility.activeGoal ) == 1u );
	CHECK( defaultWs.count( compact.social.moraleState ) == 1u );
	CHECK( defaultWs.count( compact.cortex.avoidsChemical ) == 1u );

	std::cout << "[PASS] 3. HtnRelationRegistry.hpp zero-overlap 6-system WorldState proofs\n";
}

// ============================================================================
// 4. CoreAndStreamingStudio End-to-End Fluent Workflow
// ============================================================================
void testCoreAndStreamingStudio() {
	using namespace engine::units;
	using namespace engine::units::literals;

	engine::api::CoreStudio studio;
	auto initRes = studio.initialize();
	CHECK( static_cast<bool>( initRes ) );
	if ( !initRes ) {
		std::cerr << "CoreStudio init error: " << initRes.error().format() << "\n";
		return;
	}

	// Apply stacked curated presets (Performance -> LookDev)
	auto stackRes =
		studio.applyPresetStack( { "Performance/M5Max_4K60_Ultra", "LookDev/GoldenHour_Cinema_Vision3" } );
	CHECK( static_cast<bool>( stackRes ) );
	if ( stackRes ) {
		CHECK( stackRes.value() == 2u );
	}
	CHECK( studio.activePresets().size() == 2u );

	// Negative control: unknown preset fails loudly & preserves active preset stack!
	auto badPreset = studio.applyPreset( "LookDev/DoesNotExist_Preset" );
	CHECK( !static_cast<bool>( badPreset ) );
	CHECK( studio.activePresets().size() == 2u );

	// Reset presets cleanly before subsequent tests
	studio.resetPresets();
	CHECK( studio.activePresets().empty() );

	// Spawn composed entities with unit-safe Pos3Meters & Vel3Mps
	struct HealthTag {
		float hp = 100.0f;
	};
	const auto e1 = studio.spawnEntity()
						.named( 42u )
						.at( Pos3Meters( 12.5_m, -3.0_m, 1.8_m ) )
						.withVelocity( Vel3Mps( 4.0_mps, 0.0_mps, 0.0_mps ) )
						.with( HealthTag{ 95.0f } )
						.finish();
	CHECK( studio.registry().alive( e1 ) );
	CHECK( studio.registry().resolve( 42u ) == e1 );
	const auto* tf = studio.registry().get<engine::api::WorldTransformComponent>( e1 );
	const auto* vel = studio.registry().get<engine::api::WorldVelocityComponent>( e1 );
	const auto* hp = studio.registry().get<HealthTag>( e1 );
	CHECK( tf != nullptr && vel != nullptr && hp != nullptr );
	if ( tf && vel && hp ) {
		CHECK_NEAR( tf->positionCm().x().raw(), 1250.0f, 1e-3 );
		CHECK_NEAR( tf->positionCm().y().raw(), -300.0f, 1e-3 );
		CHECK_NEAR( tf->positionCm().z().raw(), 180.0f, 1e-3 );
		CHECK_NEAR( vel->linearCmPerSec().raw().x, 400.0f, 1e-3 );
		CHECK_NEAR( hp->hp, 95.0f, 1e-5 );
	}

	// Exercise SystemScheduler + EventBus publishEvent + AllCoreTeam + RelocatableHeap + Frame Arena
	{
		engine::api::CoreStudio uninitStudio;
		CHECK( !uninitStudio.publishEvent( engine::events::FootstepContactEvent{} ) );
		CHECK( uninitStudio.worldDeltaStore() == nullptr );
		CHECK( uninitStudio.replayRecorder() == nullptr );
	}
	{
		auto evCursor = studio.events().subscribe<engine::events::FootstepContactEvent>();
		engine::events::FootstepContactEvent stepEv{};
		stepEv.loadN = 64.0f;
		CHECK( studio.publishEvent( stepEv ) );
		const auto drained = studio.events().drain( evCursor );
		CHECK( drained.size() == 1u && std::fabs( drained[0].payload.loadN - 64.0f ) < 1e-4f );
	}
	auto frameSummary = studio.stepFrame( ( 16.6667_ms ).toSeconds() );
	CHECK( frameSummary.simTimeNs > 0u );
	CHECK( studio.worldDeltaStore() != nullptr );
	CHECK( studio.replayRecorder() != nullptr );

	// Disabled deltaStore / replayRecorder return nullptr safely (no null dereference UB)
	{
		engine::core::ConfigRegistry disabledReg;
		disabledReg.setEngineOverrideJson(
			"API/CoreAndStreamingStudio", R"({"enable_delta_store": false, "enable_replay_recorder": false})" );
		engine::api::CoreStudio disabledStudio;
		CHECK( static_cast<bool>( disabledStudio.initialize( disabledReg ) ) );
		CHECK( disabledStudio.worldDeltaStore() == nullptr );
		CHECK( disabledStudio.replayRecorder() == nullptr );
	}

	std::array<uint32_t, 64> parOut{};
	studio.parallelFor( parOut.size(), [&]( size_t i ) { parOut[i] = uint32_t( i * i ); } );
	CHECK( parOut[63] == 63u * 63u );

	auto hBlock = studio.heap().allocate( 4096u, 64u );
	CHECK( static_cast<bool>( hBlock ) );
	studio.heap().free( hBlock );

	float* scratch = studio.allocFrameScratch<float>( 128u );
	CHECK( scratch != nullptr );
	studio.resetFrameArena();

	// Exercise Frontier Persistence (AtomicSaveJournal + tamper negative control)
	const std::array<uint8_t, 32> key32 = { 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u, 0x88u };
	CHECK( static_cast<bool>( studio.initSaveJournal( "/tmp/orrametal_api_ergonomics_saves", key32 ) ) );
	const std::array<uint8_t, 16> savePayload = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
	auto sealed = studio.sealSaveEnvelope( savePayload );
	CHECK( static_cast<bool>( sealed ) );
	if ( sealed ) {
		auto verified = studio.verifySaveEnvelope( sealed.value() );
		CHECK( static_cast<bool>( verified ) );
		// Negative control: flip 1 bit in payload -> verifySaveEnvelope rejects tampering!
		auto tampered = sealed.value();
		tampered.back() ^= 0x01u;
		CHECK( !static_cast<bool>( studio.verifySaveEnvelope( tampered ) ) );
	}

	// Exercise Frontier Network & NodeGraph Debugger
	const std::array<uint8_t, 4> salt4 = { 0xA1u, 0xB2u, 0xC3u, 0xD4u };
	CHECK( static_cast<bool>( studio.initNetworkSession( key32, salt4 ) ) );
	CHECK( studio.isNetworkSessionReady() );
	studio.attachGraphDebugger();
	CHECK( studio.graphDebugger().isAttached() );
	studio.detachGraphDebugger();

	// Exercise Metal ResourceStreamEngine when a GPU device is present
	@autoreleasepool {
		id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
		if ( dev != nil ) {
			CHECK( static_cast<bool>( studio.initializeStreaming( dev, nil ) ) );
			auto tickRes = studio.tickStreaming( Pos3Meters( 12.5_m, -3.0_m, 1.8_m ),
												 Vel3Mps( 2.0_mps, 0.0_mps, 0.0_mps ) );
			CHECK( static_cast<bool>( tickRes ) );
		}
	}

	std::cout << "[PASS] 4. CoreAndStreamingStudio fluent presets, ECS, scheduler, persistence & streaming\n";
}

// ============================================================================
// 5. AudioStudio End-to-End Fluent Workflow + Strictly 0-Alloc RT Proof
// ============================================================================
void testAudioStudio() {
	using namespace engine::units;
	using namespace engine::units::literals;

	engine::core::ConfigRegistry reg;
	engine::api::AudioStudio audio;
	auto initRes = audio.initialize( reg );
	CHECK( static_cast<bool>( initRes ) );
	if ( !initRes ) {
		std::cerr << "AudioStudio init error: " << initRes.error().format() << "\n";
		return;
	}

	CHECK( static_cast<bool>( audio.setListener( Pos3Meters( 0.0_m, 0.0_m, 1.7_m ),
												 simd_float3{ 1.0f, 0.0f, 0.0f },
												 simd_float3{ 0.0f, 0.0f, 1.0f } ) ) );

	// Load compact exponential decay room impulse response for PartitionedConvolutionEngine
	std::vector<float> ir( 256u, 0.0f );
	ir[0] = 1.0f;
	for ( size_t i = 1u; i < ir.size(); ++i ) {
		ir[i] = 0.25f * std::exp( -float( i ) / 48.0f );
	}
	audio.loadRoomImpulseResponse( ir, true );

	// Trigger physical modal impact (42 J) + biomechanical exertion breath + mix snapshot
	auto impactRes =
		audio.playImpact( Pos3Meters( 2.5_m, 0.8_m, 0.2_m ), engine::materials::StockWhin, 42.0_J );
	CHECK( static_cast<bool>( impactRes ) );

	const uint32_t vocalId = audio.triggerExertionBreath( 0u, 0.82f, 0.30f, 0.25f );
	CHECK( vocalId != 0u );
	const uint32_t updatedId = audio.triggerExertionBreath( vocalId, 0.90f, 0.40f, 0.65f );
	CHECK( updatedId == vocalId );

	audio.setMixSnapshot( engine::api::MixSnapshot::combatFocus() );

	std::array<float, 256> outL{};
	std::array<float, 256> outR{};
	float maxPeak = 0.0f;
	bool allFinite = true;

	{
		ScopedZeroAllocProbe zeroAlloc;
		for ( int block = 0; block < 16; ++block ) {
			auto rep = audio.processRtBlock( outL.data(), outR.data(), 256u );
			CHECK( rep.framesRendered == 256u );
			maxPeak = std::max( maxPeak, rep.peakAbsSample );
			for ( uint32_t i = 0u; i < 256u; ++i ) {
				if ( !std::isfinite( outL[i] ) || !std::isfinite( outR[i] ) ) {
					allFinite = false;
				}
			}
		}
		CHECK( zeroAlloc.allocations() == 0u );
	}

	CHECK( allFinite );
	CHECK( maxPeak > 1.0e-4f );
	CHECK( maxPeak <= 1.001f );

	// Oversized CoreAudio callbacks beyond maxBlockFrames() MUST chunk losslessly (0 RT allocs, no truncation dropout)
	{
		const uint32_t maxF = audio.maxBlockFrames();
		const uint32_t overFrames = maxF + 64u;
		std::vector<float> bigL( overFrames, 77.0f );
		std::vector<float> bigR( overFrames, -77.0f );
		ScopedZeroAllocProbe zeroAllocTail;
		const auto tailRep = audio.processRtBlock( bigL.data(), bigR.data(), overFrames );
		CHECK( zeroAllocTail.allocations() == 0u );
		CHECK( tailRep.framesRendered == overFrames );
		for ( uint32_t i = maxF; i < overFrames; ++i ) {
			CHECK( std::isfinite( bigL[i] ) && std::isfinite( bigR[i] ) );
			CHECK( std::fabs( bigL[i] ) <= 1.001f && std::fabs( bigR[i] ) <= 1.001f );
		}
	}

	// bindDspGraph / unbindDspGraph executes bound compiled DSP graph into dedicated scratch buffers
	{
		engine::core::ConfigRegistry dspReg;
		dspReg.setEngineOverrideJson(
			"API/AudioStudio",
			R"({"enable_dynamic_mix": false, "enable_vocal_synth": false, "enable_procedural_foley": false, "enable_music_director": false})" );
		engine::api::AudioStudio dspStudio;
		CHECK( static_cast<bool>( dspStudio.initialize( dspReg ) ) );
		engine::audio::AudioDspGraphBuilder builder;
		builder.setMonoOutput( builder.oscillator( engine::audio::OscWaveform::Sine, 440.0f, 0.25f ) );
		auto compiled = builder.compile();
		CHECK( static_cast<bool>( compiled ) );
		if ( compiled ) {
			std::array<float, 64> dl{};
			std::array<float, 64> dr{};
			const auto beforeBind = dspStudio.processRtBlock( dl.data(), dr.data(), 64u );
			dspStudio.bindDspGraph( compiled.value() );
			CHECK( dspStudio.isDspGraphBound() );
			const auto afterBind = dspStudio.processRtBlock( dl.data(), dr.data(), 64u );
			CHECK( afterBind.peakAbsSample > beforeBind.peakAbsSample + 0.05f );
			dspStudio.unbindDspGraph();
			CHECK( !dspStudio.isDspGraphBound() );
		}
	}

	std::cout << "[PASS] 5. AudioStudio impact foley + vocal exertion breath + 0-alloc RT blocks (peak="
			  << maxPeak << ")\n";
}

// ============================================================================
// 6. VisualsAndMaterialsStudio: ToneMapperKind, MotionVectorAdapter & >256 Materials
// ============================================================================
void testVisualsAndMaterialsStudio() {
	using namespace engine::units;
	using namespace engine::units::literals;

	engine::core::ConfigRegistry reg;
	engine::api::VisualsAndMaterialsStudio visuals;
	auto initRes = visuals.initialize( reg );
	CHECK( static_cast<bool>( initRes ) );
	if ( !initRes ) {
		std::cerr << "VisualsAndMaterialsStudio init error: " << initRes.error().format() << "\n";
		return;
	}

	// Prove unified ToneMapperKind translates properly to BOTH PostProcess and HdrDisplayAndGrading!
	visuals.setToneMapper( engine::api::ToneMapperKind::AgX );
	{
		const auto postU = visuals.buildPostCompositeUniforms( 3840u, 2160u );
		const auto hdrU = visuals.buildHdrGradingUniforms( 3840u, 2160u );
		CHECK( postU.toneMapperMode == static_cast<uint32_t>( engine::render::post::kToneMapperAgX ) );
		CHECK( postU.toneMapperMode == 0u );
		CHECK( hdrU.dimsAndModes.w == static_cast<uint32_t>( engine::color::kToneMapperAgX ) );
		CHECK( hdrU.dimsAndModes.w == 1u );
	}

	visuals.setToneMapper( engine::api::ToneMapperKind::Aces2 );
	{
		const auto postU = visuals.buildPostCompositeUniforms( 3840u, 2160u );
		const auto hdrU = visuals.buildHdrGradingUniforms( 3840u, 2160u );
		CHECK( postU.toneMapperMode == static_cast<uint32_t>( engine::render::post::kToneMapperACES2 ) );
		CHECK( postU.toneMapperMode == 1u );
		CHECK( hdrU.dimsAndModes.w == static_cast<uint32_t>( engine::color::kToneMapperAces2_0 ) );
		CHECK( hdrU.dimsAndModes.w == 0u );
	}

	// Prove KhronosPbrNeutral & LinearNone do NOT silently collapse to AgX in PostCompositeUniforms
	visuals.setToneMapper( engine::api::ToneMapperKind::KhronosPbrNeutral );
	{
		const auto postU = visuals.buildPostCompositeUniforms( 1920u, 1080u );
		const auto hdrU = visuals.buildHdrGradingUniforms( 1920u, 1080u );
		CHECK( postU.toneMapperMode != static_cast<uint32_t>( engine::render::post::kToneMapperAgX ) );
		CHECK( engine::api::fromPostProcessToneMapper( static_cast<engine::render::post::ToneMapperMode>(
				   postU.toneMapperMode ) ) == engine::api::ToneMapperKind::KhronosPbrNeutral );
		CHECK( hdrU.dimsAndModes.w == static_cast<uint32_t>( engine::color::kToneMapperKhronosPbrNeutral ) );
	}
	visuals.setToneMapper( engine::api::ToneMapperKind::LinearNone );
	{
		const auto postU = visuals.buildPostCompositeUniforms( 1920u, 1080u );
		const auto hdrU = visuals.buildHdrGradingUniforms( 1920u, 1080u );
		CHECK( postU.toneMapperMode != static_cast<uint32_t>( engine::render::post::kToneMapperAgX ) );
		CHECK( engine::api::fromPostProcessToneMapper( static_cast<engine::render::post::ToneMapperMode>(
				   postU.toneMapperMode ) ) == engine::api::ToneMapperKind::LinearNone );
		CHECK( hdrU.dimsAndModes.w == static_cast<uint32_t>( engine::color::kToneMapperNone ) );
	}
	visuals.setToneMapper( engine::api::ToneMapperKind::AgX );

	// Prove PostCompositeUniforms writes camera nearPlaneCm/farPlaneCm (NOT fog planes!) AND fog uniforms
	{
		const auto& lens = visuals.cameraDirector().physicalLens();
		const auto postU = visuals.buildPostCompositeUniforms( 1920u, 1080u );
		CHECK_NEAR( postU.nearPlaneCm, lens.nearPlaneCm, 1e-4 );
		CHECK_NEAR( postU.farPlaneCm, lens.farPlaneCm, 1e-2 );
		CHECK( postU.fogFarCm > postU.fogNearCm );
		CHECK_NEAR( postU.fogEnable, 1.0f, 1e-5 );
		CHECK_NEAR( postU.froxelDimsCa.x, static_cast<float>( engine::render::post::kFogFroxelW ), 1e-4 );
		CHECK_NEAR( postU.froxelDimsCa.y, static_cast<float>( engine::render::post::kFogFroxelH ), 1e-4 );
		CHECK_NEAR( postU.froxelDimsCa.z, static_cast<float>( engine::render::post::kFogFroxelD ), 1e-4 );
	}

	// Prove mastering target AppleXDR_1600Nit propagates to both uniforms
	visuals.setMasteringTarget( engine::api::DisplayTarget::AppleXDR_1600Nit, 4.0f );
	{
		const auto postU = visuals.buildPostCompositeUniforms( 3840u, 2160u );
		const auto hdrU = visuals.buildHdrGradingUniforms( 3840u, 2160u );
		CHECK( postU.colorSpaceMode == static_cast<uint32_t>( engine::render::post::kColorSpaceDisplayP3Edr ) );
		CHECK_NEAR( postU.edrHeadroom, 4.0f, 1e-5 );
		CHECK( hdrU.dimsAndModes.z == static_cast<uint32_t>( engine::color::kDisplayAppleXdrEdr ) );
		CHECK_NEAR( hdrU.displayNits.z, 4.0f, 1e-5 );
	}

	// Prove MotionVectorAdapter translates scale AND opposite sign cleanly between GTAO UV & ReSTIR Px
	const auto mva = visuals.motionVectorAdapter( 1000u, 500u );
	const simd_float2 currPx{ 410.0f, 195.0f };
	const simd_float2 prevPx{ 400.0f, 200.0f };
	const simd_float2 gtaoUv = mva.gtaoUvFromPixels( currPx, prevPx );
	const simd_float2 restirPx = mva.gtaoUvToRestirPx( gtaoUv );
	CHECK_NEAR( gtaoUv.x, -0.01f, 1e-6 );
	CHECK_NEAR( gtaoUv.y, +0.01f, 1e-6 );
	CHECK_NEAR( restirPx.x, +10.0f, 1e-4 );
	CHECK_NEAR( restirPx.y, -5.0f, 1e-4 );
	// Verify shader reprojection identities:
	//   GTAO TSR: prevUv = currUv + gtaoUv
	//   ReSTIR:   prevPx = currPx - restirPx
	CHECK_NEAR( ( currPx.x / 1000.0f + gtaoUv.x ) * 1000.0f, prevPx.x, 1e-3 );
	CHECK_NEAR( ( currPx.y / 500.0f + gtaoUv.y ) * 500.0f, prevPx.y, 1e-3 );
	CHECK_NEAR( currPx.x - restirPx.x, prevPx.x, 1e-4 );
	CHECK_NEAR( currPx.y - restirPx.y, prevPx.y, 1e-4 );

	const uint32_t packed16 = mva.gtaoUvToRestirPackedPx16( gtaoUv );
	const simd_float2 roundTripUv = mva.restirPackedPx16ToGtaoUv( packed16 );
	CHECK_NEAR( roundTripUv.x, gtaoUv.x, 1e-4 );
	CHECK_NEAR( roundTripUv.y, gtaoUv.y, 1e-4 );

	// 1-line studio lights + astronomical sky + camera optics
	const auto keyLight =
		visuals.addStudioLight( engine::api::LightPreset::SoftboxKey, Pos3Meters( 2.0_m, -1.5_m, 2.2_m ),
								Pos3Meters( 0.0_m, 0.0_m, 1.4_m ) );
	const auto rimLight =
		visuals.addStudioLight( engine::api::LightPreset::RimBacklight, Pos3Meters( -2.2_m, 1.8_m, 2.6_m ),
								Pos3Meters( 0.0_m, 0.0_m, 1.5_m ) );
	CHECK( keyLight.valid() && rimLight.valid() );
	CHECK( visuals.lightStudio().lightCount() >= 2u );

	const auto skyU = visuals.setSkyTimeOfDay( 17.5f, 51.5_deg, 172.0f );
	CHECK( std::isfinite( skyU.sunDirAndLux.x ) && std::isfinite( skyU.sunDirAndLux.w ) );
	CHECK_NEAR( visuals.cloudLighting().sunDir.x, skyU.sunDirAndLux.x, 1e-5 );
	CHECK_NEAR( visuals.cloudLighting().sunDir.y, skyU.sunDirAndLux.y, 1e-5 );
	CHECK_NEAR( visuals.cloudLighting().sunDir.z, skyU.sunDirAndLux.z, 1e-5 );

	visuals.setCameraLens( 50_mm, 2.0f, 3.5_m );
	CHECK_NEAR( visuals.cameraDirector().physicalLens().focalLengthMm, 50.0f, 1e-4 );

	// Prove unbounded MaterialLibrary (>256!) custom registration via VisualsAndMaterialsStudio
	const size_t initialMatCount = visuals.materials().count();
	const size_t initialSubCount = visuals.substrateMaterials().size();
	constexpr uint32_t kCustomCount = 320u;
	engine::materials::MaterialId lastId = engine::materials::InvalidMaterialId;
	for ( uint32_t i = 0u; i < kCustomCount; ++i ) {
		engine::api::CustomMaterialDesc desc{};
		desc.name = "CustomLookdevMat_" + std::to_string( i );
		desc.densityKgM3 = 1800.0f + float( i ) * 5.0f;
		desc.linearAlbedo = simd_float3{ 0.25f + 0.001f * float( i % 200u ), 0.30f, 0.35f };
		desc.roughness = 0.2f + 0.002f * float( i % 250u );
		desc.metallic = ( i % 4u == 0u ) ? 1.0f : 0.0f;
		auto regRes = visuals.registerCustomMaterial( desc );
		CHECK( static_cast<bool>( regRes ) );
		if ( regRes ) {
			lastId = regRes.value();
		}
	}
	CHECK( visuals.materials().count() == initialMatCount + kCustomCount );
	CHECK( visuals.materials().count() > 256u );
	CHECK( visuals.substrateMaterials().size() == initialSubCount + kCustomCount );
	CHECK( lastId != engine::materials::InvalidMaterialId && lastId >= 256u );

	std::cout << "[PASS] 6. VisualsAndMaterialsStudio ToneMapperKind, MotionVectorAdapter & >256 materials ("
			  << visuals.materials().count() << " total)\n";
}

} // namespace

int main() {
	testUnits();
	testConfigBootstrap();
	testHtnRelationRegistry();
	testCoreAndStreamingStudio();
	testAudioStudio();
	testVisualsAndMaterialsStudio();

	if ( gFailures != 0 ) {
		std::cerr << "\n=== EngineApiErgonomicsTest FAILED (" << gFailures << " failure(s)) ===\n";
		return 1;
	}
	std::cout << "\n=== EngineApiErgonomicsTest ALL PASSED (0 failures) ===\n";
	return 0;
}
