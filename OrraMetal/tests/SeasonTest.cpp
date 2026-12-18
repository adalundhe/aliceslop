// Link as PlaneTest. Exercise the emitted mesh on signed planting sites.
// No time, observer, rain, day/night clock or live asset rebinding.
#include "Game/City/YewWind.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace orra;
namespace {
namespace dates = orra::resources::Phenology;
using Tree = yew::Tree;
using Date = planting::Date;

Mesh treeAt( const Tree& tree, unsigned level, const Date& date ) {
	Mesh mesh;
	tree.appendPlane(
		mesh, level,
		[]( V3 p, V3 n, V3 c, bool wood ) {
			return Vertex{ simd_make_float4( p, wood ? 47.f : 40.f ),
						   simd_make_float4( n, wood ? .76f : .58f ),
						   simd_make_float4( c, 0 ),
						   {} };
		},
		date );
	return mesh;
}

bool same( const Vertex& a, const Vertex& b ) {
	return simd_equal( a.p, b.p ) && simd_equal( a.n, b.n ) && simd_equal( a.c, b.c ) &&
		   simd_equal( a.uv, b.uv );
}

bool identical( const Mesh& a, const Mesh& b ) {
	return a.indices == b.indices &&
		   std::equal( a.vertices.begin(), a.vertices.end(), b.vertices.begin(), b.vertices.end(), same );
}

// Compare the indexed wood in submission order. Losing the outer spurs
// is a failure even if the grip and four hinge pivots are still present.
bool sameWood( const Mesh& a, const Mesh& b ) {
	size_t n = 0;
	for ( auto i : a.indices ) {
		const auto& v = a.vertices.at( i );
		if ( v.n.w == .58f )
			continue;
		while ( n < b.indices.size() && b.vertices.at( b.indices[n] ).n.w == .58f )
			++n;
		if ( n == b.indices.size() || !same( v, b.vertices.at( b.indices[n++] ) ) )
			return false;
	}
	while ( n < b.indices.size() )
		if ( b.vertices.at( b.indices[n++] ).n.w != .58f )
			return false;
	return true;
}

struct Census {
	unsigned leaves = 0, pivots = 0, occupied = 0;
	Census( const Tree& t, const Mesh& m, bool wind, unsigned cap ) {
		assert( !m.indices.empty() && m.indices.size() <= cap * 3 && m.indices.size() % 3 == 0 );
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			const auto& a = m.vertices.at( m.indices[i] );
			const auto& b = m.vertices.at( m.indices[i + 1] );
			const auto& c = m.vertices.at( m.indices[i + 2] );
			const V3 ab = b.p.xyz - a.p.xyz, ac = c.p.xyz - a.p.xyz;
			assert( simd_length( simd_cross( ab, ac ) ) > .0001f );
			assert( a.n.w == b.n.w && b.n.w == c.n.w );
			assert( a.uv.w == b.uv.w && b.uv.w == c.uv.w );
			assert( a.n.w == .58f || a.n.w == .76f );
			if ( a.n.w == .58f ) {
				++leaves;
				if ( wind ) {
					assert( a.uv.w >= 1 && a.uv.w <= 4 );
					occupied |= 1u << ( unsigned( a.uv.w ) - 1 );
				}
			}
		}
		std::array<V3, 4> pivot;
		for ( unsigned k = 0; k < 4; ++k )
			pivot[k] = t.bud( k ).pivot;
		for ( const auto& v : m.vertices ) {
			assert( std::isfinite( simd_reduce_add( v.p + v.c + v.n + v.uv ) ) );
			assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .0001f && v.c.w == 0 );
			// The sloping bole's low-detail foot ring penetrates the ground by up to .63 cm.
			assert( simd_length( v.p.xy ) < 300 && v.p.z > -.7f );
			if ( wind ) {
				assert( v.p.w == 34 && v.uv.w >= 1 && v.uv.w <= 4 );
				const unsigned k = unsigned( v.uv.w ) - 1;
				const float r = .25f * simd_distance( v.p.xyz, pivot.at( k ) );
				assert( simd_length( v.p.xy ) + r < 300 && v.p.z - r > 590 && v.p.z + r < 1250 );
				if ( simd_equal( v.p.xyz, pivot[k] ) )
					pivots |= 1u << k;
			} else {
				assert( v.uv.w == 0 && v.p.w == ( v.n.w == .76f ? 47 : 40 ) );
				if ( v.n.w == .58f )
					assert( v.p.z > 400 );
				for ( unsigned k = 0; k < 4; ++k )
					if ( simd_equal( v.p.xyz, pivot[k] ) )
						pivots |= 1u << k;
			}
		}
		assert( pivots == 15 );
	}
};

