// Rigging: what moves a skeleton after its animation, and how a motion gets from one body to another.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Rigging/ControlRig.hpp"
#include "Engine/Rigging/RbfCorrectives.hpp"
#include "Engine/Rigging/Retargeter.hpp"

#include <array>
#include <cmath>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

using namespace engine::rigging;
using namespace engine::animation;
using orra::bench::Figure;
using orra::bench::Moment;
using orra::bench::Point;
namespace fx = engine::fx;

namespace {

constexpr float pi = std::numbers::pi_v<float>;
constexpr simd_float3 xAxis{ 1.f, 0.f, 0.f }, yAxis{ 0.f, 1.f, 0.f }, zAxis{ 0.f, 0.f, 1.f };

[[nodiscard]] constexpr float radians( float degrees ) { return degrees * pi / 180.f; }

struct Joint {
	int16_t parent;
	simd_float3 posCm;
};

[[nodiscard]] SkeletonData skeletonOf( std::span<const Joint> joints ) {
	SkeletonData out;
	for ( const Joint& joint : joints ) {
		out.parentIndex.push_back( joint.parent );
		out.bindPos.push_back( joint.posCm );
		out.bindRot.push_back( Quat::identity() );
		out.bindScale.push_back( simd_float3{ 1.f, 1.f, 1.f } );
	}
	out.computeInverseBindPose();
	return out;
}

// --- Secondary motion ------------------------------------------------------------------------------------

// The rig of the engine's test: a chest that breathes and turns, a hydraulic piston, a pendant on a spring and a
// forearm that takes half of the wrist's twist.
enum Part : uint16_t { Root, Chest, Anchor, Cylinder, Rod, Pendant, Wrist, Forearm };
constexpr Joint mechanism[] = { { -1, {} },				  { 0, { 0.f, 0.f, 100.f } }, { 1, { 30.f, 0.f, 20.f } },
								{ 1, { 0.f, 0.f, 20.f } }, { 3, { 15.f, 0.f, 0.f } },  { 1, { 0.f, 10.f, 15.f } },
								{ 1, { 0.f, 25.f, 0.f } }, { 1, { 0.f, 12.f, 0.f } } };
constexpr simd_float3 pendantTipCm{ 0.f, 0.f, -12.f };

struct Drive {
	float rootXCm = 0.f, pistonAnchorXCm = 30.f;
	float wristTwistDeg = 0.f, spineYawDeg = 0.f;
	float breathPhaseRad = 0.f, exertion01 = .5f;
};

// Each part's own answer to what drives it.
struct Secondary {
	simd_float3 pendantTipCm{};
	float rodExtensionCm = 0.f, forearmTwistRad = 0.f, chestYawRad = 0.f;
	simd_float3 chestPosCm{};
};

struct Tape {
	uint32_t instructions = 0, scalarRegisters = 0, springSlots = 0;
	uint64_t memoryBytes = 0;
};

struct Mechanism {
	SkeletonData skeleton = skeletonOf( mechanism );
	CompiledControlRig rig;
	ControlRigInstance instance;
	PoseBuffer pose;
};

[[nodiscard]] simd_float3 tipOf( const PoseBuffer& pose ) {
	return pose.modelPos( Pendant ) + quatRotate( pose.modelRot( Pendant ), pendantTipCm );
}

// --- Pose-space correctives ------------------------------------------------------------------------------

// An upper arm that lies along Y, from where it hangs in the bind pose.
struct Shoulder {
	float raiseDeg = 45.f, forwardDeg = 0.f, twistDeg = 0.f;
};

struct Correctives {
	float up90 = 0.f, forward90 = 0.f, back45 = 0.f, twist60 = 0.f;
};

struct Solver {
	uint32_t poses = 0, targets = 0, drivers = 0;
	uint64_t memoryBytes = 0;
};

// The five sculpted poses of the engine's test and the one corrective each of them is for.
[[nodiscard]] fx::Result<RbfCorrectiveSolver, RbfError> shoulderSolver( const RbfCorrectivesConfig& config ) {
	const std::vector<RbfDriverBone> drivers = { { 13, 1.f, yAxis } };
	const std::vector<std::string> targets = { "shld_up_90", "shld_fwd_90", "shld_back_45", "shld_twist_60" };
	const std::vector<RbfPoseSample> poses = {
		{ "rest", { Quat::identity() }, { 0.f, 0.f, 0.f, 0.f } },
		{ "up_90", { quatFromAxisAngle( xAxis, radians( 90.f ) ) }, { 1.f, 0.f, 0.f, 0.f } },
		{ "fwd_90", { quatFromAxisAngle( zAxis, radians( 90.f ) ) }, { 0.f, 1.f, 0.f, 0.f } },
		{ "back_45", { quatFromAxisAngle( zAxis, radians( -45.f ) ) }, { 0.f, 0.f, 1.f, 0.f } },
		{ "twist_60", { quatFromAxisAngle( yAxis, radians( 60.f ) ) }, { 0.f, 0.f, 0.f, 1.f } },
	};
	return RbfCorrectiveSolver::build( drivers, targets, poses, config );
}

// --- From one body to another ----------------------------------------------------------------------------

enum Bone : uint32_t {
	Pelvis, Spine0, Spine1, UpperChest, Neck, Head, LeftHip, LeftKnee, LeftFoot, RightHip, RightKnee, RightFoot,
	LeftClavicle, LeftShoulder, LeftElbow, LeftTwist, LeftHand, RightClavicle, RightShoulder, RightElbow, RightHand
};

// The humanoid of the engine's rigging test, arms out to the sides. Its legs may be longer or shorter.
[[nodiscard]] SkeletonData humanoid( float scale, float legScale ) {
	static constexpr Joint joints[] = {
		{ -1, { 0.f, 0.f, 96.f } },	 { 0, { 0.f, 0.f, 16.f } },	  { 1, { 0.f, 0.f, 18.f } },   { 2, { 0.f, 0.f, 18.f } },
		{ 3, { 0.f, 0.f, 10.f } },	 { 4, { 0.f, 0.f, 14.f } },	  { 0, { 0.f, 10.f, -4.f } },  { 6, { 0.f, 0.f, -44.f } },
		{ 7, { 0.f, 0.f, -48.f } },	 { 0, { 0.f, -10.f, -4.f } }, { 9, { 0.f, 0.f, -44.f } },  { 10, { 0.f, 0.f, -48.f } },
		{ 3, { 0.f, 6.f, 12.f } },	 { 12, { 0.f, 14.f, 0.f } },  { 13, { 0.f, 28.f, 0.f } },  { 14, { 0.f, 14.f, 0.f } },
		{ 15, { 0.f, 14.f, 0.f } },	 { 3, { 0.f, -6.f, 12.f } },  { 17, { 0.f, -14.f, 0.f } }, { 18, { 0.f, -28.f, 0.f } },
		{ 19, { 0.f, -28.f, 0.f } },
	};
	std::vector<Joint> sized( std::begin( joints ), std::end( joints ) );
	for ( Joint& joint : sized )
		joint.posCm *= scale;
	// The pelvis stands as high as the legs are long.
	sized[Pelvis].posCm.z += 92.f * scale * ( legScale - 1.f );
	for ( const uint32_t bone : { LeftKnee, LeftFoot, RightKnee, RightFoot } )
		sized[bone].posCm *= legScale;
	return skeletonOf( sized );
}

struct Body {
	float targetScale = 1.35f, legScale = 1.f;
};

struct Walking {
	float cadenceHz = 1.f, strideDeg = 24.f;
	// Something for the right hand to hold on to, in the target's world.
	bool holdRail = false;
	simd_float3 railPosCm{ 44.f, -30.f, 165.f };
};

struct Retargeted : RetargetFrameStats {
	float sourceLeftFootZCm = 0.f, leftFootZCm = 0.f, sourcePelvisZCm = 0.f, pelvisZCm = 0.f;
	simd_float3 rightHandPosCm{};
};

struct Retargeting {
	SkeletonData source = humanoid( 1.f, 1.f ), target;
	AnimationRetargeter retargeter;
	RetargetWorkspace workspace;
	PoseBuffer from, to;

