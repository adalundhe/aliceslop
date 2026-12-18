// ============================================================================
// Live Apple Silicon M5 Max Metal 3.1 + C++20 Verification Suite for
// OrraShader Wave 4D: TbdrWaveCompactionSerAndCrossPhysicsOptics
//
// Files Verified:
//   - OrraMetal/Engine/Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.h
//   - OrraMetal/Engine/Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.hpp
//   - OrraMetal/Engine/Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.metal
//   - OrraMetal/Engine/Config/Shaders/Frontier/tbdr_wave_compaction_ser_and_cross_physics_optics_config.json
//
// Suites:
//   0. ABI static_asserts, <= 32 KiB On-Chip TBDR Imageblock SRAM Proof,
//      Strict Mirrored JSON Config + 6 Negative Controls + Disabled 0-Byte Path +
//      Strict Metal 3.1 (-Werror) Live Compilation on M5 Max.
//   1. 8x8 TBDR Tile Classification + Deterministic Exclusive Prefix-Sum Wave
//      Compaction (Software SER): 100% Pixel Bijection (0 missing, 0 duplicate),
//      SIMD Wave Coherence Improvement (< 25% -> > 90%), Compacted == Naive
//      Shading Parity (< 1e-5), Non-Multiple-of-8 Edge Tiles, 0 Steady-State Allocs.
//   2. Live M5 Max MTLVisibleFunctionTable (6 [[visible]] Material Shaders) +
//      Inline Metal 3.1 MTLAccelerationStructure ray_query Shadow & Reflection
//      Proof (Crisp Occluded Shadows, Unoccluded Analytical Match < 1e-4,
//      Pairwise Distinct VFT Shader Outputs).
//   3. Live Cross-Physics Optical Coupler (Thermal Temper Oxidation 220C vs 310C,
//      Photoelastic Stress-Fringe Birefringence, Acoustic Modal Micro-Ripple,
//      Dielectric Corona & Donaldson Fluorescence Strictly Above Breakdown):
//      Physical Distinctness + Full CPU <-> Metal 3.1 Parity (< 1e-4) + 0 Allocs.
//   4. End-to-End Integrated TBDR Wave Compaction + VFT + Inline RT + Live
//      Cross-Physics Coupled Shading Frame Proof.
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <new>
#include <simd/simd.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

