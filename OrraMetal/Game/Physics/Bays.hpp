#pragma once
#include "Game/Physics/WaterStock.hpp"
#include <cstddef>
#include <vector>

namespace orra::physics::water {
// Extra accounts are present only for disjoint hydraulic components
// within one chart. The aperture owns the true face connectivity.
struct Bays {
	struct Bay {
		Stored held{};
		double areaM2{}, exposedM2{};
		double rainDepthM{}, supportM2{}, receiptM{};
		int next = -1, skySite = -1, impactSite = -1;
		double freeM3( double d, double extra ) const {
			const double free = held.volume() < .5 * d * areaM2
									? ( d + extra ) * areaM2 - std::max( held.volume(), 0. )
									: extra * areaM2 - held.departureM3;
			return std::max( 0., free - std::max( held.solidM3, 0. ) );
		}
	};
	std::vector<Bay> open;
	std::vector<uint16_t> owner;
	bool split() const { return !open.empty(); }
	Bay& of( int j ) { return open[owner[j]]; }
	const Bay& of( int j ) const { return open[owner[j]]; }
	// A cell may be closed and thus have no owner. All callers first
	// check the cell's actual open area. Only a changed wall allocates.
	template <class Page> void bind( const Page* page ) {
		open.clear();
		owner.clear();
		if ( !page || page->poolFirst.size() < 2 )
			return;
		open.resize( page->poolFirst.size() );
		owner.resize( page->cells.size(), Page::none );
		for ( size_t i = 0; i < open.size(); ++i )
			for ( auto j = page->poolFirst[i]; j != Page::none; j = page->cells[j].next )
				owner[j] = uint16_t( i );
	}
	void add( int j, double quantityM3, double lostSolidM3 = 0. ) {
		if ( !split() )
			return;
		auto& held = of( j ).held;
		held.add( quantityM3 );
		held.solidM3 -= lostSolidM3;
	}
};
} // namespace orra::physics::water
