#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_NON_EUCLIDEAN_AND_MULTI_FRAME_PHYSICS_HPP_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIERNEXT_NON_EUCLIDEAN_AND_MULTI_FRAME_PHYSICS_HPP_INCLUDED

// Host C++20 Strict Config Schema & Zero-Allocation Solvers for:
//  - Spherical Planetary Gravity, Rotating Coriolis/Centrifugal/Euler Frames (RK4)
//  - Zero-G Magnetic-Boot Surface Lock & Curved-Hull Alignment
//  - Seamless Split-Collider Portal Physics (Exact SO(3) + Scale, Energy & Momentum Conservation)
//  - Local Time-Dilation Bubbles (C^2 Quintic Hermite, Conservative Proper-Momentum Scaling)

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/NonEuclideanAndMultiFramePhysics.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace engine::physics::frontier {

struct NonEuclideanAndMultiFramePhysicsConfig {
	bool enabled = true;
	uint32_t maxGravityFrames = 32u;
	uint32_t maxPortalPairs = 32u;
	uint32_t maxTimeBubbles = 64u;
	uint32_t maxBodies = 512u;

	float minTimeScale = 0.01f;
	float maxTimeScale = 4.0f;
	float portalCrossingCooldownS = 0.015f;
	float portalApertureMarginM = 0.02f;

	float magBootDefaultHoldForceN = 1800.0f;
	float magBootDefaultEngageRangeM = 0.25f;
	float magBootFalloffDistM = 0.04f;
	float magBootAlignStiffnessNmPerRad = 220.0f;
	float magBootAlignDampingNmsPerRad = 28.0f;

	[[nodiscard]] bool operator==( const NonEuclideanAndMultiFramePhysicsConfig& ) const noexcept = default;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return maxGravityFrames >= 1u && maxPortalPairs >= 1u && maxTimeBubbles >= 1u && maxBodies >= 1u &&
			   minTimeScale > 0.0f && minTimeScale <= 1.0f && maxTimeScale >= 1.0f &&
			   portalCrossingCooldownS >= 0.0f && magBootDefaultHoldForceN > 0.0f &&
			   magBootDefaultEngageRangeM > 0.0f && magBootFalloffDistM > 1.0e-4f;
	}

	[[nodiscard]] static engine::core::ConfigResult<NonEuclideanAndMultiFramePhysicsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		NonEuclideanAndMultiFramePhysicsConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.maxGravityFrames = r.requireUint( "max_gravity_frames", 1u, 1024u );
		c.maxPortalPairs = r.requireUint( "max_portal_pairs", 1u, 1024u );
		c.maxTimeBubbles = r.requireUint( "max_time_bubbles", 1u, 1024u );
		c.maxBodies = r.requireUint( "max_bodies", 1u, 65536u );

		c.minTimeScale = r.requireFloat( "min_time_scale", 1.0e-3f, 1.0f );
		c.maxTimeScale = r.requireFloat( "max_time_scale", 1.0f, 32.0f );
		c.portalCrossingCooldownS = r.requireFloat( "portal_crossing_cooldown_s", 0.0f, 0.5f );
		c.portalApertureMarginM = r.requireFloat( "portal_aperture_margin_m", 0.0f, 0.5f );

		c.magBootDefaultHoldForceN = r.requireFloat( "mag_boot_default_hold_force_n", 10.0f, 50000.0f );
		c.magBootDefaultEngageRangeM = r.requireFloat( "mag_boot_default_engage_range_m", 0.01f, 5.0f );
		c.magBootFalloffDistM = r.requireFloat( "mag_boot_falloff_dist_m", 0.002f, 1.0f );
		c.magBootAlignStiffnessNmPerRad =
			r.requireFloat( "mag_boot_align_stiffness_nm_per_rad", 1.0f, 5000.0f );
		c.magBootAlignDampingNmsPerRad = r.requireFloat( "mag_boot_align_damping_nms_per_rad", 0.0f, 500.0f );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<NonEuclideanAndMultiFramePhysicsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<NonEuclideanAndMultiFramePhysicsConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const NonEuclideanAndMultiFramePhysicsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<NonEuclideanAndMultiFramePhysicsConfig>(
			"Physics/FrontierNext/NonEuclideanAndMultiFramePhysics" );
	}
};

// ============================================================================
// 1. Arbitrary Gravity & Non-Inertial Rotating-Frame Acceleration Evaluators
// ============================================================================

