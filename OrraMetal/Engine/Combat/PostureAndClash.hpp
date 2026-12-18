#pragma once

#include "Engine/Combat/ActionTimeline.hpp"
#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace engine::combat {

using engine::core::V3;

// ============================================================================
// Unified Physically-Grounded Stance, Posture, Poise, Deflect, Clash &
// Contact-Local Time-Dilation (Hitstop) Solver
//
// Ultra-compact per-actor footprint:
//   - PostureState           <= 72 bytes (zero alignment padding waste)
//   - LocalTimeDilationState <= 28 bytes (quantized 4-key curve, exact float clock)
// Composes directly on DamageModel.hpp (blade-edge leverage, Center of
// Percussion, multi-layer armor & energy conservation) and emits directional
// additive physics recoil impulses directly consumable by ArticulatedRagdoll.hpp.
// ============================================================================

struct PostureAndClashConfig {
	float defaultMaxPosture = 100.0f;
	float defaultMaxPoise = 60.0f;
	float basePostureRegenPerSec = 14.0f;
	float postureRegenDelaySec = 0.85f;
	float guardHoldRegenScale = 0.35f;
	float fatiguedRegenScale = 0.45f;
	float poiseRegenPerSec = 18.0f;
	float perfectDeflectWindowSec = 0.055f;
	float timedParryWindowSec = 0.125f;
	float clashSimultaneityWindowSec = 0.065f;
	float guardBreakStaggerSec = 1.65f;
	float riposteWindowSec = 1.40f;
	float riposteDamageMultiplier = 2.40f;
	float hyperArmorPoiseMultiplier = 2.20f;
	float deflectPostureTransferScale = 1.35f;
	float hitstopMinTimeScale = 0.04f;
	float hitstopMaxDurationSec = 0.22f;
	float ragdollRecoilImpulseScale = 1.0f;

	[[nodiscard]] static engine::core::ConfigResult<PostureAndClashConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PostureAndClashConfig cfg{};
		cfg.defaultMaxPosture = r.requireFloat( "default_max_posture", 10.f, 1000000.f );
		cfg.defaultMaxPoise = r.requireFloat( "default_max_poise", 5.f, 1000000.f );
		cfg.basePostureRegenPerSec = r.requireFloat( "base_posture_regen_per_sec", 0.f, 100000.f );
		cfg.postureRegenDelaySec = r.requireFloat( "posture_regen_delay_sec", 0.f, 60.f );
		cfg.guardHoldRegenScale = r.requireFloat( "guard_hold_regen_scale", 0.f, 10.f );
		cfg.fatiguedRegenScale = r.requireFloat( "fatigued_regen_scale", 0.f, 10.f );
		cfg.poiseRegenPerSec = r.requireFloat( "poise_regen_per_sec", 0.f, 100000.f );
		cfg.perfectDeflectWindowSec = r.requireFloat( "perfect_deflect_window_sec", 0.005f, 2.0f );
		cfg.timedParryWindowSec = r.requireFloat( "timed_parry_window_sec", 0.01f, 5.0f );
		cfg.clashSimultaneityWindowSec = r.requireFloat( "clash_simultaneity_window_sec", 0.005f, 2.0f );
		cfg.guardBreakStaggerSec = r.requireFloat( "guard_break_stagger_sec", 0.05f, 60.f );
		cfg.riposteWindowSec = r.requireFloat( "riposte_window_sec", 0.05f, 60.f );
		cfg.riposteDamageMultiplier = r.requireFloat( "riposte_damage_multiplier", 1.0f, 100.f );
		cfg.hyperArmorPoiseMultiplier = r.requireFloat( "hyper_armor_poise_multiplier", 1.0f, 100.f );
		cfg.deflectPostureTransferScale = r.requireFloat( "deflect_posture_transfer_scale", 0.1f, 20.f );
		cfg.hitstopMinTimeScale = r.requireFloat( "hitstop_min_time_scale", 0.001f, 1.0f );
		cfg.hitstopMaxDurationSec = r.requireFloat( "hitstop_max_duration_sec", 0.005f, 5.0f );
		cfg.ragdollRecoilImpulseScale = r.requireFloat( "ragdoll_recoil_impulse_scale", 0.0f, 25.f );
		if ( r.ok() && cfg.timedParryWindowSec < cfg.perfectDeflectWindowSec ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "timed_parry_window_sec",
					"timed_parry_window_sec must be >= perfect_deflect_window_sec" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<PostureAndClashConfig>( std::move( st ).error() );
		return engine::core::configOk<PostureAndClashConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PostureAndClashConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PostureAndClashConfig>( "Combat/PostureAndClash" );
	}
};

// ============================================================================
// Stance Phases, Typed EventBus Events & Ragdoll Additive Recoil Bridge
// ============================================================================

enum class StancePhase : uint8_t {
	Neutral = 0u,
	Guarding = 1u,
	ParryActive = 2u,
	Clashed = 3u,
	Staggered = 4u,
	GuardBroken = 5u,
	RiposteVulnerable = 6u,
	Riposting = 7u,
};

enum class ClashOutcome : uint8_t {
	None = 0u,
	MutualRebound = 1u,
	SideAWins = 2u,
	SideBWins = 3u,
	DoubleGuardBreak = 4u,
};

struct PerfectDeflectEvent {
	static constexpr size_t kRingCapacity = 256u;
	ecs::Entity defender{};
	ecs::Entity attacker{};
	float worldPosCm[3]{};
	float attackerPostureDamage = 0.f;
	float sparkIntensity = 0.f;
	float shockwaveRadiusCm = 0.f;
	uint32_t consecutiveDeflects = 0u;
	uint8_t bladeZone = 0u;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<PerfectDeflectEvent> );

