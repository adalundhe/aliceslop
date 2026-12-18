#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/HeroLookDevOptics.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::lighting::cinema_frontier {

// ============================================================================
// HeroLookDevOpticsConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct HeroLookDevOpticsConfig {
	bool enabled = true;
	uint32_t maxEyeLights = 128u;
	uint32_t maxEyeQueries = 2048u;
	float corneaIor = 1.376f;
	float corneaF0 = 0.025f;
	float corneaRadiusMm = 7.8f;
	float eyeballRadiusMm = 12.0f;
	float irisRadiusMm = 5.9f;
	float anteriorChamberDepthMm = 3.1f;
	float irisConcavityMm = 0.42f;
	float defaultPupilRadiusMm = 1.8f;
	float limbalRingWidthMm = 0.65f;
	float limbalRingDarkening = 0.68f;
	float causticFocusGain = 1.25f;
	float causticJacobianClamp = 0.22f;
	uint32_t snellNewtonIterations = 5u;
	float corneaRoughness = 0.022f;
	float scleraSssWrap = 0.45f;
	simd_float3 scleraSssTint = simd_float3{ 1.0f, 0.44f, 0.30f };
	float scleraRoughness = 0.14f;
	bool enableCornealCaustics = true;
	bool enableViewParallaxRefraction = true;
	bool enableLimbalRing = true;
	bool enableScleraSss = true;
	bool enableLightLinkedCatchlights = true;

	[[nodiscard]] static engine::core::ConfigResult<HeroLookDevOpticsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		HeroLookDevOpticsConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.maxEyeLights = r.requireUintAtLeast( "max_eye_lights", 1u );
		cfg.maxEyeQueries = r.requireUintAtLeast( "max_eye_queries", 16u );
		cfg.corneaIor = r.requireFloat( "cornea_ior", 1.0f, 2.5f );
		cfg.corneaF0 = r.requireFloat( "cornea_f0", 0.001f, 0.25f );
		cfg.corneaRadiusMm = r.requireFloat( "cornea_radius_mm", 3.0f, 30.0f );
		cfg.eyeballRadiusMm = r.requireFloat( "eyeball_radius_mm", 5.0f, 50.0f );
		cfg.irisRadiusMm = r.requireFloat( "iris_radius_mm", 1.5f, 20.0f );
		cfg.anteriorChamberDepthMm = r.requireFloat( "anterior_chamber_depth_mm", 0.5f, 15.0f );
		cfg.irisConcavityMm = r.requireFloat( "iris_concavity_mm", 0.0f, 5.0f );
		cfg.defaultPupilRadiusMm = r.requireFloat( "default_pupil_radius_mm", 0.3f, 8.0f );
		cfg.limbalRingWidthMm = r.requireFloat( "limbal_ring_width_mm", 0.05f, 4.0f );
		cfg.limbalRingDarkening = r.requireFloat( "limbal_ring_darkening", 0.0f, 0.95f );
		cfg.causticFocusGain = r.requireFloatAtLeast( "caustic_focus_gain", 0.0f );
		cfg.causticJacobianClamp = r.requireFloat( "caustic_jacobian_clamp", 0.02f, 2.0f );
		cfg.snellNewtonIterations = r.requireUint( "snell_newton_iterations", 2u, 16u );
		cfg.corneaRoughness = r.requireFloat( "cornea_roughness", 0.003f, 0.5f );
		cfg.scleraSssWrap = r.requireFloat( "sclera_sss_wrap", 0.0f, 1.0f );
		const auto tint = r.requireVec3( "sclera_sss_tint", 0.0f, 2.0f );
		cfg.scleraSssTint = simd_make_float3( tint.x, tint.y, tint.z );
		cfg.scleraRoughness = r.requireFloat( "sclera_roughness", 0.01f, 1.0f );
		cfg.enableCornealCaustics = r.requireBool( "enable_corneal_caustics" );
		cfg.enableViewParallaxRefraction = r.requireBool( "enable_view_parallax_refraction" );
		cfg.enableLimbalRing = r.requireBool( "enable_limbal_ring" );
		cfg.enableScleraSss = r.requireBool( "enable_sclera_sss" );
		cfg.enableLightLinkedCatchlights = r.requireBool( "enable_light_linked_catchlights" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<HeroLookDevOpticsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<HeroLookDevOpticsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const HeroLookDevOpticsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<HeroLookDevOpticsConfig>(
			"Render/Lighting/CinemaFrontier/HeroLookDevOptics" );
	}

	[[nodiscard]] HeroEyeUniforms toUniforms( uint32_t lightCount, uint32_t queryCount,
											  float ambientEnvFloor = 0.0f,
											  uint32_t extraFlags = kEyeOpticsNone ) const noexcept {
		HeroEyeUniforms u{};
		uint32_t flags = extraFlags;
		if ( enabled ) {
			flags |= kEyeOpticsEnabled;
		}
		if ( enableCornealCaustics ) {
			flags |= kEyeOpticsCornealCaustics;
		}
		if ( enableViewParallaxRefraction ) {
			flags |= kEyeOpticsViewParallax;
		}
		if ( enableLimbalRing ) {
			flags |= kEyeOpticsLimbalRing;
		}
		if ( enableScleraSss ) {
			flags |= kEyeOpticsScleraSss;
		}
		if ( enableLightLinkedCatchlights ) {
			flags |= kEyeOpticsCatchlights;
		}

		u.corneaOptics = simd_make_float4( corneaIor, corneaF0, corneaRadiusMm, eyeballRadiusMm );
		u.irisAnatomy =
			simd_make_float4( irisRadiusMm, anteriorChamberDepthMm, irisConcavityMm, defaultPupilRadiusMm );
		u.limbalCaustic =
			simd_make_float4( limbalRingWidthMm, limbalRingDarkening, causticFocusGain, causticJacobianClamp );
		u.corneaAndSclera = simd_make_float4( corneaRoughness, scleraSssWrap, scleraRoughness, 0.0f );
		u.scleraSssTint =
			simd_make_float4( scleraSssTint.x, scleraSssTint.y, scleraSssTint.z, ambientEnvFloor );
		u.countsFlags = simd_make_uint4( lightCount, queryCount, snellNewtonIterations, flags );
		return u;
	}
};

