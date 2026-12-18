#include "Game/Physics/ReliefSite.hpp"
#include <cstdio>
#include <stdexcept>
#include <algorithm>

using namespace orra::physics;
using namespace drainage;
namespace M = orra::resources::LiquidMaterial;
static constexpr double pa = liquids::atmospherePa, g = 9.80665;
static void check( bool good, const char* msg ) {
	if ( !good )
		throw std::logic_error( msg );
}
static void near( double a, double b, double eps, const char* msg ) {
	if ( !( std::abs( a - b ) <= eps ) ) {
		std::fprintf( stderr, "%s %.14g expected %.14g\n", msg, a, b );
		throw std::logic_error( msg );
	}
}
static Transfer addWater( double m3, double t, double k = 294.15 ) {
	auto q =
		liquids::charge( M::FreshWater, k, pa, m3 * liquids::evaluate( M::FreshWater, k, pa ).densityKgM3 );
	return { basin::Cohort::stamped( q, t ), m3 };
}

static constexpr double cellM2 = 224.;
static constexpr uint32_t id = 101;
struct Outlets {
	double level = -.57, area = cellM2, volume{}, limit = 1000., share = 1.;
	double deep{}, deepLimit = 1.e9, first = -1., fastest{}, moment{};
	uint32_t receipts{};
	water::Head head() const { return { level + volume / area, area, limit - volume, 998., pa }; }
	void drain( Interceptor& d, double t, const Emergency& open = {} ) {
		d.advance(
			t, g, open, [&] { return head(); },
			[&]( const Transfer& q, double v ) {
				double accepted = std::min( q.volumeM3, std::max( 0., deepLimit - deep ) );
				if ( accepted > 0. ) {
					if ( first < 0. )
						first = d.seconds();
					fastest = std::max( fastest, v );
					deep += accepted;
				}
				return accepted;
			},
			[&]( const Transfer& q, double rate ) {
				check( q.volumeM3 > 0. && q.parcel.quantity.massKg > 0. && rate > 0., "empty credit" );
				check( d.relief().headM() > head().levelM - 1.e-3, "paid against the tide" );
				const double got = q.volumeM3 * share;
				volume += got;
				moment += q.parcel.birthKgS * share;
				++receipts;
				return got;
			} );
	}
};
static void balance( const Interceptor& chain, const Outlets& flow ) {
	const auto& q = chain.totals();
	const auto incoming = q.fromRoad.parcel.quantity;
	const auto branch = q.fromLateral.parcel.quantity;
	basin::Cohort checkOut = q.toHigh.parcel;
	checkOut += q.toLow.parcel;
	checkOut += q.toRoad.parcel;
	for ( auto* c : { &chain.street(), &chain.approach(), &chain.collector(), &chain.relief() } ) {
		check( c->availableM3() >= 0., "negative capacity" );
		checkOut += c->liquid().total();
	}
	for ( const auto& parcel : chain.underway().parcels )
		checkOut += parcel.paid.parcel;
	near( chain.heldKg() + q.toRoad.parcel.quantity.massKg + q.toLow.parcel.quantity.massKg +
			  q.toHigh.parcel.quantity.massKg + q.vaporKg,
		  incoming.massKg + branch.massKg, 2.e-7, "lost mass" );
	near( checkOut.quantity.massKg + q.vaporKg, incoming.massKg + branch.massKg, 2.e-7, "lost parcel" );
	near( checkOut.quantity.enthalpyJ + q.vaporJ + q.rejectedJ,
		  q.heatInJ + incoming.enthalpyJ + branch.enthalpyJ, .02, "lost heat" );
	near( q.toHigh.volumeM3, flow.volume, 1.e-12, "mismatch at pound" );
	near( q.toLow.volumeM3, flow.deep, 1.e-12, "mismatch at collector" );
	near( q.toHigh.parcel.birthKgS, flow.moment, 5.e-6, "lost discharge age" );
	if ( q.vaporKg == 0. )
		near( checkOut.birthKgS, q.fromRoad.parcel.birthKgS + q.fromLateral.parcel.birthKgS, 1.e-4,
			  "lost age" );
}
static void shapeTest( const Spillway& s ) {
	for ( const auto* c : { &s.pit, &s.approach, &s.collector, &s.trough } ) {
		const auto& a = c->shape;
		for ( int j = 0; j <= 2319; ++j ) {
			const double z = a.bottomM + j * ( a.limitM - a.bottomM ) / 2319.;
			near( a.level( a.volume( z ) ), z, 1.e-9, "pressure level reconstruction" );
		}
	}
	near( s.pit.shape.volume( s.link.invertM ), .8 * .4 * .31, 3.e-15, "catch depth" );
	near( s.collector.shape.volume( s.lip ), ( 1.12 * 1.24 - .24 * .24 ) * .2, 3.e-15, "stock at drop" );
	near( s.collector.shape.volume( -.61 ), 1.12 * 1.24 * .61 - .24 * .24 * .2, 3.e-15, "standpipe" );
	near( s.trough.shape.volume( -.61 ), .8 * .715 * .12, 2.e-15, "sloped pool" );
	near( s.trough.shape.volume( -.19 ), .8 * ( .715 * .48 + .12 * .36 + .135 * .03 ), 2.e-15,
		  "full inclined passage" );
	near( s.approach.shape.volume( -.34 ), .32 * .8 * .52, 2.e-15, "inclined approach" );
	const auto& slot = s.seat;
	water::Head hi{ -.26, 10., 1. }, lo{ -.76, 10., 1. };
	Leaf flap;
	flap.advance( slot, lo, hi, g, 10000. );
	check( flap.settled(), "reverse gate opened" );
	auto p = flap.load( slot, hi, lo, g );
	double upper = 0., lower = 0.;
	for ( int j = 0; j < 100000; ++j ) {
		const double dl = ( slot.crownM - slot.sillM ) / 100000;
		const double z = slot.sillM + dl * ( j + .5 );
		const auto K = slot.widthM * dl * ( slot.shaftM - z ) * g;
		upper += K * std::max( 0., hi.levelM - z ) * hi.densityKgM3;
		lower += K * std::max( 0., lo.levelM - z ) * lo.densityKgM3;
	}
	near( p.frontNm, upper, 2.e-7, "pressure torque" );
	near( p.backNm, lower, 2.e-7, "submerged band" );
	flap.advance( slot, hi, lo, g, .02 );
	check( flap.radians > 0 && flap.speed > 0 && flap.radians < -s.seat.openRad, "invalid opening" );
	flap.advance( slot, lo, hi, g, 10. );
	check( flap.settled(), "reverse gate stuck" );
	std::printf(
		"Torque %.9g/%.9g Nm. Trapped pit %.9g L, approach %.9g L, lip %.9g L, sill %.9g L, trough %.9g L\n",
		upper, lower, 1000 * s.pit.shape.volume( -.84 ), 1000 * s.approach.shape.volume( -.84 ),
		1000 * s.collector.shape.volume( -1.02 ), 1000 * s.collector.shape.volume( -.61 ),
		1000 * s.trough.shape.volume( -.61 ) );
}
struct Passage {
	double first = -1., maxAngle{}, peakM3s{}, top{}, loadedTop{}, held{}, low{}, high{}, rain{}, rejected{};
};
static Passage rain( const Spillway& s, double duration, double mmPerHour, double area, Emergency open,
					 Outlets d, double interval, double drop = 0., double dropAt = 0. ) {
	Interceptor chain( s );
	Passage result;
	result.loadedTop = result.top = s.pit.shape.bottomM;
	double backlog{};
	const int frames = int( std::lround( duration / interval ) );
	for ( int j = 0; j < frames; ++j ) {
		if ( drop && j == int( std::lround( dropAt / interval ) ) ) {
			check( !d.receipts, "premature tidal flow" );
			d.level -= drop;
		}
		double t = interval * j;
		double incoming = area * mmPerHour * interval / 3600000.;
		result.rain += incoming;
		backlog += incoming;
		const double available = chain.street().availableM3();
		double q = std::min( available, backlog );
		if ( q > 0. )
			check( chain.add( addWater( q, t ) ), "rain deposition" );
		backlog -= q;
		result.loadedTop = std::max( result.loadedTop, chain.street().headM() );
		d.drain( chain, t + interval, open );
		auto state = chain.pose();
		result.top = std::max( result.top, chain.street().headM() );
		check( state.valid && state.angleRad <= 0 && state.angleRad >= s.seat.openRad,
			   "leaf travels beyond stops" );
		result.maxAngle = std::max( result.maxAngle, -double( state.angleRad ) );
		result.peakM3s = std::max( result.peakM3s, double( state.flowM3s ) );
		if ( result.first < 0. && state.flowM3s > 0. )
			result.first = t;
	}
	result.held = chain.heldKg();
	result.low = d.deep;
	result.high = d.volume;
	result.rejected = backlog;
	check( std::abs( result.rain - ( backlog + chain.totals().fromRoad.volumeM3 ) ) < 1.e-10,
		   "road volume recovered" );
	balance( chain, d );
	std::printf( "Gross %.1f mm/h over %.1f m2, %.2f s tail %+.3f m shaft %.4f. input %.9g L street before "
				 "%.8g m after %.8g m pending %.8g L paid %.9g L deep %.9g L chamber/flight %.10g kg onset "
				 "%.6g s peak %.9g L/s stroke %.7g deg\n",
				 mmPerHour, area, duration, d.level, open.shaft, 1000 * result.rain, result.loadedTop,
				 result.top, 1000 * backlog, 1000 * d.volume, 1000 * d.deep, result.held, result.first,
				 1000 * result.peakM3s, result.maxAngle * 180 / std::numbers::pi );
	return result;
}

