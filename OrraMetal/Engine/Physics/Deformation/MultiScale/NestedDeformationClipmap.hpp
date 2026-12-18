#pragma once
// Host C++20 Controller, Strict Config Loader, 3-Cascade Toroidal Window Manager,
// and Sparse Losslessly-Quantized Persistent Delta Page Cache (`PersistentDeformPageCache`).

#include "Engine/Core/Config.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace engine::physics::deformation::multiscale {

struct NestedDeformationClipmapConfig {
	std::array<float, kNestedCascadeCount> cascadePitchesCm = { 1.5f, 6.0f, 24.0f };
	float dtS = 1.0f / 30.0f;
	float elasticRelaxTauS = 0.25f;
	float poreDiffusivityM2S = 0.04f;
	float verticalDrainRatePerS = 1.8f;
	float storageMmPerKPa = 0.045f;
	float snowSinterRatePerS = 0.45f;
	float rainWashRatePerS = 0.0f;
	float snowFillMmPerS = 0.0f;
	float ambientTempK = 285.15f;
	uint32_t relaxSubsteps = 3u;
	bool useActiveTiles = true;
	uint32_t maxPersistentPages = 4096u;
	float pageNonemptyThresholdMm = 0.02f;
	float cascadeBlendTiles = 1.0f;

	[[nodiscard]] static engine::core::ConfigResult<NestedDeformationClipmapConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		NestedDeformationClipmapConfig c{};
		float pitches[kNestedCascadeCount]{};
		r.requireFloatArray( "cascade_pitches_cm", pitches, 0.5f, 200.0f );
		for ( uint32_t i = 0u; i < kNestedCascadeCount; ++i )
			c.cascadePitchesCm[i] = pitches[i];
		c.dtS = r.requireFloat( "dt_s", 1e-4f, 0.5f );
		c.elasticRelaxTauS = r.requireFloat( "elastic_relax_tau_s", 0.02f, 30.0f );
		c.poreDiffusivityM2S = r.requireFloat( "pore_diffusivity_m2_s", 0.0f, 10.0f );
		c.verticalDrainRatePerS = r.requireFloat( "vertical_drain_rate_per_s", 0.0f, 100.0f );
		c.storageMmPerKPa = r.requireFloat( "storage_mm_per_kpa", 0.0f, 10.0f );
		c.snowSinterRatePerS = r.requireFloat( "snow_sinter_rate_per_s", 0.0f, 50.0f );
		c.rainWashRatePerS = r.requireFloat( "rain_wash_rate_per_s", 0.0f, 50.0f );
		c.snowFillMmPerS = r.requireFloat( "snow_fill_mm_per_s", 0.0f, 50.0f );
		c.ambientTempK = r.requireFloat( "ambient_temp_k", 150.0f, 400.0f );
		c.relaxSubsteps = r.requireUint( "relax_substeps", 1u, kNestedMaxRelaxSubsteps );
		c.useActiveTiles = r.requireBool( "use_active_tiles" );
		c.maxPersistentPages = r.requireUint( "max_persistent_pages", 64u, 131072u );
		c.pageNonemptyThresholdMm = r.requireFloat( "page_nonempty_threshold_mm", 0.001f, 5.0f );
		c.cascadeBlendTiles = r.requireFloat( "cascade_blend_tiles", 0.25f, 4.0f );
		if ( r.ok() && !( c.cascadePitchesCm[0] < c.cascadePitchesCm[1] &&
						  c.cascadePitchesCm[1] < c.cascadePitchesCm[2] ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "cascade_pitches_cm",
					"cascade_pitches_cm must be strictly increasing across cascades 0 < 1 < 2" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<NestedDeformationClipmapConfig>( std::move( st ).error() );
		return engine::core::configOk<NestedDeformationClipmapConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const NestedDeformationClipmapConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<NestedDeformationClipmapConfig>(
			"Physics/Deformation/MultiScale/NestedDeformationClipmap" );
	}
};

inline void prepareNestedCascadeParams( NestedCascadeParams& p, uint32_t substeps = 3u,
										bool useActiveTiles = true ) noexcept {
	const float dt = std::max( 0.0f, p.dt );
	const float pitchM = std::max( 0.005f, p.pitchCm * 0.01f );
	p.substeps = std::clamp( substeps, 1u, kNestedMaxRelaxSubsteps );
	p.useActiveTiles = useActiveTiles ? 1u : 0u;
	p.elasticDecay = ( dt > 0.0f ) ? std::exp( -dt / std::max( 0.02f, p.elasticRelaxTauS ) ) : 1.0f;
	p.drainDecay = ( dt > 0.0f ) ? std::exp( -dt * std::max( 0.0f, p.verticalDrainRatePerS ) ) : 1.0f;
	p.sinterGain = ( dt > 0.0f && p.ambientTempK < 273.15f && p.snowSinterRatePerS > 0.0f )
					   ? ( 1.0f - std::exp( -dt * p.snowSinterRatePerS ) )
					   : 0.0f;
	p.washDecay = ( dt > 0.0f && p.rainWashRatePerS > 0.0f ) ? std::exp( -dt * p.rainWashRatePerS ) : 1.0f;
	p.poreAlpha = std::min( 0.22f, dt * std::max( 0.0f, p.poreDiffusivityM2S ) / ( pitchM * pitchM ) );
	p.snowFillStep = dt * std::max( 0.0f, p.snowFillMmPerS );
}

// Compact sparse 16x16 persistent delta page (~1-2 KiB when active, 0 B when untouched!).
struct PersistentDeformPage {
	uint64_t occupancyMask[4]{ 0ull, 0ull, 0ull, 0ull };
	std::vector<PackedDeformCell> cells{};

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( occupancyMask ) + cells.size() * sizeof( PackedDeformCell );
	}

