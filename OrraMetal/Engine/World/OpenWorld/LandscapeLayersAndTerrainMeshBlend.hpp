#pragma once
#ifndef ORRA_ENGINE_WORLD_OPENWORLD_LANDSCAPE_LAYERS_AND_TERRAIN_MESH_BLEND_HPP_INCLUDED
#define ORRA_ENGINE_WORLD_OPENWORLD_LANDSCAPE_LAYERS_AND_TERRAIN_MESH_BLEND_HPP_INCLUDED

// ============================================================================
// Decima Open-World Crafting — Non-Destructive Layered Landscape & Stamp Stack
// + Seamless Mesh-to-Terrain Contact Skirt Blending & Hierarchical SVT Decals
// Host C++20 Engine, Strict Mirrored JSON Config Schema & Metal 3.1 GPU Compute
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/World/OpenWorld/LandscapeLayersAndTerrainMeshBlend.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Render/MetalEncoding.hpp"
#endif

namespace engine::world::openworld {

// ============================================================================
// Mirrored Configuration Schema (Zero Hard-Coded Policy Caps!)
// Mirrored path:
//   Engine/Config/World/OpenWorld/landscape_layers_and_terrain_mesh_blend_config.json
// ============================================================================

struct LandscapeBudgetConfig {
	uint32_t maxEditLayers = 16u;
	uint32_t maxStamps = 512u;
	uint32_t maxSvtWorldDecals = 512u;
	uint32_t tileRes = 64u;
	uint32_t worldTilesX = 32u;
	uint32_t worldTilesY = 32u;
	uint32_t dirtyTileBatchSize = 16u;
	uint32_t maxSkirtBatch = 4096u;
	uint32_t maxVramBudgetBytes = 10485760u; // 10 MiB default ceiling (configurable upward)

	[[nodiscard]] bool operator==( const LandscapeBudgetConfig& ) const noexcept = default;
};

struct LandscapeWorldLayoutConfig {
	float worldOriginXM = -1024.0f;
	float worldOriginYM = -1024.0f;
	float tileSpanM = 64.0f;
	float baseElevationM = 0.0f;
	float baseNoiseAmpM = 18.0f;
	float baseNoiseFreq = 0.004f;
	float erosionAmpM = 2.4f;
	float erosionFreq = 0.025f;
	float sdfNarrowBandM = 4.0f;

	[[nodiscard]] bool operator==( const LandscapeWorldLayoutConfig& ) const noexcept = default;
};

struct MeshSkirtBlendConfig {
	float defaultBlendHeightM = 0.55f;
	float normalFalloffExp = 1.35f;
	float noiseBreakupAmp = 0.35f;
	float noiseBreakupFreq = 2.8f;
	float snowLipGain = 0.85f;
	float wetnessTransfer = 1.25f;

	[[nodiscard]] bool operator==( const MeshSkirtBlendConfig& ) const noexcept = default;
};

struct SvtWorldDecalsConfig {
	float defaultFadeStartDistM = 45.0f;
	float defaultFadeEndDistM = 120.0f;
	float snowDriftBaseDepthM = 0.25f;
	uint32_t svtPhysicalTilesX = 12u;
	uint32_t svtPhysicalTilesY = 12u;
	uint32_t svtMipLevels = 10u;

	[[nodiscard]] bool operator==( const SvtWorldDecalsConfig& ) const noexcept = default;
};

struct LandscapeLayersAndTerrainMeshBlendConfig {
	bool enabled = true;
	uint32_t deterministicSeed = 20260417u;
	bool strictZeroAllocSteadyState = true;
	LandscapeBudgetConfig budgets{};
	LandscapeWorldLayoutConfig worldLayout{};
	MeshSkirtBlendConfig meshSkirtBlend{};
	SvtWorldDecalsConfig svtWorldDecals{};

	[[nodiscard]] bool operator==( const LandscapeLayersAndTerrainMeshBlendConfig& ) const noexcept = default;

	[[nodiscard]] uint64_t estimateGpuVramBytes() const noexcept {
		if ( !enabled ) {
			return 0ull;
		}
		const uint64_t tileTexels = uint64_t( budgets.tileRes ) * uint64_t( budgets.tileRes );
		const uint64_t batchTexels = uint64_t( budgets.dirtyTileBatchSize ) * tileTexels;
		uint64_t bytes = 0ull;
		bytes += uint64_t( budgets.maxEditLayers ) * sizeof( LandscapeLayerGpu );
		bytes += uint64_t( budgets.maxStamps ) * sizeof( LandscapeStampGpu );
		bytes += uint64_t( budgets.maxSvtWorldDecals ) * sizeof( WorldSvtDecalGpu );
		bytes += uint64_t( budgets.dirtyTileBatchSize ) * sizeof( DirtyTileDispatchGpu );
		bytes += batchTexels * sizeof( BakedTileTexelGpu );
		bytes += batchTexels * sizeof( SvtDecalTileTexelGpu );
		bytes += uint64_t( budgets.maxSkirtBatch ) * sizeof( TerrainMeshSkirtInput );
		bytes += uint64_t( budgets.maxSkirtBatch ) * sizeof( TerrainMeshSkirtOutput );
		return bytes;
	}

	[[nodiscard]] bool isValid() const noexcept {
		const bool resPow2 = ( budgets.tileRes >= 8u ) && ( ( budgets.tileRes & ( budgets.tileRes - 1u ) ) == 0u );
		const uint64_t totalTiles = uint64_t( budgets.worldTilesX ) * uint64_t( budgets.worldTilesY );
		const uint64_t batchTexels = uint64_t( budgets.dirtyTileBatchSize ) * uint64_t( budgets.tileRes ) *
									 uint64_t( budgets.tileRes );
		return deterministicSeed >= 1u && budgets.maxEditLayers >= 1u && budgets.maxStamps >= 1u &&
			   budgets.maxSvtWorldDecals >= 1u && resPow2 && budgets.worldTilesX >= 1u &&
			   budgets.worldTilesY >= 1u && totalTiles <= ( uint64_t( 1u ) << 24u ) &&
			   budgets.dirtyTileBatchSize >= 1u && batchTexels <= ( uint64_t( 1u ) << 26u ) &&
			   budgets.maxSkirtBatch >= 1u && budgets.maxVramBudgetBytes >= 65536u &&
			   worldLayout.tileSpanM > 0.0f && worldLayout.baseNoiseAmpM >= 0.0f &&
			   worldLayout.baseNoiseFreq > 0.0f && worldLayout.erosionAmpM >= 0.0f &&
			   worldLayout.erosionFreq > 0.0f && worldLayout.sdfNarrowBandM > 0.0f &&
			   meshSkirtBlend.defaultBlendHeightM > 0.0f && meshSkirtBlend.normalFalloffExp > 0.0f &&
			   meshSkirtBlend.noiseBreakupAmp >= 0.0f && meshSkirtBlend.noiseBreakupAmp <= 1.0f &&
			   meshSkirtBlend.noiseBreakupFreq > 0.0f && meshSkirtBlend.snowLipGain >= 0.0f &&
			   meshSkirtBlend.wetnessTransfer > 0.0f && svtWorldDecals.defaultFadeStartDistM >= 0.0f &&
			   svtWorldDecals.defaultFadeEndDistM > svtWorldDecals.defaultFadeStartDistM &&
			   svtWorldDecals.snowDriftBaseDepthM >= 0.0f && svtWorldDecals.svtPhysicalTilesX >= 1u &&
			   svtWorldDecals.svtPhysicalTilesY >= 1u && svtWorldDecals.svtMipLevels >= 1u &&
			   svtWorldDecals.svtMipLevels <= 12u;
	}

	[[nodiscard]] static engine::core::ConfigResult<LandscapeLayersAndTerrainMeshBlendConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		LandscapeLayersAndTerrainMeshBlendConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.deterministicSeed = r.requireUintAtLeast( "deterministic_seed", 1u );
		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );

