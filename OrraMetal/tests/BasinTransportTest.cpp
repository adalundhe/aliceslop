#include "Game/Physics/BasinTransport.hpp"
#include <array>
#include <cstdio>
#include <stdexcept>
using namespace orra::physics;
using namespace basin;
namespace M = engine::physics::thermo::catalog;
constexpr double pa = liquids::atmospherePa;
static void check( bool x, const char* why ) {
	if ( !x )
		throw std::logic_error( why );
}
static void near( double x, double y, double e, const char* why ) {
	if ( !( std::abs( x - y ) <= e ) ) {
		std::fprintf( stderr, "%s %.17g %.17g %g\n", why, x, y, e );
		throw std::logic_error( why );
	}
}
using Bed = std::array<Column, 3>;
static Cohort total( const Bed& b ) {
	Cohort all{};
	for ( const auto& x : b )
		all += x.total();
	return all;
}
static void equal( const Cohort& a, const Cohort& b ) {
	near( a.quantity.massKg, b.quantity.massKg, 1.e-10, "mass lost" );
	near( a.quantity.saltKg, b.quantity.saltKg, 1.e-11, "salinity lost" );
	near( a.quantity.enthalpyJ, b.quantity.enthalpyJ, 2.e-5, "energy lost" );
	near( a.originalKg, b.originalKg, 1.e-10, "first fill lost" );
	near( a.birthKgS, b.birthKgS, 2.e-9, "age lost" );
}
static auto liquid( const liquids::Profile& p, double kg, double k ) {
	return liquids::Portion{ &p, liquids::charge( p, k, pa, kg ), pa,
							 liquids::evaluate( p, k, pa ).densityKgM3 };
}
int main() {
	// A thermal jet reaches a junction. The inlet and outlet fluxes
	// are physically simultaneous, even when submitted in reverse.
	const Column hot = Column::filled( M::Seawater, 320., pa, .001, 0. );
	const Column cold = Column::filled( M::FreshWater, 278., pa, .003, 1. );
	const Column dry = Column::filled( M::FreshWater, 290., pa, 0., 5. );
	const Bed start{ hot, cold, dry };
	const auto original = total( start );
	auto move = [&]( bool reverse ) {
		Bed b = start;
		std::array<Incoming, 3> delta{};
		auto a = [&] { advect( b[0], delta[0], delta[1], .0008, b[0].mobileM3 ); };
		auto c = [&] { advect( b[1], delta[1], delta[2], .0015, b[1].mobileM3 ); };
		if ( reverse ) {
			c();
			a();
		} else {
			a();
			c();
		}
		for ( int i = 0; i < 3; i++ ) {
			b[i].commit( delta[i] );
			b[i].equilibrate( M::FreshWater, pa );
		}
		equal( total( b ), original );
		near( b[2].kelvin, 278., 1.e-7, "instant heat teleport" );
		near( b[2].mobile.quantity.saltKg, 0., 0., "instant salt teleport" );
		near( b[2].mobile.age( 20. ), 19., 1.e-12, "new arrival reset age" );
		near( b[1].mobile.quantity.saltKg, .8 * hot.mobile.quantity.saltKg, 1.e-12, "inlet" );
		check( b[1].kelvin > 278. && b[1].kelvin < 320., "mixed temperature" );
		return b;
	};
	Bed b = move( false );
	const Bed reverse = move( true );
	for ( int i = 0; i < 3; ++i )
		equal( reverse[i].total(), b[i].total() );
	const double t = b[1].kelvin;
	for ( int step = 0; step < 4000; step++ ) {
		std::array<Incoming, 3> delta{};
		const int i = step % 2 ? 2 : 0;
		const int j = 2 - i;
		advect( b[i], delta[i], delta[1], b[i].mobileM3 * .18, b[i].mobileM3 );
		advect( b[1], delta[1], delta[j], b[1].mobileM3 * .05, b[1].mobileM3 );
		for ( int k = 0; k < 3; k++ ) {
			b[k].commit( delta[k] );
			b[k].equilibrate( M::FreshWater, pa );
			near( b[k].total().original(), 1., 1.e-12, "oscillation treated as renewal" );
		}
	}
	equal( total( b ), original );
	const auto rain = liquid( M::FreshWater, 1., 285. );
	const double before = b[1].massKg();
	b[1].arrive( M::Seawater, rain, 200. );
	b[1].equilibrate( M::Seawater, pa );
	near( b[1].mobile.original(), before / ( before + 1. ), 1.e-12, "external recharge" );
	near( total( b ).age( 260. ), 260. - ( original.birthKgS + 200. ) / ( original.quantity.massKg + 1. ),
		  2.e-10, "birth weighting" );
	bool incompatible = false, oversubscribed = false;
	const auto saved = b[1];
	try {
		b[1].arrive( M::FreshWater, liquid( M::Silicone20, 1., 298. ), 210. );
	} catch ( const std::invalid_argument& ) {
		incompatible = true;
	}
	check( incompatible, "unmodelled blend silently admitted" );
	equal( saved.total(), b[1].total() );
	{
		Incoming out{}, in{};
		advect( cold, out, in, .002, cold.mobileM3 );
		try {
			advect( cold, out, in, .002, cold.mobileM3 );
		} catch ( const std::domain_error& ) {
			oversubscribed = true;
		}
		check( oversubscribed, "overdraw" );
		near( in.M3, .002, 1.e-16, "failed delivery leaked mass" );
	}
	// A partly frozen site loses all mobile water. Its anchored
	// component remains at its original index until thawed.
	Column ice = dry;
	const double fusion = M::FreshWater.data.fusionJkg;
	const double k = liquids::freezing( M::FreshWater.data, pa );
	ice.arrive( M::FreshWater, liquid( M::FreshWater, 1., k ), 2. );
	const auto chill = ice.equilibrate( M::FreshWater, pa, { -.6 * fusion, 0. } );
	near( ice.iceFraction(), .6, 1.e-9, "latent heat" );
	check( chill.liquidM3 < 0., "mobile layer not debited" );
	Incoming in{}, out{};
	advect( ice, out, in, ice.mobileM3, ice.mobileM3 );
	ice.commit( out );
	near( ice.massKg(), .6, 1.e-10, "ice advected" );
	near( ice.mobileM3, 0., 0., "false liquid sheet" );
	ice.arrive( M::FreshWater, liquid( M::FreshWater, .2, k ), 15. );
	ice.equilibrate( M::FreshWater, pa, { .3 * fusion, 0. } );
	near( ice.fixed.quantity.massKg, .3, 1.e-10, "ice melted incorrectly" );
	near( ice.fixed.age( 100. ), 98., 1.e-10, "unchanged ice reset" );
	near( ice.mobile.age( 100. ), 100. - ( .2 * 15 + .3 * 2. ) / .5, 1.e-10, "melt cohort" );
	Column brine = hot;
	const auto q = brine.total().quantity;
	const auto change = brine.equilibrate( M::Seawater, pa, { 0., .002 } );
	near( change.vaporKg, .002, 1.e-12, "salt air" );
	near( brine.massKg() + change.vaporKg, q.massKg, 1.e-12, "vapor ledger" );
	near( brine.total().quantity.saltKg, q.saltKg, 1.e-12, "salt evaporated" );
	near( brine.total().quantity.enthalpyJ + change.vaporJ + change.rejectedJ, q.enthalpyJ, 1.e-8,
		  "latent debt" );
	for ( auto p :
		  { &M::Glycerol, &M::Ethanol, &M::Silicone20, &M::Silicone100, &M::FreshWater, &M::Seawater } ) {
		auto v = Column::filled( *p, 300., pa, .001, 0. );
		auto pre = v.total();
		const auto step = v.equilibrate( *p, pa, { 210., 0. } );
		check( v.kelvin > 300. && step.liquidM3 > 0., "thermal expansion missing" );
		near( v.total().quantity.enthalpyJ, pre.quantity.enthalpyJ + 210., 1.e-7, "calorimetry" );
		v.equilibrate( *p, pa, { -210., 0. } );
		equal( v.total(), pre );
		near( v.mobileM3, .001, 1.e-13, "thermal volume drift" );
	}
	std::printf( "Conserved 4000 opposite tides, 6 profiles. Junction %.9f K, first cohort %.9f after rain, "
				 "mixed age %.12fs, vapor %.9f kg, ice %.9f kg\n",
				 t, b[1].mobile.original(), total( b ).age( 260. ), change.vaporKg, ice.fixed.quantity.massKg );
}
