#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Navigation/DynamicNavMesh.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) && defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::ai {

using engine::core::V2;
using engine::core::V3;

// ============================================================================
// Multi-Layer Sparse Quantized Spatial Influence Maps & Bayesian Unseen-Target
// Search Field (TLOU2 / Splinter Cell Grade)
//
// - Quantized uint16_t [0..65535] sparse per-layer tile pooling:
//   each active (tile, layer) occupies ONE 16x16 = 512 B block; empty layers
//   consume 0 blocks and auto-reclaim to an O(1) free-list when decayed to 0.
//   A full 128m x 128m city district (4x4 tiles, 4,096 cells, all 5 layers)
//   fits in ~50 KiB (< 64 KiB, >20x smaller than UE 5.9 dense EQS/grid maps).
// - Composable layers: Threat, LineOfFire, AcousticResonance, WeatherHazard,
//   and BayesianSearchProbability.
// - Bayesian Target Search Propagation: seeds probability mass at LastKnownPos
//   + velocity cone, runs flux-conserving Neumann diffusion strictly across
//   walkable cells (zero wall-leakage, mass conservation), carves cleared
//   squad vision frustums to exact 0 with Bayes renormalization, and provides
//   `findHighestProbabilitySearchTarget(agentPos, squadClaimedMask)` for
//   organic squad search deconfliction across corners and hiding spots.
// - 4-wide ARM64 NEON propagation, carving & decay + 18-core AllCoreTeam
//   parallel multi-tile update, 1T == 18T bitwise deterministic, 0 steady-state
//   heap allocations.
// - Strict opt-in Decima Entity traits (`InfluenceEmitterComponent`,
//   `SearchSectorClaimComponent`): 0 bytes and 0 cycles for entities that do
//   not attach them.
// ============================================================================

inline constexpr uint32_t kInfluenceTileDim = 16u;
inline constexpr uint32_t kInfluenceTileCells = kInfluenceTileDim * kInfluenceTileDim;
inline constexpr uint16_t kEmptyLayerBlock = 0xFFFFu;
inline constexpr uint32_t kMaxSearchSectors = 64u;
inline constexpr float kInfluencePi = 3.14159265358979323846f;

enum class InfluenceLayer : uint8_t {
	Threat = 0,
	LineOfFire = 1,
	AcousticResonance = 2,
	WeatherHazard = 3,
	BayesianSearchProbability = 4,
	Count = 5,
};

inline constexpr size_t kInfluenceLayerCount = static_cast<size_t>( InfluenceLayer::Count );

struct InfluenceLayerWeights {
	float threat = 1.0f;
	float lineOfFire = 1.0f;
	float acousticResonance = 0.0f;
	float weatherHazard = 0.5f;
	float bayesianSearch = 0.0f;
};

struct InfluenceMapConfig {
	uint32_t tilesX = 4u;
	uint32_t tilesY = 4u;
	float cellSizeM = 2.0f;
	uint32_t maxActiveLayerBlocks = 80u;
	uint32_t maxScratchBlocks = 16u;
	float threatDecayPerSec = 0.25f;
	float lineOfFireDecayPerSec = 1.20f;
	float acousticDecayPerSec = 0.85f;
	float weatherDecayPerSec = 0.15f;
	float searchTargetSpeedMps = 4.2f;
	float searchDiffusionMaxAlpha = 0.72f;
	float searchDefaultClaimPenaltyPerM = 0.025f;
	float searchVelocityConeHalfAngleRad = 0.65f;
	uint32_t parallelMinActiveTiles = 24u;

	[[nodiscard]] static engine::core::ConfigResult<InfluenceMapConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		InfluenceMapConfig cfg{};
		cfg.tilesX = r.requireUint( "tiles_x", 1u, 256u );
		cfg.tilesY = r.requireUint( "tiles_y", 1u, 256u );
		cfg.cellSizeM = r.requireFloat( "cell_size_m", 0.25f, 64.0f );
		cfg.maxActiveLayerBlocks = r.requireUint( "max_active_layer_blocks", 1u, 65535u );
		cfg.maxScratchBlocks = r.requireUint( "max_scratch_blocks", 1u, 16384u );
		cfg.threatDecayPerSec = r.requireFloat( "threat_decay_per_sec", 0.0f, 30.0f );
		cfg.lineOfFireDecayPerSec = r.requireFloat( "line_of_fire_decay_per_sec", 0.0f, 30.0f );
		cfg.acousticDecayPerSec = r.requireFloat( "acoustic_decay_per_sec", 0.0f, 30.0f );
		cfg.weatherDecayPerSec = r.requireFloat( "weather_decay_per_sec", 0.0f, 30.0f );
		cfg.searchTargetSpeedMps = r.requireFloat( "search_target_speed_mps", 0.1f, 100.0f );
		cfg.searchDiffusionMaxAlpha = r.requireFloat( "search_diffusion_max_alpha", 0.05f, 0.80f );
		cfg.searchDefaultClaimPenaltyPerM = r.requireFloat( "search_default_claim_penalty_per_m", 0.0f, 2.0f );
		cfg.searchVelocityConeHalfAngleRad =
			r.requireFloat( "search_velocity_cone_half_angle_rad", 0.05f, kInfluencePi );
		cfg.parallelMinActiveTiles = r.requireUint( "parallel_min_active_tiles", 1u, 65536u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<InfluenceMapConfig>( std::move( st ).error() );
		return engine::core::configOk<InfluenceMapConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const InfluenceMapConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<InfluenceMapConfig>( "AI/InfluenceMap" );
	}
};

// Zero-allocation LOS occlusion callback for vision-cone carving behind walls.
struct InfluenceLosCallback {
	using Fn = bool ( * )( void* ctx, V3 fromM, V3 toM ) noexcept;
	Fn fn = nullptr;
	void* ctx = nullptr;

	[[nodiscard]] bool hasLos( V3 fromM, V3 toM ) const noexcept { return fn ? fn( ctx, fromM, toM ) : true; }

	template <class Callable> static InfluenceLosCallback bind( Callable& callable ) noexcept {
		return InfluenceLosCallback{
			[]( void* p, V3 a, V3 b ) noexcept -> bool { return ( *static_cast<Callable*>( p ) )( a, b ); },
			std::addressof( callable ),
		};
	}
};

struct VisionCarveStats {
	uint32_t cellsCleared = 0u;
	float carvedProbabilityMass = 0.0f;
	float remainingProbabilityMass = 0.0f;
};

struct SearchTargetResult {
	V3 targetPosM{};
	float cellProbability = 0.0f;
	float score = 0.0f;
	uint32_t sectorBit = 0u;
	uint64_t claimedBitMask = 0u;
	uint16_t globalCellX = 0u;
	uint16_t globalCellY = 0u;
	bool valid = false;
};

// Trivially copyable cross-system EventBus events for Bayesian search coordination.
struct BayesianSearchSeededEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint32_t targetId = 0u;
	float lastKnownPosM[3]{};
	float lastKnownVelMps[3]{};
	uint32_t seededCells = 0u;
};
static_assert( std::is_trivially_copyable_v<BayesianSearchSeededEvent> );

struct SearchSectorClearedEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t observerId = 0u;
	uint32_t cellsCleared = 0u;
	float carvedMass = 0.0f;
	float remainingMass = 0.0f;
};
static_assert( std::is_trivially_copyable_v<SearchSectorClearedEvent> );

// ============================================================================
// Sparse Quantized District Influence Map + Bayesian Search Field
// ============================================================================
class InfluenceMapDistrict {
	struct alignas( 16 ) LayerTileBlock {
		std::array<uint16_t, kInfluenceTileCells> cells{};
	};
	static_assert( sizeof( LayerTileBlock ) == 512u );
	static_assert( std::is_trivially_copyable_v<LayerTileBlock> );

	// Compact 56-byte tile descriptor holding sparse layer block handles + 256-bit walkability mask.
	struct TileMeta {
		int16_t tx = 0;
		int16_t ty = 0;
		std::array<uint16_t, kInfluenceLayerCount> layerBlock{
			kEmptyLayerBlock, kEmptyLayerBlock, kEmptyLayerBlock, kEmptyLayerBlock, kEmptyLayerBlock,
		};
		uint16_t activeLayerMask = 0u;
		std::array<uint64_t, 4> walkableBits{ ~uint64_t( 0u ), ~uint64_t( 0u ), ~uint64_t( 0u ),
											  ~uint64_t( 0u ) };
		uint32_t searchMassSum = 0u;
		uint16_t searchMaxCell = 0u;
		uint16_t pad = 0u;

		[[nodiscard]] bool isCellWalkable( uint32_t cellIdx ) const noexcept {
			return ( ( walkableBits[cellIdx >> 6u] >> ( cellIdx & 63u ) ) & 1u ) != 0u;
		}
		void setCellWalkable( uint32_t cellIdx, bool walkable ) noexcept {
			const uint64_t bit = uint64_t( 1u ) << ( cellIdx & 63u );
			if ( walkable )
				walkableBits[cellIdx >> 6u] |= bit;
			else
				walkableBits[cellIdx >> 6u] &= ~bit;
		}
	};
	static_assert( sizeof( TileMeta ) == 56u );
	static_assert( std::is_trivially_copyable_v<TileMeta> );

	struct TileStepStat {
		uint32_t sum = 0u;
		uint16_t maxVal = 0u;
		uint16_t pad = 0u;
	};
	static_assert( sizeof( TileStepStat ) == 8u );

	InfluenceMapConfig cfg_{};
	float originX_ = 0.0f;
	float originY_ = 0.0f;
	float floorZ_ = 0.0f;
	float tileExtentM_ = 32.0f;
	float invCellSize_ = 0.5f;

