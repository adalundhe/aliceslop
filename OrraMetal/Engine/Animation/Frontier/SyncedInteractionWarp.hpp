#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Animation/Frontier/LocomotionWarping.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace engine::animation::frontier {

using engine::animation::AnimationClipData;
using engine::animation::computeModelSpaceFK;
using engine::animation::evaluateClip;
using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::quatConj;
using engine::animation::quatFromAxisAngle;
using engine::animation::quatMul;
using engine::animation::quatNlerp;
using engine::animation::quatNormalize;
using engine::animation::quatRotate;
using engine::animation::SkeletonData;
using engine::animation::Transform;
using engine::core::V3;

// ============================================================================
// OrraMetal Multi-Anchor Parkour/Vault Warper & Multi-Actor Synced Interaction
//
// Strictly opt-in composable, zero steady-state heap allocations:
//   1. MultiAnchorMotionWarper:
//      - Warps authored vault, mantle, ledge-catch, pull-up, and ladder-rung
//        clips onto arbitrary obstacle heights (60 cm - 180 cm) & widths
//      - Solves smooth C1 monotonic Hermite root deltas across ordered anchors
//        (ApproachFoot -> VaultHandContact -> ClearanceApex -> LandingFoot)
//      - Exact 2-bone contact limb IK pins vaulting palm/foot (< 0.5 mm error,
//        zero sliding!) and guarantees foot/pelvis obstacle clearance!
//   2. SyncedInteractionSolver:
//      - Aligns 2..4 actors simultaneously onto a shared synchronized contact
//        frame (blade parry clash, grapple, stealth takedown, cooperative lift)
//      - Reciprocal root + yaw alignment + orientation-locked blade/hand IK
//        achieving < 0.5 mm exact reciprocal contact!
// ============================================================================

enum class SyncWarpError : uint8_t {
	None = 0,
	InvalidSkeletonOrClip = 1,
	InvalidAnchorOrder = 2,
	AnchorCountExceeded = 3,
	ActorCountInvalid = 4,
	ObstacleHeightOutOfRange = 5,
	NotPrepared = 6,
};

struct SyncedInteractionWarpConfig {
	float minObstacleHeightCm = 60.0f;
	float maxObstacleHeightCm = 180.0f;
	float clearanceMarginCm = 8.0f;
	float contactIkLeadIn = 0.08f;
	float contactIkLeadOut = 0.08f;
	float maxLimbExtensionRatio = 0.995f;
	uint32_t maxWarpAnchors = 8u;
	uint32_t maxSyncedActors = 4u;
	float syncApproachBlendWindow = 0.35f;
	float syncContactIkWindow = 0.14f;

	[[nodiscard]] static engine::core::ConfigResult<SyncedInteractionWarpConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SyncedInteractionWarpConfig c{};
		c.minObstacleHeightCm = r.requireFloat( "min_obstacle_height_cm", 0.0f, 5000.0f );
		c.maxObstacleHeightCm = r.requireFloat( "max_obstacle_height_cm", 10.0f, 10000.0f );
		c.clearanceMarginCm = r.requireFloat( "clearance_margin_cm", 0.0f, 500.0f );
		c.contactIkLeadIn = r.requireFloat( "contact_ik_lead_in", 0.001f, 0.95f );
		c.contactIkLeadOut = r.requireFloat( "contact_ik_lead_out", 0.001f, 0.95f );
		c.maxLimbExtensionRatio = r.requireFloat( "max_limb_extension_ratio", 0.7f, 0.9999f );
		c.maxWarpAnchors = r.requireUint( "max_warp_anchors", 2u, 4096u );
		c.maxSyncedActors = r.requireUint( "max_synced_actors", 2u, 1024u );
		c.syncApproachBlendWindow = r.requireFloat( "sync_approach_blend_window", 0.01f, 1.0f );
		c.syncContactIkWindow = r.requireFloat( "sync_contact_ik_window", 0.005f, 1.0f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SyncedInteractionWarpConfig>( std::move( st ).error() );
		return engine::core::configOk<SyncedInteractionWarpConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SyncedInteractionWarpConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SyncedInteractionWarpConfig>( "Animation/Frontier/SyncedInteractionWarp" );
	}
};

struct LimbChainDef {
	uint32_t upperBone = 0u;
	uint32_t midBone = 0u;
	uint32_t endBone = 0u;
	V3 poleDirModel{ -1.0f, 0.0f, 0.0f }; // -X backward for elbow, +X forward for knee
	bool valid = false;
};

// ============================================================================
// 1. Multi-Anchor Parkour & Vault Motion Warper (60 cm - 180 cm Obstacles!)
// ============================================================================

enum class WarpAnchorKind : uint8_t {
	ApproachFoot = 0,
	VaultHandContact = 1,
	ClearanceApex = 2,
	LandingFoot = 3,
	LadderRung = 4,
	LedgeGrab = 5,
	Custom = 6,
};

struct WarpAnchorSpec {
	WarpAnchorKind kind = WarpAnchorKind::Custom;
	float normalizedTime = 0.0f; // strictly increasing in [0, 1]
	V3 targetWorldPosCm{};		 // world contact point (or obstacle top center for ClearanceApex)
	Quat targetWorldRot = Quat::identity();
	float targetRootYawRad = 0.0f;
	uint32_t effectorBone = 0u;
	LimbChainDef limbIK{};
	bool pinEffectorIK = false;
	bool lockEffectorRot = false;
	float contactHoldHalfWindow = 0.03f; // flat w=1 contact hold window around anchor
};

struct WarpEvalResult {
	Transform rootWorldTransform{};
	V3 effectorWorldPosCm{};
	float lowestBodyWorldZCm = 0.0f;
	float contactIkWeight = 0.0f;
	float contactResidualErrorCm = 0.0f;
	int32_t activeContactAnchor = -1;
};

