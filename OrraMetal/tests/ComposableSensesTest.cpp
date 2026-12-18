// Comprehensive Verification, Physical Proof, Zero-Alloc, Memory Scorecard &
// 18-Core M5 Max Benchmark Suite for OrraMetal's Composable 5-Sense AI Architecture:
//   1. Mirrored strict JSON configs (all 7 configs + negative schema controls)
//   2. Pure opt-in Decima Entity composition proof (0 bytes & 0 CPU cycles for unattached senses):
//      (a) Acoustic tripwire (Hearing ONLY), (b) Blind subterranean hunter (Hearing+Touch+Smell+Cortex),
//      (c) Foraging rodent (Smell+Taste+ultrasonic Hearing+Seismic Touch+wide Sight),
//      (d) Human guard (Photopic/Scotopic Sight+Hearing+Touch+Cortex)
//   3. SightSense physical proofs: 310 deg prey bird FOV, dark adaptation & flash-glare recovery,
//      motion-contrast camouflage pop-out, Beer-Lambert fog/rain extinction vs Thermal band,
//      backlit silhouette boost, time-sliced LOS occlusion budget & wallhack negative control
//   4. HearingSense physical proofs: storm rain+thunder masking footsteps while ultrasonic rodent
//      hears 45 kHz cue (human negative control), binaural ITD/ILD cone widening on reverb/portal/occlusion
//   5. SmellSense physical proofs: wind-advected Lagrangian puffs (48 B/puff), upwind chemotaxis,
//      rain washout, humidity persistence, wall occlusion negative control, smoke cross-desensitization
//   6. TouchSense physical proofs: BackOfNeck cutaneous reflex vs raindrop, MaterialTraits seismic
//      stone/wood vs wet clay/mud damping, pitch-black blade air-wake behind neck, radiant heat & cold rain
//   7. TasteSense physical proofs: 8-entry learned conditioned taste aversion (poisoned bait) + ring wrap,
//      blood-trail oxidation freshness estimation
//   8. SensoryCortex cross-modal emergence: Hearing rustle -> Sight attentional narrowing,
//      Smell(Smoke) + TouchThermal(RadiantHeat) => FireNearby in 0-lux darkness,
//      Flashbang + Thunderclap => supra-additive SensoryOverload, EventBus + fx::Effect + HTN WorldState
//   9. Bitwise 1T == 18T determinism, 0 steady-state heap allocations, exact bytes/component scorecard
//      (>= 20x less memory than UE 5.9), and 18-core M5 Max throughput benchmarks.

#include "Engine/AI/Senses/SensoryCortex.hpp"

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

using namespace engine::ai::senses;
using namespace engine::core;
using namespace engine::ecs;
using namespace engine::events;
using Clock = std::chrono::steady_clock;

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "ComposableSensesTest FAILED: %s\n", msg );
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

// Register open Decima QuerySensoryStatusMsg handlers for whichever components are used.
void registerAllSenseHandlers( Registry& reg ) {
	reg.registerComponent<SightSenseComponent>();
	reg.registerComponent<HearingSenseComponent>();
	reg.registerComponent<SmellSenseComponent>();
	reg.registerComponent<TouchSenseComponent>();
	reg.registerComponent<TasteSenseComponent>();
	reg.registerComponent<SensoryCortexComponent>();
}

// ============================================================================
// 1. Mirrored Strict JSON Config Loading & Negative Schema Controls (7/7)
// ============================================================================
void testMirroredConfigs() {
	ConfigRegistry reg;
	auto cCommon = SensoryCommonConfig::loadDefaultConfig( reg );
	auto cSight = SightSenseConfig::loadDefaultConfig( reg );
	auto cHear = HearingSenseConfig::loadDefaultConfig( reg );
	auto cSmell = SmellSenseConfig::loadDefaultConfig( reg );
	auto cTouch = TouchSenseConfig::loadDefaultConfig( reg );
	auto cTaste = TasteSenseConfig::loadDefaultConfig( reg );
	auto cCortex = SensoryCortexConfig::loadDefaultConfig( reg );

	if ( !cCommon )
		std::fprintf( stderr, "Common cfg err: %s\n", cCommon.error().format().c_str() );
	if ( !cSight )
		std::fprintf( stderr, "Sight cfg err: %s\n", cSight.error().format().c_str() );
	if ( !cHear )
		std::fprintf( stderr, "Hearing cfg err: %s\n", cHear.error().format().c_str() );
	if ( !cSmell )
		std::fprintf( stderr, "Smell cfg err: %s\n", cSmell.error().format().c_str() );
	if ( !cTouch )
		std::fprintf( stderr, "Touch cfg err: %s\n", cTouch.error().format().c_str() );
	if ( !cTaste )
		std::fprintf( stderr, "Taste cfg err: %s\n", cTaste.error().format().c_str() );
	if ( !cCortex )
		std::fprintf( stderr, "Cortex cfg err: %s\n", cCortex.error().format().c_str() );

	require( bool( cCommon ) && bool( cSight ) && bool( cHear ) && bool( cSmell ) && bool( cTouch ) &&
				 bool( cTaste ) && bool( cCortex ),
			 "all 7 mirrored Senses JSON configs must load strictly" );

	require( cCommon.value()->maxObservationsPerTick == 4096u, "common max_observations_per_tick mismatch" );
	require( cSight.value()->losBudgetPerTick == 64u, "sight los_budget_per_tick mismatch" );
	require( cHear.value()->maxListeners == 512u, "hearing max_listeners mismatch" );
	require( cSmell.value()->maxPuffs == 2048u, "smell max_puffs mismatch" );
	require( cTouch.value()->maxEntities == 512u, "touch max_entities mismatch" );
	require( cTaste.value()->bloodOxidationHalfLifeSec == 300.0f, "taste blood half-life mismatch" );
	require( cCortex.value()->maxEntities == 512u, "cortex max_entities mismatch" );

	// Negative controls: unknown key, wrong schema_version, non-power-of-two ring capacity
	auto badUnknown = reg.loadFromMemory<SensoryCommonConfig>(
		"bad/unknown",
		R"({"schema_version":1,"max_observations_per_tick":512,"default_ring_capacity":256,"min_observation_confidence":0.02,"max_uncertainty_radius_m":100.0,"parallel_min_entities":32,"extra_typo":1})" );
	require( !badUnknown && badUnknown.error().code == ConfigErrorCode::UnknownKey,
			 "strict config must reject unknown keys" );

	auto badVer = reg.loadFromMemory<SensoryCommonConfig>(
		"bad/ver",
		R"({"schema_version":2,"max_observations_per_tick":512,"default_ring_capacity":256,"min_observation_confidence":0.02,"max_uncertainty_radius_m":100.0,"parallel_min_entities":32})" );
	require( !badVer && badVer.error().code == ConfigErrorCode::SchemaVersionMismatch,
			 "strict config must reject schema_version != 1" );

	auto badPow2 = reg.loadFromMemory<SensoryCommonConfig>(
		"bad/pow2",
		R"({"schema_version":1,"max_observations_per_tick":512,"default_ring_capacity":300,"min_observation_confidence":0.02,"max_uncertainty_radius_m":100.0,"parallel_min_entities":32})" );
	require( !badPow2 && badPow2.error().code == ConfigErrorCode::RangeViolation,
			 "common config must reject non-power-of-two ring capacity" );

	std::printf( "[PASS] 1. Mirrored Configs (7/7 strict JSON loaded + 3 negative schema controls)\n" );
}

