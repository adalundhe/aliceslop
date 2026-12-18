#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Collision/GjkEpa.hpp"
#include "Engine/Physics/Rigid/Types.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>

namespace engine::physics::rigid {

struct JointsConfig {
	float defaultErp = 0.2f;
	float defaultCfm = 0.f;
	float defaultCompliance = 0.f;
	float defaultMotorStiffness = 180.f;
	float defaultMotorDamping = 24.f;
	float defaultMaxTorqueNm = 85.f;
	float defaultSwingLimitRad = 0.8f;
	float defaultTwistLimitRad = 0.5f;
	float ldltPivotEpsilon = 1e-12f;

	[[nodiscard]] static engine::core::ConfigResult<JointsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		JointsConfig out{};
		out.defaultErp = r.requireFloat( "default_erp", 0.f, 1.f );
		out.defaultCfm = r.requireFloat( "default_cfm", 0.f, 1.f );
		out.defaultCompliance = r.requireFloat( "default_compliance", 0.f, 1.f );
		out.defaultMotorStiffness = r.requireFloat( "default_motor_stiffness", 0.f, 1e7f );
		out.defaultMotorDamping = r.requireFloat( "default_motor_damping", 0.f, 1e6f );
		out.defaultMaxTorqueNm = r.requireFloat( "default_max_torque_nm", 0.f, 1e7f );
		out.defaultSwingLimitRad = r.requireFloat( "default_swing_limit_rad", 0.f, 3.14159265f );
		out.defaultTwistLimitRad = r.requireFloat( "default_twist_limit_rad", 0.f, 3.14159265f );
		out.ldltPivotEpsilon = r.requireFloat( "ldlt_pivot_epsilon", 1e-15f, 1e-4f );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<JointsConfig>( std::move( status ).error() );
		return engine::core::configOk<JointsConfig>( out );
	}
};

// ============================================================================
// Production-Grade Articulated Constraint & Motor Library
//
// - Exact 3x3 Block Cholesky / LDLT solver for 3-DOF point & orientation locks
// - Implicit soft-constraint PD spring-damper motors (unconditionally A-stable)
// - Full warm-starting, ERP/CFM/XPBD compliance, and breakable impulse thresholds
// - Joints:
//     * HingeJoint     (5-DOF lock + angular limits + PD motor)
//     * ConeTwistJoint (3-DOF ball + elliptical swing cone + twist + 3-axis spherical PD motor)
//     * SliderJoint    (5-DOF lock + linear limits + linear PD motor)
//     * SixDofJoint    (configurable Locked/Limited/Free/Motorized per linear & angular axis)
// ============================================================================

inline constexpr uint32_t kWorldBodySlot = std::numeric_limits<uint32_t>::max();

struct JointBodyState {
	V3 posCm{};
	V4 rot = identity;
	V3 velMps{};
	V3 angVelRadS{};
	float invMass = 0.f; // 0 = static/kinematic/world
	simd_float3x3 invInertiaWorld{};

	bool isDynamic() const noexcept { return invMass > 0.f; }
};

inline JointBodyState makeWorldBodyState() noexcept {
	JointBodyState w{};
	w.rot = identity;
	w.invMass = 0.f;
	return w;
}

// Square-root-free exact 3x3 symmetric positive-definite LDLT factorization (K = L D L^T).
// Far more stable than 3 sequential scalar PGS rows for coupled 3-DOF point & rotation locks.
struct Block3x3LDLT {
	float l10 = 0.f, l20 = 0.f, l21 = 0.f;
	float invD0 = 0.f, invD1 = 0.f, invD2 = 0.f;
	bool valid = false;

	void factorize( const simd_float3x3& K, float pivotEpsilon = 1e-12f ) noexcept {
		const float k00 = K.columns[0].x;
		const float k01 = K.columns[1].x;
		const float k02 = K.columns[2].x;
		const float k11 = K.columns[1].y;
		const float k12 = K.columns[2].y;
		const float k22 = K.columns[2].z;

		const float eps = std::max( 0.f, pivotEpsilon );
		const float d0 = k00;
		if ( d0 <= eps ) {
			valid = false;
			invD0 = invD1 = invD2 = 0.f;
			return;
		}
		invD0 = 1.f / d0;
		l10 = k01 * invD0;
		l20 = k02 * invD0;

		const float d1 = k11 - l10 * l10 * d0;
		if ( d1 <= eps ) {
			valid = false;
			invD1 = invD2 = 0.f;
			return;
		}
		invD1 = 1.f / d1;
		l21 = ( k12 - l20 * l10 * d0 ) * invD1;

		const float d2 = k22 - l20 * l20 * d0 - l21 * l21 * d1;
		if ( d2 <= eps ) {
			valid = false;
			invD2 = 0.f;
			return;
		}
		invD2 = 1.f / d2;
		valid = true;
	}

	V3 solve( V3 rhs ) const noexcept {
		if ( !valid )
			return {};
		// Forward substitution: L * y = rhs
		const float y0 = rhs.x;
		const float y1 = rhs.y - l10 * y0;
		const float y2 = rhs.z - l20 * y0 - l21 * y1;
		// Diagonal solve: D * z = y
		const float z0 = y0 * invD0;
		const float z1 = y1 * invD1;
		const float z2 = y2 * invD2;
		// Backward substitution: L^T * x = z
		const float x2 = z2;
		const float x1 = z1 - l21 * x2;
		const float x0 = z0 - l10 * x1 - l20 * x2;
		return V3{ x0, x1, x2 };
	}
};

namespace joint_math {

// Skew-symmetric cross matrix [r]_x such that [r]_x * v = r x v.
inline simd_float3x3 skew( V3 r ) noexcept {
	return simd_matrix( V3{ 0.f, r.z, -r.y }, V3{ -r.z, 0.f, r.x }, V3{ r.y, -r.x, 0.f } );
}

// Compute exact 3x3 point constraint effective inverse mass:
// K = (invMa + invMb)*I - [rA]_x * invIa * [rA]_x - [rB]_x * invIb * [rB]_x + cfm*I
inline simd_float3x3 pointEffectiveInvMass( const JointBodyState& a, const JointBodyState& b, V3 raM, V3 rbM,
											float cfm ) noexcept {
	const float mSum = a.invMass + b.invMass + cfm;
	simd_float3x3 K = collision::gjk_math::diag3x3( V3{ mSum, mSum, mSum } );
	if ( a.isDynamic() ) {
		const simd_float3x3 rA = skew( raM );
		const simd_float3x3 termA = simd_mul( simd_mul( rA, a.invInertiaWorld ), rA );
		for ( int c = 0; c < 3; ++c )
			K.columns[c] -= termA.columns[c];
	}
	if ( b.isDynamic() ) {
		const simd_float3x3 rB = skew( rbM );
		const simd_float3x3 termB = simd_mul( simd_mul( rB, b.invInertiaWorld ), rB );
		for ( int c = 0; c < 3; ++c )
			K.columns[c] -= termB.columns[c];
	}
	return K;
}

inline simd_float3x3 angularEffectiveInvMass( const JointBodyState& a, const JointBodyState& b,
											  float cfm ) noexcept {
	simd_float3x3 K = collision::gjk_math::diag3x3( V3{ cfm, cfm, cfm } );
	if ( a.isDynamic() ) {
		for ( int c = 0; c < 3; ++c )
			K.columns[c] += a.invInertiaWorld.columns[c];
	}
	if ( b.isDynamic() ) {
		for ( int c = 0; c < 3; ++c )
			K.columns[c] += b.invInertiaWorld.columns[c];
	}
	return K;
}

inline float angularScalarInvMass( const JointBodyState& a, const JointBodyState& b, V3 axis ) noexcept {
	float k = 0.f;
	if ( a.isDynamic() )
		k += simd_dot( axis, simd_mul( a.invInertiaWorld, axis ) );
	if ( b.isDynamic() )
		k += simd_dot( axis, simd_mul( b.invInertiaWorld, axis ) );
	return k;
}

inline float linearScalarInvMass( const JointBodyState& a, const JointBodyState& b, V3 raM, V3 rbM,
								  V3 axis ) noexcept {
	float k = a.invMass + b.invMass;
	if ( a.isDynamic() ) {
		const V3 rxn = simd_cross( raM, axis );
		k += simd_dot( rxn, simd_mul( a.invInertiaWorld, rxn ) );
	}
	if ( b.isDynamic() ) {
		const V3 rxn = simd_cross( rbM, axis );
		k += simd_dot( rxn, simd_mul( b.invInertiaWorld, rxn ) );
	}
	return k;
}

inline void applyPointImpulse( JointBodyState& a, JointBodyState& b, V3 raM, V3 rbM, V3 pNs ) noexcept {
	if ( a.isDynamic() ) {
		a.velMps += a.invMass * pNs;
		a.angVelRadS += simd_mul( a.invInertiaWorld, simd_cross( raM, pNs ) );
	}
	if ( b.isDynamic() ) {
		b.velMps -= b.invMass * pNs;
		b.angVelRadS -= simd_mul( b.invInertiaWorld, simd_cross( rbM, pNs ) );
	}
}

// Applies +angImpulse to B and -angImpulse to A (matches J*v = axis . (wB - wA)).
inline void applyAngularImpulseBA( JointBodyState& a, JointBodyState& b, V3 angImpulseNms ) noexcept {
	if ( a.isDynamic() )
		a.angVelRadS -= simd_mul( a.invInertiaWorld, angImpulseNms );
	if ( b.isDynamic() )
		b.angVelRadS += simd_mul( b.invInertiaWorld, angImpulseNms );
}

// Relative orientation logarithm: returns rotation vector rotating qA to qB in world space
// (i.e. theta * axis such that exp(theta*axis) * qA = qB).
inline V3 rotationErrorWorld( V4 qA, V4 qB ) noexcept {
	V4 qDelta = collision::gjk_math::quatMul( qB, collision::gjk_math::quatConjugate( qA ) );
	if ( qDelta.w < 0.f )
		qDelta = -qDelta;
	const float sinHalf = simd_length( qDelta.xyz );
	if ( sinHalf < 1e-6f )
		return 2.f * qDelta.xyz;
	const float angle = 2.f * std::atan2( sinHalf, qDelta.w );
	return ( angle / sinHalf ) * qDelta.xyz;
}

// Swing-twist decomposition of qRel = qSwing * qTwist about local X axis (1, 0, 0).
inline void decomposeSwingTwistX( V4 qRel, V4& outSwing, V4& outTwist ) noexcept {
	if ( qRel.w < 0.f )
		qRel = -qRel;
	const float twistNormSq = qRel.x * qRel.x + qRel.w * qRel.w;
	if ( twistNormSq < 1e-12f ) {
		outTwist = identity;
		outSwing = qRel;
	} else {
		const float inv = 1.f / std::sqrt( twistNormSq );
		outTwist = V4{ qRel.x * inv, 0.f, 0.f, qRel.w * inv };
		outSwing = collision::gjk_math::quatNormalize(
			collision::gjk_math::quatMul( qRel, collision::gjk_math::quatConjugate( outTwist ) ) );
		if ( outSwing.w < 0.f )
			outSwing = -outSwing;
	}
}

} // namespace joint_math

