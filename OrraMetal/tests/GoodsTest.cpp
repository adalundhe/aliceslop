#include "Game/City/City.hpp"
#include "Game/Characters/Garments/Fittings.hpp"
#include <cassert>
#include <cstdio>
#include <set>

using namespace orra;
namespace {
struct First {
	float h = -1.e8f;
	int label = 0;
};
float cross( V2 a, V2 b ) {
	return a.x * b.y - a.y * b.x;
}
// Use the submitted triangles, including fittings, ropes and the irregular
// end of the lighter. This does not query any assigned receiver ID.
First trace( const Mesh& m, V3 top ) {
	First result;
	for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
		const auto& vertex = m.vertices[m.indices[i]];
		V3 x = vertex.p.xyz;
		V3 u = m.vertices[m.indices[i + 1]].p.xyz - x, v = m.vertices[m.indices[i + 2]].p.xyz - x;
		const float det = cross( u.xy, v.xy );
		if ( std::abs( det ) < 1.e-6f )
			continue;
		const V2 d = top.xy - x.xy;
		const float t = cross( d, v.xy ) / det, s = cross( u.xy, d ) / det;
		if ( t < -.00001f || s < -.00001f || s + t > 1.00001f )
			continue;
		const float z = x.z + t * u.z + s * v.z;
		if ( z < top.z && z > result.h )
			result = { z, int( vertex.p.w ) };
	}
	return result;
}
struct Measures {
	unsigned int lips{}, highs{}, markers{};
	size_t casts{};
	bool slot{};
	V3 mouth{};
	std::array<First, 13> below{};
};
bool spill( const Measures& m ) {
	if ( m.lips != 2 || m.highs < 2 || !m.slot || m.markers < 2 )
		return false;
	for ( auto f : m.below )
		if ( f.label != 48 || std::abs( f.h - City::Reach::datumCm ) > .001f )
			return false;
	return true;
}
Measures read( const City::Parcel& p, V3 low, const Mesh& mesh, float x ) {
	Measures s;
	const V3 shift = low - p.origin;
	const V3 mouth = shift + V3{ x, 3173, 300.3f };
	s.mouth = mouth;
	bool negative = false, positive = false;
	// Verify both endpoints and the top of the throat on the same oriented copper face.
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto& v = mesh.vertices.at( mesh.indices.at( i ) );
		if ( v.p.w != 44 )
			continue;
		bool sole = true, located = true;
		unsigned lip = 0;
		for ( int j = 0; j < 3; ++j ) {
			const auto& q = mesh.vertices.at( mesh.indices.at( i + j ) );
			const auto a = q.p.xyz - mouth;
			if ( std::abs( a.x ) > 14.1f || a.y < -.125f || a.y > 38.125f || a.z < -7.1f || a.z > 14.f )
				located = false;
			if ( std::abs( a.y ) < .125f && std::abs( a.z ) < .001f &&
				 std::abs( std::abs( a.x ) - 6 ) < .125f ) {
				++lip;
				negative |= a.x < 0;
				positive |= a.x > 0;
			}
			if ( std::abs( a.z - .15f * a.y ) > .02f )
				sole = false;
			if ( std::abs( a.y - 38 ) < .125f && std::abs( a.z - 5.7f ) < .001f && std::abs( a.x ) <= 7.0625f )
				++s.highs;
			if ( located && q.uv.w <= -4 )
				++s.markers;
		}
		if ( located )
			++s.casts;
		if ( located && sole && lip == 2 && v.n.z > 0 )
			s.slot = true;
	}
	s.lips = unsigned( negative ) + unsigned( positive );
	for ( int j = 0; j <= 12; ++j )
		s.below[j] = trace( mesh, mouth + V3{ float( j - 6 ), -.5f, -.5f } );
	return s;
}
void check( int x, int y, std::set<uint32_t>& seen ) {
	City city;
	const V3 low{ x * City::block, y * City::block, 0 };
	City::Drip previous{};
	for ( int lod : { 0, 1, 2, 0 } ) {
		bool built = false;
		Measures a, b;
		city.stream( low + V3{ 2500.f, 2500.f + ( y < 0 ? 1.f : -1.f ) * lod * City::block, 0 },
					 [&]( const City::Parcel& p, const Mesh& m ) {
						 if ( p.x != x || p.y != y )
							 return;
						 assert( p.lod == lod );
						 built = true;
						 a = read( p, low, m, 1040 );
						 b = read( p, low, m, 3960 );
					 } );
		assert( built );
		bool published = false;
		for ( const auto& p : city.parcels() ) {
			if ( p.x != x || p.y != y )
				continue;
			published = true;
			const auto sinks = city.falls( p );
			if ( lod >= 2 ) {
				assert( sinks.empty() && city.drips( p ).empty() && !a.slot && !b.slot );
				continue;
			}
			assert( sinks.size() == 1 );
			auto f = sinks[0];
			const bool west = f.mouth.x == a.mouth.x;
			auto& m = west ? a : b;
			std::printf( "Gallery %d,%d L%d fall %u receiver %u lip (%.3f,%.3f,%.3f) copper %zu endpoints %u "
						 "high %u slot %u below %d %.4f\n",
						 x, y, lod, f.dripId, f.waterBoundary, f.mouth.x + p.origin.x, f.mouth.y + p.origin.y,
						 f.mouth.z, m.casts, m.lips, m.highs, m.slot, m.below[6].label, m.below[6].h );
			assert( spill( m ) && !spill( west ? b : a ) && simd_distance( f.mouth, m.mouth ) < .005f );
			auto lacking = m;
			lacking.lips = 1;
			assert( !spill( lacking ) );
			lacking = m;
			lacking.below[1].label = 47;
			assert( !spill( lacking ) );
			assert( simd_distance( f.tangent, simd_normalize( V3{ 0, -38, -5.7f } ) ) < .0001f );
			auto bounds = city.boundaries( p );
			assert( f.waterBoundary < bounds.size() );
			const auto& r = bounds[f.waterBoundary];
			assert( r.matter == City::Matter::Water );
			assert( simd_all( simd_abs( ( f.mouth + p.origin - low ).xy - r.centre.xy ) < r.half.xy - 100 ) );
			assert( r.centre.z + r.half.z == City::Reach::datumCm );
			unsigned joined = 0;
			for ( const auto& drip : city.drips( p ) ) {
				if ( drip.id != f.dripId )
					continue;
				++joined;
				assert( simd_distance( drip.a, f.mouth + V3{ -6, -.5f, -.5f } ) < .001f );
				assert( simd_distance( drip.b, f.mouth + V3{ 6, -.5f, -.5f } ) < .001f );
				const V3 centre = drip.top + .5f * ( drip.spanCm + drip.uphill );
				assert( city.shelteredAt( p.origin + centre - V3{ 0, 0, 1 } ) );
				assert( city.shelteredAt( p.origin + centre - V3{ 0, 0, 260 } ) );
				assert( !city.shelteredAt( p.origin + f.mouth + V3{ 0, -1, -35 } ) );
				for ( float y : { 2.f, 19.f, 36.f } ) {
					const V3 point = p.origin + f.mouth + V3{ 0, y, .15f * y };
					assert( city.shelteredAt( point - V3{ 0, 0, .75f } ) );
					assert( !city.shelteredAt( point + V3{ 0, 0, .75f } ) );
				}
				const float plan = drip.spanCm.x * drip.uphill.y * .0001f;
				assert(
					( std::abs( drip.spanCm.x - 698.f ) < .01f || std::abs( drip.spanCm.x - 1063.f ) < .01f ) &&
					drip.uphill.y == 372 );
				assert( drip.areaM2 <= plan + .00001f && drip.areaM2 > .7f * plan );
				std::printf( "Weather face %.5f m2 out of %.5f m2. 13 clear paths.\n", drip.areaM2, plan );
				if ( previous.id ) {
					assert( previous.id == drip.id && previous.areaM2 == drip.areaM2 &&
							simd_equal( previous.a, drip.a ) );
				} else
					assert( seen.insert( drip.id ).second );
				previous = drip;
			}
			assert( joined == 1 );
		}
		assert( published );
	}
}
} // namespace
int main() {
	std::set<uint32_t> ids;
	for ( int x : { 2, 3, 4, 38, 102, 199 } )
		check( x, 0, ids );
	check( 7, -2, ids );
	check( 3, 2, ids );
	assert( ids.size() == 8 );
}
