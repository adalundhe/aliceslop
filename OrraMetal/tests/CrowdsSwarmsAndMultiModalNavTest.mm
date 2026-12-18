// Verification suite for OrraMetal Breadth Tier 3 Lane 3:
//   - OrraMetal/Engine/AI/Crowds/CrowdsSwarmsAndMultiModalNav.h
//   - OrraMetal/Engine/AI/Crowds/CrowdsSwarmsAndMultiModalNav.hpp
//   - OrraMetal/Engine/Config/AI/Crowds/crowds_swarms_and_multi_modal_nav_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/AI/Crowds/CrowdsSwarmsAndMultiModalNav.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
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
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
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

[[nodiscard]] bool isFiniteV3( engine::core::V3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

// 1. Shared POD ABI, ECS Traits, and Metal 3.1 GPU round-trip.
void testAbiAndMetalGpu() {
	using namespace engine::ai::crowds;

	static_assert( sizeof( CrowdAgentSnapshotGpu ) == 48u );
	static_assert( sizeof( TrafficVehicleSnapshotGpu ) == 48u );
	static_assert( sizeof( StrategicSectorSnapshotGpu ) == 32u );
	static_assert( sizeof( MultiModalPathStepGpu ) == 32u );
	static_assert( std::is_trivially_copyable_v<CrowdAgentSnapshotGpu> );
	static_assert( std::is_trivially_copyable_v<TrafficVehicleSnapshotGpu> );
	static_assert( std::is_trivially_copyable_v<StrategicSectorSnapshotGpu> );
	static_assert( std::is_trivially_copyable_v<MultiModalPathStepGpu> );

	static_assert( engine::ecs::HasTrait<CrowdSwarmAgentComponent, CrowdSwarmAgentTag> );
	static_assert( engine::ecs::HasTrait<TrafficVehicleComponent, TrafficVehicleTag> );
	static_assert( engine::ecs::HasTrait<StrategicUnitComponent, StrategicUnitTag> );
	static_assert( engine::ecs::HasTrait<MultiModalNavigatorComponent, MultiModalNavigatorTag> );
	static_assert( !engine::ecs::HasTrait<CrowdSwarmAgentComponent, TrafficVehicleTag> );

	const uint32_t mg = packCrowdModeGroup( CrowdMode::Boids3D, 317u, 911u );
	CHECK( unpackCrowdMode( mg ) == CrowdMode::Boids3D );
	CHECK( unpackCrowdGroup( mg ) == 317u );
	CHECK( unpackCrowdFlock( mg ) == 911u );

	const uint32_t vf = packVehicleStateFlags( VehicleState::YieldingCrosswalk, 0x5Au );
	CHECK( unpackVehicleState( vf ) == VehicleState::YieldingCrosswalk );

	const uint32_t mf = packModalityFlags( NavModality::PortalJump, 0x7u );
	CHECK( unpackModality( mf ) == NavModality::PortalJump );
	CHECK( navModalityBit( NavModality::WallRun ) == kNavCapWallRun );
	CHECK( octreeMediumBit( OctreeMedium::Water ) == kOctreeMediumWater );

	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		CHECK( device != nil );
		if ( device == nil ) {
			return;
		}
		const auto root = engine::core::detail::discoverConfigRoot( {} );
		const auto headerPath = root / "Engine" / "AI" / "Crowds" / "CrowdsSwarmsAndMultiModalNav.h";
		std::ifstream ifs( headerPath );
		CHECK( ifs.good() );
		std::ostringstream src;
		std::string line;
		while ( std::getline( ifs, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			src << line << "\n";
		}
		src << R"METAL(
kernel void verifyCrowdsSwarmsAbi(
	device uint32_t* outSizes [[buffer(0)]],
	device engine::ai::crowds::CrowdAgentSnapshotGpu* outAgent [[buffer(1)]],
	device engine::ai::crowds::MultiModalPathStepGpu* outStep [[buffer(2)]],
	uint tid [[thread_position_in_grid]] ) {
	if ( tid != 0u ) {
		return;
	}
	using namespace engine::ai::crowds;
	outSizes[0] = static_cast<uint32_t>( sizeof( CrowdAgentSnapshotGpu ) );
	outSizes[1] = static_cast<uint32_t>( sizeof( TrafficVehicleSnapshotGpu ) );
	outSizes[2] = static_cast<uint32_t>( sizeof( StrategicSectorSnapshotGpu ) );
	outSizes[3] = static_cast<uint32_t>( sizeof( MultiModalPathStepGpu ) );

	CrowdAgentSnapshotGpu a;
	a.posX = 12.5f;
	a.posY = -4.25f;
	a.posZ = 3.0f;
	a.radiusM = 0.45f;
	a.velX = 1.5f;
	a.velY = -0.5f;
	a.velZ = 0.25f;
	a.panic01 = 0.75f;
	a.headingX = 0.6f;
	a.headingY = 0.8f;
	a.flags = kAgentFlagActive | kAgentFlag3D;
	a.modeAndGroup = packCrowdModeGroup( CrowdMode::HybridOrcaContinuum, 42u, 19u );
	outAgent[0] = a;

	MultiModalPathStepGpu s;
	s.posX = 10.0f;
	s.posY = 20.0f;
	s.posZ = 5.0f;
	s.cumulativeCost = 14.25f;
	s.nodeId = 7u;
	s.edgeId = 13u;
	s.modalityAndFlags = packModalityFlags( NavModality::LadderClimb, 3u );
	s.reserved = 0u;
	outStep[0] = s;
}
)METAL";

		MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
		opts.languageVersion = MTLLanguageVersion3_1;
		NSError* err = nil;
		NSString* msl = [NSString stringWithUTF8String:src.str().c_str()];
		id<MTLLibrary> lib = [device newLibraryWithSource:msl options:opts error:&err];
		if ( lib == nil ) {
			std::cerr << "[FAIL] Metal 3.1 compile error: "
					  << ( err ? err.localizedDescription.UTF8String : "unknown" ) << "\n";
			++gFailures;
			return;
		}
		id<MTLFunction> fn = [lib newFunctionWithName:@"verifyCrowdsSwarmsAbi"];
		CHECK( fn != nil );
		id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
		CHECK( pso != nil );
		if ( pso == nil ) {
			return;
		}

		id<MTLBuffer> sizesBuf = [device newBufferWithLength:sizeof( uint32_t ) * 4u
													 options:MTLResourceStorageModeShared];
		id<MTLBuffer> agentBuf = [device newBufferWithLength:sizeof( CrowdAgentSnapshotGpu )
													 options:MTLResourceStorageModeShared];
		id<MTLBuffer> stepBuf = [device newBufferWithLength:sizeof( MultiModalPathStepGpu )
													options:MTLResourceStorageModeShared];

		id<MTLCommandQueue> q = [device newCommandQueue];
		id<MTLCommandBuffer> cmd = [q commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:sizesBuf offset:0 atIndex:0];
		[enc setBuffer:agentBuf offset:0 atIndex:1];
		[enc setBuffer:stepBuf offset:0 atIndex:2];
		[enc dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 1, 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* sz = static_cast<const uint32_t*>( sizesBuf.contents );
		CHECK( sz[0] == 48u );
		CHECK( sz[1] == 48u );
		CHECK( sz[2] == 32u );
		CHECK( sz[3] == 32u );

		const auto* ga = static_cast<const CrowdAgentSnapshotGpu*>( agentBuf.contents );
		CHECK_NEAR( ga->posX, 12.5f, 1e-6f );
		CHECK_NEAR( ga->panic01, 0.75f, 1e-6f );
		CHECK( unpackCrowdMode( ga->modeAndGroup ) == CrowdMode::HybridOrcaContinuum );
		CHECK( unpackCrowdGroup( ga->modeAndGroup ) == 42u );
		CHECK( unpackCrowdFlock( ga->modeAndGroup ) == 19u );

		const auto* gs = static_cast<const MultiModalPathStepGpu*>( stepBuf.contents );
		CHECK( gs->nodeId == 7u );
		CHECK( gs->edgeId == 13u );
		CHECK( unpackModality( gs->modalityAndFlags ) == NavModality::LadderClimb );
	}
	std::cout << "[PASS] 1. ABI static_asserts + ECS traits + Metal 3.1 live GPU round-trip\n";
}

// 2. Strict mirrored JSON config loading, positive overrides, and negative overrides.
void testMirroredConfigAndNegativeOverrides() {
	using namespace engine::core;
	using namespace engine::ai::crowds;

	ConfigRegistry reg;
	auto defRes = CrowdsSwarmsAndMultiModalNavConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( !defRes ) {
		std::cerr << "[FAIL] loadDefaultConfig failed: " << defRes.error().format() << "\n";
		return;
	}
	const CrowdsSwarmsAndMultiModalNavConfig& defCfg = *defRes.value();
	CHECK( defCfg.isValid() );
	CHECK( defCfg.enabled == true );
	CHECK( defCfg.maxCrowdAgents == 16384u );
	CHECK( defCfg.crowdHashBuckets == 32768u );
	CHECK_NEAR( defCfg.idmDelta, 4.0f, 1e-6f );
	CHECK( defCfg.octreeMaxDepth == 5u );

	// Positive override patch.
	reg.setEngineOverrideJson(
		"AI/Crowds/CrowdsSwarmsAndMultiModalNav",
		R"({"max_crowd_agents": 24576, "crowd_hash_buckets": 65536, "octree_max_depth": 6})" );
	auto upRes = reg.reloadIfModified( "Engine/AI/Crowds/CrowdsSwarmsAndMultiModalNav" );
	CHECK( static_cast<bool>( upRes ) );
	if ( upRes ) {
		CHECK( upRes.value() == ReloadStatus::Reloaded );
		const auto& updated = reg.get<CrowdsSwarmsAndMultiModalNavConfig>();
		CHECK( updated.maxCrowdAgents == 24576u );
		CHECK( updated.crowdHashBuckets == 65536u );
		CHECK( updated.octreeMaxDepth == 6u );
	}

	// Negative overrides must fail cleanly with exact error code and preserve prior valid generation.
	const std::pair<const char*, ConfigErrorCode> badPatches[] = {
		{ R"({"max_crowd_agents": 0})", ConfigErrorCode::RangeViolation },
		{ R"({"max_crowd_agents": 2000000})", ConfigErrorCode::RangeViolation },
		{ R"({"crowd_hash_buckets": 3000})", ConfigErrorCode::RangeViolation },
		{ R"({"continuum_density_max": 0.2})", ConfigErrorCode::RangeViolation },
		{ R"({"boids_neighbor_radius_m": 1.0})", ConfigErrorCode::RangeViolation },
		{ R"({"idm_max_decel_mps2": 2.0})", ConfigErrorCode::RangeViolation },
		{ R"({"octree_max_depth": 9})", ConfigErrorCode::RangeViolation },
		{ R"({"enabled": "yes"})", ConfigErrorCode::TypeMismatch },
		{ R"({"max_crowd_agents": 100.5})", ConfigErrorCode::TypeMismatch },
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"unknown_crowd_setting_typo": 123})", ConfigErrorCode::UnknownKey },
	};
	for ( const auto& [patch, expectedCode] : badPatches ) {
		reg.setEngineOverrideJson( "AI/Crowds/CrowdsSwarmsAndMultiModalNav", patch );
		auto bad = reg.reloadIfModified( "Engine/AI/Crowds/CrowdsSwarmsAndMultiModalNav" );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		CHECK( reg.get<CrowdsSwarmsAndMultiModalNavConfig>().maxCrowdAgents == 24576u );
	}

	// Missing required key check via direct JSON parse.
	auto parsedMissing = parseConfigJson( R"({"schema_version": 1, "enabled": true})", "missing_key.json" );
	CHECK( static_cast<bool>( parsedMissing ) );
	if ( parsedMissing ) {
		auto cfgRes = CrowdsSwarmsAndMultiModalNavConfig::fromConfig( parsedMissing.value().asObject(),
																	  "missing_key.json" );
		CHECK( !cfgRes );
		if ( !cfgRes ) {
			CHECK( cfgRes.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}
	std::cout << "[PASS] 2. Strict mirrored JSON config + positive & negative overrides\n";
}

// 3. Opt-in zero-cost uninitialized and disabled paths.
void testZeroCostOptInAndDisabledLifecycle() {
	using namespace engine::ai::crowds;
	using engine::core::V3;

	uint64_t uninitAllocs = 99ull;
	size_t uninitBytes = 99u;
	WorldLifecycleState stUninit = WorldLifecycleState::Ready;
	NavErrorCode octErr = NavErrorCode::Ok;
	NavErrorCode graphErr = NavErrorCode::Ok;

	{
		ScopedZeroAllocProbe probe;
		CrowdsSwarmsAndMultiModalNavWorld world;
		stUninit = world.lifecycleState();
		uninitBytes = world.totalAllocatedBytes();
		world.step( 1.0f / 60.0f );
		std::array<V3, 16> wp{};
		uint32_t wpCount = 0u;
		float len = 0.0f;
		octErr = world.navigation().findPath3D( V3{ 1.0f, 1.0f, 1.0f }, V3{ 5.0f, 5.0f, 5.0f },
												kOctreeMediumAir, 0.5f, wp, wpCount, len );
		std::array<MultiModalPathStepGpu, 16> steps{};
		uint32_t stepCount = 0u;
		float cost = 0.0f;
		ModalityCostProfile prof{};
		graphErr =
			world.navigation().findMultiModalPath( 0u, 1u, kNavCapAll, 0.4f, prof, steps, stepCount, cost );
		uninitAllocs = probe.allocations();
	}
	CHECK( stUninit == WorldLifecycleState::Uninitialized );
	CHECK( uninitBytes == 0u );
	CHECK( uninitAllocs == 0ull );
	CHECK( octErr == NavErrorCode::NotInitialized );
	CHECK( graphErr == NavErrorCode::NotInitialized );

	// Explicitly disabled config must allocate 0 bytes.
	CrowdsSwarmsAndMultiModalNavConfig disabledCfg{};
	disabledCfg.enabled = false;
	uint64_t disabledAllocs = 99ull;
	size_t disabledBytes = 99u;
	WorldLifecycleState stDisabled = WorldLifecycleState::Ready;
	{
		ScopedZeroAllocProbe probe;
		CrowdsSwarmsAndMultiModalNavWorld world( disabledCfg );
		stDisabled = world.lifecycleState();
		disabledBytes = world.totalAllocatedBytes();
		world.step( 1.0f / 60.0f );
		disabledAllocs = probe.allocations();
	}
	CHECK( stDisabled == WorldLifecycleState::Disabled );
	CHECK( disabledBytes == 0u );
	CHECK( disabledAllocs == 0ull );

	std::cout << "[PASS] 3. Opt-in zero-cost uninitialized & disabled lifecycle (0 bytes, 0 allocs)\n";
}

// 4. 10,000-agent SoA crowd step: 0 steady-state allocs, < 5 ms/frame, 1T == NT determinism.
void testMassiveCrowd10kZeroAllocPerfAndDeterminism() {
	using namespace engine::ai::crowds;
	using engine::core::V3;

	engine::core::ConfigRegistry reg;
	auto cfgRes = CrowdsSwarmsAndMultiModalNavConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( cfgRes ) );
	if ( !cfgRes ) {
		return;
	}
	CrowdsSwarmsAndMultiModalNavConfig cfg = *cfgRes.value();
	cfg.enableTrafficSim = false;
	cfg.enableStrategicDirector = false;
	cfg.enableMultiModalNav = false;

	MassiveCrowdSwarmEngine crowd;
	crowd.initialize( cfg );

	constexpr uint32_t kNumAgents = 10000u;
	constexpr uint32_t kGridSide = 100u;
	constexpr float kSpacingM = 2.2f;

	for ( uint32_t i = 0u; i < kNumAgents; ++i ) {
		const uint32_t gx = i % kGridSide;
		const uint32_t gy = i / kGridSide;
		const bool eastbound = ( ( gx + gy ) & 1u ) == 0u;
		CrowdAgentSpawnDesc d{};
		d.posM = V3{ static_cast<float>( gx ) * kSpacingM, static_cast<float>( gy ) * kSpacingM, 0.0f };
		d.velMps = eastbound ? V3{ 1.5f, 0.0f, 0.0f } : V3{ -1.5f, 0.0f, 0.0f };
		d.prefVelMps = eastbound ? V3{ 2.5f, 0.2f, 0.0f } : V3{ -2.5f, -0.2f, 0.0f };
		d.radiusM = 0.35f;
		d.maxSpeedMps = 3.5f;
		d.neighborDistM = 3.5f;
		d.mode = CrowdMode::Orca;
		const uint32_t slot = crowd.addAgent( d );
		CHECK( slot == i );
	}
	CHECK( crowd.agentCount() == kNumAgents );

	// Warmup before steady-state measurement.
	crowd.step( 1.0f / 60.0f, 0u );
	crowd.step( 1.0f / 60.0f, 0u );

	constexpr uint32_t kMeasuredSteps = 10u;
	std::array<double, kMeasuredSteps> stepMs{};
	uint64_t steadyAllocs = 99ull;
	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t s = 0u; s < kMeasuredSteps; ++s ) {
			const auto t0 = std::chrono::steady_clock::now();
			crowd.step( 1.0f / 60.0f, 0u );
			const auto t1 = std::chrono::steady_clock::now();
			stepMs[s] = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
		}
		steadyAllocs = probe.allocations();
	}
	std::sort( stepMs.begin(), stepMs.end() );
	const double medianMs = stepMs[kMeasuredSteps / 2u];
	const double minMs = stepMs[0];
	const double maxMs = stepMs[kMeasuredSteps - 1u];

	CHECK( steadyAllocs == 0ull );
	CHECK( medianMs < 5.0 );

	bool anyNonFinite = false;
	for ( uint32_t i = 0u; i < kNumAgents; ++i ) {
		if ( !isFiniteV3( crowd.agentPosition( i ) ) || !isFiniteV3( crowd.agentVelocity( i ) ) ||
			 !std::isfinite( crowd.agentPanic( i ) ) ) {
			anyNonFinite = true;
			break;
		}
	}
	CHECK( !anyNonFinite );

	// Bitwise 1T == NT determinism check on 1,024 interacting agents.
	CrowdsSwarmsAndMultiModalNavConfig detCfg = cfg;
	detCfg.maxCrowdAgents = 1024u;
	detCfg.crowdParallelMinAgents = 64u;
	MassiveCrowdSwarmEngine crowd1T;
	MassiveCrowdSwarmEngine crowdNT;
	crowd1T.initialize( detCfg );
	crowdNT.initialize( detCfg );
	for ( uint32_t i = 0u; i < 1024u; ++i ) {
		const uint32_t gx = i % 32u;
		const uint32_t gy = i / 32u;
		CrowdAgentSpawnDesc d{};
		d.posM = V3{ static_cast<float>( gx ) * 1.4f, static_cast<float>( gy ) * 1.4f, 0.0f };
		d.prefVelMps = ( ( i & 1u ) == 0u ) ? V3{ 2.0f, 1.0f, 0.0f } : V3{ -2.0f, -1.0f, 0.0f };
		d.radiusM = 0.35f;
		d.maxSpeedMps = 3.2f;
		d.neighborDistM = 4.0f;
		(void)crowd1T.addAgent( d );
		(void)crowdNT.addAgent( d );
	}
	for ( uint32_t s = 0u; s < 5u; ++s ) {
		crowd1T.step( 1.0f / 60.0f, 1u );
		crowdNT.step( 1.0f / 60.0f, 0u );
	}
	bool exactBitwiseMatch = true;
	for ( uint32_t i = 0u; i < 1024u; ++i ) {
		const CrowdAgentSnapshotGpu a = crowd1T.snapshotAgent( i );
		const CrowdAgentSnapshotGpu b = crowdNT.snapshotAgent( i );
		if ( std::memcmp( &a, &b, sizeof( CrowdAgentSnapshotGpu ) ) != 0 ) {
			exactBitwiseMatch = false;
			break;
		}
	}
	CHECK( exactBitwiseMatch );

	std::cout << "[PASS] 4. 10,000-agent crowd: 0 allocs, median=" << medianMs << " ms (min=" << minMs
			  << " ms, max=" << maxMs << " ms), 1T==NT bitwise deterministic\n";
}

