// Live Apple M5 Max Metal GPU & C++20 Verification Suite for Wave B Lane 5:
//   Visuals, Reflections, Caustics, Shadows & Lighting Liquid/Decay/Spectral Coupling
//
// Proves:
//   0. ABI invariants (StudioLightRecord==64B, StudioLightSpectralMeta==16B,
//      AaaSurfaceLiquidDecayState==96B, ShadowCasterGpu==64B, LiquidSpeciesGpu==192B)
//      + strict mirrored JSON configs
//   1. AaaShadingModels   : Unified SpectralOptics Airy/Belcour thin-film, GPU White-Furnace
//                           energy conservation across water/oil/blood/stain/meniscus/decay
//                           layers, cavity AO, alpha-perforation cutout, HDR ember/biolum
//                           emissive, & full-screen aaaUnifiedShadeKernel buffer(1)/tex(7..8)
//   2. HybridReflections  : Per-pixel LiquidSpeciesGpu IOR & F0(ior), water vs Airy oil vs
//                           deep-red blood Fresnel & Beer-Lambert attenuation, viscous
//                           capillary ripple damping, meniscus normal perturbation, & GPU
//                           hybridReflCompositeWaterKernel white-furnace energy conservation
//   3. SpectralCaustics   : Retired duplicate Airy -> SpectralOptics.h parity, GPU per-species
//                           Cauchy dispersion + Beer-Lambert colored caustics (crimson wine,
//                           crisp dispersive water/ethanol, strongly absorbing oil, turbid mud)
//   4. SoftCachedShadows  : GPU kShadowCasterLiquidSurface colored Beer-Lambert shadows +
//                           kShadowCasterDecayPerforated light-leak cutouts (procedural VSM
//                           + decayBrdfAtlas texture(1))
//   5. LightStudio        : 64B StudioLightRecord + 7 calibrated Illuminant SPD presets,
//                           metamerism shifts on blood / verdigris / oil iridescence under
//                           Sodium vs D65 vs Candle vs Bioluminescent, & PhysicalFieldBus
//                           SpectralIlluminantPort registration
//   6. Global 0 NaN/Inf across every GPU buffer & texture readback

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Color/SpectralOptics.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.h"
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#include "Engine/Render/Lighting/LightStudio.hpp"
#include "Engine/Render/Lighting/SoftCachedShadows.hpp"
#include "Engine/Render/Lighting/SpectralCaustics.hpp"
#include "Engine/Render/Visuals/AaaShadingModels.hpp"
#include "Engine/Render/Visuals/HybridReflections.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "SurfaceHeader.hpp"

namespace {
using engine::core::ConfigRegistry;
using engine::core::fields::kFieldBusMaxActiveIlluminants;
using engine::core::fields::kIlluminantFlagDirectional;
using engine::core::fields::kIlluminantFlagDominant;
using engine::core::fields::kIlluminantFlagHasUvComponent;
using engine::core::fields::PhysicalFieldBus;
using engine::core::fields::PhysicalFieldBusConfig;
using engine::core::fields::SpectralIlluminantSample;
using engine::physics::thermo::kLiquidSpeciesArterialBlood;
using engine::physics::thermo::kLiquidSpeciesBuiltinCount;
using engine::physics::thermo::kLiquidSpeciesCrudeMotorOil;
using engine::physics::thermo::kLiquidSpeciesEthanolSolvent;
using engine::physics::thermo::kLiquidSpeciesFreshWater;
using engine::physics::thermo::kLiquidSpeciesMudSiltSlurry;
using engine::physics::thermo::kLiquidSpeciesRedWineTannin;
using engine::physics::thermo::LiquidSpeciesGpu;
using engine::physics::thermo::makeBuiltinLiquidSpecies;
using namespace engine::render::visuals;
using namespace engine::render::lighting;

uint64_t gNonFiniteCount = 0ull;

inline simd_float2 f2( float x, float y ) noexcept {
	return simd_make_float2( x, y );
}

inline simd_float3 f3( float x, float y, float z ) noexcept {
	return simd_make_float3( x, y, z );
}

inline simd_float4 f4( float x, float y, float z, float w ) noexcept {
	return simd_make_float4( x, y, z, w );
}

inline float lumaRgb( simd_float3 c ) noexcept {
	return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z;
}

inline void checkFinite( float v ) noexcept {
	if ( !std::isfinite( v ) ) {
		++gNonFiniteCount;
	}
}

inline void checkFinite3( simd_float3 v ) noexcept {
	checkFinite( v.x );
	checkFinite( v.y );
	checkFinite( v.z );
}

inline void checkFinite4( simd_float4 v ) noexcept {
	checkFinite( v.x );
	checkFinite( v.y );
	checkFinite( v.z );
	checkFinite( v.w );
}

inline uint16_t floatToHalfBits( float v ) noexcept {
	const __fp16 h = static_cast<__fp16>( v );
	uint16_t bits = 0u;
	std::memcpy( &bits, &h, sizeof( bits ) );
	return bits;
}

inline float halfBitsToFloat( uint16_t bits ) noexcept {
	__fp16 h{};
	std::memcpy( &h, &bits, sizeof( h ) );
	return static_cast<float>( h );
}

void need( bool ok, const std::string& msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = msg;
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::string readTextFile( const std::string& path ) {
	std::ifstream file( path );
	need( bool( file ), "Unable to open file: " + path );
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

// Strict -Werror Metal compilation matching project flags (-fmetal-math-mode=safe, fp32=fast).
// Prepends unified SpectralOptics.h + LiquidSpecies.h before the subsystem header & .metal source.
id<MTLLibrary> compileMetalUnifiedStrict( id<MTLDevice> gpu, const std::string& subsystemHeaderPath,
										  const std::string& shaderPath, const char* label ) {
	auto read = []( const std::string& path ) { return stripPragmaOnce( readTextFile( path ) ); };
	// Some lighting headers support an optional compile-time system path. In-memory
	// compilation has no header search path, so supply those dependencies first.
	std::string src;
	if ( subsystemHeaderPath.find( "/Render/Visuals/" ) == std::string::npos ) {
		src += read( "OrraMetal/Engine/Color/SpectralOptics.h" ) + "\n";
		src += read( "OrraMetal/Engine/Physics/Thermo/LiquidSpecies.h" ) + "\n";
		src += read( subsystemHeaderPath );
	} else
		src += render_test::surfaceHeader( subsystemHeaderPath, read( subsystemHeaderPath ), read );
	src += "\n";
	src += render_test::reflectedSource( shaderPath, read( shaderPath ), read );

	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, std::string( "Metal shader compile failed for " ) + label, err );
	need( err == nil, std::string( "Metal shader emitted compiler warning (-Werror) for " ) + label, err );
	return lib;
}

id<MTLTexture> makeSharedTex2D( id<MTLDevice> gpu, MTLPixelFormat fmt, uint32_t w, uint32_t h,
								MTLTextureUsage usage ) {
	MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																				 width:w
																				height:h
																			 mipmapped:NO];
	d.storageMode = MTLStorageModeShared;
	d.usage = usage;
	id<MTLTexture> tex = [gpu newTextureWithDescriptor:d];
	need( tex != nil, "Failed to allocate shared test 2D texture" );
	return tex;
}

void uploadRgba16F( id<MTLTexture> tex, uint32_t w, uint32_t h, const std::vector<simd_float4>& pixels ) {
	std::vector<uint16_t> raw( size_t( w ) * size_t( h ) * 4u );
	for ( size_t i = 0u; i < size_t( w ) * size_t( h ); ++i ) {
		raw[i * 4u + 0u] = floatToHalfBits( pixels[i].x );
		raw[i * 4u + 1u] = floatToHalfBits( pixels[i].y );
		raw[i * 4u + 2u] = floatToHalfBits( pixels[i].z );
		raw[i * 4u + 3u] = floatToHalfBits( pixels[i].w );
	}
	[tex replaceRegion:MTLRegionMake2D( 0u, 0u, w, h )
		   mipmapLevel:0u
			 withBytes:raw.data()
		   bytesPerRow:w * 4u * sizeof( uint16_t )];
}

std::vector<simd_float4> readbackRgba16F( id<MTLTexture> tex, uint32_t w, uint32_t h ) {
	std::vector<uint16_t> raw( size_t( w ) * size_t( h ) * 4u );
	[tex getBytes:raw.data()
		bytesPerRow:w * 4u * sizeof( uint16_t )
		 fromRegion:MTLRegionMake2D( 0u, 0u, w, h )
		mipmapLevel:0u];
	std::vector<simd_float4> out( size_t( w ) * size_t( h ) );
	for ( size_t i = 0u; i < out.size(); ++i ) {
		out[i] = f4( halfBitsToFloat( raw[i * 4u + 0u] ), halfBitsToFloat( raw[i * 4u + 1u] ),
					 halfBitsToFloat( raw[i * 4u + 2u] ), halfBitsToFloat( raw[i * 4u + 3u] ) );
		checkFinite4( out[i] );
	}
	return out;
}

std::vector<simd_float4> readbackPrivateHalf( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
											  id<MTLTexture> privateTex, uint32_t w, uint32_t h ) {
	const bool pair = privateTex.pixelFormat == MTLPixelFormatRG16Float;
	const size_t channels = pair ? 2u : 4u;
	const size_t rowBytes = size_t( w ) * channels * sizeof( uint16_t );
	id<MTLBuffer> staging = [gpu newBufferWithLength:rowBytes * size_t( h )
											 options:MTLResourceStorageModeShared];
	need( staging != nil, "Failed allocating texture readback staging buffer" );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromTexture:privateTex
					 sourceSlice:0u
					 sourceLevel:0u
					sourceOrigin:MTLOriginMake( 0u, 0u, 0u )
					  sourceSize:MTLSizeMake( w, h, 1u )
						toBuffer:staging
			   destinationOffset:0u
		  destinationBytesPerRow:rowBytes
		destinationBytesPerImage:rowBytes * size_t( h )];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Blit readback failed", cmd.error );

	const auto* raw = static_cast<const uint16_t*>( staging.contents );
	std::vector<simd_float4> out( size_t( w ) * size_t( h ) );
	for ( size_t i = 0u; i < out.size(); ++i ) {
		const size_t j = i * channels;
		out[i] = f4( halfBitsToFloat( raw[j] ), halfBitsToFloat( raw[j + 1] ),
					 pair ? 0.f : halfBitsToFloat( raw[j + 2] ), pair ? 1.f : halfBitsToFloat( raw[j + 3] ) );
		checkFinite4( out[i] );
	}
	return out;
}

simd_float4x4 makeLookAtPerspectiveReversedZ( simd_float3 eye, simd_float3 target, simd_float3 up,
											  float fovYRad, float aspect, float nearCm, float farCm ) {
	const simd_float3 fwd = simd_normalize( target - eye );
	const simd_float3 right = simd_normalize( simd_cross( fwd, up ) );
	const simd_float3 camUp = simd_cross( right, fwd );

	simd_float4x4 view = matrix_identity_float4x4;
	view.columns[0] = f4( right.x, camUp.x, fwd.x, 0.0f );
	view.columns[1] = f4( right.y, camUp.y, fwd.y, 0.0f );
	view.columns[2] = f4( right.z, camUp.z, fwd.z, 0.0f );
	view.columns[3] = f4( -simd_dot( right, eye ), -simd_dot( camUp, eye ), -simd_dot( fwd, eye ), 1.0f );

	const float fy = 1.0f / std::tan( 0.5f * fovYRad );
	const float fx = fy / aspect;
	const float denom = farCm - nearCm;
	simd_float4x4 proj{};
	proj.columns[0] = f4( fx, 0.0f, 0.0f, 0.0f );
	proj.columns[1] = f4( 0.0f, fy, 0.0f, 0.0f );
	proj.columns[2] = f4( 0.0f, 0.0f, -nearCm / denom, 1.0f );
	proj.columns[3] = f4( 0.0f, 0.0f, ( farCm * nearCm ) / denom, 0.0f );
	return simd_mul( proj, view );
}

// ============================================================================
// Suite 0: ABI Invariants & Strict Mirrored Config Loading
// ============================================================================
struct LoadedConfigs {
	AaaShadingModelsConfig aaa{};
	HybridReflectionsConfig refl{};
	SpectralCausticsConfig caustics{};
	SoftCachedShadowsConfig shadows{};
	LightStudioConfig studio{};
	PhysicalFieldBusConfig bus{};
	engine::streaming::ShaderStreamerConfig programs{};
};

LoadedConfigs runSuite0AbiAndConfigs() {
	static_assert( sizeof( StudioLightRecord ) == 64u, "StudioLightRecord MUST remain exactly 64 bytes!" );
	static_assert( sizeof( StudioLightSpectralMeta ) == 16u, "StudioLightSpectralMeta must be 16 bytes" );
	static_assert( sizeof( AaaSurfaceLiquidDecayState ) == 96u, "AaaSurfaceLiquidDecayState must be 96 bytes" );
	static_assert( sizeof( ShadowCasterGpu ) == 64u, "ShadowCasterGpu must be 64 bytes" );
	static_assert( sizeof( LiquidSpeciesGpu ) == 192u, "LiquidSpeciesGpu must be 192 bytes" );
	static_assert( sizeof( SpectralIlluminantSample ) == 32u, "SpectralIlluminantSample must be 32 bytes" );

	ConfigRegistry reg;
	LoadedConfigs out{};

	auto rAaa = AaaShadingModelsConfig::loadDefaultConfig( reg );
	need( bool( rAaa ), "Failed loading AaaShadingModels config" );
	out.aaa = *rAaa.value();

	auto rRefl = HybridReflectionsConfig::loadDefaultConfig( reg );
	need( bool( rRefl ), "Failed loading HybridReflections config" );
	out.refl = *rRefl.value();

	auto rCaus = SpectralCausticsConfig::loadDefaultConfig( reg );
	need( bool( rCaus ), "Failed loading SpectralCaustics config" );
	out.caustics = *rCaus.value();

	auto rSh = SoftCachedShadowsConfig::loadDefaultConfig( reg );
	need( bool( rSh ), "Failed loading SoftCachedShadows config" );
	out.shadows = *rSh.value();

	auto rSt = LightStudioConfig::loadDefaultConfig( reg );
	need( bool( rSt ), "Failed loading LightStudio config" );
	out.studio = *rSt.value();

	auto rBus = PhysicalFieldBusConfig::loadDefaultConfig( reg );
	need( bool( rBus ), "Failed loading PhysicalFieldBus config" );
	out.bus = *rBus.value();
	const auto cache = engine::streaming::ShaderStreamerConfig::loadDefaultConfig( reg );
	need( bool( cache ), "Required shader streamer configuration missing" );
	out.programs = *cache.value();

	std::printf( "[PASS] Suite 0: Exact ABI static_asserts (StudioLightRecord=%zuB) & 7 mirrored configs\n",
				 sizeof( StudioLightRecord ) );
	return out;
}

