#include "Game/Physics/BasinExchange.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>
using namespace orra::physics;
namespace B = basin;
namespace M = engine::physics::thermo::catalog;
using namespace liquids;
void require( bool b, const char* s ) {
	if ( !b )
		throw std::logic_error( s );
}
void near( double a, double b, double eps, const char* s ) {
	if ( !( std::abs( a - b ) <= eps ) ) {
		std::fprintf( stderr, "%s %.16g vs %.16g\n", s, a, b );
		throw std::logic_error( s );
	}
}
int main() {
	constexpr double T = 293.15, P = 101325., g = 9.80665;
	const auto a = gas::ambient( 20, .5 ), wet = gas::ambient( 20, 1 );
	const auto clear = B::sky( a, 1., 0. );
	const auto dark = B::sky( a, -.1, 0. );
	const auto cloud = B::sky( a, 1., 1. );
	const auto overcast = B::sky( wet, 0., 1. );
	std::setvbuf( stdout, nullptr, _IONBF, 0 );
	near( clear.globalWm2, 1098. * std::exp( -.059 ), 1.e-8, "solar normal" );
	near( dark.globalWm2, 0., 0., "dark" );
	near( cloud.diffuseWm2, cloud.globalWm2, 1.e-10, "cloud" );
	near( overcast.longwaveWm2, 5.670374419e-8 * std::pow( T, 4 ), 1.e-8, "longwave" );
	const B::Patch open{ 2., 2., 6., g, { 1., 1., T } }, roof{ 2., 2., 6., g, { 0., 0., T } },
		thin{ 2., .001, 6., g, { 1., 1., T } }, shaded{ 2., 2., 6., g, { 0., 1., T } };
	auto calm = roof;
	calm.slipMps = 0.;
	double worstJ{}, worstKg{};
	int cases = 0;
	for ( const auto& p : M::all ) {
		const auto q = charge( p, T, P, 12. );
		auto v = advance( p, P, q ).phase;
		// Isolate thermal and vapor terms from a cold enclosure.
		const auto f = B::exchange( p, v, a, clear, open ), h = B::exchange( p, v, a, clear, roof ),
				   cold = B::exchange( p, v, a, clear, thin ), c = B::exchange( p, v, a, clear, calm ),
				   shadow = B::exchange( p, v, a, clear, shaded );
		require( f.shortwaveWm2 > shadow.shortwaveWm2 && shadow.shortwaveWm2 > h.shortwaveWm2,
				 "sun cone follows view" );
		require( h.incidentWm2 == 0 && std::abs( h.infraredWm2 ) < 1.e-8 && f.infraredWm2 < 0,
				 "longwave enclosure" );
		require( cold.shortwaveWm2 < f.shortwaveWm2 * .01 && cold.transmittedWm2 > f.transmittedWm2,
				 "energy reaches bed" );
		near( f.capacityKgM2s, h.capacityKgM2s, 1.e-15, "air crosses shade" );
		if ( p.data.vaporLaw )
			require( c.capacityKgM2s > 0 && f.capacityKgM2s > c.capacityKgM2s,
					 "wind relative to free convection" );
		else
			require( f.capacityKgM2s == 0 && c.capacityKgM2s == 0, "nonvolatile" );
		for ( auto& env : { a, wet, gas::ambient( -10, .9 ), gas::ambient( 41, .26 ) } )
			for ( auto& patch : { open, roof, thin, shaded, calm } )
				for ( double t : { .008333333333, 1., 20., 120., 600. } ) {
					const auto e = B::exchange( p, v, env, B::sky( env, .72, .08 ), patch );
					near( e.reflectedWm2 + e.shortwaveWm2 + e.transmittedWm2, e.incidentWm2, 2.e-10,
						  "radiation balance" );
					const auto demand = e.over( .24, t );
					const auto outcome = evaporate( p, P, q, demand.evaporationKg, demand.heatJ );
					const double loss = std::abs( q.massKg - outcome.retained.massKg - outcome.vaporKg );
					const double residual = std::abs( outcome.retained.enthalpyJ + outcome.vaporJ +
													  outcome.rejectedJ - q.enthalpyJ - demand.heatJ );
					require( q.saltKg == outcome.retained.saltKg, "salt cannot evaporate" );
					require( loss < 1.e-10 && residual < 2.e-6, "heat or mass" );
					worstJ = std::max( worstJ, residual );
					worstKg = std::max( worstKg, loss );
					++cases;
				}
		std::printf( "Liquid at 20 C %.6g Pa, 50%% RH %.9g kg/m2s in wind, %.9g kg/m2s still\n",
					 evaluate( p, T, P ).vaporPa, f.capacityKgM2s, c.capacityKgM2s );
	}
	const auto sample = [&]( const Profile& p, double k ) {
		return advance( p, P, charge( p, k, P, 1. ) ).phase;
	};
	const auto f20 = sample( fresh, T );
	const auto noFlux = B::exchange( fresh, f20, wet, overcast, open );
	near( noFlux.totalWm2(), 0., 1.e-8, "equilibrium" );
	near( noFlux.capacityKgM2s, 0., 1.e-13, "saturation" );
	const auto hot = B::exchange( fresh, sample( fresh, 323.15 ), a, clear, calm );
	const auto cool = B::exchange( fresh, sample( fresh, 280.15 ), a, clear, calm );
	const auto w = B::exchange( fresh, f20, a, clear, open );
	require( hot.sensibleWm2 < 0 && cool.sensibleWm2 > 0 && hot.capacityKgM2s > w.capacityKgM2s,
			 "free convection" );
	const auto salt = B::exchange( M::Seawater, sample( M::Seawater, T ), a, clear, open );
	require( w.capacityKgM2s > salt.capacityKgM2s, "salt depression of vapor activity" );
	auto constant = roof;
	constant.gravityMps2 = 0.;
	constant.slipMps = 0.;
	const auto conduction = B::exchange( fresh, sample( fresh, 323.15 ), a, clear, constant );
	near( conduction.sensibleWm2, -30. * .026 / constant.lengthM, 1.e-7, "conduction only" );
	const auto dry = B::exchange( fresh, {}, a, clear, open );
	require( !dry.totalWm2() && !dry.capacityKgM2s, "dry patch" );
	auto ice = advance( fresh, P, charge( fresh, 273.15, P, 1. ), -1.e6 ).phase;
	require( !ice.liquidKg && B::exchange( fresh, ice, a, clear, open ).capacityKgM2s == 0.,
			 "no unmodeled sublimation" );
	auto invalid = open;
	invalid.view.sun = 1.1;
	bool refused = false;
	try {
		B::exchange( fresh, f20, a, clear, invalid );
	} catch ( const std::invalid_argument& ) {
		refused = true;
	}
	require( refused, "bad sky" );
	std::printf(
		"%d heat balances residual %.9g J %.9g kg. Solar %.6g W/m2, admitted %.6g, still 50 C %.8g kg/m2s\n",
		cases, worstJ, worstKg, clear.globalWm2, w.shortwaveWm2, hot.capacityKgM2s );
}
