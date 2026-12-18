#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/WaveOptics/GlintPolarizedVrs.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::wave_optics {

// ============================================================================
// GlintPolarizedVrsConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct GlintPolarizedVrsConfig {
	uint32_t screenWidth = 1280u;
	uint32_t screenHeight = 720u;

	// 1. Analytic Micro-Facet Glint BRDF
	float glintBaseRoughness = 0.28f;
	float glintMicroRoughness = 0.035f;
	float glintDensityPerUv = 256.0f;
	uint32_t glintMaxLodLevels = 12u;
	float glintAnisotropy = 0.0f;

	// 2. Polarized Stokes-Mueller Light Transport + Camera Matte-Box Polarizer
	bool polarizerEnabled = true;
	float polarizerAngleDeg = 90.0f;
	float polarizerMaxTransmittance = 1.0f;
	float polarizerMinTransmittance = 0.001f;
	float waterIor = 1.333f;
	float rayleighTurbidityDepol = 0.96f;

	// 3. Multi-Bounce Hardware RT Specular/Refractive Chain + ReSTIR Specular
	uint32_t rtWidth = 640u;
	uint32_t rtHeight = 360u;
	uint32_t rtMaxBounces = 3u;
	float rtRayBiasCm = 0.25f;
	float rtMaxRayDistanceCm = 50000.0f;
	float rtSpecularRoughnessCutoff = 0.35f;
	uint32_t rtRestirSpatialNeighbors = 4u;
	float rtRestirSpatialRadiusPx = 12.0f;
	uint32_t rtRestirTemporalMClamp = 16u;

	// 4. DoF- & Motion-Coupled VRS Classifier + Metal MTLRasterizationRateMap
	uint32_t vrsTileSizePx = kWoVrsTileSize;
	float lensFocalLengthMm = 85.0f;
	float lensFStop = 1.4f;
	float lensFocusDistanceCm = 250.0f;
	float lensSensorHeightMm = 24.0f;
	float vrsCoc2xThresholdPx = 4.0f;
	float vrsCoc4xThresholdPx = 8.0f;
	float vrsMotion2xThresholdPx = 6.0f;
	float vrsMotion4xThresholdPx = 14.0f;
	bool vrsEnableMetalRateMap = true;

	[[nodiscard]] static engine::core::ConfigResult<GlintPolarizedVrsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		GlintPolarizedVrsConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		cfg.screenWidth = r.requireUint( "screen_width", 64u, 3840u );
		cfg.screenHeight = r.requireUint( "screen_height", 64u, 2160u );

		cfg.glintBaseRoughness = r.requireFloat( "glint_base_roughness", kWoMinBaseRoughness, 1.0f );
		cfg.glintMicroRoughness = r.requireFloat( "glint_micro_roughness", kWoMinMicroRoughness, 0.5f );
		cfg.glintDensityPerUv = r.requireFloat( "glint_density_per_uv", 4.0f, 16384.0f );
		cfg.glintMaxLodLevels = r.requireUint( "glint_max_lod_levels", 2u, 20u );
		cfg.glintAnisotropy = r.requireFloat( "glint_anisotropy", -0.95f, 0.95f );

		cfg.polarizerEnabled = r.requireBool( "polarizer_enabled" );
		cfg.polarizerAngleDeg = r.requireFloat( "polarizer_angle_deg", 0.0f, 360.0f );
		cfg.polarizerMaxTransmittance = r.requireFloat( "polarizer_max_transmittance", 0.1f, 1.0f );
		cfg.polarizerMinTransmittance = r.requireFloat( "polarizer_min_transmittance", 0.0f, 0.5f );
		cfg.waterIor = r.requireFloat( "water_ior", 1.0f, 3.0f );
		cfg.rayleighTurbidityDepol = r.requireFloat( "rayleigh_turbidity_depol", 0.1f, 1.0f );

		cfg.rtWidth = r.requireUint( "rt_width", 32u, 3840u );
		cfg.rtHeight = r.requireUint( "rt_height", 32u, 2160u );
		cfg.rtMaxBounces = r.requireUint( "rt_max_bounces", 1u, 6u );
		cfg.rtRayBiasCm = r.requireFloat( "rt_ray_bias_cm", 0.01f, 10.0f );
		cfg.rtMaxRayDistanceCm = r.requireFloat( "rt_max_ray_distance_cm", 100.0f, 500000.0f );
		cfg.rtSpecularRoughnessCutoff = r.requireFloat( "rt_specular_roughness_cutoff", 0.01f, 1.0f );
		cfg.rtRestirSpatialNeighbors = r.requireUint( "rt_restir_spatial_neighbors", 0u, 8u );
		cfg.rtRestirSpatialRadiusPx = r.requireFloat( "rt_restir_spatial_radius_px", 1.0f, 64.0f );
		cfg.rtRestirTemporalMClamp = r.requireUint( "rt_restir_temporal_m_clamp", 1u, 128u );

		cfg.vrsTileSizePx = r.requireUint( "vrs_tile_size_px", kWoVrsTileSize, kWoVrsTileSize );
		cfg.lensFocalLengthMm = r.requireFloat( "lens_focal_length_mm", 12.0f, 600.0f );
		cfg.lensFStop = r.requireFloat( "lens_f_stop", 0.95f, 32.0f );
		cfg.lensFocusDistanceCm = r.requireFloat( "lens_focus_distance_cm", 20.0f, 50000.0f );
		cfg.lensSensorHeightMm = r.requireFloat( "lens_sensor_height_mm", 4.0f, 70.0f );
		cfg.vrsCoc2xThresholdPx = r.requireFloat( "vrs_coc_2x_threshold_px", 0.5f, 64.0f );
		cfg.vrsCoc4xThresholdPx = r.requireFloat( "vrs_coc_4x_threshold_px", 1.0f, 128.0f );
		cfg.vrsMotion2xThresholdPx = r.requireFloat( "vrs_motion_2x_threshold_px", 0.5f, 128.0f );
		cfg.vrsMotion4xThresholdPx = r.requireFloat( "vrs_motion_4x_threshold_px", 1.0f, 256.0f );
		cfg.vrsEnableMetalRateMap = r.requireBool( "vrs_enable_metal_rate_map" );

		if ( r.ok() && cfg.vrsCoc4xThresholdPx < cfg.vrsCoc2xThresholdPx ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "vrs_coc_4x_threshold_px",
					"vrs_coc_4x_threshold_px must be >= vrs_coc_2x_threshold_px" );
		}
		if ( r.ok() && cfg.vrsMotion4xThresholdPx < cfg.vrsMotion2xThresholdPx ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "vrs_motion_4x_threshold_px",
					"vrs_motion_4x_threshold_px must be >= vrs_motion_2x_threshold_px" );
		}
		if ( r.ok() && cfg.polarizerMinTransmittance >= cfg.polarizerMaxTransmittance ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "polarizer_min_transmittance",
					"polarizer_min_transmittance must be < polarizer_max_transmittance" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<GlintPolarizedVrsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<GlintPolarizedVrsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GlintPolarizedVrsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GlintPolarizedVrsConfig>( "Render/WaveOptics/GlintPolarizedVrs" );
	}
};

