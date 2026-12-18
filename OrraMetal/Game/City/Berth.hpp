#pragma once
#include "Game/City/City.hpp"
#include "Game/City/WorldAddress.hpp"
#include "Resources/Generated/Factors.hpp"
#include <cstdint>

namespace orra::environment {
// Give a freight district a shared lifting yard and its neighbours
// smaller facilities for short loads and for warping a boat in by hand.
// Evaluate from surveyed openings. No dependency on streaming order.
struct Berth {
	enum class Use { Lift, Porter, Warp };
	Use use;
	V3 anchor;
	float yaw;
	static constexpr V3 shoulder{ 1210, 1600, 0 };
	static Berth at( int x, int y, const City::Reach& reach ) {
		constexpr float span = City::block;
		if ( !( reach.right > reach.left ) )
			throw std::invalid_argument( "Dry berth" );
		auto district = [=]( int col ) {
			const auto seat = Address::local( V3{ col * span, y * span, 0 }, shoulder );
			return Variation::at( resources::Factors::Canal.uuid, StaticTile::source.data.seed, seat.owner,
								  seat.key );
		};
		const auto trade = district( x );
		const bool closed = reach.left > 0 && reach.right < span;
		auto through = []( const City::Reach& r ) {
			return r.right > r.left && r.left == 0 && r.right == City::block;
		};
		auto priority = [&]( int col, const City::Reach& lot ) -> uint64_t {
			if ( lot.left > 0 && lot.right == span )
				return 1ull << 32;
			return through( lot ) ? district( col ).word( 0x544f4e53 ) : 0;
		};
		Use use;
		if ( closed ) {
			// Independent basins have no neighbouring crane to share.
			const unsigned job = trade.pick( 0x444f434b, 5 );
			use = job < 3 ? Use::Lift : job == 3 ? Use::Porter : Use::Warp;
		} else if ( reach.left > 0 )
			use = Use::Lift;
		else if ( reach.right < span )
			use = Use::Warp;
		else {
			const auto west = priority( x - 1, City::reach( x - 1, y ) );
			const auto local = priority( x, reach );
			const auto east = priority( x + 1, City::reach( x + 1, y ) );
			// Strict on one side to break ranking ties consistently.
			if ( local > west && local >= east )
				use = Use::Lift;
			else if ( local <= west && local < east )
				use = Use::Warp;
			else
				use = Use::Porter;
		}
		const float yaw =
			use == Use::Lift ? 0 : ( 2 * trade.unit( 0x534c4557 ) - 1 ) * ( use == Use::Porter ? .128f : .51f );
		return { use, shoulder, yaw };
	}
};
} // namespace orra::environment