// 5. Head-on antipodal ORCA circle test: 0 interpenetration + all agents reach antipodal goals.
void testAntipodalOrcaCircleZeroInterpenetration() {
	using namespace engine::ai::crowds;
	using engine::core::V3;

	CrowdsSwarmsAndMultiModalNavConfig cfg{};
	cfg.maxCrowdAgents = 64u;
	cfg.crowdHashBuckets = 256u;
	cfg.crowdParallelMinAgents = 1024u;
	cfg.orcaSeparationIterations = 6u;

	MassiveCrowdSwarmEngine crowd;
	crowd.initialize( cfg );

	constexpr uint32_t kCircleAgents = 24u;
	constexpr float kCircleRadiusM = 12.0f;
	constexpr float kAgentRadiusM = 0.45f;
	constexpr float kMaxSpeedMps = 3.0f;

	std::array<V3, kCircleAgents> goals{};
	for ( uint32_t i = 0u; i < kCircleAgents; ++i ) {
		const float ang = ( kCrowdMathTwoPi * static_cast<float>( i ) ) / static_cast<float>( kCircleAgents );
		const V3 start{ kCircleRadiusM * std::cos( ang ), kCircleRadiusM * std::sin( ang ), 0.0f };
		goals[i] = V3{ -start.x, -start.y, 0.0f };
		CrowdAgentSpawnDesc d{};
		d.posM = start;
		d.radiusM = kAgentRadiusM;
		d.maxSpeedMps = kMaxSpeedMps;
		d.maxAccelMps2 = 14.0f;
		d.neighborDistM = 6.0f;
		d.mode = CrowdMode::Orca;
		(void)crowd.addAgent( d );
	}

	float worstOverlapM = 0.0f;
	bool anyNonFinite = false;
	uint64_t stepAllocs = 99ull;
	constexpr float kDt = 1.0f / 30.0f;

	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t step = 0u; step < 480u; ++step ) {
			for ( uint32_t i = 0u; i < kCircleAgents; ++i ) {
				const V3 p = crowd.agentPosition( i );
				const V3 toGoal{ goals[i].x - p.x, goals[i].y - p.y, 0.0f };
				const float dist = std::sqrt( toGoal.x * toGoal.x + toGoal.y * toGoal.y );
				if ( dist > 0.05f ) {
					const float spd = std::min( kMaxSpeedMps, dist / ( 4.0f * kDt ) );
					crowd.setPreferredVelocity(
						i, V3{ ( toGoal.x / dist ) * spd, ( toGoal.y / dist ) * spd, 0.0f } );
				} else {
					crowd.setPreferredVelocity( i, V3{ 0.0f, 0.0f, 0.0f } );
				}
			}
			crowd.step( kDt, 1u );

			for ( uint32_t i = 0u; i < kCircleAgents; ++i ) {
				const V3 pi = crowd.agentPosition( i );
				if ( !isFiniteV3( pi ) ) {
					anyNonFinite = true;
				}
				for ( uint32_t j = i + 1u; j < kCircleAgents; ++j ) {
					const V3 pj = crowd.agentPosition( j );
					const float dx = pi.x - pj.x;
					const float dy = pi.y - pj.y;
					const float d = std::sqrt( dx * dx + dy * dy );
					const float overlap = ( 2.0f * kAgentRadiusM ) - d;
					if ( overlap > worstOverlapM ) {
						worstOverlapM = overlap;
					}
				}
			}
		}
		stepAllocs = probe.allocations();
	}

	float maxGoalErrM = 0.0f;
	for ( uint32_t i = 0u; i < kCircleAgents; ++i ) {
		const V3 p = crowd.agentPosition( i );
		const float dx = p.x - goals[i].x;
		const float dy = p.y - goals[i].y;
		maxGoalErrM = std::max( maxGoalErrM, std::sqrt( dx * dx + dy * dy ) );
	}

	CHECK( stepAllocs == 0ull );
	CHECK( !anyNonFinite );
	CHECK( worstOverlapM <= 0.002f );
	CHECK( maxGoalErrM < 0.75f );

	std::cout << "[PASS] 5. Antipodal ORCA circle (24 agents): 0 allocs, worstOverlap=" << worstOverlapM
			  << " m, maxGoalErr=" << maxGoalErrM << " m\n";
}

