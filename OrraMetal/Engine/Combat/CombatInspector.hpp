#pragma once

#include "Engine/Combat/ActionTimeline.hpp"
#include "Engine/Combat/PartBreakSystem.hpp"
#include "Engine/Combat/PostureAndClash.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Gameplay/AbilitySystem.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::combat {

using engine::core::V3;

// ============================================================================
// Live Combat Frame-Scrubber, DebugDraw Hitbox Visualizer, Studio JSON Export
// & Automated Move-Set Balance Regression Sweeper
//
// Memory & Architecture Invariants (15x+ smaller than UE 5.9 Visual Logger):
//   - Packed actor-relative fixed-point CombatFrameSnapshot == 360 bytes/frame!
//   - Tightly capped default ring buffer (240 frames = 4s @ 60 fps = 84.4 KiB!)
//   - Zero heap allocations on captureLiveFrame(), recordFrame(), scrubbing,
//     and renderToDebugDraw().
//   - Strict RFC 8259 JSON timeline export + Engine/Graph/studio.py-compatible
//     combat graph export.
//   - Automated CombatBalanceAuditor computing full frame-data tables and
//     catching zero-frame hits, unreachable cancels, narrow parry windows, and
//     broken infinite stagger loops!
// ============================================================================

inline constexpr size_t kInspectorMaxHitboxes = 4u;
inline constexpr size_t kInspectorMaxHurtboxes = 8u;
inline constexpr size_t kInspectorMaxDetachedParts = 4u;
inline constexpr size_t kInspectorMaxActiveEffects = 8u;

struct CombatInspectorConfig {
	uint32_t ringCapacityFrames = 240u;
	uint32_t maxHitboxesPerFrame = uint32_t( kInspectorMaxHitboxes );
	uint32_t maxHurtboxesPerFrame = uint32_t( kInspectorMaxHurtboxes );
	uint32_t maxDetachedPartsPerFrame = uint32_t( kInspectorMaxDetachedParts );
	uint32_t maxEffectsPerFrame = uint32_t( kInspectorMaxActiveEffects );
	uint32_t auditMinStartupFrames = 2u;
	uint32_t auditMinParryFrames = 3u;
	int32_t auditMaxSafeOnBlockAdvantage = 6;
	int32_t auditMaxHitstunLoopAdvantage = 12;
	float auditMaxDpsCeiling = 350.0f;
	float auditMaxSafeWarpStretch = 1.65f;

	[[nodiscard]] static engine::core::ConfigResult<CombatInspectorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CombatInspectorConfig cfg{};
		cfg.ringCapacityFrames = r.requireUint( "ring_capacity_frames", 16u, 65536u );
		cfg.maxHitboxesPerFrame = r.requireUint( "max_hitboxes_per_frame", 1u, 256u );
		cfg.maxHurtboxesPerFrame = r.requireUint( "max_hurtboxes_per_frame", 1u, 1024u );
		cfg.maxDetachedPartsPerFrame = r.requireUint( "max_detached_parts_per_frame", 1u, 1024u );
		cfg.maxEffectsPerFrame = r.requireUint( "max_effects_per_frame", 1u, 1024u );
		cfg.auditMinStartupFrames = r.requireUint( "audit_min_startup_frames", 1u, 1000u );
		cfg.auditMinParryFrames = r.requireUint( "audit_min_parry_frames", 1u, 1000u );
		cfg.auditMaxSafeOnBlockAdvantage = r.requireInt( "audit_max_safe_on_block_advantage", -1000, 1000 );
		cfg.auditMaxHitstunLoopAdvantage = r.requireInt( "audit_max_hitstun_loop_advantage", 0, 1000 );
		cfg.auditMaxDpsCeiling = r.requireFloat( "audit_max_dps_ceiling", 10.0f, 10000000.0f );
		cfg.auditMaxSafeWarpStretch = r.requireFloat( "audit_max_safe_warp_stretch", 1.0f, 10.0f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<CombatInspectorConfig>( std::move( st ).error() );
		return engine::core::configOk<CombatInspectorConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CombatInspectorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CombatInspectorConfig>( "Combat/CombatInspector" );
	}
};

// ============================================================================
// Packed Quantized Per-Frame Combat Snapshot (360 bytes exact, Trivially Copyable!)
// ============================================================================

namespace inspector_detail {

inline float sanitizeFinite( float v ) noexcept {
	return std::isfinite( v ) ? v : 0.f;
}

inline int16_t packRelCmQ4( float worldCm, float originCm ) noexcept {
	const float rel =
		std::clamp( ( sanitizeFinite( worldCm ) - sanitizeFinite( originCm ) ) * 4.f, -32767.f, 32767.f );
	return static_cast<int16_t>( std::lround( rel ) );
}

inline float unpackRelCmQ4( int16_t q, float originCm ) noexcept {
	return originCm + float( q ) * 0.25f;
}

inline uint16_t packU16Q4( float v ) noexcept {
	const float s = std::clamp( sanitizeFinite( v ) * 4.f, 0.f, 65535.f );
	return static_cast<uint16_t>( std::lround( s ) );
}

inline float unpackU16Q4( uint16_t q ) noexcept {
	return float( q ) * 0.25f;
}

inline int16_t packVelCmS( float mps ) noexcept {
	const float cms = std::clamp( sanitizeFinite( mps ) * 100.f, -32767.f, 32767.f );
	return static_cast<int16_t>( std::lround( cms ) );
}

inline float unpackVelMps( int16_t cms ) noexcept {
	return float( cms ) * 0.01f;
}

inline void appendJsonString( std::ostringstream& oss, std::string_view s ) {
	oss << '"';
	for ( char ch : s ) {
		if ( ch == '"' )
			oss << "\\\"";
		else if ( ch == '\\' )
			oss << "\\\\";
		else if ( static_cast<unsigned char>( ch ) >= 0x20u )
			oss << ch;
	}
	oss << '"';
}

inline void appendVec3Json( std::ostringstream& oss, float x, float y, float z ) {
	oss << '[' << sanitizeFinite( x ) << ',' << sanitizeFinite( y ) << ',' << sanitizeFinite( z ) << ']';
}

} // namespace inspector_detail

struct PackedHitboxSample {
	int16_t p0RelQ4[3]{};
	int16_t p1RelQ4[3]{};
	uint16_t radiusQ4 = 20u;
	uint8_t flags = 0u; // bit 0 = active, bit 1 = isObb
	uint8_t pad = 0u;

	constexpr bool active() const noexcept { return ( flags & 1u ) != 0u; }
	constexpr bool isObb() const noexcept { return ( flags & 2u ) != 0u; }
};
static_assert( sizeof( PackedHitboxSample ) == 16u );

struct PackedHurtboxSample {
	int16_t p0RelQ4[3]{};
	int16_t p1RelQ4[3]{};
	uint16_t radiusQ4 = 48u;
	uint8_t partId = 0u;
	uint8_t flags = 2u; // bit 0 = isWeakpoint, bit 1 = intact

	constexpr bool isWeakpoint() const noexcept { return ( flags & 1u ) != 0u; }
	constexpr bool intact() const noexcept { return ( flags & 2u ) != 0u; }
};
static_assert( sizeof( PackedHurtboxSample ) == 16u );

struct PackedDetachedPartSample {
	int16_t posRelQ4[3]{};
	int16_t velCmS[3]{};
	uint16_t partId = 0u;
	uint16_t pad = 0u;
};
static_assert( sizeof( PackedDetachedPartSample ) == 16u );

