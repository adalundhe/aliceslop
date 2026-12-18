#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_INTERACTIVE_BIO_AND_SLICING_PHYSICS_HPP_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIERNEXT_INTERACTIVE_BIO_AND_SLICING_PHYSICS_HPP_INCLUDED

// Host C++20 Strict Config Schema & Zero-Allocation Solvers for:
//  1. TendonGraspSolver (5-Finger Articulated Phalanx SDF Conforming + Force-Closure PGS
//     Tendon Tension Optimizer inside Coulomb Friction Cones + DualSense Haptic Mapping)
//  2. BladeContactMechanics (Anisotropic Cutting Drag, Edge-Alignment Angle, Atkins Slice-Push,
//     Glancing Armor Deflection via Critical Angle & Hardness Ratio, Steel-on-Steel Bind/Slide/Wind)

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/InteractiveBioAndSlicingPhysics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace engine::physics::frontier {

struct InteractiveBioAndSlicingPhysicsConfig {
	bool enabled = true;
	uint32_t graspPgsIterations = 48u;
	float fingerPadRadiusM = 0.0085f;
	float graspWrenchToleranceN = 2.0f;
	float graspTorqueWeight = 8.0f;
	float graspRegularization = 0.015f;
	float thumbMaxTendonForceN = 110.0f;
	float fingerMaxTendonForceN = 95.0f;
	float tendonMomentGain = 0.42f; // Moment-arm to fingertip lever transmission ratio

	float bladeFlatSlapAngleRad = 0.70f;
	float armorBaseCriticalAngleRad = 0.25f;
	float armorHardnessSlopeRad = 0.65f;
	float armorAlignmentSlopeRad = 0.75f;
	float bladeBindContactRadiusM = 0.035f;
	float bladeEdgeBiteFrictionBoost = 0.60f;
	float bladeBindClashSpeedMps = 4.5f;

	[[nodiscard]] bool operator==( const InteractiveBioAndSlicingPhysicsConfig& ) const noexcept = default;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return graspPgsIterations >= 4u && graspPgsIterations <= 512u && fingerPadRadiusM >= 0.002f &&
			   thumbMaxTendonForceN > 5.0f && fingerMaxTendonForceN > 5.0f && tendonMomentGain > 0.05f &&
			   tendonMomentGain <= 1.5f && bladeFlatSlapAngleRad > 0.1f &&
			   bladeFlatSlapAngleRad < 1.5f && bladeBindContactRadiusM > 0.001f;
	}

	[[nodiscard]] static engine::core::ConfigResult<InteractiveBioAndSlicingPhysicsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		InteractiveBioAndSlicingPhysicsConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.graspPgsIterations = r.requireUint( "grasp_pgs_iterations", 4u, 512u );
		c.fingerPadRadiusM = r.requireFloat( "finger_pad_radius_m", 0.002f, 0.03f );
		c.graspWrenchToleranceN = r.requireFloat( "grasp_wrench_tolerance_n", 0.05f, 50.0f );
		c.graspTorqueWeight = r.requireFloat( "grasp_torque_weight", 0.1f, 200.0f );
		c.graspRegularization = r.requireFloat( "grasp_regularization", 1.0e-4f, 1.0f );
		c.thumbMaxTendonForceN = r.requireFloat( "thumb_max_tendon_force_n", 5.0f, 500.0f );
		c.fingerMaxTendonForceN = r.requireFloat( "finger_max_tendon_force_n", 5.0f, 500.0f );
		c.tendonMomentGain = r.requireFloat( "tendon_moment_gain", 0.05f, 1.5f );

		c.bladeFlatSlapAngleRad = r.requireFloat( "blade_flat_slap_angle_rad", 0.15f, 1.5f );
		c.armorBaseCriticalAngleRad = r.requireFloat( "armor_base_critical_angle_rad", 0.05f, 1.0f );
		c.armorHardnessSlopeRad = r.requireFloat( "armor_hardness_slope_rad", 0.0f, 2.0f );
		c.armorAlignmentSlopeRad = r.requireFloat( "armor_alignment_slope_rad", 0.0f, 2.0f );
		c.bladeBindContactRadiusM = r.requireFloat( "blade_bind_contact_radius_m", 0.002f, 0.25f );
		c.bladeEdgeBiteFrictionBoost = r.requireFloat( "blade_edge_bite_friction_boost", 0.0f, 2.0f );
		c.bladeBindClashSpeedMps = r.requireFloat( "blade_bind_clash_speed_mps", 0.5f, 40.0f );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<InteractiveBioAndSlicingPhysicsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<InteractiveBioAndSlicingPhysicsConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const InteractiveBioAndSlicingPhysicsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<InteractiveBioAndSlicingPhysicsConfig>(
			"Physics/FrontierNext/InteractiveBioAndSlicingPhysics" );
	}
};