// 6. Treuille Continuum Flow-Field + 3D Boids/Murmuration + Predator Scatter + Panic Contagion Wave.
void testContinuumFlowFieldAnd3DBoidsPredatorPanicWave() {
	using namespace engine::ai::crowds;
	using engine::core::V3;

	// 6A: Continuum Flow-Field deflects dense city street crowd around high-discomfort zone.
	CrowdsSwarmsAndMultiModalNavConfig contCfg{};
	contCfg.maxCrowdAgents = 128u;
	contCfg.crowdHashBuckets = 256u;
	contCfg.continuumGridWidth = 32u;
	contCfg.continuumGridHeight = 16u;
	contCfg.continuumCellSizeM = 2.0f;
	contCfg.continuumDiscomfortWeight = 8.0f;

	MassiveCrowdSwarmEngine contCrowd;
	contCrowd.initialize( contCfg );
	contCrowd.setContinuumOrigin( 0.0f, 0.0f );
	contCrowd.setContinuumGoalCell( 28u, 8u, true );
	for ( uint32_t y = 5u; y <= 11u; ++y ) {
		for ( uint32_t x = 12u; x <= 18u; ++x ) {
			contCrowd.setContinuumDiscomfort( x, y, 25.0f );
		}
	}

	for ( uint32_t i = 0u; i < 16u; ++i ) {
		CrowdAgentSpawnDesc d{};
		d.posM =
			V3{ 6.0f + static_cast<float>( i % 4u ) * 1.1f, 14.5f + static_cast<float>( i / 4u ) * 1.1f, 0.0f };
		d.radiusM = 0.35f;
		d.maxSpeedMps = 3.2f;
		d.mode = CrowdMode::HybridOrcaContinuum;
		(void)contCrowd.addAgent( d );
	}

	uint64_t contAllocs = 99ull;
	float maxLateralDeflectionM = 0.0f;
	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t s = 0u; s < 240u; ++s ) {
			contCrowd.step( 1.0f / 30.0f, 1u );
			for ( uint32_t i = 0u; i < 16u; ++i ) {
				const V3 p = contCrowd.agentPosition( i );
				if ( p.x > 22.0f && p.x < 38.0f ) {
					maxLateralDeflectionM = std::max( maxLateralDeflectionM, std::fabs( p.y - 16.0f ) );
				}
			}
		}
		contAllocs = probe.allocations();
	}
	float meanFinalX = 0.0f;
	for ( uint32_t i = 0u; i < 16u; ++i ) {
		meanFinalX += contCrowd.agentPosition( i ).x;
	}
	meanFinalX /= 16.0f;
	CHECK( contAllocs == 0ull );
	CHECK( maxLateralDeflectionM > 3.5f );
	CHECK( meanFinalX > 25.0f );

	// 6B: 3D Boids/Murmuration + Predator Scatter + Panic Contagion Wave.
	CrowdsSwarmsAndMultiModalNavConfig boidCfg{};
	boidCfg.maxCrowdAgents = 128u;
	boidCfg.crowdHashBuckets = 512u;
	boidCfg.boidsNeighborRadiusM = 8.0f;
	boidCfg.boidsSeparationRadiusM = 1.8f;
	boidCfg.boidsMinSpeedMps = 2.5f;

	MassiveCrowdSwarmEngine swarm;
	swarm.initialize( boidCfg );

	constexpr uint32_t kBirds = 48u;
	for ( uint32_t i = 0u; i < kBirds; ++i ) {
		const float fx = static_cast<float>( i % 4u ) * 1.6f;
		const float fy = static_cast<float>( ( i / 4u ) % 4u ) * 1.6f;
		const float fz = 12.0f + static_cast<float>( i / 16u ) * 1.6f;
		CrowdAgentSpawnDesc d{};
		d.posM = V3{ fx, fy, fz };
		d.velMps = V3{ 3.5f + ( ( i & 1u ) ? 0.5f : -0.5f ), ( ( i & 2u ) ? 1.0f : -1.0f ),
					   ( ( i % 3u ) == 0u ? 0.8f : -0.6f ) };
		d.prefVelMps = V3{ 4.0f, 0.0f, 0.0f };
		d.radiusM = 0.3f;
		d.maxSpeedMps = 8.0f;
		d.maxAccelMps2 = 16.0f;
		d.neighborDistM = 8.0f;
		d.mode = CrowdMode::Boids3D;
		d.flockId = 1u;
		(void)swarm.addAgent( d );
	}

	// Step 30 ticks for natural murmuration alignment in 3D.
	for ( uint32_t s = 0u; s < 30u; ++s ) {
		swarm.step( 1.0f / 30.0f, 1u );
	}
	V3 com{ 0.0f, 0.0f, 0.0f };
	V3 avgDir{ 0.0f, 0.0f, 0.0f };
	for ( uint32_t i = 0u; i < kBirds; ++i ) {
		const V3 p = swarm.agentPosition( i );
		const V3 v = swarm.agentVelocity( i );
		com.x += p.x;
		com.y += p.y;
		com.z += p.z;
		const V3 vn = detail::safeNorm3( v );
		avgDir.x += vn.x;
		avgDir.y += vn.y;
		avgDir.z += vn.z;
		CHECK( isFiniteV3( p ) && isFiniteV3( v ) );
	}
	com.x /= static_cast<float>( kBirds );
	com.y /= static_cast<float>( kBirds );
	com.z /= static_cast<float>( kBirds );
	const float alignmentOrder = std::sqrt( avgDir.x * avgDir.x + avgDir.y * avgDir.y + avgDir.z * avgDir.z ) /
								 static_cast<float>( kBirds );
	CHECK( alignmentOrder > 0.75f );

	// Inject 3D predator right at the flock center -> verify radial scatter & panic spike!
	PredatorStimulus pred{};
	pred.posM = com;
	pred.radiusM = 14.0f;
	pred.strength = 28.0f;
	CHECK( swarm.addPredatorStimulus( pred ) );

	auto meanDistFromPred = [&]() noexcept {
		float sum = 0.0f;
		for ( uint32_t i = 0u; i < kBirds; ++i ) {
			sum += detail::dist3( swarm.agentPosition( i ), pred.posM );
		}
		return sum / static_cast<float>( kBirds );
	};
	const float distBeforePred = meanDistFromPred();
	uint64_t boidAllocs = 99ull;
	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t s = 0u; s < 35u; ++s ) {
			swarm.step( 1.0f / 30.0f, 1u );
		}
		boidAllocs = probe.allocations();
	}
	const float distAfterPred = meanDistFromPred();
	uint32_t panickedBirds = 0u;
	for ( uint32_t i = 0u; i < kBirds; ++i ) {
		if ( swarm.agentPanic( i ) >= boidCfg.panicFleeThreshold ) {
			++panickedBirds;
		}
	}
	CHECK( boidAllocs == 0ull );
	CHECK( distAfterPred > distBeforePred + 4.0f );
	CHECK( panickedBirds > kBirds / 2u );

	// 6C: Panic contagion wave along a 6-agent ground chain (agent 0 panicked, agents 1..5 start calm).
	MassiveCrowdSwarmEngine wave;
	wave.initialize( contCfg );
	for ( uint32_t i = 0u; i < 6u; ++i ) {
		CrowdAgentSpawnDesc d{};
		d.posM = V3{ static_cast<float>( i ) * 2.5f, 0.0f, 0.0f };
		d.maxSpeedMps = 0.1f; // keep spacing stable while measuring pure panic wave transfer
		d.panic01 = ( i == 0u ) ? 1.0f : 0.0f;
		d.mode = CrowdMode::Orca;
		(void)wave.addAgent( d );
	}
	for ( uint32_t s = 0u; s < 60u; ++s ) {
		wave.setPanic( 0u, 1.0f );
		wave.step( 1.0f / 30.0f, 1u );
	}
	CHECK( wave.agentPanic( 1u ) > 0.6f );
	CHECK( wave.agentPanic( 2u ) > 0.35f );
	CHECK( wave.agentPanic( 3u ) > 0.15f );

	std::cout << "[PASS] 6. Continuum flow-field (deflection=" << maxLateralDeflectionM
			  << " m), 3D Boids (order=" << alignmentOrder << ", scatter=" << ( distAfterPred - distBeforePred )
			  << " m), panic contagion wave\n";
}

