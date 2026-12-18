#include <metal_stdlib>
#include "Engine/Cooker/NativeGpuAssetCooker.h"

using namespace metal;
using namespace engine::cooker;

// ============================================================================
// Internal Math & Bit-Packing Helpers (Metal 3.1, -Wall -Werror clean)
// ============================================================================

static inline float cookerSrgbToLinear( float c ) {
	const float x = saturate( c );
	return ( x <= 0.04045f ) ? ( x * ( 1.0f / 12.92f ) ) : pow( ( x + 0.055f ) * ( 1.0f / 1.055f ), 2.4f );
}

static inline float cookerLinearToSrgb( float c ) {
	const float x = saturate( c );
	return ( x <= 0.0031308f ) ? ( x * 12.92f ) : ( 1.055f * pow( x, 1.0f / 2.4f ) - 0.055f );
}

static inline float cookerBesselI0( float x ) {
	float sum = 1.0f;
	float term = 1.0f;
	const float halfX = 0.5f * x;
	const float halfX2 = halfX * halfX;
	for ( uint32_t k = 1u; k <= 12u; ++k ) {
		const float fk = float( k );
		term *= halfX2 / ( fk * fk );
		sum += term;
	}
	return sum;
}

static inline float cookerSincPi( float x ) {
	const float ax = abs( x );
	if ( ax < 1e-5f ) {
		return 1.0f;
	}
	const float px = 3.14159265f * x;
	return sin( px ) / px;
}

static inline float cookerKaiserWeight( float x, float radius, float alpha, float invI0Alpha ) {
	const float ax = abs( x );
	if ( ax >= radius ) {
		return 0.0f;
	}
	const float ratio = ax / radius;
	const float root = sqrt( max( 0.0f, 1.0f - ratio * ratio ) );
	return cookerSincPi( x ) * cookerBesselI0( alpha * root ) * invI0Alpha;
}

static inline void packBits128( thread uint4& blk, uint32_t bitPos, uint32_t bitCount, uint32_t val ) {
	for ( uint32_t b = 0u; b < bitCount; ++b ) {
		if ( ( ( val >> b ) & 1u ) != 0u ) {
			const uint32_t p = bitPos + b;
			blk[p >> 5u] |= ( 1u << ( p & 31u ) );
		}
	}
}

static inline void packBitsReversed128( thread uint4& blk, uint32_t logicalBitPos, uint32_t bitCount,
										uint32_t val ) {
	for ( uint32_t b = 0u; b < bitCount; ++b ) {
		if ( ( ( val >> b ) & 1u ) != 0u ) {
			const uint32_t p = 127u - ( logicalBitPos + b );
			blk[p >> 5u] |= ( 1u << ( p & 31u ) );
		}
	}
}

static inline uint32_t astcInfillWeight( uint32_t s, uint32_t t, uint32_t blockW, uint32_t blockH,
										 uint32_t gridW, uint32_t gridH,
										 thread const uint32_t* unqWeights ) {
	if ( gridW == blockW && gridH == blockH ) {
		return unqWeights[t * gridW + s];
	}
	const uint32_t Ds = ( 1024u + ( blockW >> 1u ) ) / ( blockW - 1u );
	const uint32_t Dt = ( 1024u + ( blockH >> 1u ) ) / ( blockH - 1u );
	const uint32_t cs = Ds * s;
	const uint32_t ct = Dt * t;
	const uint32_t gs = ( cs * ( gridW - 1u ) + 32u ) >> 6u;
	const uint32_t gt = ( ct * ( gridH - 1u ) + 32u ) >> 6u;
	const uint32_t js = gs >> 4u;
	const uint32_t fs = gs & 15u;
	const uint32_t jt = gt >> 4u;
	const uint32_t ft = gt & 15u;
	const uint32_t w11 = ( fs * ft + 8u ) >> 4u;
	const uint32_t w10 = ft - w11;
	const uint32_t w01 = fs - w11;
	const uint32_t w00 = 16u - fs - ft + w11;
	const uint32_t p00 = unqWeights[jt * gridW + js];
	const uint32_t p01 = ( js + 1u < gridW ) ? unqWeights[jt * gridW + js + 1u] : 0u;
	const uint32_t p10 = ( jt + 1u < gridH ) ? unqWeights[( jt + 1u ) * gridW + js] : 0u;
	const uint32_t p11 =
		( js + 1u < gridW && jt + 1u < gridH ) ? unqWeights[( jt + 1u ) * gridW + js + 1u] : 0u;
	return ( p00 * w00 + p01 * w01 + p10 * w10 + p11 * w11 + 8u ) >> 4u;
}

static inline float3 pcaAxis3( thread const float3* px, uint32_t count, float3 mu, float3 cmin, float3 cmax ) {
	float c00 = 0.0f, c01 = 0.0f, c02 = 0.0f;
	float c11 = 0.0f, c12 = 0.0f, c22 = 0.0f;
	float3 bestDev = float3( 0.0f );
	float bestDistSq = 0.0f;
	for ( uint32_t i = 0u; i < count; ++i ) {
		const float3 d = px[i] - mu;
		const float dSq = dot( d, d );
		if ( dSq > bestDistSq ) {
			bestDistSq = dSq;
			bestDev = d;
		}
		c00 += d.x * d.x;
		c01 += d.x * d.y;
		c02 += d.x * d.z;
		c11 += d.y * d.y;
		c12 += d.y * d.z;
		c22 += d.z * d.z;
	}
	// Seed from furthest deviation from mean so opponent-color blocks (where cmax-cmin is
	// orthogonal to actual variation, e.g. red/green checkerboards) never collapse!
	float3 v = ( bestDistSq > 1e-6f ) ? bestDev : ( cmax - cmin );
	if ( length_squared( v ) < 1e-6f ) {
		v = float3( 1.0f, 1.0f, 1.0f );
	}
	v = normalize( v );
	for ( uint32_t iter = 0u; iter < 6u; ++iter ) {
		float3 nextV = float3( c00 * v.x + c01 * v.y + c02 * v.z,
							   c01 * v.x + c11 * v.y + c12 * v.z,
							   c02 * v.x + c12 * v.y + c22 * v.z );
		float nLen = length( nextV );
		if ( nLen < 1e-7f ) {
			// Fallback to max-variance covariance column if seed was orthogonal to dominant axis.
			if ( c00 >= c11 && c00 >= c22 ) {
				nextV = float3( c00, c01, c02 );
			} else if ( c11 >= c22 ) {
				nextV = float3( c01, c11, c12 );
			} else {
				nextV = float3( c02, c12, c22 );
			}
			nLen = length( nextV );
			if ( nLen < 1e-7f ) {
				break;
			}
		}
		v = nextV / nLen;
	}
	return v;
}

static inline float4 matMulCov4( thread const float* cov, float4 v ) {
	return float4( cov[0] * v.x + cov[1] * v.y + cov[2] * v.z + cov[3] * v.w,
				   cov[4] * v.x + cov[5] * v.y + cov[6] * v.z + cov[7] * v.w,
				   cov[8] * v.x + cov[9] * v.y + cov[10] * v.z + cov[11] * v.w,
				   cov[12] * v.x + cov[13] * v.y + cov[14] * v.z + cov[15] * v.w );
}

static inline float4 maxVarCovColumn4( thread const float* cov ) {
	uint32_t bestAxis = 0u;
	float bestDiag = cov[0];
	for ( uint32_t a = 1u; a < 4u; ++a ) {
		const float diag = cov[a * 4u + a];
		if ( diag > bestDiag ) {
			bestDiag = diag;
			bestAxis = a;
		}
	}
	return float4( cov[bestAxis * 4u + 0u], cov[bestAxis * 4u + 1u],
				   cov[bestAxis * 4u + 2u], cov[bestAxis * 4u + 3u] );
}

static inline float4 pcaPrimaryAxis4FromCov( thread const float* cov, float4 seed ) {
	float4 v0 = ( length_squared( seed ) > 1e-6f ) ? normalize( seed )
												   : normalize( float4( 0.57735f, 0.57735f, 0.57735f, 0.05f ) );
	if ( length_squared( matMulCov4( cov, v0 ) ) < 1e-12f ) {
		const float4 col = maxVarCovColumn4( cov );
		if ( length_squared( col ) > 1e-12f ) {
			v0 = normalize( col );
		}
	}
	for ( uint32_t iter = 0u; iter < 6u; ++iter ) {
		const float4 nv = matMulCov4( cov, v0 );
		const float nLen = length( nv );
		if ( nLen < 1e-8f ) {
			break;
		}
		v0 = nv / nLen;
	}
	return v0;
}

