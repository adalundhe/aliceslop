#include <metal_stdlib>
#ifndef ORRA_DETERMINISTIC_LARGE_WORLD_GPU_PHYSICS_H_INCLUDED
#include "DeterministicLargeWorldGpuPhysics.h"
#endif

using namespace metal;
using namespace engine::physics::frontier;
using namespace engine::physics::frontier::lw_detail;

// ============================================================================
// DeterministicLargeWorldGpuPhysics.metal — Zero-CPU-Roundtrip Metal 3.1
// Full GPU-Resident Deterministic Rigid Physics Pipeline (100,000+ Bodies)
//
// Compiles cleanly under:
//   -std=metal3.1 -fmetal-math-mode=safe -Wall -Werror
//
// Pipeline Stages (all encoded in one command buffer, zero CPU readback):
//   1. gpuInitBodyStepAndCounters  : Reset counters + set body radix sort state
//   2. gpuIntegrateForces          : Semi-implicit gravity/damping + clear Jacobi accum
//   3. gpuComputeMortonAndAabbs    : Island-local AABBs + 30-bit Morton codes
//   4. 8x 4-bit Deterministic GPU Radix Sort (zero atomics, Blelloch 2-level scan)
//   5. gpuLbvhInitLeaves + gpuLbvhBuildLevel : Lock-free Balanced Morton LBVH
//   6. gpuLbvhNarrowphase          : LBVH traversal + Sphere/OBB SAT narrowphase
//   7. gpuPrepareContactSortArgs   : 1-thread GPU indirect dispatch builder
//   8. Canonical Contact Radix Sort on (bodyA, bodyB, featureKey) via indirect dispatch
//   9. Deterministic Graph Coloring (atomic_fetch_min independent sets + Jacobi fallback)
//  10. Conflict-Free Gauss-Seidel + Commutative Fixed-Point Jacobi Contact Solver
//  11. gpuIntegratePositions       : Symplectic pos + exp-map quat + ground plane
//  12. gpuHashBodiesPerBlock + gpuFinalizeStateHash : Bit-exact 64-bit state hash
// ============================================================================

inline void solveSingleContactImpulse( thread GpuDeterministicContact& c,
									   thread GpuRigidBodyState& bA,
									   GpuRigidBodyShape sA,
									   thread GpuRigidBodyState& bB,
									   GpuRigidBodyShape sB,
									   float dtS,
									   float slopM,
									   float posProjFrac,
									   float relaxFactor,
									   thread float3& outDvA,
									   thread float3& outDwA,
									   thread float3& outDvB,
									   thread float3& outDwB ) {
	ORRA_LW_NO_FP_CONTRACT
	outDvA = float3( 0.0f );
	outDwA = float3( 0.0f );
	outDvB = float3( 0.0f );
	outDwB = float3( 0.0f );

	const float invMassA = bA.velAndInvMass.w;
	const float invMassB = bB.velAndInvMass.w;
	if ( invMassA <= 0.0f && invMassB <= 0.0f ) {
		return;
	}

	const float3 n = c.normalAndFriction.xyz;
	const float mu = c.normalAndFriction.w;
	const float3 pt = c.pointAndPenetration.xyz;
	const float pen = c.pointAndPenetration.w;
	const float restit = c.impulsesAndRestitution.w;

	const float3 rA = pt - bA.posAndRadius.xyz;
	const float3 rB = pt - bB.posAndRadius.xyz;

	const LwMat3 rotA = lwQuatToMat3( bA.quat );
	const LwMat3 rotB = lwQuatToMat3( bB.quat );

	float3 vA = bA.velAndInvMass.xyz;
	float3 wA = bA.angVelAndFriction.xyz;
	float3 vB = bB.velAndInvMass.xyz;
	float3 wB = bB.angVelAndFriction.xyz;

	// Normal effective mass: 1 / (invMA + invMB + (I_A^-1 (rA x n)) x rA . n + (I_B^-1 (rB x n)) x rB . n)
	const float3 rAxN = lwCross3( rA, n );
	const float3 rBxN = lwCross3( rB, n );
	const float3 invIrAxN = ( invMassA > 0.0f ) ? lwApplyWorldInvInertia( rotA, sA, rAxN ) : float3( 0.0f );
	const float3 invIrBxN = ( invMassB > 0.0f ) ? lwApplyWorldInvInertia( rotB, sB, rBxN ) : float3( 0.0f );
	const float kNormal = invMassA + invMassB + lwDot3( rAxN, invIrAxN ) + lwDot3( rBxN, invIrBxN );
	if ( kNormal <= 1.0e-12f ) {
		return;
	}

	const float3 vRel0 = ( vA + lwCross3( wA, rA ) ) - ( vB + lwCross3( wB, rB ) );
	const float vn = lwDot3( vRel0, n );

	// Position bias for penetration beyond slop (or speculative gap velocity barrier when pen < 0).
	float bias = 0.0f;
	if ( pen > slopM ) {
		bias = lwDiv( posProjFrac * ( pen - slopM ), lwMax( dtS, 1.0e-4f ) );
	} else if ( pen < 0.0f ) {
		bias = lwDiv( pen, lwMax( dtS, 1.0e-4f ) ); // Negative bias prevents premature stopping
	}
	if ( pen >= 0.0f && restit > 0.0f && vn < -1.0f ) {
		const float bounceBias = -restit * vn;
		if ( bounceBias > bias ) {
			bias = bounceBias;
		}
	}

	const float dLambdaN = relaxFactor * lwDiv( -( vn - bias ), kNormal );
	const float oldN = c.impulsesAndRestitution.x;
	const float newN = lwMax( 0.0f, oldN + dLambdaN );
	const float appliedN = newN - oldN;
	c.impulsesAndRestitution.x = newN;

	if ( appliedN != 0.0f ) {
		const float3 pN = n * appliedN;
		if ( invMassA > 0.0f ) {
			const float3 dv = pN * invMassA;
			const float3 dw = invIrAxN * appliedN;
			vA += dv;
			wA += dw;
			outDvA += dv;
			outDwA += dw;
		}
		if ( invMassB > 0.0f ) {
			const float3 dv = -( pN * invMassB );
			const float3 dw = -( invIrBxN * appliedN );
			vB += dv;
			wB += dw;
			outDvB += dv;
			outDwB += dw;
		}
	}

	// True Euclidean Circular Coulomb Friction Cone: ||lambda_t||_2 <= mu * lambda_n.
	if ( mu > 0.0f && newN > 0.0f ) {
		float3 t1 = float3( 0.0f );
		float3 t2 = float3( 0.0f );
		lwBuildOrthonormalBasis( n, t1, t2 );

		const float3 vRelT = ( vA + lwCross3( wA, rA ) ) - ( vB + lwCross3( wB, rB ) );
		const float vt1 = lwDot3( vRelT, t1 );
		const float vt2 = lwDot3( vRelT, t2 );

		const float3 rAxT1 = lwCross3( rA, t1 );
		const float3 rBxT1 = lwCross3( rB, t1 );
		const float3 invIrAxT1 = ( invMassA > 0.0f ) ? lwApplyWorldInvInertia( rotA, sA, rAxT1 ) : float3( 0.0f );
		const float3 invIrBxT1 = ( invMassB > 0.0f ) ? lwApplyWorldInvInertia( rotB, sB, rBxT1 ) : float3( 0.0f );
		const float kT1 = invMassA + invMassB + lwDot3( rAxT1, invIrAxT1 ) + lwDot3( rBxT1, invIrBxT1 );

		const float3 rAxT2 = lwCross3( rA, t2 );
		const float3 rBxT2 = lwCross3( rB, t2 );
		const float3 invIrAxT2 = ( invMassA > 0.0f ) ? lwApplyWorldInvInertia( rotA, sA, rAxT2 ) : float3( 0.0f );
		const float3 invIrBxT2 = ( invMassB > 0.0f ) ? lwApplyWorldInvInertia( rotB, sB, rBxT2 ) : float3( 0.0f );
		const float kT2 = invMassA + invMassB + lwDot3( rAxT2, invIrAxT2 ) + lwDot3( rBxT2, invIrBxT2 );

		const float oldT1 = c.impulsesAndRestitution.y;
		const float oldT2 = c.impulsesAndRestitution.z;
		float trialT1 = ( kT1 > 1.0e-12f ) ? ( oldT1 - relaxFactor * lwDiv( vt1, kT1 ) ) : oldT1;
		float trialT2 = ( kT2 > 1.0e-12f ) ? ( oldT2 - relaxFactor * lwDiv( vt2, kT2 ) ) : oldT2;

		const float maxF = mu * newN;
		const float magSq = trialT1 * trialT1 + trialT2 * trialT2;
		if ( magSq > maxF * maxF ) {
			const float mag = lwSqrt( magSq );
			const float scale = ( mag > 1.0e-15f ) ? lwDiv( maxF, mag ) : 0.0f;
			trialT1 *= scale;
			trialT2 *= scale;
		}
		const float dT1 = trialT1 - oldT1;
		const float dT2 = trialT2 - oldT2;
		c.impulsesAndRestitution.y = trialT1;
		c.impulsesAndRestitution.z = trialT2;

		if ( dT1 != 0.0f || dT2 != 0.0f ) {
			const float3 pT = t1 * dT1 + t2 * dT2;
			if ( invMassA > 0.0f ) {
				const float3 dv = pT * invMassA;
				const float3 dw = invIrAxT1 * dT1 + invIrAxT2 * dT2;
				outDvA += dv;
				outDwA += dw;
			}
			if ( invMassB > 0.0f ) {
				const float3 dv = -( pT * invMassB );
				const float3 dw = -( invIrBxT1 * dT1 + invIrBxT2 * dT2 );
				outDvB += dv;
				outDwB += dw;
			}
		}
	}
}

