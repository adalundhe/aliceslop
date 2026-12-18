#pragma once
#include "Engine/Core/Config.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <numbers>
#include <stdexcept>
#include <type_traits>
#if defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::physics::thermo {

struct AmbientAtmosphere {
	float tempC = 10.f;
	float relativeHumidity = 0.7f;
	float windMps = 0.f;
	float rainRateMmHr = 0.f;
};

struct CondensationConfig {
	double referencePressurePa = 101325.0;
	double latentHeatJkg = 2.48e6;
	double dryAirCpJkgK = 1005.0;
	double vapourCpJkgK = 1850.0;
	double wmoSplitTempC = 60.0;
	float defaultTempC = 10.f;
	float defaultRelativeHumidity = 0.7f;
	float defaultWindMps = 0.f;
	float defaultRainRateMmHr = 0.f;
	uint32_t maxNewtonIterations = 16u;
	double residualToleranceScale = 1.e-11;
	double bracketToleranceScale = 1.e-13;

	[[nodiscard]] AmbientAtmosphere defaultAtmosphere() const noexcept {
		return AmbientAtmosphere{ defaultTempC, defaultRelativeHumidity, defaultWindMps, defaultRainRateMmHr };
	}

	[[nodiscard]] static engine::core::ConfigResult<CondensationConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CondensationConfig out{};
		out.referencePressurePa = r.requireDouble( "reference_pressure_pa", 10000.0, 500000.0 );
		out.latentHeatJkg = r.requireDouble( "latent_heat_j_kg", 1.e6, 4.e6 );
		out.dryAirCpJkgK = r.requireDouble( "dry_air_cp_j_kg_k", 500.0, 2000.0 );
		out.vapourCpJkgK = r.requireDouble( "vapour_cp_j_kg_k", 1000.0, 3000.0 );
		out.wmoSplitTempC = r.requireDouble( "wmo_split_temp_c", 20.0, 90.0 );
		out.defaultTempC = r.requireFloat( "default_temp_c", -60.f, 80.f );
		out.defaultRelativeHumidity = r.requireFloat( "default_relative_humidity", 0.f, 1.f );
		out.defaultWindMps = r.requireFloat( "default_wind_mps", 0.f, 150.f );
		out.defaultRainRateMmHr = r.requireFloat( "default_rain_rate_mm_hr", 0.f, 500.f );
		out.maxNewtonIterations = r.requireUint( "max_newton_iterations", 4u, 128u );
		out.residualToleranceScale = r.requireDouble( "residual_tolerance_scale", 1.e-15, 1.e-4 );
		out.bracketToleranceScale = r.requireDouble( "bracket_tolerance_scale", 1.e-15, 1.e-6 );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<CondensationConfig>( std::move( status ).error() );
		return engine::core::configOk<CondensationConfig>( out );
	}
};

