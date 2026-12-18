#include "Game/Physics/StreetFilm.hpp"
#include "Game/City/City.hpp"
#include <cstdio>
#include <stdexcept>

namespace {
using namespace orra;
using namespace orra::physics;
namespace sf = street_film;
namespace l = liquids;
constexpr V3 g{ 0, 0, -9.81f };

void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
void near( double a, double b, double eps, const char* why ) {
	if ( !( std::abs( a - b ) <= eps ) ) {
		std::fprintf( stderr, "%s %.17g expected %.17g tolerance %.17g\n", why, a, b, eps );
		throw std::logic_error( why );
	}
}
void same( l::Charge a, l::Charge b, const char* why ) {
	near( a.massKg, b.massKg, 3.e-11, why );
	near( a.saltKg, b.saltKg, 2.e-12, why );
	near( a.enthalpyJ, b.enthalpyJ, 2.e-6, why );
}
struct Pair {
	using Matter = City::Matter;
	using Source = City::Source;
	City::Parcel parcel{};
	City::Boundary slab{}, divider{};
	City::Outlet inlet{};
	bool north{}, closed{}, drain{};
	float permeability{};
	Pair( bool alongY, bool wall, float mmH, bool gate = false )
		: north( alongY ), closed( wall ), drain( gate ), permeability( mmH ) {
		slab.centre = point( 0, -10 );
		slab.half = north ? V3{ 24, 49, 10 } : V3{ 49, 24, 10 };
		slab.streetReceiver = true;
		slab.matter = Matter::Stone;
		divider.centre = point( 0, 0 );
		divider.half = north ? V3{ 24, 1, 10 } : V3{ 1, 24, 10 };
		divider.matter = Matter::Stone;
		inlet = { point( 25, 0 ), 9u, 12.f, Source::Drain };
	}
	V3 point( float along, float z = 0 ) const { return north ? V3{ 25, along, z } : V3{ along, 25, z }; }
	std::span<const City::Parcel> parcels() const { return { &parcel, 1 }; }
	std::span<const City::Outlet> outlets( const City::Parcel& ) const { return { &inlet, drain ? 1u : 0u }; }
	template <class Fn> void forEachBoundary( StaticTile tile, const Fn& f ) const {
		if ( !simd_all( simd_abs( tile.lowCm() + 50.f ) < 90.f ) )
			return;
		f( parcel, 0u, slab );
		if ( closed )
			f( parcel, 1u, divider );
	}
	bool blocked( V3 ) const { return false; }
	void bind( StreetFilm& w, V3 shift = {} ) const {
		w.setDomain( *this, *this, shift, 0, [&]( V2 p ) {
			street::Profile bed{};
			bed.permeabilityMmH = ( north ? p.y : p.x ) > 0.f ? permeability : 0.f;
			return bed;
		} );
	}
};
void inspect( const StreetFilm& a ) {
	near( a.balance().errorM3(), 0., 5.e-13, "Volume balance" );
	same( a.inventory().residual(), {}, "Thermal balance" );
}
void step( StreetFilm& w ) {
	for ( int n = 0; n < StreetFilm::intervals; ++n )
		w.step();
}
void fill( StreetFilm& w, V3 p, double depthM, bool thermal, const l::Profile& profile = l::fresh ) {
	const auto m3 = sf::area * depthM;
	if ( thermal ) {
		const auto pa = w.read( p ).pressurePa;
		const auto d = l::evaluate( profile, 293.15, pa );
		const auto q = l::charge( profile, 293.15, pa, d.densityKgM3 * m3 );
		check( w.deposit( p, m3, {}, q ), "Measured delivery" );
	} else
		check( w.deposit( p, m3 ), "Prescribed delivery" );
}
StreetFilm field( const Pair& pair, bool thermal ) {
	StreetFilm w( &resources::StreetFlow::Setts,
				  thermal ? l::Placement{ resources::LiquidFill::Temperate } : l::Placement{} );
	pair.bind( w );
	weather::Exposure sky{};
	sky.airC = 20;
	sky.relativeHumidity = 1;
	w.setWeather( sky, g );
	return w;
}
bool seam( bool north, bool closed, bool thermal ) {
	Pair pair( north, closed, 20137.f );
	auto water = field( pair, thermal );
	const auto a = pair.point( -25 ), b = pair.point( 25 );
	fill( water, a, .0003, thermal );
	fill( water, b, .0003, thermal );
	step( water );
	const auto x = water.column( a ), y = water.column( b );
	check( x.valid && y.valid && x.depthM > 0 && !y.depthM, "Either no sink or no donor" );
	const auto first = water.balance().infiltratedM3;
	near( first, .0003 * sf::area, 1.e-13, "Exhaustion did not happen in one service" );
	const auto active = water.needsStep();
	const auto history = water.digest();
	step( water );
	const auto extra = water.balance().infiltratedM3 - first;
	const auto draw = x.depthM - water.column( a ).depthM;
	near( draw * sf::area, extra, 1.e-13, "Face ledger mismatch" );
	inspect( water );
	std::printf( "Dry edge %c %s %s awake %u adjacent %.11g m3\n", north ? 'N' : 'E', closed ? "wall" : "open",
				 thermal ? "thermal" : "prescribed", unsigned( active ), extra );
	if ( closed ) {
		check( !active && draw == 0. && water.digest() == history, "A wall woke an unrelated donor" );
		return true;
	}
	return active && draw > 0. && extra > 0.;
}
void shift() {
	const Pair pair( true, true, 0.f, true );
	auto a = field( pair, true );
	const auto u = pair.point( -25 ), v = pair.point( 25 );
	fill( a, u, .0003, true );
	fill( a, v, .003, true, l::fromAsset( resources::LiquidMaterial::Seawater ) );
	const auto initial = a.inventory();
	const auto left = a.observe( u ), right = a.observe( v );
	const auto release = a.energy( u, 2.e6 );
	check( release.valid && release.vaporKg > 0. && release.rejectedJ > 0., "Boiling grant" );
	near( release.vaporKg, left.pool.held.massKg, 1.e-12, "Only the funded surface boils" );
	near( a.inventory().vaporKg, release.vaporKg, 1.e-12, "Plume not exported" );
	check( !a.column( u ).depthM, "Empty surface retained free motion" );
	same( a.read( v ).pool.held, right.pool.held, "Vapor credited adjacent receiver" );
	const V3 offset{ -100, 200, 0 };
	auto straight = a;
	step( straight );
	step( a );
	const auto shifted = a.read( v );
	check( a.inventory().drained.massKg > 0. && a.inventory().drained.saltKg > 0.,
		   "Drain carried no material" );
	pair.bind( a, offset );
	const auto reattached = a.read( v - offset );
	check( reattached.channel == right.channel && reattached.epoch > right.epoch,
		   "Shift did not preserve wet identity" );
	check( a.read( u - offset ).channel == left.channel && !a.read( u - offset ).pool.held.massKg,
		   "Dry shift created charge" );
	same( shifted.pool.held, reattached.pool.held, "Shift changed composition" );
	unsigned seen = 0;
	a.notify( [&]( uint64_t channel ) {
		check( channel == right.channel || channel == left.channel, "Wrong signed address" );
		++seen;
	} );
	check( seen == 2, "Subscriptions did not survive detach" );
	step( a );
	step( straight );
	same( a.inventory().drained, straight.inventory().drained, "Shift changed the drain order" );
	check( a.inventory().drained.massKg > 0. && a.inventory().drained.massKg < initial.stored.massKg,
		   "Drain duplicated mass" );
	const auto key = a.observe( u - offset ).channel;
	fill( a, u - offset, .00016, true );
	pair.bind( a );
	check( a.read( u ).channel == key && a.read( u ).pool.held.massKg > 0., "Dry receipt missed old chart" );
	near( a.inventory().vaporKg, release.vaporKg, 2.e-12, "A return grant spent vapor twice" );
	inspect( a );
	std::printf( "Drain carried %.11g kg salt %.11g kg. Vapor exported %.11g kg, %.11g J\n",
				 a.inventory().drained.massKg, a.inventory().drained.saltKg, release.vaporKg, release.vaporJ );
}
void quiet() {
	Pair pair( false, false, 0 );
	auto w = field( pair, true );
	fill( w, pair.point( -25 ), .0003, true );
	fill( w, pair.point( 25 ), .0003, true );
	step( w );
	check( !w.needsStep(), "Unchanged level face remained active" );
	const auto mark = w.digest();
	for ( unsigned i = 0; i < 100; ++i )
		w.step();
	check( mark == w.digest(), "Dormant work" );
	inspect( w );
}
} // namespace
int main() {
	std::setbuf( stdout, nullptr );
	unsigned misses = 0;
	for ( bool thermal : { false, true } )
		for ( bool north : { false, true } )
			for ( bool closed : { false, true } )
				if ( !seam( north, closed, thermal ) )
					++misses;
	shift();
	quiet();
	if ( misses ) {
		std::printf( "Stable donor stranded across %u open faces\n", misses );
		return 42;
	}
	std::puts( "Dry street controls passed" );
	return 0;
}
