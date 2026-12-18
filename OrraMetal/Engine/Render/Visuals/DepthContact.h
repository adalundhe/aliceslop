#pragma once
#ifndef ORRA_RENDER_VISUALS_DEPTH_CONTACT_H
#define ORRA_RENDER_VISUALS_DEPTH_CONTACT_H

#ifdef __METAL_VERSION__
#ifndef ORRA_RENDER_FINITE_APERTURE_H_INCLUDED
#include "Engine/Render/PostProcess/FiniteAperture.h"
#endif

namespace engine {
namespace render {
namespace visuals {
struct DepthContact {
	float2 radiiCm;       // Inner and outer footprint
	float2 boundsPx;      // Minimum and maximum projected radius
	float2 rejectionCm;   // Start and end of depth-break rejection
	float horizonBias;
	float strength;
};

namespace depth_contact {
// Each lane is a distinct surface. Reject a depth break and compute its
// signed horizon before applying any coverage weights.
inline float4 horizons( float4 z, post::FiniteRange clip, float receiverCm,
						float4 radiusSquaredCm, DepthContact p ) {
	const float4 d = receiverCm - float4( post::depthCentimetres( clip, z.x ),
										  post::depthCentimetres( clip, z.y ),
										  post::depthCentimetres( clip, z.z ),
										  post::depthCentimetres( clip, z.w ) );
	const float4 keep = 1.f - smoothstep( float4( p.rejectionCm.x ), float4( p.rejectionCm.y ), abs( d ) );
	// For a locally front-facing receiver, the blocked fraction of a
	// Lambertian azimuth is integral(2 sin(e) cos(e), 0..H) = sin²(H).
	// Apply the bias in sine space and keep the slope sign until pairing.
	const float4 h = d * rsqrt( d * d + radiusSquaredCm );
	const float4 rise = max( abs( h ) - p.horizonBias, float4( 0.f ) );
	return keep * copysign( rise * rise, h );
}

// uv is the receiver texel centre. Gather opposite 2x2 footprints at
// mirrored texel corners. In Metal gather order (BL, BR, TR, TL), a half
// turn swaps x/z and y/w. Every pair thus has the same physical radius
// and cancels an equal, opposite slope even at a fractional offset.
inline float paired( depth2d<float> z, float2 uv, float2 texel, float2 offsetPx,
					 post::FiniteRange clip, float receiverCm, float pitchSquaredCm, DepthContact p ) {
	constexpr sampler nearest( filter::nearest, address::clamp_to_edge );
	const float2 cell = floor( offsetPx );
	const float2 t = offsetPx - cell;
	const float2 delta = ( cell + .5f ) * texel;
	const float4 a = z.gather( nearest, uv + delta );
	const float4 b = z.gather( nearest, uv - delta ).zwxy;
	const float4 x = cell.x + float4( 0.f, 1.f, 1.f, 0.f );
	const float4 y = cell.y + float4( 1.f, 1.f, 0.f, 0.f );
	// The receiver itself has zero rise if a small footprint includes it.
	const float4 r2 = max( ( x * x + y * y ) * pitchSquaredCm, float4( 1.e-12f ) );
	// Opposing azimuths each represent half a slice. Clipping their sum
	// before normalizing would charge a single wall for the opposite sky.
	const float4 lossA = horizons( a, clip, receiverCm, r2, p );
	const float4 lossB = horizons( b, clip, receiverCm, r2, p );
	const float4 visibilityLoss = max( .5f * ( lossA + lossB ), float4( 0.f ) );
	return mix( mix( visibilityLoss.w, visibilityLoss.z, t.x ),
				mix( visibilityLoss.x, visibilityLoss.y, t.x ), t.y );
}
} // namespace depth_contact

// Three axes per ring, alternating every 30 degrees. The same quadrature
// follows a receiver through any translation on the display grid.
inline float depthContactVisibility( depth2d<float> z, float2 uv, float2 texel,
									 post::FiniteRange clip, float receiverCm, float focalPx, DepthContact p ) {
	const float pitch = receiverCm / focalPx;
	const float2 radius = clamp( p.radiiCm / pitch, float2( p.boundsPx.x ), float2( p.boundsPx.y ) );
	constexpr float c = .9659258263f, s = .2588190451f, q = .7071067812f; // cos/sin 15°, cos 45°
	constexpr float2 axes[6] = { float2( c, s ), float2( q, q ), float2( s, c ),
								 float2( -s, c ), float2( -q, q ), float2( -c, s ) };
	float loss = 0.f;
	for ( uint i = 0; i != 6; ++i ) {
		const float2 offsetPx = axes[i] * ( ( i & 1u ) ? radius.y : radius.x );
		loss += depth_contact::paired( z, uv, texel, offsetPx, clip, receiverCm, pitch * pitch, p );
	}
	return 1.f - p.strength * ( loss / 6.f );
}
} // namespace visuals
} // namespace render
} // namespace engine
#endif
#endif
