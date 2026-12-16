#include "City.hpp"
#include "Physics/StreetFilm.hpp"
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
	weather::Sky sky{};
	uint64_t date{};
	uint64_t weatherDate() const { return date; }
	void when( unsigned second, bool trial = false ) {
		date = uint64_t( second ) * SimulationHz;
		sky = weather::Sky::at( date, trial );
	}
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
void weatherStep( StreetFilm& film, Gullies& g, double rate, bool reverse = false, float wind = 1 ) {
	weather::Exposure e;
	e.airC = 18;
	e.rain = std::clamp( float( rate / FOrraPrecipitation::Profile.data.peakMmPerHour ), 0.f, 1.f );
	e.relativeHumidity = .74f;
	e.windMps = { wind, 0, 0 };
	field::Column c;
	c.condition( { e.windMps, { 0, 0, -9.80665f }, e.rain, 0, 0, e.airC, e.relativeHumidity, .5f } );
	film.setWeather( e, { 0, 0, -9.80665f }, 291.15, surface_flux::Rain{ rate }, &c );
	for ( int i = 0; i < StreetFilm::intervals; i++ )
		film.step( Cycle{ reverse }, g );
}

namespace st = pavement::storm;
constexpr V3 down = { 0, 0, -9.80665f };
void clockAt( V2 p ) {
	double peak = 0.;
	for ( int t : { 0, 44, 74, 81, 90, 104, 110, 118, 185, 205, 295, 314, 359, 360, 2180 } ) {
		const uint64_t end = uint64_t( t ) * SimulationHz;
		double amount = 0;
		for ( uint64_t date = end - end % st::cycle; date < end; ++date ) {
			auto c = weather::Sky::at( date ).outside( { p.x, p.y, 0 } );
			amount += double( FOrraPrecipitation::ReceivedKgM2S( c.liquid() ) ) / SimulationHz;
		}
		st::Window w( end, false, down, resources::StreetFlow::Setts.data.dryingScale );
		const auto q = w.at( p );
		peak = std::max( peak, std::abs( 1000 * q.rainM - amount ) );
		near( 1000 * q.rainM, amount, .002, "Antecedent vs each authored tick" );
		near( q.heldM + q.evaporatedM, q.rainM, 1.e-13, "Unbalanced weather window" );
		if ( t == 104 || t == 81 || t == 90 || t == 118 || t == 314 || t == 2180 )
			std::printf(
				"World %.2f %.2f at %d s, %.8f mm forecast, %.8f mm full, %.8f mm retained before storage\n",
				p.x, p.y, t, 1000 * q.rainM, amount, 1000 * q.heldM );
		if ( t == 2180 )
			near( q.heldM, 0., 1.e-12, "Unexpected rain on clear approach" );
		if ( t == 104 ) {
			check( q.heldM > 0 && q.kelvin( l::atmospherePa ) > 245, "Bad historic rain medium" );
			if ( p.x == 10435 )
				near( amount, 2.965747, .001, "Quay storm control" );
			check( st::Window( end, true, down, 1 ).at( p ).rainM == 0, "Injected test precipitation" );
			check( st::Window( end, false, V3{ 0, 0, 0 }, 1 ).at( p ).rainM == 0,
				   "Rain crossed unforced collector" );
		}
	}
	std::printf( "Maximum clock error %.8f mm\n", peak );
}
double phase( int sign, int t, bool shade = false, bool closed = false, int n = 8, float partial = 0 ) {
	BasinFixture street( sign );
	street.when( t );
	street.closed = closed;
	Cover cover{ {}, street.centre, shade, partial };
	auto f = fresh(), other = fresh();
	Gullies g;
	f.setForecastDomain( street, cover, {}, down, Cycle{}, n );
	other.setForecastDomain( street, cover, {}, down, Cycle{ true }, n );
	check( f.digest() == other.digest(), "Cold settlement depends on row order" );
	const auto b = f.balance();
	auto a = f.antecedent();
	mass( f, g );
	near( a.errorM3(), 0., 1.e-10, "Uncharged incident rain" );
	near( a.initialM3, b.initialM3, 1.e-10, "Forecast differs from actual film" );
	const bool empty = shade || t == 0 || t == 2180;
	if ( empty )
		check( b.storedM3 == 0 && a.rainM3 == 0, "False wetting" );
	else
		check( a.rainM3 > 0 && a.initialM3 > 0, "Uncharged exposed approach" );
	check( ( a.bypassM3 > 0 ) == ( !closed && !empty ), "Aperture transfer" );
	std::printf( "side %+d n%d t%d shade%d open m2 %.2f L gross %.9f vapor %.9f grille %.9f stored %.9f pore "
				 "%.9f mobile %.9f infiltrated %.9f\n",
				 sign, n, t, shade, b.exposedM2, 1000 * a.rainM3, 1000 * a.vaporM3, 1000 * a.bypassM3,
				 1000 * b.storedM3, 1000 * b.poreM3, 1000 * b.mobileM3, 1000 * b.infiltratedM3 );
	const auto digest = f.digest();
	street.when( t + 1 );
	f.setForecastDomain( street, cover, {}, down, Cycle{}, n );
	check( f.digest() == digest, "Reapplied weather over resident ground" );
	V3 next = { 100, -100, 0 };
	cover.origin = next;
	f.setForecastDomain( street, cover, next, down, Cycle{}, n );
	near( f.antecedent().rainM3, a.rainM3, 1.e-11, "Reapplied weather on shared support" );
	near( f.balance().storedM3, b.storedM3, 1.e-11, "Lost water after survey moved" );
	if ( shade ) {
		cover.wall = false;
		f.setForecastDomain( street, cover, next, down, Cycle{}, n );
		near( f.balance().storedM3, 0, 0, "Removed shelter charged prior rain" );
	}
	mass( f, g );
	return b.mobileM3;
}
void live( bool measured, bool trial ) {
	BasinFixture street( 1 );
	street.when( 0, trial );
	Cover cover{ {}, street.centre, false, 100 };
	Gullies g;
	auto f = fresh();
	f.setForecastDomain( street, cover, {}, down, Cycle{} );
	if ( measured )
		weatherStep( f, g, 25.2 );
	else {
		weather::Exposure e;
		e.airC = 18;
		e.rain = 1;
		e.relativeHumidity = .74f;
		e.windMps = { 1, 0, 0 };
		field::Column column;
		column.condition( { e.windMps, down, e.rain, 0, 0, e.airC, e.relativeHumidity, .5f } );
		f.setWeather( e, down, 291.15, {}, &column );
		for ( int j = 0; j < StreetFilm::intervals; ++j )
			f.step( Cycle{}, g );
	}
	mass( f, g );
	auto b = f.balance();
	double want = b.exposedM2 * 25.2 / 3600000. * StreetFilm::intervals / SimulationHz *
				  ( ( measured || trial ) ? 1. : st::scale );
	near( b.incidentM3, want, 1.e-10, "Live, measured or trial clock mismatch" );
}
// Exercise every representable address of the strike quadrature, not
// only the random subset which happened to receive a drop this tick.
void footprint() {
	unsigned readings = 0, crossed = 0;
	double worst = 0;
	for ( int n : { 2, 4, 6, 8 } ) {
		pavement::Bed::Raster raster( n );
		pavement::RainBed probe;
		for ( V2 low : { V2{ 100, 100 }, V2{ 550, 400 }, V2{ 10400, 2900 }, V2{ 140000, -10000 },
						 V2{ -140000, 10000 }, V2{ -1250, -450 } } ) {
			raster.survey( low, &probe );
			for ( int i = 0; i < n * n; ++i ) {
				const V2 centre{ float( i % n ), float( i / n ) };
				for ( unsigned bits = 0; bits < 1024; ++bits ) {
					const V2 offset = ( V2{ float( bits & 31u ), float( bits >> 5 ) } + .5f ) / 32.f;
					const V2 world = low + ( centre + offset ) * ( 50.f / n );
					const auto z = probe.find( i, world - low );
					check( z.has_value(), "Rain missed a surveyed receiver" );
					const auto exact = street::paviors::bed( world );
					const auto error = std::abs( *z - double( exact ) );
					check( error < 5.e-6, "Reused contact disagrees with the placed triangle" );
					worst = std::max( worst, error );
					++readings;
					if ( i == 0 && probe.find( n * n - 1, world - low ) )
						++crossed;
				}
			}
			check( !probe.find( -1, {} ) && !probe.find( n * n, {} ), "Uncharted strike resolved" );
		}
	}
	pavement::RainBed::Draft draft;
	draft.clear( 2 );
	const auto a = draft.add( { 0, 0, 2 } ), b = draft.add( { 50, 0, 3 } ), c = draft.add( { 0, 50, 4 } );
	draft.include( 0, { a, b, c } );
	for ( int i = 0; i < 1025; ++i )
		draft.add( { .0078125f * i, 25.f, 1.f } );
	const auto d = draft.add( { 25, 0, 2 } );
	const auto e = draft.add( { 50, 0, 2.5f } );
	const auto g = draft.add( { 25, 25, 3 } );
	check( e >= 1024, "Wide index fixture incomplete" );
	draft.include( 1, { d, e, g } );
	pavement::RainBed inspect;
	inspect.bind( draft );
	check( inspect.find( 0, { 5, 15 } ) == inspect.find( 1, { 30, 15 } ) &&
			   inspect.find( 1, { 30, 15 } ) == 2.7f,
		   "Wide rain index selected wrong face" );
	check( !inspect.find( 1, { 49, 22 } ), "Uncovered corner borrowed a face" );
	check( !crossed, "Borrowed a height across a receiver boundary" );
	std::printf( "Rain on %u signed addresses, peak error %.10g cm\n", readings, worst );
}
} // namespace
int main() {
	footprint();
	for ( V2 p : { V2{ 10435, 2911.08f }, V2{ 564, 411 }, V2{ 140000, -10000 }, V2{ -140000, 10000 } } )
		clockAt( p );
	for ( int sign : { -1, 1 } ) {
		phase( sign, 0 );
		phase( sign, 104, true );
		phase( sign, 2180 );
		phase( sign, 104, false, true );
		const double light = phase( sign, 81 ), rising = phase( sign, 90 ), heavy = phase( sign, 104 ),
					 late = phase( sign, 118 );
		check( light < rising && rising < heavy && heavy < late,
			   "Stronger rain did not increase mobile water" );
		for ( int n : { 2, 4, 6, 8 } )
			phase( sign, 104, false, false, n, 120.f );
	}
	for ( bool trial : { false, true } )
		for ( bool measured : { false, true } )
			live( measured, trial );
}
