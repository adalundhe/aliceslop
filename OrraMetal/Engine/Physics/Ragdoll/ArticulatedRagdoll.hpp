#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Physics/Collision/GjkEpa.hpp"
#include "Engine/Physics/Rigid/Joints.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"
#include "Engine/Physics/Rigid/Types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

namespace engine::physics::ragdoll {
using engine::core::V3;
using engine::core::V4;

struct ArticulatedRagdollConfig {
	float motorDecayRate = 2.0f;
	float activeBalanceGain = 0.f;
	float settleDurationRequiredS = 0.25f;
	float settleLinThresholdMps = 0.15f;
	float settleAngThresholdRadS = 0.35f;
	float recoveryDurationS = 0.45f;
	float recoilPosStiffness = 140.f;
	float recoilPosDamping = 20.f;
	float recoilRotStiffness = 160.f;
	float recoilRotDamping = 22.f;
	float recoilMaxPosCm = 12.f;
	float recoilMaxRotRad = 0.65f;
	float recoilParentPropagationDecay = 0.55f;

	[[nodiscard]] static engine::core::ConfigResult<ArticulatedRagdollConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ArticulatedRagdollConfig out{};
		out.motorDecayRate = r.requireFloat( "motor_decay_rate", 0.f, 100.f );
		out.activeBalanceGain = r.requireFloat( "active_balance_gain", 0.f, 1.f );
		out.settleDurationRequiredS = r.requireFloat( "settle_duration_required_s", 0.01f, 30.f );
		out.settleLinThresholdMps = r.requireFloat( "settle_lin_threshold_mps", 0.f, 10.f );
		out.settleAngThresholdRadS = r.requireFloat( "settle_ang_threshold_rad_s", 0.f, 20.f );
		out.recoveryDurationS = r.requireFloat( "recovery_duration_s", 0.05f, 10.f );
		out.recoilPosStiffness = r.requireFloat( "recoil_pos_stiffness", 1.f, 10000.f );
		out.recoilPosDamping = r.requireFloat( "recoil_pos_damping", 0.f, 1000.f );
		out.recoilRotStiffness = r.requireFloat( "recoil_rot_stiffness", 1.f, 10000.f );
		out.recoilRotDamping = r.requireFloat( "recoil_rot_damping", 0.f, 1000.f );
		out.recoilMaxPosCm = r.requireFloat( "recoil_max_pos_cm", 0.1f, 100.f );
		out.recoilMaxRotRad = r.requireFloat( "recoil_max_rot_rad", 0.05f, 3.14159265f );
		out.recoilParentPropagationDecay = r.requireFloat( "recoil_parent_propagation_decay", 0.f, 1.f );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<ArticulatedRagdollConfig>( std::move( status ).error() );
		return engine::core::configOk<ArticulatedRagdollConfig>( out );
	}
};

// ============================================================================
// Generalized Multi-Body Skeletal-to-Dynamic Detachment, Additive Physics Hit
// Reactions, Active-Balance Powered Ragdolls, & Directional Get-Up Recovery
//
// Integrated with OrraMetal ECS (Entity.hpp TraitsList / Messages / dispatch)
// and typed SystemScheduler events (MemberDetachedEvent).
// ============================================================================

struct ArticulatedTrait {};
struct DetachableTrait {};
struct RagdollTrait {};
struct CollectiblePartTrait {};

enum class ArticulatedError : uint8_t { InvalidRig, InvalidPart, AlreadyDetached, InvalidState };
enum class RagdollState : uint8_t { Kinematic, PoweredRagdoll, Settled, GettingUp };
enum class RestingPosture : uint8_t { Unknown, Prone, Supine };
enum class RagdollJointType : uint8_t { None, Hinge, ConeTwist };

struct MemberDetachedEvent {
	ecs::Entity ownerEntity{};
	ecs::Entity spawnedPartEntity{};
	uint32_t rigId = 0;
	uint32_t partIndex = 0;
	uint32_t boneIndex = 0;
	uint64_t dynamicBodyId = 0;
	uint32_t dynamicBodySlot = rigid::kWorldBodySlot;
	V3 inheritedVelMps{};
	V3 inheritedAngVelRadS{};
	bool collectible = false;
};

struct GetUpClassification {
	RestingPosture posture = RestingPosture::Unknown;
	float worldYawRad = 0.f;
	V3 rootPosCm{};
	V3 pelvisForwardWorld{};
	V3 pelvisUpWorld{};
};

struct BoneJointSpec {
	RagdollJointType type = RagdollJointType::ConeTwist;
	V3 localAnchorParentCm{};
	V3 localAnchorChildCm{};
	V3 hingeAxisLocal{ 0.f, 1.f, 0.f };
	V3 hingeRefLocal{ 1.f, 0.f, 0.f };
	float minAngleRad = -1.2f;
	float maxAngleRad = 1.2f;
	float swingLimitYRad = 0.8f;
	float swingLimitZRad = 0.8f;
	float twistMinRad = -0.5f;
	float twistMaxRad = 0.5f;
	float baseMotorStiffness = 180.f;
	float baseMotorDamping = 24.f;
	float baseMaxTorqueNm = 85.f;
	float breakImpulseNs = 0.f;			// 0 = unbreakable (linear shock break impulse, N*s)
	float breakForceN = 0.f;			// 0 = unbreakable (rate-independent linear break force, N)
	float breakTorqueNm = 0.f;			// 0 = unbreakable (rate-independent angular break torque, N*m)
	float breakAngularImpulseNms = 0.f; // 0 = unbreakable (angular shock break impulse, N*m*s)
};

struct BoneDef {
	uint32_t boneIndex = 0;
	int32_t parentBone = -1; // -1 = root / pelvis
	collision::ConvexShape shape = collision::ConvexShape::makeCapsule( 6.f, 12.f );
	float massKg = 4.f;
	float friction = 0.65f;
	float restitution = 0.08f;
	collision::Transform localBind{}; // bind offset relative to parent
	BoneJointSpec joint{};
	bool detachable = false;
	bool collectibleOnDetach = false;
	float maxStructuralHealth = 0.f;
};

struct AdditiveRecoilState {
	V3 posOffsetCm{};
	V3 posVelCmS{};
	V3 rotOffsetRad{}; // axis-angle recoil vector in world space
	V3 rotVelRadS{};
	float posStiffness = 140.f;
	float posDamping = 20.f;
	float rotStiffness = 160.f;
	float rotDamping = 22.f;
};

struct DetachablePartState {
	uint32_t partIndex = 0;
	uint32_t boneIndex = 0;
	float health = 100.f;
	float maxHealth = 100.f;
	bool detached = false;
	bool collectible = true;
	uint64_t dynamicBodyId = 0;
	uint32_t dynamicBodySlot = rigid::kWorldBodySlot;
	ecs::Entity spawnedEntity{};
};

class ArticulatedRigSystem;

// Service boundary struct passed to Entity::dispatch(msg).run(Context<ArticulatedServices>).
struct ArticulatedServices {
	rigid::ParallelPhysicsWorld* physics = nullptr;
	ecs::Registry* registry = nullptr;
	ArticulatedRigSystem* system = nullptr;
};

// ============================================================================
// Five Open Decima fx::Effect Messages for Entity::dispatch()
// ============================================================================

