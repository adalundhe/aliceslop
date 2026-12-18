#pragma once
#include "Engine/Physics/Thermo/LiquidProperties.hpp"
#include <array>
#if defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::physics::thermo {
// SI. massKg includes ice and dissolved salt. Liquid at 273.15 K and
// standard air pressure is the common zero for signed sensible heat.
// A Charge is an extensive quantity, so disjoint transfers add exactly
// without temperature averaging or imputing the temperature of the air.
struct Charge {
	double massKg{}, saltKg{}, enthalpyJ{};
	Charge portion( double fraction ) const {
		if ( !( fraction >= 0. && fraction <= 1. ) )
			throw std::invalid_argument( "Charge fraction" );
		return { massKg * fraction, saltKg * fraction, enthalpyJ * fraction };
	}
	Charge& operator+=( const Charge& b ) {
		massKg += b.massKg;
		saltKg += b.saltKg;
		enthalpyJ += b.enthalpyJ;
		return *this;
	}
};
struct Portion {
	const Profile* profile{};
	Charge charge{};
	double pressurePa{}, densityKgM3{};
	explicit operator bool() const { return profile && charge.massKg > 0. && densityKgM3 > 0.; }
};
struct Phase {
	double liquidKg{}, iceKg{}, kelvin{}, liquidJkg{}, iceJkg{}, salinityGkg{};
};
struct Exchange {
	Charge retained{};
	Phase phase{};
	double vaporKg{}, vaporJ{}, rejectedJ{};
};
inline Charge charge( const Profile&, double kelvin, double absolutePa, double massKg );
inline Exchange advance( const Profile&, double absolutePa, Charge initial, double heatJ = 0. );
inline Exchange evaporate( const Profile&, double absolutePa, Charge initial, double requestedKg,
						   double heatJ = 0. );
inline Properties atPhase( const Profile&, double absolutePa, const Phase& );

