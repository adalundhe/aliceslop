#include <metal_stdlib>
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_IPC_BARRIER_CONTACT_SOLVER_H
#include "IpcBarrierContactSolver.h"
#endif

using namespace metal;
using namespace engine::physics::frontier;
using namespace engine::physics::frontier::ipc_detail;

// ============================================================================
// OrraMetal Incremental Potential Contact (IPC) — Metal 3.1 Compute Kernels
//
// Compiles cleanly under: -std=metal3.1 -Wall -Werror
// Exact CPU <-> Metal 3.1 parity via _Pragma("clang fp contract(off)") and
// single-source-of-truth math in IpcBarrierContactSolver.h.
//
// Passes:
//   0. ipcClearSpatialHashAndAccum    : Zero hash buckets, pair counters, overflow tel, fixed accum
//   1. ipcInsertTrianglesIntoHash     : Insert dHat-inflated triangles into hash + TG overflow tel
//   2. ipcInsertEdgesIntoHash         : Insert 0.5*dHat-inflated edges into hash + TG overflow tel
//   3. ipcCollectPtPairs              : Duplicate-free PT collector (SIMD-aggregated reservation)
//   4. ipcCollectEePairs              : Canonical-cell EE collector (SIMD-aggregated reservation)
//   4b. ipcPrepareIndirectArgs        : 32-padded indirect dispatch builder sized to activePairCount
//   5. ipcAccumulateBarrierAndFriction: Wait-free 64-bit fixed-point barrier + friction accum
//   6. ipcDequantizeVertexAccum       : Dequantize 64-bit fixed-point vertex accum -> FP32 output
// ============================================================================

inline void ipcAtomicAddFixed64( device atomic_uint* lo, device atomic_uint* hi, float delta, float scale,
								 float maxAbs ) {
	_Pragma( "clang fp contract(off)" )
	if ( delta == 0.0f || !ipcIsFinite( delta ) ) {
		return;
	}
	const float clamped = ipcClamp( delta, -maxAbs, maxAbs );
	const int64_t q = static_cast<int64_t>( metal::rint( clamped * scale ) );
	if ( q == 0 ) {
		return;
	}
	const uint64_t uq = static_cast<uint64_t>( q );
	const uint32_t vLo = static_cast<uint32_t>( uq & 0xFFFFFFFFull );
	const uint32_t vHi = static_cast<uint32_t>( uq >> 32u );
	const uint32_t oldLo = atomic_fetch_add_explicit( lo, vLo, memory_order_relaxed );
	const uint32_t carry = ( ( oldLo + vLo ) < oldLo ) ? 1u : 0u;
	const uint32_t hiDelta = vHi + carry;
	if ( hiDelta != 0u ) {
		atomic_fetch_add_explicit( hi, hiDelta, memory_order_relaxed );
	}
}

inline float ipcLoadFixed64( uint32_t lo, uint32_t hi, float invScale ) {
	_Pragma( "clang fp contract(off)" )
	const uint64_t uq = ( static_cast<uint64_t>( hi ) << 32u ) | static_cast<uint64_t>( lo );
	const int64_t q = static_cast<int64_t>( uq );
	return static_cast<float>( q ) * invScale;
}

// ----------------------------------------------------------------------------
// Pass 0: Clear spatial hash bucket counts, pair counters, overflow tel, accum
// ----------------------------------------------------------------------------
kernel void ipcClearSpatialHashAndAccum( device atomic_uint* triBucketCounts [[buffer( 0 )]],
										 device atomic_uint* edgeBucketCounts [[buffer( 1 )]],
										 device IpcPairCountersAtomicGpu* counters [[buffer( 2 )]],
										 device IpcVertexForceHessFixedAtomicGpu* vertexFixedAccum [[buffer( 3 )]],
										 device IpcOverflowTelemetryAtomicGpu* overflowTel [[buffer( 4 )]],
										 constant IpcUniformsGpu& u [[buffer( 5 )]],
										 uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid < u.hashBucketCount ) {
		atomic_store_explicit( &triBucketCounts[tid], 0u, memory_order_relaxed );
		atomic_store_explicit( &edgeBucketCounts[tid], 0u, memory_order_relaxed );
	}
	if ( tid < u.vertexCount ) {
		atomic_store_explicit( &vertexFixedAccum[tid].forceXLo, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].forceXHi, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].forceYLo, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].forceYHi, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].forceZLo, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].forceZHi, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].energyLo, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].energyHi, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].hessDiagXLo, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].hessDiagXHi, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].hessDiagYLo, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].hessDiagYHi, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].hessDiagZLo, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].hessDiagZHi, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].contactCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &vertexFixedAccum[tid].pad0, 0u, memory_order_relaxed );
	}
	if ( tid == 0u ) {
		atomic_store_explicit( &counters->ptPairCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &counters->eePairCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &counters->totalPairCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &counters->overflowCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &overflowTel->triHashBucketOverflowCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &overflowTel->edgeHashBucketOverflowCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &overflowTel->contactPairOverflowCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &overflowTel->cellSpanClippedCount, 0u, memory_order_relaxed );
	}
}

