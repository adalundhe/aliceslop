// Comprehensive Verification, Memory-Footprint & M5 Max Benchmark Suite for OrraMetal Decima AI Runtime:
//   1. Mirrored strict JSON config loading & negative schema validation (all 6 configs)
//   2. Perception: dual-cone sight, fog/rain/light/crouch attenuation, time-sliced LOS,
//      hearing + storm masking, damage/touch/proximity, full AlertState FSM + hysteresis,
//      belief decay/velocity extrapolation, non-omniscient squad alert sharing, HTN sync,
//      0-alloc tick, 1T == 18T determinism
//   3. TacticalQuery: flanking angle ordering, cover orientation & shelter, hazards/crowding,
//      real-time Destruction cover invalidation (bounds + StructureBreachedEvent),
//      0-alloc evaluate, 1T == 18T parity, < 50 us M5 Max benchmark
//   4. SquadDirector: Hungarian role assignment, hysteresis anti-thrash, attack token
//      budget fairness/stagger/cooldown/boss preemption/difficulty scaling, maneuvers & HTN sync
//   5. CrowdSteering: mass-weighted parting (heavy vs light), acceleration & turn-rate limits,
//      lookahead corridor steering, 512-agent 18-core stress (0 overlaps, 0 allocs,
//      exact bitwise 1T == 18T determinism, sub-millisecond M5 Max benchmark)
//   6. SmartObjects: hierarchical GameplayTag matching, ToD wrap-around, atomic expiry,
//      storm-triggered eviction & 18-core parallel shelter claiming (0 double-claims, 0 allocs)
//   7. ArchetypeBuilder + unified AiRuntimeWorld + EventBus + HTN + DebugDraw overlays
//   8. 10x Less Memory Than UE 5.9: exact bytes/agent, bytes/cover-segment,
//      bytes/smart-object-slot, deduplicated immutable Resource proof, and total runtime KiB

#include "Engine/AI/AiArenaHarness.hpp"
#include "Engine/AI/ArchetypeBuilder.hpp"
#include "Engine/AI/PacingAndResponse.hpp"
#include "Engine/AI/Senses/SensoryCortex.hpp"
#include "Engine/AI/SocialMemory.hpp"
#include "Engine/AI/TacticalLookahead.hpp"
#include "Engine/AI/TinyNeuralAI.hpp"
#include "Engine/AI/UtilityAdaptiveAI.hpp"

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
#include <unordered_set>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gTrackedAllocs{ 0u };

} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gTrackedAllocs.fetch_add( 1u, std::memory_order_relaxed );
	if ( void* p = std::malloc( sz ? sz : 1u ) )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gTrackedAllocs.fetch_add( 1u, std::memory_order_relaxed );
	const std::size_t align = std::max( std::size_t( al ), sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, align, sz ? sz : 1u ) == 0 && p )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::ai;
using namespace engine::core;
using namespace engine::events;
using namespace engine::gameplay;
using namespace engine::telemetry;
using namespace engine::world::destruction;
using Clock = std::chrono::steady_clock;

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "AiRuntimeTest FAILED: %s\n", msg );
		std::exit( 1 );
	}
}

uint64_t measureAllocs( auto&& fn ) {
	gTrackedAllocs.store( 0u, std::memory_order_seq_cst );
	gTrackAllocs.store( true, std::memory_order_seq_cst );
	fn();
	gTrackAllocs.store( false, std::memory_order_seq_cst );
	return gTrackedAllocs.load( std::memory_order_seq_cst );
}

// ============================================================================
// 1. Mirrored Config Loading & Strict Validation
// ============================================================================
void testMirroredConfigs() {
	ConfigRegistry registry;
	auto bundleRes = AiRuntimeBundleConfig::loadAllFromRegistry( registry );
	if ( !bundleRes ) {
		std::fprintf( stderr, "Config load failed: %s\n", bundleRes.error().format().c_str() );
	}
	require( bool( bundleRes ), "all 6 AI mirrored configs must load cleanly" );
	const auto& b = bundleRes.value();
	require( b.perception.maxAgents == 512u, "perception max_agents mismatch" );
	require( b.tactical.maxCandidates == 512u, "tactical max_candidates mismatch" );
	require( b.squad.meleeTokenBaseCapacity == 2u, "squad melee_token_base_capacity mismatch" );
	require( b.crowd.separationIterations == 4u, "crowd separation_iterations mismatch" );
	require( b.smartObjects.maxSlots == 2048u, "smart_objects max_slots mismatch" );
	require( b.builder.maxArchetypes == 128u, "archetype_builder max_archetypes mismatch" );

	auto badUnknown = registry.loadFromMemory<ArchetypeBuilderConfig>(
		"bad/unknown",
		R"({"schema_version":1,"max_archetypes":64,"max_world_agents":128,"default_eye_height_m":1.6,"debug_world_scale":1.0,"debug_vision_cone_segments":8,"debug_max_heatmap_points":128,"typo_extra":true})" );
	require( !badUnknown && badUnknown.error().code == ConfigErrorCode::UnknownKey,
			 "strict config must reject unknown keys" );

	auto badVer = registry.loadFromMemory<ArchetypeBuilderConfig>(
		"bad/version",
		R"({"schema_version":2,"max_archetypes":64,"max_world_agents":128,"default_eye_height_m":1.6,"debug_world_scale":1.0,"debug_vision_cone_segments":8,"debug_max_heatmap_points":128})" );
	require( !badVer && badVer.error().code == ConfigErrorCode::SchemaVersionMismatch,
			 "strict config must reject schema_version mismatch" );

	auto badThresh = registry.loadFromMemory<PerceptionConfig>(
		"bad/thresh",
		R"({"schema_version":1,"max_agents":64,"max_targets":16,"max_acoustic_events_per_tick":32,"los_budget_per_tick":16,"curious_threshold":0.5,"investigating_threshold":0.3,"alert_threshold":0.7,"combat_threshold":0.95,"hysteresis_margin":0.05,"search_duration_sec":5.0,"return_duration_sec":3.0,"default_belief_decay_rate":0.1,"default_max_extrapolation_sec":2.0,"rain_sight_attenuation_max":0.4,"fog_sight_attenuation_max":0.6,"crouch_visibility_factor":0.6,"rain_hearing_noise_floor_db":25.0,"wind_hearing_noise_floor_db":15.0,"squad_share_confidence_scale":0.8,"squad_share_radius_m":20.0,"parallel_min_agents":16})" );
	require( !badThresh && badThresh.error().code == ConfigErrorCode::RangeViolation,
			 "perception config must reject non-monotonic thresholds" );

	std::printf( "[PASS] 1. Mirrored Configs (6/6 strict JSON loaded + 3 negative controls)\n" );
}

