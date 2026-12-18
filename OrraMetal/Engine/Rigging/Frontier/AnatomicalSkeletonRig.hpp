#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Rigging/FullBodyIK.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace engine::rigging::frontier {

using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;
using engine::core::V3;

// ============================================================================
// OrraMetal True Functional Musculoskeletal & Tendon-Sliding Rig
//
// Zero-allocation anatomical kinematics solvers operating on real skeletal
// geometry and PoseBuffer:
//   1. Scapulothoracic Ribcage-Gliding Shoulder Solver:
//      - Exact 2:1 Inman scapulohumeral rhythm (180 deg elevation -> ~120 deg
//        glenohumeral + ~60 deg scapulothoracic upward rotation)
//      - Analytical Newton ellipsoid surface projection keeping the scapula
//        gliding tangentially on the thoracic ribcage (|err| < 0.01 cm!)
//   2. Breathing Ribcage + Coupled Spine Torsion Spline:
//      - Regional cervical/thoracic/lumbar flexion, bend & twist distribution
//      - Bucket-handle lateral rib expansion, pump-handle sternum lift &
//        diaphragm excursion coupled to breathing phase + exertion!
//   3. Anatomical Foot-Arch, Metatarsal Roll (relevé/demi-pointe) & Toe-Splay:
//      - Heel rocker -> midfoot arch load compression & windlass stiffening ->
//        metatarsal break (demi-pointe) keeping toes planted flat on floorZ ->
//        subtalar pronation/supination slope adaptation & forefoot toe splay!
//   4. Carpal-Arch Hand & Coupled Finger-Tendon Rig:
//      - Palmar metacarpal cupping arch (4th/5th CMC)
//      - Oblique retinacular coupled PIP -> DIP tendon flexion (~0.67 ratio)
//      - 2-axis saddle CMC thumb opposition with exact index-fingertip pinch!
// ============================================================================

inline constexpr float kAnatPi = 3.14159265358979323846f;
inline constexpr float kAnatDegToRad = kAnatPi / 180.0f;
inline constexpr float kAnatRadToDeg = 180.0f / kAnatPi;

struct AnatomicalSkeletonRigConfig {
	float scapulohumeralRatio = 2.0f; // 2:1 GH:ST rhythm
	float clavicleElevRatio = 0.55f;
	float clavicleMaxElevDeg = 35.0f;
	float clavicleMaxRollDeg = 30.0f;
	uint32_t ellipsoidNewtonIters = 8u;
	float breathRibLateralCm = 1.1f;
	float breathSternumAnteriorCm = 0.9f;
	float breathDiaphragmDescentCm = 1.6f;
	float breathExertionGain = 1.35f;
	float maxArchCompressionCm = 0.85f;
	float windlassArchLiftCm = 0.55f;
	float maxDemiPointeDeg = 72.0f;
	float maxAnklePronationDeg = 22.0f;
	float maxToeSplayDeg = 12.0f;
	float dipToPipCouplingRatio = 0.67f;
	float maxCarpalCupDeg = 24.0f;
	float maxThumbCmcPronationDeg = 55.0f;

	[[nodiscard]] static engine::core::ConfigResult<AnatomicalSkeletonRigConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AnatomicalSkeletonRigConfig c{};
		c.scapulohumeralRatio = r.requireFloat( "scapulohumeral_ratio", 1.f, 4.f );
		c.clavicleElevRatio = r.requireFloat( "clavicle_elev_ratio", 0.1f, 1.f );
		c.clavicleMaxElevDeg = r.requireFloat( "clavicle_max_elev_deg", 5.f, 60.f );
		c.clavicleMaxRollDeg = r.requireFloat( "clavicle_max_roll_deg", 0.f, 60.f );
		c.ellipsoidNewtonIters = r.requireUint( "ellipsoid_newton_iters", 1u, 32u );
		c.breathRibLateralCm = r.requireFloat( "breath_rib_lateral_cm", 0.f, 5.f );
		c.breathSternumAnteriorCm = r.requireFloat( "breath_sternum_anterior_cm", 0.f, 5.f );
		c.breathDiaphragmDescentCm = r.requireFloat( "breath_diaphragm_descent_cm", 0.f, 6.f );
		c.breathExertionGain = r.requireFloat( "breath_exertion_gain", 0.f, 4.f );
		c.maxArchCompressionCm = r.requireFloat( "max_arch_compression_cm", 0.f, 3.f );
		c.windlassArchLiftCm = r.requireFloat( "windlass_arch_lift_cm", 0.f, 3.f );
		c.maxDemiPointeDeg = r.requireFloat( "max_demi_pointe_deg", 10.f, 89.f );
		c.maxAnklePronationDeg = r.requireFloat( "max_ankle_pronation_deg", 0.f, 45.f );
		c.maxToeSplayDeg = r.requireFloat( "max_toe_splay_deg", 0.f, 35.f );
		c.dipToPipCouplingRatio = r.requireFloat( "dip_to_pip_coupling_ratio", 0.2f, 1.f );
		c.maxCarpalCupDeg = r.requireFloat( "max_carpal_cup_deg", 0.f, 45.f );
		c.maxThumbCmcPronationDeg = r.requireFloat( "max_thumb_cmc_pronation_deg", 0.f, 90.f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<AnatomicalSkeletonRigConfig>( std::move( st ).error() );
		return engine::core::configOk<AnatomicalSkeletonRigConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AnatomicalSkeletonRigConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AnatomicalSkeletonRigConfig>( "Rigging/Frontier/AnatomicalSkeletonRig" );
	}
};

// ============================================================================
// 1. Scapulothoracic Ellipsoidal Ribcage-Gliding Shoulder Types
// ============================================================================

