// Comprehensive Verification, Frontier Capability Proof, Memory Audit & M5 Max
// Benchmark Suite for OrraMetal NPC Choreography, Theatrical Blocking & Universal
// Trigger Engine (`engine::ai::choreography`):
//   1. Mirrored strict JSON configs, upward capacity overrides (4096 triggers /
//      512 waypoints / 1024 marks), 4 curated subsystem presets & negative schema controls
//   2. Complete Trigger Gamut: Spatial, 5-Sense, Timed, World/Event, Scripted,
//      Camera/Visibility, Emotion/Exertion, Theory-of-Mind, Musical Beat Grid,
//      Combinators (AllOf/AnyOf/NoneOf/OrderedSequence/AtLeastKOfN), Debounce,
//      Cooldown, OneShot, Schmitt Hysteresis, Sustained Duration, Predictive
//      Velocity-Extrapolated Intercept, Hierarchical Statecharts & Trace/Graph Export
//   3. Paths, Splines, NavCallback, Dwell, Signal-Gated Hold, Deterministic Weighted
//      Branching, Environmental Path Costs & Locomotion Warping Arrival Hints
//   4. Synced Multi-Actor Blocking Beats, Dynamic Relative Marks, Camera-Cheated
//      Conversational Staging & Off-Screen Entry Guard
//   5. Elastic Formations + Narrow Corridor Auto-Collapse, Doorway Yield Etiquette,
//      Rubber-Band Walk-and-Talk Pacing & Cover-to-Cover Bounding Overwatch
//   6. End-to-End "Lantern Ambush" (Fluent C++ == Strict JSON Parity), Dynamic Role
//      Reassignment (Archer Down -> Backup Takes Balcony) & Paired Beats
//   7. 5 Codex Blueprint Factories & Cook-Time Encounter Auditor (Catching 4 Injected Bugs:
//      Deadlock, Orphan Signal, Unreachable Phase, Infinite Zero-Cooldown Feedback Loop)
//   8. 1,024-Actor 18-Core Determinism (1T == 18T Bit-Exact), 0 Steady-State Allocs,
//      < 350 B/Actor Memory Audit & M5 Max Telemetry

#include "Engine/AI/Choreography/EncounterChoreographer.hpp"
#include "Engine/AI/Choreography/EncounterTemplatesAndAuditor.hpp"
#include "Engine/AI/Choreography/NpcPathAndBlockingSystem.hpp"
#include "Engine/AI/Choreography/UniversalTriggerSystem.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <limits>
#include <new>
#include <string>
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

using namespace engine::ai::choreography;
using namespace engine::core;
using namespace engine::events;
using Clock = std::chrono::steady_clock;

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "NpcChoreographyAndTriggersTest FAILED: %s\n", msg );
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

bool containsSignal( std::span<const uint64_t> sigs, std::string_view name ) {
	const uint64_t h = hashId( name );
	for ( uint64_t s : sigs ) {
		if ( s == h )
			return true;
	}
	return false;
}

// ============================================================================
// 1. Mirrored Configs, Upward Overrides, 4 Curated Presets & Negative Controls
// ============================================================================
void testConfigsOverridesAndPresets() {
	ConfigRegistry reg;
	auto bundleRes = ChoreographyBundleConfig::loadAllFromRegistry( reg );
	if ( !bundleRes )
		std::fprintf( stderr, "Bundle config load failed: %s\n", bundleRes.error().format().c_str() );
	require( bool( bundleRes ), "all 3 core choreography mirrored configs must load" );

	auto tmplRes = EncounterTemplatesAndAuditorConfig::loadDefaultConfig( reg );
	if ( !tmplRes )
		std::fprintf( stderr, "Templates config load failed: %s\n", tmplRes.error().format().c_str() );
	require( bool( tmplRes ), "encounter_templates_and_auditor_config.json must load" );

	const auto& b = bundleRes.value();
	require( b.triggers.maxTriggers == 512u, "default max_triggers mismatch" );
	require( b.pathing.maxWaypointsPerPath == 64u, "default max_waypoints_per_path mismatch" );
	require( b.pathing.maxBlockingMarks == 256u, "default max_blocking_marks mismatch" );

	// Upward capacity overrides: prove ZERO arbitrary hard caps!
	{
		const std::string ovTrigJson = R"({
			"schema_version": 1,
			"max_triggers": 4096,
			"max_conditions": 8192,
			"max_actions": 8192,
			"max_fired_actions_per_step": 4096,
			"max_active_signals": 512,
			"max_blackboard_entries": 1024,
			"max_spatial_entities": 2048,
			"max_volume_occupancy_pairs": 16384,
			"max_phases": 64,
			"max_trace_events": 2048,
			"default_debounce_sec": 0.0,
			"default_cooldown_sec": 0.0,
			"default_sequence_max_gap_sec": 5.0,
			"default_hysteresis_band": 0.15,
			"default_predictive_horizon_sec": 1.5,
			"default_music_bpm": 120.0,
			"default_music_beat_tolerance_sec": 0.06,
			"default_sight_min_confidence": 0.45,
			"default_sound_min_db": 42.0,
			"default_scent_min_concentration": 0.15,
			"default_touch_min_force_n": 15.0,
			"default_suspicion_threshold": 0.5,
			"parallel_min_triggers": 64,
			"enable_trace_recording": false,
			"auto_grow_capacity": true
		})";
		auto d = parseConfigJson( ovTrigJson );
		require( bool( d ), "upward trigger config json must parse" );
		auto tc = UniversalTriggerSystemConfig::fromConfig( d.value().asObject(), "<mem>" );
		require( bool( tc ) && tc.value().maxTriggers == 4096u, "max_triggers=4096 upward override failed" );

		TriggerWorld tw( tc.value() );
		for ( uint32_t i = 0u; i < 4096u; ++i ) {
			const uint32_t idx = tw.addTrigger( TriggerBuilder( "R_" + std::to_string( i ) )
													.whenSignal( "Go" )
													.thenFireSignal( "Out" )
													.build() );
			require( idx == i, "4096 triggers must register cleanly" );
		}
		require( tw.ruleCount() == 4096u, "4096 active rules expected" );
	}
	{
		NpcPathAndBlockingConfig pCfg = b.pathing;
		pCfg.maxWaypointsPerPath = 512u;
		pCfg.maxBlockingMarks = 1024u;
		pCfg.autoGrowCapacity = false; // Explicitly test configured upward limits without fallback growth!
		NpcPathAndBlockingSystem pbs( pCfg );
		NpcPathBuilder longPath( "Long512Path" );
		for ( uint32_t i = 0u; i < 512u; ++i )
			longPath.addWaypoint( V3{ float( i ) * 50.0f, 0.0f, 0.0f }, MovementGait::Walk );
		require( pbs.addPath( longPath.build() ) == 0u, "512-waypoint path must register under override" );
		for ( uint32_t i = 0u; i < 1024u; ++i ) {
			const uint32_t m = pbs.addBlockingMark(
				BlockingMark::makeStatic( "M_" + std::to_string( i ), V3{ float( i ) * 10.0f, 0.0f, 0.0f } ) );
			require( m == i, "1024 blocking marks must register under override" );
		}
		require( pbs.markCount() == 1024u, "1024 blocking marks expected" );
	}

	// Validate all 4 curated subsystem presets cleanly via ConfigRegistry override search roots + PresetLibrary
	const std::array<const char*, 4> presetNames = {
		"StealthPatrol_BranchingSenses",
		"BossArena_MultiPhaseBlocking",
		"EscortCompanion_ElasticFormation",
		"LivingTown_TimedRoutines",
	};
	const std::filesystem::path orraRoot = std::filesystem::exists( "OrraMetal/Engine/Config" )
											   ? std::filesystem::path( "OrraMetal" )
											   : std::filesystem::path( "." );
	for ( const char* pname : presetNames ) {
		const std::filesystem::path pDir =
			orraRoot / "Engine" / "Presets" / "Subsystems" / "Choreography" / pname;
		require( std::filesystem::is_regular_file( pDir / "preset_manifest.json" ),
				 "preset_manifest.json missing" );
		ConfigRegistry pReg( orraRoot );
		pReg.addOverrideSearchRoot( pDir );
		auto pb = ChoreographyBundleConfig::loadAllFromRegistry( pReg );
		require( bool( pb ), "preset must cleanly load all 3 choreography configs" );
		auto pt = EncounterTemplatesAndAuditorConfig::loadDefaultConfig( pReg );
		require( bool( pt ), "preset must cleanly load templates/auditor config" );

		if ( std::string_view( pname ) == "StealthPatrol_BranchingSenses" )
			require( pb.value().triggers.defaultSoundMinDb < 40.0f,
					 "stealth preset sound override must apply" );
		if ( std::string_view( pname ) == "BossArena_MultiPhaseBlocking" )
			require( pb.value().pathing.maxSyncedBeats == 256u,
					 "boss preset synced beats override must apply" );
		if ( std::string_view( pname ) == "EscortCompanion_ElasticFormation" )
			require( pb.value().pathing.formationCatchUpSpeedScale > 1.5f,
					 "escort preset catchup override must apply" );
		if ( std::string_view( pname ) == "LivingTown_TimedRoutines" )
			require( pb.value().triggers.maxTriggers == 2048u && pb.value().pathing.maxActors == 2048u,
					 "town preset 2048-actor override must apply" );
	}

	// Negative schema controls: unknown key, wrong schema_version, range violation
	{
		auto bad1 = parseConfigJson( R"({"schema_version": 2, "max_cascade_depth": 4})" );
		require( bool( bad1 ), "json parses before schema validation" );
		auto r1 = EncounterChoreographerConfig::fromConfig( bad1.value().asObject(), "<bad_ver>" );
		require( !r1 && r1.error().code == ConfigErrorCode::SchemaVersionMismatch,
				 "schema_version mismatch must fail loudly" );

		auto bad2 = parseConfigJson( R"({
			"schema_version": 1, "max_cascade_depth": 4, "max_actors": 1024,
			"max_emitted_signals_per_step": 512, "max_emitted_cues_per_step": 512,
			"max_paired_beats": 64, "max_interruption_snapshots": 256,
			"reassignment_search_radius_cm": 4000.0, "parallel_min_actors": 64,
			"worker_threads": 0, "enable_event_bus_bridge": true,
			"strict_json_encounter_validation": true, "rogue_unknown_key": 99
		})" );
		auto r2 = EncounterChoreographerConfig::fromConfig( bad2.value().asObject(), "<unknown_key>" );
		require( !r2 && r2.error().code == ConfigErrorCode::UnknownKey, "unknown key must fail loudly" );

		EncounterChoreographer ch;
		auto badEnc = ch.loadEncounterFromJson( R"({"schema_version": 1, "bogus_section": []})" );
		require( !badEnc && badEnc.error().code == ConfigErrorCode::UnknownKey,
				 "strict JSON encounter loader must reject unknown keys" );
	}
	std::printf(
		"[PASS] 1. Mirrored Configs, Upward Overrides (4096/512/1024), 4 Presets & Negative Controls\n" );
}