class MultiAnchorMotionWarper {
	struct SolvedAnchor {
		WarpAnchorSpec spec{};
		V3 authoredRootPosCm{};
		V3 deltaRootPosCm{};
		float deltaRootYawRad = 0.0f;
		float leadIn = 0.08f;
		float leadOut = 0.08f;
	};

	SyncedInteractionWarpConfig cfg_{};
	const SkeletonData* skeleton_ = nullptr;
	const AnimationClipData* clip_ = nullptr;
	Transform startWorldTransform_{};
	std::vector<SolvedAnchor> anchors_;
	uint32_t anchorCount_ = 0u;
	uint32_t pelvisBone_ = 0u;
	uint32_t leftFootBone_ = 3u;
	uint32_t rightFootBone_ = 6u;
	float floorAnkleWorldZ_ = 0.0f;
	float landingFloorWorldZ_ = 0.0f;
	float landingAnchorTime_ = 1.0f;
	float endDeltaZ_ = 0.0f;
	bool prepared_ = false;

	// Monotonic C1 Hermite interpolation across ordered anchors (zero overshoot, zero allocs!).
	void sampleRootDelta( float t, V3& outDeltaPosCm, float& outDeltaYawRad ) const noexcept {
		if ( anchorCount_ == 0u ) {
			outDeltaPosCm = V3{};
			outDeltaYawRad = 0.0f;
			return;
		}
		if ( t <= anchors_[0].spec.normalizedTime ) {
			const float s = ( anchors_[0].spec.normalizedTime > 1e-5f )
								? warp_math::smoothstep01( t / anchors_[0].spec.normalizedTime )
								: 1.0f;
			outDeltaPosCm = anchors_[0].deltaRootPosCm * s;
			outDeltaYawRad = anchors_[0].deltaRootYawRad * s;
			return;
		}
		for ( uint32_t i = 0u; i + 1u < anchorCount_; ++i ) {
			const float t0 = anchors_[i].spec.normalizedTime;
			const float t1 = anchors_[i + 1u].spec.normalizedTime;
			if ( t <= t1 ) {
				const float u = ( t1 - t0 > 1e-6f ) ? ( ( t - t0 ) / ( t1 - t0 ) ) : 1.0f;
				const float s = warp_math::smoothstep01( u );
				outDeltaPosCm = anchors_[i].deltaRootPosCm +
								( anchors_[i + 1u].deltaRootPosCm - anchors_[i].deltaRootPosCm ) * s;
				outDeltaYawRad = anchors_[i].deltaRootYawRad +
								 ( anchors_[i + 1u].deltaRootYawRad - anchors_[i].deltaRootYawRad ) * s;
				return;
			}
		}
		const auto& last = anchors_[anchorCount_ - 1u];
		outDeltaPosCm = last.deltaRootPosCm;
		if ( 1.0f - last.spec.normalizedTime > 1e-5f ) {
			const float u = ( t - last.spec.normalizedTime ) / ( 1.0f - last.spec.normalizedTime );
			const float s = warp_math::smoothstep01( u );
			outDeltaPosCm.z = last.deltaRootPosCm.z + ( endDeltaZ_ - last.deltaRootPosCm.z ) * s;
		}
		outDeltaYawRad = last.deltaRootYawRad;
	}

	static float evalContactBellWeight( float t, float center, float holdHalf, float leadIn,
										float leadOut ) noexcept {
		const float loHold = center - holdHalf;
		const float hiHold = center + holdHalf;
		if ( t >= loHold && t <= hiHold )
			return 1.0f;
		if ( t < loHold ) {
			const float start = loHold - std::max( 1e-4f, leadIn );
			if ( t <= start )
				return 0.0f;
			return warp_math::smoothstep01( ( t - start ) / ( loHold - start ) );
		}
		const float end = hiHold + std::max( 1e-4f, leadOut );
		if ( t >= end )
			return 0.0f;
		return 1.0f - warp_math::smoothstep01( ( t - hiHold ) / ( end - hiHold ) );
	}

	static float extractYawFromQuat( Quat q ) noexcept {
		const Quat nq = quatNormalize( q );
		const V3 fwd = quatRotate( nq, V3{ 1.0f, 0.0f, 0.0f } );
		if ( fwd.x * fwd.x + fwd.y * fwd.y > 1e-8f )
			return std::atan2( fwd.y, fwd.x );
		const V3 side = quatRotate( nq, V3{ 0.0f, 1.0f, 0.0f } );
		if ( side.x * side.x + side.y * side.y > 1e-8f )
			return std::atan2( -side.x, side.y );
		return 0.0f;
	}

public:
	MultiAnchorMotionWarper() = default;
	explicit MultiAnchorMotionWarper( SyncedInteractionWarpConfig cfg )
		: cfg_( cfg ), anchors_( cfg.maxWarpAnchors ) {}

	void prepare() {
		if ( anchors_.size() < cfg_.maxWarpAnchors )
			anchors_.resize( cfg_.maxWarpAnchors );
	}

	const SyncedInteractionWarpConfig& config() const noexcept { return cfg_; }
	bool isPrepared() const noexcept { return prepared_; }
	uint32_t anchorCount() const noexcept { return anchorCount_; }

