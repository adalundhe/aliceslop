// AI, the senses up close: what is smelled on the wind, felt on the skin and through the ground, and tasted.

#include "Studio/Bench/Bind.hpp"
#include "Engine/AI/Senses/SmellSense.hpp"
#include "Engine/AI/Senses/TasteSense.hpp"
#include "Engine/AI/Senses/TouchSense.hpp"

#include <memory>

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

// --- Smell -------------------------------------------------------------------------------------------

enum class Nose { HumanGuard, HoundTracker, ForagingRodent, BlindSubterranean };

struct Tracker {
	Nose profile = Nose::HoundTracker;
	simd_float3 posM{ 9.f, .8f, 1.f };
};

// What is let go at the origin, a metre up, for as long as it has a concentration.
struct Scent {
	SensoryTag chemical = SensoryTag::Blood;
	float concentration = 0.f, radiusM = .85f;
	bool groundTrail = false, wallBetween = false;
	// Smoke let go beside the one who smells, to wear the nose out.
	float smokeConcentration = 0.f;
};

struct Trail {
	engine::ecs::Registry registry;
	OlfactoryPlumeField field;
	engine::ecs::Entity tracker{}, quarry{}, brazier{};

	explicit Trail( const SmellSenseConfig& config ) : field( config ) {}
};

struct Smelling {
	bool smelledThisTick = false, upwindLocked = false, desensitized = false;
	SensoryTag dominantChemical{};
	float concentrationAtNose = 0.f, peakConcentration = 0.f, intensity = 0.f, confidence = 0.f;
	float uncertaintyRadiusM = 0.f, habituationLevel01 = 0.f, backgroundOdorLoad = 0.f;
	simd_float3 chemotaxisDir{}, estimatedSourcePosM{};
	uint64_t activePuffs = 0;
};

// --- Touch -------------------------------------------------------------------------------------------

enum class Skin { HumanGuard, BlindSubterranean, ForagingRodent, SeismicOnlySensor };

[[nodiscard]] TouchProfile profileOf( Skin skin ) {
	return skin == Skin::BlindSubterranean	 ? TouchProfile::blindSubterranean()
		   : skin == Skin::ForagingRodent	 ? TouchProfile::foragingRodent()
		   : skin == Skin::SeismicOnlySensor ? TouchProfile::seismicOnlySensor()
											 : TouchProfile::humanGuard();
}

// A footfall somewhere along the ground: SeismicImpulseEvent, and who feels for it.
struct Tremor {
	Skin profile = Skin::BlindSubterranean;
	engine::materials::StockKind substrate = engine::materials::StockWhin;
	float distanceM = 14.f, impulseEnergyJ = 30.f, dominantFreqHz = 25.f, maxRangeM = 35.f;
	float substrateWetness01 = 0.f, substrateIce01 = 0.f;
};

struct Felt {
	bool feltSeismic = false;
	float seismicPeakAccel = 0.f, intensity = 0.f, confidence = 0.f;
	SensoryTag semanticTag{};
	simd_float3 bearing{};
};

// What happens to somebody who stands still and looks along x.
struct Contact {
	Skin profile = Skin::HumanGuard;
	// A brush on the back of the neck and a blade swung behind, each when it rises from nothing.
	float brushKPa = 0.f, bladeSpeedMps = 0.f;
	// A fire three metres ahead, while it burns, and a wall that may stand before it.
	float firePowerW = 0.f;
	bool wallBeforeFire = false;
};

struct Body {
	engine::ecs::Registry registry;
	SomatosensorySystem touch;
	engine::ecs::Entity guard{}, attacker{}, fire{};
	float brushBefore = 0.f, bladeBefore = 0.f;

	explicit Body( const TouchSenseConfig& config ) : touch( config ) {}
};

struct Feeling {
	bool feltCutaneous = false, feltAirDraft = false, feltThermal = false;
	SensoryTag semanticTag{};
	SenseModality dominantSubModality{};
	AnatomicalZone anatomicalZone{};
	float skinTempDeltaC = 0.f, radiantFluxWm2 = 0.f, airShearPa = 0.f, intensity = 0.f, confidence = 0.f;
	simd_float3 bearing{};
};

// --- Taste -------------------------------------------------------------------------------------------

enum class Tongue { ForagingRodent, PredatorTracker, HumanStandard };