struct PartDamageReply {
	float remainingHealth = 0.f;
	bool detachedNow = false;
	uint64_t detachedBodyId = 0;
	ecs::Entity spawnedEntity{};
	int handlersVisited = 0;
};

struct PartDamageMsg {
	using Reply = PartDamageReply;
	using Error = ArticulatedError;
	using Services = ArticulatedServices;
	uint32_t partIndex = 0;
	float damage = 0.f;
	V3 worldHitPointCm{};
	V3 worldImpulseNs{};
	Reply initial() const noexcept { return {}; }
};

struct DetachPartReply {
	bool detached = false;
	uint64_t detachedBodyId = 0;
	ecs::Entity spawnedEntity{};
	V3 inheritedVelMps{};
	V3 inheritedAngVelRadS{};
};

struct DetachPartMsg {
	using Reply = DetachPartReply;
	using Error = ArticulatedError;
	using Services = ArticulatedServices;
	uint32_t partIndex = 0;
	V3 extraImpulseNs{};
	Reply initial() const noexcept { return {}; }
};

struct HitImpulseReply {
	bool applied = false;
	float peakRecoilRad = 0.f;
	int affectedBones = 0;
};

struct HitImpulseMsg {
	using Reply = HitImpulseReply;
	using Error = ArticulatedError;
	using Services = ArticulatedServices;
	uint32_t boneIndex = 0;
	V3 worldImpulseNs{};
	V3 worldHitPointCm{};
	Reply initial() const noexcept { return {}; }
};

struct KnockdownReply {
	bool enteredRagdoll = false;
	uint32_t activeRagdollBones = 0;
};

struct KnockdownMsg {
	using Reply = KnockdownReply;
	using Error = ArticulatedError;
	using Services = ArticulatedServices;
	uint32_t hitBoneIndex = 0;
	V3 knockdownImpulseNs{};
	float initialMotorStrength = 1.f;
	std::optional<float> motorDecayRate;
	Reply initial() const noexcept { return {}; }
};

struct RecoverStandReply {
	bool startedRecovery = false;
	RestingPosture posture = RestingPosture::Unknown;
	float worldYawRad = 0.f;
};

struct RecoverStandMsg {
	using Reply = RecoverStandReply;
	using Error = ArticulatedError;
	using Services = ArticulatedServices;
	std::optional<float> blendDurationS;
	Reply initial() const noexcept { return {}; }
};

// Component placed on newly spawned detached world debris/armor/weapon entities.
struct CollectiblePartComponent {
	using Traits = ecs::TraitsList<CollectiblePartTrait>;
	uint32_t sourceRigId = 0;
	uint32_t partIndex = 0;
	uint32_t boneIndex = 0;
	uint64_t dynamicBodyId = 0;
	uint32_t dynamicBodySlot = rigid::kWorldBodySlot;
	bool collectible = true;
	bool collected = false;
};

// ============================================================================
// ArticulatedRig: Runtime multi-body skeleton + detachment + recoil + ragdoll
// ============================================================================

struct ArticulatedRig {
	uint32_t rigId = 0;
	ecs::Entity ownerEntity{};
	uint32_t pelvisBoneIndex = 0;
	// Pelvis anatomical frame in OrraMetal coordinates (+X forward, +Z up).
	V3 pelvisForwardLocal{ 1.f, 0.f, 0.f };
	V3 pelvisUpLocal{ 0.f, 0.f, 1.f };

	RagdollState state = RagdollState::Kinematic;
	float motorStrength = 1.f;
	float motorDecayRate = 2.0f;
	float activeBalanceGain = 0.f; // optional upright active-balance PD blend
	float settleTimerS = 0.f;
	float settleDurationRequiredS = 0.25f;
	float settleLinThresholdMps = 0.15f;
	float settleAngThresholdRadS = 0.35f;

	GetUpClassification classification{};
	float recoveryElapsedS = 0.f;
	float recoveryDurationS = 0.45f;

	// Tracked root & per-bone animated kinematics for exact velocity inheritance on detachment.
	V3 rootPosCm{};
	V4 rootRot = rigid::identity;
	V3 rootVelMps{};
	V3 rootAngVelRadS{};

	struct BoneRuntime {
		BoneDef def{};
		uint32_t bodySlot = rigid::kWorldBodySlot;
		uint64_t bodyId = 0;
		// Joint index into ParallelPhysicsWorld's hingeJoints or coneTwistJoints.
		uint32_t jointIndex = rigid::kWorldBodySlot;
		RagdollJointType jointType = RagdollJointType::None;
		collision::Transform currentPose{};
		collision::Transform prevPose{};
		V3 animVelMps{};
		V3 animAngVelRadS{};
		collision::Transform snapshotPose{}; // resting ragdoll pose captured at start of get-up blend
		AdditiveRecoilState recoil{};
		bool detached = false;
		bool poseInitialized = false;
	};

	ArticulatedRagdollConfig settings{};
	std::vector<BoneRuntime> bones;
	std::vector<DetachablePartState> parts;

	// Initialize the recoil graph without spawning a second set of collision
	// bodies when an external articulation already owns those constraints.
	void initializeRecoil( std::span<const BoneDef> defs,
						   std::span<const collision::Transform> initialWorldPoses,
						   const ArticulatedRagdollConfig& config = {} ) {
		if ( defs.empty() || defs.size() != initialWorldPoses.size() )
			throw std::invalid_argument( "ArticulatedRig bone definitions and poses mismatch" );

		settings = config;
		motorDecayRate = settings.motorDecayRate;
		activeBalanceGain = settings.activeBalanceGain;
		settleDurationRequiredS = settings.settleDurationRequiredS;
		settleLinThresholdMps = settings.settleLinThresholdMps;
		settleAngThresholdRadS = settings.settleAngThresholdRadS;
		recoveryDurationS = settings.recoveryDurationS;
		bones.clear();
		parts.clear();
		bones.reserve( defs.size() );

		for ( uint32_t i = 0; i < uint32_t( defs.size() ); ++i ) {
			BoneRuntime br{};
			br.def = defs[i];
			br.recoil.posStiffness = settings.recoilPosStiffness;
			br.recoil.posDamping = settings.recoilPosDamping;
			br.recoil.rotStiffness = settings.recoilRotStiffness;
			br.recoil.rotDamping = settings.recoilRotDamping;
			br.def.boneIndex = i;
			br.currentPose = initialWorldPoses[i];
			br.prevPose = initialWorldPoses[i];
			br.poseInitialized = true;

			bones.push_back( br );
		}
	}