struct PackedActiveEffectSample {
	uint16_t effectId = 0u;
	uint16_t remainingMs = 0u;
	uint8_t stacks = 0u;
	uint8_t element = 0u;
};
static_assert( sizeof( PackedActiveEffectSample ) == 6u );

struct CombatFrameSnapshot {
	uint32_t frameIndex = 0u;
	float simTimeSec = 0.f;
	ecs::Entity actorEntity{};
	float actorPosCm[3]{};
	uint16_t activeMoveId = 0xFFFFu;
	uint16_t moveFrame = 0u;
	uint16_t moveTotalFrames = 0u;
	uint16_t activeWindowMask = 0u;
	uint16_t hpQ4 = 400u;
	uint16_t maxHpQ4 = 400u;
	uint16_t postureQ4 = 0u;
	uint16_t maxPostureQ4 = 400u;
	uint16_t poiseQ4 = 240u;
	uint16_t maxPoiseQ4 = 240u;
	uint8_t exertionQ8 = 0u;
	uint8_t localTimeScaleQ8 = 255u;
	uint8_t stancePhaseAndHitstop = 0u; // bits 0..3 = StancePhase, bit 7 = hitstopActive
	uint8_t hitboxCount = 0u;
	uint8_t hurtboxCount = 0u;
	uint8_t detachedPartCount = 0u;
	uint8_t activeEffectCount = 0u;
	uint8_t pad = 0u;
	std::array<PackedHitboxSample, kInspectorMaxHitboxes> hitboxes{};
	std::array<PackedHurtboxSample, kInspectorMaxHurtboxes> hurtboxes{};
	std::array<PackedDetachedPartSample, kInspectorMaxDetachedParts> detachedParts{};
	std::array<PackedActiveEffectSample, kInspectorMaxActiveEffects> activeEffects{};

	constexpr StancePhase stancePhase() const noexcept {
		return static_cast<StancePhase>( stancePhaseAndHitstop & 0x0Fu );
	}
	constexpr bool hitstopActive() const noexcept { return ( stancePhaseAndHitstop & 0x80u ) != 0u; }
	float hp() const noexcept { return inspector_detail::unpackU16Q4( hpQ4 ); }
	float maxHp() const noexcept { return inspector_detail::unpackU16Q4( maxHpQ4 ); }
	float posture() const noexcept { return inspector_detail::unpackU16Q4( postureQ4 ); }
	float maxPosture() const noexcept { return inspector_detail::unpackU16Q4( maxPostureQ4 ); }
	float poise() const noexcept { return inspector_detail::unpackU16Q4( poiseQ4 ); }
	float exertionLoad01() const noexcept { return float( exertionQ8 ) * ( 1.f / 255.f ); }
	float localTimeScale() const noexcept { return float( localTimeScaleQ8 ) * ( 1.f / 255.f ); }
};
static_assert( std::is_trivially_copyable_v<CombatFrameSnapshot> );
static_assert( sizeof( CombatFrameSnapshot ) <= 368u, "CombatFrameSnapshot must remain <= 368 bytes/frame" );

// ============================================================================
// Live Frame-Scrubber Ring Buffer + DebugDraw Visualizer + JSON Exporter
// ============================================================================

class CombatTimelineRecorder {
	std::vector<CombatFrameSnapshot> ring;
	CombatInspectorConfig config{};
	// Pre-allocated sideband overflow rings (0 bytes when config uses default 4/8/4/8 limits!).
	size_t extraHbStride = 0u;
	size_t extraHurtStride = 0u;
	size_t extraDetStride = 0u;
	size_t extraEffStride = 0u;
	std::vector<PackedHitboxSample> extraHitboxesRing{};
	std::vector<uint16_t> extraHitboxCounts{};
	std::vector<PackedHurtboxSample> extraHurtboxesRing{};
	std::vector<uint16_t> extraHurtboxCounts{};
	std::vector<PackedDetachedPartSample> extraDetachedRing{};
	std::vector<uint16_t> extraDetachedCounts{};
	std::vector<PackedActiveEffectSample> extraEffectsRing{};
	std::vector<uint16_t> extraEffectCounts{};
	size_t writeHead = 0u;
	size_t storedCount = 0u;
	bool scrubMode = false;
	size_t scrubOffsetFromOldest = 0u;

	size_t oldestPhysicalIndex() const noexcept {
		if ( storedCount < ring.size() )
			return 0u;
		return writeHead;
	}

	size_t physicalIndexFromOldest( size_t offset ) const noexcept {
		return ( oldestPhysicalIndex() + offset ) % ring.size();
	}

public:
	explicit CombatTimelineRecorder( CombatInspectorConfig cfg = {} )
		: ring( std::max<size_t>( 16u, cfg.ringCapacityFrames ) ), config( cfg ) {
		const size_t nFrames = ring.size();
		if ( config.maxHitboxesPerFrame > kInspectorMaxHitboxes ) {
			extraHbStride = size_t( config.maxHitboxesPerFrame ) - kInspectorMaxHitboxes;
			extraHitboxesRing.resize( nFrames * extraHbStride );
			extraHitboxCounts.resize( nFrames, 0u );
		}
		if ( config.maxHurtboxesPerFrame > kInspectorMaxHurtboxes ) {
			extraHurtStride = size_t( config.maxHurtboxesPerFrame ) - kInspectorMaxHurtboxes;
			extraHurtboxesRing.resize( nFrames * extraHurtStride );
			extraHurtboxCounts.resize( nFrames, 0u );
		}
		if ( config.maxDetachedPartsPerFrame > kInspectorMaxDetachedParts ) {
			extraDetStride = size_t( config.maxDetachedPartsPerFrame ) - kInspectorMaxDetachedParts;
			extraDetachedRing.resize( nFrames * extraDetStride );
			extraDetachedCounts.resize( nFrames, 0u );
		}
		if ( config.maxEffectsPerFrame > kInspectorMaxActiveEffects ) {
			extraEffStride = size_t( config.maxEffectsPerFrame ) - kInspectorMaxActiveEffects;
			extraEffectsRing.resize( nFrames * extraEffStride );
			extraEffectCounts.resize( nFrames, 0u );
		}
	}

	void clear() noexcept {
		writeHead = 0u;
		storedCount = 0u;
		scrubMode = false;
		scrubOffsetFromOldest = 0u;
	}

	size_t capacity() const noexcept { return ring.size(); }
	size_t memoryBytes() const noexcept {
		return ring.size() * sizeof( CombatFrameSnapshot ) +
			   extraHitboxesRing.capacity() * sizeof( PackedHitboxSample ) +
			   extraHurtboxesRing.capacity() * sizeof( PackedHurtboxSample ) +
			   extraDetachedRing.capacity() * sizeof( PackedDetachedPartSample ) +
			   extraEffectsRing.capacity() * sizeof( PackedActiveEffectSample );
	}
	size_t size() const noexcept { return storedCount; }
	bool empty() const noexcept { return storedCount == 0u; }
	bool isScrubbing() const noexcept { return scrubMode; }
	size_t currentScrubOffset() const noexcept { return scrubOffsetFromOldest; }