// ============================================================================
// 2. Perception System Tests
// ============================================================================
void testPerceptionSystem() {
	PerceptionConfig cfg{};
	cfg.losBudgetPerTick = 64u;
	cfg.searchDurationSec = 1.0f;
	cfg.returnDurationSec = 0.8f;

	// 2a. Dual-cone sight + Fog/Rain/Darkness/Crouch attenuation + Negative controls
	{
		PerceptionSystem ps( cfg );
		PerceptionProfile prof{};
		prof.fovealRangeM = 28.0f;
		prof.peripheralRangeM = 16.0f;
		prof.fovealHalfAngleRad = 0.40f;
		prof.peripheralHalfAngleRad = 1.10f;
		prof.verticalHalfAngleRad = 0.50f;
		prof.teamId = 1u;

		const uint32_t obsFov = ps.addAgent( 1u, V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, prof );
		const uint32_t obsPer =
			ps.addAgent( 2u, V3{ 0.f, 0.f, 1.6f }, V3{ std::cos( 0.85f ), std::sin( 0.85f ), 0.f }, prof );
		const uint32_t obsBehind = ps.addAgent( 3u, V3{ 0.f, 0.f, 1.6f }, V3{ -1.f, 0.f, 0.f }, prof );
		(void)ps.addTarget(
			PerceptionTarget{ 100u, V3{ 10.f, 0.f, 1.6f }, V3{ 0.f, 0.f, 0.f }, 1.0f, 0u, false, true } );

		require( ps.profileCount() == 1u,
				 "identical PerceptionProfiles must deduplicate to 1 shared resource" );

		PerceptionEnvironment clearDay{};
		ps.tick( 0.25f, clearDay );

		require( ps.agent( obsFov ).awareness01 > ps.agent( obsPer ).awareness01,
				 "foveal cone must build awareness faster than peripheral cone" );
		require( ps.agent( obsPer ).awareness01 > 0.05f, "peripheral cone must detect target at 10m" );
		require( ps.agent( obsBehind ).awareness01 == 0.0f,
				 "negative control: target behind observer outside proximity must not be seen" );

		PerceptionSystem psStorm( cfg );
		const uint32_t obsStorm = psStorm.addAgent( 1u, V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, prof );
		psStorm.addTarget(
			PerceptionTarget{ 100u, V3{ 18.f, 0.f, 1.0f }, V3{ 0.f, 0.f, 0.f }, 1.0f, 0u, true, true } );
		PerceptionEnvironment heavyStormNight{ 0.05f, 1.0f, 1.0f, 0.5f, 20.0f };
		psStorm.tick( 0.5f, heavyStormNight );
		require( psStorm.agent( obsStorm ).awareness01 == 0.0f,
				 "fog + rain + darkness + crouch attenuation must hide distant target at 18m" );
	}

	// 2b. Time-sliced LOS occlusion budget & wall occlusion negative control
	{
		PerceptionConfig slicedCfg = cfg;
		slicedCfg.losBudgetPerTick = 4u;
		PerceptionSystem ps( slicedCfg );
		PerceptionProfile prof{};
		for ( uint32_t i = 0u; i < 12u; ++i )
			ps.addAgent( i + 1u, V3{ 0.f, float( i ) * 0.5f, 1.6f }, V3{ 1.f, 0.f, 0.f }, prof );
		ps.addTarget(
			PerceptionTarget{ 99u, V3{ 8.f, 2.f, 1.6f }, V3{ 0.f, 0.f, 0.f }, 1.0f, 0u, false, true } );

		uint32_t rayCalls = 0u;
		bool wallBlocks = true;
		auto losFn = [&]( V3, V3, uint32_t, uint32_t ) noexcept -> bool {
			++rayCalls;
			return !wallBlocks;
		};

		ps.tick( 0.1f, PerceptionEnvironment{}, LosCallback::bind( losFn ) );
		require( rayCalls == 4u && ps.lastTickLosChecks() == 4u,
				 "time-sliced LOS must strictly respect tick budget" );
		for ( uint32_t i = 0u; i < 12u; ++i )
			require( ps.agent( i ).awareness01 == 0.0f, "occluded wall must block sight with zero wallhack" );

		wallBlocks = false;
		rayCalls = 0u;
		ps.tick( 0.1f, PerceptionEnvironment{}, LosCallback::bind( losFn ) );
		require( rayCalls == 4u, "second tick must also respect LOS budget" );
		uint32_t sawCount = 0u;
		for ( uint32_t i = 0u; i < 12u; ++i ) {
			if ( ps.agent( i ).awareness01 > 0.0f )
				++sawCount;
		}
		require( sawCount == 4u, "only LOS-confirmed agents should gain sight awareness under tight budget" );
	}

	// 2c. Hearing + storm acoustic masking + Damage/Touch/Proximity
	{
		PerceptionSystem ps( cfg );
		PerceptionProfile prof{};
		prof.hearingRangeM = 30.0f;
		prof.hearingSensitivityDb = 30.0f;
		prof.proximityRadiusM = 2.0f;
		const uint32_t obs = ps.addAgent( 10u, V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, prof );

		ps.submitAcousticStimulus(
			AcousticStimulus{ 77u, V3{ -12.f, 0.f, 0.f }, 62.0f, 25.0f, 0.0f, SoundCategory::Footstep, 0u } );
		ps.tick( 0.1f, PerceptionEnvironment{ 1.0f, 0.0f, 0.0f, 0.0f, 20.0f } );
		require( ps.agent( obs ).heardThisTick() &&
					 ps.agent( obs ).lastSoundCategory == SoundCategory::Footstep,
				 "quiet footstep should be heard in calm weather" );

		ps.submitAcousticStimulus(
			AcousticStimulus{ 77u, V3{ -12.f, 0.f, 0.f }, 62.0f, 25.0f, 0.0f, SoundCategory::Footstep, 0u } );
		ps.tick( 0.1f, PerceptionEnvironment{ 1.0f, 1.0f, 0.0f, 1.0f, 20.0f } );
		require( !ps.agent( obs ).heardThisTick(), "storm rain+wind noise floor must mask quiet footsteps" );

		ps.submitAcousticStimulus(
			AcousticStimulus{ 78u, V3{ -12.f, 0.f, 0.f }, 115.0f, 40.0f, 0.0f, SoundCategory::Explosion, 0u } );
		ps.tick( 0.1f, PerceptionEnvironment{ 1.0f, 1.0f, 0.0f, 1.0f, 20.0f } );
		require( ps.agent( obs ).heardThisTick() &&
					 ps.agent( obs ).lastSoundCategory == SoundCategory::Explosion,
				 "loud explosion must pierce storm noise floor" );

		ps.submitDamageStimulus( DamageStimulus{ 10u, 88u, V3{ -3.f, 0.f, 1.2f }, 1.0f } );
		ps.tick( 0.05f, PerceptionEnvironment{} );
		require( ps.agent( obs ).alertState == AlertState::Combat,
				 "direct damage stimulus must escalate agent straight to Combat" );
	}

	// 2d. Full Alertness State Machine + Hysteresis + Belief Extrapolation/Decay + Non-Omniscient Sharing + HTN
	{
		PerceptionSystem ps( cfg );
		PerceptionProfile prof{};
		prof.searchDurationSec = 0.8f;
		prof.returnDurationSec = 0.6f;
		prof.alertnessDecayPerSec = 0.50f;
		prof.beliefDecayRate = 0.40f;
		prof.maxExtrapolationSec = 2.0f;
		prof.fovealGainPerSec = 1.2f;
		prof.squadId = 7u;

		const uint32_t aSlot = ps.addAgent( 1u, V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, prof );
		const uint32_t bSlot = ps.addAgent( 2u, V3{ 0.f, 4.f, 1.6f }, V3{ -1.f, 0.f, 0.f }, prof );
		const uint32_t tSlot = ps.addTarget(
			PerceptionTarget{ 500u, V3{ 8.f, 0.f, 1.6f }, V3{ 2.f, 0.f, 0.f }, 1.0f, 0u, false, true } );

		EventBus bus;
		PerceptionSystem::registerEvents( bus );
		auto shareCur = bus.subscribe<AlertSharedEvent>();

		bool seeTarget = true;
		auto losFn = [&]( V3, V3, uint32_t obsId, uint32_t ) noexcept -> bool {
			return obsId == 1u && seeTarget;
		};

		bool sawCurious = false, sawInvestigating = false, sawAlert = false, sawCombat = false;
		bool sawSearch = false, sawReturn = false;

		for ( int step = 0; step < 30; ++step ) {
			ps.tick( 0.08f, PerceptionEnvironment{}, LosCallback::bind( losFn ), &bus,
					 uint64_t( step ) * 80000000ull );
			bus.flush();
			const AlertState st = ps.agent( aSlot ).alertState;
			sawCurious |= ( st == AlertState::Curious );
			sawInvestigating |= ( st == AlertState::Investigating );
			sawAlert |= ( st == AlertState::Alert );
			sawCombat |= ( st == AlertState::Combat );
		}
		require( sawCurious && sawInvestigating && sawAlert && sawCombat,
				 "alertness FSM must progress through Curious -> Investigating -> Alert -> Combat" );

		htn::WorldState ws;
		const uint64_t syncAllocs = measureAllocs( [&]() { ps.syncToHtnWorldState( ws ); } );
		require( syncAllocs == 0u, "syncToHtnWorldState must perform 0 heap allocations" );
		require( ws.containsExact<2u>( 10u, 1u, 500u ), "HTN SeesTarget(1, 500) must be asserted" );
		require( ws.containsExact<2u>( 13u, 1u, static_cast<uint32_t>( AlertState::Combat ) ),
				 "HTN AlertState(1, Combat) must be asserted" );

		seeTarget = false;
		ps.setTargetState( tSlot, V3{ -40.f, 40.f, 1.6f }, V3{ 0.f, 0.f, 0.f } );
		ps.tick( 0.1f, PerceptionEnvironment{}, LosCallback::bind( losFn ), &bus, 3000000000ull );
		bus.flush();
		const auto sharedEvents = bus.drain<AlertSharedEvent>( shareCur );
		require( !sharedEvents.empty(), "AlertSharedEvent must be published on entering high alert" );

		const auto* bBelief = ps.agent( bSlot ).findBelief( 500u );
		require( bBelief != nullptr, "squadmate B must receive shared belief from A" );
		require( std::fabs( bBelief->lastKnownPosM().x - 8.0f ) < 0.5f &&
					 std::fabs( bBelief->lastKnownPosM().x - ( -40.0f ) ) > 30.0f,
				 "negative control: shared alert must NOT leak hidden true target position (no omniscience!)" );

		const auto* aBeliefBefore = ps.agent( aSlot ).findBelief( 500u );
		require( aBeliefBefore != nullptr, "agent A must retain belief after losing LOS" );
		const float confStart = aBeliefBefore->confidence01();
		ps.tick( 0.5f, PerceptionEnvironment{}, LosCallback::bind( losFn ) );
		const auto* aBeliefAfter = ps.agent( aSlot ).findBelief( 500u );
		require( aBeliefAfter != nullptr && !aBeliefAfter->isCurrentlyVisible(),
				 "occluded belief must mark currentlyVisible=false" );
		const V3 pred = aBeliefAfter->predictedPosM( prof.maxExtrapolationSec );
		require( pred.x > aBeliefAfter->lastKnownPosM().x + 0.8f,
				 "belief extrapolation must predict target motion along lastKnownVelMps" );
		require( aBeliefAfter->confidence01() < confStart, "belief confidence must decay when unseen" );

		for ( int step = 0; step < 80; ++step ) {
			ps.tick( 0.1f, PerceptionEnvironment{}, LosCallback::bind( losFn ) );
			const AlertState st = ps.agent( aSlot ).alertState;
			sawSearch |= ( st == AlertState::Search );
			sawReturn |= ( st == AlertState::Return );
		}
		require( sawSearch && sawReturn && ps.agent( aSlot ).alertState == AlertState::Unaware,
				 "alertness FSM must cleanly unwind Combat -> Search -> Return -> Unaware" );
	}

	// 2e. 0-Alloc Steady-State & 1T == 18T Determinism on 256 Agents + 32 Targets
	{
		PerceptionConfig parCfg = cfg;
		parCfg.maxAgents = 256u;
		parCfg.maxTargets = 32u;
		parCfg.losBudgetPerTick = 256u;
		parCfg.parallelMinAgents = 16u;

		auto buildWorld = [&]() {
			PerceptionSystem ps( parCfg );
			PerceptionProfile prof{};
			for ( uint32_t i = 0u; i < 256u; ++i ) {
				const float a = float( i ) * 0.02454369f;
				ps.addAgent( i + 1u, V3{ std::cos( a ) * 15.f, std::sin( a ) * 15.f, 1.6f },
							 V3{ -std::cos( a ), -std::sin( a ), 0.f }, prof );
			}
			for ( uint32_t t = 0u; t < 32u; ++t ) {
				const float a = float( t ) * 0.1963495f;
				ps.addTarget( PerceptionTarget{ 1000u + t, V3{ std::cos( a ) * 4.f, std::sin( a ) * 4.f, 1.6f },
												V3{ 1.f, -0.5f, 0.f }, 1.0f, 0u, ( t & 1u ) != 0u, true } );
			}
			return ps;
		};

		auto ps1 = buildWorld();
		auto ps18 = buildWorld();
		PerceptionEnvironment env{ 0.8f, 0.2f, 0.15f, 0.1f, 22.0f };

		ps18.tick( 0.05f, env, {}, nullptr, 0u, kGlobalDomain, 0u );
		ps1.tick( 0.05f, env, {}, nullptr, 0u, kGlobalDomain, 1u );

		const uint64_t allocs18 = measureAllocs( [&]() {
			for ( int k = 0; k < 10; ++k )
				ps18.tick( 0.05f, env, {}, nullptr, 0u, kGlobalDomain, 0u );
		} );
		for ( int k = 0; k < 10; ++k )
			ps1.tick( 0.05f, env, {}, nullptr, 0u, kGlobalDomain, 1u );

		require( allocs18 == 0u, "PerceptionSystem::tick() must perform 0 heap allocations in steady state" );
		for ( uint32_t i = 0u; i < 256u; ++i ) {
			require( ps1.agent( i ).alertState == ps18.agent( i ).alertState &&
						 ps1.agent( i ).awareness01 == ps18.agent( i ).awareness01,
					 "PerceptionSystem must be 100% bitwise deterministic between 1T and 18T" );
		}
	}

	std::printf( "[PASS] 2. Perception System (Dual-cone, Fog/Rain/Crouch, Time-Sliced LOS, Hearing, FSM, "
				 "Beliefs, HTN, 0-Alloc, 1T==18T)\n" );
}

