#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/CinematicLightShaping.h"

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
// CinematicLightShapingConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct CinematicLightShapingConfig {
	bool enabled = true;
	uint32_t maxShapedFixtures = 256u;
	uint32_t maxMistBanks = 64u;
	uint32_t maxQueries = 4096u;
	uint32_t froxelWidth = 64u;
	uint32_t froxelHeight = 36u;
	uint32_t froxelDepth = 48u;
	uint32_t hazeRaymarchSteps = 40u;
	float hazeNearCm = 30.0f;
	float hazeFarCm = 6000.0f;
	float baseHazeDensityPerM = 0.018f;
	simd_float3 baseHazeAlbedo = simd_float3{ 0.92f, 0.94f, 0.97f };
	float mieGForward = 0.82f;
	float mieGBack = -0.25f;
	float mieBackLobeWeight = 0.15f;
	uint32_t multiScatterOctaves = 4u;
	float multiScatterContribution = 0.55f;
	float multiScatterExtinctionScale = 0.45f;
	float multiScatterAnisotropyScale = 0.65f;
	bool enableGroundMistBanks = true;
	bool enableDustMotes = true;
	float dustMoteDensity = 0.35f;
	float dustMoteSparkleGain = 3.5f;
	float dustMoteCellSizeCm = 32.0f;
	float defaultFresnelBeamDeg = 32.0f;
	float defaultEggCrateDeg = 40.0f;
	float defaultScrimCutEv = -1.0f;
	bool enableBranchalorisCookie = true;

	[[nodiscard]] static engine::core::ConfigResult<CinematicLightShapingConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		CinematicLightShapingConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.maxShapedFixtures = r.requireUintAtLeast( "max_shaped_fixtures", 1u );
		cfg.maxMistBanks = r.requireUintAtLeast( "max_mist_banks", 1u );
		cfg.maxQueries = r.requireUintAtLeast( "max_queries", 16u );
		cfg.froxelWidth = r.requireUint( "froxel_width", 8u, 1024u );
		cfg.froxelHeight = r.requireUint( "froxel_height", 8u, 1024u );
		cfg.froxelDepth = r.requireUint( "froxel_depth", 4u, 512u );
		cfg.hazeRaymarchSteps = r.requireUintAtLeast( "haze_raymarch_steps", 4u );
		cfg.hazeNearCm = r.requireFloatAtLeast( "haze_near_cm", 1.0f );
		cfg.hazeFarCm = r.requireFloatAtLeast( "haze_far_cm", 50.0f );
		cfg.baseHazeDensityPerM = r.requireFloatAtLeast( "base_haze_density_per_m", 0.0f );
		const auto alb = r.requireVec3( "base_haze_albedo", 0.0f, 1.0f );
		cfg.baseHazeAlbedo = simd_make_float3( alb.x, alb.y, alb.z );
		cfg.mieGForward = r.requireFloat( "mie_g_forward", 0.0f, 0.95f );
		cfg.mieGBack = r.requireFloat( "mie_g_back", -0.95f, 0.0f );
		cfg.mieBackLobeWeight = r.requireFloat( "mie_back_lobe_weight", 0.0f, 0.5f );
		cfg.multiScatterOctaves = r.requireUintAtLeast( "multi_scatter_octaves", 1u );
		cfg.multiScatterContribution = r.requireFloat( "multi_scatter_contribution", 0.0f, 0.95f );
		cfg.multiScatterExtinctionScale = r.requireFloat( "multi_scatter_extinction_scale", 0.05f, 1.0f );
		cfg.multiScatterAnisotropyScale = r.requireFloat( "multi_scatter_anisotropy_scale", 0.05f, 1.0f );
		cfg.enableGroundMistBanks = r.requireBool( "enable_ground_mist_banks" );
		cfg.enableDustMotes = r.requireBool( "enable_dust_motes" );
		cfg.dustMoteDensity = r.requireFloat( "dust_mote_density", 0.0f, 1.0f );
		cfg.dustMoteSparkleGain = r.requireFloatAtLeast( "dust_mote_sparkle_gain", 0.0f );
		cfg.dustMoteCellSizeCm = r.requireFloatAtLeast( "dust_mote_cell_size_cm", 4.0f );
		cfg.defaultFresnelBeamDeg = r.requireFloat( "default_fresnel_beam_deg", 12.0f, 65.0f );
		cfg.defaultEggCrateDeg = r.requireFloat( "default_egg_crate_deg", 5.0f, 85.0f );
		cfg.defaultScrimCutEv = r.requireFloat( "default_scrim_cut_ev", -6.0f, 0.0f );
		cfg.enableBranchalorisCookie = r.requireBool( "enable_branchaloris_cookie" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CinematicLightShapingConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CinematicLightShapingConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CinematicLightShapingConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CinematicLightShapingConfig>(
			"Render/Lighting/CinemaFrontier/CinematicLightShaping" );
	}
};

