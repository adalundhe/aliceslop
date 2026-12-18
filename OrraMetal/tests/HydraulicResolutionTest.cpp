#include "Game/Physics/ReliefSite.hpp"
#include "Game/City/StreetBed.h"
#include "Resources/Generated/StreetGrate.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>
namespace {
using namespace orra;
using namespace orra::physics;
namespace D = drainage;
constexpr double g = 9.80665;
void check( bool b, const char* why ) {
	if ( !b )
		throw std::logic_error( why );
}
D::Transfer supply( double m3, double t = 0. ) {
	const auto& fresh = resources::LiquidMaterial::FreshWater;
	const auto rho = liquids::evaluate( fresh, 293.15, liquids::atmospherePa ).densityKgM3;
	auto medium = liquids::charge( fresh, 293.15, liquids::atmospherePa, rho * m3 );
	return { basin::Cohort::stamped( medium, t ), m3 };
}
struct Basin {
	double bed{};
	D::Transfer total{};
	unsigned receipts{};
	water::Head surface() const {
		return { bed + total.volumeM3, 1., .25 - total.volumeM3, 998., liquids::atmospherePa };
	}
	double operator()( const D::Transfer& v, double ) {
		check( v.volumeM3 > 0. && v.volumeM3 <= surface().capacityM3, "unpayable incident volume" );
		++receipts;
		D::Totals::count( total, v );
		return v.volumeM3;
	}
};
void clocked( const D::Spillway& survey, int hz, double rise, double open, double gravity, bool terminal ) {
	D::Interceptor d( survey );
	const auto& main = d.collector();
	const auto stock = survey.collector.shape.volume( survey.lip + rise );
	const auto grant = supply( stock );
	check( d.lateral( grant ), "metered chamber refused" );
	const double mass = main.liquid().mobile.quantity.massKg;
	const D::Emergency service{ open, 1., 1. };
	const D::Tail tide( water::Head{ -.07, 1., 0., 998., liquids::atmospherePa } );
	Basin low{ survey.bed };
	auto call = [&]( double t, double gravityAtOpening ) {
		d.advance(
			t, gravityAtOpening, service, [&] { return tide; }, low,
			[]( const D::Transfer&, double ) -> double { throw std::logic_error( "dry incline drained" ); } );
		check( d.seconds() == t, "unadvanced event clock" );
		const auto& q = d.totals();
		check( low.total.volumeM3 == q.toLow.volumeM3 &&
				   low.total.parcel.quantity.massKg == q.toLow.parcel.quantity.massKg,
			   "missing credit" );
		check( std::abs( q.fromLateral.parcel.quantity.massKg - d.heldKg() -
						 low.total.parcel.quantity.massKg ) < 2.e-9,
			   "unbalanced station inventory" );
		check( !q.fromRoad && !q.toHigh && !q.toRoad, "foreign transfer" );
		const auto& e = d.underway().energy;
		check( e.workJ >= 0. && std::abs( e.arrivingJ - e.workJ - e.arrestJ - e.liftJ ) < 1.e-10,
			   "unbalanced work" );
	};
	const bool resting = d.atRest( tide, gravity, service, low );
	for ( int i = 1; i <= 4 * hz; ++i ) {
		call( double( i ) / hz, gravity );
		if ( terminal ) {
			check( main.liquid().mobileM3 == stock && main.liquid().mobile.quantity.massKg == mass,
				   "changed terminal donor" );
			check( main.liquid().mobile.quantity.enthalpyJ == grant.parcel.quantity.enthalpyJ,
				   "terminal enthalpy changed" );
		}
	}
	std::printf( "Terminal %d Hz, bore %.6g, rise %.9g m, opening %.3g, g %.6g, rest %u, %u receipts %.17g m3, "
				 "pending %zu, work %.17g J, charged %.17g m3\n",
				 hz, survey.bore, rise, open, gravity, unsigned( resting ), low.receipts, low.total.volumeM3,
				 d.underway().parcels.size(), d.underway().energy.workJ, main.liquid().mobileM3 );
	if ( !terminal ) {
		check( !resting && low.receipts && main.liquid().mobileM3 < stock && low.total.volumeM3 > 0.,
			   "physically representable discharge suppressed" );
		return;
	}
	if ( !open || !rise ) {
		check( resting && !low.receipts && d.underway().parcels.empty(), "closed or unforced branch moved" );
		return;
	}
	check( resting && !low.receipts && d.underway().parcels.empty() && !d.underway().energy.arrivingJ,
		   "sub-resolution ghost charge" );
	const auto wake = supply( .001, 4. );
	check( d.lateral( wake ), "fresh work rejected" );
	check( !d.atRest( tide, g, service, low ), "retained station never woke" );
	for ( int i = 1; i <= 3 * hz; ++i )
		call( 4. + double( i ) / hz, g );
	check( low.total.parcel.birthKgS > 0. && low.total.volumeM3 > 1.e-6, "genuine recharge refused" );
	std::printf( "Renewed after 4 s, %.15g m3, %.12g J and %.15g kg s\n", low.total.volumeM3,
				 d.underway().energy.workJ, low.total.parcel.birthKgS );
}
// Compare the same positive request with different endpoints. Small
// deposits are legitimate when both changes can be represented.
void connection( const D::Spillway& s ) {
	constexpr double dt = 1. / 120.;
	const auto trickle = []( double, double ) { return 1.2e-18; };
	const auto initial = s.collector.shape.volume( s.lip + 1.e-12 );
	const auto base = s.pit.shape.bottomM;
	D::Storage above( s.collector, initial, 293.15, 0. ), pit( s.pit, 0., 293.15, 0. );
	const auto weir = [&]( double a, double b ) { return D::overflow( a - s.lip, b - s.lip, 4. * s.bore, g ); };
	const auto from = D::linkVolume( above, pit, s.lip, dt, weir );
	D::Storage small( s.pit, 1.e-11, 293.15, 0. ), full( s.collector, .01, 293.15, 0. ),
		empty( s.collector, 0., 293.15, 0. );
	const auto to = D::linkVolume( small, full, base, dt, trickle );
	const auto admitted = D::linkVolume( small, empty, base, dt, trickle );
	check( admitted > 0. && admitted < 1.e-19, "absolute discharge cutoff" );
	const auto prior = small.liquid().mobileM3;
	auto q = small.draw( admitted, base );
	check( small.liquid().mobileM3 < prior && empty.receive( q ) && empty.liquid().mobileM3 == admitted,
		   "representable transfer failed" );
	std::printf( "Endpoint donor %.17g, receiver %.17g, paid %.17g m3\n", from, to, admitted );
	check( !from && !to, "missed a non-representable endpoint" );
}
} // namespace
int main() {
	std::setvbuf( stdout, nullptr, _IONBF, 0 );
	const V2 xy = V2{ 35000.f, -10000.f } + environment::StormRelief::grate.xy;
	const double sill =
		.01 * ( double( street::profile( xy ).heightCm ) + resources::StreetGrate::TwinBank.data.lipCm );
	for ( bool narrow : { false, true } ) {
		auto s = D::surveyed( 101, sill );
		if ( narrow ) {
			const double skin = .02 * environment::StormRelief::wall;
			s.bore *= .5;
			s.collector.shape.pierM2 = ( s.bore + skin ) * ( s.bore + skin );
		}
		check( s.valid(), "survey invalid" );
		connection( s );
		for ( int hz : { 60, 120 } ) {
			clocked( s, hz, 0., 1., g, true );
			clocked( s, hz, .001, 0., g, true );
			clocked( s, hz, 1.e-12, 1., g, true );
			clocked( s, hz, 1.e-9, 1., g, false );
			clocked( s, hz, 1.e-3, 1., g, false );
			clocked( s, hz, 1.e-3, 1., 0., true );
		}
	}
}