		r.requireObject( "budgets", [&]( engine::core::ConfigReader& b ) {
			// Lower-bounded validation so upward policy overrides always succeed cleanly.
			cfg.budgets.maxEditLayers = b.requireUintAtLeast( "max_edit_layers", 1u );
			cfg.budgets.maxStamps = b.requireUintAtLeast( "max_stamps", 1u );
			cfg.budgets.maxSvtWorldDecals = b.requireUintAtLeast( "max_svt_world_decals", 1u );
			cfg.budgets.tileRes = b.requirePowerOfTwoUint( "tile_res", 8u, 4096u );
			cfg.budgets.worldTilesX = b.requireUintAtLeast( "world_tiles_x", 1u, 16384u );
			cfg.budgets.worldTilesY = b.requireUintAtLeast( "world_tiles_y", 1u, 16384u );
			cfg.budgets.dirtyTileBatchSize = b.requireUintAtLeast( "dirty_tile_batch_size", 1u );
			cfg.budgets.maxSkirtBatch = b.requireUintAtLeast( "max_skirt_batch", 1u );
			cfg.budgets.maxVramBudgetBytes = b.requireUintAtLeast( "max_vram_budget_bytes", 65536u );
			if ( b.ok() &&
				 uint64_t( cfg.budgets.worldTilesX ) * uint64_t( cfg.budgets.worldTilesY ) >
					 ( uint64_t( 1u ) << 24u ) ) {
				b.fail( engine::core::ConfigErrorCode::RangeViolation, "world_tiles_y",
						"world tile grid exceeds safe 24-bit dirty bitset bound" );
			}
			if ( b.ok() &&
				 uint64_t( cfg.budgets.dirtyTileBatchSize ) * uint64_t( cfg.budgets.tileRes ) *
						 uint64_t( cfg.budgets.tileRes ) >
					 ( uint64_t( 1u ) << 26u ) ) {
				b.fail( engine::core::ConfigErrorCode::RangeViolation, "dirty_tile_batch_size",
						"dirty tile batch texel count exceeds safe 32-bit dispatch bound" );
			}
		} );

		r.requireObject( "world_layout", [&]( engine::core::ConfigReader& wl ) {
			cfg.worldLayout.worldOriginXM = wl.requireFloat( "world_origin_x_m", -1.0e7f, 1.0e7f );
			cfg.worldLayout.worldOriginYM = wl.requireFloat( "world_origin_y_m", -1.0e7f, 1.0e7f );
			cfg.worldLayout.tileSpanM = wl.requireFloatAtLeast( "tile_span_m", 1.0f, 1.0e5f );
			cfg.worldLayout.baseElevationM = wl.requireFloat( "base_elevation_m", -1.0e5f, 1.0e5f );
			cfg.worldLayout.baseNoiseAmpM = wl.requireFloatAtLeast( "base_noise_amp_m", 0.0f, 1.0e4f );
			cfg.worldLayout.baseNoiseFreq = wl.requireFloat( "base_noise_freq", 1.0e-6f, 10.0f );
			cfg.worldLayout.erosionAmpM = wl.requireFloatAtLeast( "erosion_amp_m", 0.0f, 1.0e4f );
			cfg.worldLayout.erosionFreq = wl.requireFloat( "erosion_freq", 1.0e-6f, 10.0f );
			cfg.worldLayout.sdfNarrowBandM = wl.requireFloatAtLeast( "sdf_narrow_band_m", 0.05f, 1000.0f );
		} );

		r.requireObject( "mesh_skirt_blend", [&]( engine::core::ConfigReader& ms ) {
			cfg.meshSkirtBlend.defaultBlendHeightM =
				ms.requireFloatAtLeast( "default_blend_height_m", 0.01f, 15.0f );
			cfg.meshSkirtBlend.normalFalloffExp = ms.requireFloat( "normal_falloff_exp", 0.1f, 16.0f );
			cfg.meshSkirtBlend.noiseBreakupAmp = ms.requireFloat( "noise_breakup_amp", 0.0f, 1.0f );
			cfg.meshSkirtBlend.noiseBreakupFreq = ms.requireFloat( "noise_breakup_freq", 0.01f, 500.0f );
			cfg.meshSkirtBlend.snowLipGain = ms.requireFloat( "snow_lip_gain", 0.0f, 8.0f );
			cfg.meshSkirtBlend.wetnessTransfer = ms.requireFloat( "wetness_transfer", 0.1f, 8.0f );
		} );

		r.requireObject( "svt_world_decals", [&]( engine::core::ConfigReader& sd ) {
			cfg.svtWorldDecals.defaultFadeStartDistM =
				sd.requireFloatAtLeast( "default_fade_start_dist_m", 0.0f, 1.0e5f );
			cfg.svtWorldDecals.defaultFadeEndDistM =
				sd.requireFloatAtLeast( "default_fade_end_dist_m", 0.1f, 1.0e5f );
			cfg.svtWorldDecals.snowDriftBaseDepthM =
				sd.requireFloat( "snow_drift_base_depth_m", 0.0f, 10.0f );
			cfg.svtWorldDecals.svtPhysicalTilesX = sd.requireUintAtLeast( "svt_physical_tiles_x", 1u, 16u );
			cfg.svtWorldDecals.svtPhysicalTilesY = sd.requireUintAtLeast( "svt_physical_tiles_y", 1u, 16u );
			cfg.svtWorldDecals.svtMipLevels = sd.requireUint( "svt_mip_levels", 1u, 12u );
			if ( sd.ok() && cfg.svtWorldDecals.defaultFadeEndDistM <= cfg.svtWorldDecals.defaultFadeStartDistM ) {
				sd.fail( engine::core::ConfigErrorCode::RangeViolation, "default_fade_end_dist_m",
						 "default_fade_end_dist_m must be strictly greater than default_fade_start_dist_m" );
			}
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<LandscapeLayersAndTerrainMeshBlendConfig>( std::move( st ).error() );
		}
		if ( !cfg.isValid() ) {
			return engine::core::configErr<LandscapeLayersAndTerrainMeshBlendConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				std::string( filePath ),
				{},
				0u,
				0u,
				"landscape layers & terrain mesh blend configuration invariant violated",
			} );
		}
		return engine::core::configOk<LandscapeLayersAndTerrainMeshBlendConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const LandscapeLayersAndTerrainMeshBlendConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<LandscapeLayersAndTerrainMeshBlendConfig>(
			"World/OpenWorld/LandscapeLayersAndTerrainMeshBlend" );
	}
};

static_assert( std::is_trivially_copyable_v<LandscapeLayersAndTerrainMeshBlendConfig>,
			   "LandscapeLayersAndTerrainMeshBlendConfig must be trivially copyable POD" );

// ============================================================================
// World AABB Helpers for Exact Regional Dirty-Tile Localization
// ============================================================================

struct WorldAabb2D {
	float minX = 0.0f;
	float minY = 0.0f;
	float maxX = 0.0f;
	float maxY = 0.0f;
};

[[nodiscard]] inline WorldAabb2D computeStampWorldAabb( const LandscapeStampGpu& s ) noexcept {
	const float outerR = std::max( s.radiusM, 0.0f ) + std::max( s.falloffWidthM, 0.0f );
	float ex = outerR;
	float ey = outerR;
	if ( s.shapeKind == kShapeSplineStrip ) {
		const float halfLen = std::max( s.shapeParam, 0.0f );
		const float c = std::fabs( std::cos( s.rotationRad ) );
		const float sn = std::fabs( std::sin( s.rotationRad ) );
		ex = c * halfLen + outerR;
		ey = sn * halfLen + outerR;
	}
	return WorldAabb2D{ s.worldCenterX - ex, s.worldCenterY - ey, s.worldCenterX + ex, s.worldCenterY + ey };
}

[[nodiscard]] inline WorldAabb2D computeDecalWorldAabb( const WorldSvtDecalGpu& d ) noexcept {
	const float hx = std::max( d.halfExtentX, 0.0f );
	const float hy = std::max( d.halfExtentY, 0.0f );
	const float c = std::fabs( std::cos( d.rotationRad ) );
	const float sn = std::fabs( std::sin( d.rotationRad ) );
	const float ex = c * hx + sn * hy;
	const float ey = sn * hx + c * hy;
	return WorldAabb2D{ d.worldPosX - ex, d.worldPosY - ey, d.worldPosX + ex, d.worldPosY + ey };
}