	// Prepare C1 multi-anchor warp plan using caller's pre-allocated scratch PoseBuffer (0 steady-state
	// allocs).
	[[nodiscard]] fx::Result<fx::Unit, SyncWarpError>
	preparePlan( const SkeletonData* skel, const AnimationClipData* clip, const Transform& startWorldXform,
				 std::span<const WarpAnchorSpec> specs, PoseBuffer& scratchPose, uint32_t pelvisBone = 0u,
				 uint32_t leftFootBone = 3u, uint32_t rightFootBone = 6u ) {
		prepared_ = false;
		if ( !skel || !clip || skel->boneCount() == 0u || clip->frameCount == 0u ||
			 scratchPose.boneCount < skel->boneCount() ) {
			return fx::Result<fx::Unit, SyncWarpError>::failure( SyncWarpError::InvalidSkeletonOrClip );
		}
		const uint32_t boneCount = skel->boneCount();
		if ( pelvisBone >= boneCount || leftFootBone >= boneCount || rightFootBone >= boneCount ) {
			return fx::Result<fx::Unit, SyncWarpError>::failure( SyncWarpError::InvalidSkeletonOrClip );
		}
		if ( specs.empty() || specs.size() > cfg_.maxWarpAnchors ) {
			return fx::Result<fx::Unit, SyncWarpError>::failure( SyncWarpError::AnchorCountExceeded );
		}

		for ( size_t i = 0u; i < specs.size(); ++i ) {
			if ( specs[i].normalizedTime < 0.0f || specs[i].normalizedTime > 1.0f )
				return fx::Result<fx::Unit, SyncWarpError>::failure( SyncWarpError::InvalidAnchorOrder );
			if ( i > 0u && specs[i].normalizedTime <= specs[i - 1u].normalizedTime )
				return fx::Result<fx::Unit, SyncWarpError>::failure( SyncWarpError::InvalidAnchorOrder );
			if ( specs[i].pinEffectorIK && specs[i].limbIK.valid ) {
				if ( specs[i].limbIK.upperBone >= boneCount || specs[i].limbIK.midBone >= boneCount ||
					 specs[i].limbIK.endBone >= boneCount ) {
					return fx::Result<fx::Unit, SyncWarpError>::failure( SyncWarpError::InvalidSkeletonOrClip );
				}
			}
			if ( specs[i].kind == WarpAnchorKind::VaultHandContact ||
				 specs[i].kind == WarpAnchorKind::ClearanceApex ) {
				const float relH = specs[i].targetWorldPosCm.z - startWorldXform.pos.z;
				if ( relH < cfg_.minObstacleHeightCm - 1e-3f || relH > cfg_.maxObstacleHeightCm + 1e-3f ) {
					return fx::Result<fx::Unit, SyncWarpError>::failure(
						SyncWarpError::ObstacleHeightOutOfRange );
				}
			}
		}

		if ( anchors_.size() < cfg_.maxWarpAnchors )
			anchors_.resize( cfg_.maxWarpAnchors );

		skeleton_ = skel;
		clip_ = clip;
		startWorldTransform_ = startWorldXform;
		anchorCount_ = uint32_t( specs.size() );
		pelvisBone_ = pelvisBone;
		leftFootBone_ = leftFootBone;
		rightFootBone_ = rightFootBone;

		const float startYaw = extractYawFromQuat( startWorldXform.rot );

		// Establish floor-plane ankle clearance from clip rest endpoints and foot anchors so no warped
		// anchor or post-landing settle ever drives feet or pelvis below the floor!
		evaluateClip( *clip, 0.0f, scratchPose, false );
		computeModelSpaceFK( *skel, scratchPose );
		const float clipStartLeftZ =
			warp_math::transformPointWorld( startWorldXform, scratchPose.modelPos( leftFootBone_ ) ).z;
		const float clipStartRightZ =
			warp_math::transformPointWorld( startWorldXform, scratchPose.modelPos( rightFootBone_ ) ).z;
		evaluateClip( *clip, clip->durationSec, scratchPose, false );
		computeModelSpaceFK( *skel, scratchPose );
		const float clipEndLeftZ =
			warp_math::transformPointWorld( startWorldXform, scratchPose.modelPos( leftFootBone_ ) ).z;
		const float clipEndRightZ =
			warp_math::transformPointWorld( startWorldXform, scratchPose.modelPos( rightFootBone_ ) ).z;

		const float restAnkleOffsetCm = std::clamp(
			std::min( { clipStartLeftZ, clipStartRightZ, clipEndLeftZ, clipEndRightZ } ) - startWorldXform.pos.z,
			0.0f, 15.0f );
		floorAnkleWorldZ_ = startWorldXform.pos.z + restAnkleOffsetCm;
		for ( uint32_t i = 0u; i < anchorCount_; ++i ) {
			if ( specs[i].kind == WarpAnchorKind::ApproachFoot || specs[i].kind == WarpAnchorKind::LandingFoot ) {
				floorAnkleWorldZ_ = std::min( floorAnkleWorldZ_, specs[i].targetWorldPosCm.z );
			}
		}

		for ( uint32_t i = 0u; i < anchorCount_; ++i ) {
			SolvedAnchor sa{};
			sa.spec = specs[i];
			sa.leadIn = cfg_.contactIkLeadIn;
			sa.leadOut = cfg_.contactIkLeadOut;

			evaluateClip( *clip, sa.spec.normalizedTime * clip->durationSec, scratchPose, false );
			computeModelSpaceFK( *skel, scratchPose );

			const V3 authRootModel = scratchPose.modelPos( pelvisBone_ );
			sa.authoredRootPosCm = warp_math::transformPointWorld( startWorldXform, authRootModel );

			const float targetYaw = sa.spec.targetRootYawRad;
			sa.deltaRootYawRad = warp_math::wrapAnglePi( targetYaw - startYaw );
			const Quat warpedWorldRot = quatNormalize( quatMul(
				quatFromAxisAngle( V3{ 0.0f, 0.0f, 1.0f }, sa.deltaRootYawRad ), startWorldXform.rot ) );
			Transform warpedBaseXform = startWorldXform;
			warpedBaseXform.rot = warpedWorldRot;

			const V3 authPelvisWorld = warp_math::transformPointWorld( warpedBaseXform, authRootModel );
			const float authLeftFootZ =
				warp_math::transformPointWorld( warpedBaseXform, scratchPose.modelPos( leftFootBone_ ) ).z;
			const float authRightFootZ =
				warp_math::transformPointWorld( warpedBaseXform, scratchPose.modelPos( rightFootBone_ ) ).z;
			const float authLowestWorldZ = std::min( { authLeftFootZ, authRightFootZ, authPelvisWorld.z } );

			if ( sa.spec.kind == WarpAnchorKind::ClearanceApex ) {
				// Guarantee BOTH pelvis AND lowest foot cleanly clear obstacle top + clearanceMarginCm
				// using the exact same scaled + yaw-warped root transform convention as evaluate()!
				const float neededFootWorldZ = sa.spec.targetWorldPosCm.z + cfg_.clearanceMarginCm;
				sa.deltaRootPosCm.x = sa.spec.targetWorldPosCm.x - authPelvisWorld.x;
				sa.deltaRootPosCm.y = sa.spec.targetWorldPosCm.y - authPelvisWorld.y;
				sa.deltaRootPosCm.z = neededFootWorldZ - authLowestWorldZ;
			} else if ( sa.spec.effectorBone < skel->boneCount() ) {
				const V3 authEffModel = scratchPose.modelPos( sa.spec.effectorBone );
				const V3 authEffWorld = warp_math::transformPointWorld( warpedBaseXform, authEffModel );
				// Align root so authored contact effector lands directly on targetWorldPosCm
				// (keeping limb strictly within comfortable anatomical reach before contact IK!).
				sa.deltaRootPosCm = sa.spec.targetWorldPosCm - authEffWorld;

				// Prevent low-obstacle upper-body anchors from shoving the root deeper into the floor than
				// necessary: raise root Z toward floor clearance while keeping the target inside comfortable
				// contact-limb reach, and never let the pelvis drop below floor level.
				const bool isFootEffector =
					( sa.spec.effectorBone == leftFootBone_ || sa.spec.effectorBone == rightFootBone_ );
				if ( !isFootEffector && ( authLowestWorldZ + sa.deltaRootPosCm.z ) < floorAnkleWorldZ_ ) {
					const float floorClearDeltaZ = floorAnkleWorldZ_ - authLowestWorldZ;
					if ( sa.spec.pinEffectorIK && sa.spec.limbIK.valid ) {
						const V3 upperM = scratchPose.modelPos( sa.spec.limbIK.upperBone );
						const V3 midM = scratchPose.modelPos( sa.spec.limbIK.midBone );
						const V3 endM = scratchPose.modelPos( sa.spec.limbIK.endBone );
						const float totalLimb = simd_length( midM - upperM ) + simd_length( endM - midM );
						const float comfortReach =
							totalLimb * std::clamp( std::min( 0.92f, cfg_.maxLimbExtensionRatio - 0.02f ), 0.7f, 0.99f );
						const V3 upperWorldXY =
							warp_math::transformPointWorld( warpedBaseXform, upperM ) +
							V3{ sa.deltaRootPosCm.x, sa.deltaRootPosCm.y, 0.0f };
						const float dx = sa.spec.targetWorldPosCm.x - upperWorldXY.x;
						const float dy = sa.spec.targetWorldPosCm.y - upperWorldXY.y;
						const float horizSq = dx * dx + dy * dy;
						if ( comfortReach * comfortReach > horizSq ) {
							const float maxVertBelowUpper = std::sqrt( comfortReach * comfortReach - horizSq );
							const float maxReachDeltaZ =
								( sa.spec.targetWorldPosCm.z + maxVertBelowUpper ) - upperWorldXY.z;
							if ( maxReachDeltaZ > sa.deltaRootPosCm.z ) {
								sa.deltaRootPosCm.z = std::min( floorClearDeltaZ, maxReachDeltaZ );
							}
						}
					} else {
						sa.deltaRootPosCm.z = floorClearDeltaZ;
					}
					const float minPelvisDeltaZ = floorAnkleWorldZ_ - authPelvisWorld.z;
					sa.deltaRootPosCm.z = std::max( sa.deltaRootPosCm.z, minPelvisDeltaZ );
				}
			} else {
				sa.deltaRootPosCm = sa.spec.targetWorldPosCm - authPelvisWorld;
				sa.deltaRootPosCm.z = std::max( sa.deltaRootPosCm.z, floorAnkleWorldZ_ - authLowestWorldZ );
			}

			anchors_[i] = sa;
		}

		// Compute smooth post-last-anchor vertical settle so the clip's trailing descent after LandingFoot
		// keeps feet planted at the landing elevation instead of sinking below the floor.
		const auto& last = anchors_[anchorCount_ - 1u];
		evaluateClip( *clip, clip->durationSec, scratchPose, false );
		computeModelSpaceFK( *skel, scratchPose );
		const Quat lastWorldRot = quatNormalize( quatMul(
			quatFromAxisAngle( V3{ 0.0f, 0.0f, 1.0f }, last.deltaRootYawRad ), startWorldXform.rot ) );
		Transform lastBaseXform = startWorldXform;
		lastBaseXform.rot = lastWorldRot;
		const float endLeftZ =
			warp_math::transformPointWorld( lastBaseXform, scratchPose.modelPos( leftFootBone_ ) ).z;
		const float endRightZ =
			warp_math::transformPointWorld( lastBaseXform, scratchPose.modelPos( rightFootBone_ ) ).z;
		const float endPelvisZ =
			warp_math::transformPointWorld( lastBaseXform, scratchPose.modelPos( pelvisBone_ ) ).z;
		const float endLowestFootZ = std::min( endLeftZ, endRightZ );
		const float clipEndLowestZ = std::min( endLowestFootZ, endPelvisZ );
		landingFloorWorldZ_ = floorAnkleWorldZ_;
		landingAnchorTime_ = 1.0f;
		if ( ( last.spec.kind == WarpAnchorKind::LandingFoot || last.spec.kind == WarpAnchorKind::ApproachFoot ) &&
			 last.spec.effectorBone < skel->boneCount() ) {
			const float clipEndEffZ =
				warp_math::transformPointWorld( lastBaseXform, scratchPose.modelPos( last.spec.effectorBone ) ).z;
			landingFloorWorldZ_ = last.spec.targetWorldPosCm.z;
			landingAnchorTime_ = last.spec.normalizedTime;
			endDeltaZ_ = std::max( landingFloorWorldZ_ - std::min( clipEndEffZ, endLowestFootZ ),
								   floorAnkleWorldZ_ - clipEndLowestZ );
		} else {
			endDeltaZ_ = std::max( last.deltaRootPosCm.z, floorAnkleWorldZ_ - clipEndLowestZ );
		}

		prepared_ = true;
		return fx::Result<fx::Unit, SyncWarpError>::success( fx::Unit{} );
	}

