// Verification suite for OrraMetal's Breadth Tier 1 Lane 3:
// 64-Bit Planetary Large-World Coordinates, Atmospheric Weather Fronts & Living Ecology Engine:
//   - OrraMetal/Engine/World/Planetary/PlanetaryAndLivingEcology.h
//   - OrraMetal/Engine/World/Planetary/PlanetaryAndLivingEcology.hpp
//   - OrraMetal/Engine/Config/World/Planetary/planetary_and_living_ecology_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/World/Planetary/PlanetaryAndLivingEcology.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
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

// Suite 0: Shared POD ABI static_asserts & Metal 3.1 live GPU compilation round-trip.
void testAbiAndMetalGpu() {
	using namespace engine::world::planetary;

	static_assert( sizeof( CameraRelativeTransformGpu ) == 32 );
	static_assert( sizeof( WeatherCellGpu ) == 32 );
	static_assert( sizeof( EcologyCellGpu ) == 32 );
	static_assert( sizeof( Double3 ) == 24 );
	static_assert( sizeof( SectorIndex ) == 24 );
	static_assert( sizeof( WorldCoord64 ) == 48 );

	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		CHECK( device != nil );
		if ( device == nil ) {
			return;
		}
		const auto root = engine::core::detail::discoverConfigRoot( {} );
		const auto headerPath = root / "Engine" / "World" / "Planetary" / "PlanetaryAndLivingEcology.h";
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
kernel void verifyPlanetaryAbi(
	device uint32_t* outSizes [[buffer(0)]],
	device engine::world::planetary::CameraRelativeTransformGpu* outXform [[buffer(1)]],
	uint tid [[thread_position_in_grid]] ) {
	if ( tid != 0u ) {
		return;
	}
	using namespace engine::world::planetary;
	outSizes[0] = static_cast<uint32_t>( sizeof( CameraRelativeTransformGpu ) );
	outSizes[1] = static_cast<uint32_t>( sizeof( WeatherCellGpu ) );
	outSizes[2] = static_cast<uint32_t>( sizeof( EcologyCellGpu ) );
	CameraRelativeTransformGpu xf;
	xf.relPosX = 1.25f;
	xf.relPosY = -0.5f;
	xf.relPosZ = 3.75f;
	xf.uniformScale = 1.0f;
	xf.rotQuatX = 0.0f;
	xf.rotQuatY = 0.0f;
	xf.rotQuatZ = 0.0f;
	xf.rotQuatW = 1.0f;
	outXform[0] = xf;
}
)METAL";

		MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
		opts.languageVersion = MTLLanguageVersion3_1;
		NSError* err = nil;
		NSString* mslSource = [NSString stringWithUTF8String:srcStream.str().c_str()];
		id<MTLLibrary> lib = [device newLibraryWithSource:mslSource options:opts error:&err];
		if ( lib == nil ) {
			std::cerr << "[FAIL] Metal 3.1 compile error: "
					  << ( err ? err.localizedDescription.UTF8String : "unknown" ) << "\n";
			++gFailures;
			return;
		}
		id<MTLFunction> fn = [lib newFunctionWithName:@"verifyPlanetaryAbi"];
		CHECK( fn != nil );
		id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
		CHECK( pso != nil );
		if ( pso == nil ) {
			return;
		}
		id<MTLBuffer> sizesBuf = [device newBufferWithLength:sizeof( uint32_t ) * 4u
													 options:MTLResourceStorageModeShared];
		id<MTLBuffer> xfBuf = [device newBufferWithLength:sizeof( CameraRelativeTransformGpu )
												  options:MTLResourceStorageModeShared];
		id<MTLCommandQueue> queue = [device newCommandQueue];
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:sizesBuf offset:0 atIndex:0];
		[enc setBuffer:xfBuf offset:0 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 1, 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* gpuSizes = static_cast<const uint32_t*>( sizesBuf.contents );
		CHECK( gpuSizes[0] == 32u );
		CHECK( gpuSizes[1] == 32u );
		CHECK( gpuSizes[2] == 32u );
		const auto* gpuXf = static_cast<const CameraRelativeTransformGpu*>( xfBuf.contents );
		CHECK_NEAR( gpuXf->relPosX, 1.25f, 1e-6f );
		CHECK_NEAR( gpuXf->relPosY, -0.5f, 1e-6f );
		CHECK_NEAR( gpuXf->relPosZ, 3.75f, 1e-6f );
		CHECK_NEAR( gpuXf->rotQuatW, 1.0f, 1e-6f );
	}
	std::cout << "[PASS] Suite 0: Shared POD ABI (32B GPU structs) + Metal 3.1 GPU round-trip\n";
}

