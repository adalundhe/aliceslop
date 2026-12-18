#include <metal_stdlib>
#ifndef ORRA_BIOMECHANICS_GPU_MUSCLE_FASCIA_SKIN_H
#include "GpuMuscleFasciaSkin.h"
#endif

using namespace metal;
using namespace engine::biomechanics;
using namespace engine::biomechanics::gpu_bio_detail;

#pragma clang fp contract( off )

// ============================================================================
// 40-Core Metal Compute Kernels for Volumetric Muscle Bulge, Taut Tendon
// Ridge Emergence, Inter-Compartment Tissue Contact & Bone-Landmark Skin Slide
//
// Compute bindings stay strictly in buffer(0..5), zero collision with
// collaborator fragment 15/24, vertex 17/18, or texture 48-51 reservations.
// Zero hardcoded vertex/compartment/landmark ceilings:
//   - Pass 1 (Unbounded): `gpuResolveMuscleContactsKernel` handles arbitrary
//     compartment counts (256..4096+) via ping-pong dispatches.
//   - Pass 1 (Fast Fused <= 256): `gpuResolveMuscleContactsFusedKernel` runs
//     all Jacobi contact iterations in on-chip 27 KiB threadgroup memory with
//     strided threadgroup loops (safe for any threadgroup size and <= 256
//     compartments; compartments >= 256 pass through unchanged).
//   - Pass 2A + 2B (Split L2-Hot): `gpuDeformMuscleFasciaPositionsKernel`
//     evaluates each vertex ONCE (3x fewer muscle/landmark evaluations!), then
//     `gpuComputeBioStrainNormalsKernel` reads deformed neighbor positions from
//     M5 Max GPU L2 cache to compute exact micro-strain, wrinkles & normals!
// ============================================================================

// Pass 1 (Unbounded 1D fallback): One thread per capsule per Jacobi sweep.
kernel void gpuResolveMuscleContactsKernel( const device GpuMuscleCapsuleState* inCapsules [[buffer( 0 )]],
											device GpuMuscleCapsuleState* outCapsules [[buffer( 1 )]],
											constant GpuBioDispatchParams& p [[buffer( 2 )]],
											uint cid [[thread_position_in_grid]] ) {
	if ( cid >= p.compartmentCount ) {
		return;
	}
	outCapsules[cid] = resolveSingleCapsuleContactIter( cid, inCapsules, p.compartmentCount, p.contactMarginCm,
														p.contactOvalizationMax );
}

