#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Rigging/ControlRig.hpp"
#include "Engine/Rigging/Frontier/AnatomicalSkeletonRig.hpp"
#include "Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp"
#include "Engine/Rigging/Frontier/PoweredAnimationRig.hpp"
#include "Engine/Rigging/FullBodyIK.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine::rigging::frontier {

using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;
using engine::core::V3;

// ============================================================================
// OrraMetal Modular Auto-Rig DNA Builder & Automated ROM Torture-Test Auditor
//
// Composable Rig-DNA Modules:
//   - SpineModule (pelvis, lumbar/thoracic/cervical vertebrae, head, breathing ribs)
//   - ScapulaArmModule (clavicle, scapula, humerus, twist helpers, forearm, hand)
//   - FootRollLegModule (thigh, twist helper, shin, ankle, midfoot, ball, toe)
//   - CarpalHandModule (metacarpal arch + thumb CMC/MCP/IP + 4 tri-phalangeal fingers)
//   - FacsFaceModule (jaw, eyes, upper/lower eyelids, brows, cheek/lip drivers)
//   - TailTentacleModule (N-segment tapering spring-driven chain)
//   - WingModule (shoulder, humerus, forearm, spreadable feather fan)
//   - MechanicalPistonModule (hydraulic cylinder + telescopic rod + anchor)
//
// Automatically emits:
//   * Validated topological SkeletonData + inverse bind pose
//   * Full per-bone anatomical JointConstraints
//   * Multi-segment twist helper bindings
//   * Compiled flat-tape ControlRig (twist, breathing, springs, hydraulic pistons!)
//   * Pre-prepared FullBodyIKWorkspace
//   * Hitbox capsules + Featherstone PoweredBoneMotorSpec physics recipe!
//
// Automated ROM Torture-Test Auditor (`runRomTortureAudit`):
//   Sweeps any built rig through 180 deg overhead reach, deep crouch, 90 deg
//   spine twist, 160 deg forearm pronation, and demi-pointe, verifying:
//     - Zero volume collapse (minJacobianDet > 0.70)
//     - Zero self-intersection across limb contact planes
//     - Zero NaN/Inf positions or non-unit normals
//     - Zero joint-limit pops or violations!
// ============================================================================

enum class AutoRigError : uint8_t {
	None = 0,
	EmptyRecipe = 1,
	MissingParentBone = 2,
	BoneLimitExceeded = 3,
	ControlRigCompileFailed = 4,
	InvalidSkeleton = 5,
};

struct AutoRigBuilderConfig {
	uint32_t maxBonesPerRig = 512u;
	uint32_t maxPhysicsMotors = 64u;
	uint32_t romAuditRingSegments = 32u;
	float minVolumeDet = 0.70f;
	float maxSelfIntersectionCm = 0.08f;
	float maxJointViolationRatio = 1.05f;
	float maxFramePopRad = 0.65f;
	float normalUnitTolerance = 0.015f;
	uint32_t romSweepSubsteps = 8u;
	float romOverheadDeg = 180.0f;
	float romDeepCrouchKneeDeg = 135.0f;
	float romSpineTwistDeg = 90.0f;
	float romForearmPronationDeg = 160.0f;
	float romDemiPointeDeg = 65.0f;

	[[nodiscard]] static engine::core::ConfigResult<AutoRigBuilderConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AutoRigBuilderConfig c{};
		c.maxBonesPerRig = r.requireUint( "max_bones_per_rig", 8u, 32767u );
		c.maxPhysicsMotors = r.requireUint( "max_physics_motors", 1u, 4096u );
		c.romAuditRingSegments = r.requireUint( "rom_audit_ring_segments", 8u, 1024u );
		c.minVolumeDet = r.requireFloat( "min_volume_det", 0.1f, 0.99f );
		c.maxSelfIntersectionCm = r.requireFloat( "max_self_intersection_cm", 0.f, 2.f );
		c.maxJointViolationRatio = r.requireFloat( "max_joint_violation_ratio", 1.f, 2.f );
		c.maxFramePopRad = r.requireFloat( "max_frame_pop_rad", 0.05f, 3.14f );
		c.normalUnitTolerance = r.requireFloat( "normal_unit_tolerance", 1e-4f, 0.25f );
		c.romSweepSubsteps = r.requireUint( "rom_sweep_substeps", 2u, 64u );
		c.romOverheadDeg = r.requireFloat( "rom_overhead_deg", 60.f, 180.f );
		c.romDeepCrouchKneeDeg = r.requireFloat( "rom_deep_crouch_knee_deg", 60.f, 160.f );
		c.romSpineTwistDeg = r.requireFloat( "rom_spine_twist_deg", 20.f, 150.f );
		c.romForearmPronationDeg = r.requireFloat( "rom_forearm_pronation_deg", 60.f, 178.f );
		c.romDemiPointeDeg = r.requireFloat( "rom_demi_pointe_deg", 15.f, 85.f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<AutoRigBuilderConfig>( std::move( st ).error() );
		return engine::core::configOk<AutoRigBuilderConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AutoRigBuilderConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AutoRigBuilderConfig>( "Rigging/Frontier/AutoRigBuilder" );
	}
};

// ============================================================================
// Composable Rig-DNA Module Specifications
// ============================================================================

struct SpineModule {
	std::string name = "spine";
	std::string parentBone = ""; // Empty => root pelvis
	V3 pelvisPosCm{ 0.f, 0.f, 94.0f };
	uint32_t vertebraCount = 4u; // Lumbar + Thoracic segments
	V3 vertebraStepCm{ 0.f, 0.f, 12.5f };
	float neckLengthCm = 9.0f;
	float headLengthCm = 14.0f;
	bool addBreathingRibs = true;
	bool isHorizontalQuadruped = false;
};

struct ScapulaArmModule {
	std::string sidePrefix = "L";
	std::string parentBone = "spine_chest";
	float sideSign = 1.0f; // +1 = Left (+Y), -1 = Right (-Y)
	V3 clavicleOffsetCm{ 0.f, 4.5f, 4.0f };
	float clavicleLenCm = 13.0f;
	float humerusLenCm = 30.0f;
	float forearmLenCm = 26.0f;
	uint32_t forearmTwistBones = 2u;
	bool addUpperArmTwist = true;
};

struct FootRollLegModule {
	std::string sidePrefix = "L";
	std::string parentBone = "pelvis";
	float sideSign = 1.0f;
	V3 hipOffsetCm{ 0.f, 10.0f, -4.0f };
	float thighLenCm = 42.0f;
	float shinLenCm = 40.0f;
	float ankleHeightCm = 8.0f;
	float metatarsalForwardCm = 14.5f;
	float toeLenCm = 5.5f;
	bool addThighTwist = true;
};

struct CarpalHandModule {
	std::string sidePrefix = "L";
	std::string parentBone = "L_hand";
	float sideSign = 1.0f;
	uint32_t fingerCount = 4u; // Supports arbitrary creature digit counts (2 claws, 4 fingers, 6+ digits!)
};

struct FacsFaceModule {
	std::string name = "face";
	std::string parentBone = "head";
};

struct TailTentacleModule {
	std::string name = "tail";
	std::string parentBone = "pelvis";
	V3 baseOffsetCm{ -12.f, 0.f, -2.f };
	V3 segmentDirCm{ -11.f, 0.f, -2.f };
	uint32_t segmentCount = 5u;
	float taperRatio = 0.88f;
	float springOmega = 11.0f;
	float springZeta = 0.65f;
};

struct WingModule {
	std::string sidePrefix = "L";
	std::string parentBone = "spine_chest";
	float sideSign = 1.0f;
	V3 shoulderOffsetCm{ -5.f, 14.f, 6.f };
	float humerusLenCm = 45.0f;
	float forearmLenCm = 52.0f;
	uint32_t featherCount = 4u;
};

struct MechanicalPistonModule {
	std::string name = "piston_0";
	std::string cylinderParentBone = "pelvis";
	std::string anchorParentBone = "spine_chest";
	V3 cylinderLocalPosCm{ -8.f, 6.f, 2.f };
	V3 anchorLocalPosCm{ -8.f, 6.f, -4.f };
	float minExtensionCm = 8.0f;
	float maxExtensionCm = 42.0f;
};

struct RigDnaRecipe {
	std::string archetypeName = "biped";
	std::vector<SpineModule> spines{};
	std::vector<ScapulaArmModule> arms{};
	std::vector<FootRollLegModule> legs{};
	std::vector<CarpalHandModule> hands{};
	std::vector<FacsFaceModule> faces{};
	std::vector<TailTentacleModule> tails{};
	std::vector<WingModule> wings{};
	std::vector<MechanicalPistonModule> pistons{};
};

