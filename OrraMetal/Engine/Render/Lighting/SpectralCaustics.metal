// ============================================================================
// Hero-Wavelength Spectral Caustics & Thin-Film Wave-Optics Compute Kernels
//
// Features:
//  - Zero-race, strictly flux-conserving fixed-point CIE XYZ atomic splatting
//    (non-negative CIE CMFs prevent negative-lobe clamping energy loss!)
//  - 4-channel rotated Hero-Wavelength sampling across [380 nm, 780 nm]
//  - Exact Sellmeier chromatic dispersion for Water / Crown / Flint / Diamond
//  - Dynamic heightfield wave surface OR analytic optical plano-convex lens
//  - Batch GPU physical Thin-Film Airy wave-optics iridescence evaluator
// ============================================================================

#ifndef ORRA_RENDER_LIGHTING_SPECTRAL_CAUSTICS_H
#include "SpectralCaustics.h"
#endif

using namespace metal;
using namespace engine::render::lighting;

namespace caustic_detail {

inline float3 safeNormalize3( float3 v, float3 fallback ) {
	const float lenSq = dot( v, v );
	if ( !isfinite( lenSq ) || lenSq <= 1e-12f ) {
		return fallback;
	}
	return v * rsqrt( lenSq );
}

// Low-discrepancy R2 hero wavelength shift in [380, 780) nm (zero banding, unbiased).
inline float heroWavelengthForPhoton( uint2 photonCoord, uint32_t frameIdx ) {
	const float u = fract( 0.7548776662f * float( photonCoord.x ) + 0.5698402910f * float( photonCoord.y ) +
						   0.6180339887f * float( frameIdx ) );
	return kSpecLambdaMinNm + u * kSpecLambdaSpanNm;
}

// Evaluates refractive surface height z(x, y) and upward surface normal N (Z-up).
inline void sampleRefractiveSurface( float2 xyCm, constant CausticUniforms& u,
									 texture2d<float, access::sample> heightTex, thread float& outZCm,
									 thread float3& outNormal ) {
	const float baseZ = u.surfaceGeometry.z;
	if ( ( u.opticalMeta.z & kCausticFlagAnalyticLens ) != 0u ) {
		// Smooth spherical-cap / parabolic converging plano-convex optical lens
		// h(x, y) = max(0, 0.5 * k * (R^2 - r^2))  =>  dh/dx = -k * x, dh/dy = -k * y
		const float R = max( u.lensAndScaleMeta.x, 1.0f );
		const float k = u.lensAndScaleMeta.y;
		const float r2 = dot( xyCm, xyCm );
		if ( r2 < R * R ) {
			outZCm = baseZ + 0.5f * k * ( R * R - r2 );
			const float dhdx = -k * xyCm.x;
			const float dhdy = -k * xyCm.y;
			outNormal = safeNormalize3( float3( -dhdx, -dhdy, 1.0f ), float3( 0.0f, 0.0f, 1.0f ) );
		} else {
			outZCm = baseZ;
			outNormal = float3( 0.0f, 0.0f, 1.0f );
		}
		return;
	}

	// Dynamic 2D heightfield wave surface (central differences for exact gradient)
	constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );
	const float span = max( u.surfaceGeometry.x, 1.0f );
	const float2 uv = ( xyCm / span ) + 0.5f;
	const float hScale = u.lensAndScaleMeta.w;
	const float texel = 1.0f / float( max( u.gridDims.x, 2u ) );
	const float worldStep = 2.0f * texel * span;

	const float hC = heightTex.sample( sLin, uv ).r * hScale;
	const float hL = heightTex.sample( sLin, uv - float2( texel, 0.0f ) ).r * hScale;
	const float hR = heightTex.sample( sLin, uv + float2( texel, 0.0f ) ).r * hScale;
	const float hD = heightTex.sample( sLin, uv - float2( 0.0f, texel ) ).r * hScale;
	const float hU = heightTex.sample( sLin, uv + float2( 0.0f, texel ) ).r * hScale;

