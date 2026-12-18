// Physics: bodies that are knocked down, hit and get up again.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp"

#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

using namespace engine::physics;
using namespace engine::physics::ragdoll;
using collision::ConvexShape;
using collision::Transform;
using orra::bench::Solids;

namespace {

// A plain figure of eleven boxes that stands 1.8 m tall and weighs 75 kg, +X forward: pelvis, chest and head, and
// two of each of upper arm, forearm, thigh and shin.
struct Bone {
	int parent = -1;
	V3 halfCm{}, centreCm{};
	// Where it hangs from its parent, when standing.
	V3 jointCm{};
	float massKg = 0.f;
	RagdollJointType joint = RagdollJointType::ConeTwist;
	// How far a hinge turns each way.
	float minAngleRad = 0.f, maxAngleRad = 0.f;
};

[[nodiscard]] const std::vector<Bone>& figure() {
	static const std::vector<Bone> bones = [] {
		std::vector<Bone> out{
			{ -1, { 10.f, 16.f, 9.f }, { 0.f, 0.f, 97.f }, {}, 12.f },
			{ 0, { 11.f, 18.f, 22.f }, { 0.f, 0.f, 130.f }, { 0.f, 0.f, 107.f }, 28.f },
			{ 1, { 9.f, 8.f, 11.f }, { 0.f, 0.f, 168.f }, { 0.f, 0.f, 155.f }, 5.f },
		};
		for ( const float side : { 1.f, -1.f } ) {
			out.push_back( { 1, { 4.5f, 4.5f, 14.f }, { 0.f, side * 23.5f, 134.f }, { 0.f, side * 23.5f, 148.f }, 2.2f } );
			out.push_back( { int( out.size() ) - 1, { 3.8f, 3.8f, 15.f }, { 0.f, side * 23.5f, 104.f },
							 { 0.f, side * 23.5f, 119.f }, 1.8f, RagdollJointType::Hinge, -2.3f, .05f } );
		}
		for ( const float side : { 1.f, -1.f } ) {
			out.push_back( { 0, { 7.f, 7.f, 20.f }, { 0.f, side * 9.f, 67.f }, { 0.f, side * 9.f, 88.f }, 8.f } );
			out.push_back( { int( out.size() ) - 1, { 5.f, 5.f, 22.f }, { 0.f, side * 9.f, 24.f }, { 0.f, side * 9.f, 46.f },
							 3.5f, RagdollJointType::Hinge, -.05f, 2.3f } );
		}
		return out;
	}();
	return bones;
}

// The ground it stands on and falls to.
constexpr V3 groundHalfCm{ 2000.f, 2000.f, 20.f }, groundCm{ 0.f, 0.f, -20.f };

[[nodiscard]] std::vector<Transform> standing() {
	std::vector<Transform> out;
	for ( const Bone& bone : figure() )
		out.push_back( { bone.centreCm, rigid::identity } );
	return out;
}

[[nodiscard]] std::vector<BoneDef> defined() {
	std::vector<BoneDef> out;
	for ( const Bone& bone : figure() ) {
		BoneDef& def = out.emplace_back();
		def.boneIndex = uint32_t( out.size() ) - 1;
		def.parentBone = bone.parent;
		def.shape = ConvexShape::makeBox( bone.halfCm );
		def.massKg = bone.massKg;
		if ( bone.parent < 0 ) {
			def.joint.type = RagdollJointType::None;
			continue;
		}
		def.joint.type = bone.joint;
		def.joint.localAnchorParentCm = bone.jointCm - figure()[size_t( bone.parent )].centreCm;
		def.joint.localAnchorChildCm = bone.jointCm - bone.centreCm;
		if ( bone.joint == RagdollJointType::Hinge ) {
			def.joint.minAngleRad = bone.minAngleRad;
			def.joint.maxAngleRad = bone.maxAngleRad;
		}
	}
	return out;
}

// What is done to it, and when: knocked down when the one switch goes on, told to get up when the other does.
struct Fall {
	bool knockDown = false, getUp = false;
	// On the chest, with the speed the body already had.
	V3 knockdownImpulseNs{ 90.f, 0.f, 0.f };
	V3 rootVelMps{};
	float initialMotorStrength = 1.f;
};

struct Fallen {
	rigid::ParallelPhysicsWorld world;
	ArticulatedRig rig;
	std::vector<Transform> stand = standing(), pose = standing();
};

struct FallState {
	RagdollState state{};
	RestingPosture posture{};
	float motorStrength = 0.f, settleTimerS = 0.f, recovery01 = 0.f;
	V3 pelvisCm{}, headCm{};
	float worldYawRad = 0.f;
};

// A blow to one bone, and what its parents feel of it. The head is the second from the pelvis.
struct Blow {
	enum class Where { Pelvis, Chest, Head, LeftUpperArm, LeftForearm } bone = Where::Head;
	V3 worldImpulseNs{ -6.f, 4.f, 0.f };
	// How far from the middle of the bone it lands.
	V3 offsetCm{ 9.f, 0.f, 4.f };
};

struct Struck {
	ArticulatedRig rig;
	HitImpulseReply reply{};
	uint32_t bone = 0;
};

// What the hit said it would come to, and what the struck bone and its parent are turned and moved by.
struct Recoil {
	float peakRecoilRad = 0.f;
	int affectedBones = 0;
	V3 rotOffsetRad{}, posOffsetCm{};
	V3 parentRotOffsetRad{}, parentPosOffsetCm{};
};

const orra::bench::Bound ragdolls{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp", "Powered ragdoll knockdown, settling and get-up" )
		.also( "OrraMetal/Engine/Physics/Rigid/ParallelSolver.hpp" )
		.config<ArticulatedRagdollConfig>()
		.input<Fall>()
		.limit( "knockdownImpulseNs", -600., 600. )
		.limit( "rootVelMps", -10., 10. )
		.limit( "initialMotorStrength", 0., 1. )
		.make( []( const ArticulatedRagdollConfig& config ) {
			auto made = std::make_unique<Fallen>();
			(void)made->world.addBody( ConvexShape::makeBox( groundHalfCm ), groundCm, rigid::identity, 1000.f, true, false,
									   .85f, 0.f );
			made->rig.build( made->world, defined(), made->stand, config );
			return made;
		} )
		.step( []( Fallen& made, const Fall& in, float dt ) {
			ArticulatedRig& rig = made.rig;
			if ( rig.state == RagdollState::Kinematic && !in.getUp )
				rig.syncKinematicFromAnimation( made.world, made.stand[0].posCm, rigid::identity, in.rootVelMps, {}, made.stand,
												0.f );
			if ( in.knockDown && !in.getUp && rig.state == RagdollState::Kinematic )
				(void)rig.triggerKnockdown( made.world, 1, in.knockdownImpulseNs, in.initialMotorStrength );
			if ( in.getUp && ( rig.state == RagdollState::Settled || rig.state == RagdollState::PoweredRagdoll ) )
				(void)rig.beginRecovery( made.world );
			rigid::ParallelSolverConfig solver{};
			solver.linearDamping = .8f;
			solver.angularDamping = 1.2f;
			solver.enableSleeping = false;
			made.world.step( dt, rigid::earth, solver );
			rig.step( made.world, dt );
		} )
		.answer( []( const Fallen& made, const Fall& in ) {
			const ArticulatedRig& rig = made.rig;
			FallState out{ rig.state, rig.classification.posture, rig.motorStrength, rig.settleTimerS };
			out.worldYawRad = rig.classification.worldYawRad;
			std::vector<Transform> pose( rig.bones.size() );
			if ( in.getUp )
				out.recovery01 = rig.sampleRecoveryPose( made.stand, 0.f, pose );
			else
				for ( size_t i = 0; i < pose.size(); ++i )
					pose[i] = rig.bones[i].currentPose;
			out.pelvisCm = pose[0].posCm;
			out.headCm = pose[2].posCm;
			return out;
		} )
		.figure( []( const Fallen& made, const Fall& in ) {
			std::vector<Transform> pose( made.rig.bones.size() );
			if ( in.getUp )
				(void)made.rig.sampleRecoveryPose( made.stand, 0.f, pose );
			else
				for ( size_t i = 0; i < pose.size(); ++i )
					pose[i] = made.rig.bones[i].currentPose;
			Solids out;
			out.box( groundCm, groundHalfCm, rigid::identity, false );
			for ( size_t i = 0; i < pose.size(); ++i )
				out.box( pose[i].posCm, figure()[i].halfCm, pose[i].rot );
			return out;
		} )
		.over( "knockDown", { { 0., 0. }, { .5, 1. } } )
		.over( "getUp", { { 0., 0. }, { 5., 1. } } )
		.during( 6., 120. );

	bind.at( "OrraMetal/Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp", "Additive hit recoil along the parent chain", "Recoil" )
		.config<ArticulatedRagdollConfig>()
		.input<Blow>()
		.limit( "worldImpulseNs", -100., 100. )
		.limit( "offsetCm", -30., 30. )
		.make( []( const ArticulatedRagdollConfig& config, const Blow& in ) {
			auto made = std::make_unique<Struck>();
			made->rig.initializeRecoil( defined(), standing(), config );
			made->bone = uint32_t( in.bone );
			made->reply = made->rig.applyHitImpulse( made->bone, in.worldImpulseNs,
													 made->rig.bones[made->bone].currentPose.posCm + in.offsetCm );
			return made;
		} )
		.step( []( Struck& made, float dt ) { made.rig.stepAdditiveRecoil( dt ); } )
		.answer( []( const Struck& made ) {
			const AdditiveRecoilState& hit = made.rig.bones[made.bone].recoil;
			const int parent = made.rig.bones[made.bone].def.parentBone;
			Recoil out{ made.reply.peakRecoilRad, made.reply.affectedBones, hit.rotOffsetRad, hit.posOffsetCm };
			if ( parent >= 0 ) {
				const AdditiveRecoilState& next = made.rig.bones[size_t( parent )].recoil;
				out.parentRotOffsetRad = next.rotOffsetRad;
				out.parentPosOffsetCm = next.posOffsetCm;
			}
			return out;
		} )
		.during( 1., 240. );
} };

} // namespace
