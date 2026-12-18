#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Lighting/SceneCamera.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {
using namespace game::orra::lighting;
void need( bool value, const char* issue ) {
	if ( !value )
		throw std::runtime_error( issue );
}
void signalCheck() {
	int pictures = 0, channels = 0, data = 0;
	for ( int view = 0; view < 47; ++view ) {
		auto developed = DisplaySignal::resolve( view, .125f, false );
		auto exposed = DisplaySignal::resolve( view, .125f, true );
		if ( view == 0 || view == 5 || view == 7 || view == 9 ) {
			++pictures;
			need( DisplaySignal::isPicture( view ) && simd_equal( developed, simd_make_float2( 0, 0 ) ) &&
					  simd_equal( exposed, simd_make_float2( 0, 1 ) ),
				  "Picture transfer changed" );
		} else {
			need( !DisplaySignal::isPicture( view ) && simd_equal( developed, exposed ),
				  "Inspection went through camera" );
			switch ( view ) {
				case 6:
				case 12:
				case 13:
				case 15:
				case 24:
					need( simd_equal( developed, simd_make_float2( 0, .125f ) ),
						  "Lighting measurement uncalibrated" );
					++channels;
					break;
				default:
					need( simd_equal( developed, simd_make_float2( 1, 0 ) ),
						  "Data passed through display curve" );
					++data;
			}
		}
	}
	std::printf( "Display response: %d pictures, %d radiance channels, %d encoded maps in both modes\n",
				 pictures, channels, data );
}
void cameraSweep() {
	config::ConfigRegistry catalog;
	SceneCamera camera( catalog );
	double peakScale = 0., peakCenter = 0., peakDepth = 0.;
	unsigned samples = 0;
	const auto world = simd_make_float3( 10450.f, 2780.f, 125.f );
	const auto zero = simd_make_float2( 0.f, 0.f );
	for ( float separation : { 98.f, 150.f, 220.f, 405.f, 550.f, 1000.f } )
		for ( float focal : { 24.f, 35.f, 36.f, 44.f, 62.f, 96.f, 150.f } ) {
			for ( unsigned frame = 0; frame < 64; ++frame ) {
				auto f = simd_normalize( simd_make_float3( std::sin( frame * .1f ), std::cos( frame * .1f ),
														   std::sin( .3f * frame ) * .5f ) );
				const auto eye = frame % 2 ? world : -world;
				const ShotMark mark{ eye, eye + separation * f, focal, frame / 63.f, separation };
				auto at = camera.locate( mark, samples, 1.f / 120.f, true );
				need( simd_equal( at.positionCm, eye ), "Hard cut drift" );
				auto shot = camera.expose( 3840, 2160, zero );
				const double aim = 3840. * focal / 36.;
				peakScale = std::max( peakScale, std::abs( shot.focalPx - aim ) );
				auto image = simd_mul( shot.stable, simd_make_float4( mark.subjectCm, 1.f ) );
				peakCenter = std::max(
					peakCenter,
					double( simd_length( image.xy / image.w * simd_make_float2( 1920.f, 1080.f ) ) ) );
				auto z = 2. * 100000. / ( image.z / image.w * ( 100000. - 2. ) + 2. );
				peakDepth = std::max( peakDepth, std::abs( z - separation ) );
				auto twice = camera.locate( mark, samples, 1.f / 120.f, false );
				need( simd_equal( twice.rotation.vector, at.rotation.vector ),
					  "Repeated presentation moved camera" );
				auto steady = camera.expose( 3840, 2160, simd_make_float2( .25f / 1920.f, -.125f / 1080.f ) );
				need( !std::memcmp( &steady.stable, &shot.stable, sizeof shot.stable ),
					  "Jitter moved draw list" );
				++samples;
			}
		}
	std::printf( "Shots %u 4K max focal %.6fpx optical axis %.6fpx depth %.7fcm\n", samples, peakScale,
				 peakCenter, peakDepth );
	need( peakScale < .01 && peakCenter < .4 && peakDepth < .01, "Framing exceeded subpixel range" );
}
void controls() {
	config::ConfigRegistry catalog;
	catalog.setEngineOverrideJson(
		"Camera/PhysicalLens",
		R"({"optics":{"near_plane_cm":3.75,"far_plane_cm":300000.0,"focal_length_mm":50.0}})" );
	SceneCamera camera( catalog );
	need( camera.lens().nearPlaneCm == 3.75f && camera.lens().farPlaneCm == 300000.f &&
			  camera.depthUnitCm() == 8.f,
		  "Configured range lost" );
	const ShotMark mark{ { 0, 0, 0 }, { 0, 350, 0 }, 35.f, 0.f, 350.f };
	auto r = camera.locate( mark, 0, 1.f / 120.f, false );
	auto shot = camera.expose( 1280, 720, { 0.f, 0.f } );
	need( std::abs( shot.focalPx - ( 1280.f * 50.f / 36.f ) ) < .002f, "Focal override ignored" );
	for ( float v : { 3.75f, 17.f, 100.f, 350.f, 75000.f, 300000.f } ) {
		const auto p = simd_mul( shot.clip, simd_make_float4( 0.f, v, 0.f, 1.f ) );
		const float cm = r.lens.nearPlaneCm * r.lens.farPlaneCm /
						 ( ( p.z / p.w ) * ( r.lens.farPlaneCm - r.lens.nearPlaneCm ) + r.lens.nearPlaneCm );
		need( std::abs( cm / v - 1.f ) < 2.e-6f, "Wrong projected distance" );
	}
	for ( auto patch : { R"({"optics":{"near_plane_cm":192.0,"far_plane_cm":192.0}})",
						 R"({"optics":{"far_plane_cm":99.0}})", R"({"optics":{"near_plane_cm":0.0}})" } ) {
		config::ConfigRegistry bad;
		bad.setEngineOverrideJson( "Camera/PhysicalLens", patch );
		bool refused = false;
		try {
			SceneCamera wrong( bad );
		} catch ( const std::exception& ) {
			refused = true;
		}
		need( refused, "Invalid range accepted" );
	}
	config::ConfigRegistry breathing;
	breathing.setGameOverrideJson( "Lighting/Framing", R"({"maintain_framing_through_focus":false})" );
	SceneCamera moving( breathing );
	auto m = mark;
	moving.locate( m, 0, 1.f / 120.f, true );
	auto far = moving.expose( 1280, 720, { 0.f, 0.f } );
	m.focusCm = 75.f;
	moving.locate( m, 1, 1.f / 120.f, false );
	auto close = moving.expose( 1280, 720, { 0.f, 0.f } );
	need( close.focalPx > far.focalPx, "Uncompensated focus did not breathe" );
	std::printf( "3.75..300000cm projection, origin, override, invalid and breathing %.4f -> %.4fpx passed\n",
				 far.focalPx, close.focalPx );
}
void frontierTracking() {
	config::ConfigRegistry fast, slow, plain;
	fast.setEngineOverrideJson( "Camera/CinemaFrontier/CinemaRigAndMotionControl",
								R"({"mount":{"steadicam_pos_omega":16.0}})" );
	SceneCamera a( fast ), b( slow );
	plain.setGameOverrideJson( "Lighting/Framing", R"({"cinema_frontier":false})" );
	SceneCamera base( plain );
	const auto root = simd_make_float3( 36000.f, -2250.f, 0.f );
	const float dt = 1.f / 120.f;
	float peak = 0.f, drift = 0.f, steady = 0.f;
	for ( unsigned i = 0; i <= 600; ++i ) {
		const auto at = root + simd_make_float3( float( std::min( i, 120u ) ), 0.f, 0.f );
		const auto p = a.travelAnchor( at, 10.f, i, dt, i == 0 );
		const auto q = b.travelAnchor( at, 10.f, i, dt, i == 0 );
		const auto r = base.travelAnchor( at, 10.f, i, dt, i == 0 );
		peak = std::max( peak, simd_distance( p, q ) );
		const auto duplicate = b.travelAnchor( at, 10.f, i, dt, false );
		need( simd_equal( duplicate, q ), "Presentation stepped the camera mount" );
		need( r.x == at.x && r.z == 103.f, "Disabled mount moved the camera" );
		drift = simd_distance( q, r );
		steady = std::max( drift, steady );
	}
	need( peak > 1.f && steady > peak && drift < .01f, "Rig response or settling lost" );
	const auto restart = b.travelAnchor( root, 10.f, 901, dt, true );
	need( restart.x == root.x && restart.y == root.y, "Camera cut carried an earlier pivot" );
	std::printf( "Mount 600 ticks peak %.5fcm, profile delta %.5fcm, settled %.6fcm\n", steady, peak, drift );
}
void readoutAxes() {
	constexpr unsigned w = 1280, h = 720;
	constexpr float step = 1.f / 120.f;
	constexpr uint32_t rowFlag = frontier::kSensorFlagRollingShutterSkew;
	const auto probe = [&]( const char* shutter, float readout, bool scans ) {
		config::ConfigRegistry registry;
		registry.setEngineOverrideJson( "Camera/CinemaFrontier/CinemaSensorAndPrint",
										std::string( R"({"sensor":{"shutter_type":")" ) + shutter +
											R"(","rolling_readout_ms":)" + std::to_string( readout ) + "}}" );
		SceneCamera cam( registry );
		const ShotMark mark{ { 0.f, 0.f, 0.f }, { 0.f, 350.f, 0.f }, 35.f, .5f, 350.f };
		auto capture = [&]() {
			const auto u = cam.frontierFrame( w, h, 123u, .5f ).print.uniforms;
			return ( u.activeFlags & rowFlag ) ? simd_make_float2( u.sensorNoise1.w, u.sensorNoise1.y )
											   : simd_make_float2( 0.f );
		};
		for ( int axis = 0; axis < 2; ++axis ) {
			for ( float speed : { -4.f, 4.f, 40.f } ) {
				const auto pose = cam.locate( mark, 0, step, true );
				need( simd_length( capture() ) == 0.f, "A camera cut carried rolling-shutter velocity" );
				const auto dir = axis ? simd_make_float3( 0.f, 1.f, 0.f ) : simd_make_float3( 1.f, 0.f, 0.f );
				auto next = mark;
				next.subjectCm =
					simd_act( simd_quaternion( step * speed, simd_act( pose.rotation, dir ) ), mark.subjectCm );
				cam.locate( next, 1, step, false );
				auto reference = cam.current().lens;
				reference.sensor.shutterMode =
					scans ? cine::ShutterReadoutMode::RollingTopToBottom : cine::ShutterReadoutMode::Global;
				reference.sensor.readoutTimeMs = readout;
				const auto expected = reference.rollingShutterSkewUv( dir * speed, float( w ) / float( h ) );
				const auto actual = capture();
				if ( scans )
					need( std::abs( expected[1 - axis] ) > .01f, "Insufficient readout test signal" );
				if ( simd_distance( expected, actual ) > 2.e-6f )
					std::fprintf( stderr,
								  "Readout %s %.2f ms axis %d speed %g expected %.8f %.8f actual %.8f %.8f\n",
								  shutter, readout, axis, speed, expected.x, expected.y, actual.x, actual.y );
				need( simd_distance( expected, actual ) <= 2.e-6f, "Physical and Frontier readout disagree" );
				cam.locate( next, 1, step, false );
				need( simd_equal( actual, capture() ), "Same tick consumed sensor motion twice" );
				cam.locate( next, 2, step, false );
				need( simd_length( capture() ) == 0.f, "A stationary frame retained readout skew" );
			}
		}
	};
	probe( "electronic_rolling", 12.5f, true );
	probe( "electronic_rolling", 0.f, false );
	probe( "leaf", 12.5f, false );
	probe( "rotary_180", 0.f, false );
	std::printf( "Both sensor axes, signed rotation, cut, repeat, rest and zero readout passed\n" );
}
void frontierOptics() {
	constexpr unsigned w = 1280, h = 720;
	auto run = [&]( config::ConfigRegistry& c ) {
		SceneCamera cam( c );
		const ShotMark mark{ { 0.f, 0.f, 0.f }, { 0.f, 350.f, 0.f }, 35.f, .5f, 350.f };
		cam.locate( mark, 0, 1.f / 120.f, true );
		need( cam.mark() && simd_distance( cam.mark()->subjectCm, mark.subjectCm ) < .0004f &&
				  std::abs( cam.mark()->focalMm - mark.focalMm ) < .0001f,
			  "Query did not use the resolved subject" );
		auto packet = cam.packet( w, h, { 0.f, 0.f, 1.f }, 123u, .5f );
		const auto planned = cam.objective().program( cam.depthUnitCm() );
		need( cam.objective().generation() == 0, "Preparing a profile traced a fictitious shot" );
		auto frame = cam.frontierFrame( w, h, 123u, packet.composite.exposureAndSplit0.x );
		const auto live = frontier::cinemaProgram( frame.lens, frame.print );
		need( live.lens == planned.lens && live.sensor == planned.sensor && live.pipeline == planned.pipeline,
			  "Prepared profile diverged from applied lens and sensor" );
		const auto& objective = cam.objective();
		const auto& fit = objective.transfer();
		const auto& lum = frame.lens.uniforms;
		need( objective.generation() == 1 && fit.paraxial.valid, "Unfitted lens" );
		need( std::abs( lum.lensMeta.w - 35.f ) < .001f, "Effective focal mismatch" );
		need( lum.frameIndex == 123u && frame.print.uniforms.frameIndex == 123u, "Camera clock mismatch" );
		need( lum.ghostPairCount == objective.pairs().size() && lum.ghostPairCount > 0,
			  "Missing traced glass" );
		need( ( lum.activeFlags & frontier::kLensFlagSignedDepthAlpha ) != 0, "Frontier depth contract lost" );
		const auto next = cam.frontierFrame( w, h, 124u, packet.composite.exposureAndSplit0.x );
		need( objective.generation() == 1 && next.lens.uniforms.frameIndex == 124u, "Static lens rebuilt" );
		auto zoom = mark;
		zoom.focalMm = 96.f;
		cam.locate( zoom, 1, 1.f / 120.f, false );
		auto other = cam.frontierFrame( w, h, 125u, packet.composite.exposureAndSplit0.x );
		need( objective.generation() == 2 && std::abs( other.lens.uniforms.lensMeta.w - 96.f ) < .003f,
			  "Zoom stale" );
		cam.locate( mark, 2, 1.f / 120.f, false );
		auto repeat = cam.frontierFrame( w, h, 123u, packet.composite.exposureAndSplit0.x );
		need( !std::memcmp( &lum, &repeat.lens.uniforms, sizeof lum ), "Zoom round trip drift" );
		auto pupil = cam.current().lens;
		const auto revision = objective.generation();
		pupil.irisBladeCount = pupil.irisBladeCount == 5u ? 6u : 5u;
		auto& changing = cam.objective();
		const auto changed = changing.prepare( pupil, w, h, 1.f, .5f, 1.f, { 0.f, 0.f, 0.f }, 123u );
		need( changed.lens.uniforms.irisBladeCount == pupil.irisBladeCount &&
				  changing.generation() == revision + 1,
			  "Same-size blade replacement reused the old pupil" );
		pupil.irisBladeCurvature = pupil.irisBladeCurvature < .5f ? .9f : .1f;
		const auto rounded = changing.prepare( pupil, w, h, 1.f, .5f, 1.f, { 0.f, 0.f, 0.f }, 124u );
		need( rounded.lens.uniforms.irisParams.x == pupil.irisBladeCurvature &&
				  changing.generation() == revision + 2,
			  "Same-size change to blade curvature reused the old pupil" );
		const auto restored = cam.frontierFrame( w, h, 123u, packet.composite.exposureAndSplit0.x );
		need( !std::memcmp( &lum, &restored.lens.uniforms, sizeof lum ), "Restored pupil changed the lens" );
		std::printf( "Objective %s %u field rings, %zu pairs, CoC %.6f, EV gain %.6f\n",
					 objective.prescription().name.c_str(), fit.fieldRings, objective.pairs().size(),
					 lum.depthDof0.w, frame.print.uniforms.sensorNoise1.z );
		return frame;
	};
	config::ConfigRegistry regular, profile;
	const auto first = run( regular );
	config::ConfigRegistry linearLab, displayLab;
	const char* pipelinePath = "Camera/CinemaFrontier/CinemaSensorAndPrint";
	linearLab.setEngineOverrideJson( pipelinePath, R"({"sensor":{"color_pipeline_mode":"linear_bypass"}})" );
	const auto negative = run( linearLab );
	need( negative.sceneReferred(), "Camera lost the exposed scene-linear signal" );
	for ( const auto* mode : { "negative_to_print", "arri_reveal_dual_gain", "hncs" } ) {
		displayLab.setEngineOverrideJson( pipelinePath, std::string( R"({"sensor":{"color_pipeline_mode":")" ) +
															mode + R"("}})" );
		const auto output = run( displayLab );
		need( !output.sceneReferred(), "Display response applied twice" );
		need( negative.print.uniforms.sensorNoise1.z == output.print.uniforms.sensorNoise1.z,
			  "Output transfer changed incident exposure" );
	}
	config::ConfigRegistry halfAngle, openAngle;
	halfAngle.setEngineOverrideJson( "Camera/CinemaFrontier/CinemaSensorAndPrint",
									 R"({"sensor":{"shutter_angle_deg":90}})" );
	openAngle.setEngineOverrideJson( "Camera/CinemaFrontier/CinemaSensorAndPrint",
									 R"({"sensor":{"shutter_angle_deg":360}})" );
	const auto halfExposure = run( halfAngle );
	const auto doubleExposure = run( openAngle );
	const float baseline = first.print.uniforms.sensorNoise1.z;
	need( halfExposure.print.uniforms.sensorNoise1.z == .5f * baseline &&
			  doubleExposure.print.uniforms.sensorNoise1.z == 2.f * baseline &&
			  halfExposure.print.halation.exposureGain == .5f * baseline &&
			  doubleExposure.print.halation.exposureGain == 2.f * baseline,
		  "Sensor and halation must share the integrated shutter interval" );
	need( !std::memcmp( &first.lens.uniforms, &doubleExposure.lens.uniforms, sizeof first.lens.uniforms ),
		  "Shutter duration changed the prescription" );
	frontier::CinemaSensorSceneContext ctx;
	frontier::DualGainSensorState receiver;
	ctx.meteredShutterAngleDeg = receiver.shutterAngleDeg = 90.f;
	ctx.exposureGain = baseline;
	frontier::CinemaSensorAndPrintConfig config{};
	const auto measured = frontier::buildCinemaSensorAndPrintGpuPacket( config.colorPipelineMode, receiver,
																		config.hncs, config.film, w, h, ctx );
	need( measured.uniforms.sensorNoise1.z == baseline, "Metered shutter counted twice" );
	profile.setEngineOverrideJson(
		"Camera/CinemaFrontier/MultiElementLensOptics",
		R"({"limits":{"ray_grid_rings":96,"max_ghost_pairs":3},"optics":{"iris_rotation_rad":0.175,"aperture_fstop":3.2}})" );
	profile.setEngineOverrideJson( "Camera/OpticalFiltersAndFilm",
								   R"({"matte_box_defaults":{"nd_optical_density":0.3}})" );
	const auto second = run( profile );
	need( second.lens.uniforms.ghostPairCount == 3 && second.lens.uniforms.irisParams.y == .175f,
		  "Frontier optics override ignored" );
	need( second.lens.uniforms.depthDof0.w < first.lens.uniforms.depthDof0.w,
		  "Iris did not change focus falloff" );
	need( second.print.uniforms.sensorNoise1.z < first.print.uniforms.sensorNoise1.z * .51f,
		  "ND missing before print" );
	config::ConfigRegistry broken;
	broken.setEngineOverrideJson( "Camera/CinemaFrontier/MultiElementLensOptics",
								  R"({"limits":{"ray_grid_rings":257}})" );
	bool refused = false;
	try {
		SceneCamera wrong( broken );
	} catch ( const std::exception& ) {
		refused = true;
	}
	need( refused, "Invalid frontier camera accepted" );
	config::ConfigRegistry unsafeAngle;
	unsafeAngle.setEngineOverrideJson( "Camera/CinemaFrontier/CinemaSensorAndPrint",
									   R"({"sensor":{"shutter_angle_deg":390}})" );
	refused = false;
	try {
		SceneCamera wrong( unsafeAngle );
	} catch ( const std::exception& ) {
		refused = true;
	}
	need( refused, "Invalid shutter angle accepted" );
}

