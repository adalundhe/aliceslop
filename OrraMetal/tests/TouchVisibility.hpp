#pragma once
#include "tests/TouchGeometry.hpp"
#include <cstdint>

namespace orra::touchTest {
constexpr int width = 3840, height = 2160;
constexpr float farDepth = 1.e6f;
inline V3 screen( V4 clip ) {
	return { ( clip.x / clip.w + 1.f ) * .5f * width, ( 1.f - clip.y / clip.w ) * .5f * height, clip.w };
}
// Full-size depth at opaque sample centres in the projected hand box.
// A mask or finger ordering alone gives no credit for a moving hair.
struct Footprint {
	unsigned ahead = 0, behind = 0, gap = 0, contact = 0, carried = 0, visible = 0;
	unsigned bank = 0;
	bool dormant = false;
	float moved = 0;
	bool throughGap() const {
		for ( unsigned i = 1; i < 4; ++i ) {
			unsigned a = 1u << i, b = 2u << i;
			if ( ( gap & a ) && ( ( ( ahead & a ) && ( behind & b ) ) || ( ( ahead & b ) && ( behind & a ) ) ) )
				return true;
		}
		return false;
	}
};
struct Pixel {
	float opaque = farDepth, nearest = farDepth, bridge = farDepth;
	int finger = -1;
	unsigned slot = UINT32_MAX, gap = 0;
};
class Visibility {
	int left, top, w, h;
	float focal;
	std::vector<Pixel> pixels;
	Pixel& at( int x, int y ) { return pixels[( x - left ) + ( y - top ) * w]; }
	// Rasterize the actual triangles, including both sides of each
	// projected ribbon. Clip each scanline to the triangle first.
	template <class Write> void raster( V3 a, V3 b, V3 c, Write write ) {
		if ( std::max( { a.x, b.x, c.x } ) < left + .5f || std::min( { a.x, b.x, c.x } ) >= left + w ||
			 std::max( { a.y, b.y, c.y } ) < top + .5f || std::min( { a.y, b.y, c.y } ) >= top + h ||
			 std::min( { a.z, b.z, c.z } ) <= 0.f )
			return;
		if ( a.y > b.y )
			std::swap( a, b );
		if ( b.y > c.y )
			std::swap( b, c );
		if ( a.y > b.y )
			std::swap( a, b );
		int y0 = std::max( top, int( std::ceil( a.y - .5f ) ) ),
			y1 = std::min( top + h, int( std::ceil( c.y - .5f ) ) );
		if ( y0 >= y1 )
			return;
		a.z = 1.f / a.z;
		b.z = 1.f / b.z;
		c.z = 1.f / c.z;
		auto intercept = []( V3 s, V3 t, float y ) -> V2 {
			return s.xz + ( t.xz - s.xz ) * ( ( y - s.y ) / ( t.y - s.y ) );
		};
		for ( int y = y0; y < y1; ++y ) {
			auto p = intercept( a, c, y + .5f );
			auto q = y + .5f < b.y ? intercept( a, b, y + .5f ) : intercept( b, c, y + .5f );
			if ( q.x < p.x )
				std::swap( p, q );
			int x0 = std::max( left, int( std::ceil( p.x - .5f ) ) ),
				x1 = std::min( left + w, int( std::ceil( q.x - .5f ) ) );
			if ( x0 >= x1 )
				continue;
			float slope = ( q.y - p.y ) / ( q.x - p.x );
			for ( int x = x0; x < x1; ++x )
				write( at( x, y ), 1.f / ( p.y + ( x + .5f - p.x ) * slope ) );
		}
	}

public:
	Visibility( const Bounds& box, float scale ) : focal( scale ) {
		left = std::clamp( int( std::floor( box.low.x ) ) - 8, 0, width );
		top = std::clamp( int( std::floor( box.low.y ) ) - 8, 0, height );
		w = std::clamp( int( std::ceil( box.high.x ) ) + 8, left, width ) - left;
		h = std::clamp( int( std::ceil( box.high.y ) ) + 8, top, height ) - top;
		pixels.resize( size_t( w ) * h );
	}
	void opaque( V3 a, V3 b, V3 c, int finger ) {
		raster( a, b, c, [&]( Pixel& s, float z ) {
			if ( z < s.opaque ) {
				s.opaque = z;
				s.finger = finger;
			}
		} );
	}
	void gaps() {
		// Trace clear intervals between distinct adjacent visible digits.
		// Keep a local depth reference so a distant lock is never credited.
		for ( bool vertical : { false, true } )
			for ( int k = 0; k < ( vertical ? w : h ); ++k ) {
				auto cell = [&]( int j ) -> Pixel& {
					return at( left + ( vertical ? k : j ), top + ( vertical ? j : k ) );
				};
				int last = -1;
				for ( int j = 0; j < ( vertical ? h : w ); ++j ) {
					const auto& b = cell( j );
					if ( b.finger <= 0 )
						continue;
					if ( last >= 0 && last + 1 < j ) {
						auto& a = cell( last );
						float mean = .5f * ( a.opaque + b.opaque );
						if ( std::abs( a.finger - b.finger ) == 1 && ( j - last ) * mean / focal < 3.1f ) {
							unsigned gap = 1u << std::min( a.finger, b.finger );
							for ( int i = last + 1; i < j; ++i ) {
								auto& p = cell( i );
								float d = std::lerp( a.opaque, b.opaque, float( i - last ) / ( j - last ) );
								if ( d < p.bridge && p.finger < 0 ) {
									p.gap = gap;
									p.bridge = d;
								}
							}
						}
					}
					last = j;
				}
			}
	}
	void ribbon( const V3 ( &a )[2], const V3 ( &b )[2], unsigned id, Footprint& path ) {
		auto record = [&]( Pixel& s, float z ) {
			if ( s.finger > 0 && z > s.opaque + .01f && z < s.opaque + 1.6f )
				path.behind |= 1u << s.finger;
			if ( z < s.opaque && z < s.nearest ) {
				s.nearest = z;
				s.slot = id;
			}
		};
		raster( a[0], b[0], a[1], record );
		raster( a[1], b[0], b[1], record );
	}
	template <class Callback> void collect( Callback&& apply ) const {
		for ( const auto& p : pixels )
			if ( p.slot != UINT32_MAX )
				apply( p );
	}
	bool exposed( V3 p ) const {
		int x = int( std::floor( p.x ) ), y = int( std::floor( p.y ) );
		if ( x < left || x >= left + w || y < top || y >= top + h )
			return false;
		const auto& s = pixels[( x - left ) + ( y - top ) * w];
		return p.z <= std::min( s.opaque, s.nearest ) + .025f;
	}
};
inline void visibilityControls() {
	Visibility v( { V3{ 0, 0, 0 }, V3{ 32, 32, 1 } }, 1000 );
	auto pad = [&]( int d, float y ) {
		V3 a{ 1, y, 100 }, b{ 30, y, 100 }, c{ 30, y + 8, 100 }, e{ 1, y + 8, 100 };
		v.opaque( a, b, c, d );
		v.opaque( a, c, e, d );
	};
	pad( 1, 2 );
	pad( 2, 19 );
	v.gaps();
	const V3 a[] = { { 15, 2, 99.5f }, { 17, 2, 99.5f } }, b[] = { { 15, 26, 100.5f }, { 17, 26, 100.5f } };
	Footprint path;
	v.ribbon( a, b, 0, path );
	v.collect( [&]( const Pixel& p ) {
		if ( p.finger > 0 )
			path.ahead |= 1u << p.finger;
		if ( std::abs( p.nearest - p.bridge ) < .5f )
			path.gap |= p.gap;
	} );
	require( path.throughGap(), "Missed a true depth crossing" );
	path.behind = 0;
	require( !path.throughGap(), "Hair in front of both pads counted as interleaving" );
}
} // namespace orra::touchTest
