#include <metal_stdlib>
#ifndef ORRA_RIGGING_FRONTIER_GPU_SKINNING_AND_MICRO_DEFORM_H
#include "GpuSkinningAndMicroDeform.h"
#endif

using namespace metal;
using namespace engine::rigging::frontier;
using namespace engine::rigging::frontier::skin_detail;

// ============================================================================
// Split Two-Pass 40-Core Metal Compute Skinning + Micro-Deformation Kernels
//
// Eliminates 3x redundant vertex skinning (matching GpuMuscleFasciaSkin.metal):
//   - Pass A (`gpuSkinVertexPositionsKernel`):
//       1. Per-vertex sparse RBF corrective delta accumulation (zero scatter!)
//       2. Antipodal-corrected Dual-Quaternion Skinning (DQS) blended smoothly
//          with affine LBS across configurable 4/8/12/16+ bone influences!
//       3. Analytical limb-to-limb / skin-to-garment self-contact plane
//          flattening + volume-preserving lateral soft-tissue bulge!
//       Evaluates every vertex ONCE into `outVerts`.
//   - Pass B (`gpuSkinEdgeStrainWrinklesKernel`, same compute encoder after
//     `MTLBarrierScopeBuffers`):
//       Reads L2-cache-hot already-skinned neighbor positions from `ioVerts`
//       with ZERO bone/RBF/contact reads -> exact edge-strain & wrinkle map!
//   - Standalone single-pass convenience entry point `gpuSkinAndMicroDeformKernel`
//     retained for legacy single-dispatch callers.
// ============================================================================

inline void deformSkinVertexCore( uint vid, const device GpuSkinVertexInput* inVerts,
								  const device GpuSkinVertexEdgeCorr* inEdgeCorr,
								  const device GpuSkinInfluenceEntry* extraInfluences,
								  const device GpuBoneSkinTransform* bones,
								  const device GpuRbfVertexDelta* rbfDeltas, const device float* rbfWeights,
								  const device GpuSelfContactPair* contactPairs,
								  constant GpuSkinDispatchParams& p, bool evalNormal, thread float3& outPos,
								  thread float3& outNorm ) {
	const GpuSkinVertexInput v = inVerts[vid];
	const GpuSkinVertexEdgeCorr ec = inEdgeCorr[vid];

	// 1. Pose-space sparse RBF corrective deltas (zero scatter, per-vertex gather).
	float3 restPos = v.posAndDqsWeight.xyz;
	const float3 restNorm = evalNormal ? v.normAndThickness.xyz : float3( 0.f, 0.f, 1.f );
	const uint effRbfTargets = min( p.rbfTargetCount, p.rbfWeightCount );
	if ( ( p.flags & GpuSkinFlagEnableRbfDeltas ) != 0u && ec.corrCount > 0u && effRbfTargets > 0u ) {
		const uint endIdx = safeSliceEnd( ec.corrOffset, ec.corrCount, p.rbfDeltaBufferLen );
		for ( uint k = ec.corrOffset; k < endIdx; ++k ) {
			const GpuRbfVertexDelta d = rbfDeltas[k];
			if ( d.targetId < effRbfTargets ) {
				const float w = rbfWeights[d.targetId] * p.rbfWeightScale;
				restPos += float3( d.dx, d.dy, d.dz ) * w;
			}
		}
	}

	// 2. Hybrid Antipodal-Corrected Dual-Quaternion Skinning (DQS) / LBS (4 inline + arbitrary overflow!).
	float3 defPos = float3( 0.f );
	float3 defNorm = restNorm;
	const float dqsBlend = v.posAndDqsWeight.w * p.globalDqsBlend;
	const bool forceLbs = ( p.flags & GpuSkinFlagForcePureLbs ) != 0u;
	evalHybridDqsLbs( restPos, restNorm, dqsBlend, v.packedSkin, ec.extraInfOffset, ec.extraInfCount,
					  p.maxBoneInfluences, p.extraInfBufferLen, extraInfluences, bones, p.boneCount, forceLbs,
					  evalNormal, defPos, defNorm );

	// 3. Analytical Limb-to-Limb / Skin-to-Garment Self-Contact Flattening & Lateral Bulge.
	if ( ( p.flags & GpuSkinFlagEnableSelfContact ) != 0u && p.contactPairCount > 0u ) {
		applySelfContactPairs( ec.contactRegionId, ec.bulgeCompliance, contactPairs, p.contactPairCount,
							   p.haloWidthFraction, p.contactNormalBlend, evalNormal, defPos, defNorm );
	}

	outPos = defPos;
	if ( evalNormal ) {
		outNorm = defNorm;
	}
}

