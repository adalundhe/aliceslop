#pragma once

#include "Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.h"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine::camera::cinema_frontier {

// ============================================================================
// Physical Camera Mount Dynamics (Steadicam, Technocrane, Dolly, Heavy 18kg
// Shoulder Rig, Pursuit Arm, Bolt Motion-Control Robot), Exact 3D Scheimpflug
// Tilted Focal Plane, Follow-Focus Servo Puller, Cinema Aspect Mattes & DP Assist
//
// Units:
//  - Physical camera mount world kinematics: metres (m), kg, radians, seconds
//    (with explicit positionCm() helpers for cm-based scene integration)
//  - Optical dimensions & CoC: millimetres (mm)
//  - Zero steady-state CPU hot-path heap allocations
// ============================================================================

inline constexpr float kRigPi = 3.14159265358979323846f;
inline constexpr float kRigDegToRad = kRigPi / 180.0f;
inline constexpr float kRigRadToDeg = 180.0f / kRigPi;
inline constexpr float kRigGravityMps2 = 9.80665f;

enum class CameraMountType : uint8_t {
	SteadicamGimbal = 0,
	TechnocraneJib = 1,
	DollyTrack = 2,
	HeavyShoulderRig_18kg = 3,
	PursuitArm = 4,
	BoltMotionControlRobot = 5,
};

enum class AspectMatteId : uint8_t {
	None_FullGate = 0,
	ImaxGT_1_43 = 1,
	ImaxDigital_1_90 = 2,
	Scope_2_39 = 3,
	Flat_1_85 = 4,
	Hasselblad_4_3 = 5,
};

[[nodiscard]] constexpr float aspectMatteTargetRatio( AspectMatteId id ) noexcept {
	switch ( id ) {
		case AspectMatteId::None_FullGate:
			return 0.0f;
		case AspectMatteId::ImaxGT_1_43:
			return 1.43f;
		case AspectMatteId::ImaxDigital_1_90:
			return 1.90f;
		case AspectMatteId::Scope_2_39:
			return 2.39f;
		case AspectMatteId::Flat_1_85:
			return 1.85f;
		case AspectMatteId::Hasselblad_4_3:
			return 4.0f / 3.0f;
	}
	return 0.0f;
}

// Computes exact normalized crop rect (minU, minV, maxU, maxV) for letterbox or pillarbox aspect matte
[[nodiscard]] inline simd_float4 computeAspectMatteRect( AspectMatteId id, float viewportAspect ) noexcept {
	const float target = aspectMatteTargetRatio( id );
	const float vp = std::max( viewportAspect, 0.25f );
	if ( target <= 1e-4f || std::abs( target - vp ) < 1e-4f ) {
		return simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
	}
	if ( target > vp ) {
		// Letterbox top & bottom
		const float activeH = vp / target;
		const float marginV = 0.5f * ( 1.0f - activeH );
		return simd_make_float4( 0.0f, marginV, 1.0f, 1.0f - marginV );
	}
	// Pillarbox left & right (e.g. 1.43:1 IMAX GT or 4:3 Hasselblad on 16:9 viewport!)
	const float activeW = target / vp;
	const float marginU = 0.5f * ( 1.0f - activeW );
	return simd_make_float4( marginU, 0.0f, 1.0f - marginU, 1.0f );
}

// ============================================================================
// Scheimpflug 3D Tilted Focal Plane (Exact Hinged-Plane Optics Geometry!)
//
// Camera space: +Z forward along optical axis, +X right, +Y up (metres).
// Screen UV: u in [0, 1] left->right, v in [0, 1] top->bottom.
//
// Exact 3D Plane of Sharp Focus (Merklinger / Scheimpflug Principle):
//   1 / z_focus(t_x, t_y) = 1 / z_0 + (tan(swing) / f_m) * t_x + (tan(tilt) / f_m) * t_y
// where t_x = x / z = (2u - 1) * (sensorW / (2 f)), t_y = y / z = (1 - 2v) * (sensorH / (2 f)).
// Note: Multiplying through by z_focus gives the EXACT 3D plane equation:
//   (tan(swing) / f_m) * x + (tan(tilt) / f_m) * y + (1 / z_0) * z = 1.
// ============================================================================
struct ScheimpflugFocusPlane {
	float focusDistanceM = 3.5f; // Nominal on-axis focus distance z_0 (metres)
	float focalLengthMm = 50.0f;
	float apertureFStop = 2.8f;
	float sensorWidthMm = 36.0f;
	float sensorHeightMm = 24.0f;
	float tiltDeg = 0.0f;  // Vertical lens standard tilt around camera X axis (degrees)
	float swingDeg = 0.0f; // Horizontal lens standard swing around camera Y axis (degrees)

	// Merklinger hinge distance J = f / sin(psi) in metres (inf when planar)
	[[nodiscard]] float hingeDistanceM() const noexcept {
		const float ca = std::cos( tiltDeg * kRigDegToRad );
		const float cb = std::cos( swingDeg * kRigDegToRad );
		const float cosPsi = std::clamp( ca * cb, -1.0f, 1.0f );
		const float sinPsi = std::sqrt( std::max( 1.0f - cosPsi * cosPsi, 0.0f ) );
		if ( sinPsi < 1e-6f ) {
			return 1e9f;
		}
		return ( focalLengthMm * 1e-3f ) / sinPsi;
	}

	// Unit normal of the 3D Plane of Sharp Focus in camera space (+X right, +Y up, +Z forward)
	[[nodiscard]] simd_float3 focusPlaneNormalCameraSpace() const noexcept {
		const float fM = std::max( focalLengthMm * 1e-3f, 1e-4f );
		const float kx = std::tan( swingDeg * kRigDegToRad ) / fM;
		const float ky = std::tan( tiltDeg * kRigDegToRad ) / fM;
		const float kz = 1.0f / std::max( focusDistanceM, 0.05f );
		return simd_normalize( simd_make_float3( kx, ky, kz ) );
	}

	// Exact sharp-focus inverse distance (diopters = 1/m) for ray slope (tx = x/z, ty = y/z)
	[[nodiscard]] float invFocusDistanceDioptersForSlope( float tx, float ty ) const noexcept {
		const float fM = std::max( focalLengthMm * 1e-3f, 1e-4f );
		const float invZ0 = 1.0f / std::max( focusDistanceM, 0.05f );
		const float kx = std::tan( swingDeg * kRigDegToRad ) / fM;
		const float ky = std::tan( tiltDeg * kRigDegToRad ) / fM;
		return invZ0 + kx * tx + ky * ty;
	}