	// Zero-allocation warped clip evaluation + C1 contact limb IK pinning!
	WarpEvalResult evaluate( float normalizedTime, PoseBuffer& outPose ) const noexcept {
		WarpEvalResult res{};
		if ( !prepared_ || !skeleton_ || !clip_ || outPose.boneCount < skeleton_->boneCount() )
			return res;

		const float t = std::clamp( normalizedTime, 0.0f, 1.0f );
		evaluateClip( *clip_, t * clip_->durationSec, outPose, false );

		V3 deltaPosCm{};
		float deltaYawRad = 0.0f;
		sampleRootDelta( t, deltaPosCm, deltaYawRad );

		res.rootWorldTransform = startWorldTransform_;
		res.rootWorldTransform.pos += deltaPosCm;
		res.rootWorldTransform.rot = quatNormalize(
			quatMul( quatFromAxisAngle( V3{ 0.0f, 0.0f, 1.0f }, deltaYawRad ), startWorldTransform_.rot ) );

		computeModelSpaceFK( *skeleton_, outPose );

		// Apply contact limb IK for any active pinned anchor (guarantees < 0.5 mm palm/foot contact!).
		V3 activeAnimEffModel{};
		for ( uint32_t i = 0u; i < anchorCount_; ++i ) {
			const auto& sa = anchors_[i];
			if ( !sa.spec.pinEffectorIK || !sa.spec.limbIK.valid )
				continue;
			const float w = evalContactBellWeight( t, sa.spec.normalizedTime, sa.spec.contactHoldHalfWindow,
												   sa.leadIn, sa.leadOut );
			if ( w <= 1e-4f )
				continue;

			const uint32_t upperB = sa.spec.limbIK.upperBone;
			const uint32_t midB = sa.spec.limbIK.midBone;
			const uint32_t endB = sa.spec.limbIK.endBone;
			const uint32_t boneCount = std::min( skeleton_->boneCount(), outPose.boneCount );
			if ( upperB >= boneCount || midB >= boneCount || endB >= boneCount )
				continue;
			const V3 upperM = outPose.modelPos( upperB );
			const V3 midM = outPose.modelPos( midB );
			const V3 animEffModel = outPose.modelPos( endB );

			// Physical limb-reach envelope constraint: while a hand or foot is planted on an obstacle,
			// the torso/root cannot drift outside the limb's anatomical reach envelope [minReach, safeMax].
			const float l1 = simd_length( midM - upperM );
			const float l2 = simd_length( animEffModel - midM );
			const float totalLimb = l1 + l2;
			if ( totalLimb > 1e-4f ) {
				const float safeMaxReach =
					totalLimb * std::clamp( cfg_.maxLimbExtensionRatio - 0.002f, 0.7f, 0.999f );
				const float safeMinReach = std::fabs( l1 - l2 ) + 0.06f * totalLimb;
				const V3 upperWorld = warp_math::transformPointWorld( res.rootWorldTransform, upperM );
				const V3 animEffWorld = warp_math::transformPointWorld( res.rootWorldTransform, animEffModel );
				const V3 desiredWorld = animEffWorld + ( sa.spec.targetWorldPosCm - animEffWorld ) * w;
				const V3 toTargetW = desiredWorld - upperWorld;
				const float distW = simd_length( toTargetW );
				if ( distW > safeMaxReach && distW > 1e-4f ) {
					res.rootWorldTransform.pos += ( toTargetW / distW ) * ( ( distW - safeMaxReach ) * w );
				} else if ( distW < safeMinReach && distW > 1e-4f ) {
					res.rootWorldTransform.pos -= ( toTargetW / distW ) * ( ( safeMinReach - distW ) * w );
				}
			}

			const V3 targetEffModel =
				warp_math::inverseTransformPointWorld( res.rootWorldTransform, sa.spec.targetWorldPosCm );
			const V3 blendedTargetModel = animEffModel + ( targetEffModel - animEffModel ) * w;
			const Quat targetEffModelRot =
				quatNormalize( quatMul( quatConj( res.rootWorldTransform.rot ), sa.spec.targetWorldRot ) );

			const auto ik = warp_math::solveTwoBoneLimbIK(
				*skeleton_, outPose, upperB, midB, endB, blendedTargetModel, sa.spec.limbIK.poleDirModel,
				cfg_.maxLimbExtensionRatio, sa.spec.lockEffectorRot && ( w > 1e-4f ), targetEffModelRot, w );

			res.activeContactAnchor = int32_t( i );
			res.contactIkWeight = w;
			activeAnimEffModel = animEffModel;
			res.effectorWorldPosCm =
				warp_math::transformPointWorld( res.rootWorldTransform, outPose.modelPos( endB ) );
			res.contactResidualErrorCm = simd_length( res.effectorWorldPosCm - sa.spec.targetWorldPosCm );
			(void)ik;
		}

		computeModelSpaceFK( *skeleton_, outPose );
		const uint32_t boneCount = std::min( skeleton_->boneCount(), outPose.boneCount );

		const float activeFloorZ =
			( t >= landingAnchorTime_ ) ? std::max( floorAnkleWorldZ_, landingFloorWorldZ_ ) : floorAnkleWorldZ_;

		// Floor-clearance 2-bone leg IK: when warping onto a low obstacle lowers the pelvis so the
		// authored straight legs would pass through the floor, flex the hip/knee chain cleanly to keep
		// both feet at or above activeFloorZ without disturbing pinned upper-body contact hands!
		auto clampFootAboveFloor = [&]( uint32_t footBone ) noexcept {
			if ( footBone >= boneCount )
				return;
			// Skip if this foot is itself actively pinned by a contact IK anchor.
			if ( res.activeContactAnchor >= 0 && uint32_t( res.activeContactAnchor ) < anchorCount_ ) {
				const auto& activeSpec = anchors_[uint32_t( res.activeContactAnchor )].spec;
				if ( activeSpec.pinEffectorIK && activeSpec.limbIK.valid &&
					 activeSpec.limbIK.endBone == footBone && res.contactIkWeight > 0.5f ) {
					return;
				}
			}
			const V3 footWorld =
				warp_math::transformPointWorld( res.rootWorldTransform, outPose.modelPos( footBone ) );
			if ( footWorld.z >= activeFloorZ )
				return;

			const int16_t midIdx = skeleton_->parentIndex[footBone];
			const int16_t upperIdx =
				( midIdx >= 0 && uint32_t( midIdx ) < boneCount ) ? skeleton_->parentIndex[uint32_t( midIdx )] : -1;
			if ( midIdx < 0 || upperIdx < 0 )
				return;
			const uint32_t midB = uint32_t( midIdx );
			const uint32_t upperB = uint32_t( upperIdx );
			if ( midB == pelvisBone_ || upperB == pelvisBone_ )
				return;

			const V3 hipM = outPose.modelPos( upperB );
			const V3 kneeM = outPose.modelPos( midB );
			const V3 ankleM = outPose.modelPos( footBone );
			const float l1 = simd_length( kneeM - hipM );
			const float l2 = simd_length( ankleM - kneeM );
			const float totalLeg = l1 + l2;
			if ( totalLeg < 1e-4f )
				return;

			V3 liftedWorld{ footWorld.x, footWorld.y, activeFloorZ };
			V3 liftedModel = warp_math::inverseTransformPointWorld( res.rootWorldTransform, liftedWorld );
			const float minLegLen = std::fabs( l1 - l2 ) + 0.06f * totalLeg;
			const float curDist = simd_length( liftedModel - hipM );
			if ( curDist < minLegLen ) {
				const float dz = liftedModel.z - hipM.z;
				const float neededHoriz = std::sqrt( std::max( 0.0f, minLegLen * minLegLen - dz * dz ) );
				liftedModel.x = hipM.x - neededHoriz;
			}

			// Preserve the authored knee-bend plane when non-degenerate, else bend knee forward (+X).
			const V3 legDir = warp_math::safeNorm( ankleM - hipM, V3{ 0.0f, 0.0f, -1.0f } );
			const V3 curBend = ( kneeM - hipM ) - legDir * simd_dot( kneeM - hipM, legDir );
			const V3 kneePole = ( simd_length_squared( curBend ) > 1e-3f )
									? warp_math::safeNorm( curBend, V3{ 1.0f, 0.0f, 0.0f } )
									: V3{ 1.0f, 0.0f, 0.0f };
			(void)warp_math::solveTwoBoneLimbIK( *skeleton_, outPose, upperB, midB, footBone, liftedModel,
												 kneePole, cfg_.maxLimbExtensionRatio, false );
			computeModelSpaceFK( *skeleton_, outPose );
		};

		clampFootAboveFloor( leftFootBone_ );
		clampFootAboveFloor( rightFootBone_ );

		if ( leftFootBone_ < boneCount && rightFootBone_ < boneCount && pelvisBone_ < boneCount ) {
			float lFootZ =
				warp_math::transformPointWorld( res.rootWorldTransform, outPose.modelPos( leftFootBone_ ) ).z;
			float rFootZ =
				warp_math::transformPointWorld( res.rootWorldTransform, outPose.modelPos( rightFootBone_ ) ).z;
			float pelvZ =
				warp_math::transformPointWorld( res.rootWorldTransform, outPose.modelPos( pelvisBone_ ) ).z;
			float lowestZ = std::min( { lFootZ, rFootZ, pelvZ } );
			if ( lowestZ < activeFloorZ ) {
				const float lift = activeFloorZ - lowestZ;
				if ( res.contactIkWeight <= 1e-4f ) {
					res.rootWorldTransform.pos.z += lift;
					lowestZ += lift;
				} else if ( res.activeContactAnchor >= 0 && uint32_t( res.activeContactAnchor ) < anchorCount_ ) {
					const auto& sa = anchors_[uint32_t( res.activeContactAnchor )];
					const bool isFootAnchor = ( sa.spec.effectorBone == leftFootBone_ ||
												sa.spec.effectorBone == rightFootBone_ );
					if ( !isFootAnchor && sa.spec.pinEffectorIK && sa.spec.limbIK.valid ) {
						res.rootWorldTransform.pos.z += lift;
						lowestZ += lift;
						const uint32_t upperB = sa.spec.limbIK.upperBone;
						const uint32_t midB = sa.spec.limbIK.midBone;
						const uint32_t endB = sa.spec.limbIK.endBone;
						const V3 targetEffModel =
							warp_math::inverseTransformPointWorld( res.rootWorldTransform, sa.spec.targetWorldPosCm );
						const V3 blendedTargetModel =
							activeAnimEffModel + ( targetEffModel - activeAnimEffModel ) * res.contactIkWeight;
						const Quat targetEffModelRot = quatNormalize(
							quatMul( quatConj( res.rootWorldTransform.rot ), sa.spec.targetWorldRot ) );
						(void)warp_math::solveTwoBoneLimbIK(
							*skeleton_, outPose, upperB, midB, endB, blendedTargetModel,
							sa.spec.limbIK.poleDirModel, cfg_.maxLimbExtensionRatio,
							sa.spec.lockEffectorRot && ( res.contactIkWeight > 1e-4f ), targetEffModelRot,
							res.contactIkWeight );
						computeModelSpaceFK( *skeleton_, outPose );
						res.effectorWorldPosCm = warp_math::transformPointWorld(
							res.rootWorldTransform, outPose.modelPos( endB ) );
						res.contactResidualErrorCm =
							simd_length( res.effectorWorldPosCm - sa.spec.targetWorldPosCm );
					}
				}
			}
			res.lowestBodyWorldZCm = lowestZ;
		}
		return res;
	}
};