// ============================================================================
// 2. Full Trigger Gamut + Combinators + Predictive + Hysteresis + Statechart
// ============================================================================
void testFullTriggerGamutAndFrontierFeatures() {
	UniversalTriggerSystemConfig cfg{};
	cfg.enableTraceRecording = true;
	TriggerWorld tw( cfg );
	tw.setInitialPhase( EncounterPhaseId::Ambient );
	FiredActionBuffer out( 1024u );

	// 2A. Spatial Enter / Exit / Stay + Predictive Intercept
	const SpatialVolume courtyard =
		SpatialVolume::makeBox( V3{ 500.0f, 0.0f, 0.0f }, V3{ 100.0f, 100.0f, 100.0f } );
	tw.addTrigger(
		TriggerBuilder( "EnterBox" ).whenEnterVolume( courtyard ).thenFireSignal( "Entered" ).build() );
	tw.addTrigger(
		TriggerBuilder( "StayBox" ).whenStayInVolume( courtyard, 0.4f ).thenFireSignal( "Stayed" ).build() );
	tw.addTrigger( TriggerBuilder( "ExitBox" ).whenExitVolume( courtyard ).thenFireSignal( "Exited" ).build() );
	tw.addTrigger( TriggerBuilder( "PredictiveAmbush" )
					   .whenProjectedEnterVolume( courtyard, 1.0f )
					   .oneShot()
					   .thenFireSignal( "PredictiveFired" )
					   .build() );

	// 2B. Schmitt-Trigger Hysteresis + Sustained Duration
	tw.addTrigger( TriggerBuilder( "HysteresisRule" )
					   .whenSuspicionAbove( 0.5f, 7u )
					   .withHysteresis( 0.65f, 0.30f )
					   .latched( true )
					   .thenFireSignal( "HystRising" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "SustainedNoise" )
					   .whenSoundHeard( 60.0f, engine::ai::senses::SensoryTag::Footstep )
					   .sustainedFor( 1.5f )
					   .oneShot()
					   .thenFireSignal( "SustainedNoiseFired" )
					   .build() );

	// 2C. 5-Sense (Sight, Sound, Scent, Touch, Taste), AlertState
	tw.addTrigger(
		TriggerBuilder( "SightRule" ).whenSightSpotted( 0.7f ).oneShot().thenFireSignal( "SightOK" ).build() );
	tw.addTrigger( TriggerBuilder( "ScentRule" )
					   .whenScentDetected( engine::ai::senses::SensoryTag::Smoke, 0.25f )
					   .oneShot()
					   .thenFireSignal( "ScentOK" )
					   .build() );
	tw.addTrigger(
		TriggerBuilder( "TouchRule" ).whenTouchContact( 20.0f ).oneShot().thenFireSignal( "TouchOK" ).build() );
	tw.addTrigger( TriggerBuilder( "TasteRule" )
					   .whenTasteDetected( engine::ai::senses::SensoryTag::BitterToxin, 0.1f )
					   .oneShot()
					   .thenFireSignal( "TasteOK" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "AlertRule" )
					   .whenAlertStateEquals( engine::ai::AlertState::Combat, 7u )
					   .oneShot()
					   .thenFireSignal( "AlertOK" )
					   .build() );

	// 2D. Timed: AfterDelay, Periodic, ToD wrap-around, Countdown, MusicBeat
	tw.addTrigger(
		TriggerBuilder( "DelayRule" ).whenAfterDelay( 0.5f ).oneShot().thenFireSignal( "DelayOK" ).build() );
	tw.addTrigger(
		TriggerBuilder( "PeriodicRule" ).whenPeriodicInterval( 0.3f ).thenFireSignal( "TickOK" ).build() );
	tw.addTrigger( TriggerBuilder( "NightRule" )
					   .whenWorldTimeOfDay( 22.0f, 5.0f )
					   .oneShot()
					   .thenFireSignal( "NightOK" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "CountdownRule" )
					   .whenCountdownElapsed( "Fuse" )
					   .oneShot()
					   .thenFireSignal( "FuseOK" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "MusicBeatRule" )
					   .whenOnMusicBeat( 1.0f, 0.05f )
					   .oneShot()
					   .thenFireSignal( "BeatOK" )
					   .build() );

	// 2E. World / Event / Combat / Weather / Blackboard / Camera / Emotion / ToM / Graph
	tw.addTrigger( TriggerBuilder( "EventBusRule" )
					   .whenEventBusTypeFired( hashId( "CustomDoorEv" ) )
					   .oneShot()
					   .thenFireSignal( "EvOK" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "PartBrokenRule" )
					   .whenPartBroken( 3u, 7u )
					   .oneShot()
					   .thenFireSignal( "PartOK" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "PropRule" )
					   .whenPropDestroyed( hashId( "OilBarrel" ) )
					   .oneShot()
					   .thenFireSignal( "PropOK" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "WeatherRule" )
					   .whenWeather( 0.6f, 285.0f, 8.0f )
					   .oneShot()
					   .thenFireSignal( "WeatherOK" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "BBRule" )
					   .whenBlackboard( "BossRage", CompareOp::Ge, 3.0f )
					   .oneShot()
					   .thenFireSignal( "BBOK" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "GraphRule" )
					   .whenNodeGraphBool( 2u, true )
					   .oneShot()
					   .thenFireSignal( "GraphOK" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "OffScreenRule" )
					   .whenOffScreenFor( 7u, 0.4f )
					   .oneShot()
					   .thenFireSignal( "OffScreenOK" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "EmotionToMRule" )
					   .allOf()
					   .whenEmotionEquals( 4u, 0.6f, 7u )
					   .whenStressAbove( 0.7f, 7u )
					   .whenTargetExhausted( 0.25f, 7u )
					   .whenTargetLookingAway( 1u, 7u, 90.0f )
					   .whenTargetUnawareOfActor( 1u, 7u )
					   .oneShot()
					   .thenFireSignal( "PsychToMOK" )
					   .build() );

	// 2F. Combinators: NoneOf, AtLeastKOfN, OrderedSequence (A->B within 1.0s), Debounce, Cooldown, Rearm
	tw.addTrigger( TriggerBuilder( "NoneOfRule" )
					   .noneOf()
					   .whenSignal( "LockA" )
					   .whenSignal( "LockB" )
					   .oneShot()
					   .thenFireSignal( "NoneOK" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "AtLeast2Of3" )
					   .atLeastKOfN( 2u )
					   .whenSignal( "K1" )
					   .whenSignal( "K2" )
					   .whenSignal( "K3" )
					   .oneShot()
					   .thenFireSignal( "KofNOK" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "SeqAB" )
					   .orderedSequence( 1.0f )
					   .whenSignal( "SeqA" )
					   .whenSignal( "SeqB" )
					   .thenFireSignal( "SeqAB_Fired" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "DebounceCooldown" )
					   .whenSignal( "HeldSig" )
					   .withDebounce( 0.4f )
					   .withCooldown( 0.6f )
					   .thenFireSignal( "DebouncedOK" )
					   .build() );

	// 2G. Hierarchical Statechart: Phase-scoped rules prove zero wasted evals!
	tw.addTrigger( TriggerBuilder( "GoCombat1" )
					   .inPhase( EncounterPhaseId::Ambient )
					   .whenSignal( "StartBoss" )
					   .oneShot()
					   .thenTransitionPhase( EncounterPhaseId::CombatPhase1 )
					   .build() );
	tw.addTrigger( TriggerBuilder( "CombatParentScoped" )
					   .inPhase( EncounterPhaseId::Combat ) // Parent of CombatPhase1..3!
					   .whenSignal( "CombatPing" )
					   .oneShot()
					   .thenFireSignal( "ParentCombatActive" )
					   .build() );
	tw.addTrigger( TriggerBuilder( "Phase3OnlyRule" )
					   .inPhase( EncounterPhaseId::CombatPhase3 )
					   .whenSignal( "CombatPing" )
					   .oneShot()
					   .thenFireSignal( "Phase3Active" )
					   .build() );

	tw.startCountdown( "Fuse", 0.35f );
	tw.setBlackboardFloat( "BossRage", 3.5f );
	tw.prepareForExecution();

	auto hasFiredSig = [&]( std::string_view name ) -> bool {
		const uint64_t h = hashId( name );
		for ( const auto& rec : out.span() ) {
			if ( rec.action.kind == TriggerActionKind::FireScriptedSignal && rec.action.targetHash == h )
				return true;
		}
		return false;
	};

	// Step 1: Predictive Intercept BEFORE crossing courtyard (entity at x=250 moving +300 cm/s -> hits x=400 in
	// 0.5s!)
	{
		SpatialEntitySnapshot player{};
		player.entityId = 1u;
		player.posCm[0] = 250.0f;
		player.velCmps[0] = 300.0f;
		player.speedCmps = 300.0f;
		require( !courtyard.containsPoint( V3{ 250.0f, 0.0f, 0.0f } ), "entity must start outside volume" );

		TriggerEvalContext ctx{};
		ctx.entities = std::span( &player, 1u );
		ctx.worldTimeOfDayHours = 23.5f; // midnight wrap-around test!
		ctx.musicClockSec = 1.0f;		 // exact beat @ 120 BPM (period=0.5s)
		ctx.musicBpm = 120.0f;
		tw.step( 0.2f, ctx, out );
		require( hasFiredSig( "PredictiveFired" ),
				 "PredictiveEnterVolumeWithinSec must fire BEFORE crossing!" );
		require( !hasFiredSig( "Entered" ), "EnterVolume must NOT fire before crossing!" );
		require( hasFiredSig( "NightOK" ), "WorldTimeOfDayWindow wrap-around 22..5 must fire at 23.5h" );
		require( hasFiredSig( "BeatOK" ), "OnMusicBeatQuantized must fire on exact beat" );
		require( hasFiredSig( "NoneOK" ), "NoneOf must fire when neither LockA nor LockB active" );
		require( hasFiredSig( "BBOK" ), "BlackboardCompare must fire" );
		require( tw.skippedInactivePhaseEvals() >= 2ull,
				 "inactive Combat/CombatPhase3 rules must be skipped in Ambient phase!" );
	}

	// Step 2: Enter courtyard + test B->A out-of-order rejection + Schmitt hysteresis rise
	{
		SpatialEntitySnapshot player{};
		player.entityId = 1u;
		player.posCm[0] = 500.0f; // inside box!
		SpatialEntitySnapshot guard{};
		guard.entityId = 7u;
		guard.posCm[0] = 900.0f;
		guard.forwardDir[0] = 1.0f; // looking +X away from player at x=500 (180 deg away!)
		std::array<SpatialEntitySnapshot, 2> ents{ player, guard };

		ActorPerceptionSnapshot ap{};
		ap.actorId = 7u;
		ap.suspicion01 = 0.70f; // crosses riseThreshold 0.65
		ap.alertState = engine::ai::AlertState::Combat;
		ap.emotionId = 4u;
		ap.emotionIntensity01 = 0.8f;
		ap.stress01 = 0.85f;
		ap.reserveOrStamina01 = 0.15f;
		ap.unawareOfPlayer = 1u;
		ap.inPlayerFrustum = 0u;
		ap.offScreenDurationSec = 0.6f;

		engine::ai::senses::SensoryObservation sightObs{};
		sightObs.modality = engine::ai::senses::SenseModality::Sight;
		sightObs.flags = engine::ai::senses::SensoryObservation::kFlagValid;
		sightObs.confidence = 0.85f;

		ScentStimulusInput scent{ 7u, 0.4f,
								  engine::ai::senses::toTagU16( engine::ai::senses::SensoryTag::Smoke ), 0u };
		TouchStimulusInput touch{ 7u, 35.0f, 0u, 0u };
		TasteStimulusInput taste{
			7u, 0.25f, engine::ai::senses::toTagU16( engine::ai::senses::SensoryTag::BitterToxin ), 0u };
		BrokenPartEventInput bp{ 7u, 3u };
		uint64_t prop = hashId( "OilBarrel" );
		uint64_t evId = hashId( "CustomDoorEv" );
		std::array<uint64_t, 3> sigs{ hashId( "SeqB" ), hashId( "K1" ),
									  hashId( "K3" ) }; // B without A + 2 of 3!
		std::array<uint8_t, 4> graphBools{ 0u, 0u, 1u, 0u };

		TriggerEvalContext ctx{};
		ctx.entities = ents;
		ctx.actorPerception = std::span( &ap, 1u );
		ctx.sensoryObservations = std::span( &sightObs, 1u );
		ctx.scentStimuli = std::span( &scent, 1u );
		ctx.touchStimuli = std::span( &touch, 1u );
		ctx.tasteStimuli = std::span( &taste, 1u );
		ctx.brokenParts = std::span( &bp, 1u );
		ctx.destroyedProps = std::span( &prop, 1u );
		ctx.firedEventTypeIds = std::span( &evId, 1u );
		ctx.activeSignals = sigs;
		ctx.nodeGraphBooleans = graphBools;
		ctx.weather = WeatherSnapshot{ 0.75f, 280.0f, 10.0f, 0.2f };
		tw.step( 0.2f, ctx, out );

		require( hasFiredSig( "Entered" ), "EnterVolume must fire" );
		require( hasFiredSig( "HystRising" ), "Schmitt hysteresis must fire on rise >= 0.65" );
		require( hasFiredSig( "SightOK" ), "SightSpotted must fire" );
		require( hasFiredSig( "ScentOK" ), "ScentDetected must fire" );
		require( hasFiredSig( "TouchOK" ), "TouchContact must fire" );
		require( hasFiredSig( "TasteOK" ), "TasteDetected must fire" );
		require( hasFiredSig( "AlertOK" ), "AlertStateEquals must fire" );
		require( hasFiredSig( "EvOK" ), "EventBusTypeFired must fire" );
		require( hasFiredSig( "PartOK" ), "PartBroken must fire" );
		require( hasFiredSig( "PropOK" ), "PropDestroyed must fire" );
		require( hasFiredSig( "WeatherOK" ), "WeatherCondition must fire" );
		require( hasFiredSig( "GraphOK" ), "NodeGraphBooleanOutput must fire" );
		require( hasFiredSig( "OffScreenOK" ), "OffScreenForSec must fire" );
		require( hasFiredSig( "PsychToMOK" ), "Emotion/Stress/Exhausted/LookingAway/Unaware must all pass" );
		require( hasFiredSig( "KofNOK" ), "AtLeastKOfN (2 of 3) must fire" );
		require( hasFiredSig( "FuseOK" ), "CountdownElapsed must fire at 0.4s >= 0.35s" );
		require( hasFiredSig( "TickOK" ), "PeriodicIntervalSec must fire at 0.4s >= 0.3s" );
		require( !hasFiredSig( "SeqAB_Fired" ), "OrderedSequence MUST reject B before A" );
	}

	// Step 3: StayInVolume + Noisy Schmitt hysteresis chatter test (oscillating 0.40 -> 0.72 -> 0.38 -> 0.75
	// NEVER re-fires!)
	{
		SpatialEntitySnapshot player{};
		player.entityId = 1u;
		player.posCm[0] = 500.0f;
		const float noisySusp[] = { 0.45f, 0.72f, 0.35f,
									0.78f, 0.20f, 0.70f }; // Drops <=0.30 on index 4, re-fires on index 5!
		int hystFires = 0;
		bool stayedFired = false;
		bool delayFired = false;
		for ( float s : noisySusp ) {
			ActorPerceptionSnapshot ap{};
			ap.actorId = 7u;
			ap.suspicion01 = s;
			TriggerEvalContext ctx{};
			ctx.entities = std::span( &player, 1u );
			ctx.actorPerception = std::span( &ap, 1u );
			tw.step( 0.25f, ctx, out );
			if ( hasFiredSig( "HystRising" ) )
				++hystFires;
			if ( hasFiredSig( "Stayed" ) )
				stayedFired = true;
			if ( hasFiredSig( "DelayOK" ) )
				delayFired = true;
		}
		require( hystFires == 1, "Schmitt hysteresis must suppress chatter above fallThreshold (0.30) and only "
								 "re-fire after dropping <= 0.30!" );
		require( stayedFired, "StayInVolume must fire once minStaySec elapsed" );
		require( delayFired, "AfterDelaySec must fire" );

		// Now exit box
		player.posCm[0] = 900.0f;
		TriggerEvalContext exitCtx{};
		exitCtx.entities = std::span( &player, 1u );
		tw.step( 0.1f, exitCtx, out );
		require( hasFiredSig( "Exited" ), "ExitVolume must fire when leaving box" );
	}

	// Step 4: OrderedSequence A->B (reject expired gap, then accept within window) + SustainedNoise
	{
		uint64_t sigA = hashId( "SeqA" );
		uint64_t sigB = hashId( "SeqB" );
		TriggerEvalContext cA{};
		cA.activeSignals = std::span( &sigA, 1u );
		tw.step( 0.1f, cA, out );
		require( !hasFiredSig( "SeqAB_Fired" ), "A alone must not fire A->B" );

		// Let gap expire (1.2s > 1.0s)
		TriggerEvalContext cEmpty{};
		tw.step( 1.2f, cEmpty, out );
		TriggerEvalContext cB{};
		cB.activeSignals = std::span( &sigB, 1u );
		tw.step( 0.1f, cB, out );
		require( !hasFiredSig( "SeqAB_Fired" ), "OrderedSequence MUST reject expired gap!" );

		// Now A then B within 0.4s -> MUST fire!
		tw.step( 0.1f, cA, out );
		tw.step( 0.4f, cB, out );
		require( hasFiredSig( "SeqAB_Fired" ), "OrderedSequence MUST fire on A->B within maxGapSec!" );

		// Sustained noise >= 1.5s: brief spike (0.6s) then silence resets, continuous 1.6s fires!
		SoundStimulusInput loud{
			0u, 1u, 68.0f, engine::ai::senses::toTagU16( engine::ai::senses::SensoryTag::Footstep ), 0u, {} };
		TriggerEvalContext cLoud{};
		cLoud.soundStimuli = std::span( &loud, 1u );
		tw.step( 0.6f, cLoud, out );
		require( !hasFiredSig( "SustainedNoiseFired" ), "0.6s spike must NOT satisfy 1.5s sustained noise" );
		tw.step( 0.1f, cEmpty, out ); // drops -> resets accumulator!
		tw.step( 0.9f, cLoud, out );
		require( !hasFiredSig( "SustainedNoiseFired" ), "0.9s after reset must NOT fire yet" );
		tw.step( 0.7f, cLoud, out );
		require( hasFiredSig( "SustainedNoiseFired" ), "1.6s continuous noise MUST fire SustainedNoise" );
	}

	// Step 5: Debounce + Cooldown
	{
		uint64_t held = hashId( "HeldSig" );
		TriggerEvalContext cHeld{};
		cHeld.activeSignals = std::span( &held, 1u );
		tw.step( 0.25f, cHeld, out );
		require( !hasFiredSig( "DebouncedOK" ), "debounce 0.4s must not fire at 0.25s" );
		tw.step( 0.25f, cHeld, out );
		require( hasFiredSig( "DebouncedOK" ), "debounce 0.4s must fire at 0.50s" );
		// Immediate next tick within cooldown (0.6s) must not fire
		tw.step( 0.45f, cHeld, out );
		require( !hasFiredSig( "DebouncedOK" ), "cooldown 0.6s must block re-fire" );
		tw.step( 0.25f, cHeld, out ); // cooldown elapsed, debounce starts
		tw.step( 0.45f, cHeld, out ); // debounce elapsed -> fires again!
		require( hasFiredSig( "DebouncedOK" ), "must fire again after cooldown + debounce" );
	}

	// Step 6: Hierarchical Statechart transition Ambient -> CombatPhase1 activates Combat parent but skips
	// CombatPhase3!
	{
		uint64_t go = hashId( "StartBoss" );
		TriggerEvalContext cGo{};
		cGo.activeSignals = std::span( &go, 1u );
		tw.step( 0.05f, cGo, out );
		require( tw.currentPhase() == EncounterPhaseId::CombatPhase1, "must transition into CombatPhase1" );

		uint64_t ping = hashId( "CombatPing" );
		TriggerEvalContext cPing{};
		cPing.activeSignals = std::span( &ping, 1u );
		tw.step( 0.05f, cPing, out );
		require( hasFiredSig( "ParentCombatActive" ),
				 "parent Combat-scoped trigger MUST be active during child CombatPhase1" );
		require( !hasFiredSig( "Phase3Active" ),
				 "CombatPhase3-scoped trigger must stay skipped in CombatPhase1" );
	}

	// Step 7: Trace Recorder + Mermaid/DOT Export
	require( tw.trace().size() > 5u,
			 "ChoreographyTraceRecorder must capture evaluation/hysteresis/fire events" );
	const std::string mermaidState = tw.exportMermaidStateDiagram();
	const std::string mermaidFlow = tw.exportMermaidFlowchart();
	const std::string dotGraph = tw.exportDotGraph();
	require( mermaidState.find( "stateDiagram-v2" ) != std::string::npos &&
				 mermaidState.find( "CombatPhase1" ) != std::string::npos,
			 "Mermaid stateDiagram-v2 export invalid" );
	require( mermaidFlow.find( "flowchart TD" ) != std::string::npos, "Mermaid flowchart export invalid" );
	require( dotGraph.find( "digraph" ) != std::string::npos, "DOT graph export invalid" );

	std::printf( "[PASS] 2. Full Trigger Gamut, Combinators, Predictive Intercept, Hysteresis, Statecharts & "
				 "Trace/Mermaid\n" );
}

