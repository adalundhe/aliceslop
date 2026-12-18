// Same linkage as LitterTest. Read submitted indices, resident supports
// and material data. Do not use the generator to predict the deposits.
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
using Point = std::array<float, 6>;
using Samples = std::set<Point>;
using Tri = std::array<V3, 3>;
using Edge = std::pair<uint32_t, uint32_t>;

float det( V2 a, V2 b ) {
	return a.x * b.y - a.y * b.x;
}

bool separated( const Tri& a, const Tri& b ) {
	for ( unsigned i = 0; i < 3; ++i ) {
		const V2 foot = a[i].xy, edge = a[( i + 1 ) % 3].xy - foot;
		const float hand = det( edge, a[( i + 2 ) % 3].xy - foot ) < 0 ? -1.f : 1.f;
		bool outside = true;
		for ( auto p : b )
			outside &= hand * det( edge, p.xy - foot ) <= .00001f;
		if ( outside )
			return true;
	}
	return false;
}

struct Evidence {
	std::map<Edge, std::array<V3, 2>> edges;
	std::vector<Tri> bed;
	std::vector<V3> ribs;
	std::vector<V2> mouths;
	Samples surface;
	struct Piece {
		Tri p;
		uint32_t group;
		bool closed;
	};
	std::vector<Piece> parts;
	std::map<uint32_t, uint32_t> parent;
	uint32_t group( uint32_t id ) const {
		while ( parent.contains( id ) )
			id = parent.at( id );
		return id;
	}
	float support( V3 p ) const {
		for ( const auto& t : bed ) {
			const V3 a = t[1] - t[0], b = t[2] - t[0], q = p - t[0];
			const float area = det( a.xy, b.xy );
			const float u = det( q.xy, b.xy ) / area, v = det( a.xy, q.xy ) / area;
			if ( u >= -.0001f && v >= -.0001f && u + v <= 1.0001f )
				return t[0].z + u * a.z + v * b.z;
		}
		return -500;
	}
	bool seated() const {
		if ( bed.empty() || ribs.empty() || edges.empty() )
			return false;
		for ( const auto& [edge, points] : edges )
			if ( !edges.contains( { edge.second, edge.first } ) && ( points[0].z >= 0 || points[1].z >= 0 ) )
				return false;
		for ( auto p : ribs )
			if ( std::abs( p.z - support( p ) - .085f ) > .005f )
				return false;
		std::map<uint32_t, float> gaps;
		for ( const auto& piece : parts )
			for ( auto p : piece.p ) {
				const float gap = p.z - support( p );
				if ( !piece.closed && ( gap < .06f || gap > 1.9f ) )
					return false;
				if ( piece.closed ) {
					if ( gap < -.07f || gap > .93f )
						return false;
					auto& z = gaps.try_emplace( piece.group, 10.f ).first->second;
					z = std::min( z, gap );
				}
			}
		for ( const auto& entry : gaps )
			if ( entry.second > 0 )
				return false;
		return true;
	}
	bool separate() const {
		for ( size_t i = 0; i < parts.size(); ++i ) {
			const auto& a = parts[i];
			for ( size_t j = 0; j < i; ++j ) {
				const auto& b = parts[j];
				if ( a.group != b.group && !separated( a.p, b.p ) && !separated( b.p, a.p ) )
					return false;
			}
		}
		return true;
	}