// ============================================================================
// Ergonomic Builders for Studio Eye Lights, Catchlight Cards & Eye Queries
// ============================================================================
inline EyeLightGpu makeEyeKeyLight( simd_float3 dirToLightEyeLocal, simd_float3 colorRgb, float intensity,
									bool alsoCatchlight = true, float catchlightGain = 1.0f,
									uint64_t channelMask = kEyeChannelAll ) noexcept {
	EyeLightGpu l{};
	const simd_float3 L = hloNormalize3( dirToLightEyeLocal );
	l.dirToLightAngularRad = simd_make_float4( L.x, L.y, L.z, 0.06f );
	l.tangentHalfW = simd_make_float4( 1.0f, 0.0f, 0.0f, 0.06f );
	l.bitangentHalfH = simd_make_float4( 0.0f, 1.0f, 0.0f, 0.06f );
	l.colorIntensity = simd_make_float4( colorRgb.x, colorRgb.y, colorRgb.z, intensity );
	l.catchlightParams = simd_make_float4( catchlightGain, 0.0f, 0.02f, 0.0f );
	uint32_t flags = kEyeLightFlagIlluminatesIris;
	if ( alsoCatchlight ) {
		flags |= kEyeLightFlagIlluminatesCatchlight;
	}
	l.metaAndChannels =
		simd_make_uint4( uint32_t( kEyeLightDirectional ) | ( flags << 8u ),
						 uint32_t( channelMask & 0xFFFFFFFFull ), uint32_t( channelMask >> 32u ), 0u );
	return l;
}

inline EyeLightGpu makeEyeCatchlightCard( simd_float3 dirToCardEyeLocal, float halfWidthDeg,
										  float halfHeightDeg, simd_float3 colorRgb, float radiance,
										  float catchlightGain = 2.0f,
										  uint64_t channelMask = kEyeChannelCatchlight,
										  bool catchlightOnly = true,
										  EyeLightShape shape = kEyeLightRectCard ) noexcept {
	EyeLightGpu l{};
	const simd_float3 L = hloNormalize3( dirToCardEyeLocal );
	const simd_float3 upHint =
		( std::abs( L.y ) < 0.95f ) ? simd_float3{ 0.0f, 1.0f, 0.0f } : simd_float3{ 1.0f, 0.0f, 0.0f };
	const simd_float3 T = hloNormalize3( simd_cross( upHint, L ) );
	const simd_float3 B = simd_cross( L, T );

	l.dirToLightAngularRad = simd_make_float4( L.x, L.y, L.z, halfWidthDeg * kHloDegToRad );
	l.tangentHalfW = simd_make_float4( T.x, T.y, T.z, halfWidthDeg * kHloDegToRad );
	l.bitangentHalfH = simd_make_float4( B.x, B.y, B.z, halfHeightDeg * kHloDegToRad );
	l.colorIntensity = simd_make_float4( colorRgb.x, colorRgb.y, colorRgb.z, radiance );
	l.catchlightParams = simd_make_float4( catchlightGain, 0.65f, 0.015f, 0.0f );
	uint32_t flags = kEyeLightFlagIlluminatesCatchlight;
	if ( catchlightOnly ) {
		flags |= kEyeLightFlagCatchlightOnly;
	} else {
		flags |= kEyeLightFlagIlluminatesIris;
	}
	l.metaAndChannels =
		simd_make_uint4( uint32_t( shape ) | ( flags << 8u ), uint32_t( channelMask & 0xFFFFFFFFull ),
						 uint32_t( channelMask >> 32u ), 0u );
	return l;
}

