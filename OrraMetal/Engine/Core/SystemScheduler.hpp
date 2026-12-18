#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Jobs.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <functional>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::tick {

using events::DomainId;
using events::EventBus;
using events::EventError;
using events::EventRuntime;
using events::kSecondNs;
using events::SimTimeNs;

inline constexpr size_t kMaxDomains = events::kMaxWakeDomains;
inline constexpr SimTimeNs kNeverNs = std::numeric_limits<SimTimeNs>::max();

// Canonical Engine-generic independent tick domains for Orra's multi-rate scheduler.
// Each system owns its natural simulation cadence (or 0 Hz event-driven wake)
// instead of being jammed onto one monolithic 120 Hz lockstep loop.
// Numeric slot IDs 0..12 remain stable across saves, event streams, and replay tapes;
// application/product-specific domains register openly at IDs >= kFirstApplicationDomainId.
enum class Domain : DomainId {
	InputControl = 0,		  // 120 Hz fixed: device input, control intent, action dispatch
	RigidPhysics = 1,		  // 120 Hz fixed (w/ 240 Hz substeps): multi-body rigid dynamics
	AnimationIK = 2,		  // 120 Hz fixed: skeletal animation, IK, procedural pose
	FluidSimulation = 3,	  // 60 Hz fixed (sleep-on-calm): continuum & shallow-water fluid simulation
	AudioHaptics = 4,		  // 60 Hz fixed + event wakeup: spatial audio & haptics
	GasAtmosphere = 5,		  // 30 Hz fixed: 3D Navier-Stokes wind, smoke, vapor advection
	AiHtnPlanning = 6,		  // 20 Hz fixed + immediate event wakeup: AI planning & perception
	ProceduralStreaming = 7,  // 15 Hz fixed + cell-crossing wakeup: world streaming & placement
	WeatherClouds = 8,		  // 10 Hz fixed + wakeup: sky, clouds & environment climate
	ThermalTransfer = 9,	  // 2 Hz fixed: thermodynamics, heat transfer & phase change
	FractureDeformation = 10, // 0 Hz event-driven: fracture bursts, structural collapse, deformation
	CheckpointIO = 11,		  // 0 Hz event-driven: async background persistence serialization
	PresentationRender = 12,  // Variable display rate: camera optics, visibility, DRS, presentation
	Count = 13
};

inline constexpr DomainId kFirstApplicationDomainId = static_cast<DomainId>( Domain::Count );

constexpr DomainId domainId( Domain d ) noexcept {
	return static_cast<DomainId>( d );
}

// Compile-time Event Contract metadata for declarative domain wiring.
template <class... Events> struct Emits {};
template <class... Events> struct Consumes {};
template <class EmitList, class ConsumeList> struct DomainContract {
	using Emitted = EmitList;
	using Consumed = ConsumeList;
};

// Resource access bitmask for conflict-free parallel DAG execution of domains
// whose independent clocks coincide at the same causal timestamp.
// Bits 0..15 are Engine-generic resources; bits 16..63 are open for application-registered resources.
enum class Resource : uint64_t {
	None = 0,
	EntityStructure = 1ull << 0,
	InputState = 1ull << 1,
	ControlState = 1ull << 2,
	RigidBodies = 1ull << 3,
	AnimationPose = 1ull << 4,
	FluidField = 1ull << 5,
	GasField = 1ull << 6,
	AiWorldState = 1ull << 7,
	WeatherState = 1ull << 8,
	ThermalState = 1ull << 9,
	DeformationField = 1ull << 10,
	StreamingWorld = 1ull << 11,
	AudioState = 1ull << 12,
	CheckpointState = 1ull << 13,
	RenderState = 1ull << 14,
	All = ~uint64_t( 0 )
};

inline constexpr uint32_t kFirstApplicationResourceBit = 16u;

[[nodiscard]] constexpr uint64_t applicationResourceBit( uint32_t appBitIndex ) noexcept {
	return ( appBitIndex < ( 64u - kFirstApplicationResourceBit ) )
			   ? ( uint64_t( 1 ) << ( kFirstApplicationResourceBit + appBitIndex ) )
			   : 0ull;
}

constexpr uint64_t mask( Resource r ) noexcept {
	return static_cast<uint64_t>( r );
}
constexpr uint64_t operator|( Resource a, Resource b ) noexcept {
	return mask( a ) | mask( b );
}
constexpr uint64_t operator|( uint64_t a, Resource b ) noexcept {
	return a | mask( b );
}

// Exact rational tick rate (e.g. 120/1 Hz, 60/1 Hz, 24000/1001 Hz, or 0/1 for EventDriven).
// Uses 128-bit closed-form integer division for ZERO cumulative floating-point drift across centuries.
struct TickRate {
	uint32_t numerator = 0;
	uint32_t denominator = 1;

	static constexpr TickRate hz( uint32_t hertz ) noexcept { return { hertz, 1 }; }
	static constexpr TickRate rational( uint32_t num, uint32_t den ) noexcept { return { num, den }; }
	static constexpr TickRate eventDriven() noexcept { return { 0, 1 }; }

	constexpr bool isPeriodic() const noexcept { return numerator > 0 && denominator > 0; }
	constexpr double hertz() const noexcept {
		return denominator ? double( numerator ) / double( denominator ) : 0.0;
	}
	constexpr double nominalStepSeconds() const noexcept {
		return isPeriodic() ? double( denominator ) / double( numerator ) : 0.0;
	}

	constexpr SimTimeNs timeForTick( uint64_t tickIndex ) const noexcept {
		if ( !isPeriodic() )
			return kNeverNs;
		const __uint128_t num =
			__uint128_t( tickIndex ) * __uint128_t( kSecondNs ) * __uint128_t( denominator );
		return static_cast<SimTimeNs>( num / __uint128_t( numerator ) );
	}
};

enum class TickMode : uint8_t {
	FixedRate,	   // Periodic rational Hz clock with interpolation alpha
	Substepped,	   // Periodic rational Hz with N deterministic inner substeps
	EventDriven,   // 0 Hz baseline; executes ONLY when woken by subscribed EventBus events
	VariableFrame, // Runs once per presentation frame with actual frame dt and domain alphas
};

enum class TickAction : uint8_t {
	Continue,	 // Schedule next periodic tick (or return to sleep if EventDriven; active every frame if VariableFrame)
	Sleep,		 // Put periodic or VariableFrame domain to sleep until woken by a subscribed EventBus event or wake()
	DeferToNext, // Schedule at explicitNextNs (absolute simulation timestamp)
	DeferAfter,	 // Schedule after explicitNextNs delay from the current tick timestamp
};

struct TickOutcome {
	TickAction action = TickAction::Continue;
	SimTimeNs explicitNextNs = kNeverNs;

	static constexpr TickOutcome keepRunning() noexcept { return { TickAction::Continue, kNeverNs }; }
	static constexpr TickOutcome sleepUntilEvent() noexcept { return { TickAction::Sleep, kNeverNs }; }
	static constexpr TickOutcome wakeAt( SimTimeNs ns ) noexcept { return { TickAction::DeferToNext, ns }; }
	static constexpr TickOutcome wakeAfter( SimTimeNs delayNs ) noexcept {
		return { TickAction::DeferAfter, delayNs };
	}
};

enum class TickErrorKind : uint8_t {
	None,
	EventFault,
	DomainFault,
	BudgetExceeded,
};

struct TickError {
	TickErrorKind kind = TickErrorKind::None;
	EventError eventError = EventError::HandlerFault;
	DomainId domain = 0;
	uint32_t code = 0;

	static constexpr TickError fromEvent( EventError e, DomainId d = 0 ) noexcept {
		return { TickErrorKind::EventFault, e, d, uint32_t( e ) };
	}
	static constexpr TickError domainFault( DomainId d, uint32_t c = 1 ) noexcept {
		return { TickErrorKind::DomainFault, EventError::HandlerFault, d, c };
	}
};

struct DomainConfig {
	DomainId id = 0;
	std::string_view name = "Unnamed";
	TickMode mode = TickMode::FixedRate;
	TickRate rate = TickRate::hz( 60 );
	uint32_t substeps = 1;		  // Used when mode == Substepped
	uint32_t maxCatchUpSteps = 4; // Spiral-of-death bound per advance()
	uint16_t priority = 100;	  // Deterministic tie-breaker at identical simTimeNs
	uint64_t reads = 0;			  // Resource read mask for parallel wave partitioning
	uint64_t writes = 0;		  // Resource write mask for parallel wave partitioning
	bool startAsleep = false;	  // Sleeps until woken by event or explicit wake()
	bool parallelSafe = true;	  // Eligible for concurrent wave execution
	bool asyncIOLane = false;	  // Dispatch on dedicated background I/O worker lane
};

struct SystemSchedulerConfig {
	bool allowParallel = true;
	bool measureCpuTelemetry = false;
	double ewmaAlpha = 0.125;
	uint32_t inputControlHz = 120u;
	uint32_t rigidPhysicsHz = 120u;
	uint32_t rigidPhysicsSubsteps = 2u;
	uint32_t animationIkHz = 120u;
	uint32_t fluidSimulationHz = 60u;
	uint32_t audioHapticsHz = 60u;
	uint32_t gasAtmosphereHz = 30u;
	uint32_t aiHtnPlanningHz = 20u;
	uint32_t proceduralStreamingHz = 15u;
	uint32_t weatherCloudsHz = 10u;
	uint32_t thermalTransferHz = 2u;
	uint32_t defaultMaxCatchUpSteps = 4u;
	uint32_t maxCausalIterations = 4096u;
	uint32_t maxDomains = static_cast<uint32_t>( kMaxDomains );

	[[nodiscard]] static engine::core::ConfigResult<SystemSchedulerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SystemSchedulerConfig cfg{};
		cfg.allowParallel = r.requireBool( "allow_parallel" );
		cfg.measureCpuTelemetry = r.requireBool( "measure_cpu_telemetry" );
		cfg.ewmaAlpha = r.requireDouble( "ewma_alpha", 1e-9, 1.0 );
		constexpr uint32_t kMaxHz = 1'000'000'000u;
		cfg.inputControlHz = r.requireUintAtLeast( "input_control_hz", 1u, kMaxHz );
		cfg.rigidPhysicsHz = r.requireUintAtLeast( "rigid_physics_hz", 1u, kMaxHz );
		cfg.rigidPhysicsSubsteps = r.requireUintAtLeast( "rigid_physics_substeps", 1u );
		cfg.animationIkHz = r.requireUintAtLeast( "animation_ik_hz", 1u, kMaxHz );
		cfg.fluidSimulationHz = r.requireUintAtLeast( "fluid_simulation_hz", 1u, kMaxHz );
		cfg.audioHapticsHz = r.requireUintAtLeast( "audio_haptics_hz", 1u, kMaxHz );
		cfg.gasAtmosphereHz = r.requireUintAtLeast( "gas_atmosphere_hz", 1u, kMaxHz );
		cfg.aiHtnPlanningHz = r.requireUintAtLeast( "ai_htn_planning_hz", 1u, kMaxHz );
		cfg.proceduralStreamingHz = r.requireUintAtLeast( "procedural_streaming_hz", 1u, kMaxHz );
		cfg.weatherCloudsHz = r.requireUintAtLeast( "weather_clouds_hz", 1u, kMaxHz );
		cfg.thermalTransferHz = r.requireUintAtLeast( "thermal_transfer_hz", 1u, kMaxHz );
		cfg.defaultMaxCatchUpSteps = r.requireUintAtLeast( "default_max_catch_up_steps", 1u );
		cfg.maxCausalIterations = r.requireUintAtLeast( "max_causal_iterations", 1u );
		cfg.maxDomains = r.requireUintAtLeast( "max_domains", 1u, 65535u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SystemSchedulerConfig>( std::move( st ).error() );
		return engine::core::configOk<SystemSchedulerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SystemSchedulerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SystemSchedulerConfig>( "Core/SystemScheduler" );
	}
};

