#include "Game/Lighting/CapOptics.h"
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <numbers>

namespace {
using namespace orra;
using namespace orra::wet_lens;
using Flux = std::array<double, 4>;
// Independent area cubature in physical contact coordinates. Solve
// the sphere intersection first and use the unpolarized interface
// formula directly. No critical ellipse or production nodes here.
Flux reference( double p, double a, double d, double cosine, double ior, double ix, double iy, int n ) {
	const double radius = a / std::sqrt( 1. - cosine * cosine );
	ix /= ior;
	iy /= ior;
	const double iz = std::sqrt( 1. - ix * ix - iy * iy );
	const double lo = std::max( -a, d - p ), hi = std::min( a, d + p );
	Flux f{};
	if ( lo >= hi )
		return f;
	for ( int k = 0; k < n; k++ ) {
		const double x = lo + ( k + .5 ) * ( hi - lo ) / n;
		const double height =
			std::sqrt( std::max( 0., std::min( a * a - x * x, p * p - ( x - d ) * ( x - d ) ) ) );
		const double mass = 2. * height * ( hi - lo ) / ( n * n * std::numbers::pi * p * p );
		for ( int l = 0; l < n; l++ ) {
			const double y = height * ( 2. * ( l + .5 ) / n - 1. ), z = cosine * radius;
			const double b = x * ix + y * iy + z * iz;
			const double t = -b + std::sqrt( std::max( 0., b * b + radius * radius - x * x - y * y - z * z ) );
			const double nx = ( x + t * ix ) / radius, ny = ( y + t * iy ) / radius,
						 nz = ( z + t * iz ) / radius;
			const double ci = nx * ix + ny * iy + nz * iz;
			const double s2 = ior * ior * ( 1. - ci * ci );
			if ( s2 >= 1. )
				continue;
			const double ct = std::sqrt( 1. - s2 ), slope = ct - ior * ci;
			const double rx = ior * ix + slope * nx, ry = ior * iy + slope * ny, rz = ior * iz + slope * nz;
			if ( rz <= 0. )
				continue;
			const double s = ( ior * ci - ct ) / ( ior * ci + ct ), q = ( ci - ior * ct ) / ( ci + ior * ct );
			const double w = mass * ( 1. - .5 * ( s * s + q * q ) );
			f[0] += w;
			f[1] += w * rx;
			f[2] += w * ry;
			f[3] += w * rz;
		}
	}
	return f;
}

Flux fast( float p, float a, float d, float c, float ior, Pair tangent ) {
	const auto b = pencil( p, a, d, c, ior, tangent );
	Flux f{};
	for ( unsigned i = 0; i < 8; ++i ) {
		const auto s = stripe( b, i );
		if ( s.area <= 0.f )
			continue;
		for ( unsigned j = 0; j < 6; ++j ) {
			auto path = refractAt( b, s, j );
			assert( path.fraction >= 0 && path.solidAngle >= 0 && std::isfinite( path.solidAngle ) );
			if ( path.fraction <= 0 || path.ray.z <= 0 )
				continue;
			assert( std::abs( simd_length( path.ray ) - 1.f ) < 1.e-5f );
			f[0] += path.fraction;
			for ( unsigned k = 0; k < 3; ++k )
				f[k + 1] += path.fraction * path.ray[k];
		}
	}
	float limit = overlap( p, a, d ).fraction;
	if ( f[0] > limit ) {
		const double scale = limit / f[0];
		for ( auto& x : f )
			x *= scale;
	}
	assert( f[0] >= 0. && f[0] <= 1. + 1.e-7 );
	return f;
}
} // namespace
int main() {
	using namespace orra;
	const auto concentric = fast( 1.f, 1.f, 0.f, -.43837115f, 1.333f, V2{ 0, 0 } );
	assert( concentric[0] > .60 && concentric[0] < .70 );
	assert( std::abs( concentric[1] ) + std::abs( concentric[2] ) < 1.e-6 );
	assert( fast( 1.f, 1.f, 2.f, 0.f, 1.333f, V2{ .2f, -.2f } )[0] == 0. );
	assert( fast( .1f, 1.f, .9f, 0.f, 1.333f, V2{ 0.f, 0.f } )[0] == 0. );
	uint32_t rng = 42;
	auto random = [&]() {
		rng = rng * 1664525u + 1013904223u;
		return float( rng >> 8 ) * 0x1p-24f;
	};
	double total = 0, peak = 0, drift = 0;
	int changed = 0;
	constexpr int count = 1200;
	for ( int i = 0; i < count; ++i ) {
		float p = .08f * std::pow( 230.f, random() ), c = -.47f + .64f * random();
		float a = .7f + random(), d = ( a + p ) * random();
		const float angle = random() * 2.f * std::numbers::pi_v<float>;
		const float angleSine = random() * .54f;
		V2 tangent{ angleSine * std::cos( angle ), angleSine * std::sin( angle ) };
		const auto f = fast( p, a, d, c, 1.333f, tangent );
		const auto ref = reference( p, a, d, c, 1.333, tangent.x, tangent.y, 256 );
		const auto half = reference( p, a, d, c, 1.333, tangent.x, tangent.y, 128 );
		double e = 0.;
		for ( int j = 0; j < 4; ++j ) {
			drift = std::max( drift, std::abs( ref[j] - half[j] ) );
			e = std::max( e, std::abs( ref[j] - f[j] ) );
		}
		peak = std::max( peak, e );
		total += e;
		// Deliberately pass all intercepted energy to the original ray.
		if ( std::abs( ref[0] - orra::wet_lens::overlap( p, a, d ).fraction ) > .05 )
			++changed;
	}
	std::printf( "Lens energy and angular first moments across %d beams. Peak %.7g mean %.7g reference drift "
				 "%.7g. Rejected %d clear-path controls\n",
				 count, peak, total / count, drift, changed );
	std::fflush( stdout );
	assert( changed > 100 && drift < .003 && peak < .012 && total / count < .001 );
}
