// AI, the senses at a distance: what is seen and heard, what is made of it and how alert it leaves somebody.

#include "Studio/Bench/Bind.hpp"
#include "Engine/AI/Perception.hpp"
#include "Engine/AI/Senses/HearingSense.hpp"
#include "Engine/AI/Senses/SensoryCommon.hpp"
#include "Engine/AI/Senses/SensoryCortex.hpp"
#include "Engine/AI/Senses/SightSense.hpp"
#include "Engine/AI/Senses/SmellSense.hpp"
#include "Engine/AI/Senses/TouchSense.hpp"

#include <cmath>
#include <memory>

using namespace engine::ai;
using namespace engine::ai::senses;
using engine::core::V3;

namespace {

[[nodiscard]] V3 v3( simd_float3 v ) {
	return { v.x, v.y, v.z };
}
[[nodiscard]] simd_float3 at( V3 v ) {
	return { v.x, v.y, v.z };
}

// SensoryEnvironment without its clock, which is the performance's own.
struct Air {
	float ambientLightLux = 1000.f, fogDensity01 = 0.f, rainIntensity01 = 0.f, humidity01 = .5f;
	float ambientTempC = 14.f, ambientNoiseFloorDb = 22.f;
	simd_float3 windVelocityMps{};
};

[[nodiscard]] SensoryEnvironment environment( const Air& air, double seconds ) {
	return { air.ambientLightLux, air.fogDensity01, air.rainIntensity01, air.humidity01,
			 air.ambientTempC,	  air.ambientNoiseFloorDb, v3( air.windVelocityMps ), float( seconds ) };
}

// --- Perception --------------------------------------------------------------------------------------

// The guard's eyes and ears: the handful of PerceptionProfile that decides who is noticed.
struct Watch {
	float fovealRangeM = 28.f, fovealHalfAngleRad = .45f, peripheralRangeM = 16.f, peripheralHalfAngleRad = 1.15f;
	float hearingRangeM = 30.f, alertnessDecayPerSec = .14f;
};

struct Intruder {
	simd_float3 posM{ 6.f, 20.f, 1.6f }, velMps{};
	float visibilityScale = 1.f;
	bool crouched = false, behindCover = false;
	// Something knocked over where they are, when it rises from nothing.
	float noiseDb = 0.f;
};

struct Lookout {
	PerceptionSystem system;
	uint32_t guard = 0, intruder = 0;
	float noiseBefore = 0.f;

	explicit Lookout( const PerceptionConfig& config ) : system( config ) {}
};

struct Awareness {
	AlertState alertState{};
	float awareness01 = 0.f;
	bool seesTarget = false, heardThisTick = false;
	float confidence01 = 0.f, beliefAgeSec = 0.f;
	StimulusChannel lastChannel{};
	simd_float3 believedPosM{};
	uint32_t beliefs = 0, losChecks = 0;
};

[[nodiscard]] Awareness awarenessOf( const PerceptionSystem& system, uint32_t guard ) {
	const PerceptionAgentState& agent = system.agent( guard );
	Awareness out;
	out.alertState = agent.alertState;
	out.awareness01 = agent.awareness01;
	out.heardThisTick = agent.heardThisTick();
	out.beliefs = system.activeAgentBeliefCount( guard );
	out.losChecks = system.lastTickLosChecks();
	if ( const TargetBelief* belief = system.primaryAgentBelief( guard ) ) {
		out.seesTarget = belief->isCurrentlyVisible();
		out.confidence01 = belief->confidence01();
		out.beliefAgeSec = belief->ageSec;
		out.lastChannel = belief->lastChannel;
		out.believedPosM = at( belief->lastKnownPosM() );
	}
	return out;
}

// --- An observation handed on to perception ------------------------------------------------------------

struct Cue {
	SenseModality modality = SenseModality::Hearing;
	SensoryTag tag = SensoryTag::Footstep;
	float intensity = 0.f;
	simd_float3 estimatedPosM{ 8.f, 3.f, 0.f };
};

struct Relay {
	engine::ecs::Registry registry;
	PerceptionSystem system;
	engine::ecs::Entity guard{}, source{};
	uint32_t slot = 0;

