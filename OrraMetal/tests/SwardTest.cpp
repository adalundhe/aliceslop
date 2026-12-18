#include "Game/City/City.hpp"
#include "Game/City/Sward.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

using namespace orra;
namespace {
using Point = std::array<float, 3>;
using Triangle = std::array<V3, 3>;
using Sample = std::array<float, 10>;
using Samples = std::set<Sample>;

bool growth( const Vertex& v ) {
	return v.p.w == 40 && ( v.n.w == .836f || v.n.w == .719f );
}

bool supported( const std::vector<Triangle>& turf, V3 p ) {
	if ( p.z != 0 )
		return false;
	for ( const auto& t : turf ) {
		bool inside = true;
		for ( unsigned i = 0; i < 3; ++i )
			inside &= t[i].z == 0 && simd_cross( t[( i + 1 ) % 3] - t[i], p - t[i] ).z >= -.001f;
		if ( inside )
			return true;
	}
	return false;
}

// The calendar, soil and grass generator are independent of this census.
// Reconstruct the unchanged maintenance draw from the original signed row.
uint32_t care( int x, int y ) {
	uint32_t t = 0x9e3779b9u * uint32_t( x ) ^ 0x85ebca77u * uint32_t( y ) ^ City::source.data.seed;
	t = ( t ^ ( t >> 16 ) ) * 0x7feb352du;
	t = ( t ^ ( t >> 15 ) ) * 0x846ca68bu;
	return t ^ ( t >> 16 );
}
struct Plot {
	bool clipped, swept;
	unsigned cost = 0;
};
struct Review {
	std::vector<Triangle> turf;
	std::set<Point> crowns, seats;
	std::vector<V3> grade;
	Samples samples;
	std::map<Point, Plot> ledgers;
	unsigned cost = 0;

	bool seated() const {
		if ( crowns.empty() || grade.empty() || seats != crowns )
			return false;
		for ( V3 p : grade )
			if ( !supported( turf, p ) )
				return false;
		return true;
	}
	void bounds( const Mesh& m, std::span<const City::Boundary> listed, uint32_t seed ) {
		for ( const auto& b : listed ) {
			if ( !simd_equal( b.half, V3{ 70.5f, 128, 15 } ) )
				continue;
			assert( b.centre.z == 15 && b.matter == City::Matter::Stone && b.opticalCount );
			bool planted = false;
			for ( unsigned k = b.opticalFirst; k < b.opticalFirst + b.opticalCount; ++k ) {
				const auto& v = m.vertices.at( m.indices.at( k ) );
				assert( !growth( v ) );
				planted |= v.p.w == 40 && v.p.z == 30 && simd_equal( v.c.xyz, V3{ .057f, .036f, .019f } );
			}
			const int row = std::abs( b.centre.y - 2570 ) > 648;
			const int side = b.centre.y < 2570 ? -1 : 1;
			const int index = int( ( b.centre.x - 1120 ) / 387 );
			const auto h = care( int( seed >> 16 ) + 17 * row, side * ( index + 1 ) );
			const Point p{ b.centre.x, b.centre.y, 0 };
			assert( ledgers.emplace( p, Plot{ planted, !planted && ( h >> 5 ) % 4 == 0 } ).second );
		}
		assert( ledgers.size() == 32 );
	}

	void scan( const Mesh& m, V3 offset ) {
		std::set<std::pair<uint32_t, uint32_t>> edges;
		std::set<uint32_t> visited;
		for ( size_t k = 0; k < m.indices.size(); k += 3 ) {
			const auto* t = m.indices.data() + k;
			const auto& a = m.vertices.at( t[0] );
			const auto& b = m.vertices.at( t[1] );
			const auto& c = m.vertices.at( t[2] );
			auto soil = []( const Vertex& v ) {
				return v.p.w == 40 && v.n.w == .89f && v.uv.w == -1 && v.p.z == 0;
			};
			if ( soil( a ) && soil( b ) && soil( c ) ) {
				turf.push_back( { a.p.xyz + offset, b.p.xyz + offset, c.p.xyz + offset } );
				continue;
			}
			if ( !growth( a ) && !growth( b ) && !growth( c ) )
				continue;
			const V3 n = simd_cross( b.p.xyz - a.p.xyz, c.p.xyz - a.p.xyz );
			assert( simd_length( n ) > .001f && ( a.p.z > 0 || b.p.z > 0 || c.p.z > 0 ) );
			const bool mat = a.n.w == .836f;
			if ( mat )
				assert( n.z > 0 );
			const V3 q = a.p.xyz + offset;
			const float side = q.y > 2570 ? 1.f : -1.f;
			const float x = 1120 + 387 * std::round( ( q.x - 1120 ) / 387 );
			const float y = 2570 + side * ( std::abs( q.y - 2570 ) > 648 ? 885 : 411 );
			auto& plot = ledgers.at( Point{ x, y, 0 } );
			++plot.cost;
			++cost;
			for ( unsigned i = 0; i < 3; ++i ) {
				const auto& v = m.vertices.at( t[i] );
				assert( growth( v ) && v.n.w == a.n.w && v.uv.w == 0 && v.uv.z == 0 && v.c.w == 0 );
				assert( std::isfinite( simd_reduce_add( v.p + v.n + v.c + v.uv ) ) );
				assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .001f );
				assert( simd_reduce_min( v.c.xyz ) > 0 && simd_reduce_max( v.c.xyz ) < 1 );
				const V3 p = v.p.xyz + offset;
				const float dx = std::abs( p.x - x ), end = ( y - p.y ) * side;
				const bool flank = dx > 70.5f && dx < 87 && std::abs( end ) > 30 && std::abs( end ) < 121;
				const bool toe = dx < 66 && end > 128 && end < 145;
				assert( ( flank || toe ) && std::abs( p.y - 2570 ) > 265 );
				assert( p.z >= 0 && p.z < ( plot.clipped ? 11.2f : 20.f ) );
				if ( !mat )
					assert( edges.emplace( t[i], t[( i + 1 ) % 3] ).second );
				if ( !visited.insert( t[i] ).second )
					continue;
				samples.insert( { p.x, p.y, p.z, v.n.x, v.n.y, v.n.z, v.n.w, v.c.x, v.c.y, v.c.z } );
				if ( mat && !p.z )
					grade.push_back( p );
				if ( mat && p.z )
					crowns.insert( { p.x, p.y, p.z } );
				if ( !mat && v.n.z < 0 )
					seats.insert( { p.x, p.y, p.z } );
			}
		}
		for ( auto [a, b] : edges )
			assert( edges.contains( { b, a } ) );
	}
};

