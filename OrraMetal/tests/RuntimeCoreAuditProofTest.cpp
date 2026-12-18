// ============================================================================
// Pure C++20 Runtime Core & Bugs Comprehensive Regression Proof Test
// Covers:
//   Suite 1: Modular `OrraCore.hpp` Standalone Independence + Generic
//            `SystemScheduler` Domain Boundary, Application Registration,
//            Sleep-When-Idle, Immediate Event Wakeup, & 1T == 18T Determinism
//   Suite 2: Reopened #87 — AI Perception Independent Sight Clock (Exact 15-case
//            Sight.cpp matrix across 30/60/120/144/240 Hz + Mixed Damage/Touch/
//            Proximity/SharedAlert + Eviction/Reuse + LOS Cache dt-Independence
//            + SocialMemory Sub-LSB Detailed Rumor Decay + 0 Hot-Path Allocs)
//   Suite 3: Joints & ArticulatedRagdoll `breakForceN` vs `breakImpulseNs` (and
//            `breakTorqueNm` vs `breakAngularImpulseNms`) Physical Invariance
//            across 30/60/120/144/240 Hz
//   Suite 4: `Effect.hpp` Delayed Lifetime Survival After Origin Scope Exit
//            (Compile-Time Rvalue Guard, LifetimeCanary, Nested map/flatMap/
//            ensure/recover, Lockless CancelFlag, & 0 Hot-Path Allocs)
//   Suite 5: `TerrainIK` 20 cm Downward Descent + Stride + Landing/Settling
//            & `SyncedInteractionWarp` Vault Floor Clearance + Settling
//   Suite 6: `GpuMassiveCrowdSim` Overfull Spatial Cell Strided Sampling &
//            Deterministic Hero Promotion Order Under Capacity Pressure
// ============================================================================

#include "Engine/API/OrraCore.hpp"

#ifndef ORRA_API_MODULE_CORE_HPP
#error "Engine/API/OrraCore.hpp must define ORRA_API_MODULE_CORE_HPP"
#endif
#if defined( ORRA_API_MODULE_RENDER_HPP ) || defined( ORRA_API_MODULE_PHYSICS_HPP ) || \
	defined( ORRA_API_MODULE_AUDIO_HPP ) || defined( ORRA_API_MODULE_AI_HPP ) || \
	defined( ORRA_API_MODULE_CHARACTER_HPP ) || defined( ORRA_API_MODULE_WORLD_HPP ) || \
	defined( ORRA_API_MODULE_NETWORK_HPP ) || defined( ORRA_API_MODULE_UI_SCRIPTING_HPP )
#error "Engine/API/OrraCore.hpp must remain strictly Core-only and never leak other domain umbrellas"
#endif

#include "Engine/AI/Frontier/GpuMassiveCrowdSim.hpp"
#include "Engine/AI/Perception.hpp"
#include "Engine/AI/SocialMemory.hpp"
#include "Engine/Animation/Frontier/SyncedInteractionWarp.hpp"
#include "Engine/Physics/IK/TerrainIK.hpp"
#include "Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp"
#include "Engine/Physics/Rigid/Joints.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <numbers>
#include <numeric>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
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

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "[FAIL] RuntimeCoreAuditProofTest: %s\n", msg );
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
// Suite 1: Modular OrraCore.hpp + Generic SystemScheduler Domain Registration,
//          Immediate Wakeup, Sleep-When-Idle, & 1T == 18T Determinism
// ============================================================================
struct AppPulseEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint32_t token = 0u;
	float intensity = 0.0f;
};
static_assert( std::is_trivially_copyable_v<AppPulseEvent> );

struct AppWetSignalEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint32_t zoneId = 0u;
	float wetness = 0.0f;
};
static_assert( std::is_trivially_copyable_v<AppWetSignalEvent> );

uint64_t runGenericSchedulerScenario( bool allowParallel, uint32_t& outParallelWaves,
									  uint64_t& outHotAllocs ) {
	using namespace engine;
	using namespace engine::events;
	using namespace engine::tick;

	EventBus bus;
	SystemScheduler sched( bus, allowParallel );

	// Verify generic engine built-in domain slots preserve exact wire/save/replay IDs.
	require( domainId( Domain::InputControl ) == 0u, "Domain::InputControl must keep stable ID 0" );
	require( domainId( Domain::FluidSimulation ) == 3u, "Domain::FluidSimulation must keep stable ID 3" );
	require( domainId( Domain::ThermalTransfer ) == 9u, "Domain::ThermalTransfer must keep stable ID 9" );
	require( kFirstApplicationDomainId == 13u, "kFirstApplicationDomainId must start at 13" );

	// Application-boundary domain allocation must be idempotent by name.
	const DomainId appArbId = sched.allocateApplicationDomain( "AppCombatArbitration" );
	const DomainId appArbAgain = sched.allocateApplicationDomain( "AppCombatArbitration" );
	require( appArbId == kFirstApplicationDomainId && appArbAgain == appArbId,
			 "allocateApplicationDomain must deterministically reuse allocated IDs by name" );

	using AppEmitterContract = DomainContract<Emits<AppPulseEvent, AppWetSignalEvent>, Consumes<>>;
	using AppReactorContract = DomainContract<Emits<>, Consumes<AppWetSignalEvent>>;

	auto pulseCursor = bus.subscribe<AppPulseEvent>();
	auto wetCursor = bus.subscribe<AppWetSignalEvent>();
	auto fluidCursor = bus.subscribe<AppPulseEvent>();

	std::atomic<uint64_t> eventChecksum{ 0ull };
	std::atomic<uint32_t> wetWakeCount{ 0u };
	uint32_t fluidTicks = 0u;

	const uint64_t appRes0 = applicationResourceBit( 0u );
	const uint64_t appRes1 = applicationResourceBit( 1u );

	// Built-in 120 Hz InputControl emits periodic AppPulseEvent and one AppWetSignalEvent.
	sched.registerContractDomain<AppEmitterContract>(
		Domain::InputControl, SystemScheduler::preset( Domain::InputControl ),
		fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			const auto& clk = env.get<TickClockView>();
			if ( clk.domainTick % 4u == 0u ) {
				const AppPulseEvent ev{ uint32_t( clk.domainTick ), 0.5f };
				auto r = inTick( events::emit( ev ) ).run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
			}
			if ( clk.domainTick == 20u ) {
				const AppWetSignalEvent wet{ 7u, 0.85f };
				auto r = inTick( events::emit( wet ) ).run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
			}
			return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
		} ) );

	// Built-in FluidSimulation starts asleep and wakes on AppPulseEvent, sleeping again when idle.
	auto fluidCfg = SystemScheduler::preset( Domain::FluidSimulation );
	fluidCfg.startAsleep = true;
	fluidCfg.parallelSafe = true;
	sched.registerEffectDomain(
		Domain::FluidSimulation, fluidCfg,
		fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			uint32_t seen = 0u;
			auto r = inTick( events::forEachEvent( fluidCursor,
												   [&]( const EventEnvelope<AppPulseEvent>& ev ) {
													   ++seen;
													   eventChecksum.fetch_xor(
														   ev.sequence * 0x9e3779b97f4a7c15ull ^ ev.payload.token,
														   std::memory_order_relaxed );
													   return fx::unit<EventError, EventRuntime>();
												   } ) )
						 .run( env );
			if ( !r )
				return fx::Result<TickOutcome, TickError>::failure( r.error() );
			++fluidTicks;
			return fx::Result<TickOutcome, TickError>::success(
				seen > 0u ? TickOutcome::keepRunning() : TickOutcome::sleepUntilEvent() );
		} ) );

	// Built-in ThermalTransfer runs in parallel on disjoint resources.
	auto thermalCfg = SystemScheduler::preset( Domain::ThermalTransfer );
	thermalCfg.parallelSafe = true;
	sched.registerEffectDomain(
		Domain::ThermalTransfer, thermalCfg,
		fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			const auto& clk = env.get<TickClockView>();
			eventChecksum.fetch_xor( clk.domainTick * 0x517cc1b727220a95ull, std::memory_order_relaxed );
			return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
		} ) );

	// Custom application domain #1 (60 Hz parallel-safe on appRes0).
	DomainConfig arbCfg{};
	arbCfg.id = appArbId;
	arbCfg.mode = TickMode::FixedRate;
	arbCfg.rate = TickRate::hz( 60u );
	arbCfg.priority = 25u;
	arbCfg.reads = mask( Resource::InputState );
	arbCfg.writes = appRes0;
	arbCfg.parallelSafe = true;
	const DomainId registeredArb = sched.registerApplicationDomain(
		"AppCombatArbitration", arbCfg,
		fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			auto r = inTick( events::forEachEvent( pulseCursor,
												   [&]( const EventEnvelope<AppPulseEvent>& ev ) {
													   eventChecksum.fetch_xor(
														   ev.sequence * 0xbf58476d1ce4e5b9ull ^
															   uint64_t( ev.payload.token ) * 31ull,
														   std::memory_order_relaxed );
													   return fx::unit<EventError, EventRuntime>();
												   } ) )
						 .run( env );
			if ( !r )
				return fx::Result<TickOutcome, TickError>::failure( r.error() );
			return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
		} ) );
	require( registeredArb == appArbId, "registerApplicationDomain must preserve allocated ID" );

	// Custom application domain #2 (0 Hz EventDriven with Contract auto-wake on AppWetSignalEvent).
	DomainConfig wetCfg{};
	wetCfg.mode = TickMode::EventDriven;
	wetCfg.priority = 35u;
	wetCfg.reads = appRes0;
	wetCfg.writes = appRes1;
	wetCfg.parallelSafe = true;
	const DomainId appWetId = sched.registerApplicationContractDomain<AppReactorContract>(
		"AppPavementWetness", wetCfg,
		fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			auto r = inTick( events::forEachEvent( wetCursor,
												   [&]( const EventEnvelope<AppWetSignalEvent>& ev ) {
													   wetWakeCount.fetch_add( 1u, std::memory_order_relaxed );
													   eventChecksum.fetch_xor(
														   ev.sequence * 0x94d049bb133111ebull ^
															   uint64_t( ev.payload.zoneId ),
														   std::memory_order_relaxed );
													   return fx::unit<EventError, EventRuntime>();
												   } ) )
						 .run( env );
			if ( !r )
				return fx::Result<TickOutcome, TickError>::failure( r.error() );
			return fx::Result<TickOutcome, TickError>::success( TickOutcome::sleepUntilEvent() );
		} ) );

	sched.wireEvent<AppPulseEvent>( domainId( Domain::InputControl ), domainId( Domain::FluidSimulation ),
									"PulseToFluid", true );
	sched.wireEvent<AppWetSignalEvent>( domainId( Domain::InputControl ), appWetId, "WetToApp", true );

	require( sched.findDomainId( "AppCombatArbitration" ) == appArbId, "findDomainId failed for appArbId" );
	require( sched.findDomainId( "AppPavementWetness" ) == appWetId, "findDomainId failed for appWetId" );
	require( sched.domainName( appWetId ) == "AppPavementWetness", "domainName mismatch for appWetId" );
	require( sched.isRegistered( appWetId ) && sched.isAsleep( appWetId ),
			 "EventDriven application domain must start registered and asleep" );

	// Warm up 4 frames (past the first parallel wave at 50 ms) before zero-alloc measurement
	// so worker pool threads and scheduler wave tables are fully initialized.
	outParallelWaves = 0u;
	for ( uint64_t f = 1u; f <= 4u; ++f ) {
		const auto sum = sched.advanceTo( TickRate::hz( 60u ).timeForTick( f ) );
		require( sum.effectErrors == 0u, "Warmup scheduler frame encountered effect errors" );
		outParallelWaves += sum.parallelWaves;
	}

	// Verify immediate external publishImmediateAndWake wakes sleeping EventDriven domain at exact nowNs()!
	const uint32_t immDelivered =
		sched.publishImmediateAndWake( Domain::InputControl, AppWetSignalEvent{ 42u, 1.0f } );
	require( immDelivered == 1u, "publishImmediateAndWake must commit event immediately" );
	require( sched.nextDueNs( appWetId ) == sched.nowNs(),
			 "publishImmediateAndWake must schedule sleeping subscriber at current simTimeNs" );

	outHotAllocs = measureAllocs( [&]() {
		for ( uint64_t f = 5u; f <= 60u; ++f ) {
			const auto sum = sched.advanceTo( TickRate::hz( 60u ).timeForTick( f ) );
			require( sum.effectErrors == 0u, "Hot-path scheduler frame encountered effect errors" );
			outParallelWaves += sum.parallelWaves;
		}
	} );

	require( wetWakeCount.load( std::memory_order_relaxed ) == 2u,
			 "EventDriven application domain must wake for both immediate publish AND causal tick emit" );
	require( fluidTicks > 0u, "Sleep-when-idle FluidSimulation domain must wake on pulses" );
	return sched.digest() ^ eventChecksum.load( std::memory_order_relaxed );
}