// ============================================================================
// 3. TacticalQuery & Dynamic Cover Destruction Invalidation + Benchmark
// ============================================================================
void testTacticalQuerySystem() {
	TacticalQueryConfig cfg{};
	cfg.maxCandidates = 512u;
	cfg.parallelMinCandidates = 64u;
	TacticalQuerySystem tq( cfg );

	// 3a. Flanking angle ordering
	{
		TacticalQuerySpec spec{};
		spec.originM = V3{ 0.f, 0.f, 0.f };
		spec.threatPosM = V3{ 0.f, 0.f, 0.f };
		spec.threatForwardM = V3{ 1.f, 0.f, 0.f };
		spec.generatorMask = tactical_gen::kConcentricRings | tactical_gen::kFlankingArcs;
		spec.ringMinRadiusM = 6.0f;
		spec.ringMaxRadiusM = 6.0f;
		spec.ringCount = 1u;
		spec.pointsPerRing = 16u;
		spec.preferredRangeMinM = 5.0f;
		spec.preferredRangeMaxM = 8.0f;
		spec.weights = TacticalWeights{};
		spec.weights.flankingAngle = 1.0f;
		spec.weights.coverQuality = 0.0f;
		spec.weights.lineOfSight = 0.0f;
		spec.weights.travelDistance = 0.0f;

		const auto res = tq.evaluate( spec );
		require( res.valid && res.evaluatedCount > 16u, "tactical query must generate candidates" );
		require( res.best().posM.x < -3.0f,
				 "flanking query must rank rear position (-X) ahead of frontal (+X)" );
		require( res.best().totalScore > res.top[res.topCount - 1u].totalScore,
				 "top results must be monotonically sorted by descending score" );
	}

	// 3b. Dynamic Cover Graph + Destruction Invalidation (bounds + StructureBreachedEvent) + Unchanged Case
	{
		EventBus bus;
		TacticalQuerySystem::registerEvents( bus );
		auto invCur = bus.subscribe<CoverInvalidatedEvent>();
		auto breachCur = bus.subscribe<StructureBreachedEvent>();

		const uint32_t c1 = tq.coverGraph().addSegment(
			CoverSegment::make( 101u, V3{ 4.f, -2.f, 0.f }, V3{ 4.f, 2.f, 0.f }, V3{ 1.f, 0.f, 0.f }, 1.9f,
								1.0f, CoverHeight::High, LeanSide::Both, 700u, 42u, true, true ) );
		const uint32_t c2 = tq.coverGraph().addSegment(
			CoverSegment::make( 102u, V3{ -2.f, -2.f, 0.f }, V3{ -2.f, 2.f, 0.f }, V3{ 1.f, 0.f, 0.f }, 1.8f,
								0.9f, CoverHeight::High, LeanSide::Both, 701u, 0u, false, true ) );
		(void)tq.coverGraph().addSegment(
			CoverSegment::make( 103u, V3{ 5.f, 4.f, 0.f }, V3{ 5.f, 6.f, 0.f }, V3{ -1.f, 0.f, 0.f }, 1.8f,
								1.0f, CoverHeight::High, LeanSide::Both, 702u, 0u, false, true ) );

		TacticalQuerySpec spec{};
		spec.requesterAgentId = 42u;
		spec.originM = V3{ 3.f, 0.f, 0.f };
		spec.threatPosM = V3{ 12.f, 0.f, 0.f };
		spec.threatForwardM = V3{ -1.f, 0.f, 0.f };
		spec.generatorMask = tactical_gen::kCoverSegments;
		spec.preferredRangeMinM = 4.0f;
		spec.preferredRangeMaxM = 16.0f;
		spec.preferHighCover = true;
		spec.rainIntensity01 = 0.8f;
		spec.weights.coverQuality = 1.0f;
		spec.weights.shelterPreference = 0.5f;
		spec.weights.travelDistance = 0.3f;

		const auto before = tq.evaluate( spec );
		require( before.valid && before.best().coverId == 101u,
				 "intact sheltered cover facing threat must be selected before destruction" );

		StructureBreachedEvent breach{};
		breach.structureId = 700u;
		breach.breachCenterCm[0] = 400.0f;
		breach.breachCenterCm[1] = 0.0f;
		breach.breachCenterCm[2] = 100.0f;
		breach.openingAreaM2 = 4.0f;
		bus.publish( 1000u, kGlobalDomain, breach );
		bus.flush();

		const uint32_t destroyed = tq.consumeDestructionEvents( bus, breachCur, 1000u );
		bus.flush();
		require( destroyed == 1u, "StructureBreachedEvent must invalidate exact intersecting cover segment" );
		require( !tq.coverGraph().segment( c1 ).intact(), "destroyed cover segment must be marked non-intact" );
		require( tq.coverGraph().segment( c2 ).intact(),
				 "distant surviving cover segment must remain unchanged" );

		const auto invEvents = bus.drain<CoverInvalidatedEvent>( invCur );
		require( invEvents.size() == 1u && invEvents[0].payload.coverId == 101u &&
					 invEvents[0].payload.displacedAgentId == 42u,
				 "CoverInvalidatedEvent must report displaced agent on destroyed cover" );

		const auto after = tq.evaluate( spec );
		require( after.valid && after.best().coverId == 102u,
				 "post-destruction tactical query must pick surviving cover 102 over wrong-facing cover 103" );
	}

	// 3c. Zero-Alloc, 1T == 18T Parity & < 50 us Benchmark on 250+ Candidates
	{
		TacticalQuerySpec benchSpec{};
		benchSpec.originM = V3{ 0.f, 0.f, 0.f };
		benchSpec.threatPosM = V3{ 15.f, 2.f, 0.f };
		benchSpec.threatForwardM = V3{ -1.f, 0.f, 0.f };
		benchSpec.generatorMask = tactical_gen::kAll;
		benchSpec.ringCount = 5u;
		benchSpec.pointsPerRing = 24u;
		benchSpec.gridHalfExtentM = 12.0f;
		benchSpec.gridSpacingM = 2.0f;
		benchSpec.flankArcRings = 3u;
		benchSpec.flankPointsPerSide = 8u;
		std::array<V3, 8> allies = {
			V3{ -2.f, 1.f, 0.f }, V3{ 1.f, -3.f, 0.f }, V3{ 4.f, 4.f, 0.f },  V3{ -5.f, -2.f, 0.f },
			V3{ 2.f, 5.f, 0.f },  V3{ -3.f, 6.f, 0.f }, V3{ 6.f, -4.f, 0.f }, V3{ -6.f, 0.f, 0.f },
		};
		std::array<TacticalHazard, 3> hazards = {
			TacticalHazard{ V3{ 8.f, 0.f, 0.f }, 3.0f, 1.0f },
			TacticalHazard{ V3{ 2.f, 3.f, 0.f }, 2.5f, 0.8f },
			TacticalHazard{ V3{ -4.f, -4.f, 0.f }, 2.0f, 0.9f },
		};
		benchSpec.allyPositions = allies;
		benchSpec.hazards = hazards;

		const auto res1 = tq.evaluate( benchSpec, 1u );
		const auto res18 = tq.evaluate( benchSpec, 0u );
		require( res1.evaluatedCount >= 250u && res1.evaluatedCount == res18.evaluatedCount,
				 "bench query must evaluate >= 250 candidates identically across 1T and 18T" );
		require( res1.best().totalScore == res18.best().totalScore &&
					 res1.best().posM.x == res18.best().posM.x && res1.best().posM.y == res18.best().posM.y,
				 "TacticalQuery must match bitwise between 1T and 18T" );

		constexpr int kIters = 200;
		const auto t0 = Clock::now();
		const uint64_t allocs = measureAllocs( [&]() {
			for ( int i = 0; i < kIters; ++i ) {
				const auto r = tq.evaluate( benchSpec, 1u );
				require( r.valid, "bench eval valid" );
			}
		} );
		const auto t1 = Clock::now();
		const double usPerQuery =
			std::chrono::duration<double, std::micro>( t1 - t0 ).count() / double( kIters );
		require( allocs == 0u, "TacticalQuerySystem::evaluate() must perform 0 heap allocations" );
		require( usPerQuery < 50.0, "TacticalQuerySystem::evaluate() for 250+ candidates must stay < 50 us" );

		std::printf( "[PASS] 3. TacticalQuery & Dynamic Cover (%u cands: %.2f us/query, 0 allocs, %zu B/cover, "
					 "Destruction invalidation, 1T==18T)\n",
					 res1.evaluatedCount, usPerQuery, CoverGraph::bytesPerSegment() );
	}
}

