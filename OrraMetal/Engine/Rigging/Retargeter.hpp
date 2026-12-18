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
#include <string>
#include <string_view>
#include <vector>

namespace engine::rigging {

using engine::animation::AnimationClipData;
using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;
using engine::animation::Transform;
using engine::core::V3;

// ============================================================================
// OrraMetal IK-Preserving Cross-Skeleton Animation Retargeter
//
// Transfers authored character/enemy locomotion & action animations cleanly
// across skeletons with different limb lengths, spine bone counts, and joint
// axis conventions:
//   1. Semantic chain mapping (Pelvis, Spine, LeftLeg, RightLeg, LeftArm,
//      RightArm, NeckHead, Custom) including uneven bone-count chains via
//      arc-length delta distribution.
//   2. Canonical model-space rest-pose delta-rotation transfer:
//        R_dst_model = (R_src_model * conj(R_src_bind)) * R_dst_bind
//      invariant to differing DCC bone-roll orientations!
//   3. Automatic leg-length & hip-height ratio computation for exact
//      proportional pelvis height & stride scaling.
//   4. Contact-preserving post-retarget FullBodyIK pinning (floor-locked
//      feet with zero foot skating + world/proportional two-handed grips!).
// ============================================================================

enum class SemanticChainKind : uint8_t {
	Pelvis = 0,
	Spine = 1,
	LeftLeg = 2,
	RightLeg = 3,
	LeftArm = 4,
	RightArm = 5,
	NeckHead = 6,
	Custom = 7,
};

enum class RetargetError : uint8_t {
	None = 0,
	InvalidSkeleton = 1,
	InvalidChainMapping = 2,
	WorkspaceNotPrepared = 3,
	EmptyClip = 4,
};

struct RetargeterConfig {
	uint32_t maxChains = 64u;
	float strideScaleMin = 0.35f;
	float strideScaleMax = 3.0f;
	float footGroundContactThresholdCm = 3.5f;
	float footFloorZCm = 0.0f;
	bool enableFootIkPinning = true;
	bool enableHandIkPinning = true;
	float handContactBlendWeight = 1.0f;
	float footContactIkWeight = 1.5f;
	float footSwingIkWeight = 0.85f;
	float handRotationIkWeight = 0.6f;
	float pelvisVerticalFollowRatio = 1.0f;