// 7. IDM Traffic: red-light stop + green resume, MOBIL lane change, AllWayStop reservation, crosswalk yield.
void testRoadTrafficSimulation() {
	using namespace engine::ai::crowds;
	using engine::core::V3;

	CrowdsSwarmsAndMultiModalNavConfig cfg{};
	cfg.maxRoadLanes = 32u;
	cfg.maxIntersections = 8u;
	cfg.maxTrafficVehicles = 32u;
	cfg.maxTrafficPedestrians = 32u;

	// 7A: IDM platoon stops cleanly at Red light and resumes on Green with 0 collisions.
	{
		RoadTrafficSimulation sim;
		sim.initialize( cfg );

		TrafficIntersectionDesc interDesc{};
		interDesc.centerPosM = V3{ 66.0f, 0.0f, 0.0f };
		interDesc.boxRadiusM = 6.0f;
		interDesc.controlKind = IntersectionControlKind::TrafficSignal;
		const uint32_t interId = sim.addIntersection( interDesc );
		CHECK( interId == 0u );

		// Phase 0: group 1 green (group 0 RED for 8s); Phase 1: group 0 GREEN for 12s.
		CHECK( sim.addSignalPhase( interId, TrafficSignalPhase{ 1u << 1u, 6.0f, 1.5f, 0.5f } ) );
		CHECK( sim.addSignalPhase( interId, TrafficSignalPhase{ 1u << 0u, 12.0f, 2.0f, 1.0f } ) );

		RoadLaneDesc approach{};
		approach.startPosM = V3{ 0.0f, 0.0f, 0.0f };
		approach.endPosM = V3{ 60.0f, 0.0f, 0.0f };
		approach.speedLimitMps = 13.0f;
		approach.intersectionId = interId;
		approach.signalGroupIndex = 0u;
		const uint32_t laneIn = sim.addLane( approach );

		RoadLaneDesc exitLane{};
		exitLane.startPosM = V3{ 60.0f, 0.0f, 0.0f };
		exitLane.endPosM = V3{ 160.0f, 0.0f, 0.0f };
		exitLane.speedLimitMps = 13.0f;
		const uint32_t laneOut = sim.addLane( exitLane );
		CHECK( sim.connectLanes( laneIn, laneOut ) );

		const uint32_t v0 = sim.addVehicle( TrafficVehicleDesc{ laneIn, 24.0f, 11.0f, 12.0f, 4.5f, 2.0f, 0u } );
		const uint32_t v1 = sim.addVehicle( TrafficVehicleDesc{ laneIn, 15.0f, 11.0f, 12.0f, 4.5f, 2.0f, 0u } );
		const uint32_t v2 = sim.addVehicle( TrafficVehicleDesc{ laneIn, 6.0f, 11.0f, 12.0f, 4.5f, 2.0f, 0u } );
		CHECK( v0 != kInvalidSlot && v1 != kInvalidSlot && v2 != kInvalidSlot );

		bool anyOverlap = false;
		uint64_t allocs = 99ull;
		{
			ScopedZeroAllocProbe probe;
			// Step 7.5 seconds while signal is Red for group 0.
			for ( uint32_t s = 0u; s < 225u; ++s ) {
				sim.step( 1.0f / 30.0f );
				if ( sim.hasAnyVehicleOverlap() ) {
					anyOverlap = true;
				}
			}
			allocs = probe.allocations();
		}
		const TrafficVehicleSnapshotGpu snap0Red = sim.snapshotVehicle( v0 );
		const TrafficVehicleSnapshotGpu snap1Red = sim.snapshotVehicle( v1 );
		const TrafficVehicleSnapshotGpu snap2Red = sim.snapshotVehicle( v2 );
		CHECK( allocs == 0ull );
		CHECK( !anyOverlap );
		CHECK( sim.signalColorForGroup( interId, 0u ) == SignalPhaseColor::Red );
		CHECK( snap0Red.laneId == laneIn );
		CHECK( snap0Red.distanceAlongLaneM <= 60.0f - cfg.signalStopMarginM + 0.05f );
		CHECK( snap0Red.speedMps < 0.1f );
		CHECK( snap1Red.speedMps < 0.1f );
		CHECK( snap2Red.speedMps < 0.1f );
		CHECK( unpackVehicleState( snap0Red.vehicleStateAndFlags ) == VehicleState::StoppingForSignal );

		// Continue stepping across phase switch to Green -> all 3 cars resume and cross!
		for ( uint32_t s = 0u; s < 330u; ++s ) {
			sim.step( 1.0f / 30.0f );
			if ( sim.hasAnyVehicleOverlap() ) {
				anyOverlap = true;
			}
		}
		CHECK( !anyOverlap );
		CHECK( sim.snapshotVehicle( v0 ).laneId == laneOut );
		CHECK( sim.snapshotVehicle( v1 ).laneId == laneOut );
		CHECK( sim.snapshotVehicle( v2 ).laneId == laneOut );
		CHECK( sim.snapshotVehicle( v0 ).speedMps > 6.0f );
	}

	// 7B: MOBIL safe lane change overtakes slow blocker without collision.
	{
		RoadTrafficSimulation sim;
		sim.initialize( cfg );

		RoadLaneDesc rightLane{};
		rightLane.startPosM = V3{ 0.0f, 0.0f, 0.0f };
		rightLane.endPosM = V3{ 180.0f, 0.0f, 0.0f };
		rightLane.speedLimitMps = 15.0f;
		const uint32_t laneR = sim.addLane( rightLane );

		RoadLaneDesc leftLane = rightLane;
		leftLane.startPosM = V3{ 0.0f, 3.5f, 0.0f };
		leftLane.endPosM = V3{ 180.0f, 3.5f, 0.0f };
		const uint32_t laneL = sim.addLane( leftLane );
		sim.setAdjacentLanes( laneL, laneR );

		const uint32_t slowCar =
			sim.addVehicle( TrafficVehicleDesc{ laneR, 35.0f, 3.0f, 3.0f, 4.5f, 2.0f, 0u } );
		const uint32_t fastCar =
			sim.addVehicle( TrafficVehicleDesc{ laneR, 14.0f, 13.0f, 14.0f, 4.5f, 2.0f, 0u } );

		bool anyOverlap = false;
		for ( uint32_t s = 0u; s < 240u; ++s ) {
			sim.step( 1.0f / 30.0f );
			if ( sim.hasAnyVehicleOverlap() ) {
				anyOverlap = true;
			}
		}
		const TrafficVehicleSnapshotGpu sf = sim.snapshotVehicle( fastCar );
		const TrafficVehicleSnapshotGpu ss = sim.snapshotVehicle( slowCar );
		CHECK( !anyOverlap );
		CHECK( sf.laneId == laneL );
		CHECK( sf.distanceAlongLaneM > ss.distanceAlongLaneM + 8.0f );

		// MOBIL safety check: oncoming fast follower occupying adjacent lane blocks unsafe cut-off.
		RoadTrafficSimulation blockedSim;
		blockedSim.initialize( cfg );
		const uint32_t bLaneR = blockedSim.addLane( rightLane );
		const uint32_t bLaneL = blockedSim.addLane( leftLane );
		blockedSim.setAdjacentLanes( bLaneL, bLaneR );
		(void)blockedSim.addVehicle( TrafficVehicleDesc{ bLaneR, 35.0f, 3.0f, 3.0f, 4.5f, 2.0f, 0u } );
		const uint32_t ego =
			blockedSim.addVehicle( TrafficVehicleDesc{ bLaneR, 18.0f, 10.0f, 14.0f, 4.5f, 2.0f, 0u } );
		(void)blockedSim.addVehicle( TrafficVehicleDesc{ bLaneL, 17.0f, 15.0f, 15.0f, 4.5f, 2.0f, 0u } );
		blockedSim.step( 1.0f / 30.0f );
		CHECK( blockedSim.snapshotVehicle( ego ).laneId == bLaneR );
		CHECK( !blockedSim.hasAnyVehicleOverlap() );
	}

	// 7C: All-Way Stop intersection reservation: perpendicular streams clear with 0 deadlock & 0 overlap.
	{
		RoadTrafficSimulation sim;
		sim.initialize( cfg );

		TrafficIntersectionDesc stopDesc{};
		stopDesc.centerPosM = V3{ 0.0f, 0.0f, 0.0f };
		stopDesc.boxRadiusM = 6.0f;
		stopDesc.controlKind = IntersectionControlKind::AllWayStop;
		const uint32_t stopId = sim.addIntersection( stopDesc );

		RoadLaneDesc eastIn{};
		eastIn.startPosM = V3{ -46.0f, 0.0f, 0.0f };
		eastIn.endPosM = V3{ -6.0f, 0.0f, 0.0f };
		eastIn.intersectionId = stopId;
		const uint32_t lEastIn = sim.addLane( eastIn );

		RoadLaneDesc eastOut{};
		eastOut.startPosM = V3{ -6.0f, 0.0f, 0.0f };
		eastOut.endPosM = V3{ 60.0f, 0.0f, 0.0f };
		const uint32_t lEastOut = sim.addLane( eastOut );
		CHECK( sim.connectLanes( lEastIn, lEastOut ) );

		RoadLaneDesc northIn{};
		northIn.startPosM = V3{ 0.0f, -46.0f, 0.0f };
		northIn.endPosM = V3{ 0.0f, -6.0f, 0.0f };
		northIn.intersectionId = stopId;
		const uint32_t lNorthIn = sim.addLane( northIn );

		RoadLaneDesc northOut{};
		northOut.startPosM = V3{ 0.0f, -6.0f, 0.0f };
		northOut.endPosM = V3{ 0.0f, 60.0f, 0.0f };
		const uint32_t lNorthOut = sim.addLane( northOut );
		CHECK( sim.connectLanes( lNorthIn, lNorthOut ) );

		const uint32_t e0 = sim.addVehicle( TrafficVehicleDesc{ lEastIn, 22.0f, 8.0f, 10.0f, 4.5f, 2.0f, 0u } );
		const uint32_t e1 = sim.addVehicle( TrafficVehicleDesc{ lEastIn, 10.0f, 8.0f, 10.0f, 4.5f, 2.0f, 0u } );
		const uint32_t n0 =
			sim.addVehicle( TrafficVehicleDesc{ lNorthIn, 22.0f, 8.0f, 10.0f, 4.5f, 2.0f, 0u } );
		const uint32_t n1 =
			sim.addVehicle( TrafficVehicleDesc{ lNorthIn, 10.0f, 8.0f, 10.0f, 4.5f, 2.0f, 0u } );

		bool anyOverlap = false;
		uint64_t allocs = 99ull;
		{
			ScopedZeroAllocProbe probe;
			for ( uint32_t s = 0u; s < 900u; ++s ) {
				sim.step( 1.0f / 30.0f );
				if ( sim.hasAnyVehicleOverlap() ) {
					anyOverlap = true;
				}
			}
			allocs = probe.allocations();
		}
		CHECK( allocs == 0ull );
		CHECK( !anyOverlap );
		CHECK( sim.snapshotVehicle( e0 ).laneId == lEastOut );
		CHECK( sim.snapshotVehicle( e1 ).laneId == lEastOut );
		CHECK( sim.snapshotVehicle( n0 ).laneId == lNorthOut );
		CHECK( sim.snapshotVehicle( n1 ).laneId == lNorthOut );
	}

	// 7D: Crosswalk yielding to pedestrians.
	{
		RoadTrafficSimulation sim;
		sim.initialize( cfg );

		RoadLaneDesc laneDesc{};
		laneDesc.startPosM = V3{ 0.0f, 0.0f, 0.0f };
		laneDesc.endPosM = V3{ 80.0f, 0.0f, 0.0f };
		laneDesc.crosswalkDistM = 36.0f;
		laneDesc.crosswalkHalfWidthM = 2.0f;
		const uint32_t lane = sim.addLane( laneDesc );

		const uint32_t car = sim.addVehicle( TrafficVehicleDesc{ lane, 8.0f, 10.0f, 12.0f, 4.5f, 2.0f, 0u } );
		const uint32_t ped = sim.addPedestrian(
			TrafficPedestrian{ V3{ 36.0f, 0.0f, 0.0f }, V3{ 0.0f, 0.0f, 0.0f }, 0.4f, true } );

		for ( uint32_t s = 0u; s < 180u; ++s ) {
			sim.step( 1.0f / 30.0f );
		}
		const TrafficVehicleSnapshotGpu snapYield = sim.snapshotVehicle( car );
		const float cwStopLine = 36.0f - 2.0f - cfg.crosswalkYieldMarginM;
		CHECK( snapYield.distanceAlongLaneM <= cwStopLine + 0.05f );
		CHECK( snapYield.speedMps < 0.1f );
		CHECK( unpackVehicleState( snapYield.vehicleStateAndFlags ) == VehicleState::YieldingCrosswalk );

		// Pedestrian clears crosswalk -> car resumes smoothly.
		sim.setPedestrianPosition( ped, V3{ 36.0f, 12.0f, 0.0f }, true );
		for ( uint32_t s = 0u; s < 180u; ++s ) {
			sim.step( 1.0f / 30.0f );
		}
		CHECK( sim.snapshotVehicle( car ).distanceAlongLaneM > 48.0f );
		CHECK( sim.snapshotVehicle( car ).speedMps > 5.0f );
	}

	std::cout << "[PASS] 7. Road/Pedestrian Traffic: IDM red/green, MOBIL lane-change, AllWayStop FIFO, "
				 "crosswalk yield\n";
}

