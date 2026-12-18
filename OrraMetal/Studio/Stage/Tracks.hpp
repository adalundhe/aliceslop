#pragma once

// Rails and the cameras that ride them: the engine's CameraSplineTrack and CameraTrackCart, and for each
// camera the engine's CameraTrackAutomationEngine, which works its lens, its aim and its speed. A rail is
// also what a light's trolley runs along, so it is a thing of its own and a camera names the one it rides.

#include "Engine/Camera/TracksAndFollow/CameraTrackAutomation.hpp"
#include "Engine/Camera/TracksAndFollow/CameraTrackSystem.hpp"
#include "Show.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace orra::stage {

namespace tracks = ::engine::camera::tracks;

// How a rail is drawn through its knots.
struct RailShape {
	tracks::SplineCurveType curve = tracks::SplineCurveType::CentripetalCatmullRom;
	bool closedLoop = false;
	float tension = 0.f;
	float continuity = 0.f;
	float bias = 0.f;
};

// How a camera travels along its rail.
struct RideDrive {
	tracks::TrackDriveMode drive = tracks::TrackDriveMode::TimeSpeedDolly;
	tracks::DollyPlaybackWrap wrap = tracks::DollyPlaybackWrap::Clamp;
	// Covers the whole rail over the shot, easing in and out, in place of a steady speed.
	bool easedOverShot = false;
	float speedCmPerSec = 180.f;
	float startArcCm = 0.f;
	// How far above the place of what it attends to it looks: a person's place is where they stand.
	float subjectHeightCm = 150.f;
	// How the lens finds its focus, and the engine's two solvers that act on the lens.
	tracks::FocusAutomationMode focus = tracks::FocusAutomationMode::ManualOrCurve;
	tracks::DollyZoomDesc dollyZoom{};
	tracks::ExposureLockDesc exposureLock{};
};