namespace enthalpy {
constexpr double referenceK = 273.15;
constexpr double maxSalt = .042;

inline double pureDatumOffset() {
	static const double offset = []() {
		const auto start = ordinary::referenceThermal( referenceK );
		return start.primitiveJkg + ( atmospherePa - 1.e5 ) * ( start.specificM3Kg - referenceK * start.dVdT );
	}();
	return offset;
}

// Factored exact saline heat-capacity difference salineCp(k, s) - salineCp(k, 0)
// and its exact antiderivative from referenceK to k (zero cancellation, 4x fewer ops).
inline double salineCpDelta( double k, double s ) noexcept {
	const double t = k + .00025 * ( k - referenceK );
	const double da = -97.6 + .404 * s;
	const double db = .7351 - 3.15e-3 * s;
	const double dc = -1.927e-3 + 8.23e-6 * s;
	const double dd = 1.666e-6 - 7.125e-9 * s;
	return s * ( da + t * ( db + t * ( dc + t * dd ) ) );
}

struct SalineEnthalpyPoly {
	double c0, c1, c2, c3;
	static SalineEnthalpyPoly forSalinity( double s ) noexcept {
		const double da = -97.6 + .404 * s;
		const double db = .7351 - 3.15e-3 * s;
		const double dc = -1.927e-3 + 8.23e-6 * s;
		const double dd = 1.666e-6 - 7.125e-9 * s;
		constexpr double t0 = referenceK;
		const double p0 = da + t0 * ( db + t0 * ( dc + t0 * dd ) );
		const double p1 = db + t0 * ( 2. * dc + 3. * t0 * dd );
		const double p2 = dc + 3. * t0 * dd;
		return { s * p0, s * ( .5 * p1 ), s * ( ( 1. / 3. ) * p2 ), s * ( .25 * dd ) };
	}
	double eval( double dt ) const noexcept {
		const double u = 1.00025 * dt;
		return dt * ( c0 + u * ( c1 + u * ( c2 + u * c3 ) ) );
	}
};

inline double sensible( const Data& d, double kelvin, double absolutePa ) {
	// Integral of cp at fixed pressure. Match the volume derivative
	// term in solution(). The saline correction is cubic, so its
	// factored analytical antiderivative from referenceK is exact.
	const double dt = kelvin - referenceK;
	if ( d.law != unsigned( Family::Aqueous ) ) {
		const double t0 = sourceK( d.referenceK );
		const double press = ( absolutePa - atmospherePa ) * ( 1. - t0 * d.expansionPerK ) / d.densityKgM3;
		return dt * ( d.cpJkgK + d.cpSlope * ( referenceK - t0 + .5 * dt ) ) + press;
	}
	const auto liquid = ordinary::referenceThermal( kelvin );
	double v = liquid.primitiveJkg + ( absolutePa - 1.e5 ) * ( liquid.specificM3Kg - kelvin * liquid.dVdT ) -
			   pureDatumOffset();
	const double s = d.salinityGkg;
	if ( s > 0. )
		v += SalineEnthalpyPoly::forSalinity( s ).eval( dt );
	return v;
}

struct SensibleDeriv {
	double h, cp;
};

inline SensibleDeriv sensibleAndCp( const Data& d, double kelvin, double absolutePa ) {
	const double dt = kelvin - referenceK;
	if ( d.law != unsigned( Family::Aqueous ) ) {
		const double t0 = sourceK( d.referenceK );
		const double press = ( absolutePa - atmospherePa ) * ( 1. - t0 * d.expansionPerK ) / d.densityKgM3;
		return { dt * ( d.cpJkgK + d.cpSlope * ( referenceK - t0 + .5 * dt ) ) + press,
				 d.cpJkgK + d.cpSlope * ( kelvin - t0 ) };
	}
	const auto liquid = ordinary::referenceThermalWithDerivs( kelvin );
	const double dp = absolutePa - 1.e5;
	double v = liquid.primitiveJkg + dp * ( liquid.specificM3Kg - kelvin * liquid.dVdT ) - pureDatumOffset();
	double cp = liquid.cpJkgK - kelvin * liquid.d2VdT2 * dp;
	const double s = d.salinityGkg;
	if ( s > 0. ) {
		v += SalineEnthalpyPoly::forSalinity( s ).eval( dt );
		cp += salineCpDelta( kelvin, s );
	}
	return { v, cp };
}

// 4-wide NEON-accelerated batch sensible enthalpy evaluation.
inline void sensible4( const Data& d, const double kelvin[4], double absolutePa, double out[4] ) {
	if ( d.law != unsigned( Family::Aqueous ) ) {
		const double t0 = sourceK( d.referenceK );
		const double press = ( absolutePa - atmospherePa ) * ( 1. - t0 * d.expansionPerK ) / d.densityKgM3;
		const double baseCp = d.cpJkgK + d.cpSlope * ( referenceK - t0 );
		const double halfSlope = .5 * d.cpSlope;
#if defined( __aarch64__ )
		const float64x2_t refV = vdupq_n_f64( referenceK );
		const float64x2_t baseV = vdupq_n_f64( baseCp );
		const float64x2_t hsV = vdupq_n_f64( halfSlope );
		const float64x2_t pV = vdupq_n_f64( press );
		for ( int pair = 0; pair < 2; ++pair ) {
			const int i0 = pair * 2;
			const float64x2_t dt = vsubq_f64( vld1q_f64( kelvin + i0 ), refV );
			vst1q_f64( out + i0, vfmaq_f64( pV, dt, vfmaq_f64( baseV, hsV, dt ) ) );
		}
#else
		for ( int i = 0; i < 4; ++i ) {
			const double dt = kelvin[i] - referenceK;
			out[i] = dt * ( baseCp + halfSlope * dt ) + press;
		}
#endif
		return;
	}
	ordinary::ThermalLaw batch[4];
	ordinary::referenceThermal4( kelvin, batch );
	const double dp = absolutePa - 1.e5;
	const double offset = pureDatumOffset();
	const double s = d.salinityGkg;
	const SalineEnthalpyPoly sp = ( s > 0. ) ? SalineEnthalpyPoly::forSalinity( s ) : SalineEnthalpyPoly{};
#if defined( __aarch64__ )
	const float64x2_t dpV = vdupq_n_f64( dp );
	const float64x2_t offV = vdupq_n_f64( offset );
	const float64x2_t refV = vdupq_n_f64( referenceK );
	const float64x2_t scaleU = vdupq_n_f64( 1.00025 );
	const float64x2_t sc0 = vdupq_n_f64( sp.c0 );
	const float64x2_t sc1 = vdupq_n_f64( sp.c1 );
	const float64x2_t sc2 = vdupq_n_f64( sp.c2 );
	const float64x2_t sc3 = vdupq_n_f64( sp.c3 );
	for ( int pair = 0; pair < 2; ++pair ) {
		const int i0 = pair * 2;
		const float64x2_t kV = vld1q_f64( kelvin + i0 );
		const float64x2_t specV =
			vsetq_lane_f64( batch[i0 + 1].specificM3Kg, vdupq_n_f64( batch[i0].specificM3Kg ), 1 );
		const float64x2_t dvdtV = vsetq_lane_f64( batch[i0 + 1].dVdT, vdupq_n_f64( batch[i0].dVdT ), 1 );
		const float64x2_t primV =
			vsetq_lane_f64( batch[i0 + 1].primitiveJkg, vdupq_n_f64( batch[i0].primitiveJkg ), 1 );
		float64x2_t v = vsubq_f64( vfmaq_f64( primV, dpV, vfmsq_f64( specV, kV, dvdtV ) ), offV );
		if ( s > 0. ) {
			const float64x2_t dt = vsubq_f64( kV, refV );
			const float64x2_t u = vmulq_f64( scaleU, dt );
			const float64x2_t poly = vfmaq_f64( sc0, u, vfmaq_f64( sc1, u, vfmaq_f64( sc2, u, sc3 ) ) );
			v = vfmaq_f64( v, dt, poly );
		}
		vst1q_f64( out + i0, v );
	}
#else
	for ( int i = 0; i < 4; ++i ) {
		double v = batch[i].primitiveJkg + dp * ( batch[i].specificM3Kg - kelvin[i] * batch[i].dVdT ) - offset;
		if ( s > 0. )
			v += sp.eval( kelvin[i] - referenceK );
		out[i] = v;
	}
#endif
}

namespace detail {
// Precomputed 512-entry cubic Hermite inverse-enthalpy LUT (h -> T) for pure water
// at atmospherePa = 101325.0 Pa, seeding invert() within <1e-8 K of the exact root.
struct InverseWaterTable {
	static constexpr size_t segments = 512;
	double hMin{}, hMax{}, stepH{}, invStepH{};
	std::array<ordinary::detail::CubicPoly, segments> poly;

