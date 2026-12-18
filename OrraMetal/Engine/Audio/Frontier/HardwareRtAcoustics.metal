#include <metal_stdlib>
#include <metal_raytracing>
#include "HardwareRtAcoustics.h"

using namespace metal;
using namespace metal::raytracing;
using namespace engine::audio::frontier;
using namespace engine::audio::frontier::rt_detail;

namespace {

inline float3 transformPoint3x4( constant AcousticInstanceMetaGpu& inst, float3 p ) {
	return float3( dot( inst.row0.xyz, p ) + inst.row0.w, dot( inst.row1.xyz, p ) + inst.row1.w,
				   dot( inst.row2.xyz, p ) + inst.row2.w );
}

// Continuous branchless orthonormal basis (Duff et al., JCGT 2017 — eliminates flip at |n.z| == 0.9!).
inline void buildOrthonormalBasis( float3 n, thread float3& outT, thread float3& outB ) {
	const float s = ( n.z >= 0.0f ) ? 1.0f : -1.0f;
	const float a = -1.0f / ( s + n.z );
	const float b = n.x * n.y * a;
	outT = float3( 1.0f + s * n.x * n.x * a, s * b, -s * n.x );
	outB = float3( b, s + n.y * n.y * a, -n.y );
}

// Cosine-weighted hemisphere direction around unit normal N (Knudsen cosine law).
inline float3 cosineSampleHemisphere( float3 n, float u1, float u2 ) {
	const float r = sqrt( max( 0.0f, u1 ) );
	const float phi = kAcousticTwoPi * u2;
	const float x = r * cos( phi );
	const float y = r * sin( phi );
	const float z = sqrt( max( 0.0f, 1.0f - u1 ) );
	float3 t, b;
	buildOrthonormalBasis( n, t, b );
	return normalize( t * x + b * y + n * z );
}

inline float3 computeHitWorldNormal( const device float4* vertices, const device uint32_t* indices,
									 constant AcousticInstanceMetaGpu& inst, uint32_t primitiveId,
									 float3 rayDir ) {
	const uint32_t base = inst.indexOffset + primitiveId * 3u;
	const uint32_t i0 = inst.vertexOffset + indices[base + 0u];
	const uint32_t i1 = inst.vertexOffset + indices[base + 1u];
	const uint32_t i2 = inst.vertexOffset + indices[base + 2u];
	const float3 w0 = transformPoint3x4( inst, vertices[i0].xyz );
	const float3 w1 = transformPoint3x4( inst, vertices[i1].xyz );
	const float3 w2 = transformPoint3x4( inst, vertices[i2].xyz );
	const float3 rawN = cross( w1 - w0, w2 - w0 );
	const float lenSq = dot( rawN, rawN );
	float3 n = ( lenSq > 1.0e-18f ) ? ( rawN * rsqrt( lenSq ) ) : -rayDir;
	if ( dot( n, rayDir ) > 0.0f ) {
		n = -n;
	}
	return n;
}

inline uint32_t resolveHitMaterialId( constant AcousticInstanceMetaGpu& inst,
									  const device uint32_t* triMaterialIds, uint32_t primitiveId,
									  uint32_t materialCount ) {
	uint32_t matId = inst.materialId;
	if ( inst.triangleMaterialOffset != kAcousticInvalidOffset ) {
		matId = triMaterialIds[inst.triangleMaterialOffset + primitiveId];
	}
	if ( materialCount == 0u ) {
		return 0u;
	}
	return ( matId < materialCount ) ? matId : 0u;
}

inline void zeroLocalStats( thread AcousticGroupStatsGpu& s ) {
	for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
		s.hitAbsorptionSum[b] = 0.0f;
		s.bounceEnergySum[b] = 0.0f;
	}
	s.primaryDistSumM = 0.0f;
	s.primaryDistCubeSumM3 = 0.0f;
	s.bounceChordSumM = 0.0f;
	s.bounceHitWeightSum = 0.0f;
	s.totalHitCount = 0u;
	s.bounceHitCount = 0u;
	s.primaryHitCount = 0u;
	s.primaryMissCount = 0u;
	s.upwardPrimaryCount = 0u;
	s.ceilingHitCount = 0u;
	s.escapedRayCount = 0u;
	s.totalInteractionCount = 0u;
	s.pad0[0] = 0u;
	s.pad0[1] = 0u;
	s.pad0[2] = 0u;
	s.pad0[3] = 0u;
}