class Rails final : public System {
public:
	static void describe( std::vector<Kind>& kinds, Json& catalog, const tracks::CameraTrackSystemConfig& config,
						  const tracks::CameraTrackAutomationConfig& automated ) {
		kinds.push_back( Kind::of<RailShape>( "camera", "rail" )
							 .when( "tension", "curve", { "KochanekBartelsTcb" } )
							 .when( "continuity", "curve", { "KochanekBartelsTcb" } )
							 .when( "bias", "curve", { "KochanekBartelsTcb" } )
							 .list( "knots",
									Kind::of<tracks::SplineTrackKnot>( "camera", "knot" )
										.place( "positionCm" )
										.place( "lookAtHintCm" )
										.aim( "lookAtHintCm" )
										.when( "tension", "useCustomTcb", { "true" } )
										.when( "continuity", "useCustomTcb", { "true" } )
										.when( "bias", "useCustomTcb", { "true" } )
										.rules,
									4096 )
							 .looks( "path", "second" )
							 .first( { "knots", "curve", "closedLoop" } ) );
		Kind ride = Kind::of<RideDrive>( "camera", "camera" );
		ride.rules = describe::rules( usual( config, automated ) );
		kinds.push_back( ride.link( "rail", { "camera.rail" } )
							 .link( "aimRail", { "camera.rail" } )
							 .link( "subject", { "*" } )
							 .when( "aimRail", "drive", { "DualPathLookAtRail" } )
							 .when( "speedCmPerSec", "drive", { "TimeSpeedDolly" } )
							 .when( "easedOverShot", "drive", { "TimeSpeedDolly" } )
							 .when( "wrap", "drive", { "TimeSpeedDolly" } )
							 .level( "subjectHeightCm", { .from = "subject" } )
							 .looks( "camera", "glass" )
							 .first( { "rail", "drive", "speedCmPerSec", "easedOverShot", "subject", "aimRail", "focus" } ) );

		// What works a camera: the engine's lanes, zones, markers, rules and bindings. Each names the camera it
		// works, or none to work every camera on the stage.
		using namespace tracks;
		kinds.push_back( Kind::of<AutomationLaneDesc>( "camera", "lane" )
							 .own( "laneId" )
							 .link( "camera", { "camera.camera" } )
							 .names( "boundSourceId", { "camera.zone", "camera.rule" } )
							 .when( "boundSourceId", "driverDomain", { "SpatialVolumeWeight", "TriggerLocalAgeSec" } )
							 .when( "boundEffectChannel", "driverDomain", { "EffectChannelValue" } )
							 .place( "landmarkPosCm" )
							 .when( "landmarkPosCm", "driverDomain", { "LandmarkProximityM" } )
							 .list( "keys", describe::rules<tracks::AutomationKeyframe>(), automated.capacities.maxKeyframesPerLane )
							 .curve( "keys", "domain", "value", "driverDomain", { "ElapsedTimeSec" } )
							 .looks( "curve", "quiet" )
							 .first( { "param", "driverDomain", "keys", "blendMode" } )
							 .drives( "param", "time" ) );
		kinds.push_back( Kind::of<SpatialAutomationVolumeDesc>( "camera", "zone" )
							 .own( "volumeId" )
							 .link( "camera", { "camera.camera" } )
							 .link( "corridor", { "camera.rail" } )
							 .place( "centerCm" )
							 .when( "centerCm", "shape", { "Sphere", "Box", "Capsule" } )
							 .when( "radiusCm", "shape", { "Sphere", "Capsule", "SplineCorridor" } )
							 .when( "halfExtentsOrEndCm", "shape", { "Box", "Capsule" } )
							 .when( "rotation", "shape", { "Box" } )
							 .when( "minAltitudeCm", "shape", { "AltitudeBand" } )
							 .when( "maxAltitudeCm", "shape", { "AltitudeBand" } )
							 .when( "corridor", "shape", { "SplineCorridor" } )
							 .when( "corridorSamples", "shape", { "SplineCorridor" } )
							 .fresh( "overrides", Json::object().set( "enabled", true ) )
							 .turn( "rotation" )
							 .reach( "radiusCm" )
							 .reach( "featherMarginCm", { .past = "radiusCm" } )
							 .size( "halfExtentsOrEndCm", { .about = "rotation", .other = "shape", .values = { "Box" } } )
							 .end( "halfExtentsOrEndCm", { .other = "shape", .values = { "Capsule" } } )
							 .level( "minAltitudeCm" )
							 .level( "maxAltitudeCm" )
							 .looks( "region", "first" )
							 .first( { "shape", "probeSource", "featherMarginCm", "overrides" } )
							 .drives( "overrides", "where" ) );
		kinds.push_back( Kind::of<SpatialTrackMarkerDesc>( "camera", "marker" )
							 .own( "markerId" )
							 .link( "camera", { "camera.camera" } )
							 .names( "cueId", { "*" } )
							 .looks( "moment", "quiet" )
							 .first( { "domain", "triggerValue", "cueId" } ) );
		kinds.push_back(
			Kind::of<AutomationTriggerRuleDesc>( "camera", "rule" )
				.own( "ruleId" )
				.link( "camera", { "camera.camera" } )
				.names( "sourceId", { "camera.zone", "camera.marker", "*" } )
				.names( "targetLaneOrCueId", { "camera.lane", "*" } )
				.place( "thresholdLandmarkPosCm" )
				.unless( "sourceId", "triggerKind", { "OnThresholdCross" } )
				.when( "thresholdDomain", "triggerKind", { "OnThresholdCross" } )
				.when( "thresholdValue", "triggerKind", { "OnThresholdCross" } )
				.when( "hysteresis", "triggerKind", { "OnThresholdCross" } )
				.when( "triggerOnRisingEdge", "triggerKind", { "OnThresholdCross" } )
				.when( "thresholdEffectChannel", "triggerKind", { "OnThresholdCross" } )
				.when( "thresholdLandmarkPosCm", "triggerKind", { "OnThresholdCross" } )
				.when( "targetParam", "actionKind", { "AdsrParamPulse" } )
				.when( "actionBlendMode", "actionKind", { "AdsrParamPulse" } )
				.when( "startValue", "actionKind", { "RackFocusPull", "TrackSpeedRamp" } )
				.when( "useCurrentAsStart", "actionKind", { "RackFocusPull", "TrackSpeedRamp" } )
				.when( "durationSec", "actionKind", { "RackFocusPull", "TrackSpeedRamp" } )
				.unless( "targetValue", "actionKind", { "EmitCue", "SetFocusMode" } )
				.when( "attackSec", "actionKind", { "AdsrParamPulse" } )
				.when( "decaySec", "actionKind", { "AdsrParamPulse" } )
				.when( "sustainLevel", "actionKind", { "AdsrParamPulse" } )
				.when( "releaseSec", "actionKind", { "AdsrParamPulse" } )
				.when( "targetLaneOrCueId", "actionKind", { "SwapLayerWeight", "EmitCue" } )
				.when( "fadeDurationSec", "actionKind", { "SwapLayerWeight", "EmitCue" } )
				.when( "focusModeTarget", "actionKind", { "SetFocusMode" } )
				// What a threshold is of goes by its domain. Two of those are shapes: how near the camera is to the
				// landmark, and how high it is.
				.reach( "thresholdValue", { .from = "thresholdLandmarkPosCm",
											.unit = "m",
											.other = "thresholdDomain",
											.values = { "LandmarkProximityM" } } )
				.level( "thresholdValue",
						{ .unit = "cm", .other = "thresholdDomain", .values = { "CameraAltitudeCm" } } )
				.looks( "rule", "quiet" )
				.first( { "triggerKind", "sourceId", "actionKind", "targetParam", "targetValue", "durationSec" } )
				.drives( "targetParam", "when" ) );
		kinds.push_back( Kind::of<EffectAutomationBindingDesc>( "camera", "binding" )
							 .own( "bindingId" )
							 .link( "camera", { "camera.camera" } )
							 .when( "customChannelId", "channel", { "CustomSlot" } )
							 .when( "curveExponent", "transferCurve", { "Power" } )
							 .when( "kneeThreshold", "transferCurve", { "ThresholdKnee" } )
							 .when( "kneeWidth", "transferCurve", { "ThresholdKnee" } )
							 .when( "springOmega", "enableSpringRecoil", { "true" } )
							 .when( "springDamping", "enableSpringRecoil", { "true" } )
							 .when( "recoilImpulseGain", "enableSpringRecoil", { "true" } )
							 .when( "pulseRateScaleHzPerUnit", "enablePulseOscillator", { "true" } )
							 .when( "pulseAmplitude", "enablePulseOscillator", { "true" } )
							 .looks( "mapping", "quiet" )
							 .first( { "channel", "targetParam", "outputMin", "outputMax" } )
							 .drives( "targetParam", "from" ) );

		// What of a camera can be worked: the engine's list, with the limits it gives each.
		Json params = Json::array();
		for ( const auto& [id, name] : describe::choices<CameraParamId>().names ) {
			const CameraParamTraits traits = cameraParamTraits( CameraParamId( id ) );
			Json each = Json::object()
							.set( "name", name )
							.set( "least", describe::detail::real( traits.minValue, 4 ) )
							.set( "most", describe::detail::real( traits.maxValue, 4 ) )
							.set( "usual", describe::detail::real( traits.defaultValue, 4 ) );
			if ( traits.blendInDiopters )
				each.set( "blend", "diopters" );
			if ( traits.blendInLogStops )
				each.set( "blend", "stops" );
			params.push( std::move( each ) );
		}
		catalog.set( "camera", Json::object()
								   .set( "enum", "CameraParamId" )
								   .set( "target", "camera" )
								   .set( "groups", Json::array().push( Json::object().set( "name", "Camera" ).set(
													   "params", std::move( params ) ) ) ) );
	}

