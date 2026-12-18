#pragma once
#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/TracksAndFollow/SmartFollowAndFraming.hpp"
#include <optional>
#include "Engine/Camera/CinemaLab/CinemaCameraController.hpp"
#include "Game/Lighting/CinemaFrontier.hpp"
#include "Engine/Render/WaveOptics/GlintPolarizedVrs.hpp"
#include <limits>
#include <stdexcept>

// Game inputs are framing marks in millimetres, focus in centimetres and
// a collision-tested line from eye to subject. Projection, exposure optics,
// filter composition, film response and the layer stack belong to the engine.
namespace game::orra::lighting {
namespace cine = ::engine::camera;
namespace config = ::engine::core;
namespace wave = ::engine::render::wave_optics;

// The camera observes the scene. Probe maps and separated radiance
// terms must be measurable at the original pixel without the lens warp.
struct DisplaySignal {
	static bool isPicture( int view ) { return view == 0 || view == 5 || view == 7 || view == 9; }
	static bool illumination( int view ) {
		return view == 6 || view == 12 || view == 13 || view == 15 || view == 24;
	}
	// x selects pre-encoded data. A positive y maps exposed scene light
	// with the shared project graph. Zero means the lab already developed it.
	static simd_float2 resolve( int view, float lightGain, bool linearOutput ) {
		if ( isPicture( view ) )
			return simd_make_float2( 0.f, linearOutput ? 1.f : 0.f );
		if ( illumination( view ) ) {
			if ( !( lightGain > 0.f ) || !std::isfinite( lightGain ) )
				throw std::invalid_argument( "Invalid inspection exposure" );
			return simd_make_float2( 0.f, lightGain );
		}
		return simd_make_float2( 1.f, 0.f );
	}
};

struct Framing {
	float referenceFocalMm, closeApertureMultiplier, wideApertureMultiplier;
	bool maintainField, useFrontier, focusSubject;
	float trackingWeight, travelHeightCm, trackingLimitCm;
	bool prescriptionGate, controllerExposure;
	cine::PhysicalLensState meter;
	float referenceWidthMm, eyeOffsetCm, portraitMm, travelMm, portraitBoom, travelBoom, closeSlope,
		closeBoomSlope;
	static config::ConfigResult<Framing> fromConfig( const config::ConfigObject& object,
													 std::string_view path ) {
		config::ConfigReader reader( object, path );
		(void)reader.requireSchemaVersion( 1 );
		Framing f{};
		f.referenceFocalMm =
			reader.requireFloat( "reference_focal_mm", cine::kLensMinFocalMm, cine::kLensMaxFocalMm );
		f.closeApertureMultiplier = reader.requireFloat( "close_aperture_multiplier", .01f, 64.f );
		f.wideApertureMultiplier = reader.requireFloat( "wide_aperture_multiplier", .01f, 64.f );
		f.maintainField = reader.requireBool( "maintain_framing_through_focus" );
		f.useFrontier = reader.requireBool( "cinema_frontier" );
		f.focusSubject = reader.requireBool( "focus_framing_subject" );
		f.controllerExposure = reader.requireBool( "controller_exposure" );
		f.meter.iso = reader.requireFloat( "meter_iso", 25.f, 409600.f );
		f.meter.frameRateFps = reader.requireFloat( "meter_frame_rate_fps", 1.f, 480.f );
		f.meter.shutterAngleDeg =
			reader.requireFloat( "meter_shutter_angle_deg", cine::kMinRotaryShutterDeg, 360.f );
		f.meter.apertureFStop = reader.requireFloat( "meter_fstop", .5f, 64.f );
		f.meter.opticalTransmission = reader.requireFloat( "meter_transmission", .25f, 1.f );
		f.trackingWeight = reader.requireFloat( "tracking_influence", 0.f, 1.f );
		f.travelHeightCm = reader.requireFloat( "travel_anchor_height_cm", 0.f, 500.f );
		f.trackingLimitCm = reader.requireFloat( "tracking_limit_cm", 0.f, 1000.f );
		f.prescriptionGate = reader.requireBool( "use_prescription_gate" );
		f.referenceWidthMm = reader.requireFloat( "reference_gate_width_mm", 1.f, 200.f );
		f.eyeOffsetCm = reader.requireFloat( "portrait_eye_offset_cm", -100.f, 100.f );
		f.portraitMm = reader.requireFloat( "portrait_focal_mm", cine::kLensMinFocalMm, cine::kLensMaxFocalMm );
		f.travelMm = reader.requireFloat( "travel_focal_mm", cine::kLensMinFocalMm, cine::kLensMaxFocalMm );
		f.portraitBoom = reader.requireFloat( "portrait_boom_cm", 1.f, 10000.f );
		f.travelBoom = reader.requireFloat( "travel_boom_cm", 1.f, 10000.f );
		f.closeSlope = reader.requireFloat( "close_zoom_focal_slope_mm", 0.f, cine::kLensMaxFocalMm );
		f.closeBoomSlope = reader.requireFloat( "close_zoom_boom_slope_cm", 0.f, 10000.f );
		if ( auto state = reader.finishStrict(); !state )
			return config::configErr<Framing>( std::move( state ).error() );
		return config::configOk<Framing>( f );
	}
};
struct ShotMark {
	simd_float3 eyeCm, subjectCm;
	float focalMm, wide, focusCm;
	// The subject follows the authored height channel before operator pan.
	simd_float3 referenceCm{};
};
struct Exposure {
	simd_float4x4 clip, stable;
	simd_float3 eyeCm;
	float focalPx, focusCm, entrancePupilMm;
};
// The operator supplies the requested boom and line of sight. The engine
// samples off-axis obstructions before the city enforces its actual stair,
// roof and parapet clearance. All points here are absolute centimetres.
class TravelHead {
	using Follow = cine::tracks::SmartFollowAndFramingConfig;
	const Follow tuning;
	cine::tracks::MultiWhiskerOcclusionSolver reach;
	cine::tracks::OcclusionSolveResult last;
	simd_float3 target{}, request{}, safe{};
	std::optional<uint64_t> stamp;

public:
	explicit TravelHead( config::ConfigRegistry& registry )
		: tuning( *config::requireConfigOrThrow( Follow::loadDefaultConfig( registry ) ) ),
		  reach( tuning.multiWhiskerOcclusion ) {}
	void release() { stamp.reset(); }
	const auto& contact() const { return last; }
	template <class District>
	simd_float3 place( const District& city, simd_float3 pivot, simd_float3 eye, uint64_t tick, float seconds,
					   bool cut ) {
		if ( stamp && tick == *stamp && !cut && simd_equal( pivot, target ) && simd_equal( eye, request ) )
			return safe;
		const auto forward = pivot - eye;
		const auto right = simd_cross( forward, simd_make_float3( 0.f, 0.f, 1.f ) );
		if ( !( simd_length_squared( right ) > 1.e-6f ) ) {
			release();
			return city.camera( pivot, eye );
		}
		const bool reset = cut || !stamp || tick < *stamp || tick > *stamp + 1;
		const bool sameTick = !reset && stamp && tick == *stamp;
		if ( reset )
			reach.reset( simd_length( forward ) );
		auto test = []( const void* context, simd_float3 origin, simd_float3 ray, float extent,
						float& distance ) noexcept {
			const auto* district = static_cast<const District*>( context );
			const auto end = origin + ray * extent;
			const auto visible = district->camera( origin, end, 0.f );
			// City evaluates origin + (end-origin)*far. Match its open
			// endpoint exactly across positive and negative city coordinates.
			if ( simd_equal( origin + ( end - origin ), visible ) )
				return false;
			// Work with projected distance to tolerate absolute coordinate rounding.
			distance = std::clamp( simd_dot( visible - origin, ray ), 0.f, extent );
			return distance < extent;
		};
		const auto side = simd_normalize( right );
		const auto up = simd_normalize( simd_cross( side, forward ) );
		last = reach.solve( pivot, eye, side, up, tuning.followFraming.minArmLengthCm,
							( reset || sameTick ) ? 0.f : seconds, { test, &city } );
		target = pivot;
		request = eye;
		stamp = tick;
		// Keep the exact requested position when the probe fan is unobstructed.
		const auto proposed =
			simd_distance_squared( last.resolvedEyeCm, eye ) < 1.e-8f ? eye : last.resolvedEyeCm;
		safe = city.travelCamera( pivot, proposed );
		// A second view of this tick still needs a safe eye and matching
		// contact, but it must not change the spring for the next tick.
		reach.acceptClearance( pivot, safe, last, !sameTick );
		return safe;
	}
	template <class District> bool clears( const District& city, simd_float3 candidate ) const {
		if ( !stamp || simd_equal( candidate, safe ) )
			return true;
		// A chord between two valid views may cross a corner. Test the
		// actual candidate without stepping any simulated camera state.
		return simd_equal( city.travelCamera( target, candidate ), target + ( candidate - target ) );
	}
};

class SceneCamera {
	using Profiles = cine::OpticalFiltersAndFilmConfig;
	using OpticalRig = cine::CinemaCameraRigOptics;
	const Framing framing;
	const Profiles film;
	float gateScale = 1.f;
	CinemaFrontier optics;
	TravelHead travel;
	const cine::lab::CinemaCameraControllerConfig controls;
	cine::lab::CinemaCameraController operatorHead;
	float relativeGain = 1.f;
	cine::CameraDirector director;
	const uint32_t layer;
	OpticalRig fitted;
	bool first = true;
	ShotMark solvedMark{};
	uint64_t lastTick = 0;
	simd_float3 velocity{ 0.f, 0.f, 0.f };
	float distanceUnit = 1.f;
	cine::FixedTickCameraInterpolator interpolator;
	cine::CameraPose presentedPose{};
	simd_float3 lastReference{};