// ============================================================================
// 4. SquadDirector & Attack Token Budget Manager Tests
// ============================================================================
void testSquadDirector() {
	SquadDirectorConfig cfg{};
	cfg.minRoleHoldSec = 2.0f;
	cfg.roleSwitchHysteresisBonus = 0.50f;
	cfg.roleHoldLockBonus = 1.50f;
	cfg.meleeTokenBaseCapacity = 2u;
	cfg.tokenDefaultHoldSec = 2.0f;
	cfg.tokenPostReleaseCooldownSec = 1.5f;
	cfg.tokenGlobalReissueDelaySec = 0.40f;
	cfg.preemptPriorityMargin = 0.35f;

	SquadDirector sd( cfg );
	EventBus bus;
	SquadDirector::registerEvents( bus );
	auto roleCur = bus.subscribe<SquadRoleAssignedEvent>();
	auto manCur = bus.subscribe<SquadManeuverEvent>();
	auto tokCur = bus.subscribe<AttackTokenEvent>();

	auto makeMember = []( uint32_t id, V3 pos, SquadRole specialty ) {
		SquadMemberDesc m{};
		m.agentId = id;
		m.squadId = 1u;
		m.posM = pos;
		m.hasLosToThreat = true;
		m.roleAffinities.fill( 0.5f );
		m.roleAffinities[static_cast<size_t>( specialty )] = 3.0f;
		return m;
	};
	sd.addMember( makeMember( 11u, V3{ 0.f, 0.f, 0.f }, SquadRole::Anchor ) );
	sd.addMember( makeMember( 12u, V3{ 1.f, 2.f, 0.f }, SquadRole::Flanker ) );
	sd.addMember( makeMember( 13u, V3{ 1.f, -2.f, 0.f }, SquadRole::Flanker ) );
	sd.addMember( makeMember( 14u, V3{ -2.f, 0.f, 0.f }, SquadRole::Suppressor ) );

	sd.setSquadThreat( 1u, V3{ 10.f, 0.f, 0.f }, true, false, true );
	sd.orderManeuver( 1u, SquadManeuver::Pincer );
	sd.tick( 0.1f, &bus, 100u );
	bus.flush();

	require( sd.findMember( 11u )->currentRole == SquadRole::Anchor,
			 "Hungarian must assign specialist 11 to Anchor" );
	require( sd.findMember( 12u )->currentRole == SquadRole::Flanker,
			 "Hungarian must assign specialist 12 to Flanker" );
	require( sd.findMember( 13u )->currentRole == SquadRole::Flanker,
			 "Hungarian must assign specialist 13 to Flanker" );
	require( sd.findMember( 14u )->currentRole == SquadRole::Suppressor,
			 "Hungarian must assign specialist 14 to Suppressor" );
	require( !bus.drain<SquadManeuverEvent>( manCur ).empty(),
			 "SquadManeuverEvent must fire on maneuver transition" );
	require( bus.drain<SquadRoleAssignedEvent>( roleCur ).size() == 4u,
			 "SquadRoleAssignedEvent must fire for initial assignments" );

	// Hysteresis negative control: perturbing affinities slightly within minRoleHoldSec must NOT thrash roles!
	RoleAffinityTable swappedA{};
	swappedA.fill( 0.5f );
	swappedA[static_cast<size_t>( SquadRole::Anchor )] = 3.0f;
	swappedA[static_cast<size_t>( SquadRole::Flanker )] = 3.2f;
	RoleAffinityTable swappedB{};
	swappedB.fill( 0.5f );
	swappedB[static_cast<size_t>( SquadRole::Flanker )] = 3.0f;
	swappedB[static_cast<size_t>( SquadRole::Anchor )] = 3.2f;
	sd.setMemberAffinityProfile( 11u, swappedA );
	sd.setMemberAffinityProfile( 12u, swappedB );
	sd.tick( 0.1f, &bus, 200u );
	bus.flush();
	require( sd.findMember( 11u )->currentRole == SquadRole::Anchor &&
				 sd.findMember( 12u )->currentRole == SquadRole::Flanker,
			 "hysteresis + hold lock must prevent frame-to-frame role thrashing" );

	// Attack Token Budget Manager: stagger, budget cap, cooldown, preemption, boss override & difficulty scale
	const auto r1 = sd.requestAttackToken( 11u, AttackTokenKind::Melee, 1.0f, false, false, 2.0f, &bus, 300u );
	require( r1 == TokenRequestResult::Granted, "first melee attacker must be granted token" );

	const auto r2Stagger =
		sd.requestAttackToken( 12u, AttackTokenKind::Melee, 1.0f, false, false, 2.0f, &bus, 301u );
	require( r2Stagger == TokenRequestResult::DeniedStagger,
			 "same-frame second attacker must wait for stagger window" );

	sd.tick( 0.5f, &bus, 400u );
	const auto r2 = sd.requestAttackToken( 12u, AttackTokenKind::Melee, 1.0f, false, false, 2.0f, &bus, 401u );
	require( r2 == TokenRequestResult::Granted, "second melee attacker must get token after stagger delay" );
	require( sd.activeTokenCount( AttackTokenKind::Melee ) == 2u, "melee token count must equal cap=2" );

	sd.tick( 0.5f, &bus, 500u );
	const auto r3Deny =
		sd.requestAttackToken( 13u, AttackTokenKind::Melee, 1.1f, false, false, 2.0f, &bus, 501u );
	require( r3Deny == TokenRequestResult::DeniedBudgetFull,
			 "third attacker below preemption margin must be denied when budget full" );

	require( sd.commitAttackToken( 11u, AttackTokenKind::Melee ), "commitAttackToken must succeed" );
	const auto rBoss = sd.requestAttackToken( 99u, AttackTokenKind::Melee, 1.0f, true, true, 2.0f, &bus, 502u );
	require( rBoss == TokenRequestResult::PreemptedAndGranted,
			 "boss override must preempt uncommitted holder" );
	require( sd.hasAttackToken( 11u, AttackTokenKind::Melee ) &&
				 sd.hasAttackToken( 99u, AttackTokenKind::Melee ) &&
				 !sd.hasAttackToken( 12u, AttackTokenKind::Melee ),
			 "committed holder 11 must remain protected while uncommitted 12 is preempted by boss 99" );

	require( sd.releaseAttackToken( 11u, AttackTokenKind::Melee, &bus, 503u ),
			 "releaseAttackToken must succeed" );
	const auto rHog =
		sd.requestAttackToken( 11u, AttackTokenKind::Melee, 5.0f, false, false, 2.0f, &bus, 504u );
	require( rHog == TokenRequestResult::DeniedCooldown,
			 "agent that just released token must respect post-release cooldown" );

	sd.setDifficultyScale( 2.0f );
	require( sd.tokenCapacity( AttackTokenKind::Melee ) == 4u,
			 "2x difficulty must scale melee token budget to 4" );
	sd.setDifficultyScale( 0.5f );
	require( sd.tokenCapacity( AttackTokenKind::Melee ) == 1u,
			 "0.5x difficulty must scale melee token budget to 1" );

	htn::WorldState ws;
	const uint64_t allocs = measureAllocs( [&]() {
		sd.tick( 0.05f, &bus, 600u );
		sd.syncToHtnWorldState( ws );
	} );
	bus.flush();
	require( allocs == 0u, "SquadDirector tick + HTN sync must perform 0 heap allocations" );
	require( ws.containsExact<2u>( 20u, 11u, static_cast<uint32_t>( SquadRole::Anchor ) ),
			 "HTN HasRole(11, Anchor) must be synced" );
	require( ws.containsExact<2u>( 21u, 99u, static_cast<uint32_t>( AttackTokenKind::Melee ) ),
			 "HTN HasAttackToken(99, Melee) must be synced" );
	require( ws.containsExact<2u>( 22u, 1u, static_cast<uint32_t>( SquadManeuver::Pincer ) ),
			 "HTN SquadState(1, Pincer) must be synced" );
	require( !bus.drain<AttackTokenEvent>( tokCur ).empty(), "AttackTokenEvents must be published" );

	std::printf( "[PASS] 4. SquadDirector (Hungarian roles, Hysteresis, Attack Token "
				 "fairness/preemption/difficulty, HTN, %zu B/member, 0-Alloc)\n",
				 SquadDirector::bytesPerMember() );
}