static inline void pcaTopTwoAxes4FromCov( thread float* cov, thread float4& outE0, thread float4& outE1 ) {
	const float4 v0 = pcaPrimaryAxis4FromCov( cov, float4( 0.57735f, 0.57735f, 0.57735f, 0.05f ) );
	outE0 = v0;

	const float4 mv0 = matMulCov4( cov, v0 );
	const float lambda0 = dot( v0, mv0 );
	const float v0Arr[4] = { v0.x, v0.y, v0.z, v0.w };
	for ( uint32_t a = 0u; a < 4u; ++a ) {
		for ( uint32_t b = 0u; b < 4u; ++b ) {
			cov[a * 4u + b] -= lambda0 * v0Arr[a] * v0Arr[b];
		}
	}

	float4 v1 = maxVarCovColumn4( cov );
	v1 -= v0 * dot( v1, v0 );
	if ( length_squared( v1 ) < 1e-8f ) {
		v1 = float4( -v0.y, v0.x, -v0.w, v0.z );
		v1 -= v0 * dot( v1, v0 );
	}
	if ( length_squared( v1 ) < 1e-6f ) {
		v1 = float4( 0.0f, -v0.z, v0.y, 0.0f );
		v1 -= v0 * dot( v1, v0 );
	}
	v1 = ( length_squared( v1 ) > 1e-8f ) ? normalize( v1 ) : float4( 0.0f, 1.0f, 0.0f, 0.0f );
	for ( uint32_t iter = 0u; iter < 6u; ++iter ) {
		float4 nv = matMulCov4( cov, v1 );
		nv -= v0 * dot( nv, v0 );
		const float nLen = length( nv );
		if ( nLen < 1e-8f ) {
			break;
		}
		v1 = nv / nLen;
	}
	outE1 = v1;
}

static inline float evalAstcCandidate( thread const float3* px, uint32_t blockW, uint32_t blockH,
									   uint32_t gridW, uint32_t gridH, uint32_t weightBitWidth,
									   uint32_t blockModeCode, float3 initE0, float3 initE1,
									   uint32_t qualityIters, thread uint4& outBlock ) {
	const uint32_t texelCount = blockW * blockH;
	const uint32_t gridCount = gridW * gridH;
	const uint32_t maxQ = ( 1u << weightBitWidth ) - 1u;

	float3 e0 = initE0;
	float3 e1 = initE1;
	uint32_t qWeights[32];
	uint32_t unqWeights[32];
	for ( uint32_t k = 0u; k < 32u; ++k ) {
		qWeights[k] = 0u;
		unqWeights[k] = 0u;
	}

	const uint32_t passes = clamp( qualityIters, 1u, 6u );
	for ( uint32_t pass = 0u; pass < passes; ++pass ) {
		const float3 dir = e1 - e0;
		const float dirLenSq = dot( dir, dir );
		const float invLenSq = ( dirLenSq > 1e-5f ) ? ( 1.0f / dirLenSq ) : 0.0f;

		float gridNum[32];
		float gridDen[32];
		for ( uint32_t k = 0u; k < gridCount; ++k ) {
			gridNum[k] = 0.0f;
			gridDen[k] = 0.0f;
		}

		if ( gridW == blockW && gridH == blockH ) {
			for ( uint32_t i = 0u; i < texelCount; ++i ) {
				const float t = ( invLenSq > 0.0f ) ? saturate( dot( px[i] - e0, dir ) * invLenSq ) : 0.0f;
				gridNum[i] = t;
				gridDen[i] = 1.0f;
			}
		} else {
			const uint32_t Ds = ( 1024u + ( blockW >> 1u ) ) / ( blockW - 1u );
			const uint32_t Dt = ( 1024u + ( blockH >> 1u ) ) / ( blockH - 1u );
			for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
				const uint32_t gt = ( Dt * ty * ( gridH - 1u ) + 32u ) >> 6u;
				const uint32_t jt = gt >> 4u;
				const uint32_t ft = gt & 15u;
				for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
					const float t =
						( invLenSq > 0.0f ) ? saturate( dot( px[ty * blockW + tx] - e0, dir ) * invLenSq ) : 0.0f;
					const uint32_t gs = ( Ds * tx * ( gridW - 1u ) + 32u ) >> 6u;
					const uint32_t js = gs >> 4u;
					const uint32_t fs = gs & 15u;
					const uint32_t w11 = ( fs * ft + 8u ) >> 4u;
					const uint32_t w10 = ft - w11;
					const uint32_t w01 = fs - w11;
					const uint32_t w00 = 16u - fs - ft + w11;
					const uint32_t i00 = jt * gridW + js;
					gridNum[i00] += float( w00 ) * t;
					gridDen[i00] += float( w00 );
					if ( js + 1u < gridW && w01 > 0u ) {
						const uint32_t i01 = jt * gridW + js + 1u;
						gridNum[i01] += float( w01 ) * t;
						gridDen[i01] += float( w01 );
					}
					if ( jt + 1u < gridH && w10 > 0u ) {
						const uint32_t i10 = ( jt + 1u ) * gridW + js;
						gridNum[i10] += float( w10 ) * t;
						gridDen[i10] += float( w10 );
					}
					if ( js + 1u < gridW && jt + 1u < gridH && w11 > 0u ) {
						const uint32_t i11 = ( jt + 1u ) * gridW + js + 1u;
						gridNum[i11] += float( w11 ) * t;
						gridDen[i11] += float( w11 );
					}
				}
			}
		}

		for ( uint32_t k = 0u; k < gridCount; ++k ) {
			const float tg = ( gridDen[k] > 1e-6f ) ? saturate( gridNum[k] / gridDen[k] ) : 0.0f;
			const uint32_t q = min( uint32_t( round( tg * float( maxQ ) ) ), maxQ );
			qWeights[k] = q;
			unqWeights[k] =
				( weightBitWidth == 3u ) ? cookerAstcUnquantWeight3( q ) : cookerAstcUnquantWeight2( q );
		}

		// Least-squares endpoint refinement against exact infilled ASTC weights.
		float a00 = 0.0f, a01 = 0.0f, a11 = 0.0f;
		float3 b0 = float3( 0.0f );
		float3 b1 = float3( 0.0f );
		for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
			for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
				const uint32_t w = astcInfillWeight( tx, ty, blockW, blockH, gridW, gridH, unqWeights );
				const float wf = float( w ) * ( 1.0f / 64.0f );
				const float omw = 1.0f - wf;
				const float3 c = px[ty * blockW + tx];
				a00 += omw * omw;
				a01 += omw * wf;
				a11 += wf * wf;
				b0 += omw * c;
				b1 += wf * c;
			}
		}
		const float det = a00 * a11 - a01 * a01;
		if ( det > 1e-4f ) {
			const float invDet = 1.0f / det;
			e0 = clamp( ( a11 * b0 - a01 * b1 ) * invDet, float3( 0.0f ), float3( 255.0f ) );
			e1 = clamp( ( a00 * b1 - a01 * b0 ) * invDet, float3( 0.0f ), float3( 255.0f ) );
		}
	}

	uint32_t r0 = uint32_t( clamp( round( e0.x ), 0.0f, 255.0f ) );
	uint32_t g0 = uint32_t( clamp( round( e0.y ), 0.0f, 255.0f ) );
	uint32_t b0 = uint32_t( clamp( round( e0.z ), 0.0f, 255.0f ) );
	uint32_t r1 = uint32_t( clamp( round( e1.x ), 0.0f, 255.0f ) );
	uint32_t g1 = uint32_t( clamp( round( e1.y ), 0.0f, 255.0f ) );
	uint32_t b1 = uint32_t( clamp( round( e1.z ), 0.0f, 255.0f ) );

	// Enforce r0+g0+b0 <= r1+g1+b1 so ASTC CEM=8 never triggers blue contraction.
	if ( r0 + g0 + b0 > r1 + g1 + b1 ) {
		const uint32_t tr = r0;
		r0 = r1;
		r1 = tr;
		const uint32_t tg = g0;
		g0 = g1;
		g1 = tg;
		const uint32_t tb = b0;
		b0 = b1;
		b1 = tb;
		for ( uint32_t k = 0u; k < gridCount; ++k ) {
			const uint32_t q = maxQ - qWeights[k];
			qWeights[k] = q;
			unqWeights[k] =
				( weightBitWidth == 3u ) ? cookerAstcUnquantWeight3( q ) : cookerAstcUnquantWeight2( q );
		}
	}

	// Exact ASTC LDR hardware decode squared error.
	const uint32_t R0 = r0 * 257u;
	const uint32_t G0 = g0 * 257u;
	const uint32_t B0 = b0 * 257u;
	const uint32_t R1 = r1 * 257u;
	const uint32_t G1 = g1 * 257u;
	const uint32_t B1 = b1 * 257u;
	float sse = 0.0f;
	for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
		for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
			const uint32_t w = astcInfillWeight( tx, ty, blockW, blockH, gridW, gridH, unqWeights );
			const uint32_t omw = 64u - w;
			const float dr = float( ( ( R0 * omw + R1 * w + 32u ) >> 6u ) >> 8u ) - px[ty * blockW + tx].x;
			const float dg = float( ( ( G0 * omw + G1 * w + 32u ) >> 6u ) >> 8u ) - px[ty * blockW + tx].y;
			const float db = float( ( ( B0 * omw + B1 * w + 32u ) >> 6u ) >> 8u ) - px[ty * blockW + tx].z;
			sse += dr * dr + dg * dg + db * db;
		}
	}

	uint4 blk = uint4( 0u );
	packBits128( blk, 0u, 11u, blockModeCode );
	packBits128( blk, 11u, 2u, 0u );
	packBits128( blk, 13u, 4u, kAstcCemLdrRgbDirect );
	packBits128( blk, 17u, 8u, r0 );
	packBits128( blk, 25u, 8u, r1 );
	packBits128( blk, 33u, 8u, g0 );
	packBits128( blk, 41u, 8u, g1 );
	packBits128( blk, 49u, 8u, b0 );
	packBits128( blk, 57u, 8u, b1 );
	for ( uint32_t k = 0u; k < gridCount; ++k ) {
		packBitsReversed128( blk, k * weightBitWidth, weightBitWidth, qWeights[k] );
	}
	outBlock = blk;
	return sse;
}

