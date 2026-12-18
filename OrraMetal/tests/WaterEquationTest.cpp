#include "Engine/Physics/Thermo/WaterEquation.hpp"
#include <cstdio>
#include <cmath>
#include <stdexcept>
using namespace engine::physics::thermo;
void closeValue( double a, double b, double absolute ) {
	if ( !( std::abs( a - b ) <= absolute ) ) {
		std::fprintf( stderr, "Reference discrepancy %.13g expected %.13g limit %.8g\n", a, b, absolute );
		throw std::logic_error( "Reference value outside reported precision" );
	}
}
int main() {
	struct Reference {
		double K, rho, cp, sound, muMicro, heat, vp;
	};
	constexpr Reference t[] = {
		{ 260., 997.068360, 4300.17472, 1324.87258, 3058.36075, .515628010, -5.82096820 },
		{ 298.15, 997.047013, 4181.44618, 1496.69922, 889.996774, .606502308, -4.53803340 },
		{ 375., 957.009710, 4217.74697, 1541.46611, 276.207245, .677913788, -5.15666528 } };
	for ( auto p : t ) {
		auto r = ordinary::reference( p.K );
		closeValue( 1 / r.specificM3Kg, p.rho, 5.1e-7 );
		closeValue( r.cpJkgK, p.cp, 5.1e-6 );
		closeValue( r.soundMps( p.K ), p.sound, 5.1e-6 );
		closeValue( r.viscosityPaS * 1.e6, p.muMicro, 5.1e-6 );
		closeValue( r.conductivityWmK, p.heat, 5.1e-10 );
		closeValue( r.dVdP * 1.e13, p.vp, 5.1e-9 );
		printf( "SR6 %.3f K rho %.8f cp %.8f sound %.8f viscosity %.9g conductivity %.8f bulk %.7f GPa\n", p.K,
				1 / r.specificM3Kg, r.cpJkgK, r.soundMps( p.K ), r.viscosityPaS, r.conductivityWmK,
				r.isothermalPa() * 1.e-9 );
	}
	closeValue( ordinary::saturation( 373.15 ).pa, 101418., 2. );
	closeValue( ordinary::boilingK( 101325. ), 373.124, 0.002 );
	closeValue( ordinary::latentJkg( 373.15 ), 2256400., 500. );
	closeValue( ordinary::latentJkg( 273.16 ), 2500910., 500. );
	closeValue( ordinary::reference( 293.15 ).tensionNm, .07274, .00001 );
	closeValue( ordinary::reference( 373.15 ).tensionNm, .05891, .00001 );
	double worst = 0;
	for ( int i = 0; i <= 20000; ++i ) {
		double k = 273.16 + ( 646.90 - 273.16 ) * i / 20000.;
		auto s = ordinary::saturation( k );
		double t0 = ordinary::boilingK( s.pa );
		worst = std::max( worst, std::abs( t0 - k ) );
		if ( !( s.dpdT > 0 && ordinary::latentJkg( k ) > 0 ) )
			throw std::logic_error( "Invalid phase curve" );
	}
	closeValue( worst, 0., 2.e-8 );
	for ( double p : { 60000., 101325., 120930., 200000., 1000000. } ) {
		const auto k = ordinary::boilingK( p );
		printf( "Boil %.0f Pa %.6f C latent %.3f kJ/kg\n", p, k - 273.15, .001 * ordinary::latentJkg( k ) );
	}
	printf( "20001 phase inverses worst %.8g K\n", worst );
}
