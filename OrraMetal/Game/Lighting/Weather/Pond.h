#pragma once
// Resolve a mean free-water depth over the measured unresolved stone profile.
// Geometry, residual depression and the drainage field are in centimetres.
// Bound liquid is reported separately in millimetres.
#ifdef __METAL_VERSION__
namespace pond {
#else
#include <algorithm>
#include <cmath>
namespace orra::pond {
using std::max;
using std::min;
using std::sqrt;
#endif
inline float unit( float x ) {
	return min( 1.f, max( 0.f, x ) );
}
inline float ramp( float a, float b, float x ) {
	const float t = unit( ( x - a ) / ( b - a ) );
	return t * t * ( 3.f - 2.f * t );
}
struct Flood {
	float headCm, fraction;
};
// For a uniform distribution of heights over relief h,
// E[max(0,y-z)] is y^2/(2h) below the crown and y-h/2 above.
// The optical subgrid never feeds water back to the solver.
inline Flood invert( float depthCm, float h ) {
	if ( depthCm <= 0.f )
		return {};
	if ( 2.f * depthCm >= h )
		return { depthCm + .5f * h, 1.f };
	const float y = sqrt( ( 2.f * h ) * depthCm );
	return { y, y / h };
}
// Rank 0 at the bottom of a joint, 1 at a raised corner. This estimates
// an area quantile, not a second absolute elevation above the datum.
inline float bottomRank( float depressionCm ) {
	const float x = depressionCm;
	// Inverse area order fitted to 240,000 production Metal samples.
	// Bound the endpoints so the highest and lowest ranks are exact.
	return unit( 1.f - ( .682f * ramp( -.098625f, .185625f, x ) + .241375f * ramp( -.003625f, .31525f, x ) +
						 .076625f * ramp( .478875f, .8085f, x ) ) );
}
struct Finish {
	float pore;		// retained moisture in the stone
	float coverage; // fraction with a continuous air/water boundary
	float level;	// suppression of the stone normal under a free layer
	float gloss;	// perceptual roughness of that layer
};
// A box-filtered edge in elevation space. Mirror the distribution at
// both ends so no glints survive zero depth and full flooding is continuous.
inline float shoreline( float threshold, float rank, float span ) {
	const float x = .5f / span;
	return unit( .5f + x * ( threshold - rank ) ) + unit( .5f + x * ( threshold + rank ) ) - 1.f +
		   unit( .5f + x * ( threshold + rank - 2.f ) );
}
// Resolved mobile depth is measured *above* retained storage. Only
// water beyond the porous store can join a refracting boundary. Positive
// legacy pages have no surface inventory and contribute only mobile water.
inline float opticalDepthCm( float depthCm, float retainedMm, float exposedMm ) {
	return depthCm + .1f * max( 0.f, min( retainedMm, exposedMm ) );
}
// A sampled free surface already includes the entire cut stone,
// joints and grade. Only unresolved grain converts a thin free layer
// into a conforming normal. Both retained bands are accounted for in
// the physical skin. None of them raises the free-surface elevation.
inline Finish measured( float depthCm, float retainedMm, float saturation, float speed2, float coveredCoat,
						float visibleMm, float grainMm ) {
	const float depthMm = max( 0.f, 10.f * depthCm );
	const float coat = visibleMm > 0.f && retainedMm > 0.f ? unit( coveredCoat ) : 0.f;
	if ( !( depthMm > 0.f || retainedMm > 0.f ) )
		return {};
	const float grain = max( 0.f, grainMm );
	const float a = depthMm * depthMm;
	const float level = a > 0.f ? a / ( a + grain * grain ) : 0.f;
	const float v = unit( max( 0.f, speed2 ) / .64f );
	return { unit( saturation ), a > 0.f ? 1.f : coat, level, sqrt( .005625f + .0324f * v ) };
}
inline Finish resolve( float depthCm, float retainedMm, float saturation, float speed2, float depressionCm,
					   float porosity, float pitchCm ) {
	if ( depthCm <= 0.f && retainedMm <= 0.f )
		return {};
	const float damp = unit( saturation );
	if ( depthCm <= 0.f )
		return { damp, 0.f, 0.f, 0.f };
	const float h = .52f + .25f * unit( porosity );
	const auto water = invert( depthCm, h );
	const float rank = bottomRank( depressionCm );
	const float footprint = min( .45f, .016f + .145f * pitchCm );
	const float nearArea = shoreline( water.fraction, rank, footprint );
	const float fraction = unit( nearArea + ( water.fraction - nearArea ) * ramp( .8f, 5.6f, pitchCm ) );
	// A very thin film still follows the stone. As subpixel pits fill,
	// the free interface follows gravity and turbulent flow broadens it.
	const float mean = depthCm / max( water.fraction, 1.e-7f );
	const float local = water.headCm - h * rank;
	const float depth = max( 0.f, local + ( mean - local ) * ramp( .5f, 5.6f, pitchCm ) );
	const float level = fraction * ramp( 0.f, .085f, depth );
	const float slopeVariance = unit( max( 0.f, speed2 ) / .64f );
	const float r2 = .005625f + .0324f * slopeVariance;
	return { damp, fraction, level, sqrt( r2 ) };
}
}
