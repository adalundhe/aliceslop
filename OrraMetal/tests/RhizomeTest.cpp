// Inspect emitted, rebased indices. Reconstruct supports from the real
// Stone contacts and upward mud triangles, independently of the generator.
#include "Game/City/City.hpp"
#include "Game/City/Rhizome.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

using namespace orra;
namespace {
using Id = uint32_t;
using Triangle = std::array<V3, 3>;
using Samples = std::set<std::array<float, 10>>;
using Box = City::Boundary;

bool pocket( const Box& b ) {
	return b.matter == City::Matter::Stone && b.centre.z - b.half.z == -75 &&
		   std::min( b.half.x, b.half.y ) == 6 && std::max( b.half.x, b.half.y ) <= 17;
}
bool contains( const Box& b, V3 p ) {
	return simd_all( simd_abs( p - b.centre ) < b.half );
}
float det( V2 a, V2 b ) {
	return a.x * b.y - a.y * b.x;
}
struct Proof {
	struct Node {
		V3 p;
		float finish;
		std::set<Id> links;
	};
	std::map<Id, Node> nodes;
	std::vector<Triangle> mud;
	Samples samples;
	unsigned triangles = 0;

	float grade( V3 p ) const {
		float best = -500;
		for ( const auto& t : mud ) {
			const V3 a = t[1] - t[0], b = t[2] - t[0], d = p - t[0];
			const float area = det( a.xy, b.xy );
			if ( area <= .001f )
				continue;
			const float u = det( d.xy, b.xy ) / area, v = det( a.xy, d.xy ) / area;
			if ( u >= -.0001f && v >= -.0001f && u + v < 1.0001f )
				best = std::max( best, t[0].z + u * a.z + v * b.z );
		}
		return best;
	}
	void read( const Mesh& m, const City::Parcel& page, V3 origin ) {
		const V3 delta = page.origin - origin;
		const auto water = City::reach( page.x, page.y );
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			const auto* k = m.indices.data() + i;
			const auto& first = m.vertices.at( k[0] );
			if ( first.p.w != 40 )
				continue;
			const float r = first.n.w;
			const bool soil = r == .873f && first.uv.w == -2;
			if ( !soil && r != .696f && r != .759f && r != .784f && r != .838f )
				continue;
			Triangle t;
			for ( unsigned j = 0; j < 3; ++j ) {
				const auto& v = m.vertices.at( k[j] );
				const V3 p = t[j] = v.p.xyz + delta;
				if ( soil )
					continue;
				assert( v.p.w == 40 && v.n.w == r && !v.c.w && !v.uv.z && v.uv.w == -1 );
				assert( std::isfinite( simd_reduce_add( v.p + v.n + v.c + v.uv ) ) );
				assert( simd_reduce_min( v.c.xyz ) > 0 && simd_reduce_max( v.c.xyz ) < .5f );
				assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .0002f );
				assert( simd_distance( .01f * ( v.p.xy + page.origin.xy ), v.uv.xy ) < .002f );
				assert( water.wet( p.xy ) && !water.bridge( p.x ) && p.z >= -61 && p.z < 92 );
				if ( p.y > 1810 ) {
					assert( water.left > 0 && p.x > water.west + 15.5f && p.x < water.west + 60 );
					assert( p.y > 1829 && p.y < 3137 );
				} else {
					assert( p.y > 1765.5f && p.y < 1810 && p.x > water.west + 36 && p.x < 2220 );
					if ( water.left > 0 )
						assert( p.x > 1935 );
					else
						assert( ( p.x < 1138 || p.x > 1274 ) && ( p.x < 1489 || p.x > 1625 ) );
				}
				auto& n = nodes[k[j]];
				n.p = p;
				n.finish = r;
				assert( n.links.insert( k[( j + 1 ) % 3] ).second );
				samples.insert( { p.x, p.y, p.z, r, v.n.x, v.n.y, v.n.z, v.c.x, v.c.y, v.c.z } );
			}
			if ( soil )
				mud.push_back( t );
			else {
				assert( simd_length_squared( simd_cross( t[1] - t[0], t[2] - t[0] ) ) > 1.e-8f );
				++triangles;
			}
		}
	}

	bool grounded( std::span<const Box> bounds, bool close ) const {
		struct Census {
			unsigned runner = 0, green = 0, dead = 0, sheath = 0, crowns = 0, overhang = 0;
		};
		std::map<const Box*, Census> plots;
		for ( const auto& b : bounds )
			if ( pocket( b ) )
				plots.try_emplace( &b );
		if ( plots.size() != 11 || mud.size() != 11 * 32 )
			return false;
		std::set<Id> seen;
		for ( const auto& [id, start] : nodes ) {
			if ( seen.contains( id ) )
				continue;
			const Box* seat = nullptr;
			unsigned n = 0, foot = 0, ends = 0;
			std::vector<Id> stack{ id };
			V3 tip{};
			float top = -500, low = 500;
			while ( !stack.empty() ) {
				const auto key = stack.back();
				stack.pop_back();
				if ( !seen.insert( key ).second )
					continue;
				const auto& node = nodes.at( key );
				++n;
				if ( node.finish != start.finish )
					return false;
				for ( auto j : node.links ) {
					if ( !nodes.at( j ).links.contains( key ) )
						return false;
					stack.push_back( j );
				}
				const V3 p = node.p;
				top = std::max( top, p.z );
				low = std::min( low, p.z );
				for ( const auto& other : bounds )
					if ( other.matter != City::Matter::Water && !pocket( other ) && contains( other, p ) )
						return false;
				if ( node.links.size() != 3 )
					continue;
				++ends;
				const Box* anchor = nullptr;
				for ( const auto& [b, c] : plots )
					if ( contains( *b, p ) && grade( p ) > p.z + .3f )
						anchor = b;
				if ( anchor ) {
					if ( seat && seat != anchor )
						return false;
					seat = anchor;
					++foot;
				} else
					tip = p;
			}
			if ( !seat || ends != 2 || foot != ( start.finish == .784f ? 2u : 1u ) )
				return false;
			auto& c = plots.at( seat );
			if ( start.finish == .784f ) {
				if ( n != ( close ? 14u : 8u ) || top <= seat->centre.z + seat->half.z )
					return false;
				++c.runner;
			} else if ( start.finish == .696f ) {
				if ( n != ( close ? 17u : 8u ) )
					return false;
				++c.green;
				c.crowns += top > 13;
				const bool west = seat->half.x == 6;
				const V2 delta = simd_abs( tip.xy - seat->centre.xy );
				c.overhang += top > 13 && top - tip.z > 16 && ( west ? delta.y > 54 : delta.x > 19 );
			} else {
				if ( !close || low >= -57 || tip.z >= -57 || top <= -54 )
					return false;
				if ( start.finish == .838f && n == 17 )
					++c.dead;
				else if ( start.finish == .759f && n == 8 )
					++c.sheath;
				else
					return false;
			}
		}
		for ( const auto& [b, c] : plots ) {
			if ( c.runner != 1 || c.crowns < 2 || !c.overhang )
				return false;
			if ( close ? c.green < 4 || c.green > 6 || c.dead != 1 || c.sheath != 2
					   : c.green != 3 || c.dead || c.sheath )
				return false;
		}
		return true;
	}
};

