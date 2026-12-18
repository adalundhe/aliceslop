// Verification suite for OrraMetal's 6-port PhysicalFieldBus:
//   - OrraMetal/Engine/Core/PhysicalFieldBus.h
//   - OrraMetal/Engine/Core/PhysicalFieldBus.hpp
//   - OrraMetal/Engine/Config/Core/physical_field_bus_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Color/SpectralEngine.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Core/Units.hpp"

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
#include <thread>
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
		if ( std::fabs( _a - _b ) > _e ) {                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

// 1. Shared POD ABI sizes, bitfield packing, and live Metal 3.1 GPU round-trip.
void testAbiAndMetalGpu() {
	using namespace engine::core::fields;

	static_assert( sizeof( SurfaceDepositEventGpu ) == 32 );
	static_assert( sizeof( PressureImpulseEventGpu ) == 32 );
	static_assert( sizeof( SurfaceLiquidSample ) == 48 );
	static_assert( sizeof( VelocityPressureSample ) == 32 );
	static_assert( sizeof( ThermalSample ) == 24 );
	static_assert( sizeof( PorousSubstrateSample ) == 32 );
	static_assert( sizeof( SpectralIlluminantSample ) == 32 );
	static_assert( std::is_trivially_copyable_v<SurfaceDepositEventGpu> );
	static_assert( std::is_trivially_copyable_v<PressureImpulseEventGpu> );
	static_assert( std::is_trivially_copyable_v<SurfaceLiquidSample> );
	static_assert( std::is_trivially_copyable_v<VelocityPressureSample> );
	static_assert( std::is_trivially_copyable_v<ThermalSample> );
	static_assert( std::is_trivially_copyable_v<PorousSubstrateSample> );
	static_assert( std::is_trivially_copyable_v<SpectralIlluminantSample> );

	// Bitfield packing boundary values.
	const uint32_t depMeta = packSurfaceDepositMeta( 0xBEEFu, kDepositSourceApicSplash,
													 kDepositFlagHighWeberAtomized | kDepositFlagHotThermal );
	CHECK( unpackDepositSpeciesId( depMeta ) == 0xBEEFu );
	CHECK( unpackDepositSourceKind( depMeta ) == kDepositSourceApicSplash );
	CHECK( unpackDepositFlags( depMeta ) == ( kDepositFlagHighWeberAtomized | kDepositFlagHotThermal ) );

	const uint32_t maxDepMeta = packSurfaceDepositMeta( 0xffffu, 0xffu, 0xffu );
	CHECK( unpackDepositSpeciesId( maxDepMeta ) == 0xffffu );
	CHECK( unpackDepositSourceKind( maxDepMeta ) == 0xffu );
	CHECK( unpackDepositFlags( maxDepMeta ) == 0xffu );

	const uint32_t pressMeta = packPressureImpulseMeta(
		kPressureSourceBlastShock, kPressureFlagSupersonicShock | kPressureFlagStructuralHazard );
	CHECK( unpackPressureSourceKind( pressMeta ) == kPressureSourceBlastShock );
	CHECK( unpackPressureFlags( pressMeta ) ==
		   ( kPressureFlagSupersonicShock | kPressureFlagStructuralHazard ) );

	const uint32_t maxPressMeta = packPressureImpulseMeta( 0xffu, 0xffffffu );
	CHECK( unpackPressureSourceKind( maxPressMeta ) == 0xffu );
	CHECK( unpackPressureFlags( maxPressMeta ) == 0xffffffu );

	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		CHECK( device != nil );
		if ( device == nil ) {
			return;
		}

		// Load PhysicalFieldBus.h directly and compile it as Metal 3.1 on the live GPU.
		const auto root = engine::core::detail::discoverConfigRoot( {} );
		const auto headerPath = root / "Engine" / "Core" / "PhysicalFieldBus.h";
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
kernel void verifyPhysicalFieldBusAbi(
	device uint32_t* outSizes [[buffer(0)]],
	device engine::core::fields::SurfaceDepositEventGpu* outDeposit [[buffer(1)]],
	device engine::core::fields::PressureImpulseEventGpu* outPressure [[buffer(2)]],
	uint tid [[thread_position_in_grid]] ) {
	if ( tid != 0u ) {
		return;
	}
	using namespace engine::core::fields;
	outSizes[0] = static_cast<uint32_t>( sizeof( SurfaceDepositEventGpu ) );
	outSizes[1] = static_cast<uint32_t>( sizeof( PressureImpulseEventGpu ) );
	outSizes[2] = static_cast<uint32_t>( sizeof( SurfaceLiquidSample ) );
	outSizes[3] = static_cast<uint32_t>( sizeof( VelocityPressureSample ) );
	outSizes[4] = static_cast<uint32_t>( sizeof( ThermalSample ) );
	outSizes[5] = static_cast<uint32_t>( sizeof( PorousSubstrateSample ) );
	outSizes[6] = static_cast<uint32_t>( sizeof( SpectralIlluminantSample ) );

	SurfaceDepositEventGpu dep;
	dep.worldX = 1.25f;
	dep.worldY = -2.5f;
	dep.worldZ = 0.75f;
	dep.volumeMl = 14.5f;
	dep.speciesAndFlags = packSurfaceDepositMeta( kLiquidSpeciesArterialBlood, kDepositSourceApicSplash,
												  kDepositFlagHighWeberAtomized );
	dep.impactSpeedMps = 6.25f;
	dep.tempC = 36.8f;
	dep.soluteConcentration01 = 0.875f;
	outDeposit[0] = dep;

	PressureImpulseEventGpu imp;
	imp.worldX = -3.0f;
	imp.worldY = 4.0f;
	imp.worldZ = 1.5f;
	imp.overpressurePa = -12500.0f;
	imp.impulseDirX = 0.0f;
	imp.impulseDirY = 120.0f;
	imp.impulseDirZ = -40.0f;
	imp.sourceAndFlags = packPressureImpulseMeta( kPressureSourceVenturiSuction, kPressureFlagNegativeSuction );
	outPressure[0] = imp;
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
		id<MTLFunction> fn = [lib newFunctionWithName:@"verifyPhysicalFieldBusAbi"];
		CHECK( fn != nil );
		id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
		CHECK( pso != nil );
		if ( pso == nil ) {
			return;
		}

		id<MTLBuffer> sizesBuf = [device newBufferWithLength:sizeof( uint32_t ) * 8u
													 options:MTLResourceStorageModeShared];
		id<MTLBuffer> depBuf = [device newBufferWithLength:sizeof( SurfaceDepositEventGpu )
												   options:MTLResourceStorageModeShared];
		id<MTLBuffer> pressBuf = [device newBufferWithLength:sizeof( PressureImpulseEventGpu )
													 options:MTLResourceStorageModeShared];
		id<MTLCommandQueue> queue = [device newCommandQueue];
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:sizesBuf offset:0 atIndex:0];
		[enc setBuffer:depBuf offset:0 atIndex:1];
		[enc setBuffer:pressBuf offset:0 atIndex:2];
		[enc dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 1, 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* gpuSizes = static_cast<const uint32_t*>( sizesBuf.contents );
		CHECK( gpuSizes[0] == 32u );
		CHECK( gpuSizes[1] == 32u );
		CHECK( gpuSizes[2] == 48u );
		CHECK( gpuSizes[3] == 32u );
		CHECK( gpuSizes[4] == 24u );
		CHECK( gpuSizes[5] == 32u );
		CHECK( gpuSizes[6] == 32u );

		const auto* gpuDep = static_cast<const SurfaceDepositEventGpu*>( depBuf.contents );
		CHECK_NEAR( gpuDep->worldX, 1.25f, 1e-6f );
		CHECK_NEAR( gpuDep->worldY, -2.5f, 1e-6f );
		CHECK_NEAR( gpuDep->worldZ, 0.75f, 1e-6f );
		CHECK_NEAR( gpuDep->volumeMl, 14.5f, 1e-6f );
		CHECK( unpackDepositSpeciesId( gpuDep->speciesAndFlags ) == kLiquidSpeciesArterialBlood );
		CHECK( unpackDepositSourceKind( gpuDep->speciesAndFlags ) == kDepositSourceApicSplash );
		CHECK( unpackDepositFlags( gpuDep->speciesAndFlags ) == kDepositFlagHighWeberAtomized );
		CHECK_NEAR( gpuDep->impactSpeedMps, 6.25f, 1e-6f );
		CHECK_NEAR( gpuDep->tempC, 36.8f, 1e-5f );
		CHECK_NEAR( gpuDep->soluteConcentration01, 0.875f, 1e-6f );

		const auto* gpuImp = static_cast<const PressureImpulseEventGpu*>( pressBuf.contents );
		CHECK_NEAR( gpuImp->worldX, -3.0f, 1e-6f );
		CHECK_NEAR( gpuImp->worldY, 4.0f, 1e-6f );
		CHECK_NEAR( gpuImp->worldZ, 1.5f, 1e-6f );
		CHECK_NEAR( gpuImp->overpressurePa, -12500.0f, 1e-5f );
		CHECK_NEAR( gpuImp->impulseDirY, 120.0f, 1e-5f );
		CHECK_NEAR( gpuImp->impulseDirZ, -40.0f, 1e-5f );
		CHECK( unpackPressureSourceKind( gpuImp->sourceAndFlags ) == kPressureSourceVenturiSuction );
		CHECK( unpackPressureFlags( gpuImp->sourceAndFlags ) == kPressureFlagNegativeSuction );

		// Verify Objective-C++ GPU view non-owning handle round-trip across all 5 GPU-capable ports.
		MTLTextureDescriptor* texDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:4
															  height:4
														   mipmapped:NO];
		texDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		texDesc.storageMode = MTLStorageModeShared;
		id<MTLTexture> testTex = [device newTextureWithDescriptor:texDesc];
		CHECK( testTex != nil );

		PhysicalFieldBus bus;
		uint64_t viewBindAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;

			VelocityPressureGpuView vpView{};
			vpView.vdbBrickTable = sizesBuf;
			vpView.blastPressureGrid = pressBuf;
			setGpuView( bus.velocityPressure(), vpView );
			const VelocityPressureGpuView vpRead = getGpuView( bus.velocityPressure() );
			if ( vpRead.vdbBrickTable != sizesBuf || vpRead.blastPressureGrid != pressBuf ||
				 !vpRead.hasAny() ) {
				++gFailures;
			}

			SurfaceLiquidGpuView slView{};
			slView.depositEventRing = depBuf;
			slView.texLiquidStainAtlas = testTex;
			setGpuView( bus.surfaceLiquid(), slView );
			const SurfaceLiquidGpuView slRead = getGpuView( bus.surfaceLiquid() );
			if ( slRead.depositEventRing != depBuf || slRead.texLiquidStainAtlas != testTex ||
				 !slRead.hasAny() ) {
				++gFailures;
			}

			ThermalPhaseGpuView thView{};
			thView.thermalFieldBuffer = sizesBuf;
			thView.texThermalAtlas = testTex;
			setGpuView( bus.thermalPhase(), thView );
			const ThermalPhaseGpuView thRead = getGpuView( bus.thermalPhase() );
			if ( thRead.thermalFieldBuffer != sizesBuf || thRead.texThermalAtlas != testTex ||
				 !thRead.hasAny() ) {
				++gFailures;
			}

			PorousSubstrateGpuView psView{};
			psView.substrateTableBuffer = sizesBuf;
			psView.texPorosityAtlas = testTex;
			setGpuView( bus.porousSubstrate(), psView );
			const PorousSubstrateGpuView psRead = getGpuView( bus.porousSubstrate() );
			if ( psRead.substrateTableBuffer != sizesBuf || psRead.texPorosityAtlas != testTex ||
				 !psRead.hasAny() ) {
				++gFailures;
			}

			GeometrySdfGpuView geoView{};
			geoView.colliderSdfBuffer = sizesBuf;
			setGpuView( bus.geometrySdf(), geoView );
			const GeometrySdfGpuView geoRead = getGpuView( bus.geometrySdf() );
			if ( geoRead.colliderSdfBuffer != sizesBuf || geoRead.worldTlas != nil || !geoRead.hasAny() ) {
				++gFailures;
			}

			viewBindAllocs = probe.allocations();
		}
		CHECK( viewBindAllocs == 0ull );
		CHECK( bus.velocityPressure().hasGpuResources() );
		CHECK( bus.surfaceLiquid().hasGpuResources() );
		CHECK( bus.thermalPhase().hasGpuResources() );
		CHECK( bus.porousSubstrate().hasGpuResources() );
		CHECK( bus.geometrySdf().hasGpuResources() );

		bus.velocityPressure().clearGpuHandles();
		CHECK( !bus.velocityPressure().hasGpuResources() );
		CHECK( !getGpuView( bus.velocityPressure() ).hasAny() );
	}
	std::cout << "[PASS] ABI static_asserts + Metal 3.1 live GPU round-trip + GPU view handles\n";
}

