#include "Game/City/City.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <string_view>
using namespace orra;

namespace {
// A winding check on the actual submitted water triangles. Use half cm
// integers only after checking that each point falls on the lattice.
struct Point {
	int x, y;
	auto operator<=>( const Point& ) const = default;
};
struct Use {
	int count{}, flow{};
};
using Side = std::pair<Point, Point>;
constexpr int side = 10000, westCm2 = 7198, eastCm2 = 7442, southCm2 = 4878, northCm2 = 5122;
bool open( Point a, Point b ) {
	return ( a.x == b.x && ( a.x == 0 || a.x == side ) && a.y >= southCm2 && b.y <= northCm2 ) ||
		   ( a.y == b.y && ( a.y == 0 || a.y == side ) && a.x >= westCm2 && b.x <= eastCm2 );
}
bool shore( Point a, Point b ) {
	return ( a.x == b.x && ( a.x == westCm2 || a.x == eastCm2 ) && ( b.y <= southCm2 || a.y >= northCm2 ) ) ||
		   ( a.y == b.y && ( a.y == southCm2 || a.y == northCm2 ) && ( b.x <= westCm2 || a.x >= eastCm2 ) );
}
struct Surface {
	std::map<Side, Use> half;
	long long area8{};
	int bad{}, triangles{}, buried{}, wide{}, deep{};
	void add( Point a, Point b ) {
		int flow = 1;
		if ( b < a ) {
			std::swap( a, b );
			flow = -1;
		}
		Use& u = half[{ a, b }];
		u.count++;
		u.flow += flow;
	}
	bool sealed() const {
		if ( bad || buried || wide || area8 != 8ll * ( 2 * 5000 * 122 - 122 * 122 ) )
			return false;
		int mouths = 0, joins = 0;
		for ( const auto& [edge, u] : half ) {
			const auto [p, q] = edge;
			if ( u.count == 2 && u.flow == 0 ) {
				if ( open( p, q ) || shore( p, q ) )
					return false;
				if ( ( p.x == q.x && ( p.x == westCm2 || p.x == eastCm2 ) && p.y >= southCm2 &&
					   q.y <= northCm2 ) ||
					 ( p.y == q.y && ( p.y == southCm2 || p.y == northCm2 ) && p.x >= westCm2 &&
					   q.x <= eastCm2 ) )
					++joins;
				continue;
			}
			if ( u.count != 1 || std::abs( u.flow ) != 1 )
				return false;
			if ( open( p, q ) ) {
				if ( q.x - p.x + q.y - p.y != 61 )
					return false;
				++mouths;
			} else if ( !shore( p, q ) )
				return false;
		}
		return joins == 16 && mouths == 16;
	}
};
Surface inspect( const City::Parcel& p, const Mesh& mesh ) {
	Surface s;
	const auto delta = p.origin - V3{ p.x * City::block, p.y * City::block, 0 };
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto& a = mesh.vertices.at( mesh.indices[i] );
		if ( a.p.w != 48 )
			continue;
		if ( a.p.z > -512 ) {
			++s.deep;
			continue;
		}
		Point points[3];
		for ( int k = 0; k < 3; ++k ) {
			const auto& v = mesh.vertices.at( mesh.indices[i + k] );
			const V3 u = v.p.xyz + delta;
			if ( v.p.w != 48 || v.uv.w != .1f || std::abs( u.z + 1023.9f ) > .0002f || v.n.z != 1.f )
				++s.buried;
			Point q{ int( std::round( 2 * u.x ) ), int( std::round( 2 * u.y ) ) };
			if ( q.x != 2 * u.x || q.y != 2 * u.y || q.x < 0 || q.y < 0 || q.x > side || q.y > side )
				++s.bad;
			points[k] = q;
		}
		auto [x, y, z] = points;
		const int det = ( y.x - x.x ) * ( z.y - x.y ) - ( z.x - x.x ) * ( y.y - x.y );
		if ( det <= 0 )
			++s.bad;
		s.area8 += det;
		for ( int k = 0; k < 3; ++k ) {
			const Point a = points[k], b = points[( k + 1 ) % 3];
			if ( std::max( std::abs( a.x - b.x ), std::abs( a.y - b.y ) ) > 62 )
				++s.wide;
			s.add( a, b );
		}
		++s.triangles;
	}
	return s;
}
} // namespace

int main( int argc, char** argv ) {
	City city;
	int count[2]{}, rejected{}, channels{}, deep{}, buried{};
	bool probe = argc == 2 && std::string_view( argv[1] ) == "--measure";
	for ( V3 eye : { V3{ 0, 0, -1024 }, V3{ 10545, 2470, 0 }, V3{ -994500, -744900, -1024 },
					 V3{ 998000, 746000, -1024 }, V3{ 0, 0, -1024 } } ) {
		city.stream( eye, [&]( const City::Parcel& p, const Mesh& mesh ) {
			auto s = inspect( p, mesh );
			if ( p.lod > 1 ) {
				assert( !s.triangles );
				return;
			}
			deep += s.deep > 0;
			assert( s.triangles );
			buried += s.buried;
			channels += s.triangles;
			++count[p.lod];
			if ( !s.sealed() ) {
				if ( !rejected )
					std::printf( "Runlet %d,%d lod %d, area %.3f, signed %d non-top %d long %d\n", p.x, p.y,
								 p.lod, s.area8 / 8., s.bad, s.buried, s.wide );
				++rejected;
				assert( probe );
			}
			if ( !probe ) {
				auto join = s.half.find( { { westCm2, southCm2 }, { westCm2, southCm2 + 61 } } );
				assert( join != s.half.end() );
				--join->second.count;
				assert( !s.sealed() );
			}
		} );
	}
	std::printf( "Runlet %d near + %d mid, %d with a separate basin, %d faces, %d buried corners, %d failed\n",
				 count[0], count[1], deep, channels, buried, rejected );
	assert( count[0] && count[1] && deep && ( probe ? rejected > 0 : !rejected ) );
}