// 8. Strategic Theater AI Director: influence diffusion, reinforcements, supply-cut, flank, encircle, retreat.
void testStrategicTheaterDirector() {
	using namespace engine::ai::crowds;
	using engine::core::V3;

	CrowdsSwarmsAndMultiModalNavConfig cfg{};
	cfg.maxStrategicSectors = 16u;
	cfg.maxStrategicSquads = 16u;

	// 8A: Influence diffusion + routing reinforcements + dynamic supply-line cut detection.
	{
		StrategicTheaterDirector dir;
		dir.initialize( cfg );

		const uint32_t depot = dir.addSector(
			StrategicSectorDesc{ V3{ 0.0f, 0.0f, 0.0f }, 1u, true, 3.0f, 0.5f, 10.0f, 0.0f, 1.0f } );
		const uint32_t bridge = dir.addSector(
			StrategicSectorDesc{ V3{ 50.0f, 0.0f, 0.0f }, 1u, false, 2.0f, 0.3f, 2.0f, 0.0f, 0.5f } );
		const uint32_t front = dir.addSector(
			StrategicSectorDesc{ V3{ 100.0f, 0.0f, 0.0f }, 1u, false, 4.0f, 0.4f, 4.0f, 22.0f, 0.5f } );
		const uint32_t quiet = dir.addSector(
			StrategicSectorDesc{ V3{ 50.0f, 50.0f, 0.0f }, 1u, false, 1.0f, 0.2f, 2.0f, 0.0f, 0.2f } );
		CHECK( dir.connectSectors( depot, bridge ) );
		CHECK( dir.connectSectors( bridge, front ) );
		CHECK( dir.connectSectors( bridge, quiet ) );

		const uint32_t reserveSquad = dir.addSquad( StrategicSquadDesc{ 1u, bridge, 12.0f, 1.2f, false } );

		uint64_t allocs = 99ull;
		{
			ScopedZeroAllocProbe probe;
			for ( uint32_t s = 0u; s < 6u; ++s ) {
				dir.step( 0.5f, 1u );
			}
			allocs = probe.allocations();
		}
		CHECK( allocs == 0ull );
		CHECK( dir.sectorInfluence( front, StrategicInfluenceLayer::Threat ) > 10.0f );
		CHECK( dir.sectorInfluence( bridge, StrategicInfluenceLayer::Threat ) > 1.0f );
		CHECK( dir.sectorInfluence( depot, StrategicInfluenceLayer::Supply ) > 0.95f );
		CHECK( !dir.isSectorSupplyCut( front ) );

		const StrategicOrder reinfOrder = dir.squadOrder( reserveSquad );
		CHECK( reinfOrder.kind == StrategicOrderKind::Reinforce );
		CHECK( reinfOrder.targetSectorId == front );

		// Enemy captures Bridge sector -> severs supply line from Depot to Front & Quiet!
		const float supplyBeforeCut = dir.sectorInfluence( front, StrategicInfluenceLayer::Supply );
		dir.setSectorOwner( bridge, 2u );
		dir.setSectorEnemyStrength( bridge, 18.0f );
		const uint32_t depotSquad = dir.addSquad( StrategicSquadDesc{ 1u, depot, 15.0f, 1.2f, false } );
		dir.step( 0.5f, 1u );
		CHECK( dir.isSectorSupplyCut( front ) );
		CHECK( dir.isSectorSupplyCut( quiet ) );
		const SupplyCutReport rep = dir.supplyCutReport( front );
		CHECK( rep.newlyCutThisStep );
		CHECK( rep.severedNeighborId == bridge );

		for ( uint32_t s = 0u; s < 5u; ++s ) {
			dir.step( 0.5f, 1u );
		}
		CHECK( dir.sectorInfluence( front, StrategicInfluenceLayer::Supply ) < supplyBeforeCut );
		const StrategicOrder reconn = dir.squadOrder( depotSquad );
		CHECK( reconn.kind == StrategicOrderKind::ReconnectSupply );
		CHECK( reconn.targetSectorId == bridge );
	}

	// 8B: Flank, Encircle, and Retreat orders.
	{
		StrategicTheaterDirector dir;
		dir.initialize( cfg );

		// Enemy at (50, 0), Friendly garrison engaging from West (0, 0), Mobile flanker North (50, 50),
		// two extra enemy escape routes East (100, 0) and South (50, -50) so Flank wins first.
		const uint32_t enemyCenter = dir.addSector(
			StrategicSectorDesc{ V3{ 50.0f, 0.0f, 0.0f }, 2u, false, 3.0f, 0.2f, 0.0f, 10.0f, 0.5f } );
		const uint32_t westFriendly = dir.addSector(
			StrategicSectorDesc{ V3{ 0.0f, 0.0f, 0.0f }, 1u, true, 1.0f, 0.2f, 10.0f, 0.0f, 1.0f } );
		const uint32_t northFriendly = dir.addSector(
			StrategicSectorDesc{ V3{ 50.0f, 50.0f, 0.0f }, 1u, false, 1.0f, 0.2f, 2.0f, 0.0f, 1.0f } );
		const uint32_t eastEscape = dir.addSector(
			StrategicSectorDesc{ V3{ 100.0f, 0.0f, 0.0f }, 2u, false, 1.0f, 0.1f, 0.0f, 2.0f, 0.0f } );
		const uint32_t southEscape = dir.addSector(
			StrategicSectorDesc{ V3{ 50.0f, -50.0f, 0.0f }, 2u, false, 1.0f, 0.1f, 0.0f, 2.0f, 0.0f } );
		CHECK( dir.connectSectors( enemyCenter, westFriendly ) );
		CHECK( dir.connectSectors( enemyCenter, northFriendly ) );
		CHECK( dir.connectSectors( enemyCenter, eastEscape ) );
		CHECK( dir.connectSectors( enemyCenter, southEscape ) );
		CHECK( dir.connectSectors( northFriendly, westFriendly ) );
		CHECK( dir.connectSectors( northFriendly, eastEscape ) );

		const uint32_t flankSquad = dir.addSquad( StrategicSquadDesc{ 1u, northFriendly, 12.0f, 1.6f, false } );
		dir.step( 0.5f, 1u );
		CHECK( dir.squadOrder( flankSquad ).kind == StrategicOrderKind::Flank );
		CHECK( dir.squadOrder( flankSquad ).targetSectorId == enemyCenter );

		// Capture South escape with holding garrison -> only East remains open -> triggers Encircle!
		dir.setSectorOwner( southEscape, 1u );
		dir.setSectorEnemyStrength( southEscape, 0.0f );
		(void)dir.addSquad( StrategicSquadDesc{ 1u, southEscape, 10.0f, 1.0f, true } );
		dir.step( 0.5f, 1u );
		CHECK( dir.squadOrder( flankSquad ).kind == StrategicOrderKind::Encircle );
		CHECK( dir.squadOrder( flankSquad ).targetSectorId == eastEscape );

		// Massive enemy counterattack hits northFriendly (> 3x overmatch) -> triggers Retreat to westFriendly!
		dir.setSectorEnemyStrength( northFriendly, 50.0f );
		dir.step( 0.5f, 1u );
		CHECK( dir.squadOrder( flankSquad ).kind == StrategicOrderKind::Retreat );
		CHECK( dir.squadOrder( flankSquad ).targetSectorId == westFriendly );
	}

	std::cout
		<< "[PASS] 8. Strategic Theater Director: diffusion, reinforce, supply-cut, flank, encircle, retreat\n";
}