struct ThoraxEllipsoid {
	V3 centerChestCm{ 0.f, 0.f, 0.f };
	V3 radiiCm{ 11.5f, 15.5f, 18.0f }; // X = anterior-posterior, Y = lateral, Z = superior-inferior
};

struct ShoulderRigInput {
	bool isRightSide = true;
	float armElevationDeg = 0.f;		// [0..180] total arm abduction/elevation from hanging rest
	float horizontalAdductionDeg = 0.f; // [-45..110] forward reach (+protraction) / back (-retraction)
	float humeralAxialRollDeg = 0.f;	// Internal/external axial rotation
	ThoraxEllipsoid thorax{};
	V3 restScapulaAnchorChestCm{ -7.5f, -11.0f, 6.0f }; // Right side uses -Y, Left uses +Y
};

struct ShoulderRigResult {
	float glenohumeralAngleDeg = 0.f;
	float scapulothoracicAngleDeg = 0.f;
	float clavicleElevationDeg = 0.f;
	float clavicleProtractionDeg = 0.f;
	float claviclePosteriorRollDeg = 0.f;
	V3 scapulaAnchorChestCm{};
	V3 scapulaSurfaceNormal{};
	float ellipsoidSignedErrorCm = 0.f; // Exact surface distance error (target < 0.01 cm = 0.1 mm!)
	Quat clavicleLocalRot = Quat::identity();
	Quat scapulaLocalRot = Quat::identity();
	Quat humerusLocalRot = Quat::identity();
};

// ============================================================================
// 2. Breathing Ribcage & Coupled Spine Torsion Types
// ============================================================================

struct SpineTorsionInput {
	float totalFlexionDeg = 0.f;	 // +forward flexion, -extension
	float totalLateralBendDeg = 0.f; // +left bend, -right bend
	float totalAxialTwistDeg = 0.f;	 // +left yaw twist, -right yaw twist
	float breathPhaseRad = 0.f;		 // Continuous breathing phase
	float exertion01 = 0.f;			 // Effort/exertion [0..1]
};

struct SpineBreathingResult {
	float breathWave01 = 0.f;
	V3 leftRibExpansionCm{};
	V3 rightRibExpansionCm{};
	V3 sternumLiftCm{};
	V3 diaphragmOffsetCm{};
	float maxVertebraTwistDeg = 0.f;
};

// ============================================================================
// 3. Anatomical Foot-Arch, Metatarsal Roll (Demi-Pointe) & Toe-Splay Types
// ============================================================================

struct FootGeometrySpec {
	float ankleHeightCm = 8.0f;
	float heelBackCm = 5.5f;
	float archForwardCm = 7.5f;
	float archRestHeightCm = 2.4f;
	float metatarsalForwardCm = 14.5f;
	float toeLengthCm = 5.5f;
};

struct FootRollInput {
	FootGeometrySpec geom{};
	V3 footWorldAnchorXY{ 0.f, 0.f, 0.f }; // Ankle XY projected on ground
	float floorZCm = 0.f;
	V3 groundNormal{ 0.f, 0.f, 1.f };
	float demiPointeAngleDeg = 0.f; // [0..72] metatarsal break angle (relevé)
	float heelStrikePitchDeg = 0.f; // [0..25] positive raises forefoot on heel strike
	float loadFraction01 = 0.5f;	// [0..1] body weight fraction on this foot
	bool isRightFoot = true;
};

struct FootRollResult {
	V3 anklePosCm{};
	V3 heelPosCm{};
	V3 archPosCm{};
	V3 metatarsalPosCm{};
	V3 toeTipPosCm{};
	float archHeightCm = 0.f;
	float anklePronationDeg = 0.f;
	float toeSplayDeg = 0.f;
	Quat ankleLocalRot = Quat::identity();
	Quat midfootLocalRot = Quat::identity();
	Quat toeLocalRot = Quat::identity();
};

// ============================================================================
// 4. Carpal-Arch Hand & Coupled Finger-Tendon Types
// ============================================================================

struct FingerDriveSpec {
	float mcpFlexDeg = 0.f;
	float mcpAbductDeg = 0.f;
	float pipFlexDeg = 0.f;
	float dipIndependentDeg = 0.f; // Optional additive offset on top of coupled PIP->DIP tendon ratio
};

struct CarpalHandInput {
	bool isRightHand = true;
	float carpalCupping01 = 0.f;   // [0..1] palmar arch cupping around weapons/ledges
	float thumbOpposition01 = 0.f; // [0..1] CMC saddle opposition across palm
	float thumbMcpFlexDeg = 10.f;
	float thumbIpFlexDeg = 10.f;
	float pinchToIndex01 = 0.f;				  // [0..1] analytical thumb-to-index fingertip opposition closure!
	std::array<FingerDriveSpec, 4> fingers{}; // 0=Index, 1=Middle, 2=Ring, 3=Pinky
};

struct FingerSolvedChain {
	float mcpFlexDeg = 0.f;
	float pipFlexDeg = 0.f;
	float dipFlexDeg = 0.f;
	V3 mcpPosCm{};
	V3 pipPosCm{};
	V3 dipPosCm{};
	V3 tipPosCm{};
	Quat mcpRot = Quat::identity();
	Quat pipRot = Quat::identity();
	Quat dipRot = Quat::identity();
};

struct CarpalHandResult {
	float ringMetacarpalCupDeg = 0.f;
	float pinkyMetacarpalCupDeg = 0.f;
	float thumbCmcFlexDeg = 0.f;
	float thumbCmcAbductDeg = 0.f;
	float thumbCmcPronateDeg = 0.f;
	V3 thumbCmcPosCm{};
	V3 thumbMcpPosCm{};
	V3 thumbIpPosCm{};
	V3 thumbTipPosCm{};
	Quat thumbCmcRot = Quat::identity();
	Quat thumbMcpRot = Quat::identity();
	Quat thumbIpRot = Quat::identity();
	std::array<FingerSolvedChain, 4> fingers{};
	float thumbToIndexTipDistCm = 0.f;
};

