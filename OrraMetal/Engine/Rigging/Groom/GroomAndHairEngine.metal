#include <metal_stdlib>
#ifndef ORRA_ENGINE_RIGGING_GROOM_GROOM_AND_HAIR_ENGINE_H
#include "GroomAndHairEngine.h"
#endif

using namespace metal;
using namespace engine::rigging::groom;
using namespace engine::rigging::groom::groom_detail;

// ============================================================================
// Apple Silicon Metal 3.1 Compute Kernels for OrraMetal GroomAndHairEngine:
//   - groomClearClumpsAndVoxels / groomBuildClumpsAndVoxels / groomFinalizeClumps
//   - groomStepGuidePhysics           (Cosserat/XPBD + wetness clumping + capsule & voxel collision)
//   - groomInterpolateRenderedStrands (Barycentric / Clump-Helix expansion + Bishop frame)
//   - groomClearFomShadows / groomAccumulateFomShadows / groomFinalizeFomShadows (4-Harmonic FOM)
//   - groomEvalDualScatterShading     (4-Harmonic FOM transmittance + Marschner Dual-Scattering)
// ============================================================================

inline void groomAtomicMinFloat( device atomic_int* addr, float candidate ) {
	if ( !isfinite( candidate ) ) {
		return;
	}
	// FOM depth01 is strictly non-negative in [0, 1] (sign bit 0), so signed int32 ordering matches float ordering.
	const int32_t bits = static_cast<int32_t>( as_type<uint32_t>( gMax( candidate, 0.0f ) ) & 0x7FFFFFFFu );
	atomic_fetch_min_explicit( addr, bits, memory_order_relaxed );
}

// ----------------------------------------------------------------------------
// Pass 0a: Clear per-clump centroid table & 3D self-collision voxel density grid
// ----------------------------------------------------------------------------
kernel void groomClearClumpsAndVoxels( device GroomClumpCentroidGpu* clumpCentroids [[buffer( 0 )]],
									   device GroomVoxelCellGpu* voxelGrid [[buffer( 1 )]],
									   constant GroomSimUniforms& u [[buffer( 2 )]],
									   constant GroomShadingParamsGpu& sp [[buffer( 3 )]],
									   uint tid [[thread_position_in_grid]] ) {
	const uint clumpSlots = sp.clumpCount * u.maxVertsPerStrand;
	if ( tid < clumpSlots ) {
		GroomClumpCentroidGpu zeroClump;
		zeroClump.posX = 0.0f;
		zeroClump.posY = 0.0f;
		zeroClump.posZ = 0.0f;
		zeroClump.weightSum = 0.0f;
		clumpCentroids[tid] = zeroClump;
	}
	const uint voxDim = u.voxelGridDim;
	const uint voxSlots = voxDim * voxDim * voxDim;
	if ( tid < voxSlots ) {
		GroomVoxelCellGpu zeroVox;
		zeroVox.sumPosX = 0.0f;
		zeroVox.sumPosY = 0.0f;
		zeroVox.sumPosZ = 0.0f;
		zeroVox.density = 0.0f;
		voxelGrid[tid] = zeroVox;
	}
}

