#include "Game/Combat/Impact.hpp"
#include <stdexcept>
#include <limits>
#include <cstdio>

using namespace orra;
using namespace orra::impact;

int main() {
	Hit h{};
	h.source = 19;
	h.recipient = nell;
	h.serial = 5;
	h.shape = { impact::Object::Shade, Action::Strike,		   1, { 4, 6 },
				combat::Effect::Curse, impact::Delivery::Spell };
	h.contact = { { 1, 2, 3 }, { 1, 0, 0 }, { 3, 2, 0 }, {}, .375f };
	h.site = { { 0, 0, 2 }, { -1, 0, 0 }, 3 };
	const auto require = []( bool ok ) {
		if ( !ok )
			throw std::logic_error( "Terminal presentation contract changed" );
	};
	const auto base = resolve( h, 8, .4f, .1f );
	const auto plain = h.digest();
	require( h.valid() && base.moving() );
	h.carrier = { 0x100000002ull, 5, 62, { { 1, 0, 7 } }, { 5, 2, -1 }, { .8f, .4f, 1.2f } };
	require( h.valid() && h.digest() != plain );
	const auto light = resolve( h, 8, .4f, .1f );
	require( simd_all( light.impulseNs == base.impulseNs ) && light.areaCm2 == base.areaCm2 &&
			 light.energyJ == base.energyJ && light.normalNs == base.normalNs &&
			 light.slideNs == base.slideNs );
	// Optical extent and trajectory are distinct from relative velocity and transfer area.
	const auto changed = [&]( auto mutate ) {
		auto copy = h;
		mutate( copy.carrier );
		require( copy.valid() && copy.digest() != h.digest() );
	};
	changed( []( auto& q ) { q.id ^= 1ull << 48; } );
	changed( []( auto& q ) { q.id ^= 1; } );
	changed( []( auto& q ) { q.radiusCm += 1; } );
	changed( []( auto& q ) { q.areaCm2 += 1; } );
	changed( []( auto& q ) { q.velocityMps.z -= 1; } );
	changed( []( auto& q ) { q.emittedRGB.x += 1; } );
	changed( []( auto& q ) { q.material.bytes[15] = 2; } );
	const auto bad = [&]( auto mutate ) {
		auto copy = h;
		mutate( copy.carrier );
		require( !copy.valid() );
	};
	bad( []( auto& q ) { q.id = 0; } );
	bad( []( auto& q ) { q.material = {}; } );
	bad( []( auto& q ) { q.emittedRGB.x = -1; } );
	bad( []( auto& q ) { q.emittedRGB = V3{}; } );
	bad( []( auto& q ) { q.velocityMps.y = std::numeric_limits<float>::quiet_NaN(); } );
	bad( []( auto& q ) { q.areaCm2 = std::numeric_limits<float>::infinity(); } );
	bad( []( auto& q ) { q.radiusCm = 0; } );
	h.shape.delivery = impact::Delivery::Contact;
	require( !h.valid() );
	h.carrier = {};
	require( h.valid() );
	std::printf(
		"CarrierSource %zu bytes. Stable digest, exact unloaded transfer and malformed input rejection.\n",
		sizeof( CarrierSource ) );
}
