#pragma once
#include "Game/Graphs/Generated/LeafYear.hpp"
#include "Resources/Generated/Phenology.hpp"
#include "Engine/Core/Resource.hpp"
#include "Game/Core/EngineBindings.hpp"

namespace orra::planting {
using Date = Resource<resources::Phenology::Data>;
inline constexpr const Date& story = resources::Phenology::Estuary;
static_assert(
	[] {
		for ( const auto& date : resources::Phenology::all )
			if ( date.data.dayOfYear < 1 || date.data.dayOfYear > 365 )
				return false;
		return true;
	}(),
	"Planting day is one-based in a common year" );

// One planting date for all page builds, skyline and moving shoots.
// The site's persistent head start is independent of LOD and weather.
inline graph::LeafYear::Outputs season( const Variation& site, const Date& date = story ) {
	return graph::LeafYear::evaluate( { float( date.data.dayOfYear ), 14 * site.unit( 0x425544 ) - 7 } );
}

// Low winter turnover leaves both older, partly lodged grass blades
// and new upright ones. The sheltered broad evergreen mats stay up.
inline float lift( const graph::LeafYear::Outputs& s, uint32_t blade, bool broad ) {
	const float settled = .26f + .069f * float( ( blade >> 12 ) % 10 );
	return broad ? 1.f : 1.f - settled * ( 1 - s.grassLift );
}
} // namespace orra::planting
