#pragma once

// The show: the engine's UniversalAutomationDirector, which drives ninety-eight values across twelve parts of
// the engine from four kinds of cause. Where the camera or its subject is. What has just happened. What time
// it is. What is being measured. Each cause is one of the director's own structs, and each is a kind here.

#include "Engine/Core/Automation/UniversalAutomationDirector.hpp"
#include "Outline.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace orra::stage {

namespace automation = ::engine::core::automation;

// The clocks a show keeps beside the shot's own.
struct ShowClock {
	float beatsPerMinute = 120.f;
	uint32_t beatsPerBar = 4u;
	uint32_t subdivisionsPerBeat = 4u;
	double timeOfDayHours = 12.;
	float timeOfDayHoursPerSec = 0.f;
	float shotTimeScale = 1.f;
};

[[nodiscard]] inline ShowClock clockOf( const automation::UniversalAutomationDirectorConfig& config ) {
	ShowClock clock;
	clock.beatsPerMinute = config.temporal.defaultBpm;
	clock.beatsPerBar = config.temporal.defaultBeatsPerBar;
	clock.subdivisionsPerBeat = config.temporal.defaultSubdivisionsPerBeat;
	clock.timeOfDayHours = config.temporal.defaultWorldTimeOfDayHours;
	return clock;
}

// The number the engine knows an item by: its own hash of the item's id. A name a person gives an event
// becomes a number the same way, so a rule that waits for "doors" hears whatever raises "doors".
[[nodiscard]] inline uint32_t numberOf( std::string_view name ) noexcept {
	if ( name.empty() )
		return 0u;
	const uint32_t hash = automation::hashAutomationId32( name );
	return hash ? hash : 1u;
}

// An item's values as the engine's struct. Names of other items become their numbers, and what is kept
// beside the struct is set aside. An item with a value the struct will not take is not made at all: the
// person is told, and nothing is built from a guess at what they meant.
template <class T>
[[nodiscard]] std::optional<T> made( const Item& item, Faults& faults,
									 std::initializer_list<std::string_view> names = {},
									 std::initializer_list<std::string_view> beside = {}, T start = {},
									 uint32_t nothing = 0u ) {
	Json values = Json::object();
	for ( const auto& [key, value] : item.values.members() ) {
		if ( std::find( beside.begin(), beside.end(), key ) != beside.end() )
			continue;
		const bool named = std::find( names.begin(), names.end(), key ) != names.end();
		// A name left empty names nothing, which each engine writes in its own way.
		values.set( key, named && value.isString()
							 ? Json( value.string().empty() ? nothing : numberOf( value.string() ) )
							 : value );
	}
	describe::Problems problems;
	describe::write( start, values, problems );
	take( faults, item.id, problems );
	if ( !problems.empty() )
		return std::nullopt;
	return start;
}

// The members of a list kept beside an item's struct, each as the engine's struct for it.
template <class T>
[[nodiscard]] std::optional<std::vector<T>> listed( const Item& item, std::string_view name, Faults& faults,
													std::initializer_list<std::string_view> names = {},
													uint32_t nothing = 0u ) {
	std::vector<T> out;
	describe::Problems problems;
	uint32_t at = 0;
	for ( const Json& each : item.values.at( name ).items() ) {
		T one{};
		Json values = Json::object();
		for ( const auto& [key, value] : each.members() ) {
			const bool named = std::find( names.begin(), names.end(), key ) != names.end();
			values.set( key, named && value.isString()
								 ? Json( value.string().empty() ? nothing : numberOf( value.string() ) )
								 : value );
		}
		describe::write( one, each.isObject() ? values : each, problems,
						 std::string( name ) + "[" + std::to_string( at++ ) + "]" );
		out.push_back( one );
	}
	take( faults, item.id, problems );
	if ( !problems.empty() )
		return std::nullopt;
	return out;
}

