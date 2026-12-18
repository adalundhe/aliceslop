#pragma once
// ExactIslandAndSymplecticSolver.hpp — Wave A2 High-Precision Rigid Dynamics:
//   1. Exponential-Map Implicit Midpoint Gyroscopic Integrator on SO(3):
//      Solves Newton-Raphson residual:
//        F(w_{n+1}) = I * w_{n+1} - I * w_n + dt * (w_mid x (I * w_mid)) - dt * tau = 0
//      with w_mid = 0.5 * (w_n + w_{n+1}) and exact quaternion exponential map:
//        q_{n+1} = q_n (x) exp(0.5 * dt * w_mid).
//      Provably conserves rotational kinetic energy T = 0.5 * w^T I w and angular
//      momentum magnitude ||L|| = ||I w|| while reproducing exact Dzhanibekov /
//      intermediate-axis tennis-racket flips.
//   2. Exact Direct Pivoted Block-LDL^T / Active-Set Projected-Newton LCP Sub-Solver:
//      For critical islands up to 64 constraints (up to 192 scalar rows):
//        - Assembles exact Delassus matrix A = J M^{-1} J^T + Sigma in FP64
//        - Symmetric diagonal-pivoted LDL^T factorization on the active set
//        - True Euclidean circular Coulomb friction cone (||lambda_t||_2 <= mu * lambda_n)
//          with exact 2x2 Delassus block proximal-Newton updates for slipping contacts
//        - Baumgarte-free direct split-impulse position projection via pivoted LDL^T
//      Zero steady-state heap allocations inside solveIsland() and stepIsland().

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/ExactIslandAndSymplecticSolver.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <span>
#include <string_view>

namespace engine::physics::frontier {

// ============================================================================
// Strict Mirrored Engine Configuration
// Mirrored at: Engine/Config/Physics/FrontierNext/exact_island_and_symplectic_solver_config.json
// ============================================================================
struct ExactIslandAndSymplecticSolverConfig {
	uint32_t maxIslandBodies = kExactIslandMaxBodies;
	uint32_t maxIslandConstraints = kExactIslandMaxConstraints;
	uint32_t gyroMaxNewtonIterations = 8u;
	double gyroNewtonTolerance = 1.0e-12;
	uint32_t activeSetMaxIterations = 64u;
	uint32_t frictionPolishIterations = 16u;
	double lcpResidualTolerance = 1.0e-9;
	double delassusRegularizationRel = 1.0e-10;
	double delassusRegularizationAbs = 1.0e-12;
	double pivotToleranceRel = 1.0e-13;
	double penetrationSlopM = 0.0001;
	double splitImpulseBias = 0.85;
	double maxSplitPositionCorrectionM = 0.05;
	double restitutionVelocityThresholdMps = 1.0;
	double gravityMps2 = -9.80665;
	double speculativeMarginM = 0.002;
	bool enableCircularFrictionCone = true;
	bool enableSplitImpulseProjection = true;
	bool enableImplicitMidpointGyro = true;
	bool rejectNonConvergedCommit = true;

	[[nodiscard]] static engine::core::ConfigResult<ExactIslandAndSymplecticSolverConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ExactIslandAndSymplecticSolverConfig c{};
		c.maxIslandBodies = r.requireUint( "max_island_bodies", 1u, kExactIslandMaxBodies );
		c.maxIslandConstraints = r.requireUint( "max_island_constraints", 1u, kExactIslandMaxConstraints );
		c.gyroMaxNewtonIterations = r.requireUint( "gyro_max_newton_iterations", 1u, 64u );
		c.gyroNewtonTolerance = r.requireDouble( "gyro_newton_tolerance", 1.0e-15, 1.0e-3 );
		c.activeSetMaxIterations = r.requireUint( "active_set_max_iterations", 1u, 512u );
		c.frictionPolishIterations = r.requireUint( "friction_polish_iterations", 0u, 256u );
		c.lcpResidualTolerance = r.requireDouble( "lcp_residual_tolerance", 1.0e-14, 1.0e-2 );
		c.delassusRegularizationRel = r.requireDouble( "delassus_regularization_rel", 1.0e-14, 1.0e-3 );
		c.delassusRegularizationAbs = r.requireDouble( "delassus_regularization_abs", 1.0e-15, 1.0e-4 );
		c.pivotToleranceRel = r.requireDouble( "pivot_tolerance_rel", 1.0e-16, 1.0e-5 );
		c.penetrationSlopM = r.requireDouble( "penetration_slop_m", 0.0, 0.05 );
		c.splitImpulseBias = r.requireDouble( "split_impulse_bias", 0.0, 1.0 );
		c.maxSplitPositionCorrectionM = r.requireDouble( "max_split_position_correction_m", 1.0e-4, 1.0 );
		c.restitutionVelocityThresholdMps = r.requireDouble( "restitution_velocity_threshold_mps", 0.0, 100.0 );
		c.gravityMps2 = r.requireDouble( "gravity_mps2", -100.0, 100.0 );
		c.speculativeMarginM = r.requireDouble( "speculative_margin_m", 0.0, 0.5 );
		c.enableCircularFrictionCone = r.requireBool( "enable_circular_friction_cone" );
		c.enableSplitImpulseProjection = r.requireBool( "enable_split_impulse_projection" );
		c.enableImplicitMidpointGyro = r.requireBool( "enable_implicit_midpoint_gyro" );
		if ( obj.contains( "reject_non_converged_commit" ) ) {
			c.rejectNonConvergedCommit = r.requireBool( "reject_non_converged_commit" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ExactIslandAndSymplecticSolverConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<ExactIslandAndSymplecticSolverConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ExactIslandAndSymplecticSolverConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ExactIslandAndSymplecticSolverConfig>(
			"Physics/FrontierNext/ExactIslandAndSymplecticSolver" );
	}
};

enum class ExactIslandStatus : uint8_t {
	Ok = 0u,
	InvalidInput = 1u,
	BodyCapacityExceeded = 2u,
	ConstraintCapacityExceeded = 3u,
	ScalarRowCapacityExceeded = 4u,
	DidNotConverge = 5u,
};

struct ExactIslandStepResult {
	ExactIslandStatus status = ExactIslandStatus::Ok;
	ExactIslandSolveMetrics metrics{};
	uint32_t requiredBodies = 0u;
	uint32_t requiredConstraints = 0u;
	uint32_t requiredScalarRows = 0u;
	bool stateCommitted = false;

	[[nodiscard]] constexpr bool ok() const noexcept { return status == ExactIslandStatus::Ok; }
};

// ============================================================================
// FP64 Linear Algebra & SO(3) Lie Group Primitives (Zero Allocations)
// ============================================================================
struct Vec3d {
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;

	[[nodiscard]] constexpr double operator[]( uint32_t i ) const noexcept {
		return ( i == 0u ) ? x : ( ( i == 1u ) ? y : z );
	}
	[[nodiscard]] constexpr double& operator[]( uint32_t i ) noexcept {
		return ( i == 0u ) ? x : ( ( i == 1u ) ? y : z );
	}
	[[nodiscard]] constexpr Vec3d operator+( const Vec3d& o ) const noexcept {
		return Vec3d{ x + o.x, y + o.y, z + o.z };
	}
	[[nodiscard]] constexpr Vec3d operator-( const Vec3d& o ) const noexcept {
		return Vec3d{ x - o.x, y - o.y, z - o.z };
	}
	[[nodiscard]] constexpr Vec3d operator-() const noexcept { return Vec3d{ -x, -y, -z }; }
	[[nodiscard]] constexpr Vec3d operator*( double s ) const noexcept { return Vec3d{ x * s, y * s, z * s }; }
	constexpr Vec3d& operator+=( const Vec3d& o ) noexcept {
		x += o.x;
		y += o.y;
		z += o.z;
		return *this;
	}
	constexpr Vec3d& operator-=( const Vec3d& o ) noexcept {
		x -= o.x;
		y -= o.y;
		z -= o.z;
		return *this;
	}
};

[[nodiscard]] constexpr Vec3d operator*( double s, const Vec3d& v ) noexcept {
	return Vec3d{ s * v.x, s * v.y, s * v.z };
}

[[nodiscard]] constexpr double dot( const Vec3d& a, const Vec3d& b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] constexpr Vec3d cross( const Vec3d& a, const Vec3d& b ) noexcept {
	return Vec3d{
		a.y * b.z - a.z * b.y,
		a.z * b.x - a.x * b.z,
		a.x * b.y - a.y * b.x,
	};
}

[[nodiscard]] inline double lengthSq( const Vec3d& v ) noexcept {
	return dot( v, v );
}

[[nodiscard]] inline double length( const Vec3d& v ) noexcept {
	return std::sqrt( lengthSq( v ) );
}

[[nodiscard]] inline Vec3d safeNormalize( const Vec3d& v, const Vec3d& fallback = Vec3d{ 0.0, 0.0, 1.0 } ) noexcept {
	const double lenSq = lengthSq( v );
	if ( lenSq <= 1.0e-30 ) {
		return fallback;
	}
	const double invLen = 1.0 / std::sqrt( lenSq );
	return v * invLen;
}

// Unit quaternion (x, y, z, w) representing SO(3).
struct Quatd {
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;
	double w = 1.0;

	[[nodiscard]] static constexpr Quatd identity() noexcept { return Quatd{ 0.0, 0.0, 0.0, 1.0 }; }
};

[[nodiscard]] inline Quatd quatNormalize( const Quatd& q ) noexcept {
	const double lenSq = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( lenSq <= 1.0e-30 ) {
		return Quatd::identity();
	}
	const double invLen = 1.0 / std::sqrt( lenSq );
	return Quatd{ q.x * invLen, q.y * invLen, q.z * invLen, q.w * invLen };
}

[[nodiscard]] constexpr Quatd quatConjugate( const Quatd& q ) noexcept {
	return Quatd{ -q.x, -q.y, -q.z, q.w };
}

[[nodiscard]] constexpr Quatd quatMul( const Quatd& a, const Quatd& b ) noexcept {
	return Quatd{
		a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
		a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
		a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
		a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
	};
}

// Exact quaternion exponential map exp(halfAngleVec) where halfAngleVec = 0.5 * dt * omega.
// Singularity-free at ||v|| -> 0 using degree-6 Taylor expansion of sinc(theta) = sin(theta)/theta.
[[nodiscard]] inline Quatd quatExp( const Vec3d& halfAngleVec ) noexcept {
	const double thetaSq = lengthSq( halfAngleVec );
	double sincVal = 1.0;
	double cosVal = 1.0;
	if ( thetaSq < 1.0e-8 ) {
		sincVal = 1.0 - thetaSq * ( ( 1.0 / 6.0 ) - thetaSq * ( ( 1.0 / 120.0 ) - thetaSq * ( 1.0 / 5040.0 ) ) );
		cosVal = 1.0 - thetaSq * ( 0.5 - thetaSq * ( ( 1.0 / 24.0 ) - thetaSq * ( 1.0 / 720.0 ) ) );
	} else {
		const double theta = std::sqrt( thetaSq );
		sincVal = std::sin( theta ) / theta;
		cosVal = std::cos( theta );
	}
	return Quatd{
		halfAngleVec.x * sincVal,
		halfAngleVec.y * sincVal,
		halfAngleVec.z * sincVal,
		cosVal,
	};
}

[[nodiscard]] inline Vec3d quatRotate( const Quatd& q, const Vec3d& v ) noexcept {
	const Vec3d u{ q.x, q.y, q.z };
	const Vec3d t = 2.0 * cross( u, v );
	return v + q.w * t + cross( u, t );
}

[[nodiscard]] inline Vec3d quatRotateInv( const Quatd& q, const Vec3d& v ) noexcept {
	return quatRotate( quatConjugate( q ), v );
}

// Row-major 3x3 FP64 matrix.
struct Mat3d {
	double m[3][3]{ { 0.0, 0.0, 0.0 }, { 0.0, 0.0, 0.0 }, { 0.0, 0.0, 0.0 } };

	[[nodiscard]] static constexpr Mat3d zero() noexcept { return Mat3d{}; }
	[[nodiscard]] static constexpr Mat3d identity() noexcept {
		Mat3d out{};
		out.m[0][0] = 1.0;
		out.m[1][1] = 1.0;
		out.m[2][2] = 1.0;
		return out;
	}
	[[nodiscard]] static constexpr Mat3d diagonal( const Vec3d& d ) noexcept {
		Mat3d out{};
		out.m[0][0] = d.x;
		out.m[1][1] = d.y;
		out.m[2][2] = d.z;
		return out;
	}
	[[nodiscard]] Vec3d col( uint32_t c ) const noexcept {
		return Vec3d{ m[0][c], m[1][c], m[2][c] };
	}
};

[[nodiscard]] inline Vec3d matMulVec( const Mat3d& A, const Vec3d& v ) noexcept {
	return Vec3d{
		A.m[0][0] * v.x + A.m[0][1] * v.y + A.m[0][2] * v.z,
		A.m[1][0] * v.x + A.m[1][1] * v.y + A.m[1][2] * v.z,
		A.m[2][0] * v.x + A.m[2][1] * v.y + A.m[2][2] * v.z,
	};
}

[[nodiscard]] inline Mat3d matTranspose( const Mat3d& A ) noexcept {
	Mat3d T{};
	for ( uint32_t r = 0u; r < 3u; ++r ) {
		for ( uint32_t c = 0u; c < 3u; ++c ) {
			T.m[r][c] = A.m[c][r];
		}
	}
	return T;
}

[[nodiscard]] inline Mat3d matMul( const Mat3d& A, const Mat3d& B ) noexcept {
	Mat3d C{};
	for ( uint32_t r = 0u; r < 3u; ++r ) {
		for ( uint32_t c = 0u; c < 3u; ++c ) {
			C.m[r][c] = A.m[r][0] * B.m[0][c] + A.m[r][1] * B.m[1][c] + A.m[r][2] * B.m[2][c];
		}
	}
	return C;
}

[[nodiscard]] inline Mat3d quatToMat3( const Quatd& q ) noexcept {
	const double xx = q.x * q.x;
	const double yy = q.y * q.y;
	const double zz = q.z * q.z;
	const double xy = q.x * q.y;
	const double xz = q.x * q.z;
	const double yz = q.y * q.z;
	const double wx = q.w * q.x;
	const double wy = q.w * q.y;
	const double wz = q.w * q.z;
	Mat3d R{};
	R.m[0][0] = 1.0 - 2.0 * ( yy + zz );
	R.m[0][1] = 2.0 * ( xy - wz );
	R.m[0][2] = 2.0 * ( xz + wy );
	R.m[1][0] = 2.0 * ( xy + wz );
	R.m[1][1] = 1.0 - 2.0 * ( xx + zz );
	R.m[1][2] = 2.0 * ( yz - wx );
	R.m[2][0] = 2.0 * ( xz - wy );
	R.m[2][1] = 2.0 * ( yz + wx );
	R.m[2][2] = 1.0 - 2.0 * ( xx + yy );
	return R;
}

// Branch-free FP64 Duff et al. 2017 Pixar orthonormal basis.
inline void buildOrthonormalBasisD( const Vec3d& n, Vec3d& outT1, Vec3d& outT2 ) noexcept {
	const double sign = std::copysign( 1.0, n.z );
	const double a = -1.0 / ( sign + n.z );
	const double b = n.x * n.y * a;
	outT1 = Vec3d{ 1.0 + sign * n.x * n.x * a, sign * b, -sign * n.x };
	outT2 = Vec3d{ b, sign + n.y * n.y * a, -n.y };
}

[[nodiscard]] inline bool solveLinear3x3D( const double A[3][3], const double b[3], double x[3] ) noexcept {
	double M[3][4]{};
	for ( uint32_t r = 0u; r < 3u; ++r ) {
		M[r][0] = A[r][0];
		M[r][1] = A[r][1];
		M[r][2] = A[r][2];
		M[r][3] = b[r];
	}
	for ( uint32_t col = 0u; col < 3u; ++col ) {
		uint32_t piv = col;
		double maxAbs = std::abs( M[col][col] );
		for ( uint32_t r = col + 1u; r < 3u; ++r ) {
			const double a = std::abs( M[r][col] );
			if ( a > maxAbs ) {
				maxAbs = a;
				piv = r;
			}
		}
		if ( maxAbs < 1.0e-22 ) {
			return false;
		}
		if ( piv != col ) {
			for ( uint32_t k = col; k < 4u; ++k ) {
				std::swap( M[col][k], M[piv][k] );
			}
		}
		const double invP = 1.0 / M[col][col];
		for ( uint32_t r = col + 1u; r < 3u; ++r ) {
			const double f = M[r][col] * invP;
			for ( uint32_t k = col + 1u; k < 4u; ++k ) {
				M[r][k] -= f * M[col][k];
			}
		}
	}
	for ( int r = 2; r >= 0; --r ) {
		const uint32_t ur = static_cast<uint32_t>( r );
		double s = M[ur][3];
		for ( uint32_t k = ur + 1u; k < 3u; ++k ) {
			s -= M[ur][k] * x[k];
		}
		x[ur] = s / M[ur][ur];
	}
	return true;
}

// ============================================================================
// High-Precision Rigid Body & Constraint Descriptors
// ============================================================================
struct ExactRigidBody {
	uint64_t bodyId = 0u;
	Vec3d positionM{};
	Quatd orientation = Quatd::identity();
	Vec3d linearVelocityMps{};
	Vec3d angularVelocityWorldRadS{};
	double massKg = 1.0;
	double invMass = 1.0;
	Vec3d localInertiaDiag{ 1.0, 1.0, 1.0 };
	Mat3d localInertia = Mat3d::identity();
	Mat3d localInvInertia = Mat3d::identity();
	Vec3d halfExtentsM{ 0.5, 0.5, 0.5 };
	ExactShapeKind shapeKind = ExactShapeBox;
	double friction = 0.6;
	double restitution = 0.0;
	bool isStatic = false;

