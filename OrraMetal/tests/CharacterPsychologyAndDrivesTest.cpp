// ============================================================================
// Verification, Memory-Footprint & M5 Max 18-Core Benchmark Suite for
// OrraMetal Frontier Character AI (Lane 1):
//   1. PersonalityAndEmotion: HEXACO/Big-Five + OCC Appraisal + PAD + Stress
//      - Same AmbushSurprised + AllyKilled on StoicVeteran vs NervousRookie
//      - All 10 DominantEmotion states + cortisol fatigue & recovery
//   2. Deterministic Seeded Squad Uniqueness:
//      - 16 guards from same base archetype -> 16 distinct personality &
//        combat style/cadence fingerprints, 100% repeatable across runs
//   3. CombatStyleAndMotorQuirks:
//      - Bounded shifted log-normal human reaction latency (>= minHumanReactionMs,
//        never 0 ms), monotonic degradation under fatigue/darkness/surprise/
//        stress/cognitive load/whiff over-commitment
//      - Mid-duel respect/tilt: ArrogantDuelist humbled after 2 consecutive
//        parries; FrenziedBerserker accelerates when wounded; TimidSkirmisher
//        disengages when outclassed; hazard opportunism & micro-hesitation
//   4. DrivesAndSchedules:
//      - Blacksmith working forge at 10:00 cleanly interrupts for shelter/warmth
//        in cold rain (275 K, rain 0.9), resists hysteresis-band flapping, and
//        resumes forge cleanly when storm clears
//      - Analytical O(1) off-screen catch-up (`fastForwardHours(8.5f)`) matches
//        discrete multi-hour simulation to < 5% in < 0.5 us
//   5. 18-Core Determinism, Zero Allocs, Upward JSON Overrides, Negative
//      Schema Controls & Memory Audit (< 280 B/character combined, > 40x < UE 5.9)
// ============================================================================

#include "Engine/AI/Character/CombatStyleAndMotorQuirks.hpp"
#include "Engine/AI/Character/DrivesAndSchedules.hpp"
#include "Engine/AI/Character/PersonalityAndEmotion.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };

} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	if ( sz == 0u )
		sz = 1u;
	void* p = std::malloc( sz );
	if ( !p )
		throw std::bad_alloc();
	return p;
}

void* operator new[]( std::size_t sz ) {
	return ::operator new( sz );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	const std::size_t align = std::max<std::size_t>( static_cast<std::size_t>( al ), sizeof( void* ) );
	const std::size_t rounded = ( std::max<std::size_t>( sz, 1u ) + align - 1u ) & ~( align - 1u );
	void* p = nullptr;
	if ( posix_memalign( &p, align, rounded ) != 0 || !p )
		throw std::bad_alloc();
	return p;
}

void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::ai::character;
using namespace engine::core;
using Clock = std::chrono::steady_clock;

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "CharacterPsychologyAndDrivesTest FAILED: %s\n", msg );
		std::exit( 1 );
	}
}

uint64_t measureAllocs( auto&& fn ) {
	gAllocCount.store( 0u, std::memory_order_seq_cst );
	gTrackAllocs.store( true, std::memory_order_seq_cst );
	fn();
	gTrackAllocs.store( false, std::memory_order_seq_cst );
	return gAllocCount.load( std::memory_order_seq_cst );
}

double elapsedUs( Clock::time_point a, Clock::time_point b ) {
	return std::chrono::duration<double, std::micro>( b - a ).count();
}

DailySchedule makeBlacksmithSchedule() {
	DailySchedule s{};
	s.defaultShelterTag = smart_object_tags::kShelterBrazier;
	s.defaultSafetyTag = smart_object_tags::kSafeRefuge;
	s.defaultRestTag = smart_object_tags::kBedRest;
	s.defaultEatTag = smart_object_tags::kMessTable;
	// 00:00 - 06:00 Sleep indoors
	s.blocks.push_back(
		ScheduleBlock{ 0.0f, 6.0f, ActivityKind::Sleep, true, false, 0u, smart_object_tags::kBedRest, 0.80f } );
	// 06:00 - 07:00 Morning breakfast indoors
	s.blocks.push_back(
		ScheduleBlock{ 6.0f, 7.0f, ActivityKind::Eat, true, false, 0u, smart_object_tags::kMessTable, 0.70f } );
	// 07:00 - 12:00 Outdoor/semi-open forge shift (weather sensitive!)
	s.blocks.push_back( ScheduleBlock{ 7.0f, 12.0f, ActivityKind::Work, false, true, 0u,
									   smart_object_tags::kForgeAnvil, 0.75f } );
	// 12:00 - 13:00 Midday meal indoors
	s.blocks.push_back( ScheduleBlock{ 12.0f, 13.0f, ActivityKind::Eat, true, false, 0u,
									   smart_object_tags::kMessTable, 0.72f } );
	// 13:00 - 18:00 Afternoon forge shift (weather sensitive!)
	s.blocks.push_back( ScheduleBlock{ 13.0f, 18.0f, ActivityKind::Work, false, true, 0u,
									   smart_object_tags::kForgeAnvil, 0.75f } );
	// 18:00 - 20:30 Evening tavern socializing indoors
	s.blocks.push_back( ScheduleBlock{ 18.0f, 20.5f, ActivityKind::Socialize, true, false, 0u,
									   smart_object_tags::kTavernHearth, 0.60f } );
	// 20:30 - 22:00 Evening rest indoors
	s.blocks.push_back( ScheduleBlock{ 20.5f, 22.0f, ActivityKind::Rest, true, false, 0u,
									   smart_object_tags::kBedRest, 0.55f } );
	// 22:00 - 24:00 Sleep indoors
	s.blocks.push_back( ScheduleBlock{ 22.0f, 24.0f, ActivityKind::Sleep, true, false, 0u,
									   smart_object_tags::kBedRest, 0.80f } );
	return s;
}

