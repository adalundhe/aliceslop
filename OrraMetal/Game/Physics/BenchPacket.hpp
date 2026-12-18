#pragma once
#include "Game/Physics/BenchDirectory.h"
#include <span>
#include <stdexcept>
#include <cmath>
#include <cstddef>
#include <array>
#include <utility>

namespace orra::physics::bench_skin {
inline constexpr size_t capacity = size_t( packedWords( maxParcels() ) );
template <class Source> size_t pack( const Source& source, std::span<V4> out, V3 renderOriginCm ) {
	if ( !std::isfinite( renderOriginCm.x ) || !std::isfinite( renderOriginCm.y ) ||
		 !std::isfinite( renderOriginCm.z ) )
		throw std::invalid_argument( "Non-finite interceptor origin" );
	std::array<std::pair<int, int>, maxParcels()> addresses;
	int count = 0;
	source.forEachPage( [&]( int x, int y ) {
		if ( count >= maxParcels() )
			throw std::length_error( "Interceptor packet exceeds resident reaches" );
		if ( double( float( x ) ) != x || double( float( y ) ) != y )
			throw std::out_of_range( "Imprecise survey address" );
		const std::pair key{ x, y };
		for ( int i = 0; i < count; ++i )
			if ( addresses[i] == key )
				throw std::logic_error( "Repeated interceptor parcel" );
		addresses[count++] = key;
	} );
	const auto used = size_t( packedWords( count ) );
	if ( out.size() < used )
		throw std::length_error( "Incomplete interceptor upload" );
	// Commit the directory once, after its complete payload exists. A
	// failed writer must not expose stale wet entries at the new origin.
	out[0] = V4{};
	for ( int i = 0; i < count; ++i ) {
		const auto [x, y] = addresses[i];
		const auto slot = out.subspan( payload( count, i ), wordsPerPage() );
		if ( source.pack( x, y, slot ) != slot.size() )
			throw std::logic_error( "Missing interceptor payload" );
		out[headerWords() + i] = { float( x ), float( y ), float( double( x ) * parcelCm() - renderOriginCm.x ),
								   float( double( y ) * parcelCm() - renderOriginCm.y ) };
	}
	out[0] = simd_make_float4( float( count ), renderOriginCm.x, renderOriginCm.y, renderOriginCm.z );
	return used;
}
} // namespace orra::physics::bench_skin
