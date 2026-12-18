// ============================================================================
// OrraShaderChecker.metal — Live Metal 3.1 GPU Verification Kernels
//
// Compiles cleanly under:
//   -std=metal3.1 -fmetal-math-mode=safe -Wall -Werror
//
// Kernels:
//   1. orraWhiteFurnaceKernel            : Unbiased MIS hemisphere quadrature
//                                          across roughness [0.01..1.0] & angles
//                                          [0..89 deg] proving directional albedo
//                                          <= 1.005 (catches energy creation).
//   2. orraHelmholtzReciprocityKernel    : Evaluates |f_r(wi, wo) - f_r(wo, wi)|
//                                          across randomized direction pairs.
//   3. orraCornerCaseFuzzKernel          : Adversarial corner-case fuzzer with
//                                          atomic NaN/Inf/negative-radiance traps.
//   4. orraParityEvalKernel              : 100%-element CPU <-> Metal parity kernel.
//   5. orraLookDevSphereKernel           : 6-preset canonical LookDev golden sphere.
//   6. orraLookDevPerceptualCompareKernel: Live GPU CIEDE2000 + local SSIM +
//                                          LDR-FLIP-style perceptual comparator.
//
// 100% engine-generic. Zero project-specific dependencies.
// ============================================================================

#ifndef ORRA_SHADER_CHECKER_H_INCLUDED
#include "Engine/Shaders/OrraShaderChecker.h"
#endif

using namespace metal;
using namespace engine::shaders;

// ============================================================================
// 1. Live GPU White-Furnace Energy Conservation Kernel
//    (Heitz 2018 GGX VNDF + Cosine Balance-Heuristic MIS — Zero Grazing Spikes)
// ============================================================================

static inline float shkSmithG1Ggx( float nDotV, float alpha ) {
	_Pragma( "clang fp contract(off)" )
	const float a2 = alpha * alpha;
	const float nv = shkMax( nDotV, 1.0e-5f );
	return shkDiv( 2.0f * nv, nv + shkSqrt( ( nv * nv ) * ( 1.0f - a2 ) + a2 ) );
}

static inline float3 shkSampleGgxVndf( float3 v, float alpha, float u1, float u2 ) {
	_Pragma( "clang fp contract(off)" )
	const float3 vh = shkSafeNormalize3( float3( alpha * v.x, alpha * v.y, v.z ), float3( 0.0f, 0.0f, 1.0f ) );
	const float lensq = vh.x * vh.x + vh.y * vh.y;
	const float3 t1 = ( lensq > 1.0e-12f ) ? ( float3( -vh.y, vh.x, 0.0f ) * shkDiv( 1.0f, shkSqrt( lensq ) ) )
										   : float3( 1.0f, 0.0f, 0.0f );
	const float3 t2 = cross( vh, t1 );

	const float r = shkSqrt( shkSaturate( u1 ) );
	const float phi = kCheckerTwoPi * u2;
	const float p1 = r * shkCos( phi );
	const float p2Raw = r * shkSin( phi );
	const float s = 0.5f * ( 1.0f + vh.z );
	const float p2 = ( 1.0f - s ) * shkSqrt( shkMax( 1.0f - p1 * p1, 0.0f ) ) + s * p2Raw;
	const float p3 = shkSqrt( shkMax( 1.0f - p1 * p1 - p2 * p2, 0.0f ) );

	const float3 nh = p1 * t1 + p2 * t2 + p3 * vh;
	return shkSafeNormalize3( float3( alpha * nh.x, alpha * nh.y, shkMax( 0.0f, nh.z ) ), float3( 0.0f, 0.0f, 1.0f ) );
}

