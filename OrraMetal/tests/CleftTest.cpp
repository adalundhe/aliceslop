#include "Game/City/City.hpp"
#include "Resources/Generated/Quarry.hpp"
#include "Game/City/WorldAddress.hpp"
#include "Game/City/WorldVariation.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

using namespace orra;
namespace {
using Point = std::array<float, 3>;
using Sample = std::array<float, 7>;
using EdgeMap = std::map<Point, std::vector<Point>>;
using Triangle = std::array<V3, 3>;
Point point( V3 p ) {
	return { p.x, p.y, p.z };
}

struct Site {
	V3 foot, normal;
	bool pier, bed, active;
	V3 vertical() const { return V3{ 0, 0, bed ? 1.f : -1.f }; }
	V3 local( V3 p ) const {
		const V3 v = p - foot, up = vertical();
		return { simd_dot( v, simd_cross( up, normal ) ), simd_dot( v, up ), simd_dot( v, normal ) };
	}
};

// Reconstruct the site census independently, including the rejected
// cases. No LOD, local-space page origin, or order of evaluation in it.
struct Parcel {
	int x, y;
	V3 base() const { return { x * City::block, y * City::block, 0 }; }
	bool cemetery() const { return City::landUse( x, y ) == City::Use::Cemetery; }
	Variation key( Uuid family, V3 p, uint32_t salt ) const {
		const auto address = environment::Address::local( base(), p );
		return Variation::at( family, StaticTile::source.data.seed, address.owner, address.key ).part( salt );
	}
	std::vector<Site> sites() const {
		std::vector<Site> result;
		const auto brick = resources::Quarry::Stock.uuid, stone = resources::Quarry::Dressed.uuid;
		if ( cemetery() ) {
			const auto w = key( brick, V3{ 2500, 2570, 0 }, 0x4645524e );
			for ( float side : { -1.f, 1.f } )
				for ( bool bed : { false, true } ) {
					const float dx = bed != bool( w.pick( 1, 2 ) ) ? 2730.f : 1400.f;
					const V3 p{ dx + 780 * w.unit( bed ? 3 : 2 ), 2570 + 1296 * side, bed ? 0.f : 183.f };
					const auto h = environment::Upkeep::existing( key( brick, p, 0x495659 ) );
					const float damp = .46f * h.deposit + .32f * h.waterline + ( side < 0 ? .065f : 0.f );
					const bool selected = side == ( w.pick( 4, 3 ) ? -1.f : 1.f );
					const bool active = bed ? selected && damp > .26f : h.deposit > .24f && damp + .075f > .51f;
					result.push_back( { p, V3{ 0, -side, 0 }, false, bed, active } );
				}
		} else {
			const auto r = City::reach( x, y );
			for ( float sign : { -1.f, 1.f } ) {
				const float curb = sign < 0 ? r.west : r.east;
				const bool linked = sign < 0 ? r.left == 0 : r.right == City::block;
				const auto k = key( stone, V3{ curb, 2535, 0 }, 0x53504c45 );
				for ( float hand : { -1.f, 1.f } ) {
					const V3 p{ curb - 25 * sign, 2535 + 759 * hand, 115.5f };
					const auto h = environment::Upkeep::existing( key( stone, p, 0x42524944 ) );
					const float damp = .46f * h.deposit + .32f * h.waterline + .0325f + .04125f + .085f;
					const bool selected = hand == ( k.pick( 1, 2 ) ? 1.f : -1.f );
					result.push_back( { p, V3{ -sign, 0, 0 }, true, false,
										linked && selected && h.deposit > .24f && damp > .48f } );
				}
			}
		}
		return result;
	}
};

// A point lies on a real indexed triangle with the requested orientation.
bool contains( Triangle t, V3 p, V3 normal ) {
	const V3 n = simd_cross( t[1] - t[0], t[2] - t[0] );
	const float area = simd_dot( normal, n );
	if ( area < .001f || std::abs( simd_dot( t[0] - p, normal ) ) > .04f )
		return false;
	for ( int i = 0; i < 3; ++i ) {
		const V3 a = t[i], b = t[( i + 1 ) % 3];
		if ( std::abs( simd_dot( a - p, normal ) ) > .04f ||
			 simd_dot( simd_cross( b - a, p - a ), normal ) < -.00001f * area )
			return false;
	}
	return true;
}

struct Proof {
	std::vector<Triangle> wall, ledge, soil;
	std::set<Sample> samples;
	EdgeMap next;
	unsigned vines = 0, stems = 0, tongues = 0, small = 0;

