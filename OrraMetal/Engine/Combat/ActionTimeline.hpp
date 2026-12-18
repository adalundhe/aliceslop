#pragma once

#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Gameplay/GameplayFramework.hpp"
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Physics/Collision/GjkEpa.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::combat {

using engine::core::Uuid;
using engine::core::V3;
using engine::core::V4;

// ============================================================================
// Frame-Exact Action, Combo, Cancel, Motion-Warping & Swept-Hitbox Engine
//
// Memory & Architecture Invariants (10x+ smaller than UE 5.9 AnimMontage/Warp):
//   - Decima Resource / Instance split:
//       * ActionMoveResource (engine::core::Resource<ActionMoveData>, shared
//         immutably across ALL combatants in ActionMoveSet — 0 per-actor copy!)
//       * ActionTimelineInstance (<= 448 bytes/actor, ZERO steady-state allocs!)
//   - Exact half-open frame-indexed windows [startFrame, endFrame) at authored
//     FPS (60 / 120 Hz) eliminating boundary drift or missed 1-frame gaps.
//   - Deterministic compact priority input buffer (8 slots, remaining-time TTL)
//     compatible with engine::input::InputActionSystem, firing on exact first
//     legal cancel frame.
//   - Non-skating Motion Warping clamped by max stride stretch, min stride scale,
//     angular yaw rate, engage distance, and ground slope tolerance.
//   - Sub-frame continuous swept weapon hitboxes (Capsule & OBB) over N sub-steps
//     with blade-ribbon swept quad tests + 4-wide NEON broadphase + compact
//     inline per-swing multi-hit immunity table (ZERO heap allocations!).
// ============================================================================

inline constexpr uint32_t kInvalidMoveId = UINT32_MAX;
// Base default capacities (mirrored in Engine/Config/Combat/action_timeline_config.json;
// every runtime container supports config-overridable capacities above these defaults!).
inline constexpr size_t kMaxActionWindows = 24u;
inline constexpr size_t kMaxStrikeProfilesPerMove = 4u;
inline constexpr size_t kMaxComboBranchesPerMove = 12u;
inline constexpr size_t kMaxMovesPerSet = 64u;
inline constexpr size_t kMaxBufferedInputs = 8u;
inline constexpr size_t kMaxSwingImmunityEntries = 16u;
inline constexpr size_t kMaxSweptHitsPerStep = 32u;

struct ActionTimelineConfig {
	uint32_t nominalFps = 60u;
	uint32_t defaultSweepSubsteps = 8u;
	float defaultInputBufferSec = 0.16f;
	float defaultMaxStrideStretch = 1.35f;
	float defaultMinStrideScale = 0.55f;
	float defaultMaxWarpYawRateRadS = 9.0f;
	float defaultMaxWarpSlopeDeg = 38.0f;
	float defaultMaxWarpDistanceCm = 240.0f;
	float defaultMinContactGapCm = 55.0f;
	float defaultHitConfirmCancelBonusFrames = 2.0f;
	uint32_t maxActionWindows = uint32_t( kMaxActionWindows );
	uint32_t maxStrikeProfilesPerMove = uint32_t( kMaxStrikeProfilesPerMove );
	uint32_t maxComboBranchesPerMove = uint32_t( kMaxComboBranchesPerMove );
	uint32_t maxMovesPerSet = uint32_t( kMaxMovesPerSet );
	uint32_t maxBufferedInputs = uint32_t( kMaxBufferedInputs );
	uint32_t maxSwingImmunityEntries = uint32_t( kMaxSwingImmunityEntries );
	uint32_t maxSweptHitsPerStep = uint32_t( kMaxSweptHitsPerStep );

	[[nodiscard]] static engine::core::ConfigResult<ActionTimelineConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ActionTimelineConfig cfg{};
		cfg.nominalFps = r.requireUint( "nominal_fps", 24u, 1000u );
		cfg.defaultSweepSubsteps = r.requireUint( "default_sweep_substeps", 1u, 256u );
		cfg.defaultInputBufferSec = r.requireFloat( "default_input_buffer_sec", 0.01f, 5.0f );
		cfg.defaultMaxStrideStretch = r.requireFloat( "default_max_stride_stretch", 1.0f, 5.0f );
		cfg.defaultMinStrideScale = r.requireFloat( "default_min_stride_scale", 0.05f, 1.0f );
		cfg.defaultMaxWarpYawRateRadS = r.requireFloat( "default_max_warp_yaw_rate_rad_s", 0.5f, 100.0f );
		cfg.defaultMaxWarpSlopeDeg = r.requireFloat( "default_max_warp_slope_deg", 5.0f, 89.0f );
		cfg.defaultMaxWarpDistanceCm = r.requireFloat( "default_max_warp_distance_cm", 20.0f, 10000.0f );
		cfg.defaultMinContactGapCm = r.requireFloat( "default_min_contact_gap_cm", 1.0f, 1000.0f );
		cfg.defaultHitConfirmCancelBonusFrames =
			r.requireFloat( "default_hit_confirm_cancel_bonus_frames", 0.0f, 120.0f );
		if ( obj.contains( "max_action_windows" ) )
			cfg.maxActionWindows = r.requireUint( "max_action_windows", 1u, 4096u );
		if ( obj.contains( "max_strike_profiles_per_move" ) )
			cfg.maxStrikeProfilesPerMove = r.requireUint( "max_strike_profiles_per_move", 1u, 256u );
		if ( obj.contains( "max_combo_branches_per_move" ) )
			cfg.maxComboBranchesPerMove = r.requireUint( "max_combo_branches_per_move", 1u, 1024u );
		if ( obj.contains( "max_moves_per_set" ) )
			cfg.maxMovesPerSet = r.requireUint( "max_moves_per_set", 1u, 65536u );
		if ( obj.contains( "max_buffered_inputs" ) )
			cfg.maxBufferedInputs = r.requireUint( "max_buffered_inputs", 1u, 256u );
		if ( obj.contains( "max_swing_immunity_entries" ) )
			cfg.maxSwingImmunityEntries = r.requireUint( "max_swing_immunity_entries", 1u, 4096u );
		if ( obj.contains( "max_swept_hits_per_step" ) )
			cfg.maxSweptHitsPerStep = r.requireUint( "max_swept_hits_per_step", 1u, 4096u );
		if ( r.ok() && cfg.defaultMinStrideScale > cfg.defaultMaxStrideStretch ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_min_stride_scale",
					"default_min_stride_scale must be <= default_max_stride_stretch" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ActionTimelineConfig>( std::move( st ).error() );
		return engine::core::configOk<ActionTimelineConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ActionTimelineConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ActionTimelineConfig>( "Combat/ActionTimeline" );
	}
};

// ============================================================================
// Rational Frame Windows, Exertion Curves & Strike Profiles
// ============================================================================

enum class ActionWindowKind : uint8_t {
	Windup = 0u,
	ActiveHitbox = 1u,
	ParryDeflect = 2u,
	Guard = 3u,
	HyperArmor = 4u,
	Invulnerable = 5u,
	CancelBranch = 6u,
	Recovery = 7u,
	MotionWarp = 8u,
	Count = 9u,
};

constexpr uint16_t windowFlag( ActionWindowKind kind ) noexcept {
	return static_cast<uint16_t>( 1u << static_cast<uint8_t>( kind ) );
}

constexpr bool hasWindowFlag( uint16_t mask, ActionWindowKind kind ) noexcept {
	return ( mask & windowFlag( kind ) ) != 0u;
}

inline bool parseActionWindowKind( std::string_view s, ActionWindowKind& out ) noexcept {
	if ( s == "windup" ) {
		out = ActionWindowKind::Windup;
		return true;
	}
	if ( s == "active_hitbox" ) {
		out = ActionWindowKind::ActiveHitbox;
		return true;
	}
	if ( s == "parry_deflect" ) {
		out = ActionWindowKind::ParryDeflect;
		return true;
	}
	if ( s == "guard" ) {
		out = ActionWindowKind::Guard;
		return true;
	}
	if ( s == "hyper_armor" ) {
		out = ActionWindowKind::HyperArmor;
		return true;
	}
	if ( s == "invulnerable" ) {
		out = ActionWindowKind::Invulnerable;
		return true;
	}
	if ( s == "cancel_branch" ) {
		out = ActionWindowKind::CancelBranch;
		return true;
	}
	if ( s == "recovery" ) {
		out = ActionWindowKind::Recovery;
		return true;
	}
	if ( s == "motion_warp" ) {
		out = ActionWindowKind::MotionWarp;
		return true;
	}
	return false;
}

constexpr std::string_view actionWindowKindName( ActionWindowKind k ) noexcept {
	switch ( k ) {
		case ActionWindowKind::Windup:
			return "windup";
		case ActionWindowKind::ActiveHitbox:
			return "active_hitbox";
		case ActionWindowKind::ParryDeflect:
			return "parry_deflect";
		case ActionWindowKind::Guard:
			return "guard";
		case ActionWindowKind::HyperArmor:
			return "hyper_armor";
		case ActionWindowKind::Invulnerable:
			return "invulnerable";
		case ActionWindowKind::CancelBranch:
			return "cancel_branch";
		case ActionWindowKind::Recovery:
			return "recovery";
		case ActionWindowKind::MotionWarp:
			return "motion_warp";
		case ActionWindowKind::Count:
			break;
	}
	return "unknown";
}

// Compact exact half-open integer frame span [startFrame, endFrame) at move fps (4 bytes!).
struct FrameSpan {
	uint16_t startFrame = 0u;
	uint16_t endFrame = 0u;

	constexpr bool valid() const noexcept { return endFrame > startFrame; }
	constexpr uint32_t length() const noexcept {
		return endFrame > startFrame ? uint32_t( endFrame - startFrame ) : 0u;
	}
	constexpr bool contains( uint32_t frame ) const noexcept {
		return frame >= uint32_t( startFrame ) && frame < uint32_t( endFrame );
	}
	constexpr float normalizedT( float framePos ) const noexcept {
		if ( endFrame <= startFrame )
			return 0.f;
		const float t = ( framePos - float( startFrame ) ) / float( endFrame - startFrame );
		return std::clamp( t, 0.0f, 1.0f );
	}
};

struct ActionWindow {
	FrameSpan frames{};
	uint16_t channelMask = 1u; // CancelBranch channel bitmask or hitbox group
	ActionWindowKind kind = ActionWindowKind::Windup;
	uint8_t profileIndex = 0u; // ActiveHitbox -> strikeProfiles[profileIndex]
	float intensity = 1.0f;
};
static_assert( sizeof( ActionWindow ) == 12u );

// Continuous exertion profile feeding the simulation effort model (never a flat stamina counter).
struct ExertionProfile {
	float startupCost = 0.06f;
	float activeCostPerSec = 0.18f;
	float whiffPenalty = 0.04f;
	float recoveryBreathRate = 0.05f;
	std::array<float, 4> curveKeys{ 0.35f, 1.00f, 0.65f, 0.15f };

	float sampleCurve( float u01 ) const noexcept {
		const float u = clamp01( u01 ) * 3.0f;
		const size_t i0 = std::min<size_t>( size_t( u ), 2u );
		const float frac = u - float( i0 );
		return curveKeys[i0] + ( curveKeys[i0 + 1u] - curveKeys[i0] ) * frac;
	}
};

enum class HitVolumeShape : uint8_t {
	Capsule = 0u,
	OBB = 1u,
};

struct MoveStrikeProfile {
	HitModality modality = HitModality::Cut;
	HitZone preferredZone = HitZone::Torso;
	HitVolumeShape volumeShape = HitVolumeShape::Capsule;
	uint8_t flags = 0u; // bit 0 = unblockable, bit 1 = undodgeable
	uint32_t weaponSocketIdx = 0u;
	float baseDamage = 28.0f;
	float postureDamage = 22.0f;
	float poiseDamage = 18.0f;
	float impactVelMps = 11.5f;
	float tangentialDrawMps = 2.4f;
	float hitImpulseNs = 24.0f;
	uint16_t hitstopFrames = 4u;
	uint16_t hitstunFrames = 14u;
	uint16_t blockstunFrames = 9u;
	uint16_t pad = 0u;
	float capsuleRadiusCm = 5.5f;
	V3 obbHalfExtentsCm{ 4.5f, 45.0f, 3.0f };
	WeaponProfile weapon = WeaponProfile::armingSword();

	constexpr bool unblockable() const noexcept { return ( flags & 1u ) != 0u; }
	constexpr bool undodgeable() const noexcept { return ( flags & 2u ) != 0u; }
	constexpr void setUnblockable( bool v ) noexcept {
		flags = v ? uint8_t( flags | 1u ) : uint8_t( flags & ~1u );
	}
	constexpr void setUndodgeable( bool v ) noexcept {
		flags = v ? uint8_t( flags | 2u ) : uint8_t( flags & ~2u );
	}
};

struct ComboBranch {
	uint64_t inputTagHash = 0ull;
	uint32_t nextMoveId = kInvalidMoveId;
	float minArmCapacity01 = 0.0f;
	engine::input::ActionId inputActionId = engine::input::kInvalidAction;
	uint16_t cancelChannelMask = 0xFFFFu;
	uint8_t priority = 1u;
	uint8_t flags = 0u; // bit 0 = requireHitConfirm, bit 1 = requireParryConfirm
	uint16_t pad = 0u;

	constexpr bool requireHitConfirm() const noexcept { return ( flags & 1u ) != 0u; }
	constexpr bool requireParryConfirm() const noexcept { return ( flags & 2u ) != 0u; }
	constexpr void setRequireHitConfirm( bool v ) noexcept {
		flags = v ? uint8_t( flags | 1u ) : uint8_t( flags & ~1u );
	}
	constexpr void setRequireParryConfirm( bool v ) noexcept {
		flags = v ? uint8_t( flags | 2u ) : uint8_t( flags & ~2u );
	}
};

struct MotionWarpWindow {
	FrameSpan frames{};
	float maxStrideStretch = 1.35f;
	float minStrideScale = 0.55f;
	float maxYawRateRadS = 9.0f;
	float maxSlopeDeg = 38.0f;
	float desiredStopDistCm = 85.0f;
	float maxEngageDistCm = 240.0f;
	bool allowTranslationWarp = true;
	bool allowRotationWarp = true;
};

// Immutable move payload shared across ALL combatants via Decima Resource<ActionMoveData>.
struct ActionMoveData {
	uint32_t moveId = kInvalidMoveId;
	uint16_t fps = 60u;
	uint16_t totalFrames = 30u;
	uint32_t windowCount = 0u;
	uint32_t strikeProfileCount = 0u;
	uint32_t branchCount = 0u;
	uint8_t flags = 0u; // bit 0 = hasMotionWarp, bit 1 = allowInstantStartup
	char name[32]{};
	float authoredRootMotionCm = 0.0f;
	float authoredReachCm = 120.0f;
	ExertionProfile exertion{};
	MotionWarpWindow motionWarp{};
	std::vector<ActionWindow> windows{};
	std::vector<MoveStrikeProfile> strikeProfiles{};
	std::vector<ComboBranch> branches{};
	engine::gameplay::TagBitset grantedTags{};
	engine::gameplay::TagBitset requiredTags{};
	engine::gameplay::TagBitset blockedTags{};

	constexpr bool hasMotionWarp() const noexcept { return ( flags & 1u ) != 0u; }
	constexpr bool allowInstantStartup() const noexcept { return ( flags & 2u ) != 0u; }
	constexpr void setHasMotionWarp( bool v ) noexcept {
		flags = v ? uint8_t( flags | 1u ) : uint8_t( flags & ~1u );
	}
	constexpr void setAllowInstantStartup( bool v ) noexcept {
		flags = v ? uint8_t( flags | 2u ) : uint8_t( flags & ~2u );
	}

	std::string_view moveName() const noexcept { return std::string_view( name ); }

	void setName( std::string_view sv ) noexcept {
		std::memset( name, 0, sizeof( name ) );
		const size_t n = std::min( sv.size(), sizeof( name ) - 1u );
		if ( n > 0u )
			std::memcpy( name, sv.data(), n );
	}

	float durationSec() const noexcept { return fps > 0u ? ( float( totalFrames ) / float( fps ) ) : 0.f; }

	uint16_t windowMaskAtFrame( uint32_t frame ) const noexcept {
		uint16_t mask = 0u;
		const size_t n = std::min<size_t>( windowCount, windows.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			if ( windows[i].frames.contains( frame ) )
				mask |= windowFlag( windows[i].kind );
		}
		return mask;
	}

	uint16_t activeCancelChannelsAtFrame( uint32_t frame, float hitConfirmBonusFrames = 0.0f ) const noexcept {
		uint16_t ch = 0u;
		const float bonus = std::max( 0.0f, hitConfirmBonusFrames );
		const size_t n = std::min<size_t>( windowCount, windows.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			if ( windows[i].kind != ActionWindowKind::CancelBranch )
				continue;
			const uint32_t startF = uint32_t( windows[i].frames.startFrame );
			const float endF =
				std::min( float( totalFrames ), float( windows[i].frames.endFrame ) + bonus );
			if ( frame >= startF && float( frame ) + 1.e-5f < endF )
				ch |= windows[i].channelMask;
		}
		return ch;
	}

	int32_t activeStrikeProfileIndexAtFrame( uint32_t frame ) const noexcept {
		const size_t n = std::min<size_t>( windowCount, windows.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			if ( windows[i].kind == ActionWindowKind::ActiveHitbox && windows[i].frames.contains( frame ) )
				return int32_t( windows[i].profileIndex );
		}
		return -1;
	}

	// Data-driven strict JSON parser for authoring moves externally (respects config limits!).
	[[nodiscard]] static engine::core::ConfigResult<ActionMoveData>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath,
				const ActionTimelineConfig& limits = {} ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ActionMoveData d{};
		const uint32_t maxMoveId = limits.maxMovesPerSet > 0u ? ( limits.maxMovesPerSet - 1u ) : 65535u;
		const size_t maxWins = std::max<size_t>( 1u, limits.maxActionWindows );
		const size_t maxProfs = std::max<size_t>( 1u, limits.maxStrikeProfilesPerMove );
		const size_t maxBr = std::max<size_t>( 1u, limits.maxComboBranchesPerMove );
		d.moveId = r.requireUint( "move_id", 0u, maxMoveId );
		const std::string nm = r.requireString( "name" );
		d.setName( nm );
		d.fps = static_cast<uint16_t>( r.requireUint( "fps", 24u, 1000u ) );
		d.totalFrames = static_cast<uint16_t>( r.requireUint( "total_frames", 1u, 65535u ) );
		d.authoredRootMotionCm = r.requireFloat( "authored_root_motion_cm", 0.f, 10000.f );
		d.authoredReachCm = r.requireFloat( "authored_reach_cm", 0.f, 10000.f );
		d.setAllowInstantStartup( r.requireBool( "allow_instant_startup" ) );

		r.requireObject( "exertion", [&]( engine::core::ConfigReader& er ) {
			d.exertion.startupCost = er.requireFloat( "startup_cost", 0.f, 1.f );
			d.exertion.activeCostPerSec = er.requireFloat( "active_cost_per_sec", 0.f, 5.f );
			d.exertion.whiffPenalty = er.requireFloat( "whiff_penalty", 0.f, 1.f );
			d.exertion.recoveryBreathRate = er.requireFloat( "recovery_breath_rate", 0.f, 5.f );
			er.requireFloatArray( "curve_keys", std::span<float>( d.exertion.curveKeys ), 0.f, 4.f );
		} );

		const uint32_t maxProfIdx = static_cast<uint32_t>( std::min<size_t>( 255u, maxProfs - 1u ) );
		r.requireObjectArray( "windows", 1u, maxWins, [&]( size_t, engine::core::ConfigReader& wr ) {
			ActionWindow w{};
			const std::string ks = wr.requireString( "kind" );
			if ( wr.ok() && !parseActionWindowKind( ks, w.kind ) ) {
				wr.fail( engine::core::ConfigErrorCode::RangeViolation, "kind",
						 "unknown ActionWindowKind '" + ks + "'" );
			}
			w.frames.startFrame = static_cast<uint16_t>( wr.requireUint( "start_frame", 0u, 65535u ) );
			w.frames.endFrame = static_cast<uint16_t>( wr.requireUint( "end_frame", 1u, 65535u ) );
			if ( wr.ok() && w.frames.startFrame >= w.frames.endFrame ) {
				wr.fail( engine::core::ConfigErrorCode::RangeViolation, "end_frame",
						 "end_frame must exceed start_frame" );
			}
			if ( wr.ok() && w.frames.endFrame > d.totalFrames ) {
				wr.fail( engine::core::ConfigErrorCode::RangeViolation, "end_frame",
						 "end_frame must not exceed total_frames" );
			}
			w.profileIndex = static_cast<uint8_t>( wr.requireUint( "profile_index", 0u, maxProfIdx ) );
			w.channelMask = static_cast<uint16_t>( wr.requireUint( "channel_mask", 0u, 65535u ) );
			w.intensity = wr.requireFloat( "intensity", 0.f, 100.f );
			if ( wr.ok() && d.windows.size() < maxWins ) {
				d.windows.push_back( w );
				d.windowCount = uint32_t( d.windows.size() );
			}
		} );

		r.requireObjectArray( "strike_profiles", 0u, maxProfs, [&]( size_t, engine::core::ConfigReader& sr ) {
			MoveStrikeProfile sp{};
			sp.modality = static_cast<HitModality>( sr.requireUint( "modality", 0u, 7u ) );
			sp.preferredZone = static_cast<HitZone>( sr.requireUint( "preferred_zone", 0u, 12u ) );
			sp.baseDamage = sr.requireFloat( "base_damage", 0.f, 1000000.f );
			sp.postureDamage = sr.requireFloat( "posture_damage", 0.f, 1000000.f );
			sp.poiseDamage = sr.requireFloat( "poise_damage", 0.f, 1000000.f );
			sp.impactVelMps = sr.requireFloat( "impact_vel_mps", 0.f, 500.f );
			sp.tangentialDrawMps = sr.requireFloat( "tangential_draw_mps", 0.f, 500.f );
			sp.hitImpulseNs = sr.requireFloat( "hit_impulse_ns", 0.f, 100000.f );
			sp.hitstopFrames = static_cast<uint16_t>( sr.requireUint( "hitstop_frames", 0u, 3600u ) );
			sp.hitstunFrames = static_cast<uint16_t>( sr.requireUint( "hitstun_frames", 0u, 3600u ) );
			sp.blockstunFrames = static_cast<uint16_t>( sr.requireUint( "blockstun_frames", 0u, 3600u ) );
			sp.capsuleRadiusCm = sr.requireFloat( "capsule_radius_cm", 0.5f, 1000.f );
			sp.setUnblockable( sr.requireBool( "unblockable" ) );
			sp.setUndodgeable( sr.requireBool( "undodgeable" ) );
			if ( sr.ok() && d.strikeProfiles.size() < maxProfs ) {
				d.strikeProfiles.push_back( sp );
				d.strikeProfileCount = uint32_t( d.strikeProfiles.size() );
			}
		} );

		if ( r.ok() ) {
			for ( const auto& w : d.windows ) {
				if ( w.kind == ActionWindowKind::ActiveHitbox &&
					 size_t( w.profileIndex ) >= d.strikeProfiles.size() ) {
					r.fail( engine::core::ConfigErrorCode::RangeViolation, "windows.profile_index",
							"active_hitbox profile_index out of strike_profiles range" );
					break;
				}
			}
		}

		r.requireObjectArray( "branches", 0u, maxBr, [&]( size_t, engine::core::ConfigReader& br ) {
			ComboBranch cb{};
			cb.inputActionId = static_cast<engine::input::ActionId>(
				br.requireUint( "input_action_id", 0u, engine::input::kInvalidAction ) );
			const std::string tagStr = br.requireString( "input_tag", /*allowEmpty=*/true );
			if ( !tagStr.empty() )
				cb.inputTagHash = engine::gameplay::fnv1a64( tagStr );
			cb.cancelChannelMask = static_cast<uint16_t>( br.requireUint( "cancel_channel_mask", 0u, 65535u ) );
			cb.nextMoveId = br.requireUint( "next_move_id", 0u, maxMoveId );
			cb.priority = static_cast<uint8_t>( br.requireUint( "priority", 0u, 255u ) );
			cb.setRequireHitConfirm( br.requireBool( "require_hit_confirm" ) );
			cb.setRequireParryConfirm( br.requireBool( "require_parry_confirm" ) );
			cb.minArmCapacity01 = br.requireFloat( "min_arm_capacity_01", 0.f, 1.f );
			if ( br.ok() && d.branches.size() < maxBr ) {
				d.branches.push_back( cb );
				d.branchCount = uint32_t( d.branches.size() );
			}
		} );

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ActionMoveData>( std::move( st ).error() );
		return engine::core::configOk<ActionMoveData>( std::move( d ) );
	}
};