	Retargeting( const RetargeterConfig& config, const Body& body )
		: target( humanoid( body.targetScale, body.legScale ) ), retargeter( config ) {
		from.resize( source.boneCount() );
		to.resize( target.boneCount() );
	}

	[[nodiscard]] fx::Result<fx::Unit, RetargetError> begin() {
		std::vector<BoneChainMapping> chains = {
			{ SemanticChainKind::Pelvis, { Pelvis }, { Pelvis }, false, false },
			{ SemanticChainKind::Spine, { Spine0, Spine1, UpperChest }, { Spine0, Spine1, UpperChest }, false, false },
			{ SemanticChainKind::NeckHead, { Neck, Head }, { Neck, Head }, false, false },
			{ SemanticChainKind::LeftLeg, { LeftHip, LeftKnee, LeftFoot }, { LeftHip, LeftKnee, LeftFoot }, true, true },
			{ SemanticChainKind::RightLeg, { RightHip, RightKnee, RightFoot }, { RightHip, RightKnee, RightFoot }, true, true },
			{ SemanticChainKind::LeftArm, { LeftShoulder, LeftElbow, LeftHand }, { LeftShoulder, LeftElbow, LeftHand }, true, false },
			{ SemanticChainKind::RightArm, { RightShoulder, RightElbow, RightHand }, { RightShoulder, RightElbow, RightHand }, true,
			  false },
		};
		const auto ready = retargeter.initialize( source, target, Pelvis, Pelvis, chains, workspace );
		// Knees and elbows bend one way.
		const auto hinge = [&]( uint32_t bone, simd_float3 axis, float least, float most ) {
			JointConstraint joint;
			joint.boneIndex = bone;
			joint.kind = JointKind::Hinge;
			joint.primaryAxis = axis;
			joint.hingeMinRad = least;
			joint.hingeMaxRad = most;
			workspace.ikWorkspace.setConstraint( joint );
		};
		for ( const uint32_t knee : { LeftKnee, RightKnee } )
			hinge( knee, yAxis, 0.f, 2.4f );
		hinge( LeftElbow, zAxis, -2.45f, 0.f );
		hinge( RightElbow, zAxis, 0.f, 2.45f );
		return ready;
	}

