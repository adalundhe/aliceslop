#include "Game/Physics/PavementTile.hpp"
#include <cstdio>
#include <chrono>
using namespace orra;
using namespace orra::physics;
using namespace orra::physics::pavement;
namespace {
using Clock = std::chrono::steady_clock;
void need( bool ok, const char* msg ) {
	if ( !ok )
		throw std::runtime_error( msg );
}
void run( int hz, int n, V2 at ) {
	auto start = Clock::now();
	Bed::Raster r( n );
	const auto ref = r.reference;
	Tile a, b;
	const double area = .25;
	a.survey( r, at );
	b.survey( r, at + V2{ 50, 0 } );
	a.connect( &b, nullptr );
	b.connect( nullptr, nullptr );
	std::vector<V4> west( 2 * n * n ), east( 2 * n * n );
	double initial = .003, added = 0, filtered = 0;
	const auto before = a.settle( west.data(), ref, ref, 4., wetting::gravity, initial, initial, 1., 0 );
	b.settle( east.data(), ref, ref, 4., wetting::gravity, 0., 0., 1., 0 );
	double first = initial, last = 0, worst = 0, speed = 0, high = 0, covered = 0, cross = 0, negative = 0;
	const float dt = 1.f / hz;
	Forcing forcing{ dt, 9.80665f, float( ref.nu() ), 9.80665f * .018f * .018f };
	const auto registered = Clock::now();
	auto b1 = before, b2 = before;
	for ( int t = 0; t < hz * 6; t++ ) {
		a.surface.pressure( nullptr, &b.surface );
		b.surface.pressure( &a.surface );
		const auto f = a.propose( forcing, &b.surface, nullptr );
		b.propose( forcing, nullptr, nullptr );
		const auto adv = 2. * dt * f.x;
		first -= adv;
		last += adv;
		const double rain = t < hz * 3 ? 7.e-6 * dt : 0.;
		first += rain;
		last += rain;
		added += 2. * rain;
		cross += adv;
		negative += ( a.grossOut.x - f.x ) * 2. * dt;
		b1 = a.settle( west.data(), ref, ref, dt, forcing.gravity, first, rain, 1., INFINITY, nullptr, nullptr,
					   -1, {}, true );
		b2 = b.settle( east.data(), ref, ref, dt, forcing.gravity, last, rain, 1., INFINITY, &a.surface,
					   nullptr, -1, {}, true );
		first -= b1.passed;
		last -= b2.passed;
		filtered += b1.passed + b2.passed;
		auto err = std::abs( added + initial - ( b1.held + a.surface.sum() ) - ( b2.held + b.surface.sum() ) -
							 filtered );
		worst = std::max( worst, err );
		for ( auto* side : { &west, &east } ) {
			for ( int k = 0; k < n * n; k++ ) {
				auto w = side->at( 2 * k );
				const auto& u = side == &west ? a.surface : b.surface;
				const auto* neighbour = side == &west ? nullptr : &a.surface;
				if ( w.y > 0 ) {
					const int x = k % n, y = k / n;
					const auto flow = u.next[k] + u.incoming( x, y, neighbour, nullptr );
					const auto widths = u.passage[k] + V2{ x		   ? u.passage[k - 1].x
														   : neighbour ? neighbour->passage[k + n - 1].x
																	   : 0.f,
														   y ? u.passage[k - n].y : 0.f };
					for ( int axis = 0; axis < 2; axis++ ) {
						// Compare with the nearest representable ratio. A relative
						// tolerance on reconstructed flux can reject the correctly
						// rounded subnormal velocity of a receding dry patch.
						const auto span = double( widths[axis] );
						need( span >= 0. && ( span > 0. || !flow[axis] ), "Flow with no aperture" );
						const auto expected = span > 0 ? float( double( flow[axis] ) / span ) : 0.f;
						need( std::isfinite( expected ) && w[2 + axis] == expected,
							  "New depth changed old velocity" );
					}
				}
				speed = std::max( speed, double( simd_length( w.zw ) ) );
				high = std::max( high, double( w.x ) );
				covered += w.y;
			}
		}
	}
	double clamp = 0;
	for ( int j = 0; j < n; j++ )
		clamp += std::abs( a.surface.film[n * ( j + 1 ) - 1].flow.x );
	a.connect( nullptr, nullptr );
	for ( int j = 0; j < n; j++ )
		need( a.surface.film[n * ( j + 1 ) - 1].flow.x == 0, "Old flux after closing return" );
	printf( "Origin %.1f %.1f n%d hz%d mass %.9gL error %.8gmL cross %.9gmL counter %.9gmL cap %.7gmL passed "
			"%.7gmL peak %.7g m/s head %.6g cm area %.8g%% closure %.4g survey%.6g steps%.6g\n",
			at.x, at.y, n, hz, area * 1000 * ( initial + added ), 1.e6 * area * worst, cross * area * 1.e6,
			negative * area * 1.e6, ( b1.held + b2.held ) * area * 1.e6, area * 1.e6 * filtered, speed, high,
			100. * covered / ( n * n * hz * 12 ), clamp,
			std::chrono::duration<double>( registered - start ).count(),
			std::chrono::duration<double>( Clock::now() - registered ).count() );
	fflush( stdout );
	need( worst < 1.e-9 && std::isfinite( speed + high + covered + first + last + negative ) && first >= 0 &&
			  last >= 0,
		  "Lost inventory" );
}
} // namespace
int main() {
	for ( int n : { 4, 8 } )
		for ( int hz : { 15, 30, 120 } )
			for ( V2 p : { V2{ 500, 400 }, V2{ 10300, 500 }, V2{ -7300, -650 } } )
				run( hz, n, p );
}
