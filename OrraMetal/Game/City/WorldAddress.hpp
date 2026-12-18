#pragma once
#include "Game/City/StaticTile.hpp"
#include <cmath>
#include <stdexcept>

namespace orra::environment {
// The authoring parcel owns the object even when its eaves, foliage or
// base cross a tile boundary. Keys are independent of render residency.
struct Address {
	uint64_t owner, key;
	static Address local( V3 parcelCm, V3 anchorCm, unsigned slot = 0 ) {
		auto mm = []( float cm ) -> uint64_t {
			const double q = std::round( double( cm ) * 10. );
			if ( !( q >= -524288. && q < 524288. ) )
				throw std::out_of_range( "Local environment anchor in mm" );
			return uint64_t( q + 524288. );
		};
		auto cell = []( float cm ) -> uint32_t {
			constexpr int span = 100 * StaticTile::source.data.parcelMetres;
			const double v = double( cm ) / span;
			if ( !( v >= -2147483648. && v <= 2147483647. ) || v != std::floor( v ) )
				throw std::invalid_argument( "Unaligned authoring parcel" );
			return uint32_t( int32_t( v ) );
		};
		if ( slot >= 15 )
			throw std::out_of_range( "Attachment slot" );
		return { ( uint64_t( cell( parcelCm.x ) ) << 32 ) | cell( parcelCm.y ),
				 ( mm( anchorCm.x ) << 44 ) | ( mm( anchorCm.y ) << 24 ) | ( mm( anchorCm.z ) << 4 ) |
					 ( slot + 1 ) };
	}
	bool operator==( const Address& ) const = default;
};
} // namespace orra::environment