	// A camera as the settings leave it before a person changes anything.
	[[nodiscard]] static RideDrive usual( const tracks::CameraTrackSystemConfig& config,
										  const tracks::CameraTrackAutomationConfig& automated ) {
		RideDrive out;
		out.speedCmPerSec = config.dolly.defaultSpeedCmPerSec;
		const tracks::CameraTrackAutomationEngine engine( automated );
		out.focus = engine.focusMode();
		out.dollyZoom = engine.dollyZoom();
		out.exposureLock = engine.exposureLock();
		return out;
	}

	void build( Setting& setting, Recorder& record ) override {
		saysOfZones( record );
		saysOfMarkers( record );
		saysOfCues( record );
		config_ = configured<tracks::CameraTrackSystemConfig>( setting, "Camera/TracksAndFollow/CameraTrackSystem" );
		automated_ = configured<tracks::CameraTrackAutomationConfig>( setting, "Camera/TracksAndFollow/CameraTrackAutomation" );
		seconds_ = setting.document.seconds;
		for ( const Item& item : setting.document.items ) {
			if ( item.kind != "camera.rail" )
				continue;
			const auto shape = made<RailShape>( item, setting.faults, {}, { "knots" } );
			const auto knots = listed<tracks::SplineTrackKnot>( item, "knots", setting.faults );
			if ( !shape || !knots )
				continue;
			auto rail = std::make_unique<tracks::CameraSplineTrack>( config_ );
			rail->setCurveType( shape->curve );
			rail->setClosedLoop( shape->closedLoop );
			rail->setDefaultTcb( shape->tension, shape->continuity, shape->bias );
			Shape dots{ "dots", "second", {} };
			for ( const tracks::SplineTrackKnot& knot : *knots ) {
				rail->addKnot( knot );
				dots.points.push_back( v3( knot.positionCm ) );
			}
			if ( rail->knotCount() < 2 ) {
				setting.faults.push_back( { item.id, "knots", "a rail needs two knots to have a length" } );
				continue;
			}
			rail->rebuildArcLengthTable();
			// The rail as the engine runs it: a point for every quarter metre of its length.
			const double length = rail->totalArcLengthCm();
			Shape line{ "line", "second", {} };
			const int pieces = std::clamp( int( length / 25. ), 1, 800 );
			for ( int i = 0; i <= pieces; ++i )
				line.points.push_back( v3( rail->positionAtArcLength( length * i / pieces ) ) );
			if ( line.points.size() >= 2 )
				record.shape( item.id, std::move( line ) );
			if ( !dots.points.empty() )
				record.shape( item.id, std::move( dots ) );
			record.value( item.id, "lengthCm", length );
			rails_[item.id] = std::move( rail );
		}
		for ( const Item& item : setting.document.items ) {
			if ( item.kind != "camera.camera" )
				continue;
			const auto drive = made<RideDrive>( item, setting.faults, {}, { "rail", "aimRail", "subject" },
												usual( config_, automated_ ) );
			if ( !drive )
				continue;
			Ride ride;
			ride.id = item.id;
			ride.drive = *drive;
			ride.subject = std::string( item.values.at( "subject" ).string() );
			const auto rail = rails_.find( std::string( item.values.at( "rail" ).string() ) );
			if ( rail == rails_.end() ) {
				setting.faults.push_back( { item.id, "rail", "rides no rail yet" } );
				continue;
			}
			ride.rail = rail->second.get();
			ride.cart = std::make_unique<tracks::CameraTrackCart>( config_ );
			ride.cart->attachPrimaryTrack( ride.rail );
			ride.cart->setDriveMode( ride.drive.drive );
			ride.cart->setDollySpeedCmPerSec( ride.drive.speedCmPerSec );
			ride.cart->setDollyWrap( ride.drive.wrap );
			ride.cart->resetArcLength( ride.drive.startArcCm );
			if ( ride.drive.drive == tracks::TrackDriveMode::DualPathLookAtRail ) {
				const auto aim = rails_.find( std::string( item.values.at( "aimRail" ).string() ) );
				if ( aim == rails_.end() ) {
					setting.faults.push_back( { item.id, "aimRail", "needs a second rail to aim along" } );
					continue;
				}
				ride.cart->attachAimTrack( aim->second.get() );
			}
			if ( ride.drive.drive == tracks::TrackDriveMode::CraneJibAndVistaRig ) {
				setting.faults.push_back( { item.id, "drive", "the crane is not on the stage yet" } );
				continue;
			}
			ride.engine = std::make_unique<tracks::CameraTrackAutomationEngine>( automated_ );
			ride.engine->setFocusMode( ride.drive.focus );
			ride.engine->configureDollyZoom( ride.drive.dollyZoom );
			ride.engine->configureExposureLock( ride.drive.exposureLock );
			work( ride, setting, record );
			rides_.push_back( std::move( ride ) );
		}
	}

