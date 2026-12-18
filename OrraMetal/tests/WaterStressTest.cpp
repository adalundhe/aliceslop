#include "Game/Physics/Fluid.hpp"
#include "Game/Physics/Air.hpp"
#include <cstdio>
#include <stdexcept>
#include <cmath>
#include <bit>
#include <algorithm>
using namespace orra;
using namespace orra::physics;
namespace {
void must( bool pass, const char* message ) {
	if ( !pass )
		throw std::runtime_error( message );
}
void near( double a, double b, double tol, const char* msg ) {
	if ( !( std::abs( a - b ) <= tol ) ) {
		std::fprintf( stderr, "%s %.12g vs %.12g tol %.12g\n", msg, a, b, tol );
		throw std::runtime_error( msg );
	}
}
constexpr V3 breeze{ 12, 0, 0 };
constexpr float air = 1.225f, rho = 1000.f;
constexpr FluidBox g{ 8, { -600, -90, -100 }, { 600, 90, 0 }, rho };
struct Cover {
	float opening{};
	bool blocked( V3 p ) const { return p.x >= opening; }
};
FluidWorld setup( float depth = 1.f, bool split = false, float density = rho ) {
	FluidWorld w;
	auto q = g;
	q.densityKgM3 = density;
	q.lowCm.z = -depth * 100;
	if ( split ) {
		FluidBox low = q, high = q;
		low.id = 34;
		low.highCm.x = high.lowCm.x = -49.f;
		FluidBox boxes[]{ high, low };
		must( w.setWater( boxes ), "Split channel" );
	} else
		must( w.setWater( { &q, 1 } ), "Initial channel" );
	return w;
}
constexpr float rootDrag = .038f;
constexpr double wind = 12.;
constexpr double referenceStress = air * rootDrag * rootDrag * wind * wind;
void verifySetup( float sign, float depth, bool split, float density, float end ) {
	auto w = setup( depth, split, density );
	w.setShelter( Cover{ end } );
	const auto v = w.balance();
	w.conditionWind( sign * breeze, earth, air );
	const auto start = w.digest();
	must( w.gridBoundCm() == 0, "First submission invented a prior" );
	auto branch = w;
	for ( int i = 0; i < 4800; ++i ) {
		w.step( earth );
		if ( i < 80 ) {
			branch.step( earth, []( int n, auto f ) {
				for ( int j = n - 1; j >= 0; --j )
					f( j );
			} );
			must( w.digest() == branch.digest(), "Dispatch order affected the waterline" );
		}
	}
	const auto b = w.balance();
	must( start != w.digest(), "Missing mechanical coupling" );
	near( v.liquidM3, b.liquidM3, 0, "Rest volume" );
	near( b.sprayM3 + b.runoffM3 + b.rainM3 + b.displacedM3, 0., 0., "Inferred water supply" );
	near( b.anomalyM3, 0., 2.e-8, "Internal conservation" );
	const auto at = [&]( float x ) { return w.sample( { x, 0, 0 } ).surfaceCm; };
	double measured = at( 520 ) - at( -520 );
	const double expected =
		double( std::min( 520.f, end ) + 520.f ) * sign * referenceStress / ( density * depth * ( -earth.z ) );
	near( measured, expected, 2.2e-4, "Downwind slope" );
	const float local = at( -49.001f ) - at( -48.999f );
	near( local, 0., 5.e-6, "Cell or parcel step" );
	if ( end == 0 )
		near( at( 450 ) - at( 110 ), 0., 1.e-5, "Undisturbed pressure in lee" );
	printf( "Column %+g m/s h %g m rho %g split %d end %g observed %.9g analytic %.9g mm, seam %.9g cm, "
			"deviation %.9g m3\n",
			sign * wind, depth, density, split, end, 10 * measured, 10 * expected, double( local ),
			b.anomalyM3 );
	const auto before = w.digest();
	w.setWind( { NAN, 0, 0 }, air );
	w.setWind( { 0, 1, 0 }, NAN );
	w.conditionWind( {}, earth, -1 );
	must( w.digest() == before, "Invalid wind accepted" );
	w.setWind( {}, air );
	const double initial = measured;
	int i = 0;
	for ( ; i < 14400 && w.needsStep( earth ); ++i )
		w.step( earth );
	must( i < 14400, "Wind wake refused to settle" );
	must( std::abs( at( 520 ) - at( -520 ) ) < std::abs( initial ) * .10,
		  "Sustained stored pressure after release" );
	near( w.balance().anomalyM3, 0., 2.e-8, "Settlement mass drift" );
}

void controls() {
	auto quiet = setup(), sealed = setup(), spectrum = setup(), coast = setup();
	sealed.setShelter( Cover{ -900 } );
	quiet.conditionWind( {}, earth, air );
	sealed.conditionWind( breeze, earth, air );
	spectrum.conditionWind( breeze, earth );
	coast.setWind( breeze, air );
	for ( int i = 0; i < 24; ++i ) {
		quiet.step( earth );
		sealed.step( earth );
		spectrum.step( earth );
		coast.step( earth );
	}
	must( !quiet.needsStep( earth ) && !sealed.needsStep( earth ), "Calm/roof kept solver awake" );
	must( quiet.gridBoundCm() == 0 && sealed.gridBoundCm() == 0, "Calm/roof moved water" );
	must( spectrum.windSample( {} ).variance > 0 && spectrum.gridBoundCm() == 0,
		  "Prescribed spectral control changed" );
	must( coast.gridBoundCm() > 0 && coast.sample( { 520, 0, 0 } ).surfaceCm > 0, "No finite response" );
	auto a = setup(), b = setup();
	a.setWind( breeze, air );
	b.setWind( breeze, air );
	b.shift( { 12500, -5000, 0 } );
	for ( int i = 0; i < 180; i++ ) {
		a.step( earth );
		b.step( earth );
	}
	for ( int i = -580; i < 580; i += 4 )
		near( a.sample( { float( i ), 0, 0 } ).surfaceCm, b.sample( { 12500.f + i, -5000, 0 } ).surfaceCm,
			  1.e-6, "Wind drift on rebase" );
	const V2 unit = water::shearM2s2( breeze.xy, rootDrag, air, rho );
	near( unit.x, referenceStress / rho, 6.e-11, "Stress divided by density" );
	printf( "Controls sea, lid, atmospheric, spectral, shift. Wind stress %.8g Pa. Column maximum at 200 ms "
			"%.8g mm\n",
			referenceStress, 10 * coast.gridBoundCm() );
}
} // namespace
int main() {
	try {
		controls();
		verifySetup( 1, 1, false, rho, 600 );
		verifySetup( -1, 1, false, rho, 600 );
		verifySetup( 1, .5, true, rho, 600 );
		verifySetup( 1, 1, true, 1080.f, 600 );
		verifySetup( 1, 1, false, rho, 0 );
		return 0;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "Wind load failed %s\n", e.what() );
		return 1;
	}
}
