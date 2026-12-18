// Verification suite for OrraMetal's Load-Bearing Procedural Architecture & Structural Equilibrium Engine:
//   - OrraMetal/Engine/World/Architecture/LoadBearingArchitecture.h
//   - OrraMetal/Engine/World/Architecture/LoadBearingArchitecture.hpp
//   - OrraMetal/Engine/Config/World/Architecture/load_bearing_architecture_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.hpp"
#include "Engine/World/Architecture/LoadBearingArchitecture.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <sstream>
#include <string>
#include <utility>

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

bool verifyAllFinite( const engine::world::architecture::LoadBearingArchitectureEngine& eng ) {
	using namespace engine::world::architecture;
	for ( const StructuralNode& n : eng.nodes() ) {
		if ( !std::isfinite( n.posM[0] ) || !std::isfinite( n.posM[1] ) || !std::isfinite( n.posM[2] ) ||
			 !std::isfinite( n.appliedLoadN ) || !std::isfinite( n.reactionVerticalN ) ) {
			return false;
		}
	}
	for ( const StructuralMember& m : eng.members() ) {
		if ( !std::isfinite( m.lengthM ) || !std::isfinite( m.areaM2 ) ||
			 !std::isfinite( m.sectionModulusM3 ) || !std::isfinite( m.momentOfInertiaM4 ) ||
			 !std::isfinite( m.selfMassKg ) || !std::isfinite( m.superimposedLoadN ) ||
			 !std::isfinite( m.decayKtFactor ) || !std::isfinite( m.integrity01 ) ||
			 !std::isfinite( m.axialForceN ) || !std::isfinite( m.shearForceN ) ||
			 !std::isfinite( m.bendingMomentNm ) || !std::isfinite( m.utilization ) ||
			 !std::isfinite( m.archThrustN ) || !std::isfinite( m.cantileverLeverM ) ) {
			return false;
		}
	}
	for ( const StructuralCollapseEvent& ev : eng.collapseEvents() ) {
		if ( !std::isfinite( ev.worldPosM[0] ) || !std::isfinite( ev.worldPosM[1] ) ||
			 !std::isfinite( ev.worldPosM[2] ) || !std::isfinite( ev.massKg ) ||
			 !std::isfinite( ev.fractureEnergyJ ) || !std::isfinite( ev.peakUtilization ) ||
			 !std::isfinite( ev.decayKtAtFailure ) || !std::isfinite( ev.impulseNs[0] ) ||
			 !std::isfinite( ev.impulseNs[1] ) || !std::isfinite( ev.impulseNs[2] ) ||
			 !std::isfinite( ev.linearVelMps[0] ) || !std::isfinite( ev.linearVelMps[1] ) ||
			 !std::isfinite( ev.linearVelMps[2] ) || !std::isfinite( ev.angularVelRadS[0] ) ||
			 !std::isfinite( ev.angularVelRadS[1] ) || !std::isfinite( ev.angularVelRadS[2] ) ) {
			return false;
		}
	}
	const StructuralSolveSummary& s = eng.lastSummary();
	return std::isfinite( s.maxUtilization ) && std::isfinite( s.maxLoadBearingUtilization ) &&
		   std::isfinite( s.totalGravityLoadN ) && std::isfinite( s.totalFoundationReactionN ) &&
		   std::isfinite( s.equilibriumResidualRatio );
}