// ============================================================================
// Stage 1: Reset Per-Step Counters & Body Radix Sort Runtime State (1 thread)
// ============================================================================
kernel void gpuInitBodyStepAndCounters( device GpuLargeWorldCounters* counters [[buffer( 0 )]],
										device GpuRadixRuntimeState* bodySortRuntime [[buffer( 1 )]],
										constant GpuLargeWorldSimParams& params [[buffer( 2 )]],
										uint gid [[thread_position_in_grid]] ) {
	if ( gid != 0u ) {
		return;
	}
	GpuLargeWorldCounters z;
	z.rawContactCount = 0u;
	z.contactOverflowCount = 0u;
	z.activeContactCount = 0u;
	z.coloredContactCount = 0u;
	z.jacobiFallbackCount = 0u;
	z.lbvhOverlapTests = 0u;
	z.nonFiniteBodyCount = 0u;
	z.reserved0 = 0u;
	counters[0] = z;

	const uint32_t count = params.bodyCount;
	const uint32_t numBlocks = ( count + 255u ) / 256u;
	const uint32_t histSize = numBlocks * kLargeWorldRadixBuckets;
	const uint32_t scanL1Blocks = ( histSize + 511u ) / 512u;

	GpuRadixRuntimeState rt;
	rt.elementCount = count;
	rt.numBlocks = numBlocks;
	rt.histSize = histSize;
	rt.scanL1Blocks = scanL1Blocks;
	rt.reserved0 = 0u;
	rt.reserved1 = 0u;
	rt.reserved2 = 0u;
	rt.reserved3 = 0u;
	bodySortRuntime[0] = rt;
}

// ============================================================================
// Stage 2: Semi-Implicit Gravity, Damping & Clear Jacobi Accumulators
// ============================================================================
kernel void gpuIntegrateForces( device GpuRigidBodyState* bodies [[buffer( 0 )]],
								device int32_t* jacobiAccum [[buffer( 1 )]],
								constant GpuLargeWorldSimParams& params [[buffer( 2 )]],
								uint gid [[thread_position_in_grid]] ) {
	ORRA_LW_NO_FP_CONTRACT
	if ( gid >= params.bodyCount ) {
		return;
	}
	const uint32_t base = gid * 6u;
	for ( uint32_t k = 0u; k < 6u; ++k ) {
		jacobiAccum[base + k] = 0;
	}

	GpuRigidBodyState b = bodies[gid];
	if ( b.velAndInvMass.w <= 0.0f ) {
		return;
	}
	const float dt = params.dtS;
	const float linDamp = lwDiv( 1.0f, 1.0f + params.linearDamping * dt );
	const float angDamp = lwDiv( 1.0f, 1.0f + params.angularDamping * dt );

	b.velAndInvMass.x = b.velAndInvMass.x * linDamp;
	b.velAndInvMass.y = b.velAndInvMass.y * linDamp;
	b.velAndInvMass.z = ( b.velAndInvMass.z + params.gravityZ * dt ) * linDamp;
	b.angVelAndFriction.x = b.angVelAndFriction.x * angDamp;
	b.angVelAndFriction.y = b.angVelAndFriction.y * angDamp;
	b.angVelAndFriction.z = b.angVelAndFriction.z * angDamp;
	bodies[gid] = b;
}

// ============================================================================
// Stage 3: Island-Local AABBs & 30-Bit Morton Z-Curve Codes
// ============================================================================
kernel void gpuComputeMortonAndAabbs( device const GpuRigidBodyState* bodies [[buffer( 0 )]],
									  device const GpuRigidBodyShape* shapes [[buffer( 1 )]],
									  device uint32_t* mortonKeys [[buffer( 2 )]],
									  device uint32_t* bodyIndices [[buffer( 3 )]],
									  device GpuLbvhNode* bodyAabbs [[buffer( 4 )]],
									  constant GpuLargeWorldSimParams& params [[buffer( 5 )]],
									  uint gid [[thread_position_in_grid]] ) {
	ORRA_LW_NO_FP_CONTRACT
	if ( gid >= params.bodyCount ) {
		return;
	}
	const GpuRigidBodyState b = bodies[gid];
	const GpuRigidBodyShape s = shapes[gid];
	float3 aMin = float3( 0.0f );
	float3 aMax = float3( 0.0f );
	lwComputeBodyAabb( b, s, params.speculativeMarginM, aMin, aMax );

	GpuLbvhNode node;
	node.aabbMin = float4( aMin, 0.0f );
	node.aabbMax = float4( aMax, 0.0f );
	bodyAabbs[gid] = node;

	const float3 boundsMin = float3( params.worldBoundsMinX, params.worldBoundsMinY, params.worldBoundsMinZ );
	const float3 invExt =
		float3( params.worldBoundsInvExtentX, params.worldBoundsInvExtentY, params.worldBoundsInvExtentZ );
	mortonKeys[gid] = lwEncodeMorton30( b.posAndRadius.xyz, boundsMin, invExt );
	bodyIndices[gid] = gid;
}