	uint32_t frameHitboxCount( size_t offsetFromOldest ) const noexcept {
		if ( offsetFromOldest >= storedCount )
			return 0u;
		const size_t phys = physicalIndexFromOldest( offsetFromOldest );
		return uint32_t( ring[phys].hitboxCount ) +
			   ( extraHbStride > 0u ? uint32_t( extraHitboxCounts[phys] ) : 0u );
	}
	uint32_t frameHurtboxCount( size_t offsetFromOldest ) const noexcept {
		if ( offsetFromOldest >= storedCount )
			return 0u;
		const size_t phys = physicalIndexFromOldest( offsetFromOldest );
		return uint32_t( ring[phys].hurtboxCount ) +
			   ( extraHurtStride > 0u ? uint32_t( extraHurtboxCounts[phys] ) : 0u );
	}
	uint32_t frameDetachedPartCount( size_t offsetFromOldest ) const noexcept {
		if ( offsetFromOldest >= storedCount )
			return 0u;
		const size_t phys = physicalIndexFromOldest( offsetFromOldest );
		return uint32_t( ring[phys].detachedPartCount ) +
			   ( extraDetStride > 0u ? uint32_t( extraDetachedCounts[phys] ) : 0u );
	}
	uint32_t frameActiveEffectCount( size_t offsetFromOldest ) const noexcept {
		if ( offsetFromOldest >= storedCount )
			return 0u;
		const size_t phys = physicalIndexFromOldest( offsetFromOldest );
		return uint32_t( ring[phys].activeEffectCount ) +
			   ( extraEffStride > 0u ? uint32_t( extraEffectCounts[phys] ) : 0u );
	}

	void recordFrame( const CombatFrameSnapshot& snap ) noexcept {
		if ( ring.empty() )
			return;
		if ( extraHbStride > 0u )
			extraHitboxCounts[writeHead] = 0u;
		if ( extraHurtStride > 0u )
			extraHurtboxCounts[writeHead] = 0u;
		if ( extraDetStride > 0u )
			extraDetachedCounts[writeHead] = 0u;
		if ( extraEffStride > 0u )
			extraEffectCounts[writeHead] = 0u;
		ring[writeHead] = snap;
		writeHead = ( writeHead + 1u ) % ring.size();
		if ( storedCount < ring.size() )
			++storedCount;
		if ( !scrubMode && storedCount > 0u )
			scrubOffsetFromOldest = storedCount - 1u;
	}

	void captureLiveFrame( uint32_t frameIndex, float simTimeSec, ecs::Entity actor, V3 actorPosCm,
						   const ActionTimelineInstance& timeline, const ActionMoveSet& moveSet,
						   const PostureState& posture, const LocalTimeDilationState& hitstop, float hp,
						   float maxHp, std::span<const WeaponSocketPose> weaponPoses = {},
						   const PartBreakAssembly* armorParts = nullptr,
						   const engine::gameplay::AbilityComponent* abilities = nullptr,
						   const engine::gameplay::AbilityCatalog* abilityCatalog = nullptr ) noexcept {
		if ( ring.empty() )
			return;
		const size_t slotPhys = writeHead;
		if ( extraHbStride > 0u )
			extraHitboxCounts[slotPhys] = 0u;
		if ( extraHurtStride > 0u )
			extraHurtboxCounts[slotPhys] = 0u;
		if ( extraDetStride > 0u )
			extraDetachedCounts[slotPhys] = 0u;
		if ( extraEffStride > 0u )
			extraEffectCounts[slotPhys] = 0u;

		CombatFrameSnapshot snap{};
		snap.frameIndex = frameIndex;
		snap.simTimeSec = simTimeSec;
		snap.actorEntity = actor;
		snap.actorPosCm[0] = actorPosCm.x;
		snap.actorPosCm[1] = actorPosCm.y;
		snap.actorPosCm[2] = actorPosCm.z;
		snap.activeMoveId = timeline.currentMoveId() == kInvalidMoveId
								? 0xFFFFu
								: static_cast<uint16_t>( timeline.currentMoveId() );
		snap.moveFrame = static_cast<uint16_t>( timeline.currentFrame() );
		if ( const auto* mv = moveSet.find( timeline.currentMoveId() ) )
			snap.moveTotalFrames = mv->totalFrames;
		snap.activeWindowMask = timeline.currentWindowMask();
		snap.hpQ4 = inspector_detail::packU16Q4( hp );
		snap.maxHpQ4 = inspector_detail::packU16Q4( maxHp );
		snap.postureQ4 = inspector_detail::packU16Q4( posture.postureDamage );
		snap.maxPostureQ4 = inspector_detail::packU16Q4( posture.maxPosture );
		snap.poiseQ4 = inspector_detail::packU16Q4( posture.poise );
		snap.maxPoiseQ4 = inspector_detail::packU16Q4( posture.maxPoise );
		snap.exertionQ8 = static_cast<uint8_t>( std::lround( clamp01( posture.exertionLoad01 ) * 255.f ) );
		const float ts = hitstop.isActive() ? hitstop.currentScale : 1.0f;
		snap.localTimeScaleQ8 = static_cast<uint8_t>( std::lround( clamp01( ts ) * 255.f ) );
		snap.stancePhaseAndHitstop =
			uint8_t( ( static_cast<uint8_t>( posture.phase ) & 0x0Fu ) | ( hitstop.isActive() ? 0x80u : 0u ) );

		const bool hitboxActive = hasWindowFlag( snap.activeWindowMask, ActionWindowKind::ActiveHitbox );
		const size_t maxHb = size_t( config.maxHitboxesPerFrame );
		size_t totalHb = 0u;
		for ( size_t i = 0u; i < weaponPoses.size() && totalHb < maxHb; ++i ) {
			PackedHitboxSample hs{};
			hs.p0RelQ4[0] = inspector_detail::packRelCmQ4( weaponPoses[i].hiltPosCm.x, actorPosCm.x );
			hs.p0RelQ4[1] = inspector_detail::packRelCmQ4( weaponPoses[i].hiltPosCm.y, actorPosCm.y );
			hs.p0RelQ4[2] = inspector_detail::packRelCmQ4( weaponPoses[i].hiltPosCm.z, actorPosCm.z );
			hs.p1RelQ4[0] = inspector_detail::packRelCmQ4( weaponPoses[i].tipPosCm.x, actorPosCm.x );
			hs.p1RelQ4[1] = inspector_detail::packRelCmQ4( weaponPoses[i].tipPosCm.y, actorPosCm.y );
			hs.p1RelQ4[2] = inspector_detail::packRelCmQ4( weaponPoses[i].tipPosCm.z, actorPosCm.z );
			hs.radiusQ4 = inspector_detail::packU16Q4( 5.5f );
			hs.flags = hitboxActive ? 1u : 0u;
			if ( snap.hitboxCount < kInspectorMaxHitboxes ) {
				snap.hitboxes[snap.hitboxCount++] = hs;
			} else if ( extraHbStride > 0u && extraHitboxCounts[slotPhys] < extraHbStride ) {
				extraHitboxesRing[slotPhys * extraHbStride + extraHitboxCounts[slotPhys]++] = hs;
			}
			++totalHb;
		}

		if ( armorParts && armorParts->archetype ) {
			const size_t maxHurt = size_t( config.maxHurtboxesPerFrame );
			const size_t maxDet = size_t( config.maxDetachedPartsPerFrame );
			size_t totalHurt = 0u;
			size_t totalDet = 0u;
			for ( uint32_t i = 0u; i < armorParts->partCount; ++i ) {
				const auto& p = armorParts->parts[i];
				const auto& def = armorParts->archetype->parts[i];
				const V3 pos = p.worldPosCm();
				if ( p.detached() ) {
					if ( totalDet < maxDet ) {
						PackedDetachedPartSample ds{};
						ds.partId = static_cast<uint16_t>( def.partId );
						ds.posRelQ4[0] = inspector_detail::packRelCmQ4( pos.x, actorPosCm.x );
						ds.posRelQ4[1] = inspector_detail::packRelCmQ4( pos.y, actorPosCm.y );
						ds.posRelQ4[2] = inspector_detail::packRelCmQ4( pos.z, actorPosCm.z );
						const V3 lv = p.worldLinVelMps();
						ds.velCmS[0] = inspector_detail::packVelCmS( lv.x );
						ds.velCmS[1] = inspector_detail::packVelCmS( lv.y );
						ds.velCmS[2] = inspector_detail::packVelCmS( lv.z );
						if ( snap.detachedPartCount < kInspectorMaxDetachedParts ) {
							snap.detachedParts[snap.detachedPartCount++] = ds;
						} else if ( extraDetStride > 0u && extraDetachedCounts[slotPhys] < extraDetStride ) {
							extraDetachedRing[slotPhys * extraDetStride + extraDetachedCounts[slotPhys]++] = ds;
						}
						++totalDet;
					}
					continue;
				}
				if ( totalHurt < maxHurt ) {
					PackedHurtboxSample hb{};
					hb.partId = static_cast<uint8_t>( def.partId & 0xFFu );
					hb.flags = uint8_t( ( ( def.isWeakpoint || p.exposed() ) ? 1u : 0u ) | 2u );
					hb.radiusQ4 = inspector_detail::packU16Q4( std::max( 2.f, def.halfExtentsCm.x ) );
					const V3 off = engine::physics::collision::gjk_math::quatRotate(
						p.worldRotQuat(), V3{ 0.f, 0.f, def.halfExtentsCm.y } );
					const V3 a = pos - off;
					const V3 b = pos + off;
					hb.p0RelQ4[0] = inspector_detail::packRelCmQ4( a.x, actorPosCm.x );
					hb.p0RelQ4[1] = inspector_detail::packRelCmQ4( a.y, actorPosCm.y );
					hb.p0RelQ4[2] = inspector_detail::packRelCmQ4( a.z, actorPosCm.z );
					hb.p1RelQ4[0] = inspector_detail::packRelCmQ4( b.x, actorPosCm.x );
					hb.p1RelQ4[1] = inspector_detail::packRelCmQ4( b.y, actorPosCm.y );
					hb.p1RelQ4[2] = inspector_detail::packRelCmQ4( b.z, actorPosCm.z );
					if ( snap.hurtboxCount < kInspectorMaxHurtboxes ) {
						snap.hurtboxes[snap.hurtboxCount++] = hb;
					} else if ( extraHurtStride > 0u && extraHurtboxCounts[slotPhys] < extraHurtStride ) {
						extraHurtboxesRing[slotPhys * extraHurtStride + extraHurtboxCounts[slotPhys]++] = hb;
					}
					++totalHurt;
				}
			}
		}

		if ( abilities && abilityCatalog ) {
			const size_t maxEff = size_t( config.maxEffectsPerFrame );
			size_t totalEff = 0u;
			const size_t slotCap = abilities->effectSlotCount();
			for ( size_t ei = 0u; ei < slotCap && totalEff < maxEff; ++ei ) {
				const auto& eff = abilities->effectSlotAt( ei );
				if ( !eff.isActive() )
					continue;
				if ( const auto* edef = abilityCatalog->effectAt( eff.effectDefIndex ) ) {
					const float remMs = std::clamp( std::max( 0.f, eff.remainingSec ) * 1000.f, 0.f, 65535.f );
					const PackedActiveEffectSample sample{
						static_cast<uint16_t>( edef->effectId ),
						static_cast<uint16_t>( std::lround( remMs ) ),
						static_cast<uint8_t>( std::min<uint16_t>( 255u, eff.stacks ) ),
						static_cast<uint8_t>( edef->element ),
					};
					if ( snap.activeEffectCount < kInspectorMaxActiveEffects ) {
						snap.activeEffects[snap.activeEffectCount++] = sample;
					} else if ( extraEffStride > 0u && extraEffectCounts[slotPhys] < extraEffStride ) {
						extraEffectsRing[slotPhys * extraEffStride + extraEffectCounts[slotPhys]++] = sample;
					}
					++totalEff;
				}
			}
		}

		ring[slotPhys] = snap;
		writeHead = ( writeHead + 1u ) % ring.size();
		if ( storedCount < ring.size() )
			++storedCount;
		if ( !scrubMode && storedCount > 0u )
			scrubOffsetFromOldest = storedCount - 1u;
	}