// ============================================================================
// 1. Same Event, Divergent Personalities (Stoic Veteran vs Nervous Rookie)
// ============================================================================
void testDivergentPersonalities( const PersonalityAndEmotionConfig& cfg ) {
	static_assert( engine::ecs::HasTrait<PersonalityEmotionComponent, PersonalityEmotionTag> );
	static_assert( engine::ecs::HasTrait<CombatStyleQuirksComponent, CombatStyleQuirksTag> );
	static_assert( engine::ecs::HasTrait<DrivesAndSchedulesComponent, DrivesAndSchedulesTag> );

	PersonalityEmotionSystem sys( cfg );
	const uint32_t vetSlot =
		sys.addAgent( 101u, makeArchetypePersonality( PersonalityArchetype::StoicVeteran ) );
	const uint32_t rookieSlot =
		sys.addAgent( 102u, makeArchetypePersonality( PersonalityArchetype::NervousRookie ) );
	require( vetSlot != PersonalityEmotionSystem::kInvalidSlot &&
				 rookieSlot != PersonalityEmotionSystem::kInvalidSlot,
			 "failed to add veteran and rookie agents" );

	// Deliver identical AmbushSurprised + AllyKilled sequence to both characters.
	const AppraisalEvent ambush{ AppraisalEventKind::AmbushSurprised, 0u, 0u, 1.0f, 1.0f };
	const AppraisalEvent allyKilled{ AppraisalEventKind::AllyKilled, 0u, 0u, 1.0f, 1.0f };
	require( sys.queueAppraisal( vetSlot, ambush ), "queue ambush vet" );
	require( sys.queueAppraisal( vetSlot, allyKilled ), "queue allyKilled vet" );
	require( sys.queueAppraisal( rookieSlot, ambush ), "queue ambush rookie" );
	require( sys.queueAppraisal( rookieSlot, allyKilled ), "queue allyKilled rookie" );

	std::array<EmotionModulation, 2> mods{};
	sys.stepBatchParallel( 0.70f, mods, nullptr, 1u );

	const AffectiveState vetSt = sys.state( vetSlot );
	const AffectiveState rookieSt = sys.state( rookieSlot );
	const EmotionModulation vetMod = mods[vetSlot];
	const EmotionModulation rookieMod = mods[rookieSlot];

	require( rookieSt.acuteStress > 0.75f, "rookie must spike acuteStress under ambush + ally killed" );
	require( vetSt.acuteStress < 0.45f, "stoic veteran acuteStress must stay controlled" );
	require( rookieSt.dominantEmotion == DominantEmotion::Panicked, "rookie must enter Panicked emotion" );
	require( vetSt.dominantEmotion == DominantEmotion::Vengeful ||
				 vetSt.dominantEmotion == DominantEmotion::Alert ||
				 vetSt.dominantEmotion == DominantEmotion::Angry,
			 "stoic veteran must react with composed tactical alertness/resolve (not Panicked or Fearful)" );
	require( vetMod.guardTightness > rookieMod.guardTightness + 0.35f,
			 "stoic veteran must maintain far higher guardTightness than panicked rookie" );
	require( vetMod.coverPriority > rookieMod.coverPriority + 0.25f,
			 "stoic veteran must maintain higher tactical coverPriority than panicked rookie" );
	require( rookieMod.retreatThreshold > vetMod.retreatThreshold + 0.50f,
			 "panicked rookie retreatThreshold must trigger flight far earlier than veteran" );
	require( rookieMod.targetFixation01 > vetMod.targetFixation01 + 0.50f,
			 "panicked rookie must exhibit strong tunnel-vision targetFixation01" );
	require( rookieMod.facsEmotionWeights[facs_channel::kFear] >
				 vetMod.facsEmotionWeights[facs_channel::kFear] + 0.35f,
			 "rookie Fear FACS channel must significantly exceed veteran" );
	require( ( rookieMod.dialogueToneBitmask & dialogue_tone::kPanicked ) != 0u,
			 "rookie dialogue tone must include Panicked" );
	require( ( vetMod.dialogueToneBitmask & dialogue_tone::kDisciplined ) != 0u,
			 "veteran dialogue tone must include Disciplined" );

	// Verify sustained stress builds chronic cortisol fatigue stress and later recovers when calm.
	for ( int t = 0; t < 20; ++t ) {
		require( sys.appraiseImmediate(
					 rookieSlot, AppraisalEvent{ AppraisalEventKind::Outnumbered, 0u, 0u, 0.65f, 1.0f } ),
				 "sustained stressor appraisal" );
		sys.stepBatchParallel( 0.5f, mods, nullptr, 1u );
	}
	const float chronicPeak = sys.state( rookieSlot ).chronicFatigueStress;
	require( chronicPeak > 0.15f, "sustained acute stress must accumulate chronic cortisol fatigue stress" );

	// Verify additional appraisal events (ParryLanded -> Triumphant, TreasureOrObjective -> Curious,
	// HealedOrSaved).
	const uint32_t duelistSlot =
		sys.addAgent( 103u, makeArchetypePersonality( PersonalityArchetype::ArrogantDuelist ) );
	const uint32_t scholarSlot =
		sys.addAgent( 104u, makeArchetypePersonality( PersonalityArchetype::CuriousScholar ) );
	require( sys.appraiseImmediate( duelistSlot,
									AppraisalEvent{ AppraisalEventKind::ParryLanded, 0u, 0u, 1.0f, 1.0f } ),
			 "duelist parry 1" );
	require( sys.appraiseImmediate( duelistSlot,
									AppraisalEvent{ AppraisalEventKind::ParryLanded, 0u, 0u, 1.0f, 1.0f } ),
			 "duelist parry 2" );
	require( sys.appraiseImmediate(
				 scholarSlot, AppraisalEvent{ AppraisalEventKind::TreasureOrObjective, 0u, 0u, 1.0f, 1.0f } ),
			 "scholar curiosity" );
	std::array<EmotionModulation, 4> mods4{};
	sys.stepBatchParallel( 0.70f, mods4, nullptr, 1u );
	require( sys.state( duelistSlot ).dominantEmotion == DominantEmotion::Triumphant,
			 "consecutive landed parries must drive duelist to Triumphant" );
	require( sys.state( scholarSlot ).dominantEmotion == DominantEmotion::Curious,
			 "objective discovery must drive scholar to Curious" );

	std::printf( "[PASS] 1. Divergent Personalities (Vet: %s guard=%.2f cover=%.2f retreat=%.2f fix=%.2f | "
				 "Rookie: %s stress=%.2f guard=%.2f retreat=%.2f fix=%.2f cortisol=%.2f)\n",
				 dominantEmotionName( vetSt.dominantEmotion ), vetMod.guardTightness, vetMod.coverPriority,
				 vetMod.retreatThreshold, vetMod.targetFixation01,
				 dominantEmotionName( rookieSt.dominantEmotion ), rookieSt.acuteStress,
				 rookieMod.guardTightness, rookieMod.retreatThreshold, rookieMod.targetFixation01,
				 chronicPeak );
}