// Pass 1 (40-Core Saturated 2D SIMD-Group Contact Solver — Zero Hard Caps!):
// Dispatches 1 SIMD-group (32 threads) per muscle compartment (`N` threadgroups x `simdWidth` threads).
// Saturates all 40 Apple M5 Max GPU cores simultaneously: all 32 lanes share uniform capsule `cid` and
// cooperatively scan `j = lane, lane + simdW, ...` (32x fewer serial iterations!) using zero-sqrt AABB
// broad-phase + hardware `simd_sum` / `simd_max` / `simd_broadcast` reductions (0 threadgroup memory!).
kernel void gpuResolveMuscleContactsSimdKernel( const device GpuMuscleCapsuleState* inCapsules [[buffer( 0 )]],
												device GpuMuscleCapsuleState* outCapsules [[buffer( 1 )]],
												constant GpuBioDispatchParams& p [[buffer( 2 )]],
												uint cid [[threadgroup_position_in_grid]],
												uint lane [[thread_index_in_simdgroup]],
												uint simdW [[threads_per_simdgroup]] ) {
	const uint n = p.compartmentCount;
	if ( cid >= n ) {
		return;
	}

	GpuMuscleCapsuleState self = inCapsules[cid];
	const uint grpA = ( ( self.meta.w & GpuMuscleFlagAllowContactResolve ) != 0u ) ? self.meta.z : 0u;
	if ( grpA == 0u ) {
		if ( lane == 0u ) {
			outCapsules[cid] = self;
		}
		return;
	}

	const float3 a0 = self.p0AndRestRadiusCm.xyz;
	const float3 a1 = self.p1AndLiveRadiusCm.xyz;
	const float rA = max( 0.05f, self.p1AndLiveRadiusCm.w );
	const float compA = clamp( self.tissueParams.x, 0.05f, 1.0f );
	const float margin = p.contactMarginCm;
	const float maxOval = clamp( p.contactOvalizationMax, 0.f, 0.48f );
	const float curOvalA = clamp( self.contactNormalAndOval.w, 0.f, 0.48f );
	const float3 curNormA = ( curOvalA > 1e-4f )
								? bSafeNormalize( self.contactNormalAndOval.xyz, float3( 1.f, 0.f, 0.f ) )
								: float3( 0.f );
	const float rAMax = bDiv( rA, max( 0.52f, 1.f - curOvalA ) );
	const float rAMin = rA * ( 1.f - maxOval );
	const float rAMargin = rAMax + margin;
	const float3 minA = min( a0, a1 ) - float3( rAMargin );
	const float3 maxA = max( a0, a1 ) + float3( rAMargin );

	float3 shift = float3( 0.f );
	float shiftCount = 0.f;
	float bestTargetOval = 0.f;
	uint bestJ = 0xFFFFFFFFu;
	float3 bestNormal = self.contactNormalAndOval.xyz;

	for ( uint j = lane; j < n; j += simdW ) {
		if ( j == cid ) {
			continue;
		}
		const uint4 metaB = inCapsules[j].meta;
		if ( ( metaB.w & GpuMuscleFlagAllowContactResolve ) == 0u || ( grpA & metaB.z ) == 0u ) {
			continue;
		}
		const float4 bp0 = inCapsules[j].p0AndRestRadiusCm;
		const float4 bp1 = inCapsules[j].p1AndLiveRadiusCm;
		const float4 bNormOval = inCapsules[j].contactNormalAndOval;
		const float3 b0 = bp0.xyz;
		const float3 b1 = bp1.xyz;
		const float rB = max( 0.05f, bp1.w );
		const float rBMax = bDiv( rB, max( 0.52f, 1.f - clamp( bNormOval.w, 0.f, 0.48f ) ) );
		const float3 minB = min( b0, b1 ) - float3( rBMax );
		const float3 maxB = max( b0, b1 ) + float3( rBMax );
		if ( any( maxA < minB ) || any( maxB < minA ) ) {
			continue;
		}

		float3 cA = float3( 0.f );
		float3 cB = float3( 0.f );
		closestPointsSegmentSegment( a0, a1, b0, b1, cA, cB );
		const float3 diff = cA - cB;
		const float dist = bLen3( diff );
		const float3 fallbackDir = ( cid < j ) ? float3( 1.f, 0.f, 0.f ) : float3( -1.f, 0.f, 0.f );
		const float3 nDir = ( dist > 1e-3f ) ? ( diff * bDiv( 1.f, dist ) ) : fallbackDir;
		const float rAEff = evalOvalizedCrossSectionRadius( rA, nDir, self.contactNormalAndOval );
		const float rBEff = evalOvalizedCrossSectionRadius( rB, nDir, bNormOval );
		const float targetDist = rAEff + rBEff + margin;
		if ( dist < targetDist ) {
			const float pen = targetDist - dist;
			const float compB = clamp( inCapsules[j].tissueParams.x, 0.05f, 1.0f );
			const float shareA = bDiv( compA, max( 1e-4f, compA + compB ) );
			const float penA = pen * shareA;
			const bool canFlatten =
				( maxOval > 1e-5f ) && ( curOvalA <= 1e-4f || abs( bDot3( nDir, curNormA ) ) > 0.85f );
			const float flattenRoom = canFlatten ? max( 0.f, rAEff - rAMin ) : 0.f;
			const float flattenA = min( penA, flattenRoom );
			const float shiftA = penA - flattenA;
			if ( shiftA > 0.f ) {
				shift += nDir * shiftA;
				shiftCount += 1.f;
			}
			const float targetOval =
				( flattenA > 0.f ) ? clamp( 1.f - bDiv( rAEff - flattenA, rA ), 0.f, maxOval ) : 0.f;
			if ( targetOval > bestTargetOval ) {
				bestTargetOval = targetOval;
				bestJ = j;
				bestNormal = nDir;
			}
		}
	}

	const float totalShiftCount = simd_sum( shiftCount );
	const float3 totalShift = float3( simd_sum( shift.x ), simd_sum( shift.y ), simd_sum( shift.z ) );
	const float globalMaxOval = simd_max( bestTargetOval );
	const uint candJ = ( bestTargetOval > 0.f && bestTargetOval == globalMaxOval ) ? bestJ : 0xFFFFFFFFu;
	const uint winJ = simd_min( candJ );
	const uint winLane = simd_min( ( candJ == winJ ) ? lane : 32u );
	const ushort bLane = ushort( min( winLane, 31u ) );
	const float3 winNorm = float3( simd_broadcast( bestNormal.x, bLane ), simd_broadcast( bestNormal.y, bLane ),
								   simd_broadcast( bestNormal.z, bLane ) );

	if ( lane == 0u ) {
		if ( totalShiftCount > 0.f ) {
			const float3 s = totalShift * bDiv( 1.f, totalShiftCount );
			const float3 newA0 = a0 + s;
			const float3 newA1 = a1 + s;
			self.p0AndRestRadiusCm = float4( newA0, self.p0AndRestRadiusCm.w );
			self.p1AndLiveRadiusCm = float4( newA1, self.p1AndLiveRadiusCm.w );
		}
		if ( globalMaxOval > curOvalA ) {
			self.contactNormalAndOval = float4( winNorm, globalMaxOval );
		}
		outCapsules[cid] = self;
	}
}

