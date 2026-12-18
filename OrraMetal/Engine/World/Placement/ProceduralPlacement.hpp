#pragma once

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/World/Placement/ProceduralPlacement.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace engine::world::placement {

using engine::ecs::Entity;
using engine::ecs::Registry;

// ============================================================================
// Decima + Blue-Noise GPU Procedural Placement — Host Orchestrator & ECS Sync
//
// Features:
//   - Zero CPU round-trip for visual-only foliage/clutter (private GPU buffers
//     + MTLDrawIndexedPrimitivesIndirectArguments)
//   - R16Float density 2D array + ping-pong R8Unorm exclusion mask + ping-pong
//     RGBA8Unorm ecological microclimate mask (shade, runoff, wind-shelter,
//     root competition)
//   - Double-buffered, async diff-emitting GPU->CPU inner-ring readback
//     (SpawnedInstance / DespawnedInstance events ready for event-driven
//     ProceduralStreaming with ZERO main-thread stalls)
//   - Deterministic ECS entity lifecycle on engine::ecs::Registry
// ============================================================================

struct ProceduralTransformComponent {
	simd_float3 positionCm{};
	float yaw = 0.0f;
	float pitch = 0.0f;
	float roll = 0.0f;
	float scale = 1.0f;
	uint64_t stableId = 0;
	uint32_t layerId = 0;
	uint32_t variantId = 0;
};

struct ProceduralPhysicsColliderComponent {
	float radiusCm = 0.0f;
	int32_t cellX = 0;
	int32_t cellY = 0;
};

struct ProceduralInteractableComponent {
	uint64_t stableId = 0;
	uint32_t layerId = 0;
	uint32_t variantId = 0;
	bool harvested = false;
};

struct ProceduralAudioEmitterComponent {
	uint64_t stableId = 0;
	uint32_t layerId = 0;
	float radiusCm = 0.0f;
};

struct SpawnedInstance {
	uint64_t stableId = 0;
	Entity entity{};
	ProceduralReadbackEntry data{};
};

struct DespawnedInstance {
	uint64_t stableId = 0;
	Entity entity{};
	uint32_t layerId = 0;
	uint32_t flags = 0;
};

struct PlacementStreamingDiff {
	uint64_t frameTicket = 0;
	std::vector<SpawnedInstance> spawned;
	std::vector<DespawnedInstance> despawned;
	uint32_t keptCount = 0;
	uint32_t liveCount = 0;
	bool readbackTruncated = false;
};

struct ProceduralPlacementConfig {
	uint32_t gridRes = 32;
	uint32_t maxActiveCells = 128;
	uint32_t maxLayers = 8u;
	uint32_t maxTotalInstances = 131072;
	uint32_t maxReadback = 4096u;

	[[nodiscard]] static engine::core::ConfigResult<ProceduralPlacementConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		ProceduralPlacementConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.gridRes = r.requireUint( "grid_res", 4u, 256u );
		cfg.maxActiveCells = r.requireUint( "max_active_cells", 1u, 4096u );
		cfg.maxLayers = r.requireUint( "max_layers", 1u, kPlacementMaxLayers );
		cfg.maxTotalInstances = r.requireUint( "max_total_instances", 64u, 4194304u );
		cfg.maxReadback = r.requireUint( "max_readback", 16u, 65536u );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<ProceduralPlacementConfig>( std::move( status ).error() );
		return engine::core::configOk<ProceduralPlacementConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ProceduralPlacementConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ProceduralPlacementConfig>( "World/Placement/ProceduralPlacement" );
	}
};

#ifdef __OBJC__

class ProceduralPlacementPipeline {
public:
	static constexpr uint32_t kReadbackSlots = 2; // double-buffered async GPU->CPU ring
	using Config = ProceduralPlacementConfig;

private:
	struct ReadbackSyncState {
		std::atomic<uint64_t> latestFinishedTicket{ 0 };
		// Packed (ticket << 1) | (slot & 1); updated monotonically via CAS.
		std::atomic<uint64_t> latestCompletedPacked{ 0 };
		std::array<std::atomic<uint64_t>, kReadbackSlots> slotTicket{};
	};

	struct ActiveEntityRecord {
		Entity entity{};
		uint32_t layerId = 0;
		uint32_t flags = 0;
	};

	id<MTLDevice> device = nil;
	id<MTLLibrary> library = nil;
	Config cfg{};

	static constexpr NSUInteger kPlaceConstEnableHiZ = 0;
	static constexpr NSUInteger kPlaceConstEnableFrustum = 1;

	// Compute pipelines
	id<MTLComputePipelineState> psoResetAndCull = nil;
	std::array<id<MTLComputePipelineState>, 4> psoMegaKernel{};
	id<MTLComputePipelineState> psoClearMasks = nil;
	id<MTLComputePipelineState> psoDensityPhase1 = nil;
	id<MTLComputePipelineState> psoStampMasks = nil;
	id<MTLComputePipelineState> psoDiscretizePhase2 = nil;
	id<MTLComputePipelineState> psoFinalize = nil;

