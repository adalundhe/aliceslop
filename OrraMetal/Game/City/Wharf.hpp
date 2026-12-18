#pragma once
#include "Game/City/City.hpp"
#include "Game/City/WorldAddress.hpp"
#include "Game/City/WorldVariation.hpp"
#include "Resources/Generated/BondStore.hpp"
#include "Resources/Generated/Factors.hpp"
#include <array>

namespace orra::environment {
// Two holdings front the working water. The separately owned southern
// street, the sewer stair and the line of the footbridge must stay open.
// All dimensions are survey cm measured from the cadastral low corner.
struct Wharf {
	struct Plot {
		float left, right, street, water;
		float width() const { return right - left; }
		float depth() const { return water - street; }
		V3 centre() const { return { ( left + right ) * .5f, ( street + water ) * .5f, 0 }; }
	};
	struct Elevation {
		Variation site;
		unsigned bays, floors, door;
		float eaves, rise;
		bool parapet;
	};
	using Store = Instance<resources::BondStore::Data, Plot, Elevation, Upkeep>;
	std::array<Store, 2> range;
	bool closed, upper;
	static constexpr float ground = 391.f;
	static constexpr float gallery = 444.f;
	static constexpr float galleryHeight = 262.f;
	static constexpr float gantry = 1086.f;
	static constexpr float galleryFront = 1223.f, galleryBack = 1058.f;
	static constexpr float gantryFront = 1018.f, gantryBack = 930.f;
	float west() const { return range[0].state.right; }
	float east() const { return range[1].state.left; }
	float clear() const { return east() - west(); }
	float axis() const { return ( east() + west() ) * .5f; }
	static Wharf at( V3 parcelLow, const City::Reach& water ) {
		if ( !( water.right > water.left ) )
			throw std::invalid_argument( "Dry wharf survey" );
		const auto seat = Address::local( parcelLow, { 2500, 0, 0 } );
		const auto plan =
			Variation::at( resources::Factors::Canal.uuid, StaticTile::source.data.seed, seat.owner, seat.key )
				.part( 0x514c414e );
		const bool chain = water.right == City::block || water.left == 0;
		const bool head = water.left > 0.f && water.right == City::block;
		const float lane = 2500.f + ( plan.unit( 1 ) - .5f ) * 75.f;
		const float half = 247.f + plan.unit( 2 ) * 63.f;
		const unsigned offset = plan.pick( 3, 4 );
		auto office = [&]( unsigned side, Plot plot ) {
			const unsigned type = side ? ( offset + 1 + plan.pick( 6, 3 ) ) % 4 : offset;
			const auto& resource = resources::BondStore::all[type];
			const auto& data = resource.data;
			const auto site = Variation::at( resource.uuid, StaticTile::source.data.seed, seat.owner, seat.key )
								  .part( side + 1 );
			const unsigned floors = data.floors + ( chain ? site.pick( 8, 2 ) : 0 );
			const unsigned bays = 4 + site.pick( 10, 2 );
			const float rise = 62.f + site.unit( 14 ) * 92.f;
			const Elevation lift{ site,
								  bays,
								  floors,
								  1 + site.pick( 11, bays - 2 ),
								  ground + floors * data.liftCm,
								  rise,
								  site.pick( 12, 3 ) == 0 };
			return Store{ &resource, plot, lift, Upkeep::existing( site ) };
		};
		const Plot west{ 713 + plan.unit( 7 ) * 125, lane - half, 904, 1241 + plan.unit( 8 ) * 41 };
		const Plot east{ lane + half, 4320 + plan.unit( 9 ) * 107, 664 + plan.unit( 10 ) * 147,
						 1358 + plan.unit( 11 ) * 96 };
		const bool closed = head || plan.pick( 13, 5 ) < ( chain ? 3u : 1u );
		const bool upper = head || plan.pick( 14, 4 ) == 0;
		return { { office( 0, west ), office( 1, east ) }, closed, upper };
	}
};
} // namespace orra::environment
