#pragma once

// Light: the engine's LightingTrackAndAutomationEngine. A rig is a lamp and the way it moves: fixed, along a
// rail, following the subject, sweeping, swinging. What drives a rig's light is the engine's own lanes,
// zones, rules, bindings and cues, each a kind here.

#include "Engine/Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.hpp"
#include "Limits.hpp"
#include "Show.hpp"
#include "Stage.hpp"
#include "Tracks.hpp"
#include "World.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace orra::stage {

namespace lights = ::engine::render::lighting::tracks;

class Lights final : public System {
public:
	explicit Lights( const Rails& rails ) : rails_( rails ) {}

	static void describe( std::vector<Kind>& kinds, Json& catalog, const lights::LightingTrackAndAutomationConfig& ) {
		using namespace lights;
		{
			Kind rig = Kind::of<LightingRigDesc>( "light", "light" );
			rig.own( "rigId" )
				.names( "masterKeyRigId", { "light.light" } )
				.names( "contrastLockMasterRigId", { "light.light" } )
				.place( "basePositionCm" )
				.place( "baseAimTargetCm" )
				.link( "rail", { "camera.rail" } )
				.link( "aimRail", { "camera.rail" } );
			// The engine's struct keeps the settings of every way a rig can move side by side, each set named
			// for its way. Only the set of the way chosen is shown.
			const auto only = [&]( std::initializer_list<std::string_view> starts, std::string_view other,
								   std::initializer_list<std::string_view> values ) {
				// A copy, since each condition is written into what is being gone through.
				const Json fields = rig.rules.at( "properties" );
				for ( const auto& [name, rule] : fields.members() ) {
					for ( const std::string_view start : starts )
						if ( name.starts_with( start ) )
							rig.when( name, other, values );
				}
			};
			only( { "crane" }, "rigKind", { "CondorCraneBoomRig" } );
			only( { "follow", "rembrandt" }, "rigKind", { "RembrandtKeyFollow", "RimBacklightFollow", "EyeCatchlightFollow" } );
			only( { "eyeCatchlight" }, "rigKind", { "EyeCatchlightFollow" } );
			only( { "sweep" }, "rigKind", { "SearchlightSweepRig", "PassingVehicleOrTrainSweep" } );
			only( { "searchlight" }, "rigKind", { "SearchlightSweepRig" } );
			only( { "carrier", "pendulum", "walkBob" }, "rigKind", { "HandheldLanternPendulum" } );
			only( { "gaffer", "scrim", "negativeFill", "bounce", "masterKey" }, "rigKind", { "GafferFlagOrBounceRig" } );
			only( { "rail", "aimRail", "trackWrap", "trolley", "useEased", "eased", "dualRail", "projectedSubject",
					"scrubDeterministic" },
				  "rigKind", { "TimeSpeedTrolley", "SubjectProjectedOverheadCart", "DualPathAimRail" } );
			only( { "aimRail", "dualRail" }, "rigKind", { "DualPathAimRail" } );
			only( { "tungsten" }, "emitterTech", { "TungstenIncandescent" } );
			only( { "baseAimTargetCm" }, "rigKind",
				  { "StaticFixture", "TimeSpeedTrolley", "CondorCraneBoomRig", "PassingVehicleOrTrainSweep" } );
			// The engine moves a rig on from where it was set, and opens and dims it as its lanes and cues say.
			rig.recorded( "basePositionCm", "positionCm" )
				.recorded( "baseAimTargetCm", "aimTargetCm" )
				.recorded( "baseSpotInnerConeDeg", "spotInnerConeDeg" )
				.recorded( "baseSpotOuterConeDeg", "spotOuterConeDeg" )
				.recorded( "baseSoftboxWidthCm", "softboxWidthCm" )
				.recorded( "baseSoftboxHeightCm", "softboxHeightCm" )
				.recorded( "baseDiskRadiusCm", "diskRadiusCm" );
			rig.aim( "baseAimTargetCm" )
				.cone( "baseSpotInnerConeDeg", "baseSpotOuterConeDeg", { .about = "baseAimTargetCm" } )
				.size( "baseSoftboxWidthCm", "baseSoftboxHeightCm",
					   { .across = "tangentDir",
						 .up = "bitangentDir",
						 .other = "shape",
						 .values = { "kAreaShapeRect", "kAreaShapePolygon" } } )
				.reach( "baseDiskRadiusCm",
						{ .about = "baseAimTargetCm", .other = "shape", .values = { "kAreaShapeDisk" } } )
				.reach( "influenceRadiusCm" )
				.reach( "searchlightLockOnRangeCm" )
				.cone( {}, "searchlightLockOnConeDeg", { .about = "baseAimTargetCm" } )
				.aim( "sweepCenterYawDeg", { .other = "rigKind", .values = { "SearchlightSweepRig" } } )
				.cone( {}, "sweepHalfAngleDeg",
					   { .about = "sweepCenterYawDeg", .other = "rigKind", .values = { "SearchlightSweepRig" } } );
			// A gobo's spread means something once there is a gobo.
			static const std::string noGobo = std::to_string( ::engine::render::lighting::kAreaInvalidTexSlice );
			rig.unless( "goboFovDeg", "goboSlice", { noGobo } )
				.cone( {}, "goboFovDeg", { .about = "baseAimTargetCm", .whole = true } );
			// A crane stands on its pivot only when it does not follow the subject about.
			rig.place( "cranePivotCm" )
				.when( "cranePivotCm", "craneAnchorToSubject", { "false" } )
				.aim( "craneYawDeg", { .from = "cranePivotCm" } )
				.level( "craneBaseElevationCm", { .from = "cranePivotCm" } )
				.level( "craneExtendedElevationCm", { .from = "cranePivotCm" } );
			rig.shines( "baseSpotOuterConeDeg", "resolvedLinearColorRgb", "intensityScalar" ).looks( "light", "fourth" );
			rig.first( { "rigKind", "emitterTech", "groupId", "baseLuminousFluxLm", "baseColorTemperatureK",
						 "baseIntensityScalar", "rail" } );
			static const AutomatedLightRigState low = asked( rig, -kFarTooMuch ), high = asked( rig, kFarTooMuch );
			limited( rig, low, high );
			kinds.push_back( std::move( rig ) );
		}
		kinds.push_back( Kind::of<LightingAutomationLane>( "light", "lane" )
							 .own( "laneId" )
							 .names( "targetRigId", { "light.light" } )
							 .list( "keys", describe::rules<lights::AutomationKeyframe>(), 4096 )
							 .curve( "keys", "domain", "value", "driver", { "ElapsedTimeSec" } )
							 .when( "loopPeriod", "loopDriver", { "true" } )
							 .when( "driverEffectChannel", "driver", { "EffectChannelSignal" } )
							 .looks( "curve", "quiet" )
							 .first( { "param", "targetRigId", "driver", "keys", "interp" } )
							 .drives( "param", "time" ) );
		kinds.push_back( Kind::of<LightingAutomationVolume>( "light", "zone" )
							 .own( "volumeId" )
							 .names( "targetRigId", { "light.light" } )
							 .place( "centerCm" )
							 .when( "centerCm", "shape", { "Sphere", "Box", "Capsule" } )
							 .when( "radiusCm", "shape", { "Sphere", "Capsule", "SplineCorridor" } )
							 .when( "halfExtentsOrEndCm", "shape", { "Box", "Capsule" } )
							 .when( "rotation", "shape", { "Box" } )
							 .when( "altitudeMinZCm", "shape", { "AltitudeBand" } )
							 .when( "altitudeMaxZCm", "shape", { "AltitudeBand" } )
							 .link( "corridor", { "camera.rail" } )
							 .when( "corridor", "shape", { "SplineCorridor" } )
							 .turn( "rotation" )
							 .reach( "radiusCm" )
							 .reach( "featherMarginCm", { .past = "radiusCm" } )
							 .size( "halfExtentsOrEndCm", { .about = "rotation", .other = "shape", .values = { "Box" } } )
							 .end( "halfExtentsOrEndCm", { .other = "shape", .values = { "Capsule" } } )
							 .level( "altitudeMinZCm" )
							 .level( "altitudeMaxZCm" )
							 .looks( "region", "first" )
							 .first( { "shape", "targetRigId", "featherMarginCm", "paramTargets" } )
							 .drives( "paramTargets", "where" ) );
		kinds.push_back(
			Kind::of<LightingTriggerRule>( "light", "rule" )
				.own( "triggerId" )
				.names( "targetZoneId", { "light.zone" } )
				.names( "sourceRigId", { "light.light" } )
				.names( "eventOrCueId", { "show.cue", "show.marker", "*" } )
				.names( "actionTargetRigId", { "light.light" } )
				.names( "actionCueId", { "light.cue", "*" } )
				.when( "targetZoneId", "kind", { "OnEnterZone", "OnExitZone" } )
				.when( "zoneWeightThreshold", "kind", { "OnEnterZone", "OnExitZone" } )
				.when( "zoneWeightHysteresis", "kind", { "OnEnterZone", "OnExitZone" } )
				.when( "sourceRigId", "kind", { "OnTrackMarker" } )
				.when( "markerArcOrU", "kind", { "OnTrackMarker" } )
				.when( "markerUseNormalizedU", "kind", { "OnTrackMarker" } )
				.when( "eventOrCueId", "kind", { "OnNamedEvent", "OnCameraCue", "OnCombatOrAudioEvent" } )
				.when( "thresholdChannel", "kind", { "OnThresholdCross" } )
				.when( "thresholdCustomSlot", "kind", { "OnThresholdCross" } )
				.when( "thresholdValue", "kind", { "OnThresholdCross" } )
				.when( "thresholdHysteresis", "kind", { "OnThresholdCross" } )
				.when( "triggerBelowThreshold", "kind", { "OnThresholdCross" } )
				.when( "actionCueId", "action", { "FireDmxCue", "EmitCueEvent" } )
				.when( "actionFadeDurationSec", "action", { "FireDmxCue", "TriggerBlackout", "ReleaseBlackout" } )
				.when( "actionGelId", "action", { "ShiftGelPreset" } )
				.when( "actionGelMix01", "action", { "ShiftGelPreset" } )
				.when( "actionModulator", "action", { "FirePulseModulator" } )
				.looks( "rule", "quiet" )
				.first( { "kind", "eventOrCueId", "targetZoneId", "action", "actionTargetRigId", "actionCueId" } )
				.drives( "", "when" ) );
		kinds.push_back( Kind::of<EffectAutomationBinding>( "light", "binding" )
							 .own( "bindingId" )
							 .names( "targetRigId", { "light.light" } )
							 .when( "customChannelSlot", "channel", { "CustomChannel" } )
							 .when( "curveExponent", "curve", { "Power" } )
							 .when( "thresholdKnee01", "curve", { "ThresholdKnee" } )
							 .looks( "mapping", "quiet" )
							 .first( { "channel", "targetParam", "targetRigId", "outputAtZero", "outputAtOne" } )
							 .drives( "targetParam", "from" ) );
		kinds.push_back( Kind::of<DmxCueDescriptor>( "light", "cue" )
							 .own( "cueId" )
							 .own( "targetOffset" )
							 .own( "targetCount" )
							 .names( "autoFollowNextCueId", { "light.cue" } )
							 .list( "targets",
									Kind::of<DmxRigCueTarget>( "light", "target" ).names( "rigId", { "light.light" } ).rules,
									512 )
							 .looks( "cue", "quiet" )
							 .first( { "targets", "upFadeSec", "downFadeSec", "dimmerCurve" } )
							 .drives( "", "cue" ) );

		// What a light can be driven in: the engine's list of a rig's parameters. It gives them no limits.
		Json params = Json::array();
		for ( const auto& [id, name] : describe::choices<LightingParamId>().names )
			params.push( Json::object().set( "name", name ) );
		catalog.set( "light", Json::object()
								  .set( "enum", "LightingParamId" )
								  .set( "target", "targetRigId" )
								  .set( "groups", Json::array().push( Json::object().set( "name", "Light" ).set(
													  "params", std::move( params ) ) ) ) );
	}

