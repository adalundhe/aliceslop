#include "Game/Physics/District.hpp"
#include "Game/Physics/Mains.hpp"
#include "Game/Physics/StreetFilm.hpp"
#include "Game/Physics/WaterReceipts.hpp"
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
namespace {
using namespace orra;
using namespace orra::physics;
namespace D = drainage;
using FW = FluidWorld;
constexpr double g = 9.80665;
const auto& fresh = resources::LiquidMaterial::FreshWater;
const double rho = liquids::evaluate( fresh, 293.15, liquids::atmospherePa ).densityKgM3;
void check( bool condition, const char* reason ) {
	if ( !condition )
		throw std::logic_error( reason );
}
void near( double measured, double expected, double tolerance, const char* reason ) {
	if ( !( std::abs( measured - expected ) <= tolerance ) ) {
		std::fprintf( stderr, "%s %.17g expected %.17g +/-%.5g\n", reason, measured, expected, tolerance );
		throw std::logic_error( reason );
	}
}
D::Transfer parcel( double m3, double seconds ) {
	const auto payload = liquids::charge( fresh, 293.15, liquids::atmospherePa, rho * m3 );
	return { basin::Cohort::stamped( payload, seconds, false ), m3 };
}
void same( const basin::Cohort& a, const basin::Cohort& b ) {
	near( a.quantity.massKg, b.quantity.massKg, 2.e-7, "mass" );
	near( a.quantity.enthalpyJ, b.quantity.enthalpyJ, .02, "enthalpy" );
	near( a.quantity.saltKg, b.quantity.saltKg, 0., "solute" );
	near( a.birthKgS, b.birthKgS, 5.e-5, "birth time" );
	near( a.originalKg, b.originalKg, 2.e-7, "opening stock" );
}
struct Profile {
	int x{}, y{};
	uint32_t id{};
	D::Connection route{};
	D::Aperture grate{};
	double start{}, first = -1., latest = -1., lastContact = -1.;
	D::Transfer charged{}, deep{}, side{};
	unsigned n{}, held{};
	double work{}, trappedJ{};
	V3 home() const { return V3{ City::block * x + 2500, City::block * y + 2500, 0 }; }
};
struct Trial {
	std::unique_ptr<City> city = std::make_unique<City>();
	std::unique_ptr<District> district = std::make_unique<District>();
	std::unique_ptr<FW> wet = std::make_unique<FW>();
	std::unique_ptr<StreetFilm> film = std::make_unique<StreetFilm>(
		&resources::StreetFlow::Setts, liquids::Placement( resources::LiquidFill::Temperate ) );
	D::Mains mains;
	water::Receipts paid;
	std::array<D::Mains::Release, D::Tail::limit + 1> last{};
	size_t sent{};
	int step{};
	V3 local{};
	bool resident{};
	double now() const { return double( step ) / SimulationHz; }
	Trial() { city->startWeather( 104 ); }
	bool open( uint32_t id ) const {
		for ( const auto& a : film->intakes() )
			if ( a.id == id )
				return true;
		return false;
	}
	unsigned receipts{}, rounded{};
	double mismatch{}, massError{}, energyError{};
	void balance() {
		const auto v = paid.check( *wet );
		mismatch = std::max( mismatch, v.maxMismatch );
		massError = std::max( massError, std::abs( v.massError ) );
		energyError = std::max( energyError, std::abs( v.energyError ) );
		check( v.maxMismatch < 1.e-9 && std::abs( v.massError ) < .00003 && std::abs( v.energyError ) < 2.,
			   "resident composition diverged" );
	}
	void publish() {
		balance();
		std::printf( "Resident ledger m3 %.12g kg %.12g J %.12g receipts %u unresolvable %u\n", mismatch,
					 massError, energyError, receipts, rounded );
		check( !rounded, "accepted transfer did not change resident stock" );
	}
	// These are metered boundary grants to or withdrawals from the actual
	// receiver. Any imposed pressure change must also move the charge.
	double receive( const water::Mouth& mouth, double m3, uint64_t id, const D::Transfer* known = nullptr ) {
		const auto accepted = wet->receive( mouth, m3, id );
		if ( accepted > 0. ) {
			const auto q =
				known ? known->parcel.portion( accepted / known->volumeM3 ) : parcel( accepted, now() ).parcel;
			paid.paid( mouth.reach, mouth.site, q, accepted, true );
		}
		return accepted;
	}
	double withdraw( const water::Mouth& mouth, double m3, double z, uint64_t id ) {
		return wet->withExchanges(
			[&]( const FW::Exchange& e ) {
				check( e.reach == mouth.reach && e.site == mouth.site && e.signedM3 < 0. &&
						   e.source == FW::Supply::Withdrawal,
					   "wrong pressure control site" );
				paid.markOff( e );
			},
			[&] { return wet->withdraw( mouth, m3, z, id ); } );
	}
	void travel( Profile& p, V3 point ) {
		city->stream( point );
		if ( resident )
			film->flush( mains );
		const auto next = districtOrigin( point );
		if ( resident )
			wet->shift( local - next );
		resident = true;
		local = next;
		district->load( *city, local, *wet );
		wet->setShelter( district->shelter );
		paid.connect( *wet, now() );
		balance();
		film->setDomain( *city, district->shelter, local );
		mains.connect( *city, local, *wet, film->intakes() );
		const auto page = std::find_if( city->parcels().begin(), city->parcels().end(),
										[&]( const auto& q ) { return q.x == p.x && q.y == p.y; } );
		check( page != city->parcels().end(), "station not in district" );
		const auto* port = city->stormPort( *page );
		check( port && port->portId && ( !p.id || port->portId == p.id ), "changed city key" );
		p.id = port->portId;
		p.route = D::Connection::survey( *city, *page, *port, local, *wet );
		for ( const auto& a : film->intakes() )
			if ( a.id == p.id )
				p.grate = a;
		const auto stage = mains.has( p.id ) ? mains.stage( p.id ) : D::Stage{};
		const auto pose = mains.pose( p.id );
		std::printf( "Location %d,%d at %.3f seconds, lod %d local %.0f %.0f, road %d both mouths %d pose %d "
					 "intake %.10g m3 bands %zu\n",
					 p.x, p.y, now(), int( page->lod ), double( local.x ), double( local.y ),
					 int( open( p.id ) ), int( bool( p.route ) ), int( pose.valid ), stage.acceptM3,
					 p.route.count );
	}
	void incoming( Profile& p, double m3 ) {
		const double amount = std::min( m3, mains.stage( p.id ).acceptM3 );
		if ( amount <= 1.e-11 )
			return;
		check( open( p.id ), "street receipt outside wet map" );
		auto receipt = parcel( amount, now() );
		mains.receive( p.id, receipt.volumeM3, receipt.parcel.quantity );
		D::Totals::count( p.charged, receipt );
	}
	void account( const Profile& p ) const {
		const auto* plant = mains.plant( p.id );
		check( plant != nullptr, "lost paid station" );
		const auto& q = plant->totals();
		same( q.fromRoad.parcel, p.charged.parcel );
		same( q.toLow.parcel, p.deep.parcel );
		same( q.toHigh.parcel, p.side.parcel );
		basin::Cohort counted{};
		for ( auto* tank : { &plant->street(), &plant->approach(), &plant->collector(), &plant->relief() } )
			counted += tank->liquid().total();
		const auto& shaft = plant->underway();
		for ( const auto& packet : shaft.parcels )
			counted += packet.paid.parcel;
		counted += q.toRoad.parcel;
		counted += q.toLow.parcel;
		counted += q.toHigh.parcel;
		same( counted, p.charged.parcel );
		near( counted.age( now() ), p.charged.parcel.age( now() ), 2.e-8, "station cohort age" );
		const auto reading = mains.gauge( p.id );
		near( reading.meanAgeSeconds, plant->street().liquid().total().age( now() ), 2.e-8, "readback age" );
		near( shaft.energy.arrivingJ, shaft.energy.workJ + shaft.energy.arrestJ + shaft.energy.liftJ, 2.e-7,
			  "unpaid station work" );
		near( p.work, shaft.energy.workJ + q.outfallWorkJ, 2.e-7, "receipt work mismatch" );
		near( mains.inventory().errorKg(), 0., 2.e-7, "network imbalance" );
	}
	void advance( Profile& p ) {
		sent = 0;
		const double at = now();
		auto notify = [&]( uint32_t id ) {
			check( open( id ), "wake outside street map" );
			film->wakeDrain( id );
		};
		auto adopt = [&]( const D::Mains::Release& r ) {
			check( r.origin == p.id && r.supplied.volumeM3 > 0., "foreign grant" );
			near( r.timeS, at, 1.e-12, "changed barrier" );
			check( r.timeS >= p.latest && r.impulseLimitNs >= 0. && r.workJ >= 0., "invalid service account" );
			if ( r.deep ) {
				const auto& m = p.route.deep;
				check( r.mouth.reach == m.reach && r.mouth.site == m.site, "wrong lower destination" );
				check( r.contactS <= at + 1.e-12, "future contact" );
				if ( r.workJ == 0. )
					++p.held;
				p.lastContact = r.contactS;
				p.trappedJ += r.dissipatedJ;
			} else {
				bool match = false;
				for ( size_t i = 0; i < p.route.count; ++i ) {
					const auto& m = p.route.bands[i].mouth;
					match |= r.mouth.reach == m.reach && r.mouth.site == m.site;
				}
				check( match, "wrong upper destination" );
			}
			D::Totals::count( r.deep ? p.deep : p.side, r.supplied );
			p.work += r.workJ;
			if ( p.first < 0. )
				p.first = at;
			p.latest = at;
			++p.n;
			check( sent < last.size(), "unbounded release multiplicity" );
			last[sent++] = r;
			const auto& selected = paid.read( r.mouth.reach, r.mouth.site );
			const auto before = selected.mobile;
			const auto volume = selected.mobileM3;
			paid.accept( *wet, r );
			auto expected = before;
			expected += r.supplied.parcel;
			same( selected.mobile, expected );
			near( selected.mobileM3, volume + r.supplied.volumeM3, 0., "wrong extensive volume" );
			++receipts;
			if ( !( selected.mobileM3 > volume && selected.mobile.quantity.massKg > before.quantity.massKg ) )
				++rounded;
		};
		++step;
		paid.interval( now(), 293.15 );
		mains.advance( now(), g, *wet, notify, adopt );
		if ( step % SimulationHz == 0 )
			balance();
		if ( mains.plant( p.id ) )
			account( p );
	}
};
struct Contact {
	Trial& t;
	Profile& p;
	D::Approach impact{};
	D::DropBudget energy{};
	water::Head surface() const { return t.wet->tail( p.route.deep, p.route.originZM ); }
	double operator()( const D::Transfer& offered, double ) {
		return t.receive( p.route.deep, offered.volumeM3, p.id, &offered );
	}
	void paid( const D::Transfer&, const D::Approach& h, const D::DropBudget& q ) {
		impact = h;
		energy = q;
	}
};
void pause( Trial& t, Profile& p, double flooded, bool interrupt, bool late ) {
	const auto layout = D::surveyed( p.id, p.grate.sillM );
	const auto& m = p.route.deep;
	Contact c{ t, p };
	const auto stored = t.wet->upstream( m );
	near( t.withdraw( m, stored.capacityM3, 0., 772 ), stored.capacityM3, 1.e-13, "bed drain" );
	near( c.surface().levelM, layout.bed, 1.e-12, "bed" );
	D::Shaft shaft;
	auto q = parcel( .003, 0. );
	D::Transfer paid;
	shaft.launch( q, 0., layout, g, c );
	int next = late ? 165 : 60;
	const double start = double( next ) / SimulationHz;
	for ( int i = 0; i < next; ++i )
		shaft.land( double( i ) / SimulationHz, c, paid, layout, g );
	check( !paid && shaft.parcels.size() == 1, "missing pending landing" );
	const double lost = interrupt ? 10. : 0.;
	if ( interrupt )
		shaft.pause( lost );
	const auto opening = start + lost;
	if ( flooded > 0. ) {
		const double added = flooded * c.surface().areaM2;
		near( t.receive( m, added, 773 ), added, 1.e-12, "head restoration" );
	}
	for ( int i = next; i <= 360; ++i )
		shaft.land( lost + double( i ) / SimulationHz, c, paid, layout, g );
	same( q.parcel, paid.parcel );
	check( shaft.parcels.empty(), "lost offered liquid after stream" );
	const double gravityWork = q.parcel.quantity.massKg * g * ( layout.lip - layout.bed );
	const auto free = std::sqrt( 2. * ( layout.lip - layout.bed ) / g );
	std::printf( "Receiver %.2f m pause %.3f to %.3f, paid contact %.12g, %.11g m/s, "
				 "excess %.12g J, work %.12g J\n",
				 flooded, start, opening, c.impact.contactS, c.impact.speedMps,
				 c.energy.arrivingJ - gravityWork, c.energy.workJ );
	if ( !interrupt || !late ) {
		near( c.impact.contactS, free + lost, 2.e-12, "moved dry arrival" );
		near( c.energy.arrivingJ, gravityWork, 1.e-10, "dry work" );
	} else {
		near( c.impact.contactS, opening, 0., "contact stamped inside pause" );
		near( c.energy.arrivingJ, gravityWork, 1.e-10, "launched below bed" );
	}
}

void unavailable( Trial& t, Profile& p ) {
	const auto stage = t.mains.has( p.id ) ? t.mains.stage( p.id ) : D::Stage{};
	check( !t.open( p.id ) && !stage.acceptM3 && !stage.offerM3, "off-map inlet still active" );
	for ( auto id : t.mains.registered() )
		check( id != p.id, "off-map intake still scheduled" );
	if ( t.mains.plant( p.id ) ) {
		bool refused = false;
		const auto liquid = parcel( .0002, t.now() );
		try {
			t.mains.receive( p.id, liquid.volumeM3, liquid.parcel.quantity );
		} catch ( const std::domain_error& ) {
			refused = true;
		}
		check( refused, "unfunded off-sheet rain entered" );
		t.account( p );
	}
}
void fringe( Trial& t, Profile& p, bool cold ) {
	const auto contact = p.home() + V3{ City::block, 0, 0 };
	t.travel( p, contact );
	check( bool( p.route ) && !t.open( p.id ), "expected a supported gate outside the aperture" );
	unavailable( t, p );
	const auto pose = t.mains.pose( p.id );
	check( pose.valid, "gate disappeared at intake boundary" );
	near( pose.tailCm, 100. * p.route.pressure( *t.wet ).mean(), 1.e-5, "incorrect receiving pressure" );
	if ( !cold )
		return;
	// The true physical receiving head may vary on an unloaded road
	// edge. A dry closed upstream chamber cannot fund any grant.
	const auto& m = p.route.bands[0].mouth;
	const auto level = t.wet->tail( m );
	const double amount = .15 * level.areaM2;
	near( t.receive( m, amount, 337 ), amount, 2.e-13, "upstream cold control" );
	for ( int i = 0; i < 120; ++i )
		t.advance( p );
	const auto after = t.mains.pose( p.id );
	check( after.valid && after.angleRad == 0. && after.rateRadS == 0. && after.flowM3s == 0.,
		   "passive high gate opened" );
	near( after.tailCm, 100. * p.route.pressure( *t.wet ).mean(), 1.e-5, "stale actual pressure" );
	check( after.tailCm > pose.tailCm && t.mains.plant( p.id )->heldKg() == 0., "unpaid pressure trigger" );
	near( t.withdraw( m, amount, 0., 338 ), amount, 2.e-13, "cold pressure refund" );
	check( !p.n && !t.mains.inventory().acceptedKg, "pressure generated street supply" );
}

// Simultaneous paid flow through one lower shaft and several upper
// pressure bands. All deliberate tail changes are real withdrawals
// or admissions into the same local volumes. The transmitter keeps
// every accepted charge separately from those boundary reservations.
void simultaneous() {
	Trial t;
	Profile p{ 7, -2 };
	t.travel( p, p.home() );
	check( t.open( p.id ) && p.route.count > 1, "need the measured multi-band relief" );
	t.mains.service( p.id, { .20, 1., 1. } );
	int overlap = 0;
	// First keep the receiving levels near their initial positions.
	// Remove only liquid physically admitted at each entitled face.
	double returned = 0.;
	for ( int i = 0; i < 36 * SimulationHz && overlap < 120; ++i ) {
		t.incoming( p, .0006 );
		const auto deep = p.deep.volumeM3, side = p.side.volumeM3;
		t.advance( p );
		overlap += int( p.deep.volumeM3 > deep && p.side.volumeM3 > side );
		for ( size_t j = 0; j < t.sent; ++j ) {
			const auto& r = t.last[j];
			const auto q = t.withdraw( r.mouth, r.supplied.volumeM3, 0., 901 );
			near( q, r.supplied.volumeM3, 2.e-13, "tail move exceeded paid discharge" );
			returned += q;
		}
		near( returned, p.deep.volumeM3 + p.side.volumeM3, 2.e-10, "unbalanced controlled receiver" );
	}
	check( overlap == 120, "missing simultaneous payments" );
	const double changed = t.now();
	const auto n = p.n;
	const auto downstream = p.deep.volumeM3;
	const auto upper = p.side.volumeM3;
	const auto angle = t.mains.pose( p.id );
	check( angle.valid && angle.angleRad < 0., "loaded relief is closed" );
	fringe( t, p, false );
	const auto entered = t.mains.pose( p.id );
	check( entered.valid && entered.angleRad == angle.angleRad && entered.rateRadS == angle.rateRadS,
		   "existing hinge lost on pressure-only route" );
	auto fill = [&]( const water::Mouth& out ) {
		const double space = t.wet->tail( out ).capacityM3;
		near( t.receive( out, space, 902 ), space, 2.e-13, "invalid charged pressure reservation" );
	};
	for ( size_t j = 0; j < p.route.count; ++j )
		fill( p.route.bands[j].mouth );
	fill( p.route.deep );
	for ( int i = 0; i < 240; ++i ) {
		t.advance( p );
		check( p.n == n, "motion against full outlet leaked" );
	}
	// With the receiver at capacity no hidden grant can be awarded
	// by an open leaf. Lower the water on the upper side first.
	const auto afterBlock = t.mains.pose( p.id );
	check( afterBlock.valid && std::abs( afterBlock.angleRad ) < std::abs( angle.angleRad ),
		   "differential pressure not applied after inlet departure" );
	for ( size_t j = 0; j < p.route.count; ++j ) {
		const auto& m = p.route.bands[j].mouth;
		const auto q = .90 * t.wet->tail( m ).areaM2;
		near( t.withdraw( m, q, 0., 903 ), q, 2.e-12, "controlled canal recession" );
	}
	for ( int i = 0; i < 240; ++i ) {
		t.advance( p );
		near( p.deep.volumeM3, downstream, 0., "upper receiver borrowed lower support" );
	}
	check( p.side.volumeM3 > upper, "upper grant not restored" );
	check( !t.mains.plant( p.id )->underway().parcels.empty() &&
			   t.mains.plant( p.id )->underway().parcels.front().stopped,
		   "missing blocked lower charge" );
	near( t.withdraw( p.route.deep, .15, 0., 904 ), .15, 2.e-12, "controlled shaft recession" );
	const double previous = t.paid.lower().workJ;
	t.advance( p );
	near( t.paid.lower().workJ, previous, 0., "wrong pressure funded held discharge" );
	check( p.deep.volumeM3 > downstream && p.held > 0, "lower reopening remains suspended" );
	for ( int i = 0; i < 119; ++i )
		t.advance( p );
	t.publish();
	same( t.paid.lower().received, p.deep.parcel );
	same( t.paid.upper().received, p.side.parcel );
	std::printf( "Two routes %d overlapping intervals, %zu upper faces, aperture moved %.9g s. "
				 "Hinge %.9g to %.9g, after separate restorations %.12g / %.12g m3. "
				 "Verified %d intervals, age %.12g s, residual %.12g kg\n",
				 overlap, p.route.count, changed, angle.angleRad, afterBlock.angleRad,
				 p.deep.volumeM3 - downstream, p.side.volumeM3 - upper, t.step,
				 t.mains.gauge( p.id ).meanAgeSeconds, t.mains.inventory().errorKg() );
}

void continuity() {
	Trial t;
	Profile a{ 2, 0 }, b{ 7, -2 };
	fringe( t, a, true );
	t.travel( a, a.home() );
	check( t.mains.pose( a.id ).valid && t.open( a.id ), "missing local chamber" );
	a.start = t.now();
	t.mains.service( a.id, { 1., 1., 1. } );
	for ( int i = 0; i < 1800; ++i ) {
		t.incoming( a, .00026 );
		t.advance( a );
	}
	auto& drop = *t.mains.plant( a.id );
	check( drop.underway().movingKg() > 0. && !a.n, "expected a prepaid flight" );
	const auto before = t.now();
	const auto oldFlight = drop.underway().movingKg();
	fringe( t, a, false );
	for ( int i = 0; i < 240; ++i )
		t.advance( a );
	check( a.deep.volumeM3 > 0. && !a.side.volumeM3, "active paid jet was stopped by absent grate" );
	near( drop.seconds(), t.now(), 0., "resident outlet clock froze" );
	std::printf( "Live beyond sheet %.6f through %.6f, charged flight %.11g kg, receipts %u, deep %.11g m3\n",
				 before, t.now(), oldFlight, a.n, a.deep.volumeM3 );
	// Leave both charts. Operate a second station on a signed page.
	const auto firstOut = t.now();
	const auto countA = a.n;
	const auto oldA = drop.heldKg();
	const auto ageA = t.mains.gauge( a.id ).meanAgeSeconds;
	const auto headA = drop.street().headM();
	t.travel( b, b.home() );
	check( a.id != b.id && t.mains.pose( b.id ).valid && !t.mains.pose( a.id ).valid,
		   "station identity collision" );
	unavailable( t, a );
	b.start = t.now();
	t.mains.service( b.id, { 0., 1., 1. } );
	for ( int i = 0; i < 2640; ++i ) {
		t.incoming( b, .0006 );
		t.advance( b );
		t.account( a );
		near( drop.heldKg(), oldA, 0., "absent chart retained a ghost grant" );
		near( drop.street().headM(), headA, 0., "absent street stage changed" );
		check( a.n == countA, "external path crossed a sleeping route" );
	}
	check( b.n && !b.deep.volumeM3 && b.side.volumeM3 > 0., "missing second relief" );
	near( t.mains.gauge( a.id ).meanAgeSeconds - ageA, t.now() - firstOut, 2.e-10,
		  "stored age did not advance" );
	const auto countB = b.n;
	const auto bLoss = t.mains.plant( b.id )->totals().outfallWorkJ;
	const auto bMotion = t.mains.plant( b.id )->leaf();
	const auto recovery = t.now();
	t.travel( a, a.home() );
	unavailable( t, b );
	near( drop.seconds(), t.now(), 0., "resumption missed pending age" );
	const auto& m = a.route.deep;
	const auto support = t.wet->tail( m );
	near( t.receive( m, support.capacityM3, 774 ), support.capacityM3, 2.e-13, "blocked re-entry" );
	for ( int i = 0; i < 240; ++i ) {
		t.advance( a );
		t.account( b );
		check( a.n == countA && b.n == countB, "changed support not respected" );
	}
	check( !drop.underway().parcels.empty() && drop.underway().parcels.front().stopped,
		   "missing occupied charge at re-entry" );
	// Reconstruct interception of any last airborne arrivals before the
	// barrier pays the held column. Its previous snapshot alone excludes
	// liquid reaching the rising top during the last observed interval.
	const auto& column = drop.underway().parcels;
	const auto held = column.front().paid;
	const auto firstContact = column.front().arriveS;
	auto crossed = held;
	const auto layout = D::surveyed( a.id, a.grate.sillM );
	const long double section = static_cast<long double>( layout.bore ) * layout.bore;
	size_t joined = 0;
	for ( size_t j = 1; j < column.size(); ++j ) {
		const auto& jet = column[j];
		check( !jet.stopped && jet.gravity == g && jet.fromM == 0. && jet.fromMps == 0.,
			   "unexpected shaft forcing" );
		const long double front = layout.toe + static_cast<long double>( crossed.volumeM3 ) / section;
		const long double elapsed = static_cast<long double>( t.now() ) - jet.epochS;
		const long double fall = static_cast<long double>( layout.lip ) - front;
		check( fall > 0. && front >= t.wet->tail( m, a.route.originZM ).levelM, "stopped front not exposed" );
		if ( elapsed < 0. || .5L * static_cast<long double>( g ) * elapsed * elapsed < fall )
			break;
		D::Totals::count( crossed, jet.paid );
		++joined;
	}
	check( joined && crossed.volumeM3 > held.volumeM3 && crossed.volumeM3 < .15,
		   "missing end-of-interval interception" );
	near( t.withdraw( m, .15, 0., 775 ), .15, 1.e-12, "reopening capacity" );
	const auto old = a.deep;
	const auto work = a.work;
	t.advance( a );
	check( a.held && a.n == countA + 1, "retained material not delivered on opening" );
	near( a.work, work, 0., "impact credit from stopped cohort" );
	near( a.deep.volumeM3 - old.volumeM3, crossed.volumeM3, 1.e-11, "held lower admission" );
	auto predicted = old.parcel;
	predicted += crossed.parcel;
	same( a.deep.parcel, predicted );
	near( a.lastContact, firstContact, 0., "first arrest age changed on reopening" );
	std::printf( "Opening at %.9g, held %.15g, %zu joins, geometric %.15g, paid %.15g m3\n",
				 t.now() - 1. / SimulationHz, held.volumeM3, joined, crossed.volumeM3,
				 a.deep.volumeM3 - old.volumeM3 );
	check( a.lastContact >= recovery && a.lastContact <= t.now(), "contact generated while away" );
	const auto release = t.now();
	const auto stoppedCharge = a.deep.volumeM3 - old.volumeM3;
	const auto stopEvent = a.lastContact;
	for ( int i = 0; i < 119; ++i ) {
		t.advance( a );
		t.account( b );
	}
	const auto& second = *t.mains.plant( b.id );
	near( second.leaf().radians, bMotion.radians, 0., "absent leaf angle" );
	near( second.leaf().speed, bMotion.speed, 0., "absent leaf rate" );
	near( second.totals().outfallWorkJ, bLoss, 0., "absent relief work" );
	// A true restoration on the upper station with a higher water
	// level at every receiving face. The prior pose cannot pay twice.
	t.travel( b, b.home() );
	for ( size_t i = 0; i < b.route.count; ++i ) {
		const auto& out = b.route.bands[i].mouth;
		const auto q = t.wet->tail( out ).capacityM3;
		near( t.receive( out, q, 776 ), q, 2.e-12, "upper pressure block" );
	}
	const auto back = b.route.pressure( *t.wet ).mean();
	for ( int i = 0; i < 240; ++i ) {
		t.advance( b );
		t.account( a );
		check( b.n == countB, "upper route overpaid on restore" );
	}
	near( t.mains.pose( b.id ).tailCm, back * 100., 1.e-5, "upper restored head" );
	for ( size_t i = 0; i < b.route.count; ++i ) {
		const auto& out = b.route.bands[i].mouth;
		const auto q = t.wet->tail( out ).areaM2 * .9;
		near( t.withdraw( out, q, 0., 777 ), q, 1.e-12, "upper pressure recession" );
	}
	for ( int i = 0; i < 240; ++i ) {
		t.advance( b );
		t.account( a );
	}
	check( b.n > countB && b.latest > release, "real outfall did not return" );
	t.publish();
	same( t.paid.lower().received, a.deep.parcel );
	same( t.paid.upper().received, b.side.parcel );
	near( t.paid.lower().workJ, a.work, 2.e-7, "deep payment count" );
	near( t.paid.upper().workJ, b.work, 2.e-7, "outlet payment count" );
	std::printf(
		"Station A out %.6f to %.6f, contact %.12f, delivered %.12g m3 by %.12g, "
		"station B prior %u current %u. Paid %.12g kg / %.12g kg, residual %.9g kg over %d intervals\n",
		firstOut, recovery, stopEvent, stoppedCharge, release, countB, b.n, a.deep.parcel.quantity.massKg,
		b.side.parcel.quantity.massKg, t.mains.inventory().errorKg(), t.step );
}
} // namespace
int main() {
	std::setvbuf( stdout, nullptr, _IONBF, 0 );
	{
		Trial t;
		Profile p{ 7, -2 };
		t.travel( p, p.home() );
		check( t.open( p.id ) && bool( p.route ), "missing reference station" );
		pause( t, p, 0., false, true );
		pause( t, p, 0., true, false );
		pause( t, p, 0., true, true );
		pause( t, p, 1.95, true, true );
		t.publish();
	}
	continuity();
	simultaneous();
}