	// Exact sharp-focus inverse distance (diopters = 1/m) at screen UV (u in [0,1], v in [0,1] top->bottom)
	[[nodiscard]] float invFocusDistanceDioptersAtUv( float u, float v ) const noexcept {
		const float fMm = std::max( focalLengthMm, 1.0f );
		const float tx = ( 2.0f * u - 1.0f ) * ( 0.5f * sensorWidthMm / fMm );
		const float ty = ( 1.0f - 2.0f * v ) * ( 0.5f * sensorHeightMm / fMm );
		return invFocusDistanceDioptersForSlope( tx, ty );
	}

	// Exact signed Circle of Confusion (mm) on the sensor for a 3D camera-space point (x, y, z) in metres!
	// Positive => behind Plane of Sharp Focus; Negative => in front of Plane of Sharp Focus; 0 => tack-sharp!
	[[nodiscard]] float signedCocMmForCameraPoint( simd_float3 pointCameraM ) const noexcept {
		const float z = std::max( pointCameraM.z, 0.02f );
		const float tx = pointCameraM.x / z;
		const float ty = pointCameraM.y / z;
		const float invFocusM = invFocusDistanceDioptersForSlope( tx, ty );
		const float invDepthM = 1.0f / z;

		// Thin-lens physical CoC in diopter form:
		//   c_mm = (f_mm^2 / N) * (1/z_focus_mm - 1/z_mm) / (1 - f_mm / z_focus_mm)
		const float fMm = std::max( focalLengthMm, 1.0f );
		const float fStop = std::max( apertureFStop, 0.5f );
		const float invFocusMm = invFocusM * 1e-3f;
		const float invDepthMm = invDepthM * 1e-3f;
		const float denom = std::max( 1.0f - fMm * std::max( invFocusMm, 0.0f ), 0.05f );
		return ( ( fMm * fMm ) / ( fStop * denom ) ) * ( invFocusMm - invDepthMm );
	}

	// Exact signed Circle of Confusion (mm) at screen UV (u, v) and depth zM (metres)
	[[nodiscard]] float signedCocMmAtUvDepth( float u, float v, float zM ) const noexcept {
		const float fMm = std::max( focalLengthMm, 1.0f );
		const float tx = ( 2.0f * u - 1.0f ) * ( 0.5f * sensorWidthMm / fMm );
		const float ty = ( 1.0f - 2.0f * v ) * ( 0.5f * sensorHeightMm / fMm );
		return signedCocMmForCameraPoint( simd_make_float3( tx * zM, ty * zM, zM ) );
	}

	// Solves exact (focusDistanceM, tiltDeg) placing BOTH near-bottom & far-top targets strictly on the 3D
	// PoSF!
	void solveVerticalTiltForTwoUvDepths( float nearV, float nearDepthM, float farV,
										  float farDepthM ) noexcept {
		const float fMm = std::max( focalLengthMm, 1.0f );
		const float fM = fMm * 1e-3f;
		const float tyNear = ( 1.0f - 2.0f * nearV ) * ( 0.5f * sensorHeightMm / fMm );
		const float tyFar = ( 1.0f - 2.0f * farV ) * ( 0.5f * sensorHeightMm / fMm );
		const float dTy = tyFar - tyNear;
		if ( std::abs( dTy ) < 1e-5f ) {
			return;
		}
		const float invNear = 1.0f / std::max( nearDepthM, 0.05f );
		const float invFar = 1.0f / std::max( farDepthM, 0.05f );
		const float ky = ( invFar - invNear ) / dTy;
		const float tanTilt = ky * fM;
		tiltDeg = std::atan( tanTilt ) * kRigRadToDeg;
		const float invZ0 = invNear - ky * tyNear;
		focusDistanceM = 1.0f / std::max( invZ0, 1e-4f );
	}

	// Solves exact (focusDistanceM, tiltDeg, swingDeg) placing 3 non-collinear 3D camera-space points on the
	// PoSF!
	bool solveFull3DPlaneForThreePoints( simd_float3 p0, simd_float3 p1, simd_float3 p2 ) noexcept {
		// Solve 3x3 linear system: kx*x_i + ky*y_i + kz*z_i = 1
		const simd_float3x3 m = simd_matrix_from_rows( p0, p1, p2 );
		const float det = simd_determinant( m );
		if ( std::abs( det ) < 1e-7f ) {
			return false;
		}
		const simd_float3 k = simd_mul( simd_inverse( m ), simd_make_float3( 1.0f, 1.0f, 1.0f ) );
		if ( k.z <= 1e-5f || !std::isfinite( k.x ) || !std::isfinite( k.y ) || !std::isfinite( k.z ) ) {
			return false;
		}
		const float fM = std::max( focalLengthMm * 1e-3f, 1e-4f );
		swingDeg = std::atan( k.x * fM ) * kRigRadToDeg;
		tiltDeg = std::atan( k.y * fM ) * kRigRadToDeg;
		focusDistanceM = 1.0f / k.z;
		return true;
	}
};

// ============================================================================
// Follow-Focus Mark & Servo Puller (Optional Human 1st AC Hunting — Zero Hard Cap!)
// ============================================================================
struct FollowFocusMark {
	uint32_t markId = 0u;
	float distanceM = 3.0f;
	float cueTimeSec = 0.0f;
	float rampDurationSec = 0.75f;
};

class FollowFocusServo {
public:
	explicit FollowFocusServo( uint32_t maxMarks = 64u ) : maxMarks_( std::max( maxMarks, 1u ) ) {
		marks_.reserve( maxMarks_ );
	}

	void setMaxMarks( uint32_t maxMarks ) {
		maxMarks_ = std::max( maxMarks, 1u );
		marks_.reserve( maxMarks_ );
	}

	[[nodiscard]] uint32_t maxMarks() const noexcept { return maxMarks_; }