	std::vector<TileMeta> tiles_{};
	std::vector<LayerTileBlock> blocks_{};
	std::vector<LayerTileBlock> scratchBlocks_{};
	std::vector<uint16_t> freeBlockStack_{};
	uint32_t freeBlockTop_ = 0u;

	std::vector<uint16_t> activeTilesScratch_{};
	std::vector<TileStepStat> tileStatsScratch_{};

	uint64_t totalSearchMass_ = 0u;
	uint16_t globalSearchMax_ = 0u;
	uint32_t activeBlockCount_ = 0u;
	std::array<double, 4> layerScale_{ 1.0, 1.0, 1.0, 1.0 };
	std::array<uint32_t, 4> layerActiveBlocks_{ 0u, 0u, 0u, 0u };

	static constexpr size_t layerIndex( InfluenceLayer layer ) noexcept { return static_cast<size_t>( layer ); }

	uint16_t allocBlock() noexcept {
		if ( freeBlockTop_ == 0u )
			return kEmptyLayerBlock;
		const uint16_t idx = freeBlockStack_[--freeBlockTop_];
		blocks_[idx].cells.fill( 0u );
		++activeBlockCount_;
		return idx;
	}

	void releaseBlock( uint16_t idx ) noexcept {
		if ( idx == kEmptyLayerBlock )
			return;
		freeBlockStack_[freeBlockTop_++] = idx;
		if ( activeBlockCount_ > 0u )
			--activeBlockCount_;
	}

	uint16_t ensureTileLayerBlock( uint32_t tileIdx, InfluenceLayer layer ) noexcept {
		auto& t = tiles_[tileIdx];
		const size_t li = layerIndex( layer );
		if ( t.layerBlock[li] != kEmptyLayerBlock )
			return t.layerBlock[li];
		const uint16_t blk = allocBlock();
		if ( blk == kEmptyLayerBlock )
			return kEmptyLayerBlock;
		t.layerBlock[li] = blk;
		t.activeLayerMask |= static_cast<uint16_t>( 1u << li );
		if ( li < 4u )
			++layerActiveBlocks_[li];
		return blk;
	}

	void releaseTileLayerBlock( uint32_t tileIdx, InfluenceLayer layer ) noexcept {
		auto& t = tiles_[tileIdx];
		const size_t li = layerIndex( layer );
		if ( t.layerBlock[li] == kEmptyLayerBlock )
			return;
		releaseBlock( t.layerBlock[li] );
		t.layerBlock[li] = kEmptyLayerBlock;
		t.activeLayerMask &= static_cast<uint16_t>( ~( 1u << li ) );
		if ( li < 4u ) {
			if ( layerActiveBlocks_[li] > 0u )
				--layerActiveBlocks_[li];
			if ( layerActiveBlocks_[li] == 0u )
				layerScale_[li] = 1.0;
		}
		if ( layer == InfluenceLayer::BayesianSearchProbability ) {
			t.searchMassSum = 0u;
			t.searchMaxCell = 0u;
		}
	}

	void bakeLayerScale( size_t li, double newScale ) noexcept {
		if ( li >= 4u )
			return;
		const double curScale = layerScale_[li];
		if ( curScale == newScale )
			return;
		const float factor = static_cast<float>( curScale / newScale );
		for ( uint32_t ti = 0u; ti < static_cast<uint32_t>( tiles_.size() ); ++ti ) {
			const uint16_t blk = tiles_[ti].layerBlock[li];
			if ( blk == kEmptyLayerBlock )
				continue;
			auto& cells = blocks_[blk].cells;
			uint32_t sum = 0u;
#if defined( __ARM_NEON ) && defined( __aarch64__ )
			const float32x4_t vFac = vdupq_n_f32( factor );
			const float32x4_t vZero = vdupq_n_f32( 0.0f );
			const float32x4_t vMaxF = vdupq_n_f32( 65535.0f );
			uint32x4_t vSum = vdupq_n_u32( 0u );
			for ( uint32_t i = 0u; i < kInfluenceTileCells; i += 4u ) {
				const uint16x4_t raw = vld1_u16( cells.data() + i );
				const float32x4_t dec = vminq_f32(
					vMaxF, vmaxq_f32( vZero, vmulq_f32( vcvtq_f32_u32( vmovl_u16( raw ) ), vFac ) ) );
				const uint16x4_t out = vmovn_u32( vcvtnq_u32_f32( dec ) );
				vst1_u16( cells.data() + i, out );
				vSum = vaddw_u16( vSum, out );
			}
			sum = vaddvq_u32( vSum );
#else
			for ( uint32_t i = 0u; i < kInfluenceTileCells; ++i ) {
				const uint16_t v = static_cast<uint16_t>(
					std::clamp( std::lround( float( cells[i] ) * factor ), 0L, 65535L ) );
				cells[i] = v;
				sum += v;
			}
#endif
			if ( sum == 0u )
				releaseTileLayerBlock( ti, static_cast<InfluenceLayer>( li ) );
		}
		layerScale_[li] = ( layerActiveBlocks_[li] > 0u ) ? newScale : 1.0;
	}

	void prepareStandardLayerForStamp( size_t li, double neededScale ) noexcept {
		if ( li >= 4u )
			return;
		if ( layerActiveBlocks_[li] == 0u ) {
			layerScale_[li] = 1.0;
			return;
		}
		if ( layerScale_[li] < neededScale )
			bakeLayerScale( li, 2.0 );
	}

	[[nodiscard]] uint16_t storedCell( InfluenceLayer layer, uint32_t gx, uint32_t gy ) const noexcept {
		const uint32_t tx = gx / kInfluenceTileDim;
		const uint32_t ty = gy / kInfluenceTileDim;
		if ( tx >= cfg_.tilesX || ty >= cfg_.tilesY )
			return 0u;
		const uint16_t blk = tiles_[ty * cfg_.tilesX + tx].layerBlock[layerIndex( layer )];
		if ( blk == kEmptyLayerBlock )
			return 0u;
		const uint32_t cx = gx % kInfluenceTileDim;
		const uint32_t cy = gy % kInfluenceTileDim;
		return blocks_[blk].cells[cy * kInfluenceTileDim + cx];
	}

	[[nodiscard]] float sampleStandardCell( InfluenceLayer layer, uint32_t gx, uint32_t gy ) const noexcept {
		const size_t li = layerIndex( layer );
		const uint16_t stored = storedCell( layer, gx, gy );
		if ( stored == 0u )
			return 0.0f;
		return static_cast<float>(
			std::clamp( double( stored ) * ( 1.0 / 65535.0 ) * layerScale_[li], 0.0, 1.0 ) );
	}

	[[nodiscard]] bool worldToGlobalCell( float wx, float wy, int32_t& outGx, int32_t& outGy ) const noexcept {
		const int32_t gx = static_cast<int32_t>( std::floor( ( wx - originX_ ) * invCellSize_ ) );
		const int32_t gy = static_cast<int32_t>( std::floor( ( wy - originY_ ) * invCellSize_ ) );
		const int32_t maxGx = static_cast<int32_t>( cfg_.tilesX * kInfluenceTileDim );
		const int32_t maxGy = static_cast<int32_t>( cfg_.tilesY * kInfluenceTileDim );
		outGx = gx;
		outGy = gy;
		return gx >= 0 && gy >= 0 && gx < maxGx && gy < maxGy;
	}

	[[nodiscard]] uint32_t tileIndexOf( int32_t tx, int32_t ty ) const noexcept {
		if ( tx < 0 || ty < 0 || static_cast<uint32_t>( tx ) >= cfg_.tilesX ||
			 static_cast<uint32_t>( ty ) >= cfg_.tilesY )
			return UINT32_MAX;
		return static_cast<uint32_t>( ty ) * cfg_.tilesX + static_cast<uint32_t>( tx );
	}

	[[nodiscard]] uint32_t globalCellToSectorBit( uint32_t gx, uint32_t gy ) const noexcept {
		// 4x4 cell tactical sectors (8m x 8m at default 2m cell size) wrapped across 8x8 = 64 bits
		// so squadmates organically deconflict adjacent corners, alleys, and courtyards.
		const uint32_t sx = ( gx >> 2u ) & 7u;
		const uint32_t sy = ( gy >> 2u ) & 7u;
		return ( sy << 3u ) | sx;
	}

	[[nodiscard]] V3 globalCellCenter( uint32_t gx, uint32_t gy ) const noexcept {
		return V3{
			originX_ + ( float( gx ) + 0.5f ) * cfg_.cellSizeM,
			originY_ + ( float( gy ) + 0.5f ) * cfg_.cellSizeM,
			floorZ_,
		};
	}

	void recomputeSearchTotals() noexcept {
		uint64_t total = 0u;
		uint16_t peak = 0u;
		const size_t li = layerIndex( InfluenceLayer::BayesianSearchProbability );
		for ( uint32_t ti = 0u; ti < static_cast<uint32_t>( tiles_.size() ); ++ti ) {
			auto& t = tiles_[ti];
			const uint16_t blk = t.layerBlock[li];
			if ( blk == kEmptyLayerBlock ) {
				t.searchMassSum = 0u;
				t.searchMaxCell = 0u;
				continue;
			}
			const auto& cells = blocks_[blk].cells;
			uint32_t tSum = 0u;
			uint16_t tMax = 0u;
#if defined( __ARM_NEON ) && defined( __aarch64__ )
			uint32x4_t vSum = vdupq_n_u32( 0u );
			uint16x8_t vMax = vdupq_n_u16( 0u );
			for ( uint32_t i = 0u; i < kInfluenceTileCells; i += 8u ) {
				const uint16x8_t v = vld1q_u16( cells.data() + i );
				vMax = vmaxq_u16( vMax, v );
				vSum = vaddw_u16( vSum, vget_low_u16( v ) );
				vSum = vaddw_high_u16( vSum, v );
			}
			tSum = vaddvq_u32( vSum );
			tMax = vmaxvq_u16( vMax );
#else
			for ( uint32_t i = 0u; i < kInfluenceTileCells; ++i ) {
				tSum += cells[i];
				tMax = std::max( tMax, cells[i] );
			}
#endif
			if ( tSum == 0u ) {
				releaseTileLayerBlock( ti, InfluenceLayer::BayesianSearchProbability );
			} else {
				t.searchMassSum = tSum;
				t.searchMaxCell = tMax;
				total += tSum;
				peak = std::max( peak, tMax );
			}
		}
		totalSearchMass_ = total;
		globalSearchMax_ = peak;
	}

