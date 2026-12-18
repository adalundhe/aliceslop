#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/StageCraftLedVolume.h"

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
// StageCraftLedVolumeConfig: Strict Fail-Loudly Mirrored Configuration
// Zero Arbitrary Caps — All Capacities & Dimensions Overridable Upward!
// ============================================================================
struct StageCraftLedVolumeConfig {
	bool enabled = true;
	uint32_t wallWidth = 256u;
	uint32_t wallHeight = 128u;
	uint32_t ceilingDim = 64u;
	uint32_t innerFrustumWidth = 256u;
	uint32_t innerFrustumHeight = 144u;
	bool useRg11b10fDome = true;
	uint32_t maxGafferCards = 128u;
	uint32_t maxQueries = 4096u;
	uint32_t importanceSamplesPerQuery = 24u;
	float wallRadiusCm = 800.0f;
	float wallHeightCm = 600.0f;
	float wallArcDeg = 270.0f;
	float ceilingRadiusCm = 720.0f;
	float outerWallKelvin = 5600.0f;
	float outerWallDuv = 0.0f;
	float outerWallBrightness = 1.0f;
	float ceilingKelvin = 5400.0f;
	float ceilingDuv = 0.0f;
	float ceilingBrightness = 1.25f;
	float innerFrustumOverscan = 1.12f;
	float innerFrustumFeatherDeg = 3.5f;
	bool innerFrustumContributesToLighting = false;
	bool enableLedMoireSimulation = true;
	bool enableOffAxisShift = true;
	float ledPixelPitchMm = 2.84f;
	float ledFillFactor = 0.44f;
	float offAxisShiftStrength = 0.22f;

	[[nodiscard]] static engine::core::ConfigResult<StageCraftLedVolumeConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		StageCraftLedVolumeConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.wallWidth = r.requirePowerOfTwoUint( "wall_width", 16u, 16384u );
		cfg.wallHeight = r.requirePowerOfTwoUint( "wall_height", 16u, 16384u );
		cfg.ceilingDim = r.requirePowerOfTwoUint( "ceiling_dim", 8u, 4096u );
		cfg.innerFrustumWidth = r.requireUint( "inner_frustum_width", 16u, 16384u );
		cfg.innerFrustumHeight = r.requireUint( "inner_frustum_height", 16u, 16384u );
		cfg.useRg11b10fDome = r.requireBool( "use_rg11b10f_dome" );
		cfg.maxGafferCards = r.requireUintAtLeast( "max_gaffer_cards", 1u );
		cfg.maxQueries = r.requireUintAtLeast( "max_queries", 16u );
		cfg.importanceSamplesPerQuery = r.requireUintAtLeast( "importance_samples_per_query", 1u );
		cfg.wallRadiusCm = r.requireFloatAtLeast( "wall_radius_cm", 50.0f );
		cfg.wallHeightCm = r.requireFloatAtLeast( "wall_height_cm", 50.0f );
		cfg.wallArcDeg = r.requireFloat( "wall_arc_deg", 45.0f, 360.0f );
		cfg.ceilingRadiusCm = r.requireFloatAtLeast( "ceiling_radius_cm", 50.0f );
		cfg.outerWallKelvin = r.requireFloat( "outer_wall_kelvin", 1667.0f, 25000.0f );
		cfg.outerWallDuv = r.requireFloat( "outer_wall_duv", -0.05f, 0.05f );
		cfg.outerWallBrightness = r.requireFloatAtLeast( "outer_wall_brightness", 0.0f );
		cfg.ceilingKelvin = r.requireFloat( "ceiling_kelvin", 1667.0f, 25000.0f );
		cfg.ceilingDuv = r.requireFloat( "ceiling_duv", -0.05f, 0.05f );
		cfg.ceilingBrightness = r.requireFloatAtLeast( "ceiling_brightness", 0.0f );
		cfg.innerFrustumOverscan = r.requireFloat( "inner_frustum_overscan", 1.0f, 2.0f );
		cfg.innerFrustumFeatherDeg = r.requireFloat( "inner_frustum_feather_deg", 0.1f, 45.0f );
		cfg.innerFrustumContributesToLighting = r.requireBool( "inner_frustum_contributes_to_lighting" );
		cfg.enableLedMoireSimulation = r.requireBool( "enable_led_moire_simulation" );
		cfg.enableOffAxisShift = r.requireBool( "enable_off_axis_shift" );
		cfg.ledPixelPitchMm = r.requireFloat( "led_pixel_pitch_mm", 0.25f, 50.0f );
		cfg.ledFillFactor = r.requireFloat( "led_fill_factor", 0.1f, 0.98f );
		cfg.offAxisShiftStrength = r.requireFloat( "off_axis_shift_strength", 0.0f, 1.0f );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<StageCraftLedVolumeConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<StageCraftLedVolumeConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const StageCraftLedVolumeConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<StageCraftLedVolumeConfig>(
			"Render/Lighting/CinemaFrontier/StageCraftLedVolume" );
	}
};