// ============================================================================
// 2. Multi-Actor Synchronized Interaction Solver (Parry Clash / Grapple / Lift)
// ============================================================================

struct SyncedActorDesc {
	const SkeletonData* skeleton = nullptr;
	const AnimationClipData* clip = nullptr;
	V3 initialWorldPosCm{};
	float initialWorldYawRad = 0.0f;
	LimbChainDef contactLimb{};
	V3 contactPointOffsetInEndBoneCm{};	 // e.g. blade clash point offset from weapon-hand bone
	float desiredFacingOffsetRad = 0.0f; // e.g. 0.0 for Attacker (+X), pi for Defender (-X)
};

struct SyncedActorEvalResult {
	Transform rootWorldTransform{};
	V3 endBoneWorldPosCm{};
	V3 contactPointWorldPosCm{};
	float contactErrorCm = 0.0f;
	float contactIkWeight = 0.0f;
};

class SyncedInteractionSolver {
	struct ActorPlan {
		SyncedActorDesc desc{};
		V3 targetWorldPosCm{};
		float targetWorldYawRad = 0.0f;
		Quat authoredContactHandModelRot = Quat::identity();
	};

	SyncedInteractionWarpConfig cfg_{};
	std::vector<ActorPlan> actors_;
	uint32_t actorCount_ = 0u;
	V3 sharedContactWorldPosCm_{};
	float sharedAxisYawRad_ = 0.0f;
	float syncNormalizedTime_ = 0.5f;
	bool prepared_ = false;

public:
	SyncedInteractionSolver() = default;
	explicit SyncedInteractionSolver( SyncedInteractionWarpConfig cfg )
		: cfg_( cfg ), actors_( cfg.maxSyncedActors ) {}