kernel void orraWhiteFurnaceKernel( constant WhiteFurnaceParams& params [[buffer( 0 )]],
									constant CheckerMaterialParams& baseMat [[buffer( 1 )]],
									device WhiteFurnaceCellResult* outCells [[buffer( 2 )]],
									uint2 gid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( gid.x >= params.roughnessSteps || gid.y >= params.angleSteps ) {
		return;
	}

	const float rT = ( params.roughnessSteps > 1u )
						 ? shkDiv( static_cast<float>( gid.x ), static_cast<float>( params.roughnessSteps - 1u ) )
						 : 0.0f;
	const float aT = ( params.angleSteps > 1u )
						 ? shkDiv( static_cast<float>( gid.y ), static_cast<float>( params.angleSteps - 1u ) )
						 : 0.0f;

	const float roughness = shkMix( params.minRoughness, params.maxRoughness, rT );
	const float angleDeg = aT * params.maxAngleDeg;
	const float angleRad = angleDeg * kCheckerDegToRad;

	CheckerMaterialParams mat = baseMat;
	mat.roughnessIorWetnessAge.x = roughness;

	const float3 n = float3( 0.0f, 0.0f, 1.0f );
	const float3 v = float3( shkSin( angleRad ), 0.0f, shkMax( shkCos( angleRad ), 1.0e-5f ) );

	// Match effective alpha inside shkEvaluateCanonicalBrdf so GGX VNDF sampler aligns with peak.
	const float wet = shkSaturate( mat.roughnessIorWetnessAge.z );
	const float ageYears = shkMax( mat.roughnessIorWetnessAge.w, 0.0f );
	const float decayMask = 1.0f - shkExp( -shkDiv( ageYears, 120.0f ) );
	const float rawRough = shkClamp( mat.roughnessIorWetnessAge.x, 0.01f, 1.0f );
	const float roughWet = shkClamp( rawRough * ( 1.0f - 0.45f * wet ) + 0.12f * decayMask, 0.01f, 1.0f );
	const float alpha = shkMax( roughWet * roughWet, 0.0001f );
	const float g1Base = shkSmithG1Ggx( v.z, alpha );

	const float coatW = shkSaturate( mat.sheenCoatParams.z );
	const float coatRough = shkClamp( mat.sheenCoatParams.w, 0.02f, 1.0f );
	const float coatAlpha = shkMax( coatRough * coatRough, 0.0004f );
	const float g1Coat = shkSmithG1Ggx( v.z, coatAlpha );
	const bool hasCoat = ( coatW > 0.001f );

	const uint32_t stratCount = hasCoat ? 3u : 2u;
	const uint32_t perStrat = max( params.hemisphereSamples / stratCount, 16u );
	const uint32_t totalSamples = perStrat * stratCount;
	const float stratProb = shkDiv( 1.0f, static_cast<float>( stratCount ) );
	const float invFourNv = shkDiv( 1.0f, shkMax( 4.0f * v.z, 1.0e-12f ) );

	float3 accum = float3( 0.0f, 0.0f, 0.0f );
	uint32_t nanInfFlag = 0u;

	// Strategy 0: Cosine-weighted hemisphere sampling.
	for ( uint32_t k = 0u; k < perStrat; ++k ) {
		const float u1 = shkDiv( static_cast<float>( k ) + 0.5f, static_cast<float>( perStrat ) );
		const float u2 = shkRadicalInverseVdC( k );
		const float rDisk = shkSqrt( shkSaturate( u1 ) );
		const float phi = kCheckerTwoPi * u2;
		const float3 l = float3( rDisk * shkCos( phi ), rDisk * shkSin( phi ), shkSqrt( shkMax( 1.0f - u1, 0.0f ) ) );

		const float nDotL = l.z;
		if ( nDotL <= 1.0e-6f ) {
			continue;
		}
		const float3 h = shkSafeNormalize3( v + l, n );
		const float nDotH = shkSaturate( h.z );

		const float pDiff = nDotL * kCheckerInvPi;
		const float pVndf = g1Base * shkGgxDistribution( nDotH, alpha ) * invFourNv;
		float pMix = stratProb * ( pDiff + pVndf );
		if ( hasCoat ) {
			const float pCoat = g1Coat * shkGgxDistribution( nDotH, coatAlpha ) * invFourNv;
			pMix += stratProb * pCoat;
		}

		const ShkBrdfResult br = shkEvaluateCanonicalBrdf( n, v, l, mat );
		if ( !shkIsFiniteBits( br.totalBrdf.x ) || !shkIsFiniteBits( br.totalBrdf.y ) ||
			 !shkIsFiniteBits( br.totalBrdf.z ) ) {
			nanInfFlag = 1u;
			continue;
		}
		const float w = shkDiv( nDotL, shkMax( pMix, 1.0e-12f ) );
		accum += br.totalBrdf * w;
	}

	// Strategy 1: Heitz 2018 GGX VNDF importance sampling (base specular lobe).
	for ( uint32_t k = 0u; k < perStrat; ++k ) {
		const float u1 = shkDiv( static_cast<float>( k ) + 0.5f, static_cast<float>( perStrat ) );
		const float u2 = shkRadicalInverseVdC( k + 131u );
		const float3 h = shkSampleGgxVndf( v, alpha, u1, u2 );
		const float vDotH = shkDot3( v, h );
		if ( vDotH <= 1.0e-6f ) {
			continue;
		}
		const float3 l = ( 2.0f * vDotH ) * h - v;
		const float nDotL = l.z;
		if ( nDotL <= 1.0e-6f ) {
			continue;
		}

		const float nDotH = shkSaturate( h.z );
		const float pDiff = nDotL * kCheckerInvPi;
		const float pVndf = g1Base * shkGgxDistribution( nDotH, alpha ) * invFourNv;
		float pMix = stratProb * ( pDiff + pVndf );
		if ( hasCoat ) {
			const float pCoat = g1Coat * shkGgxDistribution( nDotH, coatAlpha ) * invFourNv;
			pMix += stratProb * pCoat;
		}

		const ShkBrdfResult br = shkEvaluateCanonicalBrdf( n, v, l, mat );
		if ( !shkIsFiniteBits( br.totalBrdf.x ) || !shkIsFiniteBits( br.totalBrdf.y ) ||
			 !shkIsFiniteBits( br.totalBrdf.z ) ) {
			nanInfFlag = 1u;
			continue;
		}
		const float w = shkDiv( nDotL, shkMax( pMix, 1.0e-12f ) );
		accum += br.totalBrdf * w;
	}

	// Strategy 2 (if clearcoat active): Heitz 2018 GGX VNDF importance sampling (clearcoat lobe).
	if ( hasCoat ) {
		for ( uint32_t k = 0u; k < perStrat; ++k ) {
			const float u1 = shkDiv( static_cast<float>( k ) + 0.5f, static_cast<float>( perStrat ) );
			const float u2 = shkRadicalInverseVdC( k + 263u );
			const float3 h = shkSampleGgxVndf( v, coatAlpha, u1, u2 );
			const float vDotH = shkDot3( v, h );
			if ( vDotH <= 1.0e-6f ) {
				continue;
			}
			const float3 l = ( 2.0f * vDotH ) * h - v;
			const float nDotL = l.z;
			if ( nDotL <= 1.0e-6f ) {
				continue;
			}

			const float nDotH = shkSaturate( h.z );
			const float pDiff = nDotL * kCheckerInvPi;
			const float pVndf = g1Base * shkGgxDistribution( nDotH, alpha ) * invFourNv;
			const float pCoat = g1Coat * shkGgxDistribution( nDotH, coatAlpha ) * invFourNv;
			const float pMix = stratProb * ( pDiff + pVndf + pCoat );

			const ShkBrdfResult br = shkEvaluateCanonicalBrdf( n, v, l, mat );
			if ( !shkIsFiniteBits( br.totalBrdf.x ) || !shkIsFiniteBits( br.totalBrdf.y ) ||
				 !shkIsFiniteBits( br.totalBrdf.z ) ) {
				nanInfFlag = 1u;
				continue;
			}
			const float w = shkDiv( nDotL, shkMax( pMix, 1.0e-12f ) );
			accum += br.totalBrdf * w;
		}
	}

	const float invTotal = shkDiv( 1.0f, static_cast<float>( totalSamples ) );
	const float3 albedo = accum * invTotal;
	const float maxCh = shkMax( albedo.x, shkMax( albedo.y, albedo.z ) );
	if ( !shkIsFiniteBits( albedo.x ) || !shkIsFiniteBits( albedo.y ) || !shkIsFiniteBits( albedo.z ) ) {
		nanInfFlag = 1u;
	}

	WhiteFurnaceCellResult cell;
	cell.roughness = roughness;
	cell.viewAngleDeg = angleDeg;
	cell.directionalAlbedoR = albedo.x;
	cell.directionalAlbedoG = albedo.y;
	cell.directionalAlbedoB = albedo.z;
	cell.maxChannelAlbedo = maxCh;
	cell.nanInfDetected = nanInfFlag;
	cell.energyViolationDetected = ( nanInfFlag != 0u || maxCh > params.maxAllowedAlbedo ) ? 1u : 0u;

	const uint32_t cellIdx = gid.y * params.roughnessSteps + gid.x;
	outCells[cellIdx] = cell;
}