	void build( rigid::ParallelPhysicsWorld& world, std::span<const BoneDef> defs,
				std::span<const collision::Transform> initialWorldPoses,
				const ArticulatedRagdollConfig& config = {} ) {
		initializeRecoil( defs, initialWorldPoses, config );
		for ( uint32_t i = 0; i < uint32_t( bones.size() ); ++i ) {
			auto& br = bones[i];
			// Compute density from target massKg so shape inertia matches bone mass accurately.
			const float vol = std::max( 1e-6f, defs[i].shape.volumeM3() );
			const float density = std::clamp( defs[i].massKg / vol, 10.f, 50000.f );
			br.bodySlot =
				world.addBody( defs[i].shape, initialWorldPoses[i].posCm, initialWorldPoses[i].rot, density,
							   false, /*kinematic=*/true, defs[i].friction, defs[i].restitution );
			// Jolt-style intra-ragdoll collision group (strictly non-zero: rigId + 1u):
			// attached bones of the same rig skip self-overlap jitter at shoulder/hip/pauldron
			// sockets while still colliding with world geometry & other actors!
			world.setBodyCollisionGroup( br.bodySlot, rigId + 1u );
			br.bodyId = world.storage().ids[br.bodySlot];

			if ( defs[i].detachable ) {
				DetachablePartState ps{};
				ps.partIndex = uint32_t( parts.size() );
				ps.boneIndex = i;
				ps.health = defs[i].maxStructuralHealth > 0.f ? defs[i].maxStructuralHealth : 100.f;
				ps.maxHealth = ps.health;
				ps.collectible = defs[i].collectibleOnDetach;
				ps.dynamicBodyId = br.bodyId;
				ps.dynamicBodySlot = br.bodySlot;
				parts.push_back( ps );
			}
		}

		// Create articulated ConeTwist/Hinge constraints between parent and child bones
		// (inactive while bodies are kinematic; instantly active upon knockdown!).
		for ( uint32_t i = 0; i < uint32_t( bones.size() ); ++i ) {
			auto& br = bones[i];
			if ( br.def.parentBone < 0 || size_t( br.def.parentBone ) >= bones.size() )
				continue;
			const auto& parent = bones[size_t( br.def.parentBone )];
			const auto& spec = br.def.joint;
			br.jointType = spec.type;
			if ( spec.type == RagdollJointType::Hinge ) {
				rigid::HingeJoint hj{};
				hj.applyConfig( world.defaultJointConfig() );
				hj.id = ( uint64_t( rigId ) << 32 ) | ( i + 1u );
				hj.bodyA = parent.bodySlot;
				hj.bodyB = br.bodySlot;
				hj.localAnchorACm = spec.localAnchorParentCm;
				hj.localAnchorBCm = spec.localAnchorChildCm;
				hj.localAxisA = spec.hingeAxisLocal;
				hj.localAxisB = spec.hingeAxisLocal;
				hj.localRefA = spec.hingeRefLocal;
				hj.localRefB = spec.hingeRefLocal;
				hj.enableLimits = true;
				hj.minAngleRad = spec.minAngleRad;
				hj.maxAngleRad = spec.maxAngleRad;
				hj.motor.mode = rigid::MotorMode::Position;
				hj.motor.targetPosition = 0.f;
				hj.motor.stiffness = spec.baseMotorStiffness;
				hj.motor.damping = spec.baseMotorDamping;
				hj.motor.maxForceOrTorque = spec.baseMaxTorqueNm;
				hj.breakForceN = spec.breakForceN;
				hj.breakImpulseNs = spec.breakImpulseNs;
				hj.breakTorqueNm = spec.breakTorqueNm;
				hj.breakAngularImpulseNms = spec.breakAngularImpulseNms;
				br.jointIndex = world.addHingeJoint( hj );
			} else if ( spec.type == RagdollJointType::ConeTwist ) {
				rigid::ConeTwistJoint cj{};
				cj.applyConfig( world.defaultJointConfig() );
				cj.id = ( uint64_t( rigId ) << 32 ) | ( i + 1u );
				cj.bodyA = parent.bodySlot;
				cj.bodyB = br.bodySlot;
				cj.localAnchorACm = spec.localAnchorParentCm;
				cj.localAnchorBCm = spec.localAnchorChildCm;
				cj.enableSwingLimit = true;
				cj.swingLimitYRad = spec.swingLimitYRad;
				cj.swingLimitZRad = spec.swingLimitZRad;
				cj.enableTwistLimit = true;
				cj.twistMinRad = spec.twistMinRad;
				cj.twistMaxRad = spec.twistMaxRad;
				cj.enableMotor = true;
				cj.targetRelRot = rigid::identity;
				cj.motorStiffness = spec.baseMotorStiffness;
				cj.motorDamping = spec.baseMotorDamping;
				cj.maxMotorTorqueNm = spec.baseMaxTorqueNm;
				cj.breakForceN = spec.breakForceN;
				cj.breakImpulseNs = spec.breakImpulseNs;
				cj.breakTorqueNm = spec.breakTorqueNm;
				cj.breakAngularImpulseNms = spec.breakAngularImpulseNms;
				br.jointIndex = world.addConeTwistJoint( cj );
			}
		}
	}

	// Walk the ancestor chain top-down (0 allocs) to compute exact inherited world velocity:
	//   v_child = v_parent + omega_parent x (pos_child - pos_parent) + v_child_anim
	//   omega_child = omega_parent + omega_child_anim
	void computeInheritedBoneVelocity( uint32_t boneIdx, V3& outVelMps, V3& outAngVelRadS ) const noexcept {
		outVelMps = rootVelMps;
		outAngVelRadS = rootAngVelRadS;
		if ( boneIdx >= bones.size() )
			return;
		constexpr uint32_t kMaxChain = 128u;
		uint32_t chain[kMaxChain];
		uint32_t depth = 0u;
		int32_t cur = int32_t( boneIdx );
		const uint32_t maxWalk = std::min<uint32_t>( uint32_t( bones.size() ), kMaxChain );
		while ( cur >= 0 && uint32_t( cur ) < bones.size() && depth < maxWalk ) {
			const uint32_t uCur = uint32_t( cur );
			bool seen = false;
			for ( uint32_t k = 0u; k < depth; ++k ) {
				if ( chain[k] == uCur ) {
					seen = true;
					break;
				}
			}
			if ( seen )
				break;
			chain[depth++] = uCur;
			cur = bones[uCur].def.parentBone;
		}
		V3 curPosCm = rootPosCm;
		V3 v = rootVelMps;
		V3 w = rootAngVelRadS;
		for ( uint32_t k = depth; k > 0u; --k ) {
			const auto& anc = bones[chain[k - 1u]];
			const V3 rM = 0.01f * ( anc.currentPose.posCm - curPosCm );
			v = v + simd_cross( w, rM ) + anc.animVelMps;
			w = w + anc.animAngVelRadS;
			curPosCm = anc.currentPose.posCm;
		}
		outVelMps = v;
		outAngVelRadS = w;
	}