	const float dhdx = ( hR - hL ) / max( worldStep, 1e-4f );
	const float dhdy = ( hU - hD ) / max( worldStep, 1e-4f );
	outZCm = baseZ + hC;
	outNormal = safeNormalize3( float3( -dhdx, -dhdy, 1.0f ), float3( 0.0f, 0.0f, 1.0f ) );
}

inline void atomicAddU64( device atomic_uint* loPtr, device atomic_uint* hiPtr, uint64_t value ) {
	if ( value == 0ull ) {
		return;
	}
	const uint32_t loAdd = uint32_t( value & 0xFFFFFFFFull );
	uint32_t hiAdd = uint32_t( value >> 32u );
	if ( loAdd > 0u ) {
		const uint32_t prevLo = atomic_fetch_add_explicit( loPtr, loAdd, memory_order_relaxed );
		if ( prevLo + loAdd < prevLo ) {
			hiAdd += 1u;
		}
	}
	if ( hiAdd > 0u ) {
		atomic_fetch_add_explicit( hiPtr, hiAdd, memory_order_relaxed );
	}
}

inline uint64_t floatToFixedU64( float v ) {
	const float clamped = clamp( v + 0.5f, 0.0f, 1.8e19f );
	return uint64_t( clamped );
}

constant uint32_t kCausticCoalesceMasks[6] = { 1u, 2u, 3u, 4u, 8u, 16u };

inline uint32_t simdBallotMask( bool cond ) {
	return static_cast<uint32_t>( static_cast<simd_vote::vote_t>( simd_ballot( cond ) ) );
}