// 1. POD ABI sizes + live Apple Silicon Metal 3.1 GPU round-trip & CPU==GPU parity.
void testPodAbiAndMetalGpuRoundTrip() {
	using namespace engine::world::architecture;

	static_assert( sizeof( ArchitectureMaterialProps ) == 32u );
	static_assert( sizeof( StructuralNode ) == 32u );
	static_assert( sizeof( StructuralMember ) == 128u );
	static_assert( sizeof( StructuralCollapseEvent ) == 128u );
	static_assert( sizeof( ArchitecturalShapeCell ) == 64u );
	static_assert( sizeof( ArchitecturalRoom ) == 48u );
	static_assert( sizeof( ArchitecturalPortal ) == 48u );
	static_assert( sizeof( StreetNetworkNode ) == 32u );
	static_assert( sizeof( StreetNetworkSegment ) == 32u );
	static_assert( sizeof( CityBlockLot ) == 32u );
	static_assert( sizeof( StructuralSolveSummary ) == 64u );

	// Analytical hand-worked CPU oracle for evaluateMemberUtilizationPod.
	const ArchitectureMaterialProps stone = detail::defaultMaterialProps( ArchMatStoneMasonry );
	const ArchitectureMaterialProps steel = detail::defaultMaterialProps( ArchMatStructuralSteel );

	StructuralMember stoneTens{};
	stoneTens.role = RoleTensionCableTie;
	stoneTens.material = ArchMatStoneMasonry;
	stoneTens.flags = kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagTensionOnly;
	stoneTens.lengthM = 3.0f;
	stoneTens.widthM = 0.12f;
	stoneTens.depthM = 0.12f;
	stoneTens.areaM2 = 0.0144f;
	stoneTens.sectionModulusM3 = 0.000288f;
	stoneTens.momentOfInertiaM4 = 1.728e-5f;
	stoneTens.axialForceN = -80000.0f;
	stoneTens.decayKtFactor = 1.0f;
	stoneTens.integrity01 = 1.0f;

	uint8_t stoneMode = FailNone;
	const float uStoneTens = evaluateMemberUtilizationPod( stoneTens, stone, 1.0f, stoneMode );
	// Independent oracle: (80,000 / 0.0144) / 450,000 = 12.345679
	CHECK_NEAR( uStoneTens, 80000.0 / ( 0.0144 * 450000.0 ), 1e-4 );
	CHECK( stoneMode == FailTensileRupture );

	StructuralMember steelTens = stoneTens;
	steelTens.material = ArchMatStructuralSteel;
	uint8_t steelMode = FailNone;
	const float uSteelTens = evaluateMemberUtilizationPod( steelTens, steel, 1.0f, steelMode );
	// Independent oracle: (80,000 / 0.0144) / 355,000,000 = 0.01564945
	CHECK_NEAR( uSteelTens, 80000.0 / ( 0.0144 * 355000000.0 ), 1e-5 );
	CHECK( uSteelTens < 0.05f );

	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		CHECK( device != nil );
		if ( device == nil ) {
			return;
		}

		const auto root = engine::core::detail::discoverConfigRoot( {} );
		const auto headerPath = root / "Engine" / "World" / "Architecture" / "LoadBearingArchitecture.h";
		std::ifstream ifs( headerPath );
		CHECK( ifs.good() );
		std::ostringstream srcStream;
		std::string line;
		while ( std::getline( ifs, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			srcStream << line << "\n";
		}
		srcStream << R"METAL(
kernel void verifyLoadBearingArchAbi(
	device uint32_t* outSizes [[buffer(0)]],
	device float* outUtil [[buffer(1)]],
	device uint32_t* outModesAndHashes [[buffer(2)]],
	const device engine::world::architecture::StructuralMember* inMembers [[buffer(3)]],
	const device engine::world::architecture::ArchitectureMaterialProps* inMats [[buffer(4)]],
	uint tid [[thread_position_in_grid]] ) {
	if ( tid != 0u ) {
		return;
	}
	using namespace engine::world::architecture;
	outSizes[0] = sizeof( ArchitectureMaterialProps );
	outSizes[1] = sizeof( StructuralNode );
	outSizes[2] = sizeof( StructuralMember );
	outSizes[3] = sizeof( StructuralCollapseEvent );
	outSizes[4] = sizeof( ArchitecturalShapeCell );
	outSizes[5] = sizeof( ArchitecturalRoom );
	outSizes[6] = sizeof( ArchitecturalPortal );
	outSizes[7] = sizeof( StreetNetworkNode );
	outSizes[8] = sizeof( StreetNetworkSegment );
	outSizes[9] = sizeof( CityBlockLot );
	outSizes[10] = sizeof( StructuralSolveSummary );

	uint8_t m0 = FailNone;
	uint8_t m1 = FailNone;
	outUtil[0] = evaluateMemberUtilizationPod( inMembers[0], inMats[0], 1.0f, m0 );
	outUtil[1] = evaluateMemberUtilizationPod( inMembers[1], inMats[1], 1.0f, m1 );
	outModesAndHashes[0] = m0;
	outModesAndHashes[1] = m1;
	outModesAndHashes[2] = archPcg32( 4242ull, 7u );
	const uint64_t sm = archSplitMix64( 0x123456789ABCDEF0ull );
	outModesAndHashes[3] = uint32_t( sm & 0xFFFFFFFFull );
	outModesAndHashes[4] = uint32_t( sm >> 32u );
}
)METAL";

		NSString* sourceNs = [NSString stringWithUTF8String:srcStream.str().c_str()];
		MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
		opts.languageVersion = MTLLanguageVersion3_1;
		NSError* err = nil;
		id<MTLLibrary> lib = [device newLibraryWithSource:sourceNs options:opts error:&err];
		if ( err != nil && lib == nil ) {
			std::cerr << "[FAIL] Metal compile error: " << err.localizedDescription.UTF8String << "\n";
		}
		CHECK( lib != nil );
		if ( lib == nil ) {
			return;
		}
		id<MTLFunction> fn = [lib newFunctionWithName:@"verifyLoadBearingArchAbi"];
		CHECK( fn != nil );
		id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
		CHECK( pso != nil );
		if ( pso == nil ) {
			return;
		}

		id<MTLBuffer> sizesBuf = [device newBufferWithLength:sizeof( uint32_t ) * 16u
													 options:MTLResourceStorageModeShared];
		id<MTLBuffer> utilBuf = [device newBufferWithLength:sizeof( float ) * 4u
													options:MTLResourceStorageModeShared];
		id<MTLBuffer> metaBuf = [device newBufferWithLength:sizeof( uint32_t ) * 8u
													options:MTLResourceStorageModeShared];
		StructuralMember membersIn[2]{ stoneTens, steelTens };
		ArchitectureMaterialProps matsIn[2]{ stone, steel };
		id<MTLBuffer> memBuf = [device newBufferWithBytes:membersIn
												   length:sizeof( membersIn )
												  options:MTLResourceStorageModeShared];
		id<MTLBuffer> matBuf = [device newBufferWithBytes:matsIn
												   length:sizeof( matsIn )
												  options:MTLResourceStorageModeShared];

		id<MTLCommandQueue> queue = [device newCommandQueue];
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:sizesBuf offset:0 atIndex:0];
		[enc setBuffer:utilBuf offset:0 atIndex:1];
		[enc setBuffer:metaBuf offset:0 atIndex:2];
		[enc setBuffer:memBuf offset:0 atIndex:3];
		[enc setBuffer:matBuf offset:0 atIndex:4];
		[enc dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 1, 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* gpuSizes = static_cast<const uint32_t*>( sizesBuf.contents );
		CHECK( gpuSizes[0] == 32u );
		CHECK( gpuSizes[1] == 32u );
		CHECK( gpuSizes[2] == 128u );
		CHECK( gpuSizes[3] == 128u );
		CHECK( gpuSizes[4] == 64u );
		CHECK( gpuSizes[5] == 48u );
		CHECK( gpuSizes[6] == 48u );
		CHECK( gpuSizes[7] == 32u );
		CHECK( gpuSizes[8] == 32u );
		CHECK( gpuSizes[9] == 32u );
		CHECK( gpuSizes[10] == 64u );

		const auto* gpuUtil = static_cast<const float*>( utilBuf.contents );
		const auto* gpuMeta = static_cast<const uint32_t*>( metaBuf.contents );
		CHECK_NEAR( gpuUtil[0], uStoneTens, 1e-4 );
		CHECK_NEAR( gpuUtil[1], uSteelTens, 1e-5 );
		CHECK( gpuMeta[0] == FailTensileRupture );
		CHECK( gpuMeta[2] == archPcg32( 4242ull, 7u ) );
		const uint64_t cpuSm = archSplitMix64( 0x123456789ABCDEF0ull );
		CHECK( gpuMeta[3] == static_cast<uint32_t>( cpuSm & 0xFFFFFFFFull ) );
		CHECK( gpuMeta[4] == static_cast<uint32_t>( cpuSm >> 32u ) );
	}
	std::cout << "[PASS] POD ABI static_asserts + Metal 3.1 live GPU parity\n";
}