// ============================================================================
// 3. Paths, Dwell, Signal-Gated Hold, Weighted Branching, Env Cost & Warp Hints
// ============================================================================
void testPathsBranchingDwellSignalAndEnvCost() {
	NpcPathAndBlockingSystem pbs;
	// Guard walks Loop: wp0 -> wp1 (dwell 1.0s + InspectClue) -> wp2 (WaitForSignal "GateOpened") -> wp0
	pbs.addPath( NpcPathBuilder( "SentryLoop" )
					 .loop()
					 .addWaypoint( V3{ 0.0f, 0.0f, 0.0f }, MovementGait::Walk )
					 .addWaypoint( V3{ 200.0f, 0.0f, 0.0f }, MovementGait::Walk, 1.0f, NpcGesture::InspectClue )
					 .addWaypoint( V3{ 400.0f, 0.0f, 0.0f }, MovementGait::Walk )
					 .withWaitForSignal( "GateOpened" )
					 .withEmitSignal( "ReachedGate" )
					 .build() );

	// Weighted branching patrol (deterministic!)
	pbs.addPath( NpcPathBuilder( "BranchPatrol" )
					 .weightedBranching( 0xCAFEBABEull )
					 .addWaypoint( V3{ 0.0f, 0.0f, 0.0f }, MovementGait::Sprint )
					 .withBranch( 1u, 0.7f )
					 .withBranch( 2u, 0.3f )
					 .addWaypoint( V3{ 80.0f, 0.0f, 0.0f }, MovementGait::Sprint )
					 .withBranch( 0u, 1.0f )
					 .addWaypoint( V3{ 0.0f, 80.0f, 0.0f }, MovementGait::Sprint )
					 .withBranch( 0u, 1.0f )
					 .build() );

	pbs.registerActor( 1u, V3{ 0.0f, 0.0f, 0.0f } );
	pbs.assignPath( 1u, hashId( "SentryLoop" ), 1u, 1.0f );

	DynamicStagingContext stg{};
	bool sawWarpWindow = false;
	bool sawInspectClueDwell = false;
	bool sawReachedGateSig = false;

	// Walk to wp1 (200 cm @ 155 cm/s => ~1.3s), then dwell 1.0s, then walk to wp2 (~1.3s)
	for ( int i = 0; i < 60; ++i ) {
		pbs.step( 0.1f, stg );
		const auto* a = pbs.findActor( 1u );
		if ( a->locomotionWarpHint().warpWindowActive != 0u && a->locomotionWarpHint().brakingAlpha01 > 0.0f )
			sawWarpWindow = true;
		if ( a->isDwelling() && a->activeGesture() == NpcGesture::InspectClue )
			sawInspectClueDwell = true;
		if ( containsSignal( pbs.emittedSignals(), "ReachedGate" ) )
			sawReachedGateSig = true;
	}
	require( sawWarpWindow, "LocomotionWarpHint braking window must activate on approach" );
	require( sawInspectClueDwell, "guard must dwell with InspectClue gesture at wp1" );
	require( sawReachedGateSig, "wp2 must emit ReachedGate signal" );
	require( pbs.findActor( 1u )->isWaitingForSignal(), "guard must hold indefinitely waiting for GateOpened" );

	// Step another 3 seconds without signal -> MUST remain held at wp2!
	for ( int i = 0; i < 30; ++i )
		pbs.step( 0.1f, stg );
	require( pbs.findActor( 1u )->isWaitingForSignal() && pbs.findActor( 1u )->currentKnotIdx == 2u,
			 "guard must stay held at wp2 until GateOpened fires" );

	// Fire GateOpened -> MUST advance immediately to wp0!
	pbs.notifySignal( hashId( "GateOpened" ) );
	require( !pbs.findActor( 1u )->isWaitingForSignal() && pbs.findActor( 1u )->currentKnotIdx == 0u,
			 "guard must advance immediately when GateOpened fires" );

	// Deterministic WeightedBranching check (two independent worlds produce identical knot sequence!)
	auto runBranchRun = []() {
		NpcPathAndBlockingSystem w;
		w.addPath( NpcPathBuilder( "BP" )
					   .weightedBranching( 0x12345678ull )
					   .addWaypoint( V3{ 0.0f, 0.0f, 0.0f }, MovementGait::Sprint )
					   .withBranch( 1u, 0.65f )
					   .withBranch( 2u, 0.35f )
					   .addWaypoint( V3{ 40.0f, 0.0f, 0.0f }, MovementGait::Sprint )
					   .withBranch( 0u, 1.0f )
					   .addWaypoint( V3{ 0.0f, 40.0f, 0.0f }, MovementGait::Sprint )
					   .withBranch( 0u, 1.0f )
					   .build() );
		w.registerActor( 9u, V3{ 0.0f, 0.0f, 0.0f } );
		w.assignPath( 9u, hashId( "BP" ), 0u, 1.0f );
		DynamicStagingContext s{};
		std::vector<uint32_t> visits;
		for ( int t = 0; t < 120; ++t ) {
			w.step( 0.05f, s );
			for ( const auto& wa : w.waypointArrivals() )
				visits.push_back( wa.knotIdx );
		}
		return visits;
	};
	const auto runA = runBranchRun();
	const auto runB = runBranchRun();
	require( runA == runB && runA.size() > 10u, "WeightedBranching must be 100% deterministic" );
	const bool visited1 = std::find( runA.begin(), runA.end(), 1u ) != runA.end();
	const bool visited2 = std::find( runA.begin(), runA.end(), 2u ) != runA.end();
	require( visited1 && visited2, "WeightedBranching must organically visit both branches" );

	// Environmental Path-Cost Modulator: stealth prefers dark, quiet, downwind, dry shelter
	DynamicStagingContext envCtx{};
	envCtx.primaryTargetPosCm = V3{ 500.0f, 0.0f, 0.0f };
	envCtx.windVelocityMps = V3{ 5.0f, 0.0f, 0.0f }; // blows +X from x=0 toward target at x=500!
	envCtx.rainIntensity01 = 0.85f;
	EnvironmentalPathPreferences stealthPrefs{ 1.0f, 1.0f, 1.0f, 1.0f };
	const EnvironmentalPathSample badSample{ V3{ 100.0f, 0.0f, 0.0f }, 2000.0f, 75.0f,
											 0.0f }; // bright, loud, upwind, exposed
	const EnvironmentalPathSample goodSample{ V3{ 900.0f, 0.0f, 0.0f }, 2.0f, 22.0f,
											  1.0f }; // dark, quiet, downwind, sheltered
	const float badCost = evaluateEnvironmentalSegmentCost( badSample, stealthPrefs, envCtx, pbs.config() );
	const float goodCost = evaluateEnvironmentalSegmentCost( goodSample, stealthPrefs, envCtx, pbs.config() );
	require( goodCost * 3.0f < badCost,
			 "EnvironmentalPathCostModulator must strongly favor shadow/quiet/downwind/shelter" );

	std::printf( "[PASS] 3. Movement Paths, Dwell, Signal-Gated Hold, Deterministic Branching, Env Cost & Warp "
				 "Hints\n" );
}

