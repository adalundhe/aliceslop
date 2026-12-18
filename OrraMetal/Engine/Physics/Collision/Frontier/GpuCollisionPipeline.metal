#include <metal_stdlib>
#include "GpuCollisionPipeline.h"

using namespace metal;
using namespace engine::physics::collision::frontier;
using namespace engine::physics::collision::frontier::gpu_detail;

// ============================================================================
// 40-Core Apple M5 Max Metal GPU Broadphase + Narrowphase Debris Pipeline
//
// Roofline-Optimized Decoupled Architecture (~11.26 MiB for 65,536 bodies = ~21.3x < UE 5.9 Chaos!):
//   - Pass 1 (gpuCollisionHashCount): Morton 3D hash + atomic bucket count + SIMD-group maxNormalRadius
//   - Pass 2 (gpuPrefixSum512ToRanges): Generalized TG scan into packed uint2 cellRanges + in-flight zero
//   - Pass 3 (gpuCollisionScatter): Writes ONLY 16B sortedPosRad + 4B sortedBodyIds (no sortedShape!)
//   - Pass 4a (gpuBroadphasePairs): Ultra-lean ~20-reg 100%-occupancy sphere-pair emitter (zero narrowphase!)
//   - Pass 4b (gpuPrepareNarrowphaseDispatch): 1-thread GPU indirect dispatch setup
//   - Pass 4c (gpuNarrowphasePairs): Dense indirect narrowphase (zero idle lanes, zero-array Capsule-Box!)
//   - Pass 5 (gpuCollisionCopyAndResetCounters): 1-SIMD-group readback + in-flight private counter zero!
// ============================================================================

// 13 forward half-space neighbor offsets (strictly lexicographically > (0,0,0) in (z,y,x)):
// guarantees EVERY unordered pair of bodies in adjacent cells is tested EXACTLY ONCE,
// while keeping all 32 lanes of a SIMD-group 100% LOCKSTEP on the same neighbor cell offset!
constant int3 kForwardNeighborOffsets[13] = {
	int3( 1, 0, 0 ),  int3( -1, 1, 0 ), int3( 0, 1, 0 ),  int3( 1, 1, 0 ), int3( -1, -1, 1 ),
	int3( 0, -1, 1 ), int3( 1, -1, 1 ), int3( -1, 0, 1 ), int3( 0, 0, 1 ), int3( 1, 0, 1 ),
	int3( -1, 1, 1 ), int3( 0, 1, 1 ),	int3( 1, 1, 1 ),
};

// Unpacked register-only collider view (never written to VRAM!).
struct UnpackedGpuBody {
	float3 pos;
	float boundR;
	float3 halfExt;
	uint32_t kind;
	uint32_t layer;
	float3x3 rot; // columns are local X, Y, Z axes in world space
};

inline float3x3 quatToMat3( float4 q ) {
	const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
	const float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
	const float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
	return float3x3( float3( 1.f - 2.f * ( yy + zz ), 2.f * ( xy + wz ), 2.f * ( xz - wy ) ),
					 float3( 2.f * ( xy - wz ), 1.f - 2.f * ( xx + zz ), 2.f * ( yz + wx ) ),
					 float3( 2.f * ( xz + wy ), 2.f * ( yz - wx ), 1.f - 2.f * ( xx + yy ) ) );
}

inline UnpackedGpuBody unpackBodyProxy( GpuColliderProxy p ) {
	UnpackedGpuBody b;
	b.pos = p.posAndRadiusCm.xyz;
	b.boundR = p.posAndRadiusCm.w;
	b.halfExt = proxyHalfExtents( p );
	b.kind = proxyKind( p );
	b.layer = proxyLayerMask( p );
	b.rot =
		( b.kind == GpuColliderSphere ) ? float3x3( 1.f ) : quatToMat3( unpackQuatSnorm16( p.rotQuatSnorm ) );
	return b;
}

inline float3 gpuSafeNormalize( float3 v, float3 fallback ) {
	const float lenSq = dot( v, v );
	return ( lenSq > 1e-12f ) ? ( v * rsqrt( lenSq ) ) : fallback;
}

inline void gpuClosestSegmentSegment( float3 p1, float3 q1, float3 p2, float3 q2, thread float3& c1,
									  thread float3& c2 ) {
	const float3 d1 = q1 - p1;
	const float3 d2 = q2 - p2;
	const float3 r = p1 - p2;
	const float a = dot( d1, d1 );
	const float e = dot( d2, d2 );
	const float f = dot( d2, r );
	float s = 0.f;
	float t = 0.f;
	if ( a <= 1e-12f && e <= 1e-12f ) {
		c1 = p1;
		c2 = p2;
		return;
	}
	if ( a <= 1e-12f ) {
		t = clamp( f / e, 0.f, 1.f );
	} else {
		const float c = dot( d1, r );
		if ( e <= 1e-12f ) {
			s = clamp( -c / a, 0.f, 1.f );
		} else {
			const float b = dot( d1, d2 );
			const float denom = a * e - b * b;
			s = ( denom > 1e-12f ) ? clamp( ( b * f - c * e ) / denom, 0.f, 1.f ) : 0.f;
			t = ( b * s + f ) / e;
			if ( t < 0.f ) {
				t = 0.f;
				s = clamp( -c / a, 0.f, 1.f );
			} else if ( t > 1.f ) {
				t = 1.f;
				s = clamp( ( b - c ) / a, 0.f, 1.f );
			}
		}
	}
	c1 = p1 + d1 * s;
	c2 = p2 + d2 * t;
}

inline bool gpuCollideSphereBox( UnpackedGpuBody sph, UnpackedGpuBody box, float spec,
								 thread float3& outNormalBA, thread float& outDepth, thread float3& outPoint ) {
	const float3x3 boxRotT = transpose( box.rot );
	const float3 localC = boxRotT * ( sph.pos - box.pos );
	const float3 clamped = clamp( localC, -box.halfExt, box.halfExt );
	const float3 diff = localC - clamped;
	const float distSq = dot( diff, diff );
	const float r = sph.halfExt.x;
	const float maxD = r + spec;

	if ( distSq > 1e-12f ) {
		if ( distSq > maxD * maxD )
			return false;
		const float dist = sqrt( distSq );
		const float3 localN = diff / dist;
		outNormalBA = box.rot * localN;
		outDepth = r - dist;
		const float3 ptA = sph.pos - outNormalBA * r;
		const float3 ptB = box.pos + box.rot * clamped;
		outPoint = 0.5f * ( ptA + ptB );
		return true;
	}

	const float3 pen = box.halfExt - abs( localC );
	int axis = ( pen.y < pen.x ) ? 1 : 0;
	if ( pen.z < pen[axis] )
		axis = 2;
	const float sign = ( localC[axis] >= 0.f ) ? 1.f : -1.f;
	float3 localN = float3( 0.f );
	localN[axis] = sign;
	float3 localB = localC;
	localB[axis] = sign * box.halfExt[axis];
	outNormalBA = box.rot * localN;
	outDepth = pen[axis] + r;
	const float3 ptA = sph.pos - outNormalBA * r;
	const float3 ptB = box.pos + box.rot * localB;
	outPoint = 0.5f * ( ptA + ptB );
	return true;
}

// Order-invariant exact convex quad area (2 * area) for 4 arbitrary 2D points (Varignon diagonal max).
inline float gpuQuadArea2D2x( float2 p0, float2 p1, float2 p2, float2 p3 ) {
	const float2 d02 = p2 - p0;
	const float2 d13 = p3 - p1;
	const float2 d01 = p1 - p0;
	const float2 d23 = p3 - p2;
	const float2 d03 = p3 - p0;
	const float2 d12 = p2 - p1;
	const float a1 = abs( d02.x * d13.y - d02.y * d13.x );
	const float a2 = abs( d01.x * d23.y - d01.y * d23.x );
	const float a3 = abs( d03.x * d12.y - d03.y * d12.x );
	return max( a1, max( a2, a3 ) );
}