// ============================================================================
// 2. Live GPU Helmholtz Reciprocity Checker Kernel
// ============================================================================

kernel void orraHelmholtzReciprocityKernel( device const HelmholtzPairInput* pairs [[buffer( 0 )]],
											constant CheckerMaterialParams& baseMat [[buffer( 1 )]],
											constant uint32_t& pairCount [[buffer( 2 )]],
											constant float& maxAbsErr [[buffer( 3 )]],
											device HelmholtzPairOutput* outPairs [[buffer( 4 )]],
											uint gid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( gid >= pairCount ) {
		return;
	}

	const HelmholtzPairInput p = pairs[gid];
	CheckerMaterialParams mat = baseMat;
	mat.baseColorMetallic = float4( p.baseColorIor.x, p.baseColorIor.y, p.baseColorIor.z, p.woMetallic.w );
	mat.roughnessIorWetnessAge.x = p.wiRough.w;
	mat.roughnessIorWetnessAge.y = p.baseColorIor.w;

	const float3 n = float3( 0.0f, 0.0f, 1.0f );
	const float3 wi = float3( p.wiRough.x, p.wiRough.y, p.wiRough.z );
	const float3 wo = float3( p.woMetallic.x, p.woMetallic.y, p.woMetallic.z );

	const float3 f1 = shkEvaluateCanonicalBrdf( n, wo, wi, mat ).totalBrdf;
	const float3 f2 = shkEvaluateCanonicalBrdf( n, wi, wo, mat ).totalBrdf;

	const bool nonFin = !shkIsFiniteBits( f1.x ) || !shkIsFiniteBits( f1.y ) || !shkIsFiniteBits( f1.z ) ||
						!shkIsFiniteBits( f2.x ) || !shkIsFiniteBits( f2.y ) || !shkIsFiniteBits( f2.z );

	const float diffR = shkAbs( f1.x - f2.x );
	const float diffG = shkAbs( f1.y - f2.y );
	const float diffB = shkAbs( f1.z - f2.z );
	const float maxDiff = nonFin ? 1.0e9f : shkMax( diffR, shkMax( diffG, diffB ) );
	const float violated = ( nonFin || maxDiff > maxAbsErr ) ? 1.0f : 0.0f;

	HelmholtzPairOutput outVal;
	outVal.fWiWo = float4( f1.x, f1.y, f1.z, maxDiff );
	outVal.fWoWi = float4( f2.x, f2.y, f2.z, violated );
	outPairs[gid] = outVal;
}

