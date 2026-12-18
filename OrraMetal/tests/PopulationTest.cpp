#include "Game/Physics/Fluid.hpp"
#include "Game/Physics/Submission.hpp"
#include <array>
#include <chrono>
#include <cstdio>
#include <stdexcept>
using namespace orra;
using namespace orra::physics;
namespace {
void check( bool ok, const char* issue ) {
	if ( !ok )
		throw std::runtime_error( issue );
}
using Clock = std::chrono::steady_clock;
double since( Clock::time_point start ) {
	return 1000. * std::chrono::duration<double>( Clock::now() - start ).count();
}
void test( unsigned wanted ) {
	std::array<Collider, 257> environment{};
	environment[0] = {
		.id = 1ull << 60, .shape = { Geometry::Box, { 1500, 1500, 5 } }, .positionCm = { 0, 0, -5 } };
	for ( unsigned i = 0; i < 256; ++i ) {
		auto& c = environment[i + 1];
		const float x = float( i % 16 ) * 134 - 1005;
		const float y = float( i / 16 ) * 134 - 1005;
		const float h = 18.f + float( 37 * i % 137 );
		c = { .id = ( 1ull << 60 ) + i + 1,
			  .shape = { Geometry::Box, { 20.f + float( i % 17 ), 12.f + float( i % 11 ), h * .5f } },
			  .positionCm = { x, y, h * .5f } };
		c.rotation = simd_quaternion( float( i ) * .5343f, V3{ 0, 0, 1 } ).vector;
	}
	RigidIndex index;
	index.build( environment );
	Particles particles;
	weather::Exposure air;
	air.windMps = { -1.6f, .76f, .32f };
	std::array modes{ Material::Chip, Material::Splinter, Material::Smoke, Material::Spark,
					  Material::Oil,  Material::Spray,	  Material::Dust,  Material::Thread };
	unsigned calls = 0;
	for ( unsigned key = 1; particles.active().size() < wanted; ++key ) {
		check( key <= wanted, "Emitter failed to fill physical pool" );
		const V3 p = { float( ( key * 613u ) % 2053 ) - 1026.f, float( ( key * 607u ) % 2027 ) - 1013.f,
					   float( ( key * 523u ) % 178 ) + .25f };
		particles.emit( { key, modes[key % modes.size()], p, { 0, 0, -1 }, { 2, .35f, -4 }, 2.7f, .35f, .5f } );
		++calls;
	}
	const unsigned live = unsigned( particles.active().size() );
	check( live >= wanted && live <= Particles::maximum, "Missing requested trajectories" );
	if ( wanted == Particles::maximum ) {
		particles.emit( { calls + 1u, Material::Dust, { 0, 0, 180 }, { 0, 1, 0 }, { 1, 2, 3 }, 2, .5f, 0 } );
		check( particles.denied() > 0 && particles.active().size() == live, "Overflow lost a live particle" );
	} else
		check( !particles.denied(), "Unexpected admission failure" );
	auto copy = particles;
	FluidWorld fluid, other;
	Submission send;
	std::vector<ParticleInstance> out( Submission::capacity );
	auto packed = send.write( out, { 0, 0, 0 }, true, {}, {}, particles.active() );
	check( packed.opaque + packed.transparent == live, "Truncated submission" );
	uint64_t swept = 0;
	std::array<double, 16> cost{}, pack{};
	for ( unsigned n = 0; n < cost.size(); ++n ) {
		swept += particles.active().size();
		auto t = Clock::now();
		particles.step( index, fluid, air, earth );
		cost[n] = since( t );
		const bool shift = n == 2;
		t = Clock::now();
		const auto counts =
			send.write( out, shift ? V3{ -2500, 1250, 0 } : V3{}, n == 4, {}, {}, particles.active() );
		pack[n] = since( t );
		check( counts.opaque + counts.transparent == particles.active().size(),
			   "Population stream changed size" );
		for ( unsigned k = 0; k < counts.opaque + counts.transparent; ++k ) {
			const auto& q = out[k];
			check( q.prior.w == ( n == 4 ? 0.f : 1.f ), "History used a recycled or missing slot" );
			if ( shift )
				check( simd_length( q.centre.xyz - q.prior.xyz + V3{ 2500, -1250, 0 } ) < 150.f,
					   "Rebase discontinuity across packed history" );
		}
		// Invert work order, keep the commit order.
		if ( n < 2 ) {
			copy.stepBatch( index, other, air, earth, nullptr, nullptr, []( size_t count, const auto& f ) {
				for ( size_t i = count; i > 0; --i )
					f( i - 1 );
			} );
			check( particles.digest() == copy.digest(), "Population depends on worker order" );
		}
	}
	check( particles.impacts() > 0 && !particles.active().empty(),
		   "Missing real contacts or surviving trajectories" );
	std::sort( cost.begin(), cost.end() );
	std::sort( pack.begin(), pack.end() );
	std::printf( "Population %u trajectories, %u emitters, %llu particle intervals, %u impacts, %zu retained, "
				 "%u denied. "
				 "CPU ms per local interval min/median/peak %.4f %.4f %.4f pack median/peak %.4f %.4f\n",
				 live, calls, (unsigned long long)swept, particles.impacts(), particles.active().size(),
				 particles.denied(), cost.front(), cost[cost.size() / 2], cost.back(), pack[pack.size() / 2],
				 pack.back() );
	std::fflush( stdout );
}
} // namespace
int main() {
	for ( unsigned n : { 3072u, 16384u, 65536u, 100000u, Particles::maximum } )
		test( n );
}