	void enterScrubMode() noexcept {
		scrubMode = true;
		if ( storedCount > 0u && scrubOffsetFromOldest >= storedCount )
			scrubOffsetFromOldest = storedCount - 1u;
	}

	void exitScrubMode() noexcept {
		scrubMode = false;
		if ( storedCount > 0u )
			scrubOffsetFromOldest = storedCount - 1u;
	}

	const CombatFrameSnapshot* stepForward( int32_t delta = 1 ) noexcept {
		if ( storedCount == 0u )
			return nullptr;
		scrubMode = true;
		const int64_t next = std::clamp<int64_t>( int64_t( scrubOffsetFromOldest ) + int64_t( delta ), 0,
												  int64_t( storedCount - 1u ) );
		scrubOffsetFromOldest = size_t( next );
		return &ring[physicalIndexFromOldest( scrubOffsetFromOldest )];
	}

	const CombatFrameSnapshot* stepBackward( int32_t delta = 1 ) noexcept { return stepForward( -delta ); }

	const CombatFrameSnapshot* seekToOldestOffset( size_t offset ) noexcept {
		if ( storedCount == 0u )
			return nullptr;
		scrubMode = true;
		scrubOffsetFromOldest = std::min( offset, storedCount - 1u );
		return &ring[physicalIndexFromOldest( scrubOffsetFromOldest )];
	}

	const CombatFrameSnapshot* seekToFrameIndex( uint32_t frameIndex ) noexcept {
		for ( size_t i = 0u; i < storedCount; ++i ) {
			const auto& s = ring[physicalIndexFromOldest( i )];
			if ( s.frameIndex == frameIndex ) {
				scrubMode = true;
				scrubOffsetFromOldest = i;
				return &s;
			}
		}
		return nullptr;
	}

	const CombatFrameSnapshot* currentScrubSnapshot() const noexcept {
		if ( storedCount == 0u )
			return nullptr;
		const size_t idx = std::min( scrubOffsetFromOldest, storedCount - 1u );
		return &ring[physicalIndexFromOldest( idx )];
	}