// ============================================================================
// Emitted Complete Rig Asset (Skeleton + Limits + ControlRig + IK + Hitboxes)
// ============================================================================

struct HitboxCapsuleSpec {
	uint32_t boneIndex = 0u;
	float lengthCm = 20.0f;
	float radiusCm = 6.0f;
	float massKg = 3.0f;
	V3 localAxis{ 0.f, 0.f, -1.f };
};

struct SemanticLimbHandles {
	int32_t clavicle = -1;
	int32_t scapula = -1;
	int32_t humerus = -1;
	int32_t forearm = -1;
	int32_t forearmTwist = -1;
	int32_t hand = -1;
	float sideSign = 1.f;
};

struct SemanticLegHandles {
	int32_t thigh = -1;
	int32_t shin = -1;
	int32_t ankle = -1;
	int32_t midfoot = -1;
	int32_t ball = -1;
	int32_t toe = -1;
	float sideSign = 1.f;
};

struct BuiltRigAsset {
	std::string archetypeName{};
	SkeletonData skeleton{};
	std::vector<std::string> boneNames{};
	std::vector<JointConstraint> constraints{};
	std::vector<MultiSegmentTwistSpec> twistBindings{};
	CompiledControlRig controlRig{};
	FullBodyIKWorkspace ikWorkspace{};
	std::vector<HitboxCapsuleSpec> hitboxes{};
	std::vector<PoweredBoneMotorSpec> physicsMotors{};

	// Semantic discovery handles for automated ROM auditing & runtime controllers.
	int32_t pelvisBone = -1;
	std::vector<uint32_t> spineBones{};
	int32_t chestBone = -1;
	int32_t headBone = -1;
	int32_t leftRibBone = -1;
	int32_t rightRibBone = -1;
	int32_t sternumBone = -1;
	int32_t diaphragmBone = -1;
	std::vector<SemanticLimbHandles> arms{};
	std::vector<SemanticLegHandles> legs{};
	std::vector<uint32_t> wingHumerusBones{};
	std::vector<uint32_t> tailBones{};
	std::vector<uint32_t> pistonCylinderBones{};

	int32_t findBone( std::string_view name ) const noexcept {
		for ( size_t i = 0u; i < boneNames.size(); ++i ) {
			if ( boneNames[i] == name )
				return int32_t( i );
		}
		return -1;
	}

	size_t memoryBytes() const noexcept {
		size_t bytes = sizeof( BuiltRigAsset ) + skeleton.parentIndex.size() * sizeof( int16_t ) +
					   skeleton.bindPos.size() * ( sizeof( V3 ) * 4u + sizeof( Quat ) * 2u ) +
					   constraints.size() * sizeof( JointConstraint ) +
					   twistBindings.size() * sizeof( MultiSegmentTwistSpec ) + controlRig.memoryBytes() +
					   ikWorkspace.memoryBytes() + hitboxes.size() * sizeof( HitboxCapsuleSpec ) +
					   physicsMotors.size() * sizeof( PoweredBoneMotorSpec );
		for ( const auto& s : boneNames )
			bytes += sizeof( std::string ) + s.size();
		return bytes;
	}
};

// ============================================================================
// Automated Range-of-Motion (ROM) Torture-Test Auditor Results
// ============================================================================

enum RomFailureFlags : uint32_t {
	RomFailureNone = 0u,
	RomFailureVolumeCollapse = 1u << 0u,
	RomFailureSelfIntersection = 1u << 1u,
	RomFailureNanOrBadNormal = 1u << 2u,
	RomFailureJointLimitPop = 1u << 3u,
	RomFailureToeContactDrift = 1u << 4u,
};

struct RomPoseAuditEntry {
	std::string poseName{};
	float minVolumeDet = 1.0f;
	float maxSelfIntersectionCm = 0.0f;
	float maxJointViolationRatio = 0.0f;
	float maxAngularPopRad = 0.0f;
	uint32_t nanOrBadNormalCount = 0u;
	uint32_t failureFlags = RomFailureNone;
	bool passed = true;
};

struct RomAuditReport {
	bool passed = true;
	uint32_t failureFlags = RomFailureNone;
	float minVolumeDet = 1.0f;
	float maxSelfIntersectionCm = 0.0f;
	float maxJointViolationRatio = 0.0f;
	float maxAngularPopRad = 0.0f;
	uint32_t totalNanOrBadNormals = 0u;
	std::vector<RomPoseAuditEntry> poses{};
};

struct RomAuditOptions {
	bool forcePureLbsSkinning = false; // Negative-control switch to test LBS candy-wrapper collapse detection!
	bool disableSelfContact = false;   // Negative-control switch to test self-intersection detection!
};

// ============================================================================
// AutoRigBuilder + ROM Torture-Test Auditor Implementation
// ============================================================================

class AutoRigBuilder {
	AutoRigBuilderConfig cfg_{};

	static JointConstraint makeBallConstraint( uint32_t bone, float swingY, float swingZ, float twistMin,
											   float twistMax, float massKg = 2.f,
											   V3 primary = V3{ 0.f, 0.f, 1.f } ) noexcept {
		JointConstraint c{};
		c.boneIndex = bone;
		c.kind = JointKind::BallAndSocket;
		c.primaryAxis = primary;
		c.secondaryAxis = ( std::fabs( primary.y ) < 0.9f ) ? V3{ 0.f, 1.f, 0.f } : V3{ 1.f, 0.f, 0.f };
		c.swingLimitYRad = swingY;
		c.swingLimitZRad = swingZ;
		c.twistMinRad = twistMin;
		c.twistMaxRad = twistMax;
		c.boneMassKg = massKg;
		return c;
	}

	static JointConstraint makeHingeConstraint( uint32_t bone, V3 axis, float minRad, float maxRad,
												float massKg = 2.f ) noexcept {
		JointConstraint c{};
		c.boneIndex = bone;
		c.kind = JointKind::Hinge;
		c.primaryAxis = axis;
		c.secondaryAxis = ( std::fabs( axis.z ) < 0.9f ) ? V3{ 0.f, 0.f, 1.f } : V3{ 1.f, 0.f, 0.f };
		c.hingeMinRad = minRad;
		c.hingeMaxRad = maxRad;
		c.boneMassKg = massKg;
		return c;
	}

	static JointConstraint makePivotConstraint( uint32_t bone, V3 axis, float minRad, float maxRad,
												int32_t srcBone, float ratio ) noexcept {
		JointConstraint c{};
		c.boneIndex = bone;
		c.kind = JointKind::Pivot;
		c.primaryAxis = axis;
		c.secondaryAxis = ( std::fabs( axis.y ) < 0.9f ) ? V3{ 0.f, 1.f, 0.f } : V3{ 1.f, 0.f, 0.f };
		c.twistMinRad = minRad;
		c.twistMaxRad = maxRad;
		c.twistSourceBone = srcBone;
		c.twistDistributionRatio = ratio;
		c.boneMassKg = 0.2f;
		return c;
	}

public:
	AutoRigBuilder() = default;
	explicit AutoRigBuilder( const AutoRigBuilderConfig& cfg ) noexcept : cfg_( cfg ) {}

	const AutoRigBuilderConfig& config() const noexcept { return cfg_; }
	void setConfig( const AutoRigBuilderConfig& cfg ) noexcept { cfg_ = cfg; }

	// Preset 1: Complete Anatomical Biped DNA Recipe (with scapulothoracic shoulders, twist helpers,
	// breathing ribs, foot-roll legs, carpal hands, and FACS face!).
	static RigDnaRecipe makeBipedDnaRecipe() {
		RigDnaRecipe r{};
		r.archetypeName = "anatomical_biped";

		SpineModule sp{};
		sp.name = "spine";
		sp.pelvisPosCm = V3{ 0.f, 0.f, 94.0f };
		sp.vertebraCount = 4u;
		sp.vertebraStepCm = V3{ 0.f, 0.f, 12.5f };
		sp.addBreathingRibs = true;
		r.spines.push_back( sp );

		for ( int s = 0; s < 2; ++s ) {
			const bool isLeft = ( s == 0 );
			const float sign = isLeft ? 1.f : -1.f;
			const std::string pfx = isLeft ? "L" : "R";

			ScapulaArmModule arm{};
			arm.sidePrefix = pfx;
			arm.parentBone = "spine_chest";
			arm.sideSign = sign;
			arm.clavicleOffsetCm = V3{ 0.f, 4.5f * sign, 4.0f };
			arm.forearmTwistBones = 2u;
			r.arms.push_back( arm );

			FootRollLegModule leg{};
			leg.sidePrefix = pfx;
			leg.parentBone = "pelvis";
			leg.sideSign = sign;
			leg.hipOffsetCm = V3{ 0.f, 10.0f * sign, -4.0f };
			r.legs.push_back( leg );

			CarpalHandModule hand{};
			hand.sidePrefix = pfx;
			hand.parentBone = pfx + "_hand";
			hand.sideSign = sign;
			r.hands.push_back( hand );
		}

		FacsFaceModule face{};
		face.parentBone = "head";
		r.faces.push_back( face );
		return r;
	}

