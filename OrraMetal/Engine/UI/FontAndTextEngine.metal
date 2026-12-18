// ============================================================================
// Native Metal 3.1 Analytical MSDF Glyph Atlas Generator & Subpixel Text Pass
//
// Kernels & Shaders:
//  - fontMsdfGenerateTilesKernel : Analytical quadratic/cubic/linear Bezier
//                                  3-channel MSDF + true SDF (MTSDF) tile
//                                  rasterizer directly into persistent atlas
//  - fontTextVertex              : Subpixel-exact instanced glyph quad expansion
//                                  with automatic outline/shadow/glow padding
//  - fontTextFragment            : Screen-space derivative Chlumsky MSDF median
//                                  anti-aliasing + crisp outline + MTSDF drop
//                                  shadow & outer glow + smooth scissor clip
// ============================================================================

#ifndef ORRA_UI_FONT_AND_TEXT_ENGINE_H_INCLUDED
#include "FontAndTextEngine.h"
#endif

using namespace metal;
using namespace engine::ui;

namespace ft_detail {

inline float cross2( float2 a, float2 b ) {
	return a.x * b.y - a.y * b.x;
}

inline float median3( float a, float b, float c ) {
	return max( min( a, b ), min( max( a, b ), c ) );
}

inline float nonZeroSign( float v ) {
	return ( v >= 0.0f ) ? 1.0f : -1.0f;
}

inline float2 safeNormalize( float2 v ) {
	const float lenSq = dot( v, v );
	if ( lenSq <= 1e-12f ) {
		return float2( 1.0f, 0.0f );
	}
	return v * rsqrt( lenSq );
}

inline float2 quadPoint( float2 p0, float2 p1, float2 p2, float t ) {
	const float u = 1.0f - t;
	return ( u * u ) * p0 + ( 2.0f * u * t ) * p1 + ( t * t ) * p2;
}

inline float2 quadDeriv( float2 p0, float2 p1, float2 p2, float t ) {
	const float2 d = 2.0f * ( ( 1.0f - t ) * ( p1 - p0 ) + t * ( p2 - p1 ) );
	return ( dot( d, d ) > 1e-12f ) ? d : ( p2 - p0 );
}

inline float2 cubicPoint( float2 p0, float2 p1, float2 p2, float2 p3, float t ) {
	const float u = 1.0f - t;
	const float u2 = u * u;
	const float t2 = t * t;
	return ( u2 * u ) * p0 + ( 3.0f * u2 * t ) * p1 + ( 3.0f * u * t2 ) * p2 + ( t2 * t ) * p3;
}

inline float2 cubicDeriv( float2 p0, float2 p1, float2 p2, float2 p3, float t ) {
	const float u = 1.0f - t;
	const float2 d = 3.0f * ( ( u * u ) * ( p1 - p0 ) + ( 2.0f * u * t ) * ( p2 - p1 ) + ( t * t ) * ( p3 - p2 ) );
	if ( dot( d, d ) > 1e-12f ) {
		return d;
	}
	const float2 d0 = p2 - p0;
	if ( dot( d0, d0 ) > 1e-12f ) {
		return d0;
	}
	return p3 - p0;
}

inline float2 cubicSecondDeriv( float2 p0, float2 p1, float2 p2, float2 p3, float t ) {
	return 6.0f * ( ( 1.0f - t ) * ( p2 - 2.0f * p1 + p0 ) + t * ( p3 - 2.0f * p2 + p1 ) );
}

// Analytical depressed cubic solver for a*t^3 + b*t^2 + c*t + d = 0.
inline int solveCubicReal( float a, float b, float c, float d, thread float* roots ) {
	if ( abs( a ) < 1e-6f ) {
		if ( abs( b ) < 1e-6f ) {
			if ( abs( c ) < 1e-6f ) {
				return 0;
			}
			roots[0] = -d / c;
			return 1;
		}
		const float disc = c * c - 4.0f * b * d;
		if ( disc < 0.0f ) {
			return 0;
		}
		const float s = sqrt( disc );
		const float inv2b = 0.5f / b;
		roots[0] = ( -c - s ) * inv2b;
		roots[1] = ( -c + s ) * inv2b;
		return 2;
	}

	const float invA = 1.0f / a;
	const float B = b * invA;
	const float C = c * invA;
	const float D = d * invA;

	const float q = ( B * B - 3.0f * C ) * ( 1.0f / 9.0f );
	const float r = ( 2.0f * B * B * B - 9.0f * B * C + 27.0f * D ) * ( 1.0f / 54.0f );
	const float q3 = q * q * q;
	const float r2 = r * r;
	const float bDiv3 = B * ( 1.0f / 3.0f );

	if ( r2 < q3 && q > 0.0f ) {
		const float sqrtQ = sqrt( q );
		const float ratio = clamp( r / max( sqrtQ * q, 1e-12f ), -1.0f, 1.0f );
		const float theta = acos( ratio );
		const float s = -2.0f * sqrtQ;
		constexpr float kTwoPi = 6.2831853071795864769f;
		roots[0] = s * cos( theta * ( 1.0f / 3.0f ) ) - bDiv3;
		roots[1] = s * cos( ( theta + kTwoPi ) * ( 1.0f / 3.0f ) ) - bDiv3;
		roots[2] = s * cos( ( theta - kTwoPi ) * ( 1.0f / 3.0f ) ) - bDiv3;
		return 3;
	}

	const float sq = sqrt( max( r2 - q3, 0.0f ) );
	const float mag = abs( r ) + sq;
	const float cbrtMag = ( mag > 0.0f ) ? pow( mag, 1.0f / 3.0f ) : 0.0f;
	const float A = ( r >= 0.0f ) ? -cbrtMag : cbrtMag;
	const float E = ( abs( A ) > 1e-12f ) ? ( q / A ) : 0.0f;
	roots[0] = ( A + E ) - bDiv3;
	return 1;
}

struct SegEval {
	float signedDist;
	float absDist;
	float ortho;
	float pseudoDist;
};

inline SegEval evalLinear( float2 p0, float2 p1, float2 p ) {
	const float2 ab = p1 - p0;
	const float abLenSq = dot( ab, ab );
	const float2 dir = safeNormalize( ab );
	const float rawT = ( abLenSq > 1e-12f ) ? ( dot( p - p0, ab ) / abLenSq ) : 0.0f;
	const float t = clamp( rawT, 0.0f, 1.0f );
	const float2 q = p0 + t * ab;
	const float2 pq = p - q;
	const float dist = length( pq );
	const float crossVal = cross2( dir, pq );
	const float sgn = nonZeroSign( crossVal );
	const float ortho = ( dist > 1e-7f ) ? abs( crossVal ) / dist : 1.0f;

	float pseudo = sgn * dist;
	if ( rawT < 0.0f ) {
		pseudo = cross2( dir, p - p0 );
	} else if ( rawT > 1.0f ) {
		pseudo = cross2( dir, p - p1 );
	}
	return SegEval{ sgn * dist, dist, ortho, pseudo };
}

inline SegEval evalQuadratic( float2 p0, float2 p1, float2 p2, float2 p ) {
	const float2 b1 = p1 - p0;
	const float2 b2 = p2 - 2.0f * p1 + p0;
	const float2 qp = p0 - p;

	const float a = dot( b2, b2 );
	const float b = 3.0f * dot( b1, b2 );
	const float c = 2.0f * dot( b1, b1 ) + dot( b2, qp );
	const float d = dot( b1, qp );

	float roots[3];
	const int rootCount = solveCubicReal( a, b, c, d, roots );

	// Always test endpoints t=0 and t=1 plus every root in (0, 1).
	float bestT = 0.0f;
	float2 bestQ = p0;
	float bestDistSq = dot( p - p0, p - p0 );

	const float d1Sq = dot( p - p2, p - p2 );
	if ( d1Sq < bestDistSq ) {
		bestDistSq = d1Sq;
		bestT = 1.0f;
		bestQ = p2;
	}

	for ( int i = 0; i < rootCount; ++i ) {
		const float rt = roots[i];
		if ( rt > 0.0f && rt < 1.0f ) {
			const float2 q = quadPoint( p0, p1, p2, rt );
			const float dSq = dot( p - q, p - q );
			if ( dSq < bestDistSq ) {
				bestDistSq = dSq;
				bestT = rt;
				bestQ = q;
			}
		}
	}

	const float dist = sqrt( max( bestDistSq, 0.0f ) );
	const float2 pq = p - bestQ;
	const float2 dir = safeNormalize( quadDeriv( p0, p1, p2, bestT ) );
	const float crossVal = cross2( dir, pq );
	const float sgn = nonZeroSign( crossVal );
	const float ortho = ( dist > 1e-7f ) ? abs( crossVal ) / dist : 1.0f;

	float pseudo = sgn * dist;
	if ( bestT <= 0.0f ) {
		const float2 dir0 = safeNormalize( quadDeriv( p0, p1, p2, 0.0f ) );
		if ( dot( p - p0, dir0 ) < 0.0f ) {
			pseudo = cross2( dir0, p - p0 );
		}
	} else if ( bestT >= 1.0f ) {
		const float2 dir1 = safeNormalize( quadDeriv( p0, p1, p2, 1.0f ) );
		if ( dot( p - p2, dir1 ) > 0.0f ) {
			pseudo = cross2( dir1, p - p2 );
		}
	}
	return SegEval{ sgn * dist, dist, ortho, pseudo };
}

inline SegEval evalCubic( float2 p0, float2 p1, float2 p2, float2 p3, float2 p ) {
	float bestT = 0.0f;
	float2 bestQ = p0;
	float bestDistSq = dot( p - p0, p - p0 );

	const float d1Sq = dot( p - p3, p - p3 );
	if ( d1Sq < bestDistSq ) {
		bestDistSq = d1Sq;
		bestT = 1.0f;
		bestQ = p3;
	}

	// Multi-start Newton-Raphson on f(t) = dot(B(t) - P, B'(t)) = 0 across 5 brackets.
	for ( int s = 0; s <= 4; ++s ) {
		float t = float( s ) * 0.25f;
		for ( int it = 0; it < 5; ++it ) {
			const float2 q = cubicPoint( p0, p1, p2, p3, t );
			const float2 d1 = cubicDeriv( p0, p1, p2, p3, t );
			const float2 d2 = cubicSecondDeriv( p0, p1, p2, p3, t );
			const float2 diff = q - p;
			const float f = dot( diff, d1 );
			const float fp = dot( d1, d1 ) + dot( diff, d2 );
			if ( abs( fp ) < 1e-10f ) {
				break;
			}
			t = clamp( t - f / fp, 0.0f, 1.0f );
		}
		const float2 q = cubicPoint( p0, p1, p2, p3, t );
		const float dSq = dot( p - q, p - q );
		if ( dSq < bestDistSq ) {
			bestDistSq = dSq;
			bestT = t;
			bestQ = q;
		}
	}

	const float dist = sqrt( max( bestDistSq, 0.0f ) );
	const float2 pq = p - bestQ;
	const float2 dir = safeNormalize( cubicDeriv( p0, p1, p2, p3, bestT ) );
	const float crossVal = cross2( dir, pq );
	const float sgn = nonZeroSign( crossVal );
	const float ortho = ( dist > 1e-7f ) ? abs( crossVal ) / dist : 1.0f;

	float pseudo = sgn * dist;
	if ( bestT <= 1e-6f ) {
		const float2 dir0 = safeNormalize( cubicDeriv( p0, p1, p2, p3, 0.0f ) );
		if ( dot( p - p0, dir0 ) < 0.0f ) {
			pseudo = cross2( dir0, p - p0 );
		}
	} else if ( bestT >= 1.0f - 1e-6f ) {
		const float2 dir1 = safeNormalize( cubicDeriv( p0, p1, p2, p3, 1.0f ) );
		if ( dot( p - p3, dir1 ) > 0.0f ) {
			pseudo = cross2( dir1, p - p3 );
		}
	}
	return SegEval{ sgn * dist, dist, ortho, pseudo };
}

// Exact half-open (+X ray) winding contribution for linear segment.
inline int windingLinear( float2 p0, float2 p1, float2 p ) {
	const bool s0 = ( p0.y > p.y );
	const bool s1 = ( p1.y > p.y );
	if ( s0 == s1 ) {
		return 0;
	}
	const float t = ( p.y - p0.y ) / ( p1.y - p0.y );
	const float xCross = p0.x + t * ( p1.x - p0.x );
	if ( xCross > p.x ) {
		return s1 ? 1 : -1;
	}
	return 0;
}

// Eric Lengyel exact half-open (+X ray) quadratic Bezier winding code (0x2E74).
inline int windingQuadratic( float2 p0, float2 p1, float2 p2, float2 p ) {
	const uint s0 = ( p0.y > p.y ) ? 1u : 0u;
	const uint s1 = ( p1.y > p.y ) ? 1u : 0u;
	const uint s2 = ( p2.y > p.y ) ? 1u : 0u;
	const uint code = s0 | ( s1 << 1u ) | ( s2 << 2u );
	const uint mask = ( 0x2E74u >> ( code * 2u ) ) & 3u;
	if ( mask == 0u ) {
		return 0;
	}

	const float y0 = p0.y - p.y;
	const float y1 = p1.y - p.y;
	const float y2 = p2.y - p.y;
	const float a = y0 - 2.0f * y1 + y2;
	const float b = y0 - y1;
	const float c = y0;

	float t1 = 0.0f;
	float t2 = 0.0f;
	if ( abs( a ) < 1e-7f ) {
		const float t = ( abs( b ) > 1e-10f ) ? ( c / ( 2.0f * b ) ) : 0.0f;
		t1 = t;
		t2 = t;
	} else {
		const float disc = b * b - a * c;
		if ( disc < 0.0f ) {
			return 0;
		}
		const float sq = sqrt( disc );
		const float invA = 1.0f / a;
		t1 = ( b - sq ) * invA;
		t2 = ( b + sq ) * invA;
	}

	int w = 0;
	if ( ( mask & 1u ) != 0u ) {
		const float u = 1.0f - t1;
		const float x = ( u * u ) * p0.x + ( 2.0f * u * t1 ) * p1.x + ( t1 * t1 ) * p2.x;
		if ( x > p.x ) {
			w -= 1;
		}
	}
	if ( ( mask & 2u ) != 0u ) {
		const float u = 1.0f - t2;
		const float x = ( u * u ) * p0.x + ( 2.0f * u * t2 ) * p1.x + ( t2 * t2 ) * p2.x;
		if ( x > p.x ) {
			w += 1;
		}
	}
	return w;
}

// Exact half-open (+X ray) cubic Bezier winding via 8-chord monotone-safe subdivision.
inline int windingCubic( float2 p0, float2 p1, float2 p2, float2 p3, float2 p ) {
	const float minY = min( min( p0.y, p1.y ), min( p2.y, p3.y ) );
	const float maxY = max( max( p0.y, p1.y ), max( p2.y, p3.y ) );
	if ( p.y < minY || p.y >= maxY ) {
		return 0;
	}
	int w = 0;
	float2 prev = p0;
	for ( int i = 1; i <= 8; ++i ) {
		const float2 cur = cubicPoint( p0, p1, p2, p3, float( i ) * 0.125f );
		w += windingLinear( prev, cur, p );
		prev = cur;
	}
	return w;
}

struct ChannelTrack {
	float absDist;
	float ortho;
	float pseudoDist;
};

inline void updateChannel( thread ChannelTrack& best, SegEval cand ) {
	constexpr float kTieEps = 1e-4f;
	if ( cand.absDist < best.absDist - kTieEps ||
		 ( abs( cand.absDist - best.absDist ) <= kTieEps && cand.ortho > best.ortho ) ) {
		best.absDist = cand.absDist;
		best.ortho = cand.ortho;
		best.pseudoDist = cand.pseudoDist;
	}
}

struct FtTextVertexOut {
	float4 clipPos [[position]];
	float2 pixelPos;
	float2 uv;
	uint32_t instanceId [[flat]];
};

inline float scissorAlpha( float2 px, float4 clipRect ) {
	const float dLeft = px.x - clipRect.x;
	const float dRight = clipRect.z - px.x;
	const float dTop = px.y - clipRect.y;
	const float dBottom = clipRect.w - px.y;
	const float minDist = min( min( dLeft, dRight ), min( dTop, dBottom ) );
	return smoothstep( -0.5f, 0.5f, minDist );
}

} // namespace ft_detail

