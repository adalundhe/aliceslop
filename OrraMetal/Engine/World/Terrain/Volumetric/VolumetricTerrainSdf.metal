#include <metal_stdlib>
using namespace metal;

#ifndef ORRA_WORLD_TERRAIN_VOLUMETRIC_SDF_H
#include "VolumetricTerrainSdf.h"
#endif

using namespace engine::world::terrain::volumetric;

// ============================================================================
// 1. Live GPU 3D CSG Edit Kernel (Caves, Tunnels, Overhangs, Blast Craters)
// Dispatches 1 threadgroup (8x8x4 = 256 threads) per touched sparse 16^3 brick.
// ============================================================================
kernel void stampVolumetricCsgKernel(
	device uint16_t* brickPool [[buffer( 0 )]], const device SdfBrickMeta* brickMeta [[buffer( 1 )]],
	const device uint32_t* touchedSlots [[buffer( 2 )]], constant SdfVolumeParams& params [[buffer( 3 )]],
	constant SdfCsgEdit* edits [[buffer( 4 )]], constant uint32_t& editCount [[buffer( 5 )]],
	uint tgIdx [[threadgroup_position_in_grid]], uint linearTid [[thread_index_in_threadgroup]] ) {
	const uint32_t slot = touchedSlots[tgIdx];
	if ( slot >= params.maxBricks )
		return;
	const SdfBrickMeta meta = brickMeta[slot];
	const int32_t baseX = meta.bx * int32_t( kSdfBrickDim );
	const int32_t baseY = meta.by * int32_t( kSdfBrickDim );
	const int32_t baseZ = meta.bz * int32_t( kSdfBrickDim );
	device uint16_t* brick = brickPool + slot * kSdfBrickVoxels;

	for ( uint32_t idx = linearTid; idx < kSdfBrickVoxels; idx += 256u ) {
		const uint32_t lx = idx & 15u;
		const uint32_t ly = ( idx >> 4u ) & 15u;
		const uint32_t lz = idx >> 8u;
		const float3 wp = float3( float( baseX + int32_t( lx ) ), float( baseY + int32_t( ly ) ),
								  float( baseZ + int32_t( lz ) ) ) *
						  params.voxelSizeCm;
		const uint16_t prev = brick[idx];
		float d = unpackSdfDistanceCm( prev, params.narrowBandCm );
		uint32_t mat = unpackSdfMaterialId( prev );
		for ( uint32_t e = 0u; e < editCount; ++e )
			d = applySdfCsgEdit( d, wp, edits[e], mat );
		brick[idx] = packSdfVoxel( d, mat, params.invNarrowBandCm );
	}
}

inline bool sdfDualQuadValid( uint16_t a, uint16_t b, uint16_t c, uint16_t d, uint32_t tgBaseVert,
							  uint32_t maxVertices ) {
	if ( a == 0xFFFFu || b == 0xFFFFu || c == 0xFFFFu || d == 0xFFFFu )
		return false;
	return ( tgBaseVert < maxVertices ) && ( uint32_t( a ) < maxVertices - tgBaseVert ) &&
		   ( uint32_t( b ) < maxVertices - tgBaseVert ) && ( uint32_t( c ) < maxVertices - tgBaseVert ) &&
		   ( uint32_t( d ) < maxVertices - tgBaseVert );
}

// Helper to emit a consistently oriented quad (2 triangles) for a Dual-Contouring sign-change edge.
inline void emitSdfDualQuad( uint16_t a, uint16_t b, uint16_t c, uint16_t d, bool solidToAir,
							 uint32_t tgBaseVert, uint32_t tgBaseTri, uint32_t maxVertices,
							 uint32_t maxTriangles, threadgroup atomic_uint& tgWriteTriCursor,
							 device uint32_t* outIndices ) {
	if ( !sdfDualQuadValid( a, b, c, d, tgBaseVert, maxVertices ) )
		return;
	const uint32_t localTri = atomic_fetch_add_explicit( &tgWriteTriCursor, 2u, memory_order_relaxed );
	if ( tgBaseTri >= maxTriangles || localTri >= maxTriangles - tgBaseTri ||
		 ( maxTriangles - tgBaseTri - localTri ) < 2u )
		return;
	const uint32_t triIdx = tgBaseTri + localTri;
	const uint32_t va = tgBaseVert + uint32_t( a );
	const uint32_t vb = tgBaseVert + uint32_t( b );
	const uint32_t vc = tgBaseVert + uint32_t( c );
	const uint32_t vd = tgBaseVert + uint32_t( d );
	const uint32_t base = triIdx * 3u;
	if ( solidToAir ) {
		outIndices[base + 0u] = va;
		outIndices[base + 1u] = vb;
		outIndices[base + 2u] = vc;
		outIndices[base + 3u] = va;
		outIndices[base + 4u] = vc;
		outIndices[base + 5u] = vd;
	} else {
		outIndices[base + 0u] = va;
		outIndices[base + 1u] = vd;
		outIndices[base + 2u] = vc;
		outIndices[base + 3u] = va;
		outIndices[base + 4u] = vc;
		outIndices[base + 5u] = vb;
	}
}