class SystemScheduler;

// Immutable tick clock metadata capability passed inside TickEnv.
struct TickClockView {
	DomainId domain = 0;
	SimTimeNs simTimeNs = 0;
	SimTimeNs dtNs = 0;
	double dtSeconds = 0.0;
	uint64_t domainTick = 0;
	uint32_t substepIndex = 0;
	uint32_t substepCount = 1;
	bool wokenByEvent = false;
	const SystemScheduler* scheduler = nullptr;
};

// First-class typed capability environment for Effect-Driven System Ticks:
// Every system tick receives pure typed capabilities:
//   - TickClockView (causal time, exact dt, substep info, presentation alphas)
//   - EventRuntime  (pure effectful emit<E>/drainEffect<E>/forEachEvent<E>)
using TickEnv = fx::Env<TickClockView, EventRuntime>;
using TickEffect = fx::SmallEffect<TickOutcome, TickError, TickEnv, 128>;

// Convenience alias to lift any EventRuntime effect directly into a TickEnv effect!
template <class T, class F> [[nodiscard]] auto inTick( fx::Effect<T, EventError, EventRuntime, F> eff ) {
	return std::move( eff ).template lift<TickEnv>().mapError(
		[]( const EventError& e ) { return TickError::fromEvent( e ); } );
}

// Convenience pure TickEffect constructors (zero allocation, composable):
[[nodiscard]] inline auto keepRunningEffect() {
	return fx::succeed<TickError, TickEnv>( TickOutcome::keepRunning() );
}
[[nodiscard]] inline auto sleepUntilEventEffect() {
	return fx::succeed<TickError, TickEnv>( TickOutcome::sleepUntilEvent() );
}
[[nodiscard]] inline auto wakeAtEffect( SimTimeNs ns ) {
	return fx::succeed<TickError, TickEnv>( TickOutcome::wakeAt( ns ) );
}
[[nodiscard]] inline auto wakeAfterEffect( SimTimeNs delayNs ) {
	return fx::succeed<TickError, TickEnv>( TickOutcome::wakeAfter( delayNs ) );
}

inline constexpr size_t kMaxInlineSummaryErrors = 8;

struct PresentationDomainOutcome {
	DomainId domain = 0;
	bool executed = false;
	bool skippedSleeping = false;
	bool wokenByEvent = false;
	bool asleepAfter = false;
	bool failed = false;
	TickAction action = TickAction::Continue;
	TickError error{};
};

struct PresentationSummary {
	uint32_t domainsExecuted = 0;
	uint32_t domainsSkippedSleeping = 0;
	uint32_t eventWakeups = 0;
	uint32_t eventsCommitted = 0;
	uint32_t domainsWoken = 0;
	uint32_t effectErrors = 0;
	uint32_t outcomeCount = 0;
	std::array<PresentationDomainOutcome, kMaxInlineSummaryErrors> outcomes{};

	void recordOutcome( const PresentationDomainOutcome& o ) noexcept {
		if ( outcomeCount < kMaxInlineSummaryErrors )
			outcomes[outcomeCount] = o;
		++outcomeCount;
	}
};

struct DomainStats {
	uint64_t ticksExecuted = 0;
	uint64_t eventWakeups = 0;
	uint64_t clampedSteps = 0;
	uint64_t parallelDispatches = 0;
	uint64_t effectErrors = 0;
	SimTimeNs lastTickNs = 0;
	SimTimeNs nextDueNs = kNeverNs;
	uint64_t totalCpuNs = 0;
	uint64_t minCpuNs = UINT64_MAX;
	uint64_t maxCpuNs = 0;
	double ewmaCpuUs = 0.0;
	bool asleep = false;
};

struct AdvanceSummary {
	uint32_t totalTicks = 0;
	uint32_t parallelWaves = 0;
	uint32_t eventsCommitted = 0;
	uint32_t domainsWoken = 0;
	uint32_t effectErrors = 0;
	SimTimeNs simTimeNs = 0;
	uint32_t failureCount = 0;
	std::array<TickError, kMaxInlineSummaryErrors> failures{};
	PresentationSummary presentation{};

	void recordFailure( const TickError& err ) noexcept {
		if ( failureCount < kMaxInlineSummaryErrors )
			failures[failureCount] = err;
		++failureCount;
	}
};

struct CausalEdge {
	DomainId producer = 0;
	DomainId consumer = 0;
	std::string_view eventName = "";
	bool wakesConsumer = false;
};

// Compact O(live) snapshot of all domain clocks + sleep/wake states + live EventBus rings
// for fast deterministic save/replay/speculative rollback.
struct SchedulerSnapshot {
	struct DomainClock {
		uint64_t periodicStepIndex = 0;
		SimTimeNs epochOriginNs = 0;
		SimTimeNs lastTickNs = 0;
		SimTimeNs nextPeriodicNs = kNeverNs;
		SimTimeNs eventWakeNs = kNeverNs;
		uint64_t ticksExecuted = 0;
		uint64_t eventWakeups = 0;
		bool asleep = false;
		bool hasRun = false;
	};
	SimTimeNs currentTimeNs = 0;
	std::array<DomainClock, kMaxDomains> clocks{};
	std::vector<DomainClock> extraClocks{};
	EventBus::Snapshot busSnapshot{};
};

// Multi-rate, typed-effect-driven, conflict-aware parallel system scheduler.
// Uses compact SoA hot due-time arrays, lazily-sorted activeList, O(1)-register
// resource bitmask wave partitioning (zero O(D^2) conflict matrix overhead across
// up to 65,535 domains), 128B cache-line-isolated per-domain worker slots (zero
// false sharing, zero concurrent errorHandler races - Fix Bug B4), decoupled
// non-blocking asyncIOLane tracking, and zero-allocation parallel wave dispatch
// across all Apple M5 Max cores.
class SystemScheduler {
	static constexpr size_t kMaxInlineErrorsPerTick = 8;

	// Compact hot resource-access record for O(1) register wave conflict partitioning.
	struct DomainAccess {
		uint64_t reads = 0;
		uint64_t writes = 0;
		uint8_t parallelSafe = 1;
		uint8_t asyncIOLane = 0;
		uint8_t isVariableFrame = 0;
		uint8_t usesEventBus = 1;
	};

	// Fast inline 64-bit bitset with zero-alloc cold overflow for >64 domains.
	struct DomainBitset {
		uint64_t word0 = 0;
		std::vector<uint64_t> extra{};

		void init( size_t cap ) {
			word0 = 0;
			const size_t extraWords = cap > 64u ? ( ( cap - 64u + 63u ) >> 6u ) : 0u;
			extra.assign( extraWords, 0ull );
		}
		void clear() noexcept {
			word0 = 0;
			for ( uint64_t& w : extra )
				w = 0;
		}
		void set( DomainId id ) noexcept {
			if ( id < 64u )
				word0 |= ( uint64_t( 1 ) << id );
			else
				extra[( id - 64u ) >> 6u] |= ( uint64_t( 1 ) << ( ( id - 64u ) & 63u ) );
		}
		void reset( DomainId id ) noexcept {
			if ( id < 64u )
				word0 &= ~( uint64_t( 1 ) << id );
			else
				extra[( id - 64u ) >> 6u] &= ~( uint64_t( 1 ) << ( ( id - 64u ) & 63u ) );
		}
		bool test( DomainId id ) const noexcept {
			if ( id < 64u )
				return ( word0 & ( uint64_t( 1 ) << id ) ) != 0u;
			const size_t wi = ( id - 64u ) >> 6u;
			return wi < extra.size() && ( extra[wi] & ( uint64_t( 1 ) << ( ( id - 64u ) & 63u ) ) ) != 0u;
		}
		bool any() const noexcept {
			if ( word0 != 0u )
				return true;
			for ( uint64_t w : extra )
				if ( w != 0u )
					return true;
			return false;
		}
		void orWith( const DomainBitset& other ) noexcept {
			word0 |= other.word0;
			const size_t n = std::min( extra.size(), other.extra.size() );
			for ( size_t i = 0; i < n; ++i )
				extra[i] |= other.extra[i];
		}
		template <class Fn> void forEachSetBit( Fn&& fn ) const {
			uint64_t m = word0;
			while ( m ) {
				const DomainId id = DomainId( std::countr_zero( m ) );
				m &= m - 1;
				fn( id );
			}
			for ( size_t wi = 0; wi < extra.size(); ++wi ) {
				uint64_t ew = extra[wi];
				while ( ew ) {
					const DomainId id = DomainId( 64u + ( wi << 6u ) + size_t( std::countr_zero( ew ) ) );
					ew &= ew - 1;
					fn( id );
				}
			}
		}
	};

	// Immutable during waves: domain config, cold owned name storage, and erased effect body.
	struct ColdEntry {
		DomainConfig config{};
		std::string ownedName{};
		TickEffect effect{};
		bool registered = false;
	};

	// Cache-line-isolated mutable execution state per domain.
	// During a parallel wave, each worker writes ONLY its own WorkerSlot (zero false sharing!).
	struct alignas( events::kCacheLineBytes ) WorkerSlot {
		DomainStats stats{};
		uint64_t periodicStepIndex = 0;
		SimTimeNs epochOriginNs = 0;
		SimTimeNs lastTickNs = 0;
		SimTimeNs nextPeriodicNs = kNeverNs;
		SimTimeNs eventWakeNs = kNeverNs;
		uint32_t waveErrorCount = 0;
		uint32_t waveErrorStored = 0;
		std::array<TickError, kMaxInlineErrorsPerTick> waveErrors{};
		std::vector<TickError> overflowWaveErrors{};
		bool asleep = false;
		bool hasRun = false;
	};

	SystemSchedulerConfig config_{};
	size_t domainCapacity = kMaxDomains;
	mutable std::vector<SimTimeNs> dueTime{};
	std::vector<DomainAccess> domainAccess{};
	std::vector<DomainId> activeList{}; // Lazily sorted by (priority, id) on advanceTo / runPresentation
	bool tablesDirty_ = false;
	DomainBitset registeredMask{};
	DomainBitset allocatedAppMask_{};
	DomainBitset scheduledMask{};
	DomainBitset presentationMask{};
	std::vector<std::string> allocatedAppNames_{};
	size_t activeCount = 0;
	SimTimeNs currentTimeNs = 0;
	EventBus* bus = nullptr;
	bool allowParallel = true;
	bool measureCpuTelemetry = false;
	double ewmaAlpha = 0.125;
	uint32_t defaultMaxCatchUpSteps = 4u;
	uint32_t maxCausalIters = 4096u;
	std::function<void( const TickError& )> errorHandler{};

	std::vector<ColdEntry> domains{};
	mutable std::vector<WorkerSlot> workers{};
	std::vector<CausalEdge> edges{};

	// Pre-sized per-advance scratch buffers (0 heap allocations on hot ticks!).
	std::vector<uint32_t> stepsThisAdvanceScratch{};
	std::vector<DomainId> dueBatchScratch{};
	std::vector<DomainId> waveScratch{};
	std::vector<DomainId> syncCommitScratch{};
	std::vector<DomainId> ioDomainsScratch{};
	std::vector<DomainId> cpuDomainsScratch{};
	std::vector<jobs::JobHandle> ioHandlesScratch{};
	DomainBitset pendingMaskScratch{};
	DomainBitset waveMaskScratch{};
	DomainBitset waveEventWakeMaskScratch{};

