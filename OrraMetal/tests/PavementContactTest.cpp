#include "Game/City/City.hpp"
#include "Game/Physics/Press.hpp"
#include <cstdio>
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
	auto m = film.transport();
	near( m.errKg(), 0, 1.e-9, "Missing sediment mass" );
	near( m.errM3(), 0, 1.e-12, "Missing air volume" );
	near( m.errJ(), 0, 1.e-8, "Unbalanced impact energy" );
}
void weatherStep( StreetFilm& film, Gullies& g, double rate, bool reverse = false, float wind = 1 ) {
	weather::Exposure e;
	e.airC = 18;
	e.rain = rate > 0 ? 1 : 0;
	e.relativeHumidity = .74f;
	e.windMps = { wind, 0, 0 };
	field::Column c;
	c.condition( { e.windMps, { 0, 0, -9.80665f }, e.rain, 0, 0, e.airC, e.relativeHumidity, .5f } );
	film.setWeather( e, { 0, 0, -9.80665f }, 291.15, surface_flux::Rain{ rate }, &c );
	for ( int i = 0; i < StreetFilm::intervals; i++ )
		film.step( Cycle{ reverse }, g );
}
void supply( StreetFilm& film, V3 p, double m3 ) {
	const double pa = 101325., k = 293.15;
	auto q = l::charge( l::fresh, k, pa, m3 * l::evaluate( l::fresh, k, pa ).densityKgM3 );
	check( film.deposit( p, m3, {}, q ), "Wet station refused" );
}
M4 at( V3 p ) {
	auto m = matrix_identity_float4x4;
	m.columns[3] = simd_make_float4( p, 1.f );
	return m;
}
void path( int sign, int n, bool reverse ) {
	auto scene = BasinFixture( sign );
	scene.closed = true;
	auto cover = Cover{ {}, scene.centre, false, 0.f };
	auto film = fresh(), still = fresh();
	const auto low = scene.centre;
	for ( auto* w : { &film, &still } ) {
		w->setPavedDomain( scene, cover, {}, 0, Cycle{}, n );
		auto dx = 50.f / n;
		// Separate wet edge next to an uncharged width of paving.
		for ( int i = -1; i <= 1; ++i )
			for ( int j = 0; j < 3; ++j ) {
				const auto p = low + V3{ ( i + .5f ) * dx, ( j + .5f ) * dx, 0 };
				supply( *w, p, dx * dx * 1.e-4 * ( j == 1 ? .005 : .001 ) );
			}
	}
	const double area = .0001;
	auto f = tread::Panel{};
	f.points.push_back( V4{ 0, 0, 0, float( area ) } );
	auto read = [&]( V3 a, V3 b ) { return tread::inspect( f, { film, at( a ), at( b ) } ); };
	unsigned bare = 0, wetted = 0, below = 0, offCentre = 0;
	double worst = 0.;
	V3 where{};
	double deepest = 0.;
	const float width = 50.f / n;
	// Include an untouched rim. A sufficiently deep charge may cover
	// every station in the nine supplied faces.
	for ( int j = -4; j < 52; ++j )
		for ( int i = -4; i < 52; ++i ) {
			const V3 p = low + V3{ width * ( i - 16 ) * .0625f, width * j * .0625f, 0 };
			const auto q = film.sample( p );
			check( q.valid, "Invalid street" );
			auto r = read( p + V3{ 0, 0, 6 }, p - V3{ 0, 0, 6 } );
			check( bool( r ), "Sole interval" );
			auto& b = r.value();
			if ( q.depthCm > .00006f ) {
				++wetted;
				below += q.levelCm < 0;
				auto centre = V3{ width * ( std::floor( p.x / width ) + .5f ),
								  width * ( std::floor( p.y / width ) + .5f ), 0 };
				offCentre += !film.sample( centre ).depthCm;
				if ( b.count != 1 )
					fprintf( stderr, "wet %.7f %.7f z %.5f to %.5f count %u\n", p.x, p.y, q.floorCm, q.levelCm,
							 b.count );
				check( b.count == 1, "Lost vertical sole" );
				near( b.footprintM2, area, 1.e-11, "Repeating load on a seam" );
				worst = std::max( worst, std::abs( .01 * q.depthCm - b.patches[0].sweptM3 / b.footprintM2 ) );
				if ( q.depthCm > deepest ) {
					deepest = q.depthCm;
					where = p;
				}
			} else if ( q.floorCm > q.levelCm + .0001f || !q.coverage ) {
				++bare;
				check( !b.count, "Dry surface drew force" );
			}
		}
	printf( "Vertical sign %d n%d samples wet=%u bare=%u off=%u worst=%.9g\n", sign, n, wetted, bare, offCentre,
			worst );
	fflush( stdout );
	check( worst < 2.e-6, "Wet swept volume error" );
	check( wetted && bare, "Missing raised or dry control" );
	if ( sign < 0 && n == 4 )
		check( offCentre && below, "No wet station hidden by centre reading" );
	check( !read( where - V3{ 0, 0, 6 }, where + V3{ 0, 0, 6 } ).value().count, "Pressure on rising sole" );
	check( !read( where + V3{ 0, 0, 6 }, where + V3{ 1, 0, 6 } ).value().count, "Airborne sole" );
	// A single moving quadrature point crosses two wet subcolumns and
	// multiple triangular joints. Independent midpoint integration tracks
	// the time spent below the head and above the actual solid.
	const auto side = reverse ? -1.f : 1.f;
	const auto a = low + V3{ -side * .9f * width, 1.5f * width, 6 };
	const auto b = low + V3{ side * .9f * width, 1.5f * width, -6 };
	const auto q = read( a, b );
	check( q && q.value().count > 0, "Sliding sweep lost" );
	near( q.value().footprintM2, area, 1.e-10, "Mobile contact counted twice" );
	const int scans = 8000;
	double total = 0, ref = 0;
	for ( unsigned i = 0; i < q.value().count; ++i )
		total += q.value().patches[i].sweptM3;
	for ( int j = 0; j < scans; ++j ) {
		auto p = a + ( b - a ) * ( ( j + .5f ) / scans );
		auto s = film.sample( { p.x, p.y, 0 } );
		if ( s.valid && s.depthCm > 0 && p.z > s.floorCm && p.z <= s.levelCm )
			ref += area * .12 / scans;
	}
	near( total, ref, area * .12 * 5. / scans, "Swept intersection" );
	auto d = film.digest();
	const auto cross = read( where + V3{ 0, 0, 6 }, where - V3{ 0, 0, 6 } );
	check( d == film.digest(), "An observation spent the load" );
	uint64_t serial = 0;
	tread::Result r{};
	roof::Flights flight;
	tread::press( film, flight, cross.value(), resources::TreadResponse::Welted.data, .02f, 9.80665f, 998,
				  serial, r );
	check( r.contacts == 1 && !r.pairs && !r.routedM3 && r.pressurePendingJ > 0 &&
			   r.pressurePendingJ <= r.workJ,
		   "Pending pressure" );
	check( film.digest() != d, "Missing disturbance" );
	near( film.balance().storedM3, still.balance().storedM3, 1.e-13, "Impulse synthesized discharge" );
	Gullies empty;
	double distance = 0.;
	for ( int j = 0; j < 3; ++j ) {
		weatherStep( film, empty, 0, reverse, 0 );
		weatherStep( still, empty, 0, !reverse, 0 );
		for ( int u = -2; u <= 2; ++u )
			for ( int v = -2; v <= 2; ++v ) {
				auto p = where + V3{ u * width, v * width, 0 };
				auto s = film.sample( p ), t = still.sample( p );
				distance +=
					std::abs( double( s.depthCm - t.depthCm ) ) + simd_distance( s.velocityMps, t.velocityMps );
			}
	}
	mass( film, empty );
	mass( still, empty );
	printf( "Sign %d n%d count wet %u, bare %u, below datum %u, missed at centre %u, max depth error %.5g m, "
			"swept %.7g vs %.7g m3, %.9g J, response %.9g\n",
			sign, n, wetted, bare, below, offCentre, worst, total, ref, r.pressurePendingJ, distance );
	fflush( stdout );
	check( distance > 1.e-8, "Pressure had no effect" );
}
} // namespace
int main() {
	for ( int sign : { -1, 1 } )
		for ( int n : { 4, 8 } )
			path( sign, n, sign < 0 );
}