// ============================================================================
// 4. Synced Blocking Beat, Dynamic Relative Marks, Camera Cheating & Off-Screen
// ============================================================================
void testSyncedBeatsRelativeMarksAndCameraStaging() {
	NpcPathAndBlockingSystem pbs;
	pbs.addBlockingMark( BlockingMark::makeStatic( "DoorwayAmbush", V3{ 300.0f, 0.0f, 0.0f }, 0.0f,
												   BlockingPosture::WallCover, NpcGesture::CrouchCover ) );
	pbs.addBlockingMark( BlockingMark::makeStatic( "BalconyLookout", V3{ 0.0f, 360.0f, 0.0f }, -1.57f,
												   BlockingPosture::Crouched, NpcGesture::CrouchCover ) );
	pbs.addBlockingMark( BlockingMark::makeStatic( "Phase2StrikePoint", V3{ 600.0f, 200.0f, 0.0f } ) );

	// Actor A (sprinter, 300 cm @ 560 cm/s => ~0.55s), Actor B (sneaker, 360 cm @ 110 cm/s => ~3.3s -> ~2.7s
	// later!)
	pbs.registerActor( 10u, V3{ 0.0f, 0.0f, 0.0f } );
	pbs.registerActor( 20u, V3{ 0.0f, 0.0f, 0.0f } );

	SyncedBlockingBeatDesc beat{};
	beat.name = "AmbushBarrier";
	beat.emitOnReadySignalHash = hashId( "BeatReady" );
	beat.autoStart = true;
	beat.assignments.push_back( SyncedBeatAssignment{ 10u, hashId( "DoorwayAmbush" ), MovementGait::Sprint,
													  NpcGesture::CrouchCover, BlockingPosture::WallCover, 0ull,
													  hashId( "Phase2StrikePoint" ), 0u, 1u } );
	beat.assignments.push_back( SyncedBeatAssignment{ 20u, hashId( "BalconyLookout" ), MovementGait::Sneak,
													  NpcGesture::CrouchCover, BlockingPosture::Crouched, 0ull,
													  hashId( "Phase2StrikePoint" ), 0u, 2u } );
	pbs.addSyncedBeat( beat );

	DynamicStagingContext stg{};
	int aArriveTick = -1;
	int readyTick = -1;
	bool aHeldInCover = false;
	for ( int t = 0; t < 100; ++t ) {
		pbs.step( 0.05f, stg );
		const auto* a = pbs.findActor( 10u );
		const auto* b = pbs.findActor( 20u );
		if ( aArriveTick < 0 && a->isAtBlockingMark() )
			aArriveTick = t;
		if ( aArriveTick >= 0 && readyTick < 0 && a->activeGesture() == NpcGesture::CrouchCover &&
			 a->blockingPosture() == BlockingPosture::WallCover )
			aHeldInCover = true;
		if ( containsSignal( pbs.emittedSignals(), "BeatReady" ) ) {
			readyTick = t;
			// Both MUST advance to Phase2StrikePoint on the EXACT same frame!
			require( a->activeMarkHash == hashId( "Phase2StrikePoint" ) &&
						 b->activeMarkHash == hashId( "Phase2StrikePoint" ),
					 "BOTH actors must advance to Phase 2 on the exact BeatReady frame!" );
			break;
		}
	}
	require( aArriveTick >= 0 && readyTick > aArriveTick + 25,
			 "Actor A must arrive >= 1.25s before Actor B and wait cleanly" );
	require( aHeldInCover, "Actor A must hold cleanly in CrouchCover/WallCover while waiting" );
	require( readyTick >= 0, "BeatReady signal must fire once both arrive" );

	// Dynamic Relative Blocking Marks: BehindCoverFromTarget adapts when primary cover breaks!
	pbs.addBlockingMark(
		BlockingMark::makeRelative( "DynCover", RelativeAnchorKind::BehindCoverFromTarget, 200.0f ) );
	BlockingMark cheat0 = BlockingMark::makeRelative(
		"CheatSpeaker0", RelativeAnchorKind::ConversationalSemiCircleCheatedToCamera, 150.0f );
	cheat0.posCm = V3{ 0.0f, 0.0f, 0.0f };
	cheat0.conversationSlotIdx = 0u;
	cheat0.conversationSlotCount = 2u;
	pbs.addBlockingMark( cheat0 );

	CoverSegmentRef cov1{ 1u, { 100.0f, 0.0f, 0.0f }, { -1.0f, 0.0f, 0.0f }, 80.0f, 55.0f, 1u, {} };
	CoverSegmentRef cov2{ 2u, { -400.0f, 0.0f, 0.0f }, { -1.0f, 0.0f, 0.0f }, 80.0f, 55.0f, 1u, {} };
	std::array<CoverSegmentRef, 2> covers{ cov1, cov2 };
	stg.primaryTargetPosCm = V3{ 500.0f, 0.0f, 0.0f };
	stg.coverSegments = covers;
	stg.camera.valid = true;
	stg.camera.posCm[0] = 0.0f;
	stg.camera.posCm[1] = -400.0f;
	stg.camera.forwardDir[0] = 0.0f;
	stg.camera.forwardDir[1] = 1.0f;
	pbs.step( 0.05f, stg );
	const V3 coverBefore = pbs.resolvedMark( hashId( "DynCover" ) )->posCm;
	const V3 cheatCamSouth = pbs.resolvedMark( hashId( "CheatSpeaker0" ) )->posCm;
	require( coverBefore.x < 100.0f && coverBefore.x > 0.0f, "DynCover must shelter behind intact cov1" );
	require( cheatCamSouth.y > 0.0f,
			 "Camera-cheated semi-circle must open toward South camera (speakers on North arc)" );

	// Destroy cov1 + flip camera to North (+Y) -> DynCover moves to cov2 AND semi-circle flips to open North!
	covers[0].intact = 0u;
	stg.camera.posCm[1] = 400.0f;
	stg.camera.forwardDir[1] = -1.0f;
	pbs.step( 0.05f, stg );
	const V3 coverAfter = pbs.resolvedMark( hashId( "DynCover" ) )->posCm;
	const V3 cheatCamNorth = pbs.resolvedMark( hashId( "CheatSpeaker0" ) )->posCm;
	require( coverAfter.x < -400.0f, "Destroyed cover must dynamically relocate mark behind intact cov2!" );
	require( cheatCamNorth.y < 0.0f,
			 "Rotating camera 180 deg must rotate cheated semi-circle to open sightline toward North camera!" );

	std::printf( "[PASS] 4. Synced Blocking Beats, Dynamic Relative Marks & Camera-Cheated Staging\n" );
}