struct DefaultLandscapeLayerIds {
	uint32_t macroLayerId = kInvalidLandscapeId;
	uint32_t erosionLayerId = kInvalidLandscapeId;
	uint32_t stampsLayerId = kInvalidLandscapeId;
	uint32_t splineFlattenLayerId = kInvalidLandscapeId;
};

struct LandscapePointSample {
	float heightM = 0.0f;
	float sdf3DM = 0.0f;
	float sdfCarveM = 0.0f;
	uint32_t materialId = 0u;
	uint32_t flags = kTexelFlagNone;
};

// ============================================================================
// Host C++20 Non-Destructive Layer Stack, Dirty-Tile Bitset & SVT Decal Engine
//   - Zero steady-state heap allocations after configure()
//   - Exact AABB dirty-tile bitset (O(changed tiles) regional rebake)
//   - Zero-cost disabled path (0 B heap when cfg.enabled == false)
// ============================================================================

class LandscapeLayerStackEngine {
	LandscapeLayersAndTerrainMeshBlendConfig cfg_{};
	std::vector<LandscapeLayerGpu> layers_{};
	std::vector<LandscapeLayerGpu> sortedLayers_{};
	std::vector<LandscapeStampGpu> stamps_{};
	std::vector<WorldSvtDecalGpu> decals_{};
	std::vector<uint32_t> decalIds_{};
	std::vector<WorldSvtDecalGpu> sortedDecals_{};
	std::vector<uint64_t> dirtyTileBits_{};

	uint32_t nextLayerId_ = 0u;
	uint32_t nextStampId_ = 1u;
	uint32_t nextDecalId_ = 1u;
	uint64_t stackRevision_ = 0ull;

	[[nodiscard]] size_t totalTileCount() const noexcept {
		return size_t( cfg_.budgets.worldTilesX ) * size_t( cfg_.budgets.worldTilesY );
	}

	void setTileDirtyBit( uint32_t tx, uint32_t ty ) noexcept {
		if ( tx >= cfg_.budgets.worldTilesX || ty >= cfg_.budgets.worldTilesY ) {
			return;
		}
		const size_t idx = size_t( ty ) * size_t( cfg_.budgets.worldTilesX ) + size_t( tx );
		const size_t word = idx >> 6u;
		if ( word < dirtyTileBits_.size() ) {
			dirtyTileBits_[word] |= ( uint64_t( 1u ) << ( idx & 63u ) );
		}
	}

	// Zero-allocation in-place stable insertion sort for ordered edit layers.
	void rebuildSortedLayers() noexcept {
		sortedLayers_.clear();
		for ( const auto& l : layers_ ) {
			sortedLayers_.push_back( l );
		}
		for ( size_t i = 1u; i < sortedLayers_.size(); ++i ) {
			const LandscapeLayerGpu key = sortedLayers_[i];
			size_t j = i;
			while ( j > 0u ) {
				const auto& prev = sortedLayers_[j - 1u];
				const bool prevAfter = ( prev.orderIndex > key.orderIndex ) ||
									   ( prev.orderIndex == key.orderIndex && prev.layerId > key.layerId );
				if ( !prevAfter ) {
					break;
				}
				sortedLayers_[j] = prev;
				--j;
			}
			sortedLayers_[j] = key;
		}
	}

	// Zero-allocation in-place stable insertion sort for ascending decal priority.
	void rebuildSortedDecals() noexcept {
		sortedDecals_.clear();
		for ( const auto& d : decals_ ) {
			sortedDecals_.push_back( d );
		}
		for ( size_t i = 1u; i < sortedDecals_.size(); ++i ) {
			const WorldSvtDecalGpu key = sortedDecals_[i];
			size_t j = i;
			while ( j > 0u && sortedDecals_[j - 1u].priority > key.priority ) {
				sortedDecals_[j] = sortedDecals_[j - 1u];
				--j;
			}
			sortedDecals_[j] = key;
		}
	}

	void markLayerRegionDirty( uint32_t layerId ) noexcept {
		for ( const auto& l : layers_ ) {
			if ( l.layerId == layerId ) {
				if ( l.layerKind == kLayerMacro || l.layerKind == kLayerErosion ) {
					markAllTilesDirty();
					return;
				}
				break;
			}
		}
		for ( const auto& s : stamps_ ) {
			if ( s.layerIndex == layerId ) {
				const WorldAabb2D box = computeStampWorldAabb( s );
				(void)markDirtyRegion( box.minX, box.minY, box.maxX, box.maxY );
			}
		}
	}

public:
	LandscapeLayerStackEngine() noexcept = default;
	explicit LandscapeLayerStackEngine( const LandscapeLayersAndTerrainMeshBlendConfig& cfg ) { configure( cfg ); }