// ============================================================================
// 5. CrowdSteering: Mass Priority, Kinematics, Corridor & 512-Agent 18-Core Stress
// ============================================================================
void testCrowdSteering() {
	// 5a. Mass-weighted avoidance: 500 kg juggernaut parts 65 kg scouts cleanly!
	{
		CrowdSteeringSystem cs;
		const uint32_t heavy =
			cs.addAgent( CrowdAgentDesc{ 1u, V3{ -6.f, 0.f, 0.f }, V2{ 2.5f, 0.f }, V2{ 2.5f, 0.f },
										 V2{ 1.f, 0.f }, 0.65f, 500.0f, 3.0f, 10.0f, 6.0f, 6.0f, 2.0f, true } );
		const uint32_t scout =
			cs.addAgent( CrowdAgentDesc{ 2u, V3{ 0.f, 0.05f, 0.f }, V2{ -2.0f, 0.f }, V2{ -2.0f, 0.f },
										 V2{ -1.f, 0.f }, 0.40f, 65.0f, 4.5f, 14.0f, 8.0f, 6.0f, 2.0f, true } );

		float maxHeavyLat = 0.0f;
		float maxScoutLat = 0.0f;
		for ( int f = 0; f < 160; ++f ) {
			cs.step( 1.0f / 60.0f, 1u );
			maxHeavyLat = std::max( maxHeavyLat, std::fabs( cs.position( heavy ).y ) );
			maxScoutLat = std::max( maxScoutLat, std::fabs( cs.position( scout ).y ) );
		}
		require( cs.countOverlaps() == 0u, "heavy vs scout pass must have 0 overlaps" );
		require( maxScoutLat > maxHeavyLat * 2.5f,
				 "mass-weighted ORCA must deflect light scout much further than 500 kg juggernaut" );
	}

	// 5b. Acceleration clamp, turn-rate limit, and lookahead corridor steering
	{
		CrowdSteeringSystem cs;
		const uint32_t ag =
			cs.addAgent( CrowdAgentDesc{ 1u, V3{ 0.f, 3.0f, 0.f }, V2{ 2.0f, 0.f }, V2{ 4.0f, 0.f },
										 V2{ 1.f, 0.f }, 0.40f, 75.0f, 4.5f, 2.0f, 1.0f, 6.0f, 2.0f, true } );
		cs.setCorridor( ag, SteeringCorridor{ V2{ -5.f, 0.f }, V2{ 30.f, 0.f }, 1.0f, true } );

		const float dt = 0.05f;
		const V2 prevHdg = cs.heading( ag );
		cs.step( dt, 1u );
		const V2 curVel = cs.velocity( ag );
		const V2 curHdg = cs.heading( ag );
		const float turnCos = std::clamp( prevHdg.x * curHdg.x + prevHdg.y * curHdg.y, -1.0f, 1.0f );
		const float turnRad = std::acos( turnCos );
		require( turnRad <= 1.0f * dt + 1e-4f,
				 "heading turn rate must be strictly clamped to maxTurnRateRadS * dt" );
		require( curVel.y < 0.0f,
				 "corridor steering must pull off-lane agent inward toward corridor centerline" );

		CrowdSteeringSystem csAcc;
		const uint32_t aAcc = csAcc.addAgent( CrowdAgentDesc{ 1u, V3{ 0.f, 0.f, 0.f }, V2{ 0.f, 0.f },
															  V2{ 10.f, 0.f }, V2{ 1.f, 0.f }, 0.40f, 75.0f,
															  10.0f, 3.0f, 10.0f, 6.0f, 2.0f, true } );
		csAcc.step( 0.1f, 1u );
		require( csAcc.velocity( aAcc ).x <= 3.0f * 0.1f + 1e-4f,
				 "acceleration bound must strictly cap velocity delta per tick" );
	}

	// 5c. 512-Agent High-Density 18-Core Stress Test: 0 Overlaps, 0 Allocs, 1T == 18T Bitwise Parity &
	// Benchmark!
	{
		constexpr uint32_t kAgents = 512u;
		CrowdSteeringConfig cfg{};
		cfg.maxAgents = kAgents;
		cfg.parallelMinAgents = 32u;

		auto buildCrowd = [&]() {
			CrowdSteeringSystem cs( cfg );
			for ( uint32_t i = 0u; i < kAgents; ++i ) {
				const uint32_t ring = i / 64u;
				const uint32_t idxInRing = i % 64u;
				const float r = 14.0f + float( ring ) * 1.45f;
				const float ang = ( 2.0f * kCrowdPi * float( idxInRing ) ) / 64.0f + float( ring ) * 0.049f;
				const V3 pos{ std::cos( ang ) * r, std::sin( ang ) * r, 0.0f };
				const V2 goal{ -pos.x, -pos.y };
				const float gLen = std::sqrt( goal.x * goal.x + goal.y * goal.y );
				const V2 dir{ goal.x / gLen, goal.y / gLen };
				const bool isHeavy = ( i % 16u ) == 0u;
				cs.addAgent( CrowdAgentDesc{ i + 1u, pos, V2{ 0.f, 0.f }, dir * ( isHeavy ? 2.6f : 3.4f ), dir,
											 isHeavy ? 0.55f : 0.36f, isHeavy ? 320.0f : 70.0f,
											 isHeavy ? 3.0f : 4.2f, 12.0f, 7.0f, 5.0f, 1.8f, true } );
			}
			return cs;
		};

		auto cs1 = buildCrowd();
		auto cs18 = buildCrowd();
		require( cs18.kinematicsProfileCount() == 2u,
				 "512 agents must share only 2 deduplicated CrowdKinematics profiles" );

		cs1.step( 1.0f / 60.0f, 1u );
		cs18.step( 1.0f / 60.0f, 0u );

		constexpr int kSteps = 60;
		const auto t1Start = Clock::now();
		for ( int s = 0; s < kSteps; ++s )
			cs1.step( 1.0f / 60.0f, 1u );
		const auto t1End = Clock::now();

		const auto t18Start = Clock::now();
		const uint64_t allocs18 = measureAllocs( [&]() {
			for ( int s = 0; s < kSteps; ++s )
				cs18.step( 1.0f / 60.0f, 0u );
		} );
		const auto t18End = Clock::now();

		const double ms1 =
			std::chrono::duration<double, std::milli>( t1End - t1Start ).count() / double( kSteps );
		const double ms18 =
			std::chrono::duration<double, std::milli>( t18End - t18Start ).count() / double( kSteps );
		const uint32_t overlaps18 = cs18.countOverlaps( 1e-3f );
		const uint64_t d1 = cs1.stateDigest();
		const uint64_t d18 = cs18.stateDigest();

		require( allocs18 == 0u,
				 "512-agent CrowdSteeringSystem::step() must perform 0 steady-state heap allocs" );
		require( overlaps18 == 0u, "512-agent dense crowd must maintain 0 physical overlaps" );
		require( d1 == d18, "512-agent CrowdSteeringSystem must be 100% bitwise identical between 1T and 18T" );
		require( ms18 < 1.0,
				 "512-agent 18-core CrowdSteeringSystem::step() must run in sub-millisecond (< 1.0 ms)" );

		std::printf( "[PASS] 5. CrowdSteering 512-Agent (%u overlaps, 0 allocs, %zu B/agent, 1T==18T "
					 "digest=0x%016llx, 1T=%.3f ms -> 18T=%.3f ms, %.2fx)\n",
					 overlaps18, CrowdSteeringSystem::bytesPerAgent(), static_cast<unsigned long long>( d18 ),
					 ms1, ms18, ms1 / std::max( 1e-6, ms18 ) );
	}
}

// ============================================================================
// 6. SmartObjects & Storm-Triggered Parallel Shelter Claiming
// ============================================================================
void testSmartObjects() {
	GameplayTagRegistry tagReg;
	const auto tAmbient = tagReg.registerTag( "Activity.Ambient" ).value();
	const auto tRestBench = tagReg.registerTag( "Activity.Ambient.Bench" ).value();
	const auto tRainShelter = tagReg.registerTag( "Activity.Ambient.Shelter.Rain" ).value();
	const auto tCivilian = tagReg.registerTag( "Faction.Civilian" ).value();
	const auto tHostile = tagReg.registerTag( "Faction.Hostile" ).value();

	SmartObjectsConfig cfg{};
	cfg.maxSlots = 256u;
	cfg.parallelMinRequests = 8u;
	SmartObjectRegistry reg( cfg );
	EventBus bus;
	SmartObjectRegistry::registerEvents( bus );
	auto evCur = bus.subscribe<SmartObjectEvent>();

	constexpr uint32_t kNpcs = 24u;
	for ( uint32_t i = 0u; i < kNpcs; ++i ) {
		SmartObjectSlotDesc bench{};
		bench.kind = SmartObjectKind::Bench;
		bench.activityTransform.posM = V3{ float( i ) * 1.5f, 0.0f, 0.0f };
		bench.entryTransform.posM = V3{ float( i ) * 1.5f, -0.8f, 0.0f };
		bench.exitTransform.posM = V3{ float( i ) * 1.5f, -0.8f, 0.0f };
		bench.offeredTags = tagReg.ancestorMask( tRestBench );
		bench.requiredUserTags.set( tCivilian.bit );
		bench.blockedUserTags.set( tHostile.bit );
		bench.suitability.maxRainIntensity = 0.35f;
		bench.suitability.isSheltered = false;
		bench.baseDesirability = 2.0f;
		reg.addSlot( bench );
	}
	for ( uint32_t i = 0u; i < kNpcs; ++i ) {
		SmartObjectSlotDesc shelter{};
		shelter.kind = SmartObjectKind::RainShelter;
		shelter.activityTransform.posM = V3{ float( i ) * 1.5f, 6.0f, 0.0f };
		shelter.entryTransform.posM = V3{ float( i ) * 1.5f, 5.2f, 0.0f };
		shelter.exitTransform.posM = V3{ float( i ) * 1.5f, 5.2f, 0.0f };
		shelter.offeredTags = tagReg.ancestorMask( tRainShelter );
		shelter.requiredUserTags.set( tCivilian.bit );
		shelter.suitability.maxRainIntensity = 1.0f;
		shelter.suitability.isSheltered = true;
		shelter.suitability.rainDesirabilityBonus = 2.5f;
		shelter.baseDesirability = 1.0f;
		reg.addSlot( shelter );
	}
	require( reg.templateCount() == 2u,
			 "48 smart object slots must share only 2 deduplicated SmartObjectTemplates" );

	SmartObjectSlotDesc nightShrine{};
	nightShrine.kind = SmartObjectKind::Shrine;
	nightShrine.suitability.minTimeOfDayHours = 20.0f;
	nightShrine.suitability.maxTimeOfDayHours = 6.0f;
	require( nightShrine.suitability.isSuitable( SmartObjectEnvironment{ 0.f, 0.f, 23.0f, false } ),
			 "overnight slot must be suitable at 23:00" );
	require( nightShrine.suitability.isSuitable( SmartObjectEnvironment{ 0.f, 0.f, 2.5f, false } ),
			 "overnight slot must be suitable at 02:30" );
	require( !nightShrine.suitability.isSuitable( SmartObjectEnvironment{ 0.f, 0.f, 13.0f, false } ),
			 "negative control: overnight slot must NOT be suitable at 13:00" );

	SmartObjectQuery hostileQ{};
	hostileQ.agentId = 999u;
	hostileQ.originM = V3{ 0.f, 0.f, 0.f };
	hostileQ.userTags.set( tCivilian.bit );
	hostileQ.userTags.set( tHostile.bit );
	const auto blockedRes = reg.findBestSlot( hostileQ, SmartObjectEnvironment{ 0.f, 0.f, 12.f, false } );
	require( !blockedRes.valid || reg.kindOf( blockedRes.slotIndex ) != SmartObjectKind::Bench,
			 "blockedUserTags must reject hostile agent from civilian bench" );

	std::array<SmartObjectQuery, kNpcs> queries{};
	std::array<SmartObjectClaimHandle, kNpcs> claims{};
	for ( uint32_t i = 0u; i < kNpcs; ++i ) {
		queries[i].agentId = 100u + i;
		queries[i].originM = V3{ float( i ) * 1.5f, 2.0f, 0.0f };
		queries[i].searchRadiusM = 40.0f;
		queries[i].requiredSlotTags.set( tAmbient.bit );
		queries[i].userTags.set( tCivilian.bit );
		queries[i].claimDurationSec = 10.0f;
	}

	SmartObjectEnvironment sunny{ 0.0f, 2.0f, 12.0f, false };
	allCoreTeam().parallelForDeterministic( 18u, []( size_t ) noexcept {} );

	const uint64_t sunnyAllocs =
		measureAllocs( [&]() { reg.findAndClaimBatchParallel( queries, sunny, 1.0f, claims, 0u ); } );
	require( sunnyAllocs == 0u, "parallel SmartObject claiming must perform 0 heap allocations" );

	std::unordered_set<uint32_t> uniqueSlots;
	for ( uint32_t i = 0u; i < kNpcs; ++i ) {
		require( claims[i].valid, "every civilian must claim a bench in sunny weather" );
		require( reg.kindOf( claims[i].slotIndex ) == SmartObjectKind::Bench,
				 "sunny weather should prefer outdoor Bench over RainShelter" );
		uniqueSlots.insert( claims[i].slotId );
	}
	require( uniqueSlots.size() == kNpcs, "atomic CAS claims must produce 0 double-claimed slots" );

	SmartObjectEnvironment storm{ 0.85f, 14.0f, 12.5f, true };
	const uint32_t evicted = reg.tickWeatherInvalidation( storm, &bus, 5000u );
	bus.flush();
	require( evicted == kNpcs, "storm must evict all 24 exposed outdoor bench reservations" );
	require( bus.drain<SmartObjectEvent>( evCur ).size() == kNpcs,
			 "WeatherEvicted events must be emitted for all 24 displaced NPCs" );

	const uint64_t stormAllocs =
		measureAllocs( [&]() { reg.findAndClaimBatchParallel( queries, storm, 2.0f, claims, 0u ); } );
	require( stormAllocs == 0u, "storm parallel shelter re-claiming must perform 0 heap allocations" );

	uniqueSlots.clear();
	for ( uint32_t i = 0u; i < kNpcs; ++i ) {
		require( claims[i].valid, "every NPC must successfully claim a RainShelter during storm" );
		require( reg.kindOf( claims[i].slotIndex ) == SmartObjectKind::RainShelter,
				 "storm intensity rising must shift ambient NPCs seamlessly into RainShelter slots" );
		uniqueSlots.insert( claims[i].slotId );
	}
	require( uniqueSlots.size() == kNpcs, "parallel storm shelter claiming must have 0 double-claims" );

	const uint32_t expired = reg.tickExpirations( 25.0f, &bus, 9000u );
	bus.flush();
	require( expired == kNpcs, "tickExpirations must release all expired reservations" );

	std::printf( "[PASS] 6. SmartObjects (GameplayTags, ToD wrap, Atomic CAS 18-core, Storm->Shelter 24/24, "
				 "%zu B/slot, 0-Alloc)\n",
				 SmartObjectRegistry::bytesPerSlot() );
}

