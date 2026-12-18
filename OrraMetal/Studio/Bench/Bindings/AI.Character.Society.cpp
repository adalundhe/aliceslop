// AI, characters among others: what they believe, whom they care for and how they carry themselves.

#include "Studio/Bench/Bind.hpp"
#include "Engine/AI/Character/BeliefAndTheoryOfMind.hpp"
#include "Engine/AI/Character/MicroBehaviorsAndPresence.hpp"
#include "Engine/AI/Character/RelationshipsAndNemesis.hpp"

#include <array>
#include <span>
#include <vector>

using namespace engine::ai::character;

namespace {

// --- Belief ------------------------------------------------------------------------------------------

// Something is noticed when the confidence in it rises from nothing.
struct Clue {
	BeliefFactKind clue = BeliefFactKind::ExtinguishedLight;
	BeliefProvenance provenance = BeliefProvenance::SawDirectly;
	float confidence01 = 0.f;
	simd_float3 cluePosCm{ 80.f, 0.f, 0.f };
};

// The other half of the patrol.
struct Buddy {
	bool buddyChecksIn = true;
	simd_float3 buddyPosCm{ 600.f, 150.f, 0.f };
};

struct Guard {
	BeliefAndTheoryOfMindWorld world;
	uint32_t slot = 0, buddy = 0;
	float before01 = 0.f, nowSec = 0.f;
	InvestigationTask task{};

	explicit Guard( const BeliefAndTheoryOfMindConfig& config ) : world( config ) {}
};

struct Believed {
	BeliefFactKind factKind{};
	BeliefProvenance provenance{};
	float confidence01 = 0.f;
	uint16_t uncertaintyCm = 0;
	uint32_t distortionHops = 0;
	simd_float3 posCm{};
};

[[nodiscard]] Believed believed( const SubjectiveBelief& belief ) {
	return { belief.factKind, belief.provenance, belief.confidence01.value(), belief.uncertaintyCm, belief.distortionHops,
			 { belief.posX, belief.posY, belief.posZ } };
}

// What the guard will do about it, and how sure they are of each of the things they go by.
struct Investigation {
	InvestigationTaskKind kind{};
	BeliefFactKind triggerFact{};
	float urgency01 = 0.f;
	simd_float3 targetPosCm{}, buddyPosCm{};
	float lightConfidence01 = 0.f, tracksConfidence01 = 0.f, missingAllyConfidence01 = 0.f;
	std::vector<Believed> beliefs;
};

struct Rumour {
	BeliefFactKind factKind = BeliefFactKind::ExtinguishedLight;
	BeliefProvenance provenance = BeliefProvenance::HeardCue;
	float confidence01 = .48f;
	simd_float3 posCm{ 250.f, 50.f, 0.f };
	uint32_t hearers = 1;
	float spacingCm = 400.f, paranoiaBias = .2f, skepticismBias = .2f;
};

struct Heard {
	RelayOutcome outcome{};
	Believed belief{};
};

struct Relayed {
	// What the last who was told made of it.
	RelayOutcome outcome{};
	float confidence01 = 0.f;
	uint16_t uncertaintyCm = 0;
	std::vector<Heard> hearers;
};

struct Watched {
	float targetYawDeg = 0.f, distanceCm = 800.f;
	bool isOccluded = false, observerPreviouslySpotted = false, observerRetreating = false;
};

struct Reading {
	float targetAwarenessOfMe01 = 0.f, angleFromTargetForwardDeg = 0.f;
	bool hasLineOfSightToMe = false, targetFacingMe = false;
	bool myPositionCompromised = false, targetUnawareOfMe = false, waitUntilTargetTurnsAway = false, fakeRetreatViable = false;
};

// --- Bonds -------------------------------------------------------------------------------------------

enum class Fallen { Nobody, Captain, Mentor };

struct Loss {
	Fallen fallen = Fallen::Nobody;
};

// The one under the captain. The others are the engine test's: a steady subordinate, the captain's rival, the
// mentor's brave pupil and the mentor's timid sibling.
struct Subordinate {
	float discipline01 = .25f, bravery01 = .30f, loyalty01 = .40f;
	float affinity = .45f, respect = .75f;
};

struct Squad {
	RelationshipsAndNemesisWorld world;
	Fallen before = Fallen::Nobody;
	uint32_t subordinate = 0, steady = 0, rival = 0, pupil = 0, sibling = 0;
	std::vector<TragedyOutcome> outcomes;

