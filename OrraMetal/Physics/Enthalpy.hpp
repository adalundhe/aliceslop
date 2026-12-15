#pragma once
#include "LiquidProperties.hpp"

namespace orra::physics::liquids {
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
inline double sensible( const Data& d, double kelvin, double absolutePa ) {
	// Integral of cp at fixed pressure. Match the volume derivative
	// term in solution(). The saline correction is cubic, so a two
	// node Gauss integral from the common datum is exact.
	const double dt = kelvin - referenceK;
	if ( d.law != unsigned( Family::Aqueous ) ) {
		const double t0 = sourceK( d.referenceK );
		const double press = ( absolutePa - atmospherePa ) * ( 1. - t0 * d.expansionPerK ) / d.densityKgM3;
		return dt * ( d.cpJkgK + d.cpSlope * ( referenceK - t0 + .5 * dt ) ) + press;
	}
	const auto liquid = ordinary::reference( kelvin );
	static const auto start = ordinary::reference( referenceK );
	double v = liquid.primitiveJkg - start.primitiveJkg;
	v += ( absolutePa - 1.e5 ) * ( liquid.specificM3Kg - kelvin * liquid.dVdT ) -
		 ( atmospherePa - 1.e5 ) * ( start.specificM3Kg - referenceK * start.dVdT );
	const double s = d.salinityGkg;
	if ( s > 0. ) {
		auto cp = [&]( double a ) {
			const double t = referenceK + a * dt;
			return salineCp( t, s ) - salineCp( t, 0. );
		};
		v += .5 * dt * ( cp( .21132486540518712 ) + cp( .7886751345948129 ) );
	}
	return v;
}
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
	// Safeguarded inverse interpolation. This uses the same primitive
	// at both endpoints and never extrapolates past a fitted range.
	for ( int j = 0; j < 64; ++j ) {
		const double k = j < 9 ? std::lerp( low, high, ( h - hl ) / ( hh - hl ) ) : .5 * ( low + high );
		const double f = sensible( d, k, pa );
		if ( std::abs( f - h ) <= 2.e-8 || high - low < 2.e-11 )
			return k;
		if ( f < h ) {
			low = k;
			hl = f;
		} else {
			high = k;
			hh = f;
		}
	}
	throw std::domain_error( "Liquid enthalpy inversion" );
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
	if ( b.total( kg ) >= target ) {
		const double next = b.total( kg );
		return { { kg, salt, next }, b.phase( kg ), 0., 0., target - next };
	}
	for ( int i = 0; i < 64; ++i ) {
		const double m = .5 * ( lo + hi );
		const auto v = freezeAt( p, pa, m, salt );
		if ( v.total( kg ) > target )
			hi = m;
		else
			lo = m;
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
	// Local-pressure boiling concentrates the solution. Integrate
	// exported heat along changing salinity with two-point quadrature.
	const auto value = [&]( double gone ) {
		const double kept = q.massKg - gone;
		const auto wet = solutionAt( p, q.saltKg, kept );
		const double boilK = boiling( wet, pa );
		const double t = std::min( boilK, sourceK( d.maxK ) );
		const double h1 = sensible( wet, t, pa );
		const auto steam = [&]( double u ) {
			return steamJkg(
				p, pa,
				std::min( sourceK( d.maxK ), boiling( solutionAt( p, q.saltKg, q.massKg - gone * u ), pa ) ) );
		};
		const double v = .5 * gone * ( steam( .21132486540518712 ) + steam( .7886751345948129 ) );
		return Exchange{ { kept, q.saltKg, h1 * kept },
						 { kept, 0., t, h1, 0., wet.salinityGkg },
						 gone,
						 v,
						 target - ( h1 * kept + v ) };
	};
	double lo = 0., hi = std::max( 0., q.massKg - q.saltKg / maxSalt );
	for ( int i = 0; i < 56; ++i ) {
		const double mid = .5 * ( lo + hi );
		if ( boiling( solutionAt( p, q.saltKg, q.massKg - mid ), pa ) > sourceK( d.maxK ) ||
			 value( mid ).rejectedJ < 0. )
			hi = mid;
		else
			lo = mid;
	}
	return value( lo );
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
	double low = 0.;
	for ( int i = 0; i < 58; ++i ) {
		const double m = .5 * ( low + high );
		a = trial( m );
		if ( a.rejectedJ < -1.e-9 * q.massKg )
			high = m;
		else
			low = m;
	}
	return trial( low );
}
} // namespace orra::physics::liquids