// ============================================================================
// Suite 1: AaaShadingModels — White-Furnace Liquid/Oil/Stain/Decay & Unified Pass
// ============================================================================
// Exercise the actual configuration, pipeline bindings and half-float outputs.
// Change only one supplied width in the packed material. Exercise both a
// plain surface and the coupled decay path with the same physical lighting.
// Uniform unit radiance over the incoming hemisphere. Parametrize the
// inclination cosine as u^2 to resolve the thin grazing feature. Include
// the reflected base in the energy, and check reciprocity on exchanged pairs.
void verifySheenEnergy( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
						const AaaShadingModelsConfig& profile ) {
	constexpr std::array widths{ 0.f, .001f, .005f, .02f, .032f, .05f, .08f, .12f, .25f, .45f, .7f, 1.f };
	constexpr std::array cosines{ .001f, .01f, .025f, .05f, .125f, .25f, .5f, .875f, 1.f };
	constexpr unsigned elevations = 96, azimuths = 64;
	constexpr unsigned perAngle = elevations * azimuths, reversed = 16, stride = perAngle + reversed;
	constexpr unsigned count = widths.size() * stride;
	constexpr double pi = 3.141592653589793;
	AaaShadingModelsPipeline pipe;
	std::string why;
	need( pipe.initialize( gpu, lib, 1, 1, profile, &why ), "Sheen furnace init " + why );
	simd_float4x4 axis{};
	axis.columns[3].w = 1;
	auto u = makeAaaShadingUniforms( profile, axis, f3( 0, 0, 100 ), 1, 1, 5.f, f3( 0, 0, 1 ), 1.f,
									 f3( 1, 1, 1 ), 0.f );
	auto inputs = [gpu newBufferWithLength:count * sizeof( AaaBrdfEvalInput )
								   options:MTLResourceStorageModeShared];
	auto outputs = [gpu newBufferWithLength:count * sizeof( AaaBrdfEvalOutput )
									options:MTLResourceStorageModeShared];
	need( inputs && outputs, "Sheen furnace buffer allocation" );
	auto* in = static_cast<AaaBrdfEvalInput*>( inputs.contents );
	const auto* out = static_cast<const AaaBrdfEvalOutput*>( outputs.contents );
	auto pairIndex = []( unsigned hit ) { return ( hit * 373 + 10 ) % perAngle; };
	double maximum = 0., peakDelta = 0.;
	for ( float v : cosines ) {
		AaaBrdfEvalInput incident{};
		incident.normalRough = f4( 0, 0, 1, .52f );
		incident.baseColorMetal = f4( 1, 1, 1, 0 );
		incident.tangentAniso = f4( 1, 0, 0, 0 );
		incident.viewThinFilm = f4( std::sqrt( 1.f - v * v ), 0, v, 0 );
		incident.flagsAux.x = kAaaLobeBasePbr | kAaaLobeFabricSheen;
		for ( unsigned j = 0; j < perAngle; ++j ) {
			double t = ( j / azimuths + .5 ) / elevations, l = t * t,
				   phi = pi * ( ( j % azimuths ) + .5 ) / azimuths;
			double s = std::sqrt( 1 - l * l );
			incident.lightThinIor = f4( s * std::cos( phi ), s * std::sin( phi ), l, 1.5f );
			for ( size_t k = 0; k < widths.size(); ++k ) {
				incident.coatSheen = f4( 0, .3f, 1, widths[k] );
				in[stride * k + j] = incident;
			}
		}
		for ( size_t k = 0; k < widths.size(); ++k )
			for ( unsigned hit = 0; hit < reversed; ++hit ) {
				const auto& a = in[stride * k + pairIndex( hit )];
				auto& b = in[stride * k + perAngle + hit];
				b = a;
				b.viewThinFilm.xyz = a.lightThinIor.xyz;
				b.lightThinIor.xyz = a.viewThinFilm.xyz;
			}
		auto cmd = [queue commandBuffer];
		pipe.encodeBrdfEvalBatch( cmd, u, inputs, outputs, count );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Sheen furnace submission", cmd.error );
		std::printf( "Sheen furnace %.6g", v );
		for ( size_t k = 0; k < widths.size(); ++k ) {
			double energy = 0.;
			for ( unsigned j = 0; j < perAngle; ++j ) {
				const auto& q = out[stride * k + j].diffuseSpecSum;
				const double t = ( j / azimuths + .5 ) / elevations;
				need( std::isfinite( q.x ) && q.x >= 0.f, "Invalid fabric return" );
				energy += q.x * 2. * t;
			}
			energy *= 2 * pi / perAngle;
			maximum = std::max( maximum, energy );
			std::printf( " %.6f", energy );
			for ( unsigned hit = 0; hit < reversed; ++hit ) {
				const auto& f = out[stride * k + pairIndex( hit )].diffuseSpecSum;
				const auto& r = out[stride * k + perAngle + hit].diffuseSpecSum;
				double a = f.x * r.w, b = r.x * f.w;
				const double delta = std::abs( a - b ) / std::max( { 1.e-5, a, b } );
				if ( delta > peakDelta && delta > 1.e-3 )
					std::fprintf(
						stderr,
						"Nonreciprocal sheen r=%.6f ndv=%.9g ndl=%.9g forward=%.9g reverse=%.9g err=%.8g\n",
						widths[k], f.w, r.w, a, b, delta );
				peakDelta = std::max( peakDelta, delta );
			}
		}
		std::printf( "\n" );
	}
	std::printf( "Sheen peak %.8g max reciprocal error %.7g\n", maximum, peakDelta );
	need( maximum <= 1.005, "Fabric returned more energy than incident" );
	need( peakDelta <= 1.e-3, "Exchanging view and light changed the fabric BRDF" );
}

void verifyFibreWidths( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
						const AaaShadingModelsConfig& profile ) {
	constexpr std::array widths{ 0.f, .02f, .032f, .05f, .08f, .12f, .25f, .45f, 1.f };
	constexpr uint32_t w = 3 * widths.size();
	auto rgba = [&]( const std::vector<simd_float4>& pixels ) {
		auto field = makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, w, 1, MTLTextureUsageShaderRead );
		uploadRgba16F( field, w, 1, pixels );
		return field;
	};
	std::vector<simd_float4> normals, params;
	for ( uint32_t j = 0; j < 3; ++j )
		for ( float r : widths ) {
			const auto lobe =
				j == 0 ? kAaaLobeMarschnerHair : ( j == 1 ? kAaaLobeFabricSheen : kAaaLobeBasePbr );
			normals.push_back( f4( 0, 0, 1, j == 0 ? r : .52f ) );
			params.push_back( f4( 0, 1, r, float( kAaaLobeBasePbr | lobe ) / 255.f ) );
		}
	auto z = makeSharedTex2D( gpu, MTLPixelFormatR32Float, w, 1, MTLTextureUsageShaderRead );
	std::array<float, w> depth{};
	depth.fill( .5f );
	[z replaceRegion:MTLRegionMake2D( 0, 0, w, 1 )
		 mipmapLevel:0
		   withBytes:depth.data()
		 bytesPerRow:sizeof( depth )];
	auto base = rgba( std::vector<simd_float4>( w, f4( .45f, .25f, .1f, 0 ) ) );
	auto tangent = rgba( std::vector<simd_float4>( w, f4( 0, 1, 0, 0 ) ) );
	auto ao = rgba( std::vector<simd_float4>( w, f4( 0, 0, 0, .85f ) ) );
	auto normal = rgba( normals );
	auto lobes = rgba( params );
	auto diffuse = makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, w, 1, MTLTextureUsageShaderWrite );
	auto spec = makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, w, 1, MTLTextureUsageShaderWrite );
	simd_float4x4 axis{};
	axis.columns[3].w = 1;
	const auto dir = f3( std::sqrt( 1.f - .125f * .125f ), 0, .125f );
	auto u = makeAaaShadingUniforms( profile, axis, 100.f * dir, w, 1, 5.f, dir, 1.f, f3( 1, 1, 1 ), 0.f );
	AaaShadingModelsPipeline pipe;
	std::string err;
	need( pipe.initialize( gpu, lib, w, 1, profile, &err ), "Fibre coating init " + err );
	bool valid = true;
	for ( int coupled : { 0, 1 } ) {
		auto cmd = [queue commandBuffer];
		pipe.encodeUnifiedShade( cmd, u, z, base, normal, tangent, lobes, diffuse, spec, nil, nil,
								 coupled ? ao : nil );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Fibre material shade failed", cmd.error );
		auto pixels = readbackRgba16F( spec, w, 1 );
		for ( int j : { 0, 1, 2 } ) {
			auto p = pixels.data() + j * widths.size();
			std::printf( "Packed material %d coupled %d widths", j, coupled );
			for ( size_t i = 0; i < widths.size(); ++i ) {
				std::printf( " %.8g", p[i].x );
				need( std::isfinite( p[i].x + p[i].y + p[i].z ) && p[i].x >= 0, "Unbounded fibre response" );
				if ( j == 2 )
					need( simd_all( p[i].xyz == p[0].xyz ), "Inactive sheen changed base color" );
			}
			std::printf( "\n" );
			if ( j != 2 )
				valid = valid && p[1].x != p[2].x && p[2].x != p[3].x && p[1].x != p[3].x;
		}
	}
	need( valid, "Distinct fibre or cloth widths collapsed in the packed material" );
}