	void step( Frame& frame, Recorder& record ) override {
		using namespace tracks;
		const size_t before = heard_;
		for ( size_t i = 0; i < rides_.size(); ++i ) {
			Ride& ride = rides_[i];
			const double progress = seconds_ > 0. ? std::clamp( frame.seconds / seconds_, 0., 1. ) : 0.;
			const auto f3 = []( V3 v ) { return simd_float3{ float( v.x ), float( v.y ), float( v.z ) }; };

			AutomationFrameInput in{};
			in.dtSec = frame.dt;
			in.frameIndex = frame.index;
			in.frameRateFps = frame.dt > 0.f ? 1.f / frame.dt : in.frameRateFps;
			const auto place = frame.places.find( ride.subject );
			in.hasSubject = place != frame.places.end();
			if ( in.hasSubject ) {
				in.subjectPosCm = f3( place->second ) + simd_float3{ 0.f, 0.f, ride.drive.subjectHeightCm };
				if ( frame.dt > 0.f && ride.sawSubject )
					in.subjectVelCmPerSec = ( in.subjectPosCm - ride.lastSubject ) / frame.dt;
				ride.lastSubject = in.subjectPosCm;
				ride.sawSubject = true;
			}
			// What the rehearsal feeds in, wherever the camera has an input of the same name.
			const auto inputs = describe::typeOf<CameraEffectInputState>();
			for ( const auto& [name, value] : frame.signals ) {
				const describe::Field* field = inputs->find( name );
				if ( field && field->kind == describe::Kind::Real )
					describe::detail::setReal( reinterpret_cast<std::byte*>( &in.effects ) + field->offset, field->size,
											   value );
			}
			// What happened on the stage is an event of that name to the camera, and a cue of that name.
			for ( size_t at = before; at < frame.heard.size(); ++at ) {
				const Frame::Event& event = frame.heard[at];
				if ( event.from == "camera" )
					continue;
				const uint32_t number = numberOf( event.name );
				(void)ride.engine->fireNamedEvent( number, float( event.amount ) );
				AutomationCueEvent cue{};
				cue.cueId = number;
				cue.payloadValue = float( event.amount );
				cue.direction = CueDirection::ExternalToCamera;
				(void)ride.engine->pushIncomingCue( cue );
			}

			::engine::camera::CameraPose pose{};
			AutomatedCameraRigState state{};
			const bool dolly = ride.drive.drive == TrackDriveMode::TimeSpeedDolly && !ride.drive.easedOverShot;
			if ( dolly ) {
				// The lens a knot gives is what the automation starts from. It is read where the cart stands
				// before it moves on, which is a frame behind where it ends.
				based( ride, ride.rail->sampleAtArcLength( ride.cart->currentArcLengthCm() ).toCameraPose().lens );
				state = ride.engine->stepWithTrackCart( *ride.cart, *ride.rail, in, ride.drive.speedCmPerSec, &pose );
			} else {
				switch ( ride.drive.drive ) {
					case TrackDriveMode::SubjectProjectedCart: {
						const simd_float3 at = in.hasSubject ? f3( place->second ) : f3( frame.subjectCm );
						if ( frame.index == 0 )
							ride.cart->resetSubjectProjection( at );
						// The cart aims a little above the place it is given, which is taken to be the ground.
						pose = ride.cart->stepSubjectProjectedCart( at, frame.dt, simd_float3{ 0.f, 0.f, 0.f } );
						break;
					}
					case TrackDriveMode::DualPathLookAtRail:
						pose = ride.cart->evaluateDualPathRail( progress, frame.dt );
						break;
					default:
						pose = ride.cart->evaluateEasedNormalizedDolly( progress );
						break;
				}
				based( ride, pose.lens );
				const double length = std::max( ride.rail->totalArcLengthCm(), 1.e-9 );
				in.trackArcLengthCm = ride.rail->projectPointGlobalArcCm( pose.positionCm );
				in.normalizedTrackU = std::clamp( in.trackArcLengthCm / length, 0., 1. );
				in.cameraPosCm = pose.positionCm;
				in.cameraRotation = pose.rotation;
				state = ride.engine->step( in );
				applyAutomationStateToCameraPose( state, pose );
			}

			const V3 at = v3( pose.positionCm ), forward = v3( pose.forward() ), up = v3( pose.up() );
			// How far along the rail it is, measured on the rail and not taken from the way it was driven.
			const double length = ride.rail->totalArcLengthCm();
			const double arc = ride.rail->projectPointGlobalArcCm( pose.positionCm );
			record.place( ride.id, "positionCm", at );
			record.place( ride.id, "forward", forward );
			record.place( ride.id, "up", up );
			recordAll( record, ride.id, state );
			record.value( ride.id, "focalLengthMm", pose.lens.focalLengthMm );
			record.value( ride.id, "sensorWidthMm", pose.lens.sensorWidthMm );
			record.value( ride.id, "apertureFStop", pose.lens.apertureFStop );
			record.value( ride.id, "focusDistanceCm", pose.lens.focusDistanceCm );
			record.value( ride.id, "arcCm", arc );
			frame.places[ride.id] = at;

			// A zone's hold on the camera, by the engine's own measure, and the moments it takes and lets go.
			for ( auto& [id, zone, inside] : ride.zones ) {
				const float weight = evaluateSpatialVolumeWeight( zone, pose.positionCm, in.subjectPosCm );
				record.value( id, "weight", weight );
				if ( ( weight > 0.f ) != inside )
					record.event( weight > 0.f ? "enter" : "leave", id );
				inside = weight > 0.f;
			}
			for ( const AutomationCueEvent& cue : ride.engine->emittedCues() ) {
				if ( cue.direction != CueDirection::CameraToExternal )
					continue;
				const auto source = ride.names.find( cue.sourceRuleOrMarkerId );
				const auto called = ride.names.find( cue.cueId );
				const std::string name = called != ride.names.end() ? called->second
										 : source != ride.names.end() ? source->second : std::to_string( cue.cueId );
				const bool marker = source != ride.names.end() && ride.markers.contains( source->second );
				record.event( marker ? "marker" : "cue", marker ? source->second : name );
				frame.heard.push_back( { "OnNamedEvent", name, cue.payloadValue, "camera" } );
			}

			if ( i == 0 ) {
				frame.camera = ride.id;
				frame.cameraCm = at;
				frame.cameraForward = forward;
				frame.trackArcCm = arc;
				frame.trackU = length > 0. ? arc / length : 0.;
				frame.cameraFocalLengthMm = pose.lens.focalLengthMm;
				frame.cameraApertureFStop = pose.lens.apertureFStop;
				frame.cameraFocusDistanceM = pose.lens.focusDistanceCm / 100.;
				if ( in.hasSubject ) {
					frame.subject = ride.subject;
					frame.subjectCm = place->second;
				}
			}
		}
		heard_ = frame.heard.size();
	}

