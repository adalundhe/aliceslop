#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::animation::frontier {

using engine::animation::computeModelSpaceFK;
using engine::animation::MotionFeature;
using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::quatConj;
using engine::animation::quatFromAxisAngle;
using engine::animation::quatMul;
using engine::animation::quatNormalize;
using engine::animation::quatRotate;
using engine::animation::SkeletonData;
using engine::core::V2;
using engine::core::V3;
using engine::ecs::Entity;
using engine::events::DomainId;
using engine::events::EventBus;
using engine::events::SimTimeNs;

// ============================================================================
// OrraMetal Procedural Animation Modifiers, Sample-Exact Notifies & Trajectory
//
// Strictly opt-in composable, zero steady-state heap allocations:
//   1. Sample-Exact Sync-Marker & Anim-Notify Evaluator:
//      - Disjoint double-precision half-open interval (u0 + eps, u1 + eps]
//        partition across arbitrary variable dt and multi-loop wraps
//      - Zero missed triggers, zero double-fires, sub-frame SimTimeNs timing
//      - Direct EventBus staging for FootstepNotifyEvent & AnimCueNotifyEvent
//   2. Critically-Damped Spring Trajectory Predictor:
//      - Exact closed-form analytical velocity + position + facing springs
//      - Produces C1 smooth future trajectories (+0.2s, +0.4s, +0.6s) feeding
//        MotionMatcher & LearnedMotionMatching directly
//   3. Momentum Banking, Forward Accel Lean & Exertion Posture Modifier:
//      - Exact centripetal turn bank atan(v * omega / g)
//      - Acceleration pitch lean + exertion-driven breathing & fatigue slump
// ============================================================================

inline constexpr float kProcAnimPi = 3.14159265358979323846f;
inline constexpr float kProcAnimTwoPi = 6.28318530717958647692f;
inline constexpr float kProcAnimDegToRad = kProcAnimPi / 180.0f;
inline constexpr float kProcAnimLn2 = 0.69314718f;
inline constexpr float kProcAnimGravityMps2 = 9.80665f;

struct ProceduralAnimationModifiersConfig {
	float trajectoryHalfLifeSec = 0.16f;
	float facingHalfLifeSec = 0.14f;
	std::vector<float> horizonTimesSec{ 0.2f, 0.4f, 0.6f };
	float bankAngleScale = 1.0f;
	float maxBankAngleDeg = 28.0f;
	float accelLeanScale = 0.75f;
	float maxAccelLeanDeg = 18.0f;
	float leanHalfLifeSec = 0.12f;
	float restBreathHz = 0.25f;
	float exertedBreathHz = 0.95f;
	float breathRibExpansionDeg = 2.4f;
	float fatigueSlumpThreshold = 0.35f;
	float maxFatigueSlumpDeg = 12.0f;
	uint32_t maxNotifiesPerTrack = 32u;
	uint32_t maxSpineChainBones = 16u;

