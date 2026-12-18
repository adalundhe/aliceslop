// Camera: the game's camera stack, a follow arm, a lock-on and an aim layer blended with shake.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Camera/CameraDirector.hpp"

#include <cmath>
#include <vector>

using namespace engine::camera;
using orra::bench::Figure;
using orra::bench::Moment;
using orra::bench::Point;

namespace {

struct Play {
	// The player walks on the ground; a lock-on target stands further on.
	float playerXCm = 0.f, playerYCm = 0.f, targetXCm = 800.f, targetYCm = 300.f;
	bool hasLockOnTarget = false, isAiming = false;
	float aimFocusDistCm = 500.f;
	// A wall across the world at this x, which the follow arm's probe can hit.
	bool wall = true;
	float wallXCm = -150.f;
	// A blow that shakes the camera, once.
	float traumaAtSec = 3.f, trauma01 = .8f;
};

struct Framed {
	simd_float3 positionCm{}, forward{};
	float armLengthCm = 0.f, focalLengthMm = 0.f, focusDistanceCm = 0.f, apertureFStop = 0.f, trauma01 = 0.f;
};

// The world the camera's probe sees: one plane across x.
bool castAtWall( const void* context, simd_float3 originCm, simd_float3 unitDir, float maxDistCm, float& outHitDistCm ) noexcept {
	const float wallXCm = *static_cast<const float*>( context );
	if ( std::abs( unitDir.x ) < 1e-6f )
		return false;
	const float along = ( wallXCm - originCm.x ) / unitDir.x;
	if ( along < 0.f || along > maxDistCm )
		return false;
	outHitDistCm = along;
	return true;
}

struct Shot {
	CameraDirector director;
	float wallXCm = 0.f;
	Play last;
	// Where the camera has been, for the drawing.
	std::vector<simd_float3> path;

	explicit Shot( const CameraDirectorConfig& config ) : director( config ) {}

	Framed step( const Play& in, const Moment& now ) {
		CameraDirector::UpdateInputs update;
		update.playerPosCm = { in.playerXCm, in.playerYCm, 0.f };
		update.lockOnTargetCm = { in.targetXCm, in.targetYCm, 0.f };
		update.hasLockOnTarget = in.hasLockOnTarget;
		update.isAiming = in.isAiming;
		update.aimFocusDistCm = in.aimFocusDistCm;
		update.dtSec = float( now.dt );
		wallXCm = in.wallXCm;
		if ( in.wall ) {
			update.collision.cast = &castAtWall;
			update.collision.context = &wallXCm;
		}
		if ( in.trauma01 > 0.f && in.traumaAtSec >= now.seconds && in.traumaAtSec < now.seconds + now.dt )
			director.traumaShake().addTrauma( in.trauma01 );
		const CameraPose pose = director.update( update );
		last = in;
		path.push_back( pose.positionCm );
		return { pose.positionCm,
				 pose.forward(),
				 director.followRig().currentArmLengthCm,
				 pose.lens.focalLengthMm,
				 pose.lens.focusDistanceCm,
				 pose.lens.apertureFStop,
				 director.traumaShake().trauma() };
	}
};

const orra::bench::Bound camera{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Camera/CameraDirector.hpp", "Follow arm, lock-on and aim layers with trauma shake" )
		.config<CameraDirectorConfig>()
		.input<Play>()
		.limit( "trauma01", 0., 1. )
		.limit( "aimFocusDistCm", 10., 10000. )
		.make( []( const CameraDirectorConfig& config ) { return Shot( config ); } )
		.step( []( Shot& made, const Play& in, const Moment& now ) { return made.step( in, now ); } )
		// The player walks away from the wall; a target is locked on, released, then the player aims.
		.over( "playerXCm", { { 0., 0. }, { 4., 600. } } )
		.over( "hasLockOnTarget", { { 1.8, 0. }, { 1.8, 1. }, { 5., 1. }, { 5., 0. } } )
		.over( "isAiming", { { 5.6, 0. }, { 5.6, 1. }, { 7.2, 1. }, { 7.2, 0. } } )
		.during( 8.5, 60. )
		.figure( []( const Shot& made ) {
			// From above: the wall, the player, the target, and the camera's path and view.
			Figure figure( "cm" );
			if ( made.last.wall )
				figure.line( "ground", { { made.last.wallXCm, -500. }, { made.last.wallXCm, 500. } }, "Wall" );
			std::vector<Point> path;
			for ( const simd_float3& at : made.path )
				path.push_back( { at.x, at.y } );
			figure.line( "quiet", path, "Camera path" );
			figure.dot( "solid", { made.last.playerXCm, made.last.playerYCm }, "Player" );
			if ( made.last.hasLockOnTarget )
				figure.dot( "second", { made.last.targetXCm, made.last.targetYCm }, "Target" );
			const CameraPose& pose = made.director.currentPose();
			const simd_float3 view = pose.positionCm + 150.f * pose.forward();
			figure.line( "first", { { pose.positionCm.x, pose.positionCm.y }, { view.x, view.y } }, "View" );
			figure.dot( "first", { pose.positionCm.x, pose.positionCm.y }, "Camera" );
			return figure;
		} );
} };

} // namespace
