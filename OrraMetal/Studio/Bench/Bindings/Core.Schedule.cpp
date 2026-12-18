// Core: when each system ticks and in what order, how wide a wave of work is, and the small clocks beside them.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Deadlines.hpp"
#include "Engine/Core/Engine.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Core/SystemScheduler.hpp"

namespace core = engine::core;
namespace events = engine::events;
namespace fx = engine::fx;
namespace jobs = engine::jobs;
namespace tick = engine::tick;

namespace {

// --- The schedule of one advance --------------------------------------------------------------------------
// Every domain is the engine's own preset. A tick writes itself down as an event, which the bus commits at the
// barrier after its wave: so the bus's sequence is the order the scheduler ran them in, whatever thread each ran
// on, and how many it could see when it ran says which wave it was in.

struct Ticked {
	uint64_t domainTick = 0, dtNs = 0;
	uint32_t substepIndex = 0, substepCount = 1, ticksCommittedBefore = 0;
	bool wokenByEvent = false;
};

// A blow that lands in the combat tick, which the fracture and audio domains are woken by.
struct Impact {
	float energyJ = 0.f;
};

struct Advance {
	double advanceMs = 1000. / 60.;
	// The combat tick, counted from nought, in which the blow lands. None when negative.
	int32_t impactAtCombatTick = 1;
};

struct Tick {
	uint64_t sequence = 0, simTimeNs = 0;
	tick::Domain domain{};
	uint64_t domainTick = 0, dtNs = 0;
	uint32_t substepIndex = 0, substepCount = 1, ticksCommittedBefore = 0;
	bool wokenByEvent = false;
};

// What the scheduler counts of one domain, without the processor times.
struct Clock {
	tick::Domain domain{};
	uint64_t ticksExecuted = 0, eventWakeups = 0, clampedSteps = 0, parallelDispatches = 0, effectErrors = 0;
	bool asleep = false;
};

struct Scheduled {
	tick::AdvanceSummary summary;
	std::vector<Tick> ticks;
	std::vector<Clock> domains;
};

[[nodiscard]] auto ticking( events::EventCursor<Ticked> from, int32_t impactAtTick ) {
	return fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>( [from, impactAtTick]( const tick::TickEnv& env ) {
		using Outcome = fx::Result<tick::TickOutcome, tick::TickError>;
		const tick::TickClockView& clock = env.get<tick::TickClockView>();
		const events::EventRuntime& runtime = env.get<events::EventRuntime>();
		Ticked ticked{ clock.domainTick, clock.dtNs, clock.substepIndex, clock.substepCount, 0u, clock.wokenByEvent };
		if ( const auto visible = runtime.bus->tryPeek<Ticked>( from ) )
			ticked.ticksCommittedBefore = uint32_t( visible.value().size() );
		if ( const auto told = tick::inTick( events::emit( ticked ) ).run( env ); !told )
			return Outcome::failure( told.error() );
		if ( impactAtTick >= 0 && clock.domainTick == uint64_t( impactAtTick ) ) {
			if ( const auto told = tick::inTick( events::emit( Impact{ 80.f } ) ).run( env ); !told )
				return Outcome::failure( told.error() );
		}
		return Outcome::success( tick::TickOutcome::keepRunning() );
	} );
}

[[nodiscard]] std::vector<Clock> clocksOf( const tick::SystemScheduler& scheduler ) {
	std::vector<Clock> out;
	for ( events::DomainId id = 0; id < tick::domainId( tick::Domain::Count ); ++id ) {
		const tick::DomainStats stats = scheduler.stats( id );
		out.push_back( { tick::Domain( id ), stats.ticksExecuted, stats.eventWakeups, stats.clampedSteps,
						 stats.parallelDispatches, stats.effectErrors, stats.asleep } );
	}
	return out;
}

// --- The engine's host over frames ---------------------------------------------------------------------------

struct Shown {
	double frameMs = 1000. / 60.;
};

struct Host {
	core::DecimaEngineHost engine;