// ============================================================================
// 3. Live GPU Adversarial Corner-Case Fuzzer with SIMD->TG Atomic Trap Reduction
// ============================================================================

kernel void orraCornerCaseFuzzKernel( device const CornerFuzzCase* cases [[buffer( 0 )]],
									  constant CheckerMaterialParams& baseMat [[buffer( 1 )]],
									  constant uint32_t& caseCount [[buffer( 2 )]],
									  device CornerFuzzTrapCountersGpu* counters [[buffer( 3 )]],
									  device float4* outRadiance [[buffer( 4 )]],
									  uint gid [[thread_position_in_grid]],
									  uint lid [[thread_index_in_threadgroup]],
									  uint simdLane [[thread_index_in_simdgroup]],
									  uint simdId [[simdgroup_index_in_threadgroup]],
									  uint tgSize [[threads_per_threadgroup]] ) {
	_Pragma( "clang fp contract(off)" )
	// Per-SIMD-group reduction staging (supports any TG up to 1024 threads = 32 SIMD groups = 1,024 B SRAM).
	threadgroup uint4 tgTrapCounts[32];   // (nan, inf, neg, overflow)
	threadgroup uint3 tgEvalAndFirst[32]; // (evaluated, minFailIdx, orFailFlags)

	uint32_t localEval = 0u;
	uint32_t localNan = 0u;
	uint32_t localInf = 0u;
	uint32_t localNeg = 0u;
	uint32_t localOverflow = 0u;
	uint32_t localFailIdx = 0xFFFFFFFFu;
	uint32_t localFailFlags = 0u;

	if ( gid < caseCount ) {
		localEval = 1u;

		const CornerFuzzCase fc = cases[gid];
		CheckerMaterialParams mat = baseMat;
		mat.roughnessIorWetnessAge =
			float4( fc.tangentAndRough.w, fc.lightAndIor.w, fc.wetnessAgeMetallicFault.x, fc.wetnessAgeMetallicFault.y );
		mat.baseColorMetallic.w = fc.wetnessAgeMetallicFault.z;
		const uint32_t caseFault = ( fc.wetnessAgeMetallicFault.w > 0.5f )
									   ? static_cast<uint32_t>( fc.wetnessAgeMetallicFault.w + 0.5f )
									   : 0u;
		mat.faultInjectionMask = baseMat.faultInjectionMask | caseFault;

		const float3 rawN = float3( fc.normalAndTag.x, fc.normalAndTag.y, fc.normalAndTag.z );
		const float3 rawT = float3( fc.tangentAndRough.x, fc.tangentAndRough.y, fc.tangentAndRough.z );
		const float3 safeN = shkSafeNormalize3( rawN, float3( 0.0f, 0.0f, 1.0f ) );
		const float3 orthoT = shkSafeNormalize3( rawT - safeN * shkDot3( rawT, safeN ), float3( 1.0f, 0.0f, 0.0f ) );

		float3 v = float3( fc.viewAndCosOverride.x, fc.viewAndCosOverride.y, fc.viewAndCosOverride.z );
		if ( fc.viewAndCosOverride.w >= 0.0f ) {
			const float c = shkClamp( fc.viewAndCosOverride.w, 0.0f, 1.0f );
			const float s = shkSqrt( shkMax( 1.0f - c * c, 0.0f ) );
			v = safeN * c + orthoT * s;
		}
		const float3 l = float3( fc.lightAndIor.x, fc.lightAndIor.y, fc.lightAndIor.z );

		const ShkBrdfResult br = shkEvaluateCanonicalBrdf( rawN, v, l, mat );
		const float nDotL = shkSaturate( shkDot3( safeN, shkSafeNormalize3( l, safeN ) ) );
		const float3 radiance = br.totalBrdf * nDotL;

		const bool hasNan = shkIsNanBits( radiance.x ) || shkIsNanBits( radiance.y ) || shkIsNanBits( radiance.z ) ||
							shkIsNanBits( br.totalBrdf.x ) || shkIsNanBits( br.totalBrdf.y ) ||
							shkIsNanBits( br.totalBrdf.z ) || shkIsNanBits( orthoT.x );
		const bool hasInf = shkIsInfBits( radiance.x ) || shkIsInfBits( radiance.y ) || shkIsInfBits( radiance.z ) ||
							shkIsInfBits( br.totalBrdf.x ) || shkIsInfBits( br.totalBrdf.y ) ||
							shkIsInfBits( br.totalBrdf.z );
		const bool hasNeg = ( !hasNan && !hasInf ) &&
							( radiance.x < -1.0e-6f || radiance.y < -1.0e-6f || radiance.z < -1.0e-6f ||
							  br.totalBrdf.x < -1.0e-6f || br.totalBrdf.y < -1.0e-6f || br.totalBrdf.z < -1.0e-6f );
		const bool hasOverflow =
			( !hasNan && !hasInf ) && ( radiance.x > 1.0e6f || radiance.y > 1.0e6f || radiance.z > 1.0e6f );

		if ( hasNan ) {
			localNan = 1u;
			localFailFlags |= 1u;
		}
		if ( hasInf ) {
			localInf = 1u;
			localFailFlags |= 2u;
		}
		if ( hasNeg ) {
			localNeg = 1u;
			localFailFlags |= 4u;
		}
		if ( hasOverflow ) {
			localOverflow = 1u;
			localFailFlags |= 8u;
		}
		if ( localFailFlags != 0u ) {
			localFailIdx = gid;
		}

		outRadiance[gid] = float4( radiance.x, radiance.y, radiance.z, static_cast<float>( localFailFlags ) );
	}

	// Uniform simd_sum/simd_min/simd_or -> TG SRAM -> 1 global atomic per counter per TG.
	const uint32_t sgEval = simd_sum( localEval );
	const uint32_t sgNan = simd_sum( localNan );
	const uint32_t sgInf = simd_sum( localInf );
	const uint32_t sgNeg = simd_sum( localNeg );
	const uint32_t sgOverflow = simd_sum( localOverflow );
	const uint32_t sgFailIdx = simd_min( localFailIdx );
	const uint32_t sgFailFlags = simd_or( localFailFlags );

	if ( simdLane == 0u ) {
		tgTrapCounts[simdId] = uint4( sgNan, sgInf, sgNeg, sgOverflow );
		tgEvalAndFirst[simdId] = uint3( sgEval, sgFailIdx, sgFailFlags );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lid == 0u ) {
		const uint32_t simdGroups = ( tgSize + 31u ) / 32u;
		uint4 sumTraps = uint4( 0u );
		uint32_t sumEval = 0u;
		uint32_t minFailIdx = 0xFFFFFFFFu;
		uint32_t orFailFlags = 0u;
		for ( uint32_t s = 0u; s < simdGroups; ++s ) {
			sumTraps += tgTrapCounts[s];
			sumEval += tgEvalAndFirst[s].x;
			minFailIdx = min( minFailIdx, tgEvalAndFirst[s].y );
			orFailFlags |= tgEvalAndFirst[s].z;
		}
		if ( sumEval != 0u ) {
			metal::atomic_fetch_add_explicit( &counters->casesEvaluated, sumEval, metal::memory_order_relaxed );
		}
		if ( sumTraps.x != 0u ) {
			metal::atomic_fetch_add_explicit( &counters->nanCount, sumTraps.x, metal::memory_order_relaxed );
		}
		if ( sumTraps.y != 0u ) {
			metal::atomic_fetch_add_explicit( &counters->infCount, sumTraps.y, metal::memory_order_relaxed );
		}
		if ( sumTraps.z != 0u ) {
			metal::atomic_fetch_add_explicit( &counters->negativeRadianceCount, sumTraps.z,
											  metal::memory_order_relaxed );
		}
		if ( sumTraps.w != 0u ) {
			metal::atomic_fetch_add_explicit( &counters->energyOverflowCount, sumTraps.w, metal::memory_order_relaxed );
		}
		if ( orFailFlags != 0u ) {
			metal::atomic_fetch_min_explicit( &counters->firstFailCaseIndex, minFailIdx, metal::memory_order_relaxed );
			metal::atomic_fetch_or_explicit( &counters->firstFailFlags, orFailFlags, metal::memory_order_relaxed );
		}
	}
}