	[[nodiscard]] engine::core::ConfigResult<uint32_t> addMark( FollowFocusMark mark ) {
		if ( marks_.size() >= size_t( maxMarks_ ) ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation, "", "max_follow_focus_marks", 0u, 0u,
				"follow focus mark count exceeds configured max_follow_focus_marks=" +
					std::to_string( maxMarks_ ) } );
		}
		mark.distanceM = std::clamp( mark.distanceM, 0.1f, 10000.0f );
		mark.rampDurationSec = std::max( mark.rampDurationSec, 0.01f );
		marks_.push_back( mark );
		std::sort( marks_.begin(), marks_.end(), []( const FollowFocusMark& a, const FollowFocusMark& b ) {
			return a.cueTimeSec < b.cueTimeSec;
		} );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( marks_.size() - 1u ) );
	}

	void clearMarks() noexcept { marks_.clear(); }
	[[nodiscard]] size_t markCount() const noexcept { return marks_.size(); }

	void configureMotor( float maxSpeedDioptersPerSec, float naturalOmega, float dampingRatio,
						 float humanHuntingAmpDiopters, float humanHuntingHz ) noexcept {
		maxSpeedDioptersPerSec_ = std::max( maxSpeedDioptersPerSec, 0.1f );
		naturalOmega_ = std::max( naturalOmega, 0.5f );
		dampingRatio_ = std::clamp( dampingRatio, 0.35f, 2.0f );
		humanHuntingAmp_ = std::clamp( humanHuntingAmpDiopters, 0.0f, 0.35f );
		humanHuntingHz_ = std::clamp( humanHuntingHz, 0.5f, 12.0f );
	}

	void resetFocusDistanceM( float distM ) noexcept {
		currentDiopters_ = 1.0f / std::max( distM, 0.1f );
		diopterVel_ = 0.0f;
		elapsedSec_ = 0.0f;
	}

	// Deterministic 0-allocation step advancing focus servo across scheduled marks
	float step( float dtSec ) noexcept {
		if ( dtSec <= 0.0f ) {
			return currentFocusDistanceM();
		}
		elapsedSec_ += dtSec;
		const float targetDiopters = sampleTargetDioptersAtTime( elapsedSec_ );

		// Second-order motor dynamics with velocity clamp (diopter-linear like cinema FIZ gears!)
		const float err = targetDiopters - currentDiopters_;
		const float accel =
			naturalOmega_ * naturalOmega_ * err - 2.0f * dampingRatio_ * naturalOmega_ * diopterVel_;
		diopterVel_ =
			std::clamp( diopterVel_ + accel * dtSec, -maxSpeedDioptersPerSec_, maxSpeedDioptersPerSec_ );
		currentDiopters_ = std::clamp( currentDiopters_ + diopterVel_ * dtSec, 1e-4f, 10.0f );

		// Optional realistic human 1st AC focus-puller hunting (decays gently as pull settles!)
		float measuredDiopters = currentDiopters_;
		if ( humanHuntingAmp_ > 1e-5f ) {
			const float activity =
				std::clamp( std::abs( err ) * 6.0f + std::abs( diopterVel_ ) * 0.6f, 0.0f, 1.0f );
			const float huntPhase = 2.0f * kRigPi * humanHuntingHz_ * elapsedSec_;
			measuredDiopters = std::clamp( measuredDiopters + humanHuntingAmp_ * ( 0.25f + 0.75f * activity ) *
																  std::sin( huntPhase ),
										   1e-4f, 10.0f );
		}
		return 1.0f / measuredDiopters;
	}

	[[nodiscard]] float currentFocusDistanceM() const noexcept {
		return 1.0f / std::max( currentDiopters_, 1e-4f );
	}

private:
	[[nodiscard]] float sampleTargetDioptersAtTime( float tSec ) const noexcept {
		if ( marks_.empty() ) {
			return currentDiopters_;
		}
		if ( tSec <= marks_.front().cueTimeSec ) {
			return 1.0f / marks_.front().distanceM;
		}
		for ( size_t i = 0u; i < marks_.size(); ++i ) {
			const FollowFocusMark& m = marks_[i];
			if ( tSec < m.cueTimeSec ) {
				const FollowFocusMark& prev = marks_[i - 1u];
				const float endT = prev.cueTimeSec + prev.rampDurationSec;
				if ( tSec >= endT ) {
					return 1.0f / prev.distanceM;
				}
				const float startD =
					( i >= 2u ) ? ( 1.0f / marks_[i - 2u].distanceM ) : ( 1.0f / prev.distanceM );
				const float u = std::clamp( ( tSec - prev.cueTimeSec ) / prev.rampDurationSec, 0.0f, 1.0f );
				const float s = u * u * u * ( u * ( u * 6.0f - 15.0f ) + 10.0f ); // C2 quintic
				return startD + ( ( 1.0f / prev.distanceM ) - startD ) * s;
			}
		}
		const FollowFocusMark& last = marks_.back();
		if ( marks_.size() >= 2u ) {
			const float prevD = 1.0f / marks_[marks_.size() - 2u].distanceM;
			const float u = std::clamp( ( tSec - last.cueTimeSec ) / last.rampDurationSec, 0.0f, 1.0f );
			const float s = u * u * u * ( u * ( u * 6.0f - 15.0f ) + 10.0f );
			return prevD + ( ( 1.0f / last.distanceM ) - prevD ) * s;
		}
		return 1.0f / last.distanceM;
	}

	uint32_t maxMarks_ = 64u;
	std::vector<FollowFocusMark> marks_{};
	float currentDiopters_ = 1.0f / 3.5f;
	float diopterVel_ = 0.0f;
	float elapsedSec_ = 0.0f;
	float maxSpeedDioptersPerSec_ = 5.0f;
	float naturalOmega_ = 14.0f;
	float dampingRatio_ = 0.95f;
	float humanHuntingAmp_ = 0.0f;
	float humanHuntingHz_ = 3.2f;
};

// ============================================================================
// Camera Pose & Bolt Motion-Control Robot Keyframe (Bit-Exact Multi-Pass VFX!)
// ============================================================================
struct CinemaCameraPose {
	simd_double3 positionM = simd_make_double3( 0.0, 0.0, 1.65 );
	simd_double3 eulerRad = simd_make_double3( 0.0, 0.0, 0.0 ); // (pitch, yaw, roll)
	double focalLengthMm = 50.0;
	double focusDistanceM = 3.5;
	double apertureFStop = 2.8;

	[[nodiscard]] simd_float3 positionCm() const noexcept {
		return simd_make_float3( float( positionM.x * 100.0 ), float( positionM.y * 100.0 ),
								 float( positionM.z * 100.0 ) );
	}
};

struct MotionControlKeyframe {
	double timeSec = 0.0;
	CinemaCameraPose pose{};
};

// ============================================================================
// Physical Mass-Inertia Camera Mount Controller (All 6 Cinema Mounts — 0 Allocs!)
// ============================================================================
struct CameraMountDynamicsParams {
	// Steadicam Gimbal (pendulum roll/pitch inertia + iso-elastic stride arm)
	float steadicamSledMassKg = 14.5f;
	float steadicamPendulumArmM = 0.34f;
	float steadicamRollInertiaKgM2 = 1.65f;
	float steadicamRollDamping = 3.8f;
	float steadicamArmStiffness = 28.0f;
	float steadicamArmDamping = 11.5f;
	float steadicamPosOmega = 5.2f;
	float steadicamPosDamping = 0.96f;

	// Technocrane Jib (pivot arc kinematics + boom resonance damping)
	float craneBoomMinLengthM = 1.8f;
	float craneBoomMaxLengthM = 9.5f;
	float cranePivotOmega = 4.2f;
	float cranePivotDamping = 0.92f;
	float craneBoomFlexHz = 2.8f;