// ============================================================================
// High-Level VolumetricCinemaHaze Camera & Atmospheric State
// ============================================================================
struct VolumetricCinemaHazeState {
	simd_float3 cameraPosCm = simd_float3{ 0.0f, 0.0f, 160.0f };
	simd_float3 cameraForward = simd_float3{ 1.0f, 0.0f, 0.0f };
	simd_float3 cameraUpHint = simd_float3{ 0.0f, 0.0f, 1.0f };
	float cameraHorizontalFovDeg = 50.0f;
	float cameraAspect = 16.0f / 9.0f;

	float baseHazeDensityPerM = 0.018f;
	simd_float3 baseHazeAlbedo = simd_float3{ 0.92f, 0.94f, 0.97f };
	float mieGForward = 0.82f;
	float mieGBack = -0.25f;
	float mieBackLobeWeight = 0.15f;
	uint32_t multiScatterOctaves = 4u;
	float multiScatterContribution = 0.55f;
	float multiScatterExtinctionScale = 0.45f;
	float multiScatterAnisotropyScale = 0.65f;
	float dustMoteDensity = 0.35f;
	float dustMoteSparkleGain = 3.5f;
	float dustMoteCellSizeCm = 32.0f;
	simd_float3 windVelocityCmSec = simd_float3{ 12.0f, 6.0f, -2.5f };
	float timeSec = 0.0f;

	static VolumetricCinemaHazeState fromConfig( const CinematicLightShapingConfig& cfg ) noexcept {
		VolumetricCinemaHazeState s{};
		s.baseHazeDensityPerM = cfg.baseHazeDensityPerM;
		s.baseHazeAlbedo = cfg.baseHazeAlbedo;
		s.mieGForward = cfg.mieGForward;
		s.mieGBack = cfg.mieGBack;
		s.mieBackLobeWeight = cfg.mieBackLobeWeight;
		s.multiScatterOctaves = cfg.multiScatterOctaves;
		s.multiScatterContribution = cfg.multiScatterContribution;
		s.multiScatterExtinctionScale = cfg.multiScatterExtinctionScale;
		s.multiScatterAnisotropyScale = cfg.multiScatterAnisotropyScale;
		s.dustMoteDensity = cfg.dustMoteDensity;
		s.dustMoteSparkleGain = cfg.dustMoteSparkleGain;
		s.dustMoteCellSizeCm = cfg.dustMoteCellSizeCm;
		return s;
	}

