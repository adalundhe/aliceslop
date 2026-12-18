// Live Apple Silicon Metal 3.1 GPU + C++20 CPU Verification Suite for
// Volumetric Energy Beams, Branched Fractal Lightning, Hex-Lattice Fresnel Forcefields,
// Persistent OBB-Projected Species-Aged Fluid/Impact Decals & Friedlander Shockwave / Heat-Haze Distortion:
//   Suite 0: Shared GPU POD ABI, Strict Mirrored JSON Config, Negative Controls & Opt-In Zero-Cost
//   Suite 1: Analytical Volumetric Capsule/Cone Beams (Axis Peak > Off-Axis Falloff, Cone Width, Depth
//   Occlusion, CPU==GPU) Suite 2: Branched Fractal Lightning/Plasma Arcs (Start-to-Target Continuity, Fork
//   Decay, Live GPU Glow) Suite 3: Hex-Lattice Fresnel Forcefield (Grazing Limb Intensification, Expanding
//   Damped Impact Ripples, Integrity Crack Flicker) Suite 4: OBB Projected Persistent Decals (Strict Inside-Box
//   Clipping, Normal Rejection, LiquidSpecies Blood Aging Darkening,
//            Water Evaporation, Oil/Scorch Persistence, Bullet-Hole/Footprint, Zero-Alloc LRU Ring Wraparound)
//   Suite 5: Friedlander Shockwave UV Refraction Radial Symmetry, Thermal Heat-Haze Shimmer & PhysicalFieldBus
//   Integration Suite 6: Zero Steady-State Heap Allocations Across 20 Full Simulation + LRU + FieldBus + Upload
//   Frames

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#include "Engine/Render/VFX/VolumetricBeamsAndFluidDecals.hpp"

#include <algorithm>
#include <array>
#include <atomic>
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
#include <stdexcept>
#include <string>
#include <string_view>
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

using namespace engine::core;
using namespace engine::core::fields;
using namespace engine::render::vfx;

void need( bool ok, std::string_view msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full( msg );
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

float luminanceRec709( simd_float3 rgb ) noexcept {
	return 0.2126f * rgb.x + 0.7152f * rgb.y + 0.0722f * rgb.z;
}

float luminanceRec709( simd_float4 rgba ) noexcept {
	return 0.2126f * rgba.x + 0.7152f * rgba.y + 0.0722f * rgba.z;
}

bool finiteF2( simd_float2 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y );
}

bool finiteF4( simd_float4 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ) && std::isfinite( v.w );
}

