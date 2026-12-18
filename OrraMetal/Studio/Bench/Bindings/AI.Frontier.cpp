// AI, frontier: what guards say to each other and when an alarm cuts them off, and a campaign that learns what
// works against the player.

#include "Studio/Bench/Bind.hpp"
#include "Engine/AI/Frontier/EmergentDialogueAndCampaignAdaptation.hpp"

#include <array>
#include <memory>
#include <span>
#include <vector>

using namespace engine::ai::frontier;
namespace fx = engine::fx;
namespace facts = engine::ai::frontier::dialogue_facts;

namespace {

using Config = EmergentDialogueAndCampaignAdaptationConfig;

// --- Dialogue ----------------------------------------------------------------------------------------

constexpr ConceptId gossip = hashConcept( "AmbientGossip" ), gossipTurn2 = hashConcept( "GossipTurn2" ),
					gossipTurn3 = hashConcept( "GossipTurn3" ), combatAlert = hashConcept( "CombatAlert" ),
					resumeAfterAlert = hashConcept( "ResumeAfterAlert" );
// Three guards of one faction, as in the engine's test.
constexpr std::array<uint32_t, 3> guards{ 101, 102, 103 };
constexpr uint32_t faction = 2;

// The night as the guards know it, and what happens to them: they fall to talking, and an alarm is raised.
struct Night {
	float rainIntensity01 = .85f, combatAlertLevel01 = 0.f, trust01 = .82f, exertion01 = .2f;
	bool chatter = false, alarm = false;
};

struct Watch {
	EmergentDialogueSystem dialogue;
	uint32_t conversation = 0;
	bool chatterBefore = false, alarmBefore = false;
	DialogueEvent lastLine{};
	std::vector<DialogueEvent> transcript;

	explicit Watch( const EmergentDialogueConfig& config ) : dialogue( config ) {}