Samples inspect( int x, int y ) {
	City city;
	const V3 base{ x * City::block, y * City::block, 0 };
	Samples near;
	for ( int lod : { 0, 1, 2 } ) {
		bool found = false;
		city.stream(
			base + V3{ 2500 - lod * City::block, 2500, 0 }, [&]( const City::Parcel& p, const Mesh& m ) {
				if ( p.x != x || p.y != y )
					return;
				assert( !found && p.lod == lod );
				found = true;
				Proof a;
				a.read( m, p, base );
				if ( !City::hasBasin( x, y ) || lod == 2 ) {
					assert( !a.triangles && a.samples.empty() );
					return;
				}
				const auto bounds = city.boundaries( p );
				assert( a.grounded( bounds, !lod ) && !a.grounded( {}, !lod ) );
				assert( lod ? a.triangles == 528 : a.triangles >= 2178 && a.triangles <= 2838 );
				if ( !lod )
					near = a.samples;
				else
					assert( std::includes( near.begin(), near.end(), a.samples.begin(), a.samples.end() ) );
				std::printf( "Rhizomes %d,%d level %d, %u triangles\n", x, y, lod, a.triangles );
				auto torn = a;
				torn.nodes.begin()->second.links.clear();
				assert( !torn.grounded( bounds, !lod ) );
				torn = a;
				for ( auto& [i, n] : torn.nodes )
					if ( n.finish == .696f )
						n.p.z += 14;
				assert( !torn.grounded( bounds, !lod ) );
				a.mud.clear();
				assert( !a.grounded( bounds, !lod ) );
			} );
		assert( found );
	}
	return near;
}

void seasons() {
	namespace reeds = environment::rhizome;
	const auto stock = Variation::at( StaticTile::source.uuid, City::source.data.seed, 17, 3 );
	auto trial = [&]( const planting::Date& date, unsigned years, unsigned lost ) {
		const reeds::Colony plant{
			&date, { V3{ 825, 2020, -61 }, V3{ 1, 0, 0 }, 1, years }, stock, { .86f, .31f, lost } };
		Mesh mesh;
		const auto calendar = planting::season( plant.variant, *plant.base );
		reeds::append( mesh, plant, calendar, true, []( V3 p, V3 n, V3 c ) {
			return Vertex{ simd_make_float4( p, 40 ), simd_make_float4( n, 0 ), simd_make_float4( c, 0 ), {} };
		} );
		float peak = -100;
		for ( const auto& v : mesh.vertices ) {
			assert( std::isfinite( simd_reduce_add( v.p + v.n + v.c ) ) );
			peak = std::max( peak, v.p.z );
		}
		return std::pair{ mesh.indices.size() / 3, peak };
	};
	using namespace resources::Phenology;
	const auto summer = trial( Estuary, 6, 0 ), cold = trial( January, 6, 0 );
	assert( summer.first == 258 && summer.second > 13 && cold.first == summer.first && cold.second < 0 );
	assert( trial( Estuary, 1, 0 ).first == 198 && trial( Estuary, 6, 1 ).first == 228 );
}
} // namespace
int main() {
	seasons();
	assert( inspect( 0, 0 ).empty() );
	const auto west = inspect( 2, 0 ), south = inspect( 3, 0 );
	assert( !west.empty() && !south.empty() && west != south );
	assert( inspect( 199, 0 ) != south && inspect( 7, -2 ) != west );
}