	[[nodiscard]] static ExactRigidBody makeBox( uint64_t id,
												 const Vec3d& posM,
												 const Vec3d& halfExtM,
												 double mass,
												 double mu = 0.6,
												 double restit = 0.0,
												 bool staticBody = false ) noexcept {
		ExactRigidBody b{};
		b.bodyId = id;
		b.positionM = posM;
		b.halfExtentsM = halfExtM;
		b.shapeKind = ExactShapeBox;
		b.friction = mu;
		b.restitution = restit;
		b.isStatic = staticBody || ( mass <= 0.0 );
		if ( b.isStatic ) {
			b.massKg = 0.0;
			b.invMass = 0.0;
			b.localInertiaDiag = Vec3d{};
			b.localInertia = Mat3d::zero();
			b.localInvInertia = Mat3d::zero();
		} else {
			b.massKg = mass;
			b.invMass = 1.0 / mass;
			const double sx = 2.0 * halfExtM.x;
			const double sy = 2.0 * halfExtM.y;
			const double sz = 2.0 * halfExtM.z;
			const double ix = ( 1.0 / 12.0 ) * mass * ( sy * sy + sz * sz );
			const double iy = ( 1.0 / 12.0 ) * mass * ( sx * sx + sz * sz );
			const double iz = ( 1.0 / 12.0 ) * mass * ( sx * sx + sy * sy );
			b.localInertiaDiag = Vec3d{ ix, iy, iz };
			b.localInertia = Mat3d::diagonal( b.localInertiaDiag );
			b.localInvInertia = Mat3d::diagonal( Vec3d{ 1.0 / ix, 1.0 / iy, 1.0 / iz } );
		}
		return b;
	}

	[[nodiscard]] static ExactRigidBody makeSphere( uint64_t id,
													const Vec3d& posM,
													double radiusM,
													double mass,
													double mu = 0.6,
													double restit = 0.0,
													bool staticBody = false ) noexcept {
		ExactRigidBody b{};
		b.bodyId = id;
		b.positionM = posM;
		b.halfExtentsM = Vec3d{ radiusM, radiusM, radiusM };
		b.shapeKind = ExactShapeSphere;
		b.friction = mu;
		b.restitution = restit;
		b.isStatic = staticBody || ( mass <= 0.0 );
		if ( b.isStatic ) {
			b.massKg = 0.0;
			b.invMass = 0.0;
			b.localInertiaDiag = Vec3d{};
			b.localInertia = Mat3d::zero();
			b.localInvInertia = Mat3d::zero();
		} else {
			b.massKg = mass;
			b.invMass = 1.0 / mass;
			const double iSphere = 0.4 * mass * radiusM * radiusM;
			b.localInertiaDiag = Vec3d{ iSphere, iSphere, iSphere };
			b.localInertia = Mat3d::diagonal( b.localInertiaDiag );
			b.localInvInertia = Mat3d::diagonal( Vec3d{ 1.0 / iSphere, 1.0 / iSphere, 1.0 / iSphere } );
		}
		return b;
	}

	[[nodiscard]] static ExactRigidBody makeAsymmetricGyroBody( uint64_t id,
																double mass,
																const Vec3d& principalInertiaDiag,
																const Vec3d& initialBodyOmegaRadS ) noexcept {
		ExactRigidBody b{};
		b.bodyId = id;
		b.massKg = mass;
		b.invMass = ( mass > 0.0 ) ? ( 1.0 / mass ) : 0.0;
		b.isStatic = ( mass <= 0.0 );
		b.orientation = Quatd::identity();
		b.angularVelocityWorldRadS = initialBodyOmegaRadS;
		b.localInertiaDiag = principalInertiaDiag;
		b.localInertia = Mat3d::diagonal( principalInertiaDiag );
		b.localInvInertia = Mat3d::diagonal( Vec3d{
			( principalInertiaDiag.x > 0.0 ) ? ( 1.0 / principalInertiaDiag.x ) : 0.0,
			( principalInertiaDiag.y > 0.0 ) ? ( 1.0 / principalInertiaDiag.y ) : 0.0,
			( principalInertiaDiag.z > 0.0 ) ? ( 1.0 / principalInertiaDiag.z ) : 0.0,
		} );
		return b;
	}

	[[nodiscard]] Vec3d bodyAngularVelocity() const noexcept {
		return quatRotateInv( orientation, angularVelocityWorldRadS );
	}

	[[nodiscard]] Mat3d worldInvInertia() const noexcept {
		if ( isStatic || invMass <= 0.0 ) {
			return Mat3d::zero();
		}
		const Mat3d R = quatToMat3( orientation );
		return matMul( matMul( R, localInvInertia ), matTranspose( R ) );
	}

	[[nodiscard]] double rotationalKineticEnergyJ() const noexcept {
		const Vec3d wb = bodyAngularVelocity();
		const Vec3d lb = matMulVec( localInertia, wb );
		return 0.5 * dot( wb, lb );
	}

	[[nodiscard]] Vec3d angularMomentumBody() const noexcept {
		return matMulVec( localInertia, bodyAngularVelocity() );
	}

	[[nodiscard]] Vec3d angularMomentumWorld() const noexcept {
		return quatRotate( orientation, angularMomentumBody() );
	}

	[[nodiscard]] ExactSymplecticBodySnapshot toSnapshot() const noexcept {
		ExactSymplecticBodySnapshot s{};
		const double boundR =
			( shapeKind == ExactShapeSphere ) ? halfExtentsM.x : length( halfExtentsM );
		s.posAndRadiusM = simd_make_float4( static_cast<float>( positionM.x ), static_cast<float>( positionM.y ),
											static_cast<float>( positionM.z ), static_cast<float>( boundR ) );
		s.quatXyzw = simd_make_float4( static_cast<float>( orientation.x ), static_cast<float>( orientation.y ),
									   static_cast<float>( orientation.z ), static_cast<float>( orientation.w ) );
		s.velAndInvMass =
			simd_make_float4( static_cast<float>( linearVelocityMps.x ), static_cast<float>( linearVelocityMps.y ),
							  static_cast<float>( linearVelocityMps.z ), static_cast<float>( invMass ) );
		s.angVelAndFriction = simd_make_float4( static_cast<float>( angularVelocityWorldRadS.x ),
												static_cast<float>( angularVelocityWorldRadS.y ),
												static_cast<float>( angularVelocityWorldRadS.z ),
												static_cast<float>( friction ) );
		s.localInertiaAndRestit = simd_make_float4( static_cast<float>( localInertiaDiag.x ),
													static_cast<float>( localInertiaDiag.y ),
													static_cast<float>( localInertiaDiag.z ),
													static_cast<float>( restitution ) );
		return s;
	}
};

struct ExactIslandConstraint {
	ExactConstraintKind kind = ExactConstraintContact;
	uint32_t bodyA = 0u;
	uint32_t bodyB = kExactStaticBodyIndex;
	Vec3d pointWorldM{};
	Vec3d normal{ 0.0, 0.0, 1.0 }; // Unit axis/normal from bodyB into bodyA
	double penetrationM = 0.0;     // Contact: > 0 penetrating, < 0 separated; Bilateral: signed position error
	double friction = 0.5;
	double restitution = 0.0;
	double compliance = 0.0;
	double minImpulse = -1.0e30; // For bilateral constraints
	double maxImpulse = +1.0e30; // For bilateral constraints
	double targetVelocity = 0.0; // Desired relative velocity along constraint axis

	// Solved outputs populated by solveIsland():
	Vec3d tangent1{};
	Vec3d tangent2{};
	double normalImpulse = 0.0;
	double tangentImpulse1 = 0.0;
	double tangentImpulse2 = 0.0;
	double splitPositionImpulse = 0.0;
};

struct GyroStepReport {
	uint32_t newtonIterations = 0u;
	bool converged = false;
	double residualNorm = 0.0;
	double kineticEnergyBeforeJ = 0.0;
	double kineticEnergyAfterJ = 0.0;
	double angMomMagBefore = 0.0;
	double angMomMagAfter = 0.0;
};

// ============================================================================
// Internal Fixed-Capacity Zero-Allocation Workspace
// ============================================================================
namespace exact_internal {

struct ScalarRow {
	uint32_t constraintIdx = 0u;
	uint32_t bodyA = kExactStaticBodyIndex;
	uint32_t bodyB = kExactStaticBodyIndex;
	uint8_t rowRole = 0u; // 0 = bilateral, 1 = contact normal, 2 = tangent1, 3 = tangent2
	Vec3d jvA{};
	Vec3d jwA{};
	Vec3d jvB{};
	Vec3d jwB{};
	Vec3d wvA{};
	Vec3d wwA{};
	Vec3d wvB{};
	Vec3d wwB{};
	double minLambda = -1.0e30;
	double maxLambda = +1.0e30;
};

struct ExactIslandScratch {
	std::array<Mat3d, kExactIslandMaxBodies> worldInvI{};
	std::array<ScalarRow, kExactIslandMaxScalarRows> rows{};
	std::array<uint32_t, kExactIslandMaxConstraints> rowNormal{};
	std::array<uint32_t, kExactIslandMaxConstraints> rowTan1{};
	std::array<uint32_t, kExactIslandMaxConstraints> rowTan2{};
	std::array<uint8_t, kExactIslandMaxConstraints> normalActive{};
	std::array<uint8_t, kExactIslandMaxConstraints> tangentStick{};
	std::array<int8_t, kExactIslandMaxConstraints> bilateralClamp{}; // 0=free, -1=at min, +1=at max

	// Full Delassus matrix A (R x R) and pivoted LDL^T workspace (na x na).
	std::array<std::array<double, kExactIslandMaxScalarRows>, kExactIslandMaxScalarRows> delassusA{};
	std::array<std::array<double, kExactIslandMaxScalarRows>, kExactIslandMaxScalarRows> factorL{};
	std::array<double, kExactIslandMaxScalarRows> diagD{};
	std::array<uint32_t, kExactIslandMaxScalarRows> perm{};
	std::array<uint32_t, kExactIslandMaxScalarRows> activeList{};
	std::array<uint8_t, kExactIslandMaxScalarRows> inActiveSet{};
	std::array<double, kExactIslandMaxScalarRows> freeVelB{};
	std::array<double, kExactIslandMaxScalarRows> lambda{};
	std::array<double, kExactIslandMaxScalarRows> bestLambda{};
	std::array<double, kExactIslandMaxScalarRows> rhsSub{};
	std::array<double, kExactIslandMaxScalarRows> solSub{};
	std::array<double, kExactIslandMaxScalarRows> yTemp{};
	std::array<double, kExactIslandMaxScalarRows> zTemp{};
	std::array<double, kExactIslandMaxScalarRows> xPerm{};

	// Split-impulse position projection sub-problem (<= 64 normal + bilateral rows).
	std::array<uint32_t, kExactIslandMaxConstraints> posRowIndices{};
	std::array<uint8_t, kExactIslandMaxConstraints> posRowIsUnilateral{};
	std::array<uint8_t, kExactIslandMaxConstraints> posActive{};
	std::array<double, kExactIslandMaxConstraints> posErrorTarget{};
	std::array<double, kExactIslandMaxConstraints> posLambda{};
	std::array<Vec3d, kExactIslandMaxBodies> posDeltaP{};
	std::array<Vec3d, kExactIslandMaxBodies> posDeltaTheta{};

	// Preallocated contact array for stepIsland() (0 steady-state allocations).
	std::array<ExactIslandConstraint, kExactIslandMaxConstraints> generatedConstraints{};

	// Assembled normalized constraint frames held until commit (prevents partial writes on rejected solves).
	std::array<Vec3d, kExactIslandMaxConstraints> assembledNormal{};
	std::array<Vec3d, kExactIslandMaxConstraints> assembledTan1{};
	std::array<Vec3d, kExactIslandMaxConstraints> assembledTan2{};

