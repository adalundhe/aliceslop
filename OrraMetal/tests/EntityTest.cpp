#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Resources/Generated/Follow.hpp"
#include "Game/Graphs/Generated/EffortExpression.hpp"
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <new>
#include <random>
#include <stdexcept>
#include <thread>

namespace {
std::atomic<uint64_t> gAllocCalls{ 0 };
}

void* operator new( std::size_t size ) {
	gAllocCalls.fetch_add( 1, std::memory_order_relaxed );
	if ( void* p = std::malloc( size ? size : 1u ) )
		return p;
	throw std::bad_alloc();
}

void* operator new( std::size_t size, std::align_val_t al ) {
	gAllocCalls.fetch_add( 1, std::memory_order_relaxed );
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

namespace fx = engine::fx;
namespace jobs = engine::jobs;
using engine::core::Instance;
using engine::core::Uuid;
using namespace engine::ecs;
enum class Problem { Cold };
struct Climate {
	int heat;
};
struct Reading {
	const int x;
};
struct Screen;
struct Glass;
struct Sample {
	using Services = Climate;
	using Receivers = Components<Glass, Screen>;
	using Error = Problem;
	using Reply = Reading;
	int starting;
	Reply initial() const { return { starting }; }
};
using R = fx::Result<Reading, Problem>;
struct Screen {
	int factor;
	auto receive( const Sample&, const Reading& prior ) const {
		return fx::defer<Reading, Problem, Climate>( [prior, k = factor]( const Climate& c ) {
			if ( c.heat < 0 )
				return R::failure( Problem::Cold );
			return R::success( { prior.x * k } );
		} );
	}
};
struct Glass {
	int bias;
	auto receive( const Sample&, const Reading& prior ) const {
		return fx::defer<Reading, Problem, Climate>(
			[prior, k = bias]( const Climate& c ) { return R::success( { prior.x + k + c.heat } ); } );
	}
};
void forwarding() {
	Registry w;
	Entity a = w.create();
	const Climate climate{ 2 };
	auto m = a.send( Sample{ 3 } );
	const Context<Climate> env{ w, climate };
	assert( std::get<Delivery>( m.run( env ).error() ) == Delivery::Unhandled );
	assert( w.bind( 17, a ) );
	assert( w.attach( a, Screen{ 3 } ) );
	assert( w.attach( a, Glass{ 4 } ) );
	assert( m.run( env ).value().x == 27 );
	assert( std::get<Problem>( m.run( { w, Climate{ -1 } } ).error() ) == Problem::Cold );
	auto z = m.map( []( const Reading& r ) { return r.x; } ).zip( m );
	assert( z.run( env ).value().first == 27 );
	auto chained = m.flatMap( [a]( const Reading& r ) { return a.send( Sample{ r.x } ); } );
	assert( chained.run( env ).value().x == 99 );
	Registry copy = w;
	assert( w.destroy( a ) );
	auto b = w.create();
	assert( b != a && b.index == a.index && !w.alive( a ) && !w.resolve( 17 ) );
	assert( std::get<Delivery>( m.run( env ).error() ) == Delivery::Stale );
	assert( m.run( { copy, climate } ).value().x == 27 );
	assert( !w.remove<Glass>( a ) && !w.get<Glass>( b ) );
	std::array<int, 1024> results{};
	assert( jobs::parallelFor( results.size(), 32,
							   [&]( size_t i ) { results[i] = m.run( { copy, climate } ).value().x; } ) );
	for ( int i : results )
		assert( i == 27 );
}
namespace {

void reserveTest() {
	// An empty recording clone must carry the same preallocation as a
	// populated one. Publishing the first resident should never resize it.
	struct Pose {
		uint32_t marker;
	};
	constexpr size_t limit = 257;
	Registry source;
	source.reserve( limit );
	source.reserve<Pose>( limit );
	Registry w = source;
	assert( w.capacity() >= limit && w.capacity<Pose>() >= limit );
	std::array<Entity, limit> handles{};
	std::array<uint32_t, limit> keys{};
	std::mt19937 rng( 7342 );
	for ( unsigned round = 0; round < 48; ++round ) {
		if ( round % 3 == 0 )
			w = Registry( w );
		assert( w.capacity() >= limit && w.capacity<Pose>() >= limit );
		for ( unsigned i = 0; i < limit; i++ ) {
			if ( handles[i] )
				continue;
			handles[i] = w.create();
			keys[i] = i == 0 ? UINT32_MAX : ( 1u + ( i << 16 ) + round );
			assert( w.bind( keys[i], handles[i] ) );
			assert( w.attach( handles[i], Pose{ i } ) );
		}
		for ( unsigned i = 0; i < limit; i++ ) {
			assert( w.resolve( keys[i] ) == handles[i] );
			assert( w.get<Pose>( handles[i] )->marker == i );
			assert( !w.bind( keys[( i + 1 ) % limit], handles[i] ) );
		}
		for ( unsigned i = 0; i < limit; i++ ) {
			if ( ( rng() & 3u ) != 0 && round != 47 )
				continue;
			assert( w.destroy( handles[i] ) && !w.resolve( keys[i] ) );
			handles[i] = {};
		}
		assert( !w.resolve( 0 ) );
	}
	assert( !w.size() && !source.size() );
	// Rehash and repeatedly close long, wrapped probe chains.
	storage::Bindings index;
	for ( unsigned i = 1; i < 4096; ++i )
		assert( index.bind( i, { i, 1 } ) );
	for ( unsigned k = 0; k < 31; ++k ) {
		for ( unsigned i = k ? k : 31; i < 4096; i += 31 ) {
			assert( index.get( i ).index == i && index.erase( i ) && !index.get( i ) );
			assert( !index.erase( i ) );
		}
		for ( unsigned i = 1; i < 4096; ++i )
			assert( bool( index.get( i ) ) == bool( i % 31 > k ) );
	}
}

void storageTest() {
	using namespace orra::resources;
	using namespace orra::resources::Follow;
	std::ifstream input( "OrraMetal/Resources/Generated/Follow.orr", std::ios::binary );
	const std::vector<uint8_t> bytes{ std::istreambuf_iterator<char>( input ), {} };
	assert( valid( bytes, schema, all.size(), 28 + 16 ) );
	assert( !valid( bytes, schema, all.size() + 1, 28 + 16 ) );
	assert( !valid( bytes, Uuid{}, all.size(), 28 + 16 ) );
	for ( size_t i = 0; i < bytes.size(); ++i ) {
		auto broken = bytes;
		broken[i] ^= 1;
		assert( !valid( broken, schema, all.size(), 28 + 16 ) );
		assert( !valid( std::span( bytes ).first( i ), schema, all.size(), 28 + 16 ) );
	}
	Reader block( std::span<const uint8_t>( bytes ).subspan( header, 44 ) );
	auto uuid = block.uuid();
	assert( uuid == Dancer.uuid && find( uuid ) == &Dancer && !find( {} ) );
	const auto& v = Dancer.data;
	assert( block.scalar() == v.ascent && block.scalar() == v.responsePerSecond && block.scalar() == v.stopCm );
	for ( int i = 0; i < 3; ++i )
		assert( block.scalar() == v.eyeOffsetCm[i] );
	assert( block.scalar() == v.sampleSeconds && block.done() );
	struct Level {
		float z;
	};
	using View = Instance<Data, Level>;
	View a( &Dancer, { 35 } ), b( &Dancer, { 70 } );
	assert( a.base == b.base );
	static_assert( !std::is_assignable_v<decltype( ( a.base->data.ascent ) ), float> );
	a.state.z += 22;
	assert( b.state.z == 70 );
	Registry w;
	w.reserve( 1000 );
	w.reserve<View>( 1000 );
	auto p = w.create(), q = w.create();
	assert( w.attach( p, a ) && w.attach( q, b ) && !w.attach( p, b ) );
	auto snapshot = w;
	assert( w.replace( p, b ) && w.get<View>( p )->state.z == 70 );
	assert( snapshot.get<View>( p )->state.z == 57 && snapshot.get<View>( p )->base == &Dancer );
	assert( w.remove<View>( p ) && !w.get<View>( p ) && w.get<View>( q )->state.z == 70 );
	assert( !w.bind( 0, q ) && w.bind( 30, p ) && !w.bind( 30, q ) && !w.bind( 31, p ) );
	assert( w.destroy( p ) && !w.destroy( p ) && !w.replace( p, b ) && !w.resolve( 30 ) );
	size_t count = 0;
	w.each<View>( [&]( Entity e, const View& ) {
		assert( e == q );
		++count;
	} );
	assert( count == 1 );
	auto moved = std::move( w );
	assert( moved.alive( q ) && !w.alive( q ) && moved.size() == 1 && w.size() == 0 );
	assert( w.create() );
}

void effects() {
	using R = fx::Result<int, Problem>;
	int visits = 0;
	auto plus = fx::defer<int, Problem, int>( [&]( const int& r ) {
		++visits;
		return R::success( r + 2 );
	} );
	auto fail = fx::defer<int, Problem, int>( []( const int& ) { return R::failure( Problem::Cold ); } );
	auto plan = fail.zip( plus );
	assert( visits == 0 && !plan.run( 5 ) && visits == 0 );
	auto restore = fail.recover( [plus]( Problem ) { return plus; } );
	assert( restore.run( 5 ).value() == 7 && visits == 1 );
	auto narrow = plus.provide<Climate>( []( const Climate& c ) { return c.heat; } );
	assert( narrow.run( { 5 } ).value() == 7 );
	assert( fail.mapError( []( Problem ) { return 9; } ).run( 5 ).error() == 9 );
	static_assert( !std::is_copy_assignable_v<decltype( plan )> );
}

void workers() {
	jobs::StopSource stop;
	std::array<int, 1031> slots{};
	assert( jobs::parallelFor( slots.size(), 17, [&]( size_t i ) {
		assert( jobs::parallelFor( 9, 2, [&]( size_t n ) { slots[i] += int( n ); } ) );
	} ) );
	for ( int x : slots )
		assert( x == 36 );
	stop.requestStop();
	assert( !jobs::parallelFor( 15, 2, []( size_t ) { assert( false ); }, stop.token() ) );
	assert( jobs::parallelFor( 0, 2, []( size_t ) { assert( false ); } ) );
	bool caught = false;
	try {
		jobs::parallelFor( 1024, 31, []( size_t i ) {
			if ( i == 32 )
				throw std::logic_error( "test" );
		} );
	} catch ( const std::logic_error& ) {
		caught = true;
	}
	assert( caught );
	Registry w;
	std::vector<Entity> v;
	std::vector<int> results;
	std::mt19937 rng( 721 );
	for ( int i = 0; i < 8192; ++i ) {
		auto e = w.create();
		v.push_back( e );
		assert( w.attach( e, Glass{ int( rng() % 100 ) } ) && w.attach( e, Screen{ 3 } ) );
		results.push_back( 0 );
	}
	for ( int pass : { 0, 1, 2, 3 } ) {
		const Climate climate{ 4 };
		const auto read = [&]( size_t i ) {
			auto x = v[i].send( Sample{ 19 } ).run( { w, climate } );
			assert( x );
			if ( pass == 0 )
				results[i] = x.value().x;
			assert( results[i] == x.value().x );
		};
		if ( !pass ) {
			for ( size_t i = 0; i < v.size(); ++i )
				read( i );
		} else
			assert( jobs::parallelFor( v.size(), pass * 37, read ) );
	}
	for ( size_t i = 0; i < v.size(); i += 2 )
		assert( w.destroy( v[i] ) );
	size_t total = 0;
	w.each<Glass>( [&]( Entity e, const Glass& g ) {
		assert( ( e.index & 1 ) && results[e.index] == 3 * ( 23 + g.bias ) );
		++total;
	} );
	assert( total == 4096 );
}
void blending() {
	using namespace orra::graph::EffortExpression;
	Inputs inputs{ .2f, .3f, .1f, .31f, .4f, .3f, .07f, .1f, .5f, .72f, .94f };
	State state;
	auto rest = evaluate( inputs, state );
	assert( rest.resolve == inputs.resolve && !state.moving() );
	assert( state.set( Event::resist, 1 ) );
	assert( state.advance( .02f ) );
	assert( state.set( Event::carry, 1 ) );
	assert( !state.set( Event::resist, 1 ) );
	assert( state.advance( .02f ) );
	Trace t{};
	const auto both = inspect( inputs, state, t );
	assert( t.reply > 0 && t.intent > 0 && both.resolve > rest.resolve );
	assert( evaluate( inputs, state ).seal == both.seal );
	assert( state.set( Event::resist, 0 ) );
	assert( evaluate( inputs, state ).seal == both.seal );
	assert( state.advance( .4f ) && !state.moving() );
	assert( state.set( Event::carry, 0 ) && state.advance( .3f ) );
	assert( !state.advance( 1000 ) && evaluate( inputs, state ).resolve == rest.resolve );
}
void require( bool ok, const char* msg ) {
	if ( !ok )
		throw std::logic_error( msg );
}

// ============================================================================
// Negative Control 1: Bug B3 (Stale Trait Bits on Registry::remove<T>)
//                     + Compact fx::Result & Flat fx::all Verification
// ============================================================================
struct TraitShared {};
struct TraitAlpha {};
struct TraitBeta {};
struct TraitSolo {};

struct CompSolo {
	using Traits = TraitsList<TraitSolo>;
	int v = 0;
};
struct CompA {
	using Traits = TraitsList<TraitShared, TraitAlpha>;
	int v = 0;
};
struct CompB {
	using Traits = TraitsList<TraitShared, TraitBeta>;
	int v = 0;
};
struct CompPlain {
	int v = 0;
};

void traitRemovalAndEffectsNegativeControl() {
	static_assert( std::is_trivially_copyable_v<fx::Result<float, int>> );
	static_assert( std::is_trivially_destructible_v<fx::Result<float, int>> );
	static_assert( sizeof( fx::Result<float, int> ) == 8 );
	static_assert( std::is_trivially_copyable_v<fx::Result<int, fx::Never>> );
	static_assert( sizeof( storage::Bitmask ) == 32 );
	static_assert( sizeof( jobs::JobHandle ) == sizeof( void* ) );

	// Move-only Result<std::unique_ptr<int>, int> support.
	auto moveRes = fx::Result<std::unique_ptr<int>, int>::success( std::make_unique<int>( 77 ) );
	require( bool( moveRes ) && *moveRes.value() == 77, "Move-only fx::Result value failed" );
	auto movedOut = std::move( moveRes ).value();
	require( movedOut && *movedOut == 77, "Move-only fx::Result extraction failed" );

	// Flat fx::all with 4 heterogeneous effects including non-assignable Reading { const int x; }.
	int visited = 0;
	auto e1 = fx::defer<int, Problem, Climate>(
		[]( const Climate& c ) { return fx::Result<int, Problem>::success( c.heat + 1 ); } );
	auto e2 = fx::defer<Reading, Problem, Climate>(
		[]( const Climate& c ) { return fx::Result<Reading, Problem>::success( { c.heat * 3 } ); } );
	auto e3 = fx::defer<float, Problem, Climate>( [&]( const Climate& c ) {
		++visited;
		return fx::Result<float, Problem>::success( float( c.heat ) * 0.5f );
	} );
	auto e4 = fx::defer<int, Problem, Climate>(
		[]( const Climate& c ) { return fx::Result<int, Problem>::success( c.heat - 2 ); } );
	auto joined = fx::all( std::move( e1 ), std::move( e2 ), std::move( e3 ), std::move( e4 ) );
	const auto allOk = joined.run( Climate{ 10 } );
	require( bool( allOk ) && std::get<0>( allOk.value() ) == 11 && std::get<1>( allOk.value() ).x == 30 &&
				 std::get<2>( allOk.value() ) == 5.f && std::get<3>( allOk.value() ) == 8 && visited == 1,
			 "Flat fx::all evaluation mismatch" );

	// Short-circuit negative control on flat fx::all.
	int afterFailVisited = 0;
	auto badAll = fx::all( fx::succeed<Problem, Climate>( 1 ), fx::fail<int, Climate>( Problem::Cold ),
						   fx::defer<int, Problem, Climate>( [&]( const Climate& ) {
							   ++afterFailVisited;
							   return fx::Result<int, Problem>::success( 99 );
						   } ) );
	const auto badRes = badAll.run( Climate{ 5 } );
	require( !badRes && badRes.error() == Problem::Cold && afterFailVisited == 0,
			 "Flat fx::all failed to short-circuit on error" );

	// Bug B3 Negative Control A: single component with trait -> remove clears trait immediately.
	Registry w;
	const Entity eSolo = w.create();
	require( w.attach( eSolo, CompSolo{ 1 } ), "attach CompSolo failed" );
	require( w.hasTrait<TraitSolo>( eSolo ), "hasTrait<TraitSolo> should be true after attach" );
	require( w.remove<CompSolo>( eSolo ), "remove<CompSolo> failed" );
	require( !w.hasTrait<TraitSolo>( eSolo ), "Bug B3: stale TraitSolo remained true after remove" );

	// Bug B3 Negative Control B: two components sharing TraitShared.
	const Entity eOverlap = w.create();
	require( w.attach( eOverlap, CompA{ 10 } ), "attach CompA failed" );
	require( w.attach( eOverlap, CompB{ 20 } ), "attach CompB failed" );
	require( w.attach( eOverlap, CompPlain{ 30 } ), "attach CompPlain failed" );
	require( w.hasTrait<TraitShared>( eOverlap ) && w.hasTrait<TraitAlpha>( eOverlap ) &&
				 w.hasTrait<TraitBeta>( eOverlap ),
			 "All overlapping traits must be present" );

	// Removing trait-less component must preserve all traits.
	require( w.remove<CompPlain>( eOverlap ), "remove<CompPlain> failed" );
	require( w.hasTrait<TraitShared>( eOverlap ) && w.hasTrait<TraitAlpha>( eOverlap ) &&
				 w.hasTrait<TraitBeta>( eOverlap ),
			 "Removing plain component corrupted traits" );

	// Removing CompA must clear TraitAlpha while KEEPING TraitShared (still owned by CompB) & TraitBeta.
	require( w.remove<CompA>( eOverlap ), "remove<CompA> failed" );
	require( !w.hasTrait<TraitAlpha>( eOverlap ), "Bug B3: TraitAlpha stayed true after removing CompA" );
	require( w.hasTrait<TraitShared>( eOverlap ),
			 "TraitShared cleared prematurely while CompB still attached" );
	require( w.hasTrait<TraitBeta>( eOverlap ), "TraitBeta cleared prematurely while CompB still attached" );

	// Removing CompB must now clear BOTH TraitShared and TraitBeta.
	require( w.remove<CompB>( eOverlap ), "remove<CompB> failed" );
	require( !w.hasTrait<TraitShared>( eOverlap ), "Bug B3: TraitShared stayed true after last owner removed" );
	require( !w.hasTrait<TraitBeta>( eOverlap ), "Bug B3: TraitBeta stayed true after removing CompB" );

	// Clone isolation check after trait removal.
	require( w.attach( eOverlap, CompA{ 5 } ), "re-attach CompA failed" );
	Registry snap = w;
	require( w.remove<CompA>( eOverlap ), "remove<CompA> on original failed" );
	require( !w.hasTrait<TraitShared>( eOverlap ) && snap.hasTrait<TraitShared>( eOverlap ) &&
				 snap.hasTrait<TraitAlpha>( eOverlap ),
			 "Trait removal on original must not mutate cloned Registry" );

	// MaterialTraits constexpr LUT parity sanity check.
	using namespace engine::materials;
	require( engine::materials::detail::stockBaseline( StockWhin ).densityKgM3 == 2910.f &&
				 engine::materials::detail::stockBaseline( StockTarBlock ).densityKgM3 == 780.f &&
				 engine::materials::detail::stockBaseline( StockWoodBlock ).densityKgM3 == 640.f &&
				 engine::materials::detail::stockBaseline( StockIron ).metallic == 0.92f &&
				 engine::materials::detail::stockBaseline( StockStable ).densityKgM3 == 1180.f &&
				 engine::materials::detail::stockBaseline( 999u ).densityKgM3 ==
					 engine::materials::detail::stockBaseline( StockDust ).densityKgM3,
			 "MaterialTraits constexpr LUT mismatch" );
}

// ============================================================================
// Negative Control 2: Bug B1 & Unified 18-Core Jobs.hpp Stress + Microbench
// ============================================================================
struct JobsBenchResult {
	size_t workers = 0;
	size_t superCores = 0;
	double parallelForUs = 0.0;
	double schedulerWaveUs = 0.0;
};

JobsBenchResult jobsStressAndMicrobench() {
	using Clock = std::chrono::steady_clock;

	const size_t teamSize = jobs::workerCount();
	const size_t superSize = jobs::superCoreCount();
	auto& sched = jobs::globalScheduler();
	require( teamSize >= 1 && teamSize == sched.workerCount(), "Worker count mismatch" );
	require( jobs::currentWorkerIndex() == jobs::kExternalWorker,
			 "Expected kExternalWorker outside parallel region" );

	// Warm up unified WorkerTeam threads and lock-free slabs before measuring zero-alloc hot loops.
	std::array<uint64_t, 512> buf{};
	const size_t fanout = std::min<size_t>( teamSize, 32 );
	std::array<jobs::JobHandle, 32> handles{};
	std::array<uint64_t, 32> slotOut{};
	for ( int warmPass = 0; warmPass < 4; ++warmPass ) {
		require( jobs::parallelFor( buf.size(), 16, [&]( size_t i ) { buf[i] = i; } ),
				 "Warmup parallelFor failed" );
		for ( size_t j = 0; j < fanout; ++j )
			handles[j] = sched.submit( [dst = &slotOut[j], j]() noexcept { *dst = j; } );
		sched.wait( sched.whenAll( std::span<const jobs::JobHandle>( handles.data(), fanout ) ) );
		for ( size_t j = 0; j < fanout; ++j )
			handles[j].reset();
	}

	// 1. 10,000 rapid parallelFor waves across ALL hw OS threads + zero-alloc verification.
	constexpr size_t kParallelWaves = 10000;
	std::atomic<bool> badWorkerIdx{ false };
	const uint64_t parAllocsBefore = gAllocCalls.load( std::memory_order_relaxed );
	const auto tp0 = Clock::now();
	for ( size_t w = 0; w < kParallelWaves; ++w ) {
		const bool ok = jobs::parallelFor( buf.size(), 16, [&]( size_t i ) {
			const int wid = jobs::currentWorkerIndex();
			if ( wid < 0 || size_t( wid ) >= teamSize )
				badWorkerIdx.store( true, std::memory_order_relaxed );
			buf[i] = uint64_t( w ) + uint64_t( i );
		} );
		require( ok, "parallelFor wave unexpectedly cancelled" );
		uint64_t sum = 0;
		for ( uint64_t v : buf )
			sum += v;
		const uint64_t expected = uint64_t( buf.size() ) * uint64_t( w ) +
								  ( uint64_t( buf.size() ) * uint64_t( buf.size() - 1 ) ) / 2ull;
		require( sum == expected, "parallelFor deterministic sum mismatch" );
	}
	const auto tp1 = Clock::now();
	const uint64_t parAllocs = gAllocCalls.load( std::memory_order_relaxed ) - parAllocsBefore;
	require( !badWorkerIdx.load( std::memory_order_relaxed ), "Invalid currentWorkerIndex inside parallelFor" );
	require( parAllocs == 0u, "parallelFor hot loop allocated on heap" );
	require( jobs::currentWorkerIndex() == jobs::kExternalWorker,
			 "currentWorkerIndex not restored after parallelFor" );

	// 2. Recursive nested parallelFor re-entrancy (zero deadlock, zero heap allocs).
	std::array<uint64_t, 256> nested{};
	const uint64_t nestedAllocsBefore = gAllocCalls.load( std::memory_order_relaxed );
	const bool nestedOk = jobs::parallelFor( nested.size(), 8, [&]( size_t i ) {
		uint64_t acc = 0;
		const bool innerOk = jobs::parallelFor( 32, 4, [&]( size_t k ) { acc += uint64_t( k ); } );
		nested[i] = innerOk ? acc : 0ull;
	} );
	const uint64_t nestedAllocs = gAllocCalls.load( std::memory_order_relaxed ) - nestedAllocsBefore;
	require( nestedOk && nestedAllocs == 0u, "Recursive parallelFor failed or allocated" );
	for ( uint64_t v : nested )
		require( v == 496ull, "Recursive parallelFor sum mismatch" );

	// 3. StopToken early-cancel test (mid-flight cancellation must terminate cleanly).
	jobs::StopSource cancelSrc;
	std::atomic<size_t> ranAfterStop{ 0 };
	const bool completedAll = jobs::parallelFor(
		16384, 32,
		[&]( size_t i ) {
			if ( i == 64 )
				cancelSrc.requestStop();
			ranAfterStop.fetch_add( 1, std::memory_order_relaxed );
		},
		cancelSrc.token() );
	require( !completedAll && ranAfterStop.load( std::memory_order_relaxed ) > 0,
			 "StopToken early cancellation failed" );

	// 4. Bug B1 deep-sleep Dekker futex wake verification: pause past 200 us adaptive spin
	// so all background workers park in Darwin os_sync_wait_on_address, then wake cleanly.
	std::this_thread::sleep_for( std::chrono::microseconds( 600 ) );
	require( jobs::parallelFor( buf.size(), 16, [&]( size_t i ) { buf[i] = i * 3ull; } ),
			 "Post-futex-park parallelFor failed" );
	require( buf[511] == 1533ull, "Post-futex-park parallelFor value mismatch" );

	// 5. 10,000 rapid Scheduler::submit / whenAll / wait waves across ALL hw OS threads + zero-alloc!
	constexpr size_t kDagWaves = 10000;
	const uint64_t dagAllocsBefore = gAllocCalls.load( std::memory_order_relaxed );
	const auto td0 = Clock::now();
	for ( size_t w = 0; w < kDagWaves; ++w ) {
		for ( size_t j = 0; j < fanout; ++j ) {
			uint64_t* dst = &slotOut[j];
			const uint64_t val = uint64_t( w + 1 ) * uint64_t( j + 1 );
			handles[j] = sched.submit( [dst, val]() noexcept { *dst = val; } );
		}
		auto joined = sched.whenAll( std::span<const jobs::JobHandle>( handles.data(), fanout ) );
		sched.wait( joined );
		for ( size_t j = 0; j < fanout; ++j )
			handles[j].reset();
		uint64_t sum = 0;
		for ( size_t j = 0; j < fanout; ++j )
			sum += slotOut[j];
		const uint64_t expected = uint64_t( w + 1 ) * ( uint64_t( fanout ) * uint64_t( fanout + 1 ) / 2ull );
		require( sum == expected, "Scheduler DAG wave deterministic sum mismatch" );
	}
	const auto td1 = Clock::now();
	const uint64_t dagAllocs = gAllocCalls.load( std::memory_order_relaxed ) - dagAllocsBefore;
	require( dagAllocs == 0u, "Scheduler submit/whenAll/wait hot loop allocated on heap" );

	const double parUs =
		std::chrono::duration<double, std::micro>( tp1 - tp0 ).count() / double( kParallelWaves );
	const double dagUs = std::chrono::duration<double, std::micro>( td1 - td0 ).count() / double( kDagWaves );
	return { teamSize, superSize, parUs, dagUs };
}

// ============================================================================
// Negative Control 3: Smallest-Pool Join O(|Rare|) Verification & Microbench
// ============================================================================
struct EcsBenchResult {
	double commonNsPerEntity = 0.0;
	double rareJoinUs = 0.0;
	double rareNsPerMatch = 0.0;
};

EcsBenchResult smallestPoolJoinAndBench() {
	using Clock = std::chrono::steady_clock;

	struct CommonComp {
		float x, y, z, w;
	};
	struct RareComp {
		uint32_t tag;
	};
	struct AbsentComp {
		uint32_t unused;
	};

	constexpr size_t kEntities = 20000;
	constexpr size_t kStride = 625; // 20000 / 625 = 32 rare entities
	Registry reg;
	reg.reserve( kEntities );
	reg.reserve<CommonComp>( kEntities );
	reg.reserve<RareComp>( 64 );

	uint64_t expectedSum = 0;
	size_t expectedRare = 0;
	for ( size_t i = 0; i < kEntities; ++i ) {
		const Entity e = reg.create();
		require( reg.attach( e, CommonComp{ float( i ), 1.f, 2.f, 3.f } ), "attach CommonComp failed" );
		if ( ( i % kStride ) == 0 ) {
			const uint32_t tag = uint32_t( i + 17 );
			require( reg.attach( e, RareComp{ tag } ), "attach RareComp failed" );
			expectedSum += uint64_t( i ) + uint64_t( tag );
			++expectedRare;
		}
	}
	require( expectedRare == 32u, "Expected 32 rare entities" );

	// Verify exact match in BOTH component argument orders (<Common, Rare> and <Rare, Common>) & view<>!
	size_t seenForward = 0, seenReverse = 0, seenView = 0, seenAbsent = 0;
	uint64_t sumForward = 0, sumReverse = 0, sumView = 0;
	reg.each<CommonComp, RareComp>( [&]( Entity, const CommonComp& c, const RareComp& r ) {
		++seenForward;
		sumForward += uint64_t( c.x ) + uint64_t( r.tag );
	} );
	reg.each<RareComp, CommonComp>( [&]( Entity, const RareComp& r, const CommonComp& c ) {
		++seenReverse;
		sumReverse += uint64_t( c.x ) + uint64_t( r.tag );
	} );
	reg.view<CommonComp, RareComp>( [&]( Entity, const CommonComp& c, const RareComp& r ) {
		++seenView;
		sumView += uint64_t( c.x ) + uint64_t( r.tag );
	} );
	reg.each<CommonComp, AbsentComp>( [&]( Entity, const CommonComp&, const AbsentComp& ) { ++seenAbsent; } );
	require( seenForward == expectedRare && sumForward == expectedSum, "each<Common, Rare> mismatch" );
	require( seenReverse == expectedRare && sumReverse == expectedSum, "each<Rare, Common> mismatch" );
	require( seenView == expectedRare && sumView == expectedSum, "view<Common, Rare> mismatch" );
	require( seenAbsent == 0u, "each<Common, Absent> must visit 0 entities" );

	// Microbenchmark full Common scan vs smallest-pool <Common, Rare> join (zero allocs!).
	constexpr size_t kCommonIters = 1000;
	constexpr size_t kRareIters = 20000;
	const uint64_t ecsAllocsBefore = gAllocCalls.load( std::memory_order_relaxed );

	const auto tc0 = Clock::now();
	uint64_t commonAcc = 0;
	for ( size_t it = 0; it < kCommonIters; ++it ) {
		reg.each<CommonComp>( [&]( Entity, const CommonComp& c ) { commonAcc += uint64_t( c.x ); } );
	}
	const auto tc1 = Clock::now();

	const auto tr0 = Clock::now();
	uint64_t rareAcc = 0;
	for ( size_t it = 0; it < kRareIters; ++it ) {
		reg.each<CommonComp, RareComp>(
			[&]( Entity, const CommonComp& c, const RareComp& r ) { rareAcc += uint64_t( c.x ) + r.tag; } );
	}
	const auto tr1 = Clock::now();
	const uint64_t ecsAllocs = gAllocCalls.load( std::memory_order_relaxed ) - ecsAllocsBefore;

	require( ecsAllocs == 0u, "each<> iteration performed heap allocations" );
	const uint64_t expectedCommon =
		( uint64_t( kEntities ) * uint64_t( kEntities - 1 ) / 2ull ) * uint64_t( kCommonIters );
	require( commonAcc == expectedCommon, "Bench each<Common> sum mismatch" );
	require( rareAcc == expectedSum * kRareIters, "Bench each<Common, Rare> sum mismatch" );

	const double commonUsPerScan =
		std::chrono::duration<double, std::micro>( tc1 - tc0 ).count() / double( kCommonIters );
	const double rareUsPerJoin =
		std::chrono::duration<double, std::micro>( tr1 - tr0 ).count() / double( kRareIters );
	// Smallest-pool join over 32/20000 entities MUST be dramatically faster than scanning all 20,000!
	require( rareUsPerJoin * 5.0 < commonUsPerScan,
			 "Smallest-pool join failed O(|Rare|) scaling vs full Common scan" );

	return { ( commonUsPerScan * 1000.0 ) / double( kEntities ), rareUsPerJoin,
			 ( rareUsPerJoin * 1000.0 ) / double( expectedRare ) };
}
} // namespace
int main() {
	forwarding();
	effects();
	storageTest();
	reserveTest();
	workers();
	blending();
	traitRemovalAndEffectsNegativeControl();
	const auto jb = jobsStressAndMicrobench();
	const auto eb = smallestPoolJoinAndBench();
	std::printf(
		"Typed effect forwarding, fail-fast composition, generational storage, ORR1 corruption, isolated "
		"instances, 8192 parallel replies and overlapping native animation states passed\n" );
	std::printf( "[Bench] WorkerTeam=%zu threads (%zu Super) | parallelFor=%.2f us/wave (0 allocs) | "
				 "Scheduler=%zu-fanout=%.2f us/wave (0 allocs) | each<Common>=%.2f ns/entity | "
				 "each<Common,Rare>=%.3f us/join (%.2f ns/match)\n",
				 jb.workers, jb.superCores, jb.parallelForUs, std::min<size_t>( jb.workers, 32 ),
				 jb.schedulerWaveUs, eb.commonNsPerEntity, eb.rareJoinUs, eb.rareNsPerMatch );
}