// Pass A: Skin every vertex position + normal ONCE (3x less ALU & RBF/bone gathers than neighbor re-eval!).
kernel void gpuSkinVertexPositionsKernel( const device GpuSkinVertexInput* inVerts [[buffer( 0 )]],
										  const device GpuSkinVertexEdgeCorr* inEdgeCorr [[buffer( 1 )]],
										  const device GpuBoneSkinTransform* bones [[buffer( 2 )]],
										  const device GpuRbfVertexDelta* rbfDeltas [[buffer( 3 )]],
										  const device float* rbfWeights [[buffer( 4 )]],
										  const device GpuSelfContactPair* contactPairs [[buffer( 5 )]],
										  device GpuSkinVertexOutput* outVerts [[buffer( 6 )]],
										  constant GpuSkinDispatchParams& p [[buffer( 7 )]],
										  const device GpuSkinInfluenceEntry* extraInfluences [[buffer( 8 )]],
										  uint vid [[thread_position_in_grid]] ) {
	if ( vid >= p.vertexCount ) {
		return;
	}

	float3 defPos = float3( 0.f );
	float3 defNorm = float3( 0.f, 0.f, 1.f );
	deformSkinVertexCore( vid, inVerts, inEdgeCorr, extraInfluences, bones, rbfDeltas, rbfWeights, contactPairs,
						  p, true, defPos, defNorm );

	GpuSkinVertexOutput outV;
	outV.posAndEdgeStrain = float4( defPos, 1.f );
	outV.normAndWrinkle = float4( defNorm, 0.f );
	outVerts[vid] = outV;
}

// Pass B: L2-cache-hot neighbor edge-strain, symmetric deformed surface normals & micro-wrinkle pass
// (0 bone/RBF/contact reads!).
kernel void gpuSkinEdgeStrainWrinklesKernel( const device GpuSkinVertexEdgeCorr* inEdgeCorr [[buffer( 0 )]],
											 device GpuSkinVertexOutput* ioVerts [[buffer( 1 )]],
											 constant GpuSkinDispatchParams& p [[buffer( 2 )]],
											 uint vid [[thread_position_in_grid]] ) {
	if ( vid >= p.vertexCount || ( p.flags & GpuSkinFlagEnableEdgeStrain ) == 0u ) {
		return;
	}

	const GpuSkinVertexEdgeCorr ec = inEdgeCorr[vid];
	const bool hasA = ( ec.neighborA < p.vertexCount && ec.restLenA > 1e-5f );
	const bool hasB = ( ec.neighborB < p.vertexCount && ec.restLenB > 1e-5f );
	if ( !hasA && !hasB ) {
		return;
	}

	const float3 defPos = ioVerts[vid].posAndEdgeStrain.xyz;
	const float3 baseNorm = ioVerts[vid].normAndWrinkle.xyz;
	float3 posA = defPos;
	float3 posB = defPos;
	float strainSum = 0.f;
	float strainCount = 0.f;
	if ( hasA ) {
		posA = ioVerts[ec.neighborA].posAndEdgeStrain.xyz;
		strainSum += length( posA - defPos ) / ec.restLenA;
		strainCount += 1.f;
	}
	if ( hasB ) {
		posB = ioVerts[ec.neighborB].posAndEdgeStrain.xyz;
		strainSum += length( posB - defPos ) / ec.restLenB;
		strainCount += 1.f;
	}
	if ( strainCount > 0.f ) {
		const float edgeStrain = strainSum / strainCount;
		const float wrinkleFactor =
			computeWrinkleFactorFromStrain( edgeStrain, p.wrinkleCompressRange, p.wrinkleStretchRange );
		float3 defNorm = baseNorm;
		if ( hasA && hasB ) {
			defNorm = recomputeDeformedSkinNormal( baseNorm, defPos, posA, posB, p.contactNormalBlend );
		}
		ioVerts[vid].posAndEdgeStrain.w = edgeStrain;
		ioVerts[vid].normAndWrinkle = float4( defNorm, wrinkleFactor );
	}
}