// SIMD-lane target-pixel deduplicated 64-bit CIE XYZ atomic splat.
// Coalesces lanes hitting the same caustic texel via simd_broadcast/simd_sum (full cusp) and
// involution XOR simd_shuffle pairs (curved caustic filaments) before issuing atomicAddU64,
// cutting L2 cusp contention up to 32x with strictly bit-identical 64-bit energy conservation.
inline void simdCoalescedSplatXyz( device atomic_uint* accumXyz, uint32_t receiverW, uint32_t receiverH,
								   bool rayValid, int2 pxCoord, float weight, float3 xyzFlux, float fixedScale,
								   uint32_t lane ) {
	constexpr uint32_t kInvalidPixel = 0xFFFFFFFFu;
	uint32_t pixelIdx = kInvalidPixel;
	uint32_t xLo = 0u, xHi = 0u;
	uint32_t yLo = 0u, yHi = 0u;
	uint32_t zLo = 0u, zHi = 0u;

	if ( rayValid && weight > 1e-6f && pxCoord.x >= 0 && pxCoord.y >= 0 &&
		 pxCoord.x < int32_t( receiverW ) && pxCoord.y < int32_t( receiverH ) ) {
		const float scaleW = weight * fixedScale;
		const uint64_t ix = floatToFixedU64( xyzFlux.x * scaleW );
		const uint64_t iy = floatToFixedU64( xyzFlux.y * scaleW );
		const uint64_t iz = floatToFixedU64( xyzFlux.z * scaleW );
		if ( ( ix | iy | iz ) != 0ull ) {
			pixelIdx = uint32_t( pxCoord.y ) * receiverW + uint32_t( pxCoord.x );
			xLo = uint32_t( ix & 0xFFFFFFFFull );
			xHi = uint32_t( ix >> 32u );
			yLo = uint32_t( iy & 0xFFFFFFFFull );
			yHi = uint32_t( iy >> 32u );
			zLo = uint32_t( iz & 0xFFFFFFFFull );
			zHi = uint32_t( iz >> 32u );
		}
	}

	const uint32_t activeLanes = simdBallotMask( true );
	const uint32_t validMask = simdBallotMask( pixelIdx != kInvalidPixel );
	if ( validMask == 0u ) {
		return;
	}

	// Fast path 1 (bright caustic cusp): all splatting lanes hit the exact same receiver texel!
	// 16-bit limb-split simd_sum prevents uint32 carry overflow (32 * 65535 < 2^21 << 2^32).
	const uint32_t firstLane = ctz( validMask );
	const uint32_t firstPx = simd_broadcast( pixelIdx, ushort( firstLane ) );
	if ( simdBallotMask( ( pixelIdx != kInvalidPixel ) && ( pixelIdx != firstPx ) ) == 0u ) {
		const bool anyHi = simdBallotMask( ( xHi | yHi | zHi ) != 0u ) != 0u;
		uint64_t sumX =
			uint64_t( simd_sum( xLo & 0xFFFFu ) ) + ( uint64_t( simd_sum( xLo >> 16u ) ) << 16u );
		uint64_t sumY =
			uint64_t( simd_sum( yLo & 0xFFFFu ) ) + ( uint64_t( simd_sum( yLo >> 16u ) ) << 16u );
		uint64_t sumZ =
			uint64_t( simd_sum( zLo & 0xFFFFu ) ) + ( uint64_t( simd_sum( zLo >> 16u ) ) << 16u );
		if ( anyHi ) {
			sumX += ( uint64_t( simd_sum( xHi & 0xFFFFu ) ) << 32u ) +
					( uint64_t( simd_sum( xHi >> 16u ) ) << 48u );
			sumY += ( uint64_t( simd_sum( yHi & 0xFFFFu ) ) << 32u ) +
					( uint64_t( simd_sum( yHi >> 16u ) ) << 48u );
			sumZ += ( uint64_t( simd_sum( zHi & 0xFFFFu ) ) << 32u ) +
					( uint64_t( simd_sum( zHi >> 16u ) ) << 48u );
		}
		if ( lane == firstLane ) {
			const uint32_t base = firstPx * 6u;
			atomicAddU64( &accumXyz[base + 0u], &accumXyz[base + 1u], sumX );
			atomicAddU64( &accumXyz[base + 2u], &accumXyz[base + 3u], sumY );
			atomicAddU64( &accumXyz[base + 4u], &accumXyz[base + 5u], sumZ );
		}
		return;
	}

	// Fast path 2 (caustic filaments / multi-texel focus): fixed-depth involution XOR coalescing.
	// Skips payload shuffles completely when no pair shares a target texel (zero serialization!).
	for ( uint32_t mIdx = 0u; mIdx < 6u; ++mIdx ) {
		const uint32_t partner = lane ^ kCausticCoalesceMasks[mIdx];
		const bool partnerActive = ( ( activeLanes >> partner ) & 1u ) != 0u;
		const uint32_t rawOtherPx = simd_shuffle( pixelIdx, ushort( partner ) );
		const uint32_t otherPx = partnerActive ? rawOtherPx : kInvalidPixel;
		const bool matched = ( pixelIdx != kInvalidPixel ) && ( otherPx == pixelIdx );
		if ( simdBallotMask( matched ) != 0u ) {
			const uint32_t oXLo = simd_shuffle( xLo, ushort( partner ) );
			const uint32_t oXHi = simd_shuffle( xHi, ushort( partner ) );
			const uint32_t oYLo = simd_shuffle( yLo, ushort( partner ) );
			const uint32_t oYHi = simd_shuffle( yHi, ushort( partner ) );
			const uint32_t oZLo = simd_shuffle( zLo, ushort( partner ) );
			const uint32_t oZHi = simd_shuffle( zHi, ushort( partner ) );
			if ( matched ) {
				if ( lane < partner ) {
					const uint64_t sx = ( ( uint64_t( xHi ) << 32u ) | uint64_t( xLo ) ) +
										( ( uint64_t( oXHi ) << 32u ) | uint64_t( oXLo ) );
					const uint64_t sy = ( ( uint64_t( yHi ) << 32u ) | uint64_t( yLo ) ) +
										( ( uint64_t( oYHi ) << 32u ) | uint64_t( oYLo ) );
					const uint64_t sz = ( ( uint64_t( zHi ) << 32u ) | uint64_t( zLo ) ) +
										( ( uint64_t( oZHi ) << 32u ) | uint64_t( oZLo ) );
					xLo = uint32_t( sx & 0xFFFFFFFFull );
					xHi = uint32_t( sx >> 32u );
					yLo = uint32_t( sy & 0xFFFFFFFFull );
					yHi = uint32_t( sy >> 32u );
					zLo = uint32_t( sz & 0xFFFFFFFFull );
					zHi = uint32_t( sz >> 32u );
				} else {
					pixelIdx = kInvalidPixel;
					xLo = 0u;
					xHi = 0u;
					yLo = 0u;
					yHi = 0u;
					zLo = 0u;
					zHi = 0u;
				}
			}
		}
	}

	if ( pixelIdx != kInvalidPixel ) {
		const uint32_t base = pixelIdx * 6u;
		const uint64_t sumX = ( uint64_t( xHi ) << 32u ) | uint64_t( xLo );
		const uint64_t sumY = ( uint64_t( yHi ) << 32u ) | uint64_t( yLo );
		const uint64_t sumZ = ( uint64_t( zHi ) << 32u ) | uint64_t( zLo );
		atomicAddU64( &accumXyz[base + 0u], &accumXyz[base + 1u], sumX );
		atomicAddU64( &accumXyz[base + 2u], &accumXyz[base + 3u], sumY );
		atomicAddU64( &accumXyz[base + 4u], &accumXyz[base + 5u], sumZ );
	}
}

} // namespace caustic_detail