// Suite 1: Strict mirrored JSON config, valid overrides, and negative override controls.
void testMirroredConfigAndNegativeOverrides() {
	using namespace engine::core;
	using namespace engine::world::planetary;

	ConfigRegistry reg;
	auto defRes = PlanetaryAndLivingEcologyConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( !defRes ) {
		std::cerr << "[FAIL] Default config load failed: " << defRes.error().format() << "\n";
		return;
	}
	const PlanetaryAndLivingEcologyConfig& defCfg = *defRes.value();
	CHECK( defCfg.isValid() );
	CHECK( defCfg.enabled == true );
	CHECK( defCfg.weather.gridWidth == 32u );
	CHECK( defCfg.weather.gridHeight == 32u );
	CHECK_NEAR( defCfg.largeWorld.sectorSizeM, 4096.0, 1e-6 );
	CHECK_NEAR( defCfg.planet.equatorialRadiusM, 6378137.0, 1e-3 );

	// Valid sparse nested override.
	reg.setEngineOverrideJson(
		"World/Planetary/PlanetaryAndLivingEcology",
		R"({"weather": {"grid_width": 48, "grid_height": 48}, "large_world": {"sector_size_m": 8192.0}})" );
	auto upRes = reg.reloadIfModified( "Engine/World/Planetary/PlanetaryAndLivingEcology" );
	CHECK( static_cast<bool>( upRes ) );
	if ( upRes ) {
		CHECK( upRes.value() == ReloadStatus::Reloaded );
		const auto& cfg = reg.get<PlanetaryAndLivingEcologyConfig>();
		CHECK( cfg.weather.gridWidth == 48u );
		CHECK( cfg.weather.gridHeight == 48u );
		CHECK_NEAR( cfg.largeWorld.sectorSizeM, 8192.0, 1e-6 );
	}

	// Negative override controls must fail loudly with typed errors and preserve previous generation.
	const std::pair<const char*, ConfigErrorCode> badPatches[] = {
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"unknown_top_key": true})", ConfigErrorCode::UnknownKey },
		{ R"({"weather": {"unknown_nested_key": 1}})", ConfigErrorCode::UnknownKey },
		{ R"({"weather": {"grid_width": 2}})", ConfigErrorCode::RangeViolation },
		{ R"({"weather": {"grid_width": 512}})", ConfigErrorCode::RangeViolation },
		{ R"({"large_world": {"sector_size_m": -100.0}})", ConfigErrorCode::RangeViolation },
		{ R"({"planet": {"flattening": 0.75}})", ConfigErrorCode::RangeViolation },
		{ R"({"ecology": {"shrub_canopy_threshold": 0.85, "young_forest_canopy_threshold": 0.45}})",
		  ConfigErrorCode::RangeViolation },
		{ R"({"enabled": "yes"})", ConfigErrorCode::TypeMismatch },
		{ R"({"weather": {"grid_width": 32.5}})", ConfigErrorCode::TypeMismatch },
	};

	for ( const auto& [patch, expectedCode] : badPatches ) {
		reg.setEngineOverrideJson( "World/Planetary/PlanetaryAndLivingEcology", patch );
		auto bad = reg.reloadIfModified( "Engine/World/Planetary/PlanetaryAndLivingEcology" );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		CHECK( reg.get<PlanetaryAndLivingEcologyConfig>().weather.gridWidth == 48u );
	}

	// Missing required key negative control via direct JSON parse.
	auto parsedMissing =
		parseConfigJson( R"({"schema_version": 1, "enabled": true})", "missing_planetary.json" );
	CHECK( static_cast<bool>( parsedMissing ) );
	if ( parsedMissing ) {
		auto cfgRes = PlanetaryAndLivingEcologyConfig::fromConfig( parsedMissing.value().asObject(),
																   "missing_planetary.json" );
		CHECK( !cfgRes );
		if ( !cfgRes ) {
			CHECK( cfgRes.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}

	std::cout << "[PASS] Suite 1: Strict mirrored JSON config + nested overrides + negative controls\n";
}

// Suite 2: Opt-in zero-cost disabled and uninitialized paths (0 heap bytes, 0 allocations).
void testOptInZeroCostDisabledPath() {
	using namespace engine::core;
	using namespace engine::core::fields;
	using namespace engine::world::planetary;

	ConfigRegistry reg;
	auto defRes = PlanetaryAndLivingEcologyConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( !defRes ) {
		return;
	}
	PlanetaryAndLivingEcologyConfig disabledCfg = *defRes.value();
	disabledCfg.enabled = false;

	PhysicalFieldBus bus;
	uint64_t disabledAllocs = 0ull;
	size_t disabledBytes = 1u;
	uint32_t stepsRan = 99u;
	bool attached = true;
	WeatherPointSample sample{};
	{
		ScopedZeroAllocProbe probe;
		PlanetaryAndLivingEcologySystem sys;
		CHECK( !sys.isInitialized() );
		CHECK( !sys.isEnabled() );
		CHECK( sys.allocatedHeapBytes() == 0u );

		sys.initialize( disabledCfg );
		CHECK( sys.isInitialized() );
		CHECK( !sys.isEnabled() );
		disabledBytes = sys.allocatedHeapBytes();
		attached = sys.attachToFieldBus( bus );
		stepsRan = sys.step( 120.0 );
		sample = sys.sampleWeatherAtLocalMeters( simd_float3{ 0.0f, 0.0f, 0.0f } );
		disabledAllocs = probe.allocations();
	}
	CHECK( disabledBytes == 0u );
	CHECK( disabledAllocs == 0ull );
	CHECK( !attached );
	CHECK( stepsRan == 0u );
	CHECK( !bus.anyProducerAttached() );
	CHECK_NEAR( sample.pressurePa, 101325.0f, 1.0f );

	std::cout << "[PASS] Suite 2: Opt-in zero-cost disabled/uninitialized path (0 bytes, 0 allocs)\n";
}

// Suite 3: 64-Bit Large World Coordinates precision at 10,000,000 m and 1e12 m + floating-origin rebasing.
void testLargeWorldCoordsAndFloatingOrigin() {
	using namespace engine::world::planetary;

	LargeWorldConfig lwCfg{};
	lwCfg.sectorSizeM = 4096.0;
	lwCfg.rebaseThresholdM = 2048.0;
	lwCfg.maxSupportedExtentM = 1.0e12;
	FloatingOriginFrame frame( lwCfg );

	// 1. Sub-millimeter precision at 10,000,000 m vs catastrophic float32 precision loss.
	const Double3 camAbs10M{ 10000000.0, -10000000.0, 5000000.0 };
	const Double3 trueOffset{ 0.25035, -0.00042, 1.37518 };
	const Double3 tgtAbs10M = camAbs10M + trueOffset;

	const WorldCoord64 camCoord10M = frame.makeCoordFromAbsoluteMeters( camAbs10M );
	const WorldCoord64 tgtCoord10M = frame.makeCoordFromAbsoluteMeters( tgtAbs10M );
	(void)frame.updateCamera( camCoord10M );
	const simd_float3 camRel64 = frame.toCameraRelativeFloat3( tgtCoord10M );

	const double err64_10M = std::sqrt( std::pow( static_cast<double>( camRel64.x ) - trueOffset.x, 2.0 ) +
										std::pow( static_cast<double>( camRel64.y ) - trueOffset.y, 2.0 ) +
										std::pow( static_cast<double>( camRel64.z ) - trueOffset.z, 2.0 ) );
	CHECK( err64_10M < 1.0e-4 );

	// Compare against naive float32 world storage at 10,000,000 m (float32 ULP at 1e7 is 1.0 m!).
	const simd_float3 naiveCamF32{ static_cast<float>( camAbs10M.x ), static_cast<float>( camAbs10M.y ),
								   static_cast<float>( camAbs10M.z ) };
	const simd_float3 naiveTgtF32{ static_cast<float>( tgtAbs10M.x ), static_cast<float>( tgtAbs10M.y ),
								   static_cast<float>( tgtAbs10M.z ) };
	const simd_float3 naiveRelF32 = naiveTgtF32 - naiveCamF32;
	const double errF32_10M = std::sqrt( std::pow( static_cast<double>( naiveRelF32.x ) - trueOffset.x, 2.0 ) +
										 std::pow( static_cast<double>( naiveRelF32.y ) - trueOffset.y, 2.0 ) +
										 std::pow( static_cast<double>( naiveRelF32.z ) - trueOffset.z, 2.0 ) );
	CHECK( errF32_10M > 0.20 );

	// 2. Solar-system scale (+/- 1e12 m) sector-indexed sub-millimeter precision.
	const SectorIndex solarSec{ 244140625ll, -244140625ll, 122070312ll }; // ~1.0e12 m in 4096 m sectors
	const WorldCoord64 solarCam = frame.makeCoordFromSectorLocal( solarSec, Double3{ 12.5, -3.25, 0.75 } );
	const Double3 solarMicroOffset{ 0.00015, -0.00022, 0.00031 };
	const WorldCoord64 solarTgt = frame.offsetCoord( solarCam, solarMicroOffset );
	(void)frame.updateCamera( solarCam );
	const simd_float3 solarRel = frame.toCameraRelativeFloat3( solarTgt );
	const double errSolar =
		std::sqrt( std::pow( static_cast<double>( solarRel.x ) - solarMicroOffset.x, 2.0 ) +
				   std::pow( static_cast<double>( solarRel.y ) - solarMicroOffset.y, 2.0 ) +
				   std::pow( static_cast<double>( solarRel.z ) - solarMicroOffset.z, 2.0 ) );
	CHECK( errSolar < 1.0e-6 );

	// 3. Sector-indexed rebasing callbacks + zero heap allocations + seamless world preservation.
	struct ShiftTracker {
		uint32_t callCount = 0u;
		OriginShiftEvent lastEvent{};
		simd_float3 entityOriginRel{ 0.0f, 0.0f, 0.0f };
	} tracker{};

	auto shiftCb = []( void* ctx, const OriginShiftEvent& ev ) noexcept {
		auto* st = static_cast<ShiftTracker*>( ctx );
		++st->callCount;
		st->lastEvent = ev;
		st->entityOriginRel.x -= static_cast<float>( ev.shiftDeltaM.x );
		st->entityOriginRel.y -= static_cast<float>( ev.shiftDeltaM.y );
		st->entityOriginRel.z -= static_cast<float>( ev.shiftDeltaM.z );
	};

	FloatingOriginFrame rebaseFrame( lwCfg );
	const uint32_t handle = rebaseFrame.registerShiftListener( shiftCb, &tracker );
	CHECK( handle != FloatingOriginFrame::kInvalidListenerHandle );
	CHECK( rebaseFrame.listenerCount() == 1u );

	const WorldCoord64 entityWorld =
		rebaseFrame.makeCoordFromAbsoluteMeters( Double3{ 9000.5, -3500.25, 42.125 } );
	tracker.entityOriginRel = rebaseFrame.toOriginRelativeFloat3( entityWorld );

	uint64_t rebaseAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		for ( int i = 1; i <= 4; ++i ) {
			const WorldCoord64 camStep =
				rebaseFrame.makeCoordFromAbsoluteMeters( Double3{ 2500.0 * i, -1200.0 * i, 10.0 * i } );
			(void)rebaseFrame.updateCamera( camStep );
		}
		rebaseAllocs = probe.allocations();
	}
	CHECK( rebaseAllocs == 0ull );
	CHECK( tracker.callCount >= 2u );
	CHECK( rebaseFrame.shiftSequence() == tracker.callCount );

	const WorldCoord64 reconstructed = rebaseFrame.fromOriginRelativeFloat3( tracker.entityOriginRel );
	const double driftM = length3( rebaseFrame.deltaMeters( reconstructed, entityWorld ) );
	CHECK( driftM < 1.0e-3 );

	CHECK( rebaseFrame.unregisterShiftListener( handle ) );
	CHECK( rebaseFrame.listenerCount() == 0u );

	std::cout << "[PASS] Suite 3: WorldCoord64 precision (10Mm err=" << err64_10M
			  << " m vs float32=" << errF32_10M << " m; 1Tm err=" << errSolar << " m; rebase drift=" << driftM
			  << " m, allocs=" << rebaseAllocs << ")\n";
}