	// Synchronize non-detached bones to animated world poses and compute exact animation
	// linear/angular velocities for detachment & knockdown inheritance.
	void syncKinematicFromAnimation( rigid::ParallelPhysicsWorld& world, V3 newRootPosCm, V4 newRootRot,
									 V3 newRootVelMps, V3 newRootAngVelRadS,
									 std::span<const collision::Transform> animWorldPoses, float dt ) {
		rootPosCm = newRootPosCm;
		rootRot = collision::gjk_math::quatNormalize( newRootRot );
		rootVelMps = newRootVelMps;
		rootAngVelRadS = newRootAngVelRadS;

		if ( state != RagdollState::Kinematic )
			return;

		const float invDt = dt > 1e-6f ? 1.f / dt : 0.f;
		const size_t n = std::min( bones.size(), animWorldPoses.size() );
		for ( size_t i = 0; i < n; ++i ) {
			auto& b = bones[i];
			if ( b.detached )
				continue;
			b.prevPose = b.poseInitialized ? b.currentPose : animWorldPoses[i];
			b.currentPose = animWorldPoses[i];
			b.poseInitialized = true;

			V3 parentPosCm = rootPosCm;
			V3 vParent = rootVelMps;
			V3 wParent = rootAngVelRadS;
			if ( b.def.parentBone >= 0 && size_t( b.def.parentBone ) < i ) {
				const uint32_t pIdx = uint32_t( b.def.parentBone );
				parentPosCm = bones[pIdx].currentPose.posCm;
				computeInheritedBoneVelocity( pIdx, vParent, wParent );
			}
			const V3 rParentM = 0.01f * ( b.currentPose.posCm - parentPosCm );
			const V3 rigidFromParent = vParent + simd_cross( wParent, rParentM );

			if ( invDt > 0.f ) {
				// Relative bone animation velocity beyond rigid parent/root transport.
				const V3 totalVelMps = 0.01f * invDt * ( b.currentPose.posCm - b.prevPose.posCm );
				b.animVelMps = totalVelMps - rigidFromParent;

				const V3 totalAngVel =
					invDt * rigid::joint_math::rotationErrorWorld( b.prevPose.rot, b.currentPose.rot );
				b.animAngVelRadS = totalAngVel - wParent;
			}

			const V3 bodyVel = rigidFromParent + b.animVelMps;
			const V3 bodyAng = wParent + b.animAngVelRadS;
			world.setBodyKinematic( b.bodySlot, b.currentPose.posCm, b.currentPose.rot, bodyVel, bodyAng );
		}
	}

	// Atomically detach a skeletal part from kinematic animation into full dynamic physics:
	// v_part = v_parent + omega_parent x r_bone + v_bone_anim
	// omega_part = omega_parent + omega_bone_anim
	DetachPartReply detachPart( rigid::ParallelPhysicsWorld& world, ecs::Registry* registry, uint32_t partIdx,
								V3 extraImpulseNs, std::vector<MemberDetachedEvent>* outEvents = nullptr ) {
		DetachPartReply rep{};
		if ( partIdx >= parts.size() )
			return rep;
		auto& part = parts[partIdx];
		if ( part.detached )
			return rep;

		auto& bone = bones[part.boneIndex];
		bone.detached = true;
		part.detached = true;
		part.health = 0.f;

		V3 vBase{};
		V3 wPart{};
		computeInheritedBoneVelocity( part.boneIndex, vBase, wPart );
		const V3 extraDv = extraImpulseNs / std::max( 1e-4f, bone.def.massKg );
		const V3 vPart = vBase + extraDv;

		// Break connecting joint cleanly and zero accumulated impulses.
		if ( bone.jointIndex != rigid::kWorldBodySlot ) {
			if ( bone.jointType == RagdollJointType::Hinge ) {
				auto& hj = world.hinge( bone.jointIndex );
				hj.broken = true;
				hj.clearImpulses();
			} else if ( bone.jointType == RagdollJointType::ConeTwist ) {
				auto& cj = world.coneTwist( bone.jointIndex );
				cj.broken = true;
				cj.clearImpulses();
			}
		}

		// Flip kinematic -> dynamic body inside ParallelPhysicsWorld and restore full world+owner collision!
		world.setBodyCollisionGroup( bone.bodySlot, 0u );
		world.setBodyDynamic( bone.bodySlot, vPart, wPart, bone.def.massKg );

		// Spawn interactive/collectible world entity if ECS Registry is provided.
		ecs::Entity spawned{};
		if ( registry ) {
			spawned = registry->create();
			registry->attach( spawned, CollectiblePartComponent{ rigId, partIdx, part.boneIndex, bone.bodyId,
																 bone.bodySlot, part.collectible, false } );
		}
		part.spawnedEntity = spawned;

		if ( outEvents ) {
			outEvents->push_back( { ownerEntity, spawned, rigId, partIdx, part.boneIndex, bone.bodyId,
									bone.bodySlot, vPart, wPart, part.collectible } );
		}

		rep.detached = true;
		rep.detachedBodyId = bone.bodyId;
		rep.spawnedEntity = spawned;
		rep.inheritedVelMps = vPart;
		rep.inheritedAngVelRadS = wPart;
		return rep;
	}

	// Exact analytical damped harmonic oscillator integrator (x'' + c*x' + k*x = 0) across all 3 damping regimes.
	static void advanceDampedOscillator( V3& x, V3& v, float k, float c, float dt ) noexcept {
		if ( dt <= 0.f )
			return;
		const float kSafe = std::max( 0.f, k );
		const float cSafe = std::max( 0.f, c );
		if ( kSafe <= 1.e-6f ) {
			if ( cSafe > 1.e-6f ) {
				const float e = std::exp( -cSafe * dt );
				x += v * ( ( 1.f - e ) / cSafe );
				v *= e;
			} else {
				x += v * dt;
			}
			return;
		}
		const float gamma = 0.5f * cSafe;
		const float disc = gamma * gamma - kSafe;
		const V3 x0 = x;
		const V3 v0 = v;
		if ( disc < -1.e-6f ) {
			const float wd = std::sqrt( -disc );
			const float decay = std::exp( -gamma * dt );
			const float cs = std::cos( wd * dt );
			const float sn = std::sin( wd * dt );
			const V3 B = ( v0 + gamma * x0 ) / wd;
			x = decay * ( x0 * cs + B * sn );
			v = decay * ( ( wd * B - gamma * x0 ) * cs - ( wd * x0 + gamma * B ) * sn );
		} else if ( disc <= 1.e-6f ) {
			const float decay = std::exp( -gamma * dt );
			const V3 B = v0 + gamma * x0;
			const V3 lin = x0 + B * dt;
			x = decay * lin;
			v = decay * ( B - gamma * lin );
		} else {
			const float s = std::sqrt( disc );
			const float r2 = -gamma - s;
			const float r1 = -kSafe / ( gamma + s );
			const float inv2s = 0.5f / s;
			const V3 c1 = ( v0 - r2 * x0 ) * inv2s;
			const V3 c2 = ( r1 * x0 - v0 ) * inv2s;
			const float e1 = std::exp( r1 * dt );
			const float e2 = std::exp( r2 * dt );
			x = c1 * e1 + c2 * e2;
			v = c1 * ( r1 * e1 ) + c2 * ( r2 * e2 );
		}
	}

