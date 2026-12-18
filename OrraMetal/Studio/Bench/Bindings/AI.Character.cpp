// AI, characters: what somebody feels, how they fight for it and what their day is made of.

#include "Studio/Bench/Bind.hpp"
#include "Engine/AI/Character/CombatStyleAndMotorQuirks.hpp"
#include "Engine/AI/Character/DrivesAndSchedules.hpp"
#include "Engine/AI/Character/PersonalityAndEmotion.hpp"

#include <span>
#include <string_view>

using namespace engine::ai::character;

namespace {

// --- Emotion -----------------------------------------------------------------------------------------

struct Who {
	PersonalityArchetype archetype = PersonalityArchetype::NervousRookie;
	uint64_t npcSeed = 7;
};

// Something happens to them when its intensity rises from nothing.
struct Happening {
	AppraisalEventKind event = AppraisalEventKind::AmbushSurprised;
	float intensity01 = 0.f, proximityWeight01 = 1.f;
};

struct Feeling {
	PersonalityEmotionSystem system;
	uint32_t slot = 0;
	float before01 = 0.f;
	EmotionModulation modulation{};

	explicit Feeling( const PersonalityAndEmotionConfig& config ) : system( config ) {}
};

// The mood, and what it does to the one who has it.
struct Mood {
	DominantEmotion dominantEmotion{};
	float pleasure = 0.f, arousal = 0.f, dominance = 0.f, acuteStress = 0.f, chronicFatigueStress = 0.f;
	float aggressionBias = 0.f, retreatThreshold = 0.f, coverPriority = 0.f, riskTolerance = 0.f, helpAllyWeight = 0.f;
	float feintBias = 0.f, attackTempoScale = 0.f, guardTightness = 0.f, targetFixation01 = 0.f, postureOpenness = 0.f;
	float breathingDrive = 0.f;
	// The face, by the channels of the engine's facs_channel.
	float joy = 0.f, anger = 0.f, fear = 0.f, sadness = 0.f, surprise = 0.f, contempt = 0.f;
};

// --- Fighting style ----------------------------------------------------------------------------------

struct Fighter {
	CombatStyleArchetype archetype = CombatStyleArchetype::ArrogantDuelist;
	uint64_t fighterSeed = 0xD0E1001;
};

// One try at reacting: the same strain gives another latency at another tick.
struct Try {
	uint32_t sampleTick = 77;
};

struct Blow {
	DuelEventKind event = DuelEventKind::WasParried;
	float intensity01 = 0.f;
};

struct Duel {
	CombatStyleSystem system;
	float before01 = 0.f;
	CombatDecisionModulation decision{};

	explicit Duel( const CombatStyleAndMotorQuirksConfig& config ) : system( config ) {}
};

struct Momentum {
	float respectForOpponent = 0.f, tiltLevel = 0.f, guardAdjustment = 0.f, whiffRecoverySec = 0.f;
	bool humbled = false, enraged = false, outclassed = false;
};

// --- Drives and the day ------------------------------------------------------------------------------

// The working day of the engine test's blacksmith.
[[nodiscard]] DailySchedule blacksmith() {
	namespace tags = smart_object_tags;
	DailySchedule day;
	day.blocks = { { 0.f, 6.f, ActivityKind::Sleep, true, false, 0, tags::kBedRest, .80f },
				   { 6.f, 7.f, ActivityKind::Eat, true, false, 0, tags::kMessTable, .70f },
				   { 7.f, 12.f, ActivityKind::Work, false, true, 0, tags::kForgeAnvil, .75f },
				   { 12.f, 13.f, ActivityKind::Eat, true, false, 0, tags::kMessTable, .72f },
				   { 13.f, 18.f, ActivityKind::Work, false, true, 0, tags::kForgeAnvil, .75f },
				   { 18.f, 20.5f, ActivityKind::Socialize, true, false, 0, tags::kTavernHearth, .60f },
				   { 20.5f, 22.f, ActivityKind::Rest, true, false, 0, tags::kBedRest, .55f },
				   { 22.f, 24.f, ActivityKind::Sleep, true, false, 0, tags::kBedRest, .80f } };
	return day;
}

struct Day {
	float startTimeOfDayHours = 6.f, gameHoursPerRealSecond = .5f, threatLevel01 = 0.f;
};

struct Villager {
	DrivesAndSchedulesSystem system;
	ScheduleDecision decision{};

