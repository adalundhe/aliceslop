#include "Game/Physics/District.hpp"
#include "Game/Physics/BenchFlood.hpp"
#include "Game/Physics/BenchPacket.hpp"
#include <chrono>
#include <string_view>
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

namespace skin = bench_skin;
using Flood = water::BenchFlood;
using Survey = environment::Bench;
using Words = std::array<V4, Flood::wordsPerPage>;
constexpr V3 gravity{ 0, 0, -float( g ) };
void workAndVolume( const Flood& s, const Flood::Balance& ledger ) {
	check( s.digest() == s.auditDigest(), "sparse replay digest diverged" );
	const auto& w = ledger.work;
	check( w.inwardNs + w.wallNs <= w.limitNs + 1.e-10 && w.kineticJ <= w.budgetJ + 1.e-11 &&
			   w.budgetJ <= std::min( w.availableJ, w.normalJ ) + 1.e-11 && w.dissipatedJ >= 0.,
		   "unpaid inward current" );
	near( w.kineticJ + w.dissipatedJ, w.availableJ, 2.e-9, "shelf work" );
	near( ledger.errorM3(), 0., 2.e-10, "external bench volume" );
	near( ledger.errorKg(), 0., 2.e-7, "external bench mass" );
}
void balances( const Flood& s ) {
	const auto ledger = s.balance();
	workAndVolume( s, ledger );
	auto all = ledger.returned;
	all += ledger.mobile;
	all += ledger.parked;
	same( all, ledger.into );
}
void energyIntegral( const water::bench::Curve& cut ) {
	// Independent of the area-centroid formula, integrate V(z) rather
	// than z*A(z). Simpson is exact on every shoulder quadratic.
	const double a = .001, b = .055;
	auto volume = [&]( double z ) { return cut.below( z ).volumeM3; };
	std::vector<double> knots{ a, b };
	for ( const auto& f : cut.raised ) {
		for ( double x : { f.low, f.high } )
			if ( x > a && x < b )
				knots.push_back( x );
	}
	std::sort( knots.begin(), knots.end() );
	double integral = 0.;
	for ( size_t j = 1; j < knots.size(); ++j ) {
		const double l = knots[j - 1], r = knots[j];
		integral += ( r - l ) * ( volume( l ) + 4. * volume( .5 * ( l + r ) ) + volume( r ) ) / 6.;
	}
	const double expected = ( b * volume( b ) - a * volume( a ) - integral ) / ( volume( b ) - volume( a ) );
	near( cut.between( a, b ), expected, 2.e-13, "pressure slice centroid" );
}
void geometry() {
	static_assert( Flood::wordsPerPage == 948 );
	std::array<int, 4> stations{ { 57, 19, 38, 38 } };
	double total = 0., corner = 0.;
	for ( int id = 0; id < skin::wordsPerPage(); ++id ) {
		auto patch = skin::patch( id );
		check( skin::owner( patch.centreCm ) == id, "shared index drift" );
		const double area = double( patch.extentCm.x ) * patch.extentCm.y * .0001;
		total += area;
		if ( id >= skin::before( 4 ) )
			corner += area;
	}
	near( corner, 12.8164, 2.e-6, "open crossing volume area" );
	near( total, 2. * 1.79 * ( 34.2 + 11. + 2. * 22.6 ) + 12.8164, 4.e-5, "missing shoulder width" );
	check( skin::owner( V2{ 3660, 2500 } ) < 0 && skin::owner( V2{ 3721, 2414 } ) < 0 &&
			   skin::owner( V2{ 3901, 2259 } ) < 0,
		   "core or walls duplicated" );
	int checked = 0, partial = 0;
	for ( V3 low : { V3{ 10000, 0, 0 }, V3{ 35000, -10000, 0 } } )
		for ( int r = 0; r < 4; ++r ) {
			check( skin::stations( r ) == stations[r], "run length changed" );
			const auto& arm = Survey::runs[r];
			for ( int side : { -1, 1 } )
				for ( int i = 0; i < skin::stations( r ); ++i ) {
					const auto s = Survey::at( low, arm, float( side ) );
					const double a = skin::stationCm( r, i ), b = skin::stationCm( r, i + 1 );
					const auto crest = water::bench::Crest::survey( s, a, b );
					const water::bench::Curve shape( s, a, b );
					energyIntegral( shape );
					check( !crest.depth( .015f ) && crest.depth( .035f ) > 0., "unpaid flow through stone" );
					double last = 0.;
					for ( double level : { 1.e-7, .001, .01, .02, .027, .029, .032, .06, .2, 1.2 } ) {
						const auto c = shape.below( level );
						const auto stage = shape.level( c.volumeM3 );
						near( stage.levelM, level, 5.e-13, "inverse shelf volume" );
						check( c.volumeM3 > last && stage.fraction > 0. && stage.fraction <= 1.,
							   "shelf curve not monotonic" );
						if ( level < .027 )
							check( stage.fraction < 1., "disconnected stone pocket counted as full" );
						if ( level >= .06 )
							near( stage.fraction, 1., 1.e-12, "submerged bench did not fill" );
						partial += stage.fraction < 1.;
						last = c.volumeM3;
						++checked;
					}
				}
		}
	std::printf( "Survey cells %d area %.9g crossing %.9g curve checks %d fraction<1 %d\n", Flood::wordsPerPage,
				 total, corner, checked, partial );
}
struct CityCase {
	Trial t;
	Flood shelf;
	double solveS{}, peakS{};
	unsigned intervals{};
	void mount( Profile& p ) {
		t.travel( p, p.home() );
		shelf.connect( *t.city, t.local, *t.wet );
		balances( shelf );
	}
	V3 point( const Profile& p, V2 location ) const {
		return V3{ City::block * p.x + location.x, City::block * p.y + location.y, skin::slabCm() } - t.local;
	}
	Flood::Sample at( const Profile& p, int word ) const {
		return shelf.sample( point( p, skin::centreCm( word ) ) );
	}
	void edges( const Profile& p ) const {
		const auto& city = *t.city;
		const auto& wet = *t.wet;
		int count = 0;
		for ( const auto& lot : city.parcels() ) {
			if ( lot.x != p.x || lot.y != p.y )
				continue;
			const auto boundaries = city.boundaries( lot );
			for ( size_t raw = 0; raw < boundaries.size(); ++raw ) {
				const auto& b = boundaries[raw];
				if ( b.matter != City::Matter::Water ||
					 std::abs( b.centre.z - b.half.z - skin::slabCm() ) > .003f || b.half.x == b.half.y )
					continue;
				const auto id = liquidId( city, lot, uint32_t( raw ) );
				const auto g = wet.sectionAt( id );
				if ( g.first < 0 )
					continue;
				const bool x = g.nx > g.ny;
				const int n = x ? g.nx : g.ny;
				std::vector<float> data( 2 * n );
				const auto u = wet.benchLevels( id, x, data );
				check( std::isfinite( u ), "invalid uniform level" );
				for ( int side = 0; side < 2; ++side )
					for ( int i = 0; i < n; ++i ) {
						const int j = x ? side * ( g.ny - 1 ) * g.nx + i : i * g.nx + side * ( g.nx - 1 );
						const auto reference = wet.benchSection( id, j );
						near( data[side * n + i], reference.areaM2 > 0. ? float( reference.stageM ) : 0.f, 0.,
							  "sparse edge omitted a wet column" );
					}
				++count;
			}
		}
		check( count == 4, "real crossing lacks an arm" );
	}
	void checkPage( const Profile& p ) const {
		edges( p );
		Words data{};
		check( shelf.pack( p.x, p.y, data ) == data.size(), "unpacked chart" );
		size_t active = 0;
		for ( int i = 0; i < Flood::wordsPerPage; ++i ) {
			const auto v = data[i];
			const auto here = at( p, i );
			check( here.valid, "unsurveyed resident station" );
			check( v.x >= 0.f && v.w >= 0.f && v.w <= 1.f && std::isfinite( v.x + v.y + v.z + v.w ),
				   "invalid word" );
			near( here.wetFraction, v.w, 0., "wet fraction" );
			near( here.surfaceCm, skin::slabCm() + v.x, 0., "free surface" );
			if ( v.w == 0.f )
				check( !here.wet && !simd_any( v != V4{} ), "dry padding leaked old state" );
			else {
				check( here.wet && here.depthCm > 0.f, "wet centre clipped away" );
				near( here.velocityMps.x, v.y, 0., "west/east speed" );
				near( here.velocityMps.y, v.z, 0., "north/south speed" );
				const auto n = skin::patch( i );
				const V2 q = n.centreCm + .24f * n.extentCm;
				const auto where = shelf.sample( point( p, q ) );
				const auto off = point( p, q );
				const V2 xy = off.xy + ( t.local.xy - V2{ p.x * City::block, p.y * City::block } );
				near( where.surfaceCm, skin::slabCm() + skin::levelCm( data.data(), i, xy ), 0.,
					  "subcell height" );
				++active;
			}
		}
		check( active, "expected a wet chart" );
		check( !shelf.sample( point( p, V2{ 3660, 2500 } ) ).valid, "core double claimed" );
		check( !shelf.sample( point( p, V2{ 1800, 1900 } ) ).valid, "outside corridor" );
	}
	void settle( Profile& p ) {
		t.advance( p );
		auto& water = *t.wet;
		if ( shelf.needsStep( water ) ) {
			const auto start = std::chrono::steady_clock::now();
			shelf.step( water, t.paid, gravity );
			const auto end = std::chrono::steady_clock::now();
			const double elapsed = std::chrono::duration<double>( end - start ).count();
			solveS += elapsed;
			peakS = std::max( peakS, elapsed );
			++intervals;
		}
		if ( water.needsStep( gravity ) ) {
			water.withExchanges( [&]( const FW::Exchange& e ) { t.paid.rain( e ); },
								 [&] {
									 water.step(
										 gravity,
										 []( int count, auto fn ) {
											 for ( int i = 0; i < count; ++i )
												 fn( i );
										 },
										 [&]( const FW::FaceTransfer& edge ) { t.paid.carry( edge ); }, nullptr,
										 [&]( const FW::CurrentTransfer& current ) {
											 t.paid.current( current,
															 []( const auto& ) { return liquids::Portion{}; } );
										 } );
								 } );
			t.paid.finish();
		}
		if ( t.step % SimulationHz == 0 )
			balances( shelf );
	}
	void report( const Profile& p, const char* phase ) {
		balances( shelf );
		t.balance();
		const auto b = shelf.balance();
		std::printf( "%s (%d,%d) step %d paid %.12g m3 returned %.12g m3 mobile %.12g parked %.12g error %.12g "
					 "kg mean %.4f ms peak %.4f ms\n",
					 phase, p.x, p.y, t.step, b.intoM3, b.returnedM3, b.mobileM3, b.parkedM3, b.errorKg(),
					 1.e3 * solveS / std::max( 1u, intervals ), 1.e3 * peakS );
	}
	// A finite set of metered test inlets spans the actual pressure
	// section. The receiver sets its own head. This cannot write shelf
	// depth or an unpaid volume into either solver.
	double meter( const Profile& p, double stageM, double firstCm, double lastCm ) {
		const auto reach = p.route.deep.reach;
		const auto h = t.wet->sectionAt( reach );
		check( h.first >= 0 && h.ny > h.nx && std::abs( h.box.lowCm.z - skin::slabCm() ) < .002f,
			   "wrong lower reach" );
		double result = 0.;
		for ( int i = 0; i < h.ny; ++i ) {
			const double y =
				double( h.box.lowCm.y ) + t.local.y - City::block * p.y + 100. * h.dyM * ( i + .5 );
			if ( y < firstCm || y > lastCm )
				continue;
			for ( int j = 0; j < h.nx; ++j ) {
				water::Mouth m{ reach, i * h.nx + j, 2.5 };
				const auto before = t.wet->upstream( m );
				if ( !before.valid() )
					continue;
				const double v = stageM * before.areaM2 - before.capacityM3;
				if ( v > 0. )
					result += t.receive( m, v, 197 );
				else if ( v < 0. )
					result -= t.withdraw( m, -v, 0., 198 );
			}
		}
		return result;
	}
};