// Suite 4: Spherical planetary geodesy, ENU tangent frames, gravity, horizon & US76 atmosphere.
void testGeodesyGravityAndAtmosphere() {
	using namespace engine::world::planetary;

	SphericalPlanetModel planet;

	// 1. Geodetic <-> ECEF round-trip across equator, mid-latitudes, poles, deep trench, LEO, and GEO.
	const std::array<GeodeticCoord, 10> testCoords = { {
		{ 0.0, 0.0, 0.0 },
		{ 45.0 * kPlanetaryDegToRad, 90.0 * kPlanetaryDegToRad, 1200.0 },
		{ -33.8688 * kPlanetaryDegToRad, 151.2093 * kPlanetaryDegToRad, 58.0 },
		{ 89.99 * kPlanetaryDegToRad, -120.0 * kPlanetaryDegToRad, 400.0 },
		{ 90.0 * kPlanetaryDegToRad, 0.0, 0.0 },
		{ -90.0 * kPlanetaryDegToRad, 0.0, 5000.0 },
		{ 11.35 * kPlanetaryDegToRad, 142.2 * kPlanetaryDegToRad, -10900.0 },
		{ 27.9881 * kPlanetaryDegToRad, 86.925 * kPlanetaryDegToRad, 8848.0 },
		{ 51.6 * kPlanetaryDegToRad, -0.1 * kPlanetaryDegToRad, 408000.0 },
		{ 0.0, 180.0 * kPlanetaryDegToRad, 35786000.0 },
	} };

	double maxRoundTripErrM = 0.0;
	for ( const auto& g : testCoords ) {
		const Double3 ecef1 = planet.geodeticToEcef( g );
		const GeodeticCoord gBack = planet.ecefToGeodetic( ecef1 );
		const Double3 ecef2 = planet.geodeticToEcef( gBack );
		const double errM = length3( ecef2 - ecef1 );
		maxRoundTripErrM = std::max( maxRoundTripErrM, errM );
		CHECK( errM < 1.0e-6 );
		CHECK_NEAR( gBack.altitudeM, g.altitudeM, 1.0e-6 );
	}

	// 2. Local ENU tangent frame right-handed orthonormality and round-trip.
	const GeodeticCoord midLat{ 37.7749 * kPlanetaryDegToRad, -122.4194 * kPlanetaryDegToRad, 150.0 };
	const EnuTangentFrame enu = planet.computeEnuFrame( midLat );
	CHECK_NEAR( length3( enu.east ), 1.0, 1e-12 );
	CHECK_NEAR( length3( enu.north ), 1.0, 1e-12 );
	CHECK_NEAR( length3( enu.up ), 1.0, 1e-12 );
	CHECK_NEAR( dot3( enu.east, enu.north ), 0.0, 1e-12 );
	CHECK_NEAR( dot3( enu.east, enu.up ), 0.0, 1e-12 );
	CHECK_NEAR( dot3( enu.north, enu.up ), 0.0, 1e-12 );
	CHECK_NEAR( dot3( cross3( enu.east, enu.north ), enu.up ), 1.0, 1e-12 );

	const Double3 localOffset{ 1234.5, -678.25, 91.75 };
	const Double3 ecefPt = planet.enuOffsetToEcef( enu, localOffset );
	const Double3 enuBack = planet.ecefToEnuOffset( enu, ecefPt );
	CHECK( length3( enuBack - localOffset ) < 1.0e-8 );

	// 3. Inverse-square gravity g(r) and geometric horizon.
	const Double3 pSurface = planet.geodeticToEcef( GeodeticCoord{ 0.0, 0.0, 0.0 } );
	const Double3 pDoubleR = pSurface * 2.0;
	const PlanetaryGravitySample gSurf = planet.sampleGravity( pSurface );
	const PlanetaryGravitySample gDouble = planet.sampleGravity( pDoubleR );
	CHECK_NEAR( gSurf.magnitudeMps2 / gDouble.magnitudeMps2, 4.0, 1e-9 );
	CHECK( dot3( normalize3( gSurf.accelEcefMps2 ), normalize3( pSurface ) ) < -0.999999 );

	const Double3 pTower = planet.geodeticToEcef( GeodeticCoord{ 0.0, 0.0, 100.0 } );
	const PlanetaryGravitySample gTower = planet.sampleGravity( pTower );
	const double expectedHorizonM = std::sqrt( 100.0 * ( 2.0 * planet.meanRadiusM() + 100.0 ) );
	CHECK_NEAR( gTower.horizonDistanceM, expectedHorizonM, 1.0 );

	// 4. US Standard Atmosphere 1976 multi-layer profile: troposphere -> stratosphere -> mesosphere ->
	// exosphere.
	const std::array<double, 9> altsM = { 0.0,	   5000.0,	15000.0,  25000.0, 40000.0,
										  49000.0, 65000.0, 120000.0, 600000.0 };
	AtmosphereSample prev = planet.sampleAtmosphere( altsM[0] );
	CHECK_NEAR( prev.pressurePa, 101325.0, 1.0 );
	CHECK_NEAR( prev.temperatureK, 288.15, 0.05 );
	CHECK_NEAR( prev.densityKgM3, 1.225, 0.005 );
	CHECK( prev.layer == kAtmoTroposphere );

	for ( size_t i = 1u; i < altsM.size(); ++i ) {
		const AtmosphereSample cur = planet.sampleAtmosphere( altsM[i] );
		CHECK( std::isfinite( cur.temperatureK ) && cur.temperatureK > 0.0 );
		CHECK( std::isfinite( cur.pressurePa ) && cur.pressurePa > 0.0 );
		CHECK( std::isfinite( cur.densityKgM3 ) && cur.densityKgM3 > 0.0 );
		CHECK( cur.pressurePa < prev.pressurePa );
		CHECK( cur.densityKgM3 < prev.densityKgM3 );
		prev = cur;
	}
	const AtmosphereSample tropopause = planet.sampleAtmosphere( 15000.0 );
	const AtmosphereSample stratopause = planet.sampleAtmosphere( 49000.0 );
	const AtmosphereSample exosphere = planet.sampleAtmosphere( 600000.0 );
	CHECK( tropopause.layer == kAtmoTropopause );
	CHECK_NEAR( tropopause.temperatureK, 216.65, 0.5 );
	CHECK( stratopause.temperatureK > tropopause.temperatureK + 40.0 );
	CHECK( exosphere.layer == kAtmoExosphere );

	std::cout << "[PASS] Suite 4: Geodesy round-trip (max err=" << maxRoundTripErrM
			  << " m), ENU orthonormal, 1/r^2 gravity & US76 atmosphere (0..600 km)\n";
}

