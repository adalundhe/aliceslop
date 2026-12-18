#include "Game/Lighting/LayerHistory.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace orra;
using namespace layer_history;

namespace {
float halfRound( float x ) {
	return float( _Float16( x ) );
}
V4 halfRound( V4 v ) {
	for ( int i = 0; i < 4; ++i )
		v[i] = halfRound( v[i] );
	return v;
}
struct Layer {
	V4 mask;
	float weight;
	bool prior;
};
void test() {
	for ( unsigned n : { 2u, 4u, 8u } ) {
		for ( unsigned untracked = 0; untracked <= n; ++untracked ) {
			for ( int v = -256; v <= 256; ++v ) {
				auto blend =
					( unpairedSurface() * float( untracked ) + float( n - untracked ) * float( v ) / 256.f ) /
					float( n );
				assert( missing( blend ) == bool( untracked ) );
			}
		}
	}
	unsigned samples = 0;
	// A later volume cannot erase a strand. Half weighting either sign
	// across all quad orientations must preserve the extinction.
	assert( merge( V4{ .5f, 0, 0, 0 }, .2f, V4{ 0, 0, 0, 0 }, 0.f, true ).x == .5f );
	assert( merge( V4{ .5f, 0, 0, 0 }, .2f, V4{ .25f, 0, 0, 0 }, .1f, true ).x == -.75f );
	for ( unsigned bits = 0; bits < 16; ++bits ) {
		V4 tag{ 1, 2, 3, 4 };
		for ( unsigned k = 0; k < 4; ++k )
			if ( bits & ( 1u << k ) )
				tag[k] = -tag[k];
		assert( filtered( tag, Flow{ 0, 0 } ) == 4 && filtered( tag, Flow{ 1, 0 } ) == 3 );
		assert( filtered( tag, Flow{ 0, 1 } ) == 1 && filtered( tag, Flow{ 1, 1 } ) == 2 );
		assert( filtered( tag, Flow{ .5f, .5f } ) == 2.5f );
	}
	assert( reactive( .1f, .5f, 1.f ) == 0.f );
	assert( reactive( 20.f, .002f, 0.f ) == 0.f );
	assert( reactive( 20.f, .002f, .5f ) == 1.f );
	assert( reactive( 20.f, .52f, .0f ) == 1.f );
	// Exhaust complete permutations, not just an isolated front layer.
	for ( unsigned pattern = 0; pattern < 64; ++pattern ) {
		std::array<unsigned, 6> order{ 0, 1, 2, 3, 4, 5 };
		do {
			V4 mask{}, reference{};
			float weight = 0.f;
			bool lost = false;
			for ( auto j : order ) {
				const float w = halfRound( std::ldexp( .19f, -int( j ) * 3 ) );
				auto next = Layer{ halfRound( V4{ .041f * ( 1.f + j ), w * ( j % 2 ? 1.f : -1.f ),
												  w * ( j % 3 ? .17f : -.87f ), w * ( float( j ) - 2.f ) } ),
								   w, bool( pattern & ( 1u << j ) ) };
				mask = halfRound( merge( mask, weight, next.mask, next.weight, next.prior ) );
				weight = halfRound( weight + next.weight );
				reference = halfRound( reference + next.mask );
				lost |= !next.prior;
				assert( missing( mask.yz, weight ) == lost );
				assert( mask.x == -reference.x && mask.w == reference.w );
				if ( !lost )
					assert( simd_equal( mask.yz, reference.yz ) );
				++samples;
			}
		} while ( std::next_permutation( order.begin(), order.end() ) );
	}
	assert( !missing( merge( {}, 0, {}, 0, false ).yz, 0 ) );
	assert( !missing( V2{ 1.f, 1.f } ) );
	assert( !missing( V2{} ) );
	assert( missing( V2{ 2.f, 2.f } ) );
	// Thousands of near-stationary strands followed by a clipped volume.
	for ( float v : { -1.f, 0.f, 1.f } ) {
		V4 mask{};
		float weight = 0.f;
		for ( unsigned n = 0; n < 16384; ++n ) {
			auto w = halfRound( .49f / ( 1 + ( n % 73 ) ) );
			V4 next = halfRound( V4{ w, v * w, v * w, w * .43f } );
			mask = halfRound( merge( mask, weight, next, w, n != 8000 ) );
			weight = halfRound( weight + w );
			assert( missing( mask.yz, weight ) == ( n >= 8000 ) );
			++samples;
		}
	}
	std::printf( "Layer history. %u half-precision accumulations, 2/4/8 MSAA, partial coverage, birth, "
				 "retained, cut and permutations passed.\n",
				 samples );
}
} // namespace
int main() {
	test();
}
