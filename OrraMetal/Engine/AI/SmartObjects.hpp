#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Gameplay/GameplayFramework.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <span>
#include <type_traits>
#include <vector>

namespace engine::ai {

using engine::core::V3;

// ============================================================================
// Smart Objects & Living-World Activity Slots
//
// - Ruthlessly memory-compact Decima Resource/Instance split: 40-byte
//   SmartObjectSlotInstance + 12-byte atomic reservation + 8-byte spatial hash
//   = 60 bytes/slot total! Heavy GameplayTagBitset & WeatherSuitability live
//   once per deduplicated SmartObjectTemplate shared across hundreds of slots.
// - Spatial hash registry of world activity slots (benches, patrol posts,
//   shrines, doorways, rain shelters, lookout perches, campfires, stations).
// - O(1) GameplayTagBitset requirement/offer matching via GameplayFramework.
// - Weather & time-of-day suitability predicates (with 24h wrap-around and
//   storm-reactive shelter preference / exposed-slot eviction).
// - Lock-free atomic CAS claim / release / renew / expiration reservations
//   safe for concurrent 18-core parallel spatial search & claiming with 0
//   steady-state heap allocations.
// ============================================================================

inline constexpr uint32_t kSmartHashBuckets = 2048u;
inline constexpr uint32_t kSmartHashMask = kSmartHashBuckets - 1u;
inline constexpr uint32_t kInvalidSmartSlot = UINT32_MAX;

enum class SmartObjectKind : uint8_t {
	Generic = 0,
	Bench = 1,
	PatrolPost = 2,
	Shrine = 3,
	Doorway = 4,
	RainShelter = 5,
	LookoutPerch = 6,
	Campfire = 7,
	Workstation = 8,
};

[[nodiscard]] inline constexpr const char* smartObjectKindName( SmartObjectKind k ) noexcept {
	switch ( k ) {
		case SmartObjectKind::Generic:
			return "Generic";
		case SmartObjectKind::Bench:
			return "Bench";
		case SmartObjectKind::PatrolPost:
			return "PatrolPost";
		case SmartObjectKind::Shrine:
			return "Shrine";
		case SmartObjectKind::Doorway:
			return "Doorway";
		case SmartObjectKind::RainShelter:
			return "RainShelter";
		case SmartObjectKind::LookoutPerch:
			return "LookoutPerch";
		case SmartObjectKind::Campfire:
			return "Campfire";
		case SmartObjectKind::Workstation:
			return "Workstation";
	}
	return "Unknown";
}

enum class SmartObjectAction : uint8_t {
	Claimed = 0,
	Released = 1,
	Expired = 2,
	WeatherEvicted = 3,
};

struct SmartObjectEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t slotId = 0u;
	uint32_t agentId = 0u;
	SmartObjectKind kind = SmartObjectKind::Generic;
	SmartObjectAction action = SmartObjectAction::Claimed;
	uint16_t pad = 0u;
	float posM[3]{};
};
static_assert( std::is_trivially_copyable_v<SmartObjectEvent> );

struct SmartObjectsConfig {
	uint32_t maxSlots = 2048u;
	float spatialCellSizeM = 12.0f;
	float defaultClaimDurationSec = 15.0f;
	float distancePenaltyPerMeter = 0.04f;
	float stormShelterThreshold = 0.40f;
	float stormShelterBonus = 3.0f;
	float exposedRainPenalty = 2.5f;
	uint32_t parallelMinRequests = 16u;

	[[nodiscard]] static engine::core::ConfigResult<SmartObjectsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SmartObjectsConfig cfg{};
		cfg.maxSlots = r.requireUint( "max_slots", 16u, 1048576u );
		cfg.spatialCellSizeM = r.requireFloat( "spatial_cell_size_m", 1.0f, 512.0f );
		cfg.defaultClaimDurationSec = r.requireFloat( "default_claim_duration_sec", 0.5f, 86400.0f );
		cfg.distancePenaltyPerMeter = r.requireFloat( "distance_penalty_per_meter", 0.0f, 5.0f );
		cfg.stormShelterThreshold = r.requireFloat( "storm_shelter_threshold", 0.05f, 1.0f );
		cfg.stormShelterBonus = r.requireFloat( "storm_shelter_bonus", 0.0f, 20.0f );
		cfg.exposedRainPenalty = r.requireFloat( "exposed_rain_penalty", 0.0f, 20.0f );
		cfg.parallelMinRequests = r.requireUint( "parallel_min_requests", 1u, 65536u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SmartObjectsConfig>( std::move( st ).error() );
		return engine::core::configOk<SmartObjectsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SmartObjectsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SmartObjectsConfig>( "AI/SmartObjects" );
	}
};