// ----------------------------------------------------------------------------
// Pass 1: Insert dHat-inflated triangles into spatial hash buckets
// ----------------------------------------------------------------------------
kernel void ipcInsertTrianglesIntoHash( device const IpcVertexGpu* vertices [[buffer( 0 )]],
										device const IpcTriangleGpu* triangles [[buffer( 1 )]],
										device atomic_uint* triBucketCounts [[buffer( 2 )]],
										device uint32_t* triBucketItems [[buffer( 3 )]],
										device IpcOverflowTelemetryAtomicGpu* overflowTel [[buffer( 4 )]],
										constant IpcUniformsGpu& u [[buffer( 5 )]],
										uint tid [[thread_position_in_grid]],
										uint lane [[thread_index_in_simdgroup]],
										uint sg [[simdgroup_index_in_threadgroup]],
										uint sgCount [[simdgroups_per_threadgroup]] ) {
	_Pragma( "clang fp contract(off)" )
	threadgroup uint32_t sgOverflow[32];
	threadgroup uint32_t sgSpanClip[32];

	uint32_t localBucketOverflow = 0u;
	uint32_t localSpanClip = 0u;

	if ( tid < u.triangleCount && u.hashBucketCount > 0u && u.bucketCapacity > 0u ) {
		const IpcTriangleGpu tri = triangles[tid];
		if ( tri.i0 < u.vertexCount && tri.i1 < u.vertexCount && tri.i2 < u.vertexCount ) {
			const IpcVertexGpu v0 = vertices[tri.i0];
			const IpcVertexGpu v1 = vertices[tri.i1];
			const IpcVertexGpu v2 = vertices[tri.i2];

			const float3 bMin = float3( ipcMin( v0.posX, ipcMin( v1.posX, v2.posX ) ),
										ipcMin( v0.posY, ipcMin( v1.posY, v2.posY ) ),
										ipcMin( v0.posZ, ipcMin( v1.posZ, v2.posZ ) ) );
			const float3 bMax = float3( ipcMax( v0.posX, ipcMax( v1.posX, v2.posX ) ),
										ipcMax( v0.posY, ipcMax( v1.posY, v2.posY ) ),
										ipcMax( v0.posZ, ipcMax( v1.posZ, v2.posZ ) ) );

			int32_t minX = 0, minY = 0, minZ = 0, maxX = 0, maxY = 0, maxZ = 0;
			if ( ipcComputeCellBoundsChecked( bMin, bMax, u.dHatM, u.invCellSizeM, u.maxCellSpan, minX, minY,
											  minZ, maxX, maxY, maxZ ) ) {
				localSpanClip = 1u;
			}

			for ( int32_t cz = minZ; cz <= maxZ; ++cz ) {
				for ( int32_t cy = minY; cy <= maxY; ++cy ) {
					for ( int32_t cx = minX; cx <= maxX; ++cx ) {
						const uint32_t bucket = ipcHashCell( cx, cy, cz, u.hashBucketMask );
						const uint32_t slot = atomic_fetch_add_explicit( &triBucketCounts[bucket], 1u,
																		 memory_order_relaxed );
						if ( slot < u.bucketCapacity ) {
							triBucketItems[bucket * u.bucketCapacity + slot] = tid;
						} else {
							++localBucketOverflow;
						}
					}
				}
			}
		}
	}

	const uint32_t sumOv = simd_sum( localBucketOverflow );
	const uint32_t sumClip = simd_sum( localSpanClip );
	if ( lane == 0u ) {
		sgOverflow[sg] = sumOv;
		sgSpanClip[sg] = sumClip;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( sg == 0u ) {
		const uint32_t tgOv = simd_sum( ( lane < sgCount ) ? sgOverflow[lane] : 0u );
		const uint32_t tgClip = simd_sum( ( lane < sgCount ) ? sgSpanClip[lane] : 0u );
		if ( lane == 0u ) {
			if ( tgOv > 0u ) {
				atomic_fetch_add_explicit( &overflowTel->triHashBucketOverflowCount, tgOv,
										   memory_order_relaxed );
			}
			if ( tgClip > 0u ) {
				atomic_fetch_add_explicit( &overflowTel->cellSpanClippedCount, tgClip, memory_order_relaxed );
			}
		}
	}
}

// ----------------------------------------------------------------------------
// Pass 2: Insert 0.5*dHat-inflated edges into spatial hash buckets
// ----------------------------------------------------------------------------
kernel void ipcInsertEdgesIntoHash( device const IpcVertexGpu* vertices [[buffer( 0 )]],
									device const IpcEdgeGpu* edges [[buffer( 1 )]],
									device atomic_uint* edgeBucketCounts [[buffer( 2 )]],
									device uint32_t* edgeBucketItems [[buffer( 3 )]],
									device IpcOverflowTelemetryAtomicGpu* overflowTel [[buffer( 4 )]],
									constant IpcUniformsGpu& u [[buffer( 5 )]],
									uint tid [[thread_position_in_grid]],
									uint lane [[thread_index_in_simdgroup]],
									uint sg [[simdgroup_index_in_threadgroup]],
									uint sgCount [[simdgroups_per_threadgroup]] ) {
	_Pragma( "clang fp contract(off)" )
	threadgroup uint32_t sgOverflow[32];
	threadgroup uint32_t sgSpanClip[32];

	uint32_t localBucketOverflow = 0u;
	uint32_t localSpanClip = 0u;

	if ( tid < u.edgeCount && u.hashBucketCount > 0u && u.bucketCapacity > 0u ) {
		const IpcEdgeGpu edge = edges[tid];
		if ( edge.i0 < u.vertexCount && edge.i1 < u.vertexCount ) {
			const IpcVertexGpu v0 = vertices[edge.i0];
			const IpcVertexGpu v1 = vertices[edge.i1];

			const float3 bMin = float3( ipcMin( v0.posX, v1.posX ), ipcMin( v0.posY, v1.posY ),
										ipcMin( v0.posZ, v1.posZ ) );
			const float3 bMax = float3( ipcMax( v0.posX, v1.posX ), ipcMax( v0.posY, v1.posY ),
										ipcMax( v0.posZ, v1.posZ ) );

			int32_t minX = 0, minY = 0, minZ = 0, maxX = 0, maxY = 0, maxZ = 0;
			if ( ipcComputeCellBoundsChecked( bMin, bMax, 0.5f * u.dHatM, u.invCellSizeM, u.maxCellSpan, minX,
											  minY, minZ, maxX, maxY, maxZ ) ) {
				localSpanClip = 1u;
			}

			for ( int32_t cz = minZ; cz <= maxZ; ++cz ) {
				for ( int32_t cy = minY; cy <= maxY; ++cy ) {
					for ( int32_t cx = minX; cx <= maxX; ++cx ) {
						const uint32_t bucket = ipcHashCell( cx, cy, cz, u.hashBucketMask );
						const uint32_t slot = atomic_fetch_add_explicit( &edgeBucketCounts[bucket], 1u,
																		 memory_order_relaxed );
						if ( slot < u.bucketCapacity ) {
							edgeBucketItems[bucket * u.bucketCapacity + slot] = tid;
						} else {
							++localBucketOverflow;
						}
					}
				}
			}
		}
	}

	const uint32_t sumOv = simd_sum( localBucketOverflow );
	const uint32_t sumClip = simd_sum( localSpanClip );
	if ( lane == 0u ) {
		sgOverflow[sg] = sumOv;
		sgSpanClip[sg] = sumClip;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( sg == 0u ) {
		const uint32_t tgOv = simd_sum( ( lane < sgCount ) ? sgOverflow[lane] : 0u );
		const uint32_t tgClip = simd_sum( ( lane < sgCount ) ? sgSpanClip[lane] : 0u );
		if ( lane == 0u ) {
			if ( tgOv > 0u ) {
				atomic_fetch_add_explicit( &overflowTel->edgeHashBucketOverflowCount, tgOv,
										   memory_order_relaxed );
			}
			if ( tgClip > 0u ) {
				atomic_fetch_add_explicit( &overflowTel->cellSpanClippedCount, tgClip, memory_order_relaxed );
			}
		}
	}
}

// ----------------------------------------------------------------------------
// Pass 3: Spatial-hash Point-Triangle (PT) candidate pair collector
// ----------------------------------------------------------------------------
kernel void ipcCollectPtPairs( device const IpcVertexGpu* vertices [[buffer( 0 )]],
							   device const IpcTriangleGpu* triangles [[buffer( 1 )]],
							   device const uint32_t* triBucketCounts [[buffer( 2 )]],
							   device const uint32_t* triBucketItems [[buffer( 3 )]],
							   device IpcContactPairGpu* outPairs [[buffer( 4 )]],
							   device IpcPairCountersAtomicGpu* counters [[buffer( 5 )]],
							   device IpcOverflowTelemetryAtomicGpu* overflowTel [[buffer( 6 )]],
							   constant IpcUniformsGpu& u [[buffer( 7 )]],
							   uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid >= u.vertexCount || u.hashBucketCount == 0u || u.bucketCapacity == 0u ) {
		return;
	}
	const IpcVertexGpu v = vertices[tid];
	const float3 p = float3( v.posX, v.posY, v.posZ );
	const int32_t cx = ipcQuantizeCoord( p.x, u.invCellSizeM );
	const int32_t cy = ipcQuantizeCoord( p.y, u.invCellSizeM );
	const int32_t cz = ipcQuantizeCoord( p.z, u.invCellSizeM );
	const uint32_t bucket = ipcHashCell( cx, cy, cz, u.hashBucketMask );

	const uint32_t rawCount = triBucketCounts[bucket];
	const uint32_t count = ( rawCount < u.bucketCapacity ) ? rawCount : u.bucketCapacity;
	const uint32_t base = bucket * u.bucketCapacity;

	for ( uint32_t s = 0u; s < count; ++s ) {
		const uint32_t triIdx = triBucketItems[base + s];
		bool dup = false;
		for ( uint32_t prev = 0u; prev < s; ++prev ) {
			if ( triBucketItems[base + prev] == triIdx ) {
				dup = true;
				break;
			}
		}
		if ( dup || triIdx >= u.triangleCount ) {
			continue;
		}

		const IpcTriangleGpu tri = triangles[triIdx];
		if ( tid == tri.i0 || tid == tri.i1 || tid == tri.i2 ) {
			continue;
		}
		if ( v.bodyId == tri.bodyId ) {
			if ( ( u.flags & kIpcFlagEnableSelfCollision ) == 0u ||
				 ( v.flags & kIpcVertDeformable ) == 0u ) {
				continue;
			}
		}

		const IpcVertexGpu vt0 = vertices[tri.i0];
		const IpcVertexGpu vt1 = vertices[tri.i1];
		const IpcVertexGpu vt2 = vertices[tri.i2];
		if ( v.invMass <= 0.0f && vt0.invMass <= 0.0f && vt1.invMass <= 0.0f && vt2.invMass <= 0.0f ) {
			continue;
		}

		const float minX = ipcMin( vt0.posX, ipcMin( vt1.posX, vt2.posX ) ) - u.dHatM;
		const float maxX = ipcMax( vt0.posX, ipcMax( vt1.posX, vt2.posX ) ) + u.dHatM;
		const float minY = ipcMin( vt0.posY, ipcMin( vt1.posY, vt2.posY ) ) - u.dHatM;
		const float maxY = ipcMax( vt0.posY, ipcMax( vt1.posY, vt2.posY ) ) + u.dHatM;
		const float minZ = ipcMin( vt0.posZ, ipcMin( vt1.posZ, vt2.posZ ) ) - u.dHatM;
		const float maxZ = ipcMax( vt0.posZ, ipcMax( vt1.posZ, vt2.posZ ) ) + u.dHatM;
		if ( p.x < minX || p.x > maxX || p.y < minY || p.y > maxY || p.z < minZ || p.z > maxZ ) {
			continue;
		}

		const IpcPtDistanceResult pt = ipcClosestPointTriangle(
			p, float3( vt0.posX, vt0.posY, vt0.posZ ), float3( vt1.posX, vt1.posY, vt1.posZ ),
			float3( vt2.posX, vt2.posY, vt2.posZ ) );
		if ( pt.distanceM >= u.dHatM ) {
			continue;
		}

		const uint32_t activeCount = simd_sum( 1u );
		const uint32_t laneRank = simd_prefix_exclusive_sum( 1u );
		uint32_t baseSlot = 0u;
		if ( simd_is_first() ) {
			baseSlot = atomic_fetch_add_explicit( &counters->totalPairCount, activeCount, memory_order_relaxed );
			const uint32_t written = ( baseSlot < u.maxPairs ) ? min( activeCount, u.maxPairs - baseSlot ) : 0u;
			const uint32_t dropped = activeCount - written;
			if ( written > 0u ) {
				atomic_fetch_add_explicit( &counters->ptPairCount, written, memory_order_relaxed );
			}
			if ( dropped > 0u ) {
				atomic_fetch_add_explicit( &counters->overflowCount, dropped, memory_order_relaxed );
				atomic_fetch_add_explicit( &overflowTel->contactPairOverflowCount, dropped, memory_order_relaxed );
			}
		}
		baseSlot = simd_broadcast_first( baseSlot );
		const uint32_t slot = baseSlot + laneRank;
		if ( slot < u.maxPairs ) {
			IpcContactPairGpu pair;
			pair.kind = kIpcPairPointTriangle;
			pair.i0 = tid;
			pair.i1 = tri.i0;
			pair.i2 = tri.i1;
			pair.i3 = tri.i2;
			pair.distanceM = pt.distanceM;
			pair.laggedNormalForceN = 0.0f;
			pair.frictionCoeff = u.frictionCoeff;
			pair.w0 = 1.0f;
			pair.w1 = -pt.bary0;
			pair.w2 = -pt.bary1;
			pair.w3 = -pt.bary2;
			pair.normalX = pt.normal.x;
			pair.normalY = pt.normal.y;
			pair.normalZ = pt.normal.z;
			pair.mollifierWeight = 1.0f;
			outPairs[slot] = pair;
		}
	}
}

// ----------------------------------------------------------------------------
// Pass 4: Spatial-hash Edge-Edge (EE) canonical-cell duplicate-free collector
// ----------------------------------------------------------------------------
kernel void ipcCollectEePairs( device const IpcVertexGpu* vertices [[buffer( 0 )]],
							   device const IpcEdgeGpu* edges [[buffer( 1 )]],
							   device const uint32_t* edgeBucketCounts [[buffer( 2 )]],
							   device const uint32_t* edgeBucketItems [[buffer( 3 )]],
							   device IpcContactPairGpu* outPairs [[buffer( 4 )]],
							   device IpcPairCountersAtomicGpu* counters [[buffer( 5 )]],
							   device IpcOverflowTelemetryAtomicGpu* overflowTel [[buffer( 6 )]],
							   constant IpcUniformsGpu& u [[buffer( 7 )]],
							   uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid >= u.edgeCount || u.hashBucketCount == 0u || u.bucketCapacity == 0u ) {
		return;
	}
	const IpcEdgeGpu eA = edges[tid];
	if ( eA.i0 >= u.vertexCount || eA.i1 >= u.vertexCount ) {
		return;
	}
	const IpcVertexGpu va0 = vertices[eA.i0];
	const IpcVertexGpu va1 = vertices[eA.i1];
	const float3 a0 = float3( va0.posX, va0.posY, va0.posZ );
	const float3 a1 = float3( va1.posX, va1.posY, va1.posZ );

	const float3 minA = float3( ipcMin( a0.x, a1.x ), ipcMin( a0.y, a1.y ), ipcMin( a0.z, a1.z ) );
	const float3 maxA = float3( ipcMax( a0.x, a1.x ), ipcMax( a0.y, a1.y ), ipcMax( a0.z, a1.z ) );
	int32_t minAX = 0, minAY = 0, minAZ = 0, maxAX = 0, maxAY = 0, maxAZ = 0;
	ipcComputeCellBounds( minA, maxA, 0.5f * u.dHatM, u.invCellSizeM, u.maxCellSpan, minAX, minAY, minAZ,
						  maxAX, maxAY, maxAZ );

	for ( int32_t cz = minAZ; cz <= maxAZ; ++cz ) {
		for ( int32_t cy = minAY; cy <= maxAY; ++cy ) {
			for ( int32_t cx = minAX; cx <= maxAX; ++cx ) {
				const uint32_t bucket = ipcHashCell( cx, cy, cz, u.hashBucketMask );
				const uint32_t rawCount = edgeBucketCounts[bucket];
				const uint32_t count = ( rawCount < u.bucketCapacity ) ? rawCount : u.bucketCapacity;
				const uint32_t base = bucket * u.bucketCapacity;

				for ( uint32_t s = 0u; s < count; ++s ) {
					const uint32_t eBIdx = edgeBucketItems[base + s];
					if ( eBIdx <= tid || eBIdx >= u.edgeCount ) {
						continue;
					}
					bool dup = false;
					for ( uint32_t prev = 0u; prev < s; ++prev ) {
						if ( edgeBucketItems[base + prev] == eBIdx ) {
							dup = true;
							break;
						}
					}
					if ( dup ) {
						continue;
					}

					const IpcEdgeGpu eB = edges[eBIdx];
					if ( eA.i0 == eB.i0 || eA.i0 == eB.i1 || eA.i1 == eB.i0 || eA.i1 == eB.i1 ) {
						continue;
					}
					if ( eA.bodyId == eB.bodyId ) {
						if ( ( u.flags & kIpcFlagEnableSelfCollision ) == 0u ||
							 ( va0.flags & kIpcVertDeformable ) == 0u ) {
							continue;
						}
					}

					const IpcVertexGpu vb0 = vertices[eB.i0];
					const IpcVertexGpu vb1 = vertices[eB.i1];
					if ( va0.invMass <= 0.0f && va1.invMass <= 0.0f && vb0.invMass <= 0.0f &&
						 vb1.invMass <= 0.0f ) {
						continue;
					}

					const float3 b0 = float3( vb0.posX, vb0.posY, vb0.posZ );
					const float3 b1 = float3( vb1.posX, vb1.posY, vb1.posZ );
					const float3 minB =
						float3( ipcMin( b0.x, b1.x ), ipcMin( b0.y, b1.y ), ipcMin( b0.z, b1.z ) );
					const float3 maxB =
						float3( ipcMax( b0.x, b1.x ), ipcMax( b0.y, b1.y ), ipcMax( b0.z, b1.z ) );
					int32_t minBX = 0, minBY = 0, minBZ = 0, maxBX = 0, maxBY = 0, maxBZ = 0;
					ipcComputeCellBounds( minB, maxB, 0.5f * u.dHatM, u.invCellSizeM, u.maxCellSpan, minBX,
										  minBY, minBZ, maxBX, maxBY, maxBZ );

					const int32_t ovMinX = ( minAX > minBX ) ? minAX : minBX;
					const int32_t ovMinY = ( minAY > minBY ) ? minAY : minBY;
					const int32_t ovMinZ = ( minAZ > minBZ ) ? minAZ : minBZ;
					const int32_t ovMaxX = ( maxAX < maxBX ) ? maxAX : maxBX;
					const int32_t ovMaxY = ( maxAY < maxBY ) ? maxAY : maxBY;
					const int32_t ovMaxZ = ( maxAZ < maxBZ ) ? maxAZ : maxBZ;
					if ( ovMinX > ovMaxX || ovMinY > ovMaxY || ovMinZ > ovMaxZ ) {
						continue;
					}
					if ( cx != ovMinX || cy != ovMinY || cz != ovMinZ ) {
						continue;
					}

					const IpcEeDistanceResult ee = ipcClosestEdgeEdge( a0, a1, b0, b1 );
					if ( ee.distanceM >= u.dHatM ) {
						continue;
					}
					const float mol = ( ( u.flags & kIpcFlagEnableEdgeMollifier ) != 0u )
										  ? ipcEdgeEdgeMollifierWeight( a0, a1, b0, b1, u.edgeMollifierEps )
										  : 1.0f;

					const uint32_t activeCount = simd_sum( 1u );
					const uint32_t laneRank = simd_prefix_exclusive_sum( 1u );
					uint32_t baseSlot = 0u;
					if ( simd_is_first() ) {
						baseSlot =
							atomic_fetch_add_explicit( &counters->totalPairCount, activeCount, memory_order_relaxed );
						const uint32_t written =
							( baseSlot < u.maxPairs ) ? min( activeCount, u.maxPairs - baseSlot ) : 0u;
						const uint32_t dropped = activeCount - written;
						if ( written > 0u ) {
							atomic_fetch_add_explicit( &counters->eePairCount, written, memory_order_relaxed );
						}
						if ( dropped > 0u ) {
							atomic_fetch_add_explicit( &counters->overflowCount, dropped, memory_order_relaxed );
							atomic_fetch_add_explicit( &overflowTel->contactPairOverflowCount, dropped,
													   memory_order_relaxed );
						}
					}
					baseSlot = simd_broadcast_first( baseSlot );
					const uint32_t slot = baseSlot + laneRank;
					if ( slot < u.maxPairs ) {
						IpcContactPairGpu pair;
						pair.kind = kIpcPairEdgeEdge;
						pair.i0 = eA.i0;
						pair.i1 = eA.i1;
						pair.i2 = eB.i0;
						pair.i3 = eB.i1;
						pair.distanceM = ee.distanceM;
						pair.laggedNormalForceN = 0.0f;
						pair.frictionCoeff = u.frictionCoeff;
						pair.w0 = 1.0f - ee.s;
						pair.w1 = ee.s;
						pair.w2 = -( 1.0f - ee.t );
						pair.w3 = -ee.t;
						pair.normalX = ee.normal.x;
						pair.normalY = ee.normal.y;
						pair.normalZ = ee.normal.z;
						pair.mollifierWeight = mol;
						outPairs[slot] = pair;
					}
				}
			}
		}
	}
}