	static double pureSensibleAtm( double k ) {
		const auto l = ordinary::referenceThermal( k );
		return l.primitiveJkg + ( atmospherePa - 1.e5 ) * ( l.specificM3Kg - k * l.dVdT ) - pureDatumOffset();
	}
	static double pureCpAtm( double k ) {
		const auto l = ordinary::referenceThermalWithDerivs( k );
		return l.cpJkgK - k * l.d2VdT2 * ( atmospherePa - 1.e5 );
	}
	static double solvePureT( double targetH, double seed ) {
		double lo = ordinary::detail::refMinK, hi = ordinary::detail::refMaxK;
		double k = std::clamp( seed, lo, hi );
		for ( int i = 0; i < 24; ++i ) {
			const auto l = ordinary::referenceThermalWithDerivs( k );
			const double dp = atmospherePa - 1.e5;
			const double f = l.primitiveJkg + dp * ( l.specificM3Kg - k * l.dVdT ) - pureDatumOffset();
			const double err = f - targetH;
			if ( std::abs( err ) <= 1.e-11 )
				return k;
			if ( f < targetH )
				lo = k;
			else
				hi = k;
			const double cp = l.cpJkgK - k * l.d2VdT2 * dp;
			const double next = k - err / cp;
			k = ( next > lo && next < hi ) ? next : .5 * ( lo + hi );
		}
		return .5 * ( lo + hi );
	}

	InverseWaterTable() {
		hMin = pureSensibleAtm( ordinary::detail::refMinK );
		hMax = pureSensibleAtm( ordinary::detail::refMaxK );
		stepH = ( hMax - hMin ) / double( segments );
		invStepH = double( segments ) / ( hMax - hMin );
		double tPrev = ordinary::detail::refMinK;
		double dPrev = 1. / pureCpAtm( tPrev );
		for ( size_t i = 0; i < segments; ++i ) {
			double tNext = ordinary::detail::refMaxK;
			if ( i + 1 < segments ) {
				const double hNext = hMin + double( i + 1 ) * stepH;
				tNext = solvePureT( hNext, tPrev + stepH * dPrev );
			}
			const double dNext = 1. / pureCpAtm( tNext );
			poly[i] = ordinary::detail::CubicPoly::fromHermite( tPrev, dPrev, tNext, dNext, stepH );
			tPrev = tNext;
			dPrev = dNext;
		}
	}

