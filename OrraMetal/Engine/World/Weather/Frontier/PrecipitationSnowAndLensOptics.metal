#include <metal_stdlib>
#ifndef ORRA_ENGINE_WORLD_WEATHER_FRONTIER_PRECIPITATION_SNOW_AND_LENS_OPTICS_H
#include "Engine/World/Weather/Frontier/PrecipitationSnowAndLensOptics.h"
#endif

using namespace metal;
using namespace engine::world::weather;

// ----------------------------------------------------------------------------
// Kernel 1: Precipitation Particle Advection, Flutter, Shelter & Hail Bounce
// ----------------------------------------------------------------------------
kernel void precipAdvectParticles( device PrecipParticleGpu* particles [[buffer( 0 )]],
								   const device float* shelterMask [[buffer( 1 )]],
								   const device float* terrainHeight [[buffer( 2 )]],
								   constant PrecipStepUniforms& step [[buffer( 3 )]],
								   constant PrecipPhysicsParamsGpu& phys [[buffer( 4 )]],
								   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= step.particleCount ) {
		return;
	}
	const PrecipStepUniforms lStep = step;
	const PrecipPhysicsParamsGpu lPhys = phys;

	PrecipParticleGpu p = particles[gid];
	const float shelter = sampleSnowGridScalar( p.posX, p.posY, shelterMask, lStep.snowGridDimX,
												lStep.snowGridDimY, lStep.snowOriginX, lStep.snowOriginY,
												lStep.snowCellSizeM, 1.0f );
	const float groundZ = sampleSnowGridScalar( p.posX, p.posY, terrainHeight, lStep.snowGridDimX,
												lStep.snowGridDimY, lStep.snowOriginX, lStep.snowOriginY,
												lStep.snowCellSizeM, lStep.groundHeightZ );
	float hailImpulseNs = 0.0f;
	float rainDepositMl = 0.0f;
	advectPrecipParticle( p, gid, shelter, groundZ, lStep, lPhys, hailImpulseNs, rainDepositMl );
	(void)hailImpulseNs;
	(void)rainDepositMl;
	particles[gid] = p;
}

// ----------------------------------------------------------------------------
// Kernel 2: Snow Accumulation, Wind-Drift Cornices, Glaze Ice & PDD Melt
// ----------------------------------------------------------------------------
kernel void snowAccumulateDriftMelt( const device SnowSurfaceCellGpu* cellsIn [[buffer( 0 )]],
									 device SnowSurfaceCellGpu* cellsOut [[buffer( 1 )]],
									 const device float* shelterMask [[buffer( 2 )]],
									 const device float* terrainHeight [[buffer( 3 )]],
									 device float* runoffLitersPerM2 [[buffer( 4 )]],
									 constant PrecipStepUniforms& step [[buffer( 5 )]],
									 constant PrecipPhysicsParamsGpu& phys [[buffer( 6 )]],
									 uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= step.snowGridDimX || tid.y >= step.snowGridDimY ) {
		return;
	}
	const PrecipStepUniforms lStep = step;
	const PrecipPhysicsParamsGpu lPhys = phys;
	const uint idx = tid.y * lStep.snowGridDimX + tid.x;
	float dRunoff = 0.0f;
	const SnowSurfaceCellGpu updated = stepSnowCellAccumulateDriftMelt(
		tid.x, tid.y, cellsIn, shelterMask, terrainHeight, runoffLitersPerM2[idx], lStep, lPhys, dRunoff );
	cellsOut[idx] = updated;
	if ( dRunoff != 0.0f ) {
		runoffLitersPerM2[idx] = psl_detail::pMax( 0.0f, runoffLitersPerM2[idx] + dRunoff );
	}
}

// ----------------------------------------------------------------------------
// Kernel 3: Mass-Conserving Deformable Snow Stamps (Ping-Pong Single Stamp)
// ----------------------------------------------------------------------------
kernel void snowApplyDeformStamps( const device SnowSurfaceCellGpu* cellsIn [[buffer( 0 )]],
								   device SnowSurfaceCellGpu* cellsOut [[buffer( 1 )]],
								   const device SnowDeformStampGpu* stamps [[buffer( 2 )]],
								   device float* runoffLitersPerM2 [[buffer( 3 )]],
								   constant PrecipStepUniforms& step [[buffer( 4 )]],
								   constant PrecipPhysicsParamsGpu& phys [[buffer( 5 )]],
								   constant uint32_t& stampIdx [[buffer( 6 )]],
								   uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= step.snowGridDimX || tid.y >= step.snowGridDimY || stampIdx >= step.stampCount ) {
		return;
	}
	const PrecipStepUniforms lStep = step;
	const PrecipPhysicsParamsGpu lPhys = phys;
	float dRunoff = 0.0f;
	const SnowSurfaceCellGpu updated =
		applySingleSnowDeformStampToCell( tid.x, tid.y, cellsIn, stamps[stampIdx], lStep, lPhys, dRunoff );
	const uint idx = tid.y * lStep.snowGridDimX + tid.x;
	cellsOut[idx] = updated;
	if ( dRunoff > 0.0f ) {
		runoffLitersPerM2[idx] += dRunoff;
	}
}

// ----------------------------------------------------------------------------
// Kernel 4: Camera-Lens Raindrop Bond Pinning, Sliding, Merging, Frost & Wiper
// ----------------------------------------------------------------------------
kernel void lensAdvectDroplets( const device LensDropletGpu* dropletsIn [[buffer( 0 )]],
								device LensDropletGpu* dropletsOut [[buffer( 1 )]],
								constant PrecipStepUniforms& step [[buffer( 2 )]],
								constant PrecipPhysicsParamsGpu& phys [[buffer( 3 )]],
								uint gid [[thread_position_in_grid]] ) {
	if ( gid >= step.lensDropletCount ) {
		return;
	}
	const PrecipStepUniforms lStep = step;
	const PrecipPhysicsParamsGpu lPhys = phys;
	dropletsOut[gid] = advectAndMergeLensDroplet( gid, dropletsIn, lStep, lPhys );
}

// ----------------------------------------------------------------------------
// Kernel 5: Physical Atmospheric Optics Batch Evaluator (Rainbows & Ice Halos)
// ----------------------------------------------------------------------------
kernel void opticsEvalAtmosphereBatch( const device AtmosphericOpticsQueryGpu* queries [[buffer( 0 )]],
									   device AtmosphericOpticsSampleGpu* outputs [[buffer( 1 )]],
									   constant AtmosphericOpticsUniforms& uniforms [[buffer( 2 )]],
									   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= uniforms.sampleCount ) {
		return;
	}
	const AtmosphericOpticsUniforms lUniforms = uniforms;
	const AtmosphericOpticsQueryGpu q = queries[gid];
	outputs[gid] =
		evalAtmosphericOptics( PslF3{ q.viewDirX, q.viewDirY, q.viewDirZ }, q.skyTransmittance01, lUniforms );
}