static inline float evalAstcCandidateRgba( thread const float4* px, uint32_t blockW, uint32_t blockH,
										   uint32_t gridW, uint32_t gridH, uint32_t weightBitWidth,
										   uint32_t blockModeCode, float4 initE0, float4 initE1,
										   uint32_t qualityIters, thread uint4& outBlock ) {
	const uint32_t texelCount = blockW * blockH;
	const uint32_t gridCount = gridW * gridH;
	const uint32_t maxQ = ( 1u << weightBitWidth ) - 1u;

	float4 e0 = initE0;
	float4 e1 = initE1;
	uint32_t qWeights[32];
	uint32_t unqWeights[32];
	for ( uint32_t k = 0u; k < 32u; ++k ) {
		qWeights[k] = 0u;
		unqWeights[k] = 0u;
	}

	const uint32_t passes = clamp( qualityIters, 1u, 6u );
	for ( uint32_t pass = 0u; pass < passes; ++pass ) {
		const float4 dir = e1 - e0;
		const float dirLenSq = dot( dir, dir );
		const float invLenSq = ( dirLenSq > 1e-5f ) ? ( 1.0f / dirLenSq ) : 0.0f;

		float gridNum[32];
		float gridDen[32];
		for ( uint32_t k = 0u; k < gridCount; ++k ) {
			gridNum[k] = 0.0f;
			gridDen[k] = 0.0f;
		}

		if ( gridW == blockW && gridH == blockH ) {
			for ( uint32_t i = 0u; i < texelCount; ++i ) {
				const float t = ( invLenSq > 0.0f ) ? saturate( dot( px[i] - e0, dir ) * invLenSq ) : 0.0f;
				gridNum[i] = t;
				gridDen[i] = 1.0f;
			}
		} else {
			const uint32_t Ds = ( 1024u + ( blockW >> 1u ) ) / ( blockW - 1u );
			const uint32_t Dt = ( 1024u + ( blockH >> 1u ) ) / ( blockH - 1u );
			for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
				const uint32_t gt = ( Dt * ty * ( gridH - 1u ) + 32u ) >> 6u;
				const uint32_t jt = gt >> 4u;
				const uint32_t ft = gt & 15u;
				for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
					const float t =
						( invLenSq > 0.0f ) ? saturate( dot( px[ty * blockW + tx] - e0, dir ) * invLenSq ) : 0.0f;
					const uint32_t gs = ( Ds * tx * ( gridW - 1u ) + 32u ) >> 6u;
					const uint32_t js = gs >> 4u;
					const uint32_t fs = gs & 15u;
					const uint32_t w11 = ( fs * ft + 8u ) >> 4u;
					const uint32_t w10 = ft - w11;
					const uint32_t w01 = fs - w11;
					const uint32_t w00 = 16u - fs - ft + w11;
					const uint32_t i00 = jt * gridW + js;
					gridNum[i00] += float( w00 ) * t;
					gridDen[i00] += float( w00 );
					if ( js + 1u < gridW && w01 > 0u ) {
						const uint32_t i01 = jt * gridW + js + 1u;
						gridNum[i01] += float( w01 ) * t;
						gridDen[i01] += float( w01 );
					}
					if ( jt + 1u < gridH && w10 > 0u ) {
						const uint32_t i10 = ( jt + 1u ) * gridW + js;
						gridNum[i10] += float( w10 ) * t;
						gridDen[i10] += float( w10 );
					}
					if ( js + 1u < gridW && jt + 1u < gridH && w11 > 0u ) {
						const uint32_t i11 = ( jt + 1u ) * gridW + js + 1u;
						gridNum[i11] += float( w11 ) * t;
						gridDen[i11] += float( w11 );
					}
				}
			}
		}

		for ( uint32_t k = 0u; k < gridCount; ++k ) {
			const float tg = ( gridDen[k] > 1e-6f ) ? saturate( gridNum[k] / gridDen[k] ) : 0.0f;
			const uint32_t q = min( uint32_t( round( tg * float( maxQ ) ) ), maxQ );
			qWeights[k] = q;
			unqWeights[k] =
				( weightBitWidth == 3u ) ? cookerAstcUnquantWeight3( q ) : cookerAstcUnquantWeight2( q );
		}

		float a00 = 0.0f, a01 = 0.0f, a11 = 0.0f;
		float4 b0 = float4( 0.0f );
		float4 b1 = float4( 0.0f );
		for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
			for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
				const uint32_t w = astcInfillWeight( tx, ty, blockW, blockH, gridW, gridH, unqWeights );
				const float wf = float( w ) * ( 1.0f / 64.0f );
				const float omw = 1.0f - wf;
				const float4 c = px[ty * blockW + tx];
				a00 += omw * omw;
				a01 += omw * wf;
				a11 += wf * wf;
				b0 += omw * c;
				b1 += wf * c;
			}
		}
		const float det = a00 * a11 - a01 * a01;
		if ( det > 1e-4f ) {
			const float invDet = 1.0f / det;
			e0 = clamp( ( a11 * b0 - a01 * b1 ) * invDet, float4( 0.0f ), float4( 255.0f ) );
			e1 = clamp( ( a00 * b1 - a01 * b0 ) * invDet, float4( 0.0f ), float4( 255.0f ) );
		}
	}

	uint32_t r0 = uint32_t( clamp( round( e0.x ), 0.0f, 255.0f ) );
	uint32_t g0 = uint32_t( clamp( round( e0.y ), 0.0f, 255.0f ) );
	uint32_t b0 = uint32_t( clamp( round( e0.z ), 0.0f, 255.0f ) );
	uint32_t a0 = uint32_t( clamp( round( e0.w ), 0.0f, 255.0f ) );
	uint32_t r1 = uint32_t( clamp( round( e1.x ), 0.0f, 255.0f ) );
	uint32_t g1 = uint32_t( clamp( round( e1.y ), 0.0f, 255.0f ) );
	uint32_t b1 = uint32_t( clamp( round( e1.z ), 0.0f, 255.0f ) );
	uint32_t a1 = uint32_t( clamp( round( e1.w ), 0.0f, 255.0f ) );

	// Enforce r0+g0+b0 <= r1+g1+b1 so ASTC CEM=12 never triggers blue contraction.
	if ( r0 + g0 + b0 > r1 + g1 + b1 ) {
		const uint32_t tr = r0;
		r0 = r1;
		r1 = tr;
		const uint32_t tg = g0;
		g0 = g1;
		g1 = tg;
		const uint32_t tb = b0;
		b0 = b1;
		b1 = tb;
		const uint32_t ta = a0;
		a0 = a1;
		a1 = ta;
		for ( uint32_t k = 0u; k < gridCount; ++k ) {
			const uint32_t q = maxQ - qWeights[k];
			qWeights[k] = q;
			unqWeights[k] =
				( weightBitWidth == 3u ) ? cookerAstcUnquantWeight3( q ) : cookerAstcUnquantWeight2( q );
		}
	}

	const uint32_t R0 = r0 * 257u, G0 = g0 * 257u, B0 = b0 * 257u, A0 = a0 * 257u;
	const uint32_t R1 = r1 * 257u, G1 = g1 * 257u, B1 = b1 * 257u, A1 = a1 * 257u;
	float sse = 0.0f;
	for ( uint32_t ty = 0u; ty < blockH; ++ty ) {
		for ( uint32_t tx = 0u; tx < blockW; ++tx ) {
			const uint32_t w = astcInfillWeight( tx, ty, blockW, blockH, gridW, gridH, unqWeights );
			const uint32_t omw = 64u - w;
			const float4 ref = px[ty * blockW + tx];
			const float dr = float( ( ( R0 * omw + R1 * w + 32u ) >> 6u ) >> 8u ) - ref.x;
			const float dg = float( ( ( G0 * omw + G1 * w + 32u ) >> 6u ) >> 8u ) - ref.y;
			const float db = float( ( ( B0 * omw + B1 * w + 32u ) >> 6u ) >> 8u ) - ref.z;
			const float da = float( ( ( A0 * omw + A1 * w + 32u ) >> 6u ) >> 8u ) - ref.w;
			sse += dr * dr + dg * dg + db * db + da * da;
		}
	}

	uint4 blk = uint4( 0u );
	packBits128( blk, 0u, 11u, blockModeCode );
	packBits128( blk, 11u, 2u, 0u );
	packBits128( blk, 13u, 4u, kAstcCemLdrRgbaDirect );
	packBits128( blk, 17u, 8u, r0 );
	packBits128( blk, 25u, 8u, r1 );
	packBits128( blk, 33u, 8u, g0 );
	packBits128( blk, 41u, 8u, g1 );
	packBits128( blk, 49u, 8u, b0 );
	packBits128( blk, 57u, 8u, b1 );
	packBits128( blk, 65u, 8u, a0 );
	packBits128( blk, 73u, 8u, a1 );
	for ( uint32_t k = 0u; k < gridCount; ++k ) {
		packBitsReversed128( blk, k * weightBitWidth, weightBitWidth, qWeights[k] );
	}
	outBlock = blk;
	return sse;
}