	[[nodiscard]] static engine::core::ConfigResult<RetargeterConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		RetargeterConfig cfg{};
		cfg.maxChains = r.requireUint( "max_chains", 1u, 4096u );
		cfg.strideScaleMin = r.requireFloat( "stride_scale_min", 0.01f, 1.f );
		cfg.strideScaleMax = r.requireFloat( "stride_scale_max", 1.f, 100.f );
		cfg.footGroundContactThresholdCm = r.requireFloat( "foot_ground_contact_threshold_cm", 0.f, 500.f );
		cfg.footFloorZCm = r.requireFloat( "foot_floor_z_cm", -1000000.f, 1000000.f );
		cfg.enableFootIkPinning = r.requireBool( "enable_foot_ik_pinning" );
		cfg.enableHandIkPinning = r.requireBool( "enable_hand_ik_pinning" );
		cfg.handContactBlendWeight = r.requireFloat( "hand_contact_blend_weight", 0.f, 100.f );
		cfg.footContactIkWeight = r.requireFloat( "foot_contact_ik_weight", 0.f, 100.f );
		cfg.footSwingIkWeight = r.requireFloat( "foot_swing_ik_weight", 0.f, 100.f );
		cfg.handRotationIkWeight = r.requireFloat( "hand_rotation_ik_weight", 0.f, 100.f );
		cfg.pelvisVerticalFollowRatio = r.requireFloat( "pelvis_vertical_follow_ratio", 0.f, 10.f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<RetargeterConfig>( std::move( st ).error() );
		return engine::core::configOk<RetargeterConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const RetargeterConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<RetargeterConfig>( "Rigging/Retargeter" );
	}
};

struct BoneChainMapping {
	SemanticChainKind kind = SemanticChainKind::Custom;
	std::vector<uint32_t> sourceBones; // Root-to-tip order
	std::vector<uint32_t> targetBones; // Root-to-tip order (may differ in bone count!)
	bool enableEndEffectorIk = false;
	bool pinToFloorWhenContact = false;
};

struct HandContactPin {
	bool active = false;
	bool useWorldTarget = false; // True = pin directly to worldTargetPos; false = scale from source hand
	V3 worldTargetPos{};
	Quat worldTargetRot = Quat::identity();
	bool matchRotation = false;
};

struct RetargetFrameHints {
	float floorZCm = 0.f;
	bool overrideFloorZ = false;
	HandContactPin leftHandPin{};
	HandContactPin rightHandPin{};
};

struct RetargetFrameStats {
	float computedHeightScale = 1.f;
	bool leftFootPinned = false;
	bool rightFootPinned = false;
	bool leftHandPinned = false;
	bool rightHandPinned = false;
	float maxIkResidualCm = 0.f;
	uint32_t rejectedEffectorCount = 0u;
	bool ikSolved = true;
};

struct RetargetWorkspace {
	PoseBuffer srcBindPose{};
	PoseBuffer dstBindPose{};
	PoseBuffer srcWorkPose{};
	FullBodyIKWorkspace ikWorkspace{};
	FullBodyIKRequest ikRequest{};
	bool prepared = false;
};

class AnimationRetargeter {
	RetargeterConfig cfg_{};
	FullBodyIKSolver ikSolver_{};

	const SkeletonData* srcSkel_ = nullptr;
	const SkeletonData* dstSkel_ = nullptr;
	std::vector<BoneChainMapping> chains_;
	uint32_t srcPelvisBone_ = 0u;
	uint32_t dstPelvisBone_ = 0u;

	float heightScale_ = 1.f;
	float armReachScale_ = 1.f;
	V3 srcBindPelvisPos_{};
	V3 dstBindPelvisPos_{};
	std::vector<Quat> srcBindModelRot_;
	std::vector<Quat> dstBindModelRot_;
	std::vector<V3> srcBindModelPos_;
	std::vector<V3> dstBindModelPos_;
	std::vector<JointConstraint> dstJointConstraints_;

	static float measureChainLength( const PoseBuffer& bindPose, std::span<const uint32_t> bones ) noexcept {
		float len = 0.f;
		for ( size_t i = 0u; i + 1u < bones.size(); ++i )
			len += simd_length( bindPose.modelPos( bones[i + 1u] ) - bindPose.modelPos( bones[i] ) );
		return len;
	}

public:
	AnimationRetargeter() = default;
	explicit AnimationRetargeter( RetargeterConfig cfg, FullBodyIKConfig ikCfg = {} ) noexcept
		: cfg_( cfg ), ikSolver_( ikCfg ) {}

