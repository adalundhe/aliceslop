// One decision per parcel in the census. Only the chosen junction and
// control load geometry. Build alongside the ordinary city tests.
#include "Game/City/City.hpp"
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace orra;
namespace {
constexpr int nx = int( City::width / City::block ), ny = int( City::depth / City::block );
constexpr float width = 3580.f / 3;
struct Shape {
	float low = 5000, high = 0;
	bool operator==( const Shape& ) const = default;
};

std::pair<int, int> census() {
	std::array<unsigned, 6> use{};
	std::array<unsigned, 5> corners{};
	std::vector<unsigned> junction( nx * ny );
	std::vector<float> recess( nx * ny );
	unsigned changed = 0;
	double area = 0;
	for ( int y = -ny / 2; y < ny / 2; ++y )
		for ( int x = -nx / 2; x < nx / 2; ++x ) {
			const auto kind = City::landUse( x, y );
			++use.at( size_t( kind ) );
			const auto f = City::forecourt( x, y );
			if ( !f.side ) {
				assert( !f.end && f.depth == 0 );
				continue;
			}
			assert( kind == City::Use::Terrace && std::abs( f.side ) == 1 && std::abs( f.end ) == 1 );
			assert( f.depth == 855 || f.depth == 975 || f.depth == 1220 );
			const int u = x + ( f.side > 0 ), v = y + ( f.end > 0 );
			assert( std::abs( u ) < nx / 2 && std::abs( v ) < ny / 2 );
			const auto i = ( v + ny / 2 ) * nx + u + nx / 2;
			assert( !recess[i] || recess[i] == f.depth );
			recess[i] = f.depth;
			junction[i] |= 1u << ( 2 * ( f.side > 0 ) + ( f.end > 0 ) );
			area += ( 35.8 / 3 ) * ( f.depth * .01 );
			++changed;
		}
	int best = nx + ny, east = 0, north = 0;
	for ( int i = 0; i < nx * ny; ++i ) {
		++corners.at( std::popcount( junction[i] ) );
		const int u = i % nx - nx / 2, v = i / nx - ny / 2;
		// Include at least one negative source coordinate and allow
		// three further levels of streaming east.
		const int distance = std::abs( u ) + std::abs( v );
		if ( junction[i] == 15 && ( u < 0 || v < 0 ) && distance < best && u + 3 < nx / 2 ) {
			best = distance;
			east = u;
			north = v;
		}
	}
	assert( best < nx + ny && changed < use[0] );
	assert( changed == corners[1] + 2 * corners[2] + 3 * corners[3] + 4 * corners[4] );
	std::printf( "Terrace %u court %u cemetery %u quay %u chapel %u landmark %u\n"
				 "Changed %u retained %u released %.2f m2. Junctions with 1/2/3/4 corners %u/%u/%u/%u\n"
				 "Shared square at (%d,%d) cm\n",
				 use[0], use[1], use[2], use[3], use[4], use[5], changed, use[0] - changed, area, corners[1],
				 corners[2], corners[3], corners[4], int( east * City::block ), int( north * City::block ) );
	return { east, north };
}

Shape inspect( const Mesh& m, V3 toLocal, City::Forecourt f, int lod ) {
	Shape wall, ridge;
	const float street = f.side < 0 ? 700 : 4280;
	const float middle = street - f.side * width;
	auto add = []( Shape& shape, float y ) {
		shape.low = std::min( shape.low, y );
		shape.high = std::max( shape.high, y );
	};
	for ( const auto& v : m.vertices ) {
		const V3 q = v.p.xyz + toLocal;
		if ( v.p.w == 42 && v.n.x * f.side > .99f && q.z == 0 && q.x == street )
			add( wall, q.y );
		if ( v.p.w == 46 && v.n.z > .5f && std::abs( q.x - .5f * ( street + middle ) ) < .2f && q.z > 1100 )
			add( ridge, q.y );
	}
	const float a = wall.low - ( f.end < 0 ? f.depth : 0 );
	const float b = wall.high + ( f.end > 0 ? f.depth : 0 );
	assert( 1080 == a || 1121 == a || 1162 == a || 1203 == a );
	assert( 4280 == b || 4258 == b || 4236 == b || 4214 == b );
	assert( ridge.low == wall.low - 32 && ridge.high == wall.high + 32 );
	const float moving = f.end < 0 ? wall.low : wall.high;
	assert( f.end * ( f.centre().y - moving ) >= 450 );
	if ( lod < 3 ) {
		unsigned panes = 0;
		for ( const auto& v : m.vertices ) {
			const V3 q = v.p.xyz + toLocal;
			if ( v.p.w != 45 || v.uv.z > -65536 || q.z != 133 || v.n.x * f.side < .99f ||
				 std::abs( q.x - middle - f.side * 2 ) > .2f )
				continue;
			for ( int i : { 1, 2 } ) {
				const float dy = q.y - moving - f.end * f.depth * i / 3.f;
				if ( std::abs( std::abs( dy ) - 71 ) < .2f )
					panes |= 1u << ( 2 * ( i - 1 ) + ( dy > 0 ) );
			}
		}
		assert( panes == 15 );
	}
	return wall;
}

void contacts( const City& city, const City::Parcel& p, Shape wall, City::Forecourt f, V3 base ) {
	const float axis = f.side < 0 ? 700 + .5f * width : 4280 - .5f * width;
	unsigned count = 0, edges = 0;
	for ( const auto& b : city.boundaries( p ) )
		if ( std::abs( b.centre.x - axis ) < .2f && std::abs( 2 * b.half.x - width ) < .2f && b.half.z > 500 ) {
			assert( b.centre.y - b.half.y == wall.low && b.centre.y + b.half.y == wall.high );
			assert( b.centre.z == b.half.z );
			++count;
		}
	for ( const auto& e : city.drips( p ) ) {
		const auto pitch = ( e.id - 1 ) % 256;
		const unsigned first = f.side < 0 ? 64 : 68;
		if ( pitch < first || pitch > first + 1 )
			continue;
		assert( e.top.y + p.origin.y - base.y == wall.low - 32 );
		assert( e.spanCm.y == wall.high - wall.low + 64 && e.areaM2 > 0 );
		++edges;
	}
	assert( count == 1 && edges == 2 );
	const float face = f.end < 0 ? wall.low : wall.high;
	const V3 point = base + V3{ f.side < 0 ? 1650.f : 3350.f, face, 0 };
	const V3 dir{ 0, float( f.end ), 0 };
	assert( city.shelteredAt( point + 12.f * dir + V3{ 0, 0, 150 } ) );
	assert( !city.shelteredAt( point + 95.f * dir + V3{ 0, 0, 150 } ) );
	assert( simd_distance( city.travel( point + 180.f * dir, point - 60.f * dir, 28, 170 ),
						   point + 28.f * dir ) < .2f );
	const auto first = base + V3{ 516, 720, 0 };
	assert( city.floor( first ) == -16 );
	assert( !city.approach( first ).count );
	const auto stair = city.approach( first + V3{ 0, 0, -16 } );
	const auto landing = city.approach( base + V3{ 484, 720, 0 } );
	assert( landing.count == 32 && simd_equal( landing.start, stair.start ) );
	assert( stair.count == 32 && stair.start.x == base.x + 500 && stair.rise == -16 );
}

void route( const City& city, V3 a, V3 b ) {
	assert( simd_distance( city.travel( a, b, 28, 170 ), b ) < .2f );
	assert( simd_distance( city.travel( b, a, 28, 170 ), a ) < .2f );
	for ( int i = 0; i <= 16; ++i ) {
		const V3 p = a + ( b - a ) * ( float( i ) / 16 );
		assert( city.floor( p ) == p.z && city.room( p, 28, 170 ) );
	}
}
} // namespace