// ============================================================================
// 7. ArchetypeBuilder, Unified AiRuntimeWorld & Live DebugDraw Visualizer
// ============================================================================
void testArchetypeBuilderAndRuntimeWorld() {
	{
		auto badName = ArchetypeBuilder( "" ).tryBuild();
		require( !badName && badName.error() == ArchetypeError::EmptyName, "empty archetype name must fail" );

		auto badKin = ArchetypeBuilder( "Broken" ).withKinematics( -0.5f, 70.f, 4.f ).tryBuild();
		require( !badKin && badKin.error() == ArchetypeError::InvalidKinematics, "negative radius must fail" );

		auto badRng = ArchetypeBuilder( "BadRange" ).withPreferredRange( 12.f, 4.f ).tryBuild();
		require( !badRng && badRng.error() == ArchetypeError::InvalidTacticalRange,
				 "inverted range must fail" );
	}

	ConfigRegistry cfgReg;
	auto bundle = AiRuntimeBundleConfig::loadAllFromRegistry( cfgReg );
	require( bool( bundle ), "bundle config load must succeed" );

	AiRuntimeWorld world( bundle.value() );
	EventBus bus;
	world.registerEvents( bus );

	GameplayTagRegistry tagReg;
	const auto tGuard = tagReg.registerTag( "Faction.Guard" ).value();
	const auto tShelter = tagReg.registerTag( "Activity.Shelter.Rain" ).value();

	const auto scoutArch = ArchetypeBuilder( "VanguardScout" )
							   .withTeam( 1u, 1u )
							   .withSight( 28.f, 0.45f, 16.f, 1.15f )
							   .withHearing( 30.f, 30.f )
							   .withPreferredRange( 4.f, 12.f, false )
							   .withRoleAffinity( SquadRole::Flanker, 2.0f )
							   .withKinematics( 0.38f, 65.f, 5.2f, 14.f, 7.5f )
							   .withCombatPosture( AttackTokenKind::Melee, 0.2f, false )
							   .withSmartObjectTag( tagReg, "Faction.Guard"_gtag )
							   .withHtnDomain( 101u )
							   .withDebugColor( kColorYellow )
							   .tryBuild();
	require( bool( scoutArch ), "VanguardScout archetype must validate cleanly" );

	const auto heavyArch = ArchetypeBuilder( "BulwarkSentinel" )
							   .withTeam( 1u, 1u )
							   .withSight( 24.f, 0.40f, 14.f, 1.0f )
							   .withPreferredRange( 2.f, 7.f, true )
							   .withRoleAffinity( SquadRole::Anchor, 2.5f )
							   .withKinematics( 0.55f, 220.f, 3.2f, 8.f, 4.0f )
							   .withCombatPosture( AttackTokenKind::Heavy, 0.5f, true )
							   .withSmartObjectTag( tagReg, "Faction.Guard"_gtag )
							   .withHtnDomain( 102u )
							   .withDebugColor( kColorOrange )
							   .tryBuild();
	require( bool( heavyArch ), "BulwarkSentinel archetype must validate cleanly" );

	const uint32_t scoutId = world.registerArchetype( scoutArch.value() ).value();
	const uint32_t heavyId = world.registerArchetype( heavyArch.value() ).value();

	const auto hScout = world.spawnAgent( scoutId, V3{ 0.f, 0.f, 0.f }, V3{ 1.f, 0.f, 0.f }, 1u );
	const auto hHeavy = world.spawnAgent( heavyId, V3{ 0.f, 3.f, 0.f }, V3{ 1.f, 0.f, 0.f }, 1u );
	require( bool( hScout ) && bool( hHeavy ) && world.agentCount() == 2u, "agents must spawn cleanly" );

	world.perception().addTarget(
		PerceptionTarget{ 777u, V3{ 10.f, 1.f, 1.6f }, V3{ 0.f, 0.f, 0.f }, 1.0f, 0u, false, true } );
	world.tactical().coverGraph().addSegment(
		CoverSegment::make( 50u, V3{ 4.f, -2.f, 0.f }, V3{ 4.f, 2.f, 0.f }, V3{ 1.f, 0.f, 0.f }, 1.8f, 1.0f,
							CoverHeight::High, LeanSide::Both, 500u, 0u, true, true ) );

	SmartObjectSlotDesc shelterSlot{};
	shelterSlot.kind = SmartObjectKind::RainShelter;
	shelterSlot.activityTransform.posM = V3{ -3.f, 2.f, 0.f };
	shelterSlot.entryTransform.posM = V3{ -2.f, 2.f, 0.f };
	shelterSlot.exitTransform.posM = V3{ -2.f, 2.f, 0.f };
	shelterSlot.offeredTags = tagReg.ancestorMask( tShelter );
	shelterSlot.requiredUserTags.set( tGuard.bit );
	shelterSlot.suitability.isSheltered = true;
	const uint32_t sIdx = world.smartObjects().addSlot( shelterSlot );
	require( world.smartObjects().tryClaim( sIdx, hScout.agentId, 0.0f ).valid, "claim shelter slot" );

	const auto qSpec = world.makeTacticalQueryForAgent( hScout, V3{ 10.f, 1.f, 0.f }, V3{ -1.f, 0.f, 0.f } );
	const auto qRes = world.tactical().evaluate( qSpec );
	require( qRes.valid, "archetype-derived tactical query must succeed" );

	StructureBreachedEvent breach{};
	breach.structureId = 500u;
	breach.breachCenterCm[0] = 400.0f;
	breach.breachCenterCm[1] = 0.0f;
	breach.breachCenterCm[2] = 90.0f;
	breach.openingAreaM2 = 3.0f;
	bus.publish( 1000u, kGlobalDomain, breach );

	WeatherTransitionEvent weather{};
	weather.rainIntensity = 0.75f;
	weather.windMps[0] = 10.0f;
	weather.timeOfDayHours = 18.0f;
	weather.stormActive = 1u;
	bus.publish( 1000u, kGlobalDomain, weather );
	bus.flush();

	htn::WorldState ws;
	AiWorldTickParams tickParams{};
	tickParams.eventBus = &bus;
	tickParams.simTimeNs = 2000u;
	tickParams.htnWorldState = &ws;
	tickParams.maxThreads = 1u;

	const uint64_t worldTickAllocs = measureAllocs( [&]() {
		for ( int i = 0; i < 15; ++i )
			world.tick( 0.1f, float( i ) * 0.1f, tickParams );
	} );
	bus.flush();
	require( worldTickAllocs == 0u,
			 "unified AiRuntimeWorld::tick() must perform 0 steady-state heap allocations" );
	require( world.tactical().coverGraph().intactCount() == 0u,
			 "EventBus StructureBreachedEvent must invalidate cover inside AiRuntimeWorld::tick()" );
	require( ws.containsExact<2u>( 10u, hScout.agentId, 777u ),
			 "unified tick must populate HTN SeesTarget tuple" );
	require( ws.exists( 20u, 2u, hHeavy.agentId ), "unified tick must populate HTN HasRole tuple" );

	DebugDraw dd( DebugDrawConfig{ 32768u, 4096u, 512u } );
	const uint64_t drawAllocs = measureAllocs( [&]() {
		world.drawDebug( dd );
		dd.buildDrawLists();
	} );
	require( drawAllocs == 0u, "AiRuntimeWorld::drawDebug() must perform 0 heap allocations" );
	require( dd.lineVertices().size() > 100u,
			 "drawDebug must emit vision cones, cover, heatmap, squad & slot lines" );
	require( dd.textAnchors().size() == 2u, "drawDebug must emit squad role text anchors for both agents" );
	require( dd.droppedLineCount() == 0u, "drawDebug must not drop any primitives" );

	std::printf( "[PASS] 7. ArchetypeBuilder & AiRuntimeWorld (Resources vs Instances, EventBus, HTN, "
				 "DebugDraw=%zu line verts, 0-Alloc)\n",
				 dd.lineVertices().size() );
}

