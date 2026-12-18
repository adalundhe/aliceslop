#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Visuals/HybridReflections.h"
#include "Engine/Render/Visuals/LiquidTable.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#include <stdexcept>
#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Streaming/ResidentPrograms.hpp"
#include "Engine/Render/Reflections/HiZPyramid.hpp"
#endif

namespace engine::render::visuals {

// ============================================================================
// HybridReflectionsConfig: Strict Fail-Loudly Mirrored Configuration
// Default-ON across all stages (zero degraded legacy fallback!)
// ============================================================================
struct HybridReflectionsConfig {
	bool defaultEnabled = true;
	bool halfResMode = true;
	bool enableHardwareRt = true;
	bool enableWaterFilmOptics = true;
	bool enableVirtualHitReprojection = true;
	bool enableSvgfAtrous = true;

	uint32_t maxSsrSteps = 32u;
	uint32_t atrousIterations = 2u;
	uint32_t maxRtMaterials = 1024u;
	float maxMissedRayFraction = 1.0f;
	float nearPlaneCm = 2.0f;
	float farPlaneCm = 100000.0f;
	float roughnessCutoff = 0.55f;
	float wetnessFloor = 0.04f;
	float thicknessCm = 24.0f;
	float maxRayDistCm = 4500.0f;
	float rtMinDistCm = 1.0f;
	float ssrConfidenceThreshold = 0.85f;
	float temporalWeight = 0.90f;
	float svgfSigmaDepth = 0.03f;
	float svgfSigmaNormal = 16.0f;
	float svgfSigmaLuminance = 2.0f;
	float rainRippleIntensity = 0.65f;
	float defaultPuddleDepthCm = 1.5f;
	engine::core::ConfigVec3 waterAbsorptionSigmaM{ 0.45f, 0.12f, 0.05f };

	[[nodiscard]] static engine::core::ConfigResult<HybridReflectionsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		HybridReflectionsConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.defaultEnabled = r.requireBool( "default_enabled" );
		cfg.halfResMode = r.requireBool( "half_res_mode" );
		cfg.enableHardwareRt = r.requireBool( "enable_hardware_rt" );
		cfg.enableWaterFilmOptics = r.requireBool( "enable_water_film_optics" );
		cfg.enableVirtualHitReprojection = r.requireBool( "enable_virtual_hit_reprojection" );
		cfg.enableSvgfAtrous = r.requireBool( "enable_svgf_atrous" );
		cfg.maxSsrSteps = r.requireUint( "max_ssr_steps", 1u, 1024u );
		cfg.atrousIterations = r.requireUint( "atrous_iterations", 0u, 16u );
		cfg.maxRtMaterials = r.requireUint( "max_rt_materials", 1u, 16777216u );
		cfg.maxMissedRayFraction = r.requireFloat( "max_missed_ray_fraction", 0.01f, 4.0f );
		cfg.nearPlaneCm = r.requireFloat( "near_plane_cm", 0.01f, 1e5f );
		cfg.farPlaneCm = r.requireFloat( "far_plane_cm", 10.0f, 1e9f );
		cfg.roughnessCutoff = r.requireFloat( "roughness_cutoff", 0.0f, 1.0f );
		cfg.wetnessFloor = r.requireFloat( "wetness_floor", 0.0f, 1.0f );
		cfg.thicknessCm = r.requireFloat( "thickness_cm", 0.05f, 1e6f );
		cfg.maxRayDistCm = r.requireFloat( "max_ray_dist_cm", 1.0f, 1e8f );
		cfg.rtMinDistCm = r.requireFloat( "rt_min_dist_cm", 0.001f, 1e4f );
		cfg.ssrConfidenceThreshold = r.requireFloat( "ssr_confidence_threshold", 0.0f, 1.0f );
		cfg.temporalWeight = r.requireFloat( "temporal_weight", 0.0f, 0.99f );
		cfg.svgfSigmaDepth = r.requireFloat( "svgf_sigma_depth", 0.0005f, 100.0f );
		cfg.svgfSigmaNormal = r.requireFloat( "svgf_sigma_normal", 0.5f, 1024.0f );
		cfg.svgfSigmaLuminance = r.requireFloat( "svgf_sigma_luminance", 0.05f, 1000.0f );
		cfg.rainRippleIntensity = r.requireFloat( "rain_ripple_intensity", 0.0f, 100.0f );
		cfg.defaultPuddleDepthCm = r.requireFloat( "default_puddle_depth_cm", 0.0f, 1e5f );
		cfg.waterAbsorptionSigmaM = r.requireVec3( "water_absorption_sigma_m", 0.0f, 1000.0f );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<HybridReflectionsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<HybridReflectionsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const HybridReflectionsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<HybridReflectionsConfig>( "Render/Visuals/HybridReflections" );
	}

	[[nodiscard]] uint32_t buildFlags() const noexcept {
		uint32_t f = 0u;
		if ( enableHardwareRt )
			f |= kHybridReflFlagHardwareRt;
		if ( enableWaterFilmOptics )
			f |= kHybridReflFlagWaterFilmOptics | kHybridReflFlagMeniscusTilt | kHybridReflFlagPorosityContrast;
		if ( enableVirtualHitReprojection )
			f |= kHybridReflFlagVirtualHitReproj;
		if ( enableSvgfAtrous )
			f |= kHybridReflFlagSvgfAtrous;
		if ( !halfResMode )
			f |= kHybridReflFlagFullRes;
		return f;
	}
};