// ----------------------------------------------------------------------------
// Pass 0b: Scatter guide vertices into clump centroids & 3D self-collision grid
// Uses lock-free commutative int32 fixed-point atomics for bit-exact CPU<->GPU parity.
// ----------------------------------------------------------------------------
kernel void groomBuildClumpsAndVoxels( device const GroomStrandVertexGpu* vertices [[buffer( 0 )]],
									   device const GroomGuideHeaderGpu* headers [[buffer( 1 )]],
									   device atomic_int* clumpAtomic [[buffer( 2 )]],
									   device atomic_int* voxelAtomic [[buffer( 3 )]],
									   constant GroomSimUniforms& u [[buffer( 4 )]],
									   constant GroomShadingParamsGpu& sp [[buffer( 5 )]],
									   uint guideIdx [[thread_position_in_grid]] ) {
	if ( guideIdx >= u.guideCount ) {
		return;
	}
	const GroomGuideHeaderGpu hdr = headers[guideIdx];
	const uint vc = hdr.vertexCount;
	const uint base = hdr.firstVertex;
	const bool doClump = ( u.flags & kGroomFlagWetnessClumping ) != 0u && hdr.clumpId < sp.clumpCount;
	const bool doVoxel = ( u.flags & kGroomFlagSelfCollision ) != 0u && u.voxelGridDim >= 2u;
	if ( !doClump && !doVoxel ) {
		return;
	}
	const GroomF3 boundsCenter = makeF3( u.groomBoundsCenterX, u.groomBoundsCenterY, u.groomBoundsCenterZ );
	const float invRad = 1.0f / gMax( u.groomBoundsRadiusM, 1.0e-5f );

	for ( uint k = 1u; k < vc; ++k ) {
		const GroomStrandVertexGpu v = vertices[base + k];
		const int32_t qx = groomQuantizeCoordOffset( v.posX, boundsCenter.x, invRad );
		const int32_t qy = groomQuantizeCoordOffset( v.posY, boundsCenter.y, invRad );
		const int32_t qz = groomQuantizeCoordOffset( v.posZ, boundsCenter.z, invRad );
		if ( doClump && k < u.maxVertsPerStrand ) {
			const uint cBase = ( hdr.clumpId * u.maxVertsPerStrand + k ) * 4u;
			atomic_fetch_add_explicit( clumpAtomic + cBase + 0u, qx, memory_order_relaxed );
			atomic_fetch_add_explicit( clumpAtomic + cBase + 1u, qy, memory_order_relaxed );
			atomic_fetch_add_explicit( clumpAtomic + cBase + 2u, qz, memory_order_relaxed );
			atomic_fetch_add_explicit( clumpAtomic + cBase + 3u, 1, memory_order_relaxed );
		}
		if ( doVoxel ) {
			uint32_t vx = 0u;
			uint32_t vy = 0u;
			uint32_t vz = 0u;
			if ( groomWorldToVoxelCoord( groomVertexPos( v ), boundsCenter, u.groomBoundsRadiusM, u.voxelGridDim, vx,
										   vy, vz ) ) {
				const uint vBase = groomVoxelLinearIdx( vx, vy, vz, u.voxelGridDim ) * 4u;
				atomic_fetch_add_explicit( voxelAtomic + vBase + 0u, qx, memory_order_relaxed );
				atomic_fetch_add_explicit( voxelAtomic + vBase + 1u, qy, memory_order_relaxed );
				atomic_fetch_add_explicit( voxelAtomic + vBase + 2u, qz, memory_order_relaxed );
				atomic_fetch_add_explicit( voxelAtomic + vBase + 3u, 1, memory_order_relaxed );
			}
		}
	}
}

// ----------------------------------------------------------------------------
// Pass 0c: Dequantize fixed-point clump centroids & 3D voxel cells to IEEE-754 floats
// ----------------------------------------------------------------------------
kernel void groomFinalizeClumps( device int32_t* clumpRaw [[buffer( 0 )]],
								 device int32_t* voxelRaw [[buffer( 1 )]],
								 constant GroomSimUniforms& u [[buffer( 2 )]],
								 constant GroomShadingParamsGpu& sp [[buffer( 3 )]],
								 uint tid [[thread_position_in_grid]] ) {
	const GroomSimUniforms lu = u;
	const uint clumpSlots = sp.clumpCount * lu.maxVertsPerStrand;
	if ( tid < clumpSlots ) {
		const uint cBase = tid * 4u;
		const GroomClumpCentroidGpu c = groomDequantizeClumpCentroid(
			clumpRaw[cBase + 0u], clumpRaw[cBase + 1u], clumpRaw[cBase + 2u], clumpRaw[cBase + 3u], lu );
		clumpRaw[cBase + 0u] = as_type<int32_t>( c.posX );
		clumpRaw[cBase + 1u] = as_type<int32_t>( c.posY );
		clumpRaw[cBase + 2u] = as_type<int32_t>( c.posZ );
		clumpRaw[cBase + 3u] = as_type<int32_t>( c.weightSum );
	}
	const uint voxDim = lu.voxelGridDim;
	const uint voxSlots = voxDim * voxDim * voxDim;
	if ( tid < voxSlots ) {
		const uint vBase = tid * 4u;
		const GroomVoxelCellGpu cell = groomDequantizeVoxelCell(
			voxelRaw[vBase + 0u], voxelRaw[vBase + 1u], voxelRaw[vBase + 2u], voxelRaw[vBase + 3u], lu );
		voxelRaw[vBase + 0u] = as_type<int32_t>( cell.sumPosX );
		voxelRaw[vBase + 1u] = as_type<int32_t>( cell.sumPosY );
		voxelRaw[vBase + 2u] = as_type<int32_t>( cell.sumPosZ );
		voxelRaw[vBase + 3u] = as_type<int32_t>( cell.density );
	}
}