// ============================================================================
// 5. Elastic Formation + Corridor Collapse, Doorway Etiquette, Walk-and-Talk & Overwatch
// ============================================================================
void testFormationsDoorwayWalkAndTalkAndOverwatch() {
	// 5A. Elastic 5-unit Wedge -> Narrow 160 cm Alley -> Column -> Open Courtyard -> Wedge!
	{
		NpcPathAndBlockingSystem pbs;
		pbs.addPath( NpcPathBuilder( "March" )
						 .linearOneShot()
						 .addWaypoint( V3{ 3000.0f, 0.0f, 0.0f }, MovementGait::Walk )
						 .build() );
		pbs.registerActor( 1u, V3{ 400.0f, 0.0f, 0.0f } );
		pbs.assignPath( 1u, hashId( "March" ), 0u, 1.0f );

		FormationGroupDesc fg{};
		fg.groupId = 1u;
		fg.leaderActorId = 1u;
		fg.preset = FormationPreset::Wedge;
		fg.spacingCm = 140.0f;
		fg.narrowCorridorThresholdCm = 220.0f;
		fg.corridorWidthCm = 1000.0f;
		for ( uint32_t m = 2u; m <= 5u; ++m ) {
			pbs.registerActor( m, V3{ 200.0f, float( m ) * 40.0f, 0.0f } );
			fg.members.push_back( FormationMemberDesc{ m, {} } );
		}
		pbs.addFormation( fg );

		DynamicStagingContext stg{};
		for ( int i = 0; i < 60; ++i )
			pbs.step( 0.05f, stg );
		require( pbs.findFormation( 1u )->effectivePreset == FormationPreset::Wedge,
				 "open courtyard must use Wedge" );
		const float openMaxLat =
			std::max( std::abs( pbs.findActor( 2u )->posCm[1] ), std::abs( pbs.findActor( 3u )->posCm[1] ) );
		require( openMaxLat > 80.0f, "Wedge members must spread laterally in open courtyard" );

		// Enter narrow 160 cm alley -> auto-collapse to single-file Column!
		pbs.setFormationCorridorWidth( 1u, 160.0f );
		for ( int i = 0; i < 80; ++i )
			pbs.step( 0.05f, stg );
		require( pbs.findFormation( 1u )->effectivePreset == FormationPreset::Column,
				 "160 cm alley must auto-collapse Wedge to single-file Column" );
		float alleyMaxLat = 0.0f;
		for ( uint32_t m = 2u; m <= 5u; ++m )
			alleyMaxLat = std::max( alleyMaxLat, std::abs( pbs.findActor( m )->posCm[1] ) );
		require( alleyMaxLat < 25.0f, "Column members must align tightly along centerline in 160 cm alley" );

		// Re-enter open courtyard -> fan back to Wedge!
		pbs.setFormationCorridorWidth( 1u, 900.0f );
		for ( int i = 0; i < 80; ++i )
			pbs.step( 0.05f, stg );
		require( pbs.findFormation( 1u )->effectivePreset == FormationPreset::Wedge,
				 "opening corridor must fan back into Wedge" );
		const float reopenMaxLat =
			std::max( std::abs( pbs.findActor( 2u )->posCm[1] ), std::abs( pbs.findActor( 3u )->posCm[1] ) );
		require( reopenMaxLat > 80.0f, "Wedge must spread back out in courtyard" );
	}

	// 5B. Doorway Yield Etiquette: Subordinate (rank 1) yields to Officer (rank 2) in narrow corridor
	{
		NpcPathAndBlockingSystem pbs;
		pbs.addPath( NpcPathBuilder( "East" )
						 .linearOneShot()
						 .addWaypoint( V3{ 600.0f, 0.0f, 0.0f }, MovementGait::Walk )
						 .build() );
		pbs.addPath( NpcPathBuilder( "West" )
						 .linearOneShot()
						 .addWaypoint( V3{ -600.0f, 0.0f, 0.0f }, MovementGait::Walk )
						 .build() );
		pbs.registerActor( 100u, V3{ -100.0f, 0.0f, 0.0f }, 0.0f, 1u, 1u, /*rank=*/2u ); // Officer
		pbs.registerActor( 101u, V3{ 100.0f, 0.0f, 0.0f }, 3.14f, 1u, 1u, /*rank=*/1u ); // Subordinate
		pbs.setActorCorridorWidth( 100u, 150.0f );
		pbs.setActorCorridorWidth( 101u, 150.0f );
		pbs.assignPath( 100u, hashId( "East" ), 0u, 1.0f );
		pbs.assignPath( 101u, hashId( "West" ), 0u, 1.0f );

		DynamicStagingContext stg{};
		bool subYielded = false;
		bool officerYielded = false;
		for ( int t = 0; t < 40; ++t ) {
			pbs.step( 0.05f, stg );
			if ( pbs.findActor( 101u )->isYielding() && pbs.findActor( 101u )->shoulderTurnRad > 0.3f )
				subYielded = true;
			if ( pbs.findActor( 100u )->isYielding() )
				officerYielded = true;
		}
		require( subYielded && !officerYielded,
				 "Subordinate must yield with shoulder-turn while Officer walks unimpeded!" );
		require( pbs.findActor( 100u )->posCm[0] > 120.0f,
				 "Officer must pass cleanly through doorway without deadlock" );
	}

	// 5C. Rubber-Band Walk-and-Talk Pacing (matches sprint & pauses/looks back on player stop!)
	{
		EncounterChoreographer ch;
		createWalkAndTalkScene( ch, WalkAndTalkSceneDesc{} );
		EncounterStepInput in{};
		in.staging.playerPosCm = V3{ 0.0f, 0.0f, 0.0f };
		in.staging.playerForward = V3{ 1.0f, 0.0f, 0.0f };
		// Player sprints!
		in.staging.playerSpeedCmps = 540.0f;
		in.staging.playerStoppedSec = 0.0f;
		ch.step( 0.1f, in );
		require( ch.pathing().findActor( 10u )->movementGait() == MovementGait::Sprint,
				 "WalkAndTalk companion must ramp up to Sprint when player sprints!" );
		// Player stops for 0.6s -> companion pauses, turns to look back, pauses dialogue!
		in.staging.playerSpeedCmps = 0.0f;
		in.staging.playerStoppedSec = 0.6f;
		ch.step( 0.1f, in );
		const auto* comp = ch.pathing().findActor( 10u );
		require( comp->activeGesture() == NpcGesture::PauseLookBack && comp->dialoguePacingFactor == 0.0f,
				 "WalkAndTalk companion must pause and look back when player stops!" );
	}

	// 5D. Cover-to-Cover Bounding Overwatch: Fireteam A suppresses while B bounds -> automatic role swap!
	{
		EncounterChoreographer ch;
		createBoundingOverwatchSquad( ch, BoundingOverwatchSquadDesc{} );
		EncounterStepInput in{};
		ch.step( 0.05f, in );
		require( ch.pathing().findActor( 21u )->currentOverwatchRole() == OverwatchRole::Suppressing,
				 "Fireteam A must suppress initially" );
		require( ch.pathing().findActor( 23u )->currentOverwatchRole() == OverwatchRole::Bounding,
				 "Fireteam B must bound initially" );
		for ( int t = 0; t < 40; ++t )
			ch.step( 0.05f, in );
		const auto* ow = ch.pathing().findOverwatch( 1u );
		require( ow && ow->swapCount >= 1u,
				 "BoundingOverwatch must automatically swap roles once Team B reaches cover!" );
		require( ch.pathing().findActor( 23u )->currentOverwatchRole() == OverwatchRole::Suppressing ||
					 ch.pathing().findActor( 21u )->currentOverwatchRole() == OverwatchRole::Bounding,
				 "After swap, Team B suppresses while Team A bounds forward!" );
	}

	std::printf(
		"[PASS] 5. Elastic Wedge<->Column Collapse, Doorway Etiquette, Walk-and-Talk & Bounding Overwatch\n" );
}