Samples garden( int x, int y, unsigned& swept ) {
	const V3 base{ x * City::block, y * City::block, 0 };
	const bool valid = City::landUse( x, y ) == City::Use::Cemetery;
	Samples fine;
	City city;
	for ( int lod : { 0, 1, 2 } ) {
		bool seen = false;
		const V3 eye = base + V3{ 2500, 2500 + lod * City::block, 0 };
		city.stream( eye, [&]( const City::Parcel& lot, const Mesh& m ) {
			if ( lot.x != x || lot.y != y )
				return;
			assert( !seen && lot.lod == lod );
			seen = true;
			Review proof;
			if ( valid && lod < 2 )
				proof.bounds( m, city.boundaries( lot ), care( x, y ) );
			proof.scan( m, lot.origin - base );
			if ( !valid || lod > 1 ) {
				assert( !proof.cost && proof.samples.empty() );
				return;
			}
			unsigned kept = 0, rough = 0;
			for ( const auto& [position, plot] : proof.ledgers ) {
				if ( plot.swept ) {
					assert( !plot.cost );
					swept += lod == 0;
				} else if ( plot.clipped ) {
					assert( plot.cost == ( lod ? 24u : 84u ) );
					++kept;
				} else {
					assert( plot.cost == ( lod ? 20u : 96u ) || plot.cost == ( lod ? 30u : 144u ) );
					++rough;
				}
			}
			assert( kept >= 8 && rough && proof.cost <= ( lod ? 912u : 4128u ) );
			assert( proof.seated() );
			if ( !lod )
				fine = proof.samples;
			else
				assert( std::includes( fine.begin(), fine.end(), proof.samples.begin(), proof.samples.end() ) );
			std::printf( "Sward %d,%d LOD %d kept %u rough %u, %u triangles, %zu contacts\n", x, y, lod, kept,
						 rough, proof.cost, proof.grade.size() );
			proof.grade.front().z = .01f;
			assert( !proof.seated() );
			proof.grade.front().z = 0;
			proof.seats.erase( proof.seats.begin() );
			assert( !proof.seated() );
			proof.seats = proof.crowns;
			proof.turf.clear();
			assert( !proof.seated() );
		} );
		assert( seen );
		if ( valid && lod < 2 ) {
			const V3 a = base + V3{ 735, 2570, 0 }, b = base + V3{ 4250, 2570, 0 };
			assert( simd_equal( city.travel( a, b, 28, 170 ), b ) );
			assert( simd_equal( city.travel( b, a, 28, 131 ), a ) );
		}
	}
	return fine;
}

void dates() {
	namespace d = orra::resources::Phenology;
	const auto site = Variation::at( StaticTile::source.uuid, StaticTile::source.data.seed, 9, 15 );
	auto generation = [&]( const planting::Date& date ) {
		Mesh m;
		planting::sward::ledgerEdge(
			m, V3{}, V3{ 0, -1, 0 }, false, true, site,
			[]( V3 p, V3 n, V3 c ) {
				return Vertex{
					simd_make_float4( p, 40 ), simd_make_float4( n, 0 ), simd_make_float4( c, 0 ), {} };
			},
			date );
		return m;
	};
	const auto june = generation( d::Estuary );
	for ( const auto& date : d::all ) {
		const auto m = generation( date );
		assert( june.indices == m.indices && june.vertices.size() == m.vertices.size() );
		unsigned lower = 0;
		for ( size_t i = 0; i < m.vertices.size(); ++i ) {
			const auto& v = m.vertices[i];
			const auto& ref = june.vertices[i];
			assert( simd_equal( v.c, ref.c ) && v.p.z <= ref.p.z );
			// Crease offsets roll in XY as their stem settles. The bed and
			// exact attachment coordinates of every fold must stay fixed.
			if ( v.n.w == .836f || v.n.z < 0 )
				assert( simd_equal( v.p, ref.p ) );
			lower += v.p.z < ref.p.z;
		}
		assert( bool( lower ) == ( date.uuid == d::January.uuid || date.uuid == d::April.uuid ||
								   date.uuid == d::November.uuid ) );
	}
}
} // namespace

int main() {
	dates();
	unsigned swept = 0;
	const auto west = garden( -199, 3, swept );
	const auto centre = garden( -2, 4, swept );
	assert( !west.empty() && !centre.empty() && west != centre && swept );
	assert( garden( 0, 0, swept ).empty() );
}
