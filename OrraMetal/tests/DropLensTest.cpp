#include "Game/Lighting/DropLens.h"
#include "Game/Physics/ParticleExposure.h"
#include <cassert>
#include <cstdio>
#include <numbers>
#include <random>

namespace {
using namespace orra;
using namespace orra::drop_lens;

// Uniform discs convolved with the aperture and a pixel have additive
// covariance. Check with integration of the actual compact profile.
void radialMoments() {
	double worst = 0;
	for ( float z : { 2.f, 12.f, 58.f, 120.f, 191.f, 540.f, 3400.f } ) {
		for ( float r : { .2f, .6f, 1.4f, 4.f, 15.f } ) {
			const auto lens = footprint( r * z / 2250.f, z, 191.f, 2250.f, 1220.f, .65f, 2.f );
			assert( lens.scale >= 1.f && lens.soft >= 0.f && lens.soft <= 1.f );
			double m = 0, second = 0;
			for ( int i = 0; i < 4096; ++i ) {
				const double u = ( i + .5 ) / 4096.;
				double sample = profile( lens.soft, 1.f - float( u * u ), 0, 1 ) * 2. * u / 4096.;
				m += sample;
				second += .5 * sample * u * u * std::pow( r * lens.scale, 2. );
			}
			const double blur = std::min( 14., 1220. * std::abs( 1. / z - 1. / 191. ) );
			const double expected = .25 * ( r * r + blur * blur + .65 * .65 );
			worst = std::max( { worst, std::abs( 1. - m ), std::abs( second / expected - 1. ) } );
			assert( std::abs( m - 1. ) < 2.e-6 && std::abs( second / expected - 1. ) < 2.e-6 );
		}
	}
	std::printf( "35 finite aperture mass and variance integrals, max relative error %.9g\n", worst );
}

// Independent shutter quadrature through and beyond the two tips.
void motion() {
	double worst = 0;
	unsigned cases = 0;
	for ( float speed : { 0.f, .04f, .7f, 2.f, 5.f, 50.f, 120.f } ) {
		for ( float y : { 0.f, .21f, .86f, .999f, 1.02f } ) {
			for ( float x : { -.92f, -.07f, .37f, .5f * speed, speed + .87f, speed + 1.02f } ) {
				for ( float soft : { 0.f, .6f, 1.f } ) {
					const V3 e{ x, y, -12 }, d{ 0, 0, 1 }, u{ speed, 0, 0 };
					const auto s = physics::dropWindow( e, d, u );
					const float dx = x - speed * s.phase;
					const float h = 1.f - y * y - dx * dx;
					double a = h > 0.f ? profile( soft, h, speed * speed, s.duty ) * s.duty : 0;
					double b = 0;
					constexpr int steps = 32768;
					for ( int k = 0; k < steps; ++k ) {
						const double q = x - speed * ( ( k + .5 ) / steps );
						const double height = 1. - double( y ) * y - q * q;
						if ( height > 0. )
							b += 1. - soft + 2. * soft * height;
					}
					worst = std::max( worst, std::abs( a - b / steps ) );
					assert( std::isfinite( a ) && std::abs( a - b / steps ) < .00004 );
					++cases;
				}
			}
		}
	}
	std::printf( "%u analytical shutter weights vs 32768 steps, max absolute error %.9g\n", cases, worst );
}

void bounds() {
	// An entire drop lies between the narrow and standard near planes.
	assert( !projected( 0, 0, 1.2f, 1.5f, .1f, 1100.f, 1920.f, 1.f ).empty() );
	assert( projected( 0, 0, 1.2f, 1.5f, .1f, 1100.f, 1920.f, 2.f ).empty() );
	const auto close = footprint( .01f, 1.f, 1.f, 100.f, 1.f, .65f, 1.f );
	const auto standard = footprint( .01f, 1.f, 1.f, 100.f, 1.f, .65f, 2.f );
	assert( close.scale < standard.scale );
	assert( std::abs( close.soft - .4225f / 1.4225f ) < .000001f );
	assert( std::abs( standard.soft - .4225f / .6725f ) < .000001f );
	assert( projected( 640.f, 680.f, -.1f, 3.f, .1f, 3100.f, 3840.f, 2.f ).empty() );
	assert( projected( -460.f, -380.f, 1.1f, 3.f, .3f, 3100.f, 2160.f, 2.f ).empty() );
	assert( projected( 0, 0, -7.f, -3.f, 4.f, 1100.f, 1920.f, 2.f ).empty() );
	assert( !projected( -4.f, 4.f, 1.f, 3.f, .2f, 2000.f, 2160.f, 2.f ).empty() );
	std::mt19937 state( 127 );
	std::uniform_real_distribution<float> random( -1.f, 1.f );
	unsigned checked = 0, rejected = 0;
	for ( unsigned i = 0; i < 20000; ++i ) {
		const float pixels = i % 2 ? 2160.f : 3840.f, f = 500.f + 2300.f * ( 1.f + random( state ) );
		const float r = .01f + std::abs( random( state ) ) * 3.f;
		const float x = 8.f * random( state ), y = 8.f * random( state ), a = 1.f + 6.f * random( state ),
					b = 2.f + 7.f * random( state );
		const float jitter = random( state ) / pixels, scale = 2.f * f / pixels;
		const auto extent = projected( scale * x + jitter * a, scale * y + jitter * b, a, b, r, f, pixels, 2.f );
		rejected += extent.empty();
		for ( int k = 0; k <= 8; ++k )
			for ( int j = 0; j < 20; ++j ) {
				const float t = k * .125f, angle = j * std::numbers::pi_v<float> * .1f;
				const float z = std::lerp( a, b, t ) + std::sin( angle ) * r;
				if ( z < 2.f )
					continue;
				const float u = ( std::lerp( x, y, t ) + std::cos( angle ) * r ) * scale / z + jitter;
				if ( std::abs( u ) > 1.f )
					continue;
				assert( !extent.empty() && u >= extent.low && u <= extent.high );
				++checked;
			}
	}
	assert( checked > 10000 && rejected > 2000 );
	std::printf( "%u visible swept boundary points retained, %u empty projected spans\n", checked, rejected );
}
} // namespace
int main() {
	radialMoments();
	motion();
	bounds();
}