	explicit Squad( const RelationshipsAndNemesisConfig& config ) : world( config ) {}
};

constexpr uint32_t captainId = 300, mentorId = 400, killerId = 999;

struct Survivor {
	EmotionalReaction reaction{};
	float moraleDelta = 0.f, responseTimerSec = 0.f, grudgeAgainstKiller = 0.f;
	uint32_t commandRank = 0;
};

struct Survivors {
	Survivor subordinate, steady, rival, pupil, sibling;
	std::vector<TragedyOutcome> outcomes;
};

[[nodiscard]] Survivor survivorOf( const Squad& squad, uint32_t slot ) {
	const auto& agent = squad.world.agent( slot );
	const DyadicBond* grudge = squad.world.findBond( slot, killerId );
	return { agent.reaction, agent.moraleDelta.value(), agent.responseTimerSec, grudge ? grudge->grudge.value() : 0.f,
			 agent.commandRank };
}

// --- Nemesis -----------------------------------------------------------------------------------------

struct Encounter {
	EncounterScarKind kind = EncounterScarKind::ParriedOut;
	float severity01 = .85f;
};

struct Career {
	uint32_t fought = 2;
	Encounter encounters[6] = { { EncounterScarKind::BurnedByFire, .9f },	 { EncounterScarKind::ParriedOut, .85f },
								{ EncounterScarKind::AmbushedFromAbove, .7f }, { EncounterScarKind::DefeatedPlayer, 1.f },
								{ EncounterScarKind::SparedMercifully, 1.f },  { EncounterScarKind::Poisoned, .6f } };
};

struct Remembered {
	EncounterScarKind scarKind{};
	uint32_t encounterId = 0;
	float numericValue = 0.f;
};

struct Nemesis {
	uint16_t nemesisRank = 0;
	uint32_t encountersSurvived = 0, playerDefeatsCount = 0;
	float grudgeIntensity01 = 0.f, respectIntensity01 = 0.f;
	bool antiParryDelay = false, fireproofCloak = false, skylineVigilance = false, weaponTether = false;
	bool antidoteVial = false, packEscort = false, grudgeEnrage = false, respectfulDuelist = false;
	uint64_t serializedBytes = 0;
	std::vector<Remembered> dialogueMemory;
};

// --- Presence ----------------------------------------------------------------------------------------

struct Presence {
	MicroBehaviorsAndPresenceWorld world;
	uint32_t slot = 0;

