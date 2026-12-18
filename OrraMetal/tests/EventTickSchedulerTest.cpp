#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {
std::atomic<uint64_t> gAllocCalls{ 0u };
}

void* operator new( std::size_t size ) {
	gAllocCalls.fetch_add( 1u, std::memory_order_relaxed );
	if ( void* p = std::malloc( size ? size : 1u ) )
		return p;
	throw std::bad_alloc();
}

void* operator new( std::size_t size, std::align_val_t al ) {
	gAllocCalls.fetch_add( 1u, std::memory_order_relaxed );
	const std::size_t align = std::max<std::size_t>( static_cast<std::size_t>( al ), sizeof( void* ) );
	void* p = nullptr;
	if ( ::posix_memalign( &p, align, size ? size : 1u ) == 0 && p != nullptr )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

namespace fx = engine::fx;
namespace events = engine::events;
using namespace engine::ecs;
using namespace engine::events;
using namespace engine::tick;

// Custom traits and Decima open-dispatched message for testing Effectful EventBus -> Entity routing.
struct DamageableTrait {};
struct StaticDecorTrait {};

struct CombatServices {
	float globalDamageScale = 1.f;
};

struct ApplyDamageMsg {
	using Reply = float; // Remaining HP after armor reduction
	using Error = int;
	using Services = CombatServices;
	float kineticJ = 0.f;
	uint8_t parried = 0;
	Reply initial() const noexcept { return kineticJ; }
};

struct ArmorComponent {
	using Traits = TraitsList<DamageableTrait>;
	using Handles = Messages<ApplyDamageMsg>;
	float absorption = 0.5f;
	auto receive( const ApplyDamageMsg& m, float incoming ) const {
		return fx::defer<float, int, CombatServices>(
			[abs = absorption, parried = m.parried, incoming]( const CombatServices& svc ) {
				const float reduced = parried ? 0.f : incoming * svc.globalDamageScale * ( 1.f - abs );
				return fx::Result<float, int>::success( reduced );
			} );
	}
};

struct HealthComponent {
	using Traits = TraitsList<DamageableTrait>;
	using Handles = Messages<ApplyDamageMsg>;
	float hp = 100.f;
	auto receive( const ApplyDamageMsg&, float remainingDamage ) const {
		return fx::succeed<int, CombatServices>( std::max( 0.f, hp - remainingDamage ) );
	}
};

struct DecorComponent {
	using Traits = TraitsList<StaticDecorTrait>;
	int style = 1;
};

void testAlgebraicEffectsAndEnv() {
	struct WindSvc {
		float mps = 12.f;
	};
	struct WetSvc {
		float depthMm = 3.5f;
	};
	using CombinedEnv = fx::Env<WindSvc, WetSvc>;
	static_assert( sizeof( CombinedEnv ) == 2u * sizeof( void* ), "fx::Env must remain pointer-sized" );
	static_assert( std::is_constructible_v<CombinedEnv, const WindSvc&, const WetSvc&>,
				   "fx::Env must accept lvalue service references" );
	static_assert( std::is_constructible_v<CombinedEnv, WindSvc&, WetSvc&>,
				   "fx::Env must accept non-const lvalue service references" );
	static_assert( !std::is_constructible_v<CombinedEnv, WindSvc, const WetSvc&>,
				   "fx::Env must reject rvalue temporary services at compile time" );
	static_assert( !std::is_constructible_v<CombinedEnv, const WindSvc&, WetSvc&&>,
				   "fx::Env must reject xvalue temporary services at compile time" );
	static_assert( !std::is_constructible_v<fx::Env<double>, int&>,
				   "fx::Env must reject implicit conversions that materialize temporaries" );
	constexpr auto canMakeEnv = []<class A, class B>() {
		return requires( A&& a, B&& b ) { fx::makeEnv( std::forward<A>( a ), std::forward<B>( b ) ); };
	};
	static_assert( canMakeEnv.template operator()<const WindSvc&, const WetSvc&>(),
				   "fx::makeEnv must accept lvalue arguments" );
	static_assert( !canMakeEnv.template operator()<WindSvc, const WetSvc&>(),
				   "fx::makeEnv must reject temporary arguments at compile time" );

	auto windEff = fx::fromService<float, int, WindSvc>( []( const WindSvc& w ) {
					   return w.mps * 2.f;
				   } ).lift<CombinedEnv>();
	auto wetEff = fx::fromService<float, int, WetSvc>( []( const WetSvc& w ) {
					  return w.depthMm + 1.f;
				  } ).lift<CombinedEnv>();

	auto joined =
		fx::all( std::move( windEff ), std::move( wetEff ) ).map( []( const std::tuple<float, float>& t ) {
			return std::get<0>( t ) + std::get<1>( t );
		} );

	// Zero-allocation SBO SmallEffect erasure.
	fx::SmallEffect<float, int, CombinedEnv, 128> erased( std::move( joined ) );
	const WindSvc w{ 12.f };
	const WetSvc wet{ 3.5f };
	const auto env = fx::makeEnv( w, wet );
	const auto res = erased.run( env );
	assert( res && std::fabs( res.value() - 28.5f ) < 1e-5f );

	// Resource-safe bracket guarantees release even on error.
	int releasedToken = 0;
	auto bracketEff = fx::bracket(
		fx::succeed<int, CombinedEnv>( 42 ), []( const int& ) { return fx::fail<float, CombinedEnv>( -7 ); },
		[&]( const int& tok, const CombinedEnv& ) { releasedToken = tok; } );
	const auto bRes = bracketEff.run( env );
	assert( !bRes && bRes.error() == -7 );
	assert( releasedToken == 42 );

	std::printf( "[PASS] Algebraic fx::Env lifting, fx::all, fx::bracket & zero-alloc fx::SmallEffect\n" );
}

void testExactMultiRateEffectClocks() {
	EventBus bus;
	SystemScheduler sched( bus, false );
	sched.setTelemetryEnabled( true );

	uint64_t substepsSeen = 0;
	SimTimeNs substepDtSum = 0;
	SimTimeNs lastCombatNs = 0;
	SimTimeNs lastFluidNs = 0;

	sched.registerEffectDomain( Domain::InputControl, SystemScheduler::preset( Domain::InputControl ),
								fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
									lastCombatNs = env.get<TickClockView>().simTimeNs;
									return fx::Result<TickOutcome, TickError>::success(
										TickOutcome::keepRunning() );
								} ) );

	sched.registerEffectDomain( Domain::RigidPhysics, SystemScheduler::preset( Domain::RigidPhysics ),
								fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
									const auto& clk = env.get<TickClockView>();
									assert( clk.substepCount == 2 );
									++substepsSeen;
									substepDtSum += clk.dtNs;
									return fx::Result<TickOutcome, TickError>::success(
										TickOutcome::keepRunning() );
								} ) );

	sched.registerEffectDomain( Domain::FluidSimulation, SystemScheduler::preset( Domain::FluidSimulation ),
								fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
									lastFluidNs = env.get<TickClockView>().simTimeNs;
									return fx::Result<TickOutcome, TickError>::success(
										TickOutcome::keepRunning() );
								} ) );

	sched.registerEffectDomain( Domain::GasAtmosphere, SystemScheduler::preset( Domain::GasAtmosphere ),
								keepRunningEffect() );
	sched.registerEffectDomain( Domain::AiHtnPlanning, SystemScheduler::preset( Domain::AiHtnPlanning ),
								keepRunningEffect() );
	sched.registerEffectDomain( Domain::ProceduralStreaming,
								SystemScheduler::preset( Domain::ProceduralStreaming ), keepRunningEffect() );
	sched.registerEffectDomain( Domain::WeatherClouds, SystemScheduler::preset( Domain::WeatherClouds ),
								keepRunningEffect() );
	sched.registerEffectDomain( Domain::ThermalTransfer,
								SystemScheduler::preset( Domain::ThermalTransfer ), keepRunningEffect() );

	// Custom NTSC 24000/1001 film cadence domain verifying rational zero-drift precision.
	constexpr DomainId kFilmDomain = 20;
	DomainConfig filmCfg{};
	filmCfg.id = kFilmDomain;
	filmCfg.name = "FilmSync23976";
	filmCfg.mode = TickMode::FixedRate;
	filmCfg.rate = TickRate::rational( 24000, 1001 );
	filmCfg.maxCatchUpSteps = 4;
	sched.registerEffectDomain( filmCfg, keepRunningEffect() );

	for ( uint64_t f = 1; f <= 600; ++f )
		sched.advanceTo( TickRate::hz( 60 ).timeForTick( f ) );

	assert( sched.nowNs() == 10 * kSecondNs );
	assert( sched.stats( Domain::InputControl ).ticksExecuted == 1200 );
	assert( sched.stats( Domain::RigidPhysics ).ticksExecuted == 1200 );
	assert( substepsSeen == 2400 );
	assert( substepDtSum == 10 * kSecondNs );
	assert( sched.stats( Domain::FluidSimulation ).ticksExecuted == 600 );
	assert( sched.stats( Domain::GasAtmosphere ).ticksExecuted == 300 );
	assert( sched.stats( Domain::AiHtnPlanning ).ticksExecuted == 200 );
	assert( sched.stats( Domain::ProceduralStreaming ).ticksExecuted == 150 );
	assert( sched.stats( Domain::WeatherClouds ).ticksExecuted == 100 );
	assert( sched.stats( Domain::ThermalTransfer ).ticksExecuted == 20 );
	assert( sched.stats( kFilmDomain ).ticksExecuted == 239 );
	assert( lastCombatNs == 10 * kSecondNs );
	assert( lastFluidNs == 10 * kSecondNs );
	assert( sched.stats( Domain::InputControl ).totalCpuNs > 0 );

	std::printf(
		"[PASS] Exact rational multi-rate Effect clocks (120/240/60/30/20/15/10/2/23.976 Hz, 0 ns drift)\n" );
}

