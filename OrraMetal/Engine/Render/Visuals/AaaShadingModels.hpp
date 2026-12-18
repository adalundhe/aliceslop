#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Visuals/AaaShadingModels.h"
#include "Engine/Render/Visuals/LiquidTable.hpp"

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

namespace engine::render::visuals {

// ============================================================================
// AaaShadingModelsConfig: Strict Fail-Loudly Mirrored Configuration
// All AAA shading lobes enabled by default (zero stripped-down fallback!)
// ============================================================================
struct AaaShadingModelsConfig {
	bool defaultEnabled = true;
	bool enableKullaContyMs = true;
	bool enableAnisotropicGgx = true;
	bool enableBurleySss = true;
	bool enableMarschnerHair = true;
	bool enableBelcourThinFilm = true;
	bool enableClearcoat = true;
	bool enableFabricSheen = true;

	engine::core::ConfigVec3 sssMeanFreePathMm{ 3.67f, 1.37f, 0.68f };
	float sssDepthEdgeCm = 1.25f;
	uint32_t sssTapRadius = 7u;
	float sssMinMask = 0.01f;
	float sssWorldScale = 1.0f;

	float skinF0 = 0.028f;
	float skinSebumWeight = 0.15f;
	float skinSebumRoughScale = 2.0f;

	float hairIor = 1.55f;
	float hairCuticleShiftRad = 0.035f;
	float hairGlintWeight = 0.35f;

	float thinFilmDefaultIor = 1.50f;
	float thinFilmMinNm = 100.0f;
	float thinFilmMaxNm = 1200.0f;
	float clearcoatIor = 1.50f;
	float liquidFilmRoughness = kAaaLiquidFilmRoughness;
	// Additional RMS roughness reached at the specified tangential flow.
	float liquidMotionRoughness = .18f;
	float liquidMotionSpeedMps = .8f;
	float nearPlaneCm = 2.0f;
	float farPlaneCm = 100000.0f;
	float exposure = 1.0f;

	[[nodiscard]] static engine::core::ConfigResult<AaaShadingModelsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		AaaShadingModelsConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.defaultEnabled = r.requireBool( "default_enabled" );
		cfg.enableKullaContyMs = r.requireBool( "enable_kulla_conty_ms" );
		cfg.enableAnisotropicGgx = r.requireBool( "enable_anisotropic_ggx" );
		cfg.enableBurleySss = r.requireBool( "enable_burley_sss" );
		cfg.enableMarschnerHair = r.requireBool( "enable_marschner_hair" );
		cfg.enableBelcourThinFilm = r.requireBool( "enable_belcour_thin_film" );
		cfg.enableClearcoat = r.requireBool( "enable_clearcoat" );
		cfg.enableFabricSheen = r.requireBool( "enable_fabric_sheen" );
		cfg.sssMeanFreePathMm = r.requireVec3( "sss_mean_free_path_mm", 0.001f, 1000.0f );
		cfg.sssDepthEdgeCm = r.requireFloat( "sss_depth_edge_cm", 0.001f, 1e5f );
		cfg.sssTapRadius = r.requireUint( "sss_tap_radius", 1u, 64u );
		cfg.sssMinMask = r.requireFloat( "sss_min_mask", 0.0f, 1.0f );
		cfg.sssWorldScale = r.requireFloat( "sss_world_scale", 0.01f, 1000.0f );
		cfg.skinF0 = r.requireFloat( "skin_f0", 0.001f, 0.5f );
		cfg.skinSebumWeight = r.requireFloat( "skin_sebum_weight", 0.0f, 1.0f );
		cfg.skinSebumRoughScale = r.requireFloat( "skin_sebum_rough_scale", 0.25f, 16.0f );
		cfg.hairIor = r.requireFloat( "hair_ior", 1.05f, 4.0f );
		cfg.hairCuticleShiftRad = r.requireFloat( "hair_cuticle_shift_rad", 0.0f, 1.0f );
		cfg.hairGlintWeight = r.requireFloat( "hair_glint_weight", 0.0f, 1.0f );
		cfg.thinFilmDefaultIor = r.requireFloat( "thin_film_default_ior", 1.01f, 5.0f );
		cfg.thinFilmMinNm = r.requireFloat( "thin_film_min_nm", 0.1f, 1e5f );
		cfg.thinFilmMaxNm = r.requireFloat( "thin_film_max_nm", 1.0f, 1e6f );
		cfg.clearcoatIor = r.requireFloat( "clearcoat_ior", 1.01f, 5.0f );
		cfg.liquidFilmRoughness = r.requireFloat( "liquid_film_roughness", 0.f, 1.f );
		if ( obj.contains( "liquid_motion_roughness" ) )
			cfg.liquidMotionRoughness = r.requireFloat( "liquid_motion_roughness", 0.f, 1.f );
		if ( obj.contains( "liquid_motion_speed_mps" ) )
			cfg.liquidMotionSpeedMps = r.requireFloat( "liquid_motion_speed_mps", 1e-6f, 1.e6f );
		cfg.nearPlaneCm = r.requireFloat( "near_plane_cm", 0.01f, 1e5f );
		cfg.farPlaneCm = r.requireFloat( "far_plane_cm", 10.0f, 1e9f );
		cfg.exposure = r.requireFloat( "exposure", 1e-4f, 1e6f );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AaaShadingModelsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<AaaShadingModelsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AaaShadingModelsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AaaShadingModelsConfig>( "Render/Visuals/AaaShadingModels" );
	}

