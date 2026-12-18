// Link as RiverTest. Verify the submitted triangles and the independently
// published contact list for a linked reach and a signed closed basin.
#include "Game/City/City.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
using namespace orra;
using Profile = std::array<int, 40>;
constexpr V3 post{ 7.5f, 7.5f, 50 };
constexpr V3 up{ 0, 0, 1 };

struct Drawing {
	const Mesh& mesh;
	V3 shift;
	bool cuts( const City::Boundary& shape, V3 at ) const {
		// Probe from water to land, limited to this contact's optical span.
		for ( size_t i = shape.opticalFirst; i < shape.opticalFirst + shape.opticalCount; i += 3 ) {
			auto point = [&]( size_t k ) { return mesh.vertices.at( mesh.indices.at( i + k ) ).p.xyz - shift; };
			const V3 a = point( 0 ), u = point( 1 ) - a, v = point( 2 ) - a;
			const V3 r = at - a;
			const float d = u.x * v.z - u.z * v.x;
			if ( std::abs( d ) < .00001f )
				continue;
			const float s = ( r.x * v.z - r.z * v.x ) / d;
			const float t = ( u.x * r.z - u.z * r.x ) / d;
			if ( s >= -.0001f && t >= -.0001f && s + t <= 1.0001f && std::abs( r.y - s * u.y - t * v.y ) < 16 )
				return true;
		}
		return false;
	}

	void iron( const City::Boundary& b ) const {
		assert( b.matter == City::Matter::Iron && !b.lampZ && b.opticalCount && !( b.opticalFirst % 3 ) &&
				!( b.opticalCount % 3 ) && b.opticalFirst + b.opticalCount <= mesh.indices.size() );
		for ( size_t j = b.opticalFirst; j < b.opticalFirst + b.opticalCount; j += 3 ) {
			const auto& v = mesh.vertices.at( mesh.indices.at( j ) );
			assert( v.p.w == 44 && v.c.w == 0 && std::abs( simd_length( v.n.xyz ) - 1 ) < .001f );
			const V3 u = mesh.vertices.at( mesh.indices.at( j + 1 ) ).p.xyz - v.p.xyz;
			const V3 w = mesh.vertices.at( mesh.indices.at( j + 2 ) ).p.xyz - v.p.xyz;
			assert( simd_dot( simd_cross( u, w ), v.n.xyz ) > .001f );
		}
	}