void testTypedEffectEventPipelinesAndEntityCascade() {
	Registry world;
	world.registerComponent<ArmorComponent>( 10 );
	world.registerComponent<HealthComponent>( 20 );

	const Entity knight = world.create();
	assert( world.attach( knight, ArmorComponent{ 0.5f } ) );
	assert( world.attach( knight, HealthComponent{ 30.f } ) ); // Lethal when hit by >= 60 J (after 50% armor)

	const Entity statue = world.create();
	assert( world.attach( statue, DecorComponent{ 7 } ) );

	const Entity ghost = world.create();
	assert( world.attach( ghost, HealthComponent{ 50.f } ) );
	assert( world.destroy( ghost ) );

	EventBus bus;
	SystemScheduler sched( bus, false );

	// Wire explicit causal contracts and graph edges.
	using CombatContract = DomainContract<Emits<CombatImpactEvent, WeatherTransitionEvent>, Consumes<>>;
	using DamageRouterContract = DomainContract<Emits<MemberDetachedEvent>, Consumes<CombatImpactEvent>>;
	using FractureContract = DomainContract<Emits<>, Consumes<MemberDetachedEvent>>;
	using FluidContract = DomainContract<Emits<>, Consumes<WeatherTransitionEvent>>;

	sched.wireEvent<CombatImpactEvent>( Domain::InputControl, Domain::AiHtnPlanning, "CombatImpact", true );
	sched.wireEvent<MemberDetachedEvent>( Domain::AiHtnPlanning, Domain::FractureDeformation, "MemberDetached",
										  true );
	sched.wireEvent<WeatherTransitionEvent>( Domain::InputControl, Domain::FluidSimulation, "WeatherTransition",
											 true );

	auto impactCursor = bus.subscribe<CombatImpactEvent>();
	auto detachCursor = bus.subscribe<MemberDetachedEvent>();
	auto weatherCursor = bus.subscribe<WeatherTransitionEvent>();

	// 120 Hz InputCombat emits pure Effectful CombatImpactEvents (lethal on knight, filtered on statue, stale
	// on ghost).
	sched.registerContractDomain<CombatContract>(
		Domain::InputControl, SystemScheduler::preset( Domain::InputControl ),
		fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			const auto& clk = env.get<TickClockView>();
			if ( clk.domainTick == 12 ) {
				CombatImpactEvent hitKnight{};
				hitKnight.energyJ =
					80.f; // 80 * 0.5 = 40 > 30 HP -> remainingHp = 0 -> emits MemberDetachedEvent!
				hitKnight.hitZone = 3;
				CombatImpactEvent hitStatue{};
				hitStatue.energyJ = 80.f;
				CombatImpactEvent hitGhost{};
				hitGhost.energyJ = 80.f;

				auto batch = fx::all( events::emit( hitKnight, knight ), events::emit( hitStatue, statue ),
									  events::emit( hitGhost, ghost ) );
				auto r = inTick( std::move( batch ) ).run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
			}
			if ( clk.domainTick == 30 ) {
				WeatherTransitionEvent rain{};
				rain.rainIntensity = 0.9f;
				auto r = inTick( events::emit( rain ) ).run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
			}
			return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
		} ) );

	// 20 Hz AiHtnPlanning (woken immediately by CombatImpactEvent!) executes a pure composed
	// EventBus -> O(1) Trait Filter -> Decima Entity::dispatch -> emitIf<MemberDetachedEvent> Effect pipeline!
	DeliverySummary observedSummary{};
	const CombatServices combatSvc{ 1.f };
	sched.registerContractDomain<DamageRouterContract>(
		Domain::AiHtnPlanning, SystemScheduler::preset( Domain::AiHtnPlanning ),
		fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			auto pipeline = events::routeEventToEntityOpen<CombatImpactEvent, ApplyDamageMsg, DamageableTrait>(
				impactCursor,
				[]( const EventEnvelope<CombatImpactEvent>& e ) {
					return ApplyDamageMsg{ e.payload.energyJ, e.payload.parried };
				},
				[]( const EventEnvelope<CombatImpactEvent>& e, float remainingHp ) {
					MemberDetachedEvent detach{};
					detach.parentEntity = e.target;
					detach.boneIndex = e.payload.hitZone;
					detach.massKg = 4.2f;
					return events::emitIf( remainingHp <= 0.f, detach, e.target );
				} );
			const Context<CombatServices> entityCtx{ world, combatSvc };
			const auto entityEnv = fx::makeEnv( env.get<EventRuntime>(), entityCtx );
			auto res = pipeline.run( entityEnv );
			if ( !res )
				return fx::Result<TickOutcome, TickError>::failure( TickError::fromEvent( res.error() ) );
			if ( res.value().delivered || res.value().filteredOut || res.value().stale )
				observedSummary = res.value();
			return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
		} ) );

	// Pure 0 Hz EventDriven FractureDeformation wakes on the cascading MemberDetachedEvent at the exact causal
	// ns!
	uint32_t detachedCount = 0;
	SimTimeNs detachTimeNs = 0;
	sched.registerContractDomain<FractureContract>(
		Domain::FractureDeformation, SystemScheduler::preset( Domain::FractureDeformation ),
		fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			assert( env.get<TickClockView>().wokenByEvent );
			auto handle =
				events::forEachEvent( detachCursor, [&]( const EventEnvelope<MemberDetachedEvent>& ev ) {
					assert( ev.target == knight );
					assert( ev.payload.boneIndex == 3 );
					++detachedCount;
					detachTimeNs = ev.simTimeNs;
					return fx::unit<EventError, EventRuntime>();
				} );
			auto r = inTick( std::move( handle ) ).run( env );
			if ( !r )
				return fx::Result<TickOutcome, TickError>::failure( r.error() );
			return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
		} ) );

	// 60 Hz FluidPavement starts asleep and wakes ONLY when rain starts at InputCombat tick 30!
	auto fluidCfg = SystemScheduler::preset( Domain::FluidSimulation );
	fluidCfg.startAsleep = true;
	bool wet = false;
	sched.registerContractDomain<FluidContract>(
		Domain::FluidSimulation, fluidCfg, fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			auto r = inTick( events::forEachEvent( weatherCursor,
												   [&]( const EventEnvelope<WeatherTransitionEvent>& e ) {
													   if ( e.payload.rainIntensity > 0.f )
														   wet = true;
													   return fx::unit<EventError, EventRuntime>();
												   } ) )
						 .run( env );
			if ( !r )
				return fx::Result<TickOutcome, TickError>::failure( r.error() );
			return fx::Result<TickOutcome, TickError>::success( wet ? TickOutcome::keepRunning()
																	: TickOutcome::sleepUntilEvent() );
		} ) );

	for ( uint64_t f = 1; f <= 60; ++f )
		sched.advanceTo( TickRate::hz( 60 ).timeForTick( f ) );

	assert( observedSummary.delivered == 1 );
	assert( observedSummary.filteredOut == 1 );
	assert( observedSummary.stale == 1 );
	assert( detachedCount == 1 );
	assert( detachTimeNs ==
			TickRate::hz( 120 ).timeForTick( 13 ) ); // domainTick 12 is 13th tick (1-based timeForTick)
	assert( sched.stats( Domain::FractureDeformation ).ticksExecuted == 1 );
	assert( sched.stats( Domain::FractureDeformation ).eventWakeups == 1 );
	assert( wet );
	assert( sched.stats( Domain::FluidSimulation ).ticksExecuted > 40 &&
			sched.stats( Domain::FluidSimulation ).ticksExecuted < 50 );

	const std::string dot = sched.exportTopologyDot();
	assert( dot.find( "CombatImpact [wake]" ) != std::string::npos );
	assert( dot.find( "MemberDetached [wake]" ) != std::string::npos );

	std::printf( "[PASS] Composed Typed Effect EventBus -> O(1) Trait -> Entity::dispatch -> Cascading "
				 "EventDriven wake\n" );
}