	// Dolly Track (rail inertia + subtle wheel/joint micro-chatter)
	float dollyMassKg = 145.0f;
	float dollyDragCoeff = 220.0f;
	float dollyJointSpacingM = 2.4f;
	float dollyChatterAmplitudeM = 0.00045f;

	// Heavy 18kg Cinema Shoulder Rig (breathing sway + high rotational inertia)
	float shoulderMassKg = 18.0f;
	float shoulderBreathFreqHz = 0.22f;
	float shoulderBreathPitchRad = 0.0045f;
	float shoulderBreathVertM = 0.008f;
	float shoulderOmega = 6.5f;
	float shoulderDamping = 0.85f;

	// Pursuit Arm (high-speed gyro-stabilized chase arm)
	float pursuitHorizonStiffness = 45.0f;
	float pursuitHorizonDamping = 12.0f;
	float pursuitAccelLagSec = 0.14f;
};

struct CameraMountTargetInput {
	simd_double3 targetPositionM = simd_make_double3( 0.0, 0.0, 1.65 );
	simd_double3 targetEulerRad = simd_make_double3( 0.0, 0.0, 0.0 ); // (pitch, yaw, roll)
	simd_double3 externalAccelMps2 = simd_make_double3( 0.0, 0.0, 0.0 );
	double craneAzimuthRad = 0.0;
	double craneElevationRad = 0.25;
	double craneBoomLengthM = 4.5;
	double dollyRailTargetDistM = 0.0;
	double focalLengthMm = 50.0;
	double focusDistanceM = 3.5;
	double apertureFStop = 2.8;
};

// ============================================================================
// Strict Mirrored Config Schema:
//   Engine/Config/Camera/CinemaFrontier/cinema_rig_and_motion_control_config.json
// ============================================================================
struct CinemaRigAndMotionControlConfig {
	uint32_t schemaVersion = 1u;

	// Zero arbitrary hard caps: configurable upward limits
	uint32_t maxFollowFocusMarks = 64u;
	uint32_t maxMotionKeyframes = 512u;
	uint32_t maxDollyTrackPoints = 256u;

	CameraMountType defaultMount = CameraMountType::SteadicamGimbal;
	AspectMatteId defaultAspectMatte = AspectMatteId::Scope_2_39;
	DpAssistOverlayMode defaultDpOverlay = DpAssistOverlayMode::kDpOverlayOff;

	CameraMountDynamicsParams dynamics{};
	ScheimpflugFocusPlane defaultScheimpflug{};

	float followFocusMaxSpeedDiopters = 5.0f;
	float followFocusOmega = 14.0f;
	float followFocusDamping = 0.95f;
	float humanFocusHuntingAmpDiopters = 0.0f;
	float humanFocusHuntingHz = 3.2f;

