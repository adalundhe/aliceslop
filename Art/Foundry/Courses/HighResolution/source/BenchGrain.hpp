#pragma once
#include "Section.hpp"
#include <stdexcept>
#include <vector>

// Shared workshop math. Coordinates stay in physical millimetres. A stroke
// is visited only inside its compact footprint. Its centre belongs to the
// immutable issuing stock and is independent of sampling pitch and view.
namespace orra::section::bench {
inline float unit( float a ) {
	return std::clamp( a, 0.f, 1.f );
}
inline float mix( float a, float b, float t ) {
	return a + t * ( b - a );
}
inline float eased( float x ) {
	return x * x * ( 3.f - 2.f * x );
}
inline float ramp( float a, float b, float p ) {
	return eased( unit( ( p - a ) / ( b - a ) ) );
}
inline float band( float d, float run, float fade ) {
	return 1.f - ramp( run - fade, run + fade, std::abs( d ) );
}
inline float fract( float q ) {
	return q - std::floor( q );
}
inline float cycle( float x, float width ) {
	return x < 0.f || x >= width ? width * fract( x / width ) : x;
}
inline float delta( float q, float bound ) {
	if ( q > bound * .5f )
		return q - bound;
	if ( q < -bound * .5f )
		return q + bound;
	return q;
}
inline uint32_t fold( uint32_t q ) {
	q ^= q >> 16;
	q *= 0x7feb352du;
	q ^= q >> 15;
	q *= 0x846ca68bu;
	return q ^ ( q >> 16 );
}
inline float fraction( uint32_t q ) {
	return float( fold( q ) >> 8 ) * 0x1p-24f;
}
struct Run {
	uint32_t seed;
	explicit Run( uint32_t key ) : seed( fold( key ) ) {}
	float value( float a, float b ) {
		seed += 0x9e3779b9u;
		return mix( a, b, fraction( seed ) );
	}
	int count( int first, int last ) {
		seed += 0x9e3779b9u;
		return first + int( ( uint64_t( fold( seed ) ) * uint64_t( last - first + 1 ) ) >> 32 );
	}
};

inline Spec checked( const Spec& s ) {
	for ( const float v : { s.widthMm, s.heightMm, s.reliefMm, s.spacingMm, s.inclusionMm, s.toothMm,
							s.pitchMmX, s.pitchMmY } ) {
		if ( !std::isfinite( v ) || v <= 0.f )
			throw std::invalid_argument( "Missing or invalid workshop measure" );
	}
	const float shortSpan = std::min( s.widthMm, s.heightMm );
	if ( shortSpan < 8.f || s.widthMm > 2048.f || s.heightMm > 2048.f || s.reliefMm >= shortSpan ||
		 s.toothMm > s.inclusionMm || s.inclusionMm >= s.spacingMm || s.spacingMm > shortSpan ||
		 s.widthMm / s.pitchMmX > 65536.f || s.heightMm / s.pitchMmY > 65536.f || s.pitchMmX > s.widthMm ||
		 s.pitchMmY > s.heightMm || s.spacingMm < .01f * shortSpan || s.toothMm < .0001f * shortSpan )
		throw std::invalid_argument( "Inconsistent section or pitch" );
	return s;
}

// Periodic small-scale variation. Coarse work, arrises, scarfs, broken
// chips and rub tracks all have separate geometric constructions below.
struct Field {
	int nx, ny;
	float kx, ky, contrast;
	uint32_t key;
	Field( const Spec& s, uint32_t tag, float periodX, float periodY )
		: nx( std::max( 2, int( std::round( s.widthMm / periodX ) ) ) ),
		  ny( std::max( 2, int( std::round( s.heightMm / periodY ) ) ) ), kx( float( nx ) / s.widthMm ),
		  ky( float( ny ) / s.heightMm ),
		  contrast( 1.f - ramp( .48f, 1.5f, std::max( kx * s.pitchMmX, ky * s.pitchMmY ) ) ),
		  key( fold( s.seed ^ tag ) ) {}
	float operator()( float x, float y ) const {
		const float u = x * kx + fraction( key ), v = y * ky + fraction( key ^ 0x3a927acaU );
		const int ix = int( std::floor( u ) ), iy = int( std::floor( v ) );
		const float fx = eased( u - float( ix ) ), fy = eased( v - float( iy ) );
		auto wrap = []( int i, int n ) {
			if ( i >= 0 && i < n )
				return i;
			const int j = i % n;
			return j < 0 ? j + n : j;
		};
		const int x0 = wrap( ix, nx ), y0 = wrap( iy, ny );
		const uint32_t a = uint32_t( x0 ) * 0xc2b2ae35u;
		const uint32_t b = uint32_t( x0 + 1 == nx ? 0 : x0 + 1 ) * 0xc2b2ae35u;
		const uint32_t c = uint32_t( y0 ) * 0x85ebca77u + key;
		const uint32_t d = uint32_t( y0 + 1 == ny ? 0 : y0 + 1 ) * 0x85ebca77u + key;
		const float p = mix( fraction( a ^ c ), fraction( b ^ c ), fx );
		const float q = mix( fraction( a ^ d ), fraction( b ^ d ), fx );
		return ( 2.f * mix( p, q, fy ) - 1.f ) * contrast;
	}
};

struct Mark {
	float x, y, ux, uy, vx, vy, strength, trait;
	unsigned kind;
};

class Bed {
	float width, height, kx, ky;
	int nx, ny;
	std::vector<Mark> marks;
	std::vector<std::vector<unsigned>> blocks;
	static int cell( float u ) { return int( std::floor( u ) ); }

public:
	explicit Bed( const Spec& s )
		: width( s.widthMm ), height( s.heightMm ), kx( 0.f ), ky( 0.f ),
		  nx( std::clamp( int( std::ceil( width / 2.1f ) ), 1, 256 ) ),
		  ny( std::clamp( int( std::ceil( height / 2.1f ) ), 1, 256 ) ), blocks( size_t( nx ) * size_t( ny ) ) {
		kx = float( nx ) / width;
		ky = float( ny ) / height;
	}
	void strike( unsigned kind, float x, float y, float a, float b, float angle, float strength, float trait ) {
		// Keep the fold-over inside a single chart. No point on the bar can
		// receive credit twice, even when a long sweep straddles the edge.
		const float c = std::cos( angle ), s = std::sin( angle );
		x = cycle( x, width );
		y = cycle( y, height );
		const float w = std::abs( c ) * a + std::abs( s ) * b;
		const float h = std::abs( c ) * b + std::abs( s ) * a;
		const float limit = std::min( { 1.f, .488f * width / w, .488f * height / h } );
		const unsigned id = unsigned( marks.size() );
		marks.push_back( { x, y, c / ( limit * a ), s / ( limit * a ), -s / ( limit * b ), c / ( limit * b ),
						   strength, trait, kind } );
		const int left = cell( ( x - w * limit ) * kx );
		const int bottom = cell( ( y - h * limit ) * ky );
		const int right = std::min( left + nx - 1, cell( ( x + w * limit ) * kx ) );
		const int top = std::min( bottom + ny - 1, cell( ( y + h * limit ) * ky ) );
		for ( int j = bottom; j <= top; ++j )
			for ( int i = left; i <= right; ++i )
				blocks[size_t( ( ( j + ny ) % ny ) * nx + ( i + nx ) % nx )].push_back( id );
	}
	template <class Effect> void visit( float x, float y, const Effect& effect ) const {
		const int i = std::min( nx - 1, int( x * kx ) );
		const int j = std::min( ny - 1, int( y * ky ) );
		for ( auto id : blocks[size_t( j * nx + i )] ) {
			const auto& mark = marks[id];
			const float dx = delta( x - mark.x, width ), dy = delta( y - mark.y, height );
			const float u = mark.ux * dx + mark.uy * dy, v = mark.vx * dx + mark.vy * dy;
			if ( std::max( std::abs( u ), std::abs( v ) ) < 1.f )
				effect( mark, u, v );
		}
	}
};
} // namespace orra::section::bench
