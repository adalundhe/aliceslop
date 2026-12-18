#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/VFX/GpuVfx.h"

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

namespace engine::vfx {

struct GpuVfxConfig {
	uint32_t defaultMaxParticles = kVfxDefaultMaxParticles;
	uint32_t maxEmitters = kVfxMaxEmitters;
	uint32_t maxRibbonPoints = kVfxMaxRibbonPoints;
	uint32_t maxDecals = kVfxMaxDecals;
	float defaultVelocityStretchScale = 0.002f;
	float defaultDecalRoughnessTarget = 0.4f;
	float defaultDecalRoughnessBlend = 0.5f;
	float defaultDecalNormalStrength = 0.5f;
	float decalFadeCosMin = 0.25f;
	float decalFadeCosMax = 0.65f;
	float decalEdgeSoftness = 0.15f;

	[[nodiscard]] static engine::core::ConfigResult<GpuVfxConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		GpuVfxConfig cfg{};
		cfg.defaultMaxParticles = r.requireUint( "default_max_particles", 1024u, 16777216u );
		cfg.maxEmitters = r.requireUint( "max_emitters", 1u, 4096u );
		cfg.maxRibbonPoints = r.requireUint( "max_ribbon_points", 4u, 65536u );
		cfg.maxDecals = r.requireUint( "max_decals", 1u, 65536u );
		cfg.defaultVelocityStretchScale = r.requireFloat( "default_velocity_stretch_scale", 0.0f, 1.0f );
		cfg.defaultDecalRoughnessTarget = r.requireFloat( "default_decal_roughness_target", 0.0f, 1.0f );
		cfg.defaultDecalRoughnessBlend = r.requireFloat( "default_decal_roughness_blend", 0.0f, 1.0f );
		cfg.defaultDecalNormalStrength = r.requireFloat( "default_decal_normal_strength", 0.0f, 2.0f );
		cfg.decalFadeCosMin = r.requireFloat( "decal_fade_cos_min", 0.0f, 1.0f );
		cfg.decalFadeCosMax = r.requireFloat( "decal_fade_cos_max", 0.0f, 1.0f );
		cfg.decalEdgeSoftness = r.requireFloat( "decal_edge_softness", 0.0f, 1.0f );
		if ( r.ok() && cfg.decalFadeCosMin > cfg.decalFadeCosMax ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "decal_fade_cos_max",
					"decal_fade_cos_max must be >= decal_fade_cos_min" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<GpuVfxConfig>( std::move( st ).error() );
		return engine::core::configOk<GpuVfxConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GpuVfxConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GpuVfxConfig>( "VFX/GpuVfx" );
	}
};

// ============================================================================
// CPU Helpers: Fixed-Capacity Ribbon Ring Buffer & OBB Decal Builder (0 allocs)
// ============================================================================
template <uint32_t kCapacity = kVfxMaxRibbonPoints> class RibbonTrailRing {
public:
	static_assert( kCapacity >= 2u );

	void reset() noexcept {
		head_ = 0u;
		count_ = 0u;
	}

	void pushPoint( simd_float3 posCm, float halfWidthCm, simd_float4 colorAlpha,
					simd_float3 velCmPerSec = simd_float3{ 0.0f, 0.0f, 0.0f } ) noexcept {
		const uint32_t writeIdx = ( head_ + count_ ) % kCapacity;
		RibbonSpinePoint pt{};
		pt.posWidth = simd_make_float4( posCm, halfWidthCm );
		pt.colorAlpha = colorAlpha;
		pt.velAge = simd_make_float4( velCmPerSec, 0.0f );
		points_[writeIdx] = pt;

		if ( count_ < kCapacity ) {
			++count_;
		} else {
			head_ = ( head_ + 1u ) % kCapacity;
		}
	}

	// Updates normalized [0..1] trail age across spine (0 = newest tip, 1 = oldest tail).
	void updateAges() noexcept {
		if ( count_ <= 1u ) {
			return;
		}
		const float inv = 1.0f / static_cast<float>( count_ - 1u );
		for ( uint32_t i = 0u; i < count_; ++i ) {
			const uint32_t idx = ( head_ + i ) % kCapacity;
			points_[idx].velAge.w = 1.0f - static_cast<float>( i ) * inv;
		}
	}

	std::span<const RibbonSpinePoint> rawRing() const noexcept { return points_; }
	uint32_t count() const noexcept { return count_; }
	uint32_t head() const noexcept { return head_; }
	uint32_t capacity() const noexcept { return kCapacity; }
	uint32_t outputVertexCount() const noexcept { return ( count_ >= 2u ) ? ( ( count_ - 1u ) * 6u ) : 0u; }

private:
	std::array<RibbonSpinePoint, kCapacity> points_{};
	uint32_t head_ = 0u;
	uint32_t count_ = 0u;
};

// Config-sized dynamic ribbon ring buffer (pre-allocated once at init, 0 steady-state allocs!).
class DynamicRibbonTrailRing {
public:
	explicit DynamicRibbonTrailRing( uint32_t capacity = kVfxMaxRibbonPoints ) { init( capacity ); }