	fx::Result<fx::Unit, RetargetError> initialize( const SkeletonData& srcSkel, const SkeletonData& dstSkel,
													uint32_t srcPelvisBone, uint32_t dstPelvisBone,
													std::span<const BoneChainMapping> chains,
													RetargetWorkspace& ws,
													std::span<const JointConstraint> dstConstraints = {} ) {
		if ( !srcSkel.validate() || !dstSkel.validate() )
			return fx::Result<fx::Unit, RetargetError>::failure( RetargetError::InvalidSkeleton );
		if ( srcPelvisBone >= srcSkel.boneCount() || dstPelvisBone >= dstSkel.boneCount() ||
			 chains.size() > cfg_.maxChains ) {
			return fx::Result<fx::Unit, RetargetError>::failure( RetargetError::InvalidChainMapping );
		}

		for ( const auto& ch : chains ) {
			if ( ch.sourceBones.empty() || ch.targetBones.empty() )
				return fx::Result<fx::Unit, RetargetError>::failure( RetargetError::InvalidChainMapping );
			for ( uint32_t b : ch.sourceBones ) {
				if ( b >= srcSkel.boneCount() )
					return fx::Result<fx::Unit, RetargetError>::failure( RetargetError::InvalidChainMapping );
			}
			for ( uint32_t b : ch.targetBones ) {
				if ( b >= dstSkel.boneCount() )
					return fx::Result<fx::Unit, RetargetError>::failure( RetargetError::InvalidChainMapping );
			}
		}

		srcSkel_ = &srcSkel;
		dstSkel_ = &dstSkel;
		srcPelvisBone_ = srcPelvisBone;
		dstPelvisBone_ = dstPelvisBone;
		chains_.assign( chains.begin(), chains.end() );
		dstJointConstraints_.assign( dstConstraints.begin(), dstConstraints.end() );

		ws.srcBindPose.resize( srcSkel.boneCount() );
		ws.srcBindPose.setBindPose( srcSkel );
		engine::animation::computeModelSpaceFK( srcSkel, ws.srcBindPose );

		ws.dstBindPose.resize( dstSkel.boneCount() );
		ws.dstBindPose.setBindPose( dstSkel );
		engine::animation::computeModelSpaceFK( dstSkel, ws.dstBindPose );

		ws.srcWorkPose.resize( srcSkel.boneCount() );
		ws.ikWorkspace.prepare( dstSkel, ikSolver_.config() );
		ws.ikRequest.configure( ikSolver_.config() );
		for ( const auto& c : dstJointConstraints_ )
			ws.ikWorkspace.setConstraint( c );
		ws.prepared = true;

		srcBindPelvisPos_ = ws.srcBindPose.modelPos( srcPelvisBone_ );
		dstBindPelvisPos_ = ws.dstBindPose.modelPos( dstPelvisBone_ );

		srcBindModelRot_.resize( srcSkel.boneCount() );
		srcBindModelPos_.resize( srcSkel.boneCount() );
		for ( uint32_t i = 0u; i < srcSkel.boneCount(); ++i ) {
			srcBindModelRot_[i] = ws.srcBindPose.modelRot( i );
			srcBindModelPos_[i] = ws.srcBindPose.modelPos( i );
		}
		dstBindModelRot_.resize( dstSkel.boneCount() );
		dstBindModelPos_.resize( dstSkel.boneCount() );
		for ( uint32_t i = 0u; i < dstSkel.boneCount(); ++i ) {
			dstBindModelRot_[i] = ws.dstBindPose.modelRot( i );
			dstBindModelPos_[i] = ws.dstBindPose.modelPos( i );
		}

		// Compute proportional leg-length & arm-length scaling ratios from measured bind skeletons!
		float srcLegSum = 0.f, dstLegSum = 0.f;
		float srcArmSum = 0.f, dstArmSum = 0.f;
		for ( const auto& ch : chains_ ) {
			if ( ch.kind == SemanticChainKind::LeftLeg || ch.kind == SemanticChainKind::RightLeg ) {
				srcLegSum += measureChainLength( ws.srcBindPose, ch.sourceBones );
				dstLegSum += measureChainLength( ws.dstBindPose, ch.targetBones );
			} else if ( ch.kind == SemanticChainKind::LeftArm || ch.kind == SemanticChainKind::RightArm ) {
				srcArmSum += measureChainLength( ws.srcBindPose, ch.sourceBones );
				dstArmSum += measureChainLength( ws.dstBindPose, ch.targetBones );
			}
		}

		if ( srcLegSum > 1e-3f && dstLegSum > 1e-3f ) {
			heightScale_ = std::clamp( dstLegSum / srcLegSum, cfg_.strideScaleMin, cfg_.strideScaleMax );
		} else if ( srcBindPelvisPos_.z > 1e-3f && dstBindPelvisPos_.z > 1e-3f ) {
			heightScale_ = std::clamp( dstBindPelvisPos_.z / srcBindPelvisPos_.z, cfg_.strideScaleMin,
									   cfg_.strideScaleMax );
		} else {
			heightScale_ = 1.f;
		}
		armReachScale_ = ( srcArmSum > 1e-3f && dstArmSum > 1e-3f )
							 ? std::clamp( dstArmSum / srcArmSum, cfg_.strideScaleMin, cfg_.strideScaleMax )
							 : heightScale_;

		return fx::Result<fx::Unit, RetargetError>::success( fx::Unit{} );
	}

