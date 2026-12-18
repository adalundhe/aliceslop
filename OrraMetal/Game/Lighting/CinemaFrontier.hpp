#pragma once
#include "Engine/Camera/CinemaFrontier/CinemaRigAndMotionControl.hpp"
#include "Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include <optional>
#include <stdexcept>
namespace game::orra::lighting {
namespace frontier = ::engine::camera::cinema_frontier;

// The mount tracks the travelling boom pivot in absolute metres. User orbit and
// pan are applied to that pivot by the existing input system before collision.
class MountedView {
	using Controller = frontier::CinemaRigController;
	Controller motor;
	std::optional<uint64_t> prior;
	simd_double3 cranePivot{}, railStart{}, railDirection{};
	double minBoom, maxBoom;
	double railLength = 0.;

public:
	explicit MountedView( const frontier::CinemaRigAndMotionControlConfig& cfg )
		: motor( cfg ), minBoom( cfg.dynamics.craneBoomMinLengthM ),
		  maxBoom( cfg.dynamics.craneBoomMaxLengthM ) {}
	simd_float3 follow( simd_float3 absoluteCm, uint64_t tick, double interval, bool cut ) {
		frontier::CameraMountTargetInput input;
		input.targetPositionM = simd_make_double3( double( absoluteCm.x ) * .01, double( absoluteCm.y ) * .01,
												   double( absoluteCm.z ) * .01 );
		if ( !prior || cut || tick < *prior ) {
			frontier::CinemaCameraPose p;
			p.positionM = input.targetPositionM;
			motor.resetState( p );
			// Each cut starts a new local rail and jib at the actual framing mark,
			// in world metres. Never anchor a travelling mount to the city origin.
			railStart = p.positionM;
			railDirection = {};
			railLength = 0.;
			const double arm = std::clamp( input.craneBoomLengthM, minBoom, maxBoom );
			cranePivot = p.positionM - arm * simd_make_double3( std::cos( input.craneElevationRad ), 0.,
																std::sin( input.craneElevationRad ) );
			motor.setCranePivotWorldM( cranePivot );
			prior = tick;
		}
		// This path is called on the simulation clock even when no image is presented.
		if ( tick > *prior ) {
			if ( tick - *prior != 1u )
				throw std::logic_error( "Missing cinema mount input step" );
			if ( motor.mountType() == frontier::CameraMountType::DollyTrack ) {
				// Set the straight rail along the first actual move. Preserve its
				// direction on reversal and advance the endpoint as needed.
				const auto offset = input.targetPositionM - railStart;
				if ( railLength == 0. ) {
					railLength = simd_length( offset );
					if ( railLength == 0. ) {
						prior = tick;
						return absoluteCm;
					}
					railDirection = offset / railLength;
				}
				input.dollyRailTargetDistM = simd_dot( offset, railDirection );
				railLength = std::max( railLength, input.dollyRailTargetDistM );
				motor.setDollyTrackEndpointsM( railStart, railStart + railDirection * railLength );
			} else if ( motor.mountType() == frontier::CameraMountType::TechnocraneJib ) {
				const auto axis = input.targetPositionM - cranePivot;
				input.craneAzimuthRad = std::atan2( axis.y, axis.x );
				input.craneElevationRad = std::atan2( axis.z, std::hypot( axis.x, axis.y ) );
				input.craneBoomLengthM = simd_length( axis );
			} else if ( motor.mountType() == frontier::CameraMountType::BoltMotionControlRobot ) {
				// Motion-control inputs are already sampled on the simulation clock.
				// The exact endpoint needs no interpolation or retained playback.
				motor.clearBoltKeyframes();
				auto target = motor.currentPose();
				target.positionM = input.targetPositionM;
				(void)::engine::core::requireConfigOrThrow(
					motor.addBoltKeyframe( { double( tick ) * interval, target } ) );
			}
			motor.stepMount( input, interval, double( tick ) * interval );
			prior = tick;
		}
		return motor.currentPose().positionCm();
	}
	const Controller& rig() const { return motor; }
};

struct CinemaFrame {
	frontier::MultiElementLensGpuPacket lens;
	frontier::CinemaSensorAndPrintGpuPacket print;
	// The sensor can deliver the linear radiance, a print or display-linear
	// colour. Only a scene-referred signal needs the game display transform.
	bool sceneReferred() const noexcept {
		return print.uniforms.colorPipelineMode == frontier::kColorPipelineLinearBypass;
	}
};

class CinemaFrontier {
	using Objective = frontier::MultiElementLensOpticsConfig;
	using Receiver = frontier::CinemaSensorAndPrintConfig;
	using Rig = frontier::CinemaRigAndMotionControlConfig;
	const Objective objective;
	const Receiver sensor;
	frontier::LensPrescription glass;
	frontier::OpticalTransferFit4D fit{};
	std::vector<frontier::GhostPairGpu> ghosts;
	uint64_t revision = 0;
	float mm = 0.f, stop = 0.f, gateWidth = 0.f, gateHeight = 0.f;
	frontier::MultiElementLensSceneContext lensContext( float signedUnit ) const {
		auto optical = frontier::MultiElementLensSceneContext::fromConfig( objective );
		optical.signedDepthUnitCm = signedUnit;
		// Both preset files can describe the SAME physical standard. Keep
		// the rig's active tilt once, retaining a lens-only authored mark.
		const auto& standard = mount.rig().scheimpflug();
		if ( standard.tiltDeg != 0.f )
			optical.scheimpflugTiltDeg = standard.tiltDeg;
		if ( standard.swingDeg != 0.f )
			optical.scheimpflugSwingDeg = standard.swingDeg;
		// Ghosts enter before sensor exposure. Photometry is applied once.
		optical.exposureGain = 1.f;
		return optical;
	}
	frontier::CinemaSensorSceneContext sensorContext() const {
		frontier::CinemaSensorSceneContext c{};
		c.aspectMatteOpacity = sensor.aspectMatteOpacity;
		c.dpOverlayMode =
			mount.rig().dpOverlay() == frontier::kDpOverlayOff ? sensor.dpOverlayMode : mount.rig().dpOverlay();
		c.zebraLowIre = sensor.zebraLowIre;
		c.zebraHighIre = sensor.zebraHighIre;
		return c;
	}
	void calibrate( const ::engine::camera::PhysicalLensState& state, uint32_t width, uint32_t height ) {
		const float f = state.effectiveFocalMm(), n = state.apertureFStop, w = state.effectiveSensorWidthMm(),
					h = w * float( height ) / width;
		if ( f == mm && n == stop && w == gateWidth && h == gateHeight &&
			 state.irisBladeCount == glass.irisBladeCount &&
			 state.irisBladeCurvature == glass.irisBladeCurvature )
			return;
		// Start from the actual prescription each time so zooming out and back
		// cannot accumulate dimensional round-off in the optical surfaces.
		auto next = frontier::LensPrescriptionLibrary::fromPresetId( objective.defaultPrescription );
		if ( next.surfaces.empty() || next.surfaces.size() > objective.maxSurfacesPerLens )
			throw std::invalid_argument( "Lens prescription outside registered surface budget" );
		if ( !( n >= next.maxApertureFStop ) || !next.scaleToTargetEfl( f ) )
			throw std::invalid_argument( "Camera iris or framing is outside this lens prescription" );
		next.sensorWidthMm = w;
		next.sensorHeightMm = h;
		next.currentApertureFStop = n;
		next.irisBladeCount = state.irisBladeCount;
		next.irisBladeCurvature = state.irisBladeCurvature;
		next.bokehMode = objective.bokehMode;
		auto fitted = frontier::fitOpticalTransfer4D( next, objective.rayGridRings );
		if ( !fitted.paraxial.valid || std::abs( fitted.paraxial.eflY_Mm - f ) > f * 1.e-4 )
			throw std::runtime_error( "Frontier optical axis is inconsistent with camera framing" );
		auto pairs = frontier::tracePairwiseCoatingGhosts(
			next, objective.enablePairwiseGhosts ? objective.maxGhostPairs : 0u );
		glass = std::move( next );
		fit = std::move( fitted );
		ghosts = std::move( pairs );
		mm = f;
		stop = n;
		gateWidth = w;
		gateHeight = h;
		++revision;
	}

public:
	MountedView mount;
	explicit CinemaFrontier( ::engine::core::ConfigRegistry& registry )
		: objective( *::engine::core::requireConfigOrThrow( Objective::loadDefaultConfig( registry ) ) ),
		  sensor( *::engine::core::requireConfigOrThrow( Receiver::loadDefaultConfig( registry ) ) ),
		  mount( *::engine::core::requireConfigOrThrow( Rig::loadDefaultConfig( registry ) ) ) {}
	const Objective& profile() const { return objective; }
	const auto& receiver() const { return sensor.sensor; }
	const auto& prescription() const { return glass; }
	const auto& transfer() const { return fit; }
	const auto& pairs() const { return ghosts; }
	bool rollingReadout() const { return frontier::rollingReadout( receiver() ); }
	// Prepare before the first integration step without manufacturing a
	// focus mark or tracing a second lens. A solved lens with zero active
	// pairs automatically requests the corresponding live-mask variant.
	frontier::CinemaProgram program( float signedUnit ) const {
		return {
			frontier::lensOperations( lensContext( signedUnit ), objective.maxGhostPairs ),
			frontier::sensorOperations( sensor.colorPipelineMode, receiver(), sensor.film, sensorContext() ),
			sensor.colorPipelineMode };
	}
	uint64_t generation() const { return revision; }
	CinemaFrame prepare( const ::engine::camera::PhysicalLensState& state, uint32_t width, uint32_t height,
						 float signedUnit, float gain, float headroom, simd_float3 velocity, uint32_t frame ) {
		if ( !width || !height || !( std::isfinite( gain ) && gain > 0.f ) )
			throw std::invalid_argument( "Invalid camera gate or exposure" );
		calibrate( state, width, height );
		auto optical = lensContext( signedUnit );
		optical.nearPlaneCm = state.nearPlaneCm;
		optical.farPlaneCm = state.farPlaneCm;
		optical.focusDistanceM = state.focusDistanceM;
		optical.apertureFStop = state.apertureFStop;
		optical.irisRotationRad = state.irisRotationRad;
		optical.frameIndex = frame;
		auto c = sensorContext();
		c.frameIndex = frame;
		// The operator's meter has integrated the actual open interval and
		// sensitivity. Only the gain-dependent noise uses ISO again.
		auto active = sensor.sensor;
		active.shutterAngleDeg = state.shutterAngleDeg;
		active.iso = state.iso;
		c.meteredShutterAngleDeg = active.shutterAngleDeg;
		c.exposureGain = gain;
		c.edrHeadroom = headroom;
		c.rollingSkewUvPerRow = state.rollingShutterSkewUv( velocity, float( width ) / float( height ) );
		c.aspectMatteRect =
			frontier::computeAspectMatteRect( mount.rig().aspectMatte(), float( width ) / height );
		return { frontier::buildMultiElementLensGpuPacket( glass, fit, uint32_t( ghosts.size() ), width, height,
														   optical ),
				 frontier::buildCinemaSensorAndPrintGpuPacket( sensor.colorPipelineMode, active, sensor.hncs,
															   sensor.film, width, height, c ) };
	}
};
} // namespace game::orra::lighting
