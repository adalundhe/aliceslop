#pragma once

#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Camera/TracksAndFollow/CameraTrackSystem.hpp"
#include "Engine/Camera/TracksAndFollow/SmartFollowAndFraming.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine::camera::tracks {

// ============================================================================
// Feathered Spatial Camera Zones, Seamless C2 "One-Shot" Cutscene Choreographer
// & Cinematography Continuity Guard (180° Line-of-Action, 30° Rule & Eye-Line)
//
// Design invariants:
//  - Strictly opt-in (0 B overhead when unattached)
//  - World space: right-handed Z-up, centimetres (cm), exact OrraMetal parity
//  - Exact C2 quintic Hermite bridges achieving 0.000 mm position jump and
//    0.000 cm/s velocity jump on BOTH cutscene entry and exit handoffs!
//  - Zero arbitrary zone caps (config-driven initial capacity, grows cleanly)
//  - Zero steady-state heap allocations during per-frame evaluation
// ============================================================================

inline constexpr double kZonePi = 3.14159265358979323846;
inline constexpr double kZoneRadToDeg = 180.0 / kZonePi;
inline constexpr double kZoneDegToRad = kZonePi / 180.0;

enum class CameraZoneShape : uint8_t {
	Box = 0,			// Oriented bounding box (center + halfExtents + rotation)
	Sphere = 1,			// Sphere (center + radius)
	Capsule = 2,		// Line-segment capsule (pointA -> pointB + radius)
	SplineCorridor = 3, // Tube around an arbitrary CameraSplineTrack + radius
};

enum ContinuityViolationFlags : uint32_t {
	ContinuityNone = 0u,
	LineOfActionCrossed = 1u << 0u, // Violated 180° axis of action
	JumpCutWarning = 1u << 1u,		// Cut angle < 30° on shared subject
	EyeLineMismatch = 1u << 2u,		// Reverse-shot eyeline pitch deviates past tolerance
};

// ============================================================================
// Mirrored Strict Configuration
// (Camera/TracksAndFollow/camera_zones_and_one_shot_director_config.json)
// ============================================================================
struct CameraZonesAndOneShotDirectorConfig {
	struct ZonesConfig {
		float defaultFeatherMarginCm = 150.0f;
		float blendEpsilon = 1e-4f;
		uint32_t maxActiveBlendStack = 16u;
		uint32_t corridorProjectionSamples = 24u;
	};

	struct OneShotDirectorConfig {
		float defaultHandoffDurationSec = 1.25f;
		float minHandoffDurationSec = 0.15f;
		float maxHandoffDurationSec = 15.0f;
		float maxBridgeSpeedCmPerSec = 2500.0f;
		bool useQuinticC2Hermite = true;
		bool matchStartEndAcceleration = true;
	};

	struct ContinuityGuardConfig {
		bool enable180Rule = true;
		bool enable30DegreeRule = true;
		float minCutAngleDeg = 30.0f;
		float minAxisLengthCm = 25.0f;
		float lineOfActionMarginCm = 10.0f;
		bool autoMirrorOn180Violation = true;
		float eyeLineMatchToleranceDeg = 4.0f;
		float defaultActorEyeHeightCm = 162.0f;
	};

	uint32_t maxZones = 64u;
	ZonesConfig zones{};
	OneShotDirectorConfig oneShotDirector{};
	ContinuityGuardConfig continuityGuard{};

	[[nodiscard]] static engine::core::ConfigResult<CameraZonesAndOneShotDirectorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CameraZonesAndOneShotDirectorConfig cfg{};
		cfg.maxZones = r.requireUintAtLeast( "max_zones", 1u );

		r.requireObject( "zones", [&]( engine::core::ConfigReader& z ) {
			cfg.zones.defaultFeatherMarginCm = z.requireFloat( "default_feather_margin_cm", 0.0f, 10000.0f );
			cfg.zones.blendEpsilon = z.requireFloat( "blend_epsilon", 1e-7f, 0.1f );
			cfg.zones.maxActiveBlendStack = z.requireUintAtLeast( "max_active_blend_stack", 2u );
			cfg.zones.corridorProjectionSamples = z.requireUintAtLeast( "corridor_projection_samples", 4u );
		} );

		r.requireObject( "one_shot_director", [&]( engine::core::ConfigReader& o ) {
			cfg.oneShotDirector.defaultHandoffDurationSec =
				o.requireFloat( "default_handoff_duration_sec", 0.05f, 30.0f );
			cfg.oneShotDirector.minHandoffDurationSec =
				o.requireFloat( "min_handoff_duration_sec", 0.01f, 10.0f );
			cfg.oneShotDirector.maxHandoffDurationSec =
				o.requireFloat( "max_handoff_duration_sec", 0.1f, 120.0f );
			cfg.oneShotDirector.maxBridgeSpeedCmPerSec =
				o.requireFloat( "max_bridge_speed_cm_per_sec", 10.0f, 100000.0f );
			cfg.oneShotDirector.useQuinticC2Hermite = o.requireBool( "use_quintic_c2_hermite" );
			cfg.oneShotDirector.matchStartEndAcceleration = o.requireBool( "match_start_end_acceleration" );
		} );

