#pragma once
// All sites on the fitted bodice share this field, including the front
// and back seams, the guides in the solver and the attached ornaments.
// Height and all shoulder pivots are in Nell's upright bind space (cm).
#ifdef __METAL_VERSION__
#define ORRA_AXIAL constant
using TorsoPoint = float3;
#else
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cmath>
#define ORRA_AXIAL const
namespace orra {
using TorsoPoint = V3;
#endif

struct AxialSurface {
	// The fitted shirt, its gathered sleeves and the guide solver rotate about
	// these same bind-space landmarks. CollarTest checks both against SkeletonBind.
	static TorsoPoint armRoot( float side ) { return TorsoPoint{ -1.f, 15.75f * side, 135.6f }; }
	static TorsoPoint armBend( float side ) { return TorsoPoint{ -3.88f, 21.915f * side, 107.7f }; }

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
		const auto root = armRoot( side );
		const V4 socket{ root.x, root.y, root.z, 1.f };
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
// The same gathered sleeve has a bind-space carrier and an animated,
// fitted one. Both use the moving arm socket. Blending their translated
// end positions flattens a circular section as the arm rises.
struct SleeveArc {
	using Point = TorsoPoint;

	static V4 col( M4 a, int k ) {
#ifdef __METAL_VERSION__
		return a[k];
#else
		return a.columns[k];
#endif
	}
	static float inner( Point a, Point b ) { return a.x * b.x + a.y * b.y + a.z * b.z; }
	static Point outer( Point a, Point b ) {
		return Point{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
	}
	static Point apply( M4 m, Point x ) {
		return col( m, 3 ).xyz + col( m, 0 ).xyz * x.x + col( m, 1 ).xyz * x.y + col( m, 2 ).xyz * x.z;
	}
	// Lift is relative to the thorax. Pitching or turning the whole
	// character cannot by itself recruit this cloth shape.
	static float lift( M4 upper, M4 thorax, float side ) {
		const auto arm = AxialSurface::armBend( side ) - AxialSurface::armRoot( side );
		const Point line =
			( col( upper, 0 ).xyz * arm.x + col( upper, 1 ).xyz * arm.y + col( upper, 2 ).xyz * arm.z ) /
			sqrt( inner( arm, arm ) );
		return AxialSurface::ramp( -.65f, .18f, inner( line, col( thorax, 2 ).xyz ) );
	}
	static Point spin( Point p, Point q, float w, float twiceInverse ) {
		return p + twiceInverse * outer( q, w * p + outer( q, p ) );
	}
	static M4 carry( M4 prior, M4 arm, M4 chest, M4 upper, M4 thorax, float side, float z ) {
		if ( z <= 127.f )
			return prior;
		const float elevated = lift( upper, thorax, side );
		if ( elevated <= 0.f )
			return prior;
		// The puff follows the upper arm. Its crown shares part of the
		// collar turn. The fitted base uses the recorded coordinate
		// of THIS socket, even when the two captured poses differ.
		const Point socket = apply( upper, AxialSurface::armRoot( side ) );
		const Point d = socket - col( arm, 3 ).xyz;
		Point basis = { 0.f, 0.f, 0.f }, pair = { 0.f, 0.f, 0.f };
		float trace = 1.f;
		for ( int i = 0; i < 3; i++ ) {
			const Point a = col( arm, i ).xyz, b = col( chest, i ).xyz;
			basis[i] = inner( d, a );
			pair += outer( a, b );
			trace += inner( a, b );
		}
		// Hemisphere-aligned quaternion of the relative turn. Taper
		// the ambiguous half-turn continuously as the axis vanishes.
		const float halfCos = sqrt( trace > 0.f ? .25f * trace : 0.f );
		const float share = .20f * AxialSurface::ramp( 127.f, 139.f, z );
		const Point q = pair * ( .25f * share / ( halfCos < .18f ? .18f : halfCos ) );
		const float w = 1.f + share * ( halfCos - 1.f );
		const float twice = 2.f / ( inner( q, q ) + w * w );
		const Point centre = socket + share * ( apply( chest, basis ) - socket );
		M4 arc = prior;
		for ( int i = 0; i < 4; i++ ) {
			const Point v = i == 3 ? centre + spin( -d, q, w, twice ) : spin( col( arm, i ).xyz, q, w, twice );
			const Point p = col( prior, i ).xyz;
#ifdef __METAL_VERSION__
			arc[i].xyz = p + elevated * ( v - p );
#else
			arc.columns[i].xyz = p + elevated * ( v - p );
#endif
		}
		return arc;
	}
};

#undef ORRA_AXIAL
#ifndef __METAL_VERSION__
} // namespace orra
#endif
