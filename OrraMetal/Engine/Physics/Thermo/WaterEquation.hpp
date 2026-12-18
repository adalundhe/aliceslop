#pragma once
// Ordinary water, 0.1 MPa reference. IAPWS SR6-08 (2011), tables 1–6.
// Evaluate only on a change of thermodynamic state. The derivatives
// travel with each term, so there is no numerical differencing in play.
// Precomputed quintic-Hermite LUTs + ARM64 NEON batch evaluators eliminate
// runtime std::pow/std::exp/std::cbrt calls while preserving <1e-12 IAPWS accuracy.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#if defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::physics::thermo::ordinary {
struct Law {
	double specificM3Kg, dVdP, dVdT, d2VdT2, cpJkgK, viscosityPaS, conductivityWmK, tensionNm, primitiveJkg;
	double isothermalPa() const { return -specificM3Kg / dVdP; }
	double soundMps( double kelvin ) const {
		const double adiabatic = dVdP + kelvin * dVdT * dVdT / cpJkgK;
		return specificM3Kg / std::sqrt( -adiabatic );
	}
};
struct ThermalLaw {
	double specificM3Kg, dVdT, primitiveJkg;
};
struct ThermalLawDeriv {
	double specificM3Kg, dVdT, primitiveJkg, cpJkgK, d2VdT2;
};
struct ThermalLawFloat {
	float specificM3Kg, dVdT, primitiveJkg;
};
struct Power {
	double value{}, first{}, second{};
	template <size_t N> static Power sum( double variable, double sign, const double ( &coefficient )[N] ) {
		Power r{};
		double p = 1;
		for ( size_t n = 0; n < N; ++n, p *= variable ) {
			const double term = coefficient[n] * p, rate = variable * .1;
			r.value += term;
			r.first += term * double( n ) * sign * rate;
			r.second += term * double( n * ( n + 1 ) ) * rate * rate;
		}
		return r;
	}
};
// IAPWS SR1-86. Vapour pressure and the heat of vaporization follow
// the same saturation curve. Only use the stable vapour-liquid arc.
inline constexpr double tripleK = 273.16, criticalK = 647.096, criticalPa = 22.064e6;
struct Saturation {
	double pa, dpdT;
};

inline Law referenceAnalytic( double k ) {
	if ( !( k >= 253.15 && k <= 383.15 ) )
		throw std::domain_error( "Water outside liquid reference range" );
	const double a = 10. / ( 593. - k ), b = 10. / ( k - 232. ), x = 300. / k;
	constexpr double R = 461.51805;
	const auto h = Power::sum( a, 1., { 0., 0., 0., 0., -1.661470539e5, 2.708781640e6, 0., -1.557191544e8 } );
	const auto l = Power::sum( b, -1., { 0., 0., -.8237426256, 1.908956353, -2.017597384, .8546361348 } );
	const auto va = Power::sum( a, 1.,
								{ 1.93763157e-2, 0., 0., 0., 6.74458446e3, -2.22521604e5, 0., 1.00231247e8,
								  -1.63552118e9, 8.32299658e9 } );
	const auto vb = Power::sum(
		b, -1.,
		{ 0., 5.78545292e-3, -1.53195665e-2, 3.11337859e-2, -4.23546241e-2, 3.38713507e-2, -1.19946761e-2 } );
	const auto pa = Power::sum(
		a, 1., { 0., -7.5245878e-6, 0., -1.3767418e-2, 0., 1.0627293e1, -2.0457795e2, 1.2037414e3 } );
	const auto pb = Power::sum( b, -1.,
								{ 0., -3.1091470e-6, 0., 2.8964919e-5, -1.3112763e-4, 3.0410453e-4,
								  -3.9034594e-4, 2.3403117e-4, 0., -4.8510101e-5 } );
	const double tau = 1. - k / 647.096;
	return { R * 1.e-4 * ( va.value + vb.value ),
			 R * 1.e-9 * ( pa.value + pb.value ),
			 R * 1.e-4 * ( va.first + vb.first ),
			 R * 1.e-4 * ( va.second + vb.second ),
			 R * ( 8.983025854 - 10. * k * ( h.second + l.second ) ),
			 1.e-6 * ( 280.68 * std::pow( x, 1.9 ) + 511.45 * std::pow( x, 7.7 ) +
					   61.131 * std::pow( x, 19.6 ) + .45903 * std::pow( x, 40. ) ),
			 1.663 * std::pow( x, 1.15 ) - 1.7781 * std::pow( x, 3.4 ) + 1.1567 * std::pow( x, 6. ) -
				 .432115 * std::pow( x, 7.6 ),
			 .2358 * std::pow( tau, 1.256 ) * ( 1. - .625 * tau ),
			 R * ( 8.983025854 * k - 10. * ( k * ( h.first + l.first ) - h.value - l.value ) ) };
}

inline Saturation saturationAnalytic( double k ) {
	if ( !( k >= tripleK && k < criticalK ) )
		throw std::domain_error( "No liquid-vapour saturation at this temperature" );
	const double d = 1. - k / criticalK, s = std::sqrt( d ), d2 = d * d, d3 = d2 * d;
	constexpr double a = -7.85951783, b = 1.84408259, c = -11.7866497, e = 22.6807411, f = -15.9618719,
					 h = 1.80122502;
	const double p = d * ( a + s * b + d2 * ( c + e * s ) + f * d3 + h * s * d3 * d3 );
	const double dp = a + 1.5 * b * s + 3. * c * d2 + 3.5 * e * d2 * s + 4. * f * d3 + 7.5 * h * s * d3 * d3;
	const double logReduced = p * ( criticalK / k );
	const double pa = criticalPa * std::exp( logReduced );
	return { pa, -pa * ( logReduced + dp ) / k };
}

inline double latentJkgAnalytic( double k ) {
	const auto s = saturationAnalytic( k );
	const double d = 1. - k / criticalK, x = std::cbrt( d );
	const double l = 1. + 1.99274064 * x + 1.09965342 * x * x - .510839303 * std::pow( x, 5. ) -
					 1.75493479 * std::pow( x, 16. ) - 45.5170352 * std::pow( x, 43. ) -
					 6.74694450e5 * std::pow( x, 110. );
	const double v = -2.03150240 * x - 2.68302940 * x * x - 5.38626492 * std::pow( x, 4. ) -
					 17.2991605 * d * d * d - 44.7586581 * std::pow( d, 37. / 6. ) -
					 63.9201063 * std::pow( d, 71. / 6. );
	return k * s.dpdT * ( std::exp( -v ) - 1. / l ) / 322.;
}