inline EyeLightGpu makeEyeRingCatchlight( simd_float3 dirToRingEyeLocal, float outerAngleDeg, float innerRatio,
										  simd_float3 colorRgb, float radiance, float catchlightGain = 2.2f,
										  uint64_t channelMask = kEyeChannelCatchlight ) noexcept {
	EyeLightGpu l = makeEyeCatchlightCard( dirToRingEyeLocal, outerAngleDeg, outerAngleDeg, colorRgb, radiance,
										   catchlightGain, channelMask, true, kEyeLightRingLight );
	l.catchlightParams.y = std::clamp( innerRatio, 0.15f, 0.92f );
	return l;
}

inline HeroEyeQuery makeHeroEyeQuery( float localXMm, float localYMm,
									  simd_float3 viewDirEyeLocal = simd_float3{ 0.0f, 0.0f, 1.0f },
									  simd_float3 irisOuterRgb = simd_float3{ 0.14f, 0.28f, 0.34f },
									  simd_float3 irisInnerRgb = simd_float3{ 0.36f, 0.30f, 0.16f },
									  uint64_t receiverChannelMask = kEyeChannelAll,
									  uint32_t queryFlags = kEyeQueryFlagNone,
									  float pupilRadiusMm = 0.0f ) noexcept {
	HeroEyeQuery q{};
	const simd_float3 V = hloNormalize3( viewDirEyeLocal );
	q.localPosPupilMm = simd_make_float4( localXMm, localYMm, pupilRadiusMm, 0.0f );
	q.viewDirEyeLocal = simd_make_float4( V.x, V.y, V.z, 0.0f );
	q.irisOuterRgb = simd_make_float4( irisOuterRgb.x, irisOuterRgb.y, irisOuterRgb.z, 0.45f );
	q.irisInnerRgb = simd_make_float4( irisInnerRgb.x, irisInnerRgb.y, irisInnerRgb.z, 0.35f );
	q.scleraAlbedoNrmX = simd_make_float4( 0.86f, 0.82f, 0.78f, 0.0f );
	q.nonEyeNormalMeta = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.04f );
	q.channelMaskFlags = simd_make_uint4( uint32_t( receiverChannelMask & 0xFFFFFFFFull ),
										  uint32_t( receiverChannelMask >> 32u ), queryFlags, 0u );
	return q;
}

#ifdef __OBJC__

