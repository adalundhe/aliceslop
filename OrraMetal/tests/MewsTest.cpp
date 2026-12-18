// Run from the project root, linking City.o. This test never opens a save.
#include "Game/City/City.hpp"
#include <cassert>
#include <cstdio>

using namespace orra;
namespace {
// Check the submitted triangles independently of the motion and weather
// proxies. Cast a finite segment both through and up into the building.
bool hits( const Mesh& mesh, V3 start, V3 end ) {
	const V3 ray = end - start;
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const V3 a = mesh.vertices.at( mesh.indices[i] ).p.xyz;
		const V3 u = mesh.vertices.at( mesh.indices[i + 1] ).p.xyz - a;
		const V3 v = mesh.vertices.at( mesh.indices[i + 2] ).p.xyz - a;
		const V3 p = simd_cross( ray, v );
		const float det = simd_dot( u, p );
		if ( std::abs( det ) < .00001f )
			continue;
		const V3 d = start - a;
		const float x = simd_dot( d, p ) / det;
		if ( x < 0 || x > 1 )
			continue;
		const V3 q = simd_cross( d, u );
		const float y = simd_dot( ray, q ) / det;
		const float t = simd_dot( v, q ) / det;
		if ( y >= 0 && x + y <= 1 && t >= 0 && t <= 1 )
			return true;
	}
	return false;
}
// Trace actual uploaded surfaces. Identical positions with different
// triangle diagonals defeat tests based only on index or triangle hashes.
void roofSection( int x, int y ) {
	City city;
	city.startWeather( 100 );
	const V3 base{ City::block * x, City::block * y, 0 };
	for ( int lod : { 0, 1 } ) {
		bool checked = false;
		city.stream(
			base + V3{ 2500.f + 5000 * lod, 2500, 0 }, [&]( const City::Parcel& parcel, const Mesh& mesh ) {
				if ( parcel.x != x || parcel.y != y )
					return;
				assert( parcel.lod == lod );
				checked = true;
				const V3 shift = base - parcel.origin;
				for ( float side : { -1.f, 1.f } ) {
					const V3 xy{ 3031, 2500 + side * 600, 0 };
					const float top = 1450.f - 600 * 350.f / 1460.f;
					Mesh lining, slates;
					for ( auto* m : { &lining, &slates } )
						m->vertices = mesh.vertices;
					for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
						const auto& v = mesh.vertices.at( mesh.indices[i] );
						Mesh* selected = v.p.w == 46 && v.n.z > .95f	? &slates
										 : v.p.w == 47 && v.n.z < -.95f ? &lining
																		: nullptr;
						if ( selected )
							selected->indices.insert( selected->indices.end(), mesh.indices.begin() + i,
													  mesh.indices.begin() + i + 3 );
					}
					auto probe = [&]( const Mesh& m, float dz ) {
						V3 p = shift + xy + V3{ 0, 0, top + dz };
						return hits( m, p - V3{ 0, 0, .25f }, p + V3{ 0, 0, .25f } );
					};
					assert( probe( slates, 0 ) && !probe( lining, 0 ) );
					assert( probe( lining, -22 ) && !probe( slates, -22 ) );
					V3 lip = shift + V3{ 2721, 2500 + side * 1460, 1089 };
					assert( hits( mesh, lip - V3{ 0, 2, 0 }, lip + V3{ 0, 2, 0 } ) );
					for ( float edge : { 990.f, 4040.f } ) {
						V3 gable = shift + V3{ edge, xy.y, 1096 };
						assert( hits( mesh, gable - V3{ 2, 0, 0 }, gable + V3{ 2, 0, 0 } ) );
						V3 soffit = shift + V3{ edge + ( edge < 2500 ? 26.f : -26.f ), xy.y, 1078 };
						assert( hits( lining, soffit - V3{ 0, 0, 2 }, soffit + V3{ 0, 0, 2 } ) );
					}
				}
			} );
		assert( checked );
		for ( float side : { -1.f, 1.f } ) {
			const V3 point = base + V3{ 3031, 2500 + side * 600, 1450.f - 600 * 350.f / 1460.f };
			assert( city.climate( point - V3{ 0, 0, 2 } ).sheltered );
			assert( !city.climate( point + V3{ 0, 0, 2 } ).sheltered );
		}
	}
}