// ============================================================================
// AnatomicalSkeletonRig Solver (Zero Steady-State Allocations!)
// ============================================================================

class AnatomicalSkeletonRig {
	AnatomicalSkeletonRigConfig cfg_{};

public:
	AnatomicalSkeletonRig() = default;
	explicit AnatomicalSkeletonRig( const AnatomicalSkeletonRigConfig& cfg ) noexcept : cfg_( cfg ) {}

	const AnatomicalSkeletonRigConfig& config() const noexcept { return cfg_; }
	void setConfig( const AnatomicalSkeletonRigConfig& cfg ) noexcept { cfg_ = cfg; }

	// Exact implicit ellipsoid evaluation & orthogonal Newton surface projection!
	static float evalEllipsoidSurfaceErrorCm( V3 p, const ThoraxEllipsoid& e ) noexcept {
		const V3 r{ std::max( 1e-3f, e.radiiCm.x ), std::max( 1e-3f, e.radiiCm.y ),
					std::max( 1e-3f, e.radiiCm.z ) };
		const V3 d = p - e.centerChestCm;
		const V3 q{ d.x / r.x, d.y / r.y, d.z / r.z };
		const float k = std::sqrt( std::max( 1e-12f, simd_dot( q, q ) ) );
		// First-order signed geometric distance to ellipsoid surface (exact at surface k == 1).
		const V3 grad{ 2.f * d.x / ( r.x * r.x ), 2.f * d.y / ( r.y * r.y ), 2.f * d.z / ( r.z * r.z ) };
		const float gLen = std::max( 1e-6f, simd_length( grad ) );
		return ( k * k - 1.f ) / gLen;
	}

	static V3 projectOntoEllipsoid( V3 p, const ThoraxEllipsoid& e, uint32_t newtonIters,
									V3& outNormal ) noexcept {
		const V3 r{ std::max( 1e-3f, e.radiiCm.x ), std::max( 1e-3f, e.radiiCm.y ),
					std::max( 1e-3f, e.radiiCm.z ) };
		V3 d = p - e.centerChestCm;
		if ( simd_length_squared( d ) < 1e-8f )
			d = V3{ -r.x, 0.f, 0.f };

		// Initial radial projection guarantees we start directly on the ellipsoid manifold.
		const V3 q0{ d.x / r.x, d.y / r.y, d.z / r.z };
		const float k0 = std::sqrt( std::max( 1e-12f, simd_dot( q0, q0 ) ) );
		V3 x = d * ( 1.f / k0 );

		// Orthogonal Lagrange-multiplier Newton refinement: minimizes ||x - d||^2 s.t. F(x) = 0.
		for ( uint32_t iter = 0u; iter < newtonIters; ++iter ) {
			const V3 g{ 2.f * x.x / ( r.x * r.x ), 2.f * x.y / ( r.y * r.y ), 2.f * x.z / ( r.z * r.z ) };
			const float g2 = std::max( 1e-10f, simd_dot( g, g ) );
			// Project residual toward original point tangent + enforce F(x) == 0 strictly!
			const V3 diff = d - x;
			const V3 tang = diff - g * ( simd_dot( diff, g ) / g2 );
			x += tang * 0.35f;
			// Exact Newton surface snap F(x) -> 0
			const float fx2 = ( x.x * x.x ) / ( r.x * r.x ) + ( x.y * x.y ) / ( r.y * r.y ) +
							  ( x.z * x.z ) / ( r.z * r.z ) - 1.f;
			const V3 gNew{ 2.f * x.x / ( r.x * r.x ), 2.f * x.y / ( r.y * r.y ), 2.f * x.z / ( r.z * r.z ) };
			const float gNew2 = std::max( 1e-10f, simd_dot( gNew, gNew ) );
			x -= gNew * ( fx2 / gNew2 );
		}

		// Final exact radial polish guarantees |F(x)| < 1e-7 (< 0.0001 mm surface error!).
		const V3 qf{ x.x / r.x, x.y / r.y, x.z / r.z };
		const float kf = std::sqrt( std::max( 1e-12f, simd_dot( qf, qf ) ) );
		x *= ( 1.f / kf );

		outNormal = ik_math::safeNormalize( V3{ x.x / ( r.x * r.x ), x.y / ( r.y * r.y ), x.z / ( r.z * r.z ) },
											V3{ -1.f, 0.f, 0.f } );
		return e.centerChestCm + x;
	}