// ============================================================================
// HeroLookDevOpticsEngine: Compact Metal GPU Driver for Photoreal Hero Eyes
// ============================================================================
class HeroLookDevOpticsEngine {
public:
	HeroLookDevOpticsEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const HeroLookDevOpticsConfig& cfg,
					 std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "HeroLookDevOpticsEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;

		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:@"heroLookDevOpticsEvalKernel"];
		if ( fn == nil ) {
			setError( errorOut, "Missing heroLookDevOpticsEvalKernel Metal function" );
			return false;
		}
		psoEval_ = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( psoEval_ == nil ) {
			setError( errorOut, "Failed to compile HeroLookDevOptics compute pipeline", err );
			return false;
		}

		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		lightCap_ = std::max( cfg_.maxEyeLights, 1u );
		queryCap_ = std::max( cfg_.maxEyeQueries, 16u );

		lightsBuf_ = [device_ newBufferWithLength:size_t( lightCap_ ) * sizeof( EyeLightGpu ) options:shared];
		queryBuf_ = [device_ newBufferWithLength:size_t( queryCap_ ) * sizeof( HeroEyeQuery ) options:shared];
		resultBuf_ = [device_ newBufferWithLength:size_t( queryCap_ ) * sizeof( HeroEyeResult ) options:shared];
		if ( !lightsBuf_ || !queryBuf_ || !resultBuf_ ) {
			setError( errorOut, "Failed to allocate HeroLookDevOptics GPU buffers" );
			return false;
		}

		// Exact analytic Snell refraction requires zero LUT VRAM — only compact light & query buffers!
		vramBytes_ = size_t( lightsBuf_.length ) + size_t( queryBuf_.length ) + size_t( resultBuf_.length );
		return true;
	}

	uint32_t uploadEyeLights( std::span<const EyeLightGpu> lights ) noexcept {
		const uint32_t n = static_cast<uint32_t>( lights.size() );
		if ( n > lightCap_ && device_ != nil ) {
			const uint32_t nextCap = std::max( n, lightCap_ * 2u );
			id<MTLBuffer> grown = [device_ newBufferWithLength:size_t( nextCap ) * sizeof( EyeLightGpu )
													   options:MTLResourceStorageModeShared];
			if ( grown != nil ) {
				lightsBuf_ = grown;
				lightCap_ = nextCap;
			}
		}
		const uint32_t uploadN = std::min( n, lightCap_ );
		if ( uploadN > 0u && lightsBuf_ != nil ) {
			std::memcpy( lightsBuf_.contents, lights.data(), uploadN * sizeof( EyeLightGpu ) );
		}
		lightCount_ = uploadN;
		return uploadN;
	}

	uint32_t encodeEvaluateEyeBatch( id<MTLCommandBuffer> cmd, std::span<const HeroEyeQuery> queries,
									 float ambientEnvFloor = 0.0f, uint32_t extraFlags = kEyeOpticsNone ) {
		const uint32_t req = static_cast<uint32_t>( queries.size() );
		if ( req == 0u || cmd == nil ) {
			return 0u;
		}
		ensureQueryCapacity( req );
		const uint32_t n = std::min( req, queryCap_ );
		std::memcpy( queryBuf_.contents, queries.data(), n * sizeof( HeroEyeQuery ) );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return 0u;
		}
		enc.label = @"HeroLookDevOptics.EvalCornealCausticsAndCatchlights";

		const HeroEyeUniforms u = cfg_.toUniforms( lightCount_, n, ambientEnvFloor, extraFlags );
		[enc setComputePipelineState:psoEval_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:lightsBuf_ offset:0 atIndex:1];
		[enc setBuffer:queryBuf_ offset:0 atIndex:2];
		[enc setBuffer:resultBuf_ offset:0 atIndex:3];
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
		[enc endEncoding];
		return n;
	}

	[[nodiscard]] std::span<const HeroEyeResult> eyeResults( uint32_t count ) const noexcept {
		const uint32_t n = std::min( count, queryCap_ );
		return std::span<const HeroEyeResult>( static_cast<const HeroEyeResult*>( resultBuf_.contents ), n );
	}

	[[nodiscard]] size_t vramBytes() const noexcept { return vramBytes_; }
	[[nodiscard]] uint32_t lightCapacity() const noexcept { return lightCap_; }
	[[nodiscard]] uint32_t queryCapacity() const noexcept { return queryCap_; }
	[[nodiscard]] const HeroLookDevOpticsConfig& config() const noexcept { return cfg_; }

private:
	static void setError( std::string* out, const char* msg, NSError* err = nil ) {
		if ( out == nullptr ) {
			return;
		}
		*out = msg;
		if ( err != nil ) {
			*out += ": ";
			*out += err.localizedDescription.UTF8String;
		}
	}

	void ensureQueryCapacity( uint32_t required ) noexcept {
		if ( required <= queryCap_ || device_ == nil ) {
			return;
		}
		const uint32_t nextCap = std::max( required, queryCap_ * 2u );
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		id<MTLBuffer> qb =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( HeroEyeQuery ) options:shared];
		id<MTLBuffer> rb =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( HeroEyeResult ) options:shared];
		if ( qb != nil && rb != nil ) {
			queryBuf_ = qb;
			resultBuf_ = rb;
			queryCap_ = nextCap;
		}
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	HeroLookDevOpticsConfig cfg_{};
	id<MTLComputePipelineState> psoEval_ = nil;

	id<MTLBuffer> lightsBuf_ = nil;
	id<MTLBuffer> queryBuf_ = nil;
	id<MTLBuffer> resultBuf_ = nil;

	uint32_t lightCap_ = 0u;
	uint32_t queryCap_ = 0u;
	uint32_t lightCount_ = 0u;
	size_t vramBytes_ = 0u;
};

#endif // __OBJC__

} // namespace engine::render::lighting::cinema_frontier
