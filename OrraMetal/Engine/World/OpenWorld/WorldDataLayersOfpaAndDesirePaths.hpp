#pragma once
#ifndef ORRA_ENGINE_WORLD_OPENWORLD_WORLD_DATA_LAYERS_OFPA_AND_DESIRE_PATHS_HPP_INCLUDED
#define ORRA_ENGINE_WORLD_OPENWORLD_WORLD_DATA_LAYERS_OFPA_AND_DESIRE_PATHS_HPP_INCLUDED

// ============================================================================
// OrraMetal Decima Open-World Crafting — Lane 2
//   1. Strict Mirrored JSON Configuration Schema (`WorldDataLayersOfpaConfig`)
//   2. One-File-Per-Actor (OFPA) Conflict-Free World Collaboration +
//      Composable Runtime World Data Layers / Exclusive World-State Phases +
//      Deterministic Sector Diff & Compact Tagged-Field Delta Codec
//      (`OfpaActorStoreAndDataLayerManager`)
//   3. Living-World Multi-Resolution Desire-Path Traversal Wear / Regrowth
//      Field & Dynamic Camp / Settlement / Ruin State Machine
//      (`LivingWorldDesirePathAndCampEngine`)
//   4. Metal 3.1 GPU Compute Engine (`DesirePathGpuEngine`)
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.h"
#include "Engine/World/OpenWorld/WorldDataLayersOfpaAndDesirePaths.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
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
//   Engine/Config/World/OpenWorld/world_data_layers_ofpa_and_desire_paths_config.json
// ============================================================================

struct OfpaAndLayerBudgetConfig {
	uint32_t maxActorRecords = 65536u;
	uint32_t maxDataLayers = 64u;
	uint32_t maxExclusiveGroups = 16u;
	uint32_t maxArtistsPerMerge = 64u;
	uint32_t maxDeltaFieldsPerActor = 64u;
	uint32_t shardPrefixHexDigits = 2u;
	float sectorSizeM = 256.0f;

	[[nodiscard]] bool operator==( const OfpaAndLayerBudgetConfig& ) const noexcept = default;
};

struct DesirePathConfig {
	uint32_t gridDim = 128u;
	float worldOriginX = -256.0f;
	float worldOriginY = -256.0f;
	float worldSpanM = 512.0f;
	uint32_t maxStampsPerStep = 1024u;
	uint32_t maxVramBudgetBytes = 8388608u; // 8 MiB default ceiling (overridable upward)

	float wearIncrementPerTraversal = 0.06f;
	float rutMaxDepthM = 0.25f;
	float regrowthRatePerDay = 0.08f;

	float wearThresholdFlattened = 0.35f;
	float wearThresholdPackedDirt = 0.70f;
	float wearThresholdWornPath = 0.85f;
	float mudMoistureThreshold = 0.45f;

	float referenceWeightKg = 75.0f;
	float referenceSpeedMps = 2.5f;
	float mudRutAmplifier = 2.5f;
	float compactedPersistenceFactor = 0.85f;

	float moistureDryRatePerDay = 0.35f;
	float grassTraction = 0.95f;
	float packedDirtTraction = 1.12f;
	float wornPathTraction = 1.22f;
	float mudTraction = 0.68f;
	float rutDragPenalty = 0.25f;

	float rainMoistureGain = 0.08f;
	float stampMoistureTransfer = 0.30f;
	float rutWearRatio = 0.06f;
	float rutRecoveryRateScale = 0.45f;
	float vegRecoveryRateScale = 1.25f;

	float footWearMul = 1.0f;
	float wheelWearMul = 1.65f;
	float hoofWearMul = 1.35f;
	float cartWearMul = 2.10f;
	float wheelRutMul = 1.80f;
	float hoofRutMul = 1.45f;
	float cartRutMul = 2.40f;

	float untraveledGraceDays = 0.25f;
	float moistureRegrowthBoost = 0.85f;

	[[nodiscard]] bool operator==( const DesirePathConfig& ) const noexcept = default;
};

struct SettlementEvolutionConfig {
	uint32_t maxSettlements = 256u;
	float prosperityGrowthRatePerDay = 0.18f;
	float prosperityDecayRatePerDay = 0.14f;
	float weatheringGrowthRatePerDay = 0.16f;
	float weatheringRepairRatePerDay = 0.22f;
	float supplyTrafficWeight = 0.30f;

	float scoutFireProsperityThreshold = 0.15f;
	float outpostProsperityThreshold = 0.45f;
	float fortifiedProsperityThreshold = 0.78f;
	float overgrownDecayWeatheringThreshold = 0.60f;
	float abandonmentSupplyThreshold = 0.10f;
	float abandonmentGraceDays = 2.0f;

	uint32_t propBudgetRuins = 12u;
	uint32_t propBudgetScoutFire = 24u;
	uint32_t propBudgetOutpost = 96u;
	uint32_t propBudgetFortified = 256u;
	uint32_t propBudgetOvergrown = 48u;

	[[nodiscard]] bool operator==( const SettlementEvolutionConfig& ) const noexcept = default;
};

struct WorldDataLayersOfpaConfig {
	bool enabled = true;
	uint32_t deterministicSeed = 20260417u;
	bool strictZeroAllocSteadyState = true;
	OfpaAndLayerBudgetConfig ofpa{};
	DesirePathConfig desirePath{};
	SettlementEvolutionConfig settlements{};

	[[nodiscard]] bool operator==( const WorldDataLayersOfpaConfig& ) const noexcept = default;

	[[nodiscard]] uint64_t estimateGpuVramBytes() const noexcept {
		if ( !enabled ) {
			return 0ull;
		}
		const uint64_t cellCount = uint64_t( desirePath.gridDim ) * uint64_t( desirePath.gridDim );
		uint64_t bytes = 0ull;
		bytes += cellCount * sizeof( DesirePathCellGpu );
		bytes += uint64_t( desirePath.maxStampsPerStep ) * sizeof( TraversalStampGpu );
		bytes += uint64_t( settlements.maxSettlements ) * sizeof( DynamicSettlementNode );
		return bytes;
	}

	[[nodiscard]] bool isValid() const noexcept {
		const bool pow2Grid =
			desirePath.gridDim >= 8u && ( desirePath.gridDim & ( desirePath.gridDim - 1u ) ) == 0u;
		return ofpa.maxActorRecords >= 1u && ofpa.maxDataLayers >= 1u && ofpa.maxExclusiveGroups >= 1u &&
			   ofpa.maxArtistsPerMerge >= 1u && ofpa.maxDeltaFieldsPerActor >= 6u &&
			   ofpa.shardPrefixHexDigits >= 1u && ofpa.shardPrefixHexDigits <= 4u && ofpa.sectorSizeM >= 1.0f &&
			   pow2Grid && desirePath.worldSpanM >= 1.0f && desirePath.maxStampsPerStep >= 1u &&
			   desirePath.maxVramBudgetBytes >= 65536u && desirePath.wearIncrementPerTraversal > 0.0f &&
			   desirePath.rutMaxDepthM > 0.0f && desirePath.regrowthRatePerDay >= 0.0f &&
			   desirePath.wearThresholdFlattened > 0.0f &&
			   desirePath.wearThresholdFlattened < desirePath.wearThresholdPackedDirt &&
			   desirePath.wearThresholdPackedDirt < desirePath.wearThresholdWornPath &&
			   desirePath.wearThresholdWornPath <= 1.0f && desirePath.mudTraction < desirePath.grassTraction &&
			   desirePath.grassTraction < desirePath.packedDirtTraction &&
			   desirePath.packedDirtTraction <= desirePath.wornPathTraction &&
			   settlements.maxSettlements >= 1u && settlements.scoutFireProsperityThreshold > 0.0f &&
			   settlements.scoutFireProsperityThreshold < settlements.outpostProsperityThreshold &&
			   settlements.outpostProsperityThreshold < settlements.fortifiedProsperityThreshold &&
			   settlements.fortifiedProsperityThreshold <= 1.0f &&
			   settlements.overgrownDecayWeatheringThreshold > 0.0f &&
			   settlements.overgrownDecayWeatheringThreshold <= 1.0f;
	}