// ============================================================================
// Kernel 1: Clear 64-Bit Split Fixed-Point CIE XYZ Atomic Caustic Accumulation Buffer
// ============================================================================
kernel void causticClearAccumKernel( constant CausticUniforms& u [[buffer( 0 )]],
									 device uint32_t* accumXyz [[buffer( 1 )]],
									 uint gid [[thread_position_in_grid]] ) {
	const uint32_t totalUints = u.gridDims.z * u.gridDims.w * 6u;
	if ( gid >= totalUints ) {
		return;
	}
	accumXyz[gid] = 0u;
}

// ============================================================================
// Kernel 2: 4-Channel Hero-Wavelength Refractive Photon Splatting
//
// Safe next bindings: buffer(2) liquidSpecies, texture(1) liquidDepthSpeciesTex.
// Supports both classical Sellmeier optical media (Water/Crown/Flint/Diamond)
// and per-species LiquidSpeciesGpu Cauchy dispersion + Beer-Lambert colored
// caustic absorption & turbidity attenuation.
// ============================================================================
kernel void causticRefractSplatKernel( constant CausticUniforms& u [[buffer( 0 )]],
									   texture2d<float, access::sample> heightTex [[texture( 0 )]],
									   device atomic_uint* accumXyz [[buffer( 1 )]],
									   device const engine::physics::thermo::LiquidSpeciesGpu* liquidSpecies
									   [[buffer( 2 )]],
									   texture2d<float, access::sample> liquidDepthSpeciesTex [[texture( 1 )]],
									   uint2 gid [[thread_position_in_grid]],
									   uint lane [[thread_index_in_simdgroup]] ) {
	const uint32_t pDim = u.gridDims.y;
	bool photonValid = ( gid.x < pDim && gid.y < pDim );

	const float surfSpan = u.surfaceGeometry.x;
	const float recSpan = u.surfaceGeometry.y;
	const float recZ = u.surfaceGeometry.w;
	const uint32_t recW = u.gridDims.z;
	const uint32_t recH = u.gridDims.w;

	// Photon world position on refractive emitter grid [-surfSpan/2, +surfSpan/2]^2
	const float2 uvP = ( float2( gid ) + 0.5f ) / float( max( pDim, 1u ) );
	const float2 xyCm = ( uvP - 0.5f ) * surfSpan;

	float zSurfCm = u.surfaceGeometry.z;
	float3 N = float3( 0.0f, 0.0f, 1.0f );
	const float3 I = caustic_detail::safeNormalize3( u.lightDirFlux.xyz, float3( 0.0f, 0.0f, -1.0f ) );
	float cosThetaI = 0.0f;
	if ( photonValid ) {
		caustic_detail::sampleRefractiveSurface( xyCm, u, heightTex, zSurfCm, N );
		cosThetaI = dot( -I, N );
		if ( cosThetaI <= 1e-4f ) {
			photonValid = false;
		}
	}

	// Exact energy per photon cell relative to receiver texel area (dimensionless irradiance ratio)
	const float photonArea = ( surfSpan / float( max( pDim, 1u ) ) ) * ( surfSpan / float( max( pDim, 1u ) ) );
	const float receiverTexelArea =
		( recSpan / float( max( recW, 1u ) ) ) * ( recSpan / float( max( recH, 1u ) ) );
	const float fluxPerReceiverArea = u.lightDirFlux.w * ( photonArea / max( receiverTexelArea, 1e-6f ) );

	// 4 Hero wavelengths across [380, 780] nm -> spectral quadrature weight = (400 nm / 4) = 100 nm
	const float heroLam = caustic_detail::heroWavelengthForPhoton( gid, u.opticalMeta.w );
	const float4 lambdas = specHeroWavelengthsNm( heroLam );
	const float dLambda = kSpecLambdaSpanNm * 0.25f;

	const uint32_t mediumId = u.opticalMeta.x & 0xFFu;
	const uint32_t speciesCount = max( u.liquidSpeciesMeta.x, 1u );
	const uint32_t uniformSpeciesId = u.liquidSpeciesMeta.y;
	const bool useFresnel = ( u.opticalMeta.z & kCausticFlagFresnel ) != 0u;
	const bool useDispersion = ( u.opticalMeta.z & kCausticFlagDispersion ) != 0u;
	const bool useLiquidSpecies = ( ( u.opticalMeta.z & kCausticFlagLiquidSpecies ) != 0u ) ||
								  ( mediumId == kOpticalMediumLiquidSpecies );
	const bool useUniformSingleSlab = ( u.opticalMeta.z & kCausticFlagUniformSingleSlab ) != 0u;
	const float fixedScale = max( u.lensAndScaleMeta.z, 1024.0f );

	float nDLine = 1.333f;
	engine::physics::thermo::LiquidSpeciesGpu sp{};
	engine::physics::thermo::SpeciesAgeOptics ageOpt{};
	float slabDepthCm = 0.0f;
	if ( photonValid ) {
		if ( useLiquidSpecies ) {
			uint32_t rawSpIdx = uniformSpeciesId;
			float ageSec = isfinite( u.singleSlabParams.y ) ? max( u.singleSlabParams.y, 0.0f ) : 0.0f;
			if ( useUniformSingleSlab ) {
				slabDepthCm = isfinite( u.singleSlabParams.x ) ? max( u.singleSlabParams.x, 0.0f ) : 0.0f;
			} else {
				constexpr sampler sNear( coord::normalized, address::clamp_to_edge, filter::nearest );
				const float4 liqInfo = liquidDepthSpeciesTex.sample( sNear, uvP );
				if ( liqInfo.a > 0.5f ) {
					const float maxSpF = float( min( speciesCount - 1u, 16777215u ) );
					const float safeSpF =
						isfinite( liqInfo.g ) ? clamp( round( liqInfo.g ), 0.0f, maxSpF ) : 0.0f;
					rawSpIdx = uint32_t( safeSpF );
				}
				slabDepthCm = isfinite( liqInfo.r ) ? max( liqInfo.r, 0.0f ) : 0.0f;
				ageSec = isfinite( liqInfo.b ) ? max( liqInfo.b, 0.0f ) : 0.0f;
			}
			const uint32_t spIdx = min( rawSpIdx, speciesCount - 1u );
			sp = liquidSpecies[spIdx];
			ageOpt = engine::physics::thermo::evalSpeciesAgeOptics( sp, ageSec, 20.0f, 0.55f, 1.0f );
			nDLine = max( ageOpt.effectiveIor, 1.001f );
		} else {
			nDLine = specRefractiveIndex( 587.6f, mediumId );
		}
	}

	// Keep all SIMD lanes converged across the 4 hero-wavelength passes so simdCoalescedSplatXyz
	// deduplicates target receiver pixels cleanly without divergent shuffle/ballot hazards!
	for ( uint32_t k = 0u; k < 4u; ++k ) {
		bool rayValid = photonValid;
		int2 p0 = int2( 0 );
		float2 f = float2( 0.0f );
		float3 xyzContrib = float3( 0.0f );

		if ( rayValid ) {
			const float lam = lambdas[k];
			float nMed = nDLine;
			if ( useLiquidSpecies ) {
				nMed = useDispersion ? engine::color::optics::evalCauchyIor( lam, nDLine, sp.abbeNumber )
									 : nDLine;
			} else {
				nMed = useDispersion ? specRefractiveIndex( lam, mediumId ) : nDLine;
			}
			const float eta = 1.0f / nMed;

			// Exact 3D Snell refraction at air (1.0) -> medium (nMed)
			const float3 T = refract( I, N, eta );
			if ( T.z >= -1e-4f ) {
				rayValid = false; // TIR or upward grazing ray never reaches receiver plane below
			}
			float trans = 0.0f;
			float hitT = 0.0f;
			if ( rayValid ) {
				trans = useFresnel ? ( 1.0f - specDielectricFresnel( cosThetaI, 1.0f, nMed ) ) : 1.0f;
				if ( trans <= 1e-5f ) {
					rayValid = false;
				}
			}
			if ( rayValid ) {
				// Intersect refracted ray with receiver plane z = recZ
				hitT = ( recZ - zSurfCm ) / T.z;
				if ( hitT <= 0.0f ) {
					rayValid = false;
				}
			}
			if ( rayValid && useLiquidSpecies ) {
				// Per-species Beer-Lambert spectral absorption + turbidity scattering extinction.
				const float pathM =
					( slabDepthCm > 1e-4f ) ? ( ( slabDepthCm * 0.01f ) / max( -T.z, 0.15f ) )
											: ( hitT * 0.01f );
				const float sigmaLam =
					specLiquidSpeciesSigmaAtWavelength( lam, ageOpt.sigmaAMPerM, sp.turbidityScatterM );
				trans *= exp( -clamp( sigmaLam * pathM, 0.0f, 80.0f ) );
				if ( trans <= 1e-6f ) {
					rayValid = false;
				}
			}
			if ( rayValid ) {
				const float2 hitXy = xyCm + T.xy * hitT;
				const float2 recUv = ( hitXy / recSpan ) + 0.5f;
				if ( recUv.x < 0.0f || recUv.y < 0.0f || recUv.x >= 1.0f || recUv.y >= 1.0f ) {
					rayValid = false;
				} else {
					// Bilinear footprint splatting preserves 100% of flux with smooth anti-aliased caustic filaments!
					const float2 recPos = recUv * float2( float( recW ), float( recH ) ) - 0.5f;
					p0 = int2( floor( recPos ) );
					f = clamp( recPos - float2( p0 ), float2( 0.0f ), float2( 1.0f ) );

					// Non-negative CIE 1931 XYZ spectral contribution
					xyzContrib = specCie1931NormalizedXyz( lam ) * ( dLambda * fluxPerReceiverArea * trans );
				}
			}
		}

		caustic_detail::simdCoalescedSplatXyz( accumXyz, recW, recH, rayValid, p0 + int2( 0, 0 ),
											   ( 1.0f - f.x ) * ( 1.0f - f.y ), xyzContrib, fixedScale, lane );
		caustic_detail::simdCoalescedSplatXyz( accumXyz, recW, recH, rayValid, p0 + int2( 1, 0 ),
											   f.x * ( 1.0f - f.y ), xyzContrib, fixedScale, lane );
		caustic_detail::simdCoalescedSplatXyz( accumXyz, recW, recH, rayValid, p0 + int2( 0, 1 ),
											   ( 1.0f - f.x ) * f.y, xyzContrib, fixedScale, lane );
		caustic_detail::simdCoalescedSplatXyz( accumXyz, recW, recH, rayValid, p0 + int2( 1, 1 ), f.x * f.y,
											   xyzContrib, fixedScale, lane );
	}
}