	// Saved pre-step velocities for zero-allocation atomic rollback on non-convergence in stepIsland().
	std::array<Vec3d, kExactIslandMaxBodies> savedLinVel{};
	std::array<Vec3d, kExactIslandMaxBodies> savedAngVel{};
};

// Symmetric diagonal-pivoted LDL^T solver for SPSD/SPD n x n systems:
//   P * M * P^T = L * D * L^T
// Completely zero-allocation; handles rank deficiency (redundant coplanar box corners)
// gracefully via minimum-norm zero-pivot skip.
inline void solveSymmetricPivotedLdlT(
	uint32_t n,
	std::array<std::array<double, kExactIslandMaxScalarRows>, kExactIslandMaxScalarRows>& workA,
	const std::array<double, kExactIslandMaxScalarRows>& rhs,
	double pivotToleranceRel,
	std::array<double, kExactIslandMaxScalarRows>& diagD,
	std::array<uint32_t, kExactIslandMaxScalarRows>& perm,
	std::array<double, kExactIslandMaxScalarRows>& yTemp,
	std::array<double, kExactIslandMaxScalarRows>& zTemp,
	std::array<double, kExactIslandMaxScalarRows>& xPerm,
	std::array<double, kExactIslandMaxScalarRows>& outX ) noexcept {
	if ( n == 0u ) {
		return;
	}
	double maxInitialDiag = 0.0;
	for ( uint32_t i = 0u; i < n; ++i ) {
		perm[i] = i;
		if ( workA[i][i] > maxInitialDiag ) {
			maxInitialDiag = workA[i][i];
		}
	}
	const double pivotFloor = std::max( 1.0e-22, pivotToleranceRel * maxInitialDiag );

	for ( uint32_t k = 0u; k < n; ++k ) {
		uint32_t piv = k;
		double maxDiag = workA[k][k];
		for ( uint32_t i = k + 1u; i < n; ++i ) {
			if ( workA[i][i] > maxDiag ) {
				maxDiag = workA[i][i];
				piv = i;
			}
		}
		if ( piv != k ) {
			std::swap( perm[k], perm[piv] );
			for ( uint32_t c = 0u; c < n; ++c ) {
				std::swap( workA[k][c], workA[piv][c] );
			}
			for ( uint32_t r = 0u; r < n; ++r ) {
				std::swap( workA[r][k], workA[r][piv] );
			}
		}
		const double d = workA[k][k];
		if ( d <= pivotFloor ) {
			diagD[k] = 0.0;
			for ( uint32_t i = k + 1u; i < n; ++i ) {
				workA[i][k] = 0.0;
			}
			continue;
		}
		diagD[k] = d;
		const double invD = 1.0 / d;
		for ( uint32_t i = k + 1u; i < n; ++i ) {
			workA[i][k] *= invD;
		}
		for ( uint32_t i = k + 1u; i < n; ++i ) {
			const double dLik = d * workA[i][k];
			for ( uint32_t j = k + 1u; j <= i; ++j ) {
				const double val = workA[i][j] - dLik * workA[j][k];
				workA[i][j] = val;
				workA[j][i] = val;
			}
		}
	}

	// Forward substitution: L * y = P * rhs
	for ( uint32_t i = 0u; i < n; ++i ) {
		double sum = rhs[perm[i]];
		for ( uint32_t j = 0u; j < i; ++j ) {
			sum -= workA[i][j] * yTemp[j];
		}
		yTemp[i] = sum;
	}

	// Diagonal solve: D * z = y
	for ( uint32_t i = 0u; i < n; ++i ) {
		zTemp[i] = ( diagD[i] > 0.0 ) ? ( yTemp[i] / diagD[i] ) : 0.0;
	}

	// Backward substitution: L^T * xPerm = z
	for ( int i = static_cast<int>( n ) - 1; i >= 0; --i ) {
		const uint32_t ui = static_cast<uint32_t>( i );
		double sum = zTemp[ui];
		for ( uint32_t j = ui + 1u; j < n; ++j ) {
			sum -= workA[j][ui] * xPerm[j];
		}
		xPerm[ui] = sum;
	}

	// Un-permute: outX = P^T * xPerm
	for ( uint32_t i = 0u; i < n; ++i ) {
		outX[perm[i]] = xPerm[i];
	}
}

// Sutherland-Hodgman polygon clip against half-space dot(p - planeOrigin, planeNormal) <= planeExtent.
inline uint32_t clipPolygonAgainstPlaneD( const Vec3d* inVerts,
										  uint32_t inCount,
										  Vec3d* outVerts,
										  const Vec3d& planeOrigin,
										  const Vec3d& planeNormal,
										  double planeExtent ) noexcept {
	if ( inCount == 0u ) {
		return 0u;
	}
	uint32_t outCount = 0u;
	Vec3d prev = inVerts[inCount - 1u];
	double prevDist = dot( prev - planeOrigin, planeNormal ) - planeExtent;
	for ( uint32_t i = 0u; i < inCount; ++i ) {
		const Vec3d curr = inVerts[i];
		const double currDist = dot( curr - planeOrigin, planeNormal ) - planeExtent;
		const bool prevInside = ( prevDist <= 1.0e-12 );
		const bool currInside = ( currDist <= 1.0e-12 );
		if ( currInside != prevInside ) {
			const double denom = prevDist - currDist;
			const double t = ( std::abs( denom ) > 1.0e-15 ) ? std::clamp( prevDist / denom, 0.0, 1.0 ) : 0.5;
			if ( outCount < 8u ) {
				outVerts[outCount++] = prev + t * ( curr - prev );
			}
		}
		if ( currInside && outCount < 8u ) {
			outVerts[outCount++] = curr;
		}
		prev = curr;
		prevDist = currDist;
	}
	return outCount;
}

inline void closestSegmentSegmentD( const Vec3d& p1,
									const Vec3d& q1,
									const Vec3d& p2,
									const Vec3d& q2,
									Vec3d& c1,
									Vec3d& c2 ) noexcept {
	const Vec3d d1 = q1 - p1;
	const Vec3d d2 = q2 - p2;
	const Vec3d r = p1 - p2;
	const double a = dot( d1, d1 );
	const double e = dot( d2, d2 );
	const double f = dot( d2, r );
	double s = 0.0;
	double t = 0.0;
	if ( a <= 1.0e-18 && e <= 1.0e-18 ) {
		c1 = p1;
		c2 = p2;
		return;
	}
	if ( a <= 1.0e-18 ) {
		t = std::clamp( f / e, 0.0, 1.0 );
	} else {
		const double c = dot( d1, r );
		if ( e <= 1.0e-18 ) {
			s = std::clamp( -c / a, 0.0, 1.0 );
		} else {
			const double b = dot( d1, d2 );
			const double denom = a * e - b * b;
			s = ( denom > 1.0e-18 ) ? std::clamp( ( b * f - c * e ) / denom, 0.0, 1.0 ) : 0.0;
			t = ( b * s + f ) / e;
			if ( t < 0.0 ) {
				t = 0.0;
				s = std::clamp( -c / a, 0.0, 1.0 );
			} else if ( t > 1.0 ) {
				t = 1.0;
				s = std::clamp( ( b - c ) / a, 0.0, 1.0 );
			}
		}
	}
	c1 = p1 + d1 * s;
	c2 = p2 + d2 * t;
}

} // namespace exact_internal

// ============================================================================
// ExactIslandAndSymplecticSolver
// ============================================================================
class ExactIslandAndSymplecticSolver {
	ExactIslandAndSymplecticSolverConfig cfg_{};
	std::unique_ptr<exact_internal::ExactIslandScratch> scratch_{};
	ExactIslandSolveMetrics lastMetrics_{};
	ExactIslandStepResult lastStepResult_{};

	[[nodiscard]] uint32_t effectiveMaxBodies() const noexcept {
		return std::min<uint32_t>( cfg_.maxIslandBodies, kExactIslandMaxBodies );
	}

	[[nodiscard]] uint32_t effectiveMaxConstraints() const noexcept {
		return std::min<uint32_t>( cfg_.maxIslandConstraints, kExactIslandMaxConstraints );
	}

	void emitGeneratedConstraint( const ExactIslandConstraint& c,
								  uint32_t& outCount,
								  uint32_t& totalNeeded,
								  uint32_t maxConstraintsCap ) const noexcept {
		if ( outCount < maxConstraintsCap ) {
			scratch_->generatedConstraints[outCount++] = c;
		}
		++totalNeeded;
	}

	// Solve only the body-frame implicit midpoint angular velocity equation:
	//   I * w_{n+1} - I * w_n + dt * (w_mid x I * w_mid) - dt * tau_body = 0
	[[nodiscard]] GyroStepReport solveBodyGyroVelocityMidpoint( const Mat3d& localI,
																const Vec3d& w0Body,
																const Vec3d& tauBody,
																double dt,
																Vec3d& outW1Body ) const noexcept {
		GyroStepReport rep{};
		const Vec3d L0 = matMulVec( localI, w0Body );
		rep.kineticEnergyBeforeJ = 0.5 * dot( w0Body, L0 );
		rep.angMomMagBefore = length( L0 );

		if ( dt <= 0.0 || !cfg_.enableImplicitMidpointGyro ) {
			outW1Body = w0Body;
			rep.converged = true;
			rep.kineticEnergyAfterJ = rep.kineticEnergyBeforeJ;
			rep.angMomMagAfter = rep.angMomMagBefore;
			return rep;
		}

		Vec3d w = w0Body;
		const double tolScale = std::max( 1.0, rep.angMomMagBefore );
		const double tolSq = ( cfg_.gyroNewtonTolerance * tolScale ) * ( cfg_.gyroNewtonTolerance * tolScale );

		for ( uint32_t iter = 0u; iter < cfg_.gyroMaxNewtonIterations; ++iter ) {
			rep.newtonIterations = iter + 1u;
			const Vec3d wm = 0.5 * ( w0Body + w );
			const Vec3d L = matMulVec( localI, w );
			const Vec3d Lm = matMulVec( localI, wm );
			const Vec3d wxL = cross( wm, Lm );

			const double F[3] = {
				L.x - L0.x + dt * ( wxL.x - tauBody.x ),
				L.y - L0.y + dt * ( wxL.y - tauBody.y ),
				L.z - L0.z + dt * ( wxL.z - tauBody.z ),
			};
			const double resSq = F[0] * F[0] + F[1] * F[1] + F[2] * F[2];
			rep.residualNorm = std::sqrt( resSq );
			if ( resSq <= tolSq ) {
				rep.converged = true;
				break;
			}

			// Exact analytical Jacobian: J = I + (dt / 2) * ([wm]_x * I - [Lm]_x)
			const double wSkew[3][3] = {
				{ 0.0, -wm.z, wm.y },
				{ wm.z, 0.0, -wm.x },
				{ -wm.y, wm.x, 0.0 },
			};
			const double lSkew[3][3] = {
				{ 0.0, -Lm.z, Lm.y },
				{ Lm.z, 0.0, -Lm.x },
				{ -Lm.y, Lm.x, 0.0 },
			};
			const double halfDt = 0.5 * dt;
			double J[3][3]{};
			for ( uint32_t r = 0u; r < 3u; ++r ) {
				for ( uint32_t c = 0u; c < 3u; ++c ) {
					const double wi = wSkew[r][0] * localI.m[0][c] + wSkew[r][1] * localI.m[1][c] +
									  wSkew[r][2] * localI.m[2][c];
					J[r][c] = localI.m[r][c] + halfDt * ( wi - lSkew[r][c] );
				}
			}
			const double negF[3] = { -F[0], -F[1], -F[2] };
			double dw[3]{};
			if ( !solveLinear3x3D( J, negF, dw ) ) {
				break;
			}
			w.x += dw[0];
			w.y += dw[1];
			w.z += dw[2];
		}

		// Final residual verification after last Newton update.
		if ( !rep.converged ) {
			const Vec3d wm = 0.5 * ( w0Body + w );
			const Vec3d L = matMulVec( localI, w );
			const Vec3d Lm = matMulVec( localI, wm );
			const Vec3d wxL = cross( wm, Lm );
			const Vec3d F = ( L - L0 ) + dt * ( wxL - tauBody );
			rep.residualNorm = length( F );
			rep.converged = ( lengthSq( F ) <= tolSq );
		}

		outW1Body = w;
		const Vec3d L1 = matMulVec( localI, w );
		rep.kineticEnergyAfterJ = 0.5 * dot( w, L1 );
		rep.angMomMagAfter = length( L1 );
		return rep;
	}

	void generateBodyGroundContacts( uint32_t bodyIdx,
									 const ExactRigidBody& b,
									 double groundZ,
									 double groundFriction,
									 double groundRestitution,
									 uint32_t& outCount,
									 uint32_t& totalNeeded,
									 uint32_t maxConstraintsCap ) const noexcept {
		if ( b.isStatic ) {
			return;
		}
		const double combinedMu = std::sqrt( std::max( 0.0, b.friction * groundFriction ) );
		const double combinedRest = std::max( b.restitution, groundRestitution );
		if ( b.shapeKind == ExactShapeSphere ) {
			const double bottomZ = b.positionM.z - b.halfExtentsM.x;
			const double sep = bottomZ - groundZ;
			if ( sep <= cfg_.speculativeMarginM ) {
				ExactIslandConstraint c{};
				c.kind = ExactConstraintContact;
				c.bodyA = bodyIdx;
				c.bodyB = kExactStaticBodyIndex;
				c.normal = Vec3d{ 0.0, 0.0, 1.0 };
				c.penetrationM = -sep;
				c.pointWorldM = Vec3d{ b.positionM.x, b.positionM.y, 0.5 * ( bottomZ + groundZ ) };
				c.friction = combinedMu;
				c.restitution = combinedRest;
				emitGeneratedConstraint( c, outCount, totalNeeded, maxConstraintsCap );
			}
			return;
		}

		// Box: test all 8 corners in world space, keep up to 4 deepest contacts within speculative margin.
		const Mat3d R = quatToMat3( b.orientation );
		const Vec3d ax = R.col( 0u ) * b.halfExtentsM.x;
		const Vec3d ay = R.col( 1u ) * b.halfExtentsM.y;
		const Vec3d az = R.col( 2u ) * b.halfExtentsM.z;

		std::array<Vec3d, 8> corners{};
		std::array<double, 8> seps{};
		uint32_t hitCount = 0u;
		for ( uint32_t mask = 0u; mask < 8u; ++mask ) {
			const double sx = ( ( mask & 1u ) != 0u ) ? 1.0 : -1.0;
			const double sy = ( ( mask & 2u ) != 0u ) ? 1.0 : -1.0;
			const double sz = ( ( mask & 4u ) != 0u ) ? 1.0 : -1.0;
			const Vec3d corner = b.positionM + sx * ax + sy * ay + sz * az;
			const double sep = corner.z - groundZ;
			if ( sep <= cfg_.speculativeMarginM ) {
				corners[hitCount] = corner;
				seps[hitCount] = sep;
				++hitCount;
			}
		}
		// Deterministic sort by deepest penetration first (ascending sep).
		for ( uint32_t i = 0u; i < hitCount; ++i ) {
			for ( uint32_t j = i + 1u; j < hitCount; ++j ) {
				if ( seps[j] < seps[i] ) {
					std::swap( seps[i], seps[j] );
					std::swap( corners[i], corners[j] );
				}
			}
		}
		const uint32_t emitCount = std::min<uint32_t>( hitCount, 4u );
		for ( uint32_t k = 0u; k < emitCount; ++k ) {
			ExactIslandConstraint c{};
			c.kind = ExactConstraintContact;
			c.bodyA = bodyIdx;
			c.bodyB = kExactStaticBodyIndex;
			c.normal = Vec3d{ 0.0, 0.0, 1.0 };
			c.penetrationM = -seps[k];
			c.pointWorldM = Vec3d{ corners[k].x, corners[k].y, 0.5 * ( corners[k].z + groundZ ) };
			c.friction = combinedMu;
			c.restitution = combinedRest;
			emitGeneratedConstraint( c, outCount, totalNeeded, maxConstraintsCap );
		}
	}