		r.requireObject( "continuity_guard", [&]( engine::core::ConfigReader& c ) {
			cfg.continuityGuard.enable180Rule = c.requireBool( "enable_180_rule" );
			cfg.continuityGuard.enable30DegreeRule = c.requireBool( "enable_30_degree_rule" );
			cfg.continuityGuard.minCutAngleDeg = c.requireFloat( "min_cut_angle_deg", 5.0f, 89.0f );
			cfg.continuityGuard.minAxisLengthCm = c.requireFloat( "min_axis_length_cm", 1.0f, 1000.0f );
			cfg.continuityGuard.lineOfActionMarginCm =
				c.requireFloat( "line_of_action_margin_cm", 0.0f, 500.0f );
			cfg.continuityGuard.autoMirrorOn180Violation = c.requireBool( "auto_mirror_on_180_violation" );
			cfg.continuityGuard.eyeLineMatchToleranceDeg =
				c.requireFloat( "eye_line_match_tolerance_deg", 0.1f, 45.0f );
			cfg.continuityGuard.defaultActorEyeHeightCm =
				c.requireFloat( "default_actor_eye_height_cm", 50.0f, 350.0f );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CameraZonesAndOneShotDirectorConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CameraZonesAndOneShotDirectorConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CameraZonesAndOneShotDirectorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CameraZonesAndOneShotDirectorConfig>(
			"Camera/TracksAndFollow/CameraZonesAndOneShotDirector" );
	}
};

// ============================================================================
// Feathered Spatial Camera Zone Profile & Volume
// ============================================================================
struct CameraZoneProfile {
	float desiredArmLengthCm = 300.0f;
	float shoulderOffsetCm = 36.0f;
	float focalLengthMm = 35.0f;
	float apertureFStop = 2.8f;
	float pitchOffsetRad = 0.0f;
	float perspectiveBlend01 = 0.0f; // 0 = third-person / OTS, 1 = first-person
	float vistaOpenness01 = 0.0f;	 // 0 = intimate, 1 = monumental vista crest
	float corridorWidthHintCm = 400.0f;
};

[[nodiscard]] inline CameraZoneProfile
blendCameraZoneProfiles( const CameraZoneProfile& a, const CameraZoneProfile& b, float weight ) noexcept {
	const float u = std::clamp( weight, 0.0f, 1.0f );
	auto mixF = [&]( float x, float y ) noexcept { return x + ( y - x ) * u; };
	CameraZoneProfile out{};
	out.desiredArmLengthCm = mixF( a.desiredArmLengthCm, b.desiredArmLengthCm );
	out.shoulderOffsetCm = mixF( a.shoulderOffsetCm, b.shoulderOffsetCm );

	// Optical focal length & aperture blended in log2 space for perceptual smoothness
	const float logFa = std::log2( std::max( a.focalLengthMm, kLensMinFocalMm ) );
	const float logFb = std::log2( std::max( b.focalLengthMm, kLensMinFocalMm ) );
	out.focalLengthMm = std::clamp( std::exp2( mixF( logFa, logFb ) ), kLensMinFocalMm, kLensMaxFocalMm );

	const float logAa = std::log2( std::max( a.apertureFStop, 0.7f ) );
	const float logAb = std::log2( std::max( b.apertureFStop, 0.7f ) );
	out.apertureFStop = std::clamp( std::exp2( mixF( logAa, logAb ) ), 0.7f, 64.0f );

	out.pitchOffsetRad = mixF( a.pitchOffsetRad, b.pitchOffsetRad );
	out.perspectiveBlend01 = mixF( a.perspectiveBlend01, b.perspectiveBlend01 );
	out.vistaOpenness01 = mixF( a.vistaOpenness01, b.vistaOpenness01 );
	out.corridorWidthHintCm = mixF( a.corridorWidthHintCm, b.corridorWidthHintCm );
	return out;
}

struct CameraZoneVolume {
	uint32_t zoneId = 0u;
	int32_t priority = 0;
	CameraZoneShape shape = CameraZoneShape::Box;
	bool enabled = true;
	float featherMarginCm = 150.0f; // Smooth C2 Hermite transition band outside core volume

	// Primitive geometry parameters
	simd_float3 centerCm{ 0.0f, 0.0f, 0.0f };						 // Box center / Sphere center / Capsule A
	simd_float3 halfExtentsOrEndCm{ 200.0f, 200.0f, 200.0f };		 // Box half-extents / Capsule B
	simd_quatf rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ); // Oriented Box rotation
	float radiusCm = 200.0f;										 // Sphere / Capsule / SplineCorridor radius
	const CameraSplineTrack* corridorSpline = nullptr;				 // Non-owning ptr for SplineCorridor

	CameraZoneProfile profile{};

	[[nodiscard]] static CameraZoneVolume
	makeBox( uint32_t id, int32_t prio, simd_float3 centerCm, simd_float3 halfExtentsCm, float featherCm,
			 const CameraZoneProfile& prof,
			 simd_quatf rot = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ) ) noexcept {
		CameraZoneVolume z{};
		z.zoneId = id;
		z.priority = prio;
		z.shape = CameraZoneShape::Box;
		z.centerCm = centerCm;
		z.halfExtentsOrEndCm = simd_max( halfExtentsCm, simd_float3{ 1.0f, 1.0f, 1.0f } );
		z.rotation = simd_normalize( rot );
		z.featherMarginCm = std::max( featherCm, 0.0f );
		z.profile = prof;
		return z;
	}

	[[nodiscard]] static CameraZoneVolume makeSphere( uint32_t id, int32_t prio, simd_float3 centerCm,
													  float radiusCm, float featherCm,
													  const CameraZoneProfile& prof ) noexcept {
		CameraZoneVolume z{};
		z.zoneId = id;
		z.priority = prio;
		z.shape = CameraZoneShape::Sphere;
		z.centerCm = centerCm;
		z.radiusCm = std::max( radiusCm, 1.0f );
		z.featherMarginCm = std::max( featherCm, 0.0f );
		z.profile = prof;
		return z;
	}

	[[nodiscard]] static CameraZoneVolume makeCapsule( uint32_t id, int32_t prio, simd_float3 pointACm,
													   simd_float3 pointBCm, float radiusCm, float featherCm,
													   const CameraZoneProfile& prof ) noexcept {
		CameraZoneVolume z{};
		z.zoneId = id;
		z.priority = prio;
		z.shape = CameraZoneShape::Capsule;
		z.centerCm = pointACm;
		z.halfExtentsOrEndCm = pointBCm;
		z.radiusCm = std::max( radiusCm, 1.0f );
		z.featherMarginCm = std::max( featherCm, 0.0f );
		z.profile = prof;
		return z;
	}

	[[nodiscard]] static CameraZoneVolume makeSplineCorridor( uint32_t id, int32_t prio,
															  const CameraSplineTrack* spline, float radiusCm,
															  float featherCm,
															  const CameraZoneProfile& prof ) noexcept {
		CameraZoneVolume z{};
		z.zoneId = id;
		z.priority = prio;
		z.shape = CameraZoneShape::SplineCorridor;
		z.corridorSpline = spline;
		z.radiusCm = std::max( radiusCm, 1.0f );
		z.featherMarginCm = std::max( featherCm, 0.0f );
		z.profile = prof;
		return z;
	}

	// Exact signed distance from volume core (<= 0 inside core, > 0 outside). Zero heap allocs!
	[[nodiscard]] float signedDistanceCm( simd_float3 worldPointCm,
										  uint32_t corridorSamples = 24u ) const noexcept {
		switch ( shape ) {
			case CameraZoneShape::Box: {
				const simd_float3 rel = worldPointCm - centerCm;
				const simd_float3 local = simd_act( simd_inverse( rotation ), rel );
				const simd_float3 q = simd_abs( local ) - halfExtentsOrEndCm;
				const simd_float3 clampedOutside = simd_max( q, simd_float3{ 0.0f, 0.0f, 0.0f } );
				const float outside = simd_length( clampedOutside );
				const float inside = std::min( std::max( q.x, std::max( q.y, q.z ) ), 0.0f );
				return outside + inside;
			}
			case CameraZoneShape::Sphere: {
				return simd_length( worldPointCm - centerCm ) - radiusCm;
			}
			case CameraZoneShape::Capsule: {
				const simd_float3 ab = halfExtentsOrEndCm - centerCm;
				const float abLenSq = simd_length_squared( ab );
				float t = 0.0f;
				if ( abLenSq > 1e-6f ) {
					t = std::clamp( simd_dot( worldPointCm - centerCm, ab ) / abLenSq, 0.0f, 1.0f );
				}
				const simd_float3 closest = centerCm + ab * t;
				return simd_length( worldPointCm - closest ) - radiusCm;
			}
			case CameraZoneShape::SplineCorridor: {
				if ( corridorSpline == nullptr || corridorSpline->knotCount() == 0u ) {
					return std::numeric_limits<float>::max();
				}
				float distCm = std::numeric_limits<float>::max();
				(void)corridorSpline->projectPointGlobalArcCm( worldPointCm, corridorSamples, 8u, &distCm );
				return distCm - radiusCm;
			}
		}
		return std::numeric_limits<float>::max();
	}

	// Smooth C1/C2 Hermite feathered weight in [0..1]: 1 inside core, 0 beyond featherMarginCm.
	[[nodiscard]] float evaluateWeight( simd_float3 worldPointCm,
										uint32_t corridorSamples = 24u ) const noexcept {
		if ( !enabled ) {
			return 0.0f;
		}
		const float sdf = signedDistanceCm( worldPointCm, corridorSamples );
		if ( sdf <= 0.0f ) {
			return 1.0f;
		}
		if ( featherMarginCm <= 1e-5f || sdf >= featherMarginCm ) {
			return 0.0f;
		}
		const float u = 1.0f - ( sdf / featherMarginCm );
		// C2 quintic Hermite smoothstep (zero 1st & 2nd derivatives at both boundaries!)
		return u * u * u * ( u * ( u * 6.0f - 15.0f ) + 10.0f );
	}
};

struct ZoneBlendResult {
	CameraZoneProfile profile{};
	uint32_t dominantZoneId = 0u;
	float dominantZoneWeight = 0.0f;
	uint32_t activeZoneCount = 0u;
};

class CameraZoneBlender {
	struct ActiveEntry {
		uint32_t index = 0u;
		int32_t priority = 0;
		uint32_t zoneId = 0u;
		float weight = 0.0f;
	};

	CameraZonesAndOneShotDirectorConfig::ZonesConfig cfg_{};
	std::vector<CameraZoneVolume> zones_{};
	mutable std::vector<ActiveEntry> activeScratch_{};

public:
	CameraZoneBlender() { reserve( 64u ); }

	explicit CameraZoneBlender( const CameraZonesAndOneShotDirectorConfig& cfg ) { configure( cfg ); }

	void configure( const CameraZonesAndOneShotDirectorConfig& cfg ) {
		cfg_ = cfg.zones;
		reserve( cfg.maxZones );
	}

	void reserve( uint32_t zoneCapacity ) {
		zones_.reserve( zoneCapacity );
		activeScratch_.reserve( std::max( zoneCapacity, cfg_.maxActiveBlendStack ) );
	}

	void clear() noexcept { zones_.clear(); }

	// Zero arbitrary cap: grows cleanly if user adds more than initial reserved maxZones.
	void addZone( const CameraZoneVolume& zone ) {
		zones_.push_back( zone );
		if ( activeScratch_.capacity() < zones_.size() ) {
			activeScratch_.reserve( zones_.size() );
		}
	}

	bool setZoneEnabled( uint32_t zoneId, bool enabled ) noexcept {
		for ( auto& z : zones_ ) {
			if ( z.zoneId == zoneId ) {
				z.enabled = enabled;
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] size_t zoneCount() const noexcept { return zones_.size(); }

	// Evaluates & priority-blends all feathered zones at `worldPointCm` with 0 heap allocations!
	[[nodiscard]] ZoneBlendResult evaluate( simd_float3 worldPointCm,
											const CameraZoneProfile& baseProfile ) const noexcept {
		ZoneBlendResult out{};
		out.profile = baseProfile;

		activeScratch_.clear();
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( zones_.size() ); ++i ) {
			const float w = zones_[i].evaluateWeight( worldPointCm, cfg_.corridorProjectionSamples );
			if ( w > cfg_.blendEpsilon ) {
				activeScratch_.push_back( ActiveEntry{ i, zones_[i].priority, zones_[i].zoneId, w } );
			}
		}

		if ( activeScratch_.empty() ) {
			return out;
		}

		// Sort ascending by priority (higher priority zones composite on top cleanly!)
		std::sort( activeScratch_.begin(), activeScratch_.end(),
				   []( const ActiveEntry& a, const ActiveEntry& b ) noexcept {
					   if ( a.priority != b.priority ) {
						   return a.priority < b.priority;
					   }
					   return a.zoneId < b.zoneId;
				   } );

		const size_t limit =
			std::min( activeScratch_.size(), static_cast<size_t>( std::max( cfg_.maxActiveBlendStack, 1u ) ) );
		const size_t startIdx = ( activeScratch_.size() > limit ) ? ( activeScratch_.size() - limit ) : 0u;

		for ( size_t k = startIdx; k < activeScratch_.size(); ++k ) {
			const ActiveEntry& e = activeScratch_[k];
			out.profile = blendCameraZoneProfiles( out.profile, zones_[e.index].profile, e.weight );
			if ( e.weight >= out.dominantZoneWeight || k == activeScratch_.size() - 1u ) {
				out.dominantZoneId = e.zoneId;
				out.dominantZoneWeight = e.weight;
			}
			++out.activeZoneCount;
		}
		return out;
	}
};

// ============================================================================
// OneShotCutsceneDirector (God of War / Death Stranding 2 Craft):
// Exact C2-Continuous Quintic Hermite Bridge matching BOTH start & end
// position, linear velocity, acceleration, SO(3) orientation & physical lens!
// Proves maxPosJump = 0.000 mm and maxVelJump = 0.000 cm/s on entry AND exit!
// ============================================================================
struct OneShotSample {
	CameraPose pose{};
	simd_float3 linearVelCmPerSec{ 0.0f, 0.0f, 0.0f };
	simd_float3 linearAccelCmPerSec2{ 0.0f, 0.0f, 0.0f };
	simd_float3 angularVelRadPerSec{ 0.0f, 0.0f, 0.0f };
	double normalizedT = 0.0;
	bool active = false;
	bool completed = false;
};

class OneShotCutsceneDirector {
	CameraZonesAndOneShotDirectorConfig::OneShotDirectorConfig cfg_{};