using ActionMoveResource = engine::core::Resource<ActionMoveData>;

// ============================================================================
// Fluent ActionMoveBuilder (Studio-Grade C++20 Move Authoring Ergonomics)
// ============================================================================

class ActionMoveBuilder {
	ActionMoveData data{};

	ActionMoveBuilder& addWin( ActionWindowKind kind, uint32_t startFrame, uint32_t endFrame,
							   uint8_t profileIdx = 0u, uint16_t channelMask = 1u, float intensity = 1.f ) {
		data.windows.push_back( ActionWindow{
			FrameSpan{ static_cast<uint16_t>( startFrame ), static_cast<uint16_t>( endFrame ) },
			channelMask,
			kind,
			profileIdx,
			intensity,
		} );
		data.windowCount = uint32_t( data.windows.size() );
		return *this;
	}

public:
	explicit ActionMoveBuilder( uint32_t moveId, std::string_view name, uint32_t totalFrames,
								uint32_t fps = 60u ) {
		data.moveId = moveId;
		data.setName( name );
		data.totalFrames = static_cast<uint16_t>( totalFrames );
		data.fps = static_cast<uint16_t>( fps );
	}

	ActionMoveBuilder& windup( uint32_t startFrame, uint32_t endFrame ) {
		return addWin( ActionWindowKind::Windup, startFrame, endFrame );
	}
	ActionMoveBuilder& activeHitbox( uint32_t startFrame, uint32_t endFrame, uint8_t profileIdx = 0u,
									 uint16_t channelMask = 1u ) {
		return addWin( ActionWindowKind::ActiveHitbox, startFrame, endFrame, profileIdx, channelMask );
	}
	ActionMoveBuilder& parryDeflect( uint32_t startFrame, uint32_t endFrame, float intensity = 1.f ) {
		return addWin( ActionWindowKind::ParryDeflect, startFrame, endFrame, 0u, 1u, intensity );
	}
	ActionMoveBuilder& guard( uint32_t startFrame, uint32_t endFrame ) {
		return addWin( ActionWindowKind::Guard, startFrame, endFrame );
	}
	ActionMoveBuilder& hyperArmor( uint32_t startFrame, uint32_t endFrame, float intensity = 1.f ) {
		return addWin( ActionWindowKind::HyperArmor, startFrame, endFrame, 0u, 1u, intensity );
	}
	ActionMoveBuilder& invulnerable( uint32_t startFrame, uint32_t endFrame ) {
		return addWin( ActionWindowKind::Invulnerable, startFrame, endFrame );
	}
	ActionMoveBuilder& cancelBranch( uint32_t startFrame, uint32_t endFrame, uint16_t channelMask = 0xFFFFu ) {
		return addWin( ActionWindowKind::CancelBranch, startFrame, endFrame, 0u, channelMask );
	}
	ActionMoveBuilder& recovery( uint32_t startFrame, uint32_t endFrame ) {
		return addWin( ActionWindowKind::Recovery, startFrame, endFrame );
	}