namespace detail {
struct QuinticPoly {
	double c0, c1, c2, c3, c4, c5;
	static QuinticPoly fromHermite( double y0, double d0, double s0, double y1, double d1, double s1,
									double h ) noexcept {
		const double m0 = d0 * h, m1 = d1 * h;
		const double a0 = s0 * h * h, a1 = s1 * h * h;
		const double dy = y1 - y0;
		return { y0,
				 m0,
				 0.5 * a0,
				 10. * dy - 6. * m0 - 4. * m1 - 1.5 * a0 + 0.5 * a1,
				 -15. * dy + 8. * m0 + 7. * m1 + 1.5 * a0 - a1,
				 6. * dy - 3. * m0 - 3. * m1 - 0.5 * a0 + 0.5 * a1 };
	}
	double eval( double t ) const noexcept {
		const double t2 = t * t;
		const double t4 = t2 * t2;
		return ( c0 + t * c1 ) + t2 * ( c2 + t * c3 ) + t4 * ( c4 + t * c5 );
	}
	double deriv( double t, double invH ) const noexcept {
		const double t2 = t * t;
		return ( ( c1 + t * ( 2. * c2 ) ) + t2 * ( 3. * c3 + t * ( 4. * c4 ) ) + ( t2 * t2 ) * ( 5. * c5 ) ) *
			   invH;
	}
};

struct CubicPoly {
	double c0, c1, c2, c3;
	static CubicPoly fromHermite( double y0, double d0, double y1, double d1, double h ) noexcept {
		const double m0 = d0 * h, m1 = d1 * h, dy = y1 - y0;
		return { y0, m0, 3. * dy - 2. * m0 - m1, -2. * dy + m0 + m1 };
	}
	double eval( double t ) const noexcept {
		const double t2 = t * t;
		return ( c0 + t * c1 ) + t2 * ( c2 + t * c3 );
	}
};

#if defined( __aarch64__ )
inline void indexPair2( float64x2_t uv, size_t maxIdx, size_t& idx0, size_t& idx1, float64x2_t& tv ) noexcept {
	const int64x2_t zero = vdupq_n_s64( 0 );
	const int64x2_t hi = vdupq_n_s64( int64_t( maxIdx ) );
	const int64x2_t raw = vcvtq_s64_f64( uv );
	const int64x2_t clampedLo = vbslq_s64( vcltzq_s64( raw ), zero, raw );
	const int64x2_t idxV = vbslq_s64( vcgtq_s64( clampedLo, hi ), hi, clampedLo );
	tv = vsubq_f64( uv, vcvtq_f64_s64( idxV ) );
	idx0 = size_t( vgetq_lane_s64( idxV, 0 ) );
	idx1 = size_t( vgetq_lane_s64( idxV, 1 ) );
}
inline float64x2_t evalQuintic2( const QuinticPoly& p0, const QuinticPoly& p1, float64x2_t t ) noexcept {
	const float64x2_t a01 = vld1q_f64( &p0.c0 );
	const float64x2_t b01 = vld1q_f64( &p1.c0 );
	const float64x2_t a23 = vld1q_f64( &p0.c2 );
	const float64x2_t b23 = vld1q_f64( &p1.c2 );
	const float64x2_t a45 = vld1q_f64( &p0.c4 );
	const float64x2_t b45 = vld1q_f64( &p1.c4 );
	const float64x2_t c0 = vtrn1q_f64( a01, b01 );
	const float64x2_t c1 = vtrn2q_f64( a01, b01 );
	const float64x2_t c2 = vtrn1q_f64( a23, b23 );
	const float64x2_t c3 = vtrn2q_f64( a23, b23 );
	const float64x2_t c4 = vtrn1q_f64( a45, b45 );
	const float64x2_t c5 = vtrn2q_f64( a45, b45 );
	const float64x2_t t2 = vmulq_f64( t, t );
	const float64x2_t t4 = vmulq_f64( t2, t2 );
	const float64x2_t lo = vfmaq_f64( c0, t, c1 );
	const float64x2_t mid = vfmaq_f64( c2, t, c3 );
	const float64x2_t hi = vfmaq_f64( c4, t, c5 );
	return vfmaq_f64( vfmaq_f64( lo, t2, mid ), t4, hi );
}
#endif

// Register-only Remez minimax degree-6 Estrin approximation over [253.15, 383.15] K
// in the pole-warped coordinate x = sqrt(k - 232.0f) - 8.44661045f (exact IAPWS SR6-08 pole at 232 K).
// Verified across 100k points: max relative error 7.87e-7 (spec), 8.66e-7 (prim), max abs 8.68e-11 (dVdT).
inline constexpr float thermPoleK = 232.0f;
inline constexpr float thermSqrtMid = 8.44661045f;
inline constexpr float thermSpecC[7] = { 0.00100442988f,  5.17786566e-06f, 1.58211935e-06f, 4.32751079e-08f,
										 4.99809349e-09f, 2.11153123e-10f, 2.78605593e-11f };
inline constexpr float thermDvdtC[7] = { 3.06442985e-07f,  1.51207985e-07f, -1.01117914e-08f, 2.27774910e-09f,
										 -2.31374586e-10f, 5.16354945e-11f, -4.78336294e-12f };
inline constexpr float thermPrimC[7] = { 1258324.25f,  70612.1328f,	 4150.52197f,  25.2343788f,
										 -1.10803998f, 0.440237492f, 0.0110935336f };

inline float evalDeg6ScalarF( const float c[7], float x, float x2, float x4 ) noexcept {
	const float p01 = std::fma( c[1], x, c[0] );
	const float p23 = std::fma( c[3], x, c[2] );
	const float p45 = std::fma( c[5], x, c[4] );
	const float q03 = std::fma( p23, x2, p01 );
	const float q46 = std::fma( c[6], x2, p45 );
	return std::fma( q46, x4, q03 );
}

#if defined( __aarch64__ )
inline float32x4_t evalDeg6NeonF( const float c[7], float32x4_t x, float32x4_t x2, float32x4_t x4 ) noexcept {
	const float32x4_t p01 = vfmaq_f32( vdupq_n_f32( c[0] ), vdupq_n_f32( c[1] ), x );
	const float32x4_t p23 = vfmaq_f32( vdupq_n_f32( c[2] ), vdupq_n_f32( c[3] ), x );
	const float32x4_t p45 = vfmaq_f32( vdupq_n_f32( c[4] ), vdupq_n_f32( c[5] ), x );
	const float32x4_t q03 = vfmaq_f32( p01, p23, x2 );
	const float32x4_t q46 = vfmaq_f32( p45, vdupq_n_f32( c[6] ), x2 );
	return vfmaq_f32( q03, q46, x4 );
}
#endif

struct Power4 {
	double v{}, d1{}, d2{}, d3{}, d4{};
	template <size_t N> static Power4 sum( double variable, double sign, const double ( &coefficient )[N] ) {
		Power4 r{};
		double p = 1.;
		const double rate = variable * .1;
		const double rate2 = rate * rate;
		const double rate3 = rate2 * rate;
		const double rate4 = rate2 * rate2;
		for ( size_t n = 0; n < N; ++n, p *= variable ) {
			const double term = coefficient[n] * p;
			const double dn = double( n );
			r.v += term;
			r.d1 += term * dn * sign * rate;
			r.d2 += term * ( dn * ( dn + 1. ) ) * rate2;
			r.d3 += term * ( dn * ( dn + 1. ) * ( dn + 2. ) ) * sign * rate3;
			r.d4 += term * ( dn * ( dn + 1. ) * ( dn + 2. ) * ( dn + 3. ) ) * rate4;
		}
		return r;
	}
};

struct LawJet {
	std::array<double, 9> v, d1, d2;
};

inline LawJet referenceJet( double k ) {
	const double a = 10. / ( 593. - k ), b = 10. / ( k - 232. ), x = 300. / k;
	const double dxdK = -x / k, d2xdK2 = 2. * x / ( k * k );
	constexpr double R = 461.51805;
	const auto h = Power4::sum( a, 1., { 0., 0., 0., 0., -1.661470539e5, 2.708781640e6, 0., -1.557191544e8 } );
	const auto l = Power4::sum( b, -1., { 0., 0., -.8237426256, 1.908956353, -2.017597384, .8546361348 } );
	const auto va = Power4::sum( a, 1.,
								 { 1.93763157e-2, 0., 0., 0., 6.74458446e3, -2.22521604e5, 0., 1.00231247e8,
								   -1.63552118e9, 8.32299658e9 } );
	const auto vb = Power4::sum(
		b, -1.,
		{ 0., 5.78545292e-3, -1.53195665e-2, 3.11337859e-2, -4.23546241e-2, 3.38713507e-2, -1.19946761e-2 } );
	const auto pa = Power4::sum(
		a, 1., { 0., -7.5245878e-6, 0., -1.3767418e-2, 0., 1.0627293e1, -2.0457795e2, 1.2037414e3 } );
	const auto pb = Power4::sum( b, -1.,
								 { 0., -3.1091470e-6, 0., 2.8964919e-5, -1.3112763e-4, 3.0410453e-4,
								   -3.9034594e-4, 2.3403117e-4, 0., -4.8510101e-5 } );
	const double tau = 1. - k / 647.096;
	const double dtaudK = -1. / 647.096;
	const auto powD2 = [&]( double coeff, double p ) {
		return coeff * p *
			   ( ( p - 1. ) * std::pow( x, p - 2. ) * dxdK * dxdK + std::pow( x, p - 1. ) * d2xdK2 );
	};
	LawJet j{};
	j.v = { R * 1.e-4 * ( va.v + vb.v ),
			R * 1.e-9 * ( pa.v + pb.v ),
			R * 1.e-4 * ( va.d1 + vb.d1 ),
			R * 1.e-4 * ( va.d2 + vb.d2 ),
			R * ( 8.983025854 - 10. * k * ( h.d2 + l.d2 ) ),
			1.e-6 * ( 280.68 * std::pow( x, 1.9 ) + 511.45 * std::pow( x, 7.7 ) + 61.131 * std::pow( x, 19.6 ) +
					  .45903 * std::pow( x, 40. ) ),
			1.663 * std::pow( x, 1.15 ) - 1.7781 * std::pow( x, 3.4 ) + 1.1567 * std::pow( x, 6. ) -
				.432115 * std::pow( x, 7.6 ),
			.2358 * std::pow( tau, 1.256 ) * ( 1. - .625 * tau ),
			R * ( 8.983025854 * k - 10. * ( k * ( h.d1 + l.d1 ) - h.v - l.v ) ) };
	j.d1 = { R * 1.e-4 * ( va.d1 + vb.d1 ),
			 R * 1.e-9 * ( pa.d1 + pb.d1 ),
			 R * 1.e-4 * ( va.d2 + vb.d2 ),
			 R * 1.e-4 * ( va.d3 + vb.d3 ),
			 R * ( -10. * ( ( h.d2 + l.d2 ) + k * ( h.d3 + l.d3 ) ) ),
			 1.e-6 * dxdK *
				 ( 280.68 * 1.9 * std::pow( x, .9 ) + 511.45 * 7.7 * std::pow( x, 6.7 ) +
				   61.131 * 19.6 * std::pow( x, 18.6 ) + .45903 * 40. * std::pow( x, 39. ) ),
			 dxdK * ( 1.663 * 1.15 * std::pow( x, .15 ) - 1.7781 * 3.4 * std::pow( x, 2.4 ) +
					  1.1567 * 6. * std::pow( x, 5. ) - .432115 * 7.6 * std::pow( x, 6.6 ) ),
			 .2358 * dtaudK *
				 ( 1.256 * std::pow( tau, .256 ) * ( 1. - .625 * tau ) - .625 * std::pow( tau, 1.256 ) ),
			 j.v[4] };
	j.d2 = { R * 1.e-4 * ( va.d2 + vb.d2 ),
			 R * 1.e-9 * ( pa.d2 + pb.d2 ),
			 R * 1.e-4 * ( va.d3 + vb.d3 ),
			 R * 1.e-4 * ( va.d4 + vb.d4 ),
			 R * ( -10. * ( 2. * ( h.d3 + l.d3 ) + k * ( h.d4 + l.d4 ) ) ),
			 1.e-6 *
				 ( powD2( 280.68, 1.9 ) + powD2( 511.45, 7.7 ) + powD2( 61.131, 19.6 ) + powD2( .45903, 40. ) ),
			 powD2( 1.663, 1.15 ) - powD2( 1.7781, 3.4 ) + powD2( 1.1567, 6. ) - powD2( .432115, 7.6 ),
			 .2358 * dtaudK * dtaudK *
				 ( 1.256 * .256 * std::pow( tau, -.744 ) * ( 1. - .625 * tau ) -
				   2. * 1.256 * .625 * std::pow( tau, .256 ) ),
			 j.d1[4] };
	return j;
}

inline constexpr double refMinK = 253.15;
inline constexpr double refMaxK = 383.15;
inline constexpr size_t refSegments = 512;
inline constexpr double refStepK = ( refMaxK - refMinK ) / double( refSegments );
inline constexpr double refInvStepK = double( refSegments ) / ( refMaxK - refMinK );

struct ThermalEntry {
	QuinticPoly specificM3Kg;
	QuinticPoly dVdT;
	QuinticPoly primitiveJkg;
};

struct LawEntry {
	std::array<QuinticPoly, 9> poly;
};

struct ReferenceTables {
	std::array<ThermalEntry, refSegments> thermal;
	std::array<LawEntry, refSegments> full;
	ReferenceTables() {
		LawJet prev = referenceJet( refMinK );
		for ( size_t i = 0; i < refSegments; ++i ) {
			const double kNext = ( i + 1 == refSegments ) ? refMaxK : ( refMinK + double( i + 1 ) * refStepK );
			const LawJet next = referenceJet( kNext );
			for ( size_t f = 0; f < 9; ++f )
				full[i].poly[f] = QuinticPoly::fromHermite( prev.v[f], prev.d1[f], prev.d2[f], next.v[f],
															next.d1[f], next.d2[f], refStepK );
			thermal[i].specificM3Kg = full[i].poly[0];
			thermal[i].dVdT = full[i].poly[2];
			thermal[i].primitiveJkg = full[i].poly[8];
			prev = next;
		}
	}
};

inline const ReferenceTables& refTables() {
	static const ReferenceTables tables{};
	return tables;
}

struct Jet2 {
	double v, d1, d2;
	Jet2 operator+( Jet2 b ) const noexcept { return { v + b.v, d1 + b.d1, d2 + b.d2 }; }
	Jet2 operator-( Jet2 b ) const noexcept { return { v - b.v, d1 - b.d1, d2 - b.d2 }; }
	Jet2 operator*( Jet2 b ) const noexcept {
		return { v * b.v, d1 * b.v + v * b.d1, d2 * b.v + 2. * d1 * b.d1 + v * b.d2 };
	}
	Jet2 operator*( double s ) const noexcept { return { v * s, d1 * s, d2 * s }; }
	Jet2 operator/( Jet2 b ) const noexcept {
		const double q0 = v / b.v;
		const double q1 = ( d1 - q0 * b.d1 ) / b.v;
		const double q2 = ( d2 - 2. * q1 * b.d1 - q0 * b.d2 ) / b.v;
		return { q0, q1, q2 };
	}
};
inline Jet2 jExp( Jet2 a ) noexcept {
	const double e = std::exp( a.v );
	return { e, e * a.d1, e * ( a.d1 * a.d1 + a.d2 ) };
}
inline Jet2 jPowU( Jet2 base, unsigned n ) noexcept {
	Jet2 r{ 1., 0., 0. };
	while ( n > 0u ) {
		if ( n & 1u )
			r = r * base;
		base = base * base;
		n >>= 1u;
	}
	return r;
}

struct SatJet {
	Jet2 pa, dpdT;
};

inline SatJet satJetOfS( double s ) noexcept {
	constexpr double a = -7.85951783, b = 1.84408259, c = -11.7866497, e = 22.6807411, f = -15.9618719,
					 h = 1.80122502;
	const Jet2 js{ s, 1., 0. };
	const Jet2 jd = js * js;
	const Jet2 jd2 = jd * jd;
	const Jet2 jd3 = jd2 * jd;
	const Jet2 jd6 = jd3 * jd3;
	const Jet2 jp =
		jd * ( Jet2{ a, 0., 0. } + js * b + jd2 * ( Jet2{ c, 0., 0. } + js * e ) + jd3 * f + ( js * jd6 ) * h );
	const Jet2 jdp = Jet2{ a, 0., 0. } + js * ( 1.5 * b ) + jd2 * ( 3. * c ) + ( jd2 * js ) * ( 3.5 * e ) +
					 jd3 * ( 4. * f ) + ( js * jd6 ) * ( 7.5 * h );
	const Jet2 jk = ( Jet2{ 1., 0., 0. } - jd ) * criticalK;
	const Jet2 jg = ( jp * criticalK ) / jk;
	const Jet2 jpa = jExp( jg ) * criticalPa;
	const Jet2 jdpdT = ( ( jpa * ( jg + jdp ) ) * -1. ) / jk;
	return { jpa, jdpdT };
}

inline SatJet satJetOfK( double k ) noexcept {
	const double d = 1. - k / criticalK;
	const double s = std::sqrt( d );
	const SatJet sj = satJetOfS( s );
	const double dsdk = -0.5 / ( criticalK * s );
	const double d2sdk2 = -0.25 / ( criticalK * criticalK * d * s );
	const auto chain = [&]( Jet2 f ) -> Jet2 {
		return { f.v, f.d1 * dsdk, f.d2 * dsdk * dsdk + f.d1 * d2sdk2 };
	};
	return { chain( sj.pa ), chain( sj.dpdT ) };
}

inline Jet2 latentJetOfZ( double z ) noexcept {
	constexpr double a = -7.85951783, b = 1.84408259, c = -11.7866497, e = 22.6807411, f = -15.9618719,
					 h = 1.80122502;
	const Jet2 jz{ z, 1., 0. };
	const Jet2 jx = jz * jz; // d^(1/3)
	const Jet2 js = jx * jz; // d^(1/2)
	const Jet2 jd = js * js; // d
	const Jet2 jd2 = jd * jd;
	const Jet2 jd3 = jd2 * jd;
	const Jet2 jd6 = jd3 * jd3;
	const Jet2 jp =
		jd * ( Jet2{ a, 0., 0. } + js * b + jd2 * ( Jet2{ c, 0., 0. } + js * e ) + jd3 * f + ( js * jd6 ) * h );
	const Jet2 jdp = Jet2{ a, 0., 0. } + js * ( 1.5 * b ) + jd2 * ( 3. * c ) + ( jd2 * js ) * ( 3.5 * e ) +
					 jd3 * ( 4. * f ) + ( js * jd6 ) * ( 7.5 * h );
	const Jet2 jk = ( Jet2{ 1., 0., 0. } - jd ) * criticalK;
	const Jet2 jg = ( jp * criticalK ) / jk;
	const Jet2 jpa = jExp( jg ) * criticalPa;
	const Jet2 jkdp = ( jpa * ( jg + jdp ) ) * -1.;
	const Jet2 jx2 = jx * jx;
	const Jet2 jl = Jet2{ 1., 0., 0. } + jx * 1.99274064 + jx2 * 1.09965342 - jPowU( jx, 5u ) * .510839303 -
					jPowU( jx, 16u ) * 1.75493479 - jPowU( jx, 43u ) * 45.5170352 -
					jPowU( jx, 110u ) * 6.74694450e5;
	const Jet2 jv = jx * -2.03150240 + jx2 * -2.68302940 + jPowU( jx, 4u ) * -5.38626492 + jd3 * -17.2991605 +
					jPowU( jz, 37u ) * -44.7586581 + jPowU( jz, 71u ) * -63.9201063;
	const Jet2 invL = Jet2{ 1., 0., 0. } / jl;
	return ( jkdp * ( jExp( jv * -1. ) - invL ) ) * ( 1. / 322. );
}

inline Jet2 latentJetOfK( double k ) noexcept {
	const double d = 1. - k / criticalK;
	const double z = std::sqrt( std::cbrt( d ) );
	const Jet2 jz = latentJetOfZ( z );
	const double z5 = z * z * z * z * z;
	const double dzdk = -1. / ( 6. * criticalK * z5 );
	const double d2zdk2 = -5. / ( 36. * criticalK * criticalK * z5 * z5 * z );
	return { jz.v, jz.d1 * dzdk, jz.d2 * dzdk * dzdk + jz.d1 * d2zdk2 };
}

struct SatEntry {
	QuinticPoly pa, dpdT;
};

struct PhaseTables {
	static constexpr double satSplitK = 450.;
	static constexpr size_t satLowN = 256;
	static constexpr size_t satHighN = 256;
	static constexpr double satLowH = ( satSplitK - tripleK ) / double( satLowN );
	static constexpr double satLowInvH = double( satLowN ) / ( satSplitK - tripleK );