// 2. Strict mirrored JSON config loading, positive overrides, dynamic unbounded mode, negative controls.
void testMirroredConfigAndOverrides() {
	using namespace engine::core;
	using namespace engine::core::fields;

	ConfigRegistry reg;
	auto defRes = PhysicalFieldBusConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( !defRes ) {
		std::cerr << "[FAIL] Default config load failed: " << defRes.error().format() << "\n";
		return;
	}

	const PhysicalFieldBusConfig& defCfg = *defRes.value();
	CHECK( defCfg.isValid() );
	CHECK( defCfg.maxSurfaceDepositEventsPerFrame == 16384u );
	CHECK( defCfg.maxPressureImpulseEventsPerFrame == 4096u );
	CHECK( defCfg.enableVelocityPressurePort == true );
	CHECK( defCfg.enableSurfaceLiquidPort == true );
	CHECK( defCfg.enableThermalPhasePort == true );
	CHECK( defCfg.enablePorousSubstratePort == true );
	CHECK( defCfg.enableGeometrySdfPort == true );
	CHECK( defCfg.enableSpectralIlluminantPort == true );
	CHECK( defCfg.enableAudioAcousticsSynergy == true );
	CHECK( defCfg.enableAiSensesSynergy == true );
	CHECK( defCfg.strictZeroAllocSteadyState == true );

	// Upward capacity override.
	reg.setEngineOverrideJson(
		"Core/PhysicalFieldBus",
		R"({"max_surface_deposit_events_per_frame": 131072, "max_pressure_impulse_events_per_frame": 32768})" );
	auto upRes = reg.reloadIfModified( "Engine/Core/PhysicalFieldBus" );
	CHECK( static_cast<bool>( upRes ) );
	if ( upRes ) {
		CHECK( upRes.value() == ReloadStatus::Reloaded );
		const auto& cfg = reg.get<PhysicalFieldBusConfig>();
		CHECK( cfg.maxSurfaceDepositEventsPerFrame == 131072u );
		CHECK( cfg.maxPressureImpulseEventsPerFrame == 32768u );
		PhysicalFieldBus highCapBus( cfg );
		CHECK( highCapBus.surfaceLiquid().surfaceDepositCapacity() == 131072u );
		CHECK( highCapBus.velocityPressure().pressureImpulseCapacity() == 32768u );
	}

	// Negative controls: rejected patches must leave previous valid generation untouched.
	const std::pair<const char*, ConfigErrorCode> badPatches[] = {
		{ R"({"max_surface_deposit_events_per_frame": 1048577})", ConfigErrorCode::RangeViolation },
		{ R"({"max_surface_deposit_events_per_frame": -1})", ConfigErrorCode::RangeViolation },
		{ R"({"max_pressure_impulse_events_per_frame": 2000000})", ConfigErrorCode::RangeViolation },
		{ R"({"max_surface_deposit_events_per_frame": 16384.5})", ConfigErrorCode::TypeMismatch },
		{ R"({"enable_surface_liquid_port": "yes"})", ConfigErrorCode::TypeMismatch },
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"unknown_field_typo": true})", ConfigErrorCode::UnknownKey },
	};
	for ( const auto& [patch, expectedCode] : badPatches ) {
		reg.setEngineOverrideJson( "Core/PhysicalFieldBus", patch );
		auto bad = reg.reloadIfModified( "Engine/Core/PhysicalFieldBus" );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		CHECK( reg.get<PhysicalFieldBusConfig>().maxSurfaceDepositEventsPerFrame == 131072u );
	}

	// Missing required key negative control via direct JSON parse.
	auto parsedMissing = parseConfigJson(
		R"({"schema_version": 1, "max_surface_deposit_events_per_frame": 64})", "missing_key_test.json" );
	CHECK( static_cast<bool>( parsedMissing ) );
	if ( parsedMissing ) {
		auto cfgRes =
			PhysicalFieldBusConfig::fromConfig( parsedMissing.value().asObject(), "missing_key_test.json" );
		CHECK( !cfgRes );
		if ( !cfgRes ) {
			CHECK( cfgRes.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}

	// Unbounded dynamic mode (0 capacity + strict_zero_alloc_steady_state = false): zero drops beyond slab.
	reg.setEngineOverrideJson(
		"Core/PhysicalFieldBus",
		R"({"max_surface_deposit_events_per_frame": 0, "strict_zero_alloc_steady_state": false})" );
	auto dynRes = reg.reloadIfModified( "Engine/Core/PhysicalFieldBus" );
	CHECK( static_cast<bool>( dynRes ) );
	if ( dynRes ) {
		PhysicalFieldBus dynBus( reg.get<PhysicalFieldBusConfig>() );
		CHECK( dynBus.surfaceLiquid().isDynamicUnbounded() );
		const uint32_t totalPush = kFieldBusDefaultDepositCapacity + 512u;
		for ( uint32_t i = 0u; i < totalPush; ++i ) {
			SurfaceDepositEventGpu ev{};
			ev.worldX = static_cast<float>( i );
			ev.volumeMl = 1.0f;
			CHECK( dynBus.surfaceLiquid().pushSurfaceDeposit( ev ) );
		}
		CHECK( dynBus.surfaceLiquid().surfaceDepositDroppedThisFrame() == 0ull );
		uint32_t visited = 0u;
		dynBus.surfaceLiquid().forEachSurfaceDeposit( [&]( const SurfaceDepositEventGpu& ev ) {
			CHECK_NEAR( ev.worldX, static_cast<float>( visited ), 1e-5f );
			++visited;
		} );
		CHECK( visited == totalPush );
	}

	std::cout << "[PASS] Mirrored config schema + upward overrides + dynamic unbounded + negative controls\n";
}

// 3. Zero-cost unattached & disabled paths + producer slot lifecycle (0 bytes / 0 allocs).
void testZeroCostUnattachedAndDisabledPaths() {
	using namespace engine::core::fields;

	uint64_t unattachedAllocs = 0ull;
	size_t unattachedBytes = 1u;
	bool anyAttached = true;
	VelocityPressureSample vp{};
	SurfaceLiquidSample sl{};
	ThermalSample th{};
	PorousSubstrateSample ps{};
	SdfSampleResult sdf{};
	RaycastHitResult ray{};
	SpectralIlluminantSample domLight{};
	size_t activeLightCount = 99u;
	float effFriction = 0.0f;
	float cohesion = 99.0f;
	AcousticWetFoleyBlend foley{};
	SensoryTrailEmission trail{};

	{
		ScopedZeroAllocProbe probe;
		PhysicalFieldBus bus;
		unattachedBytes = bus.totalRingAllocatedBytes();
		anyAttached = bus.anyProducerAttached();

		const simd_float3 pos{ 2.0f, -1.0f, 0.5f };
		vp = bus.velocityPressure().sampleVelocityPressure( pos );
		sl = bus.surfaceLiquid().sampleSurfaceLiquid( pos );
		th = bus.thermalPhase().sampleThermal( pos );
		ps = bus.porousSubstrate().samplePorousSubstrate( pos );
		(void)bus.porousSubstrate().applySurfaceFeedback( pos, 0.1f, 0.2f, 0.3f );
		sdf = bus.geometrySdf().sampleSignedDistanceDetailed( pos );
		ray = bus.geometrySdf().raycast( pos, simd_float3{ 0.0f, 0.0f, -1.0f }, 10.0f );
		activeLightCount = bus.spectralIlluminants().activeIlluminants().size();
		domLight = bus.spectralIlluminants().dominantIlluminant();
		effFriction = bus.sampleEffectiveFootingFriction( 0.85f, pos );
		cohesion = bus.sampleCapillaryCohesion( pos, 0.00025f );
		foley = bus.sampleAcousticWetFoley( pos );
		trail = bus.sampleSensoryTrail( pos );

		unattachedAllocs = probe.allocations();
	}

	CHECK( unattachedAllocs == 0ull );
	CHECK( unattachedBytes == 0u );
	CHECK( !anyAttached );
	CHECK_NEAR( vp.velX, 0.0f, 1e-6f );
	CHECK_NEAR( vp.overpressurePa, 0.0f, 1e-6f );
	CHECK_NEAR( vp.densityKgM3, kAmbientAirDensityKgPerM3, 1e-5f );
	CHECK_NEAR( vp.temperatureK, kAmbientTemperatureKelvin, 1e-5f );
	CHECK( vp.mediumFlags == kMediumGas );
	CHECK_NEAR( sl.filmThicknessMm, 0.0f, 1e-6f );
	CHECK_NEAR( sl.poreSaturation01, 0.0f, 1e-6f );
	CHECK_NEAR( sl.frictionMultiplier, 1.0f, 1e-6f );
	CHECK_NEAR( th.temperatureK, 293.15f, 1e-5f );
	CHECK_NEAR( th.relativeHumidity01, 0.5f, 1e-6f );
	CHECK_NEAR( th.ambientWindMps, 0.5f, 1e-6f );
	CHECK_NEAR( th.rainRateMmHr, 0.0f, 1e-6f );
	CHECK_NEAR( ps.porosity01, 0.0f, 1e-6f );
	CHECK( !sdf.valid );
	CHECK( !ray.hit );
	CHECK( activeLightCount == 0u );
	CHECK( domLight.illuminantId == static_cast<uint32_t>( engine::color::kIlluminantCieD65 ) );
	CHECK_NEAR( domLight.cctKelvin, 6504.0f, 1e-3f );
	CHECK_NEAR( effFriction, 0.85f, 1e-6f );
	CHECK_NEAR( cohesion, 0.0f, 1e-6f );
	CHECK_NEAR( foley.dryWeight, 1.0f, 1e-6f );
	CHECK_NEAR( trail.smellIntensity01, 0.0f, 1e-6f );
	CHECK( trail.smellChemicalClass == kSmellClassNone );

	// All-ports-disabled configuration allocates literally 0 ring bytes and rejects writes cleanly.
	PhysicalFieldBusConfig disabledCfg{};
	disabledCfg.enableVelocityPressurePort = false;
	disabledCfg.enableSurfaceLiquidPort = false;
	disabledCfg.enableThermalPhasePort = false;
	disabledCfg.enablePorousSubstratePort = false;
	disabledCfg.enableGeometrySdfPort = false;
	disabledCfg.enableSpectralIlluminantPort = false;
	disabledCfg.enableAudioAcousticsSynergy = false;
	disabledCfg.enableAiSensesSynergy = false;

	uint64_t disabledAllocs = 0ull;
	size_t disabledRingBytes = 1u;
	bool depPushDisabled = true;
	bool pressPushDisabled = true;
	bool lightPushDisabled = true;
	{
		ScopedZeroAllocProbe probe;
		PhysicalFieldBus disabledBus( disabledCfg );
		disabledRingBytes = disabledBus.totalRingAllocatedBytes();
		depPushDisabled = disabledBus.surfaceLiquid().pushSurfaceDeposit( SurfaceDepositEventGpu{} );
		pressPushDisabled = disabledBus.velocityPressure().pushPressureImpulse( PressureImpulseEventGpu{} );
		lightPushDisabled = disabledBus.spectralIlluminants().pushIlluminant( SpectralIlluminantSample{} );
		disabledAllocs = probe.allocations();
	}
	CHECK( disabledAllocs == 0ull );
	CHECK( disabledRingBytes == 0u );
	CHECK( !depPushDisabled );
	CHECK( !pressPushDisabled );
	CHECK( !lightPushDisabled );

	// Producer registration capacity (16 slots), overflow refusal, and idempotent unregister with 0 allocs.
	auto dummyVp = []( void*, simd_float3, VelocityPressureSample& ) noexcept -> bool { return false; };
	PhysicalFieldBus slotBus;
	uint64_t slotAllocs = 0ull;
	std::array<ProducerHandle, kFieldBusMaxProducersPerPort> handles{};
	ProducerHandle extraHandle = kInvalidProducerHandle;
	bool removedOk = false;
	bool removedTwice = true;
	ProducerHandle readdedHandle = kInvalidProducerHandle;
	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t i = 0u; i < kFieldBusMaxProducersPerPort; ++i ) {
			handles[i] = slotBus.velocityPressure().registerProducer( dummyVp, nullptr );
		}
		extraHandle = slotBus.velocityPressure().registerProducer( dummyVp, nullptr );
		removedOk = slotBus.velocityPressure().unregisterProducer( handles[7] );
		removedTwice = slotBus.velocityPressure().unregisterProducer( handles[7] );
		readdedHandle = slotBus.velocityPressure().registerProducer( dummyVp, nullptr );
		slotAllocs = probe.allocations();
	}
	CHECK( slotAllocs == 0ull );
	for ( ProducerHandle h : handles ) {
		CHECK( h != kInvalidProducerHandle );
	}
	CHECK( extraHandle == kInvalidProducerHandle );
	CHECK( removedOk );
	CHECK( !removedTwice );
	CHECK( readdedHandle != kInvalidProducerHandle );
	CHECK( slotBus.velocityPressure().producerCount() == kFieldBusMaxProducersPerPort );

	std::cout << "[PASS] Zero-cost unattached & disabled paths + 16-slot producer lifecycle (0 allocs)\n";
}

