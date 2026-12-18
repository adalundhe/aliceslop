// ============================================================================
// WaveOpticsLensesAndPhotochemicalSensor.metal
// Metal 3.1 Compute Kernels for Cinema Frontier Lane 1:
//   1. opticsTraceSpectralGhosts            (1D) - Abeles thin-film AR & 2-bounce polychromatic ghosts
//   2. opticsEvalSpecialtyCocAndMumps       (1D) - Scheimpflug, Split-Diopter, Macro, Mumps, Petzval, Malus
//   3. sensorApplyRollingShutterAndPhotochem(2D) - Rolling shutter skew, flash banding, halation, grain, print
// ============================================================================

#include <metal_stdlib>
#ifndef ORRA_CINEMA_FRONTIER_WAVE_OPTICS_LENSES_AND_PHOTOCHEMICAL_SENSOR_H
#include "Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.h"
#endif

using namespace metal;
using namespace engine::camera::cinema_frontier;

// ----------------------------------------------------------------------------
// Kernel 1: Wave-Optics 2-Bounce Spectral Ghost & Thin-Film AR Coating Tracer
// ----------------------------------------------------------------------------
kernel void opticsTraceSpectralGhosts( const device LensElementCoatingGpu* elements [[buffer( 0 )]],
									   const device SpectralEmitterGpu* emitters [[buffer( 1 )]],
									   device SpectralGhostSpotGpu* outSpots [[buffer( 2 )]],
									   constant SpectralGhostTraceUniforms& uniforms [[buffer( 3 )]],
									   uint gid [[thread_position_in_grid]] ) {
	const SpectralGhostTraceUniforms lU = uniforms;
	const uint pairCount = ghostPairCountForElements( lU.elementCount );
	if ( pairCount == 0u || lU.emitterCount == 0u ) {
		return;
	}
	const uint candidateTotal = lU.emitterCount * pairCount;
	const uint totalSpots = candidateTotal < lU.maxOutputSpots ? candidateTotal : lU.maxOutputSpots;
	if ( gid >= totalSpots ) {
		return;
	}
	const uint emitterIdx = gid / pairCount;
	const uint pairIdx = gid - emitterIdx * pairCount;
	uint surfI = 1u;
	uint surfJ = 0u;
	decodeGhostBouncePair( pairIdx, surfI, surfJ );
	const SpectralEmitterGpu lEmit = emitters[emitterIdx];
	outSpots[gid] = evalSpectralGhostSpot( elements, lU.elementCount, lEmit, surfI, surfJ, lU );
}

// ----------------------------------------------------------------------------
// Kernel 2: Specialty Cinema Lenses (Scheimpflug, Split-Diopter, Macro, Mumps,
//           Petzval Field Curvature, Swirl, Cat's-Eye, Malus Polarizer & Contamination)
// ----------------------------------------------------------------------------
kernel void opticsEvalSpecialtyCocAndMumps( const device SpecialtyOpticsQueryGpu* queries [[buffer( 0 )]],
											device SpecialtyOpticsSampleGpu* outSamples [[buffer( 1 )]],
											constant SpecialtyLensParamsGpu& params [[buffer( 2 )]],
											constant SpecialtyOpticsDispatchUniforms& dispatch [[buffer( 3 )]],
											uint gid [[thread_position_in_grid]] ) {
	const SpecialtyOpticsDispatchUniforms lD = dispatch;
	if ( gid >= lD.sampleCount ) {
		return;
	}
	const SpecialtyOpticsQueryGpu lQ = queries[gid];
	const SpecialtyLensParamsGpu lP = params;
	outSamples[gid] = evalSpecialtyLensSample( lQ, lP, lD );
}

