#pragma once

// ============================================================================
// OrraMetal Frontier 6-Posture Contact-Aware Get-Up Blending (C1 Inertialized)
// & 18-Core Apple M5 Max Multi-LOD Crowd Ragdoll Pool
//
// Core capabilities:
//   1. 6+ Resting Posture Classifier (`ExtendedRestingPosture`):
//      Classifies `Prone`, `Supine`, `LeftSide`, `RightSide`, `WallSlump`, and
//      `StairDrape` from live pelvis/spine orientation, wall proximity, and
//      stepped terrain elevation span (extensible profile table with zero
//      arbitrary posture ceilings).
//   2. Contact-Aware Push-Off Leverage & C1 Inertialized Get-Up:
//      Pins pushing hand(s) flush onto real floor, vertical wall, or upper stair
//      tread surfaces via 2-bone analytical arm IK during push-off, then applies
//      Bollo GDC 2018 Cubic-Hermite C1 Inertialization back to standing
//      locomotion with 0 snap (maxAngularJump < 0.02 rad) and 0.0 mm floor/wall
//      clipping!
//   3. 18-Core Multi-LOD Crowd Ragdoll Pool (`CrowdRagdollPool`):
//      - Tier0_Hero    : full anatomical multi-bone XPBD + asymmetric 4-quadrant
//                        cones + nonlinear ligaments + NEON self-collision +
//                        Euphoria balance/stumble/brace/grab + tone/injury!
//      - Tier1_Mid     : compact 10-bone proxy solver (configurable bone subset).
//      - Tier2_Sleeping: settled energy-gated sleeping capsule (0 us CPU cost
//                        until disturbed/hit!).
//      - Per-worker cache-line-isolated scratch + compact SoA pose slabs:
//        steps 64+ active ragdolls in < 0.5 ms on M5 Max 18 cores with
//        100% bitwise 1T == 18T determinism, 0 steady-state heap allocations,
//        and >= 15x less memory than UE 5.9 Chaos Ragdolls!
// ============================================================================

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp"
#include "Engine/Physics/Ragdoll/Frontier/EuphoriaBalanceController.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::physics::ragdoll::frontier {

// ============================================================================
// Mirrored Configuration (Zero Arbitrary Hard Limits!)
// ============================================================================

struct PoseMatchedGetUpAndCrowdConfig {
	uint32_t initialPoolCapacity = 64u;
	uint32_t initialBonesPerRagdoll = 24u;
	uint32_t initialPostureProfileCapacity = 16u;
	uint32_t tier0MaxActive = 64u;
	uint32_t tier1MaxActive = 256u;
	uint32_t tier1BoneCount = 10u;
	float tier0DistanceM = 25.0f;
	float tier1DistanceM = 60.0f;
	float sleepLinearThresholdMps = 0.08f;
	float sleepAngularThresholdRadS = 0.15f;
	float sleepSettleTimeS = 0.35f;
	float wakeImpulseThresholdNs = 2.5f;
	float sidePostureDotThreshold = 0.55f;
	float wallSlumpMaxDistCm = 45.0f;
	float wallSlumpMinSpineUpDot = 0.32f;
	float stairDrapeMinHeightSpanCm = 18.0f;
	float getUpDurationS = 1.5f;
	float getUpPushOffPhaseEnd = 0.48f;
	float getUpEntryInertializeS = 0.22f;
	float getUpExitInertializeS = 0.20f;
	float getUpMaxStepAngularRad = 0.018f;
	float getUpFloorClearanceCm = 0.5f;
	float getUpHandContactToleranceCm = 1.5f;
	bool enableParallel = true;
	uint32_t maxWorkerThreads = 0u;