// Suite 5: Circular & elliptical Keplerian orbit conservation, patched-conic SOI & re-entry aeroheating.
void testOrbitalMechanicsAndReentry() {
	using namespace engine::world::planetary;

	SphericalPlanetModel planet;

	// 1. Circular LEO orbit (400 km altitude, full orbital period).
	OrbitalState circ = planet.makeCircularOrbit( 400000.0, 51.6 * kPlanetaryDegToRad );
	const OrbitalElements circInit = planet.computeOrbitalElements( circ );
	CHECK( circInit.boundOrbit == 1u );
	CHECK( circInit.eccentricity < 1.0e-6 );
	CHECK_NEAR( circInit.periapsisAltM, 400000.0, 1.0 );
	CHECK_NEAR( circInit.apoapsisAltM, 400000.0, 1.0 );

	planet.propagateOrbit( circ, circInit.orbitalPeriodSec, false );
	const OrbitalElements circFinal = planet.computeOrbitalElements( circ );
	const double circRelE = std::abs( circFinal.specificEnergyJPerKg - circInit.specificEnergyJPerKg ) /
							std::abs( circInit.specificEnergyJPerKg );
	const double circRelL =
		std::abs( circFinal.specificAngularMomentumM2S - circInit.specificAngularMomentumM2S ) /
		circInit.specificAngularMomentumM2S;
	CHECK( circRelE < 1.0e-8 );
	CHECK( circRelL < 1.0e-12 );

	// 2. High-eccentricity elliptical transfer orbit (500 km x 20,000 km, e ~ 0.587).
	OrbitalState ellip = planet.makeEllipticalOrbit( 500000.0, 20000000.0, 28.5 * kPlanetaryDegToRad );
	const OrbitalElements ellipInit = planet.computeOrbitalElements( ellip );
	CHECK( ellipInit.boundOrbit == 1u );
	CHECK( ellipInit.eccentricity > 0.55 && ellipInit.eccentricity < 0.62 );
	CHECK_NEAR( ellipInit.periapsisAltM, 500000.0, 1.0 );
	CHECK_NEAR( ellipInit.apoapsisAltM, 20000000.0, 1.0 );

	planet.propagateOrbit( ellip, ellipInit.orbitalPeriodSec, false );
	const OrbitalElements ellipFinal = planet.computeOrbitalElements( ellip );
	const double ellipRelE = std::abs( ellipFinal.specificEnergyJPerKg - ellipInit.specificEnergyJPerKg ) /
							 std::abs( ellipInit.specificEnergyJPerKg );
	const double ellipRelL =
		std::abs( ellipFinal.specificAngularMomentumM2S - ellipInit.specificAngularMomentumM2S ) /
		ellipInit.specificAngularMomentumM2S;
	CHECK( ellipRelE < 1.0e-7 );
	CHECK( ellipRelL < 1.0e-12 );

	// 3. Patched-conic SOI selection hierarchy (Star -> Planet -> Moon).
	const std::array<PatchedConicBody, 3> bodies = { {
		{ Double3{ 0.0, 0.0, 0.0 }, Double3{}, 1.3271244e20, 6.9634e8, 1.0e14, 1u, 0u },
		{ Double3{ 1.496e11, 0.0, 0.0 }, Double3{}, kEarthMuM3S2, kEarthEquatorialRadiusM, 9.24e8, 2u, 1u },
		{ Double3{ 1.496e11 + 3.844e8, 0.0, 0.0 }, Double3{}, 4.9048695e12, 1.7374e6, 6.61e7, 3u, 2u },
	} };
	CHECK( SphericalPlanetModel::selectDominantPatchedConicBody(
			   Double3{ 1.496e11 + 3.844e8 + 1.0e7, 0.0, 0.0 }, bodies ) == 3u );
	CHECK( SphericalPlanetModel::selectDominantPatchedConicBody( Double3{ 1.496e11 + 1.0e7, 0.0, 0.0 },
																 bodies ) == 2u );
	CHECK( SphericalPlanetModel::selectDominantPatchedConicBody( Double3{ 5.0e10, 0.0, 0.0 }, bodies ) == 1u );

	// 4. Atmospheric re-entry aeroheating & drag deceleration from 110 km shallow entry interface.
	OrbitalState reentry{};
	const double rEntry = planet.meanRadiusM() + 110000.0;
	reentry.positionEcefM = Double3{ rEntry, 0.0, 0.0 };
	// Shallow -2.5 deg flight path angle at 7600 m/s.
	const double fpaRad = -2.5 * kPlanetaryDegToRad;
	reentry.velocityEcefMps = Double3{ 7600.0 * std::sin( fpaRad ), 7600.0 * std::cos( fpaRad ), 0.0 };
	reentry.massKg = 4500.0;
	reentry.ballisticCoeffKgM2 = 450.0;
	reentry.noseRadiusM = 1.2;

	const double vStart = length3( reentry.velocityEcefMps );
	double peakHeatFluxWm2 = 0.0;
	double peakDragMps2 = 0.0;
	for ( int i = 0; i < 60; ++i ) {
		planet.propagateOrbit( reentry, 5.0, true );
		const ReentryHeatingSample hs = planet.computeReentryHeating( reentry );
		CHECK( std::isfinite( hs.totalHeatFluxWm2 ) && hs.totalHeatFluxWm2 >= 0.0 );
		peakHeatFluxWm2 = std::max( peakHeatFluxWm2, hs.totalHeatFluxWm2 );
		peakDragMps2 = std::max( peakDragMps2, hs.dragAccelMps2 );
		if ( hs.altitudeM < 25000.0 ) {
			break;
		}
	}
	const double vEnd = length3( reentry.velocityEcefMps );
	CHECK( peakHeatFluxWm2 > 1.0e5 );
	CHECK( peakDragMps2 > 1.0 );
	CHECK( vEnd < vStart );
	CHECK( reentry.accumulatedHeatJPerM2 > 1.0e6 );

	std::cout << "[PASS] Suite 5: Keplerian orbit conservation (circ dE=" << circRelE
			  << ", ellip dE=" << ellipRelE << ", dL=" << ellipRelL
			  << "), patched-conic SOI, re-entry peakHeat=" << ( peakHeatFluxWm2 * 1e-3 ) << " kW/m^2\n";
}