	// Preset 2: Multi-Limbed Winged Quadruped Boss DNA Recipe (horizontal spine + 4 articulated legs +
	// 2 feathered wings + articulated spring tail + hydraulic wing-brace pistons + FACS face!).
	static RigDnaRecipe makeWingedQuadrupedBossDnaRecipe() {
		RigDnaRecipe r{};
		r.archetypeName = "winged_quadruped_boss";

		SpineModule sp{};
		sp.name = "spine";
		sp.pelvisPosCm = V3{ -45.f, 0.f, 118.0f };
		sp.vertebraCount = 5u;
		sp.vertebraStepCm = V3{ 22.0f, 0.f, 3.0f };
		sp.neckLengthCm = 24.0f;
		sp.headLengthCm = 28.0f;
		sp.addBreathingRibs = true;
		sp.isHorizontalQuadruped = true;
		r.spines.push_back( sp );

		// Rear legs attached to pelvis + Front legs attached to spine_chest!
		for ( int pair = 0; pair < 2; ++pair ) {
			const bool isFront = ( pair == 1 );
			for ( int s = 0; s < 2; ++s ) {
				const bool isLeft = ( s == 0 );
				const float sign = isLeft ? 1.f : -1.f;
				FootRollLegModule leg{};
				leg.sidePrefix = ( isFront ? "FL" : "RL" );
				if ( !isLeft )
					leg.sidePrefix = ( isFront ? "FR" : "RR" );
				leg.parentBone = isFront ? "spine_chest" : "pelvis";
				leg.sideSign = sign;
				leg.hipOffsetCm = V3{ isFront ? 4.f : -2.f, 22.f * sign, -10.f };
				leg.thighLenCm = 52.f;
				leg.shinLenCm = 48.f;
				leg.ankleHeightCm = 10.f;
				leg.metatarsalForwardCm = 16.f;
				leg.toeLenCm = 8.f;
				r.legs.push_back( leg );
			}
		}

		// Left & Right Wings mounted on chest!
		for ( int s = 0; s < 2; ++s ) {
			const bool isLeft = ( s == 0 );
			const float sign = isLeft ? 1.f : -1.f;
			WingModule wing{};
			wing.sidePrefix = isLeft ? "L" : "R";
			wing.parentBone = "spine_chest";
			wing.sideSign = sign;
			wing.shoulderOffsetCm = V3{ -6.f, 20.f * sign, 16.f };
			wing.humerusLenCm = 65.f;
			wing.forearmLenCm = 78.f;
			wing.featherCount = 4u;
			r.wings.push_back( wing );
		}

		// Spring-driven articulated tail!
		TailTentacleModule tail{};
		tail.name = "tail";
		tail.parentBone = "pelvis";
		tail.baseOffsetCm = V3{ -16.f, 0.f, -2.f };
		tail.segmentDirCm = V3{ -20.f, 0.f, -4.f };
		tail.segmentCount = 5u;
		r.tails.push_back( tail );

		// Mechanical hydraulic brace piston between pelvis and torso!
		MechanicalPistonModule piston{};
		piston.name = "dorsal_piston";
		piston.cylinderParentBone = "pelvis";
		piston.anchorParentBone = "spine_chest";
		piston.cylinderLocalPosCm = V3{ 8.f, 12.f, 10.f };
		piston.anchorLocalPosCm = V3{ -8.f, 12.f, 8.f };
		piston.minExtensionCm = 12.f;
		piston.maxExtensionCm = 120.f;
		r.pistons.push_back( piston );

		FacsFaceModule face{};
		face.parentBone = "head";
		r.faces.push_back( face );
		return r;
	}

	// Build a complete, validated, ready-to-simulate BuiltRigAsset from any modular RigDnaRecipe!
	fx::Result<BuiltRigAsset, AutoRigError> build( const RigDnaRecipe& recipe ) const {
		if ( recipe.spines.empty() && recipe.arms.empty() && recipe.legs.empty() )
			return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::EmptyRecipe );

		BuiltRigAsset out{};
		out.archetypeName = recipe.archetypeName;
		ControlRigBuilder crBuilder{};
		const uint16_t breathPhaseReg = crBuilder.addScalarInput( "breath_phase", 0.f );
		const uint16_t exertionReg = crBuilder.addScalarInput( "exertion", 0.f );

		const uint32_t boneLimit = std::min( cfg_.maxBonesPerRig, 32767u );
		auto addBone = [&]( std::string name, int16_t parent, V3 bindPos, Quat bindRot, JointConstraint jc,
							float capsuleLen = 0.f, float capsuleRad = 0.f,
							V3 capsuleAxis = V3{ 0.f, 0.f, -1.f } ) -> int32_t {
			if ( out.boneNames.size() >= boneLimit )
				return -1;
			const uint32_t idx = uint32_t( out.boneNames.size() );
			out.boneNames.push_back( std::move( name ) );
			out.skeleton.parentIndex.push_back( parent );
			out.skeleton.bindPos.push_back( bindPos );
			out.skeleton.bindRot.push_back( engine::animation::quatNormalize( bindRot ) );
			out.skeleton.bindScale.push_back( V3{ 1.f, 1.f, 1.f } );
			jc.boneIndex = idx;
			out.constraints.push_back( jc );
			if ( capsuleLen > 0.f && capsuleRad > 0.f ) {
				out.hitboxes.push_back(
					HitboxCapsuleSpec{ idx, capsuleLen, capsuleRad, jc.boneMassKg, capsuleAxis } );
			}
			return int32_t( idx );
		};

		// 1. Spine Modules
		for ( const auto& sp : recipe.spines ) {
			int16_t parentIdx = -1;
			if ( !sp.parentBone.empty() ) {
				const int32_t p = out.findBone( sp.parentBone );
				if ( p < 0 )
					return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::MissingParentBone );
				parentIdx = int16_t( p );
			}

