#include "Game/City/City.hpp"
#include "Game/City/Wash.hpp"
#include "Game/City/StreetIron.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

using namespace orra;
namespace {
using Tri = std::array<V3, 3>;
using Index = uint32_t;
using Samples = std::set<std::array<float, 7>>;
using Surface = std::vector<Tri>;

float det( V2 a, V2 b ) {
	return a.x * b.y - a.y * b.x;
}
float height( const Surface& faces, V3 p ) {
	for ( const auto& t : faces ) {
		const V3 a = t[1] - t[0], b = t[2] - t[0], v = p - t[0];
		const float area = det( a.xy, b.xy );
		if ( area <= .0001f )
			continue;
		const float x = det( v.xy, b.xy ) / area, y = det( a.xy, v.xy ) / area;
		if ( x >= -.0001f && y >= -.0001f && x + y <= 1.0001f )
			return t[0].z + a.z * x + b.z * y;
	}
	return -500;
}

struct Box {
	V2 lo{ 1.e7f, 1.e7f }, hi{ -1.e7f, -1.e7f };
	void add( V3 p ) {
		lo = simd_min( lo, p.xy );
		hi = simd_max( hi, p.xy );
	}
	bool touches( const Box& other ) const { return simd_all( lo <= other.hi ) && simd_all( other.lo <= hi ); }
};
struct Proof {
	struct Node {
		V3 p;
		float finish;
		std::set<Index> next;
	};
	Surface receiver, bed;
	std::vector<Box> prior;
	std::map<Index, Node> vertices;
	Samples samples;
	unsigned cost = 0;

	bool seated( bool close ) const {
		if ( bed.empty() || receiver.empty() )
			return false;
		std::vector<Box> runs, crumbs;
		std::set<Index> visited;
		for ( const auto& [k, v] : vertices ) {
			if ( visited.contains( k ) )
				continue;
			const bool base = v.finish == .917f;
			if ( !base && !close )
				return false;
			float low = 10, high = -10;
			Box box;
			std::vector<Index> open{ k };
			while ( !open.empty() ) {
				const auto i = open.back();
				open.pop_back();
				if ( !visited.insert( i ).second )
					continue;
				const auto& node = vertices.at( i );
				if ( node.finish != v.finish )
					return false;
				box.add( node.p );
				const float gap = node.p.z - height( base ? receiver : bed, node.p );
				low = std::min( low, gap );
				high = std::max( high, gap );
				for ( auto j : node.next ) {
					const auto& end = vertices.at( j );
					if ( !end.next.contains( i ) ) {
						if ( base ) {
							if ( gap > -.12f || end.p.z - height( receiver, end.p ) > -.12f )
								return false;
						} else if ( v.finish != .756f )
							return false;
					}
					open.push_back( j );
				}
			}
			if ( low > -.04f || high < .12f || low < -.16f || high > 1.28f )
				return false;
			auto& groups = base ? runs : crumbs;
			for ( const auto& other : groups )
				if ( box.touches( other ) )
					return false;
			if ( base )
				for ( const auto& old : prior )
					if ( box.touches( old ) )
						return false;
			groups.push_back( box );
		}
		return !runs.empty() && ( close ? crumbs.size() >= runs.size() : crumbs.empty() );
	}

