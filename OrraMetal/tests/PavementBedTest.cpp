#include "Game/Physics/PavementTile.hpp"
#include <chrono>
#include <cstdio>
using namespace orra;
using namespace orra::physics;
using namespace orra::physics::pavement;
namespace {
using Clock = std::chrono::steady_clock;
void need( bool ok, const char* msg ) {
	if ( !ok )
		throw std::runtime_error( msg );
}
auto water( double temp = 293.15 ) {
	return wetting::Fluid::at( liquids::evaluate( liquids::fresh, temp, 101325. ) );
}
// One planar stone rises by 10 mm. The volume per plan area at a
// wetted fraction f is 5*f*f mm. No direct rain falls on the dry land.
void localUptake() {
	const auto make = []( bool flipped, double coatingMm, double wick ) {
		Bed::Raster r( 1 );
		const auto face = [&]( V2 ) {
			auto placed = fabrication::paving( V2{ 525, 450 } );
			placed.body.id = 1;
			placed.body.thicknessM = .1f;
			auto& d = placed.body.data;
			d.connectedFraction = .17f;
			d.capillaryFraction = .10f;
			d.sorptivityKgM2RootS = float( wick );
			d.conductivityMps = 0;
			d.retainedMm = float( coatingMm );
			placed.deposit.thicknessM = 0;
			return placed;
		};
		const float l = flipped ? 1.f : 0.f, h = 1.f - l;
		V3 a{ 0, 0, l }, b{ 50, 0, h }, c{ 50, 50, h }, d{ 0, 50, l };
		r.facet( a, b, c, face );
		r.facet( a, c, d, face );
		r.ground.seal();
		Tile tile;
		tile.surface.survey( r.ground );
		tile.bed.finish( r );
		return tile;
	};
	const auto f = water();
	const auto pair = wetting::InterfaceScale::at( f, f, wetting::gravity );
	const auto settle = [&]( Tile& t, double fraction, double seconds, double rain = 0. ) {
		auto last = t.bed.storedKgM2( 0 ) / f.densityKgM3;
		const double arrival = last + rain + .005 * fraction * fraction;
		const auto r = t.bed.accept( 0, t.surface, pair, f, arrival, seconds, rain );
		need( std::abs( r.total() - arrival ) < 2.e-12, "Lost liquid while moving the wet front" );
		return r;
	};
	constexpr double s = .09;
	double peak = 0;
	for ( bool flipped : { false, true } ) {
		for ( double reach : { .125, .25, .5, .75, 1. } ) {
			auto t = make( flipped, 0., s );
			for ( int step = 1; step <= 4; ++step ) {
				auto q = settle( t, reach, 1. );
				const double mass = q.pore * f.densityKgM3;
				peak = std::max( peak, std::abs( mass - reach * s * std::sqrt( double( step ) ) ) );
				if ( step == 1 && reach == .5 )
					printf( "Half-wet rock after 1 s %.10g kg/m2 expected %.10g\n", mass, .5 * s );
			}
			auto t2 = make( flipped, .06, 0. );
			auto q = settle( t2, reach, 1. );
			need( std::abs( q.coat - .00006 * reach ) < 2.e-10, "Upper crown used coat from the toe" );
		}
		auto t = make( flipped, 0., s );
		settle( t, .5, 1. );
		auto pause = settle( t, 0., 1. );
		need( std::abs( pause.pore * f.densityKgM3 - .5 * s ) < 1.e-7, "Pores lost water at rest" );
		auto back = settle( t, .5, 3. );
		need( std::abs( back.pore * f.densityKgM3 - s ) < 1.e-7, "Refill reset the previous wetting time" );
		auto advance = settle( t, 1., 5. );
		need( std::abs( advance.pore * f.densityKgM3 - .5 * s * ( 3. + std::sqrt( 5. ) ) ) < 1.e-7,
			  "Merging the fronts erased prior uptake" );
		auto retreat = settle( t, .5, 7. );
		need( std::abs( retreat.pore * f.densityKgM3 - .5 * s * ( 4. + std::sqrt( 5. ) ) ) < 1.e-7,
			  "Receding front fed the high side" );
		auto shower = make( flipped, 0., s );
		auto uniform = settle( shower, 0., 1., .001 );
		need( std::abs( uniform.pore * f.densityKgM3 - s ) < 1.e-7, "Shielded direct rain on a dry slope" );
		auto both = make( flipped, 0., s );
		auto split = settle( both, .5, 1., .000005 );
		need( std::abs( split.pore * f.densityKgM3 - .5 * ( s + .000005 * f.densityKgM3 ) ) < 1.e-7,
			  "Persistent puddle took the entire shoulder rainfall" );
	}
	printf( "Slope and reverse, 40 fixed inclines plus retreat, direct and return, peak error %.10g kg/m2\n",
			peak );
	need( peak < 1.e-7, "Whole slope charged for partial inundation" );
}

// A clipped piece can be a representable step to either side of the
// nominal square. A sole support still owns all of that footprint.
void clippedShare() {
	Bed::Raster survey( 8 );
	survey.survey( { -300.f, 5500.f } );
	Bed bed;
	bed.finish( survey );
	const double expected = survey.ground.pitch * survey.ground.pitch;
	unsigned singles = 0, mixed = 0;
	for ( size_t cell = 0; cell < survey.portion.size(); ++cell ) {
		const auto& list = survey.portion[cell];
		double measured = 0.;
		for ( const auto& entry : list )
			measured += entry.weight;
		const auto first = bed.first[cell];
		need( bed.first[cell + 1] - first == list.size(), "Clipped footprint lost a support" );
		for ( size_t j = 0; j < list.size(); ++j ) {
			const auto ratio = bed.contacts[first + j].areaFraction;
			need( ratio > 0 && ratio <= 1 && ratio == list[j].weight / measured,
				  "Contact area differs from the clipped survey" );
		}
		if ( list.size() == 1 )
			++singles;
		else
			++mixed;
	}
	// Independent planar support and a narrow strip. Exercise both
	// limits even if an authored site is re-surveyed or re-stocked.
	auto place = []( V2 p ) {
		auto x = fabrication::paving( V2{ 525, 450 } );
		x.body.id = p.x < .001f ? 1u : 2u;
		return x;
	};
	const auto make = [&]( bool split ) {
		Bed::Raster slab( 8 );
		auto quad = [&]( float low, float high ) {
			V3 a{ low, 0, 0 }, b{ high, 0, 0 }, c{ high, 50, 0 }, d{ low, 50, 0 };
			slab.facet( a, b, c, place );
			slab.facet( a, c, d, place );
		};
		if ( split )
			quad( 0.f, .001f );
		quad( split ? .001f : 0.f, 50.f );
		slab.ground.seal();
		return slab;
	};
	auto slab = make( false );
	need( slab.portion[0].size() == 1, "Unexpected planar split" );
	auto& weight = slab.portion[0][0].weight;
	for ( double to : { 0., expected * 2. } ) {
		weight = std::nextafter( expected, to );
		bed.finish( slab );
		need( bed.contacts.front().areaFraction == 1., "Nominal pitch leaked into single-owner share" );
	}
	const auto rejected = [&]( const Bed::Raster& r ) {
		try {
			bed.finish( r );
		} catch ( const std::domain_error& ) {
			return true;
		}
		return false;
	};
	for ( double wrong : { 0., -1., expected * 1.01, expected * .99, std::numeric_limits<double>::infinity(),
						   std::numeric_limits<double>::quiet_NaN() } ) {
		weight = wrong;
		need( rejected( slab ), "Invalid paving area was normalized" );
	}
	auto split = make( true );
	auto& parts = split.portion[0];
	need( parts.size() == 2, "Narrow support absent" );
	auto tiny = std::min_element( parts.begin(), parts.end(),
								  []( const auto& a, const auto& b ) { return a.weight < b.weight; } );
	bed.finish( split );
	const auto ratio = bed.contacts[size_t( tiny - parts.begin() )].areaFraction;
	need( ratio > 0. && ratio < .001, "Clipped sliver lost its area" );
	for ( double wrong : { 0., -1.e-6, std::numeric_limits<double>::denorm_min() } ) {
		tiny->weight = wrong;
		parts[size_t( tiny == parts.begin() )].weight = expected - wrong;
		need( rejected( split ), "An invalid component hid behind a valid total" );
	}
	std::printf( "Signed survey %u singles %u mixed, narrow fraction %.12g\n", singles, mixed, ratio );
}

void mixedArea() {
	Bed::Raster r( 1 );
	Bed b;
	auto sample = []( V2 p ) {
		auto t = fabrication::paving( V2{ 525, 450 } );
		auto& q = t.body;
		q.id = 1 + ( p.x < 25 );
		q.thicknessM = .1;
		q.data.connectedFraction = .17;
		q.data.capillaryFraction = .10;
		q.data.sorptivityKgM2RootS = .09;
		q.data.conductivityMps = 0;
		q.data.retainedMm = 0;
		t.deposit.thicknessM = 0;
		return t;
	};
	for ( float x : { 0.f, 25.f } ) {
		float z = x > 0 ? 0 : 1;
		V3 a{ x, 0, z }, v{ x + 25, 0, z }, c{ x + 25, 50, z }, d{ x, 50, z };
		r.facet( a, v, c, sample );
		r.facet( a, c, d, sample );
	}
	r.ground.seal();
	b.finish( r );
	Block patch;
	patch.survey( r.ground );
	patch.place( 0, .001 );
	auto f = water();
	auto pair = wetting::InterfaceScale::at( f, f, wetting::gravity );
	need( b.contacts.size() == 2, "Projection merged distinct support" );
	auto wet = b.accept( 0, patch, pair, f, .001, 1., 0. );
	need( wet.pore > 0 && wet.pore < .001 && b.phases[0].liquid.amount() == 0 &&
			  b.phases[1].liquid.amount() > 0,
		  "Pores above the waterline stole water" );
	auto high = b.accept( 0, patch, pair, f, .002, 1., .001 );
	need( high.pore > wet.pore && b.phases[0].liquid.amount() > 0, "Direct rain ignored dry high stone" );
	need( std::abs( high.total() - .002 ) < 1e-12, "Persistent wet inventory" );
	printf( "Vertical split, pore %.9gmm after pond and %.9gmm after rain\n", 1000 * wet.pore,
			1000 * high.pore );
}
// Begin completely dry, sweep a finite dose in from an adjacent
// hydraulic face and then compare a rain dose and an overtopping sweep.
void advanceOverBed() {
	Bed::Raster r( 1 );
	const auto material = []( V2 p ) {
		auto section = fabrication::paving( V2{ 525, 450 } );
		auto& layer = section.body;
		layer.id = p.x < 25 ? 1 : 2;
		layer.thicknessM = .1f;
		layer.data.connectedFraction = .17f;
		layer.data.capillaryFraction = .10f;
		layer.data.sorptivityKgM2RootS = .09f;
		layer.data.conductivityMps = 0;
		layer.data.retainedMm = 0;
		section.deposit.thicknessM = 0;
		return section;
	};
	// The first half of the footprint rises from zero to a 1 cm
	// terrace. Flooding the ramp to its top takes 2.5 mm on plan.
	for ( float x : { 0.f, 25.f } ) {
		const float z = x > 0 ? 1.f : 0.f;
		V3 a{ x, 0, z }, b{ x + 25, 0, 1 }, c{ x + 25, 50, 1 }, d{ x, 50, z };
		r.facet( a, b, c, material );
		r.facet( a, c, d, material );
	}
	r.ground.seal();
	Tile tile;
	tile.surface.survey( r.ground );
	tile.bed.finish( r );
	auto test = [&]( double before, double after, double rain, bool expectHigh ) {
		auto t = tile;
		Block west;
		west.survey( r.ground );
		t.surface.place( 0, before );
		t.chargeM = before;
		constexpr double dt = 1. / 15.;
		west.next[0].x = float( ( after - before - rain ) * t.surface.pitchM() / dt );
		auto f = water();
		const auto paid =
			t.settle( nullptr, f, f, dt, wetting::gravity, after, rain, 1., 0., &west, nullptr, -1, {}, true );
		const double toe = t.bed.phases[0].liquid.amount(), top = t.bed.phases[1].liquid.amount();
		printf( "Ramp before %.5g after %.5g direct %.5g bottom %.10g high %.10g kg/m2\n", before, after, rain,
				toe, top );
		fflush( stdout );
		need( toe > 0 && ( ( top > 0 ) == expectHigh ), "Wrong support absorbed a moving front" );
		need( std::abs( paid.mobile + paid.held + paid.passed - after ) < 1.e-12,
			  "Moving front lost its supply" );
	};
	test( 0, .001, 0, false );
	test( .004, .001, 0, false );
	test( .001, .004, 0, true );
	test( 0, .001, .001, true );
	test( .001, .001, 0, false );
}

void family() {
	const auto ref = water();
	int samples = 0;
	for ( const auto& row : resources::Fabric::all ) {
		auto bed = fabrication::paving( V2{ 435, 320 } );
		bed.body.data = row.data;
		bed.body.material = row.uuid;
		bed.body.thicknessM = row.data.referenceThicknessM;
		bed.deposit.thicknessM = 0;
		const auto a = wetting::Lining::from( bed, ref );
		for ( double T : { 278.15, 293.15, 320.15 } ) {
			const auto f = water( T );
			const auto scale = wetting::InterfaceScale::at( ref, f, wetting::gravity );
			wetting::Absorbed s;
			auto q = s.respond( a, scale, f, .008, 6., 0. );
			auto before = s.amount();
			need( std::abs( q.total() - .008 ) < 1e-13 && !q.percolated, "Closed backing" );
			if ( !row.data.connectedFraction )
				need( q.pore == 0, "Solid absorbed water" );
			auto x = s.respond( a, scale, f, .008, 0., 0., 1.e5 );
			need( std::abs( x.total() - .008 ) < 1e-12 && s.amount() <= before, "Pressure created water" );
			auto dry = s.respond( a, scale, f, 0, 3., 0. );
			need( !dry.total() && !s.amount(), "Material leaked prior inventory" );
			++samples;
		}
	}
	printf( "Profile probes %d\n", samples );
}
void census() {
	const auto time = Clock::now();
	Bed::Raster scratch( 8 );
	auto f = water();
	const auto pair = wetting::InterfaceScale::at( f, f, wetting::gravity );
	double worst = 0, peakHeld = 0, peakTravel = 0, dust = 0, navg = 0, maxN = 0, minN = 1;
	unsigned tiles = 0, n = 0, many = 0, sites = 0;
	size_t bytes = 0;
	for ( V2 region : { V2{ 0, 0 }, V2{ 10000, 0 }, V2{ 35000, -10000 }, V2{ -105000, 225000 } } )
		for ( int y : { 0, 6, 7, 8, 9, 10, 11, -8, -9, -10, -11 } )
			for ( int x = -3; x < 4; x++ ) {
				scratch.survey( region + V2{ x * 50.f, y * 50.f } );
				Bed bed;
				bed.finish( scratch );
				Block b;
				b.survey( scratch.ground );
				++tiles;
				n += unsigned( bed.contacts.size() );
				bytes += bed.contacts.size() * ( sizeof( Footprint ) + sizeof( History ) ) +
						 bed.partitions.knots.size() * sizeof( Profile::Knot );
				for ( unsigned k = 0; k < b.film.size(); k++ ) {
					sites++;
					many += bed.first[k + 1] - bed.first[k] > 1;
					auto a = bed.accept( k, b, pair, f, .00018, 31., .00018 );
					peakHeld = std::max( peakHeld, a.pore );
					peakTravel = std::max( peakTravel, a.mobile );
					worst = std::max( worst, std::abs( a.total() - .00018 ) );
					navg += a.n2;
					minN = std::min( minN, a.n2 );
					maxN = std::max( maxN, a.n2 );
					for ( auto j = bed.first[k]; j < bed.first[k + 1]; j++ ) {
						const auto& part = bed.contacts[j];
						dust += part.areaFraction * part.bond.loose.kgM2 * b.pitchM() * b.pitchM();
					}
					b.place( k, a.mobile );
					auto dry = bed.accept( k, b, pair, f, 0., 1., 0. );
					need( dry.total() == 0 && bed.storedKgM2( k ) == 0,
						  "Dry receiver retained phantom liquid" );
				}
			}
	printf( "Real material census %u pages %u sites %u mixed %u supports %.6g kg cover n=(%.5g %.5g %.5g), max "
			"%.9g mm pore %.9g mm mobile residual %.7g m. %zu bytes %.4gs\n",
			tiles, sites, many, n, dust, sqrt( minN ), sqrt( navg / sites ), sqrt( maxN ), 1000 * peakHeld,
			1000 * peakTravel, worst, bytes, std::chrono::duration<double>( Clock::now() - time ).count() );
	fflush( stdout );
	need( maxN > minN && minN > 0 && peakHeld > 0 && peakTravel > 0 && many > 0 && worst < 1.e-12,
		  "Lost surface variation or debit" );
}
} // namespace
int main() {
	clippedShare();
	localUptake();
	mixedArea();
	advanceOverBed();
	census();
	family();
}