// Nonuniform tail and material accounting at one surveyed gate.
// A high adjacent pocket can exert pressure but cannot fund a jet.
// Low strips share the same angular state and finite source.
struct BandReceipt {
	std::array<double, 3> admitted{}, mass{}, work{}, impulse{}, fraction{ 1., 1., 1. };
	double operator()( size_t j, const Transfer& payment, double ) {
		check( j < 3, "missing downstream band" );
		const double accepted = fraction[j] * payment.volumeM3;
		admitted[j] += accepted;
		mass[j] += fraction[j] * payment.parcel.quantity.massKg;
		return accepted;
	}
	void paid( size_t j, const water::Relief& p ) {
		check( p.movedKg > 0. && p.pressureWorkJ >= 0. && p.maximumImpulseNs >= 0. && p.owner == id,
			   "unpaid impact" );
		near( p.movedKg, mass[j], 2.e-13, "incorrect paid area" );
		check( p.maximumImpulseNs * p.maximumImpulseNs <= 2. * p.pressureWorkJ * p.movedKg + 1.e-13,
			   "excess impulse" );
		work[j] = p.pressureWorkJ;
		impulse[j] = p.maximumImpulseNs;
	}
};
static void unequalTail( const Spillway& s ) {
	Storage pond( s.trough, s.trough.shape.volume( -.37 ), 293.15, 0. );
	water::Head src{ pond.headM(), s.trough.shape.area( pond.headM() ), pond.liquid().mobileM3,
					 pond.liquid().density(), pa };
	const water::Flap gate{ s.port, s.seat.sillM, s.seat.crownM, s.seat.widthM, s.seat.plate->data.contraction,
							.7 };
	const water::Head a{ -.19, .15, 1., 998. }, b{ -.46, .21, 2., 998. }, c{ -.72, .45, 2., 998. };
	Tail tail;
	tail.count = 3;
	tail.sites[0] = { a, .25 };
	tail.sites[1] = { b, .5 };
	tail.sites[2] = { c, .25 };
	Leaf hinge;
	const auto load = hinge.load( s.seat, src, tail, g );
	near( load.backNm,
		  .25 * hinge.load( s.seat, src, a, g ).backNm + .5 * hinge.load( s.seat, src, b, g ).backNm +
			  .25 * hinge.load( s.seat, src, c, g ).backNm,
		  1.e-12, "wrong tail moment" );
	check( std::abs( load.backNm -
					 hinge.load( s.seat, src, water::Head{ tail.mean(), .81, 1., 998. }, g ).backNm ) > .1,
		   "missed pressure variation" );
	BandReceipt each;
	Distribution proposal;
	proposal.discharge( pond, src, tail, gate, .18, g, each );
	check( each.admitted[0] == 0. && each.admitted[1] > 0. && each.admitted[2] > 0., "lost tail contrast" );
	const double terminal = pond.after( -proposal.totalM3 );
	check( terminal >= b.levelM + each.admitted[1] / b.areaM2 - 1.e-5 &&
			   terminal >= c.levelM + each.admitted[2] / c.areaM2 - 1.e-5,
		   "negative payment head" );
	BandReceipt cut;
	cut.fraction = { 0., .25, 0. };
	Distribution partial;
	partial.discharge( pond, src, tail, gate, .18, g, cut );
	near( partial.totalM3, .25 * each.admitted[1], 1.e-15, "unaccepted flow" );
	check( cut.mass[0] == 0. && cut.work[2] == 0. && partial.energyJ > 0. && cut.impulse[1] > 0.,
		   "partial work" );
	Distribution split, one;
	BandReceipt splitPay, onePay;
	Tail flat = tail;
	for ( unsigned i = 0; i < 3; ++i ) {
		flat.sites[i].level = c;
		flat.sites[i].level.areaM2 = c.areaM2 * flat.sites[i].fraction;
		flat.sites[i].level.capacityM3 = c.capacityM3 * flat.sites[i].fraction;
	}
	split.discharge( pond, src, flat, gate, .1, g, splitPay );
	one.discharge( pond, src, Tail( c ), gate, .1, g, onePay );
	near( split.totalM3, one.totalM3, 2.e-13, "strip count changed flux" );
	near( split.energyJ, one.energyJ, 2.e-10, "strip count changed work" );
	std::printf( "Bands %.10g/%.10g/%.10g L, work %.10g J, partial %.10g J. Uniform 1/3 discrepancy %.10g m3\n",
				 each.admitted[0] * 1000., each.admitted[1] * 1000., each.admitted[2] * 1000., proposal.energyJ,
				 partial.energyJ, std::abs( split.totalM3 - one.totalM3 ) );
}
int main() {
	std::setbuf( stdout, nullptr );
	const auto s = surveyed( id, 0. );
	check( s.valid(), "invalid survey" );
	shapeTest( s );
	unequalTail( s );
	Outlets receiving;
	Interceptor quiet( s );
	receiving.drain( quiet, 16. * 3600. );
	check( quiet.heldKg() == 0. && quiet.leaf().settled() && receiving.deep == 0. && receiving.volume == 0.,
		   "cold-load water" );
	// A supply inside the catch pit can stay trapped throughout a tide.
	check( quiet.add( addWater( .09, quiet.seconds() ) ), "retained stock" );
	receiving.level = -.12;
	receiving.drain( quiet, quiet.seconds() + 3600. );
	near( quiet.street().liquid().mobile.age( quiet.seconds() ), 3600., 1.e-9, "catch age" );
	near( quiet.street().liquid().mobileM3, .09, 0., "unexpected seep" );
	balance( quiet, receiving );
	// Deep shaft after a real rim. Stop the receiver, then admit
	// a partial amount and finally the balance at the same lip.
	{
		Interceptor stopped( s );
		Outlets d;
		check( stopped.lateral( addWater( .78, 0. ) ), "drop supply" );
		d.deepLimit = 0.;
		d.drain( stopped, 1. );
		check( stopped.underway().airborneM3 > 0. && d.deep == 0., "instant arrival" );
		d.drain( stopped, 120. );
		near( stopped.underway().airborneM3, s.bore * s.bore * ( s.lip - s.toe ), 2.e-14, "shaft volume" );
		std::printf( "Parked %.16g L %zu entries latest %.18g m3 after %.10g s, spare %.18g\n",
					 1000 * stopped.underway().airborneM3, stopped.underway().parcels.size(),
					 stopped.underway().parcels.back().paid.volumeM3, stopped.underway().parcels.back().arriveS,
					 stopped.underway().hold( s.bore, s.lip - s.toe ) );
		check( stopped.underway().parcels.size() == 1, "unbounded backed-up parcels" );
		balance( stopped, d );
		d.deepLimit = .01;
		d.drain( stopped, 123. );
		near( d.deep, .01, 1.e-15, "partial payment" );
		balance( stopped, d );
		d.deepLimit = 2.;
		d.drain( stopped, 460. );
		balance( stopped, d );
		std::printf( "After main supply %.9g L to deep, %.10g L retained in pit, %.10g L in trap, %.10g L in "
					 "main, %.10g L in flight\n",
					 d.deep * 1000., 1000 * stopped.street().liquid().mobileM3,
					 1000 * stopped.approach().liquid().mobileM3, 1000 * stopped.collector().liquid().mobileM3,
					 1000 * stopped.underway().airborneM3 );
		// The previously asserted >480 L ignored reverse travel into
		// the connected gully when its downstream chamber filled first.
		// Measure both traps and require the physical standpipe limit.
		check( d.deep > .01 && d.volume == 0. && stopped.approach().liquid().mobileM3 > 0. &&
				   stopped.street().liquid().mobileM3 > 0. &&
				   stopped.street().headM() <= s.link.invertM + .001 &&
				   stopped.collector().headM() >= s.lip - 1.e-9 && stopped.collector().headM() < s.lip + .00015,
			   "deep discharge" );
		near( d.deep,
			  .78 - stopped.street().liquid().mobileM3 - stopped.approach().liquid().mobileM3 -
				  stopped.underway().airborneM3 - s.collector.shape.volume( s.lip ),
			  .00022, "settled paid drop" );
		Interceptor early( s );
		Outlets e;
		check( early.lateral( addWater( .5, 0. ) ), "unobstructed supply" );
		e.drain( early, 5. );
		const double expected = std::sqrt( 2. * ( s.lip - s.bed ) / g );
		check( e.first >= expected && e.first <= expected + 1. / 60., "wrong flight time" );
		near( e.fastest, g * expected, 1.e-13, "wrong impact speed" );
		balance( early, e );
		std::printf( "Deep arrival %.8g s from %.8g s free flight, %.8g m/s. Reopened deep outlet %.9g L\n",
					 e.first, expected, e.fastest, 1000. * d.deep );
	}
	auto low = rain( s, 1200., 25.4, 100., {}, Outlets{}, .25 );
	check( low.high == 0. && low.maxAngle == 0. && low.low > .4 && low.rejected < 1.e-8, "ordinary rain" );
	auto withheld = rain( s, 172., 50.8, 600., { 0., 1., 1. }, Outlets{ -.2 }, .05 );
	auto open = rain( s, 172., 50.8, 600., { 0., 1., 1. }, Outlets{ -1. }, .05 );
	auto drowning = rain( s, 172., 50.8, 600., { 0., 1., 1. }, Outlets{}, .05 );
	auto falling = rain( s, 172., 50.8, 600., { 0., 1., 1. }, Outlets{ -.2 }, .05, .37, 168. );
	check( withheld.high == 0. && withheld.maxAngle == 0., "tide lock" );
	check( open.high > drowning.high && open.first < drowning.first && drowning.high > 0., "no backwater" );
	check( falling.first >= 168. && falling.maxAngle > 0. && falling.high > 0., "tide release" );
	auto overflow = rain( s, 260., 50.8, 600., { 0., 1., 0. }, Outlets{ -.01 }, .1 );
	check( overflow.rejected > .2 && overflow.loadedTop >= s.pit.shape.rimM &&
			   overflow.top <= overflow.loadedTop && overflow.high == 0. && overflow.low == 0.,
		   "ponding" );
	return 0;
}