	// A walk on the spot for the source: the pelvis sinks by what the standing leg leans, so that its foot stays down.
	void walk( const Walking& in, double seconds ) {
		const float phase = float( 2. * std::numbers::pi * in.cadenceHz * seconds ), stride = radians( in.strideDeg );
		const float left = stride * std::sin( phase ), right = -left;
		from.setBindPose( source );
		from.setLocal( Pelvis, { 0.f, 0.f, 96.f - 92.f * ( 1.f - std::cos( left ) ) }, Quat::identity() );
		const auto leg = [&]( uint32_t hip, float swing, float lift ) {
			const float bend = 2.4f * stride * std::max( 0.f, lift );
			from.setLocal( hip, source.bindPos[hip], quatFromAxisAngle( yAxis, swing - .5f * bend ) );
			from.setLocal( hip + 1, source.bindPos[hip + 1], quatFromAxisAngle( yAxis, bend ) );
		};
		leg( LeftHip, left, -std::cos( phase ) );
		leg( RightHip, right, std::cos( phase ) );
		const auto arm = [&]( uint32_t shoulder, float down, float swing ) {
			from.setLocal( shoulder, source.bindPos[shoulder],
						   quatNormalize( quatMul( quatFromAxisAngle( yAxis, swing ), quatFromAxisAngle( xAxis, down ) ) ) );
		};
		arm( LeftShoulder, radians( -80.f ), right );
		arm( RightShoulder, radians( 80.f ), left );
		computeModelSpaceFK( source, from );
	}