	Profile inspect( const City::Reach& r, std::span<const City::Boundary> bounds, int lod ) const {
		Profile heights{};
		size_t station = 0;
		unsigned triangles = 0, high = 0;
		for ( float side : { -1.f, 1.f } ) {
			const float curb = side < 0 ? r.west : r.east;
			const float deck = 2500 + side * 202.5f;
			const float gap = std::abs( deck - curb ), mid = ( curb + deck ) * .5f;
			const float pitch = ( gap - 17 ) / 9;
			const bool bridge = side < 0 ? r.left == 0 : r.right == City::block;
			for ( float y : { 1750.f, 3320.f } ) {
				const V3 top{ mid, y, 97 };
				auto rail = std::find_if( bounds.begin(), bounds.end(), [&]( const auto& b ) {
					return simd_equal( b.centre, top ) && b.matter == City::Matter::Iron;
				} );
				assert( ( rail != bounds.end() ) == ( lod < 2 ) );
				if ( lod < 2 ) {
					assert( bounds.end() - rail >= 11 &&
							simd_equal( rail->half, V3{ gap * .5f + 2, 7, 5.5f } ) );
					iron( *rail );
					triangles += rail->opticalCount / 3;
				}

				for ( int i = 0; i < 10; ++i ) {
					const V3 foot{ mid + ( i - 4.5f ) * pitch, y, 0 };
					const bool joined = bridge && i == ( side < 0 ? 0 : 9 );
					int peak = 0;
					bool seated = false;
					for ( const auto& v : mesh.vertices ) {
						const V3 d = v.p.xyz - shift - foot;
						if ( v.p.w != 44 )
							continue;
						const float width = lod < 2 ? 11.5f : 8.5f;
						if ( d.z == 12 && std::abs( std::abs( d.x ) - width ) < .1f &&
							 std::abs( d.y ) == width )
							seated = true;
						if ( std::abs( d.x ) < .1f && d.y == 0 &&
							 ( d.z == 106 || d.z == 110 || d.z == 126 || d.z == 131 ) )
							peak = int( d.z );
					}
					assert( seated && peak && ( !joined || peak == 110 ) );
					heights.at( station++ ) = peak;
					high += peak > 110;
					if ( lod >= 2 )
						continue;
					const auto& b = rail[i + 1];
					assert( simd_equal( foot + 50 * up, b.centre ) && simd_equal( post, b.half ) );
					assert( rail[i].opticalFirst + rail[i].opticalCount == b.opticalFirst );
					iron( b );
					triangles += b.opticalCount / 3;
					// The old floating cones fail the 102.75 cm probe.
					for ( float z : { 13.5f, 63.f, 97.f, 102.75f, 104.5f } )
						assert( cuts( b, foot + z * up ) );
					if ( i == 9 )
						continue;
					const V3 light = foot + V3{ .5f * pitch, 0, 0 };
					assert( cuts( *rail, light + 97 * up ) && !cuts( *rail, light + 84 * up ) );
					assert( !cuts( b, light + 77 * up ) && !cuts( b, light + 30 * up ) );
					bool sweep = false;
					for ( int z = 40; z <= 47; ++z )
						sweep |= cuts( b, light + float( z ) * up );
					assert( sweep && cuts( b, foot + V3{ 8, 0, 60 } ) );
				}
			}
		}
		assert( station == 40 && high <= 12 );
		if ( lod < 2 ) {
			assert( triangles == ( lod ? 2064 + high * 16 : 3344 + high * 32 ) );
			std::printf( "Quay rail LOD%d. %u tall heads, %u optical triangles\n", lod, high, triangles );
		}
		return heights;
	}
};

Profile survey( int x, int y ) {
	City city;
	const V3 base{ City::block * x, City::block * y, 0 };
	const auto r = City::reach( x, y );
	assert( r.right > r.left );
	Profile original{};
	for ( int level = 0; level < 4; ++level ) {
		bool seen = false;
		city.stream( base + V3{ 2500 + level * City::block, 2500, 0 },
					 [&]( const City::Parcel& p, const Mesh& m ) {
						 if ( p.x != x || p.y != y )
							 return;
						 seen = true;
						 assert( p.lod == level );
						 const Drawing d{ m, base - p.origin };
						 const auto profile = d.inspect( r, city.boundaries( p ), level );
						 if ( !level )
							 original = profile;
						 else
							 assert( original == profile );
					 } );
		assert( seen );
		if ( level > 1 )
			continue;
		for ( float side : { -1.f, 1.f } ) {
			const V3 point = base + V3{ 3520, 2535 + side * 785, 0 };
			const V3 offset{ 0, side * 112, 0 };
			const auto stop = city.collide( point + offset, point - offset, 28 );
			assert( std::abs( stop.y - point.y - side * 28 ) < .1f );
			const V3 eye = point + 80 * up;
			assert( simd_distance( city.camera( eye + offset, eye - offset, 0 ), eye - offset ) < .1f );
		}
		const V3 a = base + V3{ 2500, 1500, 0 }, b = base + V3{ 2500, 3500, 0 };
		assert( simd_distance( city.travel( a, b, 28, 169 ), b ) < .1f );
		assert( simd_distance( city.travel( b, a, 28, 169 ), a ) < .1f );
	}
	Mesh sky;
	City::appendSkyline( sky, x, y );
	const Drawing distant{ sky, base };
	assert( original == distant.inspect( r, {}, 3 ) );
	return original;
}
} // namespace

int main() {
	const auto linked = survey( 2, 0 );
	const auto closed = survey( 7, -2 );
	assert( linked != closed );
}