struct PostureBreakEvent {
	static constexpr size_t kRingCapacity = 256u;
	ecs::Entity brokenEntity{};
	ecs::Entity breakerEntity{};
	float worldPosCm[3]{};
	float riposteWindowSec = 0.f;
	float staggerDurationSec = 0.f;
	bool fromPerfectDeflect = false;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<PostureBreakEvent> );

struct BladeClashEvent {
	static constexpr size_t kRingCapacity = 256u;
	ecs::Entity entityA{};
	ecs::Entity entityB{};
	float worldPosCm[3]{};
	float dominanceMarginNs = 0.f;
	float sparkIntensity = 0.f;
	ClashOutcome outcome = ClashOutcome::MutualRebound;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<BladeClashEvent> );

struct RiposteExecutedEvent {
	static constexpr size_t kRingCapacity = 128u;
	ecs::Entity attacker{};
	ecs::Entity victim{};
	float worldPosCm[3]{};
	float criticalDamage = 0.f;
	float knockbackImpulseNs = 0.f;
};
static_assert( std::is_trivially_copyable_v<RiposteExecutedEvent> );

struct RagdollRecoilImpulse {
	uint32_t targetBoneIndex = 2u;
	V3 worldImpulseNs{};
	V3 worldHitPointCm{};
	float staggerTorqueNm = 0.f;
	bool applied = false;
	bool triggersKnockdown = false;

	engine::physics::ragdoll::HitImpulseMsg toRagdollMsg() const noexcept {
		return engine::physics::ragdoll::HitImpulseMsg{ targetBoneIndex, worldImpulseNs, worldHitPointCm };
	}

	engine::physics::ragdoll::HitImpulseReply
	applyToRig( engine::physics::ragdoll::ArticulatedRig& rig ) const noexcept {
		if ( !applied )
			return {};
		const uint32_t clampedBone =
			rig.bones.empty() ? 0u : std::min<uint32_t>( targetBoneIndex, uint32_t( rig.bones.size() - 1u ) );
		return rig.applyHitImpulse( clampedBone, worldImpulseNs, worldHitPointCm );
	}
};

// ============================================================================
// Compact Contact-Local Time Dilation (Hitstop) Curve Engine (28 bytes!)
// ============================================================================

enum class HitstopCurveKind : uint8_t {
	StepEaseOut = 0u,
	SharpFreezeRamp = 1u,
	BellDip = 2u,
	Custom4Key = 3u,
};

struct LocalTimeDilationState {
	float elapsedSec = 0.f;
	float durationSec = 0.f;
	float minScale = 0.04f;
	float currentScale = 1.0f;
	uint32_t pairContactId = 0u;
	uint8_t flagsAndCurve = uint8_t( HitstopCurveKind::SharpFreezeRamp ) << 1u; // bit0=active, bits1..3=curve
	std::array<uint8_t, 4> customKeysQ8{ 10u, 13u, 89u, 255u };

	constexpr bool isActive() const noexcept { return ( flagsAndCurve & 1u ) != 0u; }
	constexpr HitstopCurveKind curveKind() const noexcept {
		return static_cast<HitstopCurveKind>( ( flagsAndCurve >> 1u ) & 7u );
	}

	void setCustomKeys( float k0, float k1, float k2, float k3 ) noexcept {
		customKeysQ8[0] = uint8_t( std::lround( clamp01( k0 ) * 255.f ) );
		customKeysQ8[1] = uint8_t( std::lround( clamp01( k1 ) * 255.f ) );
		customKeysQ8[2] = uint8_t( std::lround( clamp01( k2 ) * 255.f ) );
		customKeysQ8[3] = uint8_t( std::lround( clamp01( k3 ) * 255.f ) );
	}

	void trigger( float durationS, float minTimeScale,
				  HitstopCurveKind kind = HitstopCurveKind::SharpFreezeRamp, uint32_t contactId = 0u,
				  float maxDurCap = 0.25f ) noexcept {
		const float dur = std::clamp( durationS, 0.f, maxDurCap );
		if ( dur <= 1.e-5f )
			return;
		flagsAndCurve = uint8_t( 1u | ( ( static_cast<uint8_t>( kind ) & 7u ) << 1u ) );
		elapsedSec = 0.f;
		durationSec = dur;
		minScale = std::clamp( minTimeScale, 0.001f, 1.0f );
		currentScale = minScale;
		pairContactId = contactId;
	}

	void clear() noexcept {
		flagsAndCurve &= uint8_t( ~1u );
		elapsedSec = 0.f;
		durationSec = 0.f;
		currentScale = 1.0f;
		pairContactId = 0u;
	}

	float sampleCurve( float u01 ) const noexcept {
		const float u = clamp01( u01 );
		switch ( curveKind() ) {
			case HitstopCurveKind::StepEaseOut: {
				const float smooth = u * u * ( 3.f - 2.f * u );
				return minScale + ( 1.f - minScale ) * smooth;
			}
			case HitstopCurveKind::SharpFreezeRamp: {
				if ( u < 0.60f )
					return minScale;
				const float r = clamp01( ( u - 0.60f ) * 2.5f );
				const float smooth = r * r * ( 3.f - 2.f * r );
				return minScale + ( 1.f - minScale ) * smooth;
			}
			case HitstopCurveKind::BellDip: {
				const float centered = u < 0.35f ? ( u / 0.35f ) : ( ( u - 0.35f ) / 0.65f );
				const float dip =
					0.5f * ( 1.f + std::cos( kPiF * ( u < 0.35f ? ( 1.f - centered ) : centered ) ) );
				return 1.f - ( 1.f - minScale ) * dip;
			}
			case HitstopCurveKind::Custom4Key: {
				const float s = u * 3.f;
				const size_t i0 = std::min<size_t>( size_t( s ), 2u );
				const float frac = s - float( i0 );
				const float kA = float( customKeysQ8[i0] ) * ( 1.f / 255.f );
				const float kB = float( customKeysQ8[i0 + 1u] ) * ( 1.f / 255.f );
				return clamp01( kA + ( kB - kA ) * frac );
			}
		}
		return 1.0f;
	}