// Pass 1 (Fused On-Chip Threadgroup Fast Path for <= 256 compartments):
// Compact SoA threadgroup layout (~27 KiB) + strided load/update loops runs all
// `p.contactSolverIterations` Jacobi sweeps in ONE dispatch for any threadgroup size!
// Precondition: use `gpuResolveMuscleContactsSimdKernel` when compartmentCount > 256.
kernel void gpuResolveMuscleContactsFusedKernel( const device GpuMuscleCapsuleState* inCapsules [[buffer( 0 )]],
												 device GpuMuscleCapsuleState* outCapsules [[buffer( 1 )]],
												 constant GpuBioDispatchParams& p [[buffer( 2 )]],
												 uint tid [[thread_index_in_threadgroup]],
												 uint tgSize [[threads_per_threadgroup]] ) {
	threadgroup float4 tgP0[256];
	threadgroup float4 tgP1[256];
	threadgroup packed_float3 tgMin[256];
	threadgroup packed_float3 tgMax[256];
	threadgroup uint tgGrp[256];
	threadgroup float tgComp[256];
	threadgroup float4 tgNormOval[256];
	threadgroup packed_float3 tgDelta[256];
	threadgroup float4 tgNextNormOval[256];

	const uint n = min( p.compartmentCount, 256u );
	for ( uint i = tid; i < n; i += tgSize ) {
		const GpuMuscleCapsuleState s = inCapsules[i];
		const bool allow = ( s.meta.w & GpuMuscleFlagAllowContactResolve ) != 0u;
		const uint grp = allow ? s.meta.z : 0u;
		const float comp = clamp( s.tissueParams.x, 0.05f, 1.0f );
		const float3 a0 = s.p0AndRestRadiusCm.xyz;
		const float3 a1 = s.p1AndLiveRadiusCm.xyz;
		const float rA = max( 0.05f, s.p1AndLiveRadiusCm.w );
		const float rAMax = rA / max( 0.52f, 1.f - clamp( s.contactNormalAndOval.w, 0.f, 0.48f ) );
		tgP0[i] = s.p0AndRestRadiusCm;
		tgP1[i] = s.p1AndLiveRadiusCm;
		tgMin[i] = packed_float3( min( a0, a1 ) - float3( rAMax ) );
		tgMax[i] = packed_float3( max( a0, a1 ) + float3( rAMax ) );
		tgGrp[i] = grp;
		tgComp[i] = comp;
		tgNormOval[i] = s.contactNormalAndOval;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint iters = max( 1u, p.contactSolverIterations );
	const float margin = p.contactMarginCm;
	const float maxOval = clamp( p.contactOvalizationMax, 0.f, 0.48f );

	for ( uint it = 0u; it < iters; ++it ) {
		for ( uint i = tid; i < n; i += tgSize ) {
			const uint myGrp = tgGrp[i];
			const float4 curNormOval = tgNormOval[i];
			if ( myGrp == 0u ) {
				tgDelta[i] = packed_float3( 0.f );
				tgNextNormOval[i] = curNormOval;
				continue;
			}
			const float4 p0i = tgP0[i];
			const float4 p1i = tgP1[i];
			const float3 a0 = p0i.xyz;
			const float3 a1 = p1i.xyz;
			const float rA = max( 0.05f, p1i.w );
			const float myComp = tgComp[i];
			const float curOvalA = clamp( curNormOval.w, 0.f, 0.48f );
			const float3 curNormA =
				( curOvalA > 1e-4f ) ? bSafeNormalize( curNormOval.xyz, float3( 1.f, 0.f, 0.f ) ) : float3( 0.f );
			const float rAMin = rA * ( 1.f - maxOval );
			const float3 minA = float3( tgMin[i] ) - float3( margin );
			const float3 maxA = float3( tgMax[i] ) + float3( margin );

			float3 shift = float3( 0.f );
			float3 strongestNormal = curNormOval.xyz;
			float bestTargetOval = 0.f;
			float shiftCount = 0.f;

			for ( uint j = 0u; j < n; ++j ) {
				if ( j == i || ( myGrp & tgGrp[j] ) == 0u ) {
					continue;
				}
				const float3 minB = float3( tgMin[j] );
				const float3 maxB = float3( tgMax[j] );
				if ( any( maxA < minB ) || any( maxB < minA ) ) {
					continue;
				}
				const float4 bp0 = tgP0[j];
				const float4 bp1 = tgP1[j];
				const float4 bNormOval = tgNormOval[j];
				const float rB = max( 0.05f, bp1.w );

				float3 cA = float3( 0.f );
				float3 cB = float3( 0.f );
				closestPointsSegmentSegment( a0, a1, bp0.xyz, bp1.xyz, cA, cB );
				const float3 diff = cA - cB;
				const float dist = bLen3( diff );
				const float3 fallbackDir = ( i < j ) ? float3( 1.f, 0.f, 0.f ) : float3( -1.f, 0.f, 0.f );
				const float3 nDir = ( dist > 1e-3f ) ? ( diff * bDiv( 1.f, dist ) ) : fallbackDir;
				const float rAEff = evalOvalizedCrossSectionRadius( rA, nDir, curNormOval );
				const float rBEff = evalOvalizedCrossSectionRadius( rB, nDir, bNormOval );
				const float targetDist = rAEff + rBEff + margin;
				if ( dist < targetDist ) {
					const float pen = targetDist - dist;
					const float shareA = bDiv( myComp, max( 1e-4f, myComp + tgComp[j] ) );
					const float penA = pen * shareA;
					const bool canFlatten =
						( maxOval > 1e-5f ) && ( curOvalA <= 1e-4f || abs( bDot3( nDir, curNormA ) ) > 0.85f );
					const float flattenRoom = canFlatten ? max( 0.f, rAEff - rAMin ) : 0.f;
					const float flattenA = min( penA, flattenRoom );
					const float shiftA = penA - flattenA;
					if ( shiftA > 0.f ) {
						shift += nDir * shiftA;
						shiftCount += 1.f;
					}
					const float targetOval =
						( flattenA > 0.f ) ? clamp( 1.f - bDiv( rAEff - flattenA, rA ), 0.f, maxOval ) : 0.f;
					if ( targetOval > bestTargetOval ) {
						bestTargetOval = targetOval;
						strongestNormal = nDir;
					}
				}
			}

			tgDelta[i] =
				( shiftCount > 0.f ) ? packed_float3( shift * bDiv( 1.f, shiftCount ) ) : packed_float3( 0.f );
			tgNextNormOval[i] =
				( bestTargetOval > curOvalA ) ? float4( strongestNormal, bestTargetOval ) : curNormOval;
		}

		threadgroup_barrier( mem_flags::mem_threadgroup );
		for ( uint i = tid; i < n; i += tgSize ) {
			const float3 s = float3( tgDelta[i] );
			const float4 nextNO = tgNextNormOval[i];
			const bool moved = ( s.x != 0.f || s.y != 0.f || s.z != 0.f );
			const bool ovalChanged = ( nextNO.w != tgNormOval[i].w );
			if ( moved || ovalChanged ) {
				const float4 p0i = tgP0[i];
				const float4 p1i = tgP1[i];
				const float3 newA0 = p0i.xyz + s;
				const float3 newA1 = p1i.xyz + s;
				const float rA = max( 0.05f, p1i.w );
				const float rAMax = rA / max( 0.52f, 1.f - clamp( nextNO.w, 0.f, 0.48f ) );
				tgP0[i] = float4( newA0, p0i.w );
				tgP1[i] = float4( newA1, p1i.w );
				tgMin[i] = packed_float3( min( newA0, newA1 ) - float3( rAMax ) );
				tgMax[i] = packed_float3( max( newA0, newA1 ) + float3( rAMax ) );
			}
			tgNormOval[i] = nextNO;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	for ( uint i = tid; i < n; i += tgSize ) {
		GpuMuscleCapsuleState res = inCapsules[i];
		res.p0AndRestRadiusCm = tgP0[i];
		res.p1AndLiveRadiusCm = tgP1[i];
		res.contactNormalAndOval = tgNormOval[i];
		outCapsules[i] = res;
	}
	for ( uint i = 256u + tid; i < p.compartmentCount; i += tgSize ) {
		outCapsules[i] = inCapsules[i];
	}
}

// Pass 2A: Vertex-parallel volumetric muscle bulge, taut tendon pop, bone-landmark skin slide & blush.
// Evaluates each vertex ONCE (3x less ALU & 3x fewer memory reads than redundant neighbor re-eval!).
kernel void gpuDeformMuscleFasciaPositionsKernel( const device GpuBioSkinVertexInput* inVerts [[buffer( 0 )]],
												  const device GpuBioSkinTopology* inTopo [[buffer( 1 )]],
												  const device GpuMuscleCapsuleState* resolvedCapsules
												  [[buffer( 2 )]],
												  const device GpuBoneLandmark* landmarks [[buffer( 3 )]],
												  device GpuBioSkinVertexOutput* outVerts [[buffer( 4 )]],
												  constant GpuBioDispatchParams& p [[buffer( 5 )]],
												  uint vid [[thread_position_in_grid]] ) {
	if ( vid >= p.vertexCount ) {
		return;
	}

	const GpuBioSkinVertexInput v = inVerts[vid];
	const GpuBioSkinTopology topo = inTopo[vid];
	const float3 baseNorm = bSafeNormalize( v.posedNormAndSlideMask.xyz, float3( 0.f, 0.f, 1.f ) );

	float3 defPos = float3( 0.f );
	float blush = 0.f;
	float tendonPop = 0.f;
	float boneSlideCm = 0.f;
	float muscleBulgeCm = 0.f;
	deformBioSkinVertexCore( v, topo, resolvedCapsules, landmarks, p, defPos, blush, tendonPop, boneSlideCm,
							 muscleBulgeCm );

	GpuBioSkinVertexOutput outV;
	outV.posAndMicroStrain = float4( defPos, 1.f );
	outV.normAndWrinkle = float4( baseNorm, 0.f );
	outV.surfaceSignals = float4( blush, tendonPop, boneSlideCm, muscleBulgeCm );
	outVerts[vid] = outV;
}

// Pass 2B: L2-cache-hot neighbor edge-strain micro-wrinkle & recomputed normal pass (0 capsule/landmark
// reads!).
kernel void gpuComputeBioStrainNormalsKernel( const device GpuBioSkinTopology* inTopo [[buffer( 0 )]],
											  device GpuBioSkinVertexOutput* ioVerts [[buffer( 1 )]],
											  constant GpuBioDispatchParams& p [[buffer( 2 )]],
											  uint vid [[thread_position_in_grid]] ) {
	if ( vid >= p.vertexCount || ( p.flags & GpuBioFlagEdgeStrainWrinkles ) == 0u ) {
		return;
	}

	const uint nA = inTopo[vid].neighborA;
	const uint nB = inTopo[vid].neighborB;
	const float restA = inTopo[vid].restLenA;
	const float restB = inTopo[vid].restLenB;
	const bool hasA = ( nA < p.vertexCount && restA > 1e-5f );
	const bool hasB = ( nB < p.vertexCount && restB > 1e-5f );
	if ( !hasA && !hasB ) {
		return;
	}

	const float3 defPos = ioVerts[vid].posAndMicroStrain.xyz;
	const float3 baseNorm = ioVerts[vid].normAndWrinkle.xyz;

	float3 posA = defPos;
	float3 posB = defPos;
	float strainSum = 0.f;
	float strainCnt = 0.f;
	if ( hasA ) {
		posA = ioVerts[nA].posAndMicroStrain.xyz;
		strainSum += bDiv( bLen3( posA - defPos ), restA );
		strainCnt += 1.f;
	}
	if ( hasB ) {
		posB = ioVerts[nB].posAndMicroStrain.xyz;
		strainSum += bDiv( bLen3( posB - defPos ), restB );
		strainCnt += 1.f;
	}

	float microStrain = 1.f;
	float wrinkle = 0.f;
	if ( strainCnt > 0.f ) {
		microStrain = bDiv( strainSum, strainCnt );
		wrinkle = evalBioWrinkleFromStrain( microStrain, p.wrinkleCompressRange, p.wrinkleStretchRange );
	}

	float3 defNorm = baseNorm;
	if ( hasA && hasB ) {
		defNorm = recomputeDeformedBioNormal( baseNorm, defPos, posA, posB, p.normalRecomputeBlend );
	}

	ioVerts[vid].posAndMicroStrain.w = microStrain;
	ioVerts[vid].normAndWrinkle = float4( defNorm, wrinkle );
}

// Single-pass convenience entry point retained for standalone callers.
kernel void gpuDeformMuscleFasciaSkinKernel( const device GpuBioSkinVertexInput* inVerts [[buffer( 0 )]],
											 const device GpuBioSkinTopology* inTopo [[buffer( 1 )]],
											 const device GpuMuscleCapsuleState* resolvedCapsules
											 [[buffer( 2 )]],
											 const device GpuBoneLandmark* landmarks [[buffer( 3 )]],
											 device GpuBioSkinVertexOutput* outVerts [[buffer( 4 )]],
											 constant GpuBioDispatchParams& p [[buffer( 5 )]],
											 uint vid [[thread_position_in_grid]] ) {
	if ( vid >= p.vertexCount ) {
		return;
	}

	const GpuBioSkinVertexInput v = inVerts[vid];
	const GpuBioSkinTopology topo = inTopo[vid];
	const float3 baseNorm = bSafeNormalize( v.posedNormAndSlideMask.xyz, float3( 0.f, 0.f, 1.f ) );

	float3 defPos = float3( 0.f );
	float blush = 0.f;
	float tendonPop = 0.f;
	float boneSlideCm = 0.f;
	float muscleBulgeCm = 0.f;
	deformBioSkinVertexCore( v, topo, resolvedCapsules, landmarks, p, defPos, blush, tendonPop, boneSlideCm,
							 muscleBulgeCm );

	float microStrain = 1.f;
	float wrinkle = 0.f;
	float3 defNorm = baseNorm;
	const bool hasA = ( topo.neighborA < p.vertexCount && topo.restLenA > 1e-5f );
	const bool hasB = ( topo.neighborB < p.vertexCount && topo.restLenB > 1e-5f );

	if ( ( p.flags & GpuBioFlagEdgeStrainWrinkles ) != 0u && ( hasA || hasB ) ) {
		float3 posA = defPos;
		float3 posB = defPos;
		float strainSum = 0.f;
		float strainCnt = 0.f;
		if ( hasA ) {
			float d1 = 0.f, d2 = 0.f, d3 = 0.f, d4 = 0.f;
			deformBioSkinVertexCore( inVerts[topo.neighborA], inTopo[topo.neighborA], resolvedCapsules,
									 landmarks, p, posA, d1, d2, d3, d4 );
			strainSum += bLen3( posA - defPos ) / topo.restLenA;
			strainCnt += 1.f;
		}
		if ( hasB ) {
			float d1 = 0.f, d2 = 0.f, d3 = 0.f, d4 = 0.f;
			deformBioSkinVertexCore( inVerts[topo.neighborB], inTopo[topo.neighborB], resolvedCapsules,
									 landmarks, p, posB, d1, d2, d3, d4 );
			strainSum += bLen3( posB - defPos ) / topo.restLenB;
			strainCnt += 1.f;
		}
		if ( strainCnt > 0.f ) {
			microStrain = strainSum / strainCnt;
			wrinkle = evalBioWrinkleFromStrain( microStrain, p.wrinkleCompressRange, p.wrinkleStretchRange );
		}
		if ( hasA && hasB ) {
			defNorm = recomputeDeformedBioNormal( baseNorm, defPos, posA, posB, p.normalRecomputeBlend );
		}
	}

	GpuBioSkinVertexOutput outV;
	outV.posAndMicroStrain = float4( defPos, microStrain );
	outV.normAndWrinkle = float4( defNorm, wrinkle );
	outV.surfaceSignals = float4( blush, tendonPop, boneSlideCm, muscleBulgeCm );
	outVerts[vid] = outV;
}