[[nodiscard]] inline simd_float3 evalGravityFrameAcceleration( const GravityFrameDesc& frame,
															   simd_float3 worldPosM,
															   simd_float3 worldVelMps ) noexcept {
	if ( !frame.active || frame.kind == kGravityFrameZeroG ) {
		return simd_make_float3( 0.0f, 0.0f, 0.0f );
	}
	if ( frame.kind == kGravityFrameUniform ) {
		return frame.uniformGravityMps2;
	}
	const simd_float3 r = worldPosM - frame.originM;
	const float dist = simd_length( r );
	if ( dist > frame.influenceRadiusM ) {
		return simd_make_float3( 0.0f, 0.0f, 0.0f );
	}
	if ( frame.kind == kGravityFrameSphericalPlanet ) {
		const float rCore = std::max( 1.0e-3f, frame.coreRadiusM );
		if ( dist < rCore ) {
			// Uniform-density solid sphere interior: g(r) = -(G*M / R_core^3) * r (smooth at origin).
			const float invR3 = 1.0f / ( rCore * rCore * rCore );
			return -( frame.muGravM3PerS2 * invR3 ) * r;
		}
		const float invR3 = 1.0f / ( dist * dist * dist );
		return -( frame.muGravM3PerS2 * invR3 ) * r;
	}
	// kGravityFrameRotatingRing: exact centrifugal + Coriolis + Euler fictitious accelerations!
	//   a_cent  = -Omega x (Omega x r)
	//   a_cor   = -2 * (Omega x v)
	//   a_euler = -Omega_dot x r
	const simd_float3 omegaXr = simd_cross( frame.angularVelRadPerS, r );
	const simd_float3 aCent = -simd_cross( frame.angularVelRadPerS, omegaXr );
	const simd_float3 aCor = -2.0f * simd_cross( frame.angularVelRadPerS, worldVelMps );
	const simd_float3 aEuler = -simd_cross( frame.angularAccelRadPerS2, r );
	return aCent + aCor + aEuler;
}

// ============================================================================
// 2. Zero-G Magnetic-Boot Surface Lock Solver
// ============================================================================