inline AcousticGroupStatsGpu simdReduceGroupStats( AcousticGroupStatsGpu in ) {
	AcousticGroupStatsGpu out;
	for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
		out.hitAbsorptionSum[b] = simd_sum( in.hitAbsorptionSum[b] );
		out.bounceEnergySum[b] = simd_sum( in.bounceEnergySum[b] );
	}
	out.primaryDistSumM = simd_sum( in.primaryDistSumM );
	out.primaryDistCubeSumM3 = simd_sum( in.primaryDistCubeSumM3 );
	out.bounceChordSumM = simd_sum( in.bounceChordSumM );
	out.bounceHitWeightSum = simd_sum( in.bounceHitWeightSum );
	out.totalHitCount = simd_sum( in.totalHitCount );
	out.bounceHitCount = simd_sum( in.bounceHitCount );
	out.primaryHitCount = simd_sum( in.primaryHitCount );
	out.primaryMissCount = simd_sum( in.primaryMissCount );
	out.upwardPrimaryCount = simd_sum( in.upwardPrimaryCount );
	out.ceilingHitCount = simd_sum( in.ceilingHitCount );
	out.escapedRayCount = simd_sum( in.escapedRayCount );
	out.totalInteractionCount = simd_sum( in.totalInteractionCount );
	out.pad0[0] = 0u;
	out.pad0[1] = 0u;
	out.pad0[2] = 0u;
	out.pad0[3] = 0u;
	return out;
}

} // namespace