	void build( Setting& setting, Recorder& record ) override {
		using namespace lights;
		saysOfRules( record );
		saysOfCues( record );
		record.says( "lock", "locked on", "reach" );
		engine_.configure( configured<LightingTrackAndAutomationConfig>(
			setting, "Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation" ) );
		static constexpr uint32_t none = kInvalidLightRigId;
		const auto full = [&]( const Item& item ) {
			setting.faults.push_back( { item.id, "", "the engine would not take it: it holds no more of these" } );
		};
		for ( const Item& item : setting.document.items ) {
			if ( item.kind == "light.light" ) {
				auto rig = made<LightingRigDesc>( item, setting.faults, { "masterKeyRigId", "contrastLockMasterRigId" },
												  { "rail", "aimRail" }, {}, none );
				if ( !rig )
					continue;
				rig->rigId = numberOf( item.id );
				rig->primarySpline = rails_.rail( item.values.at( "rail" ).string() );
				rig->aimSpline = rails_.rail( item.values.at( "aimRail" ).string() );
				const bool rides = rig->rigKind == LightingRigKind::TimeSpeedTrolley ||
								   rig->rigKind == LightingRigKind::SubjectProjectedOverheadCart ||
								   rig->rigKind == LightingRigKind::DualPathAimRail;
				if ( rides && !rig->primarySpline ) {
					setting.faults.push_back( { item.id, "rail", "rides no rail yet" } );
					continue;
				}
				if ( engine_.addRig( *rig ) == kInvalidLightRigId )
					full( item );
				else
					rigs_.push_back( item.id );
			}
		}
		for ( const Item& item : setting.document.items ) {
			if ( item.kind == "light.lane" ) {
				auto lane = made<LightingAutomationLane>( item, setting.faults, { "targetRigId" }, { "keys" }, {}, none );
				const auto keys = listed<lights::AutomationKeyframe>( item, "keys", setting.faults );
				if ( !lane || !keys )
					continue;
				lane->laneId = numberOf( item.id );
				for ( const lights::AutomationKeyframe& key : *keys )
					lane->addKeyframe( key.domain, key.value, key.inTangent, key.outTangent );
				if ( !engine_.addAutomationLane( *lane ) )
					full( item );
			} else if ( item.kind == "light.zone" ) {
				auto zone = made<LightingAutomationVolume>( item, setting.faults, { "targetRigId" }, { "corridor" }, {}, none );
				if ( !zone )
					continue;
				zone->volumeId = numberOf( item.id );
				zone->corridorSpline = rails_.rail( item.values.at( "corridor" ).string() );
				if ( !engine_.addSpatialVolume( *zone ) ) {
					full( item );
					continue;
				}
				zones_.emplace_back( item.id, zone->volumeId );
				zoneShapes_.emplace_back( item.id, *zone );
			} else if ( item.kind == "light.rule" ) {
				auto rule = made<LightingTriggerRule>(
					item, setting.faults,
					{ "targetZoneId", "sourceRigId", "eventOrCueId", "actionTargetRigId", "actionCueId" }, {}, {}, none );
				if ( !rule )
					continue;
				// Only the two that name a rig are none when empty. The others are plain numbers.
				for ( const char* name : { "targetZoneId", "eventOrCueId", "actionCueId" } ) {
					if ( item.values.at( name ).string().empty() )
						describe::write( *rule, Json::object().set( name, 0 ), ignored_ );
				}
				rule->triggerId = numberOf( item.id );
				if ( !engine_.addTriggerRule( *rule ) )
					full( item );
				else
					rules_.emplace_back( item.id, rule->triggerId );
			} else if ( item.kind == "light.binding" ) {
				auto binding = made<EffectAutomationBinding>( item, setting.faults, { "targetRigId" }, {}, {}, none );
				if ( !binding )
					continue;
				binding->bindingId = numberOf( item.id );
				if ( !engine_.addEffectBinding( *binding ) )
					full( item );
			} else if ( item.kind == "light.cue" ) {
				const auto cue = made<DmxCueDescriptor>( item, setting.faults, { "autoFollowNextCueId" }, { "targets" } );
				const auto targets = listed<DmxRigCueTarget>( item, "targets", setting.faults, { "rigId" }, none );
				if ( !cue || !targets )
					continue;
				if ( !engine_.addDmxCue( numberOf( item.id ), *targets, cue->upFadeSec, cue->downFadeSec, cue->delaySec,
										 cue->autoFollowSec, cue->autoFollowNextCueId, cue->dimmerCurve ) )
					full( item );
				else
					cues_.push_back( item.id );
			}
		}
		engine_.play();
		fired_.assign( rules_.size(), 0u );
	}