namespace moist {
using thermo::AmbientAtmosphere;
using thermo::CondensationConfig;
// Liquid water equilibrium of a vent mixing into humid air at one
// atmosphere. Water vapour carries mass and heat but no lens area.
constexpr double pressurePa = 101325.;
constexpr double liquidK = 273.15;
constexpr double Rd = 287.05, Rv = 461.5;
constexpr double dryCp = 1005., vapourCp = 1850., latentJkg = 2.48e6;

struct SaturationPoint {
	double pa, dpdC;
};

namespace detail {
struct Jet2 {
	double v, d1, d2;
};

inline Jet2 wmoJet( double c ) noexcept {
	const double denom = 243.12 + c;
	const double inv = 1. / denom;
	const double inv2 = inv * inv;
	const double k = 17.62 * 243.12;
	const double g = 17.62 * c * inv;
	const double g1 = k * inv2;
	const double g2 = -2. * k * inv2 * inv;
	const double e = 611.2 * std::exp( g );
	return { e, e * g1, e * ( g1 * g1 + g2 ) };
}

inline Jet2 steamJet( double c ) noexcept {
	constexpr double Tc = 647.096, Pc = 22.064e6;
	constexpr double a = -7.85951783, b = 1.84408259, cc = -11.7866497, e = 22.6807411, f = -15.9618719,
					 h = 1.80122502;
	const double T = c + liquidK;
	const double d = 1. - T / Tc;
	const double s = std::sqrt( d );
	const double d2 = d * d;
	const double d3 = d2 * d;
	const double p = d * ( a + s * b + d2 * ( cc + e * s ) + f * d3 + h * s * d3 * d3 );
	const double dp = a + 1.5 * b * s + 3. * cc * d2 + 3.5 * e * d2 * s + 4. * f * d3 + 7.5 * h * s * d3 * d3;
	const double d2p = 0.75 * b / s + 6. * cc * d + 8.75 * e * d * s + 12. * f * d2 + 48.75 * h * d2 * d3 * s;
	const double g = p * ( Tc / T );
	const double g1 = -( g + dp ) / T;
	const double g2 = ( d2p / Tc - 2. * g1 ) / T;
	const double pa = Pc * std::exp( g );
	return { pa, pa * g1, pa * ( g1 * g1 + g2 ) };
}

inline double boilTempC( double refPressurePa ) noexcept {
	double lo = ( refPressurePa == pressurePa ) ? 99. : 0.;
	double hi = ( refPressurePa == pressurePa ) ? 100. : 200.;
	for ( int i = 0; i < 64; ++i ) {
		const double mid = .5 * ( lo + hi );
		if ( steamJet( mid ).v < refPressurePa )
			lo = mid;
		else
			hi = mid;
	}
	return .5 * ( lo + hi );
}

inline double effectiveWmoSplitC( const CondensationConfig& cfg, double boilC ) noexcept {
	return std::clamp( cfg.wmoSplitTempC, -55., boilC - 1. );
}

inline double effectiveWmoSplitC( const CondensationConfig& cfg ) noexcept {
	if ( cfg.referencePressurePa == pressurePa && cfg.wmoSplitTempC == 60. )
		return 60.;
	return effectiveWmoSplitC( cfg, boilTempC( cfg.referencePressurePa ) );
}
} // namespace detail

inline double saturationPaAnalytic( double c, const CondensationConfig& cfg ) {
	const double pRef = cfg.referencePressurePa;
	const double split = detail::effectiveWmoSplitC( cfg );
	if ( c > split ) {
		// Extrapolating the meteorological curve to hot exhaust would
		// overstate the vapour pressure near boiling. Use the steam curve.
		const double T = c + liquidK;
		if ( T >= 647.096 )
			return pRef;
		const double x = 1. - T / 647.096;
		const double root = std::sqrt( x );
		const double a =
			-7.85951783 + 1.84408259 * root +
			x * x * ( -11.7866497 + 22.6807411 * root + x * ( -15.9618719 + 1.80122502 * x * x * x * root ) );
		return std::min( pRef, 22.064e6 * std::exp( ( 647.096 / T ) * x * a ) );
	}
	return std::min( pRef, 611.2 * std::exp( 17.62 * c / ( 243.12 + c ) ) );
}

inline double saturationPaAnalytic( double c ) {
	if ( c >= 100. )
		return pressurePa;
	return saturationPaAnalytic( c, CondensationConfig{} );
}

namespace detail {
struct QuinticSeg {
	double c0, c1, c2, c3, c4, c5;
	static QuinticSeg fromHermite( double y0, double d0, double s0, double y1, double d1, double s1,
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
	SaturationPoint evalWithDeriv( double t, double invH ) const noexcept {
		const double t2 = t * t;
		const double t4 = t2 * t2;
		const double v = ( c0 + t * c1 ) + t2 * ( c2 + t * c3 ) + t4 * ( c4 + t * c5 );
		const double d =
			( ( c1 + t * ( 2. * c2 ) ) + t2 * ( 3. * c3 + t * ( 4. * c4 ) ) + t4 * ( 5. * c5 ) ) * invH;
		return { v, d };
	}
};

struct SaturationTable {
	static constexpr double lowMinC = -60.;
	static constexpr double defaultSplitC = 60.;
	static constexpr size_t lowN = 256;
	static constexpr size_t highN = 128;

	double refPressurePa = pressurePa;
	double splitC = defaultSplitC;
	double lowH{}, lowInvH{};
	double boilC{};
	double highH{}, highInvH{};
	std::array<QuinticSeg, lowN> lowSeg;
	std::array<QuinticSeg, highN> highSeg;