	void generateBoxBoxContacts( uint32_t idxA,
								 const ExactRigidBody& a,
								 uint32_t idxB,
								 const ExactRigidBody& b,
								 uint32_t& outCount,
								 uint32_t& totalNeeded,
								 uint32_t maxConstraintsCap ) const noexcept {
		const Mat3d Ra = quatToMat3( a.orientation );
		const Mat3d Rb = quatToMat3( b.orientation );
		const Vec3d d = a.positionM - b.positionM; // From B to A
		const double spec = cfg_.speculativeMarginM;
		const double eps = 1.0e-12;

		double absR[3][3]{};
		for ( uint32_t i = 0u; i < 3u; ++i ) {
			const Vec3d ai = Ra.col( i );
			for ( uint32_t j = 0u; j < 3u; ++j ) {
				absR[i][j] = std::abs( dot( ai, Rb.col( j ) ) ) + eps;
			}
		}

		double bestSep = -1.0e30;
		uint32_t bestAxis = 0u;
		Vec3d bestNormalBA{ 0.0, 0.0, 1.0 };

		// 3 face axes of A
		for ( uint32_t i = 0u; i < 3u; ++i ) {
			const Vec3d ax = Ra.col( i );
			const double proj = dot( d, ax );
			const double ra = a.halfExtentsM[i];
			const double rb = b.halfExtentsM.x * absR[i][0] + b.halfExtentsM.y * absR[i][1] +
							  b.halfExtentsM.z * absR[i][2];
			const double sep = std::abs( proj ) - ( ra + rb );
			if ( sep > spec ) {
				return;
			}
			if ( sep > bestSep ) {
				bestSep = sep;
				bestAxis = i;
				bestNormalBA = ( proj >= 0.0 ) ? ax : -ax;
			}
		}

		// 3 face axes of B
		for ( uint32_t j = 0u; j < 3u; ++j ) {
			const Vec3d ax = Rb.col( j );
			const double proj = dot( d, ax );
			const double ra = a.halfExtentsM.x * absR[0][j] + a.halfExtentsM.y * absR[1][j] +
							  a.halfExtentsM.z * absR[2][j];
			const double rb = b.halfExtentsM[j];
			const double sep = std::abs( proj ) - ( ra + rb );
			if ( sep > spec ) {
				return;
			}
			// Slight tie bias favors stable face axes over near-equal axes.
			if ( sep > bestSep + 1.0e-9 ) {
				bestSep = sep;
				bestAxis = 3u + j;
				bestNormalBA = ( proj >= 0.0 ) ? ax : -ax;
			}
		}

		// 9 edge-edge cross axes
		for ( uint32_t i = 0u; i < 3u; ++i ) {
			const Vec3d ai = Ra.col( i );
			for ( uint32_t j = 0u; j < 3u; ++j ) {
				const Vec3d bj = Rb.col( j );
				const Vec3d cr = cross( ai, bj );
				const double lenSq = lengthSq( cr );
				if ( lenSq < 1.0e-10 ) {
					continue;
				}
				const Vec3d ax = cr * ( 1.0 / std::sqrt( lenSq ) );
				const double proj = dot( d, ax );
				const double ra = a.halfExtentsM.x * std::abs( dot( Ra.col( 0u ), ax ) ) +
								  a.halfExtentsM.y * std::abs( dot( Ra.col( 1u ), ax ) ) +
								  a.halfExtentsM.z * std::abs( dot( Ra.col( 2u ), ax ) );
				const double rb = b.halfExtentsM.x * std::abs( dot( Rb.col( 0u ), ax ) ) +
								  b.halfExtentsM.y * std::abs( dot( Rb.col( 1u ), ax ) ) +
								  b.halfExtentsM.z * std::abs( dot( Rb.col( 2u ), ax ) );
				const double sep = std::abs( proj ) - ( ra + rb );
				if ( sep > spec ) {
					return;
				}
				if ( sep > bestSep + 1.0e-5 ) {
					bestSep = sep;
					bestAxis = 6u + i * 3u + j;
					bestNormalBA = ( proj >= 0.0 ) ? ax : -ax;
				}
			}
		}

		const double combinedMu = std::sqrt( std::max( 0.0, a.friction * b.friction ) );
		const double combinedRest = std::max( a.restitution, b.restitution );

		if ( bestAxis >= 6u ) {
			// Edge-edge contact: find supporting edge on A and B.
			const uint32_t edgeIdxA = ( bestAxis - 6u ) / 3u;
			const uint32_t edgeIdxB = ( bestAxis - 6u ) % 3u;
			Vec3d cA = a.positionM;
			for ( uint32_t k = 0u; k < 3u; ++k ) {
				if ( k == edgeIdxA ) {
					continue;
				}
				const double s = ( dot( Ra.col( k ), -bestNormalBA ) >= 0.0 ) ? 1.0 : -1.0;
				cA += ( s * a.halfExtentsM[k] ) * Ra.col( k );
			}
			Vec3d cB = b.positionM;
			for ( uint32_t k = 0u; k < 3u; ++k ) {
				if ( k == edgeIdxB ) {
					continue;
				}
				const double s = ( dot( Rb.col( k ), bestNormalBA ) >= 0.0 ) ? 1.0 : -1.0;
				cB += ( s * b.halfExtentsM[k] ) * Rb.col( k );
			}
			const Vec3d dirA = Ra.col( edgeIdxA ) * a.halfExtentsM[edgeIdxA];
			const Vec3d dirB = Rb.col( edgeIdxB ) * b.halfExtentsM[edgeIdxB];
			Vec3d pA{}, pB{};
			exact_internal::closestSegmentSegmentD( cA - dirA, cA + dirA, cB - dirB, cB + dirB, pA, pB );
			ExactIslandConstraint c{};
			c.kind = ExactConstraintContact;
			c.bodyA = idxA;
			c.bodyB = idxB;
			c.normal = bestNormalBA;
			c.penetrationM = -bestSep;
			c.pointWorldM = 0.5 * ( pA + pB );
			c.friction = combinedMu;
			c.restitution = combinedRest;
			emitGeneratedConstraint( c, outCount, totalNeeded, maxConstraintsCap );
			return;
		}

		// Face-face Sutherland-Hodgman 4-point manifold clipping.
		const bool refIsA = ( bestAxis < 3u );
		const ExactRigidBody& refBody = refIsA ? a : b;
		const ExactRigidBody& incBody = refIsA ? b : a;
		const Mat3d& refR = refIsA ? Ra : Rb;
		const Mat3d& incR = refIsA ? Rb : Ra;
		const uint32_t refAxis = refIsA ? bestAxis : ( bestAxis - 3u );
		const Vec3d refOutward = refIsA ? -bestNormalBA : bestNormalBA;
		const Vec3d refCenter = refBody.positionM + refOutward * refBody.halfExtentsM[refAxis];

		// Find most anti-parallel face on incident body.
		uint32_t incAxis = 0u;
		double minDot = 1.0e30;
		double incSign = 1.0;
		for ( uint32_t k = 0u; k < 3u; ++k ) {
			const double dp = dot( incR.col( k ), refOutward );
			if ( dp < minDot ) {
				minDot = dp;
				incAxis = k;
				incSign = 1.0;
			}
			if ( -dp < minDot ) {
				minDot = -dp;
				incAxis = k;
				incSign = -1.0;
			}
		}

		const uint32_t incU = ( incAxis + 1u ) % 3u;
		const uint32_t incV = ( incAxis + 2u ) % 3u;
		const Vec3d incFaceCenter = incBody.positionM + ( incSign * incBody.halfExtentsM[incAxis] ) * incR.col( incAxis );
		const Vec3d eU = incR.col( incU ) * incBody.halfExtentsM[incU];
		const Vec3d eV = incR.col( incV ) * incBody.halfExtentsM[incV];

		std::array<Vec3d, 8> polyA{
			incFaceCenter - eU - eV,
			incFaceCenter + eU - eV,
			incFaceCenter + eU + eV,
			incFaceCenter - eU + eV,
			Vec3d{},
			Vec3d{},
			Vec3d{},
			Vec3d{},
		};
		std::array<Vec3d, 8> polyB{};
		uint32_t polyCount = 4u;

		for ( uint32_t k = 0u; k < 3u; ++k ) {
			if ( k == refAxis ) {
				continue;
			}
			const Vec3d sideNormal = refR.col( k );
			const double sideExtent = refBody.halfExtentsM[k];
			polyCount = exact_internal::clipPolygonAgainstPlaneD( polyA.data(), polyCount, polyB.data(), refCenter,
																  sideNormal, sideExtent );
			polyCount = exact_internal::clipPolygonAgainstPlaneD( polyB.data(), polyCount, polyA.data(), refCenter,
																  -sideNormal, sideExtent );
			if ( polyCount == 0u ) {
				return;
			}
		}

		// Filter vertices within speculative margin.
		std::array<Vec3d, 8> candPts{};
		std::array<double, 8> candSeps{};
		uint32_t candCount = 0u;
		for ( uint32_t i = 0u; i < polyCount; ++i ) {
			const double sep = dot( polyA[i] - refCenter, refOutward );
			if ( sep <= spec ) {
				candPts[candCount] = polyA[i] - ( 0.5 * sep ) * refOutward;
				candSeps[candCount] = sep;
				++candCount;
			}
		}
		if ( candCount == 0u ) {
			return;
		}

		// Reduce > 4 vertices to 4 maximal-area support points deterministically.
		std::array<uint32_t, 4> chosen{};
		uint32_t chosenCount = 0u;
		if ( candCount <= 4u ) {
			for ( uint32_t i = 0u; i < candCount; ++i ) {
				chosen[chosenCount++] = i;
			}
		} else {
			uint32_t i0 = 0u;
			for ( uint32_t i = 1u; i < candCount; ++i ) {
				if ( candSeps[i] < candSeps[i0] ) {
					i0 = i;
				}
			}
			uint32_t i1 = i0;
			double maxD1 = -1.0;
			for ( uint32_t i = 0u; i < candCount; ++i ) {
				const double ds = lengthSq( candPts[i] - candPts[i0] );
				if ( ds > maxD1 ) {
					maxD1 = ds;
					i1 = i;
				}
			}
			uint32_t i2 = i0;
			double maxArea2 = -1.0;
			for ( uint32_t i = 0u; i < candCount; ++i ) {
				const double a2 = lengthSq( cross( candPts[i1] - candPts[i0], candPts[i] - candPts[i0] ) );
				if ( a2 > maxArea2 ) {
					maxArea2 = a2;
					i2 = i;
				}
			}
			uint32_t i3 = i0;
			double maxArea3 = -1.0;
			for ( uint32_t i = 0u; i < candCount; ++i ) {
				if ( i == i0 || i == i1 || i == i2 ) {
					continue;
				}
				const double a01 = length( cross( candPts[i1] - candPts[i0], candPts[i] - candPts[i0] ) );
				const double a12 = length( cross( candPts[i2] - candPts[i1], candPts[i] - candPts[i1] ) );
				const double a20 = length( cross( candPts[i0] - candPts[i2], candPts[i] - candPts[i2] ) );
				const double score = a01 + a12 + a20;
				if ( score > maxArea3 ) {
					maxArea3 = score;
					i3 = i;
				}
			}
			chosen[0] = i0;
			chosen[1] = i1;
			chosen[2] = i2;
			chosen[3] = i3;
			chosenCount = 4u;
		}

		for ( uint32_t k = 0u; k < chosenCount; ++k ) {
			const uint32_t idx = chosen[k];
			ExactIslandConstraint c{};
			c.kind = ExactConstraintContact;
			c.bodyA = idxA;
			c.bodyB = idxB;
			c.normal = bestNormalBA;
			c.penetrationM = -candSeps[idx];
			c.pointWorldM = candPts[idx];
			c.friction = combinedMu;
			c.restitution = combinedRest;
			emitGeneratedConstraint( c, outCount, totalNeeded, maxConstraintsCap );
		}
	}

	void generatePairContacts( uint32_t idxA,
							   const ExactRigidBody& a,
							   uint32_t idxB,
							   const ExactRigidBody& b,
							   uint32_t& outCount,
							   uint32_t& totalNeeded,
							   uint32_t maxConstraintsCap ) const noexcept {
		if ( a.isStatic && b.isStatic ) {
			return;
		}
		const double spec = cfg_.speculativeMarginM;
		const double combinedMu = std::sqrt( std::max( 0.0, a.friction * b.friction ) );
		const double combinedRest = std::max( a.restitution, b.restitution );

		if ( a.shapeKind == ExactShapeSphere && b.shapeKind == ExactShapeSphere ) {
			const Vec3d d = a.positionM - b.positionM;
			const double rSum = a.halfExtentsM.x + b.halfExtentsM.x;
			const double distSq = lengthSq( d );
			const double maxD = rSum + spec;
			if ( distSq > maxD * maxD ) {
				return;
			}
			const double dist = std::sqrt( distSq );
			const Vec3d n = ( dist > 1.0e-12 ) ? ( d * ( 1.0 / dist ) ) : Vec3d{ 0.0, 0.0, 1.0 };
			ExactIslandConstraint c{};
			c.kind = ExactConstraintContact;
			c.bodyA = idxA;
			c.bodyB = idxB;
			c.normal = n;
			c.penetrationM = rSum - dist;
			c.pointWorldM = 0.5 * ( ( a.positionM - n * a.halfExtentsM.x ) + ( b.positionM + n * b.halfExtentsM.x ) );
			c.friction = combinedMu;
			c.restitution = combinedRest;
			emitGeneratedConstraint( c, outCount, totalNeeded, maxConstraintsCap );
			return;
		}

		if ( a.shapeKind == ExactShapeBox && b.shapeKind == ExactShapeBox ) {
			generateBoxBoxContacts( idxA, a, idxB, b, outCount, totalNeeded, maxConstraintsCap );
			return;
		}

		// Sphere vs Box
		const bool aIsSphere = ( a.shapeKind == ExactShapeSphere );
		const ExactRigidBody& sph = aIsSphere ? a : b;
		const ExactRigidBody& box = aIsSphere ? b : a;
		const Mat3d Rb = quatToMat3( box.orientation );
		const Vec3d localC = matMulVec( matTranspose( Rb ), sph.positionM - box.positionM );
		const Vec3d clamped{
			std::clamp( localC.x, -box.halfExtentsM.x, box.halfExtentsM.x ),
			std::clamp( localC.y, -box.halfExtentsM.y, box.halfExtentsM.y ),
			std::clamp( localC.z, -box.halfExtentsM.z, box.halfExtentsM.z ),
		};
		const Vec3d diff = localC - clamped;
		const double distSq = lengthSq( diff );
		const double r = sph.halfExtentsM.x;
		const double maxD = r + spec;
		if ( distSq > maxD * maxD ) {
			return;
		}
		Vec3d nBoxToSph{};
		double pen = 0.0;
		Vec3d ptBox{};
		if ( distSq > 1.0e-18 ) {
			const double dist = std::sqrt( distSq );
			nBoxToSph = matMulVec( Rb, diff * ( 1.0 / dist ) );
			pen = r - dist;
			ptBox = box.positionM + matMulVec( Rb, clamped );
		} else {
			const Vec3d margin{
				box.halfExtentsM.x - std::abs( localC.x ),
				box.halfExtentsM.y - std::abs( localC.y ),
				box.halfExtentsM.z - std::abs( localC.z ),
			};
			uint32_t axis = ( margin.y < margin.x ) ? 1u : 0u;
			if ( margin.z < margin[axis] ) {
				axis = 2u;
			}
			const double sign = ( localC[axis] >= 0.0 ) ? 1.0 : -1.0;
			Vec3d localN{};
			localN[axis] = sign;
			Vec3d localB = localC;
			localB[axis] = sign * box.halfExtentsM[axis];
			nBoxToSph = matMulVec( Rb, localN );
			pen = margin[axis] + r;
			ptBox = box.positionM + matMulVec( Rb, localB );
		}
		const Vec3d ptSph = sph.positionM - nBoxToSph * r;
		ExactIslandConstraint c{};
		c.kind = ExactConstraintContact;
		c.bodyA = idxA;
		c.bodyB = idxB;
		c.normal = aIsSphere ? nBoxToSph : -nBoxToSph;
		c.penetrationM = pen;
		c.pointWorldM = 0.5 * ( ptSph + ptBox );
		c.friction = combinedMu;
		c.restitution = combinedRest;
		emitGeneratedConstraint( c, outCount, totalNeeded, maxConstraintsCap );
	}

public:
	explicit ExactIslandAndSymplecticSolver( const ExactIslandAndSymplecticSolverConfig& cfg = {} )
		: cfg_( cfg ), scratch_( std::make_unique<exact_internal::ExactIslandScratch>() ) {}

	[[nodiscard]] const ExactIslandAndSymplecticSolverConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const ExactIslandSolveMetrics& lastMetrics() const noexcept { return lastMetrics_; }
	[[nodiscard]] ExactIslandStatus lastStatus() const noexcept { return lastStepResult_.status; }
	[[nodiscard]] const ExactIslandStepResult& lastStepResult() const noexcept { return lastStepResult_; }

	// ========================================================================
	// 1. Exponential-Map Implicit Midpoint Gyroscopic Integrator on SO(3)
	//    Solves: I*w_{n+1} - I*w_n + dt*(w_mid x I*w_mid) = dt*tau
	//    Updates: q_{n+1} = q_n (x) exp(0.5 * dt * w_mid)
	//    Zero heap allocations.
	// ========================================================================
	[[nodiscard]] GyroStepReport integrateGyroscopicMidpoint( ExactRigidBody& body,
															  double dt,
															  const Vec3d& externalTorqueWorld = {} ) const noexcept {
		if ( body.isStatic || dt <= 0.0 ) {
			GyroStepReport rep{};
			rep.converged = true;
			return rep;
		}
		const Vec3d w0Body = quatRotateInv( body.orientation, body.angularVelocityWorldRadS );
		const Vec3d tauBody = quatRotateInv( body.orientation, externalTorqueWorld );
		Vec3d w1Body = w0Body;
		const GyroStepReport rep = solveBodyGyroVelocityMidpoint( body.localInertia, w0Body, tauBody, dt, w1Body );
		const Vec3d wMidBody = 0.5 * ( w0Body + w1Body );
		const Quatd dq = quatExp( ( 0.5 * dt ) * wMidBody );
		body.orientation = quatNormalize( quatMul( body.orientation, dq ) );
		body.angularVelocityWorldRadS = quatRotate( body.orientation, w1Body );
		return rep;
	}

	// Explicit-Euler gyroscopic integrator baseline (for conservation comparison & negative controls).
	static void integrateGyroscopicExplicitEulerReference( ExactRigidBody& body,
														   double dt,
														   const Vec3d& externalTorqueWorld = {} ) noexcept {
		if ( body.isStatic || dt <= 0.0 ) {
			return;
		}
		const Vec3d w0Body = quatRotateInv( body.orientation, body.angularVelocityWorldRadS );
		const Vec3d tauBody = quatRotateInv( body.orientation, externalTorqueWorld );
		const Vec3d L0 = matMulVec( body.localInertia, w0Body );
		const Vec3d rhs = tauBody - cross( w0Body, L0 );
		const Vec3d w1Body = w0Body + dt * matMulVec( body.localInvInertia, rhs );
		const Quatd dq = quatExp( ( 0.5 * dt ) * w0Body );
		body.orientation = quatNormalize( quatMul( body.orientation, dq ) );
		body.angularVelocityWorldRadS = quatRotate( body.orientation, w1Body );
	}