// A black conductor makes the response of a separate dielectric film measurable.
void verifySurfaceWidths( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib ) {
	constexpr uint32_t w = 8;
	auto field = [&]( MTLPixelFormat fmt, MTLTextureUsage usage = MTLTextureUsageShaderRead ) {
		return makeSharedTex2D( gpu, fmt, w, 1, usage );
	};
	auto rgba = [&]( std::vector<simd_float4> pixels ) {
		auto texture = field( MTLPixelFormatRGBA16Float );
		uploadRgba16F( texture, w, 1, pixels );
		return texture;
	};
	auto depth = field( MTLPixelFormatR32Float );
	std::array<float, w> near{};
	near.fill( .5f );
	[depth replaceRegion:MTLRegionMake2D( 0, 0, w, 1 )
			 mipmapLevel:0
			   withBytes:near.data()
			 bytesPerRow:sizeof near];
	auto base = rgba( std::vector<simd_float4>( w, f4( 0, 0, 0, 1 ) ) );
	auto normal = rgba( std::vector<simd_float4>( w, f4( 0, 0, 1, .52f ) ) );
	auto tangent = rgba( std::vector<simd_float4>( w, f4( 1, 0, 0, 0 ) ) );
	std::vector<simd_float4> params( w, f4( 0, 0, .18f, float( kAaaLobeBasePbr ) / 255.f ) );
	constexpr std::array r = { .02f, .032f, .05f };
	for ( size_t i = 0; i < r.size(); ++i )
		params[i] = f4( 1, 0, r[i], float( kAaaLobeBasePbr | kAaaLobeClearcoat ) / 255.f );
	auto lobe = rgba( params );
	std::vector<simd_float4> film( w, f4( 0, 0, 0, 0 ) );
	film[3] = f4( 1.5f, 0, 0, 1 ); // Beyond the rim, normal incidence.
	film[7] = f4( 1, 0, 0, 1 );	   // Preserve the original curved-edge probe.
	film[4] = f4( 1, 0, 0, 2 );
	film[5] = f4( 1, 0, 0, 1.5f );
	auto sheet = rgba( film );
	auto diffuse = field( MTLPixelFormatRGBA16Float, MTLTextureUsageShaderWrite );
	auto spec = field( MTLPixelFormatRGBA16Float, MTLTextureUsageShaderWrite );

	const auto water =
		engine::physics::thermo::makeBuiltinLiquidSpecies( engine::physics::thermo::kLiquidSpeciesFreshWater );
	auto table = [gpu newBufferWithBytes:&water length:sizeof water options:MTLResourceStorageModeShared];
	const auto ior = engine::physics::thermo::evalSpeciesAgeOptics( water, 0.f, 20.f, .55f, 1.f ).effectiveIor;
	const double waterF0 = std::pow( ( ior - 1. ) / ( ior + 1. ), 2. );
	AaaBrdfEvalInput in{};
	in.baseColorMetal = f4( 0, 0, 0, 1 );
	in.normalRough = f4( 0, 0, 1, .52f );
	in.viewThinFilm = f4( 0, 0, 1, 0 );
	in.lightThinIor = f4( 0, 0, 1, 1.5f );
	in.tangentAniso = f4( 1, 0, 0, 0 );
	in.flagsAux.x = kAaaLobeBasePbr;
	const std::array queries = { in, in };
	std::array states = { makeNeutralAaaLiquidDecayState(), makeNeutralAaaLiquidDecayState() };
	states[0].filmThicknessMm = states[1].filmThicknessMm = 1.5f;
	states[1].speciesId = 1;
	auto inputs = [gpu newBufferWithBytes:queries.data()
								   length:sizeof queries
								  options:MTLResourceStorageModeShared];
	auto coats = [gpu newBufferWithBytes:states.data()
								  length:sizeof states
								 options:MTLResourceStorageModeShared];
	auto out = [gpu newBufferWithLength:2 * sizeof( AaaBrdfEvalOutput ) options:MTLResourceStorageModeShared];
	const auto* response = static_cast<const AaaBrdfEvalOutput*>( out.contents );
	std::array<float, 3> peaks{};
	float firstGlaze = 0.f, firstDry = 0.f;
	const double t = ( 1.0 - .30 ) / ( 1.20 - .30 );
	const double edge = 1. - t * t * ( 3. - 2. * t );
	const double c = 1. - .35 * edge;
	const double ct = std::sqrt( 1. - ( 1. - c * c ) / ( ior * ior ) );
	const double rimF = .5 * ( std::pow( ( c - ior * ct ) / ( c + ior * ct ), 2. ) +
							   std::pow( ( ior * c - ct ) / ( ior * c + ct ), 2. ) );
	for ( size_t i = 0; i < r.size(); ++i ) {
		ConfigRegistry registry;
		registry.setEngineOverrideJson( "Render/Visuals/AaaShadingModels",
										std::string( "{\"liquid_film_roughness\":" ) + std::to_string( r[i] ) +
											"}" );
		const auto config = AaaShadingModelsConfig::loadDefaultConfig( registry );
		need( bool( config ) && config.value()->liquidFilmRoughness == r[i],
			  "Registry ignored liquid film width" );
		const auto& profile = *config.value();
		AaaShadingModelsPipeline pipe;
		std::string msg;
		need( pipe.initialize( gpu, lib, w, 1, profile, &msg ), "Liquid width pipeline " + msg );
		// Reconstruct one on-axis point for every material in the strip.
		simd_float4x4 axis{};
		axis.columns[3].w = 1.f;
		auto u = makeAaaShadingUniforms( profile, axis, f3( 0, 0, 100 ), w, 1, 5.f, f3( 0, 0, 1 ), .001f,
										 f3( 1, 1, 1 ), 0.f );
		auto cmd = [queue commandBuffer];
		bool rejected = false;
		try {
			pipe.encodeBrdfLiquidDecayBatch( cmd, u, inputs, coats, out, 2, table, 2 );
		} catch ( const std::invalid_argument& ) {
			rejected = true;
		}
		need( rejected, "Accepted two species in a single-entry table" );
		pipe.encodeBrdfLiquidDecayBatch( cmd, u, inputs, coats, out, 2, table );
		pipe.encodeUnifiedShade( cmd, u, depth, base, normal, tangent, lobe, diffuse, spec, table, sheet );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Liquid exposure command failed", cmd.error );
		const auto px = readbackRgba16F( spec, w, 1 );
		peaks[i] = px[3].x;
		const double analytic = waterF0 / ( 4. * M_PI * std::pow( double( r[i] ), 4. ) );
		const float power = u.keyLightDirIntensity.w * u.exposure;
		const double batch = response[0].specularOnly.x;
		std::printf( "film r %.4f spec %.8g batch %.8g expected %.8g clear %.7g %.7g %.7g dry %.7g\n", r[i],
					 peaks[i], batch, analytic, px[0].x, px[1].x, px[2].x, px[6].x );
		need( std::abs( batch / analytic - 1. ) < .001 &&
				  std::abs( peaks[i] / ( power * analytic ) - 1. ) < .002,
			  "Registered liquid film and shader disagree" );
		need( px[0].x > px[1].x && px[1].x > px[2].x && px[2].x > 0, "Clearcoat width lost at surface fetch" );
		need( std::abs( px[7].x / ( power * analytic * rimF / waterF0 ) - 1. ) < .002 && px[7].x > px[3].x,
			  "Film meniscus lost its Fresnel response" );
		if ( i == 0 ) {
			firstGlaze = px[0].x;
			firstDry = px[6].x;
			// The black substrate retains a quantised multiple-scatter term.
			need( firstDry >= 0 && firstDry <= 0x1p-24f, "Unexpected dry response above one half subnormal" );
		}
		need( firstGlaze == px[0].x && px[6].x == firstDry && px[6].w == 1, "Free water altered dry response" );
		need( px[4].w == 0 && px[5].w == 0 && response[1].specularOnly.w == 0,
			  "A missing or fractional fluid index sampled a different liquid" );
	}
	need( peaks[0] > peaks[1] && peaks[1] > peaks[2], "Film changes disappeared" );
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "Render/Visuals/AaaShadingModels",
								   R"({"liquid_motion_speed_mps":0.4,"liquid_motion_roughness":0.22})" );
		const auto update = AaaShadingModelsConfig::loadDefaultConfig( reg );
		need( bool( update ) && update.value()->liquidMotionSpeedMps == .4f &&
				  update.value()->liquidMotionRoughness == .22f,
			  "Flow roughness overrides did not reach the material" );
	}
	for ( const char* broken :
		  { R"({"liquid_motion_roughness":1.0001})", R"({"liquid_motion_speed_mps":0})",
			R"({"liquid_motion_speed_mps":false})", R"({"liquid_motion_roughness":-0.01})" } ) {
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "Render/Visuals/AaaShadingModels", broken );
		need( !AaaShadingModelsConfig::loadDefaultConfig( reg ), "Invalid motion width/speed accepted" );
	}
	for ( const char* value : { "-0.0001", "1.0001", "true" } ) {
		ConfigRegistry registry;
		registry.setEngineOverrideJson( "Render/Visuals/AaaShadingModels",
										std::string( "{\"liquid_film_roughness\":" ) + value + "}" );
		need( !AaaShadingModelsConfig::loadDefaultConfig( registry ), "Malformed film width accepted" );
	}
}