thread_local bool gTrackAllocs = false;
thread_local uint64_t gAllocCount = 0u;

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs ) {
		++gAllocCount;
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	const std::size_t rounded = ( req + effAlign - 1u ) & ~( effAlign - 1u );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, rounded ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	uint64_t startCount = 0u;
	bool prevTracking = false;

	ScopedZeroAllocProbe() noexcept : startCount( gAllocCount ), prevTracking( gTrackAllocs ) {
		gTrackAllocs = true;
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs = prevTracking; }
	[[nodiscard]] uint64_t allocations() const noexcept { return gAllocCount - startCount; }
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

using namespace engine::core;
using namespace engine::shaders::frontier;

void need( bool ok, std::string_view msg ) {
	if ( !ok ) {
		std::string full = "TbdrWaveCompactionSerAndCrossPhysicsOpticsTest FAILED: ";
		full.append( msg );
		throw std::runtime_error( full );
	}
}

std::filesystem::path locateOrraMetalRoot() {
	namespace fs = std::filesystem;
	std::error_code ec;
	fs::path cur = fs::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( fs::exists( cur / "OrraMetal" / "Engine" / "Shaders" / "Frontier" /
							 "TbdrWaveCompactionSerAndCrossPhysicsOptics.metal",
						 ec ) ) {
			return cur / "OrraMetal";
		}
		if ( fs::exists( cur / "Engine" / "Shaders" / "Frontier" /
							 "TbdrWaveCompactionSerAndCrossPhysicsOptics.metal",
						 ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return fs::path( "OrraMetal" );
}

std::string readFileText( const std::filesystem::path& path ) {
	std::ifstream f( path, std::ios::binary );
	need( bool( f ), "Unable to read file: " + path.string() );
	return std::string{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
}

std::string replaceFirst( std::string text, std::string_view target, std::string_view replacement ) {
	const size_t pos = text.find( target );
	need( pos != std::string::npos, "replaceFirst target not found: " + std::string( target ) );
	text.replace( pos, target.size(), replacement );
	return text;
}

bool isFiniteF4( simd_float4 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ) && std::isfinite( v.w );
}

float maxAbsDiffF4( simd_float4 a, simd_float4 b ) noexcept {
	return std::max( std::max( std::fabs( a.x - b.x ), std::fabs( a.y - b.y ) ),
					 std::max( std::fabs( a.z - b.z ), std::fabs( a.w - b.w ) ) );
}

float lumaF4( simd_float4 c ) noexcept {
	return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z;
}

float maxAbsDiffCrossOutput( const CrossPhysicsOpticalOutputGpu& a,
							 const CrossPhysicsOpticalOutputGpu& b ) noexcept {
	float m = 0.0f;
	m = std::max( m, maxAbsDiffF4( a.temperReflectanceAndOxideNm, b.temperReflectanceAndOxideNm ) );
	m = std::max( m, maxAbsDiffF4( a.stressFringeRgbAndRetardance, b.stressFringeRgbAndRetardance ) );
	m = std::max( m, maxAbsDiffF4( a.perturbedNormalAndShimmer, b.perturbedNormalAndShimmer ) );
	m = std::max( m, maxAbsDiffF4( a.coronaEmissionAndFluorescence, b.coronaEmissionAndFluorescence ) );
	m = std::max( m, maxAbsDiffF4( a.combinedTintAndRoughness, b.combinedTintAndRoughness ) );
	m = std::max( m, maxAbsDiffF4( a.diagnostics, b.diagnostics ) );
	return m;
}

bool isFiniteCrossOutput( const CrossPhysicsOpticalOutputGpu& o ) noexcept {
	return isFiniteF4( o.temperReflectanceAndOxideNm ) && isFiniteF4( o.stressFringeRgbAndRetardance ) &&
		   isFiniteF4( o.perturbedNormalAndShimmer ) && isFiniteF4( o.coronaEmissionAndFluorescence ) &&
		   isFiniteF4( o.combinedTintAndRoughness ) && isFiniteF4( o.diagnostics );
}

std::vector<WaveMaterialDescriptorGpu> buildCanonicalMaterialTable() {
	std::vector<WaveMaterialDescriptorGpu> mats( kSerMaxMaterialClasses );
	for ( uint32_t i = 0u; i < kSerMaxMaterialClasses; ++i ) {
		WaveMaterialDescriptorGpu m{};
		const uint32_t archetype = i % kSerVftArchetypeCount;
		m.vftFunctionIndex = i;
		m.flags = 0u;
		switch ( archetype ) {
			case kMatClassDielectric:
				m.baseColorAndOpacity = simd_make_float4( 0.62f, 0.56f, 0.48f, 1.0f );
				m.specAndSubsurface = simd_make_float4( 0.0f, 1.0f, 0.0f, 0.0f );
				m.coatAndEmissive = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
				m.ior = 1.52f;
				m.anisotropy = 0.0f;
				break;
			case kMatClassAnisotropicMetal:
				m.baseColorAndOpacity = simd_make_float4( 0.84f, 0.72f, 0.54f, 1.0f );
				m.specAndSubsurface = simd_make_float4( 1.0f, 0.85f, 0.0f, 0.0f );
				m.coatAndEmissive = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
				m.ior = 2.45f;
				m.anisotropy = 0.65f;
				break;
			case kMatClassThinFilmIridescent:
				m.baseColorAndOpacity = simd_make_float4( 0.48f, 0.52f, 0.58f, 1.0f );
				m.specAndSubsurface = simd_make_float4( 0.75f, 0.75f, 48.0f + 6.0f * float( i ), 0.0f );
				m.coatAndEmissive = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
				m.ior = 2.38f;
				m.anisotropy = 0.0f;
				break;
			case kMatClassSubsurfaceOrganic:
				m.baseColorAndOpacity = simd_make_float4( 0.74f, 0.48f, 0.36f, 1.0f );
				m.specAndSubsurface = simd_make_float4( 0.0f, 1.15f, 0.0f, 0.72f );
				m.coatAndEmissive = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
				m.ior = 1.38f;
				m.anisotropy = 0.0f;
				break;
			case kMatClassWetDecayedStone:
				m.baseColorAndOpacity = simd_make_float4( 0.44f, 0.42f, 0.38f, 1.0f );
				m.specAndSubsurface = simd_make_float4( 0.0f, 1.0f, 0.0f, 0.0f );
				m.coatAndEmissive = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.82f );
				m.ior = 1.333f;
				m.anisotropy = 0.0f;
				break;
			case kMatClassEmissiveCorona:
			default:
				m.baseColorAndOpacity = simd_make_float4( 0.25f, 0.35f, 0.85f, 1.0f );
				m.specAndSubsurface = simd_make_float4( 0.0f, 1.0f, 0.0f, 0.0f );
				m.coatAndEmissive = simd_make_float4( 0.14f, 0.08f, 0.42f, 0.0f );
				m.ior = 1.50f;
				m.anisotropy = 0.0f;
				break;
		}
		mats[i] = m;
	}
	return mats;
}

WaveCompactionUniformsGpu makeDefaultUniforms( const TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig& cfg,
											   uint32_t width,
											   uint32_t height,
											   uint32_t activeClassCount,
											   uint32_t materialCount,
											   uint32_t crossPhysicsCount ) {
	WaveCompactionUniformsGpu u{};
	u.cameraPosAndTime = simd_make_float4( 0.0f, -6.0f, 5.0f, 0.25f );
	u.lightDirAndIntensity = simd_make_float4( 0.0f, 0.0f, 1.0f, 3.2f );
	u.lightColorAndAmbient = simd_make_float4( 1.0f, 0.96f, 0.90f, 0.06f );
	u.skyColorAndRayBias = simd_make_float4( 0.04f, 0.06f, 0.10f, cfg.rtShadowRayBiasM );
	u.width = width;
	u.height = height;
	u.tilesX = cfg.computeTilesX( width );
	u.tilesY = cfg.computeTilesY( height );
	u.activeClassCount = activeClassCount;
	u.materialCount = materialCount;
	u.crossPhysicsCount = crossPhysicsCount;
	u.flags = cfg.buildCompactionFlags();
	return u;
}

uint32_t hash2d( uint32_t x, uint32_t y ) noexcept {
	uint32_t h = x * 374761393u + y * 668265263u;
	h = ( h ^ ( h >> 13u ) ) * 1274126177u;
	return h ^ ( h >> 16u );
}

// ============================================================================
// Suite 0: ABI, <= 32 KiB SRAM, Mirrored Config, Negative Controls, Metal Compile
// ============================================================================

TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig
runSuite0ConfigAndCompile( id<MTLDevice> gpu,
						   id<MTLCommandQueue> queue,
						   const std::filesystem::path& root,
						   TbdrWaveCompactionSerMetalRuntime& runtime ) {
	static_assert( sizeof( TileImageblockPixel ) == 64u, "TileImageblockPixel must be 64 B" );
	static_assert( sizeof( TileImageblockFrame ) == 4240u, "TileImageblockFrame must be 4240 B" );
	static_assert( kTileImageblockBytes <= 32768u, "Tile imageblock payload must stay <= 32 KiB" );
	static_assert( sizeof( VisBufferSampleGpu ) == 64u, "VisBufferSampleGpu must be 64 B" );
	static_assert( sizeof( WaveMaterialDescriptorGpu ) == 64u, "WaveMaterialDescriptorGpu must be 64 B" );
	static_assert( sizeof( TileClassificationRecordGpu ) == 96u, "TileClassificationRecordGpu must be 96 B" );
	static_assert( sizeof( WaveCompactionPixelRecord ) == 16u, "WaveCompactionPixelRecord must be 16 B" );
	static_assert( sizeof( WaveCompactionUniformsGpu ) == 96u, "WaveCompactionUniformsGpu must be 96 B" );
	static_assert( sizeof( WaveCompactionSummaryGpu ) == 160u, "WaveCompactionSummaryGpu must be 160 B" );
	static_assert( sizeof( WaveShadeInput ) == 144u, "WaveShadeInput must be 144 B" );
	static_assert( sizeof( WaveRayStatsGpu ) == 16u, "WaveRayStatsGpu must be 16 B" );
	static_assert( sizeof( CrossPhysicsOpticalInputGpu ) == 112u, "CrossPhysicsOpticalInputGpu must be 112 B" );
	static_assert( sizeof( CrossPhysicsOpticalOutputGpu ) == 96u, "CrossPhysicsOpticalOutputGpu must be 96 B" );
	static_assert( sizeof( CrossPhysicsBatchUniformsGpu ) == 32u, "CrossPhysicsBatchUniformsGpu must be 32 B" );

	const std::filesystem::path cfgPath =
		root / "Engine" / "Config" / "Shaders" / "Frontier" /
		"tbdr_wave_compaction_ser_and_cross_physics_optics_config.json";
	const std::string baseJson = readFileText( cfgPath );
	need( !baseJson.empty(), "Config JSON must be non-empty" );

	ConfigRegistry reg;
	auto loaded = TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig::loadDefaultConfig( reg );
	need( bool( loaded ), "loadDefaultConfig failed: " + ( loaded ? std::string{} : loaded.error().format() ) );
	const TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig cfg = *loaded.value();
	need( cfg.enabled, "Default config must be enabled" );
	need( cfg.tileSizePx == 8u, "Default tileSizePx must be 8" );
	need( cfg.maxMaterialClasses == 16u, "Default maxMaterialClasses must be 16" );
	need( cfg.maxTileImageblockBytes <= 32768u && cfg.maxTileImageblockBytes >= kTileImageblockBytes,
		  "Tile imageblock budget must fit <= 32 KiB" );

	// 6 strict negative controls
	{
		ConfigRegistry negReg;
		const std::string badVer = replaceFirst( baseJson, "\"schema_version\": 1", "\"schema_version\": 2" );
		auto r1 = negReg.loadFromMemory<TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig>( "neg1", badVer );
		need( !r1 && r1.error().code == ConfigErrorCode::SchemaVersionMismatch,
			  "Negative control 1 (schema_version mismatch) must fail" );

		const std::string badMissing =
			replaceFirst( baseJson, "  \"tile_size_px\": 8,\n", "" );
		auto r2 =
			negReg.loadFromMemory<TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig>( "neg2", badMissing );
		need( !r2 && r2.error().code == ConfigErrorCode::MissingRequiredKey,
			  "Negative control 2 (missing required key) must fail" );

		const std::string badUnknown =
			replaceFirst( baseJson, "\"strict_zero_alloc_steady_state\": true",
						  "\"strict_zero_alloc_steady_state\": true,\n  \"unknown_extra_key\": 42" );
		auto r3 =
			negReg.loadFromMemory<TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig>( "neg3", badUnknown );
		need( !r3 && r3.error().code == ConfigErrorCode::UnknownKey,
			  "Negative control 3 (unknown key) must fail" );

		const std::string badClasses =
			replaceFirst( baseJson, "\"max_material_classes\": 16", "\"max_material_classes\": 32" );
		auto r4 =
			negReg.loadFromMemory<TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig>( "neg4", badClasses );
		need( !r4 && r4.error().code == ConfigErrorCode::RangeViolation,
			  "Negative control 4 (max_material_classes > 16) must fail" );

		const std::string badSram = replaceFirst( baseJson, "\"max_tile_imageblock_bytes\": 32768",
												  "\"max_tile_imageblock_bytes\": 1024" );
		auto r5 = negReg.loadFromMemory<TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig>( "neg5", badSram );
		need( !r5 && r5.error().code == ConfigErrorCode::RangeViolation,
			  "Negative control 5 (max_tile_imageblock_bytes < kTileImageblockBytes) must fail" );

		const std::string badTile = replaceFirst( baseJson, "\"tile_size_px\": 8", "\"tile_size_px\": 16" );
		auto r6 = negReg.loadFromMemory<TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig>( "neg6", badTile );
		need( !r6 && r6.error().code == ConfigErrorCode::RangeViolation,
			  "Negative control 6 (tile_size_px != 8) must fail" );
	}

	// Zero-cost disabled path proof
	{
		TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig offCfg = cfg;
		offCfg.enabled = false;
		need( offCfg.estimatePipelineMemoryBytes( 256u, 256u ) == 0u,
			  "Disabled config must estimate 0 pipeline bytes" );

		TbdrWaveCompactionSerCpuEngine offCpu;
		offCpu.prepare( offCfg, 128u, 128u );
		need( offCpu.allocatedBytes() == 0u, "Disabled CPU engine must allocate 0 bytes" );

		TbdrWaveCompactionSerMetalRuntime offGpu;
		std::string errStr;
		const std::filesystem::path hdrPath =
			root / "Engine" / "Shaders" / "Frontier" / "TbdrWaveCompactionSerAndCrossPhysicsOptics.h";
		const std::filesystem::path mtlPath =
			root / "Engine" / "Shaders" / "Frontier" / "TbdrWaveCompactionSerAndCrossPhysicsOptics.metal";
		need( offGpu.initialize( gpu, queue, offCfg, hdrPath, mtlPath, &errStr ),
			  "Disabled GPU runtime init failed: " + errStr );
		need( offGpu.allocatedGpuBytes() == 0u, "Disabled GPU runtime must allocate 0 GPU bytes" );
	}

	// Live Metal 3.1 strict (-Werror) compilation & VFT + RT runtime creation
	const std::filesystem::path hdrPath =
		root / "Engine" / "Shaders" / "Frontier" / "TbdrWaveCompactionSerAndCrossPhysicsOptics.h";
	const std::filesystem::path mtlPath =
		root / "Engine" / "Shaders" / "Frontier" / "TbdrWaveCompactionSerAndCrossPhysicsOptics.metal";
	std::string initErr;
	need( runtime.initialize( gpu, queue, cfg, hdrPath, mtlPath, &initErr ),
		  "Metal 3.1 runtime initialization failed: " + initErr );
	const size_t tgMem = runtime.shadeCompactedStaticTgBytes();
	need( tgMem <= kSerMaxTileImageblockBudgetBytes,
		  "Compiled shadeCompactedWavesVftKernel static threadgroup SRAM exceeded 32 KiB!" );

	std::printf( "[PASS] Suite 0: ABI + <=32KiB SRAM (%u B payload, %zu B Metal static TG) + Config + 6 "
				 "NegControls + Metal 3.1 -Werror Compile\n",
				 kTileImageblockBytes, tgMem );
	return cfg;
}

// ============================================================================
// Suite 1: 8x8 TBDR Tile Classification + Wave Compaction Bijection & Coherence
// ============================================================================

void runSuite1WaveCompactionAndBijection( id<MTLCommandQueue> queue,
										  const TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig& cfg,
										  TbdrWaveCompactionSerMetalRuntime& runtime ) {
	const auto materials = buildCanonicalMaterialTable();
	const CrossPhysicsOpticalInputGpu dummyCross = CrossPhysicsOpticCoupler::makeNeutralInput();
	const std::array<CrossPhysicsOpticalInputGpu, 1> crossArr = { dummyCross };

	// Test A: 128x128 worst-case pseudo-random/checkerboard 6-class VisBuffer stress test
	{
		const uint32_t w = 128u;
		const uint32_t h = 128u;
		const uint32_t total = w * h;
		const uint32_t activeClasses = 6u;

		std::vector<VisBufferSampleGpu> vis( total );
		for ( uint32_t py = 0u; py < h; ++py ) {
			for ( uint32_t px = 0u; px < w; ++px ) {
				const uint32_t cls = ( px + py * 2u ) % activeClasses;
				const float fx = ( static_cast<float>( px ) + 0.5f ) / static_cast<float>( w ) * 6.0f - 3.0f;
				const float fy = ( static_cast<float>( py ) + 0.5f ) / static_cast<float>( h ) * 6.0f - 3.0f;
				VisBufferSampleGpu s{};
				s.worldPosAndDepth = simd_make_float4( fx, fy, 0.0f, 0.5f );
				s.normalAndRoughness = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.25f + 0.05f * float( cls ) );
				s.tangentAndAnisotropy = simd_make_float4( 1.0f, 0.0f, 0.0f, 0.5f );
				s.materialClassId = cls;
				s.materialSlotId = cls;
				s.flags = kVisSampleFlagValid | kVisSampleFlagReceiveShadow;
				s.crossPhysicsIdx = kSerInvalidCrossPhysicsIdx;
				vis[py * w + px] = s;
			}
		}

		const WaveCoherenceMetrics unsortedMetrics =
			computeUnsortedCoherence( vis, activeClasses, cfg.simdWaveWidth );
		need( unsortedMetrics.meanModalLaneCoherence < 0.25f && unsortedMetrics.meanInverseUniqueClasses < 0.25f,
			  "Stress test unsorted coherence must be severely divergent (< 25%)" );

		std::string errStr;
		need( runtime.prepareBuffers( w, h, static_cast<uint32_t>( materials.size() ), 1u, &errStr ),
			  "prepareBuffers failed: " + errStr );
		runtime.uploadSceneData( vis, materials, crossArr );

		TbdrWaveCompactionSerCpuEngine cpu;
		cpu.prepare( cfg, w, h );

		const WaveCompactionUniformsGpu u =
			makeDefaultUniforms( cfg, w, h, activeClasses, static_cast<uint32_t>( materials.size() ), 1u );
		const CrossPhysicsBatchUniformsGpu cu = cfg.makeCrossPhysicsUniforms( 1u, kCrossPhysNone );

		// Warm-up dispatch once before zero-alloc measurement
		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			runtime.encodeCompactedPipeline( cmd, u, cu );
			runtime.encodeNaiveReference( cmd, u, cu );
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "Suite 1 GPU warm-up command buffer failed" );
		}

		// Steady-state zero-allocation probe (Engine CPU pipeline + flat GPU memory across 3 GPU frames)
		const uint64_t gpuBytesBefore = runtime.allocatedGpuBytes();
		for ( uint32_t iter = 0u; iter < 3u; ++iter ) {
			@autoreleasepool {
				id<MTLCommandBuffer> cmd = [queue commandBuffer];
				runtime.encodeCompactedPipeline( cmd, u, cu );
				runtime.encodeNaiveReference( cmd, u, cu );
				[cmd commit];
				[cmd waitUntilCompleted];
				need( cmd.status == MTLCommandBufferStatusCompleted,
					  "Suite 1 GPU steady-state command buffer failed" );
			}
		}
		need( runtime.allocatedGpuBytes() == gpuBytesBefore,
			  "Suite 1 steady-state GPU memory grew!" );
		uint64_t steadyAllocs = 0u;
		{
			ScopedZeroAllocProbe probe;
			cpu.executeCompactedPipeline( u, vis, materials, crossArr, cu, nullptr );
			cpu.executeUnsortedReference( u, vis, materials, crossArr, cu, nullptr );
			steadyAllocs = probe.allocations();
		}
		need( steadyAllocs == 0u,
			  "Suite 1 steady-state wave compaction + shading had non-zero C++ allocations!" );

		// Verify 100% pixel bijection on GPU output
		const auto gpuQueue = runtime.compactedQueueSpan();
		const auto gpuVisits = runtime.visitCountsSpan();
		const PixelBijectionReport bij = verifyPixelBijection( gpuQueue, gpuVisits, w, h, cpu.scratchSeen() );
		need( bij.exactBijection, "GPU compacted wave queue violated 100% pixel bijection!" );
		need( bij.visitedCount == total && bij.visitMissingCount == 0u && bij.visitDuplicateCount == 0u,
			  "GPU visit count did not visit every pixel exactly once!" );

		// Verify summary & tile classification invariants
		const WaveCompactionSummaryGpu sum = runtime.readSummary();
		need( sum.totalPixels == total, "Summary totalPixels mismatch" );
		need( sum.tileImageblockBytes == kTileImageblockBytes && sum.tileImageblockBytes <= 32768u,
			  "Summary tileImageblockBytes invalid" );
		uint32_t tileSum = 0u;
		for ( const TileClassificationRecordGpu& tr : runtime.tileRecordsSpan() ) {
			tileSum += tr.totalTilePixels;
			need( tr.totalTilePixels == 64u, "Full 8x8 tile must classify exactly 64 pixels" );
		}
		need( tileSum == total, "Tile record pixel sum mismatch" );

		// Verify SIMD wave coherence dramatic improvement (< 25% -> > 90%)
		const WaveCoherenceMetrics compactedMetrics =
			computeCompactedCoherence( gpuQueue, activeClasses, cfg.simdWaveWidth );
		need( compactedMetrics.meanModalLaneCoherence > cfg.minCompactedCoherenceRatio,
			  "Compacted SIMD modal lane coherence must exceed 90%!" );
		need( compactedMetrics.uniformWaveFraction > cfg.minCompactedCoherenceRatio,
			  "Compacted uniform single-material wave fraction must exceed 90%!" );

		// Verify compacted VFT shading == naive unsorted VFT shading to < 1e-5, and == CPU oracle to < 1e-4
		const auto gpuCompacted = runtime.compactedShadedSpan();
		const auto gpuNaive = runtime.naiveShadedSpan();
		const auto cpuCompacted = cpu.compactedShaded();
		float maxGpuCompVsNaive = 0.0f;
		float maxGpuVsCpu = 0.0f;
		for ( uint32_t i = 0u; i < total; ++i ) {
			need( isFiniteF4( gpuCompacted[i] ) && isFiniteF4( gpuNaive[i] ),
				  "Non-finite pixel in Suite 1 GPU output!" );
			maxGpuCompVsNaive = std::max( maxGpuCompVsNaive, maxAbsDiffF4( gpuCompacted[i], gpuNaive[i] ) );
			maxGpuVsCpu = std::max( maxGpuVsCpu, maxAbsDiffF4( gpuCompacted[i], cpuCompacted[i] ) );
		}
		need( maxGpuCompVsNaive < 1.0e-5f,
			  "Compacted SER shading diverged from unsorted naive shading (>= 1e-5)!" );
		need( maxGpuVsCpu < cfg.maxParityDelta,
			  "GPU compacted shading diverged from CPU reference (>= 1e-4)!" );

		std::printf( "[PASS] Suite 1A (128x128 6-Class SER): Bijection=%u/%u (0 miss, 0 dup), Coherence "
					 "%.1f%% (invUniq %.1f%%) -> %.1f%% (%.1f%% uniform waves), |Comp-Naive|=%.2e, "
					 "|GPU-CPU|=%.2e, allocs=%llu\n",
					 bij.visitedCount, total, unsortedMetrics.meanModalLaneCoherence * 100.0f,
					 unsortedMetrics.meanInverseUniqueClasses * 100.0f,
					 compactedMetrics.meanModalLaneCoherence * 100.0f,
					 compactedMetrics.uniformWaveFraction * 100.0f, double( maxGpuCompVsNaive ),
					 double( maxGpuVsCpu ), static_cast<unsigned long long>( steadyAllocs ) );
	}

	// Test B: Non-multiple-of-8 partial edge tiles (100x68 = 6,800 pixels, all 16 material classes!)
	{
		const uint32_t w = 100u;
		const uint32_t h = 68u;
		const uint32_t total = w * h;
		const uint32_t activeClasses = kSerMaxMaterialClasses;

		std::vector<VisBufferSampleGpu> vis( total );
		for ( uint32_t py = 0u; py < h; ++py ) {
			for ( uint32_t px = 0u; px < w; ++px ) {
				const uint32_t cls = hash2d( px + 17u, py + 31u ) % activeClasses;
				VisBufferSampleGpu s{};
				s.worldPosAndDepth = simd_make_float4( float( px ) * 0.05f - 2.5f, float( py ) * 0.05f - 1.7f,
													   0.0f, 0.5f );
				s.normalAndRoughness = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.30f );
				s.tangentAndAnisotropy = simd_make_float4( 1.0f, 0.0f, 0.0f, 0.4f );
				s.materialClassId = cls;
				s.materialSlotId = cls;
				s.flags = kVisSampleFlagValid | kVisSampleFlagReceiveShadow;
				s.crossPhysicsIdx = kSerInvalidCrossPhysicsIdx;
				vis[py * w + px] = s;
			}
		}

		std::string errStr;
		need( runtime.prepareBuffers( w, h, static_cast<uint32_t>( materials.size() ), 1u, &errStr ),
			  "prepareBuffers (100x68) failed: " + errStr );
		runtime.uploadSceneData( vis, materials, crossArr );

		TbdrWaveCompactionSerCpuEngine cpu;
		cpu.prepare( cfg, w, h );

		const WaveCompactionUniformsGpu u =
			makeDefaultUniforms( cfg, w, h, activeClasses, static_cast<uint32_t>( materials.size() ), 1u );
		const CrossPhysicsBatchUniformsGpu cu = cfg.makeCrossPhysicsUniforms( 1u, kCrossPhysNone );

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		runtime.encodeCompactedPipeline( cmd, u, cu );
		runtime.encodeNaiveReference( cmd, u, cu );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Suite 1B GPU command buffer failed" );

		const PixelBijectionReport bij =
			verifyPixelBijection( runtime.compactedQueueSpan(), runtime.visitCountsSpan(), w, h,
								  cpu.scratchSeen() );
		need( bij.exactBijection, "Non-multiple-of-8 (100x68) 16-class bijection failed!" );

		const WaveCoherenceMetrics unsorted16 =
			computeUnsortedCoherence( vis, activeClasses, cfg.simdWaveWidth );
		const WaveCoherenceMetrics compacted16 =
			computeCompactedCoherence( runtime.compactedQueueSpan(), activeClasses, cfg.simdWaveWidth );
		need( unsorted16.meanModalLaneCoherence < 0.25f, "16-class unsorted modal coherence must be < 25%" );
		need( compacted16.meanModalLaneCoherence > 0.90f, "16-class compacted modal coherence must be > 90%" );

		float maxDiff = 0.0f;
		const auto comp = runtime.compactedShadedSpan();
		const auto naive = runtime.naiveShadedSpan();
		for ( uint32_t i = 0u; i < total; ++i ) {
			maxDiff = std::max( maxDiff, maxAbsDiffF4( comp[i], naive[i] ) );
		}
		need( maxDiff < 1.0e-5f, "100x68 compacted vs naive shading mismatch!" );

		std::printf( "[PASS] Suite 1B (100x68 Edge-Tiles, 16 Classes): Bijection=%u/%u, Coherence "
					 "%.1f%% -> %.1f%%, |Comp-Naive|=%.2e\n",
					 bij.visitedCount, total, unsorted16.meanModalLaneCoherence * 100.0f,
					 compacted16.meanModalLaneCoherence * 100.0f, double( maxDiff ) );
	}
}

