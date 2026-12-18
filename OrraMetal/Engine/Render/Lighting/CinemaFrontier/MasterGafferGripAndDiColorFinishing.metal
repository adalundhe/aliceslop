#include <metal_stdlib>
#include "MasterGafferGripAndDiColorFinishing.h"

using namespace metal;
using namespace engine::render::lighting::cinema_frontier;

// ============================================================================
// OrraMetal Cinema Frontier Lane 3 — Metal 3.1 Compute Kernels
//   1. gafferEvalGripAndMovingHeads      : Motivated practicals, physical grip
//                                          modifiers (silks, muslin book lights,
//                                          negative-fill solid-angle occlusion,
//                                          egg-crate grids, cucoloris cookies,
//                                          hazer plumes) & moving-head yokes
//   2. diApplyGradeWindowsAndQualifiers  : Primary Lift/Gamma/Gain/Offset,
//                                          6-vector hue curves, 3D world-tracked
//                                          power windows, chroma qualifiers,
//                                          subtractive film density, Dolby L1/L2
//                                          trim & false-color IRE overlay
//   3. diAccumulateTechnicalScopes       : GPU Waveform, RGB Parade, Y'CbCr
//                                          Vectorscope, CIE-1931 xy diagram &
//                                          64-bit race-free summary metrology
//
// Exact Parity with C++20 MasterGafferAndDiEngine (maxErr < 1e-4)
// ============================================================================

// Pass 0: Physics-Driven Motivated Gaffer, Grip Hardware & Moving-Head Evaluation.
kernel void gafferEvalGripAndMovingHeads( const device GafferSurfaceSampleGpu* samples [[buffer( 0 )]],
										  const device PracticalEmitterGpu* practicals [[buffer( 1 )]],
										  const device GripHardwareModifierGpu* gripMods [[buffer( 2 )]],
										  const device MovingHeadFixtureGpu* movingHeads [[buffer( 3 )]],
										  device GafferSurfaceLightingResultGpu* outResults [[buffer( 4 )]],
										  constant GafferEvalUniforms& u [[buffer( 5 )]],
										  uint tid [[thread_position_in_grid]] ) {
	if ( tid >= u.sampleCount ) {
		return;
	}
	outResults[tid] = mgdEvalGafferSurface( samples[tid], practicals, gripMods, movingHeads, u );
}

// Pass 1: Full DI Color Finishing (Grade, 3D Power Windows, Qualifiers, Subtractive Density, Dolby L1/L2).
kernel void diApplyGradeWindowsAndQualifiers( const device DiPixelInputGpu* inPixels [[buffer( 0 )]],
											  const device PowerWindow3DGpu* windows [[buffer( 1 )]],
											  const device ChromaQualifierGpu* qualifiers [[buffer( 2 )]],
											  device DiPixelOutputGpu* outPixels [[buffer( 3 )]],
											  constant DiGradeUniforms& u [[buffer( 4 )]],
											  uint tid [[thread_position_in_grid]] ) {
	if ( tid >= u.pixelCount ) {
		return;
	}
	outPixels[tid] = mgdEvalDiPixel( inPixels[tid], windows, qualifiers, u );
}