	void init( uint32_t capacity ) {
		const uint32_t cap = std::clamp( capacity, 2u, 65536u );
		points_.assign( cap, RibbonSpinePoint{} );
		head_ = 0u;
		count_ = 0u;
	}

	void reset() noexcept {
		head_ = 0u;
		count_ = 0u;
	}

	void pushPoint( simd_float3 posCm, float halfWidthCm, simd_float4 colorAlpha,
					simd_float3 velCmPerSec = simd_float3{ 0.0f, 0.0f, 0.0f } ) noexcept {
		const uint32_t cap = uint32_t( points_.size() );
		if ( cap < 2u )
			return;
		const uint32_t writeIdx = ( head_ + count_ ) % cap;
		RibbonSpinePoint pt{};
		pt.posWidth = simd_make_float4( posCm, halfWidthCm );
		pt.colorAlpha = colorAlpha;
		pt.velAge = simd_make_float4( velCmPerSec, 0.0f );
		points_[writeIdx] = pt;

		if ( count_ < cap ) {
			++count_;
		} else {
			head_ = ( head_ + 1u ) % cap;
		}
	}

	void updateAges() noexcept {
		const uint32_t cap = uint32_t( points_.size() );
		if ( count_ <= 1u || cap < 2u ) {
			return;
		}
		const float inv = 1.0f / static_cast<float>( count_ - 1u );
		for ( uint32_t i = 0u; i < count_; ++i ) {
			const uint32_t idx = ( head_ + i ) % cap;
			points_[idx].velAge.w = 1.0f - static_cast<float>( i ) * inv;
		}
	}

