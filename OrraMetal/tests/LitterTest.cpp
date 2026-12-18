// Link with City.o. Recover support, leaves and loss from the submitted
// index buffer. No calls to Mason or to the variation generator.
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
using Point = std::array<float, 4>;
using Tri = std::array<V3, 3>;
using Points = std::set<Point>;

struct Patch {
	bool panels, quay;
	float wall;
	std::vector<Tri> earth;
	std::vector<V3> roots, backs, ribs, tissue;
	std::vector<V2> stone;
	std::map<uint32_t, unsigned> veins;
	Points surface;
	unsigned count = 0, sprays = 0, grass = 0, chips = 0, leaf = 0;
	Patch( int x, int y )
		: panels( !x && !y ), quay( City::reach( x, y ).left > 0 ), wall( panels ? 527.5f
																		  : quay ? 789.5f
																				 : 540.f ) {}
	float s( V3 p ) const { return quay ? p.y : p.x; }
	float d( V3 p ) const { return wall - ( quay ? p.x : p.y ); }
	bool clear( V3 p ) const {
		if ( !( d( p ) >= -1.3f && d( p ) <= 48.1f && p.z >= .125f && p.z < 18 ) )
			return false;
		if ( quay )
			return std::abs( p.y - 2535 ) < 248;
		if ( !panels )
			return std::abs( p.x - 1050 ) < 375;
		for ( float x : { 564.f, 820.f, 1332.f } )
			if ( std::abs( p.x - x ) < 62.5f )
				return true;
		return false;
	}

	// Height of the actual deposited bed. Do this even at the remote
	// negative corner where a local fraction may be rounded in world cm.
	float bed( V3 point ) const {
		auto cross = []( V2 a, V2 b ) { return a.x * b.y - a.y * b.x; };
		for ( auto [a, b, c] : earth ) {
			const V3 u = b - a, v = c - a, p = point - a;
			const float determinant = cross( u.xy, v.xy );
			const float x = cross( p.xy, v.xy ) / determinant, y = cross( u.xy, p.xy ) / determinant;
			if ( x >= -.0001f && y >= -.0001f && x + y <= 1.0001f )
				return a.z + x * u.z + y * v.z;
		}
		return -1000.f;
	}
	bool seated( std::span<const City::Boundary> bounds ) const {
		if ( backs.empty() || ribs.empty() )
			return false;
		for ( auto p : backs ) {
			bool backing = false;
			for ( auto interval : stone )
				backing |= s( p ) >= interval.x && s( p ) <= interval.y;
			if ( !backing )
				return false;
		}
		for ( const auto& pt : surface ) {
			const V3 p{ pt[0], pt[1], pt[2] };
			if ( !clear( p ) )
				return false;
			bool paving = false;
			for ( const auto& bound : bounds )
				if ( bound.streetReceiver && bound.centre.z + bound.half.z == 0 )
					paving |= simd_all( simd_abs( p.xy - bound.centre.xy ) <= bound.half.xy );
			if ( !paving )
				return false;
		}
		for ( auto p : roots )
			if ( p.z >= bed( p ) )
				return false;
		for ( auto p : ribs )
			if ( std::abs( p.z - bed( p ) - .085f ) > .006f )
				return false;
		for ( auto p : tissue ) {
			const float gap = p.z - bed( p );
			if ( gap < .06f || gap > 4.25f )
				return false;
		}
		return true;
	}