// 9. 3D Aerial/Underwater Sparse Octree A* avoiding 3D obstacles.
void test3DSparseOctreeAerialAndUnderwaterNav() {
	using namespace engine::ai::crowds;
	using engine::core::V3;

	CrowdsSwarmsAndMultiModalNavConfig cfg{};
	cfg.octreeWorldExtentM = 128.0f;
	cfg.octreeMaxDepth = 5u; // 4m finest leaf
	cfg.octreeMaxNodes = 16384u;

	MultiModalNavigation3D nav;
	nav.initialize( cfg, V3{ 0.0f, 0.0f, 0.0f } );

	// 9A: Aerial 3D flight over/around a 3D wall obstacle.
	const V3 wallMin{ 56.0f, 20.0f, 0.0f };
	const V3 wallMax{ 72.0f, 108.0f, 48.0f };
	CHECK( nav.markOctreeBoxMedium( wallMin, wallMax, OctreeMedium::SolidObstacle ) == NavErrorCode::Ok );
	CHECK( nav.octreeNodeCount() < 32768u ); // Genuinely sparse (far fewer than 32^3 dense voxels).

	const V3 startAir{ 20.0f, 64.0f, 16.0f };
	const V3 goalAir{ 108.0f, 64.0f, 16.0f };
	std::array<V3, 128> airWaypoints{};
	uint32_t airCount = 0u;
	float airLen = 0.0f;
	NavErrorCode airRes = NavErrorCode::Unreachable;
	uint64_t airAllocs = 99ull;
	{
		ScopedZeroAllocProbe probe;
		airRes = nav.findPath3D( startAir, goalAir, kOctreeMediumAir, 0.5f, airWaypoints, airCount, airLen );
		airAllocs = probe.allocations();
	}
	CHECK( airAllocs == 0ull );
	CHECK( airRes == NavErrorCode::Ok );
	CHECK( airCount >= 3u );
	CHECK( airLen > detail::dist3( startAir, goalAir ) );

	bool hitWall = false;
	bool clearedOverOrAround = false;
	for ( uint32_t seg = 1u; seg < airCount; ++seg ) {
		const V3 a = airWaypoints[seg - 1u];
		const V3 b = airWaypoints[seg];
		CHECK( isFiniteV3( a ) && isFiniteV3( b ) );
		for ( uint32_t s = 0u; s <= 40u; ++s ) {
			const float t = static_cast<float>( s ) / 40.0f;
			const V3 p{ a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t, a.z + ( b.z - a.z ) * t };
			if ( p.x > wallMin.x + 0.1f && p.x < wallMax.x - 0.1f && p.y > wallMin.y + 0.1f &&
				 p.y < wallMax.y - 0.1f && p.z > wallMin.z + 0.1f && p.z < wallMax.z - 0.1f ) {
				hitWall = true;
			}
			if ( p.x >= wallMin.x && p.x <= wallMax.x &&
				 ( p.z >= wallMax.z || p.y <= wallMin.y || p.y >= wallMax.y ) ) {
				clearedOverOrAround = true;
			}
			CHECK( nav.sampleOctreeMedium( p ) == OctreeMedium::Air );
		}
	}
	CHECK( !hitWall );
	CHECK( clearedOverOrAround );

	// 9B: Underwater swimming/diving path avoiding a 3D submerged reef while staying below surface.
	nav.resetOctree( OctreeMedium::Air );
	CHECK( nav.setWaterSurfaceZ( 64.0f ) == NavErrorCode::Ok );
	const V3 reefMin{ 56.0f, 36.0f, 0.0f };
	const V3 reefMax{ 72.0f, 92.0f, 40.0f };
	CHECK( nav.markOctreeBoxMedium( reefMin, reefMax, OctreeMedium::SolidObstacle ) == NavErrorCode::Ok );

	const V3 startWater{ 20.0f, 64.0f, 20.0f };
	const V3 goalWater{ 108.0f, 64.0f, 20.0f };
	std::array<V3, 128> waterWaypoints{};
	uint32_t waterCount = 0u;
	float waterLen = 0.0f;
	NavErrorCode waterRes = NavErrorCode::Unreachable;
	uint64_t waterAllocs = 99ull;
	{
		ScopedZeroAllocProbe probe;
		waterRes = nav.findPath3D( startWater, goalWater, kOctreeMediumWater, 0.5f, waterWaypoints, waterCount,
								   waterLen );
		waterAllocs = probe.allocations();
	}
	CHECK( waterAllocs == 0ull );
	CHECK( waterRes == NavErrorCode::Ok );
	CHECK( waterCount >= 3u );
	for ( uint32_t seg = 1u; seg < waterCount; ++seg ) {
		const V3 a = waterWaypoints[seg - 1u];
		const V3 b = waterWaypoints[seg];
		for ( uint32_t s = 0u; s <= 32u; ++s ) {
			const float t = static_cast<float>( s ) / 32.0f;
			const V3 p{ a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t, a.z + ( b.z - a.z ) * t };
			CHECK( p.z <= 64.0f );
			CHECK( nav.sampleOctreeMedium( p ) == OctreeMedium::Water );
		}
	}

	// Swimmer cannot enter Air goal -> GoalBlocked.
	CHECK( nav.findPath3D( startWater, V3{ 108.0f, 64.0f, 90.0f }, kOctreeMediumWater, 0.5f, waterWaypoints,
						   waterCount, waterLen ) == NavErrorCode::GoalBlocked );

	std::cout << "[PASS] 9. 3D Sparse Octree A*: aerial wall-bypass (" << airCount << " wp, " << airLen
			  << " m) & underwater reef-bypass (" << waterCount << " wp, " << waterLen << " m), 0 allocs\n";
}