// ============================================================================
// Compute Kernel: Parallel Analytical MTSDF / SDF Tile Atlas Generator
// ============================================================================
kernel void fontMsdfGenerateTilesKernel( uint3 gid [[thread_position_in_grid]],
										 constant FtMsdfDispatchUniforms& u [[buffer( 0 )]],
										 device const FtMsdfTileJob* jobs [[buffer( 1 )]],
										 device const FtCurveSegment* segments [[buffer( 2 )]],
										 texture2d<half, access::write> outAtlas [[texture( 0 )]] ) {
	if ( gid.z >= u.jobCount ) {
		return;
	}
	const FtMsdfTileJob job = jobs[gid.z];
	if ( gid.x >= job.tileWidth || gid.y >= job.tileHeight ) {
		return;
	}

	const uint2 dstCoord = uint2( job.atlasX + gid.x, job.atlasY + gid.y );
	if ( dstCoord.x >= outAtlas.get_width() || dstCoord.y >= outAtlas.get_height() ) {
		return;
	}

	if ( job.segmentCount == 0u ) {
		outAtlas.write( half4( 0.0h, 0.0h, 0.0h, 0.0h ), dstCoord );
		return;
	}

	const float scale = job.mapping.x;
	const float2 origin = float2( job.mapping.z, job.mapping.w );
	// Query point in tile-local Y-up texel space (pure isotropic shift+scale from font units).
	const float2 p = float2( float( gid.x ) + 0.5f, -( float( gid.y ) + 0.5f ) );

	ft_detail::ChannelTrack chR{ 1e30f, -1.0f, -1e30f };
	ft_detail::ChannelTrack chG{ 1e30f, -1.0f, -1e30f };
	ft_detail::ChannelTrack chB{ 1e30f, -1.0f, -1e30f };
	float minTrueAbsDist = 1e30f;
	int winding = 0;

	const uint endIdx = job.segmentOffset + job.segmentCount;
	for ( uint i = job.segmentOffset; i < endIdx; ++i ) {
		const FtCurveSegment seg = segments[i];
		const float2 p0 = ( seg.p0 - origin ) * scale;
		const float2 p1 = ( seg.p1 - origin ) * scale;

		ft_detail::SegEval ev;
		if ( seg.kind == kFtSegmentLinear ) {
			ev = ft_detail::evalLinear( p0, p1, p );
			winding += ft_detail::windingLinear( p0, p1, p );
		} else if ( seg.kind == kFtSegmentQuadratic ) {
			const float2 p2 = ( seg.p2 - origin ) * scale;
			ev = ft_detail::evalQuadratic( p0, p1, p2, p );
			winding += ft_detail::windingQuadratic( p0, p1, p2, p );
		} else {
			const float2 p2 = ( seg.p2 - origin ) * scale;
			const float2 p3 = ( seg.p3 - origin ) * scale;
			ev = ft_detail::evalCubic( p0, p1, p2, p3, p );
			winding += ft_detail::windingCubic( p0, p1, p2, p3, p );
		}

		minTrueAbsDist = min( minTrueAbsDist, ev.absDist );

		if ( job.mode == kFtRasterModeMtsdf ) {
			if ( ( seg.colorMask & kFtEdgeColorRed ) != 0u ) {
				ft_detail::updateChannel( chR, ev );
			}
			if ( ( seg.colorMask & kFtEdgeColorGreen ) != 0u ) {
				ft_detail::updateChannel( chG, ev );
			}
			if ( ( seg.colorMask & kFtEdgeColorBlue ) != 0u ) {
				ft_detail::updateChannel( chB, ev );
			}
		}
	}

	const bool isInside = ( winding != 0 );
	const float trueSignedDist = isInside ? minTrueAbsDist : -minTrueAbsDist;
	const float invRange = 1.0f / max( job.pxRange, 1e-4f );

	if ( job.mode == kFtRasterModeSdf ) {
		const float enc = saturate( 0.5f + trueSignedDist * invRange );
		outAtlas.write( half4( half( enc ), half( enc ), half( enc ), half( enc ) ), dstCoord );
		return;
	}

	float dR = chR.pseudoDist;
	float dG = chG.pseudoDist;
	float dB = chB.pseudoDist;
	const float med = ft_detail::median3( dR, dG, dB );
	// Chlumsky winding sign consistency fix: guarantees interior positive / exterior negative everywhere.
	if ( minTrueAbsDist > 1e-4f && ( ( med > 0.0f ) != isInside ) ) {
		dR = -dR;
		dG = -dG;
		dB = -dB;
	}

	const float encR = saturate( 0.5f + dR * invRange );
	const float encG = saturate( 0.5f + dG * invRange );
	const float encB = saturate( 0.5f + dB * invRange );
	const float encA = saturate( 0.5f + trueSignedDist * invRange );
	outAtlas.write( half4( half( encR ), half( encG ), half( encB ), half( encA ) ), dstCoord );
}

