#include "Game/City/Backwater.hpp"
#include "Game/City/TideMark.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <queue>
#include <vector>

using namespace orra;
namespace {
using Plan = environment::Backwater;
using Edge = City::WaterEdge;
constexpr float datum = City::Reach::datumCm;

struct Face {
	V3 a, b, c, n;
	bool wet;
	bool includes( V3 p ) const {
		if ( std::abs( simd_dot( n, p - a ) ) > .06f )
			return false;
		const auto edge = [&]( V3 x, V3 y ) { return simd_dot( simd_cross( y - x, p - x ), n ) >= -.03f; };
		return edge( a, b ) && edge( b, c ) && edge( c, a );
	}
};
std::vector<Face> read( const Mesh& mesh, V3 delta ) {
	std::vector<Face> result;
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto vertex = [&]( unsigned j ) -> const Vertex& {
			return mesh.vertices.at( mesh.indices[i + j] );
		};
		if ( vertex( 0 ).p.w != 47 )
			continue;
		auto a = vertex( 0 ).p.xyz + delta;
		if ( a.x < 2840 || a.x > 3940 || a.y < 1760 || a.y > 2330 )
			continue;
		const auto b = vertex( 1 ).p.xyz + delta, c = vertex( 2 ).p.xyz + delta;
		const V3 raw = simd_cross( b - a, c - a );
		assert( simd_length_squared( raw ) > 1.e-5f );
		const auto n = simd_normalize( raw );
		const bool marked = shore::marked( 47, vertex( 0 ).uv.w );
		for ( int j = 0; j < 3; ++j ) {
			assert( simd_dot( vertex( j ).n.xyz, n ) > .999f );
			assert( shore::marked( 47, vertex( j ).uv.w ) == marked );
			if ( marked )
				assert( shore::level( vertex( j ).uv.w ) == datum );
		}
		result.push_back( { a, b, c, n, marked } );
	}
	return result;
}

bool hasFace( const std::vector<Face>& faces, V3 p, V2 n, bool wet ) {
	for ( auto& s : faces )
		if ( simd_dot( s.n.xy, n ) > .999f && ( !wet || s.wet ) && s.includes( p ) )
			return true;
	return false;
}

struct Audit {
	const City& city;
	V3 base;
	const std::vector<Face>& faces;
	bool solid( V3 q ) const {
		bool blocked = false;
		city.forEachBoundary( StaticTile::at( ( base + q ).xy ),
							  [&]( const City::Parcel& p, uint32_t, const City::Boundary& b ) {
								  if ( b.matter == City::Matter::Water )
									  return;
								  const V3 low{ p.x * City::block, p.y * City::block, 0 };
								  blocked |= simd_all( simd_abs( q - ( low - base ) - b.centre ) <= b.half );
							  } );
		return blocked;
	}
	bool wetted( Edge e, V3 delta ) const {
		if ( e.material != City::Matter::Wood || e.a.z != -257 || e.b.z != -257 || e.topA.z != e.topB.z )
			return false;
		if ( simd_any( e.a.xy != e.topA.xy ) || simd_any( e.b.xy != e.topB.xy ) )
			return false;
		const auto dir = e.b - e.a;
		if ( simd_dot( e.intoWater, simd_normalize( V2{ dir.y, -dir.x } ) ) < .99999f )
			return false;
		const V3 step{ e.intoWater.x, e.intoWater.y, 0 };
		for ( int i = 0; i < 7; ++i ) {
			V3 p = delta + e.a + dir * ( ( i + .5f ) / 7 );
			for ( float z : { -245.f, -178.f, -59.f, -57.f, -54.f, e.topA.z - 3.f } ) {
				p.z = z;
				if ( !hasFace( faces, p, e.intoWater, std::abs( z - datum ) < 3.1f ) )
					return false;
				if ( !solid( p - step ) )
					return false;
				if ( e.a.y + delta.y != Plan::sill || e.b.y + delta.y != Plan::sill ) {
					if ( solid( p + step ) )
						return false;
				}
			}
		}
		return true;
	}
	// A hydraulic connection must exist in the actual horizontal slice.
	// Deliberately closing the throat leaves the other two stations connected.
	bool connected( bool closed ) const {
		constexpr int X = 139, Y = 90;
		std::array<std::array<unsigned char, Y>, X> mark{};
		for ( int i = 0; i < X; ++i )
			for ( int j = 0; j < Y; ++j ) {
				const V3 p{ 2725 + 10.f * i, 1770 + 10.f * j, datum };
				if ( solid( p ) || ( closed && p.x > 3848 && p.x < 3904 && p.y > 1924 && p.y < 2038 ) )
					mark[i][j] = 1;
			}
		std::queue<std::pair<int, int>> todo;
		auto enter = [&]( int x, int y ) {
			if ( x >= 0 && x < X && y >= 0 && y < Y && !mark[x][y] ) {
				mark[x][y] = 2;
				todo.emplace( x, y );
			}
		};
		enter( 48, 75 );
		while ( !todo.empty() ) {
			auto [i, j] = todo.front();
			todo.pop();
			enter( i + 1, j );
			enter( i - 1, j );
			enter( i, j + 1 );
			enter( i, j - 1 );
		}
		assert( mark[29][14] == 2 && mark[48][52] == 1 );
		assert( mark[38][52] == 2 && mark[57][52] == 2 );
		return mark[92][13] == 2;
	}
};