	ActionMoveBuilder& strike( const MoveStrikeProfile& sp ) {
		data.strikeProfiles.push_back( sp );
		data.strikeProfileCount = uint32_t( data.strikeProfiles.size() );
		return *this;
	}

	ActionMoveBuilder& exertion( const ExertionProfile& ex ) noexcept {
		data.exertion = ex;
		return *this;
	}

	ActionMoveBuilder& motionWarp( const MotionWarpWindow& w ) {
		data.motionWarp = w;
		data.setHasMotionWarp( w.frames.valid() );
		if ( w.frames.valid() )
			(void)addWin( ActionWindowKind::MotionWarp, w.frames.startFrame, w.frames.endFrame );
		return *this;
	}

	ActionMoveBuilder& branch( const ComboBranch& cb ) {
		data.branches.push_back( cb );
		data.branchCount = uint32_t( data.branches.size() );
		return *this;
	}

	ActionMoveBuilder& branchOnAction( engine::input::ActionId actionId, uint32_t nextMoveId,
									   uint8_t priority = 1u, uint16_t cancelChannelMask = 0xFFFFu,
									   bool requireHitConfirm = false ) {
		ComboBranch cb{};
		cb.inputActionId = actionId;
		cb.nextMoveId = nextMoveId;
		cb.priority = priority;
		cb.cancelChannelMask = cancelChannelMask;
		cb.setRequireHitConfirm( requireHitConfirm );
		return branch( cb );
	}

	ActionMoveBuilder& branchOnTag( engine::gameplay::GameplayTag tag, uint32_t nextMoveId,
									uint8_t priority = 1u, uint16_t cancelChannelMask = 0xFFFFu,
									bool requireHitConfirm = false ) {
		ComboBranch cb{};
		cb.inputTagHash = tag.hash;
		cb.nextMoveId = nextMoveId;
		cb.priority = priority;
		cb.cancelChannelMask = cancelChannelMask;
		cb.setRequireHitConfirm( requireHitConfirm );
		return branch( cb );
	}

	ActionMoveBuilder& authoredMotion( float rootMotionCm, float reachCm ) noexcept {
		data.authoredRootMotionCm = rootMotionCm;
		data.authoredReachCm = reachCm;
		return *this;
	}

	ActionMoveBuilder& allowInstantStartup( bool allow = true ) noexcept {
		data.setAllowInstantStartup( allow );
		return *this;
	}

	ActionMoveBuilder& tags( const engine::gameplay::TagBitset& granted,
							 const engine::gameplay::TagBitset& required = {},
							 const engine::gameplay::TagBitset& blocked = {} ) noexcept {
		data.grantedTags = granted;
		data.requiredTags = required;
		data.blockedTags = blocked;
		return *this;
	}

	const ActionMoveData& buildData() const noexcept { return data; }

	std::unique_ptr<const ActionMoveResource> buildResource( Uuid uuid ) const {
		return std::make_unique<const ActionMoveResource>( ActionMoveResource{ uuid, data } );
	}
};

// Immutable shared table of authored moves (O(1) zero-alloc lookup, config-scalable capacity!).
class ActionMoveSet {
	std::vector<std::unique_ptr<const ActionMoveResource>> owned{};
	std::vector<const ActionMoveResource*> table{};
	uint32_t maxMoves_ = uint32_t( kMaxMovesPerSet );
	uint32_t count_ = 0u;

public:
	explicit ActionMoveSet( uint32_t maxMoves = uint32_t( kMaxMovesPerSet ) )
		: owned( std::max<uint32_t>( 1u, maxMoves ) ), table( std::max<uint32_t>( 1u, maxMoves ), nullptr ),
		  maxMoves_( std::max<uint32_t>( 1u, maxMoves ) ) {}