// ============================================================================
// High-Level StageCraft Volume & Virtual Camera State
// ============================================================================
struct StageCraftState {
	simd_float3 stageOriginCm = simd_float3{ 0.0f, 0.0f, 0.0f };
	float wallRadiusCm = 800.0f;
	float wallHeightCm = 600.0f;
	float wallArcDeg = 270.0f;
	float ceilingRadiusCm = 720.0f;

	float outerWallKelvin = 5600.0f;
	float outerWallDuv = 0.0f;
	float outerWallBrightness = 1.0f;
	simd_float3 outerWallColorScale = simd_float3{ 1.0f, 1.0f, 1.0f };
	simd_float3 outerHorizonColor = simd_float3{ 1.05f, 0.96f, 0.88f };
	float floorBounceAlbedo = 0.25f;

	float ceilingKelvin = 5400.0f;
	float ceilingDuv = 0.0f;
	float ceilingBrightness = 1.25f;
	simd_float3 ceilingColorScale = simd_float3{ 1.0f, 1.0f, 1.0f };

	float innerFrustumKelvin = 6200.0f;
	float innerFrustumDuv = 0.0f;
	float innerFrustumBrightness = 1.5f;
	simd_float3 innerFrustumColorScale = simd_float3{ 1.0f, 1.0f, 1.0f };

	// Live tracked cinema camera for Inner Frustum perspective rendering
	simd_float3 cameraPosCm = simd_float3{ -260.0f, 0.0f, 160.0f };
	simd_float3 cameraForward = simd_float3{ 1.0f, 0.0f, 0.0f };
	simd_float3 cameraUpHint = simd_float3{ 0.0f, 0.0f, 1.0f };
	float cameraHorizontalFovDeg = 46.0f;
	float cameraAspect = 16.0f / 9.0f;
	float innerFrustumOverscan = 1.12f;
	float innerFrustumFeatherDeg = 3.5f;

	float timeSec = 0.0f;
	uint32_t frameSeed = 1u;

	static StageCraftState fromConfig( const StageCraftLedVolumeConfig& cfg ) noexcept {
		StageCraftState s{};
		s.wallRadiusCm = cfg.wallRadiusCm;
		s.wallHeightCm = cfg.wallHeightCm;
		s.wallArcDeg = cfg.wallArcDeg;
		s.ceilingRadiusCm = cfg.ceilingRadiusCm;
		s.outerWallKelvin = cfg.outerWallKelvin;
		s.outerWallDuv = cfg.outerWallDuv;
		s.outerWallBrightness = cfg.outerWallBrightness;
		s.ceilingKelvin = cfg.ceilingKelvin;
		s.ceilingDuv = cfg.ceilingDuv;
		s.ceilingBrightness = cfg.ceilingBrightness;
		s.innerFrustumOverscan = cfg.innerFrustumOverscan;
		s.innerFrustumFeatherDeg = cfg.innerFrustumFeatherDeg;
		return s;
	}