void obstruction() {
	struct Screen {
		mutable unsigned probes = 0, finals = 0;
		float x = 0;
		bool present = false;
		simd_float3 camera( simd_float3 p, simd_float3 q, float clearance = 0.f ) const {
			++probes;
			const auto d = q - p;
			float fraction = 1;
			if ( present && d.x > 0.f )
				fraction = std::clamp( ( x - clearance - p.x ) / d.x, 0.f, 1.f );
			return p + d * fraction;
		}
		simd_float3 travelCamera( simd_float3 p, simd_float3 q ) const {
			++finals;
			return camera( p, q, 10.f );
		}
	};
	auto check = []( float radius, int anchor ) {
		config::ConfigRegistry c;
		c.setEngineOverrideJson( "Camera/TracksAndFollow/SmartFollowAndFraming",
								 std::string( R"({"multi_whisker_occlusion":{"probe_radius_cm":)" ) +
									 std::to_string( radius ) + "}}" );
		TravelHead h( c );
		Screen wall;
		constexpr float step = 1.f / 120.f;
		const auto p = simd_make_float3( float( anchor ), 2180.f, 170.f );
		auto eye = p + simd_make_float3( 437.125f, 0, 0 );
		const auto initial = h.place( wall, p, eye, 0, step, true );
		need( simd_distance( initial, eye ) < .003f && !h.contact().centerHit, "Clear travel drift" );
		wall.present = true;
		wall.x = p.x + 236;
		auto held = h.place( wall, p, eye, 1, step, false );
		need( h.contact().centerHit && held.x <= wall.x - radius + .003f, "Lost travel clearance" );
		auto calls = wall.probes;
		for ( unsigned i = 0; i < 20; ++i )
			need( simd_equal( held, h.place( wall, p, eye, 1, step, false ) ) && wall.probes == calls,
				  "Eye history advanced on repeated render" );
		for ( unsigned i = 2; i < 80; ++i ) {
			const auto at = h.place( wall, p, eye, i, step, false );
			need( at.x <= wall.x - radius + .003f && h.contact().whiskersFired > 0, "Wall contact clipped" );
		}
		wall.present = false;
		auto r = h.place( wall, p, eye, 80, step, false );
		need( r.x < eye.x, "Vertical surface removal snapped the arm" );
		for ( unsigned i = 81; i <= 400; ++i )
			r = h.place( wall, p, eye, i, step, false );
		need( simd_distance( eye, r ) < .05f, "Arm did not recover" );
		wall.present = true;
		h.place( wall, p, eye, 401, step, false );
		wall.present = false;
		const auto cut = h.place( wall, p, eye, 9, step, true );
		need( simd_distance( eye, cut ) < .003f && wall.finals == 403,
			  "History crossed the cut or final travel fit missed" );
		return held.x - p.x;
	};
	for ( int x : { -10450, 0, 10450 } ) {
		const auto shortArm = check( 34.f, x ), longArm = check( 14.f, x );
		need( shortArm + 19.f < longArm, "Probe radius config ignored" );
	}
	std::puts( "Signed boom, obstacle, clear, repeated draws, cut and radius override passed" );
}