// Triangle mesh builder for Hardware RT multi-bounce specular/refractive scenes
struct RtSceneGeometry {
	std::vector<simd_float4> vertices{}; // xyz = world cm, w = 1
	std::vector<uint32_t> indices{};	 // 3 indices per triangle
	std::vector<RtTriangleMaterial> materials{};

	void addQuad( simd_float3 p0, simd_float3 p1, simd_float3 p2, simd_float3 p3, simd_float3 normal,
				  WoRtMaterialType type, simd_float3 albedo, float roughness, simd_float3 emissive,
				  float ior = 1.5f ) {
		const uint32_t base = uint32_t( vertices.size() );
		vertices.push_back( simd_make_float4( p0, 1.0f ) );
		vertices.push_back( simd_make_float4( p1, 1.0f ) );
		vertices.push_back( simd_make_float4( p2, 1.0f ) );
		vertices.push_back( simd_make_float4( p3, 1.0f ) );
		const simd_float3 n = simd_normalize( normal );
		RtTriangleMaterial mat{};
		mat.normalAndType = simd_make_float4( n, float( type ) );
		mat.albedoRoughness = simd_make_float4( albedo, roughness );
		mat.emissiveAndIor = simd_make_float4( emissive, ior );

		// Triangle 0: (0, 1, 2)
		indices.push_back( base + 0u );
		indices.push_back( base + 1u );
		indices.push_back( base + 2u );
		materials.push_back( mat );

		// Triangle 1: (0, 2, 3)
		indices.push_back( base + 0u );
		indices.push_back( base + 2u );
		indices.push_back( base + 3u );
		materials.push_back( mat );
	}

	uint32_t triangleCount() const noexcept { return uint32_t( materials.size() ); }
};

struct VrsRateMapReport {
	bool metalRateMapSupported = false;
	uint32_t screenWidth = 0u;
	uint32_t screenHeight = 0u;
	uint32_t physicalWidth = 0u;
	uint32_t physicalHeight = 0u;
	double metalPhysicalReduction = 1.0;
	double tileShadingReduction = 1.0;
	VrsStats stats{};
};

#ifdef __OBJC__

// ============================================================================
// GlintPolarizedVrsEngine: Unified Metal 3/4 Wave-Optics, RT & VRS Driver
// ============================================================================
class GlintPolarizedVrsEngine {
public:
	GlintPolarizedVrsEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const GlintPolarizedVrsConfig& cfg,
					 uint32_t maxGlintSamples = 65536u, std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "GlintPolarizedVrsEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		cfg_ = cfg;
		maxGlintSamples_ = std::max( maxGlintSamples, 64u );