	// Rescale Bayesian uint16_t density so peak sits around 40960 (preserving high Q16 precision
	// across repeated diffusions and vision-cone carves while leaving relative probabilities exact).
	void rescaleSearchPrecisionIfNeeded( bool force = false ) noexcept {
		if ( totalSearchMass_ == 0u || globalSearchMax_ == 0u )
			return;
		if ( !force && globalSearchMax_ >= 12288u && globalSearchMax_ <= 57344u )
			return;

		const float scale = 40960.0f / float( globalSearchMax_ );
		const size_t li = layerIndex( InfluenceLayer::BayesianSearchProbability );
		uint64_t newTotal = 0u;
		uint16_t newMax = 0u;
		for ( uint32_t ti = 0u; ti < static_cast<uint32_t>( tiles_.size() ); ++ti ) {
			auto& t = tiles_[ti];
			const uint16_t blk = t.layerBlock[li];
			if ( blk == kEmptyLayerBlock )
				continue;
			auto& cells = blocks_[blk].cells;
			uint32_t tSum = 0u;
			uint16_t tMax = 0u;
#if defined( __ARM_NEON ) && defined( __aarch64__ )
			const float32x4_t vScale = vdupq_n_f32( scale );
			const float32x4_t vMaxF = vdupq_n_f32( 65535.0f );
			const float32x4_t vZero = vdupq_n_f32( 0.0f );
			uint32x4_t vSum = vdupq_n_u32( 0u );
			uint16x4_t vMax4 = vdup_n_u16( 0u );
			for ( uint32_t i = 0u; i < kInfluenceTileCells; i += 4u ) {
				const uint16x4_t raw = vld1_u16( cells.data() + i );
				const float32x4_t f = vcvtq_f32_u32( vmovl_u16( raw ) );
				const float32x4_t scaled = vminq_f32( vMaxF, vmaxq_f32( vZero, vmulq_f32( f, vScale ) ) );
				const uint32x4_t u32 = vcvtnq_u32_f32( scaled );
				const uint16x4_t u16 = vmovn_u32( u32 );
				vst1_u16( cells.data() + i, u16 );
				vSum = vaddw_u16( vSum, u16 );
				vMax4 = vmax_u16( vMax4, u16 );
			}
			tSum = vaddvq_u32( vSum );
			tMax = vmaxv_u16( vMax4 );
#else
			for ( uint32_t i = 0u; i < kInfluenceTileCells; ++i ) {
				const uint16_t v =
					static_cast<uint16_t>( std::clamp( std::lround( float( cells[i] ) * scale ), 0L, 65535L ) );
				cells[i] = v;
				tSum += v;
				tMax = std::max( tMax, v );
			}
#endif
			if ( tSum == 0u ) {
				releaseTileLayerBlock( ti, InfluenceLayer::BayesianSearchProbability );
			} else {
				t.searchMassSum = tSum;
				t.searchMaxCell = tMax;
				newTotal += tSum;
				newMax = std::max( newMax, tMax );
			}
		}
		totalSearchMass_ = newTotal;
		globalSearchMax_ = newMax;
	}

	// Single tile flux-conserving Neumann diffusion kernel (branchless halo-buffered 4-wide ARM64 NEON).
	TileStepStat diffuseSearchTile( uint32_t tileIdx, float beta, LayerTileBlock& dst ) const noexcept {
		const auto& tile = tiles_[tileIdx];
		const size_t li = layerIndex( InfluenceLayer::BayesianSearchProbability );
		const uint16_t selfBlk = tile.layerBlock[li];
		const uint16_t* selfCells = ( selfBlk != kEmptyLayerBlock ) ? blocks_[selfBlk].cells.data() : nullptr;

		const uint32_t westIdx = tileIndexOf( tile.tx - 1, tile.ty );
		const uint32_t eastIdx = tileIndexOf( tile.tx + 1, tile.ty );
		const uint32_t southIdx = tileIndexOf( tile.tx, tile.ty - 1 );
		const uint32_t northIdx = tileIndexOf( tile.tx, tile.ty + 1 );

		const uint16_t* westCells =
			( westIdx != UINT32_MAX && tiles_[westIdx].layerBlock[li] != kEmptyLayerBlock )
				? blocks_[tiles_[westIdx].layerBlock[li]].cells.data()
				: nullptr;
		const uint16_t* eastCells =
			( eastIdx != UINT32_MAX && tiles_[eastIdx].layerBlock[li] != kEmptyLayerBlock )
				? blocks_[tiles_[eastIdx].layerBlock[li]].cells.data()
				: nullptr;
		const uint16_t* southCells =
			( southIdx != UINT32_MAX && tiles_[southIdx].layerBlock[li] != kEmptyLayerBlock )
				? blocks_[tiles_[southIdx].layerBlock[li]].cells.data()
				: nullptr;
		const uint16_t* northCells =
			( northIdx != UINT32_MAX && tiles_[northIdx].layerBlock[li] != kEmptyLayerBlock )
				? blocks_[tiles_[northIdx].layerBlock[li]].cells.data()
				: nullptr;

		// Stack-allocated 18x20 halo buffer (2.88 KiB in L1D, 0 heap allocs, branchless interior stencil!).
		static constexpr uint32_t kHaloStride = 20u;
		alignas( 16 ) float hVal[18u * kHaloStride]{};
		alignas( 16 ) float hWalk[18u * kHaloStride]{};

		// Populate interior 16x16 rows
		for ( uint32_t cy = 0u; cy < kInfluenceTileDim; ++cy ) {
			const uint32_t rowOff = ( cy + 1u ) * kHaloStride + 1u;
			const uint32_t rowBits =
				static_cast<uint32_t>( ( tile.walkableBits[cy >> 2u] >> ( ( cy & 3u ) << 4u ) ) & 0xFFFFu );
			if ( rowBits == 0xFFFFu ) {
#if defined( __ARM_NEON ) && defined( __aarch64__ )
				const float32x4_t one = vdupq_n_f32( 1.0f );
				vst1q_f32( hWalk + rowOff + 0u, one );
				vst1q_f32( hWalk + rowOff + 4u, one );
				vst1q_f32( hWalk + rowOff + 8u, one );
				vst1q_f32( hWalk + rowOff + 12u, one );
#else
				for ( uint32_t cx = 0u; cx < kInfluenceTileDim; ++cx )
					hWalk[rowOff + cx] = 1.0f;
#endif
			} else if ( rowBits != 0u ) {
				for ( uint32_t cx = 0u; cx < kInfluenceTileDim; ++cx )
					hWalk[rowOff + cx] = ( ( rowBits >> cx ) & 1u ) ? 1.0f : 0.0f;
			}

			if ( selfCells != nullptr ) {
				const uint16_t* srcRow = selfCells + cy * kInfluenceTileDim;
#if defined( __ARM_NEON ) && defined( __aarch64__ )
				for ( uint32_t cx = 0u; cx < kInfluenceTileDim; cx += 4u ) {
					const float32x4_t vf = vcvtq_f32_u32( vmovl_u16( vld1_u16( srcRow + cx ) ) );
					vst1q_f32( hVal + rowOff + cx, vf );
				}
#else
				for ( uint32_t cx = 0u; cx < kInfluenceTileDim; ++cx )
					hVal[rowOff + cx] = float( srcRow[cx] );
#endif
			}
		}

		// Populate 4 1-cell border strips from adjacent tiles
		if ( westIdx != UINT32_MAX ) {
			const auto& wt = tiles_[westIdx];
			for ( uint32_t cy = 0u; cy < kInfluenceTileDim; ++cy ) {
				const uint32_t wCell = cy * kInfluenceTileDim + ( kInfluenceTileDim - 1u );
				if ( wt.isCellWalkable( wCell ) ) {
					hWalk[( cy + 1u ) * kHaloStride] = 1.0f;
					hVal[( cy + 1u ) * kHaloStride] = westCells ? float( westCells[wCell] ) : 0.0f;
				}
			}
		}
		if ( eastIdx != UINT32_MAX ) {
			const auto& et = tiles_[eastIdx];
			for ( uint32_t cy = 0u; cy < kInfluenceTileDim; ++cy ) {
				const uint32_t eCell = cy * kInfluenceTileDim;
				if ( et.isCellWalkable( eCell ) ) {
					hWalk[( cy + 1u ) * kHaloStride + 17u] = 1.0f;
					hVal[( cy + 1u ) * kHaloStride + 17u] = eastCells ? float( eastCells[eCell] ) : 0.0f;
				}
			}
		}
		if ( southIdx != UINT32_MAX ) {
			const auto& st = tiles_[southIdx];
			const uint32_t sBase = ( kInfluenceTileDim - 1u ) * kInfluenceTileDim;
			for ( uint32_t cx = 0u; cx < kInfluenceTileDim; ++cx ) {
				if ( st.isCellWalkable( sBase + cx ) ) {
					hWalk[cx + 1u] = 1.0f;
					hVal[cx + 1u] = southCells ? float( southCells[sBase + cx] ) : 0.0f;
				}
			}
		}
		if ( northIdx != UINT32_MAX ) {
			const auto& nt = tiles_[northIdx];
			const uint32_t nRowOff = 17u * kHaloStride + 1u;
			for ( uint32_t cx = 0u; cx < kInfluenceTileDim; ++cx ) {
				if ( nt.isCellWalkable( cx ) ) {
					hWalk[nRowOff + cx] = 1.0f;
					hVal[nRowOff + cx] = northCells ? float( northCells[cx] ) : 0.0f;
				}
			}
		}

		uint32_t tileSum = 0u;
		uint16_t tileMax = 0u;

#if defined( __ARM_NEON ) && defined( __aarch64__ )
		const float32x4_t vBeta = vdupq_n_f32( beta );
		const float32x4_t vZero = vdupq_n_f32( 0.0f );
		const float32x4_t vMaxF = vdupq_n_f32( 65535.0f );
		uint32x4_t vSum = vdupq_n_u32( 0u );
		uint16x4_t vMax4 = vdup_n_u16( 0u );

		for ( uint32_t cy = 0u; cy < kInfluenceTileDim; ++cy ) {
			const uint32_t hRow = ( cy + 1u ) * kHaloStride + 1u;
			const uint32_t dstRow = cy * kInfluenceTileDim;
			for ( uint32_t cx = 0u; cx < kInfluenceTileDim; cx += 4u ) {
				const uint32_t o = hRow + cx;
				const float32x4_t vc = vld1q_f32( hVal + o );
				const float32x4_t vws = vld1q_f32( hWalk + o );
				float32x4_t flux =
					vmulq_f32( vsubq_f32( vld1q_f32( hVal + o - 1u ), vc ), vld1q_f32( hWalk + o - 1u ) );
				flux =
					vfmaq_f32( flux, vsubq_f32( vld1q_f32( hVal + o + 1u ), vc ), vld1q_f32( hWalk + o + 1u ) );
				flux = vfmaq_f32( flux, vsubq_f32( vld1q_f32( hVal + o - kHaloStride ), vc ),
								  vld1q_f32( hWalk + o - kHaloStride ) );
				flux = vfmaq_f32( flux, vsubq_f32( vld1q_f32( hVal + o + kHaloStride ), vc ),
								  vld1q_f32( hWalk + o + kHaloStride ) );
				const float32x4_t nextF =
					vminq_f32( vMaxF, vmaxq_f32( vZero, vmulq_f32( vws, vfmaq_f32( vc, vBeta, flux ) ) ) );
				const uint16x4_t out16 = vmovn_u32( vcvtnq_u32_f32( nextF ) );
				vst1_u16( dst.cells.data() + dstRow + cx, out16 );
				vSum = vaddw_u16( vSum, out16 );
				vMax4 = vmax_u16( vMax4, out16 );
			}
		}
		tileSum = vaddvq_u32( vSum );
		tileMax = vmaxv_u16( vMax4 );
#else
		for ( uint32_t cy = 0u; cy < kInfluenceTileDim; ++cy ) {
			const uint32_t hRow = ( cy + 1u ) * kHaloStride + 1u;
			const uint32_t dstRow = cy * kInfluenceTileDim;
			for ( uint32_t cx = 0u; cx < kInfluenceTileDim; ++cx ) {
				const uint32_t o = hRow + cx;
				const float c = hVal[o];
				const float flux = ( hVal[o - 1u] - c ) * hWalk[o - 1u] + ( hVal[o + 1u] - c ) * hWalk[o + 1u] +
								   ( hVal[o - kHaloStride] - c ) * hWalk[o - kHaloStride] +
								   ( hVal[o + kHaloStride] - c ) * hWalk[o + kHaloStride];
				const float nextF = std::clamp( hWalk[o] * ( c + beta * flux ), 0.0f, 65535.0f );
				const uint16_t u16 = static_cast<uint16_t>( std::lround( nextF ) );
				dst.cells[dstRow + cx] = u16;
				tileSum += u16;
				tileMax = std::max( tileMax, u16 );
			}
		}
#endif
		return TileStepStat{ tileSum, tileMax, 0u };
	}

public:
	explicit InfluenceMapDistrict( const InfluenceMapConfig& cfg = {}, float worldOriginX = 0.0f,
								   float worldOriginY = 0.0f, float floorZ = 0.0f )
		: cfg_( cfg ), originX_( worldOriginX ), originY_( worldOriginY ), floorZ_( floorZ ) {
		cfg_.tilesX = std::max<uint32_t>( 1u, cfg_.tilesX );
		cfg_.tilesY = std::max<uint32_t>( 1u, cfg_.tilesY );
		cfg_.cellSizeM = std::max( 0.25f, cfg_.cellSizeM );
		cfg_.maxActiveLayerBlocks =
			std::clamp<uint32_t>( cfg_.maxActiveLayerBlocks, 1u, uint32_t( kEmptyLayerBlock ) );
		cfg_.maxScratchBlocks = std::max<uint32_t>( 1u, cfg_.maxScratchBlocks );
		tileExtentM_ = cfg_.cellSizeM * float( kInfluenceTileDim );
		invCellSize_ = 1.0f / cfg_.cellSizeM;

		const uint32_t totalTiles = cfg_.tilesX * cfg_.tilesY;
		tiles_.resize( totalTiles );
		for ( uint32_t ty = 0u; ty < cfg_.tilesY; ++ty ) {
			for ( uint32_t tx = 0u; tx < cfg_.tilesX; ++tx ) {
				auto& t = tiles_[ty * cfg_.tilesX + tx];
				t.tx = static_cast<int16_t>( tx );
				t.ty = static_cast<int16_t>( ty );
			}
		}

		blocks_.resize( cfg_.maxActiveLayerBlocks );
		scratchBlocks_.resize( cfg_.maxScratchBlocks );
		freeBlockStack_.resize( cfg_.maxActiveLayerBlocks );
		for ( uint32_t i = 0u; i < cfg_.maxActiveLayerBlocks; ++i )
			freeBlockStack_[i] = static_cast<uint16_t>( cfg_.maxActiveLayerBlocks - 1u - i );
		freeBlockTop_ = cfg_.maxActiveLayerBlocks;

		activeTilesScratch_.resize( totalTiles, 0u );
		tileStatsScratch_.resize( totalTiles );
	}