	// Pre-sized non-blocking in-flight asyncIOLane tracking (0 steady-state heap allocations!).
	mutable std::vector<jobs::JobHandle> inFlightIoHandles_{};
	mutable std::vector<SimTimeNs> inFlightPeriodicDeadline_{};
	mutable std::vector<DomainId> activeInFlightIoList_{};
	mutable size_t activeInFlightIoCount_ = 0;
	mutable size_t activeInFlightBusIoCount_ = 0;
	mutable DomainBitset inFlightIoMask_{};

	void initStorage( const SystemSchedulerConfig& cfg ) {
		config_ = cfg;
		domainCapacity = std::clamp<size_t>( size_t( cfg.maxDomains ), 1u, 65535u );
		allowParallel = cfg.allowParallel;
		measureCpuTelemetry = cfg.measureCpuTelemetry;
		ewmaAlpha = std::clamp( cfg.ewmaAlpha, 1e-9, 1.0 );
		defaultMaxCatchUpSteps = std::max<uint32_t>( cfg.defaultMaxCatchUpSteps, 1u );
		maxCausalIters = std::max<uint32_t>( cfg.maxCausalIterations, 1u );

		dueTime.assign( domainCapacity, kNeverNs );
		domainAccess.assign( domainCapacity, DomainAccess{} );
		activeList.assign( domainCapacity, DomainId( 0 ) );
		tablesDirty_ = false;
		registeredMask.init( domainCapacity );
		allocatedAppMask_.init( domainCapacity );
		scheduledMask.init( domainCapacity );
		presentationMask.init( domainCapacity );
		allocatedAppNames_.assign( domainCapacity, std::string{} );
		domains.resize( domainCapacity );
		workers.resize( domainCapacity );

		stepsThisAdvanceScratch.assign( domainCapacity, 0u );
		dueBatchScratch.assign( domainCapacity, DomainId( 0 ) );
		waveScratch.assign( domainCapacity, DomainId( 0 ) );
		syncCommitScratch.assign( domainCapacity, DomainId( 0 ) );
		ioDomainsScratch.assign( domainCapacity, DomainId( 0 ) );
		cpuDomainsScratch.assign( domainCapacity, DomainId( 0 ) );
		ioHandlesScratch.resize( domainCapacity );
		pendingMaskScratch.init( domainCapacity );
		waveMaskScratch.init( domainCapacity );
		waveEventWakeMaskScratch.init( domainCapacity );

		inFlightIoHandles_.resize( domainCapacity );
		inFlightPeriodicDeadline_.assign( domainCapacity, kNeverNs );
		activeInFlightIoList_.assign( domainCapacity, DomainId( 0 ) );
		activeInFlightIoCount_ = 0;
		activeInFlightBusIoCount_ = 0;
		inFlightIoMask_.init( domainCapacity );
	}

	SimTimeNs computeEarliestDue( DomainId id ) const noexcept {
		const auto& e = domains[id];
		if ( !e.registered )
			return kNeverNs;
		const auto& w = workers[id];
		// While an asyncIOLane domain executes off-thread, never read its worker-mutated
		// asleep/nextPeriodicNs fields; coordinator-owned inFlightPeriodicDeadline_ and
		// eventWakeNs stay race-free and ensure periodic deadlines are never skipped.
		if ( inFlightIoMask_.test( id ) )
			return std::min( inFlightPeriodicDeadline_[id], w.eventWakeNs );
		// VariableFrame domains are excluded from scheduledMask (so advanceTo() never ticks
		// them early), while still tracking deferred wake deadlines and EventBus wakeups here
		// so runPresentation() honours sleepUntilEvent()/wakeAt()/wakeAfter() with zero polling.
		const SimTimeNs p = w.asleep ? kNeverNs : w.nextPeriodicNs;
		return std::min( p, w.eventWakeNs );
	}

	bool asyncIoConflictsWith( DomainId ioId, DomainId otherId ) const noexcept {
		if ( ioId == otherId )
			return true;
		const auto& a = domainAccess[ioId];
		const auto& b = domainAccess[otherId];
		if ( !a.parallelSafe || !b.parallelSafe )
			return true;
		if ( ( a.writes & ( b.reads | b.writes ) ) != 0u || ( b.writes & a.reads ) != 0u )
			return true;
		return false;
	}

	static SimTimeNs predictNextPeriodic( const DomainConfig& cfg, const WorkerSlot& w, SimTimeNs atNs,
										  bool wokenByEvent ) noexcept {
		if ( !cfg.rate.isPeriodic() || cfg.mode == TickMode::EventDriven ||
			 cfg.mode == TickMode::VariableFrame ) {
			return kNeverNs;
		}
		if ( wokenByEvent && w.nextPeriodicNs != kNeverNs && w.nextPeriodicNs > atNs )
			return w.nextPeriodicNs;
		const uint64_t nextStep = w.periodicStepIndex + 1u;
		SimTimeNs next = w.epochOriginNs + cfg.rate.timeForTick( nextStep );
		if ( next <= atNs )
			next = atNs + cfg.rate.timeForTick( 1 );
		return next;
	}

	void ensureSchedulingTablesReady() noexcept {
		if ( !tablesDirty_ ) [[likely]]
			return;
		std::sort( activeList.begin(), activeList.begin() + ptrdiff_t( activeCount ),
				   [this]( DomainId a, DomainId b ) {
					   if ( domains[a].config.priority != domains[b].config.priority )
						   return domains[a].config.priority < domains[b].config.priority;
					   return a < b;
				   } );
		tablesDirty_ = false;
	}

	static void scheduleNextPeriodic( const DomainConfig& cfg, WorkerSlot& w, SimTimeNs nowNs ) noexcept {
		if ( !cfg.rate.isPeriodic() || cfg.mode == TickMode::EventDriven ||
			 cfg.mode == TickMode::VariableFrame ) {
			w.nextPeriodicNs = kNeverNs;
			return;
		}
		++w.periodicStepIndex;
		SimTimeNs next = w.epochOriginNs + cfg.rate.timeForTick( w.periodicStepIndex );
		if ( next <= nowNs ) {
			w.epochOriginNs = nowNs;
			w.periodicStepIndex = 1;
			next = w.epochOriginNs + cfg.rate.timeForTick( 1 );
		}
		w.nextPeriodicNs = next;
	}

	// Executes one domain inside its isolated WorkerSlot.
	// NEVER touches shared dueTime[] or invokes errorHandler concurrently (Fix Bug B4).
	void executeOneDomain( DomainId id, SimTimeNs atNs, bool wokenByEvent ) {
		const auto& e = domains[id];
		auto& w = workers[id];
		w.waveErrorCount = 0;
		w.waveErrorStored = 0;
		w.overflowWaveErrors.clear();

		const SimTimeNs dtNs = w.hasRun ? ( atNs >= w.lastTickNs ? atNs - w.lastTickNs : 0 )
										: ( e.config.rate.isPeriodic() ? e.config.rate.timeForTick( 1 ) : 0 );
		const SimTimeNs effDt = ( w.hasRun || atNs >= dtNs ) ? dtNs : atNs;
		const uint32_t nSub =
			( e.config.mode == TickMode::Substepped && e.config.substeps > 1 ) ? e.config.substeps : 1u;

		const auto t0 =
			measureCpuTelemetry ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
		TickOutcome outcome = TickOutcome::keepRunning();

		auto runStep = [&]( SimTimeNs stepTimeNs, SimTimeNs stepDtNs, uint32_t subIdx, bool wakeFlag ) {
			const TickClockView clockView{
				e.config.id, stepTimeNs, stepDtNs, double( stepDtNs ) * 1e-9, w.stats.ticksExecuted, subIdx,
				nSub,		 wakeFlag,	 this };
			const EventRuntime eventRt{ domainAccess[id].usesEventBus ? bus : nullptr, stepTimeNs, e.config.id,
										0 };
			const TickEnv env = fx::makeEnv( clockView, eventRt );
			auto res = e.effect.run( env );
			if ( res ) {
				outcome = res.value();
			} else {
				++w.waveErrorCount;
				++w.stats.effectErrors;
				if ( w.waveErrorStored < kMaxInlineErrorsPerTick )
					w.waveErrors[w.waveErrorStored++] = res.error();
				else
					w.overflowWaveErrors.push_back( res.error() );
				outcome = TickOutcome::keepRunning();
			}
		};

		if ( nSub == 1 ) {
			runStep( atNs, effDt, 0, wokenByEvent );
		} else {
			const SimTimeNs subBase = effDt / nSub;
			const SimTimeNs subRem = effDt % nSub;
			SimTimeNs subCursor = atNs - effDt;
			for ( uint32_t s = 0; s < nSub; ++s ) {
				const SimTimeNs subDt = subBase + ( s < subRem ? 1 : 0 );
				subCursor += subDt;
				runStep( subCursor, subDt, s, wokenByEvent && s == 0 );
			}
		}

		if ( measureCpuTelemetry ) {
			const auto t1 = std::chrono::steady_clock::now();
			const uint64_t elapsedNs =
				uint64_t( std::chrono::duration_cast<std::chrono::nanoseconds>( t1 - t0 ).count() );
			w.stats.totalCpuNs += elapsedNs;
			w.stats.minCpuNs = std::min( w.stats.minCpuNs, elapsedNs );
			w.stats.maxCpuNs = std::max( w.stats.maxCpuNs, elapsedNs );
			const double us = double( elapsedNs ) * 1e-3;
			w.stats.ewmaCpuUs = w.hasRun ? ( w.stats.ewmaCpuUs * ( 1.0 - ewmaAlpha ) + us * ewmaAlpha ) : us;
		}

		w.lastTickNs = atNs;
		w.hasRun = true;
		++w.stats.ticksExecuted;
		w.stats.lastTickNs = atNs;
		if ( wokenByEvent )
			++w.stats.eventWakeups;

		if ( outcome.action == TickAction::Sleep ) {
			w.asleep = true;
			w.nextPeriodicNs = kNeverNs;
		} else if ( outcome.action == TickAction::DeferToNext && outcome.explicitNextNs != kNeverNs ) {
			w.asleep = false;
			w.nextPeriodicNs = std::max( outcome.explicitNextNs, atNs + 1 );
		} else if ( outcome.action == TickAction::DeferAfter ) {
			const SimTimeNs delay = std::max<SimTimeNs>( 1, outcome.explicitNextNs );
			w.asleep = false;
			w.nextPeriodicNs = ( delay >= kNeverNs - atNs ) ? ( kNeverNs - 1 ) : ( atNs + delay );
		} else {
			if ( e.config.mode == TickMode::EventDriven ) {
				w.asleep = true;
				w.nextPeriodicNs = kNeverNs;
			} else {
				w.asleep = false;
				if ( !wokenByEvent || w.nextPeriodicNs == kNeverNs || w.nextPeriodicNs <= atNs )
					scheduleNextPeriodic( e.config, w, atNs );
			}
		}
		w.stats.asleep = w.asleep;
	}