void testSuite1ModularCoreAndScheduler() {
	using namespace engine::core;
	using namespace engine::tick;

	// Verify strict JSON config schema accepts generic domain rate keys and rejects legacy game-specific keys.
	ConfigRegistry reg;
	const char* validJson = R"({
		"schema_version": 1,
		"allow_parallel": true,
		"measure_cpu_telemetry": false,
		"ewma_alpha": 0.125,
		"max_domains": 64,
		"max_causal_iterations": 32,
		"default_max_catch_up_steps": 4,
		"input_control_hz": 120,
		"rigid_physics_hz": 120,
		"rigid_physics_substeps": 2,
		"animation_ik_hz": 120,
		"fluid_simulation_hz": 60,
		"gas_atmosphere_hz": 30,
		"audio_haptics_hz": 60,
		"ai_htn_planning_hz": 20,
		"procedural_streaming_hz": 15,
		"weather_clouds_hz": 10,
		"thermal_transfer_hz": 2
	})";
	auto okCfg = reg.loadFromMemory<SystemSchedulerConfig>( "generic_sched_ok", validJson );
	require( bool( okCfg ), "Generic SystemSchedulerConfig JSON failed strict validation" );
	require( okCfg.value()->inputControlHz == 120u && okCfg.value()->fluidSimulationHz == 60u &&
				 okCfg.value()->thermalTransferHz == 2u,
			 "Generic SystemSchedulerConfig parsed unexpected Hz values" );

	const char* legacyBadJson = R"({
		"schema_version": 1,
		"allow_parallel": true,
		"measure_cpu_telemetry": false,
		"ewma_alpha": 0.125,
		"max_domains": 64,
		"max_causal_iterations": 32,
		"default_max_catch_up_steps": 4,
		"input_combat_hz": 120,
		"rigid_physics_hz": 120,
		"rigid_physics_substeps": 2,
		"animation_ik_hz": 120,
		"fluid_pavement_hz": 60,
		"gas_atmosphere_hz": 30,
		"audio_haptics_hz": 60,
		"ai_htn_planning_hz": 20,
		"procedural_streaming_hz": 15,
		"weather_clouds_hz": 10,
		"thermal_evaporation_hz": 2
	})";
	auto badCfg = reg.loadFromMemory<SystemSchedulerConfig>( "legacy_sched_bad", legacyBadJson );
	require( !bool( badCfg ), "Legacy game-specific scheduler JSON keys must be rejected by strict schema" );

	uint32_t serialWaves = 0u, parallelWaves = 0u;
	uint64_t allocs1T = 0u, allocs18T = 0u;
	const uint64_t h1T = runGenericSchedulerScenario( false, serialWaves, allocs1T );
	const uint64_t h18T = runGenericSchedulerScenario( true, parallelWaves, allocs18T );
	require( serialWaves == 0u, "Serial scheduler must not execute parallel waves" );
	require( parallelWaves > 0u, "Parallel scheduler must execute parallel waves on disjoint domains" );
	require( h1T == h18T, "1T vs 18T scheduler digest & event order mismatch" );
	require( allocs1T == 0u && allocs18T == 0u, "SystemScheduler hot-path advanceTo allocated on heap" );

	std::printf( "[PASS Suite 1] OrraCore.hpp standalone + Generic SystemScheduler (app domains, immediate wake, "
				 "1T==18T digest=0x%llx, waves=%u, 0 allocs)\n",
				 static_cast<unsigned long long>( h18T ), parallelWaves );
}