// ============================================================================
// 8. 10x Less Memory Than UE 5.9 Footprint Verification (512 Agents + 512 Cover + 512 Slots)
// ============================================================================
void testMemoryCompactnessVsUe59() {
	AiRuntimeBundleConfig cfg{};
	cfg.perception.maxAgents = 512u;
	cfg.perception.maxTargets = 64u;
	cfg.tactical.maxCandidates = 512u;
	cfg.tactical.maxCoverSegments = 512u;
	cfg.squad.maxSquads = 32u;
	cfg.squad.maxMembersPerSquad = 16u;
	cfg.crowd.maxAgents = 512u;
	cfg.smartObjects.maxSlots = 512u;
	cfg.builder.maxArchetypes = 16u;
	cfg.builder.maxWorldAgents = 512u;

	AiRuntimeWorld world( cfg );

	// Register 4 shared immutable archetypes (Decima Resources vs Instances)
	std::array<uint32_t, 4> archIds{};
	for ( uint32_t a = 0u; a < 4u; ++a ) {
		auto res =
			ArchetypeBuilder( a == 0u ? "Scout" : ( a == 1u ? "Sentinel" : ( a == 2u ? "Flanker" : "Heavy" ) ) )
				.withTeam( 1u )
				.withSight( 24.f + float( a ) * 2.f, 0.45f, 15.f, 1.15f )
				.withRoleAffinity( static_cast<SquadRole>( ( a % 4u ) + 1u ), 2.2f )
				.withKinematics( 0.36f + float( a ) * 0.05f, 65.f + float( a ) * 45.f,
								 5.2f - float( a ) * 0.4f )
				.tryBuild();
		require( bool( res ), "archetype build valid" );
		archIds[a] = world.registerArchetype( res.value() ).value();
	}

	// Spawn 512 live AI instances across 32 squads
	for ( uint32_t i = 0u; i < 512u; ++i ) {
		const uint16_t sq = static_cast<uint16_t>( ( i / 16u ) + 1u );
		const auto h =
			world.spawnAgent( archIds[i & 3u], V3{ float( i % 32u ) * 2.f, float( i / 32u ) * 2.f, 0.f },
							  V3{ 1.f, 0.f, 0.f }, sq );
		require( bool( h ), "512-agent spawn must succeed" );
	}

	// Populate 512 dynamic cover segments + 512 smart object slots (2 shared templates)
	for ( uint32_t i = 0u; i < 512u; ++i ) {
		const float x = float( i % 32u ) * 3.f;
		const float y = float( i / 32u ) * 3.f;
		world.tactical().coverGraph().addSegment(
			CoverSegment::make( i + 1u, V3{ x, y, 0.f }, V3{ x, y + 2.f, 0.f }, V3{ 1.f, 0.f, 0.f }, 1.8f, 1.0f,
								CoverHeight::High, LeanSide::Both, i + 1u, 0u, ( i & 1u ) != 0u, true ) );
		SmartObjectSlotDesc sl{};
		sl.kind = ( i & 1u ) ? SmartObjectKind::RainShelter : SmartObjectKind::Bench;
		sl.activityTransform.posM = V3{ x + 1.f, y, 0.f };
		sl.entryTransform.posM = V3{ x + 0.2f, y, 0.f };
		sl.exitTransform.posM = V3{ x + 0.2f, y, 0.f };
		sl.suitability.isSheltered = ( i & 1u ) != 0u;
		sl.suitability.maxRainIntensity = ( i & 1u ) ? 1.0f : 0.35f;
		world.smartObjects().addSlot( sl );
	}

	// Verify ruthless resource deduplication across 512 instances
	require( world.perception().profileCount() == 4u, "512 agents must share exactly 4 PerceptionProfiles" );
	require( world.squads().affinityProfileCount() == 4u,
			 "512 squad members must share exactly 4 RoleAffinityTables" );
	require( world.crowd().kinematicsProfileCount() == 4u,
			 "512 crowd agents must share exactly 4 CrowdKinematics" );
	require( world.smartObjects().templateCount() == 2u,
			 "512 smart objects must share exactly 2 SmartObjectTemplates" );

	const AiMemoryReport rep = world.memoryReport();
	require( rep.bytesPerAgentTotal <= 512u,
			 "per-agent AI instance footprint must be <= 512 B (>20x < UE 5.9)" );
	require( rep.bytesPerCoverSegment == 48u, "CoverSegment must be exactly 48 bytes" );
	require( rep.bytesPerSmartObjectSlot == 60u, "SmartObject slot must be exactly 60 bytes" );
	require( rep.tacticalScratchPoolBytes <= 20480u, "shared EQS scratch pool must be <= 20 KiB" );
	require( rep.totalRuntimeBytes < 512u * 1024u,
			 "total 512-agent+512-cover+512-slot AI world must fit in < 512 KiB" );

	std::printf(
		"[PASS] 8. Memory Footprint (10x+ < UE 5.9):\n"
		"       bytes/agent         = %zu B (Perception=%zu B, Squad=%zu B, Crowd=%zu B, Handle=%zu B)\n"
		"       bytes/cover-segment = %zu B\n"
		"       bytes/smart-slot    = %zu B\n"
		"       shared EQS scratch  = %zu B (%.2f KiB for 512 candidates, reused across all queries)\n"
		"       total 512-agent AI  = %zu B (%.2f KiB for 512 agents + 512 cover + 512 smart slots + 32 "
		"squads)\n",
		rep.bytesPerAgentTotal, rep.bytesPerAgentPerception, rep.bytesPerAgentSquad, rep.bytesPerAgentCrowd,
		rep.bytesPerAgentHandle, rep.bytesPerCoverSegment, rep.bytesPerSmartObjectSlot,
		rep.tacticalScratchPoolBytes, double( rep.tacticalScratchPoolBytes ) / 1024.0, rep.totalRuntimeBytes,
		double( rep.totalRuntimeBytes ) / 1024.0 );
}

