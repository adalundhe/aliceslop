#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_DIFFERENTIABLE_PHYSICS_ENGINE_H
#define ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_DIFFERENTIABLE_PHYSICS_ENGINE_H

// ============================================================================
// DifferentiablePhysicsEngine.h — Shared POD Types & Fixed-Capacity Adjoint
// Tape Structures for Analytical Reverse-Mode Differentiable Physics.
//
// Zero steady-state heap allocations: all rollout tape records are trivially
// copyable PODs stored in pre-allocated fixed-capacity contiguous buffers.
// ============================================================================

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace engine {
namespace physics {
namespace frontier {

inline constexpr uint32_t kDiffMaxArticulatedLinks = 8u;
inline constexpr uint32_t kDiffMaxOptimizerParams = 512u;
inline constexpr uint32_t kDiffMaxLbfgsHistory = 16u;

struct DiffVec2 {
	double x = 0.0;
	double y = 0.0;
};

struct DiffVec3 {
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;
};

inline constexpr DiffVec2 operator+( DiffVec2 a, DiffVec2 b ) noexcept {
	return DiffVec2{ a.x + b.x, a.y + b.y };
}
inline constexpr DiffVec2 operator-( DiffVec2 a, DiffVec2 b ) noexcept {
	return DiffVec2{ a.x - b.x, a.y - b.y };
}
inline constexpr DiffVec2 operator*( DiffVec2 a, double s ) noexcept {
	return DiffVec2{ a.x * s, a.y * s };
}
inline constexpr DiffVec2 operator*( double s, DiffVec2 a ) noexcept {
	return DiffVec2{ a.x * s, a.y * s };
}
inline constexpr double diffDot( DiffVec2 a, DiffVec2 b ) noexcept {
	return a.x * b.x + a.y * b.y;
}

inline constexpr DiffVec3 operator+( DiffVec3 a, DiffVec3 b ) noexcept {
	return DiffVec3{ a.x + b.x, a.y + b.y, a.z + b.z };
}
inline constexpr DiffVec3 operator-( DiffVec3 a, DiffVec3 b ) noexcept {
	return DiffVec3{ a.x - b.x, a.y - b.y, a.z - b.z };
}
inline constexpr DiffVec3 operator-( DiffVec3 a ) noexcept {
	return DiffVec3{ -a.x, -a.y, -a.z };
}
inline constexpr DiffVec3 operator*( DiffVec3 a, double s ) noexcept {
	return DiffVec3{ a.x * s, a.y * s, a.z * s };
}
inline constexpr DiffVec3 operator*( double s, DiffVec3 a ) noexcept {
	return DiffVec3{ a.x * s, a.y * s, a.z * s };
}
inline DiffVec3& operator+=( DiffVec3& a, DiffVec3 b ) noexcept {
	a.x += b.x;
	a.y += b.y;
	a.z += b.z;
	return a;
}
inline DiffVec3& operator-=( DiffVec3& a, DiffVec3 b ) noexcept {
	a.x -= b.x;
	a.y -= b.y;
	a.z -= b.z;
	return a;
}
inline constexpr double diffDot( DiffVec3 a, DiffVec3 b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline double diffNorm( DiffVec3 a ) noexcept {
	return std::sqrt( diffDot( a, a ) );
}

// ============================================================================
// Domain 1: Ballistic Projectile with Quadratic Drag & Wind
// ============================================================================
struct BallisticParams {
	DiffVec3 initialPos{ 0.0, 0.0, 1.5 };
	double launchSpeed = 25.0;       // v_0 (m/s)
	double launchAngleRad = 0.65;    // elevation angle theta (rad)
	double launchAzimuthRad = 0.0;   // horizontal azimuth phi (rad)
	double dragCoeffCd = 0.47;       // dimensionless drag coefficient C_d
	double dragAreaOver2Mass = 0.02; // (rho * A) / (2 * m) (1/m)
	DiffVec3 windVel{ -2.5, 0.8, 0.0 };
	DiffVec3 gravity{ 0.0, 0.0, -9.80665 };
	double dtS = 0.01;
	uint32_t steps = 120u;
	DiffVec3 targetPos{ 20.0, 0.0, 1.5 };
	DiffVec3 targetVel{ 0.0, 0.0, 0.0 };
	double terminalVelWeight = 0.0;
};

struct BallisticTapeRecord {
	DiffVec3 pos{};
	DiffVec3 vel{};
	DiffVec3 vRel{};
	double speedSmooth = 0.0;
};
static_assert( std::is_trivially_copyable_v<BallisticTapeRecord>, "BallisticTapeRecord must be POD" );

struct BallisticAdjointResult {
	double loss = 0.0;
	DiffVec3 finalPos{};
	DiffVec3 finalVel{};
	double dLoss_dLaunchSpeed = 0.0;
	double dLoss_dLaunchAngle = 0.0;
	double dLoss_dLaunchAzimuth = 0.0;
	double dLoss_dDragCoeffCd = 0.0;
	DiffVec3 dLoss_dWindVel{};
	DiffVec3 dLoss_dInitialPos{};
	bool valid = false;
};

// ============================================================================
// Domain 2: Rigid Body Impulses & Ground Bounce with Coulomb Friction
// ============================================================================
struct RigidBounceParams {
	DiffVec3 initialPos{ 0.0, 0.0, 1.8 };
	DiffVec3 initialVel{ 6.0, 1.5, -2.0 };
	DiffVec3 initialOmega{ -4.0, 8.0, 0.5 };
	double massKg = 1.2;
	double radiusM = 0.15;
	double inertiaKgM2 = 0.0108; // (2/5)*m*R^2 for solid sphere
	double frictionMu = 0.32;    // Coulomb friction coefficient mu
	double restitutionE = 0.68;  // Normal bounce restitution e
	DiffVec3 gravity{ 0.0, 0.0, -9.80665 };
	double dtS = 0.01;
	uint32_t steps = 100u;
	DiffVec3 targetPos{ 4.0, 0.5, 0.6 };
	DiffVec3 targetVel{ 2.0, 0.0, 0.0 };
	DiffVec3 targetOmega{ 0.0, 0.0, 0.0 };
	double posWeight = 1.0;
	double velWeight = 0.25;
	double omegaWeight = 0.05;
};

struct RigidBounceTapeRecord {
	DiffVec3 pos{};
	DiffVec3 vel{};
	DiffVec3 omega{};
	DiffVec3 vPre{};
	DiffVec3 omegaPre{};
	DiffVec3 vPlus{};
	double tau = 0.0;
	double vtx = 0.0;
	double vty = 0.0;
	double sT = 0.0;
	double jn = 0.0;
	uint8_t hit = 0u;
	uint8_t sliding = 0u;
	uint8_t tauUnclamped = 0u;
	uint8_t pad0 = 0u;
};
static_assert( std::is_trivially_copyable_v<RigidBounceTapeRecord>, "RigidBounceTapeRecord must be POD" );

struct RigidBounceAdjointResult {
	double loss = 0.0;
	DiffVec3 finalPos{};
	DiffVec3 finalVel{};
	DiffVec3 finalOmega{};
	DiffVec3 dLoss_dInitialVel{};
	DiffVec3 dLoss_dInitialOmega{};
	double dLoss_dFrictionMu = 0.0;
	double dLoss_dRestitutionE = 0.0;
	uint32_t bounceCount = 0u;
	bool valid = false;
};

// ============================================================================
// Domain 3: 2-Link / N-Link Articulated Pendulum/Limb Torque Rollout
// ============================================================================
struct ArticulatedLimbSpec {
	uint32_t linkCount = 2u;
	std::array<double, kDiffMaxArticulatedLinks> lengthsM{ 0.6, 0.5, 0.4, 0.3, 0.25, 0.2, 0.2, 0.2 };
	std::array<double, kDiffMaxArticulatedLinks> comDistM{ 0.3, 0.25, 0.2, 0.15, 0.125, 0.1, 0.1, 0.1 };
	std::array<double, kDiffMaxArticulatedLinks> massesKg{ 1.5, 1.0, 0.8, 0.6, 0.5, 0.4, 0.4, 0.4 };
	std::array<double, kDiffMaxArticulatedLinks> inertiasKgM2{ 0.045, 0.020833, 0.010667, 0.0045,
															   0.0026, 0.00133, 0.00133, 0.00133 };
	std::array<double, kDiffMaxArticulatedLinks> initAnglesRad{ -1.2, 0.4, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
	std::array<double, kDiffMaxArticulatedLinks> initVelRadS{ 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
	std::array<double, kDiffMaxArticulatedLinks> pdTargetAnglesRad{ 0.2, -0.3, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
	double kp = 6.0;
	double kd = 1.2;
	double gravityMps2 = 9.80665;
	double dtS = 0.01;
	uint32_t steps = 60u;
	DiffVec2 targetEndEffector{ 0.75, 0.45 };
	double terminalVelWeight = 0.02;
	double torqueRegWeight = 1.0e-4;
};

struct ArticulatedTapeRecord {
	std::array<double, kDiffMaxArticulatedLinks> theta{};
	std::array<double, kDiffMaxArticulatedLinks> dtheta{};
	std::array<double, kDiffMaxArticulatedLinks> ddtheta{};
	std::array<double, kDiffMaxArticulatedLinks> qRel{};
	std::array<double, kDiffMaxArticulatedLinks> dqRel{};
	// Lower-triangular Cholesky factor L of M(theta) = L * L^T (row-major N x N).
	std::array<double, kDiffMaxArticulatedLinks * kDiffMaxArticulatedLinks> cholL{};
};
static_assert( std::is_trivially_copyable_v<ArticulatedTapeRecord>, "ArticulatedTapeRecord must be POD" );

struct ArticulatedAdjointResult {
	double loss = 0.0;
	DiffVec2 finalEndEffector{};
	double dLoss_dKp = 0.0;
	double dLoss_dKd = 0.0;
	bool valid = false;
};

// ============================================================================
// Domain 4: Mass-Spring / Cloth Silhouette Rollout
// ============================================================================
struct DiffClothSpring {
	uint32_t a = 0u;
	uint32_t b = 0u;
	double restLengthM = 0.2;
	double stiffnessWeight = 1.0;
};
static_assert( std::is_trivially_copyable_v<DiffClothSpring>, "DiffClothSpring must be POD" );

struct DiffClothParams {
	double kStretch = 120.0;
	double cDamp = 1.8;
	DiffVec3 windForce{ 2.5, 0.4, 0.1 };
	DiffVec3 gravity{ 0.0, 0.0, -9.80665 };
	double dtS = 0.005;
	uint32_t steps = 50u;
};

struct DiffClothAdjointResult {
	double loss = 0.0;
	double dLoss_dKStretch = 0.0;
	double dLoss_dCDamp = 0.0;
	DiffVec3 dLoss_dWindForce{};
	bool valid = false;
};

} // namespace frontier
} // namespace physics
} // namespace engine

#endif // ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_DIFFERENTIABLE_PHYSICS_ENGINE_H