	double seed( double h ) const noexcept {
		if ( h <= hMin )
			return ordinary::detail::refMinK;
		if ( h >= hMax )
			return ordinary::detail::refMaxK;
		const double u = ( h - hMin ) * invStepH;
		const size_t idx = std::min( segments - 1, size_t( u ) );
		return poly[idx].eval( u - double( idx ) );
	}
};

inline const InverseWaterTable& inverseWaterTable() {
	static const InverseWaterTable table{};
	return table;
}
} // namespace detail

inline Data solutionAt( const Profile& p, double saltKg, double totalKg ) {
	Data fluid = p.data;
	if ( !( totalKg > 0 && std::isfinite( totalKg ) && saltKg >= 0 &&
			saltKg <= maxSalt * totalKg * ( 1. + 2.e-14 ) &&
			( saltKg == 0 || fluid.law == unsigned( Family::Aqueous ) ) ) )
		throw std::invalid_argument( "Unsupported concentration" );
	fluid.salinityGkg = float( std::min( 42., 1000. * saltKg / totalKg ) );
	return fluid;
}
inline double minLiquidK( const Data& d, double pa ) {
	return std::max( sourceK( d.minK ), freezing( d, pa ) );
}
inline void validate( const Profile& p, double pa, const Charge& q, double heat ) {
	if ( !p.uuid || !valid( p.data ) ||
		 !( pa >= 1000. && pa <= 1.e7 && q.massKg >= 0. && q.saltKg >= 0. &&
			std::isfinite( q.massKg + q.saltKg ) && std::isfinite( heat ) && std::isfinite( q.enthalpyJ ) &&
			std::isfinite( q.enthalpyJ + heat ) ) ||
		 ( q.massKg == 0. && ( q.saltKg != 0. || q.enthalpyJ != 0. ) ) )
		throw std::invalid_argument( "Invalid thermal inventory" );
}
inline double invert( const Data& d, double pa, double h, double low, double high, double hl, double hh ) {
	if ( h <= hl )
		return low;
	if ( h >= hh )
		return high;
	if ( d.law == unsigned( Family::Expansion ) ) {
		// Use the conjugate quadratic root, valid also for a flat cp.
		const double a = d.cpJkgK + d.cpSlope * ( referenceK - sourceK( d.referenceK ) );
		const double j = h - sensible( d, referenceK, pa );
		return std::clamp( referenceK + 2. * j / ( a + std::sqrt( a * a + 2. * d.cpSlope * j ) ), low, high );
	}
	// Precomputed inverse-enthalpy LUT seed (pure water only; skipped when saline) +
	// safeguarded exact-derivative Newton-Raphson.
	double k{};
	if ( d.salinityGkg == 0.f ) {
		const auto& invTbl = detail::inverseWaterTable();
		const double hAdj = h - ( pa - atmospherePa ) * 9.5e-4;
		k = std::clamp( invTbl.seed( hAdj ), low, high );
		if ( k <= low || k >= high )
			k = std::lerp( low, high, ( h - hl ) / ( hh - hl ) );
	} else {
		k = std::lerp( low, high, ( h - hl ) / ( hh - hl ) );
	}
	for ( int j = 0; j < 32; ++j ) {
		const auto [f, cp] = sensibleAndCp( d, k, pa );
		const double err = f - h;
		if ( std::abs( err ) <= 1.e-9 || high - low < 2.e-11 )
			return k;
		if ( f < h ) {
			low = k;
			hl = f;
		} else {
			high = k;
			hh = f;
		}
		double next = ( cp > 100. ) ? ( k - err / cp ) : .5 * ( low + high );
		if ( !( next > low && next < high ) )
			next = j < 12 ? std::lerp( low, high, ( h - hl ) / ( hh - hl ) ) : .5 * ( low + high );
		k = next;
	}
	throw std::domain_error( "Liquid enthalpy inversion" );
}

inline void invert4( const Data& d, double pa, const double h[4], double low, double high, double hl, double hh,
					 double out[4] ) {
	if ( d.law != unsigned( Family::Aqueous ) || d.salinityGkg > 0.f ) {
		for ( int i = 0; i < 4; ++i )
			out[i] = invert( d, pa, h[i], low, high, hl, hh );
		return;
	}
	const auto& invTbl = detail::inverseWaterTable();
	const double pShift = ( pa - atmospherePa ) * 9.5e-4;
	double ks[4];
	bool interior[4];
	for ( int i = 0; i < 4; ++i ) {
		if ( h[i] <= hl ) {
			out[i] = low;
			ks[i] = low;
			interior[i] = false;
		} else if ( h[i] >= hh ) {
			out[i] = high;
			ks[i] = high;
			interior[i] = false;
		} else {
			ks[i] = std::clamp( invTbl.seed( h[i] - pShift ), low, high );
			interior[i] = true;
		}
	}
	// Fast vectorized first Newton verification/polish pass across all 4 lanes.
	double fs[4];
	sensible4( d, ks, pa, fs );
	for ( int i = 0; i < 4; ++i ) {
		if ( !interior[i] )
			continue;
		if ( std::abs( fs[i] - h[i] ) <= 1.e-9 ) {
			out[i] = ks[i];
			continue;
		}
		// One safeguarded exact-cp polish pass (or full invert fallback if far).
		const auto [f, cp] = sensibleAndCp( d, ks[i], pa );
		const double k1 = std::clamp( ks[i] - ( f - h[i] ) / cp, low, high );
		const double f1 = sensible( d, k1, pa );
		if ( std::abs( f1 - h[i] ) <= 1.e-9 )
			out[i] = k1;
		else
			out[i] = invert( d, pa, h[i], low, high, hl, hh );
	}
}

struct Datum {
	double mass, kelvin, liquidJkg, iceJkg, salinity;
	double total( double kg ) const { return mass * liquidJkg + ( kg - mass ) * iceJkg; }
	Phase phase( double kg ) const { return { mass, kg - mass, kelvin, liquidJkg, iceJkg, salinity }; }
};
inline Datum freezeAt( const Profile& p, double pa, double kg, double salt ) {
	const auto d = solutionAt( p, salt, kg );
	const double t = freezing( d, pa );
	const double h = sensible( d, t, pa );
	// Reject salt into the remaining solution. Ice takes only pure
	// solvent. Its enthalpy uses the same pressure and datum.
	const double pure = salt > 0. ? sensible( solutionAt( p, 0., kg ), t, pa ) : h;
	return { kg, t, h, pure - d.fusionJkg, d.salinityGkg };
}
inline double saltFloor( const Profile& p, double pa, double salt ) {
	if ( salt == 0. )
		return 0.;
	double m = salt / maxSalt;
	const double lower = sourceK( p.data.minK );
	if ( freezing( solutionAt( p, salt, m ), pa ) >= lower )
		return m;
	double lo = 0., hi = maxSalt;
	for ( int i = 0; i < 48; ++i ) {
		const double s = .5 * ( lo + hi );
		Data q = p.data;
		q.salinityGkg = float( s * 1000. );
		if ( freezing( q, pa ) < lower )
			hi = s;
		else
			lo = s;
	}
	return lo > 0. ? salt / lo : std::numeric_limits<double>::infinity();
}
inline Exchange cold( const Profile& p, double pa, const Charge& q, double target ) {
	const double kg = q.massKg, salt = q.saltKg;
	const Data d = solutionAt( p, salt, kg );
	const double low = sourceK( d.minK ), t = freezing( d, pa );
	if ( !( t >= low && t <= sourceK( d.maxK ) ) ) {
		const double h = sensible( d, low, pa );
		return { { kg, salt, h * kg }, { kg, 0., low, h, 0., d.salinityGkg }, 0., 0., target - h * kg };
	}
	const auto a = freezeAt( p, pa, kg, salt );
	if ( salt == 0. ) {
		// Until a separate solid phase with its own cp is available,
		// report any remaining energy explicitly to the heat source.
		const double frozen = kg * a.iceJkg;
		const double m = std::clamp( ( target - frozen ) / d.fusionJkg, 0., kg );
		Datum v = a;
		v.mass = m;
		const double kept = std::max( frozen, target );
		return { { kg, 0., kept }, v.phase( kg ), 0., 0., target - kept };
	}
	// Brine liquidus. Ice changes both the freezing point and the
	// composition of the mobile layer. Stop at the last supported
	// concentration, returning unspent work to the caller.
	double lo = std::min( kg, saltFloor( p, pa, salt ) ), hi = kg;
	auto b = freezeAt( p, pa, lo, salt );
	double eLo = b.total( kg );
	if ( eLo >= target )
		return { { kg, salt, eLo }, b.phase( kg ), 0., 0., target - eLo };
	double eHi = a.total( kg );
	for ( int i = 0; i < 64; ++i ) {
		const double denom = eHi - eLo;
		double m = .5 * ( lo + hi );
		if ( i < 16 && denom > 0. ) {
			const double sec = lo + ( hi - lo ) * ( ( target - eLo ) / denom );
			const double margin = 1.e-6 * ( hi - lo );
			if ( sec > lo + margin && sec < hi - margin )
				m = sec;
		}
		const auto v = freezeAt( p, pa, m, salt );
		const double ev = v.total( kg );
		if ( std::abs( ev - target ) <= 1.e-10 * std::max( 1.e-12, kg ) ||
			 hi - lo <= 1.e-14 * std::max( 1.e-15, kg ) ) {
			return { { kg, salt, ev }, v.phase( kg ), 0., 0., target - ev };
		}
		if ( ev > target ) {
			hi = m;
			eHi = ev;
		} else {
			lo = m;
			eLo = ev;
		}
	}
	b = freezeAt( p, pa, .5 * ( lo + hi ), salt );
	const double next = b.total( kg );
	return { { kg, salt, next }, b.phase( kg ), 0., 0., target - next };
}

// The vapour carries both sensible and latent heat of its solvent.
// A nonvolatile solute remains in the column.
inline double steamJkg( const Profile& p, double pa, double k ) {
	Data v = p.data;
	v.salinityGkg = 0;
	return sensible( v, k, pa ) + latent( v, k );
}
inline Exchange boil( const Profile& p, double pa, const Charge& q, double target, double thresholdK ) {
	const auto d = solutionAt( p, q.saltKg, q.massKg );
	const double h = sensible( d, thresholdK, pa );
	const double hv = steamJkg( p, pa, thresholdK );
	const double excess = std::max( 0., target - q.massKg * h );
	if ( !( hv > h ) )
		throw std::domain_error( "Nonpositive latent reservoir" );
	if ( q.saltKg == 0. ) {
		const double kg = std::min( q.massKg, excess / ( hv - h ) );
		const double left = q.massKg - kg;
		return { { left, 0., h * left },
				 left > 0. ? Phase{ left, 0., thresholdK, h, 0., 0. } : Phase{},
				 kg,
				 kg * hv,
				 target - ( left * h + kg * hv ) };
	}
	// Local-pressure boiling concentrates the solution. Parameterize by
	// retained liquid mass kept in [minKept, q.massKg] to avoid catastrophic
	// cancellation q.massKg - gone when trace salinity yields kept << q.massKg.
	const double maxK = sourceK( d.maxK );
	const auto value = [&]( double kept ) {
		const double gone = std::max( 0., q.massKg - kept );
		const auto wet = solutionAt( p, q.saltKg, kept );
		const double boilK = boiling( wet, pa );
		const double t = std::min( boilK, maxK );
		const double h1 = sensible( wet, t, pa );
		const auto steam = [&]( double u ) {
			const double keptU = kept * u + q.massKg * ( 1. - u );
			return steamJkg( p, pa, std::min( maxK, boiling( solutionAt( p, q.saltKg, keptU ), pa ) ) );
		};
		const double v = .5 * gone * ( steam( .21132486540518712 ) + steam( .7886751345948129 ) );
		return Exchange{ { kept, q.saltKg, h1 * kept },
						 { kept, 0., t, h1, 0., wet.salinityGkg },
						 gone,
						 v,
						 target - ( h1 * kept + v ) };
	};
	const double minKept = std::min( q.massKg, q.saltKg / maxSalt );
	if ( minKept >= q.massKg )
		return value( q.massKg );
	// Fast check if full concentration limit is still below target & maxK.
	if ( boiling( solutionAt( p, q.saltKg, minKept ), pa ) <= maxK ) {
		const Exchange topEx = value( minKept );
		if ( topEx.rejectedJ >= 0. )
			return topEx;
	}
	// Bracket kept in [lo, hi]: hi = less evaporated (higher rejectedJ >= 0),
	// lo = more evaporated (boiling > maxK or rejectedJ < 0).
	double lo = minKept, hi = q.massKg;
	double rHi = excess;
	double rLo = -1.;
	bool hasRLo = false;
	const double seedGone = std::clamp( excess / ( hv - h ), 0., q.massKg - minKept );
	double mid = std::clamp( q.massKg - seedGone, lo, hi );
	for ( int i = 0; i < 64; ++i ) {
		if ( boiling( solutionAt( p, q.saltKg, mid ), pa ) > maxK ) {
			lo = mid;
			hasRLo = false;
		} else {
			const Exchange ex = value( mid );
			if ( ex.rejectedJ < 0. ) {
				lo = mid;
				rLo = ex.rejectedJ;
				hasRLo = true;
			} else {
				hi = mid;
				rHi = ex.rejectedJ;
				if ( ex.rejectedJ <= 1.e-10 * std::max( 1.e-12, q.massKg ) )
					return ex;
			}
		}
		if ( hi - lo <= 1.e-14 * std::max( 1.e-15, hi ) )
			break;
		double next = .5 * ( lo + hi );
		if ( hasRLo && i < 16 && rHi > 0. && rHi > rLo ) {
			const double sec = hi - ( hi - lo ) * ( rHi / ( rHi - rLo ) );
			const double margin = 1.e-6 * ( hi - lo );
			if ( sec > lo + margin && sec < hi - margin )
				next = sec;
		}
		mid = next;
	}
	return value( hi );
}
} // namespace enthalpy
inline Charge charge( const Profile& p, double k, double pa, double kg ) {
	if ( !( std::isfinite( kg ) && kg >= 0. && valid( p.data ) && p.uuid && pa >= 1000. && pa <= 1.e7 &&
			k >= sourceK( p.data.minK ) && k <= sourceK( p.data.maxK ) ) )
		throw std::invalid_argument( "Invalid liquid parcel" );
	const double h = enthalpy::sensible( p.data, k, pa );
	if ( !std::isfinite( h * kg ) )
		throw std::overflow_error( "Parcel enthalpy" );
	return { kg, kg * .001 * p.data.salinityGkg, h * kg };
}
inline Exchange advance( const Profile& p, double pa, Charge q, double heat ) {
	using namespace enthalpy;
	validate( p, pa, q, heat );
	const double target = q.enthalpyJ + heat;
	const double kg = q.massKg;
	if ( kg == 0. )
		return { {}, {}, 0., 0., heat };
	const Data d = solutionAt( p, q.saltKg, kg );
	const double t0 = minLiquidK( d, pa ), t1 = sourceK( d.maxK );
	const double bubble = boiling( d, pa );
	const bool canBoil = bubble > 0. && bubble <= t1;
	const double top = canBoil ? bubble : t1;
	if ( top < t0 || t1 < t0 )
		throw std::domain_error( "No valid liquid temperature interval" );
	const double first = sensible( d, t0, pa );
	if ( target < first * kg )
		return cold( p, pa, q, target );
	const double last = sensible( d, top, pa );
	if ( target > last * kg ) {
		if ( canBoil )
			return boil( p, pa, q, target, top );
		return {
			{ kg, q.saltKg, last * kg }, { kg, 0., top, last, 0., d.salinityGkg }, 0., 0., target - last * kg };
	}
	const double h = target / kg;
	const double k = invert( d, pa, h, t0, top, first, last );
	return { { kg, q.saltKg, target }, { kg, 0., k, h, 0., d.salinityGkg }, 0., 0., 0. };
}
inline Properties atPhase( const Profile& p, double pa, const Phase& v ) {
	if ( !( v.liquidKg > 0. && v.salinityGkg >= 0. && v.salinityGkg <= 42. ) ||
		 ( v.salinityGkg > 0. && p.data.law != unsigned( Family::Aqueous ) ) )
		throw std::domain_error( "No mobile solution" );
	Data d = p.data;
	d.salinityGkg = float( v.salinityGkg );
	return evaluate( { p.uuid, d }, v.kelvin, pa );
}
inline Exchange evaporate( const Profile& p, double pa, Charge q, double requested, double heat ) {
	using namespace enthalpy;
	if ( !( requested >= 0. && std::isfinite( requested ) ) )
		throw std::invalid_argument( "Evaporative demand" );
	const Exchange start = advance( p, pa, q );
	if ( !requested || !p.data.vaporLaw || start.phase.liquidKg <= 0. || start.rejectedJ || start.vaporKg )
		return advance( p, pa, q, heat );
	if ( !std::isfinite( heat + q.enthalpyJ ) )
		throw std::invalid_argument( "Atmosphere heat" );
	const double hv = steamJkg( p, pa, start.phase.kelvin );
	// Recipients must see actual consumed mass only. Cool and freeze
	// the remainder, stopping where the remaining condensed mass
	// cannot supply enough heat. Extra applied heat can itself boil.
	const auto trial = [&]( double gone ) {
		const double left = q.massKg - gone;
		const double carry = gone * hv;
		Exchange s = left > 0. ? advance( p, pa, { left, q.saltKg, q.enthalpyJ - carry }, heat )
							   : Exchange{ {}, {}, 0., 0., q.enthalpyJ + heat - carry };
		s.vaporKg += gone;
		s.vaporJ += carry;
		return s;
	};
	double high =
		std::min( { requested, start.phase.liquidKg, std::max( 0., q.massKg - q.saltKg / maxSalt ) } );
	Exchange a = trial( high );
	if ( a.rejectedJ >= -1.e-8 * q.massKg )
		return a;
	const double rejectTol = 1.e-9 * q.massKg;
	const Exchange zeroEx = trial( 0. );
	if ( zeroEx.rejectedJ < -rejectTol )
		return zeroEx;

	// Analytical energy-bound seed: exact closed-form for pure solvents and
	// piecewise-exact for brine above the solubility floor, collapsing the
	// 58-iteration outer bisection to 1-4 safeguarded iterations.
	double seed = .5 * high;
	if ( q.saltKg == 0. ) {
		const Data d = solutionAt( p, 0., q.massKg );
		const double tMin = sourceK( d.minK ), tFreeze = freezing( d, pa );
		const double hFloor = ( tFreeze >= tMin && tFreeze <= sourceK( d.maxK ) )
								  ? ( sensible( d, tFreeze, pa ) - d.fusionJkg )
								  : sensible( d, tMin, pa );
		if ( hv > hFloor )
			seed = ( q.enthalpyJ + heat - q.massKg * hFloor ) / ( hv - hFloor );
	} else {
		const double sFloor = saltFloor( p, pa, q.saltKg );
		if ( sFloor <= q.massKg ) {
			const auto bf = freezeAt( p, pa, sFloor, q.saltKg );
			const double baseFloor = sFloor * ( bf.liquidJkg - bf.iceJkg );
			if ( hv > bf.iceJkg )
				seed = ( q.enthalpyJ + heat - baseFloor - q.massKg * bf.iceJkg ) / ( hv - bf.iceJkg );
		}
	}

	double low = 0.;
	double rHigh = a.rejectedJ;
	Exchange best = zeroEx;
	const double epsMass = 1.e-12 * std::max( 1.e-15, q.massKg );
	double m = std::clamp( seed, low, high );
	for ( int i = 0; i < 48; ++i ) {
		const Exchange cur = trial( m );
		if ( cur.rejectedJ >= -rejectTol ) {
			low = m;
			best = cur;
			const double probe = std::min( high, low + std::max( epsMass, 1.e-12 * ( high - low ) ) );
			if ( probe >= high - epsMass )
				return best;
			const Exchange nextEx = trial( probe );
			if ( nextEx.rejectedJ < -rejectTol )
				return best;
			low = probe;
			best = nextEx;
			m = .5 * ( low + high );
		} else {
			const double oldHigh = high;
			const double oldRHigh = rHigh;
			high = m;
			rHigh = cur.rejectedJ;
			if ( oldHigh > high + epsMass && oldRHigh < cur.rejectedJ ) {
				const double sec = high - cur.rejectedJ * ( oldHigh - high ) / ( oldRHigh - cur.rejectedJ );
				if ( sec > low && sec < high ) {
					m = sec;
					continue;
				}
			}
			m = .5 * ( low + high );
		}
		if ( high - low <= epsMass )
			return best;
	}
	return best;
}
} // namespace engine::physics::thermo