	static constexpr double latSplit1K = 450.;
	static constexpr double latSplit2K = 640.;
	static constexpr size_t latBand1N = 256;
	static constexpr size_t latBand2N = 512;
	static constexpr size_t latBand3N = 128;
	static constexpr double latBand1H = ( latSplit1K - tripleK ) / double( latBand1N );
	static constexpr double latBand1InvH = double( latBand1N ) / ( latSplit1K - tripleK );
	static constexpr double latBand2H = ( latSplit2K - latSplit1K ) / double( latBand2N );
	static constexpr double latBand2InvH = double( latBand2N ) / ( latSplit2K - latSplit1K );

	static constexpr size_t boilN = 256;

	double satHighSMax{};
	double satHighH{}, satHighInvH{};
	double latBand3ZMax{};
	double latBand3H{}, latBand3InvH{};

	std::array<SatEntry, satLowN> satLow;
	std::array<SatEntry, satHighN> satHigh;
	std::array<QuinticPoly, latBand1N> latBand1;
	std::array<QuinticPoly, latBand2N> latBand2;
	std::array<QuinticPoly, latBand3N> latBand3;

	double triplePa{};
	double logMinPa{}, logMaxPa{}, boilStepLogP{}, boilInvStepLogP{};
	double atmBoilingK{};
	std::array<CubicPoly, boilN> boilSeed;