	// GPU resources
	std::vector<PlacementLayerDesc> hostLayers;
	id<MTLBuffer> layersBuf = nil;
	id<MTLBuffer> activeCellsBuf = nil;
	id<MTLBuffer> dispatchArgsBuf = nil;
	id<MTLBuffer> instancesBuf = nil;
	id<MTLBuffer> drawArgsBuf = nil;
	id<MTLBuffer> countersBuf = nil;

	// Double-buffered compact shared readback ring (maxReadback entries per slot)
	id<MTLBuffer> readbackEntriesBuf[kReadbackSlots] = { nil, nil };
	id<MTLBuffer> readbackCountBuf[kReadbackSlots] = { nil, nil };

	// Private 2D texture arrays for Phase 1 density, exclusion, and microclimate
	id<MTLTexture> densityArrayTex = nil;			   // R16Float [gridRes, gridRes, maxActiveCells]
	id<MTLTexture> exclusionMaskTex[2] = { nil, nil }; // R8Unorm ping-pong
	id<MTLTexture> microclimateTex[2] = { nil, nil };  // RGBA8Unorm ping-pong
	id<MTLTexture> dummyHiZTex = nil;				   // 1x1 R32Float fallback when Hi-Z disabled

	// Async double-buffer completion state & active ECS entity map
	std::shared_ptr<ReadbackSyncState> syncState = std::make_shared<ReadbackSyncState>();
	std::vector<ProceduralReadbackEntry> readbackScratch_{};
	uint64_t nextSubmitTicket = 1;
	uint64_t lastConsumedTicket = 0;
	engine::core::FlatHashMap<uint64_t, ActiveEntityRecord> activeEntities;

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

	using ComputePSO = id<MTLComputePipelineState>;

	ComputePSO buildPipeline( id<MTLFunction> fn, uint32_t maxThr, uint32_t imm, bool simd ) {
		MTLComputePipelineDescriptor* desc = [MTLComputePipelineDescriptor new];
		desc.computeFunction = fn;
		desc.threadGroupSizeIsMultipleOfThreadExecutionWidth = simd ? YES : NO;
		desc.maxTotalThreadsPerThreadgroup = maxThr;
		for ( uint32_t b = 0u; b < 8u; ++b ) {
			if ( ( imm & ( 1u << b ) ) != 0u ) {
				desc.buffers[b].mutability = MTLMutabilityImmutable;
			}
		}
		NSError* err = nil;
		const MTLPipelineOption opt = MTLPipelineOptionNone;
		ComputePSO pso = nil;
		pso = [device newComputePipelineStateWithDescriptor:desc options:opt reflection:nil error:&err];
		require( pso != nil, "Failed to build ProceduralPlacement compute pipeline", err );
		return pso;
	}

	ComputePSO makePipeline( NSString* name, uint32_t maxThr, uint32_t imm, bool simd ) {
		id<MTLFunction> fn = [library newFunctionWithName:name];
		require( fn != nil, "Missing ProceduralPlacement Metal kernel" );
		return buildPipeline( fn, maxThr, imm, simd );
	}

	ComputePSO getMegaPipeline( bool enableHiZ, bool enableFrustum ) {
		const uint32_t k = ( uint32_t( enableFrustum ) << 0u ) | ( uint32_t( enableHiZ ) << 1u );
		if ( !psoMegaKernel[k] ) {
			MTLFunctionConstantValues* cv = [MTLFunctionConstantValues new];
			const bool cHiZ = enableHiZ;
			const bool cFrust = enableFrustum;
			[cv setConstantValue:&cHiZ type:MTLDataTypeBool atIndex:kPlaceConstEnableHiZ];
			[cv setConstantValue:&cFrust type:MTLDataTypeBool atIndex:kPlaceConstEnableFrustum];
			NSError* err = nil;
			NSString* kName = @"placementMegaKernel";
			id<MTLFunction> fn = [library newFunctionWithName:kName constantValues:cv error:&err];
			require( fn != nil, "Missing ProceduralPlacement mega kernel", err );
			const uint32_t imm012 = ( 1u << 0u ) | ( 1u << 1u ) | ( 1u << 2u );
			psoMegaKernel[k] = buildPipeline( fn, 64u, imm012, true );
		}
		return psoMegaKernel[k];
	}