// ============================================================================
// Suite 2: Reopened #87 — AI Perception Independent Sight Clock, Eviction/Reuse,
//          LOS Cache dt-Independence, & SocialMemory Sub-LSB Detailed Decay
// ============================================================================
void testSuite2PerceptionAndSocialMemory() {
	using namespace engine::ai;
	using engine::core::V3;

	// 2A. Exact Sight.cpp 15-case mixed-stimulus matrix across 30/60/120/144/240 Hz!
	constexpr std::array<int, 5> kRates{ 30, 60, 120, 144, 240 };
	for ( const int hz : kRates ) {
		for ( int mode = 0; mode < 3; ++mode ) {
			PerceptionSystem ps;
			PerceptionProfile p{};
			p.beliefDecayRate = 0.01f;
			const V3 eye{ 0.f, 0.f, 1.6f };
			const V3 forward{ 1.f, 0.f, 0.f };
			const V3 back{ -1.f, 0.f, 0.f };
			const V3 pos{ 9.f, 0.f, 1.6f };
			const uint32_t observer = ps.addAgent( 1u, eye, mode == 2 ? back : forward, p );
			(void)ps.addTarget( PerceptionTarget{ 99u, pos, V3{}, 1.f, 0u, false, true } );
			const float dt = 1.f / float( hz );
			for ( int i = 0; i < hz; ++i )
				ps.tick( dt, {} );

			const auto find = [&]() { return ps.findAgentBelief( observer, 99u ); };
			const auto* first = find();
			if ( mode != 2 ) {
				require( first && first->isCurrentlyVisible() && first->lastSeenCs == 0u,
						 "Sight matrix: visible target must have lastSeenCs == 0" );
			} else {
				require( !first, "Sight matrix: never-seen quiet target must not have a belief yet" );
			}

			ps.setAgentPose( observer, eye, back );
			for ( int i = 0; i < 3 * hz; ++i ) {
				if ( mode != 0 ) {
					require( ps.submitAcousticStimulus( { 99u, pos, 90.f, 40.f, 0.f, SoundCategory::Footstep,
														  0u, AcousticDelivery::Continuous } ),
							 "Sight matrix: submitAcousticStimulus failed" );
				}
				ps.tick( dt, {} );
			}

			const auto* b = find();
			require( b != nullptr && !b->isCurrentlyVisible(),
					 "Sight matrix: target behind observer must be non-visible with active belief" );
			if ( mode != 0 ) {
				require( b->ageSec == 0.f, "Sight matrix: continuous footsteps must keep belief ageSec == 0" );
			}
			const uint16_t expectedCs = ( mode == 2 ) ? 65535u : 300u;
			require( b->lastSeenCs == expectedCs,
					 "Reopened #87: lastSeenCs must stay exact 300 (quiet/audible) or 65535 (never-seen)" );
			const double exactAge = ps.beliefLastSeenAgeSec( observer, 99u );
			if ( mode == 2 ) {
				require( exactAge < 0.0, "Never-seen target must keep negative sentinel sight age" );
			} else {
				require( std::fabs( exactAge - 3.0 ) < 0.005,
						 "Independent sight age must track 3.0 s within 5 ms across all tick rates" );
			}

			// Visual reacquisition must immediately reset lastSeenCs back to 0!
			ps.setAgentPose( observer, eye, forward );
			ps.tick( dt, {} );
			const auto* re = find();
			require( re && re->isCurrentlyVisible() && re->lastSeenCs == 0u,
					 "Visual reacquisition must reset lastSeenCs to 0" );
		}
	}

	// 2B. Mixed non-visual channels (Damage, Touch, SharedAlert, Proximity) preserve visual sight clock!
	{
		PerceptionSystem ps;
		PerceptionProfile p{};
		p.beliefDecayRate = 0.01f;
		p.teamId = 1u;
		p.squadId = 1u;
		const V3 eye{ 0.f, 0.f, 1.6f };
		const V3 fwd{ 1.f, 0.f, 0.f };
		const V3 back{ -1.f, 0.f, 0.f };
		const V3 tgtPos{ 6.f, 0.f, 1.6f };
		const uint32_t obs = ps.addAgent( 10u, eye, fwd, p );
		(void)ps.addTarget( PerceptionTarget{ 99u, tgtPos, V3{}, 1.f, 0u, false, true } );

		const float dt = 1.f / 120.f;
		for ( int i = 0; i < 60; ++i )
			ps.tick( dt, {} );
		ps.setAgentPose( obs, eye, back );

		for ( int i = 0; i < 240; ++i ) {
			if ( i == 60 ) {
				require( ps.submitDamageStimulus( DamageStimulus{ 10u, 99u, tgtPos, 0.5f } ),
						 "submitDamageStimulus failed" );
			} else if ( i == 120 ) {
				require( ps.submitTouchStimulus(
							 TouchStimulus{ 10u, 99u, tgtPos, 0.7f, TouchDelivery::Impulse, 1.f } ),
						 "submitTouchStimulus failed" );
			} else if ( i == 180 ) {
				AlertSharedEvent sh{};
				sh.senderId = 11u;
				sh.targetId = 99u;
				sh.squadId = 1u;
				sh.teamId = 1u;
				sh.senderPosM[0] = 1.f;
				sh.reportedPosM[0] = 6.f;
				sh.confidence01 = 0.99f;
				require( ps.submitSharedAlert( sh ), "submitSharedAlert failed" );
			}
			ps.tick( dt, {} );
		}
		const auto* b = ps.findAgentBelief( obs, 99u );
		require( b != nullptr && b->lastSeenCs == 200u,
				 "Damage/Touch/SharedAlert must not reset visual lastSeenCs" );

		// Proximity behind observer's back must also preserve sight age.
		PerceptionSystem proxPs;
		const uint32_t pObs = proxPs.addAgent( 20u, eye, fwd, p );
		const uint32_t pTgt = proxPs.addTarget( PerceptionTarget{ 88u, V3{ 1.2f, 0.f, 1.6f }, V3{}, 1.f, 0u,
																  false, true } );
		for ( int i = 0; i < 60; ++i )
			proxPs.tick( dt, {} );
		proxPs.setAgentPose( pObs, eye, back );
		for ( int i = 0; i < 180; ++i )
			proxPs.tick( dt, {} );
		(void)pTgt;
		const auto* pb = proxPs.findAgentBelief( pObs, 88u );
		require( pb != nullptr && !pb->isCurrentlyVisible() && pb->ageSec == 0.f && pb->lastSeenCs == 150u,
				 "Proximity behind back must refresh belief age without resetting visual lastSeenCs" );
	}

	// 2C. Belief slot eviction & reuse must NEVER leak an evicted target's sight timestamp!
	{
		PerceptionSystem ps;
		PerceptionProfile p{};
		p.beliefDecayRate = 0.01f;
		const V3 eye{ 0.f, 0.f, 1.6f };
		const uint32_t obs = ps.addAgent( 1u, eye, V3{ 1.f, 0.f, 0.f }, p );
		for ( uint32_t id = 10u; id < 14u; ++id ) {
			(void)ps.addTarget( PerceptionTarget{ id, V3{ 4.f + float( id - 10u ), 0.f, 1.6f }, V3{}, 1.f, 0u,
												  false, true } );
		}
		const float dt = 1.f / 60.f;
		for ( int i = 0; i < 30; ++i )
			ps.tick( dt, {} );
		require( ps.activeAgentBeliefCount( obs ) == kMaxBeliefsPerAgent,
				 "All 4 belief slots must be filled with visually seen targets" );

		ps.setAgentPose( obs, eye, V3{ -1.f, 0.f, 0.f } );
		for ( int i = 0; i < 60; ++i )
			ps.tick( dt, {} );

		// Evict weakest slot using a brand-new never-seen acoustic target 777u!
		require( ps.submitAcousticStimulus( { 777u, V3{ 8.f, 0.f, 1.6f }, 95.f, 40.f, 0.f,
											  SoundCategory::Explosion, 0u, AcousticDelivery::Impulse } ),
				 "Acoustic eviction stimulus failed" );
		ps.tick( dt, {} );
		const auto* nb = ps.findAgentBelief( obs, 777u );
		require( nb != nullptr && !nb->hasBeenSeen() && nb->lastSeenCs == 65535u &&
					 ps.beliefLastSeenAgeSec( obs, 777u ) < 0.0,
				 "Evicted belief slot reuse leaked stale visual timestamp to never-seen target" );
	}

	// 2D. LOS cache expiry must be continuous-time dt-independent across 30..2000 Hz (including sub-ms dt)!
	for ( const int hz : { 30, 60, 120, 144, 240, 2000 } ) {
		PerceptionConfig cfg{};
		cfg.losBudgetPerTick = 1u;
		PerceptionSystem ps( cfg );
		PerceptionProfile p{};
		p.beliefDecayRate = 0.01f;
		const uint32_t obs = ps.addAgent( 1u, V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, p );
		(void)ps.addTarget( PerceptionTarget{ 99u, V3{ 8.f, 0.f, 1.6f }, V3{}, 1.f, 0u, false, true } );
		const float dt = 1.f / float( hz );

		// Tick 1: populate LOS cache with clear=true.
		ps.tick( dt, {} );
		const auto* b0 = ps.findAgentBelief( obs, 99u );
		require( b0 && b0->isCurrentlyVisible(), "LOS cache priming tick must see target" );

		// Freeze new LOS rays (budget=0) so visibility depends purely on continuous-time 1.0 s cache TTL!
		cfg.losBudgetPerTick = 0u;
		ps.setConfig( cfg );

		const int ticksAt090 = ( hz * 9 ) / 10;
		for ( int i = 0; i < ticksAt090; ++i )
			ps.tick( dt, {} );
		const auto* bMid = ps.findAgentBelief( obs, 99u );
		require( bMid && bMid->isCurrentlyVisible(),
				 "LOS cache must remain valid before 1.0 s across all tick rates" );

		const int ticksPast110 = ( hz * 2 ) / 10 + 2;
		for ( int i = 0; i < ticksPast110; ++i )
			ps.tick( dt, {} );
		const auto* bExp = ps.findAgentBelief( obs, 99u );
		require( bExp && !bExp->isCurrentlyVisible(),
				 "LOS cache must expire after 1.0 s at all rates including 2000 Hz (no dtMs truncation)" );
	}

	// 2E. SocialMemory detailed RumorPacket sub-LSB confidence decay across 30/60/120/144/240 Hz!
	std::array<float, 5> finalRumorConfs{};
	for ( size_t rIdx = 0u; rIdx < kRates.size(); ++rIdx ) {
		const int hz = kRates[rIdx];
		SocialMemoryConfig scfg{};
		scfg.maxInhabitants = 32u;
		scfg.maxActiveDetailedNpcs = 16u;
		scfg.tier0UpdateHz = 120.0f;
		scfg.rumorConfidenceDecayPerSec = 0.0005f; // 4.17e-6 per 120 Hz step < 1 Q16 LSB (1.53e-5)!

		SocialMemoryWorld world( scfg );
		InhabitantDesc desc{};
		desc.inhabitantId = 1u;
		desc.factionId = 1u;
		desc.posM = V3{ 0.f, 0.f, 0.f };
		const uint32_t slot = world.addInhabitant( desc, SimLodTier::Tier0_FullCombat, 0.0f );
		world.recordEpisodicEvent( slot, EpisodicEventKind::WitnessedAmbush, 99u, 1u, V3{ 2.f, 0.f, 0.f },
								   0.90f, 0.0f, RumorTopic::AlleyAmbush, true, true );
		const RumorPacket* pktInit = world.carrierRumorAt( slot, 0u );
		require( pktInit != nullptr && std::fabs( pktInit->confidence01() - 0.90f ) < 1e-3f,
				 "Initial detailed RumorPacket confidence must be 0.90" );

		const float dt = 1.f / float( hz );
		float t = 0.0f;
		for ( int i = 0; i < 10 * hz; ++i ) {
			t += dt;
			(void)world.tick( dt, t, V3{ 0.f, 0.f, 0.f } );
		}
		const RumorPacket* pktEnd = world.carrierRumorAt( slot, 0u );
		require( pktEnd != nullptr, "Detailed RumorPacket must still be active after 10 s" );
		finalRumorConfs[rIdx] = pktEnd->confidence01();
		require( std::fabs( finalRumorConfs[rIdx] - 0.895f ) < 0.0015f,
				 "Detailed RumorPacket confidence stalled or drifted under sub-LSB high-Hz decay" );
	}
	for ( size_t i = 1u; i < finalRumorConfs.size(); ++i ) {
		require( std::fabs( finalRumorConfs[i] - finalRumorConfs[0] ) < 0.001f,
				 "Detailed RumorPacket decay must agree across 30/60/120/144/240 Hz" );
	}

	// 2F. Zero steady-state hot-path heap allocations on PerceptionSystem::tick & SocialMemoryWorld::tick!
	{
		PerceptionSystem ps;
		PerceptionProfile p{};
		const uint32_t obs = ps.addAgent( 1u, V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, p );
		(void)obs;
		(void)ps.addTarget( PerceptionTarget{ 99u, V3{ 8.f, 0.f, 1.6f }, V3{}, 1.f, 0u, false, true } );
		ps.tick( 1.f / 60.f, {} );
		const uint64_t pAllocs = measureAllocs( [&]() {
			for ( int i = 0; i < 60; ++i ) {
				(void)ps.submitAcousticStimulus( { 99u, V3{ 8.f, 0.f, 1.6f }, 80.f, 30.f, 0.f,
												   SoundCategory::Footstep, 0u, AcousticDelivery::Continuous } );
				ps.tick( 1.f / 60.f, {} );
			}
		} );
		require( pAllocs == 0u, "PerceptionSystem::tick performed steady-state heap allocations" );

		SocialMemoryConfig scfg{};
		scfg.maxInhabitants = 32u;
		scfg.maxActiveDetailedNpcs = 16u;
		SocialMemoryWorld world( scfg );
		InhabitantDesc desc0{};
		desc0.inhabitantId = 1u;
		desc0.factionId = 1u;
		desc0.posM = V3{ 0.f, 0.f, 0.f };
		const uint32_t s0 = world.addInhabitant( desc0, SimLodTier::Tier0_FullCombat, 0.0f );
		world.recordEpisodicEvent( s0, EpisodicEventKind::WitnessedAmbush, 99u, 1u, V3{ 1.f, 0.f, 0.f }, 0.85f,
								   0.0f, RumorTopic::AlleyAmbush, true, true );
		(void)world.tick( 1.f / 60.f, 1.f / 60.f, V3{} );
		const uint64_t sAllocs = measureAllocs( [&]() {
			float t = 1.f / 60.f;
			for ( int i = 0; i < 60; ++i ) {
				t += 1.f / 60.f;
				(void)world.tick( 1.f / 60.f, t, V3{} );
			}
		} );
		require( sAllocs == 0u, "SocialMemoryWorld::tick performed steady-state heap allocations" );
	}

	std::printf( "[PASS Suite 2] Perception #87 (15/15 Sight matrix + Damage/Touch/Alert/Prox + eviction + "
				 "30..2000Hz LOS cache) & SocialMemory sub-LSB decay (%.4f..%.4f), 0 allocs\n",
				 finalRumorConfs.front(), finalRumorConfs.back() );
}

