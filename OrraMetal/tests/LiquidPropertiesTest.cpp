#include "Engine/Physics/Thermo/LiquidProperties.hpp"
#include <cstdio>
#include <array>
#include <stdexcept>
using namespace engine::physics::thermo;
namespace material = engine::physics::thermo::catalog;
namespace {
void require( bool condition, const char* message ) {
	if ( !condition )
		throw std::logic_error( message );
}
void agrees( double a, double b, double absolute, const char* message ) {
	if ( !( std::abs( a - b ) <= absolute ) ) {
		std::fprintf( stderr, "%s %.13g expected %.13g tolerance %.9g\n", message, a, b, absolute );
		throw std::logic_error( "Liquid law disagrees with reference" );
	}
}
void rejects( auto fun ) {
	try {
		fun();
	} catch ( const std::logic_error& ) {
		return;
	}
	throw std::logic_error( "Accepted invalid liquid state" );
}
void show( const char* name, const Profile& p, double k ) {
	const auto x = evaluate( p, k, atmospherePa );
	auto h = head( x, 2., 9.80665 );
	std::printf( "%s %.2f K rho %.6f kg/m3 mu %.6f mPa s sigma %.8f N/m cp %.2f J/kg/K k %.6f W/m/K alpha %.8e "
				 "nu %.8e gauge2m %.6f Pa phase K %.5f %.5f\n",
				 name, k, x.densityKgM3, x.viscosityPaS * 1000., x.tensionNm, x.cpJkgK, x.conductivityWmK,
				 x.diffusivityM2S(), x.kinematicM2S(), h.gaugePa, x.freezingK, x.boilingK );
}
} // namespace
int main() {
	std::setvbuf( stdout, nullptr, _IONBF, 0 );
	constexpr auto g = 9.80665;
	for ( double k : { 293.15, 298.15, 343.15 } ) {
		show( "fresh", fresh, k );
		show( "saline", material::Seawater, k );
		show( "ethanol", material::Ethanol, k );
		show( "glycerol", material::Glycerol, k );
		show( "silicone20", material::Silicone20, k );
		show( "silicone100", material::Silicone100, k );
	}
	auto x = evaluate( fresh, 293.15, atmospherePa );
	auto hot = evaluate( fresh, 373.15, atmospherePa );
	auto sea = evaluate( material::Seawater, 298.15, atmospherePa );
	auto gly = evaluate( material::Glycerol, 293.15, atmospherePa );
	auto et = evaluate( material::Ethanol, 293.15, atmospherePa );
	auto h = head( x, 2., g );
	agrees( x.densityKgM3, 998.207, .01, "IAPWS atmospheric liquid" );
	agrees( x.viscosityPaS, .0010016, 2.e-7, "dynamic viscosity" );
	agrees( x.capillaryLengthM( g ), .002726, 2.e-6, "capillary length" );
	agrees( x.prandtl(), 7., .02, "Prandtl" );
	require( hot.superheated() && !evaluate( fresh, 373.15, h.absolutePa ).superheated(),
			 "Pressure and boiling" );
	require( evaluate( fresh, 272., atmospherePa ).belowFusion() &&
				 !evaluate( material::Seawater, 272., atmospherePa ).belowFusion(),
			 "Salt and freezing" );
	agrees( sea.tensionNm, .073068674787, 1.e-12, "IAPWS G14-19 25C" );
	agrees( evaluate( material::Seawater, 353.15, atmospherePa ).tensionNm, .063910806802, 1.e-12,
			"IAPWS G14-19 80C" );
	agrees( sea.freezingK, 271.24, .02, "Practical salinity freezing" );
	agrees( sea.densityKgM3, 1023.34, 1.03, "Seawater density" );
	agrees( sea.cpJkgK, 4000., 15., "Seawater cp" );
	agrees( sea.boilingK, 373.64, .05, "Seawater boiling" );
	agrees( et.viscosityPaS, .001186, 1.e-9, "Ethanol 293.15 K" );
	agrees( et.boilingK, 351.45, .15, "Ethanol saturation" );
	agrees( evaluate( material::Ethanol, 343.15, atmospherePa ).viscosityPaS, .000499, 1.e-8,
			"Ethanol at fit end" );
	agrees( evaluate( material::Ethanol, 323.15, atmospherePa ).viscosityPaS, .000688, .000018,
			"Ethanol fit interior" );
	agrees( gly.viscosityPaS, 1.41383, .0001, "Glycerol viscosity" );
	agrees( evaluate( material::Glycerol, 298.16, 1363000. ).densityKgM3, 1258.7, .5, "Pressurized glycerol" );
	for ( auto* p : { &material::Silicone20, &material::Silicone100 } ) {
		auto s = evaluate( *p, 298.15, atmospherePa );
		agrees( s.kinematicM2S() * 1.e6, p == &material::Silicone20 ? 20. : 100., 1.e-5, "Nominal grade" );
		const auto vtc = 1. - evaluate( *p, 372.15, atmospherePa ).kinematicM2S() /
								  evaluate( *p, 311.15, atmospherePa ).kinematicM2S();
		agrees( vtc, p == &material::Silicone20 ? .59 : .60, 1.e-6, "Grade VTC" );
		require( !s.solidCurve() && !s.vaporCurve() && !s.belowFusion() && !s.superheated(),
				 "Missing grade phase" );
	}
	int checks = 0;
	double residual = 0;
	for ( auto& p : material::all ) {
		const double low = sourceK( p.data.minK ), high = sourceK( p.data.maxK );
		for ( int j = 0; j <= 220; ++j ) {
			const double t = j == 220 ? high : low + ( high - low ) * ( j / 220. );
			const auto s = evaluate( p, t, atmospherePa );
			require( s.prandtl() > 0 && std::isfinite( s.prandtl() ), "Liquid transport" );
			for ( double z : { 0., 1.e-8, .001, .2, 2., 20., 200. } ) {
				const auto d = head( s, z, g );
				agrees( d.gaugePa, d.columnKgM2 * g, 2.e-15 * std::max( 1.e-18, d.gaugePa ),
						"Head equals column weight" );
				agrees( d.densityKgM3, evaluate( p, t, d.absolutePa ).densityKgM3, 2.e-10, "Density at depth" );
				const auto pressure = head( s, z * .4, g );
				const auto end = head( evaluate( p, t, pressure.absolutePa ), z * .6, g );
				const double e = std::abs( end.absolutePa - d.absolutePa );
				residual = std::max( residual, e );
				agrees( e, 0, 3.e-9, "Head split invariance" );
				++checks;
			}
			if ( s.vaporPa >= 1600. && s.vaporPa <= 1.e7 && t >= 273.16 )
				agrees( boiling( p.data, s.vaporPa ), t, 2.e-7, "Inverse boiling" );
		}
		rejects( [&] { evaluate( p, low - .001, atmospherePa ); } );
		rejects( [&] { evaluate( p, high + .001, atmospherePa ); } );
	}
	auto invalidData = fresh.data;
	invalidData.viscosityPaS = 0;
	Profile invalid{ fresh.uuid, invalidData };
	rejects( [&] { evaluate( invalid, 293.15, atmospherePa ); } );
	rejects( [&] { evaluate( fresh, NAN, atmospherePa ); } );
	rejects( [&] { evaluate( fresh, 293.15, 0 ); } );
	rejects( [&] { head( x, -.2, g ); } );
	rejects( [&] { head( x, 16000., g ); } );
	require( head( x, 2., 0 ).gaugePa == 0 && head( x, 2., 0 ).columnKgM2 > 0 &&
				 std::isinf( x.capillaryLengthM( 0. ) ),
			 "Zero gravity" );
	printf( "Pressure %d columns 0..200m split residual %.9g Pa gauge depths 0.001/0.2/2m %.6f %.6f %.6f Pa 2m "
			"boiling %.6f C\n",
			checks, residual, head( x, .001, g ).gaugePa, head( x, .2, g ).gaugePa, h.gaugePa,
			boiling( fresh.data, h.absolutePa ) - 273.15 );
}