// ============================================================================
// Graphics Pass: Subpixel-Positioned MSDF Text Renderer with Outline/Shadow/Glow
// ============================================================================
vertex ft_detail::FtTextVertexOut fontTextVertex( uint vertexId [[vertex_id]], uint instanceId [[instance_id]],
												  constant FtTextFrameUniforms& frame [[buffer( 0 )]],
												  device const FtGlyphQuad* quads [[buffer( 1 )]] ) {
	const FtGlyphQuad q = quads[instanceId];

	const float x0 = q.rectPx.x;
	const float y0 = q.rectPx.y;
	const float x1 = q.rectPx.x + q.rectPx.z;
	const float y1 = q.rectPx.y + q.rectPx.w;

	const uint corner = vertexId % 6u;
	float2 t;
	if ( corner == 0u || corner == 3u ) {
		t = float2( 0.0f, 0.0f );
	} else if ( corner == 1u ) {
		t = float2( 1.0f, 0.0f );
	} else if ( corner == 2u || corner == 4u ) {
		t = float2( 1.0f, 1.0f );
	} else {
		t = float2( 0.0f, 1.0f );
	}

	const float2 px = float2( mix( x0, x1, t.x ), mix( y0, y1, t.y ) );
	const float2 ndc = float2( px.x * frame.invViewportPx.x * 2.0f - 1.0f,
							   1.0f - px.y * frame.invViewportPx.y * 2.0f );

	ft_detail::FtTextVertexOut out;
	out.clipPos = float4( ndc, 0.0f, 1.0f );
	out.pixelPos = px;
	out.uv = float2( mix( q.uvRect.x, q.uvRect.z, t.x ), mix( q.uvRect.y, q.uvRect.w, t.y ) );
	out.instanceId = instanceId;
	return out;
}

