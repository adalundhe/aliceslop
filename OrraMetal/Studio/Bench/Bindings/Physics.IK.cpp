// Physics: legs that find the ground, and a spine that turns to look.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/IK/TerrainIK.hpp"

#include <array>
#include <cmath>
#include <numbers>
#include <span>
#include <string>
#include <vector>

using namespace engine::physics;
using namespace engine::physics::ik;
using collision::ConvexShape;
using orra::bench::Figure;

namespace {

constexpr float radPerDeg = std::numbers::pi_v<float> / 180.f;

// A slab is one box, and its top is the ground. The same slab as a hull is what a rock or a fitted mesh is.
enum class Ground { Box, Hull };

// Somebody standing. The ground under the left foot is this much above the ground under the right, and all of it
// rises forwards by the slope. The legs are those of the engine's own test.
struct Stance {
	float slopeDeg = 0.f, leftStepCm = 0.f;
	Ground ground = Ground::Box;
	float gaitPhase = .3f;
	float hipHeightCm = 88.f, footSpreadCm = 22.f;
	V3 rootVelMps{};
};

struct Standing {
	TerrainProbeScene scene;
	TerrainIkSolver solver;
	TerrainIkOutput out;
	uint32_t footsteps = 0;
};

// One leg, as the solver left it.
struct Leg {
	bool grounded = false;
	float anklePitchRad = 0.f, ankleRollRad = 0.f, toeBreakAngleRad = 0.f;
	float reachRatio = 0.f, footPenetrationCm = 0.f;
	// Where its probe met the ground, to hold the ankle against.
	V3 terrainPointCm{};
	V3 kneeWorldCm{}, ankleWorldCm{}, heelWorldCm{}, toeWorldCm{};
};

struct Posed {
	float pelvisDropCm = 0.f, pelvisPitchRad = 0.f, pelvisRollRad = 0.f;
	V3 adjustedPelvisPosCm{};
	Leg left, right;
	uint32_t footstepEvents = 0;
};

[[nodiscard]] Leg told( const LimbSolution& limb ) {
	return { limb.grounded,			 limb.anklePitchRad,	 limb.ankleRollRad, limb.toeBreakAngleRad, limb.reachRatio,
			 limb.footPenetrationCm, limb.terrain.pointCm, limb.kneeWorldCm,  limb.ankleWorldCm,	   limb.heelWorldCm,
			 limb.toeWorldCm };
}

// The ground under one foot, a slab three metres long that passes through the middle at this height.
[[nodiscard]] TerrainCollider slab( uint64_t id, const Stance& in, float sideCm, float heightCm ) {
	const float slope = in.slopeDeg * radPerDeg;
	const V3 half{ 150.f, 40.f, 10.f };
	TerrainCollider out;
	out.id = id;
	if ( in.ground == Ground::Hull ) {
		std::array<V3, 8> corners;
		for ( uint32_t i = 0; i < 8; ++i )
			corners[i] = half * V3{ i & 1 ? 1.f : -1.f, i & 2 ? 1.f : -1.f, i & 4 ? 1.f : -1.f };
		out.shape = ConvexShape::makeHull( corners );
	} else {
		out.shape = ConvexShape::makeBox( half );
	}
	// Turned about the left, which is +Y, a slope that rises forwards is a turn the other way.
	out.xf.rot = collision::rotate( rigid::identity, V3{ 0.f, -slope, 0.f } );
	out.xf.posCm = V3{ 0.f, sideCm, heightCm } - out.xf.toWorldDir( V3{ 0.f, 0.f, half.z } );
	return out;
}

// Something to look at from the end of a chain of four: the engine's own spine, neck and head.
struct Gaze {
	float targetYawDeg = 65.f, targetPitchDeg = 20.f, distanceCm = 250.f;
	float blendWeight = 1.f;
	std::array<float, 4> weight{ .20f, .25f, .25f, .30f };
	std::array<float, 4> maxYawRad{ .25f, .30f, .40f, .60f };
	std::array<float, 4> maxPitchRad{ .15f, .20f, .25f, .40f };
};

struct Turned {
	float requestedYawRad = 0.f, achievedYawRad = 0.f, requestedPitchRad = 0.f, achievedPitchRad = 0.f;
	float lowerSpineYawRad = 0.f, upperSpineYawRad = 0.f, neckYawRad = 0.f, headYawRad = 0.f;
	V3 finalAimDirWorld{};
};

// A leg of two bones reaching further and further.
struct Reach {
	float targetDistanceCm = 80.f;
	float upperLenCm = 44.f, lowerLenCm = 42.f, maxReachRatio = .985f;
};

const orra::bench::Bound legs{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/IK/TerrainIK.hpp", "Foot placement and pelvis adaptation on changing ground" )
		.config<TerrainIkConfig>()
		.input<Stance>()
		.limit( "slopeDeg", -50., 50. )
		.limit( "leftStepCm", -60., 60. )
		.limit( "gaitPhase", 0., 1. )
		.limit( "hipHeightCm", 40., 100. )
		.limit( "footSpreadCm", 10., 60. )
		.limit( "rootVelMps", -5., 5. )
		.make( []() { return std::make_unique<Standing>(); } )
		.step( []( Standing& made, const Stance& in, const TerrainIkConfig& config, float dt ) {
			const float side = .5f * in.footSpreadCm;
			const std::array ground{ slab( 1, in, 40.f, in.leftStepCm ), slab( 2, in, -40.f, 0.f ) };
			made.scene.setDynamicObstacles( ground );
			std::array<LimbConfig, 2> limbs{};
			for ( LimbConfig& limb : limbs ) {
				limb.upperLenCm = 44.f;
				limb.middleLenCm = 42.f;
			}
			limbs[0].hipLocalOffsetCm = { 0.f, side, 0.f };
			limbs[1].hipLocalOffsetCm = { 0.f, -side, 0.f };
			limbs[1].isLeftLimb = false;
			std::array<LimbInput, 2> feet{};
			feet[0].animFootPosCm = { 0.f, side, limbs[0].soleHeightCm };
			feet[1].animFootPosCm = { 0.f, -side, limbs[1].soleHeightCm };
			feet[0].gaitPhase = feet[1].gaitPhase = in.gaitPhase;
			made.out = made.solver.solve( made.scene, { 0.f, 0.f, in.hipHeightCm }, rigid::identity, in.rootVelMps, limbs,
										  feet, dt, config );
			made.footsteps += uint32_t( made.solver.footstepEvents().size() );
		} )
		.answer( []( const Standing& made ) {
			const TerrainIkOutput& out = made.out;
			return Posed{ out.pelvisDropCm,		   out.pelvisPitchRad,	  out.pelvisRollRad,	 out.adjustedPelvisPosCm,
						  told( out.limbs[0] ), told( out.limbs[1] ), made.footsteps };
		} )
		.figure( []( const Standing& made, const Stance& in ) {
			// Both legs from the side, and the ground under each.
			Figure drawn( "cm" );
			for ( uint32_t i = 0; i < 2; ++i ) {
				const LimbSolution& limb = made.out.limbs[i];
				const std::string_view tone = i ? "second" : "first";
				const float height = i ? 0.f : in.leftStepCm, rise = std::tan( in.slopeDeg * radPerDeg ) * 60.f;
				drawn.line( "ground", { { -60., height - rise }, { 60., height + rise } } );
				drawn.line( tone,
							{ { limb.hipWorldCm.x, limb.hipWorldCm.z },
							  { limb.kneeWorldCm.x, limb.kneeWorldCm.z },
							  { limb.ankleWorldCm.x, limb.ankleWorldCm.z } },
							i ? "right" : "left" );
				drawn.line( tone, { { limb.heelWorldCm.x, limb.heelWorldCm.z },
									{ limb.ankleWorldCm.x, limb.ankleWorldCm.z },
									{ limb.toeWorldCm.x, limb.toeWorldCm.z },
									{ limb.heelWorldCm.x, limb.heelWorldCm.z } } );
			}
			const V3 pelvis = made.out.adjustedPelvisPosCm;
			drawn.dot( "third", { pelvis.x, pelvis.z }, "pelvis" );
			return drawn;
		} )
		// The ground drops away under the left foot, comes up as a step, and then all of it tilts.
		.over( "leftStepCm", { { .5, 0. }, { .5, -20. }, { 1.5, -20. }, { 1.5, 18. }, { 2.5, 18. }, { 2.5, 0. } } )
		.over( "slopeDeg", { { 3., 0. }, { 4., 25. } } )
		.during( 4.5, 120. );

	bind.at( "OrraMetal/Engine/Physics/IK/TerrainIK.hpp", "Aim torsion shared along a spine", "Aim" )
		.input<Gaze>()
		.limit( "targetYawDeg", -180., 180. )
		.limit( "targetPitchDeg", -80., 80. )
		.limit( "distanceCm", 20., 2000. )
		.limit( "blendWeight", 0., 1. )
		.answer( []( const Gaze& in ) {
			std::array<AimSegment, 4> spine{};
			constexpr float heightCm[] = { 105.f, 125.f, 145.f, 160.f };
			for ( uint32_t i = 0; i < 4; ++i ) {
				spine[i].posCm = { 0.f, 0.f, heightCm[i] };
				spine[i].weight = in.weight[i];
				spine[i].maxYawRad = in.maxYawRad[i];
				spine[i].maxPitchRad = in.maxPitchRad[i];
			}
			const float yaw = in.targetYawDeg * radPerDeg, pitch = in.targetPitchDeg * radPerDeg;
			const V3 way{ std::cos( pitch ) * std::cos( yaw ), std::cos( pitch ) * std::sin( yaw ), std::sin( pitch ) };
			const AimTorsionResult aim = solveAimTorsion( spine, spine[3].posCm + in.distanceCm * way, V3{ 1.f, 0.f, 0.f },
														  V3{ 0.f, 0.f, 1.f }, in.blendWeight );
			return Turned{ aim.requestedYawRad,	   aim.achievedYawRad,	  aim.requestedPitchRad,
						   aim.achievedPitchRad,   spine[0].solvedYawRad, spine[1].solvedYawRad,
						   spine[2].solvedYawRad, spine[3].solvedYawRad, aim.finalAimDirWorld };
		} )
		.sweep( "targetYawDeg", -150., 150. );

	bind.at( "OrraMetal/Engine/Physics/IK/TerrainIK.hpp", "Two-bone reach with a soft knee-extension reserve", "Reach" )
		.input<Reach>()
		.limit( "targetDistanceCm", 1., 200. )
		.limit( "upperLenCm", 5., 100. )
		.limit( "lowerLenCm", 5., 100. )
		.limit( "maxReachRatio", .85, .999 )
		.answer( []( const Reach& in ) {
			return solveTwoBoneIK( V3{}, V3{ 0.f, 0.f, -in.targetDistanceCm }, in.upperLenCm, in.lowerLenCm,
								   V3{ 1.f, 0.f, 0.f }, in.maxReachRatio );
		} )
		.sweep( "targetDistanceCm", 1., 120. );
} };

} // namespace