	explicit Presence( const MicroBehaviorsAndPresenceConfig& config ) : world( config ) {
		slot = world.registerNpc( 500 );
	}
};

struct Bearing {
	float selfYawDeg = 0.f;
};

// MicroBehaviorContext with its flags by name.
struct Condition {
	float ambientTempK = 290.15f, rainIntensity01 = 0.f, fatigue01 = 0.f, alertLevel01 = .2f;
	float personalityVolatility01 = .7f;
	bool injuredLegOrKnee = false, nearWall = false, footprintsNearby = false, armed = true, overheadVantage = false;
	uint8_t movementState = 0;
};

struct Fidget {
	MicroBehaviorCue activeCue{}, emittedCue{};
	uint32_t activePriority = 0;
	bool interruptedPrevious = false;
};

const orra::bench::Bound society{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/AI/Character/BeliefAndTheoryOfMind.hpp", "Clue deduction, missing-ally roll-call and search" )
		.config<BeliefAndTheoryOfMindConfig>()
		.input<Clue>()
		.input<Buddy>()
		.make( []( const BeliefAndTheoryOfMindConfig& config, const Buddy& in ) {
			Guard made( config );
			made.slot = made.world.registerNpc( { 201, 202, { 100.f, 100.f, 0.f }, 0.f, .2f, .2f, 0.f } );
			made.buddy = made.world.registerNpc(
				{ 202, 201, { in.buddyPosCm.x, in.buddyPosCm.y, in.buddyPosCm.z }, 0.f, .2f, .2f, 0.f } );
			return made;
		} )
		.step( []( Guard& guard, const Clue& clue, const Buddy& buddy, const orra::bench::Moment& at, float dt ) {
			guard.nowSec = float( at.seconds );
			guard.world.updateNpcTransform( guard.buddy, { buddy.buddyPosCm.x, buddy.buddyPosCm.y, buddy.buddyPosCm.z }, 0.f );
			if ( buddy.buddyChecksIn )
				guard.world.recordBuddyCheckIn( guard.slot, guard.nowSec );
			if ( clue.confidence01 > 0.f && guard.before01 <= 0.f )
				guard.world.recordBelief( guard.slot, 900u + uint32_t( clue.clue ), clue.clue, clue.provenance,
										  { clue.cluePosCm.x, clue.cluePosCm.y, clue.cluePosCm.z }, clue.confidence01,
										  guard.nowSec );
			guard.before01 = clue.confidence01;
			guard.task = guard.world.evaluateDeductionsForAgent( guard.slot, guard.nowSec, dt );
		} )
		.answer( []( const Guard& guard, const Buddy& buddy ) {
			const auto sure = [&]( uint32_t subject, BeliefFactKind kind ) {
				const SubjectiveBelief* belief = guard.world.findBelief( guard.slot, subject, kind );
				return belief ? belief->confidence01.value() : 0.f;
			};
			const InvestigationTask& task = guard.task;
			Investigation out{ task.kind,
							   task.triggerFact,
							   task.urgency01,
							   { task.targetX, task.targetY, task.targetZ },
							   buddy.buddyPosCm,
							   sure( 900u + uint32_t( BeliefFactKind::ExtinguishedLight ), BeliefFactKind::ExtinguishedLight ),
							   sure( 900u + uint32_t( BeliefFactKind::BloodOrTracks ), BeliefFactKind::BloodOrTracks ),
							   sure( 202, BeliefFactKind::MissingAlly ),
							   {} };
			const SubjectiveBeliefBank bank = guard.world.exportBeliefBank( guard.slot );
			for ( uint32_t i = 0; i < bank.size(); ++i )
				out.beliefs.push_back( believed( bank.at( i ) ) );
			return out;
		} )
		// A torch goes out. The other guard is last heard of at ten seconds and walks away. Then there are tracks.
		.over( "clue", { { 0., double( BeliefFactKind::ExtinguishedLight ) }, { 25., double( BeliefFactKind::BloodOrTracks ) } } )
		.over( "confidence01", { { 3., 0. }, { 3., .8 }, { 4., .8 }, { 4., 0. }, { 40., 0. }, { 40., .8 }, { 41., .8 }, { 41., 0. } } )
		.over( "buddyChecksIn", { { 0., 1. }, { 10., 0. }, { 48., 1. } } )
		.over( "buddyPosCm.x", { { 10., 600. }, { 45., 4000. } } )
		.during( 60., 10. );

	bind.at( "OrraMetal/Engine/AI/Character/BeliefAndTheoryOfMind.hpp", "Rumour distortion, skepticism and paranoia", "Rumour" )
		.config<BeliefAndTheoryOfMindConfig>()
		.input<Rumour>()
		.limit( "hearers", 1, 12 )
		.limit( "paranoiaBias", 0., 1. )
		.limit( "skepticismBias", 0., 1. )
		.limit( "spacingCm", 0., 3000. )
		.answer( []( const BeliefAndTheoryOfMindConfig& config, const Rumour& in ) {
			BeliefAndTheoryOfMindConfig small = config;
			small.maxNpcs = 16;
			BeliefAndTheoryOfMindWorld world( small );
			for ( uint32_t i = 0; i <= in.hearers; ++i )
				(void)world.registerNpc(
					{ 101 + i, 0, { float( i ) * in.spacingCm, 0.f, 0.f }, 0.f, in.paranoiaBias, in.skepticismBias, 0.f } );
			world.recordBelief( 0, 888, in.factKind, in.provenance, { in.posCm.x, in.posCm.y, in.posCm.z }, in.confidence01, 10.f );
			Relayed out;
			BeliefFactKind told = in.factKind;
			for ( uint32_t i = 0; i < in.hearers; ++i ) {
				const RelayResult relay = world.relayBeliefToAlly( i, i + 1, 888, told, 11.f + float( i ) );
				const SubjectiveBelief& belief = relay.transmittedBelief;
				out.hearers.push_back( { relay.outcome, believed( belief ) } );
				out.outcome = relay.outcome;
				out.confidence01 = belief.confidence01.value();
				out.uncertaintyCm = belief.uncertaintyCm;
				if ( relay.outcome != RelayOutcome::Accepted && relay.outcome != RelayOutcome::EscalatedByParanoia )
					break;
				told = belief.factKind;
			}
			return out;
		} )
		.sweep( "skepticismBias", 0., 1. );

	bind.at( "OrraMetal/Engine/AI/Character/BeliefAndTheoryOfMind.hpp", "What a target knows of its observer", "Theory of mind" )
		.config<BeliefAndTheoryOfMindConfig>()
		.input<Watched>()
		.limit( "targetYawDeg", -180., 180. )
		.limit( "distanceCm", 0., 5000. )
		.answer( []( const BeliefAndTheoryOfMindConfig& config, const Watched& in ) {
			BeliefAndTheoryOfMindConfig small = config;
			small.maxNpcs = 1;
			const BeliefAndTheoryOfMindWorld world( small );
			TargetKnowledgeQuery query;
			query.observerEntityId = 101;
			query.targetEntityId = 999;
			query.observerPosCm = { in.distanceCm, 0.f, 0.f };
			const float yaw = in.targetYawDeg * kBeliefDegToRad;
			query.targetForwardDir = { std::cos( yaw ), std::sin( yaw ), 0.f };
			query.isOccluded = in.isOccluded;
			query.observerPreviouslySpotted = in.observerPreviouslySpotted;
			query.observerRetreating = in.observerRetreating;
			const TargetKnowledgeEstimate out = world.estimateTargetKnowledge( query );
			return Reading{ out.targetAwarenessOfMe01,
							out.angleFromTargetForwardDeg,
							out.hasLineOfSightToMe != 0,
							out.targetFacingMe != 0,
							out.hasTag( tom_tags::kMyPositionCompromised ),
							out.hasTag( tom_tags::kTargetUnawareOfMe ),
							out.hasTag( tom_tags::kWaitUntilTargetTurnsAway ),
							out.hasTag( tom_tags::kFakeRetreatViable ) };
		} )
		.sweep( "targetYawDeg", 0., 180. );

	bind.at( "OrraMetal/Engine/AI/Character/RelationshipsAndNemesis.hpp", "Grief, vengeance and succession when somebody falls" )
		.config<RelationshipsAndNemesisConfig>()
		.input<Loss>()
		.input<Subordinate>()
		.limit( "affinity", -1., 1. )
		.limit( "respect", -1., 1. )
		.make( []( const RelationshipsAndNemesisConfig& config, const Subordinate& in ) {
			Squad made( config );
			auto& world = made.world;
			const auto bond = []( uint32_t to, float affinity, float respect, float debt, BondRoleTag role ) {
				DyadicBond out;
				out.otherEntityId = to;
				out.affinity = affinity;
				out.respect = respect;
				out.debt = debt;
				out.roleTag = role;
				return out;
			};
			(void)world.registerNpc( { captainId, 1, command_rank::kCaptain, .85f, .80f, .90f } );
			made.subordinate =
				world.registerNpc( { 301, 1, command_rank::kTrooper, in.discipline01, in.bravery01, in.loyalty01 } );
			made.steady = world.registerNpc( { 302, 1, command_rank::kTrooper, .82f, .70f, .85f } );
			made.rival = world.registerNpc( { 303, 1, command_rank::kTrooper, .78f, .85f, .55f } );
			(void)world.registerNpc( { mentorId, 3, command_rank::kTrooper, .90f, .90f, .90f } );
			made.pupil = world.registerNpc( { 401, 3, command_rank::kTrooper, .70f, .85f, .95f } );
			made.sibling = world.registerNpc( { 402, 3, command_rank::kTrooper, .40f, .20f, .80f } );
			world.setBond( made.subordinate, bond( captainId, in.affinity, in.respect, 0.f, BondRoleTag::Captain ) );
			world.setBond( made.steady, bond( captainId, .45f, .75f, 0.f, BondRoleTag::Captain ) );
			world.setBond( made.rival, bond( captainId, -.20f, .65f, 0.f, BondRoleTag::Rival ) );
			world.setBond( made.pupil, bond( mentorId, .90f, .95f, .60f, BondRoleTag::Mentor ) );
			world.setBond( made.sibling, bond( mentorId, .95f, 0.f, 0.f, BondRoleTag::Sibling ) );
			return made;
		} )
		.step( []( Squad& squad, const Loss& in, const orra::bench::Moment& at, float dt ) {
			if ( in.fallen != squad.before && in.fallen != Fallen::Nobody ) {
				std::array<TragedyOutcome, 8> outcomes{};
				const size_t count = squad.world.onEntityFallen( in.fallen == Fallen::Captain ? captainId : mentorId, killerId,
																 float( at.seconds ), outcomes );
				squad.outcomes.insert( squad.outcomes.end(), outcomes.begin(),
									   outcomes.begin() + std::ptrdiff_t( std::min( count, outcomes.size() ) ) );
			}
			squad.before = in.fallen;
			squad.world.stepBatch( dt, 1 );
		} )
		.answer( []( const Squad& squad ) {
			return Survivors{ survivorOf( squad, squad.subordinate ), survivorOf( squad, squad.steady ),
							  survivorOf( squad, squad.rival ),		  survivorOf( squad, squad.pupil ),
							  survivorOf( squad, squad.sibling ),	  squad.outcomes };
		} )
		.over( "fallen", { { 0., 0. }, { 2., double( Fallen::Captain ) }, { 12., double( Fallen::Mentor ) } } )
		.during( 45., 20. );

	bind.at( "OrraMetal/Engine/AI/Character/RelationshipsAndNemesis.hpp", "Nemesis rank, scars and counter-traits", "Nemesis" )
		.config<RelationshipsAndNemesisConfig>()
		.input<Career>()
		.limit( "fought", 0, 6 )
		.answer( []( const RelationshipsAndNemesisConfig& config, const Career& in ) {
			NemesisProfile profile( config.maxScarsPerNemesis );
			for ( uint32_t i = 0; i < in.fought; ++i ) {
				EncounterScar scar;
				scar.encounterId = 101 + i;
				scar.opponentEntityId = killerId;
				scar.timestampSec = 120.f * float( i + 1 );
				scar.kind = in.encounters[i].kind;
				scar.setSeverity01( in.encounters[i].severity01 );
				profile.recordEncounterScar( scar, config );
			}
			Nemesis out;
			out.nemesisRank = profile.nemesisRank;
			out.encountersSurvived = profile.encountersSurvived;
			out.playerDefeatsCount = profile.playerDefeatsCount;
			out.grudgeIntensity01 = profile.grudgeIntensity01;
			out.respectIntensity01 = profile.respectIntensity01;
			out.antiParryDelay = profile.hasTrait( nemesis_traits::kAntiParryDelay );
			out.fireproofCloak = profile.hasTrait( nemesis_traits::kFireproofCloak );
			out.skylineVigilance = profile.hasTrait( nemesis_traits::kSkylineVigilance );
			out.weaponTether = profile.hasTrait( nemesis_traits::kWeaponTether );
			out.antidoteVial = profile.hasTrait( nemesis_traits::kAntidoteVial );
			out.packEscort = profile.hasTrait( nemesis_traits::kPackEscort );
			out.grudgeEnrage = profile.hasTrait( nemesis_traits::kGrudgeEnrage );
			out.respectfulDuelist = profile.hasTrait( nemesis_traits::kRespectfulDuelist );
			out.serializedBytes = profile.serializedByteSize();
			std::array<DialogueMemoryFact, 24> facts{};
			const size_t count = profile.emitDialogueMemoryFacts( facts );
			for ( size_t i = 0; i < count; ++i )
				out.dialogueMemory.push_back( { facts[i].scarKind, facts[i].encounterId, facts[i].numericValue } );
			return out;
		} )
		.sweep( "fought", 0, 6 );

	bind.at( "OrraMetal/Engine/AI/Character/MicroBehaviorsAndPresence.hpp", "Eye, head and torso gaze, aversion and blinks" )
		.config<MicroBehaviorsAndPresenceConfig>()
		.input<GazeCandidate>( [] {
			GazeCandidate start;
			start.targetId = 901;
			return start;
		}() )
		.limit( "targetYawRelRad", -3.1416, 3.1416 )
		.limit( "targetPitchRad", -1.2, 1.2 )
		.make( []( const MicroBehaviorsAndPresenceConfig& config ) { return Presence( config ); } )
		.step( []( Presence& one, const GazeCandidate& in, float dt ) {
			return one.world.stepGaze( one.slot, std::span( &in, 1 ), dt );
		} )
		// Somebody to talk to at ten degrees for six seconds, then a threat at fifty-five to the other side.
		.over( "priority", { { 0., double( GazePriority::IdleScan ) },
							 { .5, double( GazePriority::SocialGlance ) },
							 { 6., double( GazePriority::ImmediateThreat ) },
							 { 9., double( GazePriority::IdleScan ) } } )
		.over( "isSocialFace", { { 0., 0. }, { .5, 1. }, { 6., 0. } } )
		.over( "targetYawRelRad", { { .5, 0. }, { .5, .1745 }, { 6., .1745 }, { 6., -.9599 }, { 9., -.9599 }, { 9., 0. } } )
		.over( "targetPitchRad", { { 6., 0. }, { 6., .14 }, { 9., .14 }, { 9., 0. } } )
		.during( 12., 100. );

	bind.at( "OrraMetal/Engine/AI/Character/MicroBehaviorsAndPresence.hpp", "Personal space, yielding and shoulder angle", "Proxemics" )
		.config<MicroBehaviorsAndPresenceConfig>()
		.input<ProxemicNeighbor>( [] {
			// The engine test's enforcer, who walks straight up.
			ProxemicNeighbor start;
			start.entityId = 602;
			start.posCm = { 130.f, 0.f };
			start.affinity = -.10f;
			start.fear = .85f;
			start.dominance = .75f;
			return start;
		}() )
		.input<Bearing>()
		.limit( "posCm", -1000., 1000. )
		.limit( "affinity", -1., 1. )
		.limit( "fear", 0., 1. )
		.limit( "dominance", -1., 1. )
		.answer( []( const MicroBehaviorsAndPresenceConfig& config, const ProxemicNeighbor& in, const Bearing& self ) {
			NpcPresenceState state;
			const float yaw = self.selfYawDeg * kPresenceDegToRad;
			return ProxemicsSolver::solve( state, { 0.f, 0.f }, { std::cos( yaw ), std::sin( yaw ) }, std::span( &in, 1 ),
										   config.proxemics );
		} )
		.sweep( "posCm.x", 5., 400. );

	bind.at( "OrraMetal/Engine/AI/Character/MicroBehaviorsAndPresence.hpp", "Fidgets by weather, injury and weariness", "Fidgets" )
		.config<MicroBehaviorsAndPresenceConfig>()
		.input<Condition>()
		.limit( "ambientTempK", 240., 320. )
		.names( "movementState", { "stationary", "walk", "combat or sprint" } )
		.make( []( const MicroBehaviorsAndPresenceConfig& config ) { return Presence( config ); } )
		.step( []( Presence& one, const Condition& in, float dt ) {
			MicroBehaviorContext context;
			context.ambientTempK = in.ambientTempK;
			context.rainIntensity01 = in.rainIntensity01;
			context.fatigue01 = in.fatigue01;
			context.alertLevel01 = in.alertLevel01;
			context.personalityVolatility01 = in.personalityVolatility01;
			context.injuryMask = in.injuredLegOrKnee ? injury_mask::kLegOrKnee : injury_mask::kNone;
			context.envFlags = uint8_t( ( in.nearWall ? presence_env_flags::kNearWall : 0 ) |
										( in.footprintsNearby ? presence_env_flags::kFootprintsNearby : 0 ) |
										( in.armed ? presence_env_flags::kArmed : 0 ) |
										( in.overheadVantage ? presence_env_flags::kOverheadVantage : 0 ) );
			context.movementState = in.movementState;
			const MicroBehaviorEmitResult out = one.world.stepMicroBehaviors( one.slot, context, dt );
			return Fidget{ out.activeCue, out.emittedCue, out.activePriority, out.interruptedPrevious };
		} )
		// A restless sentry: the cold comes at eight seconds, the rain at sixteen, and a bad knee at twenty-four.
		.over( "ambientTempK", { { 8., 290.15 }, { 8., 272.15 } } )
		.over( "rainIntensity01", { { 16., 0. }, { 16., .85 } } )
		.over( "injuredLegOrKnee", { { 0., 0. }, { 24., 1. } } )
		.over( "fatigue01", { { 0., .1 }, { 23., .7 } } )
		.during( 25., 20. );
} };

} // namespace