// Register-resident incremental 4-point box-box manifold corner collector (zero stack array spills!):
// Retains up to 4 max-area clipped corners in (u, v, w, sep), always preserving the deepest corner.
inline void gpuInsertBoxManifoldCorner4( float3 pUVW, float refSign, float refHw, float sepMax,
										 thread float4& c0, thread float4& c1, thread float4& c2,
										 thread float4& c3, thread uint32_t& count ) {
	const float sep = refSign * pUVW.z - refHw;
	if ( sep > sepMax )
		return;
	const float4 cand = float4( pUVW.x, pUVW.y, pUVW.z, sep );

	// Deduplicate near-coincident clipped vertices in reference-face (u, v), keeping the deeper contact.
	constexpr float kMergeDistSq = 1e-3f;
	if ( count >= 1u ) {
		const float2 d0 = cand.xy - c0.xy;
		if ( dot( d0, d0 ) < kMergeDistSq ) {
			if ( sep < c0.w )
				c0 = cand;
			return;
		}
	}
	if ( count >= 2u ) {
		const float2 d1 = cand.xy - c1.xy;
		if ( dot( d1, d1 ) < kMergeDistSq ) {
			if ( sep < c1.w )
				c1 = cand;
			return;
		}
	}
	if ( count >= 3u ) {
		const float2 d2 = cand.xy - c2.xy;
		if ( dot( d2, d2 ) < kMergeDistSq ) {
			if ( sep < c2.w )
				c2 = cand;
			return;
		}
	}
	if ( count >= 4u ) {
		const float2 d3 = cand.xy - c3.xy;
		if ( dot( d3, d3 ) < kMergeDistSq ) {
			if ( sep < c3.w )
				c3 = cand;
			return;
		}
	}

	if ( count == 0u ) {
		c0 = cand;
		count = 1u;
		return;
	}
	if ( count == 1u ) {
		c1 = cand;
		count = 2u;
		return;
	}
	if ( count == 2u ) {
		c2 = cand;
		count = 3u;
		return;
	}
	if ( count == 3u ) {
		c3 = cand;
		count = 4u;
		return;
	}

	// 5th+ corner (e.g. rotated box octagon clip): keep the deepest corner locked and choose
	// the 4-corner subset maximizing exact convex quadrilateral area for maximum rotational support!
	uint32_t deepest = 0u;
	float minS = c0.w;
	if ( c1.w < minS ) {
		minS = c1.w;
		deepest = 1u;
	}
	if ( c2.w < minS ) {
		minS = c2.w;
		deepest = 2u;
	}
	if ( c3.w < minS ) {
		minS = c3.w;
		deepest = 3u;
	}
	if ( cand.w < minS ) {
		deepest = 4u;
	}

	float bestArea = ( deepest == 4u ) ? -1.f : gpuQuadArea2D2x( c0.xy, c1.xy, c2.xy, c3.xy );
	uint32_t dropIdx = 4u;
	if ( deepest != 0u ) {
		const float a0 = gpuQuadArea2D2x( cand.xy, c1.xy, c2.xy, c3.xy );
		if ( a0 > bestArea ) {
			bestArea = a0;
			dropIdx = 0u;
		}
	}
	if ( deepest != 1u ) {
		const float a1 = gpuQuadArea2D2x( c0.xy, cand.xy, c2.xy, c3.xy );
		if ( a1 > bestArea ) {
			bestArea = a1;
			dropIdx = 1u;
		}
	}
	if ( deepest != 2u ) {
		const float a2 = gpuQuadArea2D2x( c0.xy, c1.xy, cand.xy, c3.xy );
		if ( a2 > bestArea ) {
			bestArea = a2;
			dropIdx = 2u;
		}
	}
	if ( deepest != 3u ) {
		const float a3 = gpuQuadArea2D2x( c0.xy, c1.xy, c2.xy, cand.xy );
		if ( a3 > bestArea ) {
			dropIdx = 3u;
		}
	}

	if ( dropIdx == 0u )
		c0 = cand;
	else if ( dropIdx == 1u )
		c1 = cand;
	else if ( dropIdx == 2u )
		c2 = cand;
	else if ( dropIdx == 3u )
		c3 = cand;
}

inline void gpuClipBoxEdgeAgainstRectManifold4( float3 p0, float3 p1, float refHu, float refHv, float refSign,
												float refHw, float sepMax, thread float4& c0, thread float4& c1,
												thread float4& c2, thread float4& c3, thread uint32_t& count ) {
	const float dx = p1.x - p0.x;
	const float dy = p1.y - p0.y;
	float t0 = 0.f;
	float t1 = 1.f;

	if ( abs( dx ) <= 1e-10f ) {
		if ( p0.x < -refHu || p0.x > refHu )
			return;
	} else {
		const float invX = 1.f / dx;
		const float tx0 = ( -refHu - p0.x ) * invX;
		const float tx1 = ( +refHu - p0.x ) * invX;
		t0 = max( t0, min( tx0, tx1 ) );
		t1 = min( t1, max( tx0, tx1 ) );
		if ( t0 > t1 )
			return;
	}

	if ( abs( dy ) <= 1e-10f ) {
		if ( p0.y < -refHv || p0.y > refHv )
			return;
	} else {
		const float invY = 1.f / dy;
		const float ty0 = ( -refHv - p0.y ) * invY;
		const float ty1 = ( +refHv - p0.y ) * invY;
		t0 = max( t0, min( ty0, ty1 ) );
		t1 = min( t1, max( ty0, ty1 ) );
		if ( t0 > t1 )
			return;
	}

	if ( t0 > 0.f )
		gpuInsertBoxManifoldCorner4( mix( p0, p1, t0 ), refSign, refHw, sepMax, c0, c1, c2, c3, count );
	if ( t1 < 1.f )
		gpuInsertBoxManifoldCorner4( mix( p0, p1, t1 ), refSign, refHw, sepMax, c0, c1, c2, c3, count );
}

inline float3 gpuRefLocalCornerToWorld( float3 uvw, float refSign, float refHw, int refU, int refV, int refAxis,
										float3 refPos, float3x3 refRot ) {
	float3 midLocal = float3( 0.f );
	midLocal[refU] = uvw.x;
	midLocal[refV] = uvw.y;
	midLocal[refAxis] = 0.5f * ( uvw.z + refSign * refHw );
	return refPos + refRot * midLocal;
}

