#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/SpectralCaustics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

namespace spectral_caustics_detail {

[[nodiscard]] inline simd_float3
safeNormalize3( simd_float3 v, simd_float3 fallback = simd_make_float3( 0.0f, 0.0f, -1.0f ) ) noexcept {
	const float lenSq = simd_length_squared( v );
	if ( !std::isfinite( lenSq ) || lenSq <= 1e-12f ) {
		return fallback;
	}
	return v / std::sqrt( lenSq );
}

} // namespace spectral_caustics_detail

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::lighting {

// ============================================================================
// SpectralCausticsConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct SpectralCausticsConfig {
	uint32_t heightfieldDim = 256u;
	uint32_t photonGridDim = 256u;
	uint32_t receiverWidth = 512u;
	uint32_t receiverHeight = 512u;
	float surfaceSpanCm = 400.0f;
	float receiverSpanCm = 400.0f;
	float surfaceHeightCm = 100.0f;
	float receiverHeightCm = 0.0f;
	OpticalMediumId opticalMedium = kOpticalMediumFlintGlass;
	SpectralColorSpace colorSpace = kSpectralColorSpaceLinearSrgb;
	bool enableFresnelTransmission = true;
	bool enableChromaticDispersion = true;
	float fixedPointScale = 4096.0f;

	[[nodiscard]] static engine::core::ConfigResult<SpectralCausticsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		SpectralCausticsConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.heightfieldDim = r.requireUint( "heightfield_dim", 16u, 1024u );
		cfg.photonGridDim = r.requireUint( "photon_grid_dim", 16u, 1024u );
		cfg.receiverWidth = r.requireUint( "receiver_width", 32u, 2048u );
		cfg.receiverHeight = r.requireUint( "receiver_height", 32u, 2048u );
		cfg.surfaceSpanCm = r.requireFloat( "surface_span_cm", 10.0f, 100000.0f );
		cfg.receiverSpanCm = r.requireFloat( "receiver_span_cm", 10.0f, 100000.0f );
		cfg.surfaceHeightCm = r.requireFloat( "surface_height_cm", -10000.0f, 10000.0f );
		cfg.receiverHeightCm = r.requireFloat( "receiver_height_cm", -10000.0f, 10000.0f );

		const std::string medStr = r.requireString( "optical_medium" );
		if ( medStr == "water" ) {
			cfg.opticalMedium = kOpticalMediumWater;
		} else if ( medStr == "crown_glass" ) {
			cfg.opticalMedium = kOpticalMediumCrownGlass;
		} else if ( medStr == "flint_glass" ) {
			cfg.opticalMedium = kOpticalMediumFlintGlass;
		} else if ( medStr == "diamond" ) {
			cfg.opticalMedium = kOpticalMediumDiamond;
		} else if ( r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "optical_medium",
					"expected one of: water, crown_glass, flint_glass, diamond" );
		}

		const std::string csStr = r.requireString( "color_space" );
		if ( csStr == "linear_srgb" ) {
			cfg.colorSpace = kSpectralColorSpaceLinearSrgb;
		} else if ( csStr == "acescg" ) {
			cfg.colorSpace = kSpectralColorSpaceAcesCg;
		} else if ( csStr == "xyz" ) {
			cfg.colorSpace = kSpectralColorSpaceXyz;
		} else if ( r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "color_space",
					"expected one of: linear_srgb, acescg, xyz" );
		}

		cfg.enableFresnelTransmission = r.requireBool( "enable_fresnel_transmission" );
		cfg.enableChromaticDispersion = r.requireBool( "enable_chromatic_dispersion" );
		cfg.fixedPointScale = r.requireFloat( "fixed_point_scale", 1024.0f, 1048576.0f );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<SpectralCausticsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<SpectralCausticsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SpectralCausticsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SpectralCausticsConfig>( "Render/Lighting/SpectralCaustics" );
	}
};