// ============================================================================
// 4. Live GPU 100%-Element CPU <-> Metal Exact Parity Kernel
// ============================================================================

kernel void orraParityEvalKernel( device const ParityEvalInput* inputs [[buffer( 0 )]],
								  constant CheckerMaterialParams& baseMat [[buffer( 1 )]],
								  constant uint32_t& count [[buffer( 2 )]],
								  device ParityEvalOutput* outputs [[buffer( 3 )]],
								  uint gid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( gid >= count ) {
		return;
	}
	outputs[gid] = shkEvaluateParitySample( inputs[gid], baseMat );
}

// ============================================================================
// 5. Live GPU 6-Preset Multi-Light LookDev Golden Sphere Kernel
// ============================================================================

kernel void orraLookDevSphereKernel( constant LookDevSphereParams& params [[buffer( 0 )]],
									 constant CheckerMaterialParams& mat [[buffer( 1 )]],
									 device float4* outSrgbImage [[buffer( 2 )]],
									 uint2 gid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( gid.x >= params.width || gid.y >= params.height ) {
		return;
	}

	const uint32_t idx = gid.y * params.width + gid.x;
	const float wF = static_cast<float>( params.width );
	const float hF = static_cast<float>( params.height );
	const float minDim = shkMin( wF, hF );
	const float radius = 0.42f * minDim;
	const float cx = 0.5f * wF;
	const float cy = 0.5f * hF;

	const float nx = shkDiv( ( static_cast<float>( gid.x ) + 0.5f ) - cx, radius );
	const float ny = shkDiv( cy - ( static_cast<float>( gid.y ) + 0.5f ), radius );
	const float r2 = nx * nx + ny * ny;

	if ( r2 > 1.0f ) {
		outSrgbImage[idx] = float4( 0.05f, 0.05f, 0.06f, 0.0f );
		return;
	}

	const float nz = shkSqrt( shkMax( 1.0f - r2, 0.0f ) );
	const float3 n = float3( nx, ny, nz );
	const float3 v = float3( 0.0f, 0.0f, 1.0f );

	const float3 keyDir = float3( params.keyLightDirIntensity.x, params.keyLightDirIntensity.y,
								  params.keyLightDirIntensity.z );
	const float keyIntensity = params.keyLightDirIntensity.w;
	const float3 keyColor = float3( params.keyLightColorAmbient.x, params.keyLightColorAmbient.y,
									params.keyLightColorAmbient.z );
	const float ambientIntensity = params.keyLightColorAmbient.w;

	const float3 rimDir = float3( params.rimLightDirIntensity.x, params.rimLightDirIntensity.y,
								  params.rimLightDirIntensity.z );
	const float rimIntensity = params.rimLightDirIntensity.w;

	const float nDotLKey = shkSaturate( shkDot3( n, keyDir ) );
	const float nDotLRim = shkSaturate( shkDot3( n, rimDir ) );

	const ShkBrdfResult brKey = shkEvaluateCanonicalBrdf( n, v, keyDir, mat );
	const ShkBrdfResult brRim = shkEvaluateCanonicalBrdf( n, v, rimDir, mat );

	float3 hdr = ( brKey.totalBrdf * keyColor ) * ( keyIntensity * nDotLKey ) +
				 ( brRim.totalBrdf * float3( 0.90f, 0.94f, 1.0f ) ) * ( rimIntensity * nDotLRim );

	// Hemisphere sky/ground ambient + cavity occlusion modulation for preset 4 (Cavity).
	const float skyHemisphere = 0.35f + 0.65f * shkSaturate( 0.5f * ( n.y + 1.0f ) );
	const float cavityAo = ( params.presetIndex == static_cast<uint32_t>( LookDevLightPreset::Cavity ) )
							   ? ( 0.25f + 0.75f * nz * nz )
							   : 1.0f;
	const float metallic = shkSaturate( mat.baseColorMetallic.w );
	const float3 baseCol = float3( shkSaturate( mat.baseColorMetallic.x ), shkSaturate( mat.baseColorMetallic.y ),
								   shkSaturate( mat.baseColorMetallic.z ) );
	const float3 ambientTint = shkMix3( float3( 0.22f, 0.20f, 0.18f ), keyColor, skyHemisphere );
	const float3 ambIrrad = baseCol * ambientTint * ( ambientIntensity * ( 1.0f - 0.65f * metallic ) * cavityAo );
	hdr += ambIrrad;

	// Monotonic Reinhard tone mapping + display sRGB encoding (preserves NaN if injected).
	if ( !shkIsFiniteBits( hdr.x ) || !shkIsFiniteBits( hdr.y ) || !shkIsFiniteBits( hdr.z ) ) {
		outSrgbImage[idx] = float4( hdr.x, hdr.y, hdr.z, 1.0f );
		return;
	}

	const float sR = shkLinearToSrgbChannel( shkToneMapReinhardChannel( hdr.x ) );
	const float sG = shkLinearToSrgbChannel( shkToneMapReinhardChannel( hdr.y ) );
	const float sB = shkLinearToSrgbChannel( shkToneMapReinhardChannel( hdr.z ) );
	outSrgbImage[idx] = float4( sR, sG, sB, 1.0f );
}