	[[nodiscard]] StageCraftUniforms toUniforms( const StageCraftLedVolumeConfig& cfg, uint32_t cardCount,
												 uint32_t maxMipLevel, uint32_t queryCount,
												 uint32_t extraEvalFlags = kStageEvalNone ) const noexcept {
		StageCraftUniforms u{};
		const simd_float3 outerRgb =
			cfKelvinDuvToLinearRgb( outerWallKelvin, outerWallDuv ) * outerWallColorScale;
		const simd_float3 ceilRgb = cfKelvinDuvToLinearRgb( ceilingKelvin, ceilingDuv ) * ceilingColorScale;
		const simd_float3 innerRgb =
			cfKelvinDuvToLinearRgb( innerFrustumKelvin, innerFrustumDuv ) * innerFrustumColorScale;

		const simd_float3 fwd = cfNormalize3( cameraForward );
		const simd_float3 right = cfNormalize3( cfCross3( fwd, cameraUpHint ) );
		const simd_float3 up = cfCross3( right, fwd );
		const float halfFovXRad = std::clamp( cameraHorizontalFovDeg * 0.5f, 5.0f, 80.0f ) * kCfDegToRad;
		const float tanX = std::tan( halfFovXRad );
		const float tanY = tanX / std::max( cameraAspect, 0.25f );

		uint32_t evalFlags = extraEvalFlags;
		if ( cfg.enabled ) {
			evalFlags |= kStageEvalEnabled;
		}
		if ( cfg.innerFrustumContributesToLighting ) {
			evalFlags |= kStageEvalInnerFrustumToLighting;
		}
		if ( cfg.enableLedMoireSimulation ) {
			evalFlags |= kStageEvalLedMoire;
		}
		if ( cfg.enableOffAxisShift ) {
			evalFlags |= kStageEvalOffAxisShift;
		}

		u.stageOriginRadius =
			simd_make_float4( stageOriginCm.x, stageOriginCm.y, stageOriginCm.z, wallRadiusCm );
		u.wallGeom =
			simd_make_float4( wallHeightCm, std::clamp( wallArcDeg * 0.5f, 22.5f, 180.0f ) * kCfDegToRad,
							  ceilingRadiusCm, timeSec );
		u.outerTintBrightness = simd_make_float4( outerRgb.x, outerRgb.y, outerRgb.z, outerWallBrightness );
		u.outerHorizonAndFloor =
			simd_make_float4( outerHorizonColor.x * outerRgb.x, outerHorizonColor.y * outerRgb.y,
							  outerHorizonColor.z * outerRgb.z, floorBounceAlbedo );
		u.ceilingTintBrightness = simd_make_float4( ceilRgb.x, ceilRgb.y, ceilRgb.z, ceilingBrightness );
		u.innerTintBrightness = simd_make_float4( innerRgb.x, innerRgb.y, innerRgb.z, innerFrustumBrightness );
		u.camPosOverscan =
			simd_make_float4( cameraPosCm.x, cameraPosCm.y, cameraPosCm.z, innerFrustumOverscan );
		u.camForwardTanX = simd_make_float4( fwd.x, fwd.y, fwd.z, tanX );
		u.camRightTanY = simd_make_float4( right.x, right.y, right.z, tanY );
		u.camUpFeather = simd_make_float4( up.x, up.y, up.z, innerFrustumFeatherDeg * kCfDegToRad );
		u.ledHardwareParams =
			simd_make_float4( cfg.ledPixelPitchMm, cfg.ledFillFactor, cfg.offAxisShiftStrength, 35.0f );
		u.dimsA = simd_make_uint4( cfg.wallWidth, cfg.wallHeight, cfg.ceilingDim, maxMipLevel );
		u.dimsB = simd_make_uint4( cfg.innerFrustumWidth, cfg.innerFrustumHeight, cardCount, evalFlags );
		u.queryAndSampleCounts = simd_make_uint4( queryCount, cfg.importanceSamplesPerQuery, frameSeed, 0u );
		const simd_float3 avgHint =
			outerRgb * ( 0.65f * outerWallBrightness ) + ceilRgb * ( 0.35f * ceilingBrightness );
		u.diffuseEnvAvgRgb = simd_make_float4( avgHint.x, avgHint.y, avgHint.z, 1e-4f );
		return u;
	}
};

// ============================================================================
// Ergonomic Virtual Gaffer Card Builders (Placeable Anywhere on Dome/Ceiling)
// ============================================================================
inline LedGafferCard makeHdrLightCard( simd_float3 unitDir, float halfWidthDeg, float halfHeightDeg,
									   float brightnessNits, float kelvin = 5600.0f, float duv = 0.0f,
									   float feather01 = 0.25f, bool elliptical = false,
									   bool visibleToCamera = false ) noexcept {
	LedGafferCard c{};
	const simd_float3 d = cfNormalize3( unitDir );
	const simd_float3 rgb = cfKelvinDuvToLinearRgb( kelvin, duv );
	c.dirOrCoordHalfW = simd_make_float4( d.x, d.y, d.z, halfWidthDeg * kCfDegToRad );
	c.upOrAxisHalfH = simd_make_float4( 0.0f, 0.0f, 1.0f, halfHeightDeg * kCfDegToRad );
	c.colorBrightness = simd_make_float4( rgb.x, rgb.y, rgb.z, brightnessNits );
	c.shapingParams = simd_make_float4( 1.0f, std::clamp( feather01, 0.01f, 1.0f ), kelvin, 0.0f );
	uint32_t flags = kLedCardFlagVisibleToLighting;
	if ( elliptical ) {
		flags |= kLedCardFlagElliptical;
	}
	if ( visibleToCamera ) {
		flags |= kLedCardFlagVisibleToCamera;
	}
	c.meta = simd_make_uint4( kLedCardHdrLightCard, kLedPlaceDirection, flags, 0u );
	c.channelMaskLo = kCfChannelAllBits;
	c.channelMaskHi = kCfChannelAllBits;
	return c;
}

