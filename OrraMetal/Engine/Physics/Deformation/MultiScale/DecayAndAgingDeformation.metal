#include <metal_stdlib>
using namespace metal;

#ifndef ORRA_PHYSICS_DEFORMATION_DECAY_AND_AGING_H
#include "DecayAndAgingDeformation.h"
#endif

using namespace engine::physics::deformation::multiscale;

// 1. Live GPU Age & Catalyst Progression Kernel (seconds -> centuries, irreversible Avrami).
kernel void decayAdvanceAgeKernel( device SurfaceDecayStampGpu* stamps [[buffer( 0 )]],
								   const device DecayMechanismDescGpu* mechanisms [[buffer( 1 )]],
								   constant DecayAdvanceParams& params [[buffer( 2 )]],
								   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.stampCount ) {
		return;
	}
	SurfaceDecayStampGpu st = stamps[gid];
	const uint32_t mechId = decayStampMechanismId( st );
	if ( mechId >= params.mechanismCount ) {
		return;
	}
	advanceDecayStampInPlace( st, mechanisms[mechId], params.dtSec, params.timeAccelerationScale, params.env );
	stamps[gid] = st;
}

// 2. Arbitrary 3D Mesh Vertex / Surface Probe Batch Decay Evaluation Kernel.
kernel void decayEvaluateMeshVerticesKernel( const device SurfaceDecayStampGpu* stamps [[buffer( 0 )]],
											 const device DecayMechanismDescGpu* mechanisms [[buffer( 1 )]],
											 const device DecayQueryInput* inputs [[buffer( 2 )]],
											 device DecayDeformationEval* outputs [[buffer( 3 )]],
											 constant DecayEvalParams& params [[buffer( 4 )]],
											 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.sampleCount ) {
		return;
	}
	outputs[gid] = evaluateDecayPoint( inputs[gid], stamps, mechanisms, params );
}

// 3. Compact 3-Texture RGBA16F Surface Decay Atlas Bake Kernel (>= 10x leaner than UE 5.9).
//    tex 0 (geomTex):   [displacementMm, crackDepthMm, exposedStratumDepthMm, structuralKtMultiplier]
//    tex 1 (albedoTex): [albedoTintR, albedoTintG, albedoTintB, albedoBlend01]
//    tex 2 (brdfTex):   [roughnessDelta, metallicDelta, thinFilmNm, aoOrPerf]
//                       where aoOrPerf < 0 encodes -perforationCutout01, >= 0 encodes cavityAoFactor.
//    NOTE: When sampling `brdfTex` with bilinear filtering, ALWAYS use `decaySampleBrdfAtlasBilinear`
//    (decode-before-filter) or bake separated channels via `decayBakeSurfaceAtlasSeparatedKernel` below
//    so hardware linear filtering NEVER cancels +ao and -perf through 0 = pitch-black opaque!
inline DecayDeformationEval decayEvalAtlasTexel( const device SurfaceDecayStampGpu* stamps,
												 const device DecayMechanismDescGpu* mechanisms,
												 constant DecayAtlasBakeParams& params, uint2 gid ) {
	const float u = decay_detail::dDiv( float( gid.x ) + 0.5f, float( params.width ) );
	const float v = decay_detail::dDiv( float( gid.y ) + 0.5f, float( params.height ) );

	const float3 axisU = decay_detail::dNormalize3( float3( params.axisUX, params.axisUY, params.axisUZ ) );
	const float3 axisV = decay_detail::dNormalize3( float3( params.axisVX, params.axisVY, params.axisVZ ) );
	const float3 surfN = decay_detail::dNormalize3( decay_detail::dCross3( axisU, axisV ) );
	const float offsetU = ( u - 0.5f ) * params.spanUM;
	const float offsetV = ( v - 0.5f ) * params.spanVM;
	const float3 pos = float3(
		decay_detail::dFma( axisV.x, offsetV, decay_detail::dFma( axisU.x, offsetU, params.originX ) ),
		decay_detail::dFma( axisV.y, offsetV, decay_detail::dFma( axisU.y, offsetU, params.originY ) ),
		decay_detail::dFma( axisV.z, offsetV, decay_detail::dFma( axisU.z, offsetU, params.originZ ) ) );

	DecayQueryInput q{};
	q.posX = pos.x;
	q.posY = pos.y;
	q.posZ = pos.z;
	q.baseStratumDepthMm = params.baseStratumDepthMm;
	q.normalX = surfN.x;
	q.normalY = surfN.y;
	q.normalZ = surfN.z;
	q.spatialScale = 1.0f;

	DecayEvalParams ep{};
	ep.sampleCount = params.width * params.height;
	ep.stampCount = params.stampCount;
	ep.mechanismCount = params.mechanismCount;
	ep.featureFlags = params.featureFlags;
	ep.maxDisplacementMm = params.maxDisplacementMm;
	ep.maxStructuralKtCap = params.maxStructuralKtCap;
	ep.liveThermalNorm01 = -1.0f;
	ep.liveMoisture01 = params.liveMoistureOrNeg;

	return evaluateDecayPoint( q, stamps, mechanisms, ep );
}

