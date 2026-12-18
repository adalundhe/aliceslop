#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/PostProcess/PostProcess.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::post {

struct PostProcessConfig {
	float fogNearCm = 50.0f;
	float fogFarCm = 12000.0f;
	float fogBaseDensity = 0.015f;
	float fogHeightFalloff = 0.08f;
	float fogAnisotropyG = 0.55f;
	simd_float3 fogAlbedo = { 0.85f, 0.90f, 0.96f };
	float fogSunIntensity = 2.5f;
	float fogAmbientIntensity = 0.12f;

	float minLog2Lum = -10.0f;
	float maxLog2Lum = 12.0f;
	float adaptSpeedUp = 3.0f;
	float adaptSpeedDown = 1.5f;
	float keyValue = 0.18f;
	float exposureBiasEV = 0.0f;
	float minEV100 = -6.0f;
	float maxEV100 = 16.0f;
	float lowPercentile = 0.10f;
	float highPercentile = 0.95f;

	uint32_t toneMapperMode = kToneMapperAgX;
	uint32_t colorSpaceMode = kColorSpaceRec709Sdr;
	float edrHeadroom = 1.0f;
	float bloomIntensity = 0.04f;
	float lutStrength = 0.0f;
	float vignetteStrength = 0.0f;
	float dofFocusDistCm = 350.0f;
	float dofApertureFStop = 2.8f;
	float dofFocalLengthMm = 35.0f;
	float dofSensorWidthMm = 36.0f;
	float dofMaxCoCPx = 0.0f;
	float motionBlurScale = 0.0f;
	float chromaticAberration = 0.0f;

	[[nodiscard]] static engine::core::ConfigResult<PostProcessConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		PostProcessConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		r.requireObject( "fog", [&]( engine::core::ConfigReader& f ) {
			cfg.fogNearCm = f.requireFloat( "near_cm", 1.f, 1e5f );
			cfg.fogFarCm = f.requireFloat( "far_cm", 10.f, 1e7f );
			cfg.fogBaseDensity = f.requireFloat( "base_density", 0.f, 1.f );
			cfg.fogHeightFalloff = f.requireFloat( "height_falloff", 0.f, 4.f );
			cfg.fogAnisotropyG = f.requireFloat( "anisotropy_g", -0.99f, 0.99f );
			cfg.fogAlbedo = f.requireVec3As<simd_float3>( "albedo", 0.f, 1.f );
			cfg.fogSunIntensity = f.requireFloat( "sun_intensity", 0.f, 100.f );
			cfg.fogAmbientIntensity = f.requireFloat( "ambient_intensity", 0.f, 16.f );
		} );
		r.requireObject( "exposure", [&]( engine::core::ConfigReader& e ) {
			cfg.minLog2Lum = e.requireFloat( "min_log2_lum", -20.f, 10.f );
			cfg.maxLog2Lum = e.requireFloat( "max_log2_lum", -10.f, 30.f );
			cfg.adaptSpeedUp = e.requireFloat( "adapt_speed_up", 0.01f, 30.f );
			cfg.adaptSpeedDown = e.requireFloat( "adapt_speed_down", 0.01f, 30.f );
			cfg.keyValue = e.requireFloat( "key_value", 0.01f, 2.f );
			cfg.exposureBiasEV = e.requireFloat( "exposure_bias_ev", -10.f, 10.f );
			cfg.minEV100 = e.requireFloat( "min_ev100", -16.f, 20.f );
			cfg.maxEV100 = e.requireFloat( "max_ev100", -16.f, 24.f );
			cfg.lowPercentile = e.requireFloat( "low_percentile", 0.f, 0.99f );
			cfg.highPercentile = e.requireFloat( "high_percentile", 0.01f, 1.f );
		} );
		r.requireObject( "composite", [&]( engine::core::ConfigReader& c ) {
			cfg.toneMapperMode = c.requireUint( "tone_mapper_mode", 0u, 1u );
			cfg.colorSpaceMode = c.requireUint( "color_space_mode", 0u, 2u );
			cfg.edrHeadroom = c.requireFloat( "edr_headroom", 1.f, 16.f );
			cfg.bloomIntensity = c.requireFloat( "bloom_intensity", 0.f, 2.f );
			cfg.lutStrength = c.requireFloat( "lut_strength", 0.f, 1.f );
			cfg.vignetteStrength = c.requireFloat( "vignette_strength", 0.f, 2.f );
			cfg.dofFocusDistCm = c.requireFloat( "dof_focus_dist_cm", 5.f, 1e6f );
			cfg.dofApertureFStop = c.requireFloat( "dof_aperture_fstop", 0.7f, 64.f );
			cfg.dofFocalLengthMm = c.requireFloat( "dof_focal_length_mm", 8.f, 600.f );
			cfg.dofSensorWidthMm = c.requireFloat( "dof_sensor_width_mm", 8.f, 100.f );
			cfg.dofMaxCoCPx = c.requireFloat( "dof_max_coc_px", 0.f, 64.f );
			cfg.motionBlurScale = c.requireFloat( "motion_blur_scale", 0.f, 4.f );
			cfg.chromaticAberration = c.requireFloat( "chromatic_aberration", 0.f, 1.f );
		} );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<PostProcessConfig>( std::move( status ).error() );
		return engine::core::configOk<PostProcessConfig>( cfg );
	}
};