	void configure( const LandscapeLayersAndTerrainMeshBlendConfig& cfg ) {
		cfg_ = cfg;
		layers_.clear();
		sortedLayers_.clear();
		stamps_.clear();
		decals_.clear();
		decalIds_.clear();
		sortedDecals_.clear();
		dirtyTileBits_.clear();
		nextLayerId_ = 0u;
		nextStampId_ = 1u;
		nextDecalId_ = 1u;
		stackRevision_ = 0ull;

		if ( !cfg_.enabled ) {
			layers_.shrink_to_fit();
			sortedLayers_.shrink_to_fit();
			stamps_.shrink_to_fit();
			decals_.shrink_to_fit();
			decalIds_.shrink_to_fit();
			sortedDecals_.shrink_to_fit();
			dirtyTileBits_.shrink_to_fit();
			return;
		}

		// Pre-allocate all steady-state capacities once up front (0 heap allocs during editing/baking!).
		layers_.reserve( cfg_.budgets.maxEditLayers );
		sortedLayers_.reserve( cfg_.budgets.maxEditLayers );
		stamps_.reserve( cfg_.budgets.maxStamps );
		decals_.reserve( cfg_.budgets.maxSvtWorldDecals );
		decalIds_.reserve( cfg_.budgets.maxSvtWorldDecals );
		sortedDecals_.reserve( cfg_.budgets.maxSvtWorldDecals );

		const size_t wordCount = ( totalTileCount() + 63u ) / 64u;
		dirtyTileBits_.assign( wordCount, 0ull );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] const LandscapeLayersAndTerrainMeshBlendConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] uint64_t revision() const noexcept { return stackRevision_; }
	[[nodiscard]] uint32_t tilesX() const noexcept { return cfg_.budgets.worldTilesX; }
	[[nodiscard]] uint32_t tilesY() const noexcept { return cfg_.budgets.worldTilesY; }
	[[nodiscard]] uint32_t tileRes() const noexcept { return cfg_.budgets.tileRes; }
	[[nodiscard]] std::span<const LandscapeLayerGpu> orderedLayers() const noexcept { return sortedLayers_; }
	[[nodiscard]] std::span<const LandscapeStampGpu> stamps() const noexcept { return stamps_; }
	[[nodiscard]] std::span<const WorldSvtDecalGpu> sortedDecals() const noexcept { return sortedDecals_; }

	// Convenience helper initializing the canonical Decima ordered stack:
	//   0: Macro -> 1: Erosion -> 2: Stamps -> 3: SplineFlatten
	DefaultLandscapeLayerIds initDefaultOrderedStack() noexcept {
		DefaultLandscapeLayerIds ids{};
		if ( !cfg_.enabled ) {
			return ids;
		}
		ids.macroLayerId = addLayer( kLayerMacro, 0u, 1.0f, 1.0f, true );
		ids.erosionLayerId = addLayer( kLayerErosion, 1u, 1.0f, 1.0f, true );
		ids.stampsLayerId = addLayer( kLayerStamps, 2u, 1.0f, 1.0f, true );
		ids.splineFlattenLayerId = addLayer( kLayerSplineFlatten, 3u, 1.0f, 1.0f, true );
		return ids;
	}

	// ========================================================================
	// Non-Destructive Layer Management (Zero Steady-State Allocations)
	// ========================================================================

	[[nodiscard]] uint32_t addLayer( LandscapeLayerKind kind, uint32_t orderIndex, float opacity01 = 1.0f,
									 float heightScale = 1.0f, bool enabled = true ) noexcept {
		if ( !cfg_.enabled || layers_.size() >= cfg_.budgets.maxEditLayers ) {
			return kInvalidLandscapeId;
		}
		LandscapeLayerGpu layer{};
		layer.layerId = nextLayerId_++;
		layer.orderIndex = orderIndex;
		layer.layerKind = static_cast<uint32_t>( kind );
		layer.enabled = enabled ? 1u : 0u;
		layer.opacity01 = std::clamp( opacity01, 0.0f, 1.0f );
		layer.heightScale = heightScale;
		const bool wasImplicit = layers_.empty();
		layers_.push_back( layer );
		rebuildSortedLayers();
		++stackRevision_;
		if ( wasImplicit || ( enabled && ( kind == kLayerMacro || kind == kLayerErosion ) ) ) {
			markAllTilesDirty();
		} else if ( enabled ) {
			markLayerRegionDirty( layer.layerId );
		}
		return layer.layerId;
	}

	bool setLayerEnabled( uint32_t layerId, bool enabled ) noexcept {
		if ( !cfg_.enabled ) {
			return false;
		}
		for ( auto& l : layers_ ) {
			if ( l.layerId == layerId ) {
				const uint32_t next = enabled ? 1u : 0u;
				if ( l.enabled != next ) {
					l.enabled = next;
					rebuildSortedLayers();
					++stackRevision_;
					markLayerRegionDirty( layerId );
				}
				return true;
			}
		}
		return false;
	}

	bool setLayerOpacity( uint32_t layerId, float opacity01 ) noexcept {
		if ( !cfg_.enabled ) {
			return false;
		}
		for ( auto& l : layers_ ) {
			if ( l.layerId == layerId ) {
				l.opacity01 = std::clamp( opacity01, 0.0f, 1.0f );
				rebuildSortedLayers();
				++stackRevision_;
				markLayerRegionDirty( layerId );
				return true;
			}
		}
		return false;
	}

	bool reorderLayer( uint32_t layerId, uint32_t newOrderIndex ) noexcept {
		if ( !cfg_.enabled ) {
			return false;
		}
		for ( auto& l : layers_ ) {
			if ( l.layerId == layerId ) {
				if ( l.orderIndex != newOrderIndex ) {
					l.orderIndex = newOrderIndex;
					rebuildSortedLayers();
					++stackRevision_;
					markLayerRegionDirty( layerId );
				}
				return true;
			}
		}
		return false;
	}

	// ========================================================================
	// Non-Destructive Stamp Management (Exact AABB Dirty-Tile Marking!)
	// ========================================================================

	[[nodiscard]] uint32_t addStamp( LandscapeStampGpu stamp ) noexcept {
		if ( !cfg_.enabled || stamps_.size() >= cfg_.budgets.maxStamps ) {
			return kInvalidLandscapeId;
		}
		stamp.stampId = nextStampId_++;
		stamps_.push_back( stamp );
		++stackRevision_;
		const WorldAabb2D box = computeStampWorldAabb( stamp );
		(void)markDirtyRegion( box.minX, box.minY, box.maxX, box.maxY );
		return stamp.stampId;
	}

	bool moveStamp( uint32_t stampId, float newCenterX, float newCenterY ) noexcept {
		if ( !cfg_.enabled ) {
			return false;
		}
		for ( auto& s : stamps_ ) {
			if ( s.stampId == stampId ) {
				const WorldAabb2D oldBox = computeStampWorldAabb( s );
				s.worldCenterX = newCenterX;
				s.worldCenterY = newCenterY;
				const WorldAabb2D newBox = computeStampWorldAabb( s );
				++stackRevision_;
				(void)markDirtyRegion( oldBox.minX, oldBox.minY, oldBox.maxX, oldBox.maxY );
				(void)markDirtyRegion( newBox.minX, newBox.minY, newBox.maxX, newBox.maxY );
				return true;
			}
		}
		return false;
	}

	bool setStampEnabled( uint32_t stampId, bool enabled ) noexcept {
		if ( !cfg_.enabled ) {
			return false;
		}
		for ( auto& s : stamps_ ) {
			if ( s.stampId == stampId ) {
				const uint32_t next = enabled ? 1u : 0u;
				if ( s.enabled != next ) {
					s.enabled = next;
					++stackRevision_;
					const WorldAabb2D box = computeStampWorldAabb( s );
					(void)markDirtyRegion( box.minX, box.minY, box.maxX, box.maxY );
				}
				return true;
			}
		}
		return false;
	}

	bool updateStamp( uint32_t stampId, const LandscapeStampGpu& updated ) noexcept {
		if ( !cfg_.enabled ) {
			return false;
		}
		for ( auto& s : stamps_ ) {
			if ( s.stampId == stampId ) {
				const WorldAabb2D oldBox = computeStampWorldAabb( s );
				s = updated;
				s.stampId = stampId;
				const WorldAabb2D newBox = computeStampWorldAabb( s );
				++stackRevision_;
				(void)markDirtyRegion( oldBox.minX, oldBox.minY, oldBox.maxX, oldBox.maxY );
				(void)markDirtyRegion( newBox.minX, newBox.minY, newBox.maxX, newBox.maxY );
				return true;
			}
		}
		return false;
	}

	bool removeStamp( uint32_t stampId ) noexcept {
		if ( !cfg_.enabled ) {
			return false;
		}
		for ( size_t i = 0u; i < stamps_.size(); ++i ) {
			if ( stamps_[i].stampId == stampId ) {
				const WorldAabb2D oldBox = computeStampWorldAabb( stamps_[i] );
				stamps_.erase( stamps_.begin() + static_cast<std::ptrdiff_t>( i ) );
				++stackRevision_;
				(void)markDirtyRegion( oldBox.minX, oldBox.minY, oldBox.maxX, oldBox.maxY );
				return true;
			}
		}
		return false;
	}

	// ========================================================================
	// Hierarchical SVT World Decal Management (Priority-Sorted, Zero Alloc)
	// ========================================================================

	[[nodiscard]] uint32_t addDecal( WorldSvtDecalGpu decal ) noexcept {
		if ( !cfg_.enabled || decals_.size() >= cfg_.budgets.maxSvtWorldDecals ) {
			return kInvalidLandscapeId;
		}
		if ( decal.fadeEndDistM <= 0.0f ) {
			decal.fadeStartDistM = cfg_.svtWorldDecals.defaultFadeStartDistM;
			decal.fadeEndDistM = cfg_.svtWorldDecals.defaultFadeEndDistM;
		}
		const uint32_t id = nextDecalId_++;
		decals_.push_back( decal );
		decalIds_.push_back( id );
		rebuildSortedDecals();
		++stackRevision_;
		const WorldAabb2D box = computeDecalWorldAabb( decal );
		(void)markDirtyRegion( box.minX, box.minY, box.maxX, box.maxY );
		return id;
	}

	bool setDecalEnabled( uint32_t decalId, bool enabled ) noexcept {
		if ( !cfg_.enabled ) {
			return false;
		}
		for ( size_t i = 0u; i < decalIds_.size(); ++i ) {
			if ( decalIds_[i] == decalId ) {
				const uint32_t next = enabled ? 1u : 0u;
				if ( decals_[i].enabled != next ) {
					decals_[i].enabled = next;
					rebuildSortedDecals();
					++stackRevision_;
					const WorldAabb2D box = computeDecalWorldAabb( decals_[i] );
					(void)markDirtyRegion( box.minX, box.minY, box.maxX, box.maxY );
				}
				return true;
			}
		}
		return false;
	}

	bool moveDecal( uint32_t decalId, float newX, float newY ) noexcept {
		if ( !cfg_.enabled ) {
			return false;
		}
		for ( size_t i = 0u; i < decalIds_.size(); ++i ) {
			if ( decalIds_[i] == decalId ) {
				const WorldAabb2D oldBox = computeDecalWorldAabb( decals_[i] );
				decals_[i].worldPosX = newX;
				decals_[i].worldPosY = newY;
				const WorldAabb2D newBox = computeDecalWorldAabb( decals_[i] );
				rebuildSortedDecals();
				++stackRevision_;
				(void)markDirtyRegion( oldBox.minX, oldBox.minY, oldBox.maxX, oldBox.maxY );
				(void)markDirtyRegion( newBox.minX, newBox.minY, newBox.maxX, newBox.maxY );
				return true;
			}
		}
		return false;
	}

	bool removeDecal( uint32_t decalId ) noexcept {
		if ( !cfg_.enabled ) {
			return false;
		}
		for ( size_t i = 0u; i < decalIds_.size(); ++i ) {
			if ( decalIds_[i] == decalId ) {
				const WorldAabb2D oldBox = computeDecalWorldAabb( decals_[i] );
				decals_.erase( decals_.begin() + static_cast<std::ptrdiff_t>( i ) );
				decalIds_.erase( decalIds_.begin() + static_cast<std::ptrdiff_t>( i ) );
				rebuildSortedDecals();
				++stackRevision_;
				(void)markDirtyRegion( oldBox.minX, oldBox.minY, oldBox.maxX, oldBox.maxY );
				return true;
			}
		}
		return false;
	}

	// ========================================================================
	// Exact AABB Dirty-Tile Bitset & Regional Batch Collection
	// ========================================================================

	// Marks ONLY landscape tiles overlapping [minX, maxX] x [minY, maxY] (padded by 1 texel
	// for seamless finite-difference boundary normals). Returns number of tiles overlapped.
	uint32_t markDirtyRegion( float minX, float minY, float maxX, float maxY ) noexcept {
		if ( !cfg_.enabled || dirtyTileBits_.empty() ) {
			return 0u;
		}
		const float loX = std::min( minX, maxX );
		const float hiX = std::max( minX, maxX );
		const float loY = std::min( minY, maxY );
		const float hiY = std::max( minY, maxY );

		const float span = std::max( cfg_.worldLayout.tileSpanM, 1.0e-3f );
		const float cellPad = span / float( std::max( cfg_.budgets.tileRes, 1u ) );
		const float worldMinX = cfg_.worldLayout.worldOriginXM;
		const float worldMinY = cfg_.worldLayout.worldOriginYM;
		const float worldMaxX = worldMinX + span * float( cfg_.budgets.worldTilesX );
		const float worldMaxY = worldMinY + span * float( cfg_.budgets.worldTilesY );

		const float pMinX = loX - cellPad;
		const float pMaxX = hiX + cellPad;
		const float pMinY = loY - cellPad;
		const float pMaxY = hiY + cellPad;

		if ( pMaxX < worldMinX || pMinX >= worldMaxX || pMaxY < worldMinY || pMinY >= worldMaxY ) {
			return 0u;
		}

		const int64_t maxTx = static_cast<int64_t>( cfg_.budgets.worldTilesX ) - 1;
		const int64_t maxTy = static_cast<int64_t>( cfg_.budgets.worldTilesY ) - 1;
		const int64_t tx0 = std::clamp<int64_t>(
			static_cast<int64_t>( std::floor( ( pMinX - worldMinX ) / span ) ), 0, maxTx );
		const int64_t tx1 = std::clamp<int64_t>(
			static_cast<int64_t>( std::floor( ( pMaxX - worldMinX ) / span ) ), 0, maxTx );
		const int64_t ty0 = std::clamp<int64_t>(
			static_cast<int64_t>( std::floor( ( pMinY - worldMinY ) / span ) ), 0, maxTy );
		const int64_t ty1 = std::clamp<int64_t>(
			static_cast<int64_t>( std::floor( ( pMaxY - worldMinY ) / span ) ), 0, maxTy );

		uint32_t touched = 0u;
		for ( int64_t ty = ty0; ty <= ty1; ++ty ) {
			for ( int64_t tx = tx0; tx <= tx1; ++tx ) {
				setTileDirtyBit( static_cast<uint32_t>( tx ), static_cast<uint32_t>( ty ) );
				++touched;
			}
		}
		return touched;
	}

	void markAllTilesDirty() noexcept {
		if ( !cfg_.enabled || dirtyTileBits_.empty() ) {
			return;
		}
		const size_t total = totalTileCount();
		const size_t fullWords = total >> 6u;
		for ( size_t w = 0u; w < fullWords; ++w ) {
			dirtyTileBits_[w] = ~0ull;
		}
		const size_t rem = total & 63u;
		if ( rem > 0u && fullWords < dirtyTileBits_.size() ) {
			dirtyTileBits_[fullWords] = ( uint64_t( 1u ) << rem ) - 1ull;
		}
	}

	void clearAllDirtyTiles() noexcept {
		for ( auto& w : dirtyTileBits_ ) {
			w = 0ull;
		}
	}

	void clearDirtyTile( uint32_t tx, uint32_t ty ) noexcept {
		if ( tx >= cfg_.budgets.worldTilesX || ty >= cfg_.budgets.worldTilesY ) {
			return;
		}
		const size_t idx = size_t( ty ) * size_t( cfg_.budgets.worldTilesX ) + size_t( tx );
		const size_t word = idx >> 6u;
		if ( word < dirtyTileBits_.size() ) {
			dirtyTileBits_[word] &= ~( uint64_t( 1u ) << ( idx & 63u ) );
		}
	}

	[[nodiscard]] bool isTileDirty( uint32_t tx, uint32_t ty ) const noexcept {
		if ( !cfg_.enabled || tx >= cfg_.budgets.worldTilesX || ty >= cfg_.budgets.worldTilesY ) {
			return false;
		}
		const size_t idx = size_t( ty ) * size_t( cfg_.budgets.worldTilesX ) + size_t( tx );
		const size_t word = idx >> 6u;
		if ( word >= dirtyTileBits_.size() ) {
			return false;
		}
		return ( ( dirtyTileBits_[word] >> ( idx & 63u ) ) & 1ull ) != 0ull;
	}

	[[nodiscard]] uint32_t dirtyTileCount() const noexcept {
		if ( !cfg_.enabled ) {
			return 0u;
		}
		uint32_t sum = 0u;
		for ( uint64_t w : dirtyTileBits_ ) {
			sum += static_cast<uint32_t>( std::popcount( w ) );
		}
		return sum;
	}

	[[nodiscard]] bool worldPointToTile( float wx, float wy, uint32_t& outTx, uint32_t& outTy ) const noexcept {
		const float span = std::max( cfg_.worldLayout.tileSpanM, 1.0e-3f );
		const int64_t tx = static_cast<int64_t>( std::floor( ( wx - cfg_.worldLayout.worldOriginXM ) / span ) );
		const int64_t ty = static_cast<int64_t>( std::floor( ( wy - cfg_.worldLayout.worldOriginYM ) / span ) );
		if ( tx < 0 || ty < 0 || tx >= static_cast<int64_t>( cfg_.budgets.worldTilesX ) ||
			 ty >= static_cast<int64_t>( cfg_.budgets.worldTilesY ) ) {
			return false;
		}
		outTx = static_cast<uint32_t>( tx );
		outTy = static_cast<uint32_t>( ty );
		return true;
	}

	// Collects up to min(outBatch.size(), dirtyTileBatchSize) dirty tiles for regional GPU rebake.
	// Untouched clean tiles are 100% skipped in O(totalTiles / 64) bitset scans.
	uint32_t collectDirtyTileBatch( std::span<DirtyTileDispatchGpu> outBatch,
									bool consumeDirtyBits = false ) noexcept {
		if ( !cfg_.enabled || outBatch.empty() ) {
			return 0u;
		}
		const uint32_t cap = static_cast<uint32_t>(
			std::min<size_t>( outBatch.size(), cfg_.budgets.dirtyTileBatchSize ) );
		const size_t total = totalTileCount();
		const uint32_t wTilesX = cfg_.budgets.worldTilesX;
		uint32_t count = 0u;

		for ( size_t wordIdx = 0u; wordIdx < dirtyTileBits_.size() && count < cap; ++wordIdx ) {
			uint64_t bits = dirtyTileBits_[wordIdx];
			while ( bits != 0ull && count < cap ) {
				const uint32_t bit = static_cast<uint32_t>( std::countr_zero( bits ) );
				bits &= ( bits - 1ull );
				const size_t flatIdx = ( wordIdx << 6u ) + size_t( bit );
				if ( flatIdx >= total ) {
					break;
				}
				const uint32_t tx = static_cast<uint32_t>( flatIdx % wTilesX );
				const uint32_t ty = static_cast<uint32_t>( flatIdx / wTilesX );
				outBatch[count] = DirtyTileDispatchGpu{ tx, ty, count, 1u };
				if ( consumeDirtyBits ) {
					dirtyTileBits_[wordIdx] &= ~( uint64_t( 1u ) << bit );
				}
				++count;
			}
		}
		return count;
	}

	// ========================================================================
	// Shared Uniform Builder & CPU Evaluators (Exact 1:1 with Metal 3.1)
	// ========================================================================

	[[nodiscard]] LandscapeBakeUniforms buildUniforms( float camX = 0.0f, float camY = 0.0f, float camZ = 2.0f,
													   float sdfIsoZOffsetM = 0.0f, uint32_t dirtyBatchCount = 0u,
													   uint32_t skirtBatchCount = 0u ) const noexcept {
		LandscapeBakeUniforms u{};
		u.worldOriginX = cfg_.worldLayout.worldOriginXM;
		u.worldOriginY = cfg_.worldLayout.worldOriginYM;
		u.tileSpanM = cfg_.worldLayout.tileSpanM;
		u.tileRes = cfg_.budgets.tileRes;
		u.dirtyTileOriginX = cfg_.worldLayout.worldOriginXM;
		u.dirtyTileOriginY = cfg_.worldLayout.worldOriginYM;
		u.tilesX = cfg_.budgets.worldTilesX;
		u.tilesY = cfg_.budgets.worldTilesY;
		u.stampCount = static_cast<uint32_t>( stamps_.size() );
		u.decalCount = static_cast<uint32_t>( sortedDecals_.size() );
		u.layerCount = static_cast<uint32_t>( sortedLayers_.size() );
		u.dirtyTileBatchCount = dirtyBatchCount;
		u.baseNoiseAmpM = cfg_.worldLayout.baseNoiseAmpM;
		u.baseNoiseFreq = cfg_.worldLayout.baseNoiseFreq;
		u.baseElevationM = cfg_.worldLayout.baseElevationM;
		u.sdfNarrowBandM = cfg_.worldLayout.sdfNarrowBandM;
		u.sdfIsoZOffsetM = sdfIsoZOffsetM;
		u.cameraPosX = camX;
		u.cameraPosY = camY;
		u.cameraPosZ = camZ;
		u.skirtDefaultBlendHeightM = cfg_.meshSkirtBlend.defaultBlendHeightM;
		u.skirtNormalFalloffExp = cfg_.meshSkirtBlend.normalFalloffExp;
		u.skirtNoiseBreakupAmp = cfg_.meshSkirtBlend.noiseBreakupAmp;
		u.skirtNoiseBreakupFreq = cfg_.meshSkirtBlend.noiseBreakupFreq;
		u.skirtSnowLipGain = cfg_.meshSkirtBlend.snowLipGain;
		u.skirtWetnessTransfer = cfg_.meshSkirtBlend.wetnessTransfer;
		u.erosionAmpM = cfg_.worldLayout.erosionAmpM;
		u.erosionFreq = cfg_.worldLayout.erosionFreq;
		u.decalSnowDriftBaseDepthM = cfg_.svtWorldDecals.snowDriftBaseDepthM;
		u.skirtBatchCount = skirtBatchCount;
		u.deterministicSeed = cfg_.deterministicSeed;
		u.flags = cfg_.enabled ? kBakeFlagAll : kBakeFlagNone;
		return u;
	}

	[[nodiscard]] LandscapePointSample samplePointHeightAndSdfCpu( float wx, float wy,
																   float wz = 0.0f ) const noexcept {
		const LandscapeBakeUniforms u = buildUniforms();
		LandscapePointSample s{};
		evalLandscapeStackPoint( wx, wy, u, sortedLayers_.data(), stamps_.data(), s.heightM, s.sdfCarveM,
								 s.materialId, s.flags );
		const float nb = std::max( u.sdfNarrowBandM, 0.05f );
		s.sdf3DM = std::clamp( ( wz - s.heightM ) + s.sdfCarveM, -nb, nb );
		return s;
	}

	void bakeDirtyTileCpu( uint32_t tx, uint32_t ty, std::span<BakedTileTexelGpu> outTexels,
						   float sdfIsoZOffsetM = 0.0f ) const noexcept {
		const DirtyTileDispatchGpu single{ tx, ty, 0u, 1u };
		bakeDirtyTileBatchCpu( std::span<const DirtyTileDispatchGpu>( &single, 1u ), outTexels, sdfIsoZOffsetM );
	}

	void bakeDirtyTileBatchCpu( std::span<const DirtyTileDispatchGpu> batch,
								std::span<BakedTileTexelGpu> outTexels,
								float sdfIsoZOffsetM = 0.0f ) const noexcept {
		if ( !cfg_.enabled || batch.empty() ) {
			return;
		}
		const uint32_t res = cfg_.budgets.tileRes;
		const size_t tileTexels = size_t( res ) * size_t( res );
		if ( outTexels.size() < batch.size() * tileTexels ) {
			return;
		}
		LandscapeBakeUniforms u =
			buildUniforms( 0.0f, 0.0f, 2.0f, sdfIsoZOffsetM, static_cast<uint32_t>( batch.size() ), 0u );
		u.dirtyTileOriginX = u.worldOriginX + float( batch[0].tileX ) * u.tileSpanM;
		u.dirtyTileOriginY = u.worldOriginY + float( batch[0].tileY ) * u.tileSpanM;

		const float cellStepM = u.tileSpanM / float( std::max( res, 1u ) );
		for ( size_t b = 0u; b < batch.size(); ++b ) {
			const DirtyTileDispatchGpu& tile = batch[b];
			const size_t base = b * tileTexels;
			for ( uint32_t ly = 0u; ly < res; ++ly ) {
				for ( uint32_t lx = 0u; lx < res; ++lx ) {
					float wx = 0.0f;
					float wy = 0.0f;
					computeTileTexelWorldXY( tile.tileX, tile.tileY, lx, ly, u, wx, wy );
					outTexels[base + size_t( ly ) * size_t( res ) + size_t( lx )] =
						bakeLandscapeTileTexel( wx, wy, cellStepM, u, sortedLayers_.data(), stamps_.data() );
				}
			}
		}
	}

	void compositeSvtDecalsBatchCpu( std::span<const DirtyTileDispatchGpu> batch,
									 std::span<const BakedTileTexelGpu> bakedHeightBatch,
									 std::span<SvtDecalTileTexelGpu> outDecalBatch, float camX, float camY,
									 float camZ ) const noexcept {
		if ( !cfg_.enabled || batch.empty() ) {
			return;
		}
		const uint32_t res = cfg_.budgets.tileRes;
		const size_t tileTexels = size_t( res ) * size_t( res );
		const size_t required = batch.size() * tileTexels;
		if ( bakedHeightBatch.size() < required || outDecalBatch.size() < required ) {
			return;
		}
		LandscapeBakeUniforms u =
			buildUniforms( camX, camY, camZ, 0.0f, static_cast<uint32_t>( batch.size() ), 0u );
		u.dirtyTileOriginX = u.worldOriginX + float( batch[0].tileX ) * u.tileSpanM;
		u.dirtyTileOriginY = u.worldOriginY + float( batch[0].tileY ) * u.tileSpanM;

		for ( size_t b = 0u; b < batch.size(); ++b ) {
			const DirtyTileDispatchGpu& tile = batch[b];
			const size_t base = b * tileTexels;
			for ( uint32_t ly = 0u; ly < res; ++ly ) {
				for ( uint32_t lx = 0u; lx < res; ++lx ) {
					float wx = 0.0f;
					float wy = 0.0f;
					computeTileTexelWorldXY( tile.tileX, tile.tileY, lx, ly, u, wx, wy );
					const size_t idx = base + size_t( ly ) * size_t( res ) + size_t( lx );
					outDecalBatch[idx] =
						evalSvtWorldDecalsAtTexel( wx, wy, bakedHeightBatch[idx], u, sortedDecals_.data() );
				}
			}
		}
	}

	void evaluateMeshSkirtBatchCpu( std::span<const TerrainMeshSkirtInput> inputs,
									std::span<TerrainMeshSkirtOutput> outputs ) const noexcept {
		const size_t count = std::min( inputs.size(), outputs.size() );
		const LandscapeBakeUniforms u = buildUniforms( 0.0f, 0.0f, 2.0f, 0.0f, 0u, static_cast<uint32_t>( count ) );
		for ( size_t i = 0u; i < count; ++i ) {
			outputs[i] = evalTerrainMeshSkirtBlend( inputs[i], u );
		}
	}
};

} // namespace engine::world::openworld

