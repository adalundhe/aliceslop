// Measure the actual closed blades by edge adjacency. No dependence on
// the order of their indices or on the plant construction helpers.
#include "Game/City/City.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

using namespace orra;
namespace {
using Index = uint32_t;
using Sample = std::array<float, 9>;
using Profile = std::set<Sample>;

struct End {
	V3 tip, a, b, rib;
	bool raised() const {
		const auto centre = .5f * ( a + b );
		const float width = simd_distance( a, b ), lift = simd_distance( centre, rib );
		return width > 2.28f && width < 3.4f && lift > .15f * width && lift < .22f * width;
	}
	bool rolls() const {
		const auto centre = .5f * ( a + b );
		return centre.z > 13 && centre.z - tip.z > 6.8f && simd_distance( centre.xy, tip.xy ) > 9.8f;
	}
};

struct Tear {
	V3 first, second, face, back;
	bool open() const {
		const V3 cleft = .5f * ( face + back );
		return simd_distance( face, back ) > .52f && simd_distance( face, back ) < .95f && first.z > second.z &&
			   second.z > cleft.z + 2 && simd_distance( first, second ) > 2;
	}
};

struct Survey {
	std::map<Index, std::set<Index>> next;
	std::set<Index> roots;
	Profile samples;
	unsigned faces = 0, torn = 0, bent = 0;

	void census( const Mesh& m ) {
		std::set<std::pair<Index, Index>> edges;
		auto leaf = []( const Vertex& a ) { return a.p.w == 40 && a.n.w == .54f; };
		for ( size_t k = 0; k < m.indices.size(); k += 3 ) {
			const auto* t = m.indices.data() + k;
			if ( !leaf( m.vertices.at( t[0] ) ) )
				continue;
			++faces;
			for ( unsigned j = 0; j < 3; ++j ) {
				const auto& v = m.vertices.at( t[j] );
				assert( leaf( v ) && !v.uv.w && !v.uv.z && !v.c.w );
				const auto a = t[j], b = t[( j + 1 ) % 3];
				assert( edges.emplace( a, b ).second );
				next[a].insert( b );
				if ( v.p.z == -61 )
					roots.insert( a );
			}
		}
		for ( auto [a, b] : edges )
			assert( edges.contains( { b, a } ) );
	}