	void read( const Mesh& m, V3 offset, const City::Parcel& parcel, const City& city ) {
		const auto hatch = environment::StreetIron::seat( parcel.x, parcel.y );
		const bool quay = City::hasBasin( parcel.x, parcel.y );
		for ( size_t k = 0; k < m.indices.size(); k += 3 ) {
			const auto* ids = m.indices.data() + k;
			const auto& a = m.vertices.at( ids[0] );
			const float r = a.n.w;
			const bool core = a.p.w == 40 && r == .917f;
			const bool add = core || ( a.p.w == 40 && ( r == .756f || r == .886f || r == .732f ) );
			const bool old = a.p.w == 40 && a.uv.w == -2 && ( r == .83f || r == .885f );
			if ( !add && !old && a.p.w != ( quay ? 41 : 43 ) )
				continue;
			Tri t;
			Box box;
			bool supported = true;
			for ( unsigned j = 0; j < 3; ++j ) {
				const auto& v = m.vertices.at( ids[j] );
				const V3 p = t[j] = v.p.xyz + offset;
				box.add( p );
				if ( !add ) {
					const float y = std::abs( p.y );
					supported &= quay ? v.p.w == 41 && p.z == 0 && v.uv.w == -3
									  : v.p.w == 43 && ( ( y == 387 && p.z == .72f ) ||
														 ( y == 403 && p.z > 0 && p.z < .72f ) );
					continue;
				}
				assert( v.p.w == 40 && v.n.w == r && !v.c.w && !v.uv.z );
				assert( v.uv.w == ( r == .756f || r == .732f ? -1 : -2 ) );
				assert( simd_distance( v.uv.xy, .01f * ( v.p.xy + parcel.origin.xy ) ) < .002f );
				assert( std::isfinite( simd_reduce_add( v.p + v.n + v.c + v.uv ) ) );
				assert( simd_reduce_min( v.c.xyz ) > 0 && simd_reduce_max( v.c.xyz ) < .52f );
				assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .001f && p.z > -.16f && p.z < 2.8f );
				if ( quay ) {
					const auto q = City::reach( parcel.x, parcel.y );
					if ( q.left )
						assert( p.x > q.west - 40 && p.x < q.west - 15 && p.y >= 1930 && p.y < 2885 );
					else
						assert( p.y > 1710 && p.y < 1735 && p.x > 1540 && p.x < 1980 );
				} else
					assert( std::abs( p.y ) >= 387 && std::abs( p.y ) < 403 );
				if ( hatch )
					assert( simd_reduce_max( simd_abs( p.xy - hatch->centre.xy ) ) >
							hatch->scale * hatch->surround );
				for ( const auto& port : city.outlets( parcel ) )
					if ( port.source == City::Source::Drain )
						assert( simd_distance( p.xy, port.centre.xy + offset.xy ) > 45 );
				auto& node = vertices[ids[j]];
				node.p = p;
				node.finish = r;
				assert( node.next.insert( ids[( j + 1 ) % 3] ).second );
				samples.insert( { p.x, p.y, p.z, r, v.c.x, v.c.y, v.c.z } );
			}
			if ( old )
				prior.push_back( box );
			else if ( !add ) {
				if ( supported && ( quay || box.hi.x - box.lo.x == 92 ) )
					receiver.push_back( t );
			} else {
				const V3 n = simd_cross( t[1] - t[0], t[2] - t[0] );
				assert( simd_length( n ) > .001f );
				if ( core || r == .756f )
					assert( n.z > 0 );
				if ( core )
					bed.push_back( t );
				++cost;
			}
		}
	}
};

