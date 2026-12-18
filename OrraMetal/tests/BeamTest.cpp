#include "Game/Lighting/FixtureBuffer.hpp"
#include "Game/Runtime/LightGrid.hpp"
#include <cassert>
#include <cstdio>
#include <vector>

namespace {
using namespace orra;
using namespace orra::fixture;

void rejected( auto fn ) {
	try {
		fn();
	} catch ( const std::invalid_argument& ) {
		return;
	}
	assert( false );
}

void power() {
	constexpr int steps = 65536;
	double meanError = 0., worstPacked = 0.;
	for ( unsigned k = 0; k < resources::LightRole::all.size(); ++k ) {
		Placement p{ 3, 2, { 0, 0, -1 }, Role( k ), Transfer::Static };
		const Beam b = beam( p.role );
		const auto stored = direction( p );
		const auto gpu = decode( stored.w );
		assert( gpu.power == b.power );
		double integral = 0.;
		for ( int i = 0; i < steps; ++i ) {
			const double t = ( i + .5 ) * 2. / steps - 1.;
			const V3 ray{ float( std::sqrt( 1. - t * t ) ), 0.f, float( -t ) };
			const double target =
				1. - b.fraction + b.fraction * 2. * ( b.power + 1. ) * std::pow( std::max( 0., t ), b.power );
			const float a = outgoing( p, ray );
			const float actual = distribution( gpu, simd_dot( stored.xyz, ray ) );
			assert( std::abs( a - target ) < 8.e-6 && a >= 0.f );
			integral += actual / steps;
			worstPacked = std::max( worstPacked, std::abs( actual - target ) );
		}
		assert( outgoing( p, V3{ 0.f, 0.f, -1.f } ) > 1.f );
		assert( outgoing( p, V3{ 0.f, 0.f, 1.f } ) < 1.f );
		meanError = std::max( meanError, std::abs( integral - 1. ) );
	}
	assert( meanError < 1e-6 && worstPacked < 2.e-5 );
	std::printf( "All %zu angular profiles, %d samples each. Peak mean power error %.9g and point error %.9g\n",
				 resources::LightRole::all.size(), steps, meanError, worstPacked );
	rejected( [] { (void)beam( Role( 255 ) ); } );
	rejected( [] { (void)direction( Placement{ 0, 0, {}, Role::Street, Transfer::Static } ); } );
	rejected( [] { (void)direction( Placement{ 0, 0, { 0, NAN, 0 }, Role::Street, Transfer::Static } ); } );
}

void packing() {
	for ( unsigned count = 0; count <= 139; ++count ) {
		std::vector<V4> locations;
		std::vector<Placement> positions;
		std::vector<const Source*> fixtures;
		for ( unsigned i = 0; i < count; ++i ) {
			locations.push_back( V4{ .25f + i, .5f + i, 125.f, float( i + 1 ) } );
			positions.push_back( { 83, i, { 0, 0, -1 }, Role( i % 7 ), Transfer::Static } );
			fixtures.push_back( &resources::Fixture::all[i % resources::Fixture::all.size()] );
		}
		const Palette table( locations, fixtures );
		auto bytes = encode( table, locations, positions );
		assert( bytes.size() == std::max<size_t>( 16, ( 2 * count + ( count + 1 ) / 2 ) * sizeof( V4 ) ) );
		if ( !count )
			continue;
		assert( std::memcmp( locations.data(), bytes.data(), count * sizeof( V4 ) ) == 0 );
		for ( unsigned i = 0; i < count; ++i ) {
			V4 axis;
			Packed optic;
			std::memcpy( &axis, bytes.data() + ( count + ( count + 1 ) / 2 + i ) * sizeof( V4 ),
						 sizeof( axis ) );
			std::memcpy( &optic, bytes.data() + count * sizeof( V4 ) + i * sizeof( Packed ), sizeof( optic ) );
			assert( simd_equal( axis, direction( positions[i] ) ) );
			assert( simd_equal( __builtin_convertvector( optic, V4 ), table.at( i ) ) );
		}
		LocalShadows selected{};
		for ( unsigned i = 0; i < 6; ++i )
			selected.lampIDs[i] = ( i * 23u ) % count;
		fixture::select( selected, table, positions );
		assert( selected.fixtureCount == count );
		for ( unsigned i = 0; i < 6; ++i ) {
			const auto key = selected.lampIDs[i];
			assert( simd_equal( selected.optics[i], table.at( key ) ) );
			assert( simd_equal( selected.beam[i], direction( positions[key] ) ) );
		}
		positions.pop_back();
		rejected( [&] { (void)encode( table, locations, positions ); } );
		rejected( [&] { fixture::select( selected, table, positions ); } );
		if ( !positions.empty() )
			rejected( [&] { (void)LampPair( locations, V3{}, V3{}, positions ); } );
	}
}
void selected() {
	const V4 lamps[] = { { 0, 0, 120, 1 }, { -160, 0, 0, .82f } };
	Placement aimed[] = { { 2, 1, { 0, 0, 1 }, Role::Lure, Transfer::Static },
						  { 2, 2, { 1, 0, 0 }, Role::Work, Transfer::Static } };
	const LampPair omni( lamps, {}, {} );
	assert( omni.ids[0] == 0 );
	const LampPair beamToward( lamps, {}, {}, aimed );
	assert( beamToward.ids[0] == 1 );
	assert( beamToward.lights[0].w == lamps[1].w );
	aimed[0].axis.z = -1;
	const LampPair reaimed( lamps, {}, {}, aimed );
	assert( reaimed.ids[0] == 0 && reaimed.lights[0].w == lamps[0].w );
}
} // namespace
int main() {
	power();
	packing();
	selected();
	std::puts( "Verified aligned fixture records, camera ranking, invalid directions and missing placements" );
}