static inline float ntcLoadFine64( device const NtcLatentTile64& t, uint32_t gx, uint32_t gy ) {
	const uint32_t idx = gy * 8u + gx;
	const float2 pair = cookerUnpackNibblePair( t.latentFine[idx >> 1u], 1.0f / 7.0f );
	return ( ( idx & 1u ) == 0u ) ? pair.x : pair.y;
}

static inline void fitBilinearGrid4x4( thread const float* samples, uint32_t tileDim, uint32_t passes,
									   thread float* knots ) {
	const float scale = 3.0f / float( tileDim - 1u );
	float num[16];
	float den[16];
	for ( uint32_t k = 0u; k < 16u; ++k ) {
		num[k] = 0.0f;
		den[k] = 0.0f;
	}
	for ( uint32_t ly = 0u; ly < tileDim; ++ly ) {
		const float fv = float( ly ) * scale;
		const uint32_t iy = min( uint32_t( floor( fv ) ), 2u );
		const float fy = fv - float( iy );
		for ( uint32_t lx = 0u; lx < tileDim; ++lx ) {
			const float fu = float( lx ) * scale;
			const uint32_t ix = min( uint32_t( floor( fu ) ), 2u );
			const float fx = fu - float( ix );
			const float s = samples[ly * tileDim + lx];
			const float w00 = ( 1.0f - fx ) * ( 1.0f - fy );
			const float w10 = fx * ( 1.0f - fy );
			const float w01 = ( 1.0f - fx ) * fy;
			const float w11 = fx * fy;
			num[iy * 4u + ix] += w00 * s;
			den[iy * 4u + ix] += w00;
			num[iy * 4u + ix + 1u] += w10 * s;
			den[iy * 4u + ix + 1u] += w10;
			num[( iy + 1u ) * 4u + ix] += w01 * s;
			den[( iy + 1u ) * 4u + ix] += w01;
			num[( iy + 1u ) * 4u + ix + 1u] += w11 * s;
			den[( iy + 1u ) * 4u + ix + 1u] += w11;
		}
	}
	for ( uint32_t k = 0u; k < 16u; ++k ) {
		knots[k] = ( den[k] > 1e-6f ) ? ( num[k] / den[k] ) : 0.0f;
	}
	for ( uint32_t p = 0u; p < passes; ++p ) {
		for ( uint32_t k = 0u; k < 16u; ++k ) {
			num[k] = 0.0f;
			den[k] = 0.0f;
		}
		for ( uint32_t ly = 0u; ly < tileDim; ++ly ) {
			const float fv = float( ly ) * scale;
			const uint32_t iy = min( uint32_t( floor( fv ) ), 2u );
			const float fy = fv - float( iy );
			for ( uint32_t lx = 0u; lx < tileDim; ++lx ) {
				const float fu = float( lx ) * scale;
				const uint32_t ix = min( uint32_t( floor( fu ) ), 2u );
				const float fx = fu - float( ix );
				const float w00 = ( 1.0f - fx ) * ( 1.0f - fy );
				const float w10 = fx * ( 1.0f - fy );
				const float w01 = ( 1.0f - fx ) * fy;
				const float w11 = fx * fy;
				const float pred = knots[iy * 4u + ix] * w00 + knots[iy * 4u + ix + 1u] * w10 +
								   knots[( iy + 1u ) * 4u + ix] * w01 +
								   knots[( iy + 1u ) * 4u + ix + 1u] * w11;
				const float err = samples[ly * tileDim + lx] - pred;
				num[iy * 4u + ix] += w00 * err;
				den[iy * 4u + ix] += w00 * w00;
				num[iy * 4u + ix + 1u] += w10 * err;
				den[iy * 4u + ix + 1u] += w10 * w10;
				num[( iy + 1u ) * 4u + ix] += w01 * err;
				den[( iy + 1u ) * 4u + ix] += w01 * w01;
				num[( iy + 1u ) * 4u + ix + 1u] += w11 * err;
				den[( iy + 1u ) * 4u + ix + 1u] += w11 * w11;
			}
		}
		for ( uint32_t k = 0u; k < 16u; ++k ) {
			if ( den[k] > 1e-6f ) {
				knots[k] += 0.75f * ( num[k] / den[k] );
			}
		}
	}
}

static inline void fitBilinearGrid8x8( thread const float* samples, uint32_t tileDim, uint32_t passes,
									   thread float* knots ) {
	const float scale = 7.0f / float( tileDim - 1u );
	float num[64];
	float den[64];
	for ( uint32_t k = 0u; k < 64u; ++k ) {
		num[k] = 0.0f;
		den[k] = 0.0f;
	}
	for ( uint32_t ly = 0u; ly < tileDim; ++ly ) {
		const float fv = float( ly ) * scale;
		const uint32_t iy = min( uint32_t( floor( fv ) ), 6u );
		const float fy = fv - float( iy );
		for ( uint32_t lx = 0u; lx < tileDim; ++lx ) {
			const float fu = float( lx ) * scale;
			const uint32_t ix = min( uint32_t( floor( fu ) ), 6u );
			const float fx = fu - float( ix );
			const float s = samples[ly * tileDim + lx];
			const float w00 = ( 1.0f - fx ) * ( 1.0f - fy );
			const float w10 = fx * ( 1.0f - fy );
			const float w01 = ( 1.0f - fx ) * fy;
			const float w11 = fx * fy;
			num[iy * 8u + ix] += w00 * s;
			den[iy * 8u + ix] += w00;
			num[iy * 8u + ix + 1u] += w10 * s;
			den[iy * 8u + ix + 1u] += w10;
			num[( iy + 1u ) * 8u + ix] += w01 * s;
			den[( iy + 1u ) * 8u + ix] += w01;
			num[( iy + 1u ) * 8u + ix + 1u] += w11 * s;
			den[( iy + 1u ) * 8u + ix + 1u] += w11;
		}
	}
	for ( uint32_t k = 0u; k < 64u; ++k ) {
		knots[k] = ( den[k] > 1e-6f ) ? ( num[k] / den[k] ) : 0.0f;
	}
	for ( uint32_t p = 0u; p < passes; ++p ) {
		for ( uint32_t k = 0u; k < 64u; ++k ) {
			num[k] = 0.0f;
			den[k] = 0.0f;
		}
		for ( uint32_t ly = 0u; ly < tileDim; ++ly ) {
			const float fv = float( ly ) * scale;
			const uint32_t iy = min( uint32_t( floor( fv ) ), 6u );
			const float fy = fv - float( iy );
			for ( uint32_t lx = 0u; lx < tileDim; ++lx ) {
				const float fu = float( lx ) * scale;
				const uint32_t ix = min( uint32_t( floor( fu ) ), 6u );
				const float fx = fu - float( ix );
				const float w00 = ( 1.0f - fx ) * ( 1.0f - fy );
				const float w10 = fx * ( 1.0f - fy );
				const float w01 = ( 1.0f - fx ) * fy;
				const float w11 = fx * fy;
				const float pred = knots[iy * 8u + ix] * w00 + knots[iy * 8u + ix + 1u] * w10 +
								   knots[( iy + 1u ) * 8u + ix] * w01 +
								   knots[( iy + 1u ) * 8u + ix + 1u] * w11;
				const float err = samples[ly * tileDim + lx] - pred;
				num[iy * 8u + ix] += w00 * err;
				den[iy * 8u + ix] += w00 * w00;
				num[iy * 8u + ix + 1u] += w10 * err;
				den[iy * 8u + ix + 1u] += w10 * w10;
				num[( iy + 1u ) * 8u + ix] += w01 * err;
				den[( iy + 1u ) * 8u + ix] += w01 * w01;
				num[( iy + 1u ) * 8u + ix + 1u] += w11 * err;
				den[( iy + 1u ) * 8u + ix + 1u] += w11 * w11;
			}
		}
		for ( uint32_t k = 0u; k < 64u; ++k ) {
			if ( den[k] > 1e-6f ) {
				knots[k] += 0.75f * ( num[k] / den[k] );
			}
		}
	}
}

