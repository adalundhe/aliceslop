#pragma once
#include "Game/Enemies/KilnSurface.hpp"

namespace orra::kiln::tests {
constexpr uint32_t actor = 240013;
constexpr float step = 1.f / 120;
inline Receiver receive() {
	Receiver r{};
	for ( auto& m : r.frame )
		m = matrix_identity_float4x4;
	return r;
}
// Mirror the receiving stations in Observe.hpp. The moving target's
// position belongs to Exchange, the stations are relative to its root.
inline Receiver dress( const Trace& prey ) {
	auto r = receive();
	if ( !prey.legs.present )
		return r;
	auto& body = r.gloves.body;
	using R = applause::Receipt;
	for ( int i = 0; i < 2; ++i ) {
		auto pivot = [&]( int k ) { return halfTurn * ( prey.legs.sites[3 * i + k] - prey.aim ); };
		const auto a = pivot( 0 ), b = pivot( 1 ), c = pivot( 2 );
		for ( int k = 0; k < 4; ++k )
			body.put( R::Legs, applause::lerp( a, b, .25f * k ), 7.47f - .55f * k, 9 + 3 * i );
		for ( int k = 0; k <= 5; ++k )
			body.put( R::Legs, applause::lerp( b, c, .2f * k ), 5.3f - .22f * k,
					  k == 5 ? 11 + 3 * i : 10 + 3 * i );
	}
	return r;
}
struct Arena {
	impact::Exchange exchange{};
	weather::Coating coat{};
	V3 root{};
	BodyLoad move( Drive& d, const Bite& bite, float dt, float phase, const Trace& prey,
				   bool withdraw = false ) {
		const auto player = root + halfTurn * prey.aim;
		const auto r = dress( prey );
		exchange.begin( r, player, dt );
		exchange.select( actor );
		return d.advance( dt, phase, player, withdraw, bite, { exchange, r, actor, root, coat } );
	}
};
} // namespace orra::kiln::tests
