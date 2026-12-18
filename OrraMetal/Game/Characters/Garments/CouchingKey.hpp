#pragma once
#include "Game/Characters/Nell/NellCouching.hpp"
#include <bit>
#include <zlib.h>

namespace orra::nellCouching {
// NCT4. Order by source panel then triangle corner, never by the mutable
// UV / normal split count. Wear and placement cannot change this key.
inline uint32_t fingerprint( const Mesh& mesh ) {
	static_assert( std::endian::native == std::endian::little );
	const auto& profile = resources::Couching::Night;
	uint32_t key = crc32( 0, reinterpret_cast<const Bytef*>( "NCT4" ), 4 );
	auto add = [&]( const auto& value ) {
		key = crc32( key, reinterpret_cast<const Bytef*>( &value ), sizeof( value ) );
	};
	static_assert( sizeof( profile.data ) == 11 * 4 && sizeof( profile.uuid ) == 16 );
	add( profile.uuid );
	add( profile.data );
	std::vector<std::array<float, 3>> points;
	panels( mesh, [&]( Panel cut ) {
		points.clear();
		for ( auto id : cut.thread ) {
			const auto p = mesh.vertices[id].p;
			points.push_back( { p.x, p.y, p.z } );
		}
		key = crc32( key, reinterpret_cast<const Bytef*>( points.data() ),
					 unsigned( points.size() * sizeof( points[0] ) ) );
	} );
	nellGilt::visit( mesh, [&]( nellGilt::Span, nellGilt::Span sites ) {
		points.clear();
		for ( auto id : sites ) {
			const auto p = mesh.vertices[id].p;
			points.push_back( { p.x, p.y, p.z } );
		}
		key = crc32( key, reinterpret_cast<const Bytef*>( points.data() ),
					 unsigned( points.size() * sizeof( points[0] ) ) );
	} );
	return key;
}
inline uint32_t finishKey( uint32_t dimensions, uint32_t cut, const Mesh& mesh ) {
	dimensions = crc32( dimensions, reinterpret_cast<const Bytef*>( &cut ), sizeof( cut ) );
	auto key = fingerprint( mesh );
	return crc32( dimensions, reinterpret_cast<const Bytef*>( &key ), sizeof( key ) );
}
} // namespace orra::nellCouching