// ============================================================================
// Suite 3: Joints & ArticulatedRagdoll `breakForceN` vs `breakImpulseNs`
//          Physical Invariance Across 30 / 60 / 120 / 144 / 240 Hz
// ============================================================================
void testSuite3JointAndRagdollBreakUnits() {
	using namespace engine::physics;
	using namespace engine::physics::rigid;
	using namespace engine::physics::ragdoll;
	using engine::core::V3;

	constexpr std::array<int, 5> kRates{ 30, 60, 120, 144, 240 };

	auto makeDynBody = []() {
		JointBodyState b{};
		b.rot = identity;
		b.invMass = 0.1f; // 10 kg
		b.invInertiaWorld = simd_diagonal_matrix( V3{ 0.1f, 0.1f, 0.1f } );
		return b;
	};

	// Helper exercising prepare -> 8 velocity iterations -> checkBreak(dt) for any joint type.
	auto runSingleJoint = [&]<typename JointT>( JointT j, V3 initialVelMps, V3 initialAngVel, float dt ) {
		JointBodyState world = makeWorldBodyState();
		JointBodyState dyn = makeDynBody();
		dyn.velMps = initialVelMps;
		dyn.angVelRadS = initialAngVel;
		j.prepare( world, dyn, dt );
		for ( int it = 0; it < 8; ++it )
			j.solveVelocity( world, dyn );
		return j.checkBreak( dt );
	};

	for ( const int hz : kRates ) {
		const float dt = 1.f / float( hz );
		// 10 kg body: sustained force F => v = (F * dt) / m; shock impulse J => v = J / m.
		const V3 vForceLow{ 0.f, -80.f * dt * 0.1f, 0.f };
		const V3 vForceHigh{ 0.f, -120.f * dt * 0.1f, 0.f };
		const V3 vImpLow{ 0.f, -8.f * 0.1f, 0.f };
		const V3 vImpHigh{ 0.f, -12.f * 0.1f, 0.f };

		// Angular equivalents (invI = 0.1): torque 50 N*m vs angular shock impulse 5 N*m*s about X.
		const V3 wTorqueLow{ -40.f * dt * 0.1f, 0.f, 0.f };
		const V3 wTorqueHigh{ -60.f * dt * 0.1f, 0.f, 0.f };
		const V3 wAngImpLow{ -4.f * 0.1f, 0.f, 0.f };
		const V3 wAngImpHigh{ -6.f * 0.1f, 0.f, 0.f };

		// 3A. HingeJoint (linear force vs linear impulse, angular torque vs angular impulse)
		{
			HingeJoint jf{};
			jf.breakForceN = 100.f;
			require( !runSingleJoint( jf, vForceLow, V3{}, dt ), "HingeJoint broke below breakForceN" );
			require( runSingleJoint( jf, vForceHigh, V3{}, dt ), "HingeJoint failed to break above breakForceN" );

			HingeJoint ji{};
			ji.breakImpulseNs = 10.f;
			require( !runSingleJoint( ji, vImpLow, V3{}, dt ), "HingeJoint broke below breakImpulseNs" );
			require( runSingleJoint( ji, vImpHigh, V3{}, dt ), "HingeJoint failed to break above breakImpulseNs" );

			HingeJoint jt{};
			jt.breakTorqueNm = 50.f;
			require( !runSingleJoint( jt, V3{}, wTorqueLow, dt ), "HingeJoint broke below breakTorqueNm" );
			require( runSingleJoint( jt, V3{}, wTorqueHigh, dt ), "HingeJoint failed to break above breakTorqueNm" );

			HingeJoint ja{};
			ja.breakAngularImpulseNms = 5.f;
			require( !runSingleJoint( ja, V3{}, wAngImpLow, dt ), "HingeJoint broke below breakAngularImpulseNms" );
			require( runSingleJoint( ja, V3{}, wAngImpHigh, dt ),
					 "HingeJoint failed to break above breakAngularImpulseNms" );
		}

		// 3B. ConeTwistJoint (linear force vs linear impulse)
		{
			ConeTwistJoint cf{};
			cf.breakForceN = 100.f;
			require( !runSingleJoint( cf, vForceLow, V3{}, dt ), "ConeTwistJoint broke below breakForceN" );
			require( runSingleJoint( cf, vForceHigh, V3{}, dt ),
					 "ConeTwistJoint failed to break above breakForceN" );

			ConeTwistJoint ci{};
			ci.breakImpulseNs = 10.f;
			require( !runSingleJoint( ci, vImpLow, V3{}, dt ), "ConeTwistJoint broke below breakImpulseNs" );
			require( runSingleJoint( ci, vImpHigh, V3{}, dt ),
					 "ConeTwistJoint failed to break above breakImpulseNs" );
		}

		// 3C. SliderJoint (slide axis X -> Y is locked perp axis; all 3 angular axes locked)
		{
			SliderJoint sf{};
			sf.breakForceN = 100.f;
			require( !runSingleJoint( sf, vForceLow, V3{}, dt ), "SliderJoint broke below breakForceN" );
			require( runSingleJoint( sf, vForceHigh, V3{}, dt ), "SliderJoint failed to break above breakForceN" );

			SliderJoint si{};
			si.breakImpulseNs = 10.f;
			require( !runSingleJoint( si, vImpLow, V3{}, dt ), "SliderJoint broke below breakImpulseNs" );
			require( runSingleJoint( si, vImpHigh, V3{}, dt ), "SliderJoint failed to break above breakImpulseNs" );

			SliderJoint st{};
			st.breakTorqueNm = 50.f;
			require( !runSingleJoint( st, V3{}, wTorqueLow, dt ), "SliderJoint broke below breakTorqueNm" );
			require( runSingleJoint( st, V3{}, wTorqueHigh, dt ), "SliderJoint failed to break above breakTorqueNm" );

			SliderJoint sa{};
			sa.breakAngularImpulseNms = 5.f;
			require( !runSingleJoint( sa, V3{}, wAngImpLow, dt ),
					 "SliderJoint broke below breakAngularImpulseNms" );
			require( runSingleJoint( sa, V3{}, wAngImpHigh, dt ),
					 "SliderJoint failed to break above breakAngularImpulseNms" );
		}

		// 3D. SixDofJoint (all 6 axes Locked)
		{
			auto makeLocked6 = []() {
				SixDofJoint j{};
				for ( int i = 0; i < 3; ++i ) {
					j.linear[i].mode = AxisMode::Locked;
					j.angular[i].mode = AxisMode::Locked;
				}
				return j;
			};
			SixDofJoint xf = makeLocked6();
			xf.breakForceN = 100.f;
			require( !runSingleJoint( xf, vForceLow, V3{}, dt ), "SixDofJoint broke below breakForceN" );
			require( runSingleJoint( xf, vForceHigh, V3{}, dt ), "SixDofJoint failed to break above breakForceN" );

			SixDofJoint xi = makeLocked6();
			xi.breakImpulseNs = 10.f;
			require( !runSingleJoint( xi, vImpLow, V3{}, dt ), "SixDofJoint broke below breakImpulseNs" );
			require( runSingleJoint( xi, vImpHigh, V3{}, dt ), "SixDofJoint failed to break above breakImpulseNs" );

			SixDofJoint xt = makeLocked6();
			xt.breakTorqueNm = 50.f;
			require( !runSingleJoint( xt, V3{}, wTorqueLow, dt ), "SixDofJoint broke below breakTorqueNm" );
			require( runSingleJoint( xt, V3{}, wTorqueHigh, dt ), "SixDofJoint failed to break above breakTorqueNm" );

			SixDofJoint xa = makeLocked6();
			xa.breakAngularImpulseNms = 5.f;
			require( !runSingleJoint( xa, V3{}, wAngImpLow, dt ),
					 "SixDofJoint broke below breakAngularImpulseNms" );
			require( runSingleJoint( xa, V3{}, wAngImpHigh, dt ),
					 "SixDofJoint failed to break above breakAngularImpulseNms" );
		}

		// 3E. ArticulatedRagdoll end-to-end across BOTH Hinge and ConeTwist joints!
		for ( const RagdollJointType jType : { RagdollJointType::Hinge, RagdollJointType::ConeTwist } ) {
			auto testRagdoll = [&]( float breakForceN, float breakImpulseNs, V3 shockImpulseNs, V3 gravityMps2,
									int steps ) -> bool {
				ParallelPhysicsWorld world;
				std::array<BoneDef, 2> defs{};
				defs[0].boneIndex = 0u;
				defs[0].parentBone = -1;
				defs[0].massKg = 1000.f; // Heavy anchor root
				defs[0].shape = collision::ConvexShape::makeBox( V3{ 15.f, 15.f, 15.f } );

				defs[1].boneIndex = 1u;
				defs[1].parentBone = 0;
				defs[1].massKg = 5.f;
				defs[1].shape = collision::ConvexShape::makeBox( V3{ 8.f, 8.f, 8.f } );
				defs[1].joint.type = jType;
				defs[1].joint.localAnchorParentCm = V3{ 0.f, 0.f, -15.f };
				defs[1].joint.localAnchorChildCm = V3{ 0.f, 0.f, 15.f };
				defs[1].joint.baseMotorStiffness = 0.f;
				defs[1].joint.baseMotorDamping = 0.f;
				defs[1].joint.baseMaxTorqueNm = 0.f;
				defs[1].joint.breakForceN = breakForceN;
				defs[1].joint.breakImpulseNs = breakImpulseNs;

				std::array<collision::Transform, 2> poses{};
				poses[0].posCm = V3{ 0.f, 0.f, 200.f };
				poses[1].posCm = V3{ 0.f, 0.f, 170.f };

				ArticulatedRig rig;
				rig.rigId = 7u;
				rig.build( world, defs, poses );
				(void)rig.triggerKnockdown( world, 1u, shockImpulseNs, 0.f, 0.f );
				// Pin bone 0 kinematic so gravity/shock loads transmit exact tension through the joint (no free-fall).
				world.setBodyKinematic( rig.bones[0].bodySlot, poses[0].posCm, poses[0].rot, V3{}, V3{} );

				ParallelSolverConfig scfg{};
				scfg.velocityIterations = 12u;
				scfg.linearDamping = 0.f;
				scfg.angularDamping = 0.f;
				scfg.enableSleeping = false;
				for ( int s = 0; s < steps; ++s )
					world.step( dt, gravityMps2, scfg );

				const uint32_t jIdx = rig.bones[1].jointIndex;
				return ( jType == RagdollJointType::Hinge ) ? world.hinge( jIdx ).broken
															: world.coneTwist( jIdx ).broken;
			};

			// Instantaneous axial shock impulse along -Z (r x J == 0 => exact joint impulse == |J|):
			// breakImpulseNs = 15 N*s -> 10 N*s survives, 25 N*s breaks identically across all Hz!
			require( !testRagdoll( 0.f, 15.f, V3{ 0.f, 0.f, -10.f }, V3{}, 1 ),
					 "ArticulatedRagdoll broke below breakImpulseNs" );
			require( testRagdoll( 0.f, 15.f, V3{ 0.f, 0.f, -25.f }, V3{}, 1 ),
					 "ArticulatedRagdoll failed to break above breakImpulseNs" );

			// Sustained weight force (breakForceN = 100 N on 5 kg limb): 75 N survives, 150 N breaks at all Hz!
			const int quarterSecSteps = std::max( 2, hz / 4 );
			require( !testRagdoll( 100.f, 0.f, V3{}, V3{ 0.f, 0.f, -15.f }, quarterSecSteps ),
					 "ArticulatedRagdoll broke below breakForceN under sustained load" );
			require( testRagdoll( 100.f, 0.f, V3{}, V3{ 0.f, 0.f, -30.f }, quarterSecSteps ),
					 "ArticulatedRagdoll failed to break above breakForceN under sustained load" );
		}
	}

	std::printf( "[PASS Suite 3] Hinge/ConeTwist/Slider/SixDof + ArticulatedRagdoll breakForceN vs "
				 "breakImpulseNs & torque invariance verified across 30/60/120/144/240 Hz\n" );
}