// ============================================================================
// Kernel 1: Multi-Bounce Hardware-RT Room Acoustics & Early Reflection Tap Cloud
//
// Roofline-Optimized Architecture:
//   - Register-resident per-ray stats + 1-cycle simd_sum intra-SIMD reduction
//     (eliminates all 5 wasted sub-SIMD threadgroup_barrier steps & cuts stats
//      SRAM from 8 KiB down to 1 KiB!)
//   - Early reflection taps staged in TG SRAM and flushed via ONE global atomic
//     per 64-ray threadgroup with explicit overflow counter tracking!
// ============================================================================
kernel void acousticTraceRoomAndEarlyKernel(
	instance_acceleration_structure tlas [[buffer( 0 )]],
	constant AcousticRayTraceParams& params [[buffer( 1 )]], const device float4* vertices [[buffer( 2 )]],
	const device uint32_t* indices [[buffer( 3 )]], constant AcousticInstanceMetaGpu* instances [[buffer( 4 )]],
	const device uint32_t* triMaterialIds [[buffer( 5 )]],
	const device AcousticMaterialGpu* materials [[buffer( 6 )]],
	const device AcousticEmitterGpu* emitters [[buffer( 7 )]],
	device AcousticGroupStatsGpu* groupStats [[buffer( 8 )]],
	device AcousticEarlyTapGpu* earlyTaps [[buffer( 9 )]], device atomic_uint* earlyTapCounter [[buffer( 10 )]],
	uint gid [[thread_position_in_grid]], uint lid [[thread_index_in_threadgroup]],
	uint tgid [[threadgroup_position_in_grid]], uint lane [[thread_index_in_simdgroup]],
	uint sg [[simdgroup_index_in_threadgroup]], uint numSg [[simdgroups_per_threadgroup]] ) {
	constexpr uint32_t kMaxSimdGroups = 8u;
	threadgroup AcousticGroupStatsGpu tgSgStats[kMaxSimdGroups];
	threadgroup AcousticEarlyTapGpu tgTaps[kAcousticMaxTapsPerThreadgroup];
	threadgroup atomic_uint tgTapCount;
	threadgroup uint32_t tgGlobalTapBase;

	if ( lid == 0u ) {
		atomic_store_explicit( &tgTapCount, 0u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	AcousticGroupStatsGpu localStats;
	zeroLocalStats( localStats );

	if ( gid < params.rayCount ) {
		const float3 listenerPos = params.listenerPosAndNearM.xyz;
		const float nearEps = max( 1.0e-4f, params.listenerPosAndNearM.w );
		const float maxDist = max( nearEps + 0.1f, params.listenerForwardAndMaxDistM.w );
		const float soundSpeed = max( 50.0f, params.listenerRightAndSoundSpeed.w );
		const float azOffset = rtHash01( params.sampleSeed ^ 0x9E3779B9u ) * kAcousticTwoPi;
		const float3 initialDir = fibonacciSphereDirection( gid, params.rayCount, azOffset );

		const bool isUpward = ( initialDir.z > 0.25f );
		if ( isUpward ) {
			localStats.upwardPrimaryCount = 1u;
		}

		intersector<triangle_data, instancing> inter;
		inter.assume_geometry_type( geometry_type::triangle );
		inter.force_opacity( forced_opacity::opaque );

		intersector<triangle_data, instancing> shadowInter;
		shadowInter.assume_geometry_type( geometry_type::triangle );
		shadowInter.force_opacity( forced_opacity::opaque );
		shadowInter.accept_any_intersection( true );

		float3 curOrigin = listenerPos;
		float3 curDir = initialDir;
		float rayEnergy[8] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
		float totalDist = 0.0f;

		const uint32_t maxBounces = max( 1u, params.maxBounces );
		const uint32_t maxTapsPerRay =
			( params.emitterCount > 0u ) ? min( maxBounces, kAcousticMaxTapsPerRay ) : min( maxBounces, 2u );
		const uint32_t targetProbeRays = max( 1u, params.maxEarlyTapCandidates / max( 1u, maxTapsPerRay ) );
		const uint32_t tapStride = max( 1u, ( params.rayCount + targetProbeRays - 1u ) / targetProbeRays );
		const bool tapProbeEligible = ( ( gid % tapStride ) == 0u );
		// Exact Monte Carlo inverse-PDF weight combining primary spherical solid angle (4*pi / rayCount)
		// and strided probe subsampling probability (probeRayCount / rayCount) -> 4*pi / probeRayCount.
		const uint32_t probeRayCount = max( 1u, ( params.rayCount + tapStride - 1u ) / tapStride );
		const float invProbePdf = ( 4.0f * kAcousticPi ) / float( probeRayCount );

		for ( uint32_t bounce = 0u; bounce < maxBounces; ++bounce ) {
			inter.accept_any_intersection( false );
			ray r( curOrigin, curDir, nearEps, maxDist );
			auto hit = inter.intersect( r, tlas, 0xFFu );

			if ( hit.type != intersection_type::triangle || hit.distance <= nearEps ||
				 hit.distance >= maxDist ) {
				if ( bounce == 0u ) {
					localStats.primaryMissCount = 1u;
				}
				localStats.escapedRayCount = 1u;
				localStats.totalInteractionCount += 1u;
				break;
			}

			const float hitDist = hit.distance;
			const float3 hitPos = curOrigin + curDir * hitDist;
			constant AcousticInstanceMetaGpu& inst = instances[hit.instance_id];
			const float3 hitNormal = computeHitWorldNormal( vertices, indices, inst, hit.primitive_id, curDir );
			const uint32_t matId =
				resolveHitMaterialId( inst, triMaterialIds, hit.primitive_id, params.materialCount );
			const AcousticMaterialGpu mat = materials[matId];

			totalDist += hitDist;
			localStats.totalHitCount += 1u;
			localStats.totalInteractionCount += 1u;

			if ( bounce == 0u ) {
				localStats.primaryHitCount = 1u;
				localStats.primaryDistSumM = hitDist;
				localStats.primaryDistCubeSumM3 = hitDist * hitDist * hitDist;
				if ( isUpward ) {
					localStats.ceilingHitCount = 1u;
				}
			} else {
				localStats.bounceHitCount += 1u;
				localStats.bounceChordSumM += hitDist;
				localStats.bounceHitWeightSum += 1.0f;
			}

			float meanScat = 0.0f;
			float meanEnergy = 0.0f;
			for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
				const float alpha = rtClamp( mat.absorption[b], 0.005f, 0.999f );
				const float airAtt = airEnergyAttenuation( hitDist, b, params.airHumidity01 );
				rayEnergy[b] *= ( 1.0f - alpha ) * airAtt;
				localStats.hitAbsorptionSum[b] += alpha;
				localStats.bounceEnergySum[b] += rayEnergy[b];
				meanScat += rtClamp( mat.scattering[b], 0.02f, 0.95f );
				meanEnergy += rayEnergy[b];
			}
			meanScat *= 0.125f;
			meanEnergy *= 0.125f;

			// Emit Early Reflection Tap Candidates into on-chip TG SRAM (ZERO global atomics in bounce loop!):
			//   (a) Next-Event Estimation (NEE) hardware RT shadow rays to active emitters
			//   (b) Listener-centric early room reflections when no emitter or strided probe
			const float3 offsetHitPos = hitPos + hitNormal * nearEps;
			bool emittedNeeTap = false;
			if ( params.emitterCount > 0u && bounce < 3u && tapProbeEligible ) {
				// Round-robin emitter selection by dense probe index avoids gcd(tapStride, emitterCount)
				// modulo aliasing while keeping O(1) shadow rays even for huge emitter counts!
				const uint32_t probeIdx = gid / tapStride;
				const uint32_t eIdx = ( probeIdx + bounce ) % params.emitterCount;
				const AcousticEmitterGpu em = emitters[eIdx];
				const float3 toEm = em.posAndRadiusM.xyz - offsetHitPos;
				const float dEmit = length( toEm );
				const float pathLen = totalDist + dEmit;
				const float delaySec = pathLen / soundSpeed;
				if ( dEmit > nearEps && delaySec <= params.earlyWindowSec && dot( hitNormal, toEm ) > 0.0f ) {
					const float3 dirToEm = toEm / dEmit;
					ray shadowRay( offsetHitPos, dirToEm, nearEps, max( nearEps, dEmit - nearEps ) );
					auto occ = shadowInter.intersect( shadowRay, tlas, 0xFFu );
					if ( occ.type != intersection_type::triangle ) {
						const float invDist2 = 1.0f / max( 1.0f, pathLen * pathLen );
						const float cosInc = max( 0.05f, dot( hitNormal, dirToEm ) );
						const float specCos = max( 0.0f, dot( reflect( curDir, hitNormal ), dirToEm ) );
						// Normalized hemisphere-energy-conserving Phong/Lambert BRDF*cos + exact inverse-PDF
						// weighting for spherical ray solid angle, probe stride, and round-robin emitter selection!
						const float specBrdfCos = ( 9.0f / kAcousticTwoPi ) * pow( specCos, 8.0f );
						const float diffBrdfCos = cosInc / kAcousticPi;
						const float brdfCos = max( 0.05f / kAcousticPi, mix( specBrdfCos, diffBrdfCos, meanScat ) );
						const float invEmitterPdf = float( params.emitterCount );
						const float neeWeight = invProbePdf * invEmitterPdf * brdfCos;
						AcousticEarlyTapGpu tap{};
						tap.arrivalDirAndDelaySec = float4( initialDir, delaySec );
						for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
							const float airLeg = airEnergyAttenuation( dEmit, b, params.airHumidity01 );
							tap.bandEnergy[b] = rayEnergy[b] * airLeg * invDist2 * neeWeight;
						}
						tap.distanceM = pathLen;
						tap.emitterIndex = eIdx;
						tap.bounceOrder = bounce + 1u;
						tap.valid = 1u;
						const uint32_t localSlot =
							atomic_fetch_add_explicit( &tgTapCount, 1u, memory_order_relaxed );
						if ( localSlot < kAcousticMaxTapsPerThreadgroup ) {
							tgTaps[localSlot] = tap;
							emittedNeeTap = true;
						}
					}
				}
			}

			if ( !emittedNeeTap && tapProbeEligible && bounce < 2u ) {
				const float delaySec = totalDist / soundSpeed;
				if ( delaySec <= params.earlyWindowSec && meanEnergy > 1.0e-5f ) {
					const float invDist2 = 1.0f / max( 1.0f, totalDist * totalDist );
					const float probeWeight = invProbePdf / kAcousticPi;
					AcousticEarlyTapGpu tap{};
					tap.arrivalDirAndDelaySec = float4( initialDir, delaySec );
					for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
						tap.bandEnergy[b] = rayEnergy[b] * invDist2 * probeWeight;
					}
					tap.distanceM = totalDist;
					tap.emitterIndex = kAcousticInvalidOffset;
					tap.bounceOrder = bounce + 1u;
					tap.valid = 1u;
					const uint32_t localSlot =
						atomic_fetch_add_explicit( &tgTapCount, 1u, memory_order_relaxed );
					if ( localSlot < kAcousticMaxTapsPerThreadgroup ) {
						tgTaps[localSlot] = tap;
					}
				}
			}

			if ( meanEnergy < 1.0e-6f ) {
				break;
			}

			// Compute next bounce direction (vector-based specular/diffuse acoustic scattering).
			const uint32_t rngBase = ( gid * 1664525u ) ^ ( bounce * 1013904223u ) ^ params.sampleSeed;
			const float u1 = rtHash01( rngBase + 11u );
			const float u2 = rtHash01( rngBase + 29u );
			const float uScat = rtHash01( rngBase + 53u );
			const float3 specDir = normalize( reflect( curDir, hitNormal ) );
			const float3 diffDir = cosineSampleHemisphere( hitNormal, u1, u2 );
			float3 nextDir =
				( uScat < meanScat ) ? diffDir : normalize( mix( specDir, diffDir, meanScat * 0.35f ) );
			if ( dot( nextDir, hitNormal ) <= 0.01f ) {
				nextDir = diffDir;
			}
			curOrigin = offsetHitPos;
			curDir = nextDir;
		}
	}

	// Stage 1: 1-cycle intra-SIMD hardware simd_sum reduction (zero sub-SIMD barriers!).
	const AcousticGroupStatsGpu sgReduced = simdReduceGroupStats( localStats );
	if ( lane == 0u && sg < kMaxSimdGroups ) {
		tgSgStats[sg] = sgReduced;
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t tgStart = gid - lid;
	const uint32_t activeThreads =
		( params.rayCount > tgStart ) ? min( kAcousticThreadgroupSize, params.rayCount - tgStart ) : 0u;

	// Stage 2: Cross-SIMD 1-cycle simd_sum in sg == 0 + ONE single global tap atomic per TG!
	if ( sg == 0u ) {
		const uint32_t activeSg = min( ( activeThreads + 31u ) >> 5u, min( numSg, kMaxSimdGroups ) );
		AcousticGroupStatsGpu sgVal;
		if ( lane < activeSg ) {
			sgVal = tgSgStats[lane];
		} else {
			zeroLocalStats( sgVal );
		}
		const AcousticGroupStatsGpu total = simdReduceGroupStats( sgVal );
		if ( lane == 0u ) {
			groupStats[tgid] = total;

			const uint32_t totalTgTaps =
				min( atomic_load_explicit( &tgTapCount, memory_order_relaxed ), kAcousticMaxTapsPerThreadgroup );
			uint32_t globalBase = 0u;
			if ( totalTgTaps > 0u ) {
				globalBase = atomic_fetch_add_explicit( &earlyTapCounter[kAcousticTapCounterTotalIdx],
														totalTgTaps, memory_order_relaxed );
				const uint32_t cap = params.maxEarlyTapCandidates;
				const uint32_t avail = ( globalBase < cap ) ? ( cap - globalBase ) : 0u;
				if ( totalTgTaps > avail ) {
					atomic_fetch_add_explicit( &earlyTapCounter[kAcousticTapCounterOverflowIdx],
											   totalTgTaps - avail, memory_order_relaxed );
				}
			}
			tgGlobalTapBase = globalBase;
		}
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Stage 3: Coalesced contiguous flush of TG-staged early reflection taps to global memory.
	const uint32_t totalTgTaps =
		min( atomic_load_explicit( &tgTapCount, memory_order_relaxed ), kAcousticMaxTapsPerThreadgroup );
	const uint32_t globalBase = tgGlobalTapBase;
	const uint32_t flushStride = max( 1u, activeThreads );
	if ( lid < flushStride ) {
		for ( uint32_t i = lid; i < totalTgTaps; i += flushStride ) {
			const uint32_t dstSlot = globalBase + i;
			if ( dstSlot < params.maxEarlyTapCandidates ) {
				earlyTaps[dstSlot] = tgTaps[i];
			}
		}
	}
}

inline void accumulateWallSlabLoss( const device AcousticMaterialGpu* materials, uint32_t slabMatId,
									float slabThickM, thread float& totalThicknessM,
									thread float* totalLossDb ) {
	constexpr float kAirImpedanceRayl = 413.0f;
	const AcousticMaterialGpu mat = materials[slabMatId];
	const float zMat = max( kAirImpedanceRayl, mat.impedanceRayl );
	const float zRatio = zMat / ( 2.0f * kAirImpedanceRayl );
	const float ifaceLossDb = rtClamp( 10.0f * rtLog10( 1.0f + zRatio * 0.015f ), 2.0f, 34.0f );
	totalThicknessM += slabThickM;
	for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
		const float octaveOffset = float( b );
		totalLossDb[b] += ifaceLossDb + ( mat.transmissionDbPerM + 4.2f * octaveOffset ) * slabThickM;
	}
}

