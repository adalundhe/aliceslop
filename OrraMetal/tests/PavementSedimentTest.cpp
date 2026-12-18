#include "Game/Physics/PavementTile.hpp"
#include <cstdio>
using namespace orra;
using namespace orra::physics::pavement;
namespace z = orra::physics::wetting;
namespace {
void require( bool ok, const char* cause ) {
	if ( !ok )
		throw std::runtime_error( cause );
}
const z::Fluid water = z::Fluid::at(
	physics::liquids::evaluate( physics::liquids::fresh, 293.15, physics::liquids::atmospherePa ) );
constexpr double acceleration = 9.80665;
double solid( const Sediment& s ) {
	double total = s.toGrate + s.exported;
	for ( auto& lot : s.stocks ) {
		require( lot.carried >= 0 && lot.settled >= 0, "Negative sediment" );
		total += lot.carried + lot.settled;
	}
	return total;
}
void canal() {
	// A trough split exactly at a page seam. Both halves have the
	// same area and therefore the same dry mass scale at every site.
	Grid g( 2 );
	g.emit( { 0, 0, 0 }, { 50, 0, 0 }, { 50, 50, 0 } );
	g.emit( { 50, 50, 0 }, { 0, 50, 0 }, { 0, 0, 0 } );
	g.seal();
	Block a, b;
	a.survey( g, &g );
	b.survey( g );
	for ( int i = 0; i < 4; ++i ) {
		a.place( i, .01 );
		b.place( i, .01 );
	}
	Sediment p, q;
	auto key = resources::Fabric::all[0].uuid;
	z::Grain fine{ .000015, 2610, .1, .1, .08, 43. };
	z::Grain coarse = fine;
	coarse.diameterM *= 12.;
	p.release( 1, key, fine, .024 );
	p.release( 1, key, coarse, .024 );
	a.next[1] = { .005f, 0 };
	b.next[0] = { .005f, 0 };
	constexpr double dt = .125;
	auto scatter = [&] {
		p.scatter( a, nullptr, nullptr, nullptr, &q, nullptr, nullptr, dt );
		q.scatter( b, &a, nullptr, &p, nullptr, nullptr, nullptr, dt );
		p.gather();
		q.gather();
		require( std::abs( solid( p ) + solid( q ) - p.eroded ) < 1.e-13, "Seam lost dry mass" );
	};
	scatter();
	require( q.stocks.size() == 2 && q.stocks[0].site == 0 && q.stocks[1].site == 0,
			 "Propagation occurred twice or grains merged" );
	require( std::abs( solid( q ) - .012 ) < 1.e-8, "Lost liquid proportion" );
	q.process( 0, water, acceleration, .01, 1., 0., 0., .3 );
	auto& f = q.stocks[0];
	auto& c = q.stocks[1];
	const double y = f.settled, x = c.settled;
	require( x > y && y > 0, "Hydraulic sorting has no effect" );
	const auto graded = q.read( 0, key );
	const auto stockA = 1.5 / ( fine.particleKgM3 * fine.diameterM ),
			   stockB = 1.5 / ( coarse.particleKgM3 * coarse.diameterM );
	require( std::abs( graded.settledKgM2 - x - y ) < 1.e-14 &&
				 std::abs( graded.totalKgM2() - solid( q ) ) < 1.e-13,
			 "Reported an initial or exported bed grain at destination" );
	require( std::abs( graded.settledSection - y * stockA - x * stockB ) < 1.e-12 &&
				 std::abs( graded.carriedSection - f.carried * stockA - c.carried * stockB ) < 1.e-12,
			 "Collapsed grain sizes before computing section" );
	require( !q.read( 1, key ).totalKgM2() && !q.read( 0, resources::Fabric::all[1].uuid ).totalKgM2(),
			 "Wrong constituent or site" );
	q.process( 0, water, acceleration, .01, 1., 45., 0., .3 );
	require( f.settled == y && c.settled == x, "Unpaid entrainment" );
	const double paid = .001;
	const auto spare = q.process( 0, water, acceleration, .01, 1., 45., paid, .3 );
	require( std::abs( ( x + y - c.settled - f.settled ) * fine.specificWorkJkg + spare - paid ) < 1.e-12,
			 "Entrainment exceeded the work on the bed" );
	a.next[1] = { -.005f, 0 };
	b.next[0] = {};
	scatter();
	require( solid( q ) < .012, "Flow reversal had no effect" );
	q.process( 0, water, acceleration, 0., 0., 0., 0., 0. );
	require( !q.drain( 0, 1. ), "Dry sediment went into drain" );
	const double lost = p.drain( 1, .7 );
	require( lost > 0 && std::abs( solid( q ) + solid( p ) - p.eroded ) < 1.e-12, "Slurry filter lost mass" );
	require( std::abs( p.read( 1, key ).totalKgM2() + p.read( 0, key ).totalKgM2() +
					   q.read( 0, key ).totalKgM2() + q.read( 1, key ).totalKgM2() + p.toGrate - p.eroded ) <
				 1.e-12,
			 "Removed or resettled grains counted twice" );
	printf( "Seam fine %.9g coarse %.9g grate %.9g kg/m2\n", y, x, lost );
}
void micro() {
	Grid g( 2 );
	g.emit( { 0, 0, 0 }, { 50, 0, 0 }, { 50, 50, 0 } );
	g.emit( { 50, 50, 0 }, { 0, 50, 0 }, { 0, 0, 0 } );
	g.seal();
	Block field;
	field.survey( g );
	for ( int i = 0; i < 4; i++ )
		field.place( i, .0078125 );
	const auto id = resources::Fabric::all[0].uuid;
	z::Grain sand{ .00025, 2500, .25, .23, .1, 3. };
	Sediment lot;
	Particles trace{ 1, id, sand };
	const double unit = trace.quantum( .25 * .25 );
	lot.release( 1, id, sand, .4 * unit );
	auto second = sand;
	second.criticalPa *= 2;
	second.specificWorkJkg *= 2;
	lot.release( 1, id, second, .4 * unit );
	require( lot.stocks.size() == 1 && std::abs( lot.stocks.front().kind.specificWorkJkg - 4.5 ) < 1.e-9,
			 "Unbounded dry coating histories" );
	const double traced = solid( lot );
	require( traced == lot.eroded && std::abs( traced / unit - .8 ) < 1.e-15, "Source mass" );
	const auto move = [&]( bool right ) {
		field.next[1].x = right ? .001953125f : 0;
		field.next[0].x = right ? 0 : -.001953125f;
		lot.scatter( field, nullptr, nullptr, &lot, &lot, nullptr, nullptr, .125 );
		lot.gather();
		lot.clean();
		if ( lot.stocks.size() != 1 || solid( lot ) != traced )
			std::fprintf( stderr, "Lots %zu trace %.18g after %.18g\n", lot.stocks.size(), traced,
						  solid( lot ) );
		require( lot.stocks.size() == 1 && solid( lot ) == traced, "Fractional grain replicated or lost" );
	};
	for ( int i = 0; i < 500; ++i )
		move( i % 2 == 0 );
	require( lot.stocks[0].site == 1, "Reversals introduced net motion" );
	for ( int i = 0; i < 7; i++ )
		move( true );
	require( lot.stocks[0].site == 1, "Trace travelled early" );
	move( true );
	require( lot.stocks[0].site == 0, "No sub-grain travel" );
}
void steps() {
	Bed::Raster r( 8 );
	uint64_t histories = 0, removals = 0;
	double gross = 0, spent = 0, scour = 0;
	for ( V2 world : { V2{ 0, 400 }, V2{ -100, -500 }, V2{ -425, 3450 }, V2{ 12200, 4300 } } ) {
		Tile t;
		t.survey( r, world );
		const int n = t.surface.n;
		for ( int i = 0; i < n * n; ++i ) {
			t.surface.place( i, .011 );
			auto& f = t.surface.film[i];
			f.skin.nu = float( water.nu() );
			f.skin.n2 = .035f * .035f;
			f.skin.asperityM = .0008f;
			f.pending = { .010f, .003f };
		}
		constexpr Forcing wind{ 1.f / 120, 9.80665f, 1.e-6f, 9.80665f * .018f * .018f };
		t.surface.pressure();
		t.propose( wind, nullptr, nullptr );
		t.settle( nullptr, water, water, wind.seconds, acceleration, t.surface.sum(), 0., 1., 0., nullptr,
				  nullptr, -1, {}, true );
		double detached = 0;
		for ( int i = 0; i < n * n; ++i ) {
			auto& b = t.bed;
			auto budget = t.surface.support( i % n, i / n, nullptr, nullptr ).workJm2;
			gross += budget;
			double local = 0;
			for ( auto j = b.first[i]; j < b.first[i + 1]; j++ ) {
				auto& h = b.phases[j];
				auto& p = b.contacts[j];
				const auto fraction = p.areaFraction;
				for ( auto* u : { &h.base, &h.top } ) {
					detached += fraction * u->lossKgM2;
					local += fraction * u->shearJm2;
					if ( u->shearJm2 > 0 )
						++histories;
					if ( u->lossKgM2 > 0 )
						++removals;
				}
				require( b.inspect( i, { 0, 0, 0 }, p.receiver, p.receiver.support, p.receiver.baseMatter,
									water.densityKgM3 )
							 .has_value(),
						 "Missing paid surface" );
				require( !b.inspect( i, { 0, 0, 0 }, p.receiver, 0, {}, water.densityKgM3 ).has_value(),
						 "Fabricated surface" );
			}
			require( local <= budget * ( 1. + 1.e-6 ) + 1.e-14, "Multiple charges to a single site" );
			spent += local;
		}
		require( std::abs( solid( t.sediment ) - detached ) < 1.e-10,
				 "Detached and retained solid accounts differ" );
		scour += detached;
	}
	printf( "Loaded patches %llu, removed %llu, %.10g kg/m2 total. Energy %.8g/%.8g\n",
			(unsigned long long)histories, (unsigned long long)removals, scour, spent, gross );
	require( histories && gross > 0 && spent > 0 && removals, "No loaded or erodible surface" );
}
} // namespace
int main() {
	canal();
	micro();
	steps();
}
