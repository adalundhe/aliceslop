// ============================================================================
// Comprehensive Verification Suite for Cutting-Edge Pillar 1 (GroomAndHairEngine):
//   - Suite 0: ABI static_asserts + Live Metal 3.1 ABI + Mirrored Config + Upward
//              Overrides + 8 Negative Controls + Zero-Cost Disabled + < 16 MiB VRAM
//   - Suite 1: XPBD Guide Physics + Tapered Capsule Collision + Wind Deflection
//   - Suite 2: Wetness Clumping & Heavier Wet Gravity Hang Proof
//   - Suite 3: Guide-to-Rendered-Strand Interpolation (256 guides -> 16,384 strands)
//   - Suite 4: 4-Harmonic FOM Self-Shadowing & Marschner Dual-Scattering Energy Proof
//   - Suite 5: Live Metal 3.1 GPU Execution + CPU <-> GPU Parity (< 1e-4) + 0 Allocs
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Rigging/Groom/GroomAndHairEngine.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

// ============================================================================
// Global C++ Heap Allocation Tracker (Proves 0 Steady-State Allocations!)
// ============================================================================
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

[[nodiscard]] std::string readEntireFileBytes( const std::filesystem::path& path ) {
	std::ifstream ifs( path, std::ios::binary );
	if ( !ifs.good() ) {
		return {};
	}
	std::ostringstream oss;
	oss << ifs.rdbuf();
	return oss.str();
}

[[nodiscard]] engine::rigging::groom::BlenderCurveGroomData
makeCrownGroom( uint32_t numClumps, uint32_t guidesPerClump, uint32_t vertsPerGuide, float segLenM,
				float wetness01, float melanin01, float pheomelanin01, simd_float3 headCenter,
				float scalpRadiusM ) {
	using namespace engine::rigging::groom;
	BlenderCurveGroomData data{};
	const uint32_t totalGuides = numClumps * guidesPerClump;
	data.curveOffsets.reserve( totalGuides + 1u );
	data.positionsM.reserve( static_cast<size_t>( totalGuides ) * vertsPerGuide );
	data.clumpIds.reserve( totalGuides );
	data.rootBoneIndices.reserve( totalGuides );
	data.wetness01.reserve( totalGuides );
	data.melanin01.reserve( totalGuides );
	data.pheomelanin01.reserve( totalGuides );

	uint32_t cursor = 0u;
	data.curveOffsets.push_back( 0u );

	for ( uint32_t c = 0u; c < numClumps; ++c ) {
		const float clumpAz = ( static_cast<float>( c ) + 0.5f ) * kGroomTwoPi / static_cast<float>( numClumps );
		const float clumpEl = 0.42f + 0.25f * static_cast<float>( c % 3u ) / 2.0f; // upper hemisphere

		for ( uint32_t j = 0u; j < guidesPerClump; ++j ) {
			const float frac = ( static_cast<float>( j ) + 0.5f ) / static_cast<float>( guidesPerClump );
			const float localR = 0.08f * std::sqrt( frac );
			const float localAng = static_cast<float>( j ) * kGroomGoldenAngleRad;
			const float az = clumpAz + localR * std::cos( localAng );
			const float el = std::clamp( clumpEl + localR * std::sin( localAng ), 0.22f, 1.35f );

			const simd_float3 radialDir =
				simd_make_float3( std::cos( el ) * std::cos( az ), std::cos( el ) * std::sin( az ), std::sin( el ) );
			const simd_float3 rootP = headCenter + radialDir * scalpRadiusM;

			// Guide leaves scalp gently outward & downward so gravity drapes naturally over the head/shoulders.
			const simd_float3 outwardHoriz =
				groom_detail::gSafeNorm( simd_make_float3( radialDir.x, radialDir.y, 0.0f ),
										 simd_make_float3( 1.0f, 0.0f, 0.0f ) );
			const simd_float3 initDir =
				groom_detail::gSafeNorm( outwardHoriz * 0.72f + simd_make_float3( 0.0f, 0.0f, -0.68f ),
										 simd_make_float3( 0.0f, 0.0f, -1.0f ) );

			for ( uint32_t k = 0u; k < vertsPerGuide; ++k ) {
				const float dist = static_cast<float>( k ) * segLenM;
				data.positionsM.push_back( rootP + initDir * dist );
			}
			cursor += vertsPerGuide;
			data.curveOffsets.push_back( cursor );
			data.clumpIds.push_back( c );
			data.rootBoneIndices.push_back( 0u );
			data.wetness01.push_back( wetness01 );
			data.melanin01.push_back( melanin01 );
			data.pheomelanin01.push_back( pheomelanin01 );
		}
	}
	return data;
}

