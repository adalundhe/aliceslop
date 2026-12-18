#include "Game/Physics/EntrainedAir.hpp"
#include <cstdio>
using namespace orra;
using namespace orra::physics;
using namespace orra::physics::interface_air;
namespace {
void test( bool ok, const char* what ) {
	if ( !ok )
		throw std::runtime_error( what );
}
void audit() {
	unsigned count = 0;
	double error = 0;
	for ( const auto& liquid : resources::LiquidMaterial::all )
		for ( double kelvin : { 293.15, 311.15 } ) {
			const auto f = Fluid::at( liquids::evaluate( liquid, kelvin, 101325. ) );
			for ( double width : { 0., .06, .7, 1. } )
				for ( double depth : { 0., 1.e-6, .0005, .009 } )
					for ( double speed : { 0., .05, .2, .5, 3., 7.5, 18. } )
						for ( double r : { .0001, .0007, .0018 } ) {
							constexpr Yield law{ .1, .05, .3, .25, .35 };
							const double unit = .00002;
							const Input x{ depth, width, unit,
										   r,	  speed, .5 * f.densityKgM3 * unit * speed * speed };
							auto paid = collision( x, f, 9.80665, law );
							error = std::max( error, std::abs( paid.sum() - x.kineticJm2 ) );
							test( paid.captured.area >= 0 && paid.captured.metres >= 0 &&
									  paid.captured.metres <= depth &&
									  paid.waveJm2 <= x.kineticJm2 * law.outgoing &&
									  std::abs( paid.captured.area * f.tensionNm - paid.surfaceJm2 ) < 1e-12,
								  "Invalid interface work" );
							const Gas g{ paid.captured, {} };
							if ( !speed || !depth || !width )
								test( !g.volume() && !paid.waveJm2, "Dry splash" );
							else
								test( g.volume() > 0 && paid.waveJm2 > 0, "Lost a continuous impact" );
							auto split = g, whole = g;
							double lost = 0;
							for ( int j = 0; j < 120; j++ )
								lost += split.advance( f, depth, width, wetting::gravity, 1.18, 1. / 120., 2e-8,
													   0., .5 );
							const double removed =
								whole.advance( f, depth, width, wetting::gravity, 1.18, 1., 2e-8, 0., .5 );
							test( std::abs( g.volume() - ( lost + split.volume() ) ) < 1e-15 &&
									  std::abs( removed - lost ) < 1e-15 &&
									  std::abs( whole.coverage( width ) - split.coverage( width ) ) < 1e-11,
								  "Air lost on time partition" );
							test( whole.coverage( width ) <= width, "Foam outside wetted area" );
							++count;
						}
		}
	test( error < 1.e-12, "Doubled droplet energy" );
	printf( "Film-air interaction %u thermal, area, thickness and radius cases, max work error %.8g J/m2\n",
			count, error );
}
void wake() {
	const auto f = Fluid::at( liquids::evaluate( liquids::fresh, 293.15, 101325 ) );
	constexpr Yield y{ .015, .06, .24, .2, .75 };
	const Input s{ .001, .55, 1e-4, .00148, 5., 1.2 };
	auto hit = collision( s, f, wetting::gravity, y );
	Gas open{ hit.captured, {} }, shelter = open;
	double t = -1, peak = 0, worst = 0;
	for ( int tick = 0; tick <= 360; tick++ ) {
		const auto shifted = open.coverage( s.wetArea ), quiet = shelter.coverage( s.wetArea );
		if ( shifted > peak ) {
			t = tick / 120.;
			peak = shifted;
		}
		worst = std::max( worst, quiet - shifted );
		open.advance( f, s.projectedDepthM, s.wetArea, 9.80665, 1.18, 1. / 120, 2.e-7, 4.,
					  y.capMobilitySeconds );
		shelter.advance( f, s.projectedDepthM, s.wetArea, 9.80665, 1.18, 1. / 120, 0., 0.,
						 y.capMobilitySeconds );
	}
	printf(
		"Gas %.8g ml/m2, disturbance %.8g J/m2, peak projected area %.7g%% at %.3g s, loss separation %.6g%%\n",
		hit.captured.metres * 1e6, hit.waveJm2, 100 * peak, t, 100 * worst );
	fflush( stdout );
	test( peak > 0 && t > 0 && t < 3 && worst > 0 && open.coverage( s.wetArea ) < peak,
		  "No lag or separation" );
	const double old = shelter.volume();
	const double expired = shelter.advance( f, 0, 0, 9.80665, 1.2, .04, 0., 0., y.capMobilitySeconds );
	test( !shelter.volume() && expired == old, "Stranded foam on bare paving" );
}
} // namespace
int main() {
	audit();
	wake();
}