std::filesystem::path resolveOrraRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::exists( cur / "OrraMetal/Engine/Render/VFX/VolumetricBeamsAndFluidDecals.metal",
									  ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::exists( cur / "Engine/Render/VFX/VolumetricBeamsAndFluidDecals.metal", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return std::filesystem::path( "OrraMetal" );
}

std::string readTextFile( const std::filesystem::path& path ) {
	std::ifstream file( path );
	need( bool( file ), "Unable to open file: " + path.string() );
	return std::string{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
}

std::string stripPragmaOnce( std::string s ) {
	const std::string tag = "#pragma once";
	size_t pos = s.find( tag );
	while ( pos != std::string::npos ) {
		const size_t eol = s.find( '\n', pos );
		s.erase( pos, ( eol == std::string::npos ) ? ( s.size() - pos ) : ( eol - pos + 1u ) );
		pos = s.find( tag );
	}
	return s;
}

id<MTLLibrary> compileVfxLibraryStrict( id<MTLDevice> gpu ) {
	const std::filesystem::path root = resolveOrraRoot();
	std::string src;
	src += stripPragmaOnce( readTextFile( root / "Engine/Color/SpectralOptics.h" ) ) + "\n";
	src += stripPragmaOnce( readTextFile( root / "Engine/Physics/Thermo/LiquidSpecies.h" ) ) + "\n";
	src += stripPragmaOnce( readTextFile( root / "Engine/Core/PhysicalFieldBus.h" ) ) + "\n";
	src += stripPragmaOnce( readTextFile( root / "Engine/Render/VFX/VolumetricBeamsAndFluidDecals.h" ) ) + "\n";
	src += stripPragmaOnce( readTextFile( root / "Engine/Render/VFX/VolumetricBeamsAndFluidDecals.metal" ) ) +
		   "\n";

	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;

	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, "Metal shader compile failed for VolumetricBeamsAndFluidDecals.metal", err );
	need( err == nil, "Metal shader emitted compiler warning (-Werror) for VolumetricBeamsAndFluidDecals.metal",
		  err );
	return lib;
}

VolumetricBeamsAndFluidDecalsConfig makeTestConfig( uint32_t width, uint32_t height,
													uint32_t maxDecals = 64u ) {
	VolumetricBeamsAndFluidDecalsConfig cfg{};
	cfg.enabled = true;
	cfg.screenWidth = width;
	cfg.screenHeight = height;
	cfg.maxPersistentDecals = maxDecals;
	return cfg;
}

// ----------------------------------------------------------------------------
// Suite 0: ABI, Strict Mirrored JSON Config, Negative Controls & Opt-In Zero-Cost
// ----------------------------------------------------------------------------
void testConfigAbiAndZeroCost( id<MTLDevice> gpu, id<MTLLibrary> lib ) {
	static_assert( sizeof( VolumetricBeamGpu ) == 64u && alignof( VolumetricBeamGpu ) == 16u );
	static_assert( sizeof( LightningSegmentGpu ) == 64u && alignof( LightningSegmentGpu ) == 16u );
	static_assert( sizeof( ForcefieldDomeGpu ) == 80u && alignof( ForcefieldDomeGpu ) == 16u );
	static_assert( sizeof( ForcefieldRippleGpu ) == 64u && alignof( ForcefieldRippleGpu ) == 16u );
	static_assert( sizeof( ProjectedDecalGpu ) == 128u && alignof( ProjectedDecalGpu ) == 16u );
	static_assert( sizeof( ShockwaveRingGpu ) == 64u && alignof( ShockwaveRingGpu ) == 16u );
	static_assert( sizeof( ThermalHazeVolumeGpu ) == 64u && alignof( ThermalHazeVolumeGpu ) == 16u );
	static_assert( sizeof( VfxFrameUniforms ) == 112u && alignof( VfxFrameUniforms ) == 16u );

	ConfigRegistry reg;
	auto cfgRes = VolumetricBeamsAndFluidDecalsConfig::loadDefaultConfig( reg );
	need( bool( cfgRes ), "Failed loading volumetric_beams_and_fluid_decals_config.json: " +
							  ( cfgRes ? std::string{} : cfgRes.error().format() ) );
	const VolumetricBeamsAndFluidDecalsConfig& cfg = *cfgRes.value();
	need( cfg.enabled, "Expected default enabled == true" );
	need( cfg.screenWidth == 1280u && cfg.screenHeight == 720u, "Unexpected default screen dimensions" );
	need( cfg.maxPersistentDecals == 512u, "Unexpected default max_persistent_decals" );
	need( cfg.lightningSubdivisionDepth == 4u && cfg.lightningMaxForkDepth == 2u,
		  "Unexpected lightning defaults" );
	need( std::fabs( cfg.decalDefaultNormalFadeCos - 0.25f ) < 1e-5f,
		  "Unexpected decal_default_normal_fade_cos" );
	need( cfg.strictZeroAllocSteadyState, "Expected strict_zero_alloc_steady_state == true" );

	const std::string baseJson = R"({
		"schema_version": 1,
		"enabled": true,
		"screen_width": 64,
		"screen_height": 64,
		"max_volumetric_beams": 16,
		"max_lightning_segments": 256,
		"max_forcefield_domes": 8,
		"max_forcefield_ripples": 16,
		"max_persistent_decals": 32,
		"max_shockwave_rings": 8,
		"max_thermal_haze_volumes": 8,
		"beam_default_halo_scale": 3.5,
		"beam_default_core_falloff": 2.0,
		"lightning_subdivision_depth": 4,
		"lightning_max_fork_depth": 2,
		"lightning_jitter_ratio": 0.22,
		"lightning_fork_probability": 0.35,
		"lightning_fork_intensity_decay": 0.55,
		"lightning_fork_radius_decay": 0.62,
		"forcefield_default_hex_scale": 14.0,
		"forcefield_default_fresnel_power": 3.0,
		"forcefield_ripple_wave_number": 18.0,
		"forcefield_ripple_angular_freq": 24.0,
		"forcefield_ripple_damping": 2.2,
		"decal_default_normal_fade_cos": 0.25,
		"decal_default_edge_softness": 0.15,
		"decal_base_evaporation_rate_per_s": 0.0015,
		"decal_ambient_temp_c": 20.0,
		"decal_relative_humidity": 0.50,
		"shockwave_default_refraction_uv": 0.025,
		"shockwave_friedlander_decay_b": 1.6,
		"heat_haze_default_refraction_uv": 0.008,
		"strict_zero_alloc_steady_state": true
	})";

	// Positive memory parse
	auto okMem = reg.loadFromMemory<VolumetricBeamsAndFluidDecalsConfig>( "Test/VbfdValid", baseJson );
	need( bool( okMem ), "Expected valid in-memory config to pass" );

	// Negative 1: Unknown key rejected loudly
	std::string badUnknown = baseJson;
	const size_t closePos = badUnknown.rfind( '}' );
	badUnknown.insert( closePos, R"(, "typo_unknown_knob": 42)" );
	auto resUnknown = reg.loadFromMemory<VolumetricBeamsAndFluidDecalsConfig>( "Test/VbfdUnknown", badUnknown );
	need( !resUnknown && resUnknown.error().code == ConfigErrorCode::UnknownKey,
		  "Config failed to reject unknown key" );

	// Negative 2: Schema version mismatch
	std::string badSchema = baseJson;
	{
		const std::string needle = "\"schema_version\": 1";
		badSchema.replace( badSchema.find( needle ), needle.size(), "\"schema_version\": 2" );
	}
	auto resSchema = reg.loadFromMemory<VolumetricBeamsAndFluidDecalsConfig>( "Test/VbfdSchema", badSchema );
	need( !resSchema && resSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
		  "Config failed to reject wrong schema_version" );

	// Negative 3: Out-of-range humidity (> 1.0)
	std::string badRange = baseJson;
	{
		const std::string needle = "\"decal_relative_humidity\": 0.50";
		badRange.replace( badRange.find( needle ), needle.size(), "\"decal_relative_humidity\": 1.50" );
	}
	auto resRange = reg.loadFromMemory<VolumetricBeamsAndFluidDecalsConfig>( "Test/VbfdRange", badRange );
	need( !resRange && resRange.error().code == ConfigErrorCode::RangeViolation,
		  "Config failed to reject decal_relative_humidity > 1.0" );

	// Negative 4: Cross-field violation (max_lightning_segments < 2^subdivision_depth)
	std::string badCross = baseJson;
	{
		const std::string needle = "\"max_lightning_segments\": 256";
		badCross.replace( badCross.find( needle ), needle.size(), "\"max_lightning_segments\": 8" );
	}
	auto resCross = reg.loadFromMemory<VolumetricBeamsAndFluidDecalsConfig>( "Test/VbfdCross", badCross );
	need( !resCross && resCross.error().code == ConfigErrorCode::RangeViolation,
		  "Config failed to reject max_lightning_segments < (1 << lightning_subdivision_depth)" );

	// Negative 5: Type mismatch
	std::string badType = baseJson;
	{
		const std::string needle = "\"enabled\": true";
		badType.replace( badType.find( needle ), needle.size(), "\"enabled\": \"yes\"" );
	}
	auto resType = reg.loadFromMemory<VolumetricBeamsAndFluidDecalsConfig>( "Test/VbfdType", badType );
	need( !resType && resType.error().code == ConfigErrorCode::TypeMismatch,
		  "Config failed to reject non-bool enabled" );

	// Opt-in zero-cost when disabled
	VolumetricBeamsAndFluidDecalsConfig offCfg = cfg;
	offCfg.enabled = false;
	VolumetricBeamsAndFluidDecalsSystem offSys( offCfg );
	VolumetricBeamsAndFluidDecalsGpu offGpu;
	std::string errStr;
	need( offGpu.initialize( gpu, lib, offCfg, &errStr ),
		  "Disabled GPU init should succeed as zero-cost no-op" );
	need( !offSys.isEnabled() && !offGpu.isEnabled(), "Disabled instances must report isEnabled() == false" );
	need( offSys.allocatedPoolBytes() == 0u, "Disabled CPU system must allocate 0 pool bytes" );
	need( offGpu.gpuAllocatedBytes() == 0u, "Disabled GPU driver must allocate 0 VRAM bytes" );
	{
		ScopedZeroAllocProbe probe;
		need( offSys.addVolumetricBeam( { 0, 0, 0 }, 0.1f, { 1, 0, 0 }, 0.1f, { 1, 1, 1 }, 5.0f ) ==
				  kVfxInvalidIndex,
			  "Disabled beam spawn must return invalid index" );
		offSys.step( 0.016f );
		offGpu.uploadFromSystem( offSys );
		need( probe.allocations() == 0u, "Disabled opt-in path must execute 0 allocations" );
	}
	std::printf( "[PASS] Suite 0: ABI + Mirrored Config + 5 Negative Controls + Opt-In Zero-Cost (0 B)\n" );
}