fragment half4 fontTextFragment( ft_detail::FtTextVertexOut in [[stage_in]],
								 constant FtTextFrameUniforms& frame [[buffer( 0 )]],
								 device const FtGlyphQuad* quads [[buffer( 1 )]],
								 texture2d<half, access::sample> msdfAtlas [[texture( 0 )]] ) {
	const FtGlyphQuad q = quads[in.instanceId];
	const float clipA = ft_detail::scissorAlpha( in.pixelPos, q.clipRectPx );
	if ( clipA <= 1e-4f ) {
		discard_fragment();
	}

	constexpr sampler msdfSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float4 sampleRgba = float4( msdfAtlas.sample( msdfSampler, in.uv ) );
	const float msdfSd = ft_detail::median3( sampleRgba.r, sampleRgba.g, sampleRgba.b );
	const float trueSd = sampleRgba.a;

	// Exact Chlumsky (2015) screen-space distance range via hardware partial derivatives.
	const float2 uvDeriv = max( fwidth( in.uv ), float2( 1e-6f ) );
	const float2 unitRange = float2( max( q.params.x, 1.0f ) ) / max( frame.atlasSizePx, float2( 1.0f ) );
	const float2 screenTexSize = float2( 1.0f ) / uvDeriv;
	const float screenPxRange = max( 0.5f * dot( unitRange, screenTexSize ), 1.0f );

	const float edgeThreshold = q.effectParams.w;
	const float screenPxDist = screenPxRange * ( msdfSd - edgeThreshold );
	const float fillCoverage = saturate( screenPxDist + 0.5f );

	float4 premul = float4( 0.0f );

	// 1. Optional drop shadow / outer glow using artifact-free MTSDF alpha channel.
	const float shadowSoftness = max( q.params.z, 0.0f );
	const float glowRadius = max( q.effectParams.z, 0.0f );
	const float2 shadowOffPx = q.effectParams.xy;
	const bool hasOffset = dot( shadowOffPx, shadowOffPx ) > 0.01f;
	if ( q.effectColor.a > 1e-4f && ( shadowSoftness > 0.01f || glowRadius > 0.01f || hasOffset ) ) {
		float shadowSd = trueSd;
		if ( hasOffset ) {
			const float2 uvPerPx = float2( ( q.uvRect.z - q.uvRect.x ) / max( q.rectPx.z, 1e-3f ),
										   ( q.uvRect.w - q.uvRect.y ) / max( q.rectPx.w, 1e-3f ) );
			const float2 halfTexel = float2( 0.5f ) / max( frame.atlasSizePx, float2( 1.0f ) );
			const float2 uvMin = q.uvRect.xy + halfTexel;
			const float2 uvMax = max( uvMin, q.uvRect.zw - halfTexel );
			const float2 shadowUv = clamp( in.uv - shadowOffPx * uvPerPx, uvMin, uvMax );
			shadowSd = float( msdfAtlas.sample( msdfSampler, shadowUv ).a );
		}
		const float shadowDistPx = screenPxRange * ( shadowSd - edgeThreshold );
		const float effBlur = max( max( shadowSoftness, glowRadius ), 0.5f );
		const float shadowCov = smoothstep( -effBlur, 0.5f, shadowDistPx );
		const float sA = q.effectColor.a * shadowCov;
		premul = float4( q.effectColor.rgb * sA, sA );
	}

	// 2. Optional crisp MSDF outline stroke.
	const float outlineW = max( q.params.y, 0.0f );
	if ( outlineW > 0.01f && q.outlineColor.a > 1e-4f ) {
		const float outerCov = saturate( screenPxDist + outlineW + 0.5f );
		const float ringCov = saturate( outerCov - fillCoverage );
		const float oA = q.outlineColor.a * ringCov;
		premul.rgb = q.outlineColor.rgb * oA + premul.rgb * ( 1.0f - oA );
		premul.a = oA + premul.a * ( 1.0f - oA );
	}

	// 3. Razor-sharp glyph interior fill composited over outline/shadow.
	if ( fillCoverage > 1e-4f && q.fillColor.a > 1e-4f ) {
		const float fA = q.fillColor.a * fillCoverage;
		premul.rgb = q.fillColor.rgb * fA + premul.rgb * ( 1.0f - fA );
		premul.a = fA + premul.a * ( 1.0f - fA );
	}

	if ( premul.a <= 1e-4f ) {
		discard_fragment();
	}

	const float opacity = saturate( q.params.w );
	const float3 straightRgb = premul.rgb / max( premul.a, 1e-4f );
	const float finalA = premul.a * clipA * opacity;
	return half4( half3( saturate( straightRgb ) ), half( saturate( finalA ) ) );
}
