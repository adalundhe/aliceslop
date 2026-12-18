#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/RadianceCascades.h"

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

namespace engine::render::lighting {

// ============================================================================
// RadianceCascadesConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct RadianceCascadesConfig {
	uint32_t probeGridX = 128u;
	uint32_t probeGridY = 128u;
	uint32_t probeGridZ = 1u;
	uint32_t cascade0AngularDim = 4u;
	uint32_t numCascades = 5u;
	float cascade0RangeCm = 80.0f;
	simd_float3 worldOriginCm = { -1600.0f, -1600.0f, 0.0f };
	simd_float3 worldSpanCm = { 3200.0f, 3200.0f, 400.0f };
	uint32_t maxPrimitives = kRcMaxPrimitives;
	float multiBounceGain = 0.85f;
	bool enableBilinearFix = true;
	bool enableMultiBounce = true;

	[[nodiscard]] static engine::core::ConfigResult<RadianceCascadesConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		RadianceCascadesConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.probeGridX = r.requireUint( "probe_grid_x", 16u, 512u );
		cfg.probeGridY = r.requireUint( "probe_grid_y", 16u, 512u );
		cfg.probeGridZ = r.requireUint( "probe_grid_z", 1u, 16u );
		cfg.cascade0AngularDim = r.requireUint( "cascade0_angular_dim", 2u, 16u );
		cfg.numCascades = r.requireUint( "num_cascades", 1u, kRcMaxCascades );
		cfg.cascade0RangeCm = r.requireFloat( "cascade0_range_cm", 5.0f, 5000.0f );
		cfg.worldOriginCm = r.requireVec3As<simd_float3>( "world_origin_cm", -1e7f, 1e7f );
		cfg.worldSpanCm = r.requireVec3As<simd_float3>( "world_span_cm", 10.0f, 1e7f );
		cfg.maxPrimitives = r.requireUint( "max_primitives", 1u, kRcMaxPrimitives );
		cfg.multiBounceGain = r.requireFloat( "multi_bounce_gain", 0.0f, 0.98f );
		cfg.enableBilinearFix = r.requireBool( "enable_bilinear_fix" );
		cfg.enableMultiBounce = r.requireBool( "enable_multi_bounce" );

		if ( r.ok() ) {
			const uint32_t minDiv = 1u << ( cfg.numCascades - 1u );
			if ( ( cfg.probeGridX % minDiv ) != 0u || ( cfg.probeGridY % minDiv ) != 0u ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "probe_grid_x",
						"probe_grid_x and probe_grid_y must be divisible by 2^(num_cascades-1)" );
			}
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<RadianceCascadesConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<RadianceCascadesConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const RadianceCascadesConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<RadianceCascadesConfig>( "Render/Lighting/RadianceCascades" );
	}
};

// ============================================================================
// Primitive Builders (Shared CPU Helpers)
// ============================================================================
inline RcPrimitive makeRcBoxOccluder( simd_float3 centerCm, simd_float3 halfExtCm,
									  simd_float3 albedo = simd_float3{ 0.7f, 0.7f, 0.7f },
									  bool isDynamic = false ) noexcept {
	RcPrimitive p{};
	p.centerRadius = simd_make_float4( centerCm, 0.0f );
	p.halfExtentType = simd_make_float4( halfExtCm, static_cast<float>( kRcPrimBox ) );
	const uint32_t flags = kRcFlagOccluder | ( isDynamic ? kRcFlagDynamic : 0u );
	p.albedoFlags = simd_make_float4( albedo, static_cast<float>( flags ) );
	p.emissiveRough = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.8f );
	return p;
}