enum class MotorMode : uint8_t { Off, Velocity, Position };

struct MotorConfig {
	MotorMode mode = MotorMode::Off;
	float targetPosition = 0.f;	  // rad (angular) or m (linear)
	float targetVelocity = 0.f;	  // rad/s or m/s
	float stiffness = 0.f;		  // N*m/rad or N/m
	float damping = 0.f;		  // N*m*s/rad or N*s/m
	float maxForceOrTorque = 0.f; // N*m or N
};

struct PreparedMotorRow {
	bool active = false;
	float effMass = 0.f;
	float bias = 0.f;
	float gamma = 0.f;
	float maxImpulse = 0.f;

	// Implicit soft-constraint PD spring-damper preparation (unconditionally A-stable).
	// posError = currentPos - targetPos (same sign as velocity J*v).
	void prepare( const MotorConfig& cfg, float posError, float invK, float dt ) noexcept {
		active = false;
		if ( cfg.mode == MotorMode::Off || cfg.maxForceOrTorque <= 0.f || invK <= 1e-12f || dt <= 0.f )
			return;
		active = true;
		maxImpulse = cfg.maxForceOrTorque * dt;
		if ( cfg.mode == MotorMode::Velocity ) {
			gamma = 0.f;
			bias = -cfg.targetVelocity;
			effMass = 1.f / invK;
		} else {
			// Implicit Euler PD: lambda/dt + (kd + dt*kp)*v = kp*(target - cur) + kd*targetVel
			const float denom = std::max( 1e-6f, cfg.damping + dt * cfg.stiffness );
			gamma = 1.f / ( dt * denom );
			bias = ( cfg.stiffness * posError - cfg.damping * cfg.targetVelocity ) / denom;
			effMass = 1.f / ( invK + gamma );
		}
	}

	float solveDelta( float currentVel, float& ioAccumLambda ) const noexcept {
		if ( !active )
			return 0.f;
		const float delta = -effMass * ( currentVel + bias + gamma * ioAccumLambda );
		const float next = std::clamp( ioAccumLambda + delta, -maxImpulse, maxImpulse );
		const float applied = next - ioAccumLambda;
		ioAccumLambda = next;
		return applied;
	}
};

// ============================================================================
// 1. HingeJoint: 5-DOF lock (3-DOF LDLT anchor + 2-DOF axis alignment) +
//                1-DOF angular limits [minAngle, maxAngle] + angular PD motor
// ============================================================================
struct HingeJoint {
	uint64_t id = 0;
	uint32_t bodyA = kWorldBodySlot;
	uint32_t bodyB = kWorldBodySlot;

	V3 localAnchorACm{};
	V3 localAnchorBCm{};
	V3 localAxisA{ 0.f, 0.f, 1.f };
	V3 localAxisB{ 0.f, 0.f, 1.f };
	V3 localRefA{ 1.f, 0.f, 0.f };
	V3 localRefB{ 1.f, 0.f, 0.f };

	float erp = 0.2f;
	float cfm = 0.f;
	float compliance = 0.f;		   // XPBD linear inverse stiffness (m/N); also angular fallback if angularCompliance < 0
	float angularCompliance = -1.f; // Optional independent angular compliance (rad/(N*m)); < 0 uses compliance
	float ldltPivotEpsilon = 1e-12f;

	void applyConfig( const JointsConfig& cfg ) noexcept {
		erp = cfg.defaultErp;
		cfm = cfg.defaultCfm;
		compliance = cfg.defaultCompliance;
		angularCompliance = -1.f;
		ldltPivotEpsilon = cfg.ldltPivotEpsilon;
		motor.stiffness = cfg.defaultMotorStiffness;
		motor.damping = cfg.defaultMotorDamping;
		motor.maxForceOrTorque = cfg.defaultMaxTorqueNm;
	}

	bool enableLimits = false;
	float minAngleRad = -std::numbers::pi_v<float>;
	float maxAngleRad = std::numbers::pi_v<float>;
	MotorConfig motor{};

	float breakForceN = 0.f;			// 0 = unbreakable (rate-independent linear break force, N -> |J| > F * dt)
	float breakImpulseNs = 0.f;			// 0 = unbreakable (instantaneous linear shock break impulse, N*s -> |J| > J_max)
	float breakTorqueNm = 0.f;			// 0 = unbreakable (rate-independent angular break torque, N*m -> |L| > tau * dt)
	float breakAngularImpulseNms = 0.f; // 0 = unbreakable (instantaneous angular shock break impulse, N*m*s -> |L| > L_max)
	bool includeMotorInBreak = false;	// Policy: structural reaction only by default (excludes motor drive)
	bool collideConnected = false;
	bool broken = false;

	// Persistent warm-start accumulated impulses.
	V3 anchorImpulseNs{};
	float alignImpulse[2]{ 0.f, 0.f };
	float limitImpulse = 0.f;
	float motorImpulse = 0.f;
	float currentAngleRad = 0.f;

	// Per-step prepared data.
	V3 raM{}, rbM{};
	V3 anchorBiasMps{};
	Block3x3LDLT anchorSolver{};
	float anchorGamma = 0.f;
	float angularGamma = 0.f;

	V3 worldAxis{};
	V3 alignAxis[2]{};
	float alignEffMass[2]{};
	float alignBias[2]{};

	int limitState = 0; // -1 = low limit active, +1 = high limit active, 0 = inactive
	float limitEffMass = 0.f;
	float limitBias = 0.f;
	PreparedMotorRow motorRow{};

	void clearImpulses() noexcept {
		anchorImpulseNs = {};
		alignImpulse[0] = alignImpulse[1] = 0.f;
		limitImpulse = 0.f;
		motorImpulse = 0.f;
	}

	void scaleImpulses( float ratio ) noexcept {
		anchorImpulseNs *= ratio;
		alignImpulse[0] *= ratio;
		alignImpulse[1] *= ratio;
		limitImpulse *= ratio;
		motorImpulse *= ratio;
	}

