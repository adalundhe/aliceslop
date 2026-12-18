#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Resources/Generated/Atlas.hpp"
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace orra {

// One metre in world XY. Stacked galleries and ducts retain independent Z
// intervals. Parcel pages amortise IO and uploads without changing the key.
struct StaticTile {
	int x, y;
	static constexpr auto& source = resources::Atlas::SaintOrra;
	static constexpr int halfWidth = source.data.halfWidthMetres, halfDepth = source.data.halfDepthMetres;
	static constexpr int centimetres = 100;
	static_assert( halfWidth > 0 && halfDepth > 0 && 4ull * halfWidth * halfDepth <= UINT32_MAX );
	static StaticTile at( V2 worldCm ) {
		const auto axis = []( float cm ) {
			const double v = std::floor( double( cm ) / centimetres );
			if ( !( v >= std::numeric_limits<int>::min() && v <= std::numeric_limits<int>::max() ) )
				throw std::invalid_argument( "Unrepresentable static tile" );
			return int( v );
		};
		return { axis( worldCm.x ), axis( worldCm.y ) };
	}
	bool operator==( const StaticTile& ) const = default;
	V2 lowCm() const { return { float( x ) * centimetres, float( y ) * centimetres }; }
	V2 highCm() const { return lowCm() + float( centimetres ); }
	constexpr bool inside() const {
		return x >= -halfWidth && x < halfWidth && y >= -halfDepth && y < halfDepth;
	}
	constexpr uint32_t index() const {
		if ( !inside() )
			throw std::out_of_range( "Outside the static city" );
		return uint32_t( ( y + halfDepth ) * ( 2 * halfWidth ) + ( x + halfWidth ) );
	}
	static constexpr StaticTile fromIndex( uint32_t index ) {
		constexpr uint32_t width = 2 * halfWidth;
		if ( index >= width * 2 * halfDepth )
			throw std::out_of_range( "Static city tile ID" );
		return { int( index % width ) - halfWidth, int( index / width ) - halfDepth };
	}
};
static_assert( sizeof( StaticTile ) == 8 );
} // namespace orra