// ============================================================================
// Physical Thin-Film Material Presets (Oil Slick, Soap, Chitin, Silk, Tempered Steel)
// ============================================================================
struct ThinFilmPreset {
	float n1Ambient = 1.0f;
	float n2Film = 1.48f;
	float n3Base = 1.333f;
	float k3Base = 0.0f;
	float defaultThicknessNm = 400.0f;
};

inline ThinFilmPreset makeOilOnWetPavementPreset( float thicknessNm = 400.0f ) noexcept {
	return ThinFilmPreset{ 1.0f, 1.48f, 1.333f, 0.0f, thicknessNm };
}
inline ThinFilmPreset makeSoapFilmPreset( float thicknessNm = 350.0f ) noexcept {
	return ThinFilmPreset{ 1.0f, 1.333f, 1.0f, 0.0f, thicknessNm };
}
inline ThinFilmPreset makeBeetleChitinPreset( float thicknessNm = 380.0f ) noexcept {
	return ThinFilmPreset{ 1.0f, 1.56f, 1.38f, 0.0f, thicknessNm };
}
inline ThinFilmPreset makeWetSilkBrocadePreset( float thicknessNm = 280.0f ) noexcept {
	return ThinFilmPreset{ 1.0f, 1.54f, 1.333f, 0.0f, thicknessNm };
}
inline ThinFilmPreset makeHeatTemperedSteelPreset( float oxideThicknessNm = 65.0f ) noexcept {
	// Iron oxide Fe2O3/Fe3O4 thin interference film (n=2.40) over steel conductor (n=2.91, k=3.08)
	return ThinFilmPreset{ 1.0f, 2.40f, 2.91f, 3.08f, oxideThicknessNm };
}

inline ThinFilmQuery makeThinFilmQuery( const ThinFilmPreset& p, float cosTheta1,
										SpectralColorSpace cs = kSpectralColorSpaceLinearSrgb,
										bool useBelcourFourier = false ) noexcept {
	ThinFilmQuery q{};
	q.cosThetaFilmMeta = simd_make_float4( cosTheta1, p.defaultThicknessNm, p.n1Ambient, p.n2Film );
	q.baseConductor =
		simd_make_float4( p.n3Base, p.k3Base, static_cast<float>( cs ), useBelcourFourier ? 1.0f : 0.0f );
	return q;
}

namespace spectral_caustics_detail {

[[nodiscard]] inline simd_float3
safeNormalize3( simd_float3 v, simd_float3 fallback = simd_make_float3( 0.0f, 0.0f, -1.0f ) ) noexcept {
	const float lenSq = simd_length_squared( v );
	if ( !std::isfinite( lenSq ) || lenSq <= 1e-12f ) {
		return fallback;
	}
	return v / std::sqrt( lenSq );
}

} // namespace spectral_caustics_detail

#ifdef __OBJC__

// ============================================================================
// SpectralCausticsEngine: Zero-Steady-State-Alloc Metal GPU Driver
// ============================================================================
class SpectralCausticsEngine {
public:
	SpectralCausticsEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const SpectralCausticsConfig& cfg,
					 uint32_t maxThinFilmQueries = 2048u, std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "SpectralCausticsEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;
		maxThinFilmQueries_ = std::max( maxThinFilmQueries, 64u );

		if ( !buildPipeline( @"causticClearAccumKernel", psoClear_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"causticRefractSplatKernel", psoSplat_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"causticResolveToHdrKernel", psoResolve_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"evalThinFilmBatchKernel", psoThinFilm_, errorOut ) ) {
			return false;
		}