	// Single clean parallel wave dispatch seam: runs caller thread inline alongside
	// concurrent workers with ZERO heap allocations (pre-sized scratch vectors).
	// Uses AllCoreTeam sub-team leasing directly so domains running in parallel can
	// each lease remaining idle cores via runWithBarrier / parallelFor* with zero
	// depth-induced 1-core collapse. Parallel-safe asyncIOLane domains stay decoupled
	// on inFlightIoHandles_ (zero main-thread I/O stall!) until a conflicting wave,
	// flushAsyncIO(), snapshot(), shutdown(), or destructor joins them.
	uint32_t dispatchParallelWave( const DomainId* wave, uint32_t waveCount, SimTimeNs nextNs,
								   const DomainBitset& waveEventWakeMask ) {
		uint32_t ioCount = 0;
		uint32_t cpuCount = 0;
		uint32_t syncCommitCount = 0;

		for ( uint32_t j = 0; j < waveCount; ++j ) {
			const DomainId id = wave[j];
			++workers[id].stats.parallelDispatches;
			if ( domainAccess[id].asyncIOLane ) {
				ioDomainsScratch[ioCount++] = id;
				if ( !domainAccess[id].parallelSafe )
					syncCommitScratch[syncCommitCount++] = id;
			} else {
				cpuDomainsScratch[cpuCount++] = id;
				syncCommitScratch[syncCommitCount++] = id;
			}
		}

		struct IoJoinGuard {
			std::vector<jobs::JobHandle>& handles;
			uint32_t count = 0;
			~IoJoinGuard() noexcept {
				if ( count == 0 )
					return;
				auto& sched = jobs::globalScheduler();
				for ( uint32_t k = 0; k < count; ++k ) {
					if ( handles[k] ) {
						try {
							sched.wait( handles[k] );
						} catch ( ... ) {
						}
						handles[k].reset();
					}
				}
			}
		} ioGuard{ ioHandlesScratch, 0 };

		if ( ioCount > 0 ) [[unlikely]] {
			auto& sched = jobs::globalScheduler();
			for ( uint32_t k = 0; k < ioCount; ++k ) {
				const DomainId id = ioDomainsScratch[k];
				const bool byEvent = waveEventWakeMask.test( id );
				const SimTimeNs predictedPeriodic =
					domainAccess[id].parallelSafe
						? predictNextPeriodic( domains[id].config, workers[id], nextNs, byEvent )
						: kNeverNs;
				jobs::JobHandle handle =
					sched.submitIO( [this, id, nextNs, byEvent] { executeOneDomain( id, nextNs, byEvent ); } );
				if ( domainAccess[id].parallelSafe ) {
					// Detach onto tracked non-blocking in-flight IO table (zero wait on main thread!).
					inFlightPeriodicDeadline_[id] = predictedPeriodic;
					inFlightIoHandles_[id] = std::move( handle );
					activeInFlightIoList_[activeInFlightIoCount_++] = id;
					inFlightIoMask_.set( id );
					if ( domainAccess[id].usesEventBus )
						++activeInFlightBusIoCount_;
					dueTime[id] = computeEarliestDue( id );
				} else {
					ioHandlesScratch[ioGuard.count++] = std::move( handle );
				}
			}
		}

		if ( cpuCount == 1 ) {
			const DomainId id = cpuDomainsScratch[0];
			const bool byEvent = waveEventWakeMask.test( id );
			executeOneDomain( id, nextNs, byEvent );
		} else if ( cpuCount > 1 ) {
			const DomainId* cpuPtr = cpuDomainsScratch.data();
			core::allCoreTeam().parallelForDeterministic(
				cpuCount,
				[this, cpuPtr, nextNs, &waveEventWakeMask]( size_t idx ) {
					const DomainId id = cpuPtr[idx];
					const bool byEvent = waveEventWakeMask.test( id );
					executeOneDomain( id, nextNs, byEvent );
				},
				cpuCount );
		}

		if ( ioGuard.count > 0 ) [[unlikely]] {
			const uint32_t n = ioGuard.count;
			ioGuard.count = 0;
			auto& sched = jobs::globalScheduler();
			std::exception_ptr ioErr{};
			for ( uint32_t k = 0; k < n; ++k ) {
				if ( ioHandlesScratch[k] ) {
					try {
						sched.wait( ioHandlesScratch[k] );
					} catch ( ... ) {
						if ( !ioErr )
							ioErr = std::current_exception();
					}
					ioHandlesScratch[k].reset();
				}
			}
			if ( ioErr )
				std::rethrow_exception( ioErr );
		}

		return syncCommitCount;
	}

	uint32_t commitDomainResult( DomainId id, AdvanceSummary* summary = nullptr ) const {
		auto& w = workers[id];
		const SimTimeNs due = computeEarliestDue( id );
		dueTime[id] = due;
		w.stats.nextDueNs = due;
		const uint32_t errs = w.waveErrorCount;
		if ( errs > 0 ) [[unlikely]] {
			const uint32_t stored = w.waveErrorStored;
			w.waveErrorCount = 0;
			w.waveErrorStored = 0;
			for ( uint32_t k = 0; k < stored; ++k ) {
				if ( summary )
					summary->recordFailure( w.waveErrors[k] );
				if ( errorHandler )
					errorHandler( w.waveErrors[k] );
			}
			for ( const auto& extraErr : w.overflowWaveErrors ) {
				if ( summary )
					summary->recordFailure( extraErr );
				if ( errorHandler )
					errorHandler( extraErr );
			}
			w.overflowWaveErrors.clear();
		}
		return errs;
	}

	// Owner-thread post-wave commit: syncs hot dueTime[] and drains errorHandler in exact (priority, id) order.
	uint32_t commitWaveResults( const DomainId* wave, uint32_t waveCount,
								AdvanceSummary* summary = nullptr ) const {
		uint32_t waveErrors = 0;
		for ( uint32_t j = 0; j < waveCount; ++j ) {
			const DomainId id = wave[j];
			auto& w = workers[id];
			const SimTimeNs due = computeEarliestDue( id );
			dueTime[id] = due;
			w.stats.nextDueNs = due;
			waveErrors += w.waveErrorCount;
		}
		if ( waveErrors > 0 ) [[unlikely]] {
			for ( uint32_t j = 0; j < waveCount; ++j ) {
				auto& w = workers[wave[j]];
				const uint32_t stored = w.waveErrorStored;
				w.waveErrorCount = 0;
				w.waveErrorStored = 0;
				for ( uint32_t k = 0; k < stored; ++k ) {
					if ( summary )
						summary->recordFailure( w.waveErrors[k] );
					if ( errorHandler )
						errorHandler( w.waveErrors[k] );
				}
				for ( const auto& extraErr : w.overflowWaveErrors ) {
					if ( summary )
						summary->recordFailure( extraErr );
					if ( errorHandler )
						errorHandler( extraErr );
				}
				w.overflowWaveErrors.clear();
			}
		}
		return waveErrors;
	}

	uint32_t flushAndWake( SimTimeNs floorNs, uint32_t* outCommitted = nullptr,
						   AdvanceSummary* summary = nullptr ) const {
		if ( !bus ) [[unlikely]]
			return 0;
		if ( activeInFlightBusIoCount_ > 0u ) [[unlikely]]
			joinBusUsingAsyncIO( summary );
		uint32_t woken = 0;
		const uint32_t committed = bus->flush( [&]( DomainId dom, SimTimeNs eventNs ) {
			if ( dom >= domainCapacity || !registeredMask.test( dom ) )
				return;
			auto& w = workers[dom];
			const SimTimeNs targetNs = std::max( eventNs, floorNs );
			if ( targetNs < w.eventWakeNs ) {
				w.eventWakeNs = targetNs;
				const SimTimeNs due = computeEarliestDue( dom );
				dueTime[dom] = due;
				if ( !inFlightIoMask_.test( dom ) )
					w.stats.nextDueNs = due;
				++woken;
			}
		} );
		if ( outCommitted )
			*outCommitted += committed;
		return woken;
	}

	void joinAsyncIoAtIndex( size_t listIdx, AdvanceSummary* summary, std::exception_ptr& outErr ) const {
		const DomainId id = activeInFlightIoList_[listIdx];
		activeInFlightIoList_[listIdx] = activeInFlightIoList_[--activeInFlightIoCount_];
		inFlightIoMask_.reset( id );
		inFlightPeriodicDeadline_[id] = kNeverNs;
		if ( domainAccess[id].usesEventBus && activeInFlightBusIoCount_ > 0u )
			--activeInFlightBusIoCount_;
		jobs::JobHandle h = std::move( inFlightIoHandles_[id] );
		if ( h ) {
			try {
				jobs::globalScheduler().wait( h );
			} catch ( ... ) {
				if ( !outErr )
					outErr = std::current_exception();
			}
		}
		const uint32_t errs = commitDomainResult( id, summary );
		if ( summary )
			summary->effectErrors += errs;
	}

	void joinBusUsingAsyncIO( AdvanceSummary* summary = nullptr ) const {
		if ( activeInFlightBusIoCount_ == 0u ) [[likely]]
			return;
		std::exception_ptr firstErr{};
		for ( size_t k = activeInFlightIoCount_; k > 0u; --k ) {
			const DomainId ioId = activeInFlightIoList_[k - 1u];
			if ( domainAccess[ioId].usesEventBus )
				joinAsyncIoAtIndex( k - 1u, summary, firstErr );
		}
		if ( firstErr )
			std::rethrow_exception( firstErr );
	}

	void flushPostJoinEvents( AdvanceSummary* summary ) const {
		if ( !bus || activeInFlightBusIoCount_ > 0u )
			return;
		uint32_t committed = 0;
		const uint32_t woken = flushAndWake( currentTimeNs, &committed, summary );
		if ( summary ) {
			summary->eventsCommitted += committed;
			summary->domainsWoken += woken;
		}
	}

	void reapCompletedAsyncIO( AdvanceSummary* summary ) const {
		if ( activeInFlightIoCount_ == 0u ) [[likely]]
			return;
		bool joinedAny = false;
		std::exception_ptr firstErr{};
		for ( size_t k = activeInFlightIoCount_; k > 0u; --k ) {
			const DomainId id = activeInFlightIoList_[k - 1u];
			const jobs::JobHandle& h = inFlightIoHandles_[id];
			if ( !h || h->done() ) {
				joinAsyncIoAtIndex( k - 1u, summary, firstErr );
				joinedAny = true;
			}
		}
		if ( joinedAny )
			flushPostJoinEvents( summary );
		if ( firstErr )
			std::rethrow_exception( firstErr );
	}

	void joinAsyncIoDomain( DomainId targetId, AdvanceSummary* summary = nullptr ) const {
		if ( activeInFlightIoCount_ == 0u || !inFlightIoMask_.test( targetId ) ) [[likely]]
			return;
		bool joinedAny = false;
		std::exception_ptr firstErr{};
		for ( size_t k = activeInFlightIoCount_; k > 0u; --k ) {
			if ( activeInFlightIoList_[k - 1u] == targetId ) {
				joinAsyncIoAtIndex( k - 1u, summary, firstErr );
				joinedAny = true;
				break;
			}
		}
		if ( joinedAny )
			flushPostJoinEvents( summary );
		if ( firstErr )
			std::rethrow_exception( firstErr );
	}

	void joinConflictingAsyncIO( const DomainId* targets, uint32_t targetCount,
								 AdvanceSummary* summary = nullptr ) const {
		if ( activeInFlightIoCount_ == 0u ) [[likely]]
			return;
		bool joinedAny = false;
		std::exception_ptr firstErr{};
		for ( size_t k = activeInFlightIoCount_; k > 0u; --k ) {
			const DomainId ioId = activeInFlightIoList_[k - 1u];
			const jobs::JobHandle& h = inFlightIoHandles_[ioId];
			bool shouldJoin = ( !h || h->done() );
			if ( !shouldJoin ) {
				for ( uint32_t j = 0; j < targetCount; ++j ) {
					if ( asyncIoConflictsWith( ioId, targets[j] ) ) {
						shouldJoin = true;
						break;
					}
				}
			}
			if ( shouldJoin ) {
				joinAsyncIoAtIndex( k - 1u, summary, firstErr );
				joinedAny = true;
			}
		}
		if ( joinedAny )
			flushPostJoinEvents( summary );
		if ( firstErr )
			std::rethrow_exception( firstErr );
	}

