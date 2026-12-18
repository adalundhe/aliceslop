// AI, tactics: where somebody unseen may be, where to stand against a threat, who does what in a squad, and the
// archetypes that bring the three together.

#include "Studio/Bench/Bind.hpp"
#include "Engine/AI/ArchetypeBuilder.hpp"
#include "Engine/AI/InfluenceMap.hpp"
#include "Engine/AI/SquadDirector.hpp"
#include "Engine/AI/TacticalQuery.hpp"

#include <array>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace engine::ai;
using engine::core::V3;
using orra::bench::Picture;

namespace {

// --- Influence and search ------------------------------------------------------------------------------

// The chase of the engine's test: somebody last seen running west beside a wall, with fire from where they stood.
struct LastSeen {
	simd_float3 lastKnownPosM{ 56.f, 64.f, 0.f }, lastKnownVelMps{ -4.f, 0.f, 0.f };
	float initialRadiusM = 6.f, coneHalfAngleRad = .65f;
	simd_float3 wallMinM{ 62.f, 40.f, 0.f }, wallMaxM{ 65.5f, 87.5f, 0.f };
	float threatRadiusM = 10.f, threat01 = .9f;
};

// One searcher who looks, and where.
struct Look {
	bool looking = false;
	simd_float3 eyePosM{ 54.f, 64.f, 1.6f }, lookForwardM{ 0.f, -1.f, 0.f };
	float lookRangeM = 26.f, lookHalfAngleRad = .9f;
};

// How bright the picture of the search is made: a cell's probability times this.
struct FieldView {
	float exposure = 40.f;
};

struct Hunt {
	InfluenceMapDistrict district;
	VisionCarveStats lastLook{};
	uint32_t seededCells = 0;

	explicit Hunt( const InfluenceMapConfig& config ) : district( config, 0.f, 0.f, 0.f ) {}
};

// What one of four searchers who split the field between them goes to look at.
struct Sweeper {
	uint32_t searcher = 0;
	simd_float3 targetPosM{};
	float cellProbability = 0.f;
	uint32_t sectorBit = 0;
};

struct Posterior {
	float peakCellProbability = 0.f;
	float aheadOfLastSeen = 0.f, behindLastSeen = 0.f, insideWall = 0.f, unsweptCorner = 0.f;
	float totalProbabilityMass = 0.f;
	simd_float3 bestTargetPosM{};
	float bestScore = 0.f;
	uint32_t bestSectorBit = 0;
	uint32_t cellsCleared = 0;
	float carvedProbabilityMass = 0.f;
	float threatAtLastSeen01 = 0.f;
	uint32_t activeBlockCount = 0, seededCells = 0;
	std::vector<Sweeper> squad;
	Picture field;
};

// --- Tactical positions --------------------------------------------------------------------------------

// The engine's test: one defender with three walls about it, and a threat across the yard in the rain.
struct Standoff {
	simd_float3 originM{ 3.f, 0.f, 0.f }, threatPosM{ 12.f, 0.f, 0.f }, threatForwardM{ -1.f, 0.f, 0.f };
	float preferredRangeMinM = 4.f, preferredRangeMaxM = 16.f, rainIntensity01 = .8f;
	bool preferHighCover = true;
	bool coverPoints = true, flankingArcs = true, rings = false;
	// The wall the defender holds, its structure 700, is blown open.
	bool structureBreached = false;
};

struct Candidate {
	simd_float3 posM{};
	float totalScore = 0.f;
	uint32_t coverId = 0;
	CoverHeight coverHeight{};
	bool hasLos = false, sheltered = false;
};

struct Position {
	uint32_t bestCoverId = 0;
	float bestScore = 0.f;
	simd_float3 bestPosM{};
	CoverHeight bestCoverHeight{};
	bool bestSheltered = false, valid = false;
	uint32_t evaluatedCount = 0, topCount = 0, intactCovers = 0;
	std::vector<Candidate> top;
};

[[nodiscard]] TacticalQueryResult choose( TacticalQuerySystem& system, const Standoff& in, const TacticalWeights& weights ) {
	if ( in.structureBreached )
		(void)system.coverGraph().invalidateCoverByStructure( 700u );
	TacticalQuerySpec spec;
	spec.requesterAgentId = 42u;
	spec.originM = in.originM;
	spec.threatPosM = in.threatPosM;
	spec.threatForwardM = in.threatForwardM;
	spec.generatorMask = ( in.coverPoints ? tactical_gen::kCoverSegments : 0u ) |
						 ( in.flankingArcs ? tactical_gen::kFlankingArcs : 0u ) |
						 ( in.rings ? tactical_gen::kConcentricRings : 0u );
	spec.preferredRangeMinM = in.preferredRangeMinM;
	spec.preferredRangeMaxM = in.preferredRangeMaxM;
	spec.preferHighCover = in.preferHighCover;
	spec.rainIntensity01 = in.rainIntensity01;
	spec.weights = weights;
	return system.evaluate( spec, 1u );
}

// --- Squads --------------------------------------------------------------------------------------------

// Four of the test's specialists: an anchor, two flankers and a suppressor, each best at one role.
struct Specialists {
	float specialistAffinity = 3.f, otherAffinity = .5f;
	bool hasLosToThreat = true;
};

struct Contact {
	bool threatKnown = false, threatBehindCover = false, wantToAttack = false;
	simd_float3 threatPosM{ 10.f, 0.f, 0.f };
	uint32_t membersStanding = 4;
	float difficultyScale = 1.f;
};

struct Squad {
	SquadDirector director;
	std::array<TokenRequestResult, 4> lastRequest{};
	std::array<bool, 4> asked{};