	void heard( const DialogueEvent& event ) {
		transcript.push_back( event );
		if ( event.kind == DialogueEventKind::LineStarted || event.kind == DialogueEventKind::ConversationResumed )
			lastLine = event;
	}
	void tell( const Night& in ) {
		(void)dialogue.setWorldFact( facts::kRainIntensity, FactValue::fromFloat( in.rainIntensity01 ) );
		(void)dialogue.setWorldFact( facts::kCombatAlertLevel, FactValue::fromFloat( in.combatAlertLevel01 ) );
		for ( const uint32_t guard : guards ) {
			(void)dialogue.setSpeakerFact( guard, facts::kFactionId, FactValue::fromEnum( faction ) );
			(void)dialogue.setSpeakerFact( guard, facts::kTrustScore, FactValue::fromFloat( in.trust01 ) );
			(void)dialogue.setSpeakerFact( guard, facts::kExertionLevel, FactValue::fromFloat( in.exertion01 ) );
		}
	}
};

struct Overheard {
	ConversationState state{};
	uint32_t conversationId = 0;
	DialogueEvent lastLine{};
	// What the first guard would say if asked for gossip now: cooldowns move it off the best line for a while.
	DialogueQueryResult gossipNow{};
	std::vector<DialogueEvent> transcript;
	DialogueMemoryFootprint memory{};
};

struct Line {
	uint32_t ruleId = 0, responseLineId = 0;
	ConceptId conceptId = kInvalidConceptId;
	uint8_t priority = 20;
	float speakerCooldownSec = -1.f, globalCooldownSec = -1.f, lineDurationSec = 2.f;
	ConceptId followupConceptId = kInvalidConceptId, resumeConceptId = kInvalidConceptId;
};

void add( EmergentDialogueSystem& dialogue, const Line& line, std::span<const FactCriterion> criteria ) {
	DialogueRuleDesc rule;
	rule.ruleId = line.ruleId;
	rule.conceptId = line.conceptId;
	rule.responseLineId = line.responseLineId;
	rule.priority = line.priority;
	rule.speakerCooldownSec = line.speakerCooldownSec;
	rule.globalCooldownSec = line.globalCooldownSec;
	rule.lineDurationSec = line.lineDurationSec;
	rule.followupConceptId = line.followupConceptId;
	rule.resumeConceptId = line.resumeConceptId;
	rule.criteria = criteria;
	(void)dialogue.addRule( rule );
}

// The engine's test: a generic line and a rainy, trusting one for the same concept, two replies, a combat alert
// that outranks them all, a line for taking it up again, and 120 lines for other factions and hours.
void teach( EmergentDialogueSystem& dialogue ) {
	using C = FactCriterion;
	const auto fromFaction = C::eq( facts::kFactionId, FactValue::fromEnum( faction ) );
	const std::array generic{ fromFaction };
	add( dialogue, { 1001, 5001, gossip, 20, 10.f, 2.f, 1.5f, gossipTurn2, resumeAfterAlert }, generic );
	const std::array rainyAndTrusting{ C::ge( facts::kRainIntensity, FactValue::fromFloat( .6f ) ), fromFaction,
									   C::ge( facts::kTrustScore, FactValue::fromFloat( .7f ) ) };
	add( dialogue, { 1002, 5002, gossip, 20, 12.f, 4.f, 1.6f, gossipTurn2, resumeAfterAlert }, rainyAndTrusting );
	const std::array reply{ C::ge( facts::kRainIntensity, FactValue::fromFloat( .6f ) ), fromFaction,
							C::eq( facts::kTurnIndex, FactValue::fromInt( 1 ) ) };
	add( dialogue, { 1003, 5003, gossipTurn2, 20, 8.f, 1.f, 1.4f, gossipTurn3, resumeAfterAlert }, reply );
	const std::array closing{ C::ge( facts::kTrustScore, FactValue::fromFloat( .65f ) ),
							  C::eq( facts::kTurnIndex, FactValue::fromInt( 2 ) ),
							  C::range( facts::kExertionLevel, FactValue::fromFloat( 0.f ), FactValue::fromFloat( .5f ) ) };
	add( dialogue, { 1004, 5004, gossipTurn3, 20, 8.f, 1.f, 1.2f }, closing );
	const std::array alert{ C::ge( facts::kCombatAlertLevel, FactValue::fromFloat( .8f ), 2 ) };
	add( dialogue, { 2001, 9001, combatAlert, 220, 2.f, .5f, 1.5f }, alert );
	const std::array resume{ C::eq( facts::kWasInterrupted, FactValue::fromBool( true ) ),
							 C::le( facts::kCombatAlertLevel, FactValue::fromFloat( .2f ) ) };
	add( dialogue, { 3001, 7001, resumeAfterAlert, 30, 4.f, 1.f, 1.2f }, resume );
	for ( uint32_t i = 0; i < 120; ++i ) {
		const std::array other{ C::eq( facts::kFactionId, FactValue::fromEnum( 10 + i % 12 ) ),
								C::range( facts::kTimeOfDayHour, FactValue::fromFloat( float( i % 24 ) ),
										  FactValue::fromFloat( float( i % 24 + 1 ) ) ) };
		add( dialogue, { 4000 + i, 8000 + i, i % 2 == 0 ? gossip : hashConcept( "BackgroundBark" ), 15 }, other );
	}
	dialogue.compileRuleIndex();
}

// --- Campaign ----------------------------------------------------------------------------------------

constexpr uint32_t stealth = uint32_t( EncounterContext::Stealth );

// How well each doctrine does against the way the player plays now, and whether the player lost the encounter.
// A doctrine beyond these six (when the config asks for more) does nothing against the player.
struct Player {
	float flank01 = .34f, ambush01 = .30f, rangedSuppression01 = .26f, shieldWall01 = .22f, fireFlush01 = .90f,
		  retreatRegroup01 = .20f;
	bool playerDefeated = false;
};

struct Campaign {
	uint32_t seed = 0x2030BA4D;
	bool tamperSave = false;
};

struct Director {
	CampaignAdaptationDirector director;