// ============================================================================
// 2. Deterministic Seeded Squad Uniqueness (16 Guards from Same Base Archetype)
// ============================================================================
void testSeededSquadUniqueness() {
	constexpr size_t kSquadSize = 16u;
	std::unordered_set<uint64_t> personalityHashes;
	std::unordered_set<uint64_t> combatHashes;
	std::array<PersonalityProfile, kSquadSize> run1Pers{};
	std::array<CombatStyleProfile, kSquadSize> run1Combat{};

	for ( size_t i = 0u; i < kSquadSize; ++i ) {
		const uint64_t seed = 0x51A00000ull + uint64_t( i + 1u ) * 7919ull;
		run1Pers[i] = makeSeededPersonality( PersonalityArchetype::StoicVeteran, seed, 0.18f );
		run1Combat[i] = makeSeededCombatStyle( CombatStyleArchetype::DisciplinedSwordsman, seed, 0.15f );
		personalityHashes.insert( personalityFingerprint64( run1Pers[i] ) );
		combatHashes.insert( combatStyleFingerprint64( run1Combat[i] ) );
	}
	require( personalityHashes.size() == kSquadSize,
			 "16 seeded guards must yield 16 unique personality fingerprints" );
	require( combatHashes.size() == kSquadSize,
			 "16 seeded guards must yield 16 unique combat style/cadence fingerprints" );

	// Verify 100% deterministic repeatability across independent runs.
	for ( size_t i = 0u; i < kSquadSize; ++i ) {
		const uint64_t seed = 0x51A00000ull + uint64_t( i + 1u ) * 7919ull;
		const PersonalityProfile p2 = makeSeededPersonality( PersonalityArchetype::StoicVeteran, seed, 0.18f );
		const CombatStyleProfile c2 =
			makeSeededCombatStyle( CombatStyleArchetype::DisciplinedSwordsman, seed, 0.15f );
		require( std::memcmp( &run1Pers[i], &p2, sizeof( PersonalityProfile ) ) == 0,
				 "makeSeededPersonality must be bit-exact deterministic" );
		require( std::memcmp( &run1Combat[i], &c2, sizeof( CombatStyleProfile ) ) == 0,
				 "makeSeededCombatStyle must be bit-exact deterministic" );
	}

	std::printf( "[PASS] 2. Deterministic Seeded Squad Uniqueness (%zu/16 unique personalities, "
				 "%zu/16 unique combat signatures, bit-exact across runs)\n",
				 personalityHashes.size(), combatHashes.size() );
}

