#pragma once
// Host C++20 Controller, Strict Config Loader, LRU Sparse Virtual Texture Page Cache,
// and Coupled Hydraulic/Thermal Erosion Conservation Diagnostics.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/World/Terrain/Volumetric/TerrainSvtAndErosion.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>

namespace engine::world::terrain::volumetric {

struct TerrainSvtAndErosionConfig {
	uint32_t svtVirtualSizePx = 65536u;
	uint32_t svtTileSizePx = 128u;
	uint32_t svtPhysicalTilesX = 12u;
	uint32_t svtPhysicalTilesY = 12u;
	uint32_t svtMipLevels = 10u;
	float triplanarSharpness = 6.0f;
	float steepCliffThresholdDeg = 60.0f;
	float stochasticTileScaleCm = 250.0f;
	uint32_t erosionGridWidth = 256u;
	uint32_t erosionGridHeight = 256u;
	float erosionCellSizeCm = 20.0f;
	float erosionDtS = 0.05f;
	float pipeFlowAccelCmS2 = 320.0f;
	float pipeDamping = 0.96f;
	float rainRateCmPerS = 0.04f;
	float evaporationRatePerS = 0.0f;
	float sedimentCapacityK = 0.08f;
	float dissolveRatePerS = 0.25f;
	float depositRatePerS = 0.35f;
	float minErosionSlopeSin = 0.01f;
	float talusAngleOfReposeDeg = 34.0f;
	float talusRelaxRatePerS = 4.0f;
	float puddleFullWetMm = 1.5f;
	float puddleReflectMinMm = 0.4f;
	float puddleReflectFullMm = 3.0f;

	[[nodiscard]] static engine::core::ConfigResult<TerrainSvtAndErosionConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		TerrainSvtAndErosionConfig c{};
		c.svtVirtualSizePx = r.requireUint( "svt_virtual_size_px", 1024u, 131072u );
		c.svtTileSizePx = r.requireUint( "svt_tile_size_px", 32u, 512u );
		c.svtPhysicalTilesX = r.requireUint( "svt_physical_tiles_x", 4u, 16u );
		c.svtPhysicalTilesY = r.requireUint( "svt_physical_tiles_y", 4u, 16u );
		c.svtMipLevels = r.requireUint( "svt_mip_levels", 1u, 12u );
		c.triplanarSharpness = r.requireFloat( "triplanar_sharpness", 1.0f, 16.0f );
		c.steepCliffThresholdDeg = r.requireFloat( "steep_cliff_threshold_deg", 20.0f, 85.0f );
		c.stochasticTileScaleCm = r.requireFloat( "stochastic_tile_scale_cm", 10.0f, 10000.0f );
		c.erosionGridWidth = r.requireUint( "erosion_grid_width", 32u, 1024u );
		c.erosionGridHeight = r.requireUint( "erosion_grid_height", 32u, 1024u );
		c.erosionCellSizeCm = r.requireFloat( "erosion_cell_size_cm", 1.0f, 500.0f );
		c.erosionDtS = r.requireFloat( "erosion_dt_s", 1e-4f, 0.5f );
		c.pipeFlowAccelCmS2 = r.requireFloat( "pipe_flow_accel_cm_s2", 1.0f, 5000.0f );
		c.pipeDamping = r.requireFloat( "pipe_damping", 0.0f, 1.0f );
		c.rainRateCmPerS = r.requireFloat( "rain_rate_cm_per_s", 0.0f, 50.0f );
		c.evaporationRatePerS = r.requireFloat( "evaporation_rate_per_s", 0.0f, 5.0f );
		c.sedimentCapacityK = r.requireFloat( "sediment_capacity_k", 0.0f, 10.0f );
		c.dissolveRatePerS = r.requireFloat( "dissolve_rate_per_s", 0.0f, 20.0f );
		c.depositRatePerS = r.requireFloat( "deposit_rate_per_s", 0.0f, 20.0f );
		c.minErosionSlopeSin = r.requireFloat( "min_erosion_slope_sin", 1e-4f, 0.5f );
		c.talusAngleOfReposeDeg = r.requireFloat( "talus_angle_of_repose_deg", 10.0f, 80.0f );
		c.talusRelaxRatePerS = r.requireFloat( "talus_relax_rate_per_s", 0.0f, 50.0f );
		c.puddleFullWetMm = r.requireFloat( "puddle_full_wet_mm", 0.05f, 50.0f );
		c.puddleReflectMinMm = r.requireFloat( "puddle_reflect_min_mm", 0.05f, 50.0f );
		c.puddleReflectFullMm = r.requireFloat( "puddle_reflect_full_mm", 0.1f, 100.0f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<TerrainSvtAndErosionConfig>( std::move( st ).error() );
		return engine::core::configOk<TerrainSvtAndErosionConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const TerrainSvtAndErosionConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<TerrainSvtAndErosionConfig>(
			"World/Terrain/Volumetric/TerrainSvtAndErosion" );
	}
};

struct SvtCacheLookupResult {
	bool hit = false;
	bool evicted = false;
	uint32_t physX = 0u;
	uint32_t physY = 0u;
	uint64_t evictedKey = 0ull;
};

struct SvtMemoryBudget {
	size_t pageTableBytes = 0u;
	size_t physicalAlbedoRoughBytes = 0u;
	size_t physicalNormalCavityBytes = 0u;
	size_t totalSvtVramBytes = 0u;
	size_t equivalentDenseVirtualBytes = 0u;
};

// Deterministic LRU Sparse Virtual Texture Page Table & Physical Tile Cache Manager.
class SvtPageCache {
	struct PhysicalSlot {
		uint64_t pageKey = 0ull;
		uint64_t lastUsedFrame = 0ull;
		uint32_t vx = 0u;
		uint32_t vy = 0u;
		uint32_t mip = 0u;
		bool occupied = false;
	};