// Suite 6: Mesoscale weather fronts, Coriolis cyclones, orographic rain shadow, snowline & solstice inversion.
void testMesoscaleWeatherAndSeasonalCycle() {
	using namespace engine::core;
	using namespace engine::world::planetary;

	ConfigRegistry reg;
	auto defRes = PlanetaryAndLivingEcologyConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( !defRes ) {
		return;
	}
	const PlanetaryAndLivingEcologyConfig baseCfg = *defRes.value();

	// 1. Orographic rain shadow across a 3000 m North-South mountain ridge under moist Westerly flow.
	{
		PlanetaryAndLivingEcologySystem oroSys( baseCfg );
		const uint32_t w = oroSys.gridWidth();
		const uint32_t h = oroSys.gridHeight();
		std::vector<float> ridgeHeights( static_cast<size_t>( w ) * static_cast<size_t>( h ), 0.0f );
		for ( uint32_t y = 0u; y < h; ++y ) {
			for ( uint32_t x = 0u; x < w; ++x ) {
				const float dist = ( static_cast<float>( x ) - 16.0f ) / 3.0f;
				ridgeHeights[y * w + x] = 3000.0f * std::exp( -( dist * dist ) );
			}
		}
		oroSys.setElevationField( ridgeHeights );

		for ( int s = 0; s < 350; ++s ) {
			oroSys.stepWeatherFixed( 60.0 );
		}

		double windwardPrecip = 0.0;
		double leewardPrecip = 0.0;
		double windwardQ = 0.0;
		double leewardQ = 0.0;
		const uint32_t midY = h / 2u;
		for ( uint32_t dx = 0u; dx < 5u; ++dx ) {
			const auto& ww = oroSys.weatherCell( 11u + dx, midY );
			const auto& lw = oroSys.weatherCell( 17u + dx, midY );
			windwardPrecip += ww.precipRateMmHr;
			leewardPrecip += lw.precipRateMmHr;
			windwardQ += ww.specificHumidityKgKg;
			leewardQ += lw.specificHumidityKgKg;
		}
		windwardPrecip /= 5.0;
		leewardPrecip /= 5.0;
		windwardQ /= 5.0;
		leewardQ /= 5.0;

		CHECK( windwardPrecip > 2.0 );
		CHECK( windwardPrecip > leewardPrecip * 2.5 );
		CHECK( windwardQ > leewardQ );

		// Snowline verification: ridge peak (3000 m, below 0 C) accumulates snow; warm low valley does not.
		const auto& peakCell = oroSys.weatherCell( 16u, midY );
		const auto& valleyCell = oroSys.weatherCell( 4u, midY );
		CHECK( peakCell.snowDepthM > 0.0f );
		CHECK( valleyCell.snowDepthM == 0.0f );
		CHECK( peakCell.snowlineAltitudeM > 500.0f && peakCell.snowlineAltitudeM < 3000.0f );

		std::cout << "[PASS] Suite 6a: Orographic rain shadow (windward=" << windwardPrecip
				  << " mm/hr > leeward=" << leewardPrecip << " mm/hr, peakSnow=" << peakCell.snowDepthM
				  << " m)\n";
	}

	// 2. Geostrophic / Coriolis cyclone spin: counter-clockwise in NH (+45 deg) vs clockwise in SH (-45 deg).
	auto runCycloneTest = [&]( float latDeg ) {
		PlanetaryAndLivingEcologyConfig cfg = baseCfg;
		cfg.weather.referenceLatitudeDeg = latDeg;
		cfg.weather.backgroundWindEastMps = 0.0f;
		cfg.weather.backgroundWindNorthMps = 0.0f;
		PlanetaryAndLivingEcologySystem sys( cfg );

		const float cellCenter16M =
			( 16.0f + 0.5f ) * sys.cellSizeM() - 0.5f * sys.config().weather.domainSizeM;
		CycloneFeature low{};
		low.centerXM = cellCenter16M;
		low.centerYM = cellCenter16M;
		low.coreRadiusM = 48000.0f;
		low.pressureDropPa = 1200.0f;
		low.steeringVelEastMps = 0.0f;
		low.steeringVelNorthMps = 0.0f;
		CHECK( sys.addCyclone( low ) );
		for ( int s = 0; s < 120; ++s ) {
			sys.stepWeatherFixed( 60.0 );
		}
		// Sample due East of center (x=20, y=16) and due North of center (x=16, y=20).
		const auto& eastCell = sys.weatherCell( 20u, 16u );
		const auto& northCell = sys.weatherCell( 16u, 20u );
		return std::pair<float, float>{ eastCell.windNorthMps, northCell.windEastMps };
	};

	const auto [nhEastV, nhNorthU] = runCycloneTest( 45.0f );
	const auto [shEastV, shNorthU] = runCycloneTest( -45.0f );
	CHECK( nhEastV > 5.0f && nhNorthU < -5.0f ); // Counter-clockwise in NH
	CHECK( shEastV < -5.0f && shNorthU > 5.0f ); // Clockwise in SH

	// 3. Colliding warm/cold weather front convergence drives storm rain and convective lightning.
	{
		PlanetaryAndLivingEcologyConfig cfg = baseCfg;
		cfg.weather.backgroundWindEastMps = 0.0f;
		cfg.weather.backgroundWindNorthMps = 0.0f;
		cfg.weather.inflowRelativeHumidity = 0.90f;
		PlanetaryAndLivingEcologySystem frontSys( cfg );
		const float cellCenter16M =
			( 16.0f + 0.5f ) * frontSys.cellSizeM() - 0.5f * frontSys.config().weather.domainSizeM;
		WeatherFrontFeature coldFront{};
		coldFront.anchorXM = cellCenter16M;
		coldFront.anchorYM = cellCenter16M;
		coldFront.normalEast = 1.0f;
		coldFront.normalNorth = 0.0f;
		coldFront.halfWidthM = 28000.0f;
		coldFront.tempContrastK = 8.0f;
		coldFront.pressureTroughPa = 400.0f;
		coldFront.convergenceVelMps = 8.0f;
		coldFront.propagationSpeedMps = 0.0f;
		coldFront.kind = kFrontCold;
		CHECK( frontSys.addWeatherFront( coldFront ) );

		for ( int s = 0; s < 80; ++s ) {
			frontSys.stepWeatherFixed( 60.0 );
		}
		const auto& frontCore = frontSys.weatherCell( 16u, 16u );
		const auto& clearFar = frontSys.weatherCell( 2u, 16u );
		CHECK( frontCore.frontConvergencePerS > 1.0e-4f );
		CHECK( frontCore.verticalVelMps > clearFar.verticalVelMps + 0.1f );
		CHECK( frontCore.temperatureK > 265.0f && frontCore.temperatureK < 310.0f );
		CHECK( frontCore.precipRateMmHr > clearFar.precipRateMmHr + 1.0f );
		CHECK( frontCore.lightningFlashRateHz > clearFar.lightningFlashRateHz );
		CHECK( frontCore.lightningFlashRateHz > 0.05f );
	}

	// 4. Astronomical seasonal solstice daylight & insolation inversion between NH (+45) and SH (-45).
	SphericalPlanetModel planet( baseCfg.planet );
	const double latNH = 45.0 * kPlanetaryDegToRad;
	const double latSH = -45.0 * kPlanetaryDegToRad;
	const SolarEphemerisSample juneNH = planet.evaluateSolarEphemeris( 172.0, 12.0, latNH, 0.0 );
	const SolarEphemerisSample juneSH = planet.evaluateSolarEphemeris( 172.0, 12.0, latSH, 0.0 );
	const SolarEphemerisSample decNH = planet.evaluateSolarEphemeris( 355.0, 12.0, latNH, 0.0 );
	const SolarEphemerisSample decSH = planet.evaluateSolarEphemeris( 355.0, 12.0, latSH, 0.0 );
	const SolarEphemerisSample eqNH = planet.evaluateSolarEphemeris( 80.0, 12.0, latNH, 0.0 );
	const SolarEphemerisSample eqSH = planet.evaluateSolarEphemeris( 80.0, 12.0, latSH, 0.0 );

	CHECK( juneNH.solarDeclinationRad * kPlanetaryRadToDeg > 23.0 );
	CHECK( decNH.solarDeclinationRad * kPlanetaryRadToDeg < -23.0 );
	CHECK( juneNH.daylightHours > 15.0 && juneSH.daylightHours < 9.0 );
	CHECK( decSH.daylightHours > 15.0 && decNH.daylightHours < 9.0 );
	CHECK( juneNH.surfaceInsolationWm2 > juneSH.surfaceInsolationWm2 * 2.5 );
	CHECK( decSH.surfaceInsolationWm2 > decNH.surfaceInsolationWm2 * 2.5 );
	CHECK_NEAR( juneNH.daylightHours, decSH.daylightHours, 0.1 );
	CHECK_NEAR( eqNH.daylightHours, 12.0, 0.05 );
	CHECK_NEAR( eqSH.daylightHours, 12.0, 0.05 );

	std::cout << "[PASS] Suite 6b: Coriolis cyclone (NH vE=" << nhEastV << " / SH vE=" << shEastV
			  << "), frontal lightning, solstice inversion (June NH=" << juneNH.daylightHours
			  << "h / SH=" << juneSH.daylightHours << "h, Dec SH=" << decSH.daylightHours << "h)\n";
}