	explicit SaturationTable( const CondensationConfig& cfg = CondensationConfig{} ) {
		refPressurePa = cfg.referencePressurePa;
		// Exact temperature where steam curve reaches refPressurePa.
		boilC = boilTempC( refPressurePa );
		splitC = effectiveWmoSplitC( cfg, boilC );
		lowH = ( splitC - lowMinC ) / double( lowN );
		lowInvH = double( lowN ) / ( splitC - lowMinC );
		highH = ( boilC - splitC ) / double( highN );
		highInvH = double( highN ) / ( boilC - splitC );

		Jet2 prev = wmoJet( lowMinC );
		for ( size_t i = 0; i < lowN; ++i ) {
			const double cNext = ( i + 1 == lowN ) ? splitC : ( lowMinC + double( i + 1 ) * lowH );
			const Jet2 next = wmoJet( cNext );
			lowSeg[i] = QuinticSeg::fromHermite( prev.v, prev.d1, prev.d2, next.v, next.d1, next.d2, lowH );
			prev = next;
		}
		prev = steamJet( splitC );
		for ( size_t i = 0; i < highN; ++i ) {
			const double cNext = ( i + 1 == highN ) ? boilC : ( splitC + double( i + 1 ) * highH );
			const Jet2 next = steamJet( cNext );
			highSeg[i] = QuinticSeg::fromHermite( prev.v, prev.d1, prev.d2, next.v, next.d1, next.d2, highH );
			prev = next;
		}
	}
};

inline const SaturationTable& satTable() {
	static const SaturationTable table{};
	return table;
}

inline bool usesDefaultSatTable( const CondensationConfig& cfg ) noexcept {
	return cfg.referencePressurePa == pressurePa && cfg.wmoSplitTempC == SaturationTable::defaultSplitC;
}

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
inline float64x2_t evalQuintic2( const QuinticSeg& p0, const QuinticSeg& p1, float64x2_t t ) noexcept {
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
	return vfmaq_f64( vfmaq_f64( vfmaq_f64( c0, t, c1 ), t2, vfmaq_f64( c2, t, c3 ) ), t4,
					  vfmaq_f64( c4, t, c5 ) );
}
inline void evalQuinticWithDeriv2( const QuinticSeg& p0, const QuinticSeg& p1, float64x2_t t, float64x2_t invH,
								   float64x2_t& outPa, float64x2_t& outDp ) noexcept {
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
	outPa = vfmaq_f64( vfmaq_f64( vfmaq_f64( c0, t, c1 ), t2, vfmaq_f64( c2, t, c3 ) ), t4,
					   vfmaq_f64( c4, t, c5 ) );
	const float64x2_t dLo = vfmaq_f64( c1, t, vmulq_f64( vdupq_n_f64( 2. ), c2 ) );
	const float64x2_t dMid =
		vfmaq_f64( vmulq_f64( vdupq_n_f64( 3. ), c3 ), t, vmulq_f64( vdupq_n_f64( 4. ), c4 ) );
	const float64x2_t dHi = vmulq_f64( vdupq_n_f64( 5. ), c5 );
	outDp = vmulq_f64( vfmaq_f64( vfmaq_f64( dLo, t2, dMid ), t4, dHi ), invH );
}
#endif
} // namespace detail

using SaturationTable = detail::SaturationTable;

inline SaturationPoint saturationWithDeriv( double c, const SaturationTable& tbl ) {
	if ( c >= tbl.boilC )
		return { tbl.refPressurePa, 0. };
	if ( c > tbl.splitC ) {
		const double u = ( c - tbl.splitC ) * tbl.highInvH;
		const size_t idx = std::min( SaturationTable::highN - 1, size_t( u ) );
		auto r = tbl.highSeg[idx].evalWithDeriv( u - double( idx ), tbl.highInvH );
		if ( r.pa >= tbl.refPressurePa )
			return { tbl.refPressurePa, 0. };
		return r;
	}
	if ( c >= SaturationTable::lowMinC ) {
		const double u = ( c - SaturationTable::lowMinC ) * tbl.lowInvH;
		const size_t idx = std::min( SaturationTable::lowN - 1, size_t( u ) );
		auto r = tbl.lowSeg[idx].evalWithDeriv( u - double( idx ), tbl.lowInvH );
		if ( r.pa >= tbl.refPressurePa )
			return { tbl.refPressurePa, 0. };
		return r;
	}
	const auto j = detail::wmoJet( c );
	if ( j.v >= tbl.refPressurePa )
		return { tbl.refPressurePa, 0. };
	return { j.v, j.d1 };
}

inline SaturationPoint saturationWithDeriv( double c, const CondensationConfig& cfg ) {
	if ( detail::usesDefaultSatTable( cfg ) )
		return saturationWithDeriv( c, detail::satTable() );
	if ( c > detail::effectiveWmoSplitC( cfg ) ) {
		if ( c + liquidK >= 647.096 )
			return { cfg.referencePressurePa, 0. };
		const auto j = detail::steamJet( c );
		if ( j.v >= cfg.referencePressurePa )
			return { cfg.referencePressurePa, 0. };
		return { j.v, j.d1 };
	}
	const auto j = detail::wmoJet( c );
	if ( j.v >= cfg.referencePressurePa )
		return { cfg.referencePressurePa, 0. };
	return { j.v, j.d1 };
}

inline SaturationPoint saturationWithDeriv( double c ) {
	return saturationWithDeriv( c, detail::satTable() );
}

inline double saturationPa( double c, const SaturationTable& tbl ) {
	if ( c >= tbl.boilC )
		return tbl.refPressurePa;
	if ( c > tbl.splitC ) {
		const double u = ( c - tbl.splitC ) * tbl.highInvH;
		const size_t idx = std::min( SaturationTable::highN - 1, size_t( u ) );
		return std::min( tbl.refPressurePa, tbl.highSeg[idx].eval( u - double( idx ) ) );
	}
	if ( c >= SaturationTable::lowMinC ) {
		const double u = ( c - SaturationTable::lowMinC ) * tbl.lowInvH;
		const size_t idx = std::min( SaturationTable::lowN - 1, size_t( u ) );
		return std::min( tbl.refPressurePa, tbl.lowSeg[idx].eval( u - double( idx ) ) );
	}
	return std::min( tbl.refPressurePa, detail::wmoJet( c ).v );
}

inline double saturationPa( double c, const CondensationConfig& cfg ) {
	if ( detail::usesDefaultSatTable( cfg ) )
		return saturationPa( c, detail::satTable() );
	return saturationPaAnalytic( c, cfg );
}

inline double saturationPa( double c ) {
	return saturationPa( c, detail::satTable() );
}

#if defined( __aarch64__ )
inline void saturationWithDeriv2( float64x2_t c, float64x2_t& outPa, float64x2_t& outDp,
								  const SaturationTable& tbl ) noexcept {
	const float64x2_t pCap = vdupq_n_f64( tbl.refPressurePa );
	const uint64x2_t inLow = vandq_u64( vcgeq_f64( c, vdupq_n_f64( SaturationTable::lowMinC ) ),
										vcleq_f64( c, vdupq_n_f64( tbl.splitC ) ) );
	if ( vminvq_u32( vreinterpretq_u32_u64( inLow ) ) != 0u ) {
		const float64x2_t invH = vdupq_n_f64( tbl.lowInvH );
		const float64x2_t uv = vmulq_f64( vsubq_f64( c, vdupq_n_f64( SaturationTable::lowMinC ) ), invH );
		size_t idx0{}, idx1{};
		float64x2_t tv{};
		detail::indexPair2( uv, SaturationTable::lowN - 1, idx0, idx1, tv );
		detail::evalQuinticWithDeriv2( tbl.lowSeg[idx0], tbl.lowSeg[idx1], tv, invH, outPa, outDp );
		const uint64x2_t capped = vcgeq_f64( outPa, pCap );
		outPa = vbslq_f64( capped, pCap, outPa );
		outDp = vbslq_f64( capped, vdupq_n_f64( 0. ), outDp );
		return;
	}
	const uint64x2_t inHigh =
		vandq_u64( vcgtq_f64( c, vdupq_n_f64( tbl.splitC ) ), vcltq_f64( c, vdupq_n_f64( tbl.boilC ) ) );
	if ( vminvq_u32( vreinterpretq_u32_u64( inHigh ) ) != 0u ) {
		const float64x2_t invH = vdupq_n_f64( tbl.highInvH );
		const float64x2_t uv = vmulq_f64( vsubq_f64( c, vdupq_n_f64( tbl.splitC ) ), invH );
		size_t idx0{}, idx1{};
		float64x2_t tv{};
		detail::indexPair2( uv, SaturationTable::highN - 1, idx0, idx1, tv );
		detail::evalQuinticWithDeriv2( tbl.highSeg[idx0], tbl.highSeg[idx1], tv, invH, outPa, outDp );
		const uint64x2_t capped = vcgeq_f64( outPa, pCap );
		outPa = vbslq_f64( capped, pCap, outPa );
		outDp = vbslq_f64( capped, vdupq_n_f64( 0. ), outDp );
		return;
	}
	const auto s0 = saturationWithDeriv( vgetq_lane_f64( c, 0 ), tbl );
	const auto s1 = saturationWithDeriv( vgetq_lane_f64( c, 1 ), tbl );
	outPa = vsetq_lane_f64( s1.pa, vdupq_n_f64( s0.pa ), 1 );
	outDp = vsetq_lane_f64( s1.dpdC, vdupq_n_f64( s0.dpdC ), 1 );
}

inline void saturationWithDeriv2( float64x2_t c, float64x2_t& outPa, float64x2_t& outDp ) noexcept {
	saturationWithDeriv2( c, outPa, outDp, detail::satTable() );
}
#endif

// 4-wide ARM64 NEON double-precision batch saturation vapour pressure evaluator.
inline void saturationPa4( const double c[4], double out[4], const SaturationTable& tbl ) {
#if defined( __aarch64__ )
	bool allLow = true;
	for ( int i = 0; i < 4; ++i )
		if ( !( c[i] >= SaturationTable::lowMinC && c[i] <= tbl.splitC ) )
			allLow = false;
	if ( allLow ) {
		const float64x2_t c0v = vdupq_n_f64( SaturationTable::lowMinC );
		const float64x2_t invH = vdupq_n_f64( tbl.lowInvH );
		const float64x2_t pCap = vdupq_n_f64( tbl.refPressurePa );
		for ( int pair = 0; pair < 2; ++pair ) {
			const int i0 = pair * 2;
			const float64x2_t uv = vmulq_f64( vsubq_f64( vld1q_f64( c + i0 ), c0v ), invH );
			size_t idx0{}, idx1{};
			float64x2_t tv{};
			detail::indexPair2( uv, SaturationTable::lowN - 1, idx0, idx1, tv );
			vst1q_f64( out + i0,
					   vminq_f64( pCap, detail::evalQuintic2( tbl.lowSeg[idx0], tbl.lowSeg[idx1], tv ) ) );
		}
		return;
	}
#endif
	for ( int i = 0; i < 4; ++i )
		out[i] = saturationPa( c[i], tbl );
}

inline void saturationPa4( const double c[4], double out[4] ) {
	saturationPa4( c, out, detail::satTable() );
}

inline double waterPerDry( double ePa, const CondensationConfig& cfg ) {
	return ( Rd / Rv ) * ePa / std::max( 1.e-7, cfg.referencePressurePa - ePa );
}
inline double waterPerDry( double ePa ) {
	return ( Rd / Rv ) * ePa / std::max( 1.e-7, pressurePa - ePa );
}
inline double maxVapourKg( double volumeM3, double kelvin, const CondensationConfig& cfg ) {
	return volumeM3 * saturationPa( kelvin - liquidK, cfg ) / ( Rv * kelvin );
}
inline double maxVapourKg( double volumeM3, double kelvin ) {
	return volumeM3 * saturationPa( kelvin - liquidK ) / ( Rv * kelvin );
}
struct Exhaust {
	// Per unit dry air mass measured at the mouth. A zero ratio is the
	// pre-condensed, liquid injection contract (not a gas source).
	float ratio{};
	static Exhaust source( double waterKg, double volumeM3, double K, const CondensationConfig& cfg ) {
		if ( !( std::isfinite( waterKg ) && std::isfinite( volumeM3 ) && std::isfinite( K ) &&
				volumeM3 >= 0. ) )
			throw std::logic_error( "Impossible exhaust state" );
		if ( volumeM3 == 0. )
			return {};
		const double pRef = cfg.referencePressurePa;
		const double partial = waterKg * Rv * K / volumeM3;
		if ( !( std::isfinite( partial ) && partial > 0. && partial <= pRef * ( 1. + 1.e-6 ) ) )
			throw std::logic_error( "Impossible exhaust pressure" );
		return { float( waterPerDry( std::min( partial, pRef ), cfg ) ) };
	}
	static Exhaust source( double waterKg, double volumeM3, double K ) {
		return source( waterKg, volumeM3, K, CondensationConfig{} );
	}
};
// Mass fraction of the source parcel after dilution. Added ambient
// air supplies sensible heat and humidity. Condensation warms the mix.
// Solve qv+ql=qt and cp*(T-Tu)=L*ql together on the physical interval
// via pole-free safeguarded Newton-Raphson over the precomputed LUT.
struct Environment {
	double q{}, airC{};
	Environment( float c, float humidity ) : q( waterPerDry( saturationPa( c ) * humidity ) ), airC( c ) {}
	Environment( float c, float humidity, const CondensationConfig& cfg )
		: q( waterPerDry( saturationPa( c, cfg ) * humidity, cfg ) ), airC( c ) {}
	explicit Environment( const CondensationConfig& cfg )
		: Environment( cfg.defaultTempC, cfg.defaultRelativeHumidity, cfg ) {}
	explicit Environment( const AmbientAtmosphere& atm ) : Environment( atm.tempC, atm.relativeHumidity ) {}
	Environment( const AmbientAtmosphere& atm, const CondensationConfig& cfg )
		: Environment( atm.tempC, atm.relativeHumidity, cfg ) {}
	template <class AtmosphereLike>
		requires( !std::same_as<std::remove_cvref_t<AtmosphereLike>, Environment> &&
				  !std::same_as<std::remove_cvref_t<AtmosphereLike>, AmbientAtmosphere> &&
				  !std::same_as<std::remove_cvref_t<AtmosphereLike>, CondensationConfig> &&
				  requires( const AtmosphereLike& a ) {
					  { a.tempC } -> std::convertible_to<float>;
					  { a.relativeHumidity } -> std::convertible_to<float>;
				  } )
	explicit Environment( const AtmosphereLike& atm )
		: Environment( static_cast<float>( atm.tempC ), static_cast<float>( atm.relativeHumidity ) ) {}