// ============================================================================
// PostProcess Config-Driven & Default Uniform Builders
// ============================================================================
inline FroxelFogUniforms buildFroxelFogUniforms( const PostProcessConfig& cfg, simd_float4x4 viewMat,
												 simd_float4x4 projMat, simd_float3 camPosCm ) noexcept {
	FroxelFogUniforms u{};
	const simd_float4x4 vp = simd_mul( projMat, viewMat );
	u.invViewProj = simd_inverse( vp );
	u.viewMat = viewMat;
	const float nearSafe = std::max( cfg.fogNearCm, 1.0f );
	const float farSafe = std::max( cfg.fogFarCm, nearSafe + 10.0f );
	u.cameraPosNearCm = simd_make_float4( camPosCm, nearSafe );
	u.fogParams = simd_make_float4( farSafe, cfg.fogBaseDensity, cfg.fogHeightFalloff, cfg.fogAnisotropyG );
	u.fogAlbedoHeightBase = simd_make_float4( cfg.fogAlbedo.x, cfg.fogAlbedo.y, cfg.fogAlbedo.z, 0.0f );
	u.sunDirIntensity = simd_make_float4( 0.4f, 0.3f, 0.866f, cfg.fogSunIntensity );
	u.sunColorAmbient = simd_make_float4( 1.0f, 0.95f, 0.88f, cfg.fogAmbientIntensity );
	u.froxelDimsLightCount = simd_make_uint4( kFogFroxelW, kFogFroxelH, kFogFroxelD, 0u );
	u.sliceParams = simd_make_float4( nearSafe, farSafe / nearSafe, 0.0f, 0.0f );
	return u;
}

inline FroxelFogUniforms defaultFroxelFogUniforms( simd_float4x4 viewMat, simd_float4x4 projMat,
												   simd_float3 camPosCm, float fogNearCm = 50.0f,
												   float fogFarCm = 12000.0f, float baseDensity = 0.015f,
												   float anisotropyG = 0.55f ) noexcept {
	PostProcessConfig cfg{};
	cfg.fogNearCm = fogNearCm;
	cfg.fogFarCm = fogFarCm;
	cfg.fogBaseDensity = baseDensity;
	cfg.fogAnisotropyG = anisotropyG;
	return buildFroxelFogUniforms( cfg, viewMat, projMat, camPosCm );
}

inline ExposureUniforms buildExposureUniforms( const PostProcessConfig& cfg, uint32_t width, uint32_t height,
											   float dtSec = 1.0f / 60.0f,
											   bool resetHistory = false ) noexcept {
	ExposureUniforms u{};
	u.minLog2Lum = cfg.minLog2Lum;
	u.maxLog2Lum = std::max( cfg.maxLog2Lum, cfg.minLog2Lum + 1e-3f );
	u.invLog2Range = 1.0f / ( u.maxLog2Lum - u.minLog2Lum );
	u.deltaTimeSec = dtSec;
	u.adaptSpeedUp = cfg.adaptSpeedUp;
	u.adaptSpeedDown = cfg.adaptSpeedDown;
	u.keyValue = cfg.keyValue;
	u.exposureBiasEV = cfg.exposureBiasEV;
	u.minEV100 = cfg.minEV100;
	u.maxEV100 = std::max( cfg.maxEV100, cfg.minEV100 );
	u.lowPercentile = std::clamp( cfg.lowPercentile, 0.0f, 0.99f );
	u.highPercentile = std::clamp( cfg.highPercentile, u.lowPercentile + 0.01f, 1.0f );
	u.width = width;
	u.height = height;
	u.resetHistory = resetHistory ? 1u : 0u;
	return u;
}

