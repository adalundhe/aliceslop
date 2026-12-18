// Animation: poses over time, and what is done to them before they are shown.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Animation/Frontier/AnimGraphCompiler.hpp"
#include "Engine/Animation/Frontier/CrowdAnimBatcher.hpp"
#include "Engine/Animation/Frontier/LearnedMotionMatching.hpp"
#include "Engine/Animation/Frontier/LocomotionWarping.hpp"
#include "Engine/Animation/Frontier/ProceduralAnimationModifiers.hpp"
#include "Engine/Animation/Frontier/SyncedInteractionWarp.hpp"

#include <array>
#include <cmath>
#include <numbers>
#include <span>
#include <string_view>
#include <vector>

using namespace engine::animation;
using namespace engine::animation::frontier;
using orra::bench::Figure;
using orra::bench::Moment;
namespace fx = engine::fx;

namespace {

constexpr float pi = std::numbers::pi_v<float>;
constexpr simd_float3 xAxis{ 1.f, 0.f, 0.f }, yAxis{ 0.f, 1.f, 0.f }, zAxis{ 0.f, 0.f, 1.f };

// --- Somebody to move ----------------------------------------------------------------------------------
// The humanoid of the engine's own animation test: 24 bones, Z up, X forward, Y to the left, in centimetres.

enum Bone : uint32_t {
	Pelvis, LeftHip, LeftKnee, LeftAnkle, RightHip, RightKnee, RightAnkle, Spine1, Spine2, Chest, Neck, Head,
	LeftClavicle, LeftArm, LeftForearm, LeftHand, RightClavicle, RightArm, RightForearm, RightHand, LeftToe,
	RightToe, LeftGrip, RightGrip
};

[[nodiscard]] SkeletonData humanoid() {
	struct Joint {
		int16_t parent;
		simd_float3 posCm;
	};
	static constexpr Joint joints[] = {
		{ -1, { 0.f, 0.f, 94.f } },	 { 0, { 0.f, 10.f, -2.f } },	{ 1, { 0.f, 0.f, -42.f } },
		{ 2, { 0.f, 0.f, -42.f } },	 { 0, { 0.f, -10.f, -2.f } },	{ 4, { 0.f, 0.f, -42.f } },
		{ 5, { 0.f, 0.f, -42.f } },	 { 0, { 0.f, 0.f, 14.f } },		{ 7, { 0.f, 0.f, 15.f } },
		{ 8, { 0.f, 0.f, 16.f } },	 { 9, { 0.f, 0.f, 11.f } },		{ 10, { 0.f, 0.f, 12.f } },
		{ 9, { 0.f, 8.f, 4.f } },	 { 12, { 0.f, 10.f, 0.f } },	{ 13, { 24.f, 4.f, -20.f } },
		{ 14, { 26.f, 0.f, -10.f } }, { 9, { 0.f, -8.f, 4.f } },		{ 16, { 0.f, -10.f, 0.f } },
		{ 17, { 24.f, -4.f, -20.f } }, { 18, { 26.f, 0.f, -10.f } }, { 3, { 14.f, 0.f, -8.f } },
		{ 6, { 14.f, 0.f, -8.f } },	 { 15, { 12.f, 0.f, 0.f } },	{ 19, { 12.f, 0.f, 0.f } },
	};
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

[[nodiscard]] LocomotionRigDef legs() {
	LocomotionRigDef out;
	out.ankleHeightOffsetCm = 8.f;
	return out;
}

// Its six gaits, two seconds of each at 60 frames a second: the training set of the engine's test.
enum class Gait { Idle, Walk, Jog, Sprint, TurnLeft, TurnRight };
constexpr uint32_t gaitFrames = 120;

[[nodiscard]] LmmTrainingFrame frameOf( Gait gait, uint32_t frame ) {
	struct Spec {
		float speedCmS, yawRateRadS, cycleHz, strideRad, bobCm;
	};
	static constexpr Spec specs[] = { { 0.f, 0.f, .5f, .02f, .2f },		  { 140.f, 0.f, 1.f, .38f, 1.8f },
									  { 280.f, 0.f, 1.45f, .62f, 3.2f },  { 480.f, 0.f, 1.85f, .88f, 4.8f },
									  { 260.f, .75f, 1.4f, .58f, 2.8f },  { 260.f, -.75f, 1.4f, .58f, 2.8f } };
	const Spec& spec = specs[size_t( gait )];
	const float theta = float( frame ) / 60.f * spec.cycleHz * 2.f * pi, s = std::sin( theta ), c = std::cos( theta );
	LmmTrainingFrame out;
	out.clipId = uint16_t( gait );
	out.clipFrame = frame;
	out.rootDeltaPosCm = { spec.speedCmS / 60.f, 0.f, 0.f };
	out.rootDeltaYawRad = spec.yawRateRadS / 60.f;
	out.pelvisLocalPosCm = { 0.f, 0.f, 94.f + spec.bobCm * std::cos( 2.f * theta ) };
	out.leftFootContact = gait == Gait::Idle || s >= -.05f ? 1.f : 0.f;
	out.rightFootContact = gait == Gait::Idle || s <= .05f ? 1.f : 0.f;
	for ( uint32_t i = 0; i < 3; ++i ) {
		const float ahead = .2f * float( i + 1 ), angle = spec.yawRateRadS * ahead, way = spec.speedCmS * ahead;
		out.queryFeature.setFuturePos( i, { way * std::cos( .5f * angle ), way * std::sin( .5f * angle ) } );
		out.queryFeature.setFutureFacing( i, { std::cos( angle ), std::sin( angle ) } );
	}
	const float foot = spec.strideRad * 42.f, rate = spec.cycleHz * 2.f * pi;
	out.queryFeature.setLeftFootPos( { foot * s, 10.f, 8.f + std::max( 0.f, -c ) * 12.f } );
	out.queryFeature.setRightFootPos( { -foot * s, -10.f, 8.f + std::max( 0.f, c ) * 12.f } );
	out.queryFeature.setLeftFootVel( { foot * rate * c, 0.f, 0.f } );
	out.queryFeature.setRightFootVel( { -foot * rate * c, 0.f, 0.f } );
	out.queryFeature.setHipVel( { spec.speedCmS, spec.yawRateRadS * 60.f, 0.f } );
	out.boneRotVecs.assign( RightGrip + 1, simd_float3{} );
	const float stride = spec.strideRad, knee = 1.25f * stride + .1f, lean = spec.yawRateRadS;
	out.boneRotVecs[Pelvis] = { -.18f * lean, spec.speedCmS * .0004f, .08f * stride * s };
	out.boneRotVecs[LeftHip] = { 0.f, stride * s, 0.f };
	out.boneRotVecs[LeftKnee] = { 0.f, std::max( 0.f, -c ) * knee, 0.f };
	out.boneRotVecs[RightHip] = { 0.f, -stride * s, 0.f };
	out.boneRotVecs[RightKnee] = { 0.f, std::max( 0.f, c ) * knee, 0.f };
	out.boneRotVecs[Spine2] = { -.15f * lean, 0.f, -.06f * stride * s };
	out.boneRotVecs[Chest] = { -.15f * lean, 0.f, -.08f * stride * s };
	out.boneRotVecs[LeftArm] = { 0.f, -.7f * stride * s, 0.f };
	out.boneRotVecs[RightArm] = { 0.f, .7f * stride * s, 0.f };
	return out;
}

// A clip out of one pose for each frame.
template <class F>
[[nodiscard]] AnimationClipData clipOf( const SkeletonData& skeleton, uint32_t frames, float rateHz, bool looping, F pose ) {
	const uint32_t bones = skeleton.boneCount();
	std::vector<Transform> all( size_t( frames ) * bones );
	for ( uint32_t f = 0; f < frames; ++f ) {
		for ( uint32_t b = 0; b < bones; ++b ) {
			Transform& at = all[size_t( f ) * bones + b];
			at.pos = skeleton.bindPos[b];
			pose( f, b, at );
		}
	}
	return compressClip( all, bones, frames, rateHz, looping ).value();
}

[[nodiscard]] AnimationClipData gaitClip( const SkeletonData& skeleton, Gait gait, float rateHz = 60.f ) {
	std::vector<LmmTrainingFrame> frames;
	for ( uint32_t f = 0; f < gaitFrames; ++f )
		frames.push_back( frameOf( gait, f ) );
	return clipOf( skeleton, gaitFrames, rateHz, false, [&]( uint32_t f, uint32_t b, Transform& at ) {
		at.rot = rotVecToQuat( frames[f].boneRotVecs[b] );
		if ( b == Pelvis )
			at.pos = frames[f].pelvisLocalPosCm;
	} );
}

// The test's locomotion clip, one cycle of it, whose ends meet.
[[nodiscard]] AnimationClipData cycleClip( const SkeletonData& skeleton, float seconds, float strideRad, float sidewaysRad,
										   float armsRad, float bobCm ) {
	const uint32_t frames = uint32_t( std::lround( seconds * 60.f ) ) + 1;
	return clipOf( skeleton, frames, 60.f, true, [=]( uint32_t f, uint32_t b, Transform& at ) {
		const float theta = float( f ) / float( frames - 1 ) * 2.f * pi, other = theta + pi;
		const auto leg = [&]( float phase ) {
			return quatNormalize( quatMul( quatFromAxisAngle( yAxis, strideRad * std::sin( phase ) ),
										   quatFromAxisAngle( xAxis, sidewaysRad * std::sin( phase ) ) ) );
		};
		const auto knee = [&]( float phase ) {
			return quatFromAxisAngle( yAxis, std::max( 0.f, -std::cos( phase ) ) * ( 1.4f * strideRad + .15f ) );
		};
		if ( b == Pelvis ) {
			at.pos.z += bobCm * std::cos( 2.f * theta );
			at.rot = quatFromAxisAngle( zAxis, .08f * strideRad * std::sin( theta ) );
		} else if ( b == LeftHip || b == RightHip ) {
			at.rot = leg( b == LeftHip ? theta : other );
		} else if ( b == LeftKnee || b == RightKnee ) {
			at.rot = knee( b == LeftKnee ? theta : other );
		} else if ( b == LeftArm || b == RightArm ) {
			at.rot = quatFromAxisAngle( yAxis, armsRad * std::sin( b == LeftArm ? other : theta ) );
		}
	} );
}

// The test's cut: the chest and the right arm, over six tenths of a second.
[[nodiscard]] AnimationClipData slashClip( const SkeletonData& skeleton ) {
	return clipOf( skeleton, 37, 60.f, false, []( uint32_t f, uint32_t b, Transform& at ) {
		const float u = float( f ) / 36.f, swing = 2.f * u - .9f;
		if ( b == Chest )
			at.rot = quatFromAxisAngle( zAxis, .45f * swing );
		else if ( b == RightArm )
			at.rot = quatNormalize( quatMul( quatFromAxisAngle( zAxis, swing ), quatFromAxisAngle( yAxis, -.35f ) ) );
		else if ( b == RightForearm )
			at.rot = quatFromAxisAngle( zAxis, .35f * std::sin( u * pi ) );
	} );
}

// The test's one-handed vault over a metre of wall, in one second.
[[nodiscard]] AnimationClipData vaultClip( const SkeletonData& skeleton ) {
	return clipOf( skeleton, 61, 60.f, false, []( uint32_t f, uint32_t b, Transform& at ) {
		const float t = float( f ) / 60.f;
		const float tuck = std::exp( -std::pow( ( t - .68f ) / .16f, 2.f ) ), reach = std::exp( -std::pow( ( t - .45f ) / .2f, 2.f ) );
		if ( b == Pelvis )
			at.pos = { 210.f * t, 0.f, 94.f + 56.f * std::sin( t * pi ) };
		else if ( b == LeftHip || b == RightHip )
			at.rot = quatFromAxisAngle( yAxis, -1.15f * tuck );
		else if ( b == LeftKnee || b == RightKnee )
			at.rot = quatFromAxisAngle( yAxis, 1.45f * tuck );
		else if ( b == LeftArm )
			at.rot = quatFromAxisAngle( yAxis, .55f * reach );
		else if ( b == LeftForearm )
			at.rot = quatFromAxisAngle( yAxis, -.35f * reach );
	} );
}

// A joint's turn about the axis it bends on, forward and back: the middle part of the engine's rotation vector.
[[nodiscard]] float pitchOf( const PoseBuffer& pose, uint32_t bone ) {
	return quatToRotVec( pose.localRot( bone ) ).y;
}

// --- Drawing it ----------------------------------------------------------------------------------------

enum class From { Side, Front, Above };

void drawBody( Figure& figure, const PoseBuffer& pose, From from, bool quiet = false, const Transform& root = {} ) {
	struct Limb {
		std::string_view tone, name;
		std::vector<uint32_t> bones;
	};
	static const std::vector<Limb> limbs = {
		{ "solid", "Spine", { Pelvis, Spine1, Spine2, Chest, Neck, Head } },
		{ "first", "Left leg", { Pelvis, LeftHip, LeftKnee, LeftAnkle, LeftToe } },
		{ "second", "Right leg", { Pelvis, RightHip, RightKnee, RightAnkle, RightToe } },
		{ "first", "Left arm", { Chest, LeftClavicle, LeftArm, LeftForearm, LeftHand, LeftGrip } },
		{ "second", "Right arm", { Chest, RightClavicle, RightArm, RightForearm, RightHand, RightGrip } },
	};
	for ( const Limb& limb : limbs ) {
		std::vector<orra::bench::Point> points;
		for ( const uint32_t bone : limb.bones ) {
			const simd_float3 at = warp_math::transformPointWorld( root, pose.modelPos( bone ) );
			points.push_back( from == From::Side	? orra::bench::Point{ at.x, at.z }
							  : from == From::Front ? orra::bench::Point{ at.y, at.z }
													: orra::bench::Point{ at.x, at.y } );
		}
		figure.line( quiet ? "quiet" : limb.tone, points, quiet ? std::string_view() : limb.name );
	}
}

// --- Motion matching and inertialization ------------------------------------------------------------------

// Where the stick points and how fast it asks to go.
struct Stick {
	float speedCmS = 0.f, headingDeg = 0.f;
	InertializeMode inertialization = InertializeMode::CubicHermite;
};

// What the matcher chose, and the left thigh of the clip it chose and of the pose that is shown.
struct Matched {
	Gait clip = Gait::Idle;
	uint32_t clipFrame = 0;
	float costSq = 0.f;
	bool switched = false, inertializing = false;
	uint32_t framesEvaluated = 0, fineBlocksPruned = 0, coarseBlocksPruned = 0;
	float clipThighRad = 0.f, thighRad = 0.f, trajectorySpeedCmS = 0.f;
};

// The loop of the engine's guide: predict where the stick leads, match it, and ease over every switch.
struct Matching {
	SkeletonData skeleton = humanoid();
	std::vector<AnimationClipData> clips;
	std::vector<LmmTrainingFrame> frames;
	MotionDatabase database;
	MotionMatcher matcher;
	TrajectoryPredictor stick;
	PoseInertializer inertializer;
	PoseBuffer pose, before, chosen, next;
	float durationSec = 0.f, frameSec = 0.f;

	explicit Matching( const AnimationRuntimeConfig& config )
		: stick( ProceduralAnimationModifiersConfig{} ), durationSec( config.defaultInertializeDurationSec ),
		  frameSec( 1.f / config.defaultClipSampleRateHz ) {
		for ( const Gait gait : { Gait::Idle, Gait::Walk, Gait::Jog, Gait::Sprint, Gait::TurnLeft, Gait::TurnRight } ) {
			clips.push_back( gaitClip( skeleton, gait, config.defaultClipSampleRateHz ) );
			for ( uint32_t f = 0; f < gaitFrames; ++f ) {
				frames.push_back( frameOf( gait, f ) );
				database.addFrame( frames.back().queryFeature, { uint16_t( gait ), 0, f } );
			}
		}
		(void)database.buildIndex( config.motionWeights );
		matcher.bindDatabase( &database );
		matcher.setHysteresis( config.minSwitchIntervalSec, config.switchCostBenefitRatio );
		for ( PoseBuffer* each : { &pose, &before, &chosen, &next } ) {
			each->resize( skeleton.boneCount() );
			each->setBindPose( skeleton );
		}
		inertializer.reserve( skeleton.boneCount() );
	}

	[[nodiscard]] Matched step( const Stick& in, float dt ) {
		const float heading = in.headingDeg * pi / 180.f;
		const simd_float2 wanted{ in.speedCmS * std::cos( heading ), in.speedCmS * std::sin( heading ) };
		stick.advance( wanted, heading, dt );
		// The feet are where the last pose has them, and the way ahead is the stick's.
		MotionFeature query = frames[matcher.activeFrame()].queryFeature;
		(void)stick.predictHorizons( wanted, heading, &query );
		const auto [found, switched] = matcher.update( query, dt );
		const AnimationClipData& clip = clips[found.meta.clipId];
		const float at = float( found.meta.clipFrame ) * frameSec;
		evaluateClip( clip, at, chosen );
		if ( switched ) {
			evaluateClip( clip, at + frameSec, next );
			inertializer.beginTransition( before, pose, dt, chosen, next, frameSec, durationSec, in.inertialization, true );
		}
		before = pose;
		pose = chosen;
		inertializer.apply( pose, dt );
		computeModelSpaceFK( skeleton, pose );
		computeModelSpaceFK( skeleton, chosen );
		return { Gait( found.meta.clipId ), found.meta.clipFrame, found.costSq, switched, inertializer.isActive(),
				 found.framesEvaluated, found.fineBlocksPruned, found.coarseBlocksPruned, pitchOf( chosen, LeftHip ),
				 pitchOf( pose, LeftHip ), simd_length( stick.velocityXYCmS() ) };
	}
};

struct Switching {
	// Off is the walk and on is the sprint.
	bool sprinting = false;
	InertializeMode mode = InertializeMode::CubicHermite;
};

struct Switched {
	float clipThighRad = 0.f, thighRad = 0.f, clipKneeRad = 0.f, kneeRad = 0.f;
	bool active = false;
	float elapsedSec = 0.f, durationSec = 0.f;
};

// One clip played until another is, with nothing but the offset between them carried over.
struct Transition {
	SkeletonData skeleton = humanoid();
	AnimationClipData walk = gaitClip( skeleton, Gait::Walk ), sprint = gaitClip( skeleton, Gait::Sprint );
	PoseInertializer inertializer;
	PoseBuffer pose, before, chosen, next;
	bool sprinting = false;
	float durationSec = 0.f;

	explicit Transition( const AnimationRuntimeConfig& config ) : durationSec( config.defaultInertializeDurationSec ) {
		for ( PoseBuffer* each : { &pose, &before, &chosen, &next } )
			each->resize( skeleton.boneCount() );
		inertializer.reserve( skeleton.boneCount() );
	}

	void step( const Switching& in, const Moment& now ) {
		const AnimationClipData& clip = in.sprinting ? sprint : walk;
		const float dt = float( now.dt ), at = float( now.seconds );
		evaluateClip( clip, at, chosen );
		if ( in.sprinting != sprinting ) {
			evaluateClip( clip, at + dt, next );
			inertializer.beginTransition( before, pose, dt, chosen, next, dt, durationSec, in.mode, true );
			sprinting = in.sprinting;
		}
		before = pose;
		pose = chosen;
		inertializer.apply( pose, dt );
		computeModelSpaceFK( skeleton, pose );
		computeModelSpaceFK( skeleton, chosen );
	}
};

// --- The blend graph -------------------------------------------------------------------------------------

struct Move {
	float moveX = .25f, moveY = .5f;
};

// How much of each clip is played there.
struct Weights {
	float idle01 = 0.f, walk01 = 0.f, strafeLeft01 = 0.f, strafeRight01 = 0.f, walkBack01 = 0.f, sprint01 = 0.f;
	uint32_t activeCount = 0;
};

struct Compiled {
	uint32_t ops = 0, states = 0, transitions = 0, blendSpaceTriangles = 0, requiredPoseRegisters = 0;
	uint64_t memoryBytes = 0;
};

[[nodiscard]] Weights weightsAt( const CompiledAnimGraph& graph, float x, float y ) {
	const BlendSpaceQueryResult found = graph.queryBlendSpace( 0, x, y );
	Weights out;
	out.activeCount = found.activeCount;
	float* const all[] = { &out.idle01, &out.walk01, &out.strafeLeft01, &out.strafeRight01, &out.walkBack01, &out.sprint01 };
	for ( uint32_t i = 0; i < found.activeCount; ++i )
		*all[found.sampleIndices[i]] = found.weights[i];
	return out;
}

[[nodiscard]] Compiled sizeOf( const CompiledAnimGraph& graph ) {
	return { uint32_t( graph.ops.size() ), uint32_t( graph.states.size() ), uint32_t( graph.transitions.size() ),
			 uint32_t( graph.blendSpaceTriangles.size() ), graph.requiredPoseRegisters, graph.memoryBytes() };
}

enum class State { Locomotion, Attack };
enum Param : int32_t { MoveX, MoveY, SlashWeight, AttackTrigger };

// The test's graph: six clips placed by direction and speed and kept in step, a cut laid over the upper body, and
// a state of its own for the attack. Back from the attack is this binding's, when the cut has been played.
[[nodiscard]] AnimGraphBuilder graphOf( const AnimGraphCompilerConfig& config, uint32_t bones ) {
	AnimGraphBuilder out( config );
	for ( const float usual : { 0.f, 1.f, 0.f, 0.f } )
		(void)out.addParameter( usual );
	const int32_t feet = out.addSyncGroup( SyncGroupPolicy::WeightedFrequency );
	std::vector<float> upper( bones, 0.f );
	std::fill( upper.begin() + Spine1, upper.begin() + LeftToe, 1.f );
	const int32_t mask = out.addBoneMask( upper );
	static constexpr BlendSpaceSample places[] = { { 0, 0.f, 0.f, 0.f, 1.f },  { 1, 0.f, 1.f, 0.f, 1.f },
												   { 2, -1.f, 0.f, 0.f, 1.f }, { 3, 1.f, 0.f, 0.f, 1.f },
												   { 4, 0.f, -1.f, 0.f, 1.f }, { 5, 0.f, 2.f, 0.f, 1.f } };
	const int32_t space = out.addBlendSpace2DDef( BlendSpace2DMode::CartesianDelaunay, places, feet );
	const int32_t moving = out.blendSpace2DNode( space, MoveX, MoveY );
	const int32_t layered = out.layeredBlendMaskedNode( moving, out.clipNode( 6 ), mask, SlashWeight, 0.f );
	const int32_t locomotion = out.addState( layered );
	const int32_t attack = out.addState( out.clipNode( 6 ), kInvalidAnimIndex, .6f );
	out.setEntryState( locomotion );
	out.addTransition( locomotion, attack, TransitionCondOp::Trigger, AttackTrigger );
	out.addTransition( attack, locomotion, TransitionCondOp::NormalizedTimeGreaterEq, kInvalidAnimIndex, 1.f );
	return out;
}

struct Playing {
	float moveX = 0.f, moveY = 0.f, slashWeight01 = 0.f;
	bool attack = false;
};

struct Played {
	State state = State::Locomotion;
	bool inertializing = false;
	float gaitPhase01 = 0.f, walkPhase01 = 0.f, sprintPhase01 = 0.f;
	float thighRad = 0.f, rightArmYawRad = 0.f;
};

struct Player {
	SkeletonData skeleton = humanoid();
	std::vector<AnimationClipData> clips;
	std::vector<const AnimationClipData*> played;
	CompiledAnimGraph graph;
	AnimGraphInstance instance;
	PoseBuffer pose;
	bool attacked = false;

	explicit Player( CompiledAnimGraph compiled ) : graph( std::move( compiled ) ) {
		clips = { cycleClip( skeleton, 1.2f, .02f, 0.f, .01f, .2f ),	 cycleClip( skeleton, 1.f, .4f, 0.f, .25f, 2.f ),
				  cycleClip( skeleton, 1.f, .15f, .35f, .15f, 1.5f ),	 cycleClip( skeleton, 1.f, .15f, -.35f, .15f, 1.5f ),
				  cycleClip( skeleton, 1.f, -.35f, 0.f, -.2f, 1.5f ), cycleClip( skeleton, .55f, .85f, 0.f, .65f, 4.5f ),
				  slashClip( skeleton ) };
		for ( const AnimationClipData& clip : clips )
			played.push_back( &clip );
		pose.resize( skeleton.boneCount() );
	}

	[[nodiscard]] Played step( const Playing& in, float dt ) {
		instance.setParam( MoveX, in.moveX );
		instance.setParam( MoveY, in.moveY );
		instance.setParam( SlashWeight, in.slashWeight01 );
		if ( in.attack && !attacked )
			instance.fireTrigger( AttackTrigger );
		attacked = in.attack;
		instance.evaluate( dt, pose );
		return { State( instance.activeState() ), instance.isInertializing(), instance.syncGroupPhase( 0 ),
				 instance.lastBlendSpaceSamplePhase( 1 ), instance.lastBlendSpaceSamplePhase( 5 ), pitchOf( pose, LeftHip ),
				 quatToRotVec( pose.localRot( RightArm ) ).z };
	}
};

// --- A crowd ---------------------------------------------------------------------------------------------

struct Camera {
	uint32_t agents = 480;
	simd_float3 cameraPosCm{ -3000.f, 0.f, 170.f };
	float halfFovDeg = 45.f, maxCullDistCm = 9500.f;
};

// One of the crowd, as the batcher keeps it.
struct Walker {
	simd_float3 posCm{};
	AnimLodTier tier{};
	float gaitPhase01 = 0.f, speedCmS = 0.f;
	uint32_t vatFrame = 0;
};

struct Crowd {
	SkeletonData skeleton = humanoid();
	std::array<AnimationClipData, 2> clips{ cycleClip( skeleton, 1.f, .4f, 0.f, .25f, 2.f ),
											cycleClip( skeleton, .65f, .72f, 0.f, .52f, 3.8f ) };
	std::array<const AnimationClipData*, 2> played{ &clips[0], &clips[1] };
	CrowdAnimBatcher batcher;

	// A column of people on a road, every other one running.
	Crowd( const CrowdAnimBatcherConfig& config, uint32_t agents ) : batcher( config ) {
		batcher.initialize( &skeleton, played, agents );
		for ( uint32_t i = 0; i < agents; ++i ) {
			CrowdAgentState& agent = batcher.agents()[i];
			agent.clipId = uint16_t( i & 1u );
			agent.gaitPhase = float( i % 100 ) * .01f;
			agent.speedCmS = i & 1u ? 280.f : 140.f;
			agent.yawRad = float( int( i % 7 ) - 3 ) * .15f;
			agent.yawRateRadS = float( int( i % 5 ) - 2 ) * .08f;
			agent.posXCm = float( i ) * 22.f;
			agent.posYCm = float( int( i % 16 ) - 8 ) * 90.f;
		}
	}
};

// --- Learned motion matching -----------------------------------------------------------------------------

struct Asked {
	Gait gait = Gait::Walk;
	// Whether the latent is projected from the query on every step, as the test's reconstruction does, or stepped
	// by the network and projected only every so often.
	bool forceProject = false;
};

struct Synthesised {
	simd_float3 rootVelCmS{};
	float yawRateRadS = 0.f, pelvisHeightCm = 0.f;
	float leftFootContact01 = 0.f, rightFootContact01 = 0.f;
	bool leftFootPlanted = false, rightFootPlanted = false, didReproject = false;
	// The left thigh of the network's pose, and of the frame it was asked for.
	float thighRad = 0.f, trainedThighRad = 0.f;
};

struct Network {
	uint64_t weightBytes = 0;
	uint32_t latentDim = 0, outputDim = 0, trainingFrames = 0;
};

struct Learned {
	SkeletonData skeleton = humanoid();
	std::vector<LmmTrainingFrame> frames;
	LearnedMotionNetwork network;
	LearnedMotionState state;
	LearnedMotionWorkspace workspace;
	PoseBuffer pose;

	explicit Learned( const LearnedMotionMatchingConfig& config ) : network( config ) {
		// All six gaits, as the engine's test fits it.
		for ( const Gait gait : { Gait::Idle, Gait::Walk, Gait::Jog, Gait::Sprint, Gait::TurnLeft, Gait::TurnRight } )
			for ( uint32_t f = 0; f < gaitFrames; ++f )
				frames.push_back( frameOf( gait, f ) );
		pose.resize( skeleton.boneCount() );
	}
};

// --- Warping ---------------------------------------------------------------------------------------------

struct Stride {
	float speedRatio = 1.25f, phase01 = .25f;
	simd_float3 travelDirModel = xAxis;
};

// The walk at one moment of its cycle, before and after.
struct Strides {
	SkeletonData skeleton = humanoid();
	AnimationClipData walk = cycleClip( skeleton, 1.f, .45f, 0.f, .25f, 2.f );
	LocomotionRigDef rig = legs();

	[[nodiscard]] PoseBuffer authored( float phase01 ) const {
		PoseBuffer out;
		out.resize( skeleton.boneCount() );
		evaluateClip( walk, phase01 * walk.durationSec, out );
		computeModelSpaceFK( skeleton, out );
		return out;
	}
};

struct Pivot {
	float yawDeg = 0.f;
	simd_float3 rootPosCm{};
	bool leftPlanted = true, rightPlanted = false;
	float floorZCm = 0.f;
};

struct Locked : FootLockDiagnostics {
	// Where the clip alone would have put the left ankle.
	simd_float3 leftClipWorldPosCm{};
};

struct Pivoting {
	SkeletonData skeleton = humanoid();
	LocomotionRigDef rig = legs();
	FootContactLocker locker;
	PoseBuffer pose, clip;
	Transform root;
};

struct Heading {
	float locomotionYawDeg = 45.f;
};

// --- Posture and the way ahead -----------------------------------------------------------------------------

struct Effort {
	float speedMps = 0.f, yawRateRadS = 0.f, forwardAccelMps2 = 0.f, exertion01 = 0.f;
};

struct Leaning {
	SkeletonData skeleton = humanoid();
	PostureRigDef rig;
	ExertionPostureModifier posture;
	PoseBuffer pose;

	explicit Leaning( const ProceduralAnimationModifiersConfig& config ) : posture( config ) {
		pose.resize( skeleton.boneCount() );
	}
};

struct Wanted {
	simd_float2 velocityCmS{};
	float facingDeg = 0.f;
};

struct Arc {
	simd_float2 worldPosXYCm{}, velocityXYCmS{}, accelXYCmS2{};
	float facingYawRad = 0.f, yawRateRadS = 0.f;
	std::vector<TrajectorySample> horizons;
};

struct Predicted {
	TrajectoryPredictor predictor;
	size_t horizons = 0;
	std::vector<orra::bench::Point> walked;
};

struct Cycle {
	float durationSec = .73f, stepSec = .0319f;
	bool looping = true;
};

struct Notify {
	AnimNotifyKind kind{};
	float normalizedTime = 0.f, exactSec = 0.f;
	uint64_t cycleIndex = 0;
};

struct Notified {
	uint32_t fired = 0;
	double clipTimeSec = 0.;
	std::vector<Notify> notifies;
};

struct Notifying {
	AnimNotifyTrack track;
	AnimNotifyCursor cursor;
};

// --- Contact warps ---------------------------------------------------------------------------------------

struct Vault {
	float obstacleHeightCm = 100.f, normalizedTime01 = .45f;
};

// What WarpEvalResult holds that moves.
struct Vaulted {
	float lowestBodyWorldZCm = 0.f, contactResidualErrorCm = 0.f, contactIkWeight = 0.f;
	simd_float3 rootPosCm{}, handWorldPosCm{};
};

struct Vaulter {
	SkeletonData skeleton = humanoid();
	AnimationClipData clip = vaultClip( skeleton );

	// The four contacts of the engine's test, on an obstacle of this height.
	[[nodiscard]] fx::Result<MultiAnchorMotionWarper, SyncWarpError> plan( const Vault& in,
																		   const SyncedInteractionWarpConfig& config ) const {
		using Plan = fx::Result<MultiAnchorMotionWarper, SyncWarpError>;
		const LimbChainDef arm{ LeftArm, LeftForearm, LeftHand, { -.7f, .5f, -.5f }, true };
		const std::array<WarpAnchorSpec, 4> anchors{ {
			{ WarpAnchorKind::ApproachFoot, .15f, { 35.f, 10.f, 8.f }, {}, 0.f, LeftAnkle, {}, false, false, .02f },
			{ WarpAnchorKind::VaultHandContact, .45f, { 95.f, 16.f, in.obstacleHeightCm }, {}, 0.f, LeftHand, arm, true,
			  false, .03f },
			{ WarpAnchorKind::ClearanceApex, .68f, { 120.f, 0.f, in.obstacleHeightCm }, {}, 0.f, Pelvis, {}, false, false,
			  .02f },
			{ WarpAnchorKind::LandingFoot, .92f, { 205.f, -10.f, 8.f }, {}, 0.f, RightAnkle, {}, false, false, .02f },
		} };
		MultiAnchorMotionWarper warper( config );
		PoseBuffer scratch;
		scratch.resize( skeleton.boneCount() );
		const auto ready = warper.preparePlan( &skeleton, &clip, Transform{}, anchors, scratch, Pelvis, LeftAnkle, RightAnkle );
		return ready ? Plan::success( std::move( warper ) ) : Plan::failure( ready.error() );
	}
};

struct Clash {
	float normalizedTime01 = .5f;
	simd_float3 clashPosCm{ 200.f, 15.f, 126.f };
	float axisYawRad = .15f, bladeLengthCm = 42.f;
};

struct Fighter {
	float contactErrorCm = 0.f, contactIkWeight = 0.f;
	simd_float3 contactPointWorldPosCm{}, rootPosCm{};
};

struct Clashed {
	Fighter attacker, defender;
};

struct Fighters {
	SkeletonData skeleton = humanoid();
	AnimationClipData cut = slashClip( skeleton );
	SyncedInteractionSolver solver;
	std::array<PoseBuffer, 2> poses;

	using Both = std::array<SyncedActorEvalResult, 2>;

	[[nodiscard]] fx::Result<Both, SyncWarpError> meet( const Clash& in, const SyncedInteractionWarpConfig& config ) {
		using Met = fx::Result<Both, SyncWarpError>;
		const LimbChainDef arm{ RightArm, RightForearm, RightHand, { -.7f, -.5f, -.5f }, true };
		const simd_float3 blade{ in.bladeLengthCm, 0.f, 0.f };
		const std::array<SyncedActorDesc, 2> actors{ {
			{ &skeleton, &cut, { 80.f, -25.f, 0.f }, .35f, arm, blade, 0.f },
			{ &skeleton, &cut, { 330.f, 40.f, 0.f }, -2.6f, arm, blade, kWarpPi },
		} };
		for ( PoseBuffer& pose : poses )
			pose.resize( skeleton.boneCount() );
		solver = SyncedInteractionSolver( config );
		// Half way through the cut the blades are to meet.
		if ( const auto ready = solver.prepareInteraction( in.clashPosCm, in.axisYawRad, .5f, actors, poses[0] ); !ready )
			return Met::failure( ready.error() );
		return Met::success( { solver.evaluateActor( 0, in.normalizedTime01, poses[0] ),
							   solver.evaluateActor( 1, in.normalizedTime01, poses[1] ) } );
	}
};

// --- The bindings ----------------------------------------------------------------------------------------

const orra::bench::Bound animation{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Animation/AnimationRuntime.hpp", "Motion matching with inertialized clip switches" )
		.also( "OrraMetal/Engine/Animation/Frontier/ProceduralAnimationModifiers.hpp" )
		.config<AnimationRuntimeConfig>()
		.input<Stick>()
		.limit( "speedCmS", 0., 600. )
		.limit( "headingDeg", -180., 180. )
		.make( []( const AnimationRuntimeConfig& config ) { return Matching( config ); } )
		.step( []( Matching& matching, const Stick& in, float dt ) { return matching.step( in, dt ); } )
		.over( "speedCmS", { { 0., 0. }, { .5, 0. }, { .5, 140. }, { 2., 140. }, { 2., 480. }, { 3.5, 480. }, { 3.5, 260. },
							 { 5.5, 260. }, { 5.5, 0. } } )
		.over( "headingDeg", { { 0., 0. }, { 3.5, 0. }, { 5.5, 86. } } )
		.during( 6.5, 60. )
		.figure( []( const Matching& matching ) {
			Figure out( "cm" );
			drawBody( out, matching.chosen, From::Side, true );
			drawBody( out, matching.pose, From::Side );
			return out;
		} );

	bind.at( "OrraMetal/Engine/Animation/AnimationRuntime.hpp", "Pose offset decay after a clip switch", "Inertialization" )
		.config<AnimationRuntimeConfig>()
		.input<Switching>()
		.make( []( const AnimationRuntimeConfig& config ) { return Transition( config ); } )
		.step( []( Transition& made, const Switching& in, const Moment& now ) { made.step( in, now ); } )
		.answer( []( const Transition& made ) {
			return Switched{ pitchOf( made.chosen, LeftHip ), pitchOf( made.pose, LeftHip ),
							 pitchOf( made.chosen, LeftKnee ), pitchOf( made.pose, LeftKnee ),
							 made.inertializer.isActive(), made.inertializer.elapsed(), made.inertializer.duration() };
		} )
		.over( "sprinting", { { 0., 0. }, { .7, 1. } } )
		.during( 1.5, 120. )
		.figure( []( const Transition& made ) {
			Figure out( "cm" );
			drawBody( out, made.chosen, From::Side, true );
			drawBody( out, made.pose, From::Side );
			return out;
		} );

	bind.at( "OrraMetal/Engine/Animation/Frontier/AnimGraphCompiler.hpp", "Delaunay blend-space weights by move input" )
		.config<AnimGraphCompilerConfig>()
		.input<Move>()
		.limit( "moveX", -2., 2. )
		.limit( "moveY", -2., 3. )
		.make( []( const AnimGraphCompilerConfig& config ) { return graphOf( config, RightGrip + 1 ).compile(); } )
		.answer( []( const CompiledAnimGraph& graph, const Move& in ) { return weightsAt( graph, in.moveX, in.moveY ); } )
		.answer( []( const CompiledAnimGraph& graph ) { return sizeOf( graph ); } )
		.sweep( "moveY", -1.5, 2.5 );

	bind.at( "OrraMetal/Engine/Animation/Frontier/AnimGraphCompiler.hpp", "Synced gait blending and attack interrupt",
			 "State machine" )
		.config<AnimGraphCompilerConfig>()
		.input<Playing>()
		.limit( "moveX", -2., 2. )
		.limit( "moveY", -2., 3. )
		.make( []( const AnimGraphCompilerConfig& config ) -> fx::Result<std::unique_ptr<Player>, AnimGraphError> {
			using Made = fx::Result<std::unique_ptr<Player>, AnimGraphError>;
			auto compiled = graphOf( config, RightGrip + 1 ).compile();
			if ( !compiled )
				return Made::failure( compiled.error() );
			auto made = std::make_unique<Player>( std::move( compiled ).value() );
			if ( const auto bound = made->instance.bind( &made->graph, &made->skeleton, made->played ); !bound )
				return Made::failure( bound.error() );
			return Made::success( std::move( made ) );
		} )
		.step( []( Player& player, const Playing& in, float dt ) { return player.step( in, dt ); } )
		.over( "moveY", { { 0., 0. }, { 1., 1. }, { 2., 1. }, { 3., 2. }, { 4.5, 2. }, { 5.5, 0. } } )
		.over( "attack", { { 0., 0. }, { 3.5, 1. }, { 3.6, 0. } } )
		.during( 6., 60. )
		.figure( []( const Player& player ) {
			Figure out( "cm" );
			drawBody( out, player.pose, From::Side );
			return out;
		} );

	bind.at( "OrraMetal/Engine/Animation/Frontier/CrowdAnimBatcher.hpp", "Crowd animation tiers around a moving camera" )
		.config<CrowdAnimBatcherConfig>()
		.input<Camera>()
		.limit( "agents", 1, 500 )
		.limit( "halfFovDeg", 5., 89. )
		.make( []( const CrowdAnimBatcherConfig& config, const Camera& in ) { return Crowd( config, in.agents ); } )
		.step( []( Crowd& crowd, const Camera& in, float dt ) {
			CrowdCameraView view;
			view.positionCm = in.cameraPosCm;
			view.cosHalfFov = std::cos( in.halfFovDeg * pi / 180.f );
			view.maxCullDistCm = in.maxCullDistCm;
			return crowd.batcher.tick( view, dt, 1 );
		} )
		.answer( "memoryBytes", []( const Crowd& crowd ) { return uint64_t( crowd.batcher.memoryBytes() ); } )
		.answer( "walkers", []( const Crowd& crowd ) {
			std::vector<Walker> out;
			for ( size_t i = 0; i < crowd.batcher.agents().size(); ++i ) {
				const CrowdAgentState& agent = crowd.batcher.agents()[i];
				out.push_back( { { agent.posXCm, agent.posYCm, agent.posZCm }, AnimLodTier( agent.currentTier ),
								 agent.gaitPhase, agent.speedCmS, crowd.batcher.vatInstances()[i].frame0 } );
			}
			return out;
		} )
		.over( "cameraPosCm.x", { { 0., -7000. }, { 10., 10000. } } )
		.during( 10., 30. );

	bind.at( "OrraMetal/Engine/Animation/Frontier/LearnedMotionMatching.hpp", "Neural gait synthesis from a fitted motion set" )
		.config<LearnedMotionMatchingConfig>()
		.input<Asked>()
		.make( []( const LearnedMotionMatchingConfig& config ) -> fx::Result<std::unique_ptr<Learned>, LmmError> {
			using Made = fx::Result<std::unique_ptr<Learned>, LmmError>;
			auto made = std::make_unique<Learned>( config );
			if ( const auto fitted = made->network.fitFromMotionDatabase( made->frames, made->skeleton.boneCount() ); !fitted )
				return Made::failure( fitted.error() );
			made->network.prepareState( made->state );
			made->network.prepareWorkspace( made->workspace );
			return Made::success( std::move( made ) );
		} )
		.step( []( Learned& made, const Asked& in, const Moment& now ) {
			// The query of the frame of that gait whose turn it is.
			const LmmTrainingFrame& asked = made.frames[size_t( in.gait ) * gaitFrames + size_t( now.step % gaitFrames )];
			const LearnedStepOutput out = made.network.stepCharacter( made.skeleton, asked.queryFeature, float( now.dt ),
																	  made.state, made.pose, made.workspace, in.forceProject );
			return Synthesised{ made.state.smoothedRootVelCmS, made.state.smoothedYawRateRadS, out.pelvisLocalPosCm.z,
								out.leftFootContact,		   out.rightFootContact,		   out.leftFootPlanted,
								out.rightFootPlanted,		   out.didReproject,			   pitchOf( made.pose, LeftHip ),
								asked.boneRotVecs[LeftHip].y };
		} )
		.answer( []( const Learned& made ) {
			return Network{ made.network.weightMemoryBytes(), made.network.latentDim(), made.network.outputDim(),
							uint32_t( made.frames.size() ) };
		} )
		.over( "gait", { { 0., 1. }, { 1.5, 2. }, { 3., 3. }, { 4.5, 4. }, { 6., 0. } } )
		.during( 7.5, 60. )
		.figure( []( const Learned& made ) {
			Figure out( "cm" );
			drawBody( out, made.pose, From::Side );
			return out;
		} );

	bind.at( "OrraMetal/Engine/Animation/Frontier/LocomotionWarping.hpp", "Stride warp, pelvis drop and leg reach by speed" )
		.config<LocomotionWarpingConfig>()
		.input<Stride>()
		.limit( "speedRatio", 0., 3. )
		.make( []() { return Strides{}; } )
		.answer( []( const Strides& made, const Stride& in, const LocomotionWarpingConfig& config ) {
			PoseBuffer pose = made.authored( in.phase01 );
			return applyStrideWarp( made.skeleton, made.rig, pose, in.speedRatio, in.travelDirModel, config );
		} )
		.figure( []( const Strides& made, const Stride& in, const LocomotionWarpingConfig& config ) {
			Figure out( "cm" );
			PoseBuffer pose = made.authored( in.phase01 );
			drawBody( out, pose, From::Side, true );
			(void)applyStrideWarp( made.skeleton, made.rig, pose, in.speedRatio, in.travelDirModel, config );
			drawBody( out, pose, From::Side );
			return out;
		} )
		.sweep( "speedRatio", .1, 2. );

	bind.at( "OrraMetal/Engine/Animation/Frontier/LocomotionWarping.hpp", "World-space foot lock through a pivot turn",
			 "Foot lock" )
		.config<LocomotionWarpingConfig>()
		.input<Pivot>()
		.limit( "yawDeg", -180., 180. )
		.make( []( const LocomotionWarpingConfig& config ) {
			Pivoting made;
			made.locker = FootContactLocker( config );
			made.pose.resize( made.skeleton.boneCount() );
			return made;
		} )
		.step( []( Pivoting& made, const Pivot& in, float dt ) {
			made.root.pos = in.rootPosCm;
			made.root.rot = quatFromAxisAngle( zAxis, in.yawDeg * pi / 180.f );
			// Standing with the knees a little bent.
			made.pose.setBindPose( made.skeleton );
			for ( const uint32_t hip : { LeftHip, RightHip } ) {
				made.pose.setLocal( hip, made.skeleton.bindPos[hip], quatFromAxisAngle( yAxis, -.15f ) );
				made.pose.setLocal( hip + 1, made.skeleton.bindPos[hip + 1], quatFromAxisAngle( yAxis, .3f ) );
			}
			computeModelSpaceFK( made.skeleton, made.pose );
			made.clip = made.pose;
			Locked out;
			out.leftClipWorldPosCm = warp_math::transformPointWorld( made.root, made.clip.modelPos( LeftAnkle ) );
			static_cast<FootLockDiagnostics&>( out ) = made.locker.updateAndSolve(
				made.skeleton, made.rig, made.root, dt, { true, in.leftPlanted, in.rightPlanted, in.floorZCm }, made.pose );
			return out;
		} )
		.over( "yawDeg", { { 0., 0. }, { .2, 0. }, { .8, 90. } } )
		.over( "rootPosCm.x", { { .2, 0. }, { .8, -6. } } )
		.over( "rootPosCm.y", { { .2, 0. }, { .8, -4. } } )
		.over( "leftPlanted", { { 0., 1. }, { 1., 0. } } )
		.during( 1.4, 60. )
		.figure( []( const Pivoting& made ) {
			Figure out( "cm" );
			drawBody( out, made.clip, From::Above, true, made.root );
			drawBody( out, made.pose, From::Above, false, made.root );
			return out;
		} );

	bind.at( "OrraMetal/Engine/Animation/Frontier/LocomotionWarping.hpp", "Pelvis and spine warp by travel direction",
			 "Orientation" )
		.config<LocomotionWarpingConfig>()
		.input<Heading>()
		.limit( "locomotionYawDeg", -180., 180. )
		.make( []() { return Strides{}; } )
		.answer( []( const Strides& made, const Heading& in, const LocomotionWarpingConfig& config ) {
			PoseBuffer pose = made.authored( .25f );
			return applyOrientationWarp( made.skeleton, made.rig, pose, in.locomotionYawDeg * kWarpDegToRad, config );
		} )
		.figure( []( const Strides& made, const Heading& in, const LocomotionWarpingConfig& config ) {
			Figure out( "cm" );
			PoseBuffer pose = made.authored( .25f );
			drawBody( out, pose, From::Above, true );
			(void)applyOrientationWarp( made.skeleton, made.rig, pose, in.locomotionYawDeg * kWarpDegToRad, config );
			drawBody( out, pose, From::Above );
			return out;
		} )
		.sweep( "locomotionYawDeg", -180., 180. );

	bind.at( "OrraMetal/Engine/Animation/Frontier/ProceduralAnimationModifiers.hpp",
			 "Turn banking, acceleration lean and exertion breathing" )
		.config<ProceduralAnimationModifiersConfig>()
		.input<Effort>()
		.limit( "speedMps", 0., 12. )
		.limit( "yawRateRadS", -4., 4. )
		.limit( "forwardAccelMps2", -10., 10. )
		.make( []( const ProceduralAnimationModifiersConfig& config ) { return Leaning( config ); } )
		.step( []( Leaning& made, const Effort& in, float dt ) {
			made.pose.setBindPose( made.skeleton );
			return made.posture.updateAndApply( made.skeleton, made.rig, made.pose, in.speedMps, in.yawRateRadS,
												in.forwardAccelMps2, in.exertion01, dt );
		} )
		.over( "speedMps", { { 1., 0. }, { 3., 5. }, { 9., 5. }, { 10., 0. } } )
		.over( "forwardAccelMps2", { { 1., 0. }, { 1., 2.5 }, { 3., 2.5 }, { 3., 0. }, { 9., 0. }, { 9., -5. }, { 10., -5. }, { 10., 0. } } )
		.over( "yawRateRadS", { { 4., 0. }, { 4., .8 }, { 6., .8 }, { 6., -.8 }, { 8., -.8 }, { 8., 0. } } )
		.over( "exertion01", { { 1., 0. }, { 9., .95 }, { 10., .95 }, { 16., .3 } } )
		.during( 16., 60. )
		.figure( []( const Leaning& made ) {
			Figure out( "cm" );
			drawBody( out, made.pose, From::Front );
			return out;
		} );

	bind.at( "OrraMetal/Engine/Animation/Frontier/ProceduralAnimationModifiers.hpp",
			 "Critically damped trajectory and its look-ahead horizons", "Trajectory" )
		.config<ProceduralAnimationModifiersConfig>()
		.input<Wanted>()
		.limit( "velocityCmS", -600., 600. )
		.limit( "facingDeg", -180., 180. )
		.make( []( const ProceduralAnimationModifiersConfig& config ) {
			return Predicted{ TrajectoryPredictor( config ), config.horizonTimesSec.size(), {} };
		} )
		.step( []( Predicted& made, const Wanted& in, float dt ) {
			made.predictor.advance( in.velocityCmS, in.facingDeg * pi / 180.f, dt );
			made.walked.push_back( { made.predictor.positionXYCm().x, made.predictor.positionXYCm().y } );
		} )
		.answer( []( const Predicted& made, const Wanted& in ) {
			Arc out{ made.predictor.positionXYCm(), made.predictor.velocityXYCmS(), made.predictor.accelXYCmS2(),
					 made.predictor.facingYawRad(), made.predictor.yawRateRadS(), {} };
			out.horizons.resize( made.horizons );
			(void)made.predictor.predictHorizonsInto( in.velocityCmS, in.facingDeg * pi / 180.f, out.horizons );
			return out;
		} )
		.figure( []( const Predicted& made, const Wanted& in ) {
			std::vector<TrajectorySample> ahead( made.horizons );
			(void)made.predictor.predictHorizonsInto( in.velocityCmS, in.facingDeg * pi / 180.f, ahead );
			std::vector<orra::bench::Point> way{ made.walked.back() };
			for ( const TrajectorySample& sample : ahead )
				way.push_back( { sample.worldPosXYCm.x, sample.worldPosXYCm.y } );
			Figure out( "cm" );
			out.line( "quiet", made.walked, "Walked" ).line( "first", way, "Ahead" ).dot( "second", made.walked.back() );
			return out;
		} )
		.over( "velocityCmS.x", { { 0., 0. }, { .3, 0. }, { .3, 280. }, { 1.5, 280. }, { 1.5, 0. } } )
		.over( "velocityCmS.y", { { .9, 0. }, { .9, 280. }, { 2.1, 280. }, { 2.1, 0. } } )
		.over( "facingDeg", { { .9, 0. }, { .9, 45. }, { 1.5, 45. }, { 1.5, 90. } } )
		.during( 3., 60. );

	bind.at( "OrraMetal/Engine/Animation/Frontier/ProceduralAnimationModifiers.hpp",
			 "Notify events fired in one step of any length", "Notifies" )
		.config<ProceduralAnimationModifiersConfig>()
		.input<Cycle>()
		.limit( "durationSec", .05, 10. )
		.limit( "stepSec", 0., 10. )
		.make( []( const ProceduralAnimationModifiersConfig& config, const Cycle& in ) {
			Notifying made;
			made.track.configure( config.maxNotifiesPerTrack );
			made.track.durationSec = in.durationSec;
			made.track.looping = in.looping;
			// The four markers of the engine's test.
			(void)made.track.addMarker( { 0.f, AnimNotifyKind::Footstep, 0, 1, 1.f } );
			(void)made.track.addMarker( { .25f, AnimNotifyKind::WeaponSwoosh, 0, 2, .9f } );
			(void)made.track.addMarker( { .5f, AnimNotifyKind::Footstep, 1, 3, 1.f } );
			(void)made.track.addMarker( { .85f, AnimNotifyKind::ClothGust, 0, 4, .7f } );
			return made;
		} )
		.answer( []( Notifying made, const Cycle& in ) {
			std::array<FiredAnimNotify, 64> fired{};
			Notified out;
			out.fired = AnimNotifyEvaluator::evaluateAndEmit( made.track, made.cursor, in.stepSec, 0, {}, {}, {}, 0.f, nullptr,
															  fired );
			out.clipTimeSec = made.cursor.totalTimeSec;
			for ( uint32_t i = 0; i < std::min<uint32_t>( out.fired, uint32_t( fired.size() ) ); ++i )
				out.notifies.push_back( { fired[i].marker.kind, fired[i].marker.normalizedTime,
										  float( double( fired[i].exactSimTimeNs ) * 1.e-9 ), fired[i].cycleIndex } );
			return out;
		} )
		.sweep( "stepSec", 0., 2.2 );

	bind.at( "OrraMetal/Engine/Animation/Frontier/SyncedInteractionWarp.hpp", "Vault warp onto an obstacle of any height" )
		.config<SyncedInteractionWarpConfig>()
		.input<Vault>()
		.limit( "obstacleHeightCm", 0., 300. )
		.make( []() { return Vaulter{}; } )
		.answer( []( const Vaulter& made, const Vault& in, const SyncedInteractionWarpConfig& config )
					 -> fx::Result<Vaulted, SyncWarpError> {
			using Warped = fx::Result<Vaulted, SyncWarpError>;
			const auto plan = made.plan( in, config );
			if ( !plan )
				return Warped::failure( plan.error() );
			PoseBuffer pose;
			pose.resize( made.skeleton.boneCount() );
			const WarpEvalResult out = plan.value().evaluate( in.normalizedTime01, pose );
			return Warped::success( { out.lowestBodyWorldZCm, out.contactResidualErrorCm, out.contactIkWeight,
									  out.rootWorldTransform.pos, out.effectorWorldPosCm } );
		} )
		.figure( []( const Vaulter& made, const Vault& in, const SyncedInteractionWarpConfig& config ) {
			const auto plan = made.plan( in, config );
			Figure out( "cm" );
			out.line( "ground", { { -60., 0. }, { 280., 0. } } );
			// The hand comes down at 95 cm along the way and the top's middle is at 120.
			out.box( "ground", { 95., 0. }, { 145., in.obstacleHeightCm }, "Wall" );
			if ( !plan )
				return out;
			PoseBuffer pose;
			pose.resize( made.skeleton.boneCount() );
			for ( const float at : { .15f, in.normalizedTime01, .68f, .92f } ) {
				const WarpEvalResult warped = plan.value().evaluate( at, pose );
				drawBody( out, pose, From::Side, at != in.normalizedTime01, warped.rootWorldTransform );
			}
			return out;
		} )
		.sweep( "obstacleHeightCm", 40., 200. );

	bind.at( "OrraMetal/Engine/Animation/Frontier/SyncedInteractionWarp.hpp", "Two fighters' blades brought to one point",
			 "Clash" )
		.config<SyncedInteractionWarpConfig>()
		.input<Clash>()
		.limit( "bladeLengthCm", 0., 120. )
		.make( []() { return Fighters{}; } )
		.answer( []( Fighters made, const Clash& in, const SyncedInteractionWarpConfig& config )
					 -> fx::Result<Clashed, SyncWarpError> {
			using Met = fx::Result<Clashed, SyncWarpError>;
			const auto met = made.meet( in, config );
			if ( !met )
				return Met::failure( met.error() );
			const auto told = []( const SyncedActorEvalResult& actor ) {
				return Fighter{ actor.contactErrorCm, actor.contactIkWeight, actor.contactPointWorldPosCm,
								actor.rootWorldTransform.pos };
			};
			return Met::success( { told( met.value()[0] ), told( met.value()[1] ) } );
		} )
		.figure( []( Fighters made, const Clash& in, const SyncedInteractionWarpConfig& config ) {
			Figure out( "cm" );
			if ( const auto met = made.meet( in, config ); met ) {
				for ( size_t i = 0; i < 2; ++i ) {
					const SyncedActorEvalResult& actor = met.value()[i];
					drawBody( out, made.poses[i], From::Side, false, actor.rootWorldTransform );
					out.line( "third", { { actor.endBoneWorldPosCm.x, actor.endBoneWorldPosCm.z },
										 { actor.contactPointWorldPosCm.x, actor.contactPointWorldPosCm.z } },
							  "Blade" );
				}
				out.dot( "fourth", { in.clashPosCm.x, in.clashPosCm.z }, "Contact" );
			}
			return out;
		} )
		.sweep( "normalizedTime01", 0., 1. );
} };

} // namespace
