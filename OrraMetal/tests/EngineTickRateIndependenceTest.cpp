// ============================================================================
// EngineTickRateIndependenceTest.cpp — Pure C++20 Engine-Wide Tick-Rate
// Independence, Zero-Alloc & Bitwise-Determinism Proof Suite (Review.md #30)
//
// Proves equal simulated duration (3.0 s exact) across ALL 6 step schedules:
//   1.  30 Hz uniform   ( 90 steps)
//   2.  60 Hz uniform   (180 steps)
//   3. 120 Hz uniform   (360 steps)
//   4. 144 Hz uniform   (432 steps)
//   5. 240 Hz uniform   (720 steps)
//   6. VariableDt       (174 irregular frames spanning 4.17..33.33 ms, exact 3.0 s)
//
// Covered Engine subsystems:
//   - Suite 1: Core Rational Scheduler (`SystemScheduler` + `TickRate` + `EventBus`)
//   - Suite 2: Rigid Physics Fall, Rest & Exponential Damping (`ParallelPhysicsWorld`
//              & `TgsSoftCcdSolver`)
//   - Suite 3: Character Movement, Kinetic Load-Balance & Physiological Exertion
//              (`CharacterMovementController`, `LoadBalanceAndFootingSolver`,
//               `PhysiologyExertionSystem`)
//   - Suite 4: Weather Synoptic Relaxation, Snow/Glaze Accumulation & Exponential
//              Meltwater Refreeze (`AtmosphericWeatherDirector`,
//              `PrecipitationSnowAndLensEngine`)
//   - Suite 5: Camera Spring-Arm, Trauma Shake & Lock-On Framing Damping
//              (`FollowSpringArmRig`, `TraumaShake`, `PrecisionBossLockOnRig`)
//
// Enforces tight physical convergence across all 6 schedules, 0 steady-state
// heap allocations, and exact bitwise repeat-run determinism.
//
// Standalone compile:
//   clang++ -std=c++20 -O2 -Wall -Wextra -Werror -IOrraMetal \
//     OrraMetal/tests/EngineTickRateIndependenceTest.cpp \
//     -o Saved/OrraMetal/EngineTickRateIndependenceTest -lz -lcompression -framework Accelerate
// ============================================================================

#include "Engine/Biomechanics/PhysiologyExertion.hpp"
#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/TracksAndFollow/SmartFollowAndFraming.hpp"
#include "Engine/Character/CharacterMovementController.hpp"
#include "Engine/Character/KineticParkourAndFlow.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"
#include "Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"
#include "Engine/World/Weather/Frontier/AtmosphericWeatherCore.hpp"
#include "Engine/World/Weather/Frontier/PrecipitationSnowAndLensOptics.hpp"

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
#include <simd/simd.h>
#include <string>
#include <vector>

// ============================================================================
// Global Allocation Instrumentation (Strict Zero-Steady-State Heap Proof)
// ============================================================================
namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* allocImpl( std::size_t size, std::size_t align ) {
	if ( gTrackAllocs.load( std::memory_order_acquire ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	}
	const std::size_t req = size ? size : 1u;
	void* p = nullptr;
	if ( align <= alignof( std::max_align_t ) ) {
		p = std::malloc( req );
	} else {
		const std::size_t eff = std::max<std::size_t>( align, sizeof( void* ) );
		if ( ::posix_memalign( &p, eff, req ) != 0 ) {
			p = nullptr;
		}
	}
	if ( !p ) {
		throw std::bad_alloc();
	}
	return p;
}

} // namespace