// 2. Strict mirrored JSON config loading, positive overrides, and negative controls.
void testMirroredConfigAndNegativeOverrides() {
	using namespace engine::core;
	using namespace engine::world::architecture;

	ConfigRegistry reg;
	auto defRes = LoadBearingArchitectureConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( !defRes ) {
		std::cerr << "[FAIL] Default config load failed: " << defRes.error().format() << "\n";
		return;
	}

	const LoadBearingArchitectureConfig& defCfg = *defRes.value();
	CHECK( defCfg.isValid() );
	CHECK( defCfg.enabled == true );
	CHECK( defCfg.strictZeroAllocSteadyState == true );
	CHECK_NEAR( defCfg.gravityMps2, 9.80665f, 1e-5f );
	CHECK_NEAR( defCfg.safetyFactorLimit, 1.0f, 1e-6f );
	CHECK( defCfg.maxRedistributionIterations == 16u );
	CHECK( defCfg.maxCascadeDepth == 8u );
	CHECK( defCfg.capacity.maxNodes == 512u );
	CHECK( defCfg.capacity.maxMembers == 1024u );
	CHECK_NEAR( defCfg.material( ArchMatStoneMasonry ).compressiveStrengthMPa, 25.0f, 1e-5f );
	CHECK_NEAR( defCfg.material( ArchMatStoneMasonry ).tensileStrengthMPa, 0.45f, 1e-5f );
	CHECK_NEAR( defCfg.material( ArchMatStructuralSteel ).tensileStrengthMPa, 355.0f, 1e-5f );

	// Positive override: verify override flows from JSON into live structural solver gravity & safety factor.
	reg.setEngineOverrideJson( "World/Architecture/LoadBearingArchitecture",
							   R"({"safety_factor_limit": 1.25, "gravity_mps2": 3.72})" );
	auto upRes = reg.reloadIfModified( "Engine/World/Architecture/LoadBearingArchitecture" );
	CHECK( static_cast<bool>( upRes ) );
	if ( upRes ) {
		CHECK( upRes.value() == ReloadStatus::Reloaded );
		const auto& ovCfg = reg.get<LoadBearingArchitectureConfig>();
		CHECK_NEAR( ovCfg.safetyFactorLimit, 1.25f, 1e-5f );
		CHECK_NEAR( ovCfg.gravityMps2, 3.72f, 1e-5f );

		LoadBearingArchitectureEngine earthEng( defCfg );
		LoadBearingArchitectureEngine marsEng( ovCfg );
		BuildingSpec spec{};
		CHECK( earthEng.generateBuilding( spec ) == ArchErrNone );
		CHECK( marsEng.generateBuilding( spec ) == ArchErrNone );
		CHECK( marsEng.lastSummary().totalGravityLoadN < earthEng.lastSummary().totalGravityLoadN * 0.85f );
	}

	// Negative controls: rejected patches must fail with typed errors and leave valid state intact.
	const std::pair<const char*, ConfigErrorCode> badPatches[] = {
		{ R"({"unknown_field_typo": true})", ConfigErrorCode::UnknownKey },
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"safety_factor_limit": 0.1})", ConfigErrorCode::RangeViolation },
		{ R"({"max_cascade_depth": 0})", ConfigErrorCode::RangeViolation },
		{ R"({"min_kt_weakening_factor": 8.0, "max_kt_weakening_factor": 4.0})",
		  ConfigErrorCode::RangeViolation },
		{ R"({"enabled": "yes"})", ConfigErrorCode::TypeMismatch },
		{ R"({"max_cascade_depth": 4.5})", ConfigErrorCode::TypeMismatch },
	};
	for ( const auto& [patch, expectedCode] : badPatches ) {
		reg.setEngineOverrideJson( "World/Architecture/LoadBearingArchitecture", patch );
		auto bad = reg.reloadIfModified( "Engine/World/Architecture/LoadBearingArchitecture" );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		CHECK_NEAR( reg.get<LoadBearingArchitectureConfig>().safetyFactorLimit, 1.25f, 1e-5f );
	}

	// Missing required key negative control via direct JSON parse.
	auto parsedMissing =
		parseConfigJson( R"({"schema_version": 1, "enabled": true})", "missing_arch_key_test.json" );
	CHECK( static_cast<bool>( parsedMissing ) );
	if ( parsedMissing ) {
		auto cfgRes = LoadBearingArchitectureConfig::fromConfig( parsedMissing.value().asObject(),
																 "missing_arch_key_test.json" );
		CHECK( !cfgRes );
		if ( !cfgRes ) {
			CHECK( cfgRes.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}
	std::cout << "[PASS] Strict mirrored JSON config + positive/negative overrides\n";
}

// 3. Opt-in zero-cost disabled mode: zero allocations and typed ArchErrDisabled.
void testOptInZeroCostDisabled() {
	using namespace engine::world::architecture;

	LoadBearingArchitectureConfig cfg{};
	cfg.enabled = false;

	uint64_t allocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		LoadBearingArchitectureEngine eng( cfg );
		CHECK( !eng.isEnabled() );
		BuildingSpec bSpec{};
		BridgeSpec brSpec{};
		DistrictNetworkSpec dSpec{};
		CHECK( eng.generateBuilding( bSpec ) == ArchErrDisabled );
		CHECK( eng.generateBridge( brSpec ) == ArchErrDisabled );
		CHECK( eng.generateDistrictNetwork( dSpec ) == ArchErrDisabled );
		const StructuralSolveSummary s = eng.solveStaticEquilibrium();
		CHECK( s.totalMembers == 0u );
		StructuralSolveSummary outS{};
		CHECK( eng.removeMember( 0u, CollapseCausePrimaryRemoval, outS ) == ArchErrDisabled );
		CHECK( eng.applyDecayKt( 0u, 3.0f, outS ) == ArchErrDisabled );
		allocs = probe.allocations();
	}
	CHECK( allocs == 0ull );
	std::cout << "[PASS] Opt-in zero-cost disabled mode (0 allocs)\n";
}