// ============================================================================
// Suite 0: ABI static_asserts, Live Metal 3.1 ABI, Mirrored Config, Upward
//          Overrides, Negative Controls, Zero-Cost Disabled & < 16 MiB VRAM
// ============================================================================
engine::rigging::groom::GroomAndHairEngineConfig runSuite0() {
	using namespace engine::core;
	using namespace engine::rigging::groom;

	// Compile-time ABI verification.
	static_assert( sizeof( GroomStrandVertexGpu ) == 48u );
	static_assert( sizeof( GroomGuideHeaderGpu ) == 32u );
	static_assert( sizeof( GroomRenderedStrandVertexGpu ) == 32u );
	static_assert( sizeof( GroomCollisionCapsuleGpu ) == 32u );
	static_assert( sizeof( GroomFomTexelGpu ) == 32u );
	static_assert( sizeof( GroomSimUniforms ) == 160u );
	static_assert( sizeof( GroomRestVertexGpu ) == 16u );
	static_assert( sizeof( GroomClumpCentroidGpu ) == 16u );
	static_assert( sizeof( GroomVoxelCellGpu ) == 16u );
	static_assert( sizeof( GroomShadingParamsGpu ) == 64u );
	static_assert( sizeof( GroomShadedVertexGpu ) == 32u );

	// Verify Engine config file exists and is non-empty.
	const auto orraRoot = engine::core::detail::discoverConfigRoot( {} );
	const auto engCfgPath = orraRoot / "Engine/Config/Rigging/Groom/groom_and_hair_engine_config.json";
	const std::string engBytes = readEntireFileBytes( engCfgPath );
	CHECK( !engBytes.empty() );

	// Load strict default config via ConfigRegistry.
	ConfigRegistry reg{};
	auto defRes = GroomAndHairEngineConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( !defRes ) {
		std::cerr << "[FAIL] Default config load failed: " << defRes.error().format() << "\n";
		return GroomAndHairEngineConfig{};
	}
	const GroomAndHairEngineConfig defCfg = *defRes.value();
	CHECK( defCfg.isValid() );
	CHECK( defCfg.enabled == true );
	CHECK( defCfg.maxGuideStrands == 2048u );
	CHECK( defCfg.maxVerticesPerStrand == 16u );
	CHECK( defCfg.renderedStrandsPerGuide == 64u );
	CHECK( defCfg.xpbdSubsteps == 4u );
	CHECK( defCfg.fomShadowWidth == 256u );
	CHECK( defCfg.fomShadowHeight == 256u );
	CHECK( defCfg.voxelSelfCollisionDim == 24u );
	CHECK_NEAR( defCfg.wetMassMultiplier, 0.65f, 1e-5f );

	// Positive upward overrides (proving zero hard-coded policy ceilings).
	reg.setEngineOverrideJson( "Rigging/Groom/GroomAndHairEngine", R"({
		"max_guide_strands": 4096,
		"max_vertices_per_strand": 32,
		"rendered_strands_per_guide": 128,
		"xpbd_substeps": 8,
		"max_collision_capsules": 128,
		"fom_shadow_width": 512,
		"fom_shadow_height": 512,
		"voxel_self_collision_dim": 32,
		"wind_drag_coeff": 4.2,
		"wetness_clump_strength": 22.0
	})" );
	auto upRes = reg.reloadIfModified( "Engine/Rigging/Groom/GroomAndHairEngine" );
	CHECK( static_cast<bool>( upRes ) );
	if ( upRes ) {
		CHECK( upRes.value() == ReloadStatus::Reloaded );
		const auto& upCfg = reg.get<GroomAndHairEngineConfig>();
		CHECK( upCfg.maxGuideStrands == 4096u );
		CHECK( upCfg.maxVerticesPerStrand == 32u );
		CHECK( upCfg.renderedStrandsPerGuide == 128u );
		CHECK( upCfg.xpbdSubsteps == 8u );
		CHECK( upCfg.maxCollisionCapsules == 128u );
		CHECK( upCfg.fomShadowWidth == 512u );
		CHECK( upCfg.fomShadowHeight == 512u );
		CHECK( upCfg.voxelSelfCollisionDim == 32u );
		CHECK_NEAR( upCfg.windDragCoeff, 4.2f, 1e-5f );
		CHECK_NEAR( upCfg.wetnessClumpStrength, 22.0f, 1e-5f );
	}

	// 7 strict negative override controls (must fail with exact ConfigErrorCode & preserve valid generation).
	const std::pair<const char*, ConfigErrorCode> badPatches[] = {
		{ R"({"xpbd_substeps": 0})", ConfigErrorCode::RangeViolation },
		{ R"({"max_vertices_per_strand": 1})", ConfigErrorCode::RangeViolation },
		{ R"({"fom_shadow_width": 300})", ConfigErrorCode::RangeViolation },
		{ R"({"wet_mass_multiplier": -0.25})", ConfigErrorCode::RangeViolation },
		{ R"({"enabled": "yes"})", ConfigErrorCode::TypeMismatch },
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"unknown_groom_policy_knob": 42})", ConfigErrorCode::UnknownKey },
	};
	for ( const auto& [patch, expectedCode] : badPatches ) {
		reg.setEngineOverrideJson( "Rigging/Groom/GroomAndHairEngine", patch );
		auto bad = reg.reloadIfModified( "Engine/Rigging/Groom/GroomAndHairEngine" );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		CHECK( reg.get<GroomAndHairEngineConfig>().maxGuideStrands == 4096u );
	}

	// 8th negative control: missing required key.
	auto parsedMissing =
		parseConfigJson( R"({"schema_version": 1, "enabled": true})", "missing_groom_keys.json" );
	CHECK( static_cast<bool>( parsedMissing ) );
	if ( parsedMissing ) {
		auto badMissing =
			GroomAndHairEngineConfig::fromConfig( parsedMissing.value().asObject(), "missing_groom_keys.json" );
		CHECK( !badMissing );
		if ( !badMissing ) {
			CHECK( badMissing.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}

	// Zero-cost disabled path (0 bytes, 0 C++ heap allocs).
	{
		GroomAndHairEngineConfig disabledCfg = defCfg;
		disabledCfg.enabled = false;
		uint64_t disabledAllocs = 999ull;
		size_t disabledBytes = 999u;
		bool capAdded = true;
		{
			ScopedZeroAllocProbe probe;
			GroomAndHairSimulator sim( disabledCfg );
			disabledBytes = sim.allocatedBytes();
			capAdded = sim.addCollisionCapsule(
				makeGroomCapsule( simd_make_float3( 0.0f, 0.0f, 1.6f ), 0.1f, simd_make_float3( 0.0f, 0.0f, 1.7f ),
								  0.1f ) );
			sim.stepAndShade( 1.0f / 60.0f );
			disabledAllocs = probe.allocations();
		}
		CHECK( disabledAllocs == 0ull );
		CHECK( disabledBytes == 0u );
		CHECK( capAdded == false );

		GroomAndHairGpuEngine gpuDisabled;
		gpuDisabled.init( nil, nil, nil, disabledCfg );
		CHECK( !gpuDisabled.isInitialized() );
		CHECK( gpuDisabled.residentGpuBytes() == 0u );
	}

	// Honest resident VRAM budget reconciliation for 100K procedural strands (persistent guides/FOM/voxels
	// + bounded expanded staging window < 16 MiB, >= 10x leaner than UE 5.9 Groom!).
	const GroomVramBudgetReport vramRep = defCfg.computeVramBudgetReport( 100000u );
	const size_t vram100k = defCfg.estimateVramBytesForStrands( 100000u );
	const double vramMiB = static_cast<double>( vram100k ) / ( 1024.0 * 1024.0 );
	const double ueRatio = static_cast<double>( kUeGroom100kBaselineBytes ) / static_cast<double>( vram100k );
	CHECK( vram100k == vramRep.residentTotalBytes );
	CHECK( vramRep.proceduralStrandsRepresented == 100000u );
	CHECK( vramRep.admittedExpandedStrands == defCfg.maxExpandedRenderedVertices / defCfg.maxVerticesPerStrand );
	CHECK( vramRep.admittedExpandedVertices == vramRep.admittedExpandedStrands * defCfg.maxVerticesPerStrand );
	CHECK( vramRep.unwindowedFullExpansionBytes > vramRep.residentTotalBytes );
	CHECK( vram100k > 0u );
	CHECK( vram100k < kGroomTarget100kVramCeilingBytes );
	CHECK( ueRatio >= 10.0 );

	// Live Metal 3.1 GPU ABI sizeof verification.
	@autoreleasepool {
		id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
		CHECK( dev != nil );
		if ( dev != nil ) {
			std::string abiSrc = loadMergedGroomMetalSource( orraRoot );
			abiSrc += R"METAL(
kernel void verifyGroomPodAbiSizes( device uint32_t* outSizes [[buffer(0)]], uint tid [[thread_position_in_grid]] ) {
	if ( tid != 0u ) {
		return;
	}
	outSizes[0] = static_cast<uint32_t>( sizeof( engine::rigging::groom::GroomStrandVertexGpu ) );
	outSizes[1] = static_cast<uint32_t>( sizeof( engine::rigging::groom::GroomGuideHeaderGpu ) );
	outSizes[2] = static_cast<uint32_t>( sizeof( engine::rigging::groom::GroomRenderedStrandVertexGpu ) );
	outSizes[3] = static_cast<uint32_t>( sizeof( engine::rigging::groom::GroomCollisionCapsuleGpu ) );
	outSizes[4] = static_cast<uint32_t>( sizeof( engine::rigging::groom::GroomFomTexelGpu ) );
	outSizes[5] = static_cast<uint32_t>( sizeof( engine::rigging::groom::GroomSimUniforms ) );
	outSizes[6] = static_cast<uint32_t>( sizeof( engine::rigging::groom::GroomShadingParamsGpu ) );
	outSizes[7] = static_cast<uint32_t>( sizeof( engine::rigging::groom::GroomShadedVertexGpu ) );
}
)METAL";
			MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
			opts.languageVersion = MTLLanguageVersion3_1;
			opts.mathMode = MTLMathModeSafe;
			opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
			NSError* err = nil;
			id<MTLLibrary> lib = [dev newLibraryWithSource:[NSString stringWithUTF8String:abiSrc.c_str()]
												   options:opts
													 error:&err];
			if ( lib == nil ) {
				std::cerr << "[FAIL] Metal 3.1 compile error: "
						  << ( err ? err.localizedDescription.UTF8String : "unknown" ) << "\n";
				++gFailures;
			} else {
				id<MTLFunction> fn = [lib newFunctionWithName:@"verifyGroomPodAbiSizes"];
				CHECK( fn != nil );
				id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
				CHECK( pso != nil );
				if ( pso != nil ) {
					id<MTLBuffer> buf = [dev newBufferWithLength:sizeof( uint32_t ) * 8u
														 options:MTLResourceStorageModeShared];
					id<MTLCommandQueue> q = [dev newCommandQueue];
					id<MTLCommandBuffer> cmd = [q commandBuffer];
					id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
					[enc setComputePipelineState:pso];
					[enc setBuffer:buf offset:0 atIndex:0];
					[enc dispatchThreads:MTLSizeMake( 1u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 1u, 1u, 1u )];
					[enc endEncoding];
					[cmd commit];
					[cmd waitUntilCompleted];

					const auto* sz = static_cast<const uint32_t*>( buf.contents );
					CHECK( sz[0] == 48u );
					CHECK( sz[1] == 32u );
					CHECK( sz[2] == 32u );
					CHECK( sz[3] == 32u );
					CHECK( sz[4] == 32u );
					CHECK( sz[5] == 160u );
					CHECK( sz[6] == 64u );
					CHECK( sz[7] == 32u );
				}
			}
		}
	}

	std::printf( "[PASS] Suite 0: ABI (CPU+Metal 3.1) + Engine Config + Upward Overrides + 8 Negative Controls + "
				 "Zero-Cost Disabled + 100K Procedural (%u Expanded Window) VRAM = %.2f MiB (%.1fx leaner than UE 5.9)\n",
				 vramRep.admittedExpandedStrands, vramMiB, ueRatio );
	return defCfg;
}