	// Exact peak excursion max_{t >= 0} |x(t)| of x'' + c*x' + k*x = 0 from state (x0, v0).
	static float predictDampedOscillatorPeak( V3 x0, V3 v0, float k, float c ) noexcept {
		const float kSafe = std::max( 0.f, k );
		const float cSafe = std::max( 0.f, c );
		const float x0LenSq = simd_dot( x0, x0 );
		const float v0Len = simd_length( v0 );
		if ( kSafe <= 1.e-6f ) {
			if ( cSafe > 1.e-6f )
				return std::max( std::sqrt( x0LenSq ), simd_length( x0 + v0 / cSafe ) );
			return std::sqrt( x0LenSq );
		}
		const float gamma = 0.5f * cSafe;
		const float disc = gamma * gamma - kSafe;
		if ( x0LenSq < 1.e-12f ) {
			if ( v0Len <= 0.f )
				return 0.f;
			if ( disc < -1.e-6f ) {
				const float wd = std::sqrt( -disc );
				const float tPeak = std::atan2( wd, gamma ) / wd;
				return v0Len * ( std::exp( -gamma * tPeak ) / std::sqrt( kSafe ) );
			}
			if ( disc <= 1.e-6f ) {
				return v0Len * ( std::exp( -1.f ) / std::sqrt( kSafe ) );
			}
			const float s = std::sqrt( disc );
			const float r2 = -gamma - s;
			const float r1 = -kSafe / ( gamma + s );
			const float tPeak = std::log( r2 / r1 ) / ( 2.f * s );
			return v0Len * ( ( std::exp( r1 * tPeak ) - std::exp( r2 * tPeak ) ) / ( 2.f * s ) );
		}

		// General stacked-hit trajectory: bracket over first half-cycle / decay horizon and refine via golden section.
		float tHorizon = 0.5f;
		if ( disc < -1.e-6f ) {
			tHorizon = 3.14159265f / std::sqrt( -disc );
		} else if ( disc <= 1.e-6f ) {
			tHorizon = 2.f / std::max( 1.e-3f, gamma );
		} else {
			const float s = std::sqrt( disc );
			const float r2 = -gamma - s;
			const float r1 = -kSafe / ( gamma + s );
			tHorizon = std::clamp( std::log( r2 / r1 ) / s, 1.e-3f, 10.f );
		}
		auto evalNorm = [&]( float t ) noexcept -> float {
			V3 x = x0;
			V3 v = v0;
			advanceDampedOscillator( x, v, kSafe, cSafe, t );
			return simd_length( x );
		};
		constexpr int kSamples = 32;
		const float step = tHorizon / float( kSamples );
		int bestIdx = 0;
		float bestVal = std::sqrt( x0LenSq );
		for ( int i = 1; i <= kSamples; ++i ) {
			const float val = evalNorm( step * float( i ) );
			if ( val > bestVal ) {
				bestVal = val;
				bestIdx = i;
			}
		}
		float lo = step * float( std::max( 0, bestIdx - 1 ) );
		float hi = step * float( std::min( kSamples, bestIdx + 1 ) );
		constexpr float kInvPhi = 0.61803399f;
		float m1 = hi - kInvPhi * ( hi - lo );
		float m2 = lo + kInvPhi * ( hi - lo );
		float f1 = evalNorm( m1 );
		float f2 = evalNorm( m2 );
		bestVal = std::max( bestVal, std::max( f1, f2 ) );
		for ( int iter = 0; iter < 8; ++iter ) {
			if ( f1 < f2 ) {
				lo = m1;
				m1 = m2;
				f1 = f2;
				m2 = lo + kInvPhi * ( hi - lo );
				f2 = evalNorm( m2 );
				bestVal = std::max( bestVal, f2 );
			} else {
				hi = m2;
				m2 = m1;
				f2 = f1;
				m1 = hi - kInvPhi * ( hi - lo );
				f1 = evalNorm( m1 );
				bestVal = std::max( bestVal, f1 );
			}
		}
		return bestVal;
	}

	// Localized physics-driven additive hit reaction propagated along parent spine/limb chain.
	HitImpulseReply applyHitImpulse( uint32_t boneIdx, V3 worldImpulseNs, V3 worldHitPointCm ) noexcept {
		HitImpulseReply rep{};
		if ( boneIdx >= bones.size() || bones[boneIdx].detached )
			return rep;

		int32_t cur = int32_t( boneIdx );
		float weight = 1.f;
		float peakRad = 0.f;
		int affected = 0;

		// Unit propagation is allowed. Bound the walk even for a malformed parent chain.
		for ( size_t visited = 0;
			  visited < bones.size() && cur >= 0 && size_t( cur ) < bones.size() && weight > 0.1f; ++visited ) {
			auto& b = bones[size_t( cur )];
			if ( !b.detached ) {
				const float invMass = 1.f / std::max( 0.5f, b.def.massKg );
				const V3 scaledImp = weight * worldImpulseNs;
				// Linear kick in cm/s.
				b.recoil.posVelCmS += 100.f * invMass * scaledImp;
				// Torque recoil about bone center (approx I ~ m * r^2).
				const V3 armM = 0.01f * ( worldHitPointCm - b.currentPose.posCm );
				const float rM = std::max( 0.06f, 0.01f * b.def.shape.boundingRadiusCm() );
				const float invI = 1.f / std::max( 0.01f, 0.4f * b.def.massKg * rM * rM );
				const V3 angKick = invI * simd_cross( armM, scaledImp );
				// Also add pure directional whip if hit near center of mass.
				const V3 whipAxis = simd_cross( V3{ 0.f, 0.f, 1.f }, scaledImp );
				b.recoil.rotVelRadS += angKick + ( 0.12f * invMass ) * whipAxis;
				const float bonePeakRad = std::min(
					settings.recoilMaxRotRad,
					predictDampedOscillatorPeak( b.recoil.rotOffsetRad, b.recoil.rotVelRadS,
												 b.recoil.rotStiffness, b.recoil.rotDamping ) );
				peakRad = std::max( peakRad, bonePeakRad );
				++affected;
			}
			cur = b.def.parentBone;
			weight *= settings.recoilParentPropagationDecay;
		}

		rep.applied = affected > 0;
		rep.peakRecoilRad = peakRad;
		rep.affectedBones = affected;
		return rep;
	}

	void stepAdditiveRecoil( float dt ) noexcept {
		if ( dt <= 0.f )
			return;
		for ( auto& b : bones ) {
			auto& r = b.recoil;
			// Exact dt-independent analytical spring-damper integration back to zero offset.
			advanceDampedOscillator( r.posOffsetCm, r.posVelCmS, r.posStiffness, r.posDamping, dt );
			// Clamp excursion to anatomically clean bounds.
			const float pLen = simd_length( r.posOffsetCm );
			if ( pLen > settings.recoilMaxPosCm )
				r.posOffsetCm *= ( settings.recoilMaxPosCm / pLen );

			advanceDampedOscillator( r.rotOffsetRad, r.rotVelRadS, r.rotStiffness, r.rotDamping, dt );
			const float rLen = simd_length( r.rotOffsetRad );
			if ( rLen > settings.recoilMaxRotRad )
				r.rotOffsetRad *= ( settings.recoilMaxRotRad / rLen );
		}
	}

	void evaluatePoseWithAdditiveRecoil( std::span<const collision::Transform> animPoses,
										 std::span<collision::Transform> outPoses ) const noexcept {
		const size_t n = std::min( bones.size(), std::min( animPoses.size(), outPoses.size() ) );
		for ( size_t i = 0; i < n; ++i ) {
			const auto& b = bones[i];
			if ( b.detached ) {
				outPoses[i] = b.currentPose;
				continue;
			}
			outPoses[i].posCm = animPoses[i].posCm + b.recoil.posOffsetCm;
			outPoses[i].rot = collision::rotate( animPoses[i].rot, b.recoil.rotOffsetRad );
		}
	}