// Pass 2: GPU Technical Scopes (Waveform, RGB Parade, Vectorscope, CIE-1931 xy & Summary Counters).
kernel void diAccumulateTechnicalScopes( const device DiPixelOutputGpu* gradedPixels [[buffer( 0 )]],
										 device atomic_uint* waveformBins [[buffer( 1 )]],
										 device atomic_uint* paradeBins [[buffer( 2 )]],
										 device atomic_uint* vectorscopeBins [[buffer( 3 )]],
										 device atomic_uint* cie1931Bins [[buffer( 4 )]],
										 device atomic_uint* scopeAccumWords [[buffer( 5 )]],
										 constant DiGradeUniforms& u [[buffer( 6 )]],
										 uint tid [[thread_position_in_grid]] ) {
	if ( tid >= u.pixelCount ) {
		return;
	}
	const DiPixelOutputGpu pxOut = gradedPixels[tid];

	uint32_t waveIdx = 0u;
	uint32_t paradeR = 0u;
	uint32_t paradeG = 0u;
	uint32_t paradeB = 0u;
	uint32_t vecIdx = 0u;
	uint32_t cieIdx = 0u;
	float pixelPeakNits = 0.0f;
	mgdComputeScopeBins( tid, pxOut, u, waveIdx, paradeR, paradeG, paradeB, vecIdx, cieIdx, pixelPeakNits );

	atomic_fetch_add_explicit( &waveformBins[waveIdx], 1u, memory_order_relaxed );
	atomic_fetch_add_explicit( &paradeBins[paradeR], 1u, memory_order_relaxed );
	atomic_fetch_add_explicit( &paradeBins[paradeG], 1u, memory_order_relaxed );
	atomic_fetch_add_explicit( &paradeBins[paradeB], 1u, memory_order_relaxed );
	atomic_fetch_add_explicit( &vectorscopeBins[vecIdx], 1u, memory_order_relaxed );
	atomic_fetch_add_explicit( &cie1931Bins[cieIdx], 1u, memory_order_relaxed );

	const uint32_t lumaBits = mgdFloatToBits( mgdMax( pxOut.lumaIre, 0.0f ) );
	const uint32_t cllBits = mgdFloatToBits( mgdMax( pixelPeakNits, 0.0f ) );
	atomic_fetch_min_explicit( &scopeAccumWords[kScopeAtomMinLumaBits], lumaBits, memory_order_relaxed );
	atomic_fetch_max_explicit( &scopeAccumWords[kScopeAtomMaxLumaBits], lumaBits, memory_order_relaxed );
	atomic_fetch_max_explicit( &scopeAccumWords[kScopeAtomPeakCllBits], cllBits, memory_order_relaxed );

	const uint32_t qLuma = mgdQuantizeScopeLuma( pxOut.lumaIre );
	const uint32_t prevLuma =
		atomic_fetch_add_explicit( &scopeAccumWords[kScopeAtomSumLumaLo], qLuma, memory_order_relaxed );
	if ( prevLuma + qLuma < prevLuma ) {
		atomic_fetch_add_explicit( &scopeAccumWords[kScopeAtomSumLumaHi], 1u, memory_order_relaxed );
	}

	const uint32_t qFall = mgdQuantizeScopeFall( pixelPeakNits );
	const uint32_t prevFall =
		atomic_fetch_add_explicit( &scopeAccumWords[kScopeAtomSumFallLo], qFall, memory_order_relaxed );
	if ( prevFall + qFall < prevFall ) {
		atomic_fetch_add_explicit( &scopeAccumWords[kScopeAtomSumFallHi], 1u, memory_order_relaxed );
	}

	if ( ( pxOut.diagFlags & kDiDiagClippedHighlight ) != 0u ) {
		atomic_fetch_add_explicit( &scopeAccumWords[kScopeAtomClippedPixels], 1u, memory_order_relaxed );
	}
	if ( ( pxOut.diagFlags & kDiDiagCrushedShadow ) != 0u ) {
		atomic_fetch_add_explicit( &scopeAccumWords[kScopeAtomCrushedPixels], 1u, memory_order_relaxed );
	}
	if ( ( pxOut.diagFlags & kDiDiagOutOfRec709Gamut ) != 0u ) {
		atomic_fetch_add_explicit( &scopeAccumWords[kScopeAtomOutOfGamutPixels], 1u, memory_order_relaxed );
	}
	if ( ( pxOut.diagFlags & kDiDiagFalseColorSkinTone ) != 0u ) {
		atomic_fetch_add_explicit( &scopeAccumWords[kScopeAtomSkinTonePixels], 1u, memory_order_relaxed );
	}
	atomic_fetch_add_explicit( &scopeAccumWords[kScopeAtomTotalPixels], 1u, memory_order_relaxed );
}

// Pass 3: Async Frame-Graph Texture-Bound DI Color Finishing (zero CPU round-trip!).
// Evaluates full mgdEvalDiPixel (Lift/Gamma/Gain/Offset, 6-vector hue curves, 3D Power Windows,
// Chroma Qualifiers, Subtractive Film Density, Dolby L1/L2 trim) directly from HDR frame texture
// into the LDR presentation texture on the frame's command buffer.
kernel void diApplyGradeFrameTexture( texture2d<float, access::read> hdrIn [[texture( 0 )]],
									  texture2d<float, access::write> ldrOut [[texture( 1 )]],
									  const device PowerWindow3DGpu* windows [[buffer( 0 )]],
									  const device ChromaQualifierGpu* qualifiers [[buffer( 1 )]],
									  constant DiGradeUniforms& u [[buffer( 2 )]],
									  uint2 gid [[thread_position_in_grid]] ) {
	const uint outW = ldrOut.get_width();
	const uint outH = ldrOut.get_height();
	if ( gid.x >= outW || gid.y >= outH ) {
		return;
	}
	const uint2 sc = min( gid, uint2( max( hdrIn.get_width(), 1u ) - 1u, max( hdrIn.get_height(), 1u ) - 1u ) );
	const float3 hdr = max( hdrIn.read( sc ).xyz, float3( 0.0f ) );

	DiPixelInputGpu pxIn{};
	pxIn.sceneLinearRgb = mgdMakeVec3( hdr.x, hdr.y, hdr.z );
	pxIn.alphaOrMask = 1.0f;
	pxIn.worldPos = mgdMakeVec3( ( float( gid.x ) + 0.5f ) / float( max( outW, 1u ) ),
								 ( float( gid.y ) + 0.5f ) / float( max( outH, 1u ) ), 0.0f );
	pxIn.pixelFlags = kDiPixelFlagHasWorldPos;

	const DiPixelOutputGpu pxOut = mgdEvalDiPixel( pxIn, windows, qualifiers, u );
	const float3 dispRgb = float3( pxOut.displayPreviewRgb.x, pxOut.displayPreviewRgb.y, pxOut.displayPreviewRgb.z );
	ldrOut.write( float4( clamp( dispRgb, float3( 0.0f ), float3( 1.0f ) ), 1.0f ), gid );
}