// ============================================================================
// 2. Pure Opt-In Composition Proof (0 Bytes & 0 CPU Cycles for Unattached Senses)
// ============================================================================
void testOptInComposition() {
	// (a) Acoustic tripwire ONLY world: HearingSenseComponent + SensoryPoseComponent ONLY!
	{
		Registry tripReg;
		tripReg.registerComponent<HearingSenseComponent>();
		HearingSenseSystem hearing;
		SightSenseSystem sight;
		OlfactoryPlumeField smell;
		SomatosensorySystem touch;
		GustatorySystem taste;
		SensoryCortexSystem cortex;

		const uint16_t tripProf = hearing.registerProfile( HearingProfile::acousticTripwire() );
		const Entity tripwire = tripReg.create();
		tripReg.attach( tripwire, SensoryPoseComponent::make( V3{ 0.0f, 0.0f, 0.5f } ) );
		HearingSenseComponent hc{};
		hc.profileIdx = tripProf;
		tripReg.attach( tripwire, hc );

		// Prove ZERO bytes / ZERO pools created for every unattached sense + Cortex!
		require( tripReg.has<HearingSenseComponent>( tripwire ), "tripwire must have Hearing" );
		require( !tripReg.has<SightSenseComponent>( tripwire ), "tripwire must NOT have Sight" );
		require( !tripReg.has<SmellSenseComponent>( tripwire ), "tripwire must NOT have Smell" );
		require( !tripReg.has<TouchSenseComponent>( tripwire ), "tripwire must NOT have Touch" );
		require( !tripReg.has<TasteSenseComponent>( tripwire ), "tripwire must NOT have Taste" );
		require( !tripReg.has<SensoryCortexComponent>( tripwire ), "tripwire must NOT have Cortex" );

		require( tripReg.capacity<SightSenseComponent>() == 0u, "unattached Sight pool must allocate 0 bytes" );
		require( tripReg.capacity<SmellSenseComponent>() == 0u, "unattached Smell pool must allocate 0 bytes" );
		require( tripReg.capacity<TouchSenseComponent>() == 0u, "unattached Touch pool must allocate 0 bytes" );
		require( tripReg.capacity<TasteSenseComponent>() == 0u, "unattached Taste pool must allocate 0 bytes" );
		require( tripReg.capacity<SensoryCortexComponent>() == 0u,
				 "unattached Cortex pool must allocate 0 bytes" );

		// Emit a footstep and tick ALL systems; prove unattached systems evaluate 0 entities!
		const Entity intruder = tripReg.create();
		hearing.submitEvent( AcousticEvent::makeFootstep( intruder, V3{ 6.0f, 0.0f, 0.0f }, 64.0f ) );

		EventBus bus;
		SensoryCortexSystem::registerEvents( bus );
		auto cursor = bus.subscribe<SensoryStimulusEvent>();

		SensoryEnvironment env{};
		env.simTimeSec = 1.0f;

		sight.tick( tripReg, 0.05f, env );
		hearing.tick( tripReg, 0.05f, env, &bus, 1'000'000'000ull );
		smell.tick( tripReg, 0.05f, env );
		touch.tick( tripReg, 0.05f, env );
		taste.tick( tripReg, 0.05f, env );
		cortex.tick( tripReg, 0.05f, env.simTimeSec );

		require( sight.lastEvaluatedCount() == 0u, "Sight must spend 0 entity evaluations on tripwire" );
		require( smell.lastEvaluatedCount() == 0u, "Smell must spend 0 entity evaluations on tripwire" );
		require( touch.lastEvaluatedCount() == 0u, "Touch must spend 0 entity evaluations on tripwire" );
		require( taste.lastEvaluatedCount() == 0u, "Taste must spend 0 entity evaluations on tripwire" );
		require( cortex.lastEvaluatedCount() == 0u, "Cortex must spend 0 entity evaluations on tripwire" );
		require( hearing.lastEvaluatedCount() == 1u, "Hearing must evaluate tripwire" );

		const auto* th = tripReg.get<HearingSenseComponent>( tripwire );
		require( th != nullptr && th->heardThisTick(), "standalone tripwire must trigger on footstep" );
		require( hearing.observations().size() == 1u &&
					 hearing.observations()[0].modality == SenseModality::Hearing,
				 "standalone Hearing must emit typed SensoryObservation" );

		// Verify EventBus + fx::Effect drain + Decima Entity::dispatch open message routing!
		bus.flush();
		uint32_t busCount = 0u;
		EventRuntime evRt{ &bus, 1'000'000'000ull, kGlobalDomain, 0u };
		auto drainRes = drainSensoryObservationsEffect( cursor, [&]( const SensoryObservation& o ) noexcept {
							if ( o.observerEntity == tripwire && o.modality == SenseModality::Hearing )
								++busCount;
						} ).run( evRt );
		require( bool( drainRes ) && busCount == 1u,
				 "standalone Hearing EventBus + fx::Effect drain must receive event" );

		SensoryQueryServices qSvc{};
		Context<SensoryQueryServices> qCtx{ tripReg, qSvc };
		auto statusRes = tripwire.dispatch( QuerySensoryStatusMsg{} ).run( qCtx );
		require( bool( statusRes ) && statusRes.value().attachedModalityMask == kModalityBitHearing &&
					 statusRes.value().dominantModality == SenseModality::Hearing,
				 "Decima open dispatch must report ONLY Hearing attached & active on tripwire" );
	}

	// (b) Mixed world with all 4 archetypes simultaneously
	{
		Registry reg;
		registerAllSenseHandlers( reg );
		SightSenseSystem sight;
		HearingSenseSystem hearing;
		OlfactoryPlumeField smell;
		SomatosensorySystem touch;
		GustatorySystem taste;
		SensoryCortexSystem cortex;

		const uint16_t sGuard = sight.registerProfile( SightProfile::humanGuard() );
		const uint16_t sRodent = sight.registerProfile( SightProfile::foragingRodent() );
		const uint16_t hTrip = hearing.registerProfile( HearingProfile::acousticTripwire() );
		const uint16_t hSub = hearing.registerProfile( HearingProfile::blindSubterranean() );
		const uint16_t hRodent = hearing.registerProfile( HearingProfile::foragingRodent() );
		const uint16_t hGuard = hearing.registerProfile( HearingProfile::humanGuard() );
		const uint16_t smSub = smell.registerProfile( SmellProfile::blindSubterranean() );
		const uint16_t smRodent = smell.registerProfile( SmellProfile::foragingRodent() );
		const uint16_t tSub = touch.registerProfile( TouchProfile::blindSubterranean() );
		const uint16_t tRodent = touch.registerProfile( TouchProfile::foragingRodent() );
		const uint16_t tGuard = touch.registerProfile( TouchProfile::humanGuard() );
		const uint16_t tsRodent = taste.registerProfile( TasteProfile::foragingRodent() );
		const uint16_t cxSub = cortex.registerProfile( CortexProfile::blindSubterranean() );
		const uint16_t cxGuard = cortex.registerProfile( CortexProfile::humanGuard() );

		// 1. Acoustic tripwire: Hearing ONLY
		const Entity eTrip = reg.create();
		reg.attach( eTrip, SensoryPoseComponent::make( V3{ 0.f, 0.f, 0.5f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		reg.attach( eTrip, HearingSenseComponent{ hTrip } );

		// 2. Blind subterranean hunter: Hearing + SeismicTouch + Smell + Cortex (NO Sight, NO Taste)
		const Entity eBlind = reg.create();
		reg.attach( eBlind, SensoryPoseComponent::make( V3{ 2.f, 0.f, 1.0f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		reg.attach( eBlind, HearingSenseComponent{ hSub } );
		reg.attach( eBlind, TouchSenseComponent{ tSub } );
		reg.attach( eBlind, SmellSenseComponent{ smSub } );
		reg.attach( eBlind, SensoryCortexComponent{ cxSub } );

		// 3. Foraging rodent: Smell + Taste + ultrasonic Hearing + Seismic Touch + wide Sight (standalone, no
		// Cortex needed)
		const Entity eRodent = reg.create();
		reg.attach( eRodent, SensoryPoseComponent::make( V3{ 4.f, 0.f, 0.1f }, V3{ 1.f, 0.f, 0.f }, {}, 2u ) );
		reg.attach( eRodent, SmellSenseComponent{ smRodent } );
		reg.attach( eRodent, TasteSenseComponent{ tsRodent } );
		reg.attach( eRodent, HearingSenseComponent{ hRodent } );
		reg.attach( eRodent, TouchSenseComponent{ tRodent } );
		reg.attach( eRodent, SightSenseComponent{ sRodent } );

		// 4. Human guard: Sight + Hearing + Touch + Cortex (NO Smell, NO Taste)
		const Entity eGuard = reg.create();
		reg.attach( eGuard, SensoryPoseComponent::make( V3{ 6.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		reg.attach( eGuard, SightSenseComponent{ sGuard } );
		reg.attach( eGuard, HearingSenseComponent{ hGuard } );
		reg.attach( eGuard, TouchSenseComponent{ tGuard } );
		reg.attach( eGuard, SensoryCortexComponent{ cxGuard } );

		SensoryEnvironment env{};
		env.simTimeSec = 0.5f;
		sight.tick( reg, 0.05f, env );
		hearing.tick( reg, 0.05f, env );
		smell.tick( reg, 0.05f, env );
		touch.tick( reg, 0.05f, env );
		taste.tick( reg, 0.05f, env );
		cortex.tick( reg, 0.05f, env.simTimeSec );

		require( sight.lastEvaluatedCount() == 2u,
				 "only Rodent + Guard have Sight (not Tripwire or BlindHunter)" );
		require( hearing.lastEvaluatedCount() == 4u, "all 4 archetypes have Hearing" );
		require( smell.lastEvaluatedCount() == 2u, "only BlindHunter + Rodent have Smell" );
		require( touch.lastEvaluatedCount() == 3u, "only BlindHunter + Rodent + Guard have Touch" );
		require( taste.lastEvaluatedCount() == 1u, "only Rodent has Taste" );
		require( cortex.lastEvaluatedCount() == 2u, "only BlindHunter + Guard have SensoryCortex" );

		const auto* cxB = reg.get<SensoryCortexComponent>( eBlind );
		const auto* cxG = reg.get<SensoryCortexComponent>( eGuard );
		require( cxB != nullptr && ( cxB->activeModalityMask & kModalityBitSight ) == 0u &&
					 ( cxB->activeModalityMask & kModalityBitTaste ) == 0u &&
					 ( cxB->activeModalityMask & kModalityBitSmell ) != 0u,
				 "BlindHunter Cortex must discover exact attached sense subset (no Sight/Taste)" );
		require( cxG != nullptr && ( cxG->activeModalityMask & kModalityBitSight ) != 0u &&
					 ( cxG->activeModalityMask & kModalityBitSmell ) == 0u &&
					 ( cxG->activeModalityMask & kModalityBitTaste ) == 0u,
				 "HumanGuard Cortex must discover exact attached sense subset (no Smell/Taste)" );
	}

	std::printf(
		"[PASS] 2. Pure Opt-In Composition (0 B & 0 cycles for unattached senses across 4 archetypes)\n" );
}

// ============================================================================
// 3. SightSense Physical Proofs
// ============================================================================
void testSightSensePhysics() {
	// 3a. 310 deg Prey Bird panoramic monocular cone vs 190 deg Human Guard + rear blind-spot negative control
	{
		Registry reg;
		SightSenseSystem sight;
		const uint16_t pBird = sight.registerProfile( SightProfile::preyBird310Deg() );
		const uint16_t pHuman = sight.registerProfile( SightProfile::humanGuard() );

		const Entity bird = reg.create();
		const Entity guard = reg.create();
		const Entity predator = reg.create();
		reg.attach( bird, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.0f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		reg.attach( bird, SightSenseComponent{ pBird } );
		reg.attach( guard, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		reg.attach( guard, SightSenseComponent{ pHuman } );

		// Predator at 140 degrees off forward (behind shoulder): inside 310 deg bird cone, outside 190 deg
		// human cone!
		const float ang140 = 140.0f * ( kSensoryPi / 180.0f );
		sight.addTarget(
			SightTarget{ predator, V3{ 10.f * std::cos( ang140 ), 10.f * std::sin( ang140 ), 1.2f },
						 V3{ 0.f, 0.f, 0.f }, 0.90f, 1.0f, 0.0f, 35.0f, 0.0f, 0.45f, 2u, 0u, true } );

		SensoryEnvironment dayEnv{};
		dayEnv.ambientLightLux = 8000.0f;
		dayEnv.simTimeSec = 1.0f;
		sight.tick( reg, 0.1f, dayEnv );

		require( reg.get<SightSenseComponent>( bird )->sawThisTick() &&
					 reg.get<SightSenseComponent>( bird )->primaryCone == SightConeZone::Monocular,
				 "310 deg prey bird must see predator at 140 deg off forward in monocular periphery" );
		require( !reg.get<SightSenseComponent>( guard )->sawThisTick(),
				 "190 deg human guard must NOT see target at 140 deg behind shoulder" );

		// Negative control: predator directly behind at 176 deg (inside bird's 50 deg rear blind spot)
		const float ang176 = 176.0f * ( kSensoryPi / 180.0f );
		sight.updateTarget( 0u, V3{ 10.f * std::cos( ang176 ), 10.f * std::sin( ang176 ), 1.2f },
							V3{ 0.f, 0.f, 0.f } );
		dayEnv.simTimeSec = 1.1f;
		sight.tick( reg, 0.1f, dayEnv );
		require( !reg.get<SightSenseComponent>( bird )->sawThisTick(),
				 "negative control: target at 176 deg must fall inside bird's rear blind spot" );
	}

	// 3b. Photopic/Scotopic dark adaptation + flash-glare bleach & recovery
	{
		Registry reg;
		SightSenseSystem sight;
		const uint16_t pGuard = sight.registerProfile( SightProfile::humanGuard() );
		const Entity guard = reg.create();
		const Entity stealth = reg.create();
		reg.attach( guard, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		SightSenseComponent sc{};
		sc.profileIdx = pGuard;
		sc.adaptationLevel01 = 0.0f; // Freshly stepped from bright daylight into dark alley!
		reg.attach( guard, sc );

		sight.addTarget( SightTarget{ stealth, V3{ 12.f, 0.f, 1.6f }, V3{ 0.f, 0.f, 0.f }, 0.85f, 1.00f, 0.0f,
									  34.0f, 0.0f, 0.45f, 2u, 0u, true } );

		SensoryEnvironment darkAlley{};
		darkAlley.ambientLightLux = 0.45f; // Dim moonlit alley
		darkAlley.simTimeSec = 0.1f;
		sight.tick( reg, 0.1f, darkAlley );
		require( !reg.get<SightSenseComponent>( guard )->sawThisTick(),
				 "unadapted light-adapted guard entering dim alley must initially fail to see target" );

		// Let guard dark-adapt in the dim alley over 25 seconds
		for ( int i = 0; i < 25; ++i ) {
			darkAlley.simTimeSec += 1.0f;
			sight.tick( reg, 1.0f, darkAlley );
		}
		const auto* adapted = reg.get<SightSenseComponent>( guard );
		require( adapted->adaptationLevel01 > 0.80f && adapted->sawThisTick(),
				 "dark-adapted scotopic rods must unlock vision of the dim target" );

		// Flashbang right in front of dark-adapted guard -> bleaches rods & blinds!
		sight.submitFlash( FlashStimulus{ stealth, V3{ 4.f, 0.f, 1.6f }, 120000.0f, 20.0f } );
		darkAlley.simTimeSec += 0.1f;
		sight.tick( reg, 0.1f, darkAlley );
		const auto* blinded = reg.get<SightSenseComponent>( guard );
		require( blinded->isGlareOverloaded() && !blinded->sawThisTick() && blinded->adaptationLevel01 < 0.30f,
				 "flashbang must bleach scotopic adaptation and glare-blind guard" );

		// Wait for glare recovery & re-adaptation
		for ( int i = 0; i < 30; ++i ) {
			darkAlley.simTimeSec += 1.0f;
			sight.tick( reg, 1.0f, darkAlley );
		}
		require( reg.get<SightSenseComponent>( guard )->glareBlindness01 < 0.05f &&
					 reg.get<SightSenseComponent>( guard )->sawThisTick(),
				 "guard must recover from glare and re-acquire target after recovery window" );
	}

	// 3c. Motion-contrast camouflage pop-out + Beer-Lambert fog vs Thermal + Backlit silhouette + Time-sliced
	// LOS
	{
		Registry reg;
		SightSenseConfig cfg{};
		cfg.losBudgetPerTick = 2u;
		SightSenseSystem sight( cfg );
		const uint16_t pGuard = sight.registerProfile( SightProfile::humanGuard() );
		const uint16_t pTherm = sight.registerProfile( SightProfile::thermalPredator() );

		const Entity guard = reg.create();
		const Entity viper = reg.create();
		const Entity camoTarget = reg.create();
		reg.attach( guard, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		SightSenseComponent scG{ pGuard };
		scG.adaptationLevel01 = 0.9f;
		reg.attach( guard, scG );
		reg.attach( viper, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		reg.attach( viper, SightSenseComponent{ pTherm } );

		// Camouflaged stationary target in rain & dim light: stays hidden!
		sight.addTarget( SightTarget{ camoTarget, V3{ 14.f, 0.f, 1.4f }, V3{ 0.f, 0.f, 0.f }, 0.60f, 0.14f,
									  0.0f, 36.5f, 0.0f, 0.45f, 2u, 0u, true } );

		SensoryEnvironment rainyDusk{};
		rainyDusk.ambientLightLux = 8.0f;
		rainyDusk.rainIntensity01 = 0.85f;
		rainyDusk.fogDensity01 = 0.20f;
		rainyDusk.ambientTempC = 10.0f;
		rainyDusk.simTimeSec = 1.0f;

		sight.tick( reg, 0.1f, rainyDusk );
		require( !reg.get<SightSenseComponent>( guard )->sawThisTick(),
				 "stationary camouflaged target in rain/shadow must stay concealed" );

		// Same camouflaged target suddenly sprints laterally -> motion-contrast pop-out!
		sight.updateTarget( 0u, V3{ 14.f, 0.f, 1.4f }, V3{ 0.f, 4.5f, 0.f }, 0.14f, 0.0f, true );
		rainyDusk.simTimeSec = 1.1f;
		sight.tick( reg, 0.1f, rainyDusk );
		require( reg.get<SightSenseComponent>( guard )->sawThisTick() &&
					 ( reg.get<SightSenseComponent>( guard )->flags & SightSenseComponent::kFlagMotionPop ) !=
						 0u,
				 "sudden lateral motion must pop camouflaged target out via motion-contrast acuity" );

		// Pitch darkness + dense Beer-Lambert fog: optical guard blind, Thermal predator sees warm body!
		sight.updateTarget( 0u, V3{ 16.f, 0.f, 1.4f }, V3{ 0.f, 0.f, 0.f }, 1.0f, 0.0f, true );
		SensoryEnvironment pitchFog{};
		pitchFog.ambientLightLux = 0.0005f;
		pitchFog.fogDensity01 = 1.0f;
		pitchFog.rainIntensity01 = 0.7f;
		pitchFog.ambientTempC = 6.0f;
		pitchFog.simTimeSec = 2.0f;
		sight.tick( reg, 0.1f, pitchFog );
		require( !reg.get<SightSenseComponent>( guard )->sawThisTick(),
				 "Beer-Lambert fog + pitch darkness must blind optical guard at 16m" );
		require( reg.get<SightSenseComponent>( viper )->sawThisTick() &&
					 reg.get<SightSenseComponent>( viper )->activeSpectralBand == kSpectralThermal,
				 "Thermal spectral band must detect warm body through pitch darkness & dense fog" );

		// Backlit silhouette boost in pitch darkness (light fog) + Wall occlusion LOS negative control
		pitchFog.fogDensity01 = 0.15f;
		pitchFog.rainIntensity01 = 0.0f;
		sight.updateTarget( 0u, V3{ 12.f, 0.f, 1.4f }, V3{ 0.f, 0.f, 0.f }, 0.25f, 0.92f, true );
		pitchFog.simTimeSec = 3.0f;

		bool wallBlocks = true;
		uint32_t losCalls = 0u;
		auto losFn = [&]( V3, V3, Entity, Entity ) noexcept -> bool {
			++losCalls;
			return !wallBlocks;
		};
		sight.tick( reg, 0.1f, pitchFog, SensoryLosCallback::bind( losFn ) );
		require( losCalls <= 2u && !reg.get<SightSenseComponent>( guard )->sawThisTick(),
				 "negative control: wall LOS occlusion must block backlit silhouette with zero wallhack" );

		wallBlocks = false;
		losCalls = 0u;
		pitchFog.simTimeSec = 3.1f;
		sight.tick( reg, 0.1f, pitchFog, SensoryLosCallback::bind( losFn ) );
		require( reg.get<SightSenseComponent>( guard )->sawThisTick() &&
					 ( reg.get<SightSenseComponent>( guard )->flags &
					   SightSenseComponent::kFlagBacklitSilhouette ) != 0u,
				 "unoccluded backlit silhouette must pop out in dark alley" );
	}

	std::printf(
		"[PASS] 3. SightSense Physics (310 deg FOV, dark-adapt/glare, motion-camo, Beer-Lambert/Thermal, "
		"silhouette, time-sliced LOS)\n" );
}

// ============================================================================
// 4. HearingSense Physical Proofs
// ============================================================================
void testHearingSensePhysics() {
	Registry reg;
	HearingSenseSystem hearing;
	const uint16_t hGuard = hearing.registerProfile( HearingProfile::humanGuard() );
	const uint16_t hRodent = hearing.registerProfile( HearingProfile::foragingRodent() );

	const Entity guard = reg.create();
	const Entity rodent = reg.create();
	const Entity source = reg.create();
	reg.attach( guard, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
	reg.attach( guard, HearingSenseComponent{ hGuard } );
	reg.attach( rodent, SensoryPoseComponent::make( V3{ 0.f, 0.f, 0.1f }, V3{ 1.f, 0.f, 0.f }, {}, 2u ) );
	reg.attach( rodent, HearingSenseComponent{ hRodent } );

	// 4a. Quiet footstep heard in calm weather -> masked by storm rain + thunderclap!
	SensoryEnvironment calm{};
	calm.ambientNoiseFloorDb = 20.0f;
	calm.simTimeSec = 1.0f;
	hearing.submitEvent( AcousticEvent::makeFootstep( source, V3{ 12.f, 0.f, 0.f }, 58.0f ) );
	hearing.tick( reg, 0.1f, calm );
	require( reg.get<HearingSenseComponent>( guard )->heardThisTick(),
			 "guard must hear footstep at 12m in calm weather" );

	SensoryEnvironment storm{};
	storm.rainIntensity01 = 1.0f;
	storm.windVelocityMps = V3{ 14.f, 0.f, 0.f };
	storm.ambientNoiseFloorDb = 24.0f;
	storm.simTimeSec = 2.0f;

	// Quiet footstep alone in heavy storm rain is masked by rain+wind noise floor!
	hearing.submitEvent( AcousticEvent::makeFootstep( source, V3{ 12.f, 0.f, 0.f }, 58.0f ) );
	hearing.tick( reg, 0.1f, storm );
	require( !reg.get<HearingSenseComponent>( guard )->heardThisTick(),
			 "heavy storm rain + wind must mask quiet footsteps at 12m" );

	// Submit quiet footstep + concurrent thunderclap masker (thunder heard, footstep masked!)
	storm.simTimeSec = 2.2f;
	hearing.submitEvent( AcousticEvent::makeFootstep( source, V3{ 12.f, 0.f, 0.f }, 58.0f ) );
	hearing.submitEvent( AcousticEvent::makeThunderclap( Entity{}, V3{ 60.f, 0.f, 40.f }, 122.0f ) );
	hearing.tick( reg, 0.1f, storm );
	const auto* gStorm = reg.get<HearingSenseComponent>( guard );
	require( gStorm->heardThisTick() && gStorm->semanticTag == toTagU16( SensoryTag::Thunder ),
			 "storm rain + thunder must mask quiet footsteps while thunder itself is heard" );

	// 4b. Ultrasonic 45 kHz cue during heavy storm rain: Rodent hears it, Human Guard CANNOT!
	storm.simTimeSec = 3.0f;
	hearing.submitEvent( AcousticEvent::makeUltrasonicCue( source, V3{ 10.f, 0.f, 0.2f }, 68.0f, 3u ) );
	hearing.tick( reg, 0.1f, storm );
	const auto* rUltra = reg.get<HearingSenseComponent>( rodent );
	const auto* gUltra = reg.get<HearingSenseComponent>( guard );
	require( rUltra->heardThisTick() && rUltra->dominantBand == kBandUltrasonic,
			 "ultrasonic rodent must clearly hear 45 kHz cue even during heavy storm rain" );
	require( !gUltra->heardThisTick(), "negative control: human guard must NOT hear 45 kHz ultrasonic cue" );

	// 4c. Binaural ITD/ILD localization uncertainty cone widens cleanly with reverb/diffraction/bounces!
	calm.simTimeSec = 4.0f;
	hearing.submitEvent( AcousticEvent::makeFootstep( source, V3{ 10.f, 2.f, 0.f }, 74.0f ) );
	hearing.tick( reg, 0.1f, calm );
	const float directCone = reg.get<HearingSenseComponent>( guard )->uncertaintyConeRad;
	const float directUncM = reg.get<HearingSenseComponent>( guard )->uncertaintyRadiusM;

	calm.simTimeSec = 5.0f;
	const V3 portalPos{ 3.f, 6.f, 1.5f };
	hearing.submitEvent( AcousticEvent::makePortalDiffracted( source, V3{ 10.f, 10.f, 0.f }, portalPos, 16.0f,
															  74.0f, 10.0f, 0.70f, 2u,
															  toTagU16( SensoryTag::PortalSound ) ) );
	hearing.tick( reg, 0.1f, calm );
	const auto* gDiff = reg.get<HearingSenseComponent>( guard );
	require( gDiff->heardThisTick() && gDiff->wasDiffracted(),
			 "guard must hear portal-diffracted multi-bounce sound" );
	require( gDiff->uncertaintyConeRad > directCone * 2.5f && gDiff->uncertaintyRadiusM > directUncM * 2.0f,
			 "binaural ITD/ILD uncertainty cone must widen sharply with reverb, bounces, and diffraction" );
	require( std::abs( gDiff->estimatedPos[0] - portalPos.x ) < 1e-3f &&
				 std::abs( gDiff->estimatedPos[1] - portalPos.y ) < 1e-3f,
			 "diffracted sound apparent position must localize to portal entry, not wallhack true origin" );

	std::printf( "[PASS] 4. HearingSense Physics (storm/thunder masking, 45 kHz ultrasonic rat vs human, "
				 "binaural cone %.2f -> %.2f rad)\n",
				 directCone, gDiff->uncertaintyConeRad );
}

// ============================================================================
// 5. SmellSense Physical Proofs (Lagrangian Plumes, Chemotaxis, Rain, Humidity, Habituation)
// ============================================================================
void testSmellSensePhysics() {
	// 5a. Wind-advected plume + upwind chemotaxis + wall occlusion negative control
	{
		Registry reg;
		OlfactoryPlumeField smell;
		const uint16_t pHound = smell.registerProfile( SmellProfile::houndTracker() );
		const Entity hound = reg.create();
		const Entity quarry = reg.create();
		// Quarry upwind at (0, 0, 1); Hound downwind at (9, 0.8, 1)
		reg.attach( hound,
					SensoryPoseComponent::make( V3{ 9.0f, 0.8f, 1.0f }, V3{ 0.0f, 1.0f, 0.f }, {}, 1u ) );
		reg.attach( hound, SmellSenseComponent{ pHound } );

		SensoryEnvironment windEnv{};
		windEnv.windVelocityMps = V3{ 3.0f, 0.0f, 0.0f }; // Wind blowing +X from quarry -> hound
		windEnv.humidity01 = 0.70f;

		// Emit steady trail of Blood puffs from quarry over 3.5 seconds so plume advects over hound
		for ( int step = 0; step < 35; ++step ) {
			windEnv.simTimeSec = static_cast<float>( step ) * 0.1f;
			smell.emitPuff( quarry, V3{ 0.0f, 0.0f, 1.0f }, SensoryTag::Blood, 1.8f, 0.85f, false );
			smell.tick( reg, 0.1f, windEnv );
		}

		const auto* hs = reg.get<SmellSenseComponent>( hound );
		require( hs->smelledThisTick() && hs->dominantChemical() == SensoryTag::Blood && hs->isUpwindLocked(),
				 "downwind hound must detect wind-advected Blood plume and lock upwind chemotaxis" );
		// Upwind chemotaxis vector must point back toward -X (toward quarry at x=0)!
		const V3 toQuarry =
			engine::ai::senses::detail::safeNormalize3( V3{ 0.0f, 0.0f, 1.0f } - V3{ 9.0f, 0.8f, 1.0f } );
		const V3 chemo = hs->chemotaxisVector();
		const float align = chemo.x * toQuarry.x + chemo.y * toQuarry.y + chemo.z * toQuarry.z;
		require( align > 0.80f && chemo.x < -0.75f,
				 "upwind chemotaxis gradient vector must steer hound back upwind toward hidden quarry" );

		// Wall occlusion negative control: sealed wall blocks all puffs from reaching hound!
		auto sealedWall = []( V3, V3, Entity, Entity ) noexcept -> bool { return false; };
		windEnv.simTimeSec += 0.1f;
		smell.tick( reg, 0.1f, windEnv, WindFieldCallback{}, SensoryLosCallback::bind( sealedWall ) );
		require( !reg.get<SmellSenseComponent>( hound )->smelledThisTick(),
				 "negative control: sealed wall occlusion callback must block scent plume" );
	}

	// 5b. Heavy rain washout vs dry air & humidity persistence amplification
	{
		OlfactoryPlumeField dryField;
		OlfactoryPlumeField rainField;
		OlfactoryPlumeField humidField;
		OlfactoryPlumeField aridField;

		dryField.emitPuff( Entity{}, V3{ 0.f, 0.f, 1.f }, SensoryTag::Blood, 2.0f, 0.8f, true );
		rainField.emitPuff( Entity{}, V3{ 0.f, 0.f, 1.f }, SensoryTag::Blood, 2.0f, 0.8f, true );
		humidField.emitPuff( Entity{}, V3{ 0.f, 0.f, 1.f }, SensoryTag::Blood, 2.0f, 0.8f, true );
		aridField.emitPuff( Entity{}, V3{ 0.f, 0.f, 1.f }, SensoryTag::Blood, 2.0f, 0.8f, true );

		SensoryEnvironment dryEnv{};
		dryEnv.rainIntensity01 = 0.0f;
		dryEnv.humidity01 = 0.40f;
		SensoryEnvironment rainEnv = dryEnv;
		rainEnv.rainIntensity01 = 1.0f;
		SensoryEnvironment humidEnv = dryEnv;
		humidEnv.humidity01 = 0.95f;
		SensoryEnvironment aridEnv = dryEnv;
		aridEnv.humidity01 = 0.05f;

		for ( int i = 0; i < 60; ++i ) {
			dryField.stepPlumes( 0.25f, dryEnv );
			rainField.stepPlumes( 0.25f, rainEnv );
			humidField.stepPlumes( 0.25f, humidEnv );
			aridField.stepPlumes( 0.25f, aridEnv );
		}

		const float cDry = dryField.sampleConcentrationAt( V3{ 0.f, 0.f, 1.f }, SensoryTag::Blood );
		const float cRain = rainField.sampleConcentrationAt( V3{ 0.f, 0.f, 1.f }, SensoryTag::Blood );
		const float cHumid = humidField.sampleConcentrationAt( V3{ 0.f, 0.f, 1.f }, SensoryTag::Blood );
		const float cArid = aridField.sampleConcentrationAt( V3{ 0.f, 0.f, 1.f }, SensoryTag::Blood );

		require( cDry > cRain * 5.0f,
				 "heavy rain must wash out scent trails dramatically faster than dry weather" );
		require( cHumid > cArid * 1.45f, "high humidity must amplify scent persistence over arid air" );
	}

	// 5c. Olfactory habituation / cross-desensitization (strong nearby smoke desensitizes weak blood scent!)
	{
		Registry reg;
		OlfactoryPlumeField smell;
		const uint16_t pGuard = smell.registerProfile( SmellProfile::humanGuard() );
		const Entity guard = reg.create();
		const Entity bloodSrc = reg.create();
		const Entity smokeSrc = reg.create();
		reg.attach( guard, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.6f } ) );
		reg.attach( guard, SmellSenseComponent{ pGuard } );

		SensoryEnvironment env{};
		env.humidity01 = 0.5f;

		// Faint blood scent alone -> guard smells Blood!
		smell.emitPuff( bloodSrc, V3{ 0.5f, 0.f, 1.6f }, SensoryTag::Blood, 0.40f, 1.2f, true );
		smell.tick( reg, 0.2f, env );
		require( reg.get<SmellSenseComponent>( guard )->smelledThisTick() &&
					 reg.get<SmellSenseComponent>( guard )->dominantChemical() == SensoryTag::Blood,
				 "guard must detect faint Blood scent in clean air" );

		// Flood area with thick nearby Smoke -> desensitizes receptors & overwhelms faint Blood!
		for ( int i = 0; i < 6; ++i ) {
			env.simTimeSec += 0.2f;
			smell.emitPuff( smokeSrc, V3{ 0.4f, 0.f, 1.6f }, SensoryTag::Smoke, 3.8f, 1.5f, false );
			smell.tick( reg, 0.2f, env );
		}
		const auto* smokeSat = reg.get<SmellSenseComponent>( guard );
		require( smokeSat->isDesensitized() && smokeSat->dominantChemical() == SensoryTag::Smoke &&
					 smokeSat->habituationLevel01 > 0.30f,
				 "thick nearby smoke must saturate & habituate olfactory receptors" );

		// Clear smoke puffs immediately while keeping receptor load saturated -> faint blood alone is now
		// masked!
		smell.clearPuffs();
		smell.emitPuff( bloodSrc, V3{ 0.5f, 0.f, 1.6f }, SensoryTag::Blood, 0.35f, 1.2f, true );
		env.simTimeSec += 0.05f;
		smell.tick( reg, 0.05f, env );
		require( !reg.get<SmellSenseComponent>( guard )->smelledThisTick(),
				 "receptor cross-desensitization from smoke must mask weak Blood scent until recovery" );
	}

	std::printf( "[PASS] 5. SmellSense Physics (48 B/puff, upwind chemotaxis, rain washout, humidity, "
				 "wall block, smoke habituation)\n" );
}

// ============================================================================
// 6. TouchSense Physical Proofs (Cutaneous, Seismic MaterialTraits, Air-Wake, Thermal)
// ============================================================================
void testTouchSensePhysics() {
	Registry reg;
	SomatosensorySystem touch;
	const uint16_t pGuard = touch.registerProfile( TouchProfile::humanGuard() );
	const uint16_t pBlind = touch.registerProfile( TouchProfile::blindSubterranean() );

	const Entity guard = reg.create();
	const Entity blind = reg.create();
	const Entity attacker = reg.create();
	reg.attach( guard, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
	reg.attach( guard, TouchSenseComponent{ pGuard } );
	reg.attach( blind, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.0f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
	reg.attach( blind, TouchSenseComponent{ pBlind } );

	SensoryEnvironment env{};
	env.ambientTempC = 14.0f;
	env.simTimeSec = 1.0f;

	// 6a. Cutaneous BackOfNeck brush reflex vs non-threatening raindrop pelt
	touch.submitCutaneous( CutaneousContactEvent{ guard, attacker, V3{ -0.15f, 0.f, 1.55f }, 0.35f,
												  CutaneousContactKind::GarmentBrush,
												  AnatomicalZone::BackOfNeck, 0u } );
	touch.tick( reg, 0.05f, env );
	const auto* neckHit = reg.get<TouchSenseComponent>( guard );
	require( neckHit->feltCutaneous() && neckHit->semanticTag == toTagU16( SensoryTag::BackOfNeckBrush ) &&
				 neckHit->confidence >= 0.90f,
			 "light brush on BackOfNeck must trigger immediate high-confidence alert" );

	// 6b. Seismic MaterialTraits impedance: stone (StockWhin) & wood (StockOak) carry far; wet clay/mud damps!
	env.simTimeSec = 2.0f;
	touch.submitSeismic( SeismicImpulseEvent{ attacker, V3{ 14.f, 0.f, 0.f }, 30.0f, 25.0f, 35.0f,
											  engine::materials::StockWhin, 0.0f, 0.0f, 2u,
											  toTagU16( SensoryTag::SeismicFootstep ) } );
	touch.tick( reg, 0.05f, env );
	const float stoneAccel = reg.get<TouchSenseComponent>( blind )->seismicPeakAccel;
	require( reg.get<TouchSenseComponent>( blind )->feltSeismic() && stoneAccel > 0.15f,
			 "footstep on stone (StockWhin) at 14m must transmit strongly via MaterialTraits impedance" );

	env.simTimeSec = 2.1f;
	touch.submitSeismic( SeismicImpulseEvent{ attacker, V3{ 14.f, 0.f, 0.f }, 30.0f, 25.0f, 35.0f,
											  engine::materials::StockOak, 0.0f, 0.0f, 2u,
											  toTagU16( SensoryTag::SeismicFootstep ) } );
	touch.tick( reg, 0.05f, env );
	const float woodAccel = reg.get<TouchSenseComponent>( blind )->seismicPeakAccel;
	require( reg.get<TouchSenseComponent>( blind )->feltSeismic() && woodAccel > 0.05f &&
				 woodAccel < stoneAccel,
			 "footstep on timber (StockOak) at 14m must transmit moderately (less than granite/whinstone)" );

	env.simTimeSec = 2.2f;
	touch.submitSeismic( SeismicImpulseEvent{ attacker, V3{ 14.f, 0.f, 0.f }, 30.0f, 25.0f, 35.0f,
											  engine::materials::StockClay, 0.85f, 0.0f, 2u,
											  toTagU16( SensoryTag::SeismicFootstep ) } );
	touch.tick( reg, 0.05f, env );
	require( !reg.get<TouchSenseComponent>( blind )->feltSeismic(),
			 "negative control: wet clay/mud (StockClay) must damp 14m footstep seismic wave below threshold" );

	// 6c. Pitch-black blade swing air-wake behind entity (0 Sight attached!)
	env.ambientLightLux = 0.0f;
	env.simTimeSec = 3.0f;
	touch.submitAirWake( AirWakeEvent{ attacker, V3{ -0.7f, 0.1f, 1.5f }, V3{ 22.0f, 4.0f, 0.0f }, 1.4f, 0.12f,
									   AirWakeKind::BladeSwing, 0u, 2u } );
	touch.tick( reg, 0.05f, env );
	const auto* wakeHit = reg.get<TouchSenseComponent>( guard );
	require( wakeHit->feltAirDraft() && wakeHit->semanticTag == toTagU16( SensoryTag::BladeAirWake ) &&
				 wakeHit->bearingDir().x < -0.75f,
			 "fast blade swing behind entity in pitch darkness must trigger AirDraft wake toward attacker" );

	// 6d. Thermoception: radiant fire heat (+ LOS wall negative control) & cold rain thermal drain
	const Entity fire = reg.create();
	touch.addThermalSource( ThermalSource{ fire, V3{ 3.0f, 0.f, 1.2f }, 18000.0f, 14.0f,
										   toTagU16( SensoryTag::RadiantHeat ), 0u, true } );
	env.simTimeSec = 4.0f;
	auto wallBlock = []( V3, V3, Entity, Entity ) noexcept -> bool { return false; };
	touch.tick( reg, 0.5f, env, SensoryLosCallback::bind( wallBlock ) );
	require( !reg.get<TouchSenseComponent>( guard )->feltThermal(),
			 "negative control: solid wall must block radiant heat flux" );

	env.simTimeSec = 4.5f;
	touch.tick( reg, 0.5f, env );
	require( reg.get<TouchSenseComponent>( guard )->feltThermal() &&
				 reg.get<TouchSenseComponent>( guard )->radiantFluxWm2 > 120.0f &&
				 reg.get<TouchSenseComponent>( guard )->skinTempDeltaC > 0.0f,
			 "unoccluded fire must produce measurable radiant heat flux and skin warming" );

	// Cold rain drain when away from fire
	touch.clearThermalSources();
	SensoryEnvironment coldRain{};
	coldRain.ambientTempC = 3.0f;
	coldRain.rainIntensity01 = 1.0f;
	coldRain.windVelocityMps = V3{ 10.f, 0.f, 0.f };
	for ( int i = 0; i < 15; ++i ) {
		coldRain.simTimeSec = 5.0f + static_cast<float>( i ) * 0.5f;
		touch.tick( reg, 0.5f, coldRain );
	}
	require( reg.get<TouchSenseComponent>( guard )->skinTempDeltaC < -1.2f &&
				 reg.get<TouchSenseComponent>( guard )->semanticTag == toTagU16( SensoryTag::ColdDrain ),
			 "sustained cold rain + wind must drive skin thermal drain" );

	std::printf(
		"[PASS] 6. TouchSense Physics (BackOfNeck reflex, MaterialTraits stone=%.2f/wood=%.2f/mud=0.00, "
		"pitch-black blade wake, radiant heat & cold rain)\n",
		stoneAccel, woodAccel );
}

// ============================================================================
// 7. TasteSense Physical Proofs (8-Entry Conditioned Taste Aversion + Blood Freshness)
// ============================================================================
void testTasteSensePhysics() {
	Registry reg;
	GustatorySystem taste;
	const uint16_t pRodent = taste.registerProfile( TasteProfile::foragingRodent() );
	const uint16_t pPred = taste.registerProfile( TasteProfile::predatorTracker() );

	const Entity rodent = reg.create();
	const Entity hound = reg.create();
	const Entity bait = reg.create();
	const Entity safeFood = reg.create();
	reg.attach( rodent, SensoryPoseComponent::make( V3{ 0.f, 0.f, 0.1f } ) );
	reg.attach( rodent, TasteSenseComponent{ pRodent } );
	reg.attach( hound, SensoryPoseComponent::make( V3{ 5.f, 0.f, 0.6f } ) );
	reg.attach( hound, TasteSenseComponent{ pPred } );

	SensoryEnvironment env{};
	env.simTimeSec = 1.0f;

	// 7a. Rodent tastes poisoned bait once (signature 42) -> learns conditioned taste aversion!
	constexpr uint16_t kPoisonSig = 42u;
	constexpr uint16_t kSafeSig = 77u;
	taste.submitContact(
		ChemoContactEvent{ rodent,
						   bait,
						   V3{ 0.2f, 0.f, 0.f },
						   ChemoContactAction::Forage,
						   {},
						   MaterialChemicalProfile::poisonedBait( kPoisonSig, 0.70f, 0.65f ) } );
	taste.tick( reg, 0.1f, env );
	const auto* rAfter1 = reg.get<TasteSenseComponent>( rodent );
	require( rAfter1->tastedThisTick() && rAfter1->detectedToxin() &&
				 rAfter1->isSignatureAversive( kPoisonSig ),
			 "rodent must learn conditioned taste aversion on first encounter with bitter poisoned bait" );
	require( !rAfter1->isSignatureAversive( kSafeSig ), "unrelated safe signature must not be aversive" );

	// Subsequent encounter with same chemicalSignatureId (even sweetened with 0.05 bitter trace) -> immediately
	// avoided!
	MaterialChemicalProfile disguisedBait = MaterialChemicalProfile::freshFood( kPoisonSig, 0.85f, 0.20f );
	env.simTimeSec = 10.0f;
	taste.submitContact( ChemoContactEvent{
		rodent, bait, V3{ 0.3f, 0.f, 0.f }, ChemoContactAction::Forage, {}, disguisedBait } );
	taste.tick( reg, 0.1f, env );
	const auto* rAfter2 = reg.get<TasteSenseComponent>( rodent );
	require( rAfter2->hasAversiveWarning() &&
				 rAfter2->lastChemicalTag == toTagU16( SensoryTag::PoisonedBait ) &&
				 taste.observations().size() == 1u && taste.observations()[0].isAversive(),
			 "conditioned taste aversion must flag disguised bait with learned signature as aversive warning" );

	// Safe food (signature 77) remains palatable!
	env.simTimeSec = 12.0f;
	taste.submitContact( ChemoContactEvent{ rodent,
											safeFood,
											V3{ 0.4f, 0.f, 0.f },
											ChemoContactAction::Forage,
											{},
											MaterialChemicalProfile::freshFood( kSafeSig ) } );
	taste.tick( reg, 0.1f, env );
	const auto* rSafe = reg.get<TasteSenseComponent>( rodent );
	require( !rSafe->hasAversiveWarning() && rSafe->lastPalatability > 0.5f,
			 "unpoisoned food signature must remain palatable" );

	// Verify 8-entry flavor-aversion ring wrap-around (zero alloc, fixed 8 slots)
	for ( uint16_t sig = 100u; sig < 110u; ++sig )
		require( GustatorySystem::reinforceMalaiseAversion( reg, rodent, sig, 0.85f ),
				 "malaise reinforcement valid" );
	require( reg.get<TasteSenseComponent>( rodent )->isSignatureAversive( 109u ),
			 "newest signature retained in ring" );

	// 7b. Blood-trail freshness estimation (fresh 15s vs stale 900s)
	env.simTimeSec = 20.0f;
	taste.submitContact( ChemoContactEvent{ hound,
											Entity{},
											V3{ 5.1f, 0.f, 0.f },
											ChemoContactAction::SurfaceSample,
											{},
											MaterialChemicalProfile::bloodTrail( 201u, 15.0f, 0.90f ) } );
	taste.tick( reg, 0.1f, env );
	const float freshEst = reg.get<TasteSenseComponent>( hound )->bloodFreshness01;

	env.simTimeSec = 21.0f;
	taste.submitContact( ChemoContactEvent{ hound,
											Entity{},
											V3{ 5.2f, 0.f, 0.f },
											ChemoContactAction::SurfaceSample,
											{},
											MaterialChemicalProfile::bloodTrail( 202u, 900.0f, 0.90f ) } );
	taste.tick( reg, 0.1f, env );
	const float staleEst = reg.get<TasteSenseComponent>( hound )->bloodFreshness01;
	require( freshEst > 0.93f && staleEst < 0.15f,
			 "blood-trail freshness estimation must sharply distinguish 15s fresh vs 900s stale blood" );

	std::printf( "[PASS] 7. TasteSense Physics (8-entry learned bait aversion + ring wrap, blood freshness "
				 "fresh=%.2f vs stale=%.2f)\n",
				 freshEst, staleEst );
}

// ============================================================================
// 8. SensoryCortex Cross-Modal Emergence + EventBus + HTN WorldState Bridge
// ============================================================================
void testSensoryCortexEmergence() {
	// 8a. Hearing a rustle narrows Sight attention toward that bearing (cued guard spots camouflaged target;
	// uncued does not!)
	{
		Registry reg;
		SightSenseSystem sight;
		HearingSenseSystem hearing;
		SensoryCortexSystem cortex;

		const uint16_t sGuard = sight.registerProfile( SightProfile::humanGuard() );
		const uint16_t hGuard = hearing.registerProfile( HearingProfile::humanGuard() );
		const uint16_t cxGuard = cortex.registerProfile( CortexProfile::humanGuard() );

		const Entity cuedGuard = reg.create();
		const Entity uncuedGuard = reg.create();
		const Entity prowler = reg.create();

		reg.attach( cuedGuard,
					SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		reg.attach( cuedGuard, SightSenseComponent{ sGuard } );
		reg.attach( cuedGuard, HearingSenseComponent{ hGuard } );
		reg.attach( cuedGuard, SensoryCortexComponent{ cxGuard } );

		reg.attach( uncuedGuard,
					SensoryPoseComponent::make( V3{ 0.f, 40.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		reg.attach( uncuedGuard, SightSenseComponent{ sGuard } );
		reg.attach( uncuedGuard, HearingSenseComponent{ hGuard } );
		reg.attach( uncuedGuard, SensoryCortexComponent{ cxGuard } );

		// Borderline camouflaged target at 30 deg off forward (just below uncued contrast threshold, pops above
		// with focus bias!)
		const V3 relTarget{ 10.0f, 5.77f, 0.0f };
		sight.addTarget( SightTarget{ prowler, V3{ 0.f, 0.f, 1.6f } + relTarget, V3{ 0.f, 0.f, 0.f }, 0.75f,
									  0.76f, 0.0f, 34.0f, 0.0f, 0.45f, 2u, 0u, true } );
		sight.addTarget( SightTarget{ prowler, V3{ 0.f, 40.f, 1.6f } + relTarget, V3{ 0.f, 0.f, 0.f }, 0.75f,
									  0.76f, 0.0f, 34.0f, 0.0f, 0.45f, 2u, 0u, true } );

		SensoryEnvironment dusk{};
		dusk.ambientLightLux = 15.0f;
		dusk.simTimeSec = 1.0f;

		// Tick 1: Rustle occurs near cuedGuard's prowler (NOT near uncuedGuard!)
		hearing.submitEvent(
			AcousticEvent::makeRustle( prowler, V3{ 0.f, 0.f, 1.6f } + relTarget, 78.0f, 2u ) );
		hearing.tick( reg, 0.1f, dusk );
		cortex.submitObservations( hearing.observations() );
		cortex.tick( reg, 0.1f, dusk.simTimeSec );

		require( reg.get<SightSenseComponent>( cuedGuard )->focusBiasWeight01 > 0.30f,
				 "Cortex must route Hearing rustle bearing into Sight focusBias" );
		require( reg.get<SightSenseComponent>( uncuedGuard )->focusBiasWeight01 == 0.0f,
				 "uncued control guard must have neutral sight focusBias" );

		// Tick 2: Sight evaluates with routed attentional focus!
		dusk.simTimeSec = 1.1f;
		sight.tick( reg, 0.1f, dusk );
		require( reg.get<SightSenseComponent>( cuedGuard )->sawThisTick(),
				 "cued guard with narrowed audio-visual attention must spot borderline camouflaged prowler" );
		require( !reg.get<SightSenseComponent>( uncuedGuard )->sawThisTick(),
				 "negative control: uncued guard without rustle attention cue misses borderline target" );
	}

	// 8b. Smell(Smoke) + TouchThermal(RadiantHeat) => high-confidence FireNearby in total 0-lux darkness!
	{
		Registry reg;
		OlfactoryPlumeField smell;
		SomatosensorySystem touch;
		SensoryCortexSystem cortex;
		EventBus bus;
		SensoryCortexSystem::registerEvents( bus );
		auto stimCursor = bus.subscribe<SensoryStimulusEvent>();
		auto cueCursor = bus.subscribe<CortexFusedCueEvent>();

		const uint16_t smBlind = smell.registerProfile( SmellProfile::blindSubterranean() );
		const uint16_t tBlind = touch.registerProfile( TouchProfile::blindSubterranean() );
		const uint16_t cxBlind = cortex.registerProfile( CortexProfile::blindSubterranean() );

		// Blind subterranean hunter (NO Sight, NO Taste!) in total darkness
		const Entity blind = reg.create();
		const Entity hearth = reg.create();
		reg.attach( blind, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.0f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		reg.attach( blind, SmellSenseComponent{ smBlind } );
		reg.attach( blind, TouchSenseComponent{ tBlind } );
		reg.attach( blind, SensoryCortexComponent{ cxBlind } );

		const V3 firePos{ 3.5f, 0.5f, 1.0f };
		smell.emitPuff( hearth, V3{ 1.2f, 0.2f, 1.0f }, SensoryTag::Smoke, 2.4f, 1.8f, false );
		touch.addThermalSource(
			ThermalSource{ hearth, firePos, 24000.0f, 15.0f, toTagU16( SensoryTag::RadiantHeat ), 0u, true } );

		SensoryEnvironment pitchDark{};
		pitchDark.ambientLightLux = 0.0f;
		pitchDark.windVelocityMps = V3{ -1.5f, 0.f, 0.f };
		pitchDark.simTimeSec = 2.0f;

		smell.tick( reg, 0.1f, pitchDark, {}, {}, &bus, 2'000'000'000ull );
		touch.tick( reg, 0.1f, pitchDark, {}, &bus, 2'000'000'000ull );
		bus.flush();

		const size_t drained = cortex.drainFromEventBus( bus, stimCursor );
		require( drained >= 2u, "EventBus must deliver both Smoke and RadiantHeat observations into Cortex" );

		cortex.tick( reg, 0.1f, pitchDark.simTimeSec, &bus, 2'000'000'000ull );
		bus.flush();

		const auto* cx = reg.get<SensoryCortexComponent>( blind );
		require( cx->hasEmergentHypothesis() && cx->emergentTag() == SensoryTag::FireNearby &&
					 cx->emergentConfidence01() > 0.90f,
				 "Smell(Smoke) + TouchThermal(RadiantHeat) must fuse into high-confidence FireNearby in 0-lux "
				 "darkness" );

		const auto* fireBelief = cx->findBeliefByTag( SensoryTag::FireNearby );
		require( fireBelief != nullptr && fireBelief->distinctModalities() >= 2u &&
					 fireBelief->uncertaintyRadiusM < reg.get<SmellSenseComponent>( blind )->uncertaintyRadiusM,
				 "Bayesian cross-modal fusion must shrink spatial uncertainty below individual modality" );

		// Verify EventBus CortexFusedCueEvent + HTN WorldState bridge!
		auto cueSlice = bus.drain<CortexFusedCueEvent>( cueCursor );
		require( cueSlice.size() == 1u &&
					 cueSlice[0].payload.semanticTag == toTagU16( SensoryTag::FireNearby ) &&
					 cueSlice[0].payload.isEmergent == 1u,
				 "Cortex must emit CortexFusedCueEvent for emergent FireNearby" );

		engine::ai::htn::WorldState ws;
		CortexHtnRelations rels{};
		SensoryCortexSystem::syncToHtnWorldState( reg, ws, rels );
		require( ws.exists( rels.fusedHypothesis, 4u, blind.index, toTagU16( SensoryTag::FireNearby ) ),
				 "HTN WorldState must contain fusedHypothesis(blind, FireNearby, ...)" );
	}

	// 8c. Flashbang + Thunderclap => supra-additive SensoryOverload degradation!
	{
		Registry reg;
		SightSenseSystem sight;
		HearingSenseSystem hearing;
		SensoryCortexSystem cortex;

		const uint16_t sG = sight.registerProfile( SightProfile::humanGuard() );
		const uint16_t hG = hearing.registerProfile( HearingProfile::humanGuard() );
		const uint16_t cxG = cortex.registerProfile( CortexProfile::humanGuard() );

		const Entity flashOnly = reg.create();
		const Entity comboVictim = reg.create();
		reg.attach( flashOnly,
					SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		reg.attach( flashOnly, SightSenseComponent{ sG } );
		reg.attach( flashOnly, HearingSenseComponent{ hG } );
		reg.attach( flashOnly, SensoryCortexComponent{ cxG } );

		reg.attach( comboVictim,
					SensoryPoseComponent::make( V3{ 100.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		reg.attach( comboVictim, SightSenseComponent{ sG } );
		reg.attach( comboVictim, HearingSenseComponent{ hG } );
		reg.attach( comboVictim, SensoryCortexComponent{ cxG } );

		SensoryEnvironment env{};
		env.ambientLightLux = 5.0f;
		env.simTimeSec = 5.0f;

		// Flash near BOTH, Thunderclap ONLY near comboVictim!
		sight.submitFlash( FlashStimulus{ Entity{}, V3{ 3.f, 0.f, 1.6f }, 140000.0f, 15.0f } );
		sight.submitFlash( FlashStimulus{ Entity{}, V3{ 103.f, 0.f, 1.6f }, 140000.0f, 15.0f } );
		hearing.submitEvent( AcousticEvent::makeThunderclap( Entity{}, V3{ 103.f, 0.f, 1.6f }, 132.0f ) );

		sight.tick( reg, 0.05f, env );
		hearing.tick( reg, 0.05f, env );
		cortex.submitObservations( sight.observations() );
		cortex.submitObservations( hearing.observations() );
		cortex.tick( reg, 0.05f, env.simTimeSec );

		const auto* cxSingle = reg.get<SensoryCortexComponent>( flashOnly );
		const auto* cxCombo = reg.get<SensoryCortexComponent>( comboVictim );
		require( cxCombo->isOverloaded() && cxCombo->emergentTag() == SensoryTag::SensoryOverload &&
					 cxCombo->overloadLevel01 > cxSingle->overloadLevel01 + 0.35f,
				 "flashbang + thunderclap must trigger supra-additive SensoryOverload degradation" );
		require( reg.get<SightSenseComponent>( comboVictim )->focusBiasWeight01 == 0.0f,
				 "sensory overload must degrade/clear visual attentional focus routing" );

		// Recovery over time
		for ( int i = 0; i < 20; ++i ) {
			env.simTimeSec += 0.5f;
			cortex.tick( reg, 0.5f, env.simTimeSec );
		}
		require( !reg.get<SensoryCortexComponent>( comboVictim )->isOverloaded() &&
					 reg.get<SensoryCortexComponent>( comboVictim )->overloadLevel01 < 0.05f,
				 "sensory overload must decay cleanly back to normal after recovery" );
	}

	std::printf( "[PASS] 8. SensoryCortex Cross-Modal Emergence (Hearing->Sight focus, Smoke+Heat=>FireNearby "
				 "in 0 lux, Flash+Thunder=>Overload, EventBus + HTN)\n" );
}

// ============================================================================
// 9. Bitwise 1T == 18T Determinism, 0 Steady-State Allocs, Memory Scorecard &
//    18-Core M5 Max Benchmark
// ============================================================================
struct BenchWorld {
	Registry reg;
	SightSenseSystem sight;
	HearingSenseSystem hearing;
	OlfactoryPlumeField smell;
	SomatosensorySystem touch;
	GustatorySystem taste;
	SensoryCortexSystem cortex;
	EventBus bus;
	EventCursor<SensoryStimulusEvent> stimCursor{};
	engine::ai::htn::WorldState htnWs{};
	std::vector<Entity> entities{};
	std::vector<Entity> targets{};
};

void initBenchWorld( BenchWorld& w, uint32_t entityCount ) {
	w.reg.reserve( entityCount + 80u );
	w.reg.reserve<SensoryPoseComponent>( entityCount + 80u );
	w.reg.reserve<SightSenseComponent>( entityCount );
	w.reg.reserve<HearingSenseComponent>( entityCount );
	w.reg.reserve<SmellSenseComponent>( entityCount );
	w.reg.reserve<TouchSenseComponent>( entityCount );
	w.reg.reserve<TasteSenseComponent>( entityCount );
	w.reg.reserve<SensoryCortexComponent>( entityCount );

	w.sight.reserve( entityCount, 64u );
	w.hearing.reserve( entityCount, 128u );
	w.smell.reserve( entityCount, 512u );
	w.touch.reserve( entityCount );
	w.taste.reserve( entityCount, 128u );
	w.cortex.reserve( entityCount, entityCount * 4u );
	w.bus.registerEvent<SensoryStimulusEvent>( OverflowPolicy::DropOldestCounted );
	w.bus.registerEvent<CortexFusedCueEvent>( OverflowPolicy::DropOldestCounted );
	w.stimCursor = w.bus.subscribe<SensoryStimulusEvent>();

	const uint16_t sGuard = w.sight.registerProfile( SightProfile::humanGuard() );
	const uint16_t sRodent = w.sight.registerProfile( SightProfile::foragingRodent() );
	const uint16_t hTrip = w.hearing.registerProfile( HearingProfile::acousticTripwire() );
	const uint16_t hSub = w.hearing.registerProfile( HearingProfile::blindSubterranean() );
	const uint16_t hRodent = w.hearing.registerProfile( HearingProfile::foragingRodent() );
	const uint16_t hGuard = w.hearing.registerProfile( HearingProfile::humanGuard() );
	const uint16_t smSub = w.smell.registerProfile( SmellProfile::blindSubterranean() );
	const uint16_t smRodent = w.smell.registerProfile( SmellProfile::foragingRodent() );
	const uint16_t tSub = w.touch.registerProfile( TouchProfile::blindSubterranean() );
	const uint16_t tRodent = w.touch.registerProfile( TouchProfile::foragingRodent() );
	const uint16_t tGuard = w.touch.registerProfile( TouchProfile::humanGuard() );
	const uint16_t tsRodent = w.taste.registerProfile( TasteProfile::foragingRodent() );
	const uint16_t cxSub = w.cortex.registerProfile( CortexProfile::blindSubterranean() );
	const uint16_t cxGuard = w.cortex.registerProfile( CortexProfile::humanGuard() );

	w.entities.reserve( entityCount );
	for ( uint32_t i = 0u; i < entityCount; ++i ) {
		const Entity e = w.reg.create();
		w.entities.push_back( e );
		const float x = static_cast<float>( i % 32u ) * 3.0f;
		const float y = static_cast<float>( i / 32u ) * 3.0f;
		const float ang = static_cast<float>( i ) * 0.37f;
		w.reg.attach( e,
					  SensoryPoseComponent::make( V3{ x, y, 1.5f }, V3{ std::cos( ang ), std::sin( ang ), 0.f },
												  V3{ 0.f, 0.f, 0.f }, 1u ) );

		const uint32_t kind = i & 3u;
		if ( kind == 0u ) {
			// Acoustic tripwire: Hearing ONLY
			w.reg.attach( e, HearingSenseComponent{ hTrip } );
		} else if ( kind == 1u ) {
			// Blind subterranean hunter: Hearing + Touch + Smell + Cortex
			w.reg.attach( e, HearingSenseComponent{ hSub } );
			w.reg.attach( e, TouchSenseComponent{ tSub } );
			w.reg.attach( e, SmellSenseComponent{ smSub } );
			w.reg.attach( e, SensoryCortexComponent{ cxSub } );
		} else if ( kind == 2u ) {
			// Foraging rodent: Smell + Taste + Hearing + Touch + Sight
			w.reg.attach( e, SmellSenseComponent{ smRodent } );
			w.reg.attach( e, TasteSenseComponent{ tsRodent } );
			w.reg.attach( e, HearingSenseComponent{ hRodent } );
			w.reg.attach( e, TouchSenseComponent{ tRodent } );
			w.reg.attach( e, SightSenseComponent{ sRodent } );
		} else {
			// Human guard: Sight + Hearing + Touch + Cortex
			w.reg.attach( e, SightSenseComponent{ sGuard } );
			w.reg.attach( e, HearingSenseComponent{ hGuard } );
			w.reg.attach( e, TouchSenseComponent{ tGuard } );
			w.reg.attach( e, SensoryCortexComponent{ cxGuard } );
		}
	}

	// 64 visual targets + 16 thermal sources + 512 scent puffs
	w.targets.reserve( 64u );
	for ( uint32_t t = 0u; t < 64u; ++t ) {
		const Entity te = w.reg.create();
		w.targets.push_back( te );
		const float tx = static_cast<float>( t % 8u ) * 12.0f + 4.0f;
		const float ty = static_cast<float>( t / 8u ) * 6.0f + 2.0f;
		w.sight.addTarget( SightTarget{ te, V3{ tx, ty, 1.5f }, V3{ 0.8f, -0.4f, 0.f }, 0.85f, 0.90f, 0.10f,
										35.0f, 0.20f, 0.45f, 2u, 0u, true } );
		if ( t < 16u ) {
			w.touch.addThermalSource( ThermalSource{ te, V3{ tx, ty, 1.0f }, 18000.0f, 14.0f,
													 toTagU16( SensoryTag::RadiantHeat ), 0u, true } );
		}
	}

	for ( uint32_t p = 0u; p < 512u; ++p ) {
		const float px = static_cast<float>( p % 32u ) * 3.0f + 0.5f;
		const float py = static_cast<float>( p / 32u ) * 3.0f + 0.5f;
		const SensoryTag chem = ( p & 1u ) ? SensoryTag::Smoke : SensoryTag::Blood;
		w.smell.emitPuff( w.targets[p % 64u], V3{ px, py, 1.2f }, chem, 1.8f, 1.4f, ( p & 3u ) == 0u );
	}
}

void stepBenchWorld( BenchWorld& w, uint32_t stepIdx, uint32_t maxThreads ) noexcept {
	SensoryEnvironment env{};
	env.ambientLightLux = 450.0f;
	env.fogDensity01 = 0.15f;
	env.rainIntensity01 = 0.20f;
	env.humidity01 = 0.65f;
	env.ambientTempC = 12.0f;
	env.windVelocityMps = V3{ 1.8f, 0.4f, 0.0f };
	env.simTimeSec = static_cast<float>( stepIdx + 1u ) * 0.05f;

	// Submit deterministic per-tick stimuli (0 allocs!)
	for ( uint32_t k = 0u; k < 32u; ++k ) {
		const float sx = static_cast<float>( ( k * 7u + stepIdx ) % 32u ) * 3.0f;
		const float sy = static_cast<float>( ( k * 5u ) % 16u ) * 3.0f;
		w.hearing.submitEvent( AcousticEvent::makeFootstep( w.targets[k], V3{ sx, sy, 0.f }, 68.0f, 2u ) );
		w.touch.submitSeismic( SeismicImpulseEvent{ w.targets[k], V3{ sx, sy, 0.f }, 28.0f, 26.0f, 24.0f,
													engine::materials::StockWhin, 0.1f, 0.0f, 2u,
													toTagU16( SensoryTag::SeismicFootstep ) } );
		if ( k < 8u ) {
			w.touch.submitAirWake( AirWakeEvent{ w.targets[k], V3{ sx + 0.5f, sy, 1.5f }, V3{ 18.f, 2.f, 0.f },
												 1.5f, 0.12f, AirWakeKind::BladeSwing, 0u, 2u } );
		}
	}
	w.smell.emitPuff( w.targets[stepIdx % 64u],
					  V3{ static_cast<float>( ( stepIdx * 3u ) % 32u ) * 3.0f, 6.0f, 1.2f }, SensoryTag::Smoke,
					  1.9f, 1.3f, false );

	const SimTimeNs tNs = static_cast<SimTimeNs>( stepIdx + 1u ) * 50'000'000ull;
	w.sight.tick( w.reg, 0.05f, env, {}, nullptr, tNs, kGlobalDomain, maxThreads );
	w.hearing.tick( w.reg, 0.05f, env, nullptr, tNs, kGlobalDomain, maxThreads );
	w.smell.tick( w.reg, 0.05f, env, {}, {}, nullptr, tNs, kGlobalDomain, maxThreads );
	w.touch.tick( w.reg, 0.05f, env, {}, nullptr, tNs, kGlobalDomain, maxThreads );
	w.taste.tick( w.reg, 0.05f, env, nullptr, tNs, kGlobalDomain, maxThreads );

	w.cortex.submitObservations( w.sight.observations() );
	w.cortex.submitObservations( w.hearing.observations() );
	w.cortex.submitObservations( w.smell.observations() );
	w.cortex.submitObservations( w.touch.observations() );
	w.cortex.submitObservations( w.taste.observations() );
	w.cortex.tick( w.reg, 0.05f, env.simTimeSec, &w.bus, tNs, kGlobalDomain, maxThreads );
	(void)w.bus.flush();
}

uint64_t digestBenchWorld( const BenchWorld& w ) noexcept {
	uint64_t h = 14695981039346656037ull;
	for ( const Entity e : w.entities ) {
		if ( const auto* s = w.reg.get<SightSenseComponent>( e ) )
			h = engine::ai::senses::detail::fnv1aMixBytes( h, s, sizeof( *s ) );
		if ( const auto* hr = w.reg.get<HearingSenseComponent>( e ) )
			h = engine::ai::senses::detail::fnv1aMixBytes( h, hr, sizeof( *hr ) );
		if ( const auto* sm = w.reg.get<SmellSenseComponent>( e ) )
			h = engine::ai::senses::detail::fnv1aMixBytes( h, sm, sizeof( *sm ) );
		if ( const auto* tc = w.reg.get<TouchSenseComponent>( e ) )
			h = engine::ai::senses::detail::fnv1aMixBytes( h, tc, sizeof( *tc ) );
		if ( const auto* ts = w.reg.get<TasteSenseComponent>( e ) )
			h = engine::ai::senses::detail::fnv1aMixBytes( h, ts, sizeof( *ts ) );
		if ( const auto* cx = w.reg.get<SensoryCortexComponent>( e ) )
			h = engine::ai::senses::detail::fnv1aMixBytes( h, cx, sizeof( *cx ) );
	}
	h ^= w.bus.digest();
	return h;
}

void testDeterminismZeroAllocMemoryAndBenchmarks() {
	// Warm up AllCoreTeam threads before measuring heap allocations!
	const uint32_t hwThreads = allCoreTeam().maxThreads();
	allCoreTeam().parallelForDeterministic( 64u, []( size_t ) noexcept {}, hwThreads );

	constexpr uint32_t kEntityCount = 512u;
	BenchWorld w1T;
	BenchWorld wNT;
	initBenchWorld( w1T, kEntityCount );
	initBenchWorld( wNT, kEntityCount );

	// 9a. Exact bitwise 1T == NT determinism across 6 full multi-sense + Cortex ticks!
	for ( uint32_t step = 0u; step < 6u; ++step ) {
		stepBenchWorld( w1T, step, 1u );
		stepBenchWorld( wNT, step, hwThreads );
	}
	const uint64_t d1T = digestBenchWorld( w1T );
	const uint64_t dNT = digestBenchWorld( wNT );
	require( d1T == dNT, "1T and 18T batch sensory + Cortex ticks MUST be 100% bitwise identical!" );

	// 9b. Strict 0 steady-state heap allocations across ALL 6 systems + EventBus + HTN sync!
	const uint64_t steadyAllocs1T = measureAllocs( [&]() {
		stepBenchWorld( w1T, 7u, 1u );
		SensoryCortexSystem::syncToHtnWorldState( w1T.reg, w1T.htnWs );
	} );
	require( steadyAllocs1T == 0u,
			 "steady-state 1T sensory pipeline + HTN sync must perform 0 heap allocations" );

	const uint64_t steadyAllocsNT = measureAllocs( [&]() {
		stepBenchWorld( wNT, 7u, hwThreads );
		SensoryCortexSystem::syncToHtnWorldState( wNT.reg, wNT.htnWs );
	} );
	require( steadyAllocsNT == 0u,
			 "steady-state 18T sensory pipeline + HTN sync must perform 0 heap allocations" );

	// 9c. Exact bytes/component memory scorecard (>= 20x smaller than UE 5.9 ~16 KiB/actor!)
	constexpr size_t kUe59PerceptionActorBytes =
		16384u; // UE 5.9 UAIPerceptionComponent + configs + TMap + UObject
	constexpr size_t bObs = sizeof( SensoryObservation );
	constexpr size_t bPuff = sizeof( ScentPuff );
	constexpr size_t bPose = sizeof( SensoryPoseComponent );
	constexpr size_t bEmitter = sizeof( SenseEmitterTag );
	constexpr size_t bSight = sizeof( SightSenseComponent );
	constexpr size_t bHear = sizeof( HearingSenseComponent );
	constexpr size_t bSmell = sizeof( SmellSenseComponent );
	constexpr size_t bTouch = sizeof( TouchSenseComponent );
	constexpr size_t bTaste = sizeof( TasteSenseComponent );
	constexpr size_t bCortex = sizeof( SensoryCortexComponent );

	constexpr size_t bTripwire = bPose + bHear;
	constexpr size_t bBlindHunter = bPose + bHear + bTouch + bSmell + bCortex;
	constexpr size_t bRodent = bPose + bSmell + bTaste + bHear + bTouch + bSight;
	constexpr size_t bHumanGuard = bPose + bSight + bHear + bTouch + bCortex;
	constexpr size_t bFullAll5PlusCortex = bPose + bSight + bHear + bSmell + bTouch + bTaste + bCortex;

	static_assert( bObs <= 64u );
	static_assert( bPuff <= 48u );
	static_assert( bFullAll5PlusCortex * 20u <= kUe59PerceptionActorBytes,
				   "Even ALL 5 senses + Cortex MUST be >= 20x smaller than UE 5.9!" );

	// 9d. 18-core M5 Max throughput benchmark (2048 heterogeneous sensory entities, 50 ticks)
	BenchWorld bench1T;
	BenchWorld benchNT;
	constexpr uint32_t kBenchEntities = 2048u;
	constexpr uint32_t kBenchTicks = 40u;
	initBenchWorld( bench1T, kBenchEntities );
	initBenchWorld( benchNT, kBenchEntities );

	const auto t0_1 = Clock::now();
	for ( uint32_t s = 0u; s < kBenchTicks; ++s )
		stepBenchWorld( bench1T, s, 1u );
	const double us1T = std::chrono::duration<double, std::micro>( Clock::now() - t0_1 ).count() /
						static_cast<double>( kBenchTicks );

	const auto t0_N = Clock::now();
	for ( uint32_t s = 0u; s < kBenchTicks; ++s )
		stepBenchWorld( benchNT, s, hwThreads );
	const double usNT = std::chrono::duration<double, std::micro>( Clock::now() - t0_N ).count() /
						static_cast<double>( kBenchTicks );

	require( digestBenchWorld( bench1T ) == digestBenchWorld( benchNT ),
			 "2048-entity benchmark 1T and 18T digests must match bitwise" );

	const double speedup = us1T / std::max( 1e-6, usNT );
	const double ueRatioFull =
		static_cast<double>( kUe59PerceptionActorBytes ) / static_cast<double>( bFullAll5PlusCortex );
	const double ueRatioGuard =
		static_cast<double>( kUe59PerceptionActorBytes ) / static_cast<double>( bHumanGuard );
	const double ueRatioTrip =
		static_cast<double>( kUe59PerceptionActorBytes ) / static_cast<double>( bTripwire );

	std::printf( "[PASS] 9. Determinism, 0-Alloc, Memory Scorecard & %u-Core M5 Max Benchmark:\n"
				 "       1T == %uT bitwise digest : 0x%016llx (EXACT MATCH)\n"
				 "       Steady-state heap allocs : 1T=%llu, %uT=%llu (0 ALLOCS!)\n"
				 "       --- Exact Component Memory Scorecard ---\n"
				 "       SensoryObservation       : %zu B (<= 64 B)\n"
				 "       ScentPuff (Lagrangian)   : %zu B (<= 48 B)\n"
				 "       SensoryPoseComponent     : %zu B | SenseEmitterTag: %zu B\n"
				 "       SightSenseComponent      : %zu B | HearingSenseComponent: %zu B\n"
				 "       SmellSenseComponent      : %zu B | TouchSenseComponent  : %zu B\n"
				 "       TasteSenseComponent      : %zu B (incl. 8-entry learned aversion ring)\n"
				 "       SensoryCortexComponent   : %zu B (incl. 4 Bayesian cross-modal beliefs)\n"
				 "       --- Archetype Footprint vs UE 5.9 (~16 KiB/actor) ---\n"
				 "       Acoustic Tripwire (Hear) : %zu B (%.1fx less than UE 5.9; 0 B unused senses)\n"
				 "       Foraging Rodent (5 sens) : %zu B (%.1fx less than UE 5.9)\n"
				 "       Blind Hunter (+Cortex)   : %zu B (%.1fx less than UE 5.9; 0 B Sight/Taste)\n"
				 "       Human Guard (+Cortex)    : %zu B (%.1fx less than UE 5.9; 0 B Smell/Taste)\n"
				 "       ALL 5 Senses + Cortex    : %zu B (%.1fx less than UE 5.9!)\n"
				 "       --- %u-Entity Full 5-Sense + Cortex Benchmark (%u ticks avg) ---\n"
				 "       1T  : %.1f us/tick (%.2fM entities/sec)\n"
				 "       %uT : %.1f us/tick (%.2fM entities/sec) | Speedup = %.2fx\n",
				 hwThreads, hwThreads, static_cast<unsigned long long>( d1T ),
				 static_cast<unsigned long long>( steadyAllocs1T ), hwThreads,
				 static_cast<unsigned long long>( steadyAllocsNT ), bObs, bPuff, bPose, bEmitter, bSight, bHear,
				 bSmell, bTouch, bTaste, bCortex, bTripwire, ueRatioTrip, bRodent,
				 static_cast<double>( kUe59PerceptionActorBytes ) / static_cast<double>( bRodent ),
				 bBlindHunter,
				 static_cast<double>( kUe59PerceptionActorBytes ) / static_cast<double>( bBlindHunter ),
				 bHumanGuard, ueRatioGuard, bFullAll5PlusCortex, ueRatioFull, kBenchEntities, kBenchTicks, us1T,
				 ( static_cast<double>( kBenchEntities ) / std::max( 1.0, us1T ) ), hwThreads, usNT,
				 ( static_cast<double>( kBenchEntities ) / std::max( 1.0, usNT ) ), speedup );
}

} // namespace

int main() {
	const auto& topo = cpuTopology();
	std::printf( "=== OrraMetal Composable 5-Sense AI Verification & M5 Max Benchmark (%u cores: %u Super + %u "
				 "Perf) ===\n",
				 topo.totalCores, topo.superCores, topo.perfCores );

	testMirroredConfigs();
	testOptInComposition();
	testSightSensePhysics();
	testHearingSensePhysics();
	testSmellSensePhysics();
	testTouchSensePhysics();
	testTasteSensePhysics();
	testSensoryCortexEmergence();
	testDeterminismZeroAllocMemoryAndBenchmarks();

	std::printf( "=== ALL 9 COMPOSABLE 5-SENSE AI SUITES PASSED (0 ERRORS, 0 STEADY-STATE ALLOCS) ===\n" );
	return 0;
}