	explicit Relay( const PerceptionConfig& config ) : system( config ) {}
};

// --- Sight -------------------------------------------------------------------------------------------

enum class Eyes { HumanGuard, PreyBird310Deg, ForagingRodent, ThermalPredator };

[[nodiscard]] SightProfile profileOf( Eyes eyes ) {
	return eyes == Eyes::PreyBird310Deg	   ? SightProfile::preyBird310Deg()
		   : eyes == Eyes::ForagingRodent  ? SightProfile::foragingRodent()
		   : eyes == Eyes::ThermalPredator ? SightProfile::thermalPredator()
										   : SightProfile::humanGuard();
}

struct Seer {
	Eyes profile = Eyes::HumanGuard;
	// 0 is somebody who has just come in out of daylight, 1 somebody used to the dark.
	float startAdaptation01 = 0.f;
};

struct Seen {
	simd_float3 posM{ 12.f, 0.f, 1.6f }, velMps{};
	float baseContrast01 = .85f, camouflageFactor01 = 1.f, backlitSilhouette01 = 0.f, surfaceTempC = 34.f;
	bool behindWall = false;
	// A flash four metres ahead, when it rises from nothing.
	float flashLux = 0.f;
};

struct Looking {
	engine::ecs::Registry registry;
	SightSenseSystem sight;
	engine::ecs::Entity guard{}, target{};
	float flashBefore = 0.f;

	explicit Looking( const SightSenseConfig& config ) : sight( config ) {}
};

struct Sighting {
	bool sawThisTick = false;
	SightConeZone primaryCone{};
	float adaptationLevel01 = 0.f, glareBlindness01 = 0.f;
	float primaryIntensity = 0.f, primaryConfidence = 0.f, primaryUncertaintyM = 0.f;
	bool glareOverloaded = false, motionPop = false, backlitSilhouette = false, fovealLock = false;
	uint32_t activeSpectralBand = 0, losChecks = 0;
};

// --- Hearing -----------------------------------------------------------------------------------------

enum class Ears { HumanGuard, ForagingRodent, HoundPredator, BlindSubterranean, AcousticTripwire };
enum class Sound { Footstep, Rustle, UltrasonicCue, Thunderclap };

[[nodiscard]] HearingProfile profileOf( Ears ears ) {
	return ears == Ears::ForagingRodent		 ? HearingProfile::foragingRodent()
		   : ears == Ears::HoundPredator	 ? HearingProfile::houndPredator()
		   : ears == Ears::BlindSubterranean ? HearingProfile::blindSubterranean()
		   : ears == Ears::AcousticTripwire	 ? HearingProfile::acousticTripwire()
											 : HearingProfile::humanGuard();
}

struct Noise {
	Ears listener = Ears::HumanGuard;
	Sound sound = Sound::Footstep;
	float splAt1mDb = 58.f, distanceM = 12.f, bearingDeg = 0.f, occlusionDb = 0.f, reverbRatio01 = 0.f;
	// A thunderclap overhead at the same moment, as a masker.
	bool thunderOverhead = false;
	float thunderDb = 122.f;
};

struct Hearing {
	bool heardThisTick = false, overloaded = false;
	SensoryTag semanticTag{};
	HearingBand dominantBand{};
	float receivedSnrDb = 0.f, intensity = 0.f, confidence = 0.f;
	float uncertaintyConeRad = 0.f, uncertaintyRadiusM = 0.f, tempThresholdShiftDb = 0.f;
	simd_float3 estimatedPosM{};
};

// --- Cortex ------------------------------------------------------------------------------------------

// What reaches the one who stands at the origin and looks along x.
struct Happenings {
	// A rustle thirty degrees to the left at eleven and a half metres, while it lasts.
	float rustleDb = 0.f;
	// Smoke let go a metre off, and a hearth three and a half metres off.
	float smokeConcentration = 0.f, firePowerW = 0.f;
	// A flash and a clap three metres ahead, each when it rises from nothing.
	float flashLux = 0.f, thunderDb = 0.f;
};

struct Mind {
	engine::ecs::Registry registry;
	SightSenseSystem sight;
	HearingSenseSystem hearing;
	OlfactoryPlumeField smell;
	SomatosensorySystem touch;
	SensoryCortexSystem cortex;
	engine::ecs::Entity guard{}, prowler{}, hearth{};
	float flashBefore = 0.f, thunderBefore = 0.f;