inline ExposureUniforms defaultExposureUniforms( uint32_t width, uint32_t height, float dtSec = 1.0f / 60.0f,
												 bool resetHistory = false ) noexcept {
	return buildExposureUniforms( PostProcessConfig{}, width, height, dtSec, resetHistory );
}

inline PostCompositeUniforms buildPostCompositeUniforms( const PostProcessConfig& cfg, uint32_t width,
														 uint32_t height ) noexcept {
	PostCompositeUniforms u{};
	u.width = width;
	u.height = height;
	u.toneMapperMode = cfg.toneMapperMode;
	u.colorSpaceMode = cfg.colorSpaceMode;
	u.edrHeadroom = cfg.edrHeadroom;
	u.bloomIntensity = cfg.bloomIntensity;
	u.lutStrength = cfg.lutStrength;
	u.vignetteStrength = cfg.vignetteStrength;
	u.dofFocusDistCm = cfg.dofFocusDistCm;
	u.dofApertureFStop = cfg.dofApertureFStop;
	u.dofFocalLengthMm = cfg.dofFocalLengthMm;
	u.dofSensorWidthMm = cfg.dofSensorWidthMm;
	u.dofMaxCoCPx = cfg.dofMaxCoCPx;
	u.motionBlurScale = cfg.motionBlurScale;
	u.nearPlaneCm = 2.0f;
	u.farPlaneCm = 100000.0f;
	u.fogNearCm = cfg.fogNearCm;
	u.fogFarCm = cfg.fogFarCm;
	u.fogEnable = 0.0f;
	u.exposureOverride = 0.0f;
	u.froxelDimsCa = simd_make_float4( float( kFogFroxelW ), float( kFogFroxelH ), float( kFogFroxelD ),
									   cfg.chromaticAberration );
	return u;
}

inline PostCompositeUniforms defaultPostCompositeUniforms( uint32_t width, uint32_t height ) noexcept {
	return buildPostCompositeUniforms( PostProcessConfig{}, width, height );
}

#ifdef __OBJC__

