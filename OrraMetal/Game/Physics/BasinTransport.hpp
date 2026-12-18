#pragma once
#include "Game/Physics/BasinExchange.hpp"

namespace orra::physics::basin {
// Intensive properties cannot be advected as independent channels.
// Move a fraction of an extensive inventory. Time is a mass moment
// about the start of the solved interval, never a frame count.
struct Cohort {
	liquids::Charge quantity{};
	double birthKgS{}, originalKg{};

	Cohort portion( double f ) const { return { quantity.portion( f ), birthKgS * f, originalKg * f }; }
	Cohort& operator+=( const Cohort& b ) {
		quantity += b.quantity;
		birthKgS += b.birthKgS;
		originalKg += b.originalKg;
		return *this;
	}
	double age( double seconds ) const {
		return quantity.massKg > 0 ? std::max( 0., seconds - birthKgS / quantity.massKg ) : 0.;
	}
	double original() const {
		return quantity.massKg > 0 ? std::clamp( originalKg / quantity.massKg, 0., 1. ) : 0.;
	}
	static Cohort stamped( liquids::Charge initial, double seconds, bool original = false ) {
		if ( !( std::isfinite( seconds ) && seconds >= 0. ) )
			throw std::domain_error( "Cohort epoch" );
		return { initial, initial.massKg * seconds, original ? initial.massKg : 0. };
	}
};
inline bool compatible( const liquids::Profile& a, const liquids::Profile& b ) {
	return a.uuid == b.uuid || ( a.data.law == unsigned( liquids::Family::Aqueous ) &&
								 b.data.law == unsigned( liquids::Family::Aqueous ) );
}
struct Change {
	double liquidM3{}, vaporKg{}, vaporJ{}, rejectedJ{};
};
struct Incoming {
	Cohort cargo{};
	double M3{};
	double leaving{};
	void add( const Cohort& c, double m3 ) {
		cargo += c;
		M3 += m3;
	}
};
struct Column {
	Cohort mobile{}, fixed{};
	// Hydraulic storage transferred before thermal contraction. It is
	// the sum of parcel volumes, not a count of equal-volume particles.
	double mobileM3{}, kelvin{};

	Cohort total() const {
		auto a = mobile;
		return a += fixed;
	}
	double massKg() const { return mobile.quantity.massKg + fixed.quantity.massKg; }
	double iceFraction() const { return massKg() > 0. ? fixed.quantity.massKg / massKg() : 0.; }
	double density() const { return mobileM3 > 0. ? mobile.quantity.massKg / mobileM3 : 0.; }
	static Column filled( const liquids::Profile& p, double k, double pa, double m3, double seconds ) {
		if ( !( m3 >= 0. && std::isfinite( m3 ) ) )
			throw std::domain_error( "Column fill" );
		const auto rho = liquids::evaluate( p, k, pa ).densityKgM3;
		return { Cohort::stamped( liquids::charge( p, k, pa, rho * m3 ), seconds, true ), {}, m3, k };
	}
	// No advection of the anchored solid. An incoming liquid may melt
	// it during the next equilibrium solve, without moving prior ice.
	void commit( const Incoming& f ) {
		if ( !( f.leaving >= 0. && f.leaving <= 1. + 1.e-12 ) )
			throw std::domain_error( "Liquid donor overdraw" );
		const double remaining = std::max( 0., 1. - f.leaving );
		mobile = mobile.portion( remaining );
		mobile += f.cargo;
		mobileM3 = remaining * mobileM3 + f.M3;
	}
	void arrive( const liquids::Profile& receiver, const liquids::Portion& p, double seconds ) {
		if ( !p || !compatible( receiver, *p.profile ) )
			throw std::invalid_argument( "Unresolved immiscible liquid arrival" );
		const double m3 = p.charge.massKg / p.densityKgM3;
		liquids::enthalpy::validate( *p.profile, p.pressurePa, p.charge, 0. );
		if ( !( std::isfinite( m3 ) && m3 > 0 && std::isfinite( p.densityKgM3 ) ) )
			throw std::domain_error( "Invalid transfer volume" );
		(void)liquids::enthalpy::solutionAt( *p.profile, p.charge.saltKg, p.charge.massKg );
		mobile += Cohort::stamped( p.charge, seconds );
		mobileM3 += m3;
	}
	liquids::Phase state() const {
		const auto& m = mobile.quantity;
		const auto& i = fixed.quantity;
		return { m.massKg,
				 i.massKg,
				 kelvin,
				 m.massKg > 0. ? m.enthalpyJ / m.massKg : 0.,
				 i.massKg > 0. ? i.enthalpyJ / i.massKg : 0.,
				 m.massKg > 0. ? std::min( 42., 1000. * m.saltKg / m.massKg ) : 0. };
	}

