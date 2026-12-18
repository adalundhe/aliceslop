#include <metal_stdlib>
#ifndef ORRA_ENGINE_WORLD_FOLIAGE_FOLIAGE_AND_VEGETATION_ENGINE_H_INCLUDED
#include "FoliageAndVegetationEngine.h"
#endif

using namespace metal;
using namespace engine::world::foliage;
using namespace engine::world::foliage::fv_detail;

// ============================================================================
// OrraMetal Cutting-Edge Pillar 2 — Interactive GPU Foliage & Vegetation Engine
// Metal 3.1 Compute Kernels (Exact Parity with C++20 Host Evaluation)
// ============================================================================

// Pass 0: Tiled 16x16 Threadgroup-SRAM Trample, Elastic Spring-Back, Blast Flattening & Rothermel Fire Step.
//   - Collaboratively caches an 18x18 fire halo (temperatureK + burnIntensity01) in TG SRAM (~2.6 KiB)
//     so the 9-tap Rothermel fire stencil eliminates redundant global memory fetches.
//   - Collaboratively filters overlapping stampers once per 256 threads into TG SRAM (up to 128 stampers,
//     ~4.1 KiB) in exact ascending stamper index order, with a zero-drop global fallback if >128 overlap.
//   - Total TG SRAM usage: ~6.8 KiB (< 32 KiB) for high Apple Silicon occupancy.
static constant constexpr uint kFoliageTileDim = 16u;
static constant constexpr uint kFoliageHaloDim = 18u;
static constant constexpr uint kFoliageHaloCells = kFoliageHaloDim * kFoliageHaloDim;
static constant constexpr uint kFoliageTileMaxStampers = 128u;
static constant constexpr uint kFoliageSimdgroupsPerTile = 8u;