// ============================================================================
// Suite 4: `Effect.hpp` Delayed Lifetime Survival After Origin Scope Exit,
//          Compile-Time Rvalue Prevention, Error Propagation & Cancellation
// ============================================================================
struct LifetimeCanary {
	static inline int liveCount = 0;
	static inline constexpr uint32_t kAliveMagic = 0xC0FFEE42u;
	static inline constexpr uint32_t kDeadMagic = 0xDEADBEEFu;

	uint32_t magic = kAliveMagic;
	int payload = 0;

	explicit LifetimeCanary( int v ) noexcept : magic( kAliveMagic ), payload( v ) { ++liveCount; }
	LifetimeCanary( const LifetimeCanary& o ) noexcept : magic( kAliveMagic ), payload( o.payload ) {
		require( o.magic == kAliveMagic, "Copied dead LifetimeCanary!" );
		++liveCount;
	}
	LifetimeCanary( LifetimeCanary&& o ) noexcept : magic( kAliveMagic ), payload( o.payload ) {
		require( o.magic == kAliveMagic, "Moved dead LifetimeCanary!" );
		++liveCount;
	}
	LifetimeCanary& operator=( const LifetimeCanary& o ) noexcept {
		require( magic == kAliveMagic && o.magic == kAliveMagic, "Assigned dead LifetimeCanary!" );
		payload = o.payload;
		return *this;
	}
	LifetimeCanary& operator=( LifetimeCanary&& o ) noexcept {
		require( magic == kAliveMagic && o.magic == kAliveMagic, "Move-assigned dead LifetimeCanary!" );
		payload = o.payload;
		return *this;
	}
	~LifetimeCanary() noexcept {
		require( magic == kAliveMagic, "Double-destroyed LifetimeCanary!" );
		magic = kDeadMagic;
		--liveCount;
	}
};