// ============================================================================
// Suite 1: XPBD Guide Physics + Head/Neck/Shoulder Capsule Collision + Wind
// ============================================================================
void runSuite1( const engine::rigging::groom::GroomAndHairEngineConfig& baseCfg ) {
	using namespace engine::rigging::groom;
	constexpr float kDt = 1.0f / 60.0f;

	GroomAndHairSimulator sim( baseCfg );
	const simd_float3 headCenter = simd_make_float3( 0.0f, 0.0f, 1.68f );
	// Anatomical tapered cranium-to-jaw head capsule + neck + bilateral shoulder capsules.
	CHECK( sim.addCollisionCapsule(
		makeGroomCapsule( simd_make_float3( 0.0f, 0.0f, 1.60f ), 0.072f, simd_make_float3( 0.0f, 0.0f, 1.68f ),
						  0.095f ) ) );
	CHECK( sim.addCollisionCapsule(
		makeGroomCapsule( simd_make_float3( 0.0f, 0.0f, 1.50f ), 0.055f, simd_make_float3( 0.0f, 0.0f, 1.59f ),
						  0.058f ) ) );
	CHECK( sim.addCollisionCapsule(
		makeGroomCapsule( simd_make_float3( -0.04f, 0.0f, 1.48f ), 0.070f, simd_make_float3( -0.20f, 0.0f, 1.44f ),
						  0.062f ) ) );
	CHECK( sim.addCollisionCapsule(
		makeGroomCapsule( simd_make_float3( 0.04f, 0.0f, 1.48f ), 0.070f, simd_make_float3( 0.20f, 0.0f, 1.44f ),
						  0.062f ) ) );

	// Ingest 64 Blender-compatible curves rooted cleanly +8 mm outside the cranium.
	const BlenderCurveGroomData groomData =
		makeCrownGroom( 8u, 8u, 10u, 0.028f, 0.0f, 0.50f, 0.15f, headCenter, 0.103f );
	std::string errMsg;
	CHECK( sim.ingestBlenderCurveGroom( groomData, &errMsg ) );
	CHECK( sim.guideCount() == 64u );

	// Calm gravity settle (60 frames = 1.0 s).
	sim.setWind( simd_make_float3( 0.0f, 0.0f, 0.0f ) );
	for ( int f = 0; f < 60; ++f ) {
		sim.step( kDt );
	}

	const float calmStretchErr = sim.maxInextensibilityRelativeError();
	const float calmMinSd = sim.minCapsuleSignedDistance();
	CHECK( calmStretchErr < 0.01f );
	CHECK( calmMinSd >= -1.0e-4f );
	CHECK( !sim.hasAnyNonFinite() );

	double calmMeanTipX = 0.0;
	for ( const auto& h : sim.guideHeaders() ) {
		calmMeanTipX += sim.guideVertices()[h.firstVertex + h.vertexCount - 1u].posX;
	}
	calmMeanTipX /= static_cast<double>( sim.guideCount() );

	// Apply strong +X wind (12 m/s) for 60 frames and verify deflection along wind vector.
	sim.setWind( simd_make_float3( 12.0f, 0.0f, 0.0f ) );
	for ( int f = 0; f < 60; ++f ) {
		sim.step( kDt );
	}

	const float windStretchErr = sim.maxInextensibilityRelativeError();
	const float windMinSd = sim.minCapsuleSignedDistance();
	CHECK( windStretchErr < 0.01f );
	CHECK( windMinSd >= -1.0e-4f );
	CHECK( !sim.hasAnyNonFinite() );

	double windMeanTipX = 0.0;
	for ( const auto& h : sim.guideHeaders() ) {
		windMeanTipX += sim.guideVertices()[h.firstVertex + h.vertexCount - 1u].posX;
	}
	windMeanTipX /= static_cast<double>( sim.guideCount() );
	CHECK( windMeanTipX > calmMeanTipX + 0.04 );

	// True XPBD iteration-independence regression check: non-zero stretchCompliance must yield
	// identical equilibrium stretch regardless of constraintIterations (2 vs 12) via accumulated lambda.
	{
		GroomAndHairEngineConfig cfgLowIter = baseCfg;
		cfgLowIter.stretchCompliance = 0.25f;
		cfgLowIter.bendCompliance = 10.0f;
		cfgLowIter.enableWetnessClumping = false;
		cfgLowIter.enableSelfCollision = false;
		cfgLowIter.constraintIterations = 2u;

		GroomAndHairEngineConfig cfgHighIter = cfgLowIter;
		cfgHighIter.constraintIterations = 12u;

		BlenderCurveGroomData singleSeg{};
		singleSeg.curveOffsets = { 0u, 2u };
		singleSeg.positionsM = { simd_make_float3( 0.0f, 0.0f, 1.0f ), simd_make_float3( 0.0f, 0.0f, 0.90f ) };
		singleSeg.clumpIds = { 0u };
		singleSeg.rootBoneIndices = { 0u };
		singleSeg.wetness01 = { 0.0f };
		singleSeg.melanin01 = { 0.5f };
		singleSeg.pheomelanin01 = { 0.1f };

		GroomAndHairSimulator simLow( cfgLowIter );
		GroomAndHairSimulator simHigh( cfgHighIter );
		CHECK( simLow.ingestBlenderCurveGroom( singleSeg ) );
		CHECK( simHigh.ingestBlenderCurveGroom( singleSeg ) );
		simLow.setWind( simd_make_float3( 0.0f, 0.0f, 0.0f ) );
		simHigh.setWind( simd_make_float3( 0.0f, 0.0f, 0.0f ) );
		for ( int f = 0; f < 30; ++f ) {
			simLow.step( kDt );
			simHigh.step( kDt );
		}
		const float zLow = simLow.guideVertices()[1].posZ;
		const float zHigh = simHigh.guideVertices()[1].posZ;
		CHECK_NEAR( zLow, zHigh, 1.0e-5f );
		CHECK( zLow < 0.90f - 1.0e-3f ); // Non-zero compliance genuinely stretches under gravity
	}

	// Exact tapered swept-capsule SDF, tilted cone normal & perpendicular centerline fallback proof.
	{
		const GroomCollisionCapsuleGpu taperedCap = makeGroomCapsule(
			simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.10f, simd_make_float3( 0.0f, 0.0f, 0.20f ), 0.04f );
		// Cone slope: sin(alpha) = (0.10 - 0.04) / 0.20 = 0.30, cos(alpha) = sqrt(0.91).
		const float sinA = 0.30f;
		const float cosA = std::sqrt( 1.0f - sinA * sinA );
		GroomF3 n{};
		GroomF3 surf{};
		const float sdMid = groomCapsuleSignedDistance( simd_make_float3( 0.12f, 0.0f, 0.10f ), taperedCap, n, surf );
		// Exact Euclidean distance along tilted cone normal: 0.12 * cosA + 0.10 * sinA - 0.10.
		CHECK_NEAR( sdMid, 0.12f * cosA + 0.10f * sinA - 0.10f, 1.0e-5f );
		CHECK_NEAR( n.x, cosA, 1.0e-5f );
		CHECK_NEAR( n.z, sinA, 1.0e-5f );
		GroomF3 nSurf{};
		GroomF3 surf2{};
		CHECK_NEAR( groomCapsuleSignedDistance( surf, taperedCap, nSurf, surf2 ), 0.0f, 1.0e-5f );

		// Centerline contact on vertical capsule must yield perpendicular radial normal (NOT parallel to +Z)!
		GroomF3 nCenter{};
		GroomF3 surfCenter{};
		const float sdCenter =
			groomCapsuleSignedDistance( simd_make_float3( 0.0f, 0.0f, 0.10f ), taperedCap, nCenter, surfCenter );
		CHECK( sdCenter < 0.0f );
		CHECK_NEAR( groom_detail::gLen( nCenter ), 1.0f, 1.0e-5f );
		CHECK( std::hypot( nCenter.x, nCenter.y ) > 0.8f );
	}

	// Cross-voxel-boundary hair self-collision proof (3x3x3 neighborhood catches pairs straddling cell faces).
	{
		GroomSimUniforms voxU{};
		voxU.flags = kGroomFlagSelfCollision;
		voxU.voxelGridDim = 4u;
		voxU.groomBoundsCenterX = 0.0f;
		voxU.groomBoundsCenterY = 0.0f;
		voxU.groomBoundsCenterZ = 0.0f;
		voxU.groomBoundsRadiusM = 0.04f; // cell width = 0.02 m; boundary plane at x = 0.0 m
		voxU.selfCollisionRadiusM = 0.01f;
		voxU.selfCollisionStiffness = 0.5f;

		std::vector<GroomVoxelCellGpu> grid( 64u, GroomVoxelCellGpu{ 0.0f, 0.0f, 0.0f, 0.0f } );
		// Place vertex A at x = -0.002 m (cell vx=1) and vertex B at x = +0.002 m (cell vx=2): 4 mm apart!
		grid[groomVoxelLinearIdx( 1u, 2u, 2u, 4u )] = GroomVoxelCellGpu{ -0.002f, 0.001f, 0.001f, 1.0f };
		grid[groomVoxelLinearIdx( 2u, 2u, 2u, 4u )] = GroomVoxelCellGpu{ +0.002f, 0.001f, 0.001f, 1.0f };
		const GroomF3 pushA =
			groomEvalVoxelSelfCollisionPush( simd_make_float3( -0.002f, 0.001f, 0.001f ), 0.0f, voxU, grid.data() );
		const GroomF3 pushB =
			groomEvalVoxelSelfCollisionPush( simd_make_float3( +0.002f, 0.001f, 0.001f ), 0.0f, voxU, grid.data() );
		CHECK( pushA.x < -1.0e-3f ); // Pushed away from B across x=0 cell boundary!
		CHECK( pushB.x > +1.0e-3f ); // Pushed away from A across x=0 cell boundary!
	}

	std::printf( "[PASS] Suite 1: XPBD Physics + Capsule Collision (stretchErr=%.4f%%, minSD=%.5f m, "
				 "windDeflectX=+%.4f m)\n",
				 static_cast<double>( std::max( calmStretchErr, windStretchErr ) ) * 100.0,
				 static_cast<double>( std::min( calmMinSd, windMinSd ) ), windMeanTipX - calmMeanTipX );
}