void survey( int x, int y, bool installed ) {
	City city;
	const V3 low{ x * City::block, y * City::block, 0 };
	const auto reach = City::reach( x, y );
	assert( Plan::present( reach ) == installed );
	for ( int lod : { 0, 1, 2, 3 } ) {
		std::vector<Face> faces;
		bool submitted = false;
		city.stream( low + V3{ 2500 - lod * City::block, 2500, 0 },
					 [&]( const City::Parcel& p, const Mesh& mesh ) {
						 if ( p.x != x || p.y != y )
							 return;
						 assert( p.lod == lod );
						 submitted = true;
						 faces = read( mesh, p.origin - low );
					 } );
		assert( submitted );
		bool found = false;
		for ( auto& p : city.parcels() ) {
			if ( p.x != x || p.y != y )
				continue;
			found = true;
			const auto delta = p.origin - low;
			const Audit check{ city, low, faces };
			std::map<uint64_t, std::vector<Edge>> groups;
			unsigned samples = 0;
			for ( auto& e : city.waterEdges( p ) ) {
				if ( unsigned( e.owner ) < Plan::first )
					continue;
				assert( installed && lod < 2 );
				assert( check.wetted( e, delta ) );
				groups[e.owner].push_back( e );
				++samples;
			}
			if ( !installed || lod >= 2 ) {
				assert( groups.empty() && !samples );
				assert( std::none_of( faces.begin(), faces.end(), []( auto& f ) { return f.wet; } ) );
				if ( installed )
					assert( hasFace( faces, V3{ 3240, 2290, datum }, V2{ 1, 0 }, false ) );
				if ( !installed && lod < 2 )
					assert( !check.solid( V3{ 3210, 2290, datum } ) );
				continue;
			}
			assert( groups.size() == 6 && samples == 26 );
			double area = 0;
			for ( const auto& [key, group] : groups ) {
				double twice = 0;
				for ( size_t k = 0; k < group.size(); ++k ) {
					const auto& e = group[k];
					const auto& next = group[( k + 1 ) % group.size()];
					assert( simd_equal( e.b, next.a ) && simd_equal( e.topB, next.topA ) );
					const V2 a = e.a.xy + delta.xy, b = e.b.xy + delta.xy;
					twice += double( a.x ) * b.y - double( a.y ) * b.x;
					const auto id = unsigned( key );
					assert( e.topA.z == ( id < 203 ? -13.f : id == 203 ? 59.f : 4.f ) );
				}
				assert( twice > 0 );
				area += twice * .5;
			}
			assert( area == 3 * 36 * 36 + 60 * 60 + 56 * ( 328.5 + 408 + 158.5 ) );
			Edge bad = groups.begin()->second.front();
			bad.intoWater = -bad.intoWater;
			assert( !check.wetted( bad, delta ) );
			bad = groups.begin()->second.front();
			bad.a.x += 3;
			assert( !check.wetted( bad, delta ) );
			assert( check.connected( false ) && !check.connected( true ) );
			const V3 bay{ 3020, 1910, datum }, quiet{ 3650, 1900, datum }, open{ 3210, 2520, datum };
			for ( V3 station : { open, bay, quiet } ) {
				assert( !check.solid( station ) );
				assert( city.shelteredAt( low + station ) == bool( station.x == bay.x ) );
				assert( city.exposure( low + station ).surfaceCm == 0 );
			}
			assert( check.solid( V3{ 3020, 1910, -13 } ) && !check.solid( V3{ 3020, 1910, -14 } ) );
			assert( city.shelteredAt( low + V3{ 3020, 1910, 7.5 } ) &&
					!city.shelteredAt( low + V3{ 3020, 1910, 8.5 } ) );
			assert( !city.shelteredAt( low + V3{ 3876, 1981, datum } ) );
			unsigned openCm = 0;
			for ( int j = 0; j < 300; j++ )
				openCm += !check.solid( V3{ 3876, 1794.5f + j, datum } );
			assert( openCm == 114 );
			assert( !city.exposure( low + V3{ 3210, 2290, datum - 15 } ).immersion );
			assert( city.exposure( low + V3{ 3020, 1910, -257 } ).immersion == 1 );
			assert( !city.exposure( low + V3{ 3020, 1910, -257.125f } ).immersion );
			assert( !city.exposure( low + V3{ 3020, 1910, 8 } ).spray );
			std::printf( "Backwater (%d,%d) L%d %u sections %.2f m2 114 cm aperture, 3 connected stations, "
						 "pile reversed and entrance closed controls detected\n",
						 x, y, lod, samples, area * .0001 );
		}
		assert( found );
	}
}
} // namespace
int main() {
	survey( 2, 0, true );
	survey( 7, -2, true );
	survey( 3, 2, true );
	survey( 3, 0, false );
}
