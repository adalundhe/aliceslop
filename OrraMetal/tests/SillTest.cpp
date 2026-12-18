// Link as BondTest. Trace the uploaded triangles, including the signed
// origin offset, and independently check the published optical owners.
#include "Game/City/City.hpp"
#include "Resources/Generated/Factors.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
using namespace orra;

struct Hit {
	float y = 3590;
	int material = 0;
	size_t first = 0;
};
struct Triangle {
	V3 a, b, c;
	int material;
	size_t first;
};
struct Survey {
	std::vector<Triangle> work;
	Hit ray( float x, float z, bool strip = false ) const {
		Hit hit;
		for ( const auto& t : work ) {
			if ( strip && t.material == 42 && t.a.y > 3550 && t.a.y < 3555 )
				continue;
			const V3 u = t.b - t.a, v = t.c - t.a;
			const float area = u.x * v.z - u.z * v.x;
			if ( std::abs( area ) < .001f )
				continue;
			const float l = ( ( x - t.a.x ) * v.z - ( z - t.a.z ) * v.x ) / area;
			const float r = ( u.x * ( z - t.a.z ) - u.z * ( x - t.a.x ) ) / area;
			if ( l < -.00001f || r < -.00001f || l + r > 1.00001f )
				continue;
			const float y = t.a.y + l * u.y + r * v.y;
			if ( y < hit.y && y >= 3535 )
				hit = { y, t.material, t.first };
		}
		return hit;
	}
};
struct Trace {
	int side = 0;
	float y = 0;
};
struct Profile {
	int shutter = -1;
	std::array<Trace, 9> scars{};
	unsigned ties = 0;
};
Profile observe( const City& city, const City::Parcel& page, const Mesh& mesh ) {
	const int level = page.lod;
	const V3 shift = page.origin - V3{ page.x * City::block, page.y * City::block, 0 };
	const float pitch = resources::Factors::Canal.data.yard;
	const auto bounds = city.boundaries( page );
	Survey s;
	std::array<bool, 9> blind{}, freight{};
	int low = 0;
	auto pos = [&]( size_t i ) -> V3 { return mesh.vertices.at( mesh.indices.at( i ) ).p.xyz + shift; };
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto& v = mesh.vertices.at( mesh.indices[i] );
		const V3 a = pos( i ), b = pos( i + 1 ), c = pos( i + 2 );
		if ( a.z > 750 || a.z < 0 || a.x < 780 || a.x > 4220 || a.y < 3535 || a.y > 3629 )
			continue;
		if ( v.p.w == 43 && v.n.z > .9f && a.y >= 3583.5f && a.z > .5f && a.z < 2.5f && a.y == 3606 )
			++low;
		s.work.push_back( { a, b, c, int( v.p.w ), i } );
		if ( v.n.y > -.99f )
			continue;
		const auto bay = int( std::round( ( a.x - 2500 ) / pitch ) ) + 4;
		const float x = 2500 + pitch * ( bay - 4 );
		if ( v.p.w == 42 && a.x == x - 91 && a.y == 3556 && a.z == 68 )
			blind.at( bay ) = true;
		if ( v.p.w == 43 && a.x == x - 113 && a.y == 3536 && a.z == 319 )
			freight.at( bay ) = true;
	}
	assert( low == ( !level ? 16 : 0 ) );
	int paths = 0;
	for ( const auto& patch : s.work ) {
		if ( patch.material != 43 || patch.a.y != 3628.5f || patch.b.y != patch.a.y || patch.c.y <= patch.a.y ||
			 std::abs( patch.b.x - patch.a.x - 10 ) > .03f )
			continue;
		assert( !patch.a.z && !patch.b.z && !patch.c.z );
		const float axis = .5f * ( patch.a.x + patch.b.x );
		const float gauge = std::abs( std::remainder( axis - 2500, pitch ) );
		assert( gauge > 45.99f && gauge < 57.01f );
		assert( std::any_of( s.work.begin(), s.work.end(), [&]( const Triangle& other ) {
			return other.material == 43 && other.a.y < patch.a.y && simd_equal( other.c, patch.a ) &&
				   simd_equal( other.b, patch.b );
		} ) );
		++paths;
	}
	assert( paths == ( level < 2 ? 4 : 0 ) );
	assert( std::count( freight.begin(), freight.end(), true ) == 2 );
	assert( city.hinges( page ).size() == ( level < 2 ? 4u : 0u ) );
	const auto blocked = std::count( blind.begin(), blind.end(), true );
	assert( blocked == 1 || blocked == 2 );
	Profile p;
	for ( int j = 0; j < 9; ++j ) {
		const float x = 2500 + pitch * ( j - 4 );
		if ( level < 3 ) {
			const auto sill = s.ray( x, 364 ), seat = s.ray( x, 349 );
			assert( sill.material == 43 && sill.y == 3559.5f );
			assert( seat.material == 43 && seat.y > 3549 && seat.y < 3551 );
			const auto west = s.ray( x - 145, 498 ), east = s.ray( x + 145, 498 );
			if ( west.material == 44 && east.material == 44 ) {
				assert( p.shutter == -1 && j > 0 && j < 8 && freight[j] );
				assert( west.y > 3571 && west.y < 3574 && east.y > 3571 && east.y < 3574 );
				assert( s.ray( x + 76, 510 ).material == 45 );
				p.shutter = j;
			}
		}
		if ( level < 2 && j < 8 ) {
			const float end = x + pitch * .5f;
			const auto foot = s.ray( end, 26 ), pier = s.ray( end, 79 ), plate = s.ray( end, 328.5f );
			assert( foot.y == 3583.5f && foot.material == 43 );
			assert( pier.y == 3583.5f && pier.material == 42 );
			if ( plate.material == 44 ) {
				assert( std::abs( plate.y - 3573.23f ) < .04f );
				p.ties |= 1u << j;
				assert( std::any_of( bounds.begin(), bounds.end(), [&]( const City::Boundary& b ) {
					return b.matter == City::Matter::Wood && simd_equal( b.centre, V3{ end, 3990, 328.5f } ) &&
						   simd_equal( b.half, V3{ 10.5f, 361.5f, 13.5f } );
				} ) );
			} else
				assert( plate.y == 3583.5f && plate.material == 42 );
		}
		if ( !blind[j] )
			continue;
		const auto l = s.ray( x - 69, 123 ), r = s.ray( x + 69, 123 );
		if ( level == 3 ) {
			assert( l.y == 3556 && r.y == 3556 );
			continue;
		}
		const int sign = l.y < r.y ? -1 : 1;
		const auto repair = sign < 0 ? l : r, plain = sign < 0 ? r : l;
		assert( repair.material == 42 && repair.y > 3551 && repair.y < 3554 );
		assert( plain.material == 42 && plain.y == 3556 );
		assert( s.ray( x + sign * 69, 123, true ).y == 3556 );
		assert( s.ray( x + sign * 69, 182 ).y == 3556 );
		p.scars[j] = { sign, repair.y };
		if ( level < 2 ) {
			const auto hook = s.ray( x + sign * 82, 204 );
			assert( hook.material == 44 && hook.y == 3545 );
			const auto span = std::find_if( bounds.begin(), bounds.end(), [&]( const City::Boundary& b ) {
				return simd_equal( b.centre, V3{ x, 3559.75f, 171 } ) && b.matter == City::Matter::Wood;
			} );
			assert( span != bounds.end() );
			for ( auto hit : { repair, hook } )
				assert( hit.first >= span->opticalFirst &&
						hit.first + 3 <= span->opticalFirst + span->opticalCount );
		}
	}
	if ( level < 2 ) {
		assert( ( p.ties & 129u ) == 129u );
		assert( std::popcount( p.ties ) == 4 );
	}
	assert( ( p.shutter >= 0 ) == ( level < 3 ) );
	std::printf( "Quay %d,%d LOD%d, %d closures, shutters over %d, beam ties %02x\n", page.x, page.y, level,
				 int( blocked ), p.shutter, p.ties );
	return p;
}

