#pragma once
// All sites on the fitted bodice share this field, including the front
// and back seams, the guides in the solver and the attached ornaments.
// Height and all shoulder pivots are in Nell's upright bind space (cm).
#ifdef __METAL_VERSION__
#define ORRA_AXIAL constant
using TorsoPoint = float3;
#else
#include "Scene.hpp"
#include <cmath>
#define ORRA_AXIAL const
namespace orra {
using TorsoPoint = V3;
#endif

struct AxialSurface {
	static float ramp( float a, float b, float x ) {
		const float t = ( x - a ) / ( b - a );
		return t <= 0.f ? 0.f : ( t >= 1.f ? 1.f : t * t * ( 3.f - 2.f * t ) );
	}
	// Cumulative weights pass the load up the four sampled levels.
	// Overlap the transfers. Suppressing the upper transfer until the
	// lower finishes leaves a rigid interval then a short crushed band.
	// At each height the weights partition unity and stay nonnegative.
	static V4 weights( float z ) {
		const float low = ramp( 98.f, 120.f, z );
		const float mid = ramp( 102.f, 128.f, z );
		const float high = ramp( 115.f, 135.f, z );
		return V4{ 1.f - low, low - mid, mid - high, high };
	}

	static M4 frame( ORRA_AXIAL M4* b, TorsoPoint p ) {
		const auto w = weights( p.z );
		const float side = p.y < 0.f ? -1.f : 1.f;
		const float cap = .86f * ramp( 5.f, 14.f, p.y * side ) * ramp( 123.f, 137.f, p.z );
		const float x = p.x - 3.6f, y = p.y + 1.6f;
		const float throat =
			.43f * ramp( 138.f, 146.f, p.z ) * ( 1.f - ramp( 7.4f, 11.2f, sqrt( x * x + y * y ) ) );
		const V4 socket{ -1.f, 15.75f * side, 135.6f, 1.f };
		// The shoulder socket translates the sleeve with the clavicle.
		// The upper arm's twist must not spin the whole collar.
#ifdef __METAL_VERSION__
		M4 body = b[0] * w.x + b[16] * w.y + b[17] * w.z + b[1] * w.w;
		body = body * ( 1.f - cap ) + b[1] * cap;
		body[3] += cap * ( b[side < 0.f ? 3 : 6] * socket - b[1] * socket );
		return body * ( 1.f - throat ) + b[15] * throat;
#else
		M4 body;
		const auto seam = simd_mul( b[side < 0.f ? 3 : 6], socket ) - simd_mul( b[1], socket );
		for ( int j = 0; j < 4; ++j ) {
			const auto chest = b[1].columns[j];
			auto c = ( b[0].columns[j] * w.x + b[16].columns[j] * w.y + b[17].columns[j] * w.z + chest * w.w ) *
						 ( 1.f - cap ) +
					 chest * cap;
			if ( j == 3 )
				c += cap * seam;
			body.columns[j] = c * ( 1.f - throat ) + b[15].columns[j] * throat;
		}
		return body;
#endif
	}

	// Breathing and local effort act before skinning. Never separate
	// duplicate textile corners on account of their different normals.
	static TorsoPoint local( TorsoPoint p, ORRA_AXIAL V4* muscle, float breath ) {
		const float same = muscle[26].z + muscle[27].x + muscle[27].z;
		const float other = muscle[26].w + muscle[27].y + muscle[27].w;
		const float gain = same + ( other - same ) * ramp( -3.f, 3.f, p.y );
		const float envelope = ramp( 94.f, 112.f, p.z ) * ( 1.f - ramp( 123.f, 137.f, p.z ) );
		const float x = p.x * 1.42f, y = p.y;
		const float d = envelope * ( .25f * gain + .16f * breath ) / sqrt( x * x + y * y + .01f );
		p.x += d * x;
		p.y += d * y;
		return p;
	}
};
#undef ORRA_AXIAL
#ifndef __METAL_VERSION__
} // namespace orra
#endif
