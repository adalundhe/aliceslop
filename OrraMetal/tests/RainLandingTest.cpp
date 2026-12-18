#include "Game/Physics/SurfaceWake.hpp"
#include <cstdio>

using namespace orra;
using namespace orra::physics;
using namespace orra::physics::pavement;
namespace {
constexpr wetting::Fluid water{ 998., .001, .072, 293.15 };
constexpr double g = 9.80665;
void need( bool b, const char* msg ) {
	if ( !b )
		throw std::runtime_error( msg );
}
bool near( double a, double b, double eps = 2.e-12 ) {
	return std::abs( a - b ) <= eps * std::max( { 1., std::abs( a ), std::abs( b ) } );
}
field::Column weather( float wind, float strength = 1 ) {
	field::Column c;
	c.condition( { V3{ wind, wind * .25f, 0 }, V3{ 0, 0, -float( g ) }, strength, 0, 0, 12, .7f, .5f } );
	return c;
}
void timing() {
	// Two nonuniform time windows on different size bands. An absent
	// or frozen tick cannot be picked, however many pulses are sampled.
	Catchment storm;
	for ( int i = 0; i < 8; ++i ) {
		Catchment one;
		if ( i == 0 || i == 4 )
			one.moments[0].downSquared = i == 0 ? 1. : 3.;
		if ( i == 6 )
			one.moments[5].downSquared = 7.;
		storm.appendTick( one );
	}
	auto schedule = storm.read( 17, 0, 0 );
	RainShare paid;
	paid.outgoingJm2 = 1.;
	paid.outgoingByBand[0] = .25;
	paid.outgoingByBand[5] = .75;
	std::array<unsigned, 8> hits{};
	for ( unsigned k = 0; k < 4096; ++k )
		++hits[paid.age( schedule, ( k + .5 ) / 4096. )];
	need( hits[7] == 256 && hits[3] == 768 && hits[1] == 3072, "Lost normal work distribution" );
	bool threw = false;
	try {
		storm.appendTick( {} );
	} catch ( const std::logic_error& ) {
		threw = true;
	}
	need( threw, "Overflow overwrote a paid tick" );
	for ( unsigned n = 0; n < 64; ++n )
		for ( unsigned q : { 0u, 1536u, 3072u, 4095u } ) {
			unsigned x = ( n << 24 ) | ( q * 4097u );
			float v = street_film::rimLane( x );
			need( ( std::isnormal( v ) || v == 0.f ) && street_film::rimContents( v ) == x,
				  "Unstable rim timing" );
		}
	need( street_film::rimContents( .75f ) == ~0u && street_film::rimContents( 16777216.f ) == ~0u,
		  "Accepted corrupt crest" );
}
void moment() {
	const auto u = weather( 4 ), v = weather( -4 ), dry = weather( 0, 0 );
	Catchment a, b, both;
	constexpr double h = .00002;
	a.accept( u, h );
	b.accept( v, h );
	both.add( a );
	both.add( b );
	const auto z = both.read( 7, 0., 0. );
	double amount = 0, vertical = 0, lateral = 0;
	for ( const auto& q : z.input ) {
		need( q.metres > 0 && q.downSquared > 0 && simd_all( q.horizontalMps == V2{} ) &&
				  near( q.lateralSquared, 17. ),
			  "Wind covariance disappeared" );
		amount += q.metres;
		vertical += q.metres * q.downSquared;
		lateral += q.metres * q.lateralSquared;
	}
	need( near( z.supply, 2 * h ) && near( amount, 2 * h ) && vertical > 0 && near( lateral, 2 * h * 17. ),
		  "Wrong total moment" );
	both.accept( dry, 2 * h );
	need( near( both.read( 8, 0., 0. ).fraction, .5 ), "Unresolved rain received kinetic energy" );
	for ( int sign : { -1, 1 } ) {
		const auto q = ( sign > 0 ? a : b ).read( 0, 0., 0. );
		for ( auto& drop : q.input )
			need( simd_all( drop.horizontalMps == V2{ 4.f * sign, float( sign ) } ), "Lost signed wind" );
	}
	field::Column cold;
	cold.condition( { V3{}, V3{ 0, 0, -float( g ) }, .2f, .5f, .3f, 0.f, .86f, .36f } );
	Catchment mixed;
	mixed.accept( cold, 1.e-5 );
	const auto r = mixed.read( 3, 0., 0. );
	need( near( r.fraction, .2 / ( .2 + .5 * .63 + .3 * .18 ), 1.e-6 ) && r.supply < mixed.incident,
		  "Paid rain work with meltwater" );
	cold.condition( { V3{}, V3{ 0, 0, -float( g ) }, 0, .5f, .5f, 0.f, .86f, .36f } );
	Catchment ice;
	ice.accept( cold, 1.e-5 );
	need( ice.incident > 0 && !ice.read( 0, 0., 0. ).supply, "Frozen grain emitted rain wake" );
	Catchment empty;
	empty.accept( dry, .001 );
	need( empty.read( 2, 0., 0. ).fraction == 0, "Paid transfer from an empty column" );
}
void independentRain() {
	Catchment c;
	c.accept( weather( 3 ), .0001 );
	unsigned checks = 0;
	for ( uint64_t mask : std::array<uint64_t, 5>{ ~0ull, 1ull, 0x70f1f0cc3678cafeull, 0ull, 1ull << 63 } ) {
		WeatherFootprint w{ mask };
		const double open = std::popcount( mask ) / 64.;
		const auto key = rainKey( V2{ -750, 650 } );
		for ( unsigned interval : { 0u, 7u, 13u } ) {
			const auto sky = c.read( interval, 0., 0. );
			for ( double h : { .000000004, .0000025, .000075, .003 } ) {
				std::array<double, 64> reference{};
				for ( int n : { 8, 6, 4, 2 } ) {
					std::array<double, 64> charge{};
					double seen = 0., total = 0.;
					const auto amount = [&]( int i ) { return w.sky( i % n, i / n, n ); };
					for ( int i = 0; i < n * n; ++i ) {
						auto part = amount( i );
						seen += part;
						auto mark = street_film::markCoating( .372f, part, .41f );
						need( street_film::coating( mark ).sky == part, "Fractional shelter lost" );
					}
					need( near( seen / ( n * n ), open ), "Solver resolution changed exposed area" );
					w.deliver( sky, key, n, h * open, amount, [&]( unsigned i, const Landing&, double q ) {
						need( q > 0 && amount( i ) > 0, "Roof accepted rain" );
						charge[i] += q / ( n * n );
						total += q / ( n * n );
					} );
					need( near( total, h * open ), "Reprojection created water" );
					if ( n == 8 )
						reference = charge;
					else {
						std::array<double, 64> expected{};
						for ( int j = 0; j < n * n; ++j )
							for ( int i = 0; i < 64; ++i ) {
								const double dx =
									std::max( 0., std::min( ( i % 8 + 1 ) / 8., ( j % n + 1 ) / double( n ) ) -
													  std::max( ( i % 8 ) / 8., ( j % n ) / double( n ) ) );
								const double dy =
									std::max( 0., std::min( ( i / 8 + 1 ) / 8., ( j / n + 1 ) / double( n ) ) -
													  std::max( ( i / 8 ) / 8., ( j / n ) / double( n ) ) );
								expected[j] += reference[i] * dx * dy * 64.;
							}
						for ( int j = 0; j < n * n; ++j ) {
							need( near( expected[j], charge[j] ), "Storm moved when receiver refined" );
							++checks;
						}
					}
					auto intercepted = [&]( int i ) { return i % 3 ? amount( i ) : 0.f; };
					double available = 0, received = 0;
					for ( int i = 0; i < n * n; ++i )
						available += intercepted( i ) * h / ( n * n );
					w.deliver( sky, key, n, available, intercepted, [&]( int k, const Landing&, double q ) {
						need( intercepted( k ) > 0., "Intercepted rain charged twice" );
						received += q / ( n * n );
					} );
					need( near( received, available ), "Problem remapping after a bypass" );
				}
			}
		}
	}
	printf(
		"Area-integrated identical rain at 2, 4, 6, 8 subdivisions, %u receiver comparisons plus bypasses\n",
		checks );
}
void rainSpectrum() {
	Catchment c;
	c.accept( weather( 3 ), .0001 );
	constexpr int size = 64;
	const auto z = c.read( 5, 0., 0. );
	std::array<double, size> ordinary{}, repeat{}, moved{}, later{};
	auto weight = []( unsigned i ) { return i % 7 == 0 ? 0. : i % 5 == 0 ? .125 : 1.; };
	auto run = [&]( Shower a, V2 p, std::array<double, size>& x, double rain ) {
		double sum = 0;
		Pours::distribute( a, rainKey( p ), size, rain, weight, [&]( unsigned k, const Landing&, double h ) {
			need( h >= 0 && weight( k ) > 0, "Blocked rain crossed an aperture" );
			x[k] += h;
			sum += h;
		} );
		need( near( sum / double( size ), rain ), "Rain packet count altered the paid volume" );
	};
	constexpr V2 from{ -150, 250 }, to{ 150, 250 };
	for ( double rain : { 1.e-9, 1.e-7, 1.e-5, 1.e-3, .01 } ) {
		ordinary = {};
		moved = {};
		repeat = {};
		later = {};
		run( z, from, ordinary, rain );
		run( z, to, moved, rain );
		run( z, from, repeat, rain );
		auto next = z;
		++next.interval;
		run( next, from, later, rain );
		need( ordinary == repeat && ordinary != moved && ordinary != later,
			  "Spatial or temporal shower alias" );
	}
	unsigned missed = 0;
	Pours::distribute( z, 0, 64, .0, weight, [&]( unsigned, const Landing&, double ) { ++missed; } );
	need( !missed, "Dry surface received rain" );
}
void exposure() {
	Catchment c;
	c.accept( weather( 4 ), .0002 );
	auto r = c.read( 2, 0., 0. );
	RainShare wet, dry, shadow, still, viscous, strong;
	auto resin = water, skin = water;
	resin.viscosityPaS = .15;
	skin.tensionNm = .4;
	for ( auto q : r.input ) {
		auto hit = [&]( RainShare& a, wetting::Fluid f, double h, double w ) {
			a.impact( q, q.metres, f, g, h, w, r.capture );
		};
		hit( wet, water, .004, 1 );
		hit( dry, water, 0., 0 );
		hit( shadow, water, .004, .125 );
		hit( viscous, resin, .004, 1 );
		hit( strong, skin, .004, 1 );
		q.downSquared = 0.;
		hit( still, water, .004, 1 );
	}
	need( wet.outgoingJm2 > 0 && wet.gas.metres > 0 && wet.surfaceJm2 > 0 && wet.lostJm2 > 0,
		  "No spreading or aeration" );
	need( dry.outgoingJm2 == 0 && dry.gas.metres == 0 && near( dry.normalJm2, dry.lostJm2 ) &&
			  still.outgoingJm2 == 0 && still.gas.metres == 0,
		  "Unpaid pulse" );
	need( wet.gas.metres > shadow.gas.metres && wet.outgoingJm2 > viscous.outgoingJm2 &&
			  wet.outgoingJm2 > strong.outgoingJm2,
		  "Surface or liquid ignored" );
	for ( auto a : { wet, dry, shadow, still, viscous, strong } ) {
		need( near( a.normalJm2, a.surfaceJm2 + a.outgoingJm2 + a.lostJm2 ) &&
				  a.gas.metres <= r.capture.captureRatio * a.receivedM,
			  "Impact deficit" );
	}
	Aeration phase;
	Site face{};
	face.depthM = .004;
	face.covered = 1;
	phase.admit( 0, 1, face, wet );
	need( face.radialJm2 > 0 && face.pending.x > 0 && phase.gasM() > 0 && phase.show( 0, 1 ) == 0,
		  "Immersed air appeared on the surface" );
	phase.advance( 0, face, water, g, .03, r, 0. );
	const auto cover = phase.show( 0, 1 );
	need( cover > 0 && cover < 1, "No rising bubbles" );
	phase.remove( 0, .3 );
	face.depthM = 0;
	face.covered = 0;
	phase.advance( 0, face, water, g, .03, r, 0. );
	need( near( phase.captured, phase.vented + phase.drained ) && phase.gasM() == 0,
		  "Gas survived complete drainage" );
	std::printf( "Incident %.9g, outward %.9g, interface %.9g J/m2, air %.9g m3/m2, cap %.9g\n", wet.normalJm2,
				 wet.outgoingJm2, wet.surfaceJm2, phase.captured, cover );
}
void pulse() {
	Gate::Store store;
	std::array<Span, 1> edge{ { { 0, 50, 0, 0 } } };
	const auto open = Gate::stitch( store, edge, edge, 50 );
	Site a{};
	a.depthM = a.headM = .005f;
	a.covered = 1;
	a.aperture.x = a.depthM;
	Site b = a;
	Forcing t{ .015f, float( g ), 1.e-6f, 0 };
	auto result = [&]( float p, float q ) {
		a.radialJm2 = p;
		b.radialJm2 = q;
		return transfer( store, open, a, b, .0625f, t, 0, 0 );
	};
	for ( float e : { .000001f, .0004f, .002f, .1f, 1.f, 10.f } ) {
		const float plus = result( e, 0 ), minus = result( 0, e );
		need( plus > 0 && minus == -plus && result( e, e ) == 0, "Radial motion did not oppose" );
		need( .5 * a.skin.rho * plus * plus / a.depthM <= e * .25 * ( 1. + 1.e-5 ),
			  "Wave overspent kinetic work" );
		for ( float v : { -.002f, -.00001f, 0.f, .00001f, .002f } ) {
			a.flow.x = v;
			const auto x = result( e, 0 );
			need( .5 * a.skin.rho * ( x * x - v * v ) / a.depthM <= .25 * e + 1.e-7,
				  "Through flow multiplied the energy" );
		}
		a.flow = {};
	}
	a.radialJm2 = 1;
	need( transfer( store, Gate{}, a, b, .0625f, t, 0, 0 ) == 0, "Disturbance crossed solid" );
}
void drift() {
	Block a, b;
	for ( auto* p : { &a, &b } ) {
		p->n = 2;
		p->film.resize( 4 );
		p->next.resize( 4 );
	}
	a.film[1].depthM = .01f;
	a.next[1].x = .0025f;
	Aeration u, v;
	u.at.resize( 4 );
	u.at[1].immersed = { .00001, .01 };
	u.at[1].cap = { .00002, .02 };
	u.active = true;
	const double before = u.gasM();
	u.prepare();
	v.prepare();
	u.scatter( a, nullptr, nullptr, nullptr, &v, nullptr, nullptr, .2 );
	v.scatter( b, &a, nullptr, &u, nullptr, nullptr, nullptr, .2 );
	need( near( u.gasM() + v.gasM(), before ) && near( v.gasM(), before * .2 ) && v.at[0].volume() > 0 &&
			  v.at[1].volume() == 0,
		  "Gas and water travelled separately" );
	b.film[0].depthM = .002f;
	a.next[1].x = -.0005f;
	u.prepare();
	v.prepare();
	v.scatter( b, &a, nullptr, &u, nullptr, nullptr, nullptr, .2 );
	u.scatter( a, nullptr, nullptr, nullptr, &v, nullptr, nullptr, .2 );
	need( near( u.gasM() + v.gasM(), before ) && near( v.gasM(), before * .16 ),
		  "Reversing transfer duplicated a parcel" );
}
} // namespace
int main() {
	timing();
	moment();
	rainSpectrum();
	independentRain();
	exposure();
	pulse();
	drift();
	std::puts( "Rain landing, overlap, transfer and loss verified" );
}