	std::span<const RibbonSpinePoint> rawRing() const noexcept { return points_; }
	uint32_t count() const noexcept { return count_; }
	uint32_t head() const noexcept { return head_; }
	uint32_t capacity() const noexcept { return uint32_t( points_.size() ); }
	uint32_t outputVertexCount() const noexcept { return ( count_ >= 2u ) ? ( ( count_ - 1u ) * 6u ) : 0u; }

private:
	std::vector<RibbonSpinePoint> points_{};
	uint32_t head_ = 0u;
	uint32_t count_ = 0u;
};

// Constructs an oriented bounding box (OBB) ProjectedDecal from center, surface normal,
// tangent direction, and full box extents (width, height, projection depth in cm).
inline ProjectedDecal makeProjectedDecal( simd_float3 centerCm, simd_float3 surfaceNormal,
										  simd_float3 tangentHint, simd_float3 fullExtentsCm,
										  simd_float4 albedoAlpha, DecalStyle style = kDecalStyleScorch,
										  float roughnessTarget = 0.4f, float roughnessBlend = 0.5f,
										  float wetnessBoost = 0.0f, float normalStrength = 0.5f,
										  uint32_t materialMask = 0xFFFFFFFFu, float fadeCosMin = 0.25f,
										  float fadeCosMax = 0.65f, float edgeSoftness = 0.15f ) noexcept {
	const simd_float3 zAxis = simd_normalize( surfaceNormal );
	simd_float3 xAxis = tangentHint - zAxis * simd_dot( tangentHint, zAxis );
	if ( simd_length( xAxis ) < 1e-4f ) {
		const simd_float3 alt =
			( std::abs( zAxis.z ) > 0.9f ) ? simd_float3{ 1.0f, 0.0f, 0.0f } : simd_float3{ 0.0f, 0.0f, 1.0f };
		xAxis = simd_cross( alt, zAxis );
	}
	xAxis = simd_normalize( xAxis );
	const simd_float3 yAxis = simd_cross( zAxis, xAxis );

	const float sx = std::max( fullExtentsCm.x, 1e-3f );
	const float sy = std::max( fullExtentsCm.y, 1e-3f );
	const float sz = std::max( fullExtentsCm.z, 1e-3f );

	const simd_float4x4 decalToWorld =
		simd_matrix( simd_make_float4( xAxis * sx, 0.0f ), simd_make_float4( yAxis * sy, 0.0f ),
					 simd_make_float4( zAxis * sz, 0.0f ), simd_make_float4( centerCm, 1.0f ) );

	ProjectedDecal d{};
	d.decalToWorld = decalToWorld;
	d.worldToDecal = simd_inverse( decalToWorld );
	d.albedoAlpha = albedoAlpha;
	d.surfaceOverrides = simd_make_float4( roughnessTarget, roughnessBlend, wetnessBoost, normalStrength );
	d.fadeStyleParams = simd_make_float4( fadeCosMin, fadeCosMax, edgeSoftness, static_cast<float>( style ) );
	d.materialMask = materialMask;
	d.flags = kDecalFlagAffectAlbedo | kDecalFlagAffectNormal | kDecalFlagAffectRoughWet;
	return d;
}

inline ProjectedDecal makeProjectedDecal( const GpuVfxConfig& cfg, simd_float3 centerCm,
										  simd_float3 surfaceNormal, simd_float3 tangentHint,
										  simd_float3 fullExtentsCm, simd_float4 albedoAlpha,
										  DecalStyle style = kDecalStyleScorch, float wetnessBoost = 0.0f,
										  uint32_t materialMask = 0xFFFFFFFFu ) noexcept {
	return makeProjectedDecal( centerCm, surfaceNormal, tangentHint, fullExtentsCm, albedoAlpha, style,
							   cfg.defaultDecalRoughnessTarget, cfg.defaultDecalRoughnessBlend, wetnessBoost,
							   cfg.defaultDecalNormalStrength, materialMask, cfg.decalFadeCosMin,
							   cfg.decalFadeCosMax, cfg.decalEdgeSoftness );
}

#ifdef __OBJC__

// ============================================================================
// GpuVfxPipeline: Zero-Allocation Indirect Particles, Ribbons & Decals Host
// ============================================================================
class GpuVfxPipeline {
public:
	GpuVfxPipeline() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const GpuVfxConfig& cfg,
					 std::string* errorOut = nullptr ) {
		cfg_ = cfg;
		maxEmitters_ = std::max( 1u, cfg.maxEmitters );
		maxRibbonPoints_ = std::max( 4u, cfg.maxRibbonPoints );
		maxDecals_ = std::max( 1u, cfg.maxDecals );
		return initializeInternal( dev, lib, cfg.defaultMaxParticles, errorOut );
	}

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, uint32_t maxParticles = kVfxDefaultMaxParticles,
					 std::string* errorOut = nullptr ) {
		cfg_ = GpuVfxConfig{};
		cfg_.defaultMaxParticles = maxParticles;
		maxEmitters_ = kVfxMaxEmitters;
		maxRibbonPoints_ = kVfxMaxRibbonPoints;
		maxDecals_ = kVfxMaxDecals;
		return initializeInternal( dev, lib, maxParticles, errorOut );
	}

