// Verification suite for Cosserat Ropes/Cables/Chains + Electromagnetism, Conduction & Fire/Pyrolysis:
//   - OrraMetal/Engine/Physics/Fields/CosseratRopesAndElectromagnetism.h
//   - OrraMetal/Engine/Physics/Fields/CosseratRopesAndElectromagnetism.hpp
//   - OrraMetal/Engine/Config/Physics/Fields/cosserat_ropes_and_electromagnetism_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Fields/CosseratRopesAndElectromagnetism.hpp"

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

[[nodiscard]] bool isFinite3( simd_float3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

[[nodiscard]] bool isFinite4( simd_float4 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ) && std::isfinite( v.w );
}

[[nodiscard]] engine::physics::fields::CircuitNodeDesc
makeCircuitNode( float x, float y, float z, float voltageV, bool isFixed, bool canArc = false ) noexcept {
	engine::physics::fields::CircuitNodeDesc d{};
	d.worldPosM = simd_float3{ x, y, z };
	d.initialVoltageV = voltageV;
	d.fixedVoltageV = voltageV;
	d.isFixedVoltage = isFixed;
	d.canArc = canArc;
	return d;
}

// 1. Shared POD ABI sizes & live Metal 3.1 GPU round-trip.
void testAbiAndMetalGpu() {
	using namespace engine::physics::fields;

	static_assert( sizeof( CosseratNodeGpu ) == 48u );
	static_assert( sizeof( CosseratElementGpu ) == 48u );
	static_assert( sizeof( ElectricalArcSegmentGpu ) == 32u );
	static_assert( sizeof( MagneticBodyGpu ) == 48u );
	static_assert( sizeof( CombustionCellGpu ) == 48u );
	static_assert( std::is_trivially_copyable_v<CosseratNodeGpu> );
	static_assert( std::is_trivially_copyable_v<CosseratElementGpu> );
	static_assert( std::is_trivially_copyable_v<ElectricalArcSegmentGpu> );
	static_assert( std::is_trivially_copyable_v<MagneticBodyGpu> );
	static_assert( std::is_trivially_copyable_v<CombustionCellGpu> );

	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		CHECK( device != nil );
		if ( device == nil ) {
			return;
		}

		const auto root = engine::core::detail::discoverConfigRoot( {} );
		const auto headerPath = root / "Engine" / "Physics" / "Fields" / "CosseratRopesAndElectromagnetism.h";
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
kernel void verifyCosseratEmAbi(
	device uint32_t* outSizes [[buffer(0)]],
	device engine::physics::fields::ElectricalArcSegmentGpu* outArc [[buffer(1)]],
	device engine::physics::fields::CombustionCellGpu* outCell [[buffer(2)]],
	uint tid [[thread_position_in_grid]] ) {
	if ( tid != 0u ) {
		return;
	}
	using namespace engine::physics::fields;
	outSizes[0] = static_cast<uint32_t>( sizeof( CosseratNodeGpu ) );
	outSizes[1] = static_cast<uint32_t>( sizeof( CosseratElementGpu ) );
	outSizes[2] = static_cast<uint32_t>( sizeof( ElectricalArcSegmentGpu ) );
	outSizes[3] = static_cast<uint32_t>( sizeof( MagneticBodyGpu ) );
	outSizes[4] = static_cast<uint32_t>( sizeof( CombustionCellGpu ) );

	ElectricalArcSegmentGpu arc;
	arc.startX = 0.0f;
	arc.startY = 1.0f;
	arc.startZ = 2.0f;
	arc.currentAmp = 10800.0f;
	arc.endX = 0.05f;
	arc.endY = 1.0f;
	arc.endZ = 2.0f;
	arc.temperatureK = 7280.0f;
	outArc[0] = arc;

	CombustionCellGpu cell;
	cell.posX = 1.5f;
	cell.posY = -0.5f;
	cell.posZ = 0.0f;
	cell.temperatureK = 980.0f;
	cell.fuelMassKg = 1.25f;
	cell.volatileMassKg = 0.08f;
	cell.charMassKg = 0.14f;
	cell.oxygenFrac01 = 0.18f;
	cell.heatReleaseRateW = 42000.0f;
	cell.wetness01 = 0.05f;
	cell.phase = kCombustionFlaming;
	cell.fuelKind = kFuelKindOilSlick;
	outCell[0] = cell;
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
		id<MTLFunction> fn = [lib newFunctionWithName:@"verifyCosseratEmAbi"];
		CHECK( fn != nil );
		id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
		CHECK( pso != nil );
		if ( pso == nil ) {
			return;
		}

		id<MTLBuffer> sizesBuf = [device newBufferWithLength:sizeof( uint32_t ) * 8u
													 options:MTLResourceStorageModeShared];
		id<MTLBuffer> arcBuf = [device newBufferWithLength:sizeof( ElectricalArcSegmentGpu )
												   options:MTLResourceStorageModeShared];
		id<MTLBuffer> cellBuf = [device newBufferWithLength:sizeof( CombustionCellGpu )
													options:MTLResourceStorageModeShared];
		id<MTLCommandQueue> queue = [device newCommandQueue];
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:sizesBuf offset:0 atIndex:0];
		[enc setBuffer:arcBuf offset:0 atIndex:1];
		[enc setBuffer:cellBuf offset:0 atIndex:2];
		[enc dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 1, 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* gpuSizes = static_cast<const uint32_t*>( sizesBuf.contents );
		CHECK( gpuSizes[0] == 48u );
		CHECK( gpuSizes[1] == 48u );
		CHECK( gpuSizes[2] == 32u );
		CHECK( gpuSizes[3] == 48u );
		CHECK( gpuSizes[4] == 48u );

		const auto* gpuArc = static_cast<const ElectricalArcSegmentGpu*>( arcBuf.contents );
		CHECK_NEAR( gpuArc->currentAmp, 10800.0f, 1e-3f );
		CHECK_NEAR( gpuArc->temperatureK, 7280.0f, 1e-3f );

		const auto* gpuCell = static_cast<const CombustionCellGpu*>( cellBuf.contents );
		CHECK_NEAR( gpuCell->temperatureK, 980.0f, 1e-3f );
		CHECK( gpuCell->phase == kCombustionFlaming );
		CHECK( gpuCell->fuelKind == kFuelKindOilSlick );
	}
	std::cout << "[PASS] Shared POD ABI + Metal 3.1 live GPU round-trip\n";
}