// ============================================================================
// 3. Human Motor Imperfection & Mid-Duel Dynamic Respect / Tilt
// ============================================================================
void testCombatStyleAndMotorImperfection( const CombatStyleAndMotorQuirksConfig& cfg ) {
	CombatStyleSystem combat( cfg );

	const uint32_t duelist = combat.addFighter(
		1u, 0xD0E1001ull, makeArchetypeCombatStyle( CombatStyleArchetype::ArrogantDuelist ) );
	const uint32_t berserker = combat.addFighter(
		2u, 0xBEEF002ull, makeArchetypeCombatStyle( CombatStyleArchetype::FrenziedBerserker ) );
	const uint32_t timid = combat.addFighter(
		3u, 0x71AD003ull, makeArchetypeCombatStyle( CombatStyleArchetype::TimidSkirmisher ) );
	const uint32_t brawler = combat.addFighter(
		4u, 0xB8A0004ull, makeArchetypeCombatStyle( CombatStyleArchetype::OpportunisticBrawler ) );

	// 3a. Bounded shifted log-normal human reaction latency: ALWAYS >= minHumanReactionMs (never 0 ms!),
	//     and strictly monotonic under fatigue + darkness + surprise + stress + cognitiveLoad + whiff!
	HumanMotorImperfection fresh{};
	float minObservedMs = 1.0e9f;
	for ( uint32_t tick = 0u; tick < 512u; ++tick ) {
		const CombatDecisionModulation d = combat.evaluateDecision( duelist, fresh, tick );
		minObservedMs = std::min( minObservedMs, d.effectiveReactionDelayMs );
		require( d.effectiveReactionDelayMs >= cfg.minHumanReactionMs,
				 "reaction latency must never drop below minHumanReactionMs (no 0 ms input reading)" );
		require( std::abs( d.aimJitterRad ) <= cfg.maxAimJitterRad + 1.0e-5f,
				 "aimJitterRad must stay bounded by maxAimJitterRad" );
	}

	HumanMotorImperfection fatigued = fresh;
	fatigued.fatigue01 = 0.70f;
	HumanMotorImperfection fatiguedDark = fatigued;
	fatiguedDark.darkness01 = 0.85f;
	HumanMotorImperfection fatiguedDarkSurprised = fatiguedDark;
	fatiguedDarkSurprised.surprise01 = 0.90f;
	fatiguedDarkSurprised.acuteStress01 = 0.75f;
	fatiguedDarkSurprised.cognitiveLoad01 = 0.65f;

	const CombatDecisionModulation dFresh = combat.evaluateDecision( duelist, fresh, 77u );
	const CombatDecisionModulation dFat = combat.evaluateDecision( duelist, fatigued, 77u );
	const CombatDecisionModulation dDark = combat.evaluateDecision( duelist, fatiguedDark, 77u );
	const CombatDecisionModulation dAll = combat.evaluateDecision( duelist, fatiguedDarkSurprised, 77u );
	require( dFresh.effectiveReactionDelayMs < dFat.effectiveReactionDelayMs,
			 "fatigue must increase human reaction latency" );
	require( dFat.effectiveReactionDelayMs < dDark.effectiveReactionDelayMs,
			 "darkness must further increase human reaction latency" );
	require( dDark.effectiveReactionDelayMs < dAll.effectiveReactionDelayMs,
			 "surprise + stress + cognitiveLoad must further increase human reaction latency" );
	require( dAll.aimJitterSigmaRad > dFresh.aimJitterSigmaRad * 3.0f,
			 "high stress + fatigue must widen aim/lead angular jitter envelope" );

	// Verify whiff over-commitment adds temporary recovery penalty that decays over time.
	combat.recordDuelEvent( brawler, DuelEventKind::WhiffedAttack, 1.0f );
	const CombatDecisionModulation dWhiff = combat.evaluateDecision( brawler, fresh, 12u );
	const float whiffPen = combat.momentum( brawler ).whiffRecoverySec;
	require( whiffPen > 0.4f, "whiff must populate whiffRecoverySec" );
	std::array<HumanMotorImperfection, 4> imps{};
	std::array<CombatDecisionModulation, 4> dummyOut{};
	combat.stepBatchParallel( 2.0f, imps, dummyOut, nullptr, 1u );
	const CombatDecisionModulation dPostRecov = combat.evaluateDecision( brawler, fresh, 12u );
	require( dWhiff.effectiveReactionDelayMs > dPostRecov.effectiveReactionDelayMs + 25.0f,
			 "whiff over-commitment must increase reaction delay until recovered" );

	// Verify probabilistic micro-hesitation jumps under opponent feint + dominance.
	uint32_t hesCalm = 0u;
	uint32_t hesFeintDom = 0u;
	HumanMotorImperfection feintCtx = fresh;
	feintCtx.opponentFeinted = true;
	feintCtx.opponentDominance01 = 0.85f;
	for ( uint32_t t = 0u; t < 200u; ++t ) {
		if ( combat.evaluateDecision( timid, fresh, t ).shouldHesitate )
			++hesCalm;
		if ( combat.evaluateDecision( timid, feintCtx, t ).shouldHesitate )
			++hesFeintDom;
	}
	require( hesFeintDom > hesCalm + 60u,
			 "opponent feint + dominance must strongly elevate probabilistic micro-hesitation" );

	// 3b. Arrogant Duelist humbled after 2 consecutive opponent parries!
	const CombatDecisionModulation arrogantBefore = combat.evaluateDecision( duelist, fresh, 5u );
	require( arrogantBefore.shouldTaunt, "fresh arrogant duelist should display flashy taunt bias" );
	require( arrogantBefore.effectiveFeintProb > 0.45f, "fresh arrogant duelist should have high feint ratio" );

	combat.recordDuelEvent( duelist, DuelEventKind::WasParried, 1.0f );
	combat.recordDuelEvent( duelist, DuelEventKind::WasParried, 1.0f );
	const CombatDecisionModulation arrogantAfter = combat.evaluateDecision( duelist, fresh, 5u );
	require( ( combat.momentum( duelist ).duelFlags & duel_flag::kHumbled ) != 0u,
			 "arrogant duelist must set humbled flag after 2 consecutive opponent parries" );
	require( !arrogantAfter.shouldTaunt, "humbled arrogant duelist must drop flashy taunts" );
	require( arrogantAfter.effectiveFeintProb < arrogantBefore.effectiveFeintProb * 0.40f,
			 "humbled arrogant duelist must drop flashy high-feint bias" );
	require( arrogantAfter.effectiveGuardTightness > arrogantBefore.effectiveGuardTightness + 0.30f,
			 "humbled arrogant duelist must sharply tighten guard" );
	require( arrogantAfter.commitDepth01 < arrogantBefore.commitDepth01 - 0.25f,
			 "humbled arrogant duelist must reduce reckless over-commitment" );

	// 3c. Berserker accelerates tempo when bruised/wounded!
	const CombatDecisionModulation berserkFresh = combat.evaluateDecision( berserker, fresh, 9u );
	combat.recordDuelEvent( berserker, DuelEventKind::HitTaken, 1.0f );
	combat.recordDuelEvent( berserker, DuelEventKind::HitTaken, 1.0f );
	HumanMotorImperfection bruised = fresh;
	bruised.selfHealthFraction01 = 0.42f;
	const CombatDecisionModulation berserkWounded = combat.evaluateDecision( berserker, bruised, 9u );
	require( ( combat.momentum( berserker ).duelFlags & duel_flag::kEnraged ) != 0u,
			 "wounded berserker must set enraged flag" );
	require( berserkWounded.effectiveTempoScale > berserkFresh.effectiveTempoScale + 0.15f,
			 "wounded berserker must escalate attack tempo" );
	require( berserkWounded.cadenceDelayOffsetMs < berserkFresh.cadenceDelayOffsetMs,
			 "wounded berserker must compress burst flurry cadence delay" );

	// 3d. Timid fighter disengages when outclassed!
	require( !combat.evaluateDecision( timid, fresh, 15u ).shouldDisengage,
			 "fresh timid fighter should not immediately disengage" );
	combat.recordDuelEvent( timid, DuelEventKind::HitTaken, 1.0f );
	combat.recordDuelEvent( timid, DuelEventKind::WasParried, 1.0f );
	const CombatDecisionModulation timidOutclassed = combat.evaluateDecision( timid, feintCtx, 15u );
	require( timidOutclassed.shouldDisengage, "outclassed timid fighter must trigger disengage" );

	// 3e. Environmental hazard opportunism (never triggers when no hazard, triggers strongly for brawler when
	// present).
	uint32_t hazHitsNoHazard = 0u;
	uint32_t hazHitsWithHazard = 0u;
	HumanMotorImperfection hazCtx = fresh;
	hazCtx.hazardNearOpponent = true;
	for ( uint32_t t = 0u; t < 100u; ++t ) {
		if ( combat.evaluateDecision( brawler, fresh, t ).shouldExploitHazard )
			++hazHitsNoHazard;
		if ( combat.evaluateDecision( brawler, hazCtx, t ).shouldExploitHazard )
			++hazHitsWithHazard;
	}
	require( hazHitsNoHazard == 0u && hazHitsWithHazard >= 60u,
			 "opportunistic brawler must exploit nearby hazards and stay 0 without hazards" );

	std::printf( "[PASS] 3. Human Imperfection & Mid-Duel Tilt (minRT=%.1f ms, "
				 "fresh=%.1f->fat=%.1f->dark=%.1f->all=%.1f ms | "
				 "Arrogant guard %.2f->%.2f feint %.2f->%.2f | Berserk tempo %.2f->%.2f)\n",
				 minObservedMs, dFresh.effectiveReactionDelayMs, dFat.effectiveReactionDelayMs,
				 dDark.effectiveReactionDelayMs, dAll.effectiveReactionDelayMs,
				 arrogantBefore.effectiveGuardTightness, arrogantAfter.effectiveGuardTightness,
				 arrogantBefore.effectiveFeintProb, arrogantAfter.effectiveFeintProb,
				 berserkFresh.effectiveTempoScale, berserkWounded.effectiveTempoScale );
}

