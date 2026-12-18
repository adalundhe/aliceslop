// Link as BotanyTest. Inspect submitted triangles, actual stone contacts
// and the overlying bed, without calling the plant or placement helpers.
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
using Point = std::array<float, 3>;
using Sample = std::array<float, 7>;
using Tri = std::array<V3, 3>;
using Samples = std::set<Sample>;
using Id = uint32_t;
struct Inspection {
	City::Reach reach;
	std::map<Id, V3> points;
	std::map<Id, std::set<Id>> next;
	std::vector<Id> roots;
	std::vector<Tri> soil;
	std::vector<V3> oldLeaves, rhizomes, rubble;
	std::map<Point, unsigned> shared;
	std::set<Point> stalks;
	Samples samples;
	unsigned triangles = 0, tissue = 0, hoods = 0;

	bool clear( V3 p ) const {
		if ( !reach.wet( p.xy ) || reach.bridge( p.x ) || p.x >= 2260 || p.z < -75 || p.z >= 92 )
			return false;
		if ( p.y > 1810 )
			return reach.left > 0 && p.x >= reach.west + 14 && p.x < reach.west + 60 && p.y >= 1878 &&
				   p.y <= 3087;
		if ( p.y < 1764 || p.x < reach.west + 36 || p.x >= 2220 )
			return false;
		if ( reach.left > 0 )
			return p.x > 1935;
		return ( p.x < 1138 || p.x > 1274 ) && ( p.x < 1489 || p.x > 1625 );
	}

	// Intersect the real upward-facing mud triangles with the specified
	// point. The loose fringe rolls under the lip outside the root row.
	float top( V3 p ) const {
		auto det = []( V2 a, V2 b ) { return a.x * b.y - a.y * b.x; };
		float high = -500;
		for ( const auto& t : soil ) {
			const V3 a = t[1] - t[0], b = t[2] - t[0], q = p - t[0];
			const float area = det( a.xy, b.xy );
			if ( area <= .0001f )
				continue;
			const float u = det( q.xy, b.xy ) / area, v = det( a.xy, q.xy ) / area;
			if ( u >= -.0001f && v >= -.0001f && u + v < 1.0001f )
				high = std::max( high, t[0].z + u * a.z + v * b.z );
		}
		return high;
	}
	bool attached( std::span<const City::Boundary> bounds, bool close ) const {
		if ( roots.size() != 99 || soil.size() != 11 * 32 )
			return false;
		struct Span {
			bool west;
			float first, last;
		};
		std::vector<Span> fans;
		for ( const auto& b : bounds ) {
			if ( b.matter != City::Matter::Stone || b.centre.z - b.half.z != -75 || b.half.x > 17 ||
				 b.half.y > 17 || std::min( b.half.x, b.half.y ) != 6 )
				continue;
			const float z = b.centre.z + b.half.z;
			bool wall = false, wet = false;
			for ( const auto& other : bounds ) {
				if ( other.matter == City::Matter::Stone && other.half.z > 100 )
					wall |= simd_all( simd_abs( other.centre - b.centre ) < other.half + b.half );
				if ( other.matter == City::Matter::Water && other.centre.z + other.half.z == -57 )
					wet |= simd_all( simd_abs( other.centre - b.centre ) < other.half );
			}
			if ( !wall || !wet || z < -56 || z > -55 )
				return false;
			Span span{ b.half.x == 6, 1.e6f, -1.e6f };
			unsigned count = 0, high = 0;
			for ( auto id : roots ) {
				const V3 p = points.at( id );
				if ( !simd_all( simd_abs( p - b.centre ) < b.half ) )
					continue;
				if ( std::abs( top( p ) - z ) > .001f || ( span.west ? p.x != reach.west + 20 : p.y != 1770 ) )
					return false;
				std::vector<Id> open{ id };
				std::set<Id> blades;
				float peak = -61;
				while ( !open.empty() ) {
					const Id i = open.back();
					open.pop_back();
					if ( !blades.insert( i ).second )
						continue;
					const V3 v = points.at( i );
					const float u = span.west ? v.y : v.x;
					span.first = std::min( span.first, u );
					span.last = std::max( span.last, u );
					peak = std::max( peak, v.z );
					for ( const auto j : next.at( i ) )
						open.push_back( j );
				}
				if ( blades.size() != ( close ? 11u : 8u ) )
					return false;
				high += peak > 13;
				++count;
			}
			if ( count != 9 || high < 4 || span.last - span.first < 36 )
				return false;
			for ( auto prior : fans )
				if ( prior.west == span.west && prior.first < span.last && span.first < prior.last )
					return false;
			fans.push_back( span );
		}
		return fans.size() == 11;
	}
	void read( const Mesh& m, V3 offset ) {
		auto active = []( const Vertex& v ) {
			const float r = v.n.w;
			if ( v.p.w == 43 && ( v.p.z == -65 || v.p.z == -75 ) )
				return simd_distance( v.c.xyz, V3{ .166f, .153f, .145f } * .57f ) < .00001f;
			return v.p.w == 40 && ( r == .54f || r == .873f || r == .607f || r == .643f || r == .493f ||
									r == .731f || r == .697f || r == .797f );
		};
		std::set<Id> seen;
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			const auto* k = m.indices.data() + i;
			const Vertex& a = m.vertices.at( k[0] );
			if ( !active( a ) )
				continue;
			Tri t;
			const float r = a.n.w;
			for ( unsigned j = 0; j < 3; ++j ) {
				const Vertex& v = m.vertices.at( k[j] );
				const V3 p = v.p.xyz + offset;
				t[j] = p;
				assert( active( v ) && v.n.w == r && v.c.w == 0 && clear( p ) );
				assert( simd_reduce_min( v.c.xyz ) > 0 && simd_reduce_max( v.c.xyz ) <= 1 );
				assert( std::isfinite( simd_reduce_add( v.p + v.n + v.c + v.uv ) ) );
				assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .0001f );
				assert( v.uv.z == 0 && v.uv.w == ( r == .873f ? -2 : 0 ) );
				if ( r == .54f )
					next[k[j]].insert( k[( j + 1 ) % 3] );
				if ( !seen.insert( k[j] ).second )
					continue;
				samples.insert( { p.x, p.y, p.z, r, v.c.x, v.c.y, v.c.z } );
				if ( r == .54f ) {
					points[k[j]] = p;
					shared[{ p.x, p.y, p.z }]++;
					if ( p.z == -61 )
						roots.push_back( k[j] );
				} else if ( r == .607f )
					stalks.insert( { p.x, p.y, p.z } );
				else if ( r == .731f )
					oldLeaves.push_back( p );
				else if ( r == .697f )
					rhizomes.push_back( p );
				else if ( r == .797f )
					rubble.push_back( p );
			}
			assert( simd_length_squared( simd_cross( t[1] - t[0], t[2] - t[0] ) ) > 1.e-8f );
			if ( r == .873f )
				soil.push_back( t );
			++triangles;
			tissue += r == .54f;
			hoods += r == .493f;
		}
	}
};