// ============================================================================
// 6. End-to-End "Lantern Ambush" (Fluent C++ == Strict JSON Parity) +
//    Dynamic Role Reassignment + Multi-Actor Paired Beats
// ============================================================================
void testLanternAmbushParityRoleReassignmentAndPairedBeats() {
	// 6A. Fluent C++ vs Strict JSON exact parity on "Lantern Ambush"
	EncounterChoreographer cppChoreo;
	cppChoreo.triggers().setInitialPhase( EncounterPhaseId::Ambient );
	cppChoreo.addBlockingMark( BlockingMark::makeStatic( "BalconyLookout", V3{ 800.0f, 300.0f, 300.0f }, -1.57f,
														 BlockingPosture::Crouched, NpcGesture::CrouchCover,
														 25.0f ) );
	cppChoreo.addPath( NpcPathBuilder( "AlleyFlankPath" )
						   .linearOneShot()
						   .addWaypoint( V3{ 400.0f, -200.0f, 0.0f }, MovementGait::Sprint )
						   .addWaypoint( V3{ 200.0f, 0.0f, 0.0f }, MovementGait::Sprint )
						   .build() );
	cppChoreo.spawnActor(
		ChoreographyActorDesc{ 1u, V3{ 700.0f, 100.0f, 300.0f }, 0.0f, 5u, 1u, 1u, 1u, MovementGait::Walk } );
	cppChoreo.spawnActor(
		ChoreographyActorDesc{ 2u, V3{ 500.0f, -300.0f, 0.0f }, 0.0f, 5u, 1u, 1u, 2u, MovementGait::Walk } );
	cppChoreo.addTrigger(
		TriggerBuilder( "LanternAmbush" )
			.inPhase( EncounterPhaseId::Ambient )
			.anyOf()
			.whenPropDestroyed( hashId( "CourtyardLantern" ) )
			.whenSoundHeard( 55.0f, engine::ai::senses::SensoryTag::Footstep )
			.oneShot()
			.withPriority( 100 )
			.thenTransitionPhase( EncounterPhaseId::Ambush )
			.thenMoveToBlockingMark( 1u, "BalconyLookout", static_cast<int32_t>( MovementGait::Sprint ) )
			.thenStartPath( 2u, "AlleyFlankPath" )
			.thenAlertSquad( 5u, engine::ai::AlertState::Combat, V3{ 200.0f, 0.0f, 0.0f }, 1.0f )
			.thenFireSignal( "AmbushStarted" )
			.build() );
	cppChoreo.addTrigger( TriggerBuilder( "CascadeAmbushCue" )
							  .inPhase( EncounterPhaseId::Ambush )
							  .whenSignal( "AmbushStarted" )
							  .oneShot()
							  .thenEmitEventBusCue( "AmbushMusicStinger", 1u, V3{ 200.0f, 0.0f, 0.0f }, 1.0f )
							  .build() );

	const std::string lanternJson = R"({
		"schema_version": 1,
		"initial_phase": "Ambient",
		"paths": [
			{
				"name": "AlleyFlankPath",
				"mode": "LinearOneShot",
				"waypoints": [
					{ "pos_cm": [400.0, -200.0, 0.0], "gait": "Sprint", "arrival_radius_cm": 35.0, "dwell_sec": 0.0, "gesture": "None", "emit_signal": "", "wait_for_signal": "" },
					{ "pos_cm": [200.0, 0.0, 0.0], "gait": "Sprint", "arrival_radius_cm": 35.0, "dwell_sec": 0.0, "gesture": "None", "emit_signal": "", "wait_for_signal": "" }
				]
			}
		],
		"blocking_marks": [
			{ "name": "BalconyLookout", "pos_cm": [800.0, 300.0, 300.0], "facing_yaw_rad": -1.57, "posture": "Crouched", "gesture": "CrouchCover", "arrival_tolerance_cm": 25.0 }
		],
		"actors": [
			{ "actor_id": 1, "pos_cm": [700.0, 100.0, 300.0], "yaw_rad": 0.0, "squad_id": 5, "faction_id": 1, "gait": "Walk", "initial_path": "", "initial_mark": "" },
			{ "actor_id": 2, "pos_cm": [500.0, -300.0, 0.0], "yaw_rad": 0.0, "squad_id": 5, "faction_id": 1, "gait": "Walk", "initial_path": "", "initial_mark": "" }
		],
		"triggers": [
			{
				"name": "LanternAmbush",
				"combinator": "AnyOf",
				"min_k": 1,
				"max_gap_sec": 5.0,
				"phase": "Ambient",
				"debounce_sec": 0.0,
				"cooldown_sec": 0.0,
				"max_fire_count": 1,
				"priority": 100,
				"enabled": true,
				"conditions": [
					{ "kind": "PropDestroyed", "target_name": "CourtyardLantern", "actor_id": 0, "param0": 0.0, "tag": "" },
					{ "kind": "SoundHeard", "target_name": "", "actor_id": 0, "param0": 55.0, "tag": "Footstep" }
				],
				"actions": [
					{ "kind": "TransitionPhase", "actor_id": 0, "target_name": "Ambush", "param_uint": 0, "param_float": 0.0, "pos_cm": [0.0, 0.0, 0.0] },
					{ "kind": "MoveToBlockingMark", "actor_id": 1, "target_name": "BalconyLookout", "param_uint": 0, "param_float": 0.0, "pos_cm": [0.0, 0.0, 0.0] },
					{ "kind": "StartPath", "actor_id": 2, "target_name": "AlleyFlankPath", "param_uint": 0, "param_float": 1.0, "pos_cm": [0.0, 0.0, 0.0] },
					{ "kind": "AlertSquad", "actor_id": 0, "target_name": "Combat", "param_uint": 5, "param_float": 1.0, "pos_cm": [200.0, 0.0, 0.0] },
					{ "kind": "FireScriptedSignal", "actor_id": 0, "target_name": "AmbushStarted", "param_uint": 0, "param_float": 1.0, "pos_cm": [0.0, 0.0, 0.0] }
				]
			},
			{
				"name": "CascadeAmbushCue",
				"combinator": "AllOf",
				"min_k": 1,
				"max_gap_sec": 5.0,
				"phase": "Ambush",
				"debounce_sec": 0.0,
				"cooldown_sec": 0.0,
				"max_fire_count": 1,
				"priority": 0,
				"enabled": true,
				"conditions": [
					{ "kind": "ScriptedSignal", "target_name": "AmbushStarted", "actor_id": 0, "param0": 0.0, "tag": "" }
				],
				"actions": [
					{ "kind": "EmitEventBusCue", "actor_id": 1, "target_name": "AmbushMusicStinger", "param_uint": 0, "param_float": 1.0, "pos_cm": [200.0, 0.0, 0.0] }
				]
			}
		]
	})";

	EncounterChoreographer jsonChoreo;
	auto loadRes = jsonChoreo.loadEncounterFromJson( lanternJson, "lantern_ambush.json" );
	if ( !loadRes )
		std::fprintf( stderr, "JSON encounter load failed: %s\n", loadRes.error().format().c_str() );
	require( bool( loadRes ), "strict JSON Lantern Ambush encounter must load cleanly" );

	// Step both with destroyed lantern + verify exact parity + cascading signal + EventBus bridge!
	EventBus bus;
	bus.registerEvent<ChoreographyCueEvent>();
	bus.registerEvent<ChoreographySignalEvent>();
	bus.registerEvent<ChoreographyAlertEvent>();

	uint64_t destroyed = hashId( "CourtyardLantern" );
	EncounterStepInput in{};
	in.destroyedProps = std::span( &destroyed, 1u );
	cppChoreo.step( 0.1f, in, &bus );
	jsonChoreo.step( 0.1f, in );
	const uint32_t committed = bus.flush( []( DomainId, SimTimeNs ) {} );
	require( committed >= 3u, "EventBus bridge must commit Alert + Signal + Cue events!" );

	require( cppChoreo.triggers().currentPhase() == EncounterPhaseId::Ambush &&
				 jsonChoreo.triggers().currentPhase() == EncounterPhaseId::Ambush,
			 "Both C++ and JSON encounters must transition to Ambush phase" );
	require( containsSignal( cppChoreo.stepEmittedSignals(), "AmbushStarted" ) &&
				 containsSignal( jsonChoreo.stepEmittedSignals(), "AmbushStarted" ),
			 "Both must emit cascading AmbushStarted signal" );
	require( cppChoreo.stepEmittedCues().size() == 1u && jsonChoreo.stepEmittedCues().size() == 1u &&
				 cppChoreo.stepEmittedCues()[0].cueHash == hashId( "AmbushMusicStinger" ) &&
				 jsonChoreo.stepEmittedCues()[0].cueHash == hashId( "AmbushMusicStinger" ),
			 "Cascading signal must trigger AmbushMusicStinger cue in SAME tick for both C++ and JSON!" );

	// Continue running 15 ticks and assert bit-exact parity of actor positions/modes/alerts!
	EncounterStepInput emptyIn{};
	for ( int t = 0; t < 15; ++t ) {
		cppChoreo.step( 0.1f, emptyIn );
		jsonChoreo.step( 0.1f, emptyIn );
	}
	const auto* cppArcher = cppChoreo.pathing().findActor( 1u );
	const auto* jsonArcher = jsonChoreo.pathing().findActor( 1u );
	const auto* cppFlanker = cppChoreo.pathing().findActor( 2u );
	const auto* jsonFlanker = jsonChoreo.pathing().findActor( 2u );
	require( cppArcher->isAtBlockingMark() && jsonArcher->isAtBlockingMark(),
			 "Archer must reach BalconyLookout" );
	require( std::memcmp( cppArcher->posCm, jsonArcher->posCm, sizeof( cppArcher->posCm ) ) == 0 &&
				 std::memcmp( cppFlanker->posCm, jsonFlanker->posCm, sizeof( cppFlanker->posCm ) ) == 0,
			 "Fluent C++ and Strict JSON Lantern Ambush must achieve bit-exact parity!" );
	require( cppArcher->alertState == static_cast<uint8_t>( engine::ai::AlertState::Combat ),
			 "Squad alert must reach Combat" );

	// 6B. Dynamic Role Reassignment: Primary Archer downed mid-ambush -> Backup Archer automatically takes
	// Balcony!
	{
		EncounterChoreographer ambush;
		createPredictiveStealthAmbush( ambush, PredictiveStealthAmbushDesc{} );
		uint64_t lantern = hashId( "CourtyardLantern" );
		EncounterStepInput trigIn{};
		trigIn.destroyedProps = std::span( &lantern, 1u );
		ambush.step( 0.05f, trigIn );
		require( ambush.triggers().currentPhase() == EncounterPhaseId::Ambush, "Ambush started" );

		// Primary archer (41) gets downed mid-sprint!
		ActorPerceptionSnapshot downed{};
		downed.actorId = 41u;
		downed.healthRatio = 0.0f;
		downed.fallen = 1u;
		EncounterStepInput downIn{};
		downIn.actorPerception = std::span( &downed, 1u );
		ambush.step( 0.05f, downIn );

		require( ambush.reassignments().size() == 1u && ambush.reassignments()[0].vacatedActorId == 41u &&
					 ambush.reassignments()[0].replacementActorId == 42u,
				 "Backup archer (42) must automatically take over vacated BalconyLookout role!" );

		// Advance until reassigned backup archer (42) and flanker (43) complete AmbushSetupBeat!
		bool strikeLaunched = false;
		for ( int t = 0; t < 40; ++t ) {
			ambush.step( 0.05f, emptyIn );
			if ( ambush.triggers().currentPhase() == EncounterPhaseId::CombatPhase1 )
				strikeLaunched = true;
		}
		require( strikeLaunched, "Ambush beat MUST still complete seamlessly via backup archer reassignment!" );
	}

	// 6C. Multi-Actor Paired Beats: Changing of the Guard & Drag Wounded Ally
	{
		EncounterChoreographer guardScene;
		createChangingOfTheGuard( guardScene, ChangingOfTheGuardDesc{} );
		EncounterStepInput shiftIn{};
		shiftIn.worldTimeOfDayHours = 18.25f;
		bool shiftDone = false;
		for ( int t = 0; t < 150; ++t ) {
			guardScene.step( 0.1f, shiftIn );
			if ( containsSignal( guardScene.stepEmittedSignals(), "GuardShiftCompleted" ) )
				shiftDone = true;
		}
		require( shiftDone,
				 "ChangingOfTheGuard paired beat must complete handover and emit GuardShiftCompleted" );
		require( guardScene.pathing().findActor( 31u )->activeGesture() == NpcGesture::GuardPost,
				 "Incoming guard must hold GuardPost after handover" );
		require( guardScene.pathing().findActor( 32u )->activePathHash == hashId( "OffDutyBarracksPath" ),
				 "Outgoing guard must depart on OffDutyBarracksPath" );
	}

	std::printf( "[PASS] 6. Lantern Ambush (C++ == JSON Parity), Dynamic Role Reassignment & Paired Beats\n" );
}