kernel void foliageStepTrampleAndFire( const device TrampleCellGpu* inCells [[buffer( 0 )]],
									   const device FoliageFireEnvCellGpu* inFireEnv [[buffer( 1 )]],
									   device TrampleCellGpu* outCells [[buffer( 2 )]],
									   device FoliageFireEnvCellGpu* outFireEnv [[buffer( 3 )]],
									   const device TrampleStamperGpu* stampers [[buffer( 4 )]],
									   constant FoliageUniforms& u [[buffer( 5 )]],
									   constant FoliagePhysicsParams& p [[buffer( 6 )]],
									   uint2 tid [[thread_position_in_grid]],
									   uint2 tgid [[threadgroup_position_in_grid]],
									   uint2 ltid [[thread_position_in_threadgroup]],
									   uint lid [[thread_index_in_threadgroup]],
									   uint simdIdx [[simdgroup_index_in_threadgroup]],
									   uint simdLane [[thread_index_in_simdgroup]],
									   uint simdSize [[threads_per_simdgroup]] ) {
	const uint32_t dim = u.gridDim;
	const bool inBounds = ( tid.x < dim && tid.y < dim );

	// Uniform early exit (constant uniform fields only — never diverges across barriers).
	if ( ( u.flags & kFoliageUniformFlagEnabled ) == 0u || u.dt <= 0.0f || dim == 0u ) {
		if ( inBounds ) {
			const uint32_t idx = fvGridIndex( tid.x, tid.y, dim );
			outCells[idx] = inCells[idx];
			outFireEnv[idx] = inFireEnv[idx];
		}
		return;
	}

	threadgroup float tileFireTemp[kFoliageHaloCells];
	threadgroup float tileFireBurn[kFoliageHaloCells];
	threadgroup TrampleStamperGpu tileStampers[kFoliageTileMaxStampers];
	threadgroup uint tileSgTotals[kFoliageSimdgroupsPerTile];
	threadgroup uint tileSgOffsets[kFoliageSimdgroupsPerTile];
	threadgroup uint tileStamperCount;
	threadgroup uint tileStamperOverflow;

	const bool enableTrample = ( u.flags & kFoliageUniformFlagEnableTrample ) != 0u;
	const bool enableFire = ( u.flags & kFoliageUniformFlagEnableFire ) != 0u;
	const float cellSizeM = fvMax( u.gridSpanM / static_cast<float>( dim ), 1.0e-3f );
	const int32_t tileOriginX = static_cast<int32_t>( tgid.x * kFoliageTileDim );
	const int32_t tileOriginY = static_cast<int32_t>( tgid.y * kFoliageTileDim );
	const int32_t idim = static_cast<int32_t>( dim );

	if ( lid == 0u ) {
		tileStamperCount = 0u;
		tileStamperOverflow = ( simdSize == 32u ) ? 0u : 1u;
	}

	// Stage 1: Collaboratively load 18x18 fire stencil halo into TG SRAM.
	if ( enableFire ) {
		for ( uint h = lid; h < kFoliageHaloCells; h += 256u ) {
			const uint hx = h % kFoliageHaloDim;
			const uint hy = h / kFoliageHaloDim;
			const int32_t gx = tileOriginX + static_cast<int32_t>( hx ) - 1;
			const int32_t gy = tileOriginY + static_cast<int32_t>( hy ) - 1;
			if ( gx >= 0 && gx < idim && gy >= 0 && gy < idim ) {
				const uint32_t nbIdx = fvGridIndex( static_cast<uint32_t>( gx ), static_cast<uint32_t>( gy ), dim );
				tileFireTemp[h] = inCells[nbIdx].temperatureK;
				tileFireBurn[h] = inFireEnv[nbIdx].burnIntensity01;
			} else {
				tileFireTemp[h] = -1.0e30f;
				tileFireBurn[h] = 0.0f;
			}
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Stage 2: Collaboratively filter overlapping stampers into TG SRAM in exact ascending order.
	if ( ( enableTrample || enableFire ) && u.stamperCount > 0u ) {
		const uint tileMinCellX = metal::min( tgid.x * kFoliageTileDim, dim - 1u );
		const uint tileMinCellY = metal::min( tgid.y * kFoliageTileDim, dim - 1u );
		const uint tileMaxCellX = metal::min( tgid.x * kFoliageTileDim + ( kFoliageTileDim - 1u ), dim - 1u );
		const uint tileMaxCellY = metal::min( tgid.y * kFoliageTileDim + ( kFoliageTileDim - 1u ), dim - 1u );
		const float tileMinWX = u.gridOriginX + ( static_cast<float>( tileMinCellX ) + 0.5f ) * cellSizeM;
		const float tileMinWY = u.gridOriginY + ( static_cast<float>( tileMinCellY ) + 0.5f ) * cellSizeM;
		const float tileMaxWX = u.gridOriginX + ( static_cast<float>( tileMaxCellX ) + 0.5f ) * cellSizeM;
		const float tileMaxWY = u.gridOriginY + ( static_cast<float>( tileMaxCellY ) + 0.5f ) * cellSizeM;

		for ( uint base = 0u; base < u.stamperCount; base += 256u ) {
			if ( tileStamperOverflow != 0u ) {
				break;
			}
			const uint linearSimdId = simdIdx * 32u + simdLane;
			const uint sIdx = base + linearSimdId;
			bool hit = false;
			TrampleStamperGpu st;
			st.worldX = 0.0f;
			st.worldY = 0.0f;
			st.worldZ = 0.0f;
			st.radiusM = 0.0f;
			st.velXYPack = 0u;
			st.crushAndFlagsPack = 0u;
			st.blastImpulse = 0.0f;
			st.heatK = 0.0f;
			if ( sIdx < u.stamperCount ) {
				st = stampers[sIdx];
				const uint32_t sFlags = stamperFlags( st );
				if ( ( sFlags & kStamperFlagActive ) != 0u && st.radiusM > kFoliageEpsilon ) {
					const float cxClamped = fvClamp( st.worldX, tileMinWX, tileMaxWX );
					const float cyClamped = fvClamp( st.worldY, tileMinWY, tileMaxWY );
					const float ddx = cxClamped - st.worldX;
					const float ddy = cyClamped - st.worldY;
					const float radSq = st.radiusM * st.radiusM;
					hit = ( ddx * ddx + ddy * ddy ) <= ( radSq * 1.0001f + 1.0e-6f );
				}
			}

			const uint flag = hit ? 1u : 0u;
			const uint laneOff = simd_prefix_exclusive_sum( flag );
			const uint sgTotal = simd_sum( flag );
			if ( simdLane == 0u ) {
				tileSgTotals[simdIdx] = sgTotal;
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );

			if ( lid == 0u ) {
				uint running = tileStamperCount;
				for ( uint g = 0u; g < kFoliageSimdgroupsPerTile; ++g ) {
					tileSgOffsets[g] = running;
					running += tileSgTotals[g];
				}
				if ( running > kFoliageTileMaxStampers ) {
					tileStamperOverflow = 1u;
				}
				tileStamperCount = running;
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );

			if ( tileStamperOverflow == 0u && hit ) {
				const uint dst = tileSgOffsets[simdIdx] + laneOff;
				tileStampers[dst] = st;
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	}

	// Safe to exit out-of-bounds threads now that all threadgroup barriers are complete.
	if ( !inBounds ) {
		return;
	}

	const uint32_t idx = fvGridIndex( tid.x, tid.y, dim );
	const TrampleCellGpu prev = inCells[idx];
	const FoliageFireEnvCellGpu prevEnv = inFireEnv[idx];

	const float dt = fvClamp( u.dt, 0.0f, kFoliageMaxSubstepSec );
	const float wx = u.gridOriginX + ( static_cast<float>( tid.x ) + 0.5f ) * cellSizeM;
	const float wy = u.gridOriginY + ( static_cast<float>( tid.y ) + 0.5f ) * cellSizeM;

	float dirX = prev.bendDirX;
	float dirY = prev.bendDirY;
	float crushPerm = fvSaturate( prev.crushPermanent01 );
	float bendMag = fvClamp( prev.bendMagnitude01, crushPerm, 1.0f );
	float springVel = fvFiniteOr( prev.springVelocity, 0.0f );
	float scorch = fvSaturate( prev.scorchChar01 );
	float tempK = fvMax( fvFiniteOr( prev.temperatureK, u.ambientTempK ), 1.0f );
	float snowDepth = fvMax( fvFiniteOr( prev.snowDepthM, 0.0f ), 0.0f );

	float moisture = fvSaturate( fvFiniteOr( prevEnv.moisture01, u.ambientMoisture01 ) );
	float fuelRem = fvSaturate( fvFiniteOr( prevEnv.fuelRemaining01, 1.0f ) );
	float burnInt = fvSaturate( fvFiniteOr( prevEnv.burnIntensity01, 0.0f ) );
	const uint32_t cellFlags = prevEnv.cellFlags | kFireCellFlagActive;

	// (a) Elastic Damped Spring-Back toward permanent crush floor.
	if ( enableTrample ) {
		const float elasticDisp = fvMax( 0.0f, bendMag - crushPerm );
		const float accel = -u.trampleSpringK * elasticDisp - u.trampleSpringDamp * springVel;
		springVel = fvClamp( springVel + accel * dt, -20.0f, 20.0f );
		float nextElastic = elasticDisp + springVel * dt;
		if ( nextElastic <= 0.0f ) {
			nextElastic = 0.0f;
			springVel = 0.0f;
		}
		bendMag = fvClamp( crushPerm + nextElastic, crushPerm, 1.0f );
	}

	// (b) Apply tile-filtered stampers from TG SRAM (or exact global fallback if >128 overlapped this tile).
	if ( ( enableTrample || enableFire ) && u.stamperCount > 0u ) {
		if ( tileStamperOverflow == 0u ) {
			const uint localCount = tileStamperCount;
			for ( uint s = 0u; s < localCount; ++s ) {
				applyTrampleStamperToCell( tileStampers[s], wx, wy, enableTrample, enableFire, u, p, dirX, dirY,
										   bendMag, crushPerm, springVel, snowDepth, tempK );
			}
		} else {
			for ( uint32_t s = 0u; s < u.stamperCount; ++s ) {
				applyTrampleStamperToCell( stampers[s], wx, wy, enableTrample, enableFire, u, p, dirX, dirY,
										   bendMag, crushPerm, springVel, snowDepth, tempK );
			}
		}
	}

	// (c) Wind-Advected Rothermel Fire Propagation from 18x18 TG SRAM Halo.
	float neighborHeatGainK = 0.0f;
	float effMoisture = moisture;
	float etaM = 0.0f;
	float effIgnitionTempK = u.fireIgnitionTempK;
	if ( enableFire ) {
		if ( u.rainRateMmHr > 0.0f ) {
			moisture = fvSaturate( moisture + u.rainRateMmHr * p.fireRainQuenchScale * dt );
		}
		effMoisture = fvSaturate( moisture + fvMin( snowDepth * 2.5f, 0.80f ) );
		etaM = evalRothermelMoistureDamping( effMoisture, p.fireMoistureExtinction );
		effIgnitionTempK = u.fireIgnitionTempK + effMoisture * 260.0f;

		const int32_t icx = static_cast<int32_t>( tid.x );
		const int32_t icy = static_cast<int32_t>( tid.y );
		const int32_t lcx = static_cast<int32_t>( ltid.x ) + 1;
		const int32_t lcy = static_cast<int32_t>( ltid.y ) + 1;

		for ( int32_t oy = -1; oy <= 1; ++oy ) {
			const int32_t ny = icy + oy;
			if ( ny < 0 || ny >= idim ) {
				continue;
			}
			const uint hy = static_cast<uint>( lcy + oy );
			for ( int32_t ox = -1; ox <= 1; ++ox ) {
				if ( ox == 0 && oy == 0 ) {
					continue;
				}
				const int32_t nx = icx + ox;
				if ( nx < 0 || nx >= idim ) {
					continue;
				}
				const uint hx = static_cast<uint>( lcx + ox );
				const uint hNb = hy * kFoliageHaloDim + hx;
				neighborHeatGainK += evalRothermelNeighborHeat( ox, oy, tileFireTemp[hNb], tileFireBurn[hNb],
																tempK, cellSizeM, etaM, dt, u, p );
			}
		}
	}

	TrampleCellGpu nextCell;
	FoliageFireEnvCellGpu nextEnv;
	finalizeTrampleAndFireCell( dt, enableTrample, enableFire, neighborHeatGainK, etaM, effMoisture,
								effIgnitionTempK, u, p, dirX, dirY, bendMag, crushPerm, springVel, scorch, tempK,
								snowDepth, moisture, fuelRem, burnInt, cellFlags, nextCell, nextEnv );
	outCells[idx] = nextCell;
	outFireEnv[idx] = nextEnv;
}

// Pass 1: 4-Level Hierarchical Pivot-Painter Wind, Snow-Load Droop, Vortex Pull & Bilinear Trample.
kernel void foliageEvalPivotPainterVertices( const device PivotVertexInputGpu* inVertices [[buffer( 0 )]],
											 const device PivotHierarchyNodeGpu* pivotNodes [[buffer( 1 )]],
											 const device FoliageInstanceGpu* instances [[buffer( 2 )]],
											 device PivotVertexOutputGpu* outVertices [[buffer( 3 )]],
											 constant FoliageUniforms& u [[buffer( 4 )]],
											 constant FoliagePhysicsParams& p [[buffer( 5 )]],
											 const device TrampleCellGpu* trampleCells [[buffer( 6 )]],
											 uint tid [[thread_position_in_grid]] ) {
	if ( tid >= u.vertexCount ) {
		return;
	}
	outVertices[tid] = evalPivotPainterVertex( inVertices[tid], pivotNodes, instances, u, p, trampleCells );
}

// Pass 2: Octahedral Impostor Mapping, Smooth LOD Crossfade & Botanical Backlit SSS.
kernel void foliageEvalImpostorAndSssBatch( const device FoliageInstanceGpu* instances [[buffer( 0 )]],
											device BotanicalShadingSample* outShading [[buffer( 1 )]],
											device OctahedralImpostorSampleGpu* outImpostor [[buffer( 2 )]],
											constant FoliageUniforms& u [[buffer( 3 )]],
											constant FoliagePhysicsParams& p [[buffer( 4 )]],
											uint tid [[thread_position_in_grid]] ) {
	if ( tid >= u.instanceCount ) {
		return;
	}
	const FoliageInstanceGpu inst = instances[tid];
	float nx = 0.0f;
	float ny = 0.0f;
	float nz = 1.0f;
	evalDefaultCanopyNormal( inst, u, nx, ny, nz );

	BotanicalShadingSample shading;
	OctahedralImpostorSampleGpu impostor;
	evalBotanicalShadingAndImpostor( inst, nx, ny, nz, u, p, shading, impostor );
	outShading[tid] = shading;
	outImpostor[tid] = impostor;
}