	explicit Squad( const SquadDirectorConfig& config ) : director( config ) {}
};

struct Squadmate {
	uint32_t agentId = 0;
	SquadRole role{};
	float roleHoldTimerSec = 0.f;
	bool alive = false, holdsMeleeToken = false, asked = false;
	TokenRequestResult lastRequest{};
	simd_float3 posM{};
};

struct Orders {
	SquadManeuver maneuver{};
	float maneuverTimerSec = 0.f;
	uint32_t aliveCount = 0, meleeTokensHeld = 0, meleeTokenCapacity = 0;
	Squadmate anchor, firstFlanker, secondFlanker, suppressor;
};

constexpr std::array<SquadRole, 4> specialties = { SquadRole::Anchor, SquadRole::Flanker, SquadRole::Flanker,
												  SquadRole::Suppressor };
constexpr std::array<simd_float3, 4> standingM = { simd_float3{ 0.f, 0.f, 0.f }, simd_float3{ 1.f, 2.f, 0.f },
												   simd_float3{ 1.f, -2.f, 0.f }, simd_float3{ -2.f, 0.f, 0.f } };
// How much each wants the next blow: the suppressor enough above the others to take a token from one.
constexpr std::array<float, 4> eagerness = { 1.f, 1.05f, 1.1f, 1.5f };

// --- Archetypes ----------------------------------------------------------------------------------------

// What an archetype says of itself that a person tunes, and that its builder checks.
struct Archetype {
	bool named = true;
	float fovealRangeM = 28.f, fovealHalfAngleRad = .45f, peripheralRangeM = 16.f, peripheralHalfAngleRad = 1.15f;
	float preferredRangeMinM = 4.f, preferredRangeMaxM = 12.f;
	bool preferHighCover = false;
	float radiusM = .38f, maxSpeedMps = 5.2f;
};

// The test's vanguard scout and bulwark sentinel.
struct Roster {
	Archetype scout;
	Archetype sentinel{ true, 24.f, .40f, 14.f, 1.f, 2.f, 7.f, true, .55f, 3.2f };
};

struct Intruder {
	simd_float3 posM{ 30.f, 1.f, 1.6f }, velMps{};
	bool crouched = false;
	float visibilityScale = 1.f;
};

struct Patrol {
	engine::events::EventBus bus;
	AiRuntimeWorld world;
	htn::WorldState facts;
	AiAgentHandle scout, sentinel;
	uint32_t intruder = 0;
	double seconds = 0.;

