#include "Game/City/City.hpp"
#include "Resources/Generated/Awning.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <vector>
using namespace orra;
namespace {
struct Face {
	V3 a, b, c;
	float mat;
	bool cloth;
};
struct Ray {
	float z = -INFINITY, mat = 0;
};
float det( V2 a, V2 b ) {
	return a.x * b.y - b.x * a.y;
}
Ray hit( const std::vector<Face>& faces, V3 p ) {
	Ray r;
	for ( const auto& f : faces ) {
		const V3 u = f.b - f.a, v = f.c - f.a;
		const float denom = det( u.xy, v.xy );
		if ( std::abs( denom ) < 1e-6f )
			continue;
		const V2 d = p.xy - f.a.xy;
		const float s = det( d, v.xy ) / denom, t = det( u.xy, d ) / denom;
		if ( s < -.00001f || t < -.00001f || s + t > 1.00001f )
			continue;
		const float z = f.a.z + s * u.z + t * v.z;
		if ( z <= p.z && z > r.z )
			r = { z, f.mat };
	}
	return r;
}
using Lips = std::map<uint32_t, City::Drip>;
Lips inspect( V3 centre, int lod ) {
	City city;
	std::vector<Face> region;
	unsigned cloth = 0, bevels = 0, negative = 0;
	city.stream( centre, [&]( const City::Parcel& p, const Mesh& mesh ) {
		if ( p.x == 0 && p.y == 0 )
			assert( p.lod == lod );
		if ( p.origin.x + p.low.x > 1700 || p.origin.x + p.high.x < 850 || p.origin.y + p.low.y > -360 ||
			 p.origin.y + p.high.y < -400 )
			return;
		for ( size_t k = 0; k < mesh.indices.size(); k += 3 ) {
			auto get = [&]( size_t j ) -> const Vertex& {
				return mesh.vertices.at( mesh.indices.at( k + j ) );
			};
			const auto& a = get( 0 );
			const auto& b = get( 1 );
			const auto& c = get( 2 );
			const V3 A = a.p.xyz + p.origin, B = b.p.xyz + p.origin, C = c.p.xyz + p.origin;
			const V3 lo = simd_min( A, simd_min( B, C ) ), hi = simd_max( A, simd_max( B, C ) );
			if ( lo.x > 1700 || hi.x < 850 || lo.y > -360 || hi.y < -400 || hi.z < -4 || lo.z > 304 )
				continue;
			const bool tagged = a.p.w == 40.f && a.uv.w == 13;
			if ( tagged ) {
				assert( p.x == 0 && p.y == 0 && b.uv.w == 13 && c.uv.w == 13 );
				assert( std::isfinite( simd_reduce_add( a.n + a.uv + a.c ) ) && a.c.w == 0 );
				const V3 n = simd_cross( B - A, C - A );
				assert( simd_length( n ) > .001f && simd_dot( n, a.n.xyz ) > 0.f );
				bevels += ( a.n.y > .2f && std::abs( a.n.x ) > .07f && hi.z < 240 );
				++cloth;
			}
			region.push_back( { A, B, C, a.p.w, tagged } );
		}
	} );
	Lips result;
	std::set<int> heights, widths;
	auto& clothData = resources::Awning::OiledDuck.data;
	double total = 0;
	unsigned rays = 0;
	for ( auto& p : city.parcels() ) {
		if ( p.x || p.y )
			continue;
		for ( auto lip : city.drips( p ) ) {
			const unsigned key = ( lip.id - 1u ) % 256u;
			if ( key < 32 || key >= 46 ) {
				++negative;
				continue;
			}
			assert( result.emplace( lip.id, lip ).second );
			const float x = 918 + ( key - 32 ) * 56;
			assert( simd_distance( lip.top, V3{ x - 28, -385, 282 } ) < .001f );
			assert( simd_all( lip.spanCm == V3{ 56, 0, 0 } ) && simd_all( lip.uphill == V3{ 0, -388, 64 } ) );
			assert( lip.a.z == lip.b.z && lip.a.y == lip.b.y && lip.a.x < lip.b.x );
			const float width = lip.b.x - lip.a.x, drop = lip.top.z - lip.a.z - .5f;
			assert( width >= clothData.tongueMinCm - .001f && width <= clothData.tongueMaxCm + .001f );
			assert( drop >= clothData.dropMinCm && drop <= clothData.dropMaxCm );
			heights.insert( int( 10 * lip.a.z ) );
			widths.insert( int( 10 * width ) );
			total += lip.areaM2;
			// Find a real common triangle edge on the upload. Nearest
			// points on two unrelated faces are insufficient.
			V3 correction{ 0, .5f, -.5f };
			auto match = [&]( const Face& f, V3 q ) {
				return std::min( { simd_distance( f.a, q ), simd_distance( f.b, q ),
								   simd_distance( f.c, q ) } ) < .001f;
			};
			int meets = 0;
			for ( auto& f : region )
				if ( f.cloth && match( f, lip.a - correction ) && match( f, lip.b - correction ) )
					++meets;
			assert( meets == 2 );
			// Inspect the actual blocker volumes. Preserve
			// the shop sign while keeping the trip to grade open.
			for ( auto& b : city.boundaries( p ) ) {
				auto lo = b.centre - b.half, hi = b.centre + b.half;
				if ( lip.a.x > hi.x || lip.b.x < lo.x || lip.a.y > hi.y || lip.a.y < lo.y )
					continue;
				assert( lo.z > lip.a.z || hi.z <= .02f );
			}
			for ( int j = 0; j <= 8; ++j ) {
				const V3 q = lip.a + ( lip.b - lip.a ) * ( j / 8.f );
				const Ray r = hit( region, q );
				// A narrow stone chamfer on the north run projects 8.3 mm
				// above the road. Compare the two surveyed slopes in the
				// uploaded mesh and independently trace to the paving below.
				const float v = std::abs( q.y + 411 );
				assert( 24 < v && v < 33 );
				const float z =
					v < 30 ? std::lerp( .72f, .83f, ( v - 24 ) / 6 ) : .83f * std::max( 0.f, ( 32 - v ) * .5f );
				const Ray base = hit( region, V3{ q.x, q.y, .0001f } );
				const bool pass = std::abs( base.z ) < .001f && base.mat == 41.f &&
								  std::abs( r.z - z ) < .001f &&
								  ( r.mat == 43.f || ( z < .001f && r.mat == 41.f ) );
				if ( !pass )
					std::printf( "Unexpected strike %.3f %.3f %.5f mat %.0f expected %.5f base %.5f %.1f\n",
								 q.x, q.y, r.z, r.mat, z, base.z, base.mat );
				assert( pass );
				++rays;
			}
			if ( result.size() == 1 || result.size() == 14 )
				std::printf( "Lip %u plan %.2f cm x %.2f cm, visible %.6f m2, from (%.3f,%.3f,%.3f) to "
							 "(%.3f,%.3f,%.3f)\n",
							 lip.id, lip.spanCm.x, -lip.uphill.y, lip.areaM2, lip.a.x, lip.a.y, lip.a.z,
							 lip.b.x, lip.b.y, lip.b.z );
		}
	}
	const auto sign = hit( region, V3{ 1280, -380, 300 } );
	if ( lod < 2 )
		std::printf( "Surveyed %zu lips, %u cloth, %u folded, %u other roofs, sign %.2f\n", result.size(),
					 cloth, bevels, negative, sign.z );
	if ( lod >= 2 ) {
		assert( !cloth && !rays && result.empty() );
	} else {
		assert( sign.z >= 289 && cloth > 1700 && bevels > 28 );
		assert( result.size() == 14 && heights.size() > 8 && widths.size() > 8 && rays == 126 );
		assert( negative > 0 && total > 0 && total <= 14 * 56 * 388 * .0001 + .0001 );
	}
	std::printf( "LOD%d, %u cloth triangles, %u folded, %u actual rays to grade, %zu heights, %zu widths, %.6f "
				 "m2, sign %.2f cm\n",
				 lod, cloth, bevels, rays, heights.size(), widths.size(), total, sign.z );
	return result;
}
} // namespace
int main() {
	auto reference = inspect( V3{}, 0 );
	for ( auto c : { V3{ 2500, 2500, 0 }, V3{ 7500, 2500, 0 }, V3{ -2500, -2500, 0 } } ) {
		auto lips = inspect( c, c.x == 2500 ? 0 : 1 );
		assert( lips.size() == reference.size() );
		for ( auto& [id, d] : lips ) {
			const auto& prior = reference.at( id );
			assert( simd_all( d.a == prior.a ) && simd_all( d.b == prior.b ) );
			assert( d.areaM2 == prior.areaM2 && simd_all( d.rainCm == prior.rainCm ) );
		}
	}
	inspect( V3{ 12500, 2500, 0 }, 2 );
}