	void read( const City& city, const City::Parcel& parcel, const Mesh& mesh, V3 offset ) {
		for ( const auto& outlet : city.outlets( parcel ) ) {
			const V3 p = outlet.centre + offset;
			if ( outlet.source == City::Source::Drain && std::abs( p.y ) == 422 && p.z == .72f ) {
				assert( outlet.radiusCm == 2 );
				mouths.push_back( p.xy );
			}
		}
		auto type = [&]( const Vertex& v ) {
			if ( v.p.w != 40 )
				return 0;
			if ( v.uv.w == -2 && v.n.w == .885f )
				return 1;
			if ( v.uv.w == -1 && ( v.n.w == .49f + .18f || v.n.w == .39f + .18f || v.n.w == .57f + .18f ) )
				return 2;
			const float y = std::abs( v.p.y + offset.y );
			return v.n.w == .54f && y >= 290 && y <= 379 ? 3 : 0;
		};
		std::set<uint32_t> seen;
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			const auto* k = mesh.indices.data() + i;
			const int kind = type( mesh.vertices.at( k[0] ) );
			if ( !kind )
				continue;
			Tri t;
			for ( unsigned j = 0; j < 3; ++j ) {
				const auto& v = mesh.vertices.at( k[j] );
				const V3 p = t[j] = v.p.xyz + offset;
				assert( kind == type( v ) && !v.c.w && !v.uv.z );
				assert( std::isfinite( simd_reduce_add( v.n + v.p + v.c + v.uv ) ) );
				assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .0001f );
				assert( simd_reduce_min( v.c.xyz ) > 0 &&
						simd_reduce_max( v.c.xyz ) < ( kind == 1 ? .113f : .7f ) );
				if ( kind != 3 ) {
					const V2 uv = .01f * ( v.p.xy + parcel.origin.xy );
					assert( simd_distance( uv, v.uv.xy ) < .002f );
				} else
					assert( v.uv.w == 0 );
				assert( p.z >= -.13f && p.z < 3 );
				if ( !seen.insert( k[j] ).second )
					continue;
				surface.insert( { p.x, p.y, p.z, v.n.w, v.uv.w, v.c.x } );
				if ( kind == 2 && v.n.w == .49f + .18f )
					ribs.push_back( p );
			}
			const V3 n = simd_cross( t[1] - t[0], t[2] - t[0] );
			assert( simd_length_squared( n ) > 1.e-8f && ( kind == 3 || n.z > 0 ) );
			if ( kind == 1 ) {
				bed.push_back( t );
				for ( unsigned j = 0; j < 3; ++j ) {
					const auto next = ( j + 1 ) % 3;
					assert( edges.emplace( Edge{ k[j], k[next] }, std::array{ t[j], t[next] } ).second );
				}
			} else {
				for ( unsigned j = 1; j < 3; ++j ) {
					const auto a = group( k[0] ), b = group( k[j] );
					if ( a != b )
						parent[b] = a;
				}
				parts.push_back( { t, k[0], kind == 3 } );
			}
		}
		for ( auto& part : parts )
			part.group = group( part.group );
	}

	bool grade( const City& city, V3 lot ) const {
		for ( auto sample : surface ) {
			const V2 p{ sample[0], sample[1] }, world = p + lot.xy;
			const auto tile = StaticTile::at( world );
			bool hit = false;
			city.forEachBoundary( tile, [&]( const auto& block, auto, const City::Boundary& b ) {
				const V2 local = world - V2{ block.x * City::block, block.y * City::block };
				hit |= b.streetReceiver && b.centre.z + b.half.z == 0 &&
					   simd_all( simd_abs( local - b.centre.xy ) <= b.half.xy );
			} );
			if ( !hit || !tile.inside() || StaticTile::fromIndex( tile.index() ) != tile )
				return false;
			for ( auto m : mouths )
				if ( simd_distance( p, m ) < 43 )
					return false;
		}
		return true;
	}
};

Samples sample( int x, int y, unsigned beds, unsigned drains ) {
	City city;
	const V3 lot{ x * City::block, y * City::block, 0 };
	Samples near;
	for ( int lod : { 0, 1, 2 } ) {
		bool found = false;
		Evidence e;
		const V3 centre = lot + V3{ 2500 + lod * City::block, 2500, 0 };
		city.stream( centre, [&]( const City::Parcel& parcel, const Mesh& mesh ) {
			if ( parcel.x == x && parcel.y == y ) {
				assert( !found && parcel.lod == lod );
				found = true;
				e.read( city, parcel, mesh, parcel.origin - lot );
			}
		} );
		assert( found );
		if ( !beds || lod >= 2 ) {
			assert( e.mouths.empty() && e.surface.empty() );
			continue;
		}
		assert( e.mouths.size() == drains && e.bed.size() == beds * 60 );
		assert( e.ribs.size() >= beds && e.ribs.size() <= beds * ( lod ? 1 : drains ? 2 : 3 ) );
		assert( e.seated() && e.grade( city, lot ) && e.separate() );
		unsigned closed = 0;
		for ( const auto& f : e.parts )
			closed += f.closed;
		assert( closed == ( beds == 8 ? 48 : drains ? 4 : 0 ) * 16u );
		for ( const auto& p : e.surface ) {
			if ( beds == 8 )
				assert( p[0] > 315 && p[0] < 1950 && std::abs( p[1] ) > 298 && std::abs( p[1] ) < 355 );
			else if ( drains )
				assert( p[0] > 1040 && p[0] < 3690 && p[1] > 322 && p[1] < 379 );
			else if ( City::reach( x, y ).left )
				assert( p[0] >= 733 && p[0] <= 789.5f && p[1] > 2102 && p[1] < 2272 );
			else
				assert( p[0] > 1678 && p[0] < 1862 && p[1] > 1678 && p[1] <= 1734.5f );
		}
		if ( !lod )
			near = e.surface;
		else
			assert( std::includes( near.begin(), near.end(), e.surface.begin(), e.surface.end() ) );
		std::printf( "Wrack %d,%d LOD %d, %zu triangles, %zu plane leaves\n", x, y, lod,
					 e.parts.size() + e.bed.size(), e.ribs.size() );
		e.ribs.front().z += .2f;
		assert( !e.seated() );
		e.ribs.front().z -= .2f;
		auto copy = e.parts.front();
		copy.group = UINT32_MAX;
		e.parts.push_back( copy );
		assert( !e.separate() );
		e.parts.pop_back();
		e.bed.clear();
		assert( !e.seated() );
	}
	return near;
}
} // namespace

int main() {
	sample( 0, 0, 8, 4 );
	sample( -1, 0, 0, 0 );
	sample( 2, 0, 1, 0 );
	sample( 3, 0, 1, 0 );
	Samples previous;
	for ( int x = -200; x < -190; ++x ) {
		const auto use = City::landUse( x, -150 );
		if ( use != City::Use::Court && use != City::Use::Terrace )
			continue;
		auto patch = sample( x, -150, 1, 1 );
		if ( !previous.empty() ) {
			assert( previous != patch );
			return 0;
		}
		previous = patch;
	}
	assert( false && "Need two signed occupied frontage runs" );
}
