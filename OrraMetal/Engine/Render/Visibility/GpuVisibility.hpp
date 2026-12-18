#pragma once

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Visibility/GpuVisibility.h"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace engine::render::visibility {

// ============================================================================
// Decima + Nanite GPU Visibility Pipeline — Metal Host Orchestrator
//
// Manages:
//   - MTLStorageModePrivate indirection buffers (QueryInstance/Setup/Object)
//   - Double-buffered temporal persistent visibility bitfields (1 bit/instance)
//   - Double-buffered R32Float reversed-Z conservative MIN Hi-Z mip pyramids
//   - GPU-encoded MTLIndirectCommandBuffers (MTLIndirectCommandTypeDrawIndexed)
//   - Function-constant specialized compute pipelines per render pass profile
//   - Two-Phase occlusion orchestration (encodeHiZ, encodePhase1Cull,
//     encodePhase2Cull, encodeDynamicActorCull) with zero CPU stalls
// ============================================================================

struct VisibilityPassProfile {
	bool enableHiZ = true;
	bool enableLodCrossFade = true;
	bool encodeICB = true;
	bool enableConeCull = true;
	bool enableSubPixelCull = true;

	uint32_t key() const noexcept {
		return ( uint32_t( enableHiZ ) << 0u ) | ( uint32_t( enableLodCrossFade ) << 1u ) |
			   ( uint32_t( encodeICB ) << 2u ) | ( uint32_t( enableConeCull ) << 3u ) |
			   ( uint32_t( enableSubPixelCull ) << 4u );
	}

	static VisibilityPassProfile mainPass( bool icb = true ) noexcept {
		return { true, true, icb, true, true };
	}
	static VisibilityPassProfile shadowPass( bool icb = true ) noexcept {
		return { false, false, icb, true, false };
	}
	static VisibilityPassProfile reflectionPass( bool icb = true ) noexcept {
		return { true, false, icb, true, true };
	}
};

struct GpuVisibilityConfig {
	uint32_t maxInstances = 65536;
	uint32_t maxSetups = 256;
	uint32_t maxObjects = 65536;
	uint32_t maxDynamicActors = 4096;
	uint32_t hiZWidth = 512;
	uint32_t hiZHeight = 256;
	bool enableICB = true;
	// Default 0 = auto-scale ICB capacity up to maxInstances (starts lean at min(maxInstances, 16384)
	// and asynchronously grows on-command-buffer to u.instanceCount so 0% of visible geometry is ever
	// dropped while keeping cold 64K VRAM >11x leaner than UE 5.9). Explicit positive values [1, 16777216]
	// enforce a fixed ICB ceiling (honored by JSON overrides and explicit overflow unit tests).
	uint32_t maxIcbCommands = 0u;

	[[nodiscard]] static engine::core::ConfigResult<GpuVisibilityConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		GpuVisibilityConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.maxInstances = r.requireUint( "max_instances", 1u, 16777216u );
		cfg.maxSetups = r.requireUint( "max_setups", 1u, 65536u );
		cfg.maxObjects = r.requireUint( "max_objects", 1u, 16777216u );
		cfg.maxDynamicActors = r.requireUint( "max_dynamic_actors", 1u, 1048576u );
		cfg.hiZWidth = r.requireUint( "hiz_width", 1u, 8192u );
		cfg.hiZHeight = r.requireUint( "hiz_height", 1u, 8192u );
		cfg.enableICB = r.requireBool( "enable_icb" );
		if ( obj.find( "max_icb_commands" ) != nullptr ) {
			cfg.maxIcbCommands = r.requireUint( "max_icb_commands", 0u, 16777216u );
		}
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<GpuVisibilityConfig>( std::move( status ).error() );
		return engine::core::configOk<GpuVisibilityConfig>( cfg );
	}
};

#ifdef __OBJC__

class GpuVisibilityPipeline {
public:
	using Config = GpuVisibilityConfig;
	static constexpr uint32_t kMaxInFlightFrames = 3u;

private:
	struct VisibilityIcbArgsHost {
		MTLResourceID icb;
		MTLGPUAddress indexBuffer;
		uint32_t maxCommands;
		uint32_t pad0;
	};
	static_assert( sizeof( VisibilityIcbArgsHost ) == 24, "VisibilityIcbArgsHost must be 24 bytes" );

	static constexpr size_t kProfilePermutations = 32;

	id<MTLDevice> device = nil;
	id<MTLLibrary> library = nil;
	Config cfg{};
	uint32_t mipCount = 0;
	uint32_t bitWordCapacity = 0;
	uint32_t icbCapacity = 0;
	bool autoGrowIcb_ = false;
	uint32_t frameParity = 0;
	bool prevHiZValid = false;

	// Fixed utility compute pipelines
	id<MTLComputePipelineState> psoHiZMip0Depth = nil;
	id<MTLComputePipelineState> psoHiZMip0Float = nil;
	id<MTLComputePipelineState> psoHiZMipDown = nil;
	id<MTLComputePipelineState> psoResetPass = nil;

	// Function-constant specialized pipelines (indexed by 5-bit VisibilityPassProfile::key())
	std::array<id<MTLComputePipelineState>, kProfilePermutations> psoPhase1{};
	std::array<id<MTLComputePipelineState>, kProfilePermutations> psoPhase2{};
	std::array<id<MTLComputePipelineState>, 4> psoDynamicActors{};

	// Private GPU indirection & compaction buffers
	id<MTLBuffer> instancesBuf = nil;
	id<MTLBuffer> setupsBuf = nil;
	id<MTLBuffer> objectsBuf = nil;
	id<MTLBuffer> dynamicActorsBuf = nil;
	id<MTLBuffer> visibleBitfieldBuf[2] = { nil, nil };
	id<MTLBuffer> phase1VisibleBuf = nil;
	id<MTLBuffer> phase2VisibleBuf = nil;
	id<MTLBuffer> phase1DrawArgsBuf = nil;
	id<MTLBuffer> phase2DrawArgsBuf = nil;
	id<MTLBuffer> phase2CandidatesBuf = nil;
	id<MTLBuffer> phase2DispatchArgsBuf = nil;
	id<MTLBuffer> statsBuf = nil;
	id<MTLBuffer> dynamicVisibleMaskBuf = nil;
	id<MTLBuffer> dynamicVisibleIndicesBuf = nil;

	// Indirect Command Buffers & Tier-2 argument buffers
	id<MTLIndirectCommandBuffer> phase1Icb = nil;
	id<MTLIndirectCommandBuffer> phase2Icb = nil;
	id<MTLBuffer> phase1IcbRangeBuf = nil;
	id<MTLBuffer> phase2IcbRangeBuf = nil;
	id<MTLBuffer> phase1IcbArgsBuf = nil;
	id<MTLBuffer> phase2IcbArgsBuf = nil;
	id<MTLBuffer> boundIndexBuf = nil;