void runSuite1AaaShading( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const AaaShadingModelsConfig& cfg ) {
	id<MTLLibrary> lib = compileMetalUnifiedStrict( gpu, "OrraMetal/Engine/Render/Visuals/AaaShadingModels.h",
													"OrraMetal/Engine/Render/Visuals/AaaShadingModels.metal",
													"AaaShadingModels.metal" );
	verifySurfaceWidths( gpu, queue, lib );
	verifySheenEnergy( gpu, queue, lib, cfg );
	verifyFibreWidths( gpu, queue, lib, cfg );

	AaaShadingModelsPipeline pipe;
	std::string err;
	need( pipe.initialize( gpu, lib, 32u, 32u, cfg, &err ), "AaaShadingModelsPipeline init failed: " + err );

	const simd_float4x4 vp =
		makeLookAtPerspectiveReversedZ( f3( 0.0f, -200.0f, 150.0f ), f3( 0.0f, 0.0f, 0.0f ),
										f3( 0.0f, 0.0f, 1.0f ), 1.0f, 1.0f, 2.0f, 5000.0f );
	const AaaShadingUniforms u =
		makeAaaShadingUniforms( cfg, simd_inverse( vp ), f3( 0.0f, -200.0f, 150.0f ), 32u, 32u, 32.0f,
								f3( 0.0f, -0.35f, 0.93f ), 2.0f, f3( 1.0f, 1.0f, 1.0f ), 0.15f );

	// 1A. GPU Hemispherical White-Furnace across 6 liquid/oil/blood/meniscus/decay states x 2 view angles.
	// Uses 3-strategy Balance-Heuristic MIS (Cosine + Substrate GGX VNDF + Smooth Liquid-Coat GGX VNDF)
	// so mirror-smooth liquid/oil/meniscus coats (coatRough=0.045, alpha=0.002025) are accurately resolved.
	constexpr uint32_t kMisPerStrat = 512u;
	constexpr uint32_t kHemiSamples = kMisPerStrat * 3u;
	constexpr float kSubAlpha = 0.35f * 0.35f;
	constexpr float kCoatAlpha = 0.045f * 0.045f;

	auto hammersley2d = []( uint32_t i, uint32_t n ) noexcept -> simd_float2 {
		uint32_t bits = i;
		bits = ( bits << 16u ) | ( bits >> 16u );
		bits = ( ( bits & 0x55555555u ) << 1u ) | ( ( bits & 0xAAAAAAAAu ) >> 1u );
		bits = ( ( bits & 0x33333333u ) << 2u ) | ( ( bits & 0xCCCCCCCCu ) >> 2u );
		bits = ( ( bits & 0x0F0F0F0Fu ) << 4u ) | ( ( bits & 0xF0F0F0F0u ) >> 4u );
		bits = ( ( bits & 0x00FF00FFu ) << 8u ) | ( ( bits & 0xFF00FF00u ) >> 8u );
		const float vdc = float( bits ) * 2.3283064365386963e-10f;
		return f2( ( float( i ) + 0.5f ) / float( std::max( n, 1u ) ), vdc );
	};

	auto sampleCosHemi = []( simd_float2 xi ) noexcept -> simd_float3 {
		const float r = std::sqrt( std::clamp( xi.x, 0.0f, 1.0f ) );
		const float phi = kAaaTwoPi * xi.y;
		return f3( r * std::cos( phi ), r * std::sin( phi ), std::sqrt( std::max( 1.0f - xi.x, 0.0f ) ) );
	};

	auto sampleGgxVndf = []( simd_float3 v, float a, simd_float2 xi ) noexcept -> simd_float3 {
		const simd_float3 vh = simd_normalize( f3( a * v.x, a * v.y, v.z ) );
		const float lensq = vh.x * vh.x + vh.y * vh.y;
		const simd_float3 t1 =
			( lensq > 1e-8f ) ? ( f3( -vh.y, vh.x, 0.0f ) / std::sqrt( lensq ) ) : f3( 1.0f, 0.0f, 0.0f );
		const simd_float3 t2 = simd_cross( vh, t1 );
		const float r = std::sqrt( std::clamp( xi.x, 0.0f, 1.0f ) );
		const float phi = kAaaTwoPi * xi.y;
		const float sx = r * std::cos( phi );
		float sy = r * std::sin( phi );
		const float s = 0.5f * ( 1.0f + vh.z );
		sy = ( 1.0f - s ) * std::sqrt( std::max( 1.0f - sx * sx, 0.0f ) ) + s * sy;
		const float sz = std::sqrt( std::max( 1.0f - sx * sx - sy * sy, 0.0f ) );
		const simd_float3 nh = t1 * sx + t2 * sy + vh * sz;
		const simd_float3 h = simd_normalize( f3( a * nh.x, a * nh.y, std::max( nh.z, 1e-5f ) ) );
		return simd_normalize( h * ( 2.0f * simd_dot( v, h ) ) - v );
	};

	auto pdfGgxVndf = []( simd_float3 v, simd_float3 l, float a ) noexcept -> float {
		if ( v.z <= 1e-4f || l.z <= 1e-4f ) {
			return 0.0f;
		}
		const simd_float3 h = simd_normalize( v + l );
		if ( h.z <= 1e-5f ) {
			return 0.0f;
		}
		const float a2 = a * a;
		const float denom = h.z * h.z * ( a2 - 1.0f ) + 1.0f;
		const float d = a2 / std::max( kAaaPi * denom * denom, 1e-14f );
		const float lamV =
			0.5f * ( -1.0f + std::sqrt( 1.0f + a2 * std::max( 1.0f - v.z * v.z, 0.0f ) / ( v.z * v.z ) ) );
		return ( d / ( 1.0f + lamV ) ) / std::max( 4.0f * v.z, 1e-6f );
	};

	auto runFurnaceCase = [&]( const AaaSurfaceLiquidDecayState& state, float ndotV,
							   simd_float3& outSpecIntegral ) -> simd_float3 {
		const float sinV = std::sqrt( std::max( 1.0f - ndotV * ndotV, 0.0f ) );
		const simd_float3 V = f3( sinV, 0.0f, ndotV );

		std::vector<AaaBrdfEvalInput> in( kHemiSamples );
		std::vector<AaaSurfaceLiquidDecayState> states( kHemiSamples, state );
		std::vector<float> sampleWeights( kHemiSamples, 0.0f );
		constexpr float kStratW = 1.0f / 3.0f;
		const float invN = 1.0f / float( kHemiSamples );

		for ( uint32_t i = 0u; i < kHemiSamples; ++i ) {
			simd_float3 L;
			if ( i < kMisPerStrat ) {
				L = sampleCosHemi( hammersley2d( i, kMisPerStrat ) );
			} else if ( i < 2u * kMisPerStrat ) {
				L = sampleGgxVndf( V, kSubAlpha, hammersley2d( i - kMisPerStrat, kMisPerStrat ) );
			} else {
				L = sampleGgxVndf( V, kCoatAlpha, hammersley2d( i - 2u * kMisPerStrat, kMisPerStrat ) );
			}
			if ( L.z > 1e-5f ) {
				const float mixPdf = kStratW * ( L.z * kAaaInvPi + pdfGgxVndf( V, L, kSubAlpha ) +
												 pdfGgxVndf( V, L, kCoatAlpha ) );
				if ( mixPdf > 1e-10f ) {
					sampleWeights[i] = invN / mixPdf;
				}
			} else {
				L = f3( 0.0f, 0.0f, -1.0f );
			}
			AaaBrdfEvalInput q{};
			q.baseColorMetal = f4( 1.0f, 1.0f, 1.0f, 0.0f );
			q.normalRough = f4( 0.0f, 0.0f, 1.0f, 0.35f );
			q.tangentAniso = f4( 1.0f, 0.0f, 0.0f, 0.0f );
			q.viewThinFilm = f4( V.x, V.y, V.z, 0.0f );
			q.lightThinIor = f4( L.x, L.y, L.z, 1.5f );
			q.coatSheen = f4( 0.0f, 0.1f, 0.0f, 0.5f );
			q.flagsAux =
				simd_make_uint4( kAaaLobeBasePbr | kAaaLobeKullaContyMs | kAaaLobeThinFilm, 0u, 0u, 0u );
			in[i] = q;
		}
		id<MTLBuffer> inBuf = [gpu newBufferWithBytes:in.data()
											   length:in.size() * sizeof( AaaBrdfEvalInput )
											  options:MTLResourceStorageModeShared];
		id<MTLBuffer> stBuf = [gpu newBufferWithBytes:states.data()
											   length:states.size() * sizeof( AaaSurfaceLiquidDecayState )
											  options:MTLResourceStorageModeShared];
		id<MTLBuffer> outBuf = [gpu newBufferWithLength:kHemiSamples * sizeof( AaaBrdfEvalOutput )
												options:MTLResourceStorageModeShared];

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		pipe.encodeBrdfLiquidDecayBatch( cmd, u, inBuf, stBuf, outBuf, kHemiSamples );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "aaaBrdfLiquidDecayBatchKernel failed",
			  cmd.error );

		const auto* res = static_cast<const AaaBrdfEvalOutput*>( outBuf.contents );
		simd_float3 total = f3( 0.0f, 0.0f, 0.0f );
		simd_float3 spec = f3( 0.0f, 0.0f, 0.0f );
		for ( uint32_t i = 0u; i < kHemiSamples; ++i ) {
			checkFinite4( res[i].diffuseSpecSum );
			checkFinite4( res[i].specularOnly );
			total += res[i].diffuseSpecSum.xyz * sampleWeights[i];
			spec += res[i].specularOnly.xyz * sampleWeights[i];
		}
		outSpecIntegral = spec;
		return total;
	};

	const AaaSurfaceLiquidDecayState stDry = makeNeutralAaaLiquidDecayState();

	AaaSurfaceLiquidDecayState stWater = makeNeutralAaaLiquidDecayState();
	stWater.speciesId = kLiquidSpeciesFreshWater;
	stWater.filmThicknessMm = 0.50f;
	stWater.poreSaturation01 = 0.80f;
	stWater.porosity01 = 0.65f;

	AaaSurfaceLiquidDecayState stOilAiry = makeNeutralAaaLiquidDecayState();
	stOilAiry.speciesId = kLiquidSpeciesCrudeMotorOil;
	stOilAiry.filmThicknessMm = 0.00042f; // 420 nm Airy thin oil slick
	stOilAiry.poreSaturation01 = 0.25f;
	stOilAiry.porosity01 = 0.40f;

	AaaSurfaceLiquidDecayState stBlood = makeNeutralAaaLiquidDecayState();
	stBlood.speciesId = kLiquidSpeciesArterialBlood;
	stBlood.filmThicknessMm = 0.35f;
	stBlood.poreSaturation01 = 0.75f;
	stBlood.stainConc01 = 0.85f;
	stBlood.porosity01 = 0.65f;

	AaaSurfaceLiquidDecayState stMeniscus = stWater;
	stMeniscus.filmThicknessMm = 0.25f;
	stMeniscus.meniscusEdge01 = 1.0f;

	AaaSurfaceLiquidDecayState stDecay = makeNeutralAaaLiquidDecayState();
	stDecay.decayAlbedoBlend = f4( 0.35f, 0.28f, 0.20f, 0.60f );
	stDecay.decayRoughDelta = 0.30f;
	stDecay.decayCavityAo = 0.45f;
	stDecay.decayThinFilmNm = 360.0f;
	stDecay.decayThinFilmIor = 1.65f;
	stDecay.decayGlintBoost = 0.75f;

	const std::array<std::pair<const char*, AaaSurfaceLiquidDecayState>, 6> cases = { {
		{ "DryWhite", stDry },
		{ "WetWater", stWater },
		{ "OilAiry420nm", stOilAiry },
		{ "BloodFilmStain", stBlood },
		{ "WaterMeniscusRim", stMeniscus },
		{ "DecayCavityAoFilm", stDecay },
	} };

	float maxEnergySeen = 0.0f;
	simd_float3 dryE85{};
	simd_float3 bloodE85{};
	simd_float3 decayE85{};
	simd_float3 waterSpec25{};
	simd_float3 meniscusSpec25{};
	simd_float3 oilSpec85{};
	simd_float3 waterSpec85{};

	for ( const auto& [name, st] : cases ) {
		for ( float ndv : { 0.85f, 0.25f } ) {
			simd_float3 specE{};
			const simd_float3 totE = runFurnaceCase( st, ndv, specE );
			const float maxCh = std::max( { totE.x, totE.y, totE.z } );
			maxEnergySeen = std::max( maxEnergySeen, maxCh );
			need( totE.x >= 0.0f && totE.y >= 0.0f && totE.z >= 0.0f && maxCh <= 1.005f,
				  std::string( "White-Furnace energy conservation violated on " ) + name +
					  " (NdotV=" + std::to_string( ndv ) + ", E=" + std::to_string( maxCh ) + ")" );
			if ( std::strcmp( name, "DryWhite" ) == 0 && ndv > 0.5f ) {
				dryE85 = totE;
			} else if ( std::strcmp( name, "BloodFilmStain" ) == 0 && ndv > 0.5f ) {
				bloodE85 = totE;
			} else if ( std::strcmp( name, "DecayCavityAoFilm" ) == 0 && ndv > 0.5f ) {
				decayE85 = totE;
			} else if ( std::strcmp( name, "WetWater" ) == 0 ) {
				if ( ndv < 0.5f ) {
					waterSpec25 = specE;
				} else {
					waterSpec85 = specE;
				}
			} else if ( std::strcmp( name, "WaterMeniscusRim" ) == 0 && ndv < 0.5f ) {
				meniscusSpec25 = specE;
			} else if ( std::strcmp( name, "OilAiry420nm" ) == 0 && ndv > 0.5f ) {
				oilSpec85 = specE;
			}
		}
	}

	need( dryE85.x > 0.90f && dryE85.x <= 1.005f, "Dry neutral white furnace must stay in [0.90, 1.005]" );
	need( bloodE85.x > bloodE85.y * 2.2f && bloodE85.x > bloodE85.z * 2.5f,
		  "Blood wet film + Kubelka-Munk stain must strongly favor red reflectance over green/blue" );
	need( lumaRgb( decayE85 ) < lumaRgb( dryE85 ) * 0.55f,
		  "Decay cavity AO + dark patina must significantly attenuate integrated surface reflectance" );
	need( lumaRgb( meniscusSpec25 ) > lumaRgb( waterSpec25 ) * 1.15f,
		  "Meniscus edge rim must boost grazing liquid specular glint" );
	const float oilChroma = std::max( { oilSpec85.x, oilSpec85.y, oilSpec85.z } ) -
							std::min( { oilSpec85.x, oilSpec85.y, oilSpec85.z } );
	const float waterChroma = std::max( { waterSpec85.x, waterSpec85.y, waterSpec85.z } ) -
							  std::min( { waterSpec85.x, waterSpec85.y, waterSpec85.z } );
	need( oilChroma > waterChroma + 0.001f,
		  "420 nm Airy oil film must exhibit stronger chromatic iridescent specular split than clear water" );

	// 1B. Perforation cutout (alphaVis == 0) & HDR ember/biolum emissive contribution
	{
		std::array<AaaBrdfEvalInput, 3> probeIn{};
		std::array<AaaSurfaceLiquidDecayState, 3> probeSt = { stDry, stDry, stDry };
		for ( uint32_t i = 0u; i < 3u; ++i ) {
			probeIn[i].baseColorMetal = f4( 0.8f, 0.8f, 0.8f, 0.0f );
			probeIn[i].normalRough = f4( 0.0f, 0.0f, 1.0f, 0.4f );
			probeIn[i].tangentAniso = f4( 1.0f, 0.0f, 0.0f, 0.0f );
			probeIn[i].viewThinFilm = f4( 0.0f, 0.0f, 1.0f, 0.0f );
			probeIn[i].lightThinIor = f4( 0.0f, 0.0f, ( i == 2u ? -1.0f : 1.0f ), 1.5f );
			probeIn[i].coatSheen = f4( 0.0f, 0.1f, 0.0f, 0.5f );
			probeIn[i].flagsAux = simd_make_uint4( kAaaLobeBasePbr | kAaaLobeKullaContyMs, 0u, 0u, 0u );
		}
		probeSt[1].decayPerforation01 = 0.80f;
		probeSt[1].decayEmissiveFlags = f4( 0.0f, 0.0f, 0.0f, 0.50f );
		probeSt[2].decayEmissiveFlags = f4( 4.2f, 1.1f, 0.15f, 0.50f ); // Thermal ember glow with NdotL == 0

		id<MTLBuffer> inBuf = [gpu newBufferWithBytes:probeIn.data()
											   length:sizeof( probeIn )
											  options:MTLResourceStorageModeShared];
		id<MTLBuffer> stBuf = [gpu newBufferWithBytes:probeSt.data()
											   length:sizeof( probeSt )
											  options:MTLResourceStorageModeShared];
		id<MTLBuffer> outBuf = [gpu newBufferWithLength:sizeof( AaaBrdfEvalOutput ) * 3u
												options:MTLResourceStorageModeShared];
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		pipe.encodeBrdfLiquidDecayBatch( cmd, u, inBuf, stBuf, outBuf, 3u );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Perforation/emissive probe failed", cmd.error );

		const auto* res = static_cast<const AaaBrdfEvalOutput*>( outBuf.contents );
		need( res[0].specularOnly.w > 0.99f && lumaRgb( res[0].diffuseSpecSum.xyz ) > 0.1f,
			  "Intact surface must have alphaVis == 1 and positive reflectance" );
		need( res[1].specularOnly.w == 0.0f && res[1].diffuseSpecSum.x == 0.0f &&
				  res[1].diffuseSpecSum.y == 0.0f && res[1].diffuseSpecSum.z == 0.0f,
			  "Perforated decay hole must mask alphaVis == 0 and radiance == 0" );
		need( std::abs( res[2].diffuseSpecSum.x - 4.2f ) < 1e-3f &&
				  std::abs( res[2].diffuseSpecSum.y - 1.1f ) < 1e-3f &&
				  std::abs( res[2].diffuseSpecSum.z - 0.15f ) < 1e-3f,
			  "Emissive ember/bioluminescence must contribute exact HDR radiance even when unlit" );
	}

	// 1C. Full-screen aaaUnifiedShadeKernel pass with buffer(1) & texture(7..8)
	{
		constexpr uint32_t kW = 32u;
		constexpr uint32_t kH = 32u;
		id<MTLTexture> texDepth =
			makeSharedTex2D( gpu, MTLPixelFormatR32Float, kW, kH, MTLTextureUsageShaderRead );
		id<MTLTexture> texAlbedo =
			makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderRead );
		id<MTLTexture> texNormal =
			makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderRead );
		id<MTLTexture> texTang =
			makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderRead );
		id<MTLTexture> texLobe =
			makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderRead );
		id<MTLTexture> texLiq =
			makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderRead );
		id<MTLTexture> texDec =
			makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderRead );
		id<MTLTexture> outDiff =
			makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderWrite );
		id<MTLTexture> outSpec =
			makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderWrite );

		std::vector<float> depths( kW * kH, 0.5f );
		[texDepth replaceRegion:MTLRegionMake2D( 0u, 0u, kW, kH )
					mipmapLevel:0u
					  withBytes:depths.data()
					bytesPerRow:kW * sizeof( float )];

		std::vector<simd_float4> albedo( kW * kH, f4( 0.85f, 0.85f, 0.85f, 0.0f ) );
		std::vector<simd_float4> normal( kW * kH, f4( 0.0f, 0.0f, 1.0f, 0.35f ) );
		std::vector<simd_float4> tang( kW * kH, f4( 1.0f, 0.0f, 0.0f, 0.0f ) );
		std::vector<simd_float4> lobe(
			kW * kH, f4( 0.0f, 0.0f, 0.5f, float( kAaaLobeBasePbr | kAaaLobeKullaContyMs ) / 255.0f ) );
		std::vector<simd_float4> liq( kW * kH, f4( 0.0f, 0.0f, 0.0f, 0.0f ) );
		std::vector<simd_float4> dec( kW * kH, f4( 0.0f, 0.0f, 0.0f, 1.0f ) );

		for ( uint32_t y = 0u; y < kH; ++y ) {
			for ( uint32_t x = 0u; x < kW; ++x ) {
				const size_t idx = size_t( y ) * kW + x;
				if ( x >= 16u && y < 16u ) {
					// Q1: ArterialBlood film + stain (speciesId + 1 = 3.0)
					liq[idx] = f4( 0.40f, 0.75f, 0.85f, float( kLiquidSpeciesArterialBlood + 1u ) );
				} else if ( x < 16u && y >= 16u ) {
					// Q2: CrudeMotorOil Airy slick (speciesId + 1 = 5.0)
					liq[idx] = f4( 0.00042f, 0.40f, 0.20f, float( kLiquidSpeciesCrudeMotorOil + 1u ) );
				} else if ( x >= 16u && y >= 16u ) {
					// Q3: Moth-eaten decay perforation hole (aoOrPerf = -0.85 < 0)
					dec[idx] = f4( 0.0f, 0.0f, 0.0f, -0.85f );
				}
			}
		}
		uploadRgba16F( texAlbedo, kW, kH, albedo );
		uploadRgba16F( texNormal, kW, kH, normal );
		uploadRgba16F( texTang, kW, kH, tang );
		uploadRgba16F( texLobe, kW, kH, lobe );
		uploadRgba16F( texLiq, kW, kH, liq );
		uploadRgba16F( texDec, kW, kH, dec );

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		pipe.encodeUnifiedShade( cmd, u, texDepth, texAlbedo, texNormal, texTang, texLobe, outDiff, outSpec,
								 pipe.defaultSpeciesBuffer(), texLiq, texDec );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "aaaUnifiedShadeKernel failed", cmd.error );

		const auto diffPx = readbackRgba16F( outDiff, kW, kH );
		const auto specPx = readbackRgba16F( outSpec, kW, kH );
		const simd_float4 q0Diff = diffPx[8u * kW + 8u];
		const simd_float4 q1Blood = diffPx[8u * kW + 24u];
		const simd_float4 q3PerfD = diffPx[24u * kW + 24u];
		const simd_float4 q3PerfS = specPx[24u * kW + 24u];

		need( lumaRgb( q0Diff.xyz ) > 0.1f, "Dry quadrant must receive direct diffuse shading" );
		need( q1Blood.x > q1Blood.y * 2.0f && q1Blood.x > q1Blood.z * 2.5f,
			  "Unified shade ArterialBlood quadrant must cast crimson stained/absorbed diffuse" );
		need( q3PerfS.w == 0.0f && lumaRgb( q3PerfD.xyz ) == 0.0f && lumaRgb( q3PerfS.xyz ) == 0.0f,
			  "Unified shade decay perforation quadrant must output alpha == 0 and zero radiance" );
	}

	std::printf( "[PASS] Suite 1: AaaShadingModels | White-Furnace maxE=%.4f (<=1.005), blood/oil/meniscus/AO/"
				 "perforation/emissive & unifiedShade tex(7..8) verified\n",
				 maxEnergySeen );
}

