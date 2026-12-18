#include <metal_stdlib>
using namespace metal;

#ifndef ORRA_AI_FRONTIER_GPU_MASSIVE_CROWD_SIM_H
#include "GpuMassiveCrowdSim.h"
#endif

using namespace engine::ai::frontier;
using namespace engine::ai::frontier::crowd_detail;

// ============================================================================
// 40-Core Apple Silicon Metal 100,000-Agent GPU Spatial-Hash Crowd Pipeline
//
// Executed inside ONE MTLComputeCommandEncoder for minimal dispatch overhead:
//   Pass 0  (gpuCrowdClear)            : Zero spatial histogram, counters & aux scratch
//   Pass 0b (gpuCrowdApplyDemotions)   : O(1) pop-free CPU->GPU hero re-insertion
//   Pass 1  (gpuCrowdHashCount)        : 2D Morton spatial hash + atomic cell histogram
//   Pass 2a (gpuCrowdPrefixSum512)     : Hardware simd_prefix_exclusive_sum multi-block scan
//   Pass 2b (gpuCrowdPrefixSumAddBlocks): Propagate scanned block offsets
//   Pass 2c (gpuCrowdScatter)          : Contiguous Morton-sorted scatter + ID->slot map
//   Pass 2d-1 (gpuCrowdSortCellsSmall) : In-place canonical agentId sort (cnt <= 16) + large-cell gather
//   Pass 2d-2 (gpuCrowdSortCellsLarge) : Threadgroup Batcher Odd-Even Mergesort for overfull cells (cnt > 16)
//   Pass 3  (gpuCrowdStepAvoidAndPanic): Coalesced 3x3 social-force / VO avoidance +
//                                        bidirectional lane formation + flow-field steering +
//                                        radial panic/stampede contagion wave (dt == 0 zero-motion safe)
//   Pass 4a (gpuCrowdLodAndPromote)    : Camera-proximity LOD + uncapped hero candidate gather
//   Pass 4b (gpuCrowdSelectPromotions) : Deterministic (dist, agentId, slot) selection before capping/marking
// ============================================================================

inline float2 sampleFlowFieldBilinear( const device half2* flowField, float2 posXZ,
									   constant GpuCrowdSimParams& params ) {
	if ( params.flowGridWidth == 0u || params.flowGridHeight == 0u )
		return float2( 0.0f );
	const float gx = ( posXZ.x - params.flowOriginXCm ) * params.flowInvCellSizeCm - 0.5f;
	const float gz = ( posXZ.y - params.flowOriginZCm ) * params.flowInvCellSizeCm - 0.5f;
	const float maxX = float( params.flowGridWidth - 1u );
	const float maxZ = float( params.flowGridHeight - 1u );
	const float cx = clamp( gx, 0.0f, maxX );
	const float cz = clamp( gz, 0.0f, maxZ );
	const uint32_t x0 = uint32_t( floor( cx ) );
	const uint32_t z0 = uint32_t( floor( cz ) );
	const uint32_t x1 = min( x0 + 1u, params.flowGridWidth - 1u );
	const uint32_t z1 = min( z0 + 1u, params.flowGridHeight - 1u );
	const float tx = cx - float( x0 );
	const float tz = cz - float( z0 );

	const uint32_t row0 = z0 * params.flowGridWidth;
	const uint32_t row1 = z1 * params.flowGridWidth;
	const float2 f00 = float2( flowField[row0 + x0] );
	const float2 f10 = float2( flowField[row0 + x1] );
	const float2 f01 = float2( flowField[row1 + x0] );
	const float2 f11 = float2( flowField[row1 + x1] );
	const float2 a = mix( f00, f10, tx );
	const float2 b = mix( f01, f11, tx );
	return mix( a, b, tz );
}

inline float2 safeNormalize2( float2 v, float2 fallback ) {
	const float lenSq = dot( v, v );
	return ( lenSq > 1e-8f ) ? ( v * rsqrt( lenSq ) ) : fallback;
}

// ============================================================================
// Pass 0: Clear spatial hash histogram, counters & auxiliary scratch
//   auxScratch[0] = top-level prefix-sum dummy block total
//   auxScratch[1] = count of large cells (cnt > 16) queued for Pass 2d-2
// ============================================================================
kernel void gpuCrowdClear( device uint32_t* cellCounts [[buffer( 0 )]],
						   device uint32_t* counters [[buffer( 1 )]],
						   device uint32_t* auxScratch [[buffer( 2 )]],
						   constant GpuCrowdSimParams& params [[buffer( 3 )]],
						   uint gid [[thread_position_in_grid]] ) {
	if ( gid < params.hashTableSize )
		cellCounts[gid] = 0u;
	if ( gid < kCrowdCounterCount )
		counters[gid] = 0u;
	if ( gid < 4u )
		auxScratch[gid] = 0u;
}

// ============================================================================
// Pass 0b: O(1) Pop-Free CPU -> GPU Hero Demotion Re-Insertion
// ============================================================================
kernel void gpuCrowdApplyDemotions( const device FrontierHeroDemotionRecord* demotions [[buffer( 0 )]],
									device FrontierCrowdAgent* agents [[buffer( 1 )]],
									const device uint32_t* agentIds [[buffer( 2 )]],
									const device uint32_t* agentIdToSlot [[buffer( 3 )]],
									device atomic_uint* counters [[buffer( 4 )]],
									constant GpuCrowdSimParams& params [[buffer( 5 )]],
									uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.demoteCount )
		return;
	const FrontierHeroDemotionRecord rec = demotions[gid];
	if ( rec.agentId >= params.maxAgents ) {
		atomic_fetch_add_explicit( &counters[3], 1u, memory_order_relaxed );
		return;
	}
	const uint32_t slot = agentIdToSlot[rec.agentId];
	if ( slot >= params.agentCount || agentIds[slot] != rec.agentId ) {
		atomic_fetch_add_explicit( &counters[3], 1u, memory_order_relaxed );
		return;
	}
	FrontierCrowdAgent restored = rec.agent;
	restored.flags = uint16_t(
		( restored.flags & ~uint16_t( kCrowdFlagPromotedHero | kCrowdFlagLodInitialized ) ) |
		kCrowdFlagActive );
	if ( restored.state == CrowdStatePromotedHero )
		restored.state = CrowdStateWalk;
	agents[slot] = restored;
	atomic_fetch_add_explicit( &counters[2], 1u, memory_order_relaxed );
}

// ============================================================================
// Pass 1: 2D Morton Spatial Hash + Atomic Cell Histogram + Local Rank Capture
// ============================================================================
kernel void gpuCrowdHashCount( const device FrontierCrowdAgent* agents [[buffer( 0 )]],
							   device atomic_uint* cellCounts [[buffer( 1 )]],
							   device uint32_t* agentCell [[buffer( 2 )]],
							   device uint32_t* agentRank [[buffer( 3 )]],
							   constant GpuCrowdSimParams& params [[buffer( 4 )]],
							   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.agentCount )
		return;
	const FrontierCrowdAgent a = agents[gid];
	const int2 cell = worldPosToCell2D( a.posXZ, params.invCellSizeCm );
	const uint32_t h = mortonSpatialHash2D( cell.x, cell.y, params.hashTableMask, params.hashTableBits );
	agentCell[gid] = h;
	agentRank[gid] = atomic_fetch_add_explicit( &cellCounts[h], 1u, memory_order_relaxed );
}