	// The rail an item names, for a system that hangs something else on it.
	[[nodiscard]] const tracks::CameraSplineTrack* rail( std::string_view id ) const {
		const auto found = rails_.find( std::string( id ) );
		return found == rails_.end() ? nullptr : found->second.get();
	}

private:
	struct Ride {
		std::string id, subject;
		RideDrive drive;
		const tracks::CameraSplineTrack* rail = nullptr;
		std::unique_ptr<tracks::CameraTrackCart> cart;
		std::unique_ptr<tracks::CameraTrackAutomationEngine> engine;
		// The name behind each number the engine was given, to say what a cue it sends is.
		std::map<uint32_t, std::string> names;
		std::set<std::string> markers;
		struct Zone {
			std::string id;
			tracks::SpatialAutomationVolumeDesc desc;
			bool inside = false;
		};
		std::vector<Zone> zones;
		simd_float3 lastSubject{ 0.f, 0.f, 0.f };
		bool sawSubject = false;
	};

	// The lens the automation starts from this frame.
	static void based( Ride& ride, const ::engine::camera::CameraLens& lens ) {
		using tracks::CameraParamId;
		ride.engine->setBaseParam( CameraParamId::FocalLengthMm, lens.focalLengthMm );
		ride.engine->setBaseParam( CameraParamId::ApertureFStop, lens.apertureFStop );
		ride.engine->setBaseParam( CameraParamId::FocusDistanceM, lens.focusDistanceCm / 100.f );
	}