uint64_t runDeterministicTopology( bool enableParallel, uint32_t& outParallelWaves ) {
	EventBus bus;
	bus.registerEvent<CombatImpactEvent>();
	bus.registerEvent<RigidContactEvent>();
	bus.registerEvent<WeatherTransitionEvent>();

	auto aiCursor = bus.subscribe<CombatImpactEvent>();
	auto thermalCursor = bus.subscribe<WeatherTransitionEvent>();
	auto audioCursor = bus.subscribe<RigidContactEvent>();

	SystemScheduler sched( bus, enableParallel );
	std::atomic<uint64_t> checksum{ 14695981039346656037ull };
	std::vector<uint64_t> audioLog;

	sched.registerEffectDomain( Domain::InputControl, SystemScheduler::preset( Domain::InputControl ),
								fx::defer<TickOutcome, TickError, TickEnv>( []( const TickEnv& env ) {
									const auto& clk = env.get<TickClockView>();
									if ( ( clk.domainTick % 4 ) == 0 ) {
										CombatImpactEvent ev{};
										ev.energyJ = float( clk.domainTick );
										auto r = inTick( events::emit( ev ) ).run( env );
										if ( !r )
											return fx::Result<TickOutcome, TickError>::failure( r.error() );
									}
									return fx::Result<TickOutcome, TickError>::success(
										TickOutcome::keepRunning() );
								} ) );

	sched.registerEffectDomain( Domain::RigidPhysics, SystemScheduler::preset( Domain::RigidPhysics ),
								fx::defer<TickOutcome, TickError, TickEnv>( []( const TickEnv& env ) {
									const auto& clk = env.get<TickClockView>();
									if ( clk.substepIndex == 1 && ( clk.domainTick % 3 ) == 0 ) {
										RigidContactEvent rc{};
										rc.bodyA = clk.domainTick;
										rc.energyJ = 9.5f;
										auto r = inTick( events::emit( rc ) ).run( env );
										if ( !r )
											return fx::Result<TickOutcome, TickError>::failure( r.error() );
									}
									return fx::Result<TickOutcome, TickError>::success(
										TickOutcome::keepRunning() );
								} ) );

	sched.registerEffectDomain( Domain::FluidSimulation, SystemScheduler::preset( Domain::FluidSimulation ),
								keepRunningEffect() );
	sched.registerEffectDomain( Domain::GasAtmosphere, SystemScheduler::preset( Domain::GasAtmosphere ),
								keepRunningEffect() );

	sched.registerEffectDomain(
		Domain::WeatherClouds, SystemScheduler::preset( Domain::WeatherClouds ),
		fx::defer<TickOutcome, TickError, TickEnv>( []( const TickEnv& env ) {
			WeatherTransitionEvent w{};
			w.rainIntensity = 0.25f + 0.05f * float( env.get<TickClockView>().domainTick );
			auto r = inTick( events::emit( w ) ).run( env );
			if ( !r )
				return fx::Result<TickOutcome, TickError>::failure( r.error() );
			return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
		} ) );

	sched.registerEffectDomain(
		Domain::AiHtnPlanning, SystemScheduler::preset( Domain::AiHtnPlanning ),
		fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			auto r = inTick( events::forEachEvent( aiCursor,
												   [&]( const EventEnvelope<CombatImpactEvent>& ev ) {
													   checksum.fetch_xor( ev.sequence * 0x9e3779b97f4a7c15ull,
																		   std::memory_order_relaxed );
													   return fx::unit<EventError, EventRuntime>();
												   } ) )
						 .run( env );
			if ( !r )
				return fx::Result<TickOutcome, TickError>::failure( r.error() );
			return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
		} ) );

	sched.registerEffectDomain(
		Domain::AudioHaptics, SystemScheduler::preset( Domain::AudioHaptics ),
		fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			auto r = inTick( events::forEachEvent( audioCursor,
												   [&]( const EventEnvelope<RigidContactEvent>& ev ) {
													   audioLog.push_back( ev.sequence ^
																		   ( ev.payload.bodyA << 16 ) );
													   return fx::unit<EventError, EventRuntime>();
												   } ) )
						 .run( env );
			if ( !r )
				return fx::Result<TickOutcome, TickError>::failure( r.error() );
			return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
		} ) );

	sched.registerEffectDomain(
		Domain::ThermalTransfer, SystemScheduler::preset( Domain::ThermalTransfer ),
		fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			auto r = inTick( events::forEachEvent( thermalCursor,
												   [&]( const EventEnvelope<WeatherTransitionEvent>& ev ) {
													   checksum.fetch_xor( ev.sequence * 0x517cc1b727220a95ull,
																		   std::memory_order_relaxed );
													   return fx::unit<EventError, EventRuntime>();
												   } ) )
						 .run( env );
			if ( !r )
				return fx::Result<TickOutcome, TickError>::failure( r.error() );
			return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
		} ) );

	outParallelWaves = 0;
	for ( uint64_t f = 1; f <= 120; ++f ) {
		const auto sum = sched.advanceTo( TickRate::hz( 60 ).timeForTick( f ) );
		assert( sum.effectErrors == 0 );
		outParallelWaves += sum.parallelWaves;
	}

	uint64_t h = sched.digest() ^ checksum.load( std::memory_order_relaxed );
	for ( uint64_t v : audioLog )
		h = ( h ^ v ) * 1099511628211ull;
	return h;
}

void testParallelDeterminismAndRollbackSnapshot() {
	uint32_t serialWaves = 0, parallelWaves = 0;
	const uint64_t hSerial = runDeterministicTopology( false, serialWaves );
	const uint64_t hParallel = runDeterministicTopology( true, parallelWaves );
	assert( serialWaves == 0 );
	assert( parallelWaves > 0 );
	assert( hSerial == hParallel );

	// Speculative snapshot & deterministic rollback replay test.
	EventBus bus;
	bus.registerEvent<CombatImpactEvent>();
	SystemScheduler sched( bus, false );
	sched.registerEffectDomain( Domain::InputControl, SystemScheduler::preset( Domain::InputControl ),
								fx::defer<TickOutcome, TickError, TickEnv>( []( const TickEnv& env ) {
									CombatImpactEvent ev{};
									ev.energyJ = float( env.get<TickClockView>().domainTick );
									auto r = inTick( events::emit( ev ) ).run( env );
									if ( !r )
										return fx::Result<TickOutcome, TickError>::failure( r.error() );
									return fx::Result<TickOutcome, TickError>::success(
										TickOutcome::keepRunning() );
								} ) );
	sched.advanceTo( TickRate::hz( 60 ).timeForTick( 30 ) );
	const SchedulerSnapshot snap = sched.snapshot();
	sched.advanceTo( TickRate::hz( 60 ).timeForTick( 60 ) );
	const uint64_t firstRunDigest = sched.digest();

	sched.restore( snap );
	sched.advanceTo( TickRate::hz( 60 ).timeForTick( 60 ) );
	const uint64_t replayDigest = sched.digest();
	assert( firstRunDigest == replayDigest );

	std::printf(
		"[PASS] Conflict-free parallel DAG waves (%u waves) == serial digest (%016llx) + rollback exact\n",
		parallelWaves, static_cast<unsigned long long>( hParallel ) );
}

void testInterpolationCatchUpAndEffectErrorControls() {
	EventBus bus;
	bus.registerEvent<CombatImpactEvent, 4>( OverflowPolicy::StrictFail );
	auto tightCursor = bus.subscribe<CombatImpactEvent, 4>();

	SystemScheduler sched( bus, false );
	uint32_t observedFaults = 0;
	sched.setErrorHandler( [&]( const TickError& err ) {
		assert( err.kind == TickErrorKind::EventFault );
		assert( err.eventError == EventError::ConsumerOverrun );
		++observedFaults;
	} );

	sched.registerEffectDomain( Domain::InputControl, SystemScheduler::preset( Domain::InputControl ),
								keepRunningEffect() );
	sched.registerEffectDomain( Domain::FluidSimulation, SystemScheduler::preset( Domain::FluidSimulation ),
								keepRunningEffect() );

	double seenFluidAlpha = -1.0;
	double seenCombatAlpha = -1.0;
	sched.registerEffectDomain(
		Domain::PresentationRender, SystemScheduler::preset( Domain::PresentationRender ),
		fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			const auto* s = env.get<TickClockView>().scheduler;
			seenCombatAlpha = s->alpha( Domain::InputControl );
			seenFluidAlpha = s->alpha( Domain::FluidSimulation );
			return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
		} ) );

	const SimTimeNs halfFluidNs = TickRate::hz( 120 ).timeForTick( 1 );
	sched.advanceTo( halfFluidNs );
	sched.runPresentation( halfFluidNs );
	assert( std::fabs( seenCombatAlpha - 0.0 ) < 1e-6 );
	assert( std::fabs( seenFluidAlpha - 0.5 ) < 1e-4 );

	// Spiral-of-death catch-up clamp.
	sched.advanceBy( kSecondNs / 2 );
	assert( sched.stats( Domain::FluidSimulation ).clampedSteps >= 1 );

	// Typed Effect Error propagation: overrun tightCursor inside a domain Effect -> returns
	// EventError::ConsumerOverrun!
	for ( int i = 0; i < 6; ++i )
		bus.publishImmediate<CombatImpactEvent, 4>( uint64_t( i ), 0, CombatImpactEvent{} );
	sched.registerEffectDomain(
		Domain::AudioHaptics, SystemScheduler::preset( Domain::AudioHaptics ),
		fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
			auto r = inTick( events::drainEffect<CombatImpactEvent, 4>( tightCursor ) ).run( env );
			if ( !r )
				return fx::Result<TickOutcome, TickError>::failure( r.error() );
			return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
		} ) );
	const auto sum = sched.advanceBy( TickRate::hz( 60 ).timeForTick( 1 ) );
	assert( sum.effectErrors == 1 );
	assert( observedFaults == 1 );
	assert( sched.stats( Domain::AudioHaptics ).effectErrors == 1 );

	// Negative control: StrictFail refused publish returns StagingOverflow without also incrementing
	// droppedCount, while DropOldestCounted records dropped overflow events accurately.
	{
		EventBus strictBus;
		strictBus.registerEvent<CombatImpactEvent>( OverflowPolicy::StrictFail, 4u );
		uint32_t refused = 0u;
		for ( uint32_t i = 0u; i < 6u; ++i ) {
			const auto pub = strictBus.tryPublish<CombatImpactEvent>( uint64_t( i ), 0u, CombatImpactEvent{} );
			if ( !pub ) {
				assert( pub.error() == EventError::StagingOverflow );
				++refused;
			}
		}
		assert( refused == 2u );
		(void)refused;
		const uint64_t droppedBeforeFlush = strictBus.snapshot().headers.front().droppedCount;
		assert( droppedBeforeFlush == 0ull );
		(void)droppedBeforeFlush;
		const uint32_t flushedStrict = strictBus.flush();
		assert( flushedStrict == 4u );
		(void)flushedStrict;
		const uint64_t droppedAfterFlush = strictBus.snapshot().headers.front().droppedCount;
		assert( droppedAfterFlush == 0ull );
		(void)droppedAfterFlush;

		EventBus dropBus;
		dropBus.registerEvent<CombatImpactEvent>( OverflowPolicy::DropOldestCounted, 4u );
		for ( uint32_t i = 0u; i < 6u; ++i ) {
			const auto pub = dropBus.tryPublish<CombatImpactEvent>( uint64_t( i ), 0u, CombatImpactEvent{} );
			assert( pub );
			(void)pub;
		}
		const uint32_t flushedDrop = dropBus.flush();
		assert( flushedDrop == 4u );
		(void)flushedDrop;
		const uint64_t droppedCounted = dropBus.snapshot().headers.front().droppedCount;
		assert( droppedCounted == 2ull );
		(void)droppedCounted;
	}

	// Negative control: rewind throws std::logic_error.
	bool threwRewind = false;
	try {
		sched.advanceTo( halfFluidNs );
	} catch ( const std::logic_error& ) {
		threwRewind = true;
	}
	assert( threwRewind );

	std::printf( "[PASS] Presentation alpha, hitch clamp & typed EffectError fault routing verified\n" );
}