// ----------------------------------------------------------------------------
// Pass 4b: GPU indirect dispatch builder sized to actual activePairCount
// ----------------------------------------------------------------------------
kernel void ipcPrepareIndirectArgs( device const IpcPairCountersGpu* counters [[buffer( 0 )]],
									device IpcIndirectDispatchArgsGpu* outIndirectArgs [[buffer( 1 )]],
									constant IpcUniformsGpu& u [[buffer( 2 )]],
									constant uint32_t& accumTgSize [[buffer( 3 )]],
									uint tid [[thread_position_in_grid]] ) {
	if ( tid != 0u ) {
		return;
	}
	const uint32_t collected = ( u.activePairCount > 0u ) ? u.activePairCount : counters->totalPairCount;
	const uint32_t pairCount = ( collected < u.maxPairs ) ? collected : u.maxPairs;
	const uint32_t tg = ( accumTgSize > 0u ) ? accumTgSize : 256u;
	IpcIndirectDispatchArgsGpu args;
	if ( pairCount > 0u ) {
		args.threadgroupsPerGridX = ( pairCount + tg - 1u ) / tg;
		args.threadgroupsPerGridY = 1u;
		args.threadgroupsPerGridZ = 1u;
	} else {
		args.threadgroupsPerGridX = 0u;
		args.threadgroupsPerGridY = 0u;
		args.threadgroupsPerGridZ = 0u;
	}
	args.pad0 = 0u;
	outIndirectArgs[0] = args;
}

