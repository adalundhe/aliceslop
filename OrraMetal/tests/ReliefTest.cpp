#include "Game/Environment/StormRelief.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
using namespace orra;
using S = environment::StormRelief;
struct Triangle {
	V3 a, u, v, low, high;
	int material;
};
struct Hit {
	float t;
	int mat;
};
struct Station {
	std::vector<Triangle> faces;
	size_t tests{}, misses{};
	bool built{};
	void submit( const Mesh& m, V3 shift ) {
		// The second submission belongs to the movable leaf.
		built = true;
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			const auto get = [&]( int j ) { return m.vertices.at( m.indices.at( i + j ) ).p.xyz + shift; };
			const auto mat = int( m.vertices.at( m.indices.at( i ) ).p.w );
			// The receiving water surface is neither a masonry stop nor a plug.
			if ( mat == 48 )
				continue;
			V3 a = get( 0 ), b = get( 1 ), c = get( 2 ), lo = simd_min( a, simd_min( b, c ) ),
			   hi = simd_max( a, simd_max( b, c ) );
			if ( simd_any( lo > V3{ 3739, 3545, 5 } ) || simd_any( hi < V3{ 3402, 3260, -1035 } ) )
				continue;
			faces.push_back( { a, b - a, c - a, lo, hi, mat } );
		}
	}
	Hit intercept( V3 a, V3 b ) const {
		const auto d = b - a, lo = simd_min( a, b ), hi = simd_max( a, b );
		Hit best{ 2, 0 };
		for ( auto& f : faces ) {
			if ( simd_any( lo > f.high ) || simd_any( hi < f.low ) )
				continue;
			const auto w = simd_cross( d, f.v );
			const float den = simd_dot( f.u, w );
			if ( std::abs( den ) < 1.e-7f )
				continue;
			const auto t = a - f.a;
			const float x = simd_dot( t, w ) / den;
			if ( x < -.000001f || x > 1.000001f )
				continue;
			const auto k = simd_cross( t, f.u );
			const float y = simd_dot( d, k ) / den;
			if ( y < -.000001f || x + y > 1.000001f )
				continue;
			const float z = simd_dot( f.v, k ) / den;
			if ( z >= 0 && z <= 1 && z < best.t )
				best = { z, f.material };
		}
		return best;
	}
	void probe( V3 a, V3 b, int expect, const char* note ) {
		const auto h = intercept( a, b );
		++tests;
		if ( ( expect < 0 && h.mat != 0 ) || h.mat == expect )
			return;
		if ( ++misses > 12 )
			return;
		auto p = a + ( b - a ) * h.t;
		printf( "FAIL %s wanted %d saw %d at %.3f %.3f %.3f from %.3f %.3f %.3f\n", note, expect, h.mat, p.x,
				p.y, p.z, a.x, a.y, a.z );
	}
	void check() {
		assert( built && !faces.empty() );
		const auto& g = resources::StreetGrate::TwinBank.data;
		const float step = g.spanCm / g.ribsPerBank;
		for ( float hand : { -1.f, 1.f } ) {
			for ( int row = 0; row < 9; ++row ) {
				float f = ( row + .37f ) / 9;
				float y = hand * std::lerp( .5f * g.spineCm, .5f * g.depthCm, f );
				for ( unsigned i = 0; i < g.ribsPerBank; ++i ) {
					float x = ( i + .5f ) * step - .5f * g.spanCm + ( f - .5f ) * g.sweepCm;
					for ( float edge : { -.48f, -.25f, 0.f, .25f, .48f, .52f, .76f } ) {
						const float u = x + edge * g.footCm;
						if ( std::abs( u ) > .5f * g.spanCm - .01f )
							continue;
						const V3 t = S::grate + V3{ u, y, 0 };
						probe( t + V3{ 0, 0, 3 }, t - V3{ 0, 0, 109 }, std::abs( edge ) < .5f ? 44 : 0,
							   "twin bank" );
					}
				}
			}
			for ( float z : { -89.f, -85.f, -82.f, -71.f, -36.f, -31.f } ) {
				for ( float e : { 0.f, 14.f, 15.97f, 16.1f, 17.9f } ) {
					const V3 p{ 0, S::entry.y + hand * e, z };
					probe( p + V3{ S::approach.x - 7, 0, 0 }, p + V3{ S::entry.x + 7, 0, 0 },
						   e < S::approachWidth * .5f && z > S::approach.z && z < S::approachSoffit ? 0 : -1,
						   "catch" );
				}
			}
			for ( float x : { 0.f, 10.f, 30.f, 39.f, 40.2f, 41.9f } ) {
				for ( float z : { -27.f, -35.f, -49.f, -59.f, -63.f, -66.f } ) {
					const V3 p{ S::seat.x + x * hand, 0, z };
					probe( p + V3{ 0, S::crest.y + 3, 0 }, p + V3{ 0, S::seat.y + 1, 0 },
						   x < S::clear * .5f && z > S::crest.z ? 0 : -1, "weir" );
					if ( x < S::clear * .5f )
						probe( p + V3{ 0, S::seat.y, 0 }, p + V3{ 0, S::seat.y - 14, 0 }, 44, "plate" );
				}
			}
			for ( float z : { -87.f, -84.5f, -75.f, -24.f, -20.f, -18.5f } ) {
				V3 a{ S::seat.x + hand * 37, S::seat.y + 3, z };
				const bool open = z > S::seat.z && z < S::crown;
				if ( z != -84.5f && z != -20.f )
					probe( a, a - V3{ 0, 3.1f, 0 }, open ? 0 : -1, "sleeve" );
			}
		}
		for ( float axis : { -8.98f, -6.f, -3.f, 0.f, 3.f, 6.f, 8.98f } ) {
			for ( float x : { -11.96f, -10.f, -9.05f, -8.95f, 0.f, 4.f, 8.98f, 9.03f, 11.96f } ) {
				for ( V2 o : { V2{ x, axis }, V2{ axis, x } } ) {
					V3 a = simd_make_float3( S::lip.xy + o, S::lip.z + 2 );
					V3 b = simd_make_float3( a.xy, S::run.z + 2 );
					const bool open = std::abs( x ) < S::bore * .5f;
					probe( a, b, open ? 0 : 44, "bore" );
					if ( open )
						probe( b, b - V3{ 0, 0, 4 }, -1, "run" );
				}
			}
		}
		// A hole cut too large would be just as wrong as a plugged pipe.
		for ( float s : { -1.f, 1.f } )
			for ( float a : { -9.f, 0.f, 9.f } )
				for ( V2 d : { V2{ 12.1f * s, a }, V2{ a, 12.1f * s } } ) {
					V3 from = simd_make_float3( S::toe.xy + d, S::toe.z + 88 );
					probe( from, from - V3{ 0, 0, 45 }, -1, "barrel return" );
				}
	}
};
} // namespace
int main() {
	size_t bad = 0, taps = 0, seen = 0;
	for ( orra::V2 site :
		  { orra::V2{ 2, 0 }, orra::V2{ 3, 0 }, orra::V2{ 7, -2 }, orra::V2{ 3, 2 }, orra::V2{ 102, 0 } } ) {
		const int x = site.x, y = site.y;
		const auto r = orra::City::reach( x, y );
		if ( !S::present( x, y, r ) )
			continue;
		const orra::V3 low{ x * orra::City::block, y * orra::City::block, 0 };
		for ( int lod : { 0, 1 } ) {
			Station s;
			orra::City city;
			city.stream( low + orra::V3{ 2500, 2500 + lod * orra::City::block, 0 },
						 [&]( const orra::City::Parcel& p, const orra::Mesh& mesh ) {
							 if ( p.x != x || p.y != y )
								 return;
							 assert( p.lod == lod );
							 s.submit( mesh, p.origin - low );
							 s.submit( city.stormLeaf( p ), S::shaft );
						 } );
			s.check();
			++seen;
			bad += s.misses;
			taps += s.tests;
			std::printf( "Collector (%d,%d) L%d %zu triangles %zu tests, %zu off\n", x, y, lod, s.faces.size(),
						 s.tests, s.misses );
		}
	}
	std::printf( "Collector %zu views %zu rays %zu errors\n", seen, taps, bad );
	assert( seen == 6 && bad == 0 );
}