// ============================================================================
// Kernel 3: Resolve Fixed-Point CIE XYZ Buffer -> Linear HDR RGBA16F Caustics
// ============================================================================
kernel void causticResolveToHdrKernel( constant CausticUniforms& u [[buffer( 0 )]],
									   device const uint32_t* accumXyz [[buffer( 1 )]],
									   texture2d<half, access::write> outCausticTex [[texture( 0 )]],
									   uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t recW = u.gridDims.z;
	const uint32_t recH = u.gridDims.w;
	if ( gid.x >= recW || gid.y >= recH ) {
		return;
	}
	const uint32_t base = ( gid.y * recW + gid.x ) * 6u;
	const float invScale = 1.0f / max( u.lensAndScaleMeta.z, 1024.0f );
	constexpr float kTwoPow32 = 4294967296.0f;
	const float accX = float( accumXyz[base + 1u] ) * kTwoPow32 + float( accumXyz[base + 0u] );
	const float accY = float( accumXyz[base + 3u] ) * kTwoPow32 + float( accumXyz[base + 2u] );
	const float accZ = float( accumXyz[base + 5u] ) * kTwoPow32 + float( accumXyz[base + 4u] );
	const float3 xyz = float3( accX * invScale, accY * invScale, accZ * invScale );
	const float3 rgb = specXyzToColorSpace( xyz, u.opticalMeta.y );
	// Alpha stores exact photometric luminance Y for flux verification & compositing
	outCausticTex.write( half4( float4( max( rgb, float3( 0.0f ) ), xyz.y ) ), gid );
}

