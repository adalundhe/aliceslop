#include "Game/City/City.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
using namespace orra;
int main() {
	City city;
	using Lips = std::map<uint32_t, City::Drip>;
	auto observe = [&]( V3 observer ) {
		city.stream( observer );
		Lips lips;
		unsigned slabs = 0;
		double area = 0;
		unsigned valances = 0;
		for ( const auto& parcel : city.parcels() ) {
			for ( const auto& box : city.boundaries( parcel ) ) {
				if ( !box.streetReceiver )
					continue;
				assert( box.matter == City::Matter::Stone );
				assert( std::abs( box.centre.z + box.half.z ) < .01f );
				++slabs;
			}
			for ( auto lip : city.drips( parcel ) ) {
				assert( lip.id && lip.areaM2 > 0 && std::isfinite( lip.areaM2 ) );
				assert( parcel.lod < 2 );
				assert( lip.a.z == lip.b.z && simd_distance( lip.a, lip.b ) > 1.f );
				// Projected area, not sloping area. Occluded samples can only remove area.
				const auto& e = lip.spanCm;
				const auto& u = lip.uphill;
				assert( e.z == 0 && u.z > 0 && simd_length( u.xy ) > 0 );
				const float plan = std::abs( e.x * u.y - e.y * u.x ) * 1.e-4f;
				assert( lip.areaM2 <= plan + .0001f );
				const auto release = ( lip.a + lip.b ) * .5f;
				const auto edge = lip.top + e * .5f;
				const auto run = simd_normalize( u.xy );
				assert( edge.z > release.z && edge.z + u.z > edge.z );
				const auto width = simd_dot( lip.b - lip.a, e ) / simd_length_squared( e );
				const auto directs = city.falls( parcel );
				auto fall = std::find_if( directs.begin(), directs.end(),
										  [&]( const City::Fall& f ) { return f.dripId == lip.id; } );
				if ( fall != directs.end() ) {
					const auto& water = city.boundaries( parcel )[fall->waterBoundary];
					assert( water.matter == City::Matter::Water );
					assert( simd_length( release - fall->mouth + simd_make_float3( run * .5f, .5f ) ) < .003f );
					assert( simd_length( lip.b - lip.a ) == 12.f && width < .03f && width > .009f );
					assert( fall->tangent.z < 0 && simd_length_squared( fall->tangent ) > .9999f );
					assert( std::abs( edge.z - release.z - 6.2f ) < .001f );
				} else if ( edge.z - release.z > 1.f ) {
					++valances;
					assert( simd_all( e == V3{ 56, 0, 0 } ) && simd_all( u == V3{ 0, -388, 64 } ) );
					assert( 9.f - .01f <= width * 56 && width * 56 <= 19.f + .01f );
					assert( std::abs( release.x - edge.x ) < 2.401f );
					assert( 2.89f < release.y - edge.y && release.y - edge.y < 6.11f );
					assert( 57.99f < edge.z - release.z && edge.z - release.z < 67.01f );
					assert( lip.areaM2 <= .0001f * 56 * 388 + .001f );
				} else {
					assert( simd_length( release.xy - edge.xy + run * .5f ) < .002f );
					assert( std::abs( width - 1.f ) < 1.e-5f );
					assert( std::abs( edge.z - release.z - .5f ) < .001f );
				}
				const auto offset = lip.rainCm - lip.top;
				const float t = offset.z / u.z;
				const float s = simd_dot( offset - u * t, e ) / simd_dot( e, e );
				assert( s > 0 && s < 1 && t > 0 && t < 1 );
				assert( simd_length( offset - e * s - u * t ) < .004f );
				if ( std::abs( plan - lip.areaM2 ) < 1.e-5f ) {
					assert( std::abs( s - .5f ) < .0001f && std::abs( t - .5f ) < .0001f );
				}
				lip.rainCm += parcel.origin;
				lip.top += parcel.origin;
				lip.a += parcel.origin;
				lip.b += parcel.origin;
				assert( lips.emplace( lip.id, lip ).second );
				area += lip.areaM2;
			}
		}
		assert( slabs > 0 && !lips.empty() );
		if ( simd_length_squared( observer ) == 0 )
			assert( valances == 14 );
		printf( "Drips %.0f %.0f, %zu lips, %u grade slabs, %.3f m2, %u hems\n", observer.x, observer.y,
				lips.size(), slabs, area, valances );
		return lips;
	};
	auto base = observe( V3{} );
	auto roofs = [&] {
		for ( V3 cap : { V3{ 2714, 0, 580.5f }, V3{ 7270, 209, 915.5f } } ) {
			assert( city.shelteredAt( cap - V3{ 0, 0, .1f } ) );
			assert( city.shelteredAt( cap - V3{ 0, 0, 10.f } ) );
			assert( !city.shelteredAt( cap ) );
			assert( !city.shelteredAt( cap + V3{ 0, 0, .1f } ) );
		}
		assert( !city.shelteredAt( { 2520, 0, 60 } ) );
	};
	roofs();
	auto rebase = observe( V3{ -1251, -1251, 0 } );
	unsigned common = 0;
	for ( auto& [id, lip] : rebase )
		if ( base.contains( id ) ) {
			++common;
			assert( simd_distance( lip.top, base.at( id ).top ) < .01f );
			assert( simd_distance( lip.uphill, base.at( id ).uphill ) < .001f );
			assert( simd_distance( lip.spanCm, base.at( id ).spanCm ) < .001f );
			assert( simd_distance( lip.a, base.at( id ).a ) < .01f &&
					simd_distance( lip.b, base.at( id ).b ) < .01f );
		}
	assert( common > 0 );
	observe( V3{ 10545, 2470, 0 } );
	assert( city.shelteredAt( { 12500, 2517, -57 } ) );
	assert( city.shelteredAt( { 12500, 2517, -.1f } ) );
	assert( !city.shelteredAt( { 12500, 2517, 0 } ) );
	assert( !city.shelteredAt( { 11760, 2517, -57 } ) );
	observe( V3{ -495000, 140000, 0 } );
	observe( V3{ 988450, -702221, 0 } );
	auto again = observe( V3{} );
	roofs();
	assert( again.size() == base.size() );
	for ( auto& [id, lip] : again )
		assert( base.at( id ).areaM2 == lip.areaM2 &&
				simd_distance( base.at( id ).rainCm, lip.rainCm ) < .001f );
}