namespace bio_detail {

[[nodiscard]] inline simd_float3 safeNormalize( simd_float3 v, simd_float3 fallback ) noexcept {
	const float lenSq = simd_dot( v, v );
	if ( lenSq > 1.0e-12f ) {
		return v / std::sqrt( lenSq );
	}
	return fallback;
}

inline void buildContactBasis( simd_float3 n, simd_float3& outT1, simd_float3& outT2 ) noexcept {
	const float sign = std::copysign( 1.0f, n.z );
	const float a = -1.0f / ( sign + n.z );
	const float b = n.x * n.y * a;
	outT1 = simd_make_float3( 1.0f + sign * n.x * n.x * a, sign * b, -sign * n.x );
	outT2 = simd_make_float3( b, sign + n.y * n.y * a, -n.y );
}

// Analytical SDF & outward unit normal for Cylinder (hilt/rope), Ledge, Sphere, and Box targets.
[[nodiscard]] inline float evalGraspTargetSdf( const GraspTargetDesc& target, simd_float3 p,
											   simd_float3& outOutwardNormal ) noexcept {
	const simd_float3 ax = safeNormalize( target.primaryAxis, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	const simd_float3 d = p - target.centerM;

	if ( target.kind == kGraspTargetSphere ) {
		const float r = simd_length( d );
		outOutwardNormal = ( r > 1.0e-6f ) ? ( d / r ) : simd_make_float3( 0.0f, 0.0f, 1.0f );
		return r - std::max( 1.0e-3f, target.radiusM );
	}

	if ( target.kind == kGraspTargetCylinder ) {
		const float h = simd_dot( d, ax );
		const float hClamped = std::clamp( h, -target.halfLengthM, target.halfLengthM );
		const simd_float3 radial = d - hClamped * ax;
		const float radLen = simd_length( radial );
		const float r = std::max( 1.0e-3f, target.radiusM );
		const float dRad = radLen - r;
		const float dAx = std::fabs( h ) - target.halfLengthM;
		if ( dAx > 0.0f && dRad <= 0.0f ) {
			outOutwardNormal = ( h >= 0.0f ) ? ax : -ax;
			return dAx;
		}
		if ( radLen > 1.0e-6f ) {
			outOutwardNormal = radial / radLen;
		} else {
			simd_float3 t1{}, t2{};
			buildContactBasis( ax, t1, t2 );
			outOutwardNormal = t1;
		}
		const float outR = std::max( 0.0f, dRad );
		const float outA = std::max( 0.0f, dAx );
		const float outside = std::sqrt( outR * outR + outA * outA );
		const float inside = std::min( std::max( dRad, dAx ), 0.0f );
		return outside + inside;
	}

	// Build orthonormal frame for Ledge or Box.
	const simd_float3 topN = ax;
	const simd_float3 rawFront = target.secondaryAxis - simd_dot( target.secondaryAxis, topN ) * topN;
	const simd_float3 frontN = safeNormalize( rawFront, simd_make_float3( 0.0f, 1.0f, 0.0f ) );
	const simd_float3 rightN = safeNormalize( simd_cross( frontN, topN ), simd_make_float3( 1.0f, 0.0f, 0.0f ) );

	if ( target.kind == kGraspTargetLedge ) {
		// Ledge occupies local box: u in [-halfLengthM, +halfLengthM], v in [-depthZ, 0], w in [-depthY, 0]
		// rounded by lipRadiusM along its edges. Top face is v == 0 (+topN), front wall is w == 0 (+frontN).
		const float lip = std::clamp( target.radiusM, 0.002f, 0.05f );
		const float halfW = std::max( lip + 0.01f, target.halfLengthM );
		const float depthY = std::max( lip + 0.04f, target.halfExtentsM.y );
		const float depthZ = std::max( lip + 0.04f, target.halfExtentsM.z );

		const float u = simd_dot( d, rightN );
		const float v = simd_dot( d, topN ) + 0.5f * depthZ;
		const float w = simd_dot( d, frontN ) + 0.5f * depthY;

		const float bx = halfW - lip;
		const float by = 0.5f * depthZ - lip;
		const float bz = 0.5f * depthY - lip;

		const float qx = std::fabs( u ) - bx;
		const float qy = std::fabs( v ) - by;
		const float qz = std::fabs( w ) - bz;

		const float ox = std::max( qx, 0.0f );
		const float oy = std::max( qy, 0.0f );
		const float oz = std::max( qz, 0.0f );
		const float outLen = std::sqrt( ox * ox + oy * oy + oz * oz );

		simd_float3 localN{};
		if ( outLen > 1.0e-6f ) {
			localN = simd_make_float3( ( u >= 0.0f ? ox : -ox ) / outLen, ( v >= 0.0f ? oy : -oy ) / outLen,
									   ( w >= 0.0f ? oz : -oz ) / outLen );
		} else {
			if ( qy >= qx && qy >= qz ) {
				localN = simd_make_float3( 0.0f, v >= 0.0f ? 1.0f : -1.0f, 0.0f );
			} else if ( qz >= qx ) {
				localN = simd_make_float3( 0.0f, 0.0f, w >= 0.0f ? 1.0f : -1.0f );
			} else {
				localN = simd_make_float3( u >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f );
			}
		}
		outOutwardNormal = safeNormalize( localN.x * rightN + localN.y * topN + localN.z * frontN, topN );
		return outLen + std::min( std::max( qx, std::max( qy, qz ) ), 0.0f ) - lip;
	}

	// General oriented box.
	const float u = simd_dot( d, rightN );
	const float v = simd_dot( d, topN );
	const float w = simd_dot( d, frontN );
	const float qx = std::fabs( u ) - std::max( 0.005f, target.halfExtentsM.x );
	const float qy = std::fabs( v ) - std::max( 0.005f, target.halfExtentsM.z );
	const float qz = std::fabs( w ) - std::max( 0.005f, target.halfExtentsM.y );
	const float ox = std::max( qx, 0.0f );
	const float oy = std::max( qy, 0.0f );
	const float oz = std::max( qz, 0.0f );
	const float outLen = std::sqrt( ox * ox + oy * oy + oz * oz );
	simd_float3 localN{};
	if ( outLen > 1.0e-6f ) {
		localN = simd_make_float3( ( u >= 0.0f ? ox : -ox ) / outLen, ( v >= 0.0f ? oy : -oy ) / outLen,
								   ( w >= 0.0f ? oz : -oz ) / outLen );
	} else if ( qy >= qx && qy >= qz ) {
		localN = simd_make_float3( 0.0f, v >= 0.0f ? 1.0f : -1.0f, 0.0f );
	} else if ( qz >= qx ) {
		localN = simd_make_float3( 0.0f, 0.0f, w >= 0.0f ? 1.0f : -1.0f );
	} else {
		localN = simd_make_float3( u >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f );
	}
	outOutwardNormal = safeNormalize( localN.x * rightN + localN.y * topN + localN.z * frontN, topN );
	return outLen + std::min( std::max( qx, std::max( qy, qz ) ), 0.0f );
}

// Closest points between 3D line segments [a0, a1] and [b0, b1] (Christer Ericson RTCD exact algorithm).
inline void closestPointsBetweenSegments( simd_float3 a0, simd_float3 a1, simd_float3 b0, simd_float3 b1,
										  float& outS, float& outT, simd_float3& outPtA,
										  simd_float3& outPtB ) noexcept {
	const simd_float3 d1 = a1 - a0;
	const simd_float3 d2 = b1 - b0;
	const simd_float3 r = a0 - b0;
	const float a = simd_dot( d1, d1 );
	const float e = simd_dot( d2, d2 );
	const float f = simd_dot( d2, r );

	float s = 0.0f;
	float t = 0.0f;
	if ( a <= 1.0e-10f && e <= 1.0e-10f ) {
		s = 0.0f;
		t = 0.0f;
	} else if ( a <= 1.0e-10f ) {
		s = 0.0f;
		t = std::clamp( f / e, 0.0f, 1.0f );
	} else {
		const float c = simd_dot( d1, r );
		if ( e <= 1.0e-10f ) {
			t = 0.0f;
			s = std::clamp( -c / a, 0.0f, 1.0f );
		} else {
			const float b = simd_dot( d1, d2 );
			const float denom = a * e - b * b;
			if ( denom > 1.0e-10f ) {
				s = std::clamp( ( b * f - c * e ) / denom, 0.0f, 1.0f );
			} else {
				s = 0.5f;
			}
			t = ( b * s + f ) / e;
			if ( t < 0.0f ) {
				t = 0.0f;
				s = std::clamp( -c / a, 0.0f, 1.0f );
			} else if ( t > 1.0f ) {
				t = 1.0f;
				s = std::clamp( ( b - c ) / a, 0.0f, 1.0f );
			}
		}
	}
	outS = s;
	outT = t;
	outPtA = a0 + s * d1;
	outPtB = b0 + t * d2;
}

} // namespace bio_detail

// ============================================================================
// 1. TendonGraspSolver — 5-Finger Tendon-Driven Compliant Force-Closure Solver
// ============================================================================
class TendonGraspSolver {
	InteractiveBioAndSlicingPhysicsConfig cfg_{};

	struct FingerAnatomy {
		simd_float3 baseLocalM; // x = thumb axis, y = palm normal (+out), z = palm forward (+distal)
		simd_float3 flexDirLocal;
		std::array<float, kBioPhalangesPerFinger> lengthsM;
		std::array<float, kBioPhalangesPerFinger> maxAngleRad;
		float strengthWeight;
	};

