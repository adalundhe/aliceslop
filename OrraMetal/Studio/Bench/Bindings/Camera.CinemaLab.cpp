// Camera, cinema lab: a cinema camera driven as a camera crew drives one, with the exposure triangle held as the
// aperture is pulled, and a dolly zoom.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Camera/CinemaLab/CinemaCameraController.hpp"

#include <cmath>

using namespace engine::camera;
using namespace engine::camera::lab;
using orra::bench::Figure;
using orra::bench::Moment;
using orra::bench::Point;

namespace {

// The camera as it is built, before the take: a subject at head height in front of it, as in the engine's test.
struct Setup {
	float startTStop = 4.f, startFocalMm = 35.f, subjectDistanceCm = 300.f;
};

// What the crew does during the take, each once: an aperture pull and a dolly zoom.
struct Take {
	float pullAtSec = .5f, pullToTStop = 1.4142f, pullSec = 1.f;
	float dollyAtSec = 2.5f, dollyToFocalMm = 105.f, dollySec = 2.f;
};

struct Exposed {
	float tStop = 0.f, internalNdStops = 0.f, totalExposureMultiplier = 0.f, currentEv100 = 0.f;
	// The blur circle of a point 10 m away, on the sensor.
	float cocMmAt10m = 0.f;
	float focalMm = 0.f, focusDistanceM = 0.f, depthOfFieldM = 0.f;
	simd_float3 positionCm{};
	bool dollyZoomActive = false;
	ExposureTriangleMode exposureMode = ExposureTriangleMode::FullManual;
	float iso = 0.f;
};

constexpr simd_float3 subjectCm{ 0.f, 0.f, 160.f };

[[nodiscard]] bool now( float atSec, const Moment& moment ) {
	return atSec >= moment.seconds && atSec < moment.seconds + moment.dt;
}

const orra::bench::Bound lab{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Camera/CinemaLab/CinemaCameraController.hpp", "Aperture pull at constant exposure, and a dolly zoom" )
		.config<CinemaCameraControllerConfig>()
		.input<Setup>()
		.input<Take>()
		.limit( "startTStop", .7, 32. )
		.limit( "pullToTStop", .7, 32. )
		.limit( "startFocalMm", 8., 600. )
		.limit( "dollyToFocalMm", 8., 600. )
		.limit( "subjectDistanceCm", 30., 10000. )
		.make( []( const CinemaCameraControllerConfig& config, const Setup& in ) {
			return CinemaCameraBuilder( config )
				.focalMm( in.startFocalMm )
				.tStop( in.startTStop )
				.lookAtCm( subjectCm - simd_float3{ in.subjectDistanceCm, 0.f, 0.f }, subjectCm )
				.build();
		} )
		.step( []( CinemaCameraController& made, const Take& in, const Moment& moment ) {
			if ( now( in.pullAtSec, moment ) )
				made.pullApertureTStop( in.pullToTStop, in.pullSec );
			if ( now( in.dollyAtSec, moment ) )
				made.dollyZoom( subjectCm, made.currentFocalMm(), in.dollyToFocalMm, in.dollySec );
			(void)made.step( float( moment.dt ) );
			return Exposed{ made.currentTStop(),
							made.internalNdStops(),
							made.totalExposureMultiplier(),
							made.currentEv100(),
							made.physicalLens().absCocMm( 10.f ),
							made.currentFocalMm(),
							made.currentFocusDistanceM(),
							made.depthOfFieldM(),
							made.currentPose().positionCm,
							made.isDollyZoomActive(),
							made.exposureMode(),
							made.currentIso() };
		} )
		.during( 5., 60. )
		.figure( []( const CinemaCameraController& made ) {
			// From the side: the subject, the camera and the edges of its vertical field of view out to the subject.
			const CameraPose& pose = made.currentPose();
			const float halfView = .5f * made.physicalLens().sensorVerticalFovRad();
			const float reach = subjectCm.x - pose.positionCm.x;
			Figure figure( "cm" );
			figure.line( "ground", { { pose.positionCm.x - 50., 0. }, { 100., 0. } } );
			figure.line( "solid", { { subjectCm.x, 0. }, { subjectCm.x, 180. } }, "Subject" );
			figure.line( "first", { { pose.positionCm.x, pose.positionCm.z }, { subjectCm.x, pose.positionCm.z + reach * std::tan( halfView ) } }, "View" );
			figure.line( "first", { { pose.positionCm.x, pose.positionCm.z }, { subjectCm.x, pose.positionCm.z - reach * std::tan( halfView ) } } );
			figure.dot( "first", { pose.positionCm.x, pose.positionCm.z }, "Camera" );
			return figure;
		} );
} };

} // namespace