	explicit ActionMoveSet( const ActionTimelineConfig& cfg ) : ActionMoveSet( cfg.maxMovesPerSet ) {}

	void setMaxMoves( uint32_t maxMoves ) {
		const uint32_t nextCap = std::max<uint32_t>( 1u, maxMoves );
		maxMoves_ = nextCap;
		if ( owned.size() < nextCap ) {
			owned.resize( nextCap );
			table.resize( nextCap, nullptr );
		}
	}

	uint32_t maxMoves() const noexcept { return maxMoves_; }

	bool registerMove( std::unique_ptr<const ActionMoveResource> res ) {
		if ( !res || res->data.moveId >= maxMoves_ )
			return false;
		const uint32_t id = res->data.moveId;
		if ( id >= owned.size() ) {
			owned.resize( size_t( id ) + 1u );
			table.resize( size_t( id ) + 1u, nullptr );
		}
		if ( !table[id] )
			++count_;
		table[id] = res.get();
		owned[id] = std::move( res );
		return true;
	}

	bool registerMoveData( Uuid uuid, const ActionMoveData& data ) {
		if ( data.moveId >= maxMoves_ )
			return false;
		return registerMove( std::make_unique<const ActionMoveResource>( ActionMoveResource{ uuid, data } ) );
	}

	const ActionMoveResource* findResource( uint32_t moveId ) const noexcept {
		return moveId < table.size() ? table[moveId] : nullptr;
	}

	const ActionMoveData* find( uint32_t moveId ) const noexcept {
		const auto* r = findResource( moveId );
		return r ? &r->data : nullptr;
	}

	uint32_t moveCount() const noexcept { return count_; }

	template <class Fn> void forEachMove( Fn&& fn ) const {
		for ( size_t i = 0u; i < table.size(); ++i ) {
			if ( table[i] )
				fn( table[i]->data );
		}
	}
};

// ============================================================================
// Compact Deterministic Priority Input Buffer (Inline 8 + Config Overflow, 0 steady allocs!)
// ============================================================================

struct BufferedCombatInput {
	uint64_t inputTagHash = 0ull;
	uint32_t stampSerial = 0u;
	float remainingSec = 0.f;
	engine::input::ActionId actionId = engine::input::kInvalidAction;
	uint8_t priority = 1u;
	uint8_t active = 0u;
};
static_assert( sizeof( BufferedCombatInput ) == 24u );

class CombatInputBuffer {
	std::array<BufferedCombatInput, kMaxBufferedInputs> slots{};
	std::unique_ptr<std::vector<BufferedCombatInput>> extraSlots{};
	uint32_t nextSerial = 1u;
	uint16_t capacity_ = uint16_t( kMaxBufferedInputs );

	BufferedCombatInput& slotAt( size_t i ) noexcept {
		return i < kMaxBufferedInputs ? slots[i] : ( *extraSlots )[i - kMaxBufferedInputs];
	}
	const BufferedCombatInput& slotAt( size_t i ) const noexcept {
		return i < kMaxBufferedInputs ? slots[i] : ( *extraSlots )[i - kMaxBufferedInputs];
	}
	size_t effectiveCap() const noexcept {
		return extraSlots ? ( kMaxBufferedInputs + extraSlots->size() )
						  : std::min<size_t>( capacity_, kMaxBufferedInputs );
	}

public:
	CombatInputBuffer() = default;
	CombatInputBuffer( const CombatInputBuffer& o )
		: slots( o.slots ),
		  extraSlots( o.extraSlots ? std::make_unique<std::vector<BufferedCombatInput>>( *o.extraSlots )
								   : nullptr ),
		  nextSerial( o.nextSerial ), capacity_( o.capacity_ ) {}
	CombatInputBuffer& operator=( const CombatInputBuffer& o ) {
		if ( this != &o ) {
			slots = o.slots;
			extraSlots =
				o.extraSlots ? std::make_unique<std::vector<BufferedCombatInput>>( *o.extraSlots ) : nullptr;
			nextSerial = o.nextSerial;
			capacity_ = o.capacity_;
		}
		return *this;
	}
	CombatInputBuffer( CombatInputBuffer&& ) noexcept = default;
	CombatInputBuffer& operator=( CombatInputBuffer&& ) noexcept = default;

	void setCapacity( uint32_t maxSlots ) {
		const uint32_t cap = std::clamp<uint32_t>( maxSlots, 1u, 256u );
		capacity_ = uint16_t( cap );
		if ( cap > kMaxBufferedInputs ) {
			if ( !extraSlots )
				extraSlots = std::make_unique<std::vector<BufferedCombatInput>>();
			extraSlots->resize( cap - kMaxBufferedInputs );
		} else {
			extraSlots.reset();
		}
	}

	uint32_t capacity() const noexcept { return uint32_t( effectiveCap() ); }

	void clear() noexcept {
		const size_t n = effectiveCap();
		for ( size_t i = 0u; i < n; ++i )
			slotAt( i ).active = 0u;
	}

	void advanceTime( float dtSec ) noexcept {
		const float dt = std::max( 0.f, dtSec );
		const size_t n = effectiveCap();
		for ( size_t i = 0u; i < n; ++i ) {
			auto& s = slotAt( i );
			if ( s.active ) {
				s.remainingSec -= dt;
				if ( s.remainingSec <= -1.e-6f )
					s.active = 0u;
			}
		}
	}

	bool pushAction( engine::input::ActionId actionId, float bufferSec, uint8_t priority = 1u,
					 uint64_t tagHash = 0ull ) noexcept {
		if ( bufferSec <= 0.f )
			return false;
		const size_t cap = effectiveCap();
		size_t targetIdx = cap;
		for ( size_t i = 0u; i < cap; ++i ) {
			const auto& s = slotAt( i );
			if ( s.active && s.actionId == actionId && s.inputTagHash == tagHash ) {
				targetIdx = i;
				break;
			}
		}
		if ( targetIdx == cap ) {
			for ( size_t i = 0u; i < cap; ++i ) {
				if ( !slotAt( i ).active ) {
					targetIdx = i;
					break;
				}
			}
		}
		if ( targetIdx == cap ) {
			targetIdx = 0u;
			for ( size_t i = 1u; i < cap; ++i ) {
				const auto& si = slotAt( i );
				const auto& st = slotAt( targetIdx );
				if ( si.priority < st.priority ||
					 ( si.priority == st.priority && si.stampSerial < st.stampSerial ) ) {
					targetIdx = i;
				}
			}
		}
		auto& dst = slotAt( targetIdx );
		dst.active = 1u;
		dst.actionId = actionId;
		dst.inputTagHash = tagHash;
		dst.priority = priority;
		dst.stampSerial = nextSerial++;
		dst.remainingSec = bufferSec;
		return true;
	}

	bool pushTag( engine::gameplay::GameplayTag tag, float bufferSec, uint8_t priority = 1u ) noexcept {
		return tag ? pushAction( engine::input::kInvalidAction, bufferSec, priority, tag.hash ) : false;
	}

	void ingestFromInputSystem( const engine::input::InputActionSystem& inputSys,
								std::span<const engine::input::ActionId> watchedActions,
								std::span<const uint8_t> priorities, float defaultBufferSec ) noexcept {
		for ( size_t i = 0u; i < watchedActions.size(); ++i ) {
			const auto aid = watchedActions[i];
			if ( inputSys.action( aid ).triggered ) {
				const uint8_t prio = i < priorities.size() ? priorities[i] : 1u;
				(void)pushAction( aid, defaultBufferSec, prio, 0ull );
			}
		}
	}

	int32_t resolveAndConsumeBranch( const ActionMoveData& move, uint16_t activeCancelChannels,
									 bool hitConfirmed, bool parryConfirmed, float armCapacity01 ) noexcept {
		const size_t numBranches = std::min<size_t>( move.branchCount, move.branches.size() );
		if ( activeCancelChannels == 0u || numBranches == 0u )
			return -1;

		const size_t cap = effectiveCap();
		int32_t bestBranchIdx = -1;
		size_t bestSlotIdx = cap;
		uint16_t bestCombinedPrio = 0u;
		uint32_t bestSerial = 0u;

		for ( size_t bi = 0u; bi < numBranches; ++bi ) {
			const auto& br = move.branches[bi];
			if ( ( br.cancelChannelMask & activeCancelChannels ) == 0u )
				continue;
			if ( br.requireHitConfirm() && !hitConfirmed )
				continue;
			if ( br.requireParryConfirm() && !parryConfirmed )
				continue;
			if ( armCapacity01 < br.minArmCapacity01 )
				continue;

			for ( size_t si = 0u; si < cap; ++si ) {
				const auto& slot = slotAt( si );
				if ( !slot.active )
					continue;
				const bool actionMatch =
					( br.inputActionId != engine::input::kInvalidAction && slot.actionId == br.inputActionId );
				const bool tagMatch = ( br.inputTagHash != 0ull && slot.inputTagHash == br.inputTagHash );
				if ( !actionMatch && !tagMatch )
					continue;
				const uint16_t combined =
					static_cast<uint16_t>( ( uint16_t( br.priority ) << 8u ) | uint16_t( slot.priority ) );
				if ( bestBranchIdx < 0 || combined > bestCombinedPrio ||
					 ( combined == bestCombinedPrio && slot.stampSerial > bestSerial ) ) {
					bestBranchIdx = int32_t( bi );
					bestSlotIdx = si;
					bestCombinedPrio = combined;
					bestSerial = slot.stampSerial;
				}
			}
		}

		if ( bestBranchIdx >= 0 && bestSlotIdx < cap )
			slotAt( bestSlotIdx ).active = 0u;
		return bestBranchIdx;
	}

	uint32_t activeCount() const noexcept {
		uint32_t c = 0u;
		const size_t n = effectiveCap();
		for ( size_t i = 0u; i < n; ++i )
			if ( slotAt( i ).active )
				++c;
		return c;
	}
};

// ============================================================================
// Motion Warping & Target Alignment (Non-Skating, Slope & Stride Clamped)
// ============================================================================

struct MotionWarpQuery {
	V3 actorPosCm{};
	float actorYawRad = 0.f;
	V3 authoredRootDeltaCm{};
	float authoredYawDeltaRad = 0.f;
	V3 targetPosCm{};
	bool hasTarget = false;
	V3 groundNormal{ 0.f, 0.f, 1.f };
	float remainingWarpSec = 0.f;
	float dtSec = 1.f / 60.f;
};

