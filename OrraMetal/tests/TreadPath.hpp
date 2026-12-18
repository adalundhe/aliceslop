#pragma once
#include "Game/Characters/Nell/Rig.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace orra::test {
// Link successive committed poses of a rigid sole over a local grade.
// The highest minimum of the linearly traced heights lies at an endpoint
// or where two sites exchange order. Preserve the raw material-pair gap
// on a deformed or disconnected fixture. Slip is tested independently.
inline float treadGap( const auto& previous, float grade, const auto& current, float floor, float raw,
					   float reach ) {
	if ( raw < reach )
		return raw;
	const auto start = [&]( size_t i ) { return double( previous[i].z ) - grade; };
	const auto end = [&]( size_t i ) { return double( current[i].z ) - floor; };
	const auto least = [&]( double t ) {
		double low = std::numeric_limits<double>::infinity();
		for ( size_t i = 0; i < current.size(); ++i )
			low = std::min( low, std::lerp( start( i ), end( i ), t ) );
		return low;
	};
	const double begin = least( 0. ), finish = least( 1. );
	double peak = std::max( std::abs( begin ), std::abs( finish ) );
	if ( peak >= reach )
		return raw;
	float scale = 1.f;
	for ( size_t i = 0; i < current.size(); ++i )
		scale = std::max( { scale, simd_length( previous[i] ), simd_length( current[i] ) } );
	const float tolerance = 8.f * std::numeric_limits<float>::epsilon() * scale;
	for ( size_t i = 1; i < current.size(); ++i ) {
		for ( size_t j = 0; j < i; ++j ) {
			const float a = simd_distance( previous[i], previous[j] );
			const float b = simd_distance( current[i], current[j] );
			if ( std::abs( a - b ) > tolerance )
				return raw;
			const double before = start( i ) - start( j ), after = end( i ) - end( j );
			if ( before * after >= 0. )
				continue;
			peak = std::max( peak, least( before / ( before - after ) ) );
		}
	}
	return float( peak );
}
} // namespace orra::test