	[[nodiscard]] static CameraMountType parseMountType( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "steadicam_gimbal" )
			return CameraMountType::SteadicamGimbal;
		if ( s == "technocrane_jib" )
			return CameraMountType::TechnocraneJib;
		if ( s == "dolly_track" )
			return CameraMountType::DollyTrack;
		if ( s == "heavy_shoulder_18kg" )
			return CameraMountType::HeavyShoulderRig_18kg;
		if ( s == "pursuit_arm" )
			return CameraMountType::PursuitArm;
		if ( s == "bolt_motion_control" )
			return CameraMountType::BoltMotionControlRobot;
		ok = false;
		return CameraMountType::SteadicamGimbal;
	}

	[[nodiscard]] static AspectMatteId parseAspectMatte( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "none_full_gate" )
			return AspectMatteId::None_FullGate;
		if ( s == "imax_gt_1_43" )
			return AspectMatteId::ImaxGT_1_43;
		if ( s == "imax_digital_1_90" )
			return AspectMatteId::ImaxDigital_1_90;
		if ( s == "scope_2_39" )
			return AspectMatteId::Scope_2_39;
		if ( s == "flat_1_85" )
			return AspectMatteId::Flat_1_85;
		if ( s == "hasselblad_4_3" )
			return AspectMatteId::Hasselblad_4_3;
		ok = false;
		return AspectMatteId::Scope_2_39;
	}

	[[nodiscard]] static DpAssistOverlayMode parseDpOverlay( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "off" )
			return DpAssistOverlayMode::kDpOverlayOff;
		if ( s == "false_color_ire" )
			return DpAssistOverlayMode::kDpOverlayFalseColorIre;
		if ( s == "zebra_70" )
			return DpAssistOverlayMode::kDpOverlayZebra70;
		if ( s == "zebra_95" )
			return DpAssistOverlayMode::kDpOverlayZebra95;
		if ( s == "focus_peaking" )
			return DpAssistOverlayMode::kDpOverlayFocusPeaking;
		ok = false;
		return DpAssistOverlayMode::kDpOverlayOff;
	}

	[[nodiscard]] static engine::core::ConfigResult<CinemaRigAndMotionControlConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		CinemaRigAndMotionControlConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );

		r.requireObject( "limits", [&]( engine::core::ConfigReader& lim ) {
			cfg.maxFollowFocusMarks = lim.requireUint( "max_follow_focus_marks", 1u, 65536u );
			cfg.maxMotionKeyframes = lim.requireUint( "max_motion_keyframes", 2u, 262144u );
			cfg.maxDollyTrackPoints = lim.requireUint( "max_dolly_track_points", 2u, 65536u );
		} );

		r.requireObject( "mount", [&]( engine::core::ConfigReader& m ) {
			const std::string mStr = m.requireString( "default_mount", false );
			bool mOk = false;
			cfg.defaultMount = parseMountType( mStr, mOk );
			if ( !mOk && m.ok() ) {
				m.fail( engine::core::ConfigErrorCode::RangeViolation, "default_mount",
						"unknown default_mount '" + mStr + "'" );
			}
			cfg.dynamics.steadicamSledMassKg = m.requireFloat( "steadicam_sled_mass_kg", 2.0f, 60.0f );
			cfg.dynamics.steadicamPendulumArmM = m.requireFloat( "steadicam_pendulum_arm_m", 0.05f, 1.5f );
			cfg.dynamics.steadicamRollInertiaKgM2 =
				m.requireFloat( "steadicam_roll_inertia_kg_m2", 0.1f, 20.0f );
			cfg.dynamics.steadicamRollDamping = m.requireFloat( "steadicam_roll_damping", 0.2f, 40.0f );
			cfg.dynamics.steadicamPosOmega = m.requireFloat( "steadicam_pos_omega", 0.5f, 40.0f );
			cfg.dynamics.steadicamPosDamping = m.requireFloat( "steadicam_pos_damping", 0.3f, 2.0f );
			cfg.dynamics.craneBoomMinLengthM = m.requireFloat( "crane_boom_min_length_m", 0.5f, 10.0f );
			cfg.dynamics.craneBoomMaxLengthM = m.requireFloat( "crane_boom_max_length_m", 1.0f, 40.0f );
			cfg.dynamics.dollyMassKg = m.requireFloat( "dolly_mass_kg", 20.0f, 1000.0f );
			cfg.dynamics.dollyJointSpacingM = m.requireFloat( "dolly_joint_spacing_m", 0.5f, 10.0f );
			cfg.dynamics.dollyChatterAmplitudeM = m.requireFloat( "dolly_chatter_amplitude_m", 0.0f, 0.02f );
			cfg.dynamics.shoulderMassKg = m.requireFloat( "shoulder_mass_kg", 2.0f, 40.0f );
			cfg.dynamics.shoulderBreathFreqHz = m.requireFloat( "shoulder_breath_freq_hz", 0.05f, 1.0f );
		} );

		r.requireObject( "scheimpflug", [&]( engine::core::ConfigReader& s ) {
			cfg.defaultScheimpflug.focusDistanceM = s.requireFloat( "focus_distance_m", 0.1f, 10000.0f );
			cfg.defaultScheimpflug.focalLengthMm = s.requireFloat( "focal_length_mm", 8.0f, 600.0f );
			cfg.defaultScheimpflug.apertureFStop = s.requireFloat( "aperture_fstop", 0.7f, 64.0f );
			cfg.defaultScheimpflug.sensorWidthMm = s.requireFloat( "sensor_width_mm", 4.0f, 100.0f );
			cfg.defaultScheimpflug.sensorHeightMm = s.requireFloat( "sensor_height_mm", 3.0f, 80.0f );
			cfg.defaultScheimpflug.tiltDeg = s.requireFloat( "tilt_deg", -25.0f, 25.0f );
			cfg.defaultScheimpflug.swingDeg = s.requireFloat( "swing_deg", -25.0f, 25.0f );
		} );

		r.requireObject( "follow_focus", [&]( engine::core::ConfigReader& ff ) {
			cfg.followFocusMaxSpeedDiopters = ff.requireFloat( "max_speed_diopters_per_sec", 0.1f, 30.0f );
			cfg.followFocusOmega = ff.requireFloat( "natural_omega", 0.5f, 100.0f );
			cfg.followFocusDamping = ff.requireFloat( "damping_ratio", 0.35f, 2.0f );
			cfg.humanFocusHuntingAmpDiopters = ff.requireFloat( "human_hunting_amp_diopters", 0.0f, 0.35f );
			cfg.humanFocusHuntingHz = ff.requireFloat( "human_hunting_hz", 0.5f, 12.0f );
		} );

		r.requireObject( "framing_and_assist", [&]( engine::core::ConfigReader& fa ) {
			const std::string aStr = fa.requireString( "default_aspect_matte", false );
			bool aOk = false;
			cfg.defaultAspectMatte = parseAspectMatte( aStr, aOk );
			if ( !aOk && fa.ok() ) {
				fa.fail( engine::core::ConfigErrorCode::RangeViolation, "default_aspect_matte",
						 "unknown default_aspect_matte '" + aStr + "'" );
			}
			const std::string oStr = fa.requireString( "default_dp_overlay", false );
			bool oOk = false;
			cfg.defaultDpOverlay = parseDpOverlay( oStr, oOk );
			if ( !oOk && fa.ok() ) {
				fa.fail( engine::core::ConfigErrorCode::RangeViolation, "default_dp_overlay",
						 "unknown default_dp_overlay '" + oStr + "'" );
			}
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CinemaRigAndMotionControlConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CinemaRigAndMotionControlConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CinemaRigAndMotionControlConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CinemaRigAndMotionControlConfig>(
			"Camera/CinemaFrontier/CinemaRigAndMotionControl" );
	}
};

// ============================================================================
// Exact Analytical 2nd-Order Damped Harmonic Oscillator Integrator (double)
//   x'' + 2 * zeta * wn * x' + wn^2 * (x - target) = 0
// Step-size invariant across arbitrary dt (60 / 120 / 240 Hz), zero overshoot
// drift, unconditionally stable for underdamped, critically damped, and
// overdamped regimes.
// ============================================================================
inline void stepAnalyticalDampedSpring( double& x, double& v, double target, double wn, double zeta,
										double dt ) noexcept {
	if ( dt <= 0.0 || wn <= 0.0 ) {
		return;
	}
	const double z = std::max( zeta, 0.0 );
	const double d0 = x - target;
	const double v0 = v;
	double d1 = d0;
	double v1 = v0;

	if ( std::abs( z - 1.0 ) < 1e-4 ) {
		const double e = std::exp( -wn * dt );
		const double c2 = v0 + wn * d0;
		d1 = ( d0 + c2 * dt ) * e;
		v1 = ( v0 - wn * c2 * dt ) * e;
	} else if ( z < 1.0 ) {
		const double alpha = z * wn;
		const double wd = wn * std::sqrt( 1.0 - z * z );
		const double e = std::exp( -alpha * dt );
		const double cs = std::cos( wd * dt );
		const double sn = std::sin( wd * dt );
		const double b = ( v0 + alpha * d0 ) / wd;
		d1 = e * ( d0 * cs + b * sn );
		v1 = e * ( v0 * cs - ( ( alpha * v0 + wn * wn * d0 ) / wd ) * sn );
	} else {
		const double disc = std::sqrt( z * z - 1.0 );
		const double gamma = wn * disc;
		const double r2 = -wn * ( z + disc );
		const double r1 = ( wn * wn ) / r2;
		const double c1 = ( v0 - r2 * d0 ) / ( 2.0 * gamma );
		const double c2 = d0 - c1;
		const double e1 = std::exp( r1 * dt );
		const double e2 = std::exp( r2 * dt );
		d1 = c1 * e1 + c2 * e2;
		v1 = c1 * r1 * e1 + c2 * r2 * e2;
	}

	x = target + d1;
	v = v1;
}

inline void stepAnalyticalDampedSpring3( simd_double3& x, simd_double3& v, simd_double3 target, double wn,
										 double zeta, double dt ) noexcept {
	double px = x.x, py = x.y, pz = x.z;
	double vx = v.x, vy = v.y, vz = v.z;
	stepAnalyticalDampedSpring( px, vx, target.x, wn, zeta, dt );
	stepAnalyticalDampedSpring( py, vy, target.y, wn, zeta, dt );
	stepAnalyticalDampedSpring( pz, vz, target.z, wn, zeta, dt );
	x = simd_make_double3( px, py, pz );
	v = simd_make_double3( vx, vy, vz );
}

