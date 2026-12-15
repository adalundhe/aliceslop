#include "Physics/ContactTrace.hpp"
#include <cstdio>
#include <stdexcept>
using namespace orra;
namespace evidence = orra::physics::trace;
static void check( bool ok ) {
	if ( !ok )
		throw std::logic_error( "Invalid depth or contact projection" );
}
int main() {
	constexpr float a = -2.f / 99998.f, b = 200000.f / 99998.f;
	const M4 clip = simd_matrix( V4{ 1, 0, 0, 0 }, V4{ 0, 2, 0, 0 }, V4{ 0, 0, a, 1 }, V4{ 0, 0, b, 0 } );
	const evidence::Lens v{ clip, V3{}, V2{ 200, 100 }, 100.f };
	for ( float z : { 2.f, 3.f, 100.f, 500.f, 50000.f, 100000.f } ) {
		const V4 p = simd_mul( clip, V4{ .5f * z, .25f * z, z, 1.f } );
		check( std::abs( evidence::depthCm( p.z / p.w ) - z ) < .00001f * z );
		const auto at = v.project( V3{ .5f * z, .25f * z, z }, 1.f );
		check( at.visible && at.pixel.x == 150 && at.pixel.y == 25 && at.frontCm < at.axialCm );
	}
	const auto hidden = v.project( V3{ 1, 0, -8 } );
	check( !hidden.visible && !v.onScreen( hidden.pixel ) && !v.project( V3{ 101, 0, 100 } ).visible );
	const auto motion = v.relativePxS( V3{ 50, 0, 100 }, V3{ 1, 1, 1 } );
	check( simd_length( motion - V2{ 50, -100 } ) < .001f );
	ParticleInstance q{};
	q.centre = V4{ 0, 0, 100, 5 };
	q.extent = V4{ 1, 2, 3, 1 };
	q.rotation = physics::identity;
	check( std::abs( evidence::nearSurface( q, V3{}, V3{ 0, 0, 1 } ) - 97.f ) < .0001f );
	check( std::isnan( evidence::nearSurface( q, V3{ 2, 0, 0 }, V3{ 0, 0, 1 } ) ) );
	// A box and an ellipsoid disagree at oblique edges. A screen-centre
	// test would reject an edge with a visible fragment of its own.
	check( std::isnan( evidence::nearSurface( q, V3{ .95f, 1.f, 0 }, V3{ 0, 0, 1 } ) ) );
	q.former.w = 1.f;
	check( std::abs( evidence::nearSurface( q, V3{ .95f, 1.f, 0 }, V3{ 0, 0, 1 } ) - 97.f ) < .0001f );
	q.rotation = simd_quaternion( 1.57079632679f, V3{ 0, 1, 0 } ).vector;
	check( std::abs( evidence::nearSurface( q, V3{}, V3{ 0, 0, 1 } ) - 99.f ) < .0001f );
	evidence::DepthSplit through;
	for ( float z : { 30.f, 100.f, 130.f } )
		through.add( { 0, 0, 100 }, 10, { 0, 0, 1 }, z );
	check( through.blocked == 1 && through.cut == 1 && through.clear == 1 && through.minimumGapCm == -40.f &&
		   std::abs( through.visibleChord / through.fullChord - .5 ) < 1.e-8 );
	evidence::DepthSplit near;
	near.add( { 0, 0, 1 }, 3, { 0, 0, 1 }, 3 );
	check( near.cut == 1 && near.fullChord == 2. && near.visibleChord == 1. );
	unsigned hits = 0;
	for ( float z : { -6.f, 1.f, 2.001f, 30.f, 200.f } )
		for ( float side : { -1.07f, -.75f, -.1f, 0.f, .5f, .96f, 1.07f } ) {
			const V3 sphere = { side * z, .155f * z, z };
			const auto window = evidence::projection( v, sphere, 5.f );
			for ( int y = 0; y < 100; ++y )
				for ( int x = 0; x < 200; ++x ) {
					evidence::DepthSplit test;
					const V3 ray = { ( x + .5f - 100.f ) / 100.f, ( 50.f - y - .5f ) / 100.f, 1.f };
					test.add( sphere, 5.f, ray, 1000.f );
					if ( !test.total() )
						continue;
					++hits;
					check( test.clear == 1 && !window.empty() && x >= window.x0 && x < window.x1 &&
						   y >= window.y0 && y < window.y1 );
				}
		}
	check( hits > 10000 );
	std::printf( "Envelope %u in-frustum opaque controls, complete and intersecting chords\n", hits );
	evidence::Recorder recorder;
	impact::Event e{};
	e.hit.contact.fraction = .805f;
	recorder.take( e, 10, false, V3{} );
	recorder.take( e, 11, true, V3{} );
	check( recorder.contacts.size() == 2 && recorder.contacts[0].instant == recorder.contacts[1].instant );
	puts( "Depth / motion / camera rejection / oblique ellipsoid / rotated box / delayed endpoint controls "
		  "passed" );
}