// ----------------------------------------------------------------------------
// Suite 1: Analytical Volumetric Capsule / Cone Beams (GPU + CPU Parity)
// ----------------------------------------------------------------------------
void testVolumetricBeamsGpu( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue ) {
	constexpr uint32_t W = 64u;
	constexpr uint32_t H = 64u;
	const auto cfg = makeTestConfig( W, H );

	VolumetricBeamsAndFluidDecalsSystem sys( cfg );
	VolumetricBeamsAndFluidDecalsGpu renderer;
	std::string errStr;
	need( renderer.initialize( gpu, lib, cfg, &errStr ), "GPU init failed: " + errStr );

	// Horizontal tapered cone beam at y = 4.0m: narrower at x = -1.5m (r=0.10), wider at x = +1.5m (r=0.26)
	const uint32_t beamIdx = sys.addVolumetricBeam(
		simd_make_float3( -1.5f, 4.0f, 0.0f ), 0.10f, simd_make_float3( 1.5f, 4.0f, 0.0f ), 0.26f,
		simd_make_float3( 0.35f, 0.75f, 1.0f ), 10.0f, 4.0f, 2.0f, 0.8f, 0.25f );
	need( beamIdx == 0u, "Expected beam index 0" );

	VfxCameraParams cam{};
	cam.positionM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	cam.forward = simd_make_float3( 0.0f, 1.0f, 0.0f );
	cam.right = simd_make_float3( 1.0f, 0.0f, 0.0f );
	cam.up = simd_make_float3( 0.0f, 0.0f, 1.0f );
	cam.tanHalfFovY = 0.5f;
	cam.aspectRatio = 1.0f;

	renderer.uploadFromSystem( sys );
	const VfxFrameUniforms uniforms = sys.makeFrameUniforms( cam, W, H, kVfxFrameFlagWriteLinearReadback );

	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		renderer.encodeBeamsAndLightning( cmd, uniforms );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Beams command buffer failed" );
	}

	const auto hdr = renderer.beamHdrReadback();
	need( hdr.size() == W * H, "Unexpected beam readback size" );
	for ( const simd_float4& px : hdr ) {
		need( finiteF4( px ) && px.x >= 0.0f && px.y >= 0.0f && px.z >= 0.0f,
			  "NaN/Inf/negative in beam HDR output" );
	}

	// Verify peak luminance directly on axis (row 31/32) > off-axis monotonic falloff
	const uint32_t cx = W / 2u;
	const float lumAxis =
		std::max( luminanceRec709( hdr[31u * W + cx] ), luminanceRec709( hdr[32u * W + cx] ) );
	const float lumOff4 = luminanceRec709( hdr[36u * W + cx] );
	const float lumOff12 = luminanceRec709( hdr[44u * W + cx] );
	const float lumOff24 = luminanceRec709( hdr[56u * W + cx] );
	need( lumAxis > 4.0f, "Expected strong volumetric beam axis luminance" );
	need( lumAxis > lumOff4 * 1.25f && lumOff4 > lumOff12 * 1.5f && lumOff12 > lumOff24 * 1.2f,
		  "Volumetric beam luminance must decay strictly from axis to off-axis halo" );

	// Verify cone tapering: wider +X end integrates more vertical energy than narrower -X end
	float colEnergyLeft = 0.0f;
	float colEnergyRight = 0.0f;
	for ( uint32_t y = 0u; y < H; ++y ) {
		colEnergyLeft += luminanceRec709( hdr[y * W + 16u] );
		colEnergyRight += luminanceRec709( hdr[y * W + 48u] );
	}
	need( colEnergyRight > colEnergyLeft * 1.4f, "Tapered cone beam wider end (+X) must integrate strictly "
												 "higher vertical energy than narrow end (-X)" );

	// Verify exact CPU vs GPU analytical scalar parity on axis & off-axis pixels
	const VolumetricBeamGpu b = sys.beams()[0];
	for ( uint32_t row : { 32u, 38u, 46u } ) {
		const float uCoord = ( static_cast<float>( cx ) + 0.5f ) / static_cast<float>( W );
		const float vCoord = ( static_cast<float>( row ) + 0.5f ) / static_cast<float>( H );
		const float ndcX = uCoord * 2.0f - 1.0f;
		const float ndcY = 1.0f - vCoord * 2.0f;
		const simd_float3 rayDir = simd_normalize( cam.forward + cam.right * ( ndcX * cam.tanHalfFovY ) +
												   cam.up * ( ndcY * cam.tanHalfFovY ) );
		const float cpuScalar = vfx_math::evalVolumetricBeamScalar( cam.positionM, rayDir, cam.maxRayDistM, b );
		const float gpuScalar = hdr[row * W + cx].w;
		const float relErr = std::fabs( gpuScalar - cpuScalar ) / std::max( 1.0f, std::fabs( cpuScalar ) );
		need( relErr < 1.0e-3f, "CPU vs GPU volumetric beam parity exceeded 1e-3" );
	}

	// Verify depth occlusion: place opaque wall at z = 2.0m covering left half (x < 32), infinite on right half
	std::vector<float> depth( W * H, 0.0f );
	for ( uint32_t y = 0u; y < H; ++y ) {
		for ( uint32_t x = 0u; x < W / 2u; ++x ) {
			depth[y * W + x] = 2.0f;
		}
	}
	renderer.uploadSceneDepth( depth );
	const VfxFrameUniforms occUniforms =
		sys.makeFrameUniforms( cam, W, H, kVfxFrameFlagWriteLinearReadback | kVfxFrameFlagUseDepthOcclusion );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		renderer.encodeBeamsAndLightning( cmd, occUniforms );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	const float lumOccluded = luminanceRec709( renderer.beamHdrReadback()[32u * W + 16u] );
	const float lumUnoccluded = luminanceRec709( renderer.beamHdrReadback()[32u * W + 48u] );
	need( lumOccluded < lumUnoccluded * 0.15f, "Depth occlusion must strongly attenuate occluded beam half" );

	std::printf( "[PASS] Suite 1: Volumetric Beam GPU (axis=%.2f > off4=%.2f > off12=%.2f > off24=%.2f, "
				 "coneR/L=%.2f, occ=%.3f)\n",
				 lumAxis, lumOff4, lumOff12, lumOff24, colEnergyRight / std::max( colEnergyLeft, 1e-4f ),
				 lumOccluded / std::max( lumUnoccluded, 1e-4f ) );
}

// ----------------------------------------------------------------------------
// Suite 2: Branched Fractal Lightning / Plasma Arcs
// ----------------------------------------------------------------------------
void testBranchedLightningGpu( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue ) {
	constexpr uint32_t W = 64u;
	constexpr uint32_t H = 64u;
	auto cfg = makeTestConfig( W, H );
	cfg.lightningSubdivisionDepth = 4u;
	cfg.lightningMaxForkDepth = 2u;
	cfg.lightningForkProbability = 0.65f;

	VolumetricBeamsAndFluidDecalsSystem sys( cfg );
	VolumetricBeamsAndFluidDecalsGpu renderer;
	std::string errStr;
	need( renderer.initialize( gpu, lib, cfg, &errStr ), "GPU init failed: " + errStr );

	BranchedLightningDesc desc{};
	desc.startPosM = simd_make_float3( -1.6f, 4.5f, -0.4f );
	desc.endPosM = simd_make_float3( 1.6f, 4.5f, 0.4f );
	desc.colorHdr = simd_make_float3( 0.55f, 0.80f, 1.0f );
	desc.baseRadiusM = 0.045f;
	desc.baseIntensity = 15.0f;
	desc.lifetimeSec = 0.40f;
	desc.seed = 2026u;

	const uint32_t totalSegs = sys.spawnBranchedLightning( desc );
	const auto segs = sys.lightningSegments();
	need( totalSegs == segs.size() && totalSegs > 16u,
		  "Expected 16 leader segments plus recursive fractal forks" );

	// Verify exact start->target polyline continuity of leader chain
	constexpr uint32_t kLeaderCount = 16u;
	const simd_float3 firstStart = simd_make_float3( segs[0].startPosAndRadius.x, segs[0].startPosAndRadius.y,
													 segs[0].startPosAndRadius.z );
	const simd_float3 lastEnd = simd_make_float3( segs[kLeaderCount - 1u].endPosAndIntensity.x,
												  segs[kLeaderCount - 1u].endPosAndIntensity.y,
												  segs[kLeaderCount - 1u].endPosAndIntensity.z );
	need( simd_length( firstStart - desc.startPosM ) < 1e-5f, "Leader start must match exact bolt start" );
	need( simd_length( lastEnd - desc.endPosM ) < 1e-5f, "Leader end must match exact bolt target" );

	float maxGap = 0.0f;
	for ( uint32_t i = 0u; i + 1u < kLeaderCount; ++i ) {
		need( ( segs[i].flags & kLightningFlagLeader ) != 0u && segs[i].generation == 0u,
			  "First 16 segments must be generation-0 leaders" );
		const simd_float3 pEnd{ segs[i].endPosAndIntensity.x, segs[i].endPosAndIntensity.y,
								segs[i].endPosAndIntensity.z };
		const simd_float3 pNextStart{ segs[i + 1u].startPosAndRadius.x, segs[i + 1u].startPosAndRadius.y,
									  segs[i + 1u].startPosAndRadius.z };
		maxGap = std::max( maxGap, simd_length( pEnd - pNextStart ) );
	}
	need( maxGap < 1e-5f, "Branched lightning leader chain must have zero continuity gaps" );

	// Verify forks have generation >= 1, valid parent index, smaller radius & lower initial intensity
	uint32_t forkCount = 0u;
	for ( uint32_t i = kLeaderCount; i < totalSegs; ++i ) {
		need( segs[i].generation >= 1u, "Fork segment must have generation >= 1" );
		need( segs[i].parentSegmentIdx < totalSegs, "Fork segment must reference valid parent segment" );
		need( segs[i].startPosAndRadius.w < desc.baseRadiusM, "Fork radius must decay below leader radius" );
		need( segs[i].endPosAndIntensity.w < desc.baseIntensity,
			  "Fork intensity must decay below leader intensity" );
		++forkCount;
	}
	need( forkCount >= 4u, "Expected multiple recursive fractal fork segments" );

	// Live GPU plasma arc render
	VfxCameraParams cam{};
	cam.positionM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	cam.forward = simd_make_float3( 0.0f, 1.0f, 0.0f );
	cam.right = simd_make_float3( 1.0f, 0.0f, 0.0f );
	cam.up = simd_make_float3( 0.0f, 0.0f, 1.0f );
	cam.tanHalfFovY = 0.55f;
	cam.aspectRatio = 1.0f;

	renderer.uploadFromSystem( sys );
	const VfxFrameUniforms uniforms = sys.makeFrameUniforms( cam, W, H, kVfxFrameFlagWriteLinearReadback );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		renderer.encodeBeamsAndLightning( cmd, uniforms );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	float peakLum = 0.0f;
	uint32_t litPixels = 0u;
	for ( const simd_float4& px : renderer.beamHdrReadback() ) {
		need( finiteF4( px ), "NaN/Inf in lightning GPU output" );
		const float l = luminanceRec709( px );
		peakLum = std::max( peakLum, l );
		if ( l > 0.25f ) {
			++litPixels;
		}
	}
	need( peakLum > 5.0f && litPixels > 40u, "Expected bright continuous lightning plasma luminance on GPU" );

	// Advance time and verify fork intensity decays faster than leader
	const float initLeaderInt = segs[0].endPosAndIntensity.w;
	const float initForkInt = segs[kLeaderCount].endPosAndIntensity.w;
	sys.step( 0.12f );
	const auto segsAfter = sys.lightningSegments();
	need( segsAfter.size() > kLeaderCount, "Expected lightning segments still alive at t=0.12s" );
	const float leaderKeepRatio = segsAfter[0].endPosAndIntensity.w / initLeaderInt;
	const float forkKeepRatio = segsAfter[kLeaderCount].endPosAndIntensity.w / initForkInt;
	need( leaderKeepRatio < 0.85f && forkKeepRatio < leaderKeepRatio,
		  "Fractal forks must decay faster than primary leader channel" );

	std::printf( "[PASS] Suite 2: Branched Lightning GPU (segs=%u, forks=%u, maxGap=%.2e, peakLum=%.2f, "
				 "leaderKeep=%.2f > forkKeep=%.2f)\n",
				 totalSegs, forkCount, maxGap, peakLum, leaderKeepRatio, forkKeepRatio );
}