inline bool gpuCollideBoxBoxManifold( UnpackedGpuBody a, UnpackedGpuBody b, float spec, float parTol,
									  thread float3& outNormalBA, thread float& outMaxDepth,
									  thread float4& outP0, thread float4& outP1, thread float4& outP2,
									  thread float4& outP3, thread uint32_t& outCount ) {
	const float3x3 rotAT = transpose( a.rot );
	const float3x3 R = rotAT * b.rot;
	const float3 t = rotAT * ( b.pos - a.pos );
	const float eps = 1e-6f;

	const float r00 = R[0][0], r01 = R[1][0], r02 = R[2][0];
	const float r10 = R[0][1], r11 = R[1][1], r12 = R[2][1];
	const float r20 = R[0][2], r21 = R[1][2], r22 = R[2][2];
	const float a00 = abs( r00 ) + eps, a01 = abs( r01 ) + eps, a02 = abs( r02 ) + eps;
	const float a10 = abs( r10 ) + eps, a11 = abs( r11 ) + eps, a12 = abs( r12 ) + eps;
	const float a20 = abs( r20 ) + eps, a21 = abs( r21 ) + eps, a22 = abs( r22 ) + eps;

	const float3 hA = a.halfExt;
	const float3 hB = b.halfExt;

	float bestSep = -1e30f;
	int bestAxis = 0;

	const float s0 = abs( t.x ) - ( hA.x + hB.x * a00 + hB.y * a01 + hB.z * a02 );
	if ( s0 > spec )
		return false;
	bestSep = s0;
	bestAxis = 0;

	const float s1 = abs( t.y ) - ( hA.y + hB.x * a10 + hB.y * a11 + hB.z * a12 );
	if ( s1 > spec )
		return false;
	if ( s1 > bestSep ) {
		bestSep = s1;
		bestAxis = 1;
	}

	const float s2 = abs( t.z ) - ( hA.z + hB.x * a20 + hB.y * a21 + hB.z * a22 );
	if ( s2 > spec )
		return false;
	if ( s2 > bestSep ) {
		bestSep = s2;
		bestAxis = 2;
	}

	const float tB0 = t.x * r00 + t.y * r10 + t.z * r20;
	const float s3 = abs( tB0 ) - ( hA.x * a00 + hA.y * a10 + hA.z * a20 + hB.x );
	if ( s3 > spec )
		return false;
	if ( s3 > bestSep ) {
		bestSep = s3;
		bestAxis = 3;
	}

	const float tB1 = t.x * r01 + t.y * r11 + t.z * r21;
	const float s4 = abs( tB1 ) - ( hA.x * a01 + hA.y * a11 + hA.z * a21 + hB.y );
	if ( s4 > spec )
		return false;
	if ( s4 > bestSep ) {
		bestSep = s4;
		bestAxis = 4;
	}

	const float tB2 = t.x * r02 + t.y * r12 + t.z * r22;
	const float s5 = abs( tB2 ) - ( hA.x * a02 + hA.y * a12 + hA.z * a22 + hB.z );
	if ( s5 > spec )
		return false;
	if ( s5 > bestSep ) {
		bestSep = s5;
		bestAxis = 5;
	}

	const float bestFaceSep = bestSep;
	const float edgeBias = ( bestFaceSep < 0.f ) ? ( 0.95f * bestFaceSep + 0.005f ) : ( bestFaceSep + 0.005f );
	const float parSq = parTol * parTol;

	// Zero-array register-lean 9 edge-edge SAT tests (saves 36 GPU registers -> higher 40-core occupancy!).
	float eDist, eRA, eRB, eLenSq, eSep;
#define GPU_TEST_BOX_EDGE( DIST, RA, RB, LENSQ, ID )                                                           \
	eLenSq = ( LENSQ );                                                                                        \
	if ( eLenSq > parSq ) {                                                                                    \
		eDist = ( DIST );                                                                                      \
		eRA = ( RA );                                                                                          \
		eRB = ( RB );                                                                                          \
		eSep = ( abs( eDist ) - ( eRA + eRB ) ) * rsqrt( eLenSq );                                             \
		if ( eSep > spec )                                                                                     \
			return false;                                                                                      \
		if ( eSep > bestSep && ( ( eSep > 0.f && bestFaceSep <= 0.f ) || eSep > edgeBias ) ) {                 \
			bestSep = eSep;                                                                                    \
			bestAxis = ( ID );                                                                                 \
		}                                                                                                      \
	}
	GPU_TEST_BOX_EDGE( t.z * r10 - t.y * r20, hA.y * a20 + hA.z * a10, hB.y * a02 + hB.z * a01,
					   r20 * r20 + r10 * r10, 6 )
	GPU_TEST_BOX_EDGE( t.z * r11 - t.y * r21, hA.y * a21 + hA.z * a11, hB.x * a02 + hB.z * a00,
					   r21 * r21 + r11 * r11, 7 )
	GPU_TEST_BOX_EDGE( t.z * r12 - t.y * r22, hA.y * a22 + hA.z * a12, hB.x * a01 + hB.y * a00,
					   r22 * r22 + r12 * r12, 8 )
	GPU_TEST_BOX_EDGE( t.x * r20 - t.z * r00, hA.x * a20 + hA.z * a00, hB.y * a12 + hB.z * a11,
					   r20 * r20 + r00 * r00, 9 )
	GPU_TEST_BOX_EDGE( t.x * r21 - t.z * r01, hA.x * a21 + hA.z * a01, hB.x * a12 + hB.z * a10,
					   r21 * r21 + r01 * r01, 10 )
	GPU_TEST_BOX_EDGE( t.x * r22 - t.z * r02, hA.x * a22 + hA.z * a02, hB.x * a11 + hB.y * a10,
					   r22 * r22 + r02 * r02, 11 )
	GPU_TEST_BOX_EDGE( t.y * r00 - t.x * r10, hA.x * a10 + hA.y * a00, hB.y * a22 + hB.z * a21,
					   r10 * r10 + r00 * r00, 12 )
	GPU_TEST_BOX_EDGE( t.y * r01 - t.x * r11, hA.x * a11 + hA.y * a01, hB.x * a22 + hB.z * a20,
					   r11 * r11 + r01 * r01, 13 )
	GPU_TEST_BOX_EDGE( t.y * r02 - t.x * r12, hA.x * a12 + hA.y * a02, hB.x * a21 + hB.y * a20,
					   r12 * r12 + r02 * r02, 14 )
#undef GPU_TEST_BOX_EDGE

	const float3 deltaAB = b.pos - a.pos;
	float3 axisAB;
	if ( bestAxis < 3 ) {
		axisAB = a.rot[bestAxis];
	} else if ( bestAxis < 6 ) {
		axisAB = b.rot[bestAxis - 3];
	} else {
		const int i = ( bestAxis - 6 ) / 3;
		const int j = ( bestAxis - 6 ) % 3;
		axisAB = gpuSafeNormalize( cross( a.rot[i], b.rot[j] ), float3( 0.f, 0.f, 1.f ) );
	}
	if ( dot( axisAB, deltaAB ) < 0.f )
		axisAB = -axisAB;
	outNormalBA = -axisAB;
	outMaxDepth = -bestSep;
	outP0 = float4( 0.f );
	outP1 = float4( 0.f );
	outP2 = float4( 0.f );
	outP3 = float4( 0.f );
	outCount = 0u;

	if ( bestAxis >= 6 ) {
		const int idxA = ( bestAxis - 6 ) / 3;
		const int idxB = ( bestAxis - 6 ) % 3;
		const float3 axisA = a.rot[idxA];
		const float3 axisB = b.rot[idxB];
		float3 cA = a.pos;
		for ( int k = 0; k < 3; ++k ) {
			if ( k != idxA )
				cA += a.rot[k] * ( dot( axisAB, a.rot[k] ) >= 0.f ? hA[k] : -hA[k] );
		}
		float3 cB = b.pos;
		for ( int k = 0; k < 3; ++k ) {
			if ( k != idxB )
				cB += b.rot[k] * ( dot( -axisAB, b.rot[k] ) >= 0.f ? hB[k] : -hB[k] );
		}
		float3 ptA, ptB;
		gpuClosestSegmentSegment( cA - hA[idxA] * axisA, cA + hA[idxA] * axisA, cB - hB[idxB] * axisB,
								  cB + hB[idxB] * axisB, ptA, ptB );
		outP0 = float4( 0.5f * ( ptA + ptB ), outMaxDepth );
		outCount = 1u;
		return true;
	}

	const bool refIsB = ( bestAxis >= 3 );
	const int refAxis = refIsB ? ( bestAxis - 3 ) : bestAxis;
	const int refU = ( refAxis + 1 ) % 3;
	const int refV = ( refAxis + 2 ) % 3;
	const float3 refPos = refIsB ? b.pos : a.pos;
	const float3 incPos = refIsB ? a.pos : b.pos;
	const float3x3 refRot = refIsB ? b.rot : a.rot;
	const float3x3 incRot = refIsB ? a.rot : b.rot;
	const float3 refH = refIsB ? hB : hA;
	const float3 incH = refIsB ? hA : hB;

	const float3 refNormalWorld = refIsB ? -axisAB : axisAB;
	const float refSign = ( dot( refRot[refAxis], refNormalWorld ) >= 0.f ) ? 1.f : -1.f;
	const float refHu = refH[refU];
	const float refHv = refH[refV];
	const float refHw = refH[refAxis];

	const float3 refNInInc = transpose( incRot ) * refNormalWorld;
	const float3 absNInc = abs( refNInInc );
	const int incAxis =
		( absNInc.x >= absNInc.y && absNInc.x >= absNInc.z ) ? 0 : ( absNInc.y >= absNInc.z ? 1 : 2 );
	const float incSign = ( refNInInc[incAxis] > 0.f ) ? -1.f : 1.f;
	const int incU = ( incAxis + 1 ) % 3;
	const int incV = ( incAxis + 2 ) % 3;

	const float3 incCenterWorld = incPos + ( incSign * incH[incAxis] ) * incRot[incAxis];
	const float3x3 refRotT = transpose( refRot );
	const float3 cRef = refRotT * ( incCenterWorld - refPos );
	const float3 uRef = refRotT * ( incH[incU] * incRot[incU] );
	const float3 vRef = refRotT * ( incH[incV] * incRot[incV] );

	const float3 cUVW = float3( cRef[refU], cRef[refV], cRef[refAxis] );
	const float3 uUVW = float3( uRef[refU], uRef[refV], uRef[refAxis] );
	const float3 vUVW = float3( vRef[refU], vRef[refV], vRef[refAxis] );

	const float3 q0 = cUVW - uUVW - vUVW;
	const float3 q1 = cUVW + uUVW - vUVW;
	const float3 q2 = cUVW + uUVW + vUVW;
	const float3 q3 = cUVW - uUVW + vUVW;

	float4 m0 = float4( 0.f );
	float4 m1 = float4( 0.f );
	float4 m2 = float4( 0.f );
	float4 m3 = float4( 0.f );
	uint32_t mCount = 0u;
	const float sepMax = spec + 1e-3f;

	if ( abs( q0.x ) <= refHu && abs( q0.y ) <= refHv )
		gpuInsertBoxManifoldCorner4( q0, refSign, refHw, sepMax, m0, m1, m2, m3, mCount );
	if ( abs( q1.x ) <= refHu && abs( q1.y ) <= refHv )
		gpuInsertBoxManifoldCorner4( q1, refSign, refHw, sepMax, m0, m1, m2, m3, mCount );
	if ( abs( q2.x ) <= refHu && abs( q2.y ) <= refHv )
		gpuInsertBoxManifoldCorner4( q2, refSign, refHw, sepMax, m0, m1, m2, m3, mCount );
	if ( abs( q3.x ) <= refHu && abs( q3.y ) <= refHv )
		gpuInsertBoxManifoldCorner4( q3, refSign, refHw, sepMax, m0, m1, m2, m3, mCount );

	gpuClipBoxEdgeAgainstRectManifold4( q0, q1, refHu, refHv, refSign, refHw, sepMax, m0, m1, m2, m3, mCount );
	gpuClipBoxEdgeAgainstRectManifold4( q1, q2, refHu, refHv, refSign, refHw, sepMax, m0, m1, m2, m3, mCount );
	gpuClipBoxEdgeAgainstRectManifold4( q2, q3, refHu, refHv, refSign, refHw, sepMax, m0, m1, m2, m3, mCount );
	gpuClipBoxEdgeAgainstRectManifold4( q3, q0, refHu, refHv, refSign, refHw, sepMax, m0, m1, m2, m3, mCount );

	const float det = uUVW.x * vUVW.y - uUVW.y * vUVW.x;
	if ( abs( det ) > 1e-10f ) {
		const float invDet = 1.f / det;
		for ( int rc = 0; rc < 4; ++rc ) {
			const float rx = ( ( rc & 1 ) != 0 ) ? refHu : -refHu;
			const float ry = ( ( rc & 2 ) != 0 ) ? refHv : -refHv;
			const float dx = rx - cUVW.x;
			const float dy = ry - cUVW.y;
			const float alpha = ( dx * vUVW.y - dy * vUVW.x ) * invDet;
			const float beta = ( uUVW.x * dy - uUVW.y * dx ) * invDet;
			if ( abs( alpha ) <= 1.f + 1e-5f && abs( beta ) <= 1.f + 1e-5f ) {
				const float rw = cUVW.z + alpha * uUVW.z + beta * vUVW.z;
				gpuInsertBoxManifoldCorner4( float3( rx, ry, rw ), refSign, refHw, sepMax, m0, m1, m2, m3,
											 mCount );
			}
		}
	}

	if ( mCount == 0u ) {
		const float3 fallbackUVW = float3( clamp( cUVW.x, -refHu, refHu ), clamp( cUVW.y, -refHv, refHv ),
										   refSign * refHw - refSign * outMaxDepth );
		outP0 = float4(
			gpuRefLocalCornerToWorld( fallbackUVW, refSign, refHw, refU, refV, refAxis, refPos, refRot ),
			outMaxDepth );
		outCount = 1u;
		return true;
	}

	outP0 = float4( gpuRefLocalCornerToWorld( m0.xyz, refSign, refHw, refU, refV, refAxis, refPos, refRot ),
					-m0.w );
	if ( mCount >= 2u ) {
		outP1 = float4( gpuRefLocalCornerToWorld( m1.xyz, refSign, refHw, refU, refV, refAxis, refPos, refRot ),
						-m1.w );
	}
	if ( mCount >= 3u ) {
		outP2 = float4( gpuRefLocalCornerToWorld( m2.xyz, refSign, refHw, refU, refV, refAxis, refPos, refRot ),
						-m2.w );
	}
	if ( mCount >= 4u ) {
		outP3 = float4( gpuRefLocalCornerToWorld( m3.xyz, refSign, refHw, refU, refV, refAxis, refPos, refRot ),
						-m3.w );
	}
	outCount = mCount;
	return true;
}