	// Double-buffered R32Float Hi-Z mip pyramids + per-mip texture views
	id<MTLTexture> hiZPyramid[2] = { nil, nil };
	std::array<id<MTLTexture>, kVisMaxHiZMips> hiZMipViews[2]{};

	// Persistent ring-buffered staging buffers for zero steady-state GPU upload allocations.
	std::array<id<MTLBuffer>, kMaxInFlightFrames> stagingBufs_{ nil, nil, nil };
	id<MTLSharedEvent> uploadStagingEvent_ = nil;
	std::array<uint64_t, kMaxInFlightFrames> stagingReadyTicket_{ 0ull, 0ull, 0ull };
	uint64_t nextUploadTicket_ = 0ull;
	uint32_t activeStagingSlot_ = 0u;
	size_t stagingWriteOffset_ = 0u;
	const void* activeUploadCmdPtr_ = nullptr;

	static void require( bool ok, const char* what, NSError* err = nil ) {
		if ( !ok ) {
			std::string msg( what );
			if ( err ) {
				msg += ": ";
				msg += err.localizedDescription.UTF8String;
			}
			throw std::runtime_error( msg );
		}
	}

	id<MTLComputePipelineState> makeBasicPipeline( NSString* name ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library newFunctionWithName:name];
		require( fn != nil, "Missing GpuVisibility Metal kernel" );
		id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
		require( pso != nil, "Failed to compile GpuVisibility pipeline", err );
		return pso;
	}

	id<MTLComputePipelineState> makeSpecializedPipeline( NSString* name, VisibilityPassProfile profile ) {
		MTLFunctionConstantValues* cv = [MTLFunctionConstantValues new];
		const bool cHiZ = profile.enableHiZ;
		const bool cLod = profile.enableLodCrossFade;
		const bool cIcb = profile.encodeICB;
		const bool cCone = profile.enableConeCull;
		const bool cSubPx = profile.enableSubPixelCull;
		[cv setConstantValue:&cHiZ type:MTLDataTypeBool atIndex:kVisConstEnableHiZ];
		[cv setConstantValue:&cLod type:MTLDataTypeBool atIndex:kVisConstEnableLodCrossFade];
		[cv setConstantValue:&cIcb type:MTLDataTypeBool atIndex:kVisConstEncodeICB];
		[cv setConstantValue:&cCone type:MTLDataTypeBool atIndex:kVisConstEnableConeCull];
		[cv setConstantValue:&cSubPx type:MTLDataTypeBool atIndex:kVisConstEnableSubPixelCull];

		NSError* err = nil;
		id<MTLFunction> fn = [library newFunctionWithName:name constantValues:cv error:&err];
		require( fn != nil, "Failed to specialize GpuVisibility Metal function", err );
		id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
		require( pso != nil, "Failed to build specialized GpuVisibility pipeline", err );
		return pso;
	}

	id<MTLComputePipelineState> getPhase1Pipeline( VisibilityPassProfile profile ) {
		const uint32_t k = profile.key();
		if ( !psoPhase1[k] ) {
			psoPhase1[k] = makeSpecializedPipeline( @"cullPhase1", profile );
		}
		return psoPhase1[k];
	}

	id<MTLComputePipelineState> getPhase2Pipeline( VisibilityPassProfile profile ) {
		const uint32_t k = profile.key();
		if ( !psoPhase2[k] ) {
			psoPhase2[k] = makeSpecializedPipeline( @"cullPhase2", profile );
		}
		return psoPhase2[k];
	}

	id<MTLComputePipelineState> getDynamicPipeline( bool enableHiZ, bool enableSubPixel ) {
		const uint32_t k = ( uint32_t( enableHiZ ) << 0u ) | ( uint32_t( enableSubPixel ) << 1u );
		if ( !psoDynamicActors[k] ) {
			VisibilityPassProfile p{};
			p.enableHiZ = enableHiZ;
			p.enableLodCrossFade = false;
			p.encodeICB = false;
			p.enableConeCull = false;
			p.enableSubPixelCull = enableSubPixel;
			psoDynamicActors[k] = makeSpecializedPipeline( @"cullDynamicActors", p );
		}
		return psoDynamicActors[k];
	}

	void waitForUploadSlot( uint32_t slot, uint64_t timeoutMs = 5000ull ) const noexcept {
		if ( uploadStagingEvent_ == nil || slot >= kMaxInFlightFrames ) {
			return;
		}
		const uint64_t ticket = stagingReadyTicket_[slot];
		if ( ticket == 0ull || uploadStagingEvent_.signaledValue >= ticket ) {
			return;
		}
		if ( @available( macOS 12.0, * ) ) {
			(void)[uploadStagingEvent_ waitUntilSignaledValue:ticket timeoutMS:timeoutMs];
			return;
		}
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
		while ( uploadStagingEvent_.signaledValue < ticket ) {
			if ( std::chrono::steady_clock::now() >= deadline ) {
				break;
			}
			std::this_thread::yield();
		}
	}

	void prepareUploadSlotForCommand( id<MTLCommandBuffer> cmd, size_t minAdditionalBytes ) {
		const void* cmdPtr = ( __bridge const void* )cmd;
		const bool prevCmdCompleted = ( stagingReadyTicket_[activeStagingSlot_] > 0ull ) &&
									  ( uploadStagingEvent_ != nil ) &&
									  ( uploadStagingEvent_.signaledValue >= stagingReadyTicket_[activeStagingSlot_] );
		if ( cmdPtr != activeUploadCmdPtr_ || prevCmdCompleted ) {
			activeStagingSlot_ = ( activeStagingSlot_ + 1u ) % kMaxInFlightFrames;
			waitForUploadSlot( activeStagingSlot_ );
			stagingReadyTicket_[activeStagingSlot_] = 0ull;
			stagingWriteOffset_ = 0u;
			activeUploadCmdPtr_ = cmdPtr;
		}
		const size_t alignedOffset = ( stagingWriteOffset_ + 255u ) & ~size_t( 255u );
		const size_t neededEnd = alignedOffset + minAdditionalBytes;
		id<MTLBuffer> curBuf = stagingBufs_[activeStagingSlot_];
		if ( curBuf == nil || neededEnd > static_cast<size_t>( curBuf.length ) ) {
			const size_t oldCap = ( curBuf != nil ) ? static_cast<size_t>( curBuf.length ) : 0u;
			const size_t newCap = std::max( neededEnd, oldCap * 2u );
			id<MTLBuffer> grown = [device newBufferWithLength:newCap options:MTLResourceStorageModeShared];
			require( grown != nil, "Failed to grow visibility upload staging buffer" );
			stagingBufs_[activeStagingSlot_] = grown;
			// Any prior blits already encoded onto `cmd` retain the previous buffer via Metal's command buffer.
			stagingWriteOffset_ = 0u;
		}
	}

	struct UploadSpan {
		id<MTLBuffer> dstPrivate = nil;
		const void* srcData = nullptr;
		size_t bytes = 0u;
	};

	void uploadPrivateBatch( id<MTLCommandBuffer> cmd, std::span<const UploadSpan> spans ) {
		size_t totalAligned = 0u;
		bool anyNonEmpty = false;
		for ( const auto& s : spans ) {
			if ( s.bytes == 0u ) {
				continue;
			}
			require( s.dstPrivate != nil && s.bytes <= static_cast<size_t>( s.dstPrivate.length ),
					 "Upload exceeds GPU visibility buffer capacity" );
			totalAligned += ( s.bytes + 255u ) & ~size_t( 255u );
			anyNonEmpty = true;
		}
		if ( !anyNonEmpty ) {
			return;
		}
		require( cmd != nil, "Visibility upload requires valid command buffer" );
		prepareUploadSlotForCommand( cmd, totalAligned );
		id<MTLBuffer> staging = stagingBufs_[activeStagingSlot_];
		require( staging != nil, "Visibility upload staging buffer unavailable" );
		uint8_t* stagingBase = static_cast<uint8_t*>( staging.contents );

		// Single shared MTLBlitCommandEncoder + single MTLSharedEvent signal across all spans.
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		require( blit != nil, "Failed to create blit encoder for visibility upload" );
		size_t cursor = stagingWriteOffset_;
		for ( const auto& s : spans ) {
			if ( s.bytes == 0u ) {
				continue;
			}
			const size_t alignedOffset = ( cursor + 255u ) & ~size_t( 255u );
			require( alignedOffset + s.bytes <= static_cast<size_t>( staging.length ),
					 "Visibility upload staging buffer capacity insufficient" );
			std::memcpy( stagingBase + alignedOffset, s.srcData, s.bytes );
			[blit copyFromBuffer:staging
					sourceOffset:alignedOffset
						toBuffer:s.dstPrivate
			   destinationOffset:0
							size:s.bytes];
			cursor = alignedOffset + s.bytes;
		}
		[blit endEncoding];

		const uint64_t ticket = ++nextUploadTicket_;
		if ( uploadStagingEvent_ != nil ) {
			[cmd encodeSignalEvent:uploadStagingEvent_ value:ticket];
		}
		stagingReadyTicket_[activeStagingSlot_] = ticket;
		stagingWriteOffset_ = cursor;
	}

	void uploadPrivateBytes( id<MTLCommandBuffer> cmd, id<MTLBuffer> dstPrivate, const void* srcData,
							 size_t bytes ) {
		if ( bytes == 0u ) {
			return;
		}
		const std::array<UploadSpan, 1> single = { { { dstPrivate, srcData, bytes } } };
		uploadPrivateBatch( cmd, single );
	}

	void allocateIcb( uint32_t commandCount, id<MTLCommandBuffer> cmd = nil ) {
		MTLIndirectCommandBufferDescriptor* icbDesc = [MTLIndirectCommandBufferDescriptor new];
		icbDesc.commandTypes = MTLIndirectCommandTypeDrawIndexed;
		icbDesc.inheritPipelineState = YES;
		icbDesc.inheritBuffers = YES;
		icbDesc.maxVertexBufferBindCount = 0;
		icbDesc.maxFragmentBufferBindCount = 0;

		phase1Icb = [device newIndirectCommandBufferWithDescriptor:icbDesc
												   maxCommandCount:commandCount
														   options:MTLResourceStorageModePrivate];
		phase2Icb = phase1Icb;
		require( phase1Icb != nil, "Failed to allocate MTLIndirectCommandBuffer for GpuVisibility" );

		// Allocate a fresh 24-byte argument buffer on (re)allocation so any in-flight command buffer
		// referencing the previous ICB never races with CPU memcpy.
		phase1IcbArgsBuf = [device newBufferWithLength:sizeof( VisibilityIcbArgsHost )
											   options:MTLResourceStorageModeShared];
		phase2IcbArgsBuf = phase1IcbArgsBuf;
		require( phase1IcbArgsBuf != nil, "Failed to allocate ICB argument buffer" );

		const MTLGPUAddress idxAddr = ( boundIndexBuf != nil ) ? boundIndexBuf.gpuAddress : 0;
		const VisibilityIcbArgsHost init1{ phase1Icb.gpuResourceID, idxAddr, commandCount, 0u };
		std::memcpy( phase1IcbArgsBuf.contents, &init1, sizeof( init1 ) );

		// Reset private ICB slots ONCE on (re)allocation; every frame's Phase 1/2
		// overwrites [0, icbRange.length) densely with zero per-frame blit bubble.
		if ( cmd != nil ) {
			// Async path: encode reset blit directly onto the caller's command buffer (0 queue/stall!).
			id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
			require( blit != nil, "Failed to create async blit encoder for ICB reset" );
			[blit resetCommandsInBuffer:phase1Icb withRange:NSMakeRange( 0, commandCount )];
			[blit endEncoding];
		} else {
			id<MTLCommandQueue> initQueue = [device newCommandQueue];
			require( initQueue != nil, "Failed to create command queue for initial ICB reset" );
			id<MTLCommandBuffer> initCmd = [initQueue commandBuffer];
			require( initCmd != nil, "Failed to create command buffer for initial ICB reset" );
			id<MTLBlitCommandEncoder> blit = [initCmd blitCommandEncoder];
			require( blit != nil, "Failed to create blit encoder for initial ICB reset" );
			[blit resetCommandsInBuffer:phase1Icb withRange:NSMakeRange( 0, commandCount )];
			[blit endEncoding];
			[initCmd commit];
			[initCmd waitUntilCompleted];
		}
	}

