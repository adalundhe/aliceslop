#include "Game/City/Loom.hpp"
#include <cstdio>
#include <cmath>
#include <stdexcept>
using namespace orra;
using namespace orra::weave;
namespace {
void test( bool b, const char* err ) {
	if ( !b )
		throw std::runtime_error( err );
}
constexpr float dt = 1.f / 120.f;
void axial() {
	float l = 0;
	test( project( -.02f, 10, 200, dt, l, true ) == 0, "thread acted in compression" );
	float change = project( .018f, 10, 200, dt, l, true );
	test( change < 0 && tension( l, dt ) > 0, "lost tensile force" );
	test( std::abs( project( .018f + 10 * change, 10, 200, dt, l, true ) ) < 1.e-8f,
		  "axial result drifted with iterations" );
	project( -.02f, 10, 200, dt, l, true );
	test( l == 0, "load remained after release" );
	project( -.02f, 10, 200, dt, l );
	test( l > 0, "bending panel failed to resist compression" );
	V3 wind{ 4, 0, 0 }, vertical{ 0, 0, 1 }, side{ 1, 0, 0 };
	auto head = panelDrag( wind, side, .05f, 1.f, .1f );
	auto edge = panelDrag( wind, vertical, .05f, 1.f, .1f );
	test( head.x > edge.x * 9 && simd_length( panelDrag( wind, -side, .05f, 1.f, .1f ) - head ) < 1.e-6f,
		  "projected area or sidedness lost" );
	test( simd_length( cordDrag( wind, side, .05f, .87f ) ) == 0, "streamwise cord drag" );
	test( std::abs( cordDrag( wind * 2.f, vertical, .05f, 1.f ).x / head.x - 4.f ) < .0001f,
		  "drag lost velocity squared" );
}
void crossed( Material cloth, bool reverse ) {
	Panel p;
	std::array<Support, 4> support{};
	for ( unsigned i = 0; i < 4; ++i ) {
		const V3 x{ float( i & 1 ) * 5.f, float( i >> 1 ) * 5.f, 0 };
		support[i] = { x, { 0, 0, 1 } };
		p.guide.push_back( { x, support[i].normal, .0036f, .040f, 38.f, .4f, 0, cloth } );
	}
	p.link( 0, 1, Axis::Warp );
	p.link( 0, 2, Axis::Fill );
	p.link( 0, 3, Axis::Bend );
	p.link( 1, 3, Axis::Stitch );
	if ( reverse )
		std::reverse( p.edge.begin(), p.edge.end() );
	p.finish();
	Loom l;
	l.prepare( p );
	auto sample = [&]( float input ) {
		const std::array<V3, 4> finalM{ V3{}, V3{ .05f * ( 1.16f + input ), 0, 0 }, V3{ 0, .042f, 0 },
										V3{ 0, 0, .16f } };
		l.measureStrain( p, [&]( unsigned k ) { return finalM[k]; } );
		return l.mark[0].strain;
	};
	bool refused = false;
	try {
		sample( 0.f );
	} catch ( const std::logic_error& ) {
		refused = true;
	}
	test( refused, "Strain sampled before integration" );
	l.solve( p, support, {}, {}, dt, true );
	test( std::abs( sample( .02f ) - .02f ) < 1.e-6f, "Reset omitted occupied strain" );
	l.solve( p, support, {}, {}, dt, false );
	const float a = sample( -.0002f ), b = sample( .0002f );
	test( std::abs( a + .0002f ) < 1.e-6f && std::abs( b - .0002f ) < 1.e-6f,
		  "Discontinuous warp and fill crossover" );
	test( std::abs( l.mark[1].strain - .1602f ) < 1.e-6f && std::abs( l.mark[2].strain + .16f ) < 1.e-6f &&
			  l.mark[3].strain == 0,
		  "Bend, thread or carrier contaminated surface strain" );
	test( l.mark[0].tensionN == 0 && simd_length( l.mark[0].displacement ) < 1e-6f,
		  "Strain feedback changed the mechanical state" );
}
struct Trial {
	float free = 0, tension = 0, extension = 0, end = 0, peak = 0;
};
Trial testJoin( Material fabric, Join style, float flow, bool loose, float wet = 0.f ) {
	Panel p;
	V3 normal{ 1, 0, 0 };
	std::array<Support, 6> frame{};
	for ( unsigned k = 0; k < 6; ++k ) {
		V3 a{ 0, float( k % 3 ) * 4.8f, float( k / 3 ) * 6.f };
		frame[k] = { a, normal };
		p.guide.push_back( { a, normal, .0036f, k % 3 ? .042f : 0.f, 39.f, .71f, 0, fabric, 1, 0 } );
	}
	for ( unsigned k : { 0, 1, 3, 4 } )
		p.link( k, k + 1, Axis::Fill );
	for ( unsigned k : { 0, 1, 2 } )
		if ( !loose )
			p.link( k, k + 3, Axis::Stitch, style );
	p.finish();
	Loom l;
	l.prepare( p );
	Trial result{};
	for ( int i = 0; i < 450; ++i ) {
		if ( i == 65 )
			for ( int j : { 3, 4, 5 } )
				frame[j].cm.z += 1.82f;
		if ( i == 119 )
			for ( int j : { 3, 4, 5 } )
				frame[j].cm.z -= 1.82f;
		l.solve( p, frame, V3{}, V3{ i > 5 && i < 61 ? flow : 0.f, 0, 0 }, dt, i == 0, V4{} + wet );
		test( simd_length( l.mark[0].displacement ) == 0, "anchor slipped" );
		if ( i == 59 )
			result.free = l.mark[2].displacement.x;
		if ( i > 70 && i < 119 ) {
			result.tension = std::max( result.tension, l.mark[2].tensionN );
			result.extension = std::max( result.extension, simd_distance( l.mark[2].point, l.mark[5].point ) );
		}
		result.peak = std::max( result.peak, simd_length( l.mark[2].displacement ) );
	}
	result.end = simd_length( l.mark[2].displacement );
	std::printf( "cloth %d thread %d, air deflection %.4f mm, %.6f N, %.4f mm separation, residual %.5f mm, "
				 "max %.4f mm\n",
				 int( fabric ), int( style ), 1000 * result.free, result.tension, 1000 * result.extension,
				 1000 * result.end, 1000 * result.peak );
	test( result.end < .00005f && result.peak < .0421f, "rest or envelope violated" );
	return result;
}
} // namespace
int main() {
	axial();
	crossed( Broadcloth, false );
	crossed( Broadcloth, true );
	crossed( Taffeta, false );
	crossed( Taffeta, true );
	auto silk = testJoin( Taffeta, Fell, 2.4f, false );
	auto wool = testJoin( Broadcloth, Fell, 2.4f, false );
	auto basted = testJoin( Taffeta, Baste, 2.4f, false );
	auto cut = testJoin( Taffeta, Fell, 2.4f, true );
	const auto wetSilk = testJoin( Taffeta, Fell, 2.4f, false, 1.f );
	const auto wetWool = testJoin( Broadcloth, Fell, 2.4f, false, 1.f );
	test( std::abs( wetSilk.free - silk.free ) > 1e-5f && std::abs( wetWool.free - wool.free ) > 1e-5f &&
			  std::abs( wetWool.free / wool.free - wetSilk.free / silk.free ) > .01f,
		  "Wet properties disconnected" );
	auto still = testJoin( Taffeta, Fell, 0, false );
	test( cut.tension == 0 && silk.tension > .002f && silk.extension < .063f && basted.extension < .067f &&
			  silk.extension < basted.extension && basted.extension < cut.extension,
		  "seam release or compliance" );
	test( still.free < .00005f && silk.free > wool.free * 1.3f && wool.free > .0005f,
		  "materials moved together" );
	return 0;
}
