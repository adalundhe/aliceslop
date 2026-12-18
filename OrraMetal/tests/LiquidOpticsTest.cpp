#include "Game/Lighting/Rays/LiquidOptics.hpp"
#include "Game/Lighting/Rays/Media.h"
#include <array>
#include <cstdio>
#include <stdexcept>
#include <limits>
#include <cmath>

namespace q = orra::lighting::refraction;
namespace p = orra::physics::liquids;
namespace m = engine::physics::thermo::catalog;
void require( bool ok, const char* reason ) {
	if ( !ok )
		throw std::logic_error( reason );
}
template <class F> void deny( F f ) {
	try {
		f();
	} catch ( const std::logic_error& ) {
		return;
	}
	throw std::logic_error( "Admitted invalid liquid appearance" );
}
double index( const p::Profile& a, double t, double pressure = p::atmospherePa ) {
	return q::resolve( a, p::evaluate( a, t, pressure ) ).inAir;
}
double rr( double n ) {
	const double x = n * q::standardAir;
	return ( x * x - 1. ) / ( x * x + 2. );
}
int main() {
	int count = 0;
	std::array<int, 4> models = {};
	double relative = 0.;
	for ( const auto& a : m::all ) {
		const auto& d = a.data;
		const double lo = p::sourceK( d.minK ), hi = p::sourceK( d.maxK );
		const double anchor = p::sourceK( d.referenceK );
		const double n = index( a, anchor );
		const auto state = p::evaluate( a, anchor, p::atmospherePa );
		std::printf( "Material %02x%02x, reference %.2f K %.7f, n %.6f %.6f %.6f at K %.2f %.2f %.2f, boiling "
					 "%.4f K or unmodelled zero\n",
					 unsigned( a.uuid.bytes[0] ), unsigned( a.uuid.bytes[1] ), anchor, n, index( a, lo ), n,
					 index( a, hi ), lo, anchor, hi, state.boilingK );
		if ( d.law == unsigned( p::Family::Expansion ) )
			require( std::abs( n - d.refractiveIndex ) < 1.e-12, "Non-aqueous reference changed" );
		for ( int tick = 0; tick <= 240; ++tick ) {
			const double k = std::lerp( lo, hi, double( tick ) / 240. );
			double prior = 1.;
			for ( double press : { 5.e4, 1.e5, p::atmospherePa, 2.e5, 1.e6, 2.e6 } ) {
				const auto s = p::evaluate( a, k, press );
				const auto light = q::resolve( a, s );
				require( std::isfinite( light.inAir ) && light.inAir > prior,
						 "Zero or reverse pressure response" );
				prior = light.inAir;
				++count;
				++models[int( light.model )];
				if ( d.law == unsigned( p::Family::Expansion ) ) {
					const double ratio = rr( light.inAir ) / rr( n );
					relative = std::max( relative, std::abs( ratio - s.densityKgM3 / state.densityKgM3 ) );
				}
			}
		}
		for ( double k : { 261.15, 273.15, 303.15 } )
			if ( k > lo && k < hi )
				require( std::abs( index( a, k - 1.e-5 ) - index( a, k + 1.e-5 ) ) < 2.e-7,
						 "Transition through refractive model discontinuous" );
		auto bad = state;
		bad.densityKgM3 = 0.;
		deny( [&] { q::resolve( a, bad ); } );
		bad = state;
		bad.kelvin = std::numeric_limits<double>::quiet_NaN();
		deny( [&] { q::resolve( a, bad ); } );
		bad = state;
		bad.pressurePa = 0.;
		deny( [&] { q::resolve( a, bad ); } );
	}
	require( relative < 1.e-12, "Constant specific refraction violated" );
	std::printf( "%d liquid states, R9 %d solution %d specific %d extension %d, residual %.8g\n", count,
				 models[0], models[1], models[2], models[3], relative );
	for ( int n : models )
		require( n > 0, "Unexercised optical branch" );
	for ( double t : { 0., 5., 10., 18., 23., 27., 30. } ) {
		const double k = t + 273.15;
		const double salt = index( m::Seawater, k ) - index( m::FreshWater, k );
		const double expected = ( .0001779 - 1.05e-6 * t + 1.6e-8 * t * t + .01155 / 589.3 ) * 35.;
		const auto mixed = p::evaluate( m::Seawater, k, p::atmospherePa );
		const double wrong = q::inAir( { k, mixed.densityKgM3 } ) - index( m::FreshWater, k );
		require( std::abs( salt - expected ) < 1.e-11 && std::abs( wrong - salt ) > .001,
				 "Salt counted twice" );
	}
	auto unsalted = m::Seawater.data;
	unsalted.salinityGkg = 0;
	const p::Profile dilute{ m::Seawater.uuid, unsalted };
	require( index( dilute, 293.15 ) == index( m::FreshWater, 293.15 ), "Material ID replaced composition" );
	const double ethanol = index( m::Ethanol, 300.15 );
	// PNNL 511579 pure ethanol, 27 C, 589 nm, 1.3578. Independent
	// check on the density approximation. No model fit to this row.
	std::printf( "27 C ethanol %.8f, PNNL 1.3578, error %+.6g, fixed reference error %+.6g\n", ethanol,
				 ethanol - 1.3578, m::Ethanol.data.refractiveIndex - 1.3578 );
	require( std::abs( ethanol - 1.3578 ) < std::abs( m::Ethanol.data.refractiveIndex - 1.3578 ),
			 "No improvement over constant ethanol index" );
	deny( [] { q::rescale( 1.4, 1.e5, 1. ); } );
	return 0;
}