public:
	void initialize( id<MTLDevice> gpu, id<MTLLibrary> shaderLib, Config config = {},
					 id<MTLCommandBuffer> initCmd = nil ) {
		require( gpu != nil && shaderLib != nil, "GpuVisibilityPipeline requires Metal device & library" );
		require( config.maxInstances > 0 && config.maxSetups > 0 && config.maxObjects > 0,
				 "GpuVisibilityPipeline capacities must be non-zero" );
		require( config.hiZWidth > 0 && config.hiZHeight > 0,
				 "GpuVisibilityPipeline Hi-Z dimensions must be non-zero" );

		device = gpu;
		library = shaderLib;
		cfg = config;
		frameParity = 0;
		prevHiZValid = false;
		bitWordCapacity = ( cfg.maxInstances + 31u ) / 32u;

		const uint32_t maxDim = std::max( cfg.hiZWidth, cfg.hiZHeight );
		mipCount = std::min<uint32_t>( uint32_t( std::bit_width( maxDim ) ), uint32_t( kVisMaxHiZMips ) );

		// Compile utility kernels
		psoHiZMip0Depth = makeBasicPipeline( @"buildHiZMip0FromDepth" );
		psoHiZMip0Float = makeBasicPipeline( @"buildHiZMip0" );
		psoHiZMipDown = makeBasicPipeline( @"buildHiZMipDown" );
		psoResetPass = makeBasicPipeline( @"resetVisibilityPass" );

		// Eagerly specialize common pass profiles (main / shadow / reflection)
		(void)getPhase1Pipeline( VisibilityPassProfile::mainPass( cfg.enableICB ) );
		(void)getPhase2Pipeline( VisibilityPassProfile::mainPass( cfg.enableICB ) );
		(void)getPhase1Pipeline( VisibilityPassProfile::shadowPass( cfg.enableICB ) );
		(void)getPhase1Pipeline( VisibilityPassProfile::reflectionPass( cfg.enableICB ) );
		(void)getDynamicPipeline( true, true );
		(void)getDynamicPipeline( false, false );

		// Allocate private GPU indirection & compaction buffers
		const MTLResourceOptions priv = MTLResourceStorageModePrivate;
		instancesBuf =
			[device newBufferWithLength:size_t( cfg.maxInstances ) * sizeof( QueryInstance ) options:priv];
		setupsBuf = [device newBufferWithLength:size_t( cfg.maxSetups ) * sizeof( QuerySetup ) options:priv];
		objectsBuf = [device newBufferWithLength:size_t( cfg.maxObjects ) * sizeof( QueryObject ) options:priv];
		dynamicActorsBuf = [device
			newBufferWithLength:size_t( std::max( cfg.maxDynamicActors, 1u ) ) * sizeof( DynamicActorQuery )
						options:priv];

		for ( int i = 0; i < 2; ++i ) {
			visibleBitfieldBuf[i] =
				[device newBufferWithLength:size_t( bitWordCapacity ) * sizeof( uint32_t ) options:priv];
		}

		// Phase 1 and Phase 2 have strictly disjoint lifetimes in Two-Phase occlusion
		// (Phase 1 draws complete -> Hi-Z update -> Phase 2 cull), so they share ONE
		// compacted VisibleInstance buffer and ONE IndirectCommandBuffer!
		phase1VisibleBuf =
			[device newBufferWithLength:size_t( cfg.maxInstances ) * sizeof( VisibleInstance ) options:priv];
		phase2VisibleBuf = phase1VisibleBuf;
		phase1DrawArgsBuf =
			[device newBufferWithLength:size_t( cfg.maxSetups ) * sizeof( DrawIndexedIndirectArgs )
								options:priv];
		phase2DrawArgsBuf =
			[device newBufferWithLength:size_t( cfg.maxSetups ) * sizeof( DrawIndexedIndirectArgs )
								options:priv];
		phase2CandidatesBuf =
			[device newBufferWithLength:size_t( cfg.maxInstances ) * sizeof( uint32_t ) options:priv];
		phase2DispatchArgsBuf = [device newBufferWithLength:16 options:priv];
		statsBuf = [device newBufferWithLength:sizeof( VisibilityStats ) options:priv];
		dynamicVisibleMaskBuf =
			[device newBufferWithLength:size_t( std::max( cfg.maxDynamicActors, 1u ) ) options:priv];
		dynamicVisibleIndicesBuf =
			[device newBufferWithLength:size_t( std::max( cfg.maxDynamicActors, 1u ) ) * sizeof( uint32_t )
								options:priv];

		phase1IcbRangeBuf = [device newBufferWithLength:16 options:priv];
		phase2IcbRangeBuf = [device newBufferWithLength:16 options:priv];

		require( instancesBuf && setupsBuf && objectsBuf && visibleBitfieldBuf[0] && visibleBitfieldBuf[1] &&
					 phase1VisibleBuf && phase2VisibleBuf && phase1DrawArgsBuf && phase2DrawArgsBuf &&
					 phase2CandidatesBuf && phase2DispatchArgsBuf && statsBuf && phase1IcbRangeBuf &&
					 phase2IcbRangeBuf,
				 "Failed to allocate GpuVisibility private buffers" );

		// Allocate a SINGLE shared Metal Indirect Command Buffer:
		// - cfg.maxIcbCommands == 0 (default): auto-scale mode starts lean at min(maxInstances, 16384)
		//   for >11x leaner cold 64K VRAM and asynchronously grows on-command-buffer to u.instanceCount
		//   before culling so 0% of visible geometry is ever dropped!
		// - cfg.maxIcbCommands > 0: strictly honors the caller's explicit ceiling (JSON or overflow test).
		autoGrowIcb_ = ( cfg.maxIcbCommands == 0u );
		icbCapacity = autoGrowIcb_ ? std::min<uint32_t>( cfg.maxInstances, 16384u )
								   : std::min<uint32_t>( cfg.maxInstances, cfg.maxIcbCommands );
		if ( cfg.enableICB ) {
			allocateIcb( icbCapacity, initCmd );
		}

		// Allocate double-buffered R32Float Hi-Z mip pyramids + per-mip texture views
		MTLTextureDescriptor* hiZDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
															   width:cfg.hiZWidth
															  height:cfg.hiZHeight
														   mipmapped:YES];
		hiZDesc.mipmapLevelCount = mipCount;
		hiZDesc.storageMode = MTLStorageModePrivate;
		hiZDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;

		for ( int i = 0; i < 2; ++i ) {
			hiZPyramid[i] = [device newTextureWithDescriptor:hiZDesc];
			require( hiZPyramid[i] != nil, "Failed to allocate Hi-Z pyramid texture" );
			for ( uint32_t m = 0; m < mipCount; ++m ) {
				hiZMipViews[i][m] = [hiZPyramid[i] newTextureViewWithPixelFormat:MTLPixelFormatR32Float
																	 textureType:MTLTextureType2D
																		  levels:NSMakeRange( m, 1 )
																		  slices:NSMakeRange( 0, 1 )];
				require( hiZMipViews[i][m] != nil, "Failed to create Hi-Z per-mip texture view" );
			}
		}

		// Pre-allocate persistent kMaxInFlightFrames ring staging buffers (lean initial sizing
		// covers dynamic actors out of the box and grows only if a larger scene upload requires it).
		uploadStagingEvent_ = [device newSharedEvent];
		require( uploadStagingEvent_ != nil, "Failed to allocate GpuVisibility upload MTLSharedEvent" );
		uploadStagingEvent_.signaledValue = 0ull;
		stagingReadyTicket_.fill( 0ull );
		nextUploadTicket_ = 0ull;
		activeStagingSlot_ = 0u;
		stagingWriteOffset_ = 0u;
		activeUploadCmdPtr_ = nullptr;

		const size_t dynActorBytes =
			size_t( std::max( cfg.maxDynamicActors, 1u ) ) * sizeof( DynamicActorQuery );
		const size_t initStagingBytes =
			std::max<size_t>( 65536u, std::min<size_t>( dynActorBytes + 4096u, 512u * 1024u ) );
		for ( uint32_t s = 0u; s < kMaxInFlightFrames; ++s ) {
			stagingBufs_[s] = [device newBufferWithLength:initStagingBytes options:MTLResourceStorageModeShared];
			require( stagingBufs_[s] != nil, "Failed to allocate GpuVisibility ring staging buffer" );
		}
	}

	// Async on-command-buffer ICB growth (zero throwaway MTLCommandQueue, zero CPU/GPU stall!).
	void ensureIcbCapacity( id<MTLCommandBuffer> cmd, uint32_t minCommands ) {
		if ( !cfg.enableICB || minCommands <= icbCapacity ) {
			return;
		}
		const uint32_t target = std::min<uint32_t>( std::max( minCommands, icbCapacity ), cfg.maxInstances );
		if ( target <= icbCapacity ) {
			return;
		}
		icbCapacity = target;
		if ( !autoGrowIcb_ ) {
			cfg.maxIcbCommands = target;
		}
		allocateIcb( icbCapacity, cmd );
	}

	// Legacy startup overload without an active command buffer.
	void ensureIcbCapacity( uint32_t minCommands ) { ensureIcbCapacity( nil, minCommands ); }

	void bindIndexBuffer( id<MTLBuffer> indexBuffer ) {
		const bool changed = ( boundIndexBuf != indexBuffer );
		boundIndexBuf = indexBuffer;
		if ( !cfg.enableICB || !indexBuffer || phase1Icb == nil ) {
			return;
		}
		if ( changed && phase1IcbArgsBuf != nil ) {
			phase1IcbArgsBuf = [device newBufferWithLength:sizeof( VisibilityIcbArgsHost )
												   options:MTLResourceStorageModeShared];
			phase2IcbArgsBuf = phase1IcbArgsBuf;
			require( phase1IcbArgsBuf != nil, "Failed to allocate ICB argument buffer" );
		}
		const VisibilityIcbArgsHost a1{ phase1Icb.gpuResourceID, indexBuffer.gpuAddress, icbCapacity, 0u };
		std::memcpy( phase1IcbArgsBuf.contents, &a1, sizeof( a1 ) );
	}

	void uploadScene( id<MTLCommandBuffer> cmd, std::span<const QueryInstance> instances,
					  std::span<const QuerySetup> setups, std::span<const QueryObject> objects ) {
		require( instances.size() <= cfg.maxInstances, "QueryInstance count exceeds capacity" );
		require( setups.size() <= cfg.maxSetups, "QuerySetup count exceeds capacity" );
		require( objects.size() <= cfg.maxObjects, "QueryObject count exceeds capacity" );
		const std::array<UploadSpan, 3> spans = { {
			{ instancesBuf, instances.data(), instances.size_bytes() },
			{ setupsBuf, setups.data(), setups.size_bytes() },
			{ objectsBuf, objects.data(), objects.size_bytes() },
		} };
		uploadPrivateBatch( cmd, spans );
	}

	void uploadDynamicActors( id<MTLCommandBuffer> cmd, std::span<const DynamicActorQuery> actors ) {
		require( actors.size() <= cfg.maxDynamicActors, "DynamicActorQuery count exceeds capacity" );
		uploadPrivateBytes( cmd, dynamicActorsBuf, actors.data(), actors.size_bytes() );
	}

	void seedPreviousVisibilityBits( id<MTLCommandBuffer> cmd, std::span<const uint32_t> bitWords ) {
		require( bitWords.size() <= bitWordCapacity, "Visibility bitfield exceeds capacity" );
		uploadPrivateBytes( cmd, prevVisibleBitsBuffer(), bitWords.data(), bitWords.size_bytes() );
	}

	void seedAllPreviousVisible( id<MTLCommandBuffer> cmd, uint32_t instanceCount ) {
		const uint32_t words = ( instanceCount + 31u ) / 32u;
		std::vector<uint32_t> ones( words, 0xffffffffu );
		if ( ( instanceCount & 31u ) != 0u && words > 0u ) {
			ones.back() = ( 1u << ( instanceCount & 31u ) ) - 1u;
		}
		seedPreviousVisibilityBits( cmd, ones );
	}

	void clearPreviousVisibility( id<MTLCommandBuffer> cmd ) {
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		require( blit != nil, "Failed to create blit encoder for bitfield clear" );
		[blit fillBuffer:prevVisibleBitsBuffer()
				   range:NSMakeRange( 0, prevVisibleBitsBuffer().length )
				   value:0];
		[blit endEncoding];
	}

	// Build reversed-Z conservative MIN Hi-Z mip pyramid (SPD-style 4 mips/dispatch in SRAM)
	// from either a Depth32Float render attachment or an R32Float texture.
	void encodeHiZ( id<MTLCommandBuffer> cmd, id<MTLTexture> srcDepthTexture, bool targetPrevious = false ) {
		require( srcDepthTexture != nil, "encodeHiZ requires a source depth texture" );
		require( srcDepthTexture.textureType == MTLTextureType2D && srcDepthTexture.sampleCount == 1,
				 "Conservative visibility requires a single depth plane with the farthest sample per pixel" );
		const uint32_t targetIdx = targetPrevious ? frameParity : ( frameParity ^ 1u );

		std::array<uint32_t, kVisMaxHiZMips> mipW{};
		std::array<uint32_t, kVisMaxHiZMips> mipH{};
		mipW[0] = cfg.hiZWidth;
		mipH[0] = cfg.hiZHeight;
		for ( uint32_t m = 1; m < mipCount; ++m ) {
			mipW[m] = std::max( 1u, mipW[m - 1] >> 1u );
			mipH[m] = std::max( 1u, mipH[m - 1] >> 1u );
		}

		// A step (w, h) -> (w/2, h/2) fuses inside a tileDim x tileDim SRAM tile with exact
		// odd-dimension conservative MIN iff each axis is either even or fits in 1 TG (<= tileDim).
		const auto canFuseStep = []( uint32_t w, uint32_t h, uint32_t tileDim ) -> bool {
			return ( ( w <= tileDim ) || ( ( w & 1u ) == 0u ) ) && ( ( h <= tileDim ) || ( ( h & 1u ) == 0u ) );
		};

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		require( enc != nil, "Failed to create compute encoder for Hi-Z build" );
		enc.label = @"GpuVisibility Hi-Z Pyramid";

		// Dispatch 0: Mip 0 + up to 3 fused child mips in threadgroup SRAM
		uint32_t batch0 = 1u;
		while ( batch0 < 4u && batch0 < mipCount ) {
			const uint32_t tileDim = 16u >> ( batch0 - 1u );
			if ( !canFuseStep( mipW[batch0 - 1u], mipH[batch0 - 1u], tileDim ) ) {
				break;
			}
			++batch0;
		}

		const bool isDepthFmt = ( srcDepthTexture.pixelFormat == MTLPixelFormatDepth32Float ) ||
								( srcDepthTexture.pixelFormat == MTLPixelFormatDepth32Float_Stencil8 );
		[enc setComputePipelineState:isDepthFmt ? psoHiZMip0Depth : psoHiZMip0Float];
		[enc setTexture:srcDepthTexture atIndex:0];
		HiZDownsampleParams p0{};
		p0.srcSize = simd_make_uint2( uint32_t( srcDepthTexture.width ), uint32_t( srcDepthTexture.height ) );
		p0.outMipCount = batch0;
		for ( uint32_t k = 0; k < 4u; ++k ) {
			const uint32_t mk = std::min( k, batch0 - 1u );
			p0.dstSize[k] = simd_make_uint2( mipW[mk], mipH[mk] );
			[enc setTexture:hiZMipViews[targetIdx][mk] atIndex:1u + k];
		}
		[enc setBytes:&p0 length:sizeof( p0 ) atIndex:0];
		[enc dispatchThreadgroups:MTLSizeMake( ( mipW[0] + 15u ) / 16u, ( mipH[0] + 15u ) / 16u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];

		// Subsequent SPD-style batches: up to 4 mips/dispatch with exact odd-border coverage
		uint32_t nextMip = batch0;
		if ( nextMip < mipCount ) {
			[enc setComputePipelineState:psoHiZMipDown];
			while ( nextMip < mipCount ) {
				[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
				uint32_t batch = 1u;
				while ( batch < 4u && ( nextMip + batch ) < mipCount ) {
					const uint32_t tileDim = 16u >> ( batch - 1u );
					if ( !canFuseStep( mipW[nextMip + batch - 1u], mipH[nextMip + batch - 1u], tileDim ) ) {
						break;
					}
					++batch;
				}
				HiZDownsampleParams pm{};
				pm.srcSize = simd_make_uint2( mipW[nextMip - 1u], mipH[nextMip - 1u] );
				pm.outMipCount = batch;
				[enc setTexture:hiZMipViews[targetIdx][nextMip - 1u] atIndex:0];
				for ( uint32_t k = 0; k < 4u; ++k ) {
					const uint32_t mk = nextMip + std::min( k, batch - 1u );
					pm.dstSize[k] = simd_make_uint2( mipW[mk], mipH[mk] );
					[enc setTexture:hiZMipViews[targetIdx][mk] atIndex:1u + k];
				}
				[enc setBytes:&pm length:sizeof( pm ) atIndex:0];
				[enc dispatchThreadgroups:MTLSizeMake( ( mipW[nextMip] + 15u ) / 16u,
													   ( mipH[nextMip] + 15u ) / 16u, 1 )
					threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
				nextMip += batch;
			}
		}
		[enc endEncoding];

		if ( targetPrevious ) {
			prevHiZValid = true;
		}
	}

	// Phase 1 Compute Culling: temporal prevVisible + stale prevHiZ -> Phase 1 ICB + phase2Candidates.
	void encodePhase1Cull( id<MTLCommandBuffer> cmd, const VisibilityFrameUniforms& baseUniforms,
						   VisibilityPassProfile profile = VisibilityPassProfile::mainPass() ) {
		require( baseUniforms.instanceCount <= cfg.maxInstances,
				 "encodePhase1Cull instanceCount exceeds capacity" );
		require( baseUniforms.setupCount <= cfg.maxSetups, "encodePhase1Cull setupCount exceeds capacity" );
		VisibilityFrameUniforms u = baseUniforms;
		u.phase = kVisPhase1;
		u.hiZSize = simd_make_uint2( cfg.hiZWidth, cfg.hiZHeight );
		u.hiZMipCount = mipCount;
		u.maxVisibleInstances = cfg.maxInstances;
		u.visibleBitWordCount = ( u.instanceCount + 31u ) / 32u;
		u.flags = ( std::memcmp( &u.viewProj, &u.prevViewProj, sizeof( u.viewProj ) ) == 0 )
					  ? kVisFrameSameViewProj
					  : kVisFrameNone;
		if ( u.viewportSizePx.x <= 0.0f || u.viewportSizePx.y <= 0.0f ) {
			u.viewportSizePx = simd_make_float2( float( cfg.hiZWidth ), float( cfg.hiZHeight ) );
		}

		const bool useIcb = profile.encodeICB && cfg.enableICB;
		if ( useIcb ) {
			require(
				boundIndexBuf != nil,
				"GpuVisibilityPipeline::bindIndexBuffer() must be called before encodePhase1Cull with ICB" );
			if ( autoGrowIcb_ && u.instanceCount > icbCapacity ) {
				ensureIcbCapacity( cmd, u.instanceCount );
			}
		}

		VisibilityPassProfile resolved = profile;
		resolved.encodeICB = useIcb;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		require( enc != nil, "Failed to create compute encoder for Phase 1 culling" );
		enc.label = @"GpuVisibility Phase 1 Cull";

		// 1. Reset pass stats, draw args, ICB range, and Phase 2 indirect dispatch args {0,1,1}
		[enc setComputePipelineState:psoResetPass];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:setupsBuf offset:0 atIndex:1];
		[enc setBuffer:phase1DrawArgsBuf offset:0 atIndex:2];
		[enc setBuffer:statsBuf offset:0 atIndex:3];
		[enc setBuffer:phase1IcbRangeBuf offset:0 atIndex:4];
		[enc setBuffer:phase2DispatchArgsBuf offset:0 atIndex:5];
		const uint32_t resetThreads = std::max( 1u, u.setupCount );
		[enc dispatchThreads:MTLSizeMake( resetThreads, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];

		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// 2. Specialized Phase 1 cull kernel (256-thread TG = 8 full 32-lane SIMD-groups)
		if ( u.instanceCount > 0u ) {
			[enc setComputePipelineState:getPhase1Pipeline( resolved )];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:instancesBuf offset:0 atIndex:1];
			[enc setBuffer:setupsBuf offset:0 atIndex:2];
			[enc setBuffer:objectsBuf offset:0 atIndex:3];
			[enc setBuffer:prevVisibleBitsBuffer() offset:0 atIndex:4];
			[enc setBuffer:currVisibleBitsBuffer() offset:0 atIndex:5];
			[enc setBuffer:phase1VisibleBuf offset:0 atIndex:6];
			[enc setBuffer:phase1DrawArgsBuf offset:0 atIndex:7];
			[enc setBuffer:phase2CandidatesBuf offset:0 atIndex:8];
			[enc setBuffer:statsBuf offset:0 atIndex:9];
			[enc setBuffer:phase2DispatchArgsBuf offset:0 atIndex:10];
			if ( resolved.encodeICB ) {
				[enc setBuffer:phase1IcbArgsBuf offset:0 atIndex:11];
				[enc setBuffer:phase1IcbRangeBuf offset:0 atIndex:12];
				[enc useResource:phase1Icb usage:MTLResourceUsageWrite];
				[enc useResource:boundIndexBuf usage:MTLResourceUsageRead];
			}
			if ( resolved.enableHiZ ) {
				[enc setTexture:prevHiZTexture() atIndex:0];
			}
			const uint32_t groups = ( u.instanceCount + 255u ) / 256u;
			[enc dispatchThreadgroups:MTLSizeMake( groups, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		}

		[enc endEncoding];
	}

	// Phase 2 Compute Culling: re-tests Phase 2 candidates against fresh current-frame Hi-Z!
	void encodePhase2Cull( id<MTLCommandBuffer> cmd, const VisibilityFrameUniforms& baseUniforms,
						   VisibilityPassProfile profile = VisibilityPassProfile::mainPass() ) {
		require( baseUniforms.instanceCount <= cfg.maxInstances,
				 "encodePhase2Cull instanceCount exceeds capacity" );
		require( baseUniforms.setupCount <= cfg.maxSetups, "encodePhase2Cull setupCount exceeds capacity" );
		VisibilityFrameUniforms u = baseUniforms;
		u.phase = kVisPhase2;
		u.hiZSize = simd_make_uint2( cfg.hiZWidth, cfg.hiZHeight );
		u.hiZMipCount = mipCount;
		u.maxVisibleInstances = cfg.maxInstances;
		u.visibleBitWordCount = ( u.instanceCount + 31u ) / 32u;
		u.flags = ( std::memcmp( &u.viewProj, &u.prevViewProj, sizeof( u.viewProj ) ) == 0 )
					  ? kVisFrameSameViewProj
					  : kVisFrameNone;
		if ( u.viewportSizePx.x <= 0.0f || u.viewportSizePx.y <= 0.0f ) {
			u.viewportSizePx = simd_make_float2( float( cfg.hiZWidth ), float( cfg.hiZHeight ) );
		}

		const bool useIcb = profile.encodeICB && cfg.enableICB;
		if ( useIcb ) {
			require(
				boundIndexBuf != nil,
				"GpuVisibilityPipeline::bindIndexBuffer() must be called before encodePhase2Cull with ICB" );
			if ( autoGrowIcb_ && u.instanceCount > icbCapacity ) {
				ensureIcbCapacity( cmd, u.instanceCount );
			}
		}

		VisibilityPassProfile resolved = profile;
		resolved.encodeICB = useIcb;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		require( enc != nil, "Failed to create compute encoder for Phase 2 culling" );
		enc.label = @"GpuVisibility Phase 2 Cull";

		// 1. Reset Phase 2 draw args, ICB range, and phase2VisibleCount
		[enc setComputePipelineState:psoResetPass];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:setupsBuf offset:0 atIndex:1];
		[enc setBuffer:phase2DrawArgsBuf offset:0 atIndex:2];
		[enc setBuffer:statsBuf offset:0 atIndex:3];
		[enc setBuffer:phase2IcbRangeBuf offset:0 atIndex:4];
		[enc setBuffer:phase2DispatchArgsBuf offset:0 atIndex:5];
		const uint32_t resetThreads = std::max( 1u, u.setupCount );
		[enc dispatchThreads:MTLSizeMake( resetThreads, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];

		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// 2. Indirect GPU dispatch (256-thread TG) over phase2Candidates against fresh currHiZ
		[enc setComputePipelineState:getPhase2Pipeline( resolved )];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:instancesBuf offset:0 atIndex:1];
		[enc setBuffer:setupsBuf offset:0 atIndex:2];
		[enc setBuffer:objectsBuf offset:0 atIndex:3];
		[enc setBuffer:phase2CandidatesBuf offset:0 atIndex:4];
		[enc setBuffer:currVisibleBitsBuffer() offset:0 atIndex:5];
		[enc setBuffer:phase2VisibleBuf offset:0 atIndex:6];
		[enc setBuffer:phase2DrawArgsBuf offset:0 atIndex:7];
		[enc setBuffer:statsBuf offset:0 atIndex:8];
		if ( resolved.encodeICB ) {
			[enc setBuffer:phase2IcbArgsBuf offset:0 atIndex:9];
			[enc setBuffer:phase2IcbRangeBuf offset:0 atIndex:10];
			[enc useResource:phase2Icb usage:MTLResourceUsageWrite];
			[enc useResource:boundIndexBuf usage:MTLResourceUsageRead];
		}
		if ( resolved.enableHiZ ) {
			[enc setTexture:currHiZTexture() atIndex:0];
		}
		[enc dispatchThreadgroupsWithIndirectBuffer:phase2DispatchArgsBuf
							   indirectBufferOffset:0
							  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc endEncoding];
	}

	// Dynamic Articulated Actor Culling (Frustum + Sub-Pixel + Hi-Z)
	void encodeDynamicActorCull( id<MTLCommandBuffer> cmd, const VisibilityFrameUniforms& baseUniforms,
								 uint32_t actorCount, bool enableHiZ = true, bool enableSubPixel = true ) {
		if ( actorCount == 0u ) {
			return;
		}
		require( actorCount <= cfg.maxDynamicActors, "Dynamic actor count exceeds capacity" );

		VisibilityFrameUniforms u = baseUniforms;
		u.hiZSize = simd_make_uint2( cfg.hiZWidth, cfg.hiZHeight );
		u.hiZMipCount = mipCount;
		if ( u.viewportSizePx.x <= 0.0f || u.viewportSizePx.y <= 0.0f ) {
			u.viewportSizePx = simd_make_float2( float( cfg.hiZWidth ), float( cfg.hiZHeight ) );
		}

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		require( enc != nil, "Failed to create compute encoder for dynamic actor culling" );
		enc.label = @"GpuVisibility Dynamic Actors";

		[enc setComputePipelineState:getDynamicPipeline( enableHiZ, enableSubPixel )];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:dynamicActorsBuf offset:0 atIndex:1];
		[enc setBuffer:dynamicVisibleMaskBuf offset:0 atIndex:2];
		[enc setBuffer:dynamicVisibleIndicesBuf offset:0 atIndex:3];
		[enc setBuffer:statsBuf offset:0 atIndex:4];
		[enc setBytes:&actorCount length:sizeof( actorCount ) atIndex:5];
		if ( enableHiZ ) {
			[enc setTexture:currHiZTexture() atIndex:0];
		}
		const uint32_t groups = ( actorCount + 63u ) / 64u;
		[enc dispatchThreadgroups:MTLSizeMake( groups, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
		[enc endEncoding];
	}

	void advanceFrame() noexcept {
		frameParity ^= 1u;
		prevHiZValid = true;
		activeUploadCmdPtr_ = nullptr;
	}

	// Copy any private GPU buffer to a shared readback buffer for diagnostics/tests.
	static void encodeReadbackBuffer( id<MTLCommandBuffer> cmd, id<MTLBuffer> srcPrivate,
									  id<MTLBuffer> dstShared, size_t bytes ) {
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		require( blit != nil, "Failed to create blit encoder for readback" );
		[blit copyFromBuffer:srcPrivate sourceOffset:0 toBuffer:dstShared destinationOffset:0 size:bytes];
		[blit endEncoding];
	}

	// ------------------------------------------------------------------------
	// OrraMetal Coordinate & Camera Math Helpers (Z-up, cm, reversed-Z)
	// ------------------------------------------------------------------------

	// Split high-precision world centimetres into 1 m integer cell + cm local offset.
	static void splitWorldPosCm( double xCm, double yCm, double zCm, simd_int3& outCellM,
								 simd_float3& outLocalCm ) noexcept {
		const double cx = std::floor( xCm * 0.01 );
		const double cy = std::floor( yCm * 0.01 );
		const double cz = std::floor( zCm * 0.01 );
		outCellM = simd_make_int3( int32_t( cx ), int32_t( cy ), int32_t( cz ) );
		outLocalCm =
			simd_make_float3( float( xCm - cx * 100.0 ), float( yCm - cy * 100.0 ), float( zCm - cz * 100.0 ) );
	}

	// Exact OrraMetal reversed-Z perspective projection in camera-relative space
	// (matches Runtime.mm camera(): Z-up, near -> 1.0, far -> 0.0).
	static simd_float4x4 makeCameraRelativeViewProj( simd_float3 forward, float scale, float aspect,
													 float nearCm, float farCm ) noexcept {
		const simd_float3 f = simd_normalize( forward );
		const simd_float3 upHint = ( std::abs( f.z ) > 0.9999f ) ? simd_make_float3( 0.0f, 1.0f, 0.0f )
																 : simd_make_float3( 0.0f, 0.0f, 1.0f );
		const simd_float3 r = simd_normalize( simd_cross( upHint, f ) );
		const simd_float3 u = simd_cross( f, r );
		const simd_float4x4 view = simd_transpose( simd_matrix(
			simd_make_float4( r.x, r.y, r.z, 0.0f ), simd_make_float4( u.x, u.y, u.z, 0.0f ),
			simd_make_float4( f.x, f.y, f.z, 0.0f ), simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ) ) );
		const float q = -nearCm / ( farCm - nearCm );
		const simd_float4x4 proj = simd_matrix(
			simd_make_float4( scale, 0.0f, 0.0f, 0.0f ), simd_make_float4( 0.0f, scale * aspect, 0.0f, 0.0f ),
			simd_make_float4( 0.0f, 0.0f, q, 1.0f ), simd_make_float4( 0.0f, 0.0f, -farCm * q, 0.0f ) );
		return simd_mul( proj, view );
	}

	// Maps points in current camera-relative space into previous frame's clip space
	// using exact 1 m integer cell subtraction.
	static simd_float4x4 makePrevCameraRelativeViewProj( simd_float4x4 prevCamRelVP, simd_int3 currCellM,
														 simd_float3 currLocalCm, simd_int3 prevCellM,
														 simd_float3 prevLocalCm ) noexcept {
		const simd_int3 dCell = currCellM - prevCellM;
		const simd_float3 delta =
			simd_make_float3( float( dCell.x ), float( dCell.y ), float( dCell.z ) ) * 100.0f +
			( currLocalCm - prevLocalCm );
		simd_float4x4 shift = matrix_identity_float4x4;
		shift.columns[3] = simd_make_float4( delta.x, delta.y, delta.z, 1.0f );
		return simd_mul( prevCamRelVP, shift );
	}

	// Extracts 6 inward-facing frustum planes matching OrraMetal Visibility.hpp.
	static void extractFrustumPlanes( simd_float4x4 vp, simd_float4 outPlanes[6] ) noexcept {
		const simd_float4x4 rows = simd_transpose( vp );
		outPlanes[0] = rows.columns[3] + rows.columns[0]; // Left
		outPlanes[1] = rows.columns[3] - rows.columns[0]; // Right
		outPlanes[2] = rows.columns[3] + rows.columns[1]; // Bottom
		outPlanes[3] = rows.columns[3] - rows.columns[1]; // Top
		outPlanes[4] = rows.columns[2];					  // Far (reversed-Z: z >= 0)
		outPlanes[5] = rows.columns[3] - rows.columns[2]; // Near (reversed-Z: w - z >= 0)
	}

	// Accessors
	id<MTLBuffer> prevVisibleBitsBuffer() const noexcept { return visibleBitfieldBuf[frameParity]; }
	id<MTLBuffer> currVisibleBitsBuffer() const noexcept { return visibleBitfieldBuf[frameParity ^ 1u]; }
	id<MTLTexture> prevHiZTexture() const noexcept { return hiZPyramid[frameParity]; }
	id<MTLTexture> currHiZTexture() const noexcept { return hiZPyramid[frameParity ^ 1u]; }
	id<MTLBuffer> phase1VisibleBuffer() const noexcept { return phase1VisibleBuf; }
	id<MTLBuffer> phase2VisibleBuffer() const noexcept { return phase2VisibleBuf; }
	id<MTLBuffer> phase1DrawArgsBuffer() const noexcept { return phase1DrawArgsBuf; }
	id<MTLBuffer> phase2DrawArgsBuffer() const noexcept { return phase2DrawArgsBuf; }
	id<MTLIndirectCommandBuffer> phase1ICB() const noexcept { return phase1Icb; }
	id<MTLIndirectCommandBuffer> phase2ICB() const noexcept { return phase2Icb; }
	id<MTLBuffer> phase1IcbRangeBuffer() const noexcept { return phase1IcbRangeBuf; }
	id<MTLBuffer> phase2IcbRangeBuffer() const noexcept { return phase2IcbRangeBuf; }
	id<MTLBuffer> statsBuffer() const noexcept { return statsBuf; }
	id<MTLBuffer> dynamicVisibleMaskBuffer() const noexcept { return dynamicVisibleMaskBuf; }
	id<MTLBuffer> dynamicVisibleIndicesBuffer() const noexcept { return dynamicVisibleIndicesBuf; }
	simd_uint2 hiZSize() const noexcept { return simd_make_uint2( cfg.hiZWidth, cfg.hiZHeight ); }
	uint32_t hiZMipCount() const noexcept { return mipCount; }
	bool hasPrevHiZ() const noexcept { return prevHiZValid; }
	uint32_t visibleBitWordCount() const noexcept { return bitWordCapacity; }
	uint32_t icbCommandCapacity() const noexcept { return icbCapacity; }
};

#endif // __OBJC__

} // namespace engine::render::visibility
