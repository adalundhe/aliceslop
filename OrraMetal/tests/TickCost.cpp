// Isolate ordinary C++ allocations inside the live rig step. No change to
// the game allocator. Offscreen rendering and streaming have separate tests.
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Garments/Drape.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <stdexcept>

namespace {
thread_local unsigned calls = 0;
}
void* operator new( std::size_t size ) {
	++calls;
	if ( void* block = std::malloc( size ? size : 1 ) )
		return block;
	throw std::bad_alloc();
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
namespace {
using namespace orra;
constexpr int passes = 5, ticks = 480;
struct Cost {
	std::array<double, passes * ticks> us{};
	int count = 0, slow = 0;
	double peak = 0;
	unsigned allocations = 0;
	void sample( int n, double value, unsigned requests ) {
		if ( value > peak ) {
			peak = value;
			slow = n;
		}
		us[count++] = value;
		allocations += requests;
	}
	void show( const char* label ) {
		if ( !count )
			throw std::runtime_error( "Missing phase" );
		std::sort( us.begin(), us.begin() + count );
		std::printf( "%s n %d median %.1f p95 %.1f max %.1f us at %d, scalar new calls %u\n", label, count,
					 us[count / 2], us[( count * 95 ) / 100], peak, slow, allocations );
	}
};
void measure( bool sprint, bool dash = false ) {
	const int leave = dash ? 360 : 240;
	using Clock = std::chrono::steady_clock;
	City city;
	city.stream( {} );
	Cast cast;
	Cost travel, landing, release, air;
	const auto study = Drape{}.study();
	std::array<uint64_t, ticks> expected{};
	for ( int pass = -1; pass < passes; ++pass ) {
		Rig rig;
		rig.attachStrands( study );
		if ( dash )
			rig.position.x = -765.f;
		for ( int n = 0; n < ticks; ++n ) {
			const bool run = sprint && n >= 24 && n < leave;
			const bool held = run || ( !sprint && n == 72 );
			const bool prior = rig.airborne();
			const unsigned before = calls;
			const auto start = Clock::now();
			rig.stepTick( held ? V2{ 1, 0 } : V2{}, run, city, cast,
						  n == ( dash	  ? 191
								 : sprint ? 120
										  : 72 ),
						  dash && n == 122 );
			const auto dt = std::chrono::duration<double, std::micro>( Clock::now() - start ).count();
			const unsigned requests = calls - before;
			const auto stamp = rig.digest();
			if ( pass < 0 )
				expected[n] = stamp;
			else {
				if ( expected[n] != stamp )
					throw std::runtime_error( "Rig repeat diverged" );
				auto& bucket = rig.airborne() ? air : prior ? landing : n >= leave ? release : travel;
				bucket.sample( n, dt, requests );
			}
		}
	}
	std::printf( "%s jump, 120 Hz, excludes setup, digest, city streaming, video and GPU.\n",
				 dash	  ? "Dash"
				 : sprint ? "Running"
						  : "Standing" );
	travel.show( "Approach and load" );
	air.show( "Air" );
	landing.show( "Landing" );
	release.show( "Release and rest" );
	if ( travel.allocations || air.allocations || landing.allocations || release.allocations )
		throw std::runtime_error( "Unexpected allocation in an unshared rig tick" );
}
} // namespace
int main() {
	measure( false );
	measure( true );
	measure( true, true );
}
