#include "Game/Combat/MarkExpiry.hpp"
#include <cstdio>
#include <limits>
#include <map>
#include <stdexcept>
#include <type_traits>
#include <vector>

using orra::impact::MarkExpiry;
namespace {
struct Case {
	MarkExpiry::Alarm alarm;
};
using Cases = std::map<uint32_t, Case>;
static_assert( !std::is_copy_constructible_v<MarkExpiry> );
static_assert( std::is_nothrow_copy_constructible_v<Case> );

void expect( bool ok, const char* message ) {
	if ( !ok )
		throw std::logic_error( message );
}
void take( MarkExpiry& queue, Cases& cases, double now, uint32_t id ) {
	auto& alarm = cases.at( id ).alarm;
	expect( queue.due( now ) == id && queue.due( now ) == id, "Changed or misplaced earliest alarm" );
	expect( queue.cancel( alarm ) && !alarm.armed() && !queue.cancel( alarm ), "Bad alarm removal" );
}
void ordering() {
	Cases cases;
	MarkExpiry queue;
	queue.reserve( 7 );
	expect( queue.empty() && !queue.due( 0. ), "Nonempty start" );
	// Removing 9 replaces it with 4 below 8. The replacement must rise.
	for ( uint32_t id : { 1u, 8u, 2u, 9u, 10u, 3u, 4u } )
		expect( queue.arm( cases[id].alarm, id, id ), "Insert failed" );
	expect( queue.cancel( cases.at( 9 ).alarm ), "Interior removal failed" );
	expect( queue.arm( cases.at( 1 ).alarm, 1, 12. ), "Delay failed" );
	expect( queue.arm( cases.at( 10 ).alarm, 10, 2. ), "Earlier deadline failed" );
	expect( !queue.due( 1.99 ), "Returned a future alarm" );
	for ( uint32_t id : { 2u, 10u, 3u, 4u, 8u, 1u } )
		take( queue, cases, 12., id );
	expect( queue.empty() && !queue.due( 99. ), "Stale deadline after draining" );
}
void capacity() {
	MarkExpiry queue;
	queue.reserve( 3 );
	const auto room = queue.capacity();
	std::vector<MarkExpiry::Alarm> stable( room + 1 );
	for ( std::size_t i = 0; i < room; ++i )
		expect( queue.arm( stable[i], uint32_t( i + 1 ), 7. ), "Could not fill reserved room" );
	auto& extra = stable.back();
	auto& first = stable.front();
	expect( !queue.arm( extra, 55, 1. ) && !extra.armed(), "Capacity overflow changed membership" );
	expect( queue.arm( first, 1, 5. ) && queue.due( 5. ) == 1, "Full queue blocked rearm" );
	expect( !queue.arm( first, 0, 1. ) && !queue.arm( first, 1, std::numeric_limits<double>::quiet_NaN() ) &&
				!queue.arm( first, 1, std::numeric_limits<double>::infinity() ) && first.due == 5. &&
				!queue.due( 4. ) && queue.due( 5. ) == 1,
			"Invalid update replaced a valid key" );
	expect( queue.cancel( first ) && queue.arm( extra, 55, 0. ) && queue.due( 0. ) == 55,
			"Cancelled slot was not reusable" );
	queue.clear();
	expect( queue.empty() && queue.capacity() == room, "Clearing lost capacity" );
	for ( const auto& alarm : stable )
		expect( !alarm.armed(), "Clear retained an attached handle" );
}
void cloneAndSwap() {
	Cases live;
	MarkExpiry timers, replay;
	timers.reserve( 3 );
	for ( uint32_t id : { 7u, 5u, 3u } )
		expect( timers.arm( live[id].alarm, id, 4. ), "Tie setup failed" );
	Cases copy = live;
	replay.reserve( timers.capacity() );
	for ( auto& [id, item] : copy ) {
		auto& alarm = item.alarm;
		expect( !alarm.armed() && alarm.id == id && alarm.due == 4., "Copy borrowed live slot" );
		expect( replay.arm( alarm, id, alarm.due ), "Clone rearm failed" );
	}
	auto& original = live.at( 3 ).alarm;
	expect( !replay.cancel( original ) && !replay.arm( original, 3, 1. ), "Cross-owner mutation" );
	take( replay, copy, 4., 3 );
	auto spare = copy.extract( 3 );
	spare.mapped() = {};
	spare.key() = 9;
	auto inserted = copy.insert( std::move( spare ) );
	expect( inserted.inserted && replay.arm( inserted.position->second.alarm, 9, 4. ),
			"Map node reuse failed" );
	live.swap( copy );
	timers.swap( replay );
	for ( uint32_t id : { 5u, 7u, 9u } )
		take( timers, live, 4., id );
	for ( uint32_t id : { 3u, 5u, 7u } )
		take( replay, copy, 4., id );
	expect( replay.empty() && timers.empty(), "Swapped queues retained alarms" );
}
} // namespace

int main() {
	ordering();
	capacity();
	cloneAndSwap();
	std::puts( "Indexed mark deadlines, cancellation, ties, capacity, clone and owner swap passed" );
}