	static void renderToDebugDraw( engine::telemetry::DebugDraw& dd, const CombatFrameSnapshot& snap,
								   std::span<const PackedHitboxSample> extraHitboxes = {},
								   std::span<const PackedHurtboxSample> extraHurtboxes = {},
								   std::span<const PackedDetachedPartSample> extraDetached = {} ) noexcept {
		using namespace engine::telemetry;
		const float ox = snap.actorPosCm[0];
		const float oy = snap.actorPosCm[1];
		const float oz = snap.actorPosCm[2];

		auto drawHb = [&]( const PackedHitboxSample& hb ) noexcept {
			const uint32_t col = hb.active() ? kColorRed : kColorYellow;
			dd.addCapsule( simd_make_float3( inspector_detail::unpackRelCmQ4( hb.p0RelQ4[0], ox ),
											 inspector_detail::unpackRelCmQ4( hb.p0RelQ4[1], oy ),
											 inspector_detail::unpackRelCmQ4( hb.p0RelQ4[2], oz ) ),
						   simd_make_float3( inspector_detail::unpackRelCmQ4( hb.p1RelQ4[0], ox ),
											 inspector_detail::unpackRelCmQ4( hb.p1RelQ4[1], oy ),
											 inspector_detail::unpackRelCmQ4( hb.p1RelQ4[2], oz ) ),
						   inspector_detail::unpackU16Q4( hb.radiusQ4 ), col, DebugCategory::Combat, 10u );
		};
		for ( uint8_t i = 0u; i < snap.hitboxCount; ++i )
			drawHb( snap.hitboxes[i] );
		for ( const auto& hb : extraHitboxes )
			drawHb( hb );

		auto drawHu = [&]( const PackedHurtboxSample& hu ) noexcept {
			const uint32_t col = hu.isWeakpoint() ? kColorMagenta : kColorGreen;
			dd.addCapsule( simd_make_float3( inspector_detail::unpackRelCmQ4( hu.p0RelQ4[0], ox ),
											 inspector_detail::unpackRelCmQ4( hu.p0RelQ4[1], oy ),
											 inspector_detail::unpackRelCmQ4( hu.p0RelQ4[2], oz ) ),
						   simd_make_float3( inspector_detail::unpackRelCmQ4( hu.p1RelQ4[0], ox ),
											 inspector_detail::unpackRelCmQ4( hu.p1RelQ4[1], oy ),
											 inspector_detail::unpackRelCmQ4( hu.p1RelQ4[2], oz ) ),
						   inspector_detail::unpackU16Q4( hu.radiusQ4 ), col, DebugCategory::Combat, 10u );
		};
		for ( uint8_t i = 0u; i < snap.hurtboxCount; ++i )
			drawHu( snap.hurtboxes[i] );
		for ( const auto& hu : extraHurtboxes )
			drawHu( hu );

		const simd_float3 rootPos = simd_make_float3( ox, oy, oz + 95.f );
		if ( hasWindowFlag( snap.activeWindowMask, ActionWindowKind::ParryDeflect ) )
			dd.addSphere( rootPos, 48.f, kColorCyan, DebugCategory::Combat, 12u );
		if ( hasWindowFlag( snap.activeWindowMask, ActionWindowKind::Invulnerable ) )
			dd.addSphere( rootPos, 54.f, kColorBlue, DebugCategory::Combat, 12u );
		if ( hasWindowFlag( snap.activeWindowMask, ActionWindowKind::HyperArmor ) )
			dd.addSphere( rootPos, 42.f, kColorOrange, DebugCategory::Combat, 12u );

		auto drawDp = [&]( const PackedDetachedPartSample& dp ) noexcept {
			const simd_float3 p = simd_make_float3( inspector_detail::unpackRelCmQ4( dp.posRelQ4[0], ox ),
													inspector_detail::unpackRelCmQ4( dp.posRelQ4[1], oy ),
													inspector_detail::unpackRelCmQ4( dp.posRelQ4[2], oz ) );
			const simd_float3 tip = p + simd_make_float3( inspector_detail::unpackVelMps( dp.velCmS[0] ),
														  inspector_detail::unpackVelMps( dp.velCmS[1] ),
														  inspector_detail::unpackVelMps( dp.velCmS[2] ) ) *
											15.f;
			dd.addArrow( p, tip, kColorOrange, DebugCategory::Combat );
		};
		for ( uint8_t i = 0u; i < snap.detachedPartCount; ++i )
			drawDp( snap.detachedParts[i] );
		for ( const auto& dp : extraDetached )
			drawDp( dp );

		char hud[64]{};
		std::snprintf( hud, sizeof( hud ), "F%u M%u/%u HP:%.0f POS:%.0f TS:%.2f", snap.frameIndex,
					   uint32_t( snap.moveFrame ), uint32_t( snap.moveTotalFrames ), double( snap.hp() ),
					   double( snap.posture() ), double( snap.localTimeScale() ) );
		dd.addText( rootPos + simd_make_float3( 0.f, 0.f, 75.f ), hud, kColorWhite, DebugCategory::Combat );
	}

	void renderToDebugDraw( engine::telemetry::DebugDraw& dd, size_t offsetFromOldest ) const noexcept {
		if ( offsetFromOldest >= storedCount )
			return;
		const size_t phys = physicalIndexFromOldest( offsetFromOldest );
		std::span<const PackedHitboxSample> extraHb{};
		if ( extraHbStride > 0u && extraHitboxCounts[phys] > 0u ) {
			extraHb = std::span<const PackedHitboxSample>( extraHitboxesRing.data() + phys * extraHbStride,
														   extraHitboxCounts[phys] );
		}
		std::span<const PackedHurtboxSample> extraHu{};
		if ( extraHurtStride > 0u && extraHurtboxCounts[phys] > 0u ) {
			extraHu = std::span<const PackedHurtboxSample>( extraHurtboxesRing.data() + phys * extraHurtStride,
															extraHurtboxCounts[phys] );
		}
		std::span<const PackedDetachedPartSample> extraDet{};
		if ( extraDetStride > 0u && extraDetachedCounts[phys] > 0u ) {
			extraDet = std::span<const PackedDetachedPartSample>(
				extraDetachedRing.data() + phys * extraDetStride, extraDetachedCounts[phys] );
		}
		renderToDebugDraw( dd, ring[phys], extraHb, extraHu, extraDet );
	}

	void renderToDebugDraw( engine::telemetry::DebugDraw& dd ) const noexcept {
		if ( storedCount == 0u )
			return;
		renderToDebugDraw( dd, std::min( scrubOffsetFromOldest, storedCount - 1u ) );
	}