void densityIntegral() {
	using water::bench::Crest;
	const Crest flat{};
	const Crest step{ { .011f, .029f, .044f }, .011f };
	const double a = 999.8, b = 1025.3;
	const auto direct = []( double x, double y, double rx, double ry ) {
		return ( rx * x * x - ry * y * y ) / ( rx * x + ry * y );
	};
	near( flat.densityHead( .08, .08, a, b ), direct( .08, .08, a, b ), 1.e-16, "level density gradient" );
	near( flat.densityHead( .08, .035, a, b ) + ( .08 - .035 ), direct( .08, .035, a, b ), 1.e-16,
		  "unequal hydrostatic pressure" );
	const double high = .081 * std::sqrt( b / a );
	near( flat.densityHead( high, .081, a, b ) + ( high - .081 ), 0., 1.e-16, "balanced unequal wet columns" );
	near( step.densityHead( .09, .09, a, a ), 0., 0., "same material" );
	near( step.densityHead( .09, .09, a, std::nextafter( a, b ) ), 0., 0., "partition roundoff" );
	near( step.densityHead( .09, step.floor, a, b ), 0., 0., "closed lower lip" );
	near( flat.densityHead( .07, 0., a, b ), 0., 0., "dry shelf" );
	near( step.densityHead( .09, .09, a, b, 0., .03 ), 0., 0., "dry displaced carrier" );
	near( flat.densityHead( .08, .08, a, b, .01, .08 ), ( a - b ) * .01 * .08 / ( a * .01 + b * .08 ), 1.e-16,
		  "solid column counted in shared liquid" );
	// Only the first third of this control is wetted on both sides.
	const double x = .041 - step.z[0], y = .021 - step.z[0], z = .041 - step.z[1];
	const double expected = ( a - b ) * 5. * x * y / ( 5. * ( a * x + b * y ) + 8. * a * z );
	near( step.densityHead( .041, .021, a, b ), expected, 1.e-16, "partly open crest" );
	near( step.densityHead( .021, .041, b, a ), -expected, 1.e-16, "reverse wet side" );
	const double shared = step.densityHead( .091, .064, a, b );
	double impulse = 0., area = 0.;
	for ( int i = 0; i < 3; ++i ) {
		const double u = .091 - step.z[i], v = .064 - step.z[i], w = i == 1 ? 8. : 5.;
		impulse += w * ( a * u * u - b * v * v );
		area += w * ( a * u + b * v );
	}
	near( shared + ( .091 - .064 ), impulse / area, 1.e-16, "crest force integral" );
	std::printf( "Density head rectangular %.12g m partial %.12g m full %.12g m\n", direct( .08, .08, a, b ),
				 expected, shared );
}

D::Transfer thermalParcel( double m3, double kelvin ) {
	const double density = liquids::evaluate( fresh, kelvin, liquids::atmospherePa ).densityKgM3;
	return { basin::Cohort::stamped( liquids::charge( fresh, kelvin, liquids::atmospherePa, density * m3 ), 0.,
									 false ),
			 m3 };
}
template <class World> void mixedFace( World& core, Trial& t, bool dry ) {
	if constexpr ( requires( const liquids::Properties& p ) { core.equilibrated( 0, 0, p, 0. ); } ) {
		const auto box = liquids::fill( 981, V3{ -260, 52, -19 }, V3{ -20, 172, -9 }, fresh, 293.15 );
		check( core.setWater( std::span<const FluidBox>( &box, 1 ) ), "paired wet sites" );
		t.paid.connect( core, 0. );
		const auto grid = core.sectionAt( box.id );
		const auto set = [&]( int row, double level, double kelvin ) {
			const water::Mouth m{ box.id, 3 + grid.nx * row, 2. };
			const auto before = core.benchSection( m.reach, m.site );
			near( t.withdraw( m, before.mobileM3, 0., 201 ), before.mobileM3, 0., "reset thermal face" );
			near( core.benchSection( m.reach, m.site ).mobileM3, 0., 0., "zero volume on empty face" );
			const auto law = liquids::evaluate( fresh, kelvin, liquids::atmospherePa );
			if ( level > 0. ) {
				const double volume = level * before.areaM2;
				const auto packet = thermalParcel( volume, kelvin );
				near( t.receive( m, volume, 202, &packet ), volume, 0., "replace thermal face" );
			}
			core.equilibrated( m.reach, m.site, law, 0. );
			return double( float( level ) ) * law.densityKgM3;
		};
		const double a = set( 0, .083, 277.15 );
		const double b = set( 1, dry ? 0. : .142, 353.15 );
		const auto result = core.benchIssue( box.id, 3, V2{ 0, 1 }, .03, .5 );
		const double kg = .5 * double( grid.dxM ) * grid.dyM * ( a + b );
		near( result.dualKg, kg, 1.e-11, "thermal dual face mass" );
		check( result.impulseNs > 0. && result.impulseNs <= .03 && result.kineticJ <= .5,
			   "unfunded mixed face" );
		t.balance();
		std::printf( "Mixed face dry=%d dual %.12g kg impulse %.12g Ns work %.12g J\n", dry, kg,
					 result.impulseNs, result.kineticJ );
	}
}
void mixedFaces() {
	for ( bool dry : { false, true } ) {
		Trial t;
		mixedFace( *t.wet, t, dry );
	}
}