	void read( const Mesh& m, V3 offset ) {
		std::set<uint32_t> seen;
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			const auto* k = m.indices.data() + i;
			const auto& a = m.vertices.at( k[0] );
			const auto pos = [&]( unsigned j ) { return m.vertices.at( k[j] ).p.xyz + offset; };
			const Tri t{ pos( 0 ), pos( 1 ), pos( 2 ) };
			if ( ( a.p.w == 42 || a.p.w == 43 ) && !d( t[0] ) && !d( t[1] ) && !d( t[2] ) &&
				 std::min( { t[0].z, t[1].z, t[2].z } ) <= 0 && std::max( { t[0].z, t[1].z, t[2].z } ) > 10 )
				stone.push_back( V2{ std::min( { s( t[0] ), s( t[1] ), s( t[2] ) } ),
									 std::max( { s( t[0] ), s( t[1] ), s( t[2] ) } ) } );
			if ( a.p.w != 40 )
				continue;
			const float finish = a.n.w;
			const bool soil = a.uv.w == -2 && finish == .83f;
			if ( !soil && !clear( t[0] ) )
				continue;
			const bool organ = finish == .49f || finish == .39f || finish == .57f;
			if ( !soil && !organ && finish != .67f && finish != .43f && finish != .36f && finish != .63f )
				continue;
			const V3 n = simd_cross( t[1] - t[0], t[2] - t[0] );
			assert( simd_length_squared( n ) > .00001f );
			if ( soil || organ )
				assert( n.z > 0 );
			if ( soil )
				earth.push_back( t );
			++count;
			leaf += organ;
			grass += finish == .67f;
			sprays += finish == .43f;
			chips += finish == .36f || finish == .63f;
			for ( unsigned j = 0; j < 3; ++j ) {
				const auto& v = m.vertices.at( k[j] );
				const V3 p = t[j];
				assert( v.p.w == 40 && !v.c.w && v.uv.w == ( soil ? -2 : 0 ) );
				assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .001f );
				assert( simd_reduce_min( v.c.xyz ) > 0 && simd_reduce_max( v.c.xyz ) < 1 );
				if ( organ && v.n.w == .49f )
					++veins[k[j]];
				if ( !seen.insert( k[j] ).second )
					continue;
				surface.insert( { p.x, p.y, p.z, v.n.w } );
				if ( soil && d( p ) < -1.f )
					backs.push_back( p );
				if ( finish == .67f && p.z == .68f )
					roots.push_back( p );
				if ( organ ) {
					tissue.push_back( p );
					if ( v.n.w == .49f )
						ribs.push_back( p );
				}
			}
		}
	}
	bool complete( unsigned pockets, int lod ) const {
		unsigned whole = 0, torn = 0;
		for ( const auto& entry : veins ) {
			whole += entry.second == 13;
			torn += entry.second == 11;
		}
		const unsigned small = lod ? 0 : pockets;
		return whole == pockets && torn >= small && torn <= 2 * small && leaf == whole * 14 + torn * 12 &&
			   grass == small * 12 && roots.size() == 2 * small && chips == 3 * small && sprays == 3 * small &&
			   earth.size() == pockets * ( lod ? 16u : 24u ) && backs.size() == 5 * pockets &&
			   count <= pockets * ( lod ? 30u : 80u );
	}
};

Points sample( int x, int y, unsigned pockets ) {
	City city;
	const V3 lot{ x * City::block, y * City::block, 0 };
	Points near;
	for ( int lod : { 0, 1, 2 } ) {
		bool found = false;
		const V3 centre = lot + V3{ 2500, 2500 + ( y > 0 ? -lod : lod ) * City::block, 0 };
		city.stream( centre, [&]( const City::Parcel& p, const Mesh& m ) {
			if ( p.x != x || p.y != y )
				return;
			assert( !found && p.lod == lod );
			found = true;
			Patch patch( x, y );
			patch.read( m, p.origin - lot );
			if ( !pockets || lod >= 2 ) {
				assert( !patch.count );
				return;
			}
			auto bounds = city.boundaries( p );
			assert( patch.complete( pockets, lod ) && patch.seated( bounds ) && !patch.seated( {} ) );
			if ( lod == 0 )
				near = patch.surface;
			else
				assert( std::includes( near.begin(), near.end(), patch.surface.begin(), patch.surface.end() ) );
			std::printf( "Litter %d,%d LOD %d, %u triangles\n", x, y, lod, patch.count );
			patch.veins.clear();
			assert( !patch.complete( pockets, lod ) );
			patch.ribs.front().z += .2f;
			assert( !patch.seated( bounds ) );
			patch.ribs.front().z -= .2f;
			patch.stone.clear();
			assert( !patch.seated( bounds ) );
		} );
		assert( found );
	}
	return near;
}
} // namespace

int main() {
	sample( 0, 0, 3 );
	sample( 2, 0, 1 );
	sample( 3, 0, 0 );	// no solid western end
	sample( -1, 0, 0 ); // clear arch and market
	const auto one = sample( -200, -150, 1 );
	const auto two = sample( -199, -150, 1 );
	assert( one != two );
	static_assert( ( 3 + 3 ) * 80 + 12 * 30 < 146728 * .006 );
}