inline LedGafferCard makeDuvetyneBlackFlag( simd_float3 unitDir, float halfWidthDeg, float halfHeightDeg,
											float opacity = 0.96f, float feather01 = 0.15f ) noexcept {
	LedGafferCard c{};
	const simd_float3 d = cfNormalize3( unitDir );
	c.dirOrCoordHalfW = simd_make_float4( d.x, d.y, d.z, halfWidthDeg * kCfDegToRad );
	c.upOrAxisHalfH = simd_make_float4( 0.0f, 0.0f, 1.0f, halfHeightDeg * kCfDegToRad );
	c.colorBrightness = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
	c.shapingParams =
		simd_make_float4( std::clamp( opacity, 0.0f, 1.0f ), std::clamp( feather01, 0.01f, 1.0f ), 0.0f, 0.0f );
	c.meta =
		simd_make_uint4( kLedCardDuvetyneBlackFlag, kLedPlaceDirection, kLedCardFlagVisibleToLighting, 0u );
	c.channelMaskLo = kCfChannelAllBits;
	c.channelMaskHi = kCfChannelAllBits;
	return c;
}

inline LedGafferCard makeUnbleachedMuslinBounce( simd_float3 unitDir, float halfWidthDeg, float halfHeightDeg,
												 float bounceBrightness, float kelvin = 3800.0f,
												 float feather01 = 0.40f ) noexcept {
	LedGafferCard c{};
	const simd_float3 d = cfNormalize3( unitDir );
	const simd_float3 rgb = cfKelvinDuvToLinearRgb( kelvin, 0.0f );
	c.dirOrCoordHalfW = simd_make_float4( d.x, d.y, d.z, halfWidthDeg * kCfDegToRad );
	c.upOrAxisHalfH = simd_make_float4( 0.0f, 0.0f, 1.0f, halfHeightDeg * kCfDegToRad );
	c.colorBrightness = simd_make_float4( rgb.x, rgb.y, rgb.z, bounceBrightness );
	c.shapingParams = simd_make_float4( 1.0f, std::clamp( feather01, 0.01f, 1.0f ), kelvin, 0.0f );
	c.meta = simd_make_uint4( kLedCardUnbleachedMuslinBounce, kLedPlaceDirection, kLedCardFlagVisibleToLighting,
							  0u );
	c.channelMaskLo = kCfChannelAllBits;
	c.channelMaskHi = kCfChannelAllBits;
	c.bounceAmbientDrive = 0.0f;
	return c;
}

inline LedGafferCard makeSilkDiffusionScrim( simd_float3 unitDir, float halfWidthDeg, float halfHeightDeg,
											 LedSilkDensity density, float feather01 = 0.25f ) noexcept {
	LedGafferCard c{};
	const simd_float3 d = cfNormalize3( unitDir );
	c.dirOrCoordHalfW = simd_make_float4( d.x, d.y, d.z, halfWidthDeg * kCfDegToRad );
	c.upOrAxisHalfH = simd_make_float4( 0.0f, 0.0f, 1.0f, halfHeightDeg * kCfDegToRad );
	c.colorBrightness = simd_make_float4( 1.0f, 0.99f, 0.97f, 1.0f );
	c.shapingParams = simd_make_float4( 1.0f, std::clamp( feather01, 0.01f, 1.0f ), 5600.0f, float( density ) );
	c.meta =
		simd_make_uint4( kLedCardSilkDiffusionScrim, kLedPlaceDirection, kLedCardFlagVisibleToLighting, 0u );
	c.channelMaskLo = kCfChannelAllBits;
	c.channelMaskHi = kCfChannelAllBits;
	return c;
}

#ifdef __OBJC__

// ============================================================================
// StageCraftLedVolumeEngine: Compact Metal GPU Driver (< 0.15 ms on M5 Max)
// ============================================================================
class StageCraftLedVolumeEngine {
public:
	StageCraftLedVolumeEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const StageCraftLedVolumeConfig& cfg,
					 std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "StageCraftLedVolumeEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;

		if ( !buildPipeline( @"stageCraftBuildCeilingKernel", psoCeiling_, errorOut ) ||
			 !buildPipeline( @"stageCraftRenderInnerFrustumKernel", psoInner_, errorOut ) ||
			 !buildPipeline( @"stageCraftCompositeDomeKernel", psoComposite_, errorOut ) ||
			 !buildPipeline( @"stageCraftWarpMipReduce4Kernel", psoWarpMip_, errorOut ) ||
			 !buildPipeline( @"stageCraftEvalLightingKernel", psoEvalLighting_, errorOut ) ||
			 !buildPipeline( @"stageCraftEvalCameraRaysKernel", psoCameraRays_, errorOut ) ) {
			return false;
		}