struct MotionWarpResult {
	V3 warpedRootDeltaCm{};
	float warpedYawDeltaRad = 0.f;
	float appliedStrideScale = 1.0f;
	bool active = false;
	bool strideClamped = false;
	bool slopeClamped = false;
	bool distanceClamped = false;
};

namespace detail {

inline float wrapAnglePi( float a ) noexcept {
	constexpr float kTwoPi = 6.28318530717958647692f;
	a = std::fmod( a + kPiF, kTwoPi );
	if ( a < 0.f )
		a += kTwoPi;
	return a - kPiF;
}

} // namespace detail

inline MotionWarpResult evaluateMotionWarp( const MotionWarpWindow& win, const MotionWarpQuery& q,
											const ActionTimelineConfig& cfg = {} ) noexcept {
	MotionWarpResult out{};
	out.warpedRootDeltaCm = q.authoredRootDeltaCm;
	out.warpedYawDeltaRad = q.authoredYawDeltaRad;
	out.appliedStrideScale = 1.0f;

	if ( !q.hasTarget || !win.frames.valid() || q.dtSec <= 1.e-6f )
		return out;

	const V3 toTarget = q.targetPosCm - q.actorPosCm;
	const V3 horizToTarget{ toTarget.x, toTarget.y, 0.f };
	const float distCm = simd_length( horizToTarget );

	const float maxEngage = win.maxEngageDistCm > 0.f ? win.maxEngageDistCm : cfg.defaultMaxWarpDistanceCm;
	const float minGap = std::max( win.desiredStopDistCm, cfg.defaultMinContactGapCm );

	if ( distCm > maxEngage || distCm < 1.e-3f ) {
		out.distanceClamped = ( distCm > maxEngage );
		return out;
	}

	out.active = true;
	const V3 targetDir = horizToTarget * ( 1.f / distCm );

	if ( win.allowRotationWarp ) {
		const float targetYaw = std::atan2( targetDir.y, targetDir.x );
		const float desiredDeltaYaw =
			detail::wrapAnglePi( targetYaw - ( q.actorYawRad + q.authoredYawDeltaRad ) );
		const float maxYawRate = win.maxYawRateRadS > 0.f ? win.maxYawRateRadS : cfg.defaultMaxWarpYawRateRadS;
		const float maxStepYaw = maxYawRate * q.dtSec;
		const float blendFactor = q.remainingWarpSec > q.dtSec ? clamp01( q.dtSec / q.remainingWarpSec ) : 1.0f;
		const float addYaw = std::clamp( desiredDeltaYaw * blendFactor, -maxStepYaw, maxStepYaw );
		out.warpedYawDeltaRad = q.authoredYawDeltaRad + addYaw;
	}

	const V3 authoredHoriz{ q.authoredRootDeltaCm.x, q.authoredRootDeltaCm.y, 0.f };
	const float authoredHorizDist = simd_length( authoredHoriz );
	if ( !win.allowTranslationWarp || authoredHorizDist < 1.e-4f )
		return out;

	const V3 gNorm = safeNormalize( q.groundNormal, V3{ 0.f, 0.f, 1.f } );
	const float cosSlope = clamp01( gNorm.z );
	const float maxSlopeRad =
		( win.maxSlopeDeg > 0.f ? win.maxSlopeDeg : cfg.defaultMaxWarpSlopeDeg ) * 0.0174532925f;
	if ( cosSlope < std::cos( maxSlopeRad ) ) {
		out.slopeClamped = true;
		return out;
	}

	const float gapToCloseCm = std::max( 0.f, distCm - minGap );
	const float stepsLeft = std::max( 1.f, q.remainingWarpSec / q.dtSec );
	const float desiredStepCm = gapToCloseCm / stepsLeft;
	const float rawScale = desiredStepCm / authoredHorizDist;

	const float minScale =
		std::clamp( win.minStrideScale > 0.f ? win.minStrideScale : cfg.defaultMinStrideScale, 0.1f, 1.0f );
	const float maxStretch =
		std::max( 1.0f, win.maxStrideStretch > 0.f ? win.maxStrideStretch : cfg.defaultMaxStrideStretch );
	const float clampedScale = std::clamp( rawScale, minScale, maxStretch );
	out.strideClamped = ( rawScale < minScale || rawScale > maxStretch );
	out.appliedStrideScale = clampedScale;

	const V3 planarMove = targetDir * ( authoredHorizDist * clampedScale );
	const float slopeZ = ( std::fabs( gNorm.z ) > 0.25f )
							 ? ( -( gNorm.x * planarMove.x + gNorm.y * planarMove.y ) / gNorm.z )
							 : q.authoredRootDeltaCm.z;
	out.warpedRootDeltaCm =
		V3{ planarMove.x, planarMove.y,
			std::fabs( q.authoredRootDeltaCm.z ) > 1.e-4f ? q.authoredRootDeltaCm.z : slopeZ };
	return out;
}

// ============================================================================
// Sub-Frame Continuous Swept Weapon Hitboxes (Anti-Tunneling + 4-Wide NEON)
// ============================================================================

struct WeaponSocketPose {
	V3 hiltPosCm{};
	V3 tipPosCm{};
	V4 rot{ 0.f, 0.f, 0.f, 1.f };
};

struct HurtboxVolume {
	ecs::Entity entity{};
	uint32_t partId = 0u;
	HitZone hitZone = HitZone::Torso;
	V3 segACm{};
	V3 segBCm{};
	float radiusCm = 12.0f;
	bool active = true;
};

struct SweptHitResult {
	ecs::Entity targetEntity{};
	uint32_t targetIndex = 0u;
	uint32_t partId = 0u;
	HitZone hitZone = HitZone::Torso;
	float toi = 0.f;
	float bladeFraction01 = 0.65f;
	V3 worldHitPosCm{};
	V3 impactNormal{ -1.f, 0.f, 0.f };
	V3 weaponVelMps{};
};

// Compact zero-allocation per-swing multi-hit immunity table (inline fast path + config overflow!).
template <size_t Capacity = kMaxSwingImmunityEntries> class SwingHitImmunity {
	struct Entry {
		ecs::Entity entity{};
		uint32_t partId = 0u;
	};
	std::array<Entry, Capacity> entries{};
	std::unique_ptr<std::vector<Entry>> extraEntries{};
	uint16_t count_ = 0u;
	uint16_t maxEntries_ = uint16_t( Capacity );

	const Entry& entryAt( size_t i ) const noexcept {
		return i < Capacity ? entries[i] : ( *extraEntries )[i - Capacity];
	}
	Entry& entryAt( size_t i ) noexcept { return i < Capacity ? entries[i] : ( *extraEntries )[i - Capacity]; }

public:
	SwingHitImmunity() = default;
	SwingHitImmunity( const SwingHitImmunity& o )
		: entries( o.entries ),
		  extraEntries( o.extraEntries ? std::make_unique<std::vector<Entry>>( *o.extraEntries ) : nullptr ),
		  count_( o.count_ ), maxEntries_( o.maxEntries_ ) {}
	SwingHitImmunity& operator=( const SwingHitImmunity& o ) {
		if ( this != &o ) {
			entries = o.entries;
			extraEntries = o.extraEntries ? std::make_unique<std::vector<Entry>>( *o.extraEntries ) : nullptr;
			count_ = o.count_;
			maxEntries_ = o.maxEntries_;
		}
		return *this;
	}
	SwingHitImmunity( SwingHitImmunity&& ) noexcept = default;
	SwingHitImmunity& operator=( SwingHitImmunity&& ) noexcept = default;

	void setCapacity( uint32_t maxEntries ) {
		const uint32_t cap = std::clamp<uint32_t>( maxEntries, 1u, 4096u );
		maxEntries_ = uint16_t( cap );
		if ( cap > Capacity ) {
			if ( !extraEntries )
				extraEntries = std::make_unique<std::vector<Entry>>();
			extraEntries->resize( cap - Capacity );
		} else {
			extraEntries.reset();
		}
		if ( count_ > maxEntries_ )
			count_ = maxEntries_;
	}

	size_t capacity() const noexcept { return maxEntries_; }
	void clear() noexcept { count_ = 0u; }
	size_t size() const noexcept { return count_; }

	bool isImmune( ecs::Entity e, uint32_t partId ) const noexcept {
		for ( size_t i = 0u; i < count_; ++i ) {
			const auto& en = entryAt( i );
			if ( en.entity == e && en.partId == partId )
				return true;
		}
		return false;
	}

	bool markHit( ecs::Entity e, uint32_t partId ) noexcept {
		if ( isImmune( e, partId ) || count_ >= maxEntries_ )
			return false;
		if ( count_ >= Capacity && !extraEntries )
			return false;
		entryAt( count_++ ) = Entry{ e, partId };
		return true;
	}
};