// 4. 18-core lock-free MPSC stress test: 0 lost, 0 corrupt, 0 duplicates, 0 steady-state allocs.
void testConcurrent18CoreLockFreeMpsc() {
	using namespace engine::core::fields;

	constexpr uint32_t kThreads = 18u;
	constexpr uint32_t kFrames = 8u;
	constexpr uint32_t kDepositsPerThread = 512u;
	constexpr uint32_t kPressuresPerThread = 128u;
	constexpr uint32_t kTotalDepositsPerFrame = kThreads * kDepositsPerThread;
	constexpr uint32_t kTotalPressuresPerFrame = kThreads * kPressuresPerThread;

	PhysicalFieldBusConfig cfg{};
	cfg.maxSurfaceDepositEventsPerFrame = 16384u;
	cfg.maxPressureImpulseEventsPerFrame = 4096u;
	cfg.strictZeroAllocSteadyState = true;

	PhysicalFieldBus bus( cfg );

	std::vector<uint8_t> seenDeposit( kTotalDepositsPerFrame, 0u );
	std::vector<uint8_t> seenPressure( kTotalPressuresPerFrame, 0u );

	std::atomic<uint32_t> workersReady{ 0u };
	std::atomic<uint32_t> phaseStart{ 0u };
	std::atomic<uint32_t> finishedInFrame{ 0u };
	std::atomic<uint32_t> pushFailures{ 0u };

	std::vector<std::thread> workers;
	workers.reserve( kThreads );
	for ( uint32_t tid = 0u; tid < kThreads; ++tid ) {
		workers.emplace_back( [&, tid]() {
			workersReady.fetch_add( 1u, std::memory_order_release );
			for ( uint32_t frame = 0u; frame < kFrames; ++frame ) {
				while ( phaseStart.load( std::memory_order_acquire ) <= frame ) {
					std::this_thread::yield();
				}
				for ( uint32_t seq = 0u; seq < kDepositsPerThread; ++seq ) {
					const uint32_t id = tid * kDepositsPerThread + seq;
					SurfaceDepositEventGpu ev{};
					ev.worldX = static_cast<float>( id );
					ev.worldY = static_cast<float>( frame );
					ev.worldZ = static_cast<float>( tid );
					ev.volumeMl = 0.5f + static_cast<float>( seq ) * 0.01f;
					ev.speciesAndFlags = packSurfaceDepositMeta(
						static_cast<uint32_t>( 1u + ( id % 10u ) ), kDepositSourceApicSplash,
						static_cast<uint32_t>( ( frame + tid ) & 0xffu ) );
					ev.impactSpeedMps = 2.0f + static_cast<float>( tid );
					ev.tempC = 20.0f + static_cast<float>( frame );
					ev.soluteConcentration01 =
						static_cast<float>( seq ) / static_cast<float>( kDepositsPerThread );
					if ( !bus.surfaceLiquid().pushSurfaceDeposit( ev ) ) {
						pushFailures.fetch_add( 1u, std::memory_order_relaxed );
					}
				}
				for ( uint32_t seq = 0u; seq < kPressuresPerThread; ++seq ) {
					const uint32_t id = tid * kPressuresPerThread + seq;
					PressureImpulseEventGpu imp{};
					imp.worldX = static_cast<float>( id );
					imp.worldY = static_cast<float>( frame );
					imp.worldZ = static_cast<float>( tid );
					imp.overpressurePa = static_cast<float>( static_cast<int32_t>( id ) - 1000 );
					imp.impulseDirX = static_cast<float>( tid );
					imp.impulseDirY = static_cast<float>( seq );
					imp.impulseDirZ = -static_cast<float>( frame );
					imp.sourceAndFlags = packPressureImpulseMeta( kPressureSourceBlastShock, id & 0xffffffu );
					if ( !bus.velocityPressure().pushPressureImpulse( imp ) ) {
						pushFailures.fetch_add( 1u, std::memory_order_relaxed );
					}
				}
				finishedInFrame.fetch_add( 1u, std::memory_order_release );
			}
		} );
	}

	while ( workersReady.load( std::memory_order_acquire ) < kThreads ) {
		std::this_thread::yield();
	}

	uint64_t totalDrainedDeposits = 0ull;
	uint64_t totalDrainedPressures = 0ull;
	uint64_t corruptCount = 0ull;
	uint64_t duplicateCount = 0ull;
	uint64_t missingCount = 0ull;
	uint64_t steadyAllocs = 0ull;

	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t frame = 0u; frame < kFrames; ++frame ) {
			bus.beginFrame();
			finishedInFrame.store( 0u, std::memory_order_release );
			phaseStart.store( frame + 1u, std::memory_order_release );
			while ( finishedInFrame.load( std::memory_order_acquire ) < kThreads ) {
				std::this_thread::yield();
			}

			std::fill( seenDeposit.begin(), seenDeposit.end(), 0u );
			const auto deposits = bus.surfaceLiquid().drainSurfaceDeposits();
			totalDrainedDeposits += deposits.size();
			for ( const auto& ev : deposits ) {
				const uint32_t id = static_cast<uint32_t>( ev.worldX + 0.5f );
				const uint32_t evFrame = static_cast<uint32_t>( ev.worldY + 0.5f );
				const uint32_t evTid = static_cast<uint32_t>( ev.worldZ + 0.5f );
				if ( id >= kTotalDepositsPerFrame || evFrame != frame || evTid != id / kDepositsPerThread ) {
					++corruptCount;
					continue;
				}
				const uint32_t expectedSpecies = 1u + ( id % 10u );
				const uint32_t expectedFlags = ( frame + evTid ) & 0xffu;
				if ( unpackDepositSpeciesId( ev.speciesAndFlags ) != expectedSpecies ||
					 unpackDepositSourceKind( ev.speciesAndFlags ) != kDepositSourceApicSplash ||
					 unpackDepositFlags( ev.speciesAndFlags ) != expectedFlags ) {
					++corruptCount;
					continue;
				}
				if ( seenDeposit[id] != 0u ) {
					++duplicateCount;
				}
				seenDeposit[id] = 1u;
			}
			for ( uint8_t s : seenDeposit ) {
				if ( s == 0u ) {
					++missingCount;
				}
			}

			std::fill( seenPressure.begin(), seenPressure.end(), 0u );
			const auto pressures = bus.velocityPressure().drainPressureImpulses();
			totalDrainedPressures += pressures.size();
			for ( const auto& imp : pressures ) {
				const uint32_t id = static_cast<uint32_t>( imp.worldX + 0.5f );
				const uint32_t impFrame = static_cast<uint32_t>( imp.worldY + 0.5f );
				const uint32_t impTid = static_cast<uint32_t>( imp.worldZ + 0.5f );
				if ( id >= kTotalPressuresPerFrame || impFrame != frame ||
					 impTid != id / kPressuresPerThread ) {
					++corruptCount;
					continue;
				}
				if ( unpackPressureSourceKind( imp.sourceAndFlags ) != kPressureSourceBlastShock ||
					 unpackPressureFlags( imp.sourceAndFlags ) != ( id & 0xffffffu ) ) {
					++corruptCount;
					continue;
				}
				if ( seenPressure[id] != 0u ) {
					++duplicateCount;
				}
				seenPressure[id] = 1u;
			}
			for ( uint8_t s : seenPressure ) {
				if ( s == 0u ) {
					++missingCount;
				}
			}
		}
		steadyAllocs = probe.allocations();
	}

	for ( auto& t : workers ) {
		t.join();
	}

	CHECK( steadyAllocs == 0ull );
	CHECK( pushFailures.load() == 0u );
	CHECK( totalDrainedDeposits == static_cast<uint64_t>( kFrames ) * kTotalDepositsPerFrame );
	CHECK( totalDrainedPressures == static_cast<uint64_t>( kFrames ) * kTotalPressuresPerFrame );
	CHECK( corruptCount == 0ull );
	CHECK( duplicateCount == 0ull );
	CHECK( missingCount == 0ull );
	CHECK( bus.surfaceLiquid().surfaceDepositTotalDropped() == 0ull );
	CHECK( bus.velocityPressure().pressureImpulseTotalDropped() == 0ull );

	// 18-core bounded overflow accounting + mid-frame concurrent drain without torn reads.
	PhysicalFieldBusConfig smallCfg{};
	smallCfg.maxSurfaceDepositEventsPerFrame = 512u;
	smallCfg.maxPressureImpulseEventsPerFrame = 256u;
	smallCfg.strictZeroAllocSteadyState = true;
	PhysicalFieldBus overflowBus( smallCfg );

	std::atomic<uint32_t> ovReady{ 0u };
	std::atomic<bool> ovGo{ false };
	std::atomic<uint32_t> ovDone{ 0u };
	std::vector<std::thread> ovWorkers;
	ovWorkers.reserve( kThreads );
	for ( uint32_t tid = 0u; tid < kThreads; ++tid ) {
		ovWorkers.emplace_back( [&, tid]() {
			ovReady.fetch_add( 1u, std::memory_order_release );
			while ( !ovGo.load( std::memory_order_acquire ) ) {
				std::this_thread::yield();
			}
			for ( uint32_t seq = 0u; seq < 100u; ++seq ) {
				SurfaceDepositEventGpu ev{};
				ev.worldX = static_cast<float>( tid * 100u + seq );
				ev.speciesAndFlags =
					packSurfaceDepositMeta( kLiquidSpeciesFreshWater, kDepositSourceRain, 0x5Au );
				(void)overflowBus.surfaceLiquid().pushSurfaceDeposit( ev );
			}
			for ( uint32_t seq = 0u; seq < 50u; ++seq ) {
				PressureImpulseEventGpu imp{};
				imp.worldX = static_cast<float>( tid * 50u + seq );
				imp.sourceAndFlags = packPressureImpulseMeta( kPressureSourceCavitationCollapse, 0xA5A5u );
				(void)overflowBus.velocityPressure().pushPressureImpulse( imp );
			}
			ovDone.fetch_add( 1u, std::memory_order_release );
		} );
	}
	while ( ovReady.load( std::memory_order_acquire ) < kThreads ) {
		std::this_thread::yield();
	}

	uint64_t ovAllocs = 0ull;
	uint32_t midAndFinalDeposits = 0u;
	uint32_t midAndFinalPressures = 0u;
	uint32_t ovCorrupt = 0u;
	{
		ScopedZeroAllocProbe probe;
		overflowBus.beginFrame();
		ovGo.store( true, std::memory_order_release );
		while ( ovDone.load( std::memory_order_acquire ) < kThreads ) {
			for ( const auto& ev : overflowBus.surfaceLiquid().drainSurfaceDeposits() ) {
				if ( unpackDepositFlags( ev.speciesAndFlags ) != 0x5Au ) {
					++ovCorrupt;
				}
				++midAndFinalDeposits;
			}
			for ( const auto& imp : overflowBus.velocityPressure().drainPressureImpulses() ) {
				if ( unpackPressureFlags( imp.sourceAndFlags ) != 0xA5A5u ) {
					++ovCorrupt;
				}
				++midAndFinalPressures;
			}
			std::this_thread::yield();
		}
		for ( const auto& ev : overflowBus.surfaceLiquid().drainSurfaceDeposits() ) {
			if ( unpackDepositFlags( ev.speciesAndFlags ) != 0x5Au ) {
				++ovCorrupt;
			}
			++midAndFinalDeposits;
		}
		for ( const auto& imp : overflowBus.velocityPressure().drainPressureImpulses() ) {
			if ( unpackPressureFlags( imp.sourceAndFlags ) != 0xA5A5u ) {
				++ovCorrupt;
			}
			++midAndFinalPressures;
		}
		ovAllocs = probe.allocations();
	}
	for ( auto& t : ovWorkers ) {
		t.join();
	}

	CHECK( ovAllocs == 0ull );
	CHECK( ovCorrupt == 0u );
	CHECK( midAndFinalDeposits == 512u );
	CHECK( overflowBus.surfaceLiquid().surfaceDepositDroppedThisFrame() == ( kThreads * 100u - 512u ) );
	CHECK( midAndFinalPressures == 256u );
	CHECK( overflowBus.velocityPressure().pressureImpulseDroppedThisFrame() == ( kThreads * 50u - 256u ) );

	std::cout << "[PASS] 18-core lock-free MPSC stress + concurrent mid-frame drain + overflow: deposits="
			  << totalDrainedDeposits << ", pressures=" << totalDrainedPressures
			  << ", steadyAllocs=" << steadyAllocs << "\n";
}