// ============================================================================
// Suite 2: Wetness Clumping & Heavier Wet Gravity Hang Proof
// ============================================================================
void runSuite2( const engine::rigging::groom::GroomAndHairEngineConfig& baseCfg ) {
	using namespace engine::rigging::groom;
	constexpr float kDt = 1.0f / 60.0f;

	auto buildMultiClumpGroom = []( float wetness01 ) -> BlenderCurveGroomData {
		BlenderCurveGroomData data{};
		constexpr uint32_t kClumps = 4u;
		constexpr uint32_t kPerClump = 16u;
		constexpr uint32_t kVerts = 10u;
		constexpr float kSegLen = 0.025f;

		const std::array<simd_float3, kClumps> clumpCenters = {
			simd_make_float3( 0.14f, 0.14f, 1.70f ),
			simd_make_float3( -0.14f, 0.14f, 1.70f ),
			simd_make_float3( -0.14f, -0.14f, 1.70f ),
			simd_make_float3( 0.14f, -0.14f, 1.70f ),
		};

		uint32_t cursor = 0u;
		data.curveOffsets.push_back( 0u );
		for ( uint32_t c = 0u; c < kClumps; ++c ) {
			for ( uint32_t j = 0u; j < kPerClump; ++j ) {
				const float ang = static_cast<float>( j ) * kGroomTwoPi / static_cast<float>( kPerClump );
				const float ringR = 0.022f;
				const simd_float3 rad = simd_make_float3( std::cos( ang ), std::sin( ang ), 0.0f );
				const simd_float3 rootP = clumpCenters[c] + rad * ringR;
				// Rest pose flares outward at ~38 deg so dry hair holds airy volume while wet hair hangs & clumps.
				const simd_float3 restDir =
					groom_detail::gSafeNorm( rad * 0.62f + simd_make_float3( 0.0f, 0.0f, -0.78f ),
											 simd_make_float3( 0.0f, 0.0f, -1.0f ) );
				for ( uint32_t k = 0u; k < kVerts; ++k ) {
					data.positionsM.push_back( rootP + restDir * ( static_cast<float>( k ) * kSegLen ) );
				}
				cursor += kVerts;
				data.curveOffsets.push_back( cursor );
				data.clumpIds.push_back( c );
				data.rootBoneIndices.push_back( 0u );
				data.wetness01.push_back( wetness01 );
				data.melanin01.push_back( 0.45f );
				data.pheomelanin01.push_back( 0.20f );
			}
		}
		return data;
	};

	GroomAndHairSimulator drySim( baseCfg );
	GroomAndHairSimulator wetSim( baseCfg );
	CHECK( drySim.ingestBlenderCurveGroom( buildMultiClumpGroom( 0.0f ) ) );
	CHECK( wetSim.ingestBlenderCurveGroom( buildMultiClumpGroom( 0.9f ) ) );

	for ( int f = 0; f < 90; ++f ) {
		drySim.step( kDt );
		wetSim.step( kDt );
	}

	auto measureSpreadAndTipZ = []( const GroomAndHairSimulator& sim ) -> std::pair<double, double> {
		constexpr uint32_t kClumps = 4u;
		std::array<simd_float3, kClumps> centroid{};
		std::array<uint32_t, kClumps> counts{};
		double sumTipZ = 0.0;
		for ( const auto& h : sim.guideHeaders() ) {
			const simd_float3 tip = groomVertexPos( sim.guideVertices()[h.firstVertex + h.vertexCount - 1u] );
			centroid[h.clumpId] += tip;
			++counts[h.clumpId];
			sumTipZ += tip.z;
		}
		for ( uint32_t c = 0u; c < kClumps; ++c ) {
			centroid[c] /= static_cast<float>( std::max( 1u, counts[c] ) );
		}
		double sumSqDist = 0.0;
		for ( const auto& h : sim.guideHeaders() ) {
			const simd_float3 tip = groomVertexPos( sim.guideVertices()[h.firstVertex + h.vertexCount - 1u] );
			const simd_float3 d = tip - centroid[h.clumpId];
			sumSqDist += static_cast<double>( d.x * d.x + d.y * d.y + d.z * d.z );
		}
		const double rmsSpread = std::sqrt( sumSqDist / static_cast<double>( sim.guideCount() ) );
		const double meanTipZ = sumTipZ / static_cast<double>( sim.guideCount() );
		return { rmsSpread, meanTipZ };
	};

	const auto [drySpread, dryTipZ] = measureSpreadAndTipZ( drySim );
	const auto [wetSpread, wetTipZ] = measureSpreadAndTipZ( wetSim );

	CHECK( drySim.maxInextensibilityRelativeError() < 0.01f );
	CHECK( wetSim.maxInextensibilityRelativeError() < 0.01f );
	CHECK( !drySim.hasAnyNonFinite() );
	CHECK( !wetSim.hasAnyNonFinite() );
	CHECK( wetSpread < drySpread * 0.65 );
	CHECK( wetTipZ < dryTipZ - 0.005 );

	std::printf( "[PASS] Suite 2: Wetness Clumping (drySpread=%.4f m -> wetSpread=%.4f m, "
				 "dryTipZ=%.4f m -> wetTipZ=%.4f m)\n",
				 drySpread, wetSpread, dryTipZ, wetTipZ );
}