// Isolate shelf pressure with identical initial aperture, stage and
// volume. Disable carrier advection for all three controls. Real mouths
// accept actual paid temperature bands in the flooded +Y channel.
void densityBands( const Trial& t, const Profile& p ) {
	const auto box = t.wet->sectionAt( p.route.deep.reach ).box;
	struct Reading {
		Words opening{};
		double gradient{}, integrated{}, peak{};
	};
	auto solve = [&]( int direction ) {
		Reading r;
		auto core = std::make_unique<FW>();
		check( core->setWater( { &box, 1 } ), "density band reach" );
		const auto grid = core->sectionAt( box.id );
		water::Receipts paid;
		paid.connect( *core, 0. );
		Flood f;
		f.connect( *t.city, t.local, *core );
		const auto sample = [&]( int i, V3 offset ) {
			const auto xy = skin::centreCm( skin::runCell( 3, i, 1, 0 ) );
			return f.sample( V3{ City::block * p.x + xy.x, City::block * p.y + xy.y, skin::slabCm() } -
							 t.local + offset );
		};
		const auto dry = sample( 12, V3{} );
		check( dry.valid && !dry.wet && dry.densityKgM3 == 0., "density on a dry bank" );
		for ( int j = 0; j < grid.ny; ++j ) {
			const water::Mouth m{ box.id, j * grid.nx + grid.nx - 1, 2.5 };
			const double y =
				double( box.lowCm.y ) + t.local.y - City::block * p.y + 100. * grid.dyM * ( j + .5 );
			if ( y < skin::stationCm( 3, 4 ) || y > skin::stationCm( 3, 22 ) )
				continue;
			const auto old = core->upstream( m );
			const double add = .19 * old.areaM2 - old.capacityM3;
			int sign = ( y < skin::stationCm( 3, 13 ) ? 1 : -1 ) * direction;
			if ( y < skin::stationCm( 3, 8 ) || y > skin::stationCm( 3, 18 ) )
				sign = -sign;
			const auto packet = thermalParcel( add, !sign ? 293.15 : sign > 0 ? 277.15 : 353.15 );
			check( add > 0., "unfunded band grant" );
			near( core->receive( m, add, 231 ), add, 0., "thermal band admission" );
			paid.paid( m.reach, m.site, packet.parcel, add, true );
		}
		for ( int i = 0; i < 14; ++i ) {
			f.step( *core, paid, gravity );
			balances( f );
			const auto a = sample( 12, V3{} ), b = sample( 13, V3{} );
			check( a.wet && b.wet && a.densityKgM3 > 0. && b.densityKgM3 > 0., "dry witness on paid front" );
			if ( i == 0 ) {
				check( f.pack( p.x, p.y, r.opening ) == r.opening.size(), "thermal opening page" );
				r.gradient = a.densityKgM3 - b.densityKgM3;
			}
			const double velocity = .5 * ( a.velocityMps.y + b.velocityMps.y );
			r.integrated += velocity / SimulationHz;
			r.peak = std::max( r.peak, std::abs( velocity ) );
		}
		const auto before = sample( 12, V3{} );
		const V3 shift{ -5000, 10000, 0 };
		core->shift( shift );
		f.shift( shift );
		const auto after = sample( 12, shift );
		near( after.densityKgM3, before.densityKgM3, 0., "density changed across rebase" );
		balances( f );
		const auto ledger = paid.check( *core );
		check( ledger.maxMismatch < 1.e-10 && std::abs( ledger.massError ) < 2.e-7 &&
				   std::abs( ledger.energyError ) < .02,
			   "density budget diverged" );
		return r;
	};
	const auto neutral = solve( 0 ), direct = solve( 1 ), reverse = solve( -1 );
	for ( size_t i = 0; i < neutral.opening.size(); ++i )
		check( !simd_any( neutral.opening[i] != direct.opening[i] ) &&
				   !simd_any( neutral.opening[i] != reverse.opening[i] ),
			   "density propelled a dry front" );
	std::printf(
		"Thermal shelf %d,%d gradients %.9g %.9g %.9g kg/m3 integrated %.12g %.12g %.12g m peak %.12g m/s\n",
		p.x, p.y, neutral.gradient, direct.gradient, reverse.gradient, neutral.integrated, direct.integrated,
		reverse.integrated, std::max( direct.peak, reverse.peak ) );
	check( direct.gradient > 0. && reverse.gradient < 0., "thermal side failed to reverse" );
	check( direct.integrated > neutral.integrated && reverse.integrated < neutral.integrated,
		   "wet pressure ignored thermal orientation" );
}