// 10. Unified Multi-Modal Off-Mesh Graph respecting agent capability bitmasks & traversal costs.
void testMultiModalCapabilityMaskedNav() {
	using namespace engine::ai::crowds;
	using engine::core::V3;

	CrowdsSwarmsAndMultiModalNavConfig cfg{};
	MultiModalNavigation3D nav;
	nav.initialize( cfg );
	const ModalityCostProfile profile = ModalityCostProfile::fromConfig( cfg );

	const uint32_t nStart = nav.addMultiModalNode( V3{ 0.0f, 0.0f, 0.0f }, NavModality::GroundWalk );
	const uint32_t nBridgeMid = nav.addMultiModalNode( V3{ 60.0f, 50.0f, 0.0f }, NavModality::GroundWalk );
	const uint32_t nLadderTop = nav.addMultiModalNode( V3{ 10.0f, 0.0f, 10.0f }, NavModality::LedgeClimb );
	const uint32_t nWallEnd = nav.addMultiModalNode( V3{ 25.0f, 0.0f, 10.0f }, NavModality::WallRun );
	const uint32_t nCanalMid = nav.addMultiModalNode( V3{ 18.0f, -10.0f, -2.0f }, NavModality::Swim );
	const uint32_t nGoal = nav.addMultiModalNode( V3{ 35.0f, 0.0f, 12.0f }, NavModality::GroundWalk );
	const uint32_t nGarage = nav.addMultiModalNode( V3{ 4.0f, 10.0f, 0.0f }, NavModality::GroundWalk );
	const uint32_t nDropoff = nav.addMultiModalNode( V3{ 33.0f, 10.0f, 12.0f }, NavModality::GroundWalk );

	// Long ground detour (cost ~120).
	CHECK( nav.addMultiModalEdge(
		MultiModalEdgeDesc{ nStart, nBridgeMid, NavModality::GroundWalk, 0u, 60.0f, 20.0f, 1.0f, true } ) );
	CHECK( nav.addMultiModalEdge(
		MultiModalEdgeDesc{ nBridgeMid, nGoal, NavModality::GroundWalk, 0u, 60.0f, 20.0f, 1.0f, true } ) );
	// Parkour climb + wall-run + ledge shortcut (cost ~52).
	CHECK( nav.addMultiModalEdge(
		MultiModalEdgeDesc{ nStart, nLadderTop, NavModality::LadderClimb, 0u, 12.0f, 4.0f, 0.8f, false } ) );
	CHECK( nav.addMultiModalEdge(
		MultiModalEdgeDesc{ nLadderTop, nWallEnd, NavModality::WallRun, 0u, 15.0f, 3.0f, 0.8f, false } ) );
	CHECK( nav.addMultiModalEdge(
		MultiModalEdgeDesc{ nWallEnd, nGoal, NavModality::LedgeClimb, 0u, 10.0f, 3.0f, 0.8f, false } ) );
	// Amphibious swim + dive shortcut (cost ~64).
	CHECK( nav.addMultiModalEdge(
		MultiModalEdgeDesc{ nStart, nCanalMid, NavModality::Swim, 0u, 15.0f, 8.0f, 1.0f, false } ) );
	CHECK( nav.addMultiModalEdge(
		MultiModalEdgeDesc{ nCanalMid, nGoal, NavModality::Dive, 0u, 12.0f, 6.0f, 1.0f, false } ) );
	// Vehicle embark -> fast road -> disembark (cost ~13.6).
	CHECK( nav.addMultiModalEdge(
		MultiModalEdgeDesc{ nStart, nGarage, NavModality::VehicleEmbark, 0u, 2.0f, 1.0f, 1.0f, false } ) );
	CHECK( nav.addMultiModalEdge(
		MultiModalEdgeDesc{ nGarage, nDropoff, NavModality::GroundWalk, 0u, 10.0f, 2.0f, 2.5f, false } ) );
	CHECK( nav.addMultiModalEdge(
		MultiModalEdgeDesc{ nDropoff, nGoal, NavModality::VehicleDisembark, 0u, 2.0f, 1.0f, 1.0f, false } ) );
	// Portal jump shortcut (cost = 8.0 * 0.5 = 4.0).
	CHECK( nav.addMultiModalEdge(
		MultiModalEdgeDesc{ nStart, nGoal, NavModality::PortalJump, 0u, 8.0f, 0.2f, 0.5f, false } ) );

	std::array<MultiModalPathStepGpu, 32> steps{};
	uint32_t count = 0u;
	float cost = 0.0f;

	auto hasModality = [&]( NavModality target ) noexcept {
		for ( uint32_t i = 1u; i < count; ++i ) {
			if ( unpackModality( steps[i].modalityAndFlags ) == target ) {
				return true;
			}
		}
		return false;
	};

	uint64_t queryAllocs = 99ull;
	{
		ScopedZeroAllocProbe probe;

		// 1) Pedestrian: GroundWalk only -> must take 120m bridge detour.
		CHECK( nav.findMultiModalPath( nStart, nGoal, kNavCapPedestrian, 0.5f, profile, steps, count, cost ) ==
			   NavErrorCode::Ok );
		CHECK( count == 3u );
		CHECK( steps[1].nodeId == nBridgeMid );
		CHECK_NEAR( cost, 120.0f, 1e-3f );

		// 2) Parkour agent: uses LadderClimb + WallRun + LedgeClimb.
		CHECK( nav.findMultiModalPath( nStart, nGoal, kNavCapParkour, 0.5f, profile, steps, count, cost ) ==
			   NavErrorCode::Ok );
		CHECK( hasModality( NavModality::LadderClimb ) );
		CHECK( hasModality( NavModality::WallRun ) );
		CHECK( hasModality( NavModality::LedgeClimb ) );
		CHECK( cost < 60.0f );

		// 3) Amphibious agent: uses Swim + Dive.
		CHECK( nav.findMultiModalPath( nStart, nGoal, kNavCapAmphibious, 0.5f, profile, steps, count, cost ) ==
			   NavErrorCode::Ok );
		CHECK( hasModality( NavModality::Swim ) );
		CHECK( hasModality( NavModality::Dive ) );
		CHECK( cost < 70.0f );

		// 4) Vehicle driver: uses VehicleEmbark + GroundWalk + VehicleDisembark.
		CHECK( nav.findMultiModalPath( nStart, nGoal, kNavCapVehicle, 0.5f, profile, steps, count, cost ) ==
			   NavErrorCode::Ok );
		CHECK( hasModality( NavModality::VehicleEmbark ) );
		CHECK( hasModality( NavModality::VehicleDisembark ) );
		CHECK( cost < 20.0f );

		// 5) Portal-capable agent: picks PortalJump directly (cost 4.0).
		CHECK( nav.findMultiModalPath( nStart, nGoal, kNavCapGroundWalk | kNavCapPortalJump, 0.4f, profile,
									   steps, count, cost ) == NavErrorCode::Ok );
		CHECK( count == 2u );
		CHECK( hasModality( NavModality::PortalJump ) );
		CHECK_NEAR( cost, 4.0f, 1e-3f );

		// 6) Agent with no capabilities -> Unreachable.
		CHECK( nav.findMultiModalPath( nStart, nGoal, kNavCapNone, 0.4f, profile, steps, count, cost ) ==
			   NavErrorCode::Unreachable );

		// 7) Oversized agent clearance blocks narrow 0.8m parkour ledges -> falls back to bridge (1.0m).
		CHECK( nav.findMultiModalPath( nStart, nGoal, kNavCapParkour, 0.95f, profile, steps, count, cost ) ==
			   NavErrorCode::Ok );
		CHECK( steps[1].nodeId == nBridgeMid );

		queryAllocs = probe.allocations();
	}
	CHECK( queryAllocs == 0ull );
	std::cout << "[PASS] 10. Multi-modal nav: Pedestrian/Parkour/Amphibious/Vehicle/Portal masks & clearance, "
				 "0 allocs\n";
}

