#include "Game/Lighting/Bake/PaneSource.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <numbers>
using namespace orra;
namespace {
using namespace casement;
template <class F> void reject( F f ) {
	bool failed = false;
	try {
		f();
	} catch ( const std::invalid_argument& ) {
		failed = true;
	}
	assert( failed );
}
void cases() {
	unsigned tested = 0;
	float low = 1, high = 0;
	for ( unsigned code = 1; code <= 12; ++code ) {
		for ( unsigned identity = 0; identity < 256; identity++ ) {
			const float record = measurements( 146, 121, identity );
			auto a = decode( code, record, true );
			assert( a.width == 146 && a.spring == 121 && a.pattern == identity );
			assert( a.level == ( code - 1 ) / 4 && a.family == ( code - 1 ) % 4 );
			assert( a.height == ( a.level == 2 ? 194 : 230.5f ) );
			assert( decode( code, record, false ).height == 230.5f );
			// Check the energy sent through a finite return, even from
			// very far away and on either side of the joinery.
			for ( float dx : { .001f, 5.f, 11.f, 42.f, 184.f } )
				for ( float sx : { -4.f, -1.f, 0.f, .17f, 1.41f } ) {
					const auto n = through( a, .19f, .45f, dx, dx, sx, -.17f );
					assert( n.lamp >= 0.f && n.lamp <= 1.f && n.window >= 0.f && n.window <= 1.f );
					assert( n.jamb >= 0.f && n.frame + n.jamb <= 1.00001f );
					low = std::min( low, n.lamp );
					high = std::max( high, n.lamp );
					++tested;
				}
			const auto edge = through( a, .5f, .5f, .2f, .2f, 7.f, 0.f );
			assert( edge.lamp <= .067f && edge.window == 0.f );
			if ( a.level == 0 )
				assert( joinery( a, 0, a.transom, 1, 1 ) == 0.f );
			if ( a.level == 2 )
				assert( joinery( a, .11f, a.transom, 1, 1 ) == 1.f );
		}
	}
	assert( low < .05f && high > .6f );
	assert( measurements( 255, 255, 255 ) == 16777215.f );
	reject( [] { measurements( -1, 120, 0 ); } );
	reject( [] { measurements( 104, 300, 0 ); } );
	reject( [] { measurements( 126, 111, 256 ); } );
	std::printf( "%u room queries over 12 profiles and 256 addresses. Emissive range %.6f to %.6f\n", tested,
				 low, high );
}
void sampling() {
	for ( float width : { .02f, .3f, 1.f, 4.f, 23.f, 200.f } ) {
		double sum = 0;
		for ( int i = -50000; i < 50000; i++ )
			sum += bar( ( i + .5f ) * .004f, width, 0.f );
		assert( std::abs( sum * .004 - 6. ) < .0008 );
		for ( float phase : { -8.712f, -1.f, -.5f, 0.f, .17f, .99f, 2.323f } ) {
			float value = stripes( phase, width, .29f );
			assert( value >= 0.f && value <= 1.f );
			assert( std::abs( value - stripes( phase + 1.f, width, .29f ) ) < .0001f );
			if ( width >= 1.f )
				assert( std::abs( value - .29f ) < .00001f );
		}
	}
	auto point = []( unsigned x, unsigned y ) {
		Vertex v{};
		v.p.w = 45.f;
		v.uv.z = -float( ( 4u << 16 ) | ( x << 8 ) | y );
		v.uv.w = measurements( 80, 87, 31 );
		return v;
	};
	auto a = point( 0, 0 ), b = point( 254, 0 ), c = point( 254, 254 );
	const V3 flux = casement::power( a, b, c );
	assert( simd_all( flux > 0.f ) && simd_all( flux < 1.f ) && flux.y > flux.x );
	c.uv.w += 1;
	reject( [&] { casement::power( a, b, c ); } );
	c.uv.w = a.uv.w;
	b.uv.z = -0.f;
	reject( [&] { casement::power( a, b, c ); } );
	std::printf(
		"Integrated stripe width, negative phase and stale chart controls. Projected RGB %.6f %.6f %.6f\n",
		flux.x, flux.y, flux.z );
}
} // namespace
int main() {
	cases();
	sampling();
}