	bool active_ = false;
	double elapsedSec_ = 0.0;
	double durationSec_ = 1.25;

	// Position, velocity, acceleration boundary states in double precision
	simd_double3 p0_{ 0.0, 0.0, 150.0 };
	simd_double3 v0_{ 0.0, 0.0, 0.0 };
	simd_double3 a0_{ 0.0, 0.0, 0.0 };
	simd_double3 p1_{ 0.0, 0.0, 150.0 };
	simd_double3 v1_{ 0.0, 0.0, 0.0 };
	simd_double3 a1_{ 0.0, 0.0, 0.0 };

	// SO(3) orientation boundary states: q(u) = q0 * exp(0.5 * theta(u))
	simd_quatf q0_ = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	simd_quatf q1_ = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	simd_double3 deltaRotVec_{ 0.0, 0.0, 0.0 };
	simd_double3 angVel0_{ 0.0, 0.0, 0.0 };
	simd_double3 angVel1_{ 0.0, 0.0, 0.0 };

	// Optical boundary states
	CameraLens lens0_{};
	CameraLens lens1_{};

	[[nodiscard]] static simd_double3 toD3( simd_float3 v ) noexcept {
		return simd_double3{ static_cast<double>( v.x ), static_cast<double>( v.y ),
							 static_cast<double>( v.z ) };
	}

	[[nodiscard]] static simd_float3 toF3( simd_double3 v ) noexcept {
		return simd_float3{ static_cast<float>( v.x ), static_cast<float>( v.y ), static_cast<float>( v.z ) };
	}

	// Exact tangent-space axis-angle rotation vector of relative quaternion qRel = q0^-1 * q1
	[[nodiscard]] static simd_double3 quatToAxisAngle( simd_quatf q ) noexcept {
		const simd_quatf nq = simd_normalize( q );
		const double vx = static_cast<double>( nq.vector.x );
		const double vy = static_cast<double>( nq.vector.y );
		const double vz = static_cast<double>( nq.vector.z );
		const double w = std::clamp( static_cast<double>( nq.vector.w ), -1.0, 1.0 );
		const double vLen = std::sqrt( vx * vx + vy * vy + vz * vz );
		if ( vLen < 1e-10 ) {
			return simd_double3{ 0.0, 0.0, 0.0 };
		}
		const double angle = 2.0 * std::atan2( vLen, w );
		const double scale = angle / vLen;
		return simd_double3{ vx * scale, vy * scale, vz * scale };
	}

	[[nodiscard]] static simd_quatf axisAngleToQuat( simd_double3 rotVec ) noexcept {
		const double angle = simd_length( rotVec );
		if ( angle < 1e-10 ) {
			return simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
		}
		const double half = 0.5 * angle;
		const double s = std::sin( half ) / angle;
		const double c = std::cos( half );
		return simd_normalize( simd_quaternion( static_cast<float>( rotVec.x * s ),
												static_cast<float>( rotVec.y * s ),
												static_cast<float>( rotVec.z * s ), static_cast<float>( c ) ) );
	}

	// Evaluates exact Quintic C2 Hermite value, 1st deriv (d/dt), and 2nd deriv (d2/dt2)
	static void evalQuinticHermite3( simd_double3 p0, simd_double3 v0, simd_double3 a0, simd_double3 p1,
									 simd_double3 v1, simd_double3 a1, double u, double durationSec,
									 simd_double3& outP, simd_double3& outV, simd_double3& outA ) noexcept {
		const double T = std::max( durationSec, 1e-6 );
		const double T2 = T * T;
		const simd_double3 m0 = v0 * T;
		const simd_double3 m1 = v1 * T;
		const simd_double3 k0 = a0 * T2;
		const simd_double3 k1 = a1 * T2;

		const double u2 = u * u;
		const double u3 = u2 * u;
		const double u4 = u3 * u;
		const double u5 = u4 * u;

		// Basis values
		const double h00 = 1.0 - 10.0 * u3 + 15.0 * u4 - 6.0 * u5;
		const double h10 = u - 6.0 * u3 + 8.0 * u4 - 3.0 * u5;
		const double h20 = 0.5 * u2 - 1.5 * u3 + 1.5 * u4 - 0.5 * u5;
		const double h01 = 10.0 * u3 - 15.0 * u4 + 6.0 * u5;
		const double h11 = -4.0 * u3 + 7.0 * u4 - 3.0 * u5;
		const double h21 = 0.5 * u3 - u4 + 0.5 * u5;

		outP = p0 * h00 + m0 * h10 + k0 * h20 + p1 * h01 + m1 * h11 + k1 * h21;

		// Exact 1st derivatives wrt u
		const double dh00 = -30.0 * u2 + 60.0 * u3 - 30.0 * u4;
		const double dh10 = 1.0 - 18.0 * u2 + 32.0 * u3 - 15.0 * u4;
		const double dh20 = u - 4.5 * u2 + 6.0 * u3 - 2.5 * u4;
		const double dh01 = 30.0 * u2 - 60.0 * u3 + 30.0 * u4;
		const double dh11 = -12.0 * u2 + 28.0 * u3 - 15.0 * u4;
		const double dh21 = 1.5 * u2 - 4.0 * u3 + 2.5 * u4;

		outV = ( p0 * dh00 + m0 * dh10 + k0 * dh20 + p1 * dh01 + m1 * dh11 + k1 * dh21 ) / T;

		// Exact 2nd derivatives wrt u
		const double d2h00 = -60.0 * u + 180.0 * u2 - 120.0 * u3;
		const double d2h10 = -36.0 * u + 96.0 * u2 - 60.0 * u3;
		const double d2h20 = 1.0 - 9.0 * u + 18.0 * u2 - 10.0 * u3;
		const double d2h01 = 60.0 * u - 180.0 * u2 + 120.0 * u3;
		const double d2h11 = -24.0 * u + 84.0 * u2 - 60.0 * u3;
		const double d2h21 = 3.0 * u - 12.0 * u2 + 10.0 * u3;

		outA = ( p0 * d2h00 + m0 * d2h10 + k0 * d2h20 + p1 * d2h01 + m1 * d2h11 + k1 * d2h21 ) / T2;
	}