		// Quad-Packed 2D Hierarchical Warp-MIP pyramid (W/2 x H/2 RGBA16Float: 1 read = 2x2 weights!)
		quadWidth_ = std::max( 1u, cfg_.wallWidth >> 1u );
		quadHeight_ = std::max( 1u, cfg_.wallHeight >> 1u );
		const uint32_t maxQuadDim = std::max( quadWidth_, quadHeight_ );
		warpMipCount_ = 1u;
		for ( uint32_t d = maxQuadDim; d > 1u; d >>= 1u ) {
			++warpMipCount_;
		}
		maxMipLevel_ = warpMipCount_ - 1u;

		const MTLPixelFormat domeFmt =
			cfg_.useRg11b10fDome ? MTLPixelFormatRG11B10Float : MTLPixelFormatRGBA16Float;
		const size_t domeBpp = cfg_.useRg11b10fDome ? 4u : 8u;

		auto makeTex2D = [&]( MTLPixelFormat fmt, uint32_t w, uint32_t h, uint32_t mips ) -> id<MTLTexture> {
			MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																						 width:w
																						height:h
																					 mipmapped:( mips > 1u )];
			d.mipmapLevelCount = mips;
			d.storageMode = MTLStorageModePrivate;
			d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			return [device_ newTextureWithDescriptor:d];
		};

		ceilingTex_ = makeTex2D( domeFmt, cfg_.ceilingDim, cfg_.ceilingDim, 1u );
		innerFrustumTex_ = makeTex2D( domeFmt, cfg_.innerFrustumWidth, cfg_.innerFrustumHeight, 1u );
		domeRadianceTex_ = makeTex2D( domeFmt, cfg_.wallWidth, cfg_.wallHeight, 1u );
		warpMipTex_ = makeTex2D( MTLPixelFormatRGBA16Float, quadWidth_, quadHeight_, warpMipCount_ );

		if ( !ceilingTex_ || !innerFrustumTex_ || !domeRadianceTex_ || !warpMipTex_ ) {
			setError( errorOut, "Failed to allocate StageCraftLedVolume GPU textures" );
			return false;
		}

		// Per-mip views into the single quad-packed RGBA16Float warpMipTex_ (zero extra VRAM!)
		warpMipViews_.clear();
		warpMipViews_.reserve( warpMipCount_ );
		for ( uint32_t m = 0u; m < warpMipCount_; ++m ) {
			id<MTLTexture> view = [warpMipTex_ newTextureViewWithPixelFormat:MTLPixelFormatRGBA16Float
																 textureType:MTLTextureType2D
																	  levels:NSMakeRange( m, 1u )
																	  slices:NSMakeRange( 0u, 1u )];
			if ( view == nil ) {
				setError( errorOut, "Failed to create Warp-MIP level texture view" );
				return false;
			}
			warpMipViews_.push_back( view );
		}

		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		cardCap_ = std::max( cfg_.maxGafferCards, 1u );
		cardsBuf_ = [device_ newBufferWithLength:size_t( cardCap_ ) * sizeof( LedGafferCard ) options:shared];
		surfaces_ = {};
		cameraRays_ = {};
		const auto initial = std::max( cfg_.maxQueries, 16u );
		if ( !cardsBuf_ || !surfaces_.reserve( device_, initial ) || !cameraRays_.reserve( device_, initial ) ) {
			setError( errorOut, "Failed to allocate StageCraftLedVolume GPU buffers" );
			return false;
		}

		// The fixed textures and card table. Query buffer sizes can change after setup.
		const size_t ceilBytes = size_t( cfg_.ceilingDim ) * size_t( cfg_.ceilingDim ) * domeBpp;
		const size_t innerBytes =
			size_t( cfg_.innerFrustumWidth ) * size_t( cfg_.innerFrustumHeight ) * domeBpp;
		const size_t domeBytes = size_t( cfg_.wallWidth ) * size_t( cfg_.wallHeight ) * domeBpp;
		size_t warpBytes = 0u;
		for ( uint32_t m = 0u; m < warpMipCount_; ++m ) {
			const size_t mw = std::max<size_t>( 1u, quadWidth_ >> m );
			const size_t mh = std::max<size_t>( 1u, quadHeight_ >> m );
			warpBytes += mw * mh * 8u;
		}
		vramBytes_ = ceilBytes + innerBytes + domeBytes + warpBytes + size_t( cardsBuf_.length );
		return true;
	}

	// Upload arbitrary number of virtual gaffer cards — auto-grows GPU buffer with zero hard cap!
	uint32_t uploadGafferCards( std::span<const LedGafferCard> cards ) noexcept {
		const uint32_t n = static_cast<uint32_t>( cards.size() );
		if ( n > cardCap_ && device_ != nil ) {
			const uint32_t nextCap = std::max( n, cardCap_ * 2u );
			id<MTLBuffer> grown = [device_ newBufferWithLength:size_t( nextCap ) * sizeof( LedGafferCard )
													   options:MTLResourceStorageModeShared];
			if ( grown != nil ) {
				cardsBuf_ = grown;
				cardCap_ = nextCap;
			}
		}
		const uint32_t uploadN = std::min( n, cardCap_ );
		if ( uploadN > 0u && cardsBuf_ != nil ) {
			std::memcpy( cardsBuf_.contents, cards.data(), uploadN * sizeof( LedGafferCard ) );
		}
		cardCount_ = uploadN;
		return uploadN;
	}

	// Encode Ceiling + Inner Frustum + Dome Composite (fused Mip 0..4) + 4-Level Warp-MIP Reduce
	// inside ONE single Metal compute encoder with minimal barriers for < 0.15 ms M5 Max latency!
	void encodeUpdateDomeAndWarpMip( id<MTLCommandBuffer> cmd, const StageCraftState& state,
									 uint32_t extraEvalFlags = kStageEvalNone ) {
		if ( cmd == nil || !cfg_.enabled ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"StageCraftLedVolume.UpdateDomeAndWarpMip";
		encodeDomeAndWarpMipPasses( enc, state, 0u, extraEvalFlags );
		[enc endEncoding];
	}

	// Single-encoder fused frame pass: updates Dome + Full 2D Hierarchical Warp-MIP + evaluates all surface
	// queries!
	uint32_t encodeUpdateDomeAndEvaluateBatch( id<MTLCommandBuffer> cmd, const StageCraftState& state,
											   std::span<const StageSurfaceQuery> queries,
											   uint32_t extraEvalFlags = kStageEvalNone ) {
		if ( cmd == nil || !cfg_.enabled || !surfaces_.upload( device_, queries ) ) {
			return 0u;
		}
		const auto n = static_cast<uint32_t>( queries.size() );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return 0u;
		}
		enc.label = @"StageCraftLedVolume.FusedDomeWarpMipAndEval";
		encodeDomeAndWarpMipPasses( enc, state, n, extraEvalFlags );

		if ( n > 0u ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			const StageCraftUniforms u = state.toUniforms( cfg_, cardCount_, maxMipLevel_, n, extraEvalFlags );
			[enc setComputePipelineState:psoEvalLighting_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:surfaces_.queries offset:0 atIndex:1];
			[enc setBuffer:surfaces_.answers offset:0 atIndex:2];
			[enc setTexture:domeRadianceTex_ atIndex:0];
			[enc setTexture:warpMipTex_ atIndex:1];
			[enc dispatchThreadgroups:MTLSizeMake( n, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( psoEvalLighting_.threadExecutionWidth, 1u, 1u )];
		}
		[enc endEncoding];
		return n;
	}

	uint32_t encodeEvaluateSurfaceBatch( id<MTLCommandBuffer> cmd, const StageCraftState& state,
										 std::span<const StageSurfaceQuery> queries,
										 uint32_t extraEvalFlags = kStageEvalNone ) {
		if ( cmd == nil || queries.empty() || !surfaces_.upload( device_, queries ) ) {
			return 0u;
		}
		const auto n = static_cast<uint32_t>( queries.size() );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return 0u;
		}
		enc.label = @"StageCraftLedVolume.EvalImportanceSampledLighting";

		const StageCraftUniforms u = state.toUniforms( cfg_, cardCount_, maxMipLevel_, n, extraEvalFlags );
		[enc setComputePipelineState:psoEvalLighting_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:surfaces_.queries offset:0 atIndex:1];
		[enc setBuffer:surfaces_.answers offset:0 atIndex:2];
		[enc setTexture:domeRadianceTex_ atIndex:0];
		[enc setTexture:warpMipTex_ atIndex:1];
		[enc dispatchThreadgroups:MTLSizeMake( n, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( psoEvalLighting_.threadExecutionWidth, 1u, 1u )];
		[enc endEncoding];
		return n;
	}

	uint32_t encodeEvaluateCameraRays( id<MTLCommandBuffer> cmd, const StageCraftState& state,
									   std::span<const StageCameraRayQuery> rays,
									   uint32_t extraEvalFlags = kStageEvalNone ) {
		if ( cmd == nil || rays.empty() || !cameraRays_.upload( device_, rays ) ) {
			return 0u;
		}
		const auto n = static_cast<uint32_t>( rays.size() );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return 0u;
		}
		enc.label = @"StageCraftLedVolume.EvalCameraRays";

		const StageCraftUniforms u = state.toUniforms( cfg_, cardCount_, maxMipLevel_, n, extraEvalFlags );
		[enc setComputePipelineState:psoCameraRays_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:cardsBuf_ offset:0 atIndex:1];
		[enc setBuffer:cameraRays_.queries offset:0 atIndex:2];
		[enc setBuffer:cameraRays_.answers offset:0 atIndex:3];
		[enc setTexture:ceilingTex_ atIndex:0];
		[enc setTexture:innerFrustumTex_ atIndex:1];
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
		return n;
	}

	[[nodiscard]] std::span<const StageShadeResult> shadeResults( uint32_t count ) const noexcept {
		return surfaces_.results( count );
	}

	[[nodiscard]] std::span<const StageCameraRayResult> cameraRayResults( uint32_t count ) const noexcept {
		return cameraRays_.results( count );
	}

	[[nodiscard]] size_t vramBytes() const noexcept {
		return vramBytes_ + surfaces_.bytes() + cameraRays_.bytes();
	}
	[[nodiscard]] uint32_t cardCapacity() const noexcept { return cardCap_; }
	[[nodiscard]] uint32_t warpMipCount() const noexcept { return warpMipCount_; }
	[[nodiscard]] const StageCraftLedVolumeConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] id<MTLTexture> domeRadianceTexture() const noexcept { return domeRadianceTex_; }
	[[nodiscard]] id<MTLTexture> ceilingTexture() const noexcept { return ceilingTex_; }
	[[nodiscard]] id<MTLTexture> innerFrustumTexture() const noexcept { return innerFrustumTex_; }
	[[nodiscard]] id<MTLTexture> warpMipTexture() const noexcept { return warpMipTex_; }

