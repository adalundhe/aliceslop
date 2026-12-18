// Cinematics: a cutscene that takes the camera from the game, plays its shots, and hands the camera back.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Cinematics/Sequencer.hpp"

#include <memory>
#include <vector>

using namespace engine::cinematics;
using engine::camera::CameraLens;
using engine::camera::CameraPose;
using orra::bench::Figure;
using orra::bench::Moment;
using orra::bench::Point;

namespace {

struct Handoff {
	// How long the cutscene takes to blend in from the game's camera, and how the game's camera moves meanwhile.
	float blendInSec = .6f;
	bool autoBlendOut = true;
	float liveVelXCmPerSec = 80.f, liveVelYCmPerSec = 20.f;
};

struct Played {
	simd_float3 positionCm{}, velocityCmPerSec{};
	float focalLengthMm = 0.f, blendWeight = 0.f;
	uint32_t shotId = 0;
	HandoffPhase handoffPhase = HandoffPhase::Inactive;
	bool cutOccurred = false, valid = false;
	simd_float3 livePositionCm{};
};

const CameraLens gameLens{ 35.f, 36.f, 2.8f, 320.f, 2.f, 100000.f };
const CameraLens cineLens{ 55.f, 36.f, 1.8f, 210.f, 2.f, 100000.f };

// The game's camera of the engine's test: moving at a constant velocity past the scene.
[[nodiscard]] LiveCameraInput liveAt( const Handoff& in, double seconds ) {
	const simd_float3 velocity{ in.liveVelXCmPerSec, in.liveVelYCmPerSec, 0.f };
	LiveCameraInput live;
	live.pose = CameraPose::lookAt( simd_float3{ -140.f, -340.f, 175.f } + velocity * float( seconds ),
									simd_float3{ 80.f, 0.f, 150.f } + velocity * float( seconds ), gameLens );
	live.velocityCmPerSec = velocity;
	return live;
}

// The test's dialogue sequence, with a cut to a closer shot on the same side of the line as its second.
struct Cutscene {
	SequenceAsset asset;
	SequencePlayer player;
	SequenceEvaluation evaluation;
	Handoff handoff;
	std::vector<simd_float3> path;
	uint64_t binaryBytes = 0;

	Cutscene( const SequencerConfig& config, const Handoff& in )
		: asset( SequenceBuilder( 77u, "DialogueHandoff" )
					 .setFrameRate( FrameRate::fps60() )
					 .setDurationSeconds( 3. )
					 .setBlendIn( .6f, HandoffBlendMode::QuinticC2 )
					 .setBlendOut( .6f, HandoffBlendMode::QuinticC2 )
					 .addCameraLookAt( 0., { 120.f, -260.f, 165.f }, { 100.f, 40.f, 155.f }, cineLens )
					 .addCameraLookAt( 1.5, { 240.f, -190.f, 172.f }, { 120.f, 40.f, 155.f }, cineLens )
					 .addCameraCut( 2., { 190.f, -110.f, 165.f }, { 110.f, 40.f, 158.f }, 1u, cineLens )
					 .addCameraLookAt( 3., { 215.f, -130.f, 163.f }, { 110.f, 40.f, 158.f }, cineLens, 0.f, 0.f, 1u )
					 .build() ),
		  player( config ), handoff( in ) {
		binaryBytes = serializeSequenceBinary( asset ).size();
		player.bind( asset );
		player.prepare( evaluation );
		player.playWithBlendIn( liveAt( in, 0. ), in.blendInSec, in.autoBlendOut );
	}

	Played step( const Moment& now ) {
		const LiveCameraInput live = liveAt( handoff, now.seconds + now.dt );
		player.step( now.dt, evaluation, nullptr, &live );
		const CameraEvalSample& camera = evaluation.camera;
		path.push_back( camera.pose.positionCm );
		return { camera.pose.positionCm,
				 camera.velocityCmPerSec,
				 camera.pose.lens.focalLengthMm,
				 camera.blendWeight,
				 camera.shotId,
				 camera.handoffPhase,
				 camera.cutOccurred,
				 camera.valid,
				 live.pose.positionCm };
	}
};

const orra::bench::Bound cinematics{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Cinematics/Sequencer.hpp", "Cutscene blended in from the game camera and back" )
		.config<SequencerConfig>()
		.input<Handoff>()
		.limit( "blendInSec", 0., 5. )
		.limit( "liveVelXCmPerSec", -1000., 1000. )
		.limit( "liveVelYCmPerSec", -1000., 1000. )
		.make( []( const SequencerConfig& config, const Handoff& in ) { return std::make_unique<Cutscene>( config, in ); } )
		.step( []( Cutscene& made, const Moment& now ) { return made.step( now ); } )
		.answer( "binaryBytes", []( const Cutscene& made ) { return made.binaryBytes; } )
		.during( 4.2, 60. )
		.figure( []( const Cutscene& made ) {
			// From above: the two actors' marks, the camera's path and where it is now.
			Figure figure( "cm" );
			std::vector<Point> path;
			for ( const simd_float3& at : made.path )
				path.push_back( { at.x, at.y } );
			figure.line( "quiet", path, "Camera path" );
			figure.dot( "solid", { 100., 40. }, "Subject" ).dot( "solid", { 160., 40. } );
			const simd_float3 now = made.evaluation.camera.pose.positionCm;
			figure.dot( "first", { now.x, now.y }, "Camera" );
			return figure;
		} );
} };

} // namespace