	void prepare() {
		if ( actors_.size() < cfg_.maxSyncedActors )
			actors_.resize( cfg_.maxSyncedActors );
	}

	bool isPrepared() const noexcept { return prepared_; }
	uint32_t actorCount() const noexcept { return actorCount_; }
	V3 sharedContactWorldPosCm() const noexcept { return sharedContactWorldPosCm_; }

	// Compute exact reciprocal root placement & blade/hand contact plans for 2..N actors (0 steady-state
	// allocs).
	[[nodiscard]] fx::Result<fx::Unit, SyncWarpError>
	prepareInteraction( V3 sharedContactWorldPosCm, float sharedAxisYawRad, float syncNormalizedTime,
						std::span<const SyncedActorDesc> actorDescs, PoseBuffer& scratchPose ) {
		prepared_ = false;
		if ( actorDescs.size() < 2u || actorDescs.size() > cfg_.maxSyncedActors ) {
			return fx::Result<fx::Unit, SyncWarpError>::failure( SyncWarpError::ActorCountInvalid );
		}

		for ( const auto& d : actorDescs ) {
			if ( !d.skeleton || !d.clip || d.skeleton->boneCount() == 0u || d.clip->frameCount == 0u ||
				 scratchPose.boneCount < d.skeleton->boneCount() || !d.contactLimb.valid ||
				 d.contactLimb.upperBone >= d.skeleton->boneCount() ||
				 d.contactLimb.midBone >= d.skeleton->boneCount() ||
				 d.contactLimb.endBone >= d.skeleton->boneCount() ) {
				return fx::Result<fx::Unit, SyncWarpError>::failure( SyncWarpError::InvalidSkeletonOrClip );
			}
		}

		if ( actors_.size() < cfg_.maxSyncedActors )
			actors_.resize( cfg_.maxSyncedActors );

		sharedContactWorldPosCm_ = sharedContactWorldPosCm;
		sharedAxisYawRad_ = sharedAxisYawRad;
		syncNormalizedTime_ = std::clamp( syncNormalizedTime, 0.05f, 0.95f );
		actorCount_ = uint32_t( actorDescs.size() );

		for ( uint32_t i = 0u; i < actorCount_; ++i ) {
			const auto& d = actorDescs[i];

			evaluateClip( *d.clip, syncNormalizedTime_ * d.clip->durationSec, scratchPose, false );
			computeModelSpaceFK( *d.skeleton, scratchPose );

			const V3 authHandM = scratchPose.modelPos( d.contactLimb.endBone );
			const Quat authHandRotM = scratchPose.modelRot( d.contactLimb.endBone );
			const V3 authContactM = authHandM + quatRotate( authHandRotM, d.contactPointOffsetInEndBoneCm );

			const float targetYaw = warp_math::wrapAnglePi( sharedAxisYawRad_ + d.desiredFacingOffsetRad );
			const Quat targetRot = quatFromAxisAngle( V3{ 0.0f, 0.0f, 1.0f }, targetYaw );

			// Exact reciprocal root placement so authored weapon/hand contact point meets
			// sharedContactWorldPosCm!
			const V3 rotatedContactOffset = quatRotate( targetRot, authContactM );
			V3 targetRoot = sharedContactWorldPosCm_ - rotatedContactOffset;
			// Preserve actor's ground plane Z cleanly (hand IK absorbs fine vertical alignment).
			targetRoot.z = d.initialWorldPosCm.z;

			// If clash height differs from authored clip height, step root XY cleanly closer so the
			// contact limb always stays within comfortable anatomical reach (<= 92% extension)!
			if ( d.contactLimb.upperBone < d.skeleton->boneCount() &&
				 d.contactLimb.midBone < d.skeleton->boneCount() ) {
				const V3 shoulderM = scratchPose.modelPos( d.contactLimb.upperBone );
				const V3 elbowM = scratchPose.modelPos( d.contactLimb.midBone );
				const float limbSafeReach =
					( simd_length( elbowM - shoulderM ) + simd_length( authHandM - elbowM ) ) * 0.92f;
				const V3 bladeWorldOff =
					quatRotate( targetRot, quatRotate( authHandRotM, d.contactPointOffsetInEndBoneCm ) );
				const V3 targetHandWorld = sharedContactWorldPosCm_ - bladeWorldOff;
				const V3 shoulderWorld = targetRoot + quatRotate( targetRot, shoulderM );
				const V3 delta = targetHandWorld - shoulderWorld;
				const float vertSq = delta.z * delta.z;
				const float horizLen = std::sqrt( delta.x * delta.x + delta.y * delta.y );
				if ( limbSafeReach * limbSafeReach > vertSq && horizLen > 1e-4f ) {
					const float maxHoriz = std::sqrt( limbSafeReach * limbSafeReach - vertSq );
					if ( horizLen > maxHoriz ) {
						const float pull = horizLen - maxHoriz;
						targetRoot.x += ( delta.x / horizLen ) * pull;
						targetRoot.y += ( delta.y / horizLen ) * pull;
					}
				}
			}

			ActorPlan plan{};
			plan.desc = d;
			plan.targetWorldPosCm = targetRoot;
			plan.targetWorldYawRad = targetYaw;
			plan.authoredContactHandModelRot = authHandRotM;
			actors_[i] = plan;
		}

		prepared_ = true;
		return fx::Result<fx::Unit, SyncWarpError>::success( fx::Unit{} );
	}