// ----------------------------------------------------------------------------
// Kernel 3: Physical Rolling/Rotary Shutter Skew, Partial-Frame Flash Banding,
//           Analog Darkroom Photochemistry & Digital Sensor Artifacts
// ----------------------------------------------------------------------------
kernel void sensorApplyRollingShutterAndPhotochem( const device float4* hdrIn [[buffer( 0 )]],
												   device float4* rgbaOut [[buffer( 1 )]],
												   const device RollingShutterFlashGpu* flashes [[buffer( 2 )]],
												   constant DarkroomPhotochemUniforms& uniforms [[buffer( 3 )]],
												   uint2 tid [[thread_position_in_grid]] ) {
	const DarkroomPhotochemUniforms lU = uniforms;
	if ( tid.x >= lU.viewportDims.x || tid.y >= lU.viewportDims.y ) {
		return;
	}
	const uint idx = tid.y * lU.viewportDims.x + tid.x;
	rgbaOut[idx] = evalRollingShutterAndPhotochemPixel( tid.x, tid.y, hdrIn, flashes, lU );
}

// ----------------------------------------------------------------------------
// Kernel 4: Frame-Graph Texture-Bound Wave-Optics Lens & Photochemical Sensor Pass
// Reads linear HDR scene texture directly (zero CPU copy), applies physical
// cos^4 + cat's-eye vignetting, lateral chromatic dispersion, film-base halation,
// exposure/pre-flash, and sensor PRNU/grain, writing linear HDR into opticsOut
// so downstream TAA + ACES grading apply display OETF exactly once!
// ----------------------------------------------------------------------------
kernel void sensorApplyFrameTextureOpticsAndPhotochem( texture2d<float, access::read> hdrIn [[texture( 0 )]],
													   texture2d<float, access::write> opticsOut [[texture( 1 )]],
													   const device RollingShutterFlashGpu* flashes [[buffer( 0 )]],
													   constant DarkroomPhotochemUniforms& uniforms [[buffer( 1 )]],
													   uint2 tid [[thread_position_in_grid]] ) {
	const uint outW = opticsOut.get_width();
	const uint outH = opticsOut.get_height();
	if ( tid.x >= outW || tid.y >= outH ) {
		return;
	}
	const DarkroomPhotochemUniforms lU = uniforms;
	const int2 maxIn = int2( int( max( hdrIn.get_width(), 1u ) ) - 1, int( max( hdrIn.get_height(), 1u ) ) - 1 );
	const float2 dims = float2( float( max( outW, 1u ) ), float( max( outH, 1u ) ) );
	const float2 uv = ( float2( tid ) + 0.5f ) / dims;
	const float2 centered = uv - 0.5f;
	const float r2 = dot( centered, centered );

	// 1. Rolling-shutter scanline offset + mechanical film gate weave.
	const bool doRolling = ( ( lU.flags & kDarkroomFlagRollingShutter ) != 0u ) && ( lU.readoutTimeMs > 0.0f );
	const float tScanSec = doRolling ? evalScanlineTimeSec( tid.y, outH, lU.timeSec, lU.readoutTimeMs ) : lU.timeSec;
	const float dtScanSec = tScanSec - lU.timeSec;
	const float2 weavePx = ( ( lU.flags & kDarkroomFlagGateWeave ) != 0u )
							   ? evalGateWeaveOffsetPx( lU.frameIndex, lU.gateWeaveAmpPx )
							   : float2( 0.0f, 0.0f );
	const float2 basePx = float2( tid ) + float2( -lU.cameraPanVelPxPerSec * dtScanSec,
												  -lU.cameraTiltVelPxPerSec * dtScanSec ) +
						  weavePx;

	// 2. Lateral chromatic dispersion (physically motivated radial Abbe dispersion shift for R/B vs G).
	const float2 dispShift = centered * ( 1.85f * r2 );
	const uint2 pxG = uint2( clamp( int2( round( basePx ) ), int2( 0 ), maxIn ) );
	const uint2 pxR = uint2( clamp( int2( round( basePx + dispShift ) ), int2( 0 ), maxIn ) );
	const uint2 pxB = uint2( clamp( int2( round( basePx - dispShift ) ), int2( 0 ), maxIn ) );
	float3 rgb = float3( max( hdrIn.read( pxR ).x, 0.0f ),
						 max( hdrIn.read( pxG ).y, 0.0f ),
						 max( hdrIn.read( pxB ).z, 0.0f ) );

	// 3. Partial-frame rolling-shutter flash overlap.
	if ( ( lU.flags & kDarkroomFlagFlashBanding ) != 0u && lU.flashCount > 0u ) {
		const float tExpSec = evalShutterExposureSec( lU.frameDurationMs, lU.shutterAngleDeg );
		for ( uint k = 0u; k < lU.flashCount; ++k ) {
			const RollingShutterFlashGpu fl = flashes[k];
			if ( ( fl.flags & kFlashFlagActive ) == 0u || fl.durationSec <= 0.0f ) {
				continue;
			}
			const float ov = evalFlashScanlineOverlap( tScanSec, tExpSec, fl.startTimeSec, fl.durationSec );
			if ( ov > 0.0f ) {
				rgb += fl.flashColorRgb * ( fl.peakRadiance * ov );
			}
		}
	}

	// 4. Multi-layer red-orange film-base halation scatter around bright highlights.
	if ( ( lU.flags & kDarkroomFlagHalation ) != 0u && lU.halationIntensity > 0.0f && lU.halationRadiusPx > 0.0f ) {
		const float remjetAtten =
			wop_detail::wSat( 1.0f - wop_detail::wSat( lU.remjetPresent01 ) * wop_detail::wSat( lU.remjetSuppressionFactor ) );
		if ( remjetAtten > 1e-5f ) {
			const int stepI = max( int( round( lU.halationRadiusPx * 0.5f ) ), 1 );
			float scatterSum = 0.0f;
			float weightSum = 0.0f;
			for ( int dy = -2; dy <= 2; ++dy ) {
				for ( int dx = -2; dx <= 2; ++dx ) {
					const float gw = exp( -0.38f * float( dx * dx + dy * dy ) );
					const uint2 tapPx = uint2( clamp( int2( pxG ) + int2( dx * stepI, dy * stepI ), int2( 0 ), maxIn ) );
					const float3 tap = max( hdrIn.read( tapPx ).xyz, float3( 0.0f ) );
					const float tapLuma = wop_detail::wLumaRec709( tap );
					scatterSum += max( tapLuma - lU.halationThreshold, 0.0f ) * gw;
					weightSum += gw;
				}
			}
			const float halEnergy = ( scatterSum / max( weightSum, 1e-6f ) ) * lU.halationIntensity * remjetAtten;
			rgb += float3( halEnergy * lU.halationRedWeight, halEnergy * lU.halationGreenWeight,
						   halEnergy * ( lU.halationGreenWeight * 0.12f ) );
		}
	}

	// 5. Physical cos^4 + cat's-eye optical vignetting (distinct from neutral fallback) + exposure/pre-flash.
	const float cosTheta = rsqrt( 1.0f + r2 * 0.65f );
	const float cos2 = cosTheta * cosTheta;
	const float opticalVig = cos2 * cos2 * ( 1.0f - 0.18f * clamp( r2 * 2.0f, 0.0f, 1.0f ) );
	rgb *= opticalVig * max( lU.exposureGain, 0.0f );
	if ( ( lU.flags & kDarkroomFlagPreFlash ) != 0u && lU.preFlashLift > 0.0f ) {
		rgb += float3( lU.preFlashLift );
	}

	// 6. Photochemical highlight shoulder compression (linear-HDR preserving; no display OETF double-apply).
	if ( ( lU.flags & kDarkroomFlagFpnPrnu ) != 0u && lU.fpnNoiseStd > 0.0f ) {
		const float3 prnu = wop_detail::staticPrnuNoise3( tid.x, tid.y );
		rgb = max( rgb * ( 1.0f + prnu * lU.fpnNoiseStd ), float3( 0.0f ) );
	}
	const float shoulder = 0.06f;
	rgb = ( rgb * ( 1.0f + shoulder * rgb ) ) / ( 1.0f + 0.12f * rgb );

	opticsOut.write( float4( max( rgb, float3( 0.0f ) ), 1.0f ), tid );
}