private:
	bool initializeInternal( id<MTLDevice> dev, id<MTLLibrary> lib, uint32_t maxParticles,
							 std::string* errorOut ) {
		if ( dev == nil || lib == nil || maxParticles == 0u ) {
			setError( errorOut, "GpuVfxPipeline requires valid Metal device, library, and capacity" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		maxParticles_ = maxParticles;
		pingPong_ = 0u;

		if ( !buildPipeline( @"vfxPrepStepKernel", psoPrepStep_, errorOut ) ||
			 !buildPipeline( @"vfxEmitKernel", psoEmit_, errorOut ) ||
			 !buildPipeline( @"vfxStepCompactKernel", psoStepCompact_, errorOut ) ||
			 !buildPipeline( @"vfxBuildRibbonKernel", psoBuildRibbon_, errorOut ) ||
			 !buildPipeline( @"decalProjectKernel", psoDecalProject_, errorOut ) ) {
			return false;
		}

		const MTLResourceOptions priv = MTLResourceStorageModePrivate;
		const MTLResourceOptions shared = MTLResourceStorageModeShared;

		for ( uint32_t i = 0u; i < 2u; ++i ) {
			particleBufs_[i] =
				[device_ newBufferWithLength:size_t( maxParticles_ ) * sizeof( GpuParticle ) options:priv];
			drawArgsBufs_[i] = [device_ newBufferWithLength:sizeof( VfxDrawIndirectArgs ) options:shared];
			if ( !particleBufs_[i] || !drawArgsBufs_[i] ) {
				setError( errorOut, "Failed to allocate GpuVfx particle ping-pong buffers" );
				return false;
			}
			VfxDrawIndirectArgs initArgs{ 6u, 0u, 0u, 0u };
			std::memcpy( drawArgsBufs_[i].contents, &initArgs, sizeof( initArgs ) );
		}

		dispatchArgsBuf_ = [device_ newBufferWithLength:sizeof( VfxDispatchIndirectArgs ) options:shared];
		emittersBuf_ = [device_ newBufferWithLength:sizeof( GpuParticleEmitter ) * maxEmitters_ options:shared];
		statsBuf_ = [device_ newBufferWithLength:sizeof( VfxSimStats ) options:shared];

		// Ribbon & decal buffers allocate lazily on first encodeBuildRibbon / encodeDeferredDecals
		// so particle-only workloads pay zero overhead.
		ribbonRingBuf_ = nil;
		ribbonVertexBuf_ = nil;
		ribbonBufCapacity_ = 0u;
		decalsBuf_ = nil;

		// Minimal 4x4 fallback depth texture when caller disables depth collision
		MTLTextureDescriptor* dDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
															   width:4u
															  height:4u
														   mipmapped:NO];
		dDesc.storageMode = MTLStorageModeShared;
		dDesc.usage = MTLTextureUsageShaderRead;
		dummyDepthTex_ = [device_ newTextureWithDescriptor:dDesc];
		if ( dummyDepthTex_ != nil ) {
			std::array<float, 16> zeros{};
			[dummyDepthTex_ replaceRegion:MTLRegionMake2D( 0, 0, 4, 4 )
							  mipmapLevel:0
								withBytes:zeros.data()
							  bytesPerRow:4u * sizeof( float )];
		}

		if ( !dispatchArgsBuf_ || !emittersBuf_ || !statsBuf_ || !dummyDepthTex_ ) {
			setError( errorOut, "Failed to allocate GpuVfx auxiliary buffers" );
			return false;
		}
		return true;
	}

public:
	void resetParticles() noexcept {
		pingPong_ = 0u;
		VfxDrawIndirectArgs zeroArgs{ 6u, 0u, 0u, 0u };
		for ( uint32_t i = 0u; i < 2u; ++i ) {
			if ( drawArgsBufs_[i] != nil ) {
				std::memcpy( drawArgsBufs_[i].contents, &zeroArgs, sizeof( zeroArgs ) );
			}
		}
	}

	// Encodes 100% GPU-driven Emit + Indirect Curl/Collision Step + SIMD Stream Compaction.
	void encodeParticleStep( id<MTLCommandBuffer> cmd, const VfxSimUniforms& baseUniforms,
							 std::span<const GpuParticleEmitter> emitters, id<MTLTexture> texDepth = nil ) {
		const uint32_t eCount = static_cast<uint32_t>( std::min<size_t>( emitters.size(), maxEmitters_ ) );
		uint32_t totalEmit = 0u;
		auto* dstEm = static_cast<GpuParticleEmitter*>( emittersBuf_.contents );
		for ( uint32_t i = 0u; i < eCount; ++i ) {
			GpuParticleEmitter e = emitters[i];
			e.baseOffset = totalEmit;
			totalEmit += e.spawnCount;
			dstEm[i] = e;
		}

		VfxSimUniforms u = baseUniforms;
		u.maxParticles = maxParticles_;
		u.emitTotalCount = totalEmit;
		u.emitterCount = eCount;
		u.depthCollideEnable = ( texDepth != nil && baseUniforms.depthCollideEnable != 0u ) ? 1u : 0u;

		const uint32_t srcIdx = pingPong_;
		const uint32_t dstIdx = pingPong_ ^ 1u;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"GpuVfx.IndirectParticles";

		// 1. Prepare indirect dispatch args & reset destination draw args
		[enc setComputePipelineState:psoPrepStep_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:drawArgsBufs_[srcIdx] offset:0 atIndex:1];
		[enc setBuffer:drawArgsBufs_[dstIdx] offset:0 atIndex:2];
		[enc setBuffer:dispatchArgsBuf_ offset:0 atIndex:3];
		[enc setBuffer:statsBuf_ offset:0 atIndex:4];
		[enc dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 1, 1, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// 2. Emit new particles into free tail slots of source buffer
		if ( totalEmit > 0u ) {
			[enc setComputePipelineState:psoEmit_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:emittersBuf_ offset:0 atIndex:1];
			[enc setBuffer:drawArgsBufs_[srcIdx] offset:0 atIndex:2];
			[enc setBuffer:particleBufs_[srcIdx] offset:0 atIndex:3];
			const uint32_t emitGroups = ( totalEmit + 255u ) / 256u;
			[enc dispatchThreadgroups:MTLSizeMake( emitGroups, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		}

		// 3. Indirect dispatch: Curl noise + depth collision + 256-wide SIMD stream compaction!
		[enc setComputePipelineState:psoStepCompact_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:dispatchArgsBuf_ offset:0 atIndex:1];
		[enc setBuffer:particleBufs_[srcIdx] offset:0 atIndex:2];
		[enc setBuffer:particleBufs_[dstIdx] offset:0 atIndex:3];
		[enc setBuffer:drawArgsBufs_[dstIdx] offset:0 atIndex:4];
		[enc setBuffer:statsBuf_ offset:0 atIndex:5];
		[enc setTexture:( texDepth != nil ? texDepth : dummyDepthTex_ ) atIndex:0];
		[enc dispatchThreadgroupsWithIndirectBuffer:dispatchArgsBuf_
							   indirectBufferOffset:0
							  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc endEncoding];

		pingPong_ = dstIdx;
	}

	// Encodes GPU view-aligned Catmull-Rom ribbon quad vertex expansion.
	// Linearizes the newest points chronologically so wrapped rings whose capacity exceeds
	// maxRibbonPoints_ never read across a truncated wrap boundary.
	template <typename RibbonT>
	void encodeBuildRibbon( id<MTLCommandBuffer> cmd, const RibbonT& ring, simd_float3 cameraPosCm,
							float velocityStretchScale = -1.0f ) {
		const auto raw = ring.rawRing();
		const uint32_t srcCap = static_cast<uint32_t>( raw.size() );
		const uint32_t srcCount = std::min( ring.count(), srcCap );
		if ( srcCount < 2u || srcCap < 2u ) {
			return;
		}
		const uint32_t needCap = std::min<uint32_t>( ring.capacity(), maxRibbonPoints_ );
		ensureRibbonBuffers( std::max( needCap, maxRibbonPoints_ ) );
		if ( ribbonRingBuf_ == nil || ribbonVertexBuf_ == nil || ribbonBufCapacity_ < 2u ) {
			return;
		}
		const uint32_t outCount = std::min( srcCount, ribbonBufCapacity_ );
		const uint32_t skipOldest = srcCount - outCount;
		auto* dst = static_cast<RibbonSpinePoint*>( ribbonRingBuf_.contents );
		for ( uint32_t i = 0u; i < outCount; ++i ) {
			const uint32_t srcIdx = ( ring.head() + skipOldest + i ) % srcCap;
			dst[i] = raw[srcIdx];
		}

		const float effectiveStretch =
			( velocityStretchScale < 0.0f ) ? cfg_.defaultVelocityStretchScale : velocityStretchScale;

		RibbonUniforms ru{};
		ru.cameraPosStretch = simd_make_float4( cameraPosCm, effectiveStretch );
		ru.pointCount = outCount;
		ru.ringCapacity = outCount;
		ru.ringHead = 0u;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"GpuVfx.RibbonBuilder";
		[enc setComputePipelineState:psoBuildRibbon_];
		[enc setBytes:&ru length:sizeof( ru ) atIndex:0];
		[enc setBuffer:ribbonRingBuf_ offset:0 atIndex:1];
		[enc setBuffer:ribbonVertexBuf_ offset:0 atIndex:2];
		const uint32_t segments = ru.pointCount - 1u;
		[enc dispatchThreads:MTLSizeMake( segments, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
		[enc endEncoding];
	}

	[[nodiscard]] ProjectedDecal makeDecal( simd_float3 centerCm, simd_float3 surfaceNormal,
											simd_float3 tangentHint, simd_float3 fullExtentsCm,
											simd_float4 albedoAlpha, DecalStyle style = kDecalStyleScorch,
											float wetnessBoost = 0.0f,
											uint32_t materialMask = 0xFFFFFFFFu ) const noexcept {
		return makeProjectedDecal( cfg_, centerCm, surfaceNormal, tangentHint, fullExtentsCm, albedoAlpha,
								   style, wetnessBoost, materialMask );
	}

	// Encodes Deferred OBB Projected Decals over G-Buffer textures.
	void encodeDeferredDecals( id<MTLCommandBuffer> cmd, const DecalUniforms& baseUniforms,
							   std::span<const ProjectedDecal> decals, id<MTLTexture> texDepth,
							   id<MTLTexture> inAlbedoMat, id<MTLTexture> inNormalRough,
							   id<MTLTexture> inWetness, id<MTLTexture> outAlbedoMat,
							   id<MTLTexture> outNormalRough, id<MTLTexture> outWetness ) {
		ensureDecalsBuffer();
		if ( decalsBuf_ == nil ) {
			return;
		}
		const uint32_t dCount = static_cast<uint32_t>( std::min<size_t>( decals.size(), maxDecals_ ) );
		if ( dCount > 0u ) {
			std::memcpy( decalsBuf_.contents, decals.data(), dCount * sizeof( ProjectedDecal ) );
		}
		DecalUniforms u = baseUniforms;
		u.decalCount = dCount;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"GpuVfx.DeferredDecals";
		[enc setComputePipelineState:psoDecalProject_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:decalsBuf_ offset:0 atIndex:1];
		[enc setTexture:texDepth atIndex:0];
		[enc setTexture:inAlbedoMat atIndex:1];
		[enc setTexture:inNormalRough atIndex:2];
		[enc setTexture:inWetness atIndex:3];
		[enc setTexture:outAlbedoMat atIndex:4];
		[enc setTexture:outNormalRough atIndex:5];
		[enc setTexture:outWetness atIndex:6];
		[enc dispatchThreadgroups:MTLSizeMake( ( u.width + 15u ) / 16u, ( u.height + 15u ) / 16u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];
	}

	VfxSimStats readStats() const noexcept {
		VfxSimStats s{};
		if ( statsBuf_ != nil ) {
			std::memcpy( &s, statsBuf_.contents, sizeof( s ) );
		}
		return s;
	}

	VfxDrawIndirectArgs readDrawArgs() const noexcept {
		VfxDrawIndirectArgs a{};
		if ( drawArgsBufs_[pingPong_] != nil ) {
			std::memcpy( &a, drawArgsBufs_[pingPong_].contents, sizeof( a ) );
		}
		return a;
	}

	id<MTLBuffer> activeParticleBuffer() const noexcept { return particleBufs_[pingPong_]; }
	id<MTLBuffer> activeDrawArgsBuffer() const noexcept { return drawArgsBufs_[pingPong_]; }
	id<MTLBuffer> ribbonVertexBuffer() const noexcept {
		ensureRibbonBuffers( maxRibbonPoints_ );
		return ribbonVertexBuf_;
	}
	uint32_t maxParticles() const noexcept { return maxParticles_; }
	uint32_t maxEmitters() const noexcept { return maxEmitters_; }
	uint32_t maxRibbonPoints() const noexcept { return maxRibbonPoints_; }
	uint32_t maxDecals() const noexcept { return maxDecals_; }
	const GpuVfxConfig& config() const noexcept { return cfg_; }

private:
	void ensureRibbonBuffers( uint32_t minCap ) const noexcept {
		if ( device_ == nil ) {
			return;
		}
		const uint32_t cap = std::max( 4u, minCap );
		if ( ribbonRingBuf_ == nil || ribbonVertexBuf_ == nil || ribbonBufCapacity_ < cap ) {
			ribbonRingBuf_ = [device_ newBufferWithLength:sizeof( RibbonSpinePoint ) * cap
												  options:MTLResourceStorageModeShared];
			ribbonVertexBuf_ = [device_ newBufferWithLength:sizeof( RibbonVertex ) * ( cap * 6u )
													options:MTLResourceStorageModeShared];
			ribbonBufCapacity_ = ( ribbonRingBuf_ != nil && ribbonVertexBuf_ != nil ) ? cap : 0u;
		}
	}

	void ensureDecalsBuffer() const noexcept {
		if ( device_ != nil && decalsBuf_ == nil ) {
			decalsBuf_ = [device_ newBufferWithLength:sizeof( ProjectedDecal ) * maxDecals_
											  options:MTLResourceStorageModeShared];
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
			setError( errorOut, "Missing GpuVfx Metal kernel" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to compile GpuVfx pipeline", err );
			return false;
		}
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	GpuVfxConfig cfg_{};
	uint32_t maxParticles_ = kVfxDefaultMaxParticles;
	uint32_t maxEmitters_ = kVfxMaxEmitters;
	uint32_t maxRibbonPoints_ = kVfxMaxRibbonPoints;
	uint32_t maxDecals_ = kVfxMaxDecals;
	uint32_t pingPong_ = 0u;

	id<MTLComputePipelineState> psoPrepStep_ = nil;
	id<MTLComputePipelineState> psoEmit_ = nil;
	id<MTLComputePipelineState> psoStepCompact_ = nil;
	id<MTLComputePipelineState> psoBuildRibbon_ = nil;
	id<MTLComputePipelineState> psoDecalProject_ = nil;

	std::array<id<MTLBuffer>, 2> particleBufs_{};
	std::array<id<MTLBuffer>, 2> drawArgsBufs_{};
	id<MTLBuffer> dispatchArgsBuf_ = nil;
	id<MTLBuffer> emittersBuf_ = nil;
	id<MTLBuffer> statsBuf_ = nil;
	mutable id<MTLBuffer> ribbonRingBuf_ = nil;
	mutable id<MTLBuffer> ribbonVertexBuf_ = nil;
	mutable uint32_t ribbonBufCapacity_ = 0u;
	mutable id<MTLBuffer> decalsBuf_ = nil;
	id<MTLTexture> dummyDepthTex_ = nil;
};

#endif // __OBJC__

} // namespace engine::vfx
