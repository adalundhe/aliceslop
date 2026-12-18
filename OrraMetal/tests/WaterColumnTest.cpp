#include "Game/Lighting/Rays/Media.h"
#include <cstdio>
#include <cassert>
#include <numbers>
#include <vector>

using namespace orra;
using D3 = simd_double3;
namespace {
struct DoublePath {
	double trans, down;
};
DoublePath entrance( double cosine, double eta ) {
	if ( cosine <= 0 )
		return { 0., 1. };
	const double t = std::sqrt( 1. - eta * eta * ( 1. - cosine * cosine ) );
	double r1 = ( eta * cosine - t ) / ( eta * cosine + t );
	double r2 = ( cosine - eta * t ) / ( cosine + eta * t );
	return { 1. - .5 * ( r1 * r1 + r2 * r2 ), t };
}
// Neither the moment table nor the closed-form z primitive is used here.
// Adaptive-size uniform slices in optical distance. The omitted tail is
// smaller than exp(-40) of the total in double precision.
double depthReturn( double tau, double mu, double t, double albedo, double bed, double phase ) {
	double height = std::min( 40. / ( 1. / mu + 1. / t ), tau );
	double dz = height / 768.;
	double sum = 0.;
	for ( int j = 0; j < 768; ++j ) {
		double z = ( j + .5 ) * dz;
		sum += std::exp( -z / t ) * std::exp( -z / mu );
	}
	return std::exp( -tau / mu ) * std::exp( -tau / t ) * bed + sum * dz / mu * albedo * phase / ( 4. * t );
}
double angular( double cosine, double g ) {
	return ( 1. - g * g ) / std::pow( 1. + g * g - 2. * g * cosine, 1.5 );
}
double reference( double tau, double mu, double eta, double g, double isotropic, double scattering,
				  double substrate ) {
	constexpr int n = 224;
	double energy = 0;
	for ( unsigned i = 0; i < n; ++i ) {
		const double cosine = ( i + .5 ) / n;
		const auto [trans, t] = entrance( cosine, eta );
		const double az = std::sqrt( ( 1. - mu * mu ) * ( 1. - t * t ) );
		double phase = 0.;
		for ( unsigned k = 0; k < 96; ++k )
			phase += angular( -mu * t - az * std::cos( 2. * std::numbers::pi * ( k + .5 ) / 96. ), g );
		phase = std::lerp( phase / 96., 1., isotropic );
		energy += 2. * cosine * trans * eta * eta * depthReturn( tau, mu, t, scattering, substrate, phase ) / n;
	}
	return energy;
}

// Reference in transmitted direction t. Integrate azimuth analytically
// by the complete elliptic integral E, evaluated by the AGM recurrence.
// This never constructs the HG CDF, clipped arcs, or production weights.
double ellipticE( double ratio ) {
	double a = 1., b = std::sqrt( ratio ), sum = .5 * ( 1. + ratio ), weight = 1.;
	for ( unsigned i = 0; i < 16; ++i ) {
		const double c = .5 * ( a - b );
		if ( std::abs( c ) < 2.e-16 * a )
			break;
		sum -= weight * c * c;
		weight *= 2.;
		const double next = .5 * ( a + b );
		b = std::sqrt( a * b );
		a = next;
	}
	return std::numbers::pi * sum / ( 2. * a );
}
double azimuth( double mu, double t, double h ) {
	const double x = std::sqrt( 1. - mu * mu ), y = std::sqrt( 1. - t * t );
	const double base = ( 1. - h ) * ( 1. - h ) + h * ( mu - t ) * ( mu - t );
	const double lo = base + h * ( x - y ) * ( x - y ), hi = base + h * ( x + y ) * ( x + y );
	return 2. * ( 1. - h * h ) * ellipticE( lo / hi ) / ( std::numbers::pi * lo * std::sqrt( hi ) );
}
double volume( double mu, double h, double tau, double eta, unsigned count ) {
	const double edge = std::sqrt( 1. - eta * eta );
	const double width = ( 1. - h ) * ( 1. - h + std::sqrt( 1. - mu * mu ) );
	std::vector<double> bounds = { edge, 1. };
	auto point = [&]( double t ) {
		if ( t > edge && t < 1. )
			bounds.push_back( t );
	};
	point( mu );
	for ( double step = width; step < 1.; step *= 4. ) {
		point( mu + step );
		point( mu - step );
	}
	std::sort( bounds.begin(), bounds.end() );
	double sum = 0.;
	for ( size_t i = 1; i < bounds.size(); ++i ) {
		const double left = bounds[i - 1], len = bounds[i] - left;
		for ( unsigned j = 0; j < count; ++j ) {
			const double f = ( j + .5 ) / count;
			const double t = left + len * f * f;
			const double a = std::sqrt( std::max( 0., 1. - ( 1. - t * t ) / ( eta * eta ) ) );
			const double transmit = entrance( a, eta ).trans;
			const double path = -std::expm1( -tau * ( 1. / mu + 1. / t ) ) * t / ( mu + t );
			sum += len * f * transmit * azimuth( mu, t, h ) * path / count;
		}
	}
	return sum;
}
void backwards( float ior ) {
	namespace w = water_column;
	const double eta = 1. / ior;
	const float edge = float( std::sqrt( 1. - eta * eta ) );
	unsigned cases = 0;
	double error = 0., energy = 0., peak = 0., convergence = 0., ratio = 0.;
	const V3 one = { 1.f, 1.f, 1.f };
	for ( float h : { .01f, .55f, .8f, .95f, .99f, .999f, .9999f, .99999f } ) {
		auto window = w::skyWindow( ior, -h );
		const float d = 1.f - h;
		for ( float mu : { .01f, .3f, .65f, edge - .1f * d, edge - .01f * d, edge, edge + .01f * d,
						   edge + .1f * d, .7f, .84f, .951f, 1.f } ) {
			for ( float tau : { .0005f, .15f, 1.1f, 9.f } ) {
				auto c = w::column( one, one, V3{}, V3{}, tau, mu );
				const double result = w::sky( c, window ).x;
				const double expected = volume( mu, h, tau, eta, 512 );
				const double low = volume( mu, h, tau, eta, 256 );
				const double e = std::abs( result - expected );
				assert( result >= 0. && result <= 1. );
				peak = std::max( peak, e );
				error += e;
				energy += expected;
				ratio = std::max( ratio, e / ( expected + 1.e-9 ) );
				convergence = std::max( convergence, std::abs( low - expected ) );
				++cases;
			}
		}
	}
	std::printf(
		"Backward water %u spectral comparisons. Peak %.6g, relative %.6g, L1 %.6g, reference drift %.6g\n",
		cases, peak, ratio, error / energy, convergence );
	std::fflush( stdout );
	assert( peak < .0008 && ratio < .03 && error / energy < .002 && convergence < .00008 );
	// A direction exactly opposite the incident ray must remain finite.
	// The equivalent single-precision cosine formula rounds down to zero.
	const V3 source = { 0.f, 0.f, 1.f };
	for ( float h : { .99f, .9999f, std::nextafter( 1.f, 0.f ) } ) {
		const auto c = w::column( one, one, V3{}, V3{}, 1.f, 1.f );
		const auto face = entrance( 1., eta );
		const double pole = ( 1. + h ) / ( ( 1. - h ) * ( 1. - h ) );
		const double expected = eta * eta * face.trans * ( -std::expm1( -2. ) ) * pole / 8.;
		const double actual = w::beam( c, source, -source, float( eta ), -h ).x;
		assert( std::isfinite( actual ) && std::abs( actual / expected - 1. ) < 2.e-6 );
		auto table = w::skyWindow( ior, -h );
		for ( float v : { .01f, edge, std::nextafter( edge, 0.f ), std::nextafter( edge, 1.f ), .8f, 1.f } ) {
			auto value = w::sky( w::column( one, one, V3{}, V3{}, 1.f, v ), table ).x;
			assert( value >= 0.f && value <= 1.f );
		}
		const auto black = w::column( one, V3{}, V3{}, one, 1.f, 1.f );
		assert( w::beam( black, source, -source, float( eta ), -h ).x == 0.f &&
				w::sky( black, table ).x == 0.f );
	}
}

} // namespace
int main() {
	namespace w = water_column;
	const auto optics = lighting::medium();
	const float ior = optics.scatterIor.w, g = optics.lossPhase.w, eta = 1.f / ior;
	const V3 sigma =
		optics.scatterIor.xyz + optics.lossPhase.xyz +
		V3{ transport::waterAbsorption[0], transport::waterAbsorption[1], transport::waterAbsorption[2] };
	V3 tint = { .038f, .075f, .092f };
	double worst = 0, area = 0, relative = 0, beam = 0, total = 0;
	unsigned samples = 0;
	for ( float down : { .05f, .25f, .55f, .662f, .70f, .76f, .84f, .9f, .98f, 1.f } ) {
		for ( float cm : { 0.f, .1f, 1.f, 25.f, 100.f, 200.f, 350.f, 750.f, 3500.f } ) {
			const V3 view{ std::sqrt( 1.f - down * down ), 0, -down };
			auto c = w::column( sigma, optics.scatterIor.xyz, optics.bedThickness.xyz, tint, cm, down );
			auto result = w::sky( c, optics.window );
			for ( unsigned k = 0; k < 3; ++k ) {
				const auto ref =
					reference( c.tau[k], down, eta, g, c.isotropic[k], c.scatter[k], c.substrate[k] );
				area += ref;
				double err = std::abs( result[k] - ref );
				assert( result[k] >= 0.f && result[k] < 1.f );
				if ( cm == 0.f )
					assert( std::abs( result[k] - optics.bedThickness[k] * ( optics.window.legs.z +
																			 optics.window.legs.w ) ) < 1.e-6 );
				worst = std::max( worst, err );
				total += err;
				relative = std::max( relative, err / ( 1.e-6 + ref ) );
				++samples;
			}
			for ( float height : { 0.f, .05f, .3f, .7f, 1.f } ) {
				for ( float sign : { -1.f, 1.f } ) {
					const V3 toward{ sign * std::sqrt( 1.f - height * height ), 0, height };
					const auto lit = w::beam( c, toward, view, eta, g );
					const auto [trans, t] = entrance( height, eta );
					for ( unsigned k = 0; k < 3; ++k ) {
						double angle = eta * toward.x * view.x - down * t;
						const auto phase = std::lerp( angular( angle, g ), 1., double( tint[k] ) );
						double ref = eta * eta * height * trans *
									 depthReturn( c.tau[k], down, t, c.scatter[k], c.substrate[k], phase );
						beam = std::max( beam, std::abs( ref - lit[k] ) );
						assert( lit[k] >= 0.f && lit[k] < 1.f );
					}
				}
			}
			if ( down == .76f && ( cm == .1f || cm == 200.f ) ) {
				auto ratio = c.scatter * ( 1.f - w::beer( c.tau, 1.f / down ) );
				auto legacy = c.substrate * w::beer( c.tau, 1.f + 1.f / down ) + ratio +
							  ( 1.f - w::beer( c.tau, 1.f / down ) ) * .26f * tint;
				std::printf( "Depth %.3g cm, unit overcast, transmitted just before Fresnel RGB %.6f %.6f "
							 "%.6f, original %.6f %.6f %.6f\n",
							 cm, result.x, result.y, result.z, legacy.x, legacy.y, legacy.z );
				if ( cm == 200.f )
					assert( result.z * 5.f < legacy.z );
			}
		}
	}
	std::printf( "Water %u spectral skylight comparisons, %u directional, absolute %.6g relative %.6g L1 %.6g "
				 "direct %.6g\n",
				 samples, samples * 10, worst, relative, total / area, beam );
	std::fflush( stdout );
	assert( worst < .0008 && relative < .03 && total / area < .005 && beam < .00001 );
	backwards( ior );
	for ( float path : { 0.f, 1.e-10f, 1.e-7f, 1.e-5f, .001f, .01f, .031249f, .03125f, .04f, .06249f, .0625f,
						 .1f, 1.f, 1000.f } ) {
		const float now = w::removed( path, std::exp( -path ) );
		const double ref = -std::expm1( -double( path ) );
		assert( now >= 0.f && now <= 1.f );
		assert( std::abs( now - ref ) <= 2.e-6 * ref );
	}
	// At full isotropic weight the answer cannot depend on the HG pole.
	const V3 white = { 1.f, 1.f, 1.f }, up = { 0.f, 0.f, 1.f };
	// No extinction means no volume events along the full path, even with
	// oblique illumination. Other bands may still scatter independently.
	for ( unsigned mask = 0; mask < 8; ++mask ) {
		const V3 ext = { ( mask & 1 ) ? .25f : 0.f, ( mask & 2 ) ? .125f : 0.f, ( mask & 4 ) ? .75f : 0.f };
		const V3 substrate = { .011f, .12f, .7f };
		for ( float depth : { 0.f, .1f, 200.f } ) {
			const auto liquid = w::column( ext, ext * .5f, substrate, white, depth, .25f );
			const V3 evaluated = w::leg( liquid, 2.f, 1.f );
			for ( unsigned band = 0; band < 3; ++band ) {
				const double transmission = std::exp( -6. * double( ext[band] ) * depth );
				const double exact = transmission * substrate[band] + ( 1. - transmission ) / 6.;
				assert( liquid.scatter[band] == ( ext[band] > 0.f ? .5f : 0.f ) );
				assert( std::abs( evaluated[band] - exact ) < 3.e-7 );
				if ( !ext[band] )
					assert( evaluated[band] == substrate[band] );
			}
		}
	}
	const auto mist = w::column( white, white, V3{}, white, .0005f, 1.f );
	const float sharp = w::beam( mist, up, -up, eta, std::nextafter( -1.f, 0.f ) ).x;
	assert( sharp > 0.f && sharp == w::beam( mist, up, -up, eta, 0.f ).x );
	for ( float invalid : { 0.f, 1.f, -1.f } ) {
		bool rejected = false;
		try {
			(void)w::skyWindow( invalid, .5f );
		} catch ( const std::invalid_argument& ) {
			rejected = true;
		}
		assert( rejected );
	}
}