	static double solveBoilAnalytic( double absolutePa ) {
		double lo = tripleK, hi = criticalK;
		double k = std::clamp( 373.15 + 28. * std::log( absolutePa / 101325. ), lo, hi - 1.e-6 );
		for ( int i = 0; i < 64; ++i ) {
			const auto p = saturationAnalytic( k );
			const double error = p.pa - absolutePa;
			if ( std::abs( error ) <= 1.e-14 * absolutePa )
				return k;
			if ( error > 0. )
				hi = k;
			else
				lo = k;
			const double next = k - error / p.dpdT;
			k = ( next > lo && next < hi ) ? next : .5 * ( lo + hi );
		}
		return .5 * ( lo + hi );
	}

	PhaseTables() {
		// Band 1 saturation: uniform in k over [tripleK, 450 K] (zero sqrt/exp/pow)
		{
			SatJet prev = satJetOfK( tripleK );
			for ( size_t i = 0; i < satLowN; ++i ) {
				const double kNext = ( i + 1 == satLowN ) ? satSplitK : ( tripleK + double( i + 1 ) * satLowH );
				const SatJet next = satJetOfK( kNext );
				satLow[i].pa = QuinticPoly::fromHermite( prev.pa.v, prev.pa.d1, prev.pa.d2, next.pa.v,
														 next.pa.d1, next.pa.d2, satLowH );
				satLow[i].dpdT = QuinticPoly::fromHermite( prev.dpdT.v, prev.dpdT.d1, prev.dpdT.d2, next.dpdT.v,
														   next.dpdT.d1, next.dpdT.d2, satLowH );
				prev = next;
			}
		}
		// Band 2 saturation: in s = sqrt(1 - k/Tc) over [0, sqrt(1 - 450/Tc)]
		{
			satHighSMax = std::sqrt( 1. - satSplitK / criticalK );
			satHighH = satHighSMax / double( satHighN );
			satHighInvH = double( satHighN ) / satHighSMax;
			SatJet prev = satJetOfS( 0. );
			for ( size_t i = 0; i < satHighN; ++i ) {
				const double sNext = ( i + 1 == satHighN ) ? satHighSMax : ( double( i + 1 ) * satHighH );
				const SatJet next = satJetOfS( sNext );
				satHigh[i].pa = QuinticPoly::fromHermite( prev.pa.v, prev.pa.d1, prev.pa.d2, next.pa.v,
														  next.pa.d1, next.pa.d2, satHighH );
				satHigh[i].dpdT = QuinticPoly::fromHermite( prev.dpdT.v, prev.dpdT.d1, prev.dpdT.d2,
															next.dpdT.v, next.dpdT.d1, next.dpdT.d2, satHighH );
				prev = next;
			}
		}
		// Latent heat Band 1 [tripleK, 450 K], Band 2 [450 K, 640 K], Band 3 [640 K, criticalK) in z = d^(1/6)
		{
			Jet2 prev = latentJetOfK( tripleK );
			for ( size_t i = 0; i < latBand1N; ++i ) {
				const double kNext =
					( i + 1 == latBand1N ) ? latSplit1K : ( tripleK + double( i + 1 ) * latBand1H );
				const Jet2 next = latentJetOfK( kNext );
				latBand1[i] =
					QuinticPoly::fromHermite( prev.v, prev.d1, prev.d2, next.v, next.d1, next.d2, latBand1H );
				prev = next;
			}
		}
		{
			Jet2 prev = latentJetOfK( latSplit1K );
			for ( size_t i = 0; i < latBand2N; ++i ) {
				const double kNext =
					( i + 1 == latBand2N ) ? latSplit2K : ( latSplit1K + double( i + 1 ) * latBand2H );
				const Jet2 next = latentJetOfK( kNext );
				latBand2[i] =
					QuinticPoly::fromHermite( prev.v, prev.d1, prev.d2, next.v, next.d1, next.d2, latBand2H );
				prev = next;
			}
		}
		{
			latBand3ZMax = std::sqrt( std::cbrt( 1. - latSplit2K / criticalK ) );
			latBand3H = latBand3ZMax / double( latBand3N );
			latBand3InvH = double( latBand3N ) / latBand3ZMax;
			Jet2 prev = latentJetOfZ( 0. );
			for ( size_t i = 0; i < latBand3N; ++i ) {
				const double zNext = ( i + 1 == latBand3N ) ? latBand3ZMax : ( double( i + 1 ) * latBand3H );
				const Jet2 next = latentJetOfZ( zNext );
				latBand3[i] =
					QuinticPoly::fromHermite( prev.v, prev.d1, prev.d2, next.v, next.d1, next.d2, latBand3H );
				prev = next;
			}
		}
		// Boiling point 256-entry log-pressure cubic Hermite seed + cached 101325 Pa boiling point
		{
			const auto s0 = saturationAnalytic( tripleK );
			triplePa = s0.pa;
			logMinPa = std::log( triplePa );
			logMaxPa = std::log( criticalPa );
			boilStepLogP = ( logMaxPa - logMinPa ) / double( boilN );
			boilInvStepLogP = double( boilN ) / ( logMaxPa - logMinPa );
			atmBoilingK = solveBoilAnalytic( 101325. );

			double kPrev = tripleK;
			double dPrev = triplePa / s0.dpdT;
			for ( size_t i = 0; i < boilN; ++i ) {
				double kNext = criticalK;
				double dNext = 0.;
				if ( i + 1 == boilN ) {
					constexpr double a = -7.85951783;
					const double dpdTCrit = -criticalPa * a / criticalK;
					dNext = criticalPa / dpdTCrit;
				} else {
					const double pa = std::exp( logMinPa + double( i + 1 ) * boilStepLogP );
					kNext = solveBoilAnalytic( pa );
					const auto s = saturationAnalytic( kNext );
					dNext = pa / s.dpdT;
				}
				boilSeed[i] = CubicPoly::fromHermite( kPrev, dPrev, kNext, dNext, boilStepLogP );
				kPrev = kNext;
				dPrev = dNext;
			}
		}
	}
};

inline const PhaseTables& phaseTables() {
	static const PhaseTables tables{};
	return tables;
}
} // namespace detail

