#pragma once
#ifndef __METAL_VERSION__
#include "Game/Runtime/Shared.h"
#include <stdexcept>
#include <vector>
namespace orra {
#endif
// One or two supports on the original material, sampled after
// stitching and contact. The frame does not read from the refined region.
struct ReliefMount {
	unsigned a, b, c;
	unsigned base;
	V4 place; // barycentrics u, v, signed relief (cm), adjoining record or zero
	V4 grain; // local material normal and adjoining frame weight
};
static_assert( sizeof( ReliefMount ) == 48 );
#ifndef __METAL_VERSION__
// One independent position per principal. Adjoining records contribute a
// second frame on the backing without creating vertices or cycles. The
// sequential addresses permit a single streaming validation before upload.
struct ReliefSet {
	std::vector<ReliefMount> principal, adjoining;
	void validate( size_t count ) const {
		if ( principal.size() + adjoining.size() >= ( 1u << 24 ) )
			throw std::runtime_error( "Relief addresses exceed exact Metal indexing" );
		auto check = [count]( const ReliefMount& q ) {
			if ( q.base != count || q.a >= count || q.b >= count || q.c >= count || q.a == q.b || q.b == q.c ||
				 q.c == q.a )
				throw std::runtime_error( "Foreign or collapsed ornament support" );
		};
		size_t seen = 0;
		for ( const auto& q : principal ) {
			check( q );
			if ( q.place.w == 0.f && q.grain.w == 0.f )
				continue;
			if ( seen >= adjoining.size() || q.place.w != float( principal.size() + seen ) ||
				 !( q.grain.w > 0.f && q.grain.w < 1.f ) )
				throw std::runtime_error( "Broken neighbouring thread support" );
			const auto& r = adjoining[seen++];
			check( r );
			if ( r.place.w != 0.f || r.grain.w != 0.f || q.b != r.a )
				throw std::runtime_error( "Discontinuous thread binding" );
		}
		if ( seen != adjoining.size() )
			throw std::runtime_error( "Unbound thread support" );
	}
};
#endif

// A round drop presses into a gathered textile. x is the displacement along
// the seam normal, y its derivative along that axis and z twice the slope
// in squared radial distance. The fitted coordinates are centimetres.
// A hard projection puts both walls of a yarn on one paraboloid. Here a
// compliant layer starts carrying the load progressively. Under deep
// compression its remaining thickness approaches zero from above.
inline V4 trimIndent( float height, float radiusSquared ) {
	constexpr float bed = 1.25f, rate = .49f, dome = .39f;
	constexpr float core = 1.f, end = 2.30f * 2.30f;
	const float x = height + 1.03f - dome * radiusSquared;
	if ( x <= -bed || radiusSquared >= end )
		return V4{ 0, 0, 0, 0 };
	const float u = radiusSquared < core ? 0.f : ( radiusSquared - core ) / ( end - core );
	const float mask = 1.f - u * u * ( 3.f - 2.f * u );
	const float dm = -6.f * u * ( 1.f - u ) / ( end - core );
	constexpr float pad = .5f * bed * rate;
	// The lower tangent to the compression curve leaves .04 cm at
	// the start of the rational tail. Both joins are C1.
	constexpr float rem = .04f, knee = ( pad - rem ) / ( 1.f - rate );
	float depth = x * rate + pad;
	float slope = rate;
	if ( x < 0.f ) {
		slope = ( x + bed ) * ( rate / bed );
		depth = .5f * ( x + bed ) * slope;
	} else if ( x > knee ) {
		const float scale = rem / ( rem + ( 1.f - rate ) * ( x - knee ) );
		slope = 1.f - ( 1.f - rate ) * scale * scale;
		// Residual clearance is positive at the join. With this sign
		// both depth and its first derivative match the linear piece.
		depth = x + rem * scale;
	}
	return V4{ depth * mask, slope * mask, 2.f * ( dm * depth - dome * mask * slope ), 0.f };
}
#ifndef __METAL_VERSION__
} // namespace orra
#endif