// 4th-order Runge-Kutta integrator for nonlinear Steadicam pendulum axes:
//   I * theta'' = kAng * (target - theta) - c * theta' - gravTorque * sin(theta) + extTorque
inline void stepPendulumAxisRk4( double& theta, double& omega, double target, double kAng, double c,
								 double gravTorque, double extTorque, double inertia, double dt ) noexcept {
	if ( dt <= 0.0 ) {
		return;
	}
	const double invI = 1.0 / std::max( inertia, 0.1 );
	auto accel = [&]( double th, double w ) noexcept -> double {
		return ( kAng * ( target - th ) - c * w - gravTorque * std::sin( th ) + extTorque ) * invI;
	};
	const double k1x = omega;
	const double k1v = accel( theta, omega );
	const double k2x = omega + 0.5 * dt * k1v;
	const double k2v = accel( theta + 0.5 * dt * k1x, k2x );
	const double k3x = omega + 0.5 * dt * k2v;
	const double k3v = accel( theta + 0.5 * dt * k2x, k3x );
	const double k4x = omega + dt * k3v;
	const double k4v = accel( theta + dt * k3x, k4x );
	theta += ( dt / 6.0 ) * ( k1x + 2.0 * k2x + 2.0 * k3x + k4x );
	omega += ( dt / 6.0 ) * ( k1v + 2.0 * k2v + 2.0 * k3v + k4v );
}

// ============================================================================
// CinemaRigController: Unified Real-Time Mount Physics, Bolt Multi-Pass Robot,
// Scheimpflug 3D Focus Plane, Follow-Focus Servo & DP Framing/Assist (0 Allocs!)
// ============================================================================
class CinemaRigController {
public:
	CinemaRigController() = default;

	explicit CinemaRigController( const CinemaRigAndMotionControlConfig& cfg ) { applyConfig( cfg ); }

	void applyConfig( const CinemaRigAndMotionControlConfig& cfg ) {
		mountType_ = cfg.defaultMount;
		dynamics_ = cfg.dynamics;
		scheimpflug_ = cfg.defaultScheimpflug;
		aspectMatte_ = cfg.defaultAspectMatte;
		dpOverlay_ = cfg.defaultDpOverlay;
		maxMotionKeyframes_ = std::max( cfg.maxMotionKeyframes, 2u );
		boltKeyframes_.reserve( maxMotionKeyframes_ );
		followFocus_.setMaxMarks( cfg.maxFollowFocusMarks );
		followFocus_.configureMotor( cfg.followFocusMaxSpeedDiopters, cfg.followFocusOmega,
									 cfg.followFocusDamping, cfg.humanFocusHuntingAmpDiopters,
									 cfg.humanFocusHuntingHz );
		followFocus_.resetFocusDistanceM( cfg.defaultScheimpflug.focusDistanceM );
	}

	void setMountType( CameraMountType type ) noexcept { mountType_ = type; }
	[[nodiscard]] CameraMountType mountType() const noexcept { return mountType_; }

	void setCranePivotWorldM( simd_double3 pivotM ) noexcept { cranePivotM_ = pivotM; }

	void setDollyTrackEndpointsM( simd_double3 startM, simd_double3 endM ) noexcept {
		dollyStartM_ = startM;
		dollyEndM_ = endM;
	}

	void setMaxMotionKeyframes( uint32_t maxKeys ) {
		maxMotionKeyframes_ = std::max( maxKeys, 2u );
		boltKeyframes_.reserve( maxMotionKeyframes_ );
	}

	[[nodiscard]] uint32_t maxMotionKeyframes() const noexcept { return maxMotionKeyframes_; }