	[[nodiscard]] static engine::core::ConfigResult<WorldDataLayersOfpaConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		WorldDataLayersOfpaConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.deterministicSeed = r.requireUintAtLeast( "deterministic_seed", 1u );
		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );

		r.requireObject( "ofpa", [&]( engine::core::ConfigReader& o ) {
			cfg.ofpa.maxActorRecords = o.requireUintAtLeast( "max_actor_records", 1u );
			cfg.ofpa.maxDataLayers = o.requireUintAtLeast( "max_data_layers", 1u );
			cfg.ofpa.maxExclusiveGroups = o.requireUintAtLeast( "max_exclusive_groups", 1u );
			cfg.ofpa.maxArtistsPerMerge = o.requireUintAtLeast( "max_artists_per_merge", 1u );
			cfg.ofpa.maxDeltaFieldsPerActor = o.requireUintAtLeast( "max_delta_fields_per_actor", 6u );
			cfg.ofpa.shardPrefixHexDigits = o.requireUint( "shard_prefix_hex_digits", 1u, 4u );
			cfg.ofpa.sectorSizeM = o.requireFloatAtLeast( "sector_size_m", 1.0f );
		} );

		r.requireObject( "desire_path", [&]( engine::core::ConfigReader& d ) {
			// Hardware-bounded power-of-two dimension (upward-overridable without arbitrary low policy cap).
			cfg.desirePath.gridDim = d.requirePowerOfTwoUint( "grid_dim", 8u, 4096u );
			std::array<float, 2> originXY{ -256.0f, -256.0f };
			d.requireFloatArray( "world_origin_xy_m", originXY, -1.0e7f, 1.0e7f );
			cfg.desirePath.worldOriginX = originXY[0];
			cfg.desirePath.worldOriginY = originXY[1];
			cfg.desirePath.worldSpanM = d.requireFloatAtLeast( "world_span_m", 1.0f );
			cfg.desirePath.maxStampsPerStep = d.requireUintAtLeast( "max_stamps_per_step", 1u );
			cfg.desirePath.maxVramBudgetBytes = d.requireUintAtLeast( "max_vram_budget_bytes", 65536u );

			cfg.desirePath.wearIncrementPerTraversal =
				d.requireFloat( "wear_increment_per_traversal", 0.0001f, 1.0f );
			cfg.desirePath.rutMaxDepthM = d.requireFloatAtLeast( "rut_max_depth_m", 0.005f, 10.0f );
			cfg.desirePath.regrowthRatePerDay = d.requireFloatAtLeast( "regrowth_rate_per_day", 0.0f, 100.0f );

			cfg.desirePath.wearThresholdFlattened = d.requireFloat( "wear_threshold_flattened", 0.05f, 0.95f );
			cfg.desirePath.wearThresholdPackedDirt = d.requireFloat( "wear_threshold_packed_dirt", 0.10f, 0.98f );
			cfg.desirePath.wearThresholdWornPath = d.requireFloat( "wear_threshold_worn_path", 0.15f, 1.0f );
			cfg.desirePath.mudMoistureThreshold = d.requireFloat( "mud_moisture_threshold", 0.05f, 0.95f );

			cfg.desirePath.referenceWeightKg = d.requireFloatAtLeast( "reference_weight_kg", 1.0f, 1.0e5f );
			cfg.desirePath.referenceSpeedMps = d.requireFloatAtLeast( "reference_speed_mps", 0.1f, 200.0f );
			cfg.desirePath.mudRutAmplifier = d.requireFloatAtLeast( "mud_rut_amplifier", 0.0f, 50.0f );
			cfg.desirePath.compactedPersistenceFactor =
				d.requireFloat( "compacted_persistence_factor", 0.0f, 0.99f );

			cfg.desirePath.moistureDryRatePerDay =
				d.requireFloatAtLeast( "moisture_dry_rate_per_day", 0.0f, 50.0f );
			cfg.desirePath.grassTraction = d.requireFloat( "grass_traction", 0.30f, 1.50f );
			cfg.desirePath.packedDirtTraction = d.requireFloat( "packed_dirt_traction", 0.30f, 1.50f );
			cfg.desirePath.wornPathTraction = d.requireFloat( "worn_path_traction", 0.30f, 1.50f );
			cfg.desirePath.mudTraction = d.requireFloat( "mud_traction", 0.20f, 1.40f );
			cfg.desirePath.rutDragPenalty = d.requireFloat( "rut_drag_penalty", 0.0f, 0.90f );

			cfg.desirePath.rainMoistureGain = d.requireFloatAtLeast( "rain_moisture_gain", 0.0f, 20.0f );
			cfg.desirePath.stampMoistureTransfer = d.requireFloat( "stamp_moisture_transfer", 0.0f, 1.0f );
			cfg.desirePath.rutWearRatio = d.requireFloatAtLeast( "rut_wear_ratio", 0.0f, 5.0f );
			cfg.desirePath.rutRecoveryRateScale = d.requireFloatAtLeast( "rut_recovery_rate_scale", 0.0f, 20.0f );
			cfg.desirePath.vegRecoveryRateScale = d.requireFloatAtLeast( "veg_recovery_rate_scale", 0.0f, 20.0f );

			cfg.desirePath.footWearMul = d.requireFloatAtLeast( "foot_wear_mul", 0.05f, 50.0f );
			cfg.desirePath.wheelWearMul = d.requireFloatAtLeast( "wheel_wear_mul", 0.05f, 50.0f );
			cfg.desirePath.hoofWearMul = d.requireFloatAtLeast( "hoof_wear_mul", 0.05f, 50.0f );
			cfg.desirePath.cartWearMul = d.requireFloatAtLeast( "cart_wear_mul", 0.05f, 50.0f );
			cfg.desirePath.wheelRutMul = d.requireFloatAtLeast( "wheel_rut_mul", 0.05f, 50.0f );
			cfg.desirePath.hoofRutMul = d.requireFloatAtLeast( "hoof_rut_mul", 0.05f, 50.0f );
			cfg.desirePath.cartRutMul = d.requireFloatAtLeast( "cart_rut_mul", 0.05f, 50.0f );

			cfg.desirePath.untraveledGraceDays = d.requireFloatAtLeast( "untraveled_grace_days", 0.0f, 365.0f );
			cfg.desirePath.moistureRegrowthBoost =
				d.requireFloatAtLeast( "moisture_regrowth_boost", 0.0f, 20.0f );

			if ( d.ok() && ( cfg.desirePath.wearThresholdFlattened >= cfg.desirePath.wearThresholdPackedDirt ||
							 cfg.desirePath.wearThresholdPackedDirt >= cfg.desirePath.wearThresholdWornPath ) ) {
				d.fail( engine::core::ConfigErrorCode::RangeViolation, "wear_threshold_flattened",
						"wear thresholds must satisfy flattened < packed_dirt < worn_path <= 1.0" );
			}
			if ( d.ok() && ( cfg.desirePath.mudTraction >= cfg.desirePath.grassTraction ||
							 cfg.desirePath.grassTraction >= cfg.desirePath.packedDirtTraction ||
							 cfg.desirePath.packedDirtTraction > cfg.desirePath.wornPathTraction ) ) {
				d.fail( engine::core::ConfigErrorCode::RangeViolation, "mud_traction",
						"traction curve must satisfy mud < grass < packed_dirt <= worn_path" );
			}
		} );

		r.requireObject( "settlements", [&]( engine::core::ConfigReader& s ) {
			cfg.settlements.maxSettlements = s.requireUintAtLeast( "max_settlements", 1u );
			cfg.settlements.prosperityGrowthRatePerDay =
				s.requireFloatAtLeast( "prosperity_growth_rate_per_day", 0.001f, 20.0f );
			cfg.settlements.prosperityDecayRatePerDay =
				s.requireFloatAtLeast( "prosperity_decay_rate_per_day", 0.001f, 20.0f );
			cfg.settlements.weatheringGrowthRatePerDay =
				s.requireFloatAtLeast( "weathering_growth_rate_per_day", 0.001f, 20.0f );
			cfg.settlements.weatheringRepairRatePerDay =
				s.requireFloatAtLeast( "weathering_repair_rate_per_day", 0.001f, 20.0f );
			cfg.settlements.supplyTrafficWeight = s.requireFloat( "supply_traffic_weight", 0.0f, 1.0f );

			cfg.settlements.scoutFireProsperityThreshold =
				s.requireFloat( "scout_fire_prosperity_threshold", 0.01f, 0.90f );
			cfg.settlements.outpostProsperityThreshold =
				s.requireFloat( "outpost_prosperity_threshold", 0.05f, 0.95f );
			cfg.settlements.fortifiedProsperityThreshold =
				s.requireFloat( "fortified_prosperity_threshold", 0.10f, 1.0f );
			cfg.settlements.overgrownDecayWeatheringThreshold =
				s.requireFloat( "overgrown_decay_weathering_threshold", 0.05f, 1.0f );
			cfg.settlements.abandonmentSupplyThreshold =
				s.requireFloat( "abandonment_supply_threshold", 0.0f, 0.95f );
			cfg.settlements.abandonmentGraceDays =
				s.requireFloatAtLeast( "abandonment_grace_days", 0.0f, 365.0f );

			cfg.settlements.propBudgetRuins = s.requireUintAtLeast( "prop_budget_ruins", 0u );
			cfg.settlements.propBudgetScoutFire = s.requireUintAtLeast( "prop_budget_scout_fire", 0u );
			cfg.settlements.propBudgetOutpost = s.requireUintAtLeast( "prop_budget_outpost", 0u );
			cfg.settlements.propBudgetFortified = s.requireUintAtLeast( "prop_budget_fortified", 0u );
			cfg.settlements.propBudgetOvergrown = s.requireUintAtLeast( "prop_budget_overgrown", 0u );

			if ( s.ok() && ( cfg.settlements.scoutFireProsperityThreshold >=
								 cfg.settlements.outpostProsperityThreshold ||
							 cfg.settlements.outpostProsperityThreshold >=
								 cfg.settlements.fortifiedProsperityThreshold ) ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "outpost_prosperity_threshold",
						"camp evolution thresholds must satisfy scout_fire < outpost < fortified <= 1.0" );
			}
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<WorldDataLayersOfpaConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<WorldDataLayersOfpaConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const WorldDataLayersOfpaConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<WorldDataLayersOfpaConfig>(
			"World/OpenWorld/WorldDataLayersOfpaAndDesirePaths" );
	}
};

// ============================================================================
// Portable Deterministic Utilities (CRC32, Varint, Little-Endian, ActorGuid)
// Compatible with OrraMetal `StreamingWorldDeltaStore` binary conventions
// ============================================================================
namespace ofpa_codec {

inline constexpr uint32_t kSectorDiffMagic = 0x4450464Fu; // "OFPD"
inline constexpr uint16_t kSectorDiffVersion = 1u;

inline void storeLe16( uint8_t* dst, uint16_t v ) noexcept {
	dst[0] = uint8_t( v & 0xFFu );
	dst[1] = uint8_t( ( v >> 8u ) & 0xFFu );
}

inline void storeLe32( uint8_t* dst, uint32_t v ) noexcept {
	dst[0] = uint8_t( v & 0xFFu );
	dst[1] = uint8_t( ( v >> 8u ) & 0xFFu );
	dst[2] = uint8_t( ( v >> 16u ) & 0xFFu );
	dst[3] = uint8_t( ( v >> 24u ) & 0xFFu );
}

inline void storeLe64( uint8_t* dst, uint64_t v ) noexcept {
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		dst[i] = uint8_t( ( v >> ( i * 8u ) ) & 0xFFull );
	}
}

[[nodiscard]] inline uint16_t loadLe16( const uint8_t* src ) noexcept {
	return uint16_t( src[0] ) | ( uint16_t( src[1] ) << 8u );
}

[[nodiscard]] inline uint32_t loadLe32( const uint8_t* src ) noexcept {
	return uint32_t( src[0] ) | ( uint32_t( src[1] ) << 8u ) | ( uint32_t( src[2] ) << 16u ) |
		   ( uint32_t( src[3] ) << 24u );
}

[[nodiscard]] inline uint64_t loadLe64( const uint8_t* src ) noexcept {
	uint64_t out = 0ull;
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		out |= uint64_t( src[i] ) << ( i * 8u );
	}
	return out;
}

inline void appendVarUint( std::vector<uint8_t>& dst, uint64_t v ) {
	while ( v >= 0x80ull ) {
		dst.push_back( uint8_t( ( v & 0x7Full ) | 0x80ull ) );
		v >>= 7u;
	}
	dst.push_back( uint8_t( v ) );
}

[[nodiscard]] inline bool readVarUint( std::span<const uint8_t> src, size_t& cursor, uint64_t& out ) noexcept {
	uint64_t result = 0ull;
	uint32_t shift = 0u;
	for ( uint32_t i = 0u; i < 10u; ++i ) {
		if ( cursor >= src.size() ) {
			return false;
		}
		const uint8_t b = src[cursor++];
		if ( i == 9u && ( b & 0xFEu ) != 0u ) {
			return false;
		}
		result |= uint64_t( b & 0x7Fu ) << shift;
		if ( ( b & 0x80u ) == 0u ) {
			out = result;
			return true;
		}
		shift += 7u;
	}
	return false;
}

[[nodiscard]] inline uint32_t computeCrc32( std::span<const uint8_t> data ) noexcept {
	uint32_t crc = 0xFFFFFFFFu;
	for ( uint8_t b : data ) {
		crc ^= uint32_t( b );
		for ( uint32_t bit = 0u; bit < 8u; ++bit ) {
			const uint32_t mask = uint32_t( 0 ) - ( crc & 1u );
			crc = ( crc >> 1u ) ^ ( 0xEDB88320u & mask );
		}
	}
	return ~crc;
}

[[nodiscard]] inline uint64_t fnv1a64( std::span<const uint8_t> data,
									   uint64_t seed = 14695981039346656037ull ) noexcept {
	uint64_t h = seed;
	for ( uint8_t b : data ) {
		h ^= uint64_t( b );
		h *= 1099511628211ull;
	}
	return h;
}