// ============================================================================
// PostProcessPipeline: Zero-Allocation Steady-State 4K HDR/EDR Metal Stack
// ============================================================================
class PostProcessPipeline {
public:
	PostProcessPipeline() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, uint32_t width, uint32_t height,
					 std::string* errorOut = nullptr ) {
		return initialize( dev, lib, width, height, PostProcessConfig{}, errorOut );
	}

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, uint32_t width, uint32_t height,
					 const PostProcessConfig& cfg, std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil || width < 2u || height < 2u ) {
			setError( errorOut, "PostProcessPipeline requires valid device, library, and dimensions" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;
		width_ = width;
		height_ = height;

		if ( !buildPipeline( @"froxelInjectAndIntegrateKernel", psoFogFused_, errorOut ) ||
			 !buildPipeline( @"histogramBuildKernel", psoHistBuild_, errorOut ) ||
			 !buildPipeline( @"histogramAdaptKernel", psoHistAdapt_, errorOut ) ||
			 !buildPipeline( @"bloomDownsampleKernel", psoBloomDown_, errorOut ) ||
			 !buildPipeline( @"bloomUpsampleKernel", psoBloomUp_, errorOut ) ||
			 !buildPipeline( @"postDofResolveKernel", psoDofResolve_, errorOut ) ||
			 !buildPipeline( @"postCompositeKernel", psoComposite_, errorOut ) ) {
			return false;
		}

		// 1. Allocate 3D Froxel Volumetric Fog volumes (160 x 90 x 64 RGBA16Float)
		MTLTextureDescriptor* fogDesc = [MTLTextureDescriptor new];
		fogDesc.textureType = MTLTextureType3D;
		fogDesc.pixelFormat = MTLPixelFormatRGBA16Float;
		fogDesc.width = kFogFroxelW;
		fogDesc.height = kFogFroxelH;
		fogDesc.depth = kFogFroxelD;
		fogDesc.storageMode = MTLStorageModePrivate;
		fogDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;

		fogIntegratedTex_ = [device_ newTextureWithDescriptor:fogDesc];
		fogLocalLightsBuf_ = [device_ newBufferWithLength:sizeof( FogLocalLight ) * kFogMaxLocalLights
												  options:MTLResourceStorageModeShared];

		// 2. Allocate 256-bin Luminance Histogram & ExposureState buffers
		histogramBuf_ = [device_ newBufferWithLength:sizeof( uint32_t ) * kHistogramBins
											 options:MTLResourceStorageModeShared];
		exposureStateBuf_ =
			[device_ newBufferWithLength:sizeof( ExposureState ) options:MTLResourceStorageModeShared];
		if ( exposureStateBuf_ != nil ) {
			ExposureState init{};
			init.adaptedLum = std::max( cfg_.keyValue, 1e-4f );
			init.ev100 = std::clamp( 0.5f, cfg_.minEV100, std::max( cfg_.maxEV100, cfg_.minEV100 ) );
			init.exposureScale = 1.0f;
			std::memcpy( exposureStateBuf_.contents, &init, sizeof( init ) );
		}

		// 3. Allocate single in-place Dual-Kawase 6-mip Bloom pyramid (half-res RG11B10Float).
		//    In-place read_write upsampling eliminates the redundant bloomUpMips_ chain (saves 11.0 MiB at
		//    4K!).
		const uint32_t halfW = std::max( width_ / 2u, 1u );
		const uint32_t halfH = std::max( height_ / 2u, 1u );
		uint32_t maxPossible = 1u;
		{
			uint32_t d = std::min( halfW, halfH );
			while ( d > 2u && maxPossible < kBloomMaxMips ) {
				d >>= 1u;
				++maxPossible;
			}
		}
		bloomMipCount_ = maxPossible;

		for ( uint32_t m = 0u; m < bloomMipCount_; ++m ) {
			const uint32_t mw = std::max( halfW >> m, 1u );
			const uint32_t mh = std::max( halfH >> m, 1u );
			bloomMipW_[m] = mw;
			bloomMipH_[m] = mh;
			MTLTextureDescriptor* bd =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRG11B10Float
																   width:mw
																  height:mh
															   mipmapped:NO];
			bd.storageMode = MTLStorageModePrivate;
			bd.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			bloomDownMips_[m] = [device_ newTextureWithDescriptor:bd];
			if ( bloomDownMips_[m] == nil ) {
				setError( errorOut, "Failed to allocate Dual-Kawase bloom mip textures" );
				return false;
			}
		}

		// 4. Allocate neutral identity 32x32x32 3D Grading LUT & default zero velocity texture
		if ( !buildIdentityLut3D( errorOut ) ) {
			return false;
		}
		MTLTextureDescriptor* velDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRG16Float
															   width:4u
															  height:4u
														   mipmapped:NO];
		velDesc.storageMode = MTLStorageModeShared;
		velDesc.usage = MTLTextureUsageShaderRead;
		zeroVelocityTex_ = [device_ newTextureWithDescriptor:velDesc];
		if ( zeroVelocityTex_ != nil ) {
			std::array<uint32_t, 16> zeros{};
			[zeroVelocityTex_ replaceRegion:MTLRegionMake2D( 0, 0, 4, 4 )
								mipmapLevel:0
								  withBytes:zeros.data()
								bytesPerRow:4u * 4u];
		}

		// 5. Fallback Display Output & DoF->MotionBlur Intermediate targets allocate lazily
		//    (zero steady-state VRAM overhead unless needed!).
		displayOutTex_ = nil;
		dofIntermediateTex_ = nil;

		if ( !fogIntegratedTex_ || !fogLocalLightsBuf_ || !histogramBuf_ || !exposureStateBuf_ ||
			 !identityLutTex_ || !zeroVelocityTex_ ) {
			setError( errorOut, "Failed to allocate PostProcessPipeline GPU resources" );
			return false;
		}
		return true;
	}

	void setConfig( const PostProcessConfig& cfg ) noexcept { cfg_ = cfg; }
	const PostProcessConfig& config() const noexcept { return cfg_; }

	FroxelFogUniforms makeFroxelFogUniforms( simd_float4x4 viewMat, simd_float4x4 projMat,
											 simd_float3 camPosCm ) const noexcept {
		return buildFroxelFogUniforms( cfg_, viewMat, projMat, camPosCm );
	}

	ExposureUniforms makeExposureUniforms( float dtSec = 1.0f / 60.0f,
										   bool resetHistory = false ) const noexcept {
		return buildExposureUniforms( cfg_, width_, height_, dtSec, resetHistory );
	}

	PostCompositeUniforms makeCompositeUniforms() const noexcept {
		return buildPostCompositeUniforms( cfg_, width_, height_ );
	}

	uint32_t uploadFogLocalLights( std::span<const FogLocalLight> lights ) noexcept {
		const uint32_t count = static_cast<uint32_t>( std::min<size_t>( lights.size(), kFogMaxLocalLights ) );
		if ( count > 0u && fogLocalLightsBuf_ != nil ) {
			std::memcpy( fogLocalLightsBuf_.contents, lights.data(), count * sizeof( FogLocalLight ) );
		}
		return count;
	}

	void encodeFroxelFog( id<MTLCommandBuffer> cmd, const FroxelFogUniforms& uniforms ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"PostProcess.FroxelFog";
		encodeFroxelFogInEncoder( enc, uniforms );
		[enc endEncoding];
	}

	void encodeAutoExposure( id<MTLCommandBuffer> cmd, id<MTLTexture> texHdr,
							 const ExposureUniforms& uniforms ) {
		// Clear 256-bin histogram cleanly before accumulating
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		if ( blit != nil ) {
			[blit fillBuffer:histogramBuf_ range:NSMakeRange( 0, sizeof( uint32_t ) * kHistogramBins ) value:0];
			[blit endEncoding];
		}

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"PostProcess.AutoExposure";
		encodeAutoExposureInEncoder( enc, texHdr, uniforms );
		[enc endEncoding];
	}

	void encodeBloom( id<MTLCommandBuffer> cmd, id<MTLTexture> texHdr, float threshold = 1.0f,
					  float softKnee = 0.5f, float filterRadius = 1.25f ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"PostProcess.DualKawaseBloom";
		encodeBloomInEncoder( enc, texHdr, threshold, softKnee, filterRadius );
		[enc endEncoding];
	}

	void encodeComposite( id<MTLCommandBuffer> cmd, const PostCompositeUniforms& uniforms,
						  id<MTLTexture> texHdr, id<MTLTexture> texDepth, id<MTLTexture> texVelocity = nil,
						  id<MTLTexture> texCustomLut3D = nil, id<MTLTexture> texOutputOverride = nil ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"PostProcess.Composite";
		encodeCompositeInEncoder( enc, uniforms, texHdr, texDepth, texVelocity, texCustomLut3D,
								  texOutputOverride );
		[enc endEncoding];
	}

	// Encodes the complete full-frame post stack in a single blit + single compute encoder!
	void encodeFullStack( id<MTLCommandBuffer> cmd, id<MTLTexture> texHdr, id<MTLTexture> texDepth,
						  const FroxelFogUniforms& fogUniforms, const ExposureUniforms& exposureUniforms,
						  const PostCompositeUniforms& compUniforms, id<MTLTexture> texVelocity = nil,
						  id<MTLTexture> texCustomLut3D = nil, id<MTLTexture> texOutputOverride = nil ) {
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		if ( blit != nil ) {
			[blit fillBuffer:histogramBuf_ range:NSMakeRange( 0, sizeof( uint32_t ) * kHistogramBins ) value:0];
			[blit endEncoding];
		}

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"PostProcess.FullStack";
		if ( compUniforms.fogEnable > 0.5f ) {
			encodeFroxelFogInEncoder( enc, fogUniforms );
		}
		encodeAutoExposureInEncoder( enc, texHdr, exposureUniforms );
		encodeBloomInEncoder( enc, texHdr, 1.0f, 0.5f, 1.25f );
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers | MTLBarrierScopeTextures];
		encodeCompositeInEncoder( enc, compUniforms, texHdr, texDepth, texVelocity, texCustomLut3D,
								  texOutputOverride );
		[enc endEncoding];
	}

	ExposureState readExposureState() const noexcept {
		ExposureState s{};
		if ( exposureStateBuf_ != nil ) {
			std::memcpy( &s, exposureStateBuf_.contents, sizeof( s ) );
		}
		return s;
	}

	std::array<uint32_t, kHistogramBins> readHistogram() const noexcept {
		std::array<uint32_t, kHistogramBins> h{};
		if ( histogramBuf_ != nil ) {
			std::memcpy( h.data(), histogramBuf_.contents, sizeof( h ) );
		}
		return h;
	}

	id<MTLTexture> fogIntegratedTexture() const noexcept { return fogIntegratedTex_; }
	id<MTLTexture> displayOutputTexture() const noexcept { return ensureDisplayOutput(); }
	id<MTLTexture> identityLutTexture() const noexcept { return identityLutTex_; }
	id<MTLBuffer> histogramBuffer() const noexcept { return histogramBuf_; }
	id<MTLBuffer> exposureStateBuffer() const noexcept { return exposureStateBuf_; }