// Suite 7: Watershed runoff hydrology, post-fire ecological succession & bounded Lotka-Volterra food web.
void testHydrologySuccessionAndEcology() {
	using namespace engine::core;
	using namespace engine::world::planetary;

	ConfigRegistry reg;
	auto defRes = PlanetaryAndLivingEcologyConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( !defRes ) {
		return;
	}
	PlanetaryAndLivingEcologySystem sys( *defRes.value() );
	const uint32_t w = sys.gridWidth();
	const uint32_t h = sys.gridHeight();

	// 1. Watershed V-valley basin sloping down toward central river channel at x=16, outlet at y=0.
	std::vector<float> basinHeights( static_cast<size_t>( w ) * static_cast<size_t>( h ), 0.0f );
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			const float valleyWall = std::abs( static_cast<float>( x ) - 16.0f ) * 45.0f;
			const float downstreamSlope = static_cast<float>( y ) * 12.0f;
			basinHeights[y * w + x] = valleyWall + downstreamSlope;
		}
	}
	sys.setElevationField( basinHeights );

	// Apply uniform temperate rain across the watershed.
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			WeatherCellState wc = sys.weatherCell( x, y );
			wc.temperatureK = 288.15f;
			wc.precipRateMmHr = 1.5f;
			wc.snowRateMmHr = 0.0f;
			sys.setCellWeather( x, y, wc );
		}
	}

	sys.stepEcologyFixed( 2.0 );
	const float headwaterDischarge = sys.ecologyCell( 2u, h - 2u ).riverDischargeM3S;
	const float mouthDischarge = sys.ecologyCell( 16u, 1u ).riverDischargeM3S;
	const float headwaterMoisture = sys.ecologyCell( 2u, h - 2u ).soilMoisture01;
	const float mouthMoisture = sys.ecologyCell( 16u, 1u ).soilMoisture01;
	CHECK( mouthDischarge > headwaterDischarge * 10.0f );
	CHECK( mouthMoisture >= headwaterMoisture );

	// 2. Post-fire succession: Ash -> PioneerGrass -> Shrubland -> YoungForest -> ClimaxCanopy.
	sys.igniteWildfire( 16u, 16u, 4.0f, 1.0f );
	const auto& burnedInit = sys.ecologyCell( 16u, 16u );
	CHECK( burnedInit.successionStage == kSuccessionAsh );
	CHECK( burnedInit.biomeType == kBiomeScorchedAsh );
	CHECK( burnedInit.ashNutrients01 > 0.7f );
	CHECK( burnedInit.vegetationBiomass01 < 0.05f );

	// Maintain temperate moisture for ecological recovery.
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			WeatherCellState wc = sys.weatherCell( x, y );
			wc.temperatureK = 288.15f;
			wc.precipRateMmHr = 0.30f;
			wc.snowRateMmHr = 0.0f;
			sys.setCellWeather( x, y, wc );
		}
	}

	bool sawAsh = true;
	bool sawPioneer = false;
	bool sawShrub = false;
	bool sawYoungForest = false;
	bool sawClimax = false;
	double minPreySeen = 1.0e9;
	double maxPreySeen = 0.0;
	double minPredSeen = 1.0e9;
	double maxPredSeen = 0.0;

	// Simulate 35 ecological years in 10-day increments.
	const auto& ecCfg = sys.config().ecology;
	for ( int stepIdx = 0; stepIdx < 1280; ++stepIdx ) {
		sys.stepEcologyFixed( 10.0 );
		const auto& cell = sys.ecologyCell( 16u, 16u );
		if ( cell.successionStage == kSuccessionPioneerGrass ) {
			sawPioneer = true;
		} else if ( cell.successionStage == kSuccessionShrubland ) {
			sawShrub = true;
		} else if ( cell.successionStage == kSuccessionYoungForest ) {
			sawYoungForest = true;
		} else if ( cell.successionStage == kSuccessionClimaxCanopy ) {
			sawClimax = true;
		}

		// Track trophic populations at an unburned reference cell to verify bounded coexistence.
		const auto& refCell = sys.ecologyCell( 8u, 8u );
		CHECK( refCell.preyDensity >= 0.0f && refCell.preyDensity <= ecCfg.maxPreyPerKm2 * 1.5f );
		CHECK( refCell.predatorDensity >= 0.0f && refCell.predatorDensity <= ecCfg.maxPreyPerKm2 * 0.5f );
		CHECK( refCell.scavengerDensity >= 0.0f &&
			   refCell.scavengerDensity <= ecCfg.maxScavengerPerKm2 * 1.5f );
		CHECK( refCell.pollinatorDensity >= 0.0f &&
			   refCell.pollinatorDensity <= ecCfg.maxPollinatorPerKm2 * 1.5f );
		minPreySeen = std::min( minPreySeen, static_cast<double>( refCell.preyDensity ) );
		maxPreySeen = std::max( maxPreySeen, static_cast<double>( refCell.preyDensity ) );
		minPredSeen = std::min( minPredSeen, static_cast<double>( refCell.predatorDensity ) );
		maxPredSeen = std::max( maxPredSeen, static_cast<double>( refCell.predatorDensity ) );
	}

	CHECK( sawAsh && sawPioneer && sawShrub && sawYoungForest && sawClimax );
	const auto& recovered = sys.ecologyCell( 16u, 16u );
	CHECK( recovered.successionStage == kSuccessionClimaxCanopy );
	CHECK( recovered.canopyCover01 >= ecCfg.climaxCanopyThreshold );
	CHECK( recovered.ashNutrients01 < 0.05f );

	// Verify 4-species coexistence & non-explosion at year 35.
	const auto& foodRef = sys.ecologyCell( 8u, 8u );
	CHECK( minPreySeen > 5.0 && maxPreySeen < ecCfg.maxPreyPerKm2 * 1.5 );
	CHECK( minPredSeen > 0.5 && maxPredSeen < ecCfg.maxPreyPerKm2 * 0.5 );
	CHECK( foodRef.scavengerDensity > 1.0f );
	CHECK( foodRef.pollinatorDensity > 20.0f );

	const PlanetaryTelemetry tel = sys.computeTelemetry();
	CHECK( tel.nonFiniteCount == 0u );

	std::cout << "[PASS] Suite 7: Watershed runoff (mouth=" << mouthDischarge
			  << " vs ridge=" << headwaterDischarge << " m^3/s), post-fire 5-stage succession, "
			  << "bounded food-web (prey=" << foodRef.preyDensity << ", pred=" << foodRef.predatorDensity
			  << ", scav=" << foodRef.scavengerDensity << ", pol=" << foodRef.pollinatorDensity << ")\n";
}