	float advance( float dtGlobalSec ) noexcept {
		const float dt = std::max( 0.f, dtGlobalSec );
		if ( !isActive() || durationSec <= 1.e-6f || dt <= 0.f ) {
			currentScale = 1.0f;
			return dt;
		}
		const float t0 = elapsedSec;
		const float t1 = t0 + dt;
		if ( t1 <= durationSec ) {
			const float u0 = t0 / durationSec;
			const float uM = ( 0.5f * ( t0 + t1 ) ) / durationSec;
			const float u1 = t1 / durationSec;
			const float avgScale =
				( sampleCurve( u0 ) + 4.f * sampleCurve( uM ) + sampleCurve( u1 ) ) * ( 1.f / 6.f );
			elapsedSec = t1;
			currentScale = sampleCurve( u1 );
			if ( elapsedSec >= durationSec - 1.e-6f ) {
				flagsAndCurve &= uint8_t( ~1u );
				currentScale = 1.0f;
			}
			return dt * avgScale;
		}
		const float inHitstopDt = std::max( 0.f, durationSec - t0 );
		const float freeDt = dt - inHitstopDt;
		const float u0 = clamp01( t0 / durationSec );
		const float uM = clamp01( ( t0 + 0.5f * inHitstopDt ) / durationSec );
		const float avgScale = ( sampleCurve( u0 ) + 4.f * sampleCurve( uM ) + 1.0f ) * ( 1.f / 6.f );
		flagsAndCurve &= uint8_t( ~1u );
		elapsedSec = durationSec;
		currentScale = 1.0f;
		return inHitstopDt * avgScale + freeDt;
	}
};
static_assert( sizeof( LocalTimeDilationState ) <= 28u, "LocalTimeDilationState must remain <= 28 bytes" );

// ============================================================================
// Compact Combatant Posture, Poise, Exertion & Guard State (68 bytes!)
// ============================================================================

struct PostureState {
	static constexpr uint8_t kBitGuarding = 1u << 0u;
	static constexpr uint8_t kBitParryWindow = 1u << 1u;
	static constexpr uint8_t kBitHyperArmor = 1u << 2u;
	static constexpr uint8_t kBitInvulnerable = 1u << 3u;

	ecs::Entity entity{};
	float postureDamage = 0.f;
	float maxPosture = 100.f;
	float poise = 60.f;
	float maxPoise = 60.f;
	float exertionLoad01 = 0.f;
	float localArmCapacity01 = 1.f;
	float sinceLastPostureHitSec = 10.f;
	float guardArcHalfAngleRad = 1.05f;
	float guardForwardDir[3]{ 1.f, 0.f, 0.f };
	float guardRaisedElapsedSec = 0.f;
	float staggerRemainingSec = 0.f;
	float riposteWindowRemainingSec = 0.f;
	uint16_t consecutiveDeflects = 0u;
	StancePhase phase = StancePhase::Neutral;
	uint8_t flags = 0u;

	constexpr bool guarding() const noexcept { return ( flags & kBitGuarding ) != 0u; }
	constexpr bool parryWindowActive() const noexcept { return ( flags & kBitParryWindow ) != 0u; }
	constexpr bool hyperArmorActive() const noexcept { return ( flags & kBitHyperArmor ) != 0u; }
	constexpr bool invulnerable() const noexcept { return ( flags & kBitInvulnerable ) != 0u; }

	constexpr void setGuarding( bool v ) noexcept {
		flags = v ? uint8_t( flags | kBitGuarding ) : uint8_t( flags & ~kBitGuarding );
	}
	constexpr void setParryWindowActive( bool v ) noexcept {
		flags = v ? uint8_t( flags | kBitParryWindow ) : uint8_t( flags & ~kBitParryWindow );
	}
	constexpr void setHyperArmorActive( bool v ) noexcept {
		flags = v ? uint8_t( flags | kBitHyperArmor ) : uint8_t( flags & ~kBitHyperArmor );
	}
	constexpr void setInvulnerable( bool v ) noexcept {
		flags = v ? uint8_t( flags | kBitInvulnerable ) : uint8_t( flags & ~kBitInvulnerable );
	}

	V3 guardForward() const noexcept {
		return V3{ guardForwardDir[0], guardForwardDir[1], guardForwardDir[2] };
	}
	void setGuardForward( V3 d ) noexcept {
		guardForwardDir[0] = d.x;
		guardForwardDir[1] = d.y;
		guardForwardDir[2] = d.z;
	}

	float postureRemaining() const noexcept { return std::max( 0.f, maxPosture - postureDamage ); }
	float postureRatio01() const noexcept {
		return maxPosture > 1.e-4f ? clamp01( postureDamage / maxPosture ) : 0.f;
	}
	bool isGuardBroken() const noexcept {
		return phase == StancePhase::GuardBroken || phase == StancePhase::RiposteVulnerable;
	}
	bool isRiposteVulnerable() const noexcept {
		return phase == StancePhase::RiposteVulnerable && riposteWindowRemainingSec > 0.f;
	}