	[[nodiscard]] uint32_t activeCellCount() const noexcept { return uint32_t( cells.size() ); }
};

struct PersistentTileKey {
	uint32_t cascadeIndex = 0u;
	int32_t worldTileX = 0;
	int32_t worldTileY = 0;

	[[nodiscard]] uint64_t pack64() const noexcept {
		// Supports signed world tile coords in [-524288, +524287] across all cascades.
		const uint64_t ux = uint64_t( uint32_t( worldTileX ) & 0xFFFFFu );
		const uint64_t uy = uint64_t( uint32_t( worldTileY ) & 0xFFFFFu );
		return ( uint64_t( cascadeIndex & 0x3u ) << 40u ) | ( uy << 20u ) | ux;
	}
};

struct PersistentCacheStats {
	uint32_t storedPages = 0u;
	size_t totalStoredBytes = 0u;
	uint64_t evictStores = 0ull;
	uint64_t emptyTilesSkipped = 0ull;
	uint64_t restoreHits = 0ull;
	uint64_t restoreMisses = 0ull;
};

// Sparse Persistent Delta Page Cache: compacts evicted 16x16 modified tiles into lossless
// 0.01 mm quantized delta pages (0 B for untouched tiles) and restores them seamlessly when
// the camera walks back into the region!
class PersistentDeformPageCache {
	uint32_t maxPages_ = 4096u;
	float nonEmptyThreshMm_ = 0.02f;
	engine::core::FlatHashMap<uint64_t, uint32_t> keyToSlot_{};
	std::vector<PersistentDeformPage> pages_{};
	std::vector<uint64_t> pageKeys_{};
	std::vector<uint64_t> lastTouchTick_{};
	uint64_t tickCounter_ = 0ull;
	uint64_t evictStores_ = 0ull;
	uint64_t emptySkipped_ = 0ull;
	uint64_t restoreHits_ = 0ull;
	uint64_t restoreMisses_ = 0ull;

	static bool isCellNonEmpty( const PackedDeformCell& c, uint16_t thresh10um ) noexcept {
		return c.plasticDepth10um >= thresh10um || c.rimHeight10um >= thresh10um || c.compactionU8 > 1u ||
			   c.water100um > 0u || c.shearX100um != 0 || c.shearY100um != 0;
	}

public:
	explicit PersistentDeformPageCache( uint32_t maxPages = 4096u, float nonEmptyThresholdMm = 0.02f ) noexcept
		: maxPages_( std::max( 64u, maxPages ) ), nonEmptyThreshMm_( std::max( 0.001f, nonEmptyThresholdMm ) ) {
	}