	void prepare( const JointBodyState& a, const JointBodyState& b, float dt, bool enableWarmStart = true,
				  float warmStartRatio = 1.f ) noexcept {
		if ( !enableWarmStart )
			clearImpulses();
		if ( broken || ( !a.isDynamic() && !b.isDynamic() ) || dt <= 0.f )
			return;
		if ( enableWarmStart ) {
			if ( warmStartRatio <= 0.f )
				clearImpulses();
			else if ( warmStartRatio != 1.f )
				scaleImpulses( warmStartRatio );
		}

		const float invDt = 1.f / dt;
		const float linComp = std::max( 0.f, compliance );
		const float angComp = ( angularCompliance >= 0.f ) ? angularCompliance : linComp;
		const float linGamma = cfm + linComp * ( invDt * invDt );
		const float angGamma = cfm + angComp * ( invDt * invDt );
		const float linBiasScale = ( linComp > 0.f ) ? invDt : ( erp * invDt );
		const float angBiasScale = ( angComp > 0.f ) ? invDt : ( erp * invDt );
		anchorGamma = linGamma;
		angularGamma = angGamma;

		raM = 0.01f * collision::gjk_math::quatRotate( a.rot, localAnchorACm );
		rbM = 0.01f * collision::gjk_math::quatRotate( b.rot, localAnchorBCm );
		const V3 pA = 0.01f * a.posCm + raM;
		const V3 pB = 0.01f * b.posCm + rbM;
		anchorBiasMps = linBiasScale * ( pA - pB );
		anchorSolver.factorize( joint_math::pointEffectiveInvMass( a, b, raM, rbM, linGamma ), ldltPivotEpsilon );

		const V3 a1 =
			collision::gjk_math::safeNormalize( collision::gjk_math::quatRotate( a.rot, localAxisA ) );
		const V3 b1 =
			collision::gjk_math::safeNormalize( collision::gjk_math::quatRotate( b.rot, localAxisB ) );
		worldAxis = a1;

		alignAxis[0] = collision::gjk_math::anyPerp( a1 );
		alignAxis[1] = collision::gjk_math::safeNormalize( simd_cross( a1, alignAxis[0] ) );

		// Angular alignment error e = a1 x b1 measures B tilt relative to A around alignAxis[0..1].
		const V3 tiltErr = simd_cross( a1, b1 );
		for ( int i = 0; i < 2; ++i ) {
			const float k = joint_math::angularScalarInvMass( a, b, alignAxis[i] ) + angGamma;
			alignEffMass[i] = k > 1e-12f ? 1.f / k : 0.f;
			alignBias[i] = angBiasScale * simd_dot( alignAxis[i], tiltErr );
		}

		// Measure hinge angle of B relative to A around a1.
		V3 refA = collision::gjk_math::quatRotate( a.rot, localRefA );
		refA = collision::gjk_math::safeNormalize( refA - simd_dot( refA, a1 ) * a1, alignAxis[0] );
		V3 refB = collision::gjk_math::quatRotate( b.rot, localRefB );
		refB = collision::gjk_math::safeNormalize( refB - simd_dot( refB, a1 ) * a1, refA );
		currentAngleRad = std::atan2( simd_dot( a1, simd_cross( refA, refB ) ), simd_dot( refA, refB ) );

		const float hingeInvK = joint_math::angularScalarInvMass( a, b, a1 );

		limitState = 0;
		limitEffMass = hingeInvK + angGamma > 1e-12f ? 1.f / ( hingeInvK + angGamma ) : 0.f;
		limitBias = 0.f;
		if ( enableLimits ) {
			if ( currentAngleRad < minAngleRad ) {
				limitState = -1;
				limitBias = angBiasScale * ( currentAngleRad - minAngleRad );
			} else if ( currentAngleRad > maxAngleRad ) {
				limitState = 1;
				limitBias = angBiasScale * ( currentAngleRad - maxAngleRad );
			} else {
				limitImpulse = 0.f;
			}
		} else {
			limitImpulse = 0.f;
		}

		const float angleErr = currentAngleRad - motor.targetPosition;
		motorRow.prepare( motor, angleErr, hingeInvK, dt );
		if ( !motorRow.active )
			motorImpulse = 0.f;
	}

	void warmStart( JointBodyState& a, JointBodyState& b ) const noexcept {
		if ( broken || ( !a.isDynamic() && !b.isDynamic() ) )
			return;
		joint_math::applyPointImpulse( a, b, raM, rbM, anchorImpulseNs );
		const V3 angWarm = alignAxis[0] * alignImpulse[0] + alignAxis[1] * alignImpulse[1] +
						   worldAxis * ( limitImpulse + motorImpulse );
		joint_math::applyAngularImpulseBA( a, b, angWarm );
	}

	void solveVelocity( JointBodyState& a, JointBodyState& b ) noexcept {
		if ( broken || ( !a.isDynamic() && !b.isDynamic() ) )
			return;

		// 1. Angular motor (solve before limits so hard limits win).
		if ( motorRow.active ) {
			const float wRel = simd_dot( worldAxis, b.angVelRadS - a.angVelRadS );
			const float dLambda = motorRow.solveDelta( wRel, motorImpulse );
			if ( dLambda != 0.f )
				joint_math::applyAngularImpulseBA( a, b, worldAxis * dLambda );
		}

		// 2. Angular limit.
		if ( limitState != 0 && limitEffMass > 0.f ) {
			const float wRel = simd_dot( worldAxis, b.angVelRadS - a.angVelRadS );
			const float delta = -limitEffMass * ( wRel + limitBias + angularGamma * limitImpulse );
			const float next = ( limitState < 0 ) ? std::max( 0.f, limitImpulse + delta )
												  : std::min( 0.f, limitImpulse + delta );
			const float applied = next - limitImpulse;
			limitImpulse = next;
			if ( applied != 0.f )
				joint_math::applyAngularImpulseBA( a, b, worldAxis * applied );
		}

		// 3. 2-DOF axis alignment lock.
		for ( int i = 0; i < 2; ++i ) {
			if ( alignEffMass[i] <= 0.f )
				continue;
			const float wRel = simd_dot( alignAxis[i], b.angVelRadS - a.angVelRadS );
			const float delta = -alignEffMass[i] * ( wRel + alignBias[i] + angularGamma * alignImpulse[i] );
			alignImpulse[i] += delta;
			joint_math::applyAngularImpulseBA( a, b, alignAxis[i] * delta );
		}

		// 4. Exact 3x3 LDLT coupled point-to-point anchor lock.
		if ( anchorSolver.valid ) {
			const V3 vA = a.velMps + simd_cross( a.angVelRadS, raM );
			const V3 vB = b.velMps + simd_cross( b.angVelRadS, rbM );
			const V3 rhs = -( ( vA - vB ) + anchorBiasMps + anchorGamma * anchorImpulseNs );
			const V3 dP = anchorSolver.solve( rhs );
			anchorImpulseNs += dP;
			joint_math::applyPointImpulse( a, b, raM, rbM, dP );
		}
	}

	bool checkBreak( float dt ) noexcept {
		if ( broken )
			return true;
		auto clearOnBreak = [&]() noexcept {
			broken = true;
			clearImpulses();
		};
		if ( breakForceN > 0.f || breakImpulseNs > 0.f ) {
			const float linMag = simd_length( anchorImpulseNs );
			if ( ( breakForceN > 0.f && dt > 0.f && linMag > breakForceN * dt ) ||
				 ( breakImpulseNs > 0.f && linMag > breakImpulseNs ) ) {
				clearOnBreak();
				return true;
			}
		}
		if ( breakTorqueNm > 0.f || breakAngularImpulseNms > 0.f ) {
			// Orthonormal 3D basis (alignAxis[0], alignAxis[1], worldAxis) -> exact Euclidean vector norm.
			const float axisLoad = includeMotorInBreak ? ( limitImpulse + motorImpulse ) : limitImpulse;
			const float angMag = std::hypot( alignImpulse[0], alignImpulse[1], axisLoad );
			if ( ( breakTorqueNm > 0.f && dt > 0.f && angMag > breakTorqueNm * dt ) ||
				 ( breakAngularImpulseNms > 0.f && angMag > breakAngularImpulseNms ) ) {
				clearOnBreak();
				return true;
			}
		}
		return false;
	}
};

// ============================================================================
// 2. ConeTwistJoint: 3-DOF LDLT ball anchor + elliptical swing cone limit +
//                    twist limit + 3-axis spherical PD motor drive
// ============================================================================
struct ConeTwistJoint {
	uint64_t id = 0;
	uint32_t bodyA = kWorldBodySlot;
	uint32_t bodyB = kWorldBodySlot;

	V3 localAnchorACm{};
	V3 localAnchorBCm{};
	// Local joint frames: local X = twist axis, local Y/Z = elliptical swing axes.
	V4 localFrameA = identity;
	V4 localFrameB = identity;