// ============================================================================
// Negative Control B4: Concurrent errors from >= 2 domains in a single parallel
// wave MUST NEVER race on errorHandler and MUST deliver in exact (priority, id) order.
// ============================================================================
void testB4ParallelErrorHandlerDeterministicAndRaceFree() {
	auto runErrorWaveCase = []( bool enableParallel ) {
		EventBus bus;
		SystemScheduler sched( bus, enableParallel );
		const std::thread::id ownerTid = std::this_thread::get_id();
		std::vector<std::pair<DomainId, uint32_t>> log;
		log.reserve( 256 );
		sched.setErrorHandler( [&]( const TickError& err ) {
			// Negative control: errorHandler MUST execute strictly on owner thread, never on a worker!
			assert( std::this_thread::get_id() == ownerTid );
			assert( err.kind == TickErrorKind::DomainFault );
			log.emplace_back( err.domain, err.code );
		} );

		// Register 4 conflict-free domains in deliberately scrambled priority and ID order.
		auto makeCfg = []( DomainId id, uint16_t priority, TickMode mode, uint32_t substeps ) {
			DomainConfig cfg{};
			cfg.id = id;
			cfg.name = "ErrDomain";
			cfg.mode = mode;
			cfg.rate = TickRate::hz( 60 );
			cfg.substeps = substeps;
			cfg.maxCatchUpSteps = 4;
			cfg.priority = priority;
			cfg.reads = 0;
			cfg.writes = uint64_t( 1 ) << id; // Disjoint write masks -> single parallel wave!
			cfg.parallelSafe = true;
			return cfg;
		};

		std::atomic<uint32_t> spinSink{ 0 };
		std::atomic<uint32_t> stepExecutions{ 0 };
		auto burnCycles = [&]( uint32_t rounds ) {
			uint32_t acc = rounds;
			for ( uint32_t i = 0; i < rounds; ++i )
				acc = acc * 1664525u + 1013904223u;
			spinSink.fetch_xor( acc, std::memory_order_relaxed );
			stepExecutions.fetch_add( 1u, std::memory_order_relaxed );
		};

		// Domain 25 (priority 40 -> 4th)
		sched.registerEffectDomain( makeCfg( 25, 40, TickMode::FixedRate, 1 ),
									fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& ) {
										burnCycles( 64 ); // Finishes earliest on worker, yet MUST report last!
										return fx::Result<TickOutcome, TickError>::failure(
											TickError::domainFault( 25, 400 ) );
									} ) );
		// Domain 22 (priority 10 -> 1st)
		sched.registerEffectDomain( makeCfg( 22, 10, TickMode::FixedRate, 1 ),
									fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& ) {
										burnCycles( 2048 ); // Finishes latest on worker, yet MUST report first!
										return fx::Result<TickOutcome, TickError>::failure(
											TickError::domainFault( 22, 100 ) );
									} ) );
		// Domain 24 (priority 20 -> 3rd, tie-broken after id 23!)
		sched.registerEffectDomain( makeCfg( 24, 20, TickMode::FixedRate, 1 ),
									fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& ) {
										burnCycles( 128 );
										return fx::Result<TickOutcome, TickError>::failure(
											TickError::domainFault( 24, 200 ) );
									} ) );
		// Domain 23 (priority 20, 2 substeps -> 2nd, emits both 201 and 202!)
		sched.registerEffectDomain( makeCfg( 23, 20, TickMode::Substepped, 2 ),
									fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
										burnCycles( 512 );
										const uint32_t sub = env.get<TickClockView>().substepIndex;
										return fx::Result<TickOutcome, TickError>::failure(
											TickError::domainFault( 23, 201u + sub ) );
									} ) );

		constexpr uint32_t kFrames = 32;
		uint32_t totalParallelWaves = 0;
		for ( uint32_t f = 1; f <= kFrames; ++f ) {
			const auto sum = sched.advanceTo( TickRate::hz( 60 ).timeForTick( f ) );
			assert( sum.effectErrors == 5 );
			totalParallelWaves += sum.parallelWaves;
		}
		if ( enableParallel )
			assert( totalParallelWaves == kFrames );
		else
			assert( totalParallelWaves == 0 );

		assert( log.size() == kFrames * 5u );
		const std::array<std::pair<DomainId, uint32_t>, 5> expectedWave = { {
			{ 22, 100 },
			{ 23, 201 },
			{ 23, 202 },
			{ 24, 200 },
			{ 25, 400 },
		} };
		for ( uint32_t f = 0; f < kFrames; ++f ) {
			for ( size_t k = 0; k < expectedWave.size(); ++k )
				assert( log[f * 5u + k] == expectedWave[k] );
		}
		assert( stepExecutions.load( std::memory_order_relaxed ) == kFrames * 5u );
		assert( sched.stats( 22 ).effectErrors == kFrames );
		assert( sched.stats( 23 ).effectErrors == kFrames * 2u );
		assert( sched.stats( 24 ).effectErrors == kFrames );
		assert( sched.stats( 25 ).effectErrors == kFrames );
		return log;
	};

	const auto serialLog = runErrorWaveCase( false );
	const auto parallelLog = runErrorWaveCase( true );
	assert( serialLog == parallelLog );

	std::printf( "[PASS] B4 negative control: parallel wave errors are race-free, owner-thread, exact "
				 "(priority, id) order\n" );
}