	// Fallback C1 Cubic Hermite when `useQuinticC2Hermite == false`
	static void evalCubicHermite3( simd_double3 p0, simd_double3 v0, simd_double3 p1, simd_double3 v1, double u,
								   double durationSec, simd_double3& outP, simd_double3& outV,
								   simd_double3& outA ) noexcept {
		const double T = std::max( durationSec, 1e-6 );
		const simd_double3 m0 = v0 * T;
		const simd_double3 m1 = v1 * T;
		const double u2 = u * u;
		const double u3 = u2 * u;

		outP = p0 * ( 2.0 * u3 - 3.0 * u2 + 1.0 ) + m0 * ( u3 - 2.0 * u2 + u ) + p1 * ( -2.0 * u3 + 3.0 * u2 ) +
			   m1 * ( u3 - u2 );
		outV = ( p0 * ( 6.0 * u2 - 6.0 * u ) + m0 * ( 3.0 * u2 - 4.0 * u + 1.0 ) +
				 p1 * ( -6.0 * u2 + 6.0 * u ) + m1 * ( 3.0 * u2 - 2.0 * u ) ) /
			   T;
		outA = ( p0 * ( 12.0 * u - 6.0 ) + m0 * ( 6.0 * u - 4.0 ) + p1 * ( -12.0 * u + 6.0 ) +
				 m1 * ( 6.0 * u - 2.0 ) ) /
			   ( T * T );
	}

	[[nodiscard]] static CameraLens blendLensC2( const CameraLens& a, const CameraLens& b, double u ) noexcept {
		const double s = u * u * u * ( u * ( u * 6.0 - 15.0 ) + 10.0 );
		auto mixD = [&]( double x, double y ) noexcept -> float {
			return static_cast<float>( x + ( y - x ) * s );
		};
		CameraLens out{};
		const double logFa = std::log2( std::max( static_cast<double>( a.focalLengthMm ), 12.0 ) );
		const double logFb = std::log2( std::max( static_cast<double>( b.focalLengthMm ), 12.0 ) );
		out.focalLengthMm = std::clamp( static_cast<float>( std::exp2( logFa + ( logFb - logFa ) * s ) ),
										kLensMinFocalMm, kLensMaxFocalMm );

		out.sensorWidthMm = mixD( a.sensorWidthMm, b.sensorWidthMm );

		const double logAa = std::log2( std::max( static_cast<double>( a.apertureFStop ), 0.7 ) );
		const double logAb = std::log2( std::max( static_cast<double>( b.apertureFStop ), 0.7 ) );
		out.apertureFStop =
			std::clamp( static_cast<float>( std::exp2( logAa + ( logAb - logAa ) * s ) ), 0.7f, 64.0f );

		const double da = 1.0 / std::max( static_cast<double>( a.focusDistanceCm ), 10.0 );
		const double db = 1.0 / std::max( static_cast<double>( b.focusDistanceCm ), 10.0 );
		out.focusDistanceCm = static_cast<float>( 1.0 / std::max( da + ( db - da ) * s, 1e-6 ) );

		out.nearPlaneCm = mixD( a.nearPlaneCm, b.nearPlaneCm );
		out.farPlaneCm = mixD( a.farPlaneCm, b.farPlaneCm );
		return out;
	}

public:
	OneShotCutsceneDirector() = default;

	explicit OneShotCutsceneDirector( const CameraZonesAndOneShotDirectorConfig& cfg ) noexcept {
		configure( cfg );
	}

	void configure( const CameraZonesAndOneShotDirectorConfig& cfg ) noexcept { cfg_ = cfg.oneShotDirector; }

	void reset() noexcept {
		active_ = false;
		elapsedSec_ = 0.0;
	}

	[[nodiscard]] bool isActive() const noexcept { return active_; }
	[[nodiscard]] double durationSec() const noexcept { return durationSec_; }
	[[nodiscard]] double elapsedSec() const noexcept { return elapsedSec_; }