	// ========================================================================
	// 2. Exact Direct Pivoted Block-LDL^T / Active-Set Projected-Newton LCP
	//    Sub-Solver with True Circular Coulomb Friction Cone & Baumgarte-Free
	//    Direct Split-Impulse Position Projection (ZERO heap allocations!)
	// ========================================================================
	[[nodiscard]] ExactIslandStepResult trySolveIsland( std::span<ExactRigidBody> bodies,
														std::span<ExactIslandConstraint> constraints,
														double dt ) noexcept {
		return solveImpl( bodies, constraints, dt, nullptr );
	}

	[[nodiscard]] ExactIslandSolveMetrics solveIsland( std::span<ExactRigidBody> bodies,
													   std::span<ExactIslandConstraint> constraints,
													   double dt ) noexcept {
		return trySolveIsland( bodies, constraints, dt ).metrics;
	}

	// A contact expressed entirely in point space. W = J M^-1 J^T in
	// world coordinates includes BOTH endpoints and any articulated
	// constraints eliminated by the caller. Velocity is A minus B in m/s.
	// Supply positive definite mobility in 1/kg. The caller applies the
	// returned impulse on A once, together with its opposite on B.
	struct PointResponse {
		Mat3d inverseMass;
		Vec3d velocity;

		[[nodiscard]] bool valid() const noexcept {
			if ( !std::isfinite( lengthSq( velocity ) ) )
				return false;
			// Check the physical operator before numerical regularization.
			// An invalid axis or singular/unpaid endpoint cannot be made
			// into a contact by adding an epsilon to its diagonal.
			double scale = 0.0;
			for ( const auto& row : inverseMass.m )
				for ( double x : row ) {
					if ( !std::isfinite( x ) )
						return false;
					scale = std::max( scale, std::abs( x ) );
				}
			if ( !( scale > 0.0 ) )
				return false;
			const auto& m = inverseMass.m;
			const double tolerance = 64.0 * std::numeric_limits<double>::epsilon() * scale;
			if ( std::abs( m[0][1] - m[1][0] ) > tolerance || std::abs( m[1][2] - m[2][1] ) > tolerance ||
				 std::abs( m[2][0] - m[0][2] ) > tolerance )
				return false;
			// Sylvester criterion in scaled coordinates (no units or
			// absolute mass cutoff). The input must be positive definite.
			const double a = m[0][0] / scale, b = m[1][0] / scale, c = m[2][0] / scale;
			const double d = m[1][1] / scale, e = m[2][1] / scale, f = m[2][2] / scale;
			const double det = a * ( d * f - e * e ) - b * ( b * f - e * c ) + c * ( b * e - d * c );
			return a > 0.0 && a * d - b * b > 0.0 && det > 0.0;
		}
	};

	[[nodiscard]] ExactIslandStepResult
	trySolvePointContact( const PointResponse& point, ExactIslandConstraint& contact, double dt ) noexcept {
		// No body indices or position projection in reduced coordinates.
		const double n2 = lengthSq( contact.normal );
		const uint32_t maxConstraintsCap = effectiveMaxConstraints();
		if ( maxConstraintsCap < 1u ) {
			ExactIslandStepResult res{};
			res.status = ExactIslandStatus::ConstraintCapacityExceeded;
			res.requiredConstraints = 1u;
			res.requiredScalarRows = 3u;
			res.stateCommitted = false;
			lastMetrics_ = res.metrics;
			lastStepResult_ = res;
			contact.tangent1 = contact.tangent2 = {};
			contact.normalImpulse = contact.tangentImpulse1 = contact.tangentImpulse2 =
				contact.splitPositionImpulse = 0.;
			return res;
		}
		if ( contact.kind != ExactConstraintContact || !( dt > 0.0 ) || !std::isfinite( dt ) ||
			 !( n2 > 1.0e-30 ) || !std::isfinite( n2 ) || !point.valid() ||
			 !std::isfinite( contact.penetrationM ) || !std::isfinite( contact.friction ) ||
			 contact.friction < 0.0 || !( contact.restitution >= 0.0 && contact.restitution <= 1.0 ) ||
			 !std::isfinite( contact.compliance ) || contact.compliance < 0.0 ) {
			ExactIslandStepResult res{};
			res.status = ExactIslandStatus::InvalidInput;
			res.requiredConstraints = 1u;
			res.requiredScalarRows = 3u;
			res.stateCommitted = false;
			lastMetrics_ = res.metrics;
			lastStepResult_ = res;
			contact.tangent1 = contact.tangent2 = {};
			contact.normalImpulse = contact.tangentImpulse1 = contact.tangentImpulse2 =
				contact.splitPositionImpulse = 0.;
			return res;
		}
		return solveImpl( {}, { &contact, 1u }, dt, &point );
	}

	[[nodiscard]] ExactIslandSolveMetrics
	solvePointContact( const PointResponse& point, ExactIslandConstraint& contact, double dt ) noexcept {
		return trySolvePointContact( point, contact, dt ).metrics;
	}

private:
	[[nodiscard]] ExactIslandStepResult solveImpl( std::span<ExactRigidBody> bodies,
												   std::span<ExactIslandConstraint> constraints, double dt,
												   const PointResponse* point ) noexcept {
		ExactIslandStepResult result{};
		const uint32_t maxBodiesCap = effectiveMaxBodies();
		const uint32_t maxConstraintsCap = effectiveMaxConstraints();
		result.requiredBodies = static_cast<uint32_t>(
			std::min<size_t>( bodies.size(), static_cast<size_t>( std::numeric_limits<uint32_t>::max() ) ) );
		result.requiredConstraints = static_cast<uint32_t>(
			std::min<size_t>( constraints.size(), static_cast<size_t>( std::numeric_limits<uint32_t>::max() ) ) );

		// Preflight input validity & capacity BEFORE mutating any body or constraint state.
		if ( !std::isfinite( dt ) || dt < 0.0 ) {
			result.status = ExactIslandStatus::InvalidInput;
			lastMetrics_ = result.metrics;
			lastStepResult_ = result;
			return result;
		}
		if ( bodies.size() > static_cast<size_t>( maxBodiesCap ) ) {
			result.status = ExactIslandStatus::BodyCapacityExceeded;
			lastMetrics_ = result.metrics;
			lastStepResult_ = result;
			return result;
		}
		if ( constraints.size() > static_cast<size_t>( maxConstraintsCap ) ) {
			result.status = ExactIslandStatus::ConstraintCapacityExceeded;
			lastMetrics_ = result.metrics;
			lastStepResult_ = result;
			return result;
		}

		const uint32_t bodyCount = static_cast<uint32_t>( bodies.size() );
		const uint32_t constraintCount = static_cast<uint32_t>( constraints.size() );
		uint32_t requiredRows = 0u;
		for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
			requiredRows += ( constraints[ci].kind == ExactConstraintContact ) ? 3u : 1u;
		}
		result.requiredScalarRows = requiredRows;
		if ( requiredRows > kExactIslandMaxScalarRows ) {
			result.status = ExactIslandStatus::ScalarRowCapacityExceeded;
			lastMetrics_ = result.metrics;
			lastStepResult_ = result;
			return result;
		}

		ExactIslandSolveMetrics metrics{};
		metrics.constraintCount = constraintCount;

		if ( ( bodyCount == 0u && !point ) || constraintCount == 0u ) {
			metrics.converged = 1u;
			result.status = ExactIslandStatus::Ok;
			result.metrics = metrics;
			result.stateCommitted = true;
			lastMetrics_ = metrics;
			lastStepResult_ = result;
			return result;
		}

		auto& sc = *scratch_;
		for ( uint32_t bi = 0u; bi < bodyCount; ++bi ) {
			sc.worldInvI[bi] = bodies[bi].worldInvInertia();
		}

		// Step 1: Assemble Jacobian rows (1 row per bilateral, 3 rows per contact: n, t1, t2).
		uint32_t rowCount = 0u;
		auto pushRow = [&]( uint32_t cIdx, uint32_t bA, uint32_t bB, uint8_t role, const Vec3d& axis,
							const Vec3d& rA, const Vec3d& rB, bool angularOnly, double minL, double maxL ) noexcept {
			exact_internal::ScalarRow& row = sc.rows[rowCount];
			row.constraintIdx = cIdx;
			row.bodyA = bA;
			row.bodyB = bB;
			row.rowRole = role;
			row.minLambda = minL;
			row.maxLambda = maxL;
			if ( angularOnly ) {
				row.jvA = Vec3d{};
				row.jwA = axis;
				row.jvB = Vec3d{};
				row.jwB = -axis;
			} else {
				row.jvA = axis;
				row.jwA = cross( rA, axis );
				row.jvB = -axis;
				row.jwB = -cross( rB, axis );
			}
			const bool validA = ( bA < bodyCount ) && !bodies[bA].isStatic && ( bodies[bA].invMass > 0.0 );
			const bool validB = ( bB < bodyCount ) && !bodies[bB].isStatic && ( bodies[bB].invMass > 0.0 );
			if ( validA ) {
				row.wvA = bodies[bA].invMass * row.jvA;
				row.wwA = matMulVec( sc.worldInvI[bA], row.jwA );
			} else {
				row.bodyA = kExactStaticBodyIndex;
				row.wvA = Vec3d{};
				row.wwA = Vec3d{};
			}
			if ( validB ) {
				row.wvB = bodies[bB].invMass * row.jvB;
				row.wwB = matMulVec( sc.worldInvI[bB], row.jwB );
			} else {
				row.bodyB = kExactStaticBodyIndex;
				row.wvB = Vec3d{};
				row.wwB = Vec3d{};
			}
			return rowCount++;
		};

		for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
			const ExactIslandConstraint& c = constraints[ci];
			const Vec3d n = safeNormalize( c.normal );
			sc.assembledNormal[ci] = n;
			sc.assembledTan1[ci] = Vec3d{};
			sc.assembledTan2[ci] = Vec3d{};

			const Vec3d rA = ( c.bodyA < bodyCount ) ? ( c.pointWorldM - bodies[c.bodyA].positionM ) : Vec3d{};
			const Vec3d rB = ( c.bodyB < bodyCount ) ? ( c.pointWorldM - bodies[c.bodyB].positionM ) : Vec3d{};

			if ( c.kind == ExactConstraintContact ) {
				buildOrthonormalBasisD( n, sc.assembledTan1[ci], sc.assembledTan2[ci] );
				sc.rowNormal[ci] =
					pushRow( ci, c.bodyA, c.bodyB, 1u, n, rA, rB, false, 0.0, 1.0e30 );
				sc.rowTan1[ci] =
					pushRow( ci, c.bodyA, c.bodyB, 2u, sc.assembledTan1[ci], rA, rB, false, -1.0e30, 1.0e30 );
				sc.rowTan2[ci] =
					pushRow( ci, c.bodyA, c.bodyB, 3u, sc.assembledTan2[ci], rA, rB, false, -1.0e30, 1.0e30 );
			} else {
				const bool angOnly = ( c.kind == ExactConstraintBilateralAngular );
				sc.rowNormal[ci] =
					pushRow( ci, c.bodyA, c.bodyB, 0u, n, rA, rB, angOnly, c.minImpulse, c.maxImpulse );
				sc.rowTan1[ci] = kExactStaticBodyIndex;
				sc.rowTan2[ci] = kExactStaticBodyIndex;
			}
		}
		metrics.scalarRowCount = rowCount;

		// Step 2: Assemble exact symmetric Delassus matrix A = J M^{-1} J^T + Sigma and free-velocity RHS b.
		for ( uint32_t i = 0u; i < rowCount; ++i ) {
			const auto& ri = sc.rows[i];
			// Free velocity J_i * v^-
			double jv = point ? dot( ri.jvA, point->velocity ) : 0.0;
			if ( ri.bodyA != kExactStaticBodyIndex ) {
				jv += dot( ri.jvA, bodies[ri.bodyA].linearVelocityMps ) +
					  dot( ri.jwA, bodies[ri.bodyA].angularVelocityWorldRadS );
			}
			if ( ri.bodyB != kExactStaticBodyIndex ) {
				jv += dot( ri.jvB, bodies[ri.bodyB].linearVelocityMps ) +
					  dot( ri.jwB, bodies[ri.bodyB].angularVelocityWorldRadS );
			}

			const ExactIslandConstraint& c = constraints[ri.constraintIdx];
			double rhsOffset = 0.0;
			if ( ri.rowRole == 1u ) {
				// Contact normal: ZERO Baumgarte penetration bias!
				// Speculative separation gap (> 0 when penetrationM < 0) adds gap / dt so separated
				// contacts only fire if bodies would actually close the gap over dt.
				if ( c.penetrationM < 0.0 && dt > 0.0 ) {
					rhsOffset = ( -c.penetrationM ) / dt;
				} else if ( c.restitution > 0.0 && jv < -cfg_.restitutionVelocityThresholdMps ) {
					rhsOffset = c.restitution * jv; // Target post-bounce v_n^+ = -e * v_n^- >= 0
				}
			} else if ( ri.rowRole == 0u ) {
				rhsOffset = -c.targetVelocity;
			}
			sc.freeVelB[i] = jv + rhsOffset;
			sc.lambda[i] = 0.0;
			sc.bestLambda[i] = 0.0;

			for ( uint32_t j = 0u; j <= i; ++j ) {
				const auto& rj = sc.rows[j];
				double aij = point ? dot( ri.jvA, matMulVec( point->inverseMass, rj.jvA ) ) : 0.0;
				if ( ri.bodyA != kExactStaticBodyIndex ) {
					if ( ri.bodyA == rj.bodyA ) {
						aij += dot( ri.jvA, rj.wvA ) + dot( ri.jwA, rj.wwA );
					}
					if ( ri.bodyA == rj.bodyB ) {
						aij += dot( ri.jvA, rj.wvB ) + dot( ri.jwA, rj.wwB );
					}
				}
				if ( ri.bodyB != kExactStaticBodyIndex ) {
					if ( ri.bodyB == rj.bodyA ) {
						aij += dot( ri.jvB, rj.wvA ) + dot( ri.jwB, rj.wwA );
					}
					if ( ri.bodyB == rj.bodyB ) {
						aij += dot( ri.jvB, rj.wvB ) + dot( ri.jwB, rj.wwB );
					}
				}
				if ( i == j ) {
					const double reg = std::max( 0.0, c.compliance ) +
									   cfg_.delassusRegularizationRel * std::max( aij, 0.0 ) +
									   cfg_.delassusRegularizationAbs;
					aij += reg;
				}
				sc.delassusA[i][j] = aij;
				sc.delassusA[j][i] = aij;
			}
		}

		// Helper: compute exact post-impulse velocity w_i = (A * lambda + b)_i.
		auto evalVelocityRow = [&]( uint32_t rowIdx, const std::array<double, kExactIslandMaxScalarRows>& lam ) noexcept {
			double w = sc.freeVelB[rowIdx];
			for ( uint32_t j = 0u; j < rowCount; ++j ) {
				w += sc.delassusA[rowIdx][j] * lam[j];
			}
			return w;
		};