// MaterialChemicalProfile, and who puts it in their mouth.
struct Morsel {
	Tongue taster = Tongue::ForagingRodent;
	ChemoContactAction action = ChemoContactAction::Forage;
	// How often they have met the same signature as poisoned bait before.
	uint32_t poisonedBefore = 0;
	float nutrientSweet01 = .7f, salt01 = 0.f, bitterToxin01 = 0.f, ironBlood01 = 0.f;
	float ashSulfur01 = 0.f, oilPoison01 = 0.f, potableWater01 = 0.f, sampleAgeSec = 0.f;
};

struct Tasting {
	bool tastedThisTick = false, aversiveWarning = false, toxinDetected = false, potableFound = false, bloodSampled = false;
	TasteChannel dominantChannel{};
	SensoryTag lastChemicalTag{};
	float lastPalatability = 0.f, bloodFreshness01 = 0.f, intensity = 0.f, confidence = 0.f, learnedAversion01 = 0.f;
};

const orra::bench::Bound contact{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/AI/Senses/SmellSense.hpp", "Scent plume, upwind tracking, washout and habituation" )
		.config<SmellSenseConfig>()
		.input<Tracker>()
		.input<Scent>()
		.input( Air{ 1000.f, 0.f, 0.f, .7f, 14.f, 22.f, { 3.f, 0.f, 0.f } } )
		.limit( "posM", -30., 30. )
		.limit( "concentration", 0., 6. )
		.limit( "radiusM", .25, 4. )
		.limit( "smokeConcentration", 0., 6. )
		.limit( "rainIntensity01", 0., 1. )
		.limit( "humidity01", 0., 1. )
		.limit( "windVelocityMps", -15., 15. )
		.make( []( const SmellSenseConfig& config, const Tracker& in ) {
			auto made = std::make_unique<Trail>( config );
			made->tracker = made->registry.create();
			made->quarry = made->registry.create();
			made->brazier = made->registry.create();
			const SmellProfile nose = in.profile == Nose::HumanGuard		 ? SmellProfile::humanGuard()
									  : in.profile == Nose::ForagingRodent	 ? SmellProfile::foragingRodent()
									  : in.profile == Nose::BlindSubterranean ? SmellProfile::blindSubterranean()
																			  : SmellProfile::houndTracker();
			made->registry.attach( made->tracker, SensoryPoseComponent::make( v3( in.posM ), { 0.f, 1.f, 0.f }, {}, 1 ) );
			made->registry.attach( made->tracker, SmellSenseComponent{ made->field.registerProfile( nose ) } );
			return made;
		} )
		.step( []( Trail& trail, const Tracker& who, const Scent& in, const Air& air, const orra::bench::Moment& now, float dt ) {
			if ( in.concentration > 0.f )
				(void)trail.field.emitPuff( trail.quarry, { 0.f, 0.f, 1.f }, in.chemical, in.concentration, in.radiusM, in.groundTrail );
			if ( in.smokeConcentration > 0.f )
				(void)trail.field.emitPuff( trail.brazier, v3( who.posM ) + V3{ -.4f, 0.f, 0.f }, SensoryTag::Smoke,
											in.smokeConcentration, 1.5f, false );
			auto open = [&]( V3, V3, engine::ecs::Entity, engine::ecs::Entity ) noexcept { return !in.wallBetween; };
			trail.field.tick( trail.registry, dt, environment( air, now.seconds + now.dt ), {}, SensoryLosCallback::bind( open ), nullptr,
							  0, engine::events::kGlobalDomain, 1 );
		} )
		.answer( []( const Trail& trail, const Tracker& who, const Scent& in ) {
			const SmellSenseComponent& nose = *trail.registry.get<SmellSenseComponent>( trail.tracker );
			return Smelling{ nose.smelledThisTick(),
							 nose.isUpwindLocked(),
							 nose.isDesensitized(),
							 nose.dominantChemical(),
							 trail.field.sampleConcentrationAt( v3( who.posM ), in.chemical ),
							 nose.peakConcentration,
							 nose.intensity,
							 nose.confidence,
							 nose.uncertaintyRadiusM,
							 nose.habituationLevel01,
							 nose.backgroundOdorLoad,
							 at( nose.chemotaxisVector() ),
							 at( nose.estimatedSourcePosM() ),
							 trail.field.activePuffCount() };
		} )
		// Blood upwind for twenty seconds, a downpour from eight to fourteen, and at twenty-six a brazier lit under the
		// hound's nose.
		.over( "concentration", { { 0., 1.8 }, { 20., 1.8 }, { 20., 0. } } )
		.over( "rainIntensity01", { { 8., 0. }, { 9., 1. }, { 13., 1. }, { 14., 0. } } )
		.over( "smokeConcentration", { { 26., 0. }, { 26., 3.8 }, { 29., 3.8 }, { 29., 0. } } )
		.during( 32., 10. );

	bind.at( "OrraMetal/Engine/AI/Senses/TouchSense.hpp", "Footfall felt through the ground by substrate" )
		.config<TouchSenseConfig>()
		.input<Tremor>()
		.limit( "distanceM", .5, 60. )
		.limit( "impulseEnergyJ", 0., 6000. )
		.limit( "dominantFreqHz", 1., 200. )
		.limit( "substrateWetness01", 0., 1. )
		.limit( "substrateIce01", 0., 1. )
		.answer( []( const TouchSenseConfig& config, const Tremor& in ) {
			TouchSenseConfig small = config;
			small.maxEntities = 4;
			engine::ecs::Registry registry;
			SomatosensorySystem touch( small );
			const engine::ecs::Entity one = registry.create(), walker = registry.create();
			registry.attach( one, SensoryPoseComponent::make( { 0.f, 0.f, 1.f }, { 1.f, 0.f, 0.f }, {}, 1 ) );
			registry.attach( one, TouchSenseComponent{ touch.registerProfile( profileOf( in.profile ) ) } );
			(void)touch.submitSeismic( { walker, { in.distanceM, 0.f, 0.f }, in.impulseEnergyJ, in.dominantFreqHz, in.maxRangeM,
										 uint32_t( in.substrate ), in.substrateWetness01, in.substrateIce01, 2,
										 toTagU16( SensoryTag::SeismicFootstep ) } );
			touch.tick( registry, .05f, {}, {}, nullptr, 0, engine::events::kGlobalDomain, 1 );
			const TouchSenseComponent& skin = *registry.get<TouchSenseComponent>( one );
			return Felt{ skin.feltSeismic(), skin.seismicPeakAccel, skin.intensity, skin.confidence, toSensoryTag( skin.semanticTag ),
						 at( skin.bearingDir() ) };
		} )
		.sweep( "distanceM", 1., 40. );

	bind.at( "OrraMetal/Engine/AI/Senses/TouchSense.hpp", "Skin contact, blade wake, radiant heat and cold", "Skin" )
		.config<TouchSenseConfig>()
		.input<Contact>()
		.input( Air{} )
		.limit( "brushKPa", 0., 20. )
		.limit( "bladeSpeedMps", 0., 40. )
		.limit( "firePowerW", 0., 80000. )
		.limit( "ambientTempC", -20., 40. )
		.limit( "rainIntensity01", 0., 1. )
		.limit( "windVelocityMps", -25., 25. )
		.make( []( const TouchSenseConfig& config, const Contact& in ) {
			auto made = std::make_unique<Body>( config );
			made->guard = made->registry.create();
			made->attacker = made->registry.create();
			made->fire = made->registry.create();
			made->registry.attach( made->guard, SensoryPoseComponent::make( { 0.f, 0.f, 1.6f }, { 1.f, 0.f, 0.f }, {}, 1 ) );
			made->registry.attach( made->guard, TouchSenseComponent{ made->touch.registerProfile( profileOf( in.profile ) ) } );
			return made;
		} )
		.step( []( Body& body, const Contact& in, const Air& air, const orra::bench::Moment& now, float dt ) {
			if ( in.brushKPa > 0.f && body.brushBefore <= 0.f )
				(void)body.touch.submitCutaneous( { body.guard, body.attacker, { -.15f, 0.f, 1.55f }, in.brushKPa,
													CutaneousContactKind::GarmentBrush, AnatomicalZone::BackOfNeck, 0 } );
			body.brushBefore = in.brushKPa;
			if ( in.bladeSpeedMps > 0.f && body.bladeBefore <= 0.f )
				(void)body.touch.submitAirWake(
					{ body.attacker, { -.7f, .1f, 1.5f }, { in.bladeSpeedMps, 4.f, 0.f }, 1.4f, .12f, AirWakeKind::BladeSwing, 0, 2 } );
			body.bladeBefore = in.bladeSpeedMps;
			body.touch.clearThermalSources();
			if ( in.firePowerW > 0.f )
				(void)body.touch.addThermalSource(
					{ body.fire, { 3.f, 0.f, 1.2f }, in.firePowerW, 14.f, toTagU16( SensoryTag::RadiantHeat ), 0, true } );
			auto open = [&]( V3, V3, engine::ecs::Entity, engine::ecs::Entity ) noexcept { return !in.wallBeforeFire; };
			body.touch.tick( body.registry, dt, environment( air, now.seconds + now.dt ), SensoryLosCallback::bind( open ), nullptr, 0,
							 engine::events::kGlobalDomain, 1 );
		} )
		.answer( []( const Body& body ) {
			const TouchSenseComponent& skin = *body.registry.get<TouchSenseComponent>( body.guard );
			return Feeling{ skin.feltCutaneous(),
							skin.feltAirDraft(),
							skin.feltThermal(),
							toSensoryTag( skin.semanticTag ),
							skin.dominantSubModality,
							skin.anatomicalZone,
							skin.skinTempDeltaC,
							skin.radiantFluxWm2,
							skin.airShearPa,
							skin.intensity,
							skin.confidence,
							at( skin.bearingDir() ) };
		} )
		// A brush on the neck, a blade behind, a fire for eight seconds, and then cold rain on the wind.
		.over( "brushKPa", { { 2., 0. }, { 2., .35 }, { 2.2, .35 }, { 2.2, 0. } } )
		.over( "bladeSpeedMps", { { 5., 0. }, { 5., 22. }, { 5.2, 22. }, { 5.2, 0. } } )
		.over( "firePowerW", { { 8., 0. }, { 8., 18000. }, { 16., 18000. }, { 16., 0. } } )
		.over( "ambientTempC", { { 18., 14. }, { 19., 3. } } )
		.over( "rainIntensity01", { { 18., 0. }, { 19., 1. } } )
		.over( "windVelocityMps.x", { { 18., 0. }, { 19., 10. } } )
		.during( 30., 20. );

	bind.at( "OrraMetal/Engine/AI/Senses/TasteSense.hpp", "Palatability, learned bait aversion and blood freshness" )
		.config<TasteSenseConfig>()
		.input<Morsel>()
		.limit( "poisonedBefore", 0, 4 )
		.limit( "nutrientSweet01", 0., 1. )
		.limit( "salt01", 0., 1. )
		.limit( "bitterToxin01", 0., 1. )
		.limit( "ironBlood01", 0., 1. )
		.limit( "ashSulfur01", 0., 1. )
		.limit( "oilPoison01", 0., 1. )
		.limit( "potableWater01", 0., 1. )
		.limit( "sampleAgeSec", 0., 3600. )
		.answer( []( const TasteSenseConfig& config, const Morsel& in ) {
			constexpr uint16_t signature = 42;
			TasteSenseConfig small = config;
			small.maxTasters = 4;
			engine::ecs::Registry registry;
			GustatorySystem taste( small );
			const engine::ecs::Entity taster = registry.create(), food = registry.create();
			const TasteProfile tongue = in.taster == Tongue::PredatorTracker ? TasteProfile::predatorTracker()
										: in.taster == Tongue::HumanStandard ? TasteProfile::humanStandard()
																			 : TasteProfile::foragingRodent();
			registry.attach( taster, SensoryPoseComponent::make( { 0.f, 0.f, .1f } ) );
			registry.attach( taster, TasteSenseComponent{ taste.registerProfile( tongue ) } );
			SensoryEnvironment around;
			for ( uint32_t i = 0; i < in.poisonedBefore; ++i ) {
				around.simTimeSec += 10.f;
				(void)taste.submitContact( { taster, food, { .2f, 0.f, 0.f }, ChemoContactAction::Forage, {},
											 MaterialChemicalProfile::poisonedBait( signature ) } );
				taste.tick( registry, .1f, around, nullptr, 0, engine::events::kGlobalDomain, 1 );
			}
			around.simTimeSec += 10.f;
			(void)taste.submitContact( { taster, food, { .3f, 0.f, 0.f }, in.action, {},
										 { signature, 0, in.nutrientSweet01, in.salt01, in.bitterToxin01, in.ironBlood01,
										   in.ashSulfur01, in.oilPoison01, in.potableWater01, in.sampleAgeSec } } );
			taste.tick( registry, .1f, around, nullptr, 0, engine::events::kGlobalDomain, 1 );
			const TasteSenseComponent& mouth = *registry.get<TasteSenseComponent>( taster );
			return Tasting{ mouth.tastedThisTick(),
							mouth.hasAversiveWarning(),
							mouth.detectedToxin(),
							( mouth.flags & TasteSenseComponent::kFlagPotableFound ) != 0,
							( mouth.flags & TasteSenseComponent::kFlagBloodSampled ) != 0,
							mouth.dominantChannel,
							toSensoryTag( mouth.lastChemicalTag ),
							mouth.lastPalatability,
							mouth.bloodFreshness01,
							mouth.intensity,
							mouth.confidence,
							mouth.queryAversion01( signature ) };
		} )
		.sweep( "bitterToxin01", 0., 1. );
} };

} // namespace