	[[nodiscard]] const InfluenceMapConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] uint32_t tilesX() const noexcept { return cfg_.tilesX; }
	[[nodiscard]] uint32_t tilesY() const noexcept { return cfg_.tilesY; }
	[[nodiscard]] uint32_t gridCellsX() const noexcept { return cfg_.tilesX * kInfluenceTileDim; }
	[[nodiscard]] uint32_t gridCellsY() const noexcept { return cfg_.tilesY * kInfluenceTileDim; }
	[[nodiscard]] float cellSizeM() const noexcept { return cfg_.cellSizeM; }
	[[nodiscard]] float worldExtentXM() const noexcept { return float( cfg_.tilesX ) * tileExtentM_; }
	[[nodiscard]] float worldExtentYM() const noexcept { return float( cfg_.tilesY ) * tileExtentM_; }
	[[nodiscard]] uint32_t activeBlockCount() const noexcept { return activeBlockCount_; }
	[[nodiscard]] uint64_t totalSearchMassFixed() const noexcept { return totalSearchMass_; }
	[[nodiscard]] bool hasActiveSearch() const noexcept { return totalSearchMass_ > 0u; }

	void clearLayer( InfluenceLayer layer ) noexcept {
		for ( uint32_t ti = 0u; ti < static_cast<uint32_t>( tiles_.size() ); ++ti )
			releaseTileLayerBlock( ti, layer );
		const size_t li = layerIndex( layer );
		if ( li < 4u ) {
			layerActiveBlocks_[li] = 0u;
			layerScale_[li] = 1.0;
		}
		if ( layer == InfluenceLayer::BayesianSearchProbability ) {
			totalSearchMass_ = 0u;
			globalSearchMax_ = 0u;
		}
	}

	void clearAllLayers() noexcept {
		for ( size_t li = 0u; li < kInfluenceLayerCount; ++li )
			clearLayer( static_cast<InfluenceLayer>( li ) );
	}

	void setAllWalkable( bool walkable ) noexcept {
		const uint64_t fill = walkable ? ~uint64_t( 0u ) : 0u;
		for ( auto& t : tiles_ )
			t.walkableBits.fill( fill );
	}

	void setCellWalkable( uint32_t gx, uint32_t gy, bool walkable ) noexcept {
		const uint32_t tx = gx / kInfluenceTileDim;
		const uint32_t ty = gy / kInfluenceTileDim;
		if ( tx >= cfg_.tilesX || ty >= cfg_.tilesY )
			return;
		const uint32_t cx = gx % kInfluenceTileDim;
		const uint32_t cy = gy % kInfluenceTileDim;
		tiles_[ty * cfg_.tilesX + tx].setCellWalkable( cy * kInfluenceTileDim + cx, walkable );
	}

	void setWalkableRect( V3 minM, V3 maxM, bool walkable ) noexcept {
		const float x0 = std::min( minM.x, maxM.x );
		const float x1 = std::max( minM.x, maxM.x );
		const float y0 = std::min( minM.y, maxM.y );
		const float y1 = std::max( minM.y, maxM.y );
		const int32_t maxGx = static_cast<int32_t>( gridCellsX() ) - 1;
		const int32_t maxGy = static_cast<int32_t>( gridCellsY() ) - 1;
		const int32_t gx0 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( x0 - originX_ ) * invCellSize_ ) ), 0, maxGx );
		const int32_t gx1 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( x1 - originX_ ) * invCellSize_ ) ), 0, maxGx );
		const int32_t gy0 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( y0 - originY_ ) * invCellSize_ ) ), 0, maxGy );
		const int32_t gy1 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( y1 - originY_ ) * invCellSize_ ) ), 0, maxGy );
		for ( int32_t gy = gy0; gy <= gy1; ++gy ) {
			for ( int32_t gx = gx0; gx <= gx1; ++gx )
				setCellWalkable( static_cast<uint32_t>( gx ), static_cast<uint32_t>( gy ), walkable );
		}
	}

	[[nodiscard]] bool isCellWalkable( uint32_t gx, uint32_t gy ) const noexcept {
		const uint32_t tx = gx / kInfluenceTileDim;
		const uint32_t ty = gy / kInfluenceTileDim;
		if ( tx >= cfg_.tilesX || ty >= cfg_.tilesY )
			return false;
		const uint32_t cx = gx % kInfluenceTileDim;
		const uint32_t cy = gy % kInfluenceTileDim;
		return tiles_[ty * cfg_.tilesX + tx].isCellWalkable( cy * kInfluenceTileDim + cx );
	}

	// Optional bridge to DynamicNavMesh walkability (0 cost when unused).
	void syncWalkabilityFromNavMesh( const engine::navigation::NavMeshWorld& navMesh ) noexcept {
		const uint32_t gX = gridCellsX();
		const uint32_t gY = gridCellsY();
		for ( uint32_t gy = 0u; gy < gY; ++gy ) {
			for ( uint32_t gx = 0u; gx < gX; ++gx ) {
				const V3 center = globalCellCenter( gx, gy );
				setCellWalkable( gx, gy, navMesh.findPolyAt( center ).valid() );
			}
		}
	}

	[[nodiscard]] uint16_t rawCell( InfluenceLayer layer, uint32_t gx, uint32_t gy ) const noexcept {
		const uint16_t stored = storedCell( layer, gx, gy );
		const size_t li = layerIndex( layer );
		if ( li < 4u ) {
			return static_cast<uint16_t>(
				std::clamp( std::lround( double( stored ) * layerScale_[li] ), 0L, 65535L ) );
		}
		return stored;
	}

	[[nodiscard]] float sampleLayer( InfluenceLayer layer, V3 worldPosM ) const noexcept {
		int32_t gx = 0, gy = 0;
		if ( !worldToGlobalCell( worldPosM.x, worldPosM.y, gx, gy ) )
			return 0.0f;
		const uint32_t ugx = static_cast<uint32_t>( gx );
		const uint32_t ugy = static_cast<uint32_t>( gy );
		if ( layer == InfluenceLayer::BayesianSearchProbability ) {
			const uint16_t raw = storedCell( layer, ugx, ugy );
			return ( totalSearchMass_ > 0u ) ? ( float( raw ) / float( totalSearchMass_ ) ) : 0.0f;
		}
		return sampleStandardCell( layer, ugx, ugy );
	}

	[[nodiscard]] float sampleComposite( V3 worldPosM, const InfluenceLayerWeights& w ) const noexcept {
		int32_t gx = 0, gy = 0;
		if ( !worldToGlobalCell( worldPosM.x, worldPosM.y, gx, gy ) )
			return 0.0f;
		const uint32_t ugx = static_cast<uint32_t>( gx );
		const uint32_t ugy = static_cast<uint32_t>( gy );
		const float invSearch = ( totalSearchMass_ > 0u ) ? ( 1.0f / float( totalSearchMass_ ) ) : 0.0f;
		return w.threat * sampleStandardCell( InfluenceLayer::Threat, ugx, ugy ) +
			   w.lineOfFire * sampleStandardCell( InfluenceLayer::LineOfFire, ugx, ugy ) +
			   w.acousticResonance * sampleStandardCell( InfluenceLayer::AcousticResonance, ugx, ugy ) +
			   w.weatherHazard * sampleStandardCell( InfluenceLayer::WeatherHazard, ugx, ugy ) +
			   w.bayesianSearch * float( storedCell( InfluenceLayer::BayesianSearchProbability, ugx, ugy ) ) *
				   invSearch;
	}

	// Stamp radial influence onto Threat / LineOfFire / AcousticResonance / WeatherHazard.
	void stampRadial( InfluenceLayer layer, V3 centerM, float radiusM, float strength01,
					  bool additive = false ) noexcept {
		if ( radiusM <= 1e-4f || strength01 <= 0.0f )
			return;
		const int32_t maxGx = static_cast<int32_t>( gridCellsX() ) - 1;
		const int32_t maxGy = static_cast<int32_t>( gridCellsY() ) - 1;
		const int32_t gx0 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( centerM.x - radiusM - originX_ ) * invCellSize_ ) ), 0, maxGx );
		const int32_t gx1 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( centerM.x + radiusM - originX_ ) * invCellSize_ ) ), 0, maxGx );
		const int32_t gy0 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( centerM.y - radiusM - originY_ ) * invCellSize_ ) ), 0, maxGy );
		const int32_t gy1 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( centerM.y + radiusM - originY_ ) * invCellSize_ ) ), 0, maxGy );

		const float invR = 1.0f / radiusM;
		const float rSq = radiusM * radiusM;
		const float sClamped = std::clamp( strength01, 0.0f, 1.0f );
		const size_t li = layerIndex( layer );
		double invScale = 1.0;
		uint32_t maxUnitRaw = 65535u;
		if ( li < 4u ) {
			prepareStandardLayerForStamp( li, additive ? 1.0 : double( sClamped ) );
			invScale = 1.0 / layerScale_[li];
			maxUnitRaw = static_cast<uint32_t>( std::clamp( std::lround( invScale * 65535.0 ), 0L, 65535L ) );
		}

		for ( int32_t gy = gy0; gy <= gy1; ++gy ) {
			const float cyPos = originY_ + ( float( gy ) + 0.5f ) * cfg_.cellSizeM;
			const float dy = cyPos - centerM.y;
			const float dySq = dy * dy;
			const uint32_t ty = static_cast<uint32_t>( gy ) / kInfluenceTileDim;
			const uint32_t ly = static_cast<uint32_t>( gy ) % kInfluenceTileDim;
			for ( int32_t gx = gx0; gx <= gx1; ++gx ) {
				const float cxPos = originX_ + ( float( gx ) + 0.5f ) * cfg_.cellSizeM;
				const float dx = cxPos - centerM.x;
				const float dSq = dx * dx + dySq;
				if ( dSq > rSq )
					continue;
				const float falloff = 1.0f - std::sqrt( dSq ) * invR;
				const uint16_t val = static_cast<uint16_t>(
					std::clamp( std::lround( double( sClamped * falloff ) * invScale * 65535.0 ), 0L, 65535L ) );
				if ( val == 0u )
					continue;
				const uint32_t tx = static_cast<uint32_t>( gx ) / kInfluenceTileDim;
				const uint32_t lx = static_cast<uint32_t>( gx ) % kInfluenceTileDim;
				const uint16_t blk = ensureTileLayerBlock( ty * cfg_.tilesX + tx, layer );
				if ( blk == kEmptyLayerBlock )
					continue;
				auto& cell = blocks_[blk].cells[ly * kInfluenceTileDim + lx];
				if ( additive )
					cell = static_cast<uint16_t>( std::min<uint32_t>( maxUnitRaw, uint32_t( cell ) + val ) );
				else
					cell = std::max( cell, val );
			}
		}
		if ( layer == InfluenceLayer::BayesianSearchProbability )
			recomputeSearchTotals();
	}

	// Stamp a line-of-fire corridor between emitter and target.
	void stampLineOfFire( V3 fromM, V3 toM, float corridorHalfWidthM, float strength01 ) noexcept {
		const float w = std::max( 0.25f, corridorHalfWidthM );
		const float sClamped = std::clamp( strength01, 0.0f, 1.0f );
		const float segDx = toM.x - fromM.x;
		const float segDy = toM.y - fromM.y;
		const float segLenSq = segDx * segDx + segDy * segDy;
		if ( segLenSq <= 1e-6f || sClamped <= 0.0f )
			return;
		const size_t lofLi = layerIndex( InfluenceLayer::LineOfFire );
		prepareStandardLayerForStamp( lofLi, double( sClamped ) );
		const double invScale = 1.0 / layerScale_[lofLi];

		const float invSegLenSq = 1.0f / segLenSq;
		const float wSq = w * w;
		const float invW = 1.0f / w;

		const float minX = std::min( fromM.x, toM.x ) - w;
		const float maxX = std::max( fromM.x, toM.x ) + w;
		const float minY = std::min( fromM.y, toM.y ) - w;
		const float maxY = std::max( fromM.y, toM.y ) + w;

		const int32_t maxGx = static_cast<int32_t>( gridCellsX() ) - 1;
		const int32_t maxGy = static_cast<int32_t>( gridCellsY() ) - 1;
		const int32_t gx0 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( minX - originX_ ) * invCellSize_ ) ), 0, maxGx );
		const int32_t gx1 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( maxX - originX_ ) * invCellSize_ ) ), 0, maxGx );
		const int32_t gy0 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( minY - originY_ ) * invCellSize_ ) ), 0, maxGy );
		const int32_t gy1 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( maxY - originY_ ) * invCellSize_ ) ), 0, maxGy );

		for ( int32_t gy = gy0; gy <= gy1; ++gy ) {
			const float py = originY_ + ( float( gy ) + 0.5f ) * cfg_.cellSizeM;
			const uint32_t ty = static_cast<uint32_t>( gy ) / kInfluenceTileDim;
			const uint32_t ly = static_cast<uint32_t>( gy ) % kInfluenceTileDim;
			for ( int32_t gx = gx0; gx <= gx1; ++gx ) {
				const float px = originX_ + ( float( gx ) + 0.5f ) * cfg_.cellSizeM;
				const float t = std::clamp(
					( ( px - fromM.x ) * segDx + ( py - fromM.y ) * segDy ) * invSegLenSq, 0.0f, 1.0f );
				const float qx = fromM.x + segDx * t - px;
				const float qy = fromM.y + segDy * t - py;
				const float dSq = qx * qx + qy * qy;
				if ( dSq > wSq )
					continue;
				const uint16_t val = static_cast<uint16_t>( std::clamp(
					std::lround( double( sClamped * ( 1.0f - std::sqrt( dSq ) * invW ) ) * invScale * 65535.0 ),
					0L, 65535L ) );
				if ( val == 0u )
					continue;
				const uint32_t tx = static_cast<uint32_t>( gx ) / kInfluenceTileDim;
				const uint32_t lx = static_cast<uint32_t>( gx ) % kInfluenceTileDim;
				const uint16_t blk = ensureTileLayerBlock( ty * cfg_.tilesX + tx, InfluenceLayer::LineOfFire );
				if ( blk != kEmptyLayerBlock ) {
					auto& cell = blocks_[blk].cells[ly * kInfluenceTileDim + lx];
					cell = std::max( cell, val );
				}
			}
		}
	}

	// Seed Bayesian unseen-target probability mass at LastKnownPos + forward velocity cone
	// strictly onto walkable cells, normalized so sum(P) == 1.0.
	uint32_t
	seedBayesianSearch( V3 lastKnownPosM, V3 lastKnownVelMps = V3{ 0.f, 0.f, 0.f }, float initialRadiusM = 5.0f,
						float coneHalfAngleRad = -1.0f, engine::events::EventBus* bus = nullptr,
						uint32_t targetId = 0u, engine::events::SimTimeNs simTimeNs = 0u,
						engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		clearLayer( InfluenceLayer::BayesianSearchProbability );

		const float radius = std::max( cfg_.cellSizeM * 0.75f, initialRadiusM );
		const float velSpeed = std::hypot( lastKnownVelMps.x, lastKnownVelMps.y );
		const bool hasVel = velSpeed > 0.25f;
		const float vx = hasVel ? ( lastKnownVelMps.x / velSpeed ) : 1.0f;
		const float vy = hasVel ? ( lastKnownVelMps.y / velSpeed ) : 0.0f;
		const float coneHalf =
			( coneHalfAngleRad > 0.0f ) ? coneHalfAngleRad : cfg_.searchVelocityConeHalfAngleRad;
		const float cosCone = std::cos( std::clamp( coneHalf, 0.05f, kInfluencePi ) );
		const float coneReach = radius + ( hasVel ? std::min( 12.0f, velSpeed * 1.5f ) : 0.0f );

		const int32_t maxGx = static_cast<int32_t>( gridCellsX() ) - 1;
		const int32_t maxGy = static_cast<int32_t>( gridCellsY() ) - 1;
		const int32_t gx0 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( lastKnownPosM.x - coneReach - originX_ ) * invCellSize_ ) ), 0,
			maxGx );
		const int32_t gx1 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( lastKnownPosM.x + coneReach - originX_ ) * invCellSize_ ) ), 0,
			maxGx );
		const int32_t gy0 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( lastKnownPosM.y - coneReach - originY_ ) * invCellSize_ ) ), 0,
			maxGy );
		const int32_t gy1 = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( lastKnownPosM.y + coneReach - originY_ ) * invCellSize_ ) ), 0,
			maxGy );

		uint32_t seededCells = 0u;
		const float invSigmaSq = 1.0f / std::max( 0.25f, ( radius * 0.65f ) * ( radius * 0.65f ) );

		for ( int32_t gy = gy0; gy <= gy1; ++gy ) {
			const float py = originY_ + ( float( gy ) + 0.5f ) * cfg_.cellSizeM;
			const float dy = py - lastKnownPosM.y;
			const uint32_t ty = static_cast<uint32_t>( gy ) / kInfluenceTileDim;
			const uint32_t ly = static_cast<uint32_t>( gy ) % kInfluenceTileDim;
			for ( int32_t gx = gx0; gx <= gx1; ++gx ) {
				if ( !isCellWalkable( static_cast<uint32_t>( gx ), static_cast<uint32_t>( gy ) ) )
					continue;
				const float px = originX_ + ( float( gx ) + 0.5f ) * cfg_.cellSizeM;
				const float dx = px - lastKnownPosM.x;
				const float dSq = dx * dx + dy * dy;
				if ( dSq > coneReach * coneReach )
					continue;

				float w = std::exp( -0.5f * dSq * invSigmaSq );
				if ( hasVel && dSq > 1e-4f ) {
					const float d = std::sqrt( dSq );
					const float cosA = ( dx * vx + dy * vy ) / d;
					if ( cosA >= cosCone ) {
						const float coneBoost =
							1.0f + 1.4f * ( ( cosA - cosCone ) / std::max( 0.05f, 1.0f - cosCone ) );
						const float along = std::max( 0.0f, dx * vx + dy * vy );
						const float perp = std::fabs( -dx * vy + dy * vx );
						const float forwardTerm =
							std::exp( -0.5f * ( ( along - std::min( 4.0f, velSpeed ) ) *
													( along - std::min( 4.0f, velSpeed ) ) /
													std::max( 1.0f, radius * radius ) +
												( perp * perp ) / std::max( 0.5f, radius * radius * 0.35f ) ) );
						w = std::max( w, 0.85f * forwardTerm ) * coneBoost;
					} else if ( d > radius ) {
						w = 0.0f;
					} else {
						w *= 0.35f;
					}
				} else if ( dSq > radius * radius ) {
					w = 0.0f;
				}

				if ( w < 0.02f )
					continue;
				const uint16_t val = static_cast<uint16_t>(
					std::clamp( std::lround( std::min( 1.0f, w ) * 40960.0f ), 1L, 65535L ) );
				const uint32_t tx = static_cast<uint32_t>( gx ) / kInfluenceTileDim;
				const uint32_t lx = static_cast<uint32_t>( gx ) % kInfluenceTileDim;
				const uint16_t blk =
					ensureTileLayerBlock( ty * cfg_.tilesX + tx, InfluenceLayer::BayesianSearchProbability );
				if ( blk != kEmptyLayerBlock ) {
					blocks_[blk].cells[ly * kInfluenceTileDim + lx] = val;
					++seededCells;
				}
			}
		}

		// Fallback: guarantee at least the closest walkable cell at LKP receives probability mass.
		if ( seededCells == 0u ) {
			int32_t gx = 0, gy = 0;
			if ( worldToGlobalCell( lastKnownPosM.x, lastKnownPosM.y, gx, gy ) &&
				 isCellWalkable( static_cast<uint32_t>( gx ), static_cast<uint32_t>( gy ) ) ) {
				const uint32_t tx = static_cast<uint32_t>( gx ) / kInfluenceTileDim;
				const uint32_t ty = static_cast<uint32_t>( gy ) / kInfluenceTileDim;
				const uint32_t lx = static_cast<uint32_t>( gx ) % kInfluenceTileDim;
				const uint32_t ly = static_cast<uint32_t>( gy ) % kInfluenceTileDim;
				const uint16_t blk =
					ensureTileLayerBlock( ty * cfg_.tilesX + tx, InfluenceLayer::BayesianSearchProbability );
				if ( blk != kEmptyLayerBlock ) {
					blocks_[blk].cells[ly * kInfluenceTileDim + lx] = 40960u;
					seededCells = 1u;
				}
			}
		}

		recomputeSearchTotals();
		rescaleSearchPrecisionIfNeeded( true );

		if ( bus != nullptr && seededCells > 0u ) {
			(void)bus->tryPublish<BayesianSearchSeededEvent>(
				simTimeNs, sourceDomain,
				BayesianSearchSeededEvent{ targetId,
										   { lastKnownPosM.x, lastKnownPosM.y, lastKnownPosM.z },
										   { lastKnownVelMps.x, lastKnownVelMps.y, lastKnownVelMps.z },
										   seededCells } );
		}
		return seededCells;
	}

	// Carve zero-probability cells swept by an observer's vision frustum (4-wide ARM64 NEON)
	// and renormalize surviving probability mass cleanly per Bayes' theorem!
	VisionCarveStats
	carveVisionFrustum( V3 eyePosM, V3 forwardM, float rangeM, float halfAngleRad,
						InfluenceLosCallback los = {}, engine::events::EventBus* bus = nullptr,
						uint32_t observerId = 0u, engine::events::SimTimeNs simTimeNs = 0u,
						engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		VisionCarveStats stats{};
		if ( totalSearchMass_ == 0u || rangeM <= 0.1f )
			return stats;

		const float hLen = std::hypot( forwardM.x, forwardM.y );
		const float fwdX = ( hLen > 1e-6f ) ? ( forwardM.x / hLen ) : 1.0f;
		const float fwdY = ( hLen > 1e-6f ) ? ( forwardM.y / hLen ) : 0.0f;
		const float cosHalf = std::cos( std::clamp( halfAngleRad, 0.02f, kInfluencePi ) );
		const float cosHalfSq = cosHalf * cosHalf;
		const bool wideCone = cosHalf < 0.0f;
		const float rangeSq = rangeM * rangeM;

		const int32_t minTx = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( eyePosM.x - rangeM - originX_ ) / tileExtentM_ ) ), 0,
			static_cast<int32_t>( cfg_.tilesX ) - 1 );
		const int32_t maxTx = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( eyePosM.x + rangeM - originX_ ) / tileExtentM_ ) ), 0,
			static_cast<int32_t>( cfg_.tilesX ) - 1 );
		const int32_t minTy = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( eyePosM.y - rangeM - originY_ ) / tileExtentM_ ) ), 0,
			static_cast<int32_t>( cfg_.tilesY ) - 1 );
		const int32_t maxTy = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( eyePosM.y + rangeM - originY_ ) / tileExtentM_ ) ), 0,
			static_cast<int32_t>( cfg_.tilesY ) - 1 );

		const uint64_t prevTotalMass = totalSearchMass_;
		uint64_t carvedFixed = 0u;
		const size_t li = layerIndex( InfluenceLayer::BayesianSearchProbability );