namespace sweep_math {

inline float closestPointsSegments( V3 p0, V3 p1, V3 q0, V3 q1, float& outS, float& outT, V3& outC1,
									V3& outC2 ) noexcept {
	const V3 d1 = p1 - p0;
	const V3 d2 = q1 - q0;
	const V3 r = p0 - q0;
	const float a = simd_dot( d1, d1 );
	const float e = simd_dot( d2, d2 );
	const float f = simd_dot( d2, r );

	float s = 0.f;
	float t = 0.f;

	if ( a <= 1.e-10f && e <= 1.e-10f ) {
		outS = 0.f;
		outT = 0.f;
		outC1 = p0;
		outC2 = q0;
		return simd_length_squared( p0 - q0 );
	}
	if ( a <= 1.e-10f ) {
		s = 0.f;
		t = clamp01( f / e );
	} else {
		const float c = simd_dot( d1, r );
		if ( e <= 1.e-10f ) {
			t = 0.f;
			s = clamp01( -c / a );
		} else {
			const float b = simd_dot( d1, d2 );
			const float denom = a * e - b * b;
			if ( denom > 1.e-10f )
				s = clamp01( ( b * f - c * e ) / denom );
			else
				s = 0.f;
			t = ( b * s + f ) / e;
			if ( t < 0.f ) {
				t = 0.f;
				s = clamp01( -c / a );
			} else if ( t > 1.f ) {
				t = 1.f;
				s = clamp01( ( b - c ) / a );
			}
		}
	}
	outS = s;
	outT = t;
	outC1 = p0 + d1 * s;
	outC2 = q0 + d2 * t;
	return simd_length_squared( outC1 - outC2 );
}

inline V3 closestPointOnTriangle( V3 p, V3 a, V3 b, V3 c, float& outBaryV, float& outBaryW ) noexcept {
	const V3 ab = b - a;
	const V3 ac = c - a;
	const V3 ap = p - a;
	const float d1 = simd_dot( ab, ap );
	const float d2 = simd_dot( ac, ap );
	if ( d1 <= 0.f && d2 <= 0.f ) {
		outBaryV = 0.f;
		outBaryW = 0.f;
		return a;
	}
	const V3 bp = p - b;
	const float d3 = simd_dot( ab, bp );
	const float d4 = simd_dot( ac, bp );
	if ( d3 >= 0.f && d4 <= d3 ) {
		outBaryV = 1.f;
		outBaryW = 0.f;
		return b;
	}
	const float vc = d1 * d4 - d3 * d2;
	if ( vc <= 0.f && d1 >= 0.f && d3 <= 0.f ) {
		const float v = d1 / std::max( 1.e-12f, d1 - d3 );
		outBaryV = v;
		outBaryW = 0.f;
		return a + ab * v;
	}
	const V3 cp = p - c;
	const float d5 = simd_dot( ab, cp );
	const float d6 = simd_dot( ac, cp );
	if ( d6 >= 0.f && d5 <= d6 ) {
		outBaryV = 0.f;
		outBaryW = 1.f;
		return c;
	}
	const float vb = d5 * d2 - d1 * d6;
	if ( vb <= 0.f && d2 >= 0.f && d6 <= 0.f ) {
		const float w = d2 / std::max( 1.e-12f, d2 - d6 );
		outBaryV = 0.f;
		outBaryW = w;
		return a + ac * w;
	}
	const float va = d3 * d6 - d5 * d4;
	if ( va <= 0.f && ( d4 - d3 ) >= 0.f && ( d5 - d6 ) >= 0.f ) {
		const float w = ( d4 - d3 ) / std::max( 1.e-12f, ( d4 - d3 ) + ( d5 - d6 ) );
		outBaryV = 1.f - w;
		outBaryW = w;
		return b + ( c - b ) * w;
	}
	const float denom = 1.f / std::max( 1.e-12f, va + vb + vc );
	const float v = vb * denom;
	const float w = vc * denom;
	outBaryV = v;
	outBaryW = w;
	return a + ab * v + ac * w;
}

inline float segmentTriangleDistSq( V3 s0, V3 s1, V3 a, V3 b, V3 c, V3& outSegPt, V3& outTriPt, float& outBaryV,
									float& outBaryW ) noexcept {
	const V3 ab = b - a;
	const V3 ac = c - a;
	const V3 triN = simd_cross( ab, ac );
	const V3 dir = s1 - s0;
	const float denom = -simd_dot( dir, triN );
	if ( std::fabs( denom ) > 1.e-8f ) {
		const V3 ap = s0 - a;
		const float t = simd_dot( ap, triN ) / denom;
		if ( t >= 0.f && t <= 1.f ) {
			const V3 e = simd_cross( dir, ap );
			const float v = -simd_dot( ac, e ) / denom;
			const float w = simd_dot( ab, e ) / denom;
			if ( v >= -1.e-5f && w >= -1.e-5f && ( v + w ) <= 1.00001f ) {
				outBaryV = clamp01( v );
				outBaryW = clamp01( w );
				outSegPt = s0 + dir * t;
				outTriPt = outSegPt;
				return 0.f;
			}
		}
	}

	float bestD2 = std::numeric_limits<float>::max();
	auto considerTriPt = [&]( V3 segPt ) noexcept {
		float bv = 0.f, bw = 0.f;
		const V3 tp = closestPointOnTriangle( segPt, a, b, c, bv, bw );
		const float d2 = simd_length_squared( segPt - tp );
		if ( d2 < bestD2 ) {
			bestD2 = d2;
			outSegPt = segPt;
			outTriPt = tp;
			outBaryV = bv;
			outBaryW = bw;
		}
	};
	considerTriPt( s0 );
	considerTriPt( s1 );

	auto considerEdge = [&]( V3 e0, V3 e1, float v0, float w0, float v1, float w1 ) noexcept {
		float ps = 0.f, pt = 0.f;
		V3 c1{}, c2{};
		const float d2 = closestPointsSegments( s0, s1, e0, e1, ps, pt, c1, c2 );
		if ( d2 < bestD2 ) {
			bestD2 = d2;
			outSegPt = c1;
			outTriPt = c2;
			outBaryV = v0 + ( v1 - v0 ) * pt;
			outBaryW = w0 + ( w1 - w0 ) * pt;
		}
	};
	considerEdge( a, b, 0.f, 0.f, 1.f, 0.f );
	considerEdge( b, c, 1.f, 0.f, 0.f, 1.f );
	considerEdge( c, a, 0.f, 1.f, 0.f, 0.f );
	return bestD2;
}

inline WeaponSocketPose interpolateWeaponPose( const WeaponSocketPose& p0, const WeaponSocketPose& p1,
											   float t ) noexcept {
	const float tc = clamp01( t );
	const V4 r = engine::physics::collision::gjk_math::quatSlerp( p0.rot, p1.rot, tc );
	const V3 hilt = p0.hiltPosCm + ( p1.hiltPosCm - p0.hiltPosCm ) * tc;
	const V3 localBlade0 =
		engine::physics::collision::gjk_math::quatRotateInv( p0.rot, p0.tipPosCm - p0.hiltPosCm );
	const V3 localBlade1 =
		engine::physics::collision::gjk_math::quatRotateInv( p1.rot, p1.tipPosCm - p1.hiltPosCm );
	const V3 localBlade = localBlade0 + ( localBlade1 - localBlade0 ) * tc;
	const V3 tip = hilt + engine::physics::collision::gjk_math::quatRotate( r, localBlade );
	return WeaponSocketPose{ hilt, tip, r };
}

inline float segmentObbDistSq( V3 segA, V3 segB, V3 obbCenter, V4 obbRot, V3 obbHalfExtents, V3& outSegWorld,
							   V3& outObbWorld ) noexcept {
	const V3 lA = engine::physics::collision::gjk_math::quatRotateInv( obbRot, segA - obbCenter );
	const V3 lB = engine::physics::collision::gjk_math::quatRotateInv( obbRot, segB - obbCenter );
	const V3 lo = -obbHalfExtents;
	const V3 hi = obbHalfExtents;

	float bestT = 0.f;
	float bestD2 = std::numeric_limits<float>::max();
	V3 bestClamped{};
	for ( int k = 0; k <= 4; ++k ) {
		const float t = 0.25f * float( k );
		const V3 p = lA + ( lB - lA ) * t;
		const V3 c = simd_clamp( p, lo, hi );
		const float d2 = simd_length_squared( p - c );
		if ( d2 < bestD2 ) {
			bestD2 = d2;
			bestT = t;
			bestClamped = c;
		}
	}
	float tLo = std::max( 0.f, bestT - 0.25f );
	float tHi = std::min( 1.f, bestT + 0.25f );
	for ( int iter = 0; iter < 6; ++iter ) {
		const float m1 = tLo + ( tHi - tLo ) * 0.38196601f;
		const float m2 = tHi - ( tHi - tLo ) * 0.38196601f;
		const V3 p1 = lA + ( lB - lA ) * m1;
		const V3 p2 = lA + ( lB - lA ) * m2;
		const V3 c1 = simd_clamp( p1, lo, hi );
		const V3 c2 = simd_clamp( p2, lo, hi );
		const float d1 = simd_length_squared( p1 - c1 );
		const float d2 = simd_length_squared( p2 - c2 );
		if ( d1 < d2 ) {
			tHi = m2;
			if ( d1 < bestD2 ) {
				bestD2 = d1;
				bestT = m1;
				bestClamped = c1;
			}
		} else {
			tLo = m1;
			if ( d2 < bestD2 ) {
				bestD2 = d2;
				bestT = m2;
				bestClamped = c2;
			}
		}
	}
	outSegWorld = segA + ( segB - segA ) * bestT;
	outObbWorld = obbCenter + engine::physics::collision::gjk_math::quatRotate( obbRot, bestClamped );
	return bestD2;
}

} // namespace sweep_math