// Single-pass convenience entry point retained for standalone callers.
kernel void gpuSkinAndMicroDeformKernel( const device GpuSkinVertexInput* inVerts [[buffer( 0 )]],
										 const device GpuSkinVertexEdgeCorr* inEdgeCorr [[buffer( 1 )]],
										 const device GpuBoneSkinTransform* bones [[buffer( 2 )]],
										 const device GpuRbfVertexDelta* rbfDeltas [[buffer( 3 )]],
										 const device float* rbfWeights [[buffer( 4 )]],
										 const device GpuSelfContactPair* contactPairs [[buffer( 5 )]],
										 device GpuSkinVertexOutput* outVerts [[buffer( 6 )]],
										 constant GpuSkinDispatchParams& p [[buffer( 7 )]],
										 const device GpuSkinInfluenceEntry* extraInfluences [[buffer( 8 )]],
										 uint vid [[thread_position_in_grid]] ) {
	if ( vid >= p.vertexCount ) {
		return;
	}

	float3 defPos = float3( 0.f );
	float3 defNorm = float3( 0.f, 0.f, 1.f );
	deformSkinVertexCore( vid, inVerts, inEdgeCorr, extraInfluences, bones, rbfDeltas, rbfWeights, contactPairs,
						  p, true, defPos, defNorm );

	float edgeStrain = 1.f;
	float wrinkleFactor = 0.f;
	if ( ( p.flags & GpuSkinFlagEnableEdgeStrain ) != 0u ) {
		const GpuSkinVertexEdgeCorr ec = inEdgeCorr[vid];
		const bool hasA = ( ec.neighborA < p.vertexCount && ec.restLenA > 1e-5f );
		const bool hasB = ( ec.neighborB < p.vertexCount && ec.restLenB > 1e-5f );
		float3 posA = defPos;
		float3 posB = defPos;
		float strainSum = 0.f;
		float strainCount = 0.f;
		if ( hasA ) {
			float3 dummyNormA = float3( 0.f, 0.f, 1.f );
			deformSkinVertexCore( ec.neighborA, inVerts, inEdgeCorr, extraInfluences, bones, rbfDeltas,
								  rbfWeights, contactPairs, p, false, posA, dummyNormA );
			strainSum += length( posA - defPos ) / ec.restLenA;
			strainCount += 1.f;
		}
		if ( hasB ) {
			float3 dummyNormB = float3( 0.f, 0.f, 1.f );
			deformSkinVertexCore( ec.neighborB, inVerts, inEdgeCorr, extraInfluences, bones, rbfDeltas,
								  rbfWeights, contactPairs, p, false, posB, dummyNormB );
			strainSum += length( posB - defPos ) / ec.restLenB;
			strainCount += 1.f;
		}
		if ( strainCount > 0.f ) {
			edgeStrain = strainSum / strainCount;
			wrinkleFactor =
				computeWrinkleFactorFromStrain( edgeStrain, p.wrinkleCompressRange, p.wrinkleStretchRange );
		}
		if ( hasA && hasB ) {
			defNorm = recomputeDeformedSkinNormal( defNorm, defPos, posA, posB, p.contactNormalBlend );
		}
	}

	GpuSkinVertexOutput outV;
	outV.posAndEdgeStrain = float4( defPos, edgeStrain );
	outV.normAndWrinkle = float4( defNorm, wrinkleFactor );
	outVerts[vid] = outV;
}