// ============================================================================
// Kernel 1: High-Quality Windowed Kaiser-Sinc Mipmap Downsampler
// ============================================================================
kernel void cookKaiserMipDownsample( device const uchar4* srcRgba [[buffer( 0 )]],
									 device uchar4* dstRgba [[buffer( 1 )]],
									 constant CookerUniformsGpu& u [[buffer( 2 )]],
									 uint2 gid [[thread_position_in_grid]] ) {
	if ( u.srcWidth == 0u || u.srcHeight == 0u || gid.x >= u.dstWidth || gid.y >= u.dstHeight ) {
		return;
	}
	const bool isSrgb = ( u.flags & kCookerUniformFlagSrgb ) != 0u;
	const float scaleX = float( u.srcWidth ) / float( max( u.dstWidth, 1u ) );
	const float scaleY = float( u.srcHeight ) / float( max( u.dstHeight, 1u ) );
	const float cx = ( float( gid.x ) + 0.5f ) * scaleX - 0.5f;
	const float cy = ( float( gid.y ) + 0.5f ) * scaleY - 0.5f;
	const float radius = max( u.kaiserRadius, 1.0f );
	const float alpha = max( u.kaiserAlpha, 0.5f );
	const float invI0 = 1.0f / max( cookerBesselI0( alpha ), 1e-6f );

	const float radSrcX = radius * max( scaleX, 1.0f );
	const float radSrcY = radius * max( scaleY, 1.0f );
	const int32_t xMin = max( 0, int32_t( floor( cx - radSrcX ) ) );
	const int32_t xMax = min( int32_t( u.srcWidth ) - 1, int32_t( ceil( cx + radSrcX ) ) );
	const int32_t yMin = max( 0, int32_t( floor( cy - radSrcY ) ) );
	const int32_t yMax = min( int32_t( u.srcHeight ) - 1, int32_t( ceil( cy + radSrcY ) ) );
	const float invScaleX = 1.0f / max( scaleX, 1.0f );
	const float invScaleY = 1.0f / max( scaleY, 1.0f );

	float4 accum = float4( 0.0f );
	float weightSum = 0.0f;
	for ( int32_t sy = yMin; sy <= yMax; ++sy ) {
		const float wy = cookerKaiserWeight( ( float( sy ) - cy ) * invScaleY, radius, alpha, invI0 );
		if ( abs( wy ) < 1e-7f ) {
			continue;
		}
		const uint32_t rowBase = uint32_t( sy ) * u.srcWidth;
		for ( int32_t sx = xMin; sx <= xMax; ++sx ) {
			const float wx = cookerKaiserWeight( ( float( sx ) - cx ) * invScaleX, radius, alpha, invI0 );
			const float w = wx * wy;
			if ( abs( w ) < 1e-7f ) {
				continue;
			}
			const uchar4 p = srcRgba[rowBase + uint32_t( sx )];
			float4 cf = float4( p ) * ( 1.0f / 255.0f );
			if ( isSrgb ) {
				cf.x = cookerSrgbToLinear( cf.x );
				cf.y = cookerSrgbToLinear( cf.y );
				cf.z = cookerSrgbToLinear( cf.z );
			}
			accum += cf * w;
			weightSum += w;
		}
	}

	float4 outC = ( abs( weightSum ) > 1e-6f ) ? ( accum / weightSum ) : float4( 0.0f, 0.0f, 0.0f, 1.0f );
	outC = saturate( outC );
	if ( isSrgb ) {
		outC.x = cookerLinearToSrgb( outC.x );
		outC.y = cookerLinearToSrgb( outC.y );
		outC.z = cookerLinearToSrgb( outC.z );
	}
	const uint4 q = uint4( clamp( round( outC * 255.0f ), float4( 0.0f ), float4( 255.0f ) ) );
	dstRgba[gid.y * u.dstWidth + gid.x] = uchar4( q );
}

// ============================================================================
// Kernel 2: Spec-Compliant ASTC 4x4 / 6x6 / 8x8 CEM-8 (Opaque) & CEM-12 (RGBA) Encoder
// ============================================================================
kernel void cookEncodeAstcLdrBlocks( device const uchar4* srcRgba [[buffer( 0 )]],
									 device uint4* dstBlocks [[buffer( 1 )]],
									 constant CookerUniformsGpu& u [[buffer( 2 )]],
									 uint2 gid [[thread_position_in_grid]] ) {
	if ( u.srcWidth == 0u || u.srcHeight == 0u || gid.x >= u.blocksX || gid.y >= u.blocksY ) {
		return;
	}
	const uint32_t bw = clamp( u.blockW, 4u, 8u );
	const uint32_t bh = clamp( u.blockH, 4u, 8u );
	const uint32_t texelCount = bw * bh;

	float4 px4[64];
	float4 sum4 = float4( 0.0f );
	float3 cmin = float3( 255.0f );
	float3 cmax = float3( 0.0f );
	float minAlpha = 255.0f;
	const uint32_t baseX = gid.x * bw;
	const uint32_t baseY = gid.y * bh;
	for ( uint32_t ty = 0u; ty < bh; ++ty ) {
		const uint32_t sy = min( baseY + ty, u.srcHeight - 1u );
		const uint32_t row = sy * u.srcWidth;
		for ( uint32_t tx = 0u; tx < bw; ++tx ) {
			const uint32_t sx = min( baseX + tx, u.srcWidth - 1u );
			const uchar4 p = srcRgba[row + sx];
			const float4 c4 = float4( float( p.x ), float( p.y ), float( p.z ), float( p.w ) );
			px4[ty * bw + tx] = c4;
			sum4 += c4;
			cmin = min( cmin, c4.xyz );
			cmax = max( cmax, c4.xyz );
			minAlpha = min( minAlpha, c4.w );
		}
	}

	uint4 bestBlock = uint4( 0u );
	if ( minAlpha >= 255.0f ) {
		float3 px3[64];
		for ( uint32_t i = 0u; i < texelCount; ++i ) {
			px3[i] = px4[i].xyz;
		}
		const float3 mu = sum4.xyz / float( texelCount );
		const float3 axis = pcaAxis3( px3, texelCount, mu, cmin, cmax );
		float tMin = 1e9f;
		float tMax = -1e9f;
		for ( uint32_t i = 0u; i < texelCount; ++i ) {
			const float proj = dot( px3[i] - mu, axis );
			tMin = min( tMin, proj );
			tMax = max( tMax, proj );
		}
		const float3 initE0 = clamp( mu + axis * tMin, float3( 0.0f ), float3( 255.0f ) );
		const float3 initE1 = clamp( mu + axis * tMax, float3( 0.0f ), float3( 255.0f ) );

		const float bestSse = evalAstcCandidate( px3, bw, bh, 4u, 4u, 3u, kAstcBlockMode4x4Bit3, initE0, initE1,
												 u.qualityIterations, bestBlock );
		if ( bw == 6u && bh == 6u ) {
			uint4 altBlock = uint4( 0u );
			const float altSse = evalAstcCandidate( px3, bw, bh, 5u, 5u, 2u, kAstcBlockMode5x5Bit2, initE0,
													initE1, u.qualityIterations, altBlock );
			if ( altSse < bestSse ) {
				bestBlock = altBlock;
			}
		} else if ( bw == 8u && bh == 8u ) {
			uint4 altBlock = uint4( 0u );
			const float altSse = evalAstcCandidate( px3, bw, bh, 6u, 5u, 2u, kAstcBlockMode6x5Bit2, initE0,
													initE1, u.qualityIterations, altBlock );
			if ( altSse < bestSse ) {
				bestBlock = altBlock;
			}
		}
	} else {
		// Non-opaque block: encode all 4 RGBA channels via Khronos ASTC CEM=12 (LDR RGBA Direct).
		const float4 mu = sum4 / float( texelCount );
		float cov[16];
		for ( uint32_t k = 0u; k < 16u; ++k ) {
			cov[k] = 0.0f;
		}
		float4 bestDev = float4( 0.0f );
		float bestDistSq = 0.0f;
		for ( uint32_t i = 0u; i < texelCount; ++i ) {
			const float4 d = px4[i] - mu;
			const float dSq = dot( d, d );
			if ( dSq > bestDistSq ) {
				bestDistSq = dSq;
				bestDev = d;
			}
			const float r[4] = { d.x, d.y, d.z, d.w };
			for ( uint32_t a = 0u; a < 4u; ++a ) {
				for ( uint32_t b = 0u; b < 4u; ++b ) {
					cov[a * 4u + b] += r[a] * r[b];
				}
			}
		}
		const float4 axis = pcaPrimaryAxis4FromCov( cov, bestDev );
		float tMin = 1e9f;
		float tMax = -1e9f;
		for ( uint32_t i = 0u; i < texelCount; ++i ) {
			const float proj = dot( px4[i] - mu, axis );
			tMin = min( tMin, proj );
			tMax = max( tMax, proj );
		}
		const float4 initE0 = clamp( mu + axis * tMin, float4( 0.0f ), float4( 255.0f ) );
		const float4 initE1 = clamp( mu + axis * tMax, float4( 0.0f ), float4( 255.0f ) );

		float bestSse = evalAstcCandidateRgba( px4, bw, bh, 4u, 4u, 2u, kAstcBlockMode4x4Bit2, initE0, initE1,
											   u.qualityIterations, bestBlock );
		{
			uint4 altBlock = uint4( 0u );
			const float altSse = evalAstcCandidateRgba( px4, bw, bh, 4u, 3u, 3u, kAstcBlockMode4x3Bit3, initE0,
														initE1, u.qualityIterations, altBlock );
			if ( altSse < bestSse ) {
				bestSse = altSse;
				bestBlock = altBlock;
			}
		}
		if ( bw >= 6u && bh >= 6u ) {
			uint4 altBlock = uint4( 0u );
			const float altSse54 = evalAstcCandidateRgba( px4, bw, bh, 5u, 4u, 2u, kAstcBlockMode5x4Bit2, initE0,
														  initE1, u.qualityIterations, altBlock );
			if ( altSse54 < bestSse ) {
				bestSse = altSse54;
				bestBlock = altBlock;
			}
			const float altSse53 = evalAstcCandidateRgba( px4, bw, bh, 5u, 3u, 3u, kAstcBlockMode5x3Bit3, initE0,
														  initE1, u.qualityIterations, altBlock );
			if ( altSse53 < bestSse ) {
				bestBlock = altBlock;
			}
		}
	}

	dstBlocks[gid.y * u.blocksX + gid.x] = bestBlock;
}