	double condensed( double sourceQ, double fraction, double excessK, const CondensationConfig& cfg,
					  const SaturationTable& tbl ) const {
		if ( sourceQ == 0. )
			return 1.;
		if ( fraction <= 0. )
			return 0.;
		const double pRef = cfg.referencePressurePa;
		const double boilLimit = ( pRef == pressurePa ) ? 100. : tbl.boilC;
		const double sourceDry = fraction / ( 1. + sourceQ );
		const double entrained = ( 1. - fraction ) / ( 1. + q );
		const double totalDry = sourceDry + entrained;
		const double supplied = sourceQ * sourceDry / totalDry;
		const double qt = supplied + q * ( entrained / totalDry );
		const double t = airC + excessK;
		if ( t >= boilLimit )
			return 0.;
		const auto s0 = saturationWithDeriv( t, tbl );
		const double qs = waterPerDry( s0.pa, cfg );
		if ( qt <= qs )
			return 0.;
		constexpr double epsRatio = Rd / Rv;
		const double rate = cfg.latentHeatJkg / ( cfg.dryAirCpJkgK + cfg.vapourCpJkgK * qt );
		double lo = 0., hi = std::min( { qt - qs, supplied, ( boilLimit - t ) / rate } );
		if ( hi <= 0. )
			return 0.;
		// Pole-free residual: G(m) = (qt - m) * P - (qt - m + Rd/Rv) * e(t + rate * m) = 0.
		// Eliminates the 1/(P - e) pole near boiling and converges in 2-4 Newton steps.
		const double g0 = qt * pRef - ( qt + epsRatio ) * s0.pa;
		const double dg0 = -pRef + s0.pa - ( qt + epsRatio ) * rate * s0.dpdC;
		double m = ( dg0 < -1.e-12 * pRef ) ? std::clamp( -g0 / dg0, lo, hi ) : .5 * hi;
		const double gTol = cfg.residualToleranceScale * pRef * ( qt + epsRatio );
		const double mTol = cfg.bracketToleranceScale * ( 1. + hi );
		const uint32_t maxIters = std::max( 1u, cfg.maxNewtonIterations );
		for ( uint32_t i = 0u; i < maxIters; ++i ) {
			const auto s = saturationWithDeriv( t + rate * m, tbl );
			const double qrem = qt - m;
			const double g = qrem * pRef - ( qrem + epsRatio ) * s.pa;
			if ( std::abs( g ) <= gTol )
				return std::min( 1., m / supplied );
			if ( g > 0. )
				lo = m;
			else
				hi = m;
			if ( hi - lo <= mTol )
				return std::min( 1., m / supplied );
			const double dg = -pRef + s.pa - ( qrem + epsRatio ) * rate * s.dpdC;
			if ( dg < -1.e-12 * pRef ) {
				const double next = m - g / dg;
				m = ( next > lo && next < hi ) ? next : .5 * ( lo + hi );
			} else {
				m = .5 * ( lo + hi );
			}
		}
		return std::min( 1., m / supplied );
	}

