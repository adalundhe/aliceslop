#include "Game/Runtime/Shared.h"
#include <cassert>
#include <cmath>

using namespace orra;

namespace {
// Coordinates in the projector's right, up, forward basis. Intersect each
// shadow texel's ray with the plane independently of the shader's gradient.
constexpr double nearCm = 28., farCm = 3500., scale = .84;

simd_double3 ray( double x, double y ) {
	return { x / scale, y / scale, 1. };
}

double project( double depthCm ) {
	return ( farCm - depthCm ) / ( farCm - nearCm ) * ( nearCm / depthCm );
}

void plane( simd_double3 normal, double x, double y, double depthCm ) {
	const auto point = ray( x, y ) * depthCm;
	for ( double side : { -1., 1. } ) {
		const auto n = simd_normalize( normal ) * side;
		const double offset = simd_dot( n, point );
		const double sx = windowDepthSlope( float( n.x ), float( offset ) );
		const double sy = windowDepthSlope( float( n.y ), float( offset ) );
		for ( int j = -1; j <= 1; ++j ) {
			for ( int i = -1; i <= 1; ++i ) {
				// Texture rows run down, while NDC y runs up.
				const double dx = 2. * i / 1536., dy = -2. * j / 1536.;
				const double hit = offset / simd_dot( n, ray( x + dx, y + dy ) );
				assert( hit >= nearCm && hit <= farCm );
				const double change = project( hit ) - project( depthCm );
				const double tolerance = 1.e-12 + 5.e-7 * ( std::abs( sx * dx ) + std::abs( sy * dy ) );
				assert( std::abs( sx * dx + sy * dy - change ) <= tolerance );
			}
		}
	}
}

void projection() {
	assert( project( nearCm ) == 1. && project( farCm ) == 0. );
	plane( simd_double3{ 0, 0, 1 }, 0., 0., 1800. );
	plane( simd_double3{ .5, 0, 1 }, 0., 0., 28.1 );
	plane( simd_double3{ 0, -.4, 1 }, .25, -.5, 3490. );
	plane( simd_double3{ -.7, .2, 1 }, .45, .31, 1800. );
	plane( simd_double3{ .32, .5, .8 }, -.998, .998, 1500. );
	plane( simd_double3{ .99, .02, .05 }, 0., 0., 1800. );
	assert( windowDepthSlope( 1.f, 0.f ) == 0.f );
	for ( float side : { -1.f, 1.f } ) {
		assert( windowDepthSlope( .75f, side * .00999f ) == 0.f );
		const float boundary = windowDepthSlope( .75f, side * .01f );
		assert( std::isfinite( boundary ) && boundary * side > 0.f );
	}
}

void lighting() {
	assert( windowPower( 0.f, 1.f, 0.f ) == 0.f );
	assert( windowPower( 1800.f, -1.f, 0.f ) == 0.f );
	assert( std::abs( windowPower( 1800.f, 1.f, 1.f ) ) < 1.e-6f );
	assert( windowPower( 1800.f, 1.f, 1.01f ) == 0.f );
	assert( windowPower( 3200.f, 1.f, 0.f ) == 0.f );
	const float centre = windowPower( 1800.f, 1.f, 0.f );
	assert( centre > 0.f && centre < windowPower( 900.f, 1.f, 0.f ) );
	assert( std::abs( windowPower( 1800.f, 1.f, .835f ) - .5f * centre ) < 1.e-6f );
	assert( windowLampGain( 0.f ) == 1.f );
	assert( std::abs( windowLampGain( .21f ) - .775f ) < 1.e-6f );
	assert( std::abs( windowLampGain( .42f ) - .55f ) < 1.e-6f );
	float last = 1.f;
	for ( float power : { -.01f, 0.f, .1f, .21f, .38f, .42f, 4.f } ) {
		const float gain = windowLampGain( power );
		assert( gain >= .55f && gain <= last );
		last = gain;
	}
}
} // namespace

int main() {
	projection();
	lighting();
}