	void flushAsyncIOImpl( AdvanceSummary* summary = nullptr ) const {
		if ( activeInFlightIoCount_ == 0u ) [[likely]]
			return;
		std::exception_ptr firstErr{};
		while ( activeInFlightIoCount_ > 0u )
			joinAsyncIoAtIndex( activeInFlightIoCount_ - 1u, summary, firstErr );
		flushPostJoinEvents( summary );
		if ( firstErr )
			std::rethrow_exception( firstErr );
	}

	template <class... Es> void registerEmittedChannels( Emits<Es...> ) { ( bus->registerEvent<Es>(), ... ); }
	template <class... Cs> void bindConsumedChannels( DomainId id, bool autoWake, Consumes<Cs...> ) {
		( bus->registerEvent<Cs>(), ... );
		if ( autoWake )
			( bus->wakeDomainOn<Cs>( id ), ... );
	}

public:
	explicit SystemScheduler( EventBus& eventBus, bool enableParallel = true ) : bus( &eventBus ) {
		SystemSchedulerConfig cfg{};
		cfg.allowParallel = enableParallel;
		initStorage( cfg );
	}

	explicit SystemScheduler( EventBus& eventBus, const SystemSchedulerConfig& cfg ) : bus( &eventBus ) {
		initStorage( cfg );
	}

	SystemScheduler( const SystemScheduler& ) = delete;
	SystemScheduler& operator=( const SystemScheduler& ) = delete;
	SystemScheduler( SystemScheduler&& ) = delete;
	SystemScheduler& operator=( SystemScheduler&& ) = delete;

	~SystemScheduler() noexcept {
		try {
			drainPendingWork();
		} catch ( ... ) {
		}
	}

	void flushAsyncIO() { flushAsyncIOImpl(); }
	void shutdown() { drainPendingWork(); }
	bool hasInFlightAsyncIO() const noexcept { return activeInFlightIoCount_ > 0u; }

	void setParallelExecution( bool enable ) {
		if ( !enable && activeInFlightIoCount_ > 0u )
			flushAsyncIOImpl();
		allowParallel = enable;
	}
	bool parallelExecution() const noexcept { return allowParallel; }
	void setTelemetryEnabled( bool enable ) {
		flushAsyncIOImpl( nullptr );
		measureCpuTelemetry = enable;
	}
	void setDomainUsesEventBus( DomainId domain, bool usesBus ) {
		if ( domain >= domainCapacity || !domains[domain].registered )
			throw std::out_of_range( "Cannot configure unregistered domain" );
		flushAsyncIOImpl( nullptr );
		domainAccess[domain].usesEventBus = uint8_t( usesBus ? 1u : 0u );
	}
	void setDomainUsesEventBus( Domain d, bool usesBus ) { setDomainUsesEventBus( domainId( d ), usesBus ); }
	void setMaxCausalIterations( uint32_t limit ) noexcept { maxCausalIters = std::max<uint32_t>( limit, 1u ); }
	uint32_t maxCausalIterations() const noexcept { return maxCausalIters; }
	size_t maxDomains() const noexcept { return domainCapacity; }
	const SystemSchedulerConfig& config() const noexcept { return config_; }
	void setErrorHandler( std::function<void( const TickError& )> fn ) { errorHandler = std::move( fn ); }
	SimTimeNs nowNs() const noexcept { return currentTimeNs; }
	double nowSeconds() const noexcept { return double( currentTimeNs ) * 1e-9; }

	// Primary Typed-Effect Registration API:
	// Registers a zero-allocation fx::Effect<TickOutcome, TickError, TickEnv, F> directly.
	template <class EffectOrFn> void registerEffectDomain( const DomainConfig& cfg, EffectOrFn&& tickEffect ) {
		if ( cfg.id >= domainCapacity )
			throw std::out_of_range( "DomainId exceeds configured max_domains" );
		if ( !cfg.name.empty() ) {
			const std::string_view existingOwner = domainName( cfg.id );
			if ( cfg.id >= kFirstApplicationDomainId && !existingOwner.empty() && existingOwner != cfg.name ) {
				throw std::invalid_argument( "DomainId belongs to a different domain" );
			}
		}
		if ( activeInFlightIoCount_ > 0u ) [[unlikely]]
			flushAsyncIOImpl();
		auto& e = domains[cfg.id];
		const bool replacingSameDomain = e.registered && ( e.ownedName == cfg.name );
		const SimTimeNs preservedEventWakeNs = replacingSameDomain ? workers[cfg.id].eventWakeNs : kNeverNs;
		if ( !e.registered ) {
			activeList[activeCount++] = cfg.id;
		}
		e = {};
		e.config = cfg;
		e.ownedName.assign( cfg.name );
		e.config.name = e.ownedName;
		if ( e.config.maxCatchUpSteps == 0u )
			e.config.maxCatchUpSteps = defaultMaxCatchUpSteps;
		e.effect = TickEffect( std::forward<EffectOrFn>( tickEffect ) );
		e.registered = true;
		if ( cfg.id >= kFirstApplicationDomainId ) {
			allocatedAppMask_.set( cfg.id );
			allocatedAppNames_[cfg.id] = e.ownedName;
		}

		domainAccess[cfg.id] = DomainAccess{
			e.config.reads,
			e.config.writes,
			uint8_t( e.config.parallelSafe ? 1u : 0u ),
			uint8_t( e.config.asyncIOLane ? 1u : 0u ),
			uint8_t( e.config.mode == TickMode::VariableFrame ? 1u : 0u ),
			uint8_t( 1u ),
		};
		inFlightPeriodicDeadline_[cfg.id] = kNeverNs;

		registeredMask.set( cfg.id );
		if ( cfg.mode == TickMode::VariableFrame ) {
			scheduledMask.reset( cfg.id );
			presentationMask.set( cfg.id );
		} else {
			scheduledMask.set( cfg.id );
			presentationMask.reset( cfg.id );
		}

		auto& w = workers[cfg.id];
		w = {};
		w.epochOriginNs = currentTimeNs;
		w.lastTickNs = currentTimeNs;
		w.asleep = cfg.startAsleep || ( cfg.mode == TickMode::EventDriven );
		w.eventWakeNs = preservedEventWakeNs;
		if ( !w.asleep && cfg.rate.isPeriodic() && cfg.mode != TickMode::VariableFrame ) {
			w.periodicStepIndex = 1;
			w.nextPeriodicNs = w.epochOriginNs + cfg.rate.timeForTick( 1 );
		}
		w.stats.asleep = w.asleep;
		const SimTimeNs due = computeEarliestDue( cfg.id );
		dueTime[cfg.id] = due;
		w.stats.nextDueNs = due;

		tablesDirty_ = true;
	}

	template <class EffectOrFn>
	void registerEffectDomain( Domain d, DomainConfig cfg, EffectOrFn&& tickEffect ) {
		cfg.id = domainId( d );
		registerEffectDomain( cfg, std::forward<EffectOrFn>( tickEffect ) );
	}

	// Central domain identity resolver: validates explicit IDs before any EventBus channel
	// subscription or wake-mask mutation, and allocates default worker IDs deterministically
	// via the scheduler's shared name allocator independent of registration order.
	[[nodiscard]] DomainId resolveApplicationDomain( std::string_view name,
													 DomainId requested = engine::events::kGlobalDomain ) {
		if ( name.empty() )
			throw std::invalid_argument( "Worker domain name must be non-empty" );
		if ( requested == engine::events::kGlobalDomain )
			return allocateApplicationDomain( name );
		if ( requested >= domainCapacity )
			throw std::out_of_range( "Worker DomainId exceeds configured max_domains" );
		const std::string_view owner = domainName( requested );
		if ( !owner.empty() && owner != name )
			throw std::invalid_argument( "Worker DomainId belongs to a different domain" );
		if ( const auto existing = findDomainId( name ); existing.has_value() && *existing != requested )
			throw std::invalid_argument( "Worker domain name is already bound to a different DomainId" );
		return requested;
	}

	// Cleanly unregisters a domain, draining in-flight async I/O and removing its EventBus wake bits
	// so no orphaned wakeups or stale application domain reservations remain.
	bool unregisterDomain( DomainId id ) {
		if ( id >= domainCapacity )
			return false;
		if ( activeInFlightIoCount_ > 0u ) [[unlikely]]
			flushAsyncIOImpl();
		const bool wasRegistered = registeredMask.test( id );
		const bool wasAllocated = ( id >= kFirstApplicationDomainId ) && allocatedAppMask_.test( id );
		if ( !wasRegistered && !wasAllocated )
			return false;
		if ( bus != nullptr ) {
			bus->clearDomainWakes( id );
		}
		if ( wasRegistered ) {
			for ( size_t i = 0u; i < activeCount; ++i ) {
				if ( activeList[i] == id ) {
					activeList[i] = activeList[activeCount - 1u];
					--activeCount;
					break;
				}
			}
			domains[id] = {};
			workers[id] = {};
			domainAccess[id] = {};
			dueTime[id] = kNeverNs;
			inFlightPeriodicDeadline_[id] = kNeverNs;
			registeredMask.reset( id );
			scheduledMask.reset( id );
			presentationMask.reset( id );
			tablesDirty_ = true;
		}
		if ( id >= kFirstApplicationDomainId ) {
			allocatedAppMask_.reset( id );
			allocatedAppNames_[id].clear();
		}
		return true;
	}

	bool unregisterDomain( Domain d ) { return unregisterDomain( domainId( d ) ); }

	// Open application-boundary domain allocation & registration (IDs >= kFirstApplicationDomainId).
	// Idempotent by name so application composition roots obtain deterministic, save/replay-stable IDs.
	[[nodiscard]] DomainId allocateApplicationDomain( std::string_view name ) {
		if ( name.empty() )
			throw std::invalid_argument( "Application domain name must be non-empty" );
		for ( DomainId id = kFirstApplicationDomainId; id < domainCapacity; ++id ) {
			if ( allocatedAppMask_.test( id ) && allocatedAppNames_[id] == name )
				return id;
		}
		for ( DomainId id = kFirstApplicationDomainId; id < domainCapacity; ++id ) {
			if ( !allocatedAppMask_.test( id ) && !registeredMask.test( id ) ) {
				allocatedAppMask_.set( id );
				allocatedAppNames_[id].assign( name );
				return id;
			}
		}
		throw std::out_of_range( "No free application domain slots remaining within configured max_domains" );
	}

	template <class EffectOrFn>
	DomainId registerApplicationDomain( std::string_view name, DomainConfig cfg, EffectOrFn&& tickEffect ) {
		if ( name.empty() )
			throw std::invalid_argument( "Application domain name must be non-empty" );
		if ( cfg.id == engine::events::kGlobalDomain || cfg.id < kFirstApplicationDomainId ) {
			cfg.id = allocateApplicationDomain( name );
		} else {
			cfg.id = resolveApplicationDomain( name, cfg.id );
		}
		cfg.name = name;
		registerEffectDomain( cfg, std::forward<EffectOrFn>( tickEffect ) );
		return cfg.id;
	}