// 2. Strict mirrored JSON config loading, positive overrides & negative controls.
void testMirroredConfigAndOverrides() {
	using namespace engine::core;
	using namespace engine::physics::fields;

	ConfigRegistry reg;
	auto defRes = CosseratRopesAndElectromagnetismConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( !defRes ) {
		std::cerr << "[FAIL] Default config load failed: " << defRes.error().format() << "\n";
		return;
	}

	const CosseratRopesAndElectromagnetismConfig& defCfg = *defRes.value();
	CHECK( defCfg.isValid() );
	CHECK( defCfg.enabled == true );
	CHECK( defCfg.enableCosseratRopes == true );
	CHECK( defCfg.enableElectromagnetism == true );
	CHECK( defCfg.enablePyrolysisFire == true );
	CHECK( defCfg.fixedSubstepsPerStep == 8u );
	CHECK( defCfg.cosseratSolverIterations == 4u );
	CHECK_NEAR( defCfg.gravityMps2, -9.80665f, 1e-4f );
	CHECK_NEAR( defCfg.airBreakdownDryVPerM, 3.0e6f, 1.0f );
	CHECK_NEAR( defCfg.wetSaltwaterConductivitySm, 5.0f, 1e-5f );
	CHECK_NEAR( defCfg.flashoverTempK, 873.15f, 1e-3f );
	CHECK_NEAR( defCfg.flashoverHeatFluxWm2, 20000.0f, 1e-2f );

	// Positive partial override.
	reg.setEngineOverrideJson(
		"Physics/Fields/CosseratRopesAndElectromagnetism",
		R"({"fixed_substeps_per_step": 12, "wind_spread_gain": 2.4, "arc_stepped_leader_segments": 10})" );
	auto upRes = reg.reloadIfModified( "Engine/Physics/Fields/CosseratRopesAndElectromagnetism" );
	CHECK( static_cast<bool>( upRes ) );
	if ( upRes ) {
		CHECK( upRes.value() == ReloadStatus::Reloaded );
		const auto& cfg = reg.get<CosseratRopesAndElectromagnetismConfig>();
		CHECK( cfg.fixedSubstepsPerStep == 12u );
		CHECK_NEAR( cfg.windSpreadGain, 2.4f, 1e-5f );
		CHECK( cfg.arcSteppedLeaderSegments == 10u );
	}

	// Negative override controls must fail with exact typed ConfigErrorCode & preserve valid generation.
	const std::pair<const char*, ConfigErrorCode> badPatches[] = {
		{ R"({"fixed_substeps_per_step": 0})", ConfigErrorCode::RangeViolation },
		{ R"({"fixed_substeps_per_step": 128})", ConfigErrorCode::RangeViolation },
		{ R"({"cable_recoil_energy_fraction": 1.5})", ConfigErrorCode::RangeViolation },
		{ R"({"min_oxygen_flaming_frac": 0.24, "ambient_oxygen_frac": 0.20})",
		  ConfigErrorCode::RangeViolation },
		{ R"({"enable_cosserat_ropes": "yes"})", ConfigErrorCode::TypeMismatch },
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"unknown_magnetic_knob": 42})", ConfigErrorCode::UnknownKey },
	};
	for ( const auto& [patch, expectedCode] : badPatches ) {
		reg.setEngineOverrideJson( "Physics/Fields/CosseratRopesAndElectromagnetism", patch );
		auto bad = reg.reloadIfModified( "Engine/Physics/Fields/CosseratRopesAndElectromagnetism" );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		CHECK( reg.get<CosseratRopesAndElectromagnetismConfig>().fixedSubstepsPerStep == 12u );
	}

	// Missing required key negative control.
	auto parsedMissing =
		parseConfigJson( R"({"schema_version": 1, "enabled": true})", "missing_cosserat_em_key.json" );
	CHECK( static_cast<bool>( parsedMissing ) );
	if ( parsedMissing ) {
		auto cfgRes = CosseratRopesAndElectromagnetismConfig::fromConfig( parsedMissing.value().asObject(),
																		  "missing_cosserat_em_key.json" );
		CHECK( !cfgRes );
		if ( !cfgRes ) {
			CHECK( cfgRes.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}

	std::cout << "[PASS] Mirrored JSON config schema + positive/negative overrides + missing key checks\n";
}

// 3. Opt-in zero-cost disabled path (0 allocated bytes, 0 heap allocs).
void testOptInZeroCost() {
	using namespace engine::physics::fields;

	CosseratRopesAndElectromagnetismConfig disabledCfg{};
	disabledCfg.enabled = false;

	uint64_t allocs = 999ull;
	size_t bytes = 999u;
	uint32_t rodId = 0u;
	uint32_t nodeId = 0u;
	uint32_t magId = 0u;
	uint32_t cellId = 0u;
	{
		ScopedZeroAllocProbe probe;
		CosseratAndElectromagnetismWorld world( disabledCfg );
		bytes = world.allocatedBytes();
		rodId = world.addRod( CosseratRodDesc{} );
		nodeId = world.addCircuitNode( CircuitNodeDesc{} );
		magId = world.addMagneticBody( MagneticBodyDesc{} );
		cellId = world.addCombustionCell( CombustionCellDesc{} );
		world.step( 1.0f / 60.0f );
		allocs = probe.allocations();
	}
	CHECK( allocs == 0ull );
	CHECK( bytes == 0u );
	CHECK( rodId == kInvalidFieldEntityId );
	CHECK( nodeId == kInvalidFieldEntityId );
	CHECK( magId == kInvalidFieldEntityId );
	CHECK( cellId == kInvalidFieldEntityId );

	std::cout << "[PASS] Opt-in zero-cost disabled path (0 bytes, 0 allocs)\n";
}

// 4. Cosserat Rods: Catenary sag, Twist-to-Writhe Plectoneme, Steel Cable Recoil, Grapple Reel + Pulley,
//    Pressurized Fire Hose, Helical Spring & Linked Chain.
void testCosseratRods() {
	using namespace engine::physics::fields;
	constexpr float kDt = 1.0f / 60.0f;

	// 4a. Catenary sag vs independent analytical catenary oracle (L = 4.0 m, span S = 3.0 m -> sag ~= 1.177 m).
	{
		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		CosseratRodDesc rope{};
		rope.kind = kRodKindRope;
		rope.startM = simd_float3{ 0.0f, 0.0f, 5.0f };
		rope.endM = simd_float3{ 4.0f, 0.0f, 5.0f };
		rope.segmentCount = 20u;
		rope.radiusM = 0.008f;
		rope.totalMassKg = 2.0f;
		rope.stretchStiffnessN = 40000.0f;
		rope.shearStiffnessN = 12000.0f;
		rope.bendStiffnessNm2 = 0.004f;
		rope.twistStiffnessNm2 = 0.004f;
		rope.dampingScale = 3.5f;
		rope.pinStart = true;
		rope.pinEnd = true;

		const uint32_t rodId = world.addRod( rope );
		CHECK( rodId != kInvalidFieldEntityId );

		// Bring right anchor smoothly from x = 4.0 m to x = 3.0 m so slack hangs as a catenary.
		for ( int s = 0; s < 60; ++s ) {
			const float frac = static_cast<float>( s + 1 ) / 60.0f;
			world.setRodNodePosition( rodId, 20u, simd_float3{ 4.0f - 1.0f * frac, 0.0f, 5.0f } );
			world.step( kDt );
		}
		for ( int s = 0; s < 300; ++s ) {
			world.step( kDt );
		}

		const simd_float3 mid = world.rodNodePosition( rodId, 10u );
		const float sagM = 5.0f - mid.z;
		const float arcLen = world.rodTotalArcLength( rodId );
		// Exact analytical catenary for L=4, S=3: 2*a*sinh(1.5/a)=4 => a=1.1101, sag=a*(cosh(1.5/a)-1)=1.177 m.
		CHECK_NEAR( mid.x, 1.5f, 0.08f );
		CHECK_NEAR( mid.y, 0.0f, 0.02f );
		CHECK_NEAR( sagM, 1.177f, 0.09f );
		CHECK_NEAR( arcLen, 4.0f, 0.08f );
	}

	// 4b. Twist-to-writhe buckling (phone-cord plectoneme): 0-twist control stays planar; 6*pi twisted rod
	//     buckles 3D out-of-plane into Z and trades internal twist into writhe!
	{
		CosseratRopesAndElectromagnetismConfig cfg{};
		cfg.fixedSubstepsPerStep = 8u;
		cfg.cosseratSolverIterations = 6u;
		CosseratAndElectromagnetismWorld world( cfg );

		auto makeBuckleRod = [&]( float yOffsetM ) -> uint32_t {
			CosseratRodDesc d{};
			d.kind = kRodKindRope;
			d.startM = simd_float3{ 0.0f, yOffsetM, 0.0f };
			d.endM = simd_float3{ 2.0f, yOffsetM, 0.0f };
			d.segmentCount = 20u;
			d.radiusM = 0.008f;
			d.totalMassKg = 0.4f;
			d.stretchStiffnessN = 25000.0f;
			d.shearStiffnessN = 10000.0f;
			d.bendStiffnessNm2 = 0.04f;
			d.twistStiffnessNm2 = 0.12f;
			d.dampingScale = 1.5f;
			d.gravityScale = 0.0f;
			d.pinStart = true;
			d.pinEnd = true;
			d.clampStartOrientation = true;
			d.clampEndOrientation = true;
			const uint32_t id = world.addRod( d );
			// Identical strictly planar XY initial perturbation (z == 0 everywhere).
			for ( uint32_t i = 1u; i < 20u; ++i ) {
				const float f = static_cast<float>( i ) / 20.0f;
				const float bump = 0.025f * std::sin( kPi * f );
				world.setRodNodePosition( id, i, simd_float3{ 2.0f * f, yOffsetM + bump, 0.0f } );
			}
			return id;
		};

		const uint32_t controlRod = makeBuckleRod( 0.0f );
		const uint32_t twistedRod = makeBuckleRod( 5.0f );
		const simd_float4 baseEndQ = world.rodElementOrientation( twistedRod, 19u );
		const float targetTwistRad = 3.0f * kTwoPi; // 3 full turns = 6*pi rad

		for ( int s = 0; s < 150; ++s ) {
			const float frac = static_cast<float>( s + 1 ) / 150.0f;
			const float endX = 2.0f - 0.55f * frac;
			world.setRodNodePosition( controlRod, 20u, simd_float3{ endX, 0.0f, 0.0f } );
			world.setRodNodePosition( twistedRod, 20u, simd_float3{ endX, 5.0f, 0.0f } );
			const simd_float4 twistQ =
				crem_detail::qFromAxisAngle( crem_detail::v3( 0.0f, 0.0f, 1.0f ), targetTwistRad * frac );
			world.setRodElementOrientation( twistedRod, 19u, crem_detail::qMul( baseEndQ, twistQ ) );
			world.step( kDt );
		}
		for ( int s = 0; s < 120; ++s ) {
			world.step( kDt );
		}

		float controlMaxAbsZ = 0.0f;
		float twistedMaxAbsZ = 0.0f;
		for ( uint32_t i = 0u; i <= 20u; ++i ) {
			controlMaxAbsZ = std::max( controlMaxAbsZ, std::fabs( world.rodNodePosition( controlRod, i ).z ) );
			twistedMaxAbsZ = std::max( twistedMaxAbsZ, std::fabs( world.rodNodePosition( twistedRod, i ).z ) );
		}
		const float remainingTwist = std::fabs( world.rodIntegratedTwistRad( twistedRod ) );
		CHECK( controlMaxAbsZ < 1.0e-3f );
		CHECK( twistedMaxAbsZ > 0.05f );
		CHECK( remainingTwist < 0.92f * targetTwistRad );
	}

	// 4c. Steel cable tensile snap-back recoil + coupled electrical open-circuit on snap.
	{
		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		CosseratRodDesc cable{};
		cable.kind = kRodKindSteelCable;
		cable.startM = simd_float3{ 0.0f, 0.0f, 1.0f };
		cable.endM = simd_float3{ 2.0f, 0.0f, 1.0f };
		cable.segmentCount = 10u;
		cable.radiusM = 0.006f;
		cable.totalMassKg = 1.0f;
		cable.stretchStiffnessN = 50000.0f;
		cable.shearStiffnessN = 20000.0f;
		cable.bendStiffnessNm2 = 0.15f;
		cable.twistStiffnessNm2 = 0.12f;
		cable.ultimateTensileForceN = 500.0f;
		cable.gravityScale = 0.0f;
		cable.pinStart = true;
		cable.pinEnd = true;

		const uint32_t cableId = world.addRod( cable );
		const uint32_t nHot = world.addCircuitNode( makeCircuitNode( 0.0f, 0.0f, 1.0f, 12.0f, true ) );
		const uint32_t nGnd = world.addCircuitNode( makeCircuitNode( 2.0f, 0.0f, 1.0f, 0.0f, true ) );
		CircuitBranchDesc wire{};
		wire.nodeA = nHot;
		wire.nodeB = nGnd;
		wire.kind = kCircuitElemWire;
		wire.resistanceOhm = 2.0f;
		wire.linkedRodId = cableId;
		const uint32_t wireBranch = world.addCircuitBranch( wire );

		world.step( kDt );
		CHECK( !world.isRodSnapped( cableId ) );
		CHECK_NEAR( world.circuitBranchCurrent( wireBranch ), 6.0f, 1e-2f );

		float peakRecoilSpeed = 0.0f;
		for ( int s = 0; s < 40; ++s ) {
			const float pullX = 2.0f + 0.003f * static_cast<float>( s + 1 );
			world.setRodNodePosition( cableId, 10u, simd_float3{ pullX, 0.0f, 1.0f } );
			world.step( kDt );
			peakRecoilSpeed = std::max( peakRecoilSpeed, world.telemetry().maxCableRecoilSpeedMps );
		}
		world.step( kDt );
		CHECK( world.isRodSnapped( cableId ) );
		CHECK( world.telemetry().snappedElements >= 1u );
		CHECK( peakRecoilSpeed > 2.0f );
		CHECK_NEAR( world.circuitBranchCurrent( wireBranch ), 0.0f, 1e-4f );
	}

	// 4d. Grappling hook reel-in + pulley obstacle wrap (non-penetration & payload lift).
	{
		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		const simd_float3 pulleyCenter{ 2.0f, 0.0f, 3.8f };
		const float pulleyRadius = 0.35f;
		const uint32_t pulleyId = world.addPulleyObstacle( pulleyCenter, pulleyRadius, 0.15f );
		CHECK( pulleyId != kInvalidFieldEntityId );

		CosseratRodDesc grapple{};
		grapple.kind = kRodKindGrapplingHook;
		grapple.startM = simd_float3{ 0.0f, 0.0f, 4.2f };
		grapple.endM = simd_float3{ 3.5f, 0.0f, 4.2f };
		grapple.segmentCount = 16u;
		grapple.radiusM = 0.01f;
		grapple.totalMassKg = 1.0f;
		grapple.stretchStiffnessN = 35000.0f;
		grapple.shearStiffnessN = 10000.0f;
		grapple.bendStiffnessNm2 = 0.01f;
		grapple.twistStiffnessNm2 = 0.01f;
		grapple.dampingScale = 2.0f;
		grapple.minSegmentLengthM = 0.05f;
		grapple.maxSegmentLengthM = 0.5f;
		grapple.pinStart = true;
		grapple.pinEnd = false;

		const uint32_t rodId = world.addRod( grapple );
		world.setRodNodeMass( rodId, 16u, 3.0f ); // hanging payload at hook end

		// Let grapple drape over pulley and settle.
		for ( int s = 0; s < 150; ++s ) {
			world.step( kDt );
		}
		const float beforeReelZ = world.rodNodePosition( rodId, 16u ).z;
		const float beforeRestLen = world.rodTotalRestLength( rodId );

		float minDistToPulley = 1.0e9f;
		for ( uint32_t i = 0u; i <= 16u; ++i ) {
			const float d = crem_detail::v3Len( world.rodNodePosition( rodId, i ) - pulleyCenter );
			minDistToPulley = std::min( minDistToPulley, d );
		}
		CHECK( minDistToPulley >= pulleyRadius + grapple.radiusM - 0.02f );

		// Engage grapple winch reel-in (-0.9 m/s).
		world.setGrappleReelRate( rodId, -0.9f );
		for ( int s = 0; s < 90; ++s ) {
			world.step( kDt );
		}
		const float afterReelZ = world.rodNodePosition( rodId, 16u ).z;
		const float afterRestLen = world.rodTotalRestLength( rodId );
		CHECK( afterRestLen < beforeRestLen - 1.0f );
		CHECK( afterReelZ > beforeReelZ + 0.5f );
	}

	// 4e. Pressurized fire hose whipping + 4f. Helical spring Darboux coiling + 4g. Linked chain.
	{
		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		CosseratRodDesc hoseDesc{};
		hoseDesc.kind = kRodKindFireHose;
		hoseDesc.startM = simd_float3{ 0.0f, 0.0f, 1.0f };
		hoseDesc.endM = simd_float3{ 2.0f, 0.0f, 1.0f };
		hoseDesc.segmentCount = 12u;
		hoseDesc.radiusM = 0.03f;
		hoseDesc.totalMassKg = 2.5f;
		hoseDesc.stretchStiffnessN = 30000.0f;
		hoseDesc.shearStiffnessN = 10000.0f;
		hoseDesc.bendStiffnessNm2 = 0.08f;
		hoseDesc.twistStiffnessNm2 = 0.06f;
		hoseDesc.gravityScale = 0.0f;
		hoseDesc.pinStart = true;
		hoseDesc.pinEnd = false;
		hoseDesc.clampStartOrientation = true;

		const uint32_t idleHose = world.addRod( hoseDesc );
		hoseDesc.startM.y = 3.0f;
		hoseDesc.endM.y = 3.0f;
		const uint32_t pressurizedHose = world.addRod( hoseDesc );
		world.setFireHosePressure( pressurizedHose, 600000.0f, 4.0f );

		const uint32_t springId =
			world.addHelicalSpring( simd_float3{ 0.0f, -3.0f, 1.0f }, simd_float3{ 1.0f, 0.0f, 0.0f }, 0.12f,
									0.08f, 2u, 12u, 0.005f, 0.5f, 25000.0f, 0.08f, 0.06f, true );
		CHECK( springId != kInvalidFieldEntityId );
		const float initialSpringSpan = crem_detail::v3Len( world.rodNodePosition( springId, 24u ) -
															world.rodNodePosition( springId, 0u ) );

		CosseratRodDesc chainDesc{};
		chainDesc.kind = kRodKindLinkedChain;
		chainDesc.startM = simd_float3{ 0.0f, -6.0f, 3.0f };
		chainDesc.endM = simd_float3{ 0.0f, -6.0f, 1.5f };
		chainDesc.segmentCount = 8u;
		chainDesc.radiusM = 0.015f;
		chainDesc.totalMassKg = 4.0f;
		chainDesc.stretchStiffnessN = 80000.0f;
		chainDesc.pinStart = true;
		chainDesc.pinEnd = false;
		const uint32_t chainId = world.addRod( chainDesc );
		CHECK( chainId != kInvalidFieldEntityId );

		float maxPressurizedTipSpeed = 0.0f;
		for ( int s = 0; s < 90; ++s ) {
			world.step( kDt );
			maxPressurizedTipSpeed = std::max(
				maxPressurizedTipSpeed, crem_detail::v3Len( world.rodNodeVelocity( pressurizedHose, 12u ) ) );
		}
		const float idleTipSpeed = crem_detail::v3Len( world.rodNodeVelocity( idleHose, 12u ) );
		CHECK( idleTipSpeed < 0.05f );
		CHECK( maxPressurizedTipSpeed > 1.5f );

		const float coiledSpringSpan = crem_detail::v3Len( world.rodNodePosition( springId, 24u ) -
														   world.rodNodePosition( springId, 0u ) );
		CHECK( coiledSpringSpan < 0.75f * initialSpringSpan );
		CHECK_NEAR( world.rodTotalArcLength( chainId ), 1.5f, 0.05f );
	}

	std::cout << "[PASS] Cosserat rods: catenary, twist-to-writhe plectoneme, cable recoil, grapple+pulley, "
				 "hose, spring & chain\n";
}

// 5. Electrical Conduction Networks, Fuse Thermal Blow, Wet-Surface Conduction vs Dry Insulation, & Paschen
// Arcs.
void testElectricalNetworksAndArcing() {
	using namespace engine::core::fields;
	using namespace engine::physics::fields;
	constexpr float kDt = 1.0f / 60.0f;

	// 5a. Kirchhoff voltage divider & floating Thevenin battery parallel load exact analytical oracle.
	{
		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		const uint32_t n12 = world.addCircuitNode( makeCircuitNode( 0.0f, 0.0f, 0.0f, 12.0f, true ) );
		const uint32_t nMid = world.addCircuitNode( makeCircuitNode( 1.0f, 0.0f, 0.0f, 0.0f, false ) );
		const uint32_t nGnd = world.addCircuitNode( makeCircuitNode( 2.0f, 0.0f, 0.0f, 0.0f, true ) );

		CircuitBranchDesc r1{};
		r1.nodeA = n12;
		r1.nodeB = nMid;
		r1.kind = kCircuitElemResistor;
		r1.resistanceOhm = 100.0f;
		const uint32_t b1 = world.addCircuitBranch( r1 );

		CircuitBranchDesc r2{};
		r2.nodeA = nMid;
		r2.nodeB = nGnd;
		r2.kind = kCircuitElemResistor;
		r2.resistanceOhm = 300.0f;
		const uint32_t b2 = world.addCircuitBranch( r2 );

		// Separate battery circuit: 24 V EMF, R_int = 2 Ohm -> parallel 10 Ohm || 10 Ohm (R_eq = 5 Ohm).
		const uint32_t nBatNeg = world.addCircuitNode( makeCircuitNode( 0.0f, 2.0f, 0.0f, 0.0f, true ) );
		const uint32_t nBatPos = world.addCircuitNode( makeCircuitNode( 1.0f, 2.0f, 0.0f, 0.0f, false ) );
		CircuitBranchDesc batt{};
		batt.nodeA = nBatNeg;
		batt.nodeB = nBatPos;
		batt.kind = kCircuitElemBattery;
		batt.resistanceOhm = 2.0f;
		batt.voltageSourceV = 24.0f;
		const uint32_t bBatt = world.addCircuitBranch( batt );

		CircuitBranchDesc loadA{};
		loadA.nodeA = nBatPos;
		loadA.nodeB = nBatNeg;
		loadA.kind = kCircuitElemResistor;
		loadA.resistanceOhm = 10.0f;
		const uint32_t bLoadA = world.addCircuitBranch( loadA );
		const uint32_t bLoadB = world.addCircuitBranch( loadA );

		world.step( kDt );

		CHECK_NEAR( world.circuitNodeVoltage( nMid ), 9.0f, 1e-3f );
		CHECK_NEAR( world.circuitBranchCurrent( b1 ), 0.03f, 1e-4f );
		CHECK_NEAR( world.circuitBranchCurrent( b2 ), 0.03f, 1e-4f );
		CHECK_NEAR( world.circuitBranchPowerW( b1 ), 0.09f, 1e-4f );
		CHECK_NEAR( world.circuitBranchPowerW( b2 ), 0.27f, 1e-4f );

		CHECK_NEAR( world.circuitNodeVoltage( nBatPos ), 120.0f / 7.0f, 1e-3f );
		CHECK_NEAR( world.circuitBranchCurrent( bBatt ), 24.0f / 7.0f, 1e-3f );
		CHECK_NEAR( world.circuitBranchCurrent( bLoadA ), 12.0f / 7.0f, 1e-3f );
		CHECK_NEAR( world.circuitBranchCurrent( bLoadB ), 12.0f / 7.0f, 1e-3f );
	}

	// 5b. Switch + Joule heating I^2*R + thermal fuse blow opening the circuit.
	{
		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		const uint32_t nRail = world.addCircuitNode( makeCircuitNode( 0.0f, 0.0f, 0.0f, 12.0f, true ) );
		const uint32_t nAfterFuse = world.addCircuitNode( makeCircuitNode( 1.0f, 0.0f, 0.0f, 0.0f, false ) );
		const uint32_t nGnd = world.addCircuitNode( makeCircuitNode( 2.0f, 0.0f, 0.0f, 0.0f, true ) );

		CircuitBranchDesc fuse{};
		fuse.nodeA = nRail;
		fuse.nodeB = nAfterFuse;
		fuse.kind = kCircuitElemFuse;
		fuse.resistanceOhm = 0.5f;
		fuse.fuseCurrentRatingA = 5.0f;
		fuse.fuseTripTempK = 420.0f;
		fuse.heatCapacityJK = 0.4f;
		fuse.coolingWPerK = 0.1f;
		const uint32_t bFuse = world.addCircuitBranch( fuse );

		CircuitBranchDesc nomLoad{};
		nomLoad.nodeA = nAfterFuse;
		nomLoad.nodeB = nGnd;
		nomLoad.kind = kCircuitElemResistor;
		nomLoad.resistanceOhm = 10.0f;
		(void)world.addCircuitBranch( nomLoad );

		CircuitBranchDesc shortSw{};
		shortSw.nodeA = nAfterFuse;
		shortSw.nodeB = nGnd;
		shortSw.kind = kCircuitElemSwitch;
		shortSw.resistanceOhm = 0.5f;
		shortSw.switchClosed = false;
		const uint32_t bShort = world.addCircuitBranch( shortSw );

		// Nominal load: fuse stays intact.
		for ( int s = 0; s < 60; ++s ) {
			world.step( kDt );
		}
		CHECK( world.circuitFuseState( bFuse ) == kFuseIntact );
		CHECK( world.circuitBranchCurrent( bFuse ) > 1.0f );

		// Close fault switch -> high I^2 * R melts fuse and opens the circuit.
		world.setSwitchClosed( bShort, true );
		for ( int s = 0; s < 120; ++s ) {
			world.step( kDt );
		}
		CHECK( world.circuitFuseState( bFuse ) == kFuseMelted );
		CHECK( world.telemetry().blownFuses == 1u );
		CHECK_NEAR( world.circuitBranchCurrent( bFuse ), 0.0f, 1e-4f );
		CHECK( world.circuitBranchTemperatureK( bFuse ) > 350.0f );
	}

	// 5c. Wet-puddle electrolyte conduction shock vs dry rubber/wood & oil dielectric insulation via
	// PhysicalFieldBus.
	{
		PhysicalFieldBus bus;
		SurfaceLiquidSample liveLiquid{};
		auto liquidProducer = []( void* ctx, simd_float3, SurfaceLiquidSample& out ) noexcept -> bool {
			out = *static_cast<const SurfaceLiquidSample*>( ctx );
			return true;
		};
		(void)bus.surfaceLiquid().registerProducer( liquidProducer, &liveLiquid );

		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		const uint32_t nLive = world.addCircuitNode( makeCircuitNode( 0.0f, 0.0f, 0.0f, 240.0f, true ) );
		const uint32_t nGnd = world.addCircuitNode( makeCircuitNode( 1.0f, 0.0f, 0.0f, 0.0f, true ) );

		CircuitBranchDesc bridge{};
		bridge.nodeA = nLive;
		bridge.nodeB = nGnd;
		bridge.kind = kCircuitElemWetSurfaceBridge;
		bridge.surfaceLengthM = 1.0f;
		bridge.surfaceWidthM = 0.5f;
		bridge.surfaceInsulation = kSurfaceInsulationDryRubber;
		const uint32_t bSurf = world.addCircuitBranch( bridge );

		// Case 1: Dry rubber.
		liveLiquid = SurfaceLiquidSample{};
		world.step( kDt, &bus );
		const float iDryRubber = std::fabs( world.circuitBranchCurrent( bSurf ) );

		// Case 2: Dielectric hydrocarbon oil slick (does not conduct shock current like brine).
		liveLiquid = SurfaceLiquidSample{};
		liveLiquid.filmThicknessMm = 4.0f;
		liveLiquid.primarySpeciesId = kLiquidSpeciesLampOil;
		liveLiquid.surfaceFlags = kSurfFlagFlammableOil;
		world.step( kDt, &bus );
		const float iOilSlick = std::fabs( world.circuitBranchCurrent( bSurf ) );

		// Case 3: Wet stone (freshwater film).
		liveLiquid = SurfaceLiquidSample{};
		liveLiquid.filmThicknessMm = 2.0f;
		liveLiquid.poreSaturation01 = 0.85f;
		liveLiquid.primarySpeciesId = kLiquidSpeciesFreshWater;
		world.step( kDt, &bus );
		const float iWetStone = std::fabs( world.circuitBranchCurrent( bSurf ) );

		// Case 4: Saltwater puddle electrolyte.
		liveLiquid = SurfaceLiquidSample{};
		liveLiquid.filmThicknessMm = 5.0f;
		liveLiquid.poreSaturation01 = 1.0f;
		liveLiquid.primarySpeciesId = kLiquidSpeciesSaltBrine;
		liveLiquid.surfaceFlags = kSurfFlagStandingPuddle;
		world.step( kDt, &bus );
		const float iSaltwater = std::fabs( world.circuitBranchCurrent( bSurf ) );

		CHECK( iDryRubber < 1.0e-8f );
		CHECK( iOilSlick < 1.0e-8f );
		CHECK( iWetStone > 1.0e-3f );
		CHECK( iSaltwater > 0.5f );
		CHECK( iSaltwater > iWetStone * 20.0f );
	}

	// 5d. Paschen humid air-gap dielectric breakdown -> stepped-leader arc path + current pulse + oil ignition!
	{
		PhysicalFieldBus bus;
		float testHumidity01 = 0.0f;
		auto weatherProducer = []( void* ctx, simd_float3, ThermalSample& out ) noexcept -> bool {
			out = ThermalSample{};
			out.relativeHumidity01 = *static_cast<const float*>( ctx );
			return true;
		};
		(void)bus.thermalPhase().registerProducer( weatherProducer, &testHumidity01 );

		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		// 130 kV across 0.05 m gap: dry E_crit ~= 3.40 MV/m (170 kV -> no arc); humid (RH=0.9) ~= 2.02 MV/m
		// (101 kV -> ARC!).
		(void)world.addCircuitNode( makeCircuitNode( 0.0f, 0.0f, 0.0f, 130000.0f, true, true ) );
		(void)world.addCircuitNode( makeCircuitNode( 0.05f, 0.0f, 0.0f, 0.0f, true, true ) );

		CombustionCellDesc oilCell{};
		oilCell.worldPosM = simd_float3{ 0.025f, 0.0f, 0.0f };
		oilCell.fuelKind = kFuelKindOilSlick;
		oilCell.fuelMassKg = 1.0f;
		oilCell.initialTempK = kAmbientTempKelvin;
		const uint32_t oilCellId = world.addCombustionCell( oilCell );

		// Dry air: below Paschen threshold -> 0 arcs, oil stays cold.
		testHumidity01 = 0.0f;
		world.step( kDt, &bus );
		CHECK( world.telemetry().activeArcCount == 0u );
		CHECK( world.activeArcSegments().empty() );
		CHECK( world.combustionPhase( oilCellId ) == kCombustionCold );

		// Humid air (RH = 0.9): breakdown triggers stepped-leader arc & ignites oil slick!
		testHumidity01 = 0.9f;
		world.step( kDt, &bus );
		world.step( kDt, &bus );
		const auto arcs = world.activeArcSegments();
		CHECK( world.telemetry().activeArcCount == 1u );
		CHECK( arcs.size() == cfg.arcSteppedLeaderSegments );
		CHECK( world.telemetry().maxArcCurrentA > 5000.0f );
		if ( !arcs.empty() ) {
			CHECK_NEAR( arcs.front().startX, 0.0f, 1e-5f );
			CHECK_NEAR( arcs.back().endX, 0.05f, 1e-5f );
			float maxLateral = 0.0f;
			for ( size_t i = 0u; i + 1u < arcs.size(); ++i ) {
				CHECK_NEAR( arcs[i].endX, arcs[i + 1u].startX, 1e-5f );
				CHECK_NEAR( arcs[i].endY, arcs[i + 1u].startY, 1e-5f );
				CHECK_NEAR( arcs[i].endZ, arcs[i + 1u].startZ, 1e-5f );
				maxLateral = std::max( maxLateral, std::hypot( arcs[i].endY, arcs[i].endZ ) );
			}
			CHECK( maxLateral > 1.0e-4f );
		}
		CHECK( world.combustionTemperatureK( oilCellId ) > 700.0f );
		CHECK( world.combustionPhase( oilCellId ) == kCombustionFlaming );
	}

	std::cout << "[PASS] Kirchhoff divider/battery, fuse thermal blow, wet-puddle shock vs dry insulation & "
				 "Paschen stepped-leader arc ignition\n";
}

// 6. Magnetostatics, Ferromagnetism, Curie Temperature Loss & Eddy-Current Braking.
void testMagnetostaticsAndFerromagnetism() {
	using namespace engine::physics::fields;
	constexpr float kDt = 1.0f / 60.0f;

	// 6a. Exact analytical dipole-dipole force (attraction/repulsion + Newton 3rd law) & torque.
	{
		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		MagneticBodyDesc d1{};
		d1.kind = kMagKindPermanentDipole;
		d1.posM = simd_float3{ 0.0f, 0.0f, 0.0f };
		d1.dipoleMomentAm2 = simd_float3{ 0.0f, 0.0f, 100.0f };
		const uint32_t m1 = world.addMagneticBody( d1 );

		MagneticBodyDesc d2{};
		d2.kind = kMagKindPermanentDipole;
		d2.posM = simd_float3{ 0.0f, 0.0f, 0.5f };
		d2.dipoleMomentAm2 = simd_float3{ 0.0f, 0.0f, 100.0f };
		const uint32_t m2 = world.addMagneticBody( d2 );

		world.step( kDt );
		// Exact: F_z = -6 * 1e-7 * 100 * 100 / 0.5^4 = -0.09600 N.
		CHECK_NEAR( world.magneticBodyForceN( m2 ).z, -0.096f, 1e-4f );
		CHECK_NEAR( world.magneticBodyForceN( m1 ).z, +0.096f, 1e-4f );
		CHECK_NEAR( world.magneticBodyTorqueNm( m2 ).y, 0.0f, 1e-6f );
	}

	// Perpendicular dipole torque oracle: m2 = (100,0,0), B1 = (0,0,1.6e-4 T) -> tau = (0,-0.016,0) N*m.
	{
		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		MagneticBodyDesc d1{};
		d1.kind = kMagKindPermanentDipole;
		d1.posM = simd_float3{ 0.0f, 0.0f, 0.0f };
		d1.dipoleMomentAm2 = simd_float3{ 0.0f, 0.0f, 100.0f };
		(void)world.addMagneticBody( d1 );

		MagneticBodyDesc d2{};
		d2.kind = kMagKindPermanentDipole;
		d2.posM = simd_float3{ 0.0f, 0.0f, 0.5f };
		d2.dipoleMomentAm2 = simd_float3{ 100.0f, 0.0f, 0.0f };
		const uint32_t m2 = world.addMagneticBody( d2 );

		world.step( kDt );
		CHECK_NEAR( world.magneticBodyTorqueNm( m2 ).y, -0.016f, 1e-4f );
	}

	// 6b. Electromagnet solenoid attraction on ferromagnetic iron + Curie temperature demagnetization.
	{
		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		MagneticBodyDesc sol{};
		sol.kind = kMagKindSolenoid;
		sol.posM = simd_float3{ 0.0f, 0.0f, 0.0f };
		sol.solenoidAxisUnit = simd_float3{ 0.0f, 0.0f, 1.0f };
		sol.solenoidTurns = 600.0f;
		sol.solenoidCurrentA = 25.0f;
		sol.solenoidRadiusM = 0.06f;
		sol.solenoidLengthM = 0.2f;
		(void)world.addMagneticBody( sol );

		MagneticBodyDesc iron{};
		iron.kind = kMagKindFerromagnetic;
		iron.posM = simd_float3{ 0.0f, 0.0f, 0.30f };
		iron.volumeM3 = 2.0e-4f;
		iron.susceptibility = 250.0f;
		iron.saturationMagAm = 1.7e6f;
		iron.curieTempK = 1043.0f;
		iron.temperatureK = kAmbientTempKelvin;
		const uint32_t ironId = world.addMagneticBody( iron );

		world.step( kDt );
		const float coldMomentZ = world.magneticBodyMomentAm2( ironId ).z;
		const float coldForceZ = world.magneticBodyForceN( ironId ).z;
		CHECK( coldMomentZ > 0.05f );
		CHECK( coldForceZ < -1.0e-3f );

		// Heat iron above Curie temperature (1100 K > 1043 K) -> magnetization & attractive force vanish!
		world.setMagneticBodyTemperature( ironId, 1100.0f );
		world.step( kDt );
		CHECK_NEAR( world.magneticBodyMomentAm2( ironId ).z, 0.0f, 1e-6f );
		CHECK_NEAR( world.magneticBodyForceN( ironId ).z, 0.0f, 1e-6f );
	}

	// 6c. Eddy-current braking deceleration (transverse brakes & heats; insulator & parallel-to-B do not).
	{
		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		MagneticBodyDesc magnet{};
		magnet.kind = kMagKindPermanentDipole;
		magnet.posM = simd_float3{ 0.0f, 0.0f, 0.0f };
		magnet.dipoleMomentAm2 = simd_float3{ 0.0f, 0.0f, 500.0f };
		(void)world.addMagneticBody( magnet );

		MagneticBodyDesc copperPerp{};
		copperPerp.kind = kMagKindConductiveEddy;
		copperPerp.posM = simd_float3{ -0.10f, 0.0f, 0.12f }; // traverses across dipole pole from -x to +x
		copperPerp.velMps = simd_float3{ 4.0f, 0.0f, 0.0f };
		copperPerp.massKg = 0.45f;
		copperPerp.volumeM3 = 5.0e-5f;
		copperPerp.conductivitySm = 5.96e7f;
		copperPerp.heatCapacityJK = 170.0f;
		copperPerp.isDynamic = true;
		const uint32_t copperId = world.addMagneticBody( copperPerp );

		MagneticBodyDesc plasticCtrl = copperPerp;
		plasticCtrl.conductivitySm = 0.0f;
		const uint32_t plasticId = world.addMagneticBody( plasticCtrl );

		MagneticBodyDesc copperParallel = copperPerp;
		copperParallel.posM = simd_float3{ 0.0f, 0.0f, 0.12f };
		copperParallel.velMps = simd_float3{ 0.0f, 0.0f, 4.0f }; // strictly parallel to B_z on axis
		const uint32_t parallelId = world.addMagneticBody( copperParallel );

		for ( int s = 0; s < 10; ++s ) {
			world.step( kDt );
		}
		const simd_float3 vCopperVec = world.magneticBodyVelocityMps( copperId );
		const float vCopper = vCopperVec.x;
		const float vPlastic = world.magneticBodyVelocityMps( plasticId ).x;
		const float vParallel = world.magneticBodyVelocityMps( parallelId ).z;

		CHECK( vCopper >= 0.0f );
		CHECK( vCopper < 2.2f );
		CHECK_NEAR( vPlastic, 4.0f, 1e-4f );
		CHECK_NEAR( vParallel, 4.0f, 1e-4f );
		const float copperTempDeltaK = world.magneticBodyTemperatureK( copperId ) - kAmbientTempKelvin;
		const float vFinalSq =
			vCopperVec.x * vCopperVec.x + vCopperVec.y * vCopperVec.y + vCopperVec.z * vCopperVec.z;
		const float expectedTempDeltaK =
			( 0.5f * copperPerp.massKg * ( 16.0f - vFinalSq ) ) / copperPerp.heatCapacityJK;
		CHECK( copperTempDeltaK > 1.0e-3f );
		CHECK_NEAR( copperTempDeltaK, expectedTempDeltaK, 5.0e-4f );
	}

	std::cout << "[PASS] Magnetostatics: exact dipole force/torque, solenoid+Curie demag & eddy braking\n";
}

// 7. Pyrolysis, Smoldering, Wind-Driven Spread, Oil Ignition, Water Extinguishing, Room Flashover & Bus
// Publish.
void testPyrolysisAndFirePropagation() {
	using namespace engine::core::fields;
	using namespace engine::physics::fields;
	constexpr float kDt = 1.0f / 60.0f;

	// 7a. Pyrolysis + oxygen-limited flaming vs smoldering + ThermalAndPhasePort publishing.
	{
		PhysicalFieldBus bus;
		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );
		CHECK( world.attachThermalProducer( bus ) );

		CombustionCellDesc woodOpen{};
		woodOpen.worldPosM = simd_float3{ 0.0f, 0.0f, 0.0f };
		woodOpen.fuelKind = kFuelKindWood;
		woodOpen.fuelMassKg = 2.0f;
		woodOpen.oxygenFrac01 = 0.21f;
		woodOpen.ventilationRatePerS = 0.8f;
		const uint32_t openId = world.addCombustionCell( woodOpen );
		world.igniteCombustionCell( openId, 920.0f, 0.05f );

		CombustionCellDesc coalLowO2{};
		coalLowO2.worldPosM = simd_float3{ 10.0f, 0.0f, 0.0f };
		coalLowO2.fuelKind = kFuelKindCoal;
		coalLowO2.fuelMassKg = 2.0f;
		coalLowO2.initialTempK = 740.0f;
		coalLowO2.oxygenFrac01 = 0.08f; // below min_oxygen_flaming_frac (0.12), above smolder floor (0.04)
		coalLowO2.ventilationRatePerS = 0.0f;
		const uint32_t smolderId = world.addCombustionCell( coalLowO2 );

		for ( int s = 0; s < 45; ++s ) {
			world.step( kDt, &bus );
		}
		CHECK( world.combustionPhase( openId ) == kCombustionFlaming );
		CHECK( world.combustionHeatReleaseW( openId ) > 1000.0f );
		CHECK( world.combustionFuelMassKg( openId ) < 2.0f );
		CHECK( world.combustionPhase( smolderId ) == kCombustionSmoldering );

		// Verify ThermalAndPhasePort publishing on PhysicalFieldBus!
		const ThermalSample busHot = bus.thermalPhase().sampleThermal( simd_float3{ 0.0f, 0.0f, 0.0f } );
		const ThermalSample busFar = bus.thermalPhase().sampleThermal( simd_float3{ 100.0f, 0.0f, 0.0f } );
		CHECK( busHot.temperatureK > 600.0f );
		CHECK( busHot.heatFluxWm2 > 100.0f );
		CHECK( ( busHot.thermalFlags & kThermalIgniting ) != 0u );
		CHECK_NEAR( busFar.temperatureK, kAmbientTempKelvin, 1.0f );
	}

	// 7b. Wind-driven wildfire spread (reads VelocityAndPressurePort!).
	{
		PhysicalFieldBus bus;
		auto windProducer = []( void*, simd_float3, VelocityPressureSample& out ) noexcept -> bool {
			out = VelocityPressureSample{};
			out.velX = 10.0f;
			out.velY = 0.0f;
			out.velZ = 0.0f;
			return true;
		};
		(void)bus.velocityPressure().registerProducer( windProducer, nullptr );

		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		uint32_t lineIds[5]{};
		for ( int i = 0; i < 5; ++i ) {
			CombustionCellDesc g{};
			g.worldPosM = simd_float3{ static_cast<float>( i - 2 ) * 0.5f, 0.0f, 0.0f };
			g.fuelKind = kFuelKindDryGrass;
			g.fuelMassKg = 1.0f;
			lineIds[i] = world.addCombustionCell( g );
		}
		world.igniteCombustionCell( lineIds[2], 920.0f, 0.05f );

		for ( int s = 0; s < 90; ++s ) {
			world.step( kDt, &bus );
		}
		const float tUpwind = world.combustionTemperatureK( lineIds[1] );
		const float tDownwind = world.combustionTemperatureK( lineIds[3] );
		CHECK( tDownwind > tUpwind + 200.0f );
		CHECK( world.combustionPhase( lineIds[3] ) == kCombustionFlaming );
	}

	// 7c. Oil slick ignition + 7d. Water spray extinguishing via SurfaceDepositAndLiquidPort.
	{
		PhysicalFieldBus bus;
		SurfaceLiquidSample surfState{};
		auto liquidProd = []( void* ctx, simd_float3, SurfaceLiquidSample& out ) noexcept -> bool {
			out = *static_cast<const SurfaceLiquidSample*>( ctx );
			return true;
		};
		(void)bus.surfaceLiquid().registerProducer( liquidProd, &surfState );

		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		// Oil slick deposited onto initially empty surface cell.
		CombustionCellDesc emptyCell{};
		emptyCell.worldPosM = simd_float3{ 0.0f, 0.0f, 0.0f };
		emptyCell.fuelKind = kFuelKindNone;
		emptyCell.fuelMassKg = 0.0f;
		const uint32_t oilId = world.addCombustionCell( emptyCell );

		surfState = SurfaceLiquidSample{};
		surfState.filmThicknessMm = 3.0f;
		surfState.primarySpeciesId = kLiquidSpeciesLampOil;
		surfState.surfaceFlags = kSurfFlagFlammableOil;

		world.step( kDt, &bus );
		CHECK( world.combustionFuelMassKg( oilId ) > 0.4f );
		world.igniteCombustionCell( oilId, 600.0f, 0.02f );
		for ( int s = 0; s < 30; ++s ) {
			world.step( kDt, &bus );
		}
		CHECK( world.combustionPhase( oilId ) == kCombustionFlaming );
		CHECK( world.combustionHeatReleaseW( oilId ) > 10000.0f );

		// Extinguish blazing wood cell with water spray from SurfaceDepositAndLiquidPort.
		world.clearDynamicEntities();
		CombustionCellDesc woodBurn{};
		woodBurn.worldPosM = simd_float3{ 0.0f, 0.0f, 0.0f };
		woodBurn.fuelKind = kFuelKindWood;
		woodBurn.fuelMassKg = 1.5f;
		const uint32_t woodId = world.addCombustionCell( woodBurn );
		world.igniteCombustionCell( woodId, 920.0f, 0.04f );

		surfState = SurfaceLiquidSample{}; // dry initially
		for ( int s = 0; s < 25; ++s ) {
			world.step( kDt, &bus );
		}
		CHECK( world.combustionPhase( woodId ) == kCombustionFlaming );

		// Turn on heavy water suppression spray.
		surfState.filmThicknessMm = 6.0f;
		surfState.poreSaturation01 = 0.95f;
		surfState.primarySpeciesId = kLiquidSpeciesFreshWater;
		surfState.surfaceFlags = kSurfFlagStandingPuddle;
		for ( int s = 0; s < 240; ++s ) {
			world.step( kDt, &bus );
		}
		CHECK( world.combustionPhase( woodId ) == kCombustionExtinguished );
		CHECK_NEAR( world.combustionHeatReleaseW( woodId ), 0.0f, 1e-3f );
		CHECK( world.combustionTemperatureK( woodId ) < 500.0f );
	}

	// 7e. Enclosed compartment room flashover transition (all cold compartment fuels ignite to Flashover).
	{
		CosseratRopesAndElectromagnetismConfig cfg{};
		CosseratAndElectromagnetismWorld world( cfg );

		uint32_t roomCells[4]{};
		const simd_float3 coords[4] = {
			{ 0.0f, 0.0f, 0.0f },
			{ 0.5f, 0.0f, 0.0f },
			{ 0.0f, 0.5f, 0.0f },
			{ 0.5f, 0.5f, 0.0f },
		};
		for ( int i = 0; i < 4; ++i ) {
			CombustionCellDesc c{};
			c.worldPosM = coords[i];
			c.fuelKind = kFuelKindCloth;
			c.fuelMassKg = 2.5f;
			c.roomId = 1u;
			roomCells[i] = world.addCombustionCell( c );
		}
		world.igniteCombustionCell( roomCells[0], 950.0f, 0.08f );

		for ( int s = 0; s < 360; ++s ) {
			world.step( kDt );
		}
		CHECK( world.isRoomFlashoverActive( 1u ) );
		CHECK( world.roomGasTemperatureK( 1u ) >= cfg.flashoverTempK );
		CHECK( world.telemetry().activeFlashoverCells >= 3u );
		CHECK( world.combustionPhase( roomCells[3] ) == kCombustionFlashover );
	}

	std::cout << "[PASS] Pyrolysis, smoldering, wind spread, oil ignition, water extinguishing, room flashover "
				 "& ThermalAndPhasePort publishing\n";
}

