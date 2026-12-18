#pragma once
#include "Game/City/City.hpp"
#include "Game/Physics/Matter.hpp"
#include <stdexcept>
namespace orra::physics {
// Raw ordinals are indices into a parcel's published boundary span.
// Cache slots, render LOD order and the observing origin never enter a key.
inline uint64_t boundaryPage( const City::Parcel& parcel ) {
	constexpr int size = City::source.data.parcelMetres;
	constexpr int dx = StaticTile::halfWidth / size, dy = StaticTile::halfDepth / size;
	static_assert( dx * size == StaticTile::halfWidth && dy * size == StaticTile::halfDepth &&
				   4ull * dx * dy < ( 1ull << 28 ) );
	if ( parcel.x < -dx || parcel.x >= dx || parcel.y < -dy || parcel.y >= dy )
		throw std::out_of_range( "Boundary outside atlas" );
	const auto address = uint64_t( ( parcel.y + dy ) * ( 2 * dx ) + parcel.x + dx );
	return ( 1ull << 60 ) | ( address << 32 );
}
inline uint64_t boundaryId( const City::Parcel& parcel, uint32_t raw ) {
	if ( raw >= 0x7fffffffu )
		throw std::length_error( "Boundary ordinal in hydraulic range" );
	return boundaryPage( parcel ) | ( uint64_t( raw ) + 1 );
}
inline uint64_t liquidId( const City& city, const City::Parcel& parcel, uint32_t raw ) {
	const auto boundaries = city.boundaries( parcel );
	if ( raw >= boundaries.size() || boundaries[raw].matter != City::Matter::Water )
		throw std::invalid_argument( "Expected a liquid boundary" );
	if ( raw >= 0x7fffffffU )
		throw std::length_error( "Water ordinal out of range" );
	const uint32_t ordinal =
		1 + uint32_t( std::count_if( boundaries.begin(), boundaries.begin() + raw,
									 []( const auto& a ) { return a.matter == City::Matter::Water; } ) );
	return boundaryPage( parcel ) | ( 1ull << 31 ) | ordinal;
}
inline V3 boundaryCentre( const City::Parcel& parcel, const City::Boundary& b, V3 originCm = {} ) {
	return b.centre + ( V3{ parcel.x * City::block, parcel.y * City::block, 0 } - originCm );
}
inline Material boundaryMaterial( City::Matter matter ) {
	switch ( matter ) {
		case City::Matter::Iron:
			return Material::Iron;
		case City::Matter::Wood:
			return Material::Wood;
		case City::Matter::Glass:
			return Material::Glass;
		case City::Matter::Stone:
			return Material::Limestone;
		case City::Matter::Water:
			return Material::Water;
	}
	throw std::invalid_argument( "Unknown city matter" );
}
inline Collider boundaryCollider( const City::Parcel& parcel, uint32_t raw, const City::Boundary& b,
								  V3 originCm = {} ) {
	const Material m = boundaryMaterial( b.matter );
	if ( m == Material::Water )
		throw std::invalid_argument( "Use a hydraulic ordinal for water" );
	if ( !simd_all( b.half > .004f ) )
		throw std::invalid_argument( "Degenerate solid boundary" );
	const auto& f = substance( m );
	return { boundaryId( parcel, raw ),
			 { Geometry::Box, b.half },
			 boundaryCentre( parcel, b, originCm ),
			 identity,
			 {},
			 {},
			 f.friction,
			 f.restitution,
			 m };
}
} // namespace orra::physics