	explicit Host( const core::EngineConfig& config ) : engine( config ) {
		for ( events::DomainId id = 0; id < tick::domainId( tick::Domain::Count ); ++id )
			engine.registerDomain( tick::Domain( id ), engine.scheduler().presetFor( tick::Domain( id ) ),
								   tick::keepRunningEffect() );
	}
};

struct Advanced {
	tick::AdvanceSummary summary;
	uint64_t frame = 0;
	// The fastest and the slowest of the fixed domains, and how far each is between two of its ticks.
	Clock rigidPhysics, thermalEvaporation;
	double rigidPhysicsAlpha = 0., thermalEvaporationAlpha = 0.;
	std::vector<Clock> domains;
};

// --- How wide a wave is -----------------------------------------------------------------------------------------

// A loop cut into slices. Thirty-one is the header's own small wave, the blocks of a head of hair.
struct Wave {
	uint32_t slices = 31;
	core::ExecutionTier tier = core::ExecutionTier::Auto;
	// A caller's own limit for workerCeiling, where nought asks for the tier's.
	uint32_t requestedWorkers = 0;
};

struct Width {
	uint32_t parallelWorkers = 0, barrierWorkers = 0, workerCeiling = 0;
	uint64_t workerCount = 0, superCoreCount = 0;
};

struct Request {
	uint32_t requestedThreads = 8;
	core::ExecutionTier tier = core::ExecutionTier::Auto;
};

struct Granted {
	uint32_t resolvedThreads = 0, maxThreads = 0, superThreads = 0, perfThreads = 0;
	uint32_t dynamicChunkDivisorPerWorker = 0;
	core::ExecutionTier defaultExecutionTier{};
	core::CpuTopology topology;
};

// --- A calendar of one owner --------------------------------------------------------------------------------------
// The observers and the hours of the engine's own test, but for the eye, whose second wake is later here so that
// the calendar has something left after the first tick that is due.

enum class Observer : uint16_t { Town, Cover, Eye, Camera, Count };

struct Calendar {
	uint32_t cameraAtTick = 8, townAtTick = 12, townAgainAtTick = 8, eyeAtTick = 34, eyeAgainAtTick = 20, coverAtTick = 12;
	// While the town is dispatched it wakes the cover for the same tick, which a later key may be.
	bool townWakesCover = true;
	// And itself for the same tick, which no key may.
	bool townWakesItself = false;
	bool cancelEye = false;
	uint32_t throughTick = 9;
};

struct Ran {
	Observer observer{};
	uint64_t atTick = 0;
};

struct Dispatched {
	std::vector<Ran> ran;
	// The next deadline after the advance, when there is one, and whoever still waits for theirs.
	std::optional<uint64_t> firstTick;
	std::vector<Ran> pending;
};

// --- Samples of the fixed step ---------------------------------------------------------------------------------------

// A display that is not a multiple of the simulation's 120 Hz, so that a frame is one tick or two.
struct Elapsed {
	double frameSeconds = 1. / 72.;
};

// What the owner carries from one delivery to the next, in millionths of a tick.
struct Carried {
	double remainder = 0.;
};

const orra::bench::Bound schedule{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Core/SystemScheduler.hpp", "Multi-rate tick order and conflict-free waves" )
		.config<tick::SystemSchedulerConfig>()
		.input<Advance>()
		.limit( "advanceMs", 0., 1000. )
		.limit( "impactAtCombatTick", -1, 16 )
		.answer( []( const Advance& in, const tick::SystemSchedulerConfig& config ) {
			events::EventBus bus;
			bus.registerEvent<Ticked>();
			const auto from = bus.subscribe<Ticked>();
			tick::SystemScheduler scheduler( bus, config );
			for ( events::DomainId id = 0; id < tick::domainId( tick::Domain::Count ); ++id ) {
				const tick::Domain domain{ id };
				scheduler.registerEffectDomain( domain, scheduler.presetFor( domain ),
												ticking( from, domain == tick::Domain::InputCombat ? in.impactAtCombatTick : -1 ) );
			}
			scheduler.wireEvent<Impact>( tick::Domain::InputCombat, tick::Domain::FractureDeformation, "Impact" );
			scheduler.wireEvent<Impact>( tick::Domain::InputCombat, tick::Domain::AudioHaptics, "Impact" );

			Scheduled out;
			out.summary = scheduler.stepFrame( events::SimTimeNs( in.advanceMs * 1e6 ) );
			auto cursor = from;
			bus.drain<Ticked>( cursor ).forEach( [&]( const events::EventEnvelope<Ticked>& event ) {
				out.ticks.push_back( { event.sequence, event.simTimeNs, tick::Domain( event.sourceDomain ), event.payload.domainTick,
									   event.payload.dtNs, event.payload.substepIndex, event.payload.substepCount,
									   event.payload.ticksCommittedBefore, event.payload.wokenByEvent } );
			} );
			out.domains = clocksOf( scheduler );
			return out;
		} )
		.sweep( "advanceMs", 0., 100. );

	bind.at( "OrraMetal/Engine/Core/Engine.hpp", "Engine host frame advance with catch-up clamping" )
		.config<core::EngineConfig>()
		.input<Shown>()
		.limit( "frameMs", 0., 1000. )
		.make( []( const core::EngineConfig& config ) { return std::make_unique<Host>( config ); } )
		.step( []( Host& host, const Shown& in ) {
			Advanced out;
			out.summary = host.engine.advanceFrame( in.frameMs * 1e-3 );
			out.frame = host.engine.currentFrame();
			const tick::SystemScheduler& scheduler = host.engine.scheduler();
			out.domains = clocksOf( scheduler );
			out.rigidPhysics = out.domains[tick::domainId( tick::Domain::RigidPhysics )];
			out.thermalEvaporation = out.domains[tick::domainId( tick::Domain::ThermalEvaporation )];
			out.rigidPhysicsAlpha = scheduler.alpha( tick::Domain::RigidPhysics );
			out.thermalEvaporationAlpha = scheduler.alpha( tick::Domain::ThermalEvaporation );
			return out;
		} )
		// A display at 72 Hz, three frames of a fifth of a second each, and on.
		.over( "frameMs", { { 0., 1000. / 72. }, { 2., 1000. / 72. }, { 2., 200. }, { 2.04, 200. }, { 2.04, 1000. / 72. } } )
		.during( 4., 72. );

	bind.at( "OrraMetal/Engine/Core/Jobs.hpp", "Parallel wave width by slice count" )
		.input<Wave>()
		.limit( "slices", 0, 4096 )
		.limit( "requestedWorkers", 0, 64 )
		.answer( []( const Wave& in ) {
			return Width{ jobs::parallelWorkers( in.slices, in.tier ), jobs::barrierWorkers( in.slices ),
						  jobs::workerCeiling( in.requestedWorkers, in.tier ), jobs::workerCount(), jobs::superCoreCount() };
		} )
		.sweep( "slices", 0, 128 );

	bind.at( "OrraMetal/Engine/Core/AllCoreRuntime.hpp", "Thread grant by request and execution tier" )
		.input<Request>()
		.limit( "requestedThreads", 0, 64 )
		.answer( []( const Request& in ) {
			const core::AllCoreTeam& team = core::allCoreTeam();
			return Granted{ team.resolveThreads( in.requestedThreads, in.tier ), team.maxThreads(), team.superThreads(),
							team.perfThreads(), team.dynamicChunkDivisorPerWorker(), team.defaultExecutionTier(), team.topology() };
		} )
		.sweep( "requestedThreads", 0, 32 );

	bind.at( "OrraMetal/Engine/Core/Deadlines.hpp", "Per-owner deadline heap dispatch order" )
		.input<Calendar>()
		.limit( "throughTick", 0, 64 )
		.answer( []( const Calendar& in ) {
			core::Deadlines<Observer> due;
			due.wake( Observer::Camera, in.cameraAtTick );
			due.wake( Observer::Town, in.townAtTick );
			due.wake( Observer::Town, in.townAgainAtTick );
			due.wake( Observer::Eye, in.eyeAtTick );
			due.wake( Observer::Eye, in.eyeAgainAtTick );
			due.wake( Observer::Cover, in.coverAtTick );
			if ( in.cancelEye )
				due.cancel( Observer::Eye );

			Dispatched out;
			due.through( in.throughTick, [&]( Observer key, uint64_t at ) {
				out.ran.push_back( { key, at } );
				if ( key == Observer::Town && in.townWakesCover )
					due.wake( Observer::Cover, at );
				if ( key == Observer::Town && in.townWakesItself )
					due.wake( Observer::Town, at );
			} );
			if ( due.first() != core::Deadlines<Observer>::never )
				out.firstTick = due.first();
			for ( unsigned i = 0; i < unsigned( Observer::Count ); ++i ) {
				if ( due.pending( Observer( i ) ) )
					out.pending.push_back( { Observer( i ), due.when( Observer( i ) ) } );
			}
			return out;
		} )
		.sweep( "throughTick", 0, 40 );

	bind.at( "OrraMetal/Engine/Core/SimulationTime.hpp", "Fixed-step samples from elapsed frame time" )
		.input<Elapsed>()
		.make( []() { return Carried{}; } )
		.step( []( Carried& carried, const Elapsed& in ) {
			const core::SimulationSpan::Samples samples = core::SimulationSpan::seconds( in.frameSeconds ).split( carried.remainder );
			carried.remainder = samples.remainder;
			return samples;
		} )
		// A hitch of a tenth of a second, and on. More than a second in one delivery is refused.
		.over( "frameSeconds", { { 0., 1. / 72. }, { 1., 1. / 72. }, { 1., .1 }, { 1.05, .1 }, { 1.05, 1. / 72. } } )
		.during( 2., 72. );
} };

} // namespace
