#include "Engine/Core/Deadlines.hpp"
#include "Game/Characters/Locomotion/MotionEvents.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <vector>

using namespace orra;
namespace {
enum class Observer : uint16_t { Town, Cover, Eye, Camera, Count = 113 };
using Calendar = Deadlines<Observer>;
template <class Exception = std::logic_error> void rejects( auto f ) {
	try {
		f();
	} catch ( const Exception& ) {
		return;
	}
	assert( false );
}
void order() {
	Calendar due;
	std::vector<Observer> ran;
	due.wake( Observer::Camera, 8 );
	due.wake( Observer::Town, 12 );
	due.wake( Observer::Town, 8 );
	due.wake( Observer::Eye, 34 );
	due.wake( Observer::Eye, 8 );
	due.wake( Observer::Cover, 12 );
	due.through( 9, [&]( Observer key, uint64_t time ) {
		assert( time == 8 );
		ran.push_back( key );
		if ( key == Observer::Town )
			due.wake( Observer::Cover, 8 );
		rejects( [&] { due.wake( key, time ); } );
		rejects( [&] { due.through( time, []( auto, auto ) {} ); } );
	} );
	for ( unsigned i = 0; i < 4; ++i )
		assert( ran.at( i ) == Observer( i ) );
	assert( due.first() == Calendar::never );
	rejects( [&] { due.through( 8, []( auto, auto ) {} ); } );
	rejects( [&] { due.wake( Observer::Count, 9 ); } );
	due.wake( Observer::Town, 13 );
	auto replay = due;
	due.cancel( Observer::Town );
	assert( replay.first() == 13 && due.first() == Calendar::never );
}
void sweep() {
	Calendar due;
	std::array<uint64_t, unsigned( Observer::Count )> ref;
	ref.fill( Calendar::never );
	unsigned seed = 355;
	auto next = [&]() { return seed = 1664525u * seed + 1013904223u; };
	for ( unsigned t = 0; t < 16384; ++t ) {
		for ( unsigned i = 0; i < 17; ++i ) {
			auto k = next() % ref.size();
			if ( next() % 5 ) {
				uint64_t time = t + next() % 124;
				ref[k] = std::min( ref[k], time );
				due.wake( Observer( k ), time );
			} else {
				ref[k] = Calendar::never;
				due.cancel( Observer( k ) );
			}
		}
		due.through( t, [&]( Observer job, uint64_t time ) {
			auto it = std::min_element( ref.begin(), ref.end() );
			assert( time == *it && unsigned( job ) == unsigned( it - ref.begin() ) );
			*it = Calendar::never;
		} );
		assert( due.first() == *std::min_element( ref.begin(), ref.end() ) && due.first() > t );
	}
}
void transitions() {
	player::Signals output;
	using player::Change;
	constexpr auto all = uint16_t( ( 1u << PlayerIntent::count ) - 1u );
	auto animation = output.journal.subscribe(), listener = animation;
	for ( int i = 0; i < 5400; i++ ) {
		output.begin( {}, false );
		output.finish( false, false, true );
		assert( animation.take( output.journal ).empty() && output.journal.revision() == 0 );
	}
	output.begin( { all, all }, false );
	output.active( all );
	assert( animation.take( output.journal ).size() == 2 * PlayerIntent::count );
	assert( animation.take( output.journal ).empty() );
	assert( listener.take( output.journal ).size() == 2 * PlayerIntent::count );
	output.begin( { all, 0 }, true );
	output.finish( true, true, false );
	auto batch = listener.take( output.journal );
	assert( batch.front().kind == Change::Cancel && batch.back().kind == Change::SupportLost );
	auto frozen = output;
	output.begin( {}, false );
	output.finish( false, false, true );
	assert( listener.take( output.journal ).size() == 1 );
	rejects( [&] { animation.take( output.journal ); } );
	assert( animation.take( frozen.journal ).size() == batch.size() );
	rejects( [&] { listener.take( frozen.journal ); } );
	Changes<player::Event, 1> tiny;
	tiny.emit( { Change::Drawn } );
	rejects<std::length_error>( [&] { tiny.emit( { Change::Drawn } ); } );
	assert( tiny.revision() == 1 );
}
} // namespace
int main() {
	order();
	sweep();
	transitions();
	puts( "278528 deadlines, deterministic same-time order, cancellation, cursor copies, repeat and missing "
		  "batches passed" );
}