struct SlotTransform {
	V3 posM{};
	V3 forwardM{ 1.f, 0.f, 0.f };
	float yawRad = 0.0f;
};

struct SmartObjectEnvironment {
	float rainIntensity01 = 0.0f;
	float windSpeedMps = 0.0f;
	float timeOfDayHours = 12.0f;
	bool stormActive = false;

	[[nodiscard]] static SmartObjectEnvironment
	fromWeatherEvent( const engine::events::WeatherTransitionEvent& ev ) noexcept {
		const float wx = ev.windMps[0];
		const float wy = ev.windMps[1];
		const float wz = ev.windMps[2];
		return SmartObjectEnvironment{
			std::clamp( ev.rainIntensity, 0.0f, 1.0f ),
			std::sqrt( wx * wx + wy * wy + wz * wz ),
			ev.timeOfDayHours,
			ev.stormActive != 0u || ev.rainIntensity >= 0.45f,
		};
	}
};

struct WeatherSuitability {
	float minRainIntensity = 0.0f;
	float maxRainIntensity = 1.0f;
	float minTimeOfDayHours = 0.0f;
	float maxTimeOfDayHours = 24.0f;
	float windToleranceMps = 30.0f;
	float rainDesirabilityBonus = 0.0f;
	bool isSheltered = false;

	[[nodiscard]] bool isSuitable( const SmartObjectEnvironment& env ) const noexcept {
		const float rain = std::clamp( env.rainIntensity01, 0.0f, 1.0f );
		if ( rain < minRainIntensity || rain > maxRainIntensity )
			return false;
		if ( env.windSpeedMps > windToleranceMps )
			return false;
		float tod = std::fmod( env.timeOfDayHours, 24.0f );
		if ( tod < 0.0f )
			tod += 24.0f;
		if ( minTimeOfDayHours <= maxTimeOfDayHours ) {
			if ( tod < minTimeOfDayHours || tod > maxTimeOfDayHours )
				return false;
		} else {
			if ( tod < minTimeOfDayHours && tod > maxTimeOfDayHours )
				return false;
		}
		return true;
	}
	[[nodiscard]] friend bool operator==( const WeatherSuitability&,
										  const WeatherSuitability& ) noexcept = default;
};

// Shared immutable smart-object definition (deduplicated once per object type!).
struct SmartObjectTemplate {
	engine::gameplay::TagBitset offeredTags{};
	engine::gameplay::TagBitset requiredUserTags{};
	engine::gameplay::TagBitset blockedUserTags{};
	WeatherSuitability suitability{};
	float baseDesirability = 1.0f;
	float defaultDurationSec = 15.0f;
	SmartObjectKind kind = SmartObjectKind::Generic;
	uint8_t pad[3]{};

	[[nodiscard]] bool operator==( const SmartObjectTemplate& o ) const noexcept {
		return offeredTags == o.offeredTags && requiredUserTags == o.requiredUserTags &&
			   blockedUserTags == o.blockedUserTags && suitability == o.suitability &&
			   baseDesirability == o.baseDesirability && defaultDurationSec == o.defaultDurationSec &&
			   kind == o.kind;
	}
};

// Authoring descriptor passed to SmartObjectRegistry::addSlot().
struct SmartObjectSlotDesc {
	uint32_t slotId = 0u;
	uint32_t objectId = 0u;
	SmartObjectKind kind = SmartObjectKind::Generic;
	SlotTransform entryTransform{};
	SlotTransform activityTransform{};
	SlotTransform exitTransform{};
	engine::gameplay::TagBitset offeredTags{};
	engine::gameplay::TagBitset requiredUserTags{};
	engine::gameplay::TagBitset blockedUserTags{};
	WeatherSuitability suitability{};
	float baseDesirability = 1.0f;
	float defaultDurationSec = 15.0f;
	bool enabled = true;
};

