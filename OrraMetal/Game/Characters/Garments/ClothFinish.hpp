#pragma once
#include "Resources/Generated/ClothFinish.hpp"
#include "Game/City/VariationEffects.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <span>
#include <stdexcept>
#include <zlib.h>

namespace orra::sewing {
using Finish = resources::ClothFinish::Data;
inline uint32_t dimensions( const Finish& finish ) {
	// SF01 records only the physical dimensions used by Blender. Changes to
	// the abrasion limits are evaluated at placement without rebaking.
	static_assert( std::endian::native == std::endian::little && sizeof( float ) == 4 );
	const float mm[] = { finish.pressMm, finish.cordMm, finish.looseMm };
	return uint32_t( crc32( 0, reinterpret_cast<const Bytef*>( mm ), sizeof( mm ) ) );
}

struct Surface {
	unsigned corners = 0, channels = 0;
};
struct Placed {
	Variation key;
	float exposure;
	bool tape;
};
using Fabric = Instance<Finish, Surface, Placed>;

inline Fabric place( const Registry& world, Entity owner, const Resource<Finish>& source, uint64_t cut,
					 bool tape ) {
	const auto request = variationFor( owner, source.uuid, cut ).run( { world, {} } );
	if ( !request )
		throw std::invalid_argument( "Missing textile placement or stale entity" );
	const auto key = request.value();
	const auto& p = source.data;
	if ( !( p.wearMin > 0 && p.wearMin <= p.wearMax && p.wearMax <= 2 && p.cordMm > 0 && p.cordMm < p.looseMm &&
			p.looseMm < p.pressMm && p.pressMm < 30 ) )
		throw std::invalid_argument( "Invalid cloth finish" );
	const float wear = p.wearMin + ( p.wearMax - p.wearMin ) * key.unit( 0x77656172 );
	return Fabric{ &source, {}, { key, wear, tape } };
}

// 6+6+5+5 bits plus the original lace flag and the silk tape routing bit.
// All 24 bits survive a float32 round trip. Unpack at the vertex, before
// interpolation, with no change to seam splits, tilt, colour or strain.
inline float pack( Fabric& item, const uint8_t* p, bool lace ) {
	const unsigned seat = ( 63u * p[0] + 127u ) / 255u;
	const unsigned ridge = ( 63u * p[1] + 127u ) / 255u;
	const unsigned cord = ( 31u * p[2] + 127u ) / 255u;
	const unsigned rub = unsigned( std::min( 31.f, .5f + p[3] * ( 31.f / 255.f ) * item.variant.exposure ) );
	++item.state.corners;
	const unsigned word = seat | ( ridge << 6 ) | ( cord << 12 ) | ( rub << 17 );
	item.state.channels |= word;
	return float( word | ( unsigned( lace ) << 22 ) | ( unsigned( item.variant.tape ) << 23 ) );
}
} // namespace orra::sewing