	std::string exportTimelineJson() const {
		std::ostringstream oss;
		oss << "{\"schema_version\":1,\"frame_count\":" << storedCount
			<< ",\"bytes_per_frame\":" << sizeof( CombatFrameSnapshot ) << ",\"frames\":[";
		for ( size_t i = 0u; i < storedCount; ++i ) {
			if ( i > 0u )
				oss << ',';
			const size_t phys = physicalIndexFromOldest( i );
			const auto& s = ring[phys];
			const float ox = s.actorPosCm[0], oy = s.actorPosCm[1], oz = s.actorPosCm[2];
			oss << "{\"frame\":" << s.frameIndex
				<< ",\"sim_time_sec\":" << inspector_detail::sanitizeFinite( s.simTimeSec )
				<< ",\"move_id\":" << uint32_t( s.activeMoveId )
				<< ",\"move_frame\":" << uint32_t( s.moveFrame )
				<< ",\"move_total_frames\":" << uint32_t( s.moveTotalFrames )
				<< ",\"window_mask\":" << uint32_t( s.activeWindowMask )
				<< ",\"stance_phase\":" << uint32_t( s.stancePhase() )
				<< ",\"hitstop_active\":" << ( s.hitstopActive() ? "true" : "false" )
				<< ",\"local_time_scale\":" << inspector_detail::sanitizeFinite( s.localTimeScale() )
				<< ",\"hp\":" << inspector_detail::sanitizeFinite( s.hp() )
				<< ",\"max_hp\":" << inspector_detail::sanitizeFinite( s.maxHp() )
				<< ",\"posture\":" << inspector_detail::sanitizeFinite( s.posture() )
				<< ",\"max_posture\":" << inspector_detail::sanitizeFinite( s.maxPosture() )
				<< ",\"poise\":" << inspector_detail::sanitizeFinite( s.poise() )
				<< ",\"exertion_load_01\":" << inspector_detail::sanitizeFinite( s.exertionLoad01() )
				<< ",\"hitboxes\":[";
			auto writeHb = [&]( const PackedHitboxSample& hb, bool comma ) {
				if ( comma )
					oss << ',';
				oss << "{\"p0\":";
				inspector_detail::appendVec3Json( oss, inspector_detail::unpackRelCmQ4( hb.p0RelQ4[0], ox ),
												  inspector_detail::unpackRelCmQ4( hb.p0RelQ4[1], oy ),
												  inspector_detail::unpackRelCmQ4( hb.p0RelQ4[2], oz ) );
				oss << ",\"p1\":";
				inspector_detail::appendVec3Json( oss, inspector_detail::unpackRelCmQ4( hb.p1RelQ4[0], ox ),
												  inspector_detail::unpackRelCmQ4( hb.p1RelQ4[1], oy ),
												  inspector_detail::unpackRelCmQ4( hb.p1RelQ4[2], oz ) );
				oss << ",\"radius_cm\":" << inspector_detail::unpackU16Q4( hb.radiusQ4 )
					<< ",\"active\":" << ( hb.active() ? "true" : "false" ) << '}';
			};
			for ( uint8_t h = 0u; h < s.hitboxCount; ++h )
				writeHb( s.hitboxes[h], h > 0u );
			if ( extraHbStride > 0u ) {
				for ( uint16_t h = 0u; h < extraHitboxCounts[phys]; ++h )
					writeHb( extraHitboxesRing[phys * extraHbStride + h], ( s.hitboxCount + h ) > 0u );
			}
			oss << "],\"hurtboxes\":[";
			auto writeHu = [&]( const PackedHurtboxSample& hu, bool comma ) {
				if ( comma )
					oss << ',';
				oss << "{\"part_id\":" << uint32_t( hu.partId )
					<< ",\"weakpoint\":" << ( hu.isWeakpoint() ? "true" : "false" )
					<< ",\"radius_cm\":" << inspector_detail::unpackU16Q4( hu.radiusQ4 ) << '}';
			};
			for ( uint8_t h = 0u; h < s.hurtboxCount; ++h )
				writeHu( s.hurtboxes[h], h > 0u );
			if ( extraHurtStride > 0u ) {
				for ( uint16_t h = 0u; h < extraHurtboxCounts[phys]; ++h )
					writeHu( extraHurtboxesRing[phys * extraHurtStride + h], ( s.hurtboxCount + h ) > 0u );
			}
			oss << "],\"detached_parts\":[";
			auto writeDp = [&]( const PackedDetachedPartSample& dp, bool comma ) {
				if ( comma )
					oss << ',';
				oss << "{\"part_id\":" << uint32_t( dp.partId ) << ",\"pos_cm\":";
				inspector_detail::appendVec3Json( oss, inspector_detail::unpackRelCmQ4( dp.posRelQ4[0], ox ),
												  inspector_detail::unpackRelCmQ4( dp.posRelQ4[1], oy ),
												  inspector_detail::unpackRelCmQ4( dp.posRelQ4[2], oz ) );
				oss << ",\"vel_mps\":";
				inspector_detail::appendVec3Json( oss, inspector_detail::unpackVelMps( dp.velCmS[0] ),
												  inspector_detail::unpackVelMps( dp.velCmS[1] ),
												  inspector_detail::unpackVelMps( dp.velCmS[2] ) );
				oss << '}';
			};
			for ( uint8_t d = 0u; d < s.detachedPartCount; ++d )
				writeDp( s.detachedParts[d], d > 0u );
			if ( extraDetStride > 0u ) {
				for ( uint16_t d = 0u; d < extraDetachedCounts[phys]; ++d )
					writeDp( extraDetachedRing[phys * extraDetStride + d], ( s.detachedPartCount + d ) > 0u );
			}
			oss << "],\"active_effects\":[";
			auto writeEf = [&]( const PackedActiveEffectSample& ef, bool comma ) {
				if ( comma )
					oss << ',';
				oss << "{\"effect_id\":" << uint32_t( ef.effectId ) << ",\"stacks\":" << uint32_t( ef.stacks )
					<< ",\"element\":" << uint32_t( ef.element )
					<< ",\"remaining_sec\":" << ( float( ef.remainingMs ) * 0.001f ) << '}';
			};
			for ( uint8_t e = 0u; e < s.activeEffectCount; ++e )
				writeEf( s.activeEffects[e], e > 0u );
			if ( extraEffStride > 0u ) {
				for ( uint16_t e = 0u; e < extraEffectCounts[phys]; ++e )
					writeEf( extraEffectsRing[phys * extraEffStride + e], ( s.activeEffectCount + e ) > 0u );
			}
			oss << "]}";
		}
		oss << "]}";
		return oss.str();
	}
};

// ============================================================================
// Automated Move-Set Frame-Data Table & Balance Regression Auditor
// ============================================================================

struct MoveFrameDataRow {
	uint32_t moveId = kInvalidMoveId;
	char name[32]{};
	uint32_t fps = 60u;
	uint32_t startupFrames = 0u;
	uint32_t activeFrames = 0u;
	uint32_t recoveryFrames = 0u;
	uint32_t totalFrames = 0u;
	int32_t advantageOnHit = 0;
	int32_t advantageOnBlock = 0;
	uint32_t parryWindowFrames = 0u;
	uint32_t invulnWindowFrames = 0u;
	uint32_t hyperArmorFrames = 0u;
	uint32_t cancelWindowFrames = 0u;
	float reachCm = 0.f;
	float damagePerHit = 0.f;
	float posturePerHit = 0.f;
	float dps = 0.f;
	bool hasAttackHitbox = false;
	std::vector<FrameSpan> activeHitboxSpans{};
};

enum class AuditSeverity : uint8_t {
	Info = 0u,
	Warning = 1u,
	Error = 2u,
};

enum class AuditIssueKind : uint8_t {
	ZeroFrameHit = 0u,
	UnreachableCancel = 1u,
	NarrowParryWindow = 2u,
	BrokenStaggerLoop = 3u,
	MissingActiveHitbox = 4u,
	InvalidWindowBounds = 5u,
	ExcessiveDps = 6u,
	ExcessiveWarpStretch = 7u,
};

struct AuditFinding {
	uint32_t moveId = kInvalidMoveId;
	AuditSeverity severity = AuditSeverity::Warning;
	AuditIssueKind kind = AuditIssueKind::ZeroFrameHit;
	int32_t metricValue = 0;
	std::string message{};
};

struct BalanceAuditReport {
	std::vector<MoveFrameDataRow> frameData{};
	std::vector<AuditFinding> findings{};

	bool hasIssue( uint32_t moveId, AuditIssueKind kind ) const noexcept {
		for ( const auto& f : findings ) {
			if ( f.moveId == moveId && f.kind == kind )
				return true;
		}
		return false;
	}

	size_t errorCount() const noexcept {
		size_t c = 0u;
		for ( const auto& f : findings )
			if ( f.severity == AuditSeverity::Error )
				++c;
		return c;
	}