// 4. Deterministic bit-exact procedural generation + 100% interior & street/sewer connectivity.
void testDeterministicGenerationAndConnectivity() {
	using namespace engine::world::architecture;

	engine::core::ConfigRegistry reg;
	auto cfgRes = LoadBearingArchitectureConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( cfgRes ) );
	if ( !cfgRes ) {
		return;
	}
	const LoadBearingArchitectureConfig& cfg = *cfgRes.value();

	// 4a. Multi-story building (pitched gable + barrel vault) bit-exact determinism & 100% interior
	// reachability.
	BuildingSpec bSpec{};
	bSpec.seed = 0x5A17C0DEull;
	bSpec.baysX = 3u;
	bSpec.baysY = 2u;
	bSpec.stories = 3u;
	bSpec.roofKind = RoofPitchedGable;

	LoadBearingArchitectureEngine engA( cfg );
	LoadBearingArchitectureEngine engB( cfg );
	CHECK( engA.generateBuilding( bSpec ) == ArchErrNone );
	CHECK( engB.generateBuilding( bSpec ) == ArchErrNone );
	CHECK( engA.computeDeterministicHash() == engB.computeDeterministicHash() );
	CHECK( engA.nodes().size() == engB.nodes().size() );
	CHECK( engA.members().size() == engB.members().size() );
	CHECK( engA.rooms().size() == 18u );
	CHECK( engA.shapes().size() > 50u );
	CHECK( verifyAllFinite( engA ) );

	const InteriorConnectivityReport conn = engA.verifyInteriorConnectivity();
	CHECK( conn.totalRooms == 18u );
	CHECK( conn.reachableRooms == 18u );
	CHECK( conn.allRoomsReachable );
	CHECK( conn.exteriorEntryRoomId == 0u );
	CHECK( conn.traversablePortals >= 17u );
	CHECK( conn.maxBfsHops >= 3u );

	// Different seed must produce different deterministic interior/district fingerprint.
	BuildingSpec bSpecOther = bSpec;
	bSpecOther.seed = 0xDEADBEEFull;
	CHECK( engB.generateBuilding( bSpecOther ) == ArchErrNone );
	CHECK( engA.computeDeterministicHash() != engB.computeDeterministicHash() );

	// Barrel-vault roof building equilibrium & reachability.
	BuildingSpec vaultSpec{};
	vaultSpec.seed = 7777ull;
	vaultSpec.baysX = 2u;
	vaultSpec.baysY = 2u;
	vaultSpec.stories = 2u;
	vaultSpec.roofKind = RoofBarrelVault;
	CHECK( engB.generateBuilding( vaultSpec ) == ArchErrNone );
	CHECK( engB.lastSummary().inEquilibrium == 1u );
	CHECK( engB.lastSummary().failedMembers == 0u );
	CHECK( engB.verifyInteriorConnectivity().allRoomsReachable );

	// 4b. Deterministic street/block/alley/sewer network + 100% reachability.
	DistrictNetworkSpec dSpec{};
	dSpec.seed = 987654ull;
	dSpec.blocksX = 3u;
	dSpec.blocksY = 3u;
	dSpec.generateSewers = true;

	CHECK( engA.generateDistrictNetwork( dSpec ) == ArchErrNone );
	CHECK( engB.generateDistrictNetwork( dSpec ) == ArchErrNone );
	CHECK( engA.streetNodes().size() == engB.streetNodes().size() );
	CHECK( engA.streetSegments().size() == engB.streetSegments().size() );
	CHECK( engA.cityLots().size() == 18u );
	for ( size_t i = 0; i < engA.streetNodes().size(); ++i ) {
		CHECK( engA.streetNodes()[i].posM[0] == engB.streetNodes()[i].posM[0] );
		CHECK( engA.streetNodes()[i].posM[1] == engB.streetNodes()[i].posM[1] );
		CHECK( engA.streetNodes()[i].posM[2] == engB.streetNodes()[i].posM[2] );
	}
	const StreetNetworkConnectivityReport sRep = engA.verifyStreetConnectivity();
	CHECK( sRep.surfaceFullyConnected );
	CHECK( sRep.sewerConnectedToSurface );
	CHECK( sRep.alleyCount == 27u );
	CHECK( sRep.manholeShaftCount >= 8u );
	CHECK( sRep.lotCount == 18u );

	// 4c. Deterministic bridge generation bit-exactness across all 3 bridge topologies.
	for ( BridgeKind bk : { BridgeMasonryArch, BridgeSuspension, BridgePrattTruss } ) {
		BridgeSpec br{};
		br.seed = 55555ull + static_cast<uint64_t>( bk );
		br.kind = bk;
		br.spanLengthM = ( bk == BridgeSuspension ) ? 24.0f : ( bk == BridgePrattTruss ? 16.0f : 12.0f );
		br.riseOrTowerHeightM = ( bk == BridgeSuspension ) ? 6.0f : ( bk == BridgePrattTruss ? 2.8f : 3.5f );
		br.segmentCount = ( bk == BridgeMasonryArch ) ? 7u : 6u;
		CHECK( engA.generateBridge( br ) == ArchErrNone );
		CHECK( engB.generateBridge( br ) == ArchErrNone );
		CHECK( engA.computeDeterministicHash() == engB.computeDeterministicHash() );
		CHECK( verifyAllFinite( engA ) );
	}
	std::cout << "[PASS] Deterministic bit-exact building/bridge/district generation + 100% connectivity\n";
}