// ============================================================================
// Suite 2: HybridReflections — Per-Species IOR/Fresnel, Airy Oil, Blood & Meniscus
// ============================================================================
void runSuite2HybridReflections( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
								 const HybridReflectionsConfig& cfg,
								 const engine::streaming::ShaderStreamerConfig& cache ) {
	const LiquidSpeciesGpu spWater = makeBuiltinLiquidSpecies( kLiquidSpeciesFreshWater );
	const LiquidSpeciesGpu spOil = makeBuiltinLiquidSpecies( kLiquidSpeciesCrudeMotorOil );
	const LiquidSpeciesGpu spBlood = makeBuiltinLiquidSpecies( kLiquidSpeciesArterialBlood );

	// 2A. CPU reference multi-species optics invariants (water vs oil vs blood + capillary damping + meniscus)
	const auto optWater =
		evaluateLiquidSpeciesFilmOptics( 0.85f, 0.4f, 1.0f, 0.20f, spWater, 0.0f, 20.0f, 0.55f );
	const auto optOil =
		evaluateLiquidSpeciesFilmOptics( 0.85f, 0.4f, 1.0f, 0.000042f, spOil, 0.0f, 20.0f, 0.55f );
	const auto optBlood =
		evaluateLiquidSpeciesFilmOptics( 0.85f, 0.4f, 1.0f, 0.045f, spBlood, 0.0f, 20.0f, 0.55f );

	need( std::abs( optWater.effectiveIor - 1.333f ) < 1e-3f &&
			  std::abs( optOil.effectiveIor - 1.485f ) < 1e-3f &&
			  std::abs( optBlood.effectiveIor - 1.390f ) < 1e-3f,
		  "HybridReflections must use per-species IOR (water=1.333, oil=1.485, blood=1.390)" );
	need( optOil.f0Normal > optBlood.f0Normal && optBlood.f0Normal > optWater.f0Normal,
		  "Fresnel F0(ior) must strictly order oil > blood > water" );
	need( optOil.capillaryDamping < optWater.capillaryDamping * 0.15f,
		  "Viscous crude oil must strongly damp capillary ripples relative to fresh water" );
	need( optBlood.beerTransRgb.x > optBlood.beerTransRgb.y * 5.0f &&
			  optBlood.beerTransRgb.x > optBlood.beerTransRgb.z * 8.0f,
		  "Arterial blood film must exhibit strong crimson Beer-Lambert spectral selectivity" );

	for ( uint32_t s = 0u; s < kLiquidSpeciesBuiltinCount; ++s ) {
		const LiquidSpeciesGpu sp = makeBuiltinLiquidSpecies( s );
		for ( float ci : { 0.08f, 0.45f, 0.95f } ) {
			const auto r = evaluateLiquidSpeciesFilmOptics( ci, 0.5f, 1.0f, 0.1f, sp, 0.0f, 20.0f, 0.55f );
			checkFinite3( r.fresnelRgb );
			checkFinite3( r.totalTransmitRgb );
			const simd_float3 sum = r.fresnelRgb + r.totalTransmitRgb;
			need( sum.x <= 1.0005f && sum.y <= 1.0005f && sum.z <= 1.0005f,
				  "Liquid film reflection + Beer-Lambert transmission must strictly satisfy R + T <= 1.0" );
		}
	}

	// Meniscus normal tilt + viscous capillary damping verification
	const simd_float3 nFlat = f3( 0.0f, 0.0f, 1.0f );
	const simd_float3 nWaterRipple = hybrid_refl_ref::perturbLiquidRippleAndMeniscusNormal(
		nFlat, f3( 12.0f, 7.0f, 0.0f ), 1.0f, 1.0f, 0.45f, optWater.capillaryDamping, f2( 0.0f, 0.0f ), 0.0f );
	const simd_float3 nOilRipple = hybrid_refl_ref::perturbLiquidRippleAndMeniscusNormal(
		nFlat, f3( 12.0f, 7.0f, 0.0f ), 1.0f, 1.0f, 0.45f, optOil.capillaryDamping, f2( 0.0f, 0.0f ), 0.0f );
	const simd_float3 nMeniscus = hybrid_refl_ref::perturbLiquidRippleAndMeniscusNormal(
		nFlat, f3( 0.0f, 0.0f, 0.0f ), 1.0f, 0.0f, 0.0f, 1.0f, f2( 1.0f, 0.0f ),
		hybridReflMeniscusTiltGain( spWater ) );
	need( ( 1.0f - nOilRipple.z ) < ( 1.0f - nWaterRipple.z ) + 1e-5f,
		  "Viscous oil capillary ripple normal deflection must be strictly <= fresh water" );
	need( std::abs( nMeniscus.x ) > 0.12f && nMeniscus.z < 0.99f,
		  "Meniscus gradient must visibly tilt liquid surface normal" );

	// 2B. Live Metal GPU hybridReflCompositeWaterKernel (buffer(1), texture(6..7))
	id<MTLLibrary> lib = compileMetalUnifiedStrict( gpu, "OrraMetal/Engine/Render/Visuals/HybridReflections.h",
													"OrraMetal/Engine/Render/Visuals/HybridReflections.metal",
													"HybridReflections.metal" );

	constexpr uint32_t kW = 32u;
	constexpr uint32_t kH = 32u;
	HybridReflectionsPipeline pipe;
	std::string err;
	engine::streaming::ResidentPrograms programs( gpu, lib, cache, "surface-reflections" );
	need( pipe.initialize( programs, kW, kH, cfg, &err ), "HybridReflectionsPipeline init failed: " + err );

	const simd_float3 camPos = f3( 0.0f, -140.0f, 200.0f );
	const simd_float4x4 vp = makeLookAtPerspectiveReversedZ(
		camPos, f3( 0.0f, 0.0f, 0.0f ), f3( 0.0f, 0.0f, 1.0f ), 0.25f, 1.0f, 2.0f, 5000.0f );
	HybridReflectionsUniforms u =
		makeHybridReflectionsUniforms( cfg, vp, vp, camPos, 0.0f, kW, kH, 1u, 64u, 1u, 0u, false );
	u.skyZenithRain.w = 0.0f; // Disable rain ripples for clean deterministic stripe comparison
	u.flags |= kHybridReflFlagSpeciesOptics;

	id<MTLTexture> texDepth = makeSharedTex2D( gpu, MTLPixelFormatR32Float, kW, kH, MTLTextureUsageShaderRead );
	id<MTLTexture> texNormal =
		makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderRead );
	id<MTLTexture> texWet =
		makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderRead );
	id<MTLTexture> texSub =
		makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderRead );
	id<MTLTexture> texRefl =
		makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderRead );
	id<MTLTexture> texSpState =
		makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderRead );
	id<MTLTexture> texMenPor =
		makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderRead );
	id<MTLTexture> texOut =
		makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH, MTLTextureUsageShaderWrite );

	std::vector<float> depths( kW * kH, 0.5f );
	[texDepth replaceRegion:MTLRegionMake2D( 0u, 0u, kW, kH )
				mipmapLevel:0u
				  withBytes:depths.data()
				bytesPerRow:kW * sizeof( float )];

	std::vector<simd_float4> normal( kW * kH, f4( 0.0f, 0.0f, 1.0f, 0.4f ) );
	std::vector<simd_float4> wet( kW * kH, f4( 1.0f, 0.0f, 0.0f, 0.2f ) );
	std::vector<simd_float4> spState( kW * kH );
	std::vector<simd_float4> menPor( kW * kH, f4( 0.0f, 0.0f, 0.70f, 1.52f ) );

	// 4 vertical stripes so row y == 16 shares identical view incidence angle across all 4 species!
	for ( uint32_t y = 0u; y < kH; ++y ) {
		for ( uint32_t x = 0u; x < kW; ++x ) {
			const size_t idx = size_t( y ) * kW + x;
			if ( x < 8u ) {
				// Stripe 0: FreshWater (n = 1.333), 2 mm
				spState[idx] = f4( float( kLiquidSpeciesFreshWater ), 0.0f, 2.0f, 1.0f );
			} else if ( x < 16u ) {
				// Stripe 1: CrudeMotorOil (n = 1.485 + Airy 320 nm thin oil slick)
				spState[idx] = f4( float( kLiquidSpeciesCrudeMotorOil ), 0.0f, 0.00032f, 1.0f );
			} else if ( x < 24u ) {
				// Stripe 2: FreshWater with meniscus slope gradient tilting N away from camera
				spState[idx] = f4( float( kLiquidSpeciesFreshWater ), 0.0f, 2.0f, 1.0f );
				menPor[idx] = f4( 0.0f, -2.0f, 0.70f, 1.52f );
			} else {
				// Stripe 3: ArterialBlood (n = 1.390 + deep red Beer-Lambert absorption), 0.45 mm film
				spState[idx] = f4( float( kLiquidSpeciesArterialBlood ), 0.0f, 0.45f, 1.0f );
			}
		}
	}
	uploadRgba16F( texNormal, kW, kH, normal );
	uploadRgba16F( texWet, kW, kH, wet );
	uploadRgba16F( texSpState, kW, kH, spState );
	uploadRgba16F( texMenPor, kW, kH, menPor );

	auto runComposite = [&]( simd_float4 subVal, simd_float4 reflVal ) -> std::vector<simd_float4> {
		uploadRgba16F( texSub, kW, kH, std::vector<simd_float4>( kW * kH, subVal ) );
		uploadRgba16F( texRefl, kW, kH, std::vector<simd_float4>( kW * kH, reflVal ) );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		pipe.encodeCompositeWater( cmd, u, texDepth, texNormal, texWet, texSub, texOut,
								   pipe.defaultSpeciesBuffer(), texSpState, texMenPor, texRefl );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "hybridReflCompositeWaterKernel failed",
			  cmd.error );
		return readbackRgba16F( texOut, kW, kH );
	};

	// Pass A: White furnace (substrate = 1, refl = 1) -> EVERY pixel strictly <= 1.005!
	const auto furnacePx = runComposite( f4( 1.0f, 1.0f, 1.0f, 1.0f ), f4( 1.0f, 1.0f, 1.0f, 1.0f ) );
	float maxFurnace = 0.0f;
	for ( const auto& p : furnacePx ) {
		maxFurnace = std::max( maxFurnace, std::max( { p.x, p.y, p.z } ) );
	}
	need( maxFurnace <= 1.005f, "HybridReflections composite white-furnace exceeded 1.005!" );

	// Pass B: Isolate Fresnel reflection (substrate = 0, refl = 1) -> Oil > Water & Airy chroma > 0!
	const auto reflOnlyPx = runComposite( f4( 0.0f, 0.0f, 0.0f, 1.0f ), f4( 1.0f, 1.0f, 1.0f, 1.0f ) );
	const simd_float3 rWater = reflOnlyPx[16u * kW + 4u].xyz;
	const simd_float3 rOil = reflOnlyPx[16u * kW + 12u].xyz;
	const simd_float3 rMeniscus = reflOnlyPx[16u * kW + 20u].xyz;
	const simd_float3 rBlood = reflOnlyPx[16u * kW + 27u].xyz;
	const float oilReflChroma = std::max( { rOil.x, rOil.y, rOil.z } ) - std::min( { rOil.x, rOil.y, rOil.z } );
	need( lumaRgb( rOil ) > lumaRgb( rWater ) * 1.35f && oilReflChroma > 0.005f,
		  "GPU CrudeMotorOil Fresnel must exceed FreshWater and show Airy thin-film chroma!" );
	need( std::abs( rWater.x - rWater.z ) < 1e-3f, "FreshWater dielectric Fresnel must be achromatic!" );
	need( lumaRgb( rBlood ) > lumaRgb( rWater ) * 1.15f,
		  "ArterialBlood (n=1.390) Fresnel must exceed FreshWater (n=1.333)!" );
	need( std::abs( lumaRgb( rMeniscus ) - lumaRgb( rWater ) ) > 0.01f,
		  "Meniscus normal perturbation must shift Fresnel reflectance at contact edge!" );

	// Pass C: Isolate Beer-Lambert transmission (substrate = 1, refl = 0) -> Blood crimson vs Water clear!
	const auto transOnlyPx = runComposite( f4( 1.0f, 1.0f, 1.0f, 1.0f ), f4( 0.0f, 0.0f, 0.0f, 1.0f ) );
	const simd_float3 tWater = transOnlyPx[16u * kW + 4u].xyz;
	const simd_float3 tBlood = transOnlyPx[16u * kW + 27u].xyz;
	need( lumaRgb( tWater ) > 0.70f && tBlood.x > tBlood.y * 4.0f && tBlood.x > tBlood.z * 6.0f,
		  "GPU ArterialBlood composite transmission must strongly transmit red and absorb green/blue!" );

	// Read the hit metadata that actually drives spatial and temporal filtering.
	// The same glass settings must reach the trace and the direct-light coat.
	MTLTextureDescriptor* vd = [MTLTextureDescriptor new];
	vd.textureType = MTLTextureType3D;
	vd.pixelFormat = MTLPixelFormatRGBA16Float;
	vd.width = vd.height = vd.depth = 2;
	vd.usage = MTLTextureUsageShaderRead;
	vd.storageMode = MTLStorageModeShared;
	id<MTLTexture> volume = [gpu newTextureWithDescriptor:vd];
	need( volume != nil, "Could not allocate irradiance volume" );
	std::array<uint16_t, 32> black{};
	[volume replaceRegion:MTLRegionMake3D( 0, 0, 0, 2, 2, 2 )
			  mipmapLevel:0
					slice:0
				withBytes:black.data()
			  bytesPerRow:16
			bytesPerImage:32];
	for ( unsigned y = 0; y < kH; ++y ) {
		for ( unsigned x = 0; x < kW; ++x ) {
			const size_t i = y * kW + x;
			const unsigned lane = x / 4;
			normal[i] = f4( 0, 0, 1, .375f );
			wet[i] = f4( lane == 0 ? 0.f : ( y < 16 ? 1.f : .5f ), 0, 0, lane == 6 ? .015625f : 0.f );
			spState[i] = f4(
				lane == 2 ? 1.5f : float( lane == 4 ? kLiquidSpeciesArterialBlood : kLiquidSpeciesFreshWater ),
				lane == 4 ? 3600.f : 0.f,
				lane == 1				? 0.f
				: lane >= 4 && lane < 6 ? .15625f
										: 3.f,
				lane < 6 ? 1.f : 0.f );
			menPor[i] = f4( 0, 0, .7f, 1.52f );
		}
	}
	uploadRgba16F( texNormal, kW, kH, normal );
	uploadRgba16F( texWet, kW, kH, wet );
	uploadRgba16F( texSpState, kW, kH, spState );
	uploadRgba16F( texMenPor, kW, kH, menPor );
	for ( float width : { .02f, .032f, .05f, .16f } ) {
		ConfigRegistry registry;
		registry.setEngineOverrideJson( "Render/Visuals/AaaShadingModels",
										std::string( "{\"liquid_film_roughness\":" ) + std::to_string( width ) +
											"}" );
		const auto profile = AaaShadingModelsConfig::loadDefaultConfig( registry );
		need( bool( profile ) && profile.value()->liquidFilmRoughness == width, "Width override was lost" );
		for ( bool active : { true, false } ) {
			auto params = makeHybridReflectionsUniforms(
				cfg, vp, vp, camPos, 0.f, kW, kH, 1, 64, 1, 0, false,
				ReflectionFilm{ profile.value()->liquidFilmRoughness, 14.f, .38f } );
			params.skyZenithRain.w = 0.f;
			if ( !active )
				params.flags &= ~kHybridReflFlagWaterFilmOptics;
			id<MTLCommandBuffer> commands = [queue commandBuffer];
			pipe.encodeExecute( commands, params, texDepth, texSub, texNormal, texWet, volume, nil, nil,
								pipe.defaultSpeciesBuffer(), texSpState, texMenPor );
			pipe.encodeCompositeWater( commands, params, texDepth, texNormal, texWet, texSub, texOut,
									   pipe.defaultSpeciesBuffer(), texSpState, texMenPor, texRefl );
			[commands commit];
			[commands waitUntilCompleted];
			need( commands.status == MTLCommandBufferStatusCompleted, "Wet reflection trace failed",
				  commands.error );
			auto meta = pipe.hitMetaTexture();
			const auto tw = uint32_t( meta.width ), th = uint32_t( meta.height );
			need( meta.pixelFormat == MTLPixelFormatRG16Float && tw * th > 0, "Trace metadata missing" );
			auto pixels = readbackPrivateHalf( gpu, queue, meta, tw, th );
			auto composed = readbackRgba16F( texOut, kW, kH );
			const unsigned scale = kW / tw;
			float worst = 0.f;
			for ( unsigned y = 0; y < th; ++y )
				for ( unsigned x = 0; x < tw; ++x ) {
					const size_t i = y * scale * kW + x * scale;
					const unsigned lane = x * scale / 4;
					const float measured = pixels[y * tw + x].y;
					const float coverage = wet[i].x;
					float desired = .375f;
					if ( active && lane >= 3 ) {
						const float filmMm = lane == 6	 ? 10.f * wet[i].w
											 : lane == 7 ? 10.f * params.waterAbsorptionDepth.w
														 : spState[i].z;
						const auto& liquid = lane == 4 ? spBlood : spWater;
						const auto a = engine::physics::thermo::evalSpeciesAgeOptics( liquid, spState[i].y,
																					  14.f, .38f, coverage );
						const float t = std::min( 1.f, 1.5f * filmMm );
						const float top = ( 1.f - t ) * a.crustRoughness + t * width;
						desired = ( 1.f - coverage ) * .375f + coverage * top;
					} else {
						need( composed[i].x == 1.f && composed[i].y == 1.f && composed[i].z == 1.f,
							  "Dry, absent or rejected film changed the final substrate" );
					}
					worst = std::max( worst, std::abs( measured - desired ) );
					if ( std::abs( measured - desired ) > .00025f )
						std::printf( "trace width %u/%u lane %u depth %.6f expected %.7f actual %.7f\n", x, y,
									 lane, spState[i].z, desired, measured );
					need( std::abs( measured - desired ) <= .00025f,
						  "Selected liquid width differs from traced ray metadata" );
				}
			if ( active )
				std::printf( "film trace width %.6f full %.7f partial %.7f dry %.7f max error %.7f\n", width,
							 pixels[12 / scale].y, pixels[16 / scale].y, pixels[0].y, worst );
		}
	}

	std::printf(
		"[PASS] Suite 2: HybridReflections | Water(n=1.333) vs Oil(n=1.485 Airy chroma=%.4f, damp=%.3f) "
		"vs Blood(n=1.390 R/G=%.1fx) | furnaceMax=%.4f\n",
		oilReflChroma, optOil.capillaryDamping, tBlood.x / std::max( tBlood.y, 1e-4f ), maxFurnace );
}

