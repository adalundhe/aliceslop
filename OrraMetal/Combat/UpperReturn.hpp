#pragma once
#include "Resources/Generated/NellHighGuard.hpp"
#include <simd/simd.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>

namespace orra::combat::upper {
// Neutral front midline vertex 220516 in the fitted head mesh.
inline constexpr simd_float3 brow{ 8.976249f, 0.f, 158.526871f };
using Frame = resources::NellHighGuard::Data;
inline constexpr auto& track = resources::NellHighGuard::all;
static_assert( std::size( track ) == 121 && sizeof( Frame ) == 26 * sizeof( float ) );
// The index belongs to the pose. A hold can last forever without
// advancing a hidden action. A release follows a new set of Maya keys.
inline Frame sample( float amount, float lowering = 0.f ) {
	if ( !std::isfinite( amount ) || !std::isfinite( lowering ) )
		resources::invalid( "Invalid phase on the upper return" );
	lowering = std::clamp( lowering, 0.f, 1.f );
	using Fields = std::array<float, 26>;
	auto at = []( int i ) { return std::bit_cast<Fields>( track[i].data ); };
	const float t = std::clamp( amount, 0.f, 1.f ) * 60.f;
	const int i = std::min( 59, int( t ) );
	const float s = t - i;
	auto a = at( i ), b = at( i + 1 );
	const auto c = at( 120 - i ), d = at( 119 - i );
	for ( unsigned k = 0; k < a.size(); ++k )
		a[k] = std::lerp( std::lerp( a[k], b[k], s ), std::lerp( c[k], d[k], s ), lowering );
	return std::bit_cast<Frame>( a );
}
} // namespace orra::combat::upper
