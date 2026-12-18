#pragma once
#ifndef __METAL_VERSION__
#include "Game/Runtime/Shared.h"
#endif
// District-local centimetres. A half-block origin change is an integral
// number of probes, so the same masonry stays on the same lattice.
#ifdef __METAL_VERSION__
namespace bake {
constant int
#else
namespace orra::bake {
inline constexpr int
#endif
	Width = 64,
	Height = 20, PitchCm = 125;

// The same attenuation and emission parameters drive dynamic fixture
// shading, the offline solve and the streamed solve. Distances are cm.
#ifdef __METAL_VERSION__
constant float3 GasColour = { 1.43f, .803f, .413f };
constant float
#else
inline constexpr V3 GasColour{ 1.43f, .803f, .413f };
inline constexpr float
#endif
	GasPower = 230000.f,
	GasSoftCm2 = 32000.f, GasFadeStart = .39f, GasHeightStartCm = 375.f, GasHeightEndCm = 630.f,
	GasBoostStartCm2 = 170000.f, GasBoostEndCm2 = 860000.f, GasFarGain = .38f, GasBoost = 1.08f,
	BulbThreshold = 2.f, LeadHalfWidth = .018f, LeadOpacity = .79f, ConvectionMean = .72f, GritMean = .94f;

inline float gasPower( float d2, float strength ) {
	return strength * GasPower / ( d2 + GasSoftCm2 );
}
inline float gasProfile( float d2, float separationCm ) {
	const float reach2 = float( LightReachCm * LightReachCm );
	const float radius = lightFalloff( ( d2 / reach2 - GasFadeStart ) / ( 1.f - GasFadeStart ) );
	const float height =
		lightFalloff( ( separationCm - GasHeightStartCm ) / ( GasHeightEndCm - GasHeightStartCm ) );
	const float boost = lightFalloff( ( d2 - GasBoostStartCm2 ) / ( GasBoostEndCm2 - GasBoostStartCm2 ) );
	return radius * height * ( GasFarGain + GasBoost * boost );
}
inline float gasRadiance( float d2, float separationCm, float strength ) {
	return gasPower( d2, strength ) * gasProfile( d2, separationCm );
}
}

// CPU and Metal evaluate the same packet. All coordinates are probe
// pitches relative to the current district's lower corner.
#ifdef __METAL_VERSION__
namespace bake {
namespace lookup {
using Point = float3;
using Value = float4;
using Words = device const uint*;
inline float unit( float x ) {
	return saturate( x );
}
inline Value pack( Point p, float w ) {
	return float4( p, w );
}
#else
#include <algorithm>
namespace orra::bake {
namespace lookup {
using Point = V3;
using Value = V4;
using Words = const uint32_t*;
using std::abs;
using std::max;
using std::min;
inline float unit( float x ) {
	return std::clamp( x, 0.f, 1.f );
}
inline Value pack( Point p, float w ) {
	return simd_make_float4( p, w );
}
#endif

// One mask and one base per half-row of 32 cubes. Each present bit
// contributes one word. Offset zero is an all-clear district.
inline unsigned code( Words data, int x, int y, int z ) {
	if ( !data[0] || unsigned( x ) >= Width - 1 || unsigned( y ) >= Width - 1 || unsigned( z ) >= Height - 1 )
		return 0;
	unsigned slot = 1u + 2u * ( ( unsigned( x ) >> 5 ) + 2u * unsigned( y + ( Width - 1 ) * z ) );
	unsigned mask = data[slot], bit = 1u << ( x & 31 );
	if ( !( mask & bit ) )
		return 0;
#ifdef __METAL_VERSION__
	unsigned rank = popcount( mask & ( bit - 1u ) );
#else
	unsigned rank = unsigned( __builtin_popcount( mask & ( bit - 1u ) ) );
#endif
	return data[data[slot + 1] + rank];
}
// Keep the geometric displacement independent of the shading lobe.
inline Point coordinates( Point cell, Point offsetNormal ) {
	const Point size{ float( Width ), float( Width ), float( Height ) };
	// Preserve the previous offset rounding before adding it to the
	// probe coordinates, including the no-offset case for actors.
	const Point displacement = .51f * offsetNormal;
	return .5f + ( cell + displacement ) / size;
}
struct Taps {
	Value tap[4];
	unsigned n;
};
struct Shape {
	unsigned axis;
	float d, du, dv, u, U, v, V;
};
inline Shape shape( Words data, unsigned id, Point origin ) {
	const unsigned k = data[0] + id - 1;
	const unsigned x = data[k], y = data[k + 1], z = data[k + 2], w = data[k + 3];
	const unsigned mask = ( 1u << 18 ) - 1u;
	const float inv = 1.f / 4096.f;
	const unsigned a = ( z >> 18 ) & 3u, b = ( a + 1 ) % 3, c = ( a + 2 ) % 3;
	float du = float( int( x >> 18 ) - 4096 ) * inv, dv = float( int( y >> 18 ) - 4096 ) * inv;
	float d = float( int( ( z >> 20 ) | ( ( w >> 18 ) << 12 ) ) - ( 1 << 21 ) ) * inv;
	return { a,
			 d + du * origin[b] + dv * origin[c] - origin[a],
			 du,
			 dv,
			 float( x & mask ) * inv - origin[b],
			 float( 1u + ( y & mask ) ) * inv - origin[b],
			 float( z & mask ) * inv - origin[c],
			 float( 1u + ( w & mask ) ) * inv - origin[c] };
}
inline float signedSide( Shape f, Point p ) {
	return p[f.axis] - f.d - f.du * p[( f.axis + 1 ) % 3] - f.dv * p[( f.axis + 2 ) % 3];
}
inline float clipped( float at, float t, float lo, float hi ) {
	float h = .5f * t;
	if ( t <= 1.e-7f )
		return at >= lo && at <= hi ? 1.f : 0.f;
	// Full support is exactly opaque, even for a narrow footprint.
	if ( at - h >= lo && at + h <= hi )
		return 1.f;
	if ( at + h <= lo || at - h >= hi )
		return 0.f;
	return unit( ( min( at + h, hi ) - max( at - h, lo ) ) / t );
}
// Project a square donor footprint to the crossing. Overlap measures
// support of the reconstruction kernel, not the physical emitter area.
inline float blocked( Shape f, Point p, Point donor ) {
	float a = signedSide( f, p ), b = signedSide( f, donor );
	if ( ( a >= 0.f ) == ( b >= 0.f ) )
		return 0.f;
	unsigned j = ( f.axis + 1 ) % 3, k = ( f.axis + 2 ) % 3;
	float t = a / ( a - b );
	Point mid = p + t * ( donor - p );
	return clipped( mid[j], t, f.u, f.U ) * clipped( mid[k], t, f.v, f.V );
}
inline bool coplanar( Shape a, Shape b ) {
	return a.axis == b.axis && a.d == b.d && a.du == b.du && a.dv == b.dv;
}
// Each axis has only one opposite donor face. Its four crossings
// share a ray parameter. Compute the two tangent overlaps once,
// then attenuate the four incident weights in face order.
inline Value unit4( Value a ) {
#ifdef __METAL_VERSION__
	return saturate( a );
#else
	return simd_clamp( a, Value{}, Value{ 1, 1, 1, 1 } );
#endif
}
struct Rows {
	Value lower, upper;
	void shade( unsigned axis, bool high, Value through ) {
		if ( axis == 0u ) {
			if ( high ) {
				lower.yw *= through.xy;
				upper.yw *= through.zw;
			} else {
				lower.xz *= through.xy;
				upper.xz *= through.zw;
			}
		} else if ( axis == 1u ) {
			if ( high ) {
				lower.zw *= through.xz;
				upper.zw *= through.yw;
			} else {
				lower.xy *= through.xz;
				upper.xy *= through.yw;
			}
		} else if ( high )
			upper *= through;
		else
			lower *= through;
	}
};
inline Value bilinear( float x, float y ) {
	return Value{ 1.f - x, x, 1.f - x, x } * Value{ 1.f - y, 1.f - y, y, y };
}
inline Rows filterEdges( unsigned descriptor, Point p ) {
	unsigned masks = descriptor & 4095u;
	unsigned values = ( descriptor >> 12 ) & 262143u;
	bool three = ( masks & 15u ) && ( masks & 240u ) && ( masks & 3840u );
	unsigned bits = three ? 6u : 9u;
	unsigned full = ( 1u << bits ) - 1u;
	Value xy = bilinear( p.x, p.y );
	Rows out{ xy * ( 1.f - p.z ), xy * p.z };
	for ( unsigned a = 0; a < 3; a++, masks >>= 4 ) {
		unsigned m = masks & 15u;
		if ( !m )
			continue;
		float q = float( values & full ) / float( full );
		values >>= bits;
		if ( q == 0.f )
			continue;
		bool high = p[a] < q;
		Value through{};
		if ( m != 15u ) {
			float t = ( q - p[a] ) / ( ( high ? 1.f : 0.f ) - p[a] );
			float j = p[( a + 1 ) % 3], k = p[( a + 2 ) % 3];
			float r = max( t, 1.e-7f );
			float u = unit( .5f + ( .5f - ( j + t * ( -j ) ) ) / r );
			float U = unit( .5f + ( .5f - ( j + t * ( 1.f - j ) ) ) / r );
			float v = unit( .5f + ( .5f - ( k + t * ( -k ) ) ) / r );
			float V = unit( .5f + ( .5f - ( k + t * ( 1.f - k ) ) ) / r );
			Value y{ u, U, u, U }, z{ v, v, V, V }, lo{}, hi{};
			if ( m & 1u )
				lo += y;
			if ( m & 2u )
				lo += 1.f - y;
			if ( m & 4u )
				hi += y;
			if ( m & 8u )
				hi += 1.f - y;
			through = unit4( 1.f - ( z * lo + ( 1.f - z ) * hi ) );
		}
		out.shade( a, high, through );
	}
	return out;
}
inline float weight( Point p, Point v ) {
	return ( v.x != 0 ? p.x : 1.f - p.x ) * ( v.y != 0 ? p.y : 1.f - p.y ) * ( v.z != 0 ? p.z : 1.f - p.z );
}
inline Point donor( unsigned j ) {
	return Point{ float( j & 1u ), float( ( j >> 1 ) & 1u ), float( j >> 2 ) };
}
inline Taps evaluate( Words data, unsigned descriptor, Point origin, Point p ) {
	Taps out{};
	const unsigned kind = descriptor >> 30;
	// Complete axis-aligned partitions leave a separable kernel.
	if ( kind == 0u ) {
		if ( descriptor ) {
			unsigned a = ( descriptor >> 12 ) & 3u;
			unsigned first = a;
			Point original = p;
			p[a] = p[a] >= float( ( descriptor & 4095u ) + 1u ) / 4096.f ? 1.f : 0.f;
			if ( descriptor & ( 1u << 28 ) ) {
				a = ( descriptor >> 26 ) & 3u;
				float side = original[a] >= float( ( ( descriptor >> 14 ) & 4095u ) + 1u ) / 4096.f ? 1.f : 0.f;
				// No accessible donor between two full parallel sheets.
				if ( a == first && side != p[a] )
					return out;
				p[a] = side;
			}
		}
		out.n = 1;
		out.tap[0] = pack( p, 1.f );
		return out;
	}
	Shape faces[4];
	unsigned n = 0;
	if ( kind != 3u ) {
		unsigned low = descriptor, high = 0;
		if ( kind == 2u ) {
			unsigned first = data[0] + ( descriptor & 32767u );
			low = data[first];
			high = data[first + 1];
		}
		faces[n++] = shape( data, low & 32767u, origin );
		if ( ( low >> 15 ) & 32767u )
			faces[n++] = shape( data, ( low >> 15 ) & 32767u, origin );
		if ( high & 32767u )
			faces[n++] = shape( data, high & 32767u, origin );
		if ( high >> 15 )
			faces[n++] = shape( data, high >> 15, origin );
	}
	float weights[8], total = 0.f;
	if ( kind == 3u ) {
		auto rows = filterEdges( descriptor, p );
		for ( unsigned j = 0; j < 4; j++ ) {
			weights[j] = rows.lower[j];
			weights[j + 4] = rows.upper[j];
		}
		for ( unsigned j = 0; j < 8; j++ )
			total += weights[j];
	} else
		for ( unsigned i = 0; i < 8; i++ ) {
			Point q = donor( i );
			float through = 1.f;
			{
				float occupied = blocked( faces[0], p, q );
				for ( unsigned j = 1; j < n; j++ ) {
					if ( !coplanar( faces[j - 1], faces[j] ) ) {
						through *= unit( 1.f - occupied );
						occupied = 0.f;
					}
					occupied += blocked( faces[j], p, q );
				}
				through *= unit( 1.f - occupied );
			}
			weights[i] = weight( p, q ) * through;
			total += weights[i];
		}
	if ( total <= 1.e-8f )
		return out;
	if ( n == 1u && faces[0].du == 0.f && faces[0].dv == 0.f ) {
		// The receiver-side face is one bilinear fetch. Two rows on
		// the other face retain a clipped opening without a cross term.
		unsigned a = faces[0].axis, b = ( a + 1 ) % 3, c = ( a + 2 ) % 3;
		bool right = p[a] >= faces[0].d;
		Point pos = p;
		pos[a] = right ? 1.f : 0.f;
		float mass = right ? p[a] : 1.f - p[a];
		if ( mass > 0.f )
			out.tap[out.n++] = pack( pos, mass / total );
		pos[a] = 1.f - pos[a];
		for ( unsigned row = 0; row < 2; row++ ) {
			unsigned lo = ( right ? 0u : 1u << a ) | ( row << c );
			float high = weights[lo + ( 1u << b )], both = weights[lo] + high;
			if ( both > 0.f ) {
				pos[b] = high / both;
				pos[c] = float( row );
				out.tap[out.n++] = pack( pos, both / total );
			}
		}
	} else {
		// Factor each pair into a positive linear interpolation. No
		// additional radiance reads on the clear or separable path.
		for ( unsigned i = 0; i < 8; i += 2 ) {
			float both = weights[i] + weights[i + 1];
			if ( both > 0.f ) {
				Point q = donor( i );
				q.x = weights[i + 1] / both;
				out.tap[out.n++] = pack( q, both / total );
			}
		}
	}
	return out;
}
}
}
