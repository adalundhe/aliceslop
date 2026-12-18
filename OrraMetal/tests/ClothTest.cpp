// CPU geometry check for the original ORR2 skirt and both articulated legs.
// Build and run from the project root as described in ../Cloth.md.
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Garments/ClothSurface.h"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <zlib.h>

using namespace orra;
V3 City::collide( V3, V3 to, float ) const {
	return to;
}
V3 Cast::collide( V3, V3 to, float ) const {
	return to;
}
float City::landingFloor( V3 p, V2 xy ) const {
	p.xy = xy;
	return floor( p );
}
float City::ceiling( V3, float ) const {
	return 50000;
}
// This fixture has no masonry between a watcher and the street.
V3 City::camera( V3, V3 end, float ) const {
	return end;
}
float City::floor( V3 ) const {
	return 0;
}

namespace {
void require( bool ok, const char* message ) {
	if ( !ok )
		throw std::runtime_error( message );
}

// Stream through the compressed ORR2 archive without loading portrait data.
struct Archive {
	std::ifstream file{ "AliceSlop/Content/Orra/cast.orra", std::ios::binary };
	z_stream stream{};
	Bytef bytes[32768];
	Archive() {
		char header[8]{};
		require( file.read( header, 8 ) && !std::memcmp( header, "ORZ1", 4 ), "Expected compressed cast" );
		require( inflateInit( &stream ) == Z_OK, "Could not initialize zlib" );
	}
	~Archive() { inflateEnd( &stream ); }
	void read( void* p, unsigned size ) {
		stream.next_out = static_cast<Bytef*>( p );
		stream.avail_out = size;
		while ( stream.avail_out ) {
			if ( !stream.avail_in ) {
				file.read( reinterpret_cast<char*>( bytes ), sizeof bytes );
				require( file.gcount() > 0, "Unexpected end of cast" );
				stream.next_in = bytes;
				stream.avail_in = unsigned( file.gcount() );
			}
			const auto result = inflate( &stream, Z_NO_FLUSH );
			require( result == Z_OK || ( result == Z_STREAM_END && !stream.avail_out ), "Damaged cast" );
		}
	}
	void skip( unsigned bytesLeft ) {
		Bytef scratch[32768];
		while ( bytesLeft ) {
			auto n = std::min( bytesLeft, unsigned( sizeof scratch ) );
			read( scratch, n );
			bytesLeft -= n;
		}
	}
};

std::vector<V3> load() {
	Archive source;
	char tag[4];
	uint32_t count;
	source.read( tag, 4 );
	source.read( &count, 4 );
	require( !std::memcmp( tag, "ORR2", 4 ) && count < 4096, "Expected ORR2" );
	for ( unsigned i = 0; i < count; ++i ) {
		struct Part {
			char actor[32], name[16];
			uint32_t n, flags;
		} part;
		static_assert( sizeof part == 56 );
		source.read( &part, sizeof part );
		require( part.n && !( part.n % 3 ) && part.n < 16000000 && part.flags <= 3, "Invalid geometry" );
		if ( !std::strncmp( part.actor, "nell", 32 ) && !std::strncmp( part.name, "skirt", 16 ) ) {
			std::vector<V3> points;
			for ( unsigned j = 0; j < part.n; ++j ) {
				float row[10];
				source.read( row, sizeof row );
				points.push_back( V3{ row[0], row[1], row[2] } );
			}
			std::sort( points.begin(), points.end(), []( V3 a, V3 b ) {
				return a.x == b.x ? ( a.y == b.y ? a.z < b.z : a.y < b.y ) : a.x < b.x;
			} );
			points.erase(
				std::unique( points.begin(), points.end(), []( V3 a, V3 b ) { return simd_all( a == b ); } ),
				points.end() );
			return points;
		}
		source.skip( 40 * part.n + ( part.flags & 1 ? 2 * ( part.n / 3 ) : 0 ) +
					 ( part.flags & 2 ? 8 * part.n : 0 ) );
	}
	throw std::runtime_error( "Missing Nell skirt" );
}

struct Site {
	V3 bind;
	explicit Site( V3 p ) : bind( p ) {}
	V3 position( const Rig& r ) const { return clothSurface( r.skirt, bind ).cm; }
	float determinant( const Rig& r ) const { return clothSurface( r.skirt, bind ).determinant(); }
};

// Distances to inner leg proxies. A negative margin is a clipping risk.
// A clear sample does not establish triangle separation.
struct Segment {
	V3 start, span;
	float inv, radius, change;
	Segment( V3 a, V3 b, float r, float s )
		: start( a ), span( b - a ), inv( 1 / simd_length_squared( span ) ), radius( r ), change( s - r ) {}
	float gap( V3 p ) const {
		const float f = std::clamp( simd_dot( p - start, span ) * inv, 0.f, 1.f );
		return simd_length( p - start - f * span ) - radius - f * change;
	}
};

struct Check {
	float gap = 100, locked = 100, step = 0, peak = 0, swing = 0;
	float determinant = 1, lag = 0, residual = 0;
	int at = 0, fastTick = 0, fastGuide = 0, peakGuide = 0, peakTick = 0;
	V3 delta{}, peakOffset{};
	V3 worst{};
	void inspect( int n, const Rig& r, const std::vector<Site>& points ) {
		const M4 seat = simd_inverse( r.bones[0] );
		for ( int side = 0; side < 2; ++side ) {
			const float y = side ? 8.8f : -8.8f;
			const auto joint = [&]( int i, V4 p ) {
				return simd_mul( seat, simd_mul( r.bones[9 + side * 3 + i], p ) ).xyz;
			};
			const auto hip = joint( 0, V4{ 0, y, 86, 1 } );
			const auto knee = joint( 1, V4{ 1.2f, y, 49.3f, 1 } );
			const auto ankle = joint( 2, V4{ -.8f, y, 10, 1 } );
			const Segment thigh( knee, hip, 5.1f, 8.2f ), shin( knee, ankle, 5.1f, 6.1f );
			const auto distance = [&]( V3 p ) { return std::min( thigh.gap( p ), shin.gap( p ) ); };
			for ( const auto& site : points ) {
				const auto p = site.position( r );
				if ( !side ) {
					if ( site.bind.z >= 90 )
						require( simd_all( p == site.bind ), "Moving waistband" );
					else
						determinant = std::min( determinant, site.determinant( r ) );
				}
				const float d = distance( p );
				if ( d < gap ) {
					gap = d;
					worst = site.bind;
					at = n;
				}
				locked = std::min( locked, distance( site.bind ) );
			}
		}
	}
};

void route( const std::vector<Site>& points, bool sprint, int turn ) {
	City city;
	Cast cast;
	Rig rig, second, resting;
	Check test;
	const auto update = [&]( int n ) {
		const bool active = n >= 31 && n < 279;
		const float yaw = turn && n > 160 ? turn * float( M_PI_2 ) : .00075f * ( n + 1 );
		const auto input = active ? V2{ cosf( yaw ), sinf( yaw ) } : V2{};
		std::array<V4, 48> previous;
		std::copy_n( rig.skirt, 48, previous.begin() );
		rig.step( 1.f / 120, input, active && sprint, city, cast );
		second.step( 1.f / 120, input, active && sprint, city, cast );
		resting.step( 1.f / 120, V2{}, false, city, cast );
		second.pose( 7.9f );
		if ( n % 12 == 0 )
			second.pose( 0 );
		require( second.digest() == rig.digest(), "Sampling changed simulation" );
		for ( int i = 0; i < 48; i++ ) {
			const auto offset = rig.skirt[i];
			require( simd_all( offset == second.skirt[i] ) && std::isfinite( simd_length_squared( offset ) ),
					 "Invalid or divergent cloth" );
			if ( simd_length( offset.xyz ) > test.peak ) {
				test.peak = simd_length( offset.xyz );
				test.peakTick = n;
				test.peakGuide = i;
				test.peakOffset = offset.xyz;
			}
			if ( simd_distance( previous[i].xyz, offset.xyz ) > test.step ) {
				test.step = simd_distance( previous[i].xyz, offset.xyz );
				test.fastTick = n;
				test.fastGuide = i;
				test.delta = offset.xyz - previous[i].xyz;
			}
			if ( i >= 32 && !rig.speed && n > 279 ) {
				const float change = simd_distance( offset.xyz, resting.skirt[i].xyz );
				test.lag = std::max( test.lag, change );
				if ( n == 600 )
					test.residual = std::max( test.residual, change );
			}
		}
		test.swing = std::max( test.swing, simd_distance( rig.skirt[33].xyz, rig.skirt[47].xyz ) );
	};
	test.inspect( 0, rig, points );
	for ( int n = 1; n <= 600; n++ ) {
		update( n );
		if ( n % 3 == 0 )
			test.inspect( n, rig, points );
	}
	printf( "sprint %d turn %d locked %.2f cm gap %.2f cm tick %d (%.1f %.1f %.1f) peak %.2f cm step %.2f cm "
			"swing %.2f cm determinant %.3f lag %.2f residual %.4f cm\n",
			sprint, turn, test.locked, test.gap, test.at, test.worst.x, test.worst.y, test.worst.z, test.peak,
			test.step, test.swing, test.determinant, test.lag, test.residual );
	printf(
		"Peak at guide %d tick %d (%.2f %.2f %.2f) cm. Fastest at guide %d tick %d (%.2f %.2f %.2f) cm/tick\n",
		test.peakGuide, test.peakTick, test.peakOffset.x, test.peakOffset.y, test.peakOffset.z, test.fastGuide,
		test.fastTick, test.delta.x, test.delta.y, test.delta.z );
	require( test.locked < -1, "Test did not catch missing cloth" );
	require( test.gap > 0 && test.determinant > .25f, "Leg penetration or inverted cloth" );
	require( test.peak < 45 && test.step < 5 && test.swing > 5, "Frozen or unstable hem" );
	require( !rig.speed && test.lag > .5f && test.residual < .1f, "Missing follow through or recovery" );
}
} // namespace

int main() {
	const auto raw = load();
	require( raw.size() == 111785, "Unexpected skirt bind data" );
	std::vector<Site> points;
	for ( auto p : raw )
		points.emplace_back( p );
	route( points, false, 0 );
	route( points, false, 1 );
	route( points, true, -1 );
}