// Ultra-compact 40-byte world slot instance referencing a shared SmartObjectTemplate!
struct SmartObjectSlotInstance {
	uint32_t slotId = 0u;
	uint32_t objectId = 0u;
	float activityPosRaw[3]{};
	int16_t entryOffCm[3]{}; // relative cm offset from activityPos (+-327 m)
	int16_t exitOffCm[3]{};
	int16_t activityYawQ13 = 0; // yaw radians * 8192
	uint16_t templateIdx = 0u;
	uint8_t enabled = 1u;
	uint8_t pad[3]{};

	[[nodiscard]] V3 activityPosM() const noexcept {
		return V3{ activityPosRaw[0], activityPosRaw[1], activityPosRaw[2] };
	}
	[[nodiscard]] V3 entryPosM() const noexcept {
		return activityPosM() + V3{ float( entryOffCm[0] ) * 0.01f, float( entryOffCm[1] ) * 0.01f,
									float( entryOffCm[2] ) * 0.01f };
	}
	[[nodiscard]] V3 exitPosM() const noexcept {
		return activityPosM() + V3{ float( exitOffCm[0] ) * 0.01f, float( exitOffCm[1] ) * 0.01f,
									float( exitOffCm[2] ) * 0.01f };
	}
	[[nodiscard]] float activityYawRad() const noexcept { return float( activityYawQ13 ) * ( 1.0f / 8192.0f ); }
	[[nodiscard]] V3 activityForwardM() const noexcept {
		const float y = activityYawRad();
		return V3{ std::cos( y ), std::sin( y ), 0.0f };
	}
};
static_assert( sizeof( SmartObjectSlotInstance ) == 40u );
static_assert( std::is_trivially_copyable_v<SmartObjectSlotInstance> );

struct SmartObjectQuery {
	uint32_t agentId = 0u;
	V3 originM{};
	float searchRadiusM = 35.0f;
	engine::gameplay::TagBitset requiredSlotTags{};
	engine::gameplay::TagBitset userTags{};
	SmartObjectKind preferredKind = SmartObjectKind::Generic;
	float preferredKindBonus = 0.0f;
	bool requireSheltered = false;
	float claimDurationSec = 0.0f;
};

struct SmartObjectClaimHandle {
	uint32_t slotIndex = kInvalidSmartSlot;
	uint32_t slotId = 0u;
	uint32_t generation = 0u;
	float score = -1e9f;
	bool valid = false;

	explicit operator bool() const noexcept { return valid && slotIndex != kInvalidSmartSlot; }
};

class SmartObjectRegistry {
	static uint64_t packOwnerExpiry( uint32_t ownerAgentId, float expiresAtSec ) noexcept {
		uint32_t expBits = 0u;
		std::memcpy( &expBits, &expiresAtSec, sizeof( expBits ) );
		return uint64_t( ownerAgentId ) | ( uint64_t( expBits ) << 32u );
	}
	static uint32_t unpackOwner( uint64_t packed ) noexcept {
		return static_cast<uint32_t>( packed & 0xFFFFFFFFull );
	}
	static float unpackExpiry( uint64_t packed ) noexcept {
		const uint32_t expBits = static_cast<uint32_t>( packed >> 32u );
		float f = 0.0f;
		std::memcpy( &f, &expBits, sizeof( f ) );
		return f;
	}

	SmartObjectsConfig cfg_{};
	std::vector<SmartObjectTemplate> templates_{}; // Shared deduplicated slot templates!
	std::vector<SmartObjectSlotInstance> slots_{};
	// Single-atomic 64-bit (ownerAgentId | expiresAtSecBits) + 32-bit generation (12 B/slot total -> 60
	// B/slot!).
	std::unique_ptr<std::atomic<uint64_t>[]> ownerAndExpiry_{};
	std::unique_ptr<std::atomic<uint32_t>[]> generations_{};
	uint32_t reservationCap_ = 0u;
	uint32_t nextSlotId_ = 1u;