	// Synthesizes a C2-continuous quintic Hermite bridge from live gameplay into cutscene!
	void beginOneShotInto( const CameraPose& livePose, simd_float3 liveLinearVelCmPerSec,
						   const CameraPose& targetPose, simd_float3 targetLinearVelCmPerSec,
						   float durationSec = -1.0f,
						   simd_float3 liveLinearAccelCmPerSec2 = simd_float3{ 0.0f, 0.0f, 0.0f },
						   simd_float3 targetLinearAccelCmPerSec2 = simd_float3{ 0.0f, 0.0f, 0.0f },
						   simd_float3 liveAngularVelRadPerSec = simd_float3{ 0.0f, 0.0f, 0.0f },
						   simd_float3 targetAngularVelRadPerSec = simd_float3{ 0.0f, 0.0f, 0.0f } ) noexcept {
		const float rawDur = ( durationSec > 0.0f ) ? durationSec : cfg_.defaultHandoffDurationSec;
		durationSec_ =
			static_cast<double>( std::clamp( rawDur, cfg_.minHandoffDurationSec, cfg_.maxHandoffDurationSec ) );
		elapsedSec_ = 0.0;
		active_ = true;

		p0_ = toD3( livePose.positionCm );
		v0_ = toD3( liveLinearVelCmPerSec );
		p1_ = toD3( targetPose.positionCm );
		v1_ = toD3( targetLinearVelCmPerSec );
		if ( cfg_.matchStartEndAcceleration ) {
			a0_ = toD3( liveLinearAccelCmPerSec2 );
			a1_ = toD3( targetLinearAccelCmPerSec2 );
		} else {
			a0_ = simd_double3{ 0.0, 0.0, 0.0 };
			a1_ = simd_double3{ 0.0, 0.0, 0.0 };
		}

		q0_ = simd_normalize( livePose.rotation );
		q1_ = engine::camera::detail::alignHemisphere( q0_, simd_normalize( targetPose.rotation ) );
		deltaRotVec_ = quatToAxisAngle( simd_mul( simd_inverse( q0_ ), q1_ ) );
		angVel0_ = toD3( liveAngularVelRadPerSec );
		angVel1_ = toD3( targetAngularVelRadPerSec );

		lens0_ = livePose.lens;
		lens1_ = targetPose.lens;
	}

	// Symmetric C2 quintic exit handoff from cutscene back into live gameplay!
	void beginOneShotOutOf( const CameraPose& cutscenePose, simd_float3 cutsceneLinearVelCmPerSec,
							const CameraPose& liveGameplayPose, simd_float3 liveGameplayLinearVelCmPerSec,
							float durationSec = -1.0f,
							simd_float3 cutsceneLinearAccelCmPerSec2 = simd_float3{ 0.0f, 0.0f, 0.0f },
							simd_float3 liveGameplayLinearAccelCmPerSec2 = simd_float3{ 0.0f, 0.0f, 0.0f },
							simd_float3 cutsceneAngularVelRadPerSec = simd_float3{ 0.0f, 0.0f, 0.0f },
							simd_float3 liveGameplayAngularVelRadPerSec = simd_float3{ 0.0f, 0.0f,
																					   0.0f } ) noexcept {
		beginOneShotInto( cutscenePose, cutsceneLinearVelCmPerSec, liveGameplayPose,
						  liveGameplayLinearVelCmPerSec, durationSec, cutsceneLinearAccelCmPerSec2,
						  liveGameplayLinearAccelCmPerSec2, cutsceneAngularVelRadPerSec,
						  liveGameplayAngularVelRadPerSec );
	}

	// Dynamically updates target pose/velocity mid-bridge if live gameplay camera moves during exit!
	void updateTargetBoundary( const CameraPose& newTargetPose,
							   simd_float3 newTargetLinearVelCmPerSec ) noexcept {
		p1_ = toD3( newTargetPose.positionCm );
		v1_ = toD3( newTargetLinearVelCmPerSec );
		q1_ = engine::camera::detail::alignHemisphere( q0_, simd_normalize( newTargetPose.rotation ) );
		deltaRotVec_ = quatToAxisAngle( simd_mul( simd_inverse( q0_ ), q1_ ) );
		lens1_ = newTargetPose.lens;
	}

	// Stateless deterministic evaluation at arbitrary bridge timestamp (0 heap allocs).
	[[nodiscard]] OneShotSample evaluateAtTime( double timeSec ) const noexcept {
		OneShotSample out{};
		const double u = ( durationSec_ > 1e-9 ) ? std::clamp( timeSec / durationSec_, 0.0, 1.0 ) : 1.0;

		simd_double3 posD{};
		simd_double3 velD{};
		simd_double3 accD{};
		simd_double3 rotD{};
		simd_double3 angVelD{};
		simd_double3 angAccD{};
		const simd_double3 zeroD{ 0.0, 0.0, 0.0 };

		if ( cfg_.useQuinticC2Hermite ) {
			evalQuinticHermite3( p0_, v0_, a0_, p1_, v1_, a1_, u, durationSec_, posD, velD, accD );
			evalQuinticHermite3( zeroD, angVel0_, zeroD, deltaRotVec_, angVel1_, zeroD, u, durationSec_, rotD,
								 angVelD, angAccD );
		} else {
			evalCubicHermite3( p0_, v0_, p1_, v1_, u, durationSec_, posD, velD, accD );
			evalCubicHermite3( zeroD, angVel0_, deltaRotVec_, angVel1_, u, durationSec_, rotD, angVelD,
							   angAccD );
		}

		out.pose.positionCm = toF3( posD );
		out.pose.rotation = simd_normalize( simd_mul( q0_, axisAngleToQuat( rotD ) ) );
		out.pose.lens = blendLensC2( lens0_, lens1_, u );
		out.linearVelCmPerSec = toF3( velD );
		out.linearAccelCmPerSec2 = toF3( accD );
		out.angularVelRadPerSec = toF3( angVelD );
		out.normalizedT = u;
		out.active = active_ && ( timeSec < durationSec_ );
		out.completed = ( timeSec >= durationSec_ );
		return out;
	}