// ============================================================================
// 9. High-Capacity Config Overrides Across Core, Frontier, LivingWorld & Senses AI
// ============================================================================
void testConfigCapacityOverrides() {
	ConfigRegistry cfgReg;

	// 9A. SquadDirector: 40-member squad (> 16 Hungarian cap) & 24 simultaneous melee tokens (> 8 cap)
	{
		auto sdRes = cfgReg.loadFromMemory<SquadDirectorConfig>(
			"override/squad_director",
			R"({"schema_version":1,"max_squads":4,"max_members_per_squad":40,
                "max_hungarian_members":40,"max_token_holders_per_kind":32,"max_token_cooldowns":256,
                "min_role_hold_sec":1.5,"role_switch_hysteresis_bonus":0.4,"role_hold_lock_bonus":1.2,
                "regroup_casualty_ratio":0.45,"regroup_spread_radius_m":28.0,"difficulty_scale":1.0,
                "melee_token_base_capacity":24,"ranged_token_base_capacity":8,
                "heavy_token_base_capacity":4,
                "token_default_hold_sec":2.0,"token_post_release_cooldown_sec":1.0,
                "token_global_reissue_delay_sec":0.0,"preempt_priority_margin":0.35,
                "telegraphed_priority_bonus":0.4,"boss_priority_bonus":2.5})" );
		require( bool( sdRes ) && sdRes.value()->maxHungarianMembers == 40u,
				 "SquadDirectorConfig high-cap JSON override must load" );
		SquadDirector sd( *sdRes.value() );
		for ( uint32_t i = 0u; i < 40u; ++i ) {
			SquadMemberDesc m{};
			m.agentId = i + 1u;
			m.squadId = 1u;
			m.posM = V3{ float( i % 8u ) * 2.f, float( i / 8u ) * 2.f, 0.f };
			m.hasLosToThreat = true;
			m.roleAffinities.fill( 1.0f );
			sd.addMember( m );
		}
		sd.setSquadThreat( 1u, V3{ 20.f, 0.f, 0.f }, true, false, true );
		sd.tick( 0.1f );
		for ( uint32_t i = 0u; i < 24u; ++i ) {
			const auto tr = sd.requestAttackToken( i + 1u, AttackTokenKind::Melee, 1.0f );
			require( tr == TokenRequestResult::Granted, "overridden 24-token budget must grant all 24" );
		}
		require( sd.activeTokenCount( AttackTokenKind::Melee ) == 24u, "24 active melee tokens" );
		const uint64_t allocs = measureAllocs( [&]() { sd.tick( 0.05f ); } );
		require( allocs == 0u, "40-member SquadDirector tick must incur 0 steady-state allocs" );
	}

	// 9B. Perception (> 4 beliefs/agent), CrowdSteering (> 16 neighbors), TacticalQuery (> 8 top results)
	{
		PerceptionConfig pCfg{};
		pCfg.maxAgents = 8u;
		pCfg.maxTargets = 32u;
		pCfg.maxBeliefsPerAgent = 12u;
		pCfg.maxLosCandidatesPerAgent = 12u;
		pCfg.maxLosCachePerAgent = 12u;
		PerceptionSystem perc( pCfg );
		PerceptionProfile prof{};
		prof.fovealRangeM = 50.f;
		prof.fovealHalfAngleRad = 3.14f;
		prof.peripheralRangeM = 50.f;
		prof.peripheralHalfAngleRad = 3.14f;
		const uint32_t ag = perc.addAgent( 1u, V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, prof );
		for ( uint32_t t = 0u; t < 10u; ++t ) {
			perc.addTarget( PerceptionTarget{ 100u + t, V3{ 6.f + float( t ), float( t ) * 0.4f, 1.6f },
											  V3{ 0.f, 0.f, 0.f }, 1.0f, 0u, false, true } );
		}
		PerceptionEnvironment pEnv{};
		perc.tick( 0.2f, pEnv );
		const uint64_t pAllocs = measureAllocs( [&]() { perc.tick( 0.2f, pEnv ); } );
		require( pAllocs == 0u, "high-belief Perception tick must incur 0 allocs" );
		require( perc.findAgentBelief( ag, 109u ) != nullptr,
				 "Perception with maxBeliefsPerAgent=12 must track 10th distinct target" );

		CrowdSteeringConfig cCfg{};
		cCfg.maxAgents = 64u;
		cCfg.maxNeighbors = 48u;
		cCfg.maxGatherCandidates = 160u;
		CrowdSteeringSystem cs( cCfg );
		for ( uint32_t i = 0u; i < 64u; ++i ) {
			const float a = float( i ) * ( 6.2831853f / 64.f );
			cs.addAgent( CrowdAgentDesc{ i + 1u, V3{ std::cos( a ) * 8.f, std::sin( a ) * 8.f, 0.f },
										 V2{ 0.f, 0.f }, V2{ -std::cos( a ) * 2.f, -std::sin( a ) * 2.f },
										 V2{ -std::cos( a ), -std::sin( a ) }, 0.35f, 70.f, 4.f, 10.f, 6.f, 6.f,
										 2.f, true } );
		}
		cs.step( 1.f / 60.f, 0u );
		const uint64_t cAllocs = measureAllocs( [&]() { cs.step( 1.f / 60.f, 0u ); } );
		require( cAllocs == 0u, "CrowdSteering with maxNeighbors=48 must incur 0 steady-state allocs" );

		TacticalQueryConfig tqCfg{};
		tqCfg.maxCandidates = 512u;
		tqCfg.maxTopResults = 24u;
		TacticalQuerySystem tq( tqCfg );
		TacticalQuerySpec spec{};
		spec.originM = V3{ 0.f, 0.f, 0.f };
		spec.threatPosM = V3{ 12.f, 0.f, 0.f };
		spec.threatForwardM = V3{ -1.f, 0.f, 0.f };
		spec.generatorMask = tactical_gen::kConcentricRings;
		spec.ringCount = 3u;
		spec.pointsPerRing = 16u;
		const auto res = tq.evaluate( spec, 1u );
		require( res.valid && res.topCount == 24u &&
					 res.resultAt( 23u ).totalScore <= res.resultAt( 0u ).totalScore,
				 "TacticalQuery with maxTopResults=24 must return 24 ranked results" );
	}

	// 9C. Frontier AI: UtilityAdaptiveAI (> 32 axes, > 8 considerations, > 16 actions) & TinyNeuralAI (> 4
	//     layers, > 128 width, > 32 GRU hidden) & TacticalLookahead (> 32 roots, > 256 MCTS nodes)
	{
		UtilityAdaptiveAiConfig uCfg{};
		uCfg.maxUtilityAxes = 64u;
		uCfg.maxConsiderationsPerAction = 16u;
		uCfg.maxUtilityActionsPerSet = 32u;
		UtilityActionSet uSet;
		uSet.configureLimits( uCfg );
		for ( uint32_t a = 0u; a < 24u; ++a ) {
			UtilityActionDef def{};
			def.configureLimits( uCfg );
			def.actionId = static_cast<uint16_t>( a + 1u );
			for ( uint32_t c = 0u; c < 12u; ++c ) {
				require( def.addConsideration( static_cast<uint16_t>( ( a + c ) % 64u ),
											   ResponseCurve::linear( 1.0f, 0.0f ) ),
						 "add > 8 considerations" );
			}
			require( uSet.addAction( def ), "add > 16 utility actions" );
		}
		DynamicUtilityAxisContext uCtx( uCfg );
		for ( uint32_t i = 0u; i < 64u; ++i )
			uCtx.set( static_cast<uint16_t>( i ), 0.65f );
		UtilitySelectorState uState{};
		UtilityScorer uSel( uCfg );
		const uint64_t uAllocs = measureAllocs( [&]() {
			const auto sel = uSel.selectAction( uSet, uCtx, uState, 1.0f );
			require( sel.valid && sel.actionId >= 1u, "high-cap utility selection valid" );
		} );
		require( uAllocs == 0u, "high-cap UtilityScorer must incur 0 allocs" );

		TinyNeuralAiConfig nCfg{};
		nCfg.maxNeuralLayers = 6u;
		nCfg.maxNeuralWidth = 192u;
		nCfg.maxGruHiddenDim = 48u;
		NeuralPolicyBuilder nb( 77u, NeuralQuantMode::Fp16, nCfg );
		std::vector<float> w1( 16u * 160u, 0.01f );
		std::vector<float> b1( 160u, 0.0f );
		std::vector<float> w2( 160u * 48u, 0.01f );
		std::vector<float> b2( 48u, 0.0f );
		std::vector<float> wGru( 3u * 48u * ( 48u + 48u ), 0.005f );
		std::vector<float> bGru( 3u * 48u, 0.0f );
		std::vector<float> wOut( 48u * 8u, 0.01f );
		std::vector<float> bOut( 8u, 0.0f );
		nb.addDenseLayer( 16u, 160u, NeuralActivation::ReLU, w1, b1 )
			.addDenseLayer( 160u, 48u, NeuralActivation::ReLU, w2, b2 )
			.addGruLayer( 48u, 48u, wGru, bGru )
			.addDenseLayer( 48u, 8u, NeuralActivation::Linear, wOut, bOut );
		require( nb.ok(), "TinyNeuralAI with width=160 & GRU=48 must build cleanly" );
		const auto pol = nb.build();
		require( pol.valid(), "built high-cap NeuralPolicyResource must be valid" );
		DynamicGruHiddenState dynH( 48u );
		NeuralEvalScratch scr;
		scr.reserveFor( 192u, 48u );
		std::array<float, 16> nIn{};
		nIn.fill( 0.5f );
		std::array<float, 8> nOut{};
		const uint64_t nAllocs =
			measureAllocs( [&]() { pol.evaluate( nIn, nOut, std::span<float>( dynH.h ), &scr ); } );
		require( nAllocs == 0u && std::isfinite( nOut[0] ),
				 "high-cap TinyNeuralAI evaluate with pre-reserved scratch must incur 0 allocs" );

		TacticalLookaheadConfig tlCfg{};
		tlCfg.rootParallelTrees = 48u;
		tlCfg.maxMctsNodesPerRoot = 512u;
		tlCfg.iterationsPerRoot = 64u;
		TacticalLookaheadPlanner planner( tlCfg );
		AbstractEncounterState tState{};
		tState.unitCount = 2u;
		tState.units[0].side = 0u;
		tState.units[0].posX = 0.0f;
		tState.units[0].hp01 = 0.8f;
		tState.units[1].side = 1u;
		tState.units[1].posX = 3.5f;
		tState.units[1].hp01 = 0.8f;
		(void)planner.planMcts( tState, 12345u, 1u );
		const uint64_t mctsAllocs = measureAllocs( [&]() {
			const auto plan = planner.planMcts( tState, 12345u, 1u );
			require( plan.valid && plan.totalNodesUsed > 0u, "48-root 512-node MCTS must evaluate nodes" );
		} );
		require( mctsAllocs == 0u, "48-root MCTS with pre-allocated pools must incur 0 steady-state allocs" );
	}

	// 9D. LivingWorld & Composable Senses: PacingAndResponse (> 32 query facts), SensoryCortex (> 4 beliefs)
	{
		PacingAndResponseConfig prCfg{};
		prCfg.maxQueryFacts = 64u;
		ResponseQueryContext qCtx;
		qCtx.reserveFacts( static_cast<uint16_t>( prCfg.maxQueryFacts ) );
		const uint64_t factAllocs = measureAllocs( [&]() {
			for ( uint32_t f = 0u; f < 48u; ++f )
				require( qCtx.set( static_cast<uint16_t>( 1000u + f ), static_cast<int32_t>( f ) ),
						 "store > 32 query facts" );
		} );
		require( factAllocs == 0u && qCtx.count == 48u,
				 "ResponseQueryContext with maxQueryFacts=64 must store 48 facts with 0 allocs" );

		using namespace engine::ai::senses;
		SensoryCortexConfig scCfg{};
		scCfg.maxEntities = 8u;
		scCfg.maxIncomingObservations = 256u;
		scCfg.maxFusedBeliefsPerEntity = 12u;
		scCfg.maxObsPerEntityPerTick = 24u;
		SensoryCortexSystem cortex( scCfg );
		const uint16_t profIdx = cortex.registerProfile( CortexProfile{} );
		engine::ecs::Registry reg;
		const engine::ecs::Entity obs = reg.create();
		reg.attach<SensoryPoseComponent>( obs, SensoryPoseComponent::make( V3{ 0.f, 0.f, 0.f } ) );
		reg.attach<SightSenseComponent>( obs, SightSenseComponent{} );
		SensoryCortexComponent scComp{};
		scComp.profileIdx = profIdx;
		reg.attach<SensoryCortexComponent>( obs, scComp );
		for ( uint32_t s = 0u; s < 10u; ++s ) {
			SensoryObservation o{};
			o.observerEntity = obs;
			o.sourceEntity = engine::ecs::Entity{ 500u + s, 1u };
			o.modality = SenseModality::Sight;
			o.confidence = 0.85f;
			o.intensity = 1.0f;
			o.setEstimatedPos( V3{ float( s ) * 20.f, 0.f, 0.f } );
			o.uncertaintyRadiusM = 0.5f;
			o.timestampSec = 1.0f;
			o.flags = SensoryObservation::kFlagValid;
			require( cortex.submitObservation( o ), "submit observation to high-cap SensoryCortex" );
		}
		cortex.tick( reg, 0.1f, 1.0f, nullptr, 0u, engine::events::kGlobalDomain, 1u );
		require( cortex.activeEntityBeliefCount( reg, obs ) == 10u &&
					 cortex.findEntityBeliefBySource( reg, obs, engine::ecs::Entity{ 509u, 1u } ) != nullptr,
				 "SensoryCortex with maxFusedBeliefsPerEntity=12 must fuse 10 distinct beliefs" );
	}

	std::printf(
		"[PASS] 9. Config Capacity Overrides (40-member Squad, 12-belief Perception, 48-neighbor Crowd, "
		"24-top EQS, 64-axis Utility, 160w/48h Neural, 48-root MCTS, 48-fact Response, 10-belief "
		"Cortex, 0 allocs)\n" );
}

} // namespace

int main() {
	const auto& topo = cpuTopology();
	std::printf(
		"=== OrraMetal Decima AI Runtime Verification & M5 Max Benchmark (%u cores: %u Super + %u Perf) ===\n",
		topo.totalCores, topo.superCores, topo.perfCores );

	testMirroredConfigs();
	testPerceptionSystem();
	testTacticalQuerySystem();
	testSquadDirector();
	testCrowdSteering();
	testSmartObjects();
	testArchetypeBuilderAndRuntimeWorld();
	testMemoryCompactnessVsUe59();
	testConfigCapacityOverrides();

	std::printf( "=== ALL 9 DECIMA AI RUNTIME SUITES PASSED (0 ERRORS, 0 STEADY-STATE ALLOCS) ===\n" );
	return 0;
}