	[[nodiscard]] static std::array<FingerAnatomy, kBioFingerCount> defaultAnatomy() noexcept {
		// Standard right-handed palm coordinates (x = radial/thumb, y = palm-normal, z = distal).
		// Thumb opposes from the radial/palmar side curving inward across (-x, +y, +z).
		return std::array<FingerAnatomy, kBioFingerCount>{ {
			// 0: Thumb (CMC/MCP/IP) — starts abducted/open, curls inward into palmar opposition
			FingerAnatomy{ simd_make_float3( 0.044f, 0.014f, 0.022f ),
						   simd_make_float3( -0.45f, 0.85f, 0.25f ),
						   { 0.038f, 0.030f, 0.022f },
						   { 1.35f, 1.40f, 1.30f },
						   1.15f },
			// 1: Index (MCP/PIP/DIP)
			FingerAnatomy{ simd_make_float3( 0.032f, 0.004f, 0.068f ),
						   simd_make_float3( -0.05f, 0.99f, 0.0f ),
						   { 0.042f, 0.025f, 0.019f },
						   { 1.55f, 1.80f, 1.35f },
						   1.00f },
			// 2: Middle
			FingerAnatomy{ simd_make_float3( 0.010f, 0.004f, 0.072f ),
						   simd_make_float3( 0.0f, 1.0f, 0.0f ),
						   { 0.046f, 0.027f, 0.020f },
						   { 1.55f, 1.80f, 1.35f },
						   1.08f },
			// 3: Ring
			FingerAnatomy{ simd_make_float3( -0.012f, 0.004f, 0.068f ),
						   simd_make_float3( 0.04f, 0.99f, 0.0f ),
						   { 0.042f, 0.025f, 0.019f },
						   { 1.55f, 1.80f, 1.35f },
						   0.90f },
			// 4: Little
			FingerAnatomy{ simd_make_float3( -0.034f, 0.004f, 0.060f ),
						   simd_make_float3( 0.08f, 0.99f, 0.0f ),
						   { 0.034f, 0.020f, 0.016f },
						   { 1.55f, 1.80f, 1.35f },
						   0.70f },
		} };
	}

	struct ActiveContact {
		simd_float3 posM{};
		simd_float3 nIntoObj{};
		simd_float3 t1{};
		simd_float3 t2{};
		float fnMax = 0.0f;
		float fn = 0.0f;
		float ft1 = 0.0f;
		float ft2 = 0.0f;
		float mu = 0.7f;
		int32_t fingerIdx = -1; // 0..4 for fingers, -1 for palm
	};

	// Exact Euclidean projection onto the 3D Coulomb second-order cone {(fn, ft) : ||ft|| <= mu*fn, fnFloor <= fn <= fnMax}.
	static void projectFrictionCone( float fn, float ft1, float ft2, float mu, float fnFloor, float fnMax,
									 float& outFn, float& outFt1, float& outFt2 ) noexcept {
		if ( mu <= 1.0e-6f ) {
			outFn = std::clamp( fn, fnFloor, fnMax );
			outFt1 = 0.0f;
			outFt2 = 0.0f;
			return;
		}
		float n = fn;
		float t1 = ft1;
		float t2 = ft2;
		float ftMag = std::sqrt( t1 * t1 + t2 * t2 );
		if ( ftMag > mu * n ) {
			if ( mu * ftMag + n <= 0.0f ) {
				n = 0.0f;
				t1 = 0.0f;
				t2 = 0.0f;
			} else {
				const float alpha = ( n + mu * ftMag ) / ( 1.0f + mu * mu );
				const float s = ( mu * alpha ) / std::max( 1.0e-12f, ftMag );
				n = alpha;
				t1 *= s;
				t2 *= s;
			}
		}
		n = std::clamp( n, fnFloor, fnMax );
		ftMag = std::sqrt( t1 * t1 + t2 * t2 );
		const float maxFt = mu * n;
		if ( ftMag > maxFt && ftMag > 1.0e-12f ) {
			const float s = maxFt / ftMag;
			t1 *= s;
			t2 *= s;
		}
		outFn = n;
		outFt1 = t1;
		outFt2 = t2;
	}

public:
	TendonGraspSolver() = default;
	explicit TendonGraspSolver( const InteractiveBioAndSlicingPhysicsConfig& cfg ) noexcept : cfg_( cfg ) {}