	// Transition full skeleton into ConeTwist/Hinge-constrained powered ragdoll.
	KnockdownReply triggerKnockdown( rigid::ParallelPhysicsWorld& world, uint32_t hitBoneIdx,
									 V3 knockdownImpulseNs, float initialStrength = 1.f,
									 std::optional<float> decayRate = std::nullopt ) noexcept {
		KnockdownReply rep{};
		state = RagdollState::PoweredRagdoll;
		motorStrength = std::clamp( initialStrength, 0.f, 1.f );
		motorDecayRate = std::max( 0.f, decayRate.value_or( settings.motorDecayRate ) );
		settleTimerS = 0.f;
		classification = {};

		uint32_t activeCount = 0;
		for ( uint32_t i = 0; i < uint32_t( bones.size() ); ++i ) {
			auto& b = bones[i];
			if ( b.detached )
				continue;
			V3 vInit{};
			V3 wInit{};
			computeInheritedBoneVelocity( i, vInit, wInit );
			world.setBodyDynamic( b.bodySlot, vInit, wInit, b.def.massKg );
			if ( b.jointIndex != rigid::kWorldBodySlot ) {
				if ( b.jointType == RagdollJointType::Hinge )
					world.hinge( b.jointIndex ).clearImpulses();
				else if ( b.jointType == RagdollJointType::ConeTwist )
					world.coneTwist( b.jointIndex ).clearImpulses();
			}
			++activeCount;
		}

		if ( hitBoneIdx < bones.size() && !bones[hitBoneIdx].detached ) {
			const auto& hitBone = bones[hitBoneIdx];
			world.applyImpulse( hitBone.bodySlot, knockdownImpulseNs, hitBone.currentPose.posCm );
		}

		updateJointMotorStrength( world );
		rep.enteredRagdoll = activeCount > 0;
		rep.activeRagdollBones = activeCount;
		return rep;
	}

	void updateJointMotorStrength( rigid::ParallelPhysicsWorld& world ) noexcept {
		const float gain = std::max( motorStrength, activeBalanceGain );
		for ( const auto& b : bones ) {
			if ( b.detached || b.jointIndex == rigid::kWorldBodySlot )
				continue;
			const auto& spec = b.def.joint;
			if ( b.jointType == RagdollJointType::Hinge ) {
				auto& hj = world.hinge( b.jointIndex );
				hj.motor.mode = gain > 1e-3f ? rigid::MotorMode::Position : rigid::MotorMode::Off;
				hj.motor.stiffness = spec.baseMotorStiffness * gain;
				hj.motor.damping = spec.baseMotorDamping * std::sqrt( std::max( gain, 0.05f ) );
				hj.motor.maxForceOrTorque = spec.baseMaxTorqueNm * gain;
			} else if ( b.jointType == RagdollJointType::ConeTwist ) {
				auto& cj = world.coneTwist( b.jointIndex );
				cj.enableMotor = gain > 1e-3f;
				cj.motorStiffness = spec.baseMotorStiffness * gain;
				cj.motorDamping = spec.baseMotorDamping * std::sqrt( std::max( gain, 0.05f ) );
				cj.maxMotorTorqueNm = spec.baseMaxTorqueNm * gain;
			}
		}
	}

	// Classify settled ragdoll resting orientation: prone (face-down) vs supine (face-up) + yaw heading.
	GetUpClassification classifyRestingOrientation( const rigid::ParallelPhysicsWorld& world ) const noexcept {
		GetUpClassification out{};
		if ( pelvisBoneIndex >= bones.size() )
			return out;
		const uint32_t slot = bones[pelvisBoneIndex].bodySlot;
		const V3 pelvisPos = world.storage().position( slot );
		const V4 pelvisRot = world.storage().rot[slot];
		const V3 worldUp{ 0.f, 0.f, 1.f };

		const V3 fwdW = collision::gjk_math::safeNormalize(
			collision::gjk_math::quatRotate( pelvisRot, pelvisForwardLocal ) );
		const V3 upW =
			collision::gjk_math::safeNormalize( collision::gjk_math::quatRotate( pelvisRot, pelvisUpLocal ) );

		// Standing: fwdW points horizontally, upW points +Z.
		// Prone (face-down): chest/pelvis forward points down (dot(fwdW, +Z) < 0).
		// Supine (face-up): chest/pelvis forward points up (dot(fwdW, +Z) >= 0).
		const bool isProne = simd_dot( fwdW, worldUp ) < 0.f;
		out.posture = isProne ? RestingPosture::Prone : RestingPosture::Supine;
		out.pelvisForwardWorld = fwdW;
		out.pelvisUpWorld = upW;
		out.rootPosCm = pelvisPos;

		// Derive horizontal get-up heading from spine axis projected on XY plane.
		V3 headingXY = isProne ? V3{ upW.x, upW.y, 0.f } : V3{ -upW.x, -upW.y, 0.f };
		if ( simd_length_squared( headingXY ) < 1e-4f )
			headingXY = V3{ fwdW.x, fwdW.y, 0.f };
		if ( simd_length_squared( headingXY ) < 1e-4f )
			headingXY = V3{ 1.f, 0.f, 0.f };
		out.worldYawRad = std::atan2( headingXY.y, headingXY.x );
		return out;
	}

	// Advance powered ragdoll decay, pull live transforms from physics, and detect settling.
	void step( rigid::ParallelPhysicsWorld& world, float dt ) noexcept {
		stepAdditiveRecoil( dt );

		// Keep detached part poses updated from dynamic simulation.
		for ( auto& b : bones ) {
			if ( b.detached ) {
				b.currentPose.posCm = world.storage().position( b.bodySlot );
				b.currentPose.rot = world.storage().rot[b.bodySlot];
			}
		}

		if ( state == RagdollState::PoweredRagdoll ) {
			motorStrength *= std::exp( -motorDecayRate * dt );
			if ( motorStrength < 1e-4f )
				motorStrength = 0.f;
			updateJointMotorStrength( world );

			float maxLin = 0.f;
			float maxAng = 0.f;
			for ( auto& b : bones ) {
				if ( b.detached )
					continue;
				b.currentPose.posCm = world.storage().position( b.bodySlot );
				b.currentPose.rot = world.storage().rot[b.bodySlot];
				maxLin = std::max( maxLin, simd_length( world.storage().velocity( b.bodySlot ) ) );
				maxAng = std::max( maxAng, simd_length( world.storage().angularVelocity( b.bodySlot ) ) );
			}

			if ( maxLin <= settleLinThresholdMps && maxAng <= settleAngThresholdRadS ) {
				settleTimerS += dt;
				if ( settleTimerS >= settleDurationRequiredS ) {
					state = RagdollState::Settled;
					classification = classifyRestingOrientation( world );
				}
			} else {
				settleTimerS = 0.f;
			}
		} else if ( state == RagdollState::Settled ) {
			if ( motorStrength > 0.f ) {
				motorStrength *= std::exp( -motorDecayRate * dt );
				if ( motorStrength < 1e-4f )
					motorStrength = 0.f;
				updateJointMotorStrength( world );
			}
			for ( auto& b : bones ) {
				if ( b.detached )
					continue;
				b.currentPose.posCm = world.storage().position( b.bodySlot );
				b.currentPose.rot = world.storage().rot[b.bodySlot];
			}
		} else if ( state == RagdollState::GettingUp ) {
			recoveryElapsedS += dt;
			if ( recoveryElapsedS >= recoveryDurationS ) {
				recoveryElapsedS = recoveryDurationS;
				state = RagdollState::Kinematic;
			}
		}
	}