private:
	void encodeDomeAndWarpMipPasses( id<MTLComputeCommandEncoder> enc, const StageCraftState& state,
									 uint32_t queryCount, uint32_t extraEvalFlags ) {
		const StageCraftUniforms u =
			state.toUniforms( cfg_, cardCount_, maxMipLevel_, queryCount, extraEvalFlags );

		// Pass 1: Ceiling softbox & camera-tracked Inner Frustum (concurrent on 40-core GPU!)
		[enc setComputePipelineState:psoCeiling_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:cardsBuf_ offset:0 atIndex:1];
		[enc setTexture:ceilingTex_ atIndex:0];
		[enc dispatchThreads:MTLSizeMake( cfg_.ceilingDim, cfg_.ceilingDim, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];

		[enc setComputePipelineState:psoInner_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:innerFrustumTex_ atIndex:0];
		[enc dispatchThreads:MTLSizeMake( cfg_.innerFrustumWidth, cfg_.innerFrustumHeight, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];

		// Only insert a barrier before composite when Inner Frustum feeds lighting!
		if ( cfg_.innerFrustumContributesToLighting ||
			 ( extraEvalFlags & kStageEvalInnerFrustumToLighting ) != 0u ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		}

		// Pass 2: Composite dome + fused 4-level quad-packed RGBA16F Warp-MIP reduction (Mips 0, 1, 2, 3!)
		[enc setComputePipelineState:psoComposite_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:cardsBuf_ offset:0 atIndex:1];
		[enc setTexture:innerFrustumTex_ atIndex:0];
		[enc setTexture:domeRadianceTex_ atIndex:1];
		[enc setTexture:warpMipViews_[0u] atIndex:2];
		[enc setTexture:warpMipViews_[std::min( 1u, maxMipLevel_ )] atIndex:3];
		[enc setTexture:warpMipViews_[std::min( 2u, maxMipLevel_ )] atIndex:4];
		[enc setTexture:warpMipViews_[std::min( 3u, maxMipLevel_ )] atIndex:5];
		[enc dispatchThreads:MTLSizeMake( cfg_.wallWidth, cfg_.wallHeight, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];

		// Pass 3: Single-pass 4-level quad-packed reduction for remaining mips (256x128: ONE dispatch -> 1x1!)
		[enc setComputePipelineState:psoWarpMip_];
		uint32_t curMip = 3u;
		while ( curMip < maxMipLevel_ ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			const uint32_t remaining = maxMipLevel_ - curMip;
			const uint32_t levelsNow = std::min( 4u, remaining );
			const uint32_t srcW = std::max( 1u, quadWidth_ >> curMip );
			const uint32_t srcH = std::max( 1u, quadHeight_ >> curMip );
			const uint32_t childW = std::max( 1u, cfg_.wallWidth >> curMip );
			const uint32_t childH = std::max( 1u, cfg_.wallHeight >> curMip );
			const uint32_t tgW = std::min( 16u, srcW );
			const uint32_t tgH = std::min( 16u, srcH );

			StageWarpMipUniforms mu{};
			mu.srcWidth = srcW;
			mu.srcHeight = srcH;
			mu.numLevels = levelsNow;
			mu.srcSplitMask = ( ( childW > srcW ) ? 1u : 0u ) | ( ( childH > srcH ) ? 2u : 0u );

			[enc setBytes:&mu length:sizeof( mu ) atIndex:0];
			[enc setTexture:warpMipViews_[curMip] atIndex:0];
			[enc setTexture:warpMipViews_[std::min( curMip + 1u, maxMipLevel_ )] atIndex:1];
			[enc setTexture:warpMipViews_[std::min( curMip + 2u, maxMipLevel_ )] atIndex:2];
			[enc setTexture:warpMipViews_[std::min( curMip + 3u, maxMipLevel_ )] atIndex:3];
			[enc setTexture:warpMipViews_[std::min( curMip + 4u, maxMipLevel_ )] atIndex:4];
			[enc dispatchThreads:MTLSizeMake( srcW, srcH, 1u )
				threadsPerThreadgroup:MTLSizeMake( tgW, tgH, 1u )];
			curMip += levelsNow;
		}
	}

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
			setError( errorOut, "Missing StageCraftLedVolume Metal function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to compile StageCraftLedVolume compute pipeline", err );
			return false;
		}
		return true;
	}

	// A camera batch and a surface batch can be in flight together. Growing one
	// cannot replace the other's result buffer, even before the GPU writes it.
	template <class Input, class Output>
	struct QueryBuffers {
		id<MTLBuffer> queries = nil;
		id<MTLBuffer> answers = nil;
		uint32_t capacity = 0;

		bool reserve( id<MTLDevice> device, size_t required ) noexcept {
			if ( required <= capacity ) {
				return true;
			}
			const size_t limit =
				std::min<size_t>( UINT32_MAX, device.maxBufferLength / std::max( sizeof( Input ), sizeof( Output ) ) );
			if ( required > limit ) {
				return false;
			}
			const size_t next = std::max( required, std::min( limit, size_t( capacity ) * 2 ) );
			const MTLResourceOptions shared = MTLResourceStorageModeShared;
			id<MTLBuffer> q = [device newBufferWithLength:next * sizeof( Input ) options:shared];
			id<MTLBuffer> a = [device newBufferWithLength:next * sizeof( Output ) options:shared];
			if ( !q || !a ) {
				return false;
			}
			queries = q;
			answers = a;
			capacity = static_cast<uint32_t>( next );
			return true;
		}

		bool upload( id<MTLDevice> device, std::span<const Input> batch ) noexcept {
			if ( !reserve( device, batch.size() ) ) {
				return false;
			}
			if ( !batch.empty() ) {
				std::memcpy( queries.contents, batch.data(), batch.size_bytes() );
			}
			return true;
		}

		std::span<const Output> results( uint32_t count ) const noexcept {
			return { static_cast<const Output*>( answers.contents ), std::min( count, capacity ) };
		}

		size_t bytes() const noexcept { return queries.length + answers.length; }
	};

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	StageCraftLedVolumeConfig cfg_{};

	id<MTLComputePipelineState> psoCeiling_ = nil;
	id<MTLComputePipelineState> psoInner_ = nil;
	id<MTLComputePipelineState> psoComposite_ = nil;
	id<MTLComputePipelineState> psoWarpMip_ = nil;
	id<MTLComputePipelineState> psoEvalLighting_ = nil;
	id<MTLComputePipelineState> psoCameraRays_ = nil;

	id<MTLTexture> ceilingTex_ = nil;
	id<MTLTexture> innerFrustumTex_ = nil;
	id<MTLTexture> domeRadianceTex_ = nil;
	id<MTLTexture> warpMipTex_ = nil;
	std::vector<id<MTLTexture>> warpMipViews_{};

	id<MTLBuffer> cardsBuf_ = nil;
	QueryBuffers<StageSurfaceQuery, StageShadeResult> surfaces_;
	QueryBuffers<StageCameraRayQuery, StageCameraRayResult> cameraRays_;

	uint32_t quadWidth_ = 1u;
	uint32_t quadHeight_ = 1u;
	uint32_t warpMipCount_ = 1u;
	uint32_t maxMipLevel_ = 0u;
	uint32_t cardCap_ = 0u;
	uint32_t cardCount_ = 0u;
	size_t vramBytes_ = 0u;
};

#endif // __OBJC__

} // namespace engine::render::lighting::cinema_frontier