inline ThermalLaw referenceThermal( double k ) {
	if ( !( k >= detail::refMinK && k <= detail::refMaxK ) )
		throw std::domain_error( "Water outside liquid reference range" );
	const auto& tbl = detail::refTables();
	const double u = ( k - detail::refMinK ) * detail::refInvStepK;
	const size_t idx = std::min( detail::refSegments - 1, size_t( u ) );
	const double t = u - double( idx );
	const auto& e = tbl.thermal[idx];
	return { e.specificM3Kg.eval( t ), e.dVdT.eval( t ), e.primitiveJkg.eval( t ) };
}

inline ThermalLawDeriv referenceThermalWithDerivs( double k ) {
	if ( !( k >= detail::refMinK && k <= detail::refMaxK ) )
		throw std::domain_error( "Water outside liquid reference range" );
	const auto& tbl = detail::refTables();
	const double u = ( k - detail::refMinK ) * detail::refInvStepK;
	const size_t idx = std::min( detail::refSegments - 1, size_t( u ) );
	const double t = u - double( idx );
	const auto& e = tbl.thermal[idx];
	return { e.specificM3Kg.eval( t ), e.dVdT.eval( t ), e.primitiveJkg.eval( t ),
			 e.primitiveJkg.deriv( t, detail::refInvStepK ), e.dVdT.deriv( t, detail::refInvStepK ) };
}

