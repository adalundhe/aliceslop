#pragma once
// Projection of a moving liquid drop onto a finite aperture and sensor.
// No history or time source here. The elapsed shutter arc belongs to Physics.
#ifdef __METAL_VERSION__
namespace drop_lens {
#else
#include <algorithm>
#include <cmath>
namespace orra::drop_lens {
using std::abs;
using std::max;
using std::min;
using std::sqrt;
#endif

struct Footprint {
	float scale;
	float soft;
};

// A uniform disc of radius R contributes R²/4 per axis and a unit
// square pixel 1/12. Match the sum of variances with a compact mixture
// of a disc and a paraboloid. Both kernels have the same integral.
// The proxy is circular in the sensor plane for a sphere. An ellipsoid
// preserves its aspect under the same uniform scale in all local axes.
inline Footprint footprint( float radiusCm, float depthCm, float focusCm, float focalPx, float aperturePxCm,
							float pixelRadius, float nearCm ) {
	const float z = max( nearCm, depthCm );
	const float r = max( .00001f, radiusCm * focalPx / z );
	const float coc = min( 14.f, aperturePxCm * abs( 1.f / z - 1.f / max( nearCm, focusCm ) ) );
	const float blurring = coc * coc + max( 1.f / 3.f, pixelRadius * pixelRadius );
	const float variance4 = r * r + blurring;
	const float soft = blurring / variance4;
	return { sqrt( variance4 / ( 1.f - soft / 3.f ) ) / r, soft };
}

// In unit projected drop coordinates, s(t) = 1 - |p - v*t|².
// Average s along the *visible* shutter interval about its midpoint.
// The linear term integrates to zero even at a truncated tip.
inline float profile( float soft, float middleHeight, float speed2, float duty ) {
	const float mean = max( 0.f, middleHeight - ( speed2 * duty * duty ) * ( 1.f / 12.f ) );
	return ( 1.f - soft ) + 2.f * soft * mean;
}

struct Interval {
	float low, high;
	bool empty() const { return low >= high; }
};

// Intersect a swept sphere with the visible half-space before perspective
// division. The depth interval is positive. A same-side rejection is valid
// even if one or both centres are behind the eye. XY inputs are homogeneous
// clip coordinates. The row norm is bounded by 2*focalPx plus one pixel
// for projection jitter. The endpoints bound the linear centre segment.
inline Interval projected( float a, float b, float za, float zb, float radiusCm, float focalPx,
						   float pixels, float nearCm ) {
	const float farZ = max( za, zb ) + radiusCm;
	if ( farZ <= nearCm )
		return { 0.f, 0.f };
	const float clipped = nearCm - radiusCm;
	if ( za < clipped ) {
		a += ( b - a ) * ( ( clipped - za ) / ( zb - za ) );
		za = clipped;
	} else if ( zb < clipped ) {
		b += ( a - b ) * ( ( clipped - zb ) / ( za - zb ) );
		zb = clipped;
	}
	const float nearZ = max( nearCm, min( za, zb ) - radiusCm );
	const float radius = radiusCm * ( 2.f * focalPx + 1.f ) / pixels;
	const float margin = 2.f / pixels;
	const float lo = min( a, b ) - radius, hi = max( a, b ) + radius;
	return { max( -1.f, lo / ( lo < 0.f ? nearZ : farZ ) - margin ),
			 min( 1.f, hi / ( hi > 0.f ? nearZ : farZ ) + margin ) };
}
} // namespace drop_lens
