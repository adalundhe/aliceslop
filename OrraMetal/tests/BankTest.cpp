// Link with City.o. Inspect the indexed mesh uploaded by the real streamer.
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
using Sample = std::array<float, 4>;
using Edges = std::map<std::pair<uint32_t, uint32_t>, unsigned>;

bool closed( const Edges& edges ) {
	if ( edges.empty() )
		return false;
	for ( const auto& [edge, n] : edges )
		if ( n != 1 || !edges.contains( { edge.second, edge.first } ) )
			return false;
	return true;
}

struct Growth {
	std::vector<std::array<V3, 3>> skin;
	std::vector<V3> fronds, reeds;
	std::set<Sample> points;
	Edges edges;
	unsigned organic = 0;

	// Intersect a line perpendicular to the actual wall with the outer
	// triangles. A lodged strip must start behind this skin, above water.
	bool caught( V3 root ) const {
		const auto det = []( V2 p, V2 q ) { return p.x * q.y - p.y * q.x; };
		for ( auto [a, b, c] : skin ) {
			if ( ( a.y < 2535 ) != ( root.y < 2535 ) )
				continue;
			const V3 u = b - a, v = c - a, p = root - a;
			const float area = det( u.xz, v.xz );
			if ( std::abs( area ) < .001f )
				continue;
			const float r = det( p.xz, v.xz ) / area, s = det( u.xz, p.xz ) / area;
			const float depth = ( r * u.y + s * v.y - p.y ) * ( root.y < 2535 ? 1.f : -1.f );
			if ( r >= -.0001f && s >= -.0001f && r + s <= 1.0001f && depth > 0 )
				return true;
		}
		return false;
	}

	bool attached( std::span<const City::Boundary> bounds ) const {
		if ( fronds.empty() || reeds.empty() || 6 * ( fronds.size() + reeds.size() ) != organic )
			return false;
		for ( auto root : fronds ) {
			bool hit = false;
			for ( const auto& wall : bounds )
				if ( wall.matter == City::Matter::Stone && wall.half.y == 15.5f && wall.half.z == 135 )
					hit |= simd_all( simd_abs( wall.centre - root ) <= wall.half );
			if ( !hit )
				return false;
		}
		for ( auto root : reeds )
			if ( !caught( root ) )
				return false;
		return true;
	}

	void read( const Mesh& mesh, V3 offset, City::Reach r ) {
		std::set<uint32_t> seen;
		auto bank = []( const Vertex& v ) {
			return v.p.w == 40 && v.p.z < 0 && ( v.n.w == .77f || v.n.w == .46f || v.n.w == .81f );
		};
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			const auto* k = mesh.indices.data() + i;
			const auto& first = mesh.vertices.at( k[0] );
			if ( !bank( first ) )
				continue;
			std::array<V3, 3> t;
			const bool moss = first.n.w == .77f;
			for ( unsigned j = 0; j < 3; ++j ) {
				const auto& v = mesh.vertices.at( k[j] );
				const V3 p = v.p.xyz + offset;
				t[j] = p;
				assert( bank( v ) && v.n.w == first.n.w && v.uv.w == ( moss ? -1 : 0 ) );
				assert( v.c.w == 0 && simd_reduce_min( v.c.xyz ) > 0 && simd_reduce_max( v.c.xyz ) < 1 );
				assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .0001f );
				const bool south = p.y < 2535;
				const float d = south ? p.y - 1765.5f : 3304.5f - p.y;
				assert( d >= -.89f && d < 37 && p.z >= -60 && p.z < 0 );
				assert( !r.bridge( p.x ) && p.x >= r.west + 89 && p.x <= r.east - 89 );
				if ( p.x < 2500 ) {
					assert( p.x < ( south ? 1940 : 1300 ) );
					if ( south && r.left == 0 )
						assert( ( p.x > 1130 && p.x < 1280 ) || ( p.x > 1480 && p.x < 1630 ) );
				}
				if ( !moss )
					++edges[{ k[j], k[( j + 1 ) % 3] }];
				if ( seen.insert( k[j] ).second ) {
					points.insert( { p.x, p.y, p.z, v.n.w } );
					if ( v.n.w == .46f && d < 0 )
						fronds.push_back( p );
					if ( v.n.w == .81f && d < 2 )
						reeds.push_back( p );
				}
			}
			const V3 cross = simd_cross( t[1] - t[0], t[2] - t[0] );
			assert( simd_length_squared( cross ) > .000001f );
			if ( moss ) {
				assert( cross.y * ( t[0].y < 2535 ? 1.f : -1.f ) > 0 );
				skin.push_back( t );
			} else
				++organic;
		}
	}
};

std::set<Sample> reach( int x, int y ) {
	City city;
	const V3 base{ City::block * x, City::block * y, 0 };
	const auto r = City::reach( x, y );
	std::set<Sample> fine;
	for ( int lod : { 0, 1, 2 } ) {
		bool found = false;
		city.stream( base + V3{ 2500, 2500 + lod * City::block, 0 }, [&]( const City::Parcel& p,
																		  const Mesh& mesh ) {
			if ( p.x != x || p.y != y )
				return;
			assert( !found && p.lod == lod );
			found = true;
			Growth patch;
			patch.read( mesh, p.origin - base, r );
			if ( lod >= 2 ) {
				assert( patch.points.empty() );
				return;
			}
			const auto walls = city.boundaries( p );
			assert( patch.attached( walls ) && !patch.attached( {} ) );
			assert( closed( patch.edges ) );
			assert( patch.skin.size() + patch.organic < ( lod ? 100u : 400u ) );
			if ( lod ) {
				assert( patch.skin.size() == 48 && patch.organic == 36 );
				assert( std::includes( fine.begin(), fine.end(), patch.points.begin(), patch.points.end() ) );
			} else {
				assert( patch.skin.size() == 192 && patch.organic >= 144 );
				fine = patch.points;
			}
			std::printf( "Bank %d,%d at LOD %d, %zu triangles\n", x, y, lod,
						 patch.skin.size() + patch.organic );
			patch.edges.erase( patch.edges.begin() );
			assert( !closed( patch.edges ) );
			patch.skin.clear();
			assert( !patch.attached( walls ) );
		} );
		assert( found );
	}
	return fine;
}
} // namespace

int main() {
	const auto first = reach( 2, 0 );
	const auto through = reach( 3, 0 );
	assert( first != through );
	const auto remote = reach( 199, 0 );
	assert( remote != through );
	for ( int x = 3; x < 199; ++x )
		for ( int y = -2; y < 0; ++y )
			if ( City::hasBasin( x, y ) ) {
				const auto isolated = reach( x, y );
				assert( isolated != first );
				return 0;
			}
	assert( false && "No isolated quay found" );
}