// ============================================================================
// Suite 3: SpectralCaustics — Unified Airy Parity & Per-Species Colored Caustics
// ============================================================================
void runSuite3SpectralCaustics( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
								const SpectralCausticsConfig& baseCfg ) {
	// 3A. Unified Airy delegation exact parity with Engine/Color/SpectralOptics.h
	const float airySpec = specThinFilmAirySpectral( 550.0f, 0.80f, 400.0f, 1.0f, 1.485f, 1.333f, 0.0f );
	const float airyOpt = engine::color::optics::evalAiryReflectanceWavelength( 550.0f, 0.80f, 400.0f, 1.0f,
																				1.485f, 1.333f, 0.0f );
	need( std::abs( airySpec - airyOpt ) < 1e-6f,
		  "SpectralCaustics Airy wavelength evaluator must delegate identically to SpectralOptics.h!" );

	const simd_float3 airyRgbSpec = specThinFilmExactSpectralRgb( 0.80f, 400.0f, 1.0f, 1.485f, 1.333f, 0.0f,
																  kSpectralColorSpaceLinearSrgb );
	const simd_float3 airyRgbOpt =
		engine::color::optics::evalAiryThinFilmRgb( 0.80f, 400.0f, 1.0f, 1.485f, 1.333f, 0.0f );
	need( simd_length( airyRgbSpec - airyRgbOpt ) < 1e-6f,
		  "SpectralCaustics Airy RGB evaluator must delegate identically to SpectralOptics.h!" );

	// 3B. Live Metal GPU per-species Cauchy dispersive + Beer-Lambert colored caustics
	id<MTLLibrary> lib = compileMetalUnifiedStrict( gpu, "OrraMetal/Engine/Render/Lighting/SpectralCaustics.h",
													"OrraMetal/Engine/Render/Lighting/SpectralCaustics.metal",
													"SpectralCaustics.metal" );

	SpectralCausticsConfig cfg = baseCfg;
	cfg.heightfieldDim = 64u;
	cfg.photonGridDim = 128u;
	cfg.receiverWidth = 128u;
	cfg.receiverHeight = 128u;
	cfg.surfaceSpanCm = 200.0f;
	cfg.receiverSpanCm = 200.0f;
	cfg.surfaceHeightCm = 80.0f;
	cfg.receiverHeightCm = 0.0f;
	cfg.enableFresnelTransmission = true;
	cfg.enableChromaticDispersion = true;
	cfg.colorSpace = kSpectralColorSpaceLinearSrgb;

	SpectralCausticsEngine engine;
	std::string err;
	need( engine.initialize( gpu, lib, cfg, 64u, &err ), "SpectralCausticsEngine init failed: " + err );

	// GPU Thin-Film Batch parity check against SpectralOptics.h
	{
		const std::array<ThinFilmQuery, 3> qs = {
			makeThinFilmQuery( makeOilOnWetPavementPreset( 400.0f ), 0.80f, kSpectralColorSpaceLinearSrgb,
							   false ),
			makeThinFilmQuery( makeSoapFilmPreset( 350.0f ), 0.70f, kSpectralColorSpaceLinearSrgb, false ),
			makeThinFilmQuery( makeHeatTemperedSteelPreset( 65.0f ), 0.85f, kSpectralColorSpaceLinearSrgb,
							   false ),
		};
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		const uint32_t qn = engine.encodeThinFilmBatch( cmd, qs );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "evalThinFilmBatchKernel failed", cmd.error );
		const auto res = engine.thinFilmResults( qn );
		const simd_float3 refOil =
			engine::color::optics::evalAiryThinFilmRgb( 0.80f, 400.0f, 1.0f, 1.48f, 1.333f, 0.0f );
		need( simd_length( res[0].reflectanceRgbPeak.xyz - refOil ) < 2e-3f,
			  "GPU evalThinFilmBatchKernel must match SpectralOptics.h Airy RGB!" );
	}

	struct CausticMetrics {
		simd_float3 totalRgb{ 0.0f, 0.0f, 0.0f };
		float totalLumY = 0.0f;
		float meanRadiusRed = 0.0f;
		float meanRadiusBlue = 0.0f;
	};

	auto runSpeciesCaustic = [&]( uint32_t speciesId, float slabDepthCm ) -> CausticMetrics {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		engine.encodeLiquidSpeciesCaustics( cmd, speciesId, slabDepthCm, f3( 0.0f, 0.0f, -1.0f ), 1.0f, true,
											75.0f, 0.0065f, 1.0f, 0.0f );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "encodeLiquidSpeciesCaustics failed", cmd.error );

		const auto px = readbackPrivateHalf( gpu, queue, engine.causticHdrTexture(), cfg.receiverWidth,
											 cfg.receiverHeight );
		CausticMetrics m{};
		double rNum = 0.0, rDen = 0.0, bNum = 0.0, bDen = 0.0;
		const float halfW = 0.5f * float( cfg.receiverWidth );
		const float halfH = 0.5f * float( cfg.receiverHeight );
		for ( uint32_t y = 0u; y < cfg.receiverHeight; ++y ) {
			for ( uint32_t x = 0u; x < cfg.receiverWidth; ++x ) {
				const simd_float4 c = px[size_t( y ) * cfg.receiverWidth + x];
				m.totalRgb += c.xyz;
				m.totalLumY += c.w;
				const float rad = std::hypot( ( float( x ) + 0.5f ) - halfW, ( float( y ) + 0.5f ) - halfH );
				rNum += double( c.x ) * double( rad );
				rDen += double( c.x );
				bNum += double( c.z ) * double( rad );
				bDen += double( c.z );
			}
		}
		m.meanRadiusRed = ( rDen > 1e-6 ) ? float( rNum / rDen ) : 0.0f;
		m.meanRadiusBlue = ( bDen > 1e-6 ) ? float( bNum / bDen ) : 0.0f;
		return m;
	};

	const auto mWater = runSpeciesCaustic( kLiquidSpeciesFreshWater, 0.35f );
	const auto mEthanol = runSpeciesCaustic( kLiquidSpeciesEthanolSolvent, 0.35f );
	const auto mWine = runSpeciesCaustic( kLiquidSpeciesRedWineTannin, 0.35f );
	const auto mOil = runSpeciesCaustic( kLiquidSpeciesCrudeMotorOil, 1.50f );
	const auto mMud = runSpeciesCaustic( kLiquidSpeciesMudSiltSlurry, 0.35f );

	need( mWater.totalLumY > 100.0f && mEthanol.totalLumY > mWater.totalLumY * 0.85f,
		  "FreshWater and Ethanol must cast crisp bright refractive caustics" );
	need( mWater.meanRadiusBlue < mWater.meanRadiusRed,
		  "Cauchy dispersion must converge shorter blue wavelengths closer to lens axis than red!" );
	need( mEthanol.meanRadiusBlue < mEthanol.meanRadiusRed,
		  "Ethanol Cauchy dispersion must converge blue tighter than red!" );
	need( mWine.totalRgb.x > mWine.totalRgb.y * 5.0f && mWine.totalRgb.x > mWine.totalRgb.z * 3.5f &&
			  mWine.totalRgb.x > mWater.totalRgb.x * 0.15f,
		  "RedWineTannin must cast vivid crimson Beer-Lambert colored caustics!" );
	need( mOil.totalLumY < mWater.totalLumY * 0.08f,
		  "CrudeMotorOil must strongly absorb refractive caustic flux!" );
	need( mMud.totalLumY < mWater.totalLumY * 0.005f,
		  "Turbid MudSiltSlurry must attenuate caustic transmission cleanly to near-zero!" );

	std::printf( "[PASS] Suite 3: SpectralCaustics | Airy==SpectralOptics, Water(Y=%.1f rB=%.2f<rR=%.2f), "
				 "Wine(R/G=%.1fx crimson), Oil(Y=%.2f), Mud(Y=%.4f)\n",
				 mWater.totalLumY, mWater.meanRadiusBlue, mWater.meanRadiusRed,
				 mWine.totalRgb.x / std::max( mWine.totalRgb.y, 1e-4f ), mOil.totalLumY, mMud.totalLumY );
}