inline RcPrimitive makeRcEmissiveSphere( simd_float3 centerCm, float radiusCm, simd_float3 radianceRgb,
										 bool isDynamic = true ) noexcept {
	RcPrimitive p{};
	p.centerRadius = simd_make_float4( centerCm, radiusCm );
	p.halfExtentType = simd_make_float4( radiusCm, radiusCm, radiusCm, static_cast<float>( kRcPrimSphere ) );
	const uint32_t flags = kRcFlagEmissive | kRcFlagOccluder | ( isDynamic ? kRcFlagDynamic : 0u );
	p.albedoFlags = simd_make_float4( 0.0f, 0.0f, 0.0f, static_cast<float>( flags ) );
	p.emissiveRough = simd_make_float4( radianceRgb, 0.2f );
	return p;
}

inline RcPrimitive makeRcEmissiveBox( simd_float3 centerCm, simd_float3 halfExtCm, simd_float3 radianceRgb,
									  bool isDynamic = true ) noexcept {
	RcPrimitive p{};
	p.centerRadius = simd_make_float4( centerCm, 0.0f );
	p.halfExtentType = simd_make_float4( halfExtCm, static_cast<float>( kRcPrimBox ) );
	const uint32_t flags = kRcFlagEmissive | kRcFlagOccluder | ( isDynamic ? kRcFlagDynamic : 0u );
	p.albedoFlags = simd_make_float4( 0.0f, 0.0f, 0.0f, static_cast<float>( flags ) );
	p.emissiveRough = simd_make_float4( radianceRgb, 0.2f );
	return p;
}

inline RcPrimitive makeRcCapsuleOccluder( simd_float3 pointACm, simd_float3 pointBCm, float radiusCm,
										  simd_float3 albedo = simd_float3{ 0.6f, 0.6f, 0.6f } ) noexcept {
	RcPrimitive p{};
	p.centerRadius = simd_make_float4( pointACm, radiusCm );
	p.halfExtentType = simd_make_float4( pointBCm, static_cast<float>( kRcPrimCapsule ) );
	p.albedoFlags = simd_make_float4( albedo, static_cast<float>( kRcFlagOccluder ) );
	p.emissiveRough = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.7f );
	return p;
}

#ifdef __OBJC__

// ============================================================================
// RadianceCascadesEngine: Zero-Steady-State-Alloc Metal GPU Driver
//
// Pre-allocates TWO RGBA16F ping-pong cascade atlases + TWO RGBA16F diffuse
// feedback probe atlases + persistent primitive & query buffers.
// ============================================================================
class RadianceCascadesEngine {
public:
	RadianceCascadesEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const RadianceCascadesConfig& cfg,
					 uint32_t maxQueries = 4096u, std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "RadianceCascadesEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;
		maxQueries_ = std::max( maxQueries, 64u );

		if ( !buildPipeline( @"rcTraceAndMergeCascadeKernel", psoTraceMerge_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"rcResolveProbeIrradianceKernel", psoResolveProbe_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"rcEvaluateQueriesKernel", psoEvalQueries_, errorOut ) ) {
			return false;
		}

		const uint32_t atlasW = cfg_.probeGridX * cfg_.cascade0AngularDim;
		const uint32_t atlasH = cfg_.probeGridY * cfg_.cascade0AngularDim;
		const uint32_t slices = cfg_.probeGridZ;

		MTLTextureDescriptor* cascDesc = [MTLTextureDescriptor new];
		cascDesc.textureType = MTLTextureType2DArray;
		cascDesc.pixelFormat = MTLPixelFormatRGBA16Float;
		cascDesc.width = atlasW;
		cascDesc.height = atlasH;
		cascDesc.arrayLength = slices;
		cascDesc.mipmapLevelCount = 1u;
		cascDesc.storageMode = MTLStorageModePrivate;
		cascDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;

		for ( uint32_t i = 0u; i < 2u; ++i ) {
			cascadePingPong_[i] = [device_ newTextureWithDescriptor:cascDesc];
			if ( cascadePingPong_[i] == nil ) {
				setError( errorOut, "Failed to allocate Radiance Cascades ping-pong atlas" );
				return false;
			}
		}