// Follow every interval of the charged service history. Observations
// are independent of the path that participates in the pressure solve.
struct SupportHistory {
	int seen{}, wet{}, dry{}, isolated{}, steep{}, screened{}, shifted{}, seam{}, slabOnly{};
	float maxSlope{}, gapCm{};
	uint64_t mark{};
	void read( const CityCase& c, const Profile& p, const Words& words, V3 at, bool detail ) {
		const auto& f = c.shelf;
		const auto q = f.witness( at, gravity, c.t.now() );
		const auto centre = V3{ City::block * p.x, City::block * p.y, 0 };
		const V2 xy = at.xy + ( c.t.local - centre ).xy;
		const int j = skin::owner( xy );
		check( j >= 0 && q.available() && q.site == j, "no owned shelf support" );
		const auto s = f.sample( at );
		const auto top = skin::levelCm( words.data(), j, xy ) + skin::slabCm();
		near( top, s.surfaceCm, 0., "packed level changed" );
		check( q.bedCm >= q.stoneCm && q.stoneCm >= skin::slabCm(), "buried hydraulic bed" );
		if ( detail ) {
			using B = environment::Bench;
			const auto arm = B::at( centre, B::runs[3], 1.f );
			const auto cut = arm.atCm( xy.y );
			const auto u = xy.x - skin::crossX();
			const float stone = cut.heightCm( u );
			float bed = stone;
			for ( size_t k = 0; k < cut.count; ++k )
				if ( u < cut.points[k].x )
					bed = std::max( bed, cut.points[k].y );
			near( q.stoneCm, skin::slabCm() + stone, 0., "raked section triangle" );
			near( q.bedCm, skin::slabCm() + bed, 0., "connected wet support" );
			for ( size_t k = 1; k < cut.count; ++k ) {
				const auto a = cut.points[k - 1], b = cut.points[k];
				if ( a.x < u && u < b.x ) {
					const float slope = std::abs( ( b.y - a.y ) / ( b.x - a.x ) );
					maxSlope = std::max( maxSlope, slope );
					if ( slope > 1.f )
						++steep;
				}
			}
			gapCm = std::max( gapCm, q.bedCm - q.stoneCm );
			if ( q.bedCm > q.stoneCm )
				++screened;
		}
		const bool supported = words[j].w > 0.f && top > q.bedCm;
		const auto light = f.support( at );
		check( light.available() && light.site == q.site && light.parcel == q.parcel &&
				   light.stoneCm == q.stoneCm && light.bedCm == q.bedCm && light.surfaceCm == top &&
				   light.funded() == supported && !light.wet() && !light.intersects(),
			   "support read mismatch" );
		const float lo = q.bedCm - 7.f, hi = top + 13.f;
		check( !light.overlapCm( hi, lo ) && !light.fraction( hi, lo ) && !light.overlapCm( lo, lo ) &&
				   !light.fraction( hi, hi ) && !light.overlapCm( NAN, hi ) &&
				   !light.overlapCm( lo, INFINITY ) && !light.fraction( -INFINITY, hi ),
			   "invalid projected interval" );
		if ( !supported ) {
			check( !light.columnCm && !light.depthCm && !light.overlapCm( lo, hi ) &&
					   !light.fraction( lo, hi ) && !light.intersects( 1.e4f ),
				   "unpaid shelf projected as wet" );
			check( !q.water.valid && !q.wet() && !q.intersects( 200.f ) && q.water.mobileDepthM == 0. &&
					   q.water.densityKgM3 == 0.f,
				   "unfunded station became wet" );
			++dry;
			return;
		}
		++wet;
		const float mid = .5f * ( top + q.bedCm );
		near( light.columnCm, top - q.bedCm, 0., "funded support thickness" );
		near( light.depthCm, top - at.z, 0., "air gap sign" );
		near( light.overlapCm( lo, hi ), top - q.bedCm, 0., "whole column" );
		near( light.overlapCm( lo, mid ), mid - q.bedCm, 0., "lower clamp" );
		near( light.overlapCm( mid, hi ), top - mid, 0., "upper clamp" );
		near( light.fraction( q.bedCm, top ), 1., 0., "full vertical immersion" );
		near( light.fraction( lo, hi ), double( top - q.bedCm ) / ( hi - lo ), 6.e-8, "partial immersion" );
		check( !light.overlapCm( top, hi ) && !light.overlapCm( lo, q.bedCm ) &&
				   !light.fraction( q.stoneCm, q.bedCm ),
			   "stone or dry gap credited" );
		const auto supportAt = [&]( float z ) {
			auto pose = at;
			pose.z = z;
			return f.support( pose );
		};
		const auto below = supportAt( std::nextafter( q.bedCm, -INFINITY ) );
		check( !below.wet() && !below.intersects( 99.f ) && below.funded() &&
				   below.overlapCm( lo, hi ) == light.columnCm,
			   "strict point promoted by interval" );
		check( supportAt( q.bedCm ).wet() && supportAt( q.bedCm ).intersects() && !supportAt( top ).wet() &&
				   supportAt( top ).intersects(),
			   "support equality" );
		const auto& w = q.water;
		check( w.valid && !q.wet() && !q.intersects(), "free air interpreted as immersed" );
		near( w.surfaceCm, top, 0., "different support in 3D" );
		near( w.mobileDepthM, .01 * ( double( top ) - q.bedCm ), 1.e-15, "supported layer height" );
		near( w.densityKgM3, float( s.densityKgM3 ), 0., "supported mass density" );
		check( w.temperatureK > 0. && w.material && w.tensionNm > 0. && w.viscosityPaS > 0.,
			   "unresolved thermal character" );
		check( w.currentMps.x == words[j].y && w.currentMps.y == words[j].z && w.currentMps.z == 0.f,
			   "different hydraulic velocity in packed page" );
		const auto d = skin::gradient( words.data(), j );
		near( simd_length( q.normal - simd_normalize( V3{ -d.x, -d.y, 1 } ) ), 0., 2.e-6, "surface normal" );
		if ( d.x != 0.f || d.y != 0.f )
			++shifted;
		const auto slice = [&]( float z ) {
			auto pos = at;
			pos.z = z;
			return f.witness( pos, gravity, c.t.now() );
		};
		const auto surface = slice( top ), bottom = slice( q.bedCm );
		check( surface.water.valid && !surface.wet() && surface.intersects() && surface.water.depthCm == 0.f &&
				   surface.water.gaugePa == 0.,
			   "surface equality" );
		check( bottom.wet() && bottom.intersects() && bottom.water.gaugePa > 0. &&
				   bottom.water.pressurePa > w.pressurePa &&
				   bottom.water.localDensityKgM3 >= w.localDensityKgM3,
			   "missing paid head at actual bed" );
		check( !slice( std::nextafter( q.bedCm, -INFINITY ) ).water.valid, "liquid through stone" );
		const auto above = slice( top + 2.f );
		const auto gap = -above.water.depthCm;
		check( !above.intersects( std::nextafter( gap, 0.f ) ) && above.intersects( gap ) &&
				   !above.intersects( -1.f ) && !above.intersects( INFINITY ),
			   "vertical sole extent" );
		if ( q.stoneCm < q.bedCm ) {
			check( !slice( q.stoneCm ).water.valid, "flood appeared in disconnected wedge" );
			++isolated;
		}
		auto foot = at;
		foot.z = q.bedCm;
		if ( !c.t.wet->sample( foot ).valid )
			++slabOnly;
	}
	void record( const CityCase& c, const Profile& p ) {
		const auto& f = c.shelf;
		check( c.t.step == seen, "missing support interval" );
		++seen;
		const auto before = f.digest(), revision = f.revision();
		Words data{};
		check( f.pack( p.x, p.y, data ) == data.size(), "partial support packet" );
		const int j = skin::runCell( 3, 12, 1, 0 );
		const V2 xy = skin::centreCm( j );
		const auto point = [&]( V2 v ) {
			auto pt = c.point( p, v );
			pt.z += 100.f;
			return pt;
		};
		if ( seen == 1 || seen == 519 || ( data[j].w == 1.f && !mark ) ) {
			std::vector<V4> directory( skin::capacity );
			const auto offset = c.t.local + V3{ -250, 330, -45 };
			const auto used = skin::pack( f, directory, offset );
			const V2 address{ float( p.x ), float( p.y ) };
			const auto* row = skin::lookup( directory.data(), address );
			check( row && row + data.size() <= directory.data() + used, "absent packed witness" );
			for ( size_t k = 0; k < data.size(); ++k )
				check( !simd_any( row[k] != data[k] ), "unstable packed support" );
			const auto height = skin::levelCm( row, j, xy ) + skin::slabCm() - offset.z;
			const auto w = f.witness( point( xy ), gravity, c.t.now() );
			if ( w.water.valid ) {
				near( w.water.surfaceCm + c.t.local.z - offset.z, height, .00013, "wrong render origin" );
				auto bed = point( xy );
				bed.z = w.bedCm;
				const auto weightless = f.witness( bed, V3{}, c.t.now() );
				check( weightless.water.valid && weightless.water.gaugePa == 0. &&
						   weightless.water.mobileDepthM == w.water.mobileDepthM,
					   "zero gravity changed stock" );
			}
			auto bad = point( xy );
			bad.z = NAN;
			check( !f.support( bad ).available() && !f.support( bad ).overlapCm( -1024, -950 ) &&
					   !f.witness( bad, gravity, c.t.now() ).available() &&
					   !f.witness( point( xy ), gravity, -1. ).available(),
				   "unavailable observation" );
		}
		read( c, p, data, point( xy ), false );
		read( c, p, data, point( V2{ skin::crossX() + 65.9f, xy.y } ), true );
		read( c, p, data, point( skin::centreCm( j + 1 ) ), false );
		for ( int side : { -1, 1 } )
			read( c, p, data, point( skin::centreCm( skin::cornerCell( side, side, 0, 0 ) ) ), false );
		auto cross = point( V2{ skin::crossX() + skin::innerCm(), xy.y } );
		check( !f.support( cross ).available() && !f.witness( cross, gravity, c.t.now() ).available(),
			   "core boundary double claimed" );
		cross.x += .125f;
		check( f.witness( cross, gravity, c.t.now() ).available(), "missed first owned support" );
		cross.x += skin::outerCm() - skin::innerCm();
		check( !f.support( cross ).available() && !f.witness( cross, gravity, c.t.now() ).available(),
			   "outside wall double claimed" );
		const auto left = f.witness( point( V2{ xy.x, skin::parcelCm() - .125f } ), gravity, c.t.now() );
		const auto right = f.witness( point( V2{ xy.x, skin::parcelCm() } ), gravity, c.t.now() );
		if ( left.water.valid && right.water.valid ) {
			check( left.parcel != right.parcel &&
					   left.site == skin::runCell( 3, skin::stations( 3 ) - 1, 1, 0 ) &&
					   right.site == skin::runCell( 2, 0, 1, 0 ),
				   "signed contact seam aliased" );
			++seam;
		}
		// Inspect the surveyed diagonal on passage through each lip as
		// the paid wave reaches it. Never feed the readings back to flow.
		if ( data[j].w == 1.f && !mark ) {
			mark = uint64_t( seen );
			using B = environment::Bench;
			const V3 base{ City::block * p.x, City::block * p.y, 0 };
			const auto run = B::at( base, B::runs[3], 1.f );
			for ( int k = 1; k < run.stones(); ++k ) {
				const auto panel = run.section( k );
				for ( float du : { -.125f, 0.f, .125f } ) {
					const float t = panel[1].x + du;
					for ( int i = 0; i < 23; ++i )
						read( c, p, data, point( V2{ skin::crossX() + 61.125f + .25f * i, t } ), true );
				}
			}
		}
		check( before == f.digest() && revision == f.revision(), "read changed inventory" );
	}
	void finish( const Profile& p ) const {
		std::printf( "Witness %d,%d intervals %d wet %d dry %d slab-only %d steep %d max %.8g screened %d "
					 "isolated %d gap cm %.8g gradient %d seam %d\n",
					 p.x, p.y, seen, wet, dry, slabOnly, steep, maxSlope, screened, isolated, gapCm, shifted,
					 seam );
		check( seen == 519 && mark && wet && dry && steep && shifted && slabOnly && seam,
			   "incomplete 3D water observations" );
	}
};