// ============================================================================
// Metal 3.1 GPU Compute Engine (`#if defined(__OBJC__) && defined(__APPLE__)`)
//   - Pre-allocates UMA shared buffers once in init() (0 steady-state allocs)
//   - Zero-cost disabled path (0 VRAM bytes allocated when cfg.enabled == false)
//   - Strictly audits total VRAM <= cfg.budgets.maxVramBudgetBytes (< 10 MiB!)
// ============================================================================
#if defined( __OBJC__ ) && defined( __APPLE__ )

namespace engine::world::openworld {

class LandscapeLayersGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pBakeDirtyTiles_ = nil;
	id<MTLComputePipelineState> pCompositeDecals_ = nil;
	id<MTLComputePipelineState> pSkirtBlend_ = nil;

	id<MTLBuffer> bufLayers_ = nil;
	id<MTLBuffer> bufStamps_ = nil;
	id<MTLBuffer> bufDecals_ = nil;
	id<MTLBuffer> bufDirtyTiles_ = nil;
	id<MTLBuffer> bufBakedHeightSdf_ = nil;
	id<MTLBuffer> bufSvtDecalSurface_ = nil;
	id<MTLBuffer> bufSkirtInputs_ = nil;
	id<MTLBuffer> bufSkirtOutputs_ = nil;