	void syncFromTimeline( uint16_t windowMask, bool holdGuardInput, float dtLocalSec ) noexcept {
		setInvulnerable( hasWindowFlag( windowMask, ActionWindowKind::Invulnerable ) );
		setHyperArmorActive( hasWindowFlag( windowMask, ActionWindowKind::HyperArmor ) );
		setParryWindowActive( hasWindowFlag( windowMask, ActionWindowKind::ParryDeflect ) );
		const bool wantGuard =
			holdGuardInput || hasWindowFlag( windowMask, ActionWindowKind::Guard ) || parryWindowActive();
		if ( !isGuardBroken() && phase != StancePhase::Staggered && phase != StancePhase::Clashed &&
			 phase != StancePhase::Riposting ) {
			if ( wantGuard ) {
				if ( !guarding() )
					guardRaisedElapsedSec = 0.f;
				else
					guardRaisedElapsedSec += std::max( 0.f, dtLocalSec );
				setGuarding( true );
				phase = parryWindowActive() ? StancePhase::ParryActive : StancePhase::Guarding;
			} else {
				setGuarding( false );
				guardRaisedElapsedSec = 0.f;
				if ( phase == StancePhase::Guarding || phase == StancePhase::ParryActive )
					phase = StancePhase::Neutral;
			}
		} else {
			setGuarding( false );
		}
	}
};
static_assert( sizeof( PostureState ) <= 72u, "PostureState must remain <= 72 bytes" );

// ============================================================================
// Unified Exchange, Clash & Riposte Resolution Outputs
// ============================================================================

struct ExchangeResolution {
	StrikeResolution strikeRes{};
	bool dodgedViaIFrames = false;
	bool bypassedGuardArc = false;
	bool defenderPoiseBroken = false;
	bool defenderPostureBroken = false;
	bool attackerPostureBroken = false;
	bool riposteWindowOpened = false;
	float appliedHpDamage = 0.f;
	float appliedDefenderPosture = 0.f;
	float appliedAttackerPosture = 0.f;
	float appliedPoiseDamage = 0.f;
	float attackerHitstopSec = 0.f;
	float defenderHitstopSec = 0.f;
	RagdollRecoilImpulse defenderRecoil{};
	RagdollRecoilImpulse attackerRecoil{};
};

struct ClashParticipant {
	PostureState* posture = nullptr;
	LocalTimeDilationState* hitstop = nullptr;
	WeaponProfile weapon = WeaponProfile::armingSword();
	V3 swingVelMps{ 10.f, 0.f, 0.f };
	float bladeContactFraction = 0.65f;
	float moveElapsedSec = 0.f;
};

struct ClashResolution {
	ClashOutcome outcome = ClashOutcome::None;
	V3 clashPointCm{};
	float momentumANs = 0.f;
	float momentumBNs = 0.f;
	float dominanceMarginNs = 0.f;
	float postureDamageA = 0.f;
	float postureDamageB = 0.f;
	float sparkIntensity = 0.f;
	float hitstopSec = 0.f;
	RagdollRecoilImpulse recoilA{};
	RagdollRecoilImpulse recoilB{};
};

struct RiposteResolution {
	bool executed = false;
	float criticalDamage = 0.f;
	float hitstopSec = 0.f;
	RagdollRecoilImpulse victimRecoil{};
};

// ============================================================================
// Core Posture, Clash & Hitstop Solver (Zero Allocations!)
// ============================================================================

class PostureAndClashSolver {
	uint32_t nextPairContactId = 1u;

	static uint32_t hitZoneToDefaultBone( HitZone z ) noexcept {
		switch ( z ) {
			case HitZone::Pelvis:
				return 0u;
			case HitZone::Torso:
				return 2u;
			case HitZone::Head:
			case HitZone::Neck:
				return 3u;
			case HitZone::LeftArm:
			case HitZone::LeftHand:
				return 4u;
			case HitZone::RightArm:
			case HitZone::RightHand:
				return 5u;
			case HitZone::LeftLeg:
			case HitZone::LeftFoot:
				return 6u;
			case HitZone::RightLeg:
			case HitZone::RightFoot:
				return 7u;
			case HitZone::Weapon:
				return 5u;
		}
		return 2u;
	}

public:
	float stepActor( PostureState& st, LocalTimeDilationState& hitstop, float dtGlobalSec,
					 const PostureAndClashConfig& cfg = {} ) const noexcept {
		const float dtGlobal = std::max( 0.f, dtGlobalSec );
		const float dtLocal = hitstop.advance( dtGlobal );

		st.sinceLastPostureHitSec += dtLocal;

		if ( st.phase == StancePhase::Staggered || st.phase == StancePhase::Clashed ) {
			st.staggerRemainingSec = std::max( 0.f, st.staggerRemainingSec - dtLocal );
			if ( st.staggerRemainingSec <= 0.f )
				st.phase = st.guarding() ? StancePhase::Guarding : StancePhase::Neutral;
		} else if ( st.phase == StancePhase::Riposting ) {
			st.staggerRemainingSec = std::max( 0.f, st.staggerRemainingSec - dtLocal );
			if ( st.staggerRemainingSec <= 0.f && !hitstop.isActive() )
				st.phase = st.guarding() ? StancePhase::Guarding : StancePhase::Neutral;
		} else if ( st.phase == StancePhase::GuardBroken || st.phase == StancePhase::RiposteVulnerable ) {
			st.staggerRemainingSec = std::max( 0.f, st.staggerRemainingSec - dtLocal );
			st.riposteWindowRemainingSec = std::max( 0.f, st.riposteWindowRemainingSec - dtLocal );
			if ( st.phase == StancePhase::GuardBroken && st.riposteWindowRemainingSec > 0.f )
				st.phase = StancePhase::RiposteVulnerable;
			if ( st.staggerRemainingSec <= 0.f && st.riposteWindowRemainingSec <= 0.f ) {
				st.phase = StancePhase::Neutral;
				st.postureDamage = st.maxPosture * 0.35f;
				st.poise = st.maxPoise;
			}
		}

		if ( st.sinceLastPostureHitSec >= cfg.postureRegenDelaySec && !st.isGuardBroken() &&
			 st.phase != StancePhase::Staggered ) {
			const float fatigueScale = 1.f - ( 1.f - cfg.fatiguedRegenScale ) * clamp01( st.exertionLoad01 );
			const float guardScale = st.guarding() ? cfg.guardHoldRegenScale : 1.0f;
			const float regen = cfg.basePostureRegenPerSec * fatigueScale * guardScale * dtLocal;
			st.postureDamage = std::max( 0.f, st.postureDamage - regen );
		}

		if ( st.phase != StancePhase::Staggered && !st.isGuardBroken() ) {
			st.poise = std::min( st.maxPoise, st.poise + cfg.poiseRegenPerSec * dtLocal );
		}

		return dtLocal;
	}

