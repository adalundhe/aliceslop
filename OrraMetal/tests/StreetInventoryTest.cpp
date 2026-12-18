#include "Game/Physics/StreetFilm.hpp"
#include "Game/City/City.hpp"
#include <cstdio>
#include <stdexcept>
namespace {
using namespace orra;
using namespace orra::physics;
namespace sf = street_film;
namespace l = liquids;
constexpr V3 centre{ 25, 25, 0 }, east{ 75, 25, 0 };
void need( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
void near( double a, double b, double error, const char* why ) {
	if ( !( std::abs( a - b ) <= error ) ) {
		std::fprintf( stderr, "%s %.17g expected %.17g tolerance %.3g\n", why, a, b, error );
		throw std::logic_error( why );
	}
}
struct Street {
	using Matter = City::Matter;
	using Source = City::Source;
	City::Parcel parcel{};
	City::Boundary course{};
	bool roof = false;
	Street() {
		course.centre = { 0, 0, -12 };
		course.half = { 500, 500, 12 };
		course.streetReceiver = true;
		course.matter = Matter::Stone;
	}
	std::span<const City::Parcel> parcels() const { return { &parcel, 1 }; }
	std::span<const City::Outlet> outlets( const City::Parcel& ) const { return {}; }
	template <class Fn> void forEachBoundary( StaticTile tile, const Fn& f ) const {
		if ( simd_all( simd_abs( tile.lowCm() + 50.f ) < 600.f ) )
			f( parcel, 0u, course );
	}
	bool blocked( V3 ) const { return roof; }
};
street::Profile flat( V2 ) {
	return {};
}
StreetFilm field( const Street& city = {}, const l::Fill& fill = l::fills::Temperate ) {
	StreetFilm film( &resources::StreetFlow::Setts, l::Placement{ fill } );
	film.setDomain( city, city, {}, 0, flat );
	return film;
}
void supply( StreetFilm& film, V3 p, double volume, double kelvin, const l::Profile& water = l::fresh,
			 V3 momentum = {} ) {
	const auto boundary = film.read( p );
	need( bool( boundary ), "Ineligible physical street sample" );
	const auto temp = l::evaluate( water, kelvin, boundary.pressurePa );
	const auto q = l::charge( water, kelvin, boundary.pressurePa, temp.densityKgM3 * volume );
	need( film.deposit( p, volume, momentum, q ), "Rejected an aqueous transfer" );
}
void check( const StreetFilm& film, const char* why ) {
	const auto b = film.inventory();
	const auto r = b.residual();
	near( r.massKg, 0., 5.e-11, why );
	near( r.saltKg, 0., 2.e-12, why );
	near( r.enthalpyJ, 0., 3.e-5, why );
	near( film.balance().errorM3(), 0., 4.e-13, why );
	need( b.stored.massKg + 1.e-14 >= b.iceKg && b.stored.saltKg >= 0., "Negative liquid reserve" );
}
void step( StreetFilm& film ) {
	for ( int i = 0; i < StreetFilm::intervals; ++i )
		film.step();
}
void precipitation() {
	const auto t = rainfall::temperature( 30., .5 );
	near( t.kelvin, 295.15, .3, "Wet bulb for dry hot air" );
	need( t.source == rainfall::Source::WetBulb, "Wet bulb origin" );
	near( rainfall::temperature( 15., 1. ).kelvin, 288.15, 1.e-12, "Saturated bulb" );
	const auto low = rainfall::temperature( 30., .5, 65000. );
	need( low.kelvin < t.kelvin, "Pressure-free precipitation" );
	const auto cold = rainfall::temperature( 1., .4 );
	need( cold.kelvin < 273.15 && cold.source == rainfall::Source::SupercooledEstimate, "Supercooling hidden" );
	const auto observed = rainfall::temperature( 20., .85, 100000., 279. );
	need( observed.kelvin == 279. && observed.source == rainfall::Source::Measured, "Instrument ignored" );
	auto a = field(), b = field();
	weather::Exposure weather{};
	weather.airC = 21;
	weather.relativeHumidity = 1;
	weather.rain = 1;
	a.setWeather( weather, earth );
	b.setWeather( weather, earth, 289. );
	near( a.inventory().stored.massKg, 0., 0., "Rain state created a parcel before delivery" );
	step( a );
	step( b );
	const auto expected =
		a.balance().exposedM2 * FOrraPrecipitation::LiquidKgM2S( 1.f ) * StreetFilm::intervals / SimulationHz;
	const auto rain = a.inventory().incident;
	near( rain.massKg, expected, 3.e-12, "Weather time or gravity projection counted twice" );
	near( rain.enthalpyJ, l::charge( l::fresh, 294.15, column.pressurePa, expected ).enthalpyJ, 2.e-6,
		  "Rain mass lost enthalpy" );
	near( b.inventory().incident.massKg, expected, 3.e-12, "Thermometer changed rain mass" );
	need( b.inventory().incident.enthalpyJ < rain.enthalpyJ, "Physical rain thermometer ignored" );
	check( a, "Exposed rain" );
	check( b, "Measured rain" );
	Street roof;
	roof.roof = true;
	auto covered = field( roof );
	covered.setWeather( weather, earth );
	step( covered );
	need( !covered.inventory().incident.massKg, "Shelter charged direct rainfall" );
	std::printf( "Rain bulb %.5f K low pressure %.5f K supercooled %.5f K, %.8g kg\n", t.kelvin, low.kelvin,
				 cold.kelvin, rain.massKg );
}
void phases() {
	auto a = field();
	const auto absent = a.energy( centre, 7. );
	need( !absent.valid && absent.rejectedJ == 7., "Dry heat grant vanished" );
	need( !a.deposit( centre, .001 ), "Unmeasured heat entered a measured cell" );
	supply( a, centre, .001, 293.15 );
	const auto first = a.observe( centre );
	near( first.pool.phase.kelvin, 293.15, 2.e-8, "Initial temperature" );
	const auto cold = a.energy( centre, -7.e5 );
	need( cold.valid && cold.acceptedJ < 0. && cold.rejectedJ < 0. && a.inventory().iceKg > 0.,
		  "Freezing failed to bound heat" );
	const auto ice = a.read( centre );
	near( ice.pool.phase.liquidKg, 0., 1.e-13, "Frozen liquid remained mobile" );
	need( !a.column( centre ).depthM && !a.lift( centre, 1.e-7, []( double, V2, l::Charge ) { return true; } ),
		  "Ice emitted as water" );
	auto force = a.shear( { centre, V3{ 1, 0, 0 }, .003f, .5f, 0, SimulationTick } );
	need( !force.coupledKg && !force.lossJ, "Ice carried liquid shear" );
	check( a, "Frozen inventory" );
	const auto thaw = a.energy( centre, first.pool.held.enthalpyJ - ice.pool.held.enthalpyJ );
	need( thaw.valid && !thaw.rejectedJ, "Melting rejected heat" );
	near( a.read( centre ).pool.phase.kelvin, 293.15, 1.e-7, "Melt did not restore initial state" );
	check( a, "Thawed inventory" );
	const auto boiling = a.energy( centre, 5.e5 );
	need( boiling.valid && boiling.vaporKg > 0. && boiling.vaporJ > boiling.vaporKg * 2.e6,
		  "Boiling consumed no latent heat" );
	check( a, "Boiled inventory" );
	unsigned alerts = 0;
	a.notify( [&]( uint64_t key ) {
		need( key == first.channel, "Mismatched boiling key" );
		++alerts;
	} );
	a.notify( [&]( uint64_t ) { ++alerts; } );
	need( alerts == 1, "Duplicate physical invalidation" );
	const auto final = a.energy( centre, 2.e7 );
	need( final.vaporKg > 0. && final.rejectedJ > 0. && !a.inventory().stored.massKg &&
			  !a.column( centre ).depthM,
		  "Exhausted quantity recreated" );
	check( a, "Exhausted inventory" );
	std::printf( "Phase bound ice %.8g kg, vapor %.8g kg, %.9g J returned\n", ice.pool.phase.iceKg,
				 boiling.vaporKg, final.rejectedJ );
}

void transport() {
	Street city;
	auto a = field( city, l::fills::Coastal );
	supply( a, centre, .001, 305.15, l::fromAsset( resources::LiquidMaterial::Seawater ), V3{ .45f, 0, 0 } );
	supply( a, east, .0005, 280.15 );
	const auto begin = a.inventory();
	need( begin.stored.saltKg > 0., "Seawater lacked salt" );
	auto b = a;
	step( a );
	auto reversed = []( size_t n, const auto& operation ) {
		while ( n )
			operation( --n );
	};
	for ( int j = 0; j < StreetFilm::intervals; ++j )
		b.step( reversed );
	need( a.digest() == b.digest(), "Worker order changed thermal transport" );
	check( a, "Conserved face transfer" );
	const auto after = a.read( east );
	need( after.pool.held.saltKg > 0. && after.pool.phase.kelvin > 280.15 && after.pool.phase.kelvin < 305.15,
		  "Face moved volume without salt and energy" );
	const auto saved = a.observe( centre );
	const auto dryKey = a.observe( V3{ -75, -25, 0 } ).channel;
	need( dryKey && dryKey != saved.channel, "Signed address alias" );
	const V3 shift{ 100, -100, 0 };
	a.setDomain( city, city, shift, 0, flat );
	const auto back = a.read( centre - shift );
	need( saved.channel == back.channel && sf::sameCharge( saved.pool.held, back.pool.held ),
		  "Signed rebase lost a reservoir" );
	unsigned seen = 0;
	a.notify( [&]( uint64_t key ) {
		if ( key == dryKey || key == saved.channel )
			++seen;
	} );
	need( seen == 2, "Loaded dry and wet subscriptions lost at rebase" );
	const auto p = centre - shift;
	const auto beforeLift = a.inventory();
	const auto old = a.digest();
	need( !a.lift( p, 1.e-7, []( double, V2, l::Charge ) { return false; } ) && a.digest() == old,
		  "Denied capacity spent energy" );
	need( !a.lift( p, 1.e-7, []( double, V2 ) { return true; } ) && a.digest() == old,
		  "Legacy sink consumed measured charge" );
	l::Charge removed;
	need( a.lift( p, 1.e-7,
				  [&]( double volume, V2, l::Charge q ) {
					  removed = q;
					  return volume > 0.;
				  } ),
		  "Measured lift missing" );
	const auto ledger = a.inventory();
	near( ledger.ejected.massKg, removed.massKg, 1.e-15, "Repeated mass debit" );
	near( ledger.ejected.saltKg, removed.saltKg, 1.e-15, "Repeated salt debit" );
	near( beforeLift.stored.enthalpyJ - ledger.stored.enthalpyJ, removed.enthalpyJ, 1.e-9,
		  "Lift thermal debit" );
	check( a, "Measured lift" );
	std::printf( "Cell transfer %.8g kg salt, %.7g K, charged %.9g J lift\n", after.pool.held.saltKg,
				 after.pool.phase.kelvin, removed.enthalpyJ );
}
void mobility() {
	auto cold = field(), hot = field();
	supply( cold, centre, .001, 276.15 );
	supply( hot, centre, .001, 343.15 );
	const auto a = cold.column( centre ), b = hot.column( centre );
	need( a.viscosityPaS > b.viscosityPaS && a.tensionNm > b.tensionNm && a.densityKgM3 > b.densityKgM3,
		  "Constant material response" );
	const sf::Shear contact{ centre, { 1, 0, 0 }, .014f, 1.5f, .4f, SimulationTick };
	const auto slow = cold.shear( contact ), fast = hot.shear( contact );
	need( slow.coupledKg > 0. && fast.coupledKg > 0. && slow.filmNs.x > fast.filmNs.x,
		  "Shear ignored viscosity" );
	check( cold, "Cold shear" );
	check( hot, "Hot shear" );
	auto joined = field();
	supply( joined, centre, .001, 328.15, l::fromAsset( resources::LiquidMaterial::Seawater ) );
	supply( joined, east, .0003, 280.15 );
	const auto total = joined.inventory();
	const auto starting = joined.read( east ).pool.phase.kelvin;
	const auto squeezed = joined.squeeze( { centre, { 49.9f, 25, 0 }, .01, 2.e-5, 1., 9.81f, SimulationTick } );
	need( squeezed.routedM3 > 0. && squeezed.workJ <= 1. && joined.read( east ).pool.phase.kelvin > starting,
		  "Pressure crossing lost heat" );
	near( joined.inventory().stored.saltKg, total.stored.saltKg, 2.e-12, "Pressure crossing lost salt" );
	check( joined, "Pressure" );
	auto air = field();
	supply( air, centre, .0004, 318.15 );
	weather::Exposure weather{};
	weather.airC = 12;
	weather.relativeHumidity = .5;
	weather.windMps = { 1, 0, 0 };
	air.setWeather( weather, earth );
	step( air );
	const auto evaporation = air.inventory();
	need( evaporation.vaporKg > 0. && evaporation.vaporJ > 0. && evaporation.heatJ < 0.,
		  "Gas lost thermal direction" );
	check( air, "Gas exchange" );
	std::printf( "Measured shear %.9g vs %.9g Ns, gas %.8g kg and %.9g J\n", slow.filmNs.x, fast.filmNs.x,
				 evaporation.vaporKg, evaporation.vaporJ );
}
} // namespace
int main() {
	std::setbuf( stdout, nullptr );
	try {
		precipitation();
		phases();
		transport();
		mobility();
		std::printf( "Street inventory passed. Pool %zu B, frame %zu B\n", sizeof( sf::Pool ),
					 sizeof( StreetFilm ) );
		return 0;
	} catch ( const std::exception& error ) {
		std::fprintf( stderr, "Street inventory failure %s\n", error.what() );
		return 1;
	}
}
