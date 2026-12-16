#pragma once
#ifdef __METAL_VERSION__
namespace street_film {
using Position = float3;
using Pair = float2;
using Record = float4;
#else
#include "Scene.hpp"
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
		return { -1, -1, {} };
	const Pair cell = relative / spacingCm();
	const int x = int( floor( cell.x ) ), y = int( floor( cell.y ) );
	return { x + halfSide, y + halfSide,
			 ( relative - spacingCm() * Pair{ float( x ) + .5f, float( y ) + .5f } ) / spacingCm() };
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
	const Pair xy = ( at.offset + Pair{ .5f, .5f } ) * float( n );
	const int u = max( 0, min( n - 1, int( floor( xy.x ) ) ) ),
			  v = max( 0, min( n - 1, int( floor( xy.y ) ) ) );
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