	fx::Result<ExchangeResolution, CombatError>
	resolveExchange( PostureState& attacker, LocalTimeDilationState& attackerHitstop, PostureState& defender,
					 LocalTimeDilationState& defenderHitstop, const StrikeInput& strike,
					 const ArmorTissueStack& defenderArmor, const EnvironmentContactContext& env,
					 float defenderBladeContactFraction = 0.65f,
					 const WeaponProfile& defenderWeapon = WeaponProfile::armingSword(),
					 const StylizationProfile& style = StylizationProfile::realismDefault(),
					 const PostureAndClashConfig& cfg = {}, float movePoiseDamage = 20.f,
					 bool unblockableAttack = false, bool undodgeableAttack = false,
					 float defenderMassKg = 62.f ) noexcept {
		ExchangeResolution out{};

		if ( defender.invulnerable() && !undodgeableAttack ) {
			out.dodgedViaIFrames = true;
			return fx::Result<ExchangeResolution, CombatError>::success( out );
		}

		const IncidentKinematics kin = computeIncidentKinematics( strike );
		GuardGeometryState guard{};
		const V3 guardFwd = safeNormalize( defender.guardForward(), V3{ 1.f, 0.f, 0.f } );
		const float facingDot = simd_dot( guardFwd, -kin.strikeDir );
		const float minArcCos = std::cos( std::clamp( defender.guardArcHalfAngleRad, 0.05f, kPiF ) );
		const bool withinGuardArc = ( facingDot >= minArcCos );

		const bool canUseGuard = defender.guarding() && !defender.isGuardBroken() &&
								 defender.phase != StancePhase::Staggered &&
								 defender.phase != StancePhase::Clashed &&
								 defender.phase != StancePhase::Riposting && !unblockableAttack;
		if ( canUseGuard && !withinGuardArc )
			out.bypassedGuardArc = true;

		guard.active = canUseGuard && withinGuardArc;
		guard.weapon = defenderWeapon;
		guard.guardNormal = guardFwd;
		guard.bladeContactFraction = clamp01( defenderBladeContactFraction );
		guard.timingDeltaSec = defender.parryWindowActive() ? std::min( defender.guardRaisedElapsedSec,
																		cfg.perfectDeflectWindowSec * 0.5f )
															: defender.guardRaisedElapsedSec;
		const float fatigueResilience = 1.f - 0.35f * clamp01( defender.exertionLoad01 );
		guard.postureReserve = std::max( 1.f, defender.postureRemaining() * fatigueResilience );
		guard.armCapacity = clamp01( defender.localArmCapacity01 * fatigueResilience );

		DamageModelConfig dmCfg{};
		dmCfg.perfectDeflectWindowSec = cfg.perfectDeflectWindowSec;
		dmCfg.timedParryWindowSec = std::max( cfg.perfectDeflectWindowSec, cfg.timedParryWindowSec );
		auto chk = resolveStrikeDirectInto( strike, guard, defenderArmor, env, out.strikeRes, style,
											defenderMassKg, 0.24f, 140.f, nullptr, nullptr, &dmCfg );
		if ( !chk )
			return fx::Result<ExchangeResolution, CombatError>::failure( chk.error() );

		const auto& sr = out.strikeRes;
		out.appliedHpDamage = sr.physicalDamage;

		float defPosture = sr.defenderPostureDamage;
		float atkPosture = sr.attackerPostureDamage;

		if ( sr.defense == DefenseOutcome::PerfectDeflect ) {
			++defender.consecutiveDeflects;
			atkPosture *= cfg.deflectPostureTransferScale;
			defPosture *= 0.25f;
			const float capBeforeBreak = std::max( 0.f, defender.maxPosture - 1.0f );
			defender.postureDamage = std::min( capBeforeBreak, defender.postureDamage + defPosture );
			out.appliedHpDamage = 0.f;
		} else {
			defender.consecutiveDeflects = 0u;
			defender.postureDamage = std::min( defender.maxPosture, defender.postureDamage + defPosture );
		}

		if ( defPosture > 0.f )
			defender.sinceLastPostureHitSec = 0.f;

		if ( atkPosture > 0.f ) {
			attacker.postureDamage = std::min( attacker.maxPosture, attacker.postureDamage + atkPosture );
			attacker.sinceLastPostureHitSec = 0.f;
		}

		out.appliedDefenderPosture = defPosture;
		out.appliedAttackerPosture = atkPosture;

		if ( sr.defense == DefenseOutcome::GuardBreak || sr.defenderGuardBrokenAfterTurn ||
			 ( defender.postureDamage >= defender.maxPosture &&
			   sr.defense != DefenseOutcome::PerfectDeflect ) ) {
			out.defenderPostureBroken = true;
			out.riposteWindowOpened = true;
			defender.postureDamage = defender.maxPosture;
			defender.setGuarding( false );
			defender.phase = StancePhase::RiposteVulnerable;
			defender.staggerRemainingSec = cfg.guardBreakStaggerSec * style.staggerArcScale;
			defender.riposteWindowRemainingSec = cfg.riposteWindowSec;
		}

		if ( attacker.postureDamage >= attacker.maxPosture ) {
			out.attackerPostureBroken = true;
			out.riposteWindowOpened = true;
			attacker.postureDamage = attacker.maxPosture;
			attacker.setGuarding( false );
			attacker.phase = StancePhase::RiposteVulnerable;
			attacker.staggerRemainingSec = cfg.guardBreakStaggerSec * style.staggerArcScale;
			attacker.riposteWindowRemainingSec = cfg.riposteWindowSec;
		}

		if ( sr.defense == DefenseOutcome::Unblocked && !out.defenderPostureBroken ) {
			const float effectivePoiseScale =
				defender.hyperArmorActive() ? cfg.hyperArmorPoiseMultiplier : 1.0f;
			const float poiseDmg = std::max( 0.f, movePoiseDamage ) *
								   ( 1.f + 0.008f * sr.energy.tissueTraumaJ ) / effectivePoiseScale;
			out.appliedPoiseDamage = poiseDmg;
			defender.poise = std::max( 0.f, defender.poise - poiseDmg );
			if ( defender.poise <= 0.f ) {
				out.defenderPoiseBroken = true;
				defender.phase = StancePhase::Staggered;
				defender.staggerRemainingSec =
					std::max( defender.staggerRemainingSec, 0.45f * style.staggerArcScale );
				defender.poise = defender.maxPoise;
			}
		}

		const uint32_t pairId = nextPairContactId++;
		const float baseHitstop = std::min( cfg.hitstopMaxDurationSec, sr.hitstopSeconds );
		if ( baseHitstop > 1.e-4f ) {
			const HitstopCurveKind curve = ( sr.defense == DefenseOutcome::PerfectDeflect ||
											 out.defenderPostureBroken || out.attackerPostureBroken )
											   ? HitstopCurveKind::SharpFreezeRamp
											   : HitstopCurveKind::StepEaseOut;
			const float minScale = ( sr.defense == DefenseOutcome::PerfectDeflect || out.defenderPostureBroken )
									   ? cfg.hitstopMinTimeScale
									   : std::min( 0.25f, cfg.hitstopMinTimeScale * 2.5f );
			attackerHitstop.trigger( baseHitstop, minScale, curve, pairId, cfg.hitstopMaxDurationSec );
			defenderHitstop.trigger( baseHitstop, minScale, curve, pairId, cfg.hitstopMaxDurationSec );
			out.attackerHitstopSec = baseHitstop;
			out.defenderHitstopSec = baseHitstop;
		}

		const uint32_t defBone = hitZoneToDefaultBone( strike.hitZone );
		const V3 defImp = sr.stylizedKnockbackImpulseNs * cfg.ragdollRecoilImpulseScale;
		if ( simd_length_squared( defImp ) > 1.e-6f ) {
			out.defenderRecoil.targetBoneIndex = defBone;
			out.defenderRecoil.worldImpulseNs = defImp;
			out.defenderRecoil.worldHitPointCm = strike.worldPosCm;
			out.defenderRecoil.staggerTorqueNm = simd_length( defImp ) * 0.45f;
			out.defenderRecoil.applied = true;
			out.defenderRecoil.triggersKnockdown =
				sr.fatalTrauma || ( sr.lostFooting && out.defenderPostureBroken );
		}

		const V3 atkImp = sr.stylizedAttackerRecoilNs * cfg.ragdollRecoilImpulseScale;
		if ( simd_length_squared( atkImp ) > 1.e-6f ) {
			out.attackerRecoil.targetBoneIndex = hitZoneToDefaultBone( HitZone::RightArm );
			out.attackerRecoil.worldImpulseNs = atkImp;
			out.attackerRecoil.worldHitPointCm = strike.worldPosCm;
			out.attackerRecoil.staggerTorqueNm = simd_length( atkImp ) * 0.55f;
			out.attackerRecoil.applied = true;
			out.attackerRecoil.triggersKnockdown = false;
		}

		return fx::Result<ExchangeResolution, CombatError>::success( out );
	}