void brackish( const Trial& t, const Profile& p ) {
	const auto real = t.wet->sectionAt( p.route.deep.reach ).box;
	const auto& sea = resources::LiquidMaterial::Seawater;
	const double pressure = 97000.;
	const double kelvin = 284.15;
	auto top = real.highCm;
	top.z = real.lowCm.z + 9.f;
	const auto box = liquids::fill( real.id, real.lowCm, top, sea, kelvin, pressure );
	auto core = std::make_unique<FW>();
	check( core->setWater( { &box, 1 } ), "saline material gauge" );
	water::Receipts paid;
	paid.connect( *core, 0. );
	Flood f;
	f.connect( *t.city, t.local, *core );
	const auto grid = core->sectionAt( box.id );
	const auto reach = box.id;
	double firstK = 0., firstSalt = 0.;
	for ( int j = 0; j < grid.ny; ++j ) {
		const water::Mouth m{ reach, j * grid.nx + grid.nx - 1, 2. };
		const double amount = .10 * core->benchSection( reach, m.site ).areaM2;
		const auto hot = liquids::evaluate( fresh, 323.15, pressure );
		const auto parcel = liquids::charge( fresh, 323.15, pressure, hot.densityKgM3 * amount );
		near( core->receive( m, amount, 413 ), amount, 0., "warm fresh delivery" );
		paid.paid( reach, m.site, basin::Cohort::stamped( parcel, 2. ), amount, true );
		if ( !j ) {
			const auto& stock = paid.read( reach, m.site ).mobile.quantity;
			firstK = liquids::advance( sea, pressure, stock ).phase.kelvin;
			firstSalt = 1000. * stock.saltKg / stock.massKg;
		}
	}
	f.step( *core, paid, gravity );
	const auto before = f.balance();
	workAndVolume( f, before );
	check( !before.parkedM3 && !before.returnedM3 && before.intoM3 > 0.,
		   "mixed reduction expects one positive transfer interval" );
	// Compare the two copies of the exact same ordered face receipts
	// bit for bit. Nothing has read a surface witness at this point.
	const auto exact = []( double a, double b ) {
		check( std::bit_cast<uint64_t>( a ) == std::bit_cast<uint64_t>( b ), "same-order receipt changed" );
	};
	const auto& sent = paid.sums().out;
	exact( before.into.quantity.saltKg, sent.saltKg );
	exact( before.into.quantity.massKg, sent.massKg );
	exact( before.into.quantity.enthalpyJ, sent.enthalpyJ );
	// A single isolated arm. Per side the two partitions have at
	// most ny + stations intersections. Same nonnegative shares,
	// reduced once in face order and once by destination. Bound each
	// binary64 summation by gamma_N times the exact positive sum.
	const int n = 2 * ( grid.ny + skin::stations( 3 ) );
	const double nu = n * .5 * std::numeric_limits<double>::epsilon();
	const double gamma = nu / ( 1. - nu );
	const auto reduced = [&]( double a, double b ) {
		check( a >= 0. && b >= 0., "mixed proof requires positive shares" );
		const double bound = gamma / ( 1. - gamma ) * ( a + b );
		near( a, b, bound, "mixed destination reduction" );
		return bound;
	};
	const auto bound = reduced( before.mobile.quantity.saltKg, sent.saltKg );
	reduced( before.mobile.quantity.massKg, sent.massKg );
	reduced( before.mobile.quantity.enthalpyJ, sent.enthalpyJ );
	reduced( before.mobile.birthKgS, before.into.birthKgS );
	reduced( before.mobile.originalKg, before.into.originalKg );
	reduced( before.mobileM3, before.intoM3 );
	const auto hash = f.auditDigest(), revision = f.revision();
	const auto read = [&]( int side, double time ) {
		const auto q = skin::centreCm( skin::runCell( 3, 12, side, 0 ) );
		auto pos = V3{ City::block * p.x + q.x, City::block * p.y + q.y, skin::slabCm() } - t.local;
		const auto result = f.witness( pos, gravity, time ).water;
		check( f.auditDigest() == hash && f.digest() == hash && f.revision() == revision,
			   "chemical witness changed shelf state" );
		const auto after = f.balance();
		exact( before.mobile.quantity.saltKg, after.mobile.quantity.saltKg );
		exact( before.mobile.quantity.massKg, after.mobile.quantity.massKg );
		exact( before.mobile.quantity.enthalpyJ, after.mobile.quantity.enthalpyJ );
		exact( before.mobileM3, after.mobileM3 );
		return result;
	};
	std::printf( "Salt face bitwise exact, grouped delta %.12g kg bound %.12g kg N %d\n",
				 before.mobile.quantity.saltKg - sent.saltKg, bound, n );
	const auto pure = read( -1, 3. ), mix = read( 1, 3. ), later = read( 1, 13. );
	check( pure.valid && mix.valid && pure.material == sea.uuid && mix.material == sea.uuid,
		   "lost carrier material" );
	near( pure.temperatureK, kelvin, 1.e-5, "unchanged side temperature" );
	near( pure.salinityGkg, 35., 1.e-5, "initial salinity" );
	near( mix.temperatureK, firstK, 1.e-5, "mixed energy lost" );
	near( mix.salinityGkg, firstSalt, 1.e-5, "mixed salt lost" );
	check( mix.pressurePa > pressure && mix.temperatureK > kelvin && mix.temperatureK < 323.15 &&
			   mix.salinityGkg > 0. && mix.salinityGkg < pure.salinityGkg &&
			   mix.densityKgM3 < pure.densityKgM3 && mix.fractionOriginal > 0.f && mix.fractionOriginal < 1.f,
		   "mixed witness has initial chemistry" );
	near( later.meanAgeSeconds - mix.meanAgeSeconds, 10., 1.e-12, "wrong tracer epoch" );
	std::printf( "Witness thermal %d,%d water %.9g K %.9g g/kg %.9g kg/m3 %.12g Pa %g original\n", p.x, p.y,
				 mix.temperatureK, mix.salinityGkg, mix.densityKgM3, mix.pressurePa, mix.fractionOriginal );
}