// The edge of a zone on three flat cuts through a place inside it, and on the ground cut the edge of its
// feather as well, by the engine's own measure of how far a place is from the zone.
template <class Distance>
void outlined( Recorder& record, const std::string& id, V3 middle, double feather, const Distance& distance ) {
	if ( distance( middle ) > 0. )
		return; // it holds no point, so it has no edge to draw
	feather = std::max( feather, 0. );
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

class Show final : public System {
public:
	// The kinds the director takes, and the catalog of what it drives.
	static void describe( std::vector<Kind>& kinds, Json& catalog,
						  const automation::UniversalAutomationDirectorConfig& config ) {
		using namespace automation;
		const auto& limits = config.capacities;

		kinds.push_back( Kind::of<SpatialVolumeDesc>( "show", "zone" )
							 .own( "volumeId" )
							 .place( "centerCm" )
							 .place( "corridorPointsCm" )
							 .when( "centerCm", "shape", { "Sphere", "Box", "Capsule" } )
							 .when( "radiusCm", "shape", { "Sphere", "Capsule", "SplineCorridor" } )
							 .when( "halfExtentsOrEndCm", "shape", { "Box", "Capsule" } )
							 .when( "rotation", "shape", { "Box" } )
							 .when( "minAltitudeCm", "shape", { "AltitudeBand" } )
							 .when( "maxAltitudeCm", "shape", { "AltitudeBand" } )
							 .when( "corridorPointsCm", "shape", { "SplineCorridor" } )
							 .fresh( "targets", Json::object().set( "enabled", true ) )
							 .turn( "rotation" )
							 .reach( "radiusCm" )
							 .reach( "featherMarginCm", { .past = "radiusCm" } )
							 .size( "halfExtentsOrEndCm", { .about = "rotation", .other = "shape", .values = { "Box" } } )
							 .end( "halfExtentsOrEndCm", { .other = "shape", .values = { "Capsule" } } )
							 .level( "minAltitudeCm" )
							 .level( "maxAltitudeCm" )
							 .looks( "region", "first" )
							 .first( { "shape", "probeKind", "featherMarginCm", "targets" } )
							 .drives( "targets", "where" ) );
		kinds.push_back( Kind::of<LandmarkDesc>( "show", "landmark" )
							 .own( "landmarkId" )
							 .place( "posCm" )
							 .reach( "influenceRadiusCm" )
							 .looks( "spot", "fifth" )
							 .first( { "influenceRadiusCm" } ) );
		kinds.push_back( Kind::of<TrackMarkerDesc>( "show", "marker" )
							 .own( "markerId" )
							 .own( "eventOrCueId" )
							 .looks( "moment", "quiet" )
							 .first( { "domain", "triggerValue", "oneShot" } ) );
		kinds.push_back(
			Kind::of<TriggerRuleDesc>( "show", "rule" )
				.own( "ruleId" )
				.names( "sourceId", { "show.zone", "show.marker", "show.cue", "people.mark", "*" } )
				.names( "targetCueOrEventId", { "show.cue", "*" } )
				.unless( "sourceId", "eventKind", { "OnThresholdCross" } )
				.when( "thresholdChannel", "eventKind", { "OnThresholdCross" } )
				.when( "riseThreshold", "eventKind", { "OnThresholdCross" } )
				.when( "fallThreshold", "eventKind", { "OnThresholdCross" } )
				.when( "customSlot", "thresholdChannel", { "CustomSlot" } )
				.when( "targetParam", "actionType", { "ParamEnvelope" } )
				.when( "actionBlendMode", "actionType", { "ParamEnvelope" } )
				.when( "actionPriority", "actionType", { "ParamEnvelope" } )
				.when( "conflictPolicy", "actionType", { "ParamEnvelope" } )
				.when( "attackSec", "actionType", { "ParamEnvelope" } )
				.when( "holdSec", "actionType", { "ParamEnvelope" } )
				.when( "releaseSec", "actionType", { "ParamEnvelope" } )
				.when( "targetValue", "actionType", { "ParamEnvelope", "EmitNamedEvent" } )
				.when( "targetCueOrEventId", "actionType", { "FireMasterCue", "EmitNamedEvent" } )
				.when( "hitStopDurationMs", "actionType", { "TriggerHitStopMs" } )
				.looks( "rule", "quiet" )
				.first( { "eventKind", "sourceId", "thresholdChannel", "riseThreshold", "actionType", "targetParam",
						  "targetValue", "targetCueOrEventId", "hitStopDurationMs" } )
				.drives( "targetParam", "when" ) );
		kinds.push_back( Kind::of<TimelineLaneDesc>( "show", "lane" )
							 .own( "laneId" )
							 .names( "landmarkId", { "show.landmark" } )
							 .when( "landmarkId", "driver", { "LandmarkProximityM" } )
							 .unless( "lfoBeatSynced", "lfoKind", { "None" } )
							 .unless( "lfoFreqHzOrCyclesPerBeat", "lfoKind", { "None" } )
							 .unless( "lfoAmplitude", "lfoKind", { "None" } )
							 .unless( "lfoPhaseOffsetRad", "lfoKind", { "None" } )
							 .when( "lfoSeed", "lfoKind", { "OrganicNoise" } )
							 .list( "keys", describe::rules<AutomationKeyframe>(), limits.maxKeyframesPerLane )
							 .curve( "keys", "domain", "value", "driver", { "ShotTimelineSec" } )
							 .looks( "curve", "quiet" )
							 .first( { "targetParam", "driver", "keys", "lfoKind" } )
							 .drives( "targetParam", "time" ) );
		kinds.push_back(
			Kind::of<EffectRouteDesc>( "show", "route" )
				.own( "routeId" )
				.when( "customSlot", "sourceChannel", { "CustomSlot" } )
				.when( "conditioner.curveExponent", "conditioner.transferCurve", { "Power" } )
				.when( "conditioner.kneeThreshold", "conditioner.transferCurve", { "ThresholdKnee" } )
				.when( "conditioner.kneeWidth", "conditioner.transferCurve", { "ThresholdKnee" } )
				.when( "conditioner.attackTimeSec", "conditioner.enableEnvelope", { "true" } )
				.when( "conditioner.releaseTimeSec", "conditioner.enableEnvelope", { "true" } )
				.when( "conditioner.springOmegaRadPerSec", "conditioner.enableSpring", { "true" } )
				.when( "conditioner.kalmanProcessNoiseQ", "conditioner.enableKalman", { "true" } )
				.when( "conditioner.kalmanMeasureNoiseR", "conditioner.enableKalman", { "true" } )
				.when( "conditioner.schmittRise", "conditioner.enableSchmittGate", { "true" } )
				.when( "conditioner.schmittFall", "conditioner.enableSchmittGate", { "true" } )
				.looks( "mapping", "quiet" )
				.first( { "sourceChannel", "targetParam", "blendMode", "conditioner.inputMin", "conditioner.inputMax",
						  "conditioner.outputMin", "conditioner.outputMax" } )
				.drives( "targetParam", "from" ) );
		kinds.push_back( Kind::of<SidechainDuckerDesc>( "show", "ducker" )
							 .own( "duckerId" )
							 .when( "customSlot", "sidechainChannel", { "CustomSlot" } )
							 .looks( "mapping", "quiet" )
							 .first( { "sidechainChannel", "targetParam", "threshold", "maxDuckOrBoostAmount",
									   "invertToBoost" } )
							 .drives( "targetParam", "from" ) );
		{
			Kind goal = Kind::of<GoalSeekerDesc>( "show", "goal" ).own( "seekerId" ).first( { "kind" } ).drives( "", "keep" );
			goal.looks( "goal", "quiet" );
			// A seeker's settings are named for the seeker they belong to, in the struct's own comments. The
			// order here is the struct's.
			for ( const char* name : { "targetMiddleGrayReflectance", "referenceWhiteNits", "pidKp", "pidKi", "pidKd",
									   "maxExposureAdjustEv" } )
				goal.when( name, "kind", { "MiddleGrayExposurePid" } );
			for ( const char* name : { "targetContrastRatio", "maxRimBoost", "maxNegativeFill", "contrastGainRate" } )
				goal.when( name, "kind", { "SilhouetteContrastSeeker" } );
			for ( const char* name : { "speechWeight", "combatTelegraphWeight", "reactionLagSec", "minSwitchHoldSec",
									   "focusSlewOmega" } )
				goal.when( name, "kind", { "AttentionAutoFocusAutoKey" } );
			for ( const char* name : { "targetBudgetMs", "maxVrsStrength01", "maxClusterLodBias", "minDynamicResScale",
									   "governorAttackRate", "governorRecoveryRate" } )
				goal.when( name, "kind", { "FrameBudgetLodVrsGovernor" } );
			kinds.push_back( std::move( goal ) );
		}
		kinds.push_back( Kind::of<MasterCueDesc>( "show", "cue" )
							 .own( "cueId" )
							 .own( "targetOffset" )
							 .own( "targetCount" )
							 .names( "autoFollowNextCueId", { "show.cue" } )
							 .time( "scheduledShotTimeSec" )
							 .looks( "cue", "quiet" )
							 .list( "targets", describe::rules<MasterCueChannelTarget>(), limits.maxMasterCueTargets )
							 .first( { "scheduledShotTimeSec", "quantizeGrid", "targets", "isHardCut" } )
							 .drives( "targets", "cue" ) );
		{
			SafetyGovernorProfile usual{};
			usual.maxFlashesPerSec = config.safetyGovernor.maxFlashesPerSec;
			usual.flashLuminanceDeltaThreshold = config.safetyGovernor.flashLuminanceDeltaThreshold;
			usual.maxAudioPeakSplDb = config.safetyGovernor.maxAudioPeakSplDb;
			usual.reducedMotionEnabled = config.safetyGovernor.reducedMotionDefault ? 1u : 0u;
			usual.reducedMotionMaxDutchRollDeg = config.safetyGovernor.reducedMotionMaxDutchRollDeg;
			usual.reducedMotionMaxFovWarpDelta = config.safetyGovernor.reducedMotionMaxFovWarpDelta;
			usual.reducedMotionMaxTrauma01 = config.safetyGovernor.reducedMotionMaxTrauma01;
			usual.cvdMode = config.safetyGovernor.defaultCvdMode;
			usual.cvdStrength01 = config.safetyGovernor.defaultCvdStrength01;
			Kind safety = Kind::of<SafetyGovernorProfile>( "show", "safety" ).looks( "check", "quiet" ).only();
			safety.rules = describe::rules( usual );
			kinds.push_back( std::move( safety ) );
		}
		{
			Kind clock = Kind::of<ShowClock>( "show", "clock" ).looks( "clock", "quiet" ).only();
			clock.rules = describe::rules( clockOf( config ) );
			kinds.push_back( std::move( clock ) );
		}
		kinds.push_back( Kind::of<AbAutomationProfileSpec>( "show", "compare" ).looks( "check", "quiet" ).only() );

		// What can be driven: the director's parameters in the order of its own list, each with the limits and
		// the way of blending the engine gives it, under the part of the engine it belongs to.
		const describe::Choices& domains = describe::choices<AutomationDomain>();
		Json groups = Json::array();
		for ( const auto& [domain, domainName] : domains.names ) {
			Json params = Json::array();
			for ( const auto& [id, name] : describe::choices<AutomationParamId>().names ) {
				const AutomationParamTraits traits = automationParamTraits( AutomationParamId( id ) );
				if ( int64_t( traits.domain ) != domain )
					continue;
				Json each = Json::object()
								.set( "name", name )
								.set( "least", describe::detail::real( traits.minValue, 4 ) )
								.set( "most", describe::detail::real( traits.maxValue, 4 ) )
								.set( "usual", describe::detail::real( traits.defaultValue, 4 ) );
				if ( traits.blendInDiopters )
					each.set( "blend", "diopters" );
				else if ( traits.blendInLogStops )
					each.set( "blend", "stops" );
				params.push( std::move( each ) );
			}
			groups.push( Json::object().set( "name", domainName ).set( "params", std::move( params ) ) );
		}
		catalog.set( "show", Json::object().set( "enum", "AutomationParamId" ).set( "groups", std::move( groups ) ) );
	}

	// The engine's names for what a rehearsal can feed in: the plain numbers of the director's input.
	[[nodiscard]] static std::vector<std::pair<std::string, double>> inputs() {
		std::vector<std::pair<std::string, double>> out;
		const auto type = describe::typeOf<automation::EffectInputBus>();
		for ( const describe::Field& field : type->fields ) {
			if ( field.kind == describe::Kind::Real && !field.hidden )
				out.emplace_back( field.name,
								  describe::detail::realAt( type->usual.data() + field.offset, field.size ) );
		}
		return out;
	}

	void build( Setting& setting, Recorder& record ) override {
		using namespace automation;
		saysOfZones( record );
		saysOfMarkers( record );
		saysOfRules( record );
		saysOfCues( record );
		record.says( "armed", "armed", "command" );
		record.says( "cut", "cut", "command" );
		record.says( "held", "held back", "tell" );
		const UniversalAutomationDirectorConfig config =
			configured<UniversalAutomationDirectorConfig>( setting, "Core/Automation/UniversalAutomationDirector" );
		director_.initialize( config );
		director_.setBoundDomainMask( kAllAutomationDomainsMask );
		director_.setShotDurationSec( setting.document.seconds, false );
		director_.setPlaybackMode( TimelinePlaybackMode::Playing );
		ShowClock clock = clockOf( config );
		const auto& limits = config.capacities;
		const auto full = [&]( const Item& item, std::string_view what, uint32_t most ) {
			setting.faults.push_back( { item.id, "", "the engine holds " + std::to_string( most ) + " " +
														 std::string( what ) + " and this is one more" } );
		};

		for ( const Item& item : setting.document.items ) {
			if ( item.kind == "show.zone" ) {
				auto zone = made<SpatialVolumeDesc>( item, setting.faults );
				if ( !zone )
					continue;
				zone->volumeId = numberOf( item.id );
				if ( director_.addSpatialVolume( *zone ) == kInvalidAutomationHandle ) {
					full( item, "zones", limits.maxSpatialVolumes );
					continue;
				}
				outline( item.id, *zone, record );
				zones_.emplace_back( item.id, *zone );
			} else if ( item.kind == "show.landmark" ) {
				auto mark = made<LandmarkDesc>( item, setting.faults );
				if ( !mark )
					continue;
				mark->landmarkId = numberOf( item.id );
				if ( director_.addLandmark( *mark ) == kInvalidAutomationHandle ) {
					full( item, "landmarks", limits.maxLandmarks );
					continue;
				}
				// How far its influence reaches, as a ring on its own level.
				Shape ring{ "line", "quiet", {} };
				for ( int i = 0; i <= 48; ++i ) {
					const double turn = 2. * automation::kAutomationPi * i / 48.;
					ring.points.push_back( { mark->posCm.x + mark->influenceRadiusCm * std::cos( turn ),
											 mark->posCm.y + mark->influenceRadiusCm * std::sin( turn ), mark->posCm.z } );
				}
				record.shape( item.id, std::move( ring ) );
			} else if ( item.kind == "show.marker" ) {
				auto marker = made<TrackMarkerDesc>( item, setting.faults );
				if ( !marker )
					continue;
				marker->markerId = numberOf( item.id );
				if ( director_.addTrackMarker( *marker ) == kInvalidAutomationHandle )
					full( item, "markers", limits.maxTrackMarkers );
				else
					markers_.push_back( item.id );
			} else if ( item.kind == "show.rule" ) {
				auto rule = made<TriggerRuleDesc>( item, setting.faults, { "sourceId", "targetCueOrEventId" } );
				if ( !rule )
					continue;
				rule->ruleId = numberOf( item.id );
				if ( director_.addTriggerRule( *rule ) == kInvalidAutomationHandle )
					full( item, "rules", limits.maxTriggerRules );
				else
					rules_.push_back( item.id );
			} else if ( item.kind == "show.lane" ) {
				auto lane = made<TimelineLaneDesc>( item, setting.faults, { "landmarkId" }, { "keys" } );
				const auto keys = listed<AutomationKeyframe>( item, "keys", setting.faults );
				if ( !lane || !keys )
					continue;
				lane->laneId = numberOf( item.id );
				const uint32_t index = director_.addTimelineLane( *lane );
				if ( index == kInvalidAutomationHandle ) {
					full( item, "lanes", limits.maxTimelineLanes );
					continue;
				}
				for ( const AutomationKeyframe& key : *keys ) {
					if ( !director_.addLaneKeyframe( index, key ) ) {
						full( item, "keys in a lane", limits.maxKeyframesPerLane );
						break;
					}
				}
			} else if ( item.kind == "show.route" ) {
				auto route = made<EffectRouteDesc>( item, setting.faults );
				if ( !route )
					continue;
				route->routeId = numberOf( item.id );
				if ( director_.addEffectRoute( *route ) == kInvalidAutomationHandle )
					full( item, "routes", limits.maxEffectRoutes );
			} else if ( item.kind == "show.ducker" ) {
				auto ducker = made<SidechainDuckerDesc>( item, setting.faults );
				if ( !ducker )
					continue;
				ducker->duckerId = numberOf( item.id );
				if ( director_.addSidechainDucker( *ducker ) == kInvalidAutomationHandle )
					full( item, "duckers", limits.maxSidechainDuckers );
			} else if ( item.kind == "show.goal" ) {
				auto goal = made<GoalSeekerDesc>( item, setting.faults );
				if ( !goal )
					continue;
				goal->seekerId = numberOf( item.id );
				if ( director_.addGoalSeeker( *goal ) == kInvalidAutomationHandle )
					full( item, "goals", limits.maxGoalSeekers );
			} else if ( item.kind == "show.cue" ) {
				auto cue = made<MasterCueDesc>( item, setting.faults, { "autoFollowNextCueId" }, { "targets" } );
				const auto targets = listed<MasterCueChannelTarget>( item, "targets", setting.faults );
				if ( !cue || !targets )
					continue;
				cue->cueId = numberOf( item.id );
				if ( director_.addMasterCue( *cue, *targets ) == kInvalidAutomationHandle )
					full( item, "cues, or what they set", limits.maxMasterCues );
				else
					cues_.push_back( item.id );
			} else if ( item.kind == "show.safety" ) {
				if ( const auto safety =
						 made<SafetyGovernorProfile>( item, setting.faults, {}, {}, director_.safetyProfile() ) )
					director_.setSafetyProfile( *safety );
			} else if ( item.kind == "show.clock" ) {
				clock = made<ShowClock>( item, setting.faults, {}, {}, clock ).value_or( clock );
			} else if ( item.kind == "show.compare" ) {
				if ( const auto compare = made<AbAutomationProfileSpec>( item, setting.faults ) )
					director_.setAbProfileSpec( *compare );
			}
		}
		director_.configureMusicalClock( clock.beatsPerMinute, config.temporal.defaultSampleRateHz, clock.beatsPerBar,
										 clock.subdivisionsPerBeat );
		director_.setWorldTimeOfDayHours( clock.timeOfDayHours, clock.timeOfDayHoursPerSec );
		director_.setShotTimeScale( clock.shotTimeScale );
		before_ = std::make_unique<AutomationRollbackSnapshot>();
		now_ = std::make_unique<AutomationRollbackSnapshot>();
		director_.captureRollbackSnapshot( *before_ );
	}

	void step( Frame& frame, Recorder& record ) override {
		using namespace automation;
		DirectorFrameInput in{};
		in.dtSec = frame.dt;
		in.frameIndex = frame.index;
		in.trackArcLengthCm = frame.trackArcCm;
		in.normalizedTrackU = frame.trackU;
		in.cameraPosCm = { float( frame.cameraCm.x ), float( frame.cameraCm.y ), float( frame.cameraCm.z ) };
		in.subjectPosCm = { float( frame.subjectCm.x ), float( frame.subjectCm.y ), float( frame.subjectCm.z ) };
		const auto inputs = describe::typeOf<EffectInputBus>();
		for ( const auto& [name, value] : frame.signals ) {
			const describe::Field* field = inputs->find( name );
			if ( field && field->kind == describe::Kind::Real )
				describe::detail::setReal( reinterpret_cast<std::byte*>( &in.effects ) + field->offset, field->size,
										   value );
		}
		const describe::Choices& kinds = describe::choices<TriggerEventKind>();
		for ( ; heard_ < frame.heard.size(); ++heard_ ) {
			const Frame::Event& event = frame.heard[heard_];
			const int64_t* kind = kinds.value( event.kind );
			if ( !kind || event.from == "show" )
				continue;
			AutomationEventPacket packet{};
			packet.kind = TriggerEventKind( *kind );
			packet.eventId = numberOf( event.name );
			packet.payloadValue = float( event.amount );
			director_.pushEvent( packet );
		}
		const DirectorStepSummary summary = director_.step( in );

		const auto& resolved = director_.resolvedParams();
		for ( const auto& [id, name] : describe::choices<AutomationParamId>().names ) {
			record.value( "show", std::string( name ), resolved[size_t( id )] );
			frame.shown[std::string( name )] = resolved[size_t( id )];
		}
		for ( const auto& [id, zone] : zones_ )
			record.value( id, "weight", automation::detail::evaluateSpatialVolumeWeight( zone, in.cameraPosCm, in.subjectPosCm ) );

		// What happened is read from the director's own account of its state, the one it keeps for rollback,
		// and not worked out again here.
		director_.captureRollbackSnapshot( *now_ );
		const auto each = []( uint64_t bits, size_t count, const auto& visit ) {
			for ( size_t i = 0; i < count && i < 64; ++i )
				if ( bits & ( uint64_t( 1 ) << i ) )
					visit( i );
		};
		each( now_->volumePrevActiveBits & ~before_->volumePrevActiveBits, zones_.size(), [&]( size_t i ) {
			record.event( "enter", zones_[i].first );
			frame.heard.push_back( { "OnEnterVolume", zones_[i].first, 1., "show" } );
		} );
		each( ~now_->volumePrevActiveBits & before_->volumePrevActiveBits, zones_.size(), [&]( size_t i ) {
			record.event( "leave", zones_[i].first );
			frame.heard.push_back( { "OnExitVolume", zones_[i].first, 1., "show" } );
		} );
		each( now_->markerPrevCrossedBits & ~before_->markerPrevCrossedBits, markers_.size(), [&]( size_t i ) {
			record.event( "marker", markers_[i] );
			frame.heard.push_back( { "OnTrackMarker", markers_[i], 1., "show" } );
		} );
		for ( uint32_t i = 0; i < now_->activeTriggerActionCount && i < kMaxRollbackActiveActions; ++i ) {
			const ActiveTriggerActionState& action = now_->activeTriggerActions[i];
			const ActiveTriggerActionState* was =
				i < before_->activeTriggerActionCount ? &before_->activeTriggerActions[i] : nullptr;
			if ( !action.active || action.ruleIndex >= rules_.size() )
				continue;
			if ( !was || !was->active || was->ruleIndex != action.ruleIndex || action.elapsedSec < was->elapsedSec )
				record.event( "rule", rules_[action.ruleIndex] );
		}
		for ( uint32_t i = 0; i < now_->activeCueCount && i < kMaxRollbackActiveCues; ++i ) {
			const ActiveMasterCueState& cue = now_->activeCues[i];
			const ActiveMasterCueState* was = i < before_->activeCueCount ? &before_->activeCues[i] : nullptr;
			if ( cue.cueIndex >= cues_.size() )
				continue;
			const bool same = was && was->cueIndex == cue.cueIndex;
			if ( cue.armedWaitingForGrid && !( same && was->armedWaitingForGrid ) )
				record.event( "armed", cues_[cue.cueIndex] );
			if ( cue.active && !( same && was->active && cue.elapsedSinceFireSec >= was->elapsedSinceFireSec ) ) {
				record.event( "cue", cues_[cue.cueIndex] );
				frame.heard.push_back( { "OnMasterCue", cues_[cue.cueIndex], 1., "show" } );
			}
		}
		if ( summary.cutFlushFrame )
			record.event( "cut", "show" );
		const SafetyGovernorTelemetry& safety = director_.safetyTelemetry();
		const bool held[4] = { safety.strobeRateClamped != 0, safety.luminanceTransitionClamped != 0,
							   safety.reducedMotionClamped != 0, safety.audioSplClamped != 0 };
		static constexpr const char* limits[4] = { "strobe", "flash", "motion", "loudness" };
		for ( int i = 0; i < 4; ++i ) {
			if ( held[i] ) {
				if ( heldCount_[i] == 0u )
					firstHeldFrame_[i] = frame.index;
				++heldCount_[i];
			}
			if ( held[i] && !held_[i] )
				record.event( "held", "show", limits[i] );
			held_[i] = held[i];
		}
		std::swap( before_, now_ );
	}

	[[nodiscard]] const automation::SafetyGovernorProfile& safetyProfile() const noexcept {
		return director_.safetyProfile();
	}
	[[nodiscard]] uint32_t strobeClampFrames() const noexcept { return heldCount_[0]; }
	[[nodiscard]] uint32_t firstStrobeClampFrame() const noexcept { return firstHeldFrame_[0]; }
	[[nodiscard]] uint32_t flashClampFrames() const noexcept { return heldCount_[1]; }
	[[nodiscard]] uint32_t firstFlashClampFrame() const noexcept { return firstHeldFrame_[1]; }
	[[nodiscard]] uint32_t reducedMotionClampFrames() const noexcept { return heldCount_[2]; }
	[[nodiscard]] uint32_t firstReducedMotionClampFrame() const noexcept { return firstHeldFrame_[2]; }

private:
	// The edge of a zone on three flat cuts through its middle, and on the ground cut the edge of its feather
	// as well.
	static void outline( const std::string& id, const automation::SpatialVolumeDesc& zone, Recorder& record ) {
		using namespace automation;
		const auto distance = [&]( V3 at ) {
			return automation::detail::evaluateSpatialVolumeSdfCm( zone, Vec3f{ float( at.x ), float( at.y ), float( at.z ) } );
		};
		// A point inside it: whichever of the places the struct names is deepest in.
		std::vector<V3> candidates = {
			{ zone.centerCm.x, zone.centerCm.y, zone.centerCm.z },
			{ ( zone.centerCm.x + zone.halfExtentsOrEndCm.x ) / 2., ( zone.centerCm.y + zone.halfExtentsOrEndCm.y ) / 2.,
			  ( zone.centerCm.z + zone.halfExtentsOrEndCm.z ) / 2. },
			{ zone.centerCm.x, zone.centerCm.y, ( double( zone.minAltitudeCm ) + zone.maxAltitudeCm ) / 2. },
		};
		V3 mean{};
		const uint32_t points = std::min( zone.corridorPointCount, kMaxCorridorControlPoints );
		for ( uint32_t i = 0; i < points; ++i ) {
			mean.x += zone.corridorPointsCm[i].x / points;
			mean.y += zone.corridorPointsCm[i].y / points;
			mean.z += zone.corridorPointsCm[i].z / points;
			candidates.push_back( { zone.corridorPointsCm[i].x, zone.corridorPointsCm[i].y, zone.corridorPointsCm[i].z } );
		}
		if ( points )
			candidates.push_back( mean );
		V3 middle = candidates.front();
		for ( const V3 at : candidates )
			if ( distance( at ) < distance( middle ) )
				middle = at;
		if ( distance( middle ) > 0. )
			return; // it holds no point, so it has no edge to draw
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

	automation::UniversalAutomationDirector director_;
	std::vector<std::pair<std::string, automation::SpatialVolumeDesc>> zones_;
	std::vector<std::string> markers_, rules_, cues_;
	std::unique_ptr<automation::AutomationRollbackSnapshot> before_, now_;
	size_t heard_ = 0;
	bool held_[4] = {};
	uint32_t heldCount_[4] = {};
	uint32_t firstHeldFrame_[4] = {};
};

} // namespace orra::stage
