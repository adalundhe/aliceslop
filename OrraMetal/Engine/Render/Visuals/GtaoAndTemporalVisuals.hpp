#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Visuals/GtaoAndTemporalVisuals.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::visuals {

// ============================================================================
// GtaoAndTemporalVisualsConfig: Strict Fail-Loudly Mirrored Configuration
// All 4 visual features ON by default with ultra-compact VRAM footprint!
// ============================================================================
struct GtaoAndTemporalVisualsConfig {
	bool defaultEnabled = true;
	bool halfResGtao = true;
	bool enableMultiBounce = true;
	bool enableBentNormals = true;
	bool enableContactMicroShadows = true;
	bool enableReactiveTsr = true;
	bool enableCloudGodRays = true;

	uint32_t gtaoSlices = 2u;
	uint32_t gtaoStepsPerSide = 3u;
	float gtaoWorldRadiusCm = 48.0f;
	float gtaoFalloffRange = 0.40f;

	uint32_t contactShadowSteps = 4u;
	float contactRayLengthCm = 18.0f;
	float contactThicknessCm = 8.0f;
	float contactBiasCm = 0.4f;
	float contactStrength = 0.85f;

	float tsrBaseHistoryWeight = 0.90f;
	float tsrReactiveSuppression = 0.92f;
	float tsrVarianceGamma = 1.25f;
	float tsrMotionRejectScale = 0.12f;

	uint32_t froxelDimX = 128u;
	uint32_t froxelDimY = 72u;
	uint32_t froxelDimZ = 64u;
	float froxelNearCm = 20.0f;
	float froxelFarCm = 8000.0f;
	float cloudAltitudeCm = 12000.0f;
	float cloudExtentCm = 20000.0f;
	float fogBaseDensityM = 0.018f;
	float fogHeightFalloffM = 0.04f;
	float fogAnisotropyG = 0.72f;
	float nearPlaneCm = 2.0f;
	float farPlaneCm = 100000.0f;

	[[nodiscard]] static engine::core::ConfigResult<GtaoAndTemporalVisualsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		GtaoAndTemporalVisualsConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.defaultEnabled = r.requireBool( "default_enabled" );
		cfg.halfResGtao = r.requireBool( "half_res_gtao" );
		cfg.enableMultiBounce = r.requireBool( "enable_multi_bounce" );
		cfg.enableBentNormals = r.requireBool( "enable_bent_normals" );
		cfg.enableContactMicroShadows = r.requireBool( "enable_contact_micro_shadows" );
		cfg.enableReactiveTsr = r.requireBool( "enable_reactive_tsr" );
		cfg.enableCloudGodRays = r.requireBool( "enable_cloud_god_rays" );
		cfg.gtaoSlices = r.requireUint( "gtao_slices", 1u, 64u );
		cfg.gtaoStepsPerSide = r.requireUint( "gtao_steps_per_side", 1u, 64u );
		cfg.gtaoWorldRadiusCm = r.requireFloat( "gtao_world_radius_cm", 0.5f, 1e5f );
		cfg.gtaoFalloffRange = r.requireFloat( "gtao_falloff_range", 0.01f, 10.0f );
		cfg.contactShadowSteps = r.requireUint( "contact_shadow_steps", 1u, 64u );
		cfg.contactRayLengthCm = r.requireFloat( "contact_ray_length_cm", 0.5f, 1e4f );
		cfg.contactThicknessCm = r.requireFloat( "contact_thickness_cm", 0.05f, 1e4f );
		cfg.contactBiasCm = r.requireFloat( "contact_bias_cm", 0.005f, 1000.0f );
		cfg.contactStrength = r.requireFloat( "contact_strength", 0.0f, 1.0f );
		cfg.tsrBaseHistoryWeight = r.requireFloat( "tsr_base_history_weight", 0.0f, 0.99f );
		cfg.tsrReactiveSuppression = r.requireFloat( "tsr_reactive_suppression", 0.0f, 1.0f );
		cfg.tsrVarianceGamma = r.requireFloat( "tsr_variance_gamma", 0.1f, 16.0f );
		cfg.tsrMotionRejectScale = r.requireFloat( "tsr_motion_reject_scale", 0.0f, 16.0f );
		cfg.froxelDimX = r.requireUint( "froxel_dim_x", 1u, 2048u );
		cfg.froxelDimY = r.requireUint( "froxel_dim_y", 1u, 2048u );
		cfg.froxelDimZ = r.requireUint( "froxel_dim_z", 1u, 2048u );
		cfg.froxelNearCm = r.requireFloat( "froxel_near_cm", 0.5f, 1e5f );
		cfg.froxelFarCm = r.requireFloat( "froxel_far_cm", 10.0f, 1e8f );
		cfg.cloudAltitudeCm = r.requireFloat( "cloud_altitude_cm", 10.0f, 1e8f );
		cfg.cloudExtentCm = r.requireFloat( "cloud_extent_cm", 10.0f, 1e8f );
		cfg.fogBaseDensityM = r.requireFloat( "fog_base_density_m", 0.0f, 100.0f );
		cfg.fogHeightFalloffM = r.requireFloat( "fog_height_falloff_m", 0.0f, 100.0f );
		cfg.fogAnisotropyG = r.requireFloat( "fog_anisotropy_g", -0.99f, 0.99f );
		cfg.nearPlaneCm = r.requireFloat( "near_plane_cm", 0.01f, 1e5f );
		cfg.farPlaneCm = r.requireFloat( "far_plane_cm", 10.0f, 1e9f );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<GtaoAndTemporalVisualsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<GtaoAndTemporalVisualsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GtaoAndTemporalVisualsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GtaoAndTemporalVisualsConfig>( "Render/Visuals/GtaoAndTemporalVisuals" );
	}

	[[nodiscard]] uint32_t buildFlags( bool historyValid ) const noexcept {
		uint32_t f = 0u;
		if ( enableMultiBounce )
			f |= kGtaoFlagMultiBounce;
		if ( enableBentNormals )
			f |= kGtaoFlagBentNormals;
		if ( enableContactMicroShadows )
			f |= kGtaoFlagContactShadow;
		if ( enableReactiveTsr )
			f |= kGtaoFlagReactiveTsr;
		if ( enableCloudGodRays )
			f |= kGtaoFlagCloudGodRays;
		if ( halfResGtao )
			f |= kGtaoFlagHalfResGtao;
		if ( historyValid )
			f |= ( 1u << 16 );
		return f;
	}
};

