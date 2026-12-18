#pragma once
#ifndef __METAL_VERSION__
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cmath>
#include <algorithm>
namespace orra::physics {
using ExposurePoint = V3;
inline float shutterDot( ExposurePoint a, ExposurePoint b ) {
	return simd_dot( a, b );
}
inline float shutterClamp( float x ) {
	return std::clamp( x, -1.f, 1.f );
}
inline float shutterRoot( float x ) {
	return std::sqrt( std::max( 0.f, x ) );
}
inline float shutterArc( float x ) {
	return std::asin( x );
}
#else
using ExposurePoint = float3;
inline float shutterDot( ExposurePoint a, ExposurePoint b ) {
	return dot( a, b );
}
inline float shutterClamp( float x ) {
	return clamp( x, -1.f, 1.f );
}
inline float shutterRoot( float x ) {
	return sqrt( max( 0.f, x ) );
}
inline float shutterArc( float x ) {
	return asin( x );
}
#endif
// In unit drop space subtract distance along the view ray. The remaining
// squared distance is quadratic in shutter time. Integrate the semicircular
// chord exactly, including partial exposure at the two ends of a streak.
struct DropWindow {
	float phase, weight, duty;
};
inline float shutterIntegral( float x ) {
	float u = shutterClamp( x );
	return .5f * ( shutterArc( u ) + u * shutterRoot( 1.f - u * u ) );
}
inline DropWindow dropWindow( ExposurePoint eye, ExposurePoint ray, ExposurePoint sweep ) {
	float inv = 1.f / shutterDot( ray, ray );
	ExposurePoint point = eye - ray * ( shutterDot( eye, ray ) * inv );
	ExposurePoint drift = sweep - ray * ( shutterDot( sweep, ray ) * inv );
	float speed2 = shutterDot( drift, drift );
	if ( speed2 < .000001f )
		return { .5f, 1.f, 1.f };
	float nearTime = shutterDot( point, drift ) / speed2;
	ExposurePoint closest = point - drift * nearTime;
	float height = 1.f - shutterDot( closest, closest );
	if ( height <= 0.f )
		return { 0.f, 0.f, 0.f };
	float halfTime = shutterRoot( height / speed2 );
	float begin = nearTime - halfTime, end = nearTime + halfTime;
	begin = begin > 0.f ? begin : 0.f;
	end = end < 1.f ? end : 1.f;
	if ( begin >= end || halfTime <= .0000001f )
		return { 0.f, 0.f, 0.f };
	float t = .5f * ( begin + end );
	float m = ( t - nearTime ) / halfTime;
	float scale = shutterRoot( 1.f - m * m );
	if ( scale <= .00001f )
		return { 0.f, 0.f, 0.f };
	float sum =
		shutterIntegral( ( end - nearTime ) / halfTime ) - shutterIntegral( ( begin - nearTime ) / halfTime );
	return { t, halfTime * sum / scale, end - begin };
}
#ifndef __METAL_VERSION__
} // namespace orra::physics
#endif