void storm( int x, int y ) {
	CityCase trial;
	Profile p{ x, y };
	trial.mount( p );
	auto& t = trial.t;
	auto& flood = trial.shelf;
	densityBands( t, p );
	brackish( t, p );
	SupportHistory history;
	history.record( trial, p );
	const auto advance = [&] {
		trial.settle( p );
		history.record( trial, p );
	};
	const int inner = skin::runCell( 3, 12, 1, 0 ), outer = skin::runCell( 3, 12, 1, 2 );
	const auto corner = skin::cornerCell( 1, 1, 0, 0 );
	check( !trial.at( p, inner ).wet && !trial.at( p, corner ).wet, "unpaid opening fill" );
	for ( int i = 0; i < 24; ++i )
		advance();
	check( trial.at( p, corner ).wet, "corner sealed by an invented crest" );
	check( !trial.at( p, inner ).wet && !trial.at( p, outer ).wet, "baseline wet behind real crest" );
	const auto start = flood.balance();
	check( start.intoM3 > 0. && start.mobile.originalKg > 0., "missing core parcel" );
	trial.checkPage( p );
	trial.report( p, "ambient" );
	check( trial.meter( p, .012, 3030, 4250 ) > 0., "no metered lower supply" );
	for ( int i = 0; i < 24; ++i )
		advance();
	check( !trial.at( p, inner ).wet && !trial.at( p, outer ).wet, "subcrest seep" );
	trial.report( p, "subcrest" );
	double input = trial.meter( p, .185, 3030, 4250 );
	input += trial.meter( p, .16, 4780, 5000 );
	check( input > 0., "missing paid surge" );
	int first = -1, last = -1, partial = 0, submerged = 0;
	double height = 0, speed = 0;
	for ( int tick = 0; tick < 210; ++tick ) {
		advance();
		const auto s = trial.at( p, inner );
		if ( s.wet ) {
			if ( first < 0 )
				first = tick;
			partial += s.wetFraction > 0.f && s.wetFraction < 1.f;
			submerged += s.wetFraction == 1.f;
			speed = std::max( speed, double( s.velocityMps.x ) );
			height = std::max( height, double( s.depthCm ) );
		}
		if ( trial.at( p, outer ).wet && last < 0 )
			last = tick;
	}
	trial.checkPage( p );
	trial.report( p, "rise" );
	const auto peak = flood.balance();
	std::printf( "Surge paid %.12g first %d outer %d partial %d full %d m/s %.8g cm %.8g cross-page %.12g\n",
				 input, first, last, partial, submerged, speed, height, peak.crossPageM3 );
	check( first >= 0 && last > first && partial && submerged && speed > 0. && height > 3.2,
		   "incomplete surge progression" );
	check( peak.crossPageM3 > start.crossPageM3, "sealed parcel edge" );
	check( peak.mobile.birthKgS > 0. && peak.mobile.quantity.massKg > peak.mobile.originalKg,
		   "ambient relabeling" );
	check( peak.work.returns == 0 && !peak.work.inwardNs, "water issued momentum before a return" );
	const auto mark = flood.revision();
	{
		Flood shifted = flood;
		check( shifted.digest() == flood.digest(), "copy changed replay identity" );
		const auto src = trial.at( p, inner );
		const V3 delta{ 2500, -5000, 40 };
		shifted.shift( delta );
		auto at = trial.point( p, skin::centreCm( inner ) );
		at.z += 8.f;
		const auto abs = flood.witness( at, gravity, t.now() );
		const auto rel = shifted.witness( at + delta, gravity, t.now() );
		check( abs.water.valid && rel.water.valid && abs.site == rel.site && abs.parcel == rel.parcel,
			   "offset witness identity" );
		near( rel.water.surfaceCm, abs.water.surfaceCm + delta.z, .00013, "local vertical hydraulic rebase" );
		near( rel.bedCm, abs.bedCm + delta.z, .00013, "local vertical stone rebase" );
		near( rel.water.temperatureK, abs.water.temperatureK, 0., "rebase changed temperature" );
		const auto other = shifted.sample( trial.point( p, skin::centreCm( inner ) ) + delta );
		check( other.valid && other.wet && other.depthCm == src.depthCm && other.surfaceCm == src.surfaceCm,
			   "moved surveyed slab" );
		check( shifted.revision() != mark && flood.revision() == mark, "shared mutable revision" );
		balances( shifted );
		check( shifted.digest() != flood.digest(), "rebase stayed invisible to replay" );
		shifted.shift( -delta );
		check( shifted.digest() == flood.digest(), "inverse rebase retained a visible-only revision" );
	}
	double removed = 0.;
	for ( int i = 0; i < 260; ++i ) {
		if ( i % 4 == 0 )
			removed -= trial.meter( p, 0., 2930, 4420 );
		advance();
	}
	const auto tail = flood.balance();
	trial.report( p, "return" );
	const auto& work = tail.work;
	std::printf( "Bank work %llu receipts %llu impulses, normal %.12g J fall %.12g J adverse %.12g J eligible "
				 "%.12g J kinetic %.12g J dissipated %.12g J, measured %.12g / %.12g Ns\n",
				 static_cast<unsigned long long>( work.returns ),
				 static_cast<unsigned long long>( work.impulses ), work.normalJ, work.availableJ, work.liftJ,
				 work.budgetJ, work.kineticJ, work.dissipatedJ, work.inwardNs, work.limitNs );
	check( work.returns >= work.impulses && work.impulses && work.inwardNs > 0. && work.availableJ > 0.,
		   "passive shelf return" );
	std::printf( "Recession withdrawal %.12g reverse %.12g core signed %.12g\n", removed,
				 tail.returnedM3 - peak.returnedM3, t.wet->balance().benchM3 );
	check( removed > 0. && tail.returnedM3 > peak.returnedM3 && trial.at( p, inner ).depthCm < height,
		   "no paid reverse flow" );
	near( t.wet->balance().benchM3, tail.returnedM3 - tail.intoM3, 2.e-10, "carrier receipt mismatch" );
	trial.checkPage( p );
	history.finish( p );
	t.publish();
}
void resume() {
	CityCase trial;
	Profile a{ 2, 0 }, b{ 7, -2 };
	auto& t = trial.t;
	auto& flood = trial.shelf;
	trial.mount( a );
	t.mains.service( a.id, { 1., 1., 1. } );
	for ( int i = 0; i < 1820; ++i ) {
		t.incoming( a, .00026 );
		trial.settle( a );
	}
	auto& drop = *t.mains.plant( a.id );
	check( drop.underway().movingKg() > 0., "expected active paid falling main" );
	const auto drawing = drop.heldKg();
	const auto before = a.n;
	Words initial{}, restored{};
	const auto held = flood.balance();
	check( held.mobileM3 > 0. && flood.pack( a.x, a.y, initial ) == initial.size(),
		   "missing wet pre-pause data" );
	trial.report( a, "pre-clear" );
	auto q = trial.point( a, skin::centreCm( skin::cornerCell( 1, 1, 0, 0 ) ) );
	q.z += 1.f;
	const auto opening = flood.witness( q, gravity, t.now() );
	check( opening.water.valid, "missing prior contact" );
	auto blank = std::make_unique<FW>();
	flood.connect( *t.city, t.local, *blank );
	check( !flood.support( q ).available() && !flood.witness( q, gravity, t.now() ).available(),
		   "parked cohort exposed" );
	check( !flood.needsStep( *blank ), "empty grid still active" );
	check( !flood.pack( a.x, a.y, restored ), "stale hydraulic page" );
	for ( auto v : restored )
		check( !simd_any( v != V4{} ), "stale surface word" );
	const auto missing = flood.balance();
	near( missing.parkedM3, held.mobileM3 + held.parkedM3, 1.e-10, "lost wet stock on clear" );
	check( !missing.mobileM3, "off-chart water still mobile" );
	balances( flood );
	trial.mount( b );
	for ( int i = 0; i < 100; ++i )
		trial.settle( b );
	near( drop.heldKg(), drawing, 0., "inactive shaft discharged" );
	check( a.n == before, "missing route still paying" );
	check( !flood.pack( a.x, a.y, restored ), "old wet page visible after travel" );
	trial.mount( a );
	const auto returned = flood.witness( q, gravity, t.now() );
	check( returned.water.valid && returned.site == opening.site && returned.parcel == opening.parcel &&
			   returned.water.surfaceCm == opening.water.surfaceCm &&
			   returned.water.temperatureK == opening.water.temperatureK,
		   "restored physical contact" );
	check( flood.pack( a.x, a.y, restored ) == initial.size(), "page not reinstated" );
	for ( size_t i = 0; i < initial.size(); ++i )
		check( !simd_any( initial[i] != restored[i] ), "restored surface changed before a step" );
	for ( int i = 0; i < 280; ++i )
		trial.settle( a );
	check( a.n > before && a.deep.volumeM3 > 0., "charged service failed to resume after remount" );
	trial.report( a, "post-clear" );
	trial.checkPage( a );
	t.publish();
}

void deferredExposure() {
	Trial t;
	Profile p{ 7, -2 };
	t.travel( p, p.home() );
	// Isolate a single arm under an explicit open-air laboratory cover.
	// It retains its surveyed XY and dry profile. Only the opening stock
	// is changed on this clone, before the charge is reserved.
	const auto id = p.route.deep.reach;
	const auto carrier = t.wet->sectionAt( id );
	const auto& arm = Survey::runs[3];
	const V3 low{ City::block * p.x, City::block * p.y, 0 };
	double first = 1.;
	for ( int side : { -1, 1 } ) {
		const auto s = Survey::at( low, arm, float( side ) );
		const double a = skin::crossY() + skin::innerCm();
		const double ds = ( skin::parcelCm() - a ) / carrier.ny;
		for ( int i = 0; i < skin::stations( 3 ); ++i ) {
			for ( int j = 0; j < carrier.ny; ++j ) {
				const double l = std::max( a + j * ds, double( skin::stationCm( 3, i ) ) );
				const double h = std::min( a + ( j + 1 ) * ds, double( skin::stationCm( 3, i + 1 ) ) );
				if ( h > l )
					first = std::min( first, double( water::bench::Crest::survey( s, l, h ).floor ) );
			}
		}
	}
	check( first > .026 && first < .033, "missing true crest" );
	auto support = carrier.box;
	support.highCm.z = support.lowCm.z + float( ( first - .00010 ) * 100. );
	auto column = std::make_unique<FW>();
	check( column->setWater( { &support, 1 } ), "isolated pressure control" );
	water::Receipts paid;
	paid.connect( *column, 0. );
	Flood bed;
	bed.connect( *t.city, t.local, *column );
	bed.step( *column, paid, gravity );
	check( !bed.balance().intoM3 && !bed.needsStep( *column ), "closed walk needed a clock" );
	const auto rev = bed.revision();
	for ( int i = 0; i < 64; ++i )
		check( !bed.needsStep( *column ), "offloaded demand changed" );
	check( bed.revision() == rev, "idle version drift" );
	column->setRain( float( surface_flux::liquidKgM2S( 1.f, surface_flux::Rain{ 25.4 } ) ) );
	int pulses = 0;
	for ( int i = 1; i <= 30 * SimulationHz && !bed.balance().intoM3; ++i ) {
		paid.interval( i / double( SimulationHz ), 293.15 );
		column->withExchanges(
			[&]( const FW::Exchange& e ) {
				check( e.source == FW::Supply::Precipitation && e.site < 0,
					   "rain activated carrier unexpectedly" );
				paid.rain( e );
				++pulses;
			},
			[&] { column->step( gravity ); } );
		check( !column->benchActive( id ), "uniform rise unexpectedly active" );
		if ( bed.needsStep( *column ) )
			bed.step( *column, paid, gravity );
	}
	check( pulses > 1 && pulses <= 30 * SimulationHz && bed.balance().intoM3 > 0.,
		   "inactive carrier missed accumulated rain" );
	balances( bed );
	const auto audit = paid.check( *column );
	near( audit.massError, 0., 2.e-7, "deferred pressure mass" );
	near( audit.maxMismatch, 0., 2.e-12, "deferred pressure volume" );
	std::printf( "Lab open arm signed %d,%d paid pulse %d, crest %.8g m, mobile %.12g m3, mismatch %.12g\n",
				 p.x, p.y, pulses, first, bed.balance().intoM3, audit.maxMismatch );
}