// ============================================================================
// Negative Control B5: ZERO heap allocations (`gAllocCalls == 0`) across:
//   - Multi-producer EventBus::publish + flush (>32 and >128 out-of-order events!)
//   - Single-producer Fast Path 1 (ordered), Fast Path 2 (<=32), General (>32)
//   - Multi-domain SystemScheduler::stepFrame() (both serial & parallel)
//   - Reusable SystemScheduler::snapshotInto() + restore()
// ============================================================================
void testB5ZeroAllocPublishFlushAndStepFrame() {
	// 1. Multi-producer EventBus publish + flush (>32 and >128 out-of-order events) with gAllocCalls == 0.
	{
		EventBus bus;
		bus.registerEvent<CombatImpactEvent>(); // Capacity = 256
		auto cursor = bus.subscribe<CombatImpactEvent>();

		constexpr uint32_t kProducers = 4;
		std::atomic<uint32_t> readyCount{ 0 };
		std::atomic<uint32_t> phase{ 0 };
		std::atomic<uint32_t> doneCount{ 0 };

		std::vector<std::thread> workers;
		workers.reserve( kProducers );
		for ( uint32_t t = 0; t < kProducers; ++t ) {
			workers.emplace_back( [&, t] {
				readyCount.fetch_add( 1, std::memory_order_release );
				while ( phase.load( std::memory_order_acquire ) < 1u )
					std::this_thread::yield();

				// Batch A: 4 * 12 = 48 (>32) deliberately out-of-order events.
				for ( uint32_t i = 0; i < 12; ++i ) {
					CombatImpactEvent ev{};
					const uint32_t tag = t * 100u + i;
					ev.energyJ = float( tag );
					ev.materialId = uint16_t( tag );
					const SimTimeNs ts = uint64_t( ( 11u - i ) * 10u + ( kProducers - 1u - t ) );
					const auto r = bus.tryPublish<CombatImpactEvent>( ts, DomainId( t ), ev, Entity{},
																	  uint16_t( 12u - i ) );
					assert( static_cast<bool>( r ) );
				}
				doneCount.fetch_add( 1, std::memory_order_release );

				while ( phase.load( std::memory_order_acquire ) < 2u )
					std::this_thread::yield();

				// Batch B: 4 * 48 = 192 (>128) deliberately out-of-order events across multiple chunks/lane.
				for ( uint32_t i = 0; i < 48; ++i ) {
					CombatImpactEvent ev{};
					const uint32_t tag = t * 1000u + i;
					ev.energyJ = float( tag );
					ev.materialId = uint16_t( tag );
					const SimTimeNs ts = uint64_t( ( ( 47u - i ) * 7u + t * 3u ) % 97u );
					const auto r = bus.tryPublish<CombatImpactEvent>( ts, DomainId( 3u - t ), ev, Entity{},
																	  uint16_t( 48u - i ) );
					assert( static_cast<bool>( r ) );
				}
				doneCount.fetch_add( 1, std::memory_order_release );

				while ( phase.load( std::memory_order_acquire ) < 3u )
					std::this_thread::yield();
			} );
		}

		while ( readyCount.load( std::memory_order_acquire ) < kProducers )
			std::this_thread::yield();

		// Guard Batch A (48 out-of-order multi-producer events): 0 heap allocations!
		doneCount.store( 0, std::memory_order_release );
		gAllocCalls.store( 0, std::memory_order_seq_cst );
		phase.store( 1u, std::memory_order_release );
		while ( doneCount.load( std::memory_order_acquire ) < kProducers )
			std::this_thread::yield();
		const uint32_t committedA = bus.flush();
		const auto sliceA = bus.drain( cursor );
		const uint64_t allocsA = gAllocCalls.load( std::memory_order_seq_cst );
		assert( allocsA == 0u );
		assert( committedA == 48u && sliceA.size() == 48u );
		for ( size_t i = 1; i < sliceA.size(); ++i ) {
			assert( sliceA[i - 1].simTimeNs <= sliceA[i].simTimeNs );
			assert( sliceA[i - 1].sequence < sliceA[i].sequence );
		}

		// Guard Batch B (192 out-of-order multi-producer events): 0 heap allocations!
		doneCount.store( 0, std::memory_order_release );
		gAllocCalls.store( 0, std::memory_order_seq_cst );
		phase.store( 2u, std::memory_order_release );
		while ( doneCount.load( std::memory_order_acquire ) < kProducers )
			std::this_thread::yield();
		const uint32_t committedB = bus.flush();
		const auto sliceB = bus.drain( cursor );
		const uint64_t allocsB = gAllocCalls.load( std::memory_order_seq_cst );
		assert( allocsB == 0u );
		assert( committedB == 192u && sliceB.size() == 192u );
		for ( size_t i = 1; i < sliceB.size(); ++i ) {
			const auto& prev = sliceB[i - 1];
			const auto& cur = sliceB[i];
			const bool ordered = ( prev.simTimeNs < cur.simTimeNs ) ||
								 ( prev.simTimeNs == cur.simTimeNs && prev.sourceDomain < cur.sourceDomain ) ||
								 ( prev.simTimeNs == cur.simTimeNs && prev.sourceDomain == cur.sourceDomain &&
								   prev.localOrder <= cur.localOrder );
			assert( ordered );
			assert( prev.sequence < cur.sequence );
		}

		phase.store( 3u, std::memory_order_release );
		for ( auto& th : workers )
			th.join();

		// Guard single-producer paths: empty flush, Fast Path 1 (ordered), Fast Path 2 (<=32), General (>128),
		// plus stability check on identical keys and non-advancing peek().
		gAllocCalls.store( 0, std::memory_order_seq_cst );
		assert( bus.flush() == 0u );

		// Fast Path 1: 20 monotonically ordered events.
		for ( uint32_t i = 0; i < 20; ++i ) {
			CombatImpactEvent ev{};
			ev.materialId = uint16_t( i );
			bus.publish<CombatImpactEvent>( uint64_t( 1000u + i ), 1, ev, Entity{}, uint16_t( i ) );
		}
		assert( bus.flush() == 20u );
		const auto peeked = bus.peek( cursor );
		assert( peeked.size() == 20u && peeked[0].payload.materialId == 0u &&
				peeked[19].payload.materialId == 19u );
		const auto drainedOrdered = bus.drain( cursor );
		assert( drainedOrdered.size() == 20u && drainedOrdered[19].payload.materialId == 19u );

		// Fast Path 2 (n = 24 <= 32): duplicate keys verify stability (FIFO order preserved for equal keys!).
		for ( uint32_t i = 0; i < 24; ++i ) {
			CombatImpactEvent ev{};
			ev.materialId = uint16_t( i );
			const SimTimeNs ts = uint64_t( ( 23u - i ) / 4u ); // 6 groups of 4 equal timestamps
			bus.publish<CombatImpactEvent>( ts, 2, ev, Entity{}, 0 );
		}
		assert( bus.flush() == 24u );
		const auto drainedSmall = bus.drain( cursor );
		assert( drainedSmall.size() == 24u );
		for ( size_t i = 1; i < drainedSmall.size(); ++i ) {
			assert( drainedSmall[i - 1].simTimeNs <= drainedSmall[i].simTimeNs );
			if ( drainedSmall[i - 1].simTimeNs == drainedSmall[i].simTimeNs )
				assert( drainedSmall[i - 1].payload.materialId < drainedSmall[i].payload.materialId );
		}

		// General Path (n = 160 > 128): duplicate keys verify bottom-up merge sort stability!
		for ( uint32_t i = 0; i < 160; ++i ) {
			CombatImpactEvent ev{};
			ev.materialId = uint16_t( i );
			const SimTimeNs ts = uint64_t( ( 159u - i ) / 8u ); // 20 groups of 8 equal timestamps
			bus.publish<CombatImpactEvent>( ts, 3, ev, Entity{}, 0 );
		}
		assert( bus.flush() == 160u );
		const auto drainedLarge = bus.drain( cursor );
		assert( drainedLarge.size() == 160u );
		for ( size_t i = 1; i < drainedLarge.size(); ++i ) {
			assert( drainedLarge[i - 1].simTimeNs <= drainedLarge[i].simTimeNs );
			if ( drainedLarge[i - 1].simTimeNs == drainedLarge[i].simTimeNs )
				assert( drainedLarge[i - 1].payload.materialId < drainedLarge[i].payload.materialId );
		}
		assert( gAllocCalls.load( std::memory_order_seq_cst ) == 0u );
	}

	// 2. Multi-domain SystemScheduler::stepFrame() + reusable snapshotInto()/restore() with gAllocCalls == 0!
	auto verifyZeroAllocScheduler = []( bool enableParallel ) {
		EventBus bus;
		bus.registerEvent<CombatImpactEvent>();
		bus.registerEvent<RigidContactEvent>();
		bus.registerEvent<WeatherTransitionEvent>();
		bus.registerEvent<MemberDetachedEvent>();

		auto impactCur = bus.subscribe<CombatImpactEvent>();
		auto rigidCur = bus.subscribe<RigidContactEvent>();
		auto weatherCur = bus.subscribe<WeatherTransitionEvent>();
		auto detachCur = bus.subscribe<MemberDetachedEvent>();

		SystemScheduler sched( bus, enableParallel );
		sched.wakeOnEvent<MemberDetachedEvent>( Domain::FractureDeformation );

		std::atomic<uint64_t> sink{ 0 };
		sched.registerEffectDomain( Domain::InputControl, SystemScheduler::preset( Domain::InputControl ),
									fx::defer<TickOutcome, TickError, TickEnv>( []( const TickEnv& env ) {
										CombatImpactEvent ev{};
										ev.energyJ = 42.f;
										auto r = inTick( events::emit( ev ) ).run( env );
										if ( !r )
											return fx::Result<TickOutcome, TickError>::failure( r.error() );
										return fx::Result<TickOutcome, TickError>::success(
											TickOutcome::keepRunning() );
									} ) );
		sched.registerEffectDomain( Domain::RigidPhysics, SystemScheduler::preset( Domain::RigidPhysics ),
									fx::defer<TickOutcome, TickError, TickEnv>( []( const TickEnv& env ) {
										const auto& clk = env.get<TickClockView>();
										if ( clk.substepIndex == 1 ) {
											RigidContactEvent rc{};
											rc.bodyA = clk.domainTick;
											auto r = inTick( events::emit( rc ) ).run( env );
											if ( !r )
												return fx::Result<TickOutcome, TickError>::failure( r.error() );
										}
										return fx::Result<TickOutcome, TickError>::success(
											TickOutcome::keepRunning() );
									} ) );
		sched.registerEffectDomain( Domain::FluidSimulation, SystemScheduler::preset( Domain::FluidSimulation ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::GasAtmosphere, SystemScheduler::preset( Domain::GasAtmosphere ),
									keepRunningEffect() );
		sched.registerEffectDomain(
			Domain::AudioHaptics, SystemScheduler::preset( Domain::AudioHaptics ),
			fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				auto r =
					inTick( events::forEachEvent( rigidCur,
												  [&]( const EventEnvelope<RigidContactEvent>& ev ) {
													  sink.fetch_add( ev.sequence, std::memory_order_relaxed );
													  return fx::unit<EventError, EventRuntime>();
												  } ) )
						.run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
				return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
			} ) );
		sched.registerEffectDomain(
			Domain::AiHtnPlanning, SystemScheduler::preset( Domain::AiHtnPlanning ),
			fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				auto r =
					inTick( events::forEachEvent( impactCur,
												  [&]( const EventEnvelope<CombatImpactEvent>& ev ) {
													  sink.fetch_add( ev.sequence, std::memory_order_relaxed );
													  MemberDetachedEvent d{};
													  d.boneIndex = uint32_t( ev.sequence & 7u );
													  return events::emitIf( ( ev.sequence & 15u ) == 0u, d );
												  } ) )
						.run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
				return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
			} ) );
		sched.registerEffectDomain( Domain::WeatherClouds, SystemScheduler::preset( Domain::WeatherClouds ),
									fx::defer<TickOutcome, TickError, TickEnv>( []( const TickEnv& env ) {
										WeatherTransitionEvent w{};
										w.rainIntensity = 0.5f;
										auto r = inTick( events::emit( w ) ).run( env );
										if ( !r )
											return fx::Result<TickOutcome, TickError>::failure( r.error() );
										return fx::Result<TickOutcome, TickError>::success(
											TickOutcome::keepRunning() );
									} ) );
		sched.registerEffectDomain(
			Domain::ThermalTransfer, SystemScheduler::preset( Domain::ThermalTransfer ),
			fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				auto r =
					inTick( events::forEachEvent( weatherCur,
												  [&]( const EventEnvelope<WeatherTransitionEvent>& ev ) {
													  sink.fetch_add( ev.sequence, std::memory_order_relaxed );
													  return fx::unit<EventError, EventRuntime>();
												  } ) )
						.run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
				return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
			} ) );
		sched.registerEffectDomain(
			Domain::FractureDeformation, SystemScheduler::preset( Domain::FractureDeformation ),
			fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				auto r = inTick( events::forEachEvent( detachCur,
													   [&]( const EventEnvelope<MemberDetachedEvent>& ev ) {
														   sink.fetch_add( ev.payload.boneIndex,
																		   std::memory_order_relaxed );
														   return fx::unit<EventError, EventRuntime>();
													   } ) )
							 .run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
				return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
			} ) );
		sched.registerEffectDomain(
			Domain::PresentationRender, SystemScheduler::preset( Domain::PresentationRender ),
			fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				sink.fetch_add(
					uint64_t( env.get<TickClockView>().scheduler->alpha( Domain::FluidSimulation ) * 1000.0 ),
					std::memory_order_relaxed );
				return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
			} ) );

		const SimTimeNs frameDtNs = TickRate::hz( 60 ).timeForTick( 1 );
		// Warm up 2 frames + pre-reserve reusable snapshot buffer once.
		sched.stepFrame( frameDtNs );
		sched.stepFrame( frameDtNs );
		SchedulerSnapshot reusableSnap{};
		reusableSnap.busSnapshot.headers.reserve( 16 );
		reusableSnap.busSnapshot.payloadBytes.reserve( 128u * 1024u );
		sched.snapshotInto( reusableSnap );

		gAllocCalls.store( 0, std::memory_order_seq_cst );
		uint32_t parallelWaves = 0;
		for ( int f = 0; f < 60; ++f ) {
			const auto sum = sched.stepFrame( frameDtNs );
			assert( sum.effectErrors == 0 );
			parallelWaves += sum.parallelWaves;
		}
		sched.snapshotInto( reusableSnap );
		sched.restore( reusableSnap );
		const uint64_t hotAllocs = gAllocCalls.load( std::memory_order_seq_cst );
		assert( hotAllocs == 0u );
		if ( enableParallel )
			assert( parallelWaves > 0 );
		assert( sink.load( std::memory_order_relaxed ) > 0 );
	};

	verifyZeroAllocScheduler( false );
	verifyZeroAllocScheduler( true );

	std::printf( "[PASS] B5 negative control: 0 heap allocs across multi-producer publish+flush (>32 & >128), "
				 "stepFrame (serial & parallel) & snapshotInto/restore\n" );
}

