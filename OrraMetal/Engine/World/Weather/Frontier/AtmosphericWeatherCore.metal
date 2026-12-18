#include <metal_stdlib>
#ifndef ORRA_ENGINE_WORLD_WEATHER_FRONTIER_ATMOSPHERIC_WEATHER_CORE_H
#include "Engine/World/Weather/Frontier/AtmosphericWeatherCore.h"
#endif

using namespace metal;
using namespace engine::world::weather;

// ----------------------------------------------------------------------------
// Kernel 1: Update 2D Shelter Terrain Gradients & Valley-Hollow / Ridge Aux
// ----------------------------------------------------------------------------
kernel void weatherUpdateShelterAndMicroclimate( device const float* terrainHeights [[buffer( 0 )]],
												 device ShelterAuxCellGpu* auxOut [[buffer( 1 )]],
												 constant WeatherCoreUniforms& u [[buffer( 2 )]],
												 uint2 tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid.x >= u.shelterDimX || tid.y >= u.shelterDimY ) {
		return;
	}
	const uint idx = shelterGridIndex( tid.x, tid.y, u );
	auxOut[idx] = evalShelterAuxCell( tid.x, tid.y, terrainHeights, u );
}

// ----------------------------------------------------------------------------
// Kernel 2: Evaluate Full 3D Wind, Turbulence, Vortex, Fog & Shelter Volume
// ----------------------------------------------------------------------------
kernel void weatherEval3DWindAndFogGrid( device const ShelterCellGpu* shelterCells [[buffer( 0 )]],
										 device const float* terrainHeights [[buffer( 1 )]],
										 device const ShelterAuxCellGpu* shelterAux [[buffer( 2 )]],
										 device const WindVortexRecord* vortices [[buffer( 3 )]],
										 device const MicroclimateZone* zones [[buffer( 4 )]],
										 device WeatherSample3D* gridOut [[buffer( 5 )]],
										 constant WeatherCoreUniforms& u [[buffer( 6 )]],
										 uint3 tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid.x >= u.grid3dDimX || tid.y >= u.grid3dDimY || tid.z >= u.grid3dDimZ ) {
		return;
	}
	const float fx = ( static_cast<float>( tid.x ) + 0.5f ) / static_cast<float>( u.grid3dDimX );
	const float fy = ( static_cast<float>( tid.y ) + 0.5f ) / static_cast<float>( u.grid3dDimY );
	const float fz = ( static_cast<float>( tid.z ) + 0.5f ) / static_cast<float>( u.grid3dDimZ );
	const float3 worldPosM = float3( u.worldOriginXM + fx * u.worldSpanXM,
									 u.worldOriginYM + fy * u.worldSpanYM,
									 u.worldOriginZM + fz * u.worldSpanZM );

	const uint idx = ( tid.z * u.grid3dDimY + tid.y ) * u.grid3dDimX + tid.x;
	gridOut[idx] =
		evaluateWeatherSample3D( worldPosM, shelterCells, terrainHeights, shelterAux, vortices, zones, u );
}

// ----------------------------------------------------------------------------
// Kernel 3: Batch Evaluate Exact 3D Weather Samples at Arbitrary World Probes
// ----------------------------------------------------------------------------
kernel void weatherBatchSample3D( device const ShelterCellGpu* shelterCells [[buffer( 0 )]],
								  device const float* terrainHeights [[buffer( 1 )]],
								  device const ShelterAuxCellGpu* shelterAux [[buffer( 2 )]],
								  device const WindVortexRecord* vortices [[buffer( 3 )]],
								  device const MicroclimateZone* zones [[buffer( 4 )]],
								  device const WeatherProbeQuery* probes [[buffer( 5 )]],
								  device WeatherSample3D* samplesOut [[buffer( 6 )]],
								  constant WeatherCoreUniforms& u [[buffer( 7 )]],
								  constant uint32_t& probeCount [[buffer( 8 )]],
								  uint tid [[thread_position_in_grid]] ) {
	_Pragma( "clang fp contract(off)" )
	if ( tid >= probeCount ) {
		return;
	}
	const WeatherProbeQuery q = probes[tid];
	const float3 worldPosM = float3( q.worldXM, q.worldYM, q.worldZM );
	samplesOut[tid] =
		evaluateWeatherSample3D( worldPosM, shelterCells, terrainHeights, shelterAux, vortices, zones, u );
}