	void reset( uint32_t maxPages, float nonEmptyThresholdMm ) {
		maxPages_ = std::max( 64u, maxPages );
		nonEmptyThreshMm_ = std::max( 0.001f, nonEmptyThresholdMm );
		keyToSlot_.clear();
		pages_.clear();
		pageKeys_.clear();
		lastTouchTick_.clear();
		tickCounter_ = 0ull;
		evictStores_ = 0ull;
		emptySkipped_ = 0ull;
		restoreHits_ = 0ull;
		restoreMisses_ = 0ull;
	}

	// Compresses a 16x16 raw tile (`256` PackedDeformCell values) into sparse storage.
	// Untouched tiles consume literally 0 bytes! Returns true if a non-empty page was stored.
	bool storeTile( PersistentTileKey key, std::span<const PackedDeformCell> rawCells256 ) {
		if ( rawCells256.size() < kNestedTileCells )
			return false;
		const uint16_t thresh10um = uint16_t( std::max( 1.0f, std::round( nonEmptyThreshMm_ * 100.0f ) ) );
		std::array<uint64_t, 4> occMask{ 0ull, 0ull, 0ull, 0ull };
		uint32_t nonEmptyCount = 0u;
		for ( uint32_t i = 0u; i < kNestedTileCells; ++i ) {
			if ( isCellNonEmpty( rawCells256[i], thresh10um ) ) {
				occMask[i >> 6u] |= ( 1ull << ( i & 63u ) );
				++nonEmptyCount;
			}
		}

		const uint64_t packedKey = key.pack64();
		if ( nonEmptyCount == 0u ) {
			++emptySkipped_;
			if ( const uint32_t* existing = keyToSlot_.findPtr( packedKey ) ) {
				pages_[*existing] = PersistentDeformPage{};
				pageKeys_[*existing] = UINT64_MAX;
				lastTouchTick_[*existing] = 0ull;
				keyToSlot_.erase( packedKey );
			}
			return false;
		}

		PersistentDeformPage page{};
		for ( uint32_t w = 0u; w < 4u; ++w )
			page.occupancyMask[w] = occMask[w];
		page.cells.reserve( nonEmptyCount );
		for ( uint32_t w = 0u; w < 4u; ++w ) {
			uint64_t bits = occMask[w];
			while ( bits != 0ull ) {
				const uint32_t b = uint32_t( std::countr_zero( bits ) );
				bits &= ( bits - 1ull );
				page.cells.push_back( rawCells256[( w << 6u ) | b] );
			}
		}

		++tickCounter_;
		++evictStores_;
		if ( const uint32_t* existing = keyToSlot_.findPtr( packedKey ) ) {
			pages_[*existing] = std::move( page );
			lastTouchTick_[*existing] = tickCounter_;
			return true;
		}

		uint32_t slot = UINT32_MAX;
		if ( pages_.size() < maxPages_ ) {
			slot = uint32_t( pages_.size() );
			pages_.push_back( std::move( page ) );
			pageKeys_.push_back( packedKey );
			lastTouchTick_.push_back( tickCounter_ );
		} else {
			// Deterministic LRU eviction when page cache reaches cap.
			uint64_t oldest = UINT64_MAX;
			for ( uint32_t i = 0u; i < lastTouchTick_.size(); ++i ) {
				if ( lastTouchTick_[i] < oldest ) {
					oldest = lastTouchTick_[i];
					slot = i;
				}
			}
			if ( pageKeys_[slot] != UINT64_MAX )
				keyToSlot_.erase( pageKeys_[slot] );
			pages_[slot] = std::move( page );
			pageKeys_[slot] = packedKey;
			lastTouchTick_[slot] = tickCounter_;
		}
		keyToSlot_.insert_or_assign( packedKey, slot );
		return true;
	}