template <size_t ImmunityCap = kMaxSwingImmunityEntries>
inline size_t sweepWeaponHitbox( const WeaponSocketPose& pose0, const WeaponSocketPose& pose1,
								 const MoveStrikeProfile& strike, float dtSec,
								 std::span<const HurtboxVolume> hurtboxes,
								 SwingHitImmunity<ImmunityCap>& immunity, std::span<SweptHitResult> outHits,
								 uint32_t substeps = 8u ) noexcept {
	if ( hurtboxes.empty() || outHits.empty() )
		return 0u;
	const uint32_t nSub = std::clamp( substeps, 1u, 256u );
	const float weaponRadius =
		strike.volumeShape == HitVolumeShape::Capsule
			? std::max( 0.5f, strike.capsuleRadiusCm )
			: std::max( 0.5f, std::min( strike.obbHalfExtentsCm.y, strike.obbHalfExtentsCm.z ) );
	const float obbBoundR =
		strike.volumeShape == HitVolumeShape::OBB ? simd_length( strike.obbHalfExtentsCm ) : weaponRadius;

	std::array<WeaponSocketPose, 65> inlinePoses{};
	std::vector<WeaponSocketPose> extraPoses{};
	WeaponSocketPose* subPoses = inlinePoses.data();
	if ( nSub > 64u ) {
		extraPoses.resize( size_t( nSub ) + 1u );
		subPoses = extraPoses.data();
	}
	V3 sweepMin{ 1.e30f, 1.e30f, 1.e30f };
	V3 sweepMax{ -1.e30f, -1.e30f, -1.e30f };
	for ( uint32_t k = 0u; k <= nSub; ++k ) {
		const float t = float( k ) / float( nSub );
		subPoses[k] = sweep_math::interpolateWeaponPose( pose0, pose1, t );
		sweepMin = simd_min( sweepMin, simd_min( subPoses[k].hiltPosCm, subPoses[k].tipPosCm ) );
		sweepMax = simd_max( sweepMax, simd_max( subPoses[k].hiltPosCm, subPoses[k].tipPosCm ) );
	}
	const V3 padV{ obbBoundR, obbBoundR, obbBoundR };
	sweepMin -= padV;
	sweepMax += padV;

	size_t hitCount = 0u;
	const float invDt = dtSec > 1.e-6f ? ( 1.f / dtSec ) : 60.f;

	for ( size_t base = 0u; base < hurtboxes.size() && hitCount < outHits.size(); base += 4u ) {
		alignas( 16 ) float bMinX[4]{ 1.e30f, 1.e30f, 1.e30f, 1.e30f };
		alignas( 16 ) float bMinY[4]{ 1.e30f, 1.e30f, 1.e30f, 1.e30f };
		alignas( 16 ) float bMinZ[4]{ 1.e30f, 1.e30f, 1.e30f, 1.e30f };
		alignas( 16 ) float bMaxX[4]{ -1.e30f, -1.e30f, -1.e30f, -1.e30f };
		alignas( 16 ) float bMaxY[4]{ -1.e30f, -1.e30f, -1.e30f, -1.e30f };
		alignas( 16 ) float bMaxZ[4]{ -1.e30f, -1.e30f, -1.e30f, -1.e30f };

		const size_t tileCount = std::min<size_t>( 4u, hurtboxes.size() - base );
		for ( size_t lane = 0u; lane < tileCount; ++lane ) {
			const auto& hb = hurtboxes[base + lane];
			if ( !hb.active || immunity.isImmune( hb.entity, hb.partId ) )
				continue;
			const V3 rV{ hb.radiusCm, hb.radiusCm, hb.radiusCm };
			const V3 lo = simd_min( hb.segACm, hb.segBCm ) - rV;
			const V3 hi = simd_max( hb.segACm, hb.segBCm ) + rV;
			bMinX[lane] = lo.x;
			bMinY[lane] = lo.y;
			bMinZ[lane] = lo.z;
			bMaxX[lane] = hi.x;
			bMaxY[lane] = hi.y;
			bMaxZ[lane] = hi.z;
		}

		uint32_t mask = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
		const uint32x4_t ox = vandq_u32( vcleq_f32( vld1q_f32( bMinX ), vdupq_n_f32( sweepMax.x ) ),
										 vcgeq_f32( vld1q_f32( bMaxX ), vdupq_n_f32( sweepMin.x ) ) );
		const uint32x4_t oy = vandq_u32( vcleq_f32( vld1q_f32( bMinY ), vdupq_n_f32( sweepMax.y ) ),
										 vcgeq_f32( vld1q_f32( bMaxY ), vdupq_n_f32( sweepMin.y ) ) );
		const uint32x4_t oz = vandq_u32( vcleq_f32( vld1q_f32( bMinZ ), vdupq_n_f32( sweepMax.z ) ),
										 vcgeq_f32( vld1q_f32( bMaxZ ), vdupq_n_f32( sweepMin.z ) ) );
		const uint32x4_t ov = vandq_u32( vandq_u32( ox, oy ), oz );
		static constexpr uint32_t kLaneBits[4] = { 1u, 2u, 4u, 8u };
		mask = vaddvq_u32( vandq_u32( ov, vld1q_u32( kLaneBits ) ) );
#else
		for ( size_t lane = 0u; lane < tileCount; ++lane ) {
			if ( bMinX[lane] <= sweepMax.x && bMaxX[lane] >= sweepMin.x && bMinY[lane] <= sweepMax.y &&
				 bMaxY[lane] >= sweepMin.y && bMinZ[lane] <= sweepMax.z && bMaxZ[lane] >= sweepMin.z )
				mask |= ( 1u << lane );
		}
#endif

		while ( mask != 0u && hitCount < outHits.size() ) {
			const size_t lane = size_t( std::countr_zero( mask ) );
			mask &= mask - 1u;
			const size_t idx = base + lane;
			const auto& hb = hurtboxes[idx];
			const float sumR = weaponRadius + std::max( 0.1f, hb.radiusCm );
			const float sumR2 = sumR * sumR;

			bool hitFound = false;
			float hitToi = 1.f;
			float hitBladeU = 0.65f;
			V3 hitPtWorld{};
			V3 hitNormal{};
			V3 hitVelMps{};

			for ( uint32_t k = 0u; k < nSub; ++k ) {
				const auto& wp0 = subPoses[k];
				const auto& wp1 = subPoses[k + 1u];
				const float t0 = float( k ) / float( nSub );
				const float t1 = float( k + 1u ) / float( nSub );

				if ( strike.volumeShape == HitVolumeShape::OBB ) {
					const V3 midCenter =
						0.25f * ( wp0.hiltPosCm + wp0.tipPosCm + wp1.hiltPosCm + wp1.tipPosCm );
					const V4 midRot = engine::physics::collision::gjk_math::quatSlerp( wp0.rot, wp1.rot, 0.5f );
					V3 segPt{}, obbPt{};
					const float d2 = sweep_math::segmentObbDistSq( hb.segACm, hb.segBCm, midCenter, midRot,
																   strike.obbHalfExtentsCm, segPt, obbPt );
					if ( d2 <= hb.radiusCm * hb.radiusCm ) {
						hitFound = true;
						hitToi = 0.5f * ( t0 + t1 );
						const V3 midHilt = 0.5f * ( wp0.hiltPosCm + wp1.hiltPosCm );
						const V3 midBlade = 0.5f * ( wp0.tipPosCm + wp1.tipPosCm ) - midHilt;
						const float bl2 = simd_length_squared( midBlade );
						hitBladeU =
							bl2 > 1.e-6f ? clamp01( simd_dot( obbPt - midHilt, midBlade ) / bl2 ) : 0.65f;
						hitPtWorld = 0.5f * ( segPt + obbPt );
						const V3 p0AtU = wp0.hiltPosCm + ( wp0.tipPosCm - wp0.hiltPosCm ) * hitBladeU;
						const V3 p1AtU = wp1.hiltPosCm + ( wp1.tipPosCm - wp1.hiltPosCm ) * hitBladeU;
						hitVelMps = ( p1AtU - p0AtU ) * ( 0.01f * invDt * float( nSub ) );
						hitNormal = safeNormalize( obbPt - segPt, safeNormalize( -hitVelMps ) );
						break;
					}
					// Fall through to continuous swept blade-ribbon test so angular OBB swings never tunnel!
				}

				V3 sPtA{}, tPtA{};
				float vA = 0.f, wA = 0.f;
				const float d2A = sweep_math::segmentTriangleDistSq(
					hb.segACm, hb.segBCm, wp0.hiltPosCm, wp0.tipPosCm, wp1.tipPosCm, sPtA, tPtA, vA, wA );

				V3 sPtB{}, tPtB{};
				float vB = 0.f, wB = 0.f;
				const float d2B = sweep_math::segmentTriangleDistSq(
					hb.segACm, hb.segBCm, wp0.hiltPosCm, wp1.tipPosCm, wp1.hiltPosCm, sPtB, tPtB, vB, wB );

				if ( d2A <= sumR2 || d2B <= sumR2 ) {
					hitFound = true;
					if ( d2A <= d2B ) {
						hitToi = t0 + ( t1 - t0 ) * clamp01( wA );
						hitBladeU = clamp01( vA + wA );
						hitPtWorld = 0.5f * ( sPtA + tPtA );
						const V3 p0AtU = wp0.hiltPosCm + ( wp0.tipPosCm - wp0.hiltPosCm ) * hitBladeU;
						const V3 p1AtU = wp1.hiltPosCm + ( wp1.tipPosCm - wp1.hiltPosCm ) * hitBladeU;
						hitVelMps = ( p1AtU - p0AtU ) * ( 0.01f * invDt * float( nSub ) );
						hitNormal = safeNormalize( tPtA - sPtA, safeNormalize( -hitVelMps ) );
					} else {
						hitToi = t0 + ( t1 - t0 ) * clamp01( vB + wB );
						hitBladeU = clamp01( vB );
						hitPtWorld = 0.5f * ( sPtB + tPtB );
						const V3 p0AtU = wp0.hiltPosCm + ( wp0.tipPosCm - wp0.hiltPosCm ) * hitBladeU;
						const V3 p1AtU = wp1.hiltPosCm + ( wp1.tipPosCm - wp1.hiltPosCm ) * hitBladeU;
						hitVelMps = ( p1AtU - p0AtU ) * ( 0.01f * invDt * float( nSub ) );
						hitNormal = safeNormalize( tPtB - sPtB, safeNormalize( -hitVelMps ) );
					}
					break;
				}
			}

			if ( hitFound ) {
				(void)immunity.markHit( hb.entity, hb.partId );
				outHits[hitCount++] = SweptHitResult{
					hb.entity, uint32_t( idx ), hb.partId, hb.hitZone, hitToi,
					hitBladeU, hitPtWorld,		hitNormal, hitVelMps,
				};
			}
		}
	}

	if ( hitCount > 1u ) {
		std::sort( outHits.begin(), outHits.begin() + ptrdiff_t( hitCount ),
				   []( const SweptHitResult& a, const SweptHitResult& b ) {
					   if ( a.toi != b.toi )
						   return a.toi < b.toi;
					   return a.targetIndex < b.targetIndex;
				   } );
	}
	return hitCount;
}

// ============================================================================
// Ultra-Compact Per-Actor ActionTimelineInstance (<= 432 bytes, 0 allocs!)
// ============================================================================

struct ActionStepOutput {
	uint32_t previousMoveId = kInvalidMoveId;
	uint32_t currentMoveId = kInvalidMoveId;
	uint32_t currentFrame = 0u;
	uint16_t activeWindowMask = 0u;
	uint16_t activeCancelChannels = 0u;
	int32_t activeStrikeProfileIdx = -1;
	float exertionDelta = 0.f;
	bool enteredActiveHitbox = false;
	bool exitedActiveHitbox = false;
	bool branchedToNewMove = false;
	bool moveCompleted = false;
};

class ActionTimelineInstance {
	static constexpr uint8_t kBitHitConfirmed = 1u << 0u;
	static constexpr uint8_t kBitParryConfirmed = 1u << 1u;
	static constexpr uint8_t kBitAnyHitDuringMove = 1u << 2u;
	static constexpr uint8_t kBitStartupCostPaid = 1u << 3u;

	CombatInputBuffer inputBuffer{};
	SwingHitImmunity<kMaxSwingImmunityEntries> swingImmunity{};
	uint32_t activeMoveId = kInvalidMoveId;
	float framePos = 0.f;
	uint16_t curFrame = 0u;
	uint16_t prevWindowMask = 0u;
	uint16_t hitConfirmCancelBonusQ8_ = 512u; // Q8.8 frames (default 2.0f == ActionTimelineConfig default)
	uint8_t stateFlags = 0u;

public:
	void configure( const ActionTimelineConfig& cfg ) {
		inputBuffer.setCapacity( cfg.maxBufferedInputs );
		swingImmunity.setCapacity( cfg.maxSwingImmunityEntries );
		const float clampedBonus = std::clamp( cfg.defaultHitConfirmCancelBonusFrames, 0.0f, 120.0f );
		hitConfirmCancelBonusQ8_ = static_cast<uint16_t>( std::lround( clampedBonus * 256.0f ) );
	}

	float hitConfirmCancelBonusFrames() const noexcept {
		return float( hitConfirmCancelBonusQ8_ ) * ( 1.0f / 256.0f );
	}

