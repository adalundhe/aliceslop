#include "Game/Physics/SurfaceLiquid.hpp"
#include <cstdio>
using namespace orra;
using namespace orra::physics;
using namespace orra::physics::wetting;
namespace {
void need( bool check, const char* message ) {
	if ( !check )
		throw std::runtime_error( message );
}
void near( double a, double b, double epsilon, const char* reason ) {
	if ( !( std::abs( a - b ) <= epsilon ) ) {
		fprintf( stderr, "%s actual %.15g wanted %.15g tolerance %.3g\n", reason, a, b, epsilon );
		throw std::runtime_error( reason );
	}
}
auto fluid( const liquids::Profile& p, double k = 293.15 ) {
	return Fluid::at( liquids::evaluate( p, k, liquids::atmospherePa ) );
}
void tractionCases() {
	const auto water = fluid( liquids::fresh );
	double best = 0;
	for ( const auto& p : resources::LiquidMaterial::all )
		for ( double t : { 293.15, 313.15 } ) {
			const auto f = fluid( liquids::fromAsset( p ), t );
			const auto q = regime( f, .05, .002, gravity );
			near( q.reynolds * q.capillary, q.weber, 1.e-12, "Interface force scale" );
			const auto wave = f.mode( 130., .09, gravity );
			need( wave.decayPerS >= 0 && wave.omega >= 0 && std::isfinite( wave.groupMps ),
				  "Nonphysical surface mode" );
			for ( double depth : { .00005, .0005, .005, .02 } )
				for ( double n : { 0., .012, .021, .036 } )
					for ( double support : { -.75, 0., 1.25 } )
						for ( double speed : { -1.2, -.001, 0., .001, 1.2 } ) {
							const double dt = 1. / 120;
							const auto r = slip( f, depth, support + speed, support, gravity, n, dt );
							const double m = depth * f.densityKgM3;
							const double diff =
								.5 * m *
								( ( support + speed ) * ( support + speed ) - r.velocityMps * r.velocityMps );
							const double expect = r.dissipatedJm2 + r.bedImpulseNsM2 * support;
							best = std::max( best, std::abs( diff - expect ) );
							near( diff, expect, 2.e-12, "Moving support work" );
							need( r.dissipatedJm2 >= -1.e-14 &&
									  std::abs( r.velocityMps - support ) <= std::abs( speed ) + 1.e-14,
								  "Friction added slip" );
							near( r.shearPa, shearPa( f, depth, r.velocityMps - support, gravity, n ), 1.e-8,
								  "Shear reaction" );
							if ( speed == 0 )
								need( !r.dissipatedJm2 && !r.bedImpulseNsM2, "Co-motion drag" );
						}
		}
	auto warmed = fluid( liquids::fresh, 333.15 );
	auto thick = fluid( liquids::fromAsset( resources::LiquidMaterial::Glycerol ) );
	auto after = []( Fluid f, double h, double n ) {
		return slip( f, h, .5, 0., gravity, n, .025 ).velocityMps;
	};
	need( after( warmed, .0002, 0. ) > after( water, .0002, 0. ) &&
			  after( water, .0002, 0. ) > after( thick, .0002, 0. ),
		  "Temperature / viscosity decoupled" );
	need( after( water, .002, .021 ) < after( water, .002, .013 ), "Same friction on rough and finished face" );
	printf( "Twelve fluid states. Moving-bed work residual %.8g J/m2. Relative speed after 25ms thin %.8g warm "
			"%.8g viscous %.8g n=.013 %.8g n=.021 %.8g\n",
			best, after( water, .0002, 0. ), after( warmed, .0002, 0. ), after( thick, .0002, 0. ),
			after( water, .002, .013 ), after( water, .002, .021 ) );
}
void contact() {
	const auto f = fluid( liquids::fresh );
	auto a = Angles::degrees( 72, 30 );
	double width = .002;
	double cap = a.retentionNm( f ) * width;
	need( front( a, f, cap * .9, width ).branch == Branch::Pinned &&
			  front( a, f, cap * 1.1, width ).branch == Branch::Advancing &&
			  front( a, f, -cap * 1.1, width ).branch == Branch::Receding,
		  "Contact line direction" );
	need( a.suctionPa( f, .0001, true ) > 0 && Angles::degrees( 120, 110 ).suctionPa( f, .0001, true ) < 0,
		  "Capillary entry pressure" );
	auto wet = Porous::make( .04, .2, .1, .065, .025, 0., f );
	auto slow = wet.condition( f, fluid( liquids::fromAsset( resources::LiquidMaterial::Glycerol ) ), gravity );
	auto pore = divide( wet, .01, 0, 10 );
	need( pore.poreM > divide( slow, .01, 0, 10 ).poreM, "Identical capillary time" );
	double previous = 0;
	for ( int i = 0; i < 1200; i++ ) {
		auto q = divide( wet, .01, previous, 1. / 120 );
		previous = q.poreM;
		near( q.sumM(), .01, 1.e-15, "Pore budget" );
	}
	near( previous, pore.poreM, 1.e-13, "Capillary step dependence" );
	auto blocked = Porous::make( .01, .2, .1, .03, .05, 5.e-6, f );
	const auto z = divide( blocked, .01, .002, 1., 0 );
	const auto v = divide( blocked, .01, .002, 1. );
	near( z.percolatedM, 0, 0, "Blocked backing" );
	near( v.sumM(), .01, 1.e-14, "Porous drainage" );
	near( v.percolatedM, 5.e-6, 1.e-14, "Paid through flow" );
	need( !divide( blocked, 0, .002, 1. ).sumM(), "Phantom retained liquid" );
	printf( "Capillary fill %.7gmm contact threshold %.8gN\n", pore.poreM * 1000, cap );
}
void transport() {
	const auto water = fluid( liquids::fresh );
	Grain gravel{ .0002, 2650, .14, .1, .05, 5 };
	Stock bed{ .3, .05, 0 };
	const auto initial = bed.total();
	auto s = bed.exchange( gravel, water, gravity, .001, .25, 10, .1, 1. );
	near( s.workJm2, .1, 1.e-12, "Energy cap" );
	need( !s.detached && s.resuspended > 0, "Skipped loose layer" );
	Stock other;
	other.suspended += bed.transport( .5 );
	auto first = other.suspended;
	other.exchange( gravel, water, gravity, .001, .35, .09, 0, .4 );
	need( other.suspended == first, "Deposit in transport range" );
	other.exchange( gravel, water, gravity, .001, .35, 0., 0, .4 );
	need( other.loose > 0. && other.loose <= first, "No deposition" );
	const auto paid = bed.exchange( gravel, water, gravity, .002, 1., 2., 1., 2. );
	need( paid.detached > 0. && paid.workJm2 <= 1. + 1e-14, "No paid erosion" );
	other.suspended += bed.transport( 1. );
	other.exchange( gravel, water, gravity, 0., 0., 0., 0., 0. );
	need( !other.suspended && other.loose > first, "Lost dry grains" );
	near( initial, bed.total() + other.total(), 1e-13, "Mass across sites" );
	printf( "Settling %.7gm/s, loose %.7g remaining %.7gkg/m2\n", gravel.fallMps( water, gravity ), other.loose,
			bed.total() );
}
} // namespace
int main() {
	tractionCases();
	contact();
	transport();
}
