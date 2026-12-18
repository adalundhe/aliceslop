// Link with City.o. Exercise the same local positions, source ordering
// and height cutoff as the nonportrait shader, independently of its grid.
#include "Game/Visibility/LightBins.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/City/City.hpp"
#include <cassert>
#include <cstdio>
#include <random>

using namespace orra;
namespace {
bool eligible( V4 lamp, V3 point ) {
	const auto ray = lamp.xyz - point;
	return lamp.w > 0 && simd_length_squared( ray ) < LightReachCm * LightReachCm &&
		   std::abs( ray.z ) < bake::GasHeightEndCm;
}

size_t check( const FineLights& bins, const std::vector<V4>& source, V3 origin, V3 p ) {
	const auto interval = bins.range( p );
	assert( interval.x <= interval.y && interval.y <= bins.ids.size() );
	for ( unsigned i = interval.x; i < interval.y; ++i ) {
		assert( bins.ids[i] < source.size() );
		if ( i > interval.x )
			assert( bins.ids[i] > bins.ids[i - 1] );
	}
	unsigned cursor = interval.x;
	auto skip = [&] {
		while ( cursor < interval.y && !eligible( bins.lamps[bins.ids[cursor]], p ) )
			++cursor;
	};
	for ( size_t i = 0; i < source.size(); ++i ) {
		auto lamp = source[i];
		lamp.xyz -= origin;
		if ( !eligible( lamp, p ) )
			continue;
		skip();
		assert( cursor < interval.y && bins.ids[cursor] == i && simd_equal( lamp, bins.lamps[i] ) );
		++cursor;
	}
	skip();
	assert( cursor == interval.y );
	return interval.y - interval.x;
}

void settings() {
	using Profile = game::orra::runtime::SharedConfig;
	auto registry = game::orra::runtime::projectRegistry();
	auto profile = [&] {
		return *engine::core::requireConfigOrThrow( Profile::loadDefaultConfig( *registry ) );
	};
	const std::vector<V4> fixtures{ V4{ -89, 0, 0, 1 }, V4{ 112, 30, 51, 1 } };
	FineLights b;
	const auto base = profile();
	b.build( fixtures, {}, base );
	assert( std::bit_cast<float>( b.offsets[3] ) == 1.f / LightPitchCm );
	registry->setGameOverrideJson( "Runtime/Shared", R"({"light_pitch_cm":256})" );
	const auto tuned = profile();
	b.build( fixtures, {}, tuned );
	assert( std::bit_cast<float>( b.offsets[3] ) == 1.f / 256 && tuned.lightGridSide == base.lightGridSide );
	for ( int x = -1400; x <= 1400; ++x )
		check( b, fixtures, {}, V3{ float( x ), 0, 0 } );
	registry->setGameOverrideJson( "Runtime/Shared", R"({"light_pitch_cm":64,"light_grid_side":16})" );
	b.build( fixtures, {}, profile() );
	assert( b.offsets.size() <= 2 * 16 * 16 + 8 && std::bit_cast<float>( b.offsets[3] ) < 1.f / 64 );
	check( b, fixtures, {}, {} );
	for ( const auto* bad : { R"({"light_grid_side":15})", R"({"light_pitch_cm":310})",
							  R"({"window_scale":0.7})", R"({"lengths_cm":50})" } ) {
		registry->setGameOverrideJson( "Runtime/Shared", bad );
		assert( !Profile::loadDefaultConfig( *registry ) );
	}
}

void edges() {
	FineLights b;
	b.build( {}, {} );
	assert( b.offsets.back() == 0 && b.lamps.size() == 1 && b.ids.size() == 1 );
	assert( !check( b, {}, {}, {} ) );
	const V3 origin{ -750000, 550000, 0 };
	std::vector<V4> lights;
	for ( int cell = -5; cell <= 5; ++cell ) {
		const auto x = cell * float( LightPitchCm );
		const V3 c = origin + V3{ x, -x, x };
		for ( float power : { 0.f, .7f, 1.f } ) {
			lights.push_back( simd_make_float4( c + V3{ LightReachCm, 0, 0 }, power ) );
			lights.push_back( simd_make_float4( c - V3{ 0, LightReachCm, 0 }, power ) );
			lights.push_back( simd_make_float4( c + V3{ 0, 0, bake::GasHeightEndCm }, power ) );
			lights.push_back( simd_make_float4( c - V3{ 0, 0, bake::GasHeightEndCm }, power ) );
		}
	}
	b.build( lights, origin );
	for ( int i = -12; i <= 12; ++i ) {
		const float x = i * float( LightPitchCm );
		const V3 c{ x, -x, x };
		for ( int axis = 0; axis < 3; ++axis )
			for ( float direction : { -1.f, 1.f } ) {
				V3 p = c;
				p[axis] = std::nextafter( c[axis], direction * INFINITY );
				check( b, lights, origin, p );
				p[axis] = c[axis] + direction * .0625f;
				check( b, lights, origin, p );
			}
		check( b, lights, origin, c );
	}
	// Widely separated sources require a larger pitch. Reversing the
	// inputs must rebuild every ordinal, even at an unchanged origin.
	lights = { V4{ -999999, -749999, -1234, 1 }, V4{ 999999, 749999, 940, 2 }, V4{ 0, 0, 0, 3 } };
	for ( int i = 0; i < 2; ++i ) {
		b.build( lights, {} );
		assert( b.offsets.size() <= FineLights::maxCells + 8 );
		for ( auto l : lights )
			check( b, lights, {}, l.xyz );
		std::reverse( lights.begin(), lights.end() );
	}
	// The gas atlas may end before the direct source list. Never cap
	// the latter, even when one cell overlaps the entire district.
	lights.assign( FineLights::maxFixtures, V4{ -512, 256, 256, 1 } );
	b.build( lights, {} );
	assert( check( b, lights, {}, lights.front().xyz ) == lights.size() );
	assert( b.offsets.back() > UINT16_MAX && b.ids.size() == b.offsets.back() );
	lights.push_back( lights.front() );
	try {
		b.build( lights, {} );
		assert( false );
	} catch ( const std::length_error& ) {
	}
	for ( float v : { -1.f, INFINITY, NAN } ) {
		try {
			b.build( { V4{ 0, 0, 0, v } }, {} );
			assert( false );
		} catch ( const std::invalid_argument& ) {
		}
	}
	b.build( { V4{ 50, 50, 50, 0 } }, {} );
	assert( b.offsets.back() == 0 );
}

void districts() {
	City city;
	FineLights b;
	std::mt19937 rng( 9127 );
	std::uniform_real_distribution<float> random( -1.f, 1.f );
	for ( V3 feet : { V3{}, V3{ 1251, 0, 0 }, V3{ 2300, 2500, -1024 }, V3{ -495000, 140000, 0 },
					  V3{ 197980, 348370, 384 }, V3{} } ) {
		const V3 origin = V3{ std::round( feet.x / 2500 ), std::round( feet.y / 2500 ), 0 } * 2500;
		city.stream( feet );
		const auto& source = city.lights;
		b.build( source, origin );
		assert( !source.empty() && b.offsets.size() <= FineLights::maxCells + 8 );
		assert( b.lamps.size() == source.size() );
		size_t candidates = 0;
		for ( size_t i = 0; i < 4096; ++i ) {
			V3 centre = i % 2 ? feet - origin : source[i % source.size()].xyz - origin;
			const V3 p = centre + V3{ random( rng ) * 1600, random( rng ) * 1600, random( rng ) * 800 };
			candidates += check( b, source, origin, p );
		}
		const size_t bytes = 4 * b.offsets.size() + 2 * b.ids.size() + sizeof( V4 ) * b.lamps.size();
		printf( "(%.0f, %.0f) %zu sources, %zu bytes, %.2f candidates/sample\n", feet.x, feet.y, source.size(),
				bytes, double( candidates ) / 4096 );
		assert( !check( b, source, origin, V3{ 0, 0, 100000 } ) );
	}
}
} // namespace
int main() {
	settings();
	edges();
	districts();
}