	ClashResolution resolveMutualClash( ClashParticipant& sideA, ClashParticipant& sideB, V3 clashPointCm,
										const StylizationProfile& style = StylizationProfile::realismDefault(),
										const PostureAndClashConfig& cfg = {} ) noexcept {
		ClashResolution out{};
		out.clashPointCm = clashPointCm;

		if ( !sideA.posture || !sideB.posture )
			return out;
		if ( std::fabs( sideA.moveElapsedSec - sideB.moveElapsedSec ) > cfg.clashSimultaneityWindowSec )
			return out;

		const auto zoneLev = []( const WeaponProfile& w, float u ) noexcept -> float {
			const BladeZone z = classifyBladeZone( clamp01( u ), w.centerOfPercussionFraction() );
			constexpr std::array<float, 4> kLev = { 1.38f, 1.38f, 1.24f, 0.68f };
			return kLev[static_cast<size_t>( z )];
		};

		const float speedA = simd_length( sideA.swingVelMps );
		const float speedB = simd_length( sideB.swingVelMps );
		const float capA =
			clamp01( sideA.posture->localArmCapacity01 * ( 1.f - 0.30f * sideA.posture->exertionLoad01 ) );
		const float capB =
			clamp01( sideB.posture->localArmCapacity01 * ( 1.f - 0.30f * sideB.posture->exertionLoad01 ) );

		out.momentumANs = sideA.weapon.effectiveStrikeMassKg() * speedA *
						  zoneLev( sideA.weapon, sideA.bladeContactFraction ) * ( 0.45f + 0.55f * capA );
		out.momentumBNs = sideB.weapon.effectiveStrikeMassKg() * speedB *
						  zoneLev( sideB.weapon, sideB.bladeContactFraction ) * ( 0.45f + 0.55f * capB );
		out.dominanceMarginNs = out.momentumANs - out.momentumBNs;

		const float totalMom = std::max( 1.e-3f, out.momentumANs + out.momentumBNs );
		const float relMargin = out.dominanceMarginNs / totalMom;

		const V3 dirA = safeNormalize( sideA.swingVelMps, V3{ 1.f, 0.f, 0.f } );
		const V3 dirB = safeNormalize( sideB.swingVelMps, V3{ -1.f, 0.f, 0.f } );
		const V3 clashAxis = safeNormalize( dirA - dirB, dirA );

		if ( std::fabs( relMargin ) <= 0.15f ) {
			out.outcome = ClashOutcome::MutualRebound;
			out.postureDamageA = 16.f + 0.40f * out.momentumBNs;
			out.postureDamageB = 16.f + 0.40f * out.momentumANs;
		} else if ( relMargin > 0.15f ) {
			out.outcome = ClashOutcome::SideAWins;
			out.postureDamageA = 6.f + 0.15f * out.momentumBNs;
			out.postureDamageB = 26.f + 0.72f * out.momentumANs;
		} else {
			out.outcome = ClashOutcome::SideBWins;
			out.postureDamageA = 26.f + 0.72f * out.momentumBNs;
			out.postureDamageB = 6.f + 0.15f * out.momentumANs;
		}

		sideA.posture->postureDamage =
			std::min( sideA.posture->maxPosture, sideA.posture->postureDamage + out.postureDamageA );
		sideB.posture->postureDamage =
			std::min( sideB.posture->maxPosture, sideB.posture->postureDamage + out.postureDamageB );
		sideA.posture->sinceLastPostureHitSec = 0.f;
		sideB.posture->sinceLastPostureHitSec = 0.f;

		const bool breakA = sideA.posture->postureDamage >= sideA.posture->maxPosture;
		const bool breakB = sideB.posture->postureDamage >= sideB.posture->maxPosture;
		if ( breakA && breakB )
			out.outcome = ClashOutcome::DoubleGuardBreak;

		auto applyClashPhase = [&]( PostureState& ps, bool broken, bool lostClash ) noexcept {
			if ( broken ) {
				ps.setGuarding( false );
				ps.phase = StancePhase::RiposteVulnerable;
				ps.staggerRemainingSec = cfg.guardBreakStaggerSec * style.staggerArcScale;
				ps.riposteWindowRemainingSec = cfg.riposteWindowSec;
			} else if ( lostClash ) {
				ps.setGuarding( false );
				ps.phase = StancePhase::Clashed;
				ps.staggerRemainingSec = 0.35f * style.staggerArcScale;
			}
		};
		applyClashPhase( *sideA.posture, breakA,
						 out.outcome == ClashOutcome::SideBWins || out.outcome == ClashOutcome::MutualRebound );
		applyClashPhase( *sideB.posture, breakB,
						 out.outcome == ClashOutcome::SideAWins || out.outcome == ClashOutcome::MutualRebound );

		const float normMom = clamp01( totalMom / 80.f );
		out.sparkIntensity = ( 0.65f + 0.35f * normMom ) * style.parrySparkYield;
		out.hitstopSec =
			std::min( cfg.hitstopMaxDurationSec, ( 0.045f + 0.030f * normMom ) * style.hitstopScale );
		const uint32_t pairId = nextPairContactId++;
		if ( sideA.hitstop )
			sideA.hitstop->trigger( out.hitstopSec, cfg.hitstopMinTimeScale, HitstopCurveKind::SharpFreezeRamp,
									pairId, cfg.hitstopMaxDurationSec );
		if ( sideB.hitstop )
			sideB.hitstop->trigger( out.hitstopSec, cfg.hitstopMinTimeScale, HitstopCurveKind::SharpFreezeRamp,
									pairId, cfg.hitstopMaxDurationSec );

		const float recoilScale = style.recoilExaggeration * cfg.ragdollRecoilImpulseScale;
		out.recoilA.targetBoneIndex = hitZoneToDefaultBone( HitZone::RightArm );
		out.recoilA.worldImpulseNs = -clashAxis * ( std::max( 6.f, out.momentumBNs * 0.65f ) * recoilScale );
		out.recoilA.worldHitPointCm = clashPointCm;
		out.recoilA.staggerTorqueNm = simd_length( out.recoilA.worldImpulseNs ) * 0.5f;
		out.recoilA.applied = true;

		out.recoilB.targetBoneIndex = hitZoneToDefaultBone( HitZone::RightArm );
		out.recoilB.worldImpulseNs = clashAxis * ( std::max( 6.f, out.momentumANs * 0.65f ) * recoilScale );
		out.recoilB.worldHitPointCm = clashPointCm;
		out.recoilB.staggerTorqueNm = simd_length( out.recoilB.worldImpulseNs ) * 0.5f;
		out.recoilB.applied = true;

		return out;
	}