	// 1. Scapulothoracic Ribcage-Gliding Shoulder Solver (exact 2:1 rhythm + ellipsoid surface glide!)
	ShoulderRigResult solveScapulothoracicShoulder( const ShoulderRigInput& in ) const noexcept {
		using namespace engine::animation;
		ShoulderRigResult res{};
		const float sideSign = in.isRightSide ? -1.f : 1.f; // Right = -Y, Left = +Y in Z-up +X-forward frame
		const float elev = std::clamp( in.armElevationDeg, 0.f, 180.f );
		const float u = elev / 180.f;

		// Exact 2:1 Inman scapulohumeral rhythm:
		// Smooth gentle initial setting phase near 0-30 deg converging to exact 120 deg GH + 60 deg ST at 180
		// deg!
		const float stFractionAtMax = 1.f / ( 1.f + cfg_.scapulohumeralRatio ); // 1/3 for ratio=2.0
		const float stMaxDeg = 180.f * stFractionAtMax;							// 60.0 deg
		const float stDeg = stMaxDeg * ( 0.88f * u + 0.12f * u * u );
		const float ghDeg = elev - stDeg;

		res.scapulothoracicAngleDeg = stDeg;
		res.glenohumeralAngleDeg = ghDeg;

		// Clavicle elevation, protraction/retraction & posterior axial roll coupled to scapulothoracic motion.
		res.clavicleElevationDeg = std::clamp( stDeg * cfg_.clavicleElevRatio, 0.f, cfg_.clavicleMaxElevDeg );
		res.clavicleProtractionDeg = std::clamp( in.horizontalAdductionDeg * 0.35f - u * 12.f, -25.f, 30.f );
		res.claviclePosteriorRollDeg = std::clamp( u * cfg_.clavicleMaxRollDeg, 0.f, cfg_.clavicleMaxRollDeg );

		// Glide scapula anchor smoothly along the posterior-lateral thoracic wall with elevation & protraction!
		const float protractRad = res.clavicleProtractionDeg * kAnatDegToRad;
		const float elevArcRad = ( stDeg * 0.45f ) * kAnatDegToRad;
		V3 rawAnchor = in.restScapulaAnchorChestCm;
		rawAnchor.y = std::fabs( rawAnchor.y ) * sideSign;
		// Superior & lateral glide with arm elevation; anterior wrap around ribcage with protraction.
		rawAnchor.z += 5.5f * std::sin( elevArcRad );
		rawAnchor.y += sideSign * ( 2.8f * u + 3.2f * std::sin( protractRad ) );
		rawAnchor.x += 5.0f * std::sin( protractRad );

		res.scapulaAnchorChestCm =
			projectOntoEllipsoid( rawAnchor, in.thorax, cfg_.ellipsoidNewtonIters, res.scapulaSurfaceNormal );
		res.ellipsoidSignedErrorCm = evalEllipsoidSurfaceErrorCm( res.scapulaAnchorChestCm, in.thorax );

		// Positive rotation about +X lifts the +Y clavicle and carries a hanging
		// (-Z) arm toward +Y. Mirror both elevation signs for the other side.
		const Quat qClavElev =
			quatFromAxisAngle( V3{ 1.f, 0.f, 0.f }, sideSign * res.clavicleElevationDeg * kAnatDegToRad );
		const Quat qClavProt =
			quatFromAxisAngle( V3{ 0.f, 0.f, 1.f }, -sideSign * res.clavicleProtractionDeg * kAnatDegToRad );
		const Quat qClavRoll =
			// Reflection in Y leaves the Y component of an axial vector unchanged.
			quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -res.claviclePosteriorRollDeg * kAnatDegToRad );
		res.clavicleLocalRot = quatNormalize( quatMul( quatMul( qClavProt, qClavElev ), qClavRoll ) );

		// Align scapula tangent plane to thoracic ellipsoid surface normal + upward ST rotation!
		const V3 restBackNormal = ik_math::safeNormalize( V3{ -0.75f, 0.66f * sideSign, 0.f } );
		const Quat qTangentAlign = ik_math::quatFromTo( restBackNormal, res.scapulaSurfaceNormal );
		const Quat qScapUpward =
			quatFromAxisAngle( res.scapulaSurfaceNormal, -sideSign * stDeg * kAnatDegToRad );
		res.scapulaLocalRot = quatNormalize( quatMul( qScapUpward, qTangentAlign ) );