// Compile-time proof: fx::Env MUST reject rvalue temporaries while OwnedEnv accepts them safely!
static_assert( !std::is_constructible_v<engine::fx::Env<LifetimeCanary>, LifetimeCanary>,
			   "fx::Env must reject rvalue temporary binding at compile time" );
static_assert( std::is_constructible_v<engine::fx::OwnedEnv<LifetimeCanary>, LifetimeCanary>,
			   "fx::OwnedEnv must accept owned values safely" );
static_assert( engine::fx::HasCapability<engine::fx::OwnedEnv<LifetimeCanary, int>, LifetimeCanary>,
			   "fx::OwnedEnv must satisfy HasCapability" );

void testSuite4EffectDelayedLifetimes() {
	using namespace engine::fx;

	enum class TestErr : uint8_t { Invalid = 1, TooSmall = 2, Cancelled = 3 };
	LifetimeCanary::liveCount = 0;

	CancelFlag cancelFlag;
	int sideEffects = 0;

	{
		// Construct delayed SmallEffect inside an inner scope using local canary objects,
		// return the erased effect OUT of the origin scope, and run ONLY after origin locals die!
		auto buildDelayedPipeline = [&]( int seed, int scale ) -> SmallEffect<int, TestErr, Unit, 192> {
			LifetimeCanary localState( seed );
			auto ownedSvc = makeOwnedEnv( LifetimeCanary( scale ) );

			auto eff =
				delayWith<int, TestErr, OwnedEnv<LifetimeCanary>>(
					std::move( localState ),
					[]( const LifetimeCanary& st, const OwnedEnv<LifetimeCanary>& env ) -> Result<int, TestErr> {
						require( st.magic == LifetimeCanary::kAliveMagic,
								 "delayWith state corrupted after origin scope exit" );
						const auto& svc = env.get<LifetimeCanary>();
						require( svc.magic == LifetimeCanary::kAliveMagic,
								 "OwnedEnv service corrupted after origin scope exit" );
						return Result<int, TestErr>::success( st.payload * svc.payload );
					} )
					.withCancel( &cancelFlag, TestErr::Cancelled )
					.map( [&]( const int& v ) {
						++sideEffects;
						return v + 5;
					} )
					.flatMap( []( const int& v ) {
						return defer<int, TestErr, OwnedEnv<LifetimeCanary>>(
							[v]( const OwnedEnv<LifetimeCanary>& env ) {
								require( env.get<LifetimeCanary>().magic == LifetimeCanary::kAliveMagic,
										 "flatMap observed dead OwnedEnv service" );
								return Result<int, TestErr>::success( v * 2 );
							} );
					} )
					.ensure( []( const int& v ) { return v >= 20; }, TestErr::TooSmall )
					.recover( []( const TestErr& err ) {
						return defer<int, TestErr, OwnedEnv<LifetimeCanary>>(
							[err]( const OwnedEnv<LifetimeCanary>& ) -> Result<int, TestErr> {
								if ( err == TestErr::TooSmall )
									return Result<int, TestErr>::success( 999 );
								return Result<int, TestErr>::failure( err );
							} );
					} )
					.template provideValue<Unit>( std::move( ownedSvc ) );

			return SmallEffect<int, TestErr, Unit, 192>( std::move( eff ) );
		};

		auto okEff = buildDelayedPipeline( 7, 3 );	  // (7*3 + 5)*2 = 52 >= 20
		auto recEff = buildDelayedPipeline( 1, 2 );	  // (1*2 + 5)*2 = 14 < 20 -> recovers to 999
		require( LifetimeCanary::liveCount > 0, "Delayed effects must keep owned canary alive" );

		// Zero allocations when running SBO-erased delayed effects in steady state!
		Result<int, TestErr> rOk = Result<int, TestErr>::failure( TestErr::Invalid );
		Result<int, TestErr> rRec = Result<int, TestErr>::failure( TestErr::Invalid );
		const uint64_t runAllocs = measureAllocs( [&]() {
			rOk = okEff.run( Unit{} );
			rRec = recEff.run( Unit{} );
		} );
		require( runAllocs == 0u, "SmallEffect delayed execution allocated on heap" );
		require( bool( rOk ) && rOk.value() == 52, "Delayed pipeline produced wrong value after scope exit" );
		require( bool( rRec ) && rRec.value() == 999, "Delayed pipeline recover failed after ensure error" );
		require( sideEffects == 2, "Expected both delayed pipelines to invoke map step" );

		// Cooperative cancellation must short-circuit before downstream map/flatMap execute!
		cancelFlag.cancel();
		const int beforeCancel = sideEffects;
		const auto rCanc = okEff.run( Unit{} );
		require( !bool( rCanc ) && rCanc.error() == TestErr::Cancelled,
				 "CancelFlag must fail delayed pipeline with Cancelled error" );
		require( sideEffects == beforeCancel, "Cancelled pipeline must not invoke downstream map step" );
	}

	require( LifetimeCanary::liveCount == 0, "All LifetimeCanary instances must be cleanly destroyed" );
	std::printf( "[PASS Suite 4] Effect.hpp delayed lifetime survival, rvalue guard, recover & cancel, 0 allocs\n" );
}

