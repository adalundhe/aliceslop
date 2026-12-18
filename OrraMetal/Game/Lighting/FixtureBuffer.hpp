#pragma once
#include "Game/Lighting/LightRoles.hpp"
#include "Game/Lighting/FixturePalette.hpp"

namespace orra::fixture {
inline std::vector<uint8_t> encode( const Palette& table, std::span<const V4> local,
									std::span<const Placement> positions ) {
	if ( positions.size() != table.count() )
		throw std::invalid_argument( "Incomplete beam orientation table" );
	auto values = table.attach( local );
	if ( positions.empty() )
		return values;
	const size_t start = ( values.size() + 15 ) & ~size_t( 15 );
	values.resize( start + positions.size() * sizeof( V4 ) );
	for ( size_t i = 0; i < positions.size(); ++i ) {
		const V4 axis = direction( positions[i] );
		std::memcpy( values.data() + start + i * sizeof( V4 ), &axis, sizeof( V4 ) );
	}
	return values;
}

inline void select( LocalShadows& maps, const Palette& table, std::span<const Placement> positions ) {
	if ( positions.size() != table.count() )
		throw std::invalid_argument( "Incomplete selected fixture records" );
	maps.fixtureCount = table.count();
	for ( size_t i = 0; i < 6u; ++i ) {
		const unsigned slot = maps.lampIDs[i];
		maps.optics[i] = maps.fixtureCount ? table.at( slot ) : V4{};
		maps.beam[i] = maps.fixtureCount ? direction( positions[slot] ) : V4{};
	}
}
} // namespace orra::fixture