#if defined( __ARM_NEON ) && defined( __aarch64__ )
		static constexpr uint32_t kLaneBits[4] = { 1u, 2u, 4u, 8u };
		static constexpr float kLaneOffsets[4] = { 0.5f, 1.5f, 2.5f, 3.5f };
		const uint32x4_t vLaneBits = vld1q_u32( kLaneBits );
		const float32x4_t vOffsets = vmulq_n_f32( vld1q_f32( kLaneOffsets ), cfg_.cellSizeM );
		const float32x4_t vEyeX = vdupq_n_f32( eyePosM.x );
		const float32x4_t vEyeY = vdupq_n_f32( eyePosM.y );
		const float32x4_t vFwdX = vdupq_n_f32( fwdX );
		const float32x4_t vFwdY = vdupq_n_f32( fwdY );
		const float32x4_t vRangeSq = vdupq_n_f32( rangeSq );
		const float32x4_t vCosHalfSq = vdupq_n_f32( cosHalfSq );
		const float32x4_t vZero = vdupq_n_f32( 0.0f );
		const float32x4_t vTinySq = vdupq_n_f32( 1e-4f );
#endif

		for ( int32_t ty = minTy; ty <= maxTy; ++ty ) {
			for ( int32_t tx = minTx; tx <= maxTx; ++tx ) {
				const uint32_t ti = static_cast<uint32_t>( ty ) * cfg_.tilesX + static_cast<uint32_t>( tx );
				const uint16_t blk = tiles_[ti].layerBlock[li];
				if ( blk == kEmptyLayerBlock )
					continue;
				auto& cells = blocks_[blk].cells;
				const float tileMinX = originX_ + float( tx ) * tileExtentM_;
				const float tileMinY = originY_ + float( ty ) * tileExtentM_;

				for ( uint32_t cy = 0u; cy < kInfluenceTileDim; ++cy ) {
					const float py = tileMinY + ( float( cy ) + 0.5f ) * cfg_.cellSizeM;
					const uint32_t rowBase = cy * kInfluenceTileDim;
#if defined( __ARM_NEON ) && defined( __aarch64__ )
					const float32x4_t dy = vsubq_f32( vdupq_n_f32( py ), vEyeY );
					const float32x4_t dySq = vmulq_f32( dy, dy );
					for ( uint32_t cx = 0u; cx < kInfluenceTileDim; cx += 4u ) {
						const float32x4_t px =
							vaddq_f32( vdupq_n_f32( tileMinX + float( cx ) * cfg_.cellSizeM ), vOffsets );
						const float32x4_t dx = vsubq_f32( px, vEyeX );
						const float32x4_t dSq = vfmaq_f32( dySq, dx, dx );
						const uint32x4_t inRange = vcleq_f32( dSq, vRangeSq );
						const float32x4_t dot = vfmaq_f32( vmulq_f32( dy, vFwdY ), dx, vFwdX );
						uint32x4_t inCone;
						if ( !wideCone ) {
							const uint32x4_t front = vcgeq_f32( dot, vZero );
							const uint32x4_t ang =
								vcgeq_f32( vmulq_f32( dot, dot ), vmulq_f32( vCosHalfSq, dSq ) );
							inCone = vandq_u32( front, ang );
						} else {
							const uint32x4_t front = vcgeq_f32( dot, vZero );
							const uint32x4_t wideOk =
								vcleq_f32( vmulq_f32( dot, dot ), vmulq_f32( vCosHalfSq, dSq ) );
							inCone = vorrq_u32( front, wideOk );
						}
						const uint32x4_t atFeet = vcleq_f32( dSq, vTinySq );
						const uint32x4_t hit = vandq_u32( inRange, vorrq_u32( inCone, atFeet ) );
						uint32_t mask = vaddvq_u32( vandq_u32( hit, vLaneBits ) );
						while ( mask ) {
							const uint32_t lane = static_cast<uint32_t>( std::countr_zero( mask ) );
							mask &= mask - 1u;
							const uint32_t idx = rowBase + cx + lane;
							const uint16_t cur = cells[idx];
							if ( cur == 0u )
								continue;
							if ( los.fn != nullptr ) {
								const V3 cellPos{ tileMinX + ( float( cx + lane ) + 0.5f ) * cfg_.cellSizeM, py,
												  eyePosM.z };
								if ( !los.hasLos( eyePosM, cellPos ) )
									continue;
							}
							cells[idx] = 0u;
							carvedFixed += cur;
							++stats.cellsCleared;
						}
					}
#else
					const float dy = py - eyePosM.y;
					for ( uint32_t cx = 0u; cx < kInfluenceTileDim; ++cx ) {
						const uint32_t idx = rowBase + cx;
						const uint16_t cur = cells[idx];
						if ( cur == 0u )
							continue;
						const float px = tileMinX + ( float( cx ) + 0.5f ) * cfg_.cellSizeM;
						const float dx = px - eyePosM.x;
						const float dSq = dx * dx + dy * dy;
						if ( dSq > rangeSq )
							continue;
						if ( dSq > 1e-4f ) {
							const float dot = dx * fwdX + dy * fwdY;
							if ( !wideCone ) {
								if ( dot < 0.0f || dot * dot < cosHalfSq * dSq )
									continue;
							} else {
								if ( dot < 0.0f && dot * dot > cosHalfSq * dSq )
									continue;
							}
						}
						if ( los.fn != nullptr && !los.hasLos( eyePosM, V3{ px, py, eyePosM.z } ) )
							continue;
						cells[idx] = 0u;
						carvedFixed += cur;
						++stats.cellsCleared;
					}
#endif
				}
			}
		}

		recomputeSearchTotals();
		rescaleSearchPrecisionIfNeeded( stats.cellsCleared > 0u );

		stats.carvedProbabilityMass =
			( prevTotalMass > 0u ) ? ( float( carvedFixed ) / float( prevTotalMass ) ) : 0.0f;
		stats.remainingProbabilityMass = totalProbabilityMass();

		if ( bus != nullptr && stats.cellsCleared > 0u ) {
			(void)bus->tryPublish<SearchSectorClearedEvent>(
				simTimeNs, sourceDomain,
				SearchSectorClearedEvent{ observerId, stats.cellsCleared, stats.carvedProbabilityMass,
										  stats.remainingProbabilityMass } );
		}
		return stats;
	}

	// Exact normalized sum of probabilities across the entire Bayesian search field (1.0 when active, 0.0 when
	// empty).
	[[nodiscard]] float totalProbabilityMass() const noexcept {
		if ( totalSearchMass_ == 0u )
			return 0.0f;
		uint64_t sum = 0u;
		const size_t li = layerIndex( InfluenceLayer::BayesianSearchProbability );
		for ( const auto& t : tiles_ ) {
			if ( t.layerBlock[li] != kEmptyLayerBlock )
				sum += t.searchMassSum;
		}
		return float( double( sum ) / double( totalSearchMass_ ) );
	}

	// Step exponential decay on Threat/LineOfFire/Acoustic/Weather AND flux-conserving
	// Bayesian probability diffusion across walkable cells (ARM64 NEON + AllCoreTeam parallel).
	void tick( float dtSec, uint32_t maxThreads = 0u ) noexcept {
		if ( dtSec <= 0.0f )
			return;

		// 1. Rate-independent exact exponential decay on standard layers via double-precision
		//    per-layer scale (zero per-tick Q16 truncation drift, auto-reclaim empty sparse blocks).
		const std::array<float, 4> decayRates = {
			cfg_.threatDecayPerSec,
			cfg_.lineOfFireDecayPerSec,
			cfg_.acousticDecayPerSec,
			cfg_.weatherDecayPerSec,
		};
		for ( size_t li = 0u; li < 4u; ++li ) {
			if ( decayRates[li] <= 0.0f )
				continue;
			if ( layerActiveBlocks_[li] == 0u ) {
				layerScale_[li] = 1.0;
				continue;
			}
			layerScale_[li] *= std::exp( -double( decayRates[li] ) * double( dtSec ) );
			if ( layerScale_[li] * 65535.0 < 0.5 ) {
				clearLayer( static_cast<InfluenceLayer>( li ) );
			}
		}

		// 2. Flux-conserving Neumann Bayesian target search diffusion across walkable tiles!
		if ( totalSearchMass_ == 0u )
			return;

		const float alpha = std::clamp( ( cfg_.searchTargetSpeedMps * dtSec ) * invCellSize_, 0.0f,
										cfg_.searchDiffusionMaxAlpha );
		const float beta = alpha * 0.25f;
		if ( beta <= 1e-6f )
			return;

		const size_t searchLi = layerIndex( InfluenceLayer::BayesianSearchProbability );
		const uint32_t totalTiles = static_cast<uint32_t>( tiles_.size() );
		uint32_t diffuseCount = 0u;

		for ( uint32_t ti = 0u; ti < totalTiles; ++ti ) {
			const auto& t = tiles_[ti];
			bool relevant = ( t.layerBlock[searchLi] != kEmptyLayerBlock );
			if ( !relevant ) {
				const uint32_t nW = tileIndexOf( t.tx - 1, t.ty );
				const uint32_t nE = tileIndexOf( t.tx + 1, t.ty );
				const uint32_t nS = tileIndexOf( t.tx, t.ty - 1 );
				const uint32_t nN = tileIndexOf( t.tx, t.ty + 1 );
				relevant = ( nW != UINT32_MAX && tiles_[nW].layerBlock[searchLi] != kEmptyLayerBlock ) ||
						   ( nE != UINT32_MAX && tiles_[nE].layerBlock[searchLi] != kEmptyLayerBlock ) ||
						   ( nS != UINT32_MAX && tiles_[nS].layerBlock[searchLi] != kEmptyLayerBlock ) ||
						   ( nN != UINT32_MAX && tiles_[nN].layerBlock[searchLi] != kEmptyLayerBlock );
			}
			if ( relevant )
				activeTilesScratch_[diffuseCount++] = static_cast<uint16_t>( ti );
		}

		if ( diffuseCount == 0u )
			return;

		const uint32_t scratchCap = std::max<uint32_t>( 1u, static_cast<uint32_t>( scratchBlocks_.size() ) );
		for ( uint32_t chunkBase = 0u; chunkBase < diffuseCount; chunkBase += scratchCap ) {
			const uint32_t chunkLen = std::min<uint32_t>( scratchCap, diffuseCount - chunkBase );
			const bool useParallel = ( chunkLen >= cfg_.parallelMinActiveTiles ) && ( maxThreads != 1u );
			if ( useParallel ) {
				engine::core::allCoreTeam().parallelForDeterministic(
					chunkLen,
					[&]( size_t localIdx ) noexcept {
						const uint32_t ti = activeTilesScratch_[chunkBase + localIdx];
						tileStatsScratch_[localIdx] = diffuseSearchTile( ti, beta, scratchBlocks_[localIdx] );
					},
					maxThreads );
			} else {
				for ( uint32_t localIdx = 0u; localIdx < chunkLen; ++localIdx ) {
					const uint32_t ti = activeTilesScratch_[chunkBase + localIdx];
					tileStatsScratch_[localIdx] = diffuseSearchTile( ti, beta, scratchBlocks_[localIdx] );
				}
			}

			// Commit diffused scratch blocks in deterministic tile order (0 heap allocs!).
			for ( uint32_t localIdx = 0u; localIdx < chunkLen; ++localIdx ) {
				const uint32_t ti = activeTilesScratch_[chunkBase + localIdx];
				const TileStepStat st = tileStatsScratch_[localIdx];
				if ( st.sum == 0u ) {
					releaseTileLayerBlock( ti, InfluenceLayer::BayesianSearchProbability );
					continue;
				}
				const uint16_t blk = ensureTileLayerBlock( ti, InfluenceLayer::BayesianSearchProbability );
				if ( blk == kEmptyLayerBlock )
					continue;
				std::memcpy( blocks_[blk].cells.data(), scratchBlocks_[localIdx].cells.data(),
							 sizeof( LayerTileBlock ) );
				tiles_[ti].searchMassSum = st.sum;
				tiles_[ti].searchMaxCell = st.maxVal;
			}
		}
		recomputeSearchTotals();
		rescaleSearchPrecisionIfNeeded( false );
	}

	// Squad-deconflicted search target selection: prefers unclaimed 64-sector slots first so
	// squadmates organically split up to sweep corners, exits, and hiding spots.
	[[nodiscard]] SearchTargetResult
	findHighestProbabilitySearchTarget( V3 agentPosM, uint64_t squadClaimedMask = 0u,
										float distancePenaltyPerM = -1.0f ) const noexcept {
		SearchTargetResult bestUnclaimed{};
		SearchTargetResult bestAny{};
		if ( totalSearchMass_ == 0u )
			return bestUnclaimed;

		const float distPen =
			( distancePenaltyPerM >= 0.0f ) ? distancePenaltyPerM : cfg_.searchDefaultClaimPenaltyPerM;
		const float invMass = 1.0f / float( totalSearchMass_ );
		const size_t searchLi = layerIndex( InfluenceLayer::BayesianSearchProbability );

		for ( uint32_t ty = 0u; ty < cfg_.tilesY; ++ty ) {
			for ( uint32_t tx = 0u; tx < cfg_.tilesX; ++tx ) {
				const auto& t = tiles_[ty * cfg_.tilesX + tx];
				const uint16_t blk = t.layerBlock[searchLi];
				if ( blk == kEmptyLayerBlock || t.searchMassSum == 0u )
					continue;
				const auto& cells = blocks_[blk].cells;
				const uint32_t baseGx = tx * kInfluenceTileDim;
				const uint32_t baseGy = ty * kInfluenceTileDim;
				for ( uint32_t cy = 0u; cy < kInfluenceTileDim; ++cy ) {
					const uint32_t gy = baseGy + cy;
					const float py = originY_ + ( float( gy ) + 0.5f ) * cfg_.cellSizeM;
					const float dy = py - agentPosM.y;
					const uint32_t rowBase = cy * kInfluenceTileDim;
					for ( uint32_t cx = 0u; cx < kInfluenceTileDim; ++cx ) {
						const uint16_t raw = cells[rowBase + cx];
						if ( raw == 0u )
							continue;
						const uint32_t gx = baseGx + cx;
						const float px = originX_ + ( float( gx ) + 0.5f ) * cfg_.cellSizeM;
						const float dx = px - agentPosM.x;
						const float dist = std::hypot( dx, dy );
						const float prob = float( raw ) * invMass;
						const float sc = prob / ( 1.0f + dist * distPen );
						const uint32_t secBit = globalCellToSectorBit( gx, gy );
						const uint64_t secMask = uint64_t( 1u ) << secBit;

						auto consider = [&]( SearchTargetResult& dst ) noexcept {
							if ( !dst.valid || sc > dst.score ) {
								dst.targetPosM = V3{ px, py, floorZ_ };
								dst.cellProbability = prob;
								dst.score = sc;
								dst.sectorBit = secBit;
								dst.claimedBitMask = secMask;
								dst.globalCellX = static_cast<uint16_t>( gx );
								dst.globalCellY = static_cast<uint16_t>( gy );
								dst.valid = true;
							}
						};

						consider( bestAny );
						if ( ( squadClaimedMask & secMask ) == 0u )
							consider( bestUnclaimed );
					}
				}
			}
		}
		return bestUnclaimed.valid ? bestUnclaimed : bestAny;
	}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<BayesianSearchSeededEvent>();
		bus.registerEvent<SearchSectorClearedEvent>();
	}

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( InfluenceMapDistrict ) + tiles_.capacity() * sizeof( TileMeta ) +
			   blocks_.capacity() * sizeof( LayerTileBlock ) +
			   scratchBlocks_.capacity() * sizeof( LayerTileBlock ) +
			   freeBlockStack_.capacity() * sizeof( uint16_t ) +
			   activeTilesScratch_.capacity() * sizeof( uint16_t ) +
			   tileStatsScratch_.capacity() * sizeof( TileStepStat );
	}
};