	LandscapeLayersAndTerrainMeshBlendConfig cfg_{};
	uint64_t vramBytesAllocated_ = 0ull;
	uint32_t uploadedLayerCount_ = 0u;
	uint32_t uploadedStampCount_ = 0u;
	uint32_t uploadedDecalCount_ = 0u;
	uint32_t lastBakedTileCount_ = 0u;
	uint32_t lastDecalTileCount_ = 0u;
	uint32_t lastSkirtCount_ = 0u;
	bool initialized_ = false;

	static void requireOrThrow( bool ok, const char* msg ) {
		if ( !ok ) {
			throw std::runtime_error( msg );
		}
	}

	static id<MTLComputePipelineState> makePipeline( id<MTLDevice> dev, id<MTLLibrary> lib,
													 const char* fnName ) {
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:fnName]];
		requireOrThrow( fn != nil, fnName );
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( pso == nil ) {
			throw std::runtime_error( err ? err.localizedDescription.UTF8String : fnName );
		}
		return pso;
	}

public:
	LandscapeLayersGpuEngine() = default;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const LandscapeLayersAndTerrainMeshBlendConfig& cfg ) {
		cfg_ = cfg;
		vramBytesAllocated_ = 0ull;
		uploadedLayerCount_ = 0u;
		uploadedStampCount_ = 0u;
		uploadedDecalCount_ = 0u;
		lastBakedTileCount_ = 0u;
		lastDecalTileCount_ = 0u;
		lastSkirtCount_ = 0u;
		initialized_ = false;

		pBakeDirtyTiles_ = nil;
		pCompositeDecals_ = nil;
		pSkirtBlend_ = nil;
		bufLayers_ = nil;
		bufStamps_ = nil;
		bufDecals_ = nil;
		bufDirtyTiles_ = nil;
		bufBakedHeightSdf_ = nil;
		bufSvtDecalSurface_ = nil;
		bufSkirtInputs_ = nil;
		bufSkirtOutputs_ = nil;

		// Zero-cost disabled path: allocate 0 bytes of VRAM!
		if ( !cfg_.enabled ) {
			gpu_ = dev;
			queue_ = q;
			initialized_ = true;
			return;
		}

		requireOrThrow( dev != nil && q != nil && lib != nil,
						"LandscapeLayersGpuEngine::init requires valid Metal device/queue/library" );
		const uint64_t estVram = cfg_.estimateGpuVramBytes();
		requireOrThrow( estVram <= uint64_t( cfg_.budgets.maxVramBudgetBytes ),
						"LandscapeLayersGpuEngine VRAM exceeds configured max_vram_budget_bytes" );

		gpu_ = dev;
		queue_ = q;
		pBakeDirtyTiles_ = makePipeline( gpu_, lib, "landscapeBakeDirtyTileHeightAndSdf" );
		pCompositeDecals_ = makePipeline( gpu_, lib, "landscapeCompositeSvtDecals" );
		pSkirtBlend_ = makePipeline( gpu_, lib, "terrainEvalMeshSkirtBlendBatch" );

		const MTLResourceOptions shrd = MTLResourceStorageModeShared;
		const size_t tileTexels = size_t( cfg_.budgets.tileRes ) * size_t( cfg_.budgets.tileRes );
		const size_t batchTexels = size_t( cfg_.budgets.dirtyTileBatchSize ) * tileTexels;

		const size_t layersBytes = size_t( cfg_.budgets.maxEditLayers ) * sizeof( LandscapeLayerGpu );
		const size_t stampsBytes = size_t( cfg_.budgets.maxStamps ) * sizeof( LandscapeStampGpu );
		const size_t decalsBytes = size_t( cfg_.budgets.maxSvtWorldDecals ) * sizeof( WorldSvtDecalGpu );
		const size_t dirtyBytes = size_t( cfg_.budgets.dirtyTileBatchSize ) * sizeof( DirtyTileDispatchGpu );
		const size_t bakedBytes = batchTexels * sizeof( BakedTileTexelGpu );
		const size_t svtBytes = batchTexels * sizeof( SvtDecalTileTexelGpu );
		const size_t skirtInBytes = size_t( cfg_.budgets.maxSkirtBatch ) * sizeof( TerrainMeshSkirtInput );
		const size_t skirtOutBytes = size_t( cfg_.budgets.maxSkirtBatch ) * sizeof( TerrainMeshSkirtOutput );

		bufLayers_ = [gpu_ newBufferWithLength:layersBytes options:shrd];
		bufStamps_ = [gpu_ newBufferWithLength:stampsBytes options:shrd];
		bufDecals_ = [gpu_ newBufferWithLength:decalsBytes options:shrd];
		bufDirtyTiles_ = [gpu_ newBufferWithLength:dirtyBytes options:shrd];
		bufBakedHeightSdf_ = [gpu_ newBufferWithLength:bakedBytes options:shrd];
		bufSvtDecalSurface_ = [gpu_ newBufferWithLength:svtBytes options:shrd];
		bufSkirtInputs_ = [gpu_ newBufferWithLength:skirtInBytes options:shrd];
		bufSkirtOutputs_ = [gpu_ newBufferWithLength:skirtOutBytes options:shrd];

		requireOrThrow( bufLayers_ && bufStamps_ && bufDecals_ && bufDirtyTiles_ && bufBakedHeightSdf_ &&
							bufSvtDecalSurface_ && bufSkirtInputs_ && bufSkirtOutputs_,
						"LandscapeLayersGpuEngine MTLBuffer allocation failed" );

		vramBytesAllocated_ = uint64_t( bufLayers_.length ) + uint64_t( bufStamps_.length ) +
							  uint64_t( bufDecals_.length ) + uint64_t( bufDirtyTiles_.length ) +
							  uint64_t( bufBakedHeightSdf_.length ) +
							  uint64_t( bufSvtDecalSurface_.length ) + uint64_t( bufSkirtInputs_.length ) +
							  uint64_t( bufSkirtOutputs_.length );
		initialized_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] uint64_t vramBytesAllocated() const noexcept { return vramBytesAllocated_; }
	[[nodiscard]] const LandscapeLayersAndTerrainMeshBlendConfig& config() const noexcept { return cfg_; }

	void uploadFromHost( const LandscapeLayerStackEngine& host ) {
		if ( !isEnabled() ) {
			return;
		}
		const auto layers = host.orderedLayers();
		const auto stamps = host.stamps();
		const auto decals = host.sortedDecals();

		uploadedLayerCount_ =
			static_cast<uint32_t>( std::min<size_t>( layers.size(), cfg_.budgets.maxEditLayers ) );
		uploadedStampCount_ =
			static_cast<uint32_t>( std::min<size_t>( stamps.size(), cfg_.budgets.maxStamps ) );
		uploadedDecalCount_ =
			static_cast<uint32_t>( std::min<size_t>( decals.size(), cfg_.budgets.maxSvtWorldDecals ) );

		if ( uploadedLayerCount_ > 0u ) {
			std::memcpy( bufLayers_.contents, layers.data(), uploadedLayerCount_ * sizeof( LandscapeLayerGpu ) );
		}
		if ( uploadedStampCount_ > 0u ) {
			std::memcpy( bufStamps_.contents, stamps.data(), uploadedStampCount_ * sizeof( LandscapeStampGpu ) );
		}
		if ( uploadedDecalCount_ > 0u ) {
			std::memcpy( bufDecals_.contents, decals.data(), uploadedDecalCount_ * sizeof( WorldSvtDecalGpu ) );
		}
	}

	double dispatchBakeDirtyTiles( LandscapeBakeUniforms u, std::span<const DirtyTileDispatchGpu> batch ) {
		if ( !isEnabled() || batch.empty() ) {
			lastBakedTileCount_ = 0u;
			return 0.0;
		}
		const uint32_t n =
			static_cast<uint32_t>( std::min<size_t>( batch.size(), cfg_.budgets.dirtyTileBatchSize ) );
		lastBakedTileCount_ = n;
		std::memcpy( bufDirtyTiles_.contents, batch.data(), n * sizeof( DirtyTileDispatchGpu ) );

		u.tileRes = cfg_.budgets.tileRes;
		u.layerCount = std::min( u.layerCount, uploadedLayerCount_ );
		u.stampCount = std::min( u.stampCount, uploadedStampCount_ );
		u.dirtyTileBatchCount = n;
		u.dirtyTileOriginX = u.worldOriginX + float( batch[0].tileX ) * u.tileSpanM;
		u.dirtyTileOriginY = u.worldOriginY + float( batch[0].tileY ) * u.tileSpanM;

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pBakeDirtyTiles_];
			[enc setBuffer:bufLayers_ offset:0 atIndex:0];
			[enc setBuffer:bufStamps_ offset:0 atIndex:1];
			[enc setBuffer:bufDirtyTiles_ offset:0 atIndex:2];
			[enc setBuffer:bufBakedHeightSdf_ offset:0 atIndex:3];
			[enc setBytes:&u length:sizeof( u ) atIndex:4];
			const MTLSize grid = MTLSizeMake( u.tileRes, u.tileRes, n );
			const MTLSize tg = MTLSizeMake( std::min<uint32_t>( 8u, u.tileRes ),
											std::min<uint32_t>( 8u, u.tileRes ), 1u );
			[enc dispatchThreads:grid threadsPerThreadgroup:tg];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"landscapeBakeDirtyTileHeightAndSdf GPU failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	double dispatchCompositeSvtDecals( LandscapeBakeUniforms u, std::span<const DirtyTileDispatchGpu> batch ) {
		if ( !isEnabled() || batch.empty() ) {
			lastDecalTileCount_ = 0u;
			return 0.0;
		}
		const uint32_t n =
			static_cast<uint32_t>( std::min<size_t>( batch.size(), cfg_.budgets.dirtyTileBatchSize ) );
		lastDecalTileCount_ = n;
		std::memcpy( bufDirtyTiles_.contents, batch.data(), n * sizeof( DirtyTileDispatchGpu ) );

		u.tileRes = cfg_.budgets.tileRes;
		u.decalCount = std::min( u.decalCount, uploadedDecalCount_ );
		u.dirtyTileBatchCount = n;
		u.dirtyTileOriginX = u.worldOriginX + float( batch[0].tileX ) * u.tileSpanM;
		u.dirtyTileOriginY = u.worldOriginY + float( batch[0].tileY ) * u.tileSpanM;

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pCompositeDecals_];
			[enc setBuffer:bufDecals_ offset:0 atIndex:0];
			[enc setBuffer:bufDirtyTiles_ offset:0 atIndex:1];
			[enc setBuffer:bufBakedHeightSdf_ offset:0 atIndex:2];
			[enc setBuffer:bufSvtDecalSurface_ offset:0 atIndex:3];
			[enc setBytes:&u length:sizeof( u ) atIndex:4];
			const MTLSize grid = MTLSizeMake( u.tileRes, u.tileRes, n );
			const MTLSize tg = MTLSizeMake( std::min<uint32_t>( 8u, u.tileRes ),
											std::min<uint32_t>( 8u, u.tileRes ), 1u );
			[enc dispatchThreads:grid threadsPerThreadgroup:tg];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"landscapeCompositeSvtDecals GPU failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	double dispatchMeshSkirtBlendBatch( LandscapeBakeUniforms u,
										std::span<const TerrainMeshSkirtInput> inputs ) {
		if ( !isEnabled() || inputs.empty() ) {
			lastSkirtCount_ = 0u;
			return 0.0;
		}
		const uint32_t n =
			static_cast<uint32_t>( std::min<size_t>( inputs.size(), cfg_.budgets.maxSkirtBatch ) );
		lastSkirtCount_ = n;
		std::memcpy( bufSkirtInputs_.contents, inputs.data(), n * sizeof( TerrainMeshSkirtInput ) );
		u.skirtBatchCount = n;

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pSkirtBlend_];
			[enc setBuffer:bufSkirtInputs_ offset:0 atIndex:0];
			[enc setBuffer:bufSkirtOutputs_ offset:0 atIndex:1];
			[enc setBytes:&u length:sizeof( u ) atIndex:2];
			const uint32_t tgW = std::min<uint32_t>( 64u, n );
			[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tgW, 1u, 1u )];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"terrainEvalMeshSkirtBlendBatch GPU failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	[[nodiscard]] std::span<const BakedTileTexelGpu> bakedTexelsSpan() const noexcept {
		if ( !isEnabled() || bufBakedHeightSdf_ == nil ) {
			return {};
		}
		const size_t n = size_t( lastBakedTileCount_ ) * size_t( cfg_.budgets.tileRes ) *
						 size_t( cfg_.budgets.tileRes );
		return { static_cast<const BakedTileTexelGpu*>( bufBakedHeightSdf_.contents ), n };
	}

	[[nodiscard]] std::span<const SvtDecalTileTexelGpu> svtDecalTexelsSpan() const noexcept {
		if ( !isEnabled() || bufSvtDecalSurface_ == nil ) {
			return {};
		}
		const size_t n = size_t( lastDecalTileCount_ ) * size_t( cfg_.budgets.tileRes ) *
						 size_t( cfg_.budgets.tileRes );
		return { static_cast<const SvtDecalTileTexelGpu*>( bufSvtDecalSurface_.contents ), n };
	}

	[[nodiscard]] std::span<const TerrainMeshSkirtOutput> skirtOutputsSpan() const noexcept {
		if ( !isEnabled() || bufSkirtOutputs_ == nil ) {
			return {};
		}
		return { static_cast<const TerrainMeshSkirtOutput*>( bufSkirtOutputs_.contents ), lastSkirtCount_ };
	}
};

} // namespace engine::world::openworld

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

#endif // ORRA_ENGINE_WORLD_OPENWORLD_LANDSCAPE_LAYERS_AND_TERRAIN_MESH_BLEND_HPP_INCLUDED