	Director( const CampaignAdaptationConfig& config, uint64_t seed ) : director( config, seed ) {}
};

struct Choice {
	TacticalDoctrine tactic{};
	float sampledScore = 0.f, posteriorMean = 0.f, windowDominanceBefore = 0.f, outcome01 = 0.f;
	bool wasExploration = false, wasDominanceClamped = false, wasAntiFrustrationMercy = false;
};

// Each doctrine's share of the recent window of encounters, which the dominance ceiling holds down.
struct Standing {
	float flankShare = 0.f, ambushShare = 0.f, rangedSuppressionShare = 0.f, shieldWallShare = 0.f, fireFlushShare = 0.f,
		  retreatRegroupShare = 0.f;
	uint32_t playerLossStreak = 0;
	uint64_t totalEncounters = 0;
};

struct Arm {
	TacticalDoctrine tactic{};
	float betaMean = 0.f, gaussMean = 0.f, gaussPrecision = 0.f, effectivePulls = 0.f, recentRewardEma = 0.f;
	uint32_t totalPulls = 0;
};

struct Saved {
	size_t bytes = 0;
	bool restoredExactly = false;
};

const orra::bench::Bound frontier{ []( orra::bench::Bindings& bind ) {
	constexpr const char* header = "OrraMetal/Engine/AI/Frontier/EmergentDialogueAndCampaignAdaptation.hpp";

	bind.at( header, "Fact-matched barks, turn-taking, preemption and resumption" )
		.config<Config>()
		.input<Night>()
		.limit( "rainIntensity01", 0., 1. )
		.limit( "combatAlertLevel01", 0., 1. )
		.limit( "trust01", 0., 1. )
		.limit( "exertion01", 0., 1. )
		.make( []( const Config& config, const Night& in ) {
			auto made = std::make_unique<Watch>( config.dialogue );
			teach( made->dialogue );
			made->tell( in );
			return made;
		} )
		.step( []( Watch& watch, const Night& in, const orra::bench::Moment& moment ) {
			const float now = float( moment.seconds );
			EmergentDialogueSystem& dialogue = watch.dialogue;
			watch.tell( in );
			std::array<DialogueEvent, 16> events{};
			if ( in.chatter && !watch.chatterBefore ) {
				DialogueEvent first{};
				if ( const uint32_t id = dialogue.startConversation( guards, gossip, now, 3, {}, &first ); id != 0 ) {
					watch.conversation = id;
					watch.heard( first );
				}
			}
			if ( in.alarm && !watch.alarmBefore ) {
				const uint32_t count = dialogue.submitUtteranceWithPreemption( guards[0], combatAlert, now, {}, events );
				for ( uint32_t i = 0; i < count; ++i )
					watch.heard( events[i] );
			}
			if ( dialogue.conversationState( watch.conversation ) == ConversationState::Interrupted ) {
				DialogueEvent resumed{};
				if ( dialogue.tryResumeInterrupted( watch.conversation, now, {}, &resumed ) )
					watch.heard( resumed );
			}
			const uint32_t count = dialogue.stepConversations( now, {}, events );
			for ( uint32_t i = 0; i < count; ++i )
				watch.heard( events[i] );
			watch.chatterBefore = in.chatter;
			watch.alarmBefore = in.alarm;
		} )
		.answer( []( const Watch& watch, const orra::bench::Moment& moment ) {
			return Overheard{ watch.dialogue.conversationState( watch.conversation ),
							  watch.conversation,
							  watch.lastLine,
							  watch.dialogue.queryBestRule( gossip, guards[0], float( moment.seconds ) ),
							  watch.transcript,
							  watch.dialogue.memoryFootprint() };
		} )
		// Talk at one second runs its three turns. Talk again at fourteen is cut off by an alarm; the alert dies down
		// at seventeen and the first guard takes it up again.
		.over( "chatter", { { 0., 0. }, { 1., 1. }, { 1.5, 0. }, { 14., 1. }, { 14.5, 0. } } )
		.over( "alarm", { { 0., 0. }, { 14.8, 1. }, { 15.3, 0. } } )
		.over( "combatAlertLevel01", { { 14.8, 0. }, { 14.8, .95 }, { 17., .95 }, { 17., .05 } } )
		.during( 22., 20. );

	bind.at( header, "Thompson-sampled tactic adaptation under fun guardrails", "Campaign" )
		.config<Config>()
		.input<Player>()
		.input<Campaign>()
		.limit( "flank01", 0., 1. )
		.limit( "ambush01", 0., 1. )
		.limit( "rangedSuppression01", 0., 1. )
		.limit( "shieldWall01", 0., 1. )
		.limit( "fireFlush01", 0., 1. )
		.limit( "retreatRegroup01", 0., 1. )
		.make( []( const Config& config, const Campaign& in ) {
			return std::make_unique<Director>( config.campaignDirector, in.seed );
		} )
		// One step is one encounter: the director picks, and the encounter ends as the player's style decides.
		.step( []( Director& made, const Player& in ) {
			const TacticSelectionDecision decision = made.director.selectTactic( stealth );
			const std::array<float, 6> against{ in.flank01,	   in.ambush01,	   in.rangedSuppression01,
												in.shieldWall01, in.fireFlush01, in.retreatRegroup01 };
			const float outcome = decision.tacticId < against.size() ? against[decision.tacticId] : 0.f;
			made.director.recordOutcome( stealth, decision.tacticId, outcome, in.playerDefeated );
			return Choice{ TacticalDoctrine( decision.tacticId ),
						   decision.sampledScore,
						   decision.posteriorMean,
						   decision.windowDominanceBefore,
						   outcome,
						   decision.wasExploration,
						   decision.wasDominanceClamped,
						   decision.wasAntiFrustrationMercy };
		} )
		.answer( []( const Director& made ) {
			const CampaignAdaptationDirector& director = made.director;
			const auto share = [&]( TacticalDoctrine tactic ) { return director.windowSelectionShare( stealth, uint32_t( tactic ) ); };
			return Standing{ share( TacticalDoctrine::Flank ),
							 share( TacticalDoctrine::Ambush ),
							 share( TacticalDoctrine::RangedSuppression ),
							 share( TacticalDoctrine::ShieldWall ),
							 share( TacticalDoctrine::FireFlush ),
							 share( TacticalDoctrine::RetreatRegroup ),
							 director.playerLossStreak(),
							 director.totalEncounters() };
		} )
		.answer( "arms", []( const Director& made ) {
			std::vector<Arm> out;
			for ( uint32_t tactic = 0; tactic < made.director.numTactics(); ++tactic ) {
				const BanditArmPosterior& arm = made.director.arm( stealth, tactic );
				out.push_back( { TacticalDoctrine( tactic ), arm.betaMean(), arm.gaussMean, arm.gaussPrecision,
								 arm.effectivePulls, arm.recentRewardEma, arm.totalPulls } );
			}
			return out;
		} )
		// The director saved and read back into a fresh one, as a save game would; a flipped bit is refused.
		.answer( "save", []( const Director& made, const Campaign& in, const Config& config ) {
			using Restored = fx::Result<Saved, CampaignSerializationError>;
			std::vector<uint8_t> bytes( made.director.serializedByteSize() );
			if ( const auto written = made.director.serializeToBuffer( bytes ); !written )
				return Restored::failure( written.error() );
			if ( in.tamperSave )
				bytes[bytes.size() / 2] ^= 1;
			CampaignAdaptationDirector restored( config.campaignDirector );
			if ( const auto read = restored.deserializeFromBuffer( bytes ); !read )
				return Restored::failure( read.error() );
			return Restored::success( Saved{ bytes.size(), restored.stateDigest() == made.director.stateDigest() } );
		} )
		// Two hundred encounters against a player who sneaks, whom fire flushes out; then the player rushes, and a
		// shield wall holds. Five defeats in a row from the hundredth.
		.over( "fireFlush01", { { 200., .90 }, { 200., .16 } } )
		.over( "shieldWall01", { { 200., .22 }, { 200., .92 } } )
		.over( "flank01", { { 200., .34 }, { 200., .30 } } )
		.over( "ambush01", { { 200., .30 }, { 200., .24 } } )
		.over( "rangedSuppression01", { { 200., .26 }, { 200., .28 } } )
		.over( "retreatRegroup01", { { 200., .20 }, { 200., .25 } } )
		.over( "playerDefeated", { { 0., 0. }, { 100., 1. }, { 105., 0. } } )
		.during( 350., 1. );
} };

} // namespace