// 5. Intact building equilibrium, non-load-bearing partition removal (0 collapse) vs corner pier cascade!
void testBuildingEquilibriumPartitionVsCornerPierCascade() {
	using namespace engine::world::architecture;

	engine::core::ConfigRegistry reg;
	auto cfgRes = LoadBearingArchitectureConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( cfgRes ) );
	if ( !cfgRes ) {
		return;
	}

	LoadBearingArchitectureEngine eng( *cfgRes.value() );
	BuildingSpec spec{};
	spec.seed = 2026ull;
	spec.structureId = 101u;
	spec.baysX = 2u;
	spec.baysY = 2u;
	spec.stories = 3u;
	spec.primaryMaterial = ArchMatStoneMasonry;
	spec.floorBeamMaterial = ArchMatTimber;
	spec.roofKind = RoofPitchedGable;
	CHECK( eng.generateBuilding( spec ) == ArchErrNone );

	const StructuralSolveSummary intact = eng.lastSummary();
	CHECK( intact.inEquilibrium == 1u );
	CHECK( intact.failedMembers == 0u );
	CHECK( intact.unanchoredMembers == 0u );
	CHECK( intact.maxLoadBearingUtilization > 0.05f );
	CHECK( intact.maxLoadBearingUtilization < 1.0f );
	CHECK( intact.equilibriumResidualRatio < 1.0e-3f );
	CHECK( verifyAllFinite( eng ) );

	// 5a. Remove a non-load-bearing partition wall -> MUST cause 0 collapse & 0 events!
	uint32_t partitionId = kArchInvalidId;
	for ( const StructuralMember& m : eng.members() ) {
		if ( m.role == RolePartitionWall && ( m.flags & kMemberFlagLoadBearing ) == 0u ) {
			partitionId = m.memberId;
			break;
		}
	}
	CHECK( partitionId != kArchInvalidId );
	StructuralSolveSummary afterPartition{};
	uint64_t partAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		CHECK( eng.removeMember( partitionId, CollapseCausePrimaryRemoval, afterPartition ) == ArchErrNone );
		partAllocs = probe.allocations();
	}
	CHECK( partAllocs == 0ull );
	CHECK( afterPartition.inEquilibrium == 1u );
	CHECK( afterPartition.failedMembers == 0u );
	CHECK( afterPartition.unanchoredMembers == 0u );
	CHECK( afterPartition.cascadeWaves == 0u );
	CHECK( afterPartition.collapseEventsEmitted == 0u );
	CHECK( eng.collapseEvents().empty() );

	// 5b. Remove ground-floor primary corner pier -> MUST redistribute load & trigger cascading collapse!
	uint32_t cornerPierId = kArchInvalidId;
	for ( const StructuralMember& m : eng.members() ) {
		if ( m.role == RoleColumnPier && m.storyIndex == 0u &&
			 std::fabs( m.startM[0] - spec.originM[0] ) < 0.05f &&
			 std::fabs( m.startM[1] - spec.originM[1] ) < 0.05f ) {
			cornerPierId = m.memberId;
			break;
		}
	}
	CHECK( cornerPierId != kArchInvalidId );

	StructuralSolveSummary afterPier{};
	uint64_t pierAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		CHECK( eng.removeMember( cornerPierId, CollapseCausePrimaryRemoval, afterPier ) == ArchErrNone );
		pierAllocs = probe.allocations();
	}
	CHECK( pierAllocs == 0ull );
	CHECK( afterPier.inEquilibrium == 0u );
	CHECK( afterPier.failedMembers >= 3u );
	CHECK( afterPier.cascadeWaves >= 2u );
	CHECK( afterPier.detachedIslandCount >= 1u );
	CHECK( eng.collapseEvents().size() >= 4u );
	CHECK( afterPier.intactMembers > 20u ); // Surviving non-corner bays remain standing!
	CHECK( verifyAllFinite( eng ) );

	// Verify typed StructuralCollapseEvent -> DestructionSystem handoff record conversion.
	bool sawCascadeEvent = false;
	for ( const StructuralCollapseEvent& ev : eng.collapseEvents() ) {
		const DestructionHandoffRecord handoff = makeDestructionHandoff( ev );
		CHECK_NEAR( handoff.worldPosCm[0], ev.worldPosM[0] * 100.0f, 1e-3 );
		CHECK_NEAR( handoff.worldPosCm[1], ev.worldPosM[1] * 100.0f, 1e-3 );
		CHECK_NEAR( handoff.worldPosCm[2], ev.worldPosM[2] * 100.0f, 1e-3 );
		CHECK( handoff.massKg > 0.0f );
		CHECK( handoff.fractureEnergyJ > 0.0f );
		CHECK( handoff.destructionMaterialSlot <
			   static_cast<uint8_t>( engine::world::destruction::StructuralMaterialKind::Count ) );
		if ( ev.cascadeWave >= 1u ) {
			sawCascadeEvent = true;
		}
		// Construct an actual DestructionSystem::DebrisDetachedEvent directly from handoff!
		engine::world::destruction::DebrisDetachedEvent debris{};
		debris.structureId = handoff.structureId;
		debris.islandId = handoff.islandId;
		for ( int k = 0; k < 3; ++k ) {
			debris.worldPosCm[k] = handoff.worldPosCm[k];
			debris.halfExtCm[k] = handoff.halfExtCm[k];
			debris.linearVelMps[k] = handoff.linearVelMps[k];
			debris.angularVelRadS[k] = handoff.angularVelRadS[k];
		}
		debris.massKg = handoff.massKg;
		debris.materialKind = handoff.destructionMaterialSlot;
		CHECK( debris.massKg > 0.0f );
	}
	CHECK( sawCascadeEvent );
	std::cout << "[PASS] Intact building equilibrium + partition 0-collapse + corner pier cascade ("
			  << afterPier.failedMembers << " collapsed, " << afterPier.cascadeWaves << " waves, "
			  << eng.collapseEvents().size() << " events)\n";
}

// 6. Masonry arch static equilibrium (funicular compression) vs arch keystone removal cascade!
void testMasonryArchEquilibriumAndKeystoneCascade() {
	using namespace engine::world::architecture;

	engine::core::ConfigRegistry reg;
	auto cfgRes = LoadBearingArchitectureConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( cfgRes ) );
	if ( !cfgRes ) {
		return;
	}

	LoadBearingArchitectureEngine eng( *cfgRes.value() );
	BridgeSpec archSpec{};
	archSpec.seed = 31415ull;
	archSpec.structureId = 202u;
	archSpec.kind = BridgeMasonryArch;
	archSpec.spanLengthM = 12.0f;
	archSpec.deckWidthM = 4.0f;
	archSpec.riseOrTowerHeightM = 3.5f;
	archSpec.deckElevationM = 4.2f;
	archSpec.segmentCount = 7u;
	archSpec.primaryMaterial = ArchMatStoneMasonry;
	CHECK( eng.generateBridge( archSpec ) == ArchErrNone );

	const StructuralSolveSummary intact = eng.lastSummary();
	CHECK( intact.inEquilibrium == 1u );
	CHECK( intact.failedMembers == 0u );
	CHECK( intact.unanchoredMembers == 0u );
	CHECK( intact.maxLoadBearingUtilization < 1.0f );
	CHECK( intact.equilibriumResidualRatio < 1.0e-3f );
	CHECK( verifyAllFinite( eng ) );

	uint32_t keystoneId = kArchInvalidId;
	uint32_t archRingCount = 0u;
	for ( const StructuralMember& m : eng.members() ) {
		if ( ( m.flags & kMemberFlagArchRing ) != 0u ) {
			++archRingCount;
			CHECK( m.axialForceN > 0.0f ); // Funicular arch operates in pure compression!
			CHECK( m.archThrustN > 0.0f );
			CHECK( m.utilization < 1.0f );
		}
		if ( m.role == RoleArchKeystone ) {
			keystoneId = m.memberId;
		}
	}
	CHECK( archRingCount == 7u );
	CHECK( keystoneId != kArchInvalidId );

	StructuralSolveSummary afterKeystone{};
	uint64_t keystoneAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		CHECK( eng.removeMember( keystoneId, CollapseCauseArchKeystoneLoss, afterKeystone ) == ArchErrNone );
		keystoneAllocs = probe.allocations();
	}
	CHECK( keystoneAllocs == 0ull );
	CHECK( afterKeystone.inEquilibrium == 0u );
	CHECK( afterKeystone.failedMembers >= 6u );
	CHECK( afterKeystone.cascadeWaves >= 2u );
	CHECK( eng.collapseEvents().size() >= 7u );
	CHECK( verifyAllFinite( eng ) );

	uint32_t thrustLossEvents = 0u;
	for ( const StructuralCollapseEvent& ev : eng.collapseEvents() ) {
		if ( ev.failureMode == FailArchThrustLoss || ev.cause == CollapseCauseArchKeystoneLoss ) {
			++thrustLossEvents;
		}
	}
	CHECK( thrustLossEvents >= 6u );
	std::cout << "[PASS] Masonry arch funicular equilibrium + keystone removal cascade ("
			  << afterKeystone.failedMembers << " collapsed, " << afterKeystone.cascadeWaves << " waves)\n";
}