	bool hasReceiver( const Site& s ) const {
		bool upright = false, back = false;
		for ( const auto& t : wall )
			upright |= contains( t, s.foot + 2.f * s.vertical(), s.normal );
		for ( const auto& t : ledge )
			back |= contains( t, s.foot + 2.f * s.normal, s.vertical() );
		if ( !upright || !back )
			return false;
		// Intersect each exposed edge of the delivered soil mesh against
		// both planes. A detached pocket cannot pass on centre probes alone.
		const V3 u = s.vertical(), v = s.normal, along = simd_cross( u, v );
		for ( bool onWall : { false, true } ) {
			const auto& faces = onWall ? wall : ledge;
			const auto axis = onWall ? v : u;
			bool left = false, right = false;
			for ( const auto& triangle : soil )
				for ( unsigned i = 0; i < 3; ++i ) {
					const V3 a = triangle[i], b = triangle[( i + 1 ) % 3];
					const float da = onWall ? a.z : a.y, db = onWall ? b.z : b.y;
					if ( ( da < 0 ) == ( db < 0 ) )
						continue;
					const V3 q = a + ( b - a ) * ( da / ( da - db ) );
					if ( ( onWall ? q.y : q.z ) <= 0 )
						continue;
					const V3 p = s.foot + q.x * along + q.y * u + q.z * v;
					if ( !std::any_of( faces.begin(), faces.end(),
									   [&]( const Triangle& t ) { return contains( t, p, axis ); } ) )
						return false;
					left |= q.x < -1;
					right |= q.x > 1;
				}
			if ( !left || !right )
				return false;
		}
		return true;
	}
	// Ray through a plant vertex in the local xy plane. Require real
	// material between the crown and the open air, including in the coarse mesh.
	bool buried( V3 p ) const {
		if ( std::abs( p.x ) > 1.5f || p.y > 1.3f || p.z < .4f )
			return false;
		const auto det = []( V2 a, V2 b ) { return a.x * b.y - a.y * b.x; };
		for ( const auto& t : soil ) {
			const V3 a = t[1] - t[0], b = t[2] - t[0], d = p - t[0];
			const float area = det( a.xy, b.xy );
			if ( area <= .001f )
				continue;
			const float u = det( d.xy, b.xy ) / area, v = det( a.xy, d.xy ) / area;
			if ( u >= -.0002f && v >= -.0002f && u + v < 1.0002f && u * a.z + v * b.z > d.z + .25f )
				return true;
		}
		return false;
	}
	bool rooted() const {
		std::set<Point> found;
		std::vector<Point> open;
		for ( const auto& entry : next ) {
			const auto& p = entry.first;
			if ( buried( V3{ p[0], p[1], p[2] } ) )
				open.push_back( p );
		}
		while ( !open.empty() ) {
			const auto p = open.back();
			open.pop_back();
			if ( found.insert( p ).second )
				for ( const auto& q : next.at( p ) )
					open.push_back( q );
		}
		return !next.empty() && found.size() == next.size();
	}
	void read( const Mesh& m, V3 offset, Site site ) {
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			const auto& v = m.vertices.at( m.indices[i] );
			const auto pointAt = [&]( size_t j ) {
				return V3( m.vertices.at( m.indices[i + j] ).p.xyz + offset );
			};
			// Test the actual plane first. Burial turf has deliberately tilted
			// lighting normals. Preserve their independent +/- .06 slope limit
			// at all three vertices, along with the exact substrate contract.
			auto receiver = [&]( int material, V3 axis, bool turf ) {
				const float tag = turf ? -1.f : 0.f;
				if ( v.p.w != material || v.uv.w != tag )
					return false;
				const V3 n = simd_cross( pointAt( 1 ) - pointAt( 0 ), pointAt( 2 ) - pointAt( 0 ) );
				const float area = simd_length( n );
				if ( !( area > .001f && simd_dot( n, axis ) > .999f * area ) )
					return false;
				for ( unsigned k = 0; k < 3; ++k ) {
					const auto& a = m.vertices.at( m.indices[i + k] );
					if ( a.p.w != material || a.uv.w != tag ||
						 !( std::abs( simd_length( a.n.xyz ) - 1 ) < .001f ) )
						return false;
					if ( turf ) {
						if ( a.n.w != .89f || a.p.z != 0 || !( a.n.z > 0 ) ||
							 simd_reduce_max( simd_abs( a.n.xy ) ) > .06001f * a.n.z )
							return false;
					} else if ( !( simd_dot( a.n.xyz, axis ) > .999f ) )
						return false;
				}
				return true;
			};
			if ( receiver( site.pier ? 43 : 42, site.normal, false ) )
				wall.push_back( { pointAt( 0 ), pointAt( 1 ), pointAt( 2 ) } );
			if ( receiver( site.bed ? 40 : 43, site.vertical(), site.bed ) ) {
				ledge.push_back( { pointAt( 0 ), pointAt( 1 ), pointAt( 2 ) } );
				if ( site.active && site.bed && v.n.z <= .999f &&
					 contains( ledge.back(), site.foot + 2 * site.normal, site.vertical() ) )
					std::printf( "Indexed turf receiver at %.3f %.3f, shading n.z %.7f\n", site.foot.x,
								 site.foot.y, v.n.z );
			}
			const float r = v.n.w;
			if ( v.p.w != 40 || ( r != .43f && r != .67f && r != .84f && r != .53f && r != .64f ) )
				continue;
			const V3 p = site.local( pointAt( 0 ) );
			if ( std::abs( p.x ) > ( site.bed ? 180.f : 38.f ) || p.y < -4 ||
				 p.y > ( site.bed ? 178.f : 32.f ) || std::abs( p.z ) > 12 )
				continue;
			Triangle t;
			for ( unsigned j = 0; j < 3; ++j ) {
				const auto& a = m.vertices.at( m.indices[i + j] );
				const V3 q = t[j] = site.local( pointAt( j ) );
				assert( q.z >= -.8f && q.z < 9 && q.y > -2.2f );
				assert( std::abs( q.x ) < ( site.pier ? 17 : site.bed ? 155 : 31 ) );
				assert( q.y < ( site.pier ? 24 : site.bed ? 173 : 30 ) );
				assert( a.p.w == 40 && a.c.w == 0 && a.n.w == r && a.uv.z == 0 &&
						a.uv.w == ( r == .84f ? -1 : 0 ) );
				assert( std::isfinite( simd_length( a.p + a.uv + a.c ) ) );
				assert( simd_reduce_min( a.c.xyz ) > 0 && simd_reduce_max( a.c.xyz ) < 1 );
				assert( std::abs( simd_length( a.n.xyz ) - 1 ) < .001f );
				samples.insert( { q.x, q.y, q.z, r, a.c.x, a.c.y, a.c.z } );
			}
			assert( simd_length( simd_cross( t[1] - t[0], t[2] - t[0] ) ) > .001f );
			if ( r == .84f ) {
				soil.push_back( t );
				continue;
			}
			for ( unsigned j = 0; j < 3; ++j ) {
				const auto a = point( t[j] ), b = point( t[( j + 1 ) % 3] );
				next[a].push_back( b );
				next[b].push_back( a );
			}
			vines += r == .43f;
			stems += r == .67f;
			tongues += r == .53f;
			small += r == .64f;
		}
	}
	unsigned cost() const { return vines + stems + tongues + small + unsigned( soil.size() ); }
};