// ============================================================================
// Kernel 3: Spec-Compliant BC7 Mode 6 128-Bit RGBA Block Encoder
// ============================================================================
kernel void cookEncodeBc7Mode6Blocks( device const uchar4* srcRgba [[buffer( 0 )]],
									  device uint4* dstBlocks [[buffer( 1 )]],
									  constant CookerUniformsGpu& u [[buffer( 2 )]],
									  uint2 gid [[thread_position_in_grid]] ) {
	if ( u.srcWidth == 0u || u.srcHeight == 0u || gid.x >= u.blocksX || gid.y >= u.blocksY ) {
		return;
	}
	float4 px[16];
	float4 sum = float4( 0.0f );
	const uint32_t baseX = gid.x * 4u;
	const uint32_t baseY = gid.y * 4u;
	for ( uint32_t ty = 0u; ty < 4u; ++ty ) {
		const uint32_t sy = min( baseY + ty, u.srcHeight - 1u );
		const uint32_t row = sy * u.srcWidth;
		for ( uint32_t tx = 0u; tx < 4u; ++tx ) {
			const uint32_t sx = min( baseX + tx, u.srcWidth - 1u );
			const float4 c = float4( srcRgba[row + sx] );
			px[ty * 4u + tx] = c;
			sum += c;
		}
	}

	const float4 mu = sum * ( 1.0f / 16.0f );
	float cov[16];
	for ( uint32_t k = 0u; k < 16u; ++k ) {
		cov[k] = 0.0f;
	}
	float4 bestDev = float4( 0.0f );
	float bestDistSq = 0.0f;
	for ( uint32_t i = 0u; i < 16u; ++i ) {
		const float4 d = px[i] - mu;
		const float dSq = dot( d, d );
		if ( dSq > bestDistSq ) {
			bestDistSq = dSq;
			bestDev = d;
		}
		const float r[4] = { d.x, d.y, d.z, d.w };
		for ( uint32_t a = 0u; a < 4u; ++a ) {
			for ( uint32_t b = 0u; b < 4u; ++b ) {
				cov[a * 4u + b] += r[a] * r[b];
			}
		}
	}
	const float4 axis0 = pcaPrimaryAxis4FromCov( cov, bestDev );

	float tMin = 1e9f;
	float tMax = -1e9f;
	for ( uint32_t i = 0u; i < 16u; ++i ) {
		const float proj = dot( px[i] - mu, axis0 );
		tMin = min( tMin, proj );
		tMax = max( tMax, proj );
	}
	float4 e0 = clamp( mu + axis0 * tMin, float4( 0.0f ), float4( 255.0f ) );
	float4 e1 = clamp( mu + axis0 * tMax, float4( 0.0f ), float4( 255.0f ) );

	const uint32_t passes = clamp( u.qualityIterations, 1u, 6u );
	for ( uint32_t pass = 0u; pass < passes; ++pass ) {
		const float4 dir = e1 - e0;
		const float lenSq = dot( dir, dir );
		const float invLenSq = ( lenSq > 1e-5f ) ? ( 1.0f / lenSq ) : 0.0f;
		float a00 = 0.0f, a01 = 0.0f, a11 = 0.0f;
		float4 b0 = float4( 0.0f );
		float4 b1 = float4( 0.0f );
		for ( uint32_t i = 0u; i < 16u; ++i ) {
			const float t = ( invLenSq > 0.0f ) ? saturate( dot( px[i] - e0, dir ) * invLenSq ) : 0.0f;
			const uint32_t qIdx = min( uint32_t( round( t * 15.0f ) ), 15u );
			const float wf = float( cookerBc7Weight4( qIdx ) ) * ( 1.0f / 64.0f );
			const float omw = 1.0f - wf;
			a00 += omw * omw;
			a01 += omw * wf;
			a11 += wf * wf;
			b0 += omw * px[i];
			b1 += wf * px[i];
		}
		const float det = a00 * a11 - a01 * a01;
		if ( det > 1e-4f ) {
			const float invDet = 1.0f / det;
			e0 = clamp( ( a11 * b0 - a01 * b1 ) * invDet, float4( 0.0f ), float4( 255.0f ) );
			e1 = clamp( ( a00 * b1 - a01 * b0 ) * invDet, float4( 0.0f ), float4( 255.0f ) );
		}
	}

	uint4 bestQ0 = uint4( 0u );
	uint4 bestQ1 = uint4( 0u );
	uint32_t bestP0 = 0u;
	uint32_t bestP1 = 0u;
	uint32_t bestIdx[16];
	for ( uint32_t i = 0u; i < 16u; ++i ) {
		bestIdx[i] = 0u;
	}
	float bestSse = 1e30f;

	for ( uint32_t p0 = 0u; p0 <= 1u; ++p0 ) {
		const uint4 q0 = uint4( clamp( round( ( e0 - float( p0 ) ) * 0.5f ), float4( 0.0f ), float4( 127.0f ) ) );
		const uint4 ep0 = ( q0 << uint4( 1u ) ) | uint4( p0 );
		for ( uint32_t p1 = 0u; p1 <= 1u; ++p1 ) {
			const uint4 q1 =
				uint4( clamp( round( ( e1 - float( p1 ) ) * 0.5f ), float4( 0.0f ), float4( 127.0f ) ) );
			const uint4 ep1 = ( q1 << uint4( 1u ) ) | uint4( p1 );
			const float4 f0 = float4( ep0 );
			const float4 f1 = float4( ep1 );
			const float4 dir = f1 - f0;
			const float lenSq = dot( dir, dir );
			const float invLenSq = ( lenSq > 1e-5f ) ? ( 1.0f / lenSq ) : 0.0f;

			uint32_t curIdx[16];
			float sse = 0.0f;
			for ( uint32_t i = 0u; i < 16u; ++i ) {
				const float t = ( invLenSq > 0.0f ) ? saturate( dot( px[i] - f0, dir ) * invLenSq ) : 0.0f;
				const int32_t center = int32_t( round( t * 15.0f ) );
				uint32_t chosen = uint32_t( clamp( center, 0, 15 ) );
				float minErr = 1e30f;
				const int32_t lo = max( 0, center - 1 );
				const int32_t hi = min( 15, center + 1 );
				for ( int32_t cand = lo; cand <= hi; ++cand ) {
					const uint32_t w = cookerBc7Weight4( uint32_t( cand ) );
					const uint32_t omw = 64u - w;
					const float4 dec = float4( ( ep0 * omw + ep1 * w + uint4( 32u ) ) >> uint4( 6u ) );
					const float4 diff = dec - px[i];
					const float err = dot( diff, diff );
					if ( err < minErr ) {
						minErr = err;
						chosen = uint32_t( cand );
					}
				}
				curIdx[i] = chosen;
				sse += minErr;
			}
			if ( sse < bestSse ) {
				bestSse = sse;
				bestQ0 = q0;
				bestQ1 = q1;
				bestP0 = p0;
				bestP1 = p1;
				for ( uint32_t i = 0u; i < 16u; ++i ) {
					bestIdx[i] = curIdx[i];
				}
			}
		}
	}

	if ( bestIdx[0] >= 8u ) {
		const uint4 tmpQ = bestQ0;
		bestQ0 = bestQ1;
		bestQ1 = tmpQ;
		const uint32_t tmpP = bestP0;
		bestP0 = bestP1;
		bestP1 = tmpP;
		for ( uint32_t i = 0u; i < 16u; ++i ) {
			bestIdx[i] = 15u - bestIdx[i];
		}
	}

	uint4 blk = uint4( 0u );
	packBits128( blk, 0u, 7u, kBc7Mode6PrefixBits );
	packBits128( blk, 7u, 7u, bestQ0.x );
	packBits128( blk, 14u, 7u, bestQ1.x );
	packBits128( blk, 21u, 7u, bestQ0.y );
	packBits128( blk, 28u, 7u, bestQ1.y );
	packBits128( blk, 35u, 7u, bestQ0.z );
	packBits128( blk, 42u, 7u, bestQ1.z );
	packBits128( blk, 49u, 7u, bestQ0.w );
	packBits128( blk, 56u, 7u, bestQ1.w );
	packBits128( blk, 63u, 1u, bestP0 );
	packBits128( blk, 64u, 1u, bestP1 );
	packBits128( blk, 65u, 3u, bestIdx[0] & 7u );
	for ( uint32_t i = 1u; i < 16u; ++i ) {
		packBits128( blk, 68u + ( i - 1u ) * 4u, 4u, bestIdx[i] & 15u );
	}
	dstBlocks[gid.y * u.blocksX + gid.x] = blk;
}