// Decodes compact octahedral bent normal from RGBA8Unorm RG channels [0..1].
inline simd_float3 decodeGtaoBentNormalOct( float u, float v ) noexcept {
	const float px = u * 2.0f - 1.0f;
	const float py = v * 2.0f - 1.0f;
	float x = px;
	float y = py;
	const float z = 1.0f - std::abs( px ) - std::abs( py );
	if ( z < 0.0f ) {
		const float ox = ( 1.0f - std::abs( py ) ) * ( px >= 0.0f ? 1.0f : -1.0f );
		const float oy = ( 1.0f - std::abs( px ) ) * ( py >= 0.0f ? 1.0f : -1.0f );
		x = ox;
		y = oy;
	}
	return simd_normalize( simd_make_float3( x, y, z ) );
}

inline GtaoTemporalUniforms
makeGtaoTemporalUniforms( const GtaoAndTemporalVisualsConfig& cfg, simd_float4x4 viewProj, simd_float3 camPosCm,
						  simd_float3 camRight, simd_float3 camUp, simd_float3 camForward, float tanHalfFovX,
						  float tanHalfFovY, uint32_t internalW, uint32_t internalH, uint32_t displayW,
						  uint32_t displayH, simd_float3 keyLightDir, float sunIntensity, simd_float3 sunColor,
						  uint32_t frameIndex, bool historyValid ) noexcept {
	const uint32_t gtaoW = cfg.halfResGtao ? std::max( 1u, ( internalW + 1u ) / 2u ) : internalW;
	const uint32_t gtaoH = cfg.halfResGtao ? std::max( 1u, ( internalH + 1u ) / 2u ) : internalH;
	const float safeNear = std::max( cfg.froxelNearCm, 2.0f );
	const float safeFar = std::max( cfg.froxelFarCm, safeNear + 10.0f );
	const float logSpan = std::log( safeFar / safeNear );
	const float sliceScale = float( cfg.froxelDimZ ) / logSpan;
	const float sliceBias = -float( cfg.froxelDimZ ) * std::log( safeNear ) / logSpan;

	GtaoTemporalUniforms u{};
	u.viewProj = viewProj;
	u.invViewProj = simd_inverse( viewProj );
	u.cameraPosNearCm = simd_make_float4( camPosCm, cfg.nearPlaneCm );
	u.cameraRightTanX = simd_make_float4( simd_normalize( camRight ), tanHalfFovX );
	u.cameraUpTanY = simd_make_float4( simd_normalize( camUp ), tanHalfFovY );
	u.cameraForwardFarCm = simd_make_float4( simd_normalize( camForward ), cfg.farPlaneCm );
	u.viewportInternalDisplay =
		simd_make_float4( float( internalW ), float( internalH ), float( displayW ), float( displayH ) );
	u.gtaoSizeRadius =
		simd_make_float4( float( gtaoW ), float( gtaoH ), cfg.gtaoWorldRadiusCm, cfg.gtaoFalloffRange );
	u.keyLightDirIntensity = simd_make_float4( simd_normalize( keyLightDir ), sunIntensity );
	u.keyLightColorAmbient = simd_make_float4( sunColor, 0.08f );
	u.contactShadowParams = simd_make_float4( cfg.contactRayLengthCm, cfg.contactThicknessCm, cfg.contactBiasCm,
											  cfg.contactStrength );
	u.tsrParams = simd_make_float4( cfg.tsrBaseHistoryWeight, cfg.tsrReactiveSuppression, cfg.tsrVarianceGamma,
									cfg.tsrMotionRejectScale );
	u.tsrJitterParams = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
	u.cloudPlaneParams = simd_make_float4( -0.5f * cfg.cloudExtentCm, -0.5f * cfg.cloudExtentCm,
										   1.0f / std::max( cfg.cloudExtentCm, 1.0f ), cfg.cloudAltitudeCm );
	u.fogScatterParams =
		simd_make_float4( cfg.fogBaseDensityM, cfg.fogHeightFalloffM, 0.0f, cfg.fogAnisotropyG );
	u.froxelDepthParams = simd_make_float4( safeNear, safeFar, sliceScale, sliceBias );
	u.froxelDimsFrame = simd_make_uint4( cfg.froxelDimX, cfg.froxelDimY, cfg.froxelDimZ, frameIndex );
	u.gtaoSlices = cfg.gtaoSlices;
	u.gtaoStepsPerSide = cfg.gtaoStepsPerSide;
	u.contactSteps = cfg.contactShadowSteps;
	u.flagsHistory = cfg.buildFlags( historyValid );
	return u;
}