	void step( Frame& frame, Recorder& record ) override {
		using namespace lights;
		if ( rigs_.empty() ) {
			heard_ = frame.heard.size();
			return;
		}
		const auto f3 = []( V3 v ) { return simd_float3{ float( v.x ), float( v.y ), float( v.z ) }; };
		LightingSceneFrameInput in{};
		in.dtSec = frame.dt;
		in.frameIndex = frame.index;
		in.subjectPosCm = f3( frame.subjectCm );
		if ( frame.dt > 0.f )
			in.subjectVelCmPerSec = ( f3( frame.subjectCm ) - f3( lastSubject_ ) ) / frame.dt;
		lastSubject_ = frame.subjectCm;
		in.cameraPosCm = f3( frame.cameraCm );
		in.cameraForwardDir = f3( frame.cameraForward );
		// Level with the ground and square to where the camera looks. The engine's left is +y.
		const simd_float3 up{ 0.f, 0.f, 1.f };
		simd_float3 right = simd_cross( in.cameraForwardDir, up );
		right = simd_length( right ) > 1.e-4f ? simd_normalize( right ) : simd_float3{ 0.f, -1.f, 0.f };
		in.cameraRightDir = right;
		in.cameraUpDir = simd_cross( right, in.cameraForwardDir );
		// What the rehearsal feeds in, wherever the light engine has an input of the same name.
		const auto inputs = describe::typeOf<LightingEffectInputState>();
		for ( const auto& [name, value] : frame.signals ) {
			const describe::Field* field = inputs->find( name );
			if ( field && field->kind == describe::Kind::Real )
				describe::detail::setReal( reinterpret_cast<std::byte*>( &in.effects ) + field->offset, field->size,
										   value );
		}
		// The show's three dimmers are the desk's three groups. Nothing in the engine joins the two, so the
		// stage does: a dimmer above full leaves its group full.
		for ( const auto& [name, group] : { std::pair<const char*, LightGroupId>{ "LightingKeyDimmer01", LightGroupId::Key },
											{ "LightingFillDimmer01", LightGroupId::Fill },
											{ "LightingRimDimmer01", LightGroupId::Rim } } ) {
			if ( const auto found = frame.shown.find( name ); found != frame.shown.end() )
				engine_.setGroupSubmaster( group, float( std::clamp( found->second, 0., 1. ) ) );
		}
		for ( ; heard_ < frame.heard.size(); ++heard_ ) {
			const Frame::Event& event = frame.heard[heard_];
			if ( event.from == "light" )
				continue;
			const uint32_t id = numberOf( event.name );
			if ( event.kind == "OnMasterCue" || event.kind == "OnTrackMarker" ) {
				LightingCueEvent cue{};
				cue.cueId = id;
				cue.payloadValue = float( event.amount );
				engine_.pushCameraCueEvent( cue );
				engine_.pushNamedEvent( id, float( event.amount ) );
			} else if ( event.kind == "OnCombatClashOrPartBreak" || event.kind == "OnBlastOrIgnition" ) {
				engine_.pushCombatOrAudioEvent( id, float( event.amount ) );
			} else {
				engine_.pushNamedEvent( id, float( event.amount ) );
			}
		}
		engine_.evaluateFrame( in );

		const auto states = engine_.evaluatedRigStates();
		for ( size_t i = 0; i < states.size() && i < rigs_.size(); ++i ) {
			const AutomatedLightRigState& state = states[i];
			recordAll( record, rigs_[i], state );
			frame.places[rigs_[i]] = v3( state.positionCm );
			if ( state.searchlightLockedOn && !locked_[rigs_[i]] )
				record.event( "lock", rigs_[i] );
			locked_[rigs_[i]] = state.searchlightLockedOn;
		}
		for ( const auto& [id, number] : zones_ )
			record.value( id, "weight", engine_.volumeWeight( number ) );
		for ( size_t i = 0; i < rules_.size(); ++i ) {
			const uint32_t count = engine_.triggerFireCount( rules_[i].second );
			if ( count > fired_[i] )
				record.event( "rule", rules_[i].first );
			fired_[i] = count;
		}
		for ( const LightingCueEvent& cue : engine_.emittedCueEvents() ) {
			// A cue is known by its number. The item of that number is named, when there is one.
			std::string name = std::to_string( cue.cueId );
			for ( const std::string& id : cues_ )
				if ( numberOf( id ) == cue.cueId )
					name = id;
			record.event( "cue", name );
			frame.heard.push_back( { "OnNamedEvent", name, cue.payloadValue, "light" } );
		}
		// What shines is on the field bus for whoever asks what light there is, as the engine tells it.
		if ( frame.world ) {
			std::array<bus::SpectralIlluminantSample, bus::kFieldBusMaxActiveIlluminants> told{};
			const size_t count = engine_.exportSpectralIlluminants( told );
			(void)frame.world->light( std::span( told ).first( count ) );
		}
	}