		// Hold the other contacts fixed. A circular friction limit is a
		// disk in impulse space, but Euclidean scaling of A_tt^-1 v_t
		// only gives the sliding direction for an isotropic tangent block.
		// Eliminate the normal velocity equation first. Find s >= 0 with
		// (S + s I) lambda_t = q and |lambda_t| = mu lambda_n. Then
		// w_t = -s lambda_t even for a rotated, off-centre inertia.
		auto circularPoint = [&]( uint32_t ci ) noexcept {
			const double mu = constraints[ci].friction;
			const uint32_t n = sc.rowNormal[ci], x = sc.rowTan1[ci], y = sc.rowTan2[ci];
			const auto& A = sc.delassusA;
			const double a = A[n][n], cx = A[n][x], cy = A[n][y];
			sc.lambda[n] = sc.lambda[x] = sc.lambda[y] = 0.0;
			const double approach = -evalVelocityRow( n, sc.lambda );
			if ( approach <= 0.0 || !( a > 0.0 ) )
				return false;
			const double h11 = A[x][x] - cx * cx / a;
			const double h12 = A[x][y] - cx * cy / a;
			const double h22 = A[y][y] - cy * cy / a;
			if ( !( h11 > 0.0 && h11 * h22 > h12 * h12 ) )
				return false;
			const double qx = -evalVelocityRow( x, sc.lambda ) - cx * approach / a;
			const double qy = -evalVelocityRow( y, sc.lambda ) - cy * approach / a;
			const auto update = [&]( double s ) noexcept {
				const double d = ( h11 + s ) * ( h22 + s ) - h12 * h12;
				const double u = ( ( h22 + s ) * qx - h12 * qy ) / d;
				const double v = ( ( h11 + s ) * qy - h12 * qx ) / d;
				const double l = ( approach - cx * u - cy * v ) / a;
				sc.lambda[n] = l;
				sc.lambda[x] = u;
				sc.lambda[y] = v;
				return std::hypot( u, v ) - mu * l;
			};
			if ( update( 0.0 ) <= 0.0 )
				return true;
			// S is the positive definite Schur complement. |lambda_t|
			// <= |q|/s gives an upper bracket even with normal coupling.
			double lo = 0.0;
			double hi = std::hypot( qx, qy ) * ( a / mu + std::hypot( cx, cy ) ) / approach;
			for ( uint32_t k = 0u; k < cfg_.activeSetMaxIterations; ++k ) {
				const double mid = lo + ( hi - lo ) * 0.5;
				if ( mid == lo || mid == hi )
					break;
				const double f = update( mid );
				if ( f == 0.0 )
					return false;
				if ( f > 0.0 )
					lo = mid;
				else
					hi = mid;
			}
			// Stay on the feasible side even with a short iteration budget.
			update( hi );
			return false;
		};

		// Step 3: Initialize active sets & feasible initial impulse vector.
		uint32_t initialActiveContacts = 0u;
		bool hasFrictionOrBilateral = false;
		for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
			const ExactIslandConstraint& c = constraints[ci];
			sc.bilateralClamp[ci] = 0;
			if ( c.kind == ExactConstraintContact ) {
				const uint32_t rn = sc.rowNormal[ci];
				const bool touchingOrApproaching =
					( sc.freeVelB[rn] < -1.0e-12 ) || ( c.penetrationM >= -1.0e-6 && sc.freeVelB[rn] <= 1.0e-6 );
				sc.normalActive[ci] = touchingOrApproaching ? 1u : 0u;
				sc.tangentStick[ci] = ( touchingOrApproaching && c.friction > 0.0 ) ? 1u : 0u;
				if ( touchingOrApproaching ) {
					++initialActiveContacts;
				}
				if ( c.friction > 0.0 ) {
					hasFrictionOrBilateral = true;
				}
			} else {
				sc.normalActive[ci] = 1u;
				sc.tangentStick[ci] = 0u;
				const uint32_t rb = sc.rowNormal[ci];
				sc.lambda[rb] = std::clamp( 0.0, c.minImpulse, c.maxImpulse );
				hasFrictionOrBilateral = true;
			}
		}