	TerrainSvtAndErosionConfig cfg_{};
	uint32_t pagesPerAxisMip0_ = 512u;
	std::vector<uint16_t> pageTable_{};
	std::vector<PhysicalSlot> slots_{};
	engine::core::FlatHashMap<uint64_t, uint32_t> keyToSlot_{};
	uint64_t hitCount_ = 0ull;
	uint64_t missCount_ = 0ull;
	uint64_t evictionCount_ = 0ull;

	static uint64_t makeKey( uint32_t vx, uint32_t vy, uint32_t mip ) noexcept {
		return ( uint64_t( mip ) << 32u ) | ( uint64_t( vy ) << 16u ) | uint64_t( vx );
	}

	uint32_t pageTableIndex( uint32_t vx, uint32_t vy, uint32_t mip ) const noexcept {
		const uint32_t axis = std::max( 1u, pagesPerAxisMip0_ >> mip );
		return svtMipPageTableOffset( mip, pagesPerAxisMip0_ ) + std::min( vy, axis - 1u ) * axis +
			   std::min( vx, axis - 1u );
	}

public:
	// Default constructor is strictly lazy (0 B heap until reset() or first page request).
	SvtPageCache() noexcept = default;
	explicit SvtPageCache( const TerrainSvtAndErosionConfig& cfg ) { reset( cfg ); }

	void reset( const TerrainSvtAndErosionConfig& cfg ) {
		cfg_ = cfg;
		pagesPerAxisMip0_ = std::max( 1u, cfg_.svtVirtualSizePx / std::max( 1u, cfg_.svtTileSizePx ) );
		uint32_t totalEntries = 0u;
		uint32_t dim = pagesPerAxisMip0_;
		for ( uint32_t m = 0u; m < cfg_.svtMipLevels; ++m ) {
			totalEntries += dim * dim;
			dim = std::max( 1u, dim >> 1u );
		}
		pageTable_.assign( totalEntries, 0u );
		const uint32_t capacity = cfg_.svtPhysicalTilesX * cfg_.svtPhysicalTilesY;
		slots_.assign( capacity, PhysicalSlot{} );
		keyToSlot_.clear();
		hitCount_ = 0ull;
		missCount_ = 0ull;
		evictionCount_ = 0ull;
	}