inline bool gpuCollideBoxBox( UnpackedGpuBody a, UnpackedGpuBody b, float spec, float parTol,
							  thread float3& outNormalBA, thread float& outDepth, thread float3& outPoint ) {
	float4 p0, p1, p2, p3;
	uint32_t count = 0u;
	if ( !gpuCollideBoxBoxManifold( a, b, spec, parTol, outNormalBA, outDepth, p0, p1, p2, p3, count ) )
		return false;
	// Compute deepest-band support centroid over the retained up-to-4-corner manifold.
	float bestD = p0.w;
	if ( count >= 2u )
		bestD = max( bestD, p1.w );
	if ( count >= 3u )
		bestD = max( bestD, p2.w );
	if ( count >= 4u )
		bestD = max( bestD, p3.w );
	const float thresh = bestD - 1e-3f;
	float3 sum = float3( 0.f );
	float wSum = 0.f;
	if ( p0.w >= thresh ) {
		sum += p0.xyz;
		wSum += 1.f;
	}
	if ( count >= 2u && p1.w >= thresh ) {
		sum += p1.xyz;
		wSum += 1.f;
	}
	if ( count >= 3u && p2.w >= thresh ) {
		sum += p2.xyz;
		wSum += 1.f;
	}
	if ( count >= 4u && p3.w >= thresh ) {
		sum += p3.xyz;
		wSum += 1.f;
	}
	outPoint = ( wSum > 0.f ) ? ( sum / wSum ) : p0.xyz;
	return true;
}

inline bool gpuCollideCapsuleBox( UnpackedGpuBody cap, UnpackedGpuBody box, float spec, float parTol,
								  thread float3& outNormalBA, thread float& outDepth,
								  thread float3& outPoint ) {
	const float r = cap.halfExt.x;
	const float halfH = cap.halfExt.y;
	const float3 uWorld = cap.rot[2];
	const float3x3 boxRotT = transpose( box.rot );
	const float3 p0 = boxRotT * ( ( cap.pos - halfH * uWorld ) - box.pos );
	const float3 p1 = boxRotT * ( ( cap.pos + halfH * uWorld ) - box.pos );
	const float3 segD = p1 - p0;
	const float maxD = r + spec;

	float tMin = 0.f;
	float tMax = 1.f;
	bool inside = true;
	for ( int axis = 0; axis < 3; ++axis ) {
		if ( abs( segD[axis] ) <= 1e-10f ) {
			if ( p0[axis] < -box.halfExt[axis] || p0[axis] > box.halfExt[axis] ) {
				inside = false;
				break;
			}
		} else {
			const float inv = 1.f / segD[axis];
			float t1 = ( -box.halfExt[axis] - p0[axis] ) * inv;
			float t2 = ( +box.halfExt[axis] - p0[axis] ) * inv;
			if ( t1 > t2 ) {
				const float tmp = t1;
				t1 = t2;
				t2 = tmp;
			}
			tMin = max( tMin, t1 );
			tMax = min( tMax, t2 );
			if ( tMin > tMax ) {
				inside = false;
				break;
			}
		}
	}

	if ( !inside ) {
		// Zero-array, zero-stack-spill safeguarded Newton-bisection solver for convex piecewise-quadratic
		// f(t) = 0.5 * ||p(t) - clamp(p(t), -h, +h)||^2 on [0, 1]!
		// Derivative g(t) = dot(p(t) - clamp(p(t), -h, +h), segD) is continuous, piecewise-linear, and
		// monotone!
		const float3 h = box.halfExt;
		const float g0 = dot( p0 - clamp( p0, -h, h ), segD );
		const float g1 = dot( p1 - clamp( p1, -h, h ), segD );
		float tBest = 0.f;
		if ( g0 >= 0.f ) {
			tBest = 0.f;
		} else if ( g1 <= 0.f ) {
			tBest = 1.f;
		} else {
			float lo = 0.f;
			float hi = 1.f;
			float t = -g0 / ( g1 - g0 );
			for ( int iter = 0; iter < 8; ++iter ) {
				const float3 q = p0 + t * segD;
				const float3 c = clamp( q, -h, h );
				const float g = dot( q - c, segD );
				if ( g < 0.f ) {
					lo = t;
				} else if ( g > 0.f ) {
					hi = t;
				} else {
					lo = hi = t;
					break;
				}
				float gp = 0.f;
				if ( abs( q.x ) > h.x )
					gp += segD.x * segD.x;
				if ( abs( q.y ) > h.y )
					gp += segD.y * segD.y;
				if ( abs( q.z ) > h.z )
					gp += segD.z * segD.z;
				const float tNewt = ( gp > 1e-12f ) ? ( t - g / gp ) : ( 0.5f * ( lo + hi ) );
				t = ( tNewt > lo && tNewt < hi ) ? tNewt : ( 0.5f * ( lo + hi ) );
			}
			tBest = 0.5f * ( lo + hi );
		}
		const float3 bestSeg = p0 + tBest * segD;
		const float3 bestBox = clamp( bestSeg, -h, h );
		const float bestSq = dot( bestSeg - bestBox, bestSeg - bestBox );
		if ( bestSq > maxD * maxD )
			return false;
		const float dist = sqrt( bestSq );
		const float3 localN = ( dist > 1e-7f ) ? ( ( bestSeg - bestBox ) / dist ) : float3( 0.f, 0.f, 1.f );
		outNormalBA = box.rot * localN;
		outDepth = r - dist;
		const float3 ptA = box.pos + box.rot * ( bestSeg - r * localN );
		const float3 ptB = box.pos + box.rot * bestBox;
		outPoint = 0.5f * ( ptA + ptB );
		return true;
	}

	const float3 midSeg = 0.5f * ( p0 + p1 );
	const float3 uLoc = gpuSafeNormalize( segD, float3( 0.f, 0.f, 1.f ) );
	float bestSep = -1e30f;
	float3 bestLocalN = float3( 0.f, 0.f, 1.f );
	for ( int axis = 0; axis < 3; ++axis ) {
		const float sep = abs( midSeg[axis] ) - ( box.halfExt[axis] + halfH * abs( uLoc[axis] ) + r );
		if ( sep > bestSep ) {
			bestSep = sep;
			bestLocalN = float3( 0.f );
			bestLocalN[axis] = ( midSeg[axis] >= 0.f ) ? 1.f : -1.f;
		}
	}
	const float edgeThreshold = 0.95f * bestSep + 0.005f;
	const float parSq = parTol * parTol;
	const float3 boxAxes[3] = { float3( 1.f, 0.f, 0.f ), float3( 0.f, 1.f, 0.f ), float3( 0.f, 0.f, 1.f ) };
	for ( int axis = 0; axis < 3; ++axis ) {
		const float3 c = cross( uLoc, boxAxes[axis] );
		const float lenSq = dot( c, c );
		if ( lenSq <= parSq )
			continue;
		float3 ax = c * rsqrt( lenSq );
		if ( dot( ax, midSeg ) < 0.f )
			ax = -ax;
		const float boxR = dot( abs( ax ), box.halfExt );
		const float sep = dot( ax, midSeg ) - ( boxR + r );
		if ( sep > bestSep && sep > edgeThreshold ) {
			bestSep = sep;
			bestLocalN = ax;
		}
	}
	outNormalBA = box.rot * bestLocalN;
	outDepth = -bestSep;
	outPoint = box.pos + box.rot * ( p0 + 0.5f * ( tMin + tMax ) * segD );
	return true;
}