		// Step 3b: Frictionless normal-only warm-start to establish positive hydrostatic support
		//          before activating coupled tangential friction and bounded bilateral rows.
		if ( initialActiveContacts > 0u && hasFrictionOrBilateral ) {
			const uint32_t maxNormalWarmIters = std::min<uint32_t>( constraintCount + 4u, 24u );
			for ( uint32_t wIter = 0u; wIter < maxNormalWarmIters; ++wIter ) {
				uint32_t nn = 0u;
				for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
					if ( constraints[ci].kind == ExactConstraintContact && sc.normalActive[ci] != 0u ) {
						sc.activeList[nn++] = sc.rowNormal[ci];
					}
				}
				if ( nn == 0u ) {
					break;
				}
				for ( uint32_t p = 0u; p < nn; ++p ) {
					const uint32_t gp = sc.activeList[p];
					sc.rhsSub[p] = -sc.freeVelB[gp];
					for ( uint32_t q = 0u; q <= p; ++q ) {
						const uint32_t gq = sc.activeList[q];
						const double v = sc.delassusA[gp][gq];
						sc.factorL[p][q] = v;
						sc.factorL[q][p] = v;
					}
				}
				exact_internal::solveSymmetricPivotedLdlT( nn, sc.factorL, sc.rhsSub, cfg_.pivotToleranceRel, sc.diagD,
														   sc.perm, sc.yTemp, sc.zTemp, sc.xPerm, sc.solSub );
				++metrics.ldlFactorizations;

				uint32_t worstNeg = kExactStaticBodyIndex;
				double mostNeg = -1.0e-11;
				for ( uint32_t p = 0u; p < nn; ++p ) {
					if ( sc.solSub[p] < mostNeg ) {
						mostNeg = sc.solSub[p];
						worstNeg = sc.rows[sc.activeList[p]].constraintIdx;
					}
				}
				if ( worstNeg != kExactStaticBodyIndex ) {
					sc.normalActive[worstNeg] = 0u;
					sc.tangentStick[worstNeg] = 0u;
					sc.lambda[sc.rowNormal[worstNeg]] = 0.0;
					continue;
				}
				for ( uint32_t p = 0u; p < nn; ++p ) {
					sc.lambda[sc.activeList[p]] = std::max( 0.0, sc.solSub[p] );
				}
				uint32_t addCi = kExactStaticBodyIndex;
				double worstVn = -cfg_.lcpResidualTolerance;
				for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
					if ( constraints[ci].kind == ExactConstraintContact && sc.normalActive[ci] == 0u ) {
						const uint32_t rn = sc.rowNormal[ci];
						double wn = sc.freeVelB[rn];
						for ( uint32_t p = 0u; p < nn; ++p ) {
							const uint32_t gp = sc.activeList[p];
							wn += sc.delassusA[rn][gp] * sc.lambda[gp];
						}
						if ( wn < worstVn ) {
							worstVn = wn;
							addCi = ci;
						}
					}
				}
				if ( addCi != kExactStaticBodyIndex ) {
					sc.normalActive[addCi] = 1u;
					sc.tangentStick[addCi] = ( constraints[addCi].friction > 0.0 ) ? 1u : 0u;
					continue;
				}
				break;
			}
		}

		// Helper: exact NCP velocity, complementarity & cone/bound violation evaluator (Robinson normal map).
		auto evalNcpResiduals = [&]( const std::array<double, kExactIslandMaxScalarRows>& lam, double& outVelRes,
									 double& outCompRes, double& outConeViol ) noexcept {
			outVelRes = 0.0;
			outCompRes = 0.0;
			outConeViol = 0.0;
			for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
				const ExactIslandConstraint& c = constraints[ci];
				if ( c.kind == ExactConstraintContact ) {
					const uint32_t rn = sc.rowNormal[ci];
					const uint32_t rt1 = sc.rowTan1[ci];
					const uint32_t rt2 = sc.rowTan2[ci];
					const double ln = lam[rn];
					const double wn = evalVelocityRow( rn, lam );
					const double penVelViol = ( wn < 0.0 ) ? -wn : 0.0;
					const double compViol = std::abs( ln * wn );
					outVelRes = std::max( outVelRes, penVelViol );
					outCompRes = std::max( outCompRes, compViol );
					if ( ln < 0.0 ) {
						outConeViol = std::max( outConeViol, -ln );
					}

					if ( c.friction > 0.0 ) {
						const double maxF = c.friction * std::max( 0.0, ln );
						const double l1 = lam[rt1];
						const double l2 = lam[rt2];
						if ( cfg_.enableCircularFrictionCone ) {
							const double mag = std::hypot( l1, l2 );
							if ( mag > maxF ) {
								outConeViol = std::max( outConeViol, mag - maxF );
							}
						} else {
							const double boxViol = std::max( std::abs( l1 ), std::abs( l2 ) ) - maxF;
							if ( boxViol > 0.0 ) {
								outConeViol = std::max( outConeViol, boxViol );
							}
						}
						const double wt1 = evalVelocityRow( rt1, lam );
						const double wt2 = evalVelocityRow( rt2, lam );
						const double rho = 1.0 / std::max( sc.delassusA[rt1][rt1] + sc.delassusA[rt2][rt2], 1.0e-12 );
						double p1 = l1 - rho * wt1;
						double p2 = l2 - rho * wt2;
						if ( cfg_.enableCircularFrictionCone ) {
							const double pmag = std::hypot( p1, p2 );
							if ( pmag > maxF && pmag > 1.0e-20 ) {
								const double s = maxF / pmag;
								p1 *= s;
								p2 *= s;
							}
						} else {
							p1 = std::clamp( p1, -maxF, maxF );
							p2 = std::clamp( p2, -maxF, maxF );
						}
						outVelRes = std::max( outVelRes, std::hypot( l1 - p1, l2 - p2 ) / rho );
					}
				} else {
					const uint32_t rb = sc.rowNormal[ci];
					const double lb = lam[rb];
					const double wb = evalVelocityRow( rb, lam );
					if ( lb < c.minImpulse ) {
						outConeViol = std::max( outConeViol, c.minImpulse - lb );
					} else if ( lb > c.maxImpulse ) {
						outConeViol = std::max( outConeViol, lb - c.maxImpulse );
					}
					const double abb = std::max( sc.delassusA[rb][rb], 1.0e-12 );
					const double pB = std::clamp( lb - wb / abb, c.minImpulse, c.maxImpulse );
					outVelRes = std::max( outVelRes, std::abs( lb - pB ) * abb );
				}
			}
		};

		// Exact ray-cone blocking step helpers along lambda(a) = lambda_0 + a * (trial - lambda_0).
		auto computeCircularConeAlpha = []( double l1, double l2, double ln, double d1, double d2, double dn,
											double mu ) noexcept -> double {
			const double mLn = mu * ln;
			const double mDn = mu * dn;
			const double aQ = ( d1 * d1 + d2 * d2 ) - mDn * mDn;
			const double bQ = ( l1 * d1 + l2 * d2 ) - mLn * mDn;
			const double cQ = std::min( 0.0, ( l1 * l1 + l2 * l2 ) - mLn * mLn );
			const double scale = std::abs( aQ ) + std::abs( bQ ) + std::abs( cQ );
			if ( scale <= 1.0e-30 ) {
				return 1.0;
			}
			if ( std::abs( aQ ) <= 1.0e-16 * scale ) {
				if ( bQ > 1.0e-30 ) {
					return std::clamp( -cQ / ( 2.0 * bQ ), 0.0, 1.0 );
				}
				return 1.0;
			}
			const double disc = std::max( 0.0, bQ * bQ - aQ * cQ );
			const double sq = std::sqrt( disc );
			double a = 1.0;
			if ( aQ > 0.0 ) {
				if ( cQ >= -1.0e-24 * scale && bQ > 0.0 ) {
					return 0.0;
				}
				a = ( bQ >= 0.0 ) ? ( -cQ / std::max( bQ + sq, 1.0e-30 ) ) : ( ( -bQ + sq ) / aQ );
			} else {
				if ( bQ <= 0.0 ) {
					return 1.0;
				}
				a = -cQ / std::max( bQ + sq, 1.0e-30 );
			}
			return std::clamp( a, 0.0, 1.0 );
		};

		auto computeBoxConeAlpha = []( double l1, double l2, double ln, double d1, double d2, double dn,
									   double mu ) noexcept -> double {
			double bestA = 1.0;
			const double lArr[2] = { l1, l2 };
			const double dArr[2] = { d1, d2 };
			for ( int k = 0; k < 2; ++k ) {
				for ( int s = -1; s <= 1; s += 2 ) {
					const double lhs0 = std::min( 0.0, static_cast<double>( s ) * lArr[k] - mu * ln );
					const double slope = static_cast<double>( s ) * dArr[k] - mu * dn;
					if ( slope > 1.0e-30 && lhs0 + slope > 1.0e-12 ) {
						bestA = std::min( bestA, std::clamp( -lhs0 / slope, 0.0, 1.0 ) );
					}
				}
			}
			return bestA;
		};

		auto enforceFeasibleImpulses = [&]() noexcept {
			for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
				const ExactIslandConstraint& c = constraints[ci];
				if ( c.kind == ExactConstraintContact ) {
					const uint32_t rn = sc.rowNormal[ci];
					if ( sc.lambda[rn] < 0.0 ) {
						sc.lambda[rn] = 0.0;
					}
					if ( c.friction > 0.0 ) {
						const uint32_t rt1 = sc.rowTan1[ci];
						const uint32_t rt2 = sc.rowTan2[ci];
						const double maxF = c.friction * sc.lambda[rn];
						if ( maxF <= 0.0 ) {
							sc.lambda[rt1] = 0.0;
							sc.lambda[rt2] = 0.0;
						} else if ( cfg_.enableCircularFrictionCone ) {
							const double mag = std::hypot( sc.lambda[rt1], sc.lambda[rt2] );
							if ( mag > maxF && mag > 1.0e-20 ) {
								const double s = maxF / mag;
								sc.lambda[rt1] *= s;
								sc.lambda[rt2] *= s;
							}
						} else {
							sc.lambda[rt1] = std::clamp( sc.lambda[rt1], -maxF, maxF );
							sc.lambda[rt2] = std::clamp( sc.lambda[rt2], -maxF, maxF );
						}
					}
				} else {
					const uint32_t rb = sc.rowNormal[ci];
					sc.lambda[rb] = std::clamp( sc.lambda[rb], c.minImpulse, c.maxImpulse );
				}
			}
		};

		// Step 4: Active-Set Direct Pivoted Block-LDL^T + Ratio-Test Blocking + Circular Coulomb Cone Projected-Newton.
		double bestResidual = std::numeric_limits<double>::max();
		bool converged = false;
		{
			double initVel = 0.0;
			double initComp = 0.0;
			double initCone = 0.0;
			evalNcpResiduals( sc.lambda, initVel, initComp, initCone );
			bestResidual = std::max( { initVel, initComp, initCone } );
			for ( uint32_t r = 0u; r < rowCount; ++r ) {
				sc.bestLambda[r] = sc.lambda[r];
			}
			metrics.maxVelocityResidual = static_cast<float>( initVel );
			metrics.maxComplementarityResidual = static_cast<float>( initComp );
			metrics.maxFrictionConeViolation = static_cast<float>( initCone );
		}

		std::array<double, kExactIslandMaxScalarRows> trialLam{};
		std::array<double, kExactIslandMaxConstraints> blockAlphaNorm{};
		std::array<double, kExactIslandMaxConstraints> blockAlphaFric{};
		std::array<int8_t, kExactIslandMaxConstraints> blockBilatDir{};

		for ( uint32_t iter = 0u; iter < cfg_.activeSetMaxIterations; ++iter ) {
			metrics.activeSetIterations = iter + 1u;

			uint32_t na = 0u;
			for ( uint32_t r = 0u; r < rowCount; ++r ) {
				sc.inActiveSet[r] = 0u;
			}

			for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
				const ExactIslandConstraint& c = constraints[ci];
				if ( c.kind == ExactConstraintContact ) {
					if ( sc.normalActive[ci] != 0u ) {
						const uint32_t rn = sc.rowNormal[ci];
						sc.activeList[na++] = rn;
						sc.inActiveSet[rn] = 1u;
						if ( sc.tangentStick[ci] != 0u ) {
							const uint32_t rt1 = sc.rowTan1[ci];
							const uint32_t rt2 = sc.rowTan2[ci];
							sc.activeList[na++] = rt1;
							sc.activeList[na++] = rt2;
							sc.inActiveSet[rt1] = 1u;
							sc.inActiveSet[rt2] = 1u;
						}
					}
				} else if ( sc.bilateralClamp[ci] == 0 ) {
					const uint32_t rb = sc.rowNormal[ci];
					sc.activeList[na++] = rb;
					sc.inActiveSet[rb] = 1u;
				}
			}

			bool activeSetChanged = false;

			if ( na > 0u ) {
				// Assemble A_{AA} and rhs = -b_A - A_{A, ~A} * lambda_{~A}
				for ( uint32_t p = 0u; p < na; ++p ) {
					const uint32_t gp = sc.activeList[p];
					double rhs = -sc.freeVelB[gp];
					for ( uint32_t q = 0u; q < rowCount; ++q ) {
						if ( sc.inActiveSet[q] == 0u ) {
							rhs -= sc.delassusA[gp][q] * sc.lambda[q];
						}
					}
					sc.rhsSub[p] = rhs;
					for ( uint32_t q = 0u; q <= p; ++q ) {
						const uint32_t gq = sc.activeList[q];
						const double v = sc.delassusA[gp][gq];
						sc.factorL[p][q] = v;
						sc.factorL[q][p] = v;
					}
				}

				exact_internal::solveSymmetricPivotedLdlT( na, sc.factorL, sc.rhsSub, cfg_.pivotToleranceRel, sc.diagD,
														   sc.perm, sc.yTemp, sc.zTemp, sc.xPerm, sc.solSub );
				++metrics.ldlFactorizations;

				for ( uint32_t r = 0u; r < rowCount; ++r ) {
					trialLam[r] = sc.lambda[r];
				}
				for ( uint32_t p = 0u; p < na; ++p ) {
					trialLam[sc.activeList[p]] = sc.solSub[p];
				}

				// Exact blocking-constraint ratio test along feasible ray lambda + alpha * (trial - lambda):
				// prevents inconsistent over-constrained active sets (e.g. bounded push vs sticking stack)
				// from falsely dropping positive normal contacts before clamping the first blocking bound/cone.
				double minAlpha = 1.0;
				bool hasBlocker = false;
				for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
					blockAlphaNorm[ci] = 2.0;
					blockAlphaFric[ci] = 2.0;
					blockBilatDir[ci] = 0;

					const ExactIslandConstraint& c = constraints[ci];
					if ( c.kind == ExactConstraintContact ) {
						if ( sc.normalActive[ci] == 0u ) {
							continue;
						}
						const uint32_t rn = sc.rowNormal[ci];
						const double ln0 = sc.lambda[rn];
						const double ln1 = trialLam[rn];
						const double dn = ln1 - ln0;
						if ( ln1 < -1.0e-11 ) {
							const double aN = ( dn < -1.0e-30 ) ? std::clamp( -ln0 / dn, 0.0, 1.0 ) : 0.0;
							blockAlphaNorm[ci] = aN;
							if ( aN < minAlpha ) {
								minAlpha = aN;
							}
							hasBlocker = true;
						}
						if ( sc.tangentStick[ci] != 0u && c.friction > 0.0 ) {
							const uint32_t rt1 = sc.rowTan1[ci];
							const uint32_t rt2 = sc.rowTan2[ci];
							const double t10 = sc.lambda[rt1];
							const double t20 = sc.lambda[rt2];
							const double t11 = trialLam[rt1];
							const double t21 = trialLam[rt2];
							const double tMag0 = std::hypot( t10, t20 );
							const double tMag1 = std::hypot( t11, t21 );
							if ( tMag0 > 1.0e-12 || tMag1 > 1.0e-12 ) {
								const double maxF1 = c.friction * std::max( 0.0, ln1 );
								const bool coneViol =
									( ln1 < 0.0 ) ||
									( cfg_.enableCircularFrictionCone
										  ? ( tMag1 > maxF1 * ( 1.0 + 1.0e-11 ) + 1.0e-12 )
										  : ( std::max( std::abs( t11 ), std::abs( t21 ) ) >
											  maxF1 * ( 1.0 + 1.0e-11 ) + 1.0e-12 ) );
								if ( coneViol ) {
									const double aF =
										cfg_.enableCircularFrictionCone
											? computeCircularConeAlpha( t10, t20, ln0, t11 - t10, t21 - t20, dn,
																		c.friction )
											: computeBoxConeAlpha( t10, t20, ln0, t11 - t10, t21 - t20, dn,
																   c.friction );
									blockAlphaFric[ci] = aF;
									if ( aF < minAlpha ) {
										minAlpha = aF;
									}
									hasBlocker = true;
								}
							}
						}
					} else if ( sc.bilateralClamp[ci] == 0 ) {
						const uint32_t rb = sc.rowNormal[ci];
						const double l0 = sc.lambda[rb];
						const double l1 = trialLam[rb];
						const double dl = l1 - l0;
						if ( l1 < c.minImpulse - 1.0e-12 ) {
							const double aB =
								( dl < -1.0e-30 ) ? std::clamp( ( c.minImpulse - l0 ) / dl, 0.0, 1.0 ) : 0.0;
							blockAlphaNorm[ci] = aB;
							blockBilatDir[ci] = -1;
							if ( aB < minAlpha ) {
								minAlpha = aB;
							}
							hasBlocker = true;
						} else if ( l1 > c.maxImpulse + 1.0e-12 ) {
							const double aB =
								( dl > 1.0e-30 ) ? std::clamp( ( c.maxImpulse - l0 ) / dl, 0.0, 1.0 ) : 0.0;
							blockAlphaNorm[ci] = aB;
							blockBilatDir[ci] = 1;
							if ( aB < minAlpha ) {
								minAlpha = aB;
							}
							hasBlocker = true;
						}
					}
				}

				if ( hasBlocker ) {
					for ( uint32_t p = 0u; p < na; ++p ) {
						const uint32_t gp = sc.activeList[p];
						sc.lambda[gp] += minAlpha * ( trialLam[gp] - sc.lambda[gp] );
					}
					const double tieAlpha = minAlpha * ( 1.0 + 1.0e-9 ) + 1.0e-15;
					bool transitioned = false;
					for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
						const ExactIslandConstraint& c = constraints[ci];
						if ( c.kind == ExactConstraintContact ) {
							if ( blockAlphaNorm[ci] <= tieAlpha ) {
								sc.normalActive[ci] = 0u;
								sc.tangentStick[ci] = 0u;
								sc.lambda[sc.rowNormal[ci]] = 0.0;
								sc.lambda[sc.rowTan1[ci]] = 0.0;
								sc.lambda[sc.rowTan2[ci]] = 0.0;
								transitioned = true;
							} else if ( blockAlphaFric[ci] <= tieAlpha ) {
								sc.tangentStick[ci] = 0u;
								transitioned = true;
							}
						} else if ( blockBilatDir[ci] != 0 && blockAlphaNorm[ci] <= tieAlpha ) {
							const uint32_t rb = sc.rowNormal[ci];
							sc.bilateralClamp[ci] = blockBilatDir[ci];
							sc.lambda[rb] = ( blockBilatDir[ci] < 0 ) ? c.minImpulse : c.maxImpulse;
							transitioned = true;
						}
					}
					enforceFeasibleImpulses();
					if ( transitioned && ( iter + 1u < cfg_.activeSetMaxIterations ) ) {
						continue;
					}
					activeSetChanged = true;
				} else {
					// Full Newton step on active set is strictly feasible!
					for ( uint32_t p = 0u; p < na; ++p ) {
						const uint32_t gp = sc.activeList[p];
						sc.lambda[gp] = trialLam[gp];
					}
					enforceFeasibleImpulses();
				}
			}

			// Step 4b: Exact 2x2 Delassus block proximal-Newton update for slipping contacts
			//          (aligns friction impulse exactly anti-parallel to post-solve tangential slip velocity!).
			const double slipRelax = ( iter >= ( cfg_.activeSetMaxIterations / 2u ) ) ? 0.7 : 1.0;
			for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
				const ExactIslandConstraint& c = constraints[ci];
				if ( c.kind != ExactConstraintContact || sc.normalActive[ci] == 0u || sc.tangentStick[ci] != 0u ||
					 c.friction <= 0.0 ) {
					continue;
				}
				const uint32_t rn = sc.rowNormal[ci];
				const uint32_t rt1 = sc.rowTan1[ci];
				const uint32_t rt2 = sc.rowTan2[ci];
				if ( cfg_.enableCircularFrictionCone ) {
					const double oldN = sc.lambda[rn], oldU = sc.lambda[rt1], oldV = sc.lambda[rt2];
					sc.tangentStick[ci] = circularPoint( ci ) ? 1u : 0u;
					if ( sc.tangentStick[ci] || std::abs( oldN - sc.lambda[rn] ) > cfg_.lcpResidualTolerance ||
						 std::hypot( oldU - sc.lambda[rt1], oldV - sc.lambda[rt2] ) >
							 cfg_.lcpResidualTolerance )
						activeSetChanged = true;
					continue;
				}
				const double maxF = std::max( 0.0, c.friction * sc.lambda[rn] );
				if ( maxF <= 1.0e-15 ) {
					sc.lambda[rt1] = 0.0;
					sc.lambda[rt2] = 0.0;
					continue;
				}
				const double wt1 = evalVelocityRow( rt1, sc.lambda );
				const double wt2 = evalVelocityRow( rt2, sc.lambda );
				const double a11 = sc.delassusA[rt1][rt1];
				const double a12 = sc.delassusA[rt1][rt2];
				const double a22 = sc.delassusA[rt2][rt2];
				const double det = a11 * a22 - a12 * a12;

				double dl1 = 0.0;
				double dl2 = 0.0;
				if ( det > 1.0e-22 ) {
					const double invDet = 1.0 / det;
					dl1 = -( a22 * wt1 - a12 * wt2 ) * invDet;
					dl2 = -( -a12 * wt1 + a11 * wt2 ) * invDet;
				} else {
					const double diag = std::max( a11 + a22, 1.0e-12 );
					dl1 = -wt1 / diag;
					dl2 = -wt2 / diag;
				}

				const double trial1 = sc.lambda[rt1] + slipRelax * dl1;
				const double trial2 = sc.lambda[rt2] + slipRelax * dl2;
				double new1 = trial1;
				double new2 = trial2;
				new1 = std::clamp( trial1, -maxF, maxF );
				new2 = std::clamp( trial2, -maxF, maxF );
				if ( std::abs( trial1 ) < maxF && std::abs( trial2 ) < maxF ) {
					sc.tangentStick[ci] = 1u;
					activeSetChanged = true;
				}
				const double diff = std::hypot( new1 - sc.lambda[rt1], new2 - sc.lambda[rt2] );
				sc.lambda[rt1] = new1;
				sc.lambda[rt2] = new2;
				if ( diff > cfg_.lcpResidualTolerance * ( 1.0 + maxF ) ) {
					activeSetChanged = true;
				}
			}

			// Step 4c: Check inactive contacts & clamped bilaterals for re-activation.
			uint32_t mostViolatedInactive = kExactStaticBodyIndex;
			double worstInactiveVel = -cfg_.lcpResidualTolerance;
			for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
				const ExactIslandConstraint& c = constraints[ci];
				if ( c.kind == ExactConstraintContact ) {
					if ( sc.normalActive[ci] == 0u ) {
						const double wn = evalVelocityRow( sc.rowNormal[ci], sc.lambda );
						if ( wn < worstInactiveVel ) {
							worstInactiveVel = wn;
							mostViolatedInactive = ci;
						}
					}
				} else if ( sc.bilateralClamp[ci] != 0 ) {
					const double wb = evalVelocityRow( sc.rowNormal[ci], sc.lambda );
					if ( ( sc.bilateralClamp[ci] == -1 && wb < -cfg_.lcpResidualTolerance ) ||
						 ( sc.bilateralClamp[ci] == 1 && wb > cfg_.lcpResidualTolerance ) ) {
						sc.bilateralClamp[ci] = 0;
						activeSetChanged = true;
					}
				}
			}
			if ( mostViolatedInactive != kExactStaticBodyIndex ) {
				sc.normalActive[mostViolatedInactive] = 1u;
				const double wt1 = evalVelocityRow( sc.rowTan1[mostViolatedInactive], sc.lambda );
				const double wt2 = evalVelocityRow( sc.rowTan2[mostViolatedInactive], sc.lambda );
				const bool nearZeroSlip = ( std::hypot( wt1, wt2 ) <= 1.0e-4 );
				sc.tangentStick[mostViolatedInactive] =
					( constraints[mostViolatedInactive].friction > 0.0 && nearZeroSlip ) ? 1u : 0u;
				activeSetChanged = true;
			}

			// Step 4d: Evaluate exact NCP velocity, complementarity & circular cone residuals.
			double maxVelRes = 0.0;
			double maxCompRes = 0.0;
			double maxConeViol = 0.0;
			evalNcpResiduals( sc.lambda, maxVelRes, maxCompRes, maxConeViol );

			const double merit = std::max( { maxVelRes, maxCompRes, maxConeViol } );
			if ( merit < bestResidual ) {
				bestResidual = merit;
				for ( uint32_t r = 0u; r < rowCount; ++r ) {
					sc.bestLambda[r] = sc.lambda[r];
				}
				metrics.maxVelocityResidual = static_cast<float>( maxVelRes );
				metrics.maxComplementarityResidual = static_cast<float>( maxCompRes );
				metrics.maxFrictionConeViolation = static_cast<float>( maxConeViol );
			}

			if ( !activeSetChanged && merit <= cfg_.lcpResidualTolerance ) {
				converged = true;
				break;
			}
		}

		// Optional Delassus-space circular-cone polishing sweeps if active-set hit iteration cap.
		// Strictly merit-gated so polishing can never degrade a high-mass-ratio direct-LDL^T iterate.
		if ( !converged && cfg_.frictionPolishIterations > 0u ) {
			for ( uint32_t r = 0u; r < rowCount; ++r ) {
				sc.lambda[r] = sc.bestLambda[r];
			}
			for ( uint32_t sweep = 0u; sweep < cfg_.frictionPolishIterations; ++sweep ) {
				for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
					const ExactIslandConstraint& c = constraints[ci];
					const uint32_t rn = sc.rowNormal[ci];
					if ( cfg_.enableCircularFrictionCone && c.kind == ExactConstraintContact &&
						 c.friction > 0.0 ) {
						circularPoint( ci );
						continue;
					}
					const double wn = evalVelocityRow( rn, sc.lambda );
					const double ann = sc.delassusA[rn][rn];
					if ( ann > 1.0e-18 ) {
						const double newL = sc.lambda[rn] - wn / ann;
						sc.lambda[rn] = ( c.kind == ExactConstraintContact )
											? std::max( 0.0, newL )
											: std::clamp( newL, c.minImpulse, c.maxImpulse );
					}
					if ( c.kind == ExactConstraintContact && c.friction > 0.0 ) {
						const uint32_t rt1 = sc.rowTan1[ci];
						const uint32_t rt2 = sc.rowTan2[ci];
						const double maxF = c.friction * sc.lambda[rn];
						const double wt1 = evalVelocityRow( rt1, sc.lambda );
						const double wt2 = evalVelocityRow( rt2, sc.lambda );
						const double a11 = sc.delassusA[rt1][rt1];
						const double a12 = sc.delassusA[rt1][rt2];
						const double a22 = sc.delassusA[rt2][rt2];
						const double det = a11 * a22 - a12 * a12;
						double t1 = sc.lambda[rt1];
						double t2 = sc.lambda[rt2];
						if ( det > 1.0e-22 ) {
							const double invDet = 1.0 / det;
							t1 -= ( a22 * wt1 - a12 * wt2 ) * invDet;
							t2 -= ( -a12 * wt1 + a11 * wt2 ) * invDet;
						}
						t1 = std::clamp( t1, -maxF, maxF );
						t2 = std::clamp( t2, -maxF, maxF );
						sc.lambda[rt1] = t1;
						sc.lambda[rt2] = t2;
					}
				}
				// A long configured upper bound should not penalize easy
				// contacts. Audit powers of two and the final sweep.
				const uint32_t done = sweep + 1u;
				if ( done != cfg_.frictionPolishIterations && ( done & sweep ) != 0u )
					continue;
				double polishVel = 0.0;
				double polishComp = 0.0;
				double polishCone = 0.0;
				evalNcpResiduals( sc.lambda, polishVel, polishComp, polishCone );
				const double polishMerit = std::max( { polishVel, polishComp, polishCone } );
				if ( polishMerit < bestResidual ) {
					bestResidual = polishMerit;
					for ( uint32_t r = 0u; r < rowCount; ++r ) {
						sc.bestLambda[r] = sc.lambda[r];
					}
					metrics.maxVelocityResidual = static_cast<float>( polishVel );
					metrics.maxComplementarityResidual = static_cast<float>( polishComp );
					metrics.maxFrictionConeViolation = static_cast<float>( polishCone );
				}
				if ( bestResidual <= cfg_.lcpResidualTolerance ) {
					converged = true;
					break;
				}
			}
		}

		metrics.converged = converged ? 1u : 0u;

		// Non-convergence guard: when strict failure reporting is enabled, reject state commit so
		// neither body velocities/poses nor constraint impulses are mutated after a failed solve.
		if ( !converged && cfg_.rejectNonConvergedCommit ) {
			result.status = ExactIslandStatus::DidNotConverge;
			result.metrics = metrics;
			result.stateCommitted = false;
			lastMetrics_ = metrics;
			lastStepResult_ = result;
			return result;
		}

		// Step 5: Apply exact solved impulses to body velocities & write diagnostics back to constraints.
		for ( uint32_t r = 0u; r < rowCount; ++r ) {
			const double lam = sc.bestLambda[r];
			if ( lam == 0.0 ) {
				continue;
			}
			const auto& row = sc.rows[r];
			if ( row.bodyA != kExactStaticBodyIndex ) {
				bodies[row.bodyA].linearVelocityMps += row.wvA * lam;
				bodies[row.bodyA].angularVelocityWorldRadS += row.wwA * lam;
			}
			if ( row.bodyB != kExactStaticBodyIndex ) {
				bodies[row.bodyB].linearVelocityMps += row.wvB * lam;
				bodies[row.bodyB].angularVelocityWorldRadS += row.wwB * lam;
			}
		}

		for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
			ExactIslandConstraint& c = constraints[ci];
			c.normal = sc.assembledNormal[ci];
			c.normalImpulse = sc.bestLambda[sc.rowNormal[ci]];
			c.splitPositionImpulse = 0.0;
			if ( c.kind == ExactConstraintContact ) {
				c.tangent1 = sc.assembledTan1[ci];
				c.tangent2 = sc.assembledTan2[ci];
				c.tangentImpulse1 = sc.bestLambda[sc.rowTan1[ci]];
				c.tangentImpulse2 = sc.bestLambda[sc.rowTan2[ci]];
				if ( c.normalImpulse > 0.0 ) {
					++metrics.activeNormalCount;
					const double maxF = c.friction * c.normalImpulse;
					const double mag = std::hypot( c.tangentImpulse1, c.tangentImpulse2 );
					if ( c.friction > 0.0 && mag >= maxF * ( 1.0 - 1.0e-6 ) && maxF > 1.0e-12 ) {
						++metrics.slippingContactCount;
					} else {
						++metrics.stickingContactCount;
					}
				}
			} else {
				c.tangentImpulse1 = 0.0;
				c.tangentImpulse2 = 0.0;
			}
		}

		// Step 6: Baumgarte-Free Direct Split-Impulse Position Projection via Pivoted LDL^T!
		//         Corrects penetration & bilateral drift WITHOUT modifying linear/angular velocities!
		if ( !point && cfg_.enableSplitImpulseProjection ) {
			uint32_t posCount = 0u;
			double maxPosErr = 0.0;
			for ( uint32_t ci = 0u; ci < constraintCount; ++ci ) {
				const ExactIslandConstraint& c = constraints[ci];
				if ( c.kind == ExactConstraintContact ) {
					const double rawPen = std::max( 0.0, c.penetrationM );
					maxPosErr = std::max( maxPosErr, rawPen );
					const double err =
						std::min( cfg_.maxSplitPositionCorrectionM,
								  cfg_.splitImpulseBias * std::max( 0.0, rawPen - cfg_.penetrationSlopM ) );
					if ( err > 1.0e-12 ) {
						sc.posRowIndices[posCount] = sc.rowNormal[ci];
						sc.posRowIsUnilateral[posCount] = 1u;
						sc.posActive[posCount] = 1u;
						sc.posErrorTarget[posCount] = err;
						sc.posLambda[posCount] = 0.0;
						++posCount;
					}
				} else if ( std::abs( c.penetrationM ) > 1.0e-12 ) {
					maxPosErr = std::max( maxPosErr, std::abs( c.penetrationM ) );
					const double err =
						std::clamp( cfg_.splitImpulseBias * c.penetrationM, -cfg_.maxSplitPositionCorrectionM,
									cfg_.maxSplitPositionCorrectionM );
					sc.posRowIndices[posCount] = sc.rowNormal[ci];
					sc.posRowIsUnilateral[posCount] = 0u;
					sc.posActive[posCount] = 1u;
					sc.posErrorTarget[posCount] = err;
					sc.posLambda[posCount] = 0.0;
					++posCount;
				}
			}
			metrics.maxPositionErrorM = static_cast<float>( maxPosErr );

			if ( posCount > 0u ) {
				for ( uint32_t pIter = 0u; pIter < std::min<uint32_t>( posCount + 8u, 32u ); ++pIter ) {
					uint32_t naPos = 0u;
					for ( uint32_t k = 0u; k < posCount; ++k ) {
						if ( sc.posActive[k] != 0u ) {
							sc.activeList[naPos++] = k;
						}
					}
					if ( naPos == 0u ) {
						break;
					}
					for ( uint32_t p = 0u; p < naPos; ++p ) {
						const uint32_t kp = sc.activeList[p];
						const uint32_t gp = sc.posRowIndices[kp];
						sc.rhsSub[p] = sc.posErrorTarget[kp];
						for ( uint32_t q = 0u; q <= p; ++q ) {
							const uint32_t kq = sc.activeList[q];
							const uint32_t gq = sc.posRowIndices[kq];
							const double v = sc.delassusA[gp][gq];
							sc.factorL[p][q] = v;
							sc.factorL[q][p] = v;
						}
					}
					exact_internal::solveSymmetricPivotedLdlT( naPos, sc.factorL, sc.rhsSub, cfg_.pivotToleranceRel,
															   sc.diagD, sc.perm, sc.yTemp, sc.zTemp, sc.xPerm,
															   sc.solSub );
					++metrics.ldlFactorizations;

					uint32_t worstNeg = kExactStaticBodyIndex;
					double worstVal = -1.0e-12;
					for ( uint32_t p = 0u; p < naPos; ++p ) {
						const uint32_t kp = sc.activeList[p];
						if ( sc.posRowIsUnilateral[kp] != 0u && sc.solSub[p] < worstVal ) {
							worstVal = sc.solSub[p];
							worstNeg = kp;
						}
					}
					if ( worstNeg != kExactStaticBodyIndex ) {
						sc.posActive[worstNeg] = 0u;
						sc.posLambda[worstNeg] = 0.0;
						continue;
					}
					for ( uint32_t k = 0u; k < posCount; ++k ) {
						sc.posLambda[k] = 0.0;
					}
					for ( uint32_t p = 0u; p < naPos; ++p ) {
						const uint32_t kp = sc.activeList[p];
						sc.posLambda[kp] = ( sc.posRowIsUnilateral[kp] != 0u ) ? std::max( 0.0, sc.solSub[p] )
																			   : sc.solSub[p];
					}
					break;
				}

				// Accumulate net per-body position & orientation pseudo-impulses BEFORE applying SO(3)
				// exponential map so balanced contact-manifold torques cancel exactly with zero
				// non-commutative quaternion commutator error (NEVER modifies velocities!).
				for ( uint32_t bi = 0u; bi < bodyCount; ++bi ) {
					sc.posDeltaP[bi] = Vec3d{};
					sc.posDeltaTheta[bi] = Vec3d{};
				}
				for ( uint32_t k = 0u; k < posCount; ++k ) {
					const double pl = sc.posLambda[k];
					if ( pl == 0.0 ) {
						continue;
					}
					const uint32_t gRow = sc.posRowIndices[k];
					const auto& row = sc.rows[gRow];
					constraints[row.constraintIdx].splitPositionImpulse = pl;
					if ( row.bodyA != kExactStaticBodyIndex ) {
						sc.posDeltaP[row.bodyA] += row.wvA * pl;
						sc.posDeltaTheta[row.bodyA] += row.wwA * pl;
					}
					if ( row.bodyB != kExactStaticBodyIndex ) {
						sc.posDeltaP[row.bodyB] += row.wvB * pl;
						sc.posDeltaTheta[row.bodyB] += row.wwB * pl;
					}
				}
				for ( uint32_t bi = 0u; bi < bodyCount; ++bi ) {
					if ( bodies[bi].isStatic ) {
						continue;
					}
					bodies[bi].positionM += sc.posDeltaP[bi];
					if ( lengthSq( sc.posDeltaTheta[bi] ) > 1.0e-28 ) {
						bodies[bi].orientation =
							quatNormalize( quatMul( quatExp( 0.5 * sc.posDeltaTheta[bi] ), bodies[bi].orientation ) );
					}
				}
			}
		}

		result.status = converged ? ExactIslandStatus::Ok : ExactIslandStatus::DidNotConverge;
		result.metrics = metrics;
		result.stateCommitted = true;
		lastMetrics_ = metrics;
		lastStepResult_ = result;
		return result;
	}

	// ========================================================================
