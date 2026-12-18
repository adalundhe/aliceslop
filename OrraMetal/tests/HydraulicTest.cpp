#include "Game/Physics/Fluid.hpp"
#include "Game/City/Backwater.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
using namespace orra;
using namespace orra::physics;
using F = FluidWorld;
using S = water::Skin;
using Survey = environment::Backwater;
using Point = F::FaceTransfer;
void require( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
void equal( double a, double b, double tol, const char* reason ) {
	if ( !( std::abs( a - b ) <= tol ) ) {
		std::fprintf( stderr, "%s %.12g expected %.12g ± %.6g\n", reason, a, b, tol );
		throw std::logic_error( reason );
	}
}
struct Serial {
	template <class Fn> void operator()( int n, Fn&& run ) const {
		for ( int j = 0; j < n; ++j )
			run( j );
	}
};
template <size_t N>
void contour( std::vector<S>& out, uint64_t id, uint64_t owner, const std::array<V2, N>& loop, float high ) {
	const auto lift = []( V2 p, float z ) { return V3{ p.x, p.y, z }; };
	for ( size_t i = 0; i < N; ++i ) {
		auto a = loop[i], b = loop[( i + 1 ) % N];
		out.push_back( { id, owner, lift( a, -257 ), lift( b, -257 ), lift( a, high ), lift( b, high ),
						 &resources::Waterline::Timber } );
	}
}
void elbow() {
	for ( bool swap : { false, true } )
		for ( float dir : { -1.f, 1.f } ) {
			const V3 shift = dir > 0 ? V3{} : V3{ -8055, 7600, -11 };
			const FluidBox box{ 15, V3{ -30, -30, -100 } + shift, V3{ 30, 30, 0 } + shift, 1000 };
			std::array<V2, 4> plan{ V2{ -24, -27.5f }, V2{ 24, -27.5f }, V2{ 24, 28.5f }, V2{ -24, 28.5f } };
			for ( auto& p : plan ) {
				p.y *= dir;
				if ( swap )
					p = V2{ p.y, p.x };
				p += V2( shift.xy );
			}
			std::vector<S> sides;
			contour( sides, 15, 10, plan, 10 );
			F w;
			require( w.setWater( { &box, 1 } ), "placement" );
			w.setMargins( sides );
			auto chart = w.sectionAt( 15 );
			require( chart.box.id == 15 && chart.nx == 2 && chart.ny == 2 && !chart.active, "chart identity" );
			require( !chart.liquid.valid && w.sectionAt( 18 ).first == -1 && w.cellAt( 15, 3, 3 ).site == -1,
					 "invalid receiver" );
			equal( chart.areaM2, ( 3600 - 48 * 56 ) * .0001, 2.e-8, "L storage" );
			equal( chart.exposedM2, chart.areaM2, 1.e-12, "L rain" );
			for ( int row = 0; row < 2; ++row ) {
				const int x = swap ? row : 0, y = swap ? 0 : row;
				auto a = w.cellAt( 15, x, y );
				auto b = w.cellAt( 15, x + !swap, y + swap );
				auto gate = w.faceAt( 15, x, y, swap );
				const auto lower = swap ? a.north : a.east, upper = swap ? b.south : b.west;
				require( gate.valid && gate.gate.owner == 10 && lower.owner == 10 && upper.owner == 10,
						 "shared owner" );
				const double cm = ( row == 0 ) == ( dir > 0 ) ? 2.5 : 1.5;
				equal( gate.gate.open * 30., cm, 2.e-6, "blind return aperture" );
				equal( lower.open, upper.open, 0, "asymmetric conductance" );
				auto w0 = w.sectionAt( 15, a.supportCm );
				require( w0.liquid.valid && a.index == chart.first + a.site, "representative" );
				equal( a.bedCm, box.lowCm.z, 0, "bed" );
				equal( a.surfaceCm, box.highCm.z, 0, "level" );
				equal( a.bedPa - a.surfacePa, 1000. * double( -earth.z ), 1.e-7, "gauge pressure" );
				double wet = 0;
				for ( double area : a.wetM2 )
					wet += area;
				equal( wet, a.areaM2, 1.e-8, "quarter area" );
			}
		}
}
void phase() {
	for ( bool post : { false, true } )
		for ( float height : { .1f, 119.89f } ) {
			F w;
			const FluidBox b{ 19, V3{ -30, -30, 0 }, V3{ 0, 0, height }, 1095 };
			require( w.setWater( { &b, 1 } ), "single column" );
			w.drainWakeBounds( []( auto ) {} );
			auto original = w.cellAt( 19, 0, 0 );
			const auto volume = original.mobileM3;
			require( volume > 0 && original.site == 0, "empty initial column" );
			auto replay = std::make_unique<F>( w );
			int events = 0;
			double observed = 0;
			// An external, perfectly mixed passive tracer. The owner, not
			// hydraulics, decides whether a dissolved species follows phase.
			constexpr double originalKgM3 = .007;
			constexpr double returnedKgM3 = .011;
			double dissolved = originalKgM3 * volume;
			const auto phase = [&]( double input ) {
				const double prior = w.cellAt( 19, 0, 0 ).mobileM3;
				const int before = events;
				double received = 0;
				const double got = w.withExchanges(
					[&]( const F::Exchange& e ) {
						++events;
						require( e.reach == 19 && e.site == 0 && e.comoving && e.source == F::Supply::Phase,
								 "phase receipt identity" );
						received = e.signedM3;
						equal( e.signedM, e.signedM3 / original.areaM2, 0, "phase thickness" );
						observed += received;
						if ( received > 0 )
							dissolved += returnedKgM3 * received;
						else
							dissolved *= ( prior + received ) / prior;
					},
					[&] { return w.phaseTransfer( 19, 0, input ); } );
				equal( got, received, 0, "phase signs" );
				equal( got, replay->phaseTransfer( 19, 0, input ), 0, "phase receipt changed physics" );
				require( w.digest() == replay->digest() && events - before == int( got != 0. ),
						 "phase digest" );
				return got;
			};
			const auto tick = [&] {
				w.step( earth );
				replay->step( earth );
				require( w.digest() == replay->digest(), "observer altered post-step state" );
			};
			const auto before = w.digest(), revision = w.revision();
			require( !phase( 0 ) && !phase( NAN ) && !phase( INFINITY ) && !w.phaseTransfer( 0, 0, 1 ) &&
						 !w.phaseTransfer( 19, 1, 1 ) && !w.phaseTransfer( 19, -1, 1 ),
					 "invalid accepted" );
			require( before == w.digest() && revision == w.revision() && !events, "failed phase woke world" );
			if ( post )
				tick();
			const double part = .34257 * volume;
			equal( phase( -part ), -part, 0, "fractional phase debit" );
			equal( w.cellAt( 19, 0, 0 ).mobileM3, volume - part, 2.e-16, "fractional remainder" );
			equal( dissolved, originalKgM3 * ( volume - part ), 1.e-18, "passive tracer debit" );
			if ( !post )
				tick();
			const double remaining = w.cellAt( 19, 0, 0 ).mobileM3;
			equal( phase( -2. * volume ), -remaining, 0, "unbounded dry withdrawal" );
			require( !dissolved && !w.balance().liquidM3 && !w.sectionAt( 19 ).hasLiquid, "shadow mass" );
			require( w.revision() != revision && w.needsStep( earth ), "phase not visible immediately" );
			int changes = 0;
			w.drainWakeBounds( [&]( auto ) { ++changes; } );
			replay->drainWakeBounds( []( auto ) {} );
			require( changes > 0, "drying did not wake incumbents" );
			require( !phase( -volume ), "dry debit" );
			const V3 delta{ -43012, 63507, -257 };
			w.shift( delta );
			replay->shift( delta );
			const V3 dry = V3{ -15, -15, 0 } + delta;
			const auto s = w.sample( dry );
			require( s.valid && !s.mobileDepthM && !s.gaugePa && s.surfaceCm == dry.z, "dry pressure" );
			equal( w.cellAt( 19, 0, 0 ).bedPa, w.cellAt( 19, 0, 0 ).surfacePa, 0, "dry site pressure" );
			const auto top = dry + V3{ 0, 0, height + 10 }, low = dry - V3{ 0, 0, 1 };
			require( !w.entry( top, low, .25f ).reach &&
						 w.entry( top, low, .25f, water::Arrival::Supply ).reach == 19,
					 "dry entry changed" );
			tick();
			require( !w.needsStep( earth ) && !w.balance().liquidM3, "empty cell ticking" );
			constexpr double tiny = 0x1p-80;
			equal( phase( tiny ), tiny, 0, "small refill" );
			tick();
			equal( w.balance().liquidM3, tiny, 1.e-39, "bed-reference residual vanished" );
			require( w.sectionAt( 19 ).hasLiquid, "wetted below render precision" );
			const double trace = w.cellAt( 19, 0, 0 ).mobileM3;
			equal( phase( -trace ), -trace, 0, "small refill removal" );
			equal( phase( volume ), volume, 0, "full return" );
			require( w.sample( dry ).gaugePa > 0 && w.entry( top, low, .25f ).reach == 19,
					 "return not visible" );
			tick();
			equal( w.balance().liquidM3, volume, 2.e-16, "return balance" );
			equal( dissolved, returnedKgM3 * volume, 1.e-18, "recipient carried stale dissolved material" );
			equal( observed, w.balance().phaseM3, 2.e-16, "signed ledger" );
			require( !w.balance().exchangeM3 && !w.balance().rainM3 && events == 5,
					 "phase became rain or pore flux" );
		}
}
void phaseAtGate() {
	for ( float sign : { -1.f, 1.f } ) {
		F w;
		const FluidBox box{ 22, V3{ -60, -15, -100 }, V3{ 60, 15, 0 }, 1000 };
		require( w.setWater( { &box, 1 } ), "phase gate chart" );
		std::vector<S> sides;
		const std::array<V2, 4> bank{ V2{ -30, -15 }, V2{ 15, -15 }, V2{ 15, 15 }, V2{ -30, 15 } };
		contour( sides, 22, 47, bank, 10.f );
		w.setMargins( sides );
		const auto partial = w.cellAt( 22, 2, 0 ), blocked = w.cellAt( 22, 1, 0 );
		require( blocked.open == 0 && partial.open > 0 && partial.open < 1, "gate storage" );
		require( !w.phaseTransfer( 22, 1, sign * .002 ), "solid accepted phase" );
		const double stock = w.balance().liquidM3;
		equal( w.phaseTransfer( 22, 2, -partial.mobileM3 ), -partial.mobileM3, 0, "partial cut draw" );
		require( w.sectionAt( 22 ).hasLiquid && !w.cellAt( 22, 2, 0 ).mobileM3, "incorrect chart wet states" );
		double transferred = 0;
		w.step( earth, Serial{}, [&]( const Point& e ) {
			require( e.lower.site == 2 && e.upper.site == 3 && e.signedM3 < 0, "flow through closed face" );
			require( e.lower.mobileM3 == 0, "dry donor not frozen" );
			transferred -= e.signedM3;
		} );
		require( transferred > 0, "adjacent liquid failed to rewet" );
		equal( w.cellAt( 22, 2, 0 ).mobileM3, transferred, 1.e-16, "cut receiver mismatch" );
		equal( w.balance().liquidM3, stock - partial.mobileM3, 1.e-15, "gate phase conservation" );
		equal( w.phaseTransfer( 22, 2, sign * .25 * transferred ), sign * .25 * transferred, 0,
			   "post-step cut receipt" );
		equal( w.cellAt( 22, 2, 0 ).mobileM3, ( 1. + sign * .25 ) * transferred, 1.e-16,
			   "post-step cut volume" );
	}
}

void pen() {
	F w;
	const FluidBox box{ 11, V3{ 2800, Survey::sill, -257 }, V3{ 4000, Survey::sill + 660, -57 }, 1000 };
	require( w.setWater( { &box, 1 } ), "survey placement" );
	std::vector<S> sides;
	Survey::sections(
		[&]( unsigned member, const auto& p, float top ) { contour( sides, 11, member, p, top ); } );
	w.setMargins( sides );
	const auto g = w.sectionAt( 11 );
	const auto station = int( std::round( ( Survey::east.centre().x - box.lowCm.x ) / ( 100 * g.dxM ) ) ) - 1;
	const auto inside = [&]( int y ) {
		const auto c = w.cellAt( 11, station, y );
		return c.lowCm.y < Survey::north.lo.y && c.highCm.y > Survey::east.hi.y;
	};
	double width = 0;
	for ( int y = 0; y < g.ny; ++y )
		if ( inside( y ) )
			width += 100. * g.dyM * w.cellAt( 11, station, y ).east.open;
	equal( width, 114., 2.e-4, "closed return at pen" );
	const V3 under = V3{ 2985, 1951, -61 };
	auto sample = w.sectionAt( 11, under );
	require( sample.liquid.valid && sample.liquid.gaugePa > 0, "water below loading deck" );
	const auto before = w.balance();
	const V3 p = V3{ 3940, 1981, -57 };
	const double supply = 7.81234567890123e-7;
	double offered = 0;
	w.withExchanges(
		[&]( const F::Exchange& e ) {
			require( e.reach == 11 && e.site >= 0 && e.source == F::Supply::Arrival, "arrival cause" );
			offered += e.signedM3;
		},
		[&] { require( w.disturb( p, V3{ -2, 0, -.25f }, 10, supply ), "real aperture source" ); } );
	equal( offered, supply, 1.e-18, "gross arrival mass" );
	double passed = 0;
	for ( int i = 0; i < 24; ++i )
		w.step( earth, Serial{}, [&]( const Point& event ) {
			if ( event.north || event.lower.site % g.nx != station )
				return;
			const int row = event.lower.site / g.nx;
			if ( inside( row ) )
				passed += std::abs( event.signedM3 );
		} );
	require( passed > 0, "no pen transfer" );
	equal( w.balance().liquidM3 - before.liquidM3, supply, 1.e-11, "pen closure" );
	std::printf( "Hydraulic passage %.9g cm, %.10g m³ observed under pressure\n", width, passed );
}
} // namespace
int main() {
	elbow();
	phase();
	phaseAtGate();
	pen();
}
