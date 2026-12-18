#include "Game/Lighting/Transport.h"
#include "Game/Lighting/Daylight.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>

using namespace orra;

int main() {
	const auto origin = V3{ 0, 0, 0 };
	const lighting::Daylight night( weather::Sky::at( 0 ).outside( origin ) );
	assert( simd_equal( night.direct, V4{ .29f, .41f, .62f, 0.f } ) && night.exposure == 1.f );
	for ( unsigned step = 0; step <= unsigned( weather::Sky::daySeconds * SimulationHz ); step += 11 ) {
		auto climate = weather::Sky::at( step ).outside( origin );
		const lighting::Daylight sky( climate );
		assert( simd_all( sky.direct >= 0.f ) && sky.direct.w <= 1.f );
		assert( sky.exposure > 0.f && sky.exposure <= 1.f );
		assert( std::abs( simd_length( sky.source.xyz ) - 1.f ) < 1e-5f );
		assert( sky.climate.w == climate.snowCover && sky.weather.w == climate.snow );
		assert( sky.source.w == climate.precipitation() );
	}
	for ( int i = 0; i <= 2000; ++i ) {
		float f = float( i ) / 2000.f;
		float previous = 0.f;
		for ( float a : { 0.f, .001f, .34f, .87f, .999f, 1.f } ) {
			auto slab = transport::plate( f, a );
			assert( slab.reflection >= f && slab.transmission >= previous );
			assert( slab.reflection + slab.transmission <= 1.000003f );
			if ( a == 1.f )
				assert( std::abs( slab.reflection - 2.f * f / ( 1.f + f ) ) < .000003f );
			if ( a == 0.f )
				assert( slab.reflection == f && slab.transmission == 0.f );
			previous = slab.transmission;
		}
	}
	// Exhaust all binary depth comparison outcomes for a row. Repeat at
	// both sides of a texel centre, including phase zero and the limit.
	for ( unsigned mask = 0; mask < 16; ++mask ) {
		const float a = mask & 1, b = ( mask >> 1 ) & 1, c = ( mask >> 2 ) & 1, d = ( mask >> 3 ) & 1;
		for ( int i = 0; i <= 1024; ++i ) {
			float f = float( i ) / 1024.f;
			const auto w = transport::box( f );
			const float ref = ( std::lerp( a, b, f ) + std::lerp( b, c, f ) + std::lerp( c, d, f ) ) / 3.f;
			const float actual =
				std::lerp( std::lerp( a, b, 1.f + w.a ), std::lerp( c, d, w.b - 1.f ), w.weightB );
			assert( std::abs( ref - actual ) < .000001f );
		}
	}
	for ( float ior : { 1.f, 1.333f, 1.51f } ) {
		const float f0 = ( 1.f - ior ) / ( 1.f + ior );
		assert( std::abs( transport::dielectric( 1.f, 1.f / ior ).reflection - f0 * f0 ) < 1e-6f );
		for ( int i = 1; i <= 1000; i++ ) {
			float cs = float( i ) * .001f;
			auto a = transport::dielectric( cs, 1.f / ior );
			auto b = transport::dielectric( a.cosT, ior );
			assert( a.reflection >= 0.f && a.reflection <= 1.f );
			assert( std::abs( cs - b.cosT ) < .0003f );
			if ( cs > .05f )
				assert( std::abs( a.reflection - b.reflection ) < .00004f );
		}
	}
	assert( transport::dielectric( .2f, 1.333f ).reflection == 1.f );
	assert( transport::dielectric( .8f, 1.333f ).reflection < 1.f );
	// Absorption is per cm and attenuation must compose across a split ray.
	for ( float a : transport::waterAbsorption ) {
		assert( std::exp( -a * .1f ) > .9995f );
		assert( std::abs( std::exp( -a * 200.f ) - std::exp( -a * 73.f ) * std::exp( -a * 127.f ) ) < 1e-6f );
	}
	assert( std::abs( std::exp( -200.f * transport::waterAbsorption[0] ) - .506617f ) < .00001f );
	// Isolate straight-through energy before weighted composition. Check
	// a clear droplet against a background which is already fogged.
	for ( float t : { 0.f, .325f, 1.f } )
		for ( float tau : { 0.f, .62f, .9999f, 1.f } )
			for ( float frac : { 0.f, .5f, 1.f } ) {
				float haze = .35f * ( 1.f - t ), behind = .15f * t + haze;
				float emit = .09f * ( 1.f - tau ), s = tau * frac;
				float inserted = t * emit + ( 1.f - tau ) * haze + ( tau - s ) * behind;
				assert( std::abs( inserted + s * behind - ( t * ( emit + .15f * tau ) + haze ) ) < .000001f );
			}
	// Integral of phase over the sphere, divided by 4 pi.
	for ( float g : { -.65f, 0.f, .28f, .42f, .75f } ) {
		constexpr int count = 10000;
		double integral = 0.;
		for ( int j = 0; j < count; ++j )
			integral += transport::phaseRatio( ( 2.f * j + 1.f ) / count - 1.f, g );
		assert( std::abs( integral / count - 1. ) < 1e-5 );
	}
	for ( float low : { -.5f, 0.f, 2.f } )
		for ( float rise : { 0.f, 1.e-7f, .005f, .012f, .1f, 1.f, 10.f, 50.f } ) {
			double exact =
				std::exp( -double( low ) ) * ( rise == 0 ? 1. : -std::expm1( -double( rise ) ) / rise );
			assert( std::abs( transport::heightMean( low, rise ) - exact ) < exact * .00001 );
		}
	std::puts( "Diurnal sky, parallel slab, PCF weights, Fresnel reciprocity, critical angle, phase "
			   "normalization and height integration passed" );
}
