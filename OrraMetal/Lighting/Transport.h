#pragma once
#ifdef __METAL_VERSION__
namespace transport {
#else
#include <cmath>
namespace orra::transport {
using std::exp;
using std::sqrt;
#endif

// eta is incident IOR / transmitted IOR. The caller orients the interface
// normal against the incident ray. The same solution gives ray direction
// and unpolarized power, including the critical angle on the exit side.
struct Interface {
	float cosT, reflection;
};
inline Interface dielectric( float cosI, float eta ) {
	if ( eta == 1.f )
		return { cosI, 0.f };
	const float discriminant = 1.f - eta * eta * ( 1.f - cosI * cosI );
	if ( discriminant <= 0.f )
		return { 0.f, 1.f };
	const float cosT = sqrt( discriminant );
	const float rs = ( eta * cosI - cosT ) / ( eta * cosI + cosT );
	const float rp = ( eta * cosT - cosI ) / ( eta * cosT + cosI );
	return { cosT, .5f * ( rs * rs + rp * rp ) };
}

// Plane-parallel, identical exterior on both sides, one channel at a time.
// The unbounded series of internal round trips has ratio (F*A)^2, where
// F is single-face reflection and A is one-way Beer transmittance.
struct Slab {
	float reflection, transmission;
};
inline Slab plate( float face, float attenuation ) {
	if ( face >= 1.f )
		return { 1.f, 0.f };
	const float inner = face * attenuation;
	const float t = ( 1.f - face ) * ( 1.f - face ) * attenuation / ( ( 1.f - inner ) * ( 1.f + inner ) );
	return { face + inner * t, t };
}

// Pure water absorption coefficients at 650, 550 and 450 nm, converted
// from m^-1 to cm^-1. Pope & Fry, Applied Optics 36, Table 3 (1997).
// Turbidity or suspended particles must be added by the owning medium.
#ifdef __METAL_VERSION__
inline float3 pureWaterAbsorption() {
	return float3( .0034f, .000565f, .0000922f );
}
#else
inline constexpr float waterAbsorption[] = { .0034f, .000565f, .0000922f };
#endif

// Henyey-Greenstein phase relative to isotropic scattering. Both directions
// follow transport, so forward scattering has cosine +1. |g| < 1.
inline float phaseRatio( float cosine, float g ) {
	const float d = ( 1.f + g * g ) - 2.f * g * cosine;
	return ( 1.f - g * g ) / ( d * sqrt( d ) );
}

// A drop viewed through its projected disc. Directions point out from
// the receiver, hence cosine = -dot(V,L). Power is relative to E/pi,
// just as for the other particle responses. Use u = cos(deviation/2).
struct Drop {
	float innerPower = 0.f;
	float innerCosine = 0.f;
	float meanCosine = 0.f;
};
inline float dropPhase( float cosine, float eta, Drop drop ) {
	const float c = cosine < -1.f ? -1.f : ( cosine > 1.f ? 1.f : cosine );
	const float u = sqrt( .5f * ( 1.f + c ) );
	// The direct specular branch maps sin²(i) to (1+cosine)/2.
	float power = .25f * dielectric( sqrt( .5f * ( 1.f - c ) ), eta ).reflection;
	if ( u > eta ) {
		// Two refractions. The Jacobian of sin²(i) over solid angle
		// goes to zero at the grazing cutoff. No 1/sin(theta) pole.
		const float d = ( 1.f - eta ) * ( 1.f - eta ) + 2.f * eta * ( 1.f - u );
		const float t = 1.f - dielectric( ( u - eta ) / sqrt( d ), eta ).reflection;
		power += ( u - eta ) * ( 1.f - eta * u ) * t * t / ( 4.f * u * d * d );
	}
	// A finite lobe matches the integrated energy and first angular
	// moment of all internally reflected paths. No resolved rainbow.
	return power + .25f * drop.innerPower * phaseRatio( c, drop.innerCosine );
}

#ifndef __METAL_VERSION__
// Build once at resource publication. Uniform disc area is uniform
// cos²(i). The internal paths rotate by pi-2t at each reflection, so
// their real first moment is a convergent geometric series.
inline Drop dropMoments( float ior ) {
	constexpr int bins = 1024;
	const double eta = 1. / double( ior );
	double internal = 0., innerCos = 0., totalCos = 0.;
	for ( int k = 0; k < bins; ++k ) {
		const double a = ( k + .5 ) / bins;
		const double ci = std::sqrt( a );
		const double ct = std::sqrt( 1. - eta * eta * ( 1. - a ) );
		const double fs = ( eta * ci - ct ) / ( eta * ci + ct ), fp = ( eta * ct - ci ) / ( eta * ct + ci );
		const double F = .5 * ( fs * fs + fp * fp ), T = 1. - F;
		const double ci2 = 2. * a - 1., ct2 = 2. * ct * ct - 1.;
		const double forward = ci2 * ct2 + 4. * ci * ct * eta * ( 1. - a );
		const double second = 2. * forward * ct2 - ci2;
		const double tail = -F * T * T * ( second + F * forward ) / ( 1. + F * F + 2. * F * ct2 );
		internal += F * T;
		innerCos += tail;
		totalCos += T * T * forward - F * ci2 + tail;
	}
	return { float( internal / bins ), float( internal > 0. ? innerCos / internal : 0. ),
			 float( totalCos / bins ) };
}
#endif

// Integral of exp(-z/H) divided by path length. Starting at the lower
// altitude avoids overflow for high flying cameras and preserves reciprocity.
inline float heightMean( float low, float rise ) {
	const float a = exp( -low );
	if ( rise < .012f )
		return a * ( 1.f + rise * ( -0.5f + rise * ( 1.f / 6.f ) ) );
	return a * ( 1.f - exp( -rise ) ) / rise;
}

// Analytic, reciprocal exponential column shared by sampled light
// paths and the finite source integrator. Lengths are in centimetres.
inline float columnTransmission( float cm, float z0, float z1, float extinction ) {
	const float x = z0 / 1750.f, y = z1 / 1750.f;
	const float a = x < -.8f ? -.8f : ( x > 80.f ? 80.f : x );
	const float b = y < -.8f ? -.8f : ( y > 80.f ? 80.f : y );
	const float column = heightMean( a < b ? a : b, a < b ? b - a : a - b );
	return exp( -cm * ( .0000085f + ( .000040f + extinction ) * column ) );
}

// In comparison-texel space, a bilinear sample at each of -1, 0 and
// +1 produces tap masses (1-f, 1, 1, f). Pair the two adjacent texels
// on each side and normalize once. Applying this on both axes needs four
// hardware comparisons and gives the same 4x4 support as nine taps.
struct Pair {
	float a, b, weightB;
};
inline Pair box( float f ) {
	return { -1.f + 1.f / ( 2.f - f ), 1.f + f / ( 1.f + f ), ( 1.f + f ) / 3.f };
}
}