// 7. Steel vs Stone Masonry tensile & compressive material physics (isolated coupons + suspension/truss
// bridges).
void testSteelVsMasonryTensileAndBridges() {
	using namespace engine::world::architecture;

	engine::core::ConfigRegistry reg;
	auto cfgRes = LoadBearingArchitectureConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( cfgRes ) );
	if ( !cfgRes ) {
		return;
	}
	const LoadBearingArchitectureConfig& cfg = *cfgRes.value();

	// 7a. Isolated 80 kN hanging tension rod: Stone Masonry MUST snap in tension, Steel MUST pass!
	auto runTensionCoupon = [&]( ArchitectureMaterialKind mat, StructuralMember& outMember ) {
		LoadBearingArchitectureEngine eng( cfg );
		eng.resetStructure( 300u );
		uint32_t topNode = 0u;
		uint32_t botNode = 0u;
		uint32_t rodId = 0u;
		const float topPos[3]{ 0.0f, 0.0f, 3.0f };
		const float botPos[3]{ 0.0f, 0.0f, 0.0f };
		CHECK( eng.addNode( topPos, true, 1u, 0.0f, kNodeFlagNone, topNode ) == ArchErrNone );
		CHECK( eng.addNode( botPos, false, 0u, 80000.0f, kNodeFlagNone, botNode ) == ArchErrNone );
		CHECK( eng.addMember( topNode, botNode, RoleTensionCableTie, mat, 0.12f, 0.12f,
							  kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagTensionOnly, 1u, 0u, 0.0f,
							  rodId ) == ArchErrNone );
		const StructuralSolveSummary s = eng.solveStaticEquilibrium();
		outMember = eng.members()[rodId];
		return s;
	};

	StructuralMember stoneRod{};
	const StructuralSolveSummary stoneTensSum = runTensionCoupon( ArchMatStoneMasonry, stoneRod );
	CHECK( stoneTensSum.inEquilibrium == 0u );
	CHECK( stoneTensSum.failedMembers == 1u );
	CHECK( stoneRod.axialForceN < -79000.0f );
	CHECK( stoneRod.failureMode == FailTensileRupture );
	CHECK( stoneRod.utilization > 10.0f );

	StructuralMember steelRod{};
	const StructuralSolveSummary steelTensSum = runTensionCoupon( ArchMatStructuralSteel, steelRod );
	CHECK( steelTensSum.inEquilibrium == 1u );
	CHECK( steelTensSum.failedMembers == 0u );
	CHECK( steelRod.axialForceN < -79000.0f );
	CHECK( steelRod.failureMode == FailNone );
	CHECK( steelRod.utilization < 0.05f );

	// 7b. Isolated 80 kN compression column: Stone Masonry excels in compression!
	{
		LoadBearingArchitectureEngine eng( cfg );
		eng.resetStructure( 301u );
		uint32_t baseNode = 0u;
		uint32_t topNode = 0u;
		uint32_t colId = 0u;
		const float basePos[3]{ 0.0f, 0.0f, 0.0f };
		const float topPos[3]{ 0.0f, 0.0f, 3.0f };
		CHECK( eng.addNode( basePos, true, 0u, 0.0f, kNodeFlagNone, baseNode ) == ArchErrNone );
		CHECK( eng.addNode( topPos, false, 1u, 80000.0f, kNodeFlagNone, topNode ) == ArchErrNone );
		CHECK( eng.addMember( baseNode, topNode, RoleColumnPier, ArchMatStoneMasonry, 0.25f, 0.25f,
							  kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagCompressionPreferred, 1u,
							  0u, 0.0f, colId ) == ArchErrNone );
		const StructuralSolveSummary s = eng.solveStaticEquilibrium();
		CHECK( s.inEquilibrium == 1u );
		CHECK( s.failedMembers == 0u );
		CHECK( eng.members()[colId].axialForceN > 79000.0f );
		CHECK( eng.members()[colId].utilization < 0.10f );
	}

	// 7c. Full procedural Suspension Bridge: Steel cables stand vs Stone Masonry cables snap in tension!
	BridgeSpec suspSteel{};
	suspSteel.seed = 4040ull;
	suspSteel.structureId = 302u;
	suspSteel.kind = BridgeSuspension;
	suspSteel.spanLengthM = 24.0f;
	suspSteel.deckWidthM = 4.0f;
	suspSteel.riseOrTowerHeightM = 6.0f;
	suspSteel.deckElevationM = 4.0f;
	suspSteel.segmentCount = 8u;
	suspSteel.primaryMaterial = ArchMatStoneMasonry;
	suspSteel.cableOrChordMaterial = ArchMatStructuralSteel;

	LoadBearingArchitectureEngine engSuspSteel( cfg );
	CHECK( engSuspSteel.generateBridge( suspSteel ) == ArchErrNone );
	CHECK( engSuspSteel.lastSummary().inEquilibrium == 1u );
	CHECK( engSuspSteel.lastSummary().failedMembers == 0u );
	CHECK( engSuspSteel.lastSummary().maxLoadBearingUtilization < 1.0f );
	uint32_t tensionCablesChecked = 0u;
	for ( const StructuralMember& m : engSuspSteel.members() ) {
		if ( m.role == RoleTensionCableTie ) {
			CHECK( m.axialForceN < -1000.0f );
			++tensionCablesChecked;
		}
	}
	CHECK( tensionCablesChecked >= 15u );

	BridgeSpec suspStone = suspSteel;
	suspStone.cableOrChordMaterial = ArchMatStoneMasonry;
	LoadBearingArchitectureEngine engSuspStone( cfg );
	CHECK( engSuspStone.generateBridge( suspStone ) == ArchErrNone );
	CHECK( engSuspStone.lastSummary().inEquilibrium == 0u );
	CHECK( engSuspStone.lastSummary().failedMembers > 0u );

	// 7d. Full procedural Pratt Truss Bridge: top chord compression, bottom chord tension, pier removal
	// collapse.
	BridgeSpec trussSpec{};
	trussSpec.seed = 5050ull;
	trussSpec.structureId = 303u;
	trussSpec.kind = BridgePrattTruss;
	trussSpec.spanLengthM = 16.0f;
	trussSpec.deckWidthM = 4.0f;
	trussSpec.riseOrTowerHeightM = 2.8f;
	trussSpec.deckElevationM = 4.0f;
	trussSpec.segmentCount = 6u;
	trussSpec.primaryMaterial = ArchMatReinforcedConcrete;
	trussSpec.cableOrChordMaterial = ArchMatStructuralSteel;

	LoadBearingArchitectureEngine engTruss( cfg );
	CHECK( engTruss.generateBridge( trussSpec ) == ArchErrNone );
	CHECK( engTruss.lastSummary().inEquilibrium == 1u );
	CHECK( engTruss.lastSummary().failedMembers == 0u );
	bool sawTopComp = false;
	bool sawBotTens = false;
	uint32_t abutmentPierId = kArchInvalidId;
	for ( const StructuralMember& m : engTruss.members() ) {
		if ( ( m.flags & kMemberFlagTrussTopChord ) != 0u && m.axialForceN > 1000.0f ) {
			sawTopComp = true;
		}
		if ( ( m.flags & kMemberFlagTrussBottomChord ) != 0u && m.axialForceN < -1000.0f ) {
			sawBotTens = true;
		}
		if ( m.role == RoleColumnPier && m.storyIndex == 0u && abutmentPierId == kArchInvalidId ) {
			abutmentPierId = m.memberId;
		}
	}
	CHECK( sawTopComp );
	CHECK( sawBotTens );
	CHECK( abutmentPierId != kArchInvalidId );
	StructuralSolveSummary trussAfter{};
	CHECK( engTruss.removeMember( abutmentPierId, CollapseCausePrimaryRemoval, trussAfter ) == ArchErrNone );
	CHECK( trussAfter.failedMembers > 0u );
	std::cout
		<< "[PASS] Steel vs Stone Masonry tensile/compressive physics + Suspension & Pratt Truss bridges\n";
}