	[[nodiscard]] CinematicShapingUniforms toUniforms( const CinematicLightShapingConfig& cfg,
													   uint32_t fixtureCount, uint32_t mistBankCount,
													   uint32_t queryCount,
													   uint32_t extraFlags = kHazeFlagNone ) const noexcept {
		CinematicShapingUniforms u{};
		const simd_float3 fwd = clsNormalize3( cameraForward );
		const simd_float3 right = clsNormalize3( clsCross3( fwd, cameraUpHint ) );
		const simd_float3 up = clsCross3( right, fwd );
		const float tanX = std::tan( std::clamp( cameraHorizontalFovDeg * 0.5f, 5.0f, 80.0f ) * kClsDegToRad );
		const float tanY = tanX / std::max( cameraAspect, 0.25f );

		uint32_t flags = extraFlags;
		if ( cfg.enabled ) {
			flags |= kHazeFlagEnabled;
		}
		if ( cfg.enableGroundMistBanks ) {
			flags |= kHazeFlagGroundMist;
		}
		if ( cfg.enableDustMotes ) {
			flags |= kHazeFlagDustMotes;
		}
		if ( cfg.enableBranchalorisCookie ) {
			flags |= kHazeFlagEnableCookies;
		}

		u.camPosNear = simd_make_float4( cameraPosCm.x, cameraPosCm.y, cameraPosCm.z, cfg.hazeNearCm );
		u.camFwdFar = simd_make_float4( fwd.x, fwd.y, fwd.z, cfg.hazeFarCm );
		u.camRightTanX = simd_make_float4( right.x, right.y, right.z, tanX );
		u.camUpTanY = simd_make_float4( up.x, up.y, up.z, tanY );
		u.baseHazeAlbedoDen =
			simd_make_float4( baseHazeAlbedo.x, baseHazeAlbedo.y, baseHazeAlbedo.z, baseHazeDensityPerM );
		u.miePhaseParams = simd_make_float4( mieGForward, mieGBack, mieBackLobeWeight, timeSec );
		u.multiScatterParams = simd_make_float4( multiScatterContribution, multiScatterExtinctionScale,
												 multiScatterAnisotropyScale, float( multiScatterOctaves ) );
		u.dustMoteParams = simd_make_float4( dustMoteDensity, dustMoteSparkleGain, dustMoteCellSizeCm, 0.0f );
		u.windVelocityCmSec =
			simd_make_float4( windVelocityCmSec.x, windVelocityCmSec.y, windVelocityCmSec.z, 0.0f );
		u.countsFlags = simd_make_uint4( fixtureCount, mistBankCount, queryCount, flags );
		u.froxelDimsSteps =
			simd_make_uint4( cfg.froxelWidth, cfg.froxelHeight, cfg.froxelDepth, cfg.hazeRaymarchSteps );
		return u;
	}
};

// ============================================================================
// Ergonomic Builders for ShapedCinemaFixture & GroundMistBank
// ============================================================================
inline ShapedCinemaFixture
makeShapedCinemaFixture( simd_float3 posCm, simd_float3 forwardDir, float peakCandela,
						 CinemaFixtureSpectrum spectrum = kFixtureSpectrumTungsten3200K,
						 float influenceRadiusCm = 0.0f, float emitterRadiusCm = 25.0f,
						 uint64_t channelMask = ~uint64_t( 0u ),
						 const CinematicLightShapingConfig* defaultCfg = nullptr ) noexcept {
	ShapedCinemaFixture f{};
	const simd_float3 F = clsNormalize3( forwardDir );
	const simd_float3 upHint =
		( std::abs( F.z ) < 0.95f ) ? simd_float3{ 0.0f, 0.0f, 1.0f } : simd_float3{ 1.0f, 0.0f, 0.0f };
	const simd_float3 T = clsNormalize3( clsCross3( upHint, F ) );
	const simd_float3 B = clsCross3( F, T );
	const simd_float3 specRgb = cinemaSpectrumToLinearRgb( spectrum );
	const float beamDeg =
		std::clamp( ( defaultCfg != nullptr ) ? defaultCfg->defaultFresnelBeamDeg : 32.0f, 12.0f, 65.0f );
	const float beamRad = beamDeg * kClsDegToRad;
	const float eggDeg =
		( defaultCfg != nullptr ) ? std::clamp( defaultCfg->defaultEggCrateDeg, 5.0f, 85.0f ) : 0.0f;
	const float scrimEv =
		std::clamp( ( defaultCfg != nullptr ) ? defaultCfg->defaultScrimCutEv : -1.0f, -6.0f, 0.0f );

	f.posRadiusCm = simd_make_float4( posCm.x, posCm.y, posCm.z, influenceRadiusCm );
	f.tangentEmitterR = simd_make_float4( T.x, T.y, T.z, emitterRadiusCm );
	f.bitangentBeam = simd_make_float4( B.x, B.y, B.z, beamRad );
	f.forwardCandela = simd_make_float4( F.x, F.y, F.z, peakCandela );
	f.colorIntensity = simd_make_float4( specRgb.x, specRgb.y, specRgb.z, 1.0f );
	f.modParamsA = simd_make_float4( beamRad * 1.45f, eggDeg * kClsDegToRad, scrimEv, 0.0f );
	f.modParamsB = simd_make_float4( 2.8f, 1.0f, 0.90f, 0.0f );
	const uint32_t flags = kFixtureFlagSoftAreaEmitter | kFixtureFlagVolumetricScatter;
	f.meta = simd_make_uint4( uint32_t( spectrum ) | ( flags << 8u ), 0u,
							  uint32_t( channelMask & 0xFFFFFFFFull ), uint32_t( channelMask >> 32u ) );
	return f;
}