void* operator new( std::size_t size ) {
	return allocImpl( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return allocImpl( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return allocImpl( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return allocImpl( size, static_cast<std::size_t>( al ) );
}
void* operator new( std::size_t size, const std::nothrow_t& ) noexcept {
	try {
		return allocImpl( size, alignof( std::max_align_t ) );
	} catch ( ... ) {
		return nullptr;
	}
}
void* operator new[]( std::size_t size, const std::nothrow_t& ) noexcept {
	try {
		return allocImpl( size, alignof( std::max_align_t ) );
	} catch ( ... ) {
		return nullptr;
	}
}
void* operator new( std::size_t size, std::align_val_t al, const std::nothrow_t& ) noexcept {
	try {
		return allocImpl( size, static_cast<std::size_t>( al ) );
	} catch ( ... ) {
		return nullptr;
	}
}
void* operator new[]( std::size_t size, std::align_val_t al, const std::nothrow_t& ) noexcept {
	try {
		return allocImpl( size, static_cast<std::size_t>( al ) );
	} catch ( ... ) {
		return nullptr;
	}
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
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

struct ScopedAllocCounter {
	uint64_t* target = nullptr;
	ScopedAllocCounter( uint64_t& out ) noexcept : target( &out ) {
		gAllocCount.store( 0ull, std::memory_order_relaxed );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedAllocCounter() noexcept {
		gTrackAllocs.store( false, std::memory_order_release );
		if ( target != nullptr ) {
			*target += gAllocCount.load( std::memory_order_acquire );
		}
	}
};

void require( bool cond, std::string_view msg ) {
	if ( !cond ) {
		std::fprintf( stderr, "[FAIL] EngineTickRateIndependenceTest: %.*s\n", static_cast<int>( msg.size() ),
					  msg.data() );
		std::exit( 1 );
	}
}

void hashFloat( uint64_t& h, float v ) noexcept {
	if ( v == 0.0f ) {
		v = 0.0f;
	}
	uint32_t bits = 0u;
	std::memcpy( &bits, &v, sizeof( bits ) );
	h ^= static_cast<uint64_t>( bits );
	h *= 1099511628211ull;
}

void hashU64( uint64_t& h, uint64_t v ) noexcept {
	h ^= v;
	h *= 1099511628211ull;
}

// ============================================================================
// Exact 3.0 s Step Schedule Generator (30/60/120/144/240 Hz & VariableDt)
// Every schedule partitions exact 0.5 s blocks (500,000,000 ns) so milestones
// at 0.5 s, 1.5 s, and 3.0 s align to the exact nanosecond across ALL rates.
// ============================================================================

inline constexpr uint64_t kTotalDurationNs = 3'000'000'000ull; // 3.0 s exact
inline constexpr uint64_t kHalfSecondNs = 500'000'000ull;	   // 0.5 s exact
inline constexpr size_t kScheduleCount = 6u;

struct StepSchedule {
	const char* name = "";
	std::vector<uint64_t> stepNs{};
	std::vector<float> stepSec{};
	std::vector<uint64_t> cumNs{};
};

StepSchedule makeUniformSchedule( const char* name, uint32_t hz ) {
	StepSchedule s{};
	s.name = name;
	const uint64_t totalSteps = static_cast<uint64_t>( hz ) * 3ull;
	s.stepNs.reserve( totalSteps );
	s.stepSec.reserve( totalSteps );
	s.cumNs.reserve( totalSteps );

	uint64_t prevNs = 0ull;
	for ( uint64_t i = 1ull; i <= totalSteps; ++i ) {
		const uint64_t curNs = ( i * kTotalDurationNs ) / totalSteps;
		const uint64_t dNs = curNs - prevNs;
		s.stepNs.push_back( dNs );
		s.stepSec.push_back( static_cast<float>( static_cast<double>( dNs ) * 1e-9 ) );
		s.cumNs.push_back( curNs );
		prevNs = curNs;
	}
	require( prevNs == kTotalDurationNs, std::string( "Uniform schedule duration mismatch for " ) + name );
	return s;
}

StepSchedule makeVariableSchedule() {
	// 29 irregular frames spanning [4.17 ms, 33.33 ms] (240 Hz..30 Hz), summing to EXACTLY 500,000,000 ns.
	static constexpr std::array<uint64_t, 29> kHalfSecPatternNs = {
		33'333'333ull, 4'166'667ull,  20'833'333ull, 8'333'333ull,  25'000'000ull,
		6'944'444ull,  16'666'667ull, 11'111'111ull, 33'333'333ull, 8'333'333ull,
		25'000'000ull, 16'666'667ull, 20'833'333ull, 11'111'111ull, 4'166'667ull,
		33'333'333ull, 16'666'667ull, 6'944'444ull,  25'000'000ull, 8'333'333ull,
		20'833'333ull, 11'111'111ull, 16'666'667ull, 33'333'333ull, 8'333'333ull,
		20'833'333ull, 11'111'111ull, 25'000'000ull, 16'666'670ull,
	};

	uint64_t blockSum = 0ull;
	for ( uint64_t d : kHalfSecPatternNs ) {
		blockSum += d;
	}
	require( blockSum == kHalfSecondNs,
			 "VariableDt 0.5 s block sum mismatch: " + std::to_string( blockSum ) );

	StepSchedule s{};
	s.name = "VariableDt";
	s.stepNs.reserve( kHalfSecPatternNs.size() * 6u );
	s.stepSec.reserve( kHalfSecPatternNs.size() * 6u );
	s.cumNs.reserve( kHalfSecPatternNs.size() * 6u );

	uint64_t cum = 0ull;
	for ( uint32_t blk = 0u; blk < 6u; ++blk ) {
		for ( uint64_t dNs : kHalfSecPatternNs ) {
			cum += dNs;
			s.stepNs.push_back( dNs );
			s.stepSec.push_back( static_cast<float>( static_cast<double>( dNs ) * 1e-9 ) );
			s.cumNs.push_back( cum );
		}
	}
	require( cum == kTotalDurationNs, "VariableDt 3.0 s total duration mismatch" );
	return s;
}

std::array<StepSchedule, kScheduleCount> buildAllSchedules() {
	return {
		makeUniformSchedule( "30Hz", 30u ),
		makeUniformSchedule( "60Hz", 60u ),
		makeUniformSchedule( "120Hz", 120u ),
		makeUniformSchedule( "144Hz", 144u ),
		makeUniformSchedule( "240Hz", 240u ),
		makeVariableSchedule(),
	};
}

// ============================================================================
// Suite 1: Core Rational Scheduler (`SystemScheduler` + `TickRate`)
// ============================================================================

struct SchedulerRunResult {
	uint64_t ticks120 = 0ull;
	uint64_t ticks60 = 0ull;
	uint64_t ticks10 = 0ull;
	uint64_t eventWakes = 0ull;
	uint64_t eventsReceived = 0ull;
	float eventRainSum = 0.0f;
	uint64_t endNs = 0ull;
	uint64_t stateHash = 0ull;
	uint64_t steadyAllocs = 0ull;
};

SchedulerRunResult runCoreScheduler( const StepSchedule& sched ) {
	using namespace engine::events;
	using namespace engine::tick;
	namespace fx = engine::fx;

	EventBus bus{};
	SystemScheduler scheduler( bus, false );

	uint64_t hash = 14695981039346656037ull;
	uint64_t c120 = 0ull;
	uint64_t c60 = 0ull;
	uint64_t c10 = 0ull;
	uint64_t eventWakes = 0ull;
	uint64_t eventsReceived = 0ull;
	uint64_t lastEventSeq = 0ull;
	float eventRainSum = 0.0f;

	auto registerPeriodic = [&]( Domain d, uint32_t hz, uint16_t prio, uint64_t& counter ) {
		DomainConfig cfg{};
		cfg.id = domainId( d );
		cfg.name = ( hz == 120u ) ? "Rigid120" : ( hz == 60u ? "Anim60" : "Weather10" );
		cfg.mode = TickMode::FixedRate;
		cfg.rate = TickRate::hz( hz );
		cfg.maxCatchUpSteps = 32u;
		cfg.priority = prio;
		cfg.parallelSafe = false;
		scheduler.registerEffectDomain(
			cfg, fx::defer<TickOutcome, TickError, TickEnv>(
					 [&hash, &counter, &bus, hz, d]( const TickEnv& env ) {
						 const auto& clk = env.get<TickClockView>();
						 ++counter;
						 hashU64( hash, clk.simTimeNs );
						 hashU64( hash, clk.domainTick );
						 hashU64( hash, hz );
						 if ( d == Domain::WeatherClouds &&
							  ( counter == 5ull || counter == 15ull || counter == 25ull ) ) {
							 WeatherTransitionEvent ev{};
							 ev.rainIntensity = 0.25f * static_cast<float>( counter );
							 ev.stormActive = 1u;
							 bus.publish( clk.simTimeNs, domainId( Domain::WeatherClouds ), ev );
						 }
						 return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
					 } ) );
	};

	registerPeriodic( Domain::RigidPhysics, 120u, 10u, c120 );
	registerPeriodic( Domain::AnimationIK, 60u, 20u, c60 );
	registerPeriodic( Domain::WeatherClouds, 10u, 30u, c10 );

	// Event-driven sleeping domain: 0 Hz polling, wakes strictly on WeatherTransitionEvent.
	EventCursor<WeatherTransitionEvent> weatherCursor = bus.subscribe<WeatherTransitionEvent>();
	{
		DomainConfig evCfg{};
		evCfg.id = domainId( Domain::FractureDeformation );
		evCfg.name = "EventReactor";
		evCfg.mode = TickMode::EventDriven;
		evCfg.priority = 40u;
		evCfg.parallelSafe = false;
		scheduler.registerEffectDomain(
			evCfg, fx::defer<TickOutcome, TickError, TickEnv>(
					   [&hash, &bus, &weatherCursor, &eventWakes, &eventsReceived, &lastEventSeq,
						&eventRainSum]( const TickEnv& ) {
						   ++eventWakes;
						   const auto slice = bus.drain<WeatherTransitionEvent>( weatherCursor );
						   slice.forEach( [&]( const EventEnvelope<WeatherTransitionEvent>& env ) {
							   require( env.sequence > lastEventSeq,
										"EventBus sequence must be strictly monotonically increasing" );
							   lastEventSeq = env.sequence;
							   ++eventsReceived;
							   eventRainSum += env.payload.rainIntensity;
							   hashU64( hash, env.sequence );
							   hashU64( hash, env.simTimeNs );
							   hashFloat( hash, env.payload.rainIntensity );
						   } );
						   return fx::Result<TickOutcome, TickError>::success( TickOutcome::sleepUntilEvent() );
					   } ) );
		scheduler.wakeOnEvent<WeatherTransitionEvent>( Domain::FractureDeformation );
	}

	uint64_t allocs = 0ull;
	{
		ScopedAllocCounter probe( allocs );
		for ( size_t i = 0u; i < sched.cumNs.size(); ++i ) {
			const auto summary = scheduler.advanceTo( sched.cumNs[i] );
			require( summary.effectErrors == 0u, "SystemScheduler reported effect error" );
		}
	}

	SchedulerRunResult out{};
	out.ticks120 = c120;
	out.ticks60 = c60;
	out.ticks10 = c10;
	out.eventWakes = eventWakes;
	out.eventsReceived = eventsReceived;
	out.eventRainSum = eventRainSum;
	out.endNs = scheduler.nowNs();
	out.stateHash = hash ^ scheduler.digest();
	out.steadyAllocs = allocs;
	return out;
}

void testCoreRationalScheduler( const std::array<StepSchedule, kScheduleCount>& schedules ) {
	std::printf( "[Suite 1] Core Rational SystemScheduler + EventBus Wake/Sleep (3.0 s @ 30/60/120/144/240 Hz & VariableDt)...\n" );
	std::array<SchedulerRunResult, kScheduleCount> results{};
	for ( size_t i = 0u; i < kScheduleCount; ++i ) {
		results[i] = runCoreScheduler( schedules[i] );
		const SchedulerRunResult repeat = runCoreScheduler( schedules[i] );
		require( results[i].stateHash == repeat.stateHash,
				 std::string( "Core scheduler non-deterministic on " ) + schedules[i].name );
		require( results[i].steadyAllocs == 0ull,
				 std::string( "Core scheduler allocated in steady state on " ) + schedules[i].name +
					 ": " + std::to_string( results[i].steadyAllocs ) );
		require( results[i].endNs == kTotalDurationNs,
				 std::string( "Core scheduler endNs drift on " ) + schedules[i].name );
		require( results[i].ticks120 == 360ull && results[i].ticks60 == 180ull && results[i].ticks10 == 30ull,
				 std::string( "Core scheduler tick count mismatch on " ) + schedules[i].name );
		require( results[i].eventWakes == 3ull && results[i].eventsReceived == 3ull &&
					 std::fabs( results[i].eventRainSum - 11.25f ) < 1e-5f,
				 std::string( "EventBus wake/sleep ordering mismatch on " ) + schedules[i].name );
		require( results[i].stateHash == results[0].stateHash,
				 std::string( "Core scheduler state hash diverged across host frame rates on " ) +
					 schedules[i].name );
	}
	std::printf( "  PASS: Exact 360/180/30 ticks + 3 event-driven wakes (0 polls), 0 ns drift, bit-identical digest 0x%016llx, 0 allocs!\n",
				 static_cast<unsigned long long>( results[0].stateHash ) );
}

// ============================================================================
// Suite 2: Rigid Physics Fall, Rest & Exponential Damping
// ============================================================================

struct RigidDampingRun {
	float parallelSpeedMps = 0.0f;
	float parallelAngSpeedRadS = 0.0f;
	float tgsSpeedMps = 0.0f;
	float tgsAngSpeedRadS = 0.0f;
	uint64_t digest = 0ull;
	uint64_t steadyAllocs = 0ull;
};

RigidDampingRun runRigidDamping( const StepSchedule& sched ) {
	using namespace engine::physics::rigid;
	using namespace engine::physics::rigid::frontier;
	using namespace engine::physics::collision;

	constexpr float kLinDamp = 1.2f;
	constexpr float kAngDamp = 1.8f;
	const V3 v0{ 12.0f, -6.0f, 3.0f };
	const V3 w0{ 4.0f, -3.0f, 2.5f };

	// 1. ParallelPhysicsWorld free-space exponential damping
	ParallelPhysicsWorld pw{};
	pw.reserve( 8u );
	const ConvexShape box = ConvexShape::makeBox( { 50.f, 50.f, 50.f } );
	const uint32_t pwBody = pw.addBody( box, { 0.f, 0.f, 500.f }, identity, 1000.f, false, false, 0.5f, 0.0f );
	pw.storage().setVelocity( pwBody, v0 );
	pw.storage().setAngularVelocity( pwBody, w0 );
	pw.optimizeBroadphase( false, 1u );

	ParallelSolverConfig pCfg{};
	pCfg.linearDamping = kLinDamp;
	pCfg.angularDamping = kAngDamp;
	pCfg.enableSleeping = false;
	pCfg.enableGyroscopic = false;
	pCfg.enableParallel = false;
	pCfg.maxWorkerThreads = 1u;
	pCfg.emitContactEvents = false;

	// 2. TgsSoftCcdSolver free-space exponential damping
	TgsSoftCcdSolverConfig tCfg{};
	tCfg.gravityMps2 = 0.0f;
	tCfg.linearDamping = kLinDamp;
	tCfg.angularDamping = kAngDamp;
	tCfg.substepsPerFrame = 2u;
	tCfg.enableSleeping = false;
	tCfg.enableGyroscopic = false;
	tCfg.enableParallel = false;
	tCfg.maxWorkerThreads = 1u;

	TgsSoftCcdSolver tgs( tCfg );
	tgs.reserve( 8u, 32u );
	TgsBodyDesc bDesc{};
	bDesc.id = 1u;
	bDesc.shape = box;
	bDesc.positionCm = { 0.f, 0.f, 500.f };
	bDesc.velocityMps = v0;
	bDesc.angularVelocityRadS = w0;
	bDesc.enableCcd = false;
	const uint32_t tgsBody = tgs.addBody( bDesc );

	uint64_t allocs = 0ull;
	// Step 0 primes any one-time lazy solver scratch; steps 1..N-1 prove strict 0 steady-state allocs.
	pw.step( sched.stepSec[0], V3{ 0.f, 0.f, 0.f }, pCfg );
	tgs.step( sched.stepSec[0] );
	{
		ScopedAllocCounter probe( allocs );
		for ( size_t i = 1u; i < sched.stepSec.size(); ++i ) {
			pw.step( sched.stepSec[i], V3{ 0.f, 0.f, 0.f }, pCfg );
			tgs.step( sched.stepSec[i] );
		}
	}

	const V3 pwV = pw.storage().velocity( pwBody );
	const V3 pwW = pw.storage().angularVelocity( pwBody );
	const V3 tgsV = tgs.velocityMps( tgsBody );
	const V3 tgsW = tgs.angularVelocityRadS( tgsBody );

	uint64_t h = 14695981039346656037ull;
	hashFloat( h, pwV.x );
	hashFloat( h, pwV.y );
	hashFloat( h, pwV.z );
	hashFloat( h, pwW.x );
	hashFloat( h, pwW.y );
	hashFloat( h, pwW.z );
	hashFloat( h, tgsV.x );
	hashFloat( h, tgsV.y );
	hashFloat( h, tgsV.z );
	hashFloat( h, tgsW.x );
	hashFloat( h, tgsW.y );
	hashFloat( h, tgsW.z );

	return RigidDampingRun{
		simd_length( pwV ),
		simd_length( pwW ),
		simd_length( tgsV ),
		simd_length( tgsW ),
		h,
		allocs,
	};
}

struct RigidFallRestRun {
	float parallelZCm = 0.0f;
	float parallelVzMps = 0.0f;
	float tgsZCm = 0.0f;
	float tgsVzMps = 0.0f;
	uint64_t digest = 0ull;
	uint64_t steadyAllocs = 0ull;
};

RigidFallRestRun runRigidFallAndRest( const StepSchedule& sched ) {
	using namespace engine::physics::rigid;
	using namespace engine::physics::rigid::frontier;
	using namespace engine::physics::collision;

	const ConvexShape floorBox = ConvexShape::makeBox( { 2000.f, 2000.f, 100.f } );
	const ConvexShape cube = ConvexShape::makeBox( { 50.f, 50.f, 50.f } );

	// 1. ParallelPhysicsWorld fall + rest on z=0 floor (expected resting center z = 50.0 cm)
	ParallelPhysicsWorld pw{};
	pw.reserve( 16u );
	(void)pw.addBody( floorBox, { 0.f, 0.f, -100.f }, identity, 0.f, true, false, 0.6f, 0.0f );
	const uint32_t pwCube = pw.addBody( cube, { 0.f, 0.f, 400.f }, identity, 1000.f, false, false, 0.6f, 0.0f );
	pw.optimizeBroadphase( false, 1u );

	ParallelSolverConfig pCfg{};
	pCfg.velocityIterations = 10u;
	pCfg.linearDamping = 0.05f;
	pCfg.angularDamping = 0.05f;
	pCfg.enableSleeping = false;
	pCfg.enableWarmStart = true;
	pCfg.enableParallel = false;
	pCfg.maxWorkerThreads = 1u;
	pCfg.emitContactEvents = false;

	// 2. TgsSoftCcdSolver fall + rest on z=0 floor
	TgsSoftCcdSolverConfig tCfg{};
	tCfg.gravityMps2 = -9.81f;
	tCfg.linearDamping = 0.05f;
	tCfg.angularDamping = 0.05f;
	tCfg.substepsPerFrame = 4u;
	tCfg.enableSleeping = false;
	tCfg.enableParallel = false;
	tCfg.maxWorkerThreads = 1u;

	TgsSoftCcdSolver tgs( tCfg );
	tgs.reserve( 16u, 64u );
	TgsBodyDesc floorDesc{};
	floorDesc.id = 1u;
	floorDesc.shape = floorBox;
	floorDesc.positionCm = { 0.f, 0.f, -100.f };
	floorDesc.isStatic = true;
	floorDesc.friction = 0.6f;
	floorDesc.restitution = 0.0f;
	(void)tgs.addBody( floorDesc );

	TgsBodyDesc cubeDesc{};
	cubeDesc.id = 2u;
	cubeDesc.shape = cube;
	cubeDesc.positionCm = { 0.f, 0.f, 400.f };
	cubeDesc.friction = 0.6f;
	cubeDesc.restitution = 0.0f;
	const uint32_t tgsCube = tgs.addBody( cubeDesc );

	const V3 grav{ 0.f, 0.f, -9.81f };
	uint64_t steadyAllocs = 0ull;
	// Track strict 0 steady-state allocs throughout final 1.0 s (t in [2.0 s, 3.0 s], active resting contact).
	for ( size_t i = 0u; i < sched.stepSec.size(); ++i ) {
		const bool inSteadyWindow = ( sched.cumNs[i] > 2'000'000'000ull );
		if ( inSteadyWindow ) {
			ScopedAllocCounter probe( steadyAllocs );
			pw.step( sched.stepSec[i], grav, pCfg );
			tgs.step( sched.stepSec[i] );
		} else {
			pw.step( sched.stepSec[i], grav, pCfg );
			tgs.step( sched.stepSec[i] );
		}
	}

	const float pwZ = pw.storage().posZ[pwCube];
	const float pwVz = pw.storage().velZ[pwCube];
	const float tgsZ = tgs.positionCm( tgsCube ).z;
	const float tgsVz = tgs.velocityMps( tgsCube ).z;

	uint64_t h = 14695981039346656037ull;
	hashFloat( h, pwZ );
	hashFloat( h, pwVz );
	hashFloat( h, tgsZ );
	hashFloat( h, tgsVz );

	return RigidFallRestRun{ pwZ, pwVz, tgsZ, tgsVz, h, steadyAllocs };
}

struct RigidImpulseVsForceRun {
	float impulseVelXMps = 0.0f;
	float forceVelXMps = 0.0f;
	uint64_t steadyAllocs = 0ull;
};

RigidImpulseVsForceRun runRigidImpulseVsContinuousForce( const StepSchedule& sched ) {
	using namespace engine::physics::rigid;
	using namespace engine::physics::collision;

	const ConvexShape box = ConvexShape::makeBox( { 50.f, 50.f, 50.f } );

	// World A: instantaneous impulse J = m * deltaV = 1000 kg * 9.0 m/s = 9000 N*s at t = 0
	ParallelPhysicsWorld pwImp{};
	pwImp.reserve( 8u );
	const uint32_t bodyA = pwImp.addBody( box, { 0.f, 0.f, 500.f }, identity, 1000.f, false, false, 0.5f, 0.0f );
	pwImp.optimizeBroadphase( false, 1u );
	pwImp.applyImpulse( bodyA, V3{ 9000.f, 0.f, 0.f }, V3{ 0.f, 0.f, 500.f } );

	// World B: continuous constant acceleration a = 3.0 m/s^2 for 3.0 s -> integral(a dt) = 9.0 m/s
	ParallelPhysicsWorld pwFrc{};
	pwFrc.reserve( 8u );
	const uint32_t bodyB = pwFrc.addBody( box, { 0.f, 0.f, 500.f }, identity, 1000.f, false, false, 0.5f, 0.0f );
	pwFrc.optimizeBroadphase( false, 1u );

	ParallelSolverConfig cfg{};
	cfg.linearDamping = 0.0f;
	cfg.angularDamping = 0.0f;
	cfg.enableSleeping = false;
	cfg.enableGyroscopic = false;
	cfg.enableParallel = false;
	cfg.maxWorkerThreads = 1u;
	cfg.emitContactEvents = false;

	uint64_t allocs = 0ull;
	pwImp.step( sched.stepSec[0], V3{ 0.f, 0.f, 0.f }, cfg );
	pwFrc.step( sched.stepSec[0], V3{ 3.0f, 0.f, 0.f }, cfg );
	{
		ScopedAllocCounter probe( allocs );
		for ( size_t i = 1u; i < sched.stepSec.size(); ++i ) {
			pwImp.step( sched.stepSec[i], V3{ 0.f, 0.f, 0.f }, cfg );
			pwFrc.step( sched.stepSec[i], V3{ 3.0f, 0.f, 0.f }, cfg );
		}
	}

	return RigidImpulseVsForceRun{
		pwImp.storage().velocity( bodyA ).x,
		pwFrc.storage().velocity( bodyB ).x,
		allocs,
	};
}

void testRigidPhysicsTickRateIndependence( const std::array<StepSchedule, kScheduleCount>& schedules ) {
	std::printf( "[Suite 2] Rigid Physics Exponential Damping, Fall/Rest & Impulse vs Force (3.0 s @ 30..240 Hz & VariableDt)...\n" );
	const float expectedLin = std::sqrt( 12.0f * 12.0f + 6.0f * 6.0f + 3.0f * 3.0f ) * std::exp( -1.2f * 3.0f );
	const float expectedAng = std::sqrt( 4.0f * 4.0f + 3.0f * 3.0f + 2.5f * 2.5f ) * std::exp( -1.8f * 3.0f );

	float maxLinErr = 0.0f;
	float maxAngErr = 0.0f;
	float maxRestErrCm = 0.0f;
	float maxImpForceDiff = 0.0f;

	for ( size_t i = 0u; i < kScheduleCount; ++i ) {
		const RigidDampingRun d = runRigidDamping( schedules[i] );
		const RigidDampingRun dRep = runRigidDamping( schedules[i] );
		require( d.digest == dRep.digest,
				 std::string( "Rigid damping non-deterministic on " ) + schedules[i].name );
		require( d.steadyAllocs == 0ull,
				 std::string( "Rigid damping steady-state allocs != 0 on " ) + schedules[i].name +
					 ": " + std::to_string( d.steadyAllocs ) );

		const float pwLinRelErr = std::fabs( d.parallelSpeedMps - expectedLin ) / expectedLin;
		const float pwAngRelErr = std::fabs( d.parallelAngSpeedRadS - expectedAng ) / expectedAng;
		const float tgsLinRelErr = std::fabs( d.tgsSpeedMps - expectedLin ) / expectedLin;
		const float tgsAngRelErr = std::fabs( d.tgsAngSpeedRadS - expectedAng ) / expectedAng;
		maxLinErr = std::max( { maxLinErr, pwLinRelErr, tgsLinRelErr } );
		maxAngErr = std::max( { maxAngErr, pwAngRelErr, tgsAngRelErr } );
		require( pwLinRelErr < 1e-4f && tgsLinRelErr < 1e-4f,
				 std::string( "Linear exponential damping diverged on " ) + schedules[i].name );
		require( pwAngRelErr < 1e-4f && tgsAngRelErr < 1e-4f,
				 std::string( "Angular exponential damping diverged on " ) + schedules[i].name );

		const RigidFallRestRun r = runRigidFallAndRest( schedules[i] );
		const RigidFallRestRun rRep = runRigidFallAndRest( schedules[i] );
		require( r.digest == rRep.digest,
				 std::string( "Rigid fall/rest non-deterministic on " ) + schedules[i].name );
		require( r.steadyAllocs == 0ull,
				 std::string( "Rigid fall/rest steady-state allocs != 0 on " ) + schedules[i].name +
					 ": " + std::to_string( r.steadyAllocs ) );
		const float pwRestErr = std::fabs( r.parallelZCm - 50.0f );
		const float tgsRestErr = std::fabs( r.tgsZCm - 50.0f );
		maxRestErrCm = std::max( { maxRestErrCm, pwRestErr, tgsRestErr } );
		require( pwRestErr < 1.5f && tgsRestErr < 1.5f && std::fabs( r.parallelVzMps ) < 0.05f &&
					 std::fabs( r.tgsVzMps ) < 0.05f,
				 std::string( "Rigid box failed to rest cleanly on floor on " ) + schedules[i].name +
					 " (pwZ=" + std::to_string( r.parallelZCm ) + ", tgsZ=" + std::to_string( r.tgsZCm ) + ")" );

		const RigidImpulseVsForceRun imp = runRigidImpulseVsContinuousForce( schedules[i] );
		require( imp.steadyAllocs == 0ull,
				 std::string( "Impulse vs Force steady-state allocs != 0 on " ) + schedules[i].name );
		const float impDiff = std::fabs( imp.impulseVelXMps - imp.forceVelXMps );
		maxImpForceDiff = std::max( maxImpForceDiff, impDiff );
		require( std::fabs( imp.impulseVelXMps - 9.0f ) < 1e-4f && std::fabs( imp.forceVelXMps - 9.0f ) < 1e-4f &&
					 impDiff < 1e-4f,
				 std::string( "Impulse vs continuous force diverged on " ) + schedules[i].name +
					 " (imp=" + std::to_string( imp.impulseVelXMps ) + ", frc=" + std::to_string( imp.forceVelXMps ) +
					 ")" );
	}
	std::printf( "  PASS: Max damping relErr (lin=%.2e, ang=%.2e < 1e-4), max floor-rest err=%.3f cm, impulse-vs-force diff=%.2e m/s, 0 allocs!\n",
				 maxLinErr, maxAngErr, maxRestErrCm, maxImpForceDiff );
}

// ============================================================================
// Suite 3: Character Movement, Kinetic Load-Balance & Physiological Exertion
// ============================================================================

struct CharacterBioRun {
	float travelXCm = 0.0f;
	float finalVelXCmS = 0.0f;
	float tiltRad = 0.0f;
	float pitchLeanRad = 0.0f;
	float heartRateBpm = 0.0f;
	float oxygenDebtL = 0.0f;
	float atpPcr01 = 0.0f;
	float lactateMmolL = 0.0f;
	uint64_t digest = 0ull;
	uint64_t steadyAllocs = 0ull;
};

CharacterBioRun runCharacterAndExertion( const StepSchedule& sched ) {
	using namespace engine::character;
	using namespace engine::biomechanics;
	using namespace engine::physics::collision::frontier;

	// Flat floor scene for CharacterMovementController
	SceneQueryWorld world{};
	(void)world.addBox( 1u, V3{ 0.f, 0.f, -100.f }, engine::physics::rigid::identity,
						V3{ 10000.f, 10000.f, 100.f } );
	world.rebuildSpatialIndex();

	CharacterMovementControllerConfig moveCfg{};
	CharacterBodySpec body{};
	body.bodyMassKg = 62.0f;
	body.carriedMassKg = 18.0f;
	CharacterMovementController mover( moveCfg, body );
	mover.reserveWorkspace( ScrewCcdAndSceneQueriesConfig{} );
	mover.reset( V3{ 0.f, 0.f, 0.f }, 0.0f, true );

	KineticParkourAndFlowConfig parkourCfg{};
	LoadBalanceAndFootingSolver balance( parkourCfg );
	balance.reset();
	TerrainSurfaceState terrain{};
	terrain.frictionCoeff = 0.85f;
	terrain.wetness01 = 0.15f;

	PhysiologyExertionConfig physCfg{};
	PhysiologyExertionSystem exertion{};
	exertion.initialize( physCfg, 62.0f, 8u, 0.45f );

	CharacterMoveStepInput moveIn{};
	moveIn.intent.moveWorldXY = V2{ 1.0f, 0.0f };
	moveIn.intent.moveMagnitude01 = 0.72f; // Steady jog target
	moveIn.exertionCapacity01 = 1.0f;

	PhysiologyStepInput workIn{};
	workIn.globalExternalPowerW = 420.0f; // 0.0..1.5 s intense effort
	PhysiologyStepInput restIn{};
	restIn.globalExternalPowerW = 40.0f; // 1.5..3.0 s aerobic recovery

	uint64_t allocs = 0ull;
	{
		ScopedAllocCounter probe( allocs );
		for ( size_t i = 0u; i < sched.stepSec.size(); ++i ) {
			const float dt = sched.stepSec[i];
			const bool firstHalf = ( sched.cumNs[i] <= 1'500'000'000ull );

			(void)mover.step( world, moveIn, dt );

			// Constant lateral + forward acceleration pulse for first 1.5 s, zero for recovery 1.5 s
			const V3 accelCmS2 = firstHalf ? V3{ 80.0f, 140.0f, 0.0f } : V3{ 0.0f, 0.0f, 0.0f };
			(void)balance.step( body, terrain, V3{ 240.0f, 0.0f, 0.0f }, accelCmS2, 0.0f,
								V3{ 0.0f, 0.0f, 1.0f }, 0.4f, 0.4f, dt );

			exertion.step( firstHalf ? workIn : restIn, dt );
		}
	}

	const auto& ms = mover.state();
	const auto& bs = balance.state();
	const auto& es = exertion.state();
	const auto& c0 = exertion.compartments()[0];

	uint64_t h = 14695981039346656037ull;
	hashFloat( h, ms.feetPositionCm.x );
	hashFloat( h, ms.velocityCmS.x );
	hashFloat( h, bs.lateralTiltRad );
	hashFloat( h, bs.pitchLeanRad );
	hashFloat( h, es.heartRateBpm );
	hashFloat( h, es.oxygenDebtLiters );
	hashFloat( h, c0.atpPcr01 );
	hashFloat( h, c0.glycolyticLactateMmolL );

	return CharacterBioRun{
		ms.feetPositionCm.x,
		ms.velocityCmS.x,
		bs.lateralTiltRad,
		bs.pitchLeanRad,
		es.heartRateBpm,
		es.oxygenDebtLiters,
		c0.atpPcr01,
		c0.glycolyticLactateMmolL,
		h,
		allocs,
	};
}

struct JumpWindowsRun {
	float jumpApexZCm = 0.0f;
	float jumpLandZCm = 0.0f;
	bool coyoteLaunched = false;
	float coyoteApexZCm = 0.0f;
	bool bufferedLaunched = false;
	float bufferedApexZCm = 0.0f;
	uint64_t steadyAllocs = 0ull;
};

JumpWindowsRun runCharacterJumpAndWindows( const StepSchedule& sched ) {
	using namespace engine::character;
	using namespace engine::physics::collision::frontier;

	SceneQueryWorld flatWorld{};
	(void)flatWorld.addBox( 1u, V3{ 0.f, 0.f, -100.f }, engine::physics::rigid::identity,
							V3{ 10000.f, 10000.f, 100.f } );
	flatWorld.rebuildSpatialIndex();

	SceneQueryWorld ledgeWorld{};
	(void)ledgeWorld.addBox( 1u, V3{ 0.f, 0.f, -100.f }, engine::physics::rigid::identity,
							 V3{ 10000.f, 10000.f, 100.f } );
	(void)ledgeWorld.addBox( 2u, V3{ 0.f, 0.f, 100.f }, engine::physics::rigid::identity,
							 V3{ 200.f, 200.f, 100.f } ); // Top at z = 200 cm, right edge at x = +200 cm
	ledgeWorld.rebuildSpatialIndex();

	CharacterMovementControllerConfig moveCfg{};
	CharacterBodySpec body{};
	body.bodyMassKg = 62.0f;
	body.carriedMassKg = 10.0f;

	CharacterMovementController jumpMover( moveCfg, body );
	jumpMover.reserveWorkspace( ScrewCcdAndSceneQueriesConfig{} );
	jumpMover.reset( V3{ 0.f, 0.f, 0.f }, 0.0f, true );

	CharacterMovementController coyoteMover( moveCfg, body );
	coyoteMover.reserveWorkspace( ScrewCcdAndSceneQueriesConfig{} );
	coyoteMover.reset( V3{ 185.f, 0.f, 200.f }, 0.0f, true );

	CharacterMovementController bufMover( moveCfg, body );
	bufMover.reserveWorkspace( ScrewCcdAndSceneQueriesConfig{} );
	bufMover.reset( V3{ 0.f, 0.f, 45.f }, 0.0f, false );

	JumpWindowsRun out{};
	uint64_t allocs = 0ull;
	uint64_t offGroundAtNs = 0ull;
	bool leftLedge = false;
	bool coyotePressedSent = false;
	bool bufPressedSent = false;

	{
		ScopedAllocCounter probe( allocs );
		for ( size_t i = 0u; i < sched.stepSec.size(); ++i ) {
			const float dt = sched.stepSec[i];

			// 3A. Grounded jump arc
			CharacterMoveStepInput jIn{};
			jIn.exertionCapacity01 = 1.0f;
			jIn.intent.jumpPressed = ( i == 0u );
			jIn.intent.jumpHeld = true;
			(void)jumpMover.step( flatWorld, jIn, dt );
			out.jumpApexZCm = std::max( out.jumpApexZCm, jumpMover.state().feetPositionCm.z );

			// 3B. Coyote-time jump after stepping off ledge
			CharacterMoveStepInput cIn{};
			cIn.exertionCapacity01 = 1.0f;
			cIn.intent.moveWorldXY = V2{ 1.0f, 0.0f };
			cIn.intent.moveMagnitude01 = 1.0f;
			if ( leftLedge && !coyotePressedSent && ( sched.cumNs[i] - offGroundAtNs ) >= 40'000'000ull ) {
				cIn.intent.jumpPressed = true;
				coyotePressedSent = true;
			}
			cIn.intent.jumpHeld = coyotePressedSent;
			(void)coyoteMover.step( ledgeWorld, cIn, dt );
			if ( !leftLedge && !coyoteMover.state().grounded ) {
				leftLedge = true;
				offGroundAtNs = sched.cumNs[i];
			}
			if ( coyoteMover.state().jumpLaunchedThisTick ) {
				out.coyoteLaunched = true;
			}
			out.coyoteApexZCm = std::max( out.coyoteApexZCm, coyoteMover.state().feetPositionCm.z );

			// 3C. Jump-buffer window triggered ~63 ms before touchdown from z = 45 cm
			CharacterMoveStepInput bIn{};
			bIn.exertionCapacity01 = 1.0f;
			if ( !bufPressedSent && sched.cumNs[i] >= 240'000'000ull ) {
				bIn.intent.jumpPressed = true;
				bufPressedSent = true;
			}
			bIn.intent.jumpHeld = bufPressedSent;
			(void)bufMover.step( flatWorld, bIn, dt );
			if ( bufMover.state().jumpLaunchedThisTick ) {
				out.bufferedLaunched = true;
			}
			if ( out.bufferedLaunched ) {
				out.bufferedApexZCm = std::max( out.bufferedApexZCm, bufMover.state().feetPositionCm.z );
			}
		}
	}

	out.jumpLandZCm = jumpMover.state().feetPositionCm.z;
	out.steadyAllocs = allocs;
	return out;
}

void testCharacterKineticAndExertion( const std::array<StepSchedule, kScheduleCount>& schedules ) {
	std::printf( "[Suite 3] Character Movement, Jump/Coyote/Buffer, Kinetic Load-Balance & Exertion (3.0 s @ 30..240 Hz & VariableDt)...\n" );
	std::array<CharacterBioRun, kScheduleCount> runs{};
	std::array<JumpWindowsRun, kScheduleCount> jumps{};
	for ( size_t i = 0u; i < kScheduleCount; ++i ) {
		runs[i] = runCharacterAndExertion( schedules[i] );
		const CharacterBioRun rep = runCharacterAndExertion( schedules[i] );
		require( runs[i].digest == rep.digest,
				 std::string( "Character/Exertion non-deterministic on " ) + schedules[i].name );
		require( runs[i].steadyAllocs == 0ull,
				 std::string( "Character/Exertion steady-state allocs != 0 on " ) + schedules[i].name +
					 ": " + std::to_string( runs[i].steadyAllocs ) );
		jumps[i] = runCharacterJumpAndWindows( schedules[i] );
		require( jumps[i].steadyAllocs == 0ull,
				 std::string( "Character Jump/Coyote/Buffer steady-state allocs != 0 on " ) + schedules[i].name );
	}

	const auto& ref = runs[4]; // 240 Hz fine reference
	const auto& jumpRef = jumps[4];
	float maxTravelDiffCm = 0.0f;
	float maxJumpApexDiffCm = 0.0f;
	float maxTiltDiff = 0.0f;
	float maxPitchDiff = 0.0f;
	float maxHrDiff = 0.0f;
	float maxEpocRelDiff = 0.0f;
	float maxPcrDiff = 0.0f;

	for ( size_t i = 0u; i < kScheduleCount; ++i ) {
		maxTravelDiffCm = std::max( maxTravelDiffCm, std::fabs( runs[i].travelXCm - ref.travelXCm ) );
		maxJumpApexDiffCm = std::max( maxJumpApexDiffCm, std::fabs( jumps[i].jumpApexZCm - jumpRef.jumpApexZCm ) );
		maxTiltDiff = std::max( maxTiltDiff, std::fabs( runs[i].tiltRad - ref.tiltRad ) );
		maxPitchDiff = std::max( maxPitchDiff, std::fabs( runs[i].pitchLeanRad - ref.pitchLeanRad ) );
		maxHrDiff = std::max( maxHrDiff, std::fabs( runs[i].heartRateBpm - ref.heartRateBpm ) );
		maxEpocRelDiff = std::max(
			maxEpocRelDiff,
			std::fabs( runs[i].oxygenDebtL - ref.oxygenDebtL ) / std::max( 1e-4f, ref.oxygenDebtL ) );
		maxPcrDiff = std::max( maxPcrDiff, std::fabs( runs[i].atpPcr01 - ref.atpPcr01 ) );

		require( std::fabs( runs[i].travelXCm - ref.travelXCm ) < 1.5f,
				 std::string( "Character displacement diverged on " ) + schedules[i].name + ": " +
					 std::to_string( runs[i].travelXCm ) + " vs " + std::to_string( ref.travelXCm ) );
		require( std::fabs( runs[i].finalVelXCmS - ref.finalVelXCmS ) < 0.5f,
				 std::string( "Character final velocity diverged on " ) + schedules[i].name );
		require( jumps[i].jumpApexZCm > 95.0f && std::fabs( jumps[i].jumpApexZCm - jumpRef.jumpApexZCm ) < 1.5f &&
					 std::fabs( jumps[i].jumpLandZCm ) < 0.5f,
				 std::string( "Character jump arc diverged on " ) + schedules[i].name + ": apex=" +
					 std::to_string( jumps[i].jumpApexZCm ) + " vs " + std::to_string( jumpRef.jumpApexZCm ) );
		require( jumps[i].coyoteLaunched && jumps[i].coyoteApexZCm > 260.0f,
				 std::string( "Character coyote-time jump failed on " ) + schedules[i].name + ": apex=" +
					 std::to_string( jumps[i].coyoteApexZCm ) );
		require( jumps[i].bufferedLaunched && jumps[i].bufferedApexZCm > 95.0f,
				 std::string( "Character jump-buffer window failed on " ) + schedules[i].name + ": apex=" +
					 std::to_string( jumps[i].bufferedApexZCm ) );
		require( std::fabs( runs[i].tiltRad - ref.tiltRad ) < 2e-3f,
				 std::string( "Kinetic lateralTiltRad diverged on " ) + schedules[i].name );
		require( std::fabs( runs[i].pitchLeanRad - ref.pitchLeanRad ) < 1e-4f,
				 std::string( "Kinetic pitchLeanRad diverged on " ) + schedules[i].name );
		require( std::fabs( runs[i].heartRateBpm - ref.heartRateBpm ) < 0.25f,
				 std::string( "Physiology heartRateBpm diverged on " ) + schedules[i].name );
		require( std::fabs( runs[i].oxygenDebtL - ref.oxygenDebtL ) / std::max( 1e-4f, ref.oxygenDebtL ) < 0.015f,
				 std::string( "Physiology oxygenDebtL diverged on " ) + schedules[i].name );
		require( std::fabs( runs[i].atpPcr01 - ref.atpPcr01 ) < 0.01f,
				 std::string( "Physiology atpPcr01 diverged on " ) + schedules[i].name );
	}
	std::printf( "  PASS: Max spreads vs 240Hz: travel=%.4f cm (of %.1f cm), jumpApex=%.3f cm (of %.1f cm), "
				 "coyote+buffer=PASS, tilt=%.2e rad, pitch=%.2e rad, HR=%.4f bpm, EPOC=%.3f%%, PCr=%.2e, 0 allocs!\n",
				 maxTravelDiffCm, ref.travelXCm, maxJumpApexDiffCm, jumpRef.jumpApexZCm, maxTiltDiff, maxPitchDiff,
				 maxHrDiff, maxEpocRelDiff * 100.0f, maxPcrDiff );
}

// ============================================================================
// Suite 4: Weather Synoptic Relaxation, Snow/Glaze Accumulation & Refreeze Decay
// ============================================================================

struct WeatherRun {
	float rainRateMmHr = 0.0f;
	float windSpeedMps = 0.0f;
	float cloudCov01 = 0.0f;
	float snowDepthM = 0.0f;
	float glazeIceMm = 0.0f;
	float meltwaterFrac01 = 0.0f;
	uint64_t digest = 0ull;
	uint64_t steadyAllocs = 0ull;
};

WeatherRun runWeatherSystems( const StepSchedule& sched ) {
	using namespace engine::world::weather;

	AtmosphericWeatherCoreConfig wCfg{};
	wCfg.enabled = true;
	wCfg.shelterDimX = 16u;
	wCfg.shelterDimY = 16u;
	wCfg.grid3dDimX = 8u;
	wCfg.grid3dDimY = 8u;
	wCfg.grid3dDimZ = 4u;
	wCfg.enableGustTurbulence = false;
	wCfg.baroclinicTransitionTauSec = 2.0f;

	AtmosphericWeatherDirector dir{};
	dir.initialize( wCfg );
	AutomationWeatherOverride ov{};
	ov.blendWeight01 = 1.0f;
	ov.overrideState = true;
	ov.targetState = kWeatherStateDownpour;
	ov.rainRateOverrideMmHr = 24.0f;
	ov.windSpeedOverrideMps = 14.0f;
	ov.cloudCoverageOverride01 = 0.92f;
	dir.setAutomationOverride( ov );

	PrecipitationSnowAndLensConfig pCfg{};
	pCfg.enabled = true;
	pCfg.maxPrecipParticles = 64u;
	pCfg.snowGridDimX = 8u;
	pCfg.snowGridDimY = 8u;
	pCfg.maxDeformStamps = 8u;
	pCfg.maxLensDroplets = 16u;
	pCfg.maxOpticsQueries = 16u;

	PrecipitationSnowAndLensEngine precip( pCfg );
	precip.fillSnowShelter( 1.0f );
	precip.fillSnowTerrainHeight( 0.0f );
	precip.fillSnowDepth( 0.12f, 160.0f, 0.25f );
	// Seed uniform meltwater fraction 0.80 so sub-zero refreeze exponential decay is exercised cleanly!
	for ( SnowSurfaceCellGpu& c : precip.mutableSnowCells() ) {
		c.meltwaterFrac01 = 0.80f;
	}
	for ( float& r : precip.mutableSnowRunoffLitersPerM2() ) {
		r = 2.5f;
	}

	PrecipStepUniforms stepU = makeDefaultStepUniforms( pCfg );
	stepU.flags = kPrecipStepFlagDeformableSnow | kPrecipStepFlagGlazeIce;
	stepU.temperatureK = 263.15f; // -10 C -> active snowfall + glaze + exponential meltwater refreeze
	stepU.rainRateMmHr = 0.0f;
	stepU.snowRateMmHr = 12.0f;
	stepU.freezingRainRateMmHr = 4.0f;
	stepU.windX = 0.0f; // Pure accumulation + refreeze (isolate vertical rate invariance cleanly)
	stepU.windY = 0.0f;

	uint64_t allocs = 0ull;
	double simT = 0.0;
	{
		ScopedAllocCounter probe( allocs );
		for ( size_t i = 0u; i < sched.stepSec.size(); ++i ) {
			const float dt = sched.stepSec[i];
			dir.stepFixed( dt );
			stepU.dtS = dt;
			stepU.simTimeSec = static_cast<float>( simT );
			precip.stepSnowAccumulateDriftMeltCpu( stepU );
			simT += static_cast<double>( dt );
		}
	}

	const WeatherAtmosphereCouplingPacket pkt = dir.buildCouplingPacket();
	const SnowSurfaceCellGpu& cell = precip.snowCell( 4u, 4u );

	uint64_t h = 14695981039346656037ull;
	hashFloat( h, pkt.rainRateMmHr );
	hashFloat( h, pkt.windSpeedMps );
	hashFloat( h, pkt.cloudCoverage01 );
	hashFloat( h, cell.snowDepthM );
	hashFloat( h, cell.glazeIceMm );
	hashFloat( h, cell.meltwaterFrac01 );

	return WeatherRun{
		pkt.rainRateMmHr,
		pkt.windSpeedMps,
		pkt.cloudCoverage01,
		cell.snowDepthM,
		cell.glazeIceMm,
		cell.meltwaterFrac01,
		h,
		allocs,
	};
}

void testWeatherAccumulationAndDecay( const std::array<StepSchedule, kScheduleCount>& schedules ) {
	std::printf( "[Suite 4] Weather Synoptic Relaxation, Snow/Glaze & Meltwater Refreeze (3.0 s @ 30..240 Hz & VariableDt)...\n" );
	std::array<WeatherRun, kScheduleCount> runs{};
	for ( size_t i = 0u; i < kScheduleCount; ++i ) {
		runs[i] = runWeatherSystems( schedules[i] );
		const WeatherRun rep = runWeatherSystems( schedules[i] );
		require( runs[i].digest == rep.digest,
				 std::string( "Weather simulation non-deterministic on " ) + schedules[i].name );
		require( runs[i].steadyAllocs == 0ull,
				 std::string( "Weather steady-state allocs != 0 on " ) + schedules[i].name +
					 ": " + std::to_string( runs[i].steadyAllocs ) );
	}

	// Exact analytical meltwater remaining after 3.0 s at -10 C (k = 10 * 0.05 = 0.5 / s): 0.80 * exp(-1.5)
	const float expectedMeltwater = 0.80f * std::exp( -0.5f * 3.0f );
	const auto& ref = runs[4];
	float maxRainDiff = 0.0f;
	float maxSnowDiff = 0.0f;
	float maxMeltErr = 0.0f;

	for ( size_t i = 0u; i < kScheduleCount; ++i ) {
		maxRainDiff = std::max( maxRainDiff, std::fabs( runs[i].rainRateMmHr - ref.rainRateMmHr ) );
		maxSnowDiff = std::max( maxSnowDiff, std::fabs( runs[i].snowDepthM - ref.snowDepthM ) );
		maxMeltErr = std::max( maxMeltErr, std::fabs( runs[i].meltwaterFrac01 - expectedMeltwater ) );

		require( std::fabs( runs[i].rainRateMmHr - ref.rainRateMmHr ) < 1e-3f,
				 std::string( "Weather rainRateMmHr diverged on " ) + schedules[i].name );
		require( std::fabs( runs[i].windSpeedMps - ref.windSpeedMps ) < 1e-3f,
				 std::string( "Weather windSpeedMps diverged on " ) + schedules[i].name );
		require( std::fabs( runs[i].cloudCov01 - ref.cloudCov01 ) < 1e-4f,
				 std::string( "Weather cloudCoverage01 diverged on " ) + schedules[i].name );
		require( std::fabs( runs[i].snowDepthM - ref.snowDepthM ) < 1e-5f,
				 std::string( "Snow accumulation diverged on " ) + schedules[i].name );
		require( std::fabs( runs[i].glazeIceMm - ref.glazeIceMm ) < 1e-4f,
				 std::string( "Glaze ice accumulation diverged on " ) + schedules[i].name );
		require( std::fabs( runs[i].meltwaterFrac01 - expectedMeltwater ) < 1e-4f,
				 std::string( "Meltwater exponential refreeze diverged on " ) + schedules[i].name + ": " +
					 std::to_string( runs[i].meltwaterFrac01 ) + " vs " + std::to_string( expectedMeltwater ) );
	}
	std::printf( "  PASS: Max spreads: rain=%.2e mm/h, snow=%.2e m, meltwaterErr=%.2e (exact=%.5f), 0 allocs!\n",
				 maxRainDiff, maxSnowDiff, maxMeltErr, expectedMeltwater );
}

// ============================================================================
// Suite 5: Camera Spring-Arm, Trauma Shake & Lock-On Framing Damping
// ============================================================================

struct CameraRun {
	float springPivotXAtHalfSec = 0.0f;
	float springPivotXAtEnd = 0.0f;
	float traumaAtHalfSec = 0.0f;
	float traumaAtEnd = 0.0f;
	float lockYawAtHalfSec = 0.0f;
	float lockPitchAtHalfSec = 0.0f;
	float lockArmAtHalfSec = 0.0f;
	uint64_t digest = 0ull;
	uint64_t steadyAllocs = 0ull;
};

CameraRun runCameraSystems( const StepSchedule& sched ) {
	using namespace engine::camera;
	using namespace engine::camera::tracks;

	FollowSpringArmRig arm{};
	arm.followOmega = 6.0f;
	arm.armRecoverOmega = 5.0f;
	arm.reset( simd_float3{ 0.0f, 0.0f, 0.0f } );
	arm.currentArmLengthCm = 140.0f; // Force spring recovery toward desiredArmLengthCm = 320 cm
	const CameraCollisionQuery noCollision{};

	TraumaShake shake{};
	shake.expDecayRate = 2.4f;
	shake.linearDecayRate = 0.35f;
	shake.recoilOmega = 16.0f;
	shake.reset();
	shake.addTrauma( 0.95f );
	shake.addRecoilImpulse( simd_float3{ 0.18f, -0.09f, 0.06f } );

	SmartFollowAndFramingConfig followCfg{};
	PrecisionBossLockOnRig bossRig( followCfg );
	bossRig.reset( simd_float3{ 0.0f, 0.0f, 0.0f }, simd_float3{ 400.0f, 0.0f, 0.0f } );

	const std::array<FramingTarget, 1> shiftedTargets = { {
		FramingTarget{ simd_float3{ 300.0f, 260.0f, 80.0f }, 320.0f, 80.0f, 1.0f },
	} };
	BossLockOnInputs bossIn{};
	bossIn.playerPosCm = simd_float3{ 0.0f, 0.0f, 0.0f };
	bossIn.playerVelCmPerSec = simd_float3{ 0.0f, 0.0f, 0.0f };
	bossIn.targets = shiftedTargets;

	CameraRun out{};
	uint64_t allocs = 0ull;
	{
		ScopedAllocCounter probe( allocs );
		for ( size_t i = 0u; i < sched.stepSec.size(); ++i ) {
			const float dt = sched.stepSec[i];
			(void)arm.evaluate( simd_float3{ 300.0f, 120.0f, 40.0f }, dt, noCollision );
			shake.step( dt );
			const BossLockOnResult lockRes = bossRig.update( bossIn, dt );

			if ( sched.cumNs[i] == kHalfSecondNs ) {
				out.springPivotXAtHalfSec = arm.smoothedPivotCm.x;
				out.traumaAtHalfSec = shake.trauma();
				out.lockYawAtHalfSec = lockRes.activeYawRad;
				out.lockPitchAtHalfSec = lockRes.activePitchRad;
				out.lockArmAtHalfSec = lockRes.activeArmLengthCm;
			}
		}
	}

	out.springPivotXAtEnd = arm.smoothedPivotCm.x;
	out.traumaAtEnd = shake.trauma();
	out.steadyAllocs = allocs;

	uint64_t h = 14695981039346656037ull;
	hashFloat( h, out.springPivotXAtHalfSec );
	hashFloat( h, out.springPivotXAtEnd );
	hashFloat( h, out.traumaAtHalfSec );
	hashFloat( h, out.traumaAtEnd );
	hashFloat( h, out.lockYawAtHalfSec );
	hashFloat( h, out.lockPitchAtHalfSec );
	hashFloat( h, out.lockArmAtHalfSec );
	out.digest = h;
	return out;
}

void testCameraSpringAndDamping( const std::array<StepSchedule, kScheduleCount>& schedules ) {
	std::printf( "[Suite 5] Camera Spring-Arm, Trauma Shake & Lock-On Framing (3.0 s @ 30..240 Hz & VariableDt)...\n" );
	std::array<CameraRun, kScheduleCount> runs{};
	for ( size_t i = 0u; i < kScheduleCount; ++i ) {
		runs[i] = runCameraSystems( schedules[i] );
		const CameraRun rep = runCameraSystems( schedules[i] );
		require( runs[i].digest == rep.digest,
				 std::string( "Camera simulation non-deterministic on " ) + schedules[i].name );
		require( runs[i].steadyAllocs == 0ull,
				 std::string( "Camera steady-state allocs != 0 on " ) + schedules[i].name +
					 ": " + std::to_string( runs[i].steadyAllocs ) );
	}

	// Exact analytical trauma at t = 0.5 s for dT/dt = -2.4*T - 0.35, T(0) = 0.95:
	const float eHalf = std::exp( -2.4f * 0.5f );
	const float exactTraumaHalf = std::max( 0.0f, 0.95f * eHalf - ( 0.35f / 2.4f ) * ( 1.0f - eHalf ) );
	// Exact analytical critically-damped spring at t = 0.5 s: x(t) = target * (1 - (1 + w*t)*exp(-w*t))
	const float exactPivotXHalf = 300.0f * ( 1.0f - ( 1.0f + 6.0f * 0.5f ) * std::exp( -6.0f * 0.5f ) );

	const auto& ref = runs[4];
	float maxPivotErr = 0.0f;
	float maxTraumaErr = 0.0f;
	float maxYawSpread = 0.0f;
	float maxPitchSpread = 0.0f;
	float maxArmSpread = 0.0f;

	for ( size_t i = 0u; i < kScheduleCount; ++i ) {
		maxPivotErr = std::max( maxPivotErr, std::fabs( runs[i].springPivotXAtHalfSec - exactPivotXHalf ) );
		maxTraumaErr = std::max( maxTraumaErr, std::fabs( runs[i].traumaAtHalfSec - exactTraumaHalf ) );
		maxYawSpread = std::max( maxYawSpread, std::fabs( runs[i].lockYawAtHalfSec - ref.lockYawAtHalfSec ) );
		maxPitchSpread =
			std::max( maxPitchSpread, std::fabs( runs[i].lockPitchAtHalfSec - ref.lockPitchAtHalfSec ) );
		maxArmSpread = std::max( maxArmSpread, std::fabs( runs[i].lockArmAtHalfSec - ref.lockArmAtHalfSec ) );

		require( std::fabs( runs[i].springPivotXAtHalfSec - exactPivotXHalf ) < 1e-3f,
				 std::string( "Camera spring-arm diverged at 0.5 s on " ) + schedules[i].name );
		require( std::fabs( runs[i].springPivotXAtEnd - 300.0f ) < 1e-2f,
				 std::string( "Camera spring-arm failed to settle at 3.0 s on " ) + schedules[i].name );
		require( std::fabs( runs[i].traumaAtHalfSec - exactTraumaHalf ) < 1e-4f,
				 std::string( "Camera TraumaShake diverged from analytical ODE at 0.5 s on " ) +
					 schedules[i].name );
		require( runs[i].traumaAtEnd == 0.0f,
				 std::string( "Camera TraumaShake did not decay cleanly to 0 at 3.0 s on " ) + schedules[i].name );
		require( std::fabs( runs[i].lockYawAtHalfSec - ref.lockYawAtHalfSec ) < 5e-3f,
				 std::string( "BossLockOn yaw relaxation diverged on " ) + schedules[i].name );
		require( std::fabs( runs[i].lockPitchAtHalfSec - ref.lockPitchAtHalfSec ) < 5e-3f,
				 std::string( "BossLockOn pitch relaxation diverged on " ) + schedules[i].name );
		require( std::fabs( runs[i].lockArmAtHalfSec - ref.lockArmAtHalfSec ) < 0.2f,
				 std::string( "BossLockOn arm spring diverged on " ) + schedules[i].name );
	}
	std::printf( "  PASS: Max errs @ 0.5 s: spring=%.2e cm, trauma=%.2e (exact=%.5f), lockYaw=%.2e rad, "
				 "lockPitch=%.2e rad, lockArm=%.2e cm, 0 allocs!\n",
				 maxPivotErr, maxTraumaErr, exactTraumaHalf, maxYawSpread, maxPitchSpread, maxArmSpread );
}

} // namespace

int main() {
	const auto schedules = buildAllSchedules();
	std::printf( "=== OrraMetal Engine-Wide Tick-Rate Independence Proof Suite (3.0 s x 6 Schedules) ===\n" );
	testCoreRationalScheduler( schedules );
	testRigidPhysicsTickRateIndependence( schedules );
	testCharacterKineticAndExertion( schedules );
	testWeatherAccumulationAndDecay( schedules );
	testCameraSpringAndDamping( schedules );
	std::printf( "ALL 5 EngineTickRateIndependenceTest SUITES PASSED (30/60/120/144/240 Hz + VariableDt, 0 steady allocs, bit-exact determinism)!\n" );
	return 0;
}