void check( int x, int y ) {
	const V3 base{ x * City::block, y * City::block, 0 };
	City city;
	Profile first;
	for ( int level : { 0, 1, 2, 3 } ) {
		bool seen = false;
		city.stream( base + V3{ 2500 + level * City::block, 2500, 0 },
					 [&]( const City::Parcel& p, const Mesh& m ) {
						 if ( p.x != x || p.y != y )
							 return;
						 assert( !seen && p.lod == level );
						 seen = true;
						 const auto profile = observe( city, p, m );
						 if ( !level )
							 first = profile;
						 if ( level < 2 )
							 assert( first.ties == profile.ties );
						 if ( level < 3 ) {
							 assert( first.shutter == profile.shutter );
							 for ( int i = 0; i < 9; ++i )
								 assert( first.scars[i].side == profile.scars[i].side &&
										 first.scars[i].y == profile.scars[i].y );
						 }
					 } );
		assert( seen );
		if ( level < 2 ) {
			for ( int i = 0; i < 8; ++i ) {
				const auto at = base + V3{ 1222.5f + 365 * i, 3450, 0 };
				assert( city.collide( at, at + V3{ 0, 200, 0 }, 28 ).y == base.y + 3583.5f - 28 );
			}
		}
	}
}
} // namespace

int main() {
	check( 2, 0 );
	check( 7, -2 );
	check( 17, 0 );
}
