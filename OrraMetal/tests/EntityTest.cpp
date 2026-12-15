#include "Entity.hpp"
#include "Jobs.hpp"
#include "Resources/Generated/Follow.hpp"
#include "Graph/Generated/EffortExpression.hpp"
#include <fstream>
#include <cstdio>
#include <random>
#include <stdexcept>
#include <array>
#include <cassert>
using namespace orra;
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
	using namespace graph::EffortExpression;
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
} // namespace
int main() {
	forwarding();
	effects();
	storageTest();
	reserveTest();
	workers();
	blending();
	puts( "Typed effect forwarding, fail-fast composition, generational storage, ORR1 corruption, isolated "
		  "instances, 8192 parallel replies and overlapping native animation states passed" );
}