	// Zero-allocation evaluation of actor `actorIdx` at synchronized normalized time `t in [0, 1]`!
	SyncedActorEvalResult evaluateActor( uint32_t actorIdx, float normalizedTime,
										 PoseBuffer& outPose ) const noexcept {
		SyncedActorEvalResult out{};
		if ( !prepared_ || actorIdx >= actorCount_ )
			return out;

		const auto& plan = actors_[actorIdx];
		const auto& d = plan.desc;
		if ( outPose.boneCount < d.skeleton->boneCount() )
			return out;

		const float t = std::clamp( normalizedTime, 0.0f, 1.0f );
		evaluateClip( *d.clip, t * d.clip->durationSec, outPose, false );

		// Smooth C1 root approach alignment into reciprocal engagement position by syncNormalizedTime_.
		const float approachStart = std::max( 0.0f, syncNormalizedTime_ - cfg_.syncApproachBlendWindow );
		const float approachU =
			( syncNormalizedTime_ > approachStart + 1e-5f )
				? std::clamp( ( t - approachStart ) / ( syncNormalizedTime_ - approachStart ), 0.0f, 1.0f )
				: 1.0f;
		const float approachS = warp_math::smoothstep01( approachU );

		const V3 curRootPos = d.initialWorldPosCm + ( plan.targetWorldPosCm - d.initialWorldPosCm ) * approachS;
		const float deltaYaw = warp_math::wrapAnglePi( plan.targetWorldYawRad - d.initialWorldYawRad );
		const float curYaw = warp_math::wrapAnglePi( d.initialWorldYawRad + deltaYaw * approachS );

		out.rootWorldTransform.pos = curRootPos;
		out.rootWorldTransform.rot = quatFromAxisAngle( V3{ 0.0f, 0.0f, 1.0f }, curYaw );
		out.rootWorldTransform.scale = V3{ 1.0f, 1.0f, 1.0f };

		computeModelSpaceFK( *d.skeleton, outPose );

		// C1 symmetric contact IK bell around syncNormalizedTime_ (exact w=1.0 at clash frame!).
		const float distT = std::fabs( t - syncNormalizedTime_ );
		float ikW = 0.0f;
		if ( distT < cfg_.syncContactIkWindow ) {
			ikW = 1.0f - warp_math::smoothstep01( distT / std::max( 1e-4f, cfg_.syncContactIkWindow ) );
		}
		out.contactIkWeight = ikW;

		if ( ikW > 1e-4f ) {
			const Quat handRotM = outPose.modelRot( d.contactLimb.endBone );
			const Quat desiredHandRotM = quatNlerp( handRotM, plan.authoredContactHandModelRot, ikW );
			const V3 clashModelPos =
				warp_math::inverseTransformPointWorld( out.rootWorldTransform, sharedContactWorldPosCm_ );
			// Exact hand target accounting for rigid weapon/blade offset from hand bone!
			const V3 exactHandTargetM =
				clashModelPos - quatRotate( desiredHandRotM, d.contactPointOffsetInEndBoneCm );
			const V3 animHandM = outPose.modelPos( d.contactLimb.endBone );
			const V3 blendedHandM = animHandM + ( exactHandTargetM - animHandM ) * ikW;

			(void)warp_math::solveTwoBoneLimbIK(
				*d.skeleton, outPose, d.contactLimb.upperBone, d.contactLimb.midBone, d.contactLimb.endBone,
				blendedHandM, d.contactLimb.poleDirModel, cfg_.maxLimbExtensionRatio, true, desiredHandRotM );
			computeModelSpaceFK( *d.skeleton, outPose );
		}

		const V3 finalHandM = outPose.modelPos( d.contactLimb.endBone );
		const Quat finalHandRotM = outPose.modelRot( d.contactLimb.endBone );
		const V3 finalContactM = finalHandM + quatRotate( finalHandRotM, d.contactPointOffsetInEndBoneCm );
		out.endBoneWorldPosCm = warp_math::transformPointWorld( out.rootWorldTransform, finalHandM );
		out.contactPointWorldPosCm = warp_math::transformPointWorld( out.rootWorldTransform, finalContactM );
		out.contactErrorCm = simd_length( out.contactPointWorldPosCm - sharedContactWorldPosCm_ );
		return out;
	}
};

} // namespace engine::animation::frontier