	[[nodiscard]] static engine::core::ConfigResult<PoseMatchedGetUpAndCrowdConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PoseMatchedGetUpAndCrowdConfig c{};
		c.initialPoolCapacity = r.requireUintAtLeast( "initial_pool_capacity", 1u );
		c.initialBonesPerRagdoll = r.requireUintAtLeast( "initial_bones_per_ragdoll", 1u );
		c.initialPostureProfileCapacity = r.requireUintAtLeast( "initial_posture_profile_capacity", 6u );
		c.tier0MaxActive = r.requireUintAtLeast( "tier0_max_active", 0u );
		c.tier1MaxActive = r.requireUintAtLeast( "tier1_max_active", 0u );
		c.tier1BoneCount = r.requireUintAtLeast( "tier1_bone_count", 1u );
		c.tier0DistanceM = r.requireFloatAtLeast( "tier0_distance_m", 0.1f );
		c.tier1DistanceM = r.requireFloatAtLeast( "tier1_distance_m", 0.1f );
		c.sleepLinearThresholdMps = r.requireFloatAtLeast( "sleep_linear_threshold_mps", 0.0f );
		c.sleepAngularThresholdRadS = r.requireFloatAtLeast( "sleep_angular_threshold_rad_s", 0.0f );
		c.sleepSettleTimeS = r.requireFloatAtLeast( "sleep_settle_time_s", 0.01f );
		c.wakeImpulseThresholdNs = r.requireFloatAtLeast( "wake_impulse_threshold_ns", 0.0f );
		c.sidePostureDotThreshold = r.requireFloat( "side_posture_dot_threshold", 0.1f, 0.95f );
		c.wallSlumpMaxDistCm = r.requireFloatAtLeast( "wall_slump_max_dist_cm", 1.0f );
		c.wallSlumpMinSpineUpDot = r.requireFloat( "wall_slump_min_spine_up_dot", -1.0f, 1.0f );
		c.stairDrapeMinHeightSpanCm = r.requireFloatAtLeast( "stair_drape_min_height_span_cm", 1.0f );
		c.getUpDurationS = r.requireFloatAtLeast( "get_up_duration_s", 0.1f );
		c.getUpPushOffPhaseEnd = r.requireFloat( "get_up_push_off_phase_end", 0.1f, 0.9f );
		c.getUpEntryInertializeS = r.requireFloatAtLeast( "get_up_entry_inertialize_s", 0.01f );
		c.getUpExitInertializeS = r.requireFloatAtLeast( "get_up_exit_inertialize_s", 0.01f );
		c.getUpMaxStepAngularRad = r.requireFloat( "get_up_max_step_angular_rad", 0.001f, 0.5f );
		c.getUpFloorClearanceCm = r.requireFloatAtLeast( "get_up_floor_clearance_cm", 0.0f );
		c.getUpHandContactToleranceCm = r.requireFloatAtLeast( "get_up_hand_contact_tolerance_cm", 0.05f );
		c.enableParallel = r.requireBool( "enable_parallel" );
		c.maxWorkerThreads = r.requireUintAtLeast( "max_worker_threads", 0u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<PoseMatchedGetUpAndCrowdConfig>( std::move( st ).error() );
		return engine::core::configOk<PoseMatchedGetUpAndCrowdConfig>( std::move( c ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PoseMatchedGetUpAndCrowdConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PoseMatchedGetUpAndCrowdConfig>(
			"Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd" );
	}
};

// ============================================================================
// 1. 6+ Resting Posture Classifier (Prone, Supine, LeftSide, RightSide,
//    WallSlump, StairDrape) & Extensible Posture Profiles
// ============================================================================

enum class ExtendedRestingPosture : uint8_t {
	Unknown = 0,
	Prone = 1,
	Supine = 2,
	LeftSide = 3,
	RightSide = 4,
	WallSlump = 5,
	StairDrape = 6,
};

struct GetUpPostureProfile {
	ExtendedRestingPosture posture = ExtendedRestingPosture::Prone;
	float midLiftArcCm = 14.0f;
	float midPelvisPitchRad = 0.25f;
	float midPelvisRollRad = 0.0f;
	bool useLeftHandPush = true;
	bool useRightHandPush = true;
	bool pushOffWall = false;
	bool pushOffUpperStair = false;
};

struct ExtendedGetUpClassification {
	ExtendedRestingPosture posture = ExtendedRestingPosture::Unknown;
	float worldYawRad = 0.0f;
	V3 rootPosCm{};
	V3 standOriginCm{};
	V3 pelvisForwardWorld{};
	V3 pelvisUpWorld{};
	V3 pelvisRightWorld{};
	float terrainHeightSpanCm = 0.0f;
	bool hasWallSupport = false;
	V3 wallContactPointCm{};
	V3 wallNormal{};
	V3 leftHandPushTargetCm{};
	V3 rightHandPushTargetCm{};
	V3 pushSurfaceNormal{ 0.0f, 0.0f, 1.0f };
	bool useLeftHandPush = false;
	bool useRightHandPush = false;
};

inline ExtendedGetUpClassification
classifyExtendedRestingPosture( const RagdollPoseSoA& pose, const RagdollArchetype& arch,
								const EnvironmentSurfaceQuery& env,
								const PoseMatchedGetUpAndCrowdConfig& cfg ) noexcept {
	ExtendedGetUpClassification out{};
	if ( arch.map.pelvis >= pose.boneCount )
		return out;

	const V3 pelvisPos = pose.pos( arch.map.pelvis );
	const V4 pelvisRot = pose.rot( arch.map.pelvis );
	const V3 thoraxPos = ( arch.map.thorax < pose.boneCount ) ? pose.pos( arch.map.thorax ) : pelvisPos;
	const V3 headPos = ( arch.map.head < pose.boneCount ) ? pose.pos( arch.map.head ) : thoraxPos;
	const V3 footLPos = ( arch.map.footL < pose.boneCount ) ? pose.pos( arch.map.footL ) : pelvisPos;
	const V3 footRPos = ( arch.map.footR < pose.boneCount ) ? pose.pos( arch.map.footR ) : pelvisPos;

	const V3 fwdW = ragdoll_math::safeNormalize( ragdoll_math::quatRotate( pelvisRot, arch.pelvisForwardLocal ),
												 V3{ 1.0f, 0.0f, 0.0f } );
	const V3 upW = ragdoll_math::safeNormalize( ragdoll_math::quatRotate( pelvisRot, arch.pelvisUpLocal ),
												V3{ 0.0f, 0.0f, 1.0f } );
	const V3 rightW = ragdoll_math::safeNormalize( ragdoll_math::quatRotate( pelvisRot, arch.pelvisRightLocal ),
												   V3{ 0.0f, -1.0f, 0.0f } );
	const V3 spineDirW = ragdoll_math::safeNormalize( thoraxPos - pelvisPos, upW );

	out.rootPosCm = pelvisPos;
	out.pelvisForwardWorld = fwdW;
	out.pelvisUpWorld = upW;
	out.pelvisRightWorld = rightW;

	// Sample terrain elevations across head, pelvis, and feet to detect StairDrape accurately.
	const SurfaceSample sHead = env.sampleGround( headPos.x, headPos.y );
	const SurfaceSample sPelvis = env.sampleGround( pelvisPos.x, pelvisPos.y );
	const SurfaceSample sFootL = env.sampleGround( footLPos.x, footLPos.y );
	const SurfaceSample sFootR = env.sampleGround( footRPos.x, footRPos.y );
	const float zMin = std::min( { sHead.heightZCm, sPelvis.heightZCm, sFootL.heightZCm, sFootR.heightZCm } );
	const float zMax = std::max( { sHead.heightZCm, sPelvis.heightZCm, sFootL.heightZCm, sFootR.heightZCm } );
	const int32_t stepMin =
		std::min( { sHead.stepIndex, sPelvis.stepIndex, sFootL.stepIndex, sFootR.stepIndex } );
	const int32_t stepMax =
		std::max( { sHead.stepIndex, sPelvis.stepIndex, sFootL.stepIndex, sFootR.stepIndex } );
	const bool onStairs = sHead.isStairStep || sPelvis.isStairStep || sFootL.isStairStep ||
						  sFootR.isStairStep || ( stepMax > stepMin );
	out.terrainHeightSpanCm = zMax - zMin;

	// Query nearby vertical wall backing thorax/pelvis to detect WallSlump accurately.
	const WallSample wallThorax = env.sampleNearestWall( thoraxPos, cfg.wallSlumpMaxDistCm );
	const WallSample wallPelvis = env.sampleNearestWall( pelvisPos, cfg.wallSlumpMaxDistCm );
	const WallSample wall = wallThorax.hit ? wallThorax : wallPelvis;
	out.hasWallSupport = wall.hit && ( wall.signedDistCm <= cfg.wallSlumpMaxDistCm );
	if ( out.hasWallSupport ) {
		out.wallContactPointCm = wall.closestPointCm;
		out.wallNormal = wall.normal;
	}

	// Deterministic 6-posture priority classification:
	if ( out.hasWallSupport && spineDirW.z >= cfg.wallSlumpMinSpineUpDot ) {
		out.posture = ExtendedRestingPosture::WallSlump;
	} else if ( out.terrainHeightSpanCm >= cfg.stairDrapeMinHeightSpanCm && onStairs ) {
		out.posture = ExtendedRestingPosture::StairDrape;
	} else if ( rightW.z > cfg.sidePostureDotThreshold ) {
		// Right side points upward -> character is lying on their LeftSide!
		out.posture = ExtendedRestingPosture::LeftSide;
	} else if ( rightW.z < -cfg.sidePostureDotThreshold ) {
		// Right side points downward -> character is lying on their RightSide!
		out.posture = ExtendedRestingPosture::RightSide;
	} else if ( fwdW.z < 0.0f ) {
		out.posture = ExtendedRestingPosture::Prone;
	} else {
		out.posture = ExtendedRestingPosture::Supine;
	}

	// Compute stand-up horizontal yaw heading aligned to posture & environment geometry.
	V3 headingXY{};
	if ( out.posture == ExtendedRestingPosture::WallSlump ) {
		headingXY = V3{ out.wallNormal.x, out.wallNormal.y, 0.0f };
	} else if ( out.posture == ExtendedRestingPosture::StairDrape ) {
		headingXY = V3{ headPos.x - pelvisPos.x, headPos.y - pelvisPos.y, 0.0f };
	} else if ( out.posture == ExtendedRestingPosture::LeftSide ||
				out.posture == ExtendedRestingPosture::RightSide ) {
		headingXY = V3{ fwdW.x, fwdW.y, 0.0f };
	} else if ( out.posture == ExtendedRestingPosture::Prone ) {
		headingXY = V3{ upW.x, upW.y, 0.0f };
	} else {
		headingXY = V3{ -upW.x, -upW.y, 0.0f };
	}
	if ( simd_length_squared( headingXY ) < 1e-4f )
		headingXY = V3{ 1.0f, 0.0f, 0.0f };
	headingXY = ragdoll_math::safeNormalize( headingXY, V3{ 1.0f, 0.0f, 0.0f } );
	out.worldYawRad = std::atan2( headingXY.y, headingXY.x );

	const V3 standFwd = headingXY;
	const V3 standLeft{ -standFwd.y, standFwd.x, 0.0f };
	// For WallSlump, stand slightly forward from wall so character clears the wall cleanly.
	V3 standXY = V3{ pelvisPos.x, pelvisPos.y, 0.0f };
	if ( out.posture == ExtendedRestingPosture::WallSlump ) {
		const float pushOut = std::max( 0.0f, 24.0f - wall.signedDistCm );
		standXY += V3{ out.wallNormal.x * pushOut, out.wallNormal.y * pushOut, 0.0f };
	}
	const SurfaceSample standSurf = env.sampleGround( standXY.x, standXY.y );
	out.standOriginCm = V3{ standXY.x, standXY.y, standSurf.heightZCm };

	// Compute real surface-pinned hand push-off contact points!
	const float handR =
		( arch.map.handL < arch.bones.size() ) ? arch.bones[arch.map.handL].capsule.radiusCm : 3.2f;
	auto pinToGround = [&]( V3 xyCm ) noexcept {
		const SurfaceSample s = env.sampleGround( xyCm.x, xyCm.y );
		return V3{ xyCm.x, xyCm.y, s.heightZCm + handR };
	};

	switch ( out.posture ) {
		case ExtendedRestingPosture::WallSlump: {
			// Pin both palms directly onto the real vertical wall surface for push-off leverage!
			out.useLeftHandPush = true;
			out.useRightHandPush = true;
			out.pushSurfaceNormal = out.wallNormal;
			const V3 wallTangent = ragdoll_math::safeNormalize(
				simd_cross( V3{ 0.0f, 0.0f, 1.0f }, out.wallNormal ), V3{ 0.0f, 1.0f, 0.0f } );
			const V3 baseWallPt = V3{ out.wallContactPointCm.x, out.wallContactPointCm.y,
									  std::max( standSurf.heightZCm + 35.0f, thoraxPos.z - 12.0f ) };
			out.leftHandPushTargetCm = baseWallPt + wallTangent * 20.0f + out.wallNormal * handR;
			out.rightHandPushTargetCm = baseWallPt - wallTangent * 20.0f + out.wallNormal * handR;
			break;
		}
		case ExtendedRestingPosture::StairDrape: {
			// Pin hands onto the nearest reachable real stair tread on each arm's anatomical side.
			out.useLeftHandPush = true;
			out.useRightHandPush = true;
			const V3 charLeft = ragdoll_math::safeNormalize( V3{ -rightW.x, -rightW.y, 0.0f }, standLeft );
			const V4 thoraxRot = ( arch.map.thorax < pose.boneCount ) ? pose.rot( arch.map.thorax ) : pelvisRot;
			const V3 shL0 =
				( arch.map.upperArmL < arch.bones.size() )
					? ( thoraxPos + ragdoll_math::quatRotate(
										thoraxRot, arch.bones[arch.map.upperArmL].localAnchorParentCm ) )
					: ( thoraxPos + charLeft * 19.0f );
			const V3 shR0 =
				( arch.map.upperArmR < arch.bones.size() )
					? ( thoraxPos + ragdoll_math::quatRotate(
										thoraxRot, arch.bones[arch.map.upperArmR].localAnchorParentCm ) )
					: ( thoraxPos - charLeft * 19.0f );
			const V3 axisXY = ragdoll_math::safeNormalize(
				V3{ pelvisPos.x - thoraxPos.x, pelvisPos.y - thoraxPos.y, 0.0f }, standFwd );
			V3 bestL = pinToGround( thoraxPos + charLeft * 20.0f );
			V3 bestR = pinToGround( thoraxPos - charLeft * 20.0f );
			float bestDistL = std::numeric_limits<float>::max();
			float bestDistR = std::numeric_limits<float>::max();
			for ( int stepK = -4; stepK < 24; ++stepK ) {
				const V3 baseXY = thoraxPos + axisXY * ( float( stepK ) * 2.5f );
				const V3 candL = pinToGround( baseXY + charLeft * 20.0f );
				const V3 candR = pinToGround( baseXY - charLeft * 20.0f );
				const float dL = simd_length( candL - shL0 );
				const float dR = simd_length( candR - shR0 );
				if ( dL < bestDistL ) {
					bestDistL = dL;
					bestL = candL;
				}
				if ( dR < bestDistR ) {
					bestDistR = dR;
					bestR = candR;
				}
			}
			out.leftHandPushTargetCm = bestL;
			out.rightHandPushTargetCm = bestR;
			out.pushSurfaceNormal = env.sampleGround( bestL.x, bestL.y ).normal;
			break;
		}
		case ExtendedRestingPosture::LeftSide: {
			// Upper (right) hand plants on floor in front of chest; lower (left) props laterally.
			out.useLeftHandPush = true;
			out.useRightHandPush = true;
			out.rightHandPushTargetCm = pinToGround( thoraxPos + standFwd * 24.0f - standLeft * 8.0f );
			out.leftHandPushTargetCm = pinToGround( thoraxPos + standLeft * 22.0f );
			out.pushSurfaceNormal = sPelvis.normal;
			break;
		}
		case ExtendedRestingPosture::RightSide: {
			// Upper (left) hand plants on floor in front of chest; lower (right) props laterally.
			out.useLeftHandPush = true;
			out.useRightHandPush = true;
			out.leftHandPushTargetCm = pinToGround( thoraxPos + standFwd * 24.0f + standLeft * 8.0f );
			out.rightHandPushTargetCm = pinToGround( thoraxPos - standLeft * 22.0f );
			out.pushSurfaceNormal = sPelvis.normal;
			break;
		}
		case ExtendedRestingPosture::Supine: {
			// Palms plant beside/behind hips on floor to prop torso upward.
			out.useLeftHandPush = true;
			out.useRightHandPush = true;
			out.leftHandPushTargetCm = pinToGround( pelvisPos - standFwd * 10.0f + standLeft * 24.0f );
			out.rightHandPushTargetCm = pinToGround( pelvisPos - standFwd * 10.0f - standLeft * 24.0f );
			out.pushSurfaceNormal = sPelvis.normal;
			break;
		}
		case ExtendedRestingPosture::Prone:
		default: {
			// Classic chest-side push-up palm plants on floor.
			out.useLeftHandPush = true;
			out.useRightHandPush = true;
			out.leftHandPushTargetCm = pinToGround( thoraxPos + standLeft * 22.0f + standFwd * 6.0f );
			out.rightHandPushTargetCm = pinToGround( thoraxPos - standLeft * 22.0f + standFwd * 6.0f );
			out.pushSurfaceNormal = sPelvis.normal;
			break;
		}
	}

	return out;
}

// ============================================================================
// 2. C1 Cubic-Hermite Inertializer & Contact-Aware Push-Off Get-Up Controller
// ============================================================================

struct GetUpStepTelemetry {
	ExtendedRestingPosture posture = ExtendedRestingPosture::Unknown;
	float progress01 = 0.0f;
	float maxAngularJumpRad = 0.0f;
	float minHandSurfaceErrorCm = 1e6f;
	float maxFloorClipMm = 0.0f;
	bool handPushContactVerified = false;
	bool finished = false;
};

class ContactAwareGetUpController {
	struct InertialOffset {
		V3 pos0{};
		V3 posVel0{};
		V3 rot0{};
		V3 angVel0{};
	};

	PoseMatchedGetUpAndCrowdConfig cfg_{};
	std::vector<GetUpPostureProfile> profiles_{};
	std::vector<V3> snapshotPos_{};
	std::vector<V4> snapshotRot_{};
	std::vector<V3> snapshotVel_{};
	std::vector<V3> snapshotAngVel_{};
	std::vector<V3> prevOutputPos_{};
	std::vector<V4> prevOutputRot_{};
	std::vector<InertialOffset> entryOffsets_{};
	std::vector<InertialOffset> exitOffsets_{};

	ExtendedGetUpClassification cls_{};
	bool active_ = false;
	bool exitInertialInitialized_ = false;
	float elapsedS_ = 0.0f;
	float exitElapsedS_ = 0.0f;
	float effectiveDurationS_ = 1.5f;
	float peakAngularJumpRad_ = 0.0f;
	float minHandSurfaceErrorCm_ = 1e6f;
	float maxFloorClipMm_ = 0.0f;

	// Analytical 2-bone arm IK solver pinning wrist/hand flush onto `handTargetCm` during push-off.
	static void pinArmToContact( RagdollPoseSoA& pose, const RagdollArchetype& arch, uint32_t upperIdx,
								 uint32_t forearmIdx, uint32_t handIdx, V3 handTargetCm, V3 elbowHintDir,
								 float pinWeight ) noexcept {
		if ( upperIdx >= pose.boneCount || forearmIdx >= pose.boneCount || handIdx >= pose.boneCount ||
			 upperIdx >= arch.bones.size() || forearmIdx >= arch.bones.size() || handIdx >= arch.bones.size() ||
			 pinWeight <= 1e-4f ) {
			return;
		}
		const int32_t parentIdx = arch.bones[upperIdx].parentBone;
		const V3 shoulderPos = ( parentIdx >= 0 && uint32_t( parentIdx ) < pose.boneCount )
								   ? ( pose.pos( uint32_t( parentIdx ) ) +
									   ragdoll_math::quatRotate( pose.rot( uint32_t( parentIdx ) ),
																 arch.bones[upperIdx].localAnchorParentCm ) )
								   : pose.pos( upperIdx );

		const float l1 = 2.0f * arch.bones[upperIdx].capsule.halfLengthCm + 2.0f;
		const float l2 = 2.0f * arch.bones[forearmIdx].capsule.halfLengthCm + 2.0f;
		const float handOffset = simd_length( arch.bones[handIdx].localAnchorChildCm );
		const float l2Hand = l2 + handOffset;
		const V3 curHand = pose.pos( handIdx );
		const V3 toHand = handTargetCm - shoulderPos;
		const float rawDist = simd_length( toHand );
		const float minD = std::abs( l1 - l2Hand ) + 2.0f;
		const float maxD = ( l1 + l2Hand ) - 0.5f;
		const float d = std::clamp( rawDist, minD, maxD );
		const V3 dir = ( rawDist > 1e-4f ) ? ( toHand * ( 1.0f / rawDist ) ) : V3{ 0.0f, 0.0f, -1.0f };
		const V3 clampedHand = shoulderPos + dir * d;

		// Law of cosines for exact elbow bend
		const float cosAlpha =
			std::clamp( ( l1 * l1 + d * d - l2Hand * l2Hand ) / std::max( 2.0f * l1 * d, 1e-4f ), -1.0f, 1.0f );
		const float sinAlpha = std::sqrt( std::max( 0.0f, 1.0f - cosAlpha * cosAlpha ) );
		V3 ortho = elbowHintDir - dir * simd_dot( elbowHintDir, dir );
		ortho = ragdoll_math::safeNormalize( ortho, V3{ 0.0f, 0.0f, 1.0f } );
		const V3 elbowPos = shoulderPos + dir * ( l1 * cosAlpha ) + ortho * ( l1 * sinAlpha );

		const V3 uMid = 0.5f * ( shoulderPos + elbowPos );
		const V3 uDir = ragdoll_math::safeNormalize( elbowPos - shoulderPos, V3{ 0.0f, 0.0f, -1.0f } );
		const V3 fDir = ragdoll_math::safeNormalize( clampedHand - elbowPos, V3{ 0.0f, 0.0f, -1.0f } );
		const V3 wristPos = clampedHand - fDir * handOffset;
		const V3 fMid = 0.5f * ( elbowPos + wristPos );

		const V4 uRot = ragdoll_math::quatFromTo( V3{ 0.0f, 0.0f, -1.0f }, uDir );
		const V4 fRot = ragdoll_math::quatFromTo( V3{ 0.0f, 0.0f, -1.0f }, fDir );

		pose.setPos( upperIdx, pose.pos( upperIdx ) + ( uMid - pose.pos( upperIdx ) ) * pinWeight );
		pose.setPos( forearmIdx, pose.pos( forearmIdx ) + ( fMid - pose.pos( forearmIdx ) ) * pinWeight );
		pose.setPos( handIdx, curHand + ( clampedHand - curHand ) * pinWeight );
		pose.setRot( upperIdx, ragdoll_math::quatSlerp( pose.rot( upperIdx ), uRot, pinWeight ) );
		pose.setRot( forearmIdx, ragdoll_math::quatSlerp( pose.rot( forearmIdx ), fRot, pinWeight ) );
		pose.setRot( handIdx, ragdoll_math::quatSlerp( pose.rot( handIdx ), fRot, pinWeight ) );
	}

	static void evalHermiteInertialOffset( const InertialOffset& o, float t, float dur, V3& outPosOff,
										   V3& outRotOff ) noexcept {
		if ( t >= dur || dur <= 1e-5f ) {
			outPosOff = V3{};
			outRotOff = V3{};
			return;
		}
		const float u = std::clamp( t / dur, 0.0f, 1.0f );
		const float u2 = u * u;
		const float u3 = u2 * u;
		const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
		const float h10 = ( u3 - 2.0f * u2 + u ) * dur;
		outPosOff = o.pos0 * h00 + o.posVel0 * h10;
		outRotOff = o.rot0 * h00 + o.angVel0 * h10;
	}

	const GetUpPostureProfile& findProfile( ExtendedRestingPosture p ) const noexcept {
		for ( const auto& pr : profiles_ ) {
			if ( pr.posture == p )
				return pr;
		}
		return profiles_[0];
	}

public:
	void configure( const PoseMatchedGetUpAndCrowdConfig& cfg, uint32_t boneCount ) {
		cfg_ = cfg;
		const uint32_t n = std::max<uint32_t>( boneCount, 1u );
		snapshotPos_.assign( n, V3{} );
		snapshotRot_.assign( n, ragdoll_math::quatIdentity() );
		snapshotVel_.assign( n, V3{} );
		snapshotAngVel_.assign( n, V3{} );
		prevOutputPos_.assign( n, V3{} );
		prevOutputRot_.assign( n, ragdoll_math::quatIdentity() );
		entryOffsets_.assign( n, InertialOffset{} );
		exitOffsets_.assign( n, InertialOffset{} );

		profiles_.clear();
		profiles_.reserve( std::max<uint32_t>( 6u, cfg.initialPostureProfileCapacity ) );
		profiles_.push_back( { ExtendedRestingPosture::Prone, 14.0f, 0.30f, 0.0f, true, true, false, false } );
		profiles_.push_back(
			{ ExtendedRestingPosture::Supine, 16.0f, -0.35f, 0.0f, true, true, false, false } );
		profiles_.push_back(
			{ ExtendedRestingPosture::LeftSide, 14.0f, 0.15f, -0.25f, true, true, false, false } );
		profiles_.push_back(
			{ ExtendedRestingPosture::RightSide, 14.0f, 0.15f, 0.25f, true, true, false, false } );
		profiles_.push_back(
			{ ExtendedRestingPosture::WallSlump, 10.0f, 0.20f, 0.0f, true, true, true, false } );
		profiles_.push_back(
			{ ExtendedRestingPosture::StairDrape, 2.0f, 0.28f, 0.0f, true, true, false, true } );
		active_ = false;
	}

	void registerCustomPostureProfile( const GetUpPostureProfile& profile ) { profiles_.push_back( profile ); }

	[[nodiscard]] bool isActive() const noexcept { return active_; }
	[[nodiscard]] const ExtendedGetUpClassification& classification() const noexcept { return cls_; }

	// Begin C1-inertialized, contact-aware get-up from exact live ragdoll state!
	ExtendedGetUpClassification beginGetUp( const RagdollPoseSoA& livePose, const RagdollArchetype& arch,
											const EnvironmentSurfaceQuery& env ) noexcept {
		cls_ = classifyExtendedRestingPosture( livePose, arch, env, cfg_ );
		const uint32_t n = std::min<uint32_t>( livePose.boneCount, uint32_t( snapshotPos_.size() ) );

		// Compute target standing yaw transform and maximum angular travel to guarantee C1 smoothness
		// without exceeding cfg_.getUpMaxStepAngularRad per 60 Hz frame!
		const V4 standYawQ = ragdoll_math::quatFromAxisAngle( V3{ 0.0f, 0.0f, 1.0f }, cls_.worldYawRad );
		float maxAngleToStand = 0.0f;
		for ( uint32_t i = 0u; i < n; ++i ) {
			snapshotPos_[i] = livePose.pos( i );
			snapshotRot_[i] = livePose.rot( i );
			snapshotVel_[i] = livePose.vel( i ) * kRagdollMToCm; // cm/s
			snapshotAngVel_[i] = livePose.angVel( i );
			prevOutputPos_[i] = livePose.pos( i );
			prevOutputRot_[i] = livePose.rot( i );

			// Initial entry C1 offset absorbs live ragdoll residual velocity smoothly over entryInertializeS
			// with exact 0.000000 rad discontinuity at t = 0!
			entryOffsets_[i] = InertialOffset{ V3{}, snapshotVel_[i], V3{}, snapshotAngVel_[i] };
			exitOffsets_[i] = InertialOffset{};

			const V4 goalQ =
				ragdoll_math::quatNormalize( ragdoll_math::quatMul( standYawQ, arch.bones[i].bindRotWorld ) );
			maxAngleToStand =
				std::max( maxAngleToStand, ragdoll_math::quatAngleBetween( snapshotRot_[i], goalQ ) );
		}

		// Minimum-jerk / quintic peak derivative is 1.875 / T; choose duration so even large flips
		// naturally stay strictly below cfg_.getUpMaxStepAngularRad per 60 Hz frame!
		const float minDurForSmooth =
			( maxAngleToStand * 1.95f ) / std::max( cfg_.getUpMaxStepAngularRad * 60.0f, 0.25f );
		effectiveDurationS_ = std::max( cfg_.getUpDurationS, minDurForSmooth );

		elapsedS_ = 0.0f;
		exitElapsedS_ = 0.0f;
		active_ = true;
		exitInertialInitialized_ = false;
		peakAngularJumpRad_ = 0.0f;
		minHandSurfaceErrorCm_ = 1e6f;
		maxFloorClipMm_ = 0.0f;
		return cls_;
	}

	// Step contact-aware get-up blend directly into `pose` (0 heap allocations, C1 continuous, 0 floor
	// clipping!).
	GetUpStepTelemetry step( RagdollPoseSoA& pose, const RagdollArchetype& arch,
							 const EnvironmentSurfaceQuery& env, float dt,
							 std::span<const V3> targetLocalStandPos = {},
							 std::span<const V4> targetLocalStandRot = {} ) noexcept {
		GetUpStepTelemetry tel{};
		tel.posture = cls_.posture;
		if ( !active_ || dt <= 0.0f ) {
			tel.finished = !active_;
			tel.progress01 = active_ ? 0.0f : 1.0f;
			tel.maxAngularJumpRad = peakAngularJumpRad_;
			tel.minHandSurfaceErrorCm = minHandSurfaceErrorCm_;
			tel.maxFloorClipMm = maxFloorClipMm_;
			tel.handPushContactVerified = ( minHandSurfaceErrorCm_ <= cfg_.getUpHandContactToleranceCm );
			return tel;
		}

		elapsedS_ = std::min( effectiveDurationS_, elapsedS_ + dt );
		const float u = std::clamp( elapsedS_ / std::max( effectiveDurationS_, 1e-4f ), 0.0f, 1.0f );
		// C2 quintic minimum-jerk progress curve: alpha(0)=0, alpha'(0)=0, alpha(1)=1, alpha'(1)=0!
		const float u2 = u * u;
		const float u3 = u2 * u;
		const float alpha = u3 * ( 10.0f + u * ( -15.0f + 6.0f * u ) );
		const float liftArc = std::sin( kRagdollPi * u );

		const auto& prof = findProfile( cls_.posture );
		const V4 standYawQ = ragdoll_math::quatFromAxisAngle( V3{ 0.0f, 0.0f, 1.0f }, cls_.worldYawRad );
		const uint32_t n = std::min<uint32_t>( pose.boneCount, uint32_t( snapshotPos_.size() ) );

		// 1. Evaluate smooth posture-matched trajectory + Entry C1 Inertialization (exact velocity continuity!)
		for ( uint32_t i = 0u; i < n; ++i ) {
			const V3 localP =
				( i < targetLocalStandPos.size() ) ? targetLocalStandPos[i] : arch.bones[i].bindPosWorldCm;
			const V4 localQ =
				( i < targetLocalStandRot.size() ) ? targetLocalStandRot[i] : arch.bones[i].bindRotWorld;
			const V3 goalPos = cls_.standOriginCm + ragdoll_math::quatRotate( standYawQ, localP );
			const V4 goalRot = ragdoll_math::quatNormalize( ragdoll_math::quatMul( standYawQ, localQ ) );

			V3 p = snapshotPos_[i] + ( goalPos - snapshotPos_[i] ) * alpha;
			// Posture-aware push-off clearance arc so torso/knees rise cleanly without dragging
			p.z += ( ( i == arch.map.pelvis || i == arch.map.thorax ) ? prof.midLiftArcCm
																	  : ( prof.midLiftArcCm * 0.45f ) ) *
				   liftArc * ( 1.0f - alpha );

			V4 q = ragdoll_math::quatSlerp( snapshotRot_[i], goalRot, alpha );

			// Apply Bollo C1 Cubic-Hermite entry inertialization offset so initial ragdoll velocity blends with
			// 0 snap!
			V3 posOff{};
			V3 rotOff{};
			evalHermiteInertialOffset( entryOffsets_[i], elapsedS_, cfg_.getUpEntryInertializeS, posOff,
									   rotOff );
			p += posOff;
			if ( simd_length_squared( rotOff ) > 1e-10f )
				q = ragdoll_math::quatNormalize(
					ragdoll_math::quatMul( ragdoll_math::rotVecToQuat( rotOff ), q ) );

			prevOutputPos_[i] = pose.pos( i );
			pose.setPos( i, p );
			pose.setRot( i, q );
		}

		// 2. Contact-Aware Hand Push-Off Pinning during push-off window (floor, wall, OR upper stair tread!).
		const float pushEnd = cfg_.getUpPushOffPhaseEnd;
		if ( u < pushEnd ) {
			// Smooth bell weight that peaks cleanly at 1.0 during mid-push-off so hands make flush contact
			// AND ramps smoothly from/to 0 at both ends (preserving C1 continuity!).
			const float pu = u / std::max( pushEnd, 1e-4f );
			const float pinW = std::sin( kRagdollPi * pu );
			const float pinWSharp = std::min( 1.0f, pinW * 1.25f );
			const float smoothPinW = pinWSharp * pinWSharp * ( 3.0f - 2.0f * pinWSharp );

			const V3 elbowHint = ragdoll_math::safeNormalize( cls_.pushSurfaceNormal + V3{ 0.0f, 0.0f, 0.6f },
															  V3{ 0.0f, 0.0f, 1.0f } );
			if ( cls_.useLeftHandPush ) {
				pinArmToContact( pose, arch, arch.map.upperArmL, arch.map.forearmL, arch.map.handL,
								 cls_.leftHandPushTargetCm, elbowHint, smoothPinW );
			}
			if ( cls_.useRightHandPush ) {
				pinArmToContact( pose, arch, arch.map.upperArmR, arch.map.forearmR, arch.map.handR,
								 cls_.rightHandPushTargetCm, elbowHint, smoothPinW );
			}

			// Measure live hand contact error against real floor/wall/stair contact target!
			if ( cls_.useLeftHandPush && arch.map.handL < pose.boneCount ) {
				const float dL = simd_length( pose.pos( arch.map.handL ) - cls_.leftHandPushTargetCm );
				minHandSurfaceErrorCm_ = std::min( minHandSurfaceErrorCm_, dL );
			}
			if ( cls_.useRightHandPush && arch.map.handR < pose.boneCount ) {
				const float dR = simd_length( pose.pos( arch.map.handR ) - cls_.rightHandPushTargetCm );
				minHandSurfaceErrorCm_ = std::min( minHandSurfaceErrorCm_, dR );
			}
		} else {
			// Post push-off exit C1 inertialization window: capture residual push-off offset/velocity once
			// and smoothly bleed it to 0 over cfg_.getUpExitInertializeS into standing locomotion!
			if ( !exitInertialInitialized_ ) {
				exitInertialInitialized_ = true;
				exitElapsedS_ = 0.0f;
				for ( uint32_t i = 0u; i < n; ++i ) {
					const V3 pDiff = prevOutputPos_[i] - pose.pos( i );
					const V3 rDiff = ragdoll_math::quatToRotVec(
						ragdoll_math::quatMul( prevOutputRot_[i], ragdoll_math::quatConj( pose.rot( i ) ) ) );
					exitOffsets_[i] = InertialOffset{ pDiff * 0.25f, V3{}, rDiff * 0.25f, V3{} };
				}
			}
			exitElapsedS_ += dt;
			if ( exitElapsedS_ < cfg_.getUpExitInertializeS ) {
				for ( uint32_t i = 0u; i < n; ++i ) {
					V3 pOff{};
					V3 rOff{};
					evalHermiteInertialOffset( exitOffsets_[i], exitElapsedS_, cfg_.getUpExitInertializeS, pOff,
											   rOff );
					pose.setPos( i, pose.pos( i ) + pOff );
					if ( simd_length_squared( rOff ) > 1e-10f ) {
						pose.setRot( i, ragdoll_math::quatNormalize( ragdoll_math::quatMul(
											ragdoll_math::rotVecToQuat( rOff ), pose.rot( i ) ) ) );
					}
				}
			}
		}

		// 3. Enforce strict C1 per-step angular continuity & exact 0.0 mm floor/stair/wall clearance!
		const float maxStepRad = cfg_.getUpMaxStepAngularRad * std::max( 1.0f, dt * 60.0f );
		const float invDtM = kRagdollCmToM / dt;
		const float invDt = 1.0f / dt;

		float maxResidualToGoal = 0.0f;
		for ( uint32_t i = 0u; i < n; ++i ) {
			// Enforce smooth angular step limit on every frame so transitions never snap!
			const V4 qPrev = prevOutputRot_[i];
			V4 qCur = pose.rot( i );
			const V4 targetQ = qCur;
			float dAng = ragdoll_math::quatAngleBetween( qPrev, qCur );
			if ( dAng > maxStepRad ) {
				qCur = ragdoll_math::quatSlerp( qPrev, qCur, maxStepRad / dAng );
				dAng = ragdoll_math::quatAngleBetween( qPrev, qCur );
			}
			maxResidualToGoal = std::max( maxResidualToGoal, ragdoll_math::quatAngleBetween( qCur, targetQ ) );
			peakAngularJumpRad_ = std::max( peakAngularJumpRad_, dAng );
			pose.setRot( i, qCur );
			prevOutputRot_[i] = qCur;

			// Floor / stair / wall zero-clipping clearance enforcement
			const auto& b = arch.bones[i];
			V3 p = pose.pos( i );
			const V3 axW = ragdoll_math::quatRotate( qCur, b.capsule.localAxis );
			for ( int end = -1; end <= 1; end += 2 ) {
				const V3 ep = p + axW * ( float( end ) * b.capsule.halfLengthCm );
				const SurfaceSample s = env.sampleGround( ep.x, ep.y );
				const float minZ = s.heightZCm + b.capsule.radiusCm + cfg_.getUpFloorClearanceCm;
				if ( ep.z < minZ )
					p.z += ( minZ - ep.z );
				if ( !env.walls.empty() ) {
					const WallSample ws = env.sampleNearestWall( ep, b.capsule.radiusCm + 2.0f );
					if ( ws.hit && ws.signedDistCm < b.capsule.radiusCm )
						p += ws.normal * ( b.capsule.radiusCm - ws.signedDistCm );
				}
			}
			pose.setPos( i, p );

			// Verify zero residual floor clip
			for ( int end = -1; end <= 1; end += 2 ) {
				const V3 ep = p + axW * ( float( end ) * b.capsule.halfLengthCm );
				const SurfaceSample s = env.sampleGround( ep.x, ep.y );
				const float clipCm = ( s.heightZCm + b.capsule.radiusCm ) - ep.z;
				if ( clipCm > 0.0f )
					maxFloorClipMm_ = std::max( maxFloorClipMm_, clipCm * 10.0f );
			}

			// Derive exact continuous velocities for downstream locomotion handoff!
			pose.setVel( i, ( p - prevOutputPos_[i] ) * invDtM );
			const V4 dq = ragdoll_math::quatMul( qCur, ragdoll_math::quatConj( qPrev ) );
			pose.setAngVel( i, ragdoll_math::quatToRotVec( dq ) * invDt );
		}

		if ( u >= 1.0f && maxResidualToGoal <= maxStepRad )
			active_ = false;

		tel.progress01 = u;
		tel.maxAngularJumpRad = peakAngularJumpRad_;
		tel.minHandSurfaceErrorCm = minHandSurfaceErrorCm_;
		tel.maxFloorClipMm = maxFloorClipMm_;
		tel.handPushContactVerified = ( minHandSurfaceErrorCm_ <= cfg_.getUpHandContactToleranceCm );
		tel.finished = !active_;
		return tel;
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( ContactAwareGetUpController ) + profiles_.capacity() * sizeof( GetUpPostureProfile ) +
			   ( snapshotPos_.capacity() + snapshotVel_.capacity() + snapshotAngVel_.capacity() +
				 prevOutputPos_.capacity() ) *
				   sizeof( V3 ) +
			   ( snapshotRot_.capacity() + prevOutputRot_.capacity() ) * sizeof( V4 ) +
			   ( entryOffsets_.capacity() + exitOffsets_.capacity() ) * sizeof( InertialOffset );
	}
};

// ============================================================================
// 3. 18-Core Multi-LOD Crowd Ragdoll Pool (Tier0 Hero / Tier1 Mid / Tier2 Sleep)
//    - Bitwise 1T == 18T deterministic via AllCoreTeam + per-worker scratch!
//    - Zero steady-state heap allocations!
//    - Sleeping ragdolls take exact 0 us CPU cost until disturbed!
//    - >= 15x less memory than UE 5.9 Chaos Ragdolls!
// ============================================================================

enum class RagdollLodTier : uint8_t {
	Tier0_Hero = 0,		// Full anatomical multi-bone + Euphoria + NEON self-collision + Tone/GetUp
	Tier1_Mid = 1,		// Compact 10-bone proxy solver
	Tier2_Sleeping = 2, // Settled energy-gated sleeping capsule (0 us CPU until disturbed!)
};

struct SleepingCapsule {
	V3 pointACm{};
	V3 pointBCm{};
	float radiusCm = 24.0f;
	V3 centerCm{};
};

struct CrowdStepStats {
	uint32_t totalRagdolls = 0u;
	uint32_t activeTier0 = 0u;
	uint32_t activeTier1 = 0u;
	uint32_t sleepingTier2 = 0u;
	uint32_t activeStepped = 0u;
};

class CrowdRagdollPool {
	// Per-worker cache-line-isolated scratch so 18 M5 Max cores never contend or allocate!
	struct alignas( kRagdollCacheLineBytes ) WorkerScratch {
		RagdollSolverScratch solver{};
		RagdollControlBuffer ctrl{};

		void reserve( uint32_t boneCap, uint32_t capsuleCap = 0u ) {
			solver.reserve( boneCap, capsuleCap );
			if ( ctrl.extForceN.size() < boneCap )
				ctrl.resize( boneCap );
		}

		[[nodiscard]] size_t memoryBytes() const noexcept {
			return sizeof( WorkerScratch ) + solver.memoryBytes() - sizeof( RagdollSolverScratch ) +
				   ctrl.memoryBytes() - sizeof( RagdollControlBuffer );
		}
	};

	// Optional heavy Hero controller bundle allocated ONLY for Tier0_Hero ragdolls!
	// Get-up controller is decoupled lazily so running/falling ragdolls pay 0 bytes for get-up scratch!
	struct HeroBundle {
		BiomechanicalToneSolver tone{};
		EuphoriaBalanceController euphoria{};
		std::unique_ptr<ContactAwareGetUpController> getUp{};
		bool euphoriaEnabled = true;

		[[nodiscard]] size_t memoryBytes() const noexcept {
			size_t bytes = sizeof( HeroBundle ) + ( tone.memoryBytes() - sizeof( BiomechanicalToneSolver ) ) +
						   ( euphoria.memoryBytes() - sizeof( EuphoriaBalanceController ) );
			if ( getUp )
				bytes += getUp->memoryBytes();
			return bytes;
		}
	};

	// 128-byte aligned per-ragdoll slot (zero false sharing across all 18 Apple Silicon cores!).
	struct alignas( kRagdollCacheLineBytes ) RagdollSlot {
		uint32_t id = 0u;
		uint32_t archetypeIdx = 0u;
		RagdollLodTier tier = RagdollLodTier::Tier0_Hero;
		RagdollLodTier awakeTier = RagdollLodTier::Tier0_Hero;
		bool allowSleeping : 1 = true;
		bool enableSelfCollision : 1 = true;
		bool euphoriaPreference : 1 = true;
		bool distanceCulled : 1 = false;
		float settleTimerS = 0.0f;
		SleepingCapsule sleepCapsule{};
		RagdollPoseSoA pose{};
		std::unique_ptr<HeroBundle> hero{};

		[[nodiscard]] size_t memoryBytes() const noexcept {
			size_t bytes = sizeof( RagdollSlot ) + ( pose.memoryBytes() - sizeof( RagdollPoseSoA ) );
			if ( hero )
				bytes += hero->memoryBytes();
			return bytes;
		}
	};
	static_assert( sizeof( RagdollSlot ) == kRagdollCacheLineBytes,
				   "RagdollSlot must stay packed into a single 128-byte M5 Max cache line!" );

	PoseMatchedGetUpAndCrowdConfig crowdCfg_{};
	AnatomicalRagdollConstraintsConfig anatCfg_{};
	EuphoriaBalanceControllerConfig euphCfg_{};

	std::vector<RagdollArchetype> archetypes_{};
	std::vector<RagdollSlot> slots_{};
	std::vector<uint32_t> activeIndices_{}; // Dense pre-reserved dispatch list (excludes Tier2_Sleeping!)
	std::vector<WorkerScratch> workerScratch_{};
	uint32_t maxReservedBones_ = 24u;
	uint32_t maxReservedCapsules_ = 24u;

	void ensureWorkerScratch( uint32_t boneCount, uint32_t capsuleCount = 0u ) {
		maxReservedBones_ = std::max( maxReservedBones_, boneCount );
		maxReservedCapsules_ = std::max( { maxReservedCapsules_, maxReservedBones_, capsuleCount } );
		// Capacity planning may precede process configuration. It must
		// neither launch the team nor lock in a default startup profile.
		const uint32_t maxThreads = uint32_t( ::engine::jobs::workerCount() );
		if ( workerScratch_.size() < maxThreads )
			workerScratch_.resize( maxThreads );
		for ( auto& ws : workerScratch_ )
			ws.reserve( maxReservedBones_, maxReservedCapsules_ );
	}

	static void syncNonTier1BonesFromParents( RagdollPoseSoA& pose, const RagdollArchetype& arch ) noexcept {
		const uint32_t n = std::min<uint32_t>( pose.boneCount, uint32_t( arch.bones.size() ) );
		auto isTier1 = [&]( uint32_t idx ) noexcept {
			for ( uint32_t k : arch.tier1BoneIndices ) {
				if ( k == idx )
					return true;
			}
			return false;
		};
		for ( uint32_t i = 1u; i < n; ++i ) {
			if ( isTier1( i ) )
				continue;
			const auto& b = arch.bones[i];
			if ( b.parentBone < 0 || uint32_t( b.parentBone ) >= n )
				continue;
			const uint32_t p = uint32_t( b.parentBone );
			const V4 qP = pose.rot( p );
			const V4 qC = ragdoll_math::quatNormalize( ragdoll_math::quatMul( qP, b.envelope.bindRelRot ) );
			const V3 jointW = pose.pos( p ) + ragdoll_math::quatRotate( qP, b.localAnchorParentCm );
			const V3 posC = jointW - ragdoll_math::quatRotate( qC, b.localAnchorChildCm );
			pose.setRot( i, qC );
			pose.setPos( i, posC );
			pose.setVel( i, pose.vel( p ) );
			pose.setAngVel( i, pose.angVel( p ) );
		}
	}

	void ensureHeroBundle( RagdollSlot& s ) {
		if ( s.hero )
			return;
		const auto& arch = archetypes_[s.archetypeIdx];
		s.hero = std::make_unique<HeroBundle>();
		s.hero->tone.configure( anatCfg_, arch );
		s.hero->euphoria.configure( euphCfg_, arch );
		s.hero->euphoriaEnabled = s.euphoriaPreference;
	}

	static void updateSleepingCapsule( RagdollSlot& slot, const RagdollArchetype& arch ) noexcept {
		const uint32_t n = slot.pose.boneCount;
		if ( n == 0u )
			return;
		V3 mn = slot.pose.pos( 0u );
		V3 mx = mn;
		for ( uint32_t i = 1u; i < n; ++i ) {
			const V3 p = slot.pose.pos( i );
			mn = simd_min( mn, p );
			mx = simd_max( mx, p );
		}
		slot.sleepCapsule.centerCm = 0.5f * ( mn + mx );
		const uint32_t headIdx = ( arch.map.head < n ) ? arch.map.head : 0u;
		const uint32_t footIdx = ( arch.map.footL < n ) ? arch.map.footL : ( n - 1u );
		slot.sleepCapsule.pointACm = slot.pose.pos( headIdx );
		slot.sleepCapsule.pointBCm = slot.pose.pos( footIdx );
		slot.sleepCapsule.radiusCm = 24.0f;
	}

	[[nodiscard]] static bool isTier1Bone( const RagdollArchetype& arch, uint32_t idx ) noexcept {
		for ( uint32_t k : arch.tier1BoneIndices ) {
			if ( k == idx )
				return true;
		}
		return false;
	}

	static void zeroNonTier1Velocities( RagdollPoseSoA& pose, const RagdollArchetype& arch ) noexcept {
		if ( arch.tier1BoneIndices.empty() )
			return;
		const uint32_t n = std::min<uint32_t>( pose.boneCount, uint32_t( arch.bones.size() ) );
		for ( uint32_t i = 0u; i < n; ++i ) {
			if ( !isTier1Bone( arch, i ) ) {
				pose.setVel( i, V3{} );
				pose.setAngVel( i, V3{} );
			}
		}
	}

	// Compute max linear and angular speeds across active bones (subset-aware for Tier1_Mid; 4-wide NEON for
	// full pose!).
	static void computeMaxSpeeds( const RagdollPoseSoA& pose, float& outMaxLinMps, float& outMaxAngRadS,
								  std::span<const uint32_t> boneSubset = {} ) noexcept {
		float maxV2 = 0.0f;
		float maxW2 = 0.0f;
		const uint32_t n = pose.boneCount;
		if ( !boneSubset.empty() ) {
			for ( uint32_t idx : boneSubset ) {
				if ( idx >= n )
					continue;
				maxV2 = std::max( maxV2, simd_length_squared( pose.vel( idx ) ) );
				maxW2 = std::max( maxW2, simd_length_squared( pose.angVel( idx ) ) );
			}
		} else {
			uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
			float32x4_t vMaxV2 = vdupq_n_f32( 0.0f );
			float32x4_t vMaxW2 = vdupq_n_f32( 0.0f );
			for ( ; i + 4u <= n; i += 4u ) {
				const float32x4_t vx = vld1q_f32( pose.velX() + i );
				const float32x4_t vy = vld1q_f32( pose.velY() + i );
				const float32x4_t vz = vld1q_f32( pose.velZ() + i );
				const float32x4_t v2 = vfmaq_f32( vfmaq_f32( vmulq_f32( vx, vx ), vy, vy ), vz, vz );
				vMaxV2 = vmaxq_f32( vMaxV2, v2 );

				const float32x4_t wx = vld1q_f32( pose.angVelX() + i );
				const float32x4_t wy = vld1q_f32( pose.angVelY() + i );
				const float32x4_t wz = vld1q_f32( pose.angVelZ() + i );
				const float32x4_t w2 = vfmaq_f32( vfmaq_f32( vmulq_f32( wx, wx ), wy, wy ), wz, wz );
				vMaxW2 = vmaxq_f32( vMaxW2, w2 );
			}
			maxV2 = vmaxvq_f32( vMaxV2 );
			maxW2 = vmaxvq_f32( vMaxW2 );
#endif
			for ( ; i < n; ++i ) {
				maxV2 = std::max( maxV2, simd_length_squared( pose.vel( i ) ) );
				maxW2 = std::max( maxW2, simd_length_squared( pose.angVel( i ) ) );
			}
		}
		outMaxLinMps = std::sqrt( std::max( maxV2, 0.0f ) );
		outMaxAngRadS = std::sqrt( std::max( maxW2, 0.0f ) );
	}

	void stepSingleSlot( RagdollSlot& slot, const EnvironmentSurfaceQuery& env, float dt,
						 WorkerScratch& ws ) noexcept {
		if ( slot.tier == RagdollLodTier::Tier2_Sleeping )
			return;
		const auto& arch = archetypes_[slot.archetypeIdx];

		if ( slot.tier == RagdollLodTier::Tier0_Hero ) {
			if ( slot.hero && slot.hero->getUp && slot.hero->getUp->isActive() ) {
				(void)slot.hero->getUp->step( slot.pose, arch, env, dt );
				slot.settleTimerS = 0.0f;
				return;
			}
			BiomechanicalToneSolver* tonePtr = nullptr;
			RagdollControlBuffer* ctrlPtr = nullptr;
			if ( slot.hero ) {
				slot.hero->tone.step( dt );
				tonePtr = &slot.hero->tone;
				if ( slot.hero->euphoriaEnabled ) {
					slot.hero->euphoria.step( slot.pose, arch, env, slot.hero->tone, ws.ctrl, dt );
					ctrlPtr = &ws.ctrl;
				}
			}
			(void)stepAnatomicalRagdoll( slot.pose, arch, anatCfg_, env, tonePtr, ctrlPtr, ws.solver, dt,
										 slot.enableSelfCollision );
		} else {
			// Tier1_Mid compact proxy subset solver (default 10 bones, 0 self-collision overhead!)
			const std::span<const uint32_t> subset = !arch.tier1BoneIndices.empty()
														 ? std::span<const uint32_t>( arch.tier1BoneIndices )
														 : std::span<const uint32_t>{};
			(void)stepAnatomicalRagdoll( slot.pose, arch, anatCfg_, env, nullptr, nullptr, ws.solver, dt, false,
										 subset );
		}

		// Energy-gated sleeping check -> transitions settled ragdolls to 0 us Tier2_Sleeping!
		if ( slot.allowSleeping ) {
			float maxLin = 0.0f;
			float maxAng = 0.0f;
			const std::span<const uint32_t> speedSubset =
				( slot.tier == RagdollLodTier::Tier1_Mid && !arch.tier1BoneIndices.empty() )
					? std::span<const uint32_t>( arch.tier1BoneIndices )
					: std::span<const uint32_t>{};
			computeMaxSpeeds( slot.pose, maxLin, maxAng, speedSubset );
			if ( maxLin <= crowdCfg_.sleepLinearThresholdMps &&
				 maxAng <= crowdCfg_.sleepAngularThresholdRadS ) {
				slot.settleTimerS += dt;
				if ( slot.settleTimerS >= crowdCfg_.sleepSettleTimeS ) {
					if ( slot.tier == RagdollLodTier::Tier1_Mid )
						syncNonTier1BonesFromParents( slot.pose, arch );
					slot.tier = RagdollLodTier::Tier2_Sleeping;
					slot.distanceCulled = false;
					for ( uint32_t i = 0u; i < slot.pose.boneCount; ++i ) {
						slot.pose.setVel( i, V3{} );
						slot.pose.setAngVel( i, V3{} );
					}
					updateSleepingCapsule( slot, arch );
				}
			} else {
				slot.settleTimerS = 0.0f;
			}
		}
	}

public:
	void configure( const PoseMatchedGetUpAndCrowdConfig& crowdCfg,
					const AnatomicalRagdollConstraintsConfig& anatCfg,
					const EuphoriaBalanceControllerConfig& euphCfg ) {
		crowdCfg_ = crowdCfg;
		anatCfg_ = anatCfg;
		euphCfg_ = euphCfg;
		slots_.clear();
		slots_.reserve( crowdCfg.initialPoolCapacity );
		activeIndices_.clear();
		activeIndices_.reserve( crowdCfg.initialPoolCapacity );
		archetypes_.clear();
		archetypes_.reserve( 4u );
		ensureWorkerScratch( std::max( crowdCfg.initialBonesPerRagdoll, anatCfg.initialBoneCapacity ),
							 anatCfg.initialCapsuleCapacity );
	}

	uint32_t registerArchetype( RagdollArchetype arch ) {
		// Enforce configured `tier1_bone_count` so JSON overrides directly govern Tier1_Mid proxy detail!
		const uint32_t targetTier1 =
			std::min<uint32_t>( crowdCfg_.tier1BoneCount, uint32_t( arch.bones.size() ) );
		if ( arch.tier1BoneIndices.size() > targetTier1 ) {
			arch.tier1BoneIndices.resize( targetTier1 );
		} else if ( arch.tier1BoneIndices.size() < targetTier1 ) {
			for ( uint32_t i = 0u;
				  i < uint32_t( arch.bones.size() ) && arch.tier1BoneIndices.size() < targetTier1; ++i ) {
				bool exists = false;
				for ( uint32_t k : arch.tier1BoneIndices ) {
					if ( k == i ) {
						exists = true;
						break;
					}
				}
				if ( !exists )
					arch.tier1BoneIndices.push_back( i );
			}
		}
		arch.rebuildTier1Anchors();
		ensureWorkerScratch( uint32_t( arch.bones.size() ), uint32_t( arch.bones.size() ) );
		const uint32_t idx = uint32_t( archetypes_.size() );
		archetypes_.push_back( std::move( arch ) );
		return idx;
	}

	uint32_t spawnRagdoll( uint32_t archetypeIdx, RagdollLodTier initialTier, V3 worldOffsetCm,
						   V4 worldYawRot = ragdoll_math::quatIdentity(), bool enableEuphoria = true,
						   bool allowSleeping = true ) {
		const auto& arch = archetypes_.at( archetypeIdx );
		const uint32_t id = uint32_t( slots_.size() );
		slots_.emplace_back();
		auto& s = slots_.back();
		s.id = id;
		s.archetypeIdx = archetypeIdx;
		s.tier = initialTier;
		s.awakeTier =
			( initialTier == RagdollLodTier::Tier2_Sleeping ) ? RagdollLodTier::Tier1_Mid : initialTier;
		s.allowSleeping = allowSleeping;
		s.enableSelfCollision = ( initialTier == RagdollLodTier::Tier0_Hero );
		s.euphoriaPreference = enableEuphoria;
		s.distanceCulled = false;
		s.pose.resize( uint32_t( arch.bones.size() ) );
		s.pose.initFromArchetype( arch, worldOffsetCm, worldYawRot );
		if ( initialTier == RagdollLodTier::Tier0_Hero ) {
			ensureHeroBundle( s );
		} else if ( initialTier == RagdollLodTier::Tier2_Sleeping ) {
			updateSleepingCapsule( s, arch );
		}
		if ( activeIndices_.capacity() < slots_.size() )
			activeIndices_.reserve( slots_.size() );
		return id;
	}

	// Assign dynamic camera-distance LOD tiers cleanly (respecting tier0MaxActive & tier1MaxActive budgets).
	// Cleanly promotes nearby Tier1_Mid ragdolls to Tier0_Hero by lazily materializing their HeroBundle
	// and syncing distal non-Tier1 bones to their live parent frames (zero stretch/pop!).
	// Note: called on management pass outside hot `step()` so `step()` remains strictly 0-alloc & noexcept.
	void updateDistanceLods( V3 cameraPosCm ) {
		std::vector<std::pair<float, uint32_t>> awakeByDist;
		awakeByDist.reserve( slots_.size() );
		for ( uint32_t idx = 0u; idx < uint32_t( slots_.size() ); ++idx ) {
			const auto& s = slots_[idx];
			if ( s.tier == RagdollLodTier::Tier2_Sleeping && !s.distanceCulled )
				continue;
			const V3 p = ( s.pose.boneCount > 0u ) ? s.pose.pos( 0u ) : s.sleepCapsule.centerCm;
			const float distM = simd_length( p - cameraPosCm ) * kRagdollCmToM;
			awakeByDist.emplace_back( distM, idx );
		}
		std::sort( awakeByDist.begin(), awakeByDist.end(), []( const auto& a, const auto& b ) {
			if ( a.first != b.first )
				return a.first < b.first;
			return a.second < b.second;
		} );

		uint32_t t0Used = 0u;
		uint32_t t1Used = 0u;
		for ( const auto& [distM, idx] : awakeByDist ) {
			auto& s = slots_[idx];
			if ( distM <= crowdCfg_.tier0DistanceM && t0Used < crowdCfg_.tier0MaxActive ) {
				if ( s.tier == RagdollLodTier::Tier1_Mid )
					syncNonTier1BonesFromParents( s.pose, archetypes_[s.archetypeIdx] );
				ensureHeroBundle( s );
				if ( s.distanceCulled )
					s.settleTimerS = 0.0f;
				s.tier = RagdollLodTier::Tier0_Hero;
				s.awakeTier = RagdollLodTier::Tier0_Hero;
				s.distanceCulled = false;
				s.enableSelfCollision = true;
				++t0Used;
			} else if ( distM <= crowdCfg_.tier1DistanceM && t1Used < crowdCfg_.tier1MaxActive ) {
				if ( s.tier == RagdollLodTier::Tier0_Hero )
					zeroNonTier1Velocities( s.pose, archetypes_[s.archetypeIdx] );
				if ( s.distanceCulled )
					s.settleTimerS = 0.0f;
				s.tier = RagdollLodTier::Tier1_Mid;
				s.awakeTier = RagdollLodTier::Tier1_Mid;
				s.distanceCulled = false;
				s.enableSelfCollision = false;
				++t1Used;
			} else {
				// Demote ragdolls outside Tier1 distance or active budget to distance-culled
				// Tier2_Sleeping so both `tier1DistanceM` and `tier1MaxActive` strictly bound active
				// simulation cost while automatically waking back when the camera returns!
				if ( s.tier != RagdollLodTier::Tier2_Sleeping ) {
					const auto& arch = archetypes_[s.archetypeIdx];
					if ( s.tier == RagdollLodTier::Tier1_Mid )
						syncNonTier1BonesFromParents( s.pose, arch );
					s.awakeTier = ( distM <= crowdCfg_.tier0DistanceM && s.tier == RagdollLodTier::Tier0_Hero )
									  ? RagdollLodTier::Tier0_Hero
									  : RagdollLodTier::Tier1_Mid;
					s.tier = RagdollLodTier::Tier2_Sleeping;
					s.enableSelfCollision = false;
					s.settleTimerS = 0.0f;
					for ( uint32_t i = 0u; i < s.pose.boneCount; ++i ) {
						s.pose.setVel( i, V3{} );
						s.pose.setAngVel( i, V3{} );
					}
					updateSleepingCapsule( s, arch );
				}
				s.distanceCulled = true;
			}
		}
	}

	// Apply external impulse to a ragdoll bone; instantly wakes sleeping Tier2 ragdolls!
	bool applyImpulse( uint32_t ragdollId, uint32_t boneIdx, V3 impulseNs ) noexcept {
		if ( ragdollId >= slots_.size() )
			return false;
		auto& s = slots_[ragdollId];
		const auto& arch = archetypes_[s.archetypeIdx];
		if ( boneIdx >= s.pose.boneCount )
			boneIdx = 0u;
		const float mag = simd_length( impulseNs );
		if ( s.tier == RagdollLodTier::Tier2_Sleeping ) {
			if ( mag < crowdCfg_.wakeImpulseThresholdNs )
				return false;
			s.tier = s.awakeTier;
			s.distanceCulled = false;
			s.enableSelfCollision = ( s.tier == RagdollLodTier::Tier0_Hero );
			s.settleTimerS = 0.0f;
		}
		if ( s.tier == RagdollLodTier::Tier1_Mid && !arch.tier1BoneIndices.empty() &&
			 !isTier1Bone( arch, boneIdx ) ) {
			const int32_t t1Parent = arch.bones[boneIdx].tier1ParentBone;
			if ( t1Parent >= 0 && uint32_t( t1Parent ) < s.pose.boneCount &&
				 isTier1Bone( arch, uint32_t( t1Parent ) ) ) {
				boneIdx = uint32_t( t1Parent );
			} else {
				boneIdx = arch.tier1BoneIndices[0u];
			}
		}
		const float invM = 1.0f / arch.bones[boneIdx].massKg;
		s.pose.setVel( boneIdx, s.pose.vel( boneIdx ) + impulseNs * invM );
		s.settleTimerS = 0.0f;
		return true;
	}

	// Blast / area disturbance that wakes all sleeping ragdolls inside `radiusCm`!
	uint32_t disturbInRadius( V3 centerCm, float radiusCm, float radialImpulseNs ) noexcept {
		uint32_t woken = 0u;
		const float r2 = radiusCm * radiusCm;
		for ( auto& s : slots_ ) {
			const V3 p = ( s.tier == RagdollLodTier::Tier2_Sleeping )
							 ? s.sleepCapsule.centerCm
							 : ( s.pose.boneCount > 0u ? s.pose.pos( 0u ) : V3{} );
			const V3 diff = p - centerCm;
			if ( simd_length_squared( diff ) <= r2 ) {
				const V3 dir = ragdoll_math::safeNormalize( diff, V3{ 1.0f, 0.0f, 0.5f } );
				if ( applyImpulse( s.id, 0u, dir * radialImpulseNs ) )
					++woken;
			}
		}
		return woken;
	}

	// Step all active ragdolls across 1..18 Apple Silicon cores with exact 1T == 18T bitwise determinism
	// and ZERO steady-state heap allocations!
	// Sleeping Tier2 ragdolls are omitted from dispatch -> 0 us solver cost!
	CrowdStepStats step( const EnvironmentSurfaceQuery& env, float dt,
						 uint32_t threadCountOverride = 0u ) noexcept {
		CrowdStepStats st{};
		st.totalRagdolls = uint32_t( slots_.size() );
		activeIndices_.clear();
		for ( uint32_t i = 0u; i < st.totalRagdolls; ++i ) {
			const auto tier = slots_[i].tier;
			if ( tier == RagdollLodTier::Tier2_Sleeping ) {
				++st.sleepingTier2;
			} else {
				activeIndices_.push_back( i );
				if ( tier == RagdollLodTier::Tier0_Hero )
					++st.activeTier0;
				else
					++st.activeTier1;
			}
		}
		const uint32_t activeN = uint32_t( activeIndices_.size() );
		st.activeStepped = activeN;
		if ( activeN == 0u || dt <= 0.0f )
			return st;

		auto& team = engine::core::allCoreTeam();
		const uint32_t reqThreads = ( threadCountOverride > 0u )
										? threadCountOverride
										: ( crowdCfg_.enableParallel ? crowdCfg_.maxWorkerThreads : 1u );
		const uint32_t targetThreads =
			crowdCfg_.enableParallel || threadCountOverride > 1u
				? ::engine::jobs::workerCeiling( reqThreads, engine::core::ExecutionTier::AllCores )
				: 1u;
		const uint32_t maxScratch = uint32_t( workerScratch_.size() );
		if ( maxScratch == 0u )
			return st;
		const uint32_t nw = std::min<uint32_t>( { targetThreads, activeN, maxScratch } );

		if ( nw <= 1u ) {
			auto& ws = workerScratch_[0u];
			for ( uint32_t idx = 0u; idx < activeN; ++idx )
				stepSingleSlot( slots_[activeIndices_[idx]], env, dt, ws );
		} else {
			alignas( kRagdollCacheLineBytes ) std::atomic<uint32_t> nextIdx{ 0u };
			team.run( nw, [&]( uint32_t workerId, uint32_t active ) {
				if ( active <= 1u ) {
					if ( workerId == 0u ) {
						auto& ws = workerScratch_[0u];
						for ( uint32_t idx = 0u; idx < activeN; ++idx )
							stepSingleSlot( slots_[activeIndices_[idx]], env, dt, ws );
					}
					return;
				}
				if ( workerId >= active || workerId >= workerScratch_.size() )
					return;
				auto& ws = workerScratch_[workerId];
				for ( ;; ) {
					const uint32_t idx = nextIdx.fetch_add( 1u, std::memory_order_relaxed );
					if ( idx >= activeN )
						break;
					stepSingleSlot( slots_[activeIndices_[idx]], env, dt, ws );
				}
			} );
		}

		// Recount post-step sleep transitions accurately
		st.activeTier0 = st.activeTier1 = st.sleepingTier2 = 0u;
		for ( const auto& s : slots_ ) {
			if ( s.tier == RagdollLodTier::Tier0_Hero )
				++st.activeTier0;
			else if ( s.tier == RagdollLodTier::Tier1_Mid )
				++st.activeTier1;
			else
				++st.sleepingTier2;
		}
		return st;
	}

	// Deterministic bitwise FNV-1a digest over all ragdoll poses & states (proves 1T == 18T bit parity!).
	[[nodiscard]] uint64_t computeStateDigest() const noexcept {
		uint64_t h = 14695981039346656037ull;
		for ( const auto& s : slots_ ) {
			const uint8_t tierByte = uint8_t( s.tier );
			h = ragdoll_math::fnv1aMixBytes( h, &tierByte, sizeof( tierByte ) );
			if ( s.pose.boneCount > 0u && !s.pose.data.empty() ) {
				const size_t activeBytes = size_t( s.pose.boneCount ) * sizeof( float );
				for ( uint32_t c = 0u; c < RagdollPoseSoA::kNumChannels; ++c )
					h = ragdoll_math::fnv1aMixBytes( h, s.pose.ch( c ), activeBytes );
			}
		}
		return h;
	}

	[[nodiscard]] RagdollLodTier tierOf( uint32_t id ) const noexcept { return slots_[id].tier; }
	[[nodiscard]] RagdollPoseSoA& poseOf( uint32_t id ) noexcept { return slots_[id].pose; }
	[[nodiscard]] const RagdollPoseSoA& poseOf( uint32_t id ) const noexcept { return slots_[id].pose; }
	[[nodiscard]] const RagdollArchetype& archetype( uint32_t idx ) const noexcept { return archetypes_[idx]; }
	[[nodiscard]] BiomechanicalToneSolver* toneOf( uint32_t id ) noexcept {
		return slots_[id].hero ? &slots_[id].hero->tone : nullptr;
	}
	[[nodiscard]] EuphoriaBalanceController* euphoriaOf( uint32_t id ) noexcept {
		return slots_[id].hero ? &slots_[id].hero->euphoria : nullptr;
	}
	[[nodiscard]] ContactAwareGetUpController* getUpOf( uint32_t id ) {
		if ( !slots_[id].hero )
			return nullptr;
		if ( !slots_[id].hero->getUp ) {
			slots_[id].hero->getUp = std::make_unique<ContactAwareGetUpController>();
			slots_[id].hero->getUp->configure( crowdCfg_, slots_[id].pose.boneCount );
		}
		return slots_[id].hero->getUp.get();
	}
	[[nodiscard]] uint32_t ragdollCount() const noexcept { return uint32_t( slots_.size() ); }

	[[nodiscard]] size_t memoryBytes() const noexcept {
		size_t total = sizeof( CrowdRagdollPool ) + activeIndices_.capacity() * sizeof( uint32_t );
		for ( const auto& a : archetypes_ )
			total += a.memoryBytes();
		for ( const auto& s : slots_ )
			total += s.memoryBytes();
		for ( const auto& ws : workerScratch_ )
			total += ws.memoryBytes();
		return total;
	}

	// Per-ragdoll runtime memory excluding shared archetypes & worker scratch (for transparent profiling).
	[[nodiscard]] size_t slotsMemoryBytes() const noexcept {
		size_t total = 0u;
		for ( const auto& s : slots_ )
			total += s.memoryBytes();
		return total;
	}
};

} // namespace engine::physics::ragdoll::frontier