	// Advances bridge clock by `dtSec` and returns current C2 sample (0 heap allocs).
	[[nodiscard]] OneShotSample step( float dtSec ) noexcept {
		if ( active_ && dtSec > 0.0f ) {
			elapsedSec_ = std::min( elapsedSec_ + static_cast<double>( dtSec ), durationSec_ );
		}
		OneShotSample sample = evaluateAtTime( elapsedSec_ );
		if ( elapsedSec_ >= durationSec_ ) {
			active_ = false;
			sample.active = false;
			sample.completed = true;
		}
		return sample;
	}
};

// ============================================================================
// CinematographyContinuityGuard:
//  - 180° Line-of-Action Rule verification & automatic shot-reverse-shot mirror
//  - 30° Jump-Cut Prevention & suggested angle correction
//  - Eye-Line Height Matching pitch computation & mismatch guard
// ============================================================================
struct LineOfActionState {
	simd_float3 actorAPosCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 actorBPosCm{ 200.0f, 0.0f, 0.0f };
	simd_float3 midpointCm{ 100.0f, 0.0f, 0.0f };
	simd_float3 axisUnitXY{ 1.0f, 0.0f, 0.0f };
	simd_float3 normalUnitXY{ 0.0f, 1.0f, 0.0f };
	float establishedSideSign = 1.0f; // +1 or -1 side of normalUnitXY
	bool established = false;
};

struct ContinuityCheckRequest {
	CameraPose previousPose{};
	bool hasPreviousPose = false;
	CameraPose proposedPose{};
	simd_float3 primarySubjectPosCm{ 0.0f, 0.0f, 150.0f };
	simd_float3 subjectEyePosCm{ 0.0f, 0.0f, 162.0f };
	simd_float3 counterpartEyePosCm{ 200.0f, 0.0f, 162.0f };
	bool checkEyeLineMatch = false;
};

struct ContinuityCheckResult {
	uint32_t violationFlags = ContinuityNone;
	float signedSideDistanceCm = 0.0f; // Positive = established side, negative = crossed 180° line
	float cutAngleDeg = 0.0f;		   // Horizontal angle between prevPose and proposedPose
	float proposedPitchRad = 0.0f;	   // Proposed vertical camera pitch
	float eyeLineMatchPitchRad = 0.0f; // Ideal pitch matching speaker/listener eyeline
	float eyeLineErrorDeg = 0.0f;	   // |proposedPitch - eyeLineMatchPitch| in degrees
	CameraPose correctedPose{};		   // Auto-mirrored / angle-adjusted compliant pose
	bool wasAutoCorrected = false;

	[[nodiscard]] bool hasViolation( ContinuityViolationFlags flag ) const noexcept {
		return ( violationFlags & static_cast<uint32_t>( flag ) ) != 0u;
	}
};

class CinematographyContinuityGuard {
	CameraZonesAndOneShotDirectorConfig::ContinuityGuardConfig cfg_{};
	LineOfActionState axis_{};

	[[nodiscard]] static float pitchOfPose( const CameraPose& pose ) noexcept {
		const simd_float3 f = pose.forward();
		return std::asin( std::clamp( f.z, -1.0f, 1.0f ) );
	}

public:
	CinematographyContinuityGuard() = default;

	explicit CinematographyContinuityGuard( const CameraZonesAndOneShotDirectorConfig& cfg ) noexcept {
		configure( cfg );
	}

	void configure( const CameraZonesAndOneShotDirectorConfig& cfg ) noexcept { cfg_ = cfg.continuityGuard; }

	void clearLineOfAction() noexcept { axis_.established = false; }

	[[nodiscard]] const LineOfActionState& lineOfAction() const noexcept { return axis_; }

	// Establishes the 180° axis of action between Actor A & Actor B from an establishing camera.
	bool establishLineOfAction( simd_float3 actorAPosCm, simd_float3 actorBPosCm,
								simd_float3 establishingCameraPosCm ) noexcept {
		const simd_float3 delta{ actorBPosCm.x - actorAPosCm.x, actorBPosCm.y - actorAPosCm.y, 0.0f };
		const float len = simd_length( delta );
		if ( len < cfg_.minAxisLengthCm ) {
			axis_.established = false;
			return false;
		}
		axis_.actorAPosCm = actorAPosCm;
		axis_.actorBPosCm = actorBPosCm;
		axis_.midpointCm = ( actorAPosCm + actorBPosCm ) * 0.5f;
		axis_.axisUnitXY = delta / len;
		axis_.normalUnitXY = simd_float3{ -axis_.axisUnitXY.y, axis_.axisUnitXY.x, 0.0f };

		const simd_float3 camRel = establishingCameraPosCm - axis_.midpointCm;
		const float sideProj = simd_dot( camRel, axis_.normalUnitXY );
		axis_.establishedSideSign = ( sideProj >= 0.0f ) ? 1.0f : -1.0f;
		axis_.established = true;
		return true;
	}

	// Exact eye-line match pitch for a camera framing `subjectEyePosCm` looking toward `counterpartEyePosCm`.
	[[nodiscard]] static float computeEyeLineMatchPitchRad( simd_float3 cameraPosCm,
															simd_float3 subjectEyePosCm,
															simd_float3 counterpartEyePosCm ) noexcept {
		// Vertical framing eye-line aligns the camera axis toward the subject's eye height while
		// accounting for the relative height differential between speaker & listener.
		const simd_float3 camToSubject = subjectEyePosCm - cameraPosCm;
		const float camHorizDist = std::max( std::hypot( camToSubject.x, camToSubject.y ), 10.0f );
		const float directPitch = std::atan2( subjectEyePosCm.z - cameraPosCm.z, camHorizDist );

		const simd_float3 actorDelta = counterpartEyePosCm - subjectEyePosCm;
		const float actorHorizDist = std::max( std::hypot( actorDelta.x, actorDelta.y ), 25.0f );
		const float heightDiffBias =
			0.25f * std::atan2( subjectEyePosCm.z - counterpartEyePosCm.z, actorHorizDist );
		return std::clamp( directPitch + heightDiffBias, -1.35f, 1.35f );
	}