	void inspect( const Mesh& m, V3 offset, const City::Reach& water, std::span<const City::Boundary> bounds,
				  bool close ) {
		auto point = [&]( Index i ) { return V3( m.vertices.at( i ).p.xyz + offset ); };
		auto normal = [&]( Index i ) { return V3( m.vertices.at( i ).n.xyz ); };
		std::set<Index> all;
		unsigned beds = 0;
		for ( const auto& bed : bounds ) {
			if ( bed.matter != City::Matter::Stone || bed.centre.z - bed.half.z != -75 ||
				 std::min( bed.half.x, bed.half.y ) != 6 || std::max( bed.half.x, bed.half.y ) > 17 )
				continue;
			++beds;
			unsigned n = 0, hooks = 0, injuries = 0;
			for ( auto root : roots ) {
				if ( !simd_all( simd_abs( point( root ) - bed.centre ) < bed.half ) )
					continue;
				++n;
				std::vector<Index> open{ root };
				std::set<Index> organ;
				std::vector<Index> ends;
				while ( !open.empty() ) {
					const auto i = open.back();
					open.pop_back();
					if ( !organ.insert( i ).second )
						continue;
					assert( all.insert( i ).second );
					const auto p = point( i );
					const auto& v = m.vertices.at( i );
					assert( water.wet( p.xy ) && !water.bridge( p.x ) && p.z >= -61 && p.z < 92 );
					if ( bed.half.x == 6 )
						assert( p.x < water.west + 60 && p.x > water.west + 14 );
					else
						assert( p.y >= 1764 && p.y < 1810 && p.x < 2220 );
					samples.insert( { p.x, p.y, p.z, v.n.x, v.n.y, v.n.z, v.c.x, v.c.y, v.c.z } );
					if ( i != root && next.at( i ).size() == 3 )
						ends.push_back( i );
					for ( auto j : next.at( i ) )
						open.push_back( j );
				}
				assert( organ.size() == ( close ? 11u : 8u ) && ends.size() == 1 );
				const auto tip = ends[0];
				const auto& ring = next.at( tip );
				bool cleft = false;
				// Opposed faces meet at the bottom of a cut. The second
				// lip touches both of them but does not touch the first.
				for ( auto a : ring )
					for ( auto b : ring )
						if ( a < b && simd_dot( normal( a ), normal( b ) ) < -.999f ) {
							for ( auto c : next.at( a ) ) {
								if ( c == tip || ring.contains( c ) || !next.at( b ).contains( c ) )
									continue;
								Tear cut{ point( tip ), point( c ), point( a ), point( b ) };
								assert( !cleft && cut.open() );
								cut.face = cut.back;
								assert( !cut.open() );
								cleft = true;
							}
						}
				if ( cleft ) {
					++injuries;
					continue;
				}
				// The longest chord of the terminal ring joins the two
				// margins. Measure carriage and keel in three dimensions.
				auto it = ring.begin();
				std::array<V3, 3> section{ point( *it++ ), point( *it++ ), point( *it ) };
				auto width = [&]( int i ) {
					return simd_distance( section[( i + 1 ) % 3], section[( i + 2 ) % 3] );
				};
				int ridge = width( 0 ) > width( 1 ) ? 0 : 1;
				if ( width( 2 ) > width( ridge ) )
					ridge = 2;
				End end{ point( tip ), section[( ridge + 1 ) % 3], section[( ridge + 2 ) % 3], section[ridge] };
				assert( end.raised() );
				if ( end.rolls() ) {
					++hooks;
					end.tip.z += 32;
					assert( !end.rolls() );
				}
				end.rib = .5f * ( end.a + end.b );
				assert( !end.raised() );
			}
			assert( n == 9 && hooks >= 1 && hooks <= 2 && injuries <= 1 );
			torn += injuries;
			bent += hooks;
		}
		assert( beds == 11 && roots.size() == 99 && all.size() == 99 * ( close ? 11u : 8u ) );
	}
};

Profile survey( int x, int y, unsigned flowers, unsigned& tears ) {
	const V3 base{ x * City::block, y * City::block, 0 };
	Profile near;
	City city;
	unsigned cuts = 0, bends = 0;
	for ( int lod : { 0, 1, 2 } ) {
		bool seen = false;
		const auto eye = base + V3{ 2500 - lod * City::block, 2500, 0 };
		city.stream( eye, [&]( const City::Parcel& p, const Mesh& m ) {
			if ( p.x != x || p.y != y )
				return;
			assert( !seen && p.lod == lod );
			seen = true;
			Survey view;
			view.census( m );
			if ( lod == 2 ) {
				assert( view.roots.empty() && !view.faces );
				return;
			}
			if ( !City::hasBasin( x, y ) ) {
				// Bell's two gutters share the organ finish but have no
				// submerged root, scape or terrestrial fan.
				assert( x == 0 && y == 0 && view.roots.empty() && view.faces == 896 );
				return;
			}
			view.inspect( m, p.origin - base, City::reach( x, y ), city.boundaries( p ), !lod );
			assert( view.faces == 99 * ( lod ? 12u : 18u ) + 96 * flowers );
			if ( lod ) {
				assert( std::includes( near.begin(), near.end(), view.samples.begin(), view.samples.end() ) );
				assert( cuts == view.torn && bends == view.bent );
			} else {
				near = view.samples;
				cuts = view.torn;
				bends = view.bent;
				tears += cuts;
			}
			std::printf( "Iris %d,%d level %d, %u rolled tips, %u splits, %u organ triangles\n", x, y, lod,
						 view.bent, view.torn, view.faces );
		} );
		assert( seen );
	}
	return near;
}
} // namespace

int main() {
	unsigned tears = 0;
	const auto initial = survey( 2, 0, 8, tears );
	assert( !initial.empty() );
	assert( survey( 3, 0, 9, tears ) != initial );
	assert( survey( 199, 0, 6, tears ) != initial );
	assert( survey( 7, -2, 8, tears ) != initial );
	assert( tears > 0 );
	assert( survey( 0, 0, 0, tears ).empty() );
}