// Suite 8: PhysicalFieldBus live integration, 0 steady-state allocations, determinism & 0 NaN/Inf.
void testFieldBusIntegrationZeroAllocAndDeterminism() {
	using namespace engine::core;
	using namespace engine::core::fields;
	using namespace engine::world::planetary;

	ConfigRegistry reg;
	auto defRes = PlanetaryAndLivingEcologyConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( !defRes ) {
		return;
	}
	const PlanetaryAndLivingEcologyConfig cfg = *defRes.value();

	PhysicalFieldBus bus;
	bus.initialize( PhysicalFieldBusConfig{} );

	PlanetaryAndLivingEcologySystem sysA( cfg );
	PlanetaryAndLivingEcologySystem sysB( cfg );

	// Add identical cyclone and terrain ridge to both systems for determinism + FieldBus proof.
	const uint32_t w = sysA.gridWidth();
	const uint32_t h = sysA.gridHeight();
	std::vector<float> heights( static_cast<size_t>( w ) * static_cast<size_t>( h ), 0.0f );
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			const float d = ( static_cast<float>( x ) - 16.0f ) / 3.5f;
			heights[y * w + x] = 2200.0f * std::exp( -( d * d ) );
		}
	}
	sysA.setElevationField( heights );
	sysB.setElevationField( heights );

	CycloneFeature cyc{};
	cyc.centerXM = -16000.0f;
	cyc.centerYM = 8000.0f;
	cyc.coreRadiusM = 35000.0f;
	cyc.pressureDropPa = 2800.0f;
	cyc.steeringVelEastMps = 3.0f;
	cyc.steeringVelNorthMps = 1.0f;
	CHECK( sysA.addCyclone( cyc ) );
	CHECK( sysB.addCyclone( cyc ) );

	CHECK( sysA.attachToFieldBus( bus ) );
	CHECK( sysA.isAttachedToFieldBus() );
	CHECK( bus.velocityPressure().producerCount() == 1u );
	CHECK( bus.thermalPhase().producerCount() == 1u );

	// Pre-allocate GPU packing destination buffers outside the steady-state probe.
	std::vector<WeatherCellGpu> gpuWeather( static_cast<size_t>( w ) * static_cast<size_t>( h ) );
	std::vector<EcologyCellGpu> gpuEcology( static_cast<size_t>( w ) * static_cast<size_t>( h ) );

	OrbitalState orb = sysA.planetModel().makeCircularOrbit( 420000.0, 0.5 );
	VelocityPressureSample vpSample{};
	ThermalSample thSample{};
	PlanetaryTelemetry telA{};
	PlanetaryTelemetry telB{};
	uint64_t steadyAllocs = 0ull;

	{
		ScopedZeroAllocProbe probe;
		for ( int frame = 0; frame < 60; ++frame ) {
			(void)sysA.step( 60.0 );
			(void)sysB.step( 60.0 );
			sysA.planetModel().propagateOrbit( orb, 60.0, false );

			const WorldCoord64 camPos = sysA.floatingOrigin().makeCoordFromAbsoluteMeters(
				Double3{ -8000.0 + frame * 120.0, 4000.0, 120.0 } );
			(void)sysA.floatingOrigin().updateCamera( camPos );

			const simd_float3 queryLocal{ 0.0f, 0.0f, 120.0f };
			vpSample = bus.velocityPressure().sampleVelocityPressure( queryLocal );
			thSample = bus.thermalPhase().sampleThermal( queryLocal );

			sysA.packWeatherGpu( gpuWeather );
			sysA.packEcologyGpu( gpuEcology );
		}
		telA = sysA.computeTelemetry();
		telB = sysB.computeTelemetry();
		steadyAllocs = probe.allocations();
	}

	CHECK( steadyAllocs == 0ull );
	CHECK( telA.nonFiniteCount == 0u );
	CHECK( telB.nonFiniteCount == 0u );
	CHECK( telA.weatherSteps == 60ull );
	CHECK( telA.ecologySteps == 60ull );

	// Verify PhysicalFieldBus samples reflect live planetary weather state.
	CHECK( std::isfinite( vpSample.velX ) && std::isfinite( vpSample.velY ) );
	CHECK( std::hypot( vpSample.velX, vpSample.velY ) > 1.0f );
	CHECK( vpSample.densityKgM3 > 0.5f && vpSample.densityKgM3 < 1.6f );
	CHECK( thSample.temperatureK > 220.0f && thSample.temperatureK < 330.0f );
	CHECK( thSample.ambientWindMps > 1.0f );
	CHECK( thSample.heatFluxWm2 > 50.0f );
	CHECK( thSample.relativeHumidity01 > 0.05f && thSample.relativeHumidity01 <= 1.0f );

	// Verify bit-identical determinism between sysA and sysB.
	CHECK( std::memcmp( sysA.weatherGrid().data(), sysB.weatherGrid().data(),
						sysA.weatherGrid().size() * sizeof( WeatherCellState ) ) == 0 );
	CHECK( std::memcmp( sysA.ecologyGrid().data(), sysB.ecologyGrid().data(),
						sysA.ecologyGrid().size() * sizeof( EcologyCellState ) ) == 0 );

	sysA.detachFromFieldBus();
	CHECK( !sysA.isAttachedToFieldBus() );
	CHECK( bus.velocityPressure().producerCount() == 0u );
	CHECK( bus.thermalPhase().producerCount() == 0u );

	// Verify RAII auto-detach on scope exit.
	{
		PlanetaryAndLivingEcologySystem scopedSys( cfg );
		CHECK( scopedSys.attachToFieldBus( bus ) );
		CHECK( bus.velocityPressure().producerCount() == 1u );
	}
	CHECK( bus.velocityPressure().producerCount() == 0u );
	CHECK( bus.thermalPhase().producerCount() == 0u );

	std::cout << "[PASS] Suite 8: PhysicalFieldBus live integration (wind=" << thSample.ambientWindMps
			  << " m/s, T=" << thSample.temperatureK << " K, insol=" << thSample.heatFluxWm2
			  << " W/m^2), steadyAllocs=" << steadyAllocs << ", deterministic bit-exact, 0 NaN/Inf\n";
}

} // namespace

int main() {
	testAbiAndMetalGpu();
	testMirroredConfigAndNegativeOverrides();
	testOptInZeroCostDisabledPath();
	testLargeWorldCoordsAndFloatingOrigin();
	testGeodesyGravityAndAtmosphere();
	testOrbitalMechanicsAndReentry();
	testMesoscaleWeatherAndSeasonalCycle();
	testHydrologySuccessionAndEcology();
	testFieldBusIntegrationZeroAllocAndDeterminism();

	if ( gFailures != 0 ) {
		std::cerr << "[FAIL] PlanetaryAndEcologyTest completed with " << gFailures << " failure(s)\n";
		return 1;
	}
	std::cout << "[PASS] PlanetaryAndEcologyTest: ALL 9 SUITES PASSED (0 failures)\n";
	return 0;
}
