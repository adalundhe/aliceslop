#include "Game/Physics/FieldView.hpp"
#include "Game/Graphs/Generated/PlumeYield.hpp"
#include "Resources/Generated/FieldOutlet.hpp"
#include <chrono>
#include <cstdio>
#include <vector>
#include <stdexcept>

using namespace orra;
using namespace orra::physics;
namespace {
void check( bool b, const char* why ) {
	if ( !b )
		throw std::runtime_error( why );
}
void kernelCheck() {
	using namespace field_sample;
	for ( float length : { 0.f, .001f, .1f, 1.25f, 5.2f, 90.f, 240.f } ) {
		double total = 0., centre = 0.;
		constexpr unsigned n = 125000;
		for ( unsigned i = 0; i < n; ++i ) {
			const float x = ( 2.f * ( float( i ) + .5f ) / n - 1.f ) * ( length + 1.f );
			const float k = trackDensity( x, length );
			check( k >= -1.e-6f && std::isfinite( k ), "Negative or invalid shutter" );
			total += k;
			centre += x * k;
		}
		const double dx = 2. * ( length + 1. ) / n;
		check( std::abs( total * dx - 1. ) < 1.e-5 && std::abs( centre * dx ) < .0001, "Shutter lost energy" );
	}
}
void reconstructionCheck() {
	using namespace field_sample;
	for ( float radius : { .01f, .2f, .75f, 1.8f, 4.f, 9.f } )
		for ( float blur : { .7f, 4.f, 12.f } )
			for ( float path : { 0.f, .001f, 1.f, 9.f, 200.f } )
				for ( float multiplicity : { .1f, 1.f, 3.f, 239.f, 30000.f } ) {
					float lens = std::hypot( radius, blur );
					float one = 3.14159265f * radius * radius;
					float area = one * multiplicity;
					float r = reconstruction( radius, area, path, lens );
					float tau = area * grainKernel( 0 ) * trackDensity( 0, path / r ) / ( r * r );
					float bound =
						one * .9375f / lens * std::min( .9375f / lens, .5f / std::max( path, .00001f ) );
					check( tau <= std::max( .125f, bound ) * 1.0001f && tau > 0,
						   "Population coalesced into opaque streak" );
					check( r >= lens && std::isfinite( r ), "Lost physical aperture" );
					check( multiplicity > 1 || std::abs( r - lens ) < .0001f, "Dilated a resolved drop" );
				}
}
void fluxCheck() {
	field::Column meter;
	for ( float strength : { 0.f, .000001f, .01f, .27f, 1.f } ) {
		for ( float g : { 0.f, 1.62f, 9.81f, 20.f } ) {
			for ( V3 phases : { V3{ 1, 0, 0 }, V3{ 0, 1, 0 }, V3{ 0, 0, 1 }, V3{ .35f, .4f, .25f } } ) {
				phases *= strength;
				meter.condition( { { 3, 9, 0 }, { 0, 0, -g }, phases.x, phases.y, phases.z, 4, .91f } );
				double mass = 0.;
				for ( const auto& b : meter.bands )
					mass += b.fluxKgM2S();
				const auto need = g > 0 ? FOrraPrecipitation::LiquidKgM2S( strength ) : 0.f;
				check( std::abs( mass - need ) <= std::max( 1.e-16, need * 2.e-6 ),
					   "Weather supply changed with phase or gravity" );
			}
		}
	}
	bool rejected = false;
	try {
		meter.condition( { .rain = 2.f } );
	} catch ( const std::invalid_argument& ) {
		rejected = true;
	}
	check( rejected, "Invalid phase accepted" );
}
field::Observer observe( V3 eye, V3 origin ) {
	M4 clip = matrix_identity_float4x4;
	clip.columns[0] = V4{ .95f, 0, 0, 0 };
	clip.columns[1] = V4{ 0, 1.69f, 0, 0 };
	clip.columns[2] = V4{ 0, 0, 0, 1 };
	clip.columns[3] = V4{ 0, 0, 2, 0 } - simd_mul( clip, simd_make_float4( eye, 0.f ) );
	return { origin, eye, clip, false };
}
void populationCheck() {
	using namespace field;
	Column sky;
	bool retained = false, split = false;
	for ( float g : { .025f, 1.62f, 9.81f, 18.f } ) {
		for ( float rate : { .0001f, .12f, .5f, 1.f } ) {
			sky.condition( { { 20, -12, 0 }, { 0, 0, -g }, rate, 0, 0, 23, .95f } );
			const V4 smooth = smoothRain( sky );
			double full = 0;
			for ( const auto& q : sky.bands )
				full += q.crossSectionM2M3();
			for ( unsigned j = 0; j < ranges.size(); ++j ) {
				double area = 0, low = 0;
				for ( unsigned i = 0; i < rainBins.size(); ++i ) {
					const auto& band = sky.bands[i];
					const auto sample = allocate( band, i, j );
					const double one = std::numbers::pi * band.radiusCm * band.radiusCm;
					check( sample.areaCm2 <= one * 1.000001, "A trace represents multiple lenses" );
					check( sample.samples <= quota( i, j ), "Overallocated field band" );
					retained |= sample.samples > 0 && sample.smoothPerM == 0;
					split |= sample.samples > 0 && sample.smoothPerM > 0;
					area += double( sample.areaCm2 ) * sample.samples;
					low += sample.smoothPerM;
				}
				area *= 1.e-4 / std::pow( double( ranges[j].edgeM ), 3 );
				check( std::abs( low - smooth[j] ) <= full * 1e-6 &&
						   std::abs( area + smooth[j] - full ) <= full * 1e-6,
					   "Missing optical section" );
			}
			check( std::abs( smooth.w - full ) < full * 1e-6, "Incomplete far extinction" );
			if ( rate == 1 && g == 9.81f )
				std::printf( "Smooth rain m^-1 %.9f %.9f %.9f %.9f\n", smooth.x, smooth.y, smooth.z, smooth.w );
		}
	}
	check( retained && split, "Optical split untested" );
	sky.condition( { { 0, 0, 0 }, earth, 0, .5f, .5f, 0, .9f } );
	check( simd_all( smoothRain( sky ) == V4{} ), "Frozen precipitation became rain" );
	FieldBatch example[4]{};
	example[0].lanes = 1;
	example[1].lanes = 64;
	example[2].lanes = 1024;
	example[3].lanes = 33;
	unsigned table[37]{};
	check( schedule( example, table ) == 37, "Dense schedule changed" );
	for ( unsigned i = 0, n = 0; i < 4; ++i )
		for ( unsigned k = 0; k < example[i].lanes; k += 32 ) {
			const unsigned item = table[n++];
			check( field_work::source( item ) == i && field_work::firstLane( item ) == k,
				   "Wrong cell in mesh work" );
		}
	for ( unsigned i : { 65534u, 65535u, 65536u, 97000u, field_work::sourceCapacity - 1 } )
		for ( unsigned first : { 0u, 32u, 4096u, 65504u } ) {
			unsigned item = field_work::pack( i, first );
			check( field_work::source( item ) == i && field_work::firstLane( item ) == first,
				   "Aliased field slot" );
		}
	bool rejected = false;
	try {
		(void)schedule( example, { table, 36 } );
	} catch ( const std::length_error& ) {
		rejected = true;
	}
	check( rejected, "Field capacity silently truncated" );
}
void fieldCheck() {
	field::Column air;
	field::WeatherHistory tape;
	auto obs = observe( V3{ 0, 0, 0 }, V3{ 999000, -740000, 0 } );
	std::vector<FieldBatch> blocks( field::weatherLimit );
	check( !tape.write( air, obs, blocks ), "Dry view scheduled weather" );
	air.condition( { { 8, 3, 0 }, earth, 1, 0, 0, 14, .95f } );
	auto count = tape.write( air, obs, blocks );
	check( count > 0, "No draw for rain" );
	for ( unsigned i = 0; i < count; ++i )
		check( blocks[i].prior.w < 0, "Birth has history" );
	const auto previous = air;
	auto partition = air;
	const V3 delta{ 2500, -2500, 0 };
	obs = observe( obs.eyeCm - delta, obs.originCm + delta );
	partition.integrate( 1. / 60 );
	air.integrate( 1. / 120 );
	air.integrate( 1. / 120 );
	for ( unsigned i = 0; i < air.bands.size(); ++i )
		check( simd_length( air.bands[i].driftM - partition.bands[i].driftM ) < 1.e-11,
			   "Partition changed trajectory" );
	count = tape.write( air, obs, blocks );
	for ( unsigned i = 0; i < count; ++i ) {
		const auto& a = blocks[i];
		check( a.prior.w > 0 && a.sweep.w == .5f &&
				   simd_length( a.centre.xyz + delta - a.prior.xyz - a.sweep.xyz / 60.f ) < .003f,
			   "Rendered history changed with origin" );
		check( a.grain.y > 0 && a.lanes && a.lanes <= 1024 && a.kind == unsigned( FieldKind::Rain ),
			   "Bad wet field" );
	}
	obs.cut = true;
	count = tape.write( air, obs, blocks );
	for ( unsigned i = 0; i < count; ++i )
		check( blocks[i].prior.w < 0, "A cut retained old motion" );
	obs.cut = false;
	std::array<double, 128> dt{};
	unsigned low = UINT32_MAX, high = 0;
	for ( auto& time : dt ) {
		air.integrate( 1. / 60 );
		const auto start = std::chrono::steady_clock::now();
		count = tape.write( air, obs, blocks );
		time = 1000. * std::chrono::duration<double>( std::chrono::steady_clock::now() - start ).count();
		unsigned workload = 0;
		for ( unsigned i = 0; i < count; ++i )
			workload += blocks[i].lanes;
		low = std::min( low, workload );
		high = std::max( high, workload );
	}
	std::sort( dt.begin(), dt.end() );
	double total = 0., opacity = 0.;
	for ( auto b : previous.bands ) {
		total += b.numberPerM3;
		opacity += b.crossSectionM2M3();
	}
	std::printf( "Shower %.3f m^-3 %.6f m^-1, visible-block candidates %u..%u, packing CPU median/p95/peak "
				 "%.4f %.4f %.4f ms\n",
				 total, opacity, low, high, dt[64], dt[121], dt.back() );
	air.condition( {} );
	check( tape.write( air, obs, blocks ) == 0 && !tape.valid, "Rain persisted on a stopped field" );
}
} // namespace
int main() {
	kernelCheck();
	reconstructionCheck();
	fluxCheck();
	populationCheck();
	fieldCheck();
	std::puts( "Weather spectrum, displacement, exposure integral and field submission passed" );
}