		auto makePipe = [&]( NSString* name ) -> id<MTLComputePipelineState> {
			id<MTLFunction> fn = [lib newFunctionWithName:name];
			if ( fn == nil ) {
				setError( errorOut, std::string( "Missing Metal kernel: " ) + name.UTF8String );
				return nil;
			}
			NSError* err = nil;
			id<MTLComputePipelineState> pso = [device_ newComputePipelineStateWithFunction:fn error:&err];
			if ( pso == nil ) {
				setError( errorOut, std::string( "Pipeline failed for " ) + name.UTF8String + ": " +
										( err ? err.localizedDescription.UTF8String : "unknown" ) );
				return nil;
			}
			return pso;
		};

		psoGlint_ = makePipe( @"glintEvalKernel" );
		psoPolarized_ = makePipe( @"polarizedTransportKernel" );
		psoRtSpecular_ = makePipe( @"rtSpecularChainKernel" );
		psoRtRestir_ = makePipe( @"rtSpecularRestirReuseKernel" );
		psoVrsClassify_ = makePipe( @"vrsClassifyTilesKernel" );
		psoVrsShade_ = makePipe( @"vrsDeferredShadeKernel" );
		if ( psoGlint_ == nil || psoPolarized_ == nil || psoRtSpecular_ == nil || psoRtRestir_ == nil ||
			 psoVrsClassify_ == nil || psoVrsShade_ == nil ) {
			return false;
		}

		const MTLResourceOptions sharedOpts = MTLResourceStorageModeShared;

		// 1. Micro-facet glint test/batch buffers (glint BRDF itself needs 0 extra texture VRAM!)
		glintInBuf_ = [device_ newBufferWithLength:size_t( maxGlintSamples_ ) * sizeof( GlintEvalInput )
										   options:sharedOpts];
		glintOutBuf_ = [device_ newBufferWithLength:size_t( maxGlintSamples_ ) * sizeof( GlintEvalOutput )
											options:sharedOpts];

		// 2. Polarized Stokes-Mueller buffers + compact 2-channel RG8Snorm (q, u) polarization buffer!
		const size_t screenPx = size_t( cfg_.screenWidth ) * size_t( cfg_.screenHeight );
		polInBuf_ = [device_ newBufferWithLength:screenPx * sizeof( PolarizedSurfaceInput ) options:sharedOpts];
		polOutBuf_ = [device_ newBufferWithLength:screenPx * sizeof( PolarizedPixelResult ) options:sharedOpts];