	PlacementStreamingDiff
	applyReadbackSlice( Registry& registry, uint64_t ticket, std::span<const ProceduralReadbackEntry> entries,
						bool readbackTruncated, const std::function<void( const SpawnedInstance& )>& onSpawn,
						const std::function<void( const DespawnedInstance& )>& onDespawn ) {
		PlacementStreamingDiff diff{};
		diff.frameTicket = ticket;
		diff.readbackTruncated = readbackTruncated;

		// Deduplicate and sort incoming entries deterministically by stableId.
		std::vector<ProceduralReadbackEntry> sorted( entries.begin(), entries.end() );
		std::sort( sorted.begin(), sorted.end(),
				   []( const ProceduralReadbackEntry& a, const ProceduralReadbackEntry& b ) {
					   return a.stableId < b.stableId;
				   } );
		sorted.erase( std::unique( sorted.begin(), sorted.end(),
								   []( const ProceduralReadbackEntry& a, const ProceduralReadbackEntry& b ) {
									   return a.stableId == b.stableId;
								   } ),
					  sorted.end() );

		engine::core::FlatHashSet<uint64_t> presentIds;
		presentIds.reserve( sorted.size() );

		// 1. Spawn newly entered inner-ring entities or keep existing ones alive.
		for ( const auto& entry : sorted ) {
			presentIds.insert( entry.stableId );
			if ( activeEntities.find( entry.stableId ) != activeEntities.end() ) {
				++diff.keptCount;
				continue;
			}

			const Entity e = registry.create();
			ProceduralTransformComponent xf{};
			xf.positionCm = entry.positionCm;
			xf.yaw = entry.yaw;
			xf.pitch = entry.pitch;
			xf.roll = entry.roll;
			xf.scale = entry.scale;
			xf.stableId = entry.stableId;
			xf.layerId = entry.layerId;
			xf.variantId = entry.variantId;
			(void)registry.attach( e, xf );

			if ( ( entry.flags & kPlacementPhysicsCollider ) != 0u ) {
				ProceduralPhysicsColliderComponent col{};
				col.radiusCm = entry.footprintRadiusCm;
				col.cellX = entry.cellX;
				col.cellY = entry.cellY;
				(void)registry.attach( e, col );
			}
			if ( ( entry.flags & kPlacementGameplayInteractive ) != 0u ) {
				ProceduralInteractableComponent inter{};
				inter.stableId = entry.stableId;
				inter.layerId = entry.layerId;
				inter.variantId = entry.variantId;
				inter.harvested = false;
				(void)registry.attach( e, inter );
			}
			if ( ( entry.flags & kPlacementAudioEmitter ) != 0u ) {
				ProceduralAudioEmitterComponent aud{};
				aud.stableId = entry.stableId;
				aud.layerId = entry.layerId;
				aud.radiusCm = entry.footprintRadiusCm;
				(void)registry.attach( e, aud );
			}

			activeEntities.emplace( entry.stableId, ActiveEntityRecord{ e, entry.layerId, entry.flags } );
			SpawnedInstance ev{ entry.stableId, e, entry };
			if ( onSpawn ) {
				onSpawn( ev );
			}
			diff.spawned.push_back( ev );
		}

		// 2. Despawn entities that exited the inner interaction ring (deterministic order).
		//    If GPU readback overflowed/truncated, retain unmatched IDs until a complete snapshot arrives!
		if ( !readbackTruncated ) {
			std::vector<uint64_t> toRemove;
			for ( const auto& [id, rec] : activeEntities ) {
				if ( !presentIds.contains( id ) ) {
					toRemove.push_back( id );
				}
			}
			std::sort( toRemove.begin(), toRemove.end() );
			for ( uint64_t id : toRemove ) {
				const auto it = activeEntities.find( id );
				if ( it == activeEntities.end() ) {
					continue;
				}
				const ActiveEntityRecord rec = it->second;
				(void)registry.destroy( rec.entity );
				DespawnedInstance ev{ id, rec.entity, rec.layerId, rec.flags };
				if ( onDespawn ) {
					onDespawn( ev );
				}
				diff.despawned.push_back( ev );
				activeEntities.erase( it );
			}
		}

		diff.liveCount = uint32_t( activeEntities.size() );
		return diff;
	}

public:
	void initialize( id<MTLDevice> gpu, id<MTLLibrary> shaderLib, Config config = {} ) {
		require( gpu != nil && shaderLib != nil,
				 "ProceduralPlacementPipeline requires Metal device & library" );
		require( config.gridRes > 0 && config.maxActiveCells > 0 && config.maxLayers > 0 &&
					 config.maxTotalInstances > 0 && config.maxReadback > 0,
				 "ProceduralPlacementPipeline capacities must be non-zero" );

		device = gpu;
		library = shaderLib;
		cfg = config;
		// Isolate completion handlers from any prior initialization generation.
		syncState = std::make_shared<ReadbackSyncState>();
		nextSubmitTicket = 1;
		lastConsumedTicket = 0;

		psoMegaKernel.fill( nil );
		const uint32_t imm01 = ( 1u << 0u ) | ( 1u << 1u );
		const uint32_t imm012 = imm01 | ( 1u << 2u );
		psoResetAndCull = makePipeline( @"resetAndCullPlacementCells", 256u, imm01, true );
		psoClearMasks = makePipeline( @"clearExclusionAndMicroclimate", 64u, imm01, true );
		psoDensityPhase1 = makePipeline( @"placementDensityPhase1", 64u, imm012, true );
		psoStampMasks = makePipeline( @"placementStampExclusionAndMicroclimate", 64u, imm012, true );
		psoDiscretizePhase2 = makePipeline( @"placementDiscretizePhase2", 64u, imm012, true );
		psoFinalize = makePipeline( @"finalizePlacementPass", 32u, imm01, false );

		const MTLResourceOptions priv = MTLResourceStorageModePrivate;
		const MTLResourceOptions shared = MTLResourceStorageModeShared;

		layersBuf =
			[device newBufferWithLength:size_t( cfg.maxLayers ) * sizeof( PlacementLayerDesc ) options:shared];
		activeCellsBuf =
			[device newBufferWithLength:size_t( cfg.maxActiveCells ) * sizeof( PlacementActiveCell )
								options:priv];
		dispatchArgsBuf = [device newBufferWithLength:16 options:priv];
		instancesBuf =
			[device newBufferWithLength:size_t( cfg.maxTotalInstances ) * sizeof( ProceduralInstance )
								options:priv];
		drawArgsBuf = [device newBufferWithLength:size_t( cfg.maxLayers ) * sizeof( PlacementDrawIndexedArgs )
										  options:priv];
		countersBuf = [device newBufferWithLength:sizeof( PlacementCounters ) options:priv];

		for ( uint32_t s = 0; s < kReadbackSlots; ++s ) {
			readbackEntriesBuf[s] =
				[device newBufferWithLength:size_t( cfg.maxReadback ) * sizeof( ProceduralReadbackEntry )
									options:shared];
			// [0] = written count, [1] = non-zero if readback or active-cell capacity overflowed (incomplete
			// snapshot).
			readbackCountBuf[s] = [device newBufferWithLength:2u * sizeof( uint32_t ) options:shared];
		}
		readbackScratch_.reserve( cfg.maxReadback );

		require( layersBuf && activeCellsBuf && dispatchArgsBuf && instancesBuf && drawArgsBuf && countersBuf &&
					 readbackEntriesBuf[0] && readbackEntriesBuf[1] && readbackCountBuf[0] &&
					 readbackCountBuf[1],
				 "Failed to allocate ProceduralPlacement GPU buffers" );

		for ( uint32_t s = 0; s < kReadbackSlots; ++s ) {
			std::memset( readbackCountBuf[s].contents, 0, 2u * sizeof( uint32_t ) );
		}

		// When cfg.gridRes <= 32, the single-dispatch SRAM mega-kernel evaluates density,
		// exclusion, and microclimate entirely on-chip — skip allocating unused 2D texture arrays!
		densityArrayTex = nil;
		exclusionMaskTex[0] = nil;
		exclusionMaskTex[1] = nil;
		microclimateTex[0] = nil;
		microclimateTex[1] = nil;
		if ( cfg.gridRes > 32u ) {
			MTLTextureDescriptor* densDesc =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Float
																   width:cfg.gridRes
																  height:cfg.gridRes
															   mipmapped:NO];
			densDesc.textureType = MTLTextureType2DArray;
			densDesc.arrayLength = cfg.maxActiveCells;
			densDesc.storageMode = MTLStorageModePrivate;
			densDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			densityArrayTex = [device newTextureWithDescriptor:densDesc];

			MTLTextureDescriptor* exclDesc =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm
																   width:cfg.gridRes
																  height:cfg.gridRes
															   mipmapped:NO];
			exclDesc.textureType = MTLTextureType2DArray;
			exclDesc.arrayLength = cfg.maxActiveCells;
			exclDesc.storageMode = MTLStorageModePrivate;
			exclDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;

