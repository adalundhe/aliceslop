#include "Game/Physics/StreetFilm.hpp"
#include "Game/Physics/RoofFlight.hpp"
#include "Game/Physics/RoofDrip.hpp"
#include "Game/Physics/RigidQuery.hpp"
#include "Game/Physics/Shelter.hpp"
#include "Game/Physics/StreetFace.hpp"
#include "Game/Lighting/Weather/Pond.h"
#include "Resources/Generated/Factors.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <stdexcept>
namespace {
using namespace orra;
using namespace orra::physics;
namespace dr = drainage;
namespace l = liquids;
namespace rf = roof;
constexpr V3 down{ 0, 0, -9.81f };
constexpr double pa = 101325., area = street_film::area;
constexpr uint32_t port = 1427;
void check( bool ok, const char* s ) {
	if ( !ok )
		throw std::runtime_error( s );
}
void near( double x, double expected, double e, const char* s ) {
	if ( !( std::abs( x - expected ) <= e ) ) {
		std::fprintf( stderr, "%s got %.17g expected %.17g tolerance %.17g\n", s, x, expected, e );
		throw std::logic_error( s );
	}
}
void equal( l::Charge a, l::Charge b, const char* s ) {
	near( a.massKg, b.massKg, 4.e-11, s );
	near( a.saltKg, b.saltKg, 3.e-12, s );
	near( a.enthalpyJ, b.enthalpyJ, 3.e-5, s );
}
l::Charge supply( double m3, double kelvin = 293.15, const l::Profile& material = l::fresh ) {
	return l::charge( material, kelvin, pa, m3 * l::evaluate( material, kelvin, pa ).densityKgM3 );
}
struct Court {
	using Matter = City::Matter;
	using Source = City::Source;
	City::Parcel parcel{};
	City::Boundary slab{};
	City::Outlet grate{};
	bool hasDrain = true;
	V3 centre{};
	explicit Court( V3 c = V3{}, V2 axis = V2{ 1, 0 } ) : centre( c ) {
		slab.centre = c - V3{ 0, 0, 10 };
		slab.half = V3{ 300, 300, 10 };
		slab.streetReceiver = true;
		slab.matter = Matter::Stone;
		grate.centre = c + V3{ 0, 11, .72f };
		grate.source = Source::Drain;
		grate.id = port;
		grate.radiusCm = 2;
		grate.inlet = { &resources::StreetGrate::TwinBank, { 0, -11 }, axis };
	}
	std::span<const City::Parcel> parcels() const { return { &parcel, 1 }; }
	std::span<const City::Outlet> outlets( const City::Parcel& ) const {
		return { &grate, hasDrain ? 1u : 0u };
	}
	template <class Fn> void forEachBoundary( StaticTile t, const Fn& f ) const {
		if ( simd_all( simd_abs( t.lowCm() + 50.f - centre.xy ) < 370.f ) )
			f( parcel, 0u, slab );
	}
	bool blocked( V3 ) const { return false; }
	void attach( StreetFilm& w, V3 origin = V3{}, float bedCm = 0 ) const {
		w.setDomain( *this, *this, origin, 0, [&]( V2 ) {
			street::Profile d{};
			d.heightCm = bedCm;
			return d;
		} );
	}
	StreetFilm make( V3 origin = V3{}, float bedCm = 0 ) const {
		StreetFilm w( &resources::StreetFlow::Setts, l::Placement{ resources::LiquidFill::Temperate } );
		attach( w, origin, bedCm );
		weather::Exposure sky{};
		sky.airC = 20;
		sky.relativeHumidity = 1;
		w.setWeather( sky, down );
		return w;
	}
	void fill( StreetFilm& w, double left, double right, V3 force = V3{} ) const {
		for ( float x : { -25.f, 25.f } )
			for ( float y : { -25.f, 25.f } ) {
				const auto v = area * ( ( x < 0 ? left : right ) + .001 * w.source().data.baseRetentionMm );
				check( w.deposit( centre + V3{ x, y, 0 }, v, force, supply( v ) ), "Unfunded test fill" );
			}
	}
};
struct Order {
	template <class Fn> void operator()( size_t n, const Fn& run ) const {
		while ( n )
			run( --n );
	}
};
struct Sump {
	dr::Stage s{ -1., 1., 0., {} };
	double downM3{}, upM3{};
	l::Charge arrived{}, offered{};
	uint32_t n{}, reversals{}, scour{};
	bool permit{};
	dr::Stage stage( uint32_t id ) const {
		check( id == port, "Changed drain key" );
		return s;
	}
	void receive( uint32_t id, double v, const l::Charge& q ) {
		check( id == port && v != 0. && q.massKg > 0., "Missing or double signed transfer" );
		if ( v > 0. ) {
			check( v <= s.acceptM3, "Exceeded chamber capacity" );
			arrived += q;
			downM3 += v;
			++n;
		} else {
			check( !n && -v <= s.offerM3, "Reverse reused an incoming grant" );
			equal( q, s.offer.portion( -v / s.offerM3 ), "Reverse chemistry" );
			offered += q;
			upM3 -= v;
			++reversals;
		}
	}
	bool trySediment( uint32_t id, const dr::Solid& q ) {
		check( id == port && q.id, "Sediment identity" );
		++scour;
		return permit;
	}
};
void inspect( const StreetFilm& w ) {
	near( w.balance().errorM3(), 0., 1.e-12, "Storage volume" );
	equal( w.inventory().residual(), {}, "Storage composition" );
}
void step( StreetFilm& w, Sump& s ) {
	for ( int i = 0; i < StreetFilm::intervals; ++i )
		w.step( Order{}, s );
	inspect( w );
}
dr::Aperture mouth( const StreetFilm& w ) {
	check( w.intakes().size() == 1, "Missing grate" );
	return w.intakes().front();
}
dr::Cover leaf( V3 p = V3{}, float opacity = 1., uint64_t id = 9 ) {
	return { id, port, p, V3{ 1, 0, 0 }, V3{ 0, 0, 1 }, 150, 145, 150 * 145, opacity, 2 };
}
// Replacing geometry can finish a pending hydraulic interval only
// against the receiver that was armed when the interval began.
struct PartialReceiver {
	dr::Stage stage( uint32_t ) const { return {}; }
};
template <class Sink>
concept AcceptsService = requires( StreetFilm& w, Sink& sink ) {
	w.flush( sink );
	w.step( Order{}, sink );
};
static_assert( AcceptsService<Sump> && AcceptsService<dr::Direct> && !AcceptsService<PartialReceiver> );

void protectedRemount() {
	Court city;
	const dr::Solid item{ 101, 2.65e-5, 1.e-8, .0004 };
	const V3 to{ 100, -100, 0 };
	unsigned rejected = 0, scoured = 0, freeCases = 0, reversed = 0;
	double delivered = 0, blocked = 0;
	const auto refuse = [&]( StreetFilm& film, const auto& fn ) {
		const auto before = film.digest();
		try {
			fn();
		} catch ( const std::logic_error& ) {
			++rejected;
			check( before == film.digest(), "Refused destination mutated pending flow" );
			return;
		}
		throw std::runtime_error( "Unbound receiver silently accepted partial interval" );
	};
	for ( int n = 1; n < StreetFilm::intervals; ++n ) {
		auto base = city.make();
		check( base.sediment( port, item ), "Unloaded grate" );
		city.fill( base, .009, .009, V3{ 3, 0, 0 } );
		auto exposed = base;
		Sump boundary;
		for ( int i = 0; i < n; ++i ) {
			base.step( Order{}, boundary );
			exposed.step( Order{} );
		}
		check( !boundary.n && !base.inventory().drained.massKg, "Early receipt" );
		check( exposed.digest() != base.digest(), "Different pending destinations shared a digest" );
		const auto before = base.digest();
		city.attach( base );
		check( base.digest() == before, "Unchanged survey consumed a hydraulic event" );
		dr::Direct exterior;
		refuse( base, [&] { city.attach( base, to ); } );
		refuse( base, [&] { base.step( Order{} ); } );
		refuse( base, [&] { base.flush( exterior ); } );
		refuse( exposed, [&] { exposed.flush( boundary ); } );
		check( !boundary.n && !boundary.scour && !base.inventory().drained.massKg, "Refusal paid a receipt" );
		city.attach( exposed, to );
		check( exposed.inventory().drained.massKg > 0., "Declared free boundary did not flow" );
		++freeCases;
		for ( const bool sealed : { true, false } ) {
			auto copy = base;
			Sump previous;
			previous.permit = true;
			if ( sealed )
				previous.s.acceptM3 = 0.;
			copy.flush( previous );
			equal( previous.arrived, copy.inventory().drained, "Unreceipted drain transfer" );
			if ( sealed ) {
				check( !previous.n && !previous.scour, "Bypassed full receiver" );
				blocked += copy.inventory().stored.massKg;
			} else {
				check( previous.n == 1 && previous.arrived.massKg > 0., "Paid destination missing" );
				delivered += previous.arrived.massKg;
				scoured += previous.scour;
			}
			const auto saved = copy.inventory();
			const auto oldGrains = copy.drainageBalance().scouredKg;
			const auto aperture = mouth( copy ).clearM2;
			copy.flush( previous );
			city.attach( copy, to );
			equal( previous.arrived, saved.drained, "Republished an older event" );
			equal( copy.inventory().stored, saved.stored, "Shifted thermal stock" );
			near( copy.drainageBalance().scouredKg, oldGrains, 0., "Lost transported grains" );
			near( mouth( copy ).clearM2, aperture, 1.e-14, "Repopulated a spent blockage" );
			check( !copy.sediment( port, item ), "Repeated grain after remount" );
			inspect( copy );
		}
		// A reverse saline grant cannot be turned into a free outfall.
		auto wet = city.make();
		Sump reverse;
		reverse.s = { .014, 0., .0000003,
					  supply( .0000003, 282., l::fromAsset( resources::LiquidMaterial::Seawater ) ) };
		check( wet.wakeDrain( port ), "Reverse site not registered" );
		for ( int i = 0; i < n; ++i )
			wet.step( Order{}, reverse );
		refuse( wet, [&] { city.attach( wet, -to ); } );
		wet.flush( reverse );
		check( reverse.reversals == 1 && reverse.offered.saltKg > 0., "No reverse delivery" );
		city.attach( wet, -to );
		equal( wet.inventory().stored, reverse.offered, "Lost reverse chemistry at remount" );
		++reversed;
	}
	check( scoured > 0 && delivered > 0. && blocked > 0., "Dormant controls never loaded" );
	// A completed interval clears the pending charge, not the network.
	// Also cross an uncharted page before the same inlet returns.
	auto mounted = city.make();
	city.fill( mounted, .009, .009 );
	Sump sealed;
	sealed.s.acceptM3 = 0.;
	step( mounted, sealed );
	check( mounted.needsStep(), "No ongoing water on a sealed inlet" );
	refuse( mounted, [&] { mounted.step( Order{} ); } );
	auto replay = mounted;
	city.attach( mounted, to );
	refuse( mounted, [&] { mounted.step( Order{} ); } );
	city.hasDrain = false;
	city.attach( mounted, to );
	mounted.step( Order{} );
	city.hasDrain = true;
	city.attach( mounted );
	refuse( mounted, [&] { mounted.step( Order{} ); } );
	refuse( replay, [&] { replay.step( Order{} ); } );
	step( mounted, sealed );
	check( !sealed.n && !mounted.inventory().drained.massKg, "Mounted boundary silently opened" );
	// A site without a chart has no scheduled aperture receiver to lose.
	city.hasDrain = false;
	auto ordinary = city.make();
	city.fill( ordinary, .004, .003 );
	Sump sink;
	ordinary.step( Order{}, sink );
	city.attach( ordinary, to );
	check( !sink.n && !ordinary.inventory().drained.massKg, "Missing site accepted runoff" );
	inspect( ordinary );
	std::printf( "Remount guard %u refused, %u free, %u saline, %u transported loads, %.9g kg delivered, %.9g "
				 "kg retained across sealed copies\n",
				 rejected, freeCases, reversed, scoured, delivered, blocked );
}

void geometry() {
	for ( auto axis : { V2{ 1, 0 }, V2{ 0, 1 }, V2{ .6f, .8f }, V2{ -.8f, .6f } } ) {
		const V3 site{ -225, 325, 0 };
		Court c( site, axis );
		auto a = c.make( {}, -1.25 );
		const auto clear = mouth( a );
		near( clear.sillM, -.0125, 1.e-12, "Datum" );
		near( clear.areaM2, .13824, 2.e-8, "Slanted throat area" );
		near( clear.edgeM, 1.488, 8.e-8, "External edge overcounted" );
		c.grate.radiusCm = 8.f;
		auto b = c.make( V3{ -300, 300, 0 }, -1.25 );
		near( clear.areaM2, mouth( b ).areaM2, 1.e-13, "Air vent changed flow" );
		check( !a.cover( leaf( site + V3{ 0, 0, 90 } ) ), "Flying leaf blocked inlet" );
		check( a.cover( leaf( site, .5f ) ), "Partial cover rejected" );
		near( mouth( a ).clearM2, .5 * clear.areaM2, 1.e-13, "Porous screen area" );
		const auto h = a.digest();
		check( a.cover( leaf( site, .5f ) ) && h == a.digest(), "Duplicated cover" );
		check( a.cover( leaf( site, .5f, 10 ) ), "Independent cover" );
		near( mouth( a ).clearM2, .25 * clear.areaM2, 1.e-13, "Layered transmission" );
		near( mouth( a ).clearEdgeM, .25 * clear.edgeM, 1.e-13, "Layered perimeter" );
		check( a.uncover( 9 ) && !a.uncover( 9 ), "Spent a leaf twice" );
		c.attach( a, V3{ -300, 300, 0 }, -1.25 );
		near( mouth( a ).clearM2, .5 * clear.areaM2, 1.e-13, "Shift lost a screen" );
		c.hasDrain = false;
		c.attach( a, V3{ -300, 300, 0 }, -1.25 );
		check( a.intakes().empty(), "Stale discharge" );
		c.hasDrain = true;
		c.attach( a, {}, -1.25 );
		near( mouth( a ).clearM2, .5 * clear.areaM2, 1.e-13, "Return lost a screen" );
		check( a.uncover( 10 ), "Retired inventory" );
		auto small = leaf( site + V3{ 4, 11, 0 } );
		small.widthCm = 2;
		small.lengthCm = 3;
		small.areaCm2 = 4;
		check( a.cover( small ), "Leaf rejected" );
		const auto blocked = clear.areaM2 - mouth( a ).clearM2;
		check( blocked >= -1.e-12 && blocked <= .000400001, "Leaf blocked its enclosing rectangle" );
	}
	std::puts( "Grating geometry 4 axes, 0.13824 m2 throat and 1.488 m open rim" );
}
void service() {
	Court c;
	auto open = c.make();
	c.fill( open, .005, .005 );
	auto shut = open, wet = open;
	check( shut.cover( leaf() ) && wet.cover( leaf( {}, .5f ) ), "Blockage lost" );
	Sump on, off, half;
	step( open, on );
	step( shut, off );
	step( wet, half );
	check( on.n == 1 && on.downM3 > 0. && !off.n, "Ponding at closed slots" );
	near( half.downM3, .5 * on.downM3, 1.e-13, "Partial screen" );
	equal( on.arrived, open.inventory().drained, "Drain inventory" );
	check( shut.uncover( 9 ), "No release" );
	step( shut, off );
	check( off.n == 1 && off.downM3 > 0., "Released screen did not rearm" );
	auto bounded = c.make();
	c.fill( bounded, .005, .005 );
	Sump small;
	small.s.acceptM3 = 1.e-8;
	step( bounded, small );
	near( small.downM3, 1.e-8, 2.e-15, "Missed reserve" );
	auto dormant = c.make();
	Sump still;
	step( dormant, still );
	check( !dormant.needsStep() && !still.n, "Dry port polled" );
	still.s = { .014, 0., .00005, supply( .00005, 282., l::fromAsset( resources::LiquidMaterial::Seawater ) ) };
	check( dormant.wakeDrain( port ) && !dormant.wakeDrain( port + 1 ), "Unknown port" );
	step( dormant, still );
	equal( dormant.inventory().stored, still.s.offer, "Reverse dose lost" );
	check( still.reversals == 1 && !still.n && dormant.hasPavingFilm(), "No chamber overflow" );
	auto paired = c.make();
	c.fill( paired, .012, .002 );
	Sump both;
	both.s = { .007, .0004, .0004, supply( .0004, 286., l::fromAsset( resources::LiquidMaterial::Seawater ) ) };
	step( paired, both );
	check( both.reversals == 1 && both.n == 1 && both.offered.saltKg > 0. && both.arrived.saltKg == 0.,
		   "Mixed at the opening before crossing" );
	std::printf( "Gate delivered %.8g m3, paired %.8g m3 and %.8g m3 returned\n", on.downM3, both.downM3,
				 both.upM3 );
}
void sediment() {
	const dr::Solid item{ 101, 2.65e-5, 1.e-8, .0004 };
	const dr::Stream probe{ .25, .066, .003, 1., 998., .001, .014 * .014 };
	auto gentle = probe;
	gentle.speedMps = 0.;
	check( dr::entrained( item, probe, 9.81 ) && !dr::entrained( item, gentle, 9.81 ) &&
			   !dr::entrained( item, probe, 0. ),
		   "Noncohesive scour onset" );
	Court c;
	auto wet = c.make();
	check( wet.sediment( port, item ) && !wet.sediment( port, item ), "Duplicate sediment" );
	const auto first = mouth( wet );
	check( first.clearM2 < first.areaM2, "Dry loading did not occlude" );
	c.fill( wet, .009, .009, V3{ 3, 0, 0 } );
	auto reject = wet;
	Sump live, refused;
	live.permit = true;
	step( wet, live );
	step( reject, refused );
	check( live.scour == 1 && refused.scour == 1 && !reject.drainageBalance().scouredKg, "Unfunded scour" );
	near( mouth( reject ).clearM2, first.clearM2, 1.e-14, "Lost refused material" );
	near( mouth( wet ).clearM2, first.areaM2, 1.e-14, "Screen did not reopen" );
	check( !wet.sediment( port, item ), "Re-admitted a spent grant" );
	step( wet, live );
	check( live.scour == 1, "Spent suspended material twice" );
	std::printf( "Screen retained or exported %.9g kg of supplied solids\n", wet.drainageBalance().scouredKg );
}

struct Sky {
	uint64_t weatherRevision() const { return 1; }
	weather::Climate climate( V3, bool ) const {
		weather::Climate c{};
		c.airC = 20;
		c.relativeHumidity = 1;
		return c;
	}
};
struct Water {
	bool basin{};
	struct Hit {
		V3 pointCm{}, currentMps{};
		uint64_t reach{};
		float fraction{};
	};
	Hit entry( V3 a, V3 b, float r ) const {
		const float z = 50 + r;
		if ( basin && a.z >= z && b.z < z ) {
			const float u = ( a.z - z ) / ( a.z - b.z );
			return { a + ( b - a ) * u - V3{ 0, 0, r }, {}, 92, u };
		}
		return {};
	}
};
struct Panels {
	float first( V3, V3, bool ) const { return 1.f; }
};
struct Carrier {
	StreetFilm& road;
	mutable l::Charge basin{};
	mutable float seenRadius{};
	bool street( uint64_t id, V3 ) const { return id == 55; }
	bool water( V3 p, double m3, V3, const l::Charge& q, uint64_t reach, float radius ) const {
		check( m3 > 0 && radius > 0 && reach == 92 && std::abs( p.z - 50 ) < .001f, "Actual swept entry" );
		basin += q;
		seenRadius = radius;
		return true;
	}
	bool film( V3 p, double m3, V3 j, const l::Charge& q ) const { return road.deposit( p, m3, j, q ); }
	void solid( uint64_t, V3, V3, double ) const { throw std::logic_error( "Unexpected hard loss" ); }
};
void landing() {
	const rf::Lip panel{ { -25, 10, 125 },
						 { 25, 10, 125 },
						 { 0, 160, 50 },
						 { -25, 10, 145 },
						 { 50, 0, 0 },
						 { 0, 90, 170 },
						 .8f,
						 89 };
	Registry registry;
	rf::Catchments collector;
	collector.thermal( l::Placement{ resources::LiquidFill::Temperate } );
	collector.publish( registry, { &panel, 1 } );
	rf::Flights batch;
	auto launch = [&]( const rf::Release& r ) {
		check( r.ageS >= 0 && r.ageS <= SimulationTick + 1.e-7, "Stale source event" );
		rf::Release late = r;
		late.ageS += rf::periodS;
		rf::Flights rejected;
		bool caught = false;
		try {
			(void)rejected.admit( late, {} );
		} catch ( const std::invalid_argument& ) {
			caught = true;
		}
		check( caught && rejected.active().empty(), "Credited an unavailable past interval" );
		return batch.admit( r, {} );
	};
	const Sky sky;
	collector.advance( registry, sky, 0., down, launch );
	check( collector.deposit( registry, 89, .004,
							  supply( .004, 307.15, l::fromAsset( resources::LiquidMaterial::Seawater ) ) ),
		   "Receiver rejected real canopy charge" );
	// Each staggered panel issues its grant at the next 15 Hz service.
	// As in World::sources, admit it in the 120 Hz interval of release.
	for ( int n = 0; n < int( std::ceil( rf::periodS * SimulationHz ) ) && batch.active().empty(); ++n )
		collector.advance( registry, sky, 1. / SimulationHz, down, launch );
	const auto drop = collector.thermalAccount().shed;
	check( drop.massKg > 0. && drop.saltKg > 0., "No paid source release" );
	equal( batch.account().thermal.admitted, drop, "Lost source receipt" );
	const V3 offset{ -100, 200, 0 };
	batch.shift( -offset );
	auto scene = std::make_unique<RigidIndex>();
	Collider base{ 55, { Geometry::Box, { 250, 250, 20 } }, V3{ 0, 0, -20 } - offset };
	scene->build( { &base, 1 } );
	for ( bool closer : { false, true } ) {
		auto flight = batch;
		Court c;
		auto road = c.make( offset );
		Carrier receiver{ road };
		Water basin{ closer };
		const rf::Ambient air{ down, {}, 1.2f, {} };
		for ( int i = 0; i < 500 && !flight.active().empty(); ++i )
			flight.step( Order{}, air, *scene, Panels{}, basin, receiver );
		check( flight.active().empty(), "Transfer never closed" );
		equal( flight.account().thermal.residual(), {}, "Unbalanced flight" );
		if ( closer ) {
			check( receiver.seenRadius > 0.f && !road.inventory().drip.massKg, "Basin failed first passage" );
			equal( receiver.basin, drop, "Basin chemical receipt" );
		} else {
			check( !receiver.seenRadius, "Spurious hydraulic passage" );
			equal( road.inventory().drip, drop, "Shifted receiver lost charge" );
			const auto before = road.inventory().stored;
			c.attach( road );
			equal( road.inventory().stored, before, "Reattach reissued flight" );
		}
		inspect( road );
	}
	std::printf( "Rain-to-inlet paths %.9g kg and %.9g J\n", drop.massKg, drop.enthalpyJ );
}
void contactBand() {
	for ( const V2 axis : { V2{ 1, 0 }, V2{ 0, 1 }, V2{ .6f, .8f }, V2{ -.8f, .6f } } ) {
		const V3 centre{ -150, 300, 0 };
		const V3 u{ axis.x, axis.y, 0 }, v{ -axis.y, axis.x, 0 };
		Court c( centre, axis );
		auto road = c.make();
		const auto clean = mouth( road );
		auto leafAt = [&]( float along, float across, float above = 0.f ) {
			return dr::Cover{ 973,
							  port,
							  centre + u * along + v * across + V3{ 0, 0, .72f + above },
							  u,
							  V3{ 0, 0, 1 },
							  3,
							  1,
							  3,
							  1,
							  .01f };
		};
		const auto onSlot = leafAt( 0, 11 );
		check( road.cover( onSlot ), "Missing occupied slot" );
		near( clean.clearM2 - mouth( road ).clearM2, .0003, 5.e-10, "Slot projection" );
		const auto prior = road.digest();
		check( !road.cover( leafAt( 0, 22 ) ) && prior == road.digest(), "Circular near miss stole a slot" );
		check( !road.cover( leafAt( 42, 18 ) ) && prior == road.digest(), "Corner near miss stole a slot" );
		check( road.cover( leafAt( 0, 0 ) ), "Ignored physical rib" );
		near( mouth( road ).clearM2, clean.clearM2, 1.e-12, "Spine blocks a wetted slot" );
		for ( float direction : { -1.f, 1.f } ) {
			const auto lip = leafAt( 0, 11, direction * street_film::contactToleranceCm() );
			check( road.cover( lip ), "Touching screen" );
			near( clean.clearM2 - mouth( road ).clearM2, .0003, 5.e-10, "Boundary double count" );
			auto beyond = lip;
			beyond.worldCm.z = std::nextafter( lip.worldCm.z, direction * 100.f );
			const auto retained = road.digest();
			check( !road.cover( beyond ) && road.digest() == retained, "Screen beyond boundary" );
		}
		auto slope = onSlot;
		slope.lengthCm = slope.areaCm2 = 20;
		slope.major = .6f * u + V3{ 0, 0, .8f };
		slope.normal = -.8f * u + V3{ 0, 0, .6f };
		check( road.cover( slope ), "Tilted contact" );
		// A 3 cm band on each side intersects 7.5 cm of the blade.
		// A 0.6 horizontal projection leaves 4.5 square cm above a slot.
		near( clean.clearM2 - mouth( road ).clearM2, .00045, 8.e-10, "Screen counted air" );
		slope.normal = -slope.normal;
		check( road.cover( slope ), "Reversed face projection" );
		near( clean.clearM2 - mouth( road ).clearM2, .00045, 8.e-10, "Reversed face changed projection" );
		c.attach( road, V3{ -100, 300, 0 } );
		near( clean.clearM2 - mouth( road ).clearM2, .00045, 8.e-10, "Shift changed projection" );
		auto lifted = slope;
		lifted.worldCm.z += 13;
		check( !road.cover( lifted ) && road.uncover( lifted.id ), "No physical retirement" );
		near( mouth( road ).clearM2, clean.clearM2, 1.e-12, "Former leaf occludes after lift" );
	}
	std::puts( "Occupancy controls four orientations, signed tilt and air rejection" );
}
// Compare two independent streets under one unmodified atmospheric and
// flight history. No test-created water, bootstrap or post-solve depth.
struct Shower {
	bool wet = false;
	uint64_t weatherRevision() const { return wet ? 2 : 1; }
	weather::Climate climate( V3, bool ) const {
		weather::Climate c{};
		c.airC = 20;
		c.relativeHumidity = 1;
		c.rain = wet ? 1.f : 0.f;
		return c;
	}
};
void exactSupport() {
	const V3 z{ 0, 0, 1 };
	unsigned covered = 0;
	for ( float edge : { -700.f, -100.f, -50.f, 0.f, 50.f, 100.f, 700.f } ) {
		const std::array<Collider, 2> span{
			{ { 382, { Geometry::Box, { 50, 50, 10 } }, V3{ edge - 50, 0, -10 } },
			  { 383, { Geometry::Box, { 50, 50, 10 } }, V3{ edge + 50, 0, -10 } } } };
		const auto cell = [&]( uint64_t id, float x, V3 normal ) {
			return street_film::receivingCell( span, id, V3{ x, 15, 0 }, normal );
		};
		const auto low = std::nextafter( edge, -1.e6f ), high = std::nextafter( edge, 1.e6f );
		for ( float p : { low, edge, high } ) {
			const auto a = cell( 382, p, z ), b = cell( 383, p, z );
			check( bool( a ) == ( p != high ) && bool( b ) == ( p != low ),
				   "Crossed a representable street boundary" );
			if ( a )
				check( a->x == edge - 25 && a->y == 25, "Wrong owner on negative side" );
			if ( b )
				check( b->x == edge + 25 && b->y == 25, "Wrong owner on positive side" );
		}
		check( cell( 382, edge, V3{ .6f, 0, .8f } ).has_value() && !cell( 382, edge, V3{ .8f, 0, .6f } ) &&
				   !cell( 382, edge, -z ) && !cell( 0, edge, z ),
			   "Incorrect exposed landing face" );
		check( !street_film::receivingCell( span, 382, V3{ edge - 1, 0, -20 }, z ),
			   "Underside deposited on street" );
		++covered;
	}
	const std::array<Collider, 1> narrow{ { { 382, { Geometry::Box, { 1, 5, 10 } }, V3{ 0, 0, -10 } } } };
	check( !street_film::receivingCell( narrow, 382, V3{ 0, 0, 0 }, z ), "Borrowed a neighboring upper cell" );
	std::printf( "Exact owned exits %u, plus one representation either side\n", covered );
}
struct FloodSink {
	StreetFilm& clear;
	StreetFilm& blocked;
	std::span<const Collider> fixed;
	std::array<StreetFilm*, 2> alternatives{};
	mutable unsigned claimedEdges{}, rejectedFaces{};
	mutable unsigned unclaimed = 0, otherFace = 0;
	mutable l::Charge intercepted{};
	std::optional<V3> streetCell( uint64_t id, V3 p, V3 n ) const {
		check( id == 383, "Unexpected static owner" );
		const auto q = street_film::receivingCell( fixed, id, p, n );
		const bool originallyValid = clear.sample( p ).valid;
		if ( q ) {
			if ( !originallyValid && !claimedEdges++ )
				std::printf( "Edge owned %.12g %.12g %.12g cm n %.9g %.9g %.9g transferred to %.9g %.9g\n",
							 double( p.x ), double( p.y ), double( p.z ), double( n.x ), double( n.y ),
							 double( n.z ), double( q->x ), double( q->y ) );
			check( clear.sample( *q ).valid && blocked.sample( *q ).valid, "Missing exact upper support" );
		} else if ( !rejectedFaces++ ) {
			std::printf( "Other face %.12g %.12g %.12g cm n %.9g %.9g %.9g previous valid %d\n", double( p.x ),
						 double( p.y ), double( p.z ), double( n.x ), double( n.y ), double( n.z ),
						 int( originallyValid ) );
		}
		return q;
	}
	bool water( V3, double, V3, const l::Charge& ) const { throw std::logic_error( "Water above paving" ); }
	bool film( V3 p, double m3, V3 j, const l::Charge& q ) const {
		const auto clearGrant = clear.deposit( p, m3, j, q );
		const auto blockedGrant = blocked.deposit( p, m3, j, q );
		check( clearGrant == blockedGrant, "Same support denied a different grant" );
		for ( auto* replica : alternatives )
			check( replica->deposit( p, m3, j, q ) == clearGrant, "Matched supply refused" );
		if ( !clearGrant ) {
			const bool supported = clear.sample( p ).valid || blocked.sample( p ).valid;
			if ( unclaimed++ < 2 || supported )
				std::printf( "Street denied at %.12g %.12g %.12g cm, %.9g m3 %.9g kg %.9g J, supported %d\n",
							 double( p.x ), double( p.y ), double( p.z ), m3, q.massKg, q.enthalpyJ,
							 int( supported ) );
			check( !supported, "Lost supported rain" );
		}
		return clearGrant;
	}
	void solid( uint64_t id, V3 p, V3, double m3, const l::Charge& q ) const {
		check( id == 383 && m3 > 0 && q.massKg > 0, "Incomplete hard receiver" );
		if ( !otherFace++ )
			std::printf( "First solid interception %.9g %.9g %.9g cm, %.9g kg\n", double( p.x ), double( p.y ),
						 double( p.z ), q.massKg );
		intercepted += q;
	}
	void solid( uint64_t, V3, V3, double ) const { throw std::logic_error( "Bypassed charged transfer" ); }
};
struct Height {
	double depthMm{}, crestMm{}, gradeMm{}, atS{};
	V3 position{};
};
// Optional contiguous physical-event trace for review. It has no clock of
// its own. A dry interval still records any paid in-flight deliveries.
class StormHistory {
	using Stream = std::unique_ptr<std::FILE, decltype( &std::fclose )>;
	Stream events{ nullptr, &std::fclose }, audit{ nullptr, &std::fclose };
	unsigned next = 0;
	static void open( Stream& output, const std::string& name ) {
		output.reset( std::fopen( name.c_str(), "wb" ) );
		check( bool( output ), "Missing storm history destination" );
	}
	template <size_t N> static void append( Stream& stream, const std::array<double, N>& row ) {
		if ( !stream )
			return;
		check( std::fwrite( row.data(), sizeof( double ), row.size(), stream.get() ) == row.size(),
			   "Interrupted storm history" );
	}

public:
	explicit StormHistory( const char* key ) {
		if ( const auto* dest = std::getenv( "ORRA_STORM_TRACE" ) ) {
			const std::string base = std::string( dest ) + "." + key;
			open( events, base + ".events" );
			open( audit, base + ".audit" );
		}
	}
	void finish( int end ) {
		check( next == unsigned( end ) + 1, "Incomplete physical sequence" );
		if ( events )
			check( std::fflush( events.get() ) == 0 && std::fflush( audit.get() ) == 0, "Failed storm write" );
	}
	void record( unsigned tick, double forcing, const rf::Catchments& roofs, const rf::Flights& flight,
				 const FloodSink& sink, const std::array<StreetFilm*, 4>& roads,
				 const std::array<Sump*, 4>& basins, V3 origin ) {
		check( next++ == tick, "Gap or duplicated physical event" );
		const auto& roof = roofs.thermalAccount();
		const auto& carrier = flight.account();
		const auto& airborne = carrier.thermal;
		// All liquid quantities are cumulative except the current inventory
		// and travel. Secondary issue is internal to this inventory.
		std::array<double, 84> row{ double( tick ),
									forcing,
									roof.incident.massKg,
									roof.stored.massKg,
									roof.shed.massKg,
									roof.vaporKg,
									airborne.admitted.massKg,
									double( roofs.balance().denied ),
									airborne.transit.massKg,
									airborne.directToStreet.massKg,
									airborne.sprayToStreet.massKg,
									airborne.generatedSpray.massKg,
									airborne.solid.massKg,
									airborne.departed.massKg,
									airborne.film.massKg,
									double( sink.unclaimed ),
									double( sink.claimedEdges ),
									double( sink.rejectedFaces ),
									double( carrier.limited ),
									airborne.roof.massKg,
									airborne.water.massKg,
									airborne.fromFilm.massKg,
									double( carrier.denied ),
									double( flight.active().size() ),
									carrier.strikeJ,
									carrier.sprayJ,
									double( carrier.street ),
									double( carrier.sprays ) };
		size_t nextIndex = 28;
		// Signed elevation and mobile depth are separate. Group cells by
		// increasing x, then increasing y. Coordinates are half-cell centres.
		std::array<V3, 8> samples{};
		size_t count = 0;
		for ( float x : { 475.f, 525.f, 575.f, 625.f } )
			for ( float y : { 375.f, 425.f } ) {
				const V3 pos{ x, y, 0 };
				samples.at( count++ ) = pos - origin;
				row.at( nextIndex++ ) = double( street::profile( pos.xy ).heightCm ) * 10.;
			}
		for ( size_t i = 0; i < roads.size(); ++i ) {
			auto& road = *roads[i];
			auto& basin = *basins[i];
			row.at( nextIndex++ ) = mouth( road ).clearM2;
			row.at( nextIndex++ ) = basin.arrived.massKg;
			const size_t mobile = nextIndex++;
			row.at( nextIndex++ ) = double( basin.n );
			for ( auto p : samples ) {
				const auto c = road.column( p );
				check( c.valid && c.depthM >= 0. && c.densityKgM3 > 0., "Unlocated pressure reading" );
				row.at( mobile ) += area * c.depthM * c.densityKgM3;
				row.at( nextIndex++ ) = c.depthM * 1000.;
			}
			if ( tick % SimulationHz == 0 ) {
				const auto a = road.inventory();
				const auto volumes = road.balance();
				const auto q = a.residual(), u = airborne.residual(), r = roof.residual();
				const std::array<double, 34> state{ double( tick ),
													double( i ),
													a.initial.massKg,
													a.incident.massKg,
													a.drip.massKg,
													a.infiltrated.massKg,
													a.drained.massKg,
													a.overflow.massKg,
													a.departed.massKg,
													a.ejected.massKg,
													a.stored.massKg,
													a.vaporKg,
													a.iceKg,
													a.heatJ,
													a.vaporJ,
													a.rejectedJ,
													volumes.mobileM3,
													q.massKg,
													q.saltKg,
													q.enthalpyJ,
													r.massKg,
													r.saltKg,
													r.enthalpyJ,
													u.massKg,
													u.saltKg,
													u.enthalpyJ,
													volumes.errorM3(),
													roofs.balance().errorM3(),
													carrier.errorM3(),
													roof.vaporJ,
													roof.heatJ,
													roof.rejectedJ,
													a.stored.enthalpyJ,
													a.drained.enthalpyJ };
				append( audit, state );
				equal( a.drip, airborne.film, "Street delivery ledger" );
				equal( a.drained, basin.arrived, "Basin delivery ledger" );
				equal( q, {}, "Street event balance" );
				near( volumes.errorM3(), 0., 1.e-12, "Street event volume" );
			}
		}
		check( nextIndex == row.size(), "Malformed storm row" );
		append( events, row );
	}
};

void sequence( std::optional<surface_flux::Rain> measured, const char* series ) {
	// A two-bay pitch and real 12 cm spill edge from Goods.inl. Move
	// that same section over the Bell Street grading to exercise a land
	// landing. The actual gallery serves the canal, not this courtyard.
	constexpr float bay = resources::Factors::Canal.data.yard;
	constexpr float spanCm = 2 * bay - 32;
	const V3 mouthCm{ 564, 425, 300.3f }, eave = mouthCm + V3{ 166.5f - spanCm, 38, 5.7f };
	const V3 span{ spanCm, 0, 0 }, run{ 0, 372, 52 };
	const rf::Lip panel{ mouthCm - V3{ 6, 0, 0 },	  mouthCm + V3{ 6, 0, 0 }, run, eave, span,
						 eave + .5f * ( span + run ), spanCm * 372.f * .0001f, 192 };
	const V3 origin{ 500, 400, 0 }, yard{ 550, 400, 0 }, site{ 564, 411, 0 };
	Court city( site );
	city.slab.centre = yard - V3{ 0, 0, 10 };
	city.slab.half = V3{ 100, 50, 10 };
	StreetFilm road( &resources::StreetFlow::Setts, l::Placement{ resources::LiquidFill::Temperate } );
	road.setDomain( city, city, origin, 0.f );
	auto blocked = road, partial = road, permanent = road;
	Sump open, closed, half, shut;
	const std::array<StreetFilm*, 4> roads{ &road, &blocked, &partial, &permanent };
	const std::array<Sump*, 4> basins{ &open, &closed, &half, &shut };
	check( partial.cover( leaf( site, .5f ) ) && permanent.cover( leaf( site ) ), "Lost control grating" );
	near( mouth( partial ).clearM2, .5 * mouth( road ).clearM2, 1.e-13, "Porous cover lost" );
	StormHistory history( series );
	const auto physical = mouth( road );
	check( physical.sillM < 0. && physical.clearM2 > 0., "No depressed receiving grating" );
	check( blocked.cover( leaf( site ) ) && mouth( blocked ).clearM2 == 0., "Incomplete storm closure" );
	near( road.balance().exposedM2, 2., 1.e-12, "Unexpected horizontal receiver area" );
	weather::Exposure exposure{};
	exposure.airC = 20;
	exposure.relativeHumidity = 1;
	exposure.rain = 1;
	constexpr double kelvin = 293.15;
	for ( auto* surface : roads )
		surface->setWeather( exposure, down, kelvin, measured );
	auto index = std::make_unique<RigidIndex>();
	const Collider slab{ 383, { Geometry::Box, city.slab.half }, city.slab.centre - origin };
	index->build( { &slab, 1 } );
	FloodSink sink{ road, blocked, { &slab, 1 }, { &partial, &permanent } };
	Water basin{};
	Registry entities;
	rf::Catchments roofs;
	roofs.thermal( l::Placement{ resources::LiquidFill::Temperate }, kelvin );
	roofs.publish( entities, { &panel, 1 } );
	rf::Flights flight;
	const auto launch = [&]( const rf::Release& p ) { return flight.admit( p, origin ); };
	Shower sky;
	roofs.advance( entities, sky, 0., down, launch, measured );
	sky.wet = true;
	const auto rate = surface_flux::liquidKgM2S( 1.f, measured );
	if ( measured ) {
		// A zero gauge overrides a wet sky, and a change of gauge alone
		// invalidates the cached condition even if weatherRevision is stable.
		roofs.advance( entities, sky, 0., down, launch, surface_flux::Rain{ 0. } );
		check( !roofs.thermalAccount().incident.massKg, "A dry gauge produced liquid" );
	}
	roofs.advance( entities, sky, 0., down, launch, measured );
	check( !roofs.thermalAccount().incident.massKg, "Changing gauge advanced the reservoir" );
	check( !roofs.thermalAccount().initial.massKg && !road.inventory().initial.massKg, "Unpaid storm" );
	const rf::Ambient air{ down, {}, 1.2f, {} };
	Height openMax, blockedMax;
	auto measure = [&]( const StreetFilm& surface, double seconds ) {
		Height high{};
		for ( float x : { 475.f, 525.f, 575.f, 625.f } ) {
			for ( float y : { 375.f, 425.f } ) {
				const V3 pos{ x, y, 0 };
				const auto w = surface.sample( pos - origin );
				check( w.valid, "Missing supported tracing point" );
				const double depthMm = w.depthCm * 10.;
				if ( depthMm <= high.depthMm )
					continue;
				const double bedMm = street::profile( pos.xy ).heightCm * 10.;
				high = { depthMm, bedMm + depthMm, bedMm, seconds, pos };
			}
		}
		return high;
	};
	constexpr int stormS = 180, unclogS = 240, endS = 360;
	history.record( 0, rate * 3600., roofs, flight, sink, roads, basins, origin );
	auto advance = [&]( int tick ) {
		roofs.advance( entities, sky, 1. / SimulationHz, down, launch, measured );
		if ( !flight.active().empty() )
			flight.step( Order{}, air, *index, Panels{}, basin, sink );
		for ( size_t i = 0; i < roads.size(); ++i )
			roads[i]->step( Order{}, *basins[i] );
		history.record( tick, sky.wet ? rate * 3600. : 0., roofs, flight, sink, roads, basins, origin );
	};
	for ( int tick = 1; tick <= stormS * SimulationHz; ++tick ) {
		advance( tick );
		if ( tick % StreetFilm::intervals )
			continue;
		const double time = double( tick ) / SimulationHz;
		const auto a = measure( road, time ), b = measure( blocked, time );
		if ( a.depthMm > openMax.depthMm )
			openMax = a;
		if ( b.depthMm > blockedMax.depthMm )
			blockedMax = b;
	}

	const auto collector = roofs.thermalAccount();
	const auto incoming = flight.account().thermal;
	const auto clear = road.inventory(), stopped = blocked.inventory();
	std::printf( "Storm %ds, %.9g kg/m2/s, %.7g m2 roof, %.7g m2 paving, rain %.9g + %.9g kg, shed %.9g, "
				 "landed %.9g, in flight %.9g, escaped %.9g kg\n",
				 stormS, rate, double( panel.areaM2 ), road.balance().exposedM2, collector.incident.massKg,
				 clear.incident.massKg, collector.shed.massKg, incoming.film.massKg, incoming.transit.massKg,
				 incoming.departed.massKg );
	std::printf( "Storm high mm above retention clear %.9g (%.6g s) blocked %.9g (%.6g s), bed mm %.9g level "
				 "%.9g at %.6g %.6g cm, inlet sill %.9g mm, discharged %.9g vs %.9g kg\n",
				 openMax.depthMm, openMax.atS, blockedMax.depthMm, blockedMax.atS, blockedMax.gradeMm,
				 blockedMax.crestMm, double( blockedMax.position.x ), double( blockedMax.position.y ),
				 physical.sillM * 1000., open.arrived.massKg, closed.arrived.massKg );
	near( collector.incident.massKg, rate * panel.areaM2 * stormS, 2.e-8, "Roof rainfall rate" );
	near( clear.incident.massKg, rate * 2. * stormS, 2.e-8, "Paved rain rate" );
	equal( collector.residual(), {}, "Roof storm balance" );
	std::printf( "Storm unclaimed %u, hard contacts %u, %.9g kg %.9g J\n", sink.unclaimed, sink.otherFace,
				 sink.intercepted.massKg, sink.intercepted.enthalpyJ );
	std::printf( "Upper crease corrected %u, side intercepted %u\n", sink.claimedEdges, sink.rejectedFaces );
	check( !sink.unclaimed, "Unclaimed supported landing" );
	equal( incoming.solid, sink.intercepted, "Missing hard face receipt" );
	equal( incoming.residual(), {}, "Flight storm balance" );
	equal( collector.shed, incoming.admitted, "Rain launch transfer" );
	equal( incoming.film, clear.drip, "Open landing" );
	equal( clear.drip, stopped.drip, "Different supply" );
	equal( clear.incident, stopped.incident, "Double rain" );
	equal( open.arrived, clear.drained, "Downstream receipt" );
	check( clear.drained.massKg > 0 && stopped.drained.massKg == 0. && closed.n == 0,
		   "Free and covered inlets did not diverge" );
	check( blockedMax.depthMm > 5. && blockedMax.depthMm > openMax.depthMm,
		   "Supplied surplus failed to raise water" );
	inspect( road );
	inspect( blocked );
	const auto highest = measure( blocked, stormS );
	const V3 p = highest.position - origin;
	const auto current = blocked.sample( p );
	std::vector<V4> page( StreetFilm::maxWords );
	const V3 delta{ 200, -400, 0 };
	check( blocked.pack( page, delta ) == page.size(), "Surface page" );
	const auto copy = street_film::sample( page.data(), p + delta );
	check( copy.valid && current.depthCm == copy.depthCm && current.retainedMm == copy.retainedMm &&
			   current.exposedMm == copy.exposedMm,
		   "Presentation lost surplus" );
	const auto optical = pond::opticalDepthCm( copy.depthCm, copy.retainedMm, copy.exposedMm );
	std::printf( "Storm held %.9g / %.9g kg, end clear/blocked %.9g %.9g mm, retained %.9g mm exposed %.9g mm "
				 "optical %.9g mm\n",
				 clear.stored.massKg, stopped.stored.massKg, measure( road, stormS ).depthMm, highest.depthMm,
				 double( copy.retainedMm ), double( copy.exposedMm ), 10. * optical );
	near( 10. * optical, highest.depthMm + std::min( copy.retainedMm, copy.exposedMm ), 3.e-6, "Packed depth" );
	exposure.rain = 0;
	// Fork the earlier 12 s street-only isolation control. The continuing
	// storm never loses its roof store or the parcels still airborne.
	{
		auto isolated = blocked;
		Sump released;
		isolated.setWeather( exposure, down, kelvin );
		const auto paid = isolated.inventory().incident;
		check( isolated.uncover( 9 ), "Clog cannot be removed" );
		for ( int tick = 1; tick <= 12 * int( SimulationHz ); ++tick )
			isolated.step( Order{}, released );
		equal( paid, isolated.inventory().incident, "Dry weather still funded a storm" );
		check( released.arrived.massKg > 0. && isolated.inventory().stored.massKg < stopped.stored.massKg,
			   "Removal did not drain" );
		inspect( isolated );
		std::printf( "Dry clearing 12s %.9g kg discharged, residual %.9g kg peak %.9g mm\n",
					 released.arrived.massKg, isolated.inventory().stored.massKg,
					 measure( isolated, stormS + 12 ).depthMm );
	}
	sky.wet = false;
	for ( auto* surface : roads )
		surface->setWeather( exposure, down, kelvin, measured );
	roofs.advance( entities, sky, 0., down, launch, measured );
	for ( int tick = stormS * SimulationHz + 1; tick <= endS * SimulationHz; ++tick ) {
		if ( tick == unclogS * SimulationHz + 1 ) {
			equal( blocked.inventory().stored, permanent.inventory().stored,
				   "Future reopening changed the past" );
			check( closed.n == 0 && shut.n == 0, "Closed grate paid early" );
			check( blocked.uncover( 9 ), "Unclog failed while roof was still draining" );
		}
		advance( tick );
	}
	history.finish( endS * SimulationHz );
	const auto& r = roofs.thermalAccount();
	const auto& f = flight.account().thermal;
	equal( r.incident, collector.incident, "Dry sky still supplied rain" );
	equal( r.shed, f.admitted, "Roof tail detached twice" );
	equal( f.residual(), {}, "Tail flight balance" );
	equal( r.residual(), {}, "Tail roof balance" );
	equal( f.solid, sink.intercepted, "Tail hard receiver" );
	auto landed = f.directToStreet;
	landed += f.sprayToStreet;
	equal( landed, f.film, "Recycled spray counted twice" );
	check( !sink.unclaimed && !shut.n && half.n && closed.n && open.n, "Unexplained tail or no reopening" );
	check( f.film.massKg > incoming.film.massKg && r.shed.massKg > collector.shed.massKg,
		   "Discarded recession tail" );
	check( f.generatedSpray.massKg >= f.sprayToStreet.massKg - 1.e-10 && f.sprayToStreet.massKg > 0.,
		   "Unfunded spray" );
	check( blocked.inventory().stored.massKg < permanent.inventory().stored.massKg,
		   "Inlet opening did not release water" );
	for ( auto* surface : roads ) {
		inspect( *surface );
		const auto current = surface->inventory();
		equal( current.incident, clear.incident, "More sky rain after the front" );
		equal( current.drip, f.film, "One receiver missed paid runoff" );
	}
	std::printf(
		"Ordered storm coverage %s %.9g mm/h %d intervals, first %d s raining, gate opens after %d s. "
		"Landed %.9g direct + %.9g spray from %.9g recycled, %.9g kg roof, %.9g kg aloft, %.9g kg departed. "
		"Sumps clear, opened later, porous, blocked %.9g %.9g %.9g %.9g kg\n",
		series, rate * 3600., endS * SimulationHz, stormS, unclogS, f.directToStreet.massKg,
		f.sprayToStreet.massKg, f.generatedSpray.massKg, r.stored.massKg, f.transit.massKg, f.departed.massKg,
		open.arrived.massKg, closed.arrived.massKg, half.arrived.massKg, shut.arrived.massKg );
}
void gauge() {
	using surface_flux::Rain;
	for ( const float phase : { 0.f, .25f, .9f, 1.f } ) {
		near( surface_flux::liquidKgM2S( phase ), double( FOrraPrecipitation::LiquidKgM2S( phase ) ), 0.,
			  "Legacy grant" );
		near( surface_flux::liquidKgM2S( phase, Rain{} ), 0., 0., "Zero gauge" );
		near( surface_flux::liquidKgM2S( phase, Rain{ 50.8 } ), phase > 0.f ? 50.8 / 3600. : 0., 0.,
			  "Gauge multiplied phase twice" );
	}
	for ( const auto invalid :
		  { -1., std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN() } ) {
		bool caught = false;
		try {
			(void)surface_flux::liquidKgM2S( 0.f, Rain{ invalid } );
		} catch ( const std::invalid_argument& ) {
			caught = true;
		}
		check( caught, "Invalid measured intensity" );
	}
	const auto rate = []( weather::Exposure a ) {
		return street_film::weatherRate( a, down, resources::StreetFlow::Setts.data, Rain{ 50.8 } ).rainMps;
	};
	weather::Exposure air;
	air.airC = 20;
	air.relativeHumidity = .75f;
	air.rain = 1.f;
	check( rate( air ) > 0., "Gauge failed on open street" );
	// Exercise a dry gauge on an actually running street, then switch
	// source and temperature within one uncommitted hydraulic interval.
	auto field = Court{}.make();
	Sump sump;
	field.setWeather( air, down, 293.15, Rain{} );
	step( field, sump );
	equal( field.inventory().incident, {}, "Dry gauge admitted liquid" );
	const double areaM2 = field.balance().exposedM2;
	check( areaM2 > 0., "No hydrologic test support" );
	l::Charge paid{};
	for ( int tick = 0; tick < StreetFilm::intervals; ++tick ) {
		const double input = tick % 3 == 0 ? 50.8 : tick % 3 == 1 ? 25.4 : 0.;
		const double kelvin = tick % 2 ? 293.15 : 289.15;
		field.setWeather( air, down, kelvin, Rain{ input } );
		field.step( Order{}, sump );
		if ( input > 0. )
			paid += l::charge( l::fresh, kelvin, pa, input / 3600. * areaM2 / SimulationHz );
	}
	equal( field.inventory().incident, paid, "A gauge change rewrote pending rain" );
	inspect( field );
	air.sheltered = true;
	air.rain = 0;
	check( rate( air ) == 0., "Gauge bypassed cover" );
}
// Test two storeys and a shared boundary independently of rainfall.
// A conventional street slab meets a second, lower parcel at a signed
// corner. Boundary boxes use the cadastral low corner but an emitted
// outlet carries the streaming mesh's high corner on negative axes.
struct Cadastral {
	using Matter = City::Matter;
	using Source = City::Source;
	static constexpr float shelterFloorCm = City::shelterFloorCm;
	std::array<City::Parcel, 2> pages{};
	City::Boundary ground{}, lower{}, water{}, upper{};
	City::Outlet drain{};
	V3 place{};
	bool reverse{}, submerged = true, shelter = false, upperSlab = true;
	explicit Cadastral( int x, int y ) {
		const auto at = []( int u, int v ) { return V3{ u * City::block, v * City::block, 0 }; };
		place = at( x, y );
		auto page = [&]( int u, int v, size_t slot ) {
			return City::Parcel{ u, v, int( slot ), slot, at( u + ( u < 0 ), v + ( v < 0 ) ), {}, {} };
		};
		pages = { page( x - 1, y - 1, 0 ), page( x, y, 1 ) };
		ground.centre = V3{ 0, 0, -12 };
		ground.half = V3{ 100, 50, 12 };
		ground.matter = Matter::Stone;
		ground.streetReceiver = true;
		const auto far = place - at( x - 1, y - 1 );
		lower = ground;
		lower.centre = far + V3{ 0, 0, -269 };
		lower.streetReceiver = false;
		water.centre = far + V3{ 0, 0, -157 };
		water.half = V3{ 100, 50, 100 };
		water.matter = Matter::Water;
		upper = ground;
		upper.centre = far + V3{ 0, 0, 320 };
		upper.streetReceiver = false;
		drain.id = port;
		drain.centre = place - pages[1].origin + V3{ 0, 11, .72f };
		drain.radiusCm = 2;
		drain.source = Source::Drain;
		drain.inlet = { &resources::StreetGrate::TwinBank, { 0, -11 }, { 1, 0 } };
	}
	std::span<const City::Parcel> parcels() const { return pages; }
	std::span<const City::Outlet> outlets( const City::Parcel& p ) const {
		return { &drain, p.slot == 1 ? 1u : 0u };
	}
	template <class Fn> void forEachBoundary( StaticTile tile, const Fn& f ) const {
		if ( simd_any( simd_abs( tile.lowCm() + 50.f - place.xy ) > 160.f ) )
			return;
		if ( reverse )
			f( pages[1], 0u, ground );
		f( pages[0], 0u, lower );
		if ( submerged )
			f( pages[0], 1u, water );
		if ( upperSlab )
			f( pages[0], 2u, upper );
		if ( !reverse )
			f( pages[1], 0u, ground );
	}
	template <class Box, class Plane> void forEachShelter( const Box&, const Plane& plane ) const {
		if ( shelter ) {
			// City::canopy stores the dual vectors in inverse cm.
			const V3 a{ 100, 0, 0 }, b{ 0, 100, 45 };
			const auto det = a.x * b.y - a.y * b.x;
			plane( place + V3{ -100, -50, 300 }, V2{ b.y, -b.x } / det, V2{ -a.y, a.x } / det, V2{ a.z, b.z },
				   false );
		}
	}
};
void overlap() {
	for ( const auto key : { V2{ -1, -1 }, V2{ -2, 1 }, V2{ 3, -2 } } ) {
		Cadastral lot{ int( key.x ), int( key.y ) };
		const auto incident = [&]( V3 shift ) {
			const auto centre = lot.place + shift;
			Shelter roof;
			roof.load( lot, centre );
			check( roof.blocked( V3{ -25, 25, 0 } - shift ) == lot.shelter &&
					   !roof.blocked( V3{ 25, 25, 0 } - shift ),
				   "Incorrect projected support" );
			StreetFilm s( &resources::StreetFlow::Setts, l::Placement{ resources::LiquidFill::Temperate } );
			s.setDomain( lot, roof, centre, 0.f, []( V2 ) {
				street::Profile b{};
				b.heightCm = -1.5f;
				return b;
			} );
			const auto alias = V3{ 25, 25, 0 } - shift;
			if ( !lot.ground.streetReceiver ) {
				check( !s.sample( alias ).valid && s.intakes().empty() && !s.balance().exposedM2,
					   "Low parcel became a street receiver" );
				return 0.;
			}
			const auto a = mouth( s );
			check( a.id == port && simd_all( a.centreCm.xy == lot.place.xy ), "Wrong corner for intake" );
			near( a.sillM, -.015, 1.e-14, "Light-dependent datum" );
			near( a.areaM2, .13824, 2.e-8, "Lower boundary masked grade" );
			near( s.balance().exposedM2, lot.shelter ? 1. : 2., 1.e-12, "Physical shelter over grading" );
			weather::Exposure air{};
			air.airC = 20;
			air.relativeHumidity = 1;
			air.rain = 1.f;
			s.setWeather( air, down, 293.15 );
			check( s.sample( alias ).valid && s.deposit( alias, .002, {}, supply( .002 ) ),
				   "No overlap water charge" );
			Sump pit;
			step( s, pit );
			const auto rain = s.inventory().incident.massKg;
			near( rain,
				  FOrraPrecipitation::LiquidKgM2S( 1.f ) * s.balance().exposedM2 * StreetFilm::intervals /
					  SimulationHz,
				  2.e-12, "Wrong exposed catchment" );
			check( pit.arrived.massKg > 0., "No grant above a lower parcel" );
			return pit.arrived.massKg;
		};
		const auto a = incident( V3{} );
		lot.reverse = true;
		lot.ground.lampZ = 230;
		lot.ground.opticalFirst = 36;
		lot.ground.opticalCount = 36;
		lot.water.opticalCount = 6;
		const auto b = incident( V3{ 200, -100, 0 } );
		near( a, b, 1.e-12, "Optical proxy changed grant" );
		lot.submerged = false;
		lot.upperSlab = false;
		near( a, incident( V3{} ), 1.e-12, "Unrelated low parcel changed discharge" );
		lot.submerged = lot.upperSlab = lot.shelter = true;
		(void)incident( V3{} );
		lot.ground.streetReceiver = false;
		(void)incident( V3{} );
	}
	std::puts( "Signed grade over lower parcel, optical independence, exposure and retired support passed" );
}

} // namespace
int main( int argc, char** argv ) {
	const auto focus = argc == 2 ? std::string_view( argv[1] ) : std::string_view{};
	if ( argc > 2 || ( argc == 2 && focus != "--contacts" && focus != "--default" && focus != "--inch" &&
					   focus != "--double" ) )
		throw std::invalid_argument( "Expected --contacts, --default, --inch, --double or no argument" );
	std::setbuf( stdout, nullptr );
	int failed = 0;
	auto test = [&]( const char* name, void ( *run )() ) {
		try {
			run();
		} catch ( const std::exception& error ) {
			std::fprintf( stderr, "FAIL %s: %s\n", name, error.what() );
			++failed;
		}
	};
	test( "remount", protectedRemount );
	test( "geometry", geometry );
	test( "contactBand", contactBand );
	test( "exactSupport", exactSupport );
	test( "overlap", overlap );
	test( "service", service );
	test( "sediment", sediment );
	test( "landing", landing );
	test( "gauge", gauge );
	if ( focus.empty() || focus == "--default" )
		test( "default storm", [] { sequence( {}, "default" ); } );
	if ( focus.empty() || focus == "--inch" )
		test( "25.4 mm/h", [] { sequence( surface_flux::Rain{ 25.4 }, "inch" ); } );
	if ( focus.empty() || focus == "--double" )
		test( "50.8 mm/h", [] { sequence( surface_flux::Rain{ 50.8 }, "double" ); } );
	if ( failed )
		return 1;
	std::puts( "Hydraulic grate controls passed" );
	return 0;
}
