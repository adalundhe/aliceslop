#include "Game/Physics/RoofDrip.hpp"
#include "Game/Physics/Press.hpp"
#include "Game/Physics/RigidQuery.hpp"
#include <cstdio>
#include <stdexcept>
namespace {
using namespace orra;
using namespace orra::physics;
namespace rf = roof;
namespace l = liquids;
constexpr V3 down{ 0, 0, -9.81f };
constexpr double pa = 101325.;
void check( bool good, const char* message ) {
	if ( !good )
		throw std::runtime_error( message );
}
void near( double a, double b, double eps, const char* message ) {
	if ( !( std::abs( a - b ) <= eps ) ) {
		std::fprintf( stderr, "%s %.17g expected %.17g tolerance %.17g\n", message, a, b, eps );
		throw std::logic_error( message );
	}
}
void same( l::Charge a, l::Charge b, const char* message ) {
	near( a.massKg, b.massKg, 1.e-11, message );
	near( a.saltKg, b.saltKg, 1.e-12, message );
	near( a.enthalpyJ, b.enthalpyJ, 2.e-6, message );
}
l::Charge portion( double volume, double K, const l::Profile& fluid = l::fresh ) {
	return l::charge( fluid, K, pa, volume * l::evaluate( fluid, K, pa ).densityKgM3 );
}
struct Sky {
	weather::Climate c{};
	uint64_t epoch{ 1 };
	uint64_t weatherRevision() const { return epoch; }
	weather::Climate climate( V3, bool sheltered ) const {
		check( !sheltered, "Filtered roof supply" );
		return c;
	}
};
struct Rig {
	Registry world;
	rf::Catchments roofs;
	Sky sky;
	std::array<rf::Lip, 2> panels{};
	bool accept{ true };
	std::vector<rf::Release> grants;
	explicit Rig( double rainK = 290.15, bool measured = true ) {
		if ( measured )
			roofs.thermal( l::Placement{ resources::LiquidFill::Temperate }, rainK );
		for ( unsigned i = 0; i < panels.size(); ++i ) {
			const float w = i ? 140.f : 95.f;
			const float y = i ? 700.f : -400.f;
			panels[i] = { { -w / 2, y, 130 },
						  { w / 2, y, 130 },
						  { 0, -250, i ? 140.f : 45.f },
						  { -w / 2, y, 158 },
						  { w, 0, 0 },
						  { 0, y - 125, 196 },
						  .01f * w * 2.5f,
						  i + 1 };
		}
		roofs.publish( world, panels );
		sky.c.airC = 20;
		sky.c.relativeHumidity = 1;
		sky.c.wetness = sky.c.rain = 0;
		step( 0. );
	}
	void step( double dt = rf::periodS, V3 gravity = down ) {
		roofs.advance( world, sky, dt, gravity, [&]( const rf::Release& packet ) {
			grants.push_back( packet );
			return accept;
		} );
		same( roofs.thermalAccount().residual(), {}, "Storage did not conserve charge" );
		near( roofs.balance().errorM3(), 0., 1.e-12, "Unbilled change in volume" );
	}
};
void rain() {
	Rig warm( 305.15 ), cold( 273.65 );
	const auto before = warm.roofs.digest();
	for ( int i = 0; i < 20; ++i )
		warm.step();
	check( !warm.roofs.needsStep() && warm.roofs.digest() == before, "Polled a dormant dry panel" );
	for ( auto* site : { &warm, &cold } ) {
		auto& sky = site->sky;
		sky.c.rain = 1;
		++sky.epoch;
		site->step( 0. );
		same( site->roofs.thermalAccount().stored, {}, "Charge before rain" );
		site->step();
		double area = site->panels[0].areaM2 + double( site->panels[1].areaM2 );
		double kg = FOrraPrecipitation::LiquidKgM2S( 1.f ) * area * rf::periodS;
		near( site->roofs.thermalAccount().incident.massKg, kg, 1.e-11, "Physical rainfall" );
	}
	check( warm.roofs.thermalAccount().incident.enthalpyJ > cold.roofs.thermalAccount().incident.enthalpyJ,
		   "A weather sample replaced measured rain temperatures" );
	check( warm.roofs.digest() != cold.roofs.digest(), "Replay omitted energy history" );
	const auto q = portion( .001, 310. );
	Rig old( 295., false );
	check( !warm.roofs.deposit( warm.world, 1, .001 ) && !old.roofs.deposit( old.world, 1, .001, q ),
		   "Charged and prescribed-volume owners interchanged" );
	check( old.roofs.deposit( old.world, 1, .001 ), "Prescribed volume regression" );
	std::printf( "Roof rain %.8g kg, %.8g vs %.8g J\n", warm.roofs.thermalAccount().incident.massKg,
				 warm.roofs.thermalAccount().incident.enthalpyJ,
				 cold.roofs.thermalAccount().incident.enthalpyJ );
}
void adhesion() {
	auto pool = []( double K ) {
		return l::storage::materialize( l::fresh, pa, l::advance( l::fresh, pa, portion( .001, K ) ) ).pool;
	};
	const auto a = pool( 275.15 ), b = pool( 343.15 );
	const double cold = rf::filmLimit( .0003, .1, 1., 1., 4., a );
	const double hot = rf::filmLimit( .0003, .1, 1., 1., 4., b );
	check( cold > 0. && hot > cold && hot < .0003 && rf::filmLimit( .0003, .1, 1., 1., 0., b ) == 0.,
		   "Viscous bound" );
	const auto cap = []( const auto& held ) {
		return rf::dropVolume( .002, 9.81, held.densityKgM3, held.tensionNm );
	};
	check( cap( a ) > cap( b ), "Dripping law ignored surface material" );
	Rig ice;
	ice.sky.c.airC = -9;
	++ice.sky.epoch;
	const auto q = l::Charge{ .8, 0., -.8 * 350000. };
	check( ice.roofs.deposit( ice.world, 1, .0008, q ), "Frozen energy input" );
	ice.step();
	auto frozen = ice.roofs.thermalAccount();
	check( frozen.iceKg > .79 && frozen.stored.massKg > .79 && ice.grants.empty(), "Frozen layer escaped" );
	const auto parked = frozen.stored;
	ice.roofs.publish( ice.world, std::span<const rf::Lip>( ice.panels ).subspan( 1 ) );
	ice.step();
	same( ice.roofs.thermalAccount().stored, parked, "Parked layer cooled or retired" );
	ice.roofs.publish( ice.world, ice.panels );
	ice.sky.c.airC = 35;
	ice.sky.c.relativeHumidity = .2f;
	ice.sky.c.windMps = { -5, 3, 0 };
	++ice.sky.epoch;
	ice.step();
	check( ice.roofs.thermalAccount().heatJ > frozen.heatJ, "Frozen panel dormant after weather edge" );
	check( ice.roofs.deposit( ice.world, 1, .005, portion( .005, 345.15 ) ), "Measured thaw" );
	ice.step();
	check( ice.roofs.thermalAccount().iceKg < 1.e-9 && ice.roofs.thermalAccount().vaporKg > 0.,
		   "Melting and evaporation missing" );
	std::printf( "Capillary detachment %.8g vs %.8g m3, laminar limits %.8g vs %.8g m3, frozen %.7g kg\n",
				 cap( a ), cap( b ), cold, hot, frozen.iceKg );
}
void denial() {
	Rig s;
	const auto q = portion( .009, 318.15, l::fromAsset( resources::LiquidMaterial::Seawater ) );
	check( s.roofs.deposit( s.world, 2, .009, q ), "Saline roof charge refused" );
	s.accept = false;
	s.step();
	check( s.grants.size() == 1, "Missing detached packet" );
	const auto first = s.grants[0];
	check( first.source == 2 && first.water.held.saltKg > 0. && first.water.valid( first.volumeM3 ),
		   "Water state omitted" );
	s.step();
	check( s.grants.size() == 2 && first.serial == s.grants[1].serial, "Duplicated refused drop" );
	same( first.water.held, s.grants[1].water.held, "A pending admission was charged twice" );
	same( s.roofs.thermalAccount().shed, {}, "Refused receipt credited" );
	s.accept = true;
	s.step();
	same( s.roofs.thermalAccount().shed, first.water.held, "Retry charged a different drop" );
	check( s.roofs.balance().accepted == 1 && s.roofs.balance().denied == 2, "Receipt count" );
	std::printf( "Roof refused twice then shed %.9g kg salt %.9g kg heat %.9g J\n", first.water.held.massKg,
				 first.water.held.saltKg, first.water.held.enthalpyJ );
}

struct Basin {
	struct Hit {
		V3 pointCm{}, currentMps{};
		uint64_t reach{};
		float fraction{};
	};
	float z{ -300.f };
	bool obsolete{};
	Hit entry( V3 a, V3 b, float r ) const {
		if ( a.z - r >= z && b.z - r < z ) {
			const auto f = ( a.z - r - z ) / ( a.z - b.z );
			return { a + ( b - a ) * f - V3{ 0, 0, r }, {}, 77, f };
		}
		return {};
	}
	bool disturb( V3, V3, float, double ) {
		obsolete = true;
		return true;
	}
};
struct Canopy {
	float z{ -300.f };
	float first( V3 a, V3 b, bool ) const { return a.z >= z && b.z < z ? ( a.z - z ) / ( a.z - b.z ) : 1.f; }
};
struct Plain {
	mutable bool obsolete{};
	bool street( uint64_t, V3 ) const { return true; }
	bool roof( V3, uint32_t, double ) const {
		obsolete = true;
		return true;
	}
	bool film( V3, double, V3 ) const {
		obsolete = true;
		return true;
	}
	void solid( uint64_t, V3, V3, double v ) const { obsolete |= v > 0.; }
};
struct Receiver : Plain {
	bool accept{ true };
	mutable l::Charge incoming{};
	bool give( const l::Charge& q ) const {
		if ( !accept )
			return false;
		incoming += q;
		return true;
	}
	bool water( V3, double, V3, const l::Charge& q, uint64_t reach ) const {
		check( reach == 77, "Forecast replaced swept reach" );
		return give( q );
	}
	bool roof( V3, uint32_t, double, V3, const l::Charge& q ) const { return give( q ); }
	bool film( V3, double, V3, const l::Charge& q ) const { return give( q ); }
};
rf::Release jet() {
	rf::Release packet{};
	packet.source = 440;
	packet.serial = 2;
	packet.seed = 1100217;
	packet.worldCm = { 0, 0, 100 };
	packet.velocityMps = { 0, 0, -2 };
	packet.radiusCm = .16f;
	packet.volumeM3 = 5.e-6;
	packet.durationS = rf::periodS;
	packet.strands = 3;
	packet.runnel = true;
	packet.aCm = { -20, 0, 100 };
	packet.bCm = { 20, 0, 100 };
	packet.along = .5f;
	auto& fluid = l::fromAsset( resources::LiquidMaterial::Seawater );
	const auto d = l::evaluate( fluid, 285.15, pa );
	packet.water = { portion( packet.volumeM3, 285.15, fluid ), float( d.tensionNm ), float( d.viscosityPaS ) };
	return packet;
}
void deliverWarmRunoff() {
	auto ground = std::make_unique<RigidIndex>();
	Collider box{ 17, { Geometry::Box, { 500, 500, 20 } }, { 0, 0, -20 } };
	ground->build( { &box, 1 } );
	const auto packet = jet();
	const auto reverse = []( size_t n, const auto& fn ) {
		while ( n )
			fn( --n );
	};
	rf::Ambient calm{ down, {}, 1.2f, {} };
	for ( int mode = 0; mode < 7; ++mode ) {
		Basin sea;
		Canopy panel;
		Receiver sink;
		Plain old;
		if ( mode == 1 || mode == 5 || mode == 6 )
			sea.z = 65;
		if ( mode == 1 || mode == 2 || mode == 4 )
			panel.z = 25;
		if ( mode == 6 )
			sink.accept = false;
		rf::Flights flight;
		check( flight.admit( packet, {} ), "Three charged strands" );
		check( flight.active().size() == 3, "Lost a strand" );
		same( flight.account().thermal.transit, packet.water.held, "Strands multiplied cargo" );
		for ( int j = 0; j < 400 && !flight.active().empty(); ++j ) {
			if ( mode >= 3 && mode <= 5 )
				flight.step( reverse, calm, *ground, panel, sea, old );
			else
				flight.step( reverse, calm, *ground, panel, sea, sink );
			same( flight.account().thermal.residual(), {}, "Parcel thermal closure" );
			near( flight.account().errorM3(), 0., 2.e-16, "Parcel volume closure" );
		}
		const auto& account = flight.account();
		check( flight.active().empty(), "Stranded cargo" );
		check( !old.obsolete && !sink.obsolete && !sea.obsolete, "Uncharged callback spent mobile matter" );
		if ( mode < 3 ) {
			same( sink.incoming, packet.water.held, "Receipt mismatch" );
			if ( mode == 0 )
				check( account.sprays == 3 && account.sprayJ <= account.strikeJ, "Secondary spray budget" );
			if ( mode == 1 )
				check( account.water == 3, "Closer basin lost" );
			if ( mode == 2 )
				check( account.roof == 3, "Charged canopy missed" );
		} else {
			same( sink.incoming, {}, "Refused cargo spent" );
			same( mode < 5 ? account.thermal.solid : account.thermal.departed, packet.water.held,
				  "Unresolved cargo not tracked" );
		}
	}
	auto broken = packet;
	broken.water.held.saltKg = broken.water.held.massKg;
	bool failed = false;
	rf::Flights dry;
	try {
		dry.admit( broken, {} );
	} catch ( const std::invalid_argument& ) {
		failed = true;
	}
	check( failed && dry.active().empty(), "Inconsistent charge admitted" );
	std::printf( "Measured flight %.9g kg, %.9g kg salt across 7 receiver routes\n", packet.water.held.massKg,
				 packet.water.held.saltKg );
}
struct Road {
	using Matter = City::Matter;
	using Source = City::Source;
	City::Parcel parcel{};
	City::Boundary bound{};
	Road() {
		bound.centre = { 0, 0, -12 };
		bound.half = { 500, 500, 12 };
		bound.streetReceiver = true;
		bound.matter = Matter::Stone;
	}
	std::span<const City::Parcel> parcels() const { return { &parcel, 1 }; }
	std::span<const City::Outlet> outlets( const City::Parcel& ) const { return {}; }
	template <class Fn> void forEachBoundary( StaticTile tile, const Fn& f ) const {
		if ( simd_all( simd_abs( tile.lowCm() + 50.f ) < 600.f ) )
			f( parcel, 0u, bound );
	}
	bool blocked( V3 ) const { return false; }
};
void mobile() {
	const Road road;
	StreetFilm water( &resources::StreetFlow::Setts, l::Placement{ resources::LiquidFill::Coastal } );
	water.setDomain( road, road, {}, 0, []( V2 ) { return street::Profile{}; } );
	const double m3 = street_film::area * ( .002 + .001 * water.source().data.baseRetentionMm );
	const V3 cell{ 25, 25, 0 };
	check( water.deposit( cell, m3, {},
						  portion( m3, 306.15, l::fromAsset( resources::LiquidMaterial::Seawater ) ) ),
		   "Press grant" );
	tread::Contact touch{};
	touch.count = 1;
	auto& q = touch.patches[0];
	q.cellCm = cell;
	q.rim[0] = { 20, 25, 0 };
	q.rim[1] = { 30, 25, 0 };
	q.outward = { -1, 0 };
	q.lo = -5;
	q.hi = 5;
	q.start = .75f;
	touch.footprintM2 = q.footprintM2 = .01;
	q.sweptM3 = .01 * .002;
	q.moment = { 0, 0, -.0175f };
	rf::Flights flights;
	auto full = water;
	auto press = [&]( StreetFilm& film, rf::Flights& batch ) {
		tread::Result r{};
		uint64_t serial = 0;
		tread::press( film, batch, touch, resources::TreadResponse::Welted.data, 1.5f, 9.81f, 7, serial, r );
		return r;
	};
	const auto result = press( water, flights );
	check( result.pairs == 1 && flights.active().size() == 2, "Measured boot failed to lift" );
	const auto paid = water.inventory().ejected;
	check( paid.massKg > 0. && paid.saltKg > 0. && paid.enthalpyJ > 0., "Mobile heat omitted" );
	same( flights.account().thermal.fromFilm, paid, "Press charged flight twice" );
	same( flights.active()[0].water.held, paid.portion( .5 ), "First rim" );
	same( flights.active()[1].water.held, paid.portion( .5 ), "Second rim" );
	same( water.inventory().residual(), {}, "Press film ledger" );
	rf::Flights refuse;
	auto packet = jet();
	while ( refuse.active().size() + packet.strands <= rf::Flights::capacity )
		check( refuse.admit( packet, {} ), "Premature saturation" );
	const auto occupied = refuse.active().size();
	const auto denied = press( full, refuse );
	check( denied.blocked == 1 && !denied.pairs && refuse.active().size() == occupied, "One rim escaped" );
	same( full.inventory().ejected, {}, "Denied lift spent charge" );
	same( refuse.account().thermal.fromFilm, {}, "Denied carrier took credit" );
	std::printf( "Pressure lift %.8g kg retained salt %.8g kg and %.8g J\n", paid.massKg, paid.saltKg,
				 paid.enthalpyJ );
}
} // namespace
int main() {
	std::setbuf( stdout, nullptr );
	rain();
	adhesion();
	denial();
	deliverWarmRunoff();
	mobile();
	std::printf( "Roof charged tests passed, storage %zu B, parcel %zu B per carrier\n", sizeof( rf::Storage ),
				 sizeof( rf::Parcel ) );
	return 0;
}