	float erp = 0.2f;
	float cfm = 0.f;
	float compliance = 0.f;
	float angularCompliance = -1.f; // Optional independent angular compliance (rad/(N*m)); < 0 uses compliance
	float ldltPivotEpsilon = 1e-12f;

	void applyConfig( const JointsConfig& cfg ) noexcept {
		erp = cfg.defaultErp;
		cfm = cfg.defaultCfm;
		compliance = cfg.defaultCompliance;
		angularCompliance = -1.f;
		ldltPivotEpsilon = cfg.ldltPivotEpsilon;
		swingLimitYRad = cfg.defaultSwingLimitRad;
		swingLimitZRad = cfg.defaultSwingLimitRad;
		twistMinRad = -cfg.defaultTwistLimitRad;
		twistMaxRad = cfg.defaultTwistLimitRad;
		motorStiffness = cfg.defaultMotorStiffness;
		motorDamping = cfg.defaultMotorDamping;
		maxMotorTorqueNm = cfg.defaultMaxTorqueNm;
	}

	bool enableSwingLimit = true;
	float swingLimitYRad = 0.7f;
	float swingLimitZRad = 0.7f;

	bool enableTwistLimit = true;
	float twistMinRad = -0.5f;
	float twistMaxRad = 0.5f;

	// 3-axis spherical PD motor drive (core actuator for powered ragdolls & articulated machines).
	bool enableMotor = false;
	V4 targetRelRot = identity; // desired q_jointB relative to q_jointA
	float motorStiffness = 0.f;
	float motorDamping = 0.f;
	float maxMotorTorqueNm = 0.f;

	float breakForceN = 0.f;
	float breakImpulseNs = 0.f;
	float breakTorqueNm = 0.f;
	float breakAngularImpulseNms = 0.f;
	bool includeMotorInBreak = false;
	bool collideConnected = false;
	bool broken = false;

	// Persistent warm-start impulses & telemetry.
	V3 anchorImpulseNs{};
	float swingImpulse = 0.f;
	float twistImpulse = 0.f;
	V3 motorImpulse{};
	float currentSwingYRad = 0.f;
	float currentSwingZRad = 0.f;
	float currentTwistRad = 0.f;

	// Per-step prepared data.
	V3 raM{}, rbM{};
	V3 anchorBiasMps{};
	Block3x3LDLT anchorSolver{};
	float gamma = 0.f;
	float angularGamma = 0.f;

	bool swingActive = false;
	V3 swingAxisWorld{};
	float swingEffMass = 0.f;
	float swingBias = 0.f;

	int twistState = 0; // -1 = low, +1 = high, 0 = inactive
	V3 twistAxisWorld{};
	float twistEffMass = 0.f;
	float twistBias = 0.f;

	V3 motorAxes[3]{};
	PreparedMotorRow motorRows[3]{};

	void clearImpulses() noexcept {
		anchorImpulseNs = {};
		swingImpulse = 0.f;
		twistImpulse = 0.f;
		motorImpulse = {};
	}

	void scaleImpulses( float ratio ) noexcept {
		anchorImpulseNs *= ratio;
		swingImpulse *= ratio;
		twistImpulse *= ratio;
		motorImpulse *= ratio;
	}

	void prepare( const JointBodyState& a, const JointBodyState& b, float dt, bool enableWarmStart = true,
				  float warmStartRatio = 1.f ) noexcept {
		if ( !enableWarmStart )
			clearImpulses();
		if ( broken || ( !a.isDynamic() && !b.isDynamic() ) || dt <= 0.f )
			return;
		if ( enableWarmStart ) {
			if ( warmStartRatio <= 0.f )
				clearImpulses();
			else if ( warmStartRatio != 1.f )
				scaleImpulses( warmStartRatio );
		}

		const float invDt = 1.f / dt;
		const float linComp = std::max( 0.f, compliance );
		const float angComp = ( angularCompliance >= 0.f ) ? angularCompliance : linComp;
		gamma = cfm + linComp * ( invDt * invDt );
		angularGamma = cfm + angComp * ( invDt * invDt );
		const float linBiasScale = ( linComp > 0.f ) ? invDt : ( erp * invDt );
		const float angBiasScale = ( angComp > 0.f ) ? invDt : ( erp * invDt );

		// 1. 3-DOF ball anchor via exact 3x3 LDLT.
		raM = 0.01f * collision::gjk_math::quatRotate( a.rot, localAnchorACm );
		rbM = 0.01f * collision::gjk_math::quatRotate( b.rot, localAnchorBCm );
		const V3 pA = 0.01f * a.posCm + raM;
		const V3 pB = 0.01f * b.posCm + rbM;
		anchorBiasMps = linBiasScale * ( pA - pB );
		anchorSolver.factorize( joint_math::pointEffectiveInvMass( a, b, raM, rbM, gamma ), ldltPivotEpsilon );

		// 2. Swing-twist decomposition in joint A frame.
		const V4 qA = collision::gjk_math::quatNormalize( collision::gjk_math::quatMul( a.rot, localFrameA ) );
		const V4 qB = collision::gjk_math::quatNormalize( collision::gjk_math::quatMul( b.rot, localFrameB ) );
		const V4 qRel = collision::gjk_math::quatNormalize(
			collision::gjk_math::quatMul( collision::gjk_math::quatConjugate( qA ), qB ) );

		V4 qSwing{}, qTwist{};
		joint_math::decomposeSwingTwistX( qRel, qSwing, qTwist );

		currentTwistRad = 2.f * std::atan2( qTwist.x, qTwist.w );
		const float swingSin = std::hypot( qSwing.y, qSwing.z );
		const float swingAngle = 2.f * std::atan2( swingSin, qSwing.w );
		if ( swingSin > 1e-6f ) {
			currentSwingYRad = swingAngle * ( qSwing.y / swingSin );
			currentSwingZRad = swingAngle * ( qSwing.z / swingSin );
		} else {
			currentSwingYRad = 0.f;
			currentSwingZRad = 0.f;
		}

		// 3. Elliptical swing cone limit: (sy/limY)^2 + (sz/limZ)^2 <= 1.
		swingActive = false;
		swingAxisWorld = {};
		swingEffMass = 0.f;
		swingBias = 0.f;
		if ( enableSwingLimit ) {
			const float limY = std::max( 1e-4f, swingLimitYRad );
			const float limZ = std::max( 1e-4f, swingLimitZRad );
			const float ny = currentSwingYRad / limY;
			const float nz = currentSwingZRad / limZ;
			const float ellip = std::hypot( ny, nz );
			if ( ellip > 1.f ) {
				swingActive = true;
				// Outward normal to ellipse in YZ swing-angle plane.
				const V3 localGrad = collision::gjk_math::safeNormalize(
					V3{ 0.f, currentSwingYRad / ( limY * limY ), currentSwingZRad / ( limZ * limZ ) },
					V3{ 0.f, 1.f, 0.f } );
				const V3 clamped{ 0.f, currentSwingYRad / ellip, currentSwingZRad / ellip };
				const V3 curVec{ 0.f, currentSwingYRad, currentSwingZRad };
				const float excessRad = std::max( 0.f, simd_dot( localGrad, curVec - clamped ) );
				swingAxisWorld =
					collision::gjk_math::safeNormalize( collision::gjk_math::quatRotate( qA, localGrad ) );
				const float k = joint_math::angularScalarInvMass( a, b, swingAxisWorld ) + angularGamma;
				swingEffMass = k > 1e-12f ? 1.f / k : 0.f;
				swingBias = angBiasScale * excessRad;
			} else {
				swingImpulse = 0.f;
			}
		} else {
			swingImpulse = 0.f;
		}

		// 4. Twist angle limit [twistMinRad, twistMaxRad].
		twistState = 0;
		twistAxisWorld =
			collision::gjk_math::safeNormalize( collision::gjk_math::quatRotate( qB, V3{ 1.f, 0.f, 0.f } ) );
		twistEffMass = 0.f;
		twistBias = 0.f;
		if ( enableTwistLimit ) {
			if ( currentTwistRad < twistMinRad ) {
				twistState = -1;
				const float k = joint_math::angularScalarInvMass( a, b, twistAxisWorld ) + angularGamma;
				twistEffMass = k > 1e-12f ? 1.f / k : 0.f;
				twistBias = angBiasScale * ( currentTwistRad - twistMinRad );
			} else if ( currentTwistRad > twistMaxRad ) {
				twistState = 1;
				const float k = joint_math::angularScalarInvMass( a, b, twistAxisWorld ) + angularGamma;
				twistEffMass = k > 1e-12f ? 1.f / k : 0.f;
				twistBias = angBiasScale * ( currentTwistRad - twistMaxRad );
			} else {
				twistImpulse = 0.f;
			}
		} else {
			twistImpulse = 0.f;
		}

		// 5. 3-axis spherical PD motor drive toward targetRelRot.
		motorAxes[0] =
			collision::gjk_math::safeNormalize( collision::gjk_math::quatRotate( qA, V3{ 1.f, 0.f, 0.f } ) );
		motorAxes[1] =
			collision::gjk_math::safeNormalize( collision::gjk_math::quatRotate( qA, V3{ 0.f, 1.f, 0.f } ) );
		motorAxes[2] =
			collision::gjk_math::safeNormalize( collision::gjk_math::quatRotate( qA, V3{ 0.f, 0.f, 1.f } ) );
		if ( enableMotor && maxMotorTorqueNm > 0.f ) {
			const V4 qTargetWorld =
				collision::gjk_math::quatNormalize( collision::gjk_math::quatMul( qA, targetRelRot ) );
			// Rotation error of B relative to desired target pose in world space.
			const V3 errWorld = joint_math::rotationErrorWorld( qTargetWorld, qB );
			MotorConfig cfg{};
			cfg.mode = MotorMode::Position;
			cfg.stiffness = motorStiffness;
			cfg.damping = motorDamping;
			cfg.maxForceOrTorque = maxMotorTorqueNm;
			for ( int i = 0; i < 3; ++i ) {
				const float invK = joint_math::angularScalarInvMass( a, b, motorAxes[i] );
				const float axisErr = simd_dot( motorAxes[i], errWorld );
				motorRows[i].prepare( cfg, axisErr, invK, dt );
			}
		} else {
			for ( int i = 0; i < 3; ++i )
				motorRows[i].active = false;
			motorImpulse = {};
		}
	}