// ============================================================================
// 4. Homeostatic Drives, Weather Interruption Hysteresis & O(1) Catch-Up
// ============================================================================
void testDrivesWeatherAndO1CatchUp( const DrivesAndSchedulesConfig& cfg ) {
	DrivesAndSchedulesSystem sys( cfg );
	const uint32_t smithSched = sys.registerSchedule( makeBlacksmithSchedule() );
	require( smithSched != DrivesAndSchedulesSystem::kInvalidSlot, "register blacksmith schedule" );

	const uint32_t smith = sys.addNpc( 500u, smithSched, 10.0f );
	require( smith != DrivesAndSchedulesSystem::kInvalidSlot, "add blacksmith NPC" );

	const WeatherContext clearWeather{ 0.0f, 291.0f, 2.0f, false };
	const WeatherContext coldStorm{ 0.9f, 275.0f, 14.0f, true };
	const WeatherContext hysteresisBandWeather{ 0.45f, 285.0f, 6.0f, false };

	std::array<ScheduleDecision, 1> dec{};

	// 4a. Working forge cleanly at 10:00 in mild weather.
	sys.stepBatchParallel( 1.0f, 1.0f / 3600.0f, clearWeather, {}, dec, nullptr, 1u );
	require( !dec[0].isInterrupted && dec[0].activeActivity == ActivityKind::Work &&
				 dec[0].targetSmartObjectTag == smart_object_tags::kForgeAnvil,
			 "blacksmith must work forge at 10:00 in clear weather" );

	// 4b. Cold storm (275 K, rain 0.9) hits -> smoothly interrupts to shelter/warmth.
	for ( int s = 0; s < 4; ++s )
		sys.stepBatchParallel( 1.0f, 1.0f / 3600.0f, coldStorm, {}, dec, nullptr, 1u );
	require( dec[0].isInterrupted &&
				 ( dec[0].activeActivity == ActivityKind::WarmByFire ||
				   dec[0].activeActivity == ActivityKind::SeekShelter ) &&
				 dec[0].targetSmartObjectTag == smart_object_tags::kShelterBrazier &&
				 dec[0].interruptReason == InterruptionReason::WeatherColdRain,
			 "blacksmith must interrupt forge for shelter/warmth when cold storm hits" );

	// 4c. Hysteresis deadband anti-oscillation check: fluctuating inside deadband causes ZERO resumes/flapping.
	uint32_t flapCount = 0u;
	bool prevInt = dec[0].isInterrupted;
	for ( int s = 0; s < 12; ++s ) {
		const WeatherContext& w = ( s % 2 == 0 ) ? hysteresisBandWeather : coldStorm;
		sys.stepBatchParallel( 1.0f, 1.0f / 3600.0f, w, {}, dec, nullptr, 1u );
		if ( dec[0].isInterrupted != prevInt )
			++flapCount;
		prevInt = dec[0].isInterrupted;
	}
	require( flapCount == 0u && dec[0].isInterrupted,
			 "hysteresis deadband must prevent shelter/work oscillation" );

	// 4d. Storm clears -> resumes forge cleanly!
	for ( int s = 0; s < 10; ++s )
		sys.stepBatchParallel( 1.0f, 1.0f / 3600.0f, clearWeather, {}, dec, nullptr, 1u );
	require( !dec[0].isInterrupted && dec[0].activeActivity == ActivityKind::Work &&
				 dec[0].targetSmartObjectTag == smart_object_tags::kForgeAnvil &&
				 dec[0].interruptReason == InterruptionReason::None,
			 "blacksmith must resume forge cleanly when storm clears" );

	// 4e. Analytical O(1) Off-Screen Catch-Up (`fastForwardHours(8.5f)`) accuracy vs discrete multi-hour tick!
	const HomeostaticDrives startDrives{ 0.90f, 0.85f, 0.88f, 0.45f, 0.72f, 0.65f, 0.92f };
	DrivesAndSchedulesSystem discreteSys( cfg );
	DrivesAndSchedulesSystem fastSys( cfg );
	const uint32_t sDisc = discreteSys.registerSchedule( makeBlacksmithSchedule() );
	const uint32_t sFast = fastSys.registerSchedule( makeBlacksmithSchedule() );
	const uint32_t npcDisc = discreteSys.addNpc( 1u, sDisc, 7.0f, startDrives );
	const uint32_t npcFast = fastSys.addNpc( 1u, sFast, 7.0f, startDrives );

	// Simulate 8.5 in-game hours discretely in 30,600 1-second steps (07:00 -> 15:30 crossing Work -> Eat ->
	// Work).
	constexpr int kDiscreteSteps = 30600;
	for ( int i = 0; i < kDiscreteSteps; ++i )
		discreteSys.stepBatchParallel( 1.0f, 1.0f / 3600.0f, clearWeather, {}, {}, nullptr, 1u );

	// Single analytical O(1) catch-up jump of 8.5 hours!
	fastSys.fastForwardHours( npcFast, 8.5f, clearWeather );

	require( std::abs( discreteSys.state( npcDisc ).localTimeOfDayHours() -
					   fastSys.state( npcFast ).localTimeOfDayHours() ) < 1.0e-4f,
			 "fastForwardHours ending time-of-day must match discrete simulation" );
	require(
		discreteSys.state( npcDisc ).activeBlockIndex == fastSys.state( npcFast ).activeBlockIndex &&
			discreteSys.state( npcDisc ).activeActivity == fastSys.state( npcFast ).activeActivity &&
			discreteSys.state( npcDisc ).currentSmartObjectTag ==
				fastSys.state( npcFast ).currentSmartObjectTag,
		"fastForwardHours ending schedule block, activity and smart object must match discrete simulation" );

	float maxDriveAbsErr = 0.0f;
	for ( size_t d = 0u; d < drive_index::kCount; ++d ) {
		const float err = std::abs( discreteSys.drives( npcDisc )[d] - fastSys.drives( npcFast )[d] );
		maxDriveAbsErr = std::max( maxDriveAbsErr, err );
	}
	require( maxDriveAbsErr < 0.05f,
			 "fastForwardHours(8.5f) must match discrete multi-hour simulation within < 5% on all 7 drives" );

	// Benchmark O(1) catch-up latency across 20,000 invocations (must be < 0.5 us/call!).
	constexpr int kBenchIters = 20000;
	const uint64_t catchupAllocs = measureAllocs( [&]() {
		for ( int i = 0; i < 64; ++i )
			fastSys.fastForwardHours( npcFast, 8.5f, clearWeather );
	} );
	require( catchupAllocs == 0u, "fastForwardHours must perform 0 heap allocations" );

	const auto t0 = Clock::now();
	for ( int i = 0; i < kBenchIters; ++i )
		fastSys.fastForwardHours( npcFast, 8.5f, clearWeather );
	const auto t1 = Clock::now();
	const double usPerFastForward = elapsedUs( t0, t1 ) / double( kBenchIters );

	// Verify O(1) invariance over long spans (240 hours = 10 days takes same O(1) time!).
	const auto tLong0 = Clock::now();
	for ( int i = 0; i < kBenchIters; ++i )
		fastSys.fastForwardHours( npcFast, 240.0f, clearWeather );
	const auto tLong1 = Clock::now();
	const double usPer240h = elapsedUs( tLong0, tLong1 ) / double( kBenchIters );

	require( usPerFastForward < 0.50, "fastForwardHours(8.5f) must execute in < 0.5 us" );
	require( usPer240h < 0.50, "fastForwardHours(240h) must remain O(1) (< 0.5 us)" );

	std::printf(
		"[PASS] 4. Drives, Weather Hysteresis & O(1) Catch-Up (flaps=%u, 8.5h maxDriveErr=%.4f (%.2f%%), "
		"fastForward8.5h=%.3f us, fastForward240h=%.3f us)\n",
		flapCount, maxDriveAbsErr, maxDriveAbsErr * 100.0f, usPerFastForward, usPer240h );
}