inline void fixtureAttachFresnelLens( ShapedCinemaFixture& f, float beamAngleDeg,
									  float fieldToBeamRatio = 1.45f ) noexcept {
	const float beamRad = std::clamp( beamAngleDeg, 12.0f, 65.0f ) * kClsDegToRad;
	f.bitangentBeam.w = beamRad;
	f.modParamsA.x = beamRad * std::clamp( fieldToBeamRatio, 1.1f, 2.2f );
	const uint32_t spec = f.meta.x & 0xFFu;
	const uint32_t flags = ( f.meta.x >> 8u ) | kFixtureFlagFresnelLens;
	f.meta.x = spec | ( flags << 8u );
}

inline void fixtureAttachFresnelLens( ShapedCinemaFixture& f, const CinematicLightShapingConfig& cfg,
									  float fieldToBeamRatio = 1.45f ) noexcept {
	fixtureAttachFresnelLens( f, cfg.defaultFresnelBeamDeg, fieldToBeamRatio );
}

inline void fixtureAttachEggCrateGrid( ShapedCinemaFixture& f, float gridAngleDeg ) noexcept {
	f.modParamsA.y = std::clamp( gridAngleDeg, 5.0f, 85.0f ) * kClsDegToRad;
	const uint32_t spec = f.meta.x & 0xFFu;
	const uint32_t flags = ( f.meta.x >> 8u ) | kFixtureFlagEggCrateGrid | kFixtureFlagSoftAreaEmitter;
	f.meta.x = spec | ( flags << 8u );
}

inline void fixtureAttachEggCrateGrid( ShapedCinemaFixture& f,
									   const CinematicLightShapingConfig& cfg ) noexcept {
	fixtureAttachEggCrateGrid( f, cfg.defaultEggCrateDeg );
}

inline void fixtureAttachScrim( ShapedCinemaFixture& f, CinemaScrimMode mode, float cutEv = -1.0f,
								float axisAngleDeg = 0.0f ) noexcept {
	f.modParamsA.z = std::clamp( cutEv, -6.0f, 0.0f );
	f.modParamsA.w = axisAngleDeg * kClsDegToRad;
	const uint32_t spec = f.meta.x & 0xFFu;
	const uint32_t flags = ( f.meta.x >> 8u ) | kFixtureFlagScrim;
	f.meta.x = spec | ( flags << 8u );
	const uint32_t cookieMode = ( f.meta.y >> 8u ) & 0xFFu;
	f.meta.y = uint32_t( mode ) | ( cookieMode << 8u );
}

inline void fixtureAttachScrim( ShapedCinemaFixture& f, CinemaScrimMode mode,
								const CinematicLightShapingConfig& cfg, float axisAngleDeg = 0.0f ) noexcept {
	fixtureAttachScrim( f, mode, cfg.defaultScrimCutEv, axisAngleDeg );
}

inline void fixtureAttachBranchalorisCookie( ShapedCinemaFixture& f,
											 CinemaCookieMode mode = kCookieBranchalorisCanopy,
											 float scale = 2.6f, float windSpeed = 1.2f, float contrast = 0.92f,
											 float phaseSeed = 0.0f ) noexcept {
	f.modParamsB = simd_make_float4( scale, windSpeed, std::clamp( contrast, 0.05f, 0.96f ), phaseSeed );
	const uint32_t spec = f.meta.x & 0xFFu;
	const uint32_t flags = ( f.meta.x >> 8u ) | kFixtureFlagBranchalorisCookie;
	f.meta.x = spec | ( flags << 8u );
	const uint32_t scrimMode = f.meta.y & 0xFFu;
	f.meta.y = scrimMode | ( uint32_t( mode ) << 8u );
}

inline GroundMistBank
makeGroundMistBank( simd_float3 centerCm, float radiusCm, float baseZCm, float heightFalloffCm,
					float peakDensityPerM, simd_float3 albedo = simd_float3{ 0.90f, 0.94f, 0.98f },
					float noiseScalePerM = 0.25f, float noiseAmp = 0.55f,
					simd_float3 windDriftCmSec = simd_float3{ 18.0f, 6.0f, 0.0f } ) noexcept {
	GroundMistBank b{};
	b.centerRadiusCm = simd_make_float4( centerCm.x, centerCm.y, centerCm.z, radiusCm );
	b.heightDensity = simd_make_float4( baseZCm, heightFalloffCm, peakDensityPerM, noiseScalePerM );
	b.albedoNoiseAmp = simd_make_float4( albedo.x, albedo.y, albedo.z, std::clamp( noiseAmp, 0.0f, 1.0f ) );
	b.windDriftVel = simd_make_float4( windDriftCmSec.x, windDriftCmSec.y, windDriftCmSec.z, 0.0f );
	return b;
}