	void warmStart( JointBodyState& a, JointBodyState& b ) const noexcept {
		if ( broken || ( !a.isDynamic() && !b.isDynamic() ) )
			return;
		joint_math::applyPointImpulse( a, b, raM, rbM, anchorImpulseNs );
		V3 angWarm{};
		if ( swingActive )
			angWarm += swingAxisWorld * swingImpulse;
		if ( twistState != 0 )
			angWarm += twistAxisWorld * twistImpulse;
		if ( enableMotor )
			angWarm +=
				motorAxes[0] * motorImpulse.x + motorAxes[1] * motorImpulse.y + motorAxes[2] * motorImpulse.z;
		joint_math::applyAngularImpulseBA( a, b, angWarm );
	}

	void solveVelocity( JointBodyState& a, JointBodyState& b ) noexcept {
		if ( broken || ( !a.isDynamic() && !b.isDynamic() ) )
			return;

		// 1. 3-axis spherical PD motor.
		for ( int i = 0; i < 3; ++i ) {
			if ( !motorRows[i].active )
				continue;
			const float wRel = simd_dot( motorAxes[i], b.angVelRadS - a.angVelRadS );
			float lam = motorImpulse[i];
			const float dLam = motorRows[i].solveDelta( wRel, lam );
			motorImpulse[i] = lam;
			if ( dLam != 0.f )
				joint_math::applyAngularImpulseBA( a, b, motorAxes[i] * dLam );
		}

		// 2. Elliptical swing cone limit (one-sided, pushes B back inside cone -> lambda <= 0).
		if ( swingActive && swingEffMass > 0.f ) {
			const float wRel = simd_dot( swingAxisWorld, b.angVelRadS - a.angVelRadS );
			const float delta = -swingEffMass * ( wRel + swingBias + angularGamma * swingImpulse );
			const float next = std::min( 0.f, swingImpulse + delta );
			const float applied = next - swingImpulse;
			swingImpulse = next;
			if ( applied != 0.f )
				joint_math::applyAngularImpulseBA( a, b, swingAxisWorld * applied );
		}

		// 3. Twist limit.
		if ( twistState != 0 && twistEffMass > 0.f ) {
			const float wRel = simd_dot( twistAxisWorld, b.angVelRadS - a.angVelRadS );
			const float delta = -twistEffMass * ( wRel + twistBias + angularGamma * twistImpulse );
			const float next = ( twistState < 0 ) ? std::max( 0.f, twistImpulse + delta )
												  : std::min( 0.f, twistImpulse + delta );
			const float applied = next - twistImpulse;
			twistImpulse = next;
			if ( applied != 0.f )
				joint_math::applyAngularImpulseBA( a, b, twistAxisWorld * applied );
		}

		// 4. 3x3 LDLT coupled ball anchor lock.
		if ( anchorSolver.valid ) {
			const V3 vA = a.velMps + simd_cross( a.angVelRadS, raM );
			const V3 vB = b.velMps + simd_cross( b.angVelRadS, rbM );
			const V3 rhs = -( ( vA - vB ) + anchorBiasMps + gamma * anchorImpulseNs );
			const V3 dP = anchorSolver.solve( rhs );
			anchorImpulseNs += dP;
			joint_math::applyPointImpulse( a, b, raM, rbM, dP );
		}
	}

	bool checkBreak( float dt ) noexcept {
		if ( broken )
			return true;
		auto clearOnBreak = [&]() noexcept {
			broken = true;
			clearImpulses();
		};
		if ( breakForceN > 0.f || breakImpulseNs > 0.f ) {
			const float linMag = simd_length( anchorImpulseNs );
			if ( ( breakForceN > 0.f && dt > 0.f && linMag > breakForceN * dt ) ||
				 ( breakImpulseNs > 0.f && linMag > breakImpulseNs ) ) {
				clearOnBreak();
				return true;
			}
		}
		if ( breakTorqueNm > 0.f || breakAngularImpulseNms > 0.f ) {
			const bool hasAxes = ( simd_length_squared( swingAxisWorld ) > 0.25f ) &&
								 ( simd_length_squared( twistAxisWorld ) > 0.25f );
			float angMag = 0.f;
			if ( hasAxes && swingImpulse != 0.f && twistImpulse != 0.f ) {
				V3 angVec = swingAxisWorld * swingImpulse + twistAxisWorld * twistImpulse;
				if ( includeMotorInBreak ) {
					angVec += motorAxes[0] * motorImpulse.x + motorAxes[1] * motorImpulse.y +
							  motorAxes[2] * motorImpulse.z;
				}
				angMag = simd_length( angVec );
			} else {
				const float motorMag = includeMotorInBreak ? simd_length( motorImpulse ) : 0.f;
				angMag = std::hypot( swingImpulse, twistImpulse, motorMag );
			}
			if ( ( breakTorqueNm > 0.f && dt > 0.f && angMag > breakTorqueNm * dt ) ||
				 ( breakAngularImpulseNms > 0.f && angMag > breakAngularImpulseNms ) ) {
				clearOnBreak();
				return true;
			}
		}
		return false;
	}
};

// ============================================================================
// 3. SliderJoint: 2-DOF perp linear lock + 3-DOF LDLT orientation lock +
//                 1-DOF linear limits [minDistM, maxDistM] + linear PD motor
// ============================================================================
struct SliderJoint {
	uint64_t id = 0;
	uint32_t bodyA = kWorldBodySlot;
	uint32_t bodyB = kWorldBodySlot;

	V3 localAnchorACm{};
	V3 localAnchorBCm{};
	V3 localAxisA{ 1.f, 0.f, 0.f };
	V4 localFrameA = identity;
	V4 localFrameB = identity;

	float erp = 0.2f;
	float cfm = 0.f;
	float compliance = 0.f;
	float angularCompliance = -1.f; // Optional independent angular compliance (rad/(N*m)); < 0 uses compliance
	float ldltPivotEpsilon = 1e-12f;

	void applyConfig( const JointsConfig& cfg ) noexcept {
		erp = cfg.defaultErp;
		cfm = cfg.defaultCfm;
		compliance = cfg.defaultCompliance;
		angularCompliance = -1.f;
		ldltPivotEpsilon = cfg.ldltPivotEpsilon;
		motor.stiffness = cfg.defaultMotorStiffness;
		motor.damping = cfg.defaultMotorDamping;
		motor.maxForceOrTorque = cfg.defaultMaxTorqueNm;
	}

	bool enableLimits = false;
	float minDistM = -1.f;
	float maxDistM = 1.f;
	MotorConfig motor{};

	float breakForceN = 0.f;
	float breakImpulseNs = 0.f;
	float breakTorqueNm = 0.f;
	float breakAngularImpulseNms = 0.f;
	bool includeMotorInBreak = false;
	bool collideConnected = false;
	bool broken = false;

	// Persistent warm-start state.
	float perpImpulse[2]{ 0.f, 0.f };
	V3 rotImpulseNms{};
	float limitImpulse = 0.f;
	float motorImpulse = 0.f;
	float currentDistM = 0.f;