public:
	// 3. Full Self-Contained Zero-Allocation Critical-Island Simulation Step
	//    Combines Preflight Capacity Verification + Analytical Multi-Point Contact
	//    Detection + Implicit Midpoint Gyroscopic Integration + Direct Pivoted
	//    Block-LDL^T LCP + Baumgarte-Free Split-Impulse (with atomic rollback on failure)
	// ========================================================================
	[[nodiscard]] ExactIslandStepResult
	tryStepIsland( std::span<ExactRigidBody> bodies,
				   double dt,
				   bool enableGroundPlane = true,
				   double groundPlaneZ = 0.0,
				   double groundFriction = 0.6,
				   double groundRestitution = 0.0,
				   std::span<const ExactIslandConstraint> bilateralConstraints = {} ) noexcept {
		ExactIslandStepResult result{};
		const uint32_t maxBodiesCap = effectiveMaxBodies();
		const uint32_t maxConstraintsCap = effectiveMaxConstraints();
		result.requiredBodies = static_cast<uint32_t>(
			std::min<size_t>( bodies.size(), static_cast<size_t>( std::numeric_limits<uint32_t>::max() ) ) );
		result.requiredConstraints = static_cast<uint32_t>(
			std::min<size_t>( bilateralConstraints.size(),
							  static_cast<size_t>( std::numeric_limits<uint32_t>::max() ) ) );

		// Preflight input & body/bilateral capacity BEFORE mutating any body state.
		if ( !std::isfinite( dt ) || dt < 0.0 ) {
			result.status = ExactIslandStatus::InvalidInput;
			lastMetrics_ = result.metrics;
			lastStepResult_ = result;
			return result;
		}
		if ( bodies.size() > static_cast<size_t>( maxBodiesCap ) ) {
			result.status = ExactIslandStatus::BodyCapacityExceeded;
			lastMetrics_ = result.metrics;
			lastStepResult_ = result;
			return result;
		}
		if ( bilateralConstraints.size() > static_cast<size_t>( maxConstraintsCap ) ) {
			result.status = ExactIslandStatus::ConstraintCapacityExceeded;
			lastMetrics_ = result.metrics;
			lastStepResult_ = result;
			return result;
		}

		const uint32_t bodyCount = static_cast<uint32_t>( bodies.size() );
		if ( bodyCount == 0u || dt == 0.0 ) {
			result.status = ExactIslandStatus::Ok;
			result.metrics.converged = 1u;
			result.stateCommitted = true;
			lastMetrics_ = result.metrics;
			lastStepResult_ = result;
			return result;
		}

		// Step A (Preflight): Generate contacts & bilaterals BEFORE mutating any body velocity or pose!
		uint32_t totalConstraints = 0u;
		uint32_t totalNeededConstraints = 0u;
		for ( uint32_t k = 0u; k < static_cast<uint32_t>( bilateralConstraints.size() ); ++k ) {
			emitGeneratedConstraint( bilateralConstraints[k], totalConstraints, totalNeededConstraints,
									 maxConstraintsCap );
		}
		if ( enableGroundPlane ) {
			for ( uint32_t i = 0u; i < bodyCount; ++i ) {
				generateBodyGroundContacts( i, bodies[i], groundPlaneZ, groundFriction, groundRestitution,
											totalConstraints, totalNeededConstraints, maxConstraintsCap );
			}
		}
		for ( uint32_t i = 0u; i < bodyCount; ++i ) {
			for ( uint32_t j = i + 1u; j < bodyCount; ++j ) {
				generatePairContacts( i, bodies[i], j, bodies[j], totalConstraints, totalNeededConstraints,
									  maxConstraintsCap );
			}
		}
		result.requiredConstraints = totalNeededConstraints;
		if ( totalNeededConstraints > maxConstraintsCap ) {
			result.status = ExactIslandStatus::ConstraintCapacityExceeded;
			lastMetrics_ = result.metrics;
			lastStepResult_ = result;
			return result;
		}

		uint32_t totalNeededRows = 0u;
		for ( uint32_t ci = 0u; ci < totalConstraints; ++ci ) {
			totalNeededRows += ( scratch_->generatedConstraints[ci].kind == ExactConstraintContact ) ? 3u : 1u;
		}
		result.requiredScalarRows = totalNeededRows;
		if ( totalNeededRows > kExactIslandMaxScalarRows ) {
			result.status = ExactIslandStatus::ScalarRowCapacityExceeded;
			lastMetrics_ = result.metrics;
			lastStepResult_ = result;
			return result;
		}

		// Snapshot pre-step velocities into zero-alloc scratch so non-convergence rolls back atomically.
		for ( uint32_t i = 0u; i < bodyCount; ++i ) {
			scratch_->savedLinVel[i] = bodies[i].linearVelocityMps;
			scratch_->savedAngVel[i] = bodies[i].angularVelocityWorldRadS;
		}

		// Step B: Integrate gravity & implicit midpoint gyroscopic velocity update.
		for ( uint32_t i = 0u; i < bodyCount; ++i ) {
			ExactRigidBody& b = bodies[i];
			if ( b.isStatic ) {
				continue;
			}
			b.linearVelocityMps.z += cfg_.gravityMps2 * dt;
			if ( cfg_.enableImplicitMidpointGyro ) {
				const Vec3d w0Body = quatRotateInv( b.orientation, b.angularVelocityWorldRadS );
				Vec3d w1Body = w0Body;
				(void)solveBodyGyroVelocityMidpoint( b.localInertia, w0Body, Vec3d{}, dt, w1Body );
				b.angularVelocityWorldRadS = quatRotate( b.orientation, w1Body );
			}
		}

		// Step C: Exact Direct Pivoted Block-LDL^T LCP + Baumgarte-Free Split-Impulse Position Projection.
		const ExactIslandStepResult solveRes = solveImpl(
			bodies.subspan( 0u, bodyCount ),
			std::span<ExactIslandConstraint>( scratch_->generatedConstraints.data(), totalConstraints ), dt,
			nullptr );

		if ( !solveRes.stateCommitted ) {
			// Roll back pre-solve velocity integration so rejected steps leave body state untouched.
			for ( uint32_t i = 0u; i < bodyCount; ++i ) {
				bodies[i].linearVelocityMps = scratch_->savedLinVel[i];
				bodies[i].angularVelocityWorldRadS = scratch_->savedAngVel[i];
			}
			lastMetrics_ = solveRes.metrics;
			lastStepResult_ = solveRes;
			return solveRes;
		}

		// Step D: Symplectic position & SO(3) exponential-map orientation integration.
		for ( uint32_t i = 0u; i < bodyCount; ++i ) {
			ExactRigidBody& b = bodies[i];
			if ( b.isStatic ) {
				continue;
			}
			b.positionM += b.linearVelocityMps * dt;
			const Vec3d wBody = quatRotateInv( b.orientation, b.angularVelocityWorldRadS );
			const Quatd dq = quatExp( ( 0.5 * dt ) * wBody );
			b.orientation = quatNormalize( quatMul( b.orientation, dq ) );
		}

		lastMetrics_ = solveRes.metrics;
		lastStepResult_ = solveRes;
		return solveRes;
	}

	[[nodiscard]] ExactIslandSolveMetrics stepIsland( std::span<ExactRigidBody> bodies,
													  double dt,
													  bool enableGroundPlane = true,
													  double groundPlaneZ = 0.0,
													  double groundFriction = 0.6,
													  double groundRestitution = 0.0,
													  std::span<const ExactIslandConstraint> bilateralConstraints = {} ) noexcept {
		return tryStepIsland( bodies, dt, enableGroundPlane, groundPlaneZ, groundFriction, groundRestitution,
							  bilateralConstraints )
			.metrics;
	}

	[[nodiscard]] std::span<const ExactIslandConstraint> lastGeneratedConstraints() const noexcept {
		return std::span<const ExactIslandConstraint>( scratch_->generatedConstraints.data(),
													   lastMetrics_.constraintCount );
	}
};

} // namespace engine::physics::frontier