#ifdef __OBJC__

// ============================================================================
// CinematicLightShapingEngine: Compact GPU Fixtures + Volumetric Mie Haze
// ============================================================================
class CinematicLightShapingEngine {
public:
	CinematicLightShapingEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const CinematicLightShapingConfig& cfg,
					 std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "CinematicLightShapingEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;

		if ( !buildPipeline( @"shapingEvalSurfaceKernel", psoSurface_, errorOut ) ||
			 !buildPipeline( @"shapingHazeInjectFroxelsKernel", psoInject_, errorOut ) ||
			 !buildPipeline( @"shapingHazeAccumulateFroxelsKernel", psoAccum_, errorOut ) ||
			 !buildPipeline( @"shapingEvalHazeRayKernel", psoHazeRay_, errorOut ) ) {
			return false;
		}

		auto makeFroxel3D = [&]() -> id<MTLTexture> {
			MTLTextureDescriptor* d = [MTLTextureDescriptor new];
			d.textureType = MTLTextureType3D;
			d.pixelFormat = MTLPixelFormatRGBA16Float;
			d.width = cfg_.froxelWidth;
			d.height = cfg_.froxelHeight;
			d.depth = cfg_.froxelDepth;
			d.storageMode = MTLStorageModePrivate;
			d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			return [device_ newTextureWithDescriptor:d];
		};

		froxelInjectTex_ = makeFroxel3D();
		froxelAccumTex_ = makeFroxel3D();
		if ( !froxelInjectTex_ || !froxelAccumTex_ ) {
			setError( errorOut, "Failed to allocate CinematicLightShaping 3D froxel textures" );
			return false;
		}

		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		fixtureCap_ = std::max( cfg_.maxShapedFixtures, 1u );
		mistCap_ = std::max( cfg_.maxMistBanks, 1u );
		queryCap_ = std::max( cfg_.maxQueries, 16u );

		fixturesBuf_ =
			[device_ newBufferWithLength:size_t( fixtureCap_ ) * sizeof( ShapedCinemaFixture ) options:shared];
		mistBanksBuf_ =
			[device_ newBufferWithLength:size_t( mistCap_ ) * sizeof( GroundMistBank ) options:shared];
		surfQueryBuf_ =
			[device_ newBufferWithLength:size_t( queryCap_ ) * sizeof( ShapedSurfaceQuery ) options:shared];
		surfResultBuf_ =
			[device_ newBufferWithLength:size_t( queryCap_ ) * sizeof( ShapedSurfaceResult ) options:shared];
		hazeQueryBuf_ =
			[device_ newBufferWithLength:size_t( queryCap_ ) * sizeof( HazeRayQuery ) options:shared];
		hazeResultBuf_ =
			[device_ newBufferWithLength:size_t( queryCap_ ) * sizeof( HazeRayResult ) options:shared];

		if ( !fixturesBuf_ || !mistBanksBuf_ || !surfQueryBuf_ || !surfResultBuf_ || !hazeQueryBuf_ ||
			 !hazeResultBuf_ ) {
			setError( errorOut, "Failed to allocate CinematicLightShaping GPU buffers" );
			return false;
		}