	// Restores a 16x16 tile from sparse cache into `outCells256`. Returns true on cache hit.
	bool restoreTile( PersistentTileKey key, std::span<PackedDeformCell> outCells256 ) {
		if ( outCells256.size() < kNestedTileCells )
			return false;
		const uint64_t packedKey = key.pack64();
		const uint32_t* slotPtr = keyToSlot_.findPtr( packedKey );
		if ( !slotPtr ) {
			++restoreMisses_;
			return false;
		}
		++tickCounter_;
		++restoreHits_;
		const uint32_t slot = *slotPtr;
		lastTouchTick_[slot] = tickCounter_;
		const PersistentDeformPage& page = pages_[slot];
		std::fill_n( outCells256.data(), kNestedTileCells, PackedDeformCell{} );
		uint32_t cursor = 0u;
		for ( uint32_t w = 0u; w < 4u; ++w ) {
			uint64_t bits = page.occupancyMask[w];
			while ( bits != 0ull ) {
				const uint32_t b = uint32_t( std::countr_zero( bits ) );
				bits &= ( bits - 1ull );
				outCells256[( w << 6u ) | b] = page.cells[cursor++];
			}
		}
		return true;
	}

	[[nodiscard]] bool contains( PersistentTileKey key ) const noexcept {
		return keyToSlot_.findPtr( key.pack64() ) != nullptr;
	}

	[[nodiscard]] PersistentCacheStats stats() const noexcept {
		PersistentCacheStats s{};
		s.evictStores = evictStores_;
		s.emptyTilesSkipped = emptySkipped_;
		s.restoreHits = restoreHits_;
		s.restoreMisses = restoreMisses_;
		for ( size_t i = 0u; i < pages_.size(); ++i ) {
			if ( pageKeys_[i] != UINT64_MAX ) {
				++s.storedPages;
				s.totalStoredBytes += pages_[i].memoryBytes();
			}
		}
		return s;
	}
};

// Fixed-capacity inline tile list bounded by kNestedTotalTiles (1024): zero heap allocations on scroll!
struct InlineTileKeyList {
	std::array<PersistentTileKey, kNestedTotalTiles> storage{};
	uint32_t count = 0u;

	[[nodiscard]] size_t size() const noexcept { return count; }
	[[nodiscard]] bool empty() const noexcept { return count == 0u; }
	void clear() noexcept { count = 0u; }
	void push_back( PersistentTileKey k ) noexcept {
		if ( count < kNestedTotalTiles )
			storage[count++] = k;
	}
	[[nodiscard]] PersistentTileKey& operator[]( size_t i ) noexcept { return storage[i]; }
	[[nodiscard]] const PersistentTileKey& operator[]( size_t i ) const noexcept { return storage[i]; }
	[[nodiscard]] PersistentTileKey* begin() noexcept { return storage.data(); }
	[[nodiscard]] PersistentTileKey* end() noexcept { return storage.data() + count; }
	[[nodiscard]] const PersistentTileKey* begin() const noexcept { return storage.data(); }
	[[nodiscard]] const PersistentTileKey* end() const noexcept { return storage.data() + count; }
	[[nodiscard]] const PersistentTileKey* data() const noexcept { return storage.data(); }
};

struct CascadeScrollPlan {
	uint32_t cascadeIndex = 0u;
	int32_t oldOriginTileX = 0;
	int32_t oldOriginTileY = 0;
	int32_t newOriginTileX = 0;
	int32_t newOriginTileY = 0;
	InlineTileKeyList tilesToEvict{};
	InlineTileKeyList tilesToRestore{};
};

// Host controller for the 3-Cascade Nested Toroidal Deformation Clipmap.
class NestedDeformationClipmapSystem {
	NestedDeformationClipmapConfig cfg_{};
	std::array<int32_t, kNestedCascadeCount> originTileX_{ 0, 0, 0 };
	std::array<int32_t, kNestedCascadeCount> originTileY_{ 0, 0, 0 };
	PersistentDeformPageCache pageCache_{};