	// Contract-verified registration: pre-registers all Emitted/Consumed channels and
	// auto-wires event-driven wakeups for EventDriven or startAsleep domains!
	template <class Contract, class EffectOrFn>
	void registerContractDomain( DomainId id, DomainConfig cfg, EffectOrFn&& tickEffect ) {
		if ( id >= domainCapacity )
			throw std::out_of_range( "DomainId exceeds configured max_domains" );
		if ( !cfg.name.empty() && id >= kFirstApplicationDomainId ) {
			(void)resolveApplicationDomain( cfg.name, id );
		}
		cfg.id = id;
		registerEmittedChannels( typename Contract::Emitted{} );
		const bool autoWake = cfg.startAsleep || ( cfg.mode == TickMode::EventDriven );
		bindConsumedChannels( cfg.id, autoWake, typename Contract::Consumed{} );
		registerEffectDomain( cfg, std::forward<EffectOrFn>( tickEffect ) );
	}

	template <class Contract, class EffectOrFn>
	void registerContractDomain( Domain d, DomainConfig cfg, EffectOrFn&& tickEffect ) {
		registerContractDomain<Contract>( domainId( d ), std::move( cfg ),
										  std::forward<EffectOrFn>( tickEffect ) );
	}

	template <class Contract, class EffectOrFn>
	DomainId registerApplicationContractDomain( std::string_view name, DomainConfig cfg,
												EffectOrFn&& tickEffect ) {
		if ( name.empty() )
			throw std::invalid_argument( "Application domain name must be non-empty" );
		if ( cfg.id == engine::events::kGlobalDomain || cfg.id < kFirstApplicationDomainId ) {
			cfg.id = allocateApplicationDomain( name );
		} else {
			cfg.id = resolveApplicationDomain( name, cfg.id );
		}
		cfg.name = name;
		registerContractDomain<Contract>( cfg.id, std::move( cfg ), std::forward<EffectOrFn>( tickEffect ) );
		return cfg.id;
	}

	[[nodiscard]] std::optional<DomainId> findDomainId( std::string_view name ) const noexcept {
		for ( DomainId id = 0; id < domainCapacity; ++id ) {
			if ( registeredMask.test( id ) && domains[id].config.name == name )
				return id;
			if ( id >= kFirstApplicationDomainId && allocatedAppMask_.test( id ) && allocatedAppNames_[id] == name )
				return id;
		}
		return std::nullopt;
	}

	[[nodiscard]] std::string_view domainName( DomainId id ) const noexcept {
		if ( id < domainCapacity && registeredMask.test( id ) )
			return domains[id].config.name;
		if ( id >= kFirstApplicationDomainId && id < domainCapacity && allocatedAppMask_.test( id ) )
			return allocatedAppNames_[id];
		return {};
	}

	[[nodiscard]] bool isRegistered( DomainId id ) const noexcept {
		return id < domainCapacity && registeredMask.test( id );
	}
	[[nodiscard]] bool isRegistered( Domain d ) const noexcept { return isRegistered( domainId( d ) ); }

	[[nodiscard]] bool isAsleep( DomainId id ) const noexcept {
		return id < domainCapacity && registeredMask.test( id ) && workers[id].asleep;
	}
	[[nodiscard]] bool isAsleep( Domain d ) const noexcept { return isAsleep( domainId( d ) ); }

	[[nodiscard]] SimTimeNs nextDueNs( DomainId id ) const noexcept {
		return ( id < domainCapacity && registeredMask.test( id ) ) ? dueTime[id] : kNeverNs;
	}
	[[nodiscard]] SimTimeNs nextDueNs( Domain d ) const noexcept { return nextDueNs( domainId( d ) ); }

	// Explicit causal event-edge wiring with GraphViz/telemetry introspection.
	template <class Payload, size_t Capacity = events::detail::defaultCapacity<Payload>()>
	void wireEvent( DomainId producer, DomainId consumer, std::string_view label, bool wakeConsumer = true ) {
		bus->registerEvent<Payload, Capacity>();
		if ( wakeConsumer )
			bus->wakeDomainOn<Payload, Capacity>( consumer );
		edges.push_back( { producer, consumer, label, wakeConsumer } );
	}

	template <class Payload, size_t Capacity = events::detail::defaultCapacity<Payload>()>
	void wireEvent( Domain producer, Domain consumer, std::string_view label, bool wakeConsumer = true ) {
		wireEvent<Payload, Capacity>( domainId( producer ), domainId( consumer ), label, wakeConsumer );
	}

	// Apply a FlushWakeup returned by EventBus::publishImmediate() (handles both < 64 and >= 64 DomainIds,
	// including sleeping VariableFrame presentation domains).
	uint32_t applyWakeup( const events::FlushWakeup& wakeup ) {
		if ( wakeup.committedCount == 0u )
			return 0u;
		uint32_t woken = 0u;
		wakeup.forEachWakeDomain( [&]( DomainId dom, SimTimeNs eventNs ) {
			if ( dom >= domainCapacity || !registeredMask.test( dom ) )
				return;
			auto& w = workers[dom];
			const SimTimeNs targetNs = std::max( eventNs, currentTimeNs );
			if ( targetNs < w.eventWakeNs ) {
				w.eventWakeNs = targetNs;
				const SimTimeNs due = computeEarliestDue( dom );
				dueTime[dom] = due;
				if ( !inFlightIoMask_.test( dom ) )
					w.stats.nextDueNs = due;
				++woken;
			}
		} );
		return woken;
	}

	// Public scheduler-aware flush for staged EventBus::tryPublish() events.
	uint32_t flushPendingEvents( uint32_t* outCommitted = nullptr ) {
		return flushAndWake( currentTimeNs, outCommitted, nullptr );
	}

	// Deterministic teardown drain: joins all in-flight async I/O lanes and flushes all staged EventBus events.
	void drainPendingWork() {
		if ( activeInFlightIoCount_ > 0u ) [[unlikely]]
			flushAsyncIOImpl( nullptr );
		(void)flushAndWake( currentTimeNs, nullptr, nullptr );
	}

	// Immediately commits an event at currentTimeNs AND wakes every subscribed EventDriven / sleeping domain
	// (including VariableFrame and high DomainIds >= 64) so ordered consumers execute at the causal timestamp.
	template <class Payload, size_t Capacity = events::detail::defaultCapacity<Payload>()>
	uint32_t publishImmediateAndWake( DomainId sourceDomain, const Payload& payload, ecs::Entity target = {},
									  uint32_t flags = 0 ) {
		if ( !bus )
			return 0u;
		if ( activeInFlightBusIoCount_ > 0u ) [[unlikely]]
			joinBusUsingAsyncIO();
		const events::FlushWakeup wakeup =
			bus->publishImmediate<Payload, Capacity>( currentTimeNs, sourceDomain, payload, target, flags );
		(void)applyWakeup( wakeup );
		return wakeup.committedCount;
	}

	template <class Payload, size_t Capacity = events::detail::defaultCapacity<Payload>()>
	uint32_t publishImmediateAndWake( Domain sourceDomain, const Payload& payload, ecs::Entity target = {},
									  uint32_t flags = 0 ) {
		return publishImmediateAndWake<Payload, Capacity>( domainId( sourceDomain ), payload, target, flags );
	}

	template <class Payload, size_t Capacity = events::detail::defaultCapacity<Payload>()>
	void wakeOnEvent( DomainId domain ) {
		bus->wakeDomainOn<Payload, Capacity>( domain );
	}

	template <class Payload, size_t Capacity = events::detail::defaultCapacity<Payload>()>
	void wakeOnEvent( Domain d ) {
		bus->wakeDomainOn<Payload, Capacity>( domainId( d ) );
	}

	void wake( DomainId domain, SimTimeNs atNs ) {
		if ( domain >= domainCapacity || !domains[domain].registered )
			throw std::out_of_range( "Cannot wake unregistered domain" );
		auto& w = workers[domain];
		const SimTimeNs clamped = std::max( atNs, currentTimeNs );
		if ( clamped < w.eventWakeNs ) {
			w.eventWakeNs = clamped;
			const SimTimeNs due = computeEarliestDue( domain );
			dueTime[domain] = due;
			if ( !inFlightIoMask_.test( domain ) )
				w.stats.nextDueNs = due;
		}
	}

	void wake( Domain d, SimTimeNs atNs ) { wake( domainId( d ), atNs ); }

	void sleep( DomainId domain ) {
		if ( domain >= domainCapacity || !domains[domain].registered )
			return;
		if ( inFlightIoMask_.test( domain ) ) [[unlikely]]
			joinAsyncIoDomain( domain );
		auto& w = workers[domain];
		w.asleep = true;
		w.nextPeriodicNs = kNeverNs;
		w.stats.asleep = true;
		const SimTimeNs due = computeEarliestDue( domain );
		dueTime[domain] = due;
		w.stats.nextDueNs = due;
	}

	void sleep( Domain d ) { sleep( domainId( d ) ); }

	AdvanceSummary advanceBy( SimTimeNs deltaNs ) {
		if ( deltaNs > kNeverNs - currentTimeNs )
			throw std::overflow_error( "advanceBy overflows SimTimeNs" );
		return advanceTo( currentTimeNs + deltaNs );
	}

	AdvanceSummary advanceBySeconds( double seconds ) {
		if ( !std::isfinite( seconds ) || seconds < 0.0 )
			throw std::invalid_argument( "Invalid or negative advanceBySeconds" );
		const double scaled = seconds * double( kSecondNs ) + 0.5;
		if ( scaled >= double( kNeverNs - currentTimeNs ) )
			throw std::overflow_error( "advanceBySeconds overflows SimTimeNs" );
		return advanceBy( static_cast<SimTimeNs>( scaled ) );
	}

	AdvanceSummary stepFrame( SimTimeNs frameDtNs ) {
		AdvanceSummary summary = advanceBy( frameDtNs );
		summary.presentation = runPresentation( frameDtNs );
		summary.eventsCommitted += summary.presentation.eventsCommitted;
		summary.domainsWoken += summary.presentation.domainsWoken;
		summary.effectErrors += summary.presentation.effectErrors;
		const uint32_t nOut =
			std::min<uint32_t>( summary.presentation.outcomeCount, uint32_t( kMaxInlineSummaryErrors ) );
		for ( uint32_t i = 0; i < nOut; ++i ) {
			if ( summary.presentation.outcomes[i].failed )
				summary.recordFailure( summary.presentation.outcomes[i].error );
		}
		return summary;
	}