// ============================================================================
// Suite 2: Live M5 Max MTLVisibleFunctionTable + Inline RT ray_query Proof
// ============================================================================

void runSuite2VftAndInlineRtShadows( id<MTLCommandQueue> queue,
									 const TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig& cfg,
									 TbdrWaveCompactionSerMetalRuntime& runtime ) {
	// Elevated occluder quad hovering at z = 2.0 m over x in [-20.0, -0.05], y in [-20.0, +20.0].
	// Overhead light L = (0, 0, +1) casts a razor-sharp shadow onto x < -0.05 while x > +0.05 is fully lit,
	// and oblique micro-reflection rays never graze the Y boundaries.
	const std::array<simd_float4, 4> occVerts = {
		simd_make_float4( -20.0f, -20.0f, 2.0f, 1.0f ),
		simd_make_float4( -0.05f, -20.0f, 2.0f, 1.0f ),
		simd_make_float4( -0.05f, 20.0f, 2.0f, 1.0f ),
		simd_make_float4( -20.0f, 20.0f, 2.0f, 1.0f ),
	};
	const std::array<uint32_t, 6> occIndices = { 0u, 1u, 2u, 0u, 2u, 3u };

	std::string errStr;
	need( runtime.buildOcclusionBlas( queue, occVerts, occIndices, &errStr ),
		  "buildOcclusionBlas failed: " + errStr );

	const CpuTriangleOccluder cpuOccluder{ occVerts, occIndices };
	const auto materials = buildCanonicalMaterialTable();
	const CrossPhysicsOpticalInputGpu dummyCross = CrossPhysicsOpticCoupler::makeNeutralInput();
	const std::array<CrossPhysicsOpticalInputGpu, 1> crossArr = { dummyCross };

	const uint32_t w = 64u;
	const uint32_t h = 64u;
	const uint32_t total = w * h;
	const uint32_t activeClasses = kSerVftArchetypeCount;

	// Horizontal material bands across Y so all 6 VFT archetypes span both shadowed (x < 0) and lit (x > 0)!
	std::vector<VisBufferSampleGpu> vis( total );
	for ( uint32_t py = 0u; py < h; ++py ) {
		const uint32_t cls = ( py * activeClasses ) / h;
		for ( uint32_t px = 0u; px < w; ++px ) {
			const float fx = ( static_cast<float>( px ) + 0.5f ) / static_cast<float>( w ) * 7.0f - 3.5f;
			const float fy = ( static_cast<float>( py ) + 0.5f ) / static_cast<float>( h ) * 7.0f - 3.5f;
			VisBufferSampleGpu s{};
			s.worldPosAndDepth = simd_make_float4( fx, fy, 0.0f, 0.6f );
			s.normalAndRoughness = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.24f );
			s.tangentAndAnisotropy = simd_make_float4( 1.0f, 0.0f, 0.0f, 0.65f );
			s.materialClassId = cls;
			s.materialSlotId = cls;
			s.flags = kVisSampleFlagValid | kVisSampleFlagReceiveShadow | kVisSampleFlagMicroReflect;
			s.crossPhysicsIdx = kSerInvalidCrossPhysicsIdx;
			vis[py * w + px] = s;
		}
	}

	need( runtime.prepareBuffers( w, h, static_cast<uint32_t>( materials.size() ), 1u, &errStr ),
		  "prepareBuffers (Suite 2) failed: " + errStr );
	runtime.uploadSceneData( vis, materials, crossArr );

	TbdrWaveCompactionSerCpuEngine cpu;
	cpu.prepare( cfg, w, h );

	const WaveCompactionUniformsGpu u =
		makeDefaultUniforms( cfg, w, h, activeClasses, static_cast<uint32_t>( materials.size() ), 1u );
	const CrossPhysicsBatchUniformsGpu cu = cfg.makeCrossPhysicsUniforms( 1u, kCrossPhysNone );

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	runtime.encodeCompactedPipeline( cmd, u, cu );
	runtime.encodeNaiveReference( cmd, u, cu );
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Suite 2 GPU VFT+RT command buffer failed" );

	cpu.executeCompactedPipeline( u, vis, materials, crossArr, cu, &cpuOccluder );

	const WaveRayStatsGpu stats = runtime.readRayStats();
	need( stats.shadowHits > 1500u && stats.shadowMisses > 1500u,
		  "Inline Metal 3.1 ray_query must register both crisp shadow hits and unoccluded misses!" );
	need( stats.shadowHits + stats.shadowMisses == total,
		  "Every valid pixel must issue an inline RT shadow ray!" );

	const auto gpuShaded = runtime.compactedShadedSpan();
	const auto gpuNaive = runtime.naiveShadedSpan();
	const auto cpuShaded = cpu.compactedShaded();

	std::array<double, kSerVftArchetypeCount> sumLitLuma{};
	std::array<double, kSerVftArchetypeCount> sumShadLuma{};
	std::array<uint32_t, kSerVftArchetypeCount> countLit{};
	std::array<uint32_t, kSerVftArchetypeCount> countShad{};
	std::array<simd_float4, kSerVftArchetypeCount> unoccludedSwatch{};
	std::array<bool, kSerVftArchetypeCount> hasSwatch{};

	float maxGpuVsNaive = 0.0f;
	float maxGpuVsCpuInterior = 0.0f;
	for ( uint32_t py = 0u; py < h; ++py ) {
		for ( uint32_t px = 0u; px < w; ++px ) {
			const uint32_t idx = py * w + px;
			const float fx = vis[idx].worldPosAndDepth.x;
			const uint32_t cls = vis[idx].materialClassId;
			need( isFiniteF4( gpuShaded[idx] ), "Non-finite pixel in Suite 2 VFT+RT output!" );
			maxGpuVsNaive = std::max( maxGpuVsNaive, maxAbsDiffF4( gpuShaded[idx], gpuNaive[idx] ) );

			// Avoid grazing the exact x = -0.05 geometric boundary when comparing CPU vs HW RT BVH.
			if ( fx < -0.25f ) {
				maxGpuVsCpuInterior =
					std::max( maxGpuVsCpuInterior, maxAbsDiffF4( gpuShaded[idx], cpuShaded[idx] ) );
				sumShadLuma[cls] += static_cast<double>( lumaF4( gpuShaded[idx] ) );
				++countShad[cls];
			} else if ( fx > 0.25f ) {
				maxGpuVsCpuInterior =
					std::max( maxGpuVsCpuInterior, maxAbsDiffF4( gpuShaded[idx], cpuShaded[idx] ) );
				sumLitLuma[cls] += static_cast<double>( lumaF4( gpuShaded[idx] ) );
				++countLit[cls];
				if ( !hasSwatch[cls] && px == ( w * 3u ) / 4u ) {
					unoccludedSwatch[cls] = gpuShaded[idx];
					hasSwatch[cls] = true;
				}
			}
		}
	}

	need( maxGpuVsNaive < 1.0e-5f, "Suite 2 GPU compacted vs naive VFT+RT diverged!" );
	need( maxGpuVsCpuInterior < cfg.maxParityDelta,
		  "Suite 2 GPU inline RT + VFT diverged from CPU analytical oracle!" );

	// Verify crisp shadow darkening on all 5 non-emissive VFT shaders
	for ( uint32_t c = 0u; c < kSerVftArchetypeCount; ++c ) {
		need( countLit[c] > 0u && countShad[c] > 0u && hasSwatch[c],
			  "Each VFT archetype must cover both shadowed and unoccluded regions!" );
		const double meanLit = sumLitLuma[c] / static_cast<double>( countLit[c] );
		const double meanShad = sumShadLuma[c] / static_cast<double>( countShad[c] );
		if ( c != kMatClassEmissiveCorona ) {
			need( meanLit > meanShad * 3.0,
				  "Occluded pixels must cast crisp shadows (>3x luminance drop vs unoccluded)!" );
		} else {
			need( meanLit > meanShad, "Emissive corona surface must still brighten under direct light!" );
		}
	}

	// Verify all 6 [[visible]] VFT shaders produce pairwise distinct outputs (proving real VFT dispatch!)
	for ( uint32_t a = 0u; a < kSerVftArchetypeCount; ++a ) {
		for ( uint32_t b = a + 1u; b < kSerVftArchetypeCount; ++b ) {
			const float delta = maxAbsDiffF4( unoccludedSwatch[a], unoccludedSwatch[b] );
			need( delta > 1.0e-3f,
				  "All 6 [[visible]] VFT material shaders must produce distinct optical outputs!" );
		}
	}

	const PixelBijectionReport bij =
		verifyPixelBijection( runtime.compactedQueueSpan(), runtime.visitCountsSpan(), w, h,
							  cpu.scratchSeen() );
	need( bij.exactBijection, "Suite 2 pixel bijection failed!" );

	std::printf( "[PASS] Suite 2 (M5 Max VFT + Inline RT ray_query): shadowHits=%u, shadowMisses=%u, "
				 "reflectHits=%u, |Comp-Naive|=%.2e, |GPU-CPU|=%.2e, 6/6 distinct VFT shaders\n",
				 stats.shadowHits, stats.shadowMisses, stats.reflectHits, double( maxGpuVsNaive ),
				 double( maxGpuVsCpuInterior ) );
}

