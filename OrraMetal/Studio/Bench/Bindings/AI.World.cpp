// AI, the living world: what a place offers to whoever is in it, and what its people remember.

#include "Studio/Bench/Bind.hpp"
#include "Engine/AI/EnvironmentalAffordances.hpp"
#include "Engine/AI/SmartObjects.hpp"
#include "Engine/AI/SocialMemory.hpp"

#include <array>
#include <optional>
#include <vector>

using namespace engine::ai;
using engine::core::V3;

namespace {

[[nodiscard]] simd_float3 at( V3 v ) {
	return { v.x, v.y, v.z };
}

// --- Affordances -------------------------------------------------------------------------------------

// What each thing in the street is worth to the one who asks, by itself.
struct Worth {
	std::optional<float> wetZone, rubble, weakBeam, shelter, shadow;
};

struct Use {
	AffordanceActionIntent recommendedAction{};
	AffordanceKind bestKind{};
	float bestUtility = 0.f, localHazardPenalty01 = 0.f;
	simd_float3 targetPosM{};
	Worth utility;
};

struct Street {
	EnvironmentalAffordanceRegistry registry;

	explicit Street( const EnvironmentalAffordancesConfig& config ) : registry( config ) {
		const auto add = [&]( AffordanceKind kind, float xM, float zM, float radiusM, float intensity01 ) {
			AffordanceDesc out;
			out.kind = kind;
			out.posM = { xM, 0.f, zM };
			out.radiusM = radiusM;
			out.intensity01 = intensity01;
			return out;
		};
		registry.addAffordance( add( AffordanceKind::ConductiveWetZone, 4.f, 0.f, 3.5f, .9f ) );
		AffordanceDesc rubble = add( AffordanceKind::KickableRubble, 20.f, 0.f, .5f, 1.f );
		rubble.massKg = 24.f;
		registry.addAffordance( rubble );
		AffordanceDesc beam = add( AffordanceKind::WeakenedSupportBeam, 33.f, 2.5f, 1.f, 1.f );
		beam.integrity01 = .35f;
		beam.overhead = true;
		registry.addAffordance( beam );
		AffordanceDesc shelter = add( AffordanceKind::RainShelterOverhang, 52.f, 0.f, 4.f, .95f );
		shelter.overhead = true;
		registry.addAffordance( shelter );
		registry.addAffordance( add( AffordanceKind::ShadowConcealment, 44.f, 0.f, 3.f, .8f ) );
	}
};

// --- Smart objects -----------------------------------------------------------------------------------

// One of each place to be, with the numbers of the engine's test.
[[nodiscard]] SmartObjectSlotDesc placeOf( SmartObjectKind kind, float xM, float yM ) {
	SmartObjectSlotDesc out;
	out.kind = kind;
	out.activityTransform.posM = { xM, yM, 0.f };
	out.entryTransform.posM = out.exitTransform.posM = { xM, yM - .8f, 0.f };
	if ( kind == SmartObjectKind::Bench ) {
		out.suitability.maxRainIntensity = .35f;
		out.baseDesirability = 2.f;
	} else if ( kind == SmartObjectKind::RainShelter ) {
		out.suitability.isSheltered = true;
		out.suitability.rainDesirabilityBonus = 2.5f;
		out.baseDesirability = 1.f;
	} else if ( kind == SmartObjectKind::Campfire ) {
		out.suitability.maxRainIntensity = .8f;
		out.suitability.minTimeOfDayHours = 18.f;
		out.suitability.maxTimeOfDayHours = 6.f;
		out.baseDesirability = 2.6f;
	}
	return out;
}

struct Villager {
	simd_float3 originM{ 0.f, 2.f, 0.f };
	float searchRadiusM = 40.f;
	bool requireSheltered = false;
};

struct Square {
	SmartObjectRegistry all, bench, shelter, campfire;