// ============================================================================
// Kernel 4: Batch GPU Physical Thin-Film Airy & Belcour Iridescence Evaluator
// ============================================================================
kernel void evalThinFilmBatchKernel( device const ThinFilmQuery* queries [[buffer( 0 )]],
									 device ThinFilmResult* results [[buffer( 1 )]],
									 constant uint32_t& count [[buffer( 2 )]],
									 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= count ) {
		return;
	}
	const ThinFilmQuery q = queries[gid];
	const float cosTheta1 = q.cosThetaFilmMeta.x;
	const float dNm = q.cosThetaFilmMeta.y;
	const float n1 = q.cosThetaFilmMeta.z;
	const float n2 = q.cosThetaFilmMeta.w;
	const float n3 = q.baseConductor.x;
	const float k3 = q.baseConductor.y;
	const uint32_t colorSpace = uint32_t( q.baseConductor.z + 0.5f );
	const uint32_t mode = uint32_t( q.baseConductor.w + 0.5f );

	const float c1 = clamp( cosTheta1, 1e-4f, 1.0f );
	const float sin2_2 = ( n1 * n1 * ( 1.0f - c1 * c1 ) ) / ( n2 * n2 + 1e-7f );
	const float c2 = sqrt( max( 1.0f - sin2_2, 0.0f ) );
	const float opdNm = 2.0f * n2 * dNm * c2;

	float3 rgb;
	if ( mode == 0u ) {
		rgb = specThinFilmExactSpectralRgb( cosTheta1, dNm, n1, n2, n3, k3, colorSpace );
	} else {
		rgb = specThinFilmBelcourFourierRgb( cosTheta1, dNm, n1, n2, n3, k3, colorSpace );
	}

	ThinFilmResult res;
	res.reflectanceRgbPeak = float4( rgb, opdNm );
	results[gid] = res;
}