	void configure( const InteractiveBioAndSlicingPhysicsConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const InteractiveBioAndSlicingPhysicsConfig& config() const noexcept { return cfg_; }

	// Zero heap allocations: all phalanx kinematics and PGS force-closure run on fixed stack arrays.
	[[nodiscard]] GraspSolveResult solve( const HandGraspPoseInput& hand,
										  const GraspTargetDesc& target ) const noexcept {
		GraspSolveResult res{};
		if ( !cfg_.enabled ) {
			return res;
		}

		// Orthonormal hand basis (uX = thumb, uY = palm normal, uZ = palm forward).
		const simd_float3 uZ = bio_detail::safeNormalize( hand.palmForwardUnit, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
		const simd_float3 rawY = hand.palmNormalUnit - simd_dot( hand.palmNormalUnit, uZ ) * uZ;
		const simd_float3 uY = bio_detail::safeNormalize( rawY, simd_make_float3( 0.0f, 1.0f, 0.0f ) );
		const simd_float3 rawX = hand.palmThumbUnit - simd_dot( hand.palmThumbUnit, uZ ) * uZ -
								 simd_dot( hand.palmThumbUnit, uY ) * uY;
		const simd_float3 uX = bio_detail::safeNormalize( rawX, simd_cross( uY, uZ ) );

		const float scale = std::clamp( hand.handScale, 0.5f, 2.0f );
		const float padR = cfg_.fingerPadRadiusM * scale;
		const float effort = std::clamp( hand.gripEffort01, 0.0f, 1.0f );
		const float mu = std::clamp( target.frictionMu, 0.0f, 2.5f );

		const auto anatomy = defaultAnatomy();

		std::array<ActiveContact, kBioMaxGraspContacts> contacts{};
		uint32_t contactCount = 0u;

		// --------------------------------------------------------------------
		// Step 1: Contact-Conforming 3-Phalanx Finger Curl (Zero Clipping)
		// --------------------------------------------------------------------
		for ( uint32_t f = 0u; f < kBioFingerCount; ++f ) {
			const FingerAnatomy& fa = anatomy[f];
			FingerGraspState& fs = res.fingers[f];
			fs.maxTendonTensionN = ( f == 0u ) ? cfg_.thumbMaxTendonForceN
											   : ( cfg_.fingerMaxTendonForceN * fa.strengthWeight );

			const simd_float3 baseW = hand.palmCenterM +
									  scale * ( fa.baseLocalM.x * uX + fa.baseLocalM.y * uY + fa.baseLocalM.z * uZ );
			const simd_float3 flexW = bio_detail::safeNormalize(
				fa.flexDirLocal.x * uX + fa.flexDirLocal.y * uY + fa.flexDirLocal.z * uZ, uY );
			// Initial extended finger direction along uZ (thumb starts abducted slightly open away from palm).
			const simd_float3 extW =
				( f == 0u ) ? bio_detail::safeNormalize( 0.45f * uX - 0.40f * uY + 0.80f * uZ, uZ ) : uZ;
			// Ensure flexW is orthogonal to extW for clean planar flexion.
			const simd_float3 bendW =
				bio_detail::safeNormalize( flexW - simd_dot( flexW, extW ) * extW, uY );

			// Curl sequentially from proximal -> middle -> distal, stopping at surface SDF == padR.
			simd_float3 curOrigin = baseW;
			float cumAngle = 0.0f;
			bool fingerHit = false;
			simd_float3 bestHitPos{};
			simd_float3 bestHitOutNormal{};
			float bestPen = 0.0f;

			for ( uint32_t j = 0u; j < kBioPhalangesPerFinger; ++j ) {
				const float segL = fa.lengthsM[j] * scale;
				const float maxA = fa.maxAngleRad[j];
				constexpr uint32_t kSteps = 32u;

				float chosenA = 0.12f * maxA;
				const float minA = ( j > 0u ) ? -0.35f : 0.0f;
				float prevA = minA;
				bool segHit = false;
				simd_float3 hitN{};
				simd_float3 hitCenter{};
				float hitSdf = 1.0f;

				for ( uint32_t st = 0u; st <= kSteps; ++st ) {
					const float candA = minA + ( float( st ) / float( kSteps ) ) * ( maxA - minA );
					const float totalA = cumAngle + candA;
					const simd_float3 segDir = std::cos( totalA ) * extW + std::sin( totalA ) * bendW;
					const simd_float3 tipCenter = curOrigin + segL * segDir;
					simd_float3 outN{};
					const float sdf = bio_detail::evalGraspTargetSdf( target, tipCenter, outN );
					if ( sdf <= padR ) {
						// Binary search between prevA and candA to land precisely at sdf == padR (0 clipping).
						float lo = prevA;
						float hi = candA;
						hitSdf = sdf;
						hitN = outN;
						hitCenter = tipCenter;
						for ( uint32_t bi = 0u; bi < 10u; ++bi ) {
							const float mid = 0.5f * ( lo + hi );
							const float mTot = cumAngle + mid;
							const simd_float3 mDir = std::cos( mTot ) * extW + std::sin( mTot ) * bendW;
							const simd_float3 mPt = curOrigin + segL * mDir;
							simd_float3 mN{};
							const float mSdf = bio_detail::evalGraspTargetSdf( target, mPt, mN );
							if ( mSdf <= padR ) {
								hi = mid;
								hitSdf = mSdf;
								hitN = mN;
								hitCenter = mPt;
							} else {
								lo = mid;
							}
						}
						chosenA = std::max( 0.0f, hi );
						segHit = true;
						break;
					}
					prevA = candA;
					chosenA = std::max( 0.0f, candA );
				}

				fs.jointAnglesRad[j] = chosenA;
				cumAngle += chosenA;
				const simd_float3 finalDir = std::cos( cumAngle ) * extW + std::sin( cumAngle ) * bendW;
				curOrigin = curOrigin + segL * finalDir;

				if ( segHit ) {
					const float candPen = std::max( 0.0f, padR - hitSdf );
					if ( !fingerHit || candPen <= bestPen + 1.0e-4f ) {
						fingerHit = true;
						bestHitOutNormal = hitN;
						bestHitPos = hitCenter - hitSdf * hitN;
						bestPen = candPen;
					}
					if ( j == kBioPhalangesPerFinger - 1u ) {
						break;
					}
				}
			}

			// Fallback check: evaluate final fingertip proximity (within compliance envelope) for compliant grasp.
			if ( !fingerHit ) {
				simd_float3 outN{};
				const float tipSdf = bio_detail::evalGraspTargetSdf( target, curOrigin, outN );
				if ( tipSdf <= padR + 0.015f * scale ) {
					fingerHit = true;
					bestHitOutNormal = outN;
					bestHitPos = curOrigin - tipSdf * outN;
					bestPen = std::max( 0.0f, padR - tipSdf );
				}
			}

			if ( fingerHit ) {
				fs.inContact = true;
				fs.contactPosM = bestHitPos;
				fs.contactNormalIntoObj = -bestHitOutNormal;
				fs.penetrationDepthM = bestPen;
				res.maxPenetrationM = std::max( res.maxPenetrationM, bestPen );

				ActiveContact& c = contacts[contactCount++];
				c.posM = bestHitPos;
				c.nIntoObj = -bestHitOutNormal;
				bio_detail::buildContactBasis( c.nIntoObj, c.t1, c.t2 );
				c.fnMax = fs.maxTendonTensionN * cfg_.tendonMomentGain;
				c.mu = mu;
				c.fingerIdx = int32_t( f );
			}
		}

		// Optional palm opposition contact when palm pad touches/wraps the object (e.g., cylinder hilt / ledge wall).
		if ( hand.allowPalmOpposition && contactCount < kBioMaxGraspContacts ) {
			const simd_float3 palmPadCenter = hand.palmCenterM + ( 0.018f * scale ) * uZ + ( 0.010f * scale ) * uY;
			simd_float3 palmOutN{};
			const float palmSdf = bio_detail::evalGraspTargetSdf( target, palmPadCenter, palmOutN );
			if ( palmSdf <= 0.035f * scale ) {
				res.palmInContact = true;
				res.palmContactPosM = palmPadCenter - palmSdf * palmOutN;

				ActiveContact& pc = contacts[contactCount++];
				pc.posM = res.palmContactPosM;
				pc.nIntoObj = -palmOutN;
				bio_detail::buildContactBasis( pc.nIntoObj, pc.t1, pc.t2 );
				pc.fnMax = 180.0f;
				pc.mu = mu;
				pc.fingerIdx = -1;
			}
		}

		res.activeContactCount = contactCount;
		if ( contactCount == 0u ) {
			res.forceClosureAchieved = false;
			res.forceClosureMarginN = 0.0f;
			res.slipRisk01 = 1.0f;
			res.dualSenseTriggerResistance01 = 0.0f;
			return res;
		}

		// --------------------------------------------------------------------
		// Step 2: Augmented-Lagrangian 3x3 Block-Proximal SOCP Tendon Force-Closure Solver
		// --------------------------------------------------------------------
		simd_float3 contactCentroid = simd_make_float3( 0.0f, 0.0f, 0.0f );
		for ( uint32_t i = 0u; i < contactCount; ++i ) {
			contactCentroid += contacts[i].posM;
		}
		contactCentroid /= float( contactCount );
		const simd_float3 refCenter =
			( target.kind == kGraspTargetLedge ) ? contactCentroid : target.centerM;
		const simd_float3 reqForce = -hand.externalForceN;
		const simd_float3 reqTorque = -hand.externalTorqueNm;
		const float wT = cfg_.graspTorqueWeight;
		const float reg = cfg_.graspRegularization;

		// Dimensionally consistent torque weight (1 / R_grasp^2) balances N vs N*m across small hilts & wide ledges.
		float meanR2 = 0.0f;
		for ( uint32_t i = 0u; i < contactCount; ++i ) {
			const simd_float3 ri = contacts[i].posM - refCenter;
			meanR2 += simd_dot( ri, ri );
		}
		meanR2 /= float( contactCount );
		const float wTorqueSolve = std::max( wT, 1.0f / std::max( 1.0e-4f, meanR2 ) );

		// Active flexor fingers apply effort-scaled squeeze preload; passive palm pad opposes reaction without overpowering.
		const float regNFinger = reg * 2.0f;
		const float regNPalm = reg * 0.02f;
		const float regT = reg * 8.0f;
		constexpr float kConeInteriorWeight = 1.25f;
		constexpr float kConeInteriorFrac = 0.35f;

		simd_float3 fingerPreloadNet = simd_make_float3( 0.0f, 0.0f, 0.0f );
		for ( uint32_t i = 0u; i < contactCount; ++i ) {
			if ( contacts[i].fingerIdx >= 0 ) {
				fingerPreloadNet += ( contacts[i].fnMax * ( 0.55f * effort ) ) * contacts[i].nIntoObj;
			}
		}

		std::array<float, kBioMaxGraspContacts> fnPreload{};
		std::array<float, kBioMaxGraspContacts> fnFloor{};
		std::array<float, kBioMaxGraspContacts> regN{};
		std::array<float, kBioMaxGraspContacts> stepInvL{};

		simd_float3 sumF = simd_make_float3( 0.0f, 0.0f, 0.0f );
		simd_float3 sumTau = simd_make_float3( 0.0f, 0.0f, 0.0f );
		for ( uint32_t i = 0u; i < contactCount; ++i ) {
			const bool isPalm = ( contacts[i].fingerIdx < 0 );
			const simd_float3 ri = contacts[i].posM - refCenter;
			const float r2 = simd_dot( ri, ri );
			regN[i] = isPalm ? regNPalm : regNFinger;
			const float alphaMu = kConeInteriorFrac * contacts[i].mu;
			const float coneLip = kConeInteriorWeight * ( 1.0f + alphaMu * alphaMu );
			const float blockLip = 1.0f + wTorqueSolve * r2 + std::max( regN[i], regT ) + coneLip;
			stepInvL[i] = 1.0f / std::max( 1.0f, blockLip );

			if ( isPalm ) {
				fnPreload[i] = std::clamp( -simd_dot( fingerPreloadNet, contacts[i].nIntoObj ), 0.0f, contacts[i].fnMax );
				fnFloor[i] = 0.0f;
			} else {
				fnPreload[i] = contacts[i].fnMax * ( 0.55f * effort );
				fnFloor[i] = contacts[i].fnMax * ( 0.18f * effort );
			}
			contacts[i].fn = fnPreload[i];
			contacts[i].ft1 = 0.0f;
			contacts[i].ft2 = 0.0f;

			const simd_float3 fi = contacts[i].fn * contacts[i].nIntoObj;
			sumF += fi;
			sumTau += simd_cross( ri, fi );
		}

		simd_float3 lamF = simd_make_float3( 0.0f, 0.0f, 0.0f );
		simd_float3 lamTau = simd_make_float3( 0.0f, 0.0f, 0.0f );
		for ( uint32_t iter = 0u; iter < cfg_.graspPgsIterations; ++iter ) {
			for ( uint32_t i = 0u; i < contactCount; ++i ) {
				const simd_float3 ri = contacts[i].posM - refCenter;
				const simd_float3 rXn = simd_cross( ri, contacts[i].nIntoObj );
				const simd_float3 rXt1 = simd_cross( ri, contacts[i].t1 );
				const simd_float3 rXt2 = simd_cross( ri, contacts[i].t2 );

				const simd_float3 dF = ( sumF - reqForce ) + lamF;
				const simd_float3 dTau = ( sumTau - reqTorque ) + lamTau;

				float gN = simd_dot( dF, contacts[i].nIntoObj ) + wTorqueSolve * simd_dot( dTau, rXn ) +
						   regN[i] * ( contacts[i].fn - fnPreload[i] );
				float gT1 = simd_dot( dF, contacts[i].t1 ) + wTorqueSolve * simd_dot( dTau, rXt1 ) +
							regT * contacts[i].ft1;
				float gT2 = simd_dot( dF, contacts[i].t2 ) + wTorqueSolve * simd_dot( dTau, rXt2 ) +
							regT * contacts[i].ft2;

				// Smooth jointly-convex friction-cone interior barrier keeps contacts safely away from slip boundary.
				if ( contacts[i].mu > 1.0e-4f ) {
					const float ftMag = std::sqrt( contacts[i].ft1 * contacts[i].ft1 + contacts[i].ft2 * contacts[i].ft2 );
					const float safeLim = kConeInteriorFrac * contacts[i].mu * contacts[i].fn;
					if ( ftMag > safeLim && ftMag > 1.0e-7f ) {
						const float viol = ftMag - safeLim;
						const float invFt = 1.0f / ftMag;
						gN -= kConeInteriorWeight * kConeInteriorFrac * contacts[i].mu * viol;
						gT1 += kConeInteriorWeight * viol * ( contacts[i].ft1 * invFt );
						gT2 += kConeInteriorWeight * viol * ( contacts[i].ft2 * invFt );
					}
				}

				const float st = stepInvL[i];
				float newFn = 0.0f;
				float newFt1 = 0.0f;
				float newFt2 = 0.0f;
				projectFrictionCone( contacts[i].fn - st * gN, contacts[i].ft1 - st * gT1,
									 contacts[i].ft2 - st * gT2, contacts[i].mu, fnFloor[i], contacts[i].fnMax,
									 newFn, newFt1, newFt2 );

				const simd_float3 dFi = ( newFn - contacts[i].fn ) * contacts[i].nIntoObj +
										( newFt1 - contacts[i].ft1 ) * contacts[i].t1 +
										( newFt2 - contacts[i].ft2 ) * contacts[i].t2;
				sumF += dFi;
				sumTau += simd_cross( ri, dFi );

				contacts[i].fn = newFn;
				contacts[i].ft1 = newFt1;
				contacts[i].ft2 = newFt2;
			}

			if ( ( ( iter + 1u ) & 3u ) == 0u ) {
				lamF += 0.5f * ( sumF - reqForce );
				lamTau += 0.5f * ( sumTau - reqTorque );
				const float lamFLen = simd_length( lamF );
				if ( lamFLen > 500.0f ) {
					lamF *= ( 500.0f / lamFLen );
				}
				const float lamTauLen = simd_length( lamTau );
				if ( lamTauLen > 50.0f ) {
					lamTau *= ( 50.0f / lamTauLen );
				}
			}
		}

		// --------------------------------------------------------------------
		// Step 3: Evaluate Force-Closure Wrench Margin, Equilibrium & Haptics
		// --------------------------------------------------------------------
		simd_float3 totalF = simd_make_float3( 0.0f, 0.0f, 0.0f );
		simd_float3 totalTau = simd_make_float3( 0.0f, 0.0f, 0.0f );
		float totalTendonLoadN = 0.0f;
		float totalTendonCapN = 0.0f;
		float minConeSlackN = 1.0e9f;

		for ( uint32_t i = 0u; i < contactCount; ++i ) {
			const ActiveContact& c = contacts[i];
			const simd_float3 fi = c.fn * c.nIntoObj + c.ft1 * c.t1 + c.ft2 * c.t2;
			totalF += fi;
			totalTau += simd_cross( c.posM - refCenter, fi );

			const float ftMag = std::sqrt( c.ft1 * c.ft1 + c.ft2 * c.ft2 );
			const float slack = std::max( 0.0f, c.mu * c.fn - ftMag );
			minConeSlackN = std::min( minConeSlackN, slack );
			res.totalGripForceN += c.fn;

			if ( c.fingerIdx >= 0 && c.fingerIdx < int32_t( kBioFingerCount ) ) {
				FingerGraspState& fs = res.fingers[size_t( c.fingerIdx )];
				fs.contactForceN = fi;
				fs.normalForceN = c.fn;
				fs.tangentialForceN = ftMag;
				fs.frictionConeSlackN = slack;
				fs.tendonTensionN = std::clamp( c.fn / std::max( 0.05f, cfg_.tendonMomentGain ), 0.0f,
												fs.maxTendonTensionN );
				totalTendonLoadN += fs.tendonTensionN;
				totalTendonCapN += fs.maxTendonTensionN;
			} else {
				res.palmContactForceN = fi;
			}
		}

		const simd_float3 fErr = totalF + hand.externalForceN;
		const simd_float3 tErr = totalTau + hand.externalTorqueNm;
		res.wrenchResidualNorm = std::sqrt( simd_dot( fErr, fErr ) + wT * simd_dot( tErr, tErr ) );

		// Wrench-space omnidirectional resistance check over +/-X, +/-Y, +/-Z axes inside friction cones.
		const std::array<simd_float3, 6> probeDirs{ {
			simd_make_float3( 1.0f, 0.0f, 0.0f ),
			simd_make_float3( -1.0f, 0.0f, 0.0f ),
			simd_make_float3( 0.0f, 1.0f, 0.0f ),
			simd_make_float3( 0.0f, -1.0f, 0.0f ),
			simd_make_float3( 0.0f, 0.0f, 1.0f ),
			simd_make_float3( 0.0f, 0.0f, -1.0f ),
		} };
		float minDirResistanceN = 1.0e9f;
		for ( const simd_float3& dir : probeDirs ) {
			float dirSupportN = 0.0f;
			for ( uint32_t i = 0u; i < contactCount; ++i ) {
				const ActiveContact& c = contacts[i];
				const float dDotN = simd_dot( dir, c.nIntoObj );
				const float tanComp = std::sqrt( std::max( 0.0f, 1.0f - dDotN * dDotN ) );
				// A contact with positive normal force fn can exert normal force along nIntoObj
				// plus tangential friction force up to mu * fn in any perpendicular direction.
				const float maxProj = std::max( 0.0f, dDotN ) + c.mu * tanComp;
				dirSupportN += maxProj * c.fn;
			}
			minDirResistanceN = std::min( minDirResistanceN, dirSupportN );
		}

		// Force-closure requires >= 2 contacts, small equilibrium residual, positive cone slack &
		// positive omnidirectional cone-projected wrench resistance.
		const float rawMarginN = std::min( minConeSlackN, minDirResistanceN ) - res.wrenchResidualNorm;
		res.forceClosureMarginN = rawMarginN;
		res.forceClosureAchieved = ( contactCount >= 2u ) && ( res.wrenchResidualNorm <= cfg_.graspWrenchToleranceN ) &&
								   ( minDirResistanceN > 0.5f ) && ( rawMarginN > 0.0f );

		const float extMag = simd_length( hand.externalForceN );
		res.slipRisk01 = res.forceClosureAchieved
							 ? std::clamp( extMag / std::max( 1.0f, extMag + rawMarginN * 4.0f ), 0.0f, 0.95f )
							 : 1.0f;

		// DualSense adaptive trigger mapping: resistance scales with tendon load ratio + surface stiffness.
		const float loadFrac =
			( totalTendonCapN > 1.0f ) ? std::clamp( totalTendonLoadN / totalTendonCapN, 0.0f, 1.0f ) : 0.0f;
		const float stiffness01 = 1.0f / ( 1.0f + std::max( 0.0f, target.complianceMPerN ) * 2.5e4f );
		res.dualSenseTriggerResistance01 = std::clamp( 0.25f * stiffness01 + 0.75f * loadFrac, 0.0f, 1.0f );
		float avgClosure = 0.0f;
		uint32_t hitFingers = 0u;
		for ( uint32_t f = 0u; f < kBioFingerCount; ++f ) {
			if ( res.fingers[f].inContact ) {
				avgClosure += ( res.fingers[f].jointAnglesRad[0] + res.fingers[f].jointAnglesRad[1] ) / 3.2f;
				++hitFingers;
			}
		}
		res.dualSenseTriggerStartPos01 =
			( hitFingers > 0u ) ? std::clamp( 0.15f + 0.65f * ( avgClosure / float( hitFingers ) ), 0.1f, 0.85f )
								: 0.2f;
		return res;
	}
};

// ============================================================================
// 2. BladeContactMechanics — Cutting Drag, Armor Deflection & Parry Binding
// ============================================================================
class BladeContactMechanics {
	InteractiveBioAndSlicingPhysicsConfig cfg_{};

public:
	BladeContactMechanics() = default;
	explicit BladeContactMechanics( const InteractiveBioAndSlicingPhysicsConfig& cfg ) noexcept : cfg_( cfg ) {}

	void configure( const InteractiveBioAndSlicingPhysicsConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const InteractiveBioAndSlicingPhysicsConfig& config() const noexcept { return cfg_; }

	// Evaluates blade-edge alignment angle, anisotropic cutting resistance vs flat slap,
	// and glancing armor deflection via critical angle + blade/armor hardness ratio (0 heap allocs).
	[[nodiscard]] BladeCutResult evaluateCutOrDeflect( const BladePhysicsDesc& blade, simd_float3 bladeVelMps,
													   simd_float3 bladeAxisUnit, simd_float3 edgeDirUnit,
													   const CutTargetMaterialDesc& target ) const noexcept {
		BladeCutResult out{};
		out.exitVelocityMps = bladeVelMps;
		if ( !cfg_.enabled ) {
			return out;
		}
		const float speed = simd_length( bladeVelMps );
		if ( speed < 1.0e-4f ) {
			return out;
		}

		const simd_float3 axis = bio_detail::safeNormalize( bladeAxisUnit, simd_make_float3( 0.0f, 1.0f, 0.0f ) );
		const simd_float3 rawEdge = edgeDirUnit - simd_dot( edgeDirUnit, axis ) * axis;
		const simd_float3 edge = bio_detail::safeNormalize( rawEdge, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		const simd_float3 surfN =
			bio_detail::safeNormalize( target.surfaceNormalUnit, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
		const simd_float3 vDir = bladeVelMps / speed;

		// Edge-alignment angle theta_edge in [0, pi] between edge vector and transverse velocity v_perp.
		const float vDraw = simd_dot( bladeVelMps, axis );
		const simd_float3 vPerp = bladeVelMps - vDraw * axis;
		const float vPerpLen = simd_length( vPerp );
		const simd_float3 vPerpDir = ( vPerpLen > 1.0e-5f ) ? ( vPerp / vPerpLen ) : edge;
		const float cosEdge = std::clamp( simd_dot( edge, vPerpDir ), -1.0f, 1.0f );
		const float thetaEdge = std::acos( cosEdge );
		out.edgeAlignmentAngleRad = thetaEdge;

		// Atkins slice-push draw ratio reduces normal cutting resistance cleanly.
		const float xi = std::fabs( vDraw ) / std::max( 1.0e-3f, vPerpLen );
		out.slicePushRatio = xi;
		const float sliceFactor = 1.0f / std::sqrt( 1.0f + 0.65f * xi * xi );

		// Impact incidence angle phi_inc from target tangent plane: 0 = grazing, pi/2 = normal strike.
		const float vIntoSurf = -simd_dot( bladeVelMps, surfN );
		if ( vIntoSurf <= 1.0e-4f ) {
			return out;
		}
		const float sinInc = std::clamp( vIntoSurf / speed, 0.0f, 1.0f );
		const float phiInc = std::asin( sinInc );
		out.incidenceAngleRad = phiInc;

		// Critical bite angle from blade/target hardness ratio & edge misalignment.
		const float hardnessRatio = blade.hardnessHv / std::max( 1.0f, target.hardnessHv );
		const float phiCrit = std::clamp(
			cfg_.armorBaseCriticalAngleRad + cfg_.armorHardnessSlopeRad * std::max( 0.0f, 1.25f - hardnessRatio ) +
				cfg_.armorAlignmentSlopeRad * std::sin( std::min( thetaEdge, 0.5f * kBioPi ) ),
			0.08f, 1.48f );
		out.criticalDeflectAngleRad = phiCrit;

		const float keJ = 0.5f * std::max( 0.05f, blade.massKg ) * speed * speed;
		// Effective edge-contact width scales sharply with dullness and edge misalignment.
		const float sharp = std::clamp( blade.sharpness01, 0.05f, 1.0f );
		const float alignCos = std::max( 0.0f, cosEdge );
		const float edgeWidthM = ( 5.0e-5f / sharp ) + 0.008f * std::sin( std::min( thetaEdge, 0.5f * kBioPi ) );
		const float contactSpanM = std::min( 0.12f, blade.bladeLengthM * 0.2f );
		const float impactForceEstN = ( blade.massKg * vIntoSurf ) / 0.004f;
		const float edgePressurePa = impactForceEstN / std::max( 1.0e-7f, edgeWidthM * contactSpanM );

		// Wrist twisting torque proportional to misalignment edge x v_perp.
		out.twistTorqueNm = 0.18f * blade.chordWidthM * impactForceEstN * simd_cross( edge, vPerpDir );

		// 1. Check Glancing Armor Deflection (or armor too hard to bite).
		const bool armorDeflects =
			target.isArmor && ( phiInc < phiCrit || edgePressurePa < target.yieldStrengthPa || hardnessRatio < 0.75f );
		if ( armorDeflects ) {
			out.outcome = kBladeOutcomeGlancingDeflect;
			out.cutDepthM = 0.0f;
			const float e = blade.steelRestitution;
			const float jn = blade.massKg * ( 1.0f + e ) * vIntoSurf;
			out.deflectNormalImpulseNs = jn * surfN;
			const simd_float3 vTan = bladeVelMps + vIntoSurf * surfN;
			const float vTanLen = simd_length( vTan );
			const float fricDecel = std::min( vTanLen, target.frictionMu * ( 1.0f + e ) * vIntoSurf );
			const simd_float3 vTanPost =
				( vTanLen > 1.0e-5f ) ? ( vTan * ( ( vTanLen - fricDecel ) / vTanLen ) ) : simd_make_float3( 0.0f, 0.0f, 0.0f );
			out.exitVelocityMps = vTanPost + ( e * vIntoSurf ) * surfN;
			out.cuttingDragMagN = target.frictionMu * impactForceEstN;
			out.cuttingDragForceN = ( vTanLen > 1.0e-5f ) ? ( -out.cuttingDragMagN * ( vTan / vTanLen ) ) : simd_make_float3( 0.0f, 0.0f, 0.0f );
			out.sparkIntensity01 =
				std::clamp( ( vTanLen * target.hardnessHv ) / 6000.0f, 0.05f, 1.0f );
			return out;
		}

		// 2. Check Misaligned Flat Slap (edge rolled past flat-slap threshold -> blunt rebound, no cut).
		if ( thetaEdge >= cfg_.bladeFlatSlapAngleRad ) {
			out.outcome = kBladeOutcomeFlatSlap;
			out.cutDepthM = 0.0f;
			const float e = 0.35f;
			const float jn = blade.massKg * ( 1.0f + e ) * vIntoSurf;
			out.deflectNormalImpulseNs = jn * surfN;
			out.exitVelocityMps = bladeVelMps + ( ( 1.0f + e ) * vIntoSurf ) * surfN;
			out.cuttingDragMagN = impactForceEstN;
			out.cuttingDragForceN = -impactForceEstN * vDir;
			return out;
		}

		// 3. Anisotropic Cutting Mechanics (Fracture Toughness + Wedge Friction / cos^2(theta_edge)).
		const float alignPenalty = 1.0f / std::max( 0.15f, alignCos * alignCos );
		const float sharpPenalty = 1.0f / ( 0.25f + 0.75f * sharp );
		const float fractureForceN = target.fractureToughnessJPerM2 * contactSpanM;
		const float wedgeContactAreaM2 =
			contactSpanM * blade.chordWidthM * std::tan( blade.edgeBevelHalfAngleRad );
		const float wedgeFrictionForceN =
			target.frictionMu * ( 0.02f * target.yieldStrengthPa ) * wedgeContactAreaM2;

		const float totalCutDragN =
			std::max( 1.0f, sliceFactor * sharpPenalty * alignPenalty * ( fractureForceN + wedgeFrictionForceN ) );
		out.cuttingDragMagN = totalCutDragN;
		out.cuttingDragForceN = -totalCutDragN * vDir;

		const float rawDepthM = keJ / totalCutDragN;
		out.cutDepthM = std::min( target.thicknessM, rawDepthM );

		const float energyConsumedJ = totalCutDragN * out.cutDepthM;
		const float remKeJ = std::max( 0.0f, keJ - energyConsumedJ );
		const float exitSpeed = std::sqrt( ( 2.0f * remKeJ ) / std::max( 0.05f, blade.massKg ) );
		out.exitVelocityMps = vDir * exitSpeed;

		if ( rawDepthM >= target.thicknessM || out.cutDepthM >= 0.04f ) {
			out.outcome = kBladeOutcomeCleanCut;
		} else {
			out.outcome = kBladeOutcomeStalledCut;
		}
		return out;
	}

	// Solves live steel-on-steel blade-on-blade parry bind / slide / wind impulses (0 heap allocs).
	[[nodiscard]] BladeBindResult solveBladeOnBladeBind( const BladeMotionState& a, const BladeMotionState& b,
														 float dtS ) const noexcept {
		BladeBindResult out{};
		if ( !cfg_.enabled || dtS <= 0.0f ) {
			return out;
		}
		float sA = 0.5f;
		float sB = 0.5f;
		simd_float3 ptA{};
		simd_float3 ptB{};
		bio_detail::closestPointsBetweenSegments( a.hiltPosM, a.tipPosM, b.hiltPosM, b.tipPosM, sA, sB, ptA, ptB );

		const simd_float3 sep = ptA - ptB;
		const float dist = simd_length( sep );
		out.contactPosAM = ptA;
		out.contactPosBM = ptB;
		out.contactFracA01 = sA;
		out.contactFracB01 = sB;
		if ( dist > cfg_.bladeBindContactRadiusM ) {
			out.regime = kBladeBindNone;
			return out;
		}

		const simd_float3 axA = bio_detail::safeNormalize( a.tipPosM - a.hiltPosM, simd_make_float3( 0.0f, 1.0f, 0.0f ) );
		const simd_float3 axB = bio_detail::safeNormalize( b.tipPosM - b.hiltPosM, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		const simd_float3 crossAB = simd_cross( axA, axB );
		simd_float3 normalBToA =
			( dist > 1.0e-5f )
				? ( sep / dist )
				: bio_detail::safeNormalize( crossAB, simd_make_float3( 0.0f, 0.0f, 1.0f ) );

		// Contact-point velocities (COM approximated at 25% of blade length from hilt).
		const simd_float3 comA = a.hiltPosM + 0.25f * ( a.tipPosM - a.hiltPosM );
		const simd_float3 comB = b.hiltPosM + 0.25f * ( b.tipPosM - b.hiltPosM );
		const simd_float3 rA = ptA - comA;
		const simd_float3 rB = ptB - comB;
		const simd_float3 vContactA = a.linearVelMps + simd_cross( a.angularVelRadPerS, rA );
		const simd_float3 vContactB = b.linearVelMps + simd_cross( b.angularVelRadPerS, rB );
		const simd_float3 vRel = vContactA - vContactB;

		// Ensure normalBToA opposes closing velocity when blades are overlapping at dist ~ 0.
		float vn = simd_dot( vRel, normalBToA );
		if ( dist <= 1.0e-5f && vn > 0.0f ) {
			normalBToA = -normalBToA;
			vn = -vn;
		}
		out.contactNormalBToA = normalBToA;

		// Forte-vs-foible mechanical leverage ratio (closer to hilt = stronger lever arm).
		const float lenA = std::max( 0.1f, simd_length( a.tipPosM - a.hiltPosM ) );
		const float lenB = std::max( 0.1f, simd_length( b.tipPosM - b.hiltPosM ) );
		const float leverA = std::max( 0.08f, sA * lenA );
		const float leverB = std::max( 0.08f, sB * lenB );
		out.leverageRatioAOverB = leverB / leverA;

		const float invMassA = 1.0f / std::max( 0.1f, a.desc.massKg );
		const float invMassB = 1.0f / std::max( 0.1f, b.desc.massKg );
		const float invIA = 1.0f / std::max( 0.01f, a.desc.inertiaKgM2 );
		const float invIB = 1.0f / std::max( 0.01f, b.desc.inertiaKgM2 );

		const simd_float3 rAxN = simd_cross( rA, normalBToA );
		const simd_float3 rBxN = simd_cross( rB, normalBToA );
		const float kn = invMassA + invMassB + invIA * simd_dot( rAxN, rAxN ) + invIB * simd_dot( rBxN, rBxN );

		const float closingSpeed = std::max( 0.0f, -vn );
		const float pressImpulse = std::max( 0.0f, a.pressForceN + b.pressForceN ) * dtS;
		const float e = 0.5f * ( a.desc.steelRestitution + b.desc.steelRestitution );
		const float jn = ( ( 1.0f + e ) * closingSpeed ) / std::max( 1.0e-5f, kn ) + pressImpulse;
		out.normalImpulseMagNs = jn;

		// Edge-bite friction enhancement when sharp edges cross directly.
		const float edgeBite =
			std::fabs( simd_dot( a.edgeDirUnit, b.edgeDirUnit ) ) * 0.5f * ( a.desc.sharpness01 + b.desc.sharpness01 );
		const float muS = 0.5f * ( a.desc.steelFrictionStatic + b.desc.steelFrictionStatic ) *
						  ( 1.0f + cfg_.bladeEdgeBiteFrictionBoost * edgeBite );
		const float muK = 0.5f * ( a.desc.steelFrictionKinetic + b.desc.steelFrictionKinetic ) *
						  ( 1.0f + 0.5f * cfg_.bladeEdgeBiteFrictionBoost * edgeBite );

		const simd_float3 vTan = vRel - vn * normalBToA;
		const float vTanMag = simd_length( vTan );
		out.tangentialSlideSpeedMps = vTanMag;

		simd_float3 jtVec = simd_make_float3( 0.0f, 0.0f, 0.0f );
		if ( vTanMag > 1.0e-5f ) {
			const simd_float3 tDir = vTan / vTanMag;
			const simd_float3 rAxT = simd_cross( rA, tDir );
			const simd_float3 rBxT = simd_cross( rB, tDir );
			const float kt = invMassA + invMassB + invIA * simd_dot( rAxT, rAxT ) + invIB * simd_dot( rBxT, rBxT );
			const float jtStop = vTanMag / std::max( 1.0e-5f, kt );
			if ( closingSpeed >= cfg_.bladeBindClashSpeedMps ) {
				out.regime = kBladeBindClash;
				jtVec = -std::min( jtStop, muK * jn ) * tDir;
			} else if ( jtStop <= muS * jn ) {
				out.regime = kBladeBindLocked;
				jtVec = -jtStop * tDir;
			} else {
				out.regime = kBladeBindSliding;
				jtVec = -( muK * jn ) * tDir;
			}
		} else {
			out.regime = ( closingSpeed >= cfg_.bladeBindClashSpeedMps ) ? kBladeBindClash : kBladeBindLocked;
		}

		// Exact Newton's 3rd law linear & angular impulses + forte/foible winding torque.
		const simd_float3 totalImpulseOnA = jn * normalBToA + jtVec;
		out.linearImpulseOnANs = totalImpulseOnA;
		out.linearImpulseOnBNs = -totalImpulseOnA;
		out.angularImpulseOnANms = simd_cross( rA, out.linearImpulseOnANs );
		out.angularImpulseOnBNms = simd_cross( rB, out.linearImpulseOnBNs );

		// Winding torque: leverage advantage rotates opponent's blade offline around blade axis A.
		const float pressNet = std::max( 0.0f, a.pressForceN ) * out.leverageRatioAOverB -
							   std::max( 0.0f, b.pressForceN );
		out.windTorqueOnANm = ( pressNet * leverA * 0.25f ) * bio_detail::safeNormalize( crossAB, normalBToA );
		out.sparkIntensity01 =
			std::clamp( ( closingSpeed * 0.12f + vTanMag * 0.18f ) * std::min( 1.0f, jn * 0.25f ), 0.0f, 1.0f );
		return out;
	}
};

} // namespace engine::physics::frontier

#endif // ORRA_ENGINE_PHYSICS_FRONTIERNEXT_INTERACTIVE_BIO_AND_SLICING_PHYSICS_HPP_INCLUDED
