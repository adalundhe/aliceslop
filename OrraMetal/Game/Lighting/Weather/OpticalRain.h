#pragma once
#ifdef __METAL_VERSION__
namespace precipitation {
#else
#include "Game/Runtime/Shared.h"
#include "Resources/Generated/FieldRange.hpp"
namespace orra::precipitation {
// The staging page and the optical primitive must have the same support.
// Make a change to the authored shell layout fail at build time.
static_assert( resources::FieldRange::Near.data.outerM == 5.f &&
			   resources::FieldRange::Near.data.fadeM == 1.2f &&
			   resources::FieldRange::Street.data.outerM == 17.f &&
			   resources::FieldRange::Street.data.fadeM == 4.f &&
			   resources::FieldRange::Distance.data.outerM == 58.f &&
			   resources::FieldRange::Distance.data.fadeM == 12.f );
#endif
// Primitive of smoothstep(lo,lo+width,x), with its origin at the pupil.
// Its derivative is the incoming neighbouring shell's particle weight.
inline float incoming( float m, float lo, float width ) {
	const float u = m - lo;
	if ( u <= 0.f )
		return 0.f;
	if ( u >= width )
		return u - .5f * width;
	const float t = u / width;
	return u * t * t * ( 1.f - .5f * t );
}
// Return mean extinction in inverse cm. No virtual shell is centred on
// a reflection hit. Only the primary ray has individually resolved rain.
inline float extinction( V4 bands, float cm, bool primary ) {
	if ( !primary )
		return .01f * bands.w;
	if ( cm <= 500.f )
		return .01f * bands.x;
	const float m = .01f * cm;
	const float a = incoming( m, 5.f, 1.2f ), b = incoming( m, 17.f, 4.f ), c = incoming( m, 58.f, 12.f );
	return ( ( m - a ) * bands.x + ( a - b ) * bands.y + ( b - c ) * bands.z + c * bands.w ) / cm;
}
}