// ----------------------------------------------------------------------------
// Kernel 1: Guide Strand XPBD / Cosserat Physics + Wetness Clumping + Collision
// ----------------------------------------------------------------------------
kernel void groomStepGuidePhysics( device GroomStrandVertexGpu* vertices [[buffer( 0 )]],
								   device const GroomRestVertexGpu* restVertices [[buffer( 1 )]],
								   device const GroomGuideHeaderGpu* headers [[buffer( 2 )]],
								   device const GroomCollisionCapsuleGpu* capsules [[buffer( 3 )]],
								   device const GroomClumpCentroidGpu* clumpCentroids [[buffer( 4 )]],
								   device const GroomVoxelCellGpu* voxelGrid [[buffer( 5 )]],
								   constant GroomSimUniforms& u [[buffer( 6 )]],
								   constant GroomShadingParamsGpu& sp [[buffer( 7 )]],
								   uint guideIdx [[thread_position_in_grid]] ) {
	if ( guideIdx >= u.guideCount ) {
		return;
	}
	const GroomSimUniforms lu = u;
	const GroomShadingParamsGpu lsp = sp;
	groomStepSingleGuideStrand( guideIdx, lu, lsp, vertices, restVertices, headers, capsules, clumpCentroids,
								voxelGrid );
}

// ----------------------------------------------------------------------------
// Kernel 2: Barycentric / Clump-Helix Guide-to-Rendered-Strand Interpolation
// ----------------------------------------------------------------------------
kernel void groomInterpolateRenderedStrands( device const GroomStrandVertexGpu* guideVerts [[buffer( 0 )]],
											 device const GroomGuideHeaderGpu* headers [[buffer( 1 )]],
											 device GroomRenderedStrandVertexGpu* outVerts [[buffer( 2 )]],
											 constant GroomSimUniforms& u [[buffer( 3 )]],
											 constant GroomShadingParamsGpu& sp [[buffer( 4 )]],
											 constant uint32_t& maxExpandedVertices [[buffer( 5 )]],
											 uint rsIdx [[thread_position_in_grid]] ) {
	const uint totalRenderedStrands = u.guideCount * u.renderStrandsPerGuide;
	if ( rsIdx >= totalRenderedStrands ) {
		return;
	}
	const GroomSimUniforms lu = u;
	const GroomShadingParamsGpu lsp = sp;
	groomInterpolateSingleRenderedStrand( rsIdx, maxExpandedVertices, lu, lsp, guideVerts, headers, outVerts );
}

// ----------------------------------------------------------------------------
// Pass 3a: Clear 4-Harmonic Fourier Opacity Map (FOM) Shadow Grid
// ----------------------------------------------------------------------------
kernel void groomClearFomShadows( device GroomFomTexelGpu* fomGrid [[buffer( 0 )]],
								  constant GroomSimUniforms& u [[buffer( 1 )]],
								  uint tid [[thread_position_in_grid]] ) {
	const uint totalTexels = u.fomWidth * u.fomHeight;
	if ( tid >= totalTexels ) {
		return;
	}
	fomGrid[tid] = makeEmptyFomTexel();
}