		MTLTextureDescriptor* irradDesc = [MTLTextureDescriptor new];
		irradDesc.textureType = MTLTextureType2DArray;
		irradDesc.pixelFormat = MTLPixelFormatRGBA16Float;
		irradDesc.width = cfg_.probeGridX;
		irradDesc.height = cfg_.probeGridY;
		irradDesc.arrayLength = slices;
		irradDesc.mipmapLevelCount = 1u;
		irradDesc.storageMode = MTLStorageModePrivate;
		irradDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;

		for ( uint32_t i = 0u; i < 2u; ++i ) {
			irradPingPong_[i] = [device_ newTextureWithDescriptor:irradDesc];
			if ( irradPingPong_[i] == nil ) {
				setError( errorOut, "Failed to allocate Radiance Cascades irradiance feedback atlas" );
				return false;
			}
		}

		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		primBuf_ = [device_ newBufferWithLength:sizeof( RcPrimitive ) * cfg_.maxPrimitives options:shared];
		queryBuf_ = [device_ newBufferWithLength:sizeof( RcQuery ) * maxQueries_ options:shared];
		resultBuf_ = [device_ newBufferWithLength:sizeof( RcQueryResult ) * maxQueries_ options:shared];
		if ( !primBuf_ || !queryBuf_ || !resultBuf_ ) {
			setError( errorOut, "Failed to allocate Radiance Cascades persistent buffers" );
			return false;
		}