// ============================================================================
// Kernel 4A: GPU Neural Texture Compression (NTC) PCA + Bilinear Latent Encoder
//   - blockW == 8  -> NtcLatentTile32 (32 B / 8x8 tile  =  8.0x compression)
//   - blockW == 16 -> NtcLatentTile64 (64 B / 16x16 tile = 16.0x compression)
// ============================================================================
kernel void cookEncodeNtcLatentBlocks( device const uchar4* srcRgba [[buffer( 0 )]],
									   device uint8_t* dstTiles [[buffer( 1 )]],
									   constant CookerUniformsGpu& u [[buffer( 2 )]],
									   uint2 gid [[thread_position_in_grid]] ) {
	if ( u.srcWidth == 0u || u.srcHeight == 0u || gid.x >= u.blocksX || gid.y >= u.blocksY ) {
		return;
	}
	const bool isTile16 = ( u.blockW >= 16u ) || ( ( u.flags & kCookerUniformFlagNtcTile16 ) != 0u );
	const uint32_t tileDim = isTile16 ? 16u : 8u;
	const uint32_t texelCount = tileDim * tileDim;
	const uint32_t baseX = gid.x * tileDim;
	const uint32_t baseY = gid.y * tileDim;

	// Pass 1: exact tile mean directly from device buffer (minimal register footprint).
	float4 sum = float4( 0.0f );
	for ( uint32_t ly = 0u; ly < tileDim; ++ly ) {
		const uint32_t sy = min( baseY + ly, u.srcHeight - 1u );
		const uint32_t row = sy * u.srcWidth;
		for ( uint32_t lx = 0u; lx < tileDim; ++lx ) {
			const uint32_t sx = min( baseX + lx, u.srcWidth - 1u );
			sum += float4( srcRgba[row + sx] ) * ( 1.0f / 255.0f );
		}
	}
	const float4 mu = sum / float( texelCount );
	const uint4 muU8 = uint4( clamp( round( mu * 255.0f ), float4( 0.0f ), float4( 255.0f ) ) );
	const float4 muQ = float4( muU8 ) * ( 1.0f / 255.0f );

	// Pass 2: 4x4 centered color covariance matrix.
	float cov[16];
	for ( uint32_t k = 0u; k < 16u; ++k ) {
		cov[k] = 0.0f;
	}
	for ( uint32_t ly = 0u; ly < tileDim; ++ly ) {
		const uint32_t sy = min( baseY + ly, u.srcHeight - 1u );
		const uint32_t row = sy * u.srcWidth;
		for ( uint32_t lx = 0u; lx < tileDim; ++lx ) {
			const uint32_t sx = min( baseX + lx, u.srcWidth - 1u );
			const float4 d = float4( srcRgba[row + sx] ) * ( 1.0f / 255.0f ) - muQ;
			const float r[4] = { d.x, d.y, d.z, d.w };
			for ( uint32_t a = 0u; a < 4u; ++a ) {
				for ( uint32_t b = 0u; b < 4u; ++b ) {
					cov[a * 4u + b] += r[a] * r[b];
				}
			}
		}
	}

	float4 e0 = float4( 0.0f );
	float4 e1 = float4( 0.0f );
	pcaTopTwoAxes4FromCov( cov, e0, e1 );
	if ( u.ntcChannels < 2u ) {
		e1 = float4( 0.0f );
	}

	const int4 d0I8 = int4( clamp( round( e0 * 127.0f ), float4( -127.0f ), float4( 127.0f ) ) );
	const int4 d1I8 = int4( clamp( round( e1 * 127.0f ), float4( -127.0f ), float4( 127.0f ) ) );
	float4 e0Q = float4( d0I8 ) * ( 1.0f / 127.0f );
	float4 e1Q = float4( d1I8 ) * ( 1.0f / 127.0f );
	const float e0Len = length( e0Q );
	e0Q = ( e0Len > 1e-5f ) ? ( e0Q / e0Len ) : float4( 0.0f );
	const float e1Len = length( e1Q );
	e1Q = ( e1Len > 1e-5f ) ? ( e1Q / e1Len ) : float4( 0.0f );

	// Pass 3: project residuals onto quantized orthonormal basis.
	float proj0[256];
	float proj1[256];
	for ( uint32_t ly = 0u; ly < tileDim; ++ly ) {
		const uint32_t sy = min( baseY + ly, u.srcHeight - 1u );
		const uint32_t row = sy * u.srcWidth;
		for ( uint32_t lx = 0u; lx < tileDim; ++lx ) {
			const uint32_t sx = min( baseX + lx, u.srcWidth - 1u );
			const float4 d = float4( srcRgba[row + sx] ) * ( 1.0f / 255.0f ) - muQ;
			const float p0 = dot( d, e0Q );
			proj0[ly * tileDim + lx] = p0;
			proj1[ly * tileDim + lx] = dot( d - e0Q * p0, e1Q );
		}
	}

	const uint32_t passes = clamp( u.qualityIterations, 1u, 4u );
	const uint32_t tileIndex = gid.y * u.blocksX + gid.x;

	if ( !isTile16 ) {
		float k0[16];
		float k1[16];
		fitBilinearGrid4x4( proj0, 8u, passes, k0 );
		fitBilinearGrid4x4( proj1, 8u, passes, k1 );
		float max0 = 0.0f;
		float max1 = 0.0f;
		for ( uint32_t k = 0u; k < 16u; ++k ) {
			max0 = max( max0, abs( k0[k] ) );
			max1 = max( max1, abs( k1[k] ) );
		}
		const uint16_t s0H = cookerFloatToHalfBits( max0 );
		const uint16_t s1H = cookerFloatToHalfBits( max1 );
		const float s0Q = cookerHalfBitsToFloat( s0H );
		const float s1Q = cookerHalfBitsToFloat( s1H );
		const float invS0 = ( s0Q > 1e-6f ) ? ( 7.0f / s0Q ) : 0.0f;
		const float invS1 = ( s1Q > 1e-6f ) ? ( 7.0f / s1Q ) : 0.0f;

		device NtcLatentTile32& out = reinterpret_cast<device NtcLatentTile32*>( dstTiles )[tileIndex];
		out.meanRgba[0] = uint8_t( muU8.x );
		out.meanRgba[1] = uint8_t( muU8.y );
		out.meanRgba[2] = uint8_t( muU8.z );
		out.meanRgba[3] = uint8_t( muU8.w );
		out.dir0[0] = int8_t( d0I8.x );
		out.dir0[1] = int8_t( d0I8.y );
		out.dir0[2] = int8_t( d0I8.z );
		out.dir0[3] = int8_t( d0I8.w );
		out.dir1[0] = int8_t( d1I8.x );
		out.dir1[1] = int8_t( d1I8.y );
		out.dir1[2] = int8_t( d1I8.z );
		out.dir1[3] = int8_t( d1I8.w );
		out.scale0Half = s0H;
		out.scale1Half = s1H;
		for ( uint32_t k = 0u; k < 16u; ++k ) {
			const int32_t q0 = clamp( int32_t( round( k0[k] * invS0 ) ), -7, 7 );
			const int32_t q1 = clamp( int32_t( round( k1[k] * invS1 ) ), -7, 7 );
			out.latentPairs[k] = cookerPackNibblePair( q0, q1 );
		}
	} else {
		float k0[64];
		float k1[16];
		fitBilinearGrid8x8( proj0, 16u, passes, k0 );
		fitBilinearGrid4x4( proj1, 16u, passes, k1 );
		float max0 = 0.0f;
		float max1 = 0.0f;
		for ( uint32_t k = 0u; k < 64u; ++k ) {
			max0 = max( max0, abs( k0[k] ) );
		}
		for ( uint32_t k = 0u; k < 16u; ++k ) {
			max1 = max( max1, abs( k1[k] ) );
		}
		const uint16_t s0H = cookerFloatToHalfBits( max0 );
		const uint16_t s1H = cookerFloatToHalfBits( max1 );
		const float s0Q = cookerHalfBitsToFloat( s0H );
		const float s1Q = cookerHalfBitsToFloat( s1H );
		const float invS0 = ( s0Q > 1e-6f ) ? ( 7.0f / s0Q ) : 0.0f;
		const float invS1 = ( s1Q > 1e-6f ) ? ( 127.0f / s1Q ) : 0.0f;

		device NtcLatentTile64& out = reinterpret_cast<device NtcLatentTile64*>( dstTiles )[tileIndex];
		out.meanRgba[0] = uint8_t( muU8.x );
		out.meanRgba[1] = uint8_t( muU8.y );
		out.meanRgba[2] = uint8_t( muU8.z );
		out.meanRgba[3] = uint8_t( muU8.w );
		out.dir0[0] = int8_t( d0I8.x );
		out.dir0[1] = int8_t( d0I8.y );
		out.dir0[2] = int8_t( d0I8.z );
		out.dir0[3] = int8_t( d0I8.w );
		out.dir1[0] = int8_t( d1I8.x );
		out.dir1[1] = int8_t( d1I8.y );
		out.dir1[2] = int8_t( d1I8.z );
		out.dir1[3] = int8_t( d1I8.w );
		out.scale0Half = s0H;
		out.scale1Half = s1H;
		for ( uint32_t k = 0u; k < 32u; ++k ) {
			const int32_t qA = clamp( int32_t( round( k0[k * 2u] * invS0 ) ), -7, 7 );
			const int32_t qB = clamp( int32_t( round( k0[k * 2u + 1u] * invS0 ) ), -7, 7 );
			out.latentFine[k] = cookerPackNibblePair( qA, qB );
		}
		for ( uint32_t k = 0u; k < 16u; ++k ) {
			out.latentCoarse[k] = int8_t( clamp( int32_t( round( k1[k] * invS1 ) ), -127, 127 ) );
		}
	}
}