// ----------------------------------------------------------------------------
// Kernel 3: Accumulate 4-Harmonic Fourier Opacity Map (FOM) Self-Shadowing
// Uses lock-free commutative int32 fixed-point atomics (zero FP32 CAS spin loops!)
// for deterministic bit-exact CPU <-> Metal 3.1 parity.
// ----------------------------------------------------------------------------
kernel void groomAccumulateFomShadows( device const GroomRenderedStrandVertexGpu* renderedVerts [[buffer( 0 )]],
									   device atomic_int* fomAtomic [[buffer( 1 )]],
									   constant GroomSimUniforms& u [[buffer( 2 )]],
									   constant GroomShadingParamsGpu& sp [[buffer( 3 )]],
									   constant uint32_t& activeRenderedVertexCount [[buffer( 4 )]],
									   uint vIdx [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( vIdx >= activeRenderedVertexCount || ( u.flags & kGroomFlagFomShadows ) == 0u ) {
		return;
	}
	const GroomRenderedStrandVertexGpu rv = renderedVerts[vIdx];
	if ( ( groomRenderFlags( rv ) & kGroomRenderFlagActive ) == 0u ) {
		return;
	}
	const GroomSimUniforms lu = u;
	float fxF = 0.0f;
	float fyF = 0.0f;
	float depth01 = 0.0f;
	if ( !groomProjectToFomLightSpaceContinuous( groomRenderWorldPos( rv ), lu, fxF, fyF, depth01 ) ) {
		return;
	}

	const GroomShadingParamsGpu lsp = sp;
	const float tau = groomComputeFomSampleTau( rv, lu, lsp );
	const float zF = 0.1f + 0.8f * gSaturate( depth01 );
	const float w1 = kGroomTwoPi * zF;
	const float w2 = 2.0f * w1;
	const float w3 = 3.0f * w1;
	const float twoTau = 2.0f * tau;
	const float c1 = gCos( w1 );
	const float s1 = gSin( w1 );
	const float c2 = gCos( w2 );
	const float s2 = gSin( w2 );
	const float c3 = gCos( w3 );
	const float s3 = gSin( w3 );

	// 2x2 bilinear FOM footprint splat using wait-free commutative int32 fixed-point atomics (zero CAS!).
	const uint32_t x0 = static_cast<uint32_t>( gFloor( fxF ) );
	const uint32_t y0 = static_cast<uint32_t>( gFloor( fyF ) );
	const uint32_t x1 = ( x0 + 1u < lu.fomWidth ) ? ( x0 + 1u ) : x0;
	const uint32_t y1 = ( y0 + 1u < lu.fomHeight ) ? ( y0 + 1u ) : y0;
	const float tx = ( x1 != x0 ) ? gSaturate( fxF - static_cast<float>( x0 ) ) : 0.0f;
	const float ty = ( y1 != y0 ) ? gSaturate( fyF - static_cast<float>( y0 ) ) : 0.0f;
	const uint32_t tapX[4] = { x0, x1, x0, x1 };
	const uint32_t tapY[4] = { y0, y0, y1, y1 };
	const float tapW[4] = {
		( 1.0f - tx ) * ( 1.0f - ty ),
		tx * ( 1.0f - ty ),
		( 1.0f - tx ) * ty,
		tx * ty,
	};

	for ( uint32_t t = 0u; t < 4u; ++t ) {
		const float wt = tapW[t];
		if ( wt <= 1.0e-5f ) {
			continue;
		}
		const float wTwoTau = twoTau * wt;
		const int32_t qA0 = groomQuantizeFomCoeff( wTwoTau );
		const int32_t qA1 = groomQuantizeFomCoeff( wTwoTau * c1 );
		const int32_t qB1 = groomQuantizeFomCoeff( wTwoTau * s1 );
		const int32_t qA2 = groomQuantizeFomCoeff( wTwoTau * c2 );
		const int32_t qB2 = groomQuantizeFomCoeff( wTwoTau * s2 );
		const int32_t qA3 = groomQuantizeFomCoeff( wTwoTau * c3 );
		const int32_t qB3 = groomQuantizeFomCoeff( wTwoTau * s3 );

		const uint texBase = ( tapY[t] * lu.fomWidth + tapX[t] ) * 8u;
		if ( qA0 != 0 ) {
			atomic_fetch_add_explicit( fomAtomic + texBase + 0u, qA0, memory_order_relaxed );
		}
		if ( qA1 != 0 ) {
			atomic_fetch_add_explicit( fomAtomic + texBase + 1u, qA1, memory_order_relaxed );
		}
		if ( qB1 != 0 ) {
			atomic_fetch_add_explicit( fomAtomic + texBase + 2u, qB1, memory_order_relaxed );
		}
		if ( qA2 != 0 ) {
			atomic_fetch_add_explicit( fomAtomic + texBase + 3u, qA2, memory_order_relaxed );
		}
		if ( qB2 != 0 ) {
			atomic_fetch_add_explicit( fomAtomic + texBase + 4u, qB2, memory_order_relaxed );
		}
		if ( qA3 != 0 ) {
			atomic_fetch_add_explicit( fomAtomic + texBase + 5u, qA3, memory_order_relaxed );
		}
		if ( qB3 != 0 ) {
			atomic_fetch_add_explicit( fomAtomic + texBase + 6u, qB3, memory_order_relaxed );
		}
		if ( wt >= 0.05f ) {
			groomAtomicMinFloat( fomAtomic + texBase + 7u, depth01 );
		}
	}
}

// ----------------------------------------------------------------------------
// Pass 3c: Dequantize fixed-point 4-Harmonic FOM coefficients to IEEE-754 floats
// ----------------------------------------------------------------------------
kernel void groomFinalizeFomShadows( device int32_t* fomRaw [[buffer( 0 )]],
									 constant GroomSimUniforms& u [[buffer( 1 )]],
									 uint tid [[thread_position_in_grid]] ) {
	const uint totalTexels = u.fomWidth * u.fomHeight;
	if ( tid >= totalTexels ) {
		return;
	}
	const uint texBase = tid * 8u;
	const float depthMin = as_type<float>( fomRaw[texBase + 7u] );
	const GroomFomTexelGpu tex = groomDequantizeFomTexel(
		fomRaw[texBase + 0u], fomRaw[texBase + 1u], fomRaw[texBase + 2u], fomRaw[texBase + 3u],
		fomRaw[texBase + 4u], fomRaw[texBase + 5u], fomRaw[texBase + 6u], depthMin );
	fomRaw[texBase + 0u] = as_type<int32_t>( tex.a0 );
	fomRaw[texBase + 1u] = as_type<int32_t>( tex.a1 );
	fomRaw[texBase + 2u] = as_type<int32_t>( tex.b1 );
	fomRaw[texBase + 3u] = as_type<int32_t>( tex.a2 );
	fomRaw[texBase + 4u] = as_type<int32_t>( tex.b2 );
	fomRaw[texBase + 5u] = as_type<int32_t>( tex.a3 );
	fomRaw[texBase + 6u] = as_type<int32_t>( tex.b3 );
}

// ----------------------------------------------------------------------------
// Kernel 4: Marschner Dual-Scattering + 4-Harmonic FOM Transmittance Evaluation
// ----------------------------------------------------------------------------
kernel void groomEvalDualScatterShading( device const GroomStrandVertexGpu* guideVerts [[buffer( 0 )]],
										 device const GroomGuideHeaderGpu* headers [[buffer( 1 )]],
										 device const GroomRenderedStrandVertexGpu* renderedVerts [[buffer( 2 )]],
										 device const GroomFomTexelGpu* fomGrid [[buffer( 3 )]],
										 device GroomShadedVertexGpu* outShaded [[buffer( 4 )]],
										 constant GroomSimUniforms& u [[buffer( 5 )]],
										 constant GroomShadingParamsGpu& sp [[buffer( 6 )]],
										 constant uint32_t& maxExpandedVertices [[buffer( 7 )]],
										 uint rsIdx [[thread_position_in_grid]] ) {
	const uint totalRenderedStrands = u.guideCount * u.renderStrandsPerGuide;
	if ( rsIdx >= totalRenderedStrands ) {
		return;
	}
	const GroomSimUniforms lu = u;
	const GroomShadingParamsGpu lsp = sp;
	groomShadeSingleRenderedStrand( rsIdx, maxExpandedVertices, lu, lsp, guideVerts, headers, renderedVerts, fomGrid,
									outShaded );
}