Samples survey( int x, int y ) {
	const V3 lot{ City::block * x, City::block * y, 0 };
	const auto reach = City::reach( x, y );
	City city;
	Samples near;
	for ( int lod : { 0, 1, 2 } ) {
		Inspection e{};
		e.reach = reach;
		bool found = false;
		const V3 view = lot + V3{ 2500 - lod * City::block, 2500, 0 };
		city.stream( view, [&]( const City::Parcel& parcel, const Mesh& m ) {
			if ( parcel.x != x || parcel.y != y )
				return;
			assert( !found && parcel.lod == lod );
			found = true;
			e.read( m, parcel.origin - lot );
			if ( lod == 2 ) {
				assert( e.samples.empty() );
				return;
			}
			const bool close = !lod;
			const auto bounds = city.boundaries( parcel );
			assert( e.attached( bounds, close ) && !e.attached( {}, close ) );
			unsigned heads = 0;
			for ( const auto& [p, n] : e.shared )
				if ( n >= 6 ) {
					assert( n == 6 && e.stalks.contains( p ) && p[2] > 50 );
					++heads;
				}
			assert( e.hoods == ( close ? 18u * heads : 0u ) );
			assert( e.tissue == 99 * ( close ? 18u : 12u ) + 96 * heads );
			assert( e.triangles <= 11 * ( close ? 398u : 278u ) );
			assert( e.oldLeaves.size() == ( close ? 121u : 0u ) );
			assert( e.rhizomes.size() == ( close ? 55u : 0u ) && e.rubble.size() == e.rhizomes.size() );
			for ( size_t j = 0; j < e.oldLeaves.size(); j += 11 ) {
				unsigned drowned = 0, above = 0, seated = 0;
				for ( size_t k = j; k < j + 11; ++k ) {
					const auto p = e.oldLeaves[k];
					drowned += p.z < -57;
					above += p.z > -54;
					seated += e.top( p ) > p.z;
				}
				assert( drowned >= 2 && above && seated );
			}
			for ( const auto& parts : { &e.rubble, &e.rhizomes } )
				for ( size_t j = 0; j < parts->size(); j += 5 ) {
					unsigned buried = 0, exposed = 0;
					for ( size_t k = j; k < j + 5; ++k ) {
						const V3 p = parts->at( k );
						buried += p.z < e.top( p );
						exposed += p.z > -57;
					}
					assert( buried && exposed );
				}
			std::printf( "Flags %d,%d level %d, %u heads, %u triangles\n", x, y, lod, heads, e.triangles );
			if ( !lod )
				near = e.samples;
			else
				assert( std::includes( near.begin(), near.end(), e.samples.begin(), e.samples.end() ) );
			e.soil.clear();
			assert( !e.attached( bounds, close ) );
		} );
		assert( found );
		if ( lod == 0 ) {
			for ( auto id : e.roots )
				assert( city.exposure( lot + e.points.at( id ) ).surfaceCm == 4 );
			const V3 a = lot + V3{ 2500, 1550, 0 }, b = lot + V3{ 2500, 3490, 0 };
			assert( simd_distance( city.travel( a, b, 28, 170 ), b ) < .1f );
			assert( simd_distance( city.travel( b, a, 28, 170 ), a ) < .1f );
		}
	}
	return near;
}
} // namespace

int main() {
	const auto closed = survey( 2, 0 );
	const auto open = survey( 3, 0 );
	assert( closed != open && survey( 199, 0 ) != open );
	for ( int y = -2; y < 0; ++y )
		for ( int x = 3; x <= 65; ++x )
			if ( City::hasBasin( x, y ) ) {
				assert( survey( x, y ) != closed );
				return 0;
			}
	assert( false && "Need a southern basin" );
}