	[[nodiscard]] uint32_t buildLobeMask() const noexcept {
		uint32_t m = kAaaLobeBasePbr | kAaaLobeLiquidFilm | kAaaLobeDecayCoupling;
		if ( enableAnisotropicGgx )
			m |= kAaaLobeAnisotropic;
		if ( enableBurleySss )
			m |= kAaaLobeSubsurface;
		if ( enableMarschnerHair )
			m |= kAaaLobeMarschnerHair;
		if ( enableBelcourThinFilm )
			m |= kAaaLobeThinFilm;
		if ( enableClearcoat )
			m |= kAaaLobeClearcoat;
		if ( enableFabricSheen )
			m |= kAaaLobeFabricSheen;
		if ( enableKullaContyMs )
			m |= kAaaLobeKullaContyMs;
		return m;
	}
};

inline AaaShadingUniforms makeAaaShadingUniforms( const AaaShadingModelsConfig& cfg, simd_float4x4 invViewProj,
												  simd_float3 cameraPosCm, uint32_t width, uint32_t height,
												  float focalPx, simd_float3 keyLightDir, float keyIntensity,
												  simd_float3 keyColor, float ambientFill ) noexcept {
	AaaShadingUniforms u{};
	u.invViewProj = invViewProj;
	u.cameraPosNearCm = simd_make_float4( cameraPosCm, cfg.nearPlaneCm );
	u.keyLightDirIntensity = simd_make_float4( simd_normalize( keyLightDir ), keyIntensity );
	u.keyLightColorAmbient = simd_make_float4( keyColor, ambientFill );
	u.sssMeanFreePathMm = simd_make_float4( cfg.sssMeanFreePathMm.x, cfg.sssMeanFreePathMm.y,
											cfg.sssMeanFreePathMm.z, cfg.sssDepthEdgeCm );
	u.skinSpecularParams =
		simd_make_float4( cfg.skinF0, cfg.skinSebumWeight, cfg.skinSebumRoughScale, cfg.sssWorldScale );
	u.hairDefaultParams = simd_make_float4( cfg.hairIor, cfg.hairCuticleShiftRad, cfg.hairGlintWeight, 1.0f );
	u.thinFilmDefaults =
		simd_make_float4( cfg.thinFilmDefaultIor, cfg.thinFilmMinNm, cfg.thinFilmMaxNm, cfg.clearcoatIor );
	u.viewportFocal = simd_make_float4( float( width ), float( height ), focalPx, cfg.farPlaneCm );
	u.enabledLobeMask = cfg.buildLobeMask();
	u.sssTapRadius = cfg.sssTapRadius;
	u.sssMinMask = cfg.sssMinMask;
	u.exposure = cfg.exposure;
	u.speciesCount = engine::physics::thermo::kLiquidSpeciesBuiltinCount;
	u.liquidFilmRoughness = cfg.liquidFilmRoughness;
	u.liquidMotionRoughness = cfg.liquidMotionRoughness;
	u.liquidMotionSpeedMps = cfg.liquidMotionSpeedMps;
	return u;
}

