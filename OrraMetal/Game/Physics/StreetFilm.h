#pragma once
#ifdef __METAL_VERSION__
namespace street_film {
using Position = float3;
using Pair = float2;
using Record = float4;
#else
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
namespace orra::physics::street_film {
using Position = V3;
using Pair = V2;
using Record = V4;
using std::abs;
using std::floor;
using std::max;
using std::min;
#endif
inline constexpr int exchangeHz() {
	return 15;
}
inline constexpr int width() {
	return 156;
}
inline constexpr float spacingCm() {
	return 50.f;
}
inline constexpr float contactToleranceCm() {
	return 3.f;
}
struct Address {
	int x, y;
	Pair offset;
	Pair relativeCm;
};
// Subtract the signed grid origin before dividing. Adding half the
// page in centimetres first can round a slightly negative coordinate
// onto the positive side of a wall or receiver edge.
inline Address cellAddress( Record header, Position p ) {
	constexpr int halfSide = width() / 2;
	constexpr float halfCm = spacingCm() * halfSide;
	const Pair relative = p.xy - ( header.xy + Pair{ halfCm, halfCm } );
	if ( !( abs( header.w ) > 0 && abs( p.z - header.z ) <= contactToleranceCm() && relative.x >= -halfCm &&
			relative.x < halfCm && relative.y >= -halfCm && relative.y < halfCm ) )
		return { -1, -1, {}, {} };
	const Pair cell = relative / spacingCm();
	const int x = int( floor( cell.x ) ), y = int( floor( cell.y ) );
	return { x + halfSide, y + halfSide,
			 ( relative - spacingCm() * Pair{ float( x ) + .5f, float( y ) + .5f } ) / spacingCm(), relative };
}
// A surveyed tile can have six subdivisions. A reciprocal multiply on
// a signed coordinate can pick different sides of a centre line in fast
// Metal and CPU math. The one-sided lee slope may be entirely different.
// Split off whole centimetres before converting the sub-centimetre part.
// 50 * 2^22 * 8 fits in int. All supported dyadic edges, including
// negative and translated ones, are exact and ownership is half-open.
struct Coordinate {
	int site;
	float delta;
};
inline Coordinate projected( float cm, int tile, int n ) {
	constexpr int units = 1 << 22;
	constexpr int span = 50 * units;
	const auto whole = int( floor( cm ) );
	const int local =
		( whole - 50 * ( tile - width() / 2 ) ) * units + int( ( cm - float( whole ) ) * float( units ) );
	const int numer = max( 0, min( span, local ) ) * n;
	const int i = min( n - 1, numer / span );
	return { i, float( numer - i * span - span / 2 ) * ( 1.f / float( span ) ) };
}
struct Sample {
	bool valid;
	float depthCm, retainedMm, wetness;
	Pair velocityMps;
	// Optical lower bound on already retained water outside the pore store.
	// Neither field is an additional source of mobile mass.
	float exposedFraction, exposedMm;
	float floorCm, levelCm, coverage, skyFraction, foam;
	float grainMm; // Unresolved hydraulic roughness. A negative value means unavailable.
	// Same liquid as the local column (temperature and composition included).
	// Older and aggregate readers identify an absent measurement with zero nu.
	float nuMm2s = 0.f, tensionOverDensityMm3s2 = 0.f;
};
inline Pair velocity( Record q ) {
	return q.x > 0 ? Pair{ q.z, q.w } : Pair{};
}
inline float boundStore( Record q, float baseMm ) {
	return q.x > 0 ? baseMm : ( q.x == 0 && q.y > 0 ? q.z : 0.f );
}
// Mark each obstructed east/north face on its lower-addressed owner.
// All values in the legal inventory range stay finite normal floats.
// A positive lane remains ordinary retained mm on unobstructed paving.
// A marked lane keeps 29 bits for the [2^-55,100] mm range. The single
// code at its floor denotes zero. Physical inventory stays in the owner.
struct Retention {
	float mm;
	unsigned blocked;
};
#ifndef __METAL_VERSION__
inline float markFaces( float mm, unsigned mask ) {
	if ( !mask )
		return mm;
	const unsigned floorBits = 72u << 23;
	const unsigned payload = max( std::bit_cast<unsigned>( mm ), floorBits ) - floorBits;
	return std::bit_cast<float>( 0x80000000u | ( mask << 29 ) | payload );
}
#endif
inline Retention retention( float lane ) {
	if ( lane >= 0 )
		return { lane, 0 };
#ifdef __METAL_VERSION__
	const unsigned bits = as_type<unsigned>( lane );
#else
	const unsigned bits = std::bit_cast<unsigned>( lane );
#endif
	const unsigned payload = bits & 0x1fffffffu;
	const unsigned nativeBits = payload ? payload + ( 72u << 23 ) : 0u;
#ifdef __METAL_VERSION__
	const float mm = as_type<float>( nativeBits );
#else
	const float mm = std::bit_cast<float>( nativeBits );
#endif
	return { mm, ( bits >> 29 ) & 3u };
}

// One quadrant of the dual grid. Bits denote open near X, near Y,
// far X and far Y faces. Use the same construction independently on
// free and held water. A zero store cannot lend area to another cell.
inline float faceWater( float c, float a, float b, float z, unsigned edges, float sx, float sy ) {
	if ( c <= 0 )
		return 0.f;
	const bool x = a > 0 && ( edges & 1u ), y = b > 0 && ( edges & 2u );
	if ( !x && !y )
		return c;
	const bool acrossX = z > 0 && ( edges & 4u ), acrossY = z > 0 && ( edges & 8u );
	if ( x && y && acrossX && acrossY ) {
		const float top = c + ( a - c ) * sx;
		const float bottom = b + ( z - b ) * sx;
		return top + ( bottom - top ) * sy;
	}
	// Isolated strips interpolate only along their open face.
	if ( !y && !acrossY )
		return c + ( a - c ) * sx;
	if ( !x && !acrossX )
		return c + ( b - c ) * sy;

	// The remaining neighbourhoods are elbows and wall ends.
	// Parameterize from the centre (0) to the cell edge (1).
	const float u = 2.f * sx, v = 2.f * sy;
	const float uu = u * u, vv = v * v;
	const float p = uu * uu * u, q = vv * vv * v;
	const float horizontal = sx * ( 1.f - q ), vertical = sy * ( 1.f - p );
	if ( !x || !y ) {
		// Leaf of a bend. At the shared corner it takes the common
		// elbow's value. Use positive weights even at a sharp gradient.
		const float w = ( x ? horizontal : vertical ) + p * q;
		return ( 1.f - w ) * c + w * ( x ? a : b );
	}

	// Elbow. The two shapes have matching open-face limits. The
	// extra term integrates to 1/36, just like p*q at the leaf.
	constexpr float balance = 14.f / 15.f;
	float h = horizontal * ( 1.f + balance * v * ( 1.f - u ) );
	float k = vertical * ( 1.f + balance * u * ( 1.f - v ) );
	// Two elbows sharing a face at the end of a divider. The
	// central pair uses identical weights. The single point at
	// the wall tip resolves to the midpoint of the open pair.
	if ( acrossX || acrossY ) {
		const float gap = 1.f - p * q;
		if ( acrossY )
			h = gap > 0 ? horizontal / gap : .5f;
		else
			k = gap > 0 ? vertical / gap : .5f;
	}
	return ( 1.f - h - k ) * c + h * a + k * b;
}

// The last header lane is zero for no page, positive for a legacy page,
// negative for a page with base capacity in the final word. Its magnitude
// is reciprocal saturation in inverse mm. The first three lanes are the
// low XY corner and street Z. Cells keep their existing addresses.
// (mobile cm, marked retained mm, vx, vy) for mobile water. Below the
// mobile threshold the final pair carries (exposed mm, zero). Negative
// depth marks unsupported ground. No world-space modulo or atlas wrap.
// Optional surveyed page trailer. The temperature and salt reservoir
// keeps its original 50 cm address. Hydraulically distinct regions
// inside that address have independent levels, exposure and momentum.
inline constexpr float surveyTag() {
	return -16511.f;
}
inline constexpr int localWords() {
	return 2;
}
inline constexpr int maximumSide() {
	return 8;
}
inline constexpr int surveyLimit() {
	return 1 + width() * width() * ( 2 + maximumSide() * maximumSide() * localWords() );
}

// At most one centre of pressure in each resolved catchment in each
// of the two most recent exchanges. These are observations of the same
// outward work the face solver receives. They do not enter the water
// inventory or apply any new source. Two laps allow an older outward
// crest to pass into a connected reach while the new one is forming.
// Addresses in the grade and material tables are unchanged.
inline constexpr int siteWords( int n ) {
	return ( n * n + 3 ) / 4;
}
inline constexpr int wakeCount( int n ) {
	return 2 * siteWords( n );
}
inline constexpr int packetLimit() {
	// Indices in the optional per-layer directory are exact floats.
	return ( 1 << 24 ) - 1;
}
inline int wakeOffset( int base, int n, int tileStart ) {
	constexpr int first = 2 * width() * width() + 1;
	return base + wakeCount( n ) * ( ( tileStart - first ) / ( n * n * localWords() ) );
}
// Positive finite float lanes with no half, subnormal or NaN payloads.
// 5+5 bits for location *inside this site*, 5 for inverse wave number,
// 7 for loaded depth and 8 for the fraction of admissible amplitude.
struct Pulse {
	Pair offset;
	float amplitudeMm, scaleMm, depthMm;
};
inline constexpr unsigned positiveBase() {
	return 0x18000000u;
}
inline float capillaryLengthMm( unsigned q ) {
	return .25f * float( q + 1u );
}
inline float loadMm( unsigned b ) {
	return 2.f * float( b ) / float( 128u - b );
}
inline Pulse pulse( float packed ) {
#ifdef __METAL_VERSION__
	const unsigned word = as_type<unsigned>( packed ) - positiveBase();
#else
	const unsigned word = std::bit_cast<unsigned>( packed ) - positiveBase();
#endif
	if ( word >= 0x40000000u || !( word >> 22 ) )
		return {};
	const auto depth = loadMm( ( word >> 15 ) & 127u );
	const auto k = capillaryLengthMm( ( word >> 10 ) & 31u );
	const Pair point{ float( word & 31u ), float( ( word >> 5 ) & 31u ) };
	return { ( point + Pair{ .5f, .5f } ) * ( 1.f / 32.f ),
			 float( word >> 22 ) * ( .25f / 255.f ) * min( k, depth ), k, depth };
}
struct Footprint {
	Pair fromMm;
	float amplitudeMm, scaleMm, originDepthMm, reachMm;
};
inline Footprint locate( Pulse wave, Pair observer, float pitchMm ) {
	return { ( observer - wave.offset ) * pitchMm, wave.amplitudeMm, wave.scaleMm, wave.depthMm, pitchMm };
}
// A surface reconstruction is a read of the solved film. The hydrostatic
// queries and mass ledger retain the original finite-volume values.
// Each site owns the measured sill of its east and north face. Round
// upward by at most 1/512 cm so quantization cannot open a closed lip.
inline constexpr unsigned closedSill() {
	return 4095u;
}
inline unsigned sillCode( float zCm ) {
	if ( !( zCm >= -3.f && zCm <= 3.f ) )
		return closedSill();
	const float q = zCm * 512.f;
	return unsigned( int( -floor( -q ) ) + 1536 );
}
inline float sillLevel( unsigned code ) {
	return ( float( code ) - 1536.f ) / 512.f;
}
inline constexpr int rimWords( int n ) {
	return ( n * n + 3 ) / 4;
}
inline int tileCount( int base, int n ) {
	return ( base - ( 2 * width() * width() + 1 ) ) / ( n * n * localWords() );
}
inline int rimOffset( int base, int n, int start ) {
	const int first = 2 * width() * width() + 1;
	const int tile = ( start - first ) / ( n * n * localWords() );
	return base + tileCount( base, n ) * wakeCount( n ) + tile * rimWords( n );
}

struct Surface {
	bool valid;
	float levelCm, wetPotential;
	Pair gradient;
};
// Test the local stone height at the shading point. A low pocket can
// be completely below an otherwise dry triangle. Shared heads are
// restricted to physically wetted faces, and a dry site never borrows
// free liquid from another site. Pore storage is independent of it.
inline Sample finishColumn( Sample w, Surface top, float inverseMm ) {
	if ( w.valid && w.coverage > 0.f && w.grainMm >= 0.f && top.valid ) {
		w.depthCm = top.wetPotential > 0.f ? max( 0.f, top.levelCm - w.floorCm ) : 0.f;
		w.levelCm = w.floorCm + w.depthCm;
		w.wetness = min( 1.f, ( 10.f * w.depthCm + w.retainedMm ) * inverseMm );
		if ( w.depthCm <= 0.f ) {
			w.coverage = w.foam = 0.f;
			w.velocityMps = Pair{};
		}
	}
	return w;
}
struct Station {
	float levelCm;
	unsigned lip;
	bool valid, wet;
	int start = 0, site = 0;
};
#ifdef __METAL_VERSION__
using SurveyBuffer = const device Record*;
#else
using SurveyBuffer = const Record*;
#endif
// After the crest table each subcell names a [begin,end) range of
// exact registered contacts. A single CPU/GPU record carries both
// 32-bit placement words, two 16-bit UUID-bound registry ordinals and
// two 12-bit connected-pore readings. Code zero means absent. Code
// one is measured dry. A bit-packed lane must be a finite normal.
inline int poreStart( int base, int n ) {
	return base + tileCount( base, n ) * ( wakeCount( n ) + rimWords( n ) );
}
inline int siteCount( int base, int n ) {
	return tileCount( base, n ) * n * n;
}
inline int poreFirst( int base, int n ) {
	return poreStart( base, n ) + ( siteCount( base, n ) + 4 ) / 4;
}
inline bool completePage( int base, int n, int end ) {
	const auto sites = siteCount( base, n );
	return sites <= width() * width() * n * n &&
		   ( end == poreStart( base, n ) || end >= poreFirst( base, n ) + sites );
}
inline float poreBound( SurveyBuffer film, int index, int base, int n ) {
	return film[1 + poreStart( base, n ) + index / 4][index % 4];
}
inline unsigned packedLane( float word ) {
#ifdef __METAL_VERSION__
	return as_type<unsigned>( word ) - positiveBase();
#else
	return std::bit_cast<unsigned>( word ) - positiveBase();
#endif
}
// The two sill ordinates occupy 24 bits. On a timed physical hit only,
// use a negative finite lane to carry those same bits and two extra
// 3-bit step offsets. Untimed and dry packets keep the original integer.
inline unsigned rimContents( float w ) {
	if ( w >= 0.f && w < 16777216.f && w == floor( w ) )
		return unsigned( w );
	if ( w < 0.f ) {
		const unsigned v = packedLane( -w );
		if ( v >= 0x1000000u && v < 0x40000000u )
			return v;
	}
	return ~0u;
}
inline float rimLane( unsigned code ) {
	if ( code < 0x1000000u )
		return float( code );
#ifdef __METAL_VERSION__
	return -as_type<float>( positiveBase() + code );
#else
	return -std::bit_cast<float>( positiveBase() + code );
#endif
}
inline constexpr unsigned timeSlots() {
	return 8u;
}
inline float rainOffset( unsigned age ) {
	return float( age & 7u ) / float( timeSlots() * unsigned( exchangeHz() ) );
}
struct Pores {
	bool supportValid, coverValid;
	float support, cover;
};
inline float poreFraction( unsigned code ) {
	return code ? float( code - 1u ) / 4094.f : 0.f;
}
inline Pores poresAt( SurveyBuffer film, Position p, unsigned first, unsigned second, unsigned stock,
					  unsigned fines ) {
	// first and second are the unmodified placement, before joint and
	// cover tags. The stock resolves whether this is mortar or stone.
	const auto h = film[0];
	if ( !( h.w < 0.f ) || stock >= 65535u || fines >= 65535u )
		return {};
	const auto a = cellAddress( h, p );
	if ( a.x < 0 )
		return {};
	constexpr int count = width() * width(), start = 2 * count + 1;
	const auto table = film[1 + count];
	if ( !( table.w == surveyTag() && table.z >= float( start ) && table.z <= float( surveyLimit() ) &&
			table.y < -table.z && table.y >= -float( packetLimit() ) ) )
		return {};
	const auto page = film[2 + count + a.x + a.y * width()];
	if ( !( page.y >= 2.f && page.y <= float( maximumSide() ) ) )
		return {};
	const int n = int( page.y ), base = int( table.z ), end = int( -table.y );
	const int stride = localWords() * n * n;
	if ( ( n & 1 ) || page.y != float( n ) || float( end ) != -table.y || float( base ) != table.z ||
		 ( base - start ) % stride != 0 || !completePage( base, n, end ) ||
		 !( page.x >= float( start ) && page.x <= float( base - stride ) ) )
		return {};
	const int tile = int( page.x );
	if ( float( tile ) != page.x || ( tile - start ) % stride )
		return {};
	const int sites = siteCount( base, n ), lo = poreFirst( base, n );
	if ( end < lo + sites )
		return {};
	const int k = ( tile - start ) / localWords() + projected( a.relativeCm.x, a.x, n ).site +
				  n * projected( a.relativeCm.y, a.y, n ).site;
	if ( k < 0 || k >= sites || poreBound( film, 0, base, n ) != float( lo ) ||
		 poreBound( film, sites, base, n ) != float( end ) )
		return {};
	const float l = poreBound( film, k, base, n ), r = poreBound( film, k + 1, base, n );
	if ( !( l >= float( lo ) && r > l && r <= float( end ) ) )
		return {};
	const int begin = int( l ), stop = int( r );
	if ( float( begin ) != l || float( stop ) != r )
		return {};
	const unsigned x = first & 0x3fffffffu;
	const unsigned y = ( first >> 30 ) | ( ( second & 0x0fffffffu ) << 2 );
	const unsigned z = ( second >> 28 ) | ( stock << 4 ) | ( ( fines & 1023u ) << 20 );
	for ( int i = begin; i < stop; ++i ) {
		const auto v = film[1 + i];
		if ( packedLane( v.x ) != x || packedLane( v.y ) != y || packedLane( v.z ) != z )
			continue;
		const unsigned state = packedLane( v.w );
		if ( state >= 0x40000000u || ( state & 63u ) != ( fines >> 10 ) )
			continue;
		const unsigned support = ( state >> 6 ) & 4095u, cover = state >> 18;
		return { support != 0u, cover != 0u, poreFraction( support ), poreFraction( cover ) };
	}
	return {};
}
inline Station surfaceStation( SurveyBuffer film, int col, int row, int u, int v, int n, int base, int end ) {
	constexpr int first = 2 * width() * width() + 1;
	if ( u < 0 ) {
		--col;
		u += n;
	} else if ( u >= n ) {
		++col;
		u -= n;
	}
	if ( v < 0 ) {
		--row;
		v += n;
	} else if ( v >= n ) {
		++row;
		v -= n;
	}
	if ( col < 0 || col >= width() || row < 0 || row >= width() )
		return {};
	const auto page = film[2 + width() * width() + col + row * width()];
	if ( !( page.y == float( n ) && page.x >= float( first ) &&
			page.x + float( localWords() * n * n ) <= float( base ) ) )
		return {};
	const int start = int( page.x );
	if ( float( start ) != page.x || ( start - first ) % ( localWords() * n * n ) != 0 )
		return {};
	const int k = u + n * v;
	const int rim = rimOffset( base, n, start ) + k / 4;
	if ( rim >= end )
		return {};
	const auto w = film[1 + rim][k % 4];
	const auto h = film[1 + start + k * localWords()];
	const auto lip = rimContents( w );
	if ( !( lip != ~0u && h.y >= 0.f && h.y <= 1.f && abs( h.x ) < 10000.f ) )
		return {};
	return { h.x, lip, true, h.y > 0.f, start, k };
}
struct Join {
	bool shared; // both levels above a common, unsealed part of this edge
	bool front;	 // advancing over a passable but still dry neighbour
	float sill;
};
inline Join crossing( Station nearSite, Station farSite, int direction, int axis ) {
	if ( !( nearSite.valid && farSite.valid ) )
		return {};
	const auto word = ( direction > 0 ? nearSite : farSite ).lip;
	const auto code = ( word >> ( 12 * axis ) ) & 4095u;
	if ( code == closedSill() )
		return {};
	const auto h = sillLevel( code );
	return { nearSite.wet && farSite.wet && min( nearSite.levelCm, farSite.levelCm ) > h,
			 nearSite.wet != farSite.wet && ( nearSite.wet ? nearSite.levelCm : farSite.levelCm ) > h, h };
}
inline float middleHeight( Station a, Station b, Join e ) {
	return e.shared ? .5f * ( a.levelCm + b.levelCm ) : e.front ? e.sill : a.levelCm;
}
// Four half-patches per site. The two sides construct their shared
// midpoint from precisely the same two levels. At a corner traverse the
// four incident edges; a diagonal sample on its own has no influence.
// A pinned front ends on the crest. A wall has no free edge to taper.
inline Surface reconstruct( Station a, Station b, Station c, Station d, Pair f, int sx, int sy, int n ) {
	if ( !a.valid )
		return {};
	if ( !a.wet )
		return { true, a.levelCm, 0.f, {} };
	const auto x = crossing( a, b, sx, 0 ), y = crossing( a, c, sy, 1 );
	const auto across = crossing( c, d, sx, 0 ), up = crossing( b, d, sy, 1 );
	const bool takeD = ( x.shared && up.shared ) || ( y.shared && across.shared );
	const bool takeB = x.shared || ( takeD && up.shared );
	const bool takeC = y.shared || ( takeD && across.shared );
	const float ex = middleHeight( a, b, x ), ey = middleHeight( a, c, y );
	const float count = 1.f + float( takeB ) + float( takeC ) + float( takeD );
	// Fixed summation order in world space avoids a crack on a page seam.
	const float wa = a.levelCm, wb = takeB ? b.levelCm : 0.f;
	const float wc = takeC ? c.levelCm : 0.f, wd = takeD ? d.levelCm : 0.f;
	const float avg = ( ( wa + wd ) + ( wb + wc ) ) / count;
	const bool leaveX = x.front || ( ( takeC || takeD ) && across.front );
	const bool leaveY = y.front || ( ( takeB || takeD ) && up.front );
	float tip = avg;
	if ( x.front )
		tip = min( tip, x.sill );
	if ( y.front )
		tip = min( tip, y.sill );
	if ( ( takeC || takeD ) && across.front )
		tip = min( tip, across.sill );
	if ( ( takeB || takeD ) && up.front )
		tip = min( tip, up.sill );
	const float top = ( 1.f - f.x ) * wa + f.x * ex;
	const float bottom = ( 1.f - f.x ) * ey + f.x * tip;
	const float z = ( 1.f - f.y ) * top + f.y * bottom;
	const float dzdx = ( 1.f - f.y ) * ( ex - wa ) + f.y * ( tip - ey );
	const float dzdy = ( 1.f - f.x ) * ( ey - wa ) + f.x * ( tip - ex );
	const float phix = x.front ? 0.f : 1.f, phiy = y.front ? 0.f : 1.f;
	// Convex advancing corners recede inside the donor rather than
	// projecting a rectangular tongue into a neighbour with zero charge.
	const float tipSign = 1.f - float( leaveX ) - float( leaveY );
	const float wet =
		( 1.f - f.y ) * ( 1.f - f.x + f.x * phix ) + f.y * ( ( 1.f - f.x ) * phiy + f.x * tipSign );
	return { true, z, wet,
			 Pair{ float( sx ) * dzdx, float( sy ) * dzdy } * ( 2.f * float( n ) / spacingCm() ) };
}

// Resolve each donor using the same signed station and sill ownership
// as the water reconstruction. A query outside the wet domain is empty.
struct Incident {
	Pair uv;
	float recent, preceding;
	// Seconds within their own exchange, in addition to the packet age
	// and (for the preceding pulse) one complete exchange. An empty
	// pulse has no age or energy. A legacy launch has zero offset.
	float recentAgeSeconds = 0.f, precedingAgeSeconds = 0.f;
};
struct StrikeField {
	Incident own, east, north, corner;
	float pitchMm;
};
inline Incident traces( SurveyBuffer film, Station s, Pair uv, int n, int base ) {
	if ( !s.wet || s.start <= 0 )
		return {};
	const int at = 1 + wakeOffset( base, n, s.start ) + s.site / 4;
	const float now = film[at][s.site % 4], old = film[at + siteWords( n )][s.site % 4];
	return { uv, now, old, now > 0.f ? rainOffset( s.lip >> 24 ) : 0.f,
			 old > 0.f ? rainOffset( s.lip >> 27 ) : 0.f };
}
inline Footprint rainFootprint( SurveyBuffer film, Position p, bool older = false ) {
	const auto h = film[0];
	if ( !( h.w < 0.f ) )
		return {};
	auto a = cellAddress( h, p );
	if ( a.x < 0 )
		return {};
	const int count = width() * width();
	const auto table = film[count + 1];
	if ( !( table.w == surveyTag() && table.z >= float( 2 * count + 1 ) && table.z <= float( surveyLimit() ) &&
			table.y < -table.z && table.y >= -float( packetLimit() ) ) )
		return {};
	const auto page = film[2 + count + a.x + a.y * width()];
	if ( !( page.y >= 2.f && page.y <= float( maximumSide() ) ) )
		return {};
	int n = int( page.y ), base = int( table.z ), end = int( -table.y );
	if ( ( n & 1 ) || page.y != float( n ) || float( end ) != -table.y || float( base ) != table.z ||
		 ( base - 2 * count - 1 ) % ( n * n * localWords() ) != 0 || !completePage( base, n, end ) )
		return {};
	const auto x = projected( a.relativeCm.x, a.x, n ), y = projected( a.relativeCm.y, a.y, n );
	const auto z = surfaceStation( film, a.x, a.y, x.site, y.site, n, base, end );
	const auto launched = traces( film, z, Pair{ x.delta + .5f, y.delta + .5f }, n, base );
	return locate( pulse( older ? launched.preceding : launched.recent ), launched.uv, 10.f * spacingCm() / n );
}

// Select the owner exactly once. A corner on the far edge is evaluated
// from this side of the sill, never by locating the adjacent owner.
struct SurfaceStencil {
	Station home, right, above, crossSite;
	int sx, sy, n, base;
	Pair offset;
	int column, row;
};
inline SurfaceStencil surfaceStencil( SurveyBuffer film, Position p, int towardX, int towardY ) {
	const auto header = film[0];
	if ( !( header.w < 0.f ) )
		return {};
	const auto a = cellAddress( header, p );
	if ( a.x < 0 )
		return {};
	constexpr int count = width() * width(), first = 2 * count + 1;
	const auto table = film[count + 1];
	if ( !( table.w == surveyTag() && table.z >= float( first ) && table.z <= float( surveyLimit() ) &&
			table.y < -table.z && table.y >= -float( packetLimit() ) ) )
		return {};
	const auto page = film[2 + count + a.x + a.y * width()];
	if ( !( page.y >= 2.f && page.y <= float( maximumSide() ) ) )
		return {};
	const int n = int( page.y ), base = int( table.z ), end = int( -table.y );
	if ( n % 2 || page.y != float( n ) || float( end ) != -table.y || float( base ) != table.z ||
		 ( base - first ) % ( n * n * localWords() ) != 0 || !completePage( base, n, end ) )
		return {};
	const auto ax = projected( a.relativeCm.x, a.x, n );
	const auto ay = projected( a.relativeCm.y, a.y, n );
	const int u = ax.site, v = ay.site;
	const Pair offset = { ax.delta, ay.delta };
	const int sx = towardX ? towardX : ( offset.x >= 0.f ? 1 : -1 );
	const int sy = towardY ? towardY : ( offset.y >= 0.f ? 1 : -1 );
	const int column = ( a.x - width() / 2 ) * n + u, row = ( a.y - width() / 2 ) * n + v;
	const auto home = surfaceStation( film, a.x, a.y, u, v, n, base, end );
	if ( !home.valid || !home.wet )
		return { home, {}, {}, {}, sx, sy, n, base, offset, column, row };
	const auto right = surfaceStation( film, a.x, a.y, u + sx, v, n, base, end );
	const auto above = surfaceStation( film, a.x, a.y, u, v + sy, n, base, end );
	const auto crossSite = surfaceStation( film, a.x, a.y, u + sx, v + sy, n, base, end );
	return { home, right, above, crossSite, sx, sy, n, base, offset, column, row };
}
// All XY positions are centimetres relative to the same drawable origin
// as p. The four heights are signed cm relative to film[0].z. Keep the
// height and wet potential separate until the actual bed is known.
struct Quadrant {
	bool valid, wet;
	int sx, sy;
	Pair centreCm;
	float halfCm;
	Surface corners[4]; // home centre, x edge, y edge, far corner
	Pair farCm;
};
// A sixth of 25 cm is not a binary fraction. A fast reciprocal
// multiply may move an edge one float away from the CPU result. Split
// this one non-dyadic order about the nearest whole centimetre. All
// neighbours then convert the same bounded signed remainder.
inline float halfSiteCm( int i, int n ) {
	if ( n != 6 )
		return ( 25.f * float( i ) ) / float( n );
	const int cm = 25 * i;
	const int whole = ( cm + ( i < 0 ? -3 : 3 ) ) / 6;
	return float( whole ) + float( cm - whole * 6 ) * ( 1.f / 6.f );
}
inline Quadrant oneSidedPatch( SurveyBuffer film, SurfaceStencil s ) {
	if ( !s.home.valid )
		return {};
	const int n = s.n;
	const float h = .5f * spacingCm();
	const Pair anchor = film[0].xy + Pair{ h * width(), h * width() };
	// Project integer half-site coordinates before translating. In
	// particular, centre + half a pitch is ambiguous at order six.
	const int x = 2 * s.column + 1, y = 2 * s.row + 1;
	const auto middle = anchor + Pair{ halfSiteCm( x, n ), halfSiteCm( y, n ) };
	const auto furthest = anchor + Pair{ halfSiteCm( x + s.sx, n ), halfSiteCm( y + s.sy, n ) };
	Quadrant q{ s.home.valid, s.home.wet, s.sx, s.sy, middle, halfSiteCm( 1, n ), {}, furthest };
	for ( int i = 0; i < 4; ++i ) {
		const Pair f{ float( i & 1 ), float( i >> 1 ) };
		q.corners[i] = reconstruct( s.home, s.right, s.above, s.crossSite, f, s.sx, s.sy, n );
	}
	return q;
}
inline Quadrant quadrantAt( SurveyBuffer film, Position p, int sx, int sy ) {
	if ( ( sx != 1 && sx != -1 ) || ( sy != 1 && sy != -1 ) )
		return {};
	return oneSidedPatch( film, surfaceStencil( film, p, sx, sy ) );
}
inline Quadrant quadrantAt( SurveyBuffer film, Position p ) {
	return oneSidedPatch( film, surfaceStencil( film, p, 0, 0 ) );
}

template <bool withStrikes>
inline Surface placedSurface( SurveyBuffer film, Position p,
#ifdef __METAL_VERSION__
							  thread StrikeField& strikes
#else
							  StrikeField& strikes
#endif
) {
	if constexpr ( withStrikes )
		strikes = {};
	const auto stencil = surfaceStencil( film, p, 0, 0 );
	const auto home = stencil.home;
	if ( !home.valid || !home.wet )
		return { home.valid, home.levelCm, 0.f, {} };
	const int sx = stencil.sx, sy = stencil.sy, n = stencil.n;
	const auto right = stencil.right, above = stencil.above, crossSite = stencil.crossSite;
	const Pair offset = stencil.offset;
	const Pair f{ min( 1.f, 2.f * abs( offset.x ) ), min( 1.f, 2.f * abs( offset.y ) ) };
	if constexpr ( withStrikes ) {
		const Pair uv{ offset.x + .5f, offset.y + .5f };
		const int base = stencil.base;
		const Pair toX{ float( sx ), 0.f }, toY{ 0.f, float( sy ) };
		strikes.pitchMm = 10.f * spacingCm() / float( n );
		strikes.own = traces( film, home, uv, n, base );
		const bool along = crossing( home, right, sx, 0 ).shared;
		const bool over = crossing( home, above, sy, 1 ).shared;
		if ( along )
			strikes.east = traces( film, right, uv - toX, n, base );
		if ( over )
			strikes.north = traces( film, above, uv - toY, n, base );
		// Both routes must be wetted. Do not tunnel through a dry
		// corner or transfer a ring across a shut lip.
		if ( along && over && crossing( right, crossSite, sy, 1 ).shared &&
			 crossing( above, crossSite, sx, 0 ).shared )
			strikes.corner = traces( film, crossSite, uv - toX - toY, n, base );
	}
	return reconstruct( home, right, above, crossSite, f, sx, sy, n );
}
inline Surface surfaceAt( SurveyBuffer film, Position p ) {
	StrikeField unused;
	return placedSurface<false>( film, p, unused );
}

// Encode three observables as one exact 24-bit integer. Keep the
// surface head, both current components, both inventories and foam
// independent full-precision scalars. A negative lane is a measured
// profile. Positive lanes are the earlier aggregate survey format.
struct Coating {
	float cover, sky, grainMm;
};
inline float markCoating( float cover, float sky, float roughMm ) {
	const unsigned c = unsigned( floor( 1023.f * min( 1.f, max( 0.f, cover ) ) + .5f ) );
	const unsigned sixteenths = unsigned( floor( 16.f * min( 1.f, max( 0.f, sky ) ) + .5f ) );
	const unsigned s = sixteenths >> 2;
	const float h = max( 0.f, roughMm );
	// A monotone bounded coordinate gives the finest grain the
	// smallest absolute steps. No exceptional exponent or NaN payload.
	const unsigned g = min( 2046u, unsigned( floor( ( 2047.f * h ) / ( h + .5f ) + .5f ) ) );
	// A partial roof over a wider solver cell may leave 1/16 of
	// that cell exposed. Preserve every prior quarter code. Between
	// them use a disjoint exponent for each whole quarter, with two
	// mantissa bits for the remainder, 11 for grain and 10 for cover.
	if ( sixteenths & 3u )
		return -float( ( 1u << 23 ) | ( ( sixteenths & 3u ) << 21 ) | ( g << 10 ) | c ) * float( 2u << s );
	return -float( 1u + ( s << 21 ) + ( g << 10 ) + c );
}
inline Coating coating( float x ) {
	if ( x <= -16777216.f && x > -268435456.f ) {
		const unsigned bits = unsigned( -x );
		const unsigned q = bits >= ( 1u << 27 )	  ? 3u
						   : bits >= ( 1u << 26 ) ? 2u
						   : bits >= ( 1u << 25 ) ? 1u
												  : 0u;
		const unsigned lane = bits >> ( 1u + q );
		const unsigned g = ( lane >> 10 ) & 2047u;
		return { float( lane & 1023u ) / 1023.f, float( q * 4u + ( ( lane >> 21 ) & 3u ) ) / 16.f,
				 .5f * float( g ) / float( max( 1u, 2047u - g ) ) };
	}
	if ( x <= -1.f && x >= -10485760.f ) {
		const unsigned word = unsigned( -x ) - 1u;
		const unsigned g = ( word >> 10 ) & 2047u;
		return { float( word & 1023u ) / 1023.f, float( word >> 21 ) * .25f,
				 .5f * float( g ) / float( max( 1u, 2047u - g ) ) };
	}
	const float sky = floor( .5f * x );
	return { min( 1.f, max( 0.f, x - 2.f * sky ) ), .25f * sky, -1.f };
}

inline Sample readSurvey(
#ifdef __METAL_VERSION__
	const device Record* cells,
#else
	const Record* cells,
#endif
	Record header, Address at, float floorCm, Record table ) {
	constexpr int count = width() * width();
	const int tile = at.x + width() * at.y;
	const Record page = cells[count + 1 + tile];
	if ( !( page.x >= float( 2 * count + 1 ) && page.y >= 1.f && page.y <= float( maximumSide() ) &&
			table.z <= float( surveyLimit() ) && page.x + page.y * page.y * float( localWords() ) <= table.z ) )
		return {};
	const int n = int( page.y );
	const int u = projected( at.relativeCm.x, at.x, n ).site;
	const int v = projected( at.relativeCm.y, at.y, n ).site;
	const int cell = int( page.x ) + localWords() * ( u + n * v );
	// (head cm, plan coverage, velocity x,y). The geometric bed is the
	// actual triangle height at the sample, including sub-millimetre cuts.
	const Record a = cells[cell], b = cells[cell + 1];
	if ( !( a.y >= 0.f && a.y <= 1.f && abs( floorCm ) <= contactToleranceCm() ) )
		return {};
	const float depth = a.y > 0.f ? max( 0.f, a.x - floorCm ) : 0.f;
	const float held = max( 0.f, b.x ), visible = min( held, max( 0.f, b.y ) );
	const auto coat = coating( b.z );
	const float wet = min( 1.f, ( 10.f * depth + held ) * abs( header.w ) );
	const Pair slip = depth > 0.f ? Pair{ a.z, a.w } : Pair{};
	return { true,		   depth,	 held,
			 wet,		   slip,	 coat.cover,
			 visible,	   floorCm,	 a.y > 0.f ? a.x : floorCm,
			 a.y,		   coat.sky, depth > 0.f ? b.w : 0.f,
			 coat.grainMm, page.z,	 page.w };
}

inline Sample readFilmAt(
#ifdef __METAL_VERSION__
	const device Record* cells,
#else
	const Record* cells,
#endif
	Record header, Position p, float floorCm ) {
	constexpr int side = width();
	const auto at = cellAddress( header, p );
	if ( at.x < 0 )
		return {};
	if ( header.w < 0 && cells[side * side].w == surveyTag() )
		return readSurvey( cells, header, at, floorCm, cells[side * side] );
	const int x = at.x, y = at.y;
	auto c = cells[x + side * y];
	if ( c.x < 0 )
		return {};
	const Retention centre = retention( c.y );
	c.y = centre.mm;
	if ( c.x == 0 && c.y == 0 )
		return { true, 0, 0, 0, {}, 0, 0, 0, 0, 0, 0, 0, -1.f };
	// The lower-addressed cell owns a shared face, also on negative pages.
	const Pair d = at.offset;
	const int u = d.x >= 0 ? min( x + 1, side - 1 ) : max( x - 1, 0 );
	const int v = d.y >= 0 ? min( y + 1, side - 1 ) : max( y - 1, 0 );
	Record a = cells[u + side * y], b = cells[x + side * v], z = cells[u + side * v];
	unsigned edges = 15u;
	if ( centre.blocked || a.y < 0 || b.y < 0 || z.y < 0 ) {
		const Retention ra = retention( a.y ), rb = retention( b.y ), rz = retention( z.y );
		a.y = ra.mm;
		b.y = rb.mm;
		z.y = rz.mm;
		const unsigned nearX = x < u ? centre.blocked : ra.blocked;
		const unsigned nearY = y < v ? centre.blocked : rb.blocked;
		const unsigned farX = x < u ? rb.blocked : rz.blocked;
		const unsigned farY = y < v ? ra.blocked : rz.blocked;
		if ( x != u )
			edges &= ~( ( nearX & 1u ) | ( ( farX & 1u ) << 2 ) );
		if ( y != v )
			edges &= ~( ( nearY & 2u ) | ( ( farY & 2u ) << 2 ) );
	}
	const float sx = min( .5f, abs( d.x ) ), sy = min( .5f, abs( d.y ) );
	const float liquid = faceWater( c.x, a.x, b.x, z.x, edges, sx, sy );
	const float held =
		faceWater( c.y, a.x < 0 ? 0.f : a.y, b.x < 0 ? 0.f : b.y, z.x < 0 ? 0.f : z.y, edges, sx, sy );
	const float wet = min( 1.f, ( liquid * 10.f + held ) * abs( header.w ) );
	float exposed = 0.f, fraction = 0.f;
	if ( header.w < 0 ) {
		const float baseMm = cells[side * side].x;
		const float here = boundStore( c, baseMm );
		if ( here > 0 && baseMm > 0 ) {
			// Reserve pores per solved cell before filtering. A pore-only
			// centre cannot borrow an exposed sheet from the next cell.
			const float visible = faceWater( here, boundStore( a, baseMm ), boundStore( b, baseMm ),
											 boundStore( z, baseMm ), edges, sx, sy );
			exposed = min( min( held, baseMm ), max( 0.f, visible ) );
			fraction = exposed / baseMm;
		}
	}
	// The centre owns momentum. A contact must never see a blended
	// velocity from a different cell across a wall or a dry sill.
	return { true,	   liquid,	held, wet,	  liquid > 0 ? velocity( c ) : Pair{},
			 fraction, exposed, 0,	  liquid, liquid > 0 ? 1.f : 0.f,
			 0,		   0,		-1.f };
}
inline Sample readFilm(
#ifdef __METAL_VERSION__
	const device Record* cells,
#else
	const Record* cells,
#endif
	Record header, Position p ) {
	return readFilmAt( cells, header, p, p.z - header.z );
}
inline Sample sampleAt(
#ifdef __METAL_VERSION__
	const device Record* film,
#else
	const Record* film,
#endif
	Position p, float bedCm ) {
	return readFilmAt( film + 1, film[0], p, bedCm );
}
#ifdef __METAL_VERSION__
inline Sample sample( const device float4* film, float3 p ) {
#else
inline Sample sample( const V4* film, V3 p ) {
#endif
	return readFilm( film + 1, film[0], p );
}
} // namespace street_film