// ============================================================================
// Kernel 4B: GPU Neural Texture Compression (NTC) Random-Access Decoder
// ============================================================================
kernel void cookDecodeNtcLatentBlocks( device const uint8_t* srcTiles [[buffer( 0 )]],
									   device uchar4* dstRgba [[buffer( 1 )]],
									   constant CookerUniformsGpu& u [[buffer( 2 )]],
									   uint2 gid [[thread_position_in_grid]] ) {
	if ( u.srcWidth == 0u || u.srcHeight == 0u || gid.x >= u.srcWidth || gid.y >= u.srcHeight ) {
		return;
	}
	const bool isTile16 = ( u.blockW >= 16u ) || ( ( u.flags & kCookerUniformFlagNtcTile16 ) != 0u );
	const uint32_t tileDim = isTile16 ? 16u : 8u;
	const uint32_t bx = gid.x / tileDim;
	const uint32_t by = gid.y / tileDim;
	const uint32_t lx = gid.x - bx * tileDim;
	const uint32_t ly = gid.y - by * tileDim;
	const uint32_t tileIndex = by * u.blocksX + bx;

	float4 color = float4( 0.0f );
	if ( !isTile16 ) {
		device const NtcLatentTile32& t = reinterpret_cast<device const NtcLatentTile32*>( srcTiles )[tileIndex];
		const float4 mu = float4( float( t.meanRgba[0] ), float( t.meanRgba[1] ), float( t.meanRgba[2] ),
								  float( t.meanRgba[3] ) ) *
						  ( 1.0f / 255.0f );
		float4 e0 = float4( float( t.dir0[0] ), float( t.dir0[1] ), float( t.dir0[2] ), float( t.dir0[3] ) ) *
					( 1.0f / 127.0f );
		float4 e1 = float4( float( t.dir1[0] ), float( t.dir1[1] ), float( t.dir1[2] ), float( t.dir1[3] ) ) *
					( 1.0f / 127.0f );
		const float l0 = length( e0 );
		e0 = ( l0 > 1e-5f ) ? ( e0 / l0 ) : float4( 0.0f );
		const float l1 = length( e1 );
		e1 = ( l1 > 1e-5f ) ? ( e1 / l1 ) : float4( 0.0f );
		const float s0 = cookerHalfBitsToFloat( t.scale0Half );
		const float s1 = cookerHalfBitsToFloat( t.scale1Half );

		const float fu = float( lx ) * ( 3.0f / 7.0f );
		const float fv = float( ly ) * ( 3.0f / 7.0f );
		const uint32_t ix = min( uint32_t( floor( fu ) ), 2u );
		const uint32_t iy = min( uint32_t( floor( fv ) ), 2u );
		const float fx = fu - float( ix );
		const float fy = fv - float( iy );
		const float2 q00 = cookerUnpackNibblePair( t.latentPairs[iy * 4u + ix], 1.0f / 7.0f );
		const float2 q10 = cookerUnpackNibblePair( t.latentPairs[iy * 4u + ix + 1u], 1.0f / 7.0f );
		const float2 q01 = cookerUnpackNibblePair( t.latentPairs[( iy + 1u ) * 4u + ix], 1.0f / 7.0f );
		const float2 q11 = cookerUnpackNibblePair( t.latentPairs[( iy + 1u ) * 4u + ix + 1u], 1.0f / 7.0f );
		const float2 z = mix( mix( q00, q10, fx ), mix( q01, q11, fx ), fy );
		color = saturate( mu + e0 * ( s0 * z.x ) + e1 * ( s1 * z.y ) );
	} else {
		device const NtcLatentTile64& t = reinterpret_cast<device const NtcLatentTile64*>( srcTiles )[tileIndex];
		const float4 mu = float4( float( t.meanRgba[0] ), float( t.meanRgba[1] ), float( t.meanRgba[2] ),
								  float( t.meanRgba[3] ) ) *
						  ( 1.0f / 255.0f );
		float4 e0 = float4( float( t.dir0[0] ), float( t.dir0[1] ), float( t.dir0[2] ), float( t.dir0[3] ) ) *
					( 1.0f / 127.0f );
		float4 e1 = float4( float( t.dir1[0] ), float( t.dir1[1] ), float( t.dir1[2] ), float( t.dir1[3] ) ) *
					( 1.0f / 127.0f );
		const float l0 = length( e0 );
		e0 = ( l0 > 1e-5f ) ? ( e0 / l0 ) : float4( 0.0f );
		const float l1 = length( e1 );
		e1 = ( l1 > 1e-5f ) ? ( e1 / l1 ) : float4( 0.0f );
		const float s0 = cookerHalfBitsToFloat( t.scale0Half );
		const float s1 = cookerHalfBitsToFloat( t.scale1Half );

		const float fu0 = float( lx ) * ( 7.0f / 15.0f );
		const float fv0 = float( ly ) * ( 7.0f / 15.0f );
		const uint32_t ix0 = min( uint32_t( floor( fu0 ) ), 6u );
		const uint32_t iy0 = min( uint32_t( floor( fv0 ) ), 6u );
		const float fx0 = fu0 - float( ix0 );
		const float fy0 = fv0 - float( iy0 );
		const float z0 =
			mix( mix( ntcLoadFine64( t, ix0, iy0 ), ntcLoadFine64( t, ix0 + 1u, iy0 ), fx0 ),
				 mix( ntcLoadFine64( t, ix0, iy0 + 1u ), ntcLoadFine64( t, ix0 + 1u, iy0 + 1u ), fx0 ), fy0 );

		const float fu1 = float( lx ) * ( 3.0f / 15.0f );
		const float fv1 = float( ly ) * ( 3.0f / 15.0f );
		const uint32_t ix1 = min( uint32_t( floor( fu1 ) ), 2u );
		const uint32_t iy1 = min( uint32_t( floor( fv1 ) ), 2u );
		const float fx1 = fu1 - float( ix1 );
		const float fy1 = fv1 - float( iy1 );
		const float c00 = float( t.latentCoarse[iy1 * 4u + ix1] ) * ( 1.0f / 127.0f );
		const float c10 = float( t.latentCoarse[iy1 * 4u + ix1 + 1u] ) * ( 1.0f / 127.0f );
		const float c01 = float( t.latentCoarse[( iy1 + 1u ) * 4u + ix1] ) * ( 1.0f / 127.0f );
		const float c11 = float( t.latentCoarse[( iy1 + 1u ) * 4u + ix1 + 1u] ) * ( 1.0f / 127.0f );
		const float z1 = mix( mix( c00, c10, fx1 ), mix( c01, c11, fx1 ), fy1 );
		color = saturate( mu + e0 * ( s0 * z0 ) + e1 * ( s1 * z1 ) );
	}
	const uint4 q = uint4( clamp( round( color * 255.0f ), float4( 0.0f ), float4( 255.0f ) ) );
	dstRgba[gid.y * u.srcWidth + gid.x] = uchar4( q );
}

// ============================================================================
// Kernel 5: Hardware ASTC / BC7 Texture Unit Readback Verification Kernel
// ============================================================================
kernel void cookSampleHardwareTextureToRgba8( texture2d<float, access::read> srcTex [[texture( 0 )]],
											  device uchar4* dstRgba [[buffer( 0 )]],
											  constant CookerUniformsGpu& u [[buffer( 1 )]],
											  uint2 gid [[thread_position_in_grid]] ) {
	if ( u.srcWidth == 0u || u.srcHeight == 0u || gid.x >= u.srcWidth || gid.y >= u.srcHeight ) {
		return;
	}
	const float4 c = saturate( srcTex.read( gid ) );
	const uint4 q = uint4( clamp( round( c * 255.0f ), float4( 0.0f ), float4( 255.0f ) ) );
	dstRgba[gid.y * u.srcWidth + gid.x] = uchar4( q );
}