// ============================================================================
// Suite 3: Live Cross-Physics Optical Coupler (All 4 Couplings + CPU<->GPU < 1e-4)
// ============================================================================

void runSuite3CrossPhysicsOptics( id<MTLCommandQueue> queue,
								  const TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig& cfg,
								  TbdrWaveCompactionSerMetalRuntime& runtime ) {
	constexpr uint32_t kBatchCount = 256u;
	std::vector<CrossPhysicsOpticalInputGpu> inputs( kBatchCount );
	std::vector<CrossPhysicsOpticalOutputGpu> cpuOut( kBatchCount );

	// Indices 0..4: Thermal temper progression (20C bare -> 220C straw -> 280C violet -> 310C peacock blue -> 360C grey-blue)
	const std::array<float, 5> temperTemps = { 20.0f, 220.0f, 280.0f, 310.0f, 360.0f };
	for ( uint32_t i = 0u; i < 5u; ++i ) {
		CrossPhysicsOpticalInputGpu in = CrossPhysicsOpticCoupler::makeNeutralInput();
		in.couplingMask = kCrossPhysThermalTemper;
		in.peakTemperatureC = temperTemps[i];
		in.thermalDwellSec = 60.0f;
		in.existingOxideNm = 0.0f;
		in.viewCosTheta = 1.0f;
		inputs[i] = in;
	}

	// Indices 5..10: Photoelastic stress-fringe progression + polarizer extinction control
	const std::array<float, 5> stressLevelsPa = { 0.0f, 1.5e6f, 3.14e6f, 4.5e6f, 6.5e6f };
	for ( uint32_t i = 0u; i < 5u; ++i ) {
		CrossPhysicsOpticalInputGpu in = CrossPhysicsOpticCoupler::makeNeutralInput();
		in.couplingMask = kCrossPhysPhotoelasticStress;
		in.principalStressDiffPa = stressLevelsPa[i];
		in.stressOpticCoeffPerPa = 3.5e-11f;
		in.opticalPathThicknessM = 0.005f;
		in.polarizerAzimuthRad = 0.25f * kSerPi;
		inputs[5u + i] = in;
	}
	{
		// Index 10: Azimuth = 0 crossed-polarizer isoclinic extinction at 1.5 MPa
		CrossPhysicsOpticalInputGpu in = inputs[6];
		in.polarizerAzimuthRad = 0.0f;
		inputs[10] = in;
	}

	// Indices 11..14: Acoustic modal micro-ripple shimmer (0 amp vs puddle low/high amp vs vibrating blade)
	{
		CrossPhysicsOpticalInputGpu in = CrossPhysicsOpticCoupler::makeNeutralInput();
		in.couplingMask = kCrossPhysAcousticRipple;
		in.modalDisplacementM = 0.0f;
		in.modalFrequencyHz = 440.0f;
		in.surfaceWaveSpeedMps = 0.35f;
		inputs[11] = in;

		in.modalDisplacementM = 1.5e-5f; // 15 um puddle capillary ripple
		inputs[12] = in;

		in.modalDisplacementM = 4.0e-5f; // 40 um stronger puddle ripple
		inputs[13] = in;

		in.modalDisplacementM = 1.2e-4f; // 120 um vibrating steel blade
		in.modalFrequencyHz = 3200.0f;
		in.surfaceWaveSpeedMps = 180.0f;
		inputs[14] = in;
	}

	// Indices 15..21: Dielectric corona & arc UV emission + humidity + Donaldson fluorescence
	{
		const std::array<float, 5> eFields = { 1.5e6f, 2.99e6f, 3.00e6f, 3.75e6f, 6.00e6f };
		for ( uint32_t i = 0u; i < 5u; ++i ) {
			CrossPhysicsOpticalInputGpu in = CrossPhysicsOpticCoupler::makeNeutralInput();
			in.couplingMask = kCrossPhysDielectricCorona;
			in.electricFieldVm = eFields[i];
			in.breakdownFieldVm = 3.0e6f;
			in.fluorescenceQuantumYield = 0.0f;
			in.humidity01 = 0.0f;
			inputs[15u + i] = in;
		}
		// Index 20: Humidity-lowered breakdown (E = 2.70e6 V/m fires at 85% RH!)
		CrossPhysicsOpticalInputGpu humid = inputs[15];
		humid.electricFieldVm = 2.70e6f;
		humid.humidity01 = 0.85f;
		inputs[20] = humid;

		// Index 21: Donaldson UV-to-visible fluorescence boost at 3.75e6 V/m
		CrossPhysicsOpticalInputGpu fluor = inputs[18];
		fluor.fluorescenceQuantumYield = 0.80f;
		inputs[21] = fluor;
	}

	// Indices 22..255: Combined 4-way simultaneous cross-physics sweep across full physical parameter space
	for ( uint32_t i = 22u; i < kBatchCount; ++i ) {
		const float t = static_cast<float>( i - 22u ) / static_cast<float>( kBatchCount - 22u );
		CrossPhysicsOpticalInputGpu in = CrossPhysicsOpticCoupler::makeNeutralInput();
		in.couplingMask = kCrossPhysAll;
		in.peakTemperatureC = 180.0f + 480.0f * t;
		in.thermalDwellSec = 10.0f + 90.0f * ( 1.0f - 0.5f * t );
		in.existingOxideNm = 2.0f * t;
		in.viewCosTheta = 0.25f + 0.75f * ( 1.0f - t );
		in.principalStressDiffPa = 8.0e6f * t;
		in.stressOpticCoeffPerPa = 3.5e-11f;
		in.opticalPathThicknessM = 0.004f + 0.003f * t;
		in.polarizerAzimuthRad = 0.1f + 1.3f * t;
		in.modalDisplacementM = 5.0e-5f * t;
		in.modalFrequencyHz = 200.0f + 2200.0f * t;
		in.wavePhaseSec = 0.01f * static_cast<float>( i );
		in.surfaceWaveSpeedMps = 0.35f + 10.0f * t;
		in.electricFieldVm = ( 0.6f + 1.8f * t ) * 3.0e6f;
		in.breakdownFieldVm = 3.0e6f;
		in.fluorescenceQuantumYield = 0.9f * t;
		in.humidity01 = 0.7f * ( 1.0f - t );
		in.worldPosAndRoughness = simd_make_float4( 0.17f * t, -0.29f * t, 0.05f, 0.15f + 0.4f * t );
		in.baseNormalAndPad = simd_make_float4( 0.1f * t, -0.05f * t, 1.0f, 0.0f );
		inputs[i] = in;
	}

	std::string errStr;
	need( runtime.prepareBuffers( 16u, 16u, 16u, kBatchCount, &errStr ),
		  "prepareBuffers (Suite 3) failed: " + errStr );
	runtime.uploadSceneData( {}, {}, inputs );

	const CrossPhysicsBatchUniformsGpu cu = cfg.makeCrossPhysicsUniforms( kBatchCount, kCrossPhysAll );

	// Warm-up GPU once
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		runtime.encodeCrossPhysicsBatch( cmd, cu );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Suite 3 GPU warm-up failed" );
	}

	// Steady-state 0-allocation verification for Engine CPU batch + flat GPU memory
	const uint64_t gpuBytesBefore3 = runtime.allocatedGpuBytes();
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		runtime.encodeCrossPhysicsBatch( cmd, cu );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Suite 3 GPU steady-state failed" );
	}
	need( runtime.allocatedGpuBytes() == gpuBytesBefore3, "Suite 3 steady-state GPU memory grew!" );
	uint64_t steadyAllocs = 0u;
	{
		ScopedZeroAllocProbe probe;
		CrossPhysicsOpticCoupler::evaluateBatch( inputs, cpuOut, cu );
		steadyAllocs = probe.allocations();
	}
	need( steadyAllocs == 0u, "Suite 3 cross-physics evaluation had non-zero steady-state C++ allocations!" );

	const auto gpuOut = runtime.crossPhysicsOutSpan( kBatchCount );
	need( gpuOut.size() == kBatchCount, "Suite 3 GPU output span size mismatch" );

	// Verify CPU <-> Metal 3.1 GPU parity < 1e-4 & 0 NaN/Inf across ALL 256 samples (24 floats each)
	float maxParityErr = 0.0f;
	for ( uint32_t i = 0u; i < kBatchCount; ++i ) {
		need( isFiniteCrossOutput( cpuOut[i] ) && isFiniteCrossOutput( gpuOut[i] ),
			  "Non-finite output in CrossPhysicsOpticCoupler!" );
		maxParityErr = std::max( maxParityErr, maxAbsDiffCrossOutput( cpuOut[i], gpuOut[i] ) );
	}
	need( maxParityErr < cfg.maxParityDelta,
		  "CrossPhysicsOpticCoupler CPU <-> Metal 3.1 parity exceeded 1e-4!" );

	// Physical Assertion 1: Thermal Temper-Color Oxidation progression (20C -> 220C straw -> 280C violet -> 310C peacock blue -> 360C grey-blue)
	const auto& t20 = gpuOut[0];
	const auto& t220 = gpuOut[1];
	const auto& t280 = gpuOut[2];
	const auto& t310 = gpuOut[3];
	const auto& t360 = gpuOut[4];
	need( t20.temperReflectanceAndOxideNm.w == 0.0f, "Ambient 20C steel must have 0 thermal oxide growth" );
	need( t20.temperReflectanceAndOxideNm.w < t220.temperReflectanceAndOxideNm.w &&
			  t220.temperReflectanceAndOxideNm.w < t280.temperReflectanceAndOxideNm.w &&
			  t280.temperReflectanceAndOxideNm.w < t310.temperReflectanceAndOxideNm.w &&
			  t310.temperReflectanceAndOxideNm.w < t360.temperReflectanceAndOxideNm.w,
		  "Oxide film thickness must increase strictly monotonically across 20C -> 220C -> 280C -> 310C -> 360C" );
	// 220C straw: red > blue (warm gold); 310C peacock blue: blue > red (hue inversion!)
	need( t220.temperReflectanceAndOxideNm.x > t220.temperReflectanceAndOxideNm.z + 0.05f,
		  "220C straw temper must exhibit warm red-dominant reflectance (R > B)" );
	need( t280.temperReflectanceAndOxideNm.z > t280.temperReflectanceAndOxideNm.y + 0.02f,
		  "280C violet temper must dip green below blue" );
	need( t310.temperReflectanceAndOxideNm.z > t310.temperReflectanceAndOxideNm.x + 0.10f,
		  "310C peacock blue temper must exhibit strong blue-dominant reflectance (B > R)" );

	// Physical Assertion 2: Photoelastic Stress-Fringe Birefringence
	const auto& s0 = gpuOut[5];
	const auto& s1 = gpuOut[6];
	const auto& s2 = gpuOut[7];
	const auto& s3 = gpuOut[8];
	const auto& s4 = gpuOut[9];
	const auto& sExtinct = gpuOut[10];
	need( s0.stressFringeRgbAndRetardance.w == 0.0f && lumaF4( s0.stressFringeRgbAndRetardance ) == 0.0f,
		  "Zero mechanical stress must yield dark crossed-polarizer field (0,0,0)" );
	need( s0.stressFringeRgbAndRetardance.w < s1.stressFringeRgbAndRetardance.w &&
			  s1.stressFringeRgbAndRetardance.w < s2.stressFringeRgbAndRetardance.w &&
			  s2.stressFringeRgbAndRetardance.w < s3.stressFringeRgbAndRetardance.w &&
			  s3.stressFringeRgbAndRetardance.w < s4.stressFringeRgbAndRetardance.w,
		  "Photoelastic retardance must increase strictly monotonically with principal stress difference" );
	need( lumaF4( s1.stressFringeRgbAndRetardance ) > 0.5f,
		  "First-order 1.5 MPa stress must produce bright transmitted birefringence" );
	need( maxAbsDiffF4( s1.stressFringeRgbAndRetardance, s2.stressFringeRgbAndRetardance ) > 0.25f &&
			  maxAbsDiffF4( s2.stressFringeRgbAndRetardance, s3.stressFringeRgbAndRetardance ) > 0.20f,
		  "Higher stress fringe orders must produce distinct rainbow chromatic shifts" );
	need( lumaF4( sExtinct.stressFringeRgbAndRetardance ) < 1.0e-5f,
		  "Polarizer azimuth 0 deg must extinguish stress fringe intensity" );

	// Physical Assertion 3: Acoustic Modal Micro-Ripple Shimmer
	const auto& aZero = gpuOut[11];
	const auto& aPuddleLo = gpuOut[12];
	const auto& aPuddleHi = gpuOut[13];
	const auto& aBlade = gpuOut[14];
	need( aZero.diagnostics.x == 0.0f && aZero.perturbedNormalAndShimmer.w == 0.0f,
		  "Zero acoustic modal amplitude must leave normal unperturbed with 0 shimmer" );
	need( aPuddleLo.diagnostics.x > 0.05f && aPuddleHi.diagnostics.x > aPuddleLo.diagnostics.x,
		  "Acoustic capillary ripples must tilt surface normal monotonically with amplitude" );
	need( aPuddleHi.perturbedNormalAndShimmer.w > aPuddleLo.perturbedNormalAndShimmer.w &&
			  aPuddleLo.perturbedNormalAndShimmer.w > 0.0f,
		  "Acoustic shimmer roughness broadening must increase with modal amplitude" );
	need( aBlade.diagnostics.x > 0.005f && aBlade.perturbedNormalAndShimmer.w > 0.0f,
		  "High-frequency blade modal vibration must perturb normal and shimmer" );
	const float nLen = simd_length( simd_make_float3( aPuddleHi.perturbedNormalAndShimmer.x,
													  aPuddleHi.perturbedNormalAndShimmer.y,
													  aPuddleHi.perturbedNormalAndShimmer.z ) );
	need( std::fabs( nLen - 1.0f ) < 1.0e-5f, "Perturbed acoustic normal must remain unit length" );

	// Physical Assertion 4: Dielectric Corona & Arc UV Emission + Donaldson Fluorescence
	const auto& cHalf = gpuOut[15];
	const auto& cJustBelow = gpuOut[16];
	const auto& cExact = gpuOut[17];
	const auto& cAbove1 = gpuOut[18];
	const auto& cAbove2 = gpuOut[19];
	const auto& cHumid = gpuOut[20];
	const auto& cFluor = gpuOut[21];
	need( cHalf.coronaEmissionAndFluorescence.w == 0.0f && lumaF4( cHalf.coronaEmissionAndFluorescence ) == 0.0f,
		  "Corona must be strictly 0 below breakdown (0.5 * E_b)" );
	need( cJustBelow.coronaEmissionAndFluorescence.w == 0.0f &&
			  lumaF4( cJustBelow.coronaEmissionAndFluorescence ) == 0.0f,
		  "Corona must be strictly 0 just below breakdown (0.99 * E_b)" );
	need( cExact.coronaEmissionAndFluorescence.w == 0.0f &&
			  lumaF4( cExact.coronaEmissionAndFluorescence ) == 0.0f,
		  "Corona must be strictly 0 at exact breakdown threshold (1.00 * E_b)" );
	need( cAbove1.coronaEmissionAndFluorescence.w > 0.0f &&
			  cAbove1.coronaEmissionAndFluorescence.z > cAbove1.coronaEmissionAndFluorescence.x &&
			  cAbove1.coronaEmissionAndFluorescence.x > cAbove1.coronaEmissionAndFluorescence.y,
		  "Super-breakdown corona must emit violet-dominated radiance (B > R > G) + UV" );
	need( cAbove2.coronaEmissionAndFluorescence.z > cAbove1.coronaEmissionAndFluorescence.z * 5.0f,
		  "Corona intensity must grow superlinearly with breakdown excess" );
	need( cHumid.coronaEmissionAndFluorescence.w > 0.0f,
		  "High humidity must lower effective breakdown threshold and trigger corona at 0.90 * E_b" );
	need( cFluor.coronaEmissionAndFluorescence.y > cAbove1.coronaEmissionAndFluorescence.y + 0.25f,
		  "Donaldson UV->visible fluorescence must add measurable cyan-green Stokes radiance" );

	std::printf( "[PASS] Suite 3 (CrossPhysicsOpticCoupler, 256 samples): |CPU-GPU|=%.2e (<1e-4), "
				 "Oxide(220C=%.1fnm straw -> 310C=%.1fnm blue), FringeOrder(3.14MPa=%.2f), "
				 "RippleTilt=%.3frad, Corona(<=Eb=0, 1.25Eb=%.2fB, +Fluor=%.2fG), allocs=%llu\n",
				 double( maxParityErr ), double( t220.temperReflectanceAndOxideNm.w ),
				 double( t310.temperReflectanceAndOxideNm.w ), double( s2.diagnostics.y ),
				 double( aPuddleHi.diagnostics.x ), double( cAbove1.coronaEmissionAndFluorescence.z ),
				 double( cFluor.coronaEmissionAndFluorescence.y ),
				 static_cast<unsigned long long>( steadyAllocs ) );
}

