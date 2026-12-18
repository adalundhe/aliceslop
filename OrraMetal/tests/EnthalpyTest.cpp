#include "Engine/Physics/Thermo/Enthalpy.hpp"
#include <stdexcept>
#include <cstdio>
#include <cmath>
#include <numbers>
#include <limits>
#include <algorithm>
namespace {
using namespace engine::physics::thermo;
namespace L = engine::physics::thermo::catalog;
void need( bool x, const char* issue ) {
	if ( !x )
		throw std::logic_error( issue );
}
double worstHeat = 0, worstMass = 0, worstState = 0, worstT = 0, worstCp = 0;
int evaluations = 0, roundTrips = 0;
void near( double x, double y, double tol, const char* issue ) {
	if ( !( std::abs( x - y ) <= tol ) ) {
		std::fprintf( stderr, "%s: %.17g vs %.17g error %.17g tol %.17g\n", issue, x, y, x - y, tol );
		throw std::logic_error( issue );
	}
}
void balance( const Profile& p, double pa, Charge before, double heat, const Exchange& e ) {
	++evaluations;
	const auto& q = e.retained;
	const auto& st = e.phase;
	const double scale = std::max( 1.e-17, before.massKg );
	need( q.massKg >= 0 && q.saltKg >= 0 && e.vaporKg >= 0 && st.liquidKg >= 0 && st.iceKg >= 0 &&
			  std::isfinite( e.vaporJ + e.rejectedJ ),
		  "Negative phase" );
	near( before.massKg, q.massKg + e.vaporKg, 4.e-15 * scale, "Mass" );
	worstMass = std::max( worstMass, std::abs( before.massKg - q.massKg - e.vaporKg ) / scale );
	near( before.saltKg, q.saltKg, 0., "Salt transfer" );
	near( q.massKg, st.liquidKg + st.iceKg, 4.e-15 * scale, "Mobile" );
	near( q.saltKg, st.liquidKg * .001 * st.salinityGkg, 2.5e-9 * scale, "Brine" );
	near( q.enthalpyJ, st.liquidKg * st.liquidJkg + st.iceKg * st.iceJkg, 8.e-8 * scale, "Storage" );
	const double h = q.enthalpyJ + e.vaporJ + e.rejectedJ;
	worstHeat = std::max( worstHeat, std::abs( h - ( before.enthalpyJ + heat ) ) / scale );
	near( h, before.enthalpyJ + heat, 4.e-8 * scale, "Energy" );
	if ( st.liquidKg > 0. ) {
		const auto at = atPhase( p, pa, st );
		need( at.densityKgM3 > 0. && at.kelvin + 1.e-8 >= at.freezingK &&
				  ( !at.vaporCurve() || at.kelvin <= at.boilingK + 1.e-8 ),
			  "Equilibrium temperature" );
		if ( st.iceKg > 0. )
			near( st.kelvin, at.freezingK, 1.e-8, "Melt plateau" );
		const auto self = advance( p, pa, q );
		worstState = std::max( worstState, std::abs( self.phase.liquidKg - st.liquidKg ) / scale );
		near( self.phase.liquidKg, st.liquidKg, 2.e-9 * scale, "Repeat changed mass" );
		near( self.phase.kelvin, st.kelvin, 2.e-7, "Repeat changed temperature" );
	}
}
void grid() {
	for ( const auto& p : L::all ) {
		for ( double pressure : { 53000., 101325., 183000., 3.e6 } ) {
			const auto& d = p.data;
			const double hi = sourceK( d.maxK ), lo = sourceK( d.minK );
			const auto boilingK = boiling( d, pressure );
			for ( int i = 0; i <= 100; ++i ) {
				auto k = std::lerp( lo, hi, i * .01 );
				const auto bare = evaluate( p, k, pressure );
				if ( k > lo + .01 && k < hi - .01 ) {
					const double estimate = ( enthalpy::sensible( d, k + .001, pressure ) -
											  enthalpy::sensible( d, k - .001, pressure ) ) /
											.002;
					worstCp = std::max( worstCp, std::abs( bare.cpJkgK - estimate ) );
					near( bare.cpJkgK, estimate, 2.e-5, "dH/dT" );
				}
				if ( k < bare.freezingK || ( boilingK > 0 && k > boilingK ) )
					continue;
				const double amount = .01253456;
				const auto added = charge( p, k, pressure, amount );
				auto v = advance( p, pressure, added );
				balance( p, pressure, added, 0., v );
				near( v.phase.kelvin, k, 2.e-8, "Recovered" );
				worstT = std::max( worstT, std::abs( v.phase.kelvin - k ) );
				++roundTrips;
			}
			for ( double kg : { 1.e-8, .112, 22.53, 123400. } ) {
				const auto sample = charge( p, sourceK( d.referenceK ), pressure, kg );
				for ( int j = -13; j <= 15; ++j ) {
					const auto heat = kg * double( j ) * 58951.;
					balance( p, pressure, sample, heat, advance( p, pressure, sample, heat ) );
				}
				for ( double fraction : { 0., .00001, .01, .2, .61, .99, 1., 2. } ) {
					for ( double specific : { -5.e5, -4.e4, 0., 3.e4, 1.9e5, 3.1e6 } ) {
						const double heat = specific * kg;
						auto e = evaporate( p, pressure, sample, kg * fraction, heat );
						balance( p, pressure, sample, heat, e );
						if ( !d.vaporLaw )
							near( e.vaporKg, 0., 0., "Volatile oil" );
					}
				}
			}
		}
		std::printf( "Phase %02x%02x %d valid round trips %d balances %.9g J/kg\n", p.uuid.bytes[0],
					 p.uuid.bytes[1], roundTrips, evaluations, worstHeat );
	}
}
void switches() {
	constexpr double p = 101325.;
	const auto w = charge( L::FreshWater, 293.15, p, 1. );
	const auto sea = charge( L::Seawater, 293.15, p, 1. );
	const auto cool = charge( L::FreshWater, freezing( L::FreshWater.data, p ), p, 1. );
	const auto bubble = charge( L::FreshWater, boiling( L::FreshWater.data, p ), p, 1. );
	const double fusion = L::FreshWater.data.fusionJkg;
	const auto slush = advance( L::FreshWater, p, cool, -.5 * fusion );
	near( slush.phase.iceKg, .5, 1.e-11, "Half frozen" );
	const auto thaw = advance( L::FreshWater, p, slush.retained, .5 * fusion );
	near( thaw.phase.liquidKg, 1., 1.e-11, "Thaw" );
	const auto freeze = advance( L::Seawater, p, sea, -119000. );
	need( freeze.phase.salinityGkg > 35. && freeze.phase.iceKg > 0. &&
			  freeze.phase.kelvin < freezing( L::Seawater.data, p ),
		  "Lost brine" );
	const double latent = atPhase( L::FreshWater, p, advance( L::FreshWater, p, bubble ).phase ).latentJkg;
	const auto boiled = advance( L::FreshWater, p, bubble, .25 * latent );
	near( boiled.vaporKg, .25, 1.e-12, "Steam" );
	const auto fuel = advance( L::Ethanol, p, charge( L::Ethanol, 293.15, p, 1. ), 200000. );
	const auto aqueous = advance( L::FreshWater, p, w, 200000. );
	need( fuel.vaporKg > 0. && aqueous.vaporKg == 0., "Boiling point distinctions" );
	const auto above = advance( L::FreshWater, p, w, 350000. );
	const auto below = advance( L::FreshWater, p + 20000., w, 350000. );
	need( above.vaporKg > 0. && below.vaporKg == 0., "Pressure did not delay boiling" );
	const auto loss = evaporate( L::FreshWater, p, w, .001 );
	near( loss.vaporKg, .001, 1.e-13, "Evaporation demand" );
	need( loss.phase.kelvin < 293.15 && loss.vaporJ > 2400., "Evaporation did not cool" );
	const auto vapor = evaporate( L::FreshWater, p, w, 2., 4.e6 );
	need( vapor.vaporKg == 1. && vapor.retained.massKg == 0. && vapor.rejectedJ > 0., "Dry-out" );
	auto mix = charge( L::FreshWater, 275.15, p, .7 );
	mix += charge( L::FreshWater, 364.15, p, .3 );
	auto mixed = advance( L::FreshWater, p, mix );
	need( std::abs( mixed.phase.kelvin - ( 275.15 * .7 + 364.15 * .3 ) ) > .002, "Mixed by temperature" );
	int refused = 0;
	for ( int i = 0; i < 5; ++i ) {
		try {
			if ( i == 0 )
				advance( L::FreshWater, p, { 1, .1, 3 } );
			if ( i == 1 )
				evaporate( L::FreshWater, p, w, -1 );
			if ( i == 2 )
				advance( L::Ethanol, p, sea );
			if ( i == 3 )
				advance( L::FreshWater, p, {}, std::numeric_limits<double>::quiet_NaN() );
			if ( i == 4 )
				advance( L::FreshWater, p, { 0., 0., 1. } );
		} catch ( const std::logic_error& ) {
			++refused;
		}
	}
	need( refused == 5, "Accepted bad inventory" );
	std::printf( "Solvent 1kg 20C discharges at +350kJ %.8g kg vs %.8g depth; -1g evaporated %.8g K %.8g J; "
				 "freeze seawater %.9g kg ice %.8g g/kg %.6g K; mixed %.9g K\n",
				 above.vaporKg, below.vaporKg, loss.phase.kelvin, loss.vaporJ, freeze.phase.iceKg,
				 freeze.phase.salinityGkg, freeze.phase.kelvin, mixed.phase.kelvin );
}
} // namespace
int main() {
	std::setvbuf( stdout, nullptr, _IONBF, 0 );
	grid();
	switches();
	std::printf( "Enthalpy %d balances, %d temperatures. Worst %.8g J/kg %.8g relative mass %.8g phase %.9g K "
				 "dH/dT %.8g J/kg/K\n",
				 evaluations, roundTrips, worstHeat, worstMass, worstState, worstT, worstCp );
}