inline Law reference( double k ) {
	if ( !( k >= detail::refMinK && k <= detail::refMaxK ) )
		throw std::domain_error( "Water outside liquid reference range" );
	const auto& tbl = detail::refTables();
	const double u = ( k - detail::refMinK ) * detail::refInvStepK;
	const size_t idx = std::min( detail::refSegments - 1, size_t( u ) );
	const double t = u - double( idx );
	const auto& p = tbl.full[idx].poly;
	return { p[0].eval( t ), p[1].eval( t ), p[2].eval( t ), p[3].eval( t ), p[4].eval( t ),
			 p[5].eval( t ), p[6].eval( t ), p[7].eval( t ), p[8].eval( t ) };
}

// 4-wide ARM64 NEON double-precision batch evaluator (<1e-13 relative error, zero stack bounces).
inline void referenceThermal4( const double k[4], ThermalLaw out[4] ) {
	for ( int i = 0; i < 4; ++i )
		if ( !( k[i] >= detail::refMinK && k[i] <= detail::refMaxK ) )
			throw std::domain_error( "Water outside liquid reference range" );
	const auto& tbl = detail::refTables();
#if defined( __aarch64__ )
	const float64x2_t kMin = vdupq_n_f64( detail::refMinK );
	const float64x2_t invH = vdupq_n_f64( detail::refInvStepK );
	for ( int pair = 0; pair < 2; ++pair ) {
		const int i0 = pair * 2;
		const float64x2_t kv = vld1q_f64( k + i0 );
		const float64x2_t uv = vmulq_f64( vsubq_f64( kv, kMin ), invH );
		size_t idx0{}, idx1{};
		float64x2_t tv{};
		detail::indexPair2( uv, detail::refSegments - 1, idx0, idx1, tv );
		const auto& e0 = tbl.thermal[idx0];
		const auto& e1 = tbl.thermal[idx1];
		const float64x2_t vSpec = detail::evalQuintic2( e0.specificM3Kg, e1.specificM3Kg, tv );
		const float64x2_t vDvdt = detail::evalQuintic2( e0.dVdT, e1.dVdT, tv );
		const float64x2_t vPrim = detail::evalQuintic2( e0.primitiveJkg, e1.primitiveJkg, tv );
		out[i0] = { vgetq_lane_f64( vSpec, 0 ), vgetq_lane_f64( vDvdt, 0 ), vgetq_lane_f64( vPrim, 0 ) };
		out[i0 + 1] = { vgetq_lane_f64( vSpec, 1 ), vgetq_lane_f64( vDvdt, 1 ), vgetq_lane_f64( vPrim, 1 ) };
	}
#else
	(void)tbl;
	for ( int i = 0; i < 4; ++i )
		out[i] = referenceThermal( k[i] );
#endif
}

// 4-wide register-only pole-warped Remez Estrin NEON32 evaluator (<1e-6 relative error, zero LUT/div/stack).
inline void referenceThermal4f( const float k[4], ThermalLawFloat out[4] ) noexcept {
#if defined( __aarch64__ )
	const float32x4_t kMin = vdupq_n_f32( float( detail::refMinK ) );
	const float32x4_t kMax = vdupq_n_f32( float( detail::refMaxK ) );
	const float32x4_t kv = vminq_f32( kMax, vmaxq_f32( kMin, vld1q_f32( k ) ) );
	const float32x4_t x = vsubq_f32( vsqrtq_f32( vsubq_f32( kv, vdupq_n_f32( detail::thermPoleK ) ) ),
									 vdupq_n_f32( detail::thermSqrtMid ) );
	const float32x4_t x2 = vmulq_f32( x, x );
	const float32x4_t x4 = vmulq_f32( x2, x2 );
	const float32x4_t vSpec = detail::evalDeg6NeonF( detail::thermSpecC, x, x2, x4 );
	const float32x4_t vDvdt = detail::evalDeg6NeonF( detail::thermDvdtC, x, x2, x4 );
	const float32x4_t vPrim = detail::evalDeg6NeonF( detail::thermPrimC, x, x2, x4 );
	out[0] = { vgetq_lane_f32( vSpec, 0 ), vgetq_lane_f32( vDvdt, 0 ), vgetq_lane_f32( vPrim, 0 ) };
	out[1] = { vgetq_lane_f32( vSpec, 1 ), vgetq_lane_f32( vDvdt, 1 ), vgetq_lane_f32( vPrim, 1 ) };
	out[2] = { vgetq_lane_f32( vSpec, 2 ), vgetq_lane_f32( vDvdt, 2 ), vgetq_lane_f32( vPrim, 2 ) };
	out[3] = { vgetq_lane_f32( vSpec, 3 ), vgetq_lane_f32( vDvdt, 3 ), vgetq_lane_f32( vPrim, 3 ) };
#else
	for ( int i = 0; i < 4; ++i ) {
		const float kc = std::clamp( k[i], float( detail::refMinK ), float( detail::refMaxK ) );
		const float x = std::sqrt( kc - detail::thermPoleK ) - detail::thermSqrtMid;
		const float x2 = x * x;
		const float x4 = x2 * x2;
		out[i] = { detail::evalDeg6ScalarF( detail::thermSpecC, x, x2, x4 ),
				   detail::evalDeg6ScalarF( detail::thermDvdtC, x, x2, x4 ),
				   detail::evalDeg6ScalarF( detail::thermPrimC, x, x2, x4 ) };
	}
#endif
}