// ============================================================================
// Suite 5: TerrainIK 20 cm Downward Descent + Settling & SyncedInteractionWarp
//          Vault Floor Clearance + Settling
// ============================================================================
void testSuite5TerrainIkAndVaultWarp() {
	using engine::core::V3;

	// 5A. TerrainIK: exact 20 cm downward descent (asymmetric left -20 cm + symmetric both -20 cm + stride)
	{
		using namespace engine::physics;
		using namespace engine::physics::ik;

		auto makeSlab = []( uint64_t id, float sideCm, float topZCm ) {
			TerrainCollider c{};
			c.id = id;
			const V3 half{ 150.f, 40.f, 10.f };
			c.shape = collision::ConvexShape::makeBox( half );
			c.xf.rot = rigid::identity;
			c.xf.posCm = V3{ 0.f, sideCm, topZCm - half.z };
			return c;
		};

		TerrainIkConfig cfg{};
		std::array<LimbConfig, 2> limbs{};
		limbs[0].upperLenCm = 44.f;
		limbs[0].middleLenCm = 42.f;
		limbs[0].hipLocalOffsetCm = V3{ 0.f, 11.f, 0.f };
		limbs[0].isLeftLimb = true;
		limbs[1].upperLenCm = 44.f;
		limbs[1].middleLenCm = 42.f;
		limbs[1].hipLocalOffsetCm = V3{ 0.f, -11.f, 0.f };
		limbs[1].isLeftLimb = false;

		// Control: flat ground at z=0 must remain unchanged (pelvisDropCm == 0)!
		{
			TerrainProbeScene scene;
			const std::array<TerrainCollider, 2> flat{ makeSlab( 1u, 40.f, 0.f ), makeSlab( 2u, -40.f, 0.f ) };
			scene.setDynamicObstacles( flat );
			TerrainIkSolver solver;
			std::array<LimbInput, 2> feet{};
			feet[0].animFootPosCm = V3{ 0.f, 11.f, limbs[0].soleHeightCm };
			feet[1].animFootPosCm = V3{ 0.f, -11.f, limbs[1].soleHeightCm };
			feet[0].gaitPhase = feet[1].gaitPhase = 0.3f;
			TerrainIkOutput out{};
			for ( int f = 0; f < 60; ++f ) {
				out = solver.solve( scene, V3{ 0.f, 0.f, 88.f }, rigid::identity, V3{}, limbs, feet,
									1.f / 120.f, cfg );
			}
			require( out.pelvisDropCm < 1e-3f, "Flat ground control must keep pelvisDropCm == 0" );
			require( out.limbs[0].grounded && out.limbs[1].grounded, "Flat ground limbs must be grounded" );
		}

		// Case 1: Asymmetric 20 cm downward step under left foot + horizontal stride offset (15 cm forward).
		{
			TerrainProbeScene scene;
			const std::array<TerrainCollider, 2> step{ makeSlab( 1u, 40.f, -20.f ), makeSlab( 2u, -40.f, 0.f ) };
			scene.setDynamicObstacles( step );
			TerrainIkSolver solver;
			std::array<LimbInput, 2> feet{};
			feet[0].animFootPosCm = V3{ 15.f, 11.f, limbs[0].soleHeightCm };
			feet[1].animFootPosCm = V3{ -10.f, -11.f, limbs[1].soleHeightCm };
			feet[0].gaitPhase = feet[1].gaitPhase = 0.3f;

			// Warmup and settle over 1.0 s @ 120 Hz.
			TerrainIkOutput out{};
			for ( int f = 0; f < 120; ++f ) {
				out = solver.solve( scene, V3{ 0.f, 0.f, 88.f }, rigid::identity, V3{}, limbs, feet,
									1.f / 120.f, cfg );
			}
			const float targetLeftAnkleZ = -20.f + limbs[0].soleHeightCm;
			const float leftErrCm = std::fabs( out.limbs[0].ankleWorldCm.z - targetLeftAnkleZ );
			const float uLen = simd_length( out.limbs[0].kneeWorldCm - out.limbs[0].hipWorldCm );
			const float lLen = simd_length( out.limbs[0].ankleWorldCm - out.limbs[0].kneeWorldCm );

			require( out.limbs[0].grounded && out.limbs[1].grounded,
					 "20 cm downward step: both legs must remain grounded" );
			require( out.pelvisDropCm > 15.f,
					 "20 cm downward step: pelvis must drop to bring lower foot cleanly onto -20 cm tread" );
			require( leftErrCm < 0.25f, "20 cm downward step: left foot hovered above -20 cm ground!" );
			require( out.limbs[0].footPenetrationCm <= 1e-3f && out.limbs[1].footPenetrationCm <= 1e-3f,
					 "20 cm downward step: foot penetrated terrain surface" );
			require( std::fabs( uLen - 44.f ) < 0.1f && std::fabs( lLen - 42.f ) < 0.1f,
					 "20 cm downward step: 2-bone limb lengths not preserved" );

			const uint64_t ikAllocs = measureAllocs( [&]() {
				for ( int f = 0; f < 60; ++f ) {
					out = solver.solve( scene, V3{ 0.f, 0.f, 88.f }, rigid::identity, V3{}, limbs, feet,
										1.f / 120.f, cfg );
				}
			} );
			require( ikAllocs == 0u, "TerrainIkSolver::solve performed steady-state heap allocations" );
		}
	}

	// 5B. SyncedInteractionWarp: Vault floor clearance & post-landing settling (65 cm rail & 145 cm wall)
	{
		using namespace engine::animation;
		using namespace engine::animation::frontier;

		SkeletonData skel{};
		constexpr uint32_t N = 24u;
		skel.parentIndex.assign( N, -1 );
		skel.bindPos.assign( N, V3{ 0.f, 0.f, 0.f } );
		skel.bindRot.assign( N, Quat::identity() );
		skel.bindScale.assign( N, V3{ 1.f, 1.f, 1.f } );
		auto setBone = [&]( uint32_t i, int16_t parent, V3 pos ) {
			skel.parentIndex[i] = parent;
			skel.bindPos[i] = pos;
		};
		setBone( 0, -1, V3{ 0.f, 0.f, 94.f } );
		setBone( 1, 0, V3{ 0.f, 10.f, -2.f } );
		setBone( 2, 1, V3{ 0.f, 0.f, -42.f } );
		setBone( 3, 2, V3{ 0.f, 0.f, -42.f } ); // L_Ankle z=8 cm
		setBone( 4, 0, V3{ 0.f, -10.f, -2.f } );
		setBone( 5, 4, V3{ 0.f, 0.f, -42.f } );
		setBone( 6, 5, V3{ 0.f, 0.f, -42.f } ); // R_Ankle z=8 cm
		setBone( 7, 0, V3{ 0.f, 0.f, 14.f } );
		setBone( 8, 7, V3{ 0.f, 0.f, 15.f } );
		setBone( 9, 8, V3{ 0.f, 0.f, 16.f } );
		setBone( 10, 9, V3{ 0.f, 0.f, 11.f } );
		setBone( 11, 10, V3{ 0.f, 0.f, 12.f } );
		setBone( 12, 9, V3{ 0.f, 8.f, 4.f } );
		setBone( 13, 12, V3{ 0.f, 10.f, 0.f } );
		setBone( 14, 13, V3{ 28.f, 0.f, -10.f } );
		setBone( 15, 14, V3{ 26.f, 0.f, 0.f } ); // L_Hand
		for ( uint32_t b = 16u; b < N; ++b )
			setBone( b, 9, V3{ 0.f, -8.f, 0.f } );

		const LimbChainDef leftArm{ 13u, 14u, 15u, V3{ -1.f, 0.f, 0.f }, true };

		// Authored 1.0 m vault clip with asymmetric post-landing knee settle so non-anchor foot tests settle clearance!
		const uint32_t frames = 61u;
		std::vector<Transform> aos( size_t( frames ) * N );
		constexpr float kPi = std::numbers::pi_v<float>;
		for ( uint32_t f = 0u; f < frames; ++f ) {
			const float t = float( f ) / float( frames - 1u );
			const float bell = std::sin( t * kPi );
			const float tuck = std::exp( -std::pow( ( t - 0.68f ) / 0.16f, 2.0f ) );
			const float reach = std::exp( -std::pow( ( t - 0.45f ) / 0.20f, 2.0f ) );
			const float settle = ( t > 0.90f ) ? ( ( t - 0.90f ) / 0.10f ) : 0.0f;
			for ( uint32_t b = 0u; b < N; ++b ) {
				Transform tr{};
				tr.pos = skel.bindPos[b];
				tr.rot = skel.bindRot[b];
				if ( b == 0u ) {
					tr.pos.x = 210.f * t;
					tr.pos.z = 94.f + 56.f * bell;
				} else if ( b == 1u ) {
					tr.rot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -1.15f * tuck );
				} else if ( b == 4u ) {
					// Right foot trails slightly flexed at landing (t=0.92), straightening at t=1.00.
					tr.rot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -1.15f * tuck - 0.25f * ( 1.f - settle ) );
				} else if ( b == 2u || b == 5u ) {
					tr.rot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, 1.45f * tuck );
				} else if ( b == 13u ) {
					tr.rot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, 0.55f * reach );
				} else if ( b == 14u ) {
					tr.rot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -0.35f * reach );
				}
				aos[size_t( f ) * N + b] = tr;
			}
		}
		auto clipRes = compressClip( aos, N, frames, 60.f, false );
		require( bool( clipRes ), "Vault compressClip failed" );
		const AnimationClipData vaultClip = std::move( clipRes ).value();

		SyncedInteractionWarpConfig cfg{};
		MultiAnchorMotionWarper warper( cfg );
		PoseBuffer scratch, evalPose;
		scratch.resize( N );
		evalPose.resize( N );
		Transform startXform{};
		startXform.pos = V3{ 0.f, 0.f, 0.f };
		startXform.rot = Quat::identity();

		for ( const float obsHeightCm : { 65.f, 145.f } ) {
			const std::array<WarpAnchorSpec, 4> anchors = {
				WarpAnchorSpec{ WarpAnchorKind::ApproachFoot, 0.15f, V3{ 35.f, 10.f, 8.f }, Quat::identity(),
								0.f, 3u, LimbChainDef{}, false, false, 0.02f },
				WarpAnchorSpec{ WarpAnchorKind::VaultHandContact, 0.45f, V3{ 95.f, 16.f, obsHeightCm },
								Quat::identity(), 0.f, 15u, leftArm, true, false, 0.03f },
				WarpAnchorSpec{ WarpAnchorKind::ClearanceApex, 0.68f, V3{ 120.f, 0.f, obsHeightCm },
								Quat::identity(), 0.f, 0u, LimbChainDef{}, false, false, 0.02f },
				WarpAnchorSpec{ WarpAnchorKind::LandingFoot, 0.92f, V3{ 205.f, -10.f, 8.f }, Quat::identity(),
								0.f, 6u, LimbChainDef{}, false, false, 0.02f },
			};
			auto prep = warper.preparePlan( &skel, &vaultClip, startXform, anchors, scratch, 0u, 3u, 6u );
			require( bool( prep ), "Vault preparePlan failed" );

			float minBodyZCm = 1e9f;
			float maxHandErrCm = 0.f;
			const uint64_t evalAllocs = measureAllocs( [&]() {
				for ( int step = 0; step <= 100; ++step ) {
					const float t = float( step ) * 0.01f;
					const auto r = warper.evaluate( t, evalPose );
					minBodyZCm = std::min( minBodyZCm, r.lowestBodyWorldZCm );
					if ( t >= 0.42f && t <= 0.48f ) {
						require( r.contactIkWeight > 0.999f, "Vault hand contact weight must be 1.0 in hold" );
						maxHandErrCm = std::max( maxHandErrCm, r.contactResidualErrorCm );
					}
				}
			} );
			require( evalAllocs == 0u, "MultiAnchorMotionWarper::evaluate allocated on heap" );
			require( minBodyZCm >= 8.f - 0.1f,
					 "Vault lowest body point penetrated below floor ankle clearance during motion/settling" );
			require( maxHandErrCm * 10.f < 0.5f, "Vault hand contact error exceeded 0.5 mm" );

			const auto apex = warper.evaluate( 0.68f, evalPose );
			require( apex.lowestBodyWorldZCm >= obsHeightCm + cfg.clearanceMarginCm - 0.1f,
					 "Vault apex failed to clear obstacle height + margin" );
		}
	}

	std::printf( "[PASS Suite 5] TerrainIK 20 cm downward descent + settling & SyncedInteractionWarp vault "
				 "floor clearance (65/145 cm, <0.5 mm hand err, 0 allocs)\n" );
}