	std::array<int32_t, kSmartHashBuckets> bucketHead_{};
	std::vector<int32_t> slotNext_{};
	std::vector<int16_t> slotCellX_{};
	std::vector<int16_t> slotCellY_{};

	static uint32_t hashCell( int32_t cx, int32_t cy ) noexcept {
		return ( static_cast<uint32_t>( cx ) * 73856093u ^ static_cast<uint32_t>( cy ) * 19349663u ) &
			   kSmartHashMask;
	}

	float scoreSlot( uint32_t idx, const SmartObjectQuery& q, const SmartObjectEnvironment& env,
					 float distM ) const noexcept {
		const auto& tpl = templates_[slots_[idx].templateIdx];
		float sc = tpl.baseDesirability - distM * cfg_.distancePenaltyPerMeter;

		const float rain = std::clamp( env.rainIntensity01, 0.0f, 1.0f );
		sc += tpl.suitability.rainDesirabilityBonus * rain;

		const bool stormy = env.stormActive || rain >= cfg_.stormShelterThreshold;
		if ( stormy ) {
			if ( tpl.suitability.isSheltered || tpl.kind == SmartObjectKind::RainShelter )
				sc += cfg_.stormShelterBonus * std::max( rain, 0.5f );
			else
				sc -= cfg_.exposedRainPenalty * std::max( rain, 0.5f );
		}

		if ( q.preferredKind != SmartObjectKind::Generic && tpl.kind == q.preferredKind )
			sc += q.preferredKindBonus;

		return sc;
	}