private:
	id<MTLTexture> ensureDisplayOutput() const noexcept {
		if ( displayOutTex_ == nil && device_ != nil && width_ >= 2u && height_ >= 2u ) {
			MTLTextureDescriptor* outDesc =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
																   width:width_
																  height:height_
															   mipmapped:NO];
			outDesc.storageMode = MTLStorageModePrivate;
			outDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			displayOutTex_ = [device_ newTextureWithDescriptor:outDesc];
		}
		return displayOutTex_;
	}

	id<MTLTexture> ensureDofIntermediate( uint32_t w, uint32_t h ) const noexcept {
		if ( device_ == nil || w < 2u || h < 2u ) {
			return nil;
		}
		if ( dofIntermediateTex_ == nil || dofIntermediateTex_.width != w || dofIntermediateTex_.height != h ) {
			MTLTextureDescriptor* dofDesc =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
																   width:w
																  height:h
															   mipmapped:NO];
			dofDesc.storageMode = MTLStorageModePrivate;
			dofDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			dofIntermediateTex_ = [device_ newTextureWithDescriptor:dofDesc];
		}
		return dofIntermediateTex_;
	}
	void encodeFroxelFogInEncoder( id<MTLComputeCommandEncoder> enc, const FroxelFogUniforms& uniforms ) {
		[enc setComputePipelineState:psoFogFused_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setBuffer:fogLocalLightsBuf_ offset:0 atIndex:1];
		[enc setTexture:fogIntegratedTex_ atIndex:0];
		[enc dispatchThreadgroups:MTLSizeMake( ( kFogFroxelW + 7u ) / 8u, ( kFogFroxelH + 7u ) / 8u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
	}

	void encodeAutoExposureInEncoder( id<MTLComputeCommandEncoder> enc, id<MTLTexture> texHdr,
									  const ExposureUniforms& uniforms ) {
		[enc setComputePipelineState:psoHistBuild_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setTexture:texHdr atIndex:1];
		[enc setBuffer:histogramBuf_ offset:0 atIndex:1];
		// 16x16 threads x 4x4 pixels/thread = 64x64 pixels per threadgroup!
		[enc dispatchThreadgroups:MTLSizeMake( ( uniforms.width + 63u ) / 64u, ( uniforms.height + 63u ) / 64u,
											   1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];

		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		[enc setComputePipelineState:psoHistAdapt_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setBuffer:histogramBuf_ offset:0 atIndex:1];
		[enc setBuffer:exposureStateBuf_ offset:0 atIndex:2];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( kHistogramBins, 1, 1 )];
	}

	void encodeBloomInEncoder( id<MTLComputeCommandEncoder> enc, id<MTLTexture> texHdr, float threshold,
							   float softKnee, float filterRadius ) {
		[enc setComputePipelineState:psoBloomDown_];
		for ( uint32_t m = 0u; m < bloomMipCount_; ++m ) {
			id<MTLTexture> src = ( m == 0u ) ? texHdr : bloomDownMips_[m - 1u];
			const uint32_t srcW = static_cast<uint32_t>( src.width );
			const uint32_t srcH = static_cast<uint32_t>( src.height );
			BloomUniforms bu{};
			bu.invSrcSize = simd_make_float2( 1.0f / float( srcW ), 1.0f / float( srcH ) );
			bu.threshold = ( m == 0u ) ? threshold : 0.0f;
			bu.softKnee = softKnee;
			bu.filterRadius = filterRadius;
			bu.intensity = 1.0f;
			bu.dstWidth = bloomMipW_[m];
			bu.dstHeight = bloomMipH_[m];

			[enc setBytes:&bu length:sizeof( bu ) atIndex:0];
			[enc setTexture:src atIndex:0];
			[enc setTexture:bloomDownMips_[m] atIndex:1];
			[enc dispatchThreadgroups:MTLSizeMake( ( bu.dstWidth + 15u ) / 16u, ( bu.dstHeight + 15u ) / 16u,
												   1 )
				threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		}

		if ( bloomMipCount_ > 1u ) {
			[enc setComputePipelineState:psoBloomUp_];
			for ( int m = static_cast<int>( bloomMipCount_ ) - 2; m >= 0; --m ) {
				const uint32_t mu = static_cast<uint32_t>( m );
				BloomUniforms bu{};
				bu.invSrcSize = simd_make_float2( 1.0f / float( bloomMipW_[mu + 1u] ),
												  1.0f / float( bloomMipH_[mu + 1u] ) );
				bu.filterRadius = filterRadius;
				bu.intensity = 0.85f;
				bu.dstWidth = bloomMipW_[mu];
				bu.dstHeight = bloomMipH_[mu];

				[enc setBytes:&bu length:sizeof( bu ) atIndex:0];
				[enc setTexture:bloomDownMips_[mu + 1u] atIndex:0];
				[enc setTexture:bloomDownMips_[mu] atIndex:1];
				[enc dispatchThreadgroups:MTLSizeMake( ( bu.dstWidth + 15u ) / 16u,
													   ( bu.dstHeight + 15u ) / 16u, 1 )
					threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
				[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			}
		}
	}

	void encodeCompositeInEncoder( id<MTLComputeCommandEncoder> enc, const PostCompositeUniforms& uniforms,
								   id<MTLTexture> texHdr, id<MTLTexture> texDepth, id<MTLTexture> texVelocity,
								   id<MTLTexture> texCustomLut3D, id<MTLTexture> texOutputOverride ) {
		id<MTLTexture> bloomSrc = bloomDownMips_[0];
		id<MTLTexture> velSrc = ( texVelocity != nil ) ? texVelocity : zeroVelocityTex_;
		id<MTLTexture> lutSrc = ( texCustomLut3D != nil ) ? texCustomLut3D : identityLutTex_;
		id<MTLTexture> dstTex = ( texOutputOverride != nil ) ? texOutputOverride : ensureDisplayOutput();

		id<MTLTexture> compositeHdr = texHdr;
		PostCompositeUniforms compUniforms = uniforms;
		const bool dofEnabled = ( uniforms.dofMaxCoCPx >= 0.75f ) && ( uniforms.dofApertureFStop > 0.1f ) &&
								( uniforms.dofFocalLengthMm > 0.1f );
		const bool mbEnabled = ( uniforms.motionBlurScale > 1e-4f ) && ( texVelocity != nil );
		if ( dofEnabled && mbEnabled && psoDofResolve_ != nil ) {
			id<MTLTexture> dofTex = ensureDofIntermediate( uniforms.width, uniforms.height );
			if ( dofTex != nil ) {
				[enc setComputePipelineState:psoDofResolve_];
				[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
				[enc setTexture:texHdr atIndex:0];
				[enc setTexture:texDepth atIndex:1];
				[enc setTexture:dofTex atIndex:2];
				[enc dispatchThreadgroups:MTLSizeMake( ( uniforms.width + 7u ) / 8u,
													   ( uniforms.height + 7u ) / 8u, 1 )
					threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
				[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
				compositeHdr = dofTex;
				compUniforms.dofMaxCoCPx = 0.0f;
				compUniforms.froxelDimsCa.w = 0.0f;
			}
		}

		[enc setComputePipelineState:psoComposite_];
		[enc setBytes:&compUniforms length:sizeof( compUniforms ) atIndex:0];
		[enc setBuffer:exposureStateBuf_ offset:0 atIndex:1];
		[enc setTexture:compositeHdr atIndex:0];
		[enc setTexture:texDepth atIndex:1];
		[enc setTexture:velSrc atIndex:2];
		[enc setTexture:bloomSrc atIndex:3];
		[enc setTexture:fogIntegratedTex_ atIndex:4];
		[enc setTexture:lutSrc atIndex:5];
		[enc setTexture:dstTex atIndex:6];

		[enc dispatchThreadgroups:MTLSizeMake( ( compUniforms.width + 7u ) / 8u,
											   ( compUniforms.height + 7u ) / 8u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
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
			setError( errorOut, "Missing PostProcess Metal kernel" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to compile PostProcess pipeline", err );
			return false;
		}
		return true;
	}

	bool buildIdentityLut3D( std::string* errorOut ) {
		MTLTextureDescriptor* d = [MTLTextureDescriptor new];
		d.textureType = MTLTextureType3D;
		d.pixelFormat = MTLPixelFormatRGBA8Unorm;
		d.width = kGradingLutDim;
		d.height = kGradingLutDim;
		d.depth = kGradingLutDim;
		d.storageMode = MTLStorageModeShared;
		d.usage = MTLTextureUsageShaderRead;
		identityLutTex_ = [device_ newTextureWithDescriptor:d];
		if ( identityLutTex_ == nil ) {
			setError( errorOut, "Failed to allocate 3D grading LUT texture" );
			return false;
		}
		std::vector<uint8_t> data( size_t( kGradingLutDim ) * kGradingLutDim * kGradingLutDim * 4u, 255u );
		for ( uint32_t b = 0u; b < kGradingLutDim; ++b ) {
			for ( uint32_t g = 0u; g < kGradingLutDim; ++g ) {
				for ( uint32_t r = 0u; r < kGradingLutDim; ++r ) {
					const size_t idx = ( ( size_t( b ) * kGradingLutDim + g ) * kGradingLutDim + r ) * 4u;
					data[idx + 0u] = static_cast<uint8_t>( ( r * 255u ) / ( kGradingLutDim - 1u ) );
					data[idx + 1u] = static_cast<uint8_t>( ( g * 255u ) / ( kGradingLutDim - 1u ) );
					data[idx + 2u] = static_cast<uint8_t>( ( b * 255u ) / ( kGradingLutDim - 1u ) );
					data[idx + 3u] = 255u;
				}
			}
		}
		[identityLutTex_
			replaceRegion:MTLRegionMake3D( 0, 0, 0, kGradingLutDim, kGradingLutDim, kGradingLutDim )
			  mipmapLevel:0
					slice:0
				withBytes:data.data()
			  bytesPerRow:kGradingLutDim * 4u
			bytesPerImage:kGradingLutDim * kGradingLutDim * 4u];
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	PostProcessConfig cfg_{};
	uint32_t width_ = 0u;
	uint32_t height_ = 0u;
	uint32_t bloomMipCount_ = 0u;

	id<MTLComputePipelineState> psoFogFused_ = nil;
	id<MTLComputePipelineState> psoHistBuild_ = nil;
	id<MTLComputePipelineState> psoHistAdapt_ = nil;
	id<MTLComputePipelineState> psoBloomDown_ = nil;
	id<MTLComputePipelineState> psoBloomUp_ = nil;
	id<MTLComputePipelineState> psoDofResolve_ = nil;
	id<MTLComputePipelineState> psoComposite_ = nil;

	id<MTLTexture> fogIntegratedTex_ = nil;
	id<MTLBuffer> fogLocalLightsBuf_ = nil;
	id<MTLBuffer> histogramBuf_ = nil;
	id<MTLBuffer> exposureStateBuf_ = nil;

	std::array<id<MTLTexture>, kBloomMaxMips> bloomDownMips_{};
	std::array<uint32_t, kBloomMaxMips> bloomMipW_{};
	std::array<uint32_t, kBloomMaxMips> bloomMipH_{};

	id<MTLTexture> identityLutTex_ = nil;
	id<MTLTexture> zeroVelocityTex_ = nil;
	mutable id<MTLTexture> displayOutTex_ = nil;
	mutable id<MTLTexture> dofIntermediateTex_ = nil;
};

#endif // __OBJC__

} // namespace engine::render::post