// ============================================================================
// Negative Control B6: >48 spawned/exited producer threads sequentially AND >64
// simultaneous live threads concurrently -> ZERO lane aliasing, drops, or corruption!
// Also verifies compact per-channel footprint and O(live) snapshot with staged events.
// ============================================================================
void testB6ManyThreadsNoLaneAliasingAndSpill() {
	// 1. Sequential 80 spawned & exited threads (>48 and >64 lifetime threads) BEFORE a single flush().
	{
		EventBus bus;
		bus.registerEvent<CombatImpactEvent>(); // Capacity = 256
		auto cursor = bus.subscribe<CombatImpactEvent>();

		constexpr uint32_t kSeqThreads = 80;
		constexpr uint32_t kPerThread = 2;
		for ( uint32_t t = 0; t < kSeqThreads; ++t ) {
			std::thread worker( [&, t] {
				for ( uint32_t k = 0; k < kPerThread; ++k ) {
					CombatImpactEvent ev{};
					ev.materialId = uint16_t( t * kPerThread + k );
					ev.energyJ = float( t + 1u );
					const SimTimeNs ts = uint64_t( ( kSeqThreads - 1u - t ) * 4u + k );
					const auto r = bus.tryPublish<CombatImpactEvent>( ts, DomainId( t & 15u ), ev, Entity{},
																	  uint16_t( k ) );
					assert( static_cast<bool>( r ) );
				}
			} );
			worker.join();
		}

		const uint32_t committed = bus.flush();
		assert( committed == kSeqThreads * kPerThread );
		const auto slice = bus.drain( cursor );
		assert( slice.size() == kSeqThreads * kPerThread );

		std::vector<uint8_t> seen( kSeqThreads * kPerThread, 0u );
		for ( size_t i = 0; i < slice.size(); ++i ) {
			const uint16_t id = slice[i].payload.materialId;
			assert( id < seen.size() && seen[id] == 0u );
			seen[id] = 1u;
			if ( i > 0 )
				assert( slice[i - 1].simTimeNs <= slice[i].simTimeNs );
		}
		for ( uint8_t s : seen )
			assert( s == 1u );
	}

	// 2. Concurrent 72 simultaneous live threads (> kMaxConcurrentProducers == 64 -> exercises spill
	// fallback!).
	{
		EventBus bus;
		bus.registerEvent<RigidContactEvent>(); // Capacity = 512
		auto cursor = bus.subscribe<RigidContactEvent>();

		constexpr uint32_t kLiveThreads = 72;
		constexpr uint32_t kPerThread = 4;
		constexpr uint32_t kTotalEvents = kLiveThreads * kPerThread; // 288 <= 512

		std::atomic<uint32_t> readyCount{ 0 };
		std::atomic<bool> go{ false };
		std::vector<std::thread> threads;
		threads.reserve( kLiveThreads );

		for ( uint32_t t = 0; t < kLiveThreads; ++t ) {
			threads.emplace_back( [&, t] {
				readyCount.fetch_add( 1, std::memory_order_release );
				while ( !go.load( std::memory_order_acquire ) )
					std::this_thread::yield();
				for ( uint32_t k = 0; k < kPerThread; ++k ) {
					RigidContactEvent rc{};
					rc.bodyA = uint64_t( t * kPerThread + k );
					rc.bodyB = uint64_t( t );
					rc.energyJ = float( k + 1u );
					const SimTimeNs ts = uint64_t( ( ( kLiveThreads - 1u - t ) * 5u + ( 3u - k ) ) % 131u );
					const auto r = bus.tryPublish<RigidContactEvent>( ts, DomainId( t % 12u ), rc, Entity{},
																	  uint16_t( k ) );
					assert( static_cast<bool>( r ) );
				}
			} );
		}

		while ( readyCount.load( std::memory_order_acquire ) < kLiveThreads )
			std::this_thread::yield();
		go.store( true, std::memory_order_release );
		for ( auto& th : threads )
			th.join();

		const uint32_t committed = bus.flush();
		assert( committed == kTotalEvents );
		const auto slice = bus.drain( cursor );
		assert( slice.size() == kTotalEvents );

		std::vector<uint8_t> seen( kTotalEvents, 0u );
		for ( size_t i = 0; i < slice.size(); ++i ) {
			const uint64_t tag = slice[i].payload.bodyA;
			assert( tag < kTotalEvents && seen[tag] == 0u );
			seen[tag] = 1u;
			if ( i > 0 )
				assert( slice[i - 1].simTimeNs <= slice[i].simTimeNs );
		}
		for ( uint8_t s : seen )
			assert( s == 1u );
	}

	// 3. Compact per-channel footprint + O(live) EventBus::snapshot()/restore() (committed + staged events).
	{
		static_assert( sizeof( EventChannel<CombatImpactEvent> ) < 32u * 1024u,
					   "EventChannel<CombatImpactEvent> must stay compact (~21 KiB vs legacy 209 KiB)" );
		static_assert( sizeof( EventChannel<WeatherTransitionEvent> ) < 8u * 1024u,
					   "EventChannel<WeatherTransitionEvent> must stay compact (~4.7 KiB vs legacy 143 KiB)" );

		EventBus bus;
		bus.registerEvent<CombatImpactEvent>();
		bus.registerEvent<RigidContactEvent>();
		bus.registerEvent<MemberDetachedEvent>();
		bus.registerEvent<FootstepContactEvent>();
		bus.registerEvent<WeatherTransitionEvent>();
		bus.registerEvent<CellBoundaryCrossedEvent>();
		bus.registerEvent<HtnAlertEvent>();
		bus.registerEvent<CheckpointDirtyEvent>();

		auto cursor = bus.subscribe<CombatImpactEvent>();
		for ( uint32_t i = 0; i < 10; ++i ) {
			CombatImpactEvent ev{};
			ev.materialId = uint16_t( i );
			bus.publish<CombatImpactEvent>( uint64_t( 100u + i ), 0, ev );
		}
		assert( bus.flush() == 10u );

		// Stage 5 more events WITHOUT flushing before snapshot!
		for ( uint32_t i = 10; i < 15; ++i ) {
			CombatImpactEvent ev{};
			ev.materialId = uint16_t( i );
			bus.publish<CombatImpactEvent>( uint64_t( 100u + i ), 0, ev );
		}
		const EventBus::Snapshot snap = bus.snapshot();
		// Only 15 live envelopes across 8 channels (~1.2 KiB payload + 8 tiny headers vs 1.4 MiB legacy!).
		assert( snap.byteSize() < 4096u );

		// Diverge bus heavily, then restore snapshot!
		for ( uint32_t i = 0; i < 40; ++i ) {
			CombatImpactEvent ev{};
			ev.materialId = uint16_t( 900u + i );
			bus.publish<CombatImpactEvent>( uint64_t( 500u + i ), 0, ev );
		}
		(void)bus.flush();

		bus.restore( snap );
		assert( bus.flush() == 5u ); // Exactly the 5 restored pending staged events!
		const auto allRestored = bus.drain( cursor );
		assert( allRestored.size() == 15u );
		for ( uint32_t i = 0; i < 15; ++i )
			assert( allRestored[i].payload.materialId == i );
	}

	std::printf( "[PASS] B6 negative control: 80 sequential + 72 concurrent live threads (spill fallback), "
				 "compact channels & O(live) snapshot/restore exact\n" );
}