	// Per-step prepared data.
	V3 raM{}, rbM{};
	V3 slideAxis{};
	V3 perpAxis[2]{};
	float perpEffMass[2]{};
	float perpBias[2]{};
	float gamma = 0.f;
	float angularGamma = 0.f;

	Block3x3LDLT rotSolver{};
	V3 rotBiasRadS{};

	int limitState = 0;
	float limitEffMass = 0.f;
	float limitBias = 0.f;
	PreparedMotorRow motorRow{};

	void clearImpulses() noexcept {
		perpImpulse[0] = perpImpulse[1] = 0.f;
		rotImpulseNms = {};
		limitImpulse = 0.f;
		motorImpulse = 0.f;
	}

	void scaleImpulses( float ratio ) noexcept {
		perpImpulse[0] *= ratio;
		perpImpulse[1] *= ratio;
		rotImpulseNms *= ratio;
		limitImpulse *= ratio;
		motorImpulse *= ratio;
	}

	void prepare( const JointBodyState& a, const JointBodyState& b, float dt, bool enableWarmStart = true,
				  float warmStartRatio = 1.f ) noexcept {
		if ( !enableWarmStart )
			clearImpulses();
		if ( broken || ( !a.isDynamic() && !b.isDynamic() ) || dt <= 0.f )
			return;
		if ( enableWarmStart ) {
			if ( warmStartRatio <= 0.f )
				clearImpulses();
			else if ( warmStartRatio != 1.f )
				scaleImpulses( warmStartRatio );
		}
		const float invDt = 1.f / dt;
		const float linComp = std::max( 0.f, compliance );
		const float angComp = ( angularCompliance >= 0.f ) ? angularCompliance : linComp;
		gamma = cfm + linComp * ( invDt * invDt );
		angularGamma = cfm + angComp * ( invDt * invDt );
		const float linBiasScale = ( linComp > 0.f ) ? invDt : ( erp * invDt );
		const float angBiasScale = ( angComp > 0.f ) ? invDt : ( erp * invDt );

		raM = 0.01f * collision::gjk_math::quatRotate( a.rot, localAnchorACm );
		rbM = 0.01f * collision::gjk_math::quatRotate( b.rot, localAnchorBCm );
		const V3 pA = 0.01f * a.posCm + raM;
		const V3 pB = 0.01f * b.posCm + rbM;
		const V3 dBA = pB - pA; // displacement of B relative to A along slideAxis

		slideAxis = collision::gjk_math::safeNormalize( collision::gjk_math::quatRotate( a.rot, localAxisA ) );
		perpAxis[0] = collision::gjk_math::anyPerp( slideAxis );
		perpAxis[1] = collision::gjk_math::safeNormalize( simd_cross( slideAxis, perpAxis[0] ) );

		// 2-DOF perpendicular linear lock: dot(perp, pB - pA) == 0 (applied on B as +, A as -).
		for ( int i = 0; i < 2; ++i ) {
			const float k = joint_math::linearScalarInvMass( a, b, raM, rbM, perpAxis[i] ) + gamma;
			perpEffMass[i] = k > 1e-12f ? 1.f / k : 0.f;
			perpBias[i] = linBiasScale * simd_dot( perpAxis[i], dBA );
		}

		// 3-DOF angular lock via exact 3x3 LDLT.
		const V4 qA = collision::gjk_math::quatNormalize( collision::gjk_math::quatMul( a.rot, localFrameA ) );
		const V4 qB = collision::gjk_math::quatNormalize( collision::gjk_math::quatMul( b.rot, localFrameB ) );
		rotBiasRadS = angBiasScale * joint_math::rotationErrorWorld( qA, qB );
		rotSolver.factorize( joint_math::angularEffectiveInvMass( a, b, angularGamma ), ldltPivotEpsilon );

		// 1-DOF linear slide distance & limits / motor.
		currentDistM = simd_dot( slideAxis, dBA );
		const float slideInvK = joint_math::linearScalarInvMass( a, b, raM, rbM, slideAxis );

		limitState = 0;
		limitEffMass = slideInvK + gamma > 1e-12f ? 1.f / ( slideInvK + gamma ) : 0.f;
		limitBias = 0.f;
		if ( enableLimits ) {
			if ( currentDistM < minDistM ) {
				limitState = -1;
				limitBias = linBiasScale * ( currentDistM - minDistM );
			} else if ( currentDistM > maxDistM ) {
				limitState = 1;
				limitBias = linBiasScale * ( currentDistM - maxDistM );
			} else {
				limitImpulse = 0.f;
			}
		} else {
			limitImpulse = 0.f;
		}

		motorRow.prepare( motor, currentDistM - motor.targetPosition, slideInvK, dt );
		if ( !motorRow.active )
			motorImpulse = 0.f;
	}

	void warmStart( JointBodyState& a, JointBodyState& b ) const noexcept {
		if ( broken || ( !a.isDynamic() && !b.isDynamic() ) )
			return;
		// Linear impulses act on B as +P and A as -P -> applyPointImpulse takes impulse on A = -P!
		const V3 linOnB = perpAxis[0] * perpImpulse[0] + perpAxis[1] * perpImpulse[1] +
						  slideAxis * ( limitImpulse + motorImpulse );
		joint_math::applyPointImpulse( a, b, raM, rbM, -linOnB );
		joint_math::applyAngularImpulseBA( a, b, rotImpulseNms );
	}

	void solveVelocity( JointBodyState& a, JointBodyState& b ) noexcept {
		if ( broken || ( !a.isDynamic() && !b.isDynamic() ) )
			return;

		auto relVelBA = [&]() noexcept {
			return ( b.velMps + simd_cross( b.angVelRadS, rbM ) ) -
				   ( a.velMps + simd_cross( a.angVelRadS, raM ) );
		};

		// 1. Linear motor along slideAxis.
		if ( motorRow.active ) {
			const float vRel = simd_dot( slideAxis, relVelBA() );
			const float dLam = motorRow.solveDelta( vRel, motorImpulse );
			if ( dLam != 0.f )
				joint_math::applyPointImpulse( a, b, raM, rbM, -slideAxis * dLam );
		}

		// 2. Linear limit along slideAxis.
		if ( limitState != 0 && limitEffMass > 0.f ) {
			const float vRel = simd_dot( slideAxis, relVelBA() );
			const float delta = -limitEffMass * ( vRel + limitBias + gamma * limitImpulse );
			const float next = ( limitState < 0 ) ? std::max( 0.f, limitImpulse + delta )
												  : std::min( 0.f, limitImpulse + delta );
			const float applied = next - limitImpulse;
			limitImpulse = next;
			if ( applied != 0.f )
				joint_math::applyPointImpulse( a, b, raM, rbM, -slideAxis * applied );
		}

		// 3. 2-DOF perpendicular linear lock.
		for ( int i = 0; i < 2; ++i ) {
			if ( perpEffMass[i] <= 0.f )
				continue;
			const float vRel = simd_dot( perpAxis[i], relVelBA() );
			const float delta = -perpEffMass[i] * ( vRel + perpBias[i] + gamma * perpImpulse[i] );
			perpImpulse[i] += delta;
			joint_math::applyPointImpulse( a, b, raM, rbM, -perpAxis[i] * delta );
		}

		// 4. 3-DOF LDLT angular orientation lock.
		if ( rotSolver.valid ) {
			const V3 rhs = -( ( b.angVelRadS - a.angVelRadS ) + rotBiasRadS + angularGamma * rotImpulseNms );
			const V3 dAng = rotSolver.solve( rhs );
			rotImpulseNms += dAng;
			joint_math::applyAngularImpulseBA( a, b, dAng );
		}
	}

	bool checkBreak( float dt ) noexcept {
		if ( broken )
			return true;
		auto clearOnBreak = [&]() noexcept {
			broken = true;
			clearImpulses();
		};
		if ( breakForceN > 0.f || breakImpulseNs > 0.f ) {
			// Orthonormal 3D basis (perpAxis[0], perpAxis[1], slideAxis) -> exact Euclidean vector norm.
			const float slideLoad = includeMotorInBreak ? ( limitImpulse + motorImpulse ) : limitImpulse;
			const float linMag = std::hypot( perpImpulse[0], perpImpulse[1], slideLoad );
			if ( ( breakForceN > 0.f && dt > 0.f && linMag > breakForceN * dt ) ||
				 ( breakImpulseNs > 0.f && linMag > breakImpulseNs ) ) {
				clearOnBreak();
				return true;
			}
		}
		if ( breakTorqueNm > 0.f || breakAngularImpulseNms > 0.f ) {
			const float angMag = simd_length( rotImpulseNms );
			if ( ( breakTorqueNm > 0.f && dt > 0.f && angMag > breakTorqueNm * dt ) ||
				 ( breakAngularImpulseNms > 0.f && angMag > breakAngularImpulseNms ) ) {
				clearOnBreak();
				return true;
			}
		}
		return false;
	}
};

