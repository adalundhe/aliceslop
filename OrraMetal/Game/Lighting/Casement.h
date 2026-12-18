#pragma once
// Glass boundaries are transcribed from Terrace.inl. The artist's code,
// fractional coordinates and both dimensions in cm are exact at the
// vertices. No world-coordinate hash, visibility order or camera state.
#ifdef __METAL_VERSION__
namespace casement {
#else
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace orra::casement {
using std::abs;
using std::floor;
using std::max;
using std::min;
inline float measurements( float widthCm, float springCm, unsigned pattern ) {
	if ( !( widthCm >= 1.f && widthCm < 255.5f && springCm >= 1.f && springCm < 255.5f && pattern < 256u ) )
		throw std::invalid_argument( "Unrepresentable casement dimensions" );
	return float( unsigned( widthCm + .5f ) | ( unsigned( springCm + .5f ) << 8 ) | ( pattern << 16 ) );
}
#endif
struct Opening {
	unsigned family, level, pattern;
	float width, spring, height, transom;
};
inline Opening decode( unsigned code, float packed, bool glowing ) {
	const unsigned t = unsigned( packed ), family = ( code - 1u ) & 3u, level = ( code - 1u ) >> 2u;
	const float w = float( t & 255u ), h = float( ( t >> 8u ) & 255u );
	const float head = h + w * ( level == 2u && glowing ? .5f : .75f );
	const float k = family == 0u ? .43f : family == 1u ? .35f : family == 2u ? .57f : .78f;
	return { family, level, t >> 16u, w, h, head, k * h };
}
// Analytic box integral of a bar, clipped at both edges. For a very
// wide footprint, total energy follows projected width, not sample count.
inline float interval( float x, float footprint, float a, float b ) {
	const float width = max( .0001f, footprint );
	const float left = max( a, x - .5f * width );
	const float right = min( b, x + .5f * width );
	return min( 1.f, max( 0.f, right - left ) / width );
}
inline float bar( float x, float w, float centre ) {
	return interval( x, w, centre - 3.f, centre + 3.f );
}
inline float joinery( Opening pane, float x, float y, float dx, float dy ) {
	// The nearer levels have real frames. Restore only missing members.
	if ( pane.level == 0u )
		return 0.f;
	const bool full = pane.level > 1u;
	const bool fork = pane.family == 3u;
	const bool pair = pane.family == 1u || pane.family == 2u;
	const float crossbar = ( full || pair ) ? bar( y, dy, pane.transom ) : 0.f;
	float uprights = 0.f;
	if ( fork || ( full && pair ) ) {
		const float split = .5f * pane.width * ( fork ? .46f : ( pane.family == 1u ? 1.f / 3.f : .53f ) );
		uprights = min( 1.f, bar( x, dx, -split ) + bar( x, dx, split ) );
		if ( fork ) {
			const float top = interval( y, dy, pane.transom, pane.height );
			uprights = top * uprights + ( 1.f - top ) * ( full ? bar( x, dx, 0.f ) : 0.f );
		}
	} else if ( full )
		uprights = bar( x, dx, 0.f );
	return crossbar + ( 1.f - crossbar ) * uprights;
}
// Seconds of simulated time never select a tenancy or a textile. The
// folds are filtered by the exact integral of a periodic rectangular train.
inline float stripeArea( float phase, float fill ) {
	const float step = floor( phase );
	return step * fill + min( phase - step, fill );
}
inline float stripes( float phase, float width, float fill ) {
	if ( width >= 16.f )
		return fill;
	const float w = max( .001f, width );
	return min( 1.f,
				max( 0.f, ( stripeArea( phase + .5f * w, fill ) - stripeArea( phase - .5f * w, fill ) ) / w ) );
}

// Unit interior emission, sky return from the room, inner jamb and frame.
// The same profile is integrated for the bounce solver and evaluated for
// the view and for the secondary ray. Slopes follow the exterior UV chart.
struct Response {
	float lamp, window, jamb, frame, depthCm;
};
inline float unitFraction( float x ) {
	return min( 1.f, max( 0.f, x ) );
}
inline float fade( float x ) {
	float t = unitFraction( x );
	return t * t * ( 3.f - 2.f * t );
}
inline Response through( Opening s, float u, float v, float dx, float dy, float sx, float sy ) {
	const float x = ( u - .5f ) * s.width, y = v * s.height;
	dx = min( max( dx, .002f ), 4.f * s.width );
	dy = min( max( dy, .002f ), 4.f * s.height );
	const float frame = joinery( s, x, y, dx, dy );
	const float reveal = min( 31.f, .184f * s.width );
	const float ox = x + reveal * sx, oy = y + reveal * sy;
	const float roof = s.height - abs( ox ) * ( .55f / .73f );
	const float open = interval( ox, dx, -.5f * s.width, .5f * s.width ) * interval( oy, dy, 0.f, roof );
	const float clear = ( 1.f - frame ) * open;
	const float jamb = 1.f - frame - clear;
	if ( clear <= 0.f ) {
		const float jambDepth = ( jamb > 0.f ) ? ( .5f * reveal * jamb / max( jamb + frame, 1e-4f ) ) : 0.f;
		return { .066f * jamb, 0.f, jamb, frame, jambDepth };
	}

	// Intersect the finite recess. Distance to the second-closest wall
	// measures occlusion at cornices and around the skirting.
	const float depth = 177.f + 17.f * float( ( s.pattern >> 5 ) & 7u );
	const float sill = 51.f + 11.f * float( ( s.pattern >> 3 ) & 3u );
	const float halfRoom = .5f * s.width + 62.f;
	const float high = s.height + 28.f;
	const float tx = abs( ( sx < 0.f ? -halfRoom : halfRoom ) - x ) / max( abs( sx ), .0001f );
	const float ty = abs( ( sy < 0.f ? -sill : high ) - y ) / max( abs( sy ), .0001f );
	const float hit = min( tx, ty ), t = min( depth, hit );
	const float cx = max( 0.f, halfRoom - abs( x + t * sx ) );
	const float h = y + t * sy, cy = max( 0.f, min( h + sill, high - h ) );
	const float seam = max( min( cx, cy ), min( depth - t, max( cx, cy ) ) );
	const float ledge = interval( h, dy, 69.f - sill, 74.f - sill );
	const float lower = 1.f - fade( .5f + .5f * ( h + sill - 70.f ) / dy );
	const float relief = ( 1.f - .46f * lower ) * ( 1.f - .61f * ledge );
	const float wall = ( .42f + .58f * unitFraction( ( h + sill ) / ( s.height + sill ) ) ) *
					   ( .58f + .42f * fade( seam * .05f ) ) * relief *
					   ( 1.f - .44f * unitFraction( ( depth - hit ) * .06f + .5f ) );

	// The drape hangs inside the lintel. A fixed opening key determines
	// the gathering and the lay of the cloth at every level of detail.
	const float bias = float( s.pattern & 7u ) / 7.f;
	const float mx = x + ( reveal + 13.f ) * sx, my = y + ( reveal + 13.f ) * sy;
	const float fx = dx * ( 1.f + .17f * abs( sx ) ), fy = dy * ( 1.f + .17f * abs( sy ) );
	const float opening = ( .055f + .42f * bias ) * s.width;
	const float off = ( float( ( s.pattern >> 3u ) & 3u ) - 1.5f ) * .0625f * s.width;
	const float span = opening * ( 1.f - .24f * fade( ( my / s.height - .24f ) / .62f ) );
	const float gauze = 1.f - interval( mx - off, fx, -span, span );
	const float crease = stripes( ( mx + .055f * my ) / 13.f, ( fx + .055f * fy ) / 13.f, .29f );
	const float hem = interval( my, fy, 6.f, 9.f );
	const float drape = ( .59f - .22f * crease - .21f * hem ) * ( .58f + .42f * unitFraction( my / s.height ) );
	const float fill = ( .38f + .52f * unitFraction( v ) ) * ( .29f + .71f * gauze );
	const float roomDepth = ( reveal + 13.f ) * gauze + t * ( 1.f - gauze );
	const float effDepth = clear * roomDepth + .5f * reveal * jamb;
	return { clear * ( wall + gauze * ( drape - wall ) ) + .066f * jamb, clear * fill, jamb, frame, effDepth };
}
} // namespace casement