// ----------------------------------------------------------------------------
// Suite 3: Hex-Lattice Fresnel Forcefield & Expanding Damped Impact Ripples
// ----------------------------------------------------------------------------
void testForcefieldAndRipplesGpu( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue ) {
	constexpr uint32_t W = 64u;
	constexpr uint32_t H = 64u;
	const auto cfg = makeTestConfig( W, H );

	VolumetricBeamsAndFluidDecalsSystem sys( cfg );
	VolumetricBeamsAndFluidDecalsGpu renderer;
	std::string errStr;
	need( renderer.initialize( gpu, lib, cfg, &errStr ), "GPU init failed: " + errStr );

	const uint32_t domeIdx = sys.spawnForcefieldDome( simd_make_float3( 0.0f, 5.0f, 0.0f ), 1.5f,
													  simd_make_float3( 0.20f, 0.65f, 1.0f ), 1.0f, 12.0f, 3.0f,
													  0.18f, 18.0f, 0.015f, 7u );
	need( domeIdx == 0u, "Expected forcefield dome index 0" );

	VfxCameraParams cam{};
	cam.positionM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	cam.forward = simd_make_float3( 0.0f, 1.0f, 0.0f );
	cam.right = simd_make_float3( 1.0f, 0.0f, 0.0f );
	cam.up = simd_make_float3( 0.0f, 0.0f, 1.0f );
	cam.tanHalfFovY = 0.50f;
	cam.aspectRatio = 1.0f;

	auto dispatchShield = [&]() {
		renderer.uploadFromSystem( sys );
		const VfxFrameUniforms uniforms = sys.makeFrameUniforms( cam, W, H, kVfxFrameFlagWriteLinearReadback );
		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			renderer.encodeForcefields( cmd, uniforms );
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "Forcefield command buffer failed" );
		}
	};

	// 3A. Pristine baseline: Fresnel grazing edge intensification + hex lattice
	dispatchShield();
	std::vector<float> baseLum( W * H, 0.0f );
	double centerSum = 0.0;
	uint32_t centerCnt = 0u;
	double limbSum = 0.0;
	uint32_t limbCnt = 0u;
	float maxRefract = 0.0f;

	const auto shieldBase = renderer.shieldHdrReadback();
	const auto uvBase = renderer.shieldUvRefractReadback();
	for ( uint32_t y = 0u; y < H; ++y ) {
		for ( uint32_t x = 0u; x < W; ++x ) {
			const uint32_t idx = y * W + x;
			need( finiteF4( shieldBase[idx] ) && finiteF2( uvBase[idx] ), "NaN/Inf in forcefield output" );
			const float lum = luminanceRec709( shieldBase[idx] );
			baseLum[idx] = lum;
			maxRefract = std::max( maxRefract, simd_length( uvBase[idx] ) );

			const float dx = static_cast<float>( x ) - 31.5f;
			const float dy = static_cast<float>( y ) - 31.5f;
			const float rPx = std::sqrt( dx * dx + dy * dy );
			if ( rPx < 5.0f ) {
				centerSum += lum;
				++centerCnt;
			} else if ( rPx > 16.5f && rPx < 20.5f && shieldBase[idx].w > 0.05f ) {
				limbSum += lum;
				++limbCnt;
			}
		}
	}
	const float centerMean = static_cast<float>( centerSum / std::max( centerCnt, 1u ) );
	const float limbMean = static_cast<float>( limbSum / std::max( limbCnt, 1u ) );
	need( limbCnt > 20u && limbMean > centerMean * 1.45f,
		  "Forcefield grazing Fresnel rim must be strictly brighter than center normal incidence" );
	need( maxRefract > 1e-3f, "Forcefield must emit non-zero hex refraction UV perturbation" );

	// 3B. Expanding damped sinusoidal impact ripple propagation
	const uint32_t ripIdx = sys.spawnForcefieldRipple( domeIdx, simd_make_float3( 0.0f, 3.5f, 0.0f ), 4.0f,
													   3.0f, 0.22f, simd_make_float3( 0.6f, 0.95f, 1.0f ) );
	need( ripIdx == 0u, "Expected ripple index 0" );

	auto measurePeakRippleRadius = [&]( float& outMaxDelta ) -> float {
		dispatchShield();
		const auto cur = renderer.shieldHdrReadback();
		outMaxDelta = 0.0f;
		double weightedR = 0.0;
		double weightSum = 0.0;
		for ( uint32_t y = 0u; y < H; ++y ) {
			for ( uint32_t x = 0u; x < W; ++x ) {
				const uint32_t idx = y * W + x;
				need( finiteF4( cur[idx] ), "NaN/Inf during forcefield ripple" );
				const float delta = std::max( luminanceRec709( cur[idx] ) - baseLum[idx], 0.0f );
				outMaxDelta = std::max( outMaxDelta, delta );
				if ( delta > 0.05f ) {
					const float dx = static_cast<float>( x ) - 31.5f;
					const float dy = static_cast<float>( y ) - 31.5f;
					const float rPx = std::sqrt( dx * dx + dy * dy );
					weightedR += static_cast<double>( rPx ) * static_cast<double>( delta );
					weightSum += static_cast<double>( delta );
				}
			}
		}
		return ( weightSum > 1e-6 ) ? static_cast<float>( weightedR / weightSum ) : 0.0f;
	};

	sys.step( 0.08f ); // wave radius ~ 0.24 m
	float maxDelta1 = 0.0f;
	const float rPx1 = measurePeakRippleRadius( maxDelta1 );

	sys.step( 0.22f ); // total t = 0.30 s, wave radius ~ 0.90 m
	float maxDelta2 = 0.0f;
	const float rPx2 = measurePeakRippleRadius( maxDelta2 );

	sys.step( 0.90f ); // total t = 1.20 s -> damped decay
	float maxDelta3 = 0.0f;
	(void)measurePeakRippleRadius( maxDelta3 );

	need( maxDelta1 > 0.3f && maxDelta2 > 0.1f, "Expected strong ripple luminance signal at t1 and t2" );
	need( rPx2 > rPx1 + 3.0f, "Forcefield impact ripple ring must expand monotonically outward with time" );
	need( maxDelta3 < maxDelta1 * 0.45f, "Forcefield ripple must damp exponentially over time" );

	// 3C. Integrity crack flicker when damaged
	need( sys.setForcefieldIntegrity( domeIdx, 0.20f ), "Failed setting forcefield integrity" );
	dispatchShield();
	std::vector<float> dmgT0( W * H, 0.0f );
	for ( uint32_t i = 0u; i < W * H; ++i ) {
		dmgT0[i] = luminanceRec709( renderer.shieldHdrReadback()[i] );
	}
	sys.step( 0.025f );
	dispatchShield();
	double flickerDiff = 0.0;
	for ( uint32_t i = 0u; i < W * H; ++i ) {
		flickerDiff += std::fabs( luminanceRec709( renderer.shieldHdrReadback()[i] ) - dmgT0[i] );
	}
	need( flickerDiff > 1.0, "Damaged forcefield must exhibit integrity crack flicker" );

	std::printf( "[PASS] Suite 3: Forcefield GPU (limb=%.3f > center=%.3f, rippleR: %.1fpx -> %.1fpx, "
				 "damp=%.2f -> %.3f, flickerDiff=%.2f)\n",
				 limbMean, centerMean, rPx1, rPx2, maxDelta1, maxDelta3, flickerDiff );
}