	bool startMove( uint32_t moveId, const ActionMoveSet& moveSet ) noexcept {
		const ActionMoveData* m = moveSet.find( moveId );
		if ( !m )
			return false;
		activeMoveId = moveId;
		framePos = 0.f;
		curFrame = 0u;
		prevWindowMask = 0u;
		stateFlags = 0u;
		swingImmunity.clear();
		return true;
	}

	void stopMove() noexcept {
		activeMoveId = kInvalidMoveId;
		framePos = 0.f;
		curFrame = 0u;
		prevWindowMask = 0u;
		stateFlags = 0u;
		swingImmunity.clear();
	}

	void notifyHitConfirmed() noexcept { stateFlags |= ( kBitHitConfirmed | kBitAnyHitDuringMove ); }
	void notifyParryConfirmed() noexcept { stateFlags |= kBitParryConfirmed; }

	CombatInputBuffer& buffer() noexcept { return inputBuffer; }
	const CombatInputBuffer& buffer() const noexcept { return inputBuffer; }
	SwingHitImmunity<kMaxSwingImmunityEntries>& immunity() noexcept { return swingImmunity; }
	const SwingHitImmunity<kMaxSwingImmunityEntries>& immunity() const noexcept { return swingImmunity; }

	bool isIdle() const noexcept { return activeMoveId == kInvalidMoveId; }
	uint32_t currentMoveId() const noexcept { return activeMoveId; }
	uint32_t currentFrame() const noexcept { return curFrame; }
	float exactFramePos() const noexcept { return framePos; }
	uint16_t currentWindowMask() const noexcept { return prevWindowMask; }
	bool isHitConfirmed() const noexcept { return ( stateFlags & kBitHitConfirmed ) != 0u; }
	bool isParryConfirmed() const noexcept { return ( stateFlags & kBitParryConfirmed ) != 0u; }

	ActionStepOutput step( float dtGlobalSec, float localTimeScale, const ActionMoveSet& moveSet,
						   float armCapacity01 = 1.0f ) noexcept {
		ActionStepOutput out{};
		const float dt = std::max( 0.f, dtGlobalSec );
		inputBuffer.advanceTime( dt );

		out.previousMoveId = activeMoveId;
		out.currentMoveId = activeMoveId;
		if ( activeMoveId == kInvalidMoveId )
			return out;

		const ActionMoveData* move = moveSet.find( activeMoveId );
		if ( !move ) {
			stopMove();
			out.currentMoveId = kInvalidMoveId;
			return out;
		}

		// 1. Check legal cancel branch on current exact frame BEFORE advancing past it!
		const float hitConfirmBonus = isHitConfirmed() ? hitConfirmCancelBonusFrames() : 0.0f;
		uint16_t cancelCh = move->activeCancelChannelsAtFrame( curFrame, hitConfirmBonus );
		if ( cancelCh != 0u ) {
			const int32_t branchIdx = inputBuffer.resolveAndConsumeBranch( *move, cancelCh, isHitConfirmed(),
																		   isParryConfirmed(), armCapacity01 );
			if ( branchIdx >= 0 ) {
				const uint32_t nextId = move->branches[size_t( branchIdx )].nextMoveId;
				if ( startMove( nextId, moveSet ) ) {
					out.branchedToNewMove = true;
					out.currentMoveId = activeMoveId;
					move = moveSet.find( activeMoveId );
				}
			}
		}

		// 2. Advance exact frame cursor under contact-local time dilation.
		const float dtLocal = dt * std::max( 0.f, localTimeScale );
		const float nextPos = framePos + dtLocal * float( move->fps );
		const uint32_t nextFrame = uint32_t( std::floor( nextPos + 1.e-5f ) );

		if ( !out.branchedToNewMove && nextFrame > uint32_t( curFrame ) ) {
			const uint32_t scanEnd = std::min<uint32_t>( nextFrame, move->totalFrames );
			for ( uint32_t f = uint32_t( curFrame ) + 1u; f <= scanEnd; ++f ) {
				const uint16_t ch = move->activeCancelChannelsAtFrame( f, hitConfirmBonus );
				if ( ch != 0u ) {
					const int32_t bi = inputBuffer.resolveAndConsumeBranch( *move, ch, isHitConfirmed(),
																			isParryConfirmed(), armCapacity01 );
					if ( bi >= 0 ) {
						const uint32_t nextId = move->branches[size_t( bi )].nextMoveId;
						if ( startMove( nextId, moveSet ) ) {
							out.branchedToNewMove = true;
							out.currentMoveId = activeMoveId;
							move = moveSet.find( activeMoveId );
							break;
						}
					}
				}
			}
		}

		const uint32_t prevFrame = curFrame;
		const bool wasActive = hasWindowFlag( prevWindowMask, ActionWindowKind::ActiveHitbox );
		const bool includeStartFrame = ( stateFlags & kBitStartupCostPaid ) == 0u;
		if ( includeStartFrame ) {
			out.exertionDelta += move->exertion.startupCost;
			stateFlags |= kBitStartupCostPaid;
		}
		bool sawActive = false;
		bool enteredAny = false;
		bool exitedAny = false;
		int32_t crossedProfile = -1;

		auto evalCrossedActive = [&]( uint32_t fromFrame, uint32_t toFrame, bool startActive,
									  bool includeFromFrame ) noexcept {
			bool prevFActive = startActive;
			if ( toFrame > fromFrame ) {
				const uint32_t firstF = includeFromFrame ? fromFrame : ( fromFrame + 1u );
				const uint32_t lastF = std::min<uint32_t>( toFrame, uint32_t( move->totalFrames ) );
				for ( uint32_t f = firstF; f <= lastF; ++f ) {
					const bool fActive =
						( f < uint32_t( move->totalFrames ) ) &&
						hasWindowFlag( move->windowMaskAtFrame( f ), ActionWindowKind::ActiveHitbox );
					if ( !prevFActive && fActive )
						enteredAny = true;
					if ( prevFActive && !fActive )
						exitedAny = true;
					if ( fActive ) {
						sawActive = true;
						if ( crossedProfile < 0 )
							crossedProfile = move->activeStrikeProfileIndexAtFrame( f );
					}
					prevFActive = fActive;
				}
			} else {
				const bool fActive =
					( toFrame < uint32_t( move->totalFrames ) ) &&
					hasWindowFlag( move->windowMaskAtFrame( toFrame ), ActionWindowKind::ActiveHitbox );
				enteredAny = !startActive && fActive;
				exitedAny = startActive && !fActive;
				sawActive = fActive;
				if ( fActive )
					crossedProfile = move->activeStrikeProfileIndexAtFrame( toFrame );
			}
		};

		if ( !out.branchedToNewMove ) {
			framePos = nextPos;
			if ( nextFrame >= uint32_t( move->totalFrames ) ) {
				evalCrossedActive( prevFrame, nextFrame, wasActive, includeStartFrame );
				out.enteredActiveHitbox = enteredAny;
				out.exitedActiveHitbox = exitedAny;
				if ( sawActive ) {
					out.activeWindowMask |= windowFlag( ActionWindowKind::ActiveHitbox );
					out.activeStrikeProfileIdx = crossedProfile;
				}
				if ( ( stateFlags & kBitAnyHitDuringMove ) == 0u && move->strikeProfileCount > 0u )
					out.exertionDelta += move->exertion.whiffPenalty;
				out.moveCompleted = true;
				stopMove();
				out.currentMoveId = kInvalidMoveId;
				return out;
			}
			curFrame = static_cast<uint16_t>( nextFrame );
			evalCrossedActive( prevFrame, nextFrame, wasActive, includeStartFrame );
		} else {
			evalCrossedActive( 0u, curFrame, false, true );
		}

		// 3. Evaluate active windows & continuous exertion curve.
		const uint16_t mask = move->windowMaskAtFrame( curFrame );
		const bool isActive = hasWindowFlag( mask, ActionWindowKind::ActiveHitbox );
		out.enteredActiveHitbox = enteredAny;
		out.exitedActiveHitbox = exitedAny;
		if ( out.enteredActiveHitbox )
			swingImmunity.clear();

		const float progress01 =
			move->totalFrames > 0u ? clamp01( framePos / float( move->totalFrames ) ) : 0.f;
		if ( hasWindowFlag( mask, ActionWindowKind::Recovery ) && !isActive && !sawActive ) {
			out.exertionDelta -= move->exertion.recoveryBreathRate * dtLocal;
		} else {
			out.exertionDelta +=
				move->exertion.activeCostPerSec * move->exertion.sampleCurve( progress01 ) * dtLocal;
		}

		const float outHitConfirmBonus = isHitConfirmed() ? hitConfirmCancelBonusFrames() : 0.0f;
		const uint16_t outCancelChannels = move->activeCancelChannelsAtFrame( curFrame, outHitConfirmBonus );
		const uint16_t effMask =
			outCancelChannels != 0u ? uint16_t( mask | windowFlag( ActionWindowKind::CancelBranch ) ) : mask;
		prevWindowMask = effMask;
		out.currentFrame = curFrame;
		out.activeWindowMask =
			sawActive ? uint16_t( effMask | windowFlag( ActionWindowKind::ActiveHitbox ) ) : effMask;
		out.activeCancelChannels = outCancelChannels;
		const int32_t curProfile = move->activeStrikeProfileIndexAtFrame( curFrame );
		out.activeStrikeProfileIdx = curProfile >= 0 ? curProfile : crossedProfile;
		return out;
	}

	MotionWarpResult evaluateCurrentWarp( const ActionMoveSet& moveSet, MotionWarpQuery q,
										  const ActionTimelineConfig& cfg = {} ) const noexcept {
		const ActionMoveData* move = moveSet.find( activeMoveId );
		if ( !move || !move->hasMotionWarp() || !move->motionWarp.frames.contains( curFrame ) ) {
			MotionWarpResult passthrough{};
			passthrough.warpedRootDeltaCm = q.authoredRootDeltaCm;
			passthrough.warpedYawDeltaRad = q.authoredYawDeltaRad;
			passthrough.appliedStrideScale = 1.0f;
			return passthrough;
		}
		const float remFrames = std::max( 1.0f, float( move->motionWarp.frames.endFrame ) - framePos );
		q.remainingWarpSec = remFrames / float( std::max<uint16_t>( 1u, move->fps ) );
		return evaluateMotionWarp( move->motionWarp, q, cfg );
	}
};
static_assert( sizeof( ActionTimelineInstance ) <= 448u, "ActionTimelineInstance must remain 10x+ compact" );

} // namespace engine::combat