	Change equilibrate( const liquids::Profile& p, double pa, gas::Demand d = {} ) {
		const auto q = total().quantity;
		const auto r = liquids::evaporate( p, pa, q, d.evaporationKg, d.heatJ );
		const auto& phase = r.phase;
		const double m3 =
			phase.liquidKg > 0. ? phase.liquidKg / liquids::atPhase( p, pa, phase ).densityKgM3 : 0.;
		const double oldIce = fixed.quantity.massKg;
		// Retain the age of ice that did not melt. Add thawed water
		// before removing vapor. New ice has the age of its source.
		Cohort ice = fixed, wet = mobile;
		if ( phase.iceKg < oldIce ) {
			const double keep = phase.iceKg / oldIce;
			wet += fixed.portion( 1. - keep );
			ice = fixed.portion( keep );
		}
		auto part = [&]( double kg ) {
			return wet.quantity.massKg > 0. ? wet.portion( std::clamp( kg / wet.quantity.massKg, 0., 1. ) )
											: Cohort{};
		};
		if ( phase.iceKg > oldIce )
			ice += part( phase.iceKg - oldIce );
		const double before = mobileM3;
		// Phase masses are authoritative. Reconstruct the two tracer
		// moments from specific values instead of rounding a split at
		// one mass, then replacing only the mass of its denominator.
		// This preserves a pure population exactly through evaporation.
		const auto repartition = []( const Cohort& from, double kg ) {
			if ( !( kg > 0. && from.quantity.massKg > 0. ) )
				return Cohort{};
			auto result = from;
			result.birthKgS = kg * ( from.birthKgS / from.quantity.massKg );
			result.originalKg = kg * from.original();
			return result;
		};
		fixed = repartition( ice, phase.iceKg );
		mobile = repartition( wet, phase.liquidKg );
		fixed.quantity = { phase.iceKg, 0., phase.iceKg * phase.iceJkg };
		mobile.quantity = { phase.liquidKg, r.retained.saltKg,
							phase.liquidKg > 0. ? r.retained.enthalpyJ - fixed.quantity.enthalpyJ : 0. };
		kelvin = phase.kelvin;
		mobileM3 = m3;
		return { m3 - before, r.vaporKg, r.vaporJ, r.rejectedJ };
	}
};

// All faces see one frozen set of donors. Publish only after the last
// face. An incoming parcel cannot immediately leave via the next face.
inline void advect( const Column& donor, Incoming& debit, Incoming& credit, double m3, double preFluxM3 ) {
	if ( m3 == 0. )
		return;
	if ( !( m3 > 0. && preFluxM3 > 0. && m3 <= preFluxM3 * ( 1. + 1.e-12 ) &&
			donor.mobile.quantity.massKg > 0. && std::isfinite( preFluxM3 ) ) )
		throw std::domain_error( "Dry or invalid liquid flux" );
	double fraction = m3 / preFluxM3;
	if ( !( debit.leaving + fraction <= 1. + 1.e-12 ) )
		throw std::domain_error( "Multiple face withdrawals exceed donor" );
	fraction = std::min( fraction, 1. - debit.leaving );
	credit.add( donor.mobile.portion( fraction ), donor.mobileM3 * fraction );
	debit.leaving += fraction;
}
} // namespace orra::physics::basin