		MTLTextureDescriptor* polDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRG8Snorm
															   width:cfg_.screenWidth
															  height:cfg_.screenHeight
														   mipmapped:NO];
		polDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		polDesc.storageMode = MTLStorageModePrivate;
		stokesQuTex_ = [device_ newTextureWithDescriptor:polDesc]; // 2 bytes/px!

		MTLTextureDescriptor* hdrDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:cfg_.screenWidth
															  height:cfg_.screenHeight
														   mipmapped:NO];
		hdrDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		hdrDesc.storageMode = MTLStorageModePrivate;
		polFilteredTex_ = [device_ newTextureWithDescriptor:hdrDesc];

		// 3. Hardware RT Specular Chain + ReSTIR Specular Reservoirs (2-buffer ping-pong + Pass-1 scratch for
		// race-free spatial reuse)
		const size_t rtPx = size_t( cfg_.rtWidth ) * size_t( cfg_.rtHeight );
		rtResBufA_ = [device_ newBufferWithLength:rtPx * sizeof( RtSpecularReservoir ) options:sharedOpts];
		rtResBufB_ = [device_ newBufferWithLength:rtPx * sizeof( RtSpecularReservoir ) options:sharedOpts];
		rtResScratchBuf_ = [device_ newBufferWithLength:rtPx * sizeof( RtSpecularReservoir )
												options:MTLResourceStorageModePrivate];
		rtOutLinearBuf_ = [device_ newBufferWithLength:rtPx * sizeof( simd_float4 ) options:sharedOpts];

		MTLTextureDescriptor* rtTexDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:cfg_.rtWidth
															  height:cfg_.rtHeight
														   mipmapped:NO];
		rtTexDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		rtTexDesc.storageMode = MTLStorageModePrivate;
		rtSpecularTex_ = [device_ newTextureWithDescriptor:rtTexDesc];

		// 4. DoF + Motion VRS Classifier buffers
		tilesX_ = ( cfg_.screenWidth + kWoVrsTileSize - 1u ) / kWoVrsTileSize;
		tilesY_ = ( cfg_.screenHeight + kWoVrsTileSize - 1u ) / kWoVrsTileSize;
		const size_t tileCount = size_t( tilesX_ ) * size_t( tilesY_ );
		vrsDepthMotionBuf_ = [device_ newBufferWithLength:screenPx * sizeof( simd_float4 ) options:sharedOpts];
		vrsTileRatesBuf_ = [device_ newBufferWithLength:tileCount * sizeof( uint8_t ) options:sharedOpts];
		vrsStatsBuf_ = [device_ newBufferWithLength:sizeof( VrsStats ) options:sharedOpts];
		vrsShadedTex_ = [device_ newTextureWithDescriptor:hdrDesc];

		if ( glintInBuf_ == nil || glintOutBuf_ == nil || polInBuf_ == nil || polOutBuf_ == nil ||
			 stokesQuTex_ == nil || polFilteredTex_ == nil || rtResBufA_ == nil || rtResBufB_ == nil ||
			 rtResScratchBuf_ == nil || rtOutLinearBuf_ == nil || rtSpecularTex_ == nil ||
			 vrsDepthMotionBuf_ == nil || vrsTileRatesBuf_ == nil || vrsStatsBuf_ == nil ||
			 vrsShadedTex_ == nil ) {
			setError( errorOut, "Failed allocating GlintPolarizedVrs Metal GPU resources" );
			return false;
		}
		return true;
	}

	// ---- 1. Micro-Facet Glint BRDF Evaluation (0 extra VRAM!) ----
	uint32_t uploadGlintInputs( std::span<const GlintEvalInput> inputs ) noexcept {
		const uint32_t n = std::min<uint32_t>( uint32_t( inputs.size() ), maxGlintSamples_ );
		if ( n > 0u ) {
			std::memcpy( glintInBuf_.contents, inputs.data(), size_t( n ) * sizeof( GlintEvalInput ) );
		}
		return n;
	}

	void encodeGlintEval( id<MTLCommandBuffer> cmd, uint32_t count ) {
		if ( count == 0u ) {
			return;
		}
		GlintUniforms u{};
		u.dims = simd_make_uint4( count, cfg_.glintMaxLodLevels, 0u, 0u );
		u.glintParams = simd_make_float4( cfg_.glintBaseRoughness, cfg_.glintMicroRoughness,
										  cfg_.glintDensityPerUv, cfg_.glintAnisotropy );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoGlint_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:glintInBuf_ offset:0u atIndex:1u];
		[enc setBuffer:glintOutBuf_ offset:0u atIndex:2u];
		[enc dispatchThreads:MTLSizeMake( count, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 256u, 1u, 1u )];
		[enc endEncoding];
	}

	std::span<const GlintEvalOutput> glintOutputs( uint32_t count ) const noexcept {
		return std::span<const GlintEvalOutput>( static_cast<const GlintEvalOutput*>( glintOutBuf_.contents ),
												 std::min( count, maxGlintSamples_ ) );
	}

	// ---- 2. Stokes-Mueller Polarized Light Transport & Matte-Box Polarizer ----
	void uploadPolarizedInputs( std::span<const PolarizedSurfaceInput> inputs ) noexcept {
		const size_t maxPx = size_t( cfg_.screenWidth ) * size_t( cfg_.screenHeight );
		const size_t n = std::min( inputs.size(), maxPx );
		if ( n > 0u ) {
			std::memcpy( polInBuf_.contents, inputs.data(), n * sizeof( PolarizedSurfaceInput ) );
		}
	}

	void encodePolarizedPass( id<MTLCommandBuffer> cmd, uint32_t width, uint32_t height, bool polarizerEnabled,
							  float polarizerAngleDeg, simd_float3 camRight, simd_float3 camUp,
							  simd_float3 sunDir, bool writeReadback = true ) {
		const uint32_t w = std::min( width, cfg_.screenWidth );
		const uint32_t h = std::min( height, cfg_.screenHeight );
		PolarizedUniforms u{};
		u.dimsAndFlags = simd_make_uint4( w, h, polarizerEnabled ? 1u : 0u, writeReadback ? 1u : 0u );
		u.camRightAndPol = simd_make_float4( simd_normalize( camRight ), polarizerAngleDeg * kWoDegToRad );
		u.camUpAndExt = simd_make_float4( simd_normalize( camUp ), cfg_.polarizerMaxTransmittance );
		u.sunDirAndMeta = simd_make_float4( simd_normalize( sunDir ), cfg_.polarizerMinTransmittance );
		u.optMeta = simd_make_float4( cfg_.waterIor, cfg_.rayleighTurbidityDepol, 0.0f, 0.0f );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoPolarized_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:polInBuf_ offset:0u atIndex:1u];
		[enc setBuffer:polOutBuf_ offset:0u atIndex:2u];
		[enc setTexture:stokesQuTex_ atIndex:0u];
		[enc setTexture:polFilteredTex_ atIndex:1u];
		[enc dispatchThreads:MTLSizeMake( w, h, 1u ) threadsPerThreadgroup:MTLSizeMake( 16u, 8u, 1u )];
		[enc endEncoding];
	}

	std::span<const PolarizedPixelResult> polarizedResults( uint32_t count ) const noexcept {
		const size_t maxPx = size_t( cfg_.screenWidth ) * size_t( cfg_.screenHeight );
		return std::span<const PolarizedPixelResult>(
			static_cast<const PolarizedPixelResult*>( polOutBuf_.contents ), std::min<size_t>( count, maxPx ) );
	}

	// ---- 3. Hardware RT Acceleration Structure Builder & Multi-Bounce Specular Chain ----
	bool buildRtAccelerationStructure( id<MTLCommandQueue> queue, const RtSceneGeometry& geom,
									   std::string* errorOut = nullptr ) {
		if ( ![device_ supportsRaytracing] ) {
			setError( errorOut, "Metal GPU device does not support Hardware Raytracing" );
			return false;
		}
		if ( geom.triangleCount() == 0u ) {
			setError( errorOut, "RT scene geometry must contain at least 1 triangle" );
			return false;
		}

		const MTLResourceOptions sharedOpts = MTLResourceStorageModeShared;
		rtVertexBuf_ = [device_ newBufferWithBytes:geom.vertices.data()
											length:geom.vertices.size() * sizeof( simd_float4 )
										   options:sharedOpts];
		rtIndexBuf_ = [device_ newBufferWithBytes:geom.indices.data()
										   length:geom.indices.size() * sizeof( uint32_t )
										  options:sharedOpts];
		rtMatBuf_ = [device_ newBufferWithBytes:geom.materials.data()
										 length:geom.materials.size() * sizeof( RtTriangleMaterial )
										options:sharedOpts];

		MTLAccelerationStructureTriangleGeometryDescriptor* triDesc =
			[MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
		triDesc.vertexBuffer = rtVertexBuf_;
		triDesc.vertexStride = sizeof( simd_float4 );
		triDesc.vertexFormat = MTLAttributeFormatFloat3;
		triDesc.indexBuffer = rtIndexBuf_;
		triDesc.indexType = MTLIndexTypeUInt32;
		triDesc.triangleCount = geom.triangleCount();
		triDesc.opaque = YES;

		MTLPrimitiveAccelerationStructureDescriptor* accelDesc =
			[MTLPrimitiveAccelerationStructureDescriptor descriptor];
		accelDesc.geometryDescriptors = @[ triDesc ];

		const MTLAccelerationStructureSizes sizes =
			[device_ accelerationStructureSizesWithDescriptor:accelDesc];
		rtAccel_ = [device_ newAccelerationStructureWithSize:sizes.accelerationStructureSize];
		id<MTLBuffer> scratch =
			[device_ newBufferWithLength:sizes.buildScratchBufferSize options:MTLResourceStorageModePrivate];
		if ( rtAccel_ == nil || scratch == nil ) {
			setError( errorOut, "Failed allocating MTLPrimitiveAccelerationStructure" );
			return false;
		}

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLAccelerationStructureCommandEncoder> enc = [cmd accelerationStructureCommandEncoder];
		[enc buildAccelerationStructure:rtAccel_
							 descriptor:accelDesc
						  scratchBuffer:scratch
					scratchBufferOffset:0u];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			setError( errorOut, "MTLPrimitiveAccelerationStructure build failed" );
			return false;
		}
		rtAccelBytes_ = sizes.accelerationStructureSize;
		return true;
	}

	void encodeRtSpecularChain( id<MTLCommandBuffer> cmd, simd_float3 camPosCm, simd_float3 camForward,
								simd_float3 camRight, simd_float3 camUp, float fovYDeg, uint32_t frameIdx,
								bool enableRestirReuse = true, bool writeLinearOut = true,
								id<MTLTexture> motionPxTex = nil ) {
		if ( rtAccel_ == nil ) {
			return;
		}
		const float tanHalfFov = std::tan( 0.5f * fovYDeg * kWoDegToRad );
		const float aspect = float( cfg_.rtWidth ) / float( std::max( cfg_.rtHeight, 1u ) );
		const simd_float3 fwdN = simd_normalize( camForward );
		const simd_float3 rightN = simd_normalize( camRight );
		const simd_float3 upN = simd_normalize( camUp );

		const simd_float4 curPosFov = simd_make_float4( camPosCm, tanHalfFov );
		const simd_float4 curFwdAsp = simd_make_float4( fwdN, aspect );
		const simd_float4 curRightPad = simd_make_float4( rightN, 0.0f );
		const simd_float4 curUpPad = simd_make_float4( upN, 0.0f );

		const bool hasMotionTex = ( motionPxTex != nil );
		auto vecChanged = []( simd_float4 a, simd_float4 b ) noexcept -> bool {
			return ( std::fabs( a.x - b.x ) > 1e-6f ) || ( std::fabs( a.y - b.y ) > 1e-6f ) ||
				   ( std::fabs( a.z - b.z ) > 1e-6f ) || ( std::fabs( a.w - b.w ) > 1e-6f );
		};
		const bool cameraMoved =
			( frameIdx > 0u ) && hasPrevRtCam_ &&
			( vecChanged( curPosFov, prevRtCam_.camPosFov ) || vecChanged( curFwdAsp, prevRtCam_.camForwardAsp ) ||
			  vecChanged( curRightPad, prevRtCam_.camRightPad ) || vecChanged( curUpPad, prevRtCam_.camUpPad ) );

		RtSpecularUniforms u{};
		const uint32_t bouncesAndFlags =
			( cfg_.rtMaxBounces & kWoRtBouncesMask ) | ( writeLinearOut ? kWoRtFlagWriteLinear : 0u ) |
			( hasMotionTex ? kWoRtFlagHasMotionTex : 0u ) |
			( ( !hasMotionTex && cameraMoved ) ? kWoRtFlagHasPrevCamera : 0u );
		u.dimsAndBounces = simd_make_uint4( cfg_.rtWidth, cfg_.rtHeight, bouncesAndFlags, frameIdx );
		u.camPosFov = curPosFov;
		u.camForwardAsp = curFwdAsp;
		u.camRightBias = simd_make_float4( rightN, cfg_.rtRayBiasCm );
		u.camUpMaxDist = simd_make_float4( upN, cfg_.rtMaxRayDistanceCm );
		u.restirParams =
			simd_make_float4( float( cfg_.rtRestirSpatialNeighbors ), cfg_.rtRestirSpatialRadiusPx,
							  float( cfg_.rtRestirTemporalMClamp ), cfg_.rtSpecularRoughnessCutoff );

		RtSpecularPrevCamera prevCam = hasPrevRtCam_ ? prevRtCam_ : RtSpecularPrevCamera{
			curPosFov, curFwdAsp, curRightPad, curUpPad
		};

		id<MTLBuffer> curRes = ( frameIdx & 1u ) == 0u ? rtResBufA_ : rtResBufB_;
		id<MTLBuffer> prevRes = ( frameIdx & 1u ) == 0u ? rtResBufB_ : rtResBufA_;
		id<MTLBuffer> pass1OutRes = enableRestirReuse ? rtResScratchBuf_ : curRes;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		// Pass 1: Multi-bounce Hardware RT Specular/Refractive Chain
		[enc setComputePipelineState:psoRtSpecular_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:rtMatBuf_ offset:0u atIndex:1u];
		[enc setBuffer:pass1OutRes offset:0u atIndex:2u];
		[enc setBuffer:rtOutLinearBuf_ offset:0u atIndex:3u];
		[enc setAccelerationStructure:rtAccel_ atBufferIndex:4u];
		[enc setTexture:rtSpecularTex_ atIndex:0u];
		[enc dispatchThreads:MTLSizeMake( cfg_.rtWidth, cfg_.rtHeight, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 8u, 1u )];

		// Pass 2: ReSTIR Specular Spatial + Temporal Reservoir Reuse (race-free src=scratch -> dst=curRes)
		if ( enableRestirReuse ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers | MTLBarrierScopeTextures];
			[enc setComputePipelineState:psoRtRestir_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0u];
			[enc setBuffer:pass1OutRes offset:0u atIndex:1u];
			[enc setBuffer:prevRes offset:0u atIndex:2u];
			[enc setBuffer:curRes offset:0u atIndex:3u];
			[enc setBuffer:rtOutLinearBuf_ offset:0u atIndex:4u];
			[enc setBytes:&prevCam length:sizeof( prevCam ) atIndex:5u];
			[enc setTexture:rtSpecularTex_ atIndex:0u];
			[enc setTexture:( hasMotionTex ? motionPxTex : stokesQuTex_ ) atIndex:1u];
			[enc dispatchThreads:MTLSizeMake( cfg_.rtWidth, cfg_.rtHeight, 1u )
				threadsPerThreadgroup:MTLSizeMake( 16u, 8u, 1u )];
		}
		[enc endEncoding];

		prevRtCam_.camPosFov = curPosFov;
		prevRtCam_.camForwardAsp = curFwdAsp;
		prevRtCam_.camRightPad = curRightPad;
		prevRtCam_.camUpPad = curUpPad;
		hasPrevRtCam_ = true;
	}

	std::span<const simd_float4> rtOutputSpan() const noexcept {
		return std::span<const simd_float4>( static_cast<const simd_float4*>( rtOutLinearBuf_.contents ),
											 size_t( cfg_.rtWidth ) * size_t( cfg_.rtHeight ) );
	}

	std::span<const RtSpecularReservoir> rtReservoirSpan( uint32_t frameIdx ) const noexcept {
		id<MTLBuffer> curRes = ( frameIdx & 1u ) == 0u ? rtResBufA_ : rtResBufB_;
		return std::span<const RtSpecularReservoir>( static_cast<const RtSpecularReservoir*>( curRes.contents ),
													 size_t( cfg_.rtWidth ) * size_t( cfg_.rtHeight ) );
	}

	// ---- 4. DoF- & Motion-Coupled VRS Classifier + Apple Metal MTLRasterizationRateMap ----
	// Input buffer element: float4(depthCm, motionDxPx, motionDyPx, validFlag)
	void uploadVrsDepthMotion( std::span<const simd_float4> depthMotion ) noexcept {
		const size_t maxPx = size_t( cfg_.screenWidth ) * size_t( cfg_.screenHeight );
		const size_t n = std::min( depthMotion.size(), maxPx );
		if ( n > 0u ) {
			std::memcpy( vrsDepthMotionBuf_.contents, depthMotion.data(), n * sizeof( simd_float4 ) );
		}
	}

	void encodeVrsClassify( id<MTLCommandBuffer> cmd ) {
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		blit.label = @"OrraVrsStatsClear";
		[blit fillBuffer:vrsStatsBuf_ range:NSMakeRange( 0u, sizeof( VrsStats ) ) value:0u];
		[blit endEncoding];

		VrsUniforms u{};
		u.dimsAndTiles = simd_make_uint4( cfg_.screenWidth, cfg_.screenHeight, tilesX_, tilesY_ );
		u.lensParams = simd_make_float4( cfg_.lensFocalLengthMm, cfg_.lensFStop, cfg_.lensFocusDistanceCm,
										 cfg_.lensSensorHeightMm );
		u.thresholds = simd_make_float4( cfg_.vrsCoc2xThresholdPx, cfg_.vrsCoc4xThresholdPx,
										 cfg_.vrsMotion2xThresholdPx, cfg_.vrsMotion4xThresholdPx );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoVrsClassify_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:vrsDepthMotionBuf_ offset:0u atIndex:1u];
		[enc setBuffer:vrsTileRatesBuf_ offset:0u atIndex:2u];
		[enc setBuffer:vrsStatsBuf_ offset:0u atIndex:3u];
		// One 16x16 threadgroup per 16x16 screen tile (256 threads/TG -> exact SIMD/TG min reduction!)
		[enc dispatchThreadgroups:MTLSizeMake( tilesX_, tilesY_, 1u )
			threadsPerThreadgroup:MTLSizeMake( kWoVrsTileSize, kWoVrsTileSize, 1u )];
		[enc endEncoding];
	}

	// Execute compute shading pass either with VRS tile map (useVrs=true) or full 1x1 baseline (useVrs=false)
	void encodeVrsShadingPass( id<MTLCommandBuffer> cmd, bool useVrs ) {
		VrsUniforms u{};
		u.dimsAndTiles = simd_make_uint4( cfg_.screenWidth, cfg_.screenHeight, tilesX_, tilesY_ );
		u.lensParams = simd_make_float4( useVrs ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f );
		u.thresholds = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoVrsShade_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:vrsDepthMotionBuf_ offset:0u atIndex:1u];
		[enc setBuffer:vrsTileRatesBuf_ offset:0u atIndex:2u];
		[enc setTexture:vrsShadedTex_ atIndex:0u];
		[enc dispatchThreadgroups:MTLSizeMake( tilesX_, tilesY_, 1u )
			threadsPerThreadgroup:MTLSizeMake( kWoVrsTileSize, kWoVrsTileSize, 1u )];
		[enc endEncoding];
	}

	// Build real Apple Metal `MTLRasterizationRateMap` from the GPU-classified 16x16 tile rates!
	VrsRateMapReport
	buildMetalRasterizationRateMap( id<MTLRasterizationRateMap> __autoreleasing* outMap = nil ) {
		VrsRateMapReport rep{};
		rep.screenWidth = cfg_.screenWidth;
		rep.screenHeight = cfg_.screenHeight;
		rep.physicalWidth = cfg_.screenWidth;
		rep.physicalHeight = cfg_.screenHeight;

		const VrsStats* st = static_cast<const VrsStats*>( vrsStatsBuf_.contents );
		rep.stats = *st;
		const double totalTiles = std::max( double( rep.stats.totalTiles ), 1.0 );
		// Effective shaded pixel work fraction: 1x1=1.0, 2x2=0.25, 4x4=0.0625
		const double workUnits = double( rep.stats.tiles1x1 ) * 1.0 + double( rep.stats.tiles2x2 ) * 0.25 +
								 double( rep.stats.tiles4x4 ) * 0.0625;
		rep.tileShadingReduction = totalTiles / std::max( workUnits, 1e-6 );

		const uint8_t* rates = static_cast<const uint8_t*>( vrsTileRatesBuf_.contents );

		// Derive conservative separable horizontal/vertical rates for Apple Metal's MTLRasterizationRateMap:
		// If ANY tile in a column/row is 1x1, that column/row stays at rate 1.0 (zero focal-zone loss!).
		std::vector<float> horizRates( tilesX_, 0.25f );
		std::vector<float> vertRates( tilesY_, 0.25f );
		auto rateToScale = []( uint8_t r ) noexcept -> float {
			if ( r == uint8_t( kWoVrsRate1x1 ) ) {
				return 1.0f;
			}
			if ( r == uint8_t( kWoVrsRate2x2 ) ) {
				return 0.5f;
			}
			return 0.25f;
		};
		for ( uint32_t ty = 0u; ty < tilesY_; ++ty ) {
			float rowMax = 0.25f;
			for ( uint32_t tx = 0u; tx < tilesX_; ++tx ) {
				const float s = rateToScale( rates[ty * tilesX_ + tx] );
				rowMax = std::max( rowMax, s );
				horizRates[tx] = std::max( horizRates[tx], s );
			}
			vertRates[ty] = rowMax;
		}

		rep.metalRateMapSupported =
			cfg_.vrsEnableMetalRateMap && [device_ supportsRasterizationRateMapWithLayerCount:1u];
		if ( rep.metalRateMapSupported ) {
			MTLRasterizationRateLayerDescriptor* layer = [[MTLRasterizationRateLayerDescriptor alloc]
				initWithSampleCount:MTLSizeMake( tilesX_, tilesY_, 1u )
						 horizontal:horizRates.data()
						   vertical:vertRates.data()];
			MTLRasterizationRateMapDescriptor* desc = [MTLRasterizationRateMapDescriptor
				rasterizationRateMapDescriptorWithScreenSize:MTLSizeMake( cfg_.screenWidth, cfg_.screenHeight,
																		  1u )];
			[desc setLayer:layer atIndex:0u];
			id<MTLRasterizationRateMap> rrm = [device_ newRasterizationRateMapWithDescriptor:desc];
			if ( rrm != nil ) {
				const MTLSize phys = [rrm physicalSizeForLayer:0u];
				rep.physicalWidth = uint32_t( phys.width );
				rep.physicalHeight = uint32_t( phys.height );
				const double screenArea = double( cfg_.screenWidth ) * double( cfg_.screenHeight );
				const double physArea = std::max( double( phys.width ) * double( phys.height ), 1.0 );
				rep.metalPhysicalReduction = screenArea / physArea;
				if ( outMap != nil ) {
					*outMap = rrm;
				}
			}
		}
		return rep;
	}

	std::span<const uint8_t> vrsTileRatesSpan() const noexcept {
		return std::span<const uint8_t>( static_cast<const uint8_t*>( vrsTileRatesBuf_.contents ),
										 size_t( tilesX_ ) * size_t( tilesY_ ) );
	}

	uint32_t tilesX() const noexcept { return tilesX_; }
	uint32_t tilesY() const noexcept { return tilesY_; }

	// Persistent GPU VRAM footprint of Wave-Optics + RT + VRS runtime state (excluding test readback staging):
	//   - Glints: 0 bytes!
	//   - Compact 2-channel RG8Snorm Stokes (q, u) buffer @ screenWidth x screenHeight: 2 B/px
	//   - RT Specular 2-buffer ReSTIR Reservoirs @ rtWidth x rtHeight (64 B/px total) + RT RGBA16F output +
	//   BLAS
	//   - VRS Tile Rate Map (1 B/tile)
	size_t runtimeVramBytes() const noexcept {
		const size_t polBytes = size_t( cfg_.screenWidth ) * size_t( cfg_.screenHeight ) * 2u; // RG8Snorm
		const size_t rtPx = size_t( cfg_.rtWidth ) * size_t( cfg_.rtHeight );
		const size_t rtResBytes = rtPx * sizeof( RtSpecularReservoir ) * 3u;
		const size_t rtTexBytes = rtPx * 8u; // RGBA16Float
		const size_t vrsBytes = size_t( tilesX_ ) * size_t( tilesY_ ) + sizeof( VrsStats );
		return polBytes + rtResBytes + rtTexBytes + rtAccelBytes_ + vrsBytes;
	}

