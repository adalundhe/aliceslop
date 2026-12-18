#include "Game/City/City.hpp"
#include "Game/Physics/StreetFilm.hpp"
#include <cstdio>
#include <string_view>
#include <stdexcept>

namespace {
using namespace orra;
using namespace orra::physics;
void check( bool ok, const char* message ) {
	if ( !ok )
		throw std::runtime_error( message );
}
void near( double a, double b, double abs, const char* m ) {
	if ( !( std::abs( a - b ) <= abs ) ) {
		std::fprintf( stderr, "%s got %.12g vs %.12g\n", m, a, b );
		throw std::logic_error( m );
	}
}
namespace dr = drainage;
namespace l = liquids;
struct BasinFixture {
	using Matter = City::Matter;
	using Source = City::Source;
	City::Parcel parcel{};
	City::Boundary slab{};
	std::array<City::Outlet, 2> drains{};
	V3 centre{};
	bool closed{};
	explicit BasinFixture( int sign ) : centre{ sign * 1400.f, sign * 400.f, 0 } {
		slab.centre = centre - V3{ 0, 0, 10 };
		slab.half = V3{ 300, 300, 10 };
		slab.streetReceiver = true;
		slab.matter = Matter::Stone;
		for ( unsigned i = 0; i < 2; ++i ) {
			auto& slot = drains[i];
			slot.centre = centre + V3{ i ? 162.f : -162.f, sign * 11.f + 11.f, .72f };
			slot.source = Source::Drain;
			slot.id = 100 + i;
			slot.radiusCm = 2;
			slot.inlet = { &resources::StreetGrate::TwinBank, { 0, -11 }, { 1, 0 } };
		}
	}
	std::span<const City::Parcel> parcels() const { return { &parcel, 1 }; }
	std::span<const City::Outlet> outlets( const City::Parcel& ) const {
		return { drains.data(), closed ? 0u : 2u };
	}
	template <class F> void forEachBoundary( StaticTile cell, const F& f ) const {
		if ( simd_all( simd_abs( cell.lowCm() + 50.f - centre.xy ) < 370.f ) )
			f( parcel, 0u, slab );
	}
};
struct Cover {
	V3 origin{}, centre{};
	bool wall{};
	float exit{};
	bool blocked( V3 p ) const {
		auto a = p + origin - centre;
		return wall || ( exit > 0 && a.x >= 0 && a.x < exit );
	}
};
struct Gullies {
	double ledger[2]{};
	l::Charge received{};
	bool closed = false;
	dr::Stage stage( uint32_t id ) const {
		check( id == 100 || id == 101, "Wrong gully" );
		return { -1., closed ? 0. : 1., 0., {} };
	}
	void receive( uint32_t id, double m3, const l::Charge& q ) {
		check( id >= 100 && id < 102 && m3 > 0 && q.massKg > 0 && !closed, "Spurious drain flow" );
		ledger[id - 100] += m3;
		received += q;
	}
};
struct Cycle {
	bool reverse = false;
	template <class F> void operator()( size_t n, F f ) const {
		for ( size_t j = 0; j < n; ++j )
			f( reverse ? n - 1 - j : j );
	}
};
StreetFilm fresh() {
	return StreetFilm( &resources::StreetFlow::Setts, l::Placement{ resources::LiquidFill::Temperate } );
}
void mass( const StreetFilm& film, const Gullies& drain ) {
	auto b = film.balance();
	auto inv = film.inventory();
	auto e = inv.residual();
	near( b.errorM3(), 0, 2.e-11, "Missing surface volume" );
	near( drain.ledger[0] + drain.ledger[1], b.drainedM3, 1.e-9, "Drain and surface disagree" );
	near( inv.drained.massKg, drain.received.massKg, 1.e-8, "Liquid charge crossed twice" );
	near( e.massKg, 0, 1.e-8, "Unaccounted mass" );
	near( e.saltKg, 0, 1.e-9, "Unaccounted dissolved mass" );
	near( e.enthalpyJ, 0, 1.e-3, "Unaccounted heat" );
	const auto& intake = film.drainageBalance();
	near( intake.toSumpM3, b.drainedM3, 1.e-10, "Hydraulic and surface discharges disagree" );
	check( intake.overlandM3() >= -1.e-11, "Overdraft in surface discharge" );
	auto m = film.transport();
	near( m.errKg(), 0, 1.e-9, "Missing sediment mass" );
	near( m.errM3(), 0, 1.e-12, "Missing air volume" );
	near( m.errJ(), 0, 1.e-8, "Unbalanced impact energy" );
}
void weatherStep( StreetFilm& film, Gullies& g, double rate, bool reverse = false, float wind = 1,
				  int steps = StreetFilm::intervals ) {
	weather::Exposure e;
	e.airC = 18;
	e.rain = std::clamp( float( rate / FOrraPrecipitation::Profile.data.peakMmPerHour ), 0.f, 1.f );
	e.relativeHumidity = .74f;
	e.windMps = { wind, 0, 0 };
	field::Column c;
	c.condition( { e.windMps, { 0, 0, -9.80665f }, e.rain, 0, 0, e.airC, e.relativeHumidity, .5f } );
	film.setWeather( e, { 0, 0, -9.80665f }, 291.15, surface_flux::Rain{ rate }, &c );
	for ( int i = 0; i < steps; i++ )
		film.step( Cycle{ reverse }, g );
}

namespace sf = orra::physics::street_film;
struct Traces {
	unsigned count{}, preceding{};
	std::array<unsigned, StreetFilm::intervals> currentTimes{}, priorTimes{};
	double gravityJ{};
};
Traces readStrikes( const StreetFilm& sheet, int side ) {
	constexpr int w = sf::width(), cells = w * w;
	auto stamp = sheet.digest();
	std::vector<V4> packet( sheet.words() ), translated( sheet.words() );
	constexpr V3 shift = { -250, 500, 7 };
	check( sheet.pack( packet ) == packet.size() && sheet.pack( translated, shift ) == packet.size(),
		   "short packet" );
	check( sheet.digest() == stamp, "drawing spent the motion" );
	const auto directory = packet[cells + 1];
	check( directory.w == sf::surveyTag() && -directory.y == float( packet.size() - 1 ),
		   "bad extended pavement" );
	Traces t;
	int next = int( directory.z );
	for ( int k = 0; k < cells; ++k ) {
		auto page = packet[cells + 2 + k];
		if ( page.y == 0 )
			continue;
		check( int( page.y ) == side, "resolution mismatch" );
		int first = sf::wakeOffset( int( directory.z ), side, int( page.x ) );
		check( first == next && first + sf::wakeCount( side ) <= int( packet.size() - 1 ),
			   "noncontiguous locations" );
		next += sf::wakeCount( side );
		for ( int q = 0; q < side * side; ++q ) {
			const float packed = packet[first + 1 + q / 4][q % 4];
			const float older = packet[first + 1 + sf::siteWords( side ) + q / 4][q % 4];
			if ( older != 0.f ) {
				++t.preceding;
				check( sf::pulse( older ).amplitudeMm > 0.f, "invalid preceding pulse" );
			}
			const auto offset = 1 + sf::rimOffset( int( directory.z ), side, int( page.x ) ) + q / 4;
			const auto codes = sf::rimContents( packet[offset][q % 4] );
			unsigned recent = ( codes >> 24 ) & 7u, previous = ( codes >> 27 ) & 7u;
			if ( packed != 0 )
				++t.currentTimes[recent];
			else
				check( !recent, "Orphaned pulse time" );
			if ( older != 0 )
				++t.priorTimes[previous];
			else
				check( !previous, "Orphaned earlier time" );
			const auto sample = sf::pulse( packed );
			if ( !( sample.amplitudeMm > 0.f ) ) {
				check( packed == 0.f, "orphan impact" );
				continue;
			}
			auto home = ( V2{ float( q % side ), float( q / side ) } + sample.offset ) / float( side );
			check( int( home.x * side ) + side * int( home.y * side ) == q, "wrong site" );
			auto from = packet[0].xy + ( V2{ float( k % w ), float( k / w ) } + home ) * sf::spacingCm();
			auto p = simd_make_float3( from, packet[0].z );
			auto own = sf::rainFootprint( packet.data(), p );
			sf::StrikeField field{};
			auto top = sf::placedSurface<true>( packet.data(), p, field );
			auto old = sf::rainFootprint( packet.data(), p, true );
			check( top.valid && field.own.recent == packed && field.own.preceding == older &&
					   old.amplitudeMm == sf::pulse( older ).amplitudeMm,
				   "ring history at moving site" );
			check( field.pitchMm == 500.f / side, "incorrect reach" );
			near( field.own.recentAgeSeconds, double( recent ) / SimulationHz, 3.e-9,
				  "Phase of current arrival changed" );
			near( field.own.precedingAgeSeconds, double( previous ) / SimulationHz, 3.e-9,
				  "Phase of prior arrival changed" );
			auto moved = sf::rainFootprint( translated.data(), p + shift );
			check( own.amplitudeMm == sample.amplitudeMm && moved.amplitudeMm == sample.amplitudeMm &&
					   own.scaleMm == sample.scaleMm && sample.scaleMm > 0.f &&
					   own.originDepthMm == sample.depthMm && own.reachMm == 500.f / side &&
					   simd_length( own.fromMm ) < .01f && simd_length( moved.fromMm ) < .01f,
				   "impact escaped moving origin" );
			auto wet = sheet.sample( p );
			check( wet.valid && wet.depthCm > 0.f && wet.skyFraction > 0, "dry or sheltered hit" );
			check( own.amplitudeMm <= .25001f * std::min( own.scaleMm, own.originDepthMm ),
				   "excessive amplitude" );
			check( sf::rainFootprint( packet.data(), p + V3{ 0, 0, 7 } ).amplitudeMm == 0.f,
				   "second floor leak" );
			packet[cells + 1].y = 0.f;
			check( sf::rainFootprint( packet.data(), p ).amplitudeMm == 0.f, "legacy page read trailer" );
			packet[cells + 1].y = directory.y;
			packet[cells + 2 + k].x = directory.z + 2;
			check( sf::rainFootprint( packet.data(), p ).amplitudeMm == 0.f, "bad page read trailer" );
			packet[cells + 2 + k] = page;
			// Lower bound for work charged to a gravity-capillary disk.
			// Omits the positive capillary term and uses 990 kg/m³.
			const double a = .001 * sample.amplitudeMm, dx = .25 / side;
			t.gravityJ += .5 * 990. * 9.80665 * a * a * std::numbers::pi * dx * dx;
			++t.count;
		}
	}
	check( next == sf::rimOffset( int( directory.z ), side, 2 * cells + 1 ), "gap after impacts" );
	for ( int i = 0; i < cells; ++i ) {
		const auto page = packet[cells + 2 + i];
		if ( !( page.y > 0 ) )
			continue;
		check( next == sf::rimOffset( int( directory.z ), side, int( page.x ) ), "alias in crest records" );
		for ( int j = 0; j < side * side; ++j ) {
			const auto word = packet[1 + next + j / 4][j % 4];
			const auto contents = sf::rimContents( word );
			check( contents < 0x40000000u && sf::rimLane( contents ) == word, "bad crest bits" );
			for ( unsigned axis = 0; axis < 2; ++axis ) {
				const auto code = ( contents >> ( 12u * axis ) ) & 4095u;
				check( code <= sf::sillCode( 3.f ) || code == sf::closedSill(), "invalid signed sill" );
				const int neighbour = i + ( axis ? w : 1 );
				if ( ( axis ? ( j / side + 1 == side ) : ( j % side + 1 == side ) ) &&
					 ( neighbour >= cells || ( !axis && i % w + 1 == w ) ||
					   !( packet[cells + 2 + neighbour].y > 0 ) ) )
					check( code == sf::closedSill(), "edge over unloaded material" );
			}
		}
		next += sf::rimWords( side );
	}
	const int base = int( directory.z ), sites = sf::siteCount( base, side );
	check( next == sf::poreStart( base, side ), "unused crest storage" );
	float prior = float( sf::poreFirst( base, side ) );
	for ( int k = 0; k <= sites; ++k ) {
		const float now = sf::poreBound( packet.data(), k, base, side );
		check( ( !k ? now == prior : now > prior ) && now <= float( packet.size() - 1 ) && floor( now ) == now,
			   "unowned pore contact" );
		prior = now;
	}
	check( prior == float( packet.size() - 1 ), "unused pore records" );
	return t;
}
void impacts( int sign, int n ) {
	BasinFixture street( sign );
	street.closed = true;
	Cover cover{ {}, street.centre, false, 6.25f };
	auto film = fresh();
	Gullies g;
	film.setPavedDomain( street, cover, {}, 0, Cycle{}, n );
	check( !readStrikes( film, n ).count, "cold start showed rain" );
	constexpr double k = 291.15, pa = 101325., volume = .00014;
	auto water = l::charge( l::fresh, k, pa, volume * l::evaluate( l::fresh, k, pa ).densityKgM3 );
	for ( int j = -3; j <= 3; ++j )
		for ( int i = -5; i <= 5; ++i ) {
			auto at = street.centre + V3{ float( i * 15 + 3 ), float( j * 14 + 11 ), 0 };
			check( film.deposit( at, volume, {}, water ), "metered source refused" );
		}
	check( !readStrikes( film, n ).count, "deposit painted a drop" );
	if ( n == 8 ) {
		// Move only the time of the water, holding dose and velocity fixed.
		// The other seven steps have no paid normal work.
		for ( int tick = 0; tick < StreetFilm::intervals; ++tick ) {
			auto interval = film;
			Gullies drains;
			for ( int j = 0; j < StreetFilm::intervals; ++j )
				weatherStep( interval, drains, j == tick ? 25.2 : 0., false, 1, 1 );
			const auto current = readStrikes( interval, n );
			check( current.count > 0 && current.currentTimes[StreetFilm::intervals - 1 - tick] == current.count,
				   "An arrival landed in a dry tick" );
			auto moved = interval;
			auto shifted = cover;
			shifted.origin = V3{ 100, -100, 0 };
			moved.setPavedDomain( street, shifted, shifted.origin, 0, Cycle{}, n );
			check( readStrikes( moved, n ).currentTimes == current.currentTimes, "Rebase lost arrival times" );
			weatherStep( interval, drains, 0. );
			const auto old = readStrikes( interval, n );
			check( !old.count && old.priorTimes == current.currentTimes, "Aging changed the impulse schedule" );
			weatherStep( interval, drains, 0. );
			check( !readStrikes( interval, n ).preceding, "Expired impact survived" );
		}

		// Flushing in the middle of a lap must age the newly measured
		// pulse by elapsed steps only and drop any incompatible history.
		for ( int t : { 0, 1, 2 } ) {
			auto part = film;
			Gullies outlets;
			weatherStep( part, outlets, 25.2 );
			check( readStrikes( part, n ).count > 0, "Missing pre-roll impacts" );
			for ( int i = 0; i < 3; ++i )
				weatherStep( part, outlets, i == t ? 25.2 : 0., false, 1, 1 );
			part.flush( outlets );
			const auto partial = readStrikes( part, n );
			check( partial.count > 0 && partial.currentTimes[2 - t] == partial.count && !partial.preceding,
				   "Partial release borrowed a dry tick or an old pulse" );
			weatherStep( part, outlets, 0. );
			const auto later = readStrikes( part, n );
			check( !later.count && later.priorTimes == partial.currentTimes,
				   "Full lap changed a partial release" );
		}
	}
	auto reversed = film;
	unsigned total = 0, last = 0;
	Gullies other;
	for ( int step = 0; step < 12; ++step ) {
		const double before = film.transport().crestEnergy;
		weatherStep( film, g, 50 );
		weatherStep( reversed, other, 50, true );
		auto t = readStrikes( film, n ), r = readStrikes( reversed, n );
		check( t.preceding == last && r.preceding == last, "wrong follow-through" );
		last = t.count;
		check( t.count == r.count && t.gravityJ == r.gravityJ && t.currentTimes == r.currentTimes &&
				   t.priorTimes == r.priorTimes,
			   "rain traces depend on traversal" );
		const double available = film.transport().crestEnergy - before;
		check( t.gravityJ <= available * 1.000001 + 1.e-12, "excess reflected work" );
		check( film.ageSeconds() == 0.f, "hydraulic clock drift" );
		total += t.count;
		mass( film, g );
	}
	check( total > 0, "no resolved impact under rain" );
	near( film.surfaceGravityMps2(), 9.80665, 2.e-6, "wrong impact acceleration" );
	weatherStep( film, g, 0 );
	const auto tail = readStrikes( film, n );
	check( !tail.count && tail.preceding == last, "ended impacts replayed or cut short" );
	film.step( Cycle{}, g );
	near( film.ageSeconds(), 1. / SimulationHz, 1.e-8, "wrong substep phase" );
	weather::Exposure e;
	e.airC = 18;
	e.relativeHumidity = .74f;
	film.setWeather( e, { 0, 0, -3.21f }, 291.15, surface_flux::Rain{ 0 } );
	for ( int i = 1; i < StreetFilm::intervals; ++i )
		film.step( Cycle{}, g );
	const double mean = ( 9.80665 + 3.21 * ( StreetFilm::intervals - 1 ) ) / StreetFilm::intervals;
	auto finished = readStrikes( film, n );
	check( !finished.count && !finished.preceding, "expired impact still present" );
	near( film.surfaceGravityMps2(), mean, 2.e-6, "late force replaced interval average" );
	printf( "Catchment %d n%d %u addressed impacts, %.8g J delivered\n", sign, n, total,
			film.transport().crestEnergy );
}

void observed( int sign ) {
	BasinFixture street( sign );
	street.closed = true;
	Cover cover{ {}, street.centre, false, 6.25f };
	auto film = fresh();
	Gullies empty;
	film.setPavedDomain( street, cover, {}, 0, Cycle{}, 8 );
	auto footprint = film.balance().exposedM2;
	for ( int n : { 2, 4, 6 } ) {
		auto broad = fresh();
		broad.setPavedDomain( street, cover, {}, 0, Cycle{}, n );
		near( broad.balance().exposedM2, footprint, 1.e-10, "Changing the flow mesh changed the actual roof" );
		auto at = broad.sample( street.centre + V3{ 3.f, 18.f, 0.f } );
		near( at.skyFraction, 1. - n / 8., 1.e-8, "Thin roof lost at receiver" );
		weatherStep( broad, empty, 50 );
		near( broad.balance().incidentM3,
			  footprint * .05 * ( StreetFilm::intervals / double( SimulationHz ) ) / 3600., 1.e-11,
			  "Wrong footprint in source" );
		mass( broad, empty );
	}
	near( footprint, 36. - 6. * .0625, 1.e-10, "Narrow roof disappeared at contact" );
	V3 a = street.centre + V3{ 3.f, 18.f, 0 };
	auto b = a + V3{ 6.25, 0, 0 };
	check( film.sample( a ).valid && film.sample( b ).valid && film.sample( a ).skyFraction == 0 &&
			   film.sample( b ).skyFraction == 1,
		   "Mask is coarser than the moving surface" );
	auto twin = film;
	Gullies test;
	for ( int j = 0; j < 20; j++ ) {
		weatherStep( film, empty, 50 );
		weatherStep( twin, test, 50, true );
		check( film.digest() == twin.digest(), "Signed row order changed response" );
	}
	const double supplied = film.balance().incidentM3;
	near( supplied, footprint * 20 * StreetFilm::intervals * 50.e-3 / ( SimulationHz * 3600. ), 2.e-10,
		  "Measured wet area" );
	check( !film.balance().drainedM3 && film.transport().rainEnergy > 0, "Influx gate or surface work wrong" );
	mass( film, empty );
	mass( twin, test );
	const auto v = film.balance();
	const auto original = film.transport();
	cover.origin = { sign * 200.f, -100.f, 0 };
	film.setPavedDomain( street, cover, cover.origin, 0, Cycle{}, 8 );
	mass( film, empty );
	near( film.balance().storedM3, v.storedM3, 2.e-11, "Origin change added water" );
	near( film.transport().detached, original.detached, 1.e-10, "Origin change reinitialised solids" );
	near( film.transport().gasLeft, original.gasLeft, 1.e-12, "Origin change removed gas" );
	const auto z = film.sample( a - cover.origin );
	check( z.valid && z.skyFraction == 0, "Roof changed on rebase" );
	cover.origin = { sign * 10000.f, 0, 0 };
	film.setPavedDomain( street, cover, cover.origin, 0, Cycle{}, 8 );
	const auto left = film.transport();
	mass( film, empty );
	near( film.balance().storedM3, 0, 1.e-11, "Nonresident water retained" );
	near( left.departedKg, original.suspended + original.settled, 1.e-9, "Unloaded grit lost its identity" );
	near( left.gasDepartedM3, original.gasLeft, 1.e-11, "Unloaded gas not acknowledged" );
}
struct Stats {
	double rain{}, depth{}, gas{}, toDrain{}, solid{}, storage{};
};
Stats storm( int sign, double rate, int order, bool blocked ) {
	BasinFixture street( sign );
	Cover cover{ {}, street.centre, blocked, 0 };
	auto film = fresh();
	film.setPavedDomain( street, cover, {}, 0, Cycle{}, order );
	Gullies g;
	check( film.intakes().size() == 2, "Gullies missing" );
	double residual = 0;
	constexpr int seconds = 6;
	for ( int j = 0; j < seconds * ( SimulationHz / StreetFilm::intervals ); ++j ) {
		weatherStep( film, g, rate, false, j % 2 ? -1.f : 1.f );
		if ( ( j + 1 ) % 15 == 0 )
			mass( film, g );
	}
	auto full = film.balance();
	auto work = film.transport();
	double gone = g.ledger[0] + g.ledger[1];
	near( full.incidentM3, ( blocked ? 0. : 36. ) * seconds * rate * 1.e-3 / 3600., 2.e-9, "Storm volume" );
	if ( blocked || !rate ) {
		check( !gone && !full.storedM3 && !work.rainEnergy && !work.gasLeft && !work.detached,
			   "Dry control acquired stock" );
	} else
		check( g.ledger[0] > 0 && g.ledger[1] > 0 && full.storedM3 > 0 && work.rainEnergy > 0,
			   "Drainage or storage missing" );
	for ( int j = 0; j < 45; j++ )
		weatherStep( film, g, 0, false, 0 );
	auto end = film.balance();
	auto later = film.transport();
	mass( film, g );
	residual = std::abs( later.errKg() );
	near( end.incidentM3, full.incidentM3, 1.e-13, "Rain persisted" );
	near( work.rainEnergy, later.rainEnergy, 1.e-10, "Extra impact after shutoff" );
	check( end.storedM3 <= full.storedM3 + 2.e-8 && later.gasLeft <= work.gasLeft + 1.e-15,
		   "Water or foam created during recession" );
	printf( "Sign %d, n%d %g mm/h, shadow %d, supply %.7g L, held+mobile %.7g -> %.7g L, gullies %.7g/%.7g mL, "
			"air %.6g -> %.6g mL, soil %.6g mg, residual %.6g kg\n",
			sign, order, rate, blocked, 1000. * full.incidentM3, 1000. * full.storedM3, 1000. * end.storedM3,
			g.ledger[0] * 1.e6, g.ledger[1] * 1.e6, work.gasLeft * 1.e6, later.gasLeft * 1.e6,
			later.detached * 1.e6, residual );
	fflush( stdout );
	return { full.incidentM3, full.mobileM3, work.gasLeft, gone, later.detached, full.storedM3 };
}
// A common storm depth, shallow enough for pavement retention to dominate.
// The intermittent case receives the same time-integrated wetting as the
// steady one. Separate direct falls into a slot from overland discharge.
struct Delivery {
	double peak{}, first{ -1 }, pore{}, coat{}, mobile{}, infiltration{}, vapor{}, drain{}, direct{},
		residual{};
};
Delivery light( int sign, int order, int every, int length, bool sealed = false ) {
	BasinFixture street( sign );
	Cover cover{ {}, street.centre, false, 0 };
	auto film = fresh();
	film.setPavedDomain( street, cover, {}, 0, Cycle{}, order );
	Gullies g;
	g.closed = sealed;
	constexpr int hz = SimulationHz / StreetFilm::intervals;
	static_assert( hz * StreetFilm::intervals == SimulationHz );
	const double rate = 120. / length;
	Delivery result;
	for ( int i = 0; i < 80 * hz; ++i ) {
		const bool on = every == 1 ? i < length * hz : ( i / hz ) % every == 0;
		weatherStep( film, g, on ? rate : 0., false, 0 );
		if ( ( i + 1 ) % hz == 0 ) {
			mass( film, g );
			const auto b = film.balance();
			check( b.poreM3 >= 0 && b.surfaceCoatM3() >= -1.e-11 &&
					   film.drainageBalance().overlandM3() >= -1.e-11,
				   "Overlapping water stores" );
			if ( b.mobileM3 > 1.e-12 && result.first < 0 )
				result.first = ( i + 1 ) / hz;
			result.peak = std::max( result.peak, b.mobileM3 );
		}
	}
	auto b = film.balance();
	near( b.incidentM3, .0012, 2.e-9, "Equal storm depth" );
	if ( sealed )
		check( g.ledger[0] == 0 && g.ledger[1] == 0 && b.drainedM3 == 0, "Blocked drain removed water" );
	else
		check( film.drainageBalance().throughM3 > 0, "No direct precipitation in open slots" );
	result.pore = b.poreM3;
	result.coat = b.surfaceCoatM3();
	result.mobile = b.mobileM3;
	result.infiltration = b.infiltratedM3;
	result.vapor = b.evaporatedM3;
	result.drain = film.drainageBalance().overlandM3();
	result.direct = film.drainageBalance().throughM3;
	result.residual = b.errorM3();
	printf( "site=%d n=%d closed=%d rate_mm_h=%g period=%d duration_s=%d total_s=80 incident_mL=%.9g "
			"first_s=%g peak_mL=%.9g pore_mL=%.9g coat_mL=%.9g mobile_mL=%.9g bottom_mL=%.9g vapor_mL=%.9g "
			"surfaceDrain_mL=%.9g slot_mL=%.9g volumeChange_mL=%.9g residual_mL=%.9g\n",
			sign, order, int( sealed ), rate, every, length, b.incidentM3 * 1.e6, result.first,
			result.peak * 1.e6, result.pore * 1.e6, result.coat * 1.e6, result.mobile * 1.e6,
			result.infiltration * 1.e6, result.vapor * 1.e6, result.drain * 1.e6, result.direct * 1.e6,
			b.changeM3 * 1.e6, result.residual * 1.e6 );
	fflush( stdout );
	return result;
}
void mist( int sign, int order ) {
	auto steady = light( sign, order, 1, 80 ), shower = light( sign, order, 1, 20 );
	auto pulses = light( sign, order, 4, 20 );
	check( steady.pore + steady.coat > 0 && shower.pore + shower.coat > 0, "No shallow retention" );
	check( std::abs( steady.pore - shower.pore ) + std::abs( steady.coat - shower.coat ) > 1.e-10,
		   "No rate sensitivity" );
	check( std::abs( shower.pore - pulses.pore ) + std::abs( shower.coat - pulses.coat ) > 1.e-10,
		   "No delivery history" );
	light( sign, order, 1, 20, true );
}
} // namespace
int main( int argc, char** argv ) {
	if ( argc > 1 ) {
		check( argc >= 3 && argc <= 4 && std::string_view( argv[1] ) == "--mist",
			   "Expected --mist positive|negative [fine]" );
		auto site = std::string_view( argv[2] );
		check( site == "positive" || site == "negative", "Missing orientation" );
		check( argc == 3 || std::string_view( argv[3] ) == "fine", "Invalid resolution" );
		mist( site == "positive" ? 1 : -1, argc == 4 ? 8 : 4 );
		return 0;
	}
	for ( int sign : { -1, 1 } ) {
		for ( int d : { 2, 4, 6, 8 } )
			impacts( sign, d );
		observed( sign );
		for ( int n : { 4, 8 } ) {
			auto a = storm( sign, 30, n, false ), b = storm( sign, 50, n, false ),
				 c = storm( sign, 80, n, false );
			check( a.storage < b.storage && b.storage < c.storage && a.toDrain < b.toDrain &&
					   b.toDrain < c.toDrain,
				   "No response to increased rain" );
		}
	}
	storm( 1, 0, 8, false );
	storm( -1, 80, 8, true );
}