// ============================================================================
// 4. SixDofJoint: Fully configurable Locked / Limited / Free / Motorized
//                 per each of 3 linear & 3 angular axes + LDLT fast blocks
// ============================================================================
enum class AxisMode : uint8_t { Locked, Limited, Free, Motorized };

struct SixDofAxisConfig {
	AxisMode mode = AxisMode::Free;
	float minVal = 0.f; // m (linear) or rad (angular)
	float maxVal = 0.f;
	MotorConfig motor{};
};

struct SixDofJoint {
	uint64_t id = 0;
	uint32_t bodyA = kWorldBodySlot;
	uint32_t bodyB = kWorldBodySlot;

	V3 localAnchorACm{};
	V3 localAnchorBCm{};
	V4 localFrameA = identity;
	V4 localFrameB = identity;

	SixDofAxisConfig linear[3]{};
	SixDofAxisConfig angular[3]{};

	float erp = 0.2f;
	float cfm = 0.f;
	float compliance = 0.f;
	float angularCompliance = -1.f; // Optional independent angular compliance (rad/(N*m)); < 0 uses compliance
	float ldltPivotEpsilon = 1e-12f;

	void applyConfig( const JointsConfig& cfg ) noexcept {
		erp = cfg.defaultErp;
		cfm = cfg.defaultCfm;
		compliance = cfg.defaultCompliance;
		angularCompliance = -1.f;
		ldltPivotEpsilon = cfg.ldltPivotEpsilon;
		for ( int i = 0; i < 3; ++i ) {
			linear[i].motor.stiffness = cfg.defaultMotorStiffness;
			linear[i].motor.damping = cfg.defaultMotorDamping;
			linear[i].motor.maxForceOrTorque = cfg.defaultMaxTorqueNm;
			angular[i].motor.stiffness = cfg.defaultMotorStiffness;
			angular[i].motor.damping = cfg.defaultMotorDamping;
			angular[i].motor.maxForceOrTorque = cfg.defaultMaxTorqueNm;
		}
	}

	float breakForceN = 0.f;
	float breakImpulseNs = 0.f;
	float breakTorqueNm = 0.f;
	float breakAngularImpulseNms = 0.f;
	bool includeMotorInBreak = false;
	bool collideConnected = false;
	bool broken = false;

	// Persistent warm-start state.
	V3 linImpulseNs{};
	V3 linMotorImpulseNs{};
	V3 angImpulseNms{};
	V3 angMotorImpulseNms{};

	// Per-step prepared data.
	V3 raM{}, rbM{};
	V3 axes[3]{};
	float gamma = 0.f;
	float angularGamma = 0.f;

	bool allLinLocked = false;
	Block3x3LDLT linBlock{};
	V3 linBlockBias{};

	bool allAngLocked = false;
	Block3x3LDLT angBlock{};
	V3 angBlockBias{};

	int linLimitState[3]{};
	float linEffMass[3]{};
	float linBias[3]{};
	PreparedMotorRow linMotorRows[3]{};

	int angLimitState[3]{};
	float angEffMass[3]{};
	float angBias[3]{};
	PreparedMotorRow angMotorRows[3]{};

	void clearImpulses() noexcept {
		linImpulseNs = {};
		linMotorImpulseNs = {};
		angImpulseNms = {};
		angMotorImpulseNms = {};
	}

	void scaleImpulses( float ratio ) noexcept {
		linImpulseNs *= ratio;
		linMotorImpulseNs *= ratio;
		angImpulseNms *= ratio;
		angMotorImpulseNms *= ratio;
	}

	void prepare( const JointBodyState& a, const JointBodyState& b, float dt, bool enableWarmStart = true,
				  float warmStartRatio = 1.f ) noexcept {
		if ( !enableWarmStart )
			clearImpulses();
		if ( broken || ( !a.isDynamic() && !b.isDynamic() ) || dt <= 0.f )
			return;
		if ( enableWarmStart ) {
			if ( warmStartRatio <= 0.f )
				clearImpulses();
			else if ( warmStartRatio != 1.f )
				scaleImpulses( warmStartRatio );
		}
		const float invDt = 1.f / dt;
		const float linComp = std::max( 0.f, compliance );
		const float angComp = ( angularCompliance >= 0.f ) ? angularCompliance : linComp;
		gamma = cfm + linComp * ( invDt * invDt );
		angularGamma = cfm + angComp * ( invDt * invDt );
		const float linBiasScale = ( linComp > 0.f ) ? invDt : ( erp * invDt );
		const float angBiasScale = ( angComp > 0.f ) ? invDt : ( erp * invDt );

		raM = 0.01f * collision::gjk_math::quatRotate( a.rot, localAnchorACm );
		rbM = 0.01f * collision::gjk_math::quatRotate( b.rot, localAnchorBCm );
		const V3 pA = 0.01f * a.posCm + raM;
		const V3 pB = 0.01f * b.posCm + rbM;
		const V3 dBA = pB - pA;

		const V4 qA = collision::gjk_math::quatNormalize( collision::gjk_math::quatMul( a.rot, localFrameA ) );
		const V4 qB = collision::gjk_math::quatNormalize( collision::gjk_math::quatMul( b.rot, localFrameB ) );
		axes[0] =
			collision::gjk_math::safeNormalize( collision::gjk_math::quatRotate( qA, V3{ 1.f, 0.f, 0.f } ) );
		axes[1] =
			collision::gjk_math::safeNormalize( collision::gjk_math::quatRotate( qA, V3{ 0.f, 1.f, 0.f } ) );
		axes[2] =
			collision::gjk_math::safeNormalize( collision::gjk_math::quatRotate( qA, V3{ 0.f, 0.f, 1.f } ) );

		// Linear DOFs.
		allLinLocked = ( linear[0].mode == AxisMode::Locked && linear[1].mode == AxisMode::Locked &&
						 linear[2].mode == AxisMode::Locked );
		if ( allLinLocked ) {
			linBlockBias = linBiasScale * ( pA - pB );
			linBlock.factorize( joint_math::pointEffectiveInvMass( a, b, raM, rbM, gamma ), ldltPivotEpsilon );
			linMotorImpulseNs = {};
			for ( int i = 0; i < 3; ++i )
				linMotorRows[i].active = false;
		} else {
			for ( int i = 0; i < 3; ++i ) {
				const float dist = simd_dot( axes[i], dBA );
				const float invK = joint_math::linearScalarInvMass( a, b, raM, rbM, axes[i] );
				linEffMass[i] = ( invK + gamma ) > 1e-12f ? 1.f / ( invK + gamma ) : 0.f;
				linLimitState[i] = 0;
				linBias[i] = 0.f;
				linMotorRows[i].active = false;

				switch ( linear[i].mode ) {
					case AxisMode::Locked:
						linLimitState[i] = 2; // bilateral lock
						linBias[i] = linBiasScale * dist;
						linMotorImpulseNs[i] = 0.f;
						break;
					case AxisMode::Limited:
						if ( dist < linear[i].minVal ) {
							linLimitState[i] = -1;
							linBias[i] = linBiasScale * ( dist - linear[i].minVal );
						} else if ( dist > linear[i].maxVal ) {
							linLimitState[i] = 1;
							linBias[i] = linBiasScale * ( dist - linear[i].maxVal );
						} else {
							linImpulseNs[i] = 0.f;
						}
						linMotorImpulseNs[i] = 0.f;
						break;
					case AxisMode::Motorized:
						linMotorRows[i].prepare( linear[i].motor, dist - linear[i].motor.targetPosition, invK,
												 dt );
						if ( !linMotorRows[i].active )
							linMotorImpulseNs[i] = 0.f;
						if ( linear[i].minVal < linear[i].maxVal ) {
							if ( dist < linear[i].minVal ) {
								linLimitState[i] = -1;
								linBias[i] = linBiasScale * ( dist - linear[i].minVal );
							} else if ( dist > linear[i].maxVal ) {
								linLimitState[i] = 1;
								linBias[i] = linBiasScale * ( dist - linear[i].maxVal );
							} else {
								linImpulseNs[i] = 0.f;
							}
						} else {
							linImpulseNs[i] = 0.f;
						}
						break;
					case AxisMode::Free:
						linImpulseNs[i] = 0.f;
						linMotorImpulseNs[i] = 0.f;
						break;
				}
			}
		}

		// Angular DOFs.
		const V3 angErrWorld = joint_math::rotationErrorWorld( qA, qB );
		allAngLocked = ( angular[0].mode == AxisMode::Locked && angular[1].mode == AxisMode::Locked &&
						 angular[2].mode == AxisMode::Locked );
		if ( allAngLocked ) {
			angBlockBias = angBiasScale * angErrWorld;
			angBlock.factorize( joint_math::angularEffectiveInvMass( a, b, angularGamma ), ldltPivotEpsilon );
			angMotorImpulseNms = {};
			for ( int i = 0; i < 3; ++i )
				angMotorRows[i].active = false;
		} else {
			for ( int i = 0; i < 3; ++i ) {
				const float angle = simd_dot( axes[i], angErrWorld );
				const float invK = joint_math::angularScalarInvMass( a, b, axes[i] );
				angEffMass[i] = ( invK + angularGamma ) > 1e-12f ? 1.f / ( invK + angularGamma ) : 0.f;
				angLimitState[i] = 0;
				angBias[i] = 0.f;
				angMotorRows[i].active = false;

				switch ( angular[i].mode ) {
					case AxisMode::Locked:
						angLimitState[i] = 2;
						angBias[i] = angBiasScale * angle;
						angMotorImpulseNms[i] = 0.f;
						break;
					case AxisMode::Limited:
						if ( angle < angular[i].minVal ) {
							angLimitState[i] = -1;
							angBias[i] = angBiasScale * ( angle - angular[i].minVal );
						} else if ( angle > angular[i].maxVal ) {
							angLimitState[i] = 1;
							angBias[i] = angBiasScale * ( angle - angular[i].maxVal );
						} else {
							angImpulseNms[i] = 0.f;
						}
						angMotorImpulseNms[i] = 0.f;
						break;
					case AxisMode::Motorized:
						angMotorRows[i].prepare( angular[i].motor, angle - angular[i].motor.targetPosition,
												 invK, dt );
						if ( !angMotorRows[i].active )
							angMotorImpulseNms[i] = 0.f;
						if ( angular[i].minVal < angular[i].maxVal ) {
							if ( angle < angular[i].minVal ) {
								angLimitState[i] = -1;
								angBias[i] = angBiasScale * ( angle - angular[i].minVal );
							} else if ( angle > angular[i].maxVal ) {
								angLimitState[i] = 1;
								angBias[i] = angBiasScale * ( angle - angular[i].maxVal );
							} else {
								angImpulseNms[i] = 0.f;
							}
						} else {
							angImpulseNms[i] = 0.f;
						}
						break;
					case AxisMode::Free:
						angImpulseNms[i] = 0.f;
						angMotorImpulseNms[i] = 0.f;
						break;
				}
			}
		}
	}

