// Link as FactorsTest. Probe the actual optical triangles and compare
// them with independent collision witnesses from the published City.
#include "Game/City/City.hpp"
#include "Resources/Generated/Factors.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
using namespace orra;

struct Surface {
	V3 a, b, c;
	float mat, red;
	bool uniform;
};
struct Hit {
	float depth = 50, mat = 0, red = 0;
};

struct Section {
	std::vector<Surface> faces;
	Hit first( float x, float z ) const {
		Hit result;
		for ( const auto& t : faces ) {
			const V3 u = t.b - t.a, v = t.c - t.a;
			const float area = u.x * v.z - u.z * v.x;
			if ( area <= .0001f )
				continue;
			const float l = ( ( x - t.a.x ) * v.z - ( z - t.a.z ) * v.x ) / area;
			const float r = ( u.x * ( z - t.a.z ) - u.z * ( x - t.a.x ) ) / area;
			if ( l < -.00001f || r < -.00001f || l + r > 1.00001f )
				continue;
			const float y = t.a.y + l * u.y + r * v.y;
			if ( y < result.depth )
				result = { y, t.mat, t.red };
		}
		return result;
	}
	// Count the actual outer face triangles, excluding the bevels.
	// Every triangle must span from the worn toe to the head rail.
	bool continuous( float side, float seat, int boards ) const {
		int spans = 0;
		for ( const auto& t : faces ) {
			if ( t.mat != 47 || side * t.a.x <= 0 || t.a.y <= seat || t.a.y >= seat + 1 || t.a.y != t.b.y ||
				 t.a.y != t.c.y )
				continue;
			const float toe = std::min( { t.a.z, t.b.z, t.c.z } );
			const float head = std::max( { t.a.z, t.b.z, t.c.z } );
			if ( !t.uniform || toe < 6 || toe > 9.61f || head != 301.75f )
				return false;
			++spans;
		}
		return spans == 2 * boards;
	}
	bool attached( float side, int level, float seat ) const {
		for ( float h : { 22.f, 133.f, 309.f } ) {
			const auto blade = first( side * 66.f, h ), pin = first( side * 90.f, h );
			const auto heel = first( side * 96.f, level < 2 ? h - 9.f : h );
			if ( blade.mat != 44 || pin.mat != 44 || heel.mat != 44 ||
				 std::abs( blade.depth - ( seat - 4.5f ) ) > .08f )
				return false;
			if ( level < 2 &&
				 ( pin.depth > blade.depth - 1.f || std::abs( heel.depth - seat + 7.75f ) > .08f ) )
				return false;
		}
		return true;
	}
};

struct Pair {
	float x, seat, tint;
	bool operator==( const Pair& ) const = default;
};
using Row = std::array<Pair, 2>;