	AdvanceSummary advanceTo( SimTimeNs targetTimeNs ) {
		if ( targetTimeNs < currentTimeNs )
			throw std::logic_error( "Cannot rewind SystemScheduler clock" );
		ensureSchedulingTablesReady();
		AdvanceSummary summary{};
		for ( size_t i = 0; i < activeCount; ++i )
			stepsThisAdvanceScratch[activeList[i]] = 0u;

		reapCompletedAsyncIO( &summary );
		summary.domainsWoken += flushAndWake( currentTimeNs, &summary.eventsCommitted, &summary );

		uint32_t causalIter = 0;
		bool budgetExhausted = false;
		DomainId exhaustedDomain = 0;

		while ( true ) {
			if ( activeInFlightIoCount_ > 0u ) [[unlikely]]
				reapCompletedAsyncIO( &summary );

			// Scan compact hot dueTime[] via scheduledMask.
			SimTimeNs nextNs = kNeverNs;
			DomainId firstDueDomain = 0;
			scheduledMask.forEachSetBit( [&]( DomainId id ) noexcept {
				const SimTimeNs due = dueTime[id];
				if ( due <= targetTimeNs && due < nextNs ) {
					nextNs = due;
					firstDueDomain = id;
				}
			} );
			if ( nextNs == kNeverNs )
				break;

			// Join any in-flight asyncIOLane domain before currentTimeNs would reach or pass
			// its scheduled periodic deadline or event wake, then re-scan with committed state.
			if ( activeInFlightIoCount_ > 0u ) [[unlikely]] {
				bool joinedDeadline = false;
				std::exception_ptr deadlineErr{};
				for ( size_t k = activeInFlightIoCount_; k > 0u; --k ) {
					const DomainId ioId = activeInFlightIoList_[k - 1u];
					if ( dueTime[ioId] <= nextNs ) {
						joinAsyncIoAtIndex( k - 1u, &summary, deadlineErr );
						joinedDeadline = true;
					}
				}
				if ( joinedDeadline ) {
					flushPostJoinEvents( &summary );
					if ( deadlineErr )
						std::rethrow_exception( deadlineErr );
					continue;
				}
			}

			if ( causalIter >= maxCausalIters ) {
				budgetExhausted = true;
				exhaustedDomain = firstDueDomain;
				break;
			}
			++causalIter;

			// activeList is pre-sorted by (priority, id): zero std::sort per tick!
			uint32_t dueCount = 0;
			pendingMaskScratch.clear();
			for ( size_t i = 0; i < activeCount; ++i ) {
				const DomainId id = activeList[i];
				if ( dueTime[id] != nextNs )
					continue;
				if ( stepsThisAdvanceScratch[id] >= domains[id].config.maxCatchUpSteps ) [[unlikely]] {
					if ( inFlightIoMask_.test( id ) ) [[unlikely]]
						joinAsyncIoDomain( id, &summary );
					const auto& cfg = domains[id].config;
					auto& w = workers[id];
					++w.stats.clampedSteps;
					if ( cfg.rate.isPeriodic() && !w.asleep ) {
						w.epochOriginNs = targetTimeNs;
						w.periodicStepIndex = 1;
						w.nextPeriodicNs = targetTimeNs + cfg.rate.timeForTick( 1 );
					}
					// Never wipe pending EventBus wakeups to kNeverNs on catch-up clamp:
					// defer to targetTimeNs + 1 so EventDriven/asleep domains drain queued events
					// on the very next advance instead of stranding them permanently.
					if ( w.eventWakeNs <= targetTimeNs ) {
						w.eventWakeNs = ( targetTimeNs < kNeverNs ) ? ( targetTimeNs + 1 ) : kNeverNs;
					}
					const SimTimeNs updated = computeEarliestDue( id );
					dueTime[id] = updated;
					w.stats.nextDueNs = updated;
					continue;
				}
				dueBatchScratch[dueCount++] = id;
				pendingMaskScratch.set( id );
			}
			if ( dueCount == 0 )
				continue;

			currentTimeNs = std::max( currentTimeNs, nextNs );
			const SimTimeNs execNs = currentTimeNs;

			// O(D) register-only resource conflict wave partitioning (exact transitive priority order).
			while ( pendingMaskScratch.any() ) {
				uint32_t waveCount = 0;
				waveMaskScratch.clear();
				uint64_t waveReads = 0;
				uint64_t waveWrites = 0;
				bool waveHasUnsafe = false;
				bool waveHasAny = false;

				for ( uint32_t i = 0; i < dueCount; ++i ) {
					const DomainId candidate = dueBatchScratch[i];
					if ( !pendingMaskScratch.test( candidate ) )
						continue;
					const auto& acc = domainAccess[candidate];
					const bool hasConflict = waveHasUnsafe || ( waveHasAny && !acc.parallelSafe ) ||
											 ( ( waveWrites & ( acc.reads | acc.writes ) ) != 0u ) ||
											 ( ( acc.writes & waveReads ) != 0u );
					if ( !hasConflict ) {
						waveScratch[waveCount++] = candidate;
						waveMaskScratch.set( candidate );
						pendingMaskScratch.reset( candidate );
					}
					// Preserve transitive priority order: lower-priority domains that conflict
					// with a deferred higher-priority domain must wait behind it.
					waveReads |= acc.reads;
					waveWrites |= acc.writes;
					waveHasUnsafe = waveHasUnsafe || ( !acc.parallelSafe );
					waveHasAny = true;
				}

				// Join any decoupled in-flight asyncIOLane domains that conflict with this wave
				// (or all in-flight IO if parallel execution was disabled).
				if ( activeInFlightIoCount_ > 0u ) [[unlikely]] {
					if ( !allowParallel )
						flushAsyncIOImpl( &summary );
					else
						joinConflictingAsyncIO( waveScratch.data(), waveCount, &summary );
				}

				bool waveHasAsyncIO = false;
				waveEventWakeMaskScratch.clear();
				for ( uint32_t j = 0; j < waveCount; ++j ) {
					const DomainId id = waveScratch[j];
					auto& w = workers[id];
					if ( w.eventWakeNs <= execNs ) {
						waveEventWakeMaskScratch.set( id );
						w.eventWakeNs = kNeverNs;
					}
					++stepsThisAdvanceScratch[id];
					if ( domainAccess[id].asyncIOLane )
						waveHasAsyncIO = true;
				}

				if ( allowParallel && ( waveCount > 1 || waveHasAsyncIO ) ) {
					++summary.parallelWaves;
					const uint32_t syncCommitCount =
						dispatchParallelWave( waveScratch.data(), waveCount, execNs, waveEventWakeMaskScratch );
					if ( syncCommitCount > 0u )
						summary.effectErrors +=
							commitWaveResults( syncCommitScratch.data(), syncCommitCount, &summary );
				} else {
					for ( uint32_t j = 0; j < waveCount; ++j ) {
						const DomainId id = waveScratch[j];
						const bool byEvent = waveEventWakeMaskScratch.test( id );
						executeOneDomain( id, execNs, byEvent );
					}
					summary.effectErrors += commitWaveResults( waveScratch.data(), waveCount, &summary );
				}

				summary.totalTicks += waveCount;

				if ( activeInFlightBusIoCount_ > 0u ) [[unlikely]]
					joinBusUsingAsyncIO( &summary );

				const uint32_t committed = bus->flush( [&]( DomainId dom, SimTimeNs eventNs ) {
					if ( dom >= domainCapacity || !registeredMask.test( dom ) )
						return;
					auto& targetW = workers[dom];
					const SimTimeNs wakeAt = std::max( eventNs, execNs );
					const bool inCurrentWave = waveMaskScratch.test( dom );
					const SimTimeNs resolvedNs = inCurrentWave ? std::max( wakeAt, execNs + 1 ) : wakeAt;
					if ( resolvedNs < targetW.eventWakeNs ) {
						targetW.eventWakeNs = resolvedNs;
						const SimTimeNs due = computeEarliestDue( dom );
						dueTime[dom] = due;
						if ( !inFlightIoMask_.test( dom ) )
							targetW.stats.nextDueNs = due;
						++summary.domainsWoken;
					}
				} );
				summary.eventsCommitted += committed;
			}
		}

		if ( budgetExhausted ) {
			const TickError budgetErr{ TickErrorKind::BudgetExceeded, EventError::HandlerFault, exhaustedDomain,
									   maxCausalIters };
			++summary.effectErrors;
			summary.recordFailure( budgetErr );
			if ( errorHandler ) {
				errorHandler( budgetErr );
			}
			summary.simTimeNs = currentTimeNs;
			return summary;
		}
		currentTimeNs = std::max( currentTimeNs, targetTimeNs );
		summary.simTimeNs = currentTimeNs;
		return summary;
	}

	PresentationSummary runPresentation( SimTimeNs frameDtNs ) {
		ensureSchedulingTablesReady();
		PresentationSummary pres{};
		if ( activeInFlightIoCount_ > 0u ) [[unlikely]]
			reapCompletedAsyncIO( nullptr );

		// Pre-flush staged EventBus::tryPublish() events so sleeping VariableFrame domains
		// wake cleanly at the presentation boundary before readiness is evaluated.
		pres.domainsWoken += flushAndWake( currentTimeNs, &pres.eventsCommitted, nullptr );

		if ( presentationMask.any() ) {
			for ( size_t i = 0; i < activeCount; ++i ) {
				const DomainId id = activeList[i];
				if ( !presentationMask.test( id ) )
					continue;
				const auto& e = domains[id];
				auto& w = workers[id];

				const bool wokenByEvent = ( w.eventWakeNs <= currentTimeNs );
				const bool deferredDue =
					( !w.asleep && w.nextPeriodicNs != kNeverNs && w.nextPeriodicNs <= currentTimeNs );
				const bool activeEveryFrame = ( !w.asleep && w.nextPeriodicNs == kNeverNs );
				if ( !wokenByEvent && !deferredDue && !activeEveryFrame ) {
					++pres.domainsSkippedSleeping;
					pres.recordOutcome( PresentationDomainOutcome{
						id, false, true, false, w.asleep, false,
						w.asleep ? TickAction::Sleep : TickAction::DeferToNext, TickError{} } );
					continue;
				}

				if ( activeInFlightIoCount_ > 0u ) [[unlikely]]
					joinConflictingAsyncIO( &id, 1u, nullptr );

				const bool wasAsleep = w.asleep;
				if ( wokenByEvent )
					w.eventWakeNs = kNeverNs;

				const TickClockView clockView{
					e.config.id, currentTimeNs, frameDtNs, double( frameDtNs ) * 1e-9, w.stats.ticksExecuted, 0,
					1,			 wokenByEvent,	this };
				const EventRuntime eventRt{ domainAccess[id].usesEventBus ? bus : nullptr, currentTimeNs,
											e.config.id, 0 };
				auto res = e.effect.run( fx::makeEnv( clockView, eventRt ) );

				TickOutcome outcome = wasAsleep ? TickOutcome::sleepUntilEvent() : TickOutcome::keepRunning();
				bool failed = false;
				TickError err{};
				if ( res ) {
					outcome = res.value();
				} else {
					failed = true;
					err = res.error();
					++w.stats.effectErrors;
					++pres.effectErrors;
					if ( errorHandler )
						errorHandler( err );
				}

				w.lastTickNs = currentTimeNs;
				w.hasRun = true;
				++w.stats.ticksExecuted;
				w.stats.lastTickNs = currentTimeNs;
				if ( wokenByEvent ) {
					++w.stats.eventWakeups;
					++pres.eventWakeups;
				}
				++pres.domainsExecuted;

				if ( outcome.action == TickAction::Sleep ) {
					w.asleep = true;
					w.nextPeriodicNs = kNeverNs;
				} else if ( outcome.action == TickAction::DeferToNext && outcome.explicitNextNs != kNeverNs ) {
					w.asleep = false;
					w.nextPeriodicNs = std::max( outcome.explicitNextNs, currentTimeNs + 1 );
				} else if ( outcome.action == TickAction::DeferAfter ) {
					const SimTimeNs delay = std::max<SimTimeNs>( 1, outcome.explicitNextNs );
					w.asleep = false;
					w.nextPeriodicNs = ( delay >= kNeverNs - currentTimeNs ) ? ( kNeverNs - 1 ) : ( currentTimeNs + delay );
				} else {
					w.asleep = false;
					w.nextPeriodicNs = kNeverNs;
				}
				w.stats.asleep = w.asleep;
				const SimTimeNs due = computeEarliestDue( id );
				dueTime[id] = due;
				w.stats.nextDueNs = due;

				pres.recordOutcome( PresentationDomainOutcome{
					id, true, false, wokenByEvent, w.asleep, failed, outcome.action, err } );
			}
		}

		pres.domainsWoken += flushAndWake( currentTimeNs, &pres.eventsCommitted, nullptr );
		return pres;
	}