// ============================================================================
// Suite 4: SoftCachedShadows — Liquid Colored Transmission & Decay Perforation
// ============================================================================
void runSuite4SoftCachedShadows( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
								 const SoftCachedShadowsConfig& baseCfg ) {
	id<MTLLibrary> lib = compileMetalUnifiedStrict( gpu, "OrraMetal/Engine/Render/Lighting/SoftCachedShadows.h",
													"OrraMetal/Engine/Render/Lighting/SoftCachedShadows.metal",
													"SoftCachedShadows.metal" );

	// Explicit collimated-light fixture. Keep production page capacity and filter settings.
	ConfigRegistry fixture;
	fixture.setEngineOverrideJson( "Render/Lighting/SoftCachedShadows", R"({"pcss_light_size_uv":0.002})" );
	auto bound = SoftCachedShadowsConfig::loadDefaultConfig( fixture );
	need( bool( bound ), "Missing shadow fixture" );
	const auto& cfg = *bound.value();
	need( cfg.pcssLightSizeUv == .002f && cfg.vsmPhysicalPagesX == baseCfg.vsmPhysicalPagesX &&
			  cfg.vsmPhysicalPagesY == baseCfg.vsmPhysicalPagesY,
		  "Shadow profile failed to preserve the page pool" );
	SoftCachedShadowsEngine shEngine;
	std::string err;
	need( shEngine.initialize( gpu, lib, cfg, &err ), "SoftCachedShadowsEngine init failed: " + err );

	// 4A. kShadowCasterLiquidSurface Beer-Lambert colored transmissive shadows
	{
		const std::array<ShadowCasterGpu, 4> liqCasters = {
			makeLiquidSurfaceShadowCaster( f2( 0.20f, 0.25f ), f2( 0.10f, 0.10f ), 0.30f, 0.35f,
										   kLiquidSpeciesFreshWater, 0.015f ),
			makeLiquidSurfaceShadowCaster( f2( 0.50f, 0.25f ), f2( 0.10f, 0.10f ), 0.30f, 0.35f,
										   kLiquidSpeciesRedWineTannin, 0.0025f ),
			makeLiquidSurfaceShadowCaster( f2( 0.80f, 0.25f ), f2( 0.10f, 0.10f ), 0.30f, 0.35f,
										   kLiquidSpeciesArterialBlood, 0.0006f ),
			makeLiquidSurfaceShadowCaster( f2( 0.20f, 0.75f ), f2( 0.10f, 0.10f ), 0.30f, 0.35f,
										   kLiquidSpeciesCrudeMotorOil, 0.015f ),
		};
		shEngine.uploadCasters( liqCasters );
		shEngine.pageCache().beginFrame();

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		shEngine.encodeUpdateShadowMaps( cmd, true, false );
		const std::array<ShadowReceiverQuery, 5> qs = {
			ShadowReceiverQuery{ f4( 0.20f, 0.25f, 0.80f, 0.0f ), simd_make_uint4( 1u, 0u, 2u, 1u ) }, // Water
			ShadowReceiverQuery{ f4( 0.50f, 0.25f, 0.80f, 0.0f ), simd_make_uint4( 1u, 0u, 2u, 2u ) }, // Wine
			ShadowReceiverQuery{ f4( 0.80f, 0.25f, 0.80f, 0.0f ), simd_make_uint4( 1u, 0u, 2u, 3u ) }, // Blood
			ShadowReceiverQuery{ f4( 0.20f, 0.75f, 0.80f, 0.0f ), simd_make_uint4( 1u, 0u, 2u, 4u ) }, // Oil
			ShadowReceiverQuery{ f4( 0.50f, 0.25f, 0.15f, 0.0f ),
								 simd_make_uint4( 1u, 0u, 2u, 5u ) }, // Above wine
		};
		const uint32_t qn = shEngine.encodeEvaluateShadows( cmd, qs, true, 0.05f );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Liquid transmissive shadow eval failed",
			  cmd.error );

		const auto res = shEngine.shadowResults( qn );
		for ( const auto& r : res ) {
			checkFinite4( r.rgbVisibility );
			checkFinite4( r.diagnostics );
		}
		const simd_float3 vWater = res[0].rgbVisibility.xyz;
		const simd_float3 vWine = res[1].rgbVisibility.xyz;
		const simd_float3 vBlood = res[2].rgbVisibility.xyz;
		const simd_float3 vOil = res[3].rgbVisibility.xyz;
		const simd_float3 vAbove = res[4].rgbVisibility.xyz;

		need( vWater.x > 0.94f && vWater.y > 0.94f && vWater.z > 0.94f,
			  "FreshWater puddle must cast nearly clear transmissive shadow" );
		need( vWine.x > 0.55f && vWine.y < 0.06f && vWine.z < 0.08f,
			  "RedWine liquid surface must cast vivid crimson Beer-Lambert shadow!" );
		need( vBlood.x > 0.40f && vBlood.y < 0.03f && vBlood.z < 0.03f,
			  "ArterialBlood liquid film must cast deep crimson-red Beer-Lambert shadow!" );
		need( vOil.x < 0.06f && vOil.y < 0.01f && vOil.z < 0.01f,
			  "CrudeMotorOil puddle must cast strongly absorbed dark shadow!" );
		need( vAbove.x > 0.99f && vAbove.y > 0.99f && vAbove.z > 0.99f,
			  "Receiver above liquid surface must remain unattenuated!" );
	}

	// 4B. kShadowCasterDecayPerforated — Procedural VSM + PCSS AND decayBrdfAtlas texture(1) light-leak cutouts
	{
		// Find deterministic perforated hole & intact solid local UV inside procedural moth-eaten cloth caster
		const float prog = 0.85f;
		const float freq = 5.0f;
		const uint32_t seed = 4242u;
		simd_float2 holeLocal = f2( 0.5f, 0.5f );
		simd_float2 solidLocal = f2( 0.5f, 0.5f );
		bool foundHole = false;
		bool foundSolid = false;
		for ( uint32_t iy = 4u; iy < 60u && ( !foundHole || !foundSolid ); ++iy ) {
			for ( uint32_t ix = 4u; ix < 60u && ( !foundHole || !foundSolid ); ++ix ) {
				const simd_float2 lu = f2( ( float( ix ) + 0.5f ) / 64.0f, ( float( iy ) + 0.5f ) / 64.0f );
				const float p = shadowEvalDecayPerforationMask( lu, freq, prog, seed );
				if ( !foundHole && p >= 0.72f ) {
					// Ensure 3x3 neighborhood is also perforated so PCSS disk sees clean light shaft
					const float pL =
						shadowEvalDecayPerforationMask( lu + f2( -0.02f, 0.0f ), freq, prog, seed );
					const float pR = shadowEvalDecayPerforationMask( lu + f2( 0.02f, 0.0f ), freq, prog, seed );
					const float pD =
						shadowEvalDecayPerforationMask( lu + f2( 0.0f, -0.02f ), freq, prog, seed );
					const float pU = shadowEvalDecayPerforationMask( lu + f2( 0.0f, 0.02f ), freq, prog, seed );
					if ( std::min( { pL, pR, pD, pU } ) >= 0.55f ) {
						holeLocal = lu;
						foundHole = true;
					}
				}
				if ( !foundSolid && p <= 0.12f ) {
					const float pL =
						shadowEvalDecayPerforationMask( lu + f2( -0.02f, 0.0f ), freq, prog, seed );
					const float pR = shadowEvalDecayPerforationMask( lu + f2( 0.02f, 0.0f ), freq, prog, seed );
					const float pD =
						shadowEvalDecayPerforationMask( lu + f2( 0.0f, -0.02f ), freq, prog, seed );
					const float pU = shadowEvalDecayPerforationMask( lu + f2( 0.0f, 0.02f ), freq, prog, seed );
					if ( std::max( { pL, pR, pD, pU } ) <= 0.25f ) {
						solidLocal = lu;
						foundSolid = true;
					}
				}
			}
		}
		need( foundHole && foundSolid,
			  "Procedural decay perforation mask must produce both holes and solid regions" );

		// Build 64x64 decayBrdfAtlas (rotted wooden slats: left half perforated -0.90h, right half solid
		// +0.80h)
		constexpr uint32_t kAtlasDim = 64u;
		id<MTLTexture> decayAtlas =
			makeSharedTex2D( gpu, MTLPixelFormatRGBA16Float, kAtlasDim, kAtlasDim, MTLTextureUsageShaderRead );
		std::vector<simd_float4> atlasPx( kAtlasDim * kAtlasDim );
		for ( uint32_t y = 0u; y < kAtlasDim; ++y ) {
			for ( uint32_t x = 0u; x < kAtlasDim; ++x ) {
				const bool isHoleBand = ( x < 32u );
				atlasPx[size_t( y ) * kAtlasDim + x] = f4( 0.0f, 0.0f, 0.0f, isHoleBand ? -0.90f : 0.80f );
			}
		}
		uploadRgba16F( decayAtlas, kAtlasDim, kAtlasDim, atlasPx );

		const simd_float2 procCenter = f2( 0.30f, 0.50f );
		const simd_float2 procHe = f2( 0.20f, 0.20f );
		const simd_float2 atlasCenter = f2( 0.75f, 0.50f );
		const simd_float2 atlasHe = f2( 0.16f, 0.16f );

		const std::array<ShadowCasterGpu, 2> decayCasters = {
			makeDecayPerforatedShadowCaster( procCenter, procHe, 0.30f, 0.35f, prog, freq, 0.45f, seed, 1.0f,
											 false ),
			makeDecayPerforatedShadowCaster( atlasCenter, atlasHe, 0.30f, 0.35f, 1.0f, 4.0f, 0.45f, 1u, 1.0f,
											 true ),
		};
		const simd_float2 procHoleUv = procCenter + ( holeLocal - f2( 0.5f, 0.5f ) ) * ( 2.0f * procHe );
		const simd_float2 procSolidUv = procCenter + ( solidLocal - f2( 0.5f, 0.5f ) ) * ( 2.0f * procHe );
		const simd_float2 atlasHoleUv = atlasCenter + f2( -0.5f * atlasHe.x, 0.0f );
		const simd_float2 atlasSolidUv = atlasCenter + f2( +0.5f * atlasHe.x, 0.0f );

		shEngine.uploadCasters( decayCasters );
		shEngine.pageCache().invalidateAllStatic();
		shEngine.pageCache().beginFrame();

		// Include both procedural and image-backed receivers at the PCSS spread limit.
		const float radius = cfg.pcssLightSizeUv * 2.5f;
		const auto vsmQueryPad = f2( radius, radius );
		for ( auto uv : { procHoleUv, procSolidUv, atlasHoleUv, atlasSolidUv } )
			shEngine.pageCache().requestUvRegion( uv - vsmQueryPad, uv + vsmQueryPad );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		const auto cost = shEngine.encodeUpdateShadowMaps( cmd, true, false, nil, decayAtlas );
		std::printf( "Receiver shadow coverage %u requested %u rendered %u reused capacity %u\n",
					 cost.requestedPages, cost.staticPagesRendered, cost.staticCacheHits,
					 cfg.vsmPhysicalPagesX * cfg.vsmPhysicalPagesY );
		need( cost.requestedPages && cost.requestedPages == cost.staticCacheHits + cost.staticPagesRendered,
			  "Receiver shadow pages not resident" );
		const std::array<ShadowReceiverQuery, 4> qs = {
			ShadowReceiverQuery{ f4( procHoleUv.x, procHoleUv.y, 0.80f, 0.0f ),
								 simd_make_uint4( 1u, 0u, 1u, 11u ) },
			ShadowReceiverQuery{ f4( procSolidUv.x, procSolidUv.y, 0.80f, 0.0f ),
								 simd_make_uint4( 1u, 0u, 1u, 12u ) },
			ShadowReceiverQuery{ f4( atlasHoleUv.x, atlasHoleUv.y, 0.80f, 0.0f ),
								 simd_make_uint4( 1u, 0u, 2u, 13u ) },
			ShadowReceiverQuery{ f4( atlasSolidUv.x, atlasSolidUv.y, 0.80f, 0.0f ),
								 simd_make_uint4( 1u, 0u, 2u, 14u ) },
		};
		const uint32_t qn = shEngine.encodeEvaluateShadows( cmd, qs, true, 0.05f );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Decay perforation shadow eval failed",
			  cmd.error );

		const auto res = shEngine.shadowResults( qn );
		for ( const auto& r : res ) {
			checkFinite4( r.rgbVisibility );
			checkFinite4( r.diagnostics );
		}
		std::printf( "Decay procedure %.5f vs %.5f, atlas %.5f vs %.5f\n", res[0].rgbVisibility.w,
					 res[1].rgbVisibility.w, lumaRgb( res[2].rgbVisibility.xyz ),
					 lumaRgb( res[3].rgbVisibility.xyz ) );
		need( res[0].rgbVisibility.w > 0.75f && res[1].rgbVisibility.w < 0.25f,
			  "Procedural moth-eaten decay shadow must leak light through holes and block solid cloth!" );
		need( lumaRgb( res[2].rgbVisibility.xyz ) > 0.90f && lumaRgb( res[3].rgbVisibility.xyz ) < 0.05f,
			  "Atlas decay perforation shadow (texture(1)) must leak light through holes and block solid "
			  "slats!" );

		std::printf( "[PASS] Suite 4: SoftCachedShadows | Liquid Beer-Lambert (Wine/Blood/Water/Oil) & Decay "
					 "Perforation Light-Leak (proc hole=%.2f vs solid=%.2f, atlas hole=%.2f vs solid=%.2f)\n",
					 res[0].rgbVisibility.w, res[1].rgbVisibility.w, lumaRgb( res[2].rgbVisibility.xyz ),
					 lumaRgb( res[3].rgbVisibility.xyz ) );
	}
}