// ============================================================================
// 7. 5 Codex Blueprint Factories & Cook-Time Auditor (Catching 4 Injected Bugs!)
// ============================================================================
void testBlueprintFactoriesAndEncounterAuditor() {
	// Verify all 5 ready-to-drop Codex Blueprint Factories pass static cook-time audit with 0 errors!
	{
		EncounterChoreographer c1, c2, c3, c4, c5;
		createWalkAndTalkScene( c1, WalkAndTalkSceneDesc{} );
		createBoundingOverwatchSquad( c2, BoundingOverwatchSquadDesc{} );
		createChangingOfTheGuard( c3, ChangingOfTheGuardDesc{} );
		createPredictiveStealthAmbush( c4, PredictiveStealthAmbushDesc{} );
		createMultiPhaseBossChoreography( c5, MultiPhaseBossDesc{} );
		require( auditEncounterChoreography( c1 ).passed(), "WalkAndTalk blueprint must audit cleanly" );
		require( auditEncounterChoreography( c2 ).passed(), "BoundingOverwatch blueprint must audit cleanly" );
		require( auditEncounterChoreography( c3 ).passed(), "ChangingOfTheGuard blueprint must audit cleanly" );
		require( auditEncounterChoreography( c4 ).passed(),
				 "PredictiveStealthAmbush blueprint must audit cleanly" );
		require( auditEncounterChoreography( c5 ).passed(), "MultiPhaseBoss blueprint must audit cleanly" );
	}

	// Inject ALL 4 bugs and assert auditor catches every single one!
	EncounterChoreographer buggy;
	buggy.triggers().setInitialPhase( EncounterPhaseId::Ambient );
	buggy.addBlockingMark( BlockingMark::makeStatic( "MarkA", V3{ 100.0f, 0.0f, 0.0f } ) );
	buggy.spawnActor( ChoreographyActorDesc{ 1u, V3{ 0.0f, 0.0f, 0.0f } } );

	// Bug 1: Deadlocked Blocking Barrier (releaseSignal "NeverEmittedGateKey" has zero emitters!)
	SyncedBlockingBeatDesc deadlockedBeat{};
	deadlockedBeat.name = "DeadlockedDoorBeat";
	deadlockedBeat.releaseSignalHash = hashId( "NeverEmittedGateKey" );
	deadlockedBeat.assignments.push_back(
		SyncedBeatAssignment{ 1u, hashId( "MarkA" ), MovementGait::Walk, NpcGesture::GuardPost,
							  BlockingPosture::Standing, 0ull, 0ull, 0u, 0u } );
	buggy.addSyncedBeat( deadlockedBeat );

	// Bug 2: Orphaned Signal Hash ("OrphanBroadcast" emitted with zero listeners)
	buggy.addTrigger( TriggerBuilder( "OrphanEmitter" )
						  .inPhase( EncounterPhaseId::Ambient )
						  .whenAfterDelay( 1.0f )
						  .oneShot()
						  .thenFireSignal( "OrphanBroadcast" )
						  .build() );

	// Bug 3: Unreachable Phase ("Rout" has no TransitionPhase entering it!)
	buggy.addTrigger( TriggerBuilder( "UnreachableRoutRule" )
						  .inPhase( EncounterPhaseId::Rout )
						  .whenAfterDelay( 1.0f )
						  .oneShot()
						  .thenEmitEventBusCue( "FleeCue" )
						  .build() );

	// Bug 4: Infinite Zero-Cooldown Feedback Loop (Ping -> Pong -> Ping, cooldown=0, maxFire=0, !latch!)
	buggy.addTrigger( TriggerBuilder( "LoopPing" )
						  .inPhase( EncounterPhaseId::Ambient )
						  .whenSignal( "SigPong" )
						  .withCooldown( 0.0f )
						  .withMaxFireCount( 0u )
						  .thenFireSignal( "SigPing" )
						  .build() );
	buggy.addTrigger( TriggerBuilder( "LoopPong" )
						  .inPhase( EncounterPhaseId::Ambient )
						  .whenSignal( "SigPing" )
						  .withCooldown( 0.0f )
						  .withMaxFireCount( 0u )
						  .thenFireSignal( "SigPong" )
						  .build() );

	const EncounterAuditReport rep = auditEncounterChoreography( buggy );
	require( !rep.passed(), "buggy encounter MUST fail audit!" );
	require( rep.hasKind( AuditIssueKind::DeadlockedBlockingBarrier ),
			 "auditor MUST catch DeadlockedBlockingBarrier" );
	require( rep.hasKind( AuditIssueKind::OrphanedSignalHash ), "auditor MUST catch OrphanedSignalHash" );
	require( rep.hasKind( AuditIssueKind::UnreachablePhaseOrTrigger ),
			 "auditor MUST catch UnreachablePhaseOrTrigger" );
	require( rep.hasKind( AuditIssueKind::InfiniteZeroCooldownFeedbackLoop ),
			 "auditor MUST catch InfiniteZeroCooldownFeedbackLoop" );

	std::printf( "[PASS] 7. 5 Codex Blueprint Factories & Cook-Time Auditor (4/4 Injected Bugs Caught!)\n" );
}

// ============================================================================
// 8. 1,024-Actor 18-Core Determinism (1T == 18T), 0 Steady-State Allocs,
//    < 350 B/Actor Memory Audit & M5 Max Telemetry
// ============================================================================
void test1024Actors18CoreDeterminismZeroAllocsAndMemory() {
	auto build1024World = []() {
		ChoreographyBundleConfig bundle{};
		bundle.triggers.maxTriggers = 1024u;
		bundle.triggers.maxConditions = 2048u;
		bundle.triggers.maxActions = 2048u;
		bundle.triggers.maxFiredActionsPerStep = 2048u;
		bundle.triggers.maxSpatialEntities = 1200u;
		bundle.triggers.parallelMinTriggers = 32u;
		bundle.pathing.maxActors = 1024u;
		bundle.pathing.maxPaths = 64u;
		bundle.pathing.parallelMinActors = 32u;
		bundle.choreographer.maxActors = 1024u;
		bundle.choreographer.parallelMinActors = 32u;

		EncounterChoreographer ch( bundle );
		for ( uint32_t p = 0u; p < 16u; ++p ) {
			const float y = float( p ) * 250.0f;
			ch.addPath( NpcPathBuilder( "Lane_" + std::to_string( p ) )
							.loop()
							.useSpline( ( p & 1u ) != 0u )
							.addWaypoint( V3{ 0.0f, y, 0.0f }, MovementGait::Jog )
							.addWaypoint( V3{ 800.0f, y + 80.0f, 0.0f }, MovementGait::BriskWalk, 0.2f,
										  NpcGesture::IdleScan )
							.addWaypoint( V3{ 1600.0f, y, 0.0f }, MovementGait::Walk )
							.addWaypoint( V3{ 800.0f, y - 80.0f, 0.0f }, MovementGait::Jog )
							.build() );
		}
		for ( uint32_t i = 0u; i < 1024u; ++i ) {
			ChoreographyActorDesc ad{};
			ad.actorId = i + 1u;
			ad.posCm = V3{ float( i % 64u ) * 25.0f, float( i / 64u ) * 250.0f, 0.0f };
			ad.squadId = static_cast<uint16_t>( ( i % 32u ) + 1u );
			ad.socialRank = static_cast<uint8_t>( i % 3u );
			ad.initialPathHash = hashId( "Lane_" + std::to_string( i % 16u ) );
			ch.spawnActor( ad );
		}
		for ( uint32_t t = 0u; t < 256u; ++t ) {
			ch.addTrigger( TriggerBuilder( "BatchRule_" + std::to_string( t ) )
							   .whenPeriodicInterval( 0.5f + 0.01f * float( t % 16u ) )
							   .thenSetBlackboardFloat( "Counter_" + std::to_string( t % 32u ), 1.0f, true )
							   .build() );
		}
		ch.prepareForExecution();
		return ch;
	};

	auto world1T = build1024World();
	auto worldNT = build1024World();

	// Memory footprint audit (< 350 B/actor!)
	const size_t bytesPerActor = world1T.memoryBytesPerActor();
	require( sizeof( ChoreographyActorState ) <= 192u, "ChoreographyActorState must be <= 192 B" );
	require( bytesPerActor < 350u, "Total choreography memory per actor MUST be < 350 B/actor!" );

	// Warm up AllCoreTeam thread pool prior to zero-alloc measurement
	const uint32_t maxCores = allCoreTeam().maxThreads();
	EncounterStepInput in{};
	world1T.stepBatchParallel( 1.0f / 60.0f, in, 1u );
	worldNT.stepBatchParallel( 1.0f / 60.0f, in, maxCores );

	// Run 60 steady-state ticks on 1T and NT, measuring allocations AND wall-clock time!
	constexpr int kTicks = 60;
	auto t0 = Clock::now();
	const uint64_t allocs1T = measureAllocs( [&]() {
		for ( int k = 0; k < kTicks; ++k )
			world1T.stepBatchParallel( 1.0f / 60.0f, in, 1u );
	} );
	auto t1 = Clock::now();

	auto t2 = Clock::now();
	const uint64_t allocsNT = measureAllocs( [&]() {
		for ( int k = 0; k < kTicks; ++k )
			worldNT.stepBatchParallel( 1.0f / 60.0f, in, maxCores );
	} );
	auto t3 = Clock::now();

	require( allocs1T == 0ull, "1T steady-state batch MUST have 0 heap allocations!" );
	require( allocsNT == 0ull, "18T steady-state batch MUST have 0 heap allocations!" );

	// Bit-exact 1T == NT parity across all 1,024 actors!
	const auto a1 = world1T.pathing().actors();
	const auto aN = worldNT.pathing().actors();
	require( a1.size() == 1024u && aN.size() == 1024u, "1024 actors expected" );
	for ( size_t i = 0u; i < a1.size(); ++i ) {
		if ( std::memcmp( &a1[i], &aN[i], sizeof( ChoreographyActorState ) ) != 0 ) {
			const auto* b1 = reinterpret_cast<const uint8_t*>( &a1[i] );
			const auto* bN = reinterpret_cast<const uint8_t*>( &aN[i] );
			for ( size_t off = 0u; off < sizeof( ChoreographyActorState ); ++off ) {
				if ( b1[off] != bN[off] ) {
					std::fprintf( stderr,
								  "1T vs 18T mismatch at actor[%zu] byte offset %zu: 0x%02x vs 0x%02x\n", i,
								  off, static_cast<unsigned>( b1[off] ), static_cast<unsigned>( bN[off] ) );
					break;
				}
			}
			require( false, "1T vs 18T ChoreographyActorState MUST be 100% bit-exact!" );
		}
	}

	const double us1T = std::chrono::duration<double, std::micro>( t1 - t0 ).count() / double( kTicks );
	const double usNT = std::chrono::duration<double, std::micro>( t3 - t2 ).count() / double( kTicks );
	std::printf( "[PASS] 8. 1,024-Actor %u-Core Determinism (1T == %uT Bit-Exact), 0 Allocs, %zu B/actor "
				 "(ActorState=%zu B) | 1T=%.1f us/tick, %uT=%.1f us/tick\n",
				 maxCores, maxCores, bytesPerActor, sizeof( ChoreographyActorState ), us1T, maxCores, usNT );
}