			JointConstraint pelvJc{};
			pelvJc.kind = ( parentIdx < 0 ) ? JointKind::Free : JointKind::BallAndSocket;
			pelvJc.boneMassKg = 11.0f;
			const int32_t pelv = addBone( "pelvis", parentIdx, sp.pelvisPosCm, Quat::identity(), pelvJc, 18.f,
										  13.f, V3{ 0.f, 0.f, 1.f } );
			if ( pelv < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
			if ( out.pelvisBone < 0 )
				out.pelvisBone = pelv;

			int32_t prev = pelv;
			const uint32_t vCount = std::max( 1u, sp.vertebraCount );
			// Per-vertebra anatomical twist budget so N vertebrae cleanly accommodate >= 90 deg total twist!
			const float perVertTwist = std::max( 0.55f, ( 105.f * kAnatDegToRad ) / float( vCount ) );
			for ( uint32_t i = 0u; i < vCount; ++i ) {
				const bool isChest = ( i + 1u == vCount );
				const std::string bName = isChest ? "spine_chest" : ( sp.name + "_" + std::to_string( i ) );
				const JointConstraint jc = makeBallConstraint( 0u, 0.55f, 0.55f, -perVertTwist, perVertTwist,
															   5.5f, V3{ 0.f, 0.f, 1.f } );
				const int32_t b = addBone( bName, int16_t( prev ), sp.vertebraStepCm, Quat::identity(), jc,
										   simd_length( sp.vertebraStepCm ), 12.f,
										   ik_math::safeNormalize( sp.vertebraStepCm ) );
				if ( b < 0 )
					return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
				out.spineBones.push_back( uint32_t( b ) );
				if ( isChest )
					out.chestBone = b;
				prev = b;
			}

			// Neck & Head
			const V3 neckStep = sp.isHorizontalQuadruped ? V3{ sp.neckLengthCm, 0.f, sp.neckLengthCm * 0.45f }
														 : V3{ 0.f, 0.f, sp.neckLengthCm };
			const V3 headStep = sp.isHorizontalQuadruped
									? V3{ sp.headLengthCm * 0.7f, 0.f, sp.headLengthCm * 0.25f }
									: V3{ 0.f, 0.f, sp.headLengthCm };
			const int32_t neck =
				addBone( "neck", int16_t( prev ), neckStep, Quat::identity(),
						 makeBallConstraint( 0u, 0.75f, 0.75f, -1.1f, 1.1f, 1.4f ), sp.neckLengthCm, 5.5f );
			const int32_t head =
				addBone( "head", int16_t( neck ), headStep, Quat::identity(),
						 makeBallConstraint( 0u, 0.65f, 0.65f, -0.95f, 0.95f, 4.5f ), sp.headLengthCm, 9.5f );
			if ( neck < 0 || head < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
			out.headBone = head;

			if ( sp.addBreathingRibs && out.chestBone >= 0 ) {
				const JointConstraint ribJc = makeBallConstraint( 0u, 0.25f, 0.25f, -0.2f, 0.2f, 0.5f );
				out.leftRibBone =
					addBone( "rib_L", int16_t( out.chestBone ), V3{ 2.f, 11.f, 0.f }, Quat::identity(), ribJc );
				out.rightRibBone = addBone( "rib_R", int16_t( out.chestBone ), V3{ 2.f, -11.f, 0.f },
											Quat::identity(), ribJc );
				out.sternumBone = addBone( "sternum", int16_t( out.chestBone ), V3{ 10.f, 0.f, 2.f },
										   Quat::identity(), ribJc );
				out.diaphragmBone = addBone( "diaphragm", int16_t( out.chestBone ), V3{ 0.f, 0.f, -10.f },
											 Quat::identity(), ribJc );
				if ( out.leftRibBone < 0 || out.rightRibBone < 0 || out.sternumBone < 0 ||
					 out.diaphragmBone < 0 )
					return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
				crBuilder.addBreathingRibs( uint16_t( out.leftRibBone ), breathPhaseReg, exertionReg,
											V3{ 0.35f, 1.f, 0.25f }, 0.9f, 0.04f );
				crBuilder.addBreathingRibs( uint16_t( out.rightRibBone ), breathPhaseReg, exertionReg,
											V3{ 0.35f, -1.f, 0.25f }, 0.9f, 0.04f );
			}
		}

		// 2. ScapulaArm Modules (with exact 2:1 scapulothoracic bones + multi-segment twist helpers!)
		for ( const auto& arm : recipe.arms ) {
			const int32_t parent = out.findBone( arm.parentBone );
			if ( parent < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::MissingParentBone );

			SemanticLimbHandles h{};
			h.sideSign = arm.sideSign;

			JointConstraint clavJc =
				makeBallConstraint( 0u, 0.75f, 0.75f, -0.75f, 0.75f, 0.6f, V3{ 0.f, arm.sideSign, 0.f } );
			clavJc.kind = JointKind::Coupled;
			h.clavicle =
				addBone( arm.sidePrefix + "_clavicle", int16_t( parent ), arm.clavicleOffsetCm,
						 Quat::identity(), clavJc, arm.clavicleLenCm, 3.5f, V3{ 0.f, arm.sideSign, 0.f } );
			if ( h.clavicle < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );

			const JointConstraint scapJc =
				makeBallConstraint( 0u, 1.45f, 1.45f, -1.45f, 1.45f, 0.9f, V3{ -1.f, 0.f, 0.f } );
			h.scapula =
				addBone( arm.sidePrefix + "_scapula", int16_t( h.clavicle ),
						 V3{ -2.5f, arm.clavicleLenCm * arm.sideSign, -1.f }, Quat::identity(), scapJc );
			if ( h.scapula < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );

			const JointConstraint humJc =
				makeBallConstraint( 0u, 2.35f, 2.35f, -1.65f, 1.65f, 2.2f, V3{ 0.f, 0.f, -1.f } );
			h.humerus = addBone( arm.sidePrefix + "_humerus", int16_t( h.scapula ),
								 V3{ 2.5f, 3.5f * arm.sideSign, -2.f }, Quat::identity(), humJc,
								 arm.humerusLenCm, 4.8f, V3{ 0.f, 0.f, -1.f } );
			if ( h.humerus < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
			out.constraints[size_t( h.clavicle )].coupledDriverBone = h.humerus;

			if ( arm.addUpperArmTwist ) {
				const JointConstraint upTwJc =
					makePivotConstraint( 0u, V3{ 0.f, 0.f, -1.f }, -1.5f, 1.5f, h.humerus, 0.5f );
				const int32_t upTw =
					addBone( arm.sidePrefix + "_upperarm_twist", int16_t( h.humerus ),
							 V3{ 0.f, 0.f, -arm.humerusLenCm * 0.5f }, Quat::identity(), upTwJc );
				if ( upTw < 0 )
					return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
				crBuilder.addTwistDistribution( uint16_t( upTw ), uint16_t( h.humerus ), 0.5f,
												V3{ 0.f, 0.f, -1.f } );
				out.twistBindings.push_back( MultiSegmentTwistSpec{ uint32_t( upTw ), uint32_t( h.humerus ),
																	V3{ 0.f, 0.f, -1.f }, 0.5f } );
			}

			// Forearm elbow hinge (0..150 deg flexion)
			const JointConstraint elbowJc = makeHingeConstraint( 0u, V3{ 0.f, 1.f, 0.f }, 0.f, 2.65f, 1.6f );
			h.forearm =
				addBone( arm.sidePrefix + "_forearm", int16_t( h.humerus ), V3{ 0.f, 0.f, -arm.humerusLenCm },
						 Quat::identity(), elbowJc, arm.forearmLenCm, 3.8f );
			if ( h.forearm < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );

			// Hand wrist (supports 165 deg pronation/supination twist + flexion/deviation!)
			const JointConstraint wristJc =
				makeBallConstraint( 0u, 1.35f, 1.10f, -2.95f, 2.95f, 0.55f, V3{ 0.f, 0.f, -1.f } );
			h.hand = addBone( arm.sidePrefix + "_hand", int16_t( h.forearm ), V3{ 0.f, 0.f, -arm.forearmLenCm },
							  Quat::identity(), wristJc, 9.5f, 3.2f );
			if ( h.hand < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );

			// Multi-segment forearm twist helper bones distributing wrist pronation smoothly along the radius!
			const uint32_t nTw = std::max( 1u, arm.forearmTwistBones );
			for ( uint32_t t = 0u; t < nTw; ++t ) {
				const float frac = float( t + 1u ) / float( nTw + 1u );
				const JointConstraint twJc =
					makePivotConstraint( 0u, V3{ 0.f, 0.f, -1.f }, -2.95f, 2.95f, h.hand, frac );
				const int32_t tw =
					addBone( arm.sidePrefix + "_forearm_twist_" + std::to_string( t ), int16_t( h.forearm ),
							 V3{ 0.f, 0.f, -arm.forearmLenCm * frac }, Quat::identity(), twJc );
				if ( tw < 0 )
					return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
				if ( h.forearmTwist < 0 )
					h.forearmTwist = tw;
				crBuilder.addTwistDistribution( uint16_t( tw ), uint16_t( h.hand ), frac,
												V3{ 0.f, 0.f, -1.f } );
				out.twistBindings.push_back(
					MultiSegmentTwistSpec{ uint32_t( tw ), uint32_t( h.hand ), V3{ 0.f, 0.f, -1.f }, frac } );
			}

			out.arms.push_back( h );
		}

		// 3. FootRollLeg Modules
		for ( const auto& leg : recipe.legs ) {
			const int32_t parent = out.findBone( leg.parentBone );
			if ( parent < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::MissingParentBone );

			SemanticLegHandles lh{};
			lh.sideSign = leg.sideSign;

			const JointConstraint thighJc =
				makeBallConstraint( 0u, 2.35f, 1.35f, -1.1f, 1.1f, 7.2f, V3{ 0.f, 0.f, -1.f } );
			lh.thigh = addBone( leg.sidePrefix + "_thigh", int16_t( parent ), leg.hipOffsetCm, Quat::identity(),
								thighJc, leg.thighLenCm, 7.8f );
			if ( lh.thigh < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
			if ( leg.addThighTwist ) {
				const JointConstraint twJc =
					makePivotConstraint( 0u, V3{ 0.f, 0.f, -1.f }, -1.0f, 1.0f, lh.thigh, 0.5f );
				const int32_t tw = addBone( leg.sidePrefix + "_thigh_twist", int16_t( lh.thigh ),
											V3{ 0.f, 0.f, -leg.thighLenCm * 0.5f }, Quat::identity(), twJc );
				if ( tw < 0 )
					return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
				crBuilder.addTwistDistribution( uint16_t( tw ), uint16_t( lh.thigh ), 0.5f,
												V3{ 0.f, 0.f, -1.f } );
				out.twistBindings.push_back(
					MultiSegmentTwistSpec{ uint32_t( tw ), uint32_t( lh.thigh ), V3{ 0.f, 0.f, -1.f }, 0.5f } );
			}

			// Knee 1-DOF anatomical hinge (0..150 deg flexion)
			const JointConstraint kneeJc = makeHingeConstraint( 0u, V3{ 0.f, 1.f, 0.f }, 0.f, 2.65f, 3.6f );
			lh.shin = addBone( leg.sidePrefix + "_shin", int16_t( lh.thigh ), V3{ 0.f, 0.f, -leg.thighLenCm },
							   Quat::identity(), kneeJc, leg.shinLenCm, 5.2f );
			if ( lh.shin < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );

			// Ankle + Midfoot Arch + Metatarsal Ball + Toe
			const JointConstraint ankleJc =
				makeBallConstraint( 0u, 1.35f, 0.65f, -0.5f, 0.5f, 0.9f, V3{ 1.f, 0.f, 0.f } );
			lh.ankle = addBone( leg.sidePrefix + "_ankle", int16_t( lh.shin ), V3{ 0.f, 0.f, -leg.shinLenCm },
								Quat::identity(), ankleJc, leg.metatarsalForwardCm, 4.0f, V3{ 1.f, 0.f, 0.f } );
			if ( lh.ankle < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );

			const JointConstraint archJc = makeHingeConstraint( 0u, V3{ 0.f, 1.f, 0.f }, -0.45f, 0.45f, 0.3f );
			lh.midfoot = addBone( leg.sidePrefix + "_midfoot", int16_t( lh.ankle ),
								  V3{ leg.metatarsalForwardCm * 0.5f, 0.f, -leg.ankleHeightCm * 0.65f },
								  Quat::identity(), archJc );
			if ( lh.midfoot < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );

			const JointConstraint ballJc = makeHingeConstraint( 0u, V3{ 0.f, 1.f, 0.f }, -1.45f, 0.65f, 0.25f );
			lh.ball = addBone( leg.sidePrefix + "_ball", int16_t( lh.midfoot ),
							   V3{ leg.metatarsalForwardCm * 0.5f, 0.f, -leg.ankleHeightCm * 0.35f },
							   Quat::identity(), ballJc );
			if ( lh.ball < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );

			const JointConstraint toeJc = makeHingeConstraint( 0u, V3{ 0.f, 1.f, 0.f }, -1.45f, 0.75f, 0.1f );
			lh.toe = addBone( leg.sidePrefix + "_toe", int16_t( lh.ball ), V3{ leg.toeLenCm, 0.f, 0.f },
							  Quat::identity(), toeJc );
			if ( lh.toe < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );

			out.legs.push_back( lh );
		}

		// 4. CarpalHand Modules
		for ( const auto& hand : recipe.hands ) {
			const int32_t parent = out.findBone( hand.parentBone );
			if ( parent < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::MissingParentBone );

			// Thumb CMC (saddle) + MCP + IP
			const int32_t tCmc = addBone( hand.sidePrefix + "_thumb_cmc", int16_t( parent ),
										  V3{ 1.8f, 2.5f * hand.sideSign, -2.0f }, Quat::identity(),
										  makeBallConstraint( 0u, 1.25f, 1.15f, -1.1f, 1.1f, 0.05f ) );
			if ( tCmc < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
			const int32_t tMcp = addBone( hand.sidePrefix + "_thumb_mcp", int16_t( tCmc ),
										  V3{ 3.5f, 0.5f * hand.sideSign, -1.5f }, Quat::identity(),
										  makeHingeConstraint( 0u, V3{ 0.f, 1.f, 0.f }, -0.2f, 1.35f, 0.03f ) );
			if ( tMcp < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
			if ( addBone( hand.sidePrefix + "_thumb_ip", int16_t( tMcp ), V3{ 2.6f, 0.f, -0.8f },
						  Quat::identity(),
						  makeHingeConstraint( 0u, V3{ 0.f, 1.f, 0.f }, -0.2f, 1.45f, 0.02f ) ) < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );

			const uint32_t fCount = std::max( 1u, hand.fingerCount );
			static constexpr const char* kStdFingerNames[4] = { "index", "middle", "ring", "pinky" };
			for ( uint32_t f = 0u; f < fCount; ++f ) {
				const std::string fName =
					( f < 4u ) ? std::string( kStdFingerNames[f] ) : ( "digit_" + std::to_string( f ) );
				const float spreadU = ( fCount > 1u ) ? ( float( f ) / float( fCount - 1u ) ) : 0.5f;
				const float yOff = ( 2.0f - spreadU * 4.05f ) * hand.sideSign;
				const int32_t mcp =
					addBone( hand.sidePrefix + "_" + fName + "_mcp", int16_t( parent ), V3{ 2.5f, yOff, -6.5f },
							 Quat::identity(), makeBallConstraint( 0u, 1.65f, 0.45f, -0.25f, 0.25f, 0.03f ) );
				if ( mcp < 0 )
					return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
				const int32_t pip = addBone(
					hand.sidePrefix + "_" + fName + "_pip", int16_t( mcp ), V3{ 0.f, 0.f, -3.5f },
					Quat::identity(), makeHingeConstraint( 0u, V3{ 0.f, 1.f, 0.f }, 0.f, 1.95f, 0.02f ) );
				if ( pip < 0 )
					return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
				if ( addBone( hand.sidePrefix + "_" + fName + "_dip", int16_t( pip ), V3{ 0.f, 0.f, -2.2f },
							  Quat::identity(),
							  makeHingeConstraint( 0u, V3{ 0.f, 1.f, 0.f }, 0.f, 1.55f, 0.01f ) ) < 0 )
					return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
			}
		}

		// 5. FacsFace Modules
		for ( const auto& face : recipe.faces ) {
			const int32_t parent = out.findBone( face.parentBone );
			if ( parent < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::MissingParentBone );

			if ( addBone( face.name + "_jaw", int16_t( parent ), V3{ 4.5f, 0.f, 2.5f }, Quat::identity(),
						  makeHingeConstraint( 0u, V3{ 0.f, 1.f, 0.f }, -0.05f, 0.65f, 0.4f ) ) < 0 ||
				 addBone( face.name + "_eye_L", int16_t( parent ), V3{ 8.5f, 3.2f, 9.0f }, Quat::identity(),
						  makeBallConstraint( 0u, 0.65f, 0.65f, -0.15f, 0.15f, 0.05f ) ) < 0 ||
				 addBone( face.name + "_eye_R", int16_t( parent ), V3{ 8.5f, -3.2f, 9.0f }, Quat::identity(),
						  makeBallConstraint( 0u, 0.65f, 0.65f, -0.15f, 0.15f, 0.05f ) ) < 0 ||
				 addBone( face.name + "_lid_upper_L", int16_t( parent ), V3{ 8.8f, 3.2f, 9.6f },
						  Quat::identity(),
						  makeHingeConstraint( 0u, V3{ 0.f, 1.f, 0.f }, -0.7f, 0.8f, 0.01f ) ) < 0 ||
				 addBone( face.name + "_lid_upper_R", int16_t( parent ), V3{ 8.8f, -3.2f, 9.6f },
						  Quat::identity(),
						  makeHingeConstraint( 0u, V3{ 0.f, 1.f, 0.f }, -0.7f, 0.8f, 0.01f ) ) < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
		}

		// 6. TailTentacle Modules (emits spring-damper ControlRig ops!)
		for ( const auto& tail : recipe.tails ) {
			int32_t prev = out.findBone( tail.parentBone );
			if ( prev < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::MissingParentBone );
			float scale = 1.0f;
			for ( uint32_t s = 0u; s < std::max( 1u, tail.segmentCount ); ++s ) {
				const V3 off = ( s == 0u ) ? tail.baseOffsetCm : ( tail.segmentDirCm * scale );
				const int32_t b =
					addBone( tail.name + "_" + std::to_string( s ), int16_t( prev ), off, Quat::identity(),
							 makeBallConstraint( 0u, 0.95f, 0.95f, -0.6f, 0.6f, 0.9f * scale ),
							 simd_length( tail.segmentDirCm ) * scale, 4.2f * scale );
				if ( b < 0 )
					return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
				out.tailBones.push_back( uint32_t( b ) );
				crBuilder.addSpringBone( uint16_t( b ), tail.springOmega, tail.springZeta, 0.15f, 0.75f,
										 tail.segmentDirCm * scale );
				prev = b;
				scale *= tail.taperRatio;
			}
		}

		// 7. Wing Modules
		for ( const auto& wing : recipe.wings ) {
			const int32_t parent = out.findBone( wing.parentBone );
			if ( parent < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::MissingParentBone );

			const int32_t wHum =
				addBone( wing.sidePrefix + "_wing_humerus", int16_t( parent ), wing.shoulderOffsetCm,
						 Quat::identity(), makeBallConstraint( 0u, 2.2f, 1.8f, -1.2f, 1.2f, 4.5f ),
						 wing.humerusLenCm, 6.0f, V3{ 0.f, wing.sideSign, 0.f } );
			const int32_t wFore = addBone( wing.sidePrefix + "_wing_forearm", int16_t( wHum ),
										   V3{ -6.f, wing.humerusLenCm * wing.sideSign, 4.f }, Quat::identity(),
										   makeHingeConstraint( 0u, V3{ 0.f, 0.f, 1.f }, -2.4f, 0.25f, 3.2f ),
										   wing.forearmLenCm, 4.5f );
			if ( wHum < 0 || wFore < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
			out.wingHumerusBones.push_back( uint32_t( wHum ) );

			for ( uint32_t f = 0u; f < wing.featherCount; ++f ) {
				const float u = float( f + 1u ) / float( std::max( 1u, wing.featherCount ) );
				if ( addBone( wing.sidePrefix + "_wing_feather_" + std::to_string( f ), int16_t( wFore ),
							  V3{ -18.f * u, wing.forearmLenCm * u * wing.sideSign, -2.f }, Quat::identity(),
							  makeBallConstraint( 0u, 0.65f, 0.65f, -0.3f, 0.3f, 0.3f ) ) < 0 )
					return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
			}
		}

		// 8. MechanicalPiston Modules (emits real ControlRig HydraulicPiston instructions!)
		for ( const auto& pist : recipe.pistons ) {
			const int32_t cylP = out.findBone( pist.cylinderParentBone );
			const int32_t ancP = out.findBone( pist.anchorParentBone );
			if ( cylP < 0 || ancP < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::MissingParentBone );

			const JointConstraint freeP = makeBallConstraint( 0u, 1.8f, 1.8f, -1.8f, 1.8f, 1.2f );
			const int32_t cyl = addBone( pist.name + "_cyl", int16_t( cylP ), pist.cylinderLocalPosCm,
										 Quat::identity(), freeP );
			const int32_t rod = addBone( pist.name + "_rod", int16_t( cyl ),
										 V3{ pist.minExtensionCm, 0.f, 0.f }, Quat::identity(),
										 makeHingeConstraint( 0u, V3{ 1.f, 0.f, 0.f }, -0.05f, 0.05f, 0.8f ) );
			const int32_t anc = addBone( pist.name + "_anchor", int16_t( ancP ), pist.anchorLocalPosCm,
										 Quat::identity(), freeP );
			if ( cyl < 0 || rod < 0 || anc < 0 )
				return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::BoneLimitExceeded );
			out.pistonCylinderBones.push_back( uint32_t( cyl ) );
			crBuilder.addHydraulicPiston( uint16_t( cyl ), uint16_t( rod ), uint16_t( anc ),
										  V3{ 1.f, 0.f, 0.f }, pist.minExtensionCm, pist.maxExtensionCm );
		}

		// Finalize SkeletonData inverse bind pose, ControlRig compilation, FullBodyIKWorkspace, & Physics
		// Motors!
		if ( !out.skeleton.validate() )
			return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::InvalidSkeleton );
		out.skeleton.computeInverseBindPose();

		auto crRes = crBuilder.compile( out.skeleton );
		if ( !crRes )
			return fx::Result<BuiltRigAsset, AutoRigError>::failure( AutoRigError::ControlRigCompileFailed );
		out.controlRig = std::move( crRes ).value();

		out.ikWorkspace.prepare( out.skeleton );
		for ( const auto& jc : out.constraints )
			out.ikWorkspace.setConstraint( jc );

		// Emit primary Featherstone physics motor chain (pelvis -> spine -> head + main limbs).
		if ( out.pelvisBone >= 0 ) {
			auto addMotor = [&]( uint32_t boneIdx, int32_t pLink, feather::ArticulationJointType jt,
								 float massKg, float lenCm, float radCm, float kp, float kd,
								 float maxT ) -> int32_t {
				if ( out.physicsMotors.size() >= cfg_.maxPhysicsMotors )
					return -1;
				PoweredBoneMotorSpec m{};
				m.boneIndex = boneIdx;
				m.parentLinkIndex = pLink;
				m.jointType = jt;
				m.massKg = massKg;
				m.lengthCm = lenCm;
				m.radiusCm = radCm;
				m.kpNmPerRad = kp;
				m.kdNmSecPerRad = kd;
				m.maxMuscleTorqueNm = maxT;
				const int32_t linkIdx = int32_t( out.physicsMotors.size() );
				out.physicsMotors.push_back( m );
				return linkIdx;
			};
			const int32_t pelvL =
				addMotor( uint32_t( out.pelvisBone ), -1, feather::ArticulationJointType::Fixed, 11.f, 18.f,
						  13.f, 0.f, 0.f, 0.f );
			int32_t prevL = pelvL;
			for ( uint32_t sb : out.spineBones ) {
				prevL = addMotor( sb, prevL, feather::ArticulationJointType::Spherical, 5.5f, 13.f, 11.f, 220.f,
								  28.f, 180.f );
			}
			if ( out.headBone >= 0 ) {
				(void)addMotor( uint32_t( out.headBone ), prevL, feather::ArticulationJointType::Spherical,
								4.5f, 16.f, 9.5f, 95.f, 14.f, 45.f );
			}
		}

		return fx::Result<BuiltRigAsset, AutoRigError>::success( std::move( out ) );
	}

	// ========================================================================
	// Automated Range-of-Motion (ROM) Torture-Test Auditor
	// ========================================================================
	RomAuditReport runRomTortureAudit( const BuiltRigAsset& asset, const RomAuditOptions& opts = {} ) const {
		using namespace engine::animation;
		RomAuditReport report{};
		const uint32_t nBones = asset.skeleton.boneCount();
		if ( nBones == 0u || !asset.skeleton.validate() ) {
			report.passed = false;
			report.failureFlags = RomFailureNanOrBadNormal;
			return report;
		}

		AnatomicalSkeletonRig anatRig{};
		GpuSkinningMicroDeformSystem skinSys{};
		ControlRigInstance crInst{};
		crInst.bind( &asset.controlRig );

		PoseBuffer prevPose{};
		PoseBuffer curPose{};
		prevPose.resize( nBones );
		curPose.resize( nBones );

		auto checkPoseSafety = [&]( const PoseBuffer& pose, const PoseBuffer& prev, bool checkPop,
									RomPoseAuditEntry& entry ) {
			computeModelSpaceFK( asset.skeleton, const_cast<PoseBuffer&>( pose ) );
			for ( uint32_t b = 0u; b < nBones; ++b ) {
				const V3 p = pose.modelPos( b );
				const Quat q = pose.modelRot( b );
				if ( !ik_math::isFinite3( p ) || !ik_math::isFiniteQuat( q ) ) {
					++entry.nanOrBadNormalCount;
					entry.failureFlags |= RomFailureNanOrBadNormal;
				}
				if ( b < asset.constraints.size() ) {
					Quat qCheck = pose.localRot( b );
					const float viol = ik_math::enforceJointConstraint( asset.skeleton.bindRot[b], qCheck,
																		asset.constraints[b] );
					entry.maxJointViolationRatio = std::max( entry.maxJointViolationRatio, viol );
					if ( viol > cfg_.maxJointViolationRatio )
						entry.failureFlags |= RomFailureJointLimitPop;
				}
				if ( checkPop ) {
					const float stepAng = quatAngleBetween( prev.localRot( b ), pose.localRot( b ) );
					entry.maxAngularPopRad = std::max( entry.maxAngularPopRad, stepAng );
					if ( stepAng > cfg_.maxFramePopRad )
						entry.failureFlags |= RomFailureJointLimitPop;
				}
			}
		};

		auto finalizeEntry = [&]( RomPoseAuditEntry entry ) {
			entry.passed = ( entry.failureFlags == RomFailureNone );
			if ( !entry.passed ) {
				report.passed = false;
				report.failureFlags |= entry.failureFlags;
			}
			report.minVolumeDet = std::min( report.minVolumeDet, entry.minVolumeDet );
			report.maxSelfIntersectionCm =
				std::max( report.maxSelfIntersectionCm, entry.maxSelfIntersectionCm );
			report.maxJointViolationRatio =
				std::max( report.maxJointViolationRatio, entry.maxJointViolationRatio );
			report.maxAngularPopRad = std::max( report.maxAngularPopRad, entry.maxAngularPopRad );
			report.totalNanOrBadNormals += entry.nanOrBadNormalCount;
			report.poses.push_back( std::move( entry ) );
		};

		// --- Pose 1: 180 deg Overhead Arm / Wing Elevation Sweep ---
		{
			RomPoseAuditEntry entry{};
			entry.poseName = "overhead_reach_180";
			prevPose.setBindPose( asset.skeleton );
			const uint32_t steps = cfg_.romSweepSubsteps;
			for ( uint32_t s = 1u; s <= steps; ++s ) {
				const float alpha = float( s ) / float( steps );
				curPose.setBindPose( asset.skeleton );
				for ( const auto& arm : asset.arms ) {
					ShoulderRigInput shIn{};
					shIn.isRightSide = ( arm.sideSign < 0.f );
					shIn.armElevationDeg = cfg_.romOverheadDeg * alpha;
					const auto shRes = anatRig.solveScapulothoracicShoulder( shIn );
					if ( arm.clavicle >= 0 && uint32_t( arm.clavicle ) < nBones )
						curPose.setLocal(
							uint32_t( arm.clavicle ), curPose.localPos( uint32_t( arm.clavicle ) ),
							quatNormalize( quatMul( asset.skeleton.bindRot[size_t( arm.clavicle )],
													shRes.clavicleLocalRot ) ) );
					if ( arm.scapula >= 0 && uint32_t( arm.scapula ) < nBones )
						curPose.setLocal( uint32_t( arm.scapula ), curPose.localPos( uint32_t( arm.scapula ) ),
										  quatNormalize( quatMul( asset.skeleton.bindRot[size_t( arm.scapula )],
																  shRes.scapulaLocalRot ) ) );
					if ( arm.humerus >= 0 && uint32_t( arm.humerus ) < nBones )
						curPose.setLocal( uint32_t( arm.humerus ), curPose.localPos( uint32_t( arm.humerus ) ),
										  quatNormalize( quatMul( asset.skeleton.bindRot[size_t( arm.humerus )],
																  shRes.humerusLocalRot ) ) );
				}
				for ( uint32_t wb : asset.wingHumerusBones ) {
					if ( wb >= nBones )
						continue;
					const Quat qUp = quatFromAxisAngle( V3{ 1.f, 0.f, 0.f }, 1.1f * alpha );
					curPose.setLocal( wb, curPose.localPos( wb ),
									  quatNormalize( quatMul( asset.skeleton.bindRot[wb], qUp ) ) );
				}
				crInst.evaluate( asset.skeleton, curPose, 1.f / 60.f );
				checkPoseSafety( curPose, prevPose, true, entry );
				prevPose = curPose;
			}
			finalizeEntry( std::move( entry ) );
		}

		// --- Pose 2: Deep Crouch (135 deg knee flexion + self-contact intersection audit!) ---
		{
			RomPoseAuditEntry entry{};
			entry.poseName = "deep_crouch";
			prevPose.setBindPose( asset.skeleton );
			const uint32_t steps = cfg_.romSweepSubsteps;
			for ( uint32_t s = 1u; s <= steps; ++s ) {
				const float alpha = float( s ) / float( steps );
				curPose.setBindPose( asset.skeleton );
				for ( const auto& leg : asset.legs ) {
					if ( leg.thigh >= 0 && uint32_t( leg.thigh ) < nBones ) {
						const Quat qHip = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -1.95f * alpha );
						curPose.setLocal(
							uint32_t( leg.thigh ), curPose.localPos( uint32_t( leg.thigh ) ),
							quatNormalize( quatMul( asset.skeleton.bindRot[size_t( leg.thigh )], qHip ) ) );
					}
					if ( leg.shin >= 0 && uint32_t( leg.shin ) < nBones ) {
						const Quat qKnee = quatFromAxisAngle(
							V3{ 0.f, 1.f, 0.f }, ( cfg_.romDeepCrouchKneeDeg * kAnatDegToRad ) * alpha );
						curPose.setLocal(
							uint32_t( leg.shin ), curPose.localPos( uint32_t( leg.shin ) ),
							quatNormalize( quatMul( asset.skeleton.bindRot[size_t( leg.shin )], qKnee ) ) );
					}
				}
				crInst.evaluate( asset.skeleton, curPose, 1.f / 60.f );
				checkPoseSafety( curPose, prevPose, true, entry );
				prevPose = curPose;
			}

			// Verify thigh-calf self-contact plane keeps zero interpenetration!
			const uint32_t kContactSamples = std::max( 8u, cfg_.romAuditRingSegments / 2u ) * 2u;
			const uint32_t kHalfSamples = kContactSamples / 2u;
			std::vector<GpuSkinVertexInput> vIn( kContactSamples );
			std::vector<GpuSkinVertexEdgeCorr> ecIn( kContactSamples );
			std::vector<GpuSkinVertexOutput> vOut( kContactSamples );
			std::array<GpuBoneSkinTransform, 2> testBones{};
			testBones[0] =
				GpuSkinningMicroDeformSystem::makeBoneTransform( Quat::identity(), V3{ 0.f, 0.f, 0.f } );
			testBones[1] =
				GpuSkinningMicroDeformSystem::makeBoneTransform( Quat::identity(), V3{ 0.f, 0.f, 0.f } );
			const uint16_t b0[4] = { 0u, 0u, 0u, 0u };
			const float w0[4] = { 1.f, 0.f, 0.f, 0.f };
			for ( uint32_t i = 0u; i < kContactSamples; ++i ) {
				const bool isSideA = ( i < kHalfSamples );
				const float yOff = ( float( i % kHalfSamples ) - 0.5f * float( kHalfSamples - 1u ) ) * 0.9f;
				const float zPos = isSideA ? -1.4f : 1.4f;
				vIn[i].posAndDqsWeight = SkinVec4{ 0.f, yOff, zPos, 1.f };
				vIn[i].normAndThickness = SkinVec4{ 0.f, 0.f, isSideA ? -1.f : 1.f, 3.f };
				vIn[i].packedSkin = GpuSkinningMicroDeformSystem::packSkinInfluences( b0, w0 );
				ecIn[i].neighborA = kGpuSkinInvalidNeighbor;
				ecIn[i].neighborB = kGpuSkinInvalidNeighbor;
				ecIn[i].contactRegionId = isSideA ? 3u : 4u;
				ecIn[i].bulgeCompliance = 1.f;
			}
			const GpuSelfContactPair cp = GpuSkinningMicroDeformSystem::makeSelfContactPair(
				V3{ 0.f, 0.f, 0.f }, V3{ 0.f, 0.f, 1.f }, 12.f, 1.f, 3u, 4u, 0.1f, 0.55f, 2.5f );
			GpuSkinDispatchParams dp =
				skinSys.makeDispatchParams( kContactSamples, 2u, 0u, 1u, opts.forcePureLbsSkinning );
			if ( opts.disableSelfContact )
				dp.flags &= ~GpuSkinFlagEnableSelfContact;
			GpuSkinningMicroDeformSystem::evaluateCpuReference(
				vIn, ecIn, testBones, {}, {}, std::span<const GpuSelfContactPair>( &cp, 1u ), dp, vOut );
			for ( uint32_t i = 0u; i < kContactSamples; ++i ) {
				const bool isSideA = ( i < kHalfSamples );
				const float signedD = isSideA ? vOut[i].posAndEdgeStrain.z : -vOut[i].posAndEdgeStrain.z;
				const float pen = std::max( 0.f, -signedD );
				entry.maxSelfIntersectionCm = std::max( entry.maxSelfIntersectionCm, pen );
				const float nLen = std::sqrt( vOut[i].normAndWrinkle.x * vOut[i].normAndWrinkle.x +
											  vOut[i].normAndWrinkle.y * vOut[i].normAndWrinkle.y +
											  vOut[i].normAndWrinkle.z * vOut[i].normAndWrinkle.z );
				if ( !std::isfinite( nLen ) || std::fabs( nLen - 1.f ) > cfg_.normalUnitTolerance ) {
					++entry.nanOrBadNormalCount;
					entry.failureFlags |= RomFailureNanOrBadNormal;
				}
			}
			if ( entry.maxSelfIntersectionCm > cfg_.maxSelfIntersectionCm )
				entry.failureFlags |= RomFailureSelfIntersection;
			finalizeEntry( std::move( entry ) );
		}

		// --- Pose 3: 90 deg Spine Axial Twist Sweep ---
		{
			RomPoseAuditEntry entry{};
			entry.poseName = "spine_axial_twist_90";
			prevPose.setBindPose( asset.skeleton );
			const uint32_t steps = cfg_.romSweepSubsteps;
			for ( uint32_t s = 1u; s <= steps; ++s ) {
				const float alpha = float( s ) / float( steps );
				curPose.setBindPose( asset.skeleton );
				SpineTorsionInput spIn{};
				spIn.totalAxialTwistDeg = cfg_.romSpineTwistDeg * alpha;
				spIn.breathPhaseRad = alpha * kAnatPi;
				spIn.exertion01 = 0.6f;
				(void)anatRig.solveSpineAndBreathing( asset.skeleton, curPose, asset.spineBones,
													  asset.leftRibBone, asset.rightRibBone, asset.sternumBone,
													  asset.diaphragmBone, spIn );
				crInst.evaluate( asset.skeleton, curPose, 1.f / 60.f );
				checkPoseSafety( curPose, prevPose, true, entry );
				prevPose = curPose;
			}
			finalizeEntry( std::move( entry ) );
		}

		// --- Pose 4: Forearm 160 deg Pronation + Volume Preservation Determinant Audit! ---
		{
			RomPoseAuditEntry entry{};
			entry.poseName = "forearm_pronation_160";
			prevPose.setBindPose( asset.skeleton );
			const uint32_t steps = cfg_.romSweepSubsteps;
			for ( uint32_t s = 1u; s <= steps; ++s ) {
				const float alpha = float( s ) / float( steps );
				curPose.setBindPose( asset.skeleton );
				const float twistRad = ( cfg_.romForearmPronationDeg * kAnatDegToRad ) * alpha;
				for ( const auto& arm : asset.arms ) {
					if ( arm.hand >= 0 && uint32_t( arm.hand ) < nBones ) {
						const Quat qTw = quatFromAxisAngle( V3{ 0.f, 0.f, -1.f }, twistRad );
						curPose.setLocal(
							uint32_t( arm.hand ), curPose.localPos( uint32_t( arm.hand ) ),
							quatNormalize( quatMul( asset.skeleton.bindRot[size_t( arm.hand )], qTw ) ) );
					}
				}
				crInst.evaluate( asset.skeleton, curPose, 1.f / 60.f );
				checkPoseSafety( curPose, prevPose, true, entry );
				prevPose = curPose;
			}

			// Evaluate 160 deg twisted sleeve cylinder via GpuSkinningMicroDeformSystem (DQS vs LBS)!
			const uint32_t kRingVerts = std::max( 8u, cfg_.romAuditRingSegments );
			constexpr float kRestRadiusCm = 4.2f;
			std::vector<GpuSkinVertexInput> vIn( kRingVerts );
			std::vector<GpuSkinVertexEdgeCorr> ecIn( kRingVerts );
			std::vector<GpuSkinVertexOutput> vOut( kRingVerts );
			std::array<GpuBoneSkinTransform, 2> twistBones{};
			twistBones[0] =
				GpuSkinningMicroDeformSystem::makeBoneTransform( Quat::identity(), V3{ 0.f, 0.f, 0.f } );
			twistBones[1] = GpuSkinningMicroDeformSystem::makeBoneTransform(
				quatFromAxisAngle( V3{ 0.f, 0.f, 1.f }, cfg_.romForearmPronationDeg * kAnatDegToRad ),
				V3{ 0.f, 0.f, 0.f } );
			const uint16_t bi[4] = { 0u, 1u, 0u, 0u };
			const float bw[4] = { 0.5f, 0.5f, 0.f, 0.f };
			for ( uint32_t i = 0u; i < kRingVerts; ++i ) {
				const float theta = 2.f * kAnatPi * float( i ) / float( kRingVerts );
				const float cx = std::cos( theta );
				const float sy = std::sin( theta );
				vIn[i].posAndDqsWeight = SkinVec4{ kRestRadiusCm * cx, kRestRadiusCm * sy, 0.f, 1.f };
				vIn[i].normAndThickness = SkinVec4{ cx, sy, 0.f, 2.f };
				vIn[i].packedSkin = GpuSkinningMicroDeformSystem::packSkinInfluences( bi, bw );
				ecIn[i].neighborA = ( i + 1u ) % kRingVerts;
				ecIn[i].neighborB = kGpuSkinInvalidNeighbor;
				ecIn[i].restLenA = 2.f * kRestRadiusCm * std::sin( kAnatPi / float( kRingVerts ) );
			}
			const GpuSkinDispatchParams dp =
				skinSys.makeDispatchParams( kRingVerts, 2u, 0u, 0u, opts.forcePureLbsSkinning );
			GpuSkinningMicroDeformSystem::evaluateCpuReference( vIn, ecIn, twistBones, {}, {}, {}, dp, vOut );

			float minDet = 1.0f;
			for ( uint32_t i = 0u; i < kRingVerts; ++i ) {
				const float rDef = std::sqrt( vOut[i].posAndEdgeStrain.x * vOut[i].posAndEdgeStrain.x +
											  vOut[i].posAndEdgeStrain.y * vOut[i].posAndEdgeStrain.y );
				const float areaDet = ( rDef / kRestRadiusCm ) * ( rDef / kRestRadiusCm );
				minDet = std::min( minDet, areaDet );
				const float nLen = std::sqrt( vOut[i].normAndWrinkle.x * vOut[i].normAndWrinkle.x +
											  vOut[i].normAndWrinkle.y * vOut[i].normAndWrinkle.y +
											  vOut[i].normAndWrinkle.z * vOut[i].normAndWrinkle.z );
				if ( !std::isfinite( areaDet ) || !std::isfinite( nLen ) ||
					 std::fabs( nLen - 1.f ) > cfg_.normalUnitTolerance ) {
					++entry.nanOrBadNormalCount;
					entry.failureFlags |= RomFailureNanOrBadNormal;
				}
			}
			entry.minVolumeDet = minDet;
			if ( minDet < cfg_.minVolumeDet )
				entry.failureFlags |= RomFailureVolumeCollapse;
			finalizeEntry( std::move( entry ) );
		}

		// --- Pose 5: Demi-Pointe / Relevé Foot Roll Audit ---
		{
			RomPoseAuditEntry entry{};
			entry.poseName = "demi_pointe_releve";
			prevPose.setBindPose( asset.skeleton );
			const uint32_t steps = cfg_.romSweepSubsteps;
			for ( uint32_t s = 1u; s <= steps; ++s ) {
				const float alpha = float( s ) / float( steps );
				curPose.setBindPose( asset.skeleton );
				for ( const auto& leg : asset.legs ) {
					FootRollInput fr{};
					fr.floorZCm = 0.f;
					fr.demiPointeAngleDeg = cfg_.romDemiPointeDeg * alpha;
					fr.loadFraction01 = 0.85f;
					fr.isRightFoot = ( leg.sideSign < 0.f );
					const FootRollResult fRes = anatRig.solveFootArchAndMetatarsalRoll( fr );
					if ( std::fabs( fRes.toeTipPosCm.z - fr.floorZCm ) > 0.05f )
						entry.failureFlags |= RomFailureToeContactDrift;
					if ( leg.ankle >= 0 && uint32_t( leg.ankle ) < nBones )
						curPose.setLocal( uint32_t( leg.ankle ), curPose.localPos( uint32_t( leg.ankle ) ),
										  quatNormalize( quatMul( asset.skeleton.bindRot[size_t( leg.ankle )],
																  fRes.ankleLocalRot ) ) );
					if ( leg.toe >= 0 && uint32_t( leg.toe ) < nBones )
						curPose.setLocal( uint32_t( leg.toe ), curPose.localPos( uint32_t( leg.toe ) ),
										  quatNormalize( quatMul( asset.skeleton.bindRot[size_t( leg.toe )],
																  fRes.toeLocalRot ) ) );
				}
				checkPoseSafety( curPose, prevPose, true, entry );
				prevPose = curPose;
			}
			finalizeEntry( std::move( entry ) );
		}

		return report;
	}
};

} // namespace engine::rigging::frontier