// ============================================================================
// Suite 5: LightStudio — 64B ABI, 7 Illuminant SPDs, Metamerism & FieldBus Port
// ============================================================================
void runSuite5LightStudioSpectral( const LightStudioConfig& studioCfg, const PhysicalFieldBusConfig& busCfg ) {
	LightStudio studio( studioCfg );

	// Verify that a sparse profile actually reaches the evaluator. A neutral
	// material and the independent copper spectrum must stay unchanged.
	using P = StudioIlluminantPreset;
	using M = IlluminantStainMaterialKind;
	auto profileJson = []( int n, const std::string& value, const std::string& population = "oxygenated" ) {
		std::string json = "{\"" + population + "_absorption_380_780_5nm\":[";
		for ( int i = 0; i < n; ++i ) {
			if ( i )
				json += ",";
			json += value;
		}
		return json + "]}";
	};
	ConfigRegistry replacement;
	replacement.setEngineOverrideJson( "Render/Lighting/LightStudio", profileJson( 81, "0.16" ) );
	const auto spec = LightStudioConfig::loadDefaultConfig( replacement );
	need( bool( spec ), "Stain spectral override rejected" );
	const LightStudio custom( *spec.value() );
	for ( const auto lamp : { P::Candle1900K, P::DaylightD65, P::Bioluminescent } ) {
		const float flat = custom.stainResponse( lamp, M::FreshArterialBlood ).luminanceY;
		const auto table =
			custom.speciesResponse( lamp, makeBuiltinLiquidSpecies( kLiquidSpeciesArterialBlood ) );
		need( std::abs( flat - ( 2.f - std::sqrt( 3.f ) ) ) < .00001f &&
				  std::abs( table.luminanceY - flat ) < 1e-6f,
			  "Unit K/S profile not consumed on both paths" );
		need( custom.stainResponse( lamp, M::CopperVerdigrisPatina ).luminanceY ==
				  studio.stainResponse( lamp, M::CopperVerdigrisPatina ).luminanceY,
			  "Spectral override leaked" );
	}
	for ( const auto& population : { "methemoglobin", "hemichrome" } ) {
		ConfigRegistry aged;
		aged.setEngineOverrideJson( "Render/Lighting/LightStudio", profileJson( 81, "0.0001", population ) );
		const auto model = LightStudioConfig::loadDefaultConfig( aged );
		need( bool( model ), "Independent spectrum rejected" );
		const LightStudio newer( *model.value() );
		constexpr auto lamp = P::DaylightD65;
		need( newer.stainResponse( lamp, M::FreshArterialBlood ).luminanceY ==
				  studio.stainResponse( lamp, M::FreshArterialBlood ).luminanceY,
			  "Aged pigment changed fresh output" );
		bool changed = false;
		for ( float seconds : { 3600.f, 43200.f, 864000.f } ) {
			changed |=
				std::abs( newer.stainResponse( lamp, M::AgedOxidizedBlood, seconds ).luminanceY -
						  studio.stainResponse( lamp, M::AgedOxidizedBlood, seconds ).luminanceY ) > 1e-4f;
		}
		need( changed, "Aged pigment not bound" );
	}
	for ( const auto& bad : { profileJson( 80, "1", "hemichrome" ), profileJson( 81, "-1", "methemoglobin" ),
							  profileJson( 80, "1" ), profileJson( 82, "1" ), profileJson( 81, "-0.2" ),
							  profileJson( 81, "true" ) } ) {
		ConfigRegistry invalid;
		invalid.setEngineOverrideJson( "Render/Lighting/LightStudio", bad );
		need( !LightStudioConfig::loadDefaultConfig( invalid ), "Invalid spectral override accepted" );
	}

	// 5A. All 7 calibrated StudioIlluminantPreset SPDs inside 64B StudioLightRecord + 16B companion meta
	const std::array<StudioIlluminantPreset, kStudioIlluminantPresetCount> allPresets = {
		StudioIlluminantPreset::DaylightD65,	StudioIlluminantPreset::Tungsten2856K,
		StudioIlluminantPreset::Candle1900K,	StudioIlluminantPreset::HighPressureSodium,
		StudioIlluminantPreset::CoolWhiteLed,	StudioIlluminantPreset::Moonlight,
		StudioIlluminantPreset::Bioluminescent,
	};

	for ( uint32_t i = 0u; i < kStudioIlluminantPresetCount; ++i ) {
		const auto preset = allPresets[i];
		const auto spd = evaluateStudioIlluminantSpd81( preset );
		double sumY = 0.0;
		for ( uint32_t b = 0u; b < engine::color::kSpectralBins81; ++b ) {
			checkFinite( spd[b] );
			need( spd[b] >= 0.0f, "Illuminant SPD must be strictly non-negative" );
			sumY +=
				double( spd[b] ) *
				double(
					engine::color::spectralCie1931Cmf( engine::color::kSpectralMinNm + 5.0f * float( b ) ).y );
		}
		need( std::abs( sumY - 1.0 ) < 1e-3, "Every StudioIlluminantPreset SPD must normalize to Y == 1.0!" );

		const simd_float3 whiteRgb = studioIlluminantLinearWhite( preset );
		checkFinite3( whiteRgb );
		need( whiteRgb.x >= 0.0f && whiteRgb.y >= 0.0f && whiteRgb.z >= 0.0f,
			  "studioIlluminantLinearWhite must be non-negative Rec.709 RGB" );

		if ( preset == StudioIlluminantPreset::DaylightD65 ) {
			studio.addDirectionalLight( std::string( studioIlluminantPresetName( preset ) ) )
				.direction( f3( 0.0f, 0.3f, -0.95f ) )
				.lux( 18000.0f )
				.illuminant( preset )
				.commit();
		} else {
			studio.addPointLight( std::string( studioIlluminantPresetName( preset ) ) )
				.at( f3( float( i ) * 80.0f, -120.0f, 220.0f ) )
				.candela( 250.0f + float( i ) * 40.0f )
				.illuminant( preset )
				.commit();
		}
	}

	std::vector<StudioLightRecord> recs;
	std::vector<StudioLightSpectralMeta> meta;
	studio.buildStudioRecords( recs, &meta );
	need( recs.size() == kStudioIlluminantPresetCount && meta.size() == kStudioIlluminantPresetCount,
		  "buildStudioRecords must emit 1:1 StudioLightRecord (64B) and StudioLightSpectralMeta (16B)" );
	for ( uint32_t i = 0u; i < kStudioIlluminantPresetCount; ++i ) {
		need( unpackStudioLightHasIlluminantSpd( recs[i] ),
			  "StudioLightRecord must pack kStudioFlagHasIlluminantSpd in flags bit 7!" );
		need( meta[i].studioPreset == static_cast<uint8_t>( allPresets[i] ),
			  "StudioLightSpectralMeta must preserve exact StudioIlluminantPreset" );
	}

	// 5B. Metamerism-aware stain/patina/oil iridescence evaluation under Sodium vs D65 vs Candle vs Biolum
	for ( auto preset : allPresets ) {
		const auto neutral = studio.stainResponse( preset, IlluminantStainMaterialKind::NeutralReferenceWhite );
		checkFinite3( neutral.linearRec709Rgb );
		checkFinite3( neutral.adaptedD65Rgb );
		need( neutral.metamerismDeltaE76 < 1e-2f && neutral.metamerismDeltaE2000 < 1e-2f,
			  "Neutral flat white reflector must have ~0 CAT16 metamerism residual under every illuminant!" );
	}

	const auto bloodD65 = studio.stainResponse( StudioIlluminantPreset::DaylightD65,
												IlluminantStainMaterialKind::AgedOxidizedBlood, 28800.0f );
	const auto bloodSodium = studio.stainResponse( StudioIlluminantPreset::HighPressureSodium,
												   IlluminantStainMaterialKind::AgedOxidizedBlood, 28800.0f );
	const auto bloodCandle = studio.stainResponse( StudioIlluminantPreset::Candle1900K,
												   IlluminantStainMaterialKind::AgedOxidizedBlood, 28800.0f );
	const auto bloodBiolum = studio.stainResponse( StudioIlluminantPreset::Bioluminescent,
												   IlluminantStainMaterialKind::AgedOxidizedBlood, 28800.0f );

	const auto verdD65 = studio.stainResponse( StudioIlluminantPreset::DaylightD65,
											   IlluminantStainMaterialKind::CopperVerdigrisPatina );
	const auto verdSodium = studio.stainResponse( StudioIlluminantPreset::HighPressureSodium,
												  IlluminantStainMaterialKind::CopperVerdigrisPatina );
	const auto verdBiolum = studio.stainResponse( StudioIlluminantPreset::Bioluminescent,
												  IlluminantStainMaterialKind::CopperVerdigrisPatina );

	const auto oilD65 =
		studio.stainResponse( StudioIlluminantPreset::DaylightD65,
							  IlluminantStainMaterialKind::OilThinFilmIridescence, 0.0f, 420.0f, 0.85f );
	const auto oilSodium =
		studio.stainResponse( StudioIlluminantPreset::HighPressureSodium,
							  IlluminantStainMaterialKind::OilThinFilmIridescence, 0.0f, 420.0f, 0.85f );
	const auto oilBiolum =
		studio.stainResponse( StudioIlluminantPreset::Bioluminescent,
							  IlluminantStainMaterialKind::OilThinFilmIridescence, 0.0f, 420.0f, 0.85f );

	need( bloodD65.metamerismDeltaE76 == 0.0f && verdD65.metamerismDeltaE76 == 0.0f &&
			  oilD65.metamerismDeltaE76 == 0.0f,
		  "D65 self-comparison must have exact 0.0 metamerism DeltaE!" );
	need( bloodD65.linearRec709Rgb.x > bloodD65.linearRec709Rgb.y * 1.4f,
		  "Aged blood under D65 must remain reddish-rust" );
	need( bloodSodium.metamerismDeltaE76 > 8.0f && bloodSodium.chromaShiftFromD65 > 0.08f,
		  "Aged blood under High-Pressure Sodium must exhibit large metamerism shift vs D65!" );
	const auto freshBloodCandle = studio.stainResponse( StudioIlluminantPreset::Candle1900K,
														IlluminantStainMaterialKind::FreshArterialBlood );
	const auto freshBloodBiolum = studio.stainResponse( StudioIlluminantPreset::Bioluminescent,
														IlluminantStainMaterialKind::FreshArterialBlood );
	std::printf( "Fresh and aged Y ratios under candle and cyan %.7g %.7g\n",
				 freshBloodCandle.luminanceY / freshBloodBiolum.luminanceY,
				 bloodCandle.luminanceY / bloodBiolum.luminanceY );
	need( bloodCandle.luminanceY > bloodBiolum.luminanceY * 1.15f &&
			  freshBloodCandle.luminanceY > freshBloodBiolum.luminanceY * 1.6f,
		  "Blood must reflect significantly brighter under red-rich Candle 1900K than 505 nm Bioluminescent!" );

	need( verdD65.linearRec709Rgb.y > verdD65.linearRec709Rgb.x * 2.0f,
		  "Copper verdigris patina under D65 must be strongly turquoise-green" );
	need( verdSodium.metamerismDeltaE76 > 15.0f && verdSodium.chromaShiftFromD65 > 0.15f,
		  "Verdigris under High-Pressure Sodium must collapse dramatically (DeltaE > 15)!" );
	need(
		verdBiolum.luminanceY > verdSodium.luminanceY * 2.0f,
		"Verdigris (508 nm peak) must reflect much brighter under 505 nm Bioluminescent than 589 nm Sodium!" );

	need( oilSodium.metamerismDeltaE76 > 8.0f && oilSodium.chromaShiftFromD65 > 0.10f &&
			  oilBiolum.chromaShiftFromD65 > 0.08f,
		  "Oil Airy thin-film iridescence must shift dramatically under Sodium and Bioluminescent vs D65!" );

	// Species helper consistency check
	const auto spBloodResp =
		studio.speciesResponse( StudioIlluminantPreset::HighPressureSodium,
								makeBuiltinLiquidSpecies( kLiquidSpeciesArterialBlood ), 28800.0f );
	need( std::abs( spBloodResp.metamerismDeltaE76 - bloodSodium.metamerismDeltaE76 ) < 1e-4f,
		  "evaluateIlluminantSpeciesResponse must route blood species cleanly to aged hemoglobin metamerism!" );

	// 5C. PhysicalFieldBus::SpectralIlluminantPort registration (0 allocs, dominant selection & cap handling)
	PhysicalFieldBus fieldBus( busCfg );
	const uint32_t published = studio.publishToPhysicalFieldBus( fieldBus, f3( 0.0f, 0.0f, 0.0f ) );
	need( published == kStudioIlluminantPresetCount && fieldBus.spectralIlluminants().hasProducers() &&
			  fieldBus.spectralIlluminants().count() == kStudioIlluminantPresetCount,
		  "LightStudio must publish all 7 active illuminants into PhysicalFieldBus::SpectralIlluminantPort!" );

	const auto dom = fieldBus.spectralIlluminants().dominantIlluminant();
	need( ( dom.flags & kIlluminantFlagDominant ) != 0u && ( dom.flags & kIlluminantFlagDirectional ) != 0u &&
			  ( dom.flags & kIlluminantFlagHasUvComponent ) != 0u &&
			  dom.illuminantId == static_cast<uint32_t>( engine::color::kIlluminantCieD65 ) &&
			  dom.intensityLux >= 17999.0f,
		  "Dominant illuminant on SpectralIlluminantPort must select 18,000 lx directional D65 sun with UV "
		  "flag!" );

	// Overflow test: 40 studio lights must cap cleanly at kFieldBusMaxActiveIlluminants (32) keeping brightest
	LightStudio crowded( studioCfg );
	for ( uint32_t i = 0u; i < 40u; ++i ) {
		crowded.addPointLight( "L" + std::to_string( i ) )
			.at( f3( 0.0f, 0.0f, 200.0f ) )
			.candela( 10.0f + float( i ) * 100.0f )
			.illuminant( StudioIlluminantPreset::HighPressureSodium )
			.commit();
	}
	const uint32_t capped = crowded.publishToPhysicalFieldBus( fieldBus, f3( 0.0f, 0.0f, 0.0f ) );
	need( capped == kFieldBusMaxActiveIlluminants &&
			  fieldBus.spectralIlluminants().count() == kFieldBusMaxActiveIlluminants,
		  "publishToPhysicalFieldBus must cap cleanly at kFieldBusMaxActiveIlluminants (32)!" );
	const auto crowdedDom = fieldBus.spectralIlluminants().dominantIlluminant();
	need( crowdedDom.illuminantId == static_cast<uint32_t>( engine::color::kIlluminantSodiumVaporLpsHps ) &&
			  ( crowdedDom.flags & kIlluminantFlagHasUvComponent ) == 0u,
		  "Crowded sodium scene must publish sodium illuminant ID with UV flag cleared!" );

	std::printf( "[PASS] Suite 5: LightStudio | 64B ABI + 7 SPDs | Metamerism dE76(Na): blood=%.1f, "
				 "verdigris=%.1f, oilAiry=%.1f | FieldBus SpectralIlluminantPort=%u lights\n",
				 bloodSodium.metamerismDeltaE76, verdSodium.metamerismDeltaE76, oilSodium.metamerismDeltaE76,
				 published );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "No Metal GPU device available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "Failed to create Metal command queue" );

			std::printf( "=== Wave B Lane 5: Visuals, Reflections, Caustics, Shadows & Lighting Test ===\n" );
			std::printf( "GPU: %s\n", gpu.name.UTF8String );

			const LoadedConfigs cfgs = runSuite0AbiAndConfigs();
			runSuite1AaaShading( gpu, queue, cfgs.aaa );
			runSuite2HybridReflections( gpu, queue, cfgs.refl, cfgs.programs );
			runSuite3SpectralCaustics( gpu, queue, cfgs.caustics );
			runSuite4SoftCachedShadows( gpu, queue, cfgs.shadows );
			runSuite5LightStudioSpectral( cfgs.studio, cfgs.bus );

			need( gNonFiniteCount == 0ull,
				  "Detected NaN/Inf in GPU/CPU results: count=" + std::to_string( gNonFiniteCount ) );
			std::printf( "[PASS] Suite 6: Global 0 NaN/Inf verified across all GPU & CPU readbacks\n" );
			std::printf( "=== ALL WAVE B LANE 5 PROOFS PASSED ===\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "[FAIL] VisualsLiquidOpticsLightingTest: %s\n", ex.what() );
			return 1;
		}
	}
}
