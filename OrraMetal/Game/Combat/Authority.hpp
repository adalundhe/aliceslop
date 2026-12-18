#pragma once
#include "Game/Combat/CombatSample.hpp"
#include "Game/Characters/Nell/NellParts.hpp"

namespace orra::combat {
// Snapshot of the same disabled sites used by the receiving skin. A
// damaged piece may still occupy its socket and take passive contact.
struct Authority {
	uint32_t unavailable = 0;
	constexpr bool usable( unsigned site ) const {
		static_assert( anatomy::Count <= 32 );
		return anatomy::carried( site ) && !( unavailable & ( 1u << site ) );
	}
	// Same side bits as Sample::guard, independent of the held buttons.
	static constexpr uint8_t both = 3;
	static constexpr uint8_t presented( Command move ) {
		return move == Command::Return		 ? both
			   : move == Command::HighReturn ? 1
			   : move == Command::SideReturn ? 2
											 : 0;
	}
	constexpr bool covers( uint8_t sides, unsigned site ) const {
		return usable( site ) && ( sides & ( 1u << anatomy::armSide( site ) ) );
	}
	constexpr bool permits( Command move ) const {
		if ( directed( move ) )
			return usable( anatomy::Carried );
		const auto sides = presented( move );
		return covers( sides, anatomy::CuffL ) || covers( sides, anatomy::CuffR ) ||
			   covers( sides, anatomy::Carried );
	}
};
} // namespace orra::combat