// 8. Combined 4-domain 0-steady-state-allocation, bitwise determinism & NaN/Inf immunity stress test.
void testZeroAllocDeterminismAndRobustness() {
	using namespace engine::core::fields;
	using namespace engine::physics::fields;
	constexpr float kDt = 1.0f / 60.0f;

	auto buildCombinedWorld = []( CosseratAndElectromagnetismWorld& world ) {
		CosseratRodDesc r{};
		r.kind = kRodKindSteelCable;
		r.startM = simd_float3{ 0.0f, 0.0f, 3.0f };
		r.endM = simd_float3{ 2.0f, 0.0f, 3.0f };
		r.segmentCount = 12u;
		r.totalMassKg = 1.5f;
		r.pinStart = true;
		r.pinEnd = false;
		(void)world.addRod( r );
		(void)world.addPulleyObstacle( simd_float3{ 1.0f, 0.0f, 2.5f }, 0.25f );

		const uint32_t n0 = world.addCircuitNode( makeCircuitNode( 0.0f, 0.0f, 0.0f, 24.0f, true, true ) );
		const uint32_t n1 = world.addCircuitNode( makeCircuitNode( 1.0f, 0.0f, 0.0f, 0.0f, false, false ) );
		const uint32_t n2 = world.addCircuitNode( makeCircuitNode( 2.0f, 0.0f, 0.0f, 0.0f, true, true ) );
		CircuitBranchDesc b0{};
		b0.nodeA = n0;
		b0.nodeB = n1;
		b0.kind = kCircuitElemFuse;
		b0.resistanceOhm = 2.0f;
		(void)world.addCircuitBranch( b0 );
		CircuitBranchDesc b1{};
		b1.nodeA = n1;
		b1.nodeB = n2;
		b1.kind = kCircuitElemWetSurfaceBridge;
		b1.surfaceInsulation = kSurfaceInsulationWetStone;
		(void)world.addCircuitBranch( b1 );

		MagneticBodyDesc m0{};
		m0.kind = kMagKindSolenoid;
		m0.posM = simd_float3{ 0.0f, 2.0f, 0.0f };
		m0.solenoidTurns = 300.0f;
		m0.solenoidCurrentA = 10.0f;
		(void)world.addMagneticBody( m0 );
		MagneticBodyDesc m1{};
		m1.kind = kMagKindFerromagnetic;
		m1.posM = simd_float3{ 0.0f, 2.0f, 0.4f };
		m1.susceptibility = 150.0f;
		m1.isDynamic = true;
		(void)world.addMagneticBody( m1 );

		CombustionCellDesc c0{};
		c0.worldPosM = simd_float3{ 0.0f, -2.0f, 0.0f };
		c0.fuelKind = kFuelKindWood;
		c0.fuelMassKg = 2.0f;
		const uint32_t cid0 = world.addCombustionCell( c0 );
		c0.worldPosM.x = 0.5f;
		(void)world.addCombustionCell( c0 );
		world.igniteCombustionCell( cid0, 900.0f, 0.04f );
	};

	PhysicalFieldBus bus;
	auto windProd = []( void*, simd_float3, VelocityPressureSample& out ) noexcept -> bool {
		out = VelocityPressureSample{};
		out.velX = 5.0f;
		return true;
	};
	(void)bus.velocityPressure().registerProducer( windProd, nullptr );

	CosseratRopesAndElectromagnetismConfig cfg{};
	CosseratAndElectromagnetismWorld worldA( cfg );
	CosseratAndElectromagnetismWorld worldB( cfg );
	buildCombinedWorld( worldA );
	buildCombinedWorld( worldB );
	CHECK( worldA.attachThermalProducer( bus ) );

	uint64_t steadyAllocs = 999ull;
	{
		ScopedZeroAllocProbe probe;
		for ( int s = 0; s < 60; ++s ) {
			worldA.step( kDt, &bus );
			(void)bus.thermalPhase().sampleThermal( simd_float3{ 0.0f, -2.0f, 0.0f } );
		}
		// Degenerate dt inputs must be handled silently with 0 allocs and 0 NaN/Inf.
		worldA.step( 0.0f, &bus );
		worldA.step( -0.016f, &bus );
		worldA.step( std::numeric_limits<float>::quiet_NaN(), &bus );
		worldA.step( std::numeric_limits<float>::infinity(), &bus );
		steadyAllocs = probe.allocations();
	}
	CHECK( steadyAllocs == 0ull );

	worldA.detachThermalProducer();
	for ( int s = 0; s < 60; ++s ) {
		worldB.step( kDt, &bus );
	}

	// Verify 0 NaN/Inf and bitwise determinism between worldA and worldB.
	for ( uint32_t i = 0u; i < worldA.rodNodeCount( 0u ); ++i ) {
		const simd_float3 pA = worldA.rodNodePosition( 0u, i );
		const simd_float3 pB = worldB.rodNodePosition( 0u, i );
		CHECK( isFinite3( pA ) );
		CHECK( isFinite3( worldA.rodNodeVelocity( 0u, i ) ) );
		CHECK( pA.x == pB.x && pA.y == pB.y && pA.z == pB.z );
	}
	for ( uint32_t e = 0u; e < worldA.rodElementCount( 0u ); ++e ) {
		CHECK( isFinite4( worldA.rodElementOrientation( 0u, e ) ) );
	}
	CHECK( std::isfinite( worldA.circuitNodeVoltage( 1u ) ) );
	CHECK( worldA.circuitNodeVoltage( 1u ) == worldB.circuitNodeVoltage( 1u ) );
	CHECK( isFinite3( worldA.magneticBodyPositionM( 1u ) ) );
	CHECK( worldA.magneticBodyPositionM( 1u ).z == worldB.magneticBodyPositionM( 1u ).z );
	CHECK( std::isfinite( worldA.combustionTemperatureK( 0u ) ) );
	CHECK( worldA.combustionTemperatureK( 0u ) == worldB.combustionTemperatureK( 0u ) );
	CHECK( worldA.combustionTemperatureK( 1u ) == worldB.combustionTemperatureK( 1u ) );

	std::cout << "[PASS] Combined 4-domain 0 steady-state allocs, bitwise determinism & 0 NaN/Inf\n";
}

} // namespace

int main() {
	testAbiAndMetalGpu();
	testMirroredConfigAndOverrides();
	testOptInZeroCost();
	testCosseratRods();
	testElectricalNetworksAndArcing();
	testMagnetostaticsAndFerromagnetism();
	testPyrolysisAndFirePropagation();
	testZeroAllocDeterminismAndRobustness();

	if ( gFailures != 0 ) {
		std::cerr << "CosseratAndElectromagnetismTest FAILED with " << gFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "ALL CosseratAndElectromagnetismTest checks PASSED (0 failures).\n";
	return 0;
}