[[nodiscard]] inline MagBootLockResult
evaluateMagBootLock( const NonEuclideanAndMultiFramePhysicsConfig& cfg, simd_float3 bodyPosM,
					 simd_float3 bodyUpUnit, simd_float3 bodyAngularVelRadPerS, float bodyColliderRadiusM,
					 const MagBootHullSurface& surface, bool bootsEnabled, simd_float3 externalForceOnBodyN,
					 float customHoldForceN = 0.0f, float customEngageRangeM = 0.0f ) noexcept {
	MagBootLockResult out{};
	const simd_float3 nSurf =
		ne_detail::neSafeNormalize( surface.outwardNormalUnit, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	const simd_float3 bUp = ne_detail::neSafeNormalize( bodyUpUnit, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	const float dist = simd_dot( bodyPosM - surface.pointOnSurfaceM, nSurf ) - std::max( 0.0f, bodyColliderRadiusM );
	out.surfaceDistanceM = dist;

	const float cosAlign = std::clamp( simd_dot( bUp, nSurf ), -1.0f, 1.0f );
	out.alignmentErrorRad = std::acos( cosAlign );

	const float maxHold = ( customHoldForceN > 0.0f ) ? customHoldForceN : cfg.magBootDefaultHoldForceN;
	const float engageR = ( customEngageRangeM > 0.0f ) ? customEngageRangeM : cfg.magBootDefaultEngageRangeM;

	if ( !cfg.enabled || !bootsEnabled || !surface.ferromagnetic || dist > engageR ) {
		out.locked = false;
		return out;
	}

	const float dPos = std::max( 0.0f, dist );
	const float d0 = std::max( 1.0e-4f, cfg.magBootFalloffDistM );
	const float falloff = d0 / ( dPos + d0 );
	const float holdMagN = maxHold * falloff * falloff;
	out.holdStrengthN = holdMagN;

	// External outward pull trying to rip the boots off the hull.
	const float pullAwayN = std::max( 0.0f, simd_dot( externalForceOnBodyN, nSurf ) );
	if ( pullAwayN > holdMagN ) {
		out.locked = false;
		out.holdingForceN = -holdMagN * nSurf;
		return out;
	}

	out.locked = true;
	out.holdingForceN = -holdMagN * nSurf;
	const float netNormalClampN = std::max( 0.0f, holdMagN - pullAwayN );
	out.maxTangentialTractionN = std::max( 0.0f, surface.frictionMu ) * netNormalClampN;

	// Smooth PD orientation torque aligning bodyUp -> nSurf even upside down on curved hulls.
	const simd_float3 rotAxis = simd_cross( bUp, nSurf );
	const float sinErr = simd_length( rotAxis );
	simd_float3 alignAxis{};
	if ( sinErr > 1.0e-5f ) {
		alignAxis = rotAxis / sinErr;
	} else if ( cosAlign < 0.0f ) {
		// Exactly 180 deg inverted: pick any orthogonal axis to flip smoothly onto hull normal.
		const simd_float3 ref = ( std::fabs( nSurf.x ) < 0.9f ) ? simd_make_float3( 1.0f, 0.0f, 0.0f )
																: simd_make_float3( 0.0f, 1.0f, 0.0f );
		alignAxis = ne_detail::neSafeNormalize( simd_cross( nSurf, ref ), simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	}
	out.alignTorqueNm = cfg.magBootAlignStiffnessNmPerRad * out.alignmentErrorRad * alignAxis -
						cfg.magBootAlignDampingNmsPerRad * bodyAngularVelRadPerS;
	return out;
}

// ============================================================================
// 3. Exact Portal Pair Transform (SO(3) Proper Rotation + Scale) & Splitting
// ============================================================================

[[nodiscard]] inline PortalPairTransform buildPortalPairTransform( PortalGateDesc gateA, PortalGateDesc gateB,
																   uint32_t pairId = 0u ) noexcept {
	auto normalizeGate = []( PortalGateDesc& g ) {
		g.normalUnit = ne_detail::neSafeNormalize( g.normalUnit, simd_make_float3( 0.0f, 1.0f, 0.0f ) );
		const simd_float3 rawUp = g.upUnit - simd_dot( g.upUnit, g.normalUnit ) * g.normalUnit;
		g.upUnit = ne_detail::neSafeNormalize( rawUp, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
		// Enforce right-handed basis: det([right, up, normal]) == +1 -> right = cross(up, normal).
		g.rightUnit = ne_detail::neSafeNormalize( simd_cross( g.upUnit, g.normalUnit ),
												  simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		g.apertureScale = std::max( 0.05f, g.apertureScale );
	};
	normalizeGate( gateA );
	normalizeGate( gateB );

	const simd_float3x3 basisA = simd_matrix( gateA.rightUnit, gateA.upUnit, gateA.normalUnit );
	const simd_float3x3 basisB = simd_matrix( gateB.rightUnit, gateB.upUnit, gateB.normalUnit );
	// 180-deg rotation around local up (+V): flips inward normal (-W_A) -> outward normal (+W_B)
	// and flips local right (+U_A) -> (-U_B), preserving det(F) = (-1)*(+1)*(-1) = +1 (NO mirroring!).
	const simd_float3x3 flipY180 = ne_detail::makeDiagonalMat3( -1.0f, 1.0f, -1.0f );

	PortalPairTransform pt{};
	pt.gateA = gateA;
	pt.gateB = gateB;
	pt.rotAtoB = simd_mul( basisB, simd_mul( flipY180, simd_transpose( basisA ) ) );
	pt.rotBtoA = simd_transpose( pt.rotAtoB );
	pt.quatAtoB = ne_detail::quatFromMat3( pt.rotAtoB );
	pt.quatBtoA = ne_detail::quatConjugate( pt.quatAtoB );
	pt.scaleAtoB = gateB.apertureScale / gateA.apertureScale;
	pt.scaleBtoA = gateA.apertureScale / gateB.apertureScale;
	pt.pairId = pairId;
	return pt;
}

[[nodiscard]] inline bool isPointInsidePortalAperture( const PortalGateDesc& gate, simd_float3 p,
													   float marginM = 0.0f ) noexcept {
	const simd_float3 d = p - gate.centerM;
	const float u = simd_dot( d, gate.rightUnit );
	const float v = simd_dot( d, gate.upUnit );
	return std::fabs( u ) <= ( gate.halfWidthM + marginM ) && std::fabs( v ) <= ( gate.halfHeightM + marginM );
}

// Transforms a rigid body across portal A->B (fromAtoB == true) or B->A (fromAtoB == false),
// preserving exact kinetic energy, linear momentum norm, and angular momentum norm.
inline void transformBodyAcrossPortal( MultiFrameRigidBody& body, const PortalPairTransform& pair,
									   bool fromAtoB ) noexcept {
	const PortalGateDesc& src = fromAtoB ? pair.gateA : pair.gateB;
	const PortalGateDesc& dst = fromAtoB ? pair.gateB : pair.gateA;
	const simd_float3x3 R = fromAtoB ? pair.rotAtoB : pair.rotBtoA;
	const simd_float4 qRot = fromAtoB ? pair.quatAtoB : pair.quatBtoA;
	const float s = fromAtoB ? pair.scaleAtoB : pair.scaleBtoA;

	body.posM = dst.centerM + s * simd_mul( R, body.posM - src.centerM );
	body.orientQuat = ne_detail::quatNormalize( ne_detail::quatMul( qRot, body.orientQuat ) );
	body.properVelMps = simd_mul( R, body.properVelMps );
	body.worldVelMps = simd_mul( R, body.worldVelMps );
	body.angularVelRadPerS = simd_mul( R, body.angularVelRadPerS );
	body.worldInertiaKgM2 = simd_mul( R, simd_mul( body.worldInertiaKgM2, simd_transpose( R ) ) );
	body.colliderRadiusM *= s;
	++body.portalTransferCount;
}

[[nodiscard]] inline PortalGhostClone buildPortalGhostClone( const MultiFrameRigidBody& body,
															 const PortalPairTransform& pair,
															 bool bodyIsAtGateA ) noexcept {
	PortalGhostClone ghost{};
	const PortalGateDesc& src = bodyIsAtGateA ? pair.gateA : pair.gateB;
	const PortalGateDesc& dst = bodyIsAtGateA ? pair.gateB : pair.gateA;
	const simd_float3x3 R = bodyIsAtGateA ? pair.rotAtoB : pair.rotBtoA;
	const simd_float4 qRot = bodyIsAtGateA ? pair.quatAtoB : pair.quatBtoA;
	const float s = bodyIsAtGateA ? pair.scaleAtoB : pair.scaleBtoA;

	ghost.posM = dst.centerM + s * simd_mul( R, body.posM - src.centerM );
	ghost.orientQuat = ne_detail::quatNormalize( ne_detail::quatMul( qRot, body.orientQuat ) );
	ghost.velMps = simd_mul( R, body.properVelMps );
	ghost.angularVelRadPerS = simd_mul( R, body.angularVelRadPerS );
	ghost.worldInertiaKgM2 = simd_mul( R, simd_mul( body.worldInertiaKgM2, simd_transpose( R ) ) );
	ghost.colliderRadiusM = body.colliderRadiusM * s;
	ghost.sourcePortalPairId = pair.pairId;
	ghost.exitIsGateB = bodyIsAtGateA;
	ghost.valid = true;
	return ghost;
}

// Applies a collision impulse experienced by the ghost collider on the exit side directly back onto
// the primary body through exact inverse portal rotation R^T!
inline void applyImpulseFromGhostCollider( MultiFrameRigidBody& primaryBody, const PortalPairTransform& pair,
										   const PortalGhostClone& ghost, simd_float3 ghostLinearImpulseNs,
										   simd_float3 ghostContactPointM ) noexcept {
	if ( !ghost.valid || primaryBody.massKg <= 1.0e-6f ) {
		return;
	}
	const simd_float3x3 Rback = ghost.exitIsGateB ? pair.rotBtoA : pair.rotAtoB;
	const float sBack = ghost.exitIsGateB ? pair.scaleBtoA : pair.scaleAtoB;
	const simd_float3 jPrimary = simd_mul( Rback, ghostLinearImpulseNs );
	primaryBody.properVelMps += jPrimary / primaryBody.massKg;
	primaryBody.worldVelMps = primaryBody.localTimeScale * primaryBody.properVelMps;

	const simd_float3 rGhost = ghostContactPointM - ghost.posM;
	const simd_float3 rPrimary = sBack * simd_mul( Rback, rGhost );
	const simd_float3 angImpulse = simd_cross( rPrimary, jPrimary );
	// Solve I * dOmega = angImpulse using exact 3x3 inverse when invertible.
	const float detI = simd_determinant( primaryBody.worldInertiaKgM2 );
	if ( std::fabs( detI ) > 1.0e-10f ) {
		primaryBody.angularVelRadPerS += simd_mul( simd_inverse( primaryBody.worldInertiaKgM2 ), angImpulse );
	}
}

// Splits an articulated limb / weapon / rope segment [segStartM, segEndM] straddling gateA into
// primary side-A and transformed side-B sub-segments (preserving exact length for scale == 1).
[[nodiscard]] inline SplitPortalSegmentResult
splitArticulatedSegmentAcrossPortal( simd_float3 segStartM, simd_float3 segEndM,
									 const PortalPairTransform& pair, bool enterGateA = true ) noexcept {
	SplitPortalSegmentResult out{};
	out.segAStartM = segStartM;
	out.segAEndM = segEndM;
	const PortalGateDesc& src = enterGateA ? pair.gateA : pair.gateB;
	const PortalGateDesc& dst = enterGateA ? pair.gateB : pair.gateA;
	const simd_float3x3 R = enterGateA ? pair.rotAtoB : pair.rotBtoA;
	const float s = enterGateA ? pair.scaleAtoB : pair.scaleBtoA;

	const float d0 = simd_dot( segStartM - src.centerM, src.normalUnit );
	const float d1 = simd_dot( segEndM - src.centerM, src.normalUnit );
	if ( !( d0 > 0.0f && d1 < 0.0f ) ) {
		return out;
	}
	const float t = d0 / std::max( 1.0e-8f, d0 - d1 );
	const simd_float3 hitA = segStartM + t * ( segEndM - segStartM );
	if ( !isPointInsidePortalAperture( src, hitA ) ) {
		return out;
	}
	out.splitAcrossPortal = true;
	out.splitFraction01 = t;
	out.segAStartM = segStartM;
	out.segAEndM = hitA;
	out.segBStartM = dst.centerM + s * simd_mul( R, hitA - src.centerM );
	out.segBEndM = dst.centerM + s * simd_mul( R, segEndM - src.centerM );
	return out;
}

// ============================================================================
// 4. Local Time-Dilation Field (C^2 Quintic Hermite & Conservative Momentum)
// ============================================================================

[[nodiscard]] inline TimeDilationSample
evaluateTimeDilationAtPoint( std::span<const TimeDilationBubble> bubbles, simd_float3 worldPosM,
							 float minTimeScale = 0.01f, float maxTimeScale = 4.0f ) noexcept {
	TimeDilationSample out{};
	out.timeScaleGamma = 1.0f;
	out.gradGammaPerM = simd_make_float3( 0.0f, 0.0f, 0.0f );

	for ( const auto& b : bubbles ) {
		if ( !b.active ) {
			continue;
		}
		const simd_float3 delta = worldPosM - b.centerM;
		const float r = simd_length( delta );
		const float rIn = std::max( 0.0f, b.innerRadiusM );
		const float rOut = std::max( rIn + 1.0e-3f, b.outerRadiusM );
		if ( r >= rOut ) {
			continue;
		}
		++out.influencingBubbles;
		const float gCore = std::clamp( b.coreTimeScale, minTimeScale, maxTimeScale );
		if ( r <= rIn ) {
			out.timeScaleGamma *= gCore;
			continue;
		}
		// Smooth C^2 quintic Hermite: s(u) = 6u^5 - 15u^4 + 10u^3, s'(u) = 30 u^2 (u-1)^2.
		const float invSpan = 1.0f / ( rOut - rIn );
		const float u = std::clamp( ( r - rIn ) * invSpan, 0.0f, 1.0f );
		const float s = u * u * u * ( u * ( 6.0f * u - 15.0f ) + 10.0f );
		const float dsDu = 30.0f * u * u * ( u - 1.0f ) * ( u - 1.0f );
		const float gLocal = gCore + ( 1.0f - gCore ) * s;
		const float dgDr = ( 1.0f - gCore ) * dsDu * invSpan;

		// Product rule gradient: grad(G * g_i) = g_i * grad(G) + G * grad(g_i).
		const simd_float3 rHat = ( r > 1.0e-6f ) ? ( delta / r ) : simd_make_float3( 1.0f, 0.0f, 0.0f );
		out.gradGammaPerM = gLocal * out.gradGammaPerM + out.timeScaleGamma * ( dgDr * rHat );
		out.timeScaleGamma *= gLocal;
	}
	out.timeScaleGamma = std::clamp( out.timeScaleGamma, minTimeScale, maxTimeScale );
	return out;
}

// Conservative momentum-preserving impulse transfer across a time-dilation boundary.
// Returns proper impulse on body A and exact opposite proper impulse on body B so total
// proper momentum P_A + P_B is strictly conserved regardless of local dilation factors.
inline void computeConservativeDilationBoundaryImpulses( simd_float3 properImpulseOnANs, float gammaA,
														 float gammaB, simd_float3& outWorldEffImpulseA,
														 simd_float3& outWorldEffImpulseB ) noexcept {
	const float gA = std::max( 1.0e-3f, gammaA );
	const float gB = std::max( 1.0e-3f, gammaB );
	// Effective world-frame delta-v impulse scales with each body's local dilation rate while
	// proper momentum change dP_properA = +J, dP_properB = -J remains strictly zero-sum!
	outWorldEffImpulseA = gA * properImpulseOnANs;
	outWorldEffImpulseB = -gB * properImpulseOnANs;
}

// ============================================================================
// NonEuclideanPhysicsWorld — Unified Zero-Steady-State-Alloc Multi-Frame Solver
// ============================================================================
class NonEuclideanPhysicsWorld {
	NonEuclideanAndMultiFramePhysicsConfig cfg_{};
	std::vector<GravityFrameDesc> gravityFrames_{};
	std::vector<PortalPairTransform> portalPairs_{};
	std::vector<TimeDilationBubble> timeBubbles_{};
	std::vector<MultiFrameRigidBody> bodies_{};
	std::vector<PortalGhostClone> ghostClones_{};

	[[nodiscard]] simd_float3 totalFieldAcceleration( simd_float3 posM, simd_float3 velMps ) const noexcept {
		simd_float3 acc = simd_make_float3( 0.0f, 0.0f, 0.0f );
		for ( const auto& fr : gravityFrames_ ) {
			acc += evalGravityFrameAcceleration( fr, posM, velMps );
		}
		return acc;
	}

	// Exact RK4 step for a body under arbitrary spherical / rotating-Coriolis / uniform gravity frames.
	void integrateBodyRk4( MultiFrameRigidBody& b, float dtLocalS ) const noexcept {
		const simd_float3 x0 = b.posM;
		const simd_float3 v0 = b.properVelMps;

		const simd_float3 k1x = v0;
		const simd_float3 k1v = totalFieldAcceleration( x0, v0 );

		const simd_float3 x2 = x0 + ( 0.5f * dtLocalS ) * k1x;
		const simd_float3 v2 = v0 + ( 0.5f * dtLocalS ) * k1v;
		const simd_float3 k2x = v2;
		const simd_float3 k2v = totalFieldAcceleration( x2, v2 );

		const simd_float3 x3 = x0 + ( 0.5f * dtLocalS ) * k2x;
		const simd_float3 v3 = v0 + ( 0.5f * dtLocalS ) * k2v;
		const simd_float3 k3x = v3;
		const simd_float3 k3v = totalFieldAcceleration( x3, v3 );

		const simd_float3 x4 = x0 + dtLocalS * k3x;
		const simd_float3 v4 = v0 + dtLocalS * k3v;
		const simd_float3 k4x = v4;
		const simd_float3 k4v = totalFieldAcceleration( x4, v4 );

		b.posM = x0 + ( dtLocalS / 6.0f ) * ( k1x + 2.0f * k2x + 2.0f * k3x + k4x );
		b.properVelMps = v0 + ( dtLocalS / 6.0f ) * ( k1v + 2.0f * k2v + 2.0f * k3v + k4v );

		// Integrate orientation quaternion from angular velocity: dq/dt = 0.5 * (omega, 0) * q.
		const float wMag = simd_length( b.angularVelRadPerS );
		if ( wMag > 1.0e-7f ) {
			const float halfAngle = 0.5f * wMag * dtLocalS;
			const simd_float3 axis = b.angularVelRadPerS / wMag;
			const simd_float4 dq = simd_make_float4( axis.x * std::sin( halfAngle ), axis.y * std::sin( halfAngle ),
													 axis.z * std::sin( halfAngle ), std::cos( halfAngle ) );
			b.orientQuat = ne_detail::quatNormalize( ne_detail::quatMul( dq, b.orientQuat ) );
		}
	}

public:
	NonEuclideanPhysicsWorld() = default;
	explicit NonEuclideanPhysicsWorld( const NonEuclideanAndMultiFramePhysicsConfig& cfg ) { configure( cfg ); }

	void configure( const NonEuclideanAndMultiFramePhysicsConfig& cfg ) {
		cfg_ = cfg;
		gravityFrames_.clear();
		portalPairs_.clear();
		timeBubbles_.clear();
		bodies_.clear();
		ghostClones_.clear();
		if ( cfg_.enabled ) {
			gravityFrames_.reserve( cfg_.maxGravityFrames );
			portalPairs_.reserve( cfg_.maxPortalPairs );
			timeBubbles_.reserve( cfg_.maxTimeBubbles );
			bodies_.reserve( cfg_.maxBodies );
			ghostClones_.reserve( cfg_.maxBodies );
		}
	}

	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] const NonEuclideanAndMultiFramePhysicsConfig& config() const noexcept { return cfg_; }

	uint32_t addGravityFrame( const GravityFrameDesc& frame ) noexcept {
		if ( !cfg_.enabled || gravityFrames_.size() >= cfg_.maxGravityFrames ) {
			return kNeInvalidId;
		}
		const uint32_t id = uint32_t( gravityFrames_.size() );
		gravityFrames_.push_back( frame );
		return id;
	}

	uint32_t addPortalPair( const PortalGateDesc& gateA, const PortalGateDesc& gateB ) noexcept {
		if ( !cfg_.enabled || portalPairs_.size() >= cfg_.maxPortalPairs ) {
			return kNeInvalidId;
		}
		const uint32_t id = uint32_t( portalPairs_.size() );
		portalPairs_.push_back( buildPortalPairTransform( gateA, gateB, id ) );
		return id;
	}

	uint32_t addTimeDilationBubble( const TimeDilationBubble& bubble ) noexcept {
		if ( !cfg_.enabled || timeBubbles_.size() >= cfg_.maxTimeBubbles ) {
			return kNeInvalidId;
		}
		const uint32_t id = uint32_t( timeBubbles_.size() );
		timeBubbles_.push_back( bubble );
		return id;
	}

	uint32_t addBody( const MultiFrameRigidBody& body ) noexcept {
		if ( !cfg_.enabled || bodies_.size() >= cfg_.maxBodies ) {
			return kNeInvalidId;
		}
		const uint32_t id = uint32_t( bodies_.size() );
		bodies_.push_back( body );
		const TimeDilationSample td =
			evaluateTimeDilationAtPoint( timeBubbles_, body.posM, cfg_.minTimeScale, cfg_.maxTimeScale );
		bodies_.back().localTimeScale = td.timeScaleGamma;
		bodies_.back().worldVelMps = td.timeScaleGamma * bodies_.back().properVelMps;
		ghostClones_.push_back( PortalGhostClone{} );
		return id;
	}

	[[nodiscard]] MultiFrameRigidBody& body( uint32_t id ) noexcept { return bodies_[id]; }
	[[nodiscard]] const MultiFrameRigidBody& body( uint32_t id ) const noexcept { return bodies_[id]; }
	[[nodiscard]] const PortalGhostClone& ghostClone( uint32_t bodyId ) const noexcept {
		return ghostClones_[bodyId];
	}
	[[nodiscard]] const PortalPairTransform& portalPair( uint32_t pairId ) const noexcept {
		return portalPairs_[pairId];
	}
	[[nodiscard]] std::span<const TimeDilationBubble> timeBubbles() const noexcept { return timeBubbles_; }

	// Zero steady-state heap allocations: advances all bodies with smooth local time dilation,
	// RK4 gravity/Coriolis/centrifugal integration, continuous portal-plane crossing & ghost cloning!
	void step( float dtGlobalS ) noexcept {
		if ( !cfg_.enabled || dtGlobalS <= 0.0f || bodies_.empty() ) {
			return;
		}

		for ( size_t bi = 0u; bi < bodies_.size(); ++bi ) {
			MultiFrameRigidBody& b = bodies_[bi];
			PortalGhostClone& ghost = ghostClones_[bi];
			ghost.valid = false;
			b.straddlingPortal = false;
			b.activePortalPairId = kNeInvalidId;
			if ( b.portalCooldownS > 0.0f ) {
				b.portalCooldownS = std::max( 0.0f, b.portalCooldownS - dtGlobalS );
			}

			// 1. Midpoint local time dilation gamma(x) -> dt_local = gamma(x) * dt_global.
			const TimeDilationSample td0 =
				evaluateTimeDilationAtPoint( timeBubbles_, b.posM, cfg_.minTimeScale, cfg_.maxTimeScale );
			const simd_float3 midPos = b.posM + ( 0.5f * td0.timeScaleGamma * dtGlobalS ) * b.properVelMps;
			const TimeDilationSample tdMid =
				evaluateTimeDilationAtPoint( timeBubbles_, midPos, cfg_.minTimeScale, cfg_.maxTimeScale );
			const float dtLocal = tdMid.timeScaleGamma * dtGlobalS;

			const MultiFrameRigidBody preStep = b;
			const simd_float3 prevPos = b.posM;
			integrateBodyRk4( b, dtLocal );
			b.properTimeAccumS += dtLocal;

			// 2. Continuous portal-plane crossing detection & exact energy-conserving handoff!
			if ( b.portalCooldownS <= 0.0f ) {
				for ( const auto& pair : portalPairs_ ) {
					if ( !pair.gateA.active || !pair.gateB.active ) {
						continue;
					}
					bool crossed = false;
					bool fromAtoB = true;
					float hitFrac = 0.0f;

					auto checkGateCross = [&]( const PortalGateDesc& gate, bool isGateA ) -> bool {
						const float dPrev = simd_dot( prevPos - gate.centerM, gate.normalUnit );
						const float dCurr = simd_dot( b.posM - gate.centerM, gate.normalUnit );
						if ( dPrev >= 0.0f && dCurr < 0.0f ) {
							const float frac = dPrev / std::max( 1.0e-8f, dPrev - dCurr );
							const simd_float3 hitPt = prevPos + frac * ( b.posM - prevPos );
							if ( isPointInsidePortalAperture( gate, hitPt, cfg_.portalApertureMarginM ) ) {
								hitFrac = frac;
								fromAtoB = isGateA;
								return true;
							}
						}
						return false;
					};

					if ( checkGateCross( pair.gateA, true ) || checkGateCross( pair.gateB, false ) ) {
						crossed = true;
					}

					if ( crossed ) {
						// Exact TOI split: integrate up to crossing plane, transform state, integrate remainder.
						const float dtHit = hitFrac * dtLocal;
						const float dtRem = ( 1.0f - hitFrac ) * dtLocal;
						b = preStep;
						if ( dtHit > 1.0e-7f ) {
							integrateBodyRk4( b, dtHit );
						}
						transformBodyAcrossPortal( b, pair, fromAtoB );
						if ( dtRem > 1.0e-7f ) {
							integrateBodyRk4( b, dtRem );
						}
						b.properTimeAccumS += dtLocal;
						b.portalCooldownS = cfg_.portalCrossingCooldownS;
						break;
					}
				}
			}

			// 3. Split-collider straddling detection -> spawn linked ghost clone on exit portal side!
			for ( const auto& pair : portalPairs_ ) {
				if ( !pair.gateA.active || !pair.gateB.active ) {
					continue;
				}
				const float dA = std::fabs( simd_dot( b.posM - pair.gateA.centerM, pair.gateA.normalUnit ) );
				if ( dA < b.colliderRadiusM &&
					 isPointInsidePortalAperture( pair.gateA, b.posM, cfg_.portalApertureMarginM ) ) {
					b.straddlingPortal = true;
					b.straddlingGateA = true;
					b.activePortalPairId = pair.pairId;
					ghost = buildPortalGhostClone( b, pair, true );
					break;
				}
				const float dB = std::fabs( simd_dot( b.posM - pair.gateB.centerM, pair.gateB.normalUnit ) );
				if ( dB < b.colliderRadiusM &&
					 isPointInsidePortalAperture( pair.gateB, b.posM, cfg_.portalApertureMarginM ) ) {
					b.straddlingPortal = true;
					b.straddlingGateA = false;
					b.activePortalPairId = pair.pairId;
					ghost = buildPortalGhostClone( b, pair, false );
					break;
				}
			}

			// 4. Refresh apparent world velocity from final local dilation factor gamma(x_new).
			const TimeDilationSample td1 =
				evaluateTimeDilationAtPoint( timeBubbles_, b.posM, cfg_.minTimeScale, cfg_.maxTimeScale );
			b.localTimeScale = td1.timeScaleGamma;
			b.worldVelMps = b.localTimeScale * b.properVelMps;
		}
	}
};

} // namespace engine::physics::frontier

#endif // ORRA_ENGINE_PHYSICS_FRONTIERNEXT_NON_EUCLIDEAN_AND_MULTI_FRAME_PHYSICS_HPP_INCLUDED