// ============================================================================
// 6. Live GPU CIEDE2000 + Local 5x5 SSIM + LDR-FLIP-Style Perceptual Kernel
// ============================================================================

static inline float3 shkSrgbPixelToLinear( float4 px ) {
	_Pragma( "clang fp contract(off)" )
	return float3( shkSrgbToLinearChannel( px.x ), shkSrgbToLinearChannel( px.y ), shkSrgbToLinearChannel( px.z ) );
}

static inline float shkSrgbLuma( float4 px ) {
	_Pragma( "clang fp contract(off)" )
	return 0.2126f * px.x + 0.7152f * px.y + 0.0722f * px.z;
}

kernel void orraLookDevPerceptualCompareKernel( device const float4* baselineImg [[buffer( 0 )]],
												device const float4* candidateImg [[buffer( 1 )]],
												constant uint32_t& width [[buffer( 2 )]],
												constant uint32_t& height [[buffer( 3 )]],
												device float4* perPixelMetrics [[buffer( 4 )]],
												uint2 gid [[thread_position_in_grid]],
												uint2 tgid [[threadgroup_position_in_grid]],
												uint2 ltid [[thread_position_in_threadgroup]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( width == 0u || height == 0u ) {
		return;
	}

	// 20x20 halo tile (radius 2 for 5x5 SSIM + 3x3 FLIP/Sobel) for 16x16 TG = 12,800 B SRAM (<= 32 KiB).
	// Replaces 70 un-tiled global DRAM reads/pixel with ~3.125 coalesced halo loads/pixel (22.4x reduction).
	constexpr uint32_t kTileDim = kCheckerCompareTileDim;
	constexpr uint32_t kHaloRad = kCheckerCompareHaloRadius;
	constexpr uint32_t kHaloDim = kCheckerCompareHaloDim;
	constexpr uint32_t kHaloCount = kHaloDim * kHaloDim;
	constexpr uint32_t kTgThreads = kTileDim * kTileDim;

	threadgroup float4 tgBase[kHaloCount];
	threadgroup float4 tgCand[kHaloCount];

	const int32_t wI = static_cast<int32_t>( width );
	const int32_t hI = static_cast<int32_t>( height );
	const int32_t tileOriginX = static_cast<int32_t>( tgid.x * kTileDim ) - static_cast<int32_t>( kHaloRad );
	const int32_t tileOriginY = static_cast<int32_t>( tgid.y * kTileDim ) - static_cast<int32_t>( kHaloRad );
	const uint32_t lid = ltid.y * kTileDim + ltid.x;

	for ( uint32_t tileIdx = lid; tileIdx < kHaloCount; tileIdx += kTgThreads ) {
		const uint32_t ty = tileIdx / kHaloDim;
		const uint32_t tx = tileIdx - ty * kHaloDim;
		const int32_t gx = clamp( tileOriginX + static_cast<int32_t>( tx ), 0, wI - 1 );
		const int32_t gy = clamp( tileOriginY + static_cast<int32_t>( ty ), 0, hI - 1 );
		const uint32_t gIdx = static_cast<uint32_t>( gy ) * width + static_cast<uint32_t>( gx );
		tgBase[tileIdx] = baselineImg[gIdx];
		tgCand[tileIdx] = candidateImg[gIdx];
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( gid.x >= width || gid.y >= height ) {
		return;
	}

	const uint32_t idx = gid.y * width + gid.x;
	const uint32_t cx = ltid.x + kHaloRad;
	const uint32_t cy = ltid.y + kHaloRad;
	const uint32_t centerTileIdx = cy * kHaloDim + cx;
	const float4 basePx = tgBase[centerTileIdx];
	const float4 candPx = tgCand[centerTileIdx];

	if ( basePx.w < 0.5f && candPx.w < 0.5f ) {
		perPixelMetrics[idx] = float4( 0.0f, 1.0f, 0.0f, 0.0f );
		return;
	}

	if ( !shkIsFiniteBits( candPx.x ) || !shkIsFiniteBits( candPx.y ) || !shkIsFiniteBits( candPx.z ) ||
		 !shkIsFiniteBits( basePx.x ) || !shkIsFiniteBits( basePx.y ) || !shkIsFiniteBits( basePx.z ) ) {
		perPixelMetrics[idx] = float4( 100.0f, 0.0f, 1.0f, 2.0f );
		return;
	}

	// 1. Exact CIEDE2000 on CIE Lab (D65).
	const float3 baseLin = shkSrgbPixelToLinear( basePx );
	const float3 candLin = shkSrgbPixelToLinear( candPx );
	const float3 labBase = shkLinearRgbToLabD65( baseLin );
	const float3 labCand = shkLinearRgbToLabD65( candLin );
	const float de00 = shkCiede2000( labBase, labCand );

	// 2. Local 5x5 windowed SSIM on display sRGB luminance (served 100% from on-chip TG SRAM).
	float sumX = 0.0f;
	float sumY = 0.0f;
	float sumX2 = 0.0f;
	float sumY2 = 0.0f;
	float sumXY = 0.0f;
	float countW = 0.0f;

	for ( int32_t dy = -2; dy <= 2; ++dy ) {
		const uint32_t hy = static_cast<uint32_t>( static_cast<int32_t>( cy ) + dy );
		const uint32_t rowOff = hy * kHaloDim;
		for ( int32_t dx = -2; dx <= 2; ++dx ) {
			const uint32_t hx = static_cast<uint32_t>( static_cast<int32_t>( cx ) + dx );
			const uint32_t hIdx = rowOff + hx;
			const float4 nb = tgBase[hIdx];
			const float4 nc = tgCand[hIdx];
			if ( nb.w < 0.5f && nc.w < 0.5f ) {
				continue;
			}
			const float lx = shkSrgbLuma( nb );
			const float ly = shkSrgbLuma( nc );
			sumX += lx;
			sumY += ly;
			sumX2 += lx * lx;
			sumY2 += ly * ly;
			sumXY += lx * ly;
			countW += 1.0f;
		}
	}

	const float invW = shkDiv( 1.0f, shkMax( countW, 1.0f ) );
	const float muX = sumX * invW;
	const float muY = sumY * invW;
	const float varX = shkMax( sumX2 * invW - muX * muX, 0.0f );
	const float varY = shkMax( sumY2 * invW - muY * muY, 0.0f );
	const float covXY = sumXY * invW - muX * muY;

	const float c1 = 0.0001f; // (0.01)^2
	const float c2 = 0.0009f; // (0.03)^2
	const float ssimNum = ( 2.0f * muX * muY + c1 ) * ( 2.0f * covXY + c2 );
	const float ssimDen = ( muX * muX + muY * muY + c1 ) * ( varX + varY + c2 );
	const float ssimVal = shkClamp( shkDiv( ssimNum, shkMax( ssimDen, 1.0e-12f ) ), 0.0f, 1.0f );

	// 3. LDR-FLIP-style perceptual error: 3x3 opponent YCxCz CSF spatial blur + Sobel (served 100% from TG SRAM).
	float3 oppBase = float3( 0.0f, 0.0f, 0.0f );
	float3 oppCand = float3( 0.0f, 0.0f, 0.0f );
	float oppW = 0.0f;

	float gxBase = 0.0f;
	float gyBase = 0.0f;
	float gxCand = 0.0f;
	float gyCand = 0.0f;

	for ( int32_t dy = -1; dy <= 1; ++dy ) {
		const uint32_t hy = static_cast<uint32_t>( static_cast<int32_t>( cy ) + dy );
		const uint32_t rowOff = hy * kHaloDim;
		for ( int32_t dx = -1; dx <= 1; ++dx ) {
			const uint32_t hx = static_cast<uint32_t>( static_cast<int32_t>( cx ) + dx );
			const uint32_t hIdx = rowOff + hx;
			const float4 nb = tgBase[hIdx];
			const float4 nc = tgCand[hIdx];
			const float gaussW = ( dx == 0 && dy == 0 ) ? 4.0f : ( ( dx == 0 || dy == 0 ) ? 2.0f : 1.0f );
			oppBase += shkLinearRgbToYCxCz( shkSrgbPixelToLinear( nb ) ) * gaussW;
			oppCand += shkLinearRgbToYCxCz( shkSrgbPixelToLinear( nc ) ) * gaussW;
			oppW += gaussW;

			const float lb = shkSrgbLuma( nb );
			const float lc = shkSrgbLuma( nc );
			const float sx = static_cast<float>( dx ) * ( ( dy == 0 ) ? 2.0f : 1.0f );
			const float sy = static_cast<float>( dy ) * ( ( dx == 0 ) ? 2.0f : 1.0f );
			gxBase += sx * lb;
			gyBase += sy * lb;
			gxCand += sx * lc;
			gyCand += sy * lc;
		}
	}

	const float invOppW = shkDiv( 1.0f, shkMax( oppW, 1.0f ) );
	const float3 dOpp = ( oppBase - oppCand ) * invOppW;
	// Perceptually weighted opponent distance (HyAB-inspired L1 luminance + Euclidean chrominance).
	const float hyab = shkAbs( dOpp.x ) + shkSqrt( dOpp.y * dOpp.y + dOpp.z * dOpp.z );
	const float dEc = 1.0f - shkExp( -shkDiv( hyab, 18.0f ) );

	const float gradBase = shkSqrt( gxBase * gxBase + gyBase * gyBase );
	const float gradCand = shkSqrt( gxCand * gxCand + gyCand * gyCand );
	const float dEf = shkSaturate( shkAbs( gradBase - gradCand ) * 0.5f );
	const float flipErr = shkSaturate( shkMax( dEc, 1.0f - ( 1.0f - dEc ) * ( 1.0f - dEf ) ) );

	perPixelMetrics[idx] = float4( de00, ssimVal, flipErr, 1.0f );
}