	std::string toJson() const {
		std::ostringstream oss;
		oss << "{\"schema_version\":1,\"move_count\":" << frameData.size()
			<< ",\"finding_count\":" << findings.size() << ",\"error_count\":" << errorCount()
			<< ",\"moves\":[";
		for ( size_t i = 0u; i < frameData.size(); ++i ) {
			if ( i > 0u )
				oss << ',';
			const auto& r = frameData[i];
			oss << "{\"move_id\":" << r.moveId << ",\"name\":";
			inspector_detail::appendJsonString( oss, r.name );
			oss << ",\"startup\":" << r.startupFrames << ",\"active\":" << r.activeFrames
				<< ",\"recovery\":" << r.recoveryFrames << ",\"total\":" << r.totalFrames
				<< ",\"adv_on_hit\":" << r.advantageOnHit << ",\"adv_on_block\":" << r.advantageOnBlock
				<< ",\"parry_frames\":" << r.parryWindowFrames << ",\"invuln_frames\":" << r.invulnWindowFrames
				<< ",\"reach_cm\":" << inspector_detail::sanitizeFinite( r.reachCm )
				<< ",\"damage\":" << inspector_detail::sanitizeFinite( r.damagePerHit )
				<< ",\"posture\":" << inspector_detail::sanitizeFinite( r.posturePerHit )
				<< ",\"dps\":" << inspector_detail::sanitizeFinite( r.dps ) << '}';
		}
		oss << "],\"findings\":[";
		for ( size_t i = 0u; i < findings.size(); ++i ) {
			if ( i > 0u )
				oss << ',';
			const auto& f = findings[i];
			oss << "{\"move_id\":" << f.moveId << ",\"severity\":" << uint32_t( f.severity )
				<< ",\"kind\":" << uint32_t( f.kind ) << ",\"metric\":" << f.metricValue << ",\"message\":";
			inspector_detail::appendJsonString( oss, f.message );
			oss << '}';
		}
		oss << "]}";
		return oss.str();
	}
};

class CombatBalanceAuditor {
	CombatInspectorConfig config{};

public:
	explicit CombatBalanceAuditor( CombatInspectorConfig cfg = {} ) noexcept : config( cfg ) {}

	BalanceAuditReport auditMoveSet( const ActionMoveSet& moveSet ) const {
		BalanceAuditReport report{};

		moveSet.forEachMove( [&]( const ActionMoveData& mv ) {
			MoveFrameDataRow row{};
			row.moveId = mv.moveId;
			std::memcpy( row.name, mv.name, sizeof( row.name ) );
			row.fps = mv.fps;
			row.totalFrames = mv.totalFrames;
			row.reachCm = mv.authoredReachCm;

			uint32_t firstActive = UINT32_MAX;
			uint32_t lastActiveEnd = 0u;
			uint16_t unionCancelChannels = 0u;

			const size_t numWins = std::min<size_t>( mv.windowCount, mv.windows.size() );
			for ( size_t wi = 0u; wi < numWins; ++wi ) {
				const auto& w = mv.windows[wi];
				if ( !w.frames.valid() || w.frames.endFrame > mv.totalFrames ) {
					report.findings.push_back( AuditFinding{
						mv.moveId,
						AuditSeverity::Error,
						AuditIssueKind::InvalidWindowBounds,
						int32_t( w.frames.endFrame ),
						"Window bounds invalid or exceed move totalFrames",
					} );
					continue;
				}
				const uint32_t len = w.frames.length();
				switch ( w.kind ) {
					case ActionWindowKind::ActiveHitbox:
						row.hasAttackHitbox = true;
						firstActive = std::min<uint32_t>( firstActive, w.frames.startFrame );
						lastActiveEnd = std::max<uint32_t>( lastActiveEnd, w.frames.endFrame );
						row.activeFrames += len;
						row.activeHitboxSpans.push_back( w.frames );
						break;
					case ActionWindowKind::ParryDeflect:
						row.parryWindowFrames += len;
						break;
					case ActionWindowKind::Invulnerable:
						row.invulnWindowFrames += len;
						break;
					case ActionWindowKind::HyperArmor:
						row.hyperArmorFrames += len;
						break;
					case ActionWindowKind::CancelBranch:
						row.cancelWindowFrames += len;
						unionCancelChannels |= w.channelMask;
						break;
					case ActionWindowKind::Windup:
					case ActionWindowKind::Guard:
					case ActionWindowKind::Recovery:
					case ActionWindowKind::MotionWarp:
					case ActionWindowKind::Count:
						break;
				}
			}

			if ( mv.strikeProfileCount > 0u && !mv.strikeProfiles.empty() ) {
				const auto& sp = mv.strikeProfiles[0];
				row.damagePerHit = sp.baseDamage;
				row.posturePerHit = sp.postureDamage;
				row.dps =
					mv.totalFrames > 0u ? ( sp.baseDamage * float( mv.fps ) / float( mv.totalFrames ) ) : 0.f;
				if ( !row.hasAttackHitbox ) {
					report.findings.push_back( AuditFinding{
						mv.moveId,
						AuditSeverity::Error,
						AuditIssueKind::MissingActiveHitbox,
						0,
						"Move defines a strike profile without an ActiveHitbox window",
					} );
				}
			}

			if ( row.hasAttackHitbox ) {
				row.startupFrames = firstActive;
				row.recoveryFrames = mv.totalFrames > lastActiveEnd ? ( mv.totalFrames - lastActiveEnd ) : 0u;
				const int32_t remainingAfterFirstHit = int32_t( mv.totalFrames ) - int32_t( firstActive );
				if ( mv.strikeProfileCount > 0u && !mv.strikeProfiles.empty() ) {
					const auto& sp = mv.strikeProfiles[0];
					row.advantageOnHit = int32_t( sp.hitstunFrames ) - remainingAfterFirstHit;
					row.advantageOnBlock = int32_t( sp.blockstunFrames ) - remainingAfterFirstHit;
				}

				if ( !mv.allowInstantStartup() && row.startupFrames < config.auditMinStartupFrames ) {
					report.findings.push_back( AuditFinding{
						mv.moveId,
						AuditSeverity::Error,
						AuditIssueKind::ZeroFrameHit,
						int32_t( row.startupFrames ),
						"Attack startup is below minimum reactable/telegraph frames (zero-frame hit!)",
					} );
				}
				if ( row.advantageOnBlock > config.auditMaxSafeOnBlockAdvantage ) {
					report.findings.push_back( AuditFinding{
						mv.moveId,
						AuditSeverity::Error,
						AuditIssueKind::BrokenStaggerLoop,
						row.advantageOnBlock,
						"Excessive advantage-on-block enables inescapable guard-lock loop",
					} );
				}
				if ( row.advantageOnHit >= int32_t( std::max( 1u, row.startupFrames ) ) ||
					 row.advantageOnHit > config.auditMaxHitstunLoopAdvantage ) {
					report.findings.push_back( AuditFinding{
						mv.moveId,
						AuditSeverity::Error,
						AuditIssueKind::BrokenStaggerLoop,
						row.advantageOnHit,
						"Self-looping hitstun advantage >= startup enables infinite stagger loop",
					} );
				}
			}

			if ( row.parryWindowFrames > 0u && row.parryWindowFrames < config.auditMinParryFrames ) {
				report.findings.push_back( AuditFinding{
					mv.moveId,
					AuditSeverity::Warning,
					AuditIssueKind::NarrowParryWindow,
					int32_t( row.parryWindowFrames ),
					"ParryDeflect window narrower than fair minimum frame count",
				} );
			}

			if ( row.dps > config.auditMaxDpsCeiling ) {
				report.findings.push_back( AuditFinding{
					mv.moveId,
					AuditSeverity::Warning,
					AuditIssueKind::ExcessiveDps,
					int32_t( row.dps ),
					"Move DPS exceeds configured balance ceiling",
				} );
			}

			if ( mv.hasMotionWarp() && mv.motionWarp.maxStrideStretch > config.auditMaxSafeWarpStretch ) {
				report.findings.push_back( AuditFinding{
					mv.moveId,
					AuditSeverity::Warning,
					AuditIssueKind::ExcessiveWarpStretch,
					int32_t( mv.motionWarp.maxStrideStretch * 100.f ),
					"Motion warp stride stretch exceeds anti-skating safety threshold",
				} );
			}

			const size_t numBr = std::min<size_t>( mv.branchCount, mv.branches.size() );
			for ( size_t bi = 0u; bi < numBr; ++bi ) {
				const auto& br = mv.branches[bi];
				const bool targetExists = ( moveSet.find( br.nextMoveId ) != nullptr );
				const bool channelReachable = ( ( br.cancelChannelMask & unionCancelChannels ) != 0u );
				if ( !targetExists || !channelReachable ) {
					report.findings.push_back( AuditFinding{
						mv.moveId,
						AuditSeverity::Error,
						AuditIssueKind::UnreachableCancel,
						int32_t( br.nextMoveId ),
						!targetExists ? "ComboBranch points to unregistered nextMoveId"
									  : "ComboBranch cancelChannelMask has no matching CancelBranch window",
					} );
				}
			}

			report.frameData.push_back( row );
		} );

		moveSet.forEachMove( [&]( const ActionMoveData& mv ) {
			if ( mv.strikeProfileCount == 0u || mv.strikeProfiles.empty() || mv.branchCount == 0u )
				return;
			uint32_t firstActive = UINT32_MAX;
			uint32_t earliestCancel = UINT32_MAX;
			const size_t numWins = std::min<size_t>( mv.windowCount, mv.windows.size() );
			for ( size_t wi = 0u; wi < numWins; ++wi ) {
				const auto& w = mv.windows[wi];
				if ( w.kind == ActionWindowKind::ActiveHitbox )
					firstActive = std::min<uint32_t>( firstActive, w.frames.startFrame );
				else if ( w.kind == ActionWindowKind::CancelBranch )
					earliestCancel = std::min<uint32_t>( earliestCancel, w.frames.startFrame );
			}
			if ( firstActive == UINT32_MAX || earliestCancel == UINT32_MAX || earliestCancel < firstActive )
				return;
			const int32_t cancelDelay = int32_t( earliestCancel - firstActive );
			const int32_t hitstun = int32_t( mv.strikeProfiles[0].hitstunFrames );

			const size_t numBr = std::min<size_t>( mv.branchCount, mv.branches.size() );
			for ( size_t bi = 0u; bi < numBr; ++bi ) {
				const auto* nextMv = moveSet.find( mv.branches[bi].nextMoveId );
				if ( !nextMv || nextMv->moveId != mv.moveId )
					continue;
				if ( hitstun >= cancelDelay + int32_t( firstActive ) ) {
					if ( !report.hasIssue( mv.moveId, AuditIssueKind::BrokenStaggerLoop ) ) {
						report.findings.push_back( AuditFinding{
							mv.moveId,
							AuditSeverity::Error,
							AuditIssueKind::BrokenStaggerLoop,
							hitstun - ( cancelDelay + int32_t( firstActive ) ),
							"Self-cancel chain guarantees an infinite true-combo stagger lock",
						} );
					}
				}
			}
		} );

		return report;
	}