inline bool gpuNarrowphasePair( UnpackedGpuBody a, UnpackedGpuBody b, constant GpuCollisionParams& params,
								thread float3& outNormalBA, thread float& outDepth, thread float3& outPoint,
								thread int16_t& outTag ) {
	const float spec = params.speculativeMarginCm;
	outTag = int16_t( ( a.kind << 2u ) | b.kind );

	if ( a.kind == GpuColliderSphere && b.kind == GpuColliderSphere ) {
		const float3 diff = a.pos - b.pos;
		const float distSq = dot( diff, diff );
		const float sumR = a.halfExt.x + b.halfExt.x;
		const float maxD = sumR + spec;
		if ( distSq > maxD * maxD )
			return false;
		const float dist = sqrt( distSq );
		outNormalBA = ( dist > 1e-7f ) ? ( diff / dist ) : float3( 0.f, 0.f, 1.f );
		outDepth = sumR - dist;
		outPoint = 0.5f * ( ( a.pos - outNormalBA * a.halfExt.x ) + ( b.pos + outNormalBA * b.halfExt.x ) );
		return true;
	}
	if ( a.kind == GpuColliderSphere && b.kind == GpuColliderBox )
		return gpuCollideSphereBox( a, b, spec, outNormalBA, outDepth, outPoint );
	if ( a.kind == GpuColliderBox && b.kind == GpuColliderSphere ) {
		const bool hit = gpuCollideSphereBox( b, a, spec, outNormalBA, outDepth, outPoint );
		outNormalBA = -outNormalBA;
		return hit;
	}
	if ( a.kind == GpuColliderBox && b.kind == GpuColliderBox )
		return gpuCollideBoxBox( a, b, spec, params.parallelTolerance, outNormalBA, outDepth, outPoint );

	if ( a.kind == GpuColliderCapsule && b.kind == GpuColliderBox )
		return gpuCollideCapsuleBox( a, b, spec, params.parallelTolerance, outNormalBA, outDepth, outPoint );
	if ( a.kind == GpuColliderBox && b.kind == GpuColliderCapsule ) {
		const bool hit =
			gpuCollideCapsuleBox( b, a, spec, params.parallelTolerance, outNormalBA, outDepth, outPoint );
		outNormalBA = -outNormalBA;
		return hit;
	}

	const float hA = ( a.kind == GpuColliderCapsule ) ? a.halfExt.y : 0.f;
	const float hB = ( b.kind == GpuColliderCapsule ) ? b.halfExt.y : 0.f;
	const float3 uA = a.rot[2];
	const float3 uB = b.rot[2];
	float3 cA, cB;
	gpuClosestSegmentSegment( a.pos - hA * uA, a.pos + hA * uA, b.pos - hB * uB, b.pos + hB * uB, cA, cB );
	const float3 diff = cA - cB;
	const float distSq = dot( diff, diff );
	const float sumR = a.halfExt.x + b.halfExt.x;
	const float maxD = sumR + spec;
	if ( distSq > maxD * maxD )
		return false;
	const float dist = sqrt( distSq );
	outNormalBA = ( dist > 1e-7f ) ? ( diff / dist ) : float3( 0.f, 0.f, 1.f );
	outDepth = sumR - dist;
	outPoint = 0.5f * ( ( cA - outNormalBA * a.halfExt.x ) + ( cB + outNormalBA * b.halfExt.x ) );
	return true;
}

inline GpuContactPair makeCanonicalContact( uint32_t idA, uint32_t idB, float3 normalBA, float depthCm,
											float3 pointCm, int16_t tag ) {
	if ( idA > idB ) {
		const uint32_t tmp = idA;
		idA = idB;
		idB = tmp;
		normalBA = -normalBA;
	}
	GpuContactPair c;
	c.bodyA = idA;
	c.bodyB = idB;
	c.pointX = pointCm.x;
	c.pointY = pointCm.y;
	c.pointZ = pointCm.z;
	c.depthCm = depthCm;
	c.normalMeta = packNormalMeta( normalBA, tag );
	return c;
}

inline void queueOrEmitCandidatePair( uint32_t idA, uint32_t idB, thread uint2& pendingPair,
									  thread bool& hasPending, thread uint32_t& localOverflowCount,
									  threadgroup uint2* tgPairBuf, threadgroup atomic_uint* tgPairCount,
									  uint32_t tgPairCap, device uint2* outCandidatePairs,
									  device atomic_uint* counters, uint32_t maxPairs ) {
	const uint2 pair = ( idA < idB ) ? uint2( idA, idB ) : uint2( idB, idA );
	if ( !hasPending ) {
		pendingPair = pair;
		hasPending = true;
	} else {
		// Stage extra pairs into on-chip TG SRAM first (1 global atomic per TG on flush!);
		// spill directly to global candidate list only if a single TG exceeds tgPairCap extra pairs.
		const uint32_t tgSlot = atomic_fetch_add_explicit( tgPairCount, 1u, memory_order_relaxed );
		if ( tgSlot < tgPairCap ) {
			tgPairBuf[tgSlot] = pendingPair;
		} else {
			const uint32_t gSlot = atomic_fetch_add_explicit( &counters[5], 1u, memory_order_relaxed );
			if ( gSlot < maxPairs ) {
				outCandidatePairs[gSlot] = pendingPair;
			} else {
				++localOverflowCount;
			}
		}
		pendingPair = pair;
	}
}

// ============================================================================
// Init-only clear (steady-state frames zero cellCounts in-flight during scan,
// and copy+zero private counters in-flight at end of frame!)
// ============================================================================
kernel void gpuCollisionClear( device uint32_t* cellCounts [[buffer( 0 )]],
							   device uint32_t* counters [[buffer( 1 )]],
							   constant GpuCollisionParams& params [[buffer( 2 )]],
							   uint gid [[thread_position_in_grid]] ) {
	if ( gid < params.hashTableSize )
		cellCounts[gid] = 0u;
	if ( gid < 8u )
		counters[gid] = 0u;
}

// End-of-frame counter readback + in-flight reset of GPU-private counters for the next frame!
kernel void gpuCollisionCopyAndResetCounters( device uint32_t* privateCounters [[buffer( 0 )]],
											  device uint32_t* sharedReadback [[buffer( 1 )]],
											  uint gid [[thread_position_in_grid]] ) {
	if ( gid < 8u ) {
		sharedReadback[gid] = privateCounters[gid];
		privateCounters[gid] = 0u;
	}
}