void survey( Parcel lot ) {
	const auto slots = lot.sites();
	std::vector<Proof> fine( slots.size() );
	City city;
	for ( int level : { 0, 1, 2 } ) {
		bool seen = false;
		city.stream( lot.base() + V3{ 2500, 2500 + level * City::block, 0 }, [&]( const City::Parcel& p,
																				  const Mesh& m ) {
			if ( p.x != lot.x || p.y != lot.y )
				return;
			assert( !seen && p.lod == level );
			seen = true;
			unsigned total = 0;
			for ( size_t j = 0; j < slots.size(); ++j ) {
				const auto& s = slots[j];
				Proof proof;
				proof.read( m, p.origin - lot.base(), s );
				if ( level >= 2 || !s.active ) {
					assert( !proof.cost() );
					continue;
				}
				const bool seated = proof.hasReceiver( s ), connected = proof.rooted();
				if ( !seated || !connected )
					std::fprintf( stderr,
								  "Cleft %d,%d LOD %d slot %zu (%.3f %.3f %.1f) receiver=%d rooted=%d "
								  "walls=%zu returns=%zu soil=%zu plant=%zu\n",
								  lot.x, lot.y, level, j, s.foot.x, s.foot.y, s.foot.z, seated, connected,
								  proof.wall.size(), proof.ledge.size(), proof.soil.size(), proof.next.size() );
				assert( seated && connected );
				assert( proof.soil.size() == ( level ? 8u : 16u ) );
				if ( s.bed )
					assert( proof.stems && proof.vines && !proof.tongues && !proof.small );
				else
					assert( !proof.stems && !proof.vines && proof.tongues && bool( proof.small ) == !level );
				total += proof.cost();
				if ( !level )
					fine[j] = proof;
				else
					assert( std::includes( fine[j].samples.begin(), fine[j].samples.end(),
										   proof.samples.begin(), proof.samples.end() ) );
				// A pocket that slips away from the wall still has receivers
				// behind and below it. Its real return line must fail.
				auto saved = proof.soil;
				for ( auto& triangle : proof.soil )
					for ( auto& point : triangle )
						point.z += 2.f;
				assert( !proof.hasReceiver( s ) );
				proof.soil.swap( saved );
				for ( auto& triangle : proof.wall )
					std::swap( triangle[1], triangle[2] );
				assert( !proof.hasReceiver( s ) );
				for ( auto& triangle : proof.wall )
					std::swap( triangle[1], triangle[2] );
				assert( proof.hasReceiver( s ) );
				proof.ledge.clear();
				assert( !proof.hasReceiver( s ) );
				proof.next[Point{ 0, 3, 18 }] = {};
				assert( !proof.rooted() );
				proof.next.erase( Point{ 0, 3, 18 } );
				proof.soil.clear();
				assert( !proof.rooted() );
			}
			assert( total <= ( lot.cemetery() ? ( level ? 252u : 896u ) : ( level ? 64u : 328u ) ) );
			std::printf( "Joint growth %d,%d LOD %d, %u triangles\n", p.x, p.y, level, total );
		} );
		assert( seen );
		if ( level >= 2 )
			continue;
		const V3 a = lot.base() + ( lot.cemetery() ? V3{ 730, 2570, 0 } : V3{ 2500, 1645, 0 } );
		const V3 b = lot.base() + ( lot.cemetery() ? V3{ 4260, 2570, 0 } : V3{ 2500, 3425, 0 } );
		assert( simd_distance( city.travel( a, b, 28, 170 ), b ) < .11f );
		assert( simd_distance( city.travel( b, a, 28, 131 ), a ) < .11f );
	}
}
} // namespace

int main() {
	bool full = false, partial = false, open = false, closed = false;
	for ( int x = -199; x < -2 && !( full && partial ); ++x )
		for ( int y = 3; y < 13; ++y ) {
			const Parcel p{ x, y };
			if ( !p.cemetery() )
				continue;
			const auto slots = p.sites();
			const auto count =
				std::count_if( slots.begin(), slots.end(), []( const Site& s ) { return s.active; } );
			if ( ( count == 3 && !full ) || ( count == 1 && !partial ) ) {
				survey( p );
				full |= count == 3;
				partial |= count == 1;
			}
		}
	for ( int x = 3; x < 198 && !( open && closed ); ++x ) {
		const Parcel p{ x, 0 };
		const auto slots = p.sites();
		if ( !open &&
			 std::count_if( slots.begin(), slots.end(), []( const Site& s ) { return s.active; } ) == 2 ) {
			survey( p );
			open = true;
		}
		for ( int y : { -1, -2 } )
			if ( !closed && City::hasBasin( x, y ) ) {
				survey( Parcel{ x, y } );
				closed = true;
			}
	}
	assert( full && partial && open && closed );
}