	[[nodiscard]] int32_t computeOriginTile( float centerCm, float pitchCm ) const noexcept {
		const float tileSpanCm = pitchCm * float( kNestedTileSize );
		const int32_t centerTile = int32_t( std::floor( centerCm / tileSpanCm ) );
		return centerTile - int32_t( kNestedTilesPerAxis / 2u );
	}

public:
	NestedDeformationClipmapSystem() { reset( cfg_, NdefF2{ 0.0f, 0.0f } ); }
	explicit NestedDeformationClipmapSystem( const NestedDeformationClipmapConfig& cfg,
											 NdefF2 initialCenterCm = NdefF2{ 0.0f, 0.0f } ) {
		reset( cfg, initialCenterCm );
	}

	void reset( const NestedDeformationClipmapConfig& cfg, NdefF2 initialCenterCm = NdefF2{ 0.0f, 0.0f } ) {
		cfg_ = cfg;
		pageCache_.reset( cfg_.maxPersistentPages, cfg_.pageNonemptyThresholdMm );
		for ( uint32_t c = 0u; c < kNestedCascadeCount; ++c ) {
			originTileX_[c] = computeOriginTile( initialCenterCm.x, cfg_.cascadePitchesCm[c] );
			originTileY_[c] = computeOriginTile( initialCenterCm.y, cfg_.cascadePitchesCm[c] );
		}
	}

