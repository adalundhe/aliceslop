#include "Game/City/VariationEffects.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace orra;
namespace {
struct Cut {
	unsigned hem;
};
struct Wear {
	int scuff;
};
constexpr Uuid skin{ { 0x55, 0xb, 0x4, 0xe, 0xa, 0xf, 0xf, 0x21, 0x92, 0x45, 0x85, 0x4, 0, 0, 1, 3 } };
constexpr Resource<int> coat{ skin, 72 };
constexpr auto key = Variation::at( skin, 16, 23, 56 );
static_assert( sizeof( Instance<int, uint64_t> ) == sizeof( void* ) + 8 );
static_assert( sizeof( Variation ) == 8 );
static_assert( key.part( 0 ) == key && key.part( 12 ) != key );
static_assert( key.unit( 43 ) < 1 && key.unit( 43 ) >= 0 && key.pick( 2, 1 ) == 0 );
} // namespace
int main() {
	using Tailor = Instance<int, uint64_t, Cut, Wear>;
	Tailor a{ &coat, 8, { key.pick( 3, 17 ) }, { 0 } }, b = a;
	b.mutation.scuff = 2;
	++b.state;
	assert( a.base == b.base && a.variant.hem == b.variant.hem && a.state == 8 && a.mutation.scuff == 0 );
	Uuid other = skin;
	for ( auto& byte : other.bytes ) {
		byte ^= 1;
		assert( Variation::at( other, 16, 23, 56 ) != key );
		byte ^= 1;
	}
	assert( Variation::at( skin, 23, 16, 56 ) != key && Variation::at( skin, 16, 56, 23 ) != key );
	bool empty = false;
	try {
		(void)key.pick( 3, 0 );
	} catch ( const std::invalid_argument& ) {
		empty = true;
	}
	assert( empty );
	Registry world;
	auto e = world.create();
	const fx::Unit unit{};
	const auto sample = variationFor( e, skin );
	const Context<fx::Unit> context{ world, unit };
	const auto absent = sample.run( context );
	assert( !absent && std::get<Delivery>( absent.error() ) == Delivery::Unhandled );
	assert( world.attach( e, Placement{ 16, 23, 56 } ) && world.attach( e, a ) );
	assert( sample.run( context ).value() == key );
	assert( !variationFor( e, {} ).run( context ) );
	assert( world.replace( e, b ) );
	assert( world.get<Tailor>( e )->mutation.scuff == 2 && sample.run( context ).value() == key );
	auto copy = world;
	assert( world.destroy( e ) );
	auto next = world.create();
	assert( world.attach( next, Placement{ 16, 23, 56 } ) );
	const auto stale = sample.run( context );
	assert( !stale && std::get<Delivery>( stale.error() ) == Delivery::Stale );
	assert( variationFor( next, skin ).run( context ).value() == key );
	assert( variationFor( next, skin, 12 ).run( context ).value() == key.part( 12 ) );
	assert( ( sample.run( { copy, unit } ).value() == key ) );
	std::array<int, 7> bins{};
	unsigned witnesses = 0;
	for ( uint64_t i = 0; i < 65536; ++i ) {
		auto placement = Variation::at( skin, 16, 23, i );
		const auto hue = placement.unit( 12 );
		auto tone = placement.pick( 44, 7 );
		assert( tone < 7 );
		++bins[tone];
		auto scuff = placement.pick( 44, 0x80000001u, 42 );
		assert( scuff < 0x80000001u && hue >= 0 && hue < 1 );
		witnesses += scuff != placement.pick( 44, 0x80000001u, 43 );
		assert( placement.unit( 12 ) == hue && placement.pick( 44, 7 ) == tone );
	}
	assert( witnesses > 65520 );
	for ( auto n : bins )
		assert( n > 8800 && n < 9900 );
	std::printf( "Variation: 65536 placements. key %u wear %u. Independent histories, late attachment, "
				 "rebinding, stale denial, replay.\n",
				 key.word( 9 ), key.pick( 3, 0x80000001u, 43 ) );
}