	RiposteResolution executeRiposte( PostureState& attacker, LocalTimeDilationState& attackerHitstop,
									  PostureState& victim, LocalTimeDilationState& victimHitstop,
									  float baseWeaponDamage, V3 worldPosCm, V3 attackDir,
									  const StylizationProfile& style = StylizationProfile::realismDefault(),
									  const PostureAndClashConfig& cfg = {} ) noexcept {
		RiposteResolution out{};
		if ( !victim.isRiposteVulnerable() )
			return out;

		out.executed = true;
		out.criticalDamage = std::max( 0.f, baseWeaponDamage ) * cfg.riposteDamageMultiplier;
		out.hitstopSec = std::min( cfg.hitstopMaxDurationSec, 0.085f * style.hitstopScale );

		attacker.setGuarding( false );
		attacker.phase = StancePhase::Riposting;
		attacker.staggerRemainingSec = std::max( out.hitstopSec, 0.35f * style.staggerArcScale );
		victim.phase = StancePhase::Staggered;
		victim.riposteWindowRemainingSec = 0.f;
		victim.staggerRemainingSec = 0.85f * style.staggerArcScale;
		victim.postureDamage = 0.f;
		victim.poise = victim.maxPoise;

		const uint32_t pairId = nextPairContactId++;
		attackerHitstop.trigger( out.hitstopSec, cfg.hitstopMinTimeScale, HitstopCurveKind::SharpFreezeRamp,
								 pairId, cfg.hitstopMaxDurationSec );
		victimHitstop.trigger( out.hitstopSec, cfg.hitstopMinTimeScale, HitstopCurveKind::SharpFreezeRamp,
							   pairId, cfg.hitstopMaxDurationSec );

		const V3 dir = safeNormalize( attackDir, V3{ 1.f, 0.f, 0.f } );
		out.victimRecoil.targetBoneIndex = hitZoneToDefaultBone( HitZone::Torso );
		out.victimRecoil.worldImpulseNs =
			dir * ( 58.f * style.impulseExaggeration * cfg.ragdollRecoilImpulseScale );
		out.victimRecoil.worldHitPointCm = worldPosCm;
		out.victimRecoil.staggerTorqueNm = 32.f;
		out.victimRecoil.applied = true;
		out.victimRecoil.triggersKnockdown = true;
		return out;
	}
};