	[[nodiscard]] engine::core::ConfigResult<uint32_t> addBoltKeyframe( MotionControlKeyframe kf ) {
		if ( boltKeyframes_.size() >= size_t( maxMotionKeyframes_ ) ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation, "", "max_motion_keyframes", 0u, 0u,
				"motion control keyframe count exceeds configured max_motion_keyframes=" +
					std::to_string( maxMotionKeyframes_ ) } );
		}
		boltKeyframes_.push_back( kf );
		std::sort( boltKeyframes_.begin(), boltKeyframes_.end(),
				   []( const MotionControlKeyframe& a, const MotionControlKeyframe& b ) {
					   return a.timeSec < b.timeSec;
				   } );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( boltKeyframes_.size() - 1u ) );
	}

	void clearBoltKeyframes() noexcept { boltKeyframes_.clear(); }
	[[nodiscard]] size_t boltKeyframeCount() const noexcept { return boltKeyframes_.size(); }

	void resetState( const CinemaCameraPose& pose ) noexcept {
		pose_ = pose;
		posVelMps_ = simd_make_double3( 0.0, 0.0, 0.0 );
		eulerVelRadps_ = simd_make_double3( 0.0, 0.0, 0.0 );
		craneAz_ = 0.0;
		craneEl_ = 0.25;
		craneLen_ = 4.5;
		craneAzVel_ = 0.0;
		craneElVel_ = 0.0;
		craneLenVel_ = 0.0;
		dollyDistM_ = 0.0;
		dollyVelMps_ = 0.0;
		simTimeSec_ = 0.0;
	}

	// Bit-exact deterministic Bolt Motion-Control Robot evaluation at exact timestamp passTimeSec
	// (Guaranteed 0.000000 mm diff across arbitrary repeated VFX passes, 0 heap allocations!)
	[[nodiscard]] CinemaCameraPose evaluateBoltRobotExact( double passTimeSec ) const noexcept {
		if ( boltKeyframes_.empty() ) {
			return pose_;
		}
		if ( boltKeyframes_.size() == 1u || passTimeSec <= boltKeyframes_.front().timeSec ) {
			return boltKeyframes_.front().pose;
		}
		if ( passTimeSec >= boltKeyframes_.back().timeSec ) {
			return boltKeyframes_.back().pose;
		}

		// Binary search for segment [i0, i1]
		size_t lo = 0u;
		size_t hi = boltKeyframes_.size() - 1u;
		while ( lo + 1u < hi ) {
			const size_t mid = lo + ( hi - lo ) / 2u;
			if ( boltKeyframes_[mid].timeSec <= passTimeSec ) {
				lo = mid;
			} else {
				hi = mid;
			}
		}

		const MotionControlKeyframe& k0 = boltKeyframes_[lo];
		const MotionControlKeyframe& k1 = boltKeyframes_[hi];
		const double dt = std::max( k1.timeSec - k0.timeSec, 1e-12 );
		const double u = std::clamp( ( passTimeSec - k0.timeSec ) / dt, 0.0, 1.0 );
		// Exact C2 quintic minimum-jerk interpolation (zero acceleration discontinuities on high-speed Bolt
		// arms!)
		const double u2 = u * u;
		const double u3 = u2 * u;
		const double s = u3 * ( u * ( u * 6.0 - 15.0 ) + 10.0 );

		CinemaCameraPose out{};
		out.positionM = k0.pose.positionM + ( k1.pose.positionM - k0.pose.positionM ) * s;
		out.eulerRad = k0.pose.eulerRad + ( k1.pose.eulerRad - k0.pose.eulerRad ) * s;
		out.focalLengthMm = k0.pose.focalLengthMm + ( k1.pose.focalLengthMm - k0.pose.focalLengthMm ) * s;
		out.focusDistanceM = k0.pose.focusDistanceM + ( k1.pose.focusDistanceM - k0.pose.focusDistanceM ) * s;
		out.apertureFStop = k0.pose.apertureFStop + ( k1.pose.apertureFStop - k0.pose.apertureFStop ) * s;
		return out;
	}

	// Zero-allocation real-time physical mount step (returns updated camera pose!)
	const CinemaCameraPose& stepMount( const CameraMountTargetInput& input, double dtSec,
									   double boltPassTimeSec = -1.0 ) noexcept {
		const double dt = std::clamp( dtSec, 0.0, 0.05 );
		simTimeSec_ += dt;

		switch ( mountType_ ) {
			case CameraMountType::SteadicamGimbal: {
				// 1. Iso-elastic arm 2nd-order translational damping (exact analytical integrator:
				//    step-size invariant across 60 / 120 / 240 Hz, smoothly isolates stride jitter!)
				const double wn = double( dynamics_.steadicamPosOmega );
				const double zeta = double( dynamics_.steadicamPosDamping );
				stepAnalyticalDampedSpring3( pose_.positionM, posVelMps_, input.targetPositionM, wn, zeta, dt );

				// 2. Physical pendulum roll/pitch inertia: I * theta'' + c * theta' + m*g*L*sin(theta) = tau_op
				const double I = std::max( double( dynamics_.steadicamRollInertiaKgM2 ), 0.1 );
				const double c = double( dynamics_.steadicamRollDamping );
				const double mgl = double( dynamics_.steadicamSledMassKg ) * double( kRigGravityMps2 ) *
								   double( dynamics_.steadicamPendulumArmM );
				const double kAng = wn * wn * I;

				// Pitch & Roll driven by pendulum restoring gravity + gentle gimbal operator torque (RK4)
				double pitch = pose_.eulerRad.x;
				double pitchVel = eulerVelRadps_.x;
				stepPendulumAxisRk4( pitch, pitchVel, input.targetEulerRad.x, kAng, c, 0.25 * mgl, 0.0, I, dt );

				// Yaw: exact analytical damped spring
				double yaw = pose_.eulerRad.y;
				double yawVel = eulerVelRadps_.y;
				const double yawZeta = ( wn > 1e-6 ) ? ( c / ( 2.0 * I * wn ) ) : 1.0;
				stepAnalyticalDampedSpring( yaw, yawVel, input.targetEulerRad.y, wn, yawZeta, dt );

				double roll = pose_.eulerRad.z;
				double rollVel = eulerVelRadps_.z;
				const double extRollTorque = double( dynamics_.steadicamSledMassKg ) *
											 double( dynamics_.steadicamPendulumArmM ) *
											 input.externalAccelMps2.x * 0.12;
				stepPendulumAxisRk4( roll, rollVel, input.targetEulerRad.z, 0.35 * kAng, c, mgl, extRollTorque, I,
									 dt );

				pose_.eulerRad = simd_make_double3( pitch, yaw, roll );
				eulerVelRadps_ = simd_make_double3( pitchVel, yawVel, rollVel );
				break;
			}

			case CameraMountType::TechnocraneJib: {
				const double wn = double( dynamics_.cranePivotOmega );
				const double zeta = double( dynamics_.cranePivotDamping );
				const double minLen = double( dynamics_.craneBoomMinLengthM );
				const double maxLen = double( dynamics_.craneBoomMaxLengthM );
				const double targetLen = std::clamp( input.craneBoomLengthM, minLen, maxLen );
				stepAnalyticalDampedSpring( craneAz_, craneAzVel_, input.craneAzimuthRad, wn, zeta, dt );
				stepAnalyticalDampedSpring( craneEl_, craneElVel_, input.craneElevationRad, wn, zeta, dt );
				stepAnalyticalDampedSpring( craneLen_, craneLenVel_, targetLen, wn, zeta, dt );
				if ( craneLen_ < minLen ) {
					craneLen_ = minLen;
					if ( craneLenVel_ < 0.0 ) {
						craneLenVel_ = 0.0;
					}
				} else if ( craneLen_ > maxLen ) {
					craneLen_ = maxLen;
					if ( craneLenVel_ > 0.0 ) {
						craneLenVel_ = 0.0;
					}
				}

				// Exact spherical pivot arc kinematics (right-handed Z-up)
				const double cEl = std::cos( craneEl_ );
				const double tipFlex =
					0.004 * craneElVel_ *
					std::sin( 2.0 * double( kRigPi ) * double( dynamics_.craneBoomFlexHz ) * simTimeSec_ );
				pose_.positionM =
					cranePivotM_ + simd_make_double3( craneLen_ * cEl * std::cos( craneAz_ ),
													  craneLen_ * cEl * std::sin( craneAz_ ),
													  craneLen_ * std::sin( craneEl_ ) + tipFlex );
				// Stabilized Libra remote head tracks target smoothly (exact analytical integrator)
				stepAnalyticalDampedSpring3( pose_.eulerRad, eulerVelRadps_, input.targetEulerRad, wn * 1.8, 0.95,
											 dt );
				break;
			}

			case CameraMountType::DollyTrack: {
				const simd_double3 railDelta = dollyEndM_ - dollyStartM_;
				const double railLen = std::max( simd_length( railDelta ), 1e-4 );
				const simd_double3 railDir = railDelta / railLen;
				const double mass = std::max( double( dynamics_.dollyMassKg ), 10.0 );
				const double targetS = std::clamp( input.dollyRailTargetDistM, 0.0, railLen );
				const double kRail = 8.0 * mass;
				const double force =
					kRail * ( targetS - dollyDistM_ ) - double( dynamics_.dollyDragCoeff ) * dollyVelMps_;
				dollyVelMps_ += ( force / mass ) * dt;
				dollyDistM_ = std::clamp( dollyDistM_ + dollyVelMps_ * dt, 0.0, railLen );

				// Subtle rail-joint micro-chatter scaled by rolling speed
				const double jointPhase =
					2.0 * double( kRigPi ) *
					( dollyDistM_ / std::max( double( dynamics_.dollyJointSpacingM ), 0.25 ) );
				const double chatter = double( dynamics_.dollyChatterAmplitudeM ) *
									   std::min( std::abs( dollyVelMps_ ), 3.0 ) *
									   std::pow( std::abs( std::sin( jointPhase ) ), 6.0 );
				pose_.positionM = dollyStartM_ + railDir * dollyDistM_ + simd_make_double3( 0.0, 0.0, chatter );
				const simd_double3 angErr = input.targetEulerRad - pose_.eulerRad;
				eulerVelRadps_ += ( 42.0 * angErr - 12.0 * eulerVelRadps_ ) * dt;
				pose_.eulerRad += eulerVelRadps_ * dt;
				break;
			}

			case CameraMountType::HeavyShoulderRig_18kg: {
				// Heavy 18kg rig mass inertia + physiological dual-harmonic breathing sway
				const double wn = double( dynamics_.shoulderOmega ) *
								  std::sqrt( 18.0 / std::max( double( dynamics_.shoulderMassKg ), 2.0 ) );
				const double zeta = double( dynamics_.shoulderDamping );
				const double breathPhase =
					2.0 * double( kRigPi ) * double( dynamics_.shoulderBreathFreqHz ) * simTimeSec_;
				const double breathZ = double( dynamics_.shoulderBreathVertM ) *
									   ( std::sin( breathPhase ) + 0.25 * std::sin( 2.0 * breathPhase ) );
				const double breathPitch = double( dynamics_.shoulderBreathPitchRad ) * std::sin( breathPhase );
				const double breathRoll =
					0.55 * double( dynamics_.shoulderBreathPitchRad ) * std::cos( breathPhase * 0.7 );

				const simd_double3 goalPos = input.targetPositionM + simd_make_double3( 0.0, 0.0, breathZ );
				const simd_double3 goalAng =
					input.targetEulerRad + simd_make_double3( breathPitch, 0.0, breathRoll );
				posVelMps_ += ( wn * wn * ( goalPos - pose_.positionM ) - 2.0 * zeta * wn * posVelMps_ ) * dt;
				pose_.positionM += posVelMps_ * dt;
				eulerVelRadps_ +=
					( wn * wn * ( goalAng - pose_.eulerRad ) - 2.0 * zeta * wn * eulerVelRadps_ ) * dt;
				pose_.eulerRad += eulerVelRadps_ * dt;
				break;
			}

			case CameraMountType::PursuitArm: {
				// High-speed gyro-stabilized vehicle chase arm with acceleration lag & horizon lock
				const double invLag = 1.0 / std::max( double( dynamics_.pursuitAccelLagSec ), 0.02 );
				const simd_double3 lagTarget = input.targetPositionM - input.externalAccelMps2 * ( 0.015 );
				posVelMps_ += ( ( invLag * invLag ) * ( lagTarget - pose_.positionM ) -
								2.0 * 0.92 * invLag * posVelMps_ ) *
							  dt;
				pose_.positionM += posVelMps_ * dt;

				// Active gyro roll/pitch horizon stabilization
				const double kH = double( dynamics_.pursuitHorizonStiffness );
				const double cH = double( dynamics_.pursuitHorizonDamping );
				const simd_double3 angErr = input.targetEulerRad - pose_.eulerRad;
				eulerVelRadps_ += ( kH * angErr - cH * eulerVelRadps_ ) * dt;
				pose_.eulerRad += eulerVelRadps_ * dt;
				break;
			}

			case CameraMountType::BoltMotionControlRobot: {
				const double tEval = ( boltPassTimeSec >= 0.0 ) ? boltPassTimeSec : simTimeSec_;
				pose_ = evaluateBoltRobotExact( tEval );
				return pose_;
			}
		}

		pose_.focalLengthMm = input.focalLengthMm;
		pose_.apertureFStop = input.apertureFStop;
		pose_.focusDistanceM = ( followFocus_.markCount() > 0u ) ? double( followFocus_.step( float( dt ) ) )
																 : input.focusDistanceM;
		return pose_;
	}

	[[nodiscard]] const CinemaCameraPose& currentPose() const noexcept { return pose_; }
	[[nodiscard]] ScheimpflugFocusPlane& scheimpflug() noexcept { return scheimpflug_; }
	[[nodiscard]] const ScheimpflugFocusPlane& scheimpflug() const noexcept { return scheimpflug_; }
	[[nodiscard]] FollowFocusServo& followFocus() noexcept { return followFocus_; }
	[[nodiscard]] const FollowFocusServo& followFocus() const noexcept { return followFocus_; }
	[[nodiscard]] AspectMatteId aspectMatte() const noexcept { return aspectMatte_; }
	void setAspectMatte( AspectMatteId id ) noexcept { aspectMatte_ = id; }
	[[nodiscard]] DpAssistOverlayMode dpOverlay() const noexcept { return dpOverlay_; }
	void setDpOverlay( DpAssistOverlayMode mode ) noexcept { dpOverlay_ = mode; }