void cameraBody() {
	auto measured = []( float angle, bool fromControl, float fps = 60.f ) {
		config::ConfigRegistry r;
		r.setGameOverrideJson( "Lighting/Framing", fromControl ? R"({"controller_exposure":true})"
															   : R"({"controller_exposure":false})" );
		r.setEngineOverrideJson(
			"Camera/CinemaLab/CinemaCameraController",
			std::string( R"({"exposure_triangle":{"mode":"full_manual"},"camera":{"shutter_angle_deg":)" ) +
				std::to_string( angle ) + ",\"frame_rate_fps\":" + std::to_string( fps ) + "}}" );
		SceneCamera camera( r );
		ShotMark mark{ { 0, 0, 0 }, { 350, 0, 0 }, 35.f, .25f, 350.f };
		camera.locate( mark, 1, 1.f / 120.f, true );
		auto gain = [&] {
			auto packet = camera.packet( 1280, 720, { 0, 0, 1 }, 1u, .5f );
			auto frame = camera.frontierFrame( 1280, 720, 1u, packet.composite.exposureAndSplit0.x );
			return frame.print.uniforms.sensorNoise1.z;
		};
		const float first = gain();
		camera.locate( mark, 2, 1.f / 120.f, false );
		const float second = gain();
		camera.locate( mark, 2, 1.f / 120.f, false );
		need( first == second && second == gain(), "Exposure changes with draw frequency" );
		const auto& drive = camera.controller();
		const auto& glass = drive.physicalLens();
		need( glass.shutterSpeedSec() == drive.effectiveShutterSeconds(), "Actuator and lens disagree" );
		if ( fromControl ) {
			need( glass.shutterAngleDeg == angle && glass.frameRateFps == fps,
				  "Controller exposure suppressed" );
			need( std::abs( drive.currentEv100() - glass.computeEv100() ) < 1.e-5f, "Controller EV mismatch" );
			need( std::abs( glass.shutterSpeedSec() - angle / ( 360.f * fps ) ) < 1.e-8f,
				  "Shutter interval clipped" );
		}
		return first;
	};
	const float base = measured( 180, true ), small = measured( .5f, true );
	need( std::abs( small * 360.f / base - 1.f ) < 5.e-6f, "Small shutter doubled" );
	need( std::abs( 2.f * measured( 180, true, 120 ) / base - 1.f ) < 5.e-6f, "Capture speed ignored" );
	need( std::abs( 2.f * measured( 90, true ) / base - 1.f ) < 5.e-6f, "Controller shutter charged twice" );
	need( measured( 90, false ) == measured( 180, false ), "Unused operator override changed the sensor" );
	bool bad = false;
	try {
		(void)measured( .25f, true );
	} catch ( const std::exception& ) {
		bad = true;
	}
	need( bad, "Controller accepted invalid shutter" );
	std::printf( "Controller EV angular gain 0.5/180 = %.9f and frame rate controls passed\n", small / base );
}
void skyMeter() {
	config::ConfigRegistry registry;
	registry.setEngineOverrideJson( "Camera/CinemaLab/CinemaCameraController",
									R"({"exposure_triangle":{"mode":"auto_metered_ev"}})" );
	registry.setEngineOverrideJson(
		"Camera/PhysicalLens",
		R"({"auto_exposure":{"adapt_speed_bright_to_dark":1.25,"adapt_speed_dark_to_bright":2.5,"exposure_comp_ev":0}})" );
	SceneCamera held( registry ), sparse( registry );
	ShotMark mark{ { 0, 0, 0 }, { 300, 0, 0 }, 35.f, .5f, 300.f };
	need( held.automatic() && held.skyCompensation( .125f ) == 1.f, "Exposure charged twice" );
	for ( auto invalid : { 0.f, -1.f, std::numeric_limits<float>::infinity() } ) {
		bool stopped = false;
		try {
			held.locate( mark, 0, 1.f / 120.f, true, invalid );
		} catch ( const std::invalid_argument& ) {
			stopped = true;
		}
		need( stopped, "Invalid scene meter accepted" );
	}
	constexpr float dt = 1.f / 120.f;
	auto gain = [&]( SceneCamera& camera, unsigned tick ) {
		auto p = camera.packet( 1280, 720, { 0, 0, 1 }, tick, 1.f );
		return p.composite.exposureAndSplit0.x;
	};
	float initial = 0, bright = 0, dark = 0;
	for ( unsigned i = 0; i < 481; ++i ) {
		float meter = i == 0 ? 1.f : i <= 240 ? .5f : 1.25f;
		held.locate( mark, i, dt, !i, meter );
		sparse.locate( mark, i, dt, !i, meter );
		const float before = gain( held, i );
		for ( int n = 0; n < 3; ++n ) {
			held.locate( mark, i, dt, false, meter );
			need( gain( held, i ) == before, "Redraw snapped the adapted exposure" );
		}
		need( before == gain( sparse, i ), "Exposure depends on request frequency" );
		if ( i == 0 )
			initial = before;
		if ( i == 1 )
			need( before < initial && before > initial * .8f, "First meter step jumped or did not react" );
		if ( i == 240 )
			bright = before;
		if ( i == 480 )
			dark = before;
	}
	need( std::abs( initial - 1.f ) < 1.e-5f && bright < .51f && bright > .50f && dark > 1.1f && dark < 1.25f,
		  "Auto lens did not settle on calibrated weather gain" );
	held.locate( mark, 482, dt, true, .625f );
	need( std::abs( gain( held, 482 ) - .625f ) < 1.e-5f, "Camera cut kept a stale adaptation" );
	std::printf(
		"Calibrated automatic %g -> %g -> %g, 481 steps + 1443 same-tick observations and cut passed\n",
		initial, bright, dark );
}
void presetCheck() {
	const struct Example {
		const char* family;
		float tilt;
	} cases[]{ { "ARRI_Alexa35_K445_Anamorphic", 0.f },
			   { "Cooke_SpeedPanchro_SoapBubble", 0.f },
			   { "Hasselblad_MediumFormat_HNCS", 0.f },
			   { "Hoytema_Scheimpflug_BleachBypass", -5.1f },
			   { "IMAX_15Perf_70mm_Print2383", 0.f } };
	for ( auto& c : cases ) {
		config::ConfigRegistry registry;
		std::string selection =
			"{\"presets\":[\"Subsystems/CinemaCameraFrontier/" + std::string( c.family ) + "\"]}";
		registry.setGameOverrideJson( "Runtime/StudioProfiles", selection );
		::game::orra::runtime::bindProfiles( registry );
		SceneCamera scene( registry );
		const auto root = simd_make_float3( 4291.f, -9022.f, 0.f );
		for ( unsigned i = 0; i < 240; ++i ) {
			const auto r = root + simd_make_float3( i * .4f, 0.f, 0.f );
			auto q = scene.travelAnchor( r, 18.f, i, 1. / 120., !i );
			need( simd_distance( r.xy, q.xy ) < scene.marks().trackingLimitCm + .01f,
				  "Rig left its world support" );
		}
		const ShotMark mark{ { -125.f, 0.f, 150.f }, { 325.f, 0.f, 150.f }, 36.f, 1.f, 450.f };
		scene.locate( mark, 239, 1.f / 120.f, true );
		auto exposure = scene.expose( 1280, 720, { 0, 0 } );
		need( std::abs( exposure.focalPx - 1280.f ) < .003f, "Preset changed user orbit or field" );
		auto frame = scene.frontierFrame( 1280, 720, 239u, .5f );
		const auto& q = frame.lens.uniforms;
		need( ( q.activeFlags & frontier::kLensFlagScheimpflugTilt ) ==
				  ( c.tilt == 0.f ? 0u : uint32_t( frontier::kLensFlagScheimpflugTilt ) ),
			  "Lost Scheimpflug effect" );
		const float vertical = scene.current().lens.effectiveSensorWidthMm() * 720.f / 1280.f;
		const float slope = -std::tan( c.tilt * frontier::kLensFrontierPi / 180.f ) * vertical * 10.f /
							( q.lensMeta.w * q.lensMeta.w );
		need( std::abs( slope - q.scheimpflug0.y ) < .000001f, "Tilt applied twice" );
		std::printf( "Camera profile %s: %s %.4f mm tilt %.6f px %.4f flags %x/%x\n", c.family,
					 scene.objective().prescription().name.c_str(), q.lensMeta.w, q.scheimpflug0.y,
					 exposure.focalPx, q.activeFlags, frame.print.uniforms.activeFlags );
	}
}
} // namespace
int main() try {
	signalCheck();
	skyMeter();
	cameraSweep();
	controls();
	frontierTracking();
	readoutAxes();
	frontierOptics();
	presetCheck();
	obstruction();
	cameraBody();
} catch ( const std::exception& e ) {
	std::fprintf( stderr, "%s\n", e.what() );
	return EXIT_FAILURE;
}