		const size_t froxelBytes =
			size_t( cfg_.froxelWidth ) * size_t( cfg_.froxelHeight ) * size_t( cfg_.froxelDepth ) * 8u * 2u;
		vramBytes_ = froxelBytes + size_t( fixturesBuf_.length ) + size_t( mistBanksBuf_.length );
		return true;
	}

	[[nodiscard]] ShapedCinemaFixture
	makeDefaultFixture( simd_float3 posCm, simd_float3 forwardDir, float peakCandela,
						CinemaFixtureSpectrum spectrum = kFixtureSpectrumTungsten3200K,
						float influenceRadiusCm = 0.0f, float emitterRadiusCm = 25.0f,
						uint64_t channelMask = ~uint64_t( 0u ) ) const noexcept {
		return makeShapedCinemaFixture( posCm, forwardDir, peakCandela, spectrum, influenceRadiusCm,
										emitterRadiusCm, channelMask, &cfg_ );
	}

	uint32_t uploadFixtures( std::span<const ShapedCinemaFixture> fixtures ) noexcept {
		const uint32_t n = static_cast<uint32_t>( fixtures.size() );
		if ( n > fixtureCap_ && device_ != nil ) {
			const uint32_t nextCap = std::max( n, fixtureCap_ * 2u );
			id<MTLBuffer> grown = [device_ newBufferWithLength:size_t( nextCap ) * sizeof( ShapedCinemaFixture )
													   options:MTLResourceStorageModeShared];
			if ( grown != nil ) {
				fixturesBuf_ = grown;
				fixtureCap_ = nextCap;
			}
		}
		const uint32_t uploadN = std::min( n, fixtureCap_ );
		if ( uploadN > 0u && fixturesBuf_ != nil ) {
			auto* dst = static_cast<ShapedCinemaFixture*>( fixturesBuf_.contents );
			std::memcpy( dst, fixtures.data(), uploadN * sizeof( ShapedCinemaFixture ) );
			const float defBeamRad = std::clamp( cfg_.defaultFresnelBeamDeg, 12.0f, 65.0f ) * kClsDegToRad;
			const float defEggRad = std::clamp( cfg_.defaultEggCrateDeg, 5.0f, 85.0f ) * kClsDegToRad;
			const float defScrimEv = std::clamp( cfg_.defaultScrimCutEv, -6.0f, 0.0f );
			for ( uint32_t i = 0u; i < uploadN; ++i ) {
				const uint32_t flags = dst[i].meta.x >> 8u;
				if ( ( flags & kFixtureFlagFresnelLens ) != 0u && dst[i].bitangentBeam.w <= 0.0f ) {
					dst[i].bitangentBeam.w = defBeamRad;
					if ( dst[i].modParamsA.x <= defBeamRad ) {
						dst[i].modParamsA.x = defBeamRad * 1.45f;
					}
				}
				if ( ( flags & kFixtureFlagEggCrateGrid ) != 0u && dst[i].modParamsA.y <= 0.0f ) {
					dst[i].modParamsA.y = defEggRad;
				}
				if ( ( flags & kFixtureFlagScrim ) != 0u && dst[i].modParamsA.z > 0.0f ) {
					dst[i].modParamsA.z = defScrimEv;
				}
			}
		}
		fixtureCount_ = uploadN;
		return uploadN;
	}

	uint32_t uploadMistBanks( std::span<const GroundMistBank> banks ) noexcept {
		const uint32_t n = static_cast<uint32_t>( banks.size() );
		if ( n > mistCap_ && device_ != nil ) {
			const uint32_t nextCap = std::max( n, mistCap_ * 2u );
			id<MTLBuffer> grown = [device_ newBufferWithLength:size_t( nextCap ) * sizeof( GroundMistBank )
													   options:MTLResourceStorageModeShared];
			if ( grown != nil ) {
				mistBanksBuf_ = grown;
				mistCap_ = nextCap;
			}
		}
		const uint32_t uploadN = std::min( n, mistCap_ );
		if ( uploadN > 0u && mistBanksBuf_ != nil ) {
			std::memcpy( mistBanksBuf_.contents, banks.data(), uploadN * sizeof( GroundMistBank ) );
		}
		mistCount_ = uploadN;
		return uploadN;
	}

	void encodeUpdateHazeFroxels( id<MTLCommandBuffer> cmd, const VolumetricCinemaHazeState& state,
								  uint32_t extraFlags = kHazeFlagNone ) {
		if ( cmd == nil || !cfg_.enabled ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"CinematicLightShaping.VolumetricHazeFroxels";

		const CinematicShapingUniforms u = state.toUniforms( cfg_, fixtureCount_, mistCount_, 0u, extraFlags );

		// Pass 1: 3D froxel scattering + mist + dust-mote injection
		[enc setComputePipelineState:psoInject_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:fixturesBuf_ offset:0 atIndex:1];
		[enc setBuffer:mistBanksBuf_ offset:0 atIndex:2];
		[enc setTexture:froxelInjectTex_ atIndex:0];
		[enc dispatchThreads:MTLSizeMake( cfg_.froxelWidth, cfg_.froxelHeight, cfg_.froxelDepth )
			threadsPerThreadgroup:MTLSizeMake( 4u, 4u, 4u )];

		[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

		// Pass 2: Front-to-back analytical Beer-Lambert transmittance + scattering accumulation
		[enc setComputePipelineState:psoAccum_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:froxelInjectTex_ atIndex:0];
		[enc setTexture:froxelAccumTex_ atIndex:1];
		[enc dispatchThreads:MTLSizeMake( cfg_.froxelWidth, cfg_.froxelHeight, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];

		[enc endEncoding];
	}

	// Single-encoder fused pass: updates 3D Volumetric Mie Haze Froxels + evaluates shaped cinema fixtures on
	// surfaces!
	uint32_t encodeUpdateHazeAndEvaluateSurface( id<MTLCommandBuffer> cmd,
												 const VolumetricCinemaHazeState& state,
												 std::span<const ShapedSurfaceQuery> queries,
												 uint32_t extraFlags = kHazeFlagNone ) {
		if ( cmd == nil || !cfg_.enabled ) {
			return 0u;
		}
		const uint32_t req = static_cast<uint32_t>( queries.size() );
		uint32_t n = 0u;
		if ( req > 0u ) {
			ensureQueryCapacity( req );
			n = std::min( req, queryCap_ );
			std::memcpy( surfQueryBuf_.contents, queries.data(), n * sizeof( ShapedSurfaceQuery ) );
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return 0u;
		}
		enc.label = @"CinematicLightShaping.FusedHazeAndSurface";

		const CinematicShapingUniforms u = state.toUniforms( cfg_, fixtureCount_, mistCount_, n, extraFlags );

		// Pass 1: 3D froxel scattering + mist + dust-mote injection
		[enc setComputePipelineState:psoInject_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:fixturesBuf_ offset:0 atIndex:1];
		[enc setBuffer:mistBanksBuf_ offset:0 atIndex:2];
		[enc setTexture:froxelInjectTex_ atIndex:0];
		[enc dispatchThreads:MTLSizeMake( cfg_.froxelWidth, cfg_.froxelHeight, cfg_.froxelDepth )
			threadsPerThreadgroup:MTLSizeMake( 4u, 4u, 4u )];

		// Independent shaped-surface eval runs cleanly in parallel with froxel inject!
		if ( n > 0u ) {
			[enc setComputePipelineState:psoSurface_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:fixturesBuf_ offset:0 atIndex:1];
			[enc setBuffer:surfQueryBuf_ offset:0 atIndex:2];
			[enc setBuffer:surfResultBuf_ offset:0 atIndex:3];
			[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
		}

		[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

		// Pass 2: Front-to-back analytical Beer-Lambert accumulation
		[enc setComputePipelineState:psoAccum_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:froxelInjectTex_ atIndex:0];
		[enc setTexture:froxelAccumTex_ atIndex:1];
		[enc dispatchThreads:MTLSizeMake( cfg_.froxelWidth, cfg_.froxelHeight, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];

		[enc endEncoding];
		return n;
	}

	uint32_t encodeEvaluateSurfaceBatch( id<MTLCommandBuffer> cmd, const VolumetricCinemaHazeState& state,
										 std::span<const ShapedSurfaceQuery> queries,
										 uint32_t extraFlags = kHazeFlagNone ) {
		const uint32_t req = static_cast<uint32_t>( queries.size() );
		if ( req == 0u || cmd == nil ) {
			return 0u;
		}
		ensureQueryCapacity( req );
		const uint32_t n = std::min( req, queryCap_ );
		std::memcpy( surfQueryBuf_.contents, queries.data(), n * sizeof( ShapedSurfaceQuery ) );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return 0u;
		}
		enc.label = @"CinematicLightShaping.EvalShapedSurface";

		const CinematicShapingUniforms u = state.toUniforms( cfg_, fixtureCount_, mistCount_, n, extraFlags );
		[enc setComputePipelineState:psoSurface_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:fixturesBuf_ offset:0 atIndex:1];
		[enc setBuffer:surfQueryBuf_ offset:0 atIndex:2];
		[enc setBuffer:surfResultBuf_ offset:0 atIndex:3];
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
		return n;
	}

	uint32_t encodeEvaluateHazeRays( id<MTLCommandBuffer> cmd, const VolumetricCinemaHazeState& state,
									 std::span<const HazeRayQuery> rays, uint32_t extraFlags = kHazeFlagNone ) {
		const uint32_t req = static_cast<uint32_t>( rays.size() );
		if ( req == 0u || cmd == nil ) {
			return 0u;
		}
		ensureQueryCapacity( req );
		const uint32_t n = std::min( req, queryCap_ );
		std::memcpy( hazeQueryBuf_.contents, rays.data(), n * sizeof( HazeRayQuery ) );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return 0u;
		}
		enc.label = @"CinematicLightShaping.EvalHazeRays";

		const CinematicShapingUniforms u = state.toUniforms( cfg_, fixtureCount_, mistCount_, n, extraFlags );
		[enc setComputePipelineState:psoHazeRay_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:fixturesBuf_ offset:0 atIndex:1];
		[enc setBuffer:mistBanksBuf_ offset:0 atIndex:2];
		[enc setBuffer:hazeQueryBuf_ offset:0 atIndex:3];
		[enc setBuffer:hazeResultBuf_ offset:0 atIndex:4];
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
		return n;
	}

	[[nodiscard]] std::span<const ShapedSurfaceResult> surfaceResults( uint32_t count ) const noexcept {
		const uint32_t n = std::min( count, queryCap_ );
		return std::span<const ShapedSurfaceResult>(
			static_cast<const ShapedSurfaceResult*>( surfResultBuf_.contents ), n );
	}

	[[nodiscard]] std::span<const HazeRayResult> hazeRayResults( uint32_t count ) const noexcept {
		const uint32_t n = std::min( count, queryCap_ );
		return std::span<const HazeRayResult>( static_cast<const HazeRayResult*>( hazeResultBuf_.contents ),
											   n );
	}

	[[nodiscard]] size_t vramBytes() const noexcept { return vramBytes_; }
	[[nodiscard]] uint32_t fixtureCapacity() const noexcept { return fixtureCap_; }
	[[nodiscard]] uint32_t mistBankCapacity() const noexcept { return mistCap_; }
	[[nodiscard]] const CinematicLightShapingConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] id<MTLTexture> froxelAccumTexture() const noexcept { return froxelAccumTex_; }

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

	bool buildPipeline( NSString* fnName, __strong id<MTLComputePipelineState>& outPso,
						std::string* errorOut ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errorOut, "Missing CinematicLightShaping Metal function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to compile CinematicLightShaping compute pipeline", err );
			return false;
		}
		return true;
	}

	void ensureQueryCapacity( uint32_t required ) noexcept {
		if ( required <= queryCap_ || device_ == nil ) {
			return;
		}
		const uint32_t nextCap = std::max( required, queryCap_ * 2u );
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		id<MTLBuffer> sq =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( ShapedSurfaceQuery ) options:shared];
		id<MTLBuffer> sr =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( ShapedSurfaceResult ) options:shared];
		id<MTLBuffer> hq =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( HazeRayQuery ) options:shared];
		id<MTLBuffer> hr =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( HazeRayResult ) options:shared];
		if ( sq != nil && sr != nil && hq != nil && hr != nil ) {
			surfQueryBuf_ = sq;
			surfResultBuf_ = sr;
			hazeQueryBuf_ = hq;
			hazeResultBuf_ = hr;
			queryCap_ = nextCap;
		}
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	CinematicLightShapingConfig cfg_{};

	id<MTLComputePipelineState> psoSurface_ = nil;
	id<MTLComputePipelineState> psoInject_ = nil;
	id<MTLComputePipelineState> psoAccum_ = nil;
	id<MTLComputePipelineState> psoHazeRay_ = nil;

	id<MTLTexture> froxelInjectTex_ = nil;
	id<MTLTexture> froxelAccumTex_ = nil;

	id<MTLBuffer> fixturesBuf_ = nil;
	id<MTLBuffer> mistBanksBuf_ = nil;
	id<MTLBuffer> surfQueryBuf_ = nil;
	id<MTLBuffer> surfResultBuf_ = nil;
	id<MTLBuffer> hazeQueryBuf_ = nil;
	id<MTLBuffer> hazeResultBuf_ = nil;

	uint32_t fixtureCap_ = 0u;
	uint32_t mistCap_ = 0u;
	uint32_t queryCap_ = 0u;
	uint32_t fixtureCount_ = 0u;
	uint32_t mistCount_ = 0u;
	size_t vramBytes_ = 0u;
};

#endif // __OBJC__

} // namespace engine::render::lighting::cinema_frontier
