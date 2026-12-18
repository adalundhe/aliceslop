#include <metal_stdlib>
using namespace metal;

#ifndef ORRA_WORLD_TERRAIN_SVT_AND_EROSION_H
#include "TerrainSvtAndErosion.h"
#endif

using namespace engine::world::terrain::volumetric;

// ============================================================================
// 1. SVT Page Table + Slope-Adaptive Triplanar + Stochastic Bombing Batch Kernel
// ============================================================================
kernel void evaluateTerrainSvtTriplanarKernel( const device uint16_t* pageTable [[buffer( 0 )]],
											   constant TerrainSvtParams& params [[buffer( 1 )]],
											   const device TerrainSvtSampleInput* inputs [[buffer( 2 )]],
											   device TerrainSvtSampleOutput* outputs [[buffer( 3 )]],
											   constant uint32_t& sampleCount [[buffer( 4 )]],
											   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= sampleCount )
		return;
	outputs[gid] = evalTerrainSvtTriplanar( inputs[gid], params, pageTable );
}

// ============================================================================
// 2. Coupled Shallow-Water Runoff + Hydraulic & Thermal Talus Erosion Pass 1:
//    Computes strictly mass-conserving 4-pipe water outflows & symmetric thermal
//    talus transfers (coupling in deformed boot prints, ruts, and blast craters!).
//
// stateTex (RGBA32Float):
//   x = bedHeightCm, y = waterDepthCm, z = suspendedSedimentCm, w = deformOffsetCm
// fluxTex (RGBA32Float):
//   (fluxL, fluxR, fluxD, fluxU) in cm/s
// talusTex (RGBA32Float):
//   (talusL, talusR, talusD, talusU) in cm transferred this step
// ============================================================================
kernel void terrainHydroThermalFluxKernel( texture2d<float, access::read> stateIn [[texture( 0 )]],
										   texture2d<float, access::read> fluxIn [[texture( 1 )]],
										   texture2d<float, access::write> stateRainOut [[texture( 2 )]],
										   texture2d<float, access::write> fluxOut [[texture( 3 )]],
										   texture2d<float, access::write> talusOut [[texture( 4 )]],
										   constant HydroThermalParams& params [[buffer( 0 )]],
										   uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= params.width || gid.y >= params.height )
		return;

	float4 st = stateIn.read( gid );
	const float dt = max( 0.0f, params.dtS );
	const float rainAdd = ( ( params.flags & kHydroFlagRain ) != 0u ) ? ( params.rainRateCmPerS * dt ) : 0.0f;
	st.y += rainAdd;
	stateRainOut.write( st, gid );

	const float zC = st.x + st.w; // bedHeightCm + authoritative deformOffsetCm!
	const float hC = zC + st.y;

	const bool hasL = ( gid.x > 0u );
	const bool hasR = ( gid.x + 1u < params.width );
	const bool hasD = ( gid.y > 0u );
	const bool hasU = ( gid.y + 1u < params.height );

	const float4 stL = hasL ? stateIn.read( uint2( gid.x - 1u, gid.y ) ) : st;
	const float4 stR = hasR ? stateIn.read( uint2( gid.x + 1u, gid.y ) ) : st;
	const float4 stD = hasD ? stateIn.read( uint2( gid.x, gid.y - 1u ) ) : st;
	const float4 stU = hasU ? stateIn.read( uint2( gid.x, gid.y + 1u ) ) : st;

	const float zL = stL.x + stL.w;
	const float zR = stR.x + stR.w;
	const float zD = stD.x + stD.w;
	const float zU = stU.x + stU.w;

	const float hL = zL + stL.y + rainAdd;
	const float hR = zR + stR.y + rainAdd;
	const float hD = zD + stD.y + rainAdd;
	const float hU = zU + stU.y + rainAdd;

	// Shallow-water virtual pipe outflow (zero flux across domain boundary for strict closed conservation).
	float4 flux = float4( 0.0f );
	if ( dt > 0.0f && st.y > 1e-7f ) {
		const float4 prevF = fluxIn.read( gid ) * params.pipeDamping;
		const float kAcc = dt * params.pipeFlowAccelCmS2 * params.invCellSizeCm;
		flux.x = hasL ? max( 0.0f, prevF.x + kAcc * ( hC - hL ) ) : 0.0f;
		flux.y = hasR ? max( 0.0f, prevF.y + kAcc * ( hC - hR ) ) : 0.0f;
		flux.z = hasD ? max( 0.0f, prevF.z + kAcc * ( hC - hD ) ) : 0.0f;
		flux.w = hasU ? max( 0.0f, prevF.w + kAcc * ( hC - hU ) ) : 0.0f;

		const float totalOut = ( flux.x + flux.y + flux.z + flux.w ) * dt;
		if ( totalOut > st.y && totalOut > 1e-12f ) {
			flux *= ( st.y / totalOut );
		}
	}
	fluxOut.write( flux, gid );

	// Symmetric thermal talus creep when slope exceeds material angle of repose.
	float4 talus = float4( 0.0f );
	if ( ( params.flags & kHydroFlagThermal ) != 0u && dt > 0.0f ) {
		const float dCrit = params.tanAngleOfRepose * params.cellSizeCm;
		const float exL = hasL ? max( 0.0f, ( zC - zL ) - dCrit ) : 0.0f;
		const float exR = hasR ? max( 0.0f, ( zC - zR ) - dCrit ) : 0.0f;
		const float exD = hasD ? max( 0.0f, ( zC - zD ) - dCrit ) : 0.0f;
		const float exU = hasU ? max( 0.0f, ( zC - zU ) - dCrit ) : 0.0f;
		const float maxEx = max( max( exL, exR ), max( exD, exU ) );
		const float sumEx = exL + exR + exD + exU;
		if ( sumEx > 1e-7f ) {
			// Cap at 0.45 * maxEx so steep slopes relax monotonically without ever oscillating.
			const float moveTotal = min( 0.45f * maxEx, params.talusRelaxRatePerS * dt * maxEx );
			const float invSum = moveTotal / sumEx;
			talus = float4( exL, exR, exD, exU ) * invSum;
		}
	}
	talusOut.write( talus, gid );
}

