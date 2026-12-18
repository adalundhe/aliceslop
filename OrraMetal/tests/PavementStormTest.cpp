#include "Game/City/City.hpp"
#include "Game/Physics/StreetFilm.hpp"
#include <cstdio>
#include <cstring>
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
// An arrival during a storm gets the same rain column as play.
// Contact and drying still have only the elapsed simulation interval.
void doseClocks( V2 p ) {
	const float dry = resources::StreetFlow::Setts.data.dryingScale;
	constexpr uint64_t start = st::cycle;
	for ( uint64_t tickCount : { 74u * SimulationHz + 3u, 104u * SimulationHz + 17u, 187u * SimulationHz,
								 314u * SimulationHz + 1u } ) {
		const auto end = start + tickCount;
		double depth = 0, aged = 0, evap = 0;
		for ( uint64_t i = start; i < end; ++i ) {
			const auto a = weather::Sky::at( i ).outside( { p.x, p.y, 0 } );
			const auto rate =
				surface_flux::supply( a.liquid(), a.airC, a.relativeHumidity, a.windMps, down, dry );
			depth += rate.rainMps * st::scale / SimulationHz;
			const double lost = std::min( depth, rate.dryMps / SimulationHz );
			depth -= lost;
			evap += lost;
			aged = depth > 0 ? aged + 1. / SimulationHz : 0.;
		}
		const auto exact = st::Window( end, false, down, dry, 1 ).at( p );
		near( exact.heldM, depth, 1.e-12, "Arrival retained dose differs from simulated ticks" );
		near( exact.evaporatedM, evap, 1.e-12, "Arrival stretched evaporation" );
		near( exact.contactSeconds, aged, 1.e-8, "Arrival stretched absorption" );
		check( exact.contactSeconds <= double( tickCount ) / SimulationHz + 1.e-8,
			   "Pavement older than weather window" );
		const auto coarse = st::Window( end, false, down, dry ).at( p );
		near( coarse.heldM, depth, .000002, "Batched arrival differs from simulated ticks" );
		if ( depth > 1.e-5 )
			near( coarse.contactSeconds, aged, .51, "Batched arrival stretched contact" );
	}
}
void clockAt( V2 p ) {
	doseClocks( p );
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
// The two traversals visit the same surveyed pages in opposite order.
// Include a wet start, both outlet states and a forcing reversal so a
// stale handoff cannot hide behind a dry or motionless case.
void exchangeOrder( int sign, int n ) {
	BasinFixture street( sign );
	street.when( 104 );
	Cover cover{ {}, street.centre, false, 100 };
	auto a = fresh(), b = fresh();
	a.setForecastDomain( street, cover, {}, down, Cycle{}, n );
	b.setForecastDomain( street, cover, {}, down, Cycle{ true }, n );
	Gullies left, right;
	std::vector<V4> p( a.words() ), q( b.words() );
	check( p.size() == q.size() && a.balance().mobileM3 > 0, "Missing wet dispatch control" );
	const double peak = FOrraPrecipitation::Profile.data.peakMmPerHour;
	for ( int i = 0; i < 6; ++i ) {
		left.closed = right.closed = i == 1 || i == 2;
		const double rain = ( i == 0 || i == 3 ) ? peak : 0.;
		const float wind = i < 3 ? 1.f : -1.f;
		weatherStep( a, left, rain, false, wind );
		weatherStep( b, right, rain, true, wind );
		mass( a, left );
		mass( b, right );
		check( a.digest() == b.digest(), "Exchange order changed the street state" );
		for ( int gate = 0; gate < 2; ++gate )
			near( left.ledger[gate], right.ledger[gate], 0., "Exchange order changed a gully receipt" );
		check( a.pack( p ) == p.size() && b.pack( q ) == q.size(), "Short wet dispatch packet" );
		check( std::memcmp( p.data(), q.data(), p.size() * sizeof( V4 ) ) == 0,
			   "Exchange order changed a published surface" );
	}
	check( left.received.massKg > 0 && a.balance().incidentM3 > 0, "No weather or active discharge" );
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
// Exercise real ground addresses, every page boundary, and queries on
// either side of a hydraulic grid line. Reading cannot change a charge.
void readers( int sign, int n ) {
	namespace sf = orra::physics::street_film;
	BasinFixture street( sign );
	street.when( 104 );
	street.closed = true;
	auto f = fresh();
	unsigned observed = 0, supported = 0;
	for ( V3 origin : { V3{}, V3{ 100.f * sign, -100.f * sign, 0 } } ) {
		Cover cover{ origin, street.centre, false, 0 };
		f.setForecastDomain( street, cover, origin, down, Cycle{}, n );
		const auto before = f.digest();
		std::vector<V4> data( f.words() );
		check( f.pack( data ) == data.size(), "Packet short" );
		for ( int i = -2 * n; i <= 2 * n; ++i )
			for ( int j = -2 * n; j <= 2 * n; ++j ) {
				const auto base = street.centre + V3{ float( i ) * 50.f / n, float( j ) * 50.f / n, 0 };
				for ( float m : { -.03125f, 0.f, .03125f } ) {
					const auto p = base + V3{ m, -m, 0 };
					const float z = street::paviors::bed( p.xy );
					// A local read starts from the position representable after
					// rebasing. An absolute history query retains the original
					// position instead. Test both against their exact inputs.
					const auto local = p - origin;
					const auto point = local + origin;
					const auto addressZ = street::paviors::bed( point.xy );
					const auto expected = sf::sampleAt( data.data(), local, addressZ );
					const auto sample = f.sample( local );
					if ( !( sample.valid && expected.valid && sample.floorCm == addressZ &&
							sample.depthCm == expected.depthCm && sample.coverage == expected.coverage &&
							sample.levelCm == expected.levelCm && sample.exposedMm == expected.exposedMm &&
							sample.retainedMm == expected.retainedMm ) ) {
						std::fprintf( stderr,
									  "n%d origin %.3f %.3f p %.10g %.10g. candidate %d %.11g %.10g expected "
									  "%d %.11g %.10g raw %.11g\n",
									  n, origin.x, origin.y, p.x, p.y, int( sample.valid ), sample.floorCm,
									  sample.depthCm, int( expected.valid ), addressZ, expected.depthCm, z );
						check( false, "Bed interpolation shifted the wet face or its charge" );
					}
					const auto land = fabrication::paving( p.xy );
					auto grains = f.surfaceGrains( p, land.body.material );
					check( grains.has_value() &&
							   grains->centreCm.z == street::paviors::bed( grains->centreCm.xy ),
						   "Grain assigned to wrong elevation" );
					if ( auto a = f.surfaceHistory( p, land.body.id, land.body.material ) ) {
						check( a->pointCm.z == z, "History changed contact height" );
						++supported;
					}
					++observed;
				}
			}
		const V3 far = street.centre + V3{ 800, 0, 0 };
		const auto ground = fabrication::paving( far.xy );
		check( !f.sample( far - origin ).valid && !f.surfaceGrains( far, ground.body.material ) &&
				   !f.surfaceHistory( far, ground.body.id, ground.body.material ),
			   "Unsupported site received a height" );
		check( f.digest() == before, "Scalar ground reads altered hydraulic state" );
	}
	check( supported > 0, "Missing pore contacts" );
	std::printf( "Readers %d n%d at %u sites, %u registered histories\n", sign, n, observed, supported );
}
} // namespace
int main() {
	footprint();
	for ( int sign : { -1, 1 } )
		for ( int n : { 2, 4, 6, 8 } )
			readers( sign, n );
	for ( V2 p : { V2{ 10435, 2911.08f }, V2{ 564, 411 }, V2{ 140000, -10000 }, V2{ -140000, 10000 } } )
		clockAt( p );
	for ( int sign : { -1, 1 } ) {
		for ( int n : { 2, 4, 6, 8 } )
			exchangeOrder( sign, n );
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