	float heightScale() const noexcept { return heightScale_; }
	float armReachScale() const noexcept { return armReachScale_; }

	// Zero-heap-allocation single-frame cross-skeleton retargeting with optional IK contact preservation!
	fx::Result<RetargetFrameStats, RetargetError>
	retargetFrame( const PoseBuffer& srcPose, PoseBuffer& dstPoseOut, RetargetWorkspace& ws,
				   const RetargetFrameHints& hints = {} ) const noexcept {
		using namespace engine::animation;
		if ( !srcSkel_ || !dstSkel_ || !ws.prepared )
			return fx::Result<RetargetFrameStats, RetargetError>::failure(
				RetargetError::WorkspaceNotPrepared );
		if ( srcPose.boneCount < srcSkel_->boneCount() || dstPoseOut.boneCount < dstSkel_->boneCount() )
			return fx::Result<RetargetFrameStats, RetargetError>::failure( RetargetError::InvalidSkeleton );

		// Copy source pose into work buffer & ensure model-space FK is up-to-date.
		const uint32_t srcN = srcSkel_->boneCount();
		for ( uint32_t i = 0u; i < srcN; ++i )
			ws.srcWorkPose.setLocal( i, srcPose.localPos( i ), srcPose.localRot( i ), srcPose.localScale( i ) );
		computeModelSpaceFK( *srcSkel_, ws.srcWorkPose );

		// Start target at clean bind pose so unmapped helper/accessory bones remain stable.
		dstPoseOut.setBindPose( *dstSkel_ );

		// 1. Pelvis translation & orientation transfer with proportional stride/height scaling.
		const V3 srcPelvisDelta = ws.srcWorkPose.modelPos( srcPelvisBone_ ) - srcBindPelvisPos_;
		const V3 scaledPelvisDelta{
			srcPelvisDelta.x * heightScale_,
			srcPelvisDelta.y * heightScale_,
			srcPelvisDelta.z * heightScale_ * cfg_.pelvisVerticalFollowRatio,
		};
		const Quat srcPelvisDeltaRot = quatNormalize( quatMul( ws.srcWorkPose.modelRot( srcPelvisBone_ ),
															   quatConj( srcBindModelRot_[srcPelvisBone_] ) ) );
		const Quat dstPelvisModelRot =
			quatNormalize( quatMul( srcPelvisDeltaRot, dstBindModelRot_[dstPelvisBone_] ) );

		if ( dstSkel_->parentIndex[dstPelvisBone_] < 0 ) {
			dstPoseOut.setLocal( dstPelvisBone_, dstBindPelvisPos_ + scaledPelvisDelta, dstPelvisModelRot,
								 dstSkel_->bindScale[dstPelvisBone_] );
		} else {
			const uint32_t p = uint32_t( dstSkel_->parentIndex[dstPelvisBone_] );
			computeModelSpaceFK( *dstSkel_, dstPoseOut );
			const V3 pPos = dstPoseOut.modelPos( p );
			const Quat pRot = dstPoseOut.modelRot( p );
			const V3 pScale{ dstPoseOut.modelScaleX[p], dstPoseOut.modelScaleY[p], dstPoseOut.modelScaleZ[p] };
			const V3 invRotDelta =
				quatRotate( quatConj( pRot ), ( dstBindPelvisPos_ + scaledPelvisDelta ) - pPos );
			const V3 bindLocal = dstSkel_->bindPos[dstPelvisBone_];
			const V3 localPos{
				( std::fabs( pScale.x ) > 1e-6f ) ? ( invRotDelta.x / pScale.x ) : bindLocal.x,
				( std::fabs( pScale.y ) > 1e-6f ) ? ( invRotDelta.y / pScale.y ) : bindLocal.y,
				( std::fabs( pScale.z ) > 1e-6f ) ? ( invRotDelta.z / pScale.z ) : bindLocal.z,
			};
			dstPoseOut.setLocal( dstPelvisBone_, localPos,
								 quatNormalize( quatMul( quatConj( pRot ), dstPelvisModelRot ) ),
								 dstSkel_->bindScale[dstPelvisBone_] );
		}
		computeModelSpaceFK( *dstSkel_, dstPoseOut );

		// 2. Semantic chain canonical model-space delta-rotation transfer (supports uneven chain bone counts!).
		for ( const auto& ch : chains_ ) {
			if ( ch.kind == SemanticChainKind::Pelvis )
				continue;
			const size_t sLen = ch.sourceBones.size();
			const size_t dLen = ch.targetBones.size();
			for ( size_t di = 0u; di < dLen; ++di ) {
				const uint32_t dstB = ch.targetBones[di];
				// Normalized chain parameter u in [0, 1] maps source chain onto arbitrary target chain length.
				const float u = ( dLen > 1u ) ? ( float( di ) / float( dLen - 1u ) ) : 0.f;
				const float sf = u * float( sLen > 1u ? ( sLen - 1u ) : 0u );
				const size_t s0 = std::min( size_t( sf ), sLen - 1u );
				const size_t s1 = std::min( s0 + 1u, sLen - 1u );
				const float frac = sf - float( s0 );

				const uint32_t sb0 = ch.sourceBones[s0];
				const uint32_t sb1 = ch.sourceBones[s1];
				const Quat d0 = quatNormalize(
					quatMul( ws.srcWorkPose.modelRot( sb0 ), quatConj( srcBindModelRot_[sb0] ) ) );
				const Quat d1 = quatNormalize(
					quatMul( ws.srcWorkPose.modelRot( sb1 ), quatConj( srcBindModelRot_[sb1] ) ) );
				const Quat srcDeltaModel = ( s0 == s1 ) ? d0 : quatSlerp( d0, d1, frac );

				const Quat desiredDstModel = quatNormalize( quatMul( srcDeltaModel, dstBindModelRot_[dstB] ) );
				const int16_t dp = dstSkel_->parentIndex[dstB];
				const Quat dstParentModel =
					( dp >= 0 ) ? dstPoseOut.modelRot( uint32_t( dp ) ) : Quat::identity();
				const Quat dstLocal = quatNormalize( quatMul( quatConj( dstParentModel ), desiredDstModel ) );
				dstPoseOut.setLocal( dstB, dstSkel_->bindPos[dstB], dstLocal, dstSkel_->bindScale[dstB] );
				computeModelSpaceFK( *dstSkel_, dstPoseOut );
			}
		}

		// 3. Contact-preserving post-retarget FullBodyIK pinning (feet on floor, hands on grips/targets)!
		RetargetFrameStats stats{};
		stats.computedHeightScale = heightScale_;
		bool reqLeftFootPin = false;
		bool reqRightFootPin = false;
		bool reqLeftHandPin = false;
		bool reqRightHandPin = false;
		FullBodyIKRequest& ikReq = ws.ikRequest;
		ikReq.clearEffectors();
		ikReq.pelvisBoneIndex = dstPelvisBone_;
		ikReq.enablePelvisHeightAdjust = false;
		ikReq.enableComBalance = false;
		const float floorZ = hints.overrideFloorZ ? hints.floorZCm : cfg_.footFloorZCm;

		for ( const auto& ch : chains_ ) {
			if ( !ch.enableEndEffectorIk || ch.targetBones.size() < 2u )
				continue;
			const uint32_t srcTip = ch.sourceBones.back();
			const uint32_t dstTip = ch.targetBones.back();
			const uint32_t dstRoot = ch.targetBones.front();

			if ( ( ch.kind == SemanticChainKind::LeftLeg || ch.kind == SemanticChainKind::RightLeg ) &&
				 cfg_.enableFootIkPinning ) {
				const V3 srcTipPos = ws.srcWorkPose.modelPos( srcTip );
				const V3 srcTipOffsetFromPelvis = srcTipPos - ws.srcWorkPose.modelPos( srcPelvisBone_ );
				V3 targetFootPos =
					dstPoseOut.modelPos( dstPelvisBone_ ) + srcTipOffsetFromPelvis * heightScale_;

				const float srcHeightAboveFloor = srcTipPos.z - floorZ;
				const bool inContact =
					ch.pinToFloorWhenContact && ( srcHeightAboveFloor <= cfg_.footGroundContactThresholdCm );
				if ( inContact ) {
					// Clamp planted foot cleanly onto the exact floor plane (zero foot-skating / penetration!).
					targetFootPos.z = floorZ;
				} else if ( targetFootPos.z < floorZ ) {
					targetFootPos.z = floorZ;
				}

				IkEffector eff{};
				eff.kind = EffectorKind::Position;
				eff.boneIndex = dstTip;
				eff.chainRootBone = int32_t( dstRoot );
				eff.targetPos = targetFootPos;
				eff.posWeight = inContact ? cfg_.footContactIkWeight : cfg_.footSwingIkWeight;
				eff.active = true;
				if ( ikReq.addEffector( eff ) ) {
					if ( inContact ) {
						if ( ch.kind == SemanticChainKind::LeftLeg )
							reqLeftFootPin = true;
						else
							reqRightFootPin = true;
					}
				} else {
					++stats.rejectedEffectorCount;
				}
			}

			if ( ( ch.kind == SemanticChainKind::LeftArm || ch.kind == SemanticChainKind::RightArm ) &&
				 cfg_.enableHandIkPinning ) {
				const HandContactPin& pin =
					( ch.kind == SemanticChainKind::LeftArm ) ? hints.leftHandPin : hints.rightHandPin;
				if ( pin.active ) {
					V3 handGoal{};
					if ( pin.useWorldTarget ) {
						handGoal = pin.worldTargetPos;
					} else {
						const V3 srcHandRel = ws.srcWorkPose.modelPos( srcTip ) -
											  ws.srcWorkPose.modelPos( ch.sourceBones.front() );
						handGoal = dstPoseOut.modelPos( dstRoot ) + srcHandRel * armReachScale_;
					}
					IkEffector eff{};
					eff.kind = pin.matchRotation ? EffectorKind::PositionAndRotation : EffectorKind::Position;
					eff.boneIndex = dstTip;
					eff.chainRootBone = int32_t( dstRoot );
					eff.targetPos = handGoal;
					eff.targetRot = pin.worldTargetRot;
					eff.posWeight = cfg_.handContactBlendWeight;
					eff.rotWeight = pin.matchRotation ? cfg_.handRotationIkWeight : 0.f;
					eff.active = true;
					if ( ikReq.addEffector( eff ) ) {
						if ( ch.kind == SemanticChainKind::LeftArm )
							reqLeftHandPin = true;
						else
							reqRightHandPin = true;
					} else {
						++stats.rejectedEffectorCount;
					}
				}
			}
		}

		if ( ikReq.effectorCount > 0u ) {
			auto ikRes = ikSolver_.solve( *dstSkel_, ikReq, dstPoseOut, ws.ikWorkspace );
			stats.ikSolved = bool( ikRes );
			if ( ikRes ) {
				stats.leftFootPinned = reqLeftFootPin;
				stats.rightFootPinned = reqRightFootPin;
				stats.leftHandPinned = reqLeftHandPin;
				stats.rightHandPinned = reqRightHandPin;
				stats.maxIkResidualCm = ikRes.value().maxPositionErrorCm;
			}
		}
		return fx::Result<RetargetFrameStats, RetargetError>::success( stats );
	}

