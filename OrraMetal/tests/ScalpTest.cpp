#include "Game/Characters/Nell/NellScalp.h"
#include <cstdio>
#include <stdexcept>

namespace {
using namespace orra;
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
void controls() {
	unsigned short column[6 * 12];
	for ( unsigned j = 0; j < 6; ++j )
		for ( unsigned i = 0; i < 12; ++i )
			column[j * 12 + i] = 1000 + j * 10;
	RadialChart profile{ 12, 6, -3.f, 1.f, 2.f, .01f };
	const V3 p{ 1.f, 0, 2.f }, v{ 1.f, 1.f, -2.f };
	auto q = p, t = v;
	auto s = radialSurface( profile, column, p, v );
	check( s.valid && std::abs( s.clearance + 6.2f ) < .00001f && std::abs( s.rate - 1.4f ) < .00001f &&
			   std::abs( s.turn.y - .25f ) < .00001f,
		   "Independent tapered cylinder" );
	float step = pressRadial( s, q, t, .75f, .1f, .1f, .05f );
	check( std::abs( step - 4.725f ) < .00001f && std::abs( t.x - .58f ) < .00001f &&
			   std::abs( t.y - 2.18125f ) < .00001f,
		   "Missing material slope" );
	profile.columns = 0;
	check( !radialSurface( profile, column, p, v ).valid, "Truncated chart accepted" );
	profile.columns = 12;
	check( !radialSurface( profile, column, V3{ -3, 0, 2 }, v ).valid, "Accepted singular radius" );
	check( !radialSurface( profile, column, V3{ 0, 0, 9 }, v ).valid, "Accepted missing row" );
	auto beyond = V3{ 14.f, 0.f, 2.f };
	const auto outside = radialSurface( profile, column, beyond, v );
	q = beyond;
	t = v;
	check( !pressRadial( outside, q, t, 1.f, .3f, 0.f, .02f ) && simd_equal( q, beyond ) && simd_equal( t, v ),
		   "Moved clear fibre" );
}
void actor() {
	for ( float side : { -1.f, 1.f } ) {
		V3 p{ -1.99106f, 7.991575f * side, 154.37051f };
		auto ear = nellScalp( p, V3{} );
		check( ear.valid && std::abs( ear.clearance ) < .25f, "Helix missed" );
		V3 nose{ 8.75f, .2f * side, 152.f };
		auto contact = nellScalp( nose, V3{} );
		check( contact.valid && contact.clearance < -.55f, "Frontal bridge missing" );
		V3 n{ 2.f, side * 5.9f, 158.f }, v{ .7f, .1f, .2f }, q = n, t = v;
		check( pressScalp( q, t, 0.f, 0.f, .05f ) == 0.f && simd_equal( n, q ) && simd_equal( v, t ),
			   "Pinned follicle moved" );
		check( pressScalp( q, t, 1.f, 0.f, .05f ) > .2f &&
				   std::abs( nellScalp( q, t ).clearance - .05f ) < .00001f &&
				   std::abs( nellScalp( q, t ).rate ) < .00001f,
			   "Incorrect final scalp transport" );
	}
	float worst = 0.f, peak = 0.f;
	int count = 0, active = 0;
	// Include both signs of the angular seam and the two height fades.
	for ( float z : { 145.96f, 146.95f, 148.1f, 149.07f, 151.75f, 153.25f, 154.43f, 155.43f, 156.86f, 158.44f,
					  160.45f, 162.52f, 163.95f } ) {
		for ( int k = -48; k < 48; ++k ) {
			float a = k * float( M_PI / 48. ) + ( k % 4 == 0 ? 0.f : .0241f );
			V3 axis{ std::cos( a ), std::sin( a ), 0.f }, o{ 1.f, 0, z };
			V3 scan = o + axis * 7.5f;
			const auto at = nellScalp( scan, V3{} );
			check( at.valid && std::abs( at.clearance ) < 7.0f, "Scalp coverage" );
			V3 p = scan - axis * ( at.clearance + .127f );
			V3 direction = simd_normalize( V3{ .41f, -.83f, .43f } );
			auto change = [&]( float value ) {
				V3 w = p + value * direction;
				auto t = direction;
				pressScalp( w, t, .72f + .18f * value, .18f, .035f );
				return w;
			};
			auto q = p, t = direction;
			active += pressScalp( q, t, .72f, .18f, .035f ) > 0;
			constexpr float step = .0025f;
			V3 measured = ( change( step ) - change( -step ) ) * ( .5f / step );
			worst = std::max( worst, simd_length( measured - t ) );
			peak = std::max( peak, simd_length( t ) );
			++count;
		}
	}
	std::printf( "Skull derivatives %d of %d, max %.6f, peak tangent %.5f\n", active, count, worst, peak );
	check( worst < .04f && active == count, "Incorrect scalp derivative" );
}
} // namespace
int main() try {
	controls();
	actor();
	return 0;
} catch ( const std::exception& issue ) {
	std::fprintf( stderr, "ScalpTest failed %s\n", issue.what() );
	return 1;
}