private:
	CameraMountType mountType_ = CameraMountType::SteadicamGimbal;
	CameraMountDynamicsParams dynamics_{};
	ScheimpflugFocusPlane scheimpflug_{};
	FollowFocusServo followFocus_{};
	AspectMatteId aspectMatte_ = AspectMatteId::Scope_2_39;
	DpAssistOverlayMode dpOverlay_ = DpAssistOverlayMode::kDpOverlayOff;

	CinemaCameraPose pose_{};
	simd_double3 posVelMps_ = simd_make_double3( 0.0, 0.0, 0.0 );
	simd_double3 eulerVelRadps_ = simd_make_double3( 0.0, 0.0, 0.0 );

	simd_double3 cranePivotM_ = simd_make_double3( 0.0, 0.0, 1.2 );
	double craneAz_ = 0.0;
	double craneEl_ = 0.25;
	double craneLen_ = 4.5;
	double craneAzVel_ = 0.0;
	double craneElVel_ = 0.0;
	double craneLenVel_ = 0.0;

	simd_double3 dollyStartM_ = simd_make_double3( 0.0, 0.0, 1.2 );
	simd_double3 dollyEndM_ = simd_make_double3( 20.0, 0.0, 1.2 );
	double dollyDistM_ = 0.0;
	double dollyVelMps_ = 0.0;

	double simTimeSec_ = 0.0;
	uint32_t maxMotionKeyframes_ = 512u;
	std::vector<MotionControlKeyframe> boltKeyframes_{};
};

} // namespace engine::camera::cinema_frontier
