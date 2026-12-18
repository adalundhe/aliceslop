// Camera, cinema frontier: a camera on a physical mount carried by an operator, and real rays traced through the
// elements of a cinema lens.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Camera/CinemaFrontier/CinemaRigAndMotionControl.hpp"
#include "Engine/Camera/CinemaFrontier/MultiElementLensOptics.hpp"

#include <cmath>
#include <numbers>
#include <vector>

using namespace engine::camera::cinema_frontier;
using orra::bench::Figure;
using orra::bench::Moment;
using orra::bench::Point;

namespace {

constexpr double pi = std::numbers::pi;

// --- A mount carried by an operator ------------------------------------------------------------------------------

struct Mount {
	CameraMountType mount = CameraMountType::SteadicamGimbal;
};

// The operator's stride, as the engine's test shakes the target: up and down and rolling at the same rate.
struct Operator {
	double strideHz = 5.5, strideM = .08, strideRollRad = .06, walkSpeedMps = 0.;
};

struct Carried {
	simd_double3 positionM{}, eulerRad{};
	double targetZM = 0., targetRollRad = 0.;
};

[[nodiscard]] CinemaRigController mounted( const CinemaRigAndMotionControlConfig& config, const Mount& in ) {
	CinemaRigController rig( config );
	rig.setMountType( in.mount );
	rig.resetState( CinemaCameraPose{ simd_make_double3( 0., 0., 1.65 ), simd_make_double3( 0., 0., 0. ), 50., 3.5, 2. } );
	return rig;
}

// --- Rays through a lens -----------------------------------------------------------------------------------------

struct Glass {
	LensPrescriptionId lens = LensPrescriptionId::CookeSpeedPanchro_50mm_T2;
};

// A ray parallel to the axis entering at a height, at a wavelength.
struct Ray {
	double rayHeightMm = 8., wavelengthNm = 550.;
};

struct Landed {
	simd_double3 sensorHitMm{}, dir{};
	double transmittance = 0., opticalPathLengthMm = 0.;
	bool vignetted = false, totalInternalReflection = false;
};

struct Focus {
	double eflMm = 0., bflMm = 0., trackLengthMm = 0.;
};

// Where rays start, in front of the first surface.
constexpr double entranceZMm = -20.;

[[nodiscard]] TracedRay3D traced( const LensPrescription& lens, double heightMm, double wavelengthNm ) {
	return lens.traceRay3D( simd_make_double3( 0., heightMm, entranceZMm ), simd_make_double3( 0., 0., 1. ), wavelengthNm );
}

// --- The bindings ------------------------------------------------------------------------------------------------

const orra::bench::Bound frontier{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Camera/CinemaFrontier/CinemaRigAndMotionControl.hpp", "Camera mount damping an operator's stride" )
		.config<CinemaRigAndMotionControlConfig>()
		.input<Mount>()
		.input<Operator>()
		.limit( "strideHz", 0., 20. )
		.limit( "strideM", 0., .5 )
		.limit( "strideRollRad", 0., .5 )
		.limit( "walkSpeedMps", 0., 15. )
		.make( []( const CinemaRigAndMotionControlConfig& config, const Mount& in ) { return mounted( config, in ); } )
		.step( []( CinemaRigController& rig, const Operator& in, const Moment& now ) {
			const double t = now.seconds + now.dt;
			CameraMountTargetInput target;
			target.targetPositionM = simd_make_double3( in.walkSpeedMps * t, 0., 1.65 + in.strideM * std::sin( 2. * pi * in.strideHz * t ) );
			target.targetEulerRad = simd_make_double3( 0., 0., in.strideRollRad * std::sin( 2. * pi * in.strideHz * t ) );
			const CinemaCameraPose& pose = rig.stepMount( target, now.dt );
			return Carried{ pose.positionM, pose.eulerRad, target.targetPositionM.z, target.targetEulerRad.z };
		} )
		// The operator walks off after two seconds.
		.over( "walkSpeedMps", { { 0., 0. }, { 2., 0. }, { 2.5, 1.5 } } )
		.during( 4., 120. );

	bind.at( "OrraMetal/Engine/Camera/CinemaFrontier/MultiElementLensOptics.hpp", "Real rays through a cinema prime: transverse ray fan" )
		.input<Glass>()
		.input<Ray>()
		.limit( "rayHeightMm", -40., 40. )
		.limit( "wavelengthNm", 380., 780. )
		.make( []( const Glass& in ) { return LensPrescriptionLibrary::fromPresetId( in.lens ); } )
		.answer( []( const LensPrescription& lens, const Ray& in ) {
			const TracedRay3D ray = traced( lens, in.rayHeightMm, in.wavelengthNm );
			return Landed{ ray.originMm, ray.dir, ray.transmittance, ray.opticalPathLengthMm, ray.vignetted, ray.totalInternalReflection };
		} )
		.answer( []( const LensPrescription& lens ) { return lens.computeParaxialMetrics(); } )
		.sweep( "rayHeightMm", -12., 12. )
		.figure( []( const LensPrescription& lens, const Ray& in ) {
			// Across the lens, light from the left: each surface's profile, and a fan of rays to the sensor plane.
			Figure figure( "mm" );
			double vertexZ = 0.;
			for ( const OpticalSurface& surface : lens.surfaces ) {
				std::vector<Point> profile;
				for ( int i = 0; i <= 16; ++i ) {
					const double y = surface.semiApertureMm * ( -1. + 2. * double( i ) / 16. );
					profile.push_back( { vertexZ + surface.sagAt( 0., y ), y } );
				}
				figure.line( surface.isApertureStop ? "second" : "solid", profile );
				vertexZ += surface.thicknessMm;
			}
			figure.line( "ground", { { vertexZ, -15. }, { vertexZ, 15. } }, "Sensor" );
			for ( int i = -4; i <= 4; ++i ) {
				const double height = in.rayHeightMm * double( i ) / 4.;
				const TracedRay3D ray = traced( lens, height, in.wavelengthNm );
				if ( ray.vignetted )
					continue;
				figure.line( "first", { { entranceZMm, height }, { 0., height } } );
				figure.dot( "first", { ray.originMm.z, ray.originMm.y } );
			}
			return figure;
		} );

	bind.at( "OrraMetal/Engine/Camera/CinemaFrontier/MultiElementLensOptics.hpp", "Focal length and focal shift by wavelength", "Colour" )
		.input<Glass>()
		.input<Ray>()
		.make( []( const Glass& in ) { return LensPrescriptionLibrary::fromPresetId( in.lens ); } )
		.answer( []( const LensPrescription& lens, const Ray& in ) {
			Focus focus;
			lens.traceParaxialMeridian( in.wavelengthNm, true, focus.eflMm, focus.bflMm, focus.trackLengthMm );
			return focus;
		} )
		.sweep( "wavelengthNm", 400., 700. );
} };

} // namespace
