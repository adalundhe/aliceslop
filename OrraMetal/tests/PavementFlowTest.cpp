#include "Physics/PavementFlow.hpp"
#include <cstdio>
using namespace orra;
using namespace orra::physics::pavement;
namespace {
void need( bool ok, const char* text ) {
	if ( !ok )
		throw std::runtime_error( text );
}
void strip( Grid& g, float x0, float x1, float y0, float y1, const auto& z ) {
	const V3 a{ x0, y0, z( x0, y0 ) }, b{ x1, y0, z( x1, y0 ) }, c{ x1, y1, z( x1, y1 ) },
		d{ x0, y1, z( x0, y1 ) };
	g.emit( a, b, c );
	g.emit( c, d, a );
}
constexpr Forcing still{ 1.f / 60.f, 9.80665f, 1.e-6f, 9.80665f * .014f * .014f };
void basin() {
	for ( int n : { 4, 8, 16 } ) {
		Grid g( n );
		strip( g, 0, 50, 0, 50, []( float x, float y ) { return x * .012f - y * .008f; } );
		g.seal();
		Block b;
		b.survey( g );
		for ( int k = 0; k < n * n; k++ )
			b.place( k, b.mesh.patches[k].bed.at( b.mesh.storage, .002 ).meanM );
		auto a = b.sum();
		for ( int t = 0; t < 120; t++ ) {
			b.pressure();
			b.propose( still );
			b.advance( still.seconds );
		}
		double peak = 0, drift = 0;
		for ( auto& c : b.film ) {
			peak = std::max( peak, double( simd_length( c.flow ) ) );
			if ( c.depthM > 0 )
				drift = std::max( drift, std::abs( c.headM - .002 ) );
		}
		printf( "Plane n%d peak %.7g q, stage drift %.7gm\n", n, peak, drift );
		need( peak < 1.e-7 && drift < 1.e-7 && std::abs( b.sum() - a ) < 1.e-9, "Unforced lake did not rest" );
	}
}
void pressure() {
	for ( int n : { 4, 8, 16 } ) {
		Grid g( n );
		strip( g, 0, 50, 0, 50, []( float, float ) { return 0.f; } );
		g.seal();
		Grid kerb( n );
		strip( kerb, 0, 1, 0, 50, []( float, float ) { return .75f; } );
		strip( kerb, 1, 50, 0, 50, []( float, float ) { return 0.f; } );
		kerb.seal();
		Block a, b;
		a.survey( g, &kerb );
		b.survey( kerb );
		auto run = [&]( float rain, int steps ) {
			for ( int k = 0; k < n * n; k++ )
				a.place( k, rain );
			auto before = b.sum();
			auto prior = a.sum() + before;
			double cross = 0;
			for ( int i = 0; i < steps; i++ ) {
				a.pressure( nullptr, &b );
				b.pressure( &a );
				V2 flux = a.propose( still, &b );
				b.propose( still );
				cross += flux.x * still.seconds * .5;
				a.advance( still.seconds );
				b.advance( still.seconds, &a );
			}
			printf( "Curb n%d depth%g mm crossed %.7gml balance %.7gml\n", n, rain * 1000, cross * 1.e6,
					( prior - a.sum() - b.sum() ) * .25e6 );
			fflush( stdout );
			need( std::abs( prior - a.sum() - b.sum() ) < 2.e-8 &&
					  std::abs( ( b.sum() - before ) * .25 - cross ) < 2.e-8,
				  "Lost edge volume" );
			return cross;
		};
		need( run( .005f, 120 ) == 0 && b.sum() == 0, "Leak through 7.5mm curb" );
		for ( int k = 0; k < n * n; k++ )
			b.place( k, b.mesh.patches[k].bed.at( b.mesh.storage, .004 ).meanM );
		a.pressure( nullptr, &b );
		for ( int i = 0; i < n; i++ )
			need( !a.film[n * i + n - 1].skin.pressurePa, "Capillary energy passed dry curb" );
		need( run( .012f, 120 ) > 0 && b.sum() > 0, "No overtopping" );
	}
}
void voidBelow() {
	Grid g( 8 );
	strip( g, 0, 50, 0, 50, []( float, float ) { return 0.f; } );
	g.seal();
	auto out = [&]( float bedCm, float wind, float sky ) {
		Grid receiver( 8 );
		strip( receiver, 0, 50, 0, 50, [&]( float, float ) { return bedCm; } );
		receiver.seal();
		Block a, b;
		a.survey( g, &receiver );
		b.survey( receiver );
		for ( int k = 0; k < 64; k++ ) {
			a.place( k, .001 );
			a.film[k].sky = b.film[k].sky = sky;
		}
		a.pressure( nullptr, &b );
		b.pressure( &a );
		auto run = still;
		run.stressM2s2.x = wind;
		return a.propose( run, &b ).x;
	};
	const float flat = out( 0, 0, 1 ), pit = out( -100, 0, 1 );
	need( flat > 0 && flat == pit && flat == out( -100, .002f, 0 ) && out( 0, .002f, 1 ) > flat,
		  "Void behind sill or leaky shelter" );
	printf( "Drop 0 and 1m free receiving flux %.9g %.9gm2/s\n", flat, pit );
}
void channel() {
	// 2 cm cut below smooth pavement, a 5 cm wide tributary for
	// comparison, both recessed in the same tile.
	for ( int n : { 8, 16, 32 } ) {
		auto z = []( float x, float ) { return -.01f * x; };
		auto face = []( float x, float ) { return .55f - .01f * x; };
		Grid g( n );
		strip( g, 0, 50, 0, 6, face );
		strip( g, 0, 50, 6, 8, z );
		strip( g, 0, 50, 8, 37, face );
		strip( g, 0, 50, 37, 42, z );
		strip( g, 0, 50, 42, 50, face );
		g.seal();
		auto run = [&]( float nu ) {
			Block b;
			b.survey( g );
			const int source = n * ( 7 * n / 50 );
			b.place( source, .00040 * n * n / 64 );
			double initial = b.sum(), start = 0, finish = 0, lane = 0;
			int front = 0;
			auto forcing = still;
			forcing.nu = nu;
			for ( int i = 0; i < 480; i++ ) {
				b.pressure();
				b.propose( forcing );
				b.advance( forcing.seconds );
				if ( !i )
					start = b.film[source].depthM;
			}
			for ( int j = 0; j < n; j++ )
				for ( int x = 0; x < n; x++ ) {
					const auto& c = b.film[j * n + x];
					if ( c.depthM > 1.e-9 )
						front = std::max( x, front );
					finish += x * b.pitchM() * c.depthM / ( n * n * initial );
					if ( j >= n / 2 )
						lane += c.depthM;
				}
			printf( "Grade n%d nu %.4g start%.7g travel%.6gm reach%.5gm leak%.8gm residual%.7gml\n", n, nu,
					start, finish, front * b.pitchM(), lane, ( b.sum() - initial ) * .25e6 );
			fflush( stdout );
			need( !lane && std::abs( initial - b.sum() ) < 1.e-9, "Flow jumped between channels" );
			return finish;
		};
		const auto water = run( 1.e-6f ), thick = run( 1.e-4f );
		need( water > thick && thick > 0., "Lost viscous grade dependence" );
	}
}
} // namespace
int main() {
	basin();
	pressure();
	voidBelow();
	channel();
}