private:
	static void setError( std::string* dst, const std::string& msg ) {
		if ( dst ) {
			*dst = msg;
		}
	}

	id<MTLDevice> device_ = nil;
	GlintPolarizedVrsConfig cfg_{};
	uint32_t maxGlintSamples_ = 0u;
	uint32_t tilesX_ = 0u;
	uint32_t tilesY_ = 0u;
	size_t rtAccelBytes_ = 0u;

	id<MTLComputePipelineState> psoGlint_ = nil;
	id<MTLComputePipelineState> psoPolarized_ = nil;
	id<MTLComputePipelineState> psoRtSpecular_ = nil;
	id<MTLComputePipelineState> psoRtRestir_ = nil;
	id<MTLComputePipelineState> psoVrsClassify_ = nil;
	id<MTLComputePipelineState> psoVrsShade_ = nil;

	id<MTLBuffer> glintInBuf_ = nil;
	id<MTLBuffer> glintOutBuf_ = nil;

	id<MTLBuffer> polInBuf_ = nil;
	id<MTLBuffer> polOutBuf_ = nil;
	id<MTLTexture> stokesQuTex_ = nil;
	id<MTLTexture> polFilteredTex_ = nil;

	id<MTLBuffer> rtVertexBuf_ = nil;
	id<MTLBuffer> rtIndexBuf_ = nil;
	id<MTLBuffer> rtMatBuf_ = nil;
	id<MTLAccelerationStructure> rtAccel_ = nil;
	id<MTLBuffer> rtResBufA_ = nil;
	id<MTLBuffer> rtResBufB_ = nil;
	id<MTLBuffer> rtResScratchBuf_ = nil;
	id<MTLBuffer> rtOutLinearBuf_ = nil;
	id<MTLTexture> rtSpecularTex_ = nil;

	id<MTLBuffer> vrsDepthMotionBuf_ = nil;
	id<MTLBuffer> vrsTileRatesBuf_ = nil;
	id<MTLBuffer> vrsStatsBuf_ = nil;
	id<MTLTexture> vrsShadedTex_ = nil;
	RtSpecularPrevCamera prevRtCam_{};
	bool hasPrevRtCam_ = false;
};

#endif // __OBJC__

} // namespace engine::render::wave_optics