// ============================================================================
// Pass 2a: Hardware SIMD-Group Exclusive Prefix Sum (512 elements / threadgroup)
// Supports arbitrary grid/table sizes via 1, 2, or 3 scan levels (up to 134M cells).
// ============================================================================
kernel void
gpuCrowdPrefixSum512( const device uint32_t* inCounts [[buffer( 0 )]],
					  device uint32_t* outOffsets [[buffer( 1 )]], device uint32_t* blockSums [[buffer( 2 )]],
					  constant GpuCrowdSimParams& params [[buffer( 3 )]],
					  uint tid [[thread_index_in_threadgroup]], uint tgid [[threadgroup_position_in_grid]],
					  uint lane [[thread_index_in_simdgroup]], uint sg [[simdgroup_index_in_threadgroup]],
					  uint numSg [[simdgroups_per_threadgroup]] ) {
	threadgroup uint32_t sgTotals[32];
	threadgroup uint32_t sgOffsets[32];

	const uint32_t base = tgid * kCrowdScanBlockElements;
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
		const uint32_t x = ( lane < numSg ) ? sgTotals[lane] : 0u;
		const uint32_t ex = simd_prefix_exclusive_sum( x );
		const uint32_t total = simd_sum( x );
		if ( lane < numSg )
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

// ============================================================================
// Pass 2b: Add Scanned Block Offsets Back Into Child Prefix Array
// ============================================================================
kernel void gpuCrowdPrefixSumAddBlocks( device uint32_t* offsets [[buffer( 0 )]],
										const device uint32_t* scannedBlockSums [[buffer( 1 )]],
										constant GpuCrowdSimParams& params [[buffer( 2 )]],
										uint gid [[thread_position_in_grid]] ) {
	const uint32_t idx0 = 2u * gid;
	if ( idx0 >= params.scanElementCount )
		return;
	const uint32_t idx1 = idx0 + 1u;
	const uint32_t blockIdx = idx0 / kCrowdScanBlockElements;
	const uint32_t blockOff = scannedBlockSums[blockIdx];
	offsets[idx0] += blockOff;
	if ( idx1 < params.scanElementCount )
		offsets[idx1] += blockOff;
}

// ============================================================================
// Pass 2c: Zero-Atomic Morton-Coherent Agent Scatter + O(1) ID->Slot Table Update
// ============================================================================
kernel void gpuCrowdScatter(
	const device FrontierCrowdAgent* agentsIn [[buffer( 0 )]],
	const device uint32_t* agentIdsIn [[buffer( 1 )]], const device uint32_t* agentCell [[buffer( 2 )]],
	const device uint32_t* agentRank [[buffer( 3 )]], const device uint32_t* cellOffsets [[buffer( 4 )]],
	device FrontierCrowdAgent* agentsSorted [[buffer( 5 )]], device uint32_t* agentIdsSorted [[buffer( 6 )]],
	device uint32_t* agentIdToSlot [[buffer( 7 )]], constant GpuCrowdSimParams& params [[buffer( 8 )]],
	uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.agentCount )
		return;
	const uint32_t h = agentCell[gid];
	const uint32_t slot = cellOffsets[h] + agentRank[gid];
	const uint32_t id = agentIdsIn[gid];
	agentsSorted[slot] = agentsIn[gid];
	agentIdsSorted[slot] = id;
	if ( id < params.maxAgents )
		agentIdToSlot[id] = slot;
}

// ============================================================================
// Pass 2d-1: Deterministic Within-Cell Canonical Sort by Ascending agentId (cnt <= 16)
// Eliminates GPU atomic-arrival-order dependence with zero register-array spills!
// Cells with cnt > 16 are collected into largeCellList for parallel Pass 2d-2.
// ============================================================================
kernel void gpuCrowdSortCellsSmall( const device uint32_t* cellCounts [[buffer( 0 )]],
									const device uint32_t* cellOffsets [[buffer( 1 )]],
									device FrontierCrowdAgent* agentsSorted [[buffer( 2 )]],
									device uint32_t* agentIdsSorted [[buffer( 3 )]],
									device uint32_t* agentIdToSlot [[buffer( 4 )]],
									device uint32_t* largeCellList [[buffer( 5 )]],
									device atomic_uint* auxScratch [[buffer( 6 )]],
									constant GpuCrowdSimParams& params [[buffer( 7 )]],
									uint h [[thread_position_in_grid]] ) {
	if ( h >= params.hashTableSize )
		return;
	const uint32_t cnt = cellCounts[h];
	if ( cnt <= 1u )
		return;
	if ( cnt > 16u ) {
		const uint32_t idx = atomic_fetch_add_explicit( &auxScratch[1], 1u, memory_order_relaxed );
		if ( idx < params.maxAgents )
			largeCellList[idx] = h;
		return;
	}

	const uint32_t start = cellOffsets[h];
	if ( cnt == 2u ) {
		const uint32_t id0 = agentIdsSorted[start];
		const uint32_t id1 = agentIdsSorted[start + 1u];
		if ( id0 > id1 ) {
			const FrontierCrowdAgent a0 = agentsSorted[start];
			agentsSorted[start] = agentsSorted[start + 1u];
			agentsSorted[start + 1u] = a0;
			agentIdsSorted[start] = id1;
			agentIdsSorted[start + 1u] = id0;
			if ( id1 < params.maxAgents )
				agentIdToSlot[id1] = start;
			if ( id0 < params.maxAgents )
				agentIdToSlot[id0] = start + 1u;
		}
		return;
	}

	bool alreadySorted = true;
	uint32_t prevId = agentIdsSorted[start];
	for ( uint32_t i = 1u; i < cnt; ++i ) {
		const uint32_t curId = agentIdsSorted[start + i];
		if ( curId < prevId ) {
			alreadySorted = false;
			break;
		}
		prevId = curId;
	}
	if ( alreadySorted )
		return;

	for ( uint32_t i = 1u; i < cnt; ++i ) {
		const uint32_t keyId = agentIdsSorted[start + i];
		const FrontierCrowdAgent keyAgent = agentsSorted[start + i];
		uint32_t j = i;
		while ( j > 0u ) {
			const uint32_t leftId = agentIdsSorted[start + j - 1u];
			if ( leftId <= keyId )
				break;
			agentIdsSorted[start + j] = leftId;
			agentsSorted[start + j] = agentsSorted[start + j - 1u];
			--j;
		}
		agentIdsSorted[start + j] = keyId;
		agentsSorted[start + j] = keyAgent;
	}

	for ( uint32_t i = 0u; i < cnt; ++i ) {
		const uint32_t id = agentIdsSorted[start + i];
		if ( id < params.maxAgents )
			agentIdToSlot[id] = start + i;
	}
}