	// Gives a camera's engine everything on the stage that works this camera, or works every camera.
	void work( Ride& ride, Setting& setting, Recorder& record ) {
		using namespace tracks;
		Faults& faults = setting.faults;
		const auto mine = [&]( const Item& item ) {
			const std::string_view named = item.values.at( "camera" ).string();
			return named.empty() || named == ride.id;
		};
		const auto known = [&]( const std::string& name ) {
			const uint32_t number = numberOf( name );
			if ( number )
				ride.names[number] = name;
			return number;
		};
		const auto full = [&]( const Item& item ) {
			faults.push_back( { item.id, "", "the engine would not take it: it holds no more of these" } );
		};
		for ( const Item& item : setting.document.items ) {
			if ( !item.kind.starts_with( "camera." ) || item.kind == "camera.rail" || item.kind == "camera.camera" || !mine( item ) )
				continue;
			if ( item.kind == "camera.zone" ) {
				auto zone = made<SpatialAutomationVolumeDesc>( item, faults, {}, { "camera", "corridor" } );
				if ( !zone )
					continue;
				zone->volumeId = known( item.id );
				zone->corridorTrackOpaque = rail( item.values.at( "corridor" ).string() );
				if ( !ride.engine->addSpatialVolume( *zone ) ) {
					full( item );
					continue;
				}
				ride.zones.push_back( { item.id, *zone, false } );
				// Drawn once, for the first camera it works.
				if ( !record.shaped( item.id ) )
					outlined( record, item.id, v3( zone->centerCm ), zone->featherMarginCm, [&]( V3 at ) {
						return evaluateSpatialVolumeSignedDistanceCm(
							*zone, simd_float3{ float( at.x ), float( at.y ), float( at.z ) } );
					} );
			} else if ( item.kind == "camera.marker" ) {
				auto marker = made<SpatialTrackMarkerDesc>( item, faults, { "cueId" }, { "camera" } );
				if ( !marker )
					continue;
				marker->markerId = known( item.id );
				if ( const std::string_view cue = item.values.at( "cueId" ).string(); !cue.empty() )
					known( std::string( cue ) );
				if ( !ride.engine->addTrackMarker( *marker ) )
					full( item );
				else
					ride.markers.insert( item.id );
			} else if ( item.kind == "camera.binding" ) {
				auto binding = made<EffectAutomationBindingDesc>( item, faults, {}, { "camera" } );
				if ( !binding )
					continue;
				binding->bindingId = known( item.id );
				if ( !ride.engine->addEffectBinding( *binding ) )
					full( item );
			}
		}
		// Lanes after zones and before rules: a lane may go by a zone, and a rule may change a lane's weight.
		for ( const Item& item : setting.document.items ) {
			if ( item.kind != "camera.lane" || !mine( item ) )
				continue;
			auto lane = made<AutomationLaneDesc>( item, faults, { "boundSourceId" }, { "camera", "keys" } );
			const auto keys = listed<tracks::AutomationKeyframe>( item, "keys", faults );
			if ( !lane || !keys )
				continue;
			lane->laneId = known( item.id );
			const auto index = ride.engine->addLane( *lane );
			if ( !index ) {
				full( item );
				continue;
			}
			for ( const tracks::AutomationKeyframe& key : *keys )
				if ( !ride.engine->addKeyframe( index.value(), key ) )
					faults.push_back( { item.id, "keys", "the engine would not take a key: it must be a number, and a lane holds only so many" } );
		}
		for ( const Item& item : setting.document.items ) {
			if ( item.kind != "camera.rule" || !mine( item ) )
				continue;
			auto rule = made<AutomationTriggerRuleDesc>( item, faults, { "sourceId", "targetLaneOrCueId" }, { "camera" } );
			if ( !rule )
				continue;
			rule->ruleId = known( item.id );
			for ( const char* name : { "sourceId", "targetLaneOrCueId" } )
				if ( const std::string_view given = item.values.at( name ).string(); !given.empty() )
					known( std::string( given ) );
			if ( !ride.engine->addTriggerRule( *rule ) )
				full( item );
		}
	}

	tracks::CameraTrackSystemConfig config_{};
	tracks::CameraTrackAutomationConfig automated_{};
	size_t heard_ = 0;
	std::map<std::string, std::unique_ptr<tracks::CameraSplineTrack>> rails_;
	std::vector<Ride> rides_;
	double seconds_ = 10.;
};

} // namespace orra::stage
