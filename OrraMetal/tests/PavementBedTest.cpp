#include "Physics/PavementBed.hpp"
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
	auto wet = b.accept( 0, patch.film[0], pair, f, .001, 1., 0. );
	need( wet.pore > 0 && wet.pore < .001 && b.phases[0].liquid.amount() == 0 &&
			  b.phases[1].liquid.amount() > 0,
		  "Pores above the waterline stole water" );
	auto high = b.accept( 0, patch.film[0], pair, f, .002, 1., .001 );
	need( high.pore > wet.pore && b.phases[0].liquid.amount() > 0, "Direct rain ignored dry high stone" );
	need( std::abs( high.total() - .002 ) < 1e-12, "Persistent wet inventory" );
	printf( "Vertical split, pore %.9gmm after pond and %.9gmm after rain\n", 1000 * wet.pore,
			1000 * high.pore );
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
					auto a = bed.accept( k, b.film[k], pair, f, .00018, 31., .00018 );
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
					auto dry = bed.accept( k, b.film[k], pair, f, 0., 1., 0. );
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
	mixedArea();
	census();
	family();
}