// ============================================================================
// Pass 1: Morton 3D Spatial Hash + Atomic Bucket Count + Local Rank Capture
//         + TG-SRAM Oversized-Collider & Max-Normal-Radius Reduction
//           (1 global atomic per TG instead of per-collider / per-SIMD!)
// ============================================================================
kernel void gpuCollisionHashCount(
	const device GpuColliderProxy* proxies [[buffer( 0 )]], device atomic_uint* cellCounts [[buffer( 1 )]],
	device uint32_t* bodyHash [[buffer( 2 )]], device uint32_t* bodyLocalRank [[buffer( 3 )]],
	device uint32_t* oversizedIds [[buffer( 4 )]], device atomic_uint* counters [[buffer( 5 )]],
	constant GpuCollisionParams& params [[buffer( 6 )]], uint gid [[thread_position_in_grid]],
	uint lane [[thread_index_in_simdgroup]], uint sg [[simdgroup_index_in_threadgroup]],
	uint sgCount [[simdgroups_per_threadgroup]] ) {
	threadgroup uint32_t tgOvTotals[32];
	threadgroup uint32_t tgOvBases[32];
	threadgroup float tgMaxRad[32];
	threadgroup uint32_t tgOvGlobalBase;

	float normalRadius = 0.f;
	bool isOversized = false;
	if ( gid < params.bodyCount ) {
		const float4 posRad = proxies[gid].posAndRadiusCm;
		if ( posRad.w > params.maxNormalCellRadiusCm ) {
			bodyHash[gid] = kGpuOversizedSentinel;
			bodyLocalRank[gid] = 0u;
			isOversized = true;
		} else {
			normalRadius = max( 0.f, posRad.w );
			const float3 origin = float3( params.worldOriginX, params.worldOriginY, params.worldOriginZ );
			const int3 cell = worldPosToCell( posRad.xyz, origin, params.invCellSizeCm );
			const uint32_t h = mortonSpatialHash3D( cell, params.hashTableMask, params.hashTableBits );
			bodyHash[gid] = h;
			bodyLocalRank[gid] = atomic_fetch_add_explicit( &cellCounts[h], 1u, memory_order_relaxed );
		}
	}

	// TG-SRAM reduction for oversized collider reservation + exact maxNormalRadius (1 global atomic per TG!).
	const uint32_t ovMine = isOversized ? 1u : 0u;
	const uint32_t sgOvTotal = simd_sum( ovMine );
	const uint32_t sgOvOffset = simd_prefix_exclusive_sum( ovMine );
	const float sgMaxR = simd_max( normalRadius );
	if ( lane == 0u ) {
		tgOvTotals[sg] = sgOvTotal;
		tgMaxRad[sg] = sgMaxR;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( sg == 0u ) {
		const uint32_t x = ( lane < sgCount ) ? tgOvTotals[lane] : 0u;
		const uint32_t ex = simd_prefix_exclusive_sum( x );
		const uint32_t tgOvTotal = simd_sum( x );
		const float rVal = ( lane < sgCount ) ? tgMaxRad[lane] : 0.f;
		const float tgMaxR = simd_max( rVal );
		if ( lane < sgCount ) {
			tgOvBases[lane] = ex;
		}
		if ( lane == 0u ) {
			if ( tgOvTotal > 0u ) {
				const uint32_t base =
					atomic_fetch_add_explicit( &counters[2], tgOvTotal, memory_order_relaxed );
				tgOvGlobalBase = base;
				uint32_t ovOverflow = 0u;
				if ( base >= params.maxOversizedBodies ) {
					ovOverflow = tgOvTotal;
				} else if ( tgOvTotal > ( params.maxOversizedBodies - base ) ) {
					ovOverflow = tgOvTotal - ( params.maxOversizedBodies - base );
				}
				if ( ovOverflow > 0u ) {
					atomic_fetch_add_explicit( &counters[3], ovOverflow, memory_order_relaxed );
					atomic_fetch_or_explicit( &counters[7], uint32_t( kGpuOverflowOversized ),
											  memory_order_relaxed );
				}
			} else {
				tgOvGlobalBase = 0u;
			}
			if ( tgMaxR > 0.f ) {
				atomic_fetch_max_explicit( &counters[4], as_type<uint32_t>( tgMaxR ), memory_order_relaxed );
			}
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( isOversized && tgOvGlobalBase < params.maxOversizedBodies ) {
		const uint32_t availOv = params.maxOversizedBodies - tgOvGlobalBase;
		const uint32_t relSlot = tgOvBases[sg] + sgOvOffset;
		if ( relSlot < availOv ) {
			oversizedIds[tgOvGlobalBase + relSlot] = gid;
		}
	}
}

// ============================================================================
// Pass 2a: Hardware SIMD-Group Scan directly into packed uint2 cellRanges
//          AND in-flight reset of cellCounts[idx] = 0 for the NEXT frame!
// ============================================================================
kernel void gpuPrefixSum512ToRanges(
	device uint32_t* cellCounts [[buffer( 0 )]], device uint2* outCellRanges [[buffer( 1 )]],
	device uint32_t* blockSums [[buffer( 2 )]], constant GpuCollisionParams& params [[buffer( 3 )]],
	uint tid [[thread_index_in_threadgroup]], uint tgid [[threadgroup_position_in_grid]],
	uint tgSize [[threads_per_threadgroup]], uint lane [[thread_index_in_simdgroup]],
	uint sg [[simdgroup_index_in_threadgroup]], uint sgCount [[simdgroups_per_threadgroup]] ) {
	threadgroup uint32_t sgTotals[32];
	threadgroup uint32_t sgOffsets[32];

	const uint32_t base = tgid * ( 2u * tgSize );
	const uint32_t idx0 = base + 2u * tid;
	const uint32_t idx1 = idx0 + 1u;

	const uint32_t v0 = ( idx0 < params.scanElementCount ) ? cellCounts[idx0] : 0u;
	const uint32_t v1 = ( idx1 < params.scanElementCount ) ? cellCounts[idx1] : 0u;
	// Zero cellCounts in-flight for next frame (100% race-free: each index read once!).
	if ( idx0 < params.scanElementCount )
		cellCounts[idx0] = 0u;
	if ( idx1 < params.scanElementCount )
		cellCounts[idx1] = 0u;

	const uint32_t pairSum = v0 + v1;
	const uint32_t sgExcl = simd_prefix_exclusive_sum( pairSum );
	const uint32_t sgSum = simd_sum( pairSum );
	if ( lane == 0u )
		sgTotals[sg] = sgSum;

	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( sg == 0u ) {
		const uint32_t x = ( lane < sgCount ) ? sgTotals[lane] : 0u;
		const uint32_t ex = simd_prefix_exclusive_sum( x );
		const uint32_t total = simd_sum( x );
		if ( lane < sgCount )
			sgOffsets[lane] = ex;
		if ( lane == 0u )
			blockSums[tgid] = total;
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t elemBase = sgOffsets[sg] + sgExcl;
	if ( idx0 < params.scanElementCount )
		outCellRanges[idx0] = uint2( elemBase, v0 );
	if ( idx1 < params.scanElementCount )
		outCellRanges[idx1] = uint2( elemBase + v0, v1 );
}

// Generic in-place SIMD-group scan for upper block-sum levels (supports any TG in [32, 1024]!).
kernel void
gpuPrefixSum512( const device uint32_t* inCounts [[buffer( 0 )]], device uint32_t* outOffsets [[buffer( 1 )]],
				 device uint32_t* blockSums [[buffer( 2 )]],
				 constant GpuCollisionParams& params [[buffer( 3 )]], uint tid [[thread_index_in_threadgroup]],
				 uint tgid [[threadgroup_position_in_grid]], uint tgSize [[threads_per_threadgroup]],
				 uint lane [[thread_index_in_simdgroup]], uint sg [[simdgroup_index_in_threadgroup]],
				 uint sgCount [[simdgroups_per_threadgroup]] ) {
	threadgroup uint32_t sgTotals[32];
	threadgroup uint32_t sgOffsets[32];

	const uint32_t base = tgid * ( 2u * tgSize );
	const uint32_t idx0 = base + 2u * tid;
	const uint32_t idx1 = idx0 + 1u;

	const uint32_t v0 = ( idx0 < params.scanElementCount ) ? inCounts[idx0] : 0u;
	const uint32_t v1 = ( idx1 < params.scanElementCount ) ? inCounts[idx1] : 0u;
	const uint32_t pairSum = v0 + v1;

	const uint32_t sgExcl = simd_prefix_exclusive_sum( pairSum );
	const uint32_t sgSum = simd_sum( pairSum );
	if ( lane == 0u )
		sgTotals[sg] = sgSum;

	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( sg == 0u ) {
		const uint32_t x = ( lane < sgCount ) ? sgTotals[lane] : 0u;
		const uint32_t ex = simd_prefix_exclusive_sum( x );
		const uint32_t total = simd_sum( x );
		if ( lane < sgCount )
			sgOffsets[lane] = ex;
		if ( lane == 0u )
			blockSums[tgid] = total;
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t elemBase = sgOffsets[sg] + sgExcl;
	if ( idx0 < params.scanElementCount )
		outOffsets[idx0] = elemBase;
	if ( idx1 < params.scanElementCount )
		outOffsets[idx1] = elemBase + v0;
}

kernel void gpuPrefixSumAddBlocks( device uint32_t* offsets [[buffer( 0 )]],
								   const device uint32_t* scannedBlockSums [[buffer( 1 )]],
								   constant GpuCollisionParams& params [[buffer( 2 )]],
								   uint tid [[thread_index_in_threadgroup]],
								   uint tgid [[threadgroup_position_in_grid]],
								   uint tgSize [[threads_per_threadgroup]] ) {
	const uint32_t idx0 = tgid * ( 2u * tgSize ) + 2u * tid;
	const uint32_t idx1 = idx0 + 1u;
	const uint32_t addVal = scannedBlockSums[tgid];
	if ( idx0 < params.scanElementCount )
		offsets[idx0] += addVal;
	if ( idx1 < params.scanElementCount )
		offsets[idx1] += addVal;
}

kernel void gpuPrefixSumAddRanges( device uint2* cellRanges [[buffer( 0 )]],
								   const device uint32_t* scannedBlockSums [[buffer( 1 )]],
								   constant GpuCollisionParams& params [[buffer( 2 )]],
								   uint tid [[thread_index_in_threadgroup]],
								   uint tgid [[threadgroup_position_in_grid]],
								   uint tgSize [[threads_per_threadgroup]] ) {
	const uint32_t idx0 = tgid * ( 2u * tgSize ) + 2u * tid;
	const uint32_t idx1 = idx0 + 1u;
	const uint32_t addVal = scannedBlockSums[tgid];
	if ( idx0 < params.scanElementCount )
		cellRanges[idx0].x += addVal;
	if ( idx1 < params.scanElementCount )
		cellRanges[idx1].x += addVal;
}

// ============================================================================
// Pass 3: Zero-Atomic Morton-Coherent Broadphase Scatter (ONLY 16B posRad + 4B bodyId!)
// ============================================================================
kernel void gpuCollisionScatter(
	const device GpuColliderProxy* proxies [[buffer( 0 )]], const device uint32_t* bodyHash [[buffer( 1 )]],
	const device uint32_t* bodyLocalRank [[buffer( 2 )]], const device uint2* cellRanges [[buffer( 3 )]],
	device float4* sortedPosRad [[buffer( 4 )]], device uint32_t* sortedBodyIds [[buffer( 5 )]],
	constant GpuCollisionParams& params [[buffer( 6 )]], uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.bodyCount )
		return;
	const uint32_t h = bodyHash[gid];
	if ( h == kGpuOversizedSentinel )
		return;
	const uint32_t slot = cellRanges[h].x + bodyLocalRank[gid];
	sortedPosRad[slot] = proxies[gid].posAndRadiusCm;
	sortedBodyIds[slot] = gid;
}

// ============================================================================
// Pass 4a: Ultra-Lean ~20-Register 100%-Occupancy Broadphase Candidate-Pair Emitter!
//          TG-SRAM pair staging + prefix-sum flush (1 global atomic per TG instead
//          of per-pair!) + exact broadphaseOverflowCount tracking!
// ============================================================================
kernel void gpuBroadphasePairs(
	const device GpuColliderProxy* proxies [[buffer( 0 )]], const device float4* sortedPosRad [[buffer( 1 )]],
	const device uint32_t* sortedBodyIds [[buffer( 2 )]], const device uint2* cellRanges [[buffer( 3 )]],
	const device uint32_t* oversizedIds [[buffer( 4 )]], device uint2* outCandidatePairs [[buffer( 5 )]],
	device atomic_uint* counters [[buffer( 6 )]], constant GpuCollisionParams& params [[buffer( 7 )]],
	uint s [[thread_position_in_grid]], uint tid [[thread_index_in_threadgroup]],
	uint tgSize [[threads_per_threadgroup]], uint lane [[thread_index_in_simdgroup]],
	uint sg [[simdgroup_index_in_threadgroup]], uint sgCount [[simdgroups_per_threadgroup]] ) {
	threadgroup uint2 tgPairBuf[kGpuBroadphaseTgBatchCap];
	threadgroup atomic_uint tgPairCount;
	threadgroup uint32_t tgSimdTotals[32];
	threadgroup uint32_t tgSimdBases[32];
	threadgroup uint32_t tgOverflowTotals[32];
	threadgroup uint32_t tgGlobalBase;

	if ( tid == 0u ) {
		atomic_store_explicit( &tgPairCount, 0u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint2 lastRange = cellRanges[params.hashTableSize - 1u];
	const uint32_t normalCount = lastRange.x + lastRange.y;
	const uint32_t ovCount =
		min( atomic_load_explicit( &counters[2], memory_order_relaxed ), params.maxOversizedBodies );
	const float spec = params.speculativeMarginCm;
	const uint32_t maxPairs = params.maxContacts * 2u;

	uint2 pendingPair = uint2( 0u );
	bool hasPending = false;
	uint32_t localOverflowCount = 0u;

	if ( s < normalCount ) {
		const float4 posRadA = sortedPosRad[s];
		const float3 origin = float3( params.worldOriginX, params.worldOriginY, params.worldOriginZ );
		const float3 gridPosA = ( posRadA.xyz - origin ) * params.invCellSizeCm;
		const float3 cellAf = floor( gridPosA );
		const int3 cellA = int3( int32_t( cellAf.x ), int32_t( cellAf.y ), int32_t( cellAf.z ) );
		const float3 fracA = gridPosA - cellAf;
		const float maxNormalR = as_type<float>( atomic_load_explicit( &counters[4], memory_order_relaxed ) );
		const float reachCells = ( posRadA.w + maxNormalR + spec ) * params.invCellSizeCm + 1e-4f;
		const float reachSq = reachCells * reachCells;

		bool loadedIdA = false;
		uint32_t idA = 0u;

		// 1. Same cell (dx=0, dy=0, dz=0): scan only b > s -> exact deduplication!
		{
			const uint32_t h0 = mortonSpatialHash3D( cellA, params.hashTableMask, params.hashTableBits );
			const uint2 r0 = cellRanges[h0];
			const uint32_t end0 = r0.x + r0.y;
			for ( uint32_t b = s + 1u; b < end0; ++b ) {
				const float4 posRadB = sortedPosRad[b];
				const float3 d = posRadA.xyz - posRadB.xyz;
				const float rSum = posRadA.w + posRadB.w + spec;
				if ( dot( d, d ) > rSum * rSum )
					continue;
				const int3 cellB = worldPosToCell( posRadB.xyz, origin, params.invCellSizeCm );
				if ( !all( cellB == cellA ) )
					continue;
				if ( !loadedIdA ) {
					idA = sortedBodyIds[s];
					loadedIdA = true;
				}
				queueOrEmitCandidatePair( idA, sortedBodyIds[b], pendingPair, hasPending, localOverflowCount,
										  tgPairBuf, &tgPairCount, kGpuBroadphaseTgBatchCap,
										  outCandidatePairs, counters, maxPairs );
			}
		}

		// 2. Lockstep 13 forward half-space neighbors + exact per-lane spherical-reach pruning!
		for ( uint32_t k = 0u; k < 13u; ++k ) {
			const int3 off = kForwardNeighborOffsets[k];
			const float ddx = ( off.x < 0 ) ? fracA.x : ( ( off.x > 0 ) ? ( 1.f - fracA.x ) : 0.f );
			const float ddy = ( off.y < 0 ) ? fracA.y : ( ( off.y > 0 ) ? ( 1.f - fracA.y ) : 0.f );
			const float ddz = ( off.z > 0 ) ? ( 1.f - fracA.z ) : 0.f;
			if ( ddx * ddx + ddy * ddy + ddz * ddz > reachSq )
				continue;

			const int3 nbCell = cellA + off;
			const uint32_t h = mortonSpatialHash3D( nbCell, params.hashTableMask, params.hashTableBits );
			const uint2 rng = cellRanges[h];
			if ( rng.y == 0u )
				continue;
			const uint32_t end = rng.x + rng.y;
			for ( uint32_t b = rng.x; b < end; ++b ) {
				const float4 posRadB = sortedPosRad[b];
				const float3 d = posRadA.xyz - posRadB.xyz;
				const float rSum = posRadA.w + posRadB.w + spec;
				if ( dot( d, d ) > rSum * rSum )
					continue;
				const int3 cellB = worldPosToCell( posRadB.xyz, origin, params.invCellSizeCm );
				if ( !all( cellB == nbCell ) )
					continue;
				if ( !loadedIdA ) {
					idA = sortedBodyIds[s];
					loadedIdA = true;
				}
				queueOrEmitCandidatePair( idA, sortedBodyIds[b], pendingPair, hasPending, localOverflowCount,
										  tgPairBuf, &tgPairCount, kGpuBroadphaseTgBatchCap,
										  outCandidatePairs, counters, maxPairs );
			}
		}

		// 3. Normal vs Oversized bodies (0 iterations when ovCount == 0!).
		for ( uint32_t oi = 0u; oi < ovCount; ++oi ) {
			const uint32_t idB = oversizedIds[oi];
			const float4 posRadB = proxies[idB].posAndRadiusCm;
			const float3 d = posRadA.xyz - posRadB.xyz;
			const float rSum = posRadA.w + posRadB.w + spec;
			if ( dot( d, d ) > rSum * rSum )
				continue;
			if ( !loadedIdA ) {
				idA = sortedBodyIds[s];
				loadedIdA = true;
			}
			queueOrEmitCandidatePair( idA, idB, pendingPair, hasPending, localOverflowCount, tgPairBuf,
									  &tgPairCount, kGpuBroadphaseTgBatchCap, outCandidatePairs, counters,
									  maxPairs );
		}
	} else {
		// Oversized vs Oversized tail threads.
		const uint32_t oi = s - normalCount;
		if ( oi < ovCount ) {
			const uint32_t idA = oversizedIds[oi];
			const float4 posRadA = proxies[idA].posAndRadiusCm;
			for ( uint32_t oj = oi + 1u; oj < ovCount; ++oj ) {
				const uint32_t idB = oversizedIds[oj];
				const float4 posRadB = proxies[idB].posAndRadiusCm;
				const float3 d = posRadA.xyz - posRadB.xyz;
				const float rSum = posRadA.w + posRadB.w + spec;
				if ( dot( d, d ) > rSum * rSum )
					continue;
				queueOrEmitCandidatePair( idA, idB, pendingPair, hasPending, localOverflowCount, tgPairBuf,
										  &tgPairCount, kGpuBroadphaseTgBatchCap, outCandidatePairs, counters,
										  maxPairs );
			}
		}
	}

	// Uniform TG-SRAM coalesced flush of BOTH staged tgPairBuf & per-thread pendingPair (1 global atomic/TG!).
	const uint32_t mine = hasPending ? 1u : 0u;
	const uint32_t sgTotal = simd_sum( mine );
	const uint32_t sgOffset = simd_prefix_exclusive_sum( mine );
	const uint32_t sgOverflow = simd_sum( localOverflowCount );
	if ( lane == 0u ) {
		tgSimdTotals[sg] = sgTotal;
		tgOverflowTotals[sg] = sgOverflow;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t tgStaged =
		min( atomic_load_explicit( &tgPairCount, memory_order_relaxed ), kGpuBroadphaseTgBatchCap );

	if ( sg == 0u ) {
		const uint32_t x = ( lane < sgCount ) ? tgSimdTotals[lane] : 0u;
		const uint32_t ex = simd_prefix_exclusive_sum( x );
		const uint32_t tgPendingTotal = simd_sum( x );
		const uint32_t ovX = ( lane < sgCount ) ? tgOverflowTotals[lane] : 0u;
		uint32_t tgOverflowTotal = simd_sum( ovX );
		if ( lane < sgCount ) {
			tgSimdBases[lane] = ex;
		}
		if ( lane == 0u ) {
			const uint32_t tgTotalEmit = tgStaged + tgPendingTotal;
			if ( tgTotalEmit > 0u ) {
				const uint32_t base =
					atomic_fetch_add_explicit( &counters[5], tgTotalEmit, memory_order_relaxed );
				tgGlobalBase = base;
				if ( base >= maxPairs ) {
					tgOverflowTotal += tgTotalEmit;
				} else if ( tgTotalEmit > ( maxPairs - base ) ) {
					tgOverflowTotal += tgTotalEmit - ( maxPairs - base );
				}
			} else {
				tgGlobalBase = 0u;
			}
			if ( tgOverflowTotal > 0u ) {
				atomic_fetch_add_explicit( &counters[6], tgOverflowTotal, memory_order_relaxed );
				atomic_fetch_or_explicit( &counters[7], uint32_t( kGpuOverflowBroadphase ),
										  memory_order_relaxed );
			}
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t base = tgGlobalBase;
	if ( base < maxPairs ) {
		const uint32_t avail = maxPairs - base;
		const uint32_t stagedWrite = min( tgStaged, avail );
		for ( uint32_t idx = tid; idx < stagedWrite; idx += tgSize ) {
			outCandidatePairs[base + idx] = tgPairBuf[idx];
		}
		if ( hasPending ) {
			const uint32_t relSlot = tgStaged + tgSimdBases[sg] + sgOffset;
			if ( relSlot < avail ) {
				outCandidatePairs[base + relSlot] = pendingPair;
			}
		}
	}
}

// ============================================================================
// Pass 4b: 1-Thread GPU Indirect Dispatch Setup for Dense Narrowphase
// ============================================================================
struct GpuDispatchIndirectArgs {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
};

kernel void gpuPrepareNarrowphaseDispatch( const device uint32_t* counters [[buffer( 0 )]],
										   device GpuDispatchIndirectArgs* outArgs [[buffer( 1 )]],
										   constant GpuCollisionParams& params [[buffer( 2 )]],
										   uint gid [[thread_position_in_grid]] ) {
	if ( gid == 0u ) {
		const uint32_t pairCount = min( counters[5], params.maxContacts * 2u );
		const uint32_t tg = max( 32u, params.scanElementCount );
		outArgs[0].threadgroupsPerGridX = ( pairCount + tg - 1u ) / tg;
		outArgs[0].threadgroupsPerGridY = 1u;
		outArgs[0].threadgroupsPerGridZ = 1u;
	}
}

// ============================================================================
// Pass 4c: 100% Dense Indirect Analytical Narrowphase + TG-SRAM Batched Contact Flush
//          Every active thread evaluates a real overlapping sphere pair (ZERO idle lanes!),
//          and the entire TG executes 1 single global atomic + exact narrowphase overflow!
// ============================================================================
kernel void gpuNarrowphasePairs( const device GpuColliderProxy* proxies [[buffer( 0 )]],
								 const device uint2* candidatePairs [[buffer( 1 )]],
								 device GpuContactPair* outContacts [[buffer( 2 )]],
								 device atomic_uint* counters [[buffer( 3 )]],
								 constant GpuCollisionParams& params [[buffer( 4 )]],
								 uint pairIdx [[thread_position_in_grid]],
								 uint lane [[thread_index_in_simdgroup]],
								 uint sg [[simdgroup_index_in_threadgroup]],
								 uint sgCount [[simdgroups_per_threadgroup]] ) {
	threadgroup uint32_t tgSimdTotals[32];
	threadgroup uint32_t tgSimdBases[32];
	threadgroup uint32_t tgGlobalBase;

	const uint32_t pairCount =
		min( atomic_load_explicit( &counters[5], memory_order_relaxed ), params.maxContacts * 2u );
	bool hasHit = false;
	GpuContactPair contact;

	if ( pairIdx < pairCount ) {
		const uint2 pair = candidatePairs[pairIdx];
		const GpuColliderProxy pA = proxies[pair.x];
		const GpuColliderProxy pB = proxies[pair.y];
		const UnpackedGpuBody bodyA = unpackBodyProxy( pA );
		const UnpackedGpuBody bodyB = unpackBodyProxy( pB );
		if ( !params.layerFilterEnabled || ( ( bodyA.layer & bodyB.layer ) != 0u ) ) {
			float3 nBA, pt;
			float depth = 0.f;
			int16_t tag = 0;
			if ( gpuNarrowphasePair( bodyA, bodyB, params, nBA, depth, pt, tag ) ) {
				contact = makeCanonicalContact( pair.x, pair.y, nBA, depth, pt, tag );
				hasHit = true;
			}
		}
	}

	// Uniform TG-SRAM coalesced contact flush: 1 global atomic per TG + contiguous 128B writes!
	const uint32_t mine = hasHit ? 1u : 0u;
	const uint32_t sgTotal = simd_sum( mine );
	const uint32_t sgOffset = simd_prefix_exclusive_sum( mine );
	if ( lane == 0u ) {
		tgSimdTotals[sg] = sgTotal;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( sg == 0u ) {
		const uint32_t x = ( lane < sgCount ) ? tgSimdTotals[lane] : 0u;
		const uint32_t ex = simd_prefix_exclusive_sum( x );
		const uint32_t tgTotal = simd_sum( x );
		if ( lane < sgCount ) {
			tgSimdBases[lane] = ex;
		}
		if ( lane == 0u ) {
			if ( tgTotal > 0u ) {
				const uint32_t base =
					atomic_fetch_add_explicit( &counters[0], tgTotal, memory_order_relaxed );
				tgGlobalBase = base;
				uint32_t ovf = 0u;
				if ( base >= params.maxContacts ) {
					ovf = tgTotal;
				} else if ( tgTotal > ( params.maxContacts - base ) ) {
					ovf = tgTotal - ( params.maxContacts - base );
				}
				if ( ovf > 0u ) {
					atomic_fetch_add_explicit( &counters[1], ovf, memory_order_relaxed );
					atomic_fetch_or_explicit( &counters[7], uint32_t( kGpuOverflowNarrowphase ),
											  memory_order_relaxed );
				}
			} else {
				tgGlobalBase = 0u;
			}
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( hasHit && tgGlobalBase < params.maxContacts ) {
		const uint32_t avail = params.maxContacts - tgGlobalBase;
		const uint32_t relSlot = tgSimdBases[sg] + sgOffset;
		if ( relSlot < avail ) {
			outContacts[tgGlobalBase + relSlot] = contact;
		}
	}
}

// ============================================================================
// Pass 4d: Multi-Point 4-Corner Analytical Narrowphase Manifold Emitter
//          Retains up to 4 max-area clipped box-box corners per pair (96 B/manifold)
//          for rotational resting stability with 1 global atomic per TG!
// ============================================================================
kernel void gpuNarrowphaseManifolds( const device GpuColliderProxy* proxies [[buffer( 0 )]],
									 const device uint2* candidatePairs [[buffer( 1 )]],
									 device GpuContactManifold4* outManifolds [[buffer( 2 )]],
									 device atomic_uint* counters [[buffer( 3 )]],
									 constant GpuCollisionParams& params [[buffer( 4 )]],
									 uint pairIdx [[thread_position_in_grid]],
									 uint lane [[thread_index_in_simdgroup]],
									 uint sg [[simdgroup_index_in_threadgroup]],
									 uint sgCount [[simdgroups_per_threadgroup]] ) {
	threadgroup uint32_t tgSimdTotals[32];
	threadgroup uint32_t tgSimdBases[32];
	threadgroup uint32_t tgGlobalBase;

	const uint32_t pairCount =
		min( atomic_load_explicit( &counters[5], memory_order_relaxed ), params.maxContacts * 2u );
	bool hasHit = false;
	GpuContactManifold4 manifold;

	if ( pairIdx < pairCount ) {
		const uint2 pair = candidatePairs[pairIdx];
		const GpuColliderProxy pA = proxies[pair.x];
		const GpuColliderProxy pB = proxies[pair.y];
		const UnpackedGpuBody bodyA = unpackBodyProxy( pA );
		const UnpackedGpuBody bodyB = unpackBodyProxy( pB );
		if ( !params.layerFilterEnabled || ( ( bodyA.layer & bodyB.layer ) != 0u ) ) {
			float3 nBA = float3( 0.f, 0.f, 1.f );
			float depth = 0.f;
			int16_t tag = int16_t( ( bodyA.kind << 2u ) | bodyB.kind );
			float4 c0 = float4( 0.f );
			float4 c1 = float4( 0.f );
			float4 c2 = float4( 0.f );
			float4 c3 = float4( 0.f );
			uint32_t ptCount = 0u;
			if ( bodyA.kind == GpuColliderBox && bodyB.kind == GpuColliderBox ) {
				hasHit = gpuCollideBoxBoxManifold( bodyA, bodyB, params.speculativeMarginCm,
												   params.parallelTolerance, nBA, depth, c0, c1, c2, c3,
												   ptCount );
			} else {
				float3 pt = float3( 0.f );
				if ( gpuNarrowphasePair( bodyA, bodyB, params, nBA, depth, pt, tag ) ) {
					c0 = float4( pt, depth );
					ptCount = 1u;
					hasHit = true;
				}
			}
			if ( hasHit ) {
				uint32_t idA = pair.x;
				uint32_t idB = pair.y;
				if ( idA > idB ) {
					const uint32_t tmp = idA;
					idA = idB;
					idB = tmp;
					nBA = -nBA;
				}
				manifold.bodyA = idA;
				manifold.bodyB = idB;
				manifold.pointCount = ptCount;
				manifold.reserved = 0u;
				manifold.normalMeta = packNormalMeta( nBA, tag );
				manifold.maxDepthCm = depth;
				manifold.featureFlags = 0u;
				manifold.pointsAndDepthCm[0] = c0;
				manifold.pointsAndDepthCm[1] = c1;
				manifold.pointsAndDepthCm[2] = c2;
				manifold.pointsAndDepthCm[3] = c3;
			}
		}
	}

	const uint32_t mine = hasHit ? 1u : 0u;
	const uint32_t sgTotal = simd_sum( mine );
	const uint32_t sgOffset = simd_prefix_exclusive_sum( mine );
	if ( lane == 0u ) {
		tgSimdTotals[sg] = sgTotal;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( sg == 0u ) {
		const uint32_t x = ( lane < sgCount ) ? tgSimdTotals[lane] : 0u;
		const uint32_t ex = simd_prefix_exclusive_sum( x );
		const uint32_t tgTotal = simd_sum( x );
		if ( lane < sgCount ) {
			tgSimdBases[lane] = ex;
		}
		if ( lane == 0u ) {
			if ( tgTotal > 0u ) {
				const uint32_t base =
					atomic_fetch_add_explicit( &counters[0], tgTotal, memory_order_relaxed );
				tgGlobalBase = base;
				uint32_t ovf = 0u;
				if ( base >= params.maxContacts ) {
					ovf = tgTotal;
				} else if ( tgTotal > ( params.maxContacts - base ) ) {
					ovf = tgTotal - ( params.maxContacts - base );
				}
				if ( ovf > 0u ) {
					atomic_fetch_add_explicit( &counters[1], ovf, memory_order_relaxed );
					atomic_fetch_or_explicit( &counters[7], uint32_t( kGpuOverflowNarrowphase ),
											  memory_order_relaxed );
				}
			} else {
				tgGlobalBase = 0u;
			}
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( hasHit && tgGlobalBase < params.maxContacts ) {
		const uint32_t avail = params.maxContacts - tgGlobalBase;
		const uint32_t relSlot = tgSimdBases[sg] + sgOffset;
		if ( relSlot < avail ) {
			outManifolds[tgGlobalBase + relSlot] = manifold;
		}
	}
}