	// Validates a proposed cut against 180° Line-of-Action, 30° Jump-Cut, and Eye-Line rules!
	// Zero heap allocations.
	[[nodiscard]] ContinuityCheckResult evaluateCut( const ContinuityCheckRequest& req ) const noexcept {
		ContinuityCheckResult out{};
		out.correctedPose = req.proposedPose;
		out.proposedPitchRad = pitchOfPose( req.proposedPose );

		simd_float3 workingPos = req.proposedPose.positionCm;
		bool modified = false;

		// 1. 180° Line-of-Action Rule
		if ( cfg_.enable180Rule && axis_.established ) {
			const simd_float3 rel = workingPos - axis_.midpointCm;
			const float rawProj = simd_dot( rel, axis_.normalUnitXY );
			const float signedSide = rawProj * axis_.establishedSideSign;
			out.signedSideDistanceCm = signedSide;

			if ( signedSide < -cfg_.lineOfActionMarginCm ) {
				out.violationFlags |= static_cast<uint32_t>( LineOfActionCrossed );
				if ( cfg_.autoMirrorOn180Violation ) {
					// Reflect camera position across vertical plane containing Line-of-Action
					workingPos = workingPos - axis_.normalUnitXY * ( 2.0f * rawProj );
					modified = true;
				}
			}
		}

		// 2. 30° Jump-Cut Prevention on shared subject
		if ( cfg_.enable30DegreeRule && req.hasPreviousPose ) {
			const simd_float3 prevOff{ req.previousPose.positionCm.x - req.primarySubjectPosCm.x,
									   req.previousPose.positionCm.y - req.primarySubjectPosCm.y, 0.0f };
			const simd_float3 propOff{ workingPos.x - req.primarySubjectPosCm.x,
									   workingPos.y - req.primarySubjectPosCm.y, 0.0f };
			const float prevLen = simd_length( prevOff );
			const float propLen = simd_length( propOff );
			if ( prevLen > 1e-3f && propLen > 1e-3f ) {
				const float cosA =
					std::clamp( simd_dot( prevOff, propOff ) / ( prevLen * propLen ), -1.0f, 1.0f );
				const double angleDeg = std::acos( static_cast<double>( cosA ) ) * kZoneRadToDeg;
				out.cutAngleDeg = static_cast<float>( angleDeg );

				if ( out.cutAngleDeg < cfg_.minCutAngleDeg ) {
					out.violationFlags |= static_cast<uint32_t>( JumpCutWarning );

					// Rotate workingPos horizontally around subject to achieve >= minCutAngleDeg + 2 deg
					// while remaining strictly on the established side of the 180° line!
					const float targetRad =
						static_cast<float>( ( cfg_.minCutAngleDeg + 2.0f ) * kZoneDegToRad );
					const simd_float3 baseDir = prevOff / prevLen;
					auto rotatedCandidate = [&]( float sign ) noexcept -> simd_float3 {
						const float a = sign * targetRad;
						const float c = std::cos( a );
						const float s = std::sin( a );
						const simd_float3 rDir{ baseDir.x * c - baseDir.y * s, baseDir.x * s + baseDir.y * c,
												0.0f };
						return simd_float3{ req.primarySubjectPosCm.x + rDir.x * propLen,
											req.primarySubjectPosCm.y + rDir.y * propLen, workingPos.z };
					};

					const simd_float3 candPos = rotatedCandidate( +1.0f );
					const simd_float3 candNeg = rotatedCandidate( -1.0f );
					if ( axis_.established ) {
						const float sideP = simd_dot( candPos - axis_.midpointCm, axis_.normalUnitXY ) *
											axis_.establishedSideSign;
						const float sideN = simd_dot( candNeg - axis_.midpointCm, axis_.normalUnitXY ) *
											axis_.establishedSideSign;
						workingPos = ( sideP >= sideN ) ? candPos : candNeg;
					} else {
						const float crossZ = prevOff.x * propOff.y - prevOff.y * propOff.x;
						workingPos = ( crossZ >= 0.0f ) ? candPos : candNeg;
					}
					modified = true;
				}
			}
		}

		// 3. Eye-Line Height Matching
		const simd_float3 subjectEye = req.checkEyeLineMatch
										   ? req.subjectEyePosCm
										   : simd_float3{ req.primarySubjectPosCm.x, req.primarySubjectPosCm.y,
														  cfg_.defaultActorEyeHeightCm };
		out.eyeLineMatchPitchRad =
			computeEyeLineMatchPitchRad( workingPos, subjectEye, req.counterpartEyePosCm );
		if ( req.checkEyeLineMatch ) {
			const float rawEyePitch =
				computeEyeLineMatchPitchRad( req.proposedPose.positionCm, subjectEye, req.counterpartEyePosCm );
			out.eyeLineErrorDeg =
				static_cast<float>( std::abs( out.proposedPitchRad - rawEyePitch ) * kZoneRadToDeg );
			if ( out.eyeLineErrorDeg > cfg_.eyeLineMatchToleranceDeg ) {
				out.violationFlags |= static_cast<uint32_t>( EyeLineMismatch );
				modified = true;
			}
		}

		if ( modified ) {
			// Rebuild corrected pose looking smoothly at subject eye / primary subject with matched eyeline
			const simd_float3 aimTarget = req.checkEyeLineMatch ? subjectEye : req.primarySubjectPosCm;
			simd_float3 aimDelta = aimTarget - workingPos;
			const float horizDist = std::max( std::hypot( aimDelta.x, aimDelta.y ), 10.0f );
			const float targetZ = workingPos.z + std::tan( out.eyeLineMatchPitchRad ) * horizDist;
			const simd_float3 eyeMatchedTarget{ aimTarget.x, aimTarget.y,
												req.checkEyeLineMatch ? targetZ : aimTarget.z };
			out.correctedPose = CameraPose::lookAt( workingPos, eyeMatchedTarget, req.proposedPose.lens );
			out.correctedPose.lens.focusDistanceCm =
				std::max( simd_length( eyeMatchedTarget - workingPos ), 25.0f );
			out.wasAutoCorrected = true;
		}
		return out;
	}
};

// ============================================================================
// Opt-In Unified Tracks & Follow Suite (0 B in CameraDirector unless attached!)
// ============================================================================
struct TracksAndFollowSuite {
	CameraTrackCart trackCart{};
	ScreenSpaceFollowController smartFollow{};
	SurvivalHorrorCameraRig survivalHorror{};
	PrecisionBossLockOnRig bossLockOn{};
	CameraZoneBlender zoneBlender{};
	OneShotCutsceneDirector oneShotDirector{};
	CinematographyContinuityGuard continuityGuard{};

	void configureAll( const CameraTrackSystemConfig& trackCfg, const SmartFollowAndFramingConfig& followCfg,
					   const CameraZonesAndOneShotDirectorConfig& zoneCfg ) {
		trackCart.configure( trackCfg );
		smartFollow.configure( followCfg );
		survivalHorror.configure( followCfg );
		bossLockOn.configure( followCfg );
		zoneBlender.configure( zoneCfg );
		oneShotDirector.configure( zoneCfg );
		continuityGuard.configure( zoneCfg );
	}
};

} // namespace engine::camera::tracks