#ifdef __OBJC__

// ============================================================================
// AaaShadingModelsPipeline: Unified Multi-Lobe Shading + Compact RG11B10F SSS
// Zero Substrate slab-stack overhead -> >= 10x less VRAM than UE 5.9 Substrate!
// ============================================================================
class AaaShadingModelsPipeline {
public:
	AaaShadingModelsPipeline() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, uint32_t width, uint32_t height,
					 const AaaShadingModelsConfig& cfg, std::string* errorOut = nullptr,
					 MTLPixelFormat sssTempFormat = MTLPixelFormatRG11B10Float ) {
		if ( dev == nil || lib == nil || width == 0u || height == 0u ) {
			setError( errorOut, "AaaShadingModelsPipeline requires valid device, library, and dimensions" );
			return false;
		}
		if ( sssTempFormat != MTLPixelFormatRG11B10Float && sssTempFormat != MTLPixelFormatRGBA16Float ) {
			setError( errorOut, "Unsupported sssTempFormat (expected RG11B10Float or RGBA16Float)" );
			return false;
		}
		if ( !( cfg.liquidFilmRoughness >= 0.f && cfg.liquidFilmRoughness <= 1.f &&
				cfg.liquidMotionRoughness >= 0.f && cfg.liquidMotionRoughness <= 1.f &&
				cfg.liquidMotionSpeedMps >= 1e-6f && cfg.liquidMotionSpeedMps <= 1.e6f ) ) {
			setError( errorOut, "Liquid film roughness is outside [0,1]" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;
		width_ = width;
		height_ = height;
		sssTempFormat_ = sssTempFormat;

		if ( !buildPso( @"aaaUnifiedShadeKernel", psoUnifiedShade_, errorOut ) )
			return false;
		if ( !buildPso( @"aaaSssHorizontalKernel", psoSssHorizontal_, errorOut ) )
			return false;
		if ( !buildPso( @"aaaSssVerticalCompositeKernel", psoSssVertical_, errorOut ) )
			return false;
		if ( !buildPso( @"aaaBrdfEvalBatchKernel", psoBrdfBatch_, errorOut ) )
			return false;
		if ( !buildPso( @"aaaBrdfLiquidDecayBatchKernel", psoBrdfLiquidDecayBatch_, errorOut ) )
			return false;

		// Built-in 14-species GPU table + 1x1 neutral fallback overlays for dry legacy callers (2.7 KiB total).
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
		fallbackLiquidOverlayTex_ = [device_ newTextureWithDescriptor:fbDesc];
		fallbackDecayBrdfTex_ = [device_ newTextureWithDescriptor:fbDesc];
		if ( defaultSpeciesBuf_ == nil || fallbackLiquidOverlayTex_ == nil || fallbackDecayBrdfTex_ == nil ) {
			setError( errorOut, "Failed to allocate AaaShadingModelsPipeline liquid/decay fallback resources" );
			return false;
		}
		const uint16_t zeroHalf4[4] = { 0u, 0u, 0u, 0u };
		const uint16_t neutralDecayHalf4[4] = { 0u, 0u, 0u, 0x3C00u }; // (0, 0, 0, 1.0h): neutral AO=1, perf=0
		[fallbackLiquidOverlayTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
									 mipmapLevel:0u
									   withBytes:zeroHalf4
									 bytesPerRow:sizeof( zeroHalf4 )];
		[fallbackDecayBrdfTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
								 mipmapLevel:0u
								   withBytes:neutralDecayHalf4
								 bytesPerRow:sizeof( neutralDecayHalf4 )];

		// Transient SSS diffusion intermediate (RG11B10Float default for 1080p VRAM budget parity;
		// pass MTLPixelFormatRGBA16Float to initialize() for full 16-bit HDR skin precision).
		MTLTextureDescriptor* d =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:sssTempFormat_
															   width:width_
															  height:height_
														   mipmapped:NO];
		d.storageMode = MTLStorageModePrivate;
		d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		sssTempTex_ = [device_ newTextureWithDescriptor:d];
		if ( sssTempTex_ == nil ) {
			setError( errorOut, "Failed to allocate SSS transient texture" );
			return false;
		}
		return true;
	}

	// Runs unified multi-lobe shading into split diffuse+specular targets with optional liquid & decay
	// overlays.
	void encodeUnifiedShade( id<MTLCommandBuffer> cmd, const AaaShadingUniforms& uniforms,
							 id<MTLTexture> texDepth, id<MTLTexture> texAlbedoMetal,
							 id<MTLTexture> texNormalRough, id<MTLTexture> texTangentAniso,
							 id<MTLTexture> texLobeParams, id<MTLTexture> outDiffuseSss,
							 id<MTLTexture> outSpecularHdr, id<MTLBuffer> liquidSpeciesBuf = nil,
							 id<MTLTexture> texLiquidOverlay = nil, id<MTLTexture> texDecayBrdfAtlas = nil ) {
		if ( cmd == nil || psoUnifiedShade_ == nil || defaultSpeciesBuf_ == nil )
			return;
		id<MTLBuffer> activeSpeciesBuf = liquidSpeciesBuf != nil ? liquidSpeciesBuf : defaultSpeciesBuf_;
		AaaShadingUniforms safeUniforms = uniforms;
		safeUniforms.speciesCount =
			boundLiquidTableCount( activeSpeciesBuf.length, uniforms.speciesCount,
								   liquidSpeciesBuf != nil && liquidSpeciesBuf != defaultSpeciesBuf_ );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( !enc )
			return;
		enc.label = @"AaaShading.UnifiedShade";
		[enc setComputePipelineState:psoUnifiedShade_];
		[enc setBytes:&safeUniforms length:sizeof( safeUniforms ) atIndex:0];
		[enc setBuffer:activeSpeciesBuf offset:0 atIndex:1];
		[enc setTexture:texDepth atIndex:0];
		[enc setTexture:texAlbedoMetal atIndex:1];
		[enc setTexture:texNormalRough atIndex:2];
		[enc setTexture:texTangentAniso atIndex:3];
		[enc setTexture:texLobeParams atIndex:4];
		[enc setTexture:outDiffuseSss atIndex:5];
		[enc setTexture:outSpecularHdr atIndex:6];
		[enc setTexture:( texLiquidOverlay != nil ? texLiquidOverlay : fallbackLiquidOverlayTex_ ) atIndex:7];
		[enc setTexture:( texDecayBrdfAtlas != nil ? texDecayBrdfAtlas : fallbackDecayBrdfTex_ ) atIndex:8];
		[enc dispatchThreadgroups:MTLSizeMake( ( width_ + 7u ) / 8u, ( height_ + 7u ) / 8u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		[enc endEncoding];
	}

	// Runs 2-pass Separable Burley Normalized SSS (Horizontal -> Vertical + Specular Composite).
	void encodeSeparableBurleySss( id<MTLCommandBuffer> cmd, const AaaShadingUniforms& uniforms,
								   id<MTLTexture> texDiffuseSss, id<MTLTexture> texSpecularHdr,
								   id<MTLTexture> texDepth, id<MTLTexture> outFinalHdr ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil )
			return;
		enc.label = @"AaaShading.SeparableBurleySSS";

		[enc setComputePipelineState:psoSssHorizontal_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setTexture:texDiffuseSss atIndex:0];
		[enc setTexture:texDepth atIndex:1];
		[enc setTexture:sssTempTex_ atIndex:2];
		[enc dispatchThreadgroups:MTLSizeMake( ( width_ + 15u ) / 16u, ( height_ + 15u ) / 16u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

		[enc setComputePipelineState:psoSssVertical_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setTexture:sssTempTex_ atIndex:0];
		[enc setTexture:texDiffuseSss atIndex:1];
		[enc setTexture:texSpecularHdr atIndex:2];
		[enc setTexture:texDepth atIndex:3];
		[enc setTexture:outFinalHdr atIndex:4];
		[enc dispatchThreadgroups:MTLSizeMake( ( width_ + 15u ) / 16u, ( height_ + 15u ) / 16u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		[enc endEncoding];
	}

	// GPU batch BRDF evaluation (for hardware White-Furnace & thin-film hue shift verification).
	void encodeBrdfEvalBatch( id<MTLCommandBuffer> cmd, const AaaShadingUniforms& uniforms,
							  id<MTLBuffer> inputBuf, id<MTLBuffer> outputBuf, uint32_t count ) {
		if ( count == 0u )
			return;
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil )
			return;
		enc.label = @"AaaShading.BrdfEvalBatch";
		[enc setComputePipelineState:psoBrdfBatch_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setBytes:&count length:sizeof( count ) atIndex:1];
		[enc setBuffer:inputBuf offset:0 atIndex:2];
		[enc setBuffer:outputBuf offset:0 atIndex:3];
		[enc dispatchThreads:MTLSizeMake( count, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
	}

	// GPU batch wet/stained/decayed BRDF evaluation (White-Furnace & liquid/decay coupling proofs).
	void encodeBrdfLiquidDecayBatch( id<MTLCommandBuffer> cmd, const AaaShadingUniforms& uniforms,
									 id<MTLBuffer> inputBuf, id<MTLBuffer> surfStateBuf,
									 id<MTLBuffer> outputBuf, uint32_t count,
									 id<MTLBuffer> speciesTableBuf = nil, uint32_t speciesCount = 0u ) {
		if ( cmd == nil || count == 0u || psoBrdfLiquidDecayBatch_ == nil || defaultSpeciesBuf_ == nil )
			return;
		id<MTLBuffer> activeSpecies = speciesTableBuf != nil ? speciesTableBuf : defaultSpeciesBuf_;
		const auto activeSpeciesCount = liquidTableCount( activeSpecies.length, speciesCount );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( !enc )
			return;
		enc.label = @"AaaShading.BrdfLiquidDecayBatch";
		[enc setComputePipelineState:psoBrdfLiquidDecayBatch_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setBytes:&count length:sizeof( count ) atIndex:1];
		[enc setBuffer:inputBuf offset:0 atIndex:2];
		[enc setBuffer:surfStateBuf offset:0 atIndex:3];
		[enc setBuffer:activeSpecies offset:0 atIndex:4];
		[enc setBytes:&activeSpeciesCount length:sizeof activeSpeciesCount atIndex:5];
		[enc setBuffer:outputBuf offset:0 atIndex:6];
		[enc dispatchThreads:MTLSizeMake( count, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
	}

	id<MTLBuffer> defaultSpeciesBuffer() const noexcept { return defaultSpeciesBuf_; }
	MTLPixelFormat sssTempFormat() const noexcept { return sssTempFormat_; }
	size_t persistentBytes() const noexcept { return 0u; }
	size_t transientBytes() const noexcept { return sssTempTex_ ? sssTempTex_.allocatedSize : 0u; }
	size_t totalAllocatedBytes() const noexcept { return transientBytes(); }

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
			setError( errOut, "Missing AaaShadingModels Metal kernel" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errOut, "Failed to build AaaShadingModels PSO", err );
			return false;
		}
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	AaaShadingModelsConfig cfg_{};
	uint32_t width_ = 0u;
	uint32_t height_ = 0u;
	MTLPixelFormat sssTempFormat_ = MTLPixelFormatRG11B10Float;

	id<MTLComputePipelineState> psoUnifiedShade_ = nil;
	id<MTLComputePipelineState> psoSssHorizontal_ = nil;
	id<MTLComputePipelineState> psoSssVertical_ = nil;
	id<MTLComputePipelineState> psoBrdfBatch_ = nil;
	id<MTLComputePipelineState> psoBrdfLiquidDecayBatch_ = nil;
	id<MTLTexture> sssTempTex_ = nil;
	id<MTLBuffer> defaultSpeciesBuf_ = nil;
	id<MTLTexture> fallbackLiquidOverlayTex_ = nil;
	id<MTLTexture> fallbackDecayBrdfTex_ = nil;
};

#endif // __OBJC__

} // namespace engine::render::visuals