	static void add( cine::OpticalFilterStack& stack, cine::OpticalFilterSlot filter ) {
		if ( !stack.push( filter ) )
			throw std::runtime_error( "Invalid or overfull optical filter stack" );
	}

public:
	explicit SceneCamera( config::ConfigRegistry& registry )
		: framing( *config::requireConfigOrThrow( registry.loadGame<Framing>( "Lighting/Framing" ) ) ),
		  film( *config::requireConfigOrThrow( Profiles::loadDefaultConfig( registry ) ) ), optics( registry ),
		  travel( registry ), controls( *config::requireConfigOrThrow(
								  cine::lab::CinemaCameraControllerConfig::loadDefaultConfig( registry ) ) ),
		  operatorHead( controls ), director( *config::requireConfigOrThrow(
										cine::CameraDirectorConfig::loadDefaultConfig( registry ) ) ),
		  layer( director.addCustomLayer( std::numeric_limits<int32_t>::max() ) ) {
		const auto lens =
			*config::requireConfigOrThrow( cine::PhysicalLensConfig::loadDefaultConfig( registry ) );
		fitted.lens = lens.defaultLens;
		if ( framing.useFrontier ) {
			// A fitted multi-element objective supplies the iris. Focus marks
			// drive subject distance only when the framing controller is armed.
			const auto& spec = optics.profile();
			fitted.lens.apertureFStop = spec.apertureFStop;
			fitted.lens.irisBladeCount = spec.irisBladeCount;
			fitted.lens.irisBladeCurvature = spec.irisBladeCurvature;
			fitted.lens.irisRotationRad = spec.irisRotationRad;
			fitted.lens.focusDistanceM = spec.focusDistanceM;
			if ( framing.prescriptionGate ) {
				const auto& gate = optics.mount.rig().scheimpflug();
				fitted.lens.sensor.widthMm = gate.sensorWidthMm;
				fitted.lens.sensor.heightMm = gate.sensorHeightMm;
				gateScale = gate.sensorWidthMm / framing.referenceWidthMm;
			}
		}
		if ( fitted.lens.useInfiniteFarPlane )
			throw std::invalid_argument(
				"The finite-depth street and skin passes require a finite projection" );
		// History and the aperture gather store signed travel in half.
		// Use a power of two to preserve its precision at long ranges.
		while ( fitted.lens.farPlaneCm / distanceUnit > 65504.f )
			distanceUnit *= 2.f;
		fitted.film = film.defaultFilm;
		director.autofocus() = lens.defaultAutofocus;
		director.exposureMeter() = lens.defaultExposureMeter;
		fitted.filters = director.currentFilters();
		if ( film.defaultNdOpticalDensity > 0.f )
			add( fitted.filters, cine::OpticalFilterSlot::makeNeutralDensity( film.defaultNdOpticalDensity ) );
	}
	TravelHead& boom() { return travel; }
	const Framing& marks() const { return framing; }
	bool frontierMode() const { return framing.useFrontier; }
	bool automatic() const { return controls.exposureMode == cine::lab::ExposureTriangleMode::AutoMeteredEV; }
	float skyCompensation( float scale ) const { return automatic() ? 1.f : scale; }
	const auto& controller() const { return operatorHead; }
	CinemaFrontier& objective() { return optics; }
	simd_float3 travelAnchor( simd_float3 root, float heightCm, uint64_t tick, double secondsPerTick,
							  bool cut ) {
		root.z = heightCm + framing.travelHeightCm;
		if ( !framing.useFrontier )
			return root;
		const auto settled = optics.mount.follow( root, tick, secondsPerTick, cut );
		const auto delta = ( settled - root ) * framing.trackingWeight;
		const float desired = simd_length( delta );
		return desired > framing.trackingLimitCm ? root + delta * ( framing.trackingLimitCm / desired )
												 : root + delta;
	}
	// Inspection is read-only. Never advance the mount, autofocus or iris on a query.
	const ShotMark* mark() const { return first ? nullptr : &solvedMark; }
	const auto& current() const { return director.currentOptics(); }
	const auto& lens() const { return fitted.lens; }
	const auto& pose() const { return presentedPose; }
	const auto& filters() const { return film; }
	void setPresentationAlpha( float alpha, float frameDtSec, bool cut ) noexcept {
		if ( first )
			return;
		// A scene discontinuity invalidates both interpolation endpoints.
		// A velocity reset alone would still interpolate from the old view.
		if ( cut )
			interpolator.reset( director.currentPose() );
		const bool fullTick = !( alpha < 1.f );
		if ( !cut && fullTick && !( frameDtSec > 0.f ) ) {
			presentedPose = director.currentPose();
			return;
		}
		presentedPose = interpolator.present( fullTick ? 1.f : alpha, frameDtSec, cut, velocity );
	}
	template <class District>
	bool clearAt( const District& city, simd_float3 origin, float alpha ) const {
		// A change of physical field needs the endpoint that was framed
		// with that lens. Do not mix an earlier radius with a new zoom.
		const auto& prior = interpolator.prevTickPose().lens;
		const auto& next = interpolator.currTickPose().lens;
		return prior.horizontalFocalScale() == next.horizontalFocalScale() &&
			   travel.clears( city, interpolator.sampleAtAlpha( alpha ).positionCm + origin );
	}
	void shiftOrigin( simd_float3 deltaCm ) noexcept {
		lastReference -= deltaCm;
		interpolator.shiftOrigin( deltaCm );
		presentedPose.positionCm -= deltaCm;
	}
	// All passes reading the submitted depth must agree with its projection.
	// Standalone visual modules keep their own configuration.
	template <class Profile> Profile forView( Profile profile ) const {
		profile.nearPlaneCm = lens().nearPlaneCm;
		profile.farPlaneCm = lens().farPlaneCm;
		return profile;
	}
	float depthUnitCm() const { return distanceUnit; }
	// Centimetres for depth, pixels for the radius of confusion. Read the
	// exact lens solved for this submission, including any current blend.
	simd_float4 planes() const {
		const auto& applied = lens();
		return { applied.nearPlaneCm, applied.farPlaneCm, distanceUnit,
				 frontierMode() ? optics.profile().maxCocPx : film.defaultDofMaxCocPx };
	}
	const cine::CameraPose& locate( const ShotMark& mark, uint64_t tick, float tickSeconds, bool cut,
									std::optional<float> skyScale = std::nullopt ) {
		const bool discontinuity = first || cut || tick < lastTick;
		const float elapsedSeconds = discontinuity ? 0.f : float( tick - lastTick ) * tickSeconds;
		if ( !( mark.focusCm > 0.f ) || !std::isfinite( mark.focusCm ) || !std::isfinite( elapsedSeconds ) ||
			 elapsedSeconds < 0.f || !std::isfinite( mark.wide ) || !( mark.focalMm > 0.f ) ||
			 !std::isfinite( mark.focalMm ) ||
			 !std::isfinite( simd_reduce_add( mark.eyeCm ) + simd_reduce_add( mark.subjectCm ) ) ||
			 !( simd_distance( mark.eyeCm, mark.subjectCm ) > 0.f ) )
			throw std::invalid_argument( "Invalid optical framing mark" );
		const bool updateMeter = automatic() && ( discontinuity || tick != lastTick );
		if ( updateMeter && ( !skyScale || !std::isfinite( *skyScale ) || *skyScale <= 0.f ) )
			throw std::invalid_argument( "Automatic exposure requires a calibrated camera meter reading" );
		auto optics = fitted;
		auto& state = optics.lens;
		if ( framing.focusSubject )
			state.focusDistanceM = mark.focusCm * .01f;
		const float target = mark.focalMm * gateScale * ( state.focalLengthMm / framing.referenceFocalMm );
		if ( framing.maintainField ) {
			if ( !state.setFramedFocalMm( target ) )
				throw std::invalid_argument( "Required image field falls outside the fitted lens range" );
		} else {
			if ( target < state.minFocalMm || target > state.maxFocalMm )
				throw std::invalid_argument( "Nominal lens mark outside available zoom range" );
			state.setFocalLengthMm( target, false );
		}
		// The framing mark owns the lens, focus and gate. The body owns
		// the capture interval and rating, unless a camera operator has
		// selected the CinemaLab exposure controls for this session.
		if ( framing.controllerExposure ) {
			state.opticalTransmission = controls.opticalTransmission;
			state.setTStop( controls.tStop );
			state.shutterAngleDeg = controls.shutterAngleDeg;
			state.frameRateFps = controls.frameRateFps;
			state.iso = controls.iso;
		} else if ( framing.useFrontier ) {
			state.sensor.baseIso = this->optics.receiver().baseIso;
			state.iso = this->optics.receiver().iso;
			state.shutterAngleDeg = this->optics.receiver().shutterAngleDeg;
		}
		// The selected receiver supplies the readout duration. Project its
		// angular motion with the same physical gate and focal length in both passes.
		if ( framing.useFrontier ) {
			const auto& sensor = this->optics.receiver();
			const bool scanning = this->optics.rollingReadout();
			state.sensor.shutterMode =
				scanning ? cine::ShutterReadoutMode::RollingTopToBottom : cine::ShutterReadoutMode::Global;
			state.sensor.readoutTimeMs = scanning ? sensor.rollingReadoutMs : 0.f;
		}
		state.exposureBiasEv += controls.exposureBiasEv;
		const float iris = std::lerp( framing.closeApertureMultiplier, framing.wideApertureMultiplier,
									  std::clamp( mark.wide, 0.f, 1.f ) );
		state.apertureFStop *= iris;
		if ( !( state.apertureFStop >= .5f && state.apertureFStop <= 64.f ) )
			throw std::invalid_argument( "Framed iris outside supported optical range" );
		const auto request =
			cine::CameraPose::lookAt( mark.eyeCm, mark.subjectCm, cine::CameraLens::fromPhysicalLens( state ) );
		if ( discontinuity ) {
			operatorHead.applyConfig( controls );
			operatorHead.exposureMeterMutable() = director.exposureMeter();
			operatorHead.setExposureMode( controls.exposureMode, false );
		}
		operatorHead.physicalLensMutable() = state;
		operatorHead.snapShutterAngleDeg( state.shutterAngleDeg );
		if ( discontinuity )
			operatorHead.setInternalNdStops( 0.f ).lockExposureNow();
		auto reference = framing.meter;
		reference.apertureFStop *= iris;
		// DirectSky supplies the inverse of the calibrated scene signal.
		// Transfer its units to the physical meter at the current stop.
		// Repeated draw calls must not step adaptation at zero dt.
		float sceneLuminance = -1.f;
		if ( updateMeter ) {
			const float unitEv = cine::AutoExposureMeter{}.ev100FromSceneLuminance( 1.f );
			sceneLuminance = std::exp2( reference.computeEv100() - unitEv ) / *skyScale;
			if ( !( sceneLuminance > 0.f ) || !std::isfinite( sceneLuminance ) )
				throw std::invalid_argument( "Invalid camera luminance" );
		}
		operatorHead.setPose( request );
		if ( updateMeter && discontinuity && !operatorHead.snapMeteredExposure( sceneLuminance ) )
			throw std::logic_error( "Camera cut requires an active calibrated meter" );
		const auto& composed = operatorHead.step( elapsedSeconds, sceneLuminance );
		state = operatorHead.physicalLens();
		// The existing city meter is calibrated across the framing sweep.
		// Charge deviations from that calibration just once, before any
		// external matte box. The controller accounts for internal ND.
		relativeGain = std::exp2( reference.computeEv100() - operatorHead.currentEv100() );
		if ( !( relativeGain > 0.f ) || !std::isfinite( relativeGain ) )
			throw std::runtime_error( "Unrepresentable camera exposure" );
		director.setLayerPose( layer, composed, 1.f, discontinuity );
		if ( !director.setLayerOptics( layer, optics ) )
			throw std::runtime_error( "Camera optics layer unavailable" );
		cine::CameraDirector::UpdateInputs inputs;
		inputs.playerPosCm = mark.subjectCm;
		inputs.dtSec = elapsedSeconds;
		const auto previous = director.currentPose().rotation;
		const auto solved = director.update( inputs );
		if ( discontinuity )
			velocity = { 0.f, 0.f, 0.f };
		else if ( elapsedSeconds > 0.f ) {
			auto rotation = simd_normalize( simd_mul( simd_inverse( previous ), solved.rotation ) );
			if ( rotation.vector.w < 0.f )
				rotation.vector = -rotation.vector;
			const auto v = rotation.vector.xyz;
			const float norm = simd_length( v );
			velocity = norm > 0.f
						   ? v * ( 2.f * std::atan2( norm, rotation.vector.w ) / ( norm * elapsedSeconds ) )
						   : simd_make_float3( 0.f, 0.f, 0.f );
		}
		// The rendered subject is at the current tick. Express the old
		// view in that reference frame before interpolating orbit and pan.
		const bool restart = discontinuity || tick - lastTick > 1;
		const auto referenceCm = mark.referenceCm;
		if ( !restart && !simd_equal( lastReference, referenceCm ) )
			interpolator.shiftOrigin( lastReference - referenceCm );
		lastReference = referenceCm;
		if ( restart || tick > lastTick )
			interpolator.pushTickPose( solved, restart );
		else
			interpolator.updateCurrentTickPose( solved );
		presentedPose = solved;
		const auto& applied = director.currentLens();
		solvedMark = { solved.positionCm,
					   solved.positionCm + solved.forward() * simd_distance( mark.eyeCm, mark.subjectCm ),
					   applied.effectiveFocalMm(), mark.wide, applied.focusDistanceM * 100.f, referenceCm };
		first = false;
		lastTick = tick;
		return director.currentPose();
	}
	cine::CameraOpticsGpuPacket packet( uint32_t width, uint32_t height, simd_float3 sunDirection,
										uint32_t frame, float meteredGain ) const {
		if ( first || !( meteredGain > 0.f ) || !std::isfinite( meteredGain ) )
			throw std::logic_error( "Camera needs a pose and a positive measured exposure" );
		const auto& activePose = pose();
		cine::CameraOpticsSceneContext ctx{};
		ctx.unitSunDir = sunDirection;
		ctx.cameraForward = activePose.forward();
		ctx.cameraRight = activePose.right();
		ctx.cameraUp = activePose.up();
		ctx.frameIndex = frame;
		ctx.camAngularVelRadPerSec = velocity;
		ctx.exposureOverrideGain = meteredGain * relativeGain;
		ctx.signedDepthUnitCm = distanceUnit;
		ctx.dofMaxCocPx = film.defaultDofMaxCocPx;
		ctx.glarePyramidDivisor = film.glarePyramidDivisor;
		return cine::buildCameraOpticsGpuPacket( director.currentLens(), director.currentFilters(),
												 director.currentFilm(), width, height, ctx );
	}
	CinemaFrame frontierFrame( uint32_t width, uint32_t height, uint32_t frame, float gain ) {
		if ( !framing.useFrontier || first )
			throw std::logic_error( "Frontier camera frame without active lens" );
		return optics.prepare( director.currentLens(), width, height, distanceUnit, gain,
							   director.currentFilm().edrHeadroom, velocity, frame );
	}
	Exposure expose( uint32_t width, uint32_t height, simd_float2 jitter ) const {
		if ( first || !width || !height )
			throw std::logic_error( "Camera was not located before exposure" );
		const auto& solved = pose();
		const auto& lens = director.currentLens();
		const auto view = solved.viewMatrix();
		auto projection = lens.reversedZProjMatrix( float( width ) / height );
		const auto stable = simd_mul( projection, view );
		projection.columns[2].xy += jitter;
		return { simd_mul( projection, view ),
				 stable,
				 solved.positionCm,
				 lens.horizontalFocalScale() * ( .5f * width ),
				 lens.focusDistanceM * 100.f,
				 lens.effectiveFocalMm() / lens.apertureFStop };
	}
};
} // namespace game::orra::lighting