	explicit Square( const SmartObjectsConfig& config ) : all( config ), bench( config ), shelter( config ), campfire( config ) {
		for ( SmartObjectRegistry* registry : { &all, &bench } )
			registry->addSlot( placeOf( SmartObjectKind::Bench, 0.f, 0.f ) );
		for ( SmartObjectRegistry* registry : { &all, &shelter } )
			registry->addSlot( placeOf( SmartObjectKind::RainShelter, 6.f, 6.f ) );
		for ( SmartObjectRegistry* registry : { &all, &campfire } )
			registry->addSlot( placeOf( SmartObjectKind::Campfire, -8.f, 3.f ) );
	}
};

struct Choice {
	bool found = false;
	SmartObjectKind kind{};
	float score = 0.f;
	std::optional<float> benchScore, shelterScore, campfireScore;
};

// Villagers who look for somewhere to be, each taking what is best of what is left.
struct Company {
	uint32_t villagers = 6, benches = 4, shelters = 3;
	float claimDurationSec = 12.f;
};

struct Places {
	SmartObjectRegistry registry;
	std::array<SmartObjectClaimHandle, 12> claims{};
	uint32_t villagers = 0, evicted = 0, expired = 0;

	explicit Places( const SmartObjectsConfig& config ) : registry( config ) {}
};

struct Place {
	SmartObjectKind kind{};
	simd_float3 posM{};
	uint32_t owner = 0;
};

struct Seated {
	uint32_t weatherEvictions = 0, expirations = 0;
	SmartObjectKind firstKind{};
	float firstScore = 0.f;
	bool firstSeated = false, lastSeated = false;
	std::vector<Place> places;
};

// --- Social memory -----------------------------------------------------------------------------------

struct Person {
	float initialMorale01 = .80f, initialBravery01 = .55f;
};

struct Episode {
	EpisodicEventKind event = EpisodicEventKind::WoundTaken;
	float intensity01 = 0.f;
};

struct Player {
	float playerDistanceM = 10.f;
};

struct Remembering {
	SocialMemoryWorld world;
	uint32_t slot = 0;
	float before01 = 0.f;

	explicit Remembering( const SocialMemoryConfig& config ) : world( config ) {}
};

struct Temper {
	MoraleState moraleState{};
	SimLodTier tier{};
	SchedulePhase schedule{};
	float morale01 = 0.f, fear01 = 0.f, grief01 = 0.f, trust = 0.f;
	uint32_t episodes = 0;
};

// Guards along a street, and somebody who has seen something walking past them.
struct Witness {
	float witnessXM = 0.f;
};

struct Posts {
	uint32_t guards = 5;
	float spacingM = 18.f, intensity01 = .92f;
	RumorTopic topic = RumorTopic::AlleyAmbush;
};

struct Spreading {
	SocialMemoryWorld world;
	uint32_t witness = 0, guards = 0, spread = 0;
	RumorTopic topic{};