	void warmStart( JointBodyState& a, JointBodyState& b ) const noexcept {
		if ( broken || ( !a.isDynamic() && !b.isDynamic() ) )
			return;
		if ( allLinLocked ) {
			joint_math::applyPointImpulse( a, b, raM, rbM, linImpulseNs );
		} else {
			const V3 onB = axes[0] * ( linImpulseNs.x + linMotorImpulseNs.x ) +
						   axes[1] * ( linImpulseNs.y + linMotorImpulseNs.y ) +
						   axes[2] * ( linImpulseNs.z + linMotorImpulseNs.z );
			joint_math::applyPointImpulse( a, b, raM, rbM, -onB );
		}
		if ( allAngLocked ) {
			joint_math::applyAngularImpulseBA( a, b, angImpulseNms );
		} else {
			const V3 angOnB = axes[0] * ( angImpulseNms.x + angMotorImpulseNms.x ) +
							  axes[1] * ( angImpulseNms.y + angMotorImpulseNms.y ) +
							  axes[2] * ( angImpulseNms.z + angMotorImpulseNms.z );
			joint_math::applyAngularImpulseBA( a, b, angOnB );
		}
	}

	void solveVelocity( JointBodyState& a, JointBodyState& b ) noexcept {
		if ( broken || ( !a.isDynamic() && !b.isDynamic() ) )
			return;

		// Linear DOFs.
		if ( allLinLocked ) {
			if ( linBlock.valid ) {
				const V3 vA = a.velMps + simd_cross( a.angVelRadS, raM );
				const V3 vB = b.velMps + simd_cross( b.angVelRadS, rbM );
				const V3 rhs = -( ( vA - vB ) + linBlockBias + gamma * linImpulseNs );
				const V3 dP = linBlock.solve( rhs );
				linImpulseNs += dP;
				joint_math::applyPointImpulse( a, b, raM, rbM, dP );
			}
		} else {
			for ( int i = 0; i < 3; ++i ) {
				auto relV = [&]() noexcept {
					return ( b.velMps + simd_cross( b.angVelRadS, rbM ) ) -
						   ( a.velMps + simd_cross( a.angVelRadS, raM ) );
				};
				if ( linMotorRows[i].active ) {
					float lam = linMotorImpulseNs[i];
					const float dLam = linMotorRows[i].solveDelta( simd_dot( axes[i], relV() ), lam );
					linMotorImpulseNs[i] = lam;
					if ( dLam != 0.f )
						joint_math::applyPointImpulse( a, b, raM, rbM, -axes[i] * dLam );
				}
				if ( linLimitState[i] != 0 && linEffMass[i] > 0.f ) {
					const float vRel = simd_dot( axes[i], relV() );
					const float delta = -linEffMass[i] * ( vRel + linBias[i] + gamma * linImpulseNs[i] );
					float next = linImpulseNs[i] + delta;
					if ( linLimitState[i] == -1 )
						next = std::max( 0.f, next );
					else if ( linLimitState[i] == 1 )
						next = std::min( 0.f, next );
					const float applied = next - linImpulseNs[i];
					linImpulseNs[i] = next;
					if ( applied != 0.f )
						joint_math::applyPointImpulse( a, b, raM, rbM, -axes[i] * applied );
				}
			}
		}

		// Angular DOFs.
		if ( allAngLocked ) {
			if ( angBlock.valid ) {
				const V3 rhs = -( ( b.angVelRadS - a.angVelRadS ) + angBlockBias + angularGamma * angImpulseNms );
				const V3 dAng = angBlock.solve( rhs );
				angImpulseNms += dAng;
				joint_math::applyAngularImpulseBA( a, b, dAng );
			}
		} else {
			for ( int i = 0; i < 3; ++i ) {
				if ( angMotorRows[i].active ) {
					const float wRel = simd_dot( axes[i], b.angVelRadS - a.angVelRadS );
					float lam = angMotorImpulseNms[i];
					const float dLam = angMotorRows[i].solveDelta( wRel, lam );
					angMotorImpulseNms[i] = lam;
					if ( dLam != 0.f )
						joint_math::applyAngularImpulseBA( a, b, axes[i] * dLam );
				}
				if ( angLimitState[i] != 0 && angEffMass[i] > 0.f ) {
					const float wRel = simd_dot( axes[i], b.angVelRadS - a.angVelRadS );
					const float delta = -angEffMass[i] * ( wRel + angBias[i] + angularGamma * angImpulseNms[i] );
					float next = angImpulseNms[i] + delta;
					if ( angLimitState[i] == -1 )
						next = std::max( 0.f, next );
					else if ( angLimitState[i] == 1 )
						next = std::min( 0.f, next );
					const float applied = next - angImpulseNms[i];
					angImpulseNms[i] = next;
					if ( applied != 0.f )
						joint_math::applyAngularImpulseBA( a, b, axes[i] * applied );
				}
			}
		}
	}

	bool checkBreak( float dt ) noexcept {
		if ( broken )
			return true;
		auto clearOnBreak = [&]() noexcept {
			broken = true;
			clearImpulses();
		};
		if ( breakForceN > 0.f || breakImpulseNs > 0.f ) {
			const V3 linVec = includeMotorInBreak ? ( linImpulseNs + linMotorImpulseNs ) : linImpulseNs;
			const float linMag = simd_length( linVec );
			if ( ( breakForceN > 0.f && dt > 0.f && linMag > breakForceN * dt ) ||
				 ( breakImpulseNs > 0.f && linMag > breakImpulseNs ) ) {
				clearOnBreak();
				return true;
			}
		}
		if ( breakTorqueNm > 0.f || breakAngularImpulseNms > 0.f ) {
			const V3 angVec = includeMotorInBreak ? ( angImpulseNms + angMotorImpulseNms ) : angImpulseNms;
			const float angMag = simd_length( angVec );
			if ( ( breakTorqueNm > 0.f && dt > 0.f && angMag > breakTorqueNm * dt ) ||
				 ( breakAngularImpulseNms > 0.f && angMag > breakAngularImpulseNms ) ) {
				clearOnBreak();
				return true;
			}
		}
		return false;
	}
};

} // namespace engine::physics::rigid