inline void preRegisterPostureEvents( engine::events::EventBus& bus ) {
	bus.registerEvent<PerfectDeflectEvent>();
	bus.registerEvent<PostureBreakEvent>();
	bus.registerEvent<BladeClashEvent>();
	bus.registerEvent<RiposteExecutedEvent>();
}

[[nodiscard]] inline auto emitExchangeEventsEffect( ecs::Entity attacker, ecs::Entity defender, V3 worldPosCm,
													const ExchangeResolution& res, uint32_t consecutiveDeflects,
													const PostureAndClashConfig& cfg = {} ) {
	PerfectDeflectEvent deflectEv{};
	deflectEv.defender = defender;
	deflectEv.attacker = attacker;
	deflectEv.worldPosCm[0] = worldPosCm.x;
	deflectEv.worldPosCm[1] = worldPosCm.y;
	deflectEv.worldPosCm[2] = worldPosCm.z;
	deflectEv.attackerPostureDamage = res.appliedAttackerPosture;
	deflectEv.sparkIntensity = res.strikeRes.parrySparkIntensity;
	deflectEv.shockwaveRadiusCm = res.strikeRes.parryShockwaveRadiusCm;
	deflectEv.consecutiveDeflects = consecutiveDeflects;
	deflectEv.bladeZone = static_cast<uint8_t>( res.strikeRes.contactBladeZone );

	PostureBreakEvent defBreakEv{};
	defBreakEv.brokenEntity = defender;
	defBreakEv.breakerEntity = attacker;
	defBreakEv.worldPosCm[0] = worldPosCm.x;
	defBreakEv.worldPosCm[1] = worldPosCm.y;
	defBreakEv.worldPosCm[2] = worldPosCm.z;
	defBreakEv.riposteWindowSec = cfg.riposteWindowSec;
	defBreakEv.staggerDurationSec = cfg.guardBreakStaggerSec;
	defBreakEv.fromPerfectDeflect = false;

	PostureBreakEvent atkBreakEv{};
	atkBreakEv.brokenEntity = attacker;
	atkBreakEv.breakerEntity = defender;
	atkBreakEv.worldPosCm[0] = worldPosCm.x;
	atkBreakEv.worldPosCm[1] = worldPosCm.y;
	atkBreakEv.worldPosCm[2] = worldPosCm.z;
	atkBreakEv.riposteWindowSec = cfg.riposteWindowSec;
	atkBreakEv.staggerDurationSec = cfg.guardBreakStaggerSec;
	atkBreakEv.fromPerfectDeflect = ( res.strikeRes.defense == DefenseOutcome::PerfectDeflect );

	const bool isDeflect = ( res.strikeRes.defense == DefenseOutcome::PerfectDeflect );

	return fx::all( events::emitIf( isDeflect, deflectEv, defender ),
					events::emitIf( res.defenderPostureBroken, defBreakEv, defender ),
					events::emitIf( res.attackerPostureBroken, atkBreakEv, attacker ) )
		.as( fx::Unit{} );
}

} // namespace engine::combat