			MTLTextureDescriptor* microDesc =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
																   width:cfg.gridRes
																  height:cfg.gridRes
															   mipmapped:NO];
			microDesc.textureType = MTLTextureType2DArray;
			microDesc.arrayLength = cfg.maxActiveCells;
			microDesc.storageMode = MTLStorageModePrivate;
			microDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;

			for ( int i = 0; i < 2; ++i ) {
				exclusionMaskTex[i] = [device newTextureWithDescriptor:exclDesc];
				microclimateTex[i] = [device newTextureWithDescriptor:microDesc];
			}
			require( densityArrayTex && exclusionMaskTex[0] && exclusionMaskTex[1] && microclimateTex[0] &&
						 microclimateTex[1],
					 "Failed to allocate ProceduralPlacement GPU multi-pass textures" );
		}

		// 1x1 fallback R32Float Hi-Z texture (depth 0.0 = far plane) when Hi-Z is omitted
		MTLTextureDescriptor* dummyDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
															   width:1
															  height:1
														   mipmapped:NO];
		dummyDesc.storageMode = MTLStorageModeShared;
		dummyDesc.usage = MTLTextureUsageShaderRead;
		dummyHiZTex = [device newTextureWithDescriptor:dummyDesc];
		const float zeroDepth = 0.0f;
		[dummyHiZTex replaceRegion:MTLRegionMake2D( 0, 0, 1, 1 )
					   mipmapLevel:0
						 withBytes:&zeroDepth
					   bytesPerRow:sizeof( float )];

		require( dummyHiZTex != nil, "Failed to allocate ProceduralPlacement fallback Hi-Z texture" );
	}

	void setLayers( std::span<const PlacementLayerDesc> layers ) {
		require( !layers.empty() && layers.size() <= cfg.maxLayers,
				 "ProceduralPlacement layer count out of range" );
		hostLayers.assign( layers.begin(), layers.end() );
		uint64_t maxEnd = 0;
		for ( const auto& l : hostLayers ) {
			maxEnd = std::max<uint64_t>( maxEnd, uint64_t( l.instanceOffset ) + uint64_t( l.maxInstances ) );
		}
		require( maxEnd <= cfg.maxTotalInstances,
				 "ProceduralPlacement layer instanceOffset + maxInstances exceeds capacity" );
		std::memcpy( layersBuf.contents, hostLayers.data(), hostLayers.size() * sizeof( PlacementLayerDesc ) );
	}

	// Strictly aligns candidate scan window to integer world-space cells (NEVER camera space),
	// covering both the camera visibility window and the player inner retention ring.
	static void fillCandidateWindow( PlacementFrameUniforms& u ) noexcept {
		const double radius = double( std::max( u.maxGlobalDistanceCm, u.innerRingKeepRadiusCm ) );
		const double invCell = 1.0 / double( u.cellSizeCm );
		const int32_t minX = int32_t(
			std::floor( ( u.innerRingKeepRadiusCm > 0.0f
							  ? std::min( double( u.cameraPosCm.x ) - radius,
										  double( u.playerPosCm.x ) - double( u.innerRingKeepRadiusCm ) )
							  : ( double( u.cameraPosCm.x ) - radius ) ) *
						invCell ) );
		const int32_t maxX = int32_t(
			std::floor( ( u.innerRingKeepRadiusCm > 0.0f
							  ? std::max( double( u.cameraPosCm.x ) + radius,
										  double( u.playerPosCm.x ) + double( u.innerRingKeepRadiusCm ) )
							  : ( double( u.cameraPosCm.x ) + radius ) ) *
						invCell ) );
		const int32_t minY = int32_t(
			std::floor( ( u.innerRingKeepRadiusCm > 0.0f
							  ? std::min( double( u.cameraPosCm.y ) - radius,
										  double( u.playerPosCm.y ) - double( u.innerRingKeepRadiusCm ) )
							  : ( double( u.cameraPosCm.y ) - radius ) ) *
						invCell ) );
		const int32_t maxY = int32_t(
			std::floor( ( u.innerRingKeepRadiusCm > 0.0f
							  ? std::max( double( u.cameraPosCm.y ) + radius,
										  double( u.playerPosCm.y ) + double( u.innerRingKeepRadiusCm ) )
							  : ( double( u.cameraPosCm.y ) + radius ) ) *
						invCell ) );
		u.candidateMinCellX = minX;
		u.candidateMinCellY = minY;
		u.candidateGridWidth = uint32_t( std::max<int32_t>( 1, maxX - minX + 1 ) );
		u.candidateGridHeight = uint32_t( std::max<int32_t>( 1, maxY - minY + 1 ) );
	}

	// Encodes full Two-Phase GPU Procedural Placement (cell cull -> Phase 1 density +
	// exclusion/microclimate -> Phase 2 blue-noise discretization + inline culling +
	// inner-ring readback) in ONE compute command encoder with zero CPU stalls.
	// Returns the double-buffered readback slot index written by this submission.
	uint32_t encodePlacement( id<MTLCommandBuffer> cmd, const PlacementFrameUniforms& baseUniforms,
							  id<MTLTexture> terrainHeightNormal, id<MTLTexture> biomeSplat,
							  id<MTLTexture> roadRiverSdf, id<MTLTexture> hiZTexture = nil ) {
		require( !hostLayers.empty(), "setLayers() must be called before encodePlacement()" );
		require( terrainHeightNormal != nil && biomeSplat != nil && roadRiverSdf != nil,
				 "encodePlacement requires terrain, biome splat, and road/river SDF textures" );

		PlacementFrameUniforms u = baseUniforms;
		u.gridRes = cfg.gridRes;
		u.maxActiveCells = cfg.maxActiveCells;
		u.maxReadback = std::min( baseUniforms.maxReadback > 0u ? baseUniforms.maxReadback : cfg.maxReadback,
								  cfg.maxReadback );
		u.layerCount = uint32_t( hostLayers.size() );
		if ( hiZTexture == nil ) {
			u.enableHiZ = 0u;
		}
		if ( u.candidateGridWidth == 0u || u.candidateGridHeight == 0u ) {
			// When camera and player are far apart, bound the camera scan box to the camera only;
			// resetAndCullPlacementCells always enumerates the deduplicated player inner-ring window
			// separately.
			const double radius = double( std::max( u.maxGlobalDistanceCm, u.innerRingKeepRadiusCm ) );
			const double invCell = 1.0 / double( std::max( u.cellSizeCm, 1.0f ) );
			const int32_t cMinX = int32_t( std::floor( ( double( u.cameraPosCm.x ) - radius ) * invCell ) );
			const int32_t cMaxX = int32_t( std::floor( ( double( u.cameraPosCm.x ) + radius ) * invCell ) );
			const int32_t cMinY = int32_t( std::floor( ( double( u.cameraPosCm.y ) - radius ) * invCell ) );
			const int32_t cMaxY = int32_t( std::floor( ( double( u.cameraPosCm.y ) + radius ) * invCell ) );
			u.candidateMinCellX = cMinX;
			u.candidateMinCellY = cMinY;
			u.candidateGridWidth = uint32_t( std::max<int32_t>( 1, cMaxX - cMinX + 1 ) );
			u.candidateGridHeight = uint32_t( std::max<int32_t>( 1, cMaxY - cMinY + 1 ) );
		}

		const uint64_t ticket = nextSubmitTicket++;
		const uint32_t rbSlot = uint32_t( ( ticket - 1u ) % kReadbackSlots );

		id<MTLTexture> boundHiZ = ( hiZTexture != nil ) ? hiZTexture : dummyHiZTex;
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		require( enc != nil, "Failed to create compute encoder for ProceduralPlacement" );
		enc.label =
			( cfg.gridRes <= 32u ) ? @"ProceduralPlacement SRAM Mega-Kernel" : @"ProceduralPlacement Two-Phase";

		const size_t layersBytes = hostLayers.size() * sizeof( PlacementLayerDesc );
		const auto bindLayers = [&]( id<MTLComputeCommandEncoder> e, NSUInteger idx ) {
			if ( layersBytes <= 4096u ) {
				[e setBytes:hostLayers.data() length:layersBytes atIndex:idx];
			} else {
				[e setBuffer:layersBuf offset:0 atIndex:idx];
			}
		};

		// 1. Merged single-TG reset + cell frustum/distance cull + indirect dispatch args prep
		[enc setComputePipelineState:psoResetAndCull];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		bindLayers( enc, 1 );
		[enc setBuffer:drawArgsBuf offset:0 atIndex:2];
		[enc setBuffer:activeCellsBuf offset:0 atIndex:3];
		[enc setBuffer:countersBuf offset:0 atIndex:4];
		[enc setBuffer:dispatchArgsBuf offset:0 atIndex:5];
		[enc setBuffer:readbackCountBuf[rbSlot] offset:0 atIndex:6];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		if ( cfg.gridRes <= 32u ) {
			// 2. Single-dispatch 16x16 sub-tiled SRAM mega-kernel (ONLY 2 dispatches + 1 barrier total!)
			//    64 threads (2 SIMD32) per 16x16 tile -> 4 TGs/cell saturating all 40 M5 Max cores.
			const bool useHiZ = ( u.enableHiZ != 0u );
			const bool useFrust = ( u.enableFrustumCull != 0u );
			[enc setComputePipelineState:getMegaPipeline( useHiZ, useFrust )];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			bindLayers( enc, 1 );
			[enc setBuffer:activeCellsBuf offset:0 atIndex:2];
			[enc setBuffer:instancesBuf offset:0 atIndex:3];
			[enc setBuffer:drawArgsBuf offset:0 atIndex:4];
			[enc setBuffer:readbackEntriesBuf[rbSlot] offset:0 atIndex:5];
			[enc setBuffer:countersBuf offset:0 atIndex:6];
			[enc setBuffer:readbackCountBuf[rbSlot] offset:0 atIndex:7];
			[enc setTexture:terrainHeightNormal atIndex:0];
			[enc setTexture:biomeSplat atIndex:1];
			[enc setTexture:roadRiverSdf atIndex:2];
			if ( useHiZ ) {
				[enc setTexture:boundHiZ atIndex:3];
			}
			[enc dispatchThreadgroupsWithIndirectBuffer:dispatchArgsBuf
								   indirectBufferOffset:0
								  threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
		} else {
			// General multi-pass fallback for high-resolution cells (gridRes > 32)
			uint32_t maskParity = 0u;
			[enc setComputePipelineState:psoClearMasks];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:activeCellsBuf offset:0 atIndex:1];
			[enc setTexture:terrainHeightNormal atIndex:0];
			[enc setTexture:biomeSplat atIndex:1];
			[enc setTexture:roadRiverSdf atIndex:2];
			[enc setTexture:exclusionMaskTex[maskParity] atIndex:3];
			[enc setTexture:microclimateTex[maskParity] atIndex:4];
			[enc dispatchThreadgroupsWithIndirectBuffer:dispatchArgsBuf
								   indirectBufferOffset:0
								  threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];

			for ( uint32_t l = 0; l < u.layerCount; ++l ) {
				const PlacementLayerDesc& layer = hostLayers[l];
				[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

				[enc setComputePipelineState:psoDensityPhase1];
				[enc setBytes:&u length:sizeof( u ) atIndex:0];
				[enc setBuffer:layersBuf offset:0 atIndex:1];
				[enc setBuffer:activeCellsBuf offset:0 atIndex:2];
				[enc setBuffer:countersBuf offset:0 atIndex:3];
				[enc setBytes:&l length:sizeof( l ) atIndex:4];
				[enc setTexture:terrainHeightNormal atIndex:0];
				[enc setTexture:biomeSplat atIndex:1];
				[enc setTexture:roadRiverSdf atIndex:2];
				[enc setTexture:exclusionMaskTex[maskParity] atIndex:3];
				[enc setTexture:microclimateTex[maskParity] atIndex:4];
				[enc setTexture:densityArrayTex atIndex:5];
				[enc dispatchThreadgroupsWithIndirectBuffer:dispatchArgsBuf
									   indirectBufferOffset:0
									  threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];

				[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

				const bool stampsMasks =
					( ( layer.flags & ( kPlacementWritesExclusion | kPlacementWritesMicroclimate ) ) != 0u );
				if ( stampsMasks ) {
					const uint32_t nextParity = maskParity ^ 1u;
					[enc setComputePipelineState:psoStampMasks];
					[enc setBytes:&u length:sizeof( u ) atIndex:0];
					[enc setBuffer:layersBuf offset:0 atIndex:1];
					[enc setBuffer:activeCellsBuf offset:0 atIndex:2];
					[enc setBytes:&l length:sizeof( l ) atIndex:3];
					[enc setTexture:terrainHeightNormal atIndex:0];
					[enc setTexture:biomeSplat atIndex:1];
					[enc setTexture:roadRiverSdf atIndex:2];
					[enc setTexture:densityArrayTex atIndex:3];
					[enc setTexture:exclusionMaskTex[maskParity] atIndex:4];
					[enc setTexture:microclimateTex[maskParity] atIndex:5];
					[enc setTexture:exclusionMaskTex[nextParity] atIndex:6];
					[enc setTexture:microclimateTex[nextParity] atIndex:7];
					[enc dispatchThreadgroupsWithIndirectBuffer:dispatchArgsBuf
										   indirectBufferOffset:0
										  threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
					maskParity = nextParity;
					[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
				}

				[enc setComputePipelineState:psoDiscretizePhase2];
				[enc setBytes:&u length:sizeof( u ) atIndex:0];
				[enc setBuffer:layersBuf offset:0 atIndex:1];
				[enc setBuffer:activeCellsBuf offset:0 atIndex:2];
				[enc setBuffer:instancesBuf offset:0 atIndex:3];
				[enc setBuffer:drawArgsBuf offset:0 atIndex:4];
				[enc setBuffer:readbackEntriesBuf[rbSlot] offset:0 atIndex:5];
				[enc setBuffer:countersBuf offset:0 atIndex:6];
				[enc setBytes:&l length:sizeof( l ) atIndex:7];
				[enc setTexture:terrainHeightNormal atIndex:0];
				[enc setTexture:biomeSplat atIndex:1];
				[enc setTexture:roadRiverSdf atIndex:2];
				[enc setTexture:densityArrayTex atIndex:3];
				[enc setTexture:microclimateTex[maskParity] atIndex:4];
				[enc setTexture:boundHiZ atIndex:5];
				[enc dispatchThreadgroupsWithIndirectBuffer:dispatchArgsBuf
									   indirectBufferOffset:0
									  threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
			}

			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			[enc setComputePipelineState:psoFinalize];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:layersBuf offset:0 atIndex:1];
			[enc setBuffer:drawArgsBuf offset:0 atIndex:2];
			[enc setBuffer:countersBuf offset:0 atIndex:3];
			[enc setBuffer:readbackCountBuf[rbSlot] offset:0 atIndex:4];
			[enc dispatchThreads:MTLSizeMake( std::max( 1u, u.layerCount ), 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
		}

		[enc endEncoding];

		// Lock-free asynchronous GPU->CPU completion notification (zero mutexes, zero main-thread stalls!)
		std::shared_ptr<ReadbackSyncState> sync = syncState;
		[cmd addCompletedHandler:^( id<MTLCommandBuffer> cb ) {
		  const bool succeeded = ( cb.status == MTLCommandBufferStatusCompleted );
		  if ( succeeded ) {
			  sync->slotTicket[rbSlot].store( ticket, std::memory_order_release );
			  const uint64_t packed = ( ticket << 1u ) | uint64_t( rbSlot & 1u );
			  uint64_t cur = sync->latestCompletedPacked.load( std::memory_order_relaxed );
			  while ( ( packed >> 1u ) >= ( cur >> 1u ) &&
					  !sync->latestCompletedPacked.compare_exchange_weak(
						  cur, packed, std::memory_order_release, std::memory_order_relaxed ) ) {
			  }
		  }
		  uint64_t fin = sync->latestFinishedTicket.load( std::memory_order_relaxed );
		  while ( ticket > fin &&
				  !sync->latestFinishedTicket.compare_exchange_weak(
					  fin, ticket, std::memory_order_release, std::memory_order_relaxed ) ) {
		  }
		  sync->latestFinishedTicket.notify_all();
		}];

		return rbSlot;
	}

	// Optional lock-free synchronization helper for deterministic tests awaiting the latest
	// submitted async completion handler before calling pollInnerRingDiff().
	void waitForCompletedReadback() const {
		const uint64_t target = ( nextSubmitTicket > 1u ) ? ( nextSubmitTicket - 1u ) : 0u;
		if ( target == 0u ) {
			return;
		}
		uint64_t cur = syncState->latestFinishedTicket.load( std::memory_order_acquire );
		while ( cur < target ) {
			syncState->latestFinishedTicket.wait( cur, std::memory_order_acquire );
			cur = syncState->latestFinishedTicket.load( std::memory_order_acquire );
		}
	}

	// Lock-free, zero-allocation non-blocking async poll: consumes latest completed double-buffered
	// readback slot without mutexes or per-poll heap allocations!
	std::optional<PlacementStreamingDiff>
	pollInnerRingDiff( Registry& registry, const std::function<void( const SpawnedInstance& )>& onSpawn = {},
					   const std::function<void( const DespawnedInstance& )>& onDespawn = {} ) {
		const uint64_t packed = syncState->latestCompletedPacked.load( std::memory_order_acquire );
		const uint64_t readyTicket = packed >> 1u;
		if ( readyTicket <= lastConsumedTicket ) {
			return std::nullopt;
		}
		const uint32_t readySlot = static_cast<uint32_t>( packed & 1u );
		const auto* meta = static_cast<const uint32_t*>( readbackCountBuf[readySlot].contents );
		const uint32_t rawCount = meta[0];
		const uint32_t count = std::min( rawCount, cfg.maxReadback );
		const bool truncated = ( meta[1] != 0u ) || ( rawCount > cfg.maxReadback );
		const auto* ptr =
			static_cast<const ProceduralReadbackEntry*>( readbackEntriesBuf[readySlot].contents );
		readbackScratch_.assign( ptr, ptr + count );

		lastConsumedTicket = readyTicket;
		return applyReadbackSlice( registry, readyTicket, readbackScratch_, truncated, onSpawn, onDespawn );
	}

	// Explicit slot sync (for callers/tests that already synchronized on the command buffer).
	PlacementStreamingDiff
	syncInnerRingFromSlot( Registry& registry, uint32_t slot,
						   const std::function<void( const SpawnedInstance& )>& onSpawn = {},
						   const std::function<void( const DespawnedInstance& )>& onDespawn = {} ) {
		require( slot < kReadbackSlots, "Readback slot out of range" );
		const uint64_t ticket = syncState->slotTicket[slot].load( std::memory_order_acquire );
		if ( ticket > lastConsumedTicket ) {
			lastConsumedTicket = ticket;
		}
		const auto* meta = static_cast<const uint32_t*>( readbackCountBuf[slot].contents );
		const uint32_t rawCount = meta[0];
		const uint32_t count = std::min( rawCount, cfg.maxReadback );
		const bool truncated = ( meta[1] != 0u ) || ( rawCount > cfg.maxReadback );
		const auto* ptr = static_cast<const ProceduralReadbackEntry*>( readbackEntriesBuf[slot].contents );
		readbackScratch_.assign( ptr, ptr + count );
		return applyReadbackSlice( registry, ticket, readbackScratch_, truncated, onSpawn, onDespawn );
	}

	void clearInnerRingEntities( Registry& registry ) {
		for ( const auto& [id, rec] : activeEntities ) {
			(void)id;
			(void)registry.destroy( rec.entity );
		}
		activeEntities.clear();
	}

	static void encodeReadbackBuffer( id<MTLCommandBuffer> cmd, id<MTLBuffer> srcPrivate,
									  id<MTLBuffer> dstShared, size_t bytes ) {
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		require( blit != nil, "Failed to create blit encoder for placement readback" );
		[blit copyFromBuffer:srcPrivate sourceOffset:0 toBuffer:dstShared destinationOffset:0 size:bytes];
		[blit endEncoding];
	}

	// Accessors
	id<MTLBuffer> instancesBuffer() const noexcept { return instancesBuf; }
	id<MTLBuffer> drawArgsBuffer() const noexcept { return drawArgsBuf; }
	id<MTLBuffer> countersBuffer() const noexcept { return countersBuf; }
	id<MTLBuffer> activeCellsBuffer() const noexcept { return activeCellsBuf; }
	id<MTLTexture> densityArrayTexture() const noexcept { return densityArrayTex; }
	size_t liveInnerRingEntityCount() const noexcept { return activeEntities.size(); }
	const Config& config() const noexcept { return cfg; }
};

#endif // __OBJC__

} // namespace engine::world::placement