[[nodiscard]] inline uint64_t splitMix64( uint64_t x ) noexcept {
	x += 0x9e3779b97f4a7c15ull;
	x = ( x ^ ( x >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
	x = ( x ^ ( x >> 27u ) ) * 0x94d049bb133111ebull;
	return x ^ ( x >> 31u );
}

inline void appendJsonEscapedString( std::string& out, std::string_view s ) {
	out.push_back( '"' );
	for ( char ch : s ) {
		const unsigned char uc = static_cast<unsigned char>( ch );
		switch ( ch ) {
			case '"':
				out.append( "\\\"" );
				break;
			case '\\':
				out.append( "\\\\" );
				break;
			case '\b':
				out.append( "\\b" );
				break;
			case '\f':
				out.append( "\\f" );
				break;
			case '\n':
				out.append( "\\n" );
				break;
			case '\r':
				out.append( "\\r" );
				break;
			case '\t':
				out.append( "\\t" );
				break;
			default:
				if ( uc < 0x20u ) {
					char buf[8];
					std::snprintf( buf, sizeof( buf ), "\\u%04x", unsigned( uc ) );
					out.append( buf );
				} else {
					out.push_back( ch );
				}
				break;
		}
	}
	out.push_back( '"' );
}

} // namespace ofpa_codec

// ============================================================================
// Deterministic 128-Bit Actor GUID & Spatial Sector Coordinate
// Binary layout matches OrraMetal `Uuid` (16 bytes) & `WorldCellCoord` (3x i32)
// ============================================================================

struct ActorGuid {
	std::array<uint8_t, 16> bytes{};

	[[nodiscard]] constexpr bool operator==( const ActorGuid& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const ActorGuid& ) const noexcept = default;

	[[nodiscard]] constexpr bool isZero() const noexcept {
		for ( uint8_t b : bytes ) {
			if ( b != 0u ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] static ActorGuid fromU64Pair( uint64_t hi, uint64_t lo ) noexcept {
		ActorGuid g{};
		for ( uint32_t i = 0u; i < 8u; ++i ) {
			g.bytes[i] = uint8_t( ( hi >> ( ( 7u - i ) * 8u ) ) & 0xFFull );
			g.bytes[8u + i] = uint8_t( ( lo >> ( ( 7u - i ) * 8u ) ) & 0xFFull );
		}
		return g;
	}

	[[nodiscard]] static ActorGuid fromName( std::string_view canonicalName ) noexcept {
		const std::span<const uint8_t> raw( reinterpret_cast<const uint8_t*>( canonicalName.data() ),
											canonicalName.size() );
		const uint64_t h0 = ofpa_codec::fnv1a64( raw, 14695981039346656037ull );
		const uint64_t h1 = ofpa_codec::fnv1a64( raw, 0x9e3779b97f4a7c15ull ^ ( uint64_t( raw.size() ) << 17u ) );
		return fromU64Pair( ofpa_codec::splitMix64( h0 ), ofpa_codec::splitMix64( h1 ^ 0xd6e8feb86659fd93ull ) );
	}

	[[nodiscard]] std::string toCompactHex() const {
		static constexpr char kHex[] = "0123456789abcdef";
		std::string out( 32u, '0' );
		for ( size_t i = 0u; i < 16u; ++i ) {
			out[i * 2u] = kHex[( bytes[i] >> 4u ) & 0xFu];
			out[i * 2u + 1u] = kHex[bytes[i] & 0xFu];
		}
		return out;
	}
};

struct ActorGuidHash {
	size_t operator()( const ActorGuid& g ) const noexcept {
		const uint64_t h = ofpa_codec::fnv1a64( g.bytes );
		return static_cast<size_t>( ofpa_codec::splitMix64( h ) );
	}
};

struct SectorCoord {
	int32_t x = 0;
	int32_t y = 0;
	int32_t z = 0;

	[[nodiscard]] constexpr bool operator==( const SectorCoord& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const SectorCoord& ) const noexcept = default;
};

struct SectorCoordHash {
	size_t operator()( const SectorCoord& c ) const noexcept {
		uint64_t h = ( uint64_t( uint32_t( c.x ) ) << 32u ) | uint64_t( uint32_t( c.y ) );
		h ^= uint64_t( uint32_t( c.z ) ) * 0x9e3779b97f4a7c15ull;
		return static_cast<size_t>( ofpa_codec::splitMix64( h ) );
	}
};

// ============================================================================
// One-File-Per-Actor (OFPA) Conflict-Free Collaboration &
// Composable Runtime World Data Layers / Exclusive World-State Phases
// ============================================================================

enum ActorRecordFlags : uint32_t {
	kActorFlagNone = 0u,
	kActorFlagAlive = 1u << 0u,
	kActorFlagDeletedTombstone = 1u << 1u,
	kActorFlagDynamicOverride = 1u << 2u,
};

// Delta flags aligned with `StreamingWorldDeltaStore.hpp` entity flags.
enum SectorDeltaFlags : uint8_t {
	kSectorDeltaNone = 0u,
	kSectorDeltaRemovedFromBaseline = 1u << 0u,
	kSectorDeltaSpawnedDynamic = 1u << 1u,
	kSectorDeltaModified = 1u << 2u,
};

enum class OfpaOpKind : uint8_t {
	Upsert = 0u,
	Delete = 1u,
};

struct OfpaActorRecord {
	ActorGuid guid{};
	uint32_t dataLayerId = 0u;
	uint32_t archetypeId = 0u;
	SectorCoord sector{};
	float posX = 0.0f;
	float posY = 0.0f;
	float posZ = 0.0f;
	float yawRad = 0.0f;
	float scale = 1.0f;
	uint64_t revision = 1ull;
	uint32_t flags = kActorFlagAlive;
	std::string tag{};
	std::string authorId{};
	std::string ofpaRelativePath{};

	[[nodiscard]] bool isAlive() const noexcept {
		return ( flags & kActorFlagAlive ) != 0u && ( flags & kActorFlagDeletedTombstone ) == 0u;
	}
};

struct DataLayerDescriptor {
	uint32_t layerId = 0u;
	std::string name{};
	DataLayerMode mode = kLayerBase;
	uint32_t exclusiveGroupId = 0u;
	bool active = false;
};

struct LayerTransitionDelta {
	uint32_t previousPhaseLayerId = kInvalidDataLayerId;
	uint32_t activePhaseLayerId = kInvalidDataLayerId;
	uint32_t preservedBaseActors = 0u;
	std::vector<ActorGuid> streamedOutActors{};
	std::vector<ActorGuid> streamedInActors{};
};

struct OfpaChangelistEntry {
	OfpaOpKind op = OfpaOpKind::Upsert;
	ActorGuid guid{};
	OfpaActorRecord record{};
	uint64_t expectedBaseRevision = 0ull; // 0 = expect new actor for Upsert
};

struct ArtistChangelist {
	std::string artistId{};
	std::vector<OfpaChangelistEntry> entries{};
};

struct OfpaMergeConflict {
	ActorGuid guid{};
	std::string ofpaPath{};
	std::string artistA{};
	std::string artistB{};
	std::string reason{};
};

struct OfpaMergeReport {
	bool clean = true;
	uint32_t actorsAdded = 0u;
	uint32_t actorsModified = 0u;
	uint32_t actorsDeleted = 0u;
	uint32_t uniqueFilesTouched = 0u;
	std::vector<std::string> touchedPaths{};
	std::vector<OfpaMergeConflict> conflicts{};
};

struct SectorDeltaRecord {
	ActorGuid guid{};
	uint8_t flags = kSectorDeltaNone;
	uint32_t dataLayerId = 0u;
	uint32_t archetypeId = 0u;
	float posX = 0.0f;
	float posY = 0.0f;
	float posZ = 0.0f;
	float yawRad = 0.0f;
	float scale = 1.0f;
	uint64_t revision = 0ull;

	[[nodiscard]] bool operator==( const SectorDeltaRecord& o ) const noexcept {
		return guid == o.guid && flags == o.flags && dataLayerId == o.dataLayerId &&
			   archetypeId == o.archetypeId && posX == o.posX && posY == o.posY && posZ == o.posZ &&
			   yawRad == o.yawRad && scale == o.scale && revision == o.revision;
	}
};

struct SectorDiffSnapshot {
	SectorCoord sector{};
	uint32_t activeLayerDigest = 0u;
	std::vector<SectorDeltaRecord> deltas{};

	[[nodiscard]] bool operator==( const SectorDiffSnapshot& ) const noexcept = default;
};

class OfpaActorStoreAndDataLayerManager {
	WorldDataLayersOfpaConfig cfg_{};
	bool initialized_ = false;
	std::vector<DataLayerDescriptor> layers_{};
	engine::core::FlatHashMap<ActorGuid, OfpaActorRecord, ActorGuidHash> actors_{};

	[[nodiscard]] const DataLayerDescriptor* findLayerPtr( uint32_t layerId ) const noexcept {
		for ( const auto& l : layers_ ) {
			if ( l.layerId == layerId ) {
				return &l;
			}
		}
		return nullptr;
	}

	[[nodiscard]] DataLayerDescriptor* findLayerPtrMutable( uint32_t layerId ) noexcept {
		for ( auto& l : layers_ ) {
			if ( l.layerId == layerId ) {
				return &l;
			}
		}
		return nullptr;
	}

	[[nodiscard]] uint32_t countDistinctExclusiveGroups() const noexcept {
		uint32_t count = 0u;
		for ( size_t i = 0u; i < layers_.size(); ++i ) {
			if ( layers_[i].mode != kLayerExclusivePhase ) {
				continue;
			}
			bool seenBefore = false;
			for ( size_t j = 0u; j < i; ++j ) {
				if ( layers_[j].mode == kLayerExclusivePhase &&
					 layers_[j].exclusiveGroupId == layers_[i].exclusiveGroupId ) {
					seenBefore = true;
					break;
				}
			}
			if ( !seenBefore ) {
				++count;
			}
		}
		return count;
	}

	[[nodiscard]] bool hasExclusiveGroup( uint32_t groupId ) const noexcept {
		for ( const auto& l : layers_ ) {
			if ( l.mode == kLayerExclusivePhase && l.exclusiveGroupId == groupId ) {
				return true;
			}
		}
		return false;
	}

public:
	OfpaActorStoreAndDataLayerManager() noexcept = default;
	explicit OfpaActorStoreAndDataLayerManager( const WorldDataLayersOfpaConfig& cfg ) { init( cfg ); }

	void init( const WorldDataLayersOfpaConfig& cfg ) {
		cfg_ = cfg;
		layers_.clear();
		actors_.clear();
		initialized_ = true;
		if ( !cfg_.enabled ) {
			layers_.shrink_to_fit();
			return;
		}
		layers_.reserve( std::min<uint32_t>( cfg_.ofpa.maxDataLayers, 256u ) );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const WorldDataLayersOfpaConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] size_t actorCount() const noexcept { return actors_.size(); }
	[[nodiscard]] size_t dataLayerCount() const noexcept { return layers_.size(); }
	[[nodiscard]] std::span<const DataLayerDescriptor> dataLayers() const noexcept { return layers_; }

	[[nodiscard]] SectorCoord worldPosToSector( float xM, float yM, float zM ) const noexcept {
		const float sz = std::max( cfg_.ofpa.sectorSizeM, 1.0f );
		return SectorCoord{
			static_cast<int32_t>( std::floor( xM / sz ) ),
			static_cast<int32_t>( std::floor( yM / sz ) ),
			static_cast<int32_t>( std::floor( zM / sz ) ),
		};
	}

	// Deterministic sharded content-addressed OFPA relative path:
	//   `actors/<shard0>/<shard1>/<32-char-guid-hex>.ofpa.json`
	// Guarantees disjoint actors inside the exact same spatial sector live in
	// separate files for 100% conflict-free parallel world editing!
	[[nodiscard]] std::string computeOfpaRelativePath( const ActorGuid& guid ) const {
		static constexpr char kHex[] = "0123456789abcdef";
		const uint32_t digits = std::clamp( cfg_.ofpa.shardPrefixHexDigits, 1u, 4u );
		const uint64_t h = ofpa_codec::splitMix64( ofpa_codec::fnv1a64( guid.bytes ) );

		std::string shard0( digits, '0' );
		std::string shard1( digits, '0' );
		for ( uint32_t i = 0u; i < digits; ++i ) {
			const uint32_t shift0 = 64u - 4u * ( i + 1u );
			const uint32_t shift1 = 64u - 4u * ( digits + i + 1u );
			shard0[i] = kHex[( h >> shift0 ) & 0xFu];
			shard1[i] = kHex[( h >> shift1 ) & 0xFu];
		}

		std::string out;
		out.reserve( 7u + digits + 1u + digits + 1u + 32u + 10u );
		out.append( "actors/" );
		out.append( shard0 );
		out.push_back( '/' );
		out.append( shard1 );
		out.push_back( '/' );
		out.append( guid.toCompactHex() );
		out.append( ".ofpa.json" );
		return out;
	}

	// Strict RFC 8259 per-actor OFPA JSON serializer (deterministic key order).
	[[nodiscard]] static std::string serializeOfpaActorJson( const OfpaActorRecord& rec ) {
		auto fmtFloat = []( float v ) -> std::string {
			const float safe = std::isfinite( v ) ? v : 0.0f;
			char buf[32];
			std::snprintf( buf, sizeof( buf ), "%.6f", double( safe ) );
			return std::string( buf );
		};

		std::string out;
		out.reserve( 320u );
		out.append( "{\n" );
		out.append( "  \"schema_version\": 1,\n" );
		out.append( "  \"guid\": " );
		ofpa_codec::appendJsonEscapedString( out, rec.guid.toCompactHex() );
		out.append( ",\n  \"ofpa_path\": " );
		ofpa_codec::appendJsonEscapedString( out, rec.ofpaRelativePath );
		out.append( ",\n  \"data_layer_id\": " + std::to_string( rec.dataLayerId ) + ",\n" );
		out.append( "  \"archetype_id\": " + std::to_string( rec.archetypeId ) + ",\n" );
		out.append( "  \"sector\": [" + std::to_string( rec.sector.x ) + ", " + std::to_string( rec.sector.y ) +
					", " + std::to_string( rec.sector.z ) + "],\n" );
		out.append( "  \"position_m\": [" + fmtFloat( rec.posX ) + ", " + fmtFloat( rec.posY ) + ", " +
					fmtFloat( rec.posZ ) + "],\n" );
		out.append( "  \"yaw_rad\": " + fmtFloat( rec.yawRad ) + ",\n" );
		out.append( "  \"scale\": " + fmtFloat( rec.scale ) + ",\n" );
		out.append( "  \"revision\": " + std::to_string( rec.revision ) + ",\n" );
		out.append( "  \"flags\": " + std::to_string( rec.flags ) + ",\n" );
		out.append( "  \"tag\": " );
		ofpa_codec::appendJsonEscapedString( out, rec.tag );
		out.append( ",\n  \"author_id\": " );
		ofpa_codec::appendJsonEscapedString( out, rec.authorId );
		out.append( "\n}\n" );
		return out;
	}

	[[nodiscard]] static uint64_t computeActorContentHash( const OfpaActorRecord& rec ) noexcept {
		uint64_t h = ofpa_codec::fnv1a64( rec.guid.bytes );
		auto mixU64 = [&]( uint64_t v ) noexcept {
			h ^= ofpa_codec::splitMix64( v );
			h *= 1099511628211ull;
		};
		mixU64( rec.dataLayerId );
		mixU64( rec.archetypeId );
		mixU64( uint64_t( uint32_t( rec.sector.x ) ) );
		mixU64( uint64_t( uint32_t( rec.sector.y ) ) );
		mixU64( uint64_t( uint32_t( rec.sector.z ) ) );
		mixU64( std::bit_cast<uint32_t>( rec.posX ) );
		mixU64( std::bit_cast<uint32_t>( rec.posY ) );
		mixU64( std::bit_cast<uint32_t>( rec.posZ ) );
		mixU64( std::bit_cast<uint32_t>( rec.yawRad ) );
		mixU64( std::bit_cast<uint32_t>( rec.scale ) );
		mixU64( rec.flags );
		return h;
	}

	bool registerDataLayer( uint32_t layerId, std::string name, DataLayerMode mode,
							uint32_t exclusiveGroupId = 0u, bool initiallyActive = false ) {
		if ( !isEnabled() || layerId == kInvalidDataLayerId || name.empty() ) {
			return false;
		}
		if ( layers_.size() >= cfg_.ofpa.maxDataLayers ) {
			return false;
		}
		if ( findLayerPtr( layerId ) != nullptr ) {
			return false;
		}
		if ( mode == kLayerExclusivePhase && !hasExclusiveGroup( exclusiveGroupId ) &&
			 countDistinctExclusiveGroups() >= cfg_.ofpa.maxExclusiveGroups ) {
			return false;
		}
		if ( mode == kLayerExclusivePhase && initiallyActive ) {
			for ( auto& existing : layers_ ) {
				if ( existing.mode == kLayerExclusivePhase && existing.exclusiveGroupId == exclusiveGroupId ) {
					existing.active = false;
				}
			}
		}
		layers_.push_back(
			DataLayerDescriptor{ layerId, std::move( name ), mode, exclusiveGroupId, initiallyActive } );
		return true;
	}

	[[nodiscard]] bool isDataLayerActive( uint32_t layerId ) const noexcept {
		const DataLayerDescriptor* l = findLayerPtr( layerId );
		return l != nullptr && l->active;
	}

	[[nodiscard]] uint64_t activeLayerMask64() const noexcept {
		uint64_t mask = 0ull;
		for ( const auto& l : layers_ ) {
			if ( l.active && l.layerId < 64u ) {
				mask |= ( 1ull << l.layerId );
			}
		}
		return mask;
	}

	[[nodiscard]] uint32_t computeActiveLayerDigest() const noexcept {
		uint64_t h = 14695981039346656037ull;
		for ( const auto& l : layers_ ) {
			if ( l.active ) {
				h ^= uint64_t( l.layerId ) | ( uint64_t( l.mode ) << 32u );
				h *= 1099511628211ull;
			}
		}
		return static_cast<uint32_t>( h ^ ( h >> 32u ) );
	}

	bool setDataLayerActive( uint32_t layerId, bool active ) noexcept {
		if ( !isEnabled() ) {
			return false;
		}
		DataLayerDescriptor* target = findLayerPtrMutable( layerId );
		if ( target == nullptr ) {
			return false;
		}
		if ( target->mode == kLayerExclusivePhase && active ) {
			const uint32_t grp = target->exclusiveGroupId;
			for ( auto& l : layers_ ) {
				if ( l.mode == kLayerExclusivePhase && l.exclusiveGroupId == grp ) {
					l.active = ( l.layerId == layerId );
				}
			}
		} else {
			target->active = active;
		}
		return true;
	}

	// Atomically switches an exclusive World-State Phase layer (e.g. PreCataclysm -> Flooded),
	// streaming out the previous phase's actors, streaming in the new phase's actors, and
	// preserving all BaseWorld actors with zero base duplication!
	[[nodiscard]] LayerTransitionDelta switchExclusivePhase( uint32_t targetPhaseLayerId ) {
		LayerTransitionDelta delta{};
		if ( !isEnabled() ) {
			return delta;
		}
		DataLayerDescriptor* target = findLayerPtrMutable( targetPhaseLayerId );
		if ( target == nullptr || target->mode != kLayerExclusivePhase ) {
			return delta;
		}

		const uint32_t grp = target->exclusiveGroupId;
		uint32_t prevLayerId = kInvalidDataLayerId;
		for ( const auto& l : layers_ ) {
			if ( l.mode == kLayerExclusivePhase && l.exclusiveGroupId == grp && l.active ) {
				prevLayerId = l.layerId;
				break;
			}
		}
		delta.previousPhaseLayerId = prevLayerId;
		delta.activePhaseLayerId = targetPhaseLayerId;

		for ( auto& l : layers_ ) {
			if ( l.mode == kLayerExclusivePhase && l.exclusiveGroupId == grp ) {
				l.active = ( l.layerId == targetPhaseLayerId );
			}
		}

		for ( const auto& [guid, rec] : actors_ ) {
			if ( !rec.isAlive() ) {
				continue;
			}
			if ( prevLayerId != kInvalidDataLayerId && prevLayerId != targetPhaseLayerId &&
				 rec.dataLayerId == prevLayerId ) {
				delta.streamedOutActors.push_back( guid );
			} else if ( rec.dataLayerId == targetPhaseLayerId && prevLayerId != targetPhaseLayerId ) {
				delta.streamedInActors.push_back( guid );
			} else {
				const DataLayerDescriptor* ownerLayer = findLayerPtr( rec.dataLayerId );
				if ( ownerLayer != nullptr && ownerLayer->mode == kLayerBase && ownerLayer->active ) {
					++delta.preservedBaseActors;
				}
			}
		}

		std::sort( delta.streamedOutActors.begin(), delta.streamedOutActors.end() );
		std::sort( delta.streamedInActors.begin(), delta.streamedInActors.end() );
		return delta;
	}

	[[nodiscard]] static bool validateActorRecord( const OfpaActorRecord& rec ) noexcept {
		return std::isfinite( rec.posX ) && std::isfinite( rec.posY ) && std::isfinite( rec.posZ ) &&
			   std::isfinite( rec.yawRad ) && std::isfinite( rec.scale ) && rec.scale > 0.0f;
	}

	bool upsertActor( OfpaActorRecord rec ) {
		if ( !isEnabled() || rec.guid.isZero() ) {
			return false;
		}
		if ( findLayerPtr( rec.dataLayerId ) == nullptr ) {
			return false;
		}
		if ( !validateActorRecord( rec ) ) {
			return false;
		}
		auto* existing = actors_.findPtr( rec.guid );
		if ( existing == nullptr && actors_.size() >= cfg_.ofpa.maxActorRecords ) {
			return false;
		}
		rec.ofpaRelativePath = computeOfpaRelativePath( rec.guid );
		rec.flags = ( rec.flags | kActorFlagAlive ) & ~kActorFlagDeletedTombstone;
		if ( existing != nullptr ) {
			rec.revision = std::max( existing->revision + 1ull, rec.revision );
			*existing = std::move( rec );
		} else {
			rec.revision = std::max<uint64_t>( 1ull, rec.revision );
			const ActorGuid key = rec.guid;
			actors_.insert_or_assign( key, std::move( rec ) );
		}
		return true;
	}

	bool deleteActor( const ActorGuid& guid ) {
		if ( !isEnabled() ) {
			return false;
		}
		auto* existing = actors_.findPtr( guid );
		if ( existing == nullptr || !existing->isAlive() ) {
			return false;
		}
		existing->flags = ( existing->flags & ~kActorFlagAlive ) | kActorFlagDeletedTombstone;
		existing->revision += 1ull;
		return true;
	}

	[[nodiscard]] const OfpaActorRecord* findActor( const ActorGuid& guid ) const noexcept {
		return actors_.findPtr( guid );
	}

	// Atomic multi-artist OFPA 3-way merge:
	//  - Disjoint actors inside the exact same sector map to disjoint `.ofpa.json` paths ->
	//    0 merge conflicts, all additions/edits/deletions committed deterministically!
	//  - Concurrent writes to the exact same ActorGuid (identical `.ofpa.json`) or stale
	//    expectedBaseRevision are rejected atomically with full conflict diagnostics.
	[[nodiscard]] OfpaMergeReport mergeArtistChangelists( std::span<const ArtistChangelist> changelists ) {
		OfpaMergeReport report{};
		if ( !isEnabled() ) {
			report.clean = false;
			return report;
		}
		if ( changelists.size() > cfg_.ofpa.maxArtistsPerMerge ) {
			report.clean = false;
			report.conflicts.push_back( OfpaMergeConflict{
				ActorGuid{},
				{},
				{},
				{},
				"changelist count exceeds configured max_artists_per_merge",
			} );
			return report;
		}

		struct PlannedOp {
			const ArtistChangelist* cl = nullptr;
			const OfpaChangelistEntry* entry = nullptr;
			std::string ofpaPath{};
		};

		std::vector<PlannedOp> planned;
		engine::core::FlatHashMap<ActorGuid, std::string, ActorGuidHash> claimedByArtist;
		uint32_t projectedNewActors = 0u;

		// Phase 1: Validate every artist entry and check for same-file / stale-revision conflicts.
		for ( const auto& cl : changelists ) {
			for ( const auto& entry : cl.entries ) {
				const ActorGuid guid = ( entry.op == OfpaOpKind::Upsert && !entry.record.guid.isZero() )
										   ? entry.record.guid
										   : entry.guid;
				const std::string path = computeOfpaRelativePath( guid );

				if ( guid.isZero() ) {
					report.clean = false;
					report.conflicts.push_back( OfpaMergeConflict{
						guid,
						path,
						cl.artistId,
						{},
						"invalid zero ActorGuid",
					} );
					continue;
				}

				if ( const std::string* prevArtist = claimedByArtist.findPtr( guid ) ) {
					report.clean = false;
					report.conflicts.push_back( OfpaMergeConflict{
						guid,
						path,
						*prevArtist,
						cl.artistId,
						"concurrent modification to identical OFPA actor file",
					} );
					continue;
				}

				const OfpaActorRecord* cur = actors_.findPtr( guid );
				const uint64_t currentRev = ( cur != nullptr ) ? cur->revision : 0ull;
				if ( entry.expectedBaseRevision != currentRev ) {
					report.clean = false;
					report.conflicts.push_back( OfpaMergeConflict{
						guid,
						path,
						cur ? cur->authorId : std::string( "<store>" ),
						cl.artistId,
						"stale expectedBaseRevision against current OFPA store revision",
					} );
					continue;
				}

				if ( entry.op == OfpaOpKind::Upsert ) {
					if ( findLayerPtr( entry.record.dataLayerId ) == nullptr ) {
						report.clean = false;
						report.conflicts.push_back( OfpaMergeConflict{
							guid,
							path,
							cl.artistId,
							{},
							"actor references unregistered DataLayerId",
						} );
						continue;
					}
					if ( !validateActorRecord( entry.record ) ) {
						report.clean = false;
						report.conflicts.push_back( OfpaMergeConflict{
							guid,
							path,
							cl.artistId,
							{},
							"actor record has non-finite transform or non-positive scale",
						} );
						continue;
					}
					if ( cur == nullptr ) {
						++projectedNewActors;
					}
				} else if ( cur == nullptr || !cur->isAlive() ) {
					report.clean = false;
					report.conflicts.push_back( OfpaMergeConflict{
						guid,
						path,
						cl.artistId,
						{},
						"cannot delete missing or already-deleted actor",
					} );
					continue;
				}

				claimedByArtist.insert_or_assign( guid, cl.artistId );
				planned.push_back( PlannedOp{ &cl, &entry, path } );
			}
		}

		if ( actors_.size() + projectedNewActors > cfg_.ofpa.maxActorRecords ) {
			report.clean = false;
			report.conflicts.push_back( OfpaMergeConflict{
				ActorGuid{},
				{},
				{},
				{},
				"merge would exceed configured max_actor_records",
			} );
		}

		// Atomic abort on any conflict: store remains untouched!
		if ( !report.clean ) {
			return report;
		}

		// Deterministic commit order by ActorGuid regardless of artist submission order.
		std::sort( planned.begin(), planned.end(), []( const PlannedOp& a, const PlannedOp& b ) {
			const ActorGuid ga =
				( a.entry->op == OfpaOpKind::Upsert && !a.entry->record.guid.isZero() ) ? a.entry->record.guid
																					   : a.entry->guid;
			const ActorGuid gb =
				( b.entry->op == OfpaOpKind::Upsert && !b.entry->record.guid.isZero() ) ? b.entry->record.guid
																					   : b.entry->guid;
			return ga < gb;
		} );

		report.touchedPaths.reserve( planned.size() );
		for ( const auto& p : planned ) {
			const auto& entry = *p.entry;
			const ActorGuid guid =
				( entry.op == OfpaOpKind::Upsert && !entry.record.guid.isZero() ) ? entry.record.guid : entry.guid;

			if ( entry.op == OfpaOpKind::Upsert ) {
				const bool existed = ( actors_.findPtr( guid ) != nullptr );
				OfpaActorRecord rec = entry.record;
				rec.guid = guid;
				if ( rec.authorId.empty() ) {
					rec.authorId = p.cl->artistId;
				}
				rec.ofpaRelativePath = p.ofpaPath;
				if ( !upsertActor( std::move( rec ) ) ) {
					throw std::logic_error(
						"OfpaActorStoreAndDataLayerManager::mergeArtistChangelists Phase 2 upsert failed" );
				}
				if ( existed ) {
					++report.actorsModified;
				} else {
					++report.actorsAdded;
				}
			} else {
				auto* existing = actors_.findPtr( guid );
				if ( existing != nullptr ) {
					existing->authorId = p.cl->artistId;
				}
				if ( !deleteActor( guid ) ) {
					throw std::logic_error(
						"OfpaActorStoreAndDataLayerManager::mergeArtistChangelists Phase 2 delete failed" );
				}
				++report.actorsDeleted;
			}
			report.touchedPaths.push_back( p.ofpaPath );
		}

		std::sort( report.touchedPaths.begin(), report.touchedPaths.end() );
		report.touchedPaths.erase( std::unique( report.touchedPaths.begin(), report.touchedPaths.end() ),
								   report.touchedPaths.end() );
		report.uniqueFilesTouched = static_cast<uint32_t>( report.touchedPaths.size() );
		return report;
	}

	[[nodiscard]] std::vector<const OfpaActorRecord*> queryVisibleActorsInSector( SectorCoord sector ) const {
		std::vector<const OfpaActorRecord*> out;
		if ( !isEnabled() ) {
			return out;
		}
		for ( const auto& [guid, rec] : actors_ ) {
			(void)guid;
			if ( rec.isAlive() && rec.sector == sector && isDataLayerActive( rec.dataLayerId ) ) {
				out.push_back( &rec );
			}
		}
		std::sort( out.begin(), out.end(),
				   []( const OfpaActorRecord* a, const OfpaActorRecord* b ) { return a->guid < b->guid; } );
		return out;
	}

	[[nodiscard]] std::vector<const OfpaActorRecord*> queryAllVisibleActors() const {
		std::vector<const OfpaActorRecord*> out;
		if ( !isEnabled() ) {
			return out;
		}
		for ( const auto& [guid, rec] : actors_ ) {
			(void)guid;
			if ( rec.isAlive() && isDataLayerActive( rec.dataLayerId ) ) {
				out.push_back( &rec );
			}
		}
		std::sort( out.begin(), out.end(),
				   []( const OfpaActorRecord* a, const OfpaActorRecord* b ) { return a->guid < b->guid; } );
		return out;
	}

	// Deterministic sector diff against an immutable baseline store (ready for StreamingWorldDeltaStore).
	[[nodiscard]] SectorDiffSnapshot
	diffSectorAgainstBaseline( SectorCoord sector, const OfpaActorStoreAndDataLayerManager& baseline ) const {
		SectorDiffSnapshot diff{};
		diff.sector = sector;
		diff.activeLayerDigest = computeActiveLayerDigest();
		if ( !isEnabled() ) {
			return diff;
		}

		// Collect current actors in this sector (alive or tombstoned).
		for ( const auto& [guid, rec] : actors_ ) {
			if ( rec.sector != sector ) {
				continue;
			}
			const OfpaActorRecord* baseRec = baseline.findActor( guid );
			const bool baseAliveInSector =
				( baseRec != nullptr && baseRec->sector == sector && baseRec->isAlive() );
			if ( rec.isAlive() ) {
				if ( !baseAliveInSector ) {
					diff.deltas.push_back( SectorDeltaRecord{
						guid,
						kSectorDeltaSpawnedDynamic,
						rec.dataLayerId,
						rec.archetypeId,
						rec.posX,
						rec.posY,
						rec.posZ,
						rec.yawRad,
						rec.scale,
						rec.revision,
					} );
				} else if ( computeActorContentHash( rec ) != computeActorContentHash( *baseRec ) ) {
					diff.deltas.push_back( SectorDeltaRecord{
						guid,
						kSectorDeltaModified,
						rec.dataLayerId,
						rec.archetypeId,
						rec.posX,
						rec.posY,
						rec.posZ,
						rec.yawRad,
						rec.scale,
						rec.revision,
					} );
				}
			} else if ( baseAliveInSector ) {
				diff.deltas.push_back( SectorDeltaRecord{
					guid,
					kSectorDeltaRemovedFromBaseline,
					rec.dataLayerId,
					rec.archetypeId,
					rec.posX,
					rec.posY,
					rec.posZ,
					rec.yawRad,
					rec.scale,
					rec.revision,
				} );
			}
		}

		// Also catch any baseline actor completely absent from current store OR moved to another sector.
		for ( const auto& [guid, baseRec] : baseline.actors_ ) {
			if ( baseRec.sector != sector || !baseRec.isAlive() ) {
				continue;
			}
			const OfpaActorRecord* cur = actors_.findPtr( guid );
			if ( cur == nullptr || cur->sector != sector ) {
				diff.deltas.push_back( SectorDeltaRecord{
					guid,
					kSectorDeltaRemovedFromBaseline,
					baseRec.dataLayerId,
					baseRec.archetypeId,
					baseRec.posX,
					baseRec.posY,
					baseRec.posZ,
					baseRec.yawRad,
					baseRec.scale,
					( cur != nullptr ) ? cur->revision : ( baseRec.revision + 1ull ),
				} );
			}
		}

		std::sort( diff.deltas.begin(), diff.deltas.end(),
				   []( const SectorDeltaRecord& a, const SectorDeltaRecord& b ) { return a.guid < b.guid; } );
		return diff;
	}

	// Self-delimiting binary delta wire format ("OFPD" v1 + CRC32 + tagged fields)
	// matching OrraMetal `StreamingWorldDeltaStore` (fieldId, wireType, varint len, bytes).
	[[nodiscard]] std::vector<uint8_t> serializeSectorDiff( const SectorDiffSnapshot& diff ) const {
		std::vector<uint8_t> out;
		out.reserve( 32u + diff.deltas.size() * 64u );

		// Fixed 24-byte header: magic(4), version(2), reserved(2), sectorXYZ(12), layerDigest(4).
		out.resize( 24u, 0u );
		ofpa_codec::storeLe32( out.data() + 0u, ofpa_codec::kSectorDiffMagic );
		ofpa_codec::storeLe16( out.data() + 4u, ofpa_codec::kSectorDiffVersion );
		ofpa_codec::storeLe16( out.data() + 6u, 0u );
		ofpa_codec::storeLe32( out.data() + 8u, uint32_t( diff.sector.x ) );
		ofpa_codec::storeLe32( out.data() + 12u, uint32_t( diff.sector.y ) );
		ofpa_codec::storeLe32( out.data() + 16u, uint32_t( diff.sector.z ) );
		ofpa_codec::storeLe32( out.data() + 20u, diff.activeLayerDigest );

		auto emitTaggedU32 = [&]( uint16_t fid, uint32_t v ) {
			const size_t base = out.size();
			out.resize( base + 3u );
			ofpa_codec::storeLe16( out.data() + base, fid );
			out[base + 2u] = 2u; // Fixed32 wire type
			ofpa_codec::appendVarUint( out, 4ull );
			const size_t pOff = out.size();
			out.resize( pOff + 4u );
			ofpa_codec::storeLe32( out.data() + pOff, v );
		};
		auto emitTaggedU64 = [&]( uint16_t fid, uint64_t v ) {
			const size_t base = out.size();
			out.resize( base + 3u );
			ofpa_codec::storeLe16( out.data() + base, fid );
			out[base + 2u] = 3u; // Fixed64 wire type
			ofpa_codec::appendVarUint( out, 8ull );
			const size_t pOff = out.size();
			out.resize( pOff + 8u );
			ofpa_codec::storeLe64( out.data() + pOff, v );
		};
		auto emitTaggedVec3 = [&]( uint16_t fid, float x, float y, float z ) {
			const size_t base = out.size();
			out.resize( base + 3u );
			ofpa_codec::storeLe16( out.data() + base, fid );
			out[base + 2u] = 4u; // Vec3F32 wire type
			ofpa_codec::appendVarUint( out, 12ull );
			const size_t pOff = out.size();
			out.resize( pOff + 12u );
			ofpa_codec::storeLe32( out.data() + pOff + 0u, std::bit_cast<uint32_t>( x ) );
			ofpa_codec::storeLe32( out.data() + pOff + 4u, std::bit_cast<uint32_t>( y ) );
			ofpa_codec::storeLe32( out.data() + pOff + 8u, std::bit_cast<uint32_t>( z ) );
		};

		ofpa_codec::appendVarUint( out, uint64_t( diff.deltas.size() ) );
		for ( const auto& rec : diff.deltas ) {
			const size_t head = out.size();
			out.resize( head + 17u );
			std::memcpy( out.data() + head, rec.guid.bytes.data(), 16u );
			out[head + 16u] = rec.flags;

			// 6 self-delimiting tagged fields (forward/backward skip-compatible).
			ofpa_codec::appendVarUint( out, 6ull );
			emitTaggedU32( 1u, rec.dataLayerId );
			emitTaggedU32( 2u, rec.archetypeId );
			emitTaggedVec3( 3u, rec.posX, rec.posY, rec.posZ );
			emitTaggedU32( 4u, std::bit_cast<uint32_t>( rec.yawRad ) );
			emitTaggedU32( 5u, std::bit_cast<uint32_t>( rec.scale ) );
			emitTaggedU64( 6u, rec.revision );
		}

		// Trailing 4-byte IEEE-802.3 CRC32 over header + body.
		const uint32_t crc = ofpa_codec::computeCrc32( out );
		const size_t crcOff = out.size();
		out.resize( crcOff + 4u );
		ofpa_codec::storeLe32( out.data() + crcOff, crc );
		return out;
	}

	[[nodiscard]] bool deserializeSectorDiff( std::span<const uint8_t> bytes,
											  SectorDiffSnapshot& outDiff ) const {
		outDiff = SectorDiffSnapshot{};
		if ( bytes.size() < 28u ) {
			return false;
		}
		const size_t payloadLen = bytes.size() - 4u;
		const uint32_t storedCrc = ofpa_codec::loadLe32( bytes.data() + payloadLen );
		const uint32_t actualCrc = ofpa_codec::computeCrc32( bytes.subspan( 0u, payloadLen ) );
		if ( storedCrc != actualCrc ) {
			return false;
		}

		if ( ofpa_codec::loadLe32( bytes.data() + 0u ) != ofpa_codec::kSectorDiffMagic ) {
			return false;
		}
		if ( ofpa_codec::loadLe16( bytes.data() + 4u ) != ofpa_codec::kSectorDiffVersion ) {
			return false;
		}
		outDiff.sector.x = static_cast<int32_t>( ofpa_codec::loadLe32( bytes.data() + 8u ) );
		outDiff.sector.y = static_cast<int32_t>( ofpa_codec::loadLe32( bytes.data() + 12u ) );
		outDiff.sector.z = static_cast<int32_t>( ofpa_codec::loadLe32( bytes.data() + 16u ) );
		outDiff.activeLayerDigest = ofpa_codec::loadLe32( bytes.data() + 20u );

		const std::span<const uint8_t> body = bytes.subspan( 0u, payloadLen );
		size_t cursor = 24u;
		uint64_t recordCount = 0ull;
		if ( !ofpa_codec::readVarUint( body, cursor, recordCount ) ) {
			return false;
		}
		if ( recordCount > uint64_t( cfg_.ofpa.maxActorRecords ) ) {
			return false;
		}
		// Each delta record requires at minimum 16 B GUID + 1 B flags + 1 B fieldCount varint = 18 B.
		if ( recordCount > uint64_t( ( body.size() - cursor ) / 18u ) ) {
			return false;
		}
		outDiff.deltas.reserve( static_cast<size_t>( recordCount ) );

		constexpr uint8_t kValidSectorDeltaFlagsMask =
			kSectorDeltaRemovedFromBaseline | kSectorDeltaSpawnedDynamic | kSectorDeltaModified;

		for ( uint64_t rIdx = 0ull; rIdx < recordCount; ++rIdx ) {
			if ( body.size() - cursor < 17u ) {
				return false;
			}
			SectorDeltaRecord rec{};
			std::memcpy( rec.guid.bytes.data(), body.data() + cursor, 16u );
			rec.flags = body[cursor + 16u];
			if ( ( rec.flags & ~kValidSectorDeltaFlagsMask ) != 0u ) {
				return false;
			}
			cursor += 17u;

			uint64_t fieldCount = 0ull;
			if ( !ofpa_codec::readVarUint( body, cursor, fieldCount ) ) {
				return false;
			}
			if ( fieldCount > uint64_t( cfg_.ofpa.maxDeltaFieldsPerActor ) ) {
				return false;
			}

			for ( uint64_t fIdx = 0ull; fIdx < fieldCount; ++fIdx ) {
				if ( body.size() - cursor < 3u ) {
					return false;
				}
				const uint16_t fid = ofpa_codec::loadLe16( body.data() + cursor );
				const uint8_t wt = body[cursor + 2u];
				cursor += 3u;

				uint64_t fLen = 0ull;
				if ( !ofpa_codec::readVarUint( body, cursor, fLen ) ) {
					return false;
				}
				if ( fLen > body.size() - cursor ) {
					return false;
				}
				const uint8_t* fPtr = body.data() + cursor;
				cursor += static_cast<size_t>( fLen );

				switch ( fid ) {
					case 1u:
						if ( wt != 2u || fLen != 4u ) {
							return false;
						}
						rec.dataLayerId = ofpa_codec::loadLe32( fPtr );
						break;
					case 2u:
						if ( wt != 2u || fLen != 4u ) {
							return false;
						}
						rec.archetypeId = ofpa_codec::loadLe32( fPtr );
						break;
					case 3u:
						if ( wt != 4u || fLen != 12u ) {
							return false;
						}
						rec.posX = std::bit_cast<float>( ofpa_codec::loadLe32( fPtr + 0u ) );
						rec.posY = std::bit_cast<float>( ofpa_codec::loadLe32( fPtr + 4u ) );
						rec.posZ = std::bit_cast<float>( ofpa_codec::loadLe32( fPtr + 8u ) );
						if ( !std::isfinite( rec.posX ) || !std::isfinite( rec.posY ) ||
							 !std::isfinite( rec.posZ ) ) {
							return false;
						}
						break;
					case 4u:
						if ( wt != 2u || fLen != 4u ) {
							return false;
						}
						rec.yawRad = std::bit_cast<float>( ofpa_codec::loadLe32( fPtr ) );
						if ( !std::isfinite( rec.yawRad ) ) {
							return false;
						}
						break;
					case 5u:
						if ( wt != 2u || fLen != 4u ) {
							return false;
						}
						rec.scale = std::bit_cast<float>( ofpa_codec::loadLe32( fPtr ) );
						if ( !std::isfinite( rec.scale ) || rec.scale <= 0.0f ) {
							return false;
						}
						break;
					case 6u:
						if ( wt != 3u || fLen != 8u ) {
							return false;
						}
						rec.revision = ofpa_codec::loadLe64( fPtr );
						break;
					default:
						// Forward compatibility: skip unknown future fieldIds cleanly!
						break;
				}
			}
			outDiff.deltas.push_back( rec );
		}
		return cursor == body.size();
	}
};

// ============================================================================
// Helper Factories for Traversal Stamps & Settlement Nodes
// ============================================================================
[[nodiscard]] inline TraversalStampGpu makeTraversalStamp( float worldX, float worldY, float radiusM,
														   float agentWeightKg, float speedMps,
														   float wetness01 = 0.0f,
														   TraversalStampKind kind = kStampFoot,
														   uint32_t flags = kStampFlagActive ) noexcept {
	TraversalStampGpu st{};
	st.worldPosX = worldX;
	st.worldPosY = worldY;
	st.radiusM = radiusM;
	st.agentWeightKg = agentWeightKg;
	st.speedMps = speedMps;
	st.wetness01 = wetness01;
	st.stampKind = static_cast<uint32_t>( kind );
	st.flags = flags;
	return st;
}

[[nodiscard]] inline DynamicSettlementNode makeSettlementNode( uint32_t settlementId, float worldX, float worldY,
															   float worldZ, float radiusM,
															   CampEvolutionStage initialStage,
															   float initialProsperity01, float supplyFlow01,
															   uint32_t factionId = 1u ) noexcept {
	DynamicSettlementNode n{};
	n.worldPosX = worldX;
	n.worldPosY = worldY;
	n.worldPosZ = worldZ;
	n.radiusM = radiusM;
	n.populationScore = std::clamp( initialProsperity01, 0.0f, 1.0f ) * 100.0f;
	n.supplyFlow01 = std::clamp( supplyFlow01, 0.0f, 1.0f );
	n.prosperity01 = std::clamp( initialProsperity01, 0.0f, 1.0f );
	n.decayWeathering01 = 0.0f;
	n.stage = static_cast<uint32_t>( initialStage );
	n.factionId = factionId;
	n.activePropBudget = 24u;
	n.flags = kSettlementFlagActive | ( ( supplyFlow01 >= 0.1f ) ? kSettlementFlagSupplied : kSettlementFlagNone );
	n.settlementId = settlementId;
	n.trafficScore01 = 0.0f;
	n.daysSinceLastSupply = 0.0f;
	n.peakProsperity01 = n.prosperity01;
	return n;
}

// ============================================================================
// Living-World Desire-Path & Dynamic Settlement Evolution Engine (Host C++20)
//   - Pre-allocates fixed buffers once in init() -> 0 steady-state allocs!
//   - Disabled path allocates 0 bytes and executes as an immediate no-op!
//   - CPU kernels invoke the exact shared inline functions from `.h` for
//     bit-consistent parity with Metal 3.1 compute shaders.
// ============================================================================
class LivingWorldDesirePathAndCampEngine {
	WorldDataLayersOfpaConfig cfg_{};
	std::vector<DesirePathCellGpu> cells_{};
	std::vector<TraversalStampGpu> pendingStamps_{};
	std::vector<DynamicSettlementNode> settlements_{};
	float currentDay_ = 0.0f;
	bool initialized_ = false;

	[[nodiscard]] uint32_t propBudgetForStage( uint32_t stage ) const noexcept {
		switch ( stage ) {
			case kCampScoutFire:
				return cfg_.settlements.propBudgetScoutFire;
			case kCampOutpost:
				return cfg_.settlements.propBudgetOutpost;
			case kCampFortifiedSettlement:
				return cfg_.settlements.propBudgetFortified;
			case kCampOvergrownDecay:
				return cfg_.settlements.propBudgetOvergrown;
			case kCampAbandonedRuins:
			default:
				return cfg_.settlements.propBudgetRuins;
		}
	}

	// Samples average desire-path wear around a settlement footprint (0 allocs).
	[[nodiscard]] float sampleLocalTraffic01( float worldX, float worldY, float radiusM ) const noexcept {
		if ( cells_.empty() || cfg_.desirePath.gridDim == 0u || cfg_.desirePath.worldSpanM <= 0.0f ) {
			return 0.0f;
		}
		const uint32_t dim = cfg_.desirePath.gridDim;
		const float cellSize = cfg_.desirePath.worldSpanM / float( dim );
		const float r = std::max( radiusM, cellSize );
		const int32_t minX = std::max<int32_t>(
			0, static_cast<int32_t>( std::floor( ( worldX - r - cfg_.desirePath.worldOriginX ) / cellSize ) ) );
		const int32_t maxX = std::min<int32_t>(
			int32_t( dim ) - 1,
			static_cast<int32_t>( std::floor( ( worldX + r - cfg_.desirePath.worldOriginX ) / cellSize ) ) );
		const int32_t minY = std::max<int32_t>(
			0, static_cast<int32_t>( std::floor( ( worldY - r - cfg_.desirePath.worldOriginY ) / cellSize ) ) );
		const int32_t maxY = std::min<int32_t>(
			int32_t( dim ) - 1,
			static_cast<int32_t>( std::floor( ( worldY + r - cfg_.desirePath.worldOriginY ) / cellSize ) ) );
		if ( minX > maxX || minY > maxY ) {
			return 0.0f;
		}

		float maxWear = 0.0f;
		float wearSum = 0.0f;
		uint32_t count = 0u;
		const float r2 = r * r;
		const DesirePathUniforms u = buildUniforms( 0.0f, 0.0f );
		for ( int32_t gy = minY; gy <= maxY; ++gy ) {
			const float cy = desire_detail::desirePathCellCenterY( uint32_t( gy ), u );
			const float dy = cy - worldY;
			for ( int32_t gx = minX; gx <= maxX; ++gx ) {
				const float cx = desire_detail::desirePathCellCenterX( uint32_t( gx ), u );
				const float dx = cx - worldX;
				if ( dx * dx + dy * dy <= r2 ) {
					const float w = cells_[desire_detail::desirePathCellIndex( uint32_t( gx ), uint32_t( gy ), dim )]
										.traversalWear01;
					wearSum += w;
					maxWear = std::max( maxWear, w );
					++count;
				}
			}
		}
		if ( count == 0u ) {
			return 0.0f;
		}
		const float avgWear = wearSum / float( count );
		return std::clamp( 0.5f * avgWear + 0.5f * maxWear, 0.0f, 1.0f );
	}

public:
	LivingWorldDesirePathAndCampEngine() noexcept = default;
	explicit LivingWorldDesirePathAndCampEngine( const WorldDataLayersOfpaConfig& cfg ) { init( cfg ); }

	void init( const WorldDataLayersOfpaConfig& cfg ) {
		cfg_ = cfg;
		currentDay_ = 0.0f;
		cells_.clear();
		pendingStamps_.clear();
		settlements_.clear();
		initialized_ = true;

		// Zero-cost disabled path: allocate 0 bytes!
		if ( !cfg_.enabled ) {
			cells_.shrink_to_fit();
			pendingStamps_.shrink_to_fit();
			settlements_.shrink_to_fit();
			return;
		}

		const size_t totalCells = size_t( cfg_.desirePath.gridDim ) * size_t( cfg_.desirePath.gridDim );
		DesirePathCellGpu pristine{};
		pristine.traversalWear01 = 0.0f;
		pristine.rutDepthM = 0.0f;
		pristine.mudMoisture01 = 0.0f;
		pristine.vegetationRecovery01 = 1.0f;
		pristine.tractionMultiplier = cfg_.desirePath.grassTraction;
		pristine.footstepSurfaceTag = kSurfGrass;
		pristine.cumulativeSteps = 0u;
		pristine.lastTouchedDay = 0.0f;
		cells_.assign( totalCells, pristine );

		pendingStamps_.reserve( cfg_.desirePath.maxStampsPerStep );
		settlements_.reserve( cfg_.settlements.maxSettlements );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const WorldDataLayersOfpaConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] float currentDay() const noexcept { return currentDay_; }
	[[nodiscard]] std::span<const DesirePathCellGpu> cells() const noexcept { return cells_; }
	[[nodiscard]] std::span<const TraversalStampGpu> pendingStamps() const noexcept { return pendingStamps_; }
	[[nodiscard]] std::span<const DynamicSettlementNode> settlements() const noexcept { return settlements_; }

	void clearPendingStamps() noexcept { pendingStamps_.clear(); }

	[[nodiscard]] DesirePathUniforms buildUniforms( float deltaDays, float rainRateMmHr ) const noexcept {
		DesirePathUniforms u{};
		u.worldOriginX = cfg_.desirePath.worldOriginX;
		u.worldOriginY = cfg_.desirePath.worldOriginY;
		u.worldSpanM = cfg_.desirePath.worldSpanM;
		u.gridDim = cfg_.desirePath.gridDim;
		u.stampCount = static_cast<uint32_t>( pendingStamps_.size() );
		u.deltaDays = std::max( 0.0f, deltaDays );
		u.rainRateMmHr = std::max( 0.0f, rainRateMmHr );
		u.regrowthRatePerDay = cfg_.desirePath.regrowthRatePerDay;
		u.wearGain = cfg_.desirePath.wearIncrementPerTraversal;
		u.rutMaxDepthM = cfg_.desirePath.rutMaxDepthM;
		u.flags = cfg_.enabled ? ( kDesirePathFlagEnabled | kDesirePathFlagEnableRegrowth |
								   kDesirePathFlagEnableRainMud | kDesirePathFlagPreserveCompacted )
							   : kDesirePathFlagNone;
		u.currentDay = currentDay_;
		u.wearThresholdFlattened = cfg_.desirePath.wearThresholdFlattened;
		u.wearThresholdPackedDirt = cfg_.desirePath.wearThresholdPackedDirt;
		u.wearThresholdWornPath = cfg_.desirePath.wearThresholdWornPath;
		u.mudMoistureThreshold = cfg_.desirePath.mudMoistureThreshold;
		u.referenceWeightKg = cfg_.desirePath.referenceWeightKg;
		u.referenceSpeedMps = cfg_.desirePath.referenceSpeedMps;
		u.mudRutAmplifier = cfg_.desirePath.mudRutAmplifier;
		u.compactedPersistenceFactor = cfg_.desirePath.compactedPersistenceFactor;
		u.moistureDryRatePerDay = cfg_.desirePath.moistureDryRatePerDay;
		u.grassTraction = cfg_.desirePath.grassTraction;
		u.packedDirtTraction = cfg_.desirePath.packedDirtTraction;
		u.wornPathTraction = cfg_.desirePath.wornPathTraction;
		return u;
	}

	[[nodiscard]] DesirePathPhysicsParams buildPhysicsParams() const noexcept {
		DesirePathPhysicsParams p{};
		p.mudTraction = cfg_.desirePath.mudTraction;
		p.rutDragPenalty = cfg_.desirePath.rutDragPenalty;
		p.rainMoistureGain = cfg_.desirePath.rainMoistureGain;
		p.stampMoistureTransfer = cfg_.desirePath.stampMoistureTransfer;
		p.rutWearRatio = cfg_.desirePath.rutWearRatio;
		p.rutRecoveryRateScale = cfg_.desirePath.rutRecoveryRateScale;
		p.vegRecoveryRateScale = cfg_.desirePath.vegRecoveryRateScale;
		p.footWearMul = cfg_.desirePath.footWearMul;
		p.wheelWearMul = cfg_.desirePath.wheelWearMul;
		p.hoofWearMul = cfg_.desirePath.hoofWearMul;
		p.cartWearMul = cfg_.desirePath.cartWearMul;
		p.wheelRutMul = cfg_.desirePath.wheelRutMul;
		p.hoofRutMul = cfg_.desirePath.hoofRutMul;
		p.cartRutMul = cfg_.desirePath.cartRutMul;
		p.untraveledGraceDays = cfg_.desirePath.untraveledGraceDays;
		p.moistureRegrowthBoost = cfg_.desirePath.moistureRegrowthBoost;
		return p;
	}

	bool enqueueTraversalStamp( const TraversalStampGpu& stamp ) noexcept {
		if ( !isEnabled() ) {
			return false;
		}
		if ( pendingStamps_.size() >= cfg_.desirePath.maxStampsPerStep ) {
			return false;
		}
		if ( !std::isfinite( stamp.worldPosX ) || !std::isfinite( stamp.worldPosY ) ||
			 !std::isfinite( stamp.radiusM ) || !std::isfinite( stamp.agentWeightKg ) ||
			 !std::isfinite( stamp.speedMps ) || !std::isfinite( stamp.wetness01 ) ) {
			return false;
		}
		pendingStamps_.push_back( stamp );
		return true;
	}

	// Applies all queued traversal stamps on CPU using the exact shared `.h` kernel math (0 allocs).
	// Returns the exact DesirePathUniforms used so Metal GPU dispatch can mirror it bit-for-bit.
	DesirePathUniforms applyPendingTraversalsCpu( bool clearQueueAfter = true ) noexcept {
		const DesirePathUniforms u = buildUniforms( 0.0f, 0.0f );
		if ( !isEnabled() || cells_.empty() ) {
			if ( clearQueueAfter ) {
				pendingStamps_.clear();
			}
			return u;
		}
		const DesirePathPhysicsParams p = buildPhysicsParams();
		const uint32_t dim = u.gridDim;
		const TraversalStampGpu* stampData = pendingStamps_.data();
		for ( uint32_t gy = 0u; gy < dim; ++gy ) {
			const float cy = desire_detail::desirePathCellCenterY( gy, u );
			for ( uint32_t gx = 0u; gx < dim; ++gx ) {
				const float cx = desire_detail::desirePathCellCenterX( gx, u );
				const uint32_t idx = desire_detail::desirePathCellIndex( gx, gy, dim );
				cells_[idx] = desirePathApplyTraversalBatch( cells_[idx], cx, cy, stampData, u, p );
			}
		}
		if ( clearQueueAfter ) {
			pendingStamps_.clear();
		}
		return u;
	}

	// Advances simulation day & executes organic regrowth, rain/drying, and traction update (0 allocs).
	// Returns the exact DesirePathUniforms used so Metal GPU dispatch can mirror it bit-for-bit.
	DesirePathUniforms stepRegrowthCpu( float deltaDays, float rainRateMmHr = 0.0f ) noexcept {
		const float safeDt = ( std::isfinite( deltaDays ) && deltaDays > 0.0f ) ? deltaDays : 0.0f;
		const float safeRain = ( std::isfinite( rainRateMmHr ) && rainRateMmHr > 0.0f ) ? rainRateMmHr : 0.0f;
		if ( !isEnabled() || cells_.empty() ) {
			return buildUniforms( safeDt, safeRain );
		}
		currentDay_ += safeDt;
		const DesirePathUniforms u = buildUniforms( safeDt, safeRain );
		const DesirePathPhysicsParams p = buildPhysicsParams();
		const uint32_t dim = u.gridDim;
		for ( uint32_t gy = 0u; gy < dim; ++gy ) {
			for ( uint32_t gx = 0u; gx < dim; ++gx ) {
				const uint32_t idx = desire_detail::desirePathCellIndex( gx, gy, dim );
				cells_[idx] = desirePathStepCellRegrowth( cells_[idx], u, p );
			}
		}
		return u;
	}

	// Convenience coupling with OrraMetal PhysicalFieldBus `ThermalSample` precipitation rate (0 allocs).
	DesirePathUniforms stepRegrowthFromThermalBusCpu( float deltaDays,
													  const engine::core::fields::ThermalSample& thermal ) noexcept {
		return stepRegrowthCpu( deltaDays, thermal.rainRateMmHr );
	}

	[[nodiscard]] bool worldXYToCellCoord( float worldX, float worldY, uint32_t& outGx,
										   uint32_t& outGy ) const noexcept {
		if ( !isEnabled() || cfg_.desirePath.gridDim == 0u || cfg_.desirePath.worldSpanM <= 0.0f ) {
			return false;
		}
		const float fx = ( worldX - cfg_.desirePath.worldOriginX ) / cfg_.desirePath.worldSpanM;
		const float fy = ( worldY - cfg_.desirePath.worldOriginY ) / cfg_.desirePath.worldSpanM;
		if ( fx < 0.0f || fx >= 1.0f || fy < 0.0f || fy >= 1.0f ) {
			return false;
		}
		const uint32_t dim = cfg_.desirePath.gridDim;
		outGx = std::min( dim - 1u, static_cast<uint32_t>( fx * float( dim ) ) );
		outGy = std::min( dim - 1u, static_cast<uint32_t>( fy * float( dim ) ) );
		return true;
	}

	[[nodiscard]] DesirePathCellGpu sampleAtWorldXY( float worldX, float worldY ) const noexcept {
		DesirePathCellGpu fallback{};
		fallback.tractionMultiplier = cfg_.desirePath.grassTraction;
		uint32_t gx = 0u;
		uint32_t gy = 0u;
		if ( !worldXYToCellCoord( worldX, worldY, gx, gy ) ) {
			return fallback;
		}
		const uint32_t dim = cfg_.desirePath.gridDim;
		const float invSpan = 1.0f / std::max( cfg_.desirePath.worldSpanM, kDesirePathEpsilon );
		const float maxIdx = float( dim - 1u );
		const float cx = std::clamp( ( worldX - cfg_.desirePath.worldOriginX ) * invSpan * float( dim ) - 0.5f,
									 0.0f, maxIdx );
		const float cy = std::clamp( ( worldY - cfg_.desirePath.worldOriginY ) * invSpan * float( dim ) - 0.5f,
									 0.0f, maxIdx );
		const uint32_t x0 = static_cast<uint32_t>( std::floor( cx ) );
		const uint32_t y0 = static_cast<uint32_t>( std::floor( cy ) );
		const uint32_t x1 = std::min( x0 + 1u, dim - 1u );
		const uint32_t y1 = std::min( y0 + 1u, dim - 1u );
		const float tx = cx - float( x0 );
		const float ty = cy - float( y0 );

		const float w00 = ( 1.0f - tx ) * ( 1.0f - ty );
		const float w10 = tx * ( 1.0f - ty );
		const float w01 = ( 1.0f - tx ) * ty;
		const float w11 = tx * ty;

		const DesirePathCellGpu& c00 = cells_[desire_detail::desirePathCellIndex( x0, y0, dim )];
		const DesirePathCellGpu& c10 = cells_[desire_detail::desirePathCellIndex( x1, y0, dim )];
		const DesirePathCellGpu& c01 = cells_[desire_detail::desirePathCellIndex( x0, y1, dim )];
		const DesirePathCellGpu& c11 = cells_[desire_detail::desirePathCellIndex( x1, y1, dim )];

		auto bilerp = [&]( float a00, float a10, float a01, float a11 ) noexcept {
			return a00 * w00 + a10 * w10 + a01 * w01 + a11 * w11;
		};

		const DesirePathCellGpu& nearest = cells_[desire_detail::desirePathCellIndex( gx, gy, dim )];
		DesirePathCellGpu out{};
		out.traversalWear01 =
			bilerp( c00.traversalWear01, c10.traversalWear01, c01.traversalWear01, c11.traversalWear01 );
		out.rutDepthM = bilerp( c00.rutDepthM, c10.rutDepthM, c01.rutDepthM, c11.rutDepthM );
		out.mudMoisture01 = bilerp( c00.mudMoisture01, c10.mudMoisture01, c01.mudMoisture01, c11.mudMoisture01 );
		out.vegetationRecovery01 = bilerp( c00.vegetationRecovery01, c10.vegetationRecovery01,
										   c01.vegetationRecovery01, c11.vegetationRecovery01 );
		const float interpTraction = bilerp( c00.tractionMultiplier, c10.tractionMultiplier,
											 c01.tractionMultiplier, c11.tractionMultiplier );
		out.cumulativeSteps = nearest.cumulativeSteps;
		out.lastTouchedDay = nearest.lastTouchedDay;
		out = desirePathClassifySurfaceAndTraction( out, buildUniforms( 0.0f, 0.0f ), buildPhysicsParams() );
		out.tractionMultiplier = interpTraction;
		return out;
	}

	[[nodiscard]] const DesirePathCellGpu& cellAt( uint32_t gx, uint32_t gy ) const noexcept {
		return cells_[desire_detail::desirePathCellIndex( gx, gy, cfg_.desirePath.gridDim )];
	}

	void setCellMoisture( uint32_t gx, uint32_t gy, float moisture01 ) noexcept {
		if ( !isEnabled() || gx >= cfg_.desirePath.gridDim || gy >= cfg_.desirePath.gridDim ) {
			return;
		}
		const uint32_t idx = desire_detail::desirePathCellIndex( gx, gy, cfg_.desirePath.gridDim );
		cells_[idx].mudMoisture01 = std::clamp( moisture01, 0.0f, 1.0f );
		cells_[idx] = desirePathClassifySurfaceAndTraction( cells_[idx], buildUniforms( 0.0f, 0.0f ),
															buildPhysicsParams() );
	}

	// ========================================================================
	// Dynamic Camp / Settlement / Ruin State Machine (0 Steady-State Allocs!)
	// ========================================================================
	[[nodiscard]] uint32_t registerSettlement( DynamicSettlementNode node ) noexcept {
		if ( !isEnabled() || settlements_.size() >= cfg_.settlements.maxSettlements ) {
			return kInvalidSettlementIndex;
		}
		node.prosperity01 = std::clamp( node.prosperity01, 0.0f, 1.0f );
		node.supplyFlow01 = std::clamp( node.supplyFlow01, 0.0f, 1.0f );
		node.decayWeathering01 = std::clamp( node.decayWeathering01, 0.0f, 1.0f );
		node.peakProsperity01 = std::max( node.peakProsperity01, node.prosperity01 );
		node.activePropBudget = propBudgetForStage( node.stage );
		node.flags |= kSettlementFlagActive;
		const uint32_t slot = static_cast<uint32_t>( settlements_.size() );
		settlements_.push_back( node );
		return slot;
	}

	bool setSettlementSupply( uint32_t slotIndex, float supplyFlow01, bool underSiege = false ) noexcept {
		if ( !isEnabled() || slotIndex >= settlements_.size() ) {
			return false;
		}
		DynamicSettlementNode& n = settlements_[slotIndex];
		n.supplyFlow01 = std::clamp( supplyFlow01, 0.0f, 1.0f );
		if ( underSiege ) {
			n.flags |= kSettlementFlagUnderSiege;
		} else {
			n.flags &= ~kSettlementFlagUnderSiege;
		}
		return true;
	}

	void stepSettlements( float deltaDays ) noexcept {
		if ( !isEnabled() || deltaDays <= 0.0f || !std::isfinite( deltaDays ) ) {
			return;
		}
		const SettlementEvolutionConfig& sc = cfg_.settlements;
		for ( auto& n : settlements_ ) {
			if ( ( n.flags & kSettlementFlagActive ) == 0u ) {
				continue;
			}
			n.trafficScore01 = sampleLocalTraffic01( n.worldPosX, n.worldPosY, n.radiusM );

			const float supply = std::clamp( n.supplyFlow01, 0.0f, 1.0f );
			const bool underSiege = ( n.flags & kSettlementFlagUnderSiege ) != 0u;
			const bool supplied = ( supply >= sc.abandonmentSupplyThreshold ) && !underSiege;

			if ( supplied ) {
				n.flags = ( n.flags | kSettlementFlagSupplied ) &
						  ~( kSettlementFlagAbandoned | kSettlementFlagReclaimed );
				n.daysSinceLastSupply = 0.0f;

				const float targetProsperity =
					std::clamp( supply + sc.supplyTrafficWeight * n.trafficScore01 * ( 1.0f - supply ), 0.0f, 1.0f );
				const float growthStep =
					sc.prosperityGrowthRatePerDay * ( 0.55f + 0.45f * supply + 0.25f * n.trafficScore01 ) * deltaDays;
				if ( n.prosperity01 < targetProsperity ) {
					n.prosperity01 = std::min( targetProsperity, n.prosperity01 + growthStep );
				} else {
					const float settleStep = sc.prosperityDecayRatePerDay * 0.5f * deltaDays;
					n.prosperity01 = std::max( targetProsperity, n.prosperity01 - settleStep );
				}
				n.peakProsperity01 = std::max( n.peakProsperity01, n.prosperity01 );
				n.decayWeathering01 =
					std::max( 0.0f, n.decayWeathering01 - sc.weatheringRepairRatePerDay * ( 0.5f + 0.5f * supply ) *
															  deltaDays );
			} else {
				n.flags = ( n.flags | kSettlementFlagAbandoned ) & ~kSettlementFlagSupplied;
				n.daysSinceLastSupply += deltaDays;

				const float siegeMul = underSiege ? 1.5f : 1.0f;
				n.prosperity01 =
					std::max( 0.0f, n.prosperity01 - sc.prosperityDecayRatePerDay * siegeMul * deltaDays );

				const float graceFactor = ( n.daysSinceLastSupply >= sc.abandonmentGraceDays ) ? 1.0f : 0.40f;
				n.decayWeathering01 = std::min(
					1.0f, n.decayWeathering01 + sc.weatheringGrowthRatePerDay * graceFactor * siegeMul * deltaDays );
			}

			n.populationScore = std::clamp( n.prosperity01, 0.0f, 1.0f ) * 100.0f;

			// Stage state machine strictly driven by config thresholds.
			if ( ( n.flags & kSettlementFlagAbandoned ) != 0u ) {
				if ( n.decayWeathering01 >= sc.overgrownDecayWeatheringThreshold ) {
					if ( n.peakProsperity01 >= sc.scoutFireProsperityThreshold ) {
						n.stage = kCampOvergrownDecay;
						n.flags |= kSettlementFlagReclaimed;
					} else {
						n.stage = kCampAbandonedRuins;
					}
				} else if ( n.prosperity01 >= sc.fortifiedProsperityThreshold ) {
					n.stage = kCampFortifiedSettlement;
				} else if ( n.prosperity01 >= sc.outpostProsperityThreshold ) {
					n.stage = kCampOutpost;
				} else if ( n.prosperity01 >= sc.scoutFireProsperityThreshold ) {
					n.stage = kCampScoutFire;
				} else {
					n.stage = kCampAbandonedRuins;
				}
			} else {
				if ( n.prosperity01 >= sc.fortifiedProsperityThreshold ) {
					n.stage = kCampFortifiedSettlement;
				} else if ( n.prosperity01 >= sc.outpostProsperityThreshold ) {
					n.stage = kCampOutpost;
				} else if ( n.prosperity01 >= sc.scoutFireProsperityThreshold ) {
					n.stage = kCampScoutFire;
				} else {
					n.stage = kCampAbandonedRuins;
				}
			}
			n.activePropBudget = propBudgetForStage( n.stage );
		}
	}
};

} // namespace engine::world::openworld

// ============================================================================
// Metal 3.1 GPU Compute Engine (`#if defined(__OBJC__) && defined(__APPLE__)`)
//   - Pre-allocates UMA shared buffers once in init() (0 steady-state allocs)
//   - Zero-cost disabled path (0 VRAM bytes allocated when cfg.enabled == false)
//   - Strictly audits total VRAM <= cfg.desirePath.maxVramBudgetBytes (< 8 MiB!)
// ============================================================================
#if defined( __OBJC__ ) && defined( __APPLE__ )

namespace engine::world::openworld {

class DesirePathGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pApplyTraversals_ = nil;
	id<MTLComputePipelineState> pStepRegrowth_ = nil;

	id<MTLBuffer> bufCells_ = nil;
	id<MTLBuffer> bufStamps_ = nil;
	id<MTLBuffer> bufSettlements_ = nil;

	WorldDataLayersOfpaConfig cfg_{};
	uint64_t vramBytesAllocated_ = 0ull;
	uint32_t uploadedSettlements_ = 0u;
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
	DesirePathGpuEngine() = default;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const WorldDataLayersOfpaConfig& cfg ) {
		cfg_ = cfg;
		vramBytesAllocated_ = 0ull;
		uploadedSettlements_ = 0u;
		initialized_ = false;

		bufCells_ = nil;
		bufStamps_ = nil;
		bufSettlements_ = nil;
		pApplyTraversals_ = nil;
		pStepRegrowth_ = nil;

		// Zero-cost disabled path: allocate 0 GPU resources!
		if ( !cfg_.enabled ) {
			gpu_ = dev;
			queue_ = q;
			initialized_ = true;
			return;
		}

		requireOrThrow( dev != nil && q != nil && lib != nil,
						"DesirePathGpuEngine::init requires valid Metal device/queue/library" );
		const uint64_t estVram = cfg_.estimateGpuVramBytes();
		requireOrThrow( estVram <= uint64_t( cfg_.desirePath.maxVramBudgetBytes ),
						"DesirePathGpuEngine VRAM exceeds configured max_vram_budget_bytes" );

		gpu_ = dev;
		queue_ = q;
		pApplyTraversals_ = makePipeline( gpu_, lib, "desirePathApplyTraversals" );
		pStepRegrowth_ = makePipeline( gpu_, lib, "desirePathStepRegrowthAndTraction" );

		const MTLResourceOptions shrd = MTLResourceStorageModeShared;
		const size_t cellBytes =
			size_t( cfg_.desirePath.gridDim ) * size_t( cfg_.desirePath.gridDim ) * sizeof( DesirePathCellGpu );
		const size_t stampBytes = size_t( cfg_.desirePath.maxStampsPerStep ) * sizeof( TraversalStampGpu );
		const size_t settlementBytes =
			size_t( cfg_.settlements.maxSettlements ) * sizeof( DynamicSettlementNode );

		bufCells_ = [gpu_ newBufferWithLength:cellBytes options:shrd];
		bufStamps_ = [gpu_ newBufferWithLength:stampBytes options:shrd];
		bufSettlements_ = [gpu_ newBufferWithLength:settlementBytes options:shrd];

		requireOrThrow( bufCells_ && bufStamps_ && bufSettlements_,
						"DesirePathGpuEngine MTLBuffer allocation failed" );

		vramBytesAllocated_ = uint64_t( bufCells_.length ) + uint64_t( bufStamps_.length ) +
							  uint64_t( bufSettlements_.length );
		initialized_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] uint64_t vramBytesAllocated() const noexcept { return vramBytesAllocated_; }
	[[nodiscard]] const WorldDataLayersOfpaConfig& config() const noexcept { return cfg_; }

	void uploadCellsFromHost( const LivingWorldDesirePathAndCampEngine& host ) noexcept {
		if ( !isEnabled() || bufCells_ == nil ) {
			return;
		}
		const auto src = host.cells();
		const size_t maxCells = size_t( cfg_.desirePath.gridDim ) * size_t( cfg_.desirePath.gridDim );
		const size_t n = std::min( src.size(), maxCells );
		if ( n > 0u ) {
			std::memcpy( bufCells_.contents, src.data(), n * sizeof( DesirePathCellGpu ) );
		}
	}

	void uploadSettlementsFromHost( const LivingWorldDesirePathAndCampEngine& host ) noexcept {
		if ( !isEnabled() || bufSettlements_ == nil ) {
			return;
		}
		const auto src = host.settlements();
		const size_t n = std::min<size_t>( src.size(), cfg_.settlements.maxSettlements );
		uploadedSettlements_ = static_cast<uint32_t>( n );
		if ( n > 0u ) {
			std::memcpy( bufSettlements_.contents, src.data(), n * sizeof( DynamicSettlementNode ) );
		}
	}

	double dispatchApplyTraversals( DesirePathUniforms u, DesirePathPhysicsParams p,
									std::span<const TraversalStampGpu> stamps ) {
		if ( !isEnabled() || bufCells_ == nil || bufStamps_ == nil ) {
			return 0.0;
		}
		const uint32_t nStamps =
			static_cast<uint32_t>( std::min<size_t>( stamps.size(), cfg_.desirePath.maxStampsPerStep ) );
		if ( nStamps > 0u ) {
			std::memcpy( bufStamps_.contents, stamps.data(), nStamps * sizeof( TraversalStampGpu ) );
		}
		u.gridDim = cfg_.desirePath.gridDim;
		u.stampCount = nStamps;

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pApplyTraversals_];
			[enc setBuffer:bufCells_ offset:0 atIndex:0];
			[enc setBuffer:bufStamps_ offset:0 atIndex:1];
			[enc setBytes:&u length:sizeof( u ) atIndex:2];
			[enc setBytes:&p length:sizeof( p ) atIndex:3];
			const MTLSize grid = MTLSizeMake( u.gridDim, u.gridDim, 1u );
			const MTLSize tg = MTLSizeMake( std::min<uint32_t>( 8u, u.gridDim ),
											std::min<uint32_t>( 8u, u.gridDim ), 1u );
			[enc dispatchThreads:grid threadsPerThreadgroup:tg];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted, "desirePathApplyTraversals GPU failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	double dispatchStepRegrowthAndTraction( DesirePathUniforms u, DesirePathPhysicsParams p ) {
		if ( !isEnabled() || bufCells_ == nil ) {
			return 0.0;
		}
		u.gridDim = cfg_.desirePath.gridDim;

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pStepRegrowth_];
			[enc setBuffer:bufCells_ offset:0 atIndex:0];
			[enc setBytes:&u length:sizeof( u ) atIndex:1];
			[enc setBytes:&p length:sizeof( p ) atIndex:2];
			const MTLSize grid = MTLSizeMake( u.gridDim, u.gridDim, 1u );
			const MTLSize tg = MTLSizeMake( std::min<uint32_t>( 8u, u.gridDim ),
											std::min<uint32_t>( 8u, u.gridDim ), 1u );
			[enc dispatchThreads:grid threadsPerThreadgroup:tg];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"desirePathStepRegrowthAndTraction GPU failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	[[nodiscard]] std::span<const DesirePathCellGpu> cellsSpan() const noexcept {
		if ( !isEnabled() || bufCells_ == nil ) {
			return {};
		}
		const size_t n = size_t( cfg_.desirePath.gridDim ) * size_t( cfg_.desirePath.gridDim );
		return { static_cast<const DesirePathCellGpu*>( bufCells_.contents ), n };
	}

	[[nodiscard]] std::span<const DynamicSettlementNode> settlementsSpan() const noexcept {
		if ( !isEnabled() || bufSettlements_ == nil ) {
			return {};
		}
		return { static_cast<const DynamicSettlementNode*>( bufSettlements_.contents ), uploadedSettlements_ };
	}
};

} // namespace engine::world::openworld

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

#endif // ORRA_ENGINE_WORLD_OPENWORLD_WORLD_DATA_LAYERS_OFPA_AND_DESIRE_PATHS_HPP_INCLUDED