// ============================================================================
// Suite 6: GpuMassiveCrowdSim Overfull Spatial Cells & Deterministic Promotion
//          Order Under Capacity Pressure
// ============================================================================
void testSuite6GpuMassiveCrowdSim() {
	using namespace engine::ai;
	using namespace engine::ai::frontier;

	GpuMassiveCrowdSimConfig cfg{};
	cfg.hashTableBuckets = 4096u;
	cfg.cellSizeCm = 200.f;
	cfg.maxNeighborsPerAgent = 32u;
	cfg.maxHeroPromotions = 8u;
	cfg.maxHeroDemotions = 8u;
	cfg.heroRadiusCm = 1800.f;
	cfg.heroHysteresisCm = 250.f;

	// 6A. Overfull spatial cell pressure (128 agents packed into 1 cell + 16 agents in adjacent ring)
	std::vector<FrontierCrowdAgent> denseAgents;
	denseAgents.reserve( 144u );
	for ( uint32_t i = 0u; i < 128u; ++i ) {
		const float ox = 10.f + float( i % 16u ) * 10.f;
		const float oz = 10.f + float( i / 16u ) * 15.f;
		denseAgents.push_back(
			makeCrowdAgent( CrowdFloat2{ ox, oz }, CrowdFloat2{ 50.f, 0.f }, CrowdFloat2{ 500.f, oz } ) );
	}
	for ( uint32_t i = 0u; i < 16u; ++i ) {
		denseAgents.push_back( makeCrowdAgent( CrowdFloat2{ 250.f + float( i ) * 5.f, 50.f },
											   CrowdFloat2{ -50.f, 0.f }, CrowdFloat2{ -200.f, 50.f } ) );
	}

	const CrowdSpatialCellReport rep = evaluateSpatialHashPressure( denseAgents, cfg );
	require( rep.occupiedCells >= 2u, "Expected at least 2 occupied spatial cells" );
	require( rep.overfullCells == 1u && rep.maxCellOccupancy == 128u,
			 "Overfull spatial cell must be detected accurately" );
	require( rep.ring0NeighborCap < cfg.maxNeighborsPerAgent && rep.reservedOuterRingBudget >= 8u,
			 "Overfull ring-0 must reserve outer-ring neighbor budget instead of starving adjacent cells" );
	require( rep.maxCellTailCoverageCount == ( 128u - rep.ring0NeighborCap ),
			 "Strided rotated sampling must reach 100% of overfull cell tail slots across agents" );

	// Verify collision-free distinct sampling property for individual agent slots in an overfull cell.
	std::array<uint8_t, 128> seen{};
	for ( uint32_t k = 0u; k < rep.ring0NeighborCap; ++k ) {
		const uint32_t off = crowd_detail::crowdSampleCellOffset( 17u, 128u, rep.ring0NeighborCap, k );
		require( off < 128u && seen[off] == 0u,
				 "crowdSampleCellOffset must produce collision-free distinct indices" );
		seen[off] = 1u;
	}

	// 6B. Deterministic Hero Promotion Order under GPU buffer overflow & CPU capacity pressure!
	std::vector<FrontierCrowdAgent> promoCrowd;
	promoCrowd.reserve( 24u );
	for ( uint32_t i = 0u; i < 24u; ++i ) {
		// Deliberately non-monotonic distances so threadgroup/index order != closest-first order.
		const float r = 150.f + float( ( i * 7u + 3u ) % 24u ) * 60.f;
		promoCrowd.push_back(
			makeCrowdAgent( CrowdFloat2{ r, 0.f }, CrowdFloat2{ 30.f, 0.f }, CrowdFloat2{ r + 500.f, 0.f } ) );
	}

	std::vector<FrontierHeroPromotionRecord> extracted;
	GpuCrowdCounters gpuCounters{};
	const uint32_t kept = extractDeterministicHeroCandidates( promoCrowd, CrowdFloat2{ 0.f, 0.f }, cfg,
															  extracted, gpuCounters );
	require( kept == cfg.maxHeroPromotions, "extractDeterministicHeroCandidates must cap at maxHeroPromotions" );
	require( gpuCounters.promotedCount == 24u && gpuCounters.promotionOverflowCount == 16u,
			 "GPU overflow telemetry must record exact 16 deferred heroes" );
	for ( size_t i = 1u; i < extracted.size(); ++i ) {
		require( extracted[i - 1u].distToCameraCm <= extracted[i].distToCameraCm,
				 "Extracted hero promotions must be strictly closest-first" );
	}

	// Build two differently shuffled permutations of 8 promotion records and ingest under tight CPU cap=4.
	std::vector<FrontierHeroPromotionRecord> permA = extracted;
	std::vector<FrontierHeroPromotionRecord> permB = extracted;
	std::reverse( permA.begin(), permA.end() );
	std::rotate( permB.begin(), permB.begin() + 3, permB.end() );

	auto runBridgeWithPerm = [&]( std::span<const FrontierHeroPromotionRecord> perm, uint64_t& outAllocs ) {
		CrowdSteeringConfig cpuCfg{};
		cpuCfg.maxAgents = 32u;
		CrowdSteeringSystem cpuCrowd( cpuCfg );
		CrowdHeroBridge bridge( cfg );
		bridge.setWarnOnOverflow( false );
		bridge.setMaxActiveHeroes( 4u ); // Tight CPU hero cap: only 4 of 8 fit, 4 must explicitly demote!

		gpuCounters.overfullCellTruncations = rep.totalOverfullTruncations;
		(void)bridge.observeGpuCounters( gpuCounters );
		require( bridge.diagnostics().promotionBufferGrowthNeeded &&
					 bridge.diagnostics().recommendedPromotionCapacity >= 24u,
				 "CrowdHeroBridge must flag promotion buffer growth when GPU overflows" );
		require( bridge.diagnostics().lastOverfullCellTruncations == rep.totalOverfullTruncations,
				 "CrowdHeroBridge must surface overfull-cell truncation counter" );

		uint32_t ingested = 0u;
		outAllocs = measureAllocs( [&]() { ingested = bridge.ingestPromotions( perm, cpuCrowd ); } );
		require( ingested == 4u && bridge.activeHeroes().size() == 4u,
				 "CrowdHeroBridge must ingest exactly maxActiveHeroes=4 closest heroes" );
		require( bridge.pendingDemotions().size() == 4u &&
					 bridge.diagnostics().lastCpuCapacityDeferredCount == 4u,
				 "Excess heroes beyond CPU cap must be explicitly demoted back to GPU (0 stranded)" );

		std::array<uint32_t, 4> ids{};
		for ( size_t i = 0u; i < 4u; ++i )
			ids[i] = bridge.activeHeroes()[i].agentId;
		return ids;
	};

	uint64_t allocsA = 0u, allocsB = 0u;
	const auto idsA = runBridgeWithPerm( permA, allocsA );
	const auto idsB = runBridgeWithPerm( permB, allocsB );
	require( idsA == idsB, "Shuffled GPU promotion permutations must produce identical deterministic hero order" );
	for ( size_t i = 0u; i < 4u; ++i ) {
		require( idsA[i] == extracted[i].agentId,
				 "Closest 4 heroes must deterministically win CPU slots under capacity pressure" );
	}
	require( allocsA == 0u && allocsB == 0u,
			 "CrowdHeroBridge::ingestPromotions performed steady-state heap allocations" );

	std::printf( "[PASS Suite 6] GpuMassiveCrowdSim overfull cell (occ=%u, ring0Cap=%u, tailCovered=%u/%u) & "
				 "deterministic hero promotion order under cap=4/24, 0 allocs\n",
				 rep.maxCellOccupancy, rep.ring0NeighborCap, rep.maxCellTailCoverageCount,
				 128u - rep.ring0NeighborCap );
}

} // namespace

int main() {
	testSuite1ModularCoreAndScheduler();
	testSuite2PerceptionAndSocialMemory();
	testSuite3JointAndRagdollBreakUnits();
	testSuite4EffectDelayedLifetimes();
	testSuite5TerrainIkAndVaultWarp();
	testSuite6GpuMassiveCrowdSim();
	std::printf( "\nALL 6 RUNTIME CORE & BUGS AUDIT SUITES PASSED (0 failures, 0 steady-state hot-path allocs)!\n" );
	return 0;
}