// ============================================================================
// 9. Safety & Edge-Case Regressions (Paired Signals, Sparse IDs, Atomic JSON,
//    Unbounded Volume Occupancy, Exact Tarjan SCC Auditor)
// ============================================================================
void testChoreographySafetyRegressions() {
	// 9A. Paired-beat completion signal unlocks SyncedBlockingBeat in NpcPathAndBlockingSystem
	{
		EncounterChoreographer c;
		for ( uint32_t id = 1u; id <= 3u; ++id ) {
			ChoreographyActorDesc ad{};
			ad.actorId = id;
			(void)c.spawnActor( ad );
		}
		(void)c.addBlockingMark( BlockingMark::makeStatic( "Post", V3{ 0.0f, 0.0f, 0.0f } ) );
		const uint64_t sig = hashId( "CarryDoneReg" );
		SyncedBlockingBeatDesc hold{};
		hold.name = "HoldReg";
		hold.releaseSignalHash = sig;
		hold.assignments.push_back( SyncedBeatAssignment{ 3u, hashId( "Post" ) } );
		const uint32_t beatIdx = c.addSyncedBeat( hold );

		PairedBeatDesc carry{};
		carry.name = "CarryReg";
		carry.kind = PairedBeatKind::CarryHeavyLockstep;
		carry.actorAId = 1u;
		carry.actorBId = 2u;
		carry.emitOnCompleteSignalHash = sig;
		(void)c.addPairedBeat( carry );
		c.prepareForExecution();
		require( auditEncounterChoreography( c ).passed(), "paired->synced audit must pass" );
		for ( int i = 0; i < 10; ++i )
			c.step( 0.1f, {} );
		require( c.pathing().syncedBeats()[beatIdx].completed != 0u,
				 "paired-beat completion signal must release waiting SyncedBlockingBeat" );
	}

	// 9B. Sparse high actor IDs & UINT32_MAX must not wrap OOB or explode RAM
	{
		EncounterChoreographer ch;
		ChoreographyActorDesc aMax{};
		aMax.actorId = UINT32_MAX;
		aMax.posCm = V3{ 10.0f, 0.0f, 0.0f };
		ChoreographyActorDesc aHigh{};
		aHigh.actorId = 50000000u;
		aHigh.posCm = V3{ 20.0f, 0.0f, 0.0f };
		(void)ch.spawnActor( aMax );
		(void)ch.spawnActor( aHigh );
		ch.prepareForExecution();
		ch.step( 0.05f, {} );
		require( ch.pathing().findActor( UINT32_MAX ) != nullptr &&
					 ch.pathing().findActor( 50000000u ) != nullptr,
				 "UINT32_MAX and sparse actor IDs must resolve cleanly via compact hash table" );
	}

	// 9C. Transactional JSON loader leaves state untouched on unknown keys or capacity overflow
	{
		ChoreographyBundleConfig cfg{};
		cfg.pathing.maxBlockingMarks = 1u;
		cfg.pathing.autoGrowCapacity = false;
		EncounterChoreographer enc( cfg );
		const uint32_t initPhase = enc.triggers().currentPhaseId();
		auto rBad = enc.loadEncounterFromJson(
			R"({"schema_version":1,"initial_phase":"Ambush","blocking_marks":[{"name":"M","pos_cm":[0,0,0],"facing_yaw_rad":0,"posture":"Standing","gesture":"None","arrival_tolerance_cm":1}],"typo":true})" );
		require( !rBad && enc.triggers().currentPhaseId() == initPhase && enc.pathing().marks().empty(),
				 "failed loadEncounterFromJson must roll back cleanly" );
		auto rCap = enc.loadEncounterFromJson(
			R"({"schema_version":1,"blocking_marks":[{"name":"A","pos_cm":[0,0,0],"facing_yaw_rad":0,"posture":"Standing","gesture":"None","arrival_tolerance_cm":1},{"name":"B","pos_cm":[1,0,0],"facing_yaw_rad":0,"posture":"Standing","gesture":"None","arrival_tolerance_cm":1}]})" );
		require( !rCap && enc.pathing().marks().empty(),
				 "capacity-exceeding loadEncounterFromJson must fail atomically" );
	}

	// 9D. Auditor never masks Errors under maxAuditIssues AND catches long (>= 25) cycles via Tarjan SCC
	{
		EncounterChoreographer ring25;
		for ( uint32_t i = 0u; i < 25u; ++i ) {
			(void)ring25.addTrigger( TriggerBuilder( "R_" + std::to_string( i ) )
										 .whenSignal( "S_" + std::to_string( i ) )
										 .thenFireSignal( "S_" + std::to_string( ( i + 1u ) % 25u ) )
										 .build() );
		}
		EncounterTemplatesAndAuditorConfig acfg{};
		acfg.maxAuditIssues = 1u;
		const auto rep = auditEncounterChoreography( ring25, acfg );
		require( !rep.passed() && rep.errorCount >= 1u &&
					 rep.hasKind( AuditIssueKind::InfiniteZeroCooldownFeedbackLoop ),
				 "Tarjan SCC auditor must detect 25-rule cycle even with maxAuditIssues=1" );
	}

	// 9E. UniversalTriggerSystem tracks > 64 entities per volume without EnterVolume spam or missed ExitVolume
	{
		TriggerWorld tw;
		FiredActionBuffer out( 128u );
		const SpatialVolume box =
			SpatialVolume::makeBox( V3{ 0.0f, 0.0f, 0.0f }, V3{ 500.0f, 500.0f, 500.0f } );
		(void)tw.addTrigger( TriggerBuilder( "Enter80" ).whenEnterVolume( box ).thenFireSignal( "E" ).build() );
		(void)tw.addTrigger( TriggerBuilder( "Exit80" ).whenExitVolume( box ).thenFireSignal( "X" ).build() );
		tw.prepareForExecution();

		std::vector<SpatialEntitySnapshot> ents( 80u );
		for ( uint32_t i = 0u; i < 80u; ++i )
			ents[i].entityId = 10u + i;
		TriggerEvalContext ctx{};
		ctx.entities = ents;
		tw.step( 0.016f, ctx, out, 1u );
		require( !out.empty(), "initial volume entry must fire" );
		out.clear();
		tw.step( 0.016f, ctx, out, 1u );
		require( out.empty(), "stationary >64 entities inside volume must not spam EnterVolume" );
		ents[79].posCm[0] = 5000.0f;
		out.clear();
		tw.step( 0.016f, ctx, out, 1u );
		require( !out.empty() && out[0].action.targetHash == hashId( "X" ),
				 "80th entity exiting volume must fire ExitVolume" );
	}

	// 9F. wrapAngleRad handles non-finite inputs cleanly without hanging
	require( std::isfinite( wrapAngleRad( std::numeric_limits<float>::infinity() ) ) &&
				 std::isfinite( wrapAngleRad( std::numeric_limits<float>::quiet_NaN() ) ),
			 "wrapAngleRad must return finite angle for Inf/NaN" );

	std::printf( "[PASS] 9. Choreography & Triggers safety regressions verified\n" );
}

} // namespace

int main() {
	testConfigsOverridesAndPresets();
	testFullTriggerGamutAndFrontierFeatures();
	testPathsBranchingDwellSignalAndEnvCost();
	testSyncedBeatsRelativeMarksAndCameraStaging();
	testFormationsDoorwayWalkAndTalkAndOverwatch();
	testLanternAmbushParityRoleReassignmentAndPairedBeats();
	testBlueprintFactoriesAndEncounterAuditor();
	test1024Actors18CoreDeterminismZeroAllocsAndMemory();
	testChoreographySafetyRegressions();
	std::printf( "ALL NPC CHOREOGRAPHY & UNIVERSAL TRIGGER ENGINE TESTS PASSED!\n" );
	return 0;
}