	[[nodiscard]] static engine::core::ConfigResult<ProceduralAnimationModifiersConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ProceduralAnimationModifiersConfig c{};
		c.trajectoryHalfLifeSec = r.requireFloat( "trajectory_half_life_sec", 0.005f, 10.0f );
		c.facingHalfLifeSec = r.requireFloat( "facing_half_life_sec", 0.005f, 10.0f );
		c.horizonTimesSec = r.requireFloatVector( "horizon_times_sec", 1u, 1024u, 0.001f, 60.0f );
		c.bankAngleScale = r.requireFloat( "bank_angle_scale", 0.0f, 10.0f );
		c.maxBankAngleDeg = r.requireFloat( "max_bank_angle_deg", 0.0f, 89.0f );
		c.accelLeanScale = r.requireFloat( "accel_lean_scale", 0.0f, 10.0f );
		c.maxAccelLeanDeg = r.requireFloat( "max_accel_lean_deg", 0.0f, 89.0f );
		c.leanHalfLifeSec = r.requireFloat( "lean_half_life_sec", 0.002f, 10.0f );
		c.restBreathHz = r.requireFloat( "rest_breath_hz", 0.01f, 10.0f );
		c.exertedBreathHz = r.requireFloat( "exerted_breath_hz", 0.02f, 20.0f );
		c.breathRibExpansionDeg = r.requireFloat( "breath_rib_expansion_deg", 0.0f, 45.0f );
		c.fatigueSlumpThreshold = r.requireFloat( "fatigue_slump_threshold", 0.0f, 0.99f );
		c.maxFatigueSlumpDeg = r.requireFloat( "max_fatigue_slump_deg", 0.0f, 89.0f );
		c.maxNotifiesPerTrack = r.requireUint( "max_notifies_per_track", 1u, 65536u );
		c.maxSpineChainBones = r.requireUint( "max_spine_chain_bones", 1u, 1024u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ProceduralAnimationModifiersConfig>( std::move( st ).error() );
		return engine::core::configOk<ProceduralAnimationModifiersConfig>( std::move( c ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ProceduralAnimationModifiersConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ProceduralAnimationModifiersConfig>(
			"Animation/Frontier/ProceduralAnimationModifiers" );
	}
};

// ============================================================================
// 1. Sample-Exact Sync-Marker & Anim-Notify Evaluator (EventBus-Integrated)
// ============================================================================

enum class AnimNotifyKind : uint8_t {
	Footstep = 0,
	WeaponSwoosh = 1,
	ClothGust = 2,
	ParryWindowOpen = 3,
	ParryWindowClose = 4,
	CameraCue = 5,
	SyncMarker = 6,
	Custom = 7,
};

struct FootstepNotifyEvent {
	static constexpr size_t kRingCapacity = 256u;
	float worldPosCm[3]{};
	float speedMps = 0.0f;
	float normalizedPhase = 0.0f;
	float intensity = 1.0f;
	uint16_t clipId = 0u;
	uint16_t surfaceHint = 0u;
	uint8_t footSide = 0u; // 0 = Left, 1 = Right
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<FootstepNotifyEvent> );

struct AnimCueNotifyEvent {
	static constexpr size_t kRingCapacity = 256u;
	float worldPosCm[3]{};
	float normalizedTime = 0.0f;
	float value = 1.0f;
	uint16_t clipId = 0u;
	uint16_t cueId = 0u;
	AnimNotifyKind kind = AnimNotifyKind::Custom;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<AnimCueNotifyEvent> );

struct AnimNotifyMarker {
	float normalizedTime = 0.0f; // strictly in [0, 1)
	AnimNotifyKind kind = AnimNotifyKind::Footstep;
	uint8_t footSide = 0u;
	uint16_t cueId = 0u;
	float value = 1.0f;
};

struct AnimNotifyTrack {
	uint16_t clipId = 0u;
	float durationSec = 1.0f;
	bool looping = true;
	uint32_t maxMarkers = 32u;
	std::vector<AnimNotifyMarker> markers;

	void configure( uint32_t maxNotifiesCapacity ) {
		maxMarkers = std::max( 1u, maxNotifiesCapacity );
		markers.reserve( maxMarkers );
	}

	uint32_t count() const noexcept { return uint32_t( markers.size() ); }

	bool addMarker( const AnimNotifyMarker& m ) {
		if ( markers.size() >= maxMarkers )
			return false;
		AnimNotifyMarker clamped = m;
		clamped.normalizedTime = std::clamp( m.normalizedTime, 0.0f, 0.999999f );
		markers.push_back( clamped );
		size_t i = markers.size() - 1u;
		while ( i > 0u && markers[i - 1u].normalizedTime > markers[i].normalizedTime ) {
			std::swap( markers[i - 1u], markers[i] );
			--i;
		}
		return true;
	}
};

struct FiredAnimNotify {
	AnimNotifyMarker marker{};
	SimTimeNs exactSimTimeNs = 0u;
	uint64_t cycleIndex = 0u;
};

struct AnimNotifyCursor {
	double totalTimeSec = 0.0;
	bool started = false;

	void reset( double startTimeSec = 0.0 ) noexcept {
		totalTimeSec = startTimeSec;
		started = false;
	}
};

class AnimNotifyEvaluator {
public:
	// Sample-exact interval evaluation over [prevTime, currTime] with disjoint half-open
	// partition (u0 + eps, u1 + eps]: zero missed triggers and zero double-fires across
	// arbitrary variable dt and multi-wrap loops! Zero heap allocations.
	static uint32_t evaluateAndEmit( const AnimNotifyTrack& track, AnimNotifyCursor& cursor, float dtSec,
									 SimTimeNs frameStartNs, DomainId sourceDomain, Entity target,
									 V3 worldPosCm, float speedMps, EventBus* bus,
									 std::span<FiredAnimNotify> outFired = {},
									 uint16_t surfaceHint = 0u ) noexcept {
		if ( track.markers.empty() || track.durationSec <= 1e-6f || dtSec < 0.0f )
			return 0u;

		const double prevT = cursor.totalTimeSec;
		const double currT = prevT + double( dtSec );
		const bool includeStart = !cursor.started;
		cursor.totalTimeSec = currT;
		cursor.started = true;

		if ( dtSec == 0.0f && !includeStart )
			return 0u;

		const double dur = double( track.durationSec );
		const double u0 = prevT / dur;
		const double u1 = currT / dur;
		constexpr double kEps = 1e-9;

		uint32_t firedTotal = 0u;
		uint16_t localOrder = 0u;

		auto emitOne = [&]( const AnimNotifyMarker& mk, double crossU, uint64_t cycleIdx ) noexcept {
			const double span = std::max( 1e-12, u1 - u0 );
			const double frac = std::clamp( ( crossU - u0 ) / span, 0.0, 1.0 );
			const SimTimeNs exactNs = frameStartNs + uint64_t( std::llround( frac * double( dtSec ) * 1.0e9 ) );

			if ( firedTotal < outFired.size() ) {
				outFired[firedTotal] = FiredAnimNotify{ mk, exactNs, cycleIdx };
			}
			++firedTotal;

			if ( bus ) {
				if ( mk.kind == AnimNotifyKind::Footstep ) {
					FootstepNotifyEvent ev{};
					ev.worldPosCm[0] = worldPosCm.x;
					ev.worldPosCm[1] = worldPosCm.y;
					ev.worldPosCm[2] = worldPosCm.z;
					ev.speedMps = speedMps;
					ev.normalizedPhase = mk.normalizedTime;
					ev.intensity = mk.value;
					ev.clipId = track.clipId;
					ev.surfaceHint = surfaceHint;
					ev.footSide = mk.footSide;
					(void)bus->tryPublish<FootstepNotifyEvent>( exactNs, sourceDomain, ev, target,
																localOrder++ );
				} else {
					AnimCueNotifyEvent ev{};
					ev.worldPosCm[0] = worldPosCm.x;
					ev.worldPosCm[1] = worldPosCm.y;
					ev.worldPosCm[2] = worldPosCm.z;
					ev.normalizedTime = mk.normalizedTime;
					ev.value = mk.value;
					ev.clipId = track.clipId;
					ev.cueId = mk.cueId;
					ev.kind = mk.kind;
					(void)bus->tryPublish<AnimCueNotifyEvent>( exactNs, sourceDomain, ev, target,
															   localOrder++ );
				}
			}
		};

		if ( !track.looping ) {
			const double clipLo = std::clamp( u0, 0.0, 1.0 );
			const double clipHi = std::clamp( u1, 0.0, 1.0 );
			if ( u0 <= 1.0 + kEps && u1 >= -kEps ) {
				for ( size_t i = 0u; i < track.markers.size(); ++i ) {
					const auto& mk = track.markers[i];
					const double m = std::clamp( double( mk.normalizedTime ), 0.0, 1.0 );
					const bool afterStart = includeStart ? ( m >= clipLo - kEps ) : ( m > clipLo + kEps );
					if ( afterStart && m <= clipHi + kEps &&
						 ( includeStart ? ( m >= u0 - kEps ) : ( m > u0 + kEps ) ) && m <= u1 + kEps ) {
						emitOne( mk, m, 0u );
					}
				}
			}
		} else {
			const double lowerBound = includeStart ? ( u0 - kEps ) : ( u0 + kEps );
			const double upperBound = u1 + kEps;
			const int64_t firstCycle = std::max<int64_t>( 0, int64_t( std::floor( lowerBound ) ) - 1 );
			const int64_t lastCycle = int64_t( std::floor( upperBound ) );
			for ( int64_t k = firstCycle; k <= lastCycle; ++k ) {
				for ( size_t i = 0u; i < track.markers.size(); ++i ) {
					const auto& mk = track.markers[i];
					const double m = std::clamp( double( mk.normalizedTime ), 0.0, 1.0 );
					const double crossU = double( k ) + m;
					if ( crossU >= lowerBound && crossU <= upperBound ) {
						emitOne( mk, crossU, uint64_t( k ) );
					}
				}
			}
		}

		return firedTotal;
	}
};

// ============================================================================
// 2. Critically-Damped Spring Trajectory Predictor (C1 Smooth Future Arcs)
// ============================================================================

struct TrajectorySample {
	float timeAheadSec = 0.0f;
	V2 worldPosXYCm{};
	V2 localPosXYCm{};
	V2 worldFacingXY{ 1.0f, 0.0f };
	V2 localFacingXY{ 1.0f, 0.0f };
	V2 worldVelXYCmS{};
	float worldYawRad = 0.0f;
};

struct TrajectoryPrediction {
	std::array<TrajectorySample, 3> samples{};
};

class TrajectoryPredictor {
	ProceduralAnimationModifiersConfig cfg_{};
	V2 posXYCm_{ 0.0f, 0.0f };
	V2 velXYCmS_{ 0.0f, 0.0f };
	V2 accXYCmS2_{ 0.0f, 0.0f };
	float facingYawRad_ = 0.0f;
	float yawVelRadS_ = 0.0f;

	static float wrapPi( float a ) noexcept {
		float r = std::fmod( a + kProcAnimPi, kProcAnimTwoPi );
		if ( r < 0.0f )
			r += kProcAnimTwoPi;
		return r - kProcAnimPi;
	}

	// Exact analytical critically-damped velocity spring + exact closed-form position integral!
	static void evalVelocitySpring( V2 p0, V2 v0, V2 a0, V2 targetV, float w, float t, V2& outP, V2& outV,
									V2& outA ) noexcept {
		const V2 c1 = v0 - targetV;
		const V2 c2 = a0 + c1 * w;
		const float e = std::exp( -w * t );
		const float invW = 1.0f / std::max( 1e-4f, w );
		const float invW2 = invW * invW;
		outV = targetV + ( c1 + c2 * t ) * e;
		outA = ( a0 - c2 * ( w * t ) ) * e;
		const V2 integralErr = ( c1 * invW + c2 * invW2 ) - ( ( c1 + c2 * t ) * invW + c2 * invW2 ) * e;
		outP = p0 + targetV * t + integralErr;
	}

	static void evalScalarSpring( float x0, float v0, float targetX, float w, float t, float& outX,
								  float& outV ) noexcept {
		const float err = wrapPi( x0 - targetX );
		const float j1 = v0 + err * w;
		const float e = std::exp( -w * t );
		outX = wrapPi( targetX + ( err + j1 * t ) * e );
		outV = ( v0 - j1 * ( w * t ) ) * e;
	}

public:
	TrajectoryPredictor() = default;
	explicit TrajectoryPredictor( ProceduralAnimationModifiersConfig cfg ) noexcept
		: cfg_( std::move( cfg ) ) {}

	void reset( V2 posXYCm, V2 velXYCmS, float facingYawRad ) noexcept {
		posXYCm_ = posXYCm;
		velXYCmS_ = velXYCmS;
		accXYCmS2_ = V2{ 0.0f, 0.0f };
		facingYawRad_ = wrapPi( facingYawRad );
		yawVelRadS_ = 0.0f;
	}

	V2 positionXYCm() const noexcept { return posXYCm_; }
	V2 velocityXYCmS() const noexcept { return velXYCmS_; }
	V2 accelXYCmS2() const noexcept { return accXYCmS2_; }
	float facingYawRad() const noexcept { return facingYawRad_; }
	float yawRateRadS() const noexcept { return yawVelRadS_; }

	// Step live character trajectory forward by dtSec (0 allocs).
	void advance( V2 desiredVelXYCmS, float desiredYawRad, float dtSec ) noexcept {
		if ( dtSec <= 0.0f )
			return;
		const float wVel = ( 2.0f * kProcAnimLn2 ) / std::max( 0.01f, cfg_.trajectoryHalfLifeSec );
		const float wYaw = ( 2.0f * kProcAnimLn2 ) / std::max( 0.01f, cfg_.facingHalfLifeSec );
		V2 nextP{}, nextV{}, nextA{};
		evalVelocitySpring( posXYCm_, velXYCmS_, accXYCmS2_, desiredVelXYCmS, wVel, dtSec, nextP, nextV,
							nextA );
		posXYCm_ = nextP;
		velXYCmS_ = nextV;
		accXYCmS2_ = nextA;
		float nextYaw = facingYawRad_;
		float nextYawV = yawVelRadS_;
		evalScalarSpring( facingYawRad_, yawVelRadS_, wrapPi( desiredYawRad ), wYaw, dtSec, nextYaw, nextYawV );
		facingYawRad_ = nextYaw;
		yawVelRadS_ = nextYawV;
	}

	// Evaluate exact closed-form C1 smooth future trajectory at arbitrary lookahead time tAheadSec!
	TrajectorySample predictAt( V2 desiredVelXYCmS, float desiredYawRad, float tAheadSec ) const noexcept {
		const float t = std::max( 0.0f, tAheadSec );
		const float wVel = ( 2.0f * kProcAnimLn2 ) / std::max( 0.01f, cfg_.trajectoryHalfLifeSec );
		const float wYaw = ( 2.0f * kProcAnimLn2 ) / std::max( 0.01f, cfg_.facingHalfLifeSec );
		V2 p{}, v{}, a{};
		evalVelocitySpring( posXYCm_, velXYCmS_, accXYCmS2_, desiredVelXYCmS, wVel, t, p, v, a );
		float yaw = facingYawRad_, yawV = yawVelRadS_;
		evalScalarSpring( facingYawRad_, yawVelRadS_, wrapPi( desiredYawRad ), wYaw, t, yaw, yawV );

		const float c0 = std::cos( facingYawRad_ );
		const float s0 = std::sin( facingYawRad_ );
		const V2 relW = p - posXYCm_;
		// Rotate world delta by -facingYawRad_ into character-local frame (+X forward, +Y left).
		const V2 localPos{ c0 * relW.x + s0 * relW.y, -s0 * relW.x + c0 * relW.y };
		const V2 worldDir{ std::cos( yaw ), std::sin( yaw ) };
		const V2 localDir{ c0 * worldDir.x + s0 * worldDir.y, -s0 * worldDir.x + c0 * worldDir.y };

		TrajectorySample s{};
		s.timeAheadSec = t;
		s.worldPosXYCm = p;
		s.localPosXYCm = localPos;
		s.worldFacingXY = worldDir;
		s.localFacingXY = localDir;
		s.worldVelXYCmS = v;
		s.worldYawRad = yaw;
		return s;
	}

	// Zero-allocation prediction into caller's pre-allocated span for ANY number of configured horizons!
	uint32_t predictHorizonsInto( V2 desiredVelXYCmS, float desiredYawRad,
								  std::span<TrajectorySample> outSamples,
								  MotionFeature* outFeature = nullptr ) const noexcept {
		const uint32_t n =
			std::min<uint32_t>( uint32_t( cfg_.horizonTimesSec.size() ), uint32_t( outSamples.size() ) );
		for ( uint32_t i = 0u; i < n; ++i ) {
			outSamples[i] = predictAt( desiredVelXYCmS, desiredYawRad, cfg_.horizonTimesSec[i] );
			if ( outFeature && i < 3u ) {
				outFeature->setFuturePos( i, outSamples[i].localPosXYCm );
				outFeature->setFutureFacing( i, outSamples[i].localFacingXY );
			}
		}
		if ( outFeature ) {
			const float c0 = std::cos( facingYawRad_ );
			const float s0 = std::sin( facingYawRad_ );
			const V3 localHipVel{ c0 * velXYCmS_.x + s0 * velXYCmS_.y, -s0 * velXYCmS_.x + c0 * velXYCmS_.y,
								  0.0f };
			outFeature->setHipVel( localHipVel );
		}
		return n;
	}

	// Predict default horizons (+0.2s, +0.4s, +0.6s) and optionally populate MotionFeature directly!
	TrajectoryPrediction predictHorizons( V2 desiredVelXYCmS, float desiredYawRad,
										  MotionFeature* outFeature = nullptr ) const noexcept {
		TrajectoryPrediction pred{};
		(void)predictHorizonsInto( desiredVelXYCmS, desiredYawRad, pred.samples, outFeature );
		return pred;
	}
};

// ============================================================================
// 3. Momentum Banking, Forward Accel Lean & Exertion Posture Modifier
// ============================================================================

struct PostureRigDef {
	std::vector<uint32_t> spineBones{ 7u, 8u, 9u };
	std::vector<float> leanWeights{ 0.30f, 0.35f, 0.35f };
	uint32_t chestBone = 9u;
};

struct ExertionPostureOutput {
	float targetBankRad = 0.0f;
	float appliedBankRad = 0.0f;
	float targetAccelPitchRad = 0.0f;
	float appliedAccelPitchRad = 0.0f;
	float breathRibAngleRad = 0.0f;
	float fatigueSlumpRad = 0.0f;
	float breathFrequencyHz = 0.25f;
};

class ExertionPostureModifier {
	ProceduralAnimationModifiersConfig cfg_{};
	float bankRad_ = 0.0f;
	float bankVel_ = 0.0f;
	float pitchRad_ = 0.0f;
	float pitchVel_ = 0.0f;
	float breathPhaseRad_ = 0.0f;

	static void stepSpring1D( float& x, float& v, float target, float halfLifeSec, float dt ) noexcept {
		if ( dt <= 0.0f )
			return;
		const float w = ( 2.0f * kProcAnimLn2 ) / std::max( 0.005f, halfLifeSec );
		const float err = x - target;
		const float j1 = v + err * w;
		const float e = std::exp( -w * dt );
		x = target + ( err + j1 * dt ) * e;
		v = ( v - j1 * ( w * dt ) ) * e;
	}

public:
	ExertionPostureModifier() = default;
	explicit ExertionPostureModifier( ProceduralAnimationModifiersConfig cfg ) noexcept
		: cfg_( std::move( cfg ) ) {}

	void reset() noexcept {
		bankRad_ = 0.0f;
		bankVel_ = 0.0f;
		pitchRad_ = 0.0f;
		pitchVel_ = 0.0f;
		breathPhaseRad_ = 0.0f;
	}

	// Compute centripetal banking atan(v * omega / g), forward accel lean, and exertion-driven
	// breathing + fatigue postural slump, and apply directly onto PoseBuffer (0 heap allocs!).
	ExertionPostureOutput updateAndApply( const SkeletonData& skel, const PostureRigDef& rig, PoseBuffer& pose,
										  float speedMps, float yawRateRadS, float forwardAccelMps2,
										  float exertion01, float dtSec, bool snapToTarget = false ) noexcept {
		ExertionPostureOutput out{};
		const float ex = std::clamp( exertion01, 0.0f, 1.0f );

		// 1. Exact physical centripetal banking: atan(v * omega / g).
		const float maxBank = cfg_.maxBankAngleDeg * kProcAnimDegToRad;
		const float rawBank = std::atan2( speedMps * yawRateRadS, kProcAnimGravityMps2 ) * cfg_.bankAngleScale;
		out.targetBankRad = std::clamp( rawBank, -maxBank, maxBank );

		// 2. Forward acceleration lean: atan(a_fwd / g).
		const float maxPitch = cfg_.maxAccelLeanDeg * kProcAnimDegToRad;
		const float rawPitch = std::atan2( forwardAccelMps2, kProcAnimGravityMps2 ) * cfg_.accelLeanScale;
		out.targetAccelPitchRad = std::clamp( rawPitch, -maxPitch, maxPitch );

		if ( snapToTarget ) {
			bankRad_ = out.targetBankRad;
			bankVel_ = 0.0f;
			pitchRad_ = out.targetAccelPitchRad;
			pitchVel_ = 0.0f;
		} else {
			stepSpring1D( bankRad_, bankVel_, out.targetBankRad, cfg_.leanHalfLifeSec, dtSec );
			stepSpring1D( pitchRad_, pitchVel_, out.targetAccelPitchRad, cfg_.leanHalfLifeSec, dtSec );
		}
		out.appliedBankRad = bankRad_;
		out.appliedAccelPitchRad = pitchRad_;

		// 3. Exertion-driven breathing rib expansion & fatigue postural slump (read from simulation exertion!).
		out.breathFrequencyHz = cfg_.restBreathHz + ( cfg_.exertedBreathHz - cfg_.restBreathHz ) * ex;
		breathPhaseRad_ =
			std::fmod( breathPhaseRad_ + std::max( 0.0f, dtSec ) * kProcAnimTwoPi * out.breathFrequencyHz,
					   kProcAnimTwoPi );
		const float breathAmp = ( 0.35f + 0.65f * ex ) * cfg_.breathRibExpansionDeg * kProcAnimDegToRad;
		out.breathRibAngleRad = breathAmp * std::sin( breathPhaseRad_ );

		const float slumpT = std::clamp( ( ex - cfg_.fatigueSlumpThreshold ) /
											 std::max( 1e-4f, 1.0f - cfg_.fatigueSlumpThreshold ),
										 0.0f, 1.0f );
		const float smoothSlump = slumpT * slumpT * ( 3.0f - 2.0f * slumpT );
		out.fatigueSlumpRad = smoothSlump * cfg_.maxFatigueSlumpDeg * kProcAnimDegToRad;

		// 4. Distribute inward bank (roll around +X) and pitch/slump (around +Y) across spine bones.
		// In right-handed Z-up, +X forward, +Y left:
		//   - Left turn (omega > 0): inward lean tilts +Z toward +Y (left) -> angle = -bankRad around +X!
		//   - Forward lean / slump: tilts +Z toward +X (forward) -> angle = +pitchRad around +Y!
		computeModelSpaceFK( skel, pose );
		float wSum = 0.0f;
		const uint32_t sc = std::min( { uint32_t( rig.spineBones.size() ), uint32_t( rig.leanWeights.size() ),
										cfg_.maxSpineChainBones } );
		for ( uint32_t i = 0u; i < sc; ++i ) {
			if ( rig.spineBones[i] < pose.boneCount )
				wSum += std::max( 0.0f, rig.leanWeights[i] );
		}

		const float totalPitch = out.appliedAccelPitchRad + out.fatigueSlumpRad;
		if ( wSum > 1e-5f ) {
			for ( uint32_t i = 0u; i < sc; ++i ) {
				const uint32_t b = rig.spineBones[i];
				if ( b >= pose.boneCount )
					continue;
				const float frac = std::max( 0.0f, rig.leanWeights[i] ) / wSum;
				const Quat qBankM = quatFromAxisAngle( V3{ 1.0f, 0.0f, 0.0f }, -out.appliedBankRad * frac );
				const Quat qPitchM = quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, totalPitch * frac );
				const Quat qDeltaM = quatNormalize( quatMul( qPitchM, qBankM ) );
				const Quat newM = quatNormalize( quatMul( qDeltaM, pose.modelRot( b ) ) );
				const int16_t p = skel.parentIndex[b];
				const Quat parentM = ( p >= 0 ) ? pose.modelRot( uint32_t( p ) ) : Quat::identity();
				const Quat newLoc = quatNormalize( quatMul( quatConj( parentM ), newM ) );
				pose.setLocal( b, pose.localPos( b ), newLoc, pose.localScale( b ) );
				computeModelSpaceFK( skel, pose );
			}
		}

		// Subtle breathing rib/chest lift (inhale gently extends upper thoracic spine backwards).
		if ( rig.chestBone < pose.boneCount && std::fabs( out.breathRibAngleRad ) > 1e-6f ) {
			const Quat qBreath = quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, -out.breathRibAngleRad );
			const Quat newM = quatNormalize( quatMul( qBreath, pose.modelRot( rig.chestBone ) ) );
			const int16_t p = skel.parentIndex[rig.chestBone];
			const Quat parentM = ( p >= 0 ) ? pose.modelRot( uint32_t( p ) ) : Quat::identity();
			const Quat newLoc = quatNormalize( quatMul( quatConj( parentM ), newM ) );
			pose.setLocal( rig.chestBone, pose.localPos( rig.chestBone ), newLoc,
						   pose.localScale( rig.chestBone ) );
			computeModelSpaceFK( skel, pose );
		}

		return out;
	}
};

} // namespace engine::animation::frontier