	bool matchesPredicate( uint32_t idx, const SmartObjectQuery& q, const SmartObjectEnvironment& env,
						   bool allowOwnClaim ) const noexcept {
		const auto& s = slots_[idx];
		if ( !s.enabled )
			return false;
		const auto& tpl = templates_[s.templateIdx];
		if ( q.requireSheltered && !tpl.suitability.isSheltered && tpl.kind != SmartObjectKind::RainShelter )
			return false;
		if ( !q.requiredSlotTags.empty() && !tpl.offeredTags.containsAll( q.requiredSlotTags ) )
			return false;
		if ( !tpl.requiredUserTags.empty() && !q.userTags.containsAll( tpl.requiredUserTags ) )
			return false;
		if ( !tpl.blockedUserTags.empty() && q.userTags.intersects( tpl.blockedUserTags ) )
			return false;
		if ( !tpl.suitability.isSuitable( env ) )
			return false;
		const uint32_t owner = unpackOwner( ownerAndExpiry_[idx].load( std::memory_order_acquire ) );
		if ( owner != 0u && !( allowOwnClaim && owner == q.agentId ) )
			return false;
		return true;
	}

public:
	explicit SmartObjectRegistry( const SmartObjectsConfig& cfg = {} ) : cfg_( cfg ) {
		bucketHead_.fill( -1 );
		reservationCap_ = cfg_.maxSlots;
		ownerAndExpiry_ = std::make_unique<std::atomic<uint64_t>[]>( reservationCap_ );
		generations_ = std::make_unique<std::atomic<uint32_t>[]>( reservationCap_ );
		for ( uint32_t i = 0u; i < reservationCap_; ++i ) {
			ownerAndExpiry_[i].store( 0ull, std::memory_order_relaxed );
			generations_[i].store( 1u, std::memory_order_relaxed );
		}
		templates_.reserve( 32u );
		slots_.reserve( reservationCap_ );
		slotNext_.reserve( reservationCap_ );
		slotCellX_.reserve( reservationCap_ );
		slotCellY_.reserve( reservationCap_ );
	}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<SmartObjectEvent>();
		bus.registerEvent<engine::events::WeatherTransitionEvent>();
	}

	const SmartObjectsConfig& config() const noexcept { return cfg_; }

	uint16_t registerTemplate( const SmartObjectTemplate& tpl ) {
		for ( uint16_t i = 0u; i < static_cast<uint16_t>( templates_.size() ); ++i ) {
			if ( templates_[i] == tpl )
				return i;
		}
		const uint16_t idx = static_cast<uint16_t>( templates_.size() );
		templates_.push_back( tpl );
		return idx;
	}

	uint32_t addSlot( const SmartObjectSlotDesc& desc ) {
		if ( slots_.size() >= reservationCap_ )
			return kInvalidSmartSlot;

		SmartObjectTemplate tpl{};
		tpl.offeredTags = desc.offeredTags;
		tpl.requiredUserTags = desc.requiredUserTags;
		tpl.blockedUserTags = desc.blockedUserTags;
		tpl.suitability = desc.suitability;
		tpl.baseDesirability = desc.baseDesirability;
		tpl.defaultDurationSec = desc.defaultDurationSec;
		tpl.kind = desc.kind;
		const uint16_t tplIdx = registerTemplate( tpl );

		const uint32_t idx = static_cast<uint32_t>( slots_.size() );
		SmartObjectSlotInstance inst{};
		inst.slotId = desc.slotId != 0u ? desc.slotId : nextSlotId_++;
		nextSlotId_ = std::max( nextSlotId_, inst.slotId + 1u );
		inst.objectId = desc.objectId;
		const V3 aPos = desc.activityTransform.posM;
		inst.activityPosRaw[0] = aPos.x;
		inst.activityPosRaw[1] = aPos.y;
		inst.activityPosRaw[2] = aPos.z;
		const V3 eOff = desc.entryTransform.posM - aPos;
		const V3 xOff = desc.exitTransform.posM - aPos;
		inst.entryOffCm[0] =
			static_cast<int16_t>( std::clamp( std::lround( eOff.x * 100.0f ), -32767L, 32767L ) );
		inst.entryOffCm[1] =
			static_cast<int16_t>( std::clamp( std::lround( eOff.y * 100.0f ), -32767L, 32767L ) );
		inst.entryOffCm[2] =
			static_cast<int16_t>( std::clamp( std::lround( eOff.z * 100.0f ), -32767L, 32767L ) );
		inst.exitOffCm[0] =
			static_cast<int16_t>( std::clamp( std::lround( xOff.x * 100.0f ), -32767L, 32767L ) );
		inst.exitOffCm[1] =
			static_cast<int16_t>( std::clamp( std::lround( xOff.y * 100.0f ), -32767L, 32767L ) );
		inst.exitOffCm[2] =
			static_cast<int16_t>( std::clamp( std::lround( xOff.z * 100.0f ), -32767L, 32767L ) );
		inst.activityYawQ13 = static_cast<int16_t>(
			std::clamp( std::lround( desc.activityTransform.yawRad * 8192.0f ), -32767L, 32767L ) );
		inst.templateIdx = tplIdx;
		inst.enabled = desc.enabled ? 1u : 0u;
		slots_.push_back( inst );

		const float invCell = 1.0f / std::max( 1.0f, cfg_.spatialCellSizeM );
		const int32_t cx =
			static_cast<int32_t>( std::clamp( std::floor( aPos.x * invCell ), -32767.0f, 32767.0f ) );
		const int32_t cy =
			static_cast<int32_t>( std::clamp( std::floor( aPos.y * invCell ), -32767.0f, 32767.0f ) );
		const uint32_t b = hashCell( cx, cy );
		slotCellX_.push_back( static_cast<int16_t>( cx ) );
		slotCellY_.push_back( static_cast<int16_t>( cy ) );
		slotNext_.push_back( bucketHead_[b] );
		bucketHead_[b] = static_cast<int32_t>( idx );
		return idx;
	}

	SmartObjectClaimHandle
	tryClaim( uint32_t slotIdx, uint32_t agentId, float simTimeSec, float durationSec = 0.0f,
			  engine::events::EventBus* bus = nullptr, engine::events::SimTimeNs simTimeNs = 0u,
			  engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		SmartObjectClaimHandle out{};
		if ( slotIdx >= slots_.size() || agentId == 0u || !slots_[slotIdx].enabled )
			return out;

		const auto& tpl = templates_[slots_[slotIdx].templateIdx];
		const float dur = durationSec > 0.0f ? durationSec
											 : ( tpl.defaultDurationSec > 0.0f ? tpl.defaultDurationSec
																			   : cfg_.defaultClaimDurationSec );
		const uint64_t desired = packOwnerExpiry( agentId, simTimeSec + dur );

		auto& state = ownerAndExpiry_[slotIdx];
		uint64_t cur = state.load( std::memory_order_acquire );
		while ( unpackOwner( cur ) == 0u ) {
			if ( state.compare_exchange_weak( cur, desired, std::memory_order_acq_rel,
											  std::memory_order_acquire ) ) {
				const uint32_t gen = generations_[slotIdx].fetch_add( 1u, std::memory_order_acq_rel ) + 1u;

				out.slotIndex = slotIdx;
				out.slotId = slots_[slotIdx].slotId;
				out.generation = gen;
				out.valid = true;

				if ( bus != nullptr ) {
					const V3 p = slots_[slotIdx].activityPosM();
					(void)bus->tryPublish<SmartObjectEvent>( simTimeNs, sourceDomain,
															 SmartObjectEvent{ slots_[slotIdx].slotId,
																			   agentId,
																			   tpl.kind,
																			   SmartObjectAction::Claimed,
																			   0u,
																			   { p.x, p.y, p.z } } );
				}
				return out;
			}
		}
		return out;
	}

	bool renew( uint32_t slotIdx, uint32_t agentId, float simTimeSec, float extraDurationSec ) noexcept {
		if ( slotIdx >= slots_.size() || agentId == 0u )
			return false;
		const uint64_t desired = packOwnerExpiry( agentId, simTimeSec + std::max( 0.1f, extraDurationSec ) );
		auto& state = ownerAndExpiry_[slotIdx];
		uint64_t cur = state.load( std::memory_order_acquire );
		while ( unpackOwner( cur ) == agentId ) {
			if ( state.compare_exchange_weak( cur, desired, std::memory_order_acq_rel,
											  std::memory_order_acquire ) ) {
				return true;
			}
		}
		return false;
	}

	bool release( uint32_t slotIdx, uint32_t agentId, engine::events::EventBus* bus = nullptr,
				  engine::events::SimTimeNs simTimeNs = 0u,
				  engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		if ( slotIdx >= slots_.size() || agentId == 0u )
			return false;
		auto& state = ownerAndExpiry_[slotIdx];
		uint64_t cur = state.load( std::memory_order_acquire );
		while ( unpackOwner( cur ) == agentId ) {
			if ( state.compare_exchange_weak( cur, 0ull, std::memory_order_acq_rel,
											  std::memory_order_acquire ) ) {
				if ( bus != nullptr ) {
					const auto& tpl = templates_[slots_[slotIdx].templateIdx];
					const V3 p = slots_[slotIdx].activityPosM();
					(void)bus->tryPublish<SmartObjectEvent>( simTimeNs, sourceDomain,
															 SmartObjectEvent{ slots_[slotIdx].slotId,
																			   agentId,
																			   tpl.kind,
																			   SmartObjectAction::Released,
																			   0u,
																			   { p.x, p.y, p.z } } );
				}
				return true;
			}
		}
		return false;
	}

	SmartObjectClaimHandle findBestSlot( const SmartObjectQuery& q,
										 const SmartObjectEnvironment& env ) const noexcept {
		SmartObjectClaimHandle best{};
		if ( slots_.empty() || q.searchRadiusM <= 0.0f )
			return best;

		const float invCell = 1.0f / std::max( 1.0f, cfg_.spatialCellSizeM );
		const float rSq = q.searchRadiusM * q.searchRadiusM;
		const int32_t minCx = static_cast<int32_t>( std::floor( ( q.originM.x - q.searchRadiusM ) * invCell ) );
		const int32_t maxCx = static_cast<int32_t>( std::floor( ( q.originM.x + q.searchRadiusM ) * invCell ) );
		const int32_t minCy = static_cast<int32_t>( std::floor( ( q.originM.y - q.searchRadiusM ) * invCell ) );
		const int32_t maxCy = static_cast<int32_t>( std::floor( ( q.originM.y + q.searchRadiusM ) * invCell ) );

		for ( int32_t cy = minCy; cy <= maxCy; ++cy ) {
			for ( int32_t cx = minCx; cx <= maxCx; ++cx ) {
				int32_t idx = bucketHead_[hashCell( cx, cy )];
				while ( idx >= 0 ) {
					const uint32_t uIdx = static_cast<uint32_t>( idx );
					idx = slotNext_[uIdx];
					if ( int32_t( slotCellX_[uIdx] ) != cx || int32_t( slotCellY_[uIdx] ) != cy )
						continue;
					const V3 diff = slots_[uIdx].activityPosM() - q.originM;
					const float d2 = simd_length_squared( diff );
					if ( d2 > rSq )
						continue;
					if ( !matchesPredicate( uIdx, q, env, false ) )
						continue;
					const float sc = scoreSlot( uIdx, q, env, std::sqrt( d2 ) );
					if ( !best.valid || sc > best.score ||
						 ( sc == best.score && slots_[uIdx].slotId < best.slotId ) ) {
						best.slotIndex = uIdx;
						best.slotId = slots_[uIdx].slotId;
						best.score = sc;
						best.valid = true;
					}
				}
			}
		}
		return best;
	}

	SmartObjectClaimHandle
	findAndClaimBestSlot( const SmartObjectQuery& q, const SmartObjectEnvironment& env, float simTimeSec,
						  engine::events::EventBus* bus = nullptr, engine::events::SimTimeNs simTimeNs = 0u,
						  engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		const size_t maxAttempts = slots_.size() * 2u + 64u;
		for ( size_t attempt = 0u; attempt < maxAttempts; ++attempt ) {
			const SmartObjectClaimHandle best = findBestSlot( q, env );
			if ( !best.valid )
				return {};
			SmartObjectClaimHandle claimed = tryClaim( best.slotIndex, q.agentId, simTimeSec,
													   q.claimDurationSec, bus, simTimeNs, sourceDomain );
			if ( claimed.valid ) {
				claimed.score = best.score;
				return claimed;
			}
		}
		return {};
	}

	void findAndClaimBatchParallel( std::span<const SmartObjectQuery> queries,
									const SmartObjectEnvironment& env, float simTimeSec,
									std::span<SmartObjectClaimHandle> outClaims,
									uint32_t maxThreads = 0u ) noexcept {
		const size_t n = std::min( queries.size(), outClaims.size() );
		if ( n == 0u )
			return;
		const uint32_t effThreads = ( n >= cfg_.parallelMinRequests ) ? maxThreads : 1u;
		if ( effThreads == 1u ) {
			for ( size_t i = 0u; i < n; ++i )
				outClaims[i] = findAndClaimBestSlot( queries[i], env, simTimeSec );
			return;
		}
		// Phase 1 (parallel, read-only, 0 allocs): score best initial candidate slot per query.
		engine::core::allCoreTeam().parallelForDeterministic(
			n, [&]( size_t i ) noexcept { outClaims[i] = findBestSlot( queries[i], env ); }, effThreads );
		// Phase 2 (deterministic index order, 0 allocs): commit uncontended candidates in O(1),
		// re-querying only when an earlier request j < i claimed the same slot (exact 1T == 18T!).
		for ( size_t i = 0u; i < n; ++i ) {
			const SmartObjectClaimHandle cand = outClaims[i];
			if ( !cand.valid )
				continue;
			SmartObjectClaimHandle claimed =
				tryClaim( cand.slotIndex, queries[i].agentId, simTimeSec, queries[i].claimDurationSec );
			if ( claimed.valid ) {
				claimed.score = cand.score;
				outClaims[i] = claimed;
			} else {
				outClaims[i] = findAndClaimBestSlot( queries[i], env, simTimeSec );
			}
		}
	}

	uint32_t tickExpirations( float simTimeSec, engine::events::EventBus* bus = nullptr,
							  engine::events::SimTimeNs simTimeNs = 0u,
							  engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		uint32_t expired = 0u;
		uint16_t order = 0u;
		for ( size_t i = 0u; i < slots_.size(); ++i ) {
			auto& state = ownerAndExpiry_[i];
			uint64_t cur = state.load( std::memory_order_acquire );
			while ( true ) {
				const uint32_t owner = unpackOwner( cur );
				if ( owner == 0u || simTimeSec < unpackExpiry( cur ) )
					break;
				if ( state.compare_exchange_weak( cur, 0ull, std::memory_order_acq_rel,
												  std::memory_order_acquire ) ) {
					++expired;
					if ( bus != nullptr ) {
						const auto& tpl = templates_[slots_[i].templateIdx];
						const V3 p = slots_[i].activityPosM();
						(void)bus->tryPublish<SmartObjectEvent>( simTimeNs, sourceDomain,
																 SmartObjectEvent{ slots_[i].slotId,
																				   owner,
																				   tpl.kind,
																				   SmartObjectAction::Expired,
																				   0u,
																				   { p.x, p.y, p.z } },
																 {}, order++ );
					}
					break;
				}
			}
		}
		return expired;
	}

	uint32_t
	tickWeatherInvalidation( const SmartObjectEnvironment& env, engine::events::EventBus* bus = nullptr,
							 engine::events::SimTimeNs simTimeNs = 0u,
							 engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		uint32_t evicted = 0u;
		uint16_t order = 0u;
		for ( size_t i = 0u; i < slots_.size(); ++i ) {
			const auto& tpl = templates_[slots_[i].templateIdx];
			if ( tpl.suitability.isSuitable( env ) )
				continue;
			auto& state = ownerAndExpiry_[i];
			uint64_t cur = state.load( std::memory_order_acquire );
			while ( true ) {
				const uint32_t owner = unpackOwner( cur );
				if ( owner == 0u )
					break;
				if ( state.compare_exchange_weak( cur, 0ull, std::memory_order_acq_rel,
												  std::memory_order_acquire ) ) {
					++evicted;
					if ( bus != nullptr ) {
						const V3 p = slots_[i].activityPosM();
						(void)bus->tryPublish<SmartObjectEvent>(
							simTimeNs, sourceDomain,
							SmartObjectEvent{ slots_[i].slotId,
											  owner,
											  tpl.kind,
											  SmartObjectAction::WeatherEvicted,
											  0u,
											  { p.x, p.y, p.z } },
							{}, order++ );
					}
					break;
				}
			}
		}
		return evicted;
	}

	static constexpr size_t bytesPerSlot() noexcept {
		return sizeof( SmartObjectSlotInstance ) + sizeof( std::atomic<uint64_t> ) +
			   sizeof( std::atomic<uint32_t> ) + sizeof( int32_t ) + sizeof( int16_t ) * 2u;
	}

	size_t memoryFootprintBytes() const noexcept {
		return sizeof( SmartObjectRegistry ) + templates_.capacity() * sizeof( SmartObjectTemplate ) +
			   reservationCap_ * ( sizeof( std::atomic<uint64_t> ) + sizeof( std::atomic<uint32_t> ) ) +
			   slots_.capacity() *
				   ( sizeof( SmartObjectSlotInstance ) + sizeof( int32_t ) + sizeof( int16_t ) * 2u );
	}

	size_t slotCount() const noexcept { return slots_.size(); }
	size_t templateCount() const noexcept { return templates_.size(); }
	const SmartObjectSlotInstance& slot( uint32_t idx ) const noexcept { return slots_[idx]; }
	SmartObjectSlotInstance& slot( uint32_t idx ) noexcept { return slots_[idx]; }
	const SmartObjectTemplate& templateOf( uint32_t slotIdx ) const noexcept {
		return templates_[slots_[slotIdx].templateIdx];
	}
	SmartObjectKind kindOf( uint32_t slotIdx ) const noexcept { return templateOf( slotIdx ).kind; }
	uint32_t ownerOf( uint32_t idx ) const noexcept {
		return idx < slots_.size() ? unpackOwner( ownerAndExpiry_[idx].load( std::memory_order_acquire ) ) : 0u;
	}
	bool isClaimed( uint32_t idx ) const noexcept { return ownerOf( idx ) != 0u; }
	std::span<const SmartObjectSlotInstance> slots() const noexcept { return slots_; }
};

} // namespace engine::ai