struct OpenWallSlab {
	uint32_t instanceId;
	uint32_t matId;
	float enterT;
};

// ============================================================================
// Kernel 2: Direct-Path Occlusion & UTD Edge-Diffraction Hardware RT Trace
// ============================================================================
kernel void acousticTraceDirectAndDiffractionKernel(
	instance_acceleration_structure tlas [[buffer( 0 )]],
	constant AcousticRayTraceParams& params [[buffer( 1 )]], const device float4* vertices [[buffer( 2 )]],
	const device uint32_t* indices [[buffer( 3 )]], constant AcousticInstanceMetaGpu* instances [[buffer( 4 )]],
	const device uint32_t* triMaterialIds [[buffer( 5 )]],
	const device AcousticMaterialGpu* materials [[buffer( 6 )]],
	const device AcousticEmitterGpu* emitters [[buffer( 7 )]],
	device AcousticEmitterTraceOutGpu* emitterOut [[buffer( 11 )]], uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.emitterCount ) {
		return;
	}

	const float3 listenerPos = params.listenerPosAndNearM.xyz;
	const float nearEps = max( 1.0e-4f, params.listenerPosAndNearM.w );
	const float soundSpeed = max( 50.0f, params.listenerRightAndSoundSpeed.w );
	const float3 emitterPos = emitters[gid].posAndRadiusM.xyz;
	const float3 delta = emitterPos - listenerPos;
	const float dist = length( delta );

	AcousticEmitterTraceOutGpu out{};
	out.directDistanceM = dist;
	out.totalDiffractionProbes = params.diffractionProbeCount;

	if ( dist <= nearEps * 2.0f ) {
		for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
			out.directBandGain[b] = 1.0f;
			out.diffractedBandGain[b] = 0.0f;
		}
		out.directOcclusion01 = 0.0f;
		out.edgeDiffractionRatio01 = 0.0f;
		emitterOut[gid] = out;
		return;
	}

	const float3 dir = delta / dist;

	intersector<triangle_data, instancing> inter;
	inter.assume_geometry_type( geometry_type::triangle );
	inter.force_opacity( forced_opacity::opaque );
	inter.accept_any_intersection( false );

	ray fwdRay( listenerPos, dir, nearEps, max( nearEps, dist - nearEps ) );
	auto fwdHit = inter.intersect( fwdRay, tlas, 0xFFu );

	if ( fwdHit.type != intersection_type::triangle || fwdHit.distance >= dist - nearEps ) {
		// Completely unoccluded direct line-of-sight!
		for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
			out.directBandGain[b] = rtSqrt( airEnergyAttenuation( dist, b, params.airHumidity01 ) );
			out.diffractedBandGain[b] = 0.0f;
		}
		out.directOcclusion01 = 0.0f;
		out.edgeDiffractionRatio01 = 0.0f;
		out.wallThicknessM = 0.0f;
		out.directHitCount = 0u;
		out.openDiffractionPaths = 0u;
		emitterOut[gid] = out;
		return;
	}

	// Direct path is occluded! Forward ray-march across intervening solid wall slabs so
	// air gaps between separate walls are NEVER counted as solid material thickness.
	constexpr uint32_t kMaxDirectSteps = 16u;
	constexpr uint32_t kMaxOpenSlabs = 4u;
	const float stepEps = max( nearEps, 1.0e-3f );

	OpenWallSlab openSlabs[kMaxOpenSlabs];
	uint32_t openSlabCount = 0u;

	float totalThicknessM = 0.0f;
	uint32_t totalHits = 0u;
	float totalLossDb[kAcousticBandCount];
	for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
		totalLossDb[b] = 0.0f;
	}

	auto curHit = fwdHit;
	for ( uint32_t step = 0u; step < kMaxDirectSteps; ++step ) {
		const float hitT = curHit.distance;
		const uint32_t instId = curHit.instance_id;
		constant AcousticInstanceMetaGpu& inst = instances[instId];
		const uint32_t matId =
			resolveHitMaterialId( inst, triMaterialIds, curHit.primitive_id, params.materialCount );
		totalHits += 1u;

		// Pair entry/exit hits belonging to the same solid wall instance; air gaps add 0 thickness.
		uint32_t matchIdx = kMaxOpenSlabs;
		for ( uint32_t k = 0u; k < openSlabCount; ++k ) {
			if ( openSlabs[k].instanceId == instId ) {
				matchIdx = k;
				break;
			}
		}

		if ( matchIdx < openSlabCount ) {
			const float segThick = max( 0.04f, hitT - openSlabs[matchIdx].enterT );
			accumulateWallSlabLoss( materials, openSlabs[matchIdx].matId, segThick, totalThicknessM,
									totalLossDb );
			openSlabs[matchIdx] = openSlabs[openSlabCount - 1u];
			openSlabCount -= 1u;
		} else if ( openSlabCount < kMaxOpenSlabs ) {
			openSlabs[openSlabCount].instanceId = instId;
			openSlabs[openSlabCount].matId = matId;
			openSlabs[openSlabCount].enterT = hitT;
			openSlabCount += 1u;
		} else {
			accumulateWallSlabLoss( materials, matId, 0.25f, totalThicknessM, totalLossDb );
		}

		const float nextMin = hitT + stepEps;
		if ( nextMin >= dist - nearEps ) {
			break;
		}
		ray nextRay( listenerPos, dir, nextMin, dist - nearEps );
		curHit = inter.intersect( nextRay, tlas, 0xFFu );
		if ( curHit.type != intersection_type::triangle || curHit.distance >= dist - nearEps ) {
			break;
		}
	}

	// Any unclosed single-sided wall sheet contributes a standard thin-partition thickness (0.25 m).
	for ( uint32_t k = 0u; k < openSlabCount; ++k ) {
		const float thinThick = min( 0.25f, max( 0.04f, dist - openSlabs[k].enterT ) );
		accumulateWallSlabLoss( materials, openSlabs[k].matId, thinThick, totalThicknessM, totalLossDb );
	}

	out.directHitCount = totalHits;
	out.wallThicknessM = totalThicknessM;

	float meanTransAmp = 0.0f;
	for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
		const float transAmp = rtPow10( -0.05f * rtClamp( totalLossDb[b], 0.0f, 96.0f ) );
		const float airAmp = rtSqrt( airEnergyAttenuation( dist, b, params.airHumidity01 ) );
		out.directBandGain[b] = transAmp * airAmp;
		meanTransAmp += transAmp;
	}
	meanTransAmp *= 0.125f;
	out.directOcclusion01 = rtClamp( 1.0f - meanTransAmp, 0.0f, 1.0f );

	// Trace UTD Edge-Diffraction bypass probes in concentric rings around obstacle midpoint.
	intersector<triangle_data, instancing> shadowInter;
	shadowInter.assume_geometry_type( geometry_type::triangle );
	shadowInter.force_opacity( forced_opacity::opaque );
	shadowInter.accept_any_intersection( true );

	const float3 midPos = 0.5f * ( listenerPos + emitterPos );
	float3 tAxis, bAxis;
	buildOrthonormalBasis( dir, tAxis, bAxis );
	const uint32_t probeCount = params.diffractionProbeCount;
	const float baseRadius = max( 0.25f, params.diffractionProbeRadiusM );

	float bestDetourM = 1.0e9f;
	uint32_t openCount = 0u;
	for ( uint32_t p = 0u; p < probeCount; ++p ) {
		const uint32_t ring = p & 1u;
		const float radius = baseRadius * ( ring == 0u ? 1.0f : 2.0f );
		const float angle = ( kAcousticTwoPi * float( p ) ) / float( max( 1u, probeCount ) );
		const float3 probePos = midPos + ( tAxis * cos( angle ) + bAxis * sin( angle ) ) * radius;

		const float3 leg1 = probePos - listenerPos;
		const float len1 = length( leg1 );
		const float3 leg2 = emitterPos - probePos;
		const float len2 = length( leg2 );
		if ( len1 <= nearEps * 2.0f || len2 <= nearEps * 2.0f ) {
			continue;
		}
		ray r1( listenerPos, leg1 / len1, nearEps, len1 - nearEps );
		auto h1 = shadowInter.intersect( r1, tlas, 0xFFu );
		if ( h1.type == intersection_type::triangle ) {
			continue;
		}
		ray r2( probePos, leg2 / len2, nearEps, len2 - nearEps );
		auto h2 = shadowInter.intersect( r2, tlas, 0xFFu );
		if ( h2.type == intersection_type::triangle ) {
			continue;
		}

		openCount += 1u;
		const float detourM = max( 0.0f, ( len1 + len2 ) - dist );
		bestDetourM = min( bestDetourM, detourM );
	}

	out.openDiffractionPaths = openCount;
	if ( openCount > 0u && bestDetourM < 1.0e8f ) {
		float meanDiffGain = 0.0f;
		for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
			const float lossDb = utdDiffractionLossDb( bestDetourM, kAcousticBandCenterHz[b], soundSpeed,
													   params.maxDiffractionLossDb );
			const float diffAmp = rtPow10( -0.05f * lossDb );
			const float airAmp = rtSqrt( airEnergyAttenuation( dist + bestDetourM, b, params.airHumidity01 ) );
			out.diffractedBandGain[b] = diffAmp * airAmp;
			meanDiffGain += diffAmp;
		}
		meanDiffGain *= 0.125f;
		const float openFrac = float( openCount ) / float( max( 1u, probeCount ) );
		out.edgeDiffractionRatio01 = rtClamp( openFrac * meanDiffGain, 0.0f, 1.0f );
	} else {
		for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
			out.diffractedBandGain[b] = 0.0f;
		}
		out.edgeDiffractionRatio01 = 0.0f;
	}

	emitterOut[gid] = out;
}