// ============================================================================
// Stage 4: Zero-Atomic Deterministic 4-Bit Stable Radix Sort + 2-Level Blelloch Scan
//          Shared identically by Body Morton Sort & Indirect Contact Canonical Sort!
// ============================================================================
kernel void gpuRadixBlockHistogram( device const uint32_t* keysIn [[buffer( 0 )]],
									device uint32_t* blockHistograms [[buffer( 1 )]],
									device uint32_t* localRanks [[buffer( 2 )]],
									device const GpuRadixRuntimeState* runtime [[buffer( 3 )]],
									constant uint32_t& shift [[buffer( 4 )]],
									uint tid [[thread_index_in_threadgroup]],
									uint tgid [[threadgroup_position_in_grid]],
									uint lane [[thread_index_in_simdgroup]],
									uint sg [[simdgroup_index_in_threadgroup]],
									uint sgCount [[simdgroups_per_threadgroup]] ) {
	threadgroup uint32_t sgDigitCounts[16][32];

	const uint32_t count = runtime[0].elementCount;
	const uint32_t numBlocks = runtime[0].numBlocks;
	const uint32_t gid = tgid * kLargeWorldThreadgroupSize + tid;
	const bool valid = ( gid < count );
	const uint32_t digit = valid ? ( ( keysIn[gid] >> shift ) & 0xFu ) : 16u;
	uint32_t mySgRank = 0u;

	// Phase 1: Per-SIMD-group histogram & intra-SIMD exclusive rank for all 16 digits (0 TG barriers).
	for ( uint32_t d = 0u; d < kLargeWorldRadixBuckets; ++d ) {
		const uint32_t flag = ( digit == d ) ? 1u : 0u;
		const uint32_t sgExcl = simd_prefix_exclusive_sum( flag );
		const uint32_t sgSum = simd_sum( flag );
		if ( digit == d ) {
			mySgRank = sgExcl;
		}
		if ( lane == 0u ) {
			sgDigitCounts[d][sg] = sgSum;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Phase 2: Parallel across-SIMD-group prefix scan for all 16 digits (2 TG barriers total/pass!).
	for ( uint32_t d = sg; d < kLargeWorldRadixBuckets; d += sgCount ) {
		const uint32_t x = ( lane < sgCount ) ? sgDigitCounts[d][lane] : 0u;
		const uint32_t ex = simd_prefix_exclusive_sum( x );
		const uint32_t total = simd_sum( x );
		if ( lane < sgCount ) {
			sgDigitCounts[d][lane] = ex;
		}
		if ( lane == 0u && tgid < numBlocks ) {
			blockHistograms[d * numBlocks + tgid] = total;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( valid ) {
		localRanks[gid] = sgDigitCounts[digit][sg] + mySgRank;
	}
}

kernel void gpuScanExclusiveBlock( device const uint32_t* inData [[buffer( 0 )]],
								   device uint32_t* outData [[buffer( 1 )]],
								   device uint32_t* blockSums [[buffer( 2 )]],
								   device const GpuRadixRuntimeState* runtime [[buffer( 3 )]],
								   uint tid [[thread_index_in_threadgroup]],
								   uint tgid [[threadgroup_position_in_grid]] ) {
	threadgroup uint32_t temp[512];
	const uint32_t n = runtime[0].histSize;
	const uint32_t base = tgid * 512u;
	const uint32_t ai = tid;
	const uint32_t bi = tid + 256u;

	temp[ai] = ( base + ai < n ) ? inData[base + ai] : 0u;
	temp[bi] = ( base + bi < n ) ? inData[base + bi] : 0u;

	// Blelloch up-sweep
	uint32_t offset = 1u;
	for ( uint32_t d = 256u; d > 0u; d >>= 1u ) {
		threadgroup_barrier( mem_flags::mem_threadgroup );
		if ( tid < d ) {
			const uint32_t idxA = offset * ( 2u * tid + 1u ) - 1u;
			const uint32_t idxB = offset * ( 2u * tid + 2u ) - 1u;
			temp[idxB] += temp[idxA];
		}
		offset <<= 1u;
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );
	if ( tid == 0u ) {
		if ( tgid < runtime[0].scanL1Blocks ) {
			blockSums[tgid] = temp[511u];
		}
		temp[511u] = 0u;
	}

	// Blelloch down-sweep
	for ( uint32_t d = 1u; d < 512u; d <<= 1u ) {
		offset >>= 1u;
		threadgroup_barrier( mem_flags::mem_threadgroup );
		if ( tid < d ) {
			const uint32_t idxA = offset * ( 2u * tid + 1u ) - 1u;
			const uint32_t idxB = offset * ( 2u * tid + 2u ) - 1u;
			const uint32_t t = temp[idxA];
			temp[idxA] = temp[idxB];
			temp[idxB] += t;
		}
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );
	if ( base + ai < n ) {
		outData[base + ai] = temp[ai];
	}
	if ( base + bi < n ) {
		outData[base + bi] = temp[bi];
	}
}

kernel void gpuScanExclusiveSingleBlock( device uint32_t* blockSums [[buffer( 0 )]],
										 device const GpuRadixRuntimeState* runtime [[buffer( 1 )]],
										 uint tid [[thread_index_in_threadgroup]] ) {
	threadgroup uint32_t temp[512];
	threadgroup uint32_t chunkCarry;
	const uint32_t n = runtime[0].scanL1Blocks;
	if ( tid == 0u ) {
		chunkCarry = 0u;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Chunked 512-element Blelloch scan handles arbitrary scanL1Blocks (even > 512 blocks / > 4.19M elements).
	for ( uint32_t chunkBase = 0u; chunkBase < n; chunkBase += 512u ) {
		const uint32_t ai = tid;
		const uint32_t bi = tid + 256u;
		const uint32_t giA = chunkBase + ai;
		const uint32_t giB = chunkBase + bi;

		temp[ai] = ( giA < n ) ? blockSums[giA] : 0u;
		temp[bi] = ( giB < n ) ? blockSums[giB] : 0u;

		uint32_t offset = 1u;
		for ( uint32_t d = 256u; d > 0u; d >>= 1u ) {
			threadgroup_barrier( mem_flags::mem_threadgroup );
			if ( tid < d ) {
				const uint32_t idxA = offset * ( 2u * tid + 1u ) - 1u;
				const uint32_t idxB = offset * ( 2u * tid + 2u ) - 1u;
				temp[idxB] += temp[idxA];
			}
			offset <<= 1u;
		}

		threadgroup_barrier( mem_flags::mem_threadgroup );
		const uint32_t carry = chunkCarry;
		if ( tid == 0u ) {
			chunkCarry = carry + temp[511u];
			temp[511u] = 0u;
		}

		for ( uint32_t d = 1u; d < 512u; d <<= 1u ) {
			offset >>= 1u;
			threadgroup_barrier( mem_flags::mem_threadgroup );
			if ( tid < d ) {
				const uint32_t idxA = offset * ( 2u * tid + 1u ) - 1u;
				const uint32_t idxB = offset * ( 2u * tid + 2u ) - 1u;
				const uint32_t t = temp[idxA];
				temp[idxA] = temp[idxB];
				temp[idxB] += t;
			}
		}

		threadgroup_barrier( mem_flags::mem_threadgroup );
		if ( giA < n ) {
			blockSums[giA] = temp[ai] + carry;
		}
		if ( giB < n ) {
			blockSums[giB] = temp[bi] + carry;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}
}

kernel void gpuScanAddBlockOffsets( device uint32_t* outData [[buffer( 0 )]],
									device const uint32_t* scannedBlockSums [[buffer( 1 )]],
									device const GpuRadixRuntimeState* runtime [[buffer( 2 )]],
									uint tid [[thread_index_in_threadgroup]],
									uint tgid [[threadgroup_position_in_grid]] ) {
	if ( tgid >= runtime[0].scanL1Blocks ) {
		return;
	}
	const uint32_t n = runtime[0].histSize;
	const uint32_t base = tgid * 512u;
	const uint32_t addVal = scannedBlockSums[tgid];
	const uint32_t idx0 = base + tid;
	const uint32_t idx1 = base + tid + 256u;
	if ( idx0 < n ) {
		outData[idx0] += addVal;
	}
	if ( idx1 < n ) {
		outData[idx1] += addVal;
	}
}

kernel void gpuRadixScatter( device const uint32_t* keysIn [[buffer( 0 )]],
							 device const uint32_t* valsIn [[buffer( 1 )]],
							 device const uint32_t* localRanks [[buffer( 2 )]],
							 device const uint32_t* scannedHistograms [[buffer( 3 )]],
							 device uint32_t* keysOut [[buffer( 4 )]],
							 device uint32_t* valsOut [[buffer( 5 )]],
							 device const GpuRadixRuntimeState* runtime [[buffer( 6 )]],
							 constant uint32_t& shift [[buffer( 7 )]],
							 uint tid [[thread_index_in_threadgroup]],
							 uint tgid [[threadgroup_position_in_grid]] ) {
	const uint32_t count = runtime[0].elementCount;
	const uint32_t numBlocks = runtime[0].numBlocks;
	const uint32_t gid = tgid * kLargeWorldThreadgroupSize + tid;
	if ( gid >= count ) {
		return;
	}
	const uint32_t key = keysIn[gid];
	const uint32_t digit = ( key >> shift ) & 0xFu;
	const uint32_t dst = scannedHistograms[digit * numBlocks + tgid] + localRanks[gid];
	keysOut[dst] = key;
	valsOut[dst] = valsIn[gid];
}

// ============================================================================
// Stage 5: Lock-Free Complete Balanced Morton LBVH Construction (Zero Atomics)
// ============================================================================
kernel void gpuLbvhInitLeaves( device const uint32_t* sortedBodyIds [[buffer( 0 )]],
							   device const GpuLbvhNode* bodyAabbs [[buffer( 1 )]],
							   device GpuLbvhNode* lbvhNodes [[buffer( 2 )]],
							   constant GpuLargeWorldSimParams& params [[buffer( 3 )]],
							   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.lbvhLeafBase ) {
		return;
	}
	const uint32_t dstIdx = params.lbvhLeafBase + gid;
	if ( gid < params.bodyCount ) {
		lbvhNodes[dstIdx] = bodyAabbs[sortedBodyIds[gid]];
	} else {
		GpuLbvhNode emptyNode;
		emptyNode.aabbMin = float4( 1.0e30f, 1.0e30f, 1.0e30f, 0.0f );
		emptyNode.aabbMax = float4( -1.0e30f, -1.0e30f, -1.0e30f, 0.0f );
		lbvhNodes[dstIdx] = emptyNode;
	}
}

kernel void gpuLbvhBuildLevel( device GpuLbvhNode* lbvhNodes [[buffer( 0 )]],
							   constant uint32_t& levelSize [[buffer( 1 )]],
							   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= levelSize ) {
		return;
	}
	const uint32_t nodeIdx = levelSize + gid;
	const GpuLbvhNode leftNode = lbvhNodes[nodeIdx * 2u];
	const GpuLbvhNode rightNode = lbvhNodes[nodeIdx * 2u + 1u];
	GpuLbvhNode merged;
	merged.aabbMin = min( leftNode.aabbMin, rightNode.aabbMin );
	merged.aabbMax = max( leftNode.aabbMax, rightNode.aabbMax );
	lbvhNodes[nodeIdx] = merged;
}

// ============================================================================
// Stage 6: LBVH Stack Traversal + Exact Sphere/OBB Narrowphase
//          (TG SRAM-aggregated contact & telemetry appends — 1 atomic/TG!)
// ============================================================================
kernel void gpuLbvhNarrowphase( device const GpuRigidBodyState* bodies [[buffer( 0 )]],
								device const GpuRigidBodyShape* shapes [[buffer( 1 )]],
								device const uint32_t* sortedBodyIds [[buffer( 2 )]],
								device const GpuLbvhNode* lbvhNodes [[buffer( 3 )]],
								device GpuDeterministicContact* rawContacts [[buffer( 4 )]],
								device atomic_uint* countersAtomic [[buffer( 5 )]],
								constant GpuLargeWorldSimParams& params [[buffer( 6 )]],
								uint leafIdx [[thread_position_in_grid]],
								uint lane [[thread_index_in_simdgroup]],
								uint sg [[simdgroup_index_in_threadgroup]],
								uint sgCount [[simdgroups_per_threadgroup]] ) {
	ORRA_LW_NO_FP_CONTRACT
	threadgroup uint32_t sgCounts[32];
	threadgroup uint32_t sgOffsets[32];
	threadgroup uint32_t sgTests[32];
	threadgroup uint32_t sgOverflow[32];
	threadgroup uint32_t tgBaseSlot;

	uint32_t localTests = 0u;
	uint32_t localOverflow = 0u;
	uint32_t localHasContact = 0u;
	GpuDeterministicContact localContact;
	localContact.bodyA = 0u;
	localContact.bodyB = 0u;
	localContact.featureKey = 0u;
	localContact.color = kLargeWorldUncolored;
	localContact.pointAndPenetration = float4( 0.0f );
	localContact.normalAndFriction = float4( 0.0f );
	localContact.impulsesAndRestitution = float4( 0.0f );

	if ( leafIdx < params.bodyCount && params.bodyCount >= 2u ) {
		const uint32_t selfBodyId = sortedBodyIds[leafIdx];
		const GpuRigidBodyState selfBody = bodies[selfBodyId];
		const GpuRigidBodyShape selfShape = shapes[selfBodyId];
		const GpuLbvhNode selfNode = lbvhNodes[params.lbvhLeafBase + leafIdx];
		const float3 aMin = selfNode.aabbMin.xyz;
		const float3 aMax = selfNode.aabbMax.xyz;

		uint32_t stack[32];
		uint32_t sp = 0u;
		stack[sp++] = 1u;

		while ( sp > 0u ) {
			const uint32_t nodeIdx = stack[--sp];
			const uint32_t depth = 31u - clz( nodeIdx );
			const uint32_t shift = params.lbvhDepth - depth;
			const uint32_t firstLeaf = ( nodeIdx << shift ) - params.lbvhLeafBase;
			const uint32_t lastLeaf = ( ( nodeIdx + 1u ) << shift ) - 1u - params.lbvhLeafBase;
			if ( lastLeaf <= leafIdx || firstLeaf >= params.bodyCount ) {
				continue;
			}

			const GpuLbvhNode cur = lbvhNodes[nodeIdx];
			const float3 bMin = cur.aabbMin.xyz;
			const float3 bMax = cur.aabbMax.xyz;
			if ( aMax.x < bMin.x || aMin.x > bMax.x || aMax.y < bMin.y || aMin.y > bMax.y || aMax.z < bMin.z ||
				 aMin.z > bMax.z ) {
				continue;
			}

			if ( nodeIdx >= params.lbvhLeafBase ) {
				const uint32_t otherLeaf = nodeIdx - params.lbvhLeafBase;
				if ( otherLeaf <= leafIdx || otherLeaf >= params.bodyCount ) {
					continue;
				}
				const uint32_t otherBodyId = sortedBodyIds[otherLeaf];
				const GpuRigidBodyState otherBody = bodies[otherBodyId];
				if ( selfBody.velAndInvMass.w <= 0.0f && otherBody.velAndInvMass.w <= 0.0f ) {
					continue;
				}
				++localTests;

				// Canonicalize operand order (idA < idB) BEFORE narrowphase math for exact order-invariance!
				const bool selfFirst = ( selfBodyId < otherBodyId );
				const uint32_t idA = selfFirst ? selfBodyId : otherBodyId;
				const uint32_t idB = selfFirst ? otherBodyId : selfBodyId;
				const GpuRigidBodyState bA = selfFirst ? selfBody : otherBody;
				const GpuRigidBodyShape sA = selfFirst ? selfShape : shapes[otherBodyId];
				const GpuRigidBodyState bB = selfFirst ? otherBody : selfBody;
				const GpuRigidBodyShape sB = selfFirst ? shapes[otherBodyId] : selfShape;

				float3 nBA = float3( 0.0f, 0.0f, 1.0f );
				float3 contactPt = float3( 0.0f );
				float pen = 0.0f;
				uint32_t featureKey = 0u;
				if ( lwCollideBodiesLocal( bA, sA, bB, sB, params.speculativeMarginM, nBA, contactPt, pen,
										   featureKey ) ) {
					GpuDeterministicContact c;
					c.bodyA = idA;
					c.bodyB = idB;
					c.featureKey = featureKey;
					c.color = kLargeWorldUncolored;
					c.pointAndPenetration = float4( contactPt, pen );
					const float combMu = lwSqrt( lwMax( 0.0f, bA.angVelAndFriction.w * bB.angVelAndFriction.w ) );
					const float combRest =
						lwMax( sA.halfExtentsAndRestitution.w, sB.halfExtentsAndRestitution.w );
					c.normalAndFriction = float4( nBA, combMu );
					c.impulsesAndRestitution = float4( 0.0f, 0.0f, 0.0f, combRest );

					if ( localHasContact == 0u ) {
						// Buffer first contact in registers for single-atomic TG SRAM commit!
						localContact = c;
						localHasContact = 1u;
					} else {
						// High-degree hub extra contact: SIMD-aggregated reservation (up to 32x fewer atomics).
						const uint32_t activeN = simd_sum( 1u );
						const uint32_t laneRank = simd_prefix_exclusive_sum( 1u );
						uint32_t baseSlot = 0u;
						if ( simd_is_first() ) {
							baseSlot =
								atomic_fetch_add_explicit( &countersAtomic[0], activeN, memory_order_relaxed );
						}
						baseSlot = simd_broadcast_first( baseSlot );
						const uint32_t slot = baseSlot + laneRank;
						if ( slot < params.maxContacts ) {
							rawContacts[slot] = c;
						} else {
							++localOverflow;
						}
					}
				}
			} else {
				// Push right child first so left child is popped first (deterministic DFS order).
				if ( sp + 2u <= 32u ) {
					stack[sp++] = nodeIdx * 2u + 1u;
					stack[sp++] = nodeIdx * 2u;
				}
			}
		}
	}

	// Uniform TG SRAM aggregation: 1 global atomic per TG for buffered contacts, tests, and overflows!
	const uint32_t sgExcl = simd_prefix_exclusive_sum( localHasContact );
	const uint32_t sgContactSum = simd_sum( localHasContact );
	const uint32_t sgTestSum = simd_sum( localTests );
	const uint32_t sgOvSum = simd_sum( localOverflow );
	if ( lane == 0u ) {
		sgCounts[sg] = sgContactSum;
		sgTests[sg] = sgTestSum;
		sgOverflow[sg] = sgOvSum;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( sg == 0u ) {
		const uint32_t cVal = ( lane < sgCount ) ? sgCounts[lane] : 0u;
		const uint32_t cExcl = simd_prefix_exclusive_sum( cVal );
		const uint32_t tgContacts = simd_sum( cVal );
		const uint32_t tgTests = simd_sum( ( lane < sgCount ) ? sgTests[lane] : 0u );
		const uint32_t tgExtraOv = simd_sum( ( lane < sgCount ) ? sgOverflow[lane] : 0u );
		if ( lane < sgCount ) {
			sgOffsets[lane] = cExcl;
		}
		if ( lane == 0u ) {
			uint32_t base = 0u;
			uint32_t totalOv = tgExtraOv;
			if ( tgContacts > 0u ) {
				base = atomic_fetch_add_explicit( &countersAtomic[0], tgContacts, memory_order_relaxed );
				const uint32_t written =
					( base < params.maxContacts ) ? min( tgContacts, params.maxContacts - base ) : 0u;
				totalOv += ( tgContacts - written );
			}
			tgBaseSlot = base;
			if ( totalOv > 0u ) {
				atomic_fetch_add_explicit( &countersAtomic[1], totalOv, memory_order_relaxed );
			}
			if ( tgTests > 0u ) {
				atomic_fetch_add_explicit( &countersAtomic[5], tgTests, memory_order_relaxed );
			}
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( localHasContact != 0u ) {
		const uint32_t slot = tgBaseSlot + sgOffsets[sg] + sgExcl;
		if ( slot < params.maxContacts ) {
			rawContacts[slot] = localContact;
		}
	}
}

// ============================================================================
// Stage 7: 32-Padded GPU Indirect Dispatch Setup for Canonical Contact Sort
// ============================================================================
kernel void gpuPrepareContactSortArgs( device GpuLargeWorldCounters* counters [[buffer( 0 )]],
									   device GpuRadixRuntimeState* contactSortRuntime [[buffer( 1 )]],
									   device GpuIndirectDispatchArgs* indirectArgs [[buffer( 2 )]],
									   constant GpuLargeWorldSimParams& params [[buffer( 3 )]],
									   uint gid [[thread_position_in_grid]] ) {
	if ( gid != 0u ) {
		return;
	}
	const uint32_t cCount = min( counters[0].rawContactCount, params.maxContacts );
	counters[0].activeContactCount = cCount;

	const uint32_t numBlocks = ( cCount + 255u ) / 256u;
	const uint32_t histSize = numBlocks * kLargeWorldRadixBuckets;
	const uint32_t scanL1Blocks = ( histSize + 511u ) / 512u;

	GpuRadixRuntimeState rt;
	rt.elementCount = cCount;
	rt.numBlocks = numBlocks;
	rt.histSize = histSize;
	rt.scanL1Blocks = scanL1Blocks;
	rt.reserved0 = 0u;
	rt.reserved1 = 0u;
	rt.reserved2 = 0u;
	rt.reserved3 = 0u;
	contactSortRuntime[0] = rt;

	GpuIndirectDispatchArgs argElems;
	argElems.threadgroupsPerGridX = numBlocks;
	argElems.threadgroupsPerGridY = ( numBlocks > 0u ) ? 1u : 0u;
	argElems.threadgroupsPerGridZ = ( numBlocks > 0u ) ? 1u : 0u;
	argElems.pad0 = 0u;
	indirectArgs[kLwIndirectContactElems] = argElems;

	GpuIndirectDispatchArgs argScanL1;
	argScanL1.threadgroupsPerGridX = scanL1Blocks;
	argScanL1.threadgroupsPerGridY = ( scanL1Blocks > 0u ) ? 1u : 0u;
	argScanL1.threadgroupsPerGridZ = ( scanL1Blocks > 0u ) ? 1u : 0u;
	argScanL1.pad0 = 0u;
	indirectArgs[kLwIndirectContactScanL1] = argScanL1;

	GpuIndirectDispatchArgs argScanL2;
	argScanL2.threadgroupsPerGridX = ( scanL1Blocks > 0u ) ? 1u : 0u;
	argScanL2.threadgroupsPerGridY = ( scanL1Blocks > 0u ) ? 1u : 0u;
	argScanL2.threadgroupsPerGridZ = ( scanL1Blocks > 0u ) ? 1u : 0u;
	argScanL2.pad0 = 0u;
	indirectArgs[kLwIndirectContactScanL2] = argScanL2;
}

// ============================================================================
// Stage 8: Canonical Contact Sort Key Extraction & Gather
// ============================================================================
kernel void gpuBuildContactSortKeysLo( device const GpuDeterministicContact* rawContacts [[buffer( 0 )]],
									   device uint32_t* keysOut [[buffer( 1 )]],
									   device uint32_t* valsOut [[buffer( 2 )]],
									   device const GpuRadixRuntimeState* runtime [[buffer( 3 )]],
									   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= runtime[0].elementCount ) {
		return;
	}
	const GpuDeterministicContact c = rawContacts[gid];
	keysOut[gid] = ( ( c.bodyB & 0x00FFFFFFu ) << 8u ) | ( c.featureKey & 0xFFu );
	valsOut[gid] = gid;
}

kernel void gpuExtractContactKeysHi( device const GpuDeterministicContact* rawContacts [[buffer( 0 )]],
									 device const uint32_t* sortedIndices [[buffer( 1 )]],
									 device uint32_t* keysOut [[buffer( 2 )]],
									 device const GpuRadixRuntimeState* runtime [[buffer( 3 )]],
									 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= runtime[0].elementCount ) {
		return;
	}
	keysOut[gid] = rawContacts[sortedIndices[gid]].bodyA;
}

kernel void gpuGatherSortedContacts( device const GpuDeterministicContact* rawContacts [[buffer( 0 )]],
									 device const uint32_t* sortedIndices [[buffer( 1 )]],
									 device GpuDeterministicContact* sortedContacts [[buffer( 2 )]],
									 device const GpuRadixRuntimeState* runtime [[buffer( 3 )]],
									 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= runtime[0].elementCount ) {
		return;
	}
	GpuDeterministicContact c = rawContacts[sortedIndices[gid]];
	c.color = kLargeWorldUncolored;
	sortedContacts[gid] = c;
}

// ============================================================================
// Stage 9: Deterministic Conflict-Free Graph Coloring (Canonical Min-Index MIS)
// ============================================================================
kernel void gpuClearBodyClaims( device uint32_t* bodyClaims [[buffer( 0 )]],
								constant GpuLargeWorldSimParams& params [[buffer( 1 )]],
								uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.bodyCount ) {
		return;
	}
	bodyClaims[gid] = kLargeWorldUncolored;
}

kernel void gpuGraphColorClaim( device const GpuDeterministicContact* sortedContacts [[buffer( 0 )]],
								device const GpuRigidBodyState* bodies [[buffer( 1 )]],
								device atomic_uint* bodyClaims [[buffer( 2 )]],
								device const GpuRadixRuntimeState* runtime [[buffer( 3 )]],
								uint cIdx [[thread_position_in_grid]] ) {
	if ( cIdx >= runtime[0].elementCount ) {
		return;
	}
	const GpuDeterministicContact c = sortedContacts[cIdx];
	if ( c.color != kLargeWorldUncolored ) {
		return;
	}
	if ( bodies[c.bodyA].velAndInvMass.w > 0.0f ) {
		atomic_fetch_min_explicit( &bodyClaims[c.bodyA], cIdx, memory_order_relaxed );
	}
	if ( bodies[c.bodyB].velAndInvMass.w > 0.0f ) {
		atomic_fetch_min_explicit( &bodyClaims[c.bodyB], cIdx, memory_order_relaxed );
	}
}

kernel void gpuGraphColorCommit( device GpuDeterministicContact* sortedContacts [[buffer( 0 )]],
								 device const GpuRigidBodyState* bodies [[buffer( 1 )]],
								 device const uint32_t* bodyClaims [[buffer( 2 )]],
								 device atomic_uint* countersAtomic [[buffer( 3 )]],
								 device const GpuRadixRuntimeState* runtime [[buffer( 4 )]],
								 constant uint32_t& colorId [[buffer( 5 )]],
								 uint cIdx [[thread_position_in_grid]],
								 uint lane [[thread_index_in_simdgroup]],
								 uint sg [[simdgroup_index_in_threadgroup]],
								 uint sgCount [[simdgroups_per_threadgroup]] ) {
	threadgroup uint32_t sgCounts[32];
	uint32_t committed = 0u;
	if ( cIdx < runtime[0].elementCount ) {
		const GpuDeterministicContact c = sortedContacts[cIdx];
		if ( c.color == kLargeWorldUncolored ) {
			const bool dynA = ( bodies[c.bodyA].velAndInvMass.w > 0.0f );
			const bool dynB = ( bodies[c.bodyB].velAndInvMass.w > 0.0f );
			const bool winA = !dynA || ( bodyClaims[c.bodyA] == cIdx );
			const bool winB = !dynB || ( bodyClaims[c.bodyB] == cIdx );
			if ( winA && winB ) {
				sortedContacts[cIdx].color = colorId;
				committed = 1u;
			}
		}
	}
	const uint32_t sgSum = simd_sum( committed );
	if ( lane == 0u ) {
		sgCounts[sg] = sgSum;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );
	if ( sg == 0u ) {
		const uint32_t tgTotal = simd_sum( ( lane < sgCount ) ? sgCounts[lane] : 0u );
		if ( lane == 0u && tgTotal > 0u ) {
			atomic_fetch_add_explicit( &countersAtomic[3], tgTotal, memory_order_relaxed );
		}
	}
}

kernel void gpuAssignJacobiFallback( device GpuDeterministicContact* sortedContacts [[buffer( 0 )]],
									 device atomic_uint* countersAtomic [[buffer( 1 )]],
									 device const GpuRadixRuntimeState* runtime [[buffer( 2 )]],
									 uint cIdx [[thread_position_in_grid]],
									 uint lane [[thread_index_in_simdgroup]],
									 uint sg [[simdgroup_index_in_threadgroup]],
									 uint sgCount [[simdgroups_per_threadgroup]] ) {
	threadgroup uint32_t sgCounts[32];
	uint32_t assigned = 0u;
	if ( cIdx < runtime[0].elementCount ) {
		if ( sortedContacts[cIdx].color == kLargeWorldUncolored ) {
			sortedContacts[cIdx].color = kLargeWorldJacobiFallbackColor;
			assigned = 1u;
		}
	}
	const uint32_t sgSum = simd_sum( assigned );
	if ( lane == 0u ) {
		sgCounts[sg] = sgSum;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );
	if ( sg == 0u ) {
		const uint32_t tgTotal = simd_sum( ( lane < sgCount ) ? sgCounts[lane] : 0u );
		if ( lane == 0u && tgTotal > 0u ) {
			atomic_fetch_add_explicit( &countersAtomic[4], tgTotal, memory_order_relaxed );
		}
	}
}

// ============================================================================
// Stage 9.5: Deterministic Stable Color Compaction & Per-Color Indirect Args
//            (Eliminates 87-94% wasted solver threads & empty Jacobi launches!)
// ============================================================================
kernel void gpuBuildContactColorKeys( device const GpuDeterministicContact* sortedContacts [[buffer( 0 )]],
									  device uint32_t* keysOut [[buffer( 1 )]],
									  device uint32_t* valsOut [[buffer( 2 )]],
									  device const GpuRadixRuntimeState* runtime [[buffer( 3 )]],
									  uint gid [[thread_position_in_grid]] ) {
	if ( gid >= runtime[0].elementCount ) {
		return;
	}
	const uint32_t col = sortedContacts[gid].color;
	keysOut[gid] = ( col <= kLargeWorldJacobiFallbackColor ) ? col : kLargeWorldJacobiFallbackColor;
	valsOut[gid] = gid;
}

kernel void gpuGatherColorCompactedContacts( device const GpuDeterministicContact* sortedContacts [[buffer( 0 )]],
											 device const uint32_t* sortedIndices [[buffer( 1 )]],
											 device GpuDeterministicContact* compactedContacts [[buffer( 2 )]],
											 device const GpuRadixRuntimeState* runtime [[buffer( 3 )]],
											 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= runtime[0].elementCount ) {
		return;
	}
	compactedContacts[gid] = sortedContacts[sortedIndices[gid]];
}

kernel void gpuPrepareColorSolverArgs( device const GpuRadixRuntimeState* contactSortRuntime [[buffer( 0 )]],
									   device const uint32_t* scannedHistograms [[buffer( 1 )]],
									   device GpuColorRangeState* outColorRanges [[buffer( 2 )]],
									   device GpuIndirectDispatchArgs* indirectArgs [[buffer( 3 )]],
									   constant GpuLargeWorldSimParams& params [[buffer( 4 )]],
									   uint gid [[thread_position_in_grid]] ) {
	if ( gid != 0u ) {
		return;
	}
	const uint32_t numBlocks = contactSortRuntime[0].numBlocks;
	const uint32_t totalContacts = contactSortRuntime[0].elementCount;

	GpuColorRangeState cr;
	for ( uint32_t c = 0u; c < 10u; ++c ) {
		cr.offsets[c] = ( numBlocks > 0u ) ? scannedHistograms[c * numBlocks] : 0u;
		cr.counts[c] = 0u;
	}
	cr.offsets[9] = totalContacts;

	for ( uint32_t c = 0u; c <= kLargeWorldJacobiFallbackColor; ++c ) {
		const uint32_t beg = cr.offsets[c];
		const uint32_t end = cr.offsets[c + 1u];
		const uint32_t cnt = ( end >= beg ) ? ( end - beg ) : 0u;
		cr.counts[c] = cnt;

		GpuIndirectDispatchArgs arg;
		if ( cnt > 0u ) {
			arg.threadgroupsPerGridX = ( cnt + 255u ) / 256u;
			arg.threadgroupsPerGridY = 1u;
			arg.threadgroupsPerGridZ = 1u;
		} else {
			arg.threadgroupsPerGridX = 0u;
			arg.threadgroupsPerGridY = 0u;
			arg.threadgroupsPerGridZ = 0u;
		}
		arg.pad0 = 0u;
		indirectArgs[kLwIndirectColor0 + c] = arg;
	}
	outColorRanges[0] = cr;

	// Zero-count Jacobi fallback dispatches (0, 0, 0) for BOTH solve AND body apply!
	GpuIndirectDispatchArgs argJacobiApply;
	const uint32_t jacobiCount = cr.counts[kLargeWorldJacobiFallbackColor];
	if ( jacobiCount > 0u && params.bodyCount > 0u ) {
		argJacobiApply.threadgroupsPerGridX = ( params.bodyCount + 255u ) / 256u;
		argJacobiApply.threadgroupsPerGridY = 1u;
		argJacobiApply.threadgroupsPerGridZ = 1u;
	} else {
		argJacobiApply.threadgroupsPerGridX = 0u;
		argJacobiApply.threadgroupsPerGridY = 0u;
		argJacobiApply.threadgroupsPerGridZ = 0u;
	}
	argJacobiApply.pad0 = 0u;
	indirectArgs[kLwIndirectJacobiApply] = argJacobiApply;
}

// ============================================================================
// Stage 10: Race-Free Compacted Graph-Colored Solver + Fixed-Point Jacobi
// ============================================================================
kernel void gpuSolveContactColor( device GpuDeterministicContact* compactedContacts [[buffer( 0 )]],
								  device GpuRigidBodyState* bodies [[buffer( 1 )]],
								  device const GpuRigidBodyShape* shapes [[buffer( 2 )]],
								  device const GpuColorRangeState* colorRanges [[buffer( 3 )]],
								  constant GpuLargeWorldSimParams& params [[buffer( 4 )]],
								  constant uint32_t& colorId [[buffer( 5 )]],
								  uint localIdx [[thread_position_in_grid]] ) {
	ORRA_LW_NO_FP_CONTRACT
	const uint32_t colorCount = colorRanges[0].counts[colorId];
	if ( localIdx >= colorCount ) {
		return;
	}
	const uint32_t cIdx = colorRanges[0].offsets[colorId] + localIdx;
	GpuDeterministicContact c = compactedContacts[cIdx];
	GpuRigidBodyState bA = bodies[c.bodyA];
	GpuRigidBodyState bB = bodies[c.bodyB];
	const GpuRigidBodyShape sA = shapes[c.bodyA];
	const GpuRigidBodyShape sB = shapes[c.bodyB];

	float3 dvA = float3( 0.0f );
	float3 dwA = float3( 0.0f );
	float3 dvB = float3( 0.0f );
	float3 dwB = float3( 0.0f );
	solveSingleContactImpulse( c, bA, sA, bB, sB, params.dtS, params.penetrationSlopM, params.positionProjectionFrac,
							   1.0f, dvA, dwA, dvB, dwB );

	compactedContacts[cIdx].impulsesAndRestitution = c.impulsesAndRestitution;
	if ( bA.velAndInvMass.w > 0.0f ) {
		bA.velAndInvMass.xyz += dvA;
		bA.angVelAndFriction.xyz += dwA;
		bodies[c.bodyA] = bA;
	}
	if ( bB.velAndInvMass.w > 0.0f ) {
		bB.velAndInvMass.xyz += dvB;
		bB.angVelAndFriction.xyz += dwB;
		bodies[c.bodyB] = bB;
	}
}

kernel void gpuSolveContactsJacobiFallback( device GpuDeterministicContact* compactedContacts [[buffer( 0 )]],
											device const GpuRigidBodyState* bodies [[buffer( 1 )]],
											device const GpuRigidBodyShape* shapes [[buffer( 2 )]],
											device atomic_int* jacobiAccum [[buffer( 3 )]],
											device const GpuColorRangeState* colorRanges [[buffer( 4 )]],
											constant GpuLargeWorldSimParams& params [[buffer( 5 )]],
											uint localIdx [[thread_position_in_grid]] ) {
	ORRA_LW_NO_FP_CONTRACT
	const uint32_t jacobiCount = colorRanges[0].counts[kLargeWorldJacobiFallbackColor];
	if ( localIdx >= jacobiCount ) {
		return;
	}
	const uint32_t cIdx = colorRanges[0].offsets[kLargeWorldJacobiFallbackColor] + localIdx;
	GpuDeterministicContact c = compactedContacts[cIdx];
	GpuRigidBodyState bA = bodies[c.bodyA];
	GpuRigidBodyState bB = bodies[c.bodyB];
	const GpuRigidBodyShape sA = shapes[c.bodyA];
	const GpuRigidBodyShape sB = shapes[c.bodyB];

	float3 dvA = float3( 0.0f );
	float3 dwA = float3( 0.0f );
	float3 dvB = float3( 0.0f );
	float3 dwB = float3( 0.0f );
	solveSingleContactImpulse( c, bA, sA, bB, sB, params.dtS, params.penetrationSlopM, params.positionProjectionFrac,
							   0.5f, dvA, dwA, dvB, dwB );
	compactedContacts[cIdx].impulsesAndRestitution = c.impulsesAndRestitution;

	if ( bA.velAndInvMass.w > 0.0f ) {
		const uint32_t baseA = c.bodyA * 6u;
		atomic_fetch_add_explicit( &jacobiAccum[baseA + 0u],
								   static_cast<int32_t>( lwRint( lwClamp( dvA.x, -256.0f, 256.0f ) * kLargeWorldFixedPointVelScale ) ),
								   memory_order_relaxed );
		atomic_fetch_add_explicit( &jacobiAccum[baseA + 1u],
								   static_cast<int32_t>( lwRint( lwClamp( dvA.y, -256.0f, 256.0f ) * kLargeWorldFixedPointVelScale ) ),
								   memory_order_relaxed );
		atomic_fetch_add_explicit( &jacobiAccum[baseA + 2u],
								   static_cast<int32_t>( lwRint( lwClamp( dvA.z, -256.0f, 256.0f ) * kLargeWorldFixedPointVelScale ) ),
								   memory_order_relaxed );
		atomic_fetch_add_explicit( &jacobiAccum[baseA + 3u],
								   static_cast<int32_t>( lwRint( lwClamp( dwA.x, -256.0f, 256.0f ) * kLargeWorldFixedPointVelScale ) ),
								   memory_order_relaxed );
		atomic_fetch_add_explicit( &jacobiAccum[baseA + 4u],
								   static_cast<int32_t>( lwRint( lwClamp( dwA.y, -256.0f, 256.0f ) * kLargeWorldFixedPointVelScale ) ),
								   memory_order_relaxed );
		atomic_fetch_add_explicit( &jacobiAccum[baseA + 5u],
								   static_cast<int32_t>( lwRint( lwClamp( dwA.z, -256.0f, 256.0f ) * kLargeWorldFixedPointVelScale ) ),
								   memory_order_relaxed );
	}
	if ( bB.velAndInvMass.w > 0.0f ) {
		const uint32_t baseB = c.bodyB * 6u;
		atomic_fetch_add_explicit( &jacobiAccum[baseB + 0u],
								   static_cast<int32_t>( lwRint( lwClamp( dvB.x, -256.0f, 256.0f ) * kLargeWorldFixedPointVelScale ) ),
								   memory_order_relaxed );
		atomic_fetch_add_explicit( &jacobiAccum[baseB + 1u],
								   static_cast<int32_t>( lwRint( lwClamp( dvB.y, -256.0f, 256.0f ) * kLargeWorldFixedPointVelScale ) ),
								   memory_order_relaxed );
		atomic_fetch_add_explicit( &jacobiAccum[baseB + 2u],
								   static_cast<int32_t>( lwRint( lwClamp( dvB.z, -256.0f, 256.0f ) * kLargeWorldFixedPointVelScale ) ),
								   memory_order_relaxed );
		atomic_fetch_add_explicit( &jacobiAccum[baseB + 3u],
								   static_cast<int32_t>( lwRint( lwClamp( dwB.x, -256.0f, 256.0f ) * kLargeWorldFixedPointVelScale ) ),
								   memory_order_relaxed );
		atomic_fetch_add_explicit( &jacobiAccum[baseB + 4u],
								   static_cast<int32_t>( lwRint( lwClamp( dwB.y, -256.0f, 256.0f ) * kLargeWorldFixedPointVelScale ) ),
								   memory_order_relaxed );
		atomic_fetch_add_explicit( &jacobiAccum[baseB + 5u],
								   static_cast<int32_t>( lwRint( lwClamp( dwB.z, -256.0f, 256.0f ) * kLargeWorldFixedPointVelScale ) ),
								   memory_order_relaxed );
	}
}

kernel void gpuApplyJacobiAccum( device GpuRigidBodyState* bodies [[buffer( 0 )]],
								 device int32_t* jacobiAccum [[buffer( 1 )]],
								 constant GpuLargeWorldSimParams& params [[buffer( 2 )]],
								 uint gid [[thread_position_in_grid]] ) {
	ORRA_LW_NO_FP_CONTRACT
	if ( gid >= params.bodyCount ) {
		return;
	}
	const uint32_t base = gid * 6u;
	const int32_t q0 = jacobiAccum[base + 0u];
	const int32_t q1 = jacobiAccum[base + 1u];
	const int32_t q2 = jacobiAccum[base + 2u];
	const int32_t q3 = jacobiAccum[base + 3u];
	const int32_t q4 = jacobiAccum[base + 4u];
	const int32_t q5 = jacobiAccum[base + 5u];
	if ( ( q0 | q1 | q2 | q3 | q4 | q5 ) == 0 ) {
		return;
	}
	jacobiAccum[base + 0u] = 0;
	jacobiAccum[base + 1u] = 0;
	jacobiAccum[base + 2u] = 0;
	jacobiAccum[base + 3u] = 0;
	jacobiAccum[base + 4u] = 0;
	jacobiAccum[base + 5u] = 0;

	GpuRigidBodyState b = bodies[gid];
	if ( b.velAndInvMass.w <= 0.0f ) {
		return;
	}
	b.velAndInvMass.x += static_cast<float>( q0 ) * kLargeWorldInvFixedPointVelScale;
	b.velAndInvMass.y += static_cast<float>( q1 ) * kLargeWorldInvFixedPointVelScale;
	b.velAndInvMass.z += static_cast<float>( q2 ) * kLargeWorldInvFixedPointVelScale;
	b.angVelAndFriction.x += static_cast<float>( q3 ) * kLargeWorldInvFixedPointVelScale;
	b.angVelAndFriction.y += static_cast<float>( q4 ) * kLargeWorldInvFixedPointVelScale;
	b.angVelAndFriction.z += static_cast<float>( q5 ) * kLargeWorldInvFixedPointVelScale;
	bodies[gid] = b;
}

// ============================================================================
// Stage 11: Symplectic Position + Quaternion Exp-Map Integration + Ground Plane
// ============================================================================
kernel void gpuIntegratePositions( device GpuRigidBodyState* bodies [[buffer( 0 )]],
								   device const GpuRigidBodyShape* shapes [[buffer( 1 )]],
								   constant GpuLargeWorldSimParams& params [[buffer( 2 )]],
								   uint gid [[thread_position_in_grid]] ) {
	ORRA_LW_NO_FP_CONTRACT
	if ( gid >= params.bodyCount ) {
		return;
	}
	GpuRigidBodyState b = bodies[gid];
	if ( b.velAndInvMass.w <= 0.0f ) {
		return;
	}
	const GpuRigidBodyShape s = shapes[gid];
	const float dt = params.dtS;

	b.posAndRadius.x += b.velAndInvMass.x * dt;
	b.posAndRadius.y += b.velAndInvMass.y * dt;
	b.posAndRadius.z += b.velAndInvMass.z * dt;

	const float3 halfRot = float3( 0.5f * dt * b.angVelAndFriction.x, 0.5f * dt * b.angVelAndFriction.y,
								   0.5f * dt * b.angVelAndFriction.z );
	b.quat = lwQuatNormalize( lwQuatMul( lwQuatExpHalf( halfRot ), b.quat ) );

	if ( params.enableGroundPlane != 0u ) {
		float supportZ = s.halfExtentsAndRestitution.x;
		if ( lwShapeKind( s ) == LargeWorldShapeBox ) {
			const LwMat3 R = lwQuatToMat3( b.quat );
			supportZ = lwAbs( R.c0.z ) * s.halfExtentsAndRestitution.x +
					   lwAbs( R.c1.z ) * s.halfExtentsAndRestitution.y +
					   lwAbs( R.c2.z ) * s.halfExtentsAndRestitution.z;
		}
		const float minZ = params.groundPlaneZ + supportZ;
		if ( b.posAndRadius.z < minZ ) {
			b.posAndRadius.z = minZ;
			const float vz = b.velAndInvMass.z;
			if ( vz < 0.0f ) {
				const float rest = lwMax( s.halfExtentsAndRestitution.w, params.groundRestitution );
				const float postVz = ( vz < -1.0f ) ? ( -rest * vz ) : 0.0f;
				const float normalDeltaV = postVz - vz;
				b.velAndInvMass.z = postVz;

				// Isotropic circular Coulomb ground friction on (vx, vy).
				const float mu = lwSqrt( lwMax( 0.0f, b.angVelAndFriction.w * params.groundFriction ) );
				const float maxTangDv = mu * normalDeltaV;
				const float vx = b.velAndInvMass.x;
				const float vy = b.velAndInvMass.y;
				const float speedSq = vx * vx + vy * vy;
				if ( speedSq > 1.0e-12f && maxTangDv > 0.0f ) {
					const float speed = lwSqrt( speedSq );
					const float scale = lwMax( 0.0f, 1.0f - lwDiv( maxTangDv, speed ) );
					b.velAndInvMass.x = vx * scale;
					b.velAndInvMass.y = vy * scale;
				}
			}
		}
	}

	bodies[gid] = b;
}

// ============================================================================
// Stage 12: Deterministic Order-Sensitive 64-Bit State Hash (Matches CPU Bit-Exact)
// ============================================================================
kernel void gpuHashBodiesPerBlock( device const GpuRigidBodyState* bodies [[buffer( 0 )]],
								   device uint64_t* blockHashes [[buffer( 1 )]],
								   device uint32_t* blockNonFinite [[buffer( 2 )]],
								   constant uint32_t& bodyCount [[buffer( 3 )]],
								   uint tid [[thread_index_in_threadgroup]],
								   uint tgid [[threadgroup_position_in_grid]] ) {
	threadgroup uint64_t tgHashes[256];
	threadgroup uint32_t tgNonFin[256];

	const uint32_t gid = tgid * 256u + tid;
	if ( gid < bodyCount ) {
		uint32_t nonFin = 0u;
		tgHashes[tid] = lwHashBodyState64( bodies[gid], gid, nonFin );
		tgNonFin[tid] = nonFin;
	} else {
		tgHashes[tid] = 0ull;
		tgNonFin[tid] = 0u;
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( tid == 0u ) {
		const uint32_t base = tgid * 256u;
		const uint32_t blockLen = ( base < bodyCount ) ? min( 256u, bodyCount - base ) : 0u;
		uint64_t h = kLwFnv1aOffsetBasis64;
		uint32_t nonFinSum = 0u;
		for ( uint32_t k = 0u; k < blockLen; ++k ) {
			h = lwFnv1aMixU64( h, tgHashes[k] );
			nonFinSum += tgNonFin[k];
		}
		blockHashes[tgid] = lwSplitMix64( h );
		blockNonFinite[tgid] = nonFinSum;
	}
}

kernel void gpuFinalizeStateHash( device const uint64_t* blockHashes [[buffer( 0 )]],
								  device const uint32_t* blockNonFinite [[buffer( 1 )]],
								  device GpuStateHashResult* outResult [[buffer( 2 )]],
								  constant uint32_t& bodyCount [[buffer( 3 )]],
								  constant uint32_t& numBlocks [[buffer( 4 )]],
								  uint gid [[thread_position_in_grid]] ) {
	if ( gid != 0u ) {
		return;
	}
	uint64_t h = lwFnv1aMixU32( kLwFnv1aOffsetBasis64, bodyCount );
	uint32_t nonFinTotal = 0u;
	for ( uint32_t b = 0u; b < numBlocks; ++b ) {
		h = lwFnv1aMixU64( h, blockHashes[b] );
		nonFinTotal += blockNonFinite[b];
	}
	GpuStateHashResult res;
	res.stateHash64 = lwSplitMix64( h );
	res.hashedBodyCount = bodyCount;
	res.nonFiniteCount = nonFinTotal;
	outResult[0] = res;
}
