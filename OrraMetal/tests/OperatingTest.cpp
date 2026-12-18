#include "Game/Lighting/Operating.hpp"
#include "Game/Lighting/Updates.hpp"
#include <cassert>
#include <cstdio>
#include <limits>

namespace {
using namespace orra;
using namespace orra::fixture;
void verify( uint32_t count, V3 origin ) {
	std::vector<V4> authored;
	std::vector<const Source*> resources;
	std::vector<Placement> places;
	for ( uint32_t i = 0; i < count; ++i ) {
		authored.push_back( simd_make_float4( origin + V3{ 200.f + float( i ), 75.f, 0.f }, float( i + 2 ) ) );
		resources.push_back( &orra::resources::Fixture::all[i % orra::resources::Fixture::all.size()] );
		places.push_back(
			{ i, 32u, { 0, 0, -1 }, Role::Street, i % 2 ? Transfer::Static : Transfer::Dynamic } );
	}
	Palette table( authored, resources );
	Operating current;
	lighting::Receiver receiver;
	std::vector<uint8_t> output;
	unsigned calls = 0;
	auto publish = [&]( const std::vector<uint8_t>& v ) {
		output = v;
		++calls;
	};
	auto set = [&]( uint64_t rev, std::span<const gas::Gain> gains ) {
		const bool changed = current.synchronize( { rev, gains }, authored, origin, table, places, publish );
		if ( changed )
			receiver.invalidate();
		return changed;
	};
	auto selected = [&]() { return receiver.bind( current.incident( authored ), origin, V3{}, places ); };
	assert( !set( 0, {} ) && !calls && !current.gainOffset() );
	assert( current.incident( authored ).data() == authored.data() );
	auto unchanged = selected();
	const auto firstRevision = receiver.changes;
	std::array<gas::Gain, 2> failing = { gas::Gain{ 0, 0.f }, gas::Gain{ count - 1, .375f } };
	assert( set( 1, failing ) && calls == 1 );
	const auto before = output;
	const auto first = current.gainOffset();
	assert( first == 4 * ( count * 2 + ( count + 1 ) / 2 ) && output.size() == ( first + count ) * 4 );
	for ( uint32_t i = 0; i < count; ++i ) {
		float value;
		std::memcpy( &value, output.data() + ( first + i ) * sizeof( float ), sizeof( float ) );
		V4 stored;
		std::memcpy( &stored, output.data() + i * sizeof( V4 ), sizeof( V4 ) );
		assert( value == ( i == 0 ? 0.f : i == count - 1 ? .375f : 1.f ) );
		assert( simd_equal( stored.xyz, authored[i].xyz - origin ) );
		assert( stored.w == authored[i].w * value && current.incident( authored )[i].w == stored.w );
	}
	auto dim = selected();
	assert( receiver.changes == firstRevision + 1 );
	for ( size_t i = 0; i < dim.lights.size(); ++i )
		assert( dim.lights[i].w == 0.f || dim.ids[i] != 0 );
	assert( !set( 1, failing ) && calls == 1 && output == before );
	(void)selected();
	assert( receiver.changes == firstRevision + 1 );
	auto snapshot = current;
	for ( const gas::Gain invalid : { gas::Gain{ 0, -1.f }, gas::Gain{ 0, NAN }, gas::Gain{ 0, INFINITY },
									  gas::Gain{ 0, 1.01f }, gas::Gain{ 1, 0.f }, gas::Gain{ count, 0.f } } ) {
		bool caught = false;
		try {
			set( 2, { &invalid, 1 } );
		} catch ( const std::invalid_argument& ) {
			caught = true;
		}
		assert( caught );
	}
	for ( auto last : { 0u, 2u } ) {
		std::array<gas::Gain, 2> malformed{ gas::Gain{ 2u, 1.f }, gas::Gain{ last, 0.f } };
		bool caught = false;
		try {
			set( 2, malformed );
		} catch ( const std::invalid_argument& ) {
			caught = true;
		}
		assert( caught );
	}
	assert( calls == 1 && output == before && current.gainOffset() == first );
	// An aborted GPU allocation must not consume the edge or mutate the clone.
	bool caught = false;
	try {
		current.synchronize( { 2, {} }, authored, origin, table, places, []( const auto& ) { throw 1; } );
	} catch ( int ) {
		caught = true;
	}
	assert( caught && current.gainOffset() == first && current.incident( authored )[0].w == 0 );
	assert( set( 2, {} ) && calls == 2 && output.empty() && current.gainOffset() == 0 );
	const auto restored = selected();
	for ( size_t i = 0; i < restored.lights.size(); ++i )
		assert( simd_equal( restored.lights[i], unchanged.lights[i] ) && restored.ids[i] == unchanged.ids[i] );
	assert( snapshot.incident( authored )[0].w == 0 && current.incident( authored )[0].w == 2 );
	std::array<gas::Gain, 1> unity{ gas::Gain{ 0, 1.f } };
	assert( !set( 3, unity ) && calls == 2 );
	// A district can be reactivated after service at a different origin.
	std::swap( current, snapshot );
	assert( set( 4, unity ) && calls == 3 && !current.gainOffset() );
}
} // namespace
int main() {
	for ( uint32_t i : { 3u, 5u, 137u, 8191u } ) {
		verify( i, orra::V3{ 195000, 345000, 0 } );
		verify( i, orra::V3{ -740000, -502500, 0 } );
	}
	std::puts( "Dynamic lamp service: zero, partial, full, stale, reactivated, rejected and retry. Eight "
			   "signed districts." );
}
