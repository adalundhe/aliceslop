#pragma once
#include "Game/City/City.hpp"
#include "Game/City/WorldAddress.hpp"
#include "Resources/Generated/Fittings.hpp"
#include <optional>

namespace orra::environment {

// Each approach owns a service bay in the first 560 cm of street. The
// room behind a coal plate, a public bench mark and a collector access
// have different addresses and clear spans. Their casting family is shared.
struct StreetIron {
	enum class Use { Meridian, Collector, Cellar };
	V3 centre;
	float scale;
	Use use;
	static constexpr float frame = 20.5f, lid = 17.75f, surround = 28.f;
	static std::optional<StreetIron> seat( int x, int y ) {
		auto frontage = City::landUse( x, y );
		const V3 page{ x * City::block, y * City::block, 0 };
		const auto place = Address::local( page, V3{}, 9 );
		const auto source = Variation::at( resources::Fittings::OperculumNear.uuid,
										   StaticTile::source.data.seed, place.owner, place.key );
		// At a church crossing point the longest leaves along the axes of
		// the street. Keep the granite 54 cm or more clear of the channel.
		if ( frontage == City::Use::Chapel ) {
			return StreetIron{
				V3{ 172.f + float( source.pick( 1, 93 ) ), 172.f + float( source.pick( 2, 88 ) ), 0.f }, 1.5f,
				Use::Meridian };
		}
		// The collector runs along x=3660 cm. The access seat stays over
		// its eastern inspection walk, 151 cm from the conduit centre.
		if ( source.pick( 3, 7 ) == 0 && frontage != City::Use::Landmark ) {
			return StreetIron{ V3{ 3811, 116.f + float( source.pick( 4, 168 ) ), 0.f }, 1.5f, Use::Collector };
		}
		// Domestic coal hatches are embedded on the building side of the
		// gutter, away from lamp shoes, stair returns and the road itself.
		if ( frontage == City::Use::Terrace && source.pick( 5, 5 ) == 0 ) {
			return StreetIron{
				V3{ 1660.f + float( source.pick( 6, 172 ) ), 440.f + float( source.pick( 7, 55 ) ), 0.f }, 1.f,
				Use::Cellar };
		}
		return {};
	}
};
} // namespace orra::environment