	// Capture resting ragdoll transforms and begin smooth directional get-up recovery.
	RecoverStandReply beginRecovery( rigid::ParallelPhysicsWorld& world,
									 std::optional<float> blendDurationS = std::nullopt ) noexcept {
		RecoverStandReply rep{};
		if ( state != RagdollState::Settled && state != RagdollState::PoweredRagdoll )
			return rep;

		classification = classifyRestingOrientation( world );
		for ( auto& b : bones ) {
			if ( b.detached )
				continue;
			b.currentPose.posCm = world.storage().position( b.bodySlot );
			b.currentPose.rot = world.storage().rot[b.bodySlot];
			b.snapshotPose = b.currentPose;
			world.setBodyKinematic( b.bodySlot, b.currentPose.posCm, b.currentPose.rot );
			if ( b.jointIndex != rigid::kWorldBodySlot ) {
				if ( b.jointType == RagdollJointType::Hinge )
					world.hinge( b.jointIndex ).clearImpulses();
				else if ( b.jointType == RagdollJointType::ConeTwist )
					world.coneTwist( b.jointIndex ).clearImpulses();
			}
		}

		state = RagdollState::GettingUp;
		recoveryElapsedS = 0.f;
		recoveryDurationS = std::max( 0.05f, blendDurationS.value_or( settings.recoveryDurationS ) );

		rep.startedRecovery = true;
		rep.posture = classification.posture;
		rep.worldYawRad = classification.worldYawRad;
		return rep;
	}

	// Synthesize directional prone/supine get-up pose blended smoothly from resting snapshot
	// into the target standing pose aligned to `classification.worldYawRad`.
	float sampleRecoveryPose( std::span<const collision::Transform> targetLocalStandPoses, float groundZCm,
							  std::span<collision::Transform> outWorldPoses ) const noexcept {
		const float u = std::clamp( recoveryElapsedS / std::max( 1e-4f, recoveryDurationS ), 0.f, 1.f );
		// Hermite smoothstep for graceful acceleration/deceleration during stand-up.
		const float alpha = u * u * ( 3.f - 2.f * u );
		// Intermediate push-up / roll-lift arc peaks mid-recovery (different lift profile for prone vs supine).
		const float liftArc = std::sin( std::numbers::pi_v<float> * u );
		const float midRollPitch =
			( classification.posture == RestingPosture::Prone ) ? ( 0.35f * liftArc ) : ( -0.45f * liftArc );

		const V4 yawRot = simd_quaternion( classification.worldYawRad, V3{ 0.f, 0.f, 1.f } ).vector;
		const V3 standOrigin{ classification.rootPosCm.x, classification.rootPosCm.y, groundZCm };
		const collision::Transform standRoot{ standOrigin, yawRot };

		const size_t n =
			std::min( bones.size(), std::min( targetLocalStandPoses.size(), outWorldPoses.size() ) );
		for ( size_t i = 0; i < n; ++i ) {
			const auto& b = bones[i];
			if ( b.detached ) {
				outWorldPoses[i] = b.currentPose;
				continue;
			}
			const collision::Transform goalWorld = standRoot.compose( targetLocalStandPoses[i] );
			V3 blendedPos = b.snapshotPose.posCm + alpha * ( goalWorld.posCm - b.snapshotPose.posCm );
			// Add gentle mid-recovery chest/pelvis clearance arc so limbs never drag through floor.
			blendedPos.z += ( i == pelvisBoneIndex ? 8.f : 4.f ) * liftArc * ( 1.f - alpha );
			V4 blendedRot = collision::gjk_math::quatSlerp( b.snapshotPose.rot, goalWorld.rot, alpha );
			if ( i == pelvisBoneIndex && std::abs( midRollPitch ) > 1e-4f ) {
				const V3 rightAxis = collision::gjk_math::quatRotate( yawRot, V3{ 0.f, 1.f, 0.f } );
				blendedRot = collision::rotate( blendedRot, midRollPitch * rightAxis );
			}
			outWorldPoses[i] = { blendedPos, blendedRot };
		}
		return alpha;
	}
};

// ============================================================================
// ArticulatedRigSystem + ECS Components (TraitsList + Messages)
// ============================================================================

class ArticulatedRigSystem {
	std::vector<ArticulatedRig> rigs;
	std::vector<MemberDetachedEvent> detachedEvents;

public:
	uint32_t createRig( rigid::ParallelPhysicsWorld& world, ecs::Entity owner, std::span<const BoneDef> defs,
						std::span<const collision::Transform> initialPoses,
						const ArticulatedRagdollConfig& config = {} ) {
		const uint32_t id = uint32_t( rigs.size() );
		rigs.emplace_back();
		auto& r = rigs.back();
		r.rigId = id;
		r.ownerEntity = owner;
		r.build( world, defs, initialPoses, config );
		return id;
	}

	ArticulatedRig* findRig( uint32_t rigId ) noexcept { return rigId < rigs.size() ? &rigs[rigId] : nullptr; }
	const ArticulatedRig* findRig( uint32_t rigId ) const noexcept {
		return rigId < rigs.size() ? &rigs[rigId] : nullptr;
	}

	std::span<const MemberDetachedEvent> detachedEventsThisStep() const noexcept { return detachedEvents; }
	void clearStepEvents() noexcept { detachedEvents.clear(); }

	void pushDetachedEvent( const MemberDetachedEvent& e ) { detachedEvents.push_back( e ); }

	std::vector<MemberDetachedEvent>& eventSink() noexcept { return detachedEvents; }

	void stepAll( rigid::ParallelPhysicsWorld& world, float dt ) noexcept {
		for ( auto& r : rigs )
			r.step( world, dt );
	}
};

struct ArticulatedBodyComponent {
	using Traits = ecs::TraitsList<ArticulatedTrait, RagdollTrait>;
	using Handles = ecs::Messages<PartDamageMsg, DetachPartMsg, HitImpulseMsg, KnockdownMsg, RecoverStandMsg>;

	uint32_t rigId = 0;

	auto receive( const PartDamageMsg& msg, const PartDamageReply& prior ) const {
		return fx::defer<PartDamageReply, ArticulatedError,
						 ArticulatedServices>( [id = rigId, msg, prior]( const ArticulatedServices& svc ) {
			if ( !svc.system || !svc.physics )
				return fx::Result<PartDamageReply, ArticulatedError>::failure( ArticulatedError::InvalidRig );
			auto* rig = svc.system->findRig( id );
			if ( !rig )
				return fx::Result<PartDamageReply, ArticulatedError>::failure( ArticulatedError::InvalidRig );
			if ( msg.partIndex >= rig->parts.size() )
				return fx::Result<PartDamageReply, ArticulatedError>::failure( ArticulatedError::InvalidPart );
			auto& part = rig->parts[msg.partIndex];
			PartDamageReply rep = prior;
			rep.handlersVisited += 1;
			if ( part.detached ) {
				rep.remainingHealth = 0.f;
				rep.detachedBodyId = part.dynamicBodyId;
				rep.spawnedEntity = part.spawnedEntity;
				return fx::Result<PartDamageReply, ArticulatedError>::success( rep );
			}
			part.health = std::max( 0.f, part.health - std::max( 0.f, msg.damage ) );
			rep.remainingHealth = part.health;
			// Always apply localized additive recoil on non-lethal hits.
			if ( part.health > 0.f ) {
				rig->applyHitImpulse( part.boneIndex, msg.worldImpulseNs, msg.worldHitPointCm );
			} else {
				const auto det = rig->detachPart( *svc.physics, svc.registry, msg.partIndex, msg.worldImpulseNs,
												  &svc.system->eventSink() );
				rep.detachedNow = det.detached;
				rep.detachedBodyId = det.detachedBodyId;
				rep.spawnedEntity = det.spawnedEntity;
			}
			return fx::Result<PartDamageReply, ArticulatedError>::success( rep );
		} );
	}