	explicit Patrol( const AiRuntimeBundleConfig& bundle ) : world( bundle ) { world.registerEvents( bus ); }
};

struct Agent {
	uint32_t agentId = 0;
	AlertState alertState{};
	float awareness01 = 0.f;
	SquadRole role{};
	simd_float3 posM{};
};

struct Runtime {
	AlertState scoutAlert{}, sentinelAlert{};
	float scoutAwareness01 = 0.f, sentinelAwareness01 = 0.f;
	SquadRole scoutRole{}, sentinelRole{};
	SquadManeuver maneuver{};
	bool scoutSeesTargetFact = false;
	uint32_t scoutCoverChoice = 0;
	float scoutCoverScore = 0.f;
	size_t bytesPerAgentTotal = 0, totalRuntimeBytes = 0;
	std::vector<Agent> agents;
};

// The rest of what the test gives each of the two stays as it gives it.
[[nodiscard]] engine::fx::Result<EnemyArchetypeResource, ArchetypeError>
build( const Archetype& in, std::string_view name, float hearingSensitivityDb, SquadRole role, float affinity,
	   float massKg, float accelMps2, float turnRadS, AttackTokenKind token, float priority, bool boss, uint32_t domain ) {
	return ArchetypeBuilder( in.named ? name : std::string_view() )
		.withTeam( 1u, 1u )
		.withSight( in.fovealRangeM, in.fovealHalfAngleRad, in.peripheralRangeM, in.peripheralHalfAngleRad )
		.withHearing( 30.f, hearingSensitivityDb )
		.withPreferredRange( in.preferredRangeMinM, in.preferredRangeMaxM, in.preferHighCover )
		.withRoleAffinity( role, affinity )
		.withKinematics( in.radiusM, massKg, in.maxSpeedMps, accelMps2, turnRadS )
		.withCombatPosture( token, priority, boss )
		.withHtnDomain( domain )
		.tryBuild();
}

[[nodiscard]] Agent agentOf( const AiRuntimeWorld& world, const AiAgentHandle& handle ) {
	const PerceptionAgentState& seen = world.perception().agent( handle.perceptionSlot );
	const SquadMemberState& member = world.squads().memberAt( handle.squadMemberSlot );
	return { handle.agentId, seen.alertState, seen.awareness01, member.currentRole, world.crowd().position( handle.crowdSlot ) };
}

const orra::bench::Bound tactics{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/AI/InfluenceMap.hpp", "Bayesian search for an unseen target, carved by sight" )
		.config<InfluenceMapConfig>()
		.input<LastSeen>()
		.input<Look>()
		.input<FieldView>()
		.limit( "initialRadiusM", .5, 30. )
		.limit( "coneHalfAngleRad", .05, 3.14 )
		.limit( "threat01", 0., 1. )
		.limit( "lookRangeM", 0., 120. )
		.limit( "lookHalfAngleRad", .02, 3.14 )
		.limit( "exposure", 0., 1000. )
		.make( []( const InfluenceMapConfig& config, const LastSeen& in ) {
			auto made = std::make_unique<Hunt>( config );
			InfluenceMapDistrict& map = made->district;
			map.stampRadial( InfluenceLayer::Threat, in.lastKnownPosM, in.threatRadiusM, in.threat01 );
			map.setAllWalkable( true );
			map.setWalkableRect( in.wallMinM, in.wallMaxM, false );
			made->seededCells =
				map.seedBayesianSearch( in.lastKnownPosM, in.lastKnownVelMps, in.initialRadiusM, in.coneHalfAngleRad );
			return made;
		} )
		.step( []( Hunt& hunt, const Look& in, float dt ) {
			hunt.district.tick( dt, 1u );
			hunt.lastLook = in.looking ? hunt.district.carveVisionFrustum( in.eyePosM, in.lookForwardM, in.lookRangeM,
																		   in.lookHalfAngleRad )
									   : VisionCarveStats{};
		} )
		.answer( []( const Hunt& hunt, const LastSeen& seen, const Look& look, const FieldView& view ) {
			const InfluenceMapDistrict& map = hunt.district;
			const auto search = [&]( float x, float y ) {
				return map.sampleLayer( InfluenceLayer::BayesianSearchProbability, V3{ x, y, 0.f } );
			};
			const SearchTargetResult best = map.findHighestProbabilitySearchTarget( look.eyePosM );
			Posterior out;
			out.peakCellProbability = best.cellProbability;
			out.aheadOfLastSeen = search( 51.f, 64.f );
			out.behindLastSeen = search( 61.f, 64.f );
			out.insideWall = search( 63.f, 64.f );
			out.unsweptCorner = search( 51.f, 71.f );
			out.totalProbabilityMass = map.totalProbabilityMass();
			out.bestTargetPosM = best.targetPosM;
			out.bestScore = best.score;
			out.bestSectorBit = best.sectorBit;
			out.cellsCleared = hunt.lastLook.cellsCleared;
			out.carvedProbabilityMass = hunt.lastLook.carvedProbabilityMass;
			out.threatAtLastSeen01 = map.sampleLayer( InfluenceLayer::Threat, seen.lastKnownPosM );
			out.activeBlockCount = map.activeBlockCount();
			out.seededCells = hunt.seededCells;
			// The test's four searchers, each told what the ones before it have claimed.
			uint64_t claimed = 0;
			for ( uint32_t searcher = 0; searcher < 4; ++searcher ) {
				const SearchTargetResult goal =
					map.findHighestProbabilitySearchTarget( V3{ 44.f + 2.f * float( searcher ), 66.f, 0.f }, claimed );
				claimed |= goal.claimedBitMask;
				out.squad.push_back( { searcher, goal.targetPosM, goal.cellProbability, goal.sectorBit } );
			}
			// The field from above, north up: red the probability, green the threat, blue the wall.
			Picture& field = out.field;
			field.width = map.gridCellsX();
			field.height = map.gridCellsY();
			field.pixels.resize( size_t( field.width ) * field.height );
			const float cell = map.cellSizeM();
			for ( uint32_t row = 0; row < field.height; ++row )
				for ( uint32_t column = 0; column < field.width; ++column ) {
					const uint32_t gy = field.height - 1 - row;
					const V3 at{ ( float( column ) + .5f ) * cell, ( float( gy ) + .5f ) * cell, 0.f };
					field.pixels[size_t( row ) * field.width + column] = {
						view.exposure * map.sampleLayer( InfluenceLayer::BayesianSearchProbability, at ),
						.5f * map.sampleLayer( InfluenceLayer::Threat, at ), map.isCellWalkable( column, gy ) ? 0.f : .35f,
						1.f };
				}
			return out;
		} )
		// Lost from sight at once; at three seconds a searcher looks south, turns west from six to ten seconds,
		// and stops looking at twelve.
		.over( "looking", { { 0., 0. }, { 3., 0. }, { 3., 1. }, { 12., 1. }, { 12., 0. } } )
		.over( "lookForwardM.x", { { 6., 0. }, { 10., -1. } } )
		.over( "lookForwardM.y", { { 6., -1. }, { 10., 0. } } )
		.during( 20., 20. );

	bind.at( "OrraMetal/Engine/AI/TacticalQuery.hpp", "Cover, flank and range choice against a threat" )
		.config<TacticalQueryConfig>()
		.input<Standoff>()
		.input<TacticalWeights>( "weights", [] {
			TacticalWeights start;
			start.coverQuality = 1.f;
			start.shelterPreference = .5f;
			start.travelDistance = .3f;
			return start;
		}() )
		.limit( "threatPosM", -40., 40. )
		.limit( "rainIntensity01", 0., 1. )
		.limit( "preferredRangeMinM", 0., 50. )
		.limit( "preferredRangeMaxM", 0., 50. )
		.make( []( const TacticalQueryConfig& config ) {
			TacticalQuerySystem made( config );
			CoverGraph& covers = made.coverGraph();
			covers.addSegment( CoverSegment::make( 101u, V3{ 4.f, -2.f, 0.f }, V3{ 4.f, 2.f, 0.f }, V3{ 1.f, 0.f, 0.f }, 1.9f,
												   1.f, CoverHeight::High, LeanSide::Both, 700u, 42u, true, true ) );
			covers.addSegment( CoverSegment::make( 102u, V3{ -2.f, -2.f, 0.f }, V3{ -2.f, 2.f, 0.f }, V3{ 1.f, 0.f, 0.f },
												   1.8f, .9f, CoverHeight::High, LeanSide::Both, 701u, 0u, false, true ) );
			covers.addSegment( CoverSegment::make( 103u, V3{ 5.f, 4.f, 0.f }, V3{ 5.f, 6.f, 0.f }, V3{ -1.f, 0.f, 0.f }, 1.8f,
												   1.f, CoverHeight::High, LeanSide::Both, 702u, 0u, false, true ) );
			return made;
		} )
		// By value: a query writes in the system's own scratch, and a breach changes its covers.
		.answer( []( TacticalQuerySystem system, const Standoff& in, const TacticalWeights& weights ) {
			const TacticalQueryResult result = choose( system, in, weights );
			Position out;
			out.valid = result.valid;
			out.evaluatedCount = result.evaluatedCount;
			out.topCount = result.topCount;
			out.intactCovers = system.coverGraph().intactCount();
			if ( result.valid ) {
				const ScoredCandidate& best = result.best();
				out.bestCoverId = best.coverId;
				out.bestScore = best.totalScore;
				out.bestPosM = best.posM;
				out.bestCoverHeight = best.coverHeight;
				out.bestSheltered = best.sheltered;
			}
			for ( uint32_t i = 0; i < result.topCount; ++i ) {
				const ScoredCandidate& each = result.resultAt( i );
				out.top.push_back( { each.posM, each.totalScore, each.coverId, each.coverHeight, each.hasLos, each.sheltered } );
			}
			return out;
		} )
		.figure( []( TacticalQuerySystem system, const Standoff& in, const TacticalWeights& weights ) {
			const TacticalQueryResult result = choose( system, in, weights );
			orra::bench::Figure out( "m" );
			for ( const CoverSegment& wall : system.coverGraph().segments() )
				out.line( wall.intact() ? "solid" : "quiet",
						  { { wall.startM().x, wall.startM().y }, { wall.endM().x, wall.endM().y } },
						  "cover " + std::to_string( wall.id ) );
			for ( uint32_t i = 1; i < result.topCount; ++i )
				out.dot( "quiet", { result.resultAt( i ).posM.x, result.resultAt( i ).posM.y } );
			if ( result.valid )
				out.dot( "second", { result.best().posM.x, result.best().posM.y }, "chosen" );
			out.dot( "third", { in.originM.x, in.originM.y }, "defender" );
			out.dot( "first", { in.threatPosM.x, in.threatPosM.y }, "threat" );
			out.line( "first",
					  { { in.threatPosM.x, in.threatPosM.y },
						{ in.threatPosM.x + 2.f * in.threatForwardM.x, in.threatPosM.y + 2.f * in.threatForwardM.y } } );
			return out;
		} )
		.sweep( "threatPosM.x", -15., 25. );

	bind.at( "OrraMetal/Engine/AI/SquadDirector.hpp", "Squad maneuvers, role assignment and attack tokens" )
		.config<SquadDirectorConfig>()
		.input<Specialists>()
		.input<Contact>()
		.limit( "membersStanding", 0, 4 )
		.limit( "difficultyScale", .25, 4. )
		.limit( "specialistAffinity", 0., 10. )
		.limit( "otherAffinity", 0., 10. )
		.make( []( const SquadDirectorConfig& config, const Specialists& in ) {
			auto made = std::make_unique<Squad>( config );
			for ( uint32_t i = 0; i < 4; ++i ) {
				SquadMemberDesc member;
				member.agentId = 11u + i;
				member.squadId = 1u;
				member.posM = standingM[i];
				member.hasLosToThreat = in.hasLosToThreat;
				member.roleAffinities.fill( in.otherAffinity );
				member.roleAffinities[size_t( specialties[i] )] = in.specialistAffinity;
				made->director.addMember( member );
			}
			return made;
		} )
		.step( []( Squad& squad, const Contact& in, float dt ) {
			SquadDirector& director = squad.director;
			director.setDifficultyScale( in.difficultyScale );
			for ( uint32_t i = 0; i < 4; ++i )
				director.memberAt( i ).setAlive( i < in.membersStanding );
			director.setSquadThreat( 1u, in.threatPosM, in.threatKnown, in.threatBehindCover, in.threatKnown );
			// Whoever stands and has no token asks for one, as an attacker about to swing would.
			for ( uint32_t i = 0; i < 4; ++i ) {
				const uint32_t id = 11u + i;
				squad.asked[i] = in.wantToAttack && i < in.membersStanding && !director.hasAttackToken( id, AttackTokenKind::Melee );
				if ( squad.asked[i] )
					squad.lastRequest[i] = director.requestAttackToken( id, AttackTokenKind::Melee, eagerness[i] );
			}
			director.tick( dt );
		} )
		.answer( []( const Squad& squad ) {
			const SquadDirector& director = squad.director;
			const SquadStateInfo* state = director.getSquad( 1u );
			Orders out;
			if ( state ) {
				out.maneuver = state->maneuver;
				out.maneuverTimerSec = state->maneuverTimerSec;
				out.aliveCount = state->aliveCount;
			}
			out.meleeTokensHeld = director.activeTokenCount( AttackTokenKind::Melee );
			out.meleeTokenCapacity = director.tokenCapacity( AttackTokenKind::Melee );
			const auto mate = [&]( uint32_t i ) {
				const SquadMemberState& member = director.memberAt( i );
				return Squadmate{ member.agentId,
								  member.currentRole,
								  member.roleHoldTimerSec(),
								  member.alive(),
								  director.hasAttackToken( member.agentId, AttackTokenKind::Melee ),
								  squad.asked[i],
								  squad.lastRequest[i],
								  member.posM() };
			};
			out.anchor = mate( 0 );
			out.firstFlanker = mate( 1 );
			out.secondFlanker = mate( 2 );
			out.suppressor = mate( 3 );
			return out;
		} )
		// Quiet, then contact at three seconds and a wish to strike from five; the threat ducks behind cover from
		// twelve to sixteen seconds, two fall at eighteen, and it is lost at twenty-four.
		.over( "threatKnown", { { 0., 0. }, { 3., 0. }, { 3., 1. }, { 24., 1. }, { 24., 0. } } )
		.over( "wantToAttack", { { 0., 0. }, { 5., 0. }, { 5., 1. }, { 22., 1. }, { 22., 0. } } )
		.over( "threatBehindCover", { { 0., 0. }, { 12., 0. }, { 12., 1. }, { 16., 1. }, { 16., 0. } } )
		.over( "membersStanding", { { 0., 4. }, { 18., 4. }, { 18., 2. } } )
		.during( 30., 20. );

	bind.at( "OrraMetal/Engine/AI/ArchetypeBuilder.hpp", "Archetypes spawned into perception, squad and crowd" )
		.config<ArchetypeBuilderConfig>()
		.also( "OrraMetal/Engine/AI/Perception.hpp" )
		.also( "OrraMetal/Engine/AI/SquadDirector.hpp" )
		.also( "OrraMetal/Engine/AI/TacticalQuery.hpp" )
		.also( "OrraMetal/Engine/AI/CrowdSteering.hpp" )
		.input<Roster>()
		.input<Intruder>()
		.limit( "posM", -60., 60. )
		.limit( "visibilityScale", 0., 1. )
		.make( []( const ArchetypeBuilderConfig& config, const Roster& in )
				   -> engine::fx::Result<std::unique_ptr<Patrol>, ArchetypeError> {
			using Made = engine::fx::Result<std::unique_ptr<Patrol>, ArchetypeError>;
			const auto scout = build( in.scout, "VanguardScout", 30.f, SquadRole::Flanker, 2.f, 65.f, 14.f, 7.5f,
									  AttackTokenKind::Melee, .2f, false, 101u );
			if ( !scout )
				return Made::failure( scout.error() );
			const auto sentinel = build( in.sentinel, "BulwarkSentinel", 32.f, SquadRole::Anchor, 2.5f, 220.f, 8.f, 4.f,
										 AttackTokenKind::Heavy, .5f, true, 102u );
			if ( !sentinel )
				return Made::failure( sentinel.error() );
			// The systems it gathers read their own configs; this page's is the builder's.
			engine::core::ConfigRegistry registry;
			auto bundle = AiRuntimeBundleConfig::loadAllFromRegistry( registry );
			if ( !bundle )
				throw std::runtime_error( bundle.error().format() );
			AiRuntimeBundleConfig configs = bundle.value();
			configs.builder = config;
			auto made = std::make_unique<Patrol>( configs );
			AiRuntimeWorld& world = made->world;
			const auto scoutId = world.registerArchetype( scout.value() );
			const auto sentinelId = world.registerArchetype( sentinel.value() );
			if ( !scoutId )
				return Made::failure( scoutId.error() );
			if ( !sentinelId )
				return Made::failure( sentinelId.error() );
			made->scout = world.spawnAgent( scoutId.value(), V3{ 0.f, 0.f, 0.f }, V3{ 1.f, 0.f, 0.f }, 1u );
			made->sentinel = world.spawnAgent( sentinelId.value(), V3{ 0.f, 3.f, 0.f }, V3{ 1.f, 0.f, 0.f }, 1u );
			if ( !made->scout || !made->sentinel )
				throw std::runtime_error( "The world has no room for two agents" );
			made->intruder = world.perception().addTarget(
				PerceptionTarget{ 777u, V3{ 30.f, 1.f, 1.6f }, V3{ 0.f, 0.f, 0.f }, 1.f, 0u, false, true } );
			world.tactical().coverGraph().addSegment( CoverSegment::make( 50u, V3{ 4.f, -2.f, 0.f }, V3{ 4.f, 2.f, 0.f },
																		  V3{ 1.f, 0.f, 0.f }, 1.8f, 1.f, CoverHeight::High,
																		  LeanSide::Both, 500u, 0u, true, true ) );
			return Made::success( std::move( made ) );
		} )
		.step( []( Patrol& patrol, const Intruder& in, float dt ) {
			patrol.world.perception().setTargetState( patrol.intruder, in.posM, in.velMps, in.crouched, in.visibilityScale );
			AiWorldTickParams params;
			params.eventBus = &patrol.bus;
			params.simTimeNs = engine::events::SimTimeNs( patrol.seconds * 1e9 );
			params.htnWorldState = &patrol.facts;
			params.maxThreads = 1u;
			patrol.world.tick( dt, float( patrol.seconds ), params );
			patrol.bus.flush();
			patrol.seconds += dt;
		} )
		.answer( []( const Patrol& patrol, const Intruder& in ) {
			const AiRuntimeWorld& world = patrol.world;
			Runtime out;
			const Agent scout = agentOf( world, patrol.scout ), sentinel = agentOf( world, patrol.sentinel );
			out.scoutAlert = scout.alertState;
			out.sentinelAlert = sentinel.alertState;
			out.scoutAwareness01 = scout.awareness01;
			out.sentinelAwareness01 = sentinel.awareness01;
			out.scoutRole = scout.role;
			out.sentinelRole = sentinel.role;
			if ( const SquadStateInfo* squad = world.squads().getSquad( 1u ) )
				out.maneuver = squad->maneuver;
			out.scoutSeesTargetFact = patrol.facts.containsExact<2u>( PerceptionHtnRelations{}.seesTarget, patrol.scout.agentId, 777u );
			// Where the scout's own archetype would stand against the intruder, as the world asks it.
			TacticalQueryScratch scratch;
			scratch.reserve( world.tactical().config().maxCandidates );
			const TacticalQueryResult cover =
				world.tactical().evaluateInto( world.makeTacticalQueryForAgent( patrol.scout, in.posM, V3{ -1.f, 0.f, 0.f } ), scratch, 1u );
			if ( cover.valid ) {
				out.scoutCoverChoice = cover.best().coverId;
				out.scoutCoverScore = cover.best().totalScore;
			}
			const AiMemoryReport memory = world.memoryReport();
			out.bytesPerAgentTotal = memory.bytesPerAgentTotal;
			out.totalRuntimeBytes = memory.totalRuntimeBytes;
			out.agents = { scout, sentinel };
			return out;
		} )
		// Somebody walks in from thirty metres, stops at ten in front of the scout for a while, then crouches and
		// backs away.
		.over( "posM.x", { { 0., 30. }, { 8., 10. }, { 16., 10. }, { 24., 34. } } )
		.over( "velMps.x", { { 0., -2.5 }, { 8., -2.5 }, { 8., 0. }, { 16., 0. }, { 16., 3. }, { 24., 3. }, { 24., 0. } } )
		.over( "crouched", { { 0., 0. }, { 16., 0. }, { 16., 1. } } )
		.during( 30., 20. );
} };

} // namespace