	double alpha( DomainId domain ) const {
		if ( domain >= domainCapacity || !domains[domain].registered )
			return 1.0;
		if ( inFlightIoMask_.test( domain ) ) [[unlikely]]
			joinAsyncIoDomain( domain );
		const auto& w = workers[domain];
		if ( w.asleep || w.nextPeriodicNs == kNeverNs || w.nextPeriodicNs <= w.lastTickNs )
			return 1.0;
		if ( currentTimeNs <= w.lastTickNs )
			return 0.0;
		if ( currentTimeNs >= w.nextPeriodicNs )
			return 1.0;
		return double( currentTimeNs - w.lastTickNs ) / double( w.nextPeriodicNs - w.lastTickNs );
	}

	double alpha( Domain d ) const { return alpha( domainId( d ) ); }

	DomainStats stats( DomainId domain ) const {
		if ( domain >= domainCapacity || !domains[domain].registered )
			return {};
		if ( inFlightIoMask_.test( domain ) ) [[unlikely]]
			joinAsyncIoDomain( domain );
		return workers[domain].stats;
	}

	DomainStats stats( Domain d ) const { return stats( domainId( d ) ); }

	// Capture deterministic clock & O(live) EventBus state into a reusable snapshot (0 allocs on reuse!).
	void snapshotInto( SchedulerSnapshot& snap ) const {
		if ( activeInFlightIoCount_ > 0u ) [[unlikely]]
			flushAsyncIOImpl();
		snap.currentTimeNs = currentTimeNs;
		const size_t extraNeeded = domainCapacity > kMaxDomains ? ( domainCapacity - kMaxDomains ) : 0u;
		if ( snap.extraClocks.size() < extraNeeded )
			snap.extraClocks.resize( extraNeeded );
		for ( size_t i = 0; i < activeCount; ++i ) {
			const DomainId id = activeList[i];
			const auto& w = workers[id];
			const SchedulerSnapshot::DomainClock dc{
				w.periodicStepIndex,   w.epochOriginNs,		 w.lastTickNs, w.nextPeriodicNs, w.eventWakeNs,
				w.stats.ticksExecuted, w.stats.eventWakeups, w.asleep,	   w.hasRun };
			if ( id < kMaxDomains )
				snap.clocks[id] = dc;
			else
				snap.extraClocks[id - kMaxDomains] = dc;
		}
		if ( bus )
			bus->snapshotInto( snap.busSnapshot );
		else
			snap.busSnapshot.clear();
	}

	SchedulerSnapshot snapshot() const {
		SchedulerSnapshot snap{};
		snapshotInto( snap );
		return snap;
	}

	void restore( const SchedulerSnapshot& snap ) {
		if ( activeInFlightIoCount_ > 0u ) [[unlikely]]
			flushAsyncIOImpl();
		currentTimeNs = snap.currentTimeNs;
		for ( size_t i = 0; i < activeCount; ++i ) {
			const DomainId id = activeList[i];
			auto& w = workers[id];
			const SchedulerSnapshot::DomainClock c =
				( id < kMaxDomains ) ? snap.clocks[id]
									 : ( ( size_t( id - kMaxDomains ) < snap.extraClocks.size() )
											 ? snap.extraClocks[id - kMaxDomains]
											 : SchedulerSnapshot::DomainClock{} );
			w.periodicStepIndex = c.periodicStepIndex;
			w.epochOriginNs = c.epochOriginNs;
			w.lastTickNs = c.lastTickNs;
			w.nextPeriodicNs = c.nextPeriodicNs;
			w.eventWakeNs = c.eventWakeNs;
			w.stats.ticksExecuted = c.ticksExecuted;
			w.stats.eventWakeups = c.eventWakeups;
			w.asleep = c.asleep;
			w.hasRun = c.hasRun;
			w.stats.asleep = w.asleep;
			w.stats.lastTickNs = w.lastTickNs;
			w.waveErrorCount = 0;
			w.waveErrorStored = 0;
			w.overflowWaveErrors.clear();
			inFlightPeriodicDeadline_[id] = kNeverNs;
			const SimTimeNs due = computeEarliestDue( id );
			dueTime[id] = due;
			w.stats.nextDueNs = due;
		}
		if ( bus )
			bus->restore( snap.busSnapshot );
	}

	// Export live causal multi-rate topology as GraphViz DOT for debugging/profiling.
	std::string exportTopologyDot() const {
		if ( activeInFlightIoCount_ > 0u ) [[unlikely]]
			flushAsyncIOImpl();
		std::ostringstream oss;
		oss << "digraph OrraTickTopology {\n";
		registeredMask.forEachSetBit( [&]( DomainId id ) {
			const auto& e = domains[id];
			const auto& w = workers[id];
			oss << "  d" << e.config.id << " [label=\"" << e.config.name << "\\n";
			if ( e.config.mode == TickMode::EventDriven )
				oss << "EventDriven (0 Hz)";
			else if ( e.config.mode == TickMode::VariableFrame )
				oss << "VariableFrame";
			else
				oss << e.config.rate.hertz() << " Hz";
			oss << " | ticks=" << w.stats.ticksExecuted << "\"];\n";
		} );
		for ( const auto& edge : edges ) {
			oss << "  d" << edge.producer << " -> d" << edge.consumer << " [label=\"" << edge.eventName
				<< ( edge.wakesConsumer ? " [wake]" : "" ) << "\"];\n";
		}
		oss << "}\n";
		return oss.str();
	}

	uint64_t digest() const {
		if ( activeInFlightIoCount_ > 0u ) [[unlikely]]
			flushAsyncIOImpl();
		uint64_t h = 14695981039346656037ull;
		auto mix = [&]( uint64_t v ) { h = ( h ^ v ) * 1099511628211ull; };
		mix( currentTimeNs );
		registeredMask.forEachSetBit( [&]( DomainId id ) noexcept {
			const auto& e = domains[id];
			const auto& w = workers[id];
			mix( e.config.id );
			mix( w.stats.ticksExecuted );
			mix( w.lastTickNs );
			mix( w.nextPeriodicNs );
			mix( w.eventWakeNs );
			mix( uint64_t( w.asleep ) );
		} );
		if ( bus )
			mix( bus->digest() );
		return h;
	}

	DomainConfig presetFor( Domain d ) const noexcept { return preset( d, config_ ); }

	static DomainConfig preset( Domain d, const SystemSchedulerConfig& cfg ) noexcept {
		const auto catchUp = [&]( uint32_t domainDefault ) noexcept -> uint32_t {
			return cfg.defaultMaxCatchUpSteps != 4u ? cfg.defaultMaxCatchUpSteps : domainDefault;
		};
		switch ( d ) {
			case Domain::InputControl:
				return { domainId( d ),
						 "InputControl",
						 TickMode::FixedRate,
						 TickRate::hz( cfg.inputControlHz ),
						 1,
						 catchUp( 4u ),
						 10,
						 mask( Resource::RigidBodies ),
						 Resource::InputState | Resource::ControlState,
						 false,
						 true,
						 false };
			case Domain::RigidPhysics:
				return { domainId( d ),
						 "RigidPhysics",
						 TickMode::Substepped,
						 TickRate::hz( cfg.rigidPhysicsHz ),
						 cfg.rigidPhysicsSubsteps,
						 catchUp( 4u ),
						 20,
						 Resource::InputState | Resource::FluidField,
						 mask( Resource::RigidBodies ),
						 false,
						 true,
						 false };
			case Domain::AnimationIK:
				return { domainId( d ),
						 "AnimationIK",
						 TickMode::FixedRate,
						 TickRate::hz( cfg.animationIkHz ),
						 1,
						 catchUp( 4u ),
						 30,
						 Resource::InputState | Resource::RigidBodies,
						 mask( Resource::AnimationPose ),
						 false,
						 true,
						 false };
			case Domain::FluidSimulation:
				return { domainId( d ),
						 "FluidSimulation",
						 TickMode::FixedRate,
						 TickRate::hz( cfg.fluidSimulationHz ),
						 1,
						 catchUp( 3u ),
						 40,
						 Resource::WeatherState | Resource::RigidBodies,
						 mask( Resource::FluidField ),
						 false,
						 true,
						 false };
			case Domain::AudioHaptics:
				return { domainId( d ),
						 "AudioHaptics",
						 TickMode::FixedRate,
						 TickRate::hz( cfg.audioHapticsHz ),
						 1,
						 catchUp( 2u ),
						 45,
						 Resource::InputState | Resource::ControlState,
						 mask( Resource::AudioState ),
						 false,
						 true,
						 false };
			case Domain::GasAtmosphere:
				return { domainId( d ),
						 "GasAtmosphere",
						 TickMode::FixedRate,
						 TickRate::hz( cfg.gasAtmosphereHz ),
						 1,
						 catchUp( 2u ),
						 50,
						 mask( Resource::WeatherState ),
						 mask( Resource::GasField ),
						 false,
						 true,
						 false };
			case Domain::AiHtnPlanning:
				return { domainId( d ),
						 "AiHtnPlanning",
						 TickMode::FixedRate,
						 TickRate::hz( cfg.aiHtnPlanningHz ),
						 1,
						 catchUp( 2u ),
						 60,
						 Resource::InputState | Resource::ControlState,
						 mask( Resource::AiWorldState ),
						 false,
						 true,
						 false };
			case Domain::ProceduralStreaming:
				return { domainId( d ),
						 "ProceduralStreaming",
						 TickMode::FixedRate,
						 TickRate::hz( cfg.proceduralStreamingHz ),
						 1,
						 catchUp( 2u ),
						 70,
						 mask( Resource::InputState ),
						 mask( Resource::StreamingWorld ),
						 false,
						 true,
						 false };
			case Domain::WeatherClouds:
				return { domainId( d ),
						 "WeatherClouds",
						 TickMode::FixedRate,
						 TickRate::hz( cfg.weatherCloudsHz ),
						 1,
						 catchUp( 2u ),
						 80,
						 mask( Resource::None ),
						 mask( Resource::WeatherState ),
						 false,
						 true,
						 false };
			case Domain::ThermalTransfer:
				return { domainId( d ),
						 "ThermalTransfer",
						 TickMode::FixedRate,
						 TickRate::hz( cfg.thermalTransferHz ),
						 1,
						 catchUp( 1u ),
						 90,
						 Resource::FluidField | Resource::WeatherState | Resource::GasField,
						 mask( Resource::ThermalState ),
						 false,
						 true,
						 false };
			case Domain::FractureDeformation:
				return { domainId( d ),
						 "FractureDeformation",
						 TickMode::EventDriven,
						 TickRate::eventDriven(),
						 1,
						 catchUp( 8u ),
						 25,
						 mask( Resource::RigidBodies ),
						 mask( Resource::DeformationField ),
						 true,
						 true,
						 false };
			case Domain::CheckpointIO:
				return { domainId( d ),
						 "CheckpointIO",
						 TickMode::EventDriven,
						 TickRate::eventDriven(),
						 1,
						 catchUp( 2u ),
						 95,
						 mask( Resource::None ),
						 mask( Resource::CheckpointState ),
						 true,
						 true,
						 true };
			case Domain::PresentationRender:
			case Domain::Count:
			default:
				return { domainId( Domain::PresentationRender ),
						 "PresentationRender",
						 TickMode::VariableFrame,
						 TickRate::eventDriven(),
						 1,
						 1,
						 100,
						 Resource::RigidBodies | Resource::AnimationPose | Resource::FluidField |
							 Resource::WeatherState,
						 mask( Resource::RenderState ),
						 false,
						 false,
						 false };
		}
	}

	static DomainConfig preset( Domain d ) noexcept { return preset( d, SystemSchedulerConfig{} ); }
};

} // namespace engine::tick
