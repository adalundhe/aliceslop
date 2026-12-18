#include "Game/Lighting/Weather/Shelter.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <limits>

using namespace orra;
namespace {
using namespace shelter;
using Clock = std::chrono::steady_clock;
using Field = std::vector<Texel>;
constexpr V3 up{ 0, 0, 1 };
template <class Action> void invalid( Action action ) {
	try {
		action();
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
}
void empty() {
	const City unloaded;
	const auto clear = build( unloaded, {} );
	assert( clear.size() == Side * Side );
	for ( auto t : clear )
		assert( float( t ) == OffsetCm + City::shelterFloorCm );
	for ( float x : { 0.f, -50000.f, 40000.f } ) {
		assert( exposure( clear, V3{ x, x, City::shelterFloorCm }, up ) == 1.f );
		assert( exposure( clear, V3{ x, x, City::shelterFloorCm - .125f }, up ) == 0.f );
	}
	for ( int i = 4; i < Side - 4; ++i )
		assert( address( centreCm( i ) ) == i );
	invalid( [&] { build( unloaded, V3{ 1, 0, 0 } ); } );
	invalid( [&] { exposure( {}, V3{}, up ); } );
	invalid( [&] { exposure( clear, V3{ NAN, 0, 0 }, up ); } );
}

void compareWeather( City& city, const Field& field, V3 origin,
					 std::initializer_list<std::array<float, 3>> locations ) {
	for ( int seconds : { 0, 100, 144, 174, 215 } ) {
		city.sky = weather::Sky::at( seconds * SimulationHz );
		for ( const auto& sample : locations ) {
			const V3 p{ sample[0], sample[1], sample[2] };
			const auto local = city.climate( origin + p );
			const auto outside = city.climate( origin + p, false );
			const float access = exposure( field, p, up );
			if ( local.sheltered != ( access == 0.f ) )
				std::fprintf( stderr, "Wrong exposure at %.2f %.2f %.2f, expected covered %d\n", p.x, p.y, p.z,
							  int( local.sheltered ) );
			assert( local.sheltered == ( access == 0.f ) );
			assert( local.rain == outside.rain * access && local.snow == outside.snow * access &&
					local.sleet == outside.sleet * access && local.wetness == outside.wetness * access &&
					local.snowCover == outside.snowCover * access );
		}
	}
}

// Verify that a nearly vertical receiver under a canopy cannot project up
// beyond it. Also check that a high point stays exposed when tilted back.
void steep( const Field& field ) {
	int tests = 0, underground = 0, ground = 0, sky = 0;
	const V3 oblique = simd_normalize( V3{ 1.f, 0.f, .0125f } );
	for ( int y = 5; y < Side - 5; y += 5 )
		for ( int x = 5; x < Side - 5; x += 5 ) {
			float z = -float( field[x + y * Side] ) - OffsetCm;
			if ( z <= 200.f )
				continue;
			const float offset =
				.45f * std::min( centreCm( x + 1 ) - centreCm( x ), centreCm( x ) - centreCm( x - 1 ) );
			const V3 p{ centreCm( x ) + offset, centreCm( y ), 0 };
			++tests;
			underground += exposure( field, p + up * ( City::shelterFloorCm - .125f ), oblique ) == 1.f;
			ground += exposure( field, p, oblique ) == 1.f;
			sky += exposure( field, p + up * ( z + 200.f ), V3{ -oblique.x, 0, oblique.z } ) == 0.f;
		}
	assert( tests > 0 && underground == 0 && ground == 0 && sky == 0 );
	std::fprintf(
		stderr,
		"Steep receivers in %d canopied cells, %d underground exposed, %d street exposed, %d high hidden\n",
		tests, underground, ground, sky );
}

void sample( City& city, const Field& field, V3 origin ) {
	// Query the authoritative climate at stored XYs. Only values within
	// one binary16 rounding interval of a threshold can be ambiguous.
	int ambiguous = 0, tests = 0, covered = 0;
	for ( int y = 6; y < Side - 4; y += 43 )
		for ( int x = 5; x < Side - 4; x += 37 )
			for ( float z : { -80.f, 0.f, 317.f, 902.f, 1490.f } ) {
				const V3 p{ centreCm( x ), centreCm( y ), z };
				const bool roof = city.climate( origin + p ).sheltered;
				const bool blocked = exposure( field, p, up ) == 0.f;
				covered += blocked;
				++tests;
				if ( roof != blocked ) {
					std::fprintf( stderr, "Climate mismatch %.2f %.2f %.2f, packed %.4f\n", p.x, p.y, p.z,
								  float( field[x + y * Side] ) );
					const float h = std::abs( float( field[x + y * Side] ) );
					assert( std::abs( h - OffsetCm - z ) <= h / 1024.f );
					++ambiguous;
				}
			}
	assert( covered > 0 && covered < tests && ambiguous * 100 < tests );
	steep( field );
	int triangles = 0, quads = 0, slopes = 0;
	float maxGradient = 0.f;
	city.forEachShelter(
		[]( auto... ) {},
		[&]( V3 world, V2 u, V2 v, V2 rise, bool triangle ) {
			if ( triangle )
				++triangles;
			else
				++quads;
			const V2 gradient = u * rise.x + v * rise.y;
			maxGradient = std::max( maxGradient, simd_length( gradient ) );
			if ( simd_length_squared( gradient ) < .001f )
				return;
			const float d = u.x * v.y - u.y * v.x;
			const V2 middle =
				( world - origin ).xy + V2{ v.y - u.y, u.x - v.x } * ( ( triangle ? 1.f / 3.f : .5f ) / d );
			if ( simd_reduce_max( simd_abs( middle ) ) > 4000.f )
				return;
			const V2 centre{ centreCm( address( middle.x ) ), centreCm( address( middle.y ) ) };
			auto onRoof = [&]( V2 point ) {
				const V2 relative = point - ( world - origin ).xy;
				const float s = simd_dot( relative, u ), t = simd_dot( relative, v );
				return s >= 0.f && s <= 1.f && t >= 0.f && t <= 1.f && ( !triangle || s + t <= 1.f );
			};
			if ( !onRoof( centre ) )
				return;
			const auto point = centre + simd_normalize( gradient ) * 3.f;
			if ( !onRoof( point ) )
				return;
			const V3 n = simd_normalize( V3{ -gradient.x, -gradient.y, 1.f } );
			const auto pos = [&]( V2 xy ) {
				return V3{ xy.x, xy.y, world.z + simd_dot( xy - ( world - origin ).xy, gradient ) };
			};
			const V3 p = pos( point );
			// Exclude intersections where a second roof actually covers the first.
			if ( city.climate( origin + p + up * .125f ).sheltered ||
				 city.climate( origin + pos( centre ) + up * .125f ).sheltered )
				return;
			assert( !city.climate( origin + p + up * 4.f ).sheltered &&
					city.climate( origin + p - up * 4.f ).sheltered );
			assert( exposure( field, p, n ) == 1.f && exposure( field, p - up * 4.f, n ) == 0.f &&
					exposure( field, p + up * 4.f, n ) == 1.f );
			++slopes;
		} );
	assert( slopes > 0 );
	std::fprintf( stderr, "Slope maximum %.4f\n", maxGradient );
	std::fprintf(
		stderr,
		"Shelter (%.0f %.0f) %d/%d covered, %d threshold ties, %d triangles, %d quads, %d slope checks\n",
		origin.x, origin.y, covered, tests, ambiguous, triangles, quads, slopes );
}

// A traversal exclusion below the pavement must neither dry a river
// nor invalidate a real soffit. Check the same receipts after rebasing.
void waterways() {
	City city;
	for ( int parcel : { 2, 3, 75, 198, 199 } ) {
		const V3 base{ parcel * City::block, 0, 0 };
		for ( float dx : { 0.f, 2500.f } ) {
			const V3 origin = base + V3{ dx, 2500, 0 };
			city.stream( origin );
			auto field = build( city, origin );
			for ( float x : { 1760.f, 2500.f, 3110.f } ) {
				const V3 river = V3{ x - dx, 17, -57 };
				V3 deck = river;
				deck.z = 0;
				assert( exposure( field, river, up ) == ( x == 2500.f ? 0.f : 1.f ) );
				assert( exposure( field, deck, up ) == 1.f );
				compareWeather( city, field, origin,
								{ { river.x, river.y, river.z }, { deck.x, deck.y, deck.z } } );
			}
		}
	}
	std::puts( "Five reaches, two render origins, both banks, under bridge and above" );
}

void districts() {
	City city;
	std::vector<double> times;
	auto stream = [&]( V3 origin ) {
		city.stream( origin );
		const auto start = Clock::now();
		auto field = build( city, origin );
		times.push_back( std::chrono::duration<double, std::milli>( Clock::now() - start ).count() );
		return field;
	};
	const auto first = stream( {} );
	sample( city, first, {} );
	compareWeather( city, first, {},
					{ {},
					  { -880, 0, 0 },
					  { -880, 0, 1800 },
					  { 1500, 2500, 0 },
					  { 1500, 2500, 1500 },
					  { 992, 2500, 0 },
					  { 988, 2500, 0 },
					  { 1110, -415, 0 },
					  { 1110, -380, 0 },
					  { 1110, -415, 360 },
					  { 1600, 720, -512 } } );
	const auto other = stream( V3{ 2500, 0, 0 } );
	int mismatches = 0;
	for ( int y = -1000; y < 1000; y += 10 )
		for ( int x = 250; x < 2250; x += 10 ) {
			const int row = address( y + 5.f ) * Side;
			mismatches += first[row + address( x + 5.f )] != other[row + address( x - 2500.f + 5.f )];
		}
	std::fprintf( stderr, "Shelter seam, %d changed thresholds out of 40000\n", mismatches );
	assert( mismatches == 0 );
	for ( int i = 2; i <= 12; ++i )
		stream( V3{ 2500.f * i, 0, 0 } );
	std::sort( times.begin() + 1, times.end() );
	std::fprintf( stderr, "Shelter %zu bytes, cold %.3f ms, 12 changes median %.3f ms, max %.3f ms\n",
				  first.size() * sizeof( Texel ), times.front(), .5 * ( times[6] + times[7] ), times.back() );
	const V3 choir{ City::choirX * City::block, City::choirY * City::block, 0 };
	const auto far = stream( choir );
	sample( city, far, choir );
	compareWeather( city, far, choir, { { 1500, 2500, 0 }, {}, { 1500, 2500, 1500 } } );
	const V3 theatre{ 150 * City::block, -110 * City::block, 0 };
	const auto remote = stream( theatre );
	sample( city, remote, theatre );
	compareWeather( city, remote, theatre, { { 2500, 2610, 0 }, { 2500, 2610, 2000 }, { 2500, 920, 0 } } );
	// The same world XY after eviction cannot see the previous district.
	assert( exposure( remote, V3{ 1500, 2500, 0 } - theatre, up ) == 1.f );
	assert( stream( {} ) == first );
}
} // namespace

int main() {
	empty();
	districts();
	waterways();
}