// 8. Live DecayAndAgingDeformation Kt weakening coupling + localized decay sphere & blast impulse.
void testDecayKtCouplingAndBlastImpulse() {
	using namespace engine::world::architecture;
	using namespace engine::physics::deformation::multiscale;

	engine::core::ConfigRegistry reg;
	auto cfgRes = LoadBearingArchitectureConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( cfgRes ) );
	if ( !cfgRes ) {
		return;
	}

	// Evaluate a real DecayDeformationField BrownCubicalRot stamp to obtain live structuralKtMultiplier > 1.0!
	DecayMechanismCatalog decayCatalog;
	DecayDeformationField decayField;
	DecayEnvironmentCatalyst wetEnv{};
	wetEnv.wetness01 = 0.95f;
	wetEnv.shadeMoisture01 = 0.90f;
	wetEnv.temperatureC = 24.0f;
	wetEnv.coatingBreach01 = 1.0f;
	(void)decayField.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 2.0f,
								   uint32_t( BrownCubicalRot ), decayCatalog, 365.0f * 86400.0f, 1.0f, 1.0f,
								   wetEnv, 77u );
	decayField.advanceAge( 180.0f * 86400.0f, wetEnv, decayCatalog );
	DecayQueryInput dq{};
	dq.posX = 0.05f;
	dq.posY = 0.05f;
	dq.posZ = 0.0f;
	dq.normalZ = 1.0f;
	const DecayDeformationEval decayEval = decayField.evaluatePointCpu( dq, decayCatalog );
	CHECK( std::isfinite( decayEval.structuralKtMultiplier ) );
	CHECK( decayEval.structuralKtMultiplier > 1.5f );

	LoadBearingArchitectureEngine eng( *cfgRes.value() );
	BuildingSpec spec{};
	spec.seed = 8080ull;
	spec.structureId = 401u;
	spec.baysX = 2u;
	spec.baysY = 2u;
	spec.stories = 3u;
	CHECK( eng.generateBuilding( spec ) == ArchErrNone );
	CHECK( eng.lastSummary().inEquilibrium == 1u );

	// Pick a loaded perimeter timber beam (intact utilization ~0.25).
	uint32_t targetBeamId = kArchInvalidId;
	float baseUtil = 0.0f;
	for ( const StructuralMember& m : eng.members() ) {
		if ( m.role == RoleBeamLintel && m.storyIndex == 1u && ( m.flags & kMemberFlagFacadePerimeter ) != 0u &&
			 m.utilization > 0.15f ) {
			targetBeamId = m.memberId;
			baseUtil = m.utilization;
			break;
		}
	}
	CHECK( targetBeamId != kArchInvalidId );

	// Moderate Kt = 2.0 doubles utilization without collapsing yet.
	StructuralSolveSummary midSum{};
	uint64_t ktAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		CHECK( eng.applyDecayKt( targetBeamId, 2.0f, midSum ) == ArchErrNone );
		ktAllocs = probe.allocations();
	}
	CHECK( ktAllocs == 0ull );
	CHECK( eng.members()[targetBeamId].utilization > baseUtil * 1.90f );
	CHECK( eng.members()[targetBeamId].utilization < 1.0f );

	// Severe decay Kt (amplified from live DecayAndAgingDeformation eval) pushes beam past capacity!
	const float severeKt = std::min( 11.5f, std::max( 6.0f, decayEval.structuralKtMultiplier * 2.5f ) );
	StructuralSolveSummary failSum{};
	CHECK( eng.applyDecayKt( targetBeamId, severeKt, failSum ) == ArchErrNone );
	CHECK( ( eng.members()[targetBeamId].flags & kMemberFlagFailed ) != 0u );
	CHECK( failSum.failedMembers >= 1u );
	bool sawDecayCause = false;
	for ( const StructuralCollapseEvent& ev : eng.collapseEvents() ) {
		if ( ev.memberId == targetBeamId && ev.cause == CollapseCauseDecayKtWeakening &&
			 ev.decayKtAtFailure >= 5.0f ) {
			sawDecayCause = true;
		}
	}
	CHECK( sawDecayCause );

	// Blast overpressure sphere on a fresh building damages exposed members and triggers cascade.
	CHECK( eng.generateBuilding( spec ) == ArchErrNone );
	const float blastOrigin[3]{ 0.0f, 0.0f, 1.5f };
	uint32_t blastDamaged = 0u;
	StructuralSolveSummary blastSum{};
	CHECK( eng.applyBlastImpulse( blastOrigin, 3.0f, 2.5e7f, blastDamaged, blastSum ) == ArchErrNone );
	CHECK( blastDamaged >= 1u );
	CHECK( blastSum.failedMembers >= 1u );
	CHECK( verifyAllFinite( eng ) );
	std::cout << "[PASS] DecayAndAgingDeformation Kt coupling (live Kt=" << decayEval.structuralKtMultiplier
			  << ") + blast overpressure cascade\n";
}