// This receiver is already moving. Apply two accepted contributions
// before a pressure interval, then observe the actual carrier face
// after viscosity with no additional gravity in the control interval.
double inward( float current, bool alongY, float sign ) {
	const V2 into = alongY ? V2{ 0, sign } : V2{ sign, 0 };
	const auto box = liquids::fill( 87, V3{ -220, 105, -10 }, V3{ -100, 225, 0 }, fresh, 293.15,
									liquids::atmospherePa, V3{ into.x * current, into.y * current, 0 } );
	auto core = std::make_unique<FW>();
	check( core->setWater( { &box, 1 } ), "dual support" );
	const auto frame = core->sectionAt( box.id );
	check( frame.nx == 4 && frame.ny == 4, "expected four-column support" );
	const int col = sign > 0.f ? 0 : 3;
	const int site = alongY ? col * frame.nx + 1 : frame.nx + col;
	const int first = sign > 0.f ? site : site - ( alongY ? frame.nx : 1 );
	water::Receipts paid;
	paid.connect( *core, 0. );
	constexpr double amount = .00045;
	const auto q = parcel( amount, 0. );
	near( core->benchTransfer( box.id, site, amount ), amount, 0., "unpaid test carrier" );
	paid.paid( box.id, site, q.parcel, amount, false );
	const auto rate = water::bench::budget( {}, q.parcel.quantity.massKg, 1.1, g, .146, .144, .1025, .105 );
	check( rate.limitJ > 0. && rate.limitJ <= rate.availableJ && rate.limitJ <= rate.normalJ,
		   "invalid work allowance" );
	const auto prior = core->balance();
	check( !core->benchIssue( box.id, site, -into, rate.limitNs, rate.limitJ ).impulseNs,
		   "wrong return direction" );
	check( !core->benchIssue( box.id, site, into, rate.limitNs, 0. ).impulseNs, "unpaid standing weight" );
	const auto a = core->benchIssue( box.id, site, into, .5 * rate.limitNs, .5 * rate.limitJ );
	const auto b = core->benchIssue( box.id, site, into, .5 * rate.limitNs, .5 * rate.limitJ );
	check( a.impulseNs > 0. && b.impulseNs > 0. && a.dualKg == b.dualKg, "no inward proof" );
	near( a.beforeMps, current, 0., "actual initial current" );
	near( b.beforeMps, a.afterMps, 2.e-14, "second return discarded the first kick" );
	const double kinetic = .5 * a.dualKg * ( b.afterMps * b.afterMps - a.beforeMps * a.beforeMps );
	near( kinetic, a.kineticJ + b.kineticJ, 2.e-12, "kinetic mismatch" );
	check( kinetic <= rate.limitJ && a.impulseNs + b.impulseNs <= rate.limitNs, "double kinetic payment" );
	const auto after = core->balance();
	const auto axis = int( alongY );
	near( after.deliveredNs[axis] - prior.deliveredNs[axis], sign * ( a.impulseNs + b.impulseNs ), 2.e-12,
		  "paid impulse drift" );
	near( after.offeredNs[axis] - prior.offeredNs[axis], after.deliveredNs[axis] - prior.deliveredNs[axis],
		  2.e-12, "unaccounted inward momentum" );
	const auto before = paid.check( *core );
	near( before.maxMismatch, 0., 2.e-13, "momentum changed admitted water" );
	double afterDrag = 0.;
	core->step(
		V3{},
		[]( int n, auto fn ) {
			for ( int i = 0; i < n; ++i )
				fn( i );
		},
		[&]( const FW::FaceTransfer& e ) {
			paid.carry( e );
			if ( e.lower.site == first && e.north == alongY )
				afterDrag = sign * e.perturbationMps;
		} );
	paid.finish();
	check( afterDrag > 0. && afterDrag <= b.afterMps - a.beforeMps, "unfunded movement after pressure step" );
	near( paid.check( *core ).maxMismatch, 0., 2.e-12, "inward passage lost volume" );
	std::printf( "Paid face current %.3g before %.10g after %.10g m/s, impulse %.12g Ns, potential %.12g "
				 "kinetic %.12g dissipated %.12g J, damped change %.12g m/s\n",
				 double( current ), a.beforeMps, b.afterMps, a.impulseNs + b.impulseNs, rate.availableJ,
				 kinetic, rate.availableJ - kinetic, afterDrag );
	return a.impulseNs + b.impulseNs;
}
void returnControls() {
	using water::bench::budget;
	water::bench::Crest barrier{ { .03f, .03f, .03f }, .03f };
	check( !budget( barrier, 1., 5., g, .05, .04, .04, .04 ).limitJ, "equal endpoint spent work" );
	check( !budget( barrier, 1., 5., g, .024, .020, .0, .0 ).limitJ, "dry lip spent work" );
	check( !budget( barrier, 1., 5., 0., .065, .040, .0, .0 ).limitJ, "absent gravity spent pressure work" );
	const auto uphill = budget( barrier, 1., 5., g, .05, .04, .06, .07 );
	check( !uphill.limitJ && uphill.liftJ > 0., "opposed transfer created energy" );
	const double zero = inward( 0.f, false, 1.f );
	near( inward( 0.f, true, -1.f ), zero, 2.e-14, "rotated staggered support" );
	check( inward( 4.f, true, 1.f ) < zero, "fast current failed to consume the head budget" );
	near( inward( -4.f, false, -1.f ), zero, 2.e-14, "opposed case exceeded parcel momentum" );
}