void through( City& city, V3 start, V3 end ) {
	const V3 stride = ( end - start ) / 625.f;
	for ( int i = 0; i <= 625; ++i ) {
		const V3 p = start + stride * float( i );
		city.stream( p );
		assert( city.canStand( p ) && city.ceiling( p, 28 ) >= 280 );
		if ( i == 625 )
			break;
		const V3 q = p + stride;
		assert( simd_equal( city.collide( p, q, 28 ), q ) );
		assert( city.landingFloor( p, q.xy ) == 0.f );
	}
}
void checkMews( int x, int y, V3 centre ) {
	const V3 base{ x * City::block, y * City::block, 0 };
	const V3 lane{ 1220, centre.y, 0 };
	const V3 up{ 0, 0, 1 };
	const V3 west{ 0, centre.y, 0 }, east{ City::block, centre.y, 0 };
	const V3 south{ centre.x, 0, 0 }, north{ centre.x, City::block, 0 };
	City city;
	city.sky = weather::Sky::at( 193, true );
	for ( int lod = 3; lod >= 0; --lod ) {
		bool seen = false;
		city.stream( base + V3{ 2500.f + lod * City::block, 2500, 0 },
					 [&]( const City::Parcel& parcel, const Mesh& mesh ) {
						 if ( parcel.x != x || parcel.y != y )
							 return;
						 assert( !seen && parcel.lod == lod );
						 seen = true;
						 const V3 origin = base - parcel.origin;
						 for ( float z : { 10.f, 153.f, 232.f } ) {
							 const V3 eye = origin + up * z;
							 assert( !hits( mesh, eye + west, eye + east ) );
							 assert( !hits( mesh, eye + south, eye + north ) );
							 assert( hits( mesh, eye + west + V3{ 0, 350, 0 }, eye + east + V3{ 0, 350, 0 } ) );
						 }
						 assert( !hits( mesh, origin + centre + up * 10.f, origin + centre + up * 5000.f ) );
						 const V3 from = origin + lane + up * 180.f, to = origin + lane + up * 460.f;
						 assert( hits( mesh, from, to ) );
						 if ( lod == 0 ) {
							 Mesh cut;
							 cut.vertices = mesh.vertices;
							 for ( size_t j = 0; j < mesh.indices.size(); j += 3 ) {
								 const auto& v = mesh.vertices.at( mesh.indices[j] );
								 if ( v.p.z == 424.f && v.n.z < -.99f )
									 continue;
								 cut.indices.insert( cut.indices.end(), mesh.indices.begin() + j,
													 mesh.indices.begin() + j + 3 );
							 }
							 assert( !hits( cut, from, to ) );
						 }
					 } );
		assert( seen );
		if ( lod <= 1 ) {
			const auto wet = city.exposure( base + centre ), dry = city.exposure( base + lane );
			assert( wet.rain > .99f && !wet.sheltered && dry.sheltered && dry.rain == 0 );
			assert( city.ceiling( base + lane ) == 424.f );
			const V3 eye = base + up * 153.f;
			assert( simd_equal( city.camera( eye + west, eye + east ), eye + east ) );
			assert( simd_equal( city.camera( eye + north, eye + south ), eye + south ) );
			assert( city.collide( base + west + V3{ 0, 350, 0 }, base + lane + V3{ 0, 350, 0 }, 28 ).x <
					base.x + 700 );
		}
	}
	for ( float offset : { -64.f, 64.f } ) {
		const V3 row = base + V3{ 0, offset, 0 }, col = base + V3{ offset, 0, 0 };
		through( city, row + west, row + east );
		through( city, row + east, row + west );
		through( city, col + south, col + north );
		through( city, col + north, col + south );
	}
}
} // namespace

int main() {
	roofSection( 0, 0 );
	roofSection( City::choirX, City::choirY );
	std::puts(
		"Boarded section, gable, fascia, soffit and rain line passed for both naves and both detail levels" );
	checkMews( 0, 1, V3{ 2490, 2620, 0 } );
	checkMews( -1, -2, V3{ 2450, 2680, 0 } );
	City control;
	const V3 street{ 0, 12620, 0 };
	control.stream( street );
	const auto stop = control.collide( street, V3{ 5000, 12620, 0 }, 28 );
	std::fprintf( stderr, "Closed terrace at %.6f cm\n", stop.x );
	assert( std::abs( stop.x - 672.f ) < .001f );
	std::puts( "Two rain courts, four exits in both directions, occlusion, shelter and closed terrace passed" );
}