// ----------------------------------------------------------------------------
// Suite 4: OBB Projected Persistent Decals, LiquidSpecies Aging & LRU Wraparound
// ----------------------------------------------------------------------------
void testProjectedDecalsAndLruGpu( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue ) {
	constexpr uint32_t W = 64u;
	constexpr uint32_t H = 64u;
	const auto cfg = makeTestConfig( W, H, 16u );

	VolumetricBeamsAndFluidDecalsSystem sys( cfg );
	VolumetricBeamsAndFluidDecalsGpu renderer;
	std::string errStr;
	need( renderer.initialize( gpu, lib, cfg, &errStr ), "GPU init failed: " + errStr );

	// Build a 64x64 surface sample grid on Z=0 spanning X in [-2, +2], Y in [-2, +2]
	// with special test strips inside the central OBB:
	//   - row 30 (y near 0), col 35: grazing vertical normal N = (1, 0, 0)
	//   - row 30 (y near 0), col 36: back-facing normal N = (0, 0, -1)
	//   - row 30 (y near 0), col 37: elevated Z = +0.8m (outside halfExtentZ = 0.25m)
	const simd_float3 dryStone = simd_make_float3( 0.62f, 0.60f, 0.56f );
	std::vector<VfxSurfaceSampleGpu> surface( W * H );
	for ( uint32_t y = 0u; y < H; ++y ) {
		for ( uint32_t x = 0u; x < W; ++x ) {
			const float wx = -2.0f + 4.0f * ( static_cast<float>( x ) + 0.5f ) / static_cast<float>( W );
			const float wy = -2.0f + 4.0f * ( static_cast<float>( y ) + 0.5f ) / static_cast<float>( H );
			VfxSurfaceSampleGpu s{};
			s.worldPosAndMask = simd_make_float4( wx, wy, 0.0f, 1.0f );
			s.worldNormalAndRough = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.72f );
			s.baseAlbedoAndWetness = simd_make_float4( dryStone, 0.0f );
			surface[y * W + x] = s;
		}
	}
	const uint32_t idxCenter = 32u * W + 32u;	// (0.03125, 0.03125, 0) -> strictly inside OBB, aligned normal
	const uint32_t idxGrazing = 32u * W + 34u;	// inside XY OBB, grazing normal (1, 0, 0)
	const uint32_t idxBackface = 32u * W + 35u; // inside XY OBB, backfacing normal (0, 0, -1)
	const uint32_t idxHighZ = 32u * W + 36u;	// inside XY OBB, outside Z extent (z = 0.8 > 0.25)
	const uint32_t idxOutside = 4u * W + 4u;	// strictly outside XY OBB

	surface[idxGrazing].worldNormalAndRough = simd_make_float4( 1.0f, 0.0f, 0.0f, 0.72f );
	surface[idxBackface].worldNormalAndRough = simd_make_float4( 0.0f, 0.0f, -1.0f, 0.72f );
	surface[idxHighZ].worldPosAndMask.z = 0.80f;

	renderer.uploadSurfaceSamples( surface );

	VfxCameraParams cam{};
	auto dispatchDecals = [&]() {
		renderer.uploadFromSystem( sys );
		const VfxFrameUniforms uniforms = sys.makeFrameUniforms( cam, W, H, kVfxFrameFlagWriteLinearReadback );
		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			renderer.encodeFluidDecals( cmd, uniforms );
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "Decals command buffer failed" );
		}
	};

	// 4A + 4B.1: Arterial Blood — OBB clipping, normal rejection, fresh crimson vs aged dark matte crust
	ProjectedDecalDesc blood{};
	blood.centerWorldM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	blood.surfaceNormal = simd_make_float3( 0.0f, 0.0f, 1.0f );
	blood.halfExtentsM = simd_make_float3( 0.65f, 0.65f, 0.25f );
	blood.style = kDecalStyleBloodSplatter;
	blood.liquidSpeciesKind = engine::physics::thermo::kLiquidSpeciesArterialBlood;
	blood.useLiquidSpecies = true;
	blood.baseOpacity = 0.96f;
	blood.initialWetness01 = 1.0f;
	blood.filmThicknessMm = 0.40f;
	blood.seed = 42u;
	const uint32_t bloodSlot = sys.spawnDecal( blood );
	need( bloodSlot == 0u, "Expected blood decal slot 0" );

	dispatchDecals();
	const auto outFresh = renderer.decalOutputReadback();
	for ( const auto& o : outFresh ) {
		need( finiteF4( o.albedoAndRoughness ) && finiteF4( o.normalAndWetness ) &&
				  finiteF4( o.coverageAndMeta ),
			  "NaN/Inf in decal GPU output" );
	}
	// Strict clipping & normal rejection proofs
	need( outFresh[idxOutside].coverageAndMeta.x == 0.0f, "Outside-OBB XY pixel must have 0 decal coverage" );
	need( outFresh[idxHighZ].coverageAndMeta.x == 0.0f, "Outside-OBB Z pixel must have 0 decal coverage" );
	need( outFresh[idxGrazing].coverageAndMeta.x == 0.0f,
		  "Grazing normal pixel must be rejected (0 coverage)" );
	need( outFresh[idxBackface].coverageAndMeta.x == 0.0f,
		  "Backfacing normal pixel must be rejected (0 coverage)" );

	const VfxDecalOutputGpu freshCenter = outFresh[idxCenter];
	const float freshLum = luminanceRec709( freshCenter.albedoAndRoughness );
	const float freshRed = freshCenter.albedoAndRoughness.x;
	const float freshRough = freshCenter.albedoAndRoughness.w;
	need( freshCenter.coverageAndMeta.x > 0.85f,
		  "Center inside-OBB aligned pixel must have high blood coverage" );
	need( freshRed > freshCenter.albedoAndRoughness.y * 2.5f,
		  "Fresh arterial blood must be distinctly crimson red" );
	need( freshRough < 0.20f, "Fresh wet blood must have glossy low roughness" );

	// Age blood to 24 hours (86400 s): dries, oxidizes HbO2 -> met-Hb -> hemichrome, darkens & becomes matte!
	need( sys.setDecalAgeSec( bloodSlot, 86400.0f ), "Failed aging blood decal" );
	dispatchDecals();
	const VfxDecalOutputGpu agedCenter = renderer.decalOutputReadback()[idxCenter];
	const float agedLum = luminanceRec709( agedCenter.albedoAndRoughness );
	const float agedRed = agedCenter.albedoAndRoughness.x;
	const float agedRough = agedCenter.albedoAndRoughness.w;
	const float agedOx = agedCenter.coverageAndMeta.y;

	need( agedCenter.coverageAndMeta.x > 0.70f, "Dried blood stain must persist on surface" );
	need( agedRed < freshRed * 0.55f, "Aged dried blood red reflectance must darken sharply" );
	need( agedLum < freshLum * 0.75f, "Aged dried blood luminance must darken vs fresh blood" );
	need( agedRough > freshRough + 0.30f, "Aged dried blood crust must become strictly rougher/matte" );
	need( agedOx > 0.55f, "Aged blood must record high hemoglobin oxidation fraction" );

	// 4B.2: Fresh Water evaporates completely while Motor Oil and Scorch persist
	sys.initialize( cfg );
	ProjectedDecalDesc water = blood;
	water.style = kDecalStyleFluidPuddle;
	water.liquidSpeciesKind = engine::physics::thermo::kLiquidSpeciesFreshWater;
	const uint32_t waterSlot = sys.spawnDecal( water );
	dispatchDecals();
	const VfxDecalOutputGpu waterFresh = renderer.decalOutputReadback()[idxCenter];
	need( waterFresh.coverageAndMeta.x > 0.80f && waterFresh.normalAndWetness.w > 0.75f,
		  "Fresh water decal must wet surface" );
	need( luminanceRec709( waterFresh.albedoAndRoughness ) < luminanceRec709( dryStone ) * 0.90f,
		  "Fresh water must darken porous stone via Lekner-Dorf index matching" );

	need( sys.setDecalAgeSec( waterSlot, 14400.0f ), "Failed aging water decal" );
	dispatchDecals();
	const VfxDecalOutputGpu waterDry = renderer.decalOutputReadback()[idxCenter];
	need( waterDry.coverageAndMeta.x < 0.02f && waterDry.normalAndWetness.w < 0.02f,
		  "Volatile fresh water decal must evaporate cleanly over time" );

	// Motor oil persists glossy after 4 hours; Scorch persists dark matte after 4 hours
	sys.initialize( cfg );
	ProjectedDecalDesc oil = blood;
	oil.style = kDecalStyleOilSlick;
	oil.liquidSpeciesKind = engine::physics::thermo::kLiquidSpeciesCrudeMotorOil;
	const uint32_t oilSlot = sys.spawnDecal( oil );
	need( sys.setDecalAgeSec( oilSlot, 14400.0f ), "Failed aging oil decal" );
	dispatchDecals();
	const VfxDecalOutputGpu oilAged = renderer.decalOutputReadback()[idxCenter];
	need( oilAged.coverageAndMeta.x > 0.80f && oilAged.normalAndWetness.w > 0.75f &&
			  oilAged.albedoAndRoughness.w < 0.35f,
		  "Low-volatility motor oil decal must persist glossy after 4 hours" );

	sys.initialize( cfg );
	ProjectedDecalDesc scorch = blood;
	scorch.style = kDecalStyleScorch;
	scorch.useLiquidSpecies = false;
	scorch.persistentNoEvap = true;
	scorch.roughnessOverride = 0.92f;
	const uint32_t scorchSlot = sys.spawnDecal( scorch );
	need( sys.setDecalAgeSec( scorchSlot, 86400.0f ), "Failed aging scorch decal" );
	dispatchDecals();
	const VfxDecalOutputGpu scorchAged = renderer.decalOutputReadback()[idxCenter];
	need( scorchAged.coverageAndMeta.x > 0.80f && luminanceRec709( scorchAged.albedoAndRoughness ) < 0.15f &&
			  scorchAged.albedoAndRoughness.w > 0.80f,
		  "Scorch decal must persist dark and matte after 24 hours" );

	// 4B.3: Bullet-hole normal perturbation + Footprint silhouette
	sys.initialize( cfg );
	ProjectedDecalDesc bullet = scorch;
	bullet.style = kDecalStyleBulletHole;
	(void)sys.spawnDecal( bullet );
	dispatchDecals();
	float maxNormalShift = 0.0f;
	for ( const auto& o : renderer.decalOutputReadback() ) {
		const simd_float3 n{ o.normalAndWetness.x, o.normalAndWetness.y, o.normalAndWetness.z };
		maxNormalShift = std::max( maxNormalShift, simd_length( n - simd_make_float3( 0.0f, 0.0f, 1.0f ) ) );
	}
	need( maxNormalShift > 0.05f, "Bullet-hole decal must perturb chipped rim surface normals" );

	sys.initialize( cfg );
	ProjectedDecalDesc footprint = blood;
	footprint.style = kDecalStyleFootprint;
	footprint.liquidSpeciesKind = engine::physics::thermo::kLiquidSpeciesMudSiltSlurry;
	footprint.useLiquidSpecies = true;
	(void)sys.spawnDecal( footprint );
	dispatchDecals();
	uint32_t footprintCoveredPx = 0u;
	for ( const auto& o : renderer.decalOutputReadback() ) {
		if ( o.coverageAndMeta.x > 0.4f ) {
			++footprintCoveredPx;
		}
	}
	need( footprintCoveredPx > 12u && renderer.decalOutputReadback()[idxOutside].coverageAndMeta.x == 0.0f,
		  "Footprint decal must project bounded sole silhouette inside OBB" );

	// 4C: Zero-alloc O(1) LRU ring wraparound verification
	auto lruCfg = makeTestConfig( 32u, 32u, 8u );
	VolumetricBeamsAndFluidDecalsSystem lruSys( lruCfg );
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		ProjectedDecalDesc d = blood;
		d.seed = 100u + i;
		const uint32_t slot = lruSys.spawnDecal( d );
		need( slot == i, "Initial LRU fill must assign sequential slots 0..7" );
	}
	need( lruSys.decalRing().activeCount() == 8u && lruSys.decalRing().totalEvicted() == 0u,
		  "LRU ring must be full with 0 evictions before wraparound" );
	need( lruSys.decalRing().lruSlot() == 0u, "Slot 0 must initially be LRU tail" );
	// Touch slot 0 -> moves slot 0 to MRU head, making slot 1 the LRU tail!
	need( lruSys.touchDecal( 0u ), "touchDecal(0) must succeed" );
	need( lruSys.decalRing().mruSlot() == 0u && lruSys.decalRing().lruSlot() == 1u,
		  "Touching slot 0 must promote it to MRU and leave slot 1 as LRU tail" );

	{
		ScopedZeroAllocProbe probe;
		const uint32_t firstRecycled = lruSys.spawnDecal( blood );
		need( firstRecycled == 1u, "First eviction must recycle LRU slot 1 (sparing touched slot 0)" );
		for ( uint32_t i = 0u; i < 19u; ++i ) {
			const uint32_t recycled = lruSys.spawnDecal( blood );
			need( recycled < 8u, "Recycled slot must stay strictly within [0, capacity)" );
		}
		need( lruSys.decalRing().activeCount() == 8u && lruSys.decalRing().totalEvicted() == 20u &&
				  lruSys.decalRing().totalSpawned() == 28u,
			  "Unexpected LRU ring wraparound counters" );
		need( probe.allocations() == 0u, "LRU decal wraparound must perform 0 heap allocations" );
	}

	std::printf( "[PASS] Suite 4: OBB Decals GPU (blood lum %.3f -> %.3f, R %.3f -> %.3f, rough %.2f -> %.2f, "
				 "waterEvapCov=%.4f, oilCov=%.2f, LRU evicted=20 @ 0 allocs)\n",
				 freshLum, agedLum, freshRed, agedRed, freshRough, agedRough, waterDry.coverageAndMeta.x,
				 oilAged.coverageAndMeta.x );
}