	// The edges of the light zones, drawn the way the show's are.
	void outline( Recorder& record ) const {
		for ( const auto& [id, zone] : zoneShapes_ ) {
			const auto distance = [&]( V3 at ) {
				return zone.signedDistanceCm( simd_float3{ float( at.x ), float( at.y ), float( at.z ) } );
			};
			const V3 middle = v3( zone.centerCm );
			if ( distance( middle ) > 0. )
				continue;
			const double feather = std::max( double( zone.featherMarginCm ), 0. );
			const double half = reach( middle, 200., feather + 1., 40000., distance ) * 1.05;
			Shape edge{ "segments", "first", {} }, soft{ "segments", "quiet", {} };
			contour( edge.points, middle, { 1., 0., 0. }, { 0., 1., 0. }, half, 0., distance );
			contour( edge.points, middle, { 1., 0., 0. }, { 0., 0., 1. }, half, 0., distance );
			contour( edge.points, middle, { 0., 1., 0. }, { 0., 0., 1. }, half, 0., distance );
			if ( feather > 1. )
				contour( soft.points, middle, { 1., 0., 0. }, { 0., 1., 0. }, half, feather, distance );
			if ( !edge.points.empty() )
				record.shape( id, std::move( edge ) );
			if ( !soft.points.empty() )
				record.shape( id, std::move( soft ) );
		}
	}

private:
	// What the light engine makes of a rig when each number of it that a performance records again is asked to be
	// the same.
	[[nodiscard]] static lights::AutomatedLightRigState asked( const Kind& rig, float number ) {
		Json values = Json::object();
		for ( const auto& [name, rule] : rig.rules.at( "properties" ).members() )
			if ( rule.has( "x-recorded" ) && rule.at( "type" ).string() == "number" )
				values.set( name, number );
		lights::LightingRigDesc desc{};
		describe::Problems ignored;
		describe::write( desc, values, ignored );
		lights::LightingTrackAndAutomationEngine engine;
		(void)engine.addRig( desc );
		engine.evaluateFrame( lights::LightingSceneFrameInput{} );
		return engine.evaluatedRigStates().front();
	}

	const Rails& rails_;
	lights::LightingTrackAndAutomationEngine engine_;
	std::vector<std::string> rigs_, cues_;
	std::vector<std::pair<std::string, uint32_t>> zones_, rules_;
	std::vector<std::pair<std::string, lights::LightingAutomationVolume>> zoneShapes_;
	std::vector<uint32_t> fired_;
	std::map<std::string, bool> locked_;
	describe::Problems ignored_;
	V3 lastSubject_{};
	size_t heard_ = 0;
};

} // namespace orra::stage