	[[nodiscard]] const std::vector<uint16_t>& pageTable() const noexcept { return pageTable_; }
	[[nodiscard]] uint32_t capacityTiles() const noexcept { return uint32_t( slots_.size() ); }
	[[nodiscard]] uint32_t residentTileCount() const noexcept { return uint32_t( keyToSlot_.size() ); }
	[[nodiscard]] uint64_t hits() const noexcept { return hitCount_; }
	[[nodiscard]] uint64_t misses() const noexcept { return missCount_; }
	[[nodiscard]] uint64_t evictions() const noexcept { return evictionCount_; }

	SvtCacheLookupResult requestPage( uint32_t vx, uint32_t vy, uint32_t mip, uint64_t frameIndex ) {
		if ( slots_.empty() ) {
			reset( cfg_ );
		}
		SvtCacheLookupResult res{};
		const uint32_t clampedMip = std::min( mip, cfg_.svtMipLevels - 1u );
		const uint32_t axis = std::max( 1u, pagesPerAxisMip0_ >> clampedMip );
		const uint32_t cx = std::min( vx, axis - 1u );
		const uint32_t cy = std::min( vy, axis - 1u );
		const uint64_t key = makeKey( cx, cy, clampedMip );

		if ( const uint32_t* found = keyToSlot_.findPtr( key ) ) {
			const uint32_t slotIdx = *found;
			slots_[slotIdx].lastUsedFrame = frameIndex;
			++hitCount_;
			res.hit = true;
			res.physX = slotIdx % cfg_.svtPhysicalTilesX;
			res.physY = slotIdx / cfg_.svtPhysicalTilesX;
			return res;
		}

		++missCount_;
		uint32_t chosenSlot = 0u;
		bool foundFree = false;
		uint64_t oldestFrame = std::numeric_limits<uint64_t>::max();
		for ( uint32_t i = 0u; i < slots_.size(); ++i ) {
			if ( !slots_[i].occupied ) {
				chosenSlot = i;
				foundFree = true;
				break;
			}
			if ( slots_[i].lastUsedFrame < oldestFrame ) {
				oldestFrame = slots_[i].lastUsedFrame;
				chosenSlot = i;
			}
		}

		if ( !foundFree ) {
			const auto& old = slots_[chosenSlot];
			res.evicted = true;
			res.evictedKey = old.pageKey;
			pageTable_[pageTableIndex( old.vx, old.vy, old.mip )] = 0u;
			keyToSlot_.erase( old.pageKey );
			++evictionCount_;
		}

		const uint32_t physX = chosenSlot % cfg_.svtPhysicalTilesX;
		const uint32_t physY = chosenSlot / cfg_.svtPhysicalTilesX;
		slots_[chosenSlot] = PhysicalSlot{ key, frameIndex, cx, cy, clampedMip, true };
		keyToSlot_.insert_or_assign( key, chosenSlot );
		pageTable_[pageTableIndex( cx, cy, clampedMip )] = packSvtPageEntry( physX, physY, clampedMip, true );
		res.physX = physX;
		res.physY = physY;
		return res;
	}

	[[nodiscard]] bool isResident( uint32_t vx, uint32_t vy, uint32_t mip ) const noexcept {
		return keyToSlot_.findPtr( makeKey( vx, vy, mip ) ) != nullptr;
	}