// ----------------------------------------------------------------------------
// Suite 5: Shockwave UV Refraction Symmetry, Thermal Heat Haze & FieldBus Coupling
// ----------------------------------------------------------------------------
void testShockwaveHazeAndFieldBusGpu( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue ) {
	constexpr uint32_t W = 64u;
	constexpr uint32_t H = 64u;
	const auto cfg = makeTestConfig( W, H );

	VolumetricBeamsAndFluidDecalsSystem sys( cfg );
	VolumetricBeamsAndFluidDecalsGpu renderer;
	std::string errStr;
	need( renderer.initialize( gpu, lib, cfg, &errStr ), "GPU init failed: " + errStr );

	// Smooth linear gradient scene color input for distortion sampling
	std::vector<simd_float4> sceneIn( W * H );
	for ( uint32_t y = 0u; y < H; ++y ) {
		for ( uint32_t x = 0u; x < W; ++x ) {
			const float u = ( static_cast<float>( x ) + 0.5f ) / static_cast<float>( W );
			const float v = ( static_cast<float>( y ) + 0.5f ) / static_cast<float>( H );
			sceneIn[y * W + x] = simd_make_float4( u, v, 0.5f * ( u + v ), 1.0f );
		}
	}
	renderer.uploadSceneColor( sceneIn );

	VfxCameraParams cam{};
	cam.positionM = simd_make_float3( 0.0f, -6.0f, 0.0f );
	cam.forward = simd_make_float3( 0.0f, 1.0f, 0.0f );
	cam.right = simd_make_float3( 1.0f, 0.0f, 0.0f );
	cam.up = simd_make_float3( 0.0f, 0.0f, 1.0f );
	cam.tanHalfFovY = 0.5f;
	cam.aspectRatio = 1.0f;

	const uint32_t swSlot = sys.spawnShockwave( simd_make_float3( 0.0f, 0.0f, 0.0f ), 60000.0f, 343.0f, 12.0f,
												0.50f, 0.030f, true, 9u );
	need( swSlot == 0u, "Expected shockwave index 0" );
	need( sys.setShockwaveRadiusM( swSlot, 1.45f ), "Failed positioning shockwave radius" );

	auto dispatchDistortion = [&]() {
		renderer.uploadFromSystem( sys );
		const VfxFrameUniforms uniforms = sys.makeFrameUniforms( cam, W, H, kVfxFrameFlagWriteLinearReadback );
		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			renderer.encodeShockwavesAndHeatHaze( cmd, uniforms );
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "Shockwave/heat-haze command buffer failed" );
		}
	};

	// 5A: Exact radial symmetry of shockwave UV refraction
	dispatchDistortion();
	const auto uvOff = renderer.distortionUvReadback();
	const auto distCol = renderer.distortedColorReadback();

	float maxUvMag = 0.0f;
	float maxOppErr = 0.0f;
	float maxMirXErr = 0.0f;
	float maxMirYErr = 0.0f;
	for ( uint32_t y = 0u; y < H; ++y ) {
		for ( uint32_t x = 0u; x < W; ++x ) {
			const uint32_t i = y * W + x;
			need( finiteF2( uvOff[i] ) && finiteF4( distCol[i] ), "NaN/Inf in shockwave output" );
			maxUvMag = std::max( maxUvMag, simd_length( uvOff[i] ) );

			const simd_float2 a = uvOff[i];
			const simd_float2 opp = uvOff[( H - 1u - y ) * W + ( W - 1u - x )];
			const simd_float2 mirX = uvOff[y * W + ( W - 1u - x )];
			const simd_float2 mirY = uvOff[( H - 1u - y ) * W + x];
			maxOppErr = std::max( maxOppErr, simd_length( a + opp ) );
			maxMirXErr =
				std::max( maxMirXErr, std::max( std::fabs( a.x + mirX.x ), std::fabs( a.y - mirX.y ) ) );
			maxMirYErr =
				std::max( maxMirYErr, std::max( std::fabs( a.x - mirY.x ), std::fabs( a.y + mirY.y ) ) );
		}
	}
	need( maxUvMag > 0.010f, "Expected strong shockwave UV refraction magnitude" );
	need( maxOppErr < 1e-5f && maxMirXErr < 1e-5f && maxMirYErr < 1e-5f,
		  "Shockwave UV refraction must be radially symmetric around blast center" );

	// 5B: Buoyant turbulent convective thermal heat-haze shimmer
	sys.initialize( cfg );
	const uint32_t hzIdx =
		sys.spawnThermalHaze( simd_make_float3( 0.0f, 0.0f, -1.2f ), 0.85f, 2.6f, 650.0f, 2.8f,
							  simd_make_float3( 0.4f, 0.0f, 0.0f ), 0.014f, 3.5f, 31u );
	need( hzIdx == 0u, "Expected thermal haze volume index 0" );
	dispatchDistortion();
	std::vector<simd_float2> hazeT0( renderer.distortionUvReadback().begin(),
									 renderer.distortionUvReadback().end() );
	float maxHazeMag = 0.0f;
	for ( const simd_float2& v : hazeT0 ) {
		need( finiteF2( v ), "NaN/Inf in thermal heat-haze UV output" );
		maxHazeMag = std::max( maxHazeMag, simd_length( v ) );
	}
	need( maxHazeMag > 5e-4f,
		  "Thermal heat haze must generate measurable turbulent UV distortion inside plume" );
	need( simd_length( hazeT0[0] ) < 1e-6f, "Pixels outside heat-haze plume must have 0 distortion" );

	sys.step( 0.25f );
	dispatchDistortion();
	const auto hazeT1 = renderer.distortionUvReadback();
	double temporalShimmer = 0.0;
	for ( uint32_t i = 0u; i < W * H; ++i ) {
		temporalShimmer += simd_length( hazeT1[i] - hazeT0[i] );
	}
	need( temporalShimmer > 0.05, "Thermal heat haze must shimmer dynamically with buoyant advection" );

	// 5C: End-to-end PhysicalFieldBus ingestion (deposits -> LiquidSpecies decals, blasts -> shockwaves, wind/T
	// -> haze)
	PhysicalFieldBusConfig busCfg{};
	PhysicalFieldBus bus( busCfg );
	bus.beginFrame();

	auto sdfFn = []( void*, simd_float3, SdfSampleResult& out ) noexcept -> bool {
		out.signedDistanceM = 0.0f;
		out.normal = simd_make_float3( 0.0f, 0.0f, 1.0f );
		out.valid = true;
		return true;
	};
	auto thermalFn = []( void*, simd_float3, ThermalSample& out ) noexcept -> bool {
		out.temperatureK = 305.15f; // 32 C
		out.relativeHumidity01 = 0.35f;
		return true;
	};
	auto velFn = []( void*, simd_float3, VelocityPressureSample& out ) noexcept -> bool {
		out.velX = 2.5f;
		out.velY = -0.5f;
		out.velZ = 0.2f;
		return true;
	};
	need( bus.geometrySdf().registerSdfProducer( sdfFn, nullptr ) != kInvalidProducerHandle, "SDF reg failed" );
	need( bus.thermalPhase().registerProducer( thermalFn, nullptr ) != kInvalidProducerHandle,
		  "Thermal reg failed" );
	need( bus.velocityPressure().registerProducer( velFn, nullptr ) != kInvalidProducerHandle,
		  "Vel reg failed" );

	SurfaceDepositEventGpu dep{};
	dep.worldX = 1.0f;
	dep.worldY = 2.0f;
	dep.worldZ = 0.0f;
	dep.volumeMl = 45.0f;
	dep.speciesAndFlags = packSurfaceDepositMeta( engine::core::fields::kLiquidSpeciesArterialBlood,
												  kDepositSourceWound, kDepositFlagNone );
	dep.tempC = 37.0f;
	need( bus.surfaceLiquid().pushSurfaceDeposit( dep ), "Deposit push failed" );

	PressureImpulseEventGpu imp{};
	imp.worldX = 0.0f;
	imp.worldY = 0.0f;
	imp.worldZ = 0.0f;
	imp.overpressurePa = 65000.0f;
	imp.sourceAndFlags = packPressureImpulseMeta( kPressureSourceBlastShock, kPressureFlagSupersonicShock );
	need( bus.velocityPressure().pushPressureImpulse( imp ), "Pressure impulse push failed" );

	{
		ScopedZeroAllocProbe probe;
		const FieldBusIngestionStats st = sys.ingestPhysicalFieldBus( bus );
		need( st.depositsIngested == 1u && st.pressureImpulsesIngested == 1u && st.heatVolumesUpdated == 1u,
			  "Unexpected PhysicalFieldBus ingestion counts" );
		need( probe.allocations() == 0u, "PhysicalFieldBus ingestion must perform 0 heap allocations" );
	}
	const auto decals = sys.decalRing().activeSpan();
	need( decals.size() == 1u &&
			  decals[0].liquidSpeciesKind == engine::physics::thermo::kLiquidSpeciesArterialBlood,
		  "FieldBus blood deposit must map cleanly to thermo::kLiquidSpeciesArterialBlood" );
	need( std::fabs( decals[0].agingParams.y - 32.0f ) < 0.1f &&
			  std::fabs( decals[0].agingParams.z - 0.35f ) < 1e-4f,
		  "FieldBus thermal port must drive decal ambient temperature & RH" );
	need( sys.shockwaves().size() == 1u &&
			  ( sys.shockwaves()[0].flags & kShockwaveFlagSupersonicCondensation ) != 0u,
		  "FieldBus supersonic blast must spawn supersonic shockwave ring" );
	need( std::fabs( sys.thermalHazeVolumes()[0].windAndStrength.x - 2.5f ) < 1e-4f,
		  "FieldBus velocity port must advect thermal heat-haze wind" );

	std::printf(
		"[PASS] Suite 5: Shockwave Symmetry (maxUv=%.4f, symErr=%.2e) + HeatHaze (mag=%.4f, shimmer=%.3f) "
		"+ PhysicalFieldBus (0 allocs)\n",
		maxUvMag, std::max( maxOppErr, std::max( maxMirXErr, maxMirYErr ) ), maxHazeMag, temporalShimmer );
}