void datesAndShape( const Tree& t, unsigned& varied ) {
	const auto summer = treeAt( t, 0, dates::Estuary ), street = treeAt( t, 1, dates::Estuary );
	const auto branches = t.sprays();
	const auto yew = Tree::at( t.world );
	const auto needles = yew.sprays();
	for ( const Date& date : dates::all ) {
		assert( &date == dates::find( date.uuid ) );
		const auto near = treeAt( t, 0, date ), mid = treeAt( t, 1, date );
		const auto far = treeAt( t, 2, date ), moving = t.sprays( date );
		const Census a( t, near, false, 1744 ), b( t, mid, false, 656 );
		const Census c( t, far, false, 124 ), d( t, moving, true, 408 );
		assert( sameWood( summer, near ) && sameWood( street, mid ) && sameWood( branches, moving ) );
		assert( identical( far, treeAt( t, 3, date ) ) && identical( needles, yew.sprays( date ) ) );
		assert( a.leaves % 70 == 0 && d.leaves % 24 == 0 );
		const unsigned lower = a.leaves / 70, upper = std::popcount( d.occupied );
		assert( b.leaves == 16 * lower + 20 * upper );
		assert( c.leaves >= 10 * upper && ( c.leaves - 10 * upper ) % 8 == 0 );
		const auto mass = ( c.leaves - 10 * upper ) / 8;
		assert( mass <= 4 && mass <= lower && lower <= 4 * mass );
		const auto s = planting::season( t.traits(), date );
		for ( unsigned blade = 0; blade < 10; ++blade ) {
			const auto key = blade << 12;
			assert( planting::lift( s, key, true ) == 1 );
			const float height = planting::lift( s, key, false );
			assert( height > .1f && height <= 1 );
			if ( &date == &dates::January )
				assert( height < 1 );
		}
		if ( &date == &dates::January ) {
			assert( !( a.leaves || b.leaves || c.leaves || d.leaves ) );
			assert( s.roseBloom && !s.roseFruit && !s.irisBloom && !s.irisPod && s.irisGrowth == 0 );
			assert( near.indices.size() == 694 * 3 && moving.indices.size() == 120 * 3 );
			assert( !s.ribwortBloom && s.seedLeft > 0 && s.seedLeft < 1 );
			auto lost = moving;
			lost.indices.resize( lost.indices.size() - 3 );
			assert( !sameWood( lost, branches ) );
		} else if ( &date == &dates::Estuary ) {
			assert( a.leaves == 1050 && b.leaves == 320 && c.leaves == 72 && d.leaves == 288 );
			assert( s.irisBloom && !s.irisPod && s.roseFruit && !s.roseBloom && s.irisGrowth == 1 );
			assert( s.grassLift == 1 && s.ribwortBloom && s.seedLeft == 0 );
			assert( identical( moving, branches ) && identical( near, summer ) );
		} else if ( &date == &dates::April ) {
			assert( !s.irisBloom && s.roseFruit && !s.roseBloom && s.irisGrowth > 0 && s.irisGrowth < 1 );
			if ( a.leaves && a.leaves < 1050 )
				varied |= 1;
		} else if ( &date == &dates::August ) {
			assert( s.irisPod && !s.irisBloom && !s.roseFruit && !s.roseBloom );
		} else if ( &date == &dates::November ) {
			assert( s.irisLoss > 0 && !s.irisBloom && !s.roseFruit && !s.roseBloom );
			if ( a.leaves && a.leaves < 1050 )
				varied |= 2;
		}
	}
}
} // namespace

int main() {
	unsigned visited = 0, varied = 0;
	for ( int y = -10; y < 10 && visited < 20; ++y )
		for ( int x = -10; x < 10 && visited < 20; ++x ) {
			const auto tree =
				Tree::avenue( V3{ x * City::block, y * City::block, 0 }, City::forecourt( x, y ) );
			if ( !tree )
				continue;
			datesAndShape( *tree, varied );
			++visited;
		}
	assert( visited == 20 && varied == 3 );
	std::printf( "%u planted forecourts over %zu authored dates\n", visited, dates::all.size() );
}