#ifdef __OBJC__

// ============================================================================
// GtaoAndTemporalVisualsPipeline: Ultra-Compact M5 Max Default Visuals Stack
//   - RGBA8Unorm half-res XeGTAO + Oct Bent Normal + Specular Occlusion (2.07 MB @1080p!)
//   - R8Unorm Contact Micro-Shadows (2.07 MB @1080p!)
//   - R8Unorm Reactive Mask (internal res) + RG11B10F Ping-Pong TSR (16.59 MB @1080p!)
//   - Single-Pass Fused 128x72x64 RGBA16F Volumetric God-Rays (4.72 MB!)
// ============================================================================
class GtaoAndTemporalVisualsPipeline {
public:
	GtaoAndTemporalVisualsPipeline() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, uint32_t internalW, uint32_t internalH,
					 uint32_t displayW, uint32_t displayH, const GtaoAndTemporalVisualsConfig& cfg,
					 std::string* errorOut = nullptr,
					 MTLPixelFormat tsrHistoryFormat = MTLPixelFormatRG11B10Float ) {
		if ( dev == nil || lib == nil || internalW == 0u || internalH == 0u || displayW == 0u ||
			 displayH == 0u ) {
			setError( errorOut,
					  "GtaoAndTemporalVisualsPipeline requires valid device, library, and dimensions" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;
		internalW_ = internalW;
		internalH_ = internalH;
		displayW_ = displayW;
		displayH_ = displayH;
		gtaoW_ = cfg.halfResGtao ? std::max( 1u, ( internalW + 1u ) / 2u ) : internalW;
		gtaoH_ = cfg.halfResGtao ? std::max( 1u, ( internalH + 1u ) / 2u ) : internalH;
		tsrHistoryFormat_ = ( tsrHistoryFormat == MTLPixelFormatRGBA16Float ) ? MTLPixelFormatRGBA16Float
																			  : MTLPixelFormatRG11B10Float;

		if ( !buildPso( @"gtaoBentNormalKernel", psoGtao_, errorOut ) )
			return false;
		if ( !buildPso( @"gtaoBilateralUpsampleKernel", psoGtaoUpsample_, errorOut ) )
			return false;
		if ( !buildPso( @"contactMicroShadowKernel", psoContactShadow_, errorOut ) )
			return false;
		if ( !buildPso( @"tsrReactiveMaskKernel", psoReactiveMask_, errorOut ) )
			return false;
		if ( !buildPso( @"tsrReactiveResolveKernel", psoTsrResolve_, errorOut ) )
			return false;
		if ( !buildPso( @"cloudGodRayFroxelKernel", psoCloudGodRays_, errorOut ) )
			return false;
		if ( !buildPso( @"cloudGodRayCompositeKernel", psoGodRayComposite_, errorOut ) )
			return false;

		const MTLTextureUsage rw = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		gtaoBentNormalTex_ = makePrivateTex2D( MTLPixelFormatRGBA8Unorm, gtaoW_, gtaoH_, rw );
		contactShadowTex_ = makePrivateTex2D( MTLPixelFormatR8Unorm, internalW_, internalH_, rw );
		reactiveMaskTex_ = makePrivateTex2D( MTLPixelFormatR8Unorm, internalW_, internalH_, rw );
		tsrHistoryTex_[0] = makePrivateTex2D( tsrHistoryFormat_, displayW_, displayH_, rw );
		tsrHistoryTex_[1] = makePrivateTex2D( tsrHistoryFormat_, displayW_, displayH_, rw );

		MTLTextureDescriptor* fd = [MTLTextureDescriptor new];
		fd.textureType = MTLTextureType3D;
		fd.pixelFormat = MTLPixelFormatRGBA16Float;
		fd.width = cfg.froxelDimX;
		fd.height = cfg.froxelDimY;
		fd.depth = cfg.froxelDimZ;
		fd.storageMode = MTLStorageModePrivate;
		fd.usage = rw;
		froxelGridTex_ = [device_ newTextureWithDescriptor:fd];

		if ( !gtaoBentNormalTex_ || !contactShadowTex_ || !reactiveMaskTex_ || !tsrHistoryTex_[0] ||
			 !tsrHistoryTex_[1] || !froxelGridTex_ ) {
			setError( errorOut, "Failed to allocate GtaoAndTemporalVisualsPipeline GPU textures" );
			return false;
		}
		tsrHistIdx_ = 0u;
		return true;
	}

	void encodeGtaoAndBentNormals( id<MTLCommandBuffer> cmd, const GtaoTemporalUniforms& uniforms,
								   id<MTLTexture> texDepth, id<MTLTexture> texNormalRough,
								   id<MTLTexture> texAlbedo ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil )
			return;
		enc.label = @"Visuals.XeGTAO.BentNormals";
		[enc setComputePipelineState:psoGtao_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setTexture:texDepth atIndex:0];
		[enc setTexture:texNormalRough atIndex:1];
		[enc setTexture:texAlbedo atIndex:2];
		[enc setTexture:gtaoBentNormalTex_ atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( ( gtaoW_ + 15u ) / 16u, ( gtaoH_ + 15u ) / 16u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		[enc endEncoding];
	}

	// Depth/normal-aware 2x2 bilateral upsample of half-res GTAO + octahedral bent normals into a
	// caller-provided full-res RGBA8Unorm/RGBA16Float target (zero extra VRAM when unused).
	void encodeGtaoBilateralUpsample( id<MTLCommandBuffer> cmd, const GtaoTemporalUniforms& uniforms,
									  id<MTLTexture> texDepth, id<MTLTexture> texNormalRough,
									  id<MTLTexture> outFullResGtao ) {
		if ( cmd == nil || psoGtaoUpsample_ == nil || texDepth == nil || texNormalRough == nil ||
			 outFullResGtao == nil ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil )
			return;
		enc.label = @"Visuals.XeGTAO.BilateralUpsample";
		[enc setComputePipelineState:psoGtaoUpsample_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setTexture:gtaoBentNormalTex_ atIndex:0];
		[enc setTexture:texDepth atIndex:1];
		[enc setTexture:texNormalRough atIndex:2];
		[enc setTexture:outFullResGtao atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( ( internalW_ + 15u ) / 16u, ( internalH_ + 15u ) / 16u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		[enc endEncoding];
	}

	void encodeContactMicroShadows( id<MTLCommandBuffer> cmd, const GtaoTemporalUniforms& uniforms,
									id<MTLTexture> texDepth, id<MTLTexture> texNormalRough ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil )
			return;
		enc.label = @"Visuals.ContactMicroShadows";
		[enc setComputePipelineState:psoContactShadow_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setTexture:texDepth atIndex:0];
		[enc setTexture:texNormalRough atIndex:1];
		[enc setTexture:contactShadowTex_ atIndex:2];
		[enc dispatchThreadgroups:MTLSizeMake( ( internalW_ + 7u ) / 8u, ( internalH_ + 7u ) / 8u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		[enc endEncoding];
	}

	void encodeReactiveTsr( id<MTLCommandBuffer> cmd, const GtaoTemporalUniforms& uniforms,
							id<MTLTexture> texCurrentColor, id<MTLTexture> texDepth, id<MTLTexture> texMotionUv,
							id<MTLTexture> texReactiveHints ) {
		const uint32_t curr = tsrHistIdx_ & 1u;
		const uint32_t prev = curr ^ 1u;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil )
			return;
		enc.label = @"Visuals.ReactiveTSR";

		[enc setComputePipelineState:psoReactiveMask_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setTexture:texCurrentColor atIndex:0];
		[enc setTexture:texReactiveHints atIndex:1];
		[enc setTexture:texMotionUv atIndex:2];
		[enc setTexture:tsrHistoryTex_[prev] atIndex:3];
		[enc setTexture:reactiveMaskTex_ atIndex:4];
		[enc dispatchThreadgroups:MTLSizeMake( ( internalW_ + 7u ) / 8u, ( internalH_ + 7u ) / 8u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

		[enc setComputePipelineState:psoTsrResolve_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setTexture:texCurrentColor atIndex:0];
		[enc setTexture:texDepth atIndex:1];
		[enc setTexture:texMotionUv atIndex:2];
		[enc setTexture:reactiveMaskTex_ atIndex:3];
		[enc setTexture:tsrHistoryTex_[prev] atIndex:4];
		[enc setTexture:tsrHistoryTex_[curr] atIndex:5];
		[enc dispatchThreadgroups:MTLSizeMake( ( displayW_ + 7u ) / 8u, ( displayH_ + 7u ) / 8u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		[enc endEncoding];

		tsrLastOut_ = tsrHistoryTex_[curr];
		tsrHistIdx_ = prev;
	}

	void encodeCloudGodRayFroxels( id<MTLCommandBuffer> cmd, const GtaoTemporalUniforms& uniforms,
								   id<MTLTexture> texCloudShadowMap ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil )
			return;
		enc.label = @"Visuals.CloudGodRayFroxels";
		[enc setComputePipelineState:psoCloudGodRays_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setTexture:texCloudShadowMap atIndex:0];
		[enc setTexture:froxelGridTex_ atIndex:1];
		[enc dispatchThreadgroups:MTLSizeMake( ( cfg_.froxelDimX + 7u ) / 8u, ( cfg_.froxelDimY + 7u ) / 8u,
											   1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		[enc endEncoding];
	}

	void encodeCloudGodRayComposite( id<MTLCommandBuffer> cmd, const GtaoTemporalUniforms& uniforms,
									 id<MTLTexture> texDepth, id<MTLTexture> texSceneIn,
									 id<MTLTexture> outSceneHdr ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil )
			return;
		enc.label = @"Visuals.CloudGodRayComposite";
		[enc setComputePipelineState:psoGodRayComposite_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setTexture:texDepth atIndex:0];
		[enc setTexture:texSceneIn atIndex:1];
		[enc setTexture:froxelGridTex_ atIndex:2];
		[enc setTexture:outSceneHdr atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( ( internalW_ + 7u ) / 8u, ( internalH_ + 7u ) / 8u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		[enc endEncoding];
	}

	id<MTLTexture> gtaoBentNormalTexture() const noexcept { return gtaoBentNormalTex_; }
	id<MTLTexture> contactShadowTexture() const noexcept { return contactShadowTex_; }
	id<MTLTexture> reactiveMaskTexture() const noexcept { return reactiveMaskTex_; }
	id<MTLTexture> tsrOutputTexture() const noexcept {
		return ( tsrLastOut_ != nil ) ? tsrLastOut_ : tsrHistoryTex_[0];
	}
	id<MTLTexture> froxelGridTexture() const noexcept { return froxelGridTex_; }

	size_t persistentBytes() const noexcept {
		size_t b = 0u;
		if ( tsrHistoryTex_[0] )
			b += tsrHistoryTex_[0].allocatedSize;
		if ( tsrHistoryTex_[1] )
			b += tsrHistoryTex_[1].allocatedSize;
		return b;
	}

	size_t transientBytes() const noexcept {
		size_t b = 0u;
		if ( gtaoBentNormalTex_ )
			b += gtaoBentNormalTex_.allocatedSize;
		if ( contactShadowTex_ )
			b += contactShadowTex_.allocatedSize;
		if ( reactiveMaskTex_ )
			b += reactiveMaskTex_.allocatedSize;
		if ( froxelGridTex_ )
			b += froxelGridTex_.allocatedSize;
		return b;
	}

	size_t totalAllocatedBytes() const noexcept { return persistentBytes() + transientBytes(); }
	MTLPixelFormat tsrHistoryFormat() const noexcept { return tsrHistoryFormat_; }
	uint32_t gtaoWidth() const noexcept { return gtaoW_; }
	uint32_t gtaoHeight() const noexcept { return gtaoH_; }

private:
	static void setError( std::string* out, const char* msg, NSError* err = nil ) {
		if ( out == nullptr )
			return;
		*out = msg;
		if ( err != nil ) {
			*out += ": ";
			*out += err.localizedDescription.UTF8String;
		}
	}

	bool buildPso( NSString* fnName, __strong id<MTLComputePipelineState>& outPso, std::string* errOut ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errOut, "Missing GtaoAndTemporalVisuals Metal kernel" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errOut, "Failed to build GtaoAndTemporalVisuals PSO", err );
			return false;
		}
		return true;
	}

	id<MTLTexture> makePrivateTex2D( MTLPixelFormat fmt, uint32_t w, uint32_t h, MTLTextureUsage usage ) {
		MTLTextureDescriptor* d =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
		d.storageMode = MTLStorageModePrivate;
		d.usage = usage;
		return [device_ newTextureWithDescriptor:d];
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	GtaoAndTemporalVisualsConfig cfg_{};
	uint32_t internalW_ = 0u;
	uint32_t internalH_ = 0u;
	uint32_t displayW_ = 0u;
	uint32_t displayH_ = 0u;
	uint32_t gtaoW_ = 0u;
	uint32_t gtaoH_ = 0u;
	uint32_t tsrHistIdx_ = 0u;
	MTLPixelFormat tsrHistoryFormat_ = MTLPixelFormatRG11B10Float;

	id<MTLComputePipelineState> psoGtao_ = nil;
	id<MTLComputePipelineState> psoGtaoUpsample_ = nil;
	id<MTLComputePipelineState> psoContactShadow_ = nil;
	id<MTLComputePipelineState> psoReactiveMask_ = nil;
	id<MTLComputePipelineState> psoTsrResolve_ = nil;
	id<MTLComputePipelineState> psoCloudGodRays_ = nil;
	id<MTLComputePipelineState> psoGodRayComposite_ = nil;

	id<MTLTexture> gtaoBentNormalTex_ = nil;
	id<MTLTexture> contactShadowTex_ = nil;
	id<MTLTexture> reactiveMaskTex_ = nil;
	id<MTLTexture> tsrHistoryTex_[2]{ nil, nil };
	id<MTLTexture> tsrLastOut_ = nil;
	id<MTLTexture> froxelGridTex_ = nil;
};

#endif // __OBJC__

} // namespace engine::render::visuals
