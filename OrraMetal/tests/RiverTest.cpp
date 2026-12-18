#include "Game/City/City.hpp"
#include <array>
#include <cassert>
#include <cstdio>
using namespace orra;

static void checkBays( const City& city, V3 origin ) {
	// The closed frame meets the capsule before the backing brick.
	// The original brick remains reachable halfway between bays.
	for ( int i = -4; i <= 4; ++i ) {
		const float centre = 2500 + 365.f * i;
		float plane = 3536;
		for ( const auto& page : city.parcels() )
			if ( page.x * City::block == origin.x && page.y * City::block == origin.y )
				for ( const auto& b : city.boundaries( page ) )
					if ( b.matter == City::Matter::Wood && b.centre.x == centre + 45.0625f &&
						 simd_equal( b.half, V3{ 44.4375f, 2.5f, 155.5f } ) )
						plane = b.centre.y - b.half.y;
		for ( float r0 : { 15.f, 28.f, 36.f } ) {
			auto forward = [&]( float dx ) {
				auto start = origin + V3{ centre + dx, 3460, 0 };
				return city.collide( start, start + V3{ 0, 200, 0 }, r0 );
			};
			auto hit = forward( 42 );
			assert( hit.y == origin.y + plane - r0 );
			assert( forward( -42 ).y == hit.y && forward( 105 ).y == origin.y + 3536 - r0 );
			assert( city.room( hit, r0, 165 ) );
			assert( !city.room( hit + V3{ 0, .25f, 0 }, r0, 165 ) );
			if ( i != 4 )
				assert( forward( 182.5f ).y == origin.y + 3583.5f - r0 );
		}
	}
}
int main() {
	City city;
	std::array<int, 6> use{};
	double length = 0;
	for ( int y = -150; y < 150; ++y )
		for ( int x = -200; x < 200; ++x ) {
			const auto lot = City::landUse( x, y );
			++use.at( size_t( lot ) );
			const auto r = City::reach( x, y );
			assert( ( r.right > r.left ) == ( lot == City::Use::Quay ) );
			if ( y != 0 || x < 2 ) {
				if ( lot == City::Use::Quay )
					assert( r.left == 805 && r.right == 4195 );
				continue;
			}
			assert( r.west > 0 && r.west <= 805 && r.east < 5000 && r.east >= 4195 );
			assert( r.left == ( x == 2 ? 805 : 0 ) && r.right == ( x == 199 ? 4195 : 5000 ) );
			if ( x < 199 )
				assert( 5000 - r.east == City::reach( x + 1, y ).west );
			length += r.right - r.left;
		}
	assert( length == 988390. );
	std::printf( "120000 parcels: terrace %d court %d grave %d quay %d chapel %d landmark %d. River %.1f m\n",
				 use[0], use[1], use[2], use[3], use[4], use[5], length * .01 );
	city.sky = weather::Sky::at( 100 * SimulationHz );
	for ( int x : { 2, 3, 75, 198, 199 } ) {
		const auto r = City::reach( x, 0 );
		const V3 origin{ x * City::block, 0, 0 };
		int wet = 0, corners = 0;
		city.stream( origin + V3{ 2500, 2535, 0 }, [&]( const City::Parcel& p, const Mesh& m ) {
			if ( p.x != x || p.y != 0 )
				return;
			for ( auto& v : m.vertices )
				if ( v.p.w == 48 && v.uv.w == 200 ) {
					assert( v.p.z == -57 && v.p.x >= r.left && v.p.x <= r.right && v.p.y >= 1750 &&
							v.p.y <= 3320 );
					if ( ( v.p.x == r.left || v.p.x == r.right ) && ( v.p.y == 1750 || v.p.y == 3320 ) )
						++corners;
					++wet;
				}
		} );
		assert( corners == 4 && wet == 67 * ( 1 + int( std::ceil( ( r.right - r.left ) / 24.f ) ) ) );
		unsigned volumes = 0, bays = 0, flaps = 0;
		for ( auto& p : city.parcels() )
			if ( p.x == x && p.y == 0 )
				for ( auto& b : city.boundaries( p ) ) {
					V3 lo = b.centre - b.half, hi = b.centre + b.half;
					if ( b.matter == City::Matter::Wood &&
						 simd_equal( b.half, V3{ 44.4375f, 2.5f, 155.5f } ) ) {
						assert( lo.z == 6 && hi.z == 317 && b.opticalCount );
						++flaps;
					}
					if ( b.matter == City::Matter::Wood && lo.y == 3536 && lo.z == 0 ) {
						assert( hi.y == 3583.5f && hi.z == 342 && b.half.x == 113 && b.opticalCount );
						++bays;
					}
					if ( b.matter == City::Matter::Water && hi.z == -57 ) {
						assert( lo.x == r.left && hi.x == r.right && lo.z == -257 );
						++volumes;
					}
					// Inside the former stair/bed overlap no solid may cross the water column.
					if ( b.matter != City::Matter::Water && hi.y > 1780 && lo.y < 2259 && hi.x > 2110 &&
						 lo.x < 2490 )
						assert( hi.z <= -257 || lo.z >= -57 );
				}
		assert( volumes == 1 );
		assert( bays == 7 && flaps == 4 );
		checkBays( city, origin );

		// Water is 6 cm below the old navigation proxy. Its surface must
		// receive the full exterior field except under actual bridge decks.
		for ( float bank : { 1760.f, 3110.f } ) {
			const auto open = origin + V3{ bank, 2517, -57 };
			const auto here = city.climate( open );
			const auto outer = city.climate( open, false );
			assert( !here.sheltered && here.rain > 0 && here.rain == outer.rain &&
					simd_equal( here.windMps, outer.windMps ) );
			assert( city.ceiling( open ) > 0 && !city.room( open + V3{ 0, 0, 57 }, 28, 170 ) );
		}
		const auto covered = origin + V3{ 2500, 2517, -57 };
		assert( city.climate( covered ).sheltered && !city.climate( covered ).rain &&
				city.climate( covered, false ).rain && city.climate( covered + V3{ 0, 0, 57 } ).rain );
		for ( float z : { -57.f, -79.f, -80.f, -81.f, -155.f, -257.f, -258.f } ) {
			auto c = city.exposure( origin + V3{ 3140, 2535, z } );
			if ( z >= -257 ) {
				assert( c.surfaceCm == -57 - z && c.immersion == weather::ramp( -1, 95, -57 - z ) );
			} else
				assert( !c.immersion );
		}
		for ( float a : { r.west * .5f, 2500.f, ( r.east + 5000.f ) * .5f } ) {
			V3 p = origin + V3{ a, 2535, 0 };
			assert( city.room( p, 28, 170 ) && city.climate( p ).rain && !city.exposure( p ).spray );
			V3 start = p - V3{ 0, 890, 0 }, end = p + V3{ 0, 890, 0 };
			assert( simd_distance( city.travel( start, end, 28, 170 ), end ) < .1f &&
					simd_distance( city.travel( end, start, 28, 170 ), start ) < .1f );
			if ( r.wet( { a, 2535 } ) ) {
				auto under = p - V3{ 0, 0, 57 };
				assert( city.climate( under ).sheltered && city.exposure( under ).surfaceCm == 0 );
			}
		}
		assert( !city.room( origin + V3{ 3110, 2535, 0 }, 28, 170 ) );
		for ( int j = 0; j < 32; ++j ) {
			V3 p = origin + V3{ 2300, 896.f + 32 * j, -528.f - 16 * j };
			assert( city.floor( p ) == p.z && city.room( p, 28, 170 ) && city.ceiling( p, 28 ) - p.z >= 170 );
		}
		assert( city.exposure( origin + V3{ 3660, 2500, -1024 } ).spray > 0 );
	}
	bool signedBasin = false;
	for ( int x = 3; x < 199 && !signedBasin; ++x )
		for ( int y = -2; y < 0; ++y ) {
			if ( !City::hasBasin( x, y ) )
				continue;
			const V3 lot{ x * City::block, y * City::block, 0 };
			for ( int level = 0; level < 2; ++level ) {
				city.stream( lot + V3{ 2500, 2500 + level * City::block, 0 } );
				bool found = false;
				for ( auto& page : city.parcels() )
					if ( page.x == x && page.y == y ) {
						assert( page.lod == level );
						found = true;
					}
				assert( found );
				checkBays( city, lot );
			}
			std::printf(
				"Loading doors at %d %d, leaf backs, jambs and brickwork, detailed and street levels passed\n",
				x, y );
			signedBasin = true;
			break;
		}
	assert( signedBasin );
	std::puts( "River mesh, decks, wet column, stair clearance and deep collector passed" );
}