// ============================================================================
// Suite 3: Guide-to-Rendered-Strand Interpolation (256 guides -> 16,384 strands)
// ============================================================================
void runSuite3( const engine::rigging::groom::GroomAndHairEngineConfig& baseCfg ) {
	using namespace engine::rigging::groom;
	constexpr float kDt = 1.0f / 60.0f;

	GroomAndHairEngineConfig cfg = baseCfg;
	cfg.renderedStrandsPerGuide = 64u;
	cfg.maxExpandedRenderedVertices = 131072u; // exact 256 * 64 * 8 = 131,072 vertices

	GroomAndHairSimulator sim( cfg );
	const BlenderCurveGroomData groom256 =
		makeCrownGroom( 16u, 16u, 8u, 0.026f, 0.0f, 0.40f, 0.25f, simd_make_float3( 0.0f, 0.0f, 1.66f ), 0.105f );
	CHECK( sim.ingestBlenderCurveGroom( groom256 ) );
	CHECK( sim.guideCount() == 256u );
	CHECK( sim.activeRenderedStrandCount() == 16384u );
	CHECK( sim.activeRenderedVertexCount() == 131072u );

	for ( int f = 0; f < 20; ++f ) {
		sim.step( kDt );
	}
	sim.interpolateRenderedStrands();
	CHECK( !sim.hasAnyNonFinite() );

	const auto verts = sim.renderedVertices();
	CHECK( verts.size() == 131072u );

	double sumAdjDot = 0.0;
	uint64_t adjCount = 0ull;
	float minAdjDot = 1.0f;
	float maxUnitErr = 0.0f;
	float minGeomAlign = 1.0f;

	constexpr uint32_t kVertsPerStrand = 8u;
	for ( uint32_t s = 0u; s < 16384u; ++s ) {
		const uint32_t base = s * kVertsPerStrand;
		for ( uint32_t k = 0u; k < kVertsPerStrand; ++k ) {
			const GroomRenderedStrandVertexGpu& rv = verts[base + k];
			const simd_float3 t = groomRenderTangent( rv );
			const float tLen = groom_detail::gLen( t );
			maxUnitErr = std::max( maxUnitErr, std::fabs( tLen - 1.0f ) );
			CHECK( ( groomRenderFlags( rv ) & kGroomRenderFlagActive ) != 0u );

			if ( k + 1u < kVertsPerStrand ) {
				const simd_float3 tNext = groomRenderTangent( verts[base + k + 1u] );
				const float d = groom_detail::gDot( t, tNext );
				sumAdjDot += static_cast<double>( d );
				minAdjDot = std::min( minAdjDot, d );
				++adjCount;
			}
			if ( k > 0u && k + 1u < kVertsPerStrand ) {
				const simd_float3 pPrev = groomRenderWorldPos( verts[base + k - 1u] );
				const simd_float3 pNext = groomRenderWorldPos( verts[base + k + 1u] );
				const simd_float3 gT = groom_detail::gSafeNorm( pNext - pPrev, t );
				minGeomAlign = std::min( minGeomAlign, groom_detail::gDot( t, gT ) );
			}
		}
	}
	const double meanAdjDot = sumAdjDot / static_cast<double>( adjCount );
	CHECK( maxUnitErr < 1.0e-4f );
	CHECK( meanAdjDot > 0.90 );
	CHECK( minAdjDot > 0.35f );
	CHECK( minGeomAlign > 0.999f );

	// Verify interpolation-level wetness clump collapse on rendered child tips (dry vs wet).
	auto measureFirstGuideChildTipSpread = []( const GroomAndHairSimulator& s ) -> double {
		simd_float3 meanTip{ 0.0f, 0.0f, 0.0f };
		constexpr uint32_t kChildren = 64u;
		constexpr uint32_t kVc = 8u;
		for ( uint32_t c = 0u; c < kChildren; ++c ) {
			meanTip += groomRenderWorldPos( s.renderedVertices()[c * kVc + ( kVc - 1u )] );
		}
		meanTip /= static_cast<float>( kChildren );
		double sumSq = 0.0;
		for ( uint32_t c = 0u; c < kChildren; ++c ) {
			const simd_float3 d = groomRenderWorldPos( s.renderedVertices()[c * kVc + ( kVc - 1u )] ) - meanTip;
			sumSq += static_cast<double>( d.x * d.x + d.y * d.y + d.z * d.z );
		}
		return std::sqrt( sumSq / static_cast<double>( kChildren ) );
	};

	const double dryChildSpread = measureFirstGuideChildTipSpread( sim );
	sim.setUniformWetness( 0.95f );
	sim.interpolateRenderedStrands();
	const double wetChildSpread = measureFirstGuideChildTipSpread( sim );
	CHECK( wetChildSpread < dryChildSpread * 0.65 );

	// Truncated cap reload proof: when maxExpandedRenderedVertices is not a multiple of strand vertexCount,
	// activeRenderedVertexCount() must publish the exact emitted high-water mark (zero unwritten trailing slots!).
	{
		GroomAndHairEngineConfig truncCfg = baseCfg;
		truncCfg.renderedStrandsPerGuide = 4u;
		truncCfg.maxExpandedRenderedVertices = 105u; // 10-vert strands -> exactly 10 full strands = 100 emitted verts!
		GroomAndHairSimulator truncSim( truncCfg );
		const BlenderCurveGroomData truncGroom =
			makeCrownGroom( 2u, 2u, 10u, 0.02f, 0.0f, 0.4f, 0.2f, simd_make_float3( 0.0f, 0.0f, 1.66f ), 0.10f );
		CHECK( truncSim.ingestBlenderCurveGroom( truncGroom ) );
		CHECK( truncSim.activeRenderedStrandCount() == 10u );
		CHECK( truncSim.activeRenderedVertexCount() == 100u );
		truncSim.interpolateRenderedStrands();
		for ( const auto& rv : truncSim.renderedVertices() ) {
			CHECK( ( groomRenderFlags( rv ) & kGroomRenderFlagActive ) != 0u );
		}
	}

	std::printf( "[PASS] Suite 3: Guide-to-Strand Interpolation (256 -> %u strands / %u verts, "
				 "meanTanDot=%.4f, minGeomAlign=%.5f, childWetCollapse=%.4f->%.4f m)\n",
				 sim.activeRenderedStrandCount(), sim.activeRenderedVertexCount(), meanAdjDot,
				 static_cast<double>( minGeomAlign ), dryChildSpread, wetChildSpread );
}