// ============================================================================
// Microbenchmarks: Empty-Wave Flush, Multi-Event Publish+Flush, Snapshot/Restore,
// and Multi-Domain SystemScheduler Frame Step
// ============================================================================
void benchmarkEventBusAndScheduler() {
	using Clock = std::chrono::steady_clock;
	using Ns = std::chrono::duration<double, std::nano>;
	using Us = std::chrono::duration<double, std::micro>;

	// 1. Empty-wave EventBus::flush() latency across an 8-channel bus.
	{
		EventBus bus;
		bus.registerEvent<CombatImpactEvent>();
		bus.registerEvent<RigidContactEvent>();
		bus.registerEvent<MemberDetachedEvent>();
		bus.registerEvent<FootstepContactEvent>();
		bus.registerEvent<WeatherTransitionEvent>();
		bus.registerEvent<CellBoundaryCrossedEvent>();
		bus.registerEvent<HtnAlertEvent>();
		bus.registerEvent<CheckpointDirtyEvent>();

		constexpr uint32_t kIters = 200'000;
		gAllocCalls.store( 0, std::memory_order_seq_cst );
		uint64_t sink = 0;
		const auto t0 = Clock::now();
		for ( uint32_t i = 0; i < kIters; ++i )
			sink += bus.flush();
		const auto t1 = Clock::now();
		const uint64_t allocs = gAllocCalls.load( std::memory_order_seq_cst );
		assert( sink == 0u && allocs == 0u );

		const double nsPerFlush = Ns( t1 - t0 ).count() / double( kIters );
		std::printf( "[BENCH] Empty-wave EventBus::flush() (8 ch, %u iters): %.2f ns/call (allocs=%llu, "
					 "busRSS=%.1f KiB)\n",
					 kIters, nsPerFlush, static_cast<unsigned long long>( allocs ),
					 double( bus.memoryFootprintBytes() ) / 1024.0 );
	}

	// 2. Multi-event EventBus::publish + flush throughput (ordered Fast Path 1 AND out-of-order >128 merge
	// sort).
	{
		EventBus bus;
		bus.registerEvent<CombatImpactEvent>(); // Capacity = 256
		auto cursor = bus.subscribe<CombatImpactEvent>();

		constexpr uint32_t kBatches = 2000;
		constexpr uint32_t kPerBatch = 160;
		constexpr uint64_t kTotalEvents = uint64_t( kBatches ) * kPerBatch;

		// 2a. Ordered Fast Path 1
		gAllocCalls.store( 0, std::memory_order_seq_cst );
		uint64_t sumOrdered = 0;
		const auto t0 = Clock::now();
		for ( uint32_t b = 0; b < kBatches; ++b ) {
			for ( uint32_t i = 0; i < kPerBatch; ++i ) {
				CombatImpactEvent ev{};
				ev.energyJ = float( i );
				bus.publish<CombatImpactEvent>( uint64_t( b ) * 1000ull + i, 0, ev, Entity{}, uint16_t( i ) );
			}
			sumOrdered += bus.flush();
			(void)bus.drain( cursor );
		}
		const auto t1 = Clock::now();
		const uint64_t allocsOrdered = gAllocCalls.load( std::memory_order_seq_cst );
		assert( sumOrdered == kTotalEvents && allocsOrdered == 0u );

		const double orderedNs = Ns( t1 - t0 ).count();
		const double orderedNsPerEv = orderedNs / double( kTotalEvents );
		const double orderedMEvSec = double( kTotalEvents ) / ( orderedNs * 1e-3 );

		// 2b. Reversed / Out-of-order (>128 merge sort)
		gAllocCalls.store( 0, std::memory_order_seq_cst );
		uint64_t sumUnsorted = 0;
		const auto t2 = Clock::now();
		for ( uint32_t b = 0; b < kBatches; ++b ) {
			for ( uint32_t i = 0; i < kPerBatch; ++i ) {
				CombatImpactEvent ev{};
				ev.energyJ = float( i );
				bus.publish<CombatImpactEvent>( uint64_t( kPerBatch - 1u - i ), DomainId( i & 3u ), ev,
												Entity{}, uint16_t( i ) );
			}
			sumUnsorted += bus.flush();
			(void)bus.drain( cursor );
		}
		const auto t3 = Clock::now();
		const uint64_t allocsUnsorted = gAllocCalls.load( std::memory_order_seq_cst );
		assert( sumUnsorted == kTotalEvents && allocsUnsorted == 0u );

		const double unsortedNs = Ns( t3 - t2 ).count();
		const double unsortedNsPerEv = unsortedNs / double( kTotalEvents );
		const double unsortedMEvSec = double( kTotalEvents ) / ( unsortedNs * 1e-3 );

		std::printf( "[BENCH] EventBus publish+flush (ordered FP1, %u/batch): %.2f ns/event (%.2f M ev/s, "
					 "allocs=%llu)\n",
					 kPerBatch, orderedNsPerEv, orderedMEvSec,
					 static_cast<unsigned long long>( allocsOrdered ) );
		std::printf( "[BENCH] EventBus publish+flush (out-of-order >128 merge, %u/batch): %.2f ns/event "
					 "(%.2f M ev/s, allocs=%llu)\n",
					 kPerBatch, unsortedNsPerEv, unsortedMEvSec,
					 static_cast<unsigned long long>( allocsUnsorted ) );
	}

	// 3. SystemScheduler::snapshot() + restore() AND reusable snapshotInto() + restore() latency.
	{
		EventBus bus;
		bus.registerEvent<CombatImpactEvent>();
		bus.registerEvent<RigidContactEvent>();
		bus.registerEvent<MemberDetachedEvent>();
		bus.registerEvent<FootstepContactEvent>();
		bus.registerEvent<WeatherTransitionEvent>();
		bus.registerEvent<CellBoundaryCrossedEvent>();
		bus.registerEvent<HtnAlertEvent>();
		bus.registerEvent<CheckpointDirtyEvent>();

		SystemScheduler sched( bus, false );
		sched.registerEffectDomain( Domain::InputControl, SystemScheduler::preset( Domain::InputControl ),
									fx::defer<TickOutcome, TickError, TickEnv>( []( const TickEnv& env ) {
										CombatImpactEvent ev{};
										ev.energyJ = 10.f;
										auto r = inTick( events::emit( ev ) ).run( env );
										if ( !r )
											return fx::Result<TickOutcome, TickError>::failure( r.error() );
										return fx::Result<TickOutcome, TickError>::success(
											TickOutcome::keepRunning() );
									} ) );
		sched.registerEffectDomain( Domain::RigidPhysics, SystemScheduler::preset( Domain::RigidPhysics ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::FluidSimulation, SystemScheduler::preset( Domain::FluidSimulation ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::GasAtmosphere, SystemScheduler::preset( Domain::GasAtmosphere ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::AiHtnPlanning, SystemScheduler::preset( Domain::AiHtnPlanning ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::WeatherClouds, SystemScheduler::preset( Domain::WeatherClouds ),
									keepRunningEffect() );

		// Seed ~60 live committed events across 8 registered channels.
		sched.advanceTo( TickRate::hz( 60 ).timeForTick( 30 ) );

		constexpr uint32_t kIters = 1000;
		SchedulerSnapshot snap{};
		sched.snapshotInto( snap );
		const size_t snapBytes = snap.busSnapshot.byteSize();

		// 3a. Reusable snapshotInto + restore (0 allocs)
		gAllocCalls.store( 0, std::memory_order_seq_cst );
		const auto t0 = Clock::now();
		for ( uint32_t i = 0; i < kIters; ++i ) {
			sched.snapshotInto( snap );
			sched.restore( snap );
		}
		const auto t1 = Clock::now();
		const uint64_t reuseAllocs = gAllocCalls.load( std::memory_order_seq_cst );
		assert( reuseAllocs == 0u );

		// 3b. Fresh snapshot() + restore()
		const auto t2 = Clock::now();
		for ( uint32_t i = 0; i < kIters; ++i ) {
			const SchedulerSnapshot fresh = sched.snapshot();
			sched.restore( fresh );
		}
		const auto t3 = Clock::now();

		const double reuseNs = Ns( t1 - t0 ).count() / double( kIters );
		const double freshNs = Ns( t3 - t2 ).count() / double( kIters );
		std::printf( "[BENCH] SystemScheduler snapshot+restore (8 ch, 60 live ev, %zu B): reuse=%.1f ns/pair "
					 "(allocs=%llu), fresh=%.1f ns/pair\n",
					 snapBytes, reuseNs, static_cast<unsigned long long>( reuseAllocs ), freshNs );
	}

	// 4. Multi-domain fixed + event-driven SystemScheduler::stepFrame() us/frame (0 allocs).
	auto benchStepFrame = []( bool enableParallel, const char* label ) {
		EventBus bus;
		bus.registerEvent<CombatImpactEvent>();
		bus.registerEvent<RigidContactEvent>();
		bus.registerEvent<WeatherTransitionEvent>();
		bus.registerEvent<MemberDetachedEvent>();

		auto impactCur = bus.subscribe<CombatImpactEvent>();
		auto rigidCur = bus.subscribe<RigidContactEvent>();
		auto weatherCur = bus.subscribe<WeatherTransitionEvent>();
		auto detachCur = bus.subscribe<MemberDetachedEvent>();

		SystemScheduler sched( bus, enableParallel );
		sched.wakeOnEvent<MemberDetachedEvent>( Domain::FractureDeformation );

		std::atomic<uint64_t> sink{ 0 };
		sched.registerEffectDomain( Domain::InputControl, SystemScheduler::preset( Domain::InputControl ),
									fx::defer<TickOutcome, TickError, TickEnv>( []( const TickEnv& env ) {
										if ( ( env.get<TickClockView>().domainTick & 3u ) == 0u ) {
											CombatImpactEvent ev{};
											ev.energyJ = 25.f;
											auto r = inTick( events::emit( ev ) ).run( env );
											if ( !r )
												return fx::Result<TickOutcome, TickError>::failure( r.error() );
										}
										return fx::Result<TickOutcome, TickError>::success(
											TickOutcome::keepRunning() );
									} ) );
		sched.registerEffectDomain( Domain::RigidPhysics, SystemScheduler::preset( Domain::RigidPhysics ),
									fx::defer<TickOutcome, TickError, TickEnv>( []( const TickEnv& env ) {
										const auto& clk = env.get<TickClockView>();
										if ( clk.substepIndex == 1 && ( clk.domainTick % 4u ) == 0u ) {
											RigidContactEvent rc{};
											rc.bodyA = clk.domainTick;
											auto r = inTick( events::emit( rc ) ).run( env );
											if ( !r )
												return fx::Result<TickOutcome, TickError>::failure( r.error() );
										}
										return fx::Result<TickOutcome, TickError>::success(
											TickOutcome::keepRunning() );
									} ) );
		sched.registerEffectDomain( Domain::AnimationIK, SystemScheduler::preset( Domain::AnimationIK ),
									keepRunningEffect() );
		sched.registerEffectDomain( Domain::FluidSimulation, SystemScheduler::preset( Domain::FluidSimulation ),
									keepRunningEffect() );
		sched.registerEffectDomain(
			Domain::AudioHaptics, SystemScheduler::preset( Domain::AudioHaptics ),
			fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				auto r =
					inTick( events::forEachEvent( rigidCur,
												  [&]( const EventEnvelope<RigidContactEvent>& ev ) {
													  sink.fetch_add( ev.sequence, std::memory_order_relaxed );
													  return fx::unit<EventError, EventRuntime>();
												  } ) )
						.run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
				return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
			} ) );
		sched.registerEffectDomain( Domain::GasAtmosphere, SystemScheduler::preset( Domain::GasAtmosphere ),
									keepRunningEffect() );
		sched.registerEffectDomain(
			Domain::AiHtnPlanning, SystemScheduler::preset( Domain::AiHtnPlanning ),
			fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				auto r =
					inTick( events::forEachEvent( impactCur,
												  [&]( const EventEnvelope<CombatImpactEvent>& ev ) {
													  sink.fetch_add( ev.sequence, std::memory_order_relaxed );
													  MemberDetachedEvent d{};
													  d.boneIndex = 1;
													  return events::emitIf( ( ev.sequence & 7u ) == 0u, d );
												  } ) )
						.run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
				return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
			} ) );
		sched.registerEffectDomain( Domain::WeatherClouds, SystemScheduler::preset( Domain::WeatherClouds ),
									fx::defer<TickOutcome, TickError, TickEnv>( []( const TickEnv& env ) {
										WeatherTransitionEvent w{};
										w.rainIntensity = 0.4f;
										auto r = inTick( events::emit( w ) ).run( env );
										if ( !r )
											return fx::Result<TickOutcome, TickError>::failure( r.error() );
										return fx::Result<TickOutcome, TickError>::success(
											TickOutcome::keepRunning() );
									} ) );
		sched.registerEffectDomain(
			Domain::ThermalTransfer, SystemScheduler::preset( Domain::ThermalTransfer ),
			fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				auto r =
					inTick( events::forEachEvent( weatherCur,
												  [&]( const EventEnvelope<WeatherTransitionEvent>& ev ) {
													  sink.fetch_add( ev.sequence, std::memory_order_relaxed );
													  return fx::unit<EventError, EventRuntime>();
												  } ) )
						.run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
				return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
			} ) );
		sched.registerEffectDomain(
			Domain::FractureDeformation, SystemScheduler::preset( Domain::FractureDeformation ),
			fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				auto r = inTick( events::forEachEvent( detachCur,
													   [&]( const EventEnvelope<MemberDetachedEvent>& ev ) {
														   sink.fetch_add( ev.payload.boneIndex,
																		   std::memory_order_relaxed );
														   return fx::unit<EventError, EventRuntime>();
													   } ) )
							 .run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
				return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
			} ) );
		sched.registerEffectDomain( Domain::PresentationRender,
									SystemScheduler::preset( Domain::PresentationRender ),
									keepRunningEffect() );

		const SimTimeNs frameDtNs = TickRate::hz( 60 ).timeForTick( 1 );
		// Warm up 4 frames.
		for ( int f = 0; f < 4; ++f )
			sched.stepFrame( frameDtNs );

		constexpr uint32_t kFrames = 240;
		gAllocCalls.store( 0, std::memory_order_seq_cst );
		uint64_t totalTicks = 0;
		uint64_t totalWaves = 0;
		const auto t0 = Clock::now();
		for ( uint32_t f = 0; f < kFrames; ++f ) {
			const auto sum = sched.stepFrame( frameDtNs );
			assert( sum.effectErrors == 0 );
			totalTicks += sum.totalTicks;
			totalWaves += sum.parallelWaves;
		}
		const auto t1 = Clock::now();
		const uint64_t allocs = gAllocCalls.load( std::memory_order_seq_cst );
		assert( allocs == 0u && totalTicks > 0 && sink.load( std::memory_order_relaxed ) > 0 );

		const double usPerFrame = Us( t1 - t0 ).count() / double( kFrames );
		std::printf( "[BENCH] SystemScheduler::stepFrame [%s] (11 domains, %u frames): %.2f us/frame "
					 "(ticks=%llu, parallelWaves=%llu, allocs=%llu)\n",
					 label, kFrames, usPerFrame, static_cast<unsigned long long>( totalTicks ),
					 static_cast<unsigned long long>( totalWaves ), static_cast<unsigned long long>( allocs ) );
	};

	benchStepFrame( false, "serial" );
	benchStepFrame( true, "parallel" );
}

} // namespace

int main() {
	testAlgebraicEffectsAndEnv();
	testExactMultiRateEffectClocks();
	testTypedEffectEventPipelinesAndEntityCascade();
	testParallelDeterminismAndRollbackSnapshot();
	testInterpolationCatchUpAndEffectErrorControls();
	testB4ParallelErrorHandlerDeterministicAndRaceFree();
	testB5ZeroAllocPublishFlushAndStepFrame();
	testB6ManyThreadsNoLaneAliasingAndSpill();
	benchmarkEventBusAndScheduler();
	std::printf( "ALL EventTickSchedulerTest CHECKS PASSED\n" );
	return 0;
}