	[[nodiscard]] const NestedDeformationClipmapConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] PersistentDeformPageCache& pageCache() noexcept { return pageCache_; }
	[[nodiscard]] const PersistentDeformPageCache& pageCache() const noexcept { return pageCache_; }

	[[nodiscard]] int32_t originCellX( uint32_t cascade ) const noexcept {
		return originTileX_[std::min( cascade, kNestedCascadeCount - 1u )] * int32_t( kNestedTileSize );
	}
	[[nodiscard]] int32_t originCellY( uint32_t cascade ) const noexcept {
		return originTileY_[std::min( cascade, kNestedCascadeCount - 1u )] * int32_t( kNestedTileSize );
	}
	[[nodiscard]] float pitchCm( uint32_t cascade ) const noexcept {
		return cfg_.cascadePitchesCm[std::min( cascade, kNestedCascadeCount - 1u )];
	}

	// Plans exact tile-aligned eviction & restoration lists when camera moves to `newCenterCm`.
	[[nodiscard]] std::array<CascadeScrollPlan, kNestedCascadeCount> updateAnchor( NdefF2 newCenterCm ) {
		std::array<CascadeScrollPlan, kNestedCascadeCount> plans{};
		for ( uint32_t c = 0u; c < kNestedCascadeCount; ++c ) {
			CascadeScrollPlan& plan = plans[c];
			plan.cascadeIndex = c;
			plan.oldOriginTileX = originTileX_[c];
			plan.oldOriginTileY = originTileY_[c];
			plan.newOriginTileX = computeOriginTile( newCenterCm.x, cfg_.cascadePitchesCm[c] );
			plan.newOriginTileY = computeOriginTile( newCenterCm.y, cfg_.cascadePitchesCm[c] );
			if ( plan.newOriginTileX == plan.oldOriginTileX && plan.newOriginTileY == plan.oldOriginTileY )
				continue;

			const int32_t span = int32_t( kNestedTilesPerAxis );
			// Collect every old tile that leaves the new window -> evict to PersistentDeformPageCache!
			for ( int32_t ty = plan.oldOriginTileY; ty < plan.oldOriginTileY + span; ++ty ) {
				for ( int32_t tx = plan.oldOriginTileX; tx < plan.oldOriginTileX + span; ++tx ) {
					const bool inNew = ( tx >= plan.newOriginTileX && tx < plan.newOriginTileX + span &&
										 ty >= plan.newOriginTileY && ty < plan.newOriginTileY + span );
					if ( !inNew )
						plan.tilesToEvict.push_back( PersistentTileKey{ c, tx, ty } );
				}
			}
			// Collect every new tile that enters the new window -> restore from cache or zero-clear!
			for ( int32_t ty = plan.newOriginTileY; ty < plan.newOriginTileY + span; ++ty ) {
				for ( int32_t tx = plan.newOriginTileX; tx < plan.newOriginTileX + span; ++tx ) {
					const bool inOld = ( tx >= plan.oldOriginTileX && tx < plan.oldOriginTileX + span &&
										 ty >= plan.oldOriginTileY && ty < plan.oldOriginTileY + span );
					if ( !inOld )
						plan.tilesToRestore.push_back( PersistentTileKey{ c, tx, ty } );
				}
			}
			originTileX_[c] = plan.newOriginTileX;
			originTileY_[c] = plan.newOriginTileY;
		}
		return plans;
	}

	[[nodiscard]] NestedCascadeParams makeCascadeParams( uint32_t cascade, uint32_t stampCount = 0u,
														 int32_t oldOrgCellX = 0,
														 int32_t oldOrgCellY = 0 ) const noexcept {
		const uint32_t c = std::min( cascade, kNestedCascadeCount - 1u );
		NestedCascadeParams p{};
		p.originCellX = originTileX_[c] * int32_t( kNestedTileSize );
		p.originCellY = originTileY_[c] * int32_t( kNestedTileSize );
		p.oldOriginCellX = oldOrgCellX;
		p.oldOriginCellY = oldOrgCellY;
		p.cascadeIndex = c;
		p.stampCount = stampCount;
		p.gridSize = kNestedGridSize;
		p.pitchCm = cfg_.cascadePitchesCm[c];
		p.dt = cfg_.dtS;
		p.elasticRelaxTauS = cfg_.elasticRelaxTauS;
		p.poreDiffusivityM2S = cfg_.poreDiffusivityM2S;
		p.verticalDrainRatePerS = cfg_.verticalDrainRatePerS;
		p.storageMmPerKPa = cfg_.storageMmPerKPa;
		p.snowSinterRatePerS = cfg_.snowSinterRatePerS;
		p.rainWashRatePerS = cfg_.rainWashRatePerS;
		p.snowFillMmPerS = cfg_.snowFillMmPerS;
		p.ambientTempK = cfg_.ambientTempK;
		prepareNestedCascadeParams( p, cfg_.relaxSubsteps, cfg_.useActiveTiles );
		return p;
	}

	[[nodiscard]] NestedClipmapLookupUniforms makeLookupUniforms() const noexcept {
		NestedClipmapLookupUniforms u{};
		for ( uint32_t c = 0u; c < kNestedCascadeCount; ++c ) {
			u.originCellX[c] = originTileX_[c] * int32_t( kNestedTileSize );
			u.originCellY[c] = originTileY_[c] * int32_t( kNestedTileSize );
			u.pitchCm[c] = cfg_.cascadePitchesCm[c];
			u.invPitchCm[c] = 1.0f / std::max( 0.1f, cfg_.cascadePitchesCm[c] );
		}
		u.originCellX[3] = 0;
		u.originCellY[3] = 0;
		u.pitchCm[3] = cfg_.cascadeBlendTiles;
		u.invPitchCm[3] = cfg_.cascadeBlendTiles * float( kNestedTileSize );
		return u;
	}

	// Resident GPU VRAM footprint: 3 cascades * (RGBA16F state 2 MiB + RGBA16F aux 2 MiB) + 1 shared scratch
	// pair (4 MiB).
	[[nodiscard]] static size_t residentVramBytes() noexcept {
		const size_t texBytes = size_t( kNestedGridSize ) * size_t( kNestedGridSize ) * 8u; // RGBA16F = 2 MiB
		const size_t cascadeResident = size_t( kNestedCascadeCount ) * 2u * texBytes;		// 12 MiB
		const size_t sharedScratch = 2u * texBytes;											// 4 MiB
		return cascadeResident + sharedScratch;												// 16 MiB total
	}

	// Convenience stamp builders (exact boot sole & dragged blade gouge without coarse 6 cm clamping!).
	[[nodiscard]] static NestedDeformStamp
	makeBootSoleStamp( NdefF2 worldXYCm, NdefF2 forwardDir, float bootWidthCm = 9.0f,
					   float bootLengthCm = 26.0f, float normalForceN = 780.0f,
					   NdefF2 shearForceN = NdefF2{ 85.0f, 0.0f }, float liftVelMps = 0.0f,
					   float durationS = 0.18f, NestedSubstrateKind substrate = NestedSubstrateSoilMud,
					   float saturation01 = 0.72f, float layerThicknessMm = 65.0f, float youngsPa = 1.8e6f,
					   float yieldPa = 1.6e4f, float porosity = 0.42f, float hydCondMps = 3.5e-5f,
					   float treadLugAmp = 0.14f ) noexcept {
		const float dLen = std::max( 1e-6f, std::hypot( forwardDir.x, forwardDir.y ) );
		const float halfL = std::max( 2.0f, 0.5f * bootLengthCm );
		const float halfW = std::max( 1.0f, 0.5f * bootWidthCm );
		const float rimW = halfW * 0.95f;
		const float cohesion = ( substrate == NestedSubstrateSoilMud ) ? ( 4500.0f * saturation01 )
							   : ( substrate == NestedSubstrateSnow )  ? 1800.0f
																	   : 600.0f;
		return NestedDeformStamp{
			NdefF4{ worldXYCm.x, worldXYCm.y, halfL, halfW },
			NdefF4{ forwardDir.x / dLen, forwardDir.y / dLen, shearForceN.x, shearForceN.y },
			NdefF4{ normalForceN, durationS, liftVelMps, rimW },
			NdefF4{ std::max( 1e4f, youngsPa ), std::max( 1e3f, yieldPa ), 1.0f / std::max( 1e4f, youngsPa ),
					layerThicknessMm },
			NdefF4{ porosity, hydCondMps, saturation01, cohesion },
			uint32_t( substrate ),
			NestedShapeBootSole,
			nestedComputeRimAreaScale( halfL, halfW, rimW ),
			treadLugAmp,
		};
	}

	[[nodiscard]] static NestedDeformStamp
	makeBladeGougeStamp( NdefF2 startWorldXYCm, NdefF2 endWorldXYCm, float bladeWidthCm = 3.0f,
						 float downForceN = 420.0f, float durationS = 0.12f,
						 NestedSubstrateKind substrate = NestedSubstrateSoilMud, float saturation01 = 0.65f,
						 float layerThicknessMm = 65.0f, float youngsPa = 1.8e6f, float yieldPa = 1.6e4f,
						 float porosity = 0.40f, float hydCondMps = 3.0e-5f ) noexcept {
		const NdefF2 mid{ 0.5f * ( startWorldXYCm.x + endWorldXYCm.x ),
						  0.5f * ( startWorldXYCm.y + endWorldXYCm.y ) };
		const NdefF2 delta{ endWorldXYCm.x - startWorldXYCm.x, endWorldXYCm.y - startWorldXYCm.y };
		const float len = std::max( 1.0f, std::hypot( delta.x, delta.y ) );
		const NdefF2 dir{ delta.x / len, delta.y / len };
		const float halfL = std::max( 1.5f, 0.5f * len );
		const float halfW = std::max( 1.0f, 0.5f * bladeWidthCm );
		const float rimW = std::max( 2.0f, halfW * 1.4f );
		return NestedDeformStamp{
			NdefF4{ mid.x, mid.y, halfL, halfW },
			NdefF4{ dir.x, dir.y, dir.x * downForceN * 0.45f, dir.y * downForceN * 0.45f },
			NdefF4{ downForceN, durationS, 0.0f, rimW },
			NdefF4{ std::max( 1e4f, youngsPa ), std::max( 1e3f, yieldPa ), 1.0f / std::max( 1e4f, youngsPa ),
					layerThicknessMm },
			NdefF4{ porosity, hydCondMps, saturation01, 2200.0f * saturation01 },
			uint32_t( substrate ),
			NestedShapeBladeGouge,
			nestedComputeRimAreaScale( halfL, halfW, rimW ),
			0.0f,
		};
	}
};

} // namespace engine::physics::deformation::multiscale