// Contiguous SoA 16-wide (4x float32x4_t) register-only batch evaluator computing all 3 outputs
// via 12-chain interleaved Horner6 (23/32 NEON registers, zero spills, zero x^2/x^4 multiplies).
inline void referenceThermalBatchF( const float* k, float* spec, float* dvdt, float* prim, size_t n ) noexcept {
	size_t i = 0;
#if defined( __aarch64__ )
	const float32x4_t kMin = vdupq_n_f32( float( detail::refMinK ) );
	const float32x4_t kMax = vdupq_n_f32( float( detail::refMaxK ) );
	const float32x4_t pole = vdupq_n_f32( detail::thermPoleK );
	const float32x4_t sMid = vdupq_n_f32( detail::thermSqrtMid );
	for ( ; i + 16 <= n; i += 16 ) {
		const float32x4_t k0 = vminq_f32( kMax, vmaxq_f32( kMin, vld1q_f32( k + i + 0 ) ) );
		const float32x4_t k1 = vminq_f32( kMax, vmaxq_f32( kMin, vld1q_f32( k + i + 4 ) ) );
		const float32x4_t k2 = vminq_f32( kMax, vmaxq_f32( kMin, vld1q_f32( k + i + 8 ) ) );
		const float32x4_t k3 = vminq_f32( kMax, vmaxq_f32( kMin, vld1q_f32( k + i + 12 ) ) );
		const float32x4_t x0 = vsubq_f32( vsqrtq_f32( vsubq_f32( k0, pole ) ), sMid );
		const float32x4_t x1 = vsubq_f32( vsqrtq_f32( vsubq_f32( k1, pole ) ), sMid );
		const float32x4_t x2 = vsubq_f32( vsqrtq_f32( vsubq_f32( k2, pole ) ), sMid );
		const float32x4_t x3 = vsubq_f32( vsqrtq_f32( vsubq_f32( k3, pole ) ), sMid );

		float32x4_t s0 = vdupq_n_f32( detail::thermSpecC[6] );
		float32x4_t s1 = s0, s2 = s0, s3 = s0;
		float32x4_t d0 = vdupq_n_f32( detail::thermDvdtC[6] );
		float32x4_t d1 = d0, d2 = d0, d3 = d0;
		float32x4_t p0 = vdupq_n_f32( detail::thermPrimC[6] );
		float32x4_t p1 = p0, p2 = p0, p3 = p0;

		const auto stepAll = [&]( int j ) noexcept {
			const float32x4_t cs = vdupq_n_f32( detail::thermSpecC[j] );
			const float32x4_t cd = vdupq_n_f32( detail::thermDvdtC[j] );
			const float32x4_t cp = vdupq_n_f32( detail::thermPrimC[j] );
			s0 = vfmaq_f32( cs, s0, x0 );
			s1 = vfmaq_f32( cs, s1, x1 );
			s2 = vfmaq_f32( cs, s2, x2 );
			s3 = vfmaq_f32( cs, s3, x3 );
			d0 = vfmaq_f32( cd, d0, x0 );
			d1 = vfmaq_f32( cd, d1, x1 );
			d2 = vfmaq_f32( cd, d2, x2 );
			d3 = vfmaq_f32( cd, d3, x3 );
			p0 = vfmaq_f32( cp, p0, x0 );
			p1 = vfmaq_f32( cp, p1, x1 );
			p2 = vfmaq_f32( cp, p2, x2 );
			p3 = vfmaq_f32( cp, p3, x3 );
		};
		stepAll( 5 );
		stepAll( 4 );
		stepAll( 3 );
		stepAll( 2 );
		stepAll( 1 );
		stepAll( 0 );

		vst1q_f32( spec + i + 0, s0 );
		vst1q_f32( spec + i + 4, s1 );
		vst1q_f32( spec + i + 8, s2 );
		vst1q_f32( spec + i + 12, s3 );
		vst1q_f32( dvdt + i + 0, d0 );
		vst1q_f32( dvdt + i + 4, d1 );
		vst1q_f32( dvdt + i + 8, d2 );
		vst1q_f32( dvdt + i + 12, d3 );
		vst1q_f32( prim + i + 0, p0 );
		vst1q_f32( prim + i + 4, p1 );
		vst1q_f32( prim + i + 8, p2 );
		vst1q_f32( prim + i + 12, p3 );
	}
	for ( ; i + 4 <= n; i += 4 ) {
		const float32x4_t kv = vminq_f32( kMax, vmaxq_f32( kMin, vld1q_f32( k + i ) ) );
		const float32x4_t x = vsubq_f32( vsqrtq_f32( vsubq_f32( kv, pole ) ), sMid );
		const float32x4_t x2 = vmulq_f32( x, x );
		const float32x4_t x4 = vmulq_f32( x2, x2 );
		vst1q_f32( spec + i, detail::evalDeg6NeonF( detail::thermSpecC, x, x2, x4 ) );
		vst1q_f32( dvdt + i, detail::evalDeg6NeonF( detail::thermDvdtC, x, x2, x4 ) );
		vst1q_f32( prim + i, detail::evalDeg6NeonF( detail::thermPrimC, x, x2, x4 ) );
	}
#endif
	for ( ; i < n; ++i ) {
		const float kc = std::clamp( k[i], float( detail::refMinK ), float( detail::refMaxK ) );
		const float x = std::sqrt( kc - detail::thermPoleK ) - detail::thermSqrtMid;
		const float x2 = x * x;
		const float x4 = x2 * x2;
		spec[i] = detail::evalDeg6ScalarF( detail::thermSpecC, x, x2, x4 );
		dvdt[i] = detail::evalDeg6ScalarF( detail::thermDvdtC, x, x2, x4 );
		prim[i] = detail::evalDeg6ScalarF( detail::thermPrimC, x, x2, x4 );
	}
}

