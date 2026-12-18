#pragma once
#include "Resources/Generated/NellHighGuard.hpp"
#include "Resources/Generated/NellReady.hpp"
#include "Resources/Generated/NellCollect.hpp"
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
template <auto& path, typename Sample> inline Sample read( float amount, float lowering ) {
	static_assert( std::size( path ) == 121 && sizeof( Sample ) % sizeof( float ) == 0 );
	if ( !std::isfinite( amount ) || !std::isfinite( lowering ) )
		resources::invalid( "Invalid phase on the upper return" );
	lowering = std::clamp( lowering, 0.f, 1.f );
	using Fields = std::array<float, sizeof( Sample ) / sizeof( float )>;
	auto at = []( int i ) { return std::bit_cast<Fields>( path[i].data ); };
	const float t = std::clamp( amount, 0.f, 1.f ) * 60.f;
	const int i = std::min( 59, int( t ) );
	const float s = t - i;
	auto a = at( i ), b = at( i + 1 );
	const auto c = at( 120 - i ), d = at( 119 - i );
	for ( unsigned k = 0; k < a.size(); ++k )
		a[k] = std::lerp( std::lerp( a[k], b[k], s ), std::lerp( c[k], d[k], s ), lowering );
	return std::bit_cast<Sample>( a );
}
inline Frame sample( float amount, float lowering = 0.f ) {
	return read<track, Frame>( amount, lowering );
}
using Partner = resources::NellReady::Data;
static_assert( sizeof( Partner ) == 17 * sizeof( float ) );
inline Partner ready( float amount, float lowering = 0.f ) {
	return read<resources::NellReady::all, Partner>( amount, lowering );
}
using Collection = resources::NellCollect::Data;
static_assert( sizeof( Collection ) == 34 * sizeof( float ) );
// The closing hand and the arriving collar follow separate control
// signals. Neither restarts a clock when the gesture is interrupted.
inline Collection collected( float progress ) {
	if ( !std::isfinite( progress ) )
		resources::invalid( "Invalid progress on a held pose" );
	if ( !( progress > 0 ) )
		return {};
	using Values = std::array<float, sizeof( Collection ) / sizeof( float )>;
	auto at = []( int i ) { return std::bit_cast<Values>( resources::NellCollect::all[i].data ); };
	constexpr int last = int( std::size( resources::NellCollect::all ) ) - 1;
	const float t = std::min( 1.f, progress ) * last;
	const int i = std::min( last - 1, int( t ) );
	auto a = at( i );
	const auto b = at( i + 1 );
	for ( unsigned k = 0; k < a.size(); ++k )
		a[k] = std::lerp( a[k], b[k], t - i );
	return std::bit_cast<Collection>( a );
}
} // namespace orra::combat::upper