// 11. Adversarial NaN/Inf, negative/zero dt, and unified facade integration.
void testAdversarialNaNAndFacadeIntegration() {
	using namespace engine::ai::crowds;
	using engine::core::V3;

	CrowdsSwarmsAndMultiModalNavConfig cfg{};
	cfg.maxCrowdAgents = 32u;
	cfg.crowdHashBuckets = 128u;
	cfg.maxRoadLanes = 8u;
	cfg.maxTrafficVehicles = 8u;
	cfg.maxStrategicSectors = 8u;
	cfg.maxStrategicSquads = 8u;
	cfg.octreeMaxNodes = 512u;

	CrowdsSwarmsAndMultiModalNavWorld world( cfg );
	CHECK( world.isReady() );

	const float nanVal = std::numeric_limits<float>::quiet_NaN();
	const float infVal = std::numeric_limits<float>::infinity();

	CrowdAgentSpawnDesc badAgent{};
	badAgent.posM = V3{ nanVal, infVal, -infVal };
	badAgent.velMps = V3{ nanVal, 0.0f, 0.0f };
	badAgent.prefVelMps = V3{ infVal, nanVal, 0.0f };
	badAgent.radiusM = nanVal;
	badAgent.panic01 = nanVal;
	badAgent.flags = kAgentFlagActive | kAgentFlagPedestrian;
	const uint32_t aSlot = world.crowd().addAgent( badAgent );
	CHECK( aSlot == 0u );

	// Zero, negative, and NaN dt must be harmless no-ops.
	world.step( 0.0f, 1u, 1u, true );
	world.step( -0.5f, 1u, 1u, true );
	world.step( nanVal, 1u, 1u, true );
	world.step( infVal, 1u, 1u, true );
	world.step( 1.0f / 60.0f, 1u, 1u, true );

	CHECK( isFiniteV3( world.crowd().agentPosition( aSlot ) ) );
	CHECK( isFiniteV3( world.crowd().agentVelocity( aSlot ) ) );
	CHECK( std::isfinite( world.crowd().agentPanic( aSlot ) ) );

	std::array<V3, 8> wp{};
	uint32_t wpCnt = 0u;
	float wpLen = 0.0f;
	CHECK( world.navigation().findPath3D( V3{ nanVal, 0.0f, 0.0f }, V3{ 10.0f, 10.0f, 10.0f }, kOctreeMediumAir,
										  0.5f, wp, wpCnt, wpLen ) == NavErrorCode::InvalidCoordinates );

	std::cout << "[PASS] 11. Adversarial NaN/Inf/dt resilience + unified world facade integration\n";
}

} // namespace

int main() {
	testAbiAndMetalGpu();
	testMirroredConfigAndNegativeOverrides();
	testZeroCostOptInAndDisabledLifecycle();
	testMassiveCrowd10kZeroAllocPerfAndDeterminism();
	testAntipodalOrcaCircleZeroInterpenetration();
	testContinuumFlowFieldAnd3DBoidsPredatorPanicWave();
	testRoadTrafficSimulation();
	testStrategicTheaterDirector();
	test3DSparseOctreeAerialAndUnderwaterNav();
	testMultiModalCapabilityMaskedNav();
	testAdversarialNaNAndFacadeIntegration();

	if ( gFailures != 0 ) {
		std::cerr << "[FAIL] CrowdsSwarmsAndMultiModalNavTest completed with " << gFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "[OK] All CrowdsSwarmsAndMultiModalNavTest suites passed (0 failures).\n";
	return 0;
}