// ============================================================================
// 5. Mirrored Configs, Upward Overrides, Negative Schema Controls,
//    2,048-Character 18-Core Determinism, Zero Allocs & Memory Audit
// ============================================================================
void testConfigsOverridesDeterminismAndMemory( PersonalityAndEmotionConfig& outPersCfg,
											   CombatStyleAndMotorQuirksConfig& outCombatCfg,
											   DrivesAndSchedulesConfig& outDrivesCfg ) {
	// 5a. Load all 3 mirrored engine configs strictly.
	ConfigRegistry reg;
	auto persRes = PersonalityAndEmotionConfig::loadDefaultConfig( reg );
	if ( !persRes )
		std::fprintf( stderr, "Personality config error: %s\n", persRes.error().format().c_str() );
	require( bool( persRes ), "personality_and_emotion_config.json must load strictly" );

	auto combatRes = CombatStyleAndMotorQuirksConfig::loadDefaultConfig( reg );
	if ( !combatRes )
		std::fprintf( stderr, "Combat config error: %s\n", combatRes.error().format().c_str() );
	require( bool( combatRes ), "combat_style_and_motor_quirks_config.json must load strictly" );

	auto drivesRes = DrivesAndSchedulesConfig::loadDefaultConfig( reg );
	if ( !drivesRes )
		std::fprintf( stderr, "Drives config error: %s\n", drivesRes.error().format().c_str() );
	require( bool( drivesRes ), "drives_and_schedules_config.json must load strictly" );

	outPersCfg = *persRes.value();
	outCombatCfg = *combatRes.value();
	outDrivesCfg = *drivesRes.value();

	// 5b. Upward JSON Overrides (max_schedule_blocks=128, max_npcs=65536, max_appraisal_events_per_tick=64).
	ConfigRegistry overrideReg;
	overrideReg.setEngineOverrideJson( "AI/Character/PersonalityAndEmotion",
									   R"({"max_npcs": 65536, "max_appraisal_events_per_tick": 64})" );
	overrideReg.setEngineOverrideJson( "AI/Character/CombatStyleAndMotorQuirks", R"({"max_npcs": 65536})" );
	overrideReg.setEngineOverrideJson( "AI/Character/DrivesAndSchedules",
									   R"({"max_npcs": 65536, "max_schedule_blocks": 128})" );

	auto pOvr = PersonalityAndEmotionConfig::loadDefaultConfig( overrideReg );
	auto cOvr = CombatStyleAndMotorQuirksConfig::loadDefaultConfig( overrideReg );
	auto dOvr = DrivesAndSchedulesConfig::loadDefaultConfig( overrideReg );
	require( bool( pOvr ) && pOvr.value()->maxNpcs == 65536u && pOvr.value()->maxAppraisalEventsPerTick == 64u,
			 "upward override max_npcs=65536 & max_appraisal_events_per_tick=64 must succeed" );
	require( bool( cOvr ) && cOvr.value()->maxNpcs == 65536u,
			 "upward override combat max_npcs=65536 must succeed" );
	require( bool( dOvr ) && dOvr.value()->maxNpcs == 65536u && dOvr.value()->maxScheduleBlocks == 128u,
			 "upward override drives max_npcs=65536 & max_schedule_blocks=128 must succeed" );

	// Exercise the upward overrides live!
	{
		PersonalityEmotionSystem pBig( *pOvr.value() );
		const uint32_t s0 = pBig.addAgent( 1u, makeArchetypePersonality( PersonalityArchetype::Balanced ) );
		for ( uint32_t e = 0u; e < 64u; ++e ) {
			require( pBig.queueAppraisal(
						 s0, AppraisalEvent{ AppraisalEventKind::DarknessEntered, 0u, 0u, 0.02f, 1.0f } ),
					 "upward override must accept 64 appraisal events in one tick" );
		}
		require(
			!pBig.queueAppraisal( s0,
								  AppraisalEvent{ AppraisalEventKind::DarknessEntered, 0u, 0u, 0.02f, 1.0f } ),
			"65th appraisal event in one tick must be bounded cleanly by max_appraisal_events_per_tick=64" );
		require( pBig.agentCapacity() >= 65536u, "personality system must reserve upward max_npcs=65536" );
	}
	{
		DrivesAndSchedulesSystem dBig( *dOvr.value() );
		DailySchedule sched128{};
		for ( uint32_t b = 0u; b < 128u; ++b ) {
			const float h0 = ( 24.0f * float( b ) ) / 128.0f;
			const float h1 = ( 24.0f * float( b + 1u ) ) / 128.0f;
			const ActivityKind act =
				( b % 4u == 0u )
					? ActivityKind::Work
					: ( ( b % 4u == 1u ) ? ActivityKind::Patrol
										 : ( ( b % 4u == 2u ) ? ActivityKind::Rest : ActivityKind::Craft ) );
			sched128.blocks.push_back( ScheduleBlock{ h0, h1, act, ( b % 2u == 0u ), ( b % 2u == 1u ), 0u,
													  smart_object_tags::kPatrolPost, 0.60f } );
		}
		const uint32_t id128 = dBig.registerSchedule( sched128 );
		require( id128 != DrivesAndSchedulesSystem::kInvalidSlot && dBig.scheduleBlockCount( id128 ) == 128u,
				 "upward override max_schedule_blocks=128 must compile and run a 128-block schedule" );
		const uint32_t n128 = dBig.addNpc( 1u, id128, 12.1f );
		dBig.fastForwardHours( n128, 6.25f, WeatherContext{} );
		require( dBig.npcCapacity() >= 65536u, "drives system must reserve upward max_npcs=65536" );
	}

	// 5c. Strict Negative Schema Controls (UnknownKey, SchemaVersionMismatch, RangeViolation).
	{
		ConfigRegistry neg;
		neg.setEngineOverrideJson( "AI/Character/PersonalityAndEmotion", R"({"unexpected_typo": 123})" );
		auto rUnknown = PersonalityAndEmotionConfig::loadDefaultConfig( neg );
		require( !rUnknown && rUnknown.error().code == ConfigErrorCode::UnknownKey,
				 "personality config must reject unknown keys" );

		neg.clearOverrides();
		neg.setEngineOverrideJson( "AI/Character/PersonalityAndEmotion", R"({"schema_version": 2})" );
		auto rVer = PersonalityAndEmotionConfig::loadDefaultConfig( neg );
		require( !rVer && rVer.error().code == ConfigErrorCode::SchemaVersionMismatch,
				 "personality config must reject schema_version mismatch" );

		neg.clearOverrides();
		neg.setEngineOverrideJson( "AI/Character/PersonalityAndEmotion",
								   R"({"fear_stress_threshold": 0.75, "panic_stress_threshold": 0.60})" );
		auto rInv = PersonalityAndEmotionConfig::loadDefaultConfig( neg );
		require( !rInv && rInv.error().code == ConfigErrorCode::RangeViolation,
				 "personality config must reject panic_stress_threshold <= fear_stress_threshold" );

		neg.clearOverrides();
		neg.setEngineOverrideJson( "AI/Character/CombatStyleAndMotorQuirks",
								   R"({"min_human_reaction_ms": 0.0})" );
		auto rZeroRt = CombatStyleAndMotorQuirksConfig::loadDefaultConfig( neg );
		require( !rZeroRt && rZeroRt.error().code == ConfigErrorCode::RangeViolation,
				 "combat config must reject 0 ms robotic reaction latency" );

		neg.clearOverrides();
		neg.setEngineOverrideJson(
			"AI/Character/DrivesAndSchedules",
			R"({"weather_interrupt_enter_threshold": 0.40, "weather_interrupt_exit_threshold": 0.55})" );
		auto rHyst = DrivesAndSchedulesConfig::loadDefaultConfig( neg );
		require( !rHyst && rHyst.error().code == ConfigErrorCode::RangeViolation,
				 "drives config must reject inverted weather hysteresis thresholds" );

		neg.clearOverrides();
		neg.setEngineOverrideJson( "AI/Character/DrivesAndSchedules", R"({"max_schedule_blocks": 0})" );
		auto rZeroBlk = DrivesAndSchedulesConfig::loadDefaultConfig( neg );
		require( !rZeroBlk && rZeroBlk.error().code == ConfigErrorCode::RangeViolation,
				 "drives config must reject max_schedule_blocks=0" );
	}

	// 5d. 2,048-Character 18-Core Determinism (1T == 18T Bit-Exact), Zero Steady-State Allocs & Memory Audit!
	constexpr uint32_t kBatchN = 2048u;
	PersonalityAndEmotionConfig pBatchCfg = outPersCfg;
	pBatchCfg.maxNpcs = kBatchN;
	CombatStyleAndMotorQuirksConfig cBatchCfg = outCombatCfg;
	cBatchCfg.maxNpcs = kBatchN;
	DrivesAndSchedulesConfig dBatchCfg = outDrivesCfg;
	dBatchCfg.maxNpcs = kBatchN;

	auto buildAllSystems = [&]( PersonalityEmotionSystem& pSys, CombatStyleSystem& cSys,
								DrivesAndSchedulesSystem& dSys ) {
		const uint32_t sch0 = dSys.registerSchedule( makeBlacksmithSchedule() );
		DailySchedule guardSched = makeBlacksmithSchedule();
		guardSched.blocks[2].activityKind = ActivityKind::Patrol;
		guardSched.blocks[2].smartObjectTag = smart_object_tags::kPatrolPost;
		const uint32_t sch1 = dSys.registerSchedule( guardSched );

		for ( uint32_t i = 0u; i < kBatchN; ++i ) {
			const uint64_t seed = 0xCAFE0000ull + uint64_t( i ) * 2654435761ull;
			const auto pArch = static_cast<PersonalityArchetype>( i % 8u );
			const auto cArch = static_cast<CombatStyleArchetype>( i % 6u );
			const uint32_t ps = pSys.addSeededAgent( i + 1u, pArch, seed );
			const uint32_t cs = cSys.addSeededFighter( i + 1u, cArch, seed );
			const uint32_t ds =
				dSys.addNpc( i + 1u, ( i % 2u == 0u ) ? sch0 : sch1, std::fmod( float( i ) * 0.37f, 24.0f ),
							 HomeostaticDrives{}, 0u, i );
			require( ps == i && cs == i && ds == i, "batch slot indexing mismatch" );

			if ( i % 3u == 0u )
				(void)pSys.queueAppraisal(
					i, AppraisalEvent{ AppraisalEventKind::AmbushSurprised, 0u, 0u, 0.8f, 1.0f } );
			if ( i % 5u == 0u )
				cSys.recordDuelEvent( i, DuelEventKind::WasParried, 1.0f );
			if ( i % 7u == 0u )
				cSys.recordDuelEvent( i, DuelEventKind::HitTaken, 0.9f );
		}
	};

	PersonalityEmotionSystem p1( pBatchCfg ), p18( pBatchCfg );
	CombatStyleSystem c1( cBatchCfg ), c18( cBatchCfg );
	DrivesAndSchedulesSystem d1( dBatchCfg ), d18( dBatchCfg );
	buildAllSystems( p1, c1, d1 );
	buildAllSystems( p18, c18, d18 );

	std::vector<EmotionModulation> emOut1( kBatchN ), emOut18( kBatchN );
	std::vector<HumanMotorImperfection> impIn( kBatchN );
	std::vector<CombatDecisionModulation> cmOut1( kBatchN ), cmOut18( kBatchN );
	std::vector<float> threats( kBatchN, 0.0f );
	std::vector<ScheduleDecision> sdOut1( kBatchN ), sdOut18( kBatchN );

	for ( uint32_t i = 0u; i < kBatchN; ++i ) {
		impIn[i].fatigue01 = float( i % 10u ) * 0.08f;
		impIn[i].darkness01 = float( ( i / 10u ) % 5u ) * 0.18f;
		impIn[i].acuteStress01 = float( ( i / 50u ) % 6u ) * 0.15f;
		impIn[i].opponentFeinted = ( i % 4u == 0u );
		impIn[i].hazardNearOpponent = ( i % 6u == 0u );
		threats[i] = ( i % 17u == 0u ) ? 0.72f : 0.0f;
	}

	const WeatherContext batchWeather{ 0.65f, 278.0f, 11.0f, true };

	// Warm up global AllCoreTeam thread pool once BEFORE measuring zero-alloc steady state.
	AllCoreTeam& team = allCoreTeam();
	const uint32_t hwThreads = team.maxThreads();
	team.parallelForDeterministic( hwThreads, []( size_t ) {} );

	// 1T reference step.
	const auto t1Start = Clock::now();
	p1.stepBatchParallel( 0.10f, emOut1, &team, 1u );
	c1.stepBatchParallel( 0.10f, impIn, cmOut1, &team, 1u );
	d1.stepBatchParallel( 0.10f, 1.0f / 3600.0f, batchWeather, threats, sdOut1, &team, 1u );
	const auto t1End = Clock::now();
	const double batch1TUs = elapsedUs( t1Start, t1End );

	// 18T parallel step with strict 0-allocation verification!
	double batchNTUs = 0.0;
	const uint64_t steadyAllocs = measureAllocs( [&]() {
		const auto tNStart = Clock::now();
		p18.stepBatchParallel( 0.10f, emOut18, &team, hwThreads );
		c18.stepBatchParallel( 0.10f, impIn, cmOut18, &team, hwThreads );
		d18.stepBatchParallel( 0.10f, 1.0f / 3600.0f, batchWeather, threats, sdOut18, &team, hwThreads );
		const auto tNEnd = Clock::now();
		batchNTUs = elapsedUs( tNStart, tNEnd );
	} );
	require( steadyAllocs == 0u, "2,048-character 18-core batch tick must perform 0 heap allocations" );

	// Bit-exact 1T == 18T parity check across EVERY state & modulation struct!
	for ( uint32_t i = 0u; i < kBatchN; ++i ) {
		require( std::memcmp( &p1.state( i ), &p18.state( i ), sizeof( AffectiveState ) ) == 0,
				 "PersonalityEmotionSystem AffectiveState 1T vs 18T bit-exact mismatch" );
		require( std::memcmp( &emOut1[i], &emOut18[i], sizeof( EmotionModulation ) ) == 0,
				 "PersonalityEmotionSystem EmotionModulation 1T vs 18T bit-exact mismatch" );
		require( std::memcmp( &c1.momentum( i ), &c18.momentum( i ), sizeof( DuelMomentumState ) ) == 0,
				 "CombatStyleSystem DuelMomentumState 1T vs 18T bit-exact mismatch" );
		require( std::memcmp( &cmOut1[i], &cmOut18[i], sizeof( CombatDecisionModulation ) ) == 0,
				 "CombatStyleSystem CombatDecisionModulation 1T vs 18T bit-exact mismatch" );
		require( std::memcmp( &d1.drives( i ), &d18.drives( i ), sizeof( HomeostaticDrives ) ) == 0,
				 "DrivesAndSchedulesSystem HomeostaticDrives 1T vs 18T bit-exact mismatch" );
		require( std::memcmp( &d1.state( i ), &d18.state( i ), sizeof( ScheduleRuntimeState ) ) == 0,
				 "DrivesAndSchedulesSystem ScheduleRuntimeState 1T vs 18T bit-exact mismatch" );
		require( std::memcmp( &sdOut1[i], &sdOut18[i], sizeof( ScheduleDecision ) ) == 0,
				 "DrivesAndSchedulesSystem ScheduleDecision 1T vs 18T bit-exact mismatch" );
	}

	// Steady-state benchmark average over 200 iterations on 1T vs all cores.
	constexpr int kPerfIters = 200;
	const auto p1t0 = Clock::now();
	for ( int it = 0; it < kPerfIters; ++it ) {
		p1.stepBatchParallel( 0.016f, emOut1, &team, 1u );
		c1.stepBatchParallel( 0.016f, impIn, cmOut1, &team, 1u );
		d1.stepBatchParallel( 0.016f, 1.0f / 3600.0f, batchWeather, threats, sdOut1, &team, 1u );
	}
	const auto p1t1 = Clock::now();
	const auto pNt0 = Clock::now();
	for ( int it = 0; it < kPerfIters; ++it ) {
		p18.stepBatchParallel( 0.016f, emOut18, &team, hwThreads );
		c18.stepBatchParallel( 0.016f, impIn, cmOut18, &team, hwThreads );
		d18.stepBatchParallel( 0.016f, 1.0f / 3600.0f, batchWeather, threats, sdOut18, &team, hwThreads );
	}
	const auto pNt1 = Clock::now();
	const double avg1TUs = elapsedUs( p1t0, p1t1 ) / double( kPerfIters );
	const double avgNTUs = elapsedUs( pNt0, pNt1 ) / double( kPerfIters );

	// 5e. Exact Memory Audit (< 80 B personality, < 96 B combat, < 280 B combined, > 40x < UE 5.9).
	const double persBytesPerAgent = p18.bytesPerAgentAtCapacity();
	const double combatBytesPerFighter = c18.bytesPerFighterAtCapacity();
	const double drivesBytesPerNpcCore = d18.bytesPerNpcAtCapacity();
	const double totalCombinedBytes =
		double( p18.allocatedHeapBytes() + c18.allocatedHeapBytes() + d18.totalAllocatedHeapBytes() ) /
		double( kBatchN );
	const double ueCombinedRef =
		double( outPersCfg.ueReferenceBytesPerNpc + outCombatCfg.ueReferenceBytesPerFighter +
				outDrivesCfg.ueReferenceBytesPerNpc );
	const double memoryRatioVsUe = ueCombinedRef / totalCombinedBytes;

	require( persBytesPerAgent < 80.0, "PersonalityEmotionSystem must stay < 80 B/agent" );
	require( combatBytesPerFighter < 96.0, "CombatStyleSystem must stay < 96 B/fighter" );
	require( totalCombinedBytes < 280.0, "combined 3-subsystem heap footprint must stay < 280 B/character" );
	require( memoryRatioVsUe > 40.0, "combined memory must be > 40x smaller than UE 5.9 reference" );

	std::printf( "[PASS] 5. Configs, Upward Overrides, 1T==%uT Determinism, 0 Allocs & Memory Audit:\n",
				 hwThreads );
	std::printf(
		"       - 2,048-char combined tick: 1T=%.1f us (first=%.1f us) | %uT=%.1f us (first=%.1f us) | "
		"speedup=%.2fx | steady_allocs=%llu\n",
		avg1TUs, batch1TUs, hwThreads, avgNTUs, batchNTUs, ( avgNTUs > 0.0 ) ? ( avg1TUs / avgNTUs ) : 0.0,
		static_cast<unsigned long long>( steadyAllocs ) );
	std::printf(
		"       - Exact memory/char: Personality=%.1f B (core %zu B) + Combat=%.1f B (core %zu B) + "
		"Drives=%.1f B (total w/ shared schedules=%.1f B/char) => %.1f B/char (%.1fx < UE 5.9 %.0f B)\n",
		persBytesPerAgent, PersonalityEmotionSystem::persistentBytesPerAgent(), combatBytesPerFighter,
		CombatStyleSystem::persistentBytesPerFighter(), drivesBytesPerNpcCore,
		double( d18.totalAllocatedHeapBytes() ) / double( kBatchN ), totalCombinedBytes, memoryRatioVsUe,
		ueCombinedRef );
}

} // namespace

int main() {
	PersonalityAndEmotionConfig persCfg{};
	CombatStyleAndMotorQuirksConfig combatCfg{};
	DrivesAndSchedulesConfig drivesCfg{};

	testConfigsOverridesDeterminismAndMemory( persCfg, combatCfg, drivesCfg );
	testDivergentPersonalities( persCfg );
	testSeededSquadUniqueness();
	testCombatStyleAndMotorImperfection( combatCfg );
	testDrivesWeatherAndO1CatchUp( drivesCfg );

	std::printf( "\nALL CharacterPsychologyAndDrivesTest CHECKS PASSED!\n" );
	return 0;
}