// ============================================================================
// 2. 40-Core Metal GPU Dual-Contouring Iso-Surface Extraction Kernel
// Extracts crack-free, watertight manifold triangles + analytical SDF gradient
// normals + material IDs in < 0.25 ms across sparse 16^3 bricks.
//
// Threadgroup SRAM layout (27,346 B, ~26.7 KiB < 32 KiB M5 Max SRAM limit):
//   - sSdfQ[18][18][18] (int16_t = 11,664 B): exact fixed-point corners [-1..16]^3
//     (bit-exact for quantized 12-bit brick voxels: 2047*16 = 32752!)
//   - sMat[18][18][18] (uint8_t = 5,832 B): corner material IDs [-1..16]^3
//   - sVertIdx[17][17][17] (uint16_t = 9,826 B): dual cell local vert idx
//   - 6 x uint32/atomic_uint scalars (24 B)
// Only 1 global atomic per brick for vertices and 1 for triangles!
// ============================================================================
kernel void extractSdfBricksKernel(
	const device SdfBrickHashEntry* hashTable [[buffer( 0 )]], const device uint16_t* brickPool [[buffer( 1 )]],
	const device SdfBrickMeta* brickMeta [[buffer( 2 )]], const device float* hfData [[buffer( 3 )]],
	constant SdfVolumeParams& params [[buffer( 4 )]], device SdfExtractedVertex* outVertices [[buffer( 5 )]],
	device uint32_t* outIndices [[buffer( 6 )]],
	device atomic_uint* counters [[buffer( 7 )]], // [0]=verts, [1]=tris, [2]=overhang, [3]=overflow
	uint tgIdx [[threadgroup_position_in_grid]], uint linearTid [[thread_index_in_threadgroup]] ) {
	if ( tgIdx >= params.activeBrickCount )
		return;
	const SdfBrickMeta meta = brickMeta[tgIdx];
	if ( ( meta.flags & kSdfFlagActive ) == 0u )
		return;

	threadgroup int16_t sSdfQ[18][18][18];
	threadgroup uint8_t sMat[18][18][18];
	threadgroup uint16_t sVertIdx[17][17][17];
	threadgroup uint32_t sNeighborSlot[3][3][3];
	threadgroup atomic_uint tgVertCount;
	threadgroup atomic_uint tgQuadCount;
	threadgroup atomic_uint tgOverhangCount;
	threadgroup atomic_uint tgWriteTriCursor;
	threadgroup uint32_t tgBaseVert;
	threadgroup uint32_t tgBaseTri;

	if ( linearTid == 0u ) {
		atomic_store_explicit( &tgVertCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &tgQuadCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &tgOverhangCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &tgWriteTriCursor, 0u, memory_order_relaxed );
	}
	if ( linearTid < 27u ) {
		const uint32_t oz = linearTid / 9u;
		const uint32_t rem = linearTid - oz * 9u;
		const uint32_t oy = rem / 3u;
		const uint32_t ox = rem - oy * 3u;
		sNeighborSlot[oz][oy][ox] =
			findSdfBrickSlot( hashTable, params.hashTableMask, meta.bx + int32_t( ox ) - 1,
							  meta.by + int32_t( oy ) - 1, meta.bz + int32_t( oz ) - 1 );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const int32_t baseX = meta.bx * int32_t( kSdfBrickDim );
	const int32_t baseY = meta.by * int32_t( kSdfBrickDim );
	const int32_t baseZ = meta.bz * int32_t( kSdfBrickDim );
	const float toQ16 = 32752.0f * params.invNarrowBandCm;
	const float fromQ16 = params.narrowBandCm * ( 1.0f / 32752.0f );

	// Stage 1: Load 18^3 = 5832 corner SDF values into threadgroup SRAM via pre-resolved 3x3x3
	// neighbor brick slots (27 hash probes per brick instead of 5832, bit-exact 12-bit -> Q16!).
	constexpr uint32_t kHaloCorners = 18u * 18u * 18u;
	for ( uint32_t i = linearTid; i < kHaloCorners; i += 256u ) {
		const uint32_t iz = i / 324u;
		const uint32_t rem = i - iz * 324u;
		const uint32_t iy = rem / 18u;
		const uint32_t ix = rem - iy * 18u;
		const uint32_t ox = ( ix == 0u ) ? 0u : ( ( ix == 17u ) ? 2u : 1u );
		const uint32_t oy = ( iy == 0u ) ? 0u : ( ( iy == 17u ) ? 2u : 1u );
		const uint32_t oz = ( iz == 0u ) ? 0u : ( ( iz == 17u ) ? 2u : 1u );
		const uint32_t slot = sNeighborSlot[oz][oy][ox];
		if ( slot != kInvalidSdfBrickSlot ) {
			const uint32_t lx = ( ix + 15u ) & 15u;
			const uint32_t ly = ( iy + 15u ) & 15u;
			const uint32_t lz = ( iz + 15u ) & 15u;
			const uint16_t packed = brickPool[slot * kSdfBrickVoxels + ( lz << 8u ) + ( ly << 4u ) + lx];
			const int32_t raw12 = int32_t( packed & 0x0FFFu );
			const int32_t signed12 = ( raw12 >= 2048 ) ? ( raw12 - 4096 ) : raw12;
			sSdfQ[iz][iy][ix] = int16_t( clamp( signed12 * 16, -32752, 32752 ) );
			sMat[iz][iy][ix] = uint8_t( ( packed >> 12u ) & 0x0Fu );
		} else {
			const int32_t gx = baseX + int32_t( ix ) - 1;
			const int32_t gy = baseY + int32_t( iy ) - 1;
			const int32_t gz = baseZ + int32_t( iz ) - 1;
			const float wx = float( gx ) * params.voxelSizeCm;
			const float wy = float( gy ) * params.voxelSizeCm;
			const float wz = float( gz ) * params.voxelSizeCm;
			const float d = wz - sampleSdfHeightfieldCm( params, hfData, wx, wy );
			sSdfQ[iz][iy][ix] = int16_t( clamp( rint( d * toQ16 ), -32752.0f, 32752.0f ) );
			sMat[iz][iy][ix] = uint8_t( params.defaultMaterialId & 0x0Fu );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Stage 2: Count surface-crossing dual cells in 17^3 = 4913 and assign local vertex indices
	// with SIMD-group coalesced threadgroup atomics (uniform iteration count keeps all 32 lanes converged).
	constexpr uint32_t kDualCells = 17u * 17u * 17u;
	constexpr uint32_t kDualCellsAligned = ( kDualCells + 255u ) & ~255u;
	for ( uint32_t i = linearTid; i < kDualCellsAligned; i += 256u ) {
		const bool validCell = ( i < kDualCells );
		uint32_t cz = 0u;
		uint32_t cy = 0u;
		uint32_t cx = 0u;
		bool crossing = false;
		if ( validCell ) {
			cz = i / 289u;
			const uint32_t rem = i - cz * 289u;
			cy = rem / 17u;
			cx = rem - cy * 17u;

			uint32_t mask = 0u;
			mask |= ( sSdfQ[cz][cy][cx] < 0 ) ? 1u : 0u;
			mask |= ( sSdfQ[cz][cy][cx + 1u] < 0 ) ? 2u : 0u;
			mask |= ( sSdfQ[cz][cy + 1u][cx] < 0 ) ? 4u : 0u;
			mask |= ( sSdfQ[cz][cy + 1u][cx + 1u] < 0 ) ? 8u : 0u;
			mask |= ( sSdfQ[cz + 1u][cy][cx] < 0 ) ? 16u : 0u;
			mask |= ( sSdfQ[cz + 1u][cy][cx + 1u] < 0 ) ? 32u : 0u;
			mask |= ( sSdfQ[cz + 1u][cy + 1u][cx] < 0 ) ? 64u : 0u;
			mask |= ( sSdfQ[cz + 1u][cy + 1u][cx + 1u] < 0 ) ? 128u : 0u;
			crossing = ( mask != 0u && mask != 255u );
		}

		const uint32_t mine = crossing ? 1u : 0u;
		const uint32_t sgTotal = simd_sum( mine );
		const uint32_t sgOff = simd_prefix_exclusive_sum( mine );
		uint32_t sgBase = 0u;
		if ( sgTotal > 0u ) {
			if ( simd_is_first() ) {
				sgBase = atomic_fetch_add_explicit( &tgVertCount, sgTotal, memory_order_relaxed );
			}
			sgBase = simd_broadcast_first( sgBase );
		}
		if ( validCell ) {
			sVertIdx[cz][cy][cx] = crossing ? uint16_t( sgBase + sgOff ) : 0xFFFFu;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t brickVerts = atomic_load_explicit( &tgVertCount, memory_order_relaxed );
	if ( brickVerts == 0u )
		return;

	if ( linearTid == 0u ) {
		tgBaseVert = atomic_fetch_add_explicit( &counters[0], brickVerts, memory_order_relaxed );
		if ( tgBaseVert >= params.maxVertices || brickVerts > ( params.maxVertices - tgBaseVert ) ) {
			atomic_fetch_or_explicit( &counters[3], 1u, memory_order_relaxed );
			atomic_fetch_min_explicit( &counters[0], params.maxVertices, memory_order_relaxed );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Stage 3: Emit Hermite/QEF-refined dual vertices strictly on trilinear sdf == 0 isosurface.
	const uint32_t qefIters = clamp( params.qefIterations, 1u, 6u );
	uint32_t localOverhangs = 0u;
	for ( uint32_t i = linearTid; i < kDualCells; i += 256u ) {
		const uint32_t cz = i / 289u;
		const uint32_t rem = i - cz * 289u;
		const uint32_t cy = rem / 17u;
		const uint32_t cx = rem - cy * 17u;
		const uint16_t localV = sVertIdx[cz][cy][cx];
		if ( localV == 0xFFFFu )
			continue;

		const float v000 = float( sSdfQ[cz][cy][cx] ) * fromQ16;
		const float v100 = float( sSdfQ[cz][cy][cx + 1u] ) * fromQ16;
		const float v010 = float( sSdfQ[cz][cy + 1u][cx] ) * fromQ16;
		const float v110 = float( sSdfQ[cz][cy + 1u][cx + 1u] ) * fromQ16;
		const float v001 = float( sSdfQ[cz + 1u][cy][cx] ) * fromQ16;
		const float v101 = float( sSdfQ[cz + 1u][cy][cx + 1u] ) * fromQ16;
		const float v011 = float( sSdfQ[cz + 1u][cy + 1u][cx] ) * fromQ16;
		const float v111 = float( sSdfQ[cz + 1u][cy + 1u][cx + 1u] ) * fromQ16;

		// Compute mass point across all 12 cell edges with sign crossings.
		float3 accum = float3( 0.0f );
		float edgeHits = 0.0f;
		// X edges
		if ( ( v000 < 0.0f ) != ( v100 < 0.0f ) ) {
			accum += float3( v000 / ( v000 - v100 ), 0.0f, 0.0f );
			edgeHits += 1.0f;
		}
		if ( ( v010 < 0.0f ) != ( v110 < 0.0f ) ) {
			accum += float3( v010 / ( v010 - v110 ), 1.0f, 0.0f );
			edgeHits += 1.0f;
		}
		if ( ( v001 < 0.0f ) != ( v101 < 0.0f ) ) {
			accum += float3( v001 / ( v001 - v101 ), 0.0f, 1.0f );
			edgeHits += 1.0f;
		}
		if ( ( v011 < 0.0f ) != ( v111 < 0.0f ) ) {
			accum += float3( v011 / ( v011 - v111 ), 1.0f, 1.0f );
			edgeHits += 1.0f;
		}
		// Y edges
		if ( ( v000 < 0.0f ) != ( v010 < 0.0f ) ) {
			accum += float3( 0.0f, v000 / ( v000 - v010 ), 0.0f );
			edgeHits += 1.0f;
		}
		if ( ( v100 < 0.0f ) != ( v110 < 0.0f ) ) {
			accum += float3( 1.0f, v100 / ( v100 - v110 ), 0.0f );
			edgeHits += 1.0f;
		}
		if ( ( v001 < 0.0f ) != ( v011 < 0.0f ) ) {
			accum += float3( 0.0f, v001 / ( v001 - v011 ), 1.0f );
			edgeHits += 1.0f;
		}
		if ( ( v101 < 0.0f ) != ( v111 < 0.0f ) ) {
			accum += float3( 1.0f, v101 / ( v101 - v111 ), 1.0f );
			edgeHits += 1.0f;
		}
		// Z edges
		if ( ( v000 < 0.0f ) != ( v001 < 0.0f ) ) {
			accum += float3( 0.0f, 0.0f, v000 / ( v000 - v001 ) );
			edgeHits += 1.0f;
		}
		if ( ( v100 < 0.0f ) != ( v101 < 0.0f ) ) {
			accum += float3( 1.0f, 0.0f, v100 / ( v100 - v101 ) );
			edgeHits += 1.0f;
		}
		if ( ( v010 < 0.0f ) != ( v011 < 0.0f ) ) {
			accum += float3( 0.0f, 1.0f, v010 / ( v010 - v011 ) );
			edgeHits += 1.0f;
		}
		if ( ( v110 < 0.0f ) != ( v111 < 0.0f ) ) {
			accum += float3( 1.0f, 1.0f, v110 / ( v110 - v111 ) );
			edgeHits += 1.0f;
		}

		float3 p = ( edgeHits > 0.0f ) ? ( accum / edgeHits ) : float3( 0.5f );

		// Iterative QEF/Newton projection onto exact trilinear zero isosurface inside [0, 1]^3.
		float residual = 0.0f;
		float3 grad = float3( 0.0f, 0.0f, 1.0f );
		for ( uint32_t it = 0u; it < qefIters; ++it ) {
			const float x00 = mix( v000, v100, p.x );
			const float x10 = mix( v010, v110, p.x );
			const float x01 = mix( v001, v101, p.x );
			const float x11 = mix( v011, v111, p.x );
			const float y0 = mix( x00, x10, p.y );
			const float y1 = mix( x01, x11, p.y );
			residual = mix( y0, y1, p.z );

			const float dx0 = mix( v100 - v000, v110 - v010, p.y );
			const float dx1 = mix( v101 - v001, v111 - v011, p.y );
			const float dX = mix( dx0, dx1, p.z );
			const float dY = mix( x10 - x00, x11 - x01, p.z );
			const float dZ = y1 - y0;
			grad = float3( dX, dY, dZ );
			const float g2 = dot( grad, grad );
			if ( g2 > 1e-8f )
				p = clamp( p - ( residual / g2 ) * grad, float3( 0.0f ), float3( 1.0f ) );
		}
		// Final post-projection evaluation so residual & normal match the exact emitted vertex position.
		{
			const float x00 = mix( v000, v100, p.x );
			const float x10 = mix( v010, v110, p.x );
			const float x01 = mix( v001, v101, p.x );
			const float x11 = mix( v011, v111, p.x );
			const float y0 = mix( x00, x10, p.y );
			const float y1 = mix( x01, x11, p.y );
			residual = mix( y0, y1, p.z );
			const float dx0 = mix( v100 - v000, v110 - v010, p.y );
			const float dx1 = mix( v101 - v001, v111 - v011, p.y );
			grad = float3( mix( dx0, dx1, p.z ), mix( x10 - x00, x11 - x01, p.z ), y1 - y0 );
		}

		const float3 nrm = vsdf_detail::vsdfNormalize3( grad );
		const int32_t gx = baseX + int32_t( cx ) - 1;
		const int32_t gy = baseY + int32_t( cy ) - 1;
		const int32_t gz = baseZ + int32_t( cz ) - 1;
		const float3 worldPos = ( float3( float( gx ), float( gy ), float( gz ) ) + p ) * params.voxelSizeCm;

		const uint32_t m000 = uint32_t( sMat[cz][cy][cx] );
		const uint32_t m100 = uint32_t( sMat[cz][cy][cx + 1u] );
		const uint32_t m010 = uint32_t( sMat[cz][cy + 1u][cx] );
		const uint32_t m110 = uint32_t( sMat[cz][cy + 1u][cx + 1u] );
		const uint32_t m001 = uint32_t( sMat[cz + 1u][cy][cx] );
		const uint32_t m101 = uint32_t( sMat[cz + 1u][cy][cx + 1u] );
		const uint32_t m011 = uint32_t( sMat[cz + 1u][cy + 1u][cx] );
		const uint32_t m111 = uint32_t( sMat[cz + 1u][cy + 1u][cx + 1u] );
		const uint32_t matDiff = ( m000 ^ m100 ) | ( m000 ^ m010 ) | ( m000 ^ m110 ) | ( m000 ^ m001 ) |
								 ( m000 ^ m101 ) | ( m000 ^ m011 ) | ( m000 ^ m111 );
		const uint32_t matId =
			( matDiff == 0u )
				? m000
				: selectSdfTrilinearMaterial( v000, v100, v010, v110, v001, v101, v011, v111, m000, m100,
											  m010, m110, m001, m101, m011, m111, p.x, p.y, p.z );

		if ( nrm.z < -0.25f )
			++localOverhangs;

		const uint32_t outIdx = tgBaseVert + uint32_t( localV );
		if ( outIdx < params.maxVertices ) {
			outVertices[outIdx] =
				SdfExtractedVertex{ float4( worldPos, float( matId ) ), float4( nrm, residual ) };
		}
	}
	{
		const uint32_t sgOverhangs = simd_sum( localOverhangs );
		if ( simd_is_first() && sgOverhangs > 0u ) {
			atomic_fetch_add_explicit( &tgOverhangCount, sgOverhangs, memory_order_relaxed );
		}
	}

	// Stage 4a: Count sign-change edges owned by this brick ([0..15]^3) whose 4 dual vertices fit
	// within params.maxVertices, reserving the exact valid triangle slice once.
	uint32_t localQuads = 0u;
	for ( uint32_t idx = linearTid; idx < kSdfBrickVoxels; idx += 256u ) {
		const uint32_t lx = idx & 15u;
		const uint32_t ly = ( idx >> 4u ) & 15u;
		const uint32_t lz = idx >> 8u;
		const bool s0 = sSdfQ[lz + 1u][ly + 1u][lx + 1u] < 0;
		const bool sx = sSdfQ[lz + 1u][ly + 1u][lx + 2u] < 0;
		const bool sy = sSdfQ[lz + 1u][ly + 2u][lx + 1u] < 0;
		const bool sz = sSdfQ[lz + 2u][ly + 1u][lx + 1u] < 0;
		if ( s0 != sx && sdfDualQuadValid( sVertIdx[lz][ly][lx + 1u], sVertIdx[lz][ly + 1u][lx + 1u],
										   sVertIdx[lz + 1u][ly + 1u][lx + 1u], sVertIdx[lz + 1u][ly][lx + 1u],
										   tgBaseVert, params.maxVertices ) ) {
			++localQuads;
		}
		if ( s0 != sy && sdfDualQuadValid( sVertIdx[lz][ly + 1u][lx], sVertIdx[lz + 1u][ly + 1u][lx],
										   sVertIdx[lz + 1u][ly + 1u][lx + 1u], sVertIdx[lz][ly + 1u][lx + 1u],
										   tgBaseVert, params.maxVertices ) ) {
			++localQuads;
		}
		if ( s0 != sz && sdfDualQuadValid( sVertIdx[lz + 1u][ly][lx], sVertIdx[lz + 1u][ly][lx + 1u],
										   sVertIdx[lz + 1u][ly + 1u][lx + 1u], sVertIdx[lz + 1u][ly + 1u][lx],
										   tgBaseVert, params.maxVertices ) ) {
			++localQuads;
		}
	}
	{
		const uint32_t sgQuads = simd_sum( localQuads );
		if ( simd_is_first() && sgQuads > 0u ) {
			atomic_fetch_add_explicit( &tgQuadCount, sgQuads, memory_order_relaxed );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t brickTris = atomic_load_explicit( &tgQuadCount, memory_order_relaxed ) * 2u;
	if ( linearTid == 0u ) {
		if ( brickTris > 0u ) {
			tgBaseTri = atomic_fetch_add_explicit( &counters[1], brickTris, memory_order_relaxed );
			if ( tgBaseTri >= params.maxTriangles || brickTris > ( params.maxTriangles - tgBaseTri ) ) {
				atomic_fetch_or_explicit( &counters[3], 2u, memory_order_relaxed );
				atomic_fetch_min_explicit( &counters[1], params.maxTriangles, memory_order_relaxed );
			}
		} else {
			tgBaseTri = 0u;
		}
		const uint32_t oh = atomic_load_explicit( &tgOverhangCount, memory_order_relaxed );
		if ( oh > 0u )
			atomic_fetch_add_explicit( &counters[2], oh, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( brickTris == 0u )
		return;

	// Stage 4b: Emit consistently oriented outward-facing manifold quads (2 triangles per sign-change edge).
	for ( uint32_t idx = linearTid; idx < kSdfBrickVoxels; idx += 256u ) {
		const uint32_t lx = idx & 15u;
		const uint32_t ly = ( idx >> 4u ) & 15u;
		const uint32_t lz = idx >> 8u;
		const bool s0 = sSdfQ[lz + 1u][ly + 1u][lx + 1u] < 0;
		const bool sx = sSdfQ[lz + 1u][ly + 1u][lx + 2u] < 0;
		const bool sy = sSdfQ[lz + 1u][ly + 2u][lx + 1u] < 0;
		const bool sz = sSdfQ[lz + 2u][ly + 1u][lx + 1u] < 0;

		if ( s0 != sx ) {
			emitSdfDualQuad( sVertIdx[lz][ly][lx + 1u], sVertIdx[lz][ly + 1u][lx + 1u],
							 sVertIdx[lz + 1u][ly + 1u][lx + 1u], sVertIdx[lz + 1u][ly][lx + 1u], s0,
							 tgBaseVert, tgBaseTri, params.maxVertices, params.maxTriangles, tgWriteTriCursor,
							 outIndices );
		}
		if ( s0 != sy ) {
			emitSdfDualQuad( sVertIdx[lz][ly + 1u][lx], sVertIdx[lz + 1u][ly + 1u][lx],
							 sVertIdx[lz + 1u][ly + 1u][lx + 1u], sVertIdx[lz][ly + 1u][lx + 1u], s0,
							 tgBaseVert, tgBaseTri, params.maxVertices, params.maxTriangles, tgWriteTriCursor,
							 outIndices );
		}
		if ( s0 != sz ) {
			emitSdfDualQuad( sVertIdx[lz + 1u][ly][lx], sVertIdx[lz + 1u][ly][lx + 1u],
							 sVertIdx[lz + 1u][ly + 1u][lx + 1u], sVertIdx[lz + 1u][ly + 1u][lx], s0,
							 tgBaseVert, tgBaseTri, params.maxVertices, params.maxTriangles, tgWriteTriCursor,
							 outIndices );
		}
	}
}

// ============================================================================
// 3. GPU Batched Lockstep Visual <-> Physics/IK Surface Query Kernel
// ============================================================================
kernel void queryAuthoritativeSurfaceBatchKernel(
	const device SdfBrickHashEntry* hashTable [[buffer( 0 )]], const device uint16_t* brickPool [[buffer( 1 )]],
	const device uint32_t* portalMask [[buffer( 2 )]], const device float* hfData [[buffer( 3 )]],
	constant SdfVolumeParams& params [[buffer( 4 )]],
	const device AuthoritativeSurfaceQuery* queries [[buffer( 5 )]],
	device AuthoritativeSurfaceHit* outHits [[buffer( 6 )]], constant uint32_t& queryCount [[buffer( 7 )]],
	uint gid [[thread_position_in_grid]] ) {
	if ( gid >= queryCount )
		return;
	const float4 q = queries[gid].worldProbeAndDeformCm;
	outHits[gid] = queryAuthoritativeSurface( params, hashTable, brickPool, portalMask, hfData, q.xyz, q.w );
}