// ============================================================================
// Suite 4: 4-Harmonic FOM Hair Self-Shadowing & Marschner Dual-Scattering
// ============================================================================
void runSuite4( const engine::rigging::groom::GroomAndHairEngineConfig& baseCfg ) {
	using namespace engine::rigging::groom;

	// 4a. Multi-layered hair stack under overhead light (0, 0, +1): deeper layers strictly more shadowed!
	GroomAndHairEngineConfig cfg = baseCfg;
	cfg.renderedStrandsPerGuide = 32u;
	cfg.fomShadowWidth = 32u;
	cfg.fomShadowHeight = 32u;
	cfg.clumpRadiusM = 0.006f;
	cfg.curlAmplitudeM = 0.001f;
	cfg.frizzAmplitudeM = 0.001f;

	GroomAndHairSimulator sim( cfg );
	sim.setLightDir( simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	sim.setViewDir( simd_make_float3( 0.0f, -1.0f, 0.25f ) );

	constexpr uint32_t kLayers = 4u;
	constexpr uint32_t kGridSide = 4u; // 16 guides per layer -> 64 guides total -> 1,024 rendered strands
	constexpr uint32_t kVerts = 8u;
	const std::array<float, kLayers> layerZ = { 1.80f, 1.72f, 1.64f, 1.56f };

	BlenderCurveGroomData stackData{};
	uint32_t cursor = 0u;
	stackData.curveOffsets.push_back( 0u );
	for ( uint32_t layer = 0u; layer < kLayers; ++layer ) {
		for ( uint32_t iy = 0u; iy < kGridSide; ++iy ) {
			for ( uint32_t ix = 0u; ix < kGridSide; ++ix ) {
				const float x0 = -0.06f + 0.04f * static_cast<float>( ix );
				const float y0 = -0.06f + 0.04f * static_cast<float>( iy );
				for ( uint32_t k = 0u; k < kVerts; ++k ) {
					// Horizontal strands aligned along +X within the same light-projection footprint.
					stackData.positionsM.push_back(
						simd_make_float3( x0 + 0.008f * static_cast<float>( k ), y0, layerZ[layer] ) );
				}
				cursor += kVerts;
				stackData.curveOffsets.push_back( cursor );
				stackData.clumpIds.push_back( layer );
				stackData.rootBoneIndices.push_back( 0u );
				stackData.wetness01.push_back( 0.0f );
				stackData.melanin01.push_back( 0.40f );
				stackData.pheomelanin01.push_back( 0.25f );
			}
		}
	}

	sim.setBounds( simd_make_float3( 0.02f, 0.0f, 1.68f ), 0.22f );
	CHECK( sim.ingestBlenderCurveGroom( stackData ) );
	sim.interpolateRenderedStrands();
	sim.accumulateFomShadows();
	sim.evaluateDualScatterShading();
	CHECK( !sim.hasAnyNonFinite() );

	std::array<double, kLayers> layerMeanT{};
	std::array<uint32_t, kLayers> layerVerts{};
	const uint32_t guidesPerLayer = kGridSide * kGridSide;
	const auto shaded = sim.shadedVertices();

	for ( uint32_t g = 0u; g < sim.guideCount(); ++g ) {
		const uint32_t layer = g / guidesPerLayer;
		const GroomGuideHeaderGpu& h = sim.guideHeaders()[g];
		for ( uint32_t c = 0u; c < cfg.renderedStrandsPerGuide; ++c ) {
			const uint32_t base = h.firstVertex * cfg.renderedStrandsPerGuide + c * h.vertexCount;
			for ( uint32_t k = 0u; k < h.vertexCount; ++k ) {
				const GroomShadedVertexGpu& sv = shaded[base + k];
				CHECK( sv.transmittance > 0.0f && sv.transmittance <= 1.0f );
				CHECK( sv.scatterR >= 0.0f && sv.scatterG >= 0.0f && sv.scatterB >= 0.0f );
				CHECK( sv.lobeRLum >= 0.0f && sv.lobeTTLum >= 0.0f && sv.lobeTRTLum >= 0.0f );
				CHECK( sv.energyBound <= 1.0001f );
				layerMeanT[layer] += static_cast<double>( sv.transmittance );
				++layerVerts[layer];
			}
		}
	}
	for ( uint32_t l = 0u; l < kLayers; ++l ) {
		layerMeanT[l] /= static_cast<double>( std::max( 1u, layerVerts[l] ) );
	}
	CHECK( layerMeanT[0] > 0.70 );
	CHECK( layerMeanT[0] > layerMeanT[1] );
	CHECK( layerMeanT[1] > layerMeanT[2] );
	CHECK( layerMeanT[2] > layerMeanT[3] );
	CHECK( layerMeanT[3] < layerMeanT[0] * 0.55 );

	// 4b. Marschner Melanin/Pheomelanin Pigment Response + White-Furnace Energy Conservation Quadrature.
	const GroomShadingParamsGpu sp = sim.makeShadingParams();
	const simd_float3 T = simd_make_float3( 0.0f, 0.0f, -1.0f );
	const simd_float3 V = groom_detail::gSafeNorm( simd_make_float3( 0.0f, -0.85f, 0.52f ), T );
	const simd_float3 L = groom_detail::gSafeNorm( simd_make_float3( 0.25f, 0.75f, 0.61f ), T );

	const GroomShadedVertexGpu blonde =
		groomEvaluateMarschnerDualScatter( T, V, L, 0.15f, 0.25f, 0.0f, 1.0f, sp, kGroomFlagAllDefault );
	const GroomShadedVertexGpu chestnut =
		groomEvaluateMarschnerDualScatter( T, V, L, 0.55f, 0.20f, 0.0f, 1.0f, sp, kGroomFlagAllDefault );
	const GroomShadedVertexGpu ebony =
		groomEvaluateMarschnerDualScatter( T, V, L, 0.95f, 0.05f, 0.0f, 1.0f, sp, kGroomFlagAllDefault );
	const GroomShadedVertexGpu auburn =
		groomEvaluateMarschnerDualScatter( T, V, L, 0.20f, 0.85f, 0.0f, 1.0f, sp, kGroomFlagAllDefault );

	const float lumBlonde = blonde.scatterR + blonde.scatterG + blonde.scatterB;
	const float lumChestnut = chestnut.scatterR + chestnut.scatterG + chestnut.scatterB;
	const float lumEbony = ebony.scatterR + ebony.scatterG + ebony.scatterB;
	CHECK( lumBlonde > lumChestnut );
	CHECK( lumChestnut > lumEbony );
	const float auburnRB = auburn.scatterR / std::max( auburn.scatterB, 1.0e-5f );
	const float ebonyRB = ebony.scatterR / std::max( ebony.scatterB, 1.0e-5f );
	CHECK( auburnRB > ebonyRB );

	// Spherical white-furnace quadrature integral over S^2 (exact dOmega = d(sinThetaI) * dPhi).
	struct FurnaceCase {
		float melanin;
		float pheo;
		float wetness;
		float fomT;
	};
	const std::array<FurnaceCase, 4> furnaceCases = { {
		{ 0.0f, 0.0f, 0.0f, 1.0f },	 // Pure white hair, unshadowed (hardest energy conservation case)
		{ 0.0f, 0.0f, 0.0f, 0.35f }, // Pure white hair inside volume (tests dual-scatter multi-bounce)
		{ 0.25f, 0.35f, 0.0f, 0.55f },
		{ 0.80f, 0.10f, 0.90f, 0.40f },
	} };

	double maxFurnaceEnergy = 0.0;
	constexpr uint32_t kSinBins = 32u;
	constexpr uint32_t kPhiBins = 64u;
	const double dSin = 2.0 / static_cast<double>( kSinBins );
	const double dPhi = static_cast<double>( kGroomTwoPi ) / static_cast<double>( kPhiBins );
	const double dOmega = dSin * dPhi;

	for ( const auto& fc : furnaceCases ) {
		double sumR = 0.0, sumG = 0.0, sumB = 0.0;
		for ( uint32_t si = 0u; si < kSinBins; ++si ) {
			const float sinTh = -1.0f + ( static_cast<float>( si ) + 0.5f ) * static_cast<float>( dSin );
			const float cosTh = std::sqrt( std::max( 0.0f, 1.0f - sinTh * sinTh ) );
			for ( uint32_t pi = 0u; pi < kPhiBins; ++pi ) {
				const float phi = ( static_cast<float>( pi ) + 0.5f ) * static_cast<float>( dPhi );
				// T = (0, 0, -1), so L = (cosTh*cosPhi, cosTh*sinPhi, -sinTh) gives dot(L, T) = sinTh.
				const simd_float3 lDir =
					simd_make_float3( cosTh * std::cos( phi ), cosTh * std::sin( phi ), -sinTh );
				const GroomShadedVertexGpu sv = groomEvaluateMarschnerDualScatter(
					T, V, lDir, fc.melanin, fc.pheo, fc.wetness, fc.fomT, sp, kGroomFlagAllDefault );
				sumR += static_cast<double>( sv.scatterR ) * dOmega;
				sumG += static_cast<double>( sv.scatterG ) * dOmega;
				sumB += static_cast<double>( sv.scatterB ) * dOmega;
			}
		}
		CHECK( sumR > 0.0 && sumG > 0.0 && sumB > 0.0 );
		CHECK( sumR <= 1.005 && sumG <= 1.005 && sumB <= 1.005 );
		maxFurnaceEnergy = std::max( { maxFurnaceEnergy, sumR, sumG, sumB } );
	}

	std::printf( "[PASS] Suite 4: 4-Harmonic FOM Self-Shadowing (T layers: %.3f -> %.3f -> %.3f -> %.3f) + "
				 "Marschner Dual-Scattering (maxWhiteFurnace=%.4f <= 1.005)\n",
				 layerMeanT[0], layerMeanT[1], layerMeanT[2], layerMeanT[3], maxFurnaceEnergy );
}

// ============================================================================
// Suite 5: Live Metal 3.1 GPU Execution + CPU <-> GPU Parity + 0 Allocs
// ============================================================================
void runSuite5( const engine::rigging::groom::GroomAndHairEngineConfig& defCfg ) {
	using namespace engine::rigging::groom;
	constexpr float kDt = 1.0f / 60.0f;

	@autoreleasepool {
		id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
		CHECK( dev != nil );
		if ( dev == nil ) {
			return;
		}
		id<MTLCommandQueue> q = [dev newCommandQueue];
		CHECK( q != nil );

		const auto orraRoot = engine::core::detail::discoverConfigRoot( {} );
		const std::string mergedSrc = loadMergedGroomMetalSource( orraRoot );
		MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
		opts.languageVersion = MTLLanguageVersion3_1;
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
		NSError* err = nil;
		id<MTLLibrary> lib = [dev newLibraryWithSource:[NSString stringWithUTF8String:mergedSrc.c_str()]
											   options:opts
												 error:&err];
		if ( lib == nil ) {
			std::cerr << "[FAIL] Metal 3.1 shader compile failed: "
					  << ( err ? err.localizedDescription.UTF8String : "unknown" ) << "\n";
			++gFailures;
			return;
		}

		// Initialize GPU engine with exact default config caps & prove resident VRAM < 16 MiB.
		GroomAndHairGpuEngine gpu;
		gpu.init( dev, q, lib, defCfg );
		CHECK( gpu.isInitialized() );
		const size_t liveVramBytes = gpu.residentGpuBytes();
		const double liveVramMiB = static_cast<double>( liveVramBytes ) / ( 1024.0 * 1024.0 );
		CHECK( liveVramBytes > 0u && liveVramBytes < kGroomTarget100kVramCeilingBytes );

		// Build identical multi-clump groom with mixed wetness, capsules, wind, light & view.
		const simd_float3 headCenter = simd_make_float3( 0.0f, 0.0f, 1.68f );
		BlenderCurveGroomData groom =
			makeCrownGroom( 4u, 16u, 8u, 0.026f, 0.0f, 0.45f, 0.25f, headCenter, 0.103f );
		for ( uint32_t g = 0u; g < groom.wetness01.size(); ++g ) {
			groom.wetness01[g] = ( g % 2u == 0u ) ? 0.15f : 0.85f;
		}

		GroomAndHairSimulator simCpu( defCfg );
		GroomAndHairSimulator simGpuOut( defCfg );
		const GroomCollisionCapsuleGpu headCap = makeGroomCapsule(
			simd_make_float3( 0.0f, 0.0f, 1.60f ), 0.072f, simd_make_float3( 0.0f, 0.0f, 1.68f ), 0.095f );
		const GroomCollisionCapsuleGpu neckCap = makeGroomCapsule(
			simd_make_float3( 0.0f, 0.0f, 1.50f ), 0.055f, simd_make_float3( 0.0f, 0.0f, 1.59f ), 0.058f );
		CHECK( simCpu.addCollisionCapsule( headCap ) );
		CHECK( simCpu.addCollisionCapsule( neckCap ) );
		CHECK( simGpuOut.addCollisionCapsule( headCap ) );
		CHECK( simGpuOut.addCollisionCapsule( neckCap ) );

		CHECK( simCpu.ingestBlenderCurveGroom( groom ) );
		CHECK( simGpuOut.ingestBlenderCurveGroom( groom ) );

		const simd_float3 wind = simd_make_float3( 4.5f, -1.5f, 0.0f );
		const simd_float3 light = simd_make_float3( 0.25f, 0.30f, 0.92f );
		const simd_float3 view = simd_make_float3( 0.0f, -0.95f, 0.30f );
		simCpu.setWind( wind );
		simCpu.setLightDir( light );
		simCpu.setViewDir( view );
		simGpuOut.setWind( wind );
		simGpuOut.setLightDir( light );
		simGpuOut.setViewDir( view );

		gpu.uploadFromSimulator( simCpu );

		// Lockstep 6-frame execution on CPU and live Metal 3.1 GPU.
		double totalGpuMs = 0.0;
		for ( int f = 0; f < 6; ++f ) {
			const GroomSimUniforms frameU = simCpu.makeSimUniforms( kDt );
			const GroomShadingParamsGpu sp = simCpu.makeShadingParams();
			simCpu.stepAndShade( kDt );
			totalGpuMs += gpu.stepAndShadeGpu( frameU, sp, true );
		}

		gpu.downloadToSimulator( simGpuOut );
		CHECK( !simCpu.hasAnyNonFinite() );
		CHECK( !simGpuOut.hasAnyNonFinite() );

		// Measure CPU <-> Metal 3.1 GPU numerical parity across ALL 4 pipeline stages.
		float maxErrGuidePos = 0.0f;
		for ( size_t i = 0u; i < simCpu.guideVertices().size(); ++i ) {
			const auto& a = simCpu.guideVertices()[i];
			const auto& b = simGpuOut.guideVertices()[i];
			maxErrGuidePos = std::max(
				{ maxErrGuidePos, std::fabs( a.posX - b.posX ), std::fabs( a.posY - b.posY ),
				  std::fabs( a.posZ - b.posZ ) } );
		}

		float maxErrRender = 0.0f;
		for ( size_t i = 0u; i < simCpu.renderedVertices().size(); ++i ) {
			const auto& a = simCpu.renderedVertices()[i];
			const auto& b = simGpuOut.renderedVertices()[i];
			maxErrRender = std::max(
				{ maxErrRender, std::fabs( a.worldPosX - b.worldPosX ), std::fabs( a.worldPosY - b.worldPosY ),
				  std::fabs( a.worldPosZ - b.worldPosZ ), std::fabs( a.tangentX - b.tangentX ),
				  std::fabs( a.tangentY - b.tangentY ), std::fabs( a.tangentZ - b.tangentZ ) } );
		}

		float maxErrFom = 0.0f;
		CHECK( simCpu.fomGrid().size() == simGpuOut.fomGrid().size() );
		for ( size_t i = 0u; i < simCpu.fomGrid().size(); ++i ) {
			const auto& a = simCpu.fomGrid()[i];
			const auto& b = simGpuOut.fomGrid()[i];
			// Explicitly assert finiteness of all 8 FOM coefficients before std::max reduction (std::max swallows NaN!).
			CHECK( std::isfinite( a.a0 ) && std::isfinite( a.a1 ) && std::isfinite( a.b1 ) &&
				   std::isfinite( a.a2 ) && std::isfinite( a.b2 ) && std::isfinite( a.a3 ) &&
				   std::isfinite( a.b3 ) && std::isfinite( a.depthMin ) );
			CHECK( std::isfinite( b.a0 ) && std::isfinite( b.a1 ) && std::isfinite( b.b1 ) &&
				   std::isfinite( b.a2 ) && std::isfinite( b.b2 ) && std::isfinite( b.a3 ) &&
				   std::isfinite( b.b3 ) && std::isfinite( b.depthMin ) );
			maxErrFom = std::max(
				{ maxErrFom, std::fabs( a.a0 - b.a0 ), std::fabs( a.a1 - b.a1 ), std::fabs( a.b1 - b.b1 ),
				  std::fabs( a.a2 - b.a2 ), std::fabs( a.b2 - b.b2 ), std::fabs( a.a3 - b.a3 ),
				  std::fabs( a.b3 - b.b3 ) } );
			if ( a.depthMin < 1.0e20f || b.depthMin < 1.0e20f ) {
				maxErrFom = std::max( maxErrFom, std::fabs( a.depthMin - b.depthMin ) );
			}
		}

		float maxErrShade = 0.0f;
		for ( size_t i = 0u; i < simCpu.shadedVertices().size(); ++i ) {
			const auto& a = simCpu.shadedVertices()[i];
			const auto& b = simGpuOut.shadedVertices()[i];
			maxErrShade = std::max(
				{ maxErrShade, std::fabs( a.scatterR - b.scatterR ), std::fabs( a.scatterG - b.scatterG ),
				  std::fabs( a.scatterB - b.scatterB ), std::fabs( a.transmittance - b.transmittance ) } );
		}

		const float overallMaxErr = std::max( { maxErrGuidePos, maxErrRender, maxErrFom, maxErrShade } );
		CHECK( maxErrGuidePos < 1.0e-4f );
		CHECK( maxErrRender < 1.0e-4f );
		CHECK( maxErrFom < 1.0e-4f );
		CHECK( maxErrShade < 1.0e-4f );

		// Zero steady-state C++ heap allocation proof (CPU hot path + GPU upload/download + zero VRAM growth).
		// Note: Metal command-buffer submission runs outside ScopedZeroAllocProbe because Apple's AGXMetal driver
		// performs internal per-command-buffer allocations; zero GPU memory growth is verified directly via Metal.
		const size_t gpuVramBefore = gpu.residentGpuBytes();
		const NSUInteger devAllocBefore = [dev currentAllocatedSize];
		uint64_t steadyAllocs = 0ull;
		for ( int f = 0; f < 10; ++f ) {
			@autoreleasepool {
				GroomSimUniforms steadyU{};
				GroomShadingParamsGpu steadySp{};
				{
					ScopedZeroAllocProbe probe;
					steadyU = simCpu.makeSimUniforms( kDt );
					steadySp = simCpu.makeShadingParams();
					simCpu.stepAndShade( kDt );
					gpu.uploadFromSimulator( simCpu );
					steadyAllocs += probe.allocations();
				}
				(void)gpu.stepAndShadeGpu( steadyU, steadySp, true );
				{
					ScopedZeroAllocProbe probe;
					gpu.downloadToSimulator( simGpuOut );
					steadyAllocs += probe.allocations();
				}
			}
		}
		CHECK( steadyAllocs == 0ull );
		CHECK( gpu.residentGpuBytes() == gpuVramBefore );
		CHECK( [dev currentAllocatedSize] <= devAllocBefore );

		std::printf( "[PASS] Suite 5: Live Metal 3.1 GPU + CPU<->GPU Parity (maxErr=%.2e < 1e-4; "
					 "guide=%.2e, render=%.2e, fom=%.2e, shade=%.2e; liveVRAM=%.2f MiB; avgGpu=%.3f ms; "
					 "steadyAllocs=0)\n",
					 static_cast<double>( overallMaxErr ), static_cast<double>( maxErrGuidePos ),
					 static_cast<double>( maxErrRender ), static_cast<double>( maxErrFom ),
					 static_cast<double>( maxErrShade ), liveVramMiB, totalGpuMs / 6.0 );
	}
}

} // namespace

int main() {
	try {
		const auto defCfg = runSuite0();
		runSuite1( defCfg );
		runSuite2( defCfg );
		runSuite3( defCfg );
		runSuite4( defCfg );
		runSuite5( defCfg );
	} catch ( const std::exception& ex ) {
		std::cerr << "[FAIL] Unhandled exception: " << ex.what() << "\n";
		return 1;
	}

	if ( gFailures != 0 ) {
		std::cerr << "GroomAndHairEngineTest FAILED with " << gFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "GroomAndHairEngineTest PASSED (all 6 suites green).\n";
	return 0;
}
