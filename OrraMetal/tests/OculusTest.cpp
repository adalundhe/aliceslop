#include "Game/City/City.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <set>
#include <vector>
using namespace orra;
namespace {
using Tri = std::array<V2, 3>;
float det( V2 a, V2 b ) {
	return a.x * b.y - b.x * a.y;
}
struct Arc {
	V3 spring, across;
	float radius, rise;
	std::vector<Tri> panels;
	std::set<int> pigments;
	unsigned tint = 0, metal = 0;
	double area = 0, light = 0;
	V3 normal() const { return simd_cross( across, V3{ 0, 0, 1 } ); }
	Arc( V3 p, V3 a, float r, float h ) : spring( p ), across( a ), radius( r ), rise( h ) {}
	V2 local( V3 p ) const {
		auto d = p - spring;
		return V2{ simd_dot( d, across ), d.z };
	}
	void add( const Vertex& a, const Vertex& b, const Vertex& c ) {
		const float depth = simd_dot( a.p.xyz - spring, normal() );
		const V2 p = local( a.p.xyz );
		if ( p.y < -.002f || p.y > rise + .002f || std::abs( p.x ) > radius + .002f )
			return;
		if ( a.p.w == 44.f && a.uv.w <= -4.f && depth > 0.f && depth < 10.f ) {
			++metal;
			return;
		}
		if ( a.p.w != 45 || std::abs( depth ) > .001f )
			return;
		const V2 q = local( b.p.xyz ), r = local( c.p.xyz );
		if ( q.y < -.002f || r.y < -.002f )
			return;
		assert( simd_dot( a.n.xyz, normal() ) > .9999f );
		const float signedArea = .5f * det( q - p, r - p );
		assert( signedArea > 0.f );
		panels.push_back( { p, q, r } );
		const V2 eye{ 0, rise * .61f };
		const bool inside = std::max( { simd_distance( p, eye ), simd_distance( q, eye ),
										simd_distance( r, eye ) } ) < rise * .232f;
		area += signedArea;
		for ( auto v : { a, b, c } ) {
			assert( v.p.w == 45 && v.c.w > 0 && v.c.w < 2 && v.uv.w == 0 && v.uv.z == 0 );
			assert( std::isfinite( simd_reduce_add( v.n + v.uv + v.p + v.c ) ) );
			light += double( signedArea ) * v.c.w * simd_dot( v.c.xyz, V3{ .2126f, .7152f, .0722f } ) / 3.;
			if ( !inside )
				continue;
			auto ratio = v.c.xyz / simd_reduce_add( v.c.xyz );
			pigments.insert( int( std::round( 100 * ratio.x ) ) * 1024 + int( std::round( 100 * ratio.z ) ) );
			auto u = v.uv.xy * V2{ 2.2f, 2.6f };
			const V2 cell{ std::floor( u.x ), std::floor( u.y ) };
			assert( simd_reduce_max( simd_abs( ( u - cell ) - .5f ) ) <= .406f );
			++tint;
		}
	}
	void close() const {
		// Independent trapezoidal integration of the original arch.
		double plan = 0;
		V2 last{ radius, 0 };
		for ( int i = -5; i <= 6; ++i ) {
			const double t = i / 6., s = 1 - std::abs( t );
			V2 v{ float( -radius * t * ( 1 + s ) ), float( rise * s * ( 1.24 - .24 * s ) ) };
			plan += ( last.x - v.x ) * ( last.y + v.y ) * .5;
			last = v;
		}
		assert( std::abs( area - plan ) < plan * .0001 && light > 0. );
		assert( panels.size() == 157 && tint == 360 && pigments.size() >= 4 && metal >= 384 );
		unsigned open = 0, overlap = 0;
		for ( int y = 0; y < 81; ++y )
			for ( int x = 0; x < 77; ++x ) {
				const V2 test{ ( 2 * ( x + .1637f ) / 77.f - 1 ) * radius, ( y + .531f ) / 81.f * rise };
				unsigned count = 0;
				bool edge = false;
				for ( const auto& t : panels ) {
					const float d = det( t[1] - t[0], t[2] - t[0] );
					const float s = det( test - t[0], t[2] - t[0] ) / d,
								u = det( t[1] - t[0], test - t[0] ) / d;
					const float m = std::min( { s, u, 1 - s - u } );
					if ( std::abs( m ) < 1e-5f )
						edge = true;
					count += m >= 0;
				}
				if ( edge )
					continue;
				if ( simd_distance( test, V2{ 0, .61f * rise } ) < .33f * rise && !count )
					++open;
				overlap += count > 1;
			}
		assert( !open && !overlap );
		std::printf( "Eye (%.0f %.0f %.0f) %.2f cm2, %zu colours, %u iron, %.5f relative flux.\n", spring.x,
					 spring.y, spring.z, area, pigments.size(), metal, light / plan );
	}
};
std::array<Arc, 8> frontage() {
	const V3 right{ 1, 0, 0 }, left{ -1, 0, 0 }, returnEnd{ 0, -1, 0 };
	return { Arc( V3{ 928, -641, 186 }, returnEnd, 83, 71 ), Arc( V3{ 1104, -526, 182 }, left, 141, 82 ),
			 Arc( V3{ 1456, -526, 182 }, left, 141, 82 ),	 Arc( V3{ 1376, 1166, 266 }, right, 151, 147 ),
			 Arc( V3{ 1838, 1166, 266 }, right, 151, 147 ),	 Arc( V3{ 2300, 1166, 266 }, right, 151, 147 ),
			 Arc( V3{ 2762, 1166, 266 }, right, 151, 147 ),	 Arc( V3{ 3224, 1166, 266 }, right, 151, 147 ) };
}
void observe( int x, int y ) {
	const V3 base{ x * City::block, y * City::block, 0 };
	bool bell = !x && !y;
	auto old = frontage();
	City city;
	for ( int lod : { 0, 1, 2 } ) {
		auto arc = frontage();
		bool visited = false;
		unsigned crowns = 0, lamps = 0;
		city.stream(
			base + V3{ 2500 + lod * City::block, 2500, 0 }, [&]( const City::Parcel& p, const Mesh& m ) {
				if ( p.x != x || p.y != y )
					return;
				assert( !visited && p.lod == lod );
				visited = true;
				for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
					auto at = [&]( int j ) -> const Vertex& { return m.vertices.at( m.indices.at( i + j ) ); };
					const auto& a = at( 0 );
					if ( a.p.w == 44 && a.uv.w <= -4.f && std::abs( a.p.z - 294.58f ) < .7f )
						++crowns;
					if ( a.p.w == 45 && a.uv.w < 0 ) {
						assert( a.c.w >= 2 );
						++lamps;
					}
					if ( bell && ( a.p.w == 44 || a.p.w == 45 ) )
						for ( auto& window : arc )
							window.add( a, at( 1 ), at( 2 ) );
				}
			} );
		assert( visited );
		if ( !bell ) {
			if ( lod == 0 )
				assert( crowns > 0 );
			if ( lod >= 2 )
				assert( crowns == 0 );
			std::printf( "Signed mews %d %d, level %d, iron %u, linked lights %u.\n", x, y, lod, crowns,
						 lamps );
			continue;
		}
		if ( lod == 2 ) {
			for ( const auto& f : arc )
				assert( f.panels.empty() );
			continue;
		}
		assert( lamps > 0 );
		for ( size_t j = 0; j < arc.size(); ++j ) {
			arc[j].close();
			if ( lod ) {
				assert( old[j].light == arc[j].light );
				assert( old[j].pigments == arc[j].pigments );
			}
		}
		old = arc;
	}
}
} // namespace
int main() {
	observe( 0, 0 );
	observe( 0, 1 );
	observe( -1, -2 );
}