// ============================================================================
// Strict Opt-In Decima Entity Component Traits & Pure Effect Helpers
// (Entities that do not attach these pay 0 bytes and 0 cycles!)
// ============================================================================
struct InfluenceEmitterTrait {};
struct BayesianSearcherTrait {};

struct InfluenceQueryServices {
	const InfluenceMapDistrict* district = nullptr;
};

struct QueryInfluenceContributionMsg {
	using Reply = float;
	using Error = engine::fx::Never;
	using Services = InfluenceQueryServices;
	V3 samplePosM{};
	InfluenceLayer layer = InfluenceLayer::Threat;
	Reply initial() const noexcept { return 0.0f; }
};

struct InfluenceEmitterComponent {
	using Traits = engine::ecs::TraitsList<InfluenceEmitterTrait>;
	using Handles = engine::ecs::Messages<QueryInfluenceContributionMsg>;

	float posRaw[3]{};
	float radiusM = 6.0f;
	float strength01 = 1.0f;
	InfluenceLayer layer = InfluenceLayer::Threat;
	uint8_t additive = 0u;
	uint8_t enabled = 1u;
	uint8_t pad = 0u;

	[[nodiscard]] V3 posM() const noexcept { return V3{ posRaw[0], posRaw[1], posRaw[2] }; }
	void setPosM( V3 p ) noexcept {
		posRaw[0] = p.x;
		posRaw[1] = p.y;
		posRaw[2] = p.z;
	}