	explicit Spreading( const SocialMemoryConfig& config ) : world( config ) {}
};

struct Hearer {
	simd_float3 posM{};
	bool knows = false, callsReinforcements = false;
	float confidence01 = 0.f, fear01 = 0.f;
};

struct Gossip {
	uint32_t rumorsPropagated = 0;
	Hearer first, second, last;
	std::vector<Hearer> guards;
};

[[nodiscard]] SocialMemoryConfig sized( const SocialMemoryConfig& config ) {
	SocialMemoryConfig out = config;
	out.maxInhabitants = std::min( out.maxInhabitants, 32u );
	out.maxActiveDetailedNpcs = std::min( out.maxActiveDetailedNpcs, 32u );
	return out;
}

const orra::bench::Bound world{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/AI/EnvironmentalAffordances.hpp", "Best use of the surroundings against a threat" )
		.config<EnvironmentalAffordancesConfig>()
		.input<AffordanceQuery>( [] {
			// Somebody on their way up a street in the rain, with a threat that has lightning under the beam.
			AffordanceQuery start;
			start.agentId = 1;
			start.agentPosM = { 18.f, 0.f, 0.f };
			start.threatPosM = { 32.5f, 0.f, 0.f };
			start.hasThreat = start.threatUsesShock = true;
			start.searchRadiusM = 15.f;
			start.agentStealthDesire01 = .6f;
			start.weather.rainIntensity01 = .6f;
			start.weather.windSpeedMps = 6.f;
			start.weather.ambientLight01 = .3f;
			return start;
		}() )
		.limit( "agentPosM", -10., 70. )
		.limit( "threatPosM", -10., 70. )
		.limit( "agentStealthDesire01", 0., 1. )
		.limit( "weather.rainIntensity01", 0., 1. )
		.make( []( const EnvironmentalAffordancesConfig& config ) { return Street( config ); } )
		.answer( []( const Street& street, const AffordanceQuery& in ) {
			const auto alone = [&]( AffordanceKind kind ) -> std::optional<float> {
				AffordanceQuery one = in;
				one.allowedKindMask = affordanceKindBit( kind );
				const AffordanceEvaluation found = street.registry.findBestTacticalAffordance( one );
				return found.valid ? std::optional( found.bestUtility ) : std::nullopt;
			};
			const AffordanceEvaluation best = street.registry.findBestTacticalAffordance( in );
			return Use{ best.recommendedAction,
						best.bestKind,
						best.valid ? best.bestUtility : 0.f,
						best.localHazardPenalty01,
						at( best.targetPosM ),
						{ alone( AffordanceKind::ConductiveWetZone ), alone( AffordanceKind::KickableRubble ),
						  alone( AffordanceKind::WeakenedSupportBeam ), alone( AffordanceKind::RainShelterOverhang ),
						  alone( AffordanceKind::ShadowConcealment ) } };
		} )
		.sweep( "agentPosM.x", 0., 60. );

	bind.at( "OrraMetal/Engine/AI/SmartObjects.hpp", "Where to go as the rain comes on" )
		.config<SmartObjectsConfig>()
		.input<SmartObjectEnvironment>( [] {
			SmartObjectEnvironment start;
			start.rainIntensity01 = .2f;
			start.windSpeedMps = 4.f;
			start.timeOfDayHours = 12.f;
			return start;
		}() )
		.input<Villager>()
		.limit( "timeOfDayHours", 0., 24. )
		.limit( "windSpeedMps", 0., 40. )
		.make( []( const SmartObjectsConfig& config ) { return Square( config ); } )
		.answer( []( const Square& square, const SmartObjectEnvironment& environment, const Villager& in ) {
			SmartObjectQuery query;
			query.agentId = 100;
			query.originM = { in.originM.x, in.originM.y, in.originM.z };
			query.searchRadiusM = in.searchRadiusM;
			query.requireSheltered = in.requireSheltered;
			const auto alone = [&]( const SmartObjectRegistry& registry ) -> std::optional<float> {
				const SmartObjectClaimHandle found = registry.findBestSlot( query, environment );
				return found.valid ? std::optional( found.score ) : std::nullopt;
			};
			const SmartObjectClaimHandle best = square.all.findBestSlot( query, environment );
			return Choice{ best.valid,
						   best.valid ? square.all.kindOf( best.slotIndex ) : SmartObjectKind::Generic,
						   best.valid ? best.score : 0.f,
						   alone( square.bench ),
						   alone( square.shelter ),
						   alone( square.campfire ) };
		} )
		.sweep( "rainIntensity01", 0., 1. );

	bind.at( "OrraMetal/Engine/AI/SmartObjects.hpp", "Claims, expiry and eviction when a storm breaks", "Claims" )
		.config<SmartObjectsConfig>()
		.input<SmartObjectEnvironment>( [] {
			SmartObjectEnvironment start;
			start.timeOfDayHours = 12.f;
			return start;
		}() )
		.input<Company>()
		.limit( "villagers", 1, 12 )
		.limit( "benches", 0, 12 )
		.limit( "shelters", 0, 12 )
		.limit( "claimDurationSec", .5, 60. )
		.make( []( const SmartObjectsConfig& config, const Company& in ) {
			auto made = std::make_unique<Places>( config );
			made->villagers = in.villagers;
			for ( uint32_t i = 0; i < in.benches; ++i )
				made->registry.addSlot( placeOf( SmartObjectKind::Bench, float( i ) * 1.5f, 0.f ) );
			for ( uint32_t i = 0; i < in.shelters; ++i )
				made->registry.addSlot( placeOf( SmartObjectKind::RainShelter, float( i ) * 1.5f, 6.f ) );
			return made;
		} )
		.step( []( Places& places, const SmartObjectEnvironment& environment, const Company& in, const orra::bench::Moment& now ) {
			const float timeSec = float( now.seconds );
			places.expired += places.registry.tickExpirations( timeSec );
			places.evicted += places.registry.tickWeatherInvalidation( environment );
			for ( uint32_t i = 0; i < places.villagers; ++i ) {
				SmartObjectClaimHandle& claim = places.claims[i];
				if ( claim.valid && places.registry.ownerOf( claim.slotIndex ) == 100 + i )
					continue;
				SmartObjectQuery query;
				query.agentId = 100 + i;
				query.originM = { float( i ) * 1.5f, 2.f, 0.f };
				query.searchRadiusM = 40.f;
				query.claimDurationSec = in.claimDurationSec;
				claim = places.registry.findAndClaimBestSlot( query, environment, timeSec );
			}
		} )
		.answer( []( const Places& places ) {
			const SmartObjectRegistry& registry = places.registry;
			const auto seated = [&]( uint32_t i ) {
				return places.claims[i].valid && registry.ownerOf( places.claims[i].slotIndex ) == 100 + i;
			};
			Seated out;
			out.weatherEvictions = places.evicted;
			out.expirations = places.expired;
			out.firstSeated = seated( 0 );
			out.firstKind = out.firstSeated ? registry.kindOf( places.claims[0].slotIndex ) : SmartObjectKind::Generic;
			out.firstScore = out.firstSeated ? places.claims[0].score : 0.f;
			out.lastSeated = seated( places.villagers - 1 );
			for ( uint32_t i = 0; i < registry.slotCount(); ++i )
				out.places.push_back( { registry.kindOf( i ), at( registry.slot( i ).activityPosM() ), registry.ownerOf( i ) } );
			return out;
		} )
		.over( "rainIntensity01", { { 8., 0. }, { 12., .85 }, { 24., .85 }, { 28., 0. } } )
		.over( "stormActive", { { 0., 0. }, { 11., 1. }, { 25., 0. } } )
		.during( 45., 10. );

	bind.at( "OrraMetal/Engine/AI/SocialMemory.hpp", "Morale, rout and rally after what was lived through" )
		.config<SocialMemoryConfig>()
		.input<Person>()
		.input<Episode>()
		.input<Player>()
		.limit( "playerDistanceM", 0., 400. )
		.make( []( const SocialMemoryConfig& config, const Person& in ) {
			auto made = std::make_unique<Remembering>( sized( config ) );
			InhabitantDesc guard;
			guard.inhabitantId = 201;
			guard.initialMorale01 = in.initialMorale01;
			guard.initialBravery01 = in.initialBravery01;
			made->slot = made->world.addInhabitant( guard, SimLodTier::Tier0_FullCombat );
			return made;
		} )
		.step( []( Remembering& one, const Episode& in, const Player& player, const orra::bench::Moment& now, float dt ) {
			const float timeSec = float( now.seconds );
			if ( in.intensity01 > 0.f && one.before01 <= 0.f )
				one.world.recordEpisodicEvent( one.slot, in.event, 999, 201, { 1.f, 0.f, 0.f }, in.intensity01, timeSec );
			one.before01 = in.intensity01;
			one.world.tick( dt, timeSec, { player.playerDistanceM, 0.f, 0.f }, nullptr, 0, engine::events::kGlobalDomain, 1 );
		} )
		.answer( []( const Remembering& one ) {
			const InhabitantSummary& now = one.world.summary( one.slot );
			return Temper{ now.moraleState(), now.tier(),	  now.schedulePhase(),		 now.morale01(),
						   now.fear01(),	  now.grief01(), now.factionTrustNeg1To1(), one.world.episodicEventCount( one.slot ) };
		} )
		// Three wounds, a friend who falls, and a leader who calls everybody back.
		.over( "event", { { 0., double( EpisodicEventKind::WoundTaken ) },
						  { 7., double( EpisodicEventKind::AllyFallen ) },
						  { 18., double( EpisodicEventKind::LeaderRally ) } } )
		.over( "intensity01", { { 2., 0. }, { 2., .9 }, { 2.5, .9 }, { 2.5, 0. }, { 4., 0. }, { 4., .9 }, { 4.5, .9 }, { 4.5, 0. },
								{ 6., 0. }, { 6., .9 }, { 6.5, .9 }, { 6.5, 0. }, { 8., 0. }, { 8., .95 }, { 8.5, .95 },
								{ 8.5, 0. }, { 20., 0. }, { 20., 1. }, { 20.5, 1. }, { 20.5, 0. } } )
		.during( 40., 60. );

	bind.at( "OrraMetal/Engine/AI/SocialMemory.hpp", "Rumour carried from post to post", "Rumour" )
		.config<SocialMemoryConfig>()
		.input<Posts>()
		.input<Witness>()
		.limit( "guards", 3, 12 )
		.limit( "spacingM", 1., 60. )
		.make( []( const SocialMemoryConfig& config, const Posts& in ) {
			auto made = std::make_unique<Spreading>( sized( config ) );
			made->guards = in.guards;
			made->topic = in.topic;
			InhabitantDesc one;
			one.inhabitantId = 101;
			one.posM = { 0.f, 0.f, 0.f };
			made->witness = made->world.addInhabitant( one, SimLodTier::Tier0_FullCombat );
			for ( uint32_t i = 0; i < in.guards; ++i ) {
				one.inhabitantId = 102 + i;
				one.posM = { float( i + 1 ) * in.spacingM, 3.f, 0.f };
				made->world.addInhabitant( one, SimLodTier::Tier0_FullCombat );
			}
			made->world.recordEpisodicEvent( made->witness, EpisodicEventKind::WitnessedAmbush, 999, 0, { -2.f, 1.f, 0.f },
											 in.intensity01, 0.f, in.topic, true );
			return made;
		} )
		.step( []( Spreading& street, const Witness& in, const orra::bench::Moment& now, float dt ) {
			street.world.setPosition( street.witness, { in.witnessXM, 0.f, 0.f } );
			street.spread += street.world
								 .tick( dt, float( now.seconds ), { in.witnessXM, 0.f, 0.f }, nullptr, 0,
										engine::events::kGlobalDomain, 1 )
								 .rumorsPropagated;
		} )
		.answer( []( const Spreading& street ) {
			const auto guard = [&]( uint32_t i ) {
				const InhabitantSummary& now = street.world.summary( i + 1 );
				return Hearer{ at( street.world.position( i + 1 ) ), street.world.knowsRumor( i + 1, street.topic ),
							   street.world.hasResponseFlag( i + 1, rumor_response::kCallReinforcements ), now.witnessConf01(),
							   now.fear01() };
			};
			Gossip out{ street.spread, guard( 0 ), guard( 1 ), guard( street.guards - 1 ), {} };
			for ( uint32_t i = 0; i < street.guards; ++i )
				out.guards.push_back( guard( i ) );
			return out;
		} )
		.over( "witnessXM", { { 2., 0. }, { 20., 60. } } )
		.during( 25., 30. );
} };

} // namespace