// ============================================================================
// CPU Exact Physical Reference (Water-Film Fresnel, Rain Ripples & Parallax)
// Bit-consistent with HybridReflections.metal for strict mathematical proofs!
// ============================================================================
namespace hybrid_refl_ref {

struct WaterFilmOpticsCpu {
	float fresnelR;
	float interfaceT;
	simd_float3 beerTransRgb;
	simd_float3 totalTransmitRgb;
	float effRoughness;
};

inline WaterFilmOpticsCpu evaluateWaterFilmOptics( float cosThetaI, float baseRoughness, float wetness,
												   float puddleDepthCm, simd_float3 absorptionSigmaM,
												   float filmRoughness = kAaaLiquidFilmRoughness ) noexcept {
	WaterFilmOpticsCpu out{};
	const float w = std::clamp( wetness, 0.0f, 1.0f );
	const float cosI = std::clamp( cosThetaI, 0.0f, 1.0f );
	const float R = engine::color::optics::fresnelDielectricScalar( cosI, 1.0f, kWaterIor );

	out.fresnelR = R * w;
	out.interfaceT = 1.0f - out.fresnelR;
	const float depthM = std::max( puddleDepthCm * 0.01f, 0.0f ) * w;
	out.beerTransRgb =
		engine::color::optics::evalTwoWayFilmTransmittance( absorptionSigmaM, depthM, cosI, cosI, kWaterIor );
	out.totalTransmitRgb = out.beerTransRgb * out.interfaceT;
	const auto fresh =
		engine::physics::thermo::makeBuiltinLiquidSpecies( engine::physics::thermo::kLiquidSpeciesFreshWater );
	const auto young = engine::physics::thermo::evalSpeciesAgeOptics( fresh, 0.f, 20.f, .55f, w );
	out.effRoughness = hybridFilmRoughness( baseRoughness, w, puddleDepthCm, fresh, young, filmRoughness );
	return out;
}

inline simd_float3 hashCell3( simd_float2 cell ) noexcept {
	auto fractf = []( float x ) noexcept { return x - std::floor( x ); };
	simd_float3 p3 =
		simd_make_float3( fractf( cell.x * 0.1031f ), fractf( cell.y * 0.1030f ), fractf( cell.x * 0.0973f ) );
	const float d = simd_dot( p3, simd_make_float3( p3.y + 33.33f, p3.z + 33.33f, p3.x + 33.33f ) );
	p3 += simd_make_float3( d, d, d );
	return simd_make_float3( fractf( ( p3.x + p3.y ) * p3.z ), fractf( ( p3.x + p3.z ) * p3.y ),
							 fractf( ( p3.y + p3.z ) * p3.x ) );
}

inline simd_float3 safeNormalize3( simd_float3 v,
								   simd_float3 fallback = simd_make_float3( 0.0f, 0.0f, 1.0f ) ) noexcept {
	const float lenSq = simd_length_squared( v );
	if ( !std::isfinite( lenSq ) || lenSq <= 1e-12f ) {
		return fallback;
	}
	return v / std::sqrt( lenSq );
}

inline simd_float4x4 safeInverse4x4( simd_float4x4 m ) noexcept {
	const float det = simd_determinant( m );
	if ( !std::isfinite( det ) || std::fabs( det ) <= 1e-24f ) {
		return matrix_identity_float4x4;
	}
	const simd_float4x4 inv = simd_inverse( m );
	for ( int c = 0; c < 4; ++c ) {
		const simd_float4 col = inv.columns[c];
		if ( !std::isfinite( col.x ) || !std::isfinite( col.y ) || !std::isfinite( col.z ) ||
			 !std::isfinite( col.w ) ) {
			return matrix_identity_float4x4;
		}
	}
	return inv;
}

inline simd_float2 evalRainRippleLayerGradient( simd_float2 worldXYCm, float timeSec, float cellSizeCm,
												float waveSpeedCmS, float waveK, float amplitude ) noexcept {
	if ( !std::isfinite( cellSizeCm ) || cellSizeCm <= 1e-4f ) {
		return simd_make_float2( 0.0f, 0.0f );
	}
	auto fractf = []( float x ) noexcept { return x - std::floor( x ); };
	const simd_float2 scaled = worldXYCm / cellSizeCm;
	const simd_float2 baseCell = simd_make_float2( std::floor( scaled.x ), std::floor( scaled.y ) );
	simd_float2 gradSum = simd_make_float2( 0.0f, 0.0f );

	for ( int dy = -1; dy <= 1; ++dy ) {
		for ( int dx = -1; dx <= 1; ++dx ) {
			const simd_float2 cell = baseCell + simd_make_float2( float( dx ), float( dy ) );
			const simd_float3 rnd = hashCell3( cell );
			const float period = 1.1f + 0.7f * rnd.z;
			const float age = fractf( ( timeSec / period ) + rnd.z ) * period;
			const simd_float2 dropCenter =
				( cell + simd_make_float2( 0.2f + rnd.x * 0.6f, 0.2f + rnd.y * 0.6f ) ) * cellSizeCm;
			const simd_float2 delta = worldXYCm - dropCenter;
			const float r = std::sqrt( std::max( simd_dot( delta, delta ), 1e-4f ) );
			const float frontR = waveSpeedCmS * age;
			const float distToFront = r - frontR;
			const float bandWidth = 2.8f + 1.4f * age;
			const float env = std::exp( -1.85f * age ) *
							  std::exp( -( distToFront * distToFront ) / ( bandWidth * bandWidth ) );
			if ( env > 1e-4f ) {
				const float phase = waveK * distToFront;
				const float dHdr = amplitude * env *
								   ( waveK * std::cos( phase ) -
									 ( 2.0f * distToFront / ( bandWidth * bandWidth ) ) * std::sin( phase ) );
				gradSum += ( delta / r ) * dHdr;
			}
		}
	}
	return gradSum;
}

inline simd_float3 perturbLiquidRippleAndMeniscusNormal( simd_float3 baseN, simd_float3 worldPosCm,
														 float wetness, float rainIntensity, float timeSec,
														 float capillaryDamping, simd_float2 meniscusGradXY,
														 float meniscusTiltGain ) noexcept {
	const simd_float3 safeBaseN = safeNormalize3( baseN, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	const float puddleMask = std::clamp( ( wetness - 0.15f ) / 0.85f, 0.0f, 1.0f );
	const float upAlign = std::clamp( safeBaseN.z, 0.0f, 1.0f );
	const float flatBlend = puddleMask * upAlign * 0.85f;
	simd_float3 nLiquid =
		safeNormalize3( safeBaseN * ( 1.0f - flatBlend ) + simd_make_float3( 0.0f, 0.0f, flatBlend ),
						simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	simd_float2 totalGrad = simd_make_float2( 0.0f, 0.0f );
	const float damp = std::clamp( capillaryDamping, 0.01f, 1.0f );
	if ( rainIntensity > 1e-4f && puddleMask > 1e-4f && upAlign > 0.25f ) {
		const simd_float2 g0 = evalRainRippleLayerGradient( simd_make_float2( worldPosCm.x, worldPosCm.y ),
															timeSec, 22.0f, 18.0f, 1.35f, 0.055f );
		const simd_float2 g1 =
			evalRainRippleLayerGradient( simd_make_float2( worldPosCm.x + 7.3f, worldPosCm.y + 11.9f ),
										 timeSec * 1.23f + 0.41f, 14.0f, 14.5f, 1.85f, 0.035f );
		totalGrad += ( g0 + g1 ) * ( rainIntensity * puddleMask * upAlign * damp );
	}
	if ( simd_dot( meniscusGradXY, meniscusGradXY ) > 1e-6f && wetness > 1e-4f ) {
		totalGrad += meniscusGradXY * ( meniscusTiltGain * std::clamp( wetness, 0.0f, 1.0f ) );
	}
	return safeNormalize3( nLiquid - simd_make_float3( totalGrad.x, totalGrad.y, 0.0f ), nLiquid );
}

inline simd_float3 perturbWaterRippleNormal( simd_float3 baseN, simd_float3 worldPosCm, float wetness,
											 float rainIntensity, float timeSec ) noexcept {
	return perturbLiquidRippleAndMeniscusNormal( baseN, worldPosCm, wetness, rainIntensity, timeSec, 1.0f,
												 simd_make_float2( 0.0f, 0.0f ), 0.0f );
}

// Projects either surface position or virtual reflected hit point P_virtual = P_surf + I * hitDist.
inline simd_float2 projectWorldToUv( simd_float4x4 vp, simd_float3 worldPos ) noexcept {
	const simd_float4 clip = simd_mul( vp, simd_make_float4( worldPos, 1.0f ) );
	const float invW = 1.0f / std::max( clip.w, 1e-6f );
	return simd_make_float2( 0.5f + 0.5f * clip.x * invW, 0.5f - 0.5f * clip.y * invW );
}

inline simd_float2 reprojectVirtualHitUv( simd_float4x4 prevVp, simd_float3 currCamPos, simd_float3 surfPos,
										  float hitDistCm ) noexcept {
	const simd_float3 incidentI = safeNormalize3( surfPos - currCamPos, simd_make_float3( 0.0f, 0.0f, 0.0f ) );
	const simd_float3 virtualPos = surfPos + incidentI * hitDistCm;
	return projectWorldToUv( prevVp, virtualPos );
}

} // namespace hybrid_refl_ref

// Supply the same registered AaaShadingModels film width, local temperature
// and relative humidity that are used for direct illumination.
struct ReflectionFilm {
	float liquidFilmRoughness = kAaaLiquidFilmRoughness;
	float temperatureC = 20.f;
	float relativeHumidity = .55f;
};

inline HybridReflectionsUniforms
makeHybridReflectionsUniforms( const HybridReflectionsConfig& cfg, simd_float4x4 viewProj,
							   simd_float4x4 prevViewProj, simd_float3 cameraPosCm, float timeSec,
							   uint32_t fullW, uint32_t fullH, uint32_t hiZMipCount, uint32_t maxMissedRays,
							   uint32_t rtMaterialCount, uint32_t frameIndex, bool historyValid,
							   ReflectionFilm film = {} ) noexcept {
	const uint32_t traceW = cfg.halfResMode ? std::max( 1u, ( fullW + 1u ) / 2u ) : fullW;
	const uint32_t traceH = cfg.halfResMode ? std::max( 1u, ( fullH + 1u ) / 2u ) : fullH;
	HybridReflectionsUniforms u{};
	u.viewProj = viewProj;
	u.invViewProj = hybrid_refl_ref::safeInverse4x4( viewProj );
	u.prevViewProj = prevViewProj;
	u.invPrevViewProj = hybrid_refl_ref::safeInverse4x4( prevViewProj );
	u.cameraPosTime = simd_make_float4( cameraPosCm, timeSec );
	u.viewportFullTrace = simd_make_float4( float( fullW ), float( fullH ), float( traceW ), float( traceH ) );
	u.skyZenithRain = simd_make_float4( 0.08f, 0.14f, 0.28f, cfg.rainRippleIntensity );
	u.skyHorizonExp = simd_make_float4( 0.25f, 0.30f, 0.38f, 1.0f );
	u.irradianceOriginInvSpan = simd_make_float4( -2048.0f, -2048.0f, -512.0f, 1.0f / 4096.0f );
	u.keyLightDirIntensity = simd_make_float4( 0.35f, 0.45f, 0.82f, 3.0f );
	u.keyLightColorAmbient = simd_make_float4( 1.0f, 0.96f, 0.90f, 0.12f );
	u.waterAbsorptionDepth = simd_make_float4( cfg.waterAbsorptionSigmaM.x, cfg.waterAbsorptionSigmaM.y,
											   cfg.waterAbsorptionSigmaM.z, cfg.defaultPuddleDepthCm );
	u.nearPlaneCm = cfg.nearPlaneCm;
	u.farPlaneCm = cfg.farPlaneCm;
	u.roughnessCutoff = cfg.roughnessCutoff;
	u.wetnessFloor = cfg.wetnessFloor;
	u.thicknessCm = cfg.thicknessCm;
	u.maxRayDistCm = cfg.maxRayDistCm;
	u.rtMinDistCm = cfg.rtMinDistCm;
	u.ssrConfidenceThreshold = cfg.ssrConfidenceThreshold;
	u.temporalWeight = cfg.temporalWeight;
	u.svgfSigmaDepth = cfg.svgfSigmaDepth;
	u.svgfSigmaNormal = cfg.svgfSigmaNormal;
	u.svgfSigmaLuminance = cfg.svgfSigmaLuminance;
	u.hiZMipCount = std::max( hiZMipCount, 1u );
	u.maxSsrSteps = cfg.maxSsrSteps;
	u.maxMissedRays = maxMissedRays;
	u.rtMaterialCount = rtMaterialCount;
	u.frameIndex = frameIndex;
	u.historyValid = historyValid ? 1u : 0u;
	u.flags = cfg.buildFlags();
	u.atrousStepPx = 1u;
	u.speciesCount = engine::physics::thermo::kLiquidSpeciesBuiltinCount;
	u.liquidFilmRoughness = film.liquidFilmRoughness;
	u.temperatureC = film.temperatureC;
	u.relativeHumidity = film.relativeHumidity;
	return u;
}

#ifdef __OBJC__

// A game can resolve the compacted misses against its own streamed scene,
// including software geometry. The standard hardware path remains available
// for scenes with a single material per instance. All filtering and statistics
// share the same command stream. The optional binder is immediate, synchronous.
struct SceneResolve {
	id<MTLComputePipelineState> pipeline = nil;
	void* context = nullptr;
	void ( *bind )( void*, id<MTLComputeCommandEncoder> ) = nullptr;
	bool hardware = false;
};
class HybridReflectionsPipeline {
public:
	HybridReflectionsPipeline() = default;

	bool initialize( ::engine::streaming::ResidentPrograms& programs, uint32_t fullW, uint32_t fullH,
					 const HybridReflectionsConfig& cfg, std::string* errorOut = nullptr ) {
		id<MTLDevice> dev = programs.device();
		if ( fullW == 0u || fullH == 0u ) {
			setError( errorOut,
					  "HybridReflectionsPipeline requires valid Metal device, library, and dimensions" );
			return false;
		}
		if ( !( cfg.rtMinDistCm > 0.f && cfg.rtMinDistCm < cfg.maxRayDistCm &&
				std::isfinite( cfg.maxRayDistCm ) && cfg.nearPlaneCm > 0.f &&
				cfg.nearPlaneCm < cfg.farPlaneCm && std::isfinite( cfg.farPlaneCm ) ) ||
			 !cfg.maxSsrSteps || cfg.atrousIterations > 32u ) {
			setError( errorOut, "Invalid reflection parameters for camera, trace or stride" );
			return false;
		}
		// The missed work item packs two source coordinates in one uint.
		if ( fullW > 65536u || fullH > 65536u ) {
			setError( errorOut, "Reflection coordinate exceeds the packed work item" );
			return false;
		}
		device_ = dev;
		cfg_ = cfg;
		fullW_ = fullW;
		fullH_ = fullH;
		traceW_ = cfg.halfResMode ? std::max( 1u, ( fullW + 1u ) / 2u ) : fullW;
		traceH_ = cfg.halfResMode ? std::max( 1u, ( fullH + 1u ) / 2u ) : fullH;
		const double tickets = std::ceil( double( traceW_ ) * double( traceH_ ) * cfg.maxMissedRayFraction );
		if ( !( tickets >= 1.0 && tickets <= double( UINT32_MAX ) ) ||
			 uint64_t( traceW_ ) * traceH_ > UINT32_MAX ||
			 std::max( 64., tickets ) > double( device_.maxBufferLength / sizeof( MissedRayWorkItem ) ) ||
			 cfg.maxRtMaterials > device_.maxBufferLength / sizeof( RtInstanceMaterial ) ) {
			setError( errorOut, "Reflection worklist or material table exceeds device capacity" );
			return false;
		}
		maxMissedRays_ = std::max( 64u, static_cast<uint32_t>( tickets ) );
		rtMaterialsCapacity_ = std::max( 1u, cfg.maxRtMaterials );

		auto build = [errorOut]( ::engine::streaming::ResidentPrograms& cache, NSString* name,
								 __strong id<MTLComputePipelineState>& pipeline ) {
			pipeline = cache.request( name, errorOut );
			return pipeline != nil;
		};
		if ( !pyramid_.initialize( programs, build ) )
			return false;
		if ( !build( programs, @"hybridReflResetStatsKernel", psoResetStats_ ) )
			return false;
		if ( !build( programs, @"hybridReflResetStripeCursorKernel", psoResetStripeCursor_ ) )
			return false;
		if ( !build( programs, @"hybridReflSsrCompactKernel", psoSsrCompact_ ) )
			return false;
		if ( !build( programs, @"hybridReflPrepIndirectKernel", psoPrepIndirect_ ) )
			return false;
		if ( [device_ supportsRaytracing] ) {
			if ( !build( programs, @"hybridReflHardwareRtKernel", psoHardwareRt_ ) )
				return false;
		}
		if ( !build( programs, @"hybridReflTemporalResolveKernel", psoTemporalResolve_ ) )
			return false;
		if ( !build( programs, @"hybridReflAtrousKernel", psoAtrous_ ) )
			return false;
		if ( !build( programs, @"hybridReflCompositeWaterKernel", psoCompositeWater_ ) )
			return false;

		const MTLTextureUsage rwUsage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		rawOrScratchTex_ = makePrivateTex2D( MTLPixelFormatRGBA16Float, traceW_, traceH_, rwUsage );
		historyTex_[0] = makePrivateTex2D( MTLPixelFormatRGBA16Float, traceW_, traceH_, rwUsage );
		historyTex_[1] = makePrivateTex2D( MTLPixelFormatRGBA16Float, traceW_, traceH_, rwUsage );
		hitMetaTex_ = makePrivateTex2D( MTLPixelFormatRG16Float, traceW_, traceH_, rwUsage );
		momentsTex_[0] = makePrivateTex2D( MTLPixelFormatRG16Float, traceW_, traceH_, rwUsage );
		momentsTex_[1] = makePrivateTex2D( MTLPixelFormatRG16Float, traceW_, traceH_, rwUsage );

		missedWorklistBuf_ = [device_ newBufferWithLength:sizeof( MissedRayWorkItem ) * maxMissedRays_
												  options:MTLResourceStorageModePrivate];
		indirectArgsBuf_ =
			[device_ newBufferWithLength:sizeof( HybridRtIndirectArgs ) options:MTLResourceStorageModeShared];
		statsBuf_ =
			[device_ newBufferWithLength:sizeof( HybridReflectionStats ) options:MTLResourceStorageModeShared];
		stripeCursorBuf_ =
			[device_ newBufferWithLength:sizeof( HybridStripeCursor ) options:MTLResourceStorageModePrivate];
		rtMaterialsBuf_ = [device_ newBufferWithLength:sizeof( RtInstanceMaterial ) * rtMaterialsCapacity_
											   options:MTLResourceStorageModeShared];

		std::array<engine::physics::thermo::LiquidSpeciesGpu,
				   engine::physics::thermo::kLiquidSpeciesBuiltinCount>
			builtinSpecies{};
		for ( uint32_t i = 0u; i < engine::physics::thermo::kLiquidSpeciesBuiltinCount; ++i ) {
			builtinSpecies[i] = engine::physics::thermo::makeBuiltinLiquidSpecies( i );
		}
		defaultSpeciesBuf_ = [device_ newBufferWithBytes:builtinSpecies.data()
												  length:sizeof( builtinSpecies )
												 options:MTLResourceStorageModeShared];

		MTLTextureDescriptor* fbDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:1u
															  height:1u
														   mipmapped:NO];
		fbDesc.storageMode = MTLStorageModeShared;
		fbDesc.usage = MTLTextureUsageShaderRead;
		fallbackLiquidStateTex_ = [device_ newTextureWithDescriptor:fbDesc];
		fallbackMeniscusPorosityTex_ = [device_ newTextureWithDescriptor:fbDesc];

		if ( !rawOrScratchTex_ || !historyTex_[0] || !historyTex_[1] || !hitMetaTex_ || !momentsTex_[0] ||
			 !momentsTex_[1] || !missedWorklistBuf_ || !indirectArgsBuf_ || !statsBuf_ || !stripeCursorBuf_ ||
			 !rtMaterialsBuf_ || !defaultSpeciesBuf_ || !fallbackLiquidStateTex_ ||
			 !fallbackMeniscusPorosityTex_ ) {
			setError( errorOut, "Failed to allocate HybridReflectionsPipeline GPU resources" );
			return false;
		}
		const uint16_t zeroHalf4[4] = { 0u, 0u, 0u, 0u };
		auto toHalfBits = []( float v ) noexcept -> uint16_t {
			const __fp16 h = static_cast<__fp16>( v );
			uint16_t bits = 0u;
			std::memcpy( &bits, &h, sizeof( bits ) );
			return bits;
		};
		const uint16_t defaultMpHalf4[4] = { 0u, 0u, toHalfBits( 0.75f ), toHalfBits( 1.52f ) };
		[fallbackLiquidStateTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
								   mipmapLevel:0u
									 withBytes:zeroHalf4
								   bytesPerRow:sizeof( zeroHalf4 )];
		[fallbackMeniscusPorosityTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
										mipmapLevel:0u
										  withBytes:defaultMpHalf4
										bytesPerRow:sizeof( defaultMpHalf4 )];
		historyIndex_ = 0u;
		finalOutputTex_ = nil;
		rtMaterialCount_ = 0u;
		return true;
	}

	// Grow the material table as a unit. No partial replacement on a
	// rejected upload, which would silently remap the remaining instances.
	uint32_t uploadRtMaterials( std::span<const RtInstanceMaterial> mats ) noexcept {
		if ( !mats.empty() && ( device_ == nil || mats.size() > UINT32_MAX ||
								mats.size() > device_.maxBufferLength / sizeof( RtInstanceMaterial ) ) )
			return 0u;
		const uint32_t count = static_cast<uint32_t>( mats.size() );
		if ( count > rtMaterialsCapacity_ && device_ != nil ) {
			uint32_t nextCap = std::max( rtMaterialsCapacity_, 1u );
			while ( nextCap < count ) {
				nextCap = ( nextCap <= ( UINT32_MAX / 2u ) ) ? ( nextCap * 2u ) : count;
			}
			if ( nextCap > device_.maxBufferLength / sizeof( RtInstanceMaterial ) )
				nextCap = count;
			id<MTLBuffer> grown = [device_ newBufferWithLength:sizeof( RtInstanceMaterial ) * size_t( nextCap )
													   options:MTLResourceStorageModeShared];
			if ( grown == nil && nextCap != count ) {
				nextCap = count;
				grown = [device_ newBufferWithLength:sizeof( RtInstanceMaterial ) * size_t( nextCap )
											 options:MTLResourceStorageModeShared];
			}
			if ( !grown )
				return 0u;
			{
				rtMaterialsBuf_ = grown;
				rtMaterialsCapacity_ = nextCap;
			}
		}
		const uint32_t copyCount = count;
		if ( copyCount > 0u && rtMaterialsBuf_ != nil ) {
			std::memcpy( rtMaterialsBuf_.contents, mats.data(),
						 size_t( copyCount ) * sizeof( RtInstanceMaterial ) );
		}
		rtMaterialCount_ = copyCount;
		return copyCount;
	}

	// Builds conservative Hi-Z max-depth mip chain from mip 0 (optional if caller already maintains Hi-Z).
	void encodeBuildHiZ( id<MTLCommandBuffer> cmd, id<MTLTexture> hiZDepth,
						 MTLComputePassDescriptor* counters = nil ) {
		pyramid_.encodeHiZBuild( cmd, hiZDepth, counters );
	}
	const ::engine::render::reflections::HiZPyramid& depthPyramid() const noexcept { return pyramid_; }

	// Encodes all 4 Hybrid Reflection stages in a single streamlined compute encoder:
	//   Stage 1   : Hi-Z GGX VNDF SSR + Threadgroup 2D Morton Z-order missed-ray compaction
	//               (with automatic deterministic multi-stripe drain when maxMissedRays_ < traceW_ * traceH_)
	//   Stage 1.5 : Indirect RT dispatch arg build
	//   Stage 2   : Hardware RT reflection fallback on compacted missed worklist ONLY
	//   Stage 4a  : Virtual-hit-point parallax temporal reprojection + SVGF variance moments
	//   Stage 4b  : Edge-stopping A-Trous wavelet denoising (configurable iterations)
	void encodeExecute( id<MTLCommandBuffer> cmd, HybridReflectionsUniforms uniforms, id<MTLTexture> hiZDepth,
						id<MTLTexture> sceneColor, id<MTLTexture> gbufNormalRough,
						id<MTLTexture> gbufWetnessMotion, id<MTLTexture> irradianceVol,
						id<MTLAccelerationStructure> rtScene = nil,
						NSArray<id<MTLAccelerationStructure>>* referencedBlas = nil,
						id<MTLBuffer> liquidSpeciesBuf = nil, id<MTLTexture> texLiquidSpeciesState = nil,
						id<MTLTexture> texMeniscusPorosity = nil, uint32_t liquidSpeciesCount = 0u,
						const SceneResolve* scene = nullptr, MTLComputePassDescriptor* counters = nil,
						id<MTLTexture> prevHiZDepth = nil, id<MTLTexture> prevGbufNormalRough = nil ) {
		id<MTLBuffer> speciesBuf = resolveFilm( uniforms, liquidSpeciesBuf, liquidSpeciesCount,
												texLiquidSpeciesState, texMeniscusPorosity );
		if ( scene && scene->hardware && !( uniforms.flags & kHybridReflFlagHardwareRt ) )
			throw std::invalid_argument( "Hardware scene query disabled by reflection profile" );
		if ( scene && ( !scene->pipeline || !scene->bind ) )
			throw std::invalid_argument( "Missing scene resolver" );
		if ( scene )
			uniforms.flags |= kHybridReflFlagSceneQuery;
		else
			uniforms.flags &= ~kHybridReflFlagSceneQuery;
		const uint32_t currIdx = historyIndex_ & 1u;
		const uint32_t prevIdx = currIdx ^ 1u;
		const bool canUseRt = ( rtScene != nil ) && ( psoHardwareRt_ != nil ) &&
							  ( ( uniforms.flags & kHybridReflFlagHardwareRt ) != 0u );
		if ( canUseRt && !scene && rtMaterialCount_ == 0u )
			throw std::invalid_argument( "No materials for reflection scene" );
		if ( !canUseRt ) {
			uniforms.flags &= ~kHybridReflFlagHardwareRt;
		}
		uniforms.maxMissedRays = maxMissedRays_;
		uniforms.rtMaterialCount = rtMaterialCount_;

		id<MTLComputeCommandEncoder> enc =
			counters ? [cmd computeCommandEncoderWithDescriptor:counters] : [cmd computeCommandEncoder];
		if ( enc == nil )
			throw std::runtime_error( "Missing hybrid reflection command encoder" );
		enc.label = @"HybridReflections.AllStages";

		// 0. Reset stats, indirect args & stripe cursor
		[enc setComputePipelineState:psoResetStats_];
		[enc setBuffer:statsBuf_ offset:0 atIndex:0];
		[enc setBuffer:indirectArgsBuf_ offset:0 atIndex:1];
		[enc setBuffer:stripeCursorBuf_ offset:0 atIndex:2];
		[enc dispatchThreads:MTLSizeMake( 1u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 1u, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Deterministic zero-drop partition:
		//   - Single full-frame stripe when maxMissedRays_ >= traceW_ * traceH_ (default 1.0) or SSR-only
		//   - Disjoint rectangular stripes/tiles each covering <= maxMissedRays_ pixels when tightly capped
		const uint64_t totalTracePixels = uint64_t( traceW_ ) * uint64_t( traceH_ );
		const bool runRt = canUseRt || ( scene != nullptr );
		uint32_t tileW = traceW_;
		uint32_t tileH = traceH_;
		if ( runRt && uint64_t( maxMissedRays_ ) < totalTracePixels ) {
			if ( maxMissedRays_ >= traceW_ ) {
				tileW = traceW_;
				tileH = std::max( 1u, maxMissedRays_ / traceW_ );
			} else {
				tileW = std::max( 1u, maxMissedRays_ );
				tileH = 1u;
			}
		}

		if ( runRt && referencedBlas != nil ) {
			for ( id<MTLAccelerationStructure> blas in referencedBlas ) {
				[enc useResource:blas usage:MTLResourceUsageRead];
			}
		}

		uint32_t stripeIdx = 0u;
		for ( uint32_t originY = 0u; originY < traceH_; originY += tileH ) {
			const uint32_t h = std::min( tileH, traceH_ - originY );
			for ( uint32_t originX = 0u; originX < traceW_; originX += tileW ) {
				const uint32_t w = std::min( tileW, traceW_ - originX );
				const bool hasMoreStripes = ( originX + w < traceW_ ) || ( originY + h < traceH_ );
				const HybridStripeWindow stripe{ originX, originY, w, h };

				if ( stripeIdx > 0u ) {
					[enc setComputePipelineState:psoResetStripeCursor_];
					[enc setBuffer:stripeCursorBuf_ offset:0 atIndex:0];
					[enc dispatchThreads:MTLSizeMake( 1u, 1u, 1u )
						threadsPerThreadgroup:MTLSizeMake( 1u, 1u, 1u )];
					[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
				}

				// 1. Hi-Z SSR + Threadgroup 2D Morton Z-Order Missed-Ray Compaction
				[enc setComputePipelineState:psoSsrCompact_];
				[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
				[enc setBuffer:missedWorklistBuf_ offset:0 atIndex:1];
				[enc setBuffer:statsBuf_ offset:0 atIndex:2];
				[enc setBuffer:speciesBuf offset:0 atIndex:3];
				[enc setBytes:&stripe length:sizeof( stripe ) atIndex:4];
				[enc setBuffer:stripeCursorBuf_ offset:0 atIndex:5];
				[enc setTexture:hiZDepth atIndex:0];
				[enc setTexture:sceneColor atIndex:1];
				[enc setTexture:gbufNormalRough atIndex:2];
				[enc setTexture:gbufWetnessMotion atIndex:3];
				[enc setTexture:irradianceVol atIndex:4];
				[enc setTexture:rawOrScratchTex_ atIndex:5];
				[enc setTexture:hitMetaTex_ atIndex:6];
				[enc setTexture:( texLiquidSpeciesState ? texLiquidSpeciesState : fallbackLiquidStateTex_ )
						atIndex:7];
				[enc setTexture:( texMeniscusPorosity ? texMeniscusPorosity : fallbackMeniscusPorosityTex_ )
						atIndex:8];
				[enc dispatchThreadgroups:MTLSizeMake( ( w + 15u ) / 16u, ( h + 15u ) / 16u, 1u )
					threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers | MTLBarrierScopeTextures];

				// 2. Hardware RT Reflection Fallback (INDIRECT dispatch ONLY over compacted missed rays!)
				if ( runRt ) {
					[enc setComputePipelineState:psoPrepIndirect_];
					[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
					[enc setBuffer:statsBuf_ offset:0 atIndex:1];
					[enc setBuffer:indirectArgsBuf_ offset:0 atIndex:2];
					[enc setBuffer:stripeCursorBuf_ offset:0 atIndex:3];
					[enc dispatchThreads:MTLSizeMake( 1u, 1u, 1u )
						threadsPerThreadgroup:MTLSizeMake( 1u, 1u, 1u )];
					[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

					[enc setComputePipelineState:scene ? scene->pipeline : psoHardwareRt_];
					[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
					[enc setBuffer:missedWorklistBuf_ offset:0 atIndex:1];
					[enc setBuffer:indirectArgsBuf_ offset:0 atIndex:2];
					[enc setBuffer:rtMaterialsBuf_ offset:0 atIndex:3];
					[enc setBuffer:statsBuf_ offset:0 atIndex:4];
					if ( scene )
						scene->bind( scene->context, enc );
					else
						[enc setAccelerationStructure:rtScene atBufferIndex:5];
					[enc setTexture:hiZDepth atIndex:0];
					[enc setTexture:gbufNormalRough atIndex:1];
					[enc setTexture:irradianceVol atIndex:2];
					[enc setTexture:rawOrScratchTex_ atIndex:3];
					[enc setTexture:hitMetaTex_ atIndex:4];
					if ( scene )
						[enc setTexture:gbufWetnessMotion atIndex:5];
					[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
										   indirectBufferOffset:0
										  threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
					[enc memoryBarrierWithScope:( hasMoreStripes
													  ? ( MTLBarrierScopeBuffers | MTLBarrierScopeTextures )
													  : MTLBarrierScopeTextures )];
				}
				++stripeIdx;
			}
		}

		const bool hasPrevGBuffer = ( prevHiZDepth != nil ) && ( prevGbufNormalRough != nil );
		if ( hasPrevGBuffer ) {
			uniforms.flags |= kHybridReflFlagHasPrevGBuffer;
		} else {
			uniforms.flags &= ~kHybridReflFlagHasPrevGBuffer;
		}

		// 4a. Virtual-Hit-Point Parallax Reflection Reprojection + SVGF Variance Moments
		[enc setComputePipelineState:psoTemporalResolve_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setTexture:rawOrScratchTex_ atIndex:0];
		[enc setTexture:hitMetaTex_ atIndex:1];
		[enc setTexture:historyTex_[prevIdx] atIndex:2];
		[enc setTexture:momentsTex_[prevIdx] atIndex:3];
		[enc setTexture:hiZDepth atIndex:4];
		[enc setTexture:gbufNormalRough atIndex:5];
		[enc setTexture:historyTex_[currIdx] atIndex:6];
		[enc setTexture:momentsTex_[currIdx] atIndex:7];
		[enc setTexture:( hasPrevGBuffer ? prevHiZDepth : hiZDepth ) atIndex:8];
		[enc setTexture:( hasPrevGBuffer ? prevGbufNormalRough : gbufNormalRough ) atIndex:9];
		[enc dispatchThreadgroups:MTLSizeMake( ( traceW_ + 7u ) / 8u, ( traceH_ + 7u ) / 8u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

		// Keep history valid for a return to normal viewing. The raw alpha at
		// this point still describes this trace, before scratch reuse and SVGF.
		if ( ( uniforms.flags & kHybridReflFlagInspectSupport ) != 0u ) {
			finalOutputTex_ = rawOrScratchTex_;
			[enc endEncoding];
			historyIndex_ = prevIdx;
			return;
		}

		// 4b. Edge-Stopping SVGF A-Trous Wavelet Filtering (ping-pong without extra VRAM!)
		id<MTLTexture> srcTex = historyTex_[currIdx];
		id<MTLTexture> dstTex = rawOrScratchTex_;
		const uint32_t iters =
			( ( uniforms.flags & kHybridReflFlagSvgfAtrous ) != 0u ) ? cfg_.atrousIterations : 0u;
		[enc setComputePipelineState:psoAtrous_];
		for ( uint32_t it = 0u; it < iters; ++it ) {
			uniforms.atrousStepPx = ( 1u << it );
			[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
			[enc setTexture:srcTex atIndex:0];
			[enc setTexture:momentsTex_[currIdx] atIndex:1];
			[enc setTexture:hitMetaTex_ atIndex:2];
			[enc setTexture:hiZDepth atIndex:3];
			[enc setTexture:gbufNormalRough atIndex:4];
			[enc setTexture:dstTex atIndex:5];
			[enc dispatchThreadgroups:MTLSizeMake( ( traceW_ + 7u ) / 8u, ( traceH_ + 7u ) / 8u, 1u )
				threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			// The old history has had its final read. Alternate it with scratch.
			// Keep the fresh temporal estimate independent of the number of spatial taps.
			srcTex = dstTex;
			dstTex = ( it & 1u ) ? rawOrScratchTex_ : historyTex_[prevIdx];
		}
		finalOutputTex_ = srcTex;

		[enc endEncoding];
		historyIndex_ = prevIdx;
	}

	// Optional full-res energy-conserving multi-species liquid-film composite pass.
	void encodeCompositeWater( id<MTLCommandBuffer> cmd, const HybridReflectionsUniforms& uniforms,
							   id<MTLTexture> hiZDepth, id<MTLTexture> gbufNormalRough,
							   id<MTLTexture> gbufWetnessMotion, id<MTLTexture> substrateColor,
							   id<MTLTexture> outComposite, id<MTLBuffer> liquidSpeciesBuf = nil,
							   id<MTLTexture> texLiquidSpeciesState = nil,
							   id<MTLTexture> texMeniscusPorosity = nil, id<MTLTexture> customReflectTex = nil,
							   uint32_t liquidSpeciesCount = 0u, MTLComputePassDescriptor* counters = nil ) {
		HybridReflectionsUniforms u = uniforms;
		id<MTLBuffer> speciesBuf =
			resolveFilm( u, liquidSpeciesBuf, liquidSpeciesCount, texLiquidSpeciesState, texMeniscusPorosity );
		id<MTLComputeCommandEncoder> enc =
			counters ? [cmd computeCommandEncoderWithDescriptor:counters] : [cmd computeCommandEncoder];
		if ( enc == nil )
			throw std::runtime_error( "Missing hybrid composite command encoder" );
		enc.label = @"HybridReflections.CompositeWater";
		[enc setComputePipelineState:psoCompositeWater_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:speciesBuf offset:0 atIndex:1];
		[enc setTexture:hiZDepth atIndex:0];
		[enc setTexture:gbufNormalRough atIndex:1];
		[enc setTexture:gbufWetnessMotion atIndex:2];
		[enc setTexture:substrateColor atIndex:3];
		[enc setTexture:( customReflectTex != nil ? customReflectTex : outputTexture() ) atIndex:4];
		[enc setTexture:outComposite atIndex:5];
		[enc setTexture:( texLiquidSpeciesState != nil ? texLiquidSpeciesState : fallbackLiquidStateTex_ )
				atIndex:6];
		[enc setTexture:( texMeniscusPorosity != nil ? texMeniscusPorosity : fallbackMeniscusPorosityTex_ )
				atIndex:7];
		[enc dispatchThreadgroups:MTLSizeMake( ( fullW_ + 7u ) / 8u, ( fullH_ + 7u ) / 8u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		[enc endEncoding];
	}

	id<MTLBuffer> defaultSpeciesBuffer() const noexcept { return defaultSpeciesBuf_; }

	id<MTLBuffer> statsBuffer() const noexcept { return statsBuf_; }

	HybridReflectionStats readStats() const noexcept {
		HybridReflectionStats s{};
		if ( statsBuf_ != nil ) {
			std::memcpy( &s, statsBuf_.contents, sizeof( s ) );
		}
		return s;
	}

	id<MTLTexture> outputTexture() const noexcept {
		return ( finalOutputTex_ != nil ) ? finalOutputTex_ : rawOrScratchTex_;
	}
	id<MTLTexture> hitMetaTexture() const noexcept { return hitMetaTex_; }
	id<MTLTexture> currentHistoryTexture() const noexcept { return historyTex_[( historyIndex_ ^ 1u ) & 1u]; }

	// Exact GPU driver allocated bytes (via MTLResource::allocatedSize).
	size_t persistentBytes() const noexcept {
		size_t b = 0u;
		if ( historyTex_[0] )
			b += historyTex_[0].allocatedSize;
		if ( historyTex_[1] )
			b += historyTex_[1].allocatedSize;
		if ( momentsTex_[0] )
			b += momentsTex_[0].allocatedSize;
		if ( momentsTex_[1] )
			b += momentsTex_[1].allocatedSize;
		return b;
	}

	size_t transientBytes() const noexcept {
		size_t b = 0u;
		if ( rawOrScratchTex_ )
			b += rawOrScratchTex_.allocatedSize;
		if ( hitMetaTex_ )
			b += hitMetaTex_.allocatedSize;
		if ( missedWorklistBuf_ )
			b += missedWorklistBuf_.allocatedSize;
		if ( indirectArgsBuf_ )
			b += indirectArgsBuf_.allocatedSize;
		if ( statsBuf_ )
			b += statsBuf_.allocatedSize;
		if ( stripeCursorBuf_ )
			b += stripeCursorBuf_.allocatedSize;
		if ( rtMaterialsBuf_ )
			b += rtMaterialsBuf_.allocatedSize;
		b += defaultSpeciesBuf_.allocatedSize + fallbackLiquidStateTex_.allocatedSize +
			 fallbackMeniscusPorosityTex_.allocatedSize;
		return b;
	}

	size_t totalAllocatedBytes() const noexcept { return persistentBytes() + transientBytes(); }
	uint32_t traceWidth() const noexcept { return traceW_; }
	uint32_t traceHeight() const noexcept { return traceH_; }
	uint32_t maxMissedRays() const noexcept { return maxMissedRays_; }
	uint32_t rtMaterialsCapacity() const noexcept { return rtMaterialsCapacity_; }

private:
	id<MTLBuffer> resolveFilm( HybridReflectionsUniforms& u, id<MTLBuffer> table, uint32_t count,
							   id<MTLTexture> species, id<MTLTexture> meniscus ) const {
		auto validGrid = [&]( id<MTLTexture> t ) {
			return !t ||
				   ( t.textureType == MTLTextureType2D &&
					 ( ( t.width == 1u && t.height == 1u ) || ( t.width == fullW_ && t.height == fullH_ ) ) );
		};
		if ( !validGrid( species ) || !validGrid( meniscus ) )
			throw std::invalid_argument( "Wet-film data must be uniform or cover the full G-buffer" );
		if ( !( u.liquidFilmRoughness >= 0.f && u.liquidFilmRoughness <= 1.f &&
				std::isfinite( u.temperatureC ) && u.relativeHumidity >= 0.f && u.relativeHumidity <= 1.f ) )
			throw std::invalid_argument( "Invalid film width or environment" );
		id<MTLBuffer> source = table ? table : defaultSpeciesBuf_;
		u.speciesCount =
			count ? liquidTableCount( source.length, count )
				  : boundLiquidTableCount( source.length, u.speciesCount, source != defaultSpeciesBuf_ );
		return source;
	}

	static void setError( std::string* out, const char* msg, NSError* err = nil ) {
		if ( out == nullptr )
			return;
		*out = msg;
		if ( err != nil ) {
			*out += ": ";
			*out += err.localizedDescription.UTF8String;
		}
	}

	id<MTLTexture> makePrivateTex2D( MTLPixelFormat fmt, uint32_t w, uint32_t h, MTLTextureUsage usage ) {
		MTLTextureDescriptor* d =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
		d.storageMode = MTLStorageModePrivate;
		d.usage = usage;
		return [device_ newTextureWithDescriptor:d];
	}

	id<MTLDevice> device_ = nil;
	HybridReflectionsConfig cfg_{};
	uint32_t fullW_ = 0u;
	uint32_t fullH_ = 0u;
	uint32_t traceW_ = 0u;
	uint32_t traceH_ = 0u;
	uint32_t maxMissedRays_ = 0u;
	uint32_t rtMaterialsCapacity_ = 0u;
	uint32_t rtMaterialCount_ = 0u;
	uint32_t historyIndex_ = 0u;

	::engine::render::reflections::HiZPyramid pyramid_;
	id<MTLComputePipelineState> psoResetStats_ = nil;
	id<MTLComputePipelineState> psoResetStripeCursor_ = nil;
	id<MTLComputePipelineState> psoSsrCompact_ = nil;
	id<MTLComputePipelineState> psoPrepIndirect_ = nil;
	id<MTLComputePipelineState> psoHardwareRt_ = nil;
	id<MTLComputePipelineState> psoTemporalResolve_ = nil;
	id<MTLComputePipelineState> psoAtrous_ = nil;
	id<MTLComputePipelineState> psoCompositeWater_ = nil;

	id<MTLTexture> rawOrScratchTex_ = nil;
	id<MTLTexture> historyTex_[2]{ nil, nil };
	id<MTLTexture> hitMetaTex_ = nil;
	id<MTLTexture> momentsTex_[2]{ nil, nil };
	id<MTLTexture> finalOutputTex_ = nil;

	id<MTLBuffer> missedWorklistBuf_ = nil;
	id<MTLBuffer> indirectArgsBuf_ = nil;
	id<MTLBuffer> statsBuf_ = nil;
	id<MTLBuffer> stripeCursorBuf_ = nil;
	id<MTLBuffer> rtMaterialsBuf_ = nil;
	id<MTLBuffer> defaultSpeciesBuf_ = nil;
	id<MTLTexture> fallbackLiquidStateTex_ = nil;
	id<MTLTexture> fallbackMeniscusPorosityTex_ = nil;
};

#endif // __OBJC__

} // namespace engine::render::visuals