// ============================================================================
// Pass 2d-2: Threadgroup-Parallel Deterministic Sort for Overfull Cells (cnt > 16)
// Uses exact arbitrary-N Batcher Odd-Even Mergesort in SRAM (<= 512) or device memory (> 512)
// with zero extra VRAM allocation so overfull cells produce bit-identical neighbor order!
// ============================================================================
kernel void gpuCrowdSortCellsLarge( const device uint32_t* cellCounts [[buffer( 0 )]],
									const device uint32_t* cellOffsets [[buffer( 1 )]],
									const device uint32_t* largeCellList [[buffer( 2 )]],
									const device uint32_t* auxScratch [[buffer( 3 )]],
									device FrontierCrowdAgent* agentsSorted [[buffer( 4 )]],
									device uint32_t* agentIdsSorted [[buffer( 5 )]],
									device FrontierCrowdAgent* agentsScratch [[buffer( 6 )]],
									device uint32_t* agentRankScratch [[buffer( 7 )]],
									device uint32_t* agentIdToSlot [[buffer( 8 )]],
									constant GpuCrowdSimParams& params [[buffer( 9 )]],
									uint tid [[thread_index_in_threadgroup]],
									uint tgSize [[threads_per_threadgroup]],
									uint tgid [[threadgroup_position_in_grid]],
									uint numTgs [[threadgroups_per_grid]] ) {
	threadgroup uint32_t sIds[512];
	threadgroup uint32_t sSrc[512];

	const uint32_t largeCount = min( auxScratch[1], params.maxAgents );
	for ( uint32_t li = tgid; li < largeCount; li += numTgs ) {
		const uint32_t h = largeCellList[li];
		const uint32_t start = cellOffsets[h];
		const uint32_t cnt = cellCounts[h];
		if ( cnt <= 1u )
			continue;

		if ( cnt <= 512u ) {
			for ( uint32_t i = tid; i < cnt; i += tgSize ) {
				sIds[i] = agentIdsSorted[start + i];
				sSrc[i] = start + i;
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );

			for ( uint32_t p = 1u; p < cnt; p <<= 1u ) {
				const uint32_t blockMask = ~( ( p << 1u ) - 1u );
				for ( uint32_t k = p; k > 0u; k >>= 1u ) {
					for ( uint32_t a = tid; a < cnt - k; a += tgSize ) {
						const bool isLeft = ( k == p ) ? ( ( a & k ) == 0u ) : ( ( a & k ) != 0u );
						if ( isLeft && ( a & blockMask ) == ( ( a + k ) & blockMask ) ) {
							const uint32_t idA = sIds[a];
							const uint32_t idB = sIds[a + k];
							if ( idA > idB ) {
								sIds[a] = idB;
								sIds[a + k] = idA;
								const uint32_t srcA = sSrc[a];
								sSrc[a] = sSrc[a + k];
								sSrc[a + k] = srcA;
							}
						}
					}
					threadgroup_barrier( mem_flags::mem_threadgroup );
				}
			}

			for ( uint32_t i = tid; i < cnt; i += tgSize )
				agentsScratch[start + i] = agentsSorted[sSrc[i]];
			threadgroup_barrier( mem_flags::mem_device );
			for ( uint32_t i = tid; i < cnt; i += tgSize ) {
				const uint32_t slot = start + i;
				const uint32_t id = sIds[i];
				agentsSorted[slot] = agentsScratch[slot];
				agentIdsSorted[slot] = id;
				if ( id < params.maxAgents )
					agentIdToSlot[id] = slot;
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
		} else {
			for ( uint32_t i = tid; i < cnt; i += tgSize )
				agentRankScratch[start + i] = start + i;
			threadgroup_barrier( mem_flags::mem_device );

			for ( uint32_t p = 1u; p < cnt; p <<= 1u ) {
				const uint32_t blockMask = ~( ( p << 1u ) - 1u );
				for ( uint32_t k = p; k > 0u; k >>= 1u ) {
					for ( uint32_t a = tid; a < cnt - k; a += tgSize ) {
						const bool isLeft = ( k == p ) ? ( ( a & k ) == 0u ) : ( ( a & k ) != 0u );
						if ( isLeft && ( a & blockMask ) == ( ( a + k ) & blockMask ) ) {
							const uint32_t ia = start + a;
							const uint32_t ib = start + a + k;
							const uint32_t idA = agentIdsSorted[ia];
							const uint32_t idB = agentIdsSorted[ib];
							if ( idA > idB ) {
								agentIdsSorted[ia] = idB;
								agentIdsSorted[ib] = idA;
								const uint32_t srcA = agentRankScratch[ia];
								agentRankScratch[ia] = agentRankScratch[ib];
								agentRankScratch[ib] = srcA;
							}
						}
					}
					threadgroup_barrier( mem_flags::mem_device );
				}
			}

			for ( uint32_t i = tid; i < cnt; i += tgSize )
				agentsScratch[start + i] = agentsSorted[agentRankScratch[start + i]];
			threadgroup_barrier( mem_flags::mem_device );
			for ( uint32_t i = tid; i < cnt; i += tgSize ) {
				const uint32_t slot = start + i;
				const uint32_t id = agentIdsSorted[slot];
				agentsSorted[slot] = agentsScratch[slot];
				if ( id < params.maxAgents )
					agentIdToSlot[id] = slot;
			}
			threadgroup_barrier( mem_flags::mem_device );
		}
	}
}

// ============================================================================
// Pass 3: Coalesced 3x3 Social-Force + Predictive Velocity-Obstacle Avoidance +
//         Bidirectional Lane Formation + Flow-Field Steering + Radial Panic Wave
// ============================================================================
kernel void gpuCrowdStepAvoidAndPanic(
	const device FrontierCrowdAgent* agentsSorted [[buffer( 0 )]],
	const device uint32_t* cellCounts [[buffer( 1 )]], const device uint32_t* cellOffsets [[buffer( 2 )]],
	const device half2* flowField [[buffer( 3 )]], const device CrowdThreatImpulse* threats [[buffer( 4 )]],
	device FrontierCrowdAgent* agentsOut [[buffer( 5 )]], device atomic_uint* counters [[buffer( 6 )]],
	constant GpuCrowdSimParams& params [[buffer( 7 )]], uint s [[thread_position_in_grid]],
	uint lane [[thread_index_in_simdgroup]] ) {
	uint32_t localActive = 0u;
	uint32_t localPanicked = 0u;
	uint32_t localOverlaps = 0u;
	uint32_t localOverfullTruncs = 0u;

	if ( s < params.agentCount ) {
		const FrontierCrowdAgent a = agentsSorted[s];
		const bool isActive = ( a.flags & kCrowdFlagActive ) != 0u;
		const bool isPromoted = ( a.flags & kCrowdFlagPromotedHero ) != 0u;

		if ( !isActive || isPromoted ) {
			agentsOut[s] = a;
		} else {
			localActive = 1u;
			const float dt = params.dt;
			const float2 posA = a.posXZ;
			const float2 velA = a.velXZ;
			const float headingA = unpackHeadingSnorm( a.headingSnorm );
			const float2 fwdA = float2( cos( headingA ), sin( headingA ) );
			float panicA = unpackPanicUnorm( a.panicUnorm );

			// 1. Preferred goal / flow-field velocity
			float2 toGoal = a.goalXZ - posA;
			const float goalDistSq = dot( toGoal, toGoal );
			const float goalDist = sqrt( max( goalDistSq, 1e-8f ) );
			float2 prefDir = ( goalDist > 1e-3f ) ? ( toGoal / goalDist ) : fwdA;
			float speedFactor = 1.0f;

			if ( ( a.flags & kCrowdFlagUseFlowField ) != 0u && params.flowGridWidth > 0u ) {
				const float2 flowVec = sampleFlowFieldBilinear( flowField, posA, params );
				const float flowLenSq = dot( flowVec, flowVec );
				if ( flowLenSq > 1e-6f ) {
					const float2 flowDir = flowVec * rsqrt( flowLenSq );
					if ( ( a.flags & kCrowdFlagBlendGoalWithFlow ) != 0u && goalDist > 1e-3f )
						prefDir = safeNormalize2( flowDir * 0.7f + prefDir * 0.3f, flowDir );
					else
						prefDir = flowDir;
				}
			} else if ( goalDist < params.arrivalRadiusCm ) {
				speedFactor = goalDist / max( params.arrivalRadiusCm, 1.0f );
			}

			// 2. Direct radial threat / explosion impulses & sustained threats
			float2 threatFleeForce = float2( 0.0f );
			float threatPanicImpulse = 0.0f;
			float threatPanicSustained = 0.0f;
			for ( uint32_t t = 0u; t < params.threatCount; ++t ) {
				const CrowdThreatImpulse thr = threats[t];
				if ( ( thr.flags & kCrowdThreatFlagActive ) == 0u )
					continue;
				const float2 d = posA - thr.posXZ;
				const float dSq = dot( d, d );
				const float rSq = thr.radiusCm * thr.radiusCm;
				if ( dSq < rSq ) {
					const float dist = sqrt( max( dSq, 1e-4f ) );
					const float norm = clamp( 1.0f - dist / max( thr.radiusCm, 1.0f ), 0.0f, 1.0f );
					const float falloff = pow( norm, max( thr.falloffPower, 0.25f ) );
					if ( ( thr.flags & kCrowdThreatFlagSustained ) != 0u ) {
						if ( dt > 0.0f )
							threatPanicSustained += thr.intensity * falloff * dt;
					} else {
						threatPanicImpulse = max( threatPanicImpulse, thr.intensity * falloff );
					}
					if ( dt > 0.0f ) {
						const float2 away = ( dist > 1e-2f ) ? ( d / dist ) : fwdA;
						threatFleeForce += away * ( params.threatFleeStrength * thr.fleeWeight * falloff );
					}
				}
			}

			// Zero-time notification (dt == 0): consume discrete threat panic impulses once
			// without stepping motion, velocity, heading, or panic decay!
			if ( dt <= 0.0f ) {
				FrontierCrowdAgent outA = a;
				if ( threatPanicImpulse > 0.0f ) {
					panicA = clamp( panicA + threatPanicImpulse, 0.0f, 1.0f );
					outA.panicUnorm = packPanicUnorm( panicA );
					if ( panicA >= params.panicFleeThreshold )
						outA.state = CrowdStateFlee;
				}
				if ( panicA >= params.panicFleeThreshold )
					localPanicked = 1u;
				agentsOut[s] = outA;
			} else {
			// 3. Coalesced 3x3 neighborhood avoidance, lane formation, & panic contagion wave
			float2 socialForce = float2( 0.0f );
			float2 voForce = float2( 0.0f );
			float2 laneForce = float2( 0.0f );
			float2 posCorr = float2( 0.0f );
			float2 panicGrad = float2( 0.0f );
			float2 panicAlignVel = float2( 0.0f );
			float panicAlignWeight = 0.0f;
			float excessPanicSum = 0.0f;
			float excessPanicWeight = 0.0f;

			const bool doAvoid = ( a.flags & kCrowdFlagNoAvoidance ) == 0u;
			const int2 cellA = worldPosToCell2D( posA, params.invCellSizeCm );
			const float minSep = 2.0f * params.agentRadiusCm;
			const float avoidRadius = minSep * params.safetyMarginScale;
			const float nbRad = max( params.neighborRadiusCm, params.panicContagionRadiusCm );
			const float nbRadSq = nbRad * nbRad;
			const float avoidRadSq = params.neighborRadiusCm * params.neighborRadiusCm;
			const float invSocRange = 1.0f / max( params.socialForceRangeCm, 1.0f );
			const float invPanicRad = 1.0f / max( params.panicContagionRadiusCm, 1.0f );
			const float alignRadSq = params.laneAlignmentRadiusCm * params.laneAlignmentRadiusCm;

			const float2 dirA = safeNormalize2( prefDir, fwdA );
			// Right-hand lateral normal in XZ plane (clockwise 90 deg from intended forward direction).
			const float2 rightA = float2( dirA.y, -dirA.x );
			float2 contactVelCorr = float2( 0.0f );
			float2 contactForce = float2( 0.0f );

			const uint16_t panicARaw = a.panicUnorm;
			const uint16_t panicFleeRaw = packPanicUnorm( params.panicFleeThreshold );
			const uint16_t panicMinContagionRaw = uint16_t( min( uint32_t( panicARaw ) + 655u, 65535u ) );

			const uint32_t xBits = min( ( params.hashTableBits + 1u ) >> 1u, 16u );
			const uint32_t zBits = min( params.hashTableBits >> 1u, 16u );
			const int32_t xNegMax = ( xBits > 0u ) ? int32_t( 1u << ( xBits - 1u ) ) : 0;
			const int32_t xPosMax = ( xBits > 0u ) ? int32_t( ( ( 1u << xBits ) - 1u ) >> 1u ) : 0;
			const int32_t zNegMax = ( zBits > 0u ) ? int32_t( 1u << ( zBits - 1u ) ) : 0;
			const int32_t zPosMax = ( zBits > 0u ) ? int32_t( ( ( 1u << zBits ) - 1u ) >> 1u ) : 0;
			const int2 minCell = worldPosToCell2D( posA - float2( nbRad ), params.invCellSizeCm );
			const int2 maxCell = worldPosToCell2D( posA + float2( nbRad ), params.invCellSizeCm );
			const int32_t minDx = max( minCell.x - cellA.x, -xNegMax );
			const int32_t maxDx = min( maxCell.x - cellA.x, xPosMax );
			const int32_t minDz = max( minCell.y - cellA.y, -zNegMax );
			const int32_t maxDz = min( maxCell.y - cellA.y, zPosMax );
			const int32_t maxRing = max( max( -minDx, maxDx ), max( -minDz, maxDz ) );
			const float cellSizeCm = 1.0f / max( params.invCellSizeCm, 1e-6f );

			uint32_t evaluated = 0u;
			const uint32_t ring0Cap = crowdRing0NeighborCap( params.maxNeighborsPerAgent, maxRing );
			for ( int32_t ring = 0; ring <= maxRing && evaluated < params.maxNeighborsPerAgent; ++ring ) {
				const int32_t ringCount = ( ring == 0 ) ? 1 : ( 8 * ring );
				for ( int32_t step = 0; step < ringCount && evaluated < params.maxNeighborsPerAgent; ++step ) {
					int32_t dxCell = 0;
					int32_t dzCell = 0;
					if ( ring > 0 ) {
						const int32_t sideLen = 2 * ring;
						const int32_t side = step / sideLen;
						const int32_t off = step - side * sideLen;
						if ( side == 0 ) {
							dxCell = -ring + off;
							dzCell = -ring;
						} else if ( side == 1 ) {
							dxCell = ring;
							dzCell = -ring + off;
						} else if ( side == 2 ) {
							dxCell = ring - off;
							dzCell = ring;
						} else {
							dxCell = -ring;
							dzCell = ring - off;
						}
					}
					if ( dxCell < minDx || dxCell > maxDx || dzCell < minDz || dzCell > maxDz )
						continue;
					const int2 nbCell = cellA + int2( dxCell, dzCell );
					if ( ring > 0 ) {
						const float cxMin = float( nbCell.x ) * cellSizeCm;
						const float czMin = float( nbCell.y ) * cellSizeCm;
						const float dxBox = max( max( cxMin - posA.x, posA.x - ( cxMin + cellSizeCm ) ), 0.0f );
						const float dzBox = max( max( czMin - posA.y, posA.y - ( czMin + cellSizeCm ) ), 0.0f );
						if ( dxBox * dxBox + dzBox * dzBox > nbRadSq )
							continue;
					}
					const uint32_t h =
						mortonSpatialHash2D( nbCell.x, nbCell.y, params.hashTableMask, params.hashTableBits );
					const uint32_t cnt = cellCounts[h];
					if ( cnt == 0u )
						continue;
					const uint32_t start = cellOffsets[h];
					const uint32_t remaining = params.maxNeighborsPerAgent - evaluated;
					const uint32_t cellCap = ( ring == 0 ) ? min( remaining, ring0Cap ) : remaining;
					const bool overfullCell = ( cnt > cellCap );
					if ( overfullCell )
						++localOverfullTruncs;
					const uint32_t visitCount = overfullCell ? cellCap : cnt;

					for ( uint32_t k = 0u; k < visitCount && evaluated < params.maxNeighborsPerAgent; ++k ) {
						const uint32_t off = overfullCell ? crowdSampleCellOffset( s, cnt, visitCount, k ) : k;
						const uint32_t b = start + off;
						if ( b == s )
							continue;
						const FrontierCrowdAgent nb = agentsSorted[b];
						if ( ( nb.flags & kCrowdFlagActive ) == 0u ||
							 ( nb.flags & kCrowdFlagPromotedHero ) != 0u )
							continue;

						const float2 diff = posA - nb.posXZ;
						const float distSq = dot( diff, diff );
						const uint16_t panicBRaw = nb.panicUnorm;
						const bool hasPanicSignal =
							( panicBRaw > panicMinContagionRaw ) || ( panicBRaw >= panicFleeRaw );
						const bool inAvoidRange = doAvoid && ( distSq <= avoidRadSq );

						// Fast reject: skip sqrt/trig/social work for calm agents outside avoidance radius!
						if ( !inAvoidRange && ( !hasPanicSignal || distSq > nbRadSq ) )
							continue;

						++evaluated;
						const float invDist = rsqrt( max( distSq, 1e-4f ) );
						const float dist = distSq * invDist;
						const float2 nAB = ( distSq > 1e-4f ) ? ( diff * invDist ) : float2( 1.0f, 0.0f );

						// Track overlapping neighbor pairs (each pair counted once via b > s).
						if ( dist < minSep && b > s )
							++localOverlaps;

						// (a) Panic contagion wave (diffuses radially from high-panic neighbors)
						if ( hasPanicSignal && dist < params.panicContagionRadiusCm ) {
							const float panicB = unpackPanicUnorm( panicBRaw );
							const float wBase = 1.0f - dist * invPanicRad;
							if ( panicBRaw > panicMinContagionRaw ) {
								const float excess = panicB - panicA;
								excessPanicSum += excess * wBase;
								excessPanicWeight += wBase;
								// Gradient points away from higher-panic source B only when B is stationary or
								// fleeing toward A (prevents decaying wake behind an expanding wavefront from
								// pulling agents back!).
								if ( dot( nAB, nb.velXZ ) >= -10.0f )
									panicGrad += nAB * ( excess * wBase );
							}
							if ( panicBRaw >= panicFleeRaw ) {
								const float w = wBase * panicB;
								panicAlignVel += nb.velXZ * w;
								panicAlignWeight += w;
							}
						}

						if ( !inAvoidRange )
							continue;

						// (b) Helbing-Molnar social-force repulsion + hard overlap body response
						const float gap = minSep - dist;
						const float socExp = exp( clamp( gap * invSocRange, -12.0f, 4.0f ) );
						socialForce += nAB * ( params.socialForceStrength * socExp );
						if ( gap > 0.0f ) {
							contactForce += nAB * ( params.contactStiffness * ( gap / max( minSep, 1.0f ) ) );
							posCorr += nAB * ( gap * params.positionCorrectionGain );
							// Inelastic contact normal velocity projection prevents interpenetration on head-on
							// encounters.
							const float vRelN = dot( velA - nb.velXZ, nAB );
							if ( vRelN < 0.0f )
								contactVelCorr += nAB * ( -0.55f * vRelN );
						}

						// (c) Predictive Velocity-Obstacle (TTC) collision avoidance
						const float2 relPos = -diff;
						const float2 relVel = velA - nb.velXZ;
						const float approach = dot( relPos, relVel );
						if ( approach > 0.0f ) {
							const float relSpeedSq = max( dot( relVel, relVel ), 1.0f );
							const float tClosest = clamp( approach / relSpeedSq, 0.0f, params.timeHorizonSec );
							const float2 predDiff = diff + relVel * tClosest;
							const float predDistSq = dot( predDiff, predDiff );
							if ( predDistSq < avoidRadius * avoidRadius ) {
								const float invPred = rsqrt( max( predDistSq, 1e-4f ) );
								const float predDist = predDistSq * invPred;
								const float2 predDir = ( predDistSq > 1e-4f ) ? ( predDiff * invPred ) : rightA;
								const float urgency = ( avoidRadius - predDist ) /
													  ( max( avoidRadius, 1.0f ) * max( tClosest, 0.12f ) );
								voForce += predDir * ( params.socialForceStrength * min( urgency, 1.5f ) );
							}
						}

						// (d) Bidirectional lane formation:
						//     Opposing headings -> consistent right-hand sidestep (spontaneous counter-flow
						//     lanes!) Same-direction headings -> gentle drafting / lateral velocity alignment
						const float nbVelSq = dot( nb.velXZ, nb.velXZ );
						float2 dirB;
						if ( nbVelSq > 25.0f ) {
							dirB = nb.velXZ * rsqrt( nbVelSq );
						} else {
							const float headingB = unpackHeadingSnorm( nb.headingSnorm );
							dirB = float2( cos( headingB ), sin( headingB ) );
						}
						const float dirDot = dot( dirA, dirB );

						if ( panicA < params.panicFleeThreshold && dirDot < -0.25f ) {
							// Check if opposing neighbor is ahead of us in our travel cone.
							const float ahead = dot( relPos, dirA );
							if ( ahead > -params.agentRadiusCm ) {
								const float prox = 1.0f - dist / max( params.neighborRadiusCm, 1.0f );
								const float headOn = clamp( -dirDot, 0.0f, 1.0f );
								laneForce += rightA * ( params.laneRightBiasStrength * prox * headOn );
							}
						} else if ( dirDot > 0.55f && distSq < alignRadSq ) {
							const float alignProx = 1.0f - dist / max( params.laneAlignmentRadiusCm, 1.0f );
							laneForce +=
								( nb.velXZ - velA ) * ( params.laneAlignmentStrength * alignProx * 0.02f );
						}
					}
				}
			}

			// 4. Update panic state (contagion diffusion + direct threats - natural decay)
			if ( excessPanicWeight > 1e-5f ) {
				const float avgExcess = excessPanicSum / excessPanicWeight;
				panicA = clamp( panicA + params.panicContagionRate * dt * avgExcess, 0.0f, 1.0f );
			}
			const float threatPanicTotal = threatPanicImpulse + threatPanicSustained;
			if ( threatPanicTotal > 0.0f ) {
				panicA = clamp( panicA + threatPanicTotal, 0.0f, 1.0f );
			} else {
				panicA = max( 0.0f, panicA - params.panicDecayRate * dt );
			}

			if ( panicA >= params.panicFleeThreshold )
				localPanicked = 1u;

			// 5. Combine goal velocity with panic stampede flee velocity
			const float boostedDesired =
				params.desiredSpeedCmS * ( 1.0f + params.panicSpeedBoostScale * panicA ) * speedFactor;
			const float maxSpeedNow = params.maxSpeedCmS * ( 1.0f + params.panicSpeedBoostScale * panicA );
			float2 desiredVel = prefDir * boostedDesired;

			if ( panicA >= params.panicFleeThreshold ) {
				float2 fleeVec = threatFleeForce;
				if ( dot( panicGrad, panicGrad ) > 1e-6f ) {
					fleeVec +=
						safeNormalize2( panicGrad, fwdA ) * ( params.panicGradientFleeStrength * panicA );
				}
				if ( panicAlignWeight > 1e-4f ) {
					const float2 avgPanickedVel = panicAlignVel / panicAlignWeight;
					if ( dot( avgPanickedVel, avgPanickedVel ) > 25.0f )
						fleeVec += safeNormalize2( avgPanickedVel, fwdA ) *
								   ( params.panicGradientFleeStrength * 0.65f * panicA );
				}
				// Preserve body-heading flee momentum while panicked (immune to single-frame contact bounce!).
				if ( dot( velA, velA ) > 25.0f || dot( threatFleeForce, threatFleeForce ) > 1e-4f ) {
					fleeVec += fwdA * ( params.panicGradientFleeStrength * 0.55f * panicA );
				}
				if ( dot( fleeVec, fleeVec ) > 1e-4f ) {
					const float2 fleeDir = safeNormalize2( fleeVec, fwdA );
					const float fleeSpeed =
						params.desiredSpeedCmS * ( 1.0f + params.panicSpeedBoostScale * panicA );
					desiredVel = fleeDir * fleeSpeed;
				}
			}

			// 6. Optional corridor / arena boundary soft wall repulsion
			float2 wallForce = float2( 0.0f );
			if ( params.boundsEnabled != 0u ) {
				const float wallDist = max( params.wallRepulsionDistCm, 1.0f );
				const float dMinX = ( posA.x - params.boundsMinXCm ) - params.agentRadiusCm;
				const float dMaxX = ( params.boundsMaxXCm - posA.x ) - params.agentRadiusCm;
				const float dMinZ = ( posA.y - params.boundsMinZCm ) - params.agentRadiusCm;
				const float dMaxZ = ( params.boundsMaxZCm - posA.y ) - params.agentRadiusCm;
				if ( dMinX < wallDist )
					wallForce.x += params.wallRepulsionStrength * clamp( 1.0f - dMinX / wallDist, 0.0f, 2.0f );
				if ( dMaxX < wallDist )
					wallForce.x -= params.wallRepulsionStrength * clamp( 1.0f - dMaxX / wallDist, 0.0f, 2.0f );
				if ( dMinZ < wallDist )
					wallForce.y += params.wallRepulsionStrength * clamp( 1.0f - dMinZ / wallDist, 0.0f, 2.0f );
				if ( dMaxZ < wallDist )
					wallForce.y -= params.wallRepulsionStrength * clamp( 1.0f - dMaxZ / wallDist, 0.0f, 2.0f );
			}

			// 7. Integrate velocity, position, and turn-rate-limited heading
			// Voluntary steering is bounded by maxAccelCmS2; physical contact & wall impulses remain
			// responsive!
			const float2 goalAccel = ( desiredVel - velA ) / max( params.relaxationTimeSec, 0.05f );
			float2 steerAccel = goalAccel + socialForce + voForce + laneForce + threatFleeForce;
			const float maxAccelNow = params.maxAccelCmS2 * ( 1.0f + 0.5f * panicA );
			const float steerLenSq = dot( steerAccel, steerAccel );
			if ( steerLenSq > maxAccelNow * maxAccelNow )
				steerAccel *= maxAccelNow * rsqrt( steerLenSq );

			float2 velNew = velA + ( steerAccel + contactForce + wallForce ) * dt +
							( doAvoid ? contactVelCorr : float2( 0.0f ) );
			const float velLenSq = dot( velNew, velNew );
			if ( velLenSq > maxSpeedNow * maxSpeedNow )
				velNew *= maxSpeedNow * rsqrt( velLenSq );

			// Clamp positional projection per substep for stability
			const float maxCorr = params.agentRadiusCm * 0.65f;
			const float corrLenSq = dot( posCorr, posCorr );
			if ( corrLenSq > maxCorr * maxCorr )
				posCorr *= maxCorr * rsqrt( corrLenSq );

			float2 posNew = posA + velNew * dt + ( doAvoid ? posCorr : float2( 0.0f ) );

			if ( params.boundsEnabled != 0u ) {
				const float minX = params.boundsMinXCm + params.agentRadiusCm;
				const float maxX = params.boundsMaxXCm - params.agentRadiusCm;
				const float minZ = params.boundsMinZCm + params.agentRadiusCm;
				const float maxZ = params.boundsMaxZCm - params.agentRadiusCm;
				if ( posNew.x < minX ) {
					posNew.x = minX;
					velNew.x = max( 0.0f, velNew.x );
				} else if ( posNew.x > maxX ) {
					posNew.x = maxX;
					velNew.x = min( 0.0f, velNew.x );
				}
				if ( posNew.y < minZ ) {
					posNew.y = minZ;
					velNew.y = max( 0.0f, velNew.y );
				} else if ( posNew.y > maxZ ) {
					posNew.y = maxZ;
					velNew.y = min( 0.0f, velNew.y );
				}
			}

			float headingNew = headingA;
			const float newSpeedSq = dot( velNew, velNew );
			if ( newSpeedSq > 16.0f ) {
				const float targetHeading = atan2( velNew.y, velNew.x );
				const float delta = wrapAnglePi( targetHeading - headingA );
				const float maxDelta = params.maxTurnRateRadS * dt;
				headingNew = wrapAnglePi( headingA + clamp( delta, -maxDelta, maxDelta ) );
			}

			uint8_t stateNew = CrowdStateIdle;
			if ( panicA >= params.panicFleeThreshold )
				stateNew = CrowdStateFlee;
			else if ( newSpeedSq > ( params.desiredSpeedCmS * params.desiredSpeedCmS * 1.3f ) )
				stateNew = CrowdStateRun;
			else if ( newSpeedSq > 25.0f )
				stateNew = CrowdStateWalk;

			FrontierCrowdAgent outA = a;
			outA.posXZ = posNew;
			outA.velXZ = velNew;
			outA.headingSnorm = packHeadingSnorm( headingNew );
			outA.panicUnorm = packPanicUnorm( panicA );
			outA.state = stateNew;
			agentsOut[s] = outA;
			}
		}
	}

	// SIMD-coalesced telemetry atomics (32x fewer global atomic ops!)
	const uint32_t sgActive = simd_sum( localActive );
	const uint32_t sgPanicked = simd_sum( localPanicked );
	const uint32_t sgOverlaps = simd_sum( localOverlaps );
	const uint32_t sgOverfull = simd_sum( localOverfullTruncs );
	if ( lane == 0u ) {
		if ( sgActive > 0u )
			atomic_fetch_add_explicit( &counters[4], sgActive, memory_order_relaxed );
		if ( sgPanicked > 0u )
			atomic_fetch_add_explicit( &counters[5], sgPanicked, memory_order_relaxed );
		if ( sgOverlaps > 0u )
			atomic_fetch_add_explicit( &counters[6], sgOverlaps, memory_order_relaxed );
		if ( sgOverfull > 0u )
			atomic_fetch_add_explicit( &counters[7], sgOverfull, memory_order_relaxed );
	}
}

// ============================================================================
// Pass 4a: Camera-Proximity LOD Classification & Uncapped Hero Candidate Gather
// Collects ALL eligible hero candidates into scratch (candSlots / candDistKeys)
// BEFORE capping or marking kCrowdFlagPromotedHero so Pass 4b selects deterministically!
// ============================================================================
kernel void gpuCrowdLodAndPromote( device FrontierCrowdAgent* agents [[buffer( 0 )]],
								   device uint32_t* outCandSlots [[buffer( 1 )]],
								   device uint32_t* outCandDistKeys [[buffer( 2 )]],
								   device atomic_uint* counters [[buffer( 3 )]],
								   constant GpuCrowdSimParams& params [[buffer( 4 )]],
								   uint s [[thread_position_in_grid]],
								   uint tid [[thread_index_in_threadgroup]],
								   uint tgSize [[threads_per_threadgroup]],
								   uint lane [[thread_index_in_simdgroup]],
								   uint sg [[simdgroup_index_in_threadgroup]],
								   uint numSg [[simdgroups_per_threadgroup]] ) {
	threadgroup uint32_t tgPromoCounts[32];
	threadgroup uint32_t tgPromoOffsets[32];
	threadgroup uint32_t tgLod0[32];
	threadgroup uint32_t tgLod1[32];
	threadgroup uint32_t tgLod2[32];
	threadgroup uint32_t tgLod3[32];
	threadgroup uint32_t tgGlobalPromoBase;

	uint32_t c0 = 0u;
	uint32_t c1 = 0u;
	uint32_t c2 = 0u;
	uint32_t c3 = 0u;
	FrontierCrowdAgent a{};
	uint16_t oldFlags = 0u;
	uint32_t lod = CrowdLodFar;
	float distSq = 0.0f;
	bool validActive = false;
	bool wantsPromote = false;

	if ( s < params.agentCount ) {
		a = agents[s];
		if ( ( a.flags & kCrowdFlagActive ) != 0u ) {
			validActive = true;
			const float2 cam = float2( params.cameraPosXCm, params.cameraPosZCm );
			const float2 diff = a.posXZ - cam;
			distSq = dot( diff, diff );

			const float heroR = params.heroRadiusCm;
			const float nearR = params.lodNearRadiusCm;
			const float midR = params.lodMidRadiusCm;
			const float heroHyst = max( 0.0f, params.heroHysteresisCm );
			const float lodRatio = clamp( params.lodHysteresisRatio, 0.0f, 0.25f );

			float effHeroR = heroR;
			float effNearR = nearR;
			float effMidR = midR;
			if ( ( a.flags & kCrowdFlagLodInitialized ) != 0u ) {
				const uint32_t prevLod = unpackAgentLod( a.flags );
				// Schmitt hysteresis: promoting inward uses nominal inner threshold,
				// while demoting outward requires crossing (R + hysteresis) to prevent boundary thrashing.
				const float nearHyst = min( nearR * lodRatio, 0.25f * max( 0.0f, midR - nearR ) );
				const float midHyst = midR * lodRatio;
				if ( prevLod == CrowdLodHero ) {
					effHeroR = min( heroR + heroHyst, nearR );
				}
				if ( prevLod <= CrowdLodNear ) {
					effNearR = min( nearR + nearHyst, midR );
				}
				if ( prevLod <= CrowdLodMid ) {
					effMidR = midR + midHyst;
				}
			}

			const float heroSq = effHeroR * effHeroR;
			const float nearSq = effNearR * effNearR;
			const float midSq = effMidR * effMidR;

			if ( distSq <= heroSq ) {
				lod = CrowdLodHero;
				c0 = 1u;
			} else if ( distSq <= nearSq ) {
				lod = CrowdLodNear;
				c1 = 1u;
			} else if ( distSq <= midSq ) {
				lod = CrowdLodMid;
				c2 = 1u;
			} else {
				lod = CrowdLodFar;
				c3 = 1u;
			}

			oldFlags = a.flags;
			a.flags = uint16_t( setAgentLod( a.flags, lod ) | kCrowdFlagLodInitialized );
			wantsPromote = ( lod == CrowdLodHero ) && ( distSq <= heroR * heroR ) &&
						   ( ( a.flags & kCrowdFlagPromotedHero ) == 0u );
		}
	}

	// Intra-SIMD 1-cycle ballot + popcount prefix rank + LOD sums
	const uint32_t promoMask =
		static_cast<uint32_t>( static_cast<simd_vote::vote_t>( simd_ballot( wantsPromote ) ) );
	const uint32_t sgPromoCount = popcount( promoMask );
	const uint32_t laneMaskBelow = ( lane == 0u ) ? 0u : ( ( 1u << lane ) - 1u );
	const uint32_t intraSgRank = popcount( promoMask & laneMaskBelow );
	const uint32_t s0 = simd_sum( c0 );
	const uint32_t s1 = simd_sum( c1 );
	const uint32_t s2 = simd_sum( c2 );
	const uint32_t s3 = simd_sum( c3 );

	if ( lane == 0u && sg < 32u ) {
		tgPromoCounts[sg] = sgPromoCount;
		tgLod0[sg] = s0;
		tgLod1[sg] = s1;
		tgLod2[sg] = s2;
		tgLod3[sg] = s3;
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Cross-SIMD prefix sum & 1 global gather atomic per threadgroup (uncapped up to agentCount!).
	if ( sg == 0u ) {
		const uint32_t tgStart = s - tid;
		const uint32_t activeThreads =
			( params.agentCount > tgStart ) ? min( tgSize, params.agentCount - tgStart ) : 0u;
		const uint32_t activeSg = min( ( activeThreads + 31u ) >> 5u, min( numSg, 32u ) );
		const uint32_t sgCnt = ( lane < activeSg ) ? tgPromoCounts[lane] : 0u;
		const uint32_t sgOff = simd_prefix_exclusive_sum( sgCnt );
		const uint32_t tgPromoTotal = simd_sum( sgCnt );
		if ( lane < activeSg ) {
			tgPromoOffsets[lane] = sgOff;
		}
		const uint32_t tgL0 = simd_sum( ( lane < activeSg ) ? tgLod0[lane] : 0u );
		const uint32_t tgL1 = simd_sum( ( lane < activeSg ) ? tgLod1[lane] : 0u );
		const uint32_t tgL2 = simd_sum( ( lane < activeSg ) ? tgLod2[lane] : 0u );
		const uint32_t tgL3 = simd_sum( ( lane < activeSg ) ? tgLod3[lane] : 0u );

		if ( lane == 0u ) {
			uint32_t globalBase = 0u;
			if ( tgPromoTotal > 0u ) {
				globalBase = atomic_fetch_add_explicit( &counters[0], tgPromoTotal, memory_order_relaxed );
			}
			tgGlobalPromoBase = globalBase;
			if ( tgL0 > 0u )
				atomic_fetch_add_explicit( &counters[8], tgL0, memory_order_relaxed );
			if ( tgL1 > 0u )
				atomic_fetch_add_explicit( &counters[9], tgL1, memory_order_relaxed );
			if ( tgL2 > 0u )
				atomic_fetch_add_explicit( &counters[10], tgL2, memory_order_relaxed );
			if ( tgL3 > 0u )
				atomic_fetch_add_explicit( &counters[11], tgL3, memory_order_relaxed );
		}
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( validActive ) {
		if ( wantsPromote && sg < 32u ) {
			const uint32_t candIdx = tgGlobalPromoBase + tgPromoOffsets[sg] + intraSgRank;
			if ( candIdx < params.maxAgents ) {
				const float dist = isfinite( distSq ) ? ( ( distSq > 0.0f ) ? sqrt( distSq ) : 0.0f ) : 1e30f;
				outCandSlots[candIdx] = s;
				outCandDistKeys[candIdx] = as_type<uint32_t>( dist );
			}
		}

		// Dirty-only LOD flag writeback (promotion flags are committed deterministically in Pass 4b).
		if ( a.flags != oldFlags )
			agents[s] = a;
	}
}

inline bool promoCandGreater( uint32_t keyA, uint32_t idA, uint32_t slotA, uint32_t keyB, uint32_t idB,
							  uint32_t slotB ) {
	if ( keyA != keyB )
		return keyA > keyB;
	if ( idA != idB )
		return idA > idB;
	return slotA > slotB;
}

// ============================================================================
// Pass 4b: Deterministic Priority-Ordered Hero Promotion Selection & Commit
// Sorts ALL gathered hero candidates by (distToCameraCm ASC, agentId ASC, gpuSlot ASC)
// BEFORE capping at maxHeroPromotions and BEFORE marking kCrowdFlagPromotedHero!
// ============================================================================
kernel void gpuCrowdSelectPromotions( device FrontierCrowdAgent* agents [[buffer( 0 )]],
									  const device uint32_t* agentIds [[buffer( 1 )]],
									  device uint32_t* candSlots [[buffer( 2 )]],
									  device uint32_t* candDistKeys [[buffer( 3 )]],
									  device FrontierHeroPromotionRecord* outPromotions [[buffer( 4 )]],
									  device uint32_t* counters [[buffer( 5 )]],
									  constant GpuCrowdSimParams& params [[buffer( 6 )]],
									  uint tid [[thread_index_in_threadgroup]],
									  uint tgSize [[threads_per_threadgroup]] ) {
	threadgroup uint32_t sKeys[512];
	threadgroup uint32_t sIds[512];
	threadgroup uint32_t sSlots[512];

	const uint32_t totalEligible = min( counters[0], params.agentCount );
	if ( totalEligible == 0u )
		return;

	const uint32_t admitCount = min( totalEligible, params.maxHeroPromotions );
	if ( tid == 0u ) {
		counters[1] = ( totalEligible > params.maxHeroPromotions )
						  ? ( totalEligible - params.maxHeroPromotions )
						  : 0u;
	}

	if ( totalEligible <= 512u ) {
		for ( uint32_t i = tid; i < totalEligible; i += tgSize ) {
			const uint32_t slot = candSlots[i];
			sSlots[i] = slot;
			sKeys[i] = candDistKeys[i];
			sIds[i] = agentIds[slot];
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		for ( uint32_t p = 1u; p < totalEligible; p <<= 1u ) {
			const uint32_t blockMask = ~( ( p << 1u ) - 1u );
			for ( uint32_t k = p; k > 0u; k >>= 1u ) {
				for ( uint32_t a = tid; a < totalEligible - k; a += tgSize ) {
					const bool isLeft = ( k == p ) ? ( ( a & k ) == 0u ) : ( ( a & k ) != 0u );
					if ( isLeft && ( a & blockMask ) == ( ( a + k ) & blockMask ) ) {
						const uint32_t b = a + k;
						if ( promoCandGreater( sKeys[a], sIds[a], sSlots[a], sKeys[b], sIds[b], sSlots[b] ) ) {
							const uint32_t tk = sKeys[a];
							sKeys[a] = sKeys[b];
							sKeys[b] = tk;
							const uint32_t ti = sIds[a];
							sIds[a] = sIds[b];
							sIds[b] = ti;
							const uint32_t ts = sSlots[a];
							sSlots[a] = sSlots[b];
							sSlots[b] = ts;
						}
					}
				}
				threadgroup_barrier( mem_flags::mem_threadgroup );
			}
		}

		for ( uint32_t i = tid; i < admitCount; i += tgSize ) {
			const uint32_t s = sSlots[i];
			FrontierCrowdAgent a = agents[s];
			a.flags = uint16_t( a.flags | kCrowdFlagPromotedHero );
			a.state = CrowdStatePromotedHero;
			agents[s] = a;

			FrontierHeroPromotionRecord rec;
			rec.agentId = sIds[i];
			rec.gpuSlot = s;
			rec.distToCameraCm = as_type<float>( sKeys[i] );
			rec.lodTier = CrowdLodHero;
			rec.agent = a;
			outPromotions[i] = rec;
		}
	} else {
		for ( uint32_t p = 1u; p < totalEligible; p <<= 1u ) {
			const uint32_t blockMask = ~( ( p << 1u ) - 1u );
			for ( uint32_t k = p; k > 0u; k >>= 1u ) {
				for ( uint32_t a = tid; a < totalEligible - k; a += tgSize ) {
					const bool isLeft = ( k == p ) ? ( ( a & k ) == 0u ) : ( ( a & k ) != 0u );
					if ( isLeft && ( a & blockMask ) == ( ( a + k ) & blockMask ) ) {
						const uint32_t b = a + k;
						const uint32_t keyA = candDistKeys[a];
						const uint32_t keyB = candDistKeys[b];
						const uint32_t slotA = candSlots[a];
						const uint32_t slotB = candSlots[b];
						const uint32_t idA = agentIds[slotA];
						const uint32_t idB = agentIds[slotB];
						if ( promoCandGreater( keyA, idA, slotA, keyB, idB, slotB ) ) {
							candDistKeys[a] = keyB;
							candDistKeys[b] = keyA;
							candSlots[a] = slotB;
							candSlots[b] = slotA;
						}
					}
				}
				threadgroup_barrier( mem_flags::mem_device );
			}
		}

		for ( uint32_t i = tid; i < admitCount; i += tgSize ) {
			const uint32_t s = candSlots[i];
			FrontierCrowdAgent a = agents[s];
			a.flags = uint16_t( a.flags | kCrowdFlagPromotedHero );
			a.state = CrowdStatePromotedHero;
			agents[s] = a;

			FrontierHeroPromotionRecord rec;
			rec.agentId = agentIds[s];
			rec.gpuSlot = s;
			rec.distToCameraCm = as_type<float>( candDistKeys[i] );
			rec.lodTier = CrowdLodHero;
			rec.agent = a;
			outPromotions[i] = rec;
		}
	}
}
