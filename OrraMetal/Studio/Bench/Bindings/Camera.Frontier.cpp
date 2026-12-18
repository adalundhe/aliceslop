// Camera, frontier genres: a split screen that divides as players part and joins as they meet, and a vehicle camera
// that widens with speed and looks into a drift.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Camera/Frontier/GenreCamerasAndFrontierCinematics.hpp"

#include <cmath>
#include <vector>

using namespace engine::camera::frontier;
using orra::bench::Figure;
using orra::bench::Point;

namespace {

// --- Split screen ------------------------------------------------------------------------------------------------

// Two players on the ground, in metres, as the engine's test moves them.
struct Players {
	float firstXM = -1.5f, firstYM = 0.f, secondXM = 1.5f, secondYM = 0.f;
};

struct Split {
	uint32_t layoutMode = 0;
	float splitFactor01 = 0.f;
	simd_float4 primarySplitAxisAndCenter{};
	simd_float4 firstViewportRectUv{}, secondViewportRectUv{};
	simd_float4 firstSeedAndWeight{}, secondSeedAndWeight{};
};

[[nodiscard]] DynamicSplitScreenInput playersOf( const Players& in ) {
	DynamicSplitScreenInput out;
	out.playerCount = 2;
	out.playerPositionsM[0] = simd_make_float3( in.firstXM, in.firstYM, 0.f );
	out.playerPositionsM[1] = simd_make_float3( in.secondXM, in.secondYM, 0.f );
	return out;
}

struct Screens {
	DynamicSplitScreenSolver solver;

	explicit Screens( const GenreCamerasAndFrontierCinematicsConfig& config ) : solver( config ) { solver.reset( playersOf( Players{} ) ); }
};

// --- Vehicle -----------------------------------------------------------------------------------------------------

struct Car {
	VehicleCameraMount mount = kVehicleMountChase;
};

// The chassis stays at the origin, as in the engine's test: the camera answers to its velocity.
struct Driving {
	float forwardSpeedMps = 0.f, lateralSpeedMps = 0.f, boostFovBonusDeg = 0.f;
};

struct Chased {
	float verticalFovDeg = 0.f, focalLengthMm = 0.f;
	simd_float3 positionM{}, forward{};
};

[[nodiscard]] VehicleCameraRig carOf( const GenreCamerasAndFrontierCinematicsConfig& config, const Car& in ) {
	VehicleCameraRig rig( config );
	rig.setMount( in.mount );
	rig.reset( VehicleCameraInput{} );
	return rig;
}

const orra::bench::Bound genres{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Camera/Frontier/GenreCamerasAndFrontierCinematics.hpp", "Dynamic Voronoi split screen as two players part" )
		.config<GenreCamerasAndFrontierCinematicsConfig>()
		.input<Players>()
		.make( []( const GenreCamerasAndFrontierCinematicsConfig& config ) { return Screens( config ); } )
		.step( []( Screens& made, const Players& in, float dt ) {
			const SplitScreenUniforms& out = made.solver.step( playersOf( in ), dt );
			return Split{ out.layoutMode,
						  out.splitFactor01,
						  out.primarySplitAxisAndCenter,
						  out.slices[0].viewportRectUv,
						  out.slices[1].viewportRectUv,
						  out.slices[0].seedAndWeight,
						  out.slices[1].seedAndWeight };
		} )
		// The test's moves: close, then 34 m apart on a diagonal, then back together.
		.over( "firstXM", { { 1., -1.5 }, { 3., -12. }, { 5., -12. }, { 6.5, -1. } } )
		.over( "firstYM", { { 1., 0. }, { 3., 12. }, { 5., 12. }, { 6.5, 0. } } )
		.over( "secondXM", { { 1., 1.5 }, { 3., 12. }, { 5., 12. }, { 6.5, 1. } } )
		.over( "secondYM", { { 1., 0. }, { 3., -12. }, { 5., -12. }, { 6.5, 0. } } )
		.during( 9., 60. )
		.figure( []( const Screens& made ) {
			// The screen, with the divider through its centre across the split axis, and where each player is seen.
			const SplitScreenUniforms& out = made.solver.currentUniforms();
			const simd_float4 axis = out.primarySplitAxisAndCenter;
			Figure figure( "screen" );
			figure.box( "ground", { 0., 0. }, { 1., 1. }, "Screen" );
			if ( out.splitFactor01 > 1e-3f ) {
				const double along = 2.;
				figure.line( "solid", { { axis.z - along * -axis.y, axis.w - along * axis.x }, { axis.z + along * -axis.y, axis.w + along * axis.x } }, "Divider" );
			}
			figure.dot( "first", { out.slices[0].seedAndWeight.x, out.slices[0].seedAndWeight.y }, "First" );
			figure.dot( "second", { out.slices[1].seedAndWeight.x, out.slices[1].seedAndWeight.y }, "Second" );
			return figure;
		} );

	bind.at( "OrraMetal/Engine/Camera/Frontier/GenreCamerasAndFrontierCinematics.hpp", "Vehicle camera widening with speed and leading a drift",
			 "Vehicle" )
		.config<GenreCamerasAndFrontierCinematicsConfig>()
		.input<Car>()
		.input<Driving>()
		.limit( "forwardSpeedMps", -20., 120. )
		.limit( "lateralSpeedMps", -40., 40. )
		.limit( "boostFovBonusDeg", 0., 30. )
		.make( []( const GenreCamerasAndFrontierCinematicsConfig& config, const Car& in ) { return carOf( config, in ); } )
		.step( []( VehicleCameraRig& rig, const Driving& in, float dt ) {
			VehicleCameraInput input;
			input.linearVelocityMps = simd_make_float3( in.forwardSpeedMps, in.lateralSpeedMps, 0.f );
			input.boostFovBonusDeg = in.boostFovBonusDeg;
			const CameraFrameOutput& out = rig.step( input, dt );
			return Chased{ out.verticalFovDeg(), out.focalLengthMm(), out.positionM(), out.forward() };
		} )
		// From rest to 75 m/s, a boost, then a slide to the left at speed.
		.over( "forwardSpeedMps", { { 0., 0. }, { 5., 75. }, { 9., 75. }, { 9.5, 24. } } )
		.over( "boostFovBonusDeg", { { 5.5, 0. }, { 5.5, 8. }, { 7., 8. }, { 7., 0. } } )
		.over( "lateralSpeedMps", { { 9.5, 0. }, { 10., 11. }, { 12., 11. }, { 12.5, 0. } } )
		.during( 13., 60. )
		.figure( []( const VehicleCameraRig& rig ) {
			// From above: the car at the origin heading +X, the camera and where it looks.
			const CameraFrameOutput& out = rig.currentOutput();
			const simd_float3 at = out.positionM(), view = at + 3.f * out.forward();
			Figure figure( "m" );
			figure.box( "solid", { -2.2, -.9 }, { 2.2, .9 }, "Car" );
			figure.line( "first", { { at.x, at.y }, { view.x, view.y } }, "View" );
			figure.dot( "first", { at.x, at.y }, "Camera" );
			return figure;
		} );
} };

} // namespace