// ----------------------------------------------------------------------------
// Pass 5: Exact C^2 IPC Barrier + Smooth Friction Force & SPD Hessian Accum
//         (Wait-free 64-bit fixed-point atomic_fetch_add; zero CAS loops!)
// ----------------------------------------------------------------------------
kernel void ipcAccumulateBarrierAndFriction( device const IpcVertexGpu* vertices [[buffer( 0 )]],
											 device const IpcContactPairGpu* pairs [[buffer( 1 )]],
											 device const IpcPairCountersGpu* counters [[buffer( 2 )]],
											 device IpcVertexForceHessFixedAtomicGpu* vertexFixedAccum [[buffer( 3 )]],
											 device IpcPairEvalOutputGpu* pairEvalOut [[buffer( 4 )]],
											 constant IpcUniformsGpu& u [[buffer( 5 )]],
											 uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	const uint32_t collected = ( u.activePairCount > 0u ) ? u.activePairCount : counters->totalPairCount;
	const uint32_t pairCount = ( collected < u.maxPairs ) ? collected : u.maxPairs;
	if ( tid >= pairCount ) {
		return;
	}

	const IpcContactPairGpu pair = pairs[tid];
	const uint32_t idx[4] = { pair.i0, pair.i1, pair.i2, pair.i3 };
	if ( idx[0] >= u.vertexCount || idx[1] >= u.vertexCount || idx[2] >= u.vertexCount ||
		 idx[3] >= u.vertexCount ) {
		return;
	}

	const IpcVertexGpu v0 = vertices[idx[0]];
	const IpcVertexGpu v1 = vertices[idx[1]];
	const IpcVertexGpu v2 = vertices[idx[2]];
	const IpcVertexGpu v3 = vertices[idx[3]];

	float3 forces[4];
	float3 hessDiag[4];
	IpcPairEvalOutputGpu evalOut;

	ipcEvaluatePairForceAndHessDiag( pair, float3( v0.posX, v0.posY, v0.posZ ),
									 float3( v1.posX, v1.posY, v1.posZ ), float3( v2.posX, v2.posY, v2.posZ ),
									 float3( v3.posX, v3.posY, v3.posZ ), float3( v0.velX, v0.velY, v0.velZ ),
									 float3( v1.velX, v1.velY, v1.velZ ), float3( v2.velX, v2.velY, v2.velZ ),
									 float3( v3.velX, v3.velY, v3.velZ ), u, forces, hessDiag, evalOut );
	pairEvalOut[tid] = evalOut;

	if ( evalOut.activeFlag > 0.5f ) {
		const float energyShare = 0.25f * evalOut.barrierValue;
		for ( uint32_t k = 0u; k < 4u; ++k ) {
			device IpcVertexForceHessFixedAtomicGpu& dst = vertexFixedAccum[idx[k]];
			ipcAtomicAddFixed64( &dst.forceXLo, &dst.forceXHi, forces[k].x, kIpcFixedForceScale,
								 kIpcFixedForceMaxMag );
			ipcAtomicAddFixed64( &dst.forceYLo, &dst.forceYHi, forces[k].y, kIpcFixedForceScale,
								 kIpcFixedForceMaxMag );
			ipcAtomicAddFixed64( &dst.forceZLo, &dst.forceZHi, forces[k].z, kIpcFixedForceScale,
								 kIpcFixedForceMaxMag );
			ipcAtomicAddFixed64( &dst.energyLo, &dst.energyHi, energyShare, kIpcFixedEnergyScale,
								 kIpcFixedEnergyMaxMag );
			ipcAtomicAddFixed64( &dst.hessDiagXLo, &dst.hessDiagXHi, hessDiag[k].x, kIpcFixedForceScale,
								 kIpcFixedForceMaxMag );
			ipcAtomicAddFixed64( &dst.hessDiagYLo, &dst.hessDiagYHi, hessDiag[k].y, kIpcFixedForceScale,
								 kIpcFixedForceMaxMag );
			ipcAtomicAddFixed64( &dst.hessDiagZLo, &dst.hessDiagZHi, hessDiag[k].z, kIpcFixedForceScale,
								 kIpcFixedForceMaxMag );
			atomic_fetch_add_explicit( &dst.contactCount, 1u, memory_order_relaxed );
		}
	}
}