	[[nodiscard]] TerrainSvtParams makeSvtParams( float worldOriginXCm = -102400.0f,
												  float worldOriginYCm = -102400.0f,
												  float worldSpanCm = 204800.0f ) const noexcept {
		TerrainSvtParams p{};
		p.virtualSizePx = cfg_.svtVirtualSizePx;
		p.tileSizePx = cfg_.svtTileSizePx;
		p.physTilesX = cfg_.svtPhysicalTilesX;
		p.physTilesY = cfg_.svtPhysicalTilesY;
		p.mipLevels = cfg_.svtMipLevels;
		p.pagesPerAxisMip0 = pagesPerAxisMip0_;
		p.worldSpanCm = std::max( 100.0f, worldSpanCm );
		p.invWorldSpanCm = 1.0f / p.worldSpanCm;
		p.triplanarSharpness = cfg_.triplanarSharpness;
		p.steepCliffCosThreshold = std::cos( cfg_.steepCliffThresholdDeg * kSvtDegToRad );
		p.stochasticTileScaleCm = cfg_.stochasticTileScaleCm;
		p.invStochasticTileScaleCm = 1.0f / std::max( 1.0f, cfg_.stochasticTileScaleCm );
		p.worldOriginXCm = worldOriginXCm;
		p.worldOriginYCm = worldOriginYCm;
		return p;
	}

	[[nodiscard]] HydroThermalParams makeHydroThermalParams( uint32_t flags = kHydroFlagAll ) const noexcept {
		HydroThermalParams p{};
		p.width = cfg_.erosionGridWidth;
		p.height = cfg_.erosionGridHeight;
		p.cellSizeCm = cfg_.erosionCellSizeCm;
		p.invCellSizeCm = 1.0f / std::max( 0.5f, cfg_.erosionCellSizeCm );
		p.dtS = cfg_.erosionDtS;
		p.pipeFlowAccelCmS2 = cfg_.pipeFlowAccelCmS2;
		p.pipeDamping = cfg_.pipeDamping;
		p.rainRateCmPerS = cfg_.rainRateCmPerS;
		p.evaporationRatePerS = cfg_.evaporationRatePerS;
		p.sedimentCapacityK = cfg_.sedimentCapacityK;
		p.dissolveRatePerS = cfg_.dissolveRatePerS;
		p.depositRatePerS = cfg_.depositRatePerS;
		p.minSlopeSin = cfg_.minErosionSlopeSin;
		p.tanAngleOfRepose = std::tan( cfg_.talusAngleOfReposeDeg * kSvtDegToRad );
		p.talusRelaxRatePerS = cfg_.talusRelaxRatePerS;
		p.puddleFullWetMm = cfg_.puddleFullWetMm;
		p.puddleReflectMinMm = cfg_.puddleReflectMinMm;
		p.puddleReflectFullMm = cfg_.puddleReflectFullMm;
		p.maxDissolveCmPerStep = std::max( 0.1f, cfg_.erosionCellSizeCm * 0.05f );
		p.flags = flags;
		return p;
	}

	[[nodiscard]] SvtMemoryBudget computeMemoryBudget() const noexcept {
		SvtMemoryBudget b{};
		const size_t tilePixels = size_t( cfg_.svtTileSizePx ) * size_t( cfg_.svtTileSizePx );
		const size_t tileCount = size_t( cfg_.svtPhysicalTilesX ) * size_t( cfg_.svtPhysicalTilesY );
		b.pageTableBytes = pageTable_.size() * sizeof( uint16_t );
		b.physicalAlbedoRoughBytes = tileCount * tilePixels * 4u;  // RGBA8 albedo + roughness
		b.physicalNormalCavityBytes = tileCount * tilePixels * 2u; // RG8 octahedral normal / cavity
		b.totalSvtVramBytes = b.pageTableBytes + b.physicalAlbedoRoughBytes + b.physicalNormalCavityBytes;
		b.equivalentDenseVirtualBytes =
			size_t( cfg_.svtVirtualSizePx ) * size_t( cfg_.svtVirtualSizePx ) * 6ull;
		return b;
	}
};

} // namespace engine::world::terrain::volumetric