int main() {
	assert( !City::forecourt( -nx / 2 - 1, 0 ).side && !City::forecourt( nx / 2, 0 ).side );
	constexpr std::pair<int, int> controls[] = { { 0, 0 },	{ 0, 1 },	{ -1, -2 }, { 0, -1 },
												 { -1, 0 }, { -1, -1 }, { 1, 0 },	{ 2, 0 } };
	for ( const auto& [x, y] : controls )
		assert( !City::forecourt( x, y ).side );
	const auto [u, v] = census();
	const V3 centre{ u * City::block, v * City::block, 0 };
	City city;
	std::array<Shape, 4> shape{};
	for ( int level : { 0, 1, 2, 3 } ) {
		unsigned checked = 0;
		city.stream( centre + V3{ level * City::block, 0, 0 }, [&]( const City::Parcel& p, const Mesh& m ) {
			if ( p.x < u - 1 || p.x > u || p.y < v - 1 || p.y > v || p.lod != level )
				return;
			const auto f = City::forecourt( p.x, p.y );
			assert( f.side == ( p.x < u ? 1 : -1 ) && f.end == ( p.y < v ? 1 : -1 ) );
			const V3 base{ p.x * City::block, p.y * City::block, 0 };
			const auto wall = inspect( m, p.origin - base, f, level );
			auto& actual = shape.at( ( p.x < u ) * 2 + ( p.y < v ) );
			if ( !level ) {
				actual = wall;
				Mesh sky;
				City::appendSkyline( sky, p.x, p.y );
				assert( inspect( sky, -base, f, 3 ) == actual );
			} else
				assert( wall == actual );
			++checked;
		} );
		assert( checked == ( level == 0 ? 4u : 2u ) );
		if ( level < 2 )
			for ( const auto& p : city.parcels() )
				if ( p.x >= u - 1 && p.x <= u && p.y >= v - 1 && p.y <= v && p.lod == level )
					contacts( city, p, shape.at( ( p.x < u ) * 2 + ( p.y < v ) ), City::forecourt( p.x, p.y ),
							  V3{ p.x * City::block, p.y * City::block, 0 } );
		if ( level )
			continue;
		for ( float x : { -1650.f, 1650.f } )
			route( city, centre + V3{ x, -1380, 0 }, centre + V3{ x, 1710, 0 } );
		for ( float y : { -1380.f, 1710.f } )
			route( city, centre + V3{ -1650, y, 0 }, centre + V3{ 1650, y, 0 } );
		route( city, centre + V3{ -1340, -2500, -1024 }, centre + V3{ 3660, -2500, -1024 } );
	}
	city.stream( V3{ 0, 12620, 0 } );
	assert( std::abs( city.collide( { 0, 12620, 0 }, { 5000, 12620, 0 }, 28 ).x - 672 ) < .2f );
}