	[[nodiscard]] fx::Result<Retargeted, RetargetError> step( const Walking& in, const Moment& now ) {
		using Told = fx::Result<Retargeted, RetargetError>;
		walk( in, now.seconds );
		RetargetFrameHints hints;
		hints.rightHandPin.active = hints.rightHandPin.useWorldTarget = in.holdRail;
		hints.rightHandPin.worldTargetPos = in.railPosCm;
		const auto done = retargeter.retargetFrame( from, to, workspace, hints );
		if ( !done )
			return Told::failure( done.error() );
		Retargeted out{ done.value() };
		out.sourceLeftFootZCm = from.modelPos( LeftFoot ).z;
		out.leftFootZCm = to.modelPos( LeftFoot ).z;
		out.sourcePelvisZCm = from.modelPos( Pelvis ).z;
		out.pelvisZCm = to.modelPos( Pelvis ).z;
		out.rightHandPosCm = to.modelPos( RightHand );
		return Told::success( out );
	}
};

// From the side, X to the right and Z up.
void drawBody( Figure& figure, const PoseBuffer& pose, float xCm ) {
	struct Limb {
		std::string_view tone, name;
		std::vector<uint32_t> bones;
	};
	static const std::vector<Limb> limbs = {
		{ "solid", "Spine", { Pelvis, Spine0, Spine1, UpperChest, Neck, Head } },
		{ "first", "Left leg", { Pelvis, LeftHip, LeftKnee, LeftFoot } },
		{ "second", "Right leg", { Pelvis, RightHip, RightKnee, RightFoot } },
		{ "first", "Left arm", { UpperChest, LeftClavicle, LeftShoulder, LeftElbow, LeftHand } },
		{ "second", "Right arm", { UpperChest, RightClavicle, RightShoulder, RightElbow, RightHand } },
	};
	for ( const Limb& limb : limbs ) {
		std::vector<Point> points;
		for ( const uint32_t bone : limb.bones )
			points.push_back( { pose.modelPos( bone ).x + xCm, pose.modelPos( bone ).z } );
		figure.line( limb.tone, points, limb.name );
	}
}

// --- The bindings ----------------------------------------------------------------------------------------

const orra::bench::Bound rigging{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Rigging/ControlRig.hpp", "Spring pendant, piston, twist and breathing on one tape" )
		.config<ControlRigConfig>()
		.input<Drive>()
		.limit( "pistonAnchorXCm", 1., 80. )
		.limit( "wristTwistDeg", -170., 170. )
		.limit( "spineYawDeg", -90., 90. )
		.make( []( const ControlRigConfig& config ) -> fx::Result<std::unique_ptr<Mechanism>, ControlRigError> {
			using Made = fx::Result<std::unique_ptr<Mechanism>, ControlRigError>;
			auto made = std::make_unique<Mechanism>();
			ControlRigBuilder builder( config );
			const uint16_t phase = builder.addScalarInput( "breathPhase" ), exertion = builder.addScalarInput( "exertion", .5f );
			const uint16_t yaw = builder.addScalarInput( "spineYaw" );
			builder.addTorsionBone( Chest, yaw, zAxis, 1.f, .5f )
				.addBreathingRibs( Chest, phase, exertion, { 1.f, 0.f, .35f }, .8f, .04f )
				.addHydraulicPiston( Cylinder, Rod, Anchor, xAxis, 5.f, 40.f )
				// Without a stiffness of its own the pendant takes the config's.
				.addSpringBone( Pendant, -1.f, -1.f, .2f, .8f, pendantTipCm )
				.addTwistDistribution( Forearm, Wrist, .5f, yAxis );
			auto compiled = builder.compile( made->skeleton );
			if ( !compiled )
				return Made::failure( compiled.error() );
			made->rig = std::move( compiled ).value();
			made->instance = ControlRigInstance( config );
			made->instance.bind( &made->rig );
			made->pose.resize( made->skeleton.boneCount() );
			return Made::success( std::move( made ) );
		} )
		.step( []( Mechanism& made, const Drive& in, float dt ) {
			made.pose.setBindPose( made.skeleton );
			made.pose.setLocal( Root, { in.rootXCm, 0.f, 0.f }, Quat::identity() );
			made.pose.setLocal( Anchor, { in.pistonAnchorXCm, 0.f, 20.f }, Quat::identity() );
			made.pose.setLocal( Wrist, made.skeleton.bindPos[Wrist], quatFromAxisAngle( yAxis, radians( in.wristTwistDeg ) ) );
			(void)made.instance.setScalar( "breathPhase", in.breathPhaseRad );
			(void)made.instance.setScalar( "exertion", in.exertion01 );
			(void)made.instance.setScalar( "spineYaw", radians( in.spineYawDeg ) );
			made.instance.evaluate( made.skeleton, made.pose, dt );
		} )
		.answer( []( const Mechanism& made ) {
			return Secondary{ tipOf( made.pose ), made.pose.localPos( Rod ).x, quatToRotVec( made.pose.localRot( Forearm ) ).y,
							  quatToRotVec( made.pose.localRot( Chest ) ).z, made.pose.modelPos( Chest ) };
		} )
		.answer( []( const Mechanism& made ) {
			return Tape{ uint32_t( made.rig.tape.size() ), made.rig.scalarRegisterCount, made.rig.springSlotCount,
						 made.rig.memoryBytes() };
		} )
		.over( "rootXCm", { { 0., 0. }, { .4, 0. }, { .7, 40. }, { 2.4, 40. }, { 2.7, 0. } } )
		.over( "pistonAnchorXCm", { { 0., 30. }, { 1., 30. }, { 2., 55. }, { 3., 2. }, { 4., 30. } } )
		.over( "wristTwistDeg", { { 1., 0. }, { 2., 120. }, { 3., 0. } } )
		.over( "spineYawDeg", { { 2., 0. }, { 3., 40. }, { 4., 0. } } )
		.over( "breathPhaseRad", { { 0., 0. }, { 4., 12.566 } } )
		.during( 4., 60. )
		.figure( []( const Mechanism& made ) {
			const auto at = [&]( uint32_t part ) { return Point{ made.pose.modelPos( part ).x, made.pose.modelPos( part ).z }; };
			const simd_float3 tip = tipOf( made.pose );
			Figure out( "cm" );
			out.line( "solid", { at( Root ), at( Chest ) }, "Spine" ).line( "quiet", { at( Chest ), at( Cylinder ) } );
			out.line( "first", { at( Cylinder ), at( Rod ) }, "Piston" ).dot( "third", at( Anchor ), "Anchor" );
			out.line( "quiet", { at( Chest ), at( Pendant ) } ).line( "second", { at( Pendant ), { tip.x, tip.z } }, "Pendant" );
			return out;
		} );

	bind.at( "OrraMetal/Engine/Rigging/RbfCorrectives.hpp", "Corrective shape weights by shoulder pose" )
		.config<RbfCorrectivesConfig>()
		.input<Shoulder>()
		.limit( "raiseDeg", -180., 180. )
		.limit( "forwardDeg", -180., 180. )
		.limit( "twistDeg", -180., 180. )
		.make( []( const RbfCorrectivesConfig& config ) { return shoulderSolver( config ); } )
		.answer( []( const RbfCorrectiveSolver& solver, const Shoulder& in ) {
			const std::array<Quat, 1> pose{ quatNormalize(
				quatMul( quatMul( quatFromAxisAngle( zAxis, radians( in.forwardDeg ) ), quatFromAxisAngle( xAxis, radians( in.raiseDeg ) ) ),
						 quatFromAxisAngle( yAxis, radians( in.twistDeg ) ) ) ) };
			std::array<float, 4> weights{};
			solver.evaluateRots( pose, weights );
			return Correctives{ weights[0], weights[1], weights[2], weights[3] };
		} )
		.answer( []( const RbfCorrectiveSolver& solver ) {
			return Solver{ solver.poseCount(), solver.targetCount(), solver.driverCount(), solver.memoryBytes() };
		} )
		.sweep( "raiseDeg", -30., 150. );

	bind.at( "OrraMetal/Engine/Rigging/Retargeter.hpp", "Walk retargeted to other proportions with planted feet" )
		.config<RetargeterConfig>()
		.input<Body>()
		.input<Walking>()
		.limit( "targetScale", .2, 4. )
		.limit( "legScale", .3, 2. )
		.limit( "cadenceHz", 0., 4. )
		.limit( "strideDeg", 0., 60. )
		.make( []( const RetargeterConfig& config, const Body& body ) -> fx::Result<std::unique_ptr<Retargeting>, RetargetError> {
			using Made = fx::Result<std::unique_ptr<Retargeting>, RetargetError>;
			auto made = std::make_unique<Retargeting>( config, body );
			const auto ready = made->begin();
			return ready ? Made::success( std::move( made ) ) : Made::failure( ready.error() );
		} )
		.step( []( Retargeting& made, const Walking& in, const Moment& now ) { return made.step( in, now ); } )
		.answer( "armReachScale", []( const Retargeting& made ) { return made.retargeter.armReachScale(); } )
		.over( "holdRail", { { 0., 0. }, { 1.5, 1. } } )
		.during( 3., 60. )
		.figure( []( const Retargeting& made ) {
			Figure out( "cm" );
			out.line( "ground", { { -60., 0. }, { 260., 0. } } );
			drawBody( out, made.from, 0.f );
			drawBody( out, made.to, 160.f );
			return out;
		} );
} };

} // namespace