// ----------------------------------------------------------------------------
// Suite 6: Full Steady-State 0-Alloc Stress Loop (20 Frames)
// ----------------------------------------------------------------------------
void testSteadyStateZeroAlloc( id<MTLDevice> gpu, id<MTLLibrary> lib ) {
	constexpr uint32_t W = 64u;
	constexpr uint32_t H = 64u;
	const auto cfg = makeTestConfig( W, H, 12u );

	VolumetricBeamsAndFluidDecalsSystem sys( cfg );
	VolumetricBeamsAndFluidDecalsGpu renderer;
	std::string errStr;
	need( renderer.initialize( gpu, lib, cfg, &errStr ), "GPU init failed: " + errStr );

	const uint32_t domeIdx = sys.spawnForcefieldDome( simd_make_float3( 0.0f, 5.0f, 0.0f ), 1.5f,
													  simd_make_float3( 0.2f, 0.7f, 1.0f ) );
	(void)sys.spawnThermalHaze( simd_make_float3( 0.0f, 2.0f, 0.0f ), 0.6f, 2.0f );

	PhysicalFieldBusConfig busCfg{};
	PhysicalFieldBus bus( busCfg );

	BranchedLightningDesc lDesc{};
	lDesc.startPosM = simd_make_float3( -1.0f, 4.0f, 0.0f );
	lDesc.endPosM = simd_make_float3( 1.0f, 4.0f, 1.0f );

	ProjectedDecalDesc dDesc{};
	dDesc.style = kDecalStyleBloodSplatter;
	dDesc.liquidSpeciesKind = engine::physics::thermo::kLiquidSpeciesArterialBlood;

	ScopedZeroAllocProbe probe;
	for ( uint32_t frame = 0u; frame < 20u; ++frame ) {
		bus.beginFrame();
		sys.clearDynamicFrameEmitters();
		(void)sys.addVolumetricBeam( { -1.0f, 4.0f, 0.0f }, 0.1f, { 1.0f, 4.0f, 0.0f }, 0.2f,
									 { 0.4f, 0.8f, 1.0f }, 8.0f );
		lDesc.seed = 500u + frame;
		(void)sys.spawnBranchedLightning( lDesc );
		(void)sys.spawnForcefieldRipple( domeIdx, { 0.0f, 3.5f, 0.0f } );
		dDesc.seed = 900u + frame;
		(void)sys.spawnDecal( dDesc );
		(void)sys.spawnShockwave( { 0.0f, 0.0f, 0.0f } );
		(void)sys.ingestPhysicalFieldBus( bus );
		sys.step( 1.0f / 60.0f );
		renderer.uploadFromSystem( sys );
	}
	need( probe.allocations() == 0u,
		  "Steady-state VFX frame loop must perform exactly 0 C++ heap allocations" );
	need( sys.decalRing().totalEvicted() == 8u,
		  "Expected 8 LRU wraparound evictions across 20 spawns in 12-slot ring" );

	std::printf(
		"[PASS] Suite 6: 20-Frame Steady-State VFX + LRU Wraparound + Upload Loop -> 0 heap allocations\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "No Apple Silicon Metal GPU available" );
			std::printf( "Running VolumetricBeamsAndFluidDecalsTest on GPU: %s\n", gpu.name.UTF8String );

			id<MTLLibrary> lib = compileVfxLibraryStrict( gpu );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "Failed creating Metal command queue" );

			testConfigAbiAndZeroCost( gpu, lib );
			testVolumetricBeamsGpu( gpu, lib, queue );
			testBranchedLightningGpu( gpu, lib, queue );
			testForcefieldAndRipplesGpu( gpu, lib, queue );
			testProjectedDecalsAndLruGpu( gpu, lib, queue );
			testShockwaveHazeAndFieldBusGpu( gpu, lib, queue );
			testSteadyStateZeroAlloc( gpu, lib );

			std::printf(
				"ALL VolumetricBeamsAndFluidDecalsTest SUITES PASSED (0 NaN/Inf, 0 steady-state allocs)\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "[FAIL] VolumetricBeamsAndFluidDecalsTest: %s\n", ex.what() );
			return 1;
		}
	}
}