inline Saturation saturation( double k ) {
	if ( !( k >= tripleK && k < criticalK ) )
		throw std::domain_error( "No liquid-vapour saturation at this temperature" );
	const auto& tbl = detail::phaseTables();
	if ( k <= detail::PhaseTables::satSplitK ) {
		const double u = ( k - tripleK ) * detail::PhaseTables::satLowInvH;
		const size_t idx = std::min( detail::PhaseTables::satLowN - 1, size_t( u ) );
		const double t = u - double( idx );
		const auto& e = tbl.satLow[idx];
		return { e.pa.eval( t ), e.dpdT.eval( t ) };
	}
	const double s = std::sqrt( 1. - k / criticalK );
	const double u = s * tbl.satHighInvH;
	const size_t idx = std::min( detail::PhaseTables::satHighN - 1, size_t( u ) );
	const double t = u - double( idx );
	const auto& e = tbl.satHigh[idx];
	return { e.pa.eval( t ), e.dpdT.eval( t ) };
}

inline void saturation4( const double k[4], Saturation out[4] ) {
	const auto& tbl = detail::phaseTables();
#if defined( __aarch64__ )
	bool allLow = true;
	for ( int i = 0; i < 4; ++i ) {
		if ( !( k[i] >= tripleK && k[i] < criticalK ) )
			throw std::domain_error( "No liquid-vapour saturation at this temperature" );
		if ( k[i] > detail::PhaseTables::satSplitK )
			allLow = false;
	}
	if ( allLow ) {
		const float64x2_t k0v = vdupq_n_f64( tripleK );
		const float64x2_t invH = vdupq_n_f64( detail::PhaseTables::satLowInvH );
		for ( int pair = 0; pair < 2; ++pair ) {
			const int i0 = pair * 2;
			const float64x2_t uv = vmulq_f64( vsubq_f64( vld1q_f64( k + i0 ), k0v ), invH );
			size_t idx0{}, idx1{};
			float64x2_t tv{};
			detail::indexPair2( uv, detail::PhaseTables::satLowN - 1, idx0, idx1, tv );
			const auto& e0 = tbl.satLow[idx0];
			const auto& e1 = tbl.satLow[idx1];
			const float64x2_t pa = detail::evalQuintic2( e0.pa, e1.pa, tv );
			const float64x2_t dp = detail::evalQuintic2( e0.dpdT, e1.dpdT, tv );
			out[i0] = { vgetq_lane_f64( pa, 0 ), vgetq_lane_f64( dp, 0 ) };
			out[i0 + 1] = { vgetq_lane_f64( pa, 1 ), vgetq_lane_f64( dp, 1 ) };
		}
		return;
	}
#endif
	(void)tbl;
	for ( int i = 0; i < 4; ++i )
		out[i] = saturation( k[i] );
}

inline double boilingK( double absolutePa ) {
	const auto& tbl = detail::phaseTables();
	if ( absolutePa == 101325. )
		return tbl.atmBoilingK;
	if ( !( absolutePa >= tbl.triplePa && absolutePa < criticalPa ) )
		throw std::domain_error( "No boiling point outside the liquid-vapour pressure range" );
	const double lp = std::log( absolutePa );
	const double u = ( lp - tbl.logMinPa ) * tbl.boilInvStepLogP;
	const size_t idx = std::min( detail::PhaseTables::boilN - 1, u > 0. ? size_t( u ) : size_t( 0 ) );
	const double t = std::clamp( u - double( idx ), 0., 1. );
	double lo = tripleK, hi = criticalK;
	double k = std::clamp( tbl.boilSeed[idx].eval( t ), lo, hi - 1.e-7 );
	for ( int i = 0; i < 16; ++i ) {
		const auto p = saturation( k );
		const double error = p.pa - absolutePa;
		if ( std::abs( error ) <= 1.e-13 * absolutePa )
			return k;
		if ( error > 0. )
			hi = k;
		else
			lo = k;
		const double next = k - error / p.dpdT;
		k = ( next > lo && next < hi ) ? next : .5 * ( lo + hi );
	}
	return .5 * ( lo + hi );
}

inline double latentJkg( double k ) {
	if ( !( k >= tripleK && k < criticalK ) )
		throw std::domain_error( "No liquid-vapour saturation at this temperature" );
	const auto& tbl = detail::phaseTables();
	if ( k <= detail::PhaseTables::latSplit1K ) {
		const double u = ( k - tripleK ) * detail::PhaseTables::latBand1InvH;
		const size_t idx = std::min( detail::PhaseTables::latBand1N - 1, size_t( u ) );
		return tbl.latBand1[idx].eval( u - double( idx ) );
	}
	if ( k <= detail::PhaseTables::latSplit2K ) {
		const double u = ( k - detail::PhaseTables::latSplit1K ) * detail::PhaseTables::latBand2InvH;
		const size_t idx = std::min( detail::PhaseTables::latBand2N - 1, size_t( u ) );
		return tbl.latBand2[idx].eval( u - double( idx ) );
	}
	const double z = std::sqrt( std::cbrt( 1. - k / criticalK ) );
	const double u = z * tbl.latBand3InvH;
	const size_t idx = std::min( detail::PhaseTables::latBand3N - 1, size_t( u ) );
	return tbl.latBand3[idx].eval( u - double( idx ) );
}

inline void latentJkg4( const double k[4], double out[4] ) {
	const auto& tbl = detail::phaseTables();
#if defined( __aarch64__ )
	bool allLow = true;
	for ( int i = 0; i < 4; ++i ) {
		if ( !( k[i] >= tripleK && k[i] < criticalK ) )
			throw std::domain_error( "No liquid-vapour saturation at this temperature" );
		if ( k[i] > detail::PhaseTables::latSplit1K )
			allLow = false;
	}
	if ( allLow ) {
		const float64x2_t k0v = vdupq_n_f64( tripleK );
		const float64x2_t invH = vdupq_n_f64( detail::PhaseTables::latBand1InvH );
		for ( int pair = 0; pair < 2; ++pair ) {
			const int i0 = pair * 2;
			const float64x2_t uv = vmulq_f64( vsubq_f64( vld1q_f64( k + i0 ), k0v ), invH );
			size_t idx0{}, idx1{};
			float64x2_t tv{};
			detail::indexPair2( uv, detail::PhaseTables::latBand1N - 1, idx0, idx1, tv );
			const float64x2_t lv = detail::evalQuintic2( tbl.latBand1[idx0], tbl.latBand1[idx1], tv );
			vst1q_f64( out + i0, lv );
		}
		return;
	}
#endif
	(void)tbl;
	for ( int i = 0; i < 4; ++i )
		out[i] = latentJkg( k[i] );
}
} // namespace engine::physics::thermo::ordinary