	auto receive( const DetachPartMsg& msg, const DetachPartReply& prior ) const {
		return fx::defer<DetachPartReply, ArticulatedError,
						 ArticulatedServices>( [id = rigId, msg, prior]( const ArticulatedServices& svc ) {
			(void)prior;
			if ( !svc.system || !svc.physics )
				return fx::Result<DetachPartReply, ArticulatedError>::failure( ArticulatedError::InvalidRig );
			auto* rig = svc.system->findRig( id );
			if ( !rig )
				return fx::Result<DetachPartReply, ArticulatedError>::failure( ArticulatedError::InvalidRig );
			if ( msg.partIndex >= rig->parts.size() )
				return fx::Result<DetachPartReply, ArticulatedError>::failure( ArticulatedError::InvalidPart );
			if ( rig->parts[msg.partIndex].detached )
				return fx::Result<DetachPartReply, ArticulatedError>::failure(
					ArticulatedError::AlreadyDetached );
			const auto det = rig->detachPart( *svc.physics, svc.registry, msg.partIndex, msg.extraImpulseNs,
											  &svc.system->eventSink() );
			return fx::Result<DetachPartReply, ArticulatedError>::success( det );
		} );
	}

	auto receive( const HitImpulseMsg& msg, const HitImpulseReply& prior ) const {
		return fx::defer<HitImpulseReply, ArticulatedError, ArticulatedServices>(
			[id = rigId, msg, prior]( const ArticulatedServices& svc ) {
				(void)prior;
				if ( !svc.system )
					return fx::Result<HitImpulseReply, ArticulatedError>::failure(
						ArticulatedError::InvalidRig );
				auto* rig = svc.system->findRig( id );
				if ( !rig )
					return fx::Result<HitImpulseReply, ArticulatedError>::failure(
						ArticulatedError::InvalidRig );
				return fx::Result<HitImpulseReply, ArticulatedError>::success(
					rig->applyHitImpulse( msg.boneIndex, msg.worldImpulseNs, msg.worldHitPointCm ) );
			} );
	}

	auto receive( const KnockdownMsg& msg, const KnockdownReply& prior ) const {
		return fx::defer<KnockdownReply, ArticulatedError, ArticulatedServices>(
			[id = rigId, msg, prior]( const ArticulatedServices& svc ) {
				(void)prior;
				if ( !svc.system || !svc.physics )
					return fx::Result<KnockdownReply, ArticulatedError>::failure(
						ArticulatedError::InvalidRig );
				auto* rig = svc.system->findRig( id );
				if ( !rig )
					return fx::Result<KnockdownReply, ArticulatedError>::failure(
						ArticulatedError::InvalidRig );
				return fx::Result<KnockdownReply, ArticulatedError>::success(
					rig->triggerKnockdown( *svc.physics, msg.hitBoneIndex, msg.knockdownImpulseNs,
										   msg.initialMotorStrength, msg.motorDecayRate ) );
			} );
	}

	auto receive( const RecoverStandMsg& msg, const RecoverStandReply& prior ) const {
		return fx::defer<RecoverStandReply, ArticulatedError, ArticulatedServices>(
			[id = rigId, msg, prior]( const ArticulatedServices& svc ) {
				(void)prior;
				if ( !svc.system || !svc.physics )
					return fx::Result<RecoverStandReply, ArticulatedError>::failure(
						ArticulatedError::InvalidRig );
				auto* rig = svc.system->findRig( id );
				if ( !rig )
					return fx::Result<RecoverStandReply, ArticulatedError>::failure(
						ArticulatedError::InvalidRig );
				const auto r = rig->beginRecovery( *svc.physics, msg.blendDurationS );
				if ( !r.startedRecovery )
					return fx::Result<RecoverStandReply, ArticulatedError>::failure(
						ArticulatedError::InvalidState );
				return fx::Result<RecoverStandReply, ArticulatedError>::success( r );
			} );
	}
};

// Optional per-part ECS component for entities representing individual detachable armor/plates/limbs.
struct DetachablePartComponent {
	using Traits = ecs::TraitsList<DetachableTrait>;
	using Handles = ecs::Messages<PartDamageMsg, DetachPartMsg>;

	uint32_t rigId = 0;
	uint32_t partIndex = 0;
	float armorMultiplier = 1.f;

	auto receive( const PartDamageMsg& msg, const PartDamageReply& prior ) const {
		return fx::defer<PartDamageReply, ArticulatedError, ArticulatedServices>(
			[id = rigId, pIdx = partIndex, mult = armorMultiplier, msg,
			 prior]( const ArticulatedServices& svc ) {
				if ( msg.partIndex != pIdx )
					return fx::Result<PartDamageReply, ArticulatedError>::success( prior );
				if ( !svc.system || !svc.physics )
					return fx::Result<PartDamageReply, ArticulatedError>::failure(
						ArticulatedError::InvalidRig );
				auto* rig = svc.system->findRig( id );
				if ( !rig || pIdx >= rig->parts.size() )
					return fx::Result<PartDamageReply, ArticulatedError>::failure(
						ArticulatedError::InvalidPart );
				// If ArticulatedBodyComponent already processed damage on this entity, just increment visitor
				// count; otherwise apply damage directly (supports standalone detachable sub-entities!).
				PartDamageReply rep = prior;
				if ( prior.handlersVisited == 0 ) {
					auto& part = rig->parts[pIdx];
					part.health = std::max( 0.f, part.health - std::max( 0.f, msg.damage * mult ) );
					rep.remainingHealth = part.health;
					if ( part.health <= 0.f && !part.detached ) {
						const auto det = rig->detachPart( *svc.physics, svc.registry, pIdx, msg.worldImpulseNs,
														  &svc.system->eventSink() );
						rep.detachedNow = det.detached;
						rep.detachedBodyId = det.detachedBodyId;
						rep.spawnedEntity = det.spawnedEntity;
					}
				}
				rep.handlersVisited += 1;
				return fx::Result<PartDamageReply, ArticulatedError>::success( rep );
			} );
	}

	auto receive( const DetachPartMsg& msg, const DetachPartReply& prior ) const {
		return fx::defer<DetachPartReply, ArticulatedError, ArticulatedServices>(
			[id = rigId, pIdx = partIndex, msg, prior]( const ArticulatedServices& svc ) {
				if ( prior.detached || msg.partIndex != pIdx )
					return fx::Result<DetachPartReply, ArticulatedError>::success( prior );
				if ( !svc.system || !svc.physics )
					return fx::Result<DetachPartReply, ArticulatedError>::failure(
						ArticulatedError::InvalidRig );
				auto* rig = svc.system->findRig( id );
				if ( !rig || pIdx >= rig->parts.size() )
					return fx::Result<DetachPartReply, ArticulatedError>::failure(
						ArticulatedError::InvalidPart );
				return fx::Result<DetachPartReply, ArticulatedError>::success( rig->detachPart(
					*svc.physics, svc.registry, pIdx, msg.extraImpulseNs, &svc.system->eventSink() ) );
			} );
	}
};

} // namespace engine::physics::ragdoll
