#pragma once
#include "Section.hpp"
#include <vector>
#include <stdexcept>

namespace orra::section::field {
inline float sat( float t ) {
	return std::clamp( t, 0.f, 1.f );
}
inline float mix( float a, float b, float t ) {
	return a + ( b - a ) * t;
}
inline float sq( float x ) {
	return x * x;
}
inline float ease( float t ) {
	t = sat( t );
	return t * t * ( 3 - 2 * t );
}
inline float gate( float a, float b, float t ) {
	return ease( ( t - a ) / ( b - a ) );
}
inline float band( float d, float width, float edge ) {
	return 1 - gate( width - edge, width + edge, std::abs( d ) );
}
inline float frac( float x ) {
	return x - std::floor( x );
}
inline uint32_t hash( uint32_t x ) {
	x ^= x >> 16;
	x *= 0x7feb352du;
	x ^= x >> 15;
	x *= 0x846ca68bu;
	x ^= x >> 16;
	return x;
}
inline float random( uint32_t x ) {
	return float( hash( x ) >> 8 ) * 0x1p-24f;
}
inline int mod( int a, int n ) {
	return a < 0 ? n - 1 - ( -a - 1 ) % n : a % n;
}
struct Noise {
	float wx, wy;
	int nx, ny;
	uint32_t seed;
	Noise( const Spec& s, float mmX, float mmY, uint32_t salt )
		: wx( s.widthMm ), wy( s.heightMm ), nx( std::max( 2, int( std::round( wx / mmX ) ) ) ),
		  ny( std::max( 2, int( std::round( wy / mmY ) ) ) ), seed( hash( s.seed ^ salt ) ) {}
	float at( int x, int y ) const {
		return 2.f * random( seed ^ ( uint32_t( mod( x, nx ) ) * 0x9e3779b9u ) ^
							 ( uint32_t( mod( y, ny ) ) * 0x392457c5u ) ) -
			   1.f;
	}
	float operator()( float x, float y ) const {
		x = x * nx / wx;
		y = y * ny / wy;
		int ix = int( std::floor( x ) ), iy = int( std::floor( y ) );
		float u = ease( x - ix ), v = ease( y - iy );
		return mix( mix( at( ix, iy ), at( ix + 1, iy ), u ), mix( at( ix, iy + 1 ), at( ix + 1, iy + 1 ), u ),
					v );
	}
};
struct Feature {
	float x, y, halfX, halfY, cs, sn, fill, bend, phase;
	uint32_t kind;
};
struct Bank {
	float w, h;
	int nx, ny;
	std::vector<std::vector<Feature>> bins;
	Bank( const Spec& s, float cell )
		: w( s.widthMm ), h( s.heightMm ), nx( std::max( 1, int( std::ceil( w / cell ) ) ) ),
		  ny( std::max( 1, int( std::ceil( h / cell ) ) ) ), bins( size_t( nx * ny ) ) {}
	void place( float x, float y, float halfX, float halfY, float angle, float fill, float bend, float phase,
				uint32_t kind, float skirt = 1.1f ) {
		float cs = std::cos( angle ), sn = std::sin( angle );
		float rx = skirt * ( std::abs( cs ) * halfX + std::abs( sn ) * halfY ),
			  ry = skirt * ( std::abs( sn ) * halfX + std::abs( cs ) * halfY );
		int ax = int( std::floor( ( x - rx ) * nx / w ) ), bx = int( std::floor( ( x + rx ) * nx / w ) );
		int ay = int( std::floor( ( y - ry ) * ny / h ) ), by = int( std::floor( ( y + ry ) * ny / h ) );
		for ( int j = ay; j <= by; ++j )
			for ( int i = ax; i <= bx; ++i ) {
				int u = mod( i, nx ), v = mod( j, ny );
				bins[u + nx * v].push_back( { x - ( i - u ) / nx * w, y - ( j - v ) / ny * h, halfX, halfY, cs,
											  sn, fill, bend, phase, kind } );
			}
	}
	template <class Fn> void visit( float x, float y, Fn op, float skirt = 1.1f ) const {
		// A feature overlaps every bin within its support, including the
		// translated representatives at chart edges. Never mirror a cut.
		x -= w * std::floor( x / w );
		y -= h * std::floor( y / h );
		const int ix = std::clamp( int( x * nx / w ), 0, nx - 1 ),
				  iy = std::clamp( int( y * ny / h ), 0, ny - 1 );
		for ( const Feature& f : bins[ix + nx * iy] ) {
			float dx = x - f.x, dy = y - f.y;
			float a = ( dx * f.cs + dy * f.sn ) / f.halfX, b = ( dy * f.cs - dx * f.sn ) / f.halfY;
			if ( std::abs( a ) < skirt && std::abs( b ) < skirt )
				op( f, a, b );
		}
	}
};
struct Draw {
	uint32_t word;
	float one() {
		word += 0x9e3779b9u;
		return random( word );
	}
	float range( float lo, float hi ) { return mix( lo, hi, one() ); }
};
inline float pixel( const Spec& s ) {
	return .5f * std::sqrt( sq( s.pitchMmX ) + sq( s.pitchMmY ) );
}
inline Signal result( float a, float b, float c ) {
	return { sat( a ), sat( b ), sat( c ) };
}
} // namespace orra::section::field
