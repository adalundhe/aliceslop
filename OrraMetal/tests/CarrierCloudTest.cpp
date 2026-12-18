#include "Game/Physics/CarrierHistory.hpp"
#include "Resources/Generated/Matter.hpp"
#include <cstdio>
#include <stdexcept>
namespace {
using namespace orra;
using namespace orra::physics;
using namespace carrier_cloud;
void check( bool q, const char* x ) {
	if ( !q )
		throw std::runtime_error( x );
}
void flow() {
	constexpr auto count = field::CarrierHistory::capacity;
	field::CarrierHistory current;
	std::array<impact::Carrier, count> input{};
	std::array<FieldBatch, count> batch{};
	std::array<unsigned, field::CarrierHistory::maxGroups> work{};
	const auto id = resources::Matter::all[1].uuid;
	for ( unsigned i = 0; i < count; ++i )
		input[i] = { 1ull + 33 * i,
					 8,
					 { float( i ) - 62.f, 0.f, 500.f },
					 { -.25f, 2.1f, 0 },
					 18.f,
					 float( i ) * .022f,
					 id,
					 { .68f, .40f, 1.70f },
					 std::numbers::pi_v<float> * 18.f * 18.f,
					 0 };
	const M4 clip = simd_matrix( V4{ 1, 0, 0, 0 }, V4{ 0, 1.7f, 0, 0 }, V4{ 0, 0, 0, 1 }, V4{ 0, 0, 2, 0 } );
	field::Observer observer{ V3{}, V3{}, clip, false };
	const auto submit = [&]() {
		check( current.write( input, observer, batch ) == count, "Lost emitter" );
		check( field::schedule( batch, work ) == work.size(), "Field groups truncated" );
	};
	submit();
	const auto start = batch;
	for ( auto& q : input ) {
		q.ageSeconds += 1.f / 60;
		q.trajectoryAgeSeconds += 1.f / 60;
		q.worldCm += q.velocityMps * ( 100.f / 60 );
	}
	submit();
	double peak = 0., spectral = 0., volume = 0., travel = 0.;
	unsigned sites = 0;
	for ( unsigned i = 0; i < count; ++i ) {
		const auto& p = start[i];
		const auto& q = batch[i];
		check( q.lanes == samples && q.lanes % 32 == 0 && q.prior.w > 0 && simd_all( q.prior == p.centre ) &&
				   q.limits.w == p.grain.z,
			   "Dropped prior phase or projection" );
		double sum[3]{}, area = 0;
		for ( unsigned j = 0; j < q.lanes; ++j ) {
			const auto point = material( q.seed, j, q.lanes );
			const auto a = transport( point.birth, q.limits.w );
			const auto b = transport( point.birth, q.grain.z );
			const auto s = spectrum( q.limits.xyz, point.rank );
			for ( int k = 0; k < 3; ++k )
				sum[k] += double( q.grain.y ) * s[k];
			area += q.grain.y;
			peak = std::max( peak, double( simd_length( b ) * q.centre.w + q.grain.x ) );
			travel += simd_distance( a, b ) * q.centre.w;
			check( simd_all( s >= 0.f ) && simd_distance( a, b ) < .5f &&
					   std::abs( simd_length( b ) - simd_length( point.birth ) ) < 1.e-6f,
				   "Escaped flow" );
			if ( j % 4 == 1 ) {
				const auto partial = [&]( int k ) {
					V3 d{};
					d[k] = .002f;
					return ( transport( point.birth + d, q.grain.z ) -
							 transport( point.birth - d, q.grain.z ) ) /
						   .004f;
				};
				const double det = simd_dot( partial( 0 ), simd_cross( partial( 1 ), partial( 2 ) ) );
				volume = std::max( volume, std::abs( det - 1. ) );
			}
			++sites;
		}
		check( std::abs( area - input[i].areaCm2 ) < .0001, "Lost area" );
		for ( int k = 0; k < 3; ++k )
			spectral = std::max( spectral, std::abs( sum[k] / area - double( input[i].emittedRGB[k] ) ) );
	}
	auto before = batch;
	submit();
	for ( unsigned i = 0; i < count; ++i )
		check( batch[i].limits.w == batch[i].grain.z && batch[i].seed == before[i].seed,
			   "Paused phase changed" );
	std::printf( "Emission %u material points %.7f cm compound radius, mean travel %.5f cm, spectral residual "
				 "%.8g, max Jacobian residual %.7g\n",
				 sites, peak, travel / sites, spectral, volume );
	check( peak <= 18. + 1.e-5 && spectral < 1.e-6 && volume < .001 && travel / sites > .1,
		   "Cloud motion or inventory" );
}
} // namespace
int main() {
	try {
		flow();
		return 0;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "CarrierCloudTest %s\n", e.what() );
		return 1;
	}
}
