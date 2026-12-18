// Rigging of bodies that are not a person's: four legs and more, none, wings, arms without bones, and cloth that
// hangs from them.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Rigging/Creatures/NonHumanoidRiggingAndAnim.hpp"

#include <array>
#include <string_view>
#include <vector>

using namespace engine::rigging::creatures;
using orra::bench::Figure;
using orra::bench::Point;

namespace {

constexpr const char* header = "OrraMetal/Engine/Rigging/Creatures/NonHumanoidRiggingAndAnim.hpp";

[[nodiscard]] Point side( simd_float3 at ) { return { at.x, at.z }; }
[[nodiscard]] Point front( simd_float3 at ) { return { at.y, at.z }; }
[[nodiscard]] Point above( simd_float3 at ) { return { at.x, at.y }; }

// --- Four legs -------------------------------------------------------------------------------------------

struct Ground {
	float forwardSpeedMps = 1.f;
	float hipHeightM = .85f, wheelbaseM = 1.25f, strideLengthM = 1.4f;
	float frontRiseM = 0.f;
	// Whether the body is carried forward at the speed the solver is told, or held in place as the engine's test
	// holds it.
	bool travels = true;
};

struct Quadruped {
	QuadrupedState state;
	simd_float3 rootPos{};
	// Where the front left paw has been since it last came down: one place, if it is planted.
	std::vector<Point> stance;
};

struct Gait {
	QuadrupedGaitId dominantGait{};
	float froudeSpeed = 0.f, dutyFactor = 0.f;
	float walk01 = 0.f, trot01 = 0.f, canter01 = 0.f, gallop01 = 0.f;
	float spinalFlexRad = 0.f, pelvicPitchRad = 0.f;
	bool frontLeftGrounded = false, frontRightGrounded = false, hindLeftGrounded = false, hindRightGrounded = false;
	simd_float3 frontLeftPawPosM{};
	bool frontLeftReachable = false;
};

// --- Six and eight ---------------------------------------------------------------------------------------

struct Crawl {
	uint32_t legs = 6;
	ArthropodGaitMode gaitMode = kArthropodGaitAlternatingTripod;
	float forwardSpeedMps = .6f;
	simd_float3 comOffsetLocalM{}, surfaceNormal{ 0.f, 0.f, 1.f };
	// Whether the body is carried forward at that speed, or held in place as the engine's test holds it.
	bool travels = true;
};

struct Arthropod {
	ArthropodState state;
	simd_float3 bodyPos{ 0.f, 0.f, .25f };
	// Where the first foot has been since it last came down.
	std::vector<Point> stance;
};

struct Support {
	uint32_t legCount = 0, groundedLegCount = 0, supportHullVertexCount = 0;
	float stabilityMarginM = 0.f, dutyFactor = 0.f;
	bool isStaticallyStable = false;
	simd_float3 comCorrectionWorldM{}, bodyUp{};
	bool firstFootGrounded = false;
	simd_float3 firstFootPosM{};
};

// --- None ------------------------------------------------------------------------------------------------

struct Slither {
	float forwardSpeedMps = 0.f, totalForwardDisplacementM = 0.f;
	simd_float3 comWorldPosM{};
	std::vector<float> curvatureRadPerM;
};

// --- Wings -----------------------------------------------------------------------------------------------

struct Wing {
	float wingspanM = 0.f, elevationRad = 0.f, figure8SweepRad = 0.f, wristFoldRad = 0.f, featherSplayRad = 0.f;
	bool isDownstroke = false;
	simd_float3 leftWingtipPosM{};
};

// --- An arm without bones, and what hangs ------------------------------------------------------------------

struct Reach {
	simd_float3 reachTargetPosM{ .9f, .45f, 1.25f }, externalAccelMps2{ 0.f, 0.f, -2.f };
	float reachBlend01 = 0.f, graspCurl01 = 0.f;
	uint32_t graspSegmentCount = 5;
};

struct Tip {
	float tipErrorM = 0.f, cumulativeCurlRad = 0.f, maxSegmentLengthErrorM = 0.f;
	simd_float3 tipPosM{};
};

struct Wind {
	simd_float3 windMps{};
	float stiffness = 22.f, damping = 8.f, gravityScale = 1.f, windDragScale = 1.2f;
	// The wearer's trunk, a capsule behind which the cloth hangs.
	bool torso = true;
};

struct Cape {
	SecondaryChainState chain;
	std::array<SecondaryColliderGpu, 2> colliders{};
};

struct Hanging {
	simd_float3 tipPosM{};
	float maxColliderPenetrationM = 0.f, maxConstraintLengthErrorM = 0.f;
	uint32_t collisionPushCount = 0;
};

// The cape of the engine's test: eight nodes down the back, a trunk and a shoulder.
[[nodiscard]] Cape cape() {
	Cape out;
	std::array<simd_float3, 8> rest{};
	for ( uint32_t i = 0; i < rest.size(); ++i )
		rest[i] = { -.05f * float( i ), 0.f, -.14f * float( i ) };
	out.chain.initChain( { 0.f, 0.f, 1.5f }, Quat4::identity(), rest, .03f, .12f );
	SecondaryColliderGpu& trunk = out.colliders[0];
	trunk.ax = trunk.bx = .05f;
	trunk.az = .75f;
	trunk.bz = 1.38f;
	trunk.radius = .24f;
	trunk.kind = kSecondaryColliderCapsule;
	SecondaryColliderGpu& shoulder = out.colliders[1];
	shoulder.ax = .08f;
	shoulder.az = 1.34f;
	shoulder.radius = .12f;
	shoulder.kind = kSecondaryColliderSphere;
	return out;
}

const orra::bench::Bound creatures{ []( orra::bench::Bindings& bind ) {
	bind.at( header, "Quadruped gaits from walk to gallop by speed" )
		.config<NonHumanoidRiggingAndAnimConfig>()
		.input<Ground>()
		.limit( "forwardSpeedMps", 0., 15. )
		.limit( "hipHeightM", .2, 2. )
		.limit( "frontRiseM", -.6, .6 )
		.make( []() { return Quadruped{}; } )
		.step( []( Quadruped& made, const Ground& in, const NonHumanoidRiggingAndAnimConfig& config, float dt ) {
			// Whoever moves the body tells the solver where it is and how fast it goes.
			if ( in.travels )
				made.rootPos.x += in.forwardSpeedMps * dt;
			QuadrupedInput input;
			input.rootPos = made.rootPos;
			input.forwardSpeedMps = in.forwardSpeedMps;
			input.hipHeightM = in.hipHeightM;
			input.wheelbaseM = in.wheelbaseM;
			input.strideLengthM = in.strideLengthM;
			input.groundHeightsM = { in.frontRiseM, in.frontRiseM, 0.f, 0.f };
			stepQuadrupedLocomotion( made.state, input, dt, config );
			if ( !made.state.legGrounded[kQuadLegFrontLeft] )
				made.stance.clear();
			else
				made.stance.push_back( side( made.state.legIk[kQuadLegFrontLeft].pawPos ) );
		} )
		.answer( []( const Quadruped& made ) {
			const QuadrupedState& state = made.state;
			return Gait{ state.dominantGait,		state.froudeSpeed,	   state.dutyFactor,		state.gaitWeights[0],
						 state.gaitWeights[1],		state.gaitWeights[2],  state.gaitWeights[3],	state.spinalFlexRad,
						 state.pelvicPitchRad,		state.legGrounded[0] != 0, state.legGrounded[1] != 0, state.legGrounded[2] != 0,
						 state.legGrounded[3] != 0, state.legIk[0].pawPos, state.legIk[0].reachable };
		} )
		.over( "forwardSpeedMps", { { 0., .4 }, { 8., 8.4 } } )
		.over( "frontRiseM", { { 1., 0. }, { 2., .3 }, { 3., 0. } } )
		.during( 8., 60. )
		.figure( []( const Quadruped& made, const Ground& in ) {
			Figure out( "m" );
			const auto& legs = made.state.legIk;
			const float middle = made.state.pelvisPos.x;
			out.line( "ground", { { middle - in.wheelbaseM, 0. }, { middle, 0. }, { middle, in.frontRiseM },
								  { middle + in.wheelbaseM, in.frontRiseM } } );
			out.line( "solid", { side( legs[2].hipPos ), side( made.state.pelvisPos ), side( legs[0].hipPos ) }, "Back" );
			static constexpr std::string_view tones[] = { "first", "second", "first", "second" };
			static constexpr std::string_view names[] = { "Front left", "Front right", "Hind left", "Hind right" };
			for ( size_t i = 0; i < legs.size(); ++i )
				out.line( tones[i], { side( legs[i].hipPos ), side( legs[i].kneePos ), side( legs[i].hockPos ), side( legs[i].pawPos ) },
						  names[i] );
			if ( made.stance.size() > 1 )
				out.line( "fourth", made.stance, "Front left stance" );
			return out;
		} );

	bind.at( header, "Tripod and wave gaits with the support polygon", "Arthropod" )
		.config<NonHumanoidRiggingAndAnimConfig>()
		.input<Crawl>()
		// The engine keeps eight legs at most, and says how many it took.
		.limit( "legs", 2, 16 )
		.limit( "forwardSpeedMps", 0., 3. )
		.make( []() { return Arthropod{}; } )
		.step( []( Arthropod& made, const Crawl& in, const NonHumanoidRiggingAndAnimConfig& config, float dt ) {
			// Whoever moves the body tells the solver where it is and how fast it goes.
			if ( in.travels )
				made.bodyPos.x += in.forwardSpeedMps * dt;
			ArthropodInput input;
			input.bodyPos = made.bodyPos;
			input.legCount = in.legs;
			input.gaitMode = in.gaitMode;
			input.forwardSpeedMps = in.forwardSpeedMps;
			input.comOffsetLocal = in.comOffsetLocalM;
			input.targetSurfaceNormal = in.surfaceNormal;
			stepArthropodLocomotion( made.state, input, dt, config );
			if ( !made.state.legGrounded[0] )
				made.stance.clear();
			else
				made.stance.push_back( above( made.state.footWorldPos[0] ) );
		} )
		.answer( []( const Arthropod& made ) {
			const ArthropodState& state = made.state;
			return Support{ state.legCount,			state.groundedLegCount,	  state.supportHullVertexCount,
							state.stabilityMarginM, state.dutyFactor,		  state.isStaticallyStable,
							state.comCorrectionWorld, state.bodyUp,			  state.legGrounded[0] != 0,
							state.footWorldPos[0] };
		} )
		.over( "comOffsetLocalM.y", { { 0., 0. }, { 1., 0. }, { 2., .45 }, { 3., 0. } } )
		.during( 3., 120. )
		.figure( []( const Arthropod& made, const Crawl& in ) {
			const ArthropodState& state = made.state;
			// From above. The engine keeps the support polygon and the weight in the body's own frame.
			const auto placed = [&]( float forwardM, float leftM ) {
				return above( made.bodyPos + state.bodyForward * forwardM + state.bodyLeft * leftM );
			};
			Figure out( "m" );
			std::vector<Point> hull;
			for ( uint32_t i = 0; i < state.supportHullVertexCount; ++i )
				hull.push_back( placed( state.supportHull2d[i].x, state.supportHull2d[i].y ) );
			if ( hull.size() > 2 )
				out.area( "glass", hull, "Support" );
			for ( uint32_t i = 0; i < state.legCount; ++i )
				out.dot( state.legGrounded[i] ? "first" : "quiet", above( state.footWorldPos[i] ) );
			if ( made.stance.size() > 1 )
				out.line( "fourth", made.stance, "First foot's stance" );
			out.dot( "second", placed( in.comOffsetLocalM.x, in.comOffsetLocalM.y ), "Weight" );
			return out;
		} );

	bind.at( header, "Slithering on anisotropic belly friction", "Serpentine" )
		.config<NonHumanoidRiggingAndAnimConfig>()
		.input<SerpentineInput>()
		.limit( "segmentCount", 4, 48 )
		.limit( "bodyLengthM", .2, 10. )
		.limit( "bodyMassKg", .05, 200. )
		.limit( "waveAmplitudeScale", 0., 3. )
		.limit( "waveFrequencyScale", 0., 3. )
		.make( []() { return SerpentineState{}; } )
		.step( []( SerpentineState& state, const SerpentineInput& in, const NonHumanoidRiggingAndAnimConfig& config, float dt ) {
			stepSerpentineLocomotion( state, in, dt, config );
		} )
		.answer( []( const SerpentineState& state ) {
			return Slither{ state.forwardSpeedMps, state.totalForwardDisplacementM, state.comWorldPos,
							{ state.curvatureRadPerM.begin(), state.curvatureRadPerM.begin() + state.segmentCount } };
		} )
		.over( "aquaticMode", { { 0., 0. }, { 4., 1. } } )
		.line( "curvatureRadPerM", "bodyShare", 0., 1. )
		.during( 6., 60. )
		.figure( []( const SerpentineState& state ) {
			std::vector<Point> body;
			for ( uint32_t i = 0; i < state.segmentCount; ++i )
				body.push_back( above( state.worldSegments[i] ) );
			Figure out( "m" );
			out.line( "first", body, "Body" ).dot( "second", body.front(), "Head" );
			return out;
		} );

	bind.at( header, "Figure-eight wing stroke with folded upstroke", "Wing" )
		.config<NonHumanoidRiggingAndAnimConfig>()
		.input<AvianWingInput>()
		.limit( "primaryFeatherCount", 1, 12 )
		.limit( "humerusLenM", .05, 2. )
		.limit( "radiusLenM", .05, 2. )
		.limit( "manusLenM", .05, 2. )
		.answer( []( const AvianWingInput& in, const NonHumanoidRiggingAndAnimConfig& config ) {
			const AvianWingPose pose = evaluateAvianWingRig( in, config );
			return Wing{ pose.wingspanM,	   pose.elevationRad, pose.figure8SweepRad, pose.wristFoldRad,
						 pose.featherSplayRad, pose.isDownstroke, pose.left.wingtip };
		} )
		.figure( []( const AvianWingInput& in, const NonHumanoidRiggingAndAnimConfig& config ) {
			const AvianWingPose pose = evaluateAvianWingRig( in, config );
			Figure out( "m" );
			for ( const AvianSingleWingPose* wing : { &pose.left, &pose.right } ) {
				for ( uint32_t i = 0; i < wing->primaryFeatherCount; ++i )
					out.line( "quiet", { front( wing->wrist ), front( wing->primaryFeatherTips[i] ) } );
				out.line( wing == &pose.left ? "first" : "second",
						  { front( wing->shoulder ), front( wing->elbow ), front( wing->wrist ), front( wing->wingtip ) },
						  wing == &pose.left ? "Left" : "Right" );
			}
			out.line( "solid", { front( pose.left.shoulder ), front( pose.right.shoulder ) } );
			return out;
		} )
		.sweep( "wingPhase01", 0., 1. );

	bind.at( header, "Tentacle reach and grasp curl", "Tentacle" )
		.config<NonHumanoidRiggingAndAnimConfig>()
		.input<Reach>()
		.make( []() {
			TentacleChainState made;
			made.initStraight( { 0.f, 0.f, 1.f }, { 1.f, 0.f, 0.f }, 12, .15f );
			return made;
		} )
		.step( []( TentacleChainState& state, const Reach& in, const NonHumanoidRiggingAndAnimConfig& config, float dt ) {
			TentacleStepInput input;
			input.rootPos = { 0.f, 0.f, 1.f };
			input.externalAccelMps2 = in.externalAccelMps2;
			input.reachTargetPos = in.reachTargetPosM;
			input.reachBlend01 = in.reachBlend01;
			input.graspCurl01 = in.graspCurl01;
			input.graspSegmentCount = in.graspSegmentCount;
			input.graspAxis = { 0.f, 1.f, 0.f };
			stepTentacleChain( state, input, dt, config );
		} )
		.answer( []( const TentacleChainState& state ) {
			return Tip{ state.tipErrorM, state.cumulativeCurlRad, state.maxSegmentLengthErrorM, state.positions[state.nodeCount - 1] };
		} )
		.over( "reachBlend01", { { 0., 0. }, { 1.5, 0. }, { 2.5, 1. } } )
		.over( "graspCurl01", { { 3., 0. }, { 4., 1. } } )
		.during( 4.5, 60. )
		.figure( []( const TentacleChainState& state, const Reach& in ) {
			std::vector<Point> arm;
			for ( uint32_t i = 0; i < state.nodeCount; ++i )
				arm.push_back( side( state.positions[i] ) );
			Figure out( "m" );
			out.line( "first", arm, "Arm" ).dot( "second", side( in.reachTargetPosM ), "Target" );
			return out;
		} );

	bind.at( header, "Cape on a spring chain in the wind", "Secondary chain" )
		.config<NonHumanoidRiggingAndAnimConfig>()
		.input<Wind>()
		.limit( "stiffness", 0., 400. )
		.limit( "damping", 0., 60. )
		.make( []() { return cape(); } )
		.step( []( Cape& made, const Wind& in, const NonHumanoidRiggingAndAnimConfig& config, float dt ) {
			SecondaryChainParams params;
			params.stiffness = in.stiffness;
			params.damping = in.damping;
			params.gravityScale = in.gravityScale;
			params.windDragScale = in.windDragScale;
			stepSecondaryChain( made.chain, params, simd_float3{ 0.f, 0.f, 1.5f }, Quat4::identity(), in.windMps,
								std::span<const SecondaryColliderGpu>( made.colliders ).first( in.torso ? 2 : 0 ), dt, config );
		} )
		.answer( []( const Cape& made ) {
			return Hanging{ made.chain.positions[made.chain.nodeCount - 1], made.chain.maxColliderPenetrationM,
							made.chain.maxConstraintLengthErrorM, made.chain.collisionPushCount };
		} )
		.over( "windMps.x", { { 0., 0. }, { 1., 0. }, { 1.5, 16. }, { 3., 16. }, { 3.5, -14. }, { 5., -14. }, { 5.5, 0. } } )
		.during( 7., 60. )
		.figure( []( const Cape& made, const Wind& in ) {
			std::vector<Point> cloth;
			for ( uint32_t i = 0; i < made.chain.nodeCount; ++i )
				cloth.push_back( side( made.chain.positions[i] ) );
			Figure out( "m" );
			const SecondaryColliderGpu& trunk = made.colliders[0];
			if ( in.torso )
				out.box( "ground", { trunk.ax - trunk.radius, trunk.az }, { trunk.ax + trunk.radius, trunk.bz }, "Trunk" );
			out.line( "first", cloth, "Cape" );
			return out;
		} );
} };

} // namespace
