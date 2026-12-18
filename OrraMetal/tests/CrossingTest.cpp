#include "Game/City/City.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace orra;

namespace {
// Vertical probes in the actual submitted top surface. The channel and
// loading yard are never counted as a plank or as an open entrance.
struct Triangle {
	V3 a, b, c;
	int mat;
	float sample( V2 q ) const {
		const auto p = q - a.xy, u = b.xy - a.xy, v = c.xy - a.xy;
		const auto area = []( V2 x, V2 y ) { return x.x * y.y - x.y * y.x; };
		float d = area( u, v );
		if ( d < .00001f )
			return -1000.f;
		const float x = area( p, v ) / d, y = area( u, p ) / d;
		if ( std::min( { x, y, 1 - x - y } ) < -.0001f )
			return -1000.f;
		return a.z + x * ( b.z - a.z ) + y * ( c.z - a.z );
	}
};
struct Read {
	size_t over{}, missing{}, seats{}, taps{}, recessTaps{}, falseContacts{}, aperture{}, hidden{};
	float height = -1e3f, low = 1e3f;
	void surface( const Mesh& m, V3 shift ) {
		std::vector<Triangle> faces;
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			const auto get = [&]( int k ) { return m.vertices.at( m.indices[i + k] ).p.xyz + shift; };
			auto a = get( 0 ), b = get( 1 ), c = get( 2 );
			const auto z = ( a + b + c ) / 3.f;
			if ( z.z < -5 || z.z > 24 || std::max( { a.y, b.y, c.y } ) < 1726.f ||
				 std::min( { a.y, b.y, c.y } ) > 3342.f || std::max( { a.x, b.x, c.x } ) < 2300.f ||
				 std::min( { a.x, b.x, c.x } ) > 2700.f )
				continue;
			int mat = int( m.vertices.at( m.indices[i] ).p.w );
			const float normal = simd_cross( b - a, c - a ).z;
			if ( normal < .00001f )
				continue;
			faces.push_back( { a, b, c, mat } );
			if ( mat == 44 && std::abs( z.x - 2500 ) < 194 && std::abs( z.y - 2535 ) < 785 && z.z <= 0 &&
				 z.z >= -.10f )
				++seats;
		}
		for ( unsigned j = 0; j < 224; j++ ) {
			// Probe both sides of the landings on a denser grid.
			const float y = j < 160 ? 1750 + ( j + .317f ) * 1570 / 160.f
									: ( j < 192 ? 1750 : 3320 ) + ( int( j % 32 ) - 15.7f ) * 1.2f;
			for ( int k = 0; k < 23; k++ ) {
				// Include the longitudinal centre seam and the plank interiors.
				float x = 2500.f + ( k - 11 ) * 16.1f + ( k == 11 ? 0.f : .211f );
				float h = -1000;
				for ( const auto& f : faces )
					h = std::max( h, f.sample( { x, y } ) );
				++taps;
				if ( h < -.28f )
					++missing;
				if ( h > .001f )
					++over;
				if ( h < -.001f )
					++recessTaps;
				height = std::max( height, h );
				low = std::min( low, h );
			}
		}
	}
	void contact( std::span<const City::Boundary> all ) {
		for ( const auto& b : all ) {
			auto lo = b.centre - b.half, hi = b.centre + b.half;
			if ( lo.x >= 2678 || hi.x <= 2322 || lo.y >= 3338 || hi.y <= 1732 || lo.z >= 20 || hi.z <= 0 )
				continue;
			if ( b.matter == City::Matter::Stone || b.matter == City::Matter::Iron )
				++falseContacts;
		}
		for ( auto& b : all )
			if ( b.matter == City::Matter::Wood && simd_equal( b.centre, V3{ 2500, 2535, -15 } ) &&
				 simd_equal( b.half, V3{ 202.5f, 785, 15 } ) ) {
				++aperture;
				if ( !b.opticalCount )
					++hidden;
			}
	}
};
} // namespace
int main() {
	unsigned cases = 0;
	for ( V2 p : { V2{ 2, 0 }, V2{ 3, 0 }, V2{ 7, -2 }, V2{ 102, 0 } } ) {
		V3 origin = { p.x * City::block, p.y * City::block, 0 };
		assert( City::reach( int( p.x ), int( p.y ) ).right > 0 );
		for ( int lod : { 0, 1, 2, 0 } ) {
			// An upload observer sees only new pages. Use a new
			// receiver for every sample, including repeated detail.
			City city;
			Read r{};
			bool built = false;
			city.stream( origin + V3{ 2500, 2500 + lod * City::block, 0 },
						 [&]( const City::Parcel& page, const Mesh& m ) {
							 if ( page.x != p.x || page.y != p.y )
								 return;
							 built = true;
							 assert( page.lod == lod );
							 r.surface( m, page.origin - origin );
						 } );
			assert( built );
			for ( auto& page : city.parcels() )
				if ( page.x == p.x && page.y == p.y )
					r.contact( city.boundaries( page ) );
			std::printf( "Dock (%d,%d) L%d triangles in beds %zu, %zu taps, high %zu void %zu recess %zu, z "
						 "%.4g to %.4g. Blocking %zu, supports %zu no claim %zu\n",
						 int( p.x ), int( p.y ), lod, r.seats, r.taps, r.over, r.missing, r.recessTaps, r.low,
						 r.height, r.falseContacts, r.aperture, r.hidden );
			++cases;
#ifdef STUDY_PRIOR
			if ( lod < 2 ) {
				assert( r.over > 0 && r.height > 12.9f && r.falseContacts == 2 );
			}
#else
			assert( r.taps == 5152 && r.missing == 0 && r.over == 0 && r.falseContacts == 0 );
			assert( r.low >= -.28f && r.height == 0 );
			assert( r.recessTaps > 0 && r.recessTaps < r.taps / 7 );
			assert( lod ? !r.seats : r.seats > 1300 );
			if ( lod < 2 ) {
				assert( r.aperture == 1 && !r.hidden );
				for ( float y : { 1768.f, 2535.f, 3299.f } ) {
					const auto pt = origin + V3{ 2500, y, 0 };
					assert( city.shelteredAt( pt - V3{ 0, 0, 40 } ) );
				}
			} else
				assert( !r.aperture );
#endif
		}
	}
	assert( cases == 16 );
}