// ============================================================================
// Suite 4: End-to-End Integrated TBDR SER + VFT + Inline RT + Cross-Physics Frame
// ============================================================================

void runSuite4IntegratedEndToEndFrame( id<MTLCommandQueue> queue,
									   const TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig& cfg,
									   TbdrWaveCompactionSerMetalRuntime& runtime ) {
	const std::array<simd_float4, 4> occVerts = {
		simd_make_float4( -20.0f, -20.0f, 1.8f, 1.0f ),
		simd_make_float4( -0.5f, -20.0f, 1.8f, 1.0f ),
		simd_make_float4( -0.5f, 20.0f, 1.8f, 1.0f ),
		simd_make_float4( -20.0f, 20.0f, 1.8f, 1.0f ),
	};
	const std::array<uint32_t, 6> occIndices = { 0u, 1u, 2u, 0u, 2u, 3u };
	std::string errStr;
	need( runtime.buildOcclusionBlas( queue, occVerts, occIndices, &errStr ),
		  "Suite 4 BLAS build failed: " + errStr );
	const CpuTriangleOccluder cpuOccluder{ occVerts, occIndices };

	const auto materials = buildCanonicalMaterialTable();
	std::vector<CrossPhysicsOpticalInputGpu> crossInputs( 4u );
	// 0: 310C peacock-blue tempered blade
	crossInputs[0] = CrossPhysicsOpticCoupler::makeNeutralInput();
	crossInputs[0].couplingMask = kCrossPhysThermalTemper;
	crossInputs[0].peakTemperatureC = 310.0f;
	crossInputs[0].thermalDwellSec = 60.0f;
	// 1: Photoelastic stressed glass under 3.14 MPa
	crossInputs[1] = CrossPhysicsOpticCoupler::makeNeutralInput();
	crossInputs[1].couplingMask = kCrossPhysPhotoelasticStress;
	crossInputs[1].principalStressDiffPa = 3.14e6f;
	// 2: Acoustic vibrating puddle (40 um, 440 Hz)
	crossInputs[2] = CrossPhysicsOpticCoupler::makeNeutralInput();
	crossInputs[2].couplingMask = kCrossPhysAcousticRipple;
	crossInputs[2].modalDisplacementM = 4.0e-5f;
	crossInputs[2].modalFrequencyHz = 440.0f;
	// 3: Super-breakdown dielectric corona + Donaldson fluorescence
	crossInputs[3] = CrossPhysicsOpticCoupler::makeNeutralInput();
	crossInputs[3].couplingMask = kCrossPhysDielectricCorona;
	crossInputs[3].electricFieldVm = 4.2e6f;
	crossInputs[3].fluorescenceQuantumYield = 0.75f;

	const uint32_t w = 64u;
	const uint32_t h = 64u;
	const uint32_t total = w * h;
	std::vector<VisBufferSampleGpu> vis( total );
	for ( uint32_t py = 0u; py < h; ++py ) {
		for ( uint32_t px = 0u; px < w; ++px ) {
			const uint32_t cls = hash2d( px + 5u, py + 9u ) % kSerVftArchetypeCount;
			const float fx = ( static_cast<float>( px ) + 0.5f ) / static_cast<float>( w ) * 6.0f - 3.0f;
			const float fy = ( static_cast<float>( py ) + 0.5f ) / static_cast<float>( h ) * 6.0f - 3.0f;
			VisBufferSampleGpu s{};
			s.worldPosAndDepth = simd_make_float4( fx, fy, 0.0f, 0.5f );
			s.normalAndRoughness = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.22f );
			s.tangentAndAnisotropy = simd_make_float4( 1.0f, 0.0f, 0.0f, 0.6f );
			s.materialClassId = cls;
			s.materialSlotId = cls;
			s.flags = kVisSampleFlagValid | kVisSampleFlagReceiveShadow | kVisSampleFlagCrossPhysics;
			s.crossPhysicsIdx = ( px + py ) % 4u;
			vis[py * w + px] = s;
		}
	}

	need( runtime.prepareBuffers( w, h, static_cast<uint32_t>( materials.size() ),
								  static_cast<uint32_t>( crossInputs.size() ), &errStr ),
		  "Suite 4 prepareBuffers failed: " + errStr );
	runtime.uploadSceneData( vis, materials, crossInputs );

	TbdrWaveCompactionSerCpuEngine cpu;
	cpu.prepare( cfg, w, h );

	WaveCompactionUniformsGpu uBase =
		makeDefaultUniforms( cfg, w, h, kSerVftArchetypeCount, static_cast<uint32_t>( materials.size() ),
							 static_cast<uint32_t>( crossInputs.size() ) );
	uBase.flags &= ~kSerFlagEnableCrossPhysics;
	WaveCompactionUniformsGpu uCoupled = uBase;
	uCoupled.flags |= kSerFlagEnableCrossPhysics;
	const CrossPhysicsBatchUniformsGpu cu =
		cfg.makeCrossPhysicsUniforms( static_cast<uint32_t>( crossInputs.size() ), kCrossPhysAll );

	// Baseline frame (no cross-physics coupling)
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		runtime.encodeCompactedPipeline( cmd, uBase, cu );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Suite 4 baseline frame failed" );
	}
	const std::vector<simd_float4> baselineCopy( runtime.compactedShadedSpan().begin(),
												 runtime.compactedShadedSpan().end() );

	// Coupled frame (all 4 physics couplings live inside VFT + RT wave shading)
	const uint64_t gpuBytesBefore4 = runtime.allocatedGpuBytes();
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		runtime.encodeCompactedPipeline( cmd, uCoupled, cu );
		runtime.encodeNaiveReference( cmd, uCoupled, cu );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Suite 4 coupled frame failed" );
	}
	need( runtime.allocatedGpuBytes() == gpuBytesBefore4, "Suite 4 steady-state GPU memory grew!" );
	uint64_t steadyAllocs = 0u;
	{
		ScopedZeroAllocProbe probe;
		cpu.executeCompactedPipeline( uCoupled, vis, materials, crossInputs, cu, &cpuOccluder );
		steadyAllocs = probe.allocations();
	}
	need( steadyAllocs == 0u, "Suite 4 integrated coupled frame had non-zero steady-state C++ allocations!" );

	const PixelBijectionReport bij =
		verifyPixelBijection( runtime.compactedQueueSpan(), runtime.visitCountsSpan(), w, h,
							  cpu.scratchSeen() );
	need( bij.exactBijection, "Suite 4 pixel bijection failed!" );

	const auto gpuCoupled = runtime.compactedShadedSpan();
	const auto gpuNaive = runtime.naiveShadedSpan();
	const auto cpuCoupled = cpu.compactedShaded();

	float maxCompVsNaive = 0.0f;
	float maxGpuVsCpu = 0.0f;
	float maxCouplingImpact = 0.0f;
	for ( uint32_t i = 0u; i < total; ++i ) {
		need( isFiniteF4( gpuCoupled[i] ), "Suite 4 non-finite pixel!" );
		maxCompVsNaive = std::max( maxCompVsNaive, maxAbsDiffF4( gpuCoupled[i], gpuNaive[i] ) );
		maxCouplingImpact = std::max( maxCouplingImpact, maxAbsDiffF4( gpuCoupled[i], baselineCopy[i] ) );
		const float fx = vis[i].worldPosAndDepth.x;
		if ( std::fabs( fx - ( -0.5f ) ) > 0.2f ) {
			maxGpuVsCpu = std::max( maxGpuVsCpu, maxAbsDiffF4( gpuCoupled[i], cpuCoupled[i] ) );
		}
	}
	need( maxCompVsNaive < 1.0e-5f, "Suite 4 coupled compacted vs naive mismatch!" );
	need( maxGpuVsCpu < cfg.maxParityDelta, "Suite 4 coupled GPU vs CPU oracle mismatch!" );
	need( maxCouplingImpact > 0.5f, "Live cross-physics couplings must visibly transform shaded radiance!" );

	std::printf( "[PASS] Suite 4 (End-to-End Integrated SER+VFT+RT+CrossPhysics): Bijection=%u/%u, "
				 "|Comp-Naive|=%.2e, |GPU-CPU|=%.2e, maxCouplingDelta=%.3f, allocs=%llu\n",
				 bij.visitedCount, total, double( maxCompVsNaive ), double( maxGpuVsCpu ),
				 double( maxCouplingImpact ), static_cast<unsigned long long>( steadyAllocs ) );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "No Metal GPU device available" );
			need( [gpu supportsRaytracing], "Metal GPU device does not support Hardware Raytracing" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "Unable to create MTLCommandQueue" );

			const std::filesystem::path root = locateOrraMetalRoot();
			std::printf( "=== OrraShader Wave 4D: TbdrWaveCompactionSerAndCrossPhysicsOpticsTest ===\n" );
			std::printf( "GPU: %s | OrraMetal root: %s\n", gpu.name.UTF8String, root.c_str() );

			TbdrWaveCompactionSerMetalRuntime runtime;
			const auto cfg = runSuite0ConfigAndCompile( gpu, queue, root, runtime );
			runSuite1WaveCompactionAndBijection( queue, cfg, runtime );
			runSuite2VftAndInlineRtShadows( queue, cfg, runtime );
			runSuite3CrossPhysicsOptics( queue, cfg, runtime );
			runSuite4IntegratedEndToEndFrame( queue, cfg, runtime );

			std::printf( "ALL TbdrWaveCompactionSerAndCrossPhysicsOpticsTest SUITES PASSED.\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "[FATAL] %s\n", ex.what() );
			return 1;
		}
	}
}
