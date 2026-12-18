#include "Engine/Core/SimulationTime.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <limits>

using namespace engine::core;

int main() {
	for ( unsigned parts : { 1u, 2u, 3u, 7u, 11u, 73u, 1000u } ) {
		auto sample = SimulationSpan::seconds( 1. / ( parts * SimulationHz ) );
		auto state = SimulationSpan::ticks( 0 ).split( 0 );
		unsigned count = 0;
		for ( unsigned i = 0; i < parts; ++i ) {
			state = sample.split( state.remainder );
			count += state.ticks;
		}
		if ( count != 1 || state.remainder != 0 ) {
			std::fprintf( stderr, "%u parts delivered %u ticks and %.12g fractional units\n", parts, count,
						  double( state.remainder ) );
			return 1;
		}
	}
	assert( SimulationSpan::ticks( 120 ).split( 250000 ).remainder == 250000 );
	for ( auto invalid : { -1., 1.01, std::numeric_limits<double>::quiet_NaN() } ) {
		try {
			(void)SimulationSpan::seconds( invalid );
			assert( false );
		} catch ( const std::invalid_argument& ) {
		}
	}
	std::puts( "Exact ticks and 1, 2, 3, 7, 11, 73 and 1000 elapsed partitions agree." );
}