// ============================================================================
// 3. Coupled Shallow-Water Runoff + Hydraulic & Thermal Talus Erosion Pass 2:
//    Applies exact divergence-conserving water update, conservative sediment
//    advection + hydraulic dissolve/deposit, symmetric thermal talus update,
//    and exports puddleDepthMm / wetness01 / reflectionMask01 for SubstrateMaterial
//    and HybridReflections!
// ============================================================================
kernel void terrainHydroThermalStepKernel( texture2d<float, access::read> stateRainIn [[texture( 0 )]],
										   texture2d<float, access::read> fluxIn [[texture( 1 )]],
										   texture2d<float, access::read> talusIn [[texture( 2 )]],
										   texture2d<float, access::write> stateOut [[texture( 3 )]],
										   texture2d<float, access::write> puddleWetnessOut [[texture( 4 )]],
										   constant HydroThermalParams& params [[buffer( 0 )]],
										   uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= params.width || gid.y >= params.height )
		return;

	const float4 stC = stateRainIn.read( gid );
	const float4 fC = fluxIn.read( gid );
	const float4 tC = talusIn.read( gid );
	const float dt = max( 0.0f, params.dtS );

	const bool hasL = ( gid.x > 0u );
	const bool hasR = ( gid.x + 1u < params.width );
	const bool hasD = ( gid.y > 0u );
	const bool hasU = ( gid.y + 1u < params.height );

	const float4 stL = hasL ? stateRainIn.read( uint2( gid.x - 1u, gid.y ) ) : stC;
	const float4 stR = hasR ? stateRainIn.read( uint2( gid.x + 1u, gid.y ) ) : stC;
	const float4 stD = hasD ? stateRainIn.read( uint2( gid.x, gid.y - 1u ) ) : stC;
	const float4 stU = hasU ? stateRainIn.read( uint2( gid.x, gid.y + 1u ) ) : stC;

	const float inL = hasL ? fluxIn.read( uint2( gid.x - 1u, gid.y ) ).y : 0.0f;
	const float inR = hasR ? fluxIn.read( uint2( gid.x + 1u, gid.y ) ).x : 0.0f;
	const float inD = hasD ? fluxIn.read( uint2( gid.x, gid.y - 1u ) ).w : 0.0f;
	const float inU = hasU ? fluxIn.read( uint2( gid.x, gid.y + 1u ) ).z : 0.0f;

	const float tInL = hasL ? talusIn.read( uint2( gid.x - 1u, gid.y ) ).y : 0.0f;
	const float tInR = hasR ? talusIn.read( uint2( gid.x + 1u, gid.y ) ).x : 0.0f;
	const float tInD = hasD ? talusIn.read( uint2( gid.x, gid.y - 1u ) ).w : 0.0f;
	const float tInU = hasU ? talusIn.read( uint2( gid.x, gid.y + 1u ) ).z : 0.0f;

	// Exact discrete divergence water update: sum(waterNew) == sum(waterRainIn) to FP32 precision!
	const float waterOutRate = fC.x + fC.y + fC.z + fC.w;
	const float waterInRate = inL + inR + inD + inU;
	float waterNew = max( 0.0f, stC.y + dt * ( waterInRate - waterOutRate ) );

	// Exact conservative sediment advection along virtual water pipes.
	const float concC = ( stC.y > 1e-7f ) ? ( stC.z / stC.y ) : 0.0f;
	const float concL = ( stL.y > 1e-7f ) ? ( stL.z / stL.y ) : 0.0f;
	const float concR = ( stR.y > 1e-7f ) ? ( stR.z / stR.y ) : 0.0f;
	const float concD = ( stD.y > 1e-7f ) ? ( stD.z / stD.y ) : 0.0f;
	const float concU = ( stU.y > 1e-7f ) ? ( stU.z / stU.y ) : 0.0f;

	const float sedOut = min( stC.z, dt * waterOutRate * concC );
	const float sedIn = dt * ( inL * concL + inR * concR + inD * concD + inU * concU );
	float sedNew = max( 0.0f, stC.z + sedIn - sedOut );
	float bedNew = stC.x;
	float erosionDelta = 0.0f;

	// Coupled hydraulic dissolution & deposition (strictly zero-sum between bedNew and sedNew!).
	if ( ( params.flags & kHydroFlagHydraulic ) != 0u && dt > 0.0f ) {
		const float avgWater = max( 0.25f, 0.5f * ( stC.y + waterNew ) );
		const float vx = 0.5f * ( ( inL - fC.x ) + ( fC.y - inR ) ) * params.cellSizeCm / avgWater;
		const float vy = 0.5f * ( ( inD - fC.z ) + ( fC.w - inU ) ) * params.cellSizeCm / avgWater;
		const float speed = sqrt( vx * vx + vy * vy );

		const float dzdx = ( ( stR.x + stR.w ) - ( stL.x + stL.w ) ) * ( 0.5f * params.invCellSizeCm );
		const float dzdy = ( ( stU.x + stU.w ) - ( stD.x + stD.w ) ) * ( 0.5f * params.invCellSizeCm );
		const float gradMag = sqrt( dzdx * dzdx + dzdy * dzdy );
		const float sinSlope = max( params.minSlopeSin, gradMag / sqrt( 1.0f + gradMag * gradMag ) );
		const float capacity = params.sedimentCapacityK * sinSlope * speed;

		if ( capacity > sedNew ) {
			const float dissolve =
				min( params.maxDissolveCmPerStep, params.dissolveRatePerS * dt * ( capacity - sedNew ) );
			bedNew -= dissolve;
			sedNew += dissolve;
			erosionDelta = -dissolve;
		} else {
			const float deposit = min( sedNew, params.depositRatePerS * dt * ( sedNew - capacity ) );
			bedNew += deposit;
			sedNew -= deposit;
			erosionDelta = deposit;
		}
	}

	// Symmetric thermal talus mass conservation: sum(tIn) == sum(tOut)!
	const float talusDelta = ( tInL + tInR + tInD + tInU ) - ( tC.x + tC.y + tC.z + tC.w );
	bedNew += talusDelta;

	// Optional surface evaporation.
	if ( params.evaporationRatePerS > 0.0f && dt > 0.0f ) {
		waterNew *= max( 0.0f, 1.0f - params.evaporationRatePerS * dt );
	}

	stateOut.write( float4( bedNew, waterNew, sedNew, stC.w ), gid );

	// Export SubstrateMaterial wetness & HybridReflections puddle depth mask.
	const float puddleDepthMm = waterNew * 10.0f;
	const float wetness01 = clamp( puddleDepthMm / max( 0.05f, params.puddleFullWetMm ), 0.0f, 1.0f );
	const float reflectMask01 =
		svt_detail::svtSmoothstep( params.puddleReflectMinMm, params.puddleReflectFullMm, puddleDepthMm );
	puddleWetnessOut.write( float4( puddleDepthMm, wetness01, reflectMask01, erosionDelta + talusDelta ), gid );
}