// ----------------------------------------------------------------------------
// Pass 6: Dequantize 64-bit fixed-point vertex accumulators -> FP32 ABI buffer
// ----------------------------------------------------------------------------
kernel void ipcDequantizeVertexAccum( device const IpcVertexForceHessFixedGpu* vertexFixedAccum [[buffer( 0 )]],
									  device IpcVertexForceHessGpu* vertexAccumOut [[buffer( 1 )]],
									  constant IpcUniformsGpu& u [[buffer( 2 )]],
									  uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid >= u.vertexCount ) {
		return;
	}
	const IpcVertexForceHessFixedGpu src = vertexFixedAccum[tid];
	IpcVertexForceHessGpu dst;
	dst.forceX = ipcLoadFixed64( src.forceXLo, src.forceXHi, kIpcInvFixedForceScale );
	dst.forceY = ipcLoadFixed64( src.forceYLo, src.forceYHi, kIpcInvFixedForceScale );
	dst.forceZ = ipcLoadFixed64( src.forceZLo, src.forceZHi, kIpcInvFixedForceScale );
	dst.energyContribJ = ipcLoadFixed64( src.energyLo, src.energyHi, kIpcInvFixedEnergyScale );
	dst.hessDiagX = ipcLoadFixed64( src.hessDiagXLo, src.hessDiagXHi, kIpcInvFixedForceScale );
	dst.hessDiagY = ipcLoadFixed64( src.hessDiagYLo, src.hessDiagYHi, kIpcInvFixedForceScale );
	dst.hessDiagZ = ipcLoadFixed64( src.hessDiagZLo, src.hessDiagZHi, kIpcInvFixedForceScale );
	dst.contactCount = src.contactCount;
	vertexAccumOut[tid] = dst;
}