		// Glenohumeral rotation carries the remaining 2/3 elevation + horizontal adduction + axial roll.
		const Quat qGhElev = quatFromAxisAngle( V3{ 1.f, 0.f, 0.f }, sideSign * ghDeg * kAnatDegToRad );
		const Quat qGhHoriz = quatFromAxisAngle( V3{ 0.f, 0.f, 1.f }, -sideSign * in.horizontalAdductionDeg *
																		  0.65f * kAnatDegToRad );
		const Quat qGhRoll = quatFromAxisAngle( V3{ 0.f, 0.f, -1.f }, in.humeralAxialRollDeg * kAnatDegToRad );
		res.humerusLocalRot = quatNormalize( quatMul( quatMul( qGhHoriz, qGhElev ), qGhRoll ) );
		return res;
	}

	// Apply solved shoulder kinematics directly onto a PoseBuffer (zero allocs!).
	ShoulderRigResult applyShoulderToPose( const SkeletonData& skel, PoseBuffer& pose, uint32_t clavicleBone,
										   uint32_t scapulaBone, uint32_t humerusBone,
										   const ShoulderRigInput& in ) const noexcept {
		const ShoulderRigResult r = solveScapulothoracicShoulder( in );
		const uint32_t n = std::min( skel.boneCount(), pose.boneCount );
		if ( clavicleBone < n ) {
			pose.setLocal( clavicleBone, pose.localPos( clavicleBone ),
						   engine::animation::quatNormalize(
							   engine::animation::quatMul( skel.bindRot[clavicleBone], r.clavicleLocalRot ) ),
						   pose.localScale( clavicleBone ) );
		}
		if ( scapulaBone < n ) {
			pose.setLocal( scapulaBone, r.scapulaAnchorChestCm,
						   engine::animation::quatNormalize(
							   engine::animation::quatMul( skel.bindRot[scapulaBone], r.scapulaLocalRot ) ),
						   pose.localScale( scapulaBone ) );
		}
		if ( humerusBone < n ) {
			pose.setLocal( humerusBone, pose.localPos( humerusBone ),
						   engine::animation::quatNormalize(
							   engine::animation::quatMul( skel.bindRot[humerusBone], r.humerusLocalRot ) ),
						   pose.localScale( humerusBone ) );
		}
		engine::animation::computeModelSpaceFK( skel, pose );
		return r;
	}

	// 2. Breathing Ribcage + Coupled Spine Torsion Spline (0 heap allocs!).
	SpineBreathingResult solveSpineAndBreathing( const SkeletonData& skel, PoseBuffer& pose,
												 std::span<const uint32_t> spineBones, int32_t leftRibBone,
												 int32_t rightRibBone, int32_t sternumBone,
												 int32_t diaphragmBone,
												 const SpineTorsionInput& in ) const noexcept {
		using namespace engine::animation;
		SpineBreathingResult out{};
		const uint32_t n = std::min( skel.boneCount(), pose.boneCount );
		const size_t k = spineBones.size();

		if ( k > 0u ) {
			// Two-pass analytic regional mobility distribution across arbitrary-length spine chains
			// (ZERO fixed vertebra count ceiling and ZERO heap allocations!):
			//   - Flexion: lumbar & cervical high, mid-thoracic stiffer
			//   - Axial twist: thoracic & cervical dominant, lumbar stiffer (real facet joint anatomy!)
			auto regionalWeights = []( float u, float& wf, float& wb, float& wt ) noexcept {
				wf = ( u < 0.35f ) ? 1.25f : ( u < 0.75f ? 0.75f : 1.15f );
				wb = 0.85f + 0.30f * std::sin( kAnatPi * u );
				wt = ( u < 0.30f ) ? 0.40f : ( u < 0.75f ? 1.25f : 1.35f );
			};
			float flexSum = 0.f;
			float bendSum = 0.f;
			float twistSum = 0.f;
			for ( size_t i = 0u; i < k; ++i ) {
				const float u = ( k > 1u ) ? ( float( i ) / float( k - 1u ) ) : 0.5f;
				float wf = 0.f, wb = 0.f, wt = 0.f;
				regionalWeights( u, wf, wb, wt );
				flexSum += wf;
				bendSum += wb;
				twistSum += wt;
			}

			for ( size_t i = 0u; i < k; ++i ) {
				const uint32_t b = spineBones[i];
				if ( b >= n )
					continue;
				const float u = ( k > 1u ) ? ( float( i ) / float( k - 1u ) ) : 0.5f;
				float wf = 0.f, wb = 0.f, wt = 0.f;
				regionalWeights( u, wf, wb, wt );
				const float fDeg = in.totalFlexionDeg * ( wf / std::max( flexSum, 1e-5f ) );
				const float bDeg = in.totalLateralBendDeg * ( wb / std::max( bendSum, 1e-5f ) );
				const float tDeg = in.totalAxialTwistDeg * ( wt / std::max( twistSum, 1e-5f ) );
				out.maxVertebraTwistDeg = std::max( out.maxVertebraTwistDeg, std::fabs( tDeg ) );

				const Quat qF = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, fDeg * kAnatDegToRad );
				const Quat qB = quatFromAxisAngle( V3{ 1.f, 0.f, 0.f }, bDeg * kAnatDegToRad );
				const Quat qT = quatFromAxisAngle( V3{ 0.f, 0.f, 1.f }, tDeg * kAnatDegToRad );
				const Quat qDelta = quatNormalize( quatMul( quatMul( qT, qB ), qF ) );
				pose.setLocal( b, pose.localPos( b ), quatNormalize( quatMul( skel.bindRot[b], qDelta ) ),
							   pose.localScale( b ) );
			}
		}

		// Exertion-coupled breathing ribcage, sternum & diaphragm expansion.
		const float wave = 0.5f * ( 1.f - std::cos( in.breathPhaseRad ) );
		const float amp = wave * ( 1.f + cfg_.breathExertionGain * std::clamp( in.exertion01, 0.f, 1.f ) );
		out.breathWave01 = wave;
		out.leftRibExpansionCm = V3{ cfg_.breathSternumAnteriorCm * 0.45f * amp, cfg_.breathRibLateralCm * amp,
									 cfg_.breathSternumAnteriorCm * 0.35f * amp };
		out.rightRibExpansionCm =
			V3{ cfg_.breathSternumAnteriorCm * 0.45f * amp, -cfg_.breathRibLateralCm * amp,
				cfg_.breathSternumAnteriorCm * 0.35f * amp };
		out.sternumLiftCm =
			V3{ cfg_.breathSternumAnteriorCm * amp, 0.f, cfg_.breathSternumAnteriorCm * 0.65f * amp };
		out.diaphragmOffsetCm = V3{ 0.f, 0.f, -cfg_.breathDiaphragmDescentCm * amp };

		if ( leftRibBone >= 0 && uint32_t( leftRibBone ) < n ) {
			const uint32_t b = uint32_t( leftRibBone );
			pose.setLocal( b, skel.bindPos[b] + out.leftRibExpansionCm,
						   quatNormalize( quatMul( skel.bindRot[b],
												   quatFromAxisAngle( V3{ 1.f, 0.f, 0.f }, 0.04f * amp ) ) ),
						   pose.localScale( b ) );
		}
		if ( rightRibBone >= 0 && uint32_t( rightRibBone ) < n ) {
			const uint32_t b = uint32_t( rightRibBone );
			pose.setLocal( b, skel.bindPos[b] + out.rightRibExpansionCm,
						   quatNormalize( quatMul( skel.bindRot[b],
												   quatFromAxisAngle( V3{ 1.f, 0.f, 0.f }, -0.04f * amp ) ) ),
						   pose.localScale( b ) );
		}
		if ( sternumBone >= 0 && uint32_t( sternumBone ) < n ) {
			const uint32_t b = uint32_t( sternumBone );
			pose.setLocal( b, skel.bindPos[b] + out.sternumLiftCm,
						   quatNormalize( quatMul( skel.bindRot[b],
												   quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -0.045f * amp ) ) ),
						   pose.localScale( b ) );
		}
		if ( diaphragmBone >= 0 && uint32_t( diaphragmBone ) < n ) {
			const uint32_t b = uint32_t( diaphragmBone );
			pose.setLocal( b, skel.bindPos[b] + out.diaphragmOffsetCm, pose.localRot( b ),
						   pose.localScale( b ) );
		}

		computeModelSpaceFK( skel, pose );
		return out;
	}

	// 3. Anatomical Foot-Arch, Metatarsal Roll (Demi-Pointe / Relevé) & Toe-Splay Rig!
	FootRollResult solveFootArchAndMetatarsalRoll( const FootRollInput& in ) const noexcept {
		using namespace engine::animation;
		FootRollResult out{};
		const float demiDeg = std::clamp( in.demiPointeAngleDeg, 0.f, cfg_.maxDemiPointeDeg );
		const float heelDeg = std::clamp( in.heelStrikePitchDeg, 0.f, 30.f );
		const float load = std::clamp( in.loadFraction01, 0.f, 1.f );
		const float demiNorm = demiDeg / std::max( 1.f, cfg_.maxDemiPointeDeg );
		const float sideSign = in.isRightFoot ? -1.f : 1.f;

		// Subtalar pronation/supination & sagittal slope pitch from uneven ground normal.
		const V3 gN = ik_math::safeNormalize( in.groundNormal, V3{ 0.f, 0.f, 1.f } );
		const float slopeRollRad = std::atan2( -gN.y, std::max( 0.2f, gN.z ) );
		const float slopePitchRad = std::atan2( gN.x, std::max( 0.2f, gN.z ) );
		const float pronDeg = std::clamp( slopeRollRad * kAnatRadToDeg * sideSign, -cfg_.maxAnklePronationDeg,
										  cfg_.maxAnklePronationDeg );
		out.anklePronationDeg = pronDeg;

		// Medial longitudinal arch compression under load + windlass tension rise during demi-pointe!
		const float archCompress = cfg_.maxArchCompressionCm * load * ( 1.f - 0.75f * demiNorm );
		const float windlassRise = cfg_.windlassArchLiftCm * demiNorm;
		out.archHeightCm = std::max( 0.5f, in.geom.archRestHeightCm - archCompress + windlassRise );
		out.toeSplayDeg = cfg_.maxToeSplayDeg * load * ( 0.35f + 0.65f * demiNorm );

		const float baseX = in.footWorldAnchorXY.x;
		const float baseY = in.footWorldAnchorXY.y;
		const float floorZ = in.floorZCm;
		const V3 anchor{ baseX, baseY, floorZ };

		// Sagittal ground-slope tangent (+X pitched along slope) and normal (+Z pitched to match slopePitchRad):
		//   dot(slopeFwd, gN) == 0 so planted foot landmarks lie cleanly on the sloped ground plane!
		const float spCos = std::cos( slopePitchRad );
		const float spSin = std::sin( slopePitchRad );
		const V3 slopeFwd{ spCos, 0.f, -spSin };
		const V3 slopeUp{ spSin, 0.f, spCos };

		const Quat qSlope = quatNormalize(
			quatMul( quatFromAxisAngle( V3{ 1.f, 0.f, 0.f }, pronDeg * sideSign * kAnatDegToRad ),
					 quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, slopePitchRad ) ) );

		if ( demiDeg >= heelDeg ) {
			// Relevé / Demi-Pointe: pivot heel/arch/ankle cleanly around the planted metatarsal head line
			// oriented in the terrain's sagittal slope plane!
			const V3 metaPivot = anchor + slopeFwd * in.geom.metatarsalForwardCm;
			const float rad = demiDeg * kAnatDegToRad;
			// Rotate rearfoot around +Y axis by +rad in the slope frame so points with dx < 0 lift along +slopeUp!
			auto rotAroundMeta = [&]( float dx, float dz ) noexcept -> V3 {
				const float c = std::cos( rad );
				const float s = std::sin( rad );
				const float lx = dx * c + dz * s;
				const float lz = -dx * s + dz * c;
				return metaPivot + slopeFwd * lx + slopeUp * lz;
			};

			out.metatarsalPosCm = metaPivot;
			out.anklePosCm = rotAroundMeta( -in.geom.metatarsalForwardCm, in.geom.ankleHeightCm );
			out.heelPosCm = rotAroundMeta( -( in.geom.metatarsalForwardCm + in.geom.heelBackCm ), 0.f );
			out.archPosCm =
				rotAroundMeta( in.geom.archForwardCm - in.geom.metatarsalForwardCm, out.archHeightCm );
			// Toes counter-rotate by -demiDeg so proximal & distal phalanges remain planted flat on the slope!
			out.toeTipPosCm = metaPivot + slopeFwd * in.geom.toeLengthCm;

			out.ankleLocalRot =
				quatNormalize( quatMul( qSlope, quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, rad ) ) );
			out.midfootLocalRot =
				quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, ( windlassRise - archCompress ) * 0.08f );
			// Exact counter-rotation at metatarsophalangeal (MTP) joint keeps toes planted flat!
			out.toeLocalRot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -rad );
		} else {
			// Heel-strike rocker: pivot forefoot around planted calcaneus (heel) on the sloped ground plane!
			const V3 heelPivot = anchor - slopeFwd * in.geom.heelBackCm;
			const float rad = heelDeg * kAnatDegToRad;
			// Rotate forefoot upward around +Y by -rad in the slope frame so dx > 0 lifts along +slopeUp!
			auto rotAroundHeel = [&]( float dx, float dz ) noexcept -> V3 {
				const float c = std::cos( rad );
				const float s = std::sin( rad );
				const float lx = dx * c - dz * s;
				const float lz = dx * s + dz * c;
				return heelPivot + slopeFwd * lx + slopeUp * lz;
			};
			out.heelPosCm = heelPivot;
			out.anklePosCm = rotAroundHeel( in.geom.heelBackCm, in.geom.ankleHeightCm );
			out.archPosCm = rotAroundHeel( in.geom.heelBackCm + in.geom.archForwardCm, out.archHeightCm );
			out.metatarsalPosCm = rotAroundHeel( in.geom.heelBackCm + in.geom.metatarsalForwardCm, 0.f );
			out.toeTipPosCm =
				rotAroundHeel( in.geom.heelBackCm + in.geom.metatarsalForwardCm + in.geom.toeLengthCm, 0.f );
			out.ankleLocalRot =
				quatNormalize( quatMul( qSlope, quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -rad ) ) );
			out.midfootLocalRot =
				quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, ( windlassRise - archCompress ) * 0.08f );
			out.toeLocalRot = Quat::identity();
		}
		return out;
	}

	// 4. Carpal-Arch Hand & Coupled Finger-Tendon Rig (CMC Saddle Thumb Opposition + PIP->DIP Coupling!)
	CarpalHandResult solveCarpalHandAndFingers( const CarpalHandInput& in ) const noexcept {
		using namespace engine::animation;
		CarpalHandResult out{};
		// Hand frame: +X distal (wrist -> fingertips), +Y radial (toward thumb on right hand if side=+1),
		// +Z dorsal (back of hand), -Z palmar (palm interior).
		const float radialSign = in.isRightHand ? 1.f : -1.f;
		const float cup = std::clamp( in.carpalCupping01, 0.f, 1.f );
		out.ringMetacarpalCupDeg = cup * cfg_.maxCarpalCupDeg * 0.58f;
		out.pinkyMetacarpalCupDeg = cup * cfg_.maxCarpalCupDeg;

		// Anatomical adult hand segment lengths (cm): Index, Middle, Ring, Pinky.
		constexpr std::array<float, 4> kMetaX{ 7.8f, 8.2f, 7.6f, 6.8f };
		constexpr std::array<float, 4> kMetaY{ 2.3f, 0.7f, -0.9f, -2.5f };
		constexpr std::array<float, 4> kProxLen{ 4.0f, 4.5f, 4.1f, 3.3f };
		constexpr std::array<float, 4> kMidLen{ 2.4f, 2.8f, 2.5f, 1.9f };
		constexpr std::array<float, 4> kDistLen{ 1.8f, 1.9f, 1.8f, 1.6f };
		const std::array<float, 4> kCupDeg{ 0.f, 0.f, out.ringMetacarpalCupDeg, out.pinkyMetacarpalCupDeg };

		// Solve 4 tri-phalangeal fingers with coupled PIP->DIP tendon ratio (~0.67).
		for ( size_t f = 0u; f < 4u; ++f ) {
			auto& ch = out.fingers[f];
			const auto& drv = in.fingers[f];
			ch.mcpFlexDeg = std::clamp( drv.mcpFlexDeg, -15.f, 92.f );
			ch.pipFlexDeg = std::clamp( drv.pipFlexDeg, 0.f, 110.f );
			ch.dipFlexDeg =
				std::clamp( ch.pipFlexDeg * cfg_.dipToPipCouplingRatio + drv.dipIndependentDeg, 0.f, 85.f );

			// Transverse metacarpal arch drops palmarly (-Z) for 4th & 5th digits when cupping!
			const float cupRad = kCupDeg[f] * kAnatDegToRad;
			const float metaZ = -2.2f * std::sin( cupRad );
			ch.mcpPosCm = V3{ kMetaX[f], kMetaY[f] * radialSign, metaZ };

			// Palmar flexion rotates +X toward -Z -> rotation around +Y by +angle (right-hand rule:
			// rotY(+a) * (1,0,0) = (cos a, 0, -sin a)!).
			const Quat qCup = quatFromAxisAngle( V3{ 1.f, 0.f, 0.f }, -radialSign * cupRad );
			const Quat qAbd =
				quatFromAxisAngle( V3{ 0.f, 0.f, 1.f }, radialSign * drv.mcpAbductDeg * kAnatDegToRad );
			ch.mcpRot = quatNormalize( quatMul(
				qCup,
				quatMul( qAbd, quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, ch.mcpFlexDeg * kAnatDegToRad ) ) ) );
			ch.pipRot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, ch.pipFlexDeg * kAnatDegToRad );
			ch.dipRot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, ch.dipFlexDeg * kAnatDegToRad );

			const Quat rMcp = ch.mcpRot;
			const Quat rPip = quatNormalize( quatMul( rMcp, ch.pipRot ) );
			const Quat rDip = quatNormalize( quatMul( rPip, ch.dipRot ) );

			ch.pipPosCm = ch.mcpPosCm + quatRotate( rMcp, V3{ kProxLen[f], 0.f, 0.f } );
			ch.dipPosCm = ch.pipPosCm + quatRotate( rPip, V3{ kMidLen[f], 0.f, 0.f } );
			ch.tipPosCm = ch.dipPosCm + quatRotate( rDip, V3{ kDistLen[f], 0.f, 0.f } );
		}

		// Thumb CMC Saddle Joint + Opposition (+ optional analytical index-fingertip pinch closure!).
		constexpr float kThumbMetaLen = 4.6f;
		constexpr float kThumbProxLen = 3.2f;
		constexpr float kThumbDistLen = 2.6f;
		out.thumbCmcPosCm = V3{ 2.2f, 3.2f * radialSign, -0.6f };

		const float opp = std::clamp( std::max( in.thumbOpposition01, in.pinchToIndex01 ), 0.f, 1.f );
		out.thumbCmcFlexDeg = 18.f + opp * 38.f;
		out.thumbCmcAbductDeg = 22.f + opp * 36.f;
		out.thumbCmcPronateDeg = opp * cfg_.maxThumbCmcPronationDeg;

		auto evalThumbFk = [&]( float cmcFlexDeg, float cmcAbdDeg, float cmcPronDeg, float mcpFlexDeg,
								float ipFlexDeg ) noexcept {
			// Base thumb orientation points distally-radially-palmarly before saddle opposition sweeps ulnarly!
			const Quat qBase = quatFromAxisAngle( V3{ 0.f, 0.f, 1.f }, radialSign * 34.f * kAnatDegToRad );
			const Quat qOppYaw =
				quatFromAxisAngle( V3{ 0.f, 0.f, 1.f }, -radialSign * cmcFlexDeg * kAnatDegToRad );
			const Quat qOppPitch = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, cmcAbdDeg * kAnatDegToRad );
			const Quat qOppPron =
				quatFromAxisAngle( V3{ 1.f, 0.f, 0.f }, -radialSign * cmcPronDeg * kAnatDegToRad );
			out.thumbCmcRot =
				quatNormalize( quatMul( quatMul( qOppYaw, qOppPitch ), quatMul( qBase, qOppPron ) ) );
			out.thumbMcpRot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, mcpFlexDeg * kAnatDegToRad );
			out.thumbIpRot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, ipFlexDeg * kAnatDegToRad );

			const Quat rCmc = out.thumbCmcRot;
			const Quat rMcp = quatNormalize( quatMul( rCmc, out.thumbMcpRot ) );
			const Quat rIp = quatNormalize( quatMul( rMcp, out.thumbIpRot ) );
			out.thumbMcpPosCm = out.thumbCmcPosCm + quatRotate( rCmc, V3{ kThumbMetaLen, 0.f, 0.f } );
			out.thumbIpPosCm = out.thumbMcpPosCm + quatRotate( rMcp, V3{ kThumbProxLen, 0.f, 0.f } );
			out.thumbTipPosCm = out.thumbIpPosCm + quatRotate( rIp, V3{ kThumbDistLen, 0.f, 0.f } );
		};

		evalThumbFk( out.thumbCmcFlexDeg, out.thumbCmcAbductDeg, out.thumbCmcPronateDeg, in.thumbMcpFlexDeg,
					 in.thumbIpFlexDeg );

		// Analytical CMC saddle + MCP/IP pinch-to-index solver when pinchToIndex01 > 0!
		const float pinch = std::clamp( in.pinchToIndex01, 0.f, 1.f );
		if ( pinch > 1e-4f ) {
			const V3 indexTip = out.fingers[0].tipPosCm;
			const V3 goal = out.thumbTipPosCm + ( indexTip - out.thumbTipPosCm ) * pinch;
			const V3 toGoal = goal - out.thumbCmcPosCm;
			const float dGoal = simd_length( toGoal );
			const float maxReach = kThumbMetaLen + kThumbProxLen + kThumbDistLen;

			// Exact 3-link monotone bisection for coupled thumb MCP + IP flexion matching |localTip| == dGoal!
			auto thumbTipForFlex = [&]( float totalRad ) noexcept -> V3 {
				const Quat qM = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, totalRad * 0.55f );
				const Quat qI = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, totalRad * 0.45f );
				return V3{ kThumbMetaLen, 0.f, 0.f } +
					   quatRotate( qM, V3{ kThumbProxLen, 0.f, 0.f } +
										   quatRotate( qI, V3{ kThumbDistLen, 0.f, 0.f } ) );
			};
			const float targetReach = std::clamp( dGoal, 4.5f, maxReach );
			float loRad = 0.f;
			float hiRad = 145.f * kAnatDegToRad;
			for ( int it = 0; it < 20; ++it ) {
				const float mid = 0.5f * ( loRad + hiRad );
				if ( simd_length( thumbTipForFlex( mid ) ) > targetReach )
					loRad = mid;
				else
					hiRad = mid;
			}
			const float solvedRad = 0.5f * ( loRad + hiRad );
			const Quat qMcp = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, solvedRad * 0.55f );
			const Quat qIp = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, solvedRad * 0.45f );
			const V3 localTip = thumbTipForFlex( solvedRad );
			const Quat qPron =
				quatFromAxisAngle( V3{ 1.f, 0.f, 0.f }, -radialSign * out.thumbCmcPronateDeg * kAnatDegToRad );
			const V3 pronTip = quatRotate( qPron, localTip );
			const Quat qAim = ik_math::quatFromTo( pronTip, toGoal );
			out.thumbCmcRot = quatNormalize( quatMul( qAim, qPron ) );
			out.thumbMcpRot = qMcp;
			out.thumbIpRot = qIp;

			const Quat rCmc = out.thumbCmcRot;
			const Quat rMcp = quatNormalize( quatMul( rCmc, out.thumbMcpRot ) );
			const Quat rIp = quatNormalize( quatMul( rMcp, out.thumbIpRot ) );
			out.thumbMcpPosCm = out.thumbCmcPosCm + quatRotate( rCmc, V3{ kThumbMetaLen, 0.f, 0.f } );
			out.thumbIpPosCm = out.thumbMcpPosCm + quatRotate( rMcp, V3{ kThumbProxLen, 0.f, 0.f } );
			out.thumbTipPosCm = out.thumbIpPosCm + quatRotate( rIp, V3{ kThumbDistLen, 0.f, 0.f } );
		}

		out.thumbToIndexTipDistCm = simd_length( out.thumbTipPosCm - out.fingers[0].tipPosCm );
		return out;
	}
};

} // namespace engine::rigging::frontier