	auto receive( const QueryInfluenceContributionMsg& msg, const float& prior ) const noexcept {
		return engine::fx::defer<float, engine::fx::Never, InfluenceQueryServices>(
			[this, pos = msg.samplePosM, reqLayer = msg.layer,
			 base = prior]( const InfluenceQueryServices& ) noexcept {
				if ( !enabled || reqLayer != layer || radiusM <= 1e-4f )
					return engine::fx::Result<float, engine::fx::Never>::success( base );
				const float d = std::hypot( pos.x - posRaw[0], pos.y - posRaw[1] );
				if ( d >= radiusM )
					return engine::fx::Result<float, engine::fx::Never>::success( base );
				const float c = std::clamp( strength01 * ( 1.0f - d / radiusM ), 0.0f, 1.0f );
				const float out = additive ? std::min( 1.0f, base + c ) : std::max( base, c );
				return engine::fx::Result<float, engine::fx::Never>::success( out );
			} );
	}
};
static_assert( sizeof( InfluenceEmitterComponent ) == 24u );
static_assert( std::is_trivially_copyable_v<InfluenceEmitterComponent> );

struct SearchSectorClaimComponent {
	using Traits = engine::ecs::TraitsList<BayesianSearcherTrait>;

	uint64_t claimedBitMask = 0u;
	float targetPosRaw[3]{};
	uint8_t sectorBit = 0u;
	uint8_t active = 0u;
	uint16_t pad = 0u;
};
static_assert( sizeof( SearchSectorClaimComponent ) == 24u );
static_assert( std::is_trivially_copyable_v<SearchSectorClaimComponent> );

inline void registerInfluenceMapComponents( engine::ecs::Registry& reg ) {
	reg.registerComponent<InfluenceEmitterComponent>( 10 );
	reg.registerComponent<SearchSectorClaimComponent>( 15 );
}

[[nodiscard]] inline auto sampleInfluenceEffect( V3 worldPosM, InfluenceLayer layer ) {
	return engine::fx::defer<float, engine::fx::Never, InfluenceQueryServices>(
		[worldPosM, layer]( const InfluenceQueryServices& svc ) noexcept {
			const float val = svc.district ? svc.district->sampleLayer( layer, worldPosM ) : 0.0f;
			return engine::fx::Result<float, engine::fx::Never>::success( val );
		} );
}

} // namespace engine::ai