	explicit Villager( const DrivesAndSchedulesConfig& config ) : system( config ) {}
};

// The engine's drive_index, by name.
enum class Drive { Rest, Warmth, Sustenance, Duty, Social, Curiosity, Safety };

[[nodiscard]] std::string_view placeOf( uint32_t tag ) {
	namespace tags = smart_object_tags;
	return tag == tags::kShelterBrazier ? "shelter.brazier"
		   : tag == tags::kSafeRefuge	? "safety.refuge"
		   : tag == tags::kBedRest		? "home.bed"
		   : tag == tags::kMessTable	? "dining.table"
		   : tag == tags::kForgeAnvil	? "craft.forge"
		   : tag == tags::kTavernHearth ? "social.tavern"
										: "none";
}

struct Doing {
	float timeOfDayHours = 0.f;
	ActivityKind activeActivity{};
	InterruptionReason interruptReason{};
	std::string_view target;
	Drive mostUrgentDrive{};
	float mostUrgentDriveUrgency01 = 0.f, weatherDiscomfort01 = 0.f, interruptSeverity01 = 0.f;
	HomeostaticDrives drives{};
};

struct Away {
	float startTimeOfDayHours = 7.f, deltaHours = 8.5f, threatLevel01 = 0.f;
};

struct Return {
	ActivityKind activity{};
	HomeostaticDrives drives{};
};

struct Compared {
	Return caughtUp, stepped;
};

const orra::bench::Bound character{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/AI/Character/PersonalityAndEmotion.hpp", "Event appraisal, mood, stress and dominant emotion" )
		.config<PersonalityAndEmotionConfig>()
		.input<Who>()
		.input<Happening>()
		.make( []( const PersonalityAndEmotionConfig& config, const Who& in ) {
			Feeling made( config );
			made.slot = made.system.addSeededAgent( 1, in.archetype, in.npcSeed );
			return made;
		} )
		.step( []( Feeling& one, const Happening& in, float dt ) {
			if ( in.intensity01 > 0.f && one.before01 <= 0.f )
				(void)one.system.queueAppraisal( one.slot, { in.event, 0, 0, in.intensity01, in.proximityWeight01 } );
			one.before01 = in.intensity01;
			one.system.stepBatchParallel( dt, std::span( &one.modulation, 1 ), nullptr, 1 );
		} )
		.answer( []( const Feeling& one ) {
			const AffectiveState& state = one.system.state( one.slot );
			const EmotionModulation& to = one.modulation;
			const auto& face = to.facsEmotionWeights;
			return Mood{ state.dominantEmotion, state.pleasure, state.arousal, state.dominance, state.acuteStress,
						 state.chronicFatigueStress, to.aggressionBias, to.retreatThreshold, to.coverPriority,
						 to.riskTolerance, to.helpAllyWeight, to.feintBias, to.attackTempoScale, to.guardTightness,
						 to.targetFixation01, to.postureOpenness, to.breathingDrive, face[facs_channel::kJoy],
						 face[facs_channel::kAnger], face[facs_channel::kFear], face[facs_channel::kSadness],
						 face[facs_channel::kSurprise], face[facs_channel::kContempt] };
		} )
		// Ambushed, a friend killed, a blow turned aside, and somebody who comes to help.
		.over( "event", { { 0., double( AppraisalEventKind::AmbushSurprised ) },
						  { 4., double( AppraisalEventKind::AllyKilled ) },
						  { 12., double( AppraisalEventKind::ParryLanded ) },
						  { 20., double( AppraisalEventKind::HealedOrSaved ) } } )
		.over( "intensity01", { { 2., 0. }, { 2., 1. }, { 3., 1. }, { 3., 0. }, { 6., 0. }, { 6., 1. }, { 7., 1. }, { 7., 0. },
								{ 14., 0. }, { 14., 1. }, { 15., 1. }, { 15., 0. }, { 22., 0. }, { 22., 1. }, { 23., 1. },
								{ 23., 0. } } )
		.during( 40., 30. );

	bind.at( "OrraMetal/Engine/AI/Character/CombatStyleAndMotorQuirks.hpp", "Reaction latency and aim under strain" )
		.config<CombatStyleAndMotorQuirksConfig>()
		.input<Fighter>()
		.input<HumanMotorImperfection>()
		.input<Try>()
		.limit( "surprise01", 0., 1. )
		.limit( "darkness01", 0., 1. )
		.limit( "acuteStress01", 0., 1. )
		.limit( "emotionTempoScale", .65, 1.45 )
		.answer( []( const CombatStyleAndMotorQuirksConfig& config, const Fighter& who, const HumanMotorImperfection& strain,
					 const Try& in ) {
			CombatStyleSystem system( config );
			return system.evaluateDecision( system.addSeededFighter( 1, who.archetype, who.fighterSeed ), strain, in.sampleTick );
		} )
		.sweep( "fatigue01", 0., 1. );

	bind.at( "OrraMetal/Engine/AI/Character/CombatStyleAndMotorQuirks.hpp", "Respect, tilt and nerve over a duel", "Duel" )
		.config<CombatStyleAndMotorQuirksConfig>()
		.input<Fighter>()
		.input<Blow>()
		.input<HumanMotorImperfection>()
		.make( []( const CombatStyleAndMotorQuirksConfig& config, const Fighter& in ) {
			Duel made( config );
			(void)made.system.addSeededFighter( 1, in.archetype, in.fighterSeed );
			return made;
		} )
		.step( []( Duel& duel, const Blow& in, const HumanMotorImperfection& strain, float dt ) {
			if ( in.intensity01 > 0.f && duel.before01 <= 0.f )
				duel.system.recordDuelEvent( 0, in.event, in.intensity01 );
			duel.before01 = in.intensity01;
			duel.system.stepBatchParallel( dt, std::span( &strain, 1 ), std::span( &duel.decision, 1 ), nullptr, 1 );
		} )
		.answer( []( const Duel& duel ) {
			const DuelMomentumState& state = duel.system.momentum( 0 );
			return Momentum{ state.respectForOpponent, state.tiltLevel, state.guardAdjustment, state.whiffRecoverySec,
							 ( state.duelFlags & duel_flag::kHumbled ) != 0, ( state.duelFlags & duel_flag::kEnraged ) != 0,
							 ( state.duelFlags & duel_flag::kOutclassed ) != 0 };
		} )
		.answer( "decision", []( const Duel& duel ) { return duel.decision; } )
		// A blow that lands, two that are turned aside, one that misses and two that are taken.
		.over( "event", { { 0., double( DuelEventKind::HitLanded ) },
						  { 3., double( DuelEventKind::WasParried ) },
						  { 10., double( DuelEventKind::WhiffedAttack ) },
						  { 14., double( DuelEventKind::HitTaken ) } } )
		.over( "intensity01", { { 1., 0. }, { 1., 1. }, { 1.5, 1. }, { 1.5, 0. }, { 4., 0. }, { 4., 1. }, { 4.5, 1. }, { 4.5, 0. },
								{ 7., 0. }, { 7., 1. }, { 7.5, 1. }, { 7.5, 0. }, { 11., 0. }, { 11., 1. }, { 11.5, 1. },
								{ 11.5, 0. }, { 15., 0. }, { 15., 1. }, { 15.5, 1. }, { 15.5, 0. }, { 17., 0. }, { 17., 1. },
								{ 17.5, 1. }, { 17.5, 0. } } )
		.over( "selfHealthFraction01", { { 15., 1. }, { 15., .7 }, { 17., .7 }, { 17., .42 } } )
		.over( "fatigue01", { { 0., 0. }, { 25., .6 } } )
		.during( 25., 24. );

	bind.at( "OrraMetal/Engine/AI/Character/DrivesAndSchedules.hpp", "Daily routine, drives and storm interruption" )
		.config<DrivesAndSchedulesConfig>()
		.input<Day>()
		.input<WeatherContext>()
		.limit( "startTimeOfDayHours", 0., 24. )
		.limit( "gameHoursPerRealSecond", 0., 2. )
		.limit( "rainIntensity", 0., 1. )
		.limit( "ambientTempK", 240., 320. )
		.limit( "windMps", 0., 40. )
		.make( []( const DrivesAndSchedulesConfig& config, const Day& in ) {
			Villager made( config );
			(void)made.system.addNpc( 1, made.system.registerSchedule( blacksmith() ), in.startTimeOfDayHours );
			return made;
		} )
		.step( []( Villager& one, const Day& in, const WeatherContext& weather, float dt ) {
			one.system.stepBatchParallel( dt, in.gameHoursPerRealSecond, weather, std::span( &in.threatLevel01, 1 ),
										  std::span( &one.decision, 1 ), nullptr, 1 );
		} )
		.answer( []( const Villager& one ) {
			const ScheduleRuntimeState& state = one.system.state( 0 );
			return Doing{ state.localTimeOfDayHours(), one.decision.activeActivity, one.decision.interruptReason,
						  placeOf( one.decision.targetSmartObjectTag ), Drive( one.decision.mostUrgentDriveIndex ),
						  one.decision.mostUrgentDriveUrgency01, one.decision.weatherDiscomfort01, state.interruptSeverity01,
						  one.system.drives( 0 ) };
		} )
		// Half an hour a second from six in the morning: a storm from nine to eleven, and raiders at four.
		.over( "rainIntensity", { { 6., 0. }, { 6.5, .9 }, { 10., .9 }, { 11., 0. } } )
		.over( "ambientTempK", { { 0., 291. }, { 6., 290. }, { 6.5, 275. }, { 10., 275. }, { 12., 291. } } )
		.over( "windMps", { { 6., 2. }, { 6.5, 14. }, { 10., 14. }, { 11., 2. } } )
		.over( "threatLevel01", { { 20., 0. }, { 20., .9 }, { 22., .9 }, { 22., 0. } } )
		.during( 48., 60. );

	bind.at( "OrraMetal/Engine/AI/Character/DrivesAndSchedules.hpp", "Off-screen catch-up against stepped time", "Catch-up" )
		.config<DrivesAndSchedulesConfig>()
		.input<Away>()
		.input<WeatherContext>()
		.limit( "startTimeOfDayHours", 0., 24. )
		.limit( "deltaHours", 0., 48. )
		.limit( "rainIntensity", 0., 1. )
		.limit( "ambientTempK", 240., 320. )
		.limit( "windMps", 0., 40. )
		.answer( []( const DrivesAndSchedulesConfig& config, const Away& in, const WeatherContext& weather ) {
			// The test's drives at seven, and its step: ten seconds here, which is ten times as coarse and as close.
			const HomeostaticDrives start{ .90f, .85f, .88f, .45f, .72f, .65f, .92f };
			DrivesAndSchedulesConfig small = config;
			small.maxNpcs = 2;
			DrivesAndSchedulesSystem system( small );
			const uint32_t day = system.registerSchedule( blacksmith() );
			const uint32_t quick = system.addNpc( 1, day, in.startTimeOfDayHours, start );
			system.fastForwardHours( quick, in.deltaHours, weather, in.threatLevel01 );
			Compared out;
			out.caughtUp = { system.state( quick ).activeActivity, system.drives( quick ) };
			DrivesAndSchedulesSystem live( small );
			(void)live.addNpc( 1, live.registerSchedule( blacksmith() ), in.startTimeOfDayHours, start );
			constexpr float stepSec = 10.f;
			for ( uint32_t i = 0; i < uint32_t( in.deltaHours * 3600.f / stepSec + .5f ); ++i )
				live.stepBatchParallel( stepSec, 1.f / 3600.f, weather, std::span( &in.threatLevel01, 1 ), {}, nullptr, 1 );
			out.stepped = { live.state( 0 ).activeActivity, live.drives( 0 ) };
			return out;
		} )
		.sweep( "deltaHours", 0., 48. );
} };

} // namespace