		// Dynamic R32Float wave heightfield texture
		MTLTextureDescriptor* hfDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
															   width:cfg_.heightfieldDim
															  height:cfg_.heightfieldDim
														   mipmapped:NO];
		hfDesc.storageMode = MTLStorageModeShared;
		hfDesc.usage = MTLTextureUsageShaderRead;
		heightTex_ = [device_ newTextureWithDescriptor:hfDesc];

		// Compact RGBA16Float HDR spectral caustic output texture
		MTLTextureDescriptor* outDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:cfg_.receiverWidth
															  height:cfg_.receiverHeight
														   mipmapped:NO];
		outDesc.storageMode = MTLStorageModePrivate;
		outDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		causticHdrTex_ = [device_ newTextureWithDescriptor:outDesc];

		// 64-bit split (lo/hi uint32 pair per channel) fixed-point CIE XYZ atomic accumulation buffer
		// (6 * uint32 per receiver texel: overflow-free even at fixed_point_scale = 1,048,576 & HDR flux)
		const size_t accumBytes =
			size_t( cfg_.receiverWidth ) * size_t( cfg_.receiverHeight ) * 6u * sizeof( uint32_t );
		accumXyzBuf_ = [device_ newBufferWithLength:accumBytes options:MTLResourceStorageModePrivate];

		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		thinFilmQueryBuf_ =
			[device_ newBufferWithLength:sizeof( ThinFilmQuery ) * maxThinFilmQueries_ options:shared];
		thinFilmResultBuf_ =
			[device_ newBufferWithLength:sizeof( ThinFilmResult ) * maxThinFilmQueries_ options:shared];

		std::array<engine::physics::thermo::LiquidSpeciesGpu,
				   engine::physics::thermo::kLiquidSpeciesBuiltinCount>
			builtinSpecies{};
		for ( uint32_t i = 0u; i < engine::physics::thermo::kLiquidSpeciesBuiltinCount; ++i ) {
			builtinSpecies[i] = engine::physics::thermo::makeBuiltinLiquidSpecies( i );
		}
		defaultSpeciesBuf_ =
			[device_ newBufferWithBytes:builtinSpecies.data() length:sizeof( builtinSpecies ) options:shared];

		MTLTextureDescriptor* liqDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float
															   width:1u
															  height:1u
														   mipmapped:NO];
		liqDesc.storageMode = MTLStorageModeShared;
		liqDesc.usage = MTLTextureUsageShaderRead;
		fallbackLiquidDepthTex_ = [device_ newTextureWithDescriptor:liqDesc];

		if ( !heightTex_ || !causticHdrTex_ || !accumXyzBuf_ || !thinFilmQueryBuf_ || !thinFilmResultBuf_ ||
			 !defaultSpeciesBuf_ || !fallbackLiquidDepthTex_ ) {
			setError( errorOut, "Failed to allocate SpectralCausticsEngine GPU resources" );
			return false;
		}
		const float zeroF4[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		[fallbackLiquidDepthTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
								   mipmapLevel:0u
									 withBytes:zeroF4
								   bytesPerRow:sizeof( zeroF4 )];

		const size_t hfBytes = size_t( cfg_.heightfieldDim ) * size_t( cfg_.heightfieldDim ) * sizeof( float );
		const size_t outBytes = size_t( cfg_.receiverWidth ) * size_t( cfg_.receiverHeight ) * 8u;
		vramBytes_ = hfBytes + accumBytes + outBytes;
		frameIndex_ = 0u;
		return true;
	}

	// Uploads a heightfieldDim x heightfieldDim float array (units: cm). Zero allocations!
	void uploadHeightfield( std::span<const float> heightsCm ) noexcept {
		const uint32_t d = cfg_.heightfieldDim;
		if ( heightsCm.size() < size_t( d ) * size_t( d ) || heightTex_ == nil ) {
			return;
		}
		[heightTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, d, d )
					  mipmapLevel:0u
						withBytes:heightsCm.data()
					  bytesPerRow:d * sizeof( float )];
	}

	// Encodes clear -> 4-channel hero-wavelength refractive splat -> CIE XYZ->HDR resolve.
	void encodeCaustics( id<MTLCommandBuffer> cmd, simd_float3 lightDirDown = simd_float3{ 0.0f, 0.0f, -1.0f },
						 float incidentIrradiance = 1.0f, bool useAnalyticLens = false,
						 float lensRadiusCm = 120.0f, float lensCurvatureInvCm = 0.008f,
						 float heightScaleCm = 1.0f ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"SpectralCaustics.SplatAndResolve";

		uint32_t flags = kCausticFlagNone;
		if ( cfg_.enableFresnelTransmission ) {
			flags |= kCausticFlagFresnel;
		}
		if ( cfg_.enableChromaticDispersion ) {
			flags |= kCausticFlagDispersion;
		}
		if ( useAnalyticLens ) {
			flags |= kCausticFlagAnalyticLens;
		}

		CausticUniforms u{};
		u.gridDims =
			simd_make_uint4( cfg_.heightfieldDim, cfg_.photonGridDim, cfg_.receiverWidth, cfg_.receiverHeight );
		u.opticalMeta = simd_make_uint4( static_cast<uint32_t>( cfg_.opticalMedium ),
										 static_cast<uint32_t>( cfg_.colorSpace ), flags, frameIndex_ );
		u.surfaceGeometry = simd_make_float4( cfg_.surfaceSpanCm, cfg_.receiverSpanCm, cfg_.surfaceHeightCm,
											  cfg_.receiverHeightCm );
		u.lightDirFlux =
			simd_make_float4( spectral_caustics_detail::safeNormalize3( lightDirDown ), incidentIrradiance );
		u.lensAndScaleMeta =
			simd_make_float4( lensRadiusCm, lensCurvatureInvCm, cfg_.fixedPointScale, heightScaleCm );
		u.liquidSpeciesMeta =
			simd_make_uint4( engine::physics::thermo::kLiquidSpeciesBuiltinCount, 0u, 0u, 0u );
		u.singleSlabParams = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );

		// Pass 1: Clear 64-bit split atomic XYZ accumulation buffer (6 uint32s per receiver texel)
		const uint32_t totalUints = cfg_.receiverWidth * cfg_.receiverHeight * 6u;
		[enc setComputePipelineState:psoClear_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:accumXyzBuf_ offset:0 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( totalUints, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 256u, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 2: 4-Channel Hero-Wavelength Refractive Splatting
		[enc setComputePipelineState:psoSplat_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:heightTex_ atIndex:0];
		[enc setTexture:fallbackLiquidDepthTex_ atIndex:1];
		[enc setBuffer:accumXyzBuf_ offset:0 atIndex:1];
		[enc setBuffer:defaultSpeciesBuf_ offset:0 atIndex:2];
		[enc dispatchThreads:MTLSizeMake( cfg_.photonGridDim, cfg_.photonGridDim, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 3: Resolve CIE XYZ -> Linear HDR RGBA16F texture
		[enc setComputePipelineState:psoResolve_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:accumXyzBuf_ offset:0 atIndex:1];
		[enc setTexture:causticHdrTex_ atIndex:0];
		[enc dispatchThreads:MTLSizeMake( cfg_.receiverWidth, cfg_.receiverHeight, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		[enc endEncoding];

		++frameIndex_;
	}

	// Encodes per-species Cauchy dispersive + Beer-Lambert colored refractive caustics (LiquidSpeciesGpu).
	void encodeLiquidSpeciesCaustics( id<MTLCommandBuffer> cmd, uint32_t speciesId, float liquidSlabDepthCm,
									  simd_float3 lightDirDown = simd_float3{ 0.0f, 0.0f, -1.0f },
									  float incidentIrradiance = 1.0f, bool useAnalyticLens = false,
									  float lensRadiusCm = 120.0f, float lensCurvatureInvCm = 0.008f,
									  float heightScaleCm = 1.0f, float liquidAgeSec = 0.0f,
									  id<MTLBuffer> customSpeciesBuf = nil,
									  id<MTLTexture> customLiquidDepthSpeciesTex = nil,
									  uint32_t customSpeciesCount = 0u ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"SpectralCaustics.LiquidSpeciesSplatAndResolve";

		id<MTLBuffer> speciesBuf = ( customSpeciesBuf != nil ) ? customSpeciesBuf : defaultSpeciesBuf_;
		uint32_t bufCap =
			static_cast<uint32_t>( speciesBuf.length / sizeof( engine::physics::thermo::LiquidSpeciesGpu ) );
		if ( bufCap == 0u ) {
			speciesBuf = defaultSpeciesBuf_;
			bufCap = engine::physics::thermo::kLiquidSpeciesBuiltinCount;
		}
		const uint32_t speciesCount =
			std::max( 1u, ( customSpeciesCount > 0u ) ? std::min( customSpeciesCount, bufCap ) : bufCap );

		const bool useUniformSingleSlab = ( customLiquidDepthSpeciesTex == nil );
		id<MTLTexture> depthSpeciesTex =
			useUniformSingleSlab ? fallbackLiquidDepthTex_ : customLiquidDepthSpeciesTex;

		uint32_t flags = kCausticFlagLiquidSpecies;
		if ( useUniformSingleSlab ) {
			flags |= kCausticFlagUniformSingleSlab;
		}
		if ( cfg_.enableFresnelTransmission ) {
			flags |= kCausticFlagFresnel;
		}
		if ( cfg_.enableChromaticDispersion ) {
			flags |= kCausticFlagDispersion;
		}
		if ( useAnalyticLens ) {
			flags |= kCausticFlagAnalyticLens;
		}

		CausticUniforms u{};
		u.gridDims =
			simd_make_uint4( cfg_.heightfieldDim, cfg_.photonGridDim, cfg_.receiverWidth, cfg_.receiverHeight );
		u.opticalMeta = simd_make_uint4( static_cast<uint32_t>( kOpticalMediumLiquidSpecies ),
										 static_cast<uint32_t>( cfg_.colorSpace ), flags, frameIndex_ );
		u.surfaceGeometry = simd_make_float4( cfg_.surfaceSpanCm, cfg_.receiverSpanCm, cfg_.surfaceHeightCm,
											  cfg_.receiverHeightCm );
		u.lightDirFlux =
			simd_make_float4( spectral_caustics_detail::safeNormalize3( lightDirDown ), incidentIrradiance );
		u.lensAndScaleMeta =
			simd_make_float4( lensRadiusCm, lensCurvatureInvCm, cfg_.fixedPointScale, heightScaleCm );
		u.liquidSpeciesMeta = simd_make_uint4( speciesCount, speciesId, 0u, 0u );
		u.singleSlabParams =
			simd_make_float4( std::max( liquidSlabDepthCm, 0.0f ), std::max( liquidAgeSec, 0.0f ), 0.0f, 0.0f );

		const uint32_t totalUints = cfg_.receiverWidth * cfg_.receiverHeight * 6u;
		[enc setComputePipelineState:psoClear_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:accumXyzBuf_ offset:0 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( totalUints, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 256u, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		[enc setComputePipelineState:psoSplat_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:heightTex_ atIndex:0];
		[enc setTexture:depthSpeciesTex atIndex:1];
		[enc setBuffer:accumXyzBuf_ offset:0 atIndex:1];
		[enc setBuffer:speciesBuf offset:0 atIndex:2];
		[enc dispatchThreads:MTLSizeMake( cfg_.photonGridDim, cfg_.photonGridDim, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		[enc setComputePipelineState:psoResolve_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:accumXyzBuf_ offset:0 atIndex:1];
		[enc setTexture:causticHdrTex_ atIndex:0];
		[enc dispatchThreads:MTLSizeMake( cfg_.receiverWidth, cfg_.receiverHeight, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		[enc endEncoding];

		++frameIndex_;
	}

	bool ensureThinFilmCapacity( uint32_t required ) {
		if ( required <= maxThinFilmQueries_ && thinFilmQueryBuf_ != nil && thinFilmResultBuf_ != nil ) {
			return true;
		}
		if ( device_ == nil ) {
			return false;
		}
		uint32_t nextCap = std::max( maxThinFilmQueries_, 64u );
		while ( nextCap < required ) {
			if ( nextCap > ( UINT32_MAX / 2u ) ) {
				nextCap = required;
				break;
			}
			nextCap *= 2u;
		}
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		id<MTLBuffer> qBuf =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( ThinFilmQuery ) options:shared];
		id<MTLBuffer> rBuf =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( ThinFilmResult ) options:shared];
		if ( qBuf == nil || rBuf == nil ) {
			return false;
		}
		thinFilmQueryBuf_ = qBuf;
		thinFilmResultBuf_ = rBuf;
		maxThinFilmQueries_ = nextCap;
		return true;
	}

	uint32_t encodeThinFilmBatch( id<MTLCommandBuffer> cmd, std::span<const ThinFilmQuery> queries ) {
		if ( queries.empty() ) {
			return 0u;
		}
		const uint32_t n = static_cast<uint32_t>( std::min<size_t>( queries.size(), size_t( UINT32_MAX ) ) );
		if ( !ensureThinFilmCapacity( n ) ) {
			return 0u;
		}
		std::memcpy( thinFilmQueryBuf_.contents, queries.data(), size_t( n ) * sizeof( ThinFilmQuery ) );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return 0u;
		}
		enc.label = @"SpectralCaustics.ThinFilmAiry";
		[enc setComputePipelineState:psoThinFilm_];
		[enc setBuffer:thinFilmQueryBuf_ offset:0 atIndex:0];
		[enc setBuffer:thinFilmResultBuf_ offset:0 atIndex:1];
		[enc setBytes:&n length:sizeof( n ) atIndex:2];
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
		return n;
	}

	std::span<const ThinFilmResult> thinFilmResults( uint32_t count ) const noexcept {
		const uint32_t n = std::min( count, maxThinFilmQueries_ );
		return std::span<const ThinFilmResult>(
			static_cast<const ThinFilmResult*>( thinFilmResultBuf_.contents ), n );
	}

	void setMedium( OpticalMediumId med ) noexcept { cfg_.opticalMedium = med; }
	void setColorSpace( SpectralColorSpace cs ) noexcept { cfg_.colorSpace = cs; }
	void setFlags( bool fresnel, bool dispersion ) noexcept {
		cfg_.enableFresnelTransmission = fresnel;
		cfg_.enableChromaticDispersion = dispersion;
	}

	id<MTLTexture> causticHdrTexture() const noexcept { return causticHdrTex_; }
	id<MTLBuffer> defaultSpeciesBuffer() const noexcept { return defaultSpeciesBuf_; }
	size_t vramBytes() const noexcept { return vramBytes_; }
	const SpectralCausticsConfig& config() const noexcept { return cfg_; }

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
			setError( errorOut, "Missing SpectralCaustics Metal function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to compile SpectralCaustics pipeline", err );
			return false;
		}
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	SpectralCausticsConfig cfg_{};
	id<MTLComputePipelineState> psoClear_ = nil;
	id<MTLComputePipelineState> psoSplat_ = nil;
	id<MTLComputePipelineState> psoResolve_ = nil;
	id<MTLComputePipelineState> psoThinFilm_ = nil;

	id<MTLTexture> heightTex_ = nil;
	id<MTLTexture> causticHdrTex_ = nil;
	id<MTLBuffer> accumXyzBuf_ = nil;
	id<MTLBuffer> thinFilmQueryBuf_ = nil;
	id<MTLBuffer> thinFilmResultBuf_ = nil;
	id<MTLBuffer> defaultSpeciesBuf_ = nil;
	id<MTLTexture> fallbackLiquidDepthTex_ = nil;

	uint32_t maxThinFilmQueries_ = 0u;
	uint32_t frameIndex_ = 0u;
	size_t vramBytes_ = 0u;
};

#endif // __OBJC__

} // namespace engine::render::lighting