kernel void decayBakeSurfaceAtlasKernel( const device SurfaceDecayStampGpu* stamps [[buffer( 0 )]],
										 const device DecayMechanismDescGpu* mechanisms [[buffer( 1 )]],
										 constant DecayAtlasBakeParams& params [[buffer( 2 )]],
										 texture2d<float, access::write> geomTex [[texture( 0 )]],
										 texture2d<float, access::write> albedoTex [[texture( 1 )]],
										 texture2d<float, access::write> brdfTex [[texture( 2 )]],
										 uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= params.width || gid.y >= params.height ) {
		return;
	}
	const DecayDeformationEval ev = decayEvalAtlasTexel( stamps, mechanisms, params, gid );
	const float perf = decayEvalPerforationCutout( ev );
	const float ao = decayEvalCavityAo( ev );
	const float aoOrPerf = ( perf > 0.01f ) ? -perf : ao;

	geomTex.write(
		float4( ev.displacementMm, ev.crackDepthMm, ev.exposedStratumDepthMm, ev.structuralKtMultiplier ),
		gid );
	albedoTex.write( float4( ev.albedoTintR, ev.albedoTintG, ev.albedoTintB, ev.albedoBlend01 ), gid );
	brdfTex.write( float4( ev.roughnessDelta, ev.metallicDelta, ev.thinFilmNm, aoOrPerf ), gid );
}

// 4. Hardware-Linear-Filter-Safe Separated Atlas Bake Kernel (zero sign-packing black halos!):
//    tex 0 (geomTex):     [displacementMm, crackDepthMm, exposedStratumDepthMm, structuralKtMultiplier]
//    tex 1 (albedoTex):   [albedoTintR, albedoTintG, albedoTintB, albedoBlend01]
//    tex 2 (brdfTex):     [roughnessDelta, metallicDelta, thinFilmNm, cavityAo (pure positive [0.05..1])]
//    tex 3 (perfMaskTex): [perforationMask01 (pure positive [0..1])] — R8Unorm (1 B/texel).
kernel void decayBakeSurfaceAtlasSeparatedKernel( const device SurfaceDecayStampGpu* stamps [[buffer( 0 )]],
												  const device DecayMechanismDescGpu* mechanisms
												  [[buffer( 1 )]],
												  constant DecayAtlasBakeParams& params [[buffer( 2 )]],
												  texture2d<float, access::write> geomTex [[texture( 0 )]],
												  texture2d<float, access::write> albedoTex [[texture( 1 )]],
												  texture2d<float, access::write> brdfTex [[texture( 2 )]],
												  texture2d<float, access::write> perfMaskTex [[texture( 3 )]],
												  uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= params.width || gid.y >= params.height ) {
		return;
	}
	const DecayDeformationEval ev = decayEvalAtlasTexel( stamps, mechanisms, params, gid );
	const float perf = decayEvalPerforationCutout( ev );
	const float ao = decayEvalCavityAo( ev );

	geomTex.write(
		float4( ev.displacementMm, ev.crackDepthMm, ev.exposedStratumDepthMm, ev.structuralKtMultiplier ),
		gid );
	albedoTex.write( float4( ev.albedoTintR, ev.albedoTintG, ev.albedoTintB, ev.albedoBlend01 ), gid );
	brdfTex.write( float4( ev.roughnessDelta, ev.metallicDelta, ev.thinFilmNm, ao ), gid );
	perfMaskTex.write( float4( perf, 0.0f, 0.0f, 1.0f ), gid );
}