	double condensed( double sourceQ, double fraction, double excessK, const CondensationConfig& cfg ) const {
		if ( detail::usesDefaultSatTable( cfg ) )
			return condensed( sourceQ, fraction, excessK, cfg, detail::satTable() );
		const SaturationTable customTbl( cfg );
		return condensed( sourceQ, fraction, excessK, cfg, customTbl );
	}

	double condensed( double sourceQ, double fraction, double excessK ) const {
		return condensed( sourceQ, fraction, excessK, CondensationConfig{}, detail::satTable() );
	}

	void condensed4( const double sourceQ[4], const double fraction[4], const double excessK[4], double out[4],
					 const CondensationConfig& cfg, const SaturationTable& tbl ) const {
#if defined( __aarch64__ )
		const double pRef = cfg.referencePressurePa;
		const double boilLimit = ( pRef == pressurePa ) ? 100. : tbl.boilC;
		const float64x2_t zero = vdupq_n_f64( 0. );
		const float64x2_t half = vdupq_n_f64( 0.5 );
		const float64x2_t one = vdupq_n_f64( 1. );
		const float64x2_t pV = vdupq_n_f64( pRef );
		const float64x2_t epsV = vdupq_n_f64( Rd / Rv );
		const float64x2_t qV = vdupq_n_f64( q );
		const float64x2_t inv1pQ = vdupq_n_f64( 1. / ( 1. + q ) );
		const float64x2_t airCV = vdupq_n_f64( airC );
		const float64x2_t latV = vdupq_n_f64( cfg.latentHeatJkg );
		const float64x2_t dryCpV = vdupq_n_f64( cfg.dryAirCpJkgK );
		const float64x2_t vapCpV = vdupq_n_f64( cfg.vapourCpJkgK );
		const float64x2_t minDenom = vdupq_n_f64( 1.e-7 );
		const float64x2_t boilCap = vdupq_n_f64( boilLimit );
		const float64x2_t dgFloor = vdupq_n_f64( -1.e-12 * pRef );
		const float64x2_t gTolScale = vdupq_n_f64( cfg.residualToleranceScale * pRef );
		const float64x2_t mTolScale = vdupq_n_f64( cfg.bracketToleranceScale );
		const uint64x2_t allOnes = vdupq_n_u64( ~0ull );
		const uint32_t maxIters = std::max( 1u, cfg.maxNewtonIterations );

		for ( int pair = 0; pair < 2; ++pair ) {
			const int i0 = pair * 2;
			if ( sourceQ[i0] == 0. || sourceQ[i0 + 1] == 0. || fraction[i0] <= 0. || fraction[i0 + 1] <= 0. ||
				 airC + excessK[i0] >= boilLimit || airC + excessK[i0 + 1] >= boilLimit ) {
				out[i0] = condensed( sourceQ[i0], fraction[i0], excessK[i0], cfg, tbl );
				out[i0 + 1] = condensed( sourceQ[i0 + 1], fraction[i0 + 1], excessK[i0 + 1], cfg, tbl );
				continue;
			}
			const float64x2_t sq = vld1q_f64( sourceQ + i0 );
			const float64x2_t fr = vld1q_f64( fraction + i0 );
			const float64x2_t ex = vld1q_f64( excessK + i0 );
			const float64x2_t sourceDry = vdivq_f64( fr, vaddq_f64( one, sq ) );
			const float64x2_t entrained = vmulq_f64( vsubq_f64( one, fr ), inv1pQ );
			const float64x2_t totalDry = vaddq_f64( sourceDry, entrained );
			const float64x2_t supplied = vdivq_f64( vmulq_f64( sq, sourceDry ), totalDry );
			const float64x2_t qt = vfmaq_f64( supplied, qV, vdivq_f64( entrained, totalDry ) );
			const float64x2_t t = vaddq_f64( airCV, ex );

			float64x2_t s0Pa{}, s0Dp{};
			saturationWithDeriv2( t, s0Pa, s0Dp, tbl );
			const float64x2_t qs =
				vdivq_f64( vmulq_f64( epsV, s0Pa ), vmaxq_f64( minDenom, vsubq_f64( pV, s0Pa ) ) );
			const float64x2_t rate = vdivq_f64( latV, vfmaq_f64( dryCpV, vapCpV, qt ) );
			float64x2_t hi = vminq_f64( vminq_f64( vsubq_f64( qt, qs ), supplied ),
										vdivq_f64( vsubq_f64( boilCap, t ), rate ) );
			const uint64x2_t wetMask = vandq_u64( vcgtq_f64( qt, qs ), vcgtq_f64( hi, zero ) );
			if ( vmaxvq_u32( vreinterpretq_u32_u64( wetMask ) ) == 0u ) {
				vst1q_f64( out + i0, zero );
				continue;
			}

			hi = vbslq_f64( wetMask, hi, zero );
			float64x2_t lo = zero;
			const float64x2_t qtEps = vaddq_f64( qt, epsV );
			const float64x2_t g0 = vfmsq_f64( vmulq_f64( qt, pV ), qtEps, s0Pa );
			const float64x2_t dg0 = vfmsq_f64( vsubq_f64( s0Pa, pV ), vmulq_f64( qtEps, rate ), s0Dp );
			const float64x2_t seedNewt = vminq_f64( hi, vmaxq_f64( lo, vdivq_f64( vnegq_f64( g0 ), dg0 ) ) );
			float64x2_t m = vbslq_f64(
				wetMask, vbslq_f64( vcltq_f64( dg0, dgFloor ), seedNewt, vmulq_f64( half, hi ) ), zero );
			const float64x2_t gTol = vmulq_f64( gTolScale, qtEps );
			const float64x2_t mTol = vmulq_f64( mTolScale, vaddq_f64( one, hi ) );
			uint64x2_t doneMask = veorq_u64( wetMask, allOnes );

			for ( uint32_t iter = 0u; iter < maxIters; ++iter ) {
				float64x2_t sPa{}, sDp{};
				saturationWithDeriv2( vfmaq_f64( t, rate, m ), sPa, sDp, tbl );
				const float64x2_t qrem = vsubq_f64( qt, m );
				const float64x2_t qremEps = vaddq_f64( qrem, epsV );
				const float64x2_t g = vfmsq_f64( vmulq_f64( qrem, pV ), qremEps, sPa );
				doneMask = vorrq_u64( doneMask, vcleq_f64( vabsq_f64( g ), gTol ) );
				if ( vminvq_u32( vreinterpretq_u32_u64( doneMask ) ) != 0u )
					break;
				const uint64x2_t active = veorq_u64( doneMask, allOnes );
				const uint64x2_t gPos = vcgtq_f64( g, zero );
				lo = vbslq_f64( vandq_u64( active, gPos ), m, lo );
				hi = vbslq_f64( vbicq_u64( active, gPos ), m, hi );
				doneMask = vorrq_u64( doneMask, vcleq_f64( vsubq_f64( hi, lo ), mTol ) );
				if ( vminvq_u32( vreinterpretq_u32_u64( doneMask ) ) != 0u )
					break;
				const float64x2_t dg = vfmsq_f64( vsubq_f64( sPa, pV ), vmulq_f64( qremEps, rate ), sDp );
				const float64x2_t mid = vmulq_f64( half, vaddq_f64( lo, hi ) );
				const float64x2_t cand = vsubq_f64( m, vdivq_f64( g, dg ) );
				const uint64x2_t useNewt = vandq_u64(
					vcltq_f64( dg, dgFloor ), vandq_u64( vcgtq_f64( cand, lo ), vcltq_f64( cand, hi ) ) );
				const float64x2_t next = vbslq_f64( useNewt, cand, mid );
				m = vbslq_f64( doneMask, m, next );
			}
			const float64x2_t frac = vbslq_f64( wetMask, vminq_f64( one, vdivq_f64( m, supplied ) ), zero );
			vst1q_f64( out + i0, frac );
		}
#else
		for ( int i = 0; i < 4; ++i )
			out[i] = condensed( sourceQ[i], fraction[i], excessK[i], cfg, tbl );
#endif
	}

	void condensed4( const double sourceQ[4], const double fraction[4], const double excessK[4], double out[4],
					 const CondensationConfig& cfg ) const {
		if ( detail::usesDefaultSatTable( cfg ) ) {
			condensed4( sourceQ, fraction, excessK, out, cfg, detail::satTable() );
			return;
		}
		const SaturationTable customTbl( cfg );
		condensed4( sourceQ, fraction, excessK, out, cfg, customTbl );
	}

	void condensed4( const double sourceQ[4], const double fraction[4], const double excessK[4],
					 double out[4] ) const {
		condensed4( sourceQ, fraction, excessK, out, CondensationConfig{}, detail::satTable() );
	}
};
} // namespace moist
} // namespace engine::physics::thermo