Samples inspect( int x, int y, unsigned maximum ) {
	City city;
	const V3 lot{ x * City::block, y * City::block, 0 };
	Samples near;
	for ( int lod : { 0, 1, 2 } ) {
		Proof proof;
		bool found = false;
		const float step = x > 0 ? -City::block : City::block;
		city.stream( lot + V3{ 2500 + lod * step, 2500, 0 }, [&]( const City::Parcel& p, const Mesh& m ) {
			if ( p.x != x || p.y != y )
				return;
			assert( !found && p.lod == lod );
			found = true;
			proof.read( m, p.origin - lot, p, city );
		} );
		assert( found );
		if ( !maximum || lod == 2 ) {
			assert( !proof.cost );
			continue;
		}
		assert( proof.cost <= maximum * ( lod ? 18u : 115u ) );
		if ( !lod )
			near = proof.samples;
		else
			assert( std::includes( near.begin(), near.end(), proof.samples.begin(), proof.samples.end() ) );
		std::printf( "Wash %d,%d level %d, %u triangles\n", x, y, lod, proof.cost );
		if ( proof.samples.empty() ) {
			assert( near.empty() );
			continue;
		}
		assert( proof.seated( !lod ) );
		for ( auto [p, q, z, r, a, b, c] : proof.samples ) {
			const V2 world = lot.xy + V2{ p, q };
			const auto tile = StaticTile::at( world );
			bool grounded = false;
			city.forEachBoundary( tile, [&]( const City::Parcel& page, auto, const City::Boundary& foot ) {
				const V2 xy = world - V2{ City::block * page.x, City::block * page.y };
				grounded |= foot.streetReceiver && foot.centre.z + foot.half.z == 0 &&
							simd_all( simd_abs( xy - foot.centre.xy ) <= foot.half.xy );
			} );
			assert( tile.inside() && grounded );
		}
		if ( !lod ) {
			Box conflict;
			conflict.add( proof.bed.front().front() );
			proof.prior.push_back( conflict );
			assert( !proof.seated( true ) );
			proof.prior.pop_back();
			const auto saved = proof.bed;
			proof.bed.clear();
			assert( !proof.seated( true ) );
			proof.bed = saved;
			for ( auto& entry : proof.vertices )
				if ( entry.second.finish != .917f )
					entry.second.p.z += 2.f;
			assert( !proof.seated( true ) );
		}
		proof.receiver.clear();
		assert( !proof.seated( !lod ) );
	}
	return near;
}

void history() {
	namespace dates = resources::Phenology;
	using namespace environment;
	unsigned leaf = 0, scale = 0;
	for ( unsigned i = 0; i < 32; ++i ) {
		const auto key = Variation::at( StaticTile::source.uuid, City::source.data.seed, 1, i );
		auto emit = [&]( const planting::Date& date, Upkeep age ) {
			Mesh mesh;
			const wash::Run sample{ &date, { V3{}, V3{ -1, 0, 0 }, true, 0, 0 }, key, age };
			wash::append( mesh, sample, true, []( V3 p, V3 n, V3 c ) {
				return Vertex{
					simd_make_float4( p, 40 ), simd_make_float4( n, 0 ), simd_make_float4( c, 0 ), {} };
			} );
			return mesh;
		};
		assert( emit( dates::Estuary, Upkeep{ .1f, .98f, 0 } ).indices.empty() );
		const Upkeep retained{ .79f, .17f, 0 };
		auto count = []( const Mesh& m, float r ) {
			return std::count_if( m.vertices.begin(), m.vertices.end(),
								  [&]( const Vertex& v ) { return v.n.w == r; } );
		};
		const auto june = emit( dates::Estuary, retained );
		const auto winter = emit( dates::January, retained );
		const auto autumn = emit( dates::November, retained );
		assert( count( june, .917f ) == 40 && count( winter, .917f ) == 40 && count( autumn, .917f ) == 40 );
		assert( count( autumn, .756f ) >= count( june, .756f ) );
		assert( count( winter, .732f ) >= count( june, .732f ) );
		leaf += count( autumn, .756f ) > count( june, .756f );
		scale += count( winter, .732f ) > count( june, .732f );
	}
	assert( leaf && scale );
}
} // namespace

int main() {
	history();
	assert( !inspect( 0, 0, 8 ).empty() );
	assert( inspect( -1, 0, 0 ).empty() );
	const auto west = inspect( 2, 0, 3 );
	const auto south = inspect( 3, 0, 2 );
	assert( !west.empty() && !south.empty() && west != south );
	assert( inspect( 199, 0, 2 ) != south );
	for ( int x = -200; x < -190; ++x )
		if ( City::landUse( x, -150 ) == City::Use::Terrace ) {
			inspect( x, -150, 2 );
			return 0;
		}
	assert( false && "Missing signed terrace" );
}