		// Exact GPU VRAM accounting (bytes)
		const size_t cascadeTexBytes = size_t( atlasW ) * size_t( atlasH ) * size_t( slices ) * 8u;
		const size_t irradTexBytes =
			size_t( cfg_.probeGridX ) * size_t( cfg_.probeGridY ) * size_t( slices ) * 8u;
		vramBytes_ = 2u * cascadeTexBytes + 2u * irradTexBytes + size_t( primBuf_.length );
		frameCount_ = 0u;
		activeCascadeSlot_ = 0u;
		activeIrradSlot_ = 0u;
		primCount_ = 0u;
		droppedQueries_ = 0ull;
		return true;
	}

	// Zero-allocation unified-memory primitive upload (call whenever emitters/destructible occluders change).
	uint32_t uploadPrimitives( std::span<const RcPrimitive> prims ) noexcept {
		const uint32_t n = static_cast<uint32_t>( std::min<size_t>( prims.size(), cfg_.maxPrimitives ) );
		if ( n > 0u && primBuf_ != nil ) {
			std::memcpy( primBuf_.contents, prims.data(), n * sizeof( RcPrimitive ) );
		}
		primCount_ = n;
		return n;
	}

	// Resets multi-bounce temporal history (e.g., on camera cut or test isolation).
	void resetMultiBounceHistory() noexcept { frameCount_ = 0u; }

	// Ensures persistent query/result buffers can hold at least `required` queries without silent drops.
	bool ensureQueryCapacity( uint32_t required ) {
		if ( required <= maxQueries_ && queryBuf_ != nil && resultBuf_ != nil ) {
			return true;
		}
		if ( device_ == nil ) {
			return false;
		}
		uint32_t nextCap = std::max( maxQueries_, 64u );
		while ( nextCap < required ) {
			if ( nextCap > ( UINT32_MAX / 2u ) ) {
				nextCap = required;
				break;
			}
			nextCap *= 2u;
		}
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		id<MTLBuffer> newQueryBuf =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( RcQuery ) options:shared];
		id<MTLBuffer> newResultBuf =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( RcQueryResult ) options:shared];
		if ( newQueryBuf == nil || newResultBuf == nil ) {
			return false;
		}
		queryBuf_ = newQueryBuf;
		resultBuf_ = newResultBuf;
		maxQueries_ = nextCap;
		return true;
	}

	// Encodes all cascades top-down (numCascades-1 down to 0) + Cascade-0 probe irradiance resolve
	// into an existing MTLComputeCommandEncoder so callers can fuse update + query passes in 1 encoder.
	void encodeUpdateIntoEncoder( id<MTLComputeCommandEncoder> enc,
								  simd_float3 skyZenithRgb = simd_float3{ 0.0f, 0.0f, 0.0f },
								  simd_float3 skyHorizonRgb = simd_float3{ 0.0f, 0.0f, 0.0f },
								  float skyIntensity = 0.0f, bool overrideBilinearFix = true,
								  bool overrideMultiBounce = true ) {
		if ( enc == nil ) {
			return;
		}

		const uint32_t atlasW = cfg_.probeGridX * cfg_.cascade0AngularDim;
		const uint32_t atlasH = cfg_.probeGridY * cfg_.cascade0AngularDim;
		const uint32_t slices = cfg_.probeGridZ;

		const uint32_t prevIrradSlot = activeIrradSlot_;
		const uint32_t nextIrradSlot = activeIrradSlot_ ^ 1u;

		uint32_t flags = kRcUniformNone;
		if ( cfg_.enableBilinearFix && overrideBilinearFix ) {
			flags |= kRcUniformBilinearFix;
		}
		if ( cfg_.enableMultiBounce && overrideMultiBounce ) {
			flags |= kRcUniformMultiBounce;
		}
		if ( skyIntensity > 0.0f ) {
			flags |= kRcUniformHasSky;
		}

		uint32_t readSlot = 0u;
		uint32_t writeSlot = 1u;

		[enc setComputePipelineState:psoTraceMerge_];
		[enc setBuffer:primBuf_ offset:0 atIndex:1];
		[enc setTexture:irradPingPong_[prevIrradSlot] atIndex:2];

		for ( int32_t c = int32_t( cfg_.numCascades ) - 1; c >= 0; --c ) {
			RcUniforms u{};
			u.worldOriginCm = simd_make_float4( cfg_.worldOriginCm, cfg_.cascade0RangeCm );
			u.worldSpanCm = simd_make_float4( cfg_.worldSpanCm, cfg_.multiBounceGain );
			u.baseGridMeta =
				simd_make_uint4( cfg_.probeGridX, cfg_.probeGridY, cfg_.probeGridZ, cfg_.cascade0AngularDim );
			u.cascadeMeta = simd_make_uint4( uint32_t( c ), cfg_.numCascades, primCount_, flags );
			u.skyZenithColor = simd_make_float4( skyZenithRgb, skyIntensity );
			u.skyHorizonColor = simd_make_float4( skyHorizonRgb, 2.0f );
			u.prevFeedbackMeta =
				simd_make_float4( ( frameCount_ > 0u ) ? 1.0f : 0.0f, 0.0f, float( frameCount_ ), 0.0f );

			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setTexture:cascadePingPong_[readSlot] atIndex:0];
			[enc setTexture:cascadePingPong_[writeSlot] atIndex:1];
			[enc dispatchThreadgroups:MTLSizeMake( ( atlasW + 15u ) / 16u, ( atlasH + 15u ) / 16u, slices )
				threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

			activeCascadeSlot_ = writeSlot;
			std::swap( readSlot, writeSlot );
		}

		// Resolve Cascade 0 -> per-probe omnidirectional diffuse irradiance atlas
		RcUniforms resolveU{};
		resolveU.worldOriginCm = simd_make_float4( cfg_.worldOriginCm, cfg_.cascade0RangeCm );
		resolveU.worldSpanCm = simd_make_float4( cfg_.worldSpanCm, cfg_.multiBounceGain );
		resolveU.baseGridMeta =
			simd_make_uint4( cfg_.probeGridX, cfg_.probeGridY, cfg_.probeGridZ, cfg_.cascade0AngularDim );
		resolveU.cascadeMeta = simd_make_uint4( 0u, cfg_.numCascades, primCount_, flags );
		resolveU.skyZenithColor = simd_make_float4( skyZenithRgb, skyIntensity );
		resolveU.skyHorizonColor = simd_make_float4( skyHorizonRgb, 2.0f );
		resolveU.prevFeedbackMeta = simd_make_float4( 1.0f, 0.0f, float( frameCount_ ), 0.0f );

		[enc setComputePipelineState:psoResolveProbe_];
		[enc setBytes:&resolveU length:sizeof( resolveU ) atIndex:0];
		[enc setTexture:cascadePingPong_[activeCascadeSlot_] atIndex:0];
		[enc setTexture:irradPingPong_[nextIrradSlot] atIndex:1];
		[enc dispatchThreads:MTLSizeMake( cfg_.probeGridX, cfg_.probeGridY, slices )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];

		activeIrradSlot_ = nextIrradSlot;
		++frameCount_;
	}

	// Encodes arbitrary world-space diffuse + glossy GI queries into an existing compute encoder.
	// Dynamically grows buffers when queries.size() > maxQueries_ and chunks large batches cleanly
	// inside the single encoder so ZERO queries are ever silently dropped!
	uint32_t encodeQueriesIntoEncoder( id<MTLComputeCommandEncoder> enc, std::span<const RcQuery> queries ) {
		if ( enc == nil || queries.empty() ) {
			return 0u;
		}
		const uint32_t total = static_cast<uint32_t>( std::min<size_t>( queries.size(), size_t( UINT32_MAX ) ) );
		if ( !ensureQueryCapacity( total ) ) {
			droppedQueries_ += total;
			return 0u;
		}
		std::memcpy( queryBuf_.contents, queries.data(), size_t( total ) * sizeof( RcQuery ) );

		RcUniforms u{};
		u.worldOriginCm = simd_make_float4( cfg_.worldOriginCm, cfg_.cascade0RangeCm );
		u.worldSpanCm = simd_make_float4( cfg_.worldSpanCm, cfg_.multiBounceGain );
		u.baseGridMeta =
			simd_make_uint4( cfg_.probeGridX, cfg_.probeGridY, cfg_.probeGridZ, cfg_.cascade0AngularDim );
		u.cascadeMeta = simd_make_uint4( 0u, cfg_.numCascades, primCount_, kRcUniformNone );

		[enc setComputePipelineState:psoEvalQueries_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:cascadePingPong_[activeCascadeSlot_] atIndex:0];

		// Chunk at 65,536 queries (3 MiB query / 2 MiB result, 256-byte offset-aligned) within ONE encoder.
		constexpr uint32_t kQueryChunkSize = 65536u;
		for ( uint32_t offset = 0u; offset < total; offset += kQueryChunkSize ) {
			const uint32_t chunkCount = std::min( kQueryChunkSize, total - offset );
			[enc setBuffer:queryBuf_ offset:size_t( offset ) * sizeof( RcQuery ) atIndex:1];
			[enc setBuffer:resultBuf_ offset:size_t( offset ) * sizeof( RcQueryResult ) atIndex:2];
			[enc setBytes:&chunkCount length:sizeof( chunkCount ) atIndex:3];
			[enc dispatchThreads:MTLSizeMake( chunkCount, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
		}
		return total;
	}

	// Encodes all cascades top-down (numCascades-1 down to 0) + Cascade-0 probe irradiance resolve.
	void encodeUpdate( id<MTLCommandBuffer> cmd, simd_float3 skyZenithRgb = simd_float3{ 0.0f, 0.0f, 0.0f },
					   simd_float3 skyHorizonRgb = simd_float3{ 0.0f, 0.0f, 0.0f }, float skyIntensity = 0.0f,
					   bool overrideBilinearFix = true, bool overrideMultiBounce = true ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"RadianceCascades.TraceAndMerge";
		encodeUpdateIntoEncoder( enc, skyZenithRgb, skyHorizonRgb, skyIntensity, overrideBilinearFix,
								 overrideMultiBounce );
		[enc endEncoding];
	}

	// Encodes arbitrary world-space diffuse + glossy GI queries against Cascade 0.
	// Dynamically resizes query/result buffers when queries.size() exceeds initial capacity (zero drops!).
	uint32_t encodeQueries( id<MTLCommandBuffer> cmd, std::span<const RcQuery> queries ) {
		if ( queries.empty() ) {
			return 0u;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			droppedQueries_ += queries.size();
			return 0u;
		}
		enc.label = @"RadianceCascades.EvaluateQueries";
		const uint32_t encoded = encodeQueriesIntoEncoder( enc, queries );
		[enc endEncoding];
		return encoded;
	}

	// Fused single-encoder path: traces all cascades, resolves Cascade-0 irradiance, inserts a texture
	// memoryBarrierWithScope, and evaluates all GI queries inside ONE MTLComputeCommandEncoder!
	uint32_t encodeUpdateAndQueries( id<MTLCommandBuffer> cmd, std::span<const RcQuery> queries,
									 simd_float3 skyZenithRgb = simd_float3{ 0.0f, 0.0f, 0.0f },
									 simd_float3 skyHorizonRgb = simd_float3{ 0.0f, 0.0f, 0.0f },
									 float skyIntensity = 0.0f, bool overrideBilinearFix = true,
									 bool overrideMultiBounce = true ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			droppedQueries_ += queries.size();
			return 0u;
		}
		enc.label = @"RadianceCascades.UpdateAndQueries";
		encodeUpdateIntoEncoder( enc, skyZenithRgb, skyHorizonRgb, skyIntensity, overrideBilinearFix,
								 overrideMultiBounce );
		uint32_t encoded = 0u;
		if ( !queries.empty() ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			encoded = encodeQueriesIntoEncoder( enc, queries );
		}
		[enc endEncoding];
		return encoded;
	}

	std::span<const RcQueryResult> queryResults( uint32_t count ) const noexcept {
		const uint32_t n = std::min( count, maxQueries_ );
		return std::span<const RcQueryResult>( static_cast<const RcQueryResult*>( resultBuf_.contents ), n );
	}

	id<MTLTexture> cascade0Texture() const noexcept { return cascadePingPong_[activeCascadeSlot_]; }
	id<MTLTexture> diffuseIrradianceTexture() const noexcept { return irradPingPong_[activeIrradSlot_]; }
	size_t vramBytes() const noexcept { return vramBytes_; }
	uint32_t queryCapacity() const noexcept { return maxQueries_; }
	uint64_t droppedQueryCount() const noexcept { return droppedQueries_; }
	const RadianceCascadesConfig& config() const noexcept { return cfg_; }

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
			setError( errorOut, "Missing RadianceCascades Metal function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to compile RadianceCascades pipeline", err );
			return false;
		}
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	RadianceCascadesConfig cfg_{};
	id<MTLComputePipelineState> psoTraceMerge_ = nil;
	id<MTLComputePipelineState> psoResolveProbe_ = nil;
	id<MTLComputePipelineState> psoEvalQueries_ = nil;

	std::array<id<MTLTexture>, 2> cascadePingPong_{};
	std::array<id<MTLTexture>, 2> irradPingPong_{};
	id<MTLBuffer> primBuf_ = nil;
	id<MTLBuffer> queryBuf_ = nil;
	id<MTLBuffer> resultBuf_ = nil;

	uint32_t maxQueries_ = 0u;
	uint32_t primCount_ = 0u;
	uint32_t activeCascadeSlot_ = 0u;
	uint32_t activeIrradSlot_ = 0u;
	uint32_t frameCount_ = 0u;
	size_t vramBytes_ = 0u;
	uint64_t droppedQueries_ = 0ull;
};

#endif // __OBJC__

} // namespace engine::render::lighting