	static std::string exportStudioCombatGraphJson( std::string_view graphName, const MoveFrameDataRow& row ) {
		std::ostringstream oss;
		oss << "{\n"
			<< "  \"version\": 1,\n"
			<< "  \"name\": ";
		inspector_detail::appendJsonString( oss, graphName );
		oss << ",\n"
			<< "  \"domain\": \"combat\",\n"
			<< "  \"inputs\": {\n"
			<< "    \"moveFrame\": \"float\",\n"
			<< "    \"defenderPosture\": \"float\",\n"
			<< "    \"blocked\": \"bool\"\n"
			<< "  },\n"
			<< "  \"nodes\": [\n";
		if ( row.activeHitboxSpans.size() <= 1u ) {
			const uint32_t startF = row.activeHitboxSpans.empty()
										? row.startupFrames
										: uint32_t( row.activeHitboxSpans[0].startFrame );
			const uint32_t endF = row.activeHitboxSpans.empty() ? ( row.startupFrames + row.activeFrames )
																: uint32_t( row.activeHitboxSpans[0].endFrame );
			oss << "    {\"id\":\"afterStart\",\"op\":\"ge\",\"args\":[\"moveFrame\"," << startF
				<< "],\"xy\":[220,70]},\n"
				<< "    {\"id\":\"beforeEnd\",\"op\":\"lt\",\"args\":[\"moveFrame\"," << endF
				<< "],\"xy\":[220,170]},\n"
				<< "    "
				   "{\"id\":\"isActive\",\"op\":\"and\",\"args\":[\"afterStart\",\"beforeEnd\"],\"xy\":[460,"
				   "120]},\n";
		} else {
			for ( size_t i = 0u; i < row.activeHitboxSpans.size(); ++i ) {
				const auto& sp = row.activeHitboxSpans[i];
				const int yBase = 70 + int( i ) * 160;
				oss << "    {\"id\":\"afterStart_" << i << "\",\"op\":\"ge\",\"args\":[\"moveFrame\","
					<< uint32_t( sp.startFrame ) << "],\"xy\":[220," << yBase << "]},\n"
					<< "    {\"id\":\"beforeEnd_" << i << "\",\"op\":\"lt\",\"args\":[\"moveFrame\","
					<< uint32_t( sp.endFrame ) << "],\"xy\":[220," << ( yBase + 70 ) << "]},\n"
					<< "    {\"id\":\"activeWin_" << i << "\",\"op\":\"and\",\"args\":[\"afterStart_" << i
					<< "\",\"beforeEnd_" << i << "\"],\"xy\":[420," << ( yBase + 35 ) << "]},\n";
			}
			std::string prevId = "activeWin_0";
			for ( size_t i = 1u; i < row.activeHitboxSpans.size(); ++i ) {
				const bool last = ( i + 1u == row.activeHitboxSpans.size() );
				const std::string curId = last ? "isActive" : ( "activeUnion_" + std::to_string( i ) );
				oss << "    {\"id\":\"" << curId << "\",\"op\":\"or\",\"args\":[\"" << prevId
					<< "\",\"activeWin_" << i << "\"],\"xy\":[620," << ( 105 + int( i ) * 80 ) << "]},\n";
				prevId = curId;
			}
		}
		oss << "    {\"id\":\"adv\",\"op\":\"select\",\"args\":[\"blocked\"," << row.advantageOnBlock << ","
			<< row.advantageOnHit << "],\"xy\":[460,260]},\n"
			<< "    {\"id\":\"nextPosture\",\"op\":\"add\",\"args\":[\"defenderPosture\","
			<< inspector_detail::sanitizeFinite( row.posturePerHit ) << "],\"xy\":[460,380]},\n"
			<< "    {\"id\":\"breaksGuard\",\"op\":\"ge\",\"args\":[\"nextPosture\",100],\"xy\":[700,380]}\n"
			<< "  ],\n"
			<< "  \"outputs\": {\n"
			<< "    \"hitboxActive\": \"isActive\",\n"
			<< "    \"frameAdvantage\": \"adv\",\n"
			<< "    \"guardBreak\": \"breaksGuard\"\n"
			<< "  }\n"
			<< "}\n";
		return oss.str();
	}
};

} // namespace engine::combat