// 9. Zero steady-state heap allocations & adversarial non-finite / out-of-range guards.
void testZeroSteadyStateAllocationsAndAdversarialGuards() {
	using namespace engine::world::architecture;

	engine::core::ConfigRegistry reg;
	auto cfgRes = LoadBearingArchitectureConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( cfgRes ) );
	if ( !cfgRes ) {
		return;
	}

	LoadBearingArchitectureEngine eng( *cfgRes.value() );
	BuildingSpec bSpec{};
	DistrictNetworkSpec dSpec{};
	CHECK( eng.generateBuilding( bSpec ) == ArchErrNone );
	CHECK( eng.generateDistrictNetwork( dSpec ) == ArchErrNone );

	// 64 repeated steady-state solver & connectivity queries must perform 0 heap allocations.
	uint64_t steadyAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		for ( int iter = 0; iter < 64; ++iter ) {
			const StructuralSolveSummary s = eng.solveStaticEquilibrium();
			if ( s.inEquilibrium != 1u ) {
				++gFailures;
			}
			const InteriorConnectivityReport ic = eng.verifyInteriorConnectivity();
			if ( !ic.allRoomsReachable ) {
				++gFailures;
			}
			const StreetNetworkConnectivityReport sc = eng.verifyStreetConnectivity();
			if ( !sc.surfaceFullyConnected || !sc.sewerConnectedToSurface ) {
				++gFailures;
			}
		}
		steadyAllocs = probe.allocations();
	}
	CHECK( steadyAllocs == 0ull );

	// Adversarial NaN/Inf/negative/out-of-bounds inputs must return typed errors & leave 0 NaN/Inf.
	const float nanVal = std::numeric_limits<float>::quiet_NaN();
	const float infVal = std::numeric_limits<float>::infinity();
	const float badPos[3]{ nanVal, 0.0f, 0.0f };
	uint32_t dummyId = 0u;
	StructuralSolveSummary dummySum{};
	uint32_t dummyAffected = 0u;

	CHECK( eng.addNode( badPos, false, 0u, 0.0f, kNodeFlagNone, dummyId ) == ArchErrNonFiniteInput );
	CHECK( eng.addMember( 0u, 999999u, RoleColumnPier, ArchMatStoneMasonry, 0.3f, 0.3f, kMemberFlagLoadBearing,
						  1u, 0u, 0.0f, dummyId ) == ArchErrNodeNotFound );
	CHECK( eng.addMember( 0u, 1u, RoleColumnPier, ArchMatStoneMasonry, -0.3f, 0.3f, kMemberFlagLoadBearing, 1u,
						  0u, 0.0f, dummyId ) == ArchErrInvalidDimensions );
	CHECK( eng.removeMember( 999999u, CollapseCausePrimaryRemoval, dummySum ) == ArchErrMemberNotFound );
	CHECK( eng.applyDamage( 0u, nanVal, CollapseCauseOverloadCascade, dummySum ) == ArchErrNonFiniteInput );
	CHECK( eng.applyDecayKt( 0u, infVal, dummySum ) == ArchErrNonFiniteInput );
	CHECK( eng.applyDecayKtInSphere( badPos, 2.0f, 3.0f, dummyAffected, dummySum ) == ArchErrNonFiniteInput );
	CHECK( eng.applyBlastImpulse( badPos, -1.0f, 1e5f, dummyAffected, dummySum ) == ArchErrNonFiniteInput );

	BuildingSpec badBuild{};
	badBuild.stories = 0u;
	CHECK( eng.generateBuilding( badBuild ) == ArchErrInvalidDimensions );
	badBuild.stories = 2u;
	badBuild.baySpanX_m = nanVal;
	CHECK( eng.generateBuilding( badBuild ) == ArchErrNonFiniteInput );

	BridgeSpec badBridge{};
	badBridge.spanLengthM = -5.0f;
	CHECK( eng.generateBridge( badBridge ) == ArchErrInvalidDimensions );
	CHECK( verifyAllFinite( eng ) );
	std::cout << "[PASS] Zero steady-state allocations (64 solves = 0 allocs) + adversarial NaN/Inf guards\n";
}

} // namespace

int main() {
	testPodAbiAndMetalGpuRoundTrip();
	testMirroredConfigAndNegativeOverrides();
	testOptInZeroCostDisabled();
	testDeterministicGenerationAndConnectivity();
	testBuildingEquilibriumPartitionVsCornerPierCascade();
	testMasonryArchEquilibriumAndKeystoneCascade();
	testSteelVsMasonryTensileAndBridges();
	testDecayKtCouplingAndBlastImpulse();
	testZeroSteadyStateAllocationsAndAdversarialGuards();

	if ( gFailures != 0 ) {
		std::cerr << "\n[FAIL] LoadBearingArchitectureTest finished with " << gFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "\n[ALL PASS] LoadBearingArchitectureTest (9/9 suites passed, 0 failures)\n";
	return 0;
}