Row observe( const Mesh& m, V3 shift, int level, std::span<const City::Boundary> bounds ) {
	Row row{};
	size_t seen = 0;
	const auto yard = resources::Factors::Canal.data.yard;
	auto pos = [&]( size_t index ) -> V3 { return m.vertices.at( m.indices.at( index ) ).p.xyz + shift; };
	for ( size_t start = 0; start < m.indices.size(); start += 3 ) {
		const auto& v = m.vertices.at( m.indices[start] );
		const V3 a = pos( start );
		if ( v.p.w != 43 || v.n.y > -.99f || a.y != 3536 || a.z != 319 )
			continue;
		const float x = a.x + 113;
		if ( std::abs( std::remainder( x - 2500, yard ) ) > .05f || std::abs( x - 2500 ) > 4 * yard )
			continue;
		const V3 foot{ x, 3536, 0 };
		const auto b = std::find_if( bounds.begin(), bounds.end(), [&]( const auto& box ) {
			return simd_equal( box.centre, foot + V3{ 0, 23.75f, 330.5f } );
		} );
		assert( ( b != bounds.end() ) == ( level < 2 ) );
		size_t count = 72;
		if ( level < 2 ) {
			assert( bounds.end() - b >= 6 );
			assert( b->matter == City::Matter::Stone && simd_equal( b->half, V3{ 113, 23.75f, 11.5f } ) );
			assert( b[1].matter == City::Matter::Stone && simd_equal( b[1].half, V3{ 97, 23.75f, 2.5f } ) );
			for ( unsigned j = 0; j < 2; ++j ) {
				const float hand = j ? 1.f : -1.f;
				const auto& pier = b[2 + j];
				assert( simd_equal( pier.centre, foot + V3{ 105 * hand, 23.75f, 159.5f } ) );
				assert( pier.matter == City::Matter::Stone &&
						simd_equal( pier.half, V3{ 8, 23.75f, 159.5f } ) );
				const auto& leaf = b[4 + j];
				assert( leaf.centre.x == x + 45.0625f * hand && leaf.centre.z == 161.5f );
				assert( leaf.matter == City::Matter::Wood &&
						simd_equal( leaf.half, V3{ 44.4375f, 2.5f, 155.5f } ) );
			}
			count = 0;
			for ( int j = 0; j < 6; ++j ) {
				const auto& block = b[j];
				assert( block.opticalFirst == start + count * 3 && block.opticalCount &&
						!( block.opticalCount % 3 ) && !block.lampZ );
				count += block.opticalCount / 3;
			}
			assert( count <= ( level ? 270u : 622u ) );
		}
		Section shape;
		for ( size_t i = start; i < start + 3 * count; i += 3 ) {
			const auto& face = m.vertices.at( m.indices.at( i ) );
			const V3 p = pos( i ) - foot, q = pos( i + 1 ) - foot, r = pos( i + 2 ) - foot;
			for ( auto u : { p, q, r } )
				assert( std::abs( u.x ) <= 113 && u.y >= 0 && u.y <= 47.5f && u.z >= 0 && u.z <= 342 );
			assert( face.c.w == 0 && ( face.p.w == 43 || face.p.w == 44 || face.p.w == 47 ) );
			assert( simd_dot( simd_cross( q - p, r - p ), face.n.xyz ) > .001f );
			const bool even = simd_equal( face.c, m.vertices.at( m.indices.at( i + 1 ) ).c ) &&
							  simd_equal( face.c, m.vertices.at( m.indices.at( i + 2 ) ).c );
			shape.faces.push_back( { p, q, r, face.p.w, face.c.x, even } );
		}
		const Hit gap = shape.first( 0, 185 ), threshold = shape.first( 0, 2 );
		const float seat = shape.first( 7, 185 ).depth + 1.5f;
		assert( seat == 23 || seat == 25 || seat == 27 );
		if ( level < 2 ) {
			assert( gap.mat == 0 && gap.depth == 50 );
			assert( b[4].centre.y == foot.y + seat + 1 && b[5].centre.y == b[4].centre.y );
		} else
			assert( gap.mat == 47 && gap.depth == seat + 6 );
		assert( threshold.mat == 43 && threshold.depth == 0 );
		for ( float side : { -1.f, 1.f } ) {
			const auto pier = shape.first( 104 * side, 185 );
			const auto stile = shape.first( 7 * side, 185 ), hinge = shape.first( 83 * side, 185 );
			const auto timber = shape.first( 44 * side, 185 );
			assert( pier.mat == 43 && pier.depth == 0 );
			assert( stile.mat == 47 && stile.depth == seat - 1.5f && hinge.depth == stile.depth );
			assert( timber.mat == 47 && timber.depth > seat && timber.depth < seat + 1 );
			assert( shape.attached( side, level, seat ) );
			if ( level < 2 ) {
				int joints = 0;
				bool cut = false;
				for ( int quarter = 69; quarter <= 291; ++quarter ) {
					const bool next = shape.first( side * .25f * quarter, 185 ).depth > seat + 1.15f;
					joints += next && !cut;
					cut = next;
				}
				assert( joints == 3 || joints == 4 );
				assert( shape.continuous( side, seat, joints + 1 ) );
				auto cutBoard = shape;
				for ( auto& t : cutBoard.faces )
					if ( t.mat == 47 && side * t.a.x > 0 && t.a.y > seat && t.a.y < seat + 1 )
						t.a.z = t.b.z = 41;
				assert( !cutBoard.continuous( side, seat, joints + 1 ) );
				assert( cutBoard.continuous( -side, seat, joints + 1 ) );
			}
		}
		if ( !level ) {
			const int left = shape.first( -8.25f, 124 ).mat == 44;
			const int right = shape.first( 8.25f, 124 ).mat == 44;
			assert( left + right == 1 );
		}
		row.at( seen++ ) = { x, seat, shape.first( 7, 185 ).red };
		std::erase_if( shape.faces, []( const Surface& f ) { return f.mat == 44 && f.a.x < 0; } );
		assert( !shape.attached( -1, level, seat ) && shape.attached( 1, level, seat ) );
		std::printf( "Taking-in %.0f LOD%d, %.0f cm seat, %zu triangles\n", x, level, seat, count );
		// Both triangles in the lintel start at the same corner.
		start += 3;
	}
	assert( seen == 2 && row[0].x != row[1].x );
	return row;
}

Row check( int x, int y ) {
	const V3 base{ x * City::block, y * City::block, 0 };
	Mesh distant;
	City::appendSkyline( distant, x, y );
	const auto skyline = observe( distant, -base, 3, {} );
	City city;
	for ( int level : { 0, 1, 2, 3 } ) {
		bool found = false;
		city.stream( base + V3{ 2500 + level * City::block, 2500, 0 },
					 [&]( const City::Parcel& p, const Mesh& m ) {
						 if ( p.x != x || p.y != y )
							 return;
						 assert( p.lod == level );
						 found = true;
						 assert( skyline == observe( m, p.origin - base, level, city.boundaries( p ) ) );
					 } );
		assert( found );
		if ( level > 1 )
			continue;
		for ( const auto& door : skyline ) {
			for ( float radius : { 15.f, 28.f, 36.f } ) {
				const V3 a = base + V3{ door.x + 42, 3460, 0 }, into{ 0, 180, 0 };
				const auto stop = city.collide( a, a + into, radius );
				assert( stop.y == base.y + 3536 + door.seat - 1.5f - radius && city.room( stop, radius, 165 ) );
				assert( !city.room( stop + V3{ 0, .25f, 0 }, radius, 165 ) );
				const V3 clear = base + V3{ door.x, 3460, 0 } + V3{ door.x < 2500 ? 182.5f : -182.5f, 0, 0 };
				assert( city.collide( clear, clear + into, radius ).y == base.y + 3583.5f - radius );
			}
		}
	}
	return skyline;
}
} // namespace

int main() {
	const auto river = check( 2, 0 );
	const auto yard = check( 7, -2 );
	assert( river != yard );
}