void internalMouth() {
	const auto box = liquids::fill( 812, V3{ -260, 52, -19 }, V3{ -20, 172, -9 }, fresh, 293.15 );
	auto core = std::make_unique<FW>();
	check( core->setWater( { &box, 1 } ), "opening support" );
	const auto here = core->cellAt( box.id, 3, 1 );
	const auto port = core->mouthAt( box.id, here.supportCm, 2. );
	check( bool( port ) && port.site == here.site && port.anchored, "internal mouth location" );
	water::Receipts paid;
	paid.connect( *core, 0. );
	constexpr double m3 = .0007;
	near( core->receive( port, m3, 81 ), m3, 0., "funded internal admission" );
	paid.paid( box.id, port.site, parcel( m3, 0. ).parcel, m3, true );
	const auto excess = water::bench::budget( {}, m3 * rho, .9, g, .192, .188, .103, .108 );
	auto stale = port;
	++stale.site;
	const V2 normal{ 0, -1 };
	check( !core->issueInward( stale, normal, excess.limitNs, excess.limitJ ).impulseNs,
		   "recycled mouth address" );
	check( !core->benchIssue( box.id, port.site, normal, excess.limitNs, excess.limitJ ).impulseNs,
		   "interior called edge" );
	check( !core->issueInward( port, V2{ .8f, .6f }, excess.limitNs, excess.limitJ ).impulseNs,
		   "unresolved rotated payment" );
	const auto result = core->issueInward( port, normal, excess.limitNs, excess.limitJ );
	check( result.impulseNs > 0. && result.impulseNs <= excess.limitNs && result.kineticJ > 0. &&
			   result.kineticJ <= excess.limitJ,
		   "inner support skipped" );
	near( paid.check( *core ).maxMismatch, 0., 2.e-12, "single inner receipt" );
	std::printf( "Inward interior tested %.10g Ns kinetic %.10g J from %.10g J\n", result.impulseNs,
				 result.kineticJ, excess.limitJ );
}
struct Opening {
	double widthCm{}, volume{}, areaM2{};
	int strips{}, wet{};
};
Opening baffle( const Trial& t, const Profile& p, const FluidBox& support, int run, int side, int slits,
				bool reversed ) {
	auto core = std::make_unique<FW>();
	check( core->setWater( { &support, 1 } ), "baffle geometry" );
	const bool x = skin::alongX( run );
	const int d = x ? 1 : 0, along = 1 - d;
	const auto grid = core->sectionAt( support.id );
	const int count = x ? grid.nx : grid.ny;
	const int witness = count / 2;
	const auto site = [&]( int j ) {
		return x ? ( side > 0 ? grid.ny - 1 : 0 ) * grid.nx + j : j * grid.nx + ( side > 0 ? grid.nx - 1 : 0 );
	};
	const auto face = core->cellAt( support.id, site( witness ) % grid.nx, site( witness ) / grid.nx );
	const float centre = std::round( .5f * ( face.lowCm[along] + face.highCm[along] ) );
	check( centre - face.lowCm[along] > 12.f && face.highCm[along] - centre > 12.f,
		   "slits need a carrier face" );
	std::vector<water::Skin> screens;
	const auto screen = [&]( float lo, float hi ) {
		if ( !( hi > lo ) )
			return;
		auto point = [&]( float u ) {
			V2 q{};
			q[along] = u;
			q[d] = side > 0 ? support.highCm[d] : support.lowCm[d];
			return q;
		};
		const auto a = point( reversed ? hi : lo ), b = point( reversed ? lo : hi );
		const float z = support.lowCm.z - 5.f, top = support.highCm.z + 50.f;
		screens.push_back( { support.id, 781u + uint64_t( screens.size() ), simd_make_float3( a, z ),
							 simd_make_float3( b, z ), simd_make_float3( a, top ), simd_make_float3( b, top ),
							 &resources::Waterline::Metal } );
	};
	const float begin = support.lowCm[along], end = support.highCm[along];
	if ( slits >= 0 ) {
		float prior = begin;
		for ( int j = 0; j < slits; ++j ) {
			const float l = centre + j - .5f * slits;
			screen( prior, l );
			prior = l + .5f;
		}
		screen( prior, end );
	}
	core->setMargins( screens );
	Opening out;
	water::HydraulicPage::Scratch scratch;
	for ( int i = 0; i < count; ++i ) {
		const int index = site( i );
		const auto h = core->benchSection( support.id, index );
		out.areaM2 += h.areaM2;
		check( h.areaM2 > 0. && h.stageM > .18, "edge plate altered source stock or head" );
		core->benchOpening( support.id, index, d, side, 0., ( end - begin ) * double( i ) / count,
							( end - begin ) * double( i + 1 ) / count, scratch, [&]( double a, double b ) {
								check( b > a && a >= -.0001 && b <= double( end - begin ) + .0001,
									   "invalid emitted subinterval" );
								out.widthCm += b - a;
								++out.strips;
							} );
	}
	near( out.widthCm, slits < 0 ? double( end - begin ) : .5 * slits, 2.e-5, "aperture width" );
	check( slits <= 0 || out.strips == slits, "merged across a blocked strip" );
	water::Receipts receipts;
	receipts.connect( *core, 0. );
	Flood flood;
	flood.connect( *t.city, t.local, *core );
	flood.step( *core, receipts, gravity );
	balances( flood );
	near( receipts.check( *core ).maxMismatch, 0., 2.e-12, "baffle charge mismatch" );
	Words words{};
	check( flood.pack( p.x, p.y, words ) == words.size(), "missing baffle page" );
	int other = 0;
	for ( int i = 0; i < skin::stations( run ); ++i ) {
		out.wet += words[skin::runCell( run, i, side, 0 )].w > 0.f;
		other += words[skin::runCell( run, i, -side, 0 )].w > 0.f;
	}
	check( other == skin::stations( run ), "plate leaked onto the opposite side" );
	if ( slits == 0 )
		check( !out.wet, "fully wet donor paid through a sealed lateral contact" );
	if ( slits < 0 )
		check( out.wet == other, "clear lateral pressure suppressed" );
	if ( slits > 0 )
		check( out.wet > 0 && out.wet < other, "slot absent or spread through a closed contact" );
	out.volume = flood.balance().intoM3;
	return out;
}

void replayLayers( const Trial& t, const Profile& p, FluidBox box ) {
	box.highCm.z = box.lowCm.z + 19.f;
	struct Record {
		uint64_t active{}, sleeping{};
		Words page{};
	};
	auto play = [&]( double born ) {
		Record result;
		auto core = std::make_unique<FW>();
		check( core->setWater( { &box, 1 } ), "replay core" );
		water::Receipts paid;
		paid.connect( *core, born );
		Flood f;
		check( f.digest() == 0, "empty replay" );
		f.connect( *t.city, t.local, *core );
		for ( int i = 0; i < 5; ++i ) {
			f.step( *core, paid, gravity );
			balances( f );
		}
		auto next = f;
		auto clone = std::make_unique<FW>( *core );
		auto history = paid;
		f.step( *core, paid, gravity );
		next.step( *clone, history, gravity );
		balances( f );
		balances( next );
		check( f.digest() != 0 && f.digest() == next.digest() && core->digest() == clone->digest(),
			   "copy advanced differently" );
		result.active = f.digest();
		check( f.pack( p.x, p.y, result.page ) == result.page.size(), "missing active replay page" );
		auto blank = std::make_unique<FW>();
		f.connect( *t.city, t.local, *blank );
		balances( f );
		result.sleeping = f.digest();
		check( result.sleeping && result.sleeping != result.active && !f.needsStep( *blank ),
			   "hidden stock forgotten" );
		return result;
	};
	const auto a = play( 0. ), b = play( 7. );
	for ( size_t j = 0; j < a.page.size(); ++j )
		check( !simd_any( a.page[j] != b.page[j] ), "age changed visible liquid" );
	check( a.active != b.active && a.sleeping != b.sleeping, "cohort time absent from replay" );
	std::printf( "Replay equal copy, shifted gauge %016llx/%016llx stored %016llx/%016llx\n",
				 static_cast<unsigned long long>( a.active ), static_cast<unsigned long long>( b.active ),
				 static_cast<unsigned long long>( a.sleeping ), static_cast<unsigned long long>( b.sleeping ) );
}
void barriers() {
	Trial t;
	Profile p{ 7, -2 };
	t.travel( p, p.home() );
	const auto& city = *t.city;
	const auto home = std::find_if( city.parcels().begin(), city.parcels().end(),
									[&]( const auto& q ) { return q.x == p.x && q.y == p.y; } );
	check( home != city.parcels().end(), "missing signed page" );
	const auto rims = city.boundaries( *home );
	int runs = 0;
	for ( size_t k = 0; k < rims.size(); ++k ) {
		const auto& b = rims[k];
		if ( b.matter != City::Matter::Water || std::abs( b.centre.z - b.half.z - skin::slabCm() ) > .003f ||
			 b.half.x == b.half.y )
			continue;
		auto box = t.wet->sectionAt( liquidId( city, *home, uint32_t( k ) ) ).box;
		const bool x = b.half.x > b.half.y;
		const int run = x ? ( b.centre.x < skin::crossX() ? 0 : 1 ) : ( b.centre.y < skin::crossY() ? 2 : 3 );
		if ( run != 0 && run != 3 )
			continue;
		++runs;
		if ( run == 3 )
			replayLayers( t, p, box );
		box.highCm.z = box.lowCm.z + 19.f;
		for ( int side : { -1, 1 } ) {
			const auto open = baffle( t, p, box, run, side, -1, false );
			const auto shut = baffle( t, p, box, run, side, 0, false );
			const auto slit = baffle( t, p, box, run, side, 14, false );
			const auto flipped = baffle( t, p, box, run, side, 14, true );
			near( shut.areaM2, open.areaM2, 5.e-10, "area was an invalid proxy for a mouth" );
			near( slit.volume, flipped.volume, 2.e-14, "reversed wall changed pressure" );
			check( slit.volume > shut.volume && slit.volume < open.volume,
				   "partial payment escaped its face interval" );
			std::printf( "Baffle %d side %d resident %.9g m2 clear %.9g cm paid %.12g m3 shut %.12g m3 slots "
						 "%d %.9g cm paid delta %.12g m3 wet %d\n",
						 run, side, shut.areaM2, open.widthCm, open.volume, shut.volume, slit.strips,
						 slit.widthCm, slit.volume - shut.volume, slit.wet );
		}
	}
	check( runs == 2, "incomplete baffle support" );
}
} // namespace
int main( int argc, char** argv ) {
	std::setbuf( stdout, nullptr );
	try {
		geometry();
		densityIntegral();
		mixedFaces();
		returnControls();
		internalMouth();
		barriers();
		deferredExposure();
		storm( 2, 0 );
		storm( 7, -2 );
		if ( argc == 2 && std::string_view( argv[1] ) == "--service" )
			resume();
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "FAIL BenchFlood %s\n", e.what() );
		return 1;
	}
	std::puts( "Bench flood charged controls passed" );
}