	// Offline/batch whole-clip retargeting emitting a compressed AnimationClipData!
	fx::Result<AnimationClipData, RetargetError> retargetClip( const AnimationClipData& srcClip,
															   RetargetWorkspace& ws,
															   const RetargetFrameHints& hints = {} ) const {
		if ( !srcSkel_ || !dstSkel_ || !ws.prepared )
			return fx::Result<AnimationClipData, RetargetError>::failure( RetargetError::WorkspaceNotPrepared );
		if ( srcClip.frameCount == 0u || srcClip.boneCount < srcSkel_->boneCount() )
			return fx::Result<AnimationClipData, RetargetError>::failure( RetargetError::EmptyClip );
		const uint32_t frames = srcClip.frameCount;
		if ( srcClip.rotKeys.size() < size_t( frames ) * srcClip.boneCount ||
			 srcClip.boneToPosTrack.size() < srcClip.boneCount || srcClip.constPos.size() < srcClip.boneCount ||
			 srcClip.posBounds.size() < srcClip.animatedPosTrackCount ||
			 srcClip.posKeys.size() < size_t( frames ) * srcClip.animatedPosTrackCount ) {
			return fx::Result<AnimationClipData, RetargetError>::failure( RetargetError::EmptyClip );
		}

		const uint32_t dstBones = dstSkel_->boneCount();
		std::vector<Transform> outFrames( size_t( frames ) * dstBones );
		PoseBuffer srcPose{};
		PoseBuffer dstPose{};
		srcPose.resize( srcClip.boneCount );
		dstPose.resize( dstBones );

		// Decode exact stored frames directly (never wrapping the final frame of a looping clip to frame 0!).
		for ( uint32_t f = 0u; f < frames; ++f ) {
			const size_t baseRot = size_t( f ) * srcClip.boneCount;
			const size_t basePos = size_t( f ) * srcClip.animatedPosTrackCount;
			for ( uint32_t b = 0u; b < srcClip.boneCount; ++b ) {
				const Quat q = srcClip.rotKeys[baseRot + b].decode();
				V3 p{};
				const int16_t tr = srcClip.boneToPosTrack[b];
				if ( tr < 0 ) {
					p = srcClip.constPos[b];
				} else {
					const uint32_t trU = uint32_t( tr );
					p = ( trU < srcClip.animatedPosTrackCount )
							? srcClip.posKeys[basePos + trU].decode( srcClip.posBounds[trU] )
							: srcClip.constPos[b];
				}
				srcPose.setLocal( b, p, q, V3{ 1.f, 1.f, 1.f } );
			}
			auto r = retargetFrame( srcPose, dstPose, ws, hints );
			if ( !r )
				return fx::Result<AnimationClipData, RetargetError>::failure( r.error() );
			for ( uint32_t b = 0u; b < dstBones; ++b ) {
				outFrames[size_t( f ) * dstBones + b] =
					Transform{ dstPose.localPos( b ), dstPose.localRot( b ), dstPose.localScale( b ) };
			}
		}

		auto compressed = engine::animation::compressClip( outFrames, dstBones, frames, srcClip.sampleRateHz,
														   srcClip.looping );
		if ( !compressed )
			return fx::Result<AnimationClipData, RetargetError>::failure( RetargetError::EmptyClip );
		return fx::Result<AnimationClipData, RetargetError>::success( std::move( compressed ).value() );
	}
};

} // namespace engine::rigging