	explicit Mind( const SensoryCortexConfig& config ) : cortex( config ) {}
};

struct Fused {
	SensoryTag emergentTag{};
	float emergentConfidence01 = 0.f;
	bool overloaded = false;
	float overloadLevel01 = 0.f, attentionSalience01 = 0.f, sightFocusBiasWeight01 = 0.f;
	uint32_t beliefCount = 0;
	// The belief it is surest of, and how far off the nose alone would put the smoke.
	SensoryTag primaryTag{};
	float primaryConfidence01 = 0.f, primaryUncertaintyRadiusM = 0.f, smellUncertaintyRadiusM = 0.f;
	uint32_t primaryModalities = 0;
	simd_float3 primaryPosM{};
};

const orra::bench::Bound senses{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/AI/Perception.hpp", "Alertness, target belief and search after losing sight" )
		.config<PerceptionConfig>()
		.input<Watch>()
		.input<Intruder>()
		.input<PerceptionEnvironment>()
		.limit( "posM", -60., 60. )
		.limit( "visibilityScale", 0., 1. )
		.limit( "noiseDb", 0., 120. )
		.limit( "ambientLight01", 0., 1. )
		.limit( "rainIntensity01", 0., 1. )
		.limit( "fogDensity01", 0., 1. )
		.limit( "windIntensity01", 0., 1. )
		.make( []( const PerceptionConfig& config, const Watch& in ) {
			auto made = std::make_unique<Lookout>( config );
			PerceptionProfile eyes;
			eyes.fovealRangeM = in.fovealRangeM;
			eyes.fovealHalfAngleRad = in.fovealHalfAngleRad;
			eyes.peripheralRangeM = in.peripheralRangeM;
			eyes.peripheralHalfAngleRad = in.peripheralHalfAngleRad;
			eyes.hearingRangeM = in.hearingRangeM;
			eyes.alertnessDecayPerSec = in.alertnessDecayPerSec;
			made->guard = made->system.addAgent( 1, { 0.f, 0.f, 1.6f }, { 1.f, 0.f, 0.f }, eyes );
			made->intruder = made->system.addTarget( { 777, { 6.f, 20.f, 1.6f }, {}, 1.f, 0, false, true } );
			return made;
		} )
		.step( []( Lookout& one, const Intruder& in, const PerceptionEnvironment& air, float dt ) {
			one.system.setTargetState( one.intruder, v3( in.posM ), v3( in.velMps ), in.crouched, in.visibilityScale );
			if ( in.noiseDb > 0.f && one.noiseBefore <= 0.f )
				(void)one.system.submitAcousticStimulus( { 777, v3( in.posM ), in.noiseDb, 35.f, 0.f, SoundCategory::GlassBreak, 0 } );
			one.noiseBefore = in.noiseDb;
			auto clear = [&]( V3, V3, uint32_t, uint32_t ) noexcept { return !in.behindCover; };
			one.system.tick( dt, air, LosCallback::bind( clear ), nullptr, 0, engine::events::kGlobalDomain, 1 );
		} )
		.answer( []( const Lookout& one ) { return awarenessOf( one.system, one.guard ); } )
		// Somebody crosses from the side through the edge of sight into the middle of it, slips behind cover at twelve
		// seconds and knocks something over at thirty.
		.over( "posM.x", { { 4., 6. }, { 10., 14. } } )
		.over( "posM.y", { { 4., 20. }, { 10., 0. } } )
		.over( "velMps.x", { { 4., 0. }, { 4., 1.33 }, { 10., 1.33 }, { 10., 0. } } )
		.over( "velMps.y", { { 4., 0. }, { 4., -3.33 }, { 10., -3.33 }, { 10., 0. } } )
		.over( "behindCover", { { 0., 0. }, { 12., 1. } } )
		.over( "noiseDb", { { 30., 0. }, { 30., 72. }, { 30.5, 72. }, { 30.5, 0. } } )
		.during( 40., 20. );

	bind.at( "OrraMetal/Engine/AI/Senses/SensoryCommon.hpp", "Sense observations forwarded into perception alertness" )
		.also( "OrraMetal/Engine/AI/Perception.hpp" )
		.input<Cue>()
		.limit( "intensity", 0., 1. )
		.limit( "estimatedPosM", -40., 40. )
		.make( []() {
			auto made = std::make_unique<Relay>( PerceptionConfig{} );
			made->guard = made->registry.create();
			made->source = made->registry.create();
			made->slot = made->system.addAgentForEntity( made->guard, { 0.f, 0.f, 1.6f }, { 1.f, 0.f, 0.f }, {} );
			return made;
		} )
		.step( []( Relay& one, const Cue& in, const orra::bench::Moment& now, float dt ) {
			if ( in.intensity > 0.f ) {
				SensoryObservation heard;
				heard.observerEntity = one.guard;
				heard.sourceEntity = one.source;
				heard.setEstimatedPos( v3( in.estimatedPosM ) );
				heard.intensity = in.intensity;
				heard.confidence = in.intensity;
				heard.timestampSec = float( now.seconds );
				heard.chemicalOrSemanticTag = toTagU16( in.tag );
				heard.modality = in.modality;
				heard.flags = SensoryObservation::kFlagValid;
				forwardObservationToPerception( heard, one.system, 2 );
			}
			one.system.tick( dt, {}, {}, nullptr, 0, engine::events::kGlobalDomain, 1 );
		} )
		.answer( []( const Relay& one ) { return awarenessOf( one.system, one.slot ); } )
		// Footsteps that grow louder, a silence, and a hand on the shoulder.
		.over( "intensity", { { 2., 0. }, { 2., .1 }, { 8., .9 }, { 8., 0. }, { 16., 0. }, { 16., .8 }, { 16.5, .8 }, { 16.5, 0. } } )
		.over( "modality", { { 0., double( SenseModality::Hearing ) }, { 15., double( SenseModality::TouchCutaneous ) } } )
		.over( "tag", { { 0., 16. }, { 15., 26. } } )
		.during( 30., 20. );

	bind.at( "OrraMetal/Engine/AI/Senses/SightSense.hpp", "Sight by cone, dark adaptation, glare and motion" )
		.config<SightSenseConfig>()
		.input<Seer>()
		.input<Seen>()
		.input( Air{ .45f } )
		.limit( "startAdaptation01", 0., 1. )
		.limit( "posM", -40., 40. )
		.limit( "baseContrast01", 0., 1. )
		.limit( "camouflageFactor01", 0., 1. )
		.limit( "backlitSilhouette01", 0., 1. )
		.limit( "flashLux", 0., 200000. )
		.limit( "ambientLightLux", 0., 50000. )
		.limit( "fogDensity01", 0., 1. )
		.limit( "rainIntensity01", 0., 1. )
		.make( []( const SightSenseConfig& config, const Seer& in, const Seen& first ) {
			auto made = std::make_unique<Looking>( config );
			made->guard = made->registry.create();
			made->target = made->registry.create();
			made->registry.attach( made->guard, SensoryPoseComponent::make( { 0.f, 0.f, 1.6f }, { 1.f, 0.f, 0.f }, {}, 1 ) );
			SightSenseComponent eyes;
			eyes.profileIdx = made->sight.registerProfile( profileOf( in.profile ) );
			eyes.adaptationLevel01 = in.startAdaptation01;
			made->registry.attach( made->guard, eyes );
			made->sight.addTarget( { made->target, v3( first.posM ), v3( first.velMps ), first.baseContrast01,
									 first.camouflageFactor01, first.backlitSilhouette01, first.surfaceTempC, 0.f, .45f, 2, 0, true } );
			return made;
		} )
		.step( []( Looking& one, const Seen& in, const Air& air, const orra::bench::Moment& now, float dt ) {
			one.sight.updateTarget( 0, v3( in.posM ), v3( in.velMps ), in.camouflageFactor01, in.backlitSilhouette01, true );
			if ( in.flashLux > 0.f && one.flashBefore <= 0.f )
				(void)one.sight.submitFlash( { one.target, { 4.f, 0.f, 1.6f }, in.flashLux, 20.f } );
			one.flashBefore = in.flashLux;
			auto clear = [&]( V3, V3, engine::ecs::Entity, engine::ecs::Entity ) noexcept { return !in.behindWall; };
			one.sight.tick( one.registry, dt, environment( air, now.seconds + now.dt ), SensoryLosCallback::bind( clear ), nullptr, 0,
							engine::events::kGlobalDomain, 1 );
		} )
		.answer( []( const Looking& one ) {
			const SightSenseComponent& eyes = *one.registry.get<SightSenseComponent>( one.guard );
			return Sighting{ eyes.sawThisTick(),
							 eyes.primaryCone,
							 eyes.adaptationLevel01,
							 eyes.glareBlindness01,
							 eyes.primaryIntensity,
							 eyes.primaryConfidence,
							 eyes.primaryUncertaintyM,
							 eyes.isGlareOverloaded(),
							 ( eyes.flags & SightSenseComponent::kFlagMotionPop ) != 0,
							 ( eyes.flags & SightSenseComponent::kFlagBacklitSilhouette ) != 0,
							 ( eyes.flags & SightSenseComponent::kFlagFovealLock ) != 0,
							 eyes.activeSpectralBand,
							 one.sight.lastTickLosChecks() };
		} )
		// Out of daylight into a moonlit alley with somebody standing in it, and a flash at twenty-six seconds.
		.over( "flashLux", { { 26., 0. }, { 26., 120000. }, { 26.5, 120000. }, { 26.5, 0. } } )
		.during( 45., 10. );

	bind.at( "OrraMetal/Engine/AI/Senses/HearingSense.hpp", "Audibility by range, band, weather and masking" )
		.config<HearingSenseConfig>()
		.input<Noise>()
		.input( Air{} )
		.limit( "splAt1mDb", 0., 140. )
		.limit( "distanceM", .5, 80. )
		.limit( "bearingDeg", -180., 180. )
		.limit( "occlusionDb", 0., 60. )
		.limit( "reverbRatio01", 0., 1. )
		.limit( "thunderDb", 60., 140. )
		.limit( "rainIntensity01", 0., 1. )
		.limit( "ambientNoiseFloorDb", 0., 90. )
		.answer( []( const HearingSenseConfig& config, const Noise& in, const Air& air ) {
			HearingSenseConfig small = config;
			small.maxListeners = 4;
			engine::ecs::Registry registry;
			HearingSenseSystem hearing( small );
			const engine::ecs::Entity listener = registry.create(), source = registry.create();
			registry.attach( listener, SensoryPoseComponent::make( { 0.f, 0.f, 1.6f }, { 1.f, 0.f, 0.f }, {}, 1 ) );
			HearingSenseComponent ears;
			ears.profileIdx = hearing.registerProfile( profileOf( in.listener ) );
			registry.attach( listener, ears );
			const float bearing = in.bearingDeg * ( kSensoryPi / 180.f );
			const V3 from{ in.distanceM * std::cos( bearing ), in.distanceM * std::sin( bearing ), 0.f };
			AcousticEvent event = in.sound == Sound::Rustle			 ? AcousticEvent::makeRustle( source, from, in.splAt1mDb )
								  : in.sound == Sound::UltrasonicCue ? AcousticEvent::makeUltrasonicCue( source, from, in.splAt1mDb )
								  : in.sound == Sound::Thunderclap	 ? AcousticEvent::makeThunderclap( source, from, in.splAt1mDb )
																	 : AcousticEvent::makeFootstep( source, from, in.splAt1mDb );
			event.occlusionDb = in.occlusionDb;
			if ( in.sound != Sound::Thunderclap )
				event.reverbRatio01 = in.reverbRatio01;
			(void)hearing.submitEvent( event );
			if ( in.thunderOverhead )
				(void)hearing.submitEvent( AcousticEvent::makeThunderclap( {}, { 60.f, 0.f, 40.f }, in.thunderDb ) );
			hearing.tick( registry, .1f, environment( air, 1. ), nullptr, 0, engine::events::kGlobalDomain, 1 );
			const HearingSenseComponent& heard = *registry.get<HearingSenseComponent>( listener );
			return Hearing{ heard.heardThisTick(),
							heard.isOverloaded(),
							toSensoryTag( heard.semanticTag ),
							HearingBand( heard.dominantBand ),
							heard.receivedSnrDb,
							heard.intensity,
							heard.confidence,
							heard.uncertaintyConeRad,
							heard.uncertaintyRadiusM,
							heard.tempThresholdShiftDb,
							at( heard.estimatedPosM() ) };
		} )
		.sweep( "distanceM", 1., 40. );

	bind.at( "OrraMetal/Engine/AI/Senses/SensoryCortex.hpp", "Cross-modal fusion, attention routing and sensory overload" )
		.also( "OrraMetal/Engine/AI/Senses/SightSense.hpp" )
		.also( "OrraMetal/Engine/AI/Senses/HearingSense.hpp" )
		.also( "OrraMetal/Engine/AI/Senses/SmellSense.hpp" )
		.also( "OrraMetal/Engine/AI/Senses/TouchSense.hpp" )
		.config<SensoryCortexConfig>()
		.input<Happenings>()
		.input( Air{ 5.f, 0.f, 0.f, .5f, 14.f, 22.f, { -1.5f, 0.f, 0.f } } )
		.limit( "rustleDb", 0., 110. )
		.limit( "smokeConcentration", 0., 6. )
		.limit( "firePowerW", 0., 80000. )
		.limit( "flashLux", 0., 200000. )
		.limit( "thunderDb", 0., 140. )
		.limit( "ambientLightLux", 0., 50000. )
		.make( []( const SensoryCortexConfig& config ) {
			auto made = std::make_unique<Mind>( config );
			auto& registry = made->registry;
			made->guard = registry.create();
			made->prowler = registry.create();
			made->hearth = registry.create();
			registry.attach( made->guard, SensoryPoseComponent::make( { 0.f, 0.f, 1.6f }, { 1.f, 0.f, 0.f }, {}, 1 ) );
			registry.attach( made->guard, SightSenseComponent{ made->sight.registerProfile( SightProfile::humanGuard() ) } );
			registry.attach( made->guard, HearingSenseComponent{ made->hearing.registerProfile( HearingProfile::humanGuard() ) } );
			registry.attach( made->guard, SmellSenseComponent{ made->smell.registerProfile( SmellProfile::humanGuard() ) } );
			registry.attach( made->guard, TouchSenseComponent{ made->touch.registerProfile( TouchProfile::humanGuard() ) } );
			registry.attach( made->guard, SensoryCortexComponent{ made->cortex.registerProfile( CortexProfile::humanGuard() ) } );
			return made;
		} )
		.step( []( Mind& mind, const Happenings& in, const Air& air, const orra::bench::Moment& now, float dt ) {
			const SensoryEnvironment around = environment( air, now.seconds + now.dt );
			if ( in.rustleDb > 0.f )
				(void)mind.hearing.submitEvent( AcousticEvent::makeRustle( mind.prowler, { 10.f, 5.77f, 1.6f }, in.rustleDb, 2 ) );
			if ( in.thunderDb > 0.f && mind.thunderBefore <= 0.f )
				(void)mind.hearing.submitEvent( AcousticEvent::makeThunderclap( {}, { 3.f, 0.f, 1.6f }, in.thunderDb ) );
			mind.thunderBefore = in.thunderDb;
			if ( in.flashLux > 0.f && mind.flashBefore <= 0.f )
				(void)mind.sight.submitFlash( { {}, { 3.f, 0.f, 1.6f }, in.flashLux, 15.f } );
			mind.flashBefore = in.flashLux;
			if ( in.smokeConcentration > 0.f )
				(void)mind.smell.emitPuff( mind.hearth, { 1.2f, .2f, 1.6f }, SensoryTag::Smoke, in.smokeConcentration, 1.8f, false );
			mind.touch.clearThermalSources();
			if ( in.firePowerW > 0.f )
				(void)mind.touch.addThermalSource(
					{ mind.hearth, { 3.5f, .5f, 1.2f }, in.firePowerW, 15.f, toTagU16( SensoryTag::RadiantHeat ), 0, true } );
			constexpr auto domain = engine::events::kGlobalDomain;
			mind.hearing.tick( mind.registry, dt, around, nullptr, 0, domain, 1 );
			mind.sight.tick( mind.registry, dt, around, {}, nullptr, 0, domain, 1 );
			mind.smell.tick( mind.registry, dt, around, {}, {}, nullptr, 0, domain, 1 );
			mind.touch.tick( mind.registry, dt, around, {}, nullptr, 0, domain, 1 );
			mind.cortex.submitObservations( mind.hearing.observations() );
			mind.cortex.submitObservations( mind.sight.observations() );
			mind.cortex.submitObservations( mind.smell.observations() );
			mind.cortex.submitObservations( mind.touch.observations() );
			mind.cortex.tick( mind.registry, dt, around.simTimeSec, nullptr, 0, domain, 1 );
		} )
		.answer( []( const Mind& mind ) {
			const SensoryCortexComponent& cortex = *mind.registry.get<SensoryCortexComponent>( mind.guard );
			Fused out;
			out.emergentTag = cortex.hasEmergentHypothesis() ? cortex.emergentTag() : SensoryTag::None;
			out.emergentConfidence01 = cortex.hasEmergentHypothesis() ? cortex.emergentConfidence01() : 0.f;
			out.overloaded = cortex.isOverloaded();
			out.overloadLevel01 = cortex.overloadLevel01;
			out.attentionSalience01 = cortex.attentionSalience01;
			out.sightFocusBiasWeight01 = mind.registry.get<SightSenseComponent>( mind.guard )->focusBiasWeight01;
			out.beliefCount = mind.cortex.activeEntityBeliefCount( mind.registry, mind.guard );
			out.smellUncertaintyRadiusM = mind.registry.get<SmellSenseComponent>( mind.guard )->uncertaintyRadiusM;
			if ( const FusedBelief* belief = cortex.primaryBelief() ) {
				out.primaryTag = belief->tag();
				out.primaryConfidence01 = belief->confidence01();
				out.primaryUncertaintyRadiusM = belief->uncertaintyRadiusM;
				out.primaryModalities = belief->distinctModalities();
				out.primaryPosM = at( belief->positionM() );
			}
			return out;
		} )
		// A rustle to the left, then smoke, then the heat of the fire that makes it, and at twenty seconds a flash and a clap.
		.over( "rustleDb", { { 2., 0. }, { 2., 78. }, { 2.5, 78. }, { 2.5, 0. } } )
		.over( "smokeConcentration", { { 6., 0. }, { 6., 2.4 }, { 16., 2.4 }, { 16., 0. } } )
		.over( "firePowerW", { { 9., 0. }, { 9., 24000. }, { 16., 24000. }, { 16., 0. } } )
		.over( "flashLux", { { 20., 0. }, { 20., 140000. }, { 20.2, 140000. }, { 20.2, 0. } } )
		.over( "thunderDb", { { 20., 0. }, { 20., 132. }, { 20.2, 132. }, { 20.2, 0. } } )
		.during( 30., 20. );
} };

} // namespace