// 5. End-to-end emergent multi-system synergy across all 6 ports.
void testEmergentMultiSystemSynergy() {
	using namespace engine::core::fields;
	using namespace engine::units;

	PhysicalFieldBusConfig cfg{};
	PhysicalFieldBus bus( cfg );

	// Mock Fluid/AeroVortex producer.
	struct WindProducer {
		float vx = 6.0f;
		float vy = -2.0f;
		float vz = 0.0f;
	} wind{};
	auto sampleWind = []( void* ctx, simd_float3, VelocityPressureSample& out ) noexcept -> bool {
		const auto* w = static_cast<const WindProducer*>( ctx );
		out.velX = w->vx;
		out.velY = w->vy;
		out.velZ = w->vz;
		out.overpressurePa = 15.0f;
		out.densityKgM3 = kAmbientAirDensityKgPerM3;
		out.temperatureK = kAmbientTemperatureKelvin;
		out.vorticityMagPerS = 2.5f;
		out.mediumFlags = kMediumGas;
		return true;
	};

	// Mock CompressibleBlast producer.
	struct BlastProducer {
		simd_float3 center{ 0.0f, 0.0f, 0.0f };
		float radiusM = 10.0f;
	} blast{};
	auto sampleBlast = []( void* ctx, simd_float3 pos, VelocityPressureSample& out ) noexcept -> bool {
		const auto* b = static_cast<const BlastProducer*>( ctx );
		const simd_float3 d = pos - b->center;
		const float distSq = d.x * d.x + d.y * d.y + d.z * d.z;
		if ( distSq > b->radiusM * b->radiusM ) {
			return false;
		}
		out.velX = 28.0f;
		out.velY = 12.0f;
		out.velZ = 3.0f;
		out.overpressurePa = 48000.0f;
		out.densityKgM3 = 2.65f;
		out.temperatureK = kAmbientTemperatureKelvin + 400.0f;
		out.vorticityMagPerS = 9.0f;
		out.mediumFlags = kMediumGas | kMediumShockFront;
		return true;
	};

	const ProducerHandle hWind = bus.velocityPressure().registerProducer( sampleWind, &wind );
	const ProducerHandle hBlast = bus.velocityPressure().registerProducer( sampleBlast, &blast );
	CHECK( hWind != kInvalidProducerHandle && hBlast != kInvalidProducerHandle );

	// Inside blast radius: wind + blast superpose linearly.
	const VelocityPressureSample inside =
		bus.velocityPressure().sampleVelocityPressure( Pos3Meters( 2.0f, 0.0f, 0.0f ) );
	CHECK_NEAR( inside.velX, 34.0f, 1e-5f );
	CHECK_NEAR( inside.velY, 10.0f, 1e-5f );
	CHECK_NEAR( inside.velZ, 3.0f, 1e-5f );
	CHECK_NEAR( inside.overpressurePa, 48015.0f, 1e-3f );
	CHECK_NEAR( inside.densityKgM3, 2.65f, 1e-5f );
	CHECK_NEAR( inside.temperatureK, kAmbientTemperatureKelvin + 400.0f, 1e-3f );
	CHECK_NEAR( inside.vorticityMagPerS, 11.5f, 1e-5f );
	CHECK( ( inside.mediumFlags & ( kMediumGas | kMediumShockFront ) ) == ( kMediumGas | kMediumShockFront ) );

	// Outside blast radius: only wind contributes.
	const VelocityPressureSample outside =
		bus.velocityPressure().sampleVelocityPressure( simd_float3{ 25.0f, 0.0f, 0.0f } );
	CHECK_NEAR( outside.velX, 6.0f, 1e-5f );
	CHECK_NEAR( outside.overpressurePa, 15.0f, 1e-4f );
	CHECK( ( outside.mediumFlags & kMediumShockFront ) == 0u );

	// Mock SurfaceLiquidField producer keyed by spatial zone X:
	//   x in [0, 2): fresh arterial blood
	//   x in [2, 4): aged 24h dried blood
	//   x in [4, 6): standing rain puddle
	//   x in [6, 8): dried efflorescent brine crust
	//   x in [8, 10): sticky slurry mud
	struct SurfaceZones {
		float wetSandSat = 0.3333333f;
	} zones{};
	auto sampleLiquidZones = []( void* ctx, simd_float3 pos, SurfaceLiquidSample& out ) noexcept -> bool {
		const auto* z = static_cast<const SurfaceZones*>( ctx );
		if ( pos.x >= 0.0f && pos.x < 2.0f ) {
			out.filmThicknessMm = 0.85f;
			out.poreSaturation01 = 0.25f;
			out.seepageDepthMm = 0.4f;
			out.ageSec = 5.0f;
			out.frictionMultiplier = 0.62f;
			out.acousticAbsorptionShift = -0.10f;
			out.scentVolatility01 = 0.92f;
			out.visualTrailContrast01 = 0.94f;
			out.primarySpeciesId = kLiquidSpeciesArterialBlood;
			out.surfaceFlags = kSurfFlagNone;
			return true;
		}
		if ( pos.x >= 2.0f && pos.x < 4.0f ) {
			out.filmThicknessMm = 0.01f;
			out.poreSaturation01 = 0.04f;
			out.seepageDepthMm = 1.6f;
			out.ageSec = 86400.0f;
			out.frictionMultiplier = 1.05f;
			out.acousticAbsorptionShift = 0.08f;
			out.scentVolatility01 = 0.12f;
			out.visualTrailContrast01 = 0.56f;
			out.primarySpeciesId = kLiquidSpeciesArterialBlood;
			out.surfaceFlags = kSurfFlagCoagulated | kSurfFlagCracked;
			return true;
		}
		if ( pos.x >= 4.0f && pos.x < 6.0f ) {
			out.filmThicknessMm = 3.2f;
			out.poreSaturation01 = 0.90f;
			out.ageSec = 120.0f;
			out.frictionMultiplier = 0.68f;
			out.acousticAbsorptionShift = -0.15f;
			out.scentVolatility01 = 0.08f;
			out.visualTrailContrast01 = 0.35f;
			out.primarySpeciesId = kLiquidSpeciesFreshWater;
			out.surfaceFlags = kSurfFlagStandingPuddle;
			return true;
		}
		if ( pos.x >= 6.0f && pos.x < 8.0f ) {
			out.filmThicknessMm = 0.0f;
			out.poreSaturation01 = 0.04f;
			out.ageSec = 14400.0f;
			out.frictionMultiplier = 1.10f;
			out.acousticAbsorptionShift = 0.12f;
			out.scentVolatility01 = 0.05f;
			out.visualTrailContrast01 = 0.42f;
			out.primarySpeciesId = kLiquidSpeciesSaltBrine;
			out.surfaceFlags = kSurfFlagEfflorescent | kSurfFlagCracked;
			return true;
		}
		if ( pos.x >= 8.0f && pos.x < 10.0f ) {
			out.filmThicknessMm = 0.4f;
			out.poreSaturation01 = 0.70f;
			out.ageSec = 300.0f;
			out.frictionMultiplier = 0.72f;
			out.primarySpeciesId = kLiquidSpeciesMudSlurry;
			out.surfaceFlags = kSurfFlagSlurryMud;
			return true;
		}
		if ( pos.x >= 10.0f && pos.x < 12.0f ) {
			out.filmThicknessMm = 0.0f;
			out.poreSaturation01 = z->wetSandSat;
			out.primarySpeciesId = kLiquidSpeciesFreshWater;
			out.surfaceFlags = kSurfFlagNone;
			return true;
		}
		return false;
	};
	CHECK( bus.surfaceLiquid().registerProducer( sampleLiquidZones, &zones ) != kInvalidProducerHandle );

	// A. Fresh arterial blood -> slippery + strong metallic smell + vivid visual contrast
	//    vs aged 24h dried blood -> gripping crust + low smell + dark brown contrast.
	constexpr float kBaseConcreteFriction = 0.85f;
	const simd_float3 freshBloodPos{ 1.0f, 0.0f, 0.0f };
	const simd_float3 agedBloodPos{ 3.0f, 0.0f, 0.0f };
	const float freshBloodFriction = bus.sampleEffectiveFootingFriction( kBaseConcreteFriction, freshBloodPos );
	const float agedBloodFriction = bus.sampleEffectiveFootingFriction( kBaseConcreteFriction, agedBloodPos );
	const SensoryTrailEmission freshBloodTrail = bus.sampleSensoryTrail( freshBloodPos );
	const SensoryTrailEmission agedBloodTrail = bus.sampleSensoryTrail( agedBloodPos );

	CHECK( freshBloodFriction < 0.35f * kBaseConcreteFriction );
	CHECK( agedBloodFriction > kBaseConcreteFriction );
	CHECK( agedBloodFriction > freshBloodFriction * 3.0f );
	CHECK( freshBloodTrail.smellChemicalClass == kSmellClassBlood );
	CHECK( agedBloodTrail.smellChemicalClass == kSmellClassBlood );
	CHECK( freshBloodTrail.smellIntensity01 > 0.70f );
	CHECK( agedBloodTrail.smellIntensity01 < 0.05f );
	CHECK( freshBloodTrail.visualTrailContrast01 > 0.90f );
	CHECK( agedBloodTrail.visualTrailContrast01 > 0.25f && agedBloodTrail.visualTrailContrast01 < 0.65f );
	CHECK( freshBloodTrail.visualTrailContrast01 > agedBloodTrail.visualTrailContrast01 );
	CHECK_NEAR( agedBloodTrail.estimatedAgeSec, 86400.0f, 1e-3f );

	// B. Wet sand DEM capillary liquid-bridge cohesion curve (independent Fisher-Rumpf oracle).
	constexpr float kSandRadiusM = 0.00025f;
	const simd_float3 sandPos{ 11.0f, 0.0f, 0.0f };
	auto evalSandCohesion = [&]( float sat ) -> float {
		zones.wetSandSat = sat;
		return bus.sampleCapillaryCohesion( sandPos, kSandRadiusM );
	};
	const float cDry = evalSandCohesion( 0.0f );
	const float cLow = evalSandCohesion( 0.05f );
	const float cFunicLo = evalSandCohesion( 0.15f );
	const float cPeak = evalSandCohesion( 1.0f / 3.0f );
	const float cFunicHi = evalSandCohesion( 0.55f );
	const float cHigh = evalSandCohesion( 0.85f );
	const float cSubmerged = evalSandCohesion( 1.0f );

	// Hand-worked Fisher-Rumpf peak: 3 * gamma_water / R = 3 * 0.0728 / 0.00025 = 873.6 Pa.
	CHECK_NEAR( cDry, 0.0f, 1e-6f );
	CHECK_NEAR( cSubmerged, 0.0f, 1e-6f );
	CHECK_NEAR( cPeak, 873.6f, 1.0f );
	CHECK( cPeak > cFunicLo && cFunicLo > cLow && cLow > 0.0f );
	CHECK( cPeak > cFunicHi && cFunicHi > cHigh && cHigh > 0.0f );

	// Finer silt (R / 5) exhibits 5x Laplace capillary suction.
	zones.wetSandSat = 1.0f / 3.0f;
	const float cSilt = bus.sampleCapillaryCohesion( sandPos, kSandRadiusM * 0.2f );
	CHECK_NEAR( cSilt, cPeak * 5.0f, 5.0f );

	// C. Acoustic wet foley weights: puddle -> splash, dried brine -> crunchy crust, mud -> sticky mud.
	const AcousticWetFoleyBlend puddleFoley = bus.sampleAcousticWetFoley( simd_float3{ 5.0f, 0.0f, 0.0f } );
	const AcousticWetFoleyBlend brineFoley = bus.sampleAcousticWetFoley( simd_float3{ 7.0f, 0.0f, 0.0f } );
	const AcousticWetFoleyBlend mudFoley = bus.sampleAcousticWetFoley( simd_float3{ 9.0f, 0.0f, 0.0f } );

	auto sumWeights = []( const AcousticWetFoleyBlend& b ) {
		return b.dryWeight + b.dampWeight + b.splashWeight + b.stickyMudWeight + b.crunchyCrustWeight;
	};
	CHECK_NEAR( sumWeights( puddleFoley ), 1.0f, 1e-5f );
	CHECK_NEAR( sumWeights( brineFoley ), 1.0f, 1e-5f );
	CHECK_NEAR( sumWeights( mudFoley ), 1.0f, 1e-5f );
	CHECK( puddleFoley.splashWeight > 0.70f );
	CHECK( puddleFoley.splashWeight > puddleFoley.dampWeight &&
		   puddleFoley.splashWeight > puddleFoley.crunchyCrustWeight );
	CHECK( puddleFoley.highFreqAbsorptionDelta < 0.0f );
	CHECK( brineFoley.crunchyCrustWeight > 0.80f );
	CHECK( brineFoley.crunchyCrustWeight > brineFoley.splashWeight &&
		   brineFoley.crunchyCrustWeight > brineFoley.dryWeight );
	CHECK( mudFoley.stickyMudWeight > mudFoley.splashWeight && mudFoley.stickyMudWeight > mudFoley.dampWeight );

	// D. Porous substrate sampling + irreversible chemical/thermal feedback + SDF/Raycast + Spectral
	// illuminants.
	struct SubstrateMock {
		float totalAcidEtch = 0.0f;
		float totalChar = 0.0f;
		float totalStain = 0.0f;
	} subMock{};
	auto sampleSub = []( void*, simd_float3, PorousSubstrateSample& out ) noexcept -> bool {
		out.porosity01 = 0.22f;
		out.poreRadiusUm = 12.0f;
		out.permeabilityLog10M2 = -13.5f;
		out.anisotropyRatio = 1.4f;
		out.tangentDirX = 0.8f;
		out.tangentDirY = 0.6f;
		out.coatingBarrier01 = 0.1f;
		out.baseContactAngleDeg = 42.0f;
		return true;
	};
	auto feedbackSub = []( void* ctx, simd_float3, float acid, float ch, float stain ) noexcept -> void {
		auto* m = static_cast<SubstrateMock*>( ctx );
		m->totalAcidEtch += acid;
		m->totalChar += ch;
		m->totalStain += stain;
	};
	CHECK( bus.porousSubstrate().registerProducer( sampleSub, &subMock ) != kInvalidProducerHandle );
	CHECK( bus.porousSubstrate().registerFeedbackReceiver( feedbackSub, &subMock ) != kInvalidProducerHandle );

	const PorousSubstrateSample stone =
		bus.porousSubstrate().samplePorousSubstrate( simd_float3{ 0.0f, 0.0f, 0.0f } );
	CHECK_NEAR( stone.porosity01, 0.22f, 1e-6f );
	CHECK_NEAR( stone.baseContactAngleDeg, 42.0f, 1e-5f );
	CHECK( bus.porousSubstrate().applySurfaceFeedback( simd_float3{ 1.0f, 0.0f, 0.0f }, 0.15f, 0.25f, 0.40f ) ==
		   1u );
	CHECK_NEAR( subMock.totalAcidEtch, 0.15f, 1e-6f );
	CHECK_NEAR( subMock.totalChar, 0.25f, 1e-6f );
	CHECK_NEAR( subMock.totalStain, 0.40f, 1e-6f );

	// Geometry SDF (ground plane z=0 + sphere at (0,0,2) r=1) & Raycast.
	auto floorSdf = []( void*, simd_float3 p, SdfSampleResult& out ) noexcept -> bool {
		out.signedDistanceM = p.z;
		out.normal = simd_float3{ 0.0f, 0.0f, 1.0f };
		out.materialId = 1u;
		out.valid = true;
		return true;
	};
	auto sphereSdf = []( void*, simd_float3 p, SdfSampleResult& out ) noexcept -> bool {
		const simd_float3 c{ 0.0f, 0.0f, 2.0f };
		const simd_float3 d = p - c;
		const float len = std::sqrt( d.x * d.x + d.y * d.y + d.z * d.z );
		out.signedDistanceM = len - 1.0f;
		out.normal =
			( len > 1e-6f ) ? simd_float3{ d.x / len, d.y / len, d.z / len } : simd_float3{ 0.0f, 0.0f, 1.0f };
		out.materialId = 2u;
		out.valid = true;
		return true;
	};
	auto floorRay = []( void*, simd_float3 orig, simd_float3 dir, float maxDist,
						RaycastHitResult& out ) noexcept -> bool {
		if ( dir.z >= -1e-6f || orig.z < 0.0f ) {
			return false;
		}
		const float t = -orig.z / dir.z;
		if ( t < 0.0f || t > maxDist ) {
			return false;
		}
		out.hit = true;
		out.distanceM = t;
		out.positionM = simd_float3{ orig.x + dir.x * t, orig.y + dir.y * t, 0.0f };
		out.normal = simd_float3{ 0.0f, 0.0f, 1.0f };
		out.materialId = 1u;
		return true;
	};
	CHECK( bus.geometrySdf().registerSdfProducer( floorSdf, nullptr ) != kInvalidProducerHandle );
	CHECK( bus.geometrySdf().registerSdfProducer( sphereSdf, nullptr ) != kInvalidProducerHandle );
	CHECK( bus.geometrySdf().registerRaycastProducer( floorRay, nullptr ) != kInvalidProducerHandle );

	simd_float3 nrm{};
	const float dNearSphere = bus.geometrySdf().sampleSignedDistance( simd_float3{ 0.0f, 0.0f, 3.25f }, &nrm );
	CHECK_NEAR( dNearSphere, 0.25f, 1e-5f );
	CHECK_NEAR( nrm.z, 1.0f, 1e-5f );
	const RaycastHitResult floorHit =
		bus.geometrySdf().raycast( simd_float3{ 1.0f, 2.0f, 5.0f }, simd_float3{ 0.0f, 0.0f, -2.0f }, 10.0f );
	CHECK( floorHit.hit );
	CHECK_NEAR( floorHit.distanceM, 5.0f, 1e-5f );

	// Spectral illuminants: GasMantle (explicit dominant) + SodiumVapor (higher lux).
	SpectralIlluminantSample sodium{};
	sodium.illuminantId = static_cast<uint32_t>( engine::color::kIlluminantSodiumVaporLpsHps );
	sodium.cctKelvin = 2050.0f;
	sodium.intensityLux = 800.0f;
	sodium.dirZ = 1.0f;

	SpectralIlluminantSample gasMantle{};
	gasMantle.illuminantId = static_cast<uint32_t>( engine::color::kIlluminantGasMantleWelsbach );
	gasMantle.cctKelvin = 3100.0f;
	gasMantle.intensityLux = 320.0f;
	gasMantle.flags = kIlluminantFlagDominant | kIlluminantFlagCastsShadows;
	gasMantle.dirZ = 1.0f;

	CHECK( bus.spectralIlluminants().pushIlluminant( sodium ) );
	CHECK( bus.spectralIlluminants().pushIlluminant( gasMantle ) );
	CHECK( bus.spectralIlluminants().activeIlluminants().size() == 2u );
	CHECK( bus.spectralIlluminants().dominantIlluminant().illuminantId ==
		   static_cast<uint32_t>( engine::color::kIlluminantGasMantleWelsbach ) );

	// 1000-iteration steady-state multi-port query sweep under ScopedZeroAllocProbe.
	uint64_t querySweepAllocs = 0ull;
	float sink = 0.0f;
	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t i = 0u; i < 1000u; ++i ) {
			const simd_float3 p{ static_cast<float>( i % 12u ) + 0.5f, 0.0f, 1.0f };
			const auto vpS = bus.velocityPressure().sampleVelocityPressure( p );
			const auto slS = bus.surfaceLiquid().sampleSurfaceLiquid( p );
			const auto thS = bus.thermalPhase().sampleThermal( p );
			const auto psS = bus.porousSubstrate().samplePorousSubstrate( p );
			const float d = bus.geometrySdf().sampleSignedDistance( p );
			const auto fo = bus.sampleAcousticWetFoley( p );
			const auto tr = bus.sampleSensoryTrail( p );
			const float mu = computeEffectiveFootingFriction( 0.85f, slS );
			const float coh = computeCapillaryLiquidBridgeCohesion( slS, kSandRadiusM );
			const auto dom = bus.spectralIlluminants().dominantIlluminant();
			sink += vpS.velX + thS.temperatureK + psS.porosity01 + d + fo.splashWeight + tr.smellIntensity01 +
					mu + coh + dom.cctKelvin;
		}
		querySweepAllocs = probe.allocations();
	}
	CHECK( querySweepAllocs == 0ull );
	CHECK( std::isfinite( sink ) );

	std::cout << "[PASS] Emergent multi-system synergy: blood(mu " << freshBloodFriction << " -> "
			  << agedBloodFriction << ", smell " << freshBloodTrail.smellIntensity01 << " -> "
			  << agedBloodTrail.smellIntensity01 << "), wetSandPeak=" << cPeak
			  << " Pa, puddleSplash=" << puddleFoley.splashWeight
			  << ", brineCrunch=" << brineFoley.crunchyCrustWeight << ", queryAllocs=" << querySweepAllocs
			  << "\n";
}

} // namespace

int main() {
	testAbiAndMetalGpu();
	testMirroredConfigAndOverrides();
	testZeroCostUnattachedAndDisabledPaths();
	testConcurrent18CoreLockFreeMpsc();
	testEmergentMultiSystemSynergy();

	if ( gFailures != 0 ) {
		std::cerr << "[FAIL] PhysicalFieldBusTest completed with " << gFailures << " failure(s)\n";
		return 1;
	}
	std::cout << "[PASS] PhysicalFieldBusTest: ALL CHECKS PASSED (0 failures)\n";
	return 0;
}
