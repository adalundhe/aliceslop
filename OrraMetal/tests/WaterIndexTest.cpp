#include "Game/Lighting/Rays/WaterIndex.h"
#include "Game/Lighting/Rays/Media.h"
#include "Game/Lighting/ParticleTable.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
using namespace orra;
namespace ri = orra::lighting::refraction;
static void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
template <typename F> void reject( F f ) {
	try {
		(void)f();
	} catch ( const std::domain_error& ) {
		return;
	}
	throw std::runtime_error( "Invalid material accepted" );
}
static void references() {
	// NISTIR 5078 table 3 (density precision retained explicitly), and
	// IAPWS R9-97 table 3. Density, not the pressure label, enters the RI.
	struct Point {
		double tempC, density, densityStep, n;
	};
	const Point data[] = { { 0., 999.84, .01, 1.334344 },		{ 100., .58967, .00001, 1.0001876 },
						   { 200., .46031, .00001, 1.0001456 }, { 500., .28046, .00001, 1.0000871 },
						   { 0., 1000.30, .01, 1.334494 },		{ 100., 958.77, .01, 1.318725 },
						   { 200., 4.8539, .0001, 1.0015359 },	{ 500., 2.8240, .0001, 1.0008773 },
						   { 0., 1004.82, .01, 1.335969 },		{ 100., 962.93, .01, 1.320084 },
						   { 200., 870.94, .01, 1.287891 },		{ 500., 30.478, .001, 1.0094939 },
						   { 0., 1045.28, .01, 1.349101 },		{ 100., 999.76, .01, 1.332057 },
						   { 200., 923.74, .01, 1.305191 },		{ 500., 528.28, .01, 1.170231 } };
	double peak = 0.;
	for ( const auto& p : data ) {
		auto n = [&]( double steps ) {
			return ri::absoluteIndex( { p.tempC + 273.15, p.density + p.densityStep * steps }, 589. );
		};
		const double d = p.n > 1.1 ? 1.e-6 : 1.e-7;
		if ( !( n( -.5 ) - d <= p.n && p.n <= n( .5 ) + d ) ) {
			std::printf( "failed T %g rho %g published %.9g actual %.9g range %.9g %.9g\n", p.tempC, p.density,
						 p.n, n( 0. ), n( -.5 ), n( .5 ) );
			throw std::runtime_error( "Refractive index reference" );
		}
		peak = std::max( peak, std::abs( n( 0. ) - p.n ) );
	}
	check( std::abs( ri::absoluteIndex( { 373.15, 958.77 }, 226.5 ) - 1.375622 ) < 3.e-6, "UV" );
	check( std::abs( ri::absoluteIndex( { 473.15, 870.94 }, 1013.98 ) - 1.281529 ) < 3.e-6, "IR" );
	std::printf( "RI reference %zu pairs + UV and IR. Peak n error %.9g with NIST table density rounding\n",
				 std::size( data ), peak );
}
static void controls() {
	const double nan = std::numeric_limits<double>::quiet_NaN();
	for ( auto s : { ri::WaterState{ 261., 999. },
					 { 774., 1. },
					 { 300., 1061. },
					 { 300., -.1 },
					 { nan, 999. },
					 { 300., nan } } ) {
		reject( [&] { return ri::absoluteIndex( s, 589. ); } );
	}
	for ( double nm : { 199., 1101., nan } )
		reject( [&] { return ri::absoluteIndex( { 293.15, 998.21 }, nm ); } );
	check( ri::absoluteIndex( { 500., 0. }, 200. ) == 1., "Dilute limit" );
	reject( [] { return ri::inAir( { 300., 0. } ); } );
	reject( [] { return ri::inAir( { 273.15, 999.84 }, 1.5 ); } );
	unsigned sampled = 0;
	for ( int t = 0; t <= 20; ++t )
		for ( int r = 0; r <= 32; ++r ) {
			const ri::WaterState s = { 261.15 + 25.6 * t, 1060. * r / 32 };
			double prior = 3.;
			for ( int nm = 200; nm <= 1100; nm += 5 ) {
				double n = ri::absoluteIndex( s, nm );
				check( n >= 1. && n <= prior, "Dispersion" );
				prior = n;
				++sampled;
			}
		}
	std::printf( "%u in-domain optical samples, zero-density and invalid inputs checked\n", sampled );
}

static void coupled() {
	auto bed = lighting::medium();
	auto drops = lighting::opticalTable();
	const auto& air = resources::Matter::Water.data;
	const auto& splash = resources::Matter::Spray.data;
	const auto original = bed;
	const auto source = drops;
	for ( auto state :
		  { ri::WaterState{ 273.15, 999.84 }, { 293.15, 998.21 }, { 373.15, 958.77 }, { 473.15, 870.94 } } ) {
		auto& rain = drops[air.materialSlot];
		const float n = static_cast<float>( ri::inAir( state ) );
		const float priorIndex = bed.scatterIor.w;
		const auto priorMoments = rain.drop;
		const auto priorWindow = bed.window;
		lighting::bindWater( bed, state );
		lighting::bindWater( rain, state );
		check( rain.attenuationIor.w == n && bed.scatterIor.w == n && n != priorIndex, "State binding" );
		check( simd_equal( bed.glassIor, original.glassIor ) &&
				   simd_equal( bed.bedThickness, original.bedThickness ) &&
				   simd_equal( bed.lossPhase, original.lossPhase ) &&
				   simd_equal( bed.scatterIor.xyz, original.scatterIor.xyz ),
			   "Other properties changed" );
		check( priorMoments.meanCosine != rain.drop.meanCosine && priorWindow.legs.x != bed.window.legs.x,
			   "Stale quadrature" );
		check( transport::dropMoments( n ).innerPower == rain.drop.innerPower, "Moment index mismatch" );
		check( simd_equal( bed.window.legs, water_column::skyWindow( n, bed.lossPhase.w ).legs ),
			   "Column index mismatch" );
		for ( unsigned i = 0; i < drops.size(); ++i )
			if ( i != air.materialSlot )
				check( simd_equal( drops[i].attenuationIor, source[i].attenuationIor ) &&
						   drops[i].drop.meanCosine == source[i].drop.meanCosine,
					   "Unrelated particle changed" );
		const auto f = transport::dielectric( 1.f, 1.f / n ).reflection;
		check( std::abs( f - std::pow( ( n - 1. ) / ( n + 1. ), 2. ) ) < 4.e-8, "Normal return" );
		std::printf( "%.2f K rho %.5f kg/m^3 n %.8f F0 %.8f spray %.8f\n", state.temperatureK,
					 state.densityKgM3, n, f, drops[splash.materialSlot].attenuationIor.w );
	}
	auto& cloud = drops[splash.materialSlot];
	const float last = bed.scatterIor.w;
	reject( [&] {
		lighting::bindWater( bed, { 900., 1. } );
		return 0;
	} );
	check( bed.scatterIor.w == last, "Rejected state modified window" );
	lighting::bindWater( cloud, { 473.15, 870.94 } );
	check( cloud.attenuationIor.w == last && cloud.drop.meanCosine == drops[air.materialSlot].drop.meanCosine,
		   "Matched spray" );
}
int main() {
	references();
	controls();
	coupled();
}
