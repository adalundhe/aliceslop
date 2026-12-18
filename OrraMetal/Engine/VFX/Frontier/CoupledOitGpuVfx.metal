// ============================================================================
// Frontier Coupled Fluid/Aero/RT GPU VFX Engine with WBOIT & 4-Layer DOM
// Apple M5 Max 40-Core Metal 3.1/4 Compute + Hardware RT + Graphics Shaders
//
// Collaborator Metal Binding Hygiene:
//   - NEVER binds fragment buffers 15 or 24, vertex buffers 17 or 18,
//     or textures 48..51.
//
// Compiles cleanly with:
//   xcrun metal -std=metal3.1 -fmetal-math-mode=safe
//               -fmetal-math-fp32-functions=fast -Werror
// ============================================================================

#ifndef ORRA_VFX_FRONTIER_COUPLED_OIT_GPU_VFX_H
#include "CoupledOitGpuVfx.h"
#endif

#include <metal_raytracing>

using namespace metal;
using namespace engine::vfx::frontier;
using namespace engine::vfx::frontier::detail;

// ============================================================================
// Zero-Divergence Compile-Time Module Specialization ([[function_constant]])
// Inactive stages are dead-code eliminated at PSO creation time.
// ============================================================================
constant bool kEnableGravity [[function_constant( 0 )]];
constant bool kEnableDrag [[function_constant( 1 )]];
constant bool kEnableCurlTurbulence [[function_constant( 2 )]];
constant bool kEnableVortexSwirl [[function_constant( 3 )]];
constant bool kEnableColorLifeCurve [[function_constant( 4 )]];
constant bool kEnableSizeVelocityStretch [[function_constant( 5 )]];
constant bool kEnableSubEmitterOnImpact [[function_constant( 6 )]];
constant bool kEnableFluidVdbCoupling [[function_constant( 7 )]];
constant bool kEnableAeroFieldCoupling [[function_constant( 8 )]];
constant bool kEnableRtCollision [[function_constant( 9 )]];
constant bool kEnableDemGranular [[function_constant( 10 )]];
constant bool kEnablePbfMicroFluid [[function_constant( 11 )]];
constant bool kEnableThermoPhase [[function_constant( 12 )]];
constant bool kEnableOrientFlutter [[function_constant( 13 )]];
constant bool kEnableWeberBreakup [[function_constant( 14 )]];
constant bool kEnableSurfaceDeposit [[function_constant( 15 )]];

namespace fvfx_metal {

constant uint32_t kAeroTileSize = 64u;

struct FrontierDrawIndexedIndirectArgsAtomic {
	uint32_t indexCount;
	atomic_uint instanceCount;
	uint32_t indexStart;
	int32_t baseVertex;
	uint32_t baseInstance;
};
static_assert( sizeof( FrontierDrawIndexedIndirectArgsAtomic ) == sizeof( FrontierDrawIndexedIndirectArgs ),
			   "Atomic indexed draw args ABI mismatch" );

struct FrontierFreeListHeaderAtomic {
	atomic_int freeCount;
	atomic_uint deadCount;
	uint32_t reclaimBase;
	uint32_t reclaimCount;
};
static_assert( sizeof( FrontierFreeListHeaderAtomic ) == sizeof( FrontierFreeListHeader ),
			   "Atomic free-list header ABI mismatch" );

struct FrontierSimStatsAtomic {
	atomic_uint aliveCount;
	atomic_uint spawnedCount;
	atomic_uint collidedCount;
	atomic_uint stuckCount;
	atomic_uint subEmittedCount;
	atomic_uint overflowCount;
	atomic_uint fluidCoupledCount;
	atomic_uint aeroCoupledCount;
};
static_assert( sizeof( FrontierSimStatsAtomic ) == sizeof( FrontierSimStats ),
			   "Atomic sim stats ABI mismatch" );

struct FrontierDepositRingHeaderAtomic {
	atomic_uint count;
	atomic_uint overflow;
	uint32_t capacity;
	uint32_t pad0;
};
static_assert( sizeof( FrontierDepositRingHeaderAtomic ) == sizeof( FrontierDepositRingHeader ),
			   "Atomic deposit ring header ABI mismatch" );

struct FrontierPhysicsStatsAtomic {
	atomic_uint demContactPairs;
	atomic_uint demCapillaryBridges;
	atomic_uint pbfActiveParticles;
	atomic_uint evaporatedCount;
	atomic_uint ignitedCount;
	atomic_uint weberBreakupCount;
	atomic_uint weberCoalescedCount;
	atomic_uint surfaceDepositsCount;
};
static_assert( sizeof( FrontierPhysicsStatsAtomic ) == sizeof( FrontierPhysicsStats ),
			   "Atomic physics stats ABI mismatch" );

inline bool tryClaimCoalesce( device atomic_uint* state, uint desired ) {
	for ( uint attempt = 0u; attempt < 4u; ++attempt ) {
		uint expected = 0u;
		if ( atomic_compare_exchange_weak_explicit( state, &expected, desired, memory_order_relaxed,
													memory_order_relaxed ) ) {
			return true;
		}
		if ( expected != 0u ) {
			return false;
		}
	}
	return false;
}

inline void buildSurfaceDepositRecord( float3 hitPos, float3 worldN, float3 impactVel, float radiusM,
									   float tempK, float liqFrac, uint32_t speciesId, bool highWeber,
									   bool hotThermal, uint32_t particleSlot,
									   thread SurfaceDepositEventGpu& outEv,
									   thread FrontierSurfaceDepositContactGpu& outContact ) {
	const float r = max( radiusM, 1e-5f );
	const float volumeMl = ( 4.0f / 3.0f ) * kFrontierVfxPi * r * r * r * 1.0e6f;
	uint32_t depFlags = 0u;
	if ( highWeber ) {
		depFlags |= kFrontierVfxDepositFlagHighWeber;
	}
	if ( hotThermal ) {
		depFlags |= kFrontierVfxDepositFlagHotThermal;
	}

	outEv.worldX = hitPos.x;
	outEv.worldY = hitPos.y;
	outEv.worldZ = hitPos.z;
	outEv.volumeMl = volumeMl;
	outEv.speciesAndFlags = packDepositMeta( speciesId, kFrontierVfxDepositSourceVfxSpray, depFlags );
	outEv.impactSpeedMps = length( impactVel );
	outEv.tempC = tempK - kFrontierVfxZeroCelsiusK;
	outEv.soluteConcentration01 = saturate( 1.0f - liqFrac );
	outContact = packDepositContact( worldN, impactVel, particleSlot );
}

// Leak-proof TG-level reservation: atomically pops up to wantTot slots from freeList via bounded CAS
// (never drives freeCount negative) and reserves matching output slots in aliveOut bounded by maxParticles.
// Any excess popped freeList slots are returned to deadScratch so ZERO particle slots can ever leak.
inline uint reserveFreeAndAliveOutTg(
	uint wantTot, uint maxParticles, device FrontierFreeListHeaderAtomic* freeHdr,
	device const uint32_t* freeList, device uint32_t* deadScratch,
	device FrontierDrawIndexedIndirectArgsAtomic* nextDrawArgs, device FrontierSimStatsAtomic* stats,
	thread int& outPrevFree, thread uint& outAliveBase, thread uint& outOverflow ) {
	outPrevFree = 0;
	outAliveBase = maxParticles;
	outOverflow = wantTot;
	if ( wantTot == 0u || maxParticles == 0u ) {
		return 0u;
	}
	int curFree = atomic_load_explicit( &freeHdr->freeCount, memory_order_relaxed );
	uint freeGranted = 0u;
	int prevFree = 0;
	while ( curFree > 0 ) {
		const int take = min( curFree, int( wantTot ) );
		const int nextFree = curFree - take;
		if ( atomic_compare_exchange_weak_explicit( &freeHdr->freeCount, &curFree, nextFree,
													memory_order_relaxed, memory_order_relaxed ) ) {
			prevFree = curFree;
			freeGranted = uint( take );
			break;
		}
	}
	if ( freeGranted == 0u ) {
		return 0u;
	}

	uint curOut = atomic_load_explicit( &nextDrawArgs->instanceCount, memory_order_relaxed );
	uint outGranted = 0u;
	uint outBase = maxParticles;
	while ( curOut < maxParticles ) {
		const uint outTake = min( maxParticles - curOut, freeGranted );
		const uint nextOut = curOut + outTake;
		if ( atomic_compare_exchange_weak_explicit( &nextDrawArgs->instanceCount, &curOut, nextOut,
													memory_order_relaxed, memory_order_relaxed ) ) {
			outBase = curOut;
			outGranted = outTake;
			break;
		}
	}

	if ( outGranted < freeGranted ) {
		const uint excess = freeGranted - outGranted;
		const uint deadRetBase =
			atomic_fetch_add_explicit( &freeHdr->deadCount, excess, memory_order_relaxed );
		for ( uint r = 0u; r < excess; ++r ) {
			const uint fIdx = uint( prevFree - 1 - int( outGranted + r ) );
			if ( ( deadRetBase + r ) < maxParticles ) {
				deadScratch[deadRetBase + r] = freeList[fIdx];
			}
		}
	}

	if ( outGranted > 0u ) {
		atomic_fetch_add_explicit( &stats->subEmittedCount, outGranted, memory_order_relaxed );
		atomic_fetch_add_explicit( &stats->aliveCount, outGranted, memory_order_relaxed );
	}

	outPrevFree = prevFree;
	outAliveBase = outBase;
	outOverflow = wantTot - outGranted;
	return outGranted;
}

inline uint32_t pcgHash( uint32_t v ) {
	const uint32_t state = v * 747796405u + 2891336453u;
	const uint32_t word = ( ( state >> ( ( state >> 28u ) + 4u ) ) ^ state ) * 277803737u;
	return ( word >> 22u ) ^ word;
}

inline float rand01( thread uint32_t& rng ) {
	rng = pcgHash( rng );
	return float( rng & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f );
}

inline float3 randUnitSphere( thread uint32_t& rng ) {
	const float z = rand01( rng ) * 2.0f - 1.0f;
	const float phi = rand01( rng ) * kFrontierVfxTwoPi;
	const float r = sqrt( max( 1.0f - z * z, 0.0f ) );
	return float3( r * cos( phi ), r * sin( phi ), z );
}

inline float3 safeNormalize( float3 v, float3 fallback ) {
	const float l2 = dot( v, v );
	if ( l2 > 1e-12f ) {
		return v * rsqrt( l2 );
	}
	return fallback;
}

// Analytical Bridson divergence-free 3D curl-noise (exact div u == 0).
inline float3 sampleAnalyticalCurlNoise( float3 posM, float freqInvM, float timeOffset ) {
	const float k1 = max( freqInvM, 1e-4f );
	const float k2 = k1 * 2.07f;
	const float t1 = timeOffset;
	const float t2 = timeOffset * 1.63f;

	const float dPsiZ_dy = -k1 * sin( k1 * posM.x - 0.8f * t1 ) * sin( k1 * posM.y + 0.5f * t1 ) -
						   0.45f * k2 * sin( k2 * posM.x + 0.7f * t2 ) * sin( k2 * posM.y - 0.9f * t2 );
	const float dPsiY_dz = k1 * cos( k1 * posM.z + 0.9f * t1 ) * cos( k1 * posM.x + 0.6f * t1 ) +
						   0.45f * k2 * cos( k2 * posM.z + 0.8f * t2 ) * cos( k2 * posM.x - 0.4f * t2 );

	const float dPsiX_dz = -k1 * sin( k1 * posM.y + t1 ) * sin( k1 * posM.z - 0.7f * t1 ) -
						   0.45f * k2 * sin( k2 * posM.y - t2 ) * sin( k2 * posM.z + 0.5f * t2 );
	const float dPsiZ_dx = k1 * cos( k1 * posM.x - 0.8f * t1 ) * cos( k1 * posM.y + 0.5f * t1 ) +
						   0.45f * k2 * cos( k2 * posM.x + 0.7f * t2 ) * cos( k2 * posM.y - 0.9f * t2 );

	const float dPsiY_dx = -k1 * sin( k1 * posM.z + 0.9f * t1 ) * sin( k1 * posM.x + 0.6f * t1 ) -
						   0.45f * k2 * sin( k2 * posM.z + 0.8f * t2 ) * sin( k2 * posM.x - 0.4f * t2 );
	const float dPsiX_dy = k1 * cos( k1 * posM.y + t1 ) * cos( k1 * posM.z - 0.7f * t1 ) +
						   0.45f * k2 * cos( k2 * posM.y - t2 ) * cos( k2 * posM.z + 0.5f * t2 );

	const float invNorm = 1.0f / max( 1.45f * k1, 1e-4f );
	return float3( dPsiZ_dy - dPsiY_dz, dPsiX_dz - dPsiZ_dx, dPsiY_dx - dPsiX_dy ) * invNorm;
}

// ============================================================================
// SparseFluidVdb-Compatible 8x8x8 Sparse Brick Trilinear Velocity Sampler
// ============================================================================
inline uint32_t vdbCoarseIdx( uint32_t bx, uint32_t by, uint32_t bz, uint32_t dimX, uint32_t dimY ) {
	return ( bz * dimY + by ) * dimX + bx;
}

inline uint32_t vdbPoolOff( uint32_t slot, uint32_t lx, uint32_t ly, uint32_t lz ) {
	return ( slot << 9u ) | ( ( lz << 6u ) | ( ly << 3u ) | lx );
}

inline float4 vdbLoadVoxel( const device uint32_t* brickTable, const device half4* velDivPool, int3 vCoord,
							uint32_t bDimX, uint32_t bDimY, uint32_t bDimZ ) {
	const int3 dim = int3( int( bDimX * kFrontierVfxVdbBrickDim ), int( bDimY * kFrontierVfxVdbBrickDim ),
						   int( bDimZ * kFrontierVfxVdbBrickDim ) );
	if ( vCoord.x < 0 || vCoord.y < 0 || vCoord.z < 0 || vCoord.x >= dim.x || vCoord.y >= dim.y ||
		 vCoord.z >= dim.z ) {
		return float4( 0.0f );
	}
	const uint32_t bx = uint32_t( vCoord.x ) >> kFrontierVfxVdbBrickShift;
	const uint32_t by = uint32_t( vCoord.y ) >> kFrontierVfxVdbBrickShift;
	const uint32_t bz = uint32_t( vCoord.z ) >> kFrontierVfxVdbBrickShift;
	const uint32_t slot = brickTable[vdbCoarseIdx( bx, by, bz, bDimX, bDimY )];
	if ( slot == kFrontierVfxVdbEmptyBrick || slot == 0xFFFFFFFEu ) {
		return float4( 0.0f );
	}
	const uint32_t off = vdbPoolOff( slot, uint32_t( vCoord.x ) & kFrontierVfxVdbBrickMask,
									 uint32_t( vCoord.y ) & kFrontierVfxVdbBrickMask,
									 uint32_t( vCoord.z ) & kFrontierVfxVdbBrickMask );
	return float4( velDivPool[off] );
}

inline bool sampleSparseFluidVdb( const device uint32_t* brickTable, const device half4* velDivPool,
								  float3 worldPosM, constant FrontierSimUniforms& u, thread float4& outVelDiv,
								  thread uint32_t& outBrickSlot ) {
	outVelDiv = float4( 0.0f );
	outBrickSlot = kFrontierVfxVdbEmptyBrick;
	if ( u.fluidBrickDimX == 0u || u.fluidBrickDimY == 0u || u.fluidBrickDimZ == 0u ) {
		return false;
	}
	const float3 vPos = ( worldPosM - u.fluidOriginAndDxM.xyz ) * u.aeroEnvParams.w - 0.5f;
	const float3 dimF = float3( float( u.fluidBrickDimX * kFrontierVfxVdbBrickDim ),
								float( u.fluidBrickDimY * kFrontierVfxVdbBrickDim ),
								float( u.fluidBrickDimZ * kFrontierVfxVdbBrickDim ) );
	if ( any( vPos < float3( -0.5f ) ) || any( vPos >= dimF ) ) {
		return false;
	}

	const float3 clamped = clamp( vPos, float3( 0.0f ), dimF - float3( 1.001f ) );
	const int3 b0 = int3( floor( clamped ) );
	const int3 b1 = min( b0 + int3( 1 ), int3( dimF ) - int3( 1 ) );
	const float3 f = clamped - float3( b0 );

	const int3 cVoxel = clamp( int3( floor( vPos + 0.5f ) ), int3( 0 ), int3( dimF ) - int3( 1 ) );
	const uint32_t cBx = uint32_t( cVoxel.x ) >> kFrontierVfxVdbBrickShift;
	const uint32_t cBy = uint32_t( cVoxel.y ) >> kFrontierVfxVdbBrickShift;
	const uint32_t cBz = uint32_t( cVoxel.z ) >> kFrontierVfxVdbBrickShift;
	const uint32_t centerSlot = brickTable[vdbCoarseIdx( cBx, cBy, cBz, u.fluidBrickDimX, u.fluidBrickDimY )];
	const bool centerActive = ( centerSlot != kFrontierVfxVdbEmptyBrick && centerSlot != 0xFFFFFFFEu );
	outBrickSlot = centerActive ? centerSlot : kFrontierVfxVdbEmptyBrick;

	// If center voxel is in an empty brick, check whether the trilinear neighborhood straddles an active
	// brick boundary (outer 0.5-voxel fringe) before early-exiting so fluid velocity tapers smoothly to 0
	// instead of snapping discontinuously at the brick exit face!
	if ( !centerActive ) {
		const uint32_t bx0 = uint32_t( b0.x ) >> kFrontierVfxVdbBrickShift;
		const uint32_t by0 = uint32_t( b0.y ) >> kFrontierVfxVdbBrickShift;
		const uint32_t bz0 = uint32_t( b0.z ) >> kFrontierVfxVdbBrickShift;
		const uint32_t bx1 = uint32_t( b1.x ) >> kFrontierVfxVdbBrickShift;
		const uint32_t by1 = uint32_t( b1.y ) >> kFrontierVfxVdbBrickShift;
		const uint32_t bz1 = uint32_t( b1.z ) >> kFrontierVfxVdbBrickShift;
		if ( bx0 == bx1 && by0 == by1 && bz0 == bz1 ) {
			return false;
		}
		bool anyCornerActive = false;
		for ( uint32_t bz = bz0; bz <= bz1 && !anyCornerActive; ++bz ) {
			for ( uint32_t by = by0; by <= by1 && !anyCornerActive; ++by ) {
				for ( uint32_t bx = bx0; bx <= bx1; ++bx ) {
					const uint32_t s = brickTable[vdbCoarseIdx( bx, by, bz, u.fluidBrickDimX, u.fluidBrickDimY )];
					if ( s != kFrontierVfxVdbEmptyBrick && s != 0xFFFFFFFEu ) {
						anyCornerActive = true;
						break;
					}
				}
			}
		}
		if ( !anyCornerActive ) {
			return false;
		}
	}

	const float4 c000 = vdbLoadVoxel( brickTable, velDivPool, b0 + int3( 0, 0, 0 ), u.fluidBrickDimX,
									  u.fluidBrickDimY, u.fluidBrickDimZ );
	const float4 c100 = vdbLoadVoxel( brickTable, velDivPool, b0 + int3( 1, 0, 0 ), u.fluidBrickDimX,
									  u.fluidBrickDimY, u.fluidBrickDimZ );
	const float4 c010 = vdbLoadVoxel( brickTable, velDivPool, b0 + int3( 0, 1, 0 ), u.fluidBrickDimX,
									  u.fluidBrickDimY, u.fluidBrickDimZ );
	const float4 c110 = vdbLoadVoxel( brickTable, velDivPool, b0 + int3( 1, 1, 0 ), u.fluidBrickDimX,
									  u.fluidBrickDimY, u.fluidBrickDimZ );
	const float4 c001 = vdbLoadVoxel( brickTable, velDivPool, b0 + int3( 0, 0, 1 ), u.fluidBrickDimX,
									  u.fluidBrickDimY, u.fluidBrickDimZ );
	const float4 c101 = vdbLoadVoxel( brickTable, velDivPool, b0 + int3( 1, 0, 1 ), u.fluidBrickDimX,
									  u.fluidBrickDimY, u.fluidBrickDimZ );
	const float4 c011 = vdbLoadVoxel( brickTable, velDivPool, b0 + int3( 0, 1, 1 ), u.fluidBrickDimX,
									  u.fluidBrickDimY, u.fluidBrickDimZ );
	const float4 c111 = vdbLoadVoxel( brickTable, velDivPool, b0 + int3( 1, 1, 1 ), u.fluidBrickDimX,
									  u.fluidBrickDimY, u.fluidBrickDimZ );

	const float4 c00 = mix( c000, c100, f.x );
	const float4 c10 = mix( c010, c110, f.x );
	const float4 c01 = mix( c001, c101, f.x );
	const float4 c11 = mix( c011, c111, f.x );
	const float4 c0 = mix( c00, c10, f.y );
	const float4 c1 = mix( c01, c11, f.y );
	outVelDiv = mix( c0, c1, f.z );
	return true;
}

// ============================================================================
// AeroVortexField-Compatible Regularized Biot-Savart & Friedlander Shockwave
// ============================================================================
inline float3 evalBiotSavart( float3 queryPos, float3 vortexPos, float3 alpha, float sigma ) {
	const float3 r = queryPos - vortexPos;
	const float s2 = dot( r, r ) + sigma * sigma;
	const float invS = rsqrt( max( s2, 1e-12f ) );
	const float invS3 = invS * invS * invS;
	return cross( alpha, r ) * ( kFrontierVfxInvFourPi * invS3 );
}

inline float3 evalFriedlanderShockVel( float3 queryPos, float simTimeS, FrontierAeroShockwave sw,
									   float airDensityKgM3 ) {
	if ( sw.radiiAndActive.z <= 0.0f ) {
		return float3( 0.0f );
	}
	const float elapsed = simTimeS - sw.originAndBirthTimeS.w;
	if ( elapsed < 0.0f ) {
		return float3( 0.0f );
	}
	const float cShock = max( 10.0f, sw.peakPressureAndTiming.w );
	const float maxCausalR = min( sw.radiiAndActive.y, elapsed * cShock ) + 1e-4f;
	if ( maxCausalR < 0.0f ) {
		return float3( 0.0f );
	}
	const float3 d = queryPos - sw.originAndBirthTimeS.xyz;
	const float r2 = dot( d, d );
	if ( r2 > maxCausalR * maxCausalR ) {
		return float3( 0.0f );
	}
	const float tPos = max( 1e-4f, sw.peakPressureAndTiming.y );
	const float minCausalR = max( 0.0f, ( elapsed - 12.001f * tPos ) * cShock );
	if ( minCausalR > 0.0f && r2 < minCausalR * minCausalR ) {
		return float3( 0.0f );
	}
	const float r = sqrt( r2 );
	if ( r > sw.radiiAndActive.y ) {
		return float3( 0.0f );
	}
	const float tau = elapsed - r / cShock;
	if ( tau < 0.0f ) {
		return float3( 0.0f );
	}
	const float u = tau / tPos;
	if ( u > 12.0f ) {
		return float3( 0.0f );
	}
	const float rRef = max( 0.05f, sw.radiiAndActive.x );
	const float pPeak = sw.peakPressureAndTiming.x * ( rRef / max( r, rRef ) ) * sw.radiiAndActive.w;
	const float b = max( 0.1f, sw.peakPressureAndTiming.z );
	const float dp = pPeak * ( 1.0f - u ) * exp( -b * u );
	const float3 rHat = ( r > 1e-5f ) ? ( d / r ) : float3( 0.0f, 0.0f, 1.0f );
	const float acousticZ = max( 1.0f, airDensityKgM3 * cShock );
	return rHat * ( dp / acousticZ );
}

inline float3 evalColorCurve( float u, FrontierModuleDescriptor mod ) {
	const float t = saturate( u );
	if ( t < 0.5f ) {
		return mix( mod.colorStartRgba.rgb, mod.colorMidRgba.rgb, t * 2.0f );
	}
	return mix( mod.colorMidRgba.rgb, mod.colorEndRgba.rgb, ( t - 0.5f ) * 2.0f );
}

inline float evalAlphaCurve( float u, FrontierModuleDescriptor mod ) {
	const float t = saturate( u );
	if ( t < 0.5f ) {
		return mix( mod.colorStartRgba.a, mod.colorMidRgba.a, t * 2.0f );
	}
	return mix( mod.colorMidRgba.a, mod.colorEndRgba.a, ( t - 0.5f ) * 2.0f );
}

} // namespace fvfx_metal

// ============================================================================
// Kernel 1: Initialize GPU Free-List & Indirect Buffers (0 CPU Overhead)
// ============================================================================
kernel void frontierVfxInitFreeListKernel( uint gid [[thread_position_in_grid]],
										   constant uint32_t& maxParticles [[buffer( 0 )]],
										   device uint32_t* freeList [[buffer( 1 )]],
										   device FrontierFreeListHeader* freeHdr [[buffer( 2 )]],
										   device FrontierDrawIndexedIndirectArgs* drawArgsA [[buffer( 3 )]],
										   device FrontierDrawIndexedIndirectArgs* drawArgsB [[buffer( 4 )]],
										   device FrontierSimStats* stats [[buffer( 5 )]] ) {
	if ( gid < maxParticles ) {
		freeList[gid] = gid;
	}
	if ( gid == 0u ) {
		freeHdr->freeCount = int32_t( maxParticles );
		freeHdr->deadCount = 0u;
		freeHdr->reclaimBase = 0u;
		freeHdr->reclaimCount = 0u;

		drawArgsA->indexCount = 6u;
		drawArgsA->instanceCount = 0u;
		drawArgsA->indexStart = 0u;
		drawArgsA->baseVertex = 0;
		drawArgsA->baseInstance = 0u;

		drawArgsB->indexCount = 6u;
		drawArgsB->instanceCount = 0u;
		drawArgsB->indexStart = 0u;
		drawArgsB->baseVertex = 0;
		drawArgsB->baseInstance = 0u;

		stats->aliveCount = 0u;
		stats->spawnedCount = 0u;
		stats->collidedCount = 0u;
		stats->stuckCount = 0u;
		stats->subEmittedCount = 0u;
		stats->overflowCount = 0u;
		stats->fluidCoupledCount = 0u;
		stats->aeroCoupledCount = 0u;
	}
}

// ============================================================================
// Kernel 2: Prepare Reclaim, Emit & Indirect Step Dispatch Arguments
// ============================================================================
kernel void frontierVfxPrepStepKernel( uint gid [[thread_position_in_grid]],
									   constant FrontierSimUniforms& u [[buffer( 0 )]],
									   device const FrontierDrawIndexedIndirectArgs* prevDrawArgs
									   [[buffer( 1 )]],
									   device FrontierDrawIndexedIndirectArgs* nextDrawArgs [[buffer( 2 )]],
									   device FrontierFreeListHeader* freeHdr [[buffer( 3 )]],
									   device FrontierStepDispatchBlock* dispatchBlock [[buffer( 4 )]],
									   device FrontierSimStats* stats [[buffer( 5 )]],
									   device FrontierPhysicsStats* physStats [[buffer( 6 )]],
									   constant uint32_t& hasPhysStats [[buffer( 7 )]],
									   device FrontierDepositRingHeader* depositHdr [[buffer( 8 )]],
									   constant uint32_t& clearDeposits [[buffer( 9 )]] ) {
	if ( gid != 0u ) {
		return;
	}
	const uint prevAlive = min( prevDrawArgs->instanceCount, u.maxParticles );
	const int rawFree = freeHdr->freeCount;
	const uint curFree = ( rawFree > 0 ) ? min( uint( rawFree ), u.maxParticles ) : 0u;
	const uint deadCnt = min( freeHdr->deadCount, u.maxParticles - curFree );
	const uint availAfterReclaim = min( curFree + deadCnt, u.maxParticles - prevAlive );
	const uint willSpawn = min( u.emitTotalCount, availAfterReclaim );
	const uint overflow =
		( u.emitTotalCount > availAfterReclaim ) ? ( u.emitTotalCount - availAfterReclaim ) : 0u;
	const uint totalToStep = prevAlive + willSpawn;

	freeHdr->reclaimBase = curFree;
	freeHdr->reclaimCount = deadCnt;
	freeHdr->freeCount = int32_t( availAfterReclaim - willSpawn );
	freeHdr->deadCount = 0u;

	nextDrawArgs->indexCount = 6u;
	nextDrawArgs->instanceCount = 0u;
	nextDrawArgs->indexStart = 0u;
	nextDrawArgs->baseVertex = 0;
	nextDrawArgs->baseInstance = 0u;

	dispatchBlock->reclaimDispatch.threadgroupsPerGridX = ( deadCnt + 255u ) / 256u;
	dispatchBlock->reclaimDispatch.threadgroupsPerGridY = 1u;
	dispatchBlock->reclaimDispatch.threadgroupsPerGridZ = 1u;
	dispatchBlock->reclaimDispatch.activeCount = deadCnt;

	dispatchBlock->stepDispatch.threadgroupsPerGridX = ( totalToStep + 255u ) / 256u;
	dispatchBlock->stepDispatch.threadgroupsPerGridY = 1u;
	dispatchBlock->stepDispatch.threadgroupsPerGridZ = 1u;
	dispatchBlock->stepDispatch.activeCount = totalToStep;

	dispatchBlock->prevAlive = prevAlive;
	dispatchBlock->availFreeAfterReclaim = availAfterReclaim;
	dispatchBlock->willSpawn = willSpawn;
	dispatchBlock->pad0 = 0u;

	stats->aliveCount = 0u;
	stats->spawnedCount = willSpawn;
	stats->collidedCount = 0u;
	stats->stuckCount = 0u;
	stats->subEmittedCount = 0u;
	stats->overflowCount = overflow;
	stats->fluidCoupledCount = 0u;
	stats->aeroCoupledCount = 0u;

	if ( hasPhysStats != 0u ) {
		physStats->demContactPairs = 0u;
		physStats->demCapillaryBridges = 0u;
		physStats->pbfActiveParticles = 0u;
		physStats->evaporatedCount = 0u;
		physStats->ignitedCount = 0u;
		physStats->weberBreakupCount = 0u;
		physStats->weberCoalescedCount = 0u;
		physStats->surfaceDepositsCount = 0u;
	}
	if ( clearDeposits != 0u ) {
		depositHdr->count = 0u;
		depositHdr->overflow = 0u;
	}
}

// ============================================================================
// Kernel 3: Indirect Dead-Slot Reclaim into GPU Free-List
// ============================================================================
kernel void frontierVfxReclaimDeadKernel( uint gid [[thread_position_in_grid]],
										  device const FrontierFreeListHeader* freeHdr [[buffer( 0 )]],
										  device const uint32_t* deadScratch [[buffer( 1 )]],
										  device uint32_t* freeList [[buffer( 2 )]] ) {
	if ( gid >= freeHdr->reclaimCount ) {
		return;
	}
	freeList[freeHdr->reclaimBase + gid] = deadScratch[gid];
}

// ============================================================================
// Kernel 4: Zero-Atomic Deterministic PCG GPU Particle Spawner
// ============================================================================
kernel void frontierVfxEmitKernel( uint gid [[thread_position_in_grid]],
								   constant FrontierSimUniforms& u [[buffer( 0 )]],
								   device const FrontierVfxEmitter* emitters [[buffer( 1 )]],
								   device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 2 )]],
								   device const uint32_t* freeList [[buffer( 3 )]],
								   device FrontierVfxParticle* particles [[buffer( 4 )]],
								   device uint32_t* aliveIn [[buffer( 5 )]],
								   constant FrontierPhysicsUniforms& physU [[buffer( 6 )]],
								   device const FrontierPhysicsModuleDescriptor* physModules [[buffer( 7 )]],
								   device VfxParticleThermo8* thermoSideband [[buffer( 8 )]],
								   device VfxParticleOrient16* orientSideband [[buffer( 9 )]] ) {
	if ( gid >= dispatchBlock->willSpawn || u.emitterCount == 0u ) {
		return;
	}
	const uint slot = freeList[dispatchBlock->availFreeAfterReclaim - 1u - gid];
	const uint aliveDst = dispatchBlock->prevAlive + gid;
	if ( slot >= u.maxParticles || aliveDst >= u.maxParticles ) {
		return;
	}

	// O(log E) binary search on monotonic inclusive spawn prefix sum (skips zero-count emitters).
	uint eIdx = 0u;
	if ( u.emitterCount > 1u ) {
		uint lo = 0u;
		uint hi = u.emitterCount - 1u;
		while ( lo < hi ) {
			const uint mid = lo + ( ( hi - lo ) >> 1u );
			const uint midEnd = emitters[mid].baseOffset + emitters[mid].spawnCount;
			if ( gid < midEnd ) {
				hi = mid;
			} else {
				lo = mid + 1u;
			}
		}
		eIdx = lo;
	}

	const FrontierVfxEmitter em = emitters[eIdx];
	const uint localIdx = gid - em.baseOffset;
	uint32_t rng = fvfx_metal::pcgHash( em.seed ^ ( localIdx * 1664525u + u.frameIndex * 1013904223u + 17u ) );

	float3 spawnPos = em.originRadiusM.xyz;
	if ( em.originRadiusM.w > 1e-5f ) {
		const float3 dir = fvfx_metal::randUnitSphere( rng );
		const float radFrac = pow( max( fvfx_metal::rand01( rng ), 1e-4f ), 1.0f / 3.0f );
		spawnPos += dir * ( em.originRadiusM.w * radFrac );
	}

	float3 spawnVel = em.baseVelSpread.xyz;
	if ( em.baseVelSpread.w > 1e-5f ) {
		spawnVel += fvfx_metal::randUnitSphere( rng ) * em.baseVelSpread.w;
	}

	const float jitterFrac = saturate( em.lifeSizeRotPad.w );
	const float lifeScale = ( jitterFrac > 0.0f )
								? ( ( 1.0f - jitterFrac ) + 2.0f * jitterFrac * fvfx_metal::rand01( rng ) )
								: 1.0f;
	const float maxLife = max( em.lifeSizeRotPad.x * lifeScale, 0.02f );
	const float rotRad = em.lifeSizeRotPad.z + fvfx_metal::rand01( rng ) * 0.25f * jitterFrac;
	const float spawnSize = max( em.lifeSizeRotPad.y, 1e-4f );

	particles[slot] = packParticle( spawnPos, spawnVel, spawnSize, 0.0f, maxLife, em.colorRgba, em.moduleId,
									em.flags, rotRad );
	aliveIn[aliveDst] = slot;

	const uint modId = min( em.moduleId, max( u.moduleCount, 1u ) - 1u );
	if ( physU.hasThermoSideband != 0u ) {
		const FrontierPhysicsModuleDescriptor pm = physModules[modId];
		const float initTempK = ( pm.thermoEmber.w > 1.0f ) ? pm.thermoEmber.w : physU.thermoAmbientParams.x;
		thermoSideband[slot] =
			packThermo8( initTempK, 1.0f, spawnSize, pm.defaultLiquidSpeciesId, pm.defaultThermoFlags );
	}
	if ( physU.hasOrientSideband != 0u ) {
		const FrontierPhysicsModuleDescriptor pm = physModules[modId];
		const float halfR = 0.5f * rotRad;
		const float4 q0 = float4( 0.0f, 0.0f, sin( halfR ), cos( halfR ) );
		const float3 omega0 = fvfx_metal::randUnitSphere( rng ) * ( 0.5f * jitterFrac );
		orientSideband[slot] = packOrient16( q0, omega0, pm.orientTorque.z );
	}
}

// ============================================================================
// Upgrade 1: 30-Bit Morton Z-Order Spatial Hash Grid Kernels (O(N + M) GPU)
// ============================================================================
kernel void frontierVfxHashClearKernel( uint gid [[thread_position_in_grid]],
										constant FrontierPhysicsUniforms& physU [[buffer( 0 )]],
										device uint32_t* cellCounts [[buffer( 1 )]],
										device uint32_t* cellStart [[buffer( 2 )]],
										device uint32_t* cellEnd [[buffer( 3 )]] ) {
	if ( gid >= physU.spatialHashTableSize ) {
		return;
	}
	cellCounts[gid] = 0u;
	cellStart[gid] = kFrontierVfxMortonEmptyCell;
	cellEnd[gid] = 0u;
}

kernel void frontierVfxHashCountKernel(
	uint gid [[thread_position_in_grid]], uint simdLane [[thread_index_in_simdgroup]],
	constant FrontierSimUniforms& u [[buffer( 0 )]], constant FrontierPhysicsUniforms& physU [[buffer( 1 )]],
	device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 2 )]],
	device const FrontierVfxParticle* particles [[buffer( 3 )]], device const uint32_t* aliveIn [[buffer( 4 )]],
	device atomic_uint* cellCounts [[buffer( 5 )]], device uint32_t* particleMorton [[buffer( 6 )]],
	device uint32_t* particleBucketOff [[buffer( 7 )]], device uint32_t* coalesceClaim [[buffer( 8 )]],
	constant uint32_t& clearCoalesce [[buffer( 9 )]] ) {
	const uint totalActive = min( dispatchBlock->stepDispatch.activeCount, u.maxParticles );
	bool validParticle = false;
	uint bucket = 0xFFFFFFFFu;
	if ( gid < totalActive ) {
		const uint slot = aliveIn[gid];
		if ( slot >= u.maxParticles ) {
			particleMorton[gid] = kFrontierVfxMortonEmptyCell;
			particleBucketOff[gid] = 0u;
		} else {
			if ( clearCoalesce != 0u ) {
				coalesceClaim[slot] = 0u;
			}
			const float3 pos = unpackParticlePos( particles[slot] );
			const int3 cell =
				mortonPosToCell( pos, physU.spatialOriginAndInvCell.xyz, physU.spatialOriginAndInvCell.w );
			const uint m30 = mortonEncode3D10( uint( cell.x ), uint( cell.y ), uint( cell.z ) );
			bucket = mortonBucketHash( m30, physU.spatialHashTableMask, physU.spatialHashTableBits );
			particleMorton[gid] = m30;
			validParticle = true;
		}
	}

	// SIMD match-coalescing: issue at most 1 global atomic per unique Morton bucket per 32-lane SIMD-group.
	bool pending = validParticle;
	uint localOff = 0u;
	while ( simd_any( pending ) ) {
		const uint targetBucket = simd_min( pending ? bucket : 0xFFFFFFFFu );
		const bool match = pending && ( bucket == targetBucket );
		const uint laneRank = simd_prefix_exclusive_sum( match ? 1u : 0u );
		const uint matchCount = simd_sum( match ? 1u : 0u );
		uint groupBase = 0u;
		if ( simdLane == 0u && matchCount > 0u ) {
			groupBase =
				atomic_fetch_add_explicit( &cellCounts[targetBucket], matchCount, memory_order_relaxed );
		}
		groupBase = simd_broadcast( groupBase, ushort( 0u ) );
		if ( match ) {
			localOff = groupBase + laneRank;
			pending = false;
		}
	}
	if ( validParticle ) {
		particleBucketOff[gid] = localOff;
	}
}

kernel void frontierVfxHashScanBlocksKernel(
	uint gid [[thread_position_in_grid]], uint tid [[thread_index_in_threadgroup]],
	uint tgid [[threadgroup_position_in_grid]], uint simdLane [[thread_index_in_simdgroup]],
	uint simdGroup [[simdgroup_index_in_threadgroup]], constant FrontierPhysicsUniforms& physU [[buffer( 0 )]],
	device const uint32_t* cellCounts [[buffer( 1 )]], device uint32_t* cellOffsets [[buffer( 2 )]],
	device uint32_t* blockSums [[buffer( 3 )]] ) {
	threadgroup uint tgSimdSums[8];
	const uint val = ( gid < physU.spatialHashTableSize ) ? cellCounts[gid] : 0u;
	const uint laneExcl = simd_prefix_exclusive_sum( val );
	const uint groupSum = simd_sum( val );
	if ( simdLane == 0u ) {
		tgSimdSums[simdGroup] = groupSum;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	uint simdOffset = 0u;
	for ( uint s = 0u; s < simdGroup; ++s ) {
		simdOffset += tgSimdSums[s];
	}
	if ( gid < physU.spatialHashTableSize ) {
		cellOffsets[gid] = simdOffset + laneExcl;
	}
	if ( tid == 0u && tgid < physU.spatialHashNumBlocks ) {
		uint blockTotal = 0u;
		for ( uint s = 0u; s < 8u; ++s ) {
			blockTotal += tgSimdSums[s];
		}
		blockSums[tgid] = blockTotal;
	}
}

kernel void frontierVfxHashScanTopKernel( uint tid [[thread_index_in_threadgroup]],
										  uint simdLane [[thread_index_in_simdgroup]],
										  uint simdGroup [[simdgroup_index_in_threadgroup]],
										  constant FrontierPhysicsUniforms& physU [[buffer( 0 )]],
										  device uint32_t* blockSums [[buffer( 1 )]] ) {
	threadgroup uint tgSimdSums[8];
	threadgroup uint tgRunningBase;
	if ( tid == 0u ) {
		tgRunningBase = 0u;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint numBlocks = physU.spatialHashNumBlocks;
	for ( uint chunkBase = 0u; chunkBase < numBlocks; chunkBase += 256u ) {
		const uint idx = chunkBase + tid;
		const uint val = ( idx < numBlocks ) ? blockSums[idx] : 0u;
		const uint laneExcl = simd_prefix_exclusive_sum( val );
		const uint groupSum = simd_sum( val );
		if ( simdLane == 0u ) {
			tgSimdSums[simdGroup] = groupSum;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		uint simdOffset = 0u;
		for ( uint s = 0u; s < simdGroup; ++s ) {
			simdOffset += tgSimdSums[s];
		}
		const uint base = tgRunningBase;
		if ( idx < numBlocks ) {
			blockSums[idx] = base + simdOffset + laneExcl;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
		if ( tid == 0u ) {
			uint chunkTot = 0u;
			for ( uint s = 0u; s < 8u; ++s ) {
				chunkTot += tgSimdSums[s];
			}
			tgRunningBase = base + chunkTot;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}
}

kernel void frontierVfxHashScanFinalizeKernel(
	uint gid [[thread_position_in_grid]], uint tgid [[threadgroup_position_in_grid]],
	constant FrontierPhysicsUniforms& physU [[buffer( 0 )]], device const uint32_t* cellCounts [[buffer( 1 )]],
	device uint32_t* cellOffsets [[buffer( 2 )]], device const uint32_t* blockSums [[buffer( 3 )]],
	device uint32_t* cellStart [[buffer( 4 )]], device uint32_t* cellEnd [[buffer( 5 )]] ) {
	if ( gid >= physU.spatialHashTableSize ) {
		return;
	}
	const uint count = cellCounts[gid];
	const uint start = cellOffsets[gid] + blockSums[tgid];
	cellOffsets[gid] = start;
	cellStart[gid] = ( count > 0u ) ? start : kFrontierVfxMortonEmptyCell;
	cellEnd[gid] = ( count > 0u ) ? ( start + count ) : 0u;
}

kernel void frontierVfxHashScatterKernel( uint gid [[thread_position_in_grid]],
										  constant FrontierSimUniforms& u [[buffer( 0 )]],
										  constant FrontierPhysicsUniforms& physU [[buffer( 1 )]],
										  device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 2 )]],
										  device const uint32_t* aliveIn [[buffer( 3 )]],
										  device const uint32_t* particleMorton [[buffer( 4 )]],
										  device const uint32_t* particleBucketOff [[buffer( 5 )]],
										  device const uint32_t* cellOffsets [[buffer( 6 )]],
										  device uint32_t* sortedSlots [[buffer( 7 )]],
										  device uint32_t* sortedMortonKeys [[buffer( 8 )]] ) {
	const uint totalActive = min( dispatchBlock->stepDispatch.activeCount, u.maxParticles );
	if ( gid >= totalActive ) {
		return;
	}
	const uint m30 = particleMorton[gid];
	if ( m30 == kFrontierVfxMortonEmptyCell ) {
		return;
	}
	const uint slot = aliveIn[gid];
	const uint bucket = mortonBucketHash( m30, physU.spatialHashTableMask, physU.spatialHashTableBits );
	const uint dst = cellOffsets[bucket] + particleBucketOff[gid];
	if ( dst < totalActive ) {
		sortedSlots[dst] = slot;
		sortedMortonKeys[dst] = m30;
	}
}

// ============================================================================
// Upgrade 2: DEM Hertz-Mindlin Granular + Rolling Friction + Capillary Bridges
// ============================================================================
// Closed-form exact inverse of normalized 3x3 symmetric positive-definite matrix
// M = I + sum_k w_k * n_k n_k^T (every eigenvalue >= 1, so det(M) >= 1 for all masses).
inline float3 demSolveSym3( float mXX, float mYY, float mZZ, float mXY, float mXZ, float mYZ, float3 rhs ) {
	const float c00 = mYY * mZZ - mYZ * mYZ;
	const float c01 = mXZ * mYZ - mXY * mZZ;
	const float c02 = mXY * mYZ - mXZ * mYY;
	const float c11 = mXX * mZZ - mXZ * mXZ;
	const float c12 = mXY * mXZ - mXX * mYZ;
	const float c22 = mXX * mYY - mXY * mXY;
	const float det = mXX * c00 + mXY * c01 + mXZ * c02;
	if ( !( det > 1e-12f ) || !isfinite( det ) ) {
		return rhs / float3( max( mXX, 1.0f ), max( mYY, 1.0f ), max( mZZ, 1.0f ) );
	}
	const float invDet = 1.0f / det;
	return float3( ( c00 * rhs.x + c01 * rhs.y + c02 * rhs.z ) * invDet,
				   ( c01 * rhs.x + c11 * rhs.y + c12 * rhs.z ) * invDet,
				   ( c02 * rhs.x + c12 * rhs.y + c22 * rhs.z ) * invDet );
}

kernel void frontierVfxDemContactKernel(
	uint gid [[thread_position_in_grid]], uint tid [[thread_index_in_threadgroup]],
	uint simdLane [[thread_index_in_simdgroup]], uint simdGroup [[simdgroup_index_in_threadgroup]],
	uint simdGroupCount [[simdgroups_per_threadgroup]], constant FrontierSimUniforms& u [[buffer( 0 )]],
	constant FrontierPhysicsUniforms& physU [[buffer( 1 )]],
	device const FrontierModuleDescriptor* modules [[buffer( 2 )]],
	device const FrontierPhysicsModuleDescriptor* physModules [[buffer( 3 )]],
	device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 4 )]],
	device const FrontierVfxParticle* particles [[buffer( 5 )]], device const uint32_t* aliveIn [[buffer( 6 )]],
	device const uint32_t* cellStart [[buffer( 7 )]], device const uint32_t* cellEnd [[buffer( 8 )]],
	device const uint32_t* sortedSlots [[buffer( 9 )]],
	device const uint32_t* sortedMortonKeys [[buffer( 10 )]],
	device const VfxParticleThermo8* thermoSideband [[buffer( 11 )]],
	device const VfxParticleOrient16* orientSideband [[buffer( 12 )]],
	device const half4* demOmegaIn [[buffer( 13 )]], device float4* demVelOut [[buffer( 14 )]],
	device float4* demOmegaOut [[buffer( 16 )]],
	device fvfx_metal::FrontierPhysicsStatsAtomic* physStats [[buffer( 19 )]] ) {
	threadgroup uint tgDemC[8];
	threadgroup uint tgDemB[8];
	const uint totalActive = min( dispatchBlock->stepDispatch.activeCount, u.maxParticles );
	uint localContacts = 0u;
	uint localBridges = 0u;

	if ( gid < totalActive ) {
		const uint slot = aliveIn[gid];
		if ( slot < u.maxParticles ) {
			const FrontierVfxParticle p = particles[slot];
			const uint modId = min( unpackModuleId( p.metaPack ), max( u.moduleCount, 1u ) - 1u );
			const uint pFlags = unpackParticleFlags( p.metaPack );
			const FrontierModuleDescriptor mod = modules[modId];
			if ( ( ( mod.stageMask & kFrontierModDemGranular ) == 0u ) ||
				 ( ( pFlags & kFrontierFlagStuck ) != 0u ) ) {
				demVelOut[slot] = float4( 0.0f );
				demOmegaOut[slot] = float4( 0.0f );
			} else {
				const FrontierPhysicsModuleDescriptor pm = physModules[modId];
				const float subDt = max( physU.demFloorAndSubDt.w, 1e-5f );
				const float3 posI = unpackParticlePos( p );
				const float3 velI = unpackParticleVel( p );
				const float rI = max( unpackParticleSize( p ), 5e-4f );
				const bool useOrientOmega =
					( ( physU.demFloorAndBoxFlags & kFrontierDemFlagUseOrientOmega ) != 0u ) &&
					( physU.hasOrientSideband != 0u );
				const float3 omegaI =
					useOrientOmega ? unpackOrientOmega( orientSideband[slot] ) : float3( demOmegaIn[slot].xyz );

				const float rhoI = max( pm.demElasticity.x, 100.0f );
				const float eI = max( pm.demElasticity.y, 1000.0f );
				const float nuI = clamp( pm.demElasticity.z, 0.0f, 0.49f );
				const float muRollI = max( pm.demElasticity.w, 0.0f );
				const float muSlideI = max( mod.collisionPhysics.y, 0.0f );
				const float restI = clamp( mod.collisionPhysics.x, 0.02f, 0.98f );
				float wetI = saturate( pm.demCapillary.x );
				if ( physU.hasThermoSideband != 0u ) {
					wetI = max( wetI, unpackThermoLiquidFraction( thermoSideband[slot] ) *
										  ( pm.demCapillary.x > 1e-4f ? 1.0f : 0.0f ) );
				}
				const float sigmaI =
					( pm.demCapillary.y > 1e-5f ) ? pm.demCapillary.y : kFrontierVfxWaterSurfaceTensionNm;
				const float cosThetaI = clamp( pm.demCapillary.z, 0.0f, 1.0f );
				const float capScaleI = max( pm.demCapillary.w, 0.0f );

				const float massI = ( 4.0f / 3.0f ) * kFrontierVfxPi * rI * rI * rI * rhoI;
				const float invMassI = 1.0f / max( massI, 1e-9f );
				const float inertiaI = 0.4f * massI * rI * rI;
				const float invInertiaI = 1.0f / max( inertiaI, 1e-12f );

				const float lnE = log( restI );
				const float betaDamp = -lnE / sqrt( lnE * lnE + kFrontierVfxPi * kFrontierVfxPi );

				float3 forceTot = float3( 0.0f );
				float3 torqueTot = float3( 0.0f );
				// Dimensionless Baraff-Witkin semi-implicit SPD matrix M = I + dt * M_i^-1 * J_v + dt^2 *
				// M_i^-1 * J_x guarantees unconditional stability for stiff Hertz-Mindlin contacts (E >= 1 MPa)
				// at subDt = 1/240 s.
				float mXX = 1.0f;
				float mYY = 1.0f;
				float mZZ = 1.0f;
				float mXY = 0.0f;
				float mXZ = 0.0f;
				float mYZ = 0.0f;
				float mRot = 1.0f;
				if ( ( mod.stageMask & kFrontierModGravity ) != 0u ) {
					forceTot += mod.gravityAndDrag.xyz * massI;
				}

				const int3 baseCell =
					mortonPosToCell( posI, physU.spatialOriginAndInvCell.xyz, physU.spatialOriginAndInvCell.w );
				for ( int dz = -1; dz <= 1; ++dz ) {
					const int cz = baseCell.z + dz;
					if ( cz < 0 || cz > int( kFrontierVfxMortonAxisMax ) ) {
						continue;
					}
					for ( int dy = -1; dy <= 1; ++dy ) {
						const int cy = baseCell.y + dy;
						if ( cy < 0 || cy > int( kFrontierVfxMortonAxisMax ) ) {
							continue;
						}
						for ( int dx = -1; dx <= 1; ++dx ) {
							const int cx = baseCell.x + dx;
							if ( cx < 0 || cx > int( kFrontierVfxMortonAxisMax ) ) {
								continue;
							}
							const uint nbMorton = mortonEncode3D10( uint( cx ), uint( cy ), uint( cz ) );
							const uint bucket = mortonBucketHash( nbMorton, physU.spatialHashTableMask,
																  physU.spatialHashTableBits );
							const uint cStart = cellStart[bucket];
							if ( cStart == kFrontierVfxMortonEmptyCell ) {
								continue;
							}
							const uint cEnd = cellEnd[bucket];
							for ( uint k = cStart; k < cEnd; ++k ) {
								if ( sortedMortonKeys[k] != nbMorton ) {
									continue;
								}
								const uint nbSlot = sortedSlots[k];
								if ( nbSlot == slot || nbSlot >= u.maxParticles ) {
									continue;
								}
								const FrontierVfxParticle pj = particles[nbSlot];
								const uint nbModId =
									min( unpackModuleId( pj.metaPack ), max( u.moduleCount, 1u ) - 1u );
								if ( ( modules[nbModId].stageMask & kFrontierModDemGranular ) == 0u ) {
									continue;
								}
								const float3 posJ = unpackParticlePos( pj );
								const float rJ = max( unpackParticleSize( pj ), 5e-4f );
								const float3 rij = posI - posJ;
								const float dist2 = dot( rij, rij );
								const float rSum = rI + rJ;
								const float rEff = ( rI * rJ ) / max( rSum, 1e-6f );
								const FrontierPhysicsModuleDescriptor pmJ = physModules[nbModId];
								const float wetPair = 0.5f * ( wetI + saturate( pmJ.demCapillary.x ) );
								const float maxReach = rSum + ( wetPair > 1e-4f ? ( 0.85f * rEff ) : 0.0f );
								if ( dist2 >= maxReach * maxReach ) {
									continue;
								}
								const float dist = sqrt( max( dist2, 1e-12f ) );
								const float3 nrm =
									( dist > 1e-6f ) ? ( rij / dist ) : float3( 0.0f, 0.0f, 1.0f );
								const float3 velJ = unpackParticleVel( pj );
								const float3 omegaJ = useOrientOmega
														  ? unpackOrientOmega( orientSideband[nbSlot] )
														  : float3( demOmegaIn[nbSlot].xyz );

								// Evaluate pendular capillary liquid bridge first so capillary suction enters
								// Mohr-Coulomb effective normal load N_eff = N_contact + F_cap for shear &
								// rolling.
								float fCap = 0.0f;
								const float capScalePair =
									0.5f * ( capScaleI + max( pmJ.demCapillary.w, 0.0f ) );
								if ( wetPair > 1e-4f && capScalePair > 0.0f ) {
									const float gapM = max( 0.0f, dist - rSum );
									fCap = evalPendularCapillaryForceN( rEff, sigmaI, cosThetaI, gapM, wetPair,
																		capScalePair );
									if ( fCap > 0.0f ) {
										forceTot += -nrm * fCap;
										// Capillary meniscus viscous lubrication damping enters implicit M.
										const float cBridge = 1.6f * fCap;
										forceTot += -( velI - velJ ) * cBridge;
										const float wB = 2.0f * subDt * cBridge * invMassI;
										mXX += wB;
										mYY += wB;
										mZZ += wB;
										++localBridges;
									}
								}

								const float deltaN = rSum - dist;
								if ( deltaN > 0.0f ) {
									const float rhoJ = max( pmJ.demElasticity.x, 100.0f );
									const float massJ = ( 4.0f / 3.0f ) * kFrontierVfxPi * rJ * rJ * rJ * rhoJ;
									const float mEff = ( massI * massJ ) / max( massI + massJ, 1e-9f );
									const float eJ = max( pmJ.demElasticity.y, 1000.0f );
									const float nuJ = clamp( pmJ.demElasticity.z, 0.0f, 0.49f );
									const float eEff =
										1.0f / ( ( 1.0f - nuI * nuI ) / eI + ( 1.0f - nuJ * nuJ ) / eJ );
									const float gI = eI / ( 2.0f * ( 1.0f + nuI ) );
									const float gJ = eJ / ( 2.0f * ( 1.0f + nuJ ) );
									const float gEff = 1.0f / ( ( 2.0f - nuI ) / gI + ( 2.0f - nuJ ) / gJ );

									const float clampedDelta = min( deltaN, 0.50f * rEff );
									const float sqrtRDelta = sqrt( max( rEff * clampedDelta, 1e-12f ) );
									const float kN = ( 4.0f / 3.0f ) * eEff * sqrt( rEff );
									const float sN = 2.0f * eEff * sqrtRDelta;
									const float gammaN =
										2.0f * sqrt( 5.0f / 6.0f ) * betaDamp * sqrt( sN * mEff );

									const float3 vContact =
										( velI - velJ ) + cross( nrm, rI * omegaI + rJ * omegaJ );
									const float vN = dot( vContact, nrm );
									// Baraff-Witkin Backward Euler Hertz-Mindlin normal force & SPD Jacobian.
									// Factor 2.0 accounts for simultaneous Jacobi updates of grains i and j.
									const float fNMag = max( 0.0f, kN * clampedDelta * sqrt( clampedDelta ) -
																	   ( gammaN + sN * subDt ) * vN );
									forceTot += nrm * fNMag;
									const float wN = 2.0f * ( subDt * gammaN + subDt * subDt * sN ) * invMassI;
									mXX += wN * nrm.x * nrm.x;
									mYY += wN * nrm.y * nrm.y;
									mZZ += wN * nrm.z * nrm.z;
									mXY += wN * nrm.x * nrm.y;
									mXZ += wN * nrm.x * nrm.z;
									mYZ += wN * nrm.y * nrm.z;

									const float fNEff = fNMag + fCap;

									const float3 vT = vContact - nrm * vN;
									const float vTLen = length( vT );
									if ( vTLen > 1e-6f && fNEff > 0.0f ) {
										const float sT = 8.0f * gEff * sqrtRDelta;
										const float gammaT =
											2.0f * sqrt( 5.0f / 6.0f ) * betaDamp * sqrt( sT * mEff );
										const float muPair =
											0.5f *
											( muSlideI + max( modules[nbModId].collisionPhysics.y, 0.0f ) );
										const float fTMag =
											min( muPair * fNEff, ( sT * subDt + gammaT ) * vTLen );
										const float3 tHat = vT / vTLen;
										const float3 fT = -tHat * fTMag;
										forceTot += fT;
										torqueTot += -rI * cross( nrm, fT );

										const float cT = fTMag / vTLen;
										const float wT = 2.0f * subDt * cT * invMassI;
										mXX += wT * tHat.x * tHat.x;
										mYY += wT * tHat.y * tHat.y;
										mZZ += wT * tHat.z * tHat.z;
										mXY += wT * tHat.x * tHat.y;
										mXZ += wT * tHat.x * tHat.z;
										mYZ += wT * tHat.y * tHat.z;
										mRot += 2.0f * subDt * cT * rI * rI * invInertiaI;
									}

									const float3 omegaRel = omegaI - omegaJ;
									const float3 omegaRoll = omegaRel - nrm * dot( omegaRel, nrm );
									const float wRollLen = length( omegaRoll );
									if ( wRollLen > 1e-6f && fNEff > 0.0f ) {
										const float muRPair =
											0.5f * ( muRollI + max( pmJ.demElasticity.w, 0.0f ) );
										const float tauMax = muRPair * rEff * fNEff;
										const float tauMag =
											min( tauMax, inertiaI * wRollLen / max( subDt, 1e-5f ) );
										torqueTot += -( omegaRoll / wRollLen ) * tauMag;
										mRot += 2.0f * subDt * ( tauMag / wRollLen ) * invInertiaI;
									}
									++localContacts;
								}
							}
						}
					}
				}

				// Analytical DEM Floor (Semi-Implicit Hertz-Mindlin + Mohr-Coulomb Capillary Adhesion)
				if ( ( physU.demFloorAndBoxFlags & kFrontierDemFlagFloorEnabled ) != 0u ) {
					const float floorZ = physU.demFloorAndSubDt.x;
					const float deltaFloor = ( floorZ + rI ) - posI.z;
					if ( deltaFloor > 0.0f ) {
						const float3 nFloor = float3( 0.0f, 0.0f, 1.0f );
						const float eEffW = eI / ( 1.0f - nuI * nuI );
						const float gEffW = eI / ( 2.0f * ( 2.0f - nuI ) * ( 1.0f + nuI ) );
						const float clampedD = min( deltaFloor, 0.50f * rI );
						const float sqrtRD = sqrt( max( rI * clampedD, 1e-12f ) );
						const float kNW = ( 4.0f / 3.0f ) * eEffW * sqrt( rI );
						const float sNW = 2.0f * eEffW * sqrtRD;
						const float gammaNW = 2.0f * sqrt( 5.0f / 6.0f ) * betaDamp * sqrt( sNW * massI );

						const float3 vC = velI + cross( nFloor, rI * omegaI );
						const float vN = vC.z;
						const float fNW =
							max( 0.0f, kNW * clampedD * sqrt( clampedD ) - ( gammaNW + sNW * subDt ) * vN );
						forceTot += nFloor * fNW;
						mZZ += ( subDt * gammaNW + subDt * subDt * sNW ) * invMassI;

						// Wet grain-substrate meniscus contributes capillary normal adhesion to floor friction.
						const float fCapFloor =
							( wetI > 1e-4f && capScaleI > 0.0f )
								? evalPendularCapillaryForceN( rI, sigmaI, cosThetaI, 0.0f, wetI, capScaleI )
								: 0.0f;
						const float fNWEff = fNW + fCapFloor;

						const float3 vT = float3( vC.x, vC.y, 0.0f );
						const float vTLen = length( vT );
						const float muFloor = max( physU.demFloorAndSubDt.y, muSlideI );
						if ( vTLen > 1e-6f && fNWEff > 0.0f ) {
							const float sTW = 8.0f * gEffW * sqrtRD;
							const float gammaTW = 2.0f * sqrt( 5.0f / 6.0f ) * betaDamp * sqrt( sTW * massI );
							const float fTMag = min( muFloor * fNWEff, ( sTW * subDt + gammaTW ) * vTLen );
							const float3 tHat = vT / vTLen;
							const float3 fT = -tHat * fTMag;
							forceTot += fT;
							torqueTot += -rI * cross( nFloor, fT );

							const float cTW = fTMag / vTLen;
							const float wTW = subDt * cTW * invMassI;
							mXX += wTW * tHat.x * tHat.x;
							mYY += wTW * tHat.y * tHat.y;
							mXY += wTW * tHat.x * tHat.y;
							mRot += subDt * cTW * rI * rI * invInertiaI;
						}

						const float3 wRoll = float3( omegaI.x, omegaI.y, 0.0f );
						const float wRollLen = length( wRoll );
						if ( wRollLen > 1e-6f && fNWEff > 0.0f ) {
							const float tauMax = muRollI * rI * fNWEff;
							const float tauMag = min( tauMax, inertiaI * wRollLen / max( subDt, 1e-5f ) );
							torqueTot += -( wRoll / wRollLen ) * tauMag;
							mRot += subDt * ( tauMag / wRollLen ) * invInertiaI;
						}
						++localContacts;
					}
				}

				const float3 rhsV = ( forceTot * invMassI ) * subDt;
				float3 velNew = velI + demSolveSym3( mXX, mYY, mZZ, mXY, mXZ, mYZ, rhsV );
				float3 omegaNew = omegaI + ( ( torqueTot * invInertiaI ) * subDt ) / max( mRot, 1.0f );
				const float linDrag = max( mod.gravityAndDrag.w, 0.0f );
				if ( linDrag > 0.0f ) {
					velNew *= exp( -linDrag * subDt );
				}
				omegaNew *= exp( -2.0f * subDt );

				// CFL velocity/angular clamps preserve finite stability under dense impacts.
				const float vMax = 40.0f;
				const float vSpd = length( velNew );
				if ( vSpd > vMax ) {
					velNew *= ( vMax / vSpd );
				}
				const float wMax = 120.0f;
				const float wSpd = length( omegaNew );
				if ( wSpd > wMax ) {
					omegaNew *= ( wMax / wSpd );
				}
				if ( !all( isfinite( velNew ) ) ) {
					velNew = float3( 0.0f );
				}
				if ( !all( isfinite( omegaNew ) ) ) {
					omegaNew = float3( 0.0f );
				}
				demVelOut[slot] = float4( velNew, 1.0f );
				demOmegaOut[slot] = float4( omegaNew, 0.0f );
			}
		}
	}

	const uint simdC = simd_sum( localContacts );
	const uint simdB = simd_sum( localBridges );
	if ( simdLane == 0u && simdGroup < 8u ) {
		tgDemC[simdGroup] = simdC;
		tgDemB[simdGroup] = simdB;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );
	if ( tid == 0u ) {
		const uint numSg = min( simdGroupCount, 8u );
		uint tgC = 0u;
		uint tgB = 0u;
		for ( uint s = 0u; s < numSg; ++s ) {
			tgC += tgDemC[s];
			tgB += tgDemB[s];
		}
		if ( tgC > 0u ) {
			atomic_fetch_add_explicit( &physStats->demContactPairs, tgC, memory_order_relaxed );
		}
		if ( tgB > 0u ) {
			atomic_fetch_add_explicit( &physStats->demCapillaryBridges, tgB, memory_order_relaxed );
		}
	}
}

kernel void frontierVfxDemApplyKernel(
	uint gid [[thread_position_in_grid]], constant FrontierSimUniforms& u [[buffer( 0 )]],
	constant FrontierPhysicsUniforms& physU [[buffer( 1 )]],
	device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 2 )]],
	device FrontierVfxParticle* particles [[buffer( 3 )]], device const uint32_t* aliveIn [[buffer( 4 )]],
	device const float4* demVelOut [[buffer( 5 )]], device const float4* demOmegaOut [[buffer( 6 )]],
	device half4* demOmegaBuf [[buffer( 7 )]], device VfxParticleOrient16* orientSideband [[buffer( 8 )]] ) {
	const uint totalActive = min( dispatchBlock->stepDispatch.activeCount, u.maxParticles );
	if ( gid >= totalActive ) {
		return;
	}
	const uint slot = aliveIn[gid];
	if ( slot >= u.maxParticles ) {
		return;
	}
	const float4 vOut = demVelOut[slot];
	if ( vOut.w < 0.5f ) {
		return;
	}
	const float subDt = max( physU.demFloorAndSubDt.w, 1e-5f );
	FrontierVfxParticle p = particles[slot];
	float3 pos = unpackParticlePos( p );
	float3 vel = vOut.xyz;
	const float r = max( unpackParticleSize( p ), 5e-4f );
	pos += vel * subDt;

	if ( ( physU.demFloorAndBoxFlags & kFrontierDemFlagFloorEnabled ) != 0u ) {
		const float minZ = physU.demFloorAndSubDt.x + r * 0.65f;
		if ( pos.z < minZ ) {
			pos.z = minZ;
			if ( vel.z < 0.0f ) {
				vel.z = -vel.z * saturate( physU.demFloorAndSubDt.z );
			}
		}
	}
	if ( ( physU.demFloorAndBoxFlags & kFrontierDemFlagBoxXYEnabled ) != 0u ) {
		const float minX = physU.pbfXsphAndBoxMin.y + r;
		const float maxX = physU.pbfXsphAndBoxMin.w - r;
		const float minY = physU.pbfXsphAndBoxMin.z + r;
		const float maxY = physU.weberParams.w - r;
		if ( pos.x < minX ) {
			pos.x = minX;
			vel.x = abs( vel.x ) * 0.2f;
		} else if ( pos.x > maxX ) {
			pos.x = maxX;
			vel.x = -abs( vel.x ) * 0.2f;
		}
		if ( pos.y < minY ) {
			pos.y = minY;
			vel.y = abs( vel.y ) * 0.2f;
		} else if ( pos.y > maxY ) {
			pos.y = maxY;
			vel.y = -abs( vel.y ) * 0.2f;
		}
	}

	p.posX = pos.x;
	p.posY = pos.y;
	p.posZ = pos.z;
	p.velXyHalf = packHalf2Bits( vel.x, vel.y );
	p.velZSizeHalf = packHalf2Bits( vel.z, r );
	particles[slot] = p;

	const float3 omega = demOmegaOut[slot].xyz;
	const bool useOrientOmega = ( ( physU.demFloorAndBoxFlags & kFrontierDemFlagUseOrientOmega ) != 0u ) &&
								( physU.hasOrientSideband != 0u );
	if ( useOrientOmega ) {
		const VfxParticleOrient16 curO = orientSideband[slot];
		const float4 nextQ = integrateQuatExpMap( unpackOrientQuat( curO ), omega, subDt );
		orientSideband[slot] = packOrient16( nextQ, omega, unpackOrientFlutter( curO ) );
	} else {
		demOmegaBuf[slot] = half4( half3( omega ), half( 0.0f ) );
	}
}

// ============================================================================
// Upgrade 3: PBF Cohesive Micro-Fluid Kernels (Over 30-Bit Morton Spatial Hash)
// ============================================================================
kernel void frontierVfxPbfPredictKernel( uint gid [[thread_position_in_grid]],
										 constant FrontierSimUniforms& u [[buffer( 0 )]],
										 constant FrontierPhysicsUniforms& physU [[buffer( 1 )]],
										 device const FrontierModuleDescriptor* modules [[buffer( 2 )]],
										 device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 3 )]],
										 device FrontierVfxParticle* particles [[buffer( 4 )]],
										 device const uint32_t* aliveIn [[buffer( 5 )]],
										 device float4* pbfOldPos [[buffer( 6 )]] ) {
	const uint totalActive = min( dispatchBlock->stepDispatch.activeCount, u.maxParticles );
	if ( gid >= totalActive ) {
		return;
	}
	const uint slot = aliveIn[gid];
	if ( slot >= u.maxParticles ) {
		return;
	}
	FrontierVfxParticle p = particles[slot];
	const uint modId = min( unpackModuleId( p.metaPack ), max( u.moduleCount, 1u ) - 1u );
	const uint pFlags = unpackParticleFlags( p.metaPack );
	const FrontierModuleDescriptor mod = modules[modId];
	if ( ( ( mod.stageMask & kFrontierModPbfMicroFluid ) == 0u ) ||
		 ( ( pFlags & kFrontierFlagStuck ) != 0u ) ) {
		pbfOldPos[slot] = float4( 0.0f, 0.0f, 0.0f, -1.0f );
		return;
	}
	const float dt = clamp( u.timeAndRtParams.x, 1e-5f, 0.5f );
	float3 pos = unpackParticlePos( p );
	float3 vel = unpackParticleVel( p );
	const float sizeM = unpackParticleSize( p );
	pbfOldPos[slot] = float4( pos, sizeM );

	if ( ( mod.stageMask & kFrontierModGravity ) != 0u ) {
		vel += mod.gravityAndDrag.xyz * dt;
	}
	if ( ( mod.stageMask & kFrontierModDrag ) != 0u && mod.gravityAndDrag.w > 0.0f ) {
		vel *= exp( -mod.gravityAndDrag.w * dt );
	}
	pos += vel * dt;

	if ( ( physU.demFloorAndBoxFlags & kFrontierDemFlagFloorEnabled ) != 0u ) {
		const float floorMinZ = physU.demFloorAndSubDt.x + max( sizeM * 0.5f, 0.002f );
		if ( pos.z < floorMinZ ) {
			pos.z = floorMinZ;
		}
	}
	if ( ( physU.demFloorAndBoxFlags & kFrontierDemFlagBoxXYEnabled ) != 0u ) {
		const float pad = max( sizeM * 0.5f, 0.002f );
		pos.x = clamp( pos.x, physU.pbfXsphAndBoxMin.y + pad, physU.pbfXsphAndBoxMin.w - pad );
		pos.y = clamp( pos.y, physU.pbfXsphAndBoxMin.z + pad, physU.weberParams.w - pad );
	}
	p.posX = pos.x;
	p.posY = pos.y;
	p.posZ = pos.z;
	p.velXyHalf = packHalf2Bits( vel.x, vel.y );
	p.velZSizeHalf = packHalf2Bits( vel.z, sizeM );
	particles[slot] = p;
}

kernel void frontierVfxPbfDensityLambdaKernel(
	uint gid [[thread_position_in_grid]], constant FrontierSimUniforms& u [[buffer( 0 )]],
	constant FrontierPhysicsUniforms& physU [[buffer( 1 )]],
	device const FrontierModuleDescriptor* modules [[buffer( 2 )]],
	device const FrontierPhysicsModuleDescriptor* physModules [[buffer( 3 )]],
	device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 4 )]],
	device const FrontierVfxParticle* particles [[buffer( 5 )]], device const uint32_t* aliveIn [[buffer( 6 )]],
	device const uint32_t* cellStart [[buffer( 7 )]], device const uint32_t* cellEnd [[buffer( 8 )]],
	device const uint32_t* sortedSlots [[buffer( 9 )]],
	device const uint32_t* sortedMortonKeys [[buffer( 10 )]],
	device float2* pbfLambdaDensity [[buffer( 11 )]] ) {
	const uint totalActive = min( dispatchBlock->stepDispatch.activeCount, u.maxParticles );
	if ( gid >= totalActive ) {
		return;
	}
	const uint slot = aliveIn[gid];
	if ( slot >= u.maxParticles ) {
		return;
	}
	const FrontierVfxParticle p = particles[slot];
	const uint modId = min( unpackModuleId( p.metaPack ), max( u.moduleCount, 1u ) - 1u );
	if ( ( modules[modId].stageMask & kFrontierModPbfMicroFluid ) == 0u ) {
		pbfLambdaDensity[slot] = float2( 0.0f );
		return;
	}
	const FrontierPhysicsModuleDescriptor pm = physModules[modId];
	const float h = max( ( pm.pbfParams.y > 1e-4f ) ? pm.pbfParams.y : physU.pbfGlobalParams.x, 0.004f );
	const float rho0 = max( ( pm.pbfParams.x > 10.0f ) ? pm.pbfParams.x : physU.pbfGlobalParams.y, 10.0f );
	const float epsCfm = max( physU.pbfGlobalParams.z, 1e-3f );
	const float pMass = 0.125f * rho0 * h * h * h;
	const float invRho0 = 1.0f / rho0;
	const float massOverRho0 = pMass * invRho0;
	const float h2 = h * h;

	const float3 posI = unpackParticlePos( p );
	float rhoI = pMass * evalPbfPoly6( 0.0f, h );
	float3 gradCi = float3( 0.0f );
	float sumGradSq = 0.0f;

	const int3 baseCell =
		mortonPosToCell( posI, physU.spatialOriginAndInvCell.xyz, physU.spatialOriginAndInvCell.w );
	for ( int dz = -1; dz <= 1; ++dz ) {
		const int cz = baseCell.z + dz;
		if ( cz < 0 || cz > int( kFrontierVfxMortonAxisMax ) ) {
			continue;
		}
		for ( int dy = -1; dy <= 1; ++dy ) {
			const int cy = baseCell.y + dy;
			if ( cy < 0 || cy > int( kFrontierVfxMortonAxisMax ) ) {
				continue;
			}
			for ( int dx = -1; dx <= 1; ++dx ) {
				const int cx = baseCell.x + dx;
				if ( cx < 0 || cx > int( kFrontierVfxMortonAxisMax ) ) {
					continue;
				}
				const uint nbMorton = mortonEncode3D10( uint( cx ), uint( cy ), uint( cz ) );
				const uint bucket =
					mortonBucketHash( nbMorton, physU.spatialHashTableMask, physU.spatialHashTableBits );
				const uint cStart = cellStart[bucket];
				if ( cStart == kFrontierVfxMortonEmptyCell ) {
					continue;
				}
				const uint cEnd = cellEnd[bucket];
				for ( uint k = cStart; k < cEnd; ++k ) {
					if ( sortedMortonKeys[k] != nbMorton ) {
						continue;
					}
					const uint nbSlot = sortedSlots[k];
					if ( nbSlot == slot || nbSlot >= u.maxParticles ) {
						continue;
					}
					const FrontierVfxParticle pj = particles[nbSlot];
					const uint nbModId = min( unpackModuleId( pj.metaPack ), max( u.moduleCount, 1u ) - 1u );
					if ( ( modules[nbModId].stageMask & kFrontierModPbfMicroFluid ) == 0u ) {
						continue;
					}
					const float3 rVec = posI - unpackParticlePos( pj );
					const float r2 = dot( rVec, rVec );
					if ( r2 >= h2 ) {
						continue;
					}
					rhoI += pMass * evalPbfPoly6( r2, h );
					const float r = sqrt( max( r2, 1e-12f ) );
					const float3 gW = rVec * evalPbfSpikyGradFactor( r, h );
					const float3 gCj = -massOverRho0 * gW;
					sumGradSq += dot( gCj, gCj );
					gradCi += massOverRho0 * gW;
				}
			}
		}
	}

	sumGradSq += dot( gradCi, gradCi );
	const float cI = max( 0.0f, rhoI * invRho0 - 1.0f );
	const float lambdaI = -cI / ( sumGradSq + epsCfm );
	pbfLambdaDensity[slot] = float2( isfinite( lambdaI ) ? lambdaI : 0.0f, isfinite( rhoI ) ? rhoI : rho0 );
}

kernel void frontierVfxPbfDeltaPosKernel(
	uint gid [[thread_position_in_grid]], constant FrontierSimUniforms& u [[buffer( 0 )]],
	constant FrontierPhysicsUniforms& physU [[buffer( 1 )]],
	device const FrontierModuleDescriptor* modules [[buffer( 2 )]],
	device const FrontierPhysicsModuleDescriptor* physModules [[buffer( 3 )]],
	device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 4 )]],
	device const FrontierVfxParticle* particles [[buffer( 5 )]], device const uint32_t* aliveIn [[buffer( 6 )]],
	device const uint32_t* cellStart [[buffer( 7 )]], device const uint32_t* cellEnd [[buffer( 8 )]],
	device const uint32_t* sortedSlots [[buffer( 9 )]],
	device const uint32_t* sortedMortonKeys [[buffer( 10 )]],
	device const float2* pbfLambdaDensity [[buffer( 11 )]], device float4* pbfDeltaPos [[buffer( 12 )]] ) {
	const uint totalActive = min( dispatchBlock->stepDispatch.activeCount, u.maxParticles );
	if ( gid >= totalActive ) {
		return;
	}
	const uint slot = aliveIn[gid];
	if ( slot >= u.maxParticles ) {
		return;
	}
	const FrontierVfxParticle p = particles[slot];
	const uint modId = min( unpackModuleId( p.metaPack ), max( u.moduleCount, 1u ) - 1u );
	if ( ( modules[modId].stageMask & kFrontierModPbfMicroFluid ) == 0u ) {
		pbfDeltaPos[slot] = float4( 0.0f );
		return;
	}
	const FrontierPhysicsModuleDescriptor pm = physModules[modId];
	const float h = max( ( pm.pbfParams.y > 1e-4f ) ? pm.pbfParams.y : physU.pbfGlobalParams.x, 0.004f );
	const float rho0 = max( ( pm.pbfParams.x > 10.0f ) ? pm.pbfParams.x : physU.pbfGlobalParams.y, 10.0f );
	const float tensileK = max( physU.pbfGlobalParams.w, 0.0f );
	const float cohesionGain = max( pm.pbfParams.w, 0.0f );
	const float pMass = 0.125f * rho0 * h * h * h;
	const float massOverRho0 = pMass / rho0;
	const float h2 = h * h;
	const float dq = 0.2f * h;
	const float invWDq = 1.0f / max( evalPbfPoly6( dq * dq, h ), 1e-8f );

	const float3 posI = unpackParticlePos( p );
	const float lambdaI = pbfLambdaDensity[slot].x;
	float3 deltaP = float3( 0.0f );

	const int3 baseCell =
		mortonPosToCell( posI, physU.spatialOriginAndInvCell.xyz, physU.spatialOriginAndInvCell.w );
	for ( int dz = -1; dz <= 1; ++dz ) {
		const int cz = baseCell.z + dz;
		if ( cz < 0 || cz > int( kFrontierVfxMortonAxisMax ) ) {
			continue;
		}
		for ( int dy = -1; dy <= 1; ++dy ) {
			const int cy = baseCell.y + dy;
			if ( cy < 0 || cy > int( kFrontierVfxMortonAxisMax ) ) {
				continue;
			}
			for ( int dx = -1; dx <= 1; ++dx ) {
				const int cx = baseCell.x + dx;
				if ( cx < 0 || cx > int( kFrontierVfxMortonAxisMax ) ) {
					continue;
				}
				const uint nbMorton = mortonEncode3D10( uint( cx ), uint( cy ), uint( cz ) );
				const uint bucket =
					mortonBucketHash( nbMorton, physU.spatialHashTableMask, physU.spatialHashTableBits );
				const uint cStart = cellStart[bucket];
				if ( cStart == kFrontierVfxMortonEmptyCell ) {
					continue;
				}
				const uint cEnd = cellEnd[bucket];
				for ( uint k = cStart; k < cEnd; ++k ) {
					if ( sortedMortonKeys[k] != nbMorton ) {
						continue;
					}
					const uint nbSlot = sortedSlots[k];
					if ( nbSlot == slot || nbSlot >= u.maxParticles ) {
						continue;
					}
					const FrontierVfxParticle pj = particles[nbSlot];
					const uint nbModId = min( unpackModuleId( pj.metaPack ), max( u.moduleCount, 1u ) - 1u );
					if ( ( modules[nbModId].stageMask & kFrontierModPbfMicroFluid ) == 0u ) {
						continue;
					}
					const float3 rVec = posI - unpackParticlePos( pj );
					const float r2 = dot( rVec, rVec );
					if ( r2 >= h2 || r2 < 1e-12f ) {
						continue;
					}
					const float r = sqrt( r2 );
					const float wRatio = evalPbfPoly6( r2, h ) * invWDq;
					const float wRatio2 = wRatio * wRatio;
					const float sCorr = -tensileK * ( wRatio2 * wRatio2 );
					const float lambdaJ = pbfLambdaDensity[nbSlot].x;
					const float3 gW = rVec * evalPbfSpikyGradFactor( r, h );
					deltaP += ( massOverRho0 * ( lambdaI + lambdaJ + sCorr ) ) * gW;

					// Outer-shell Akinci cohesion pulls splash arcs & blood droplets cleanly together.
					if ( cohesionGain > 0.0f && r > 0.52f * h ) {
						const float uShell = ( r - 0.52f * h ) / ( 0.48f * h );
						const float cohWeight = uShell * ( 1.0f - uShell ) * 4.0f;
						deltaP += -( rVec / r ) * ( cohesionGain * cohWeight * 0.015f * h );
					}
				}
			}
		}
	}

	const float maxStep = 0.35f * h;
	const float dLen = length( deltaP );
	if ( dLen > maxStep ) {
		deltaP *= ( maxStep / dLen );
	}
	if ( !all( isfinite( deltaP ) ) ) {
		deltaP = float3( 0.0f );
	}
	pbfDeltaPos[slot] = float4( deltaP, 0.0f );
}

kernel void frontierVfxPbfApplyDeltaKernel(
	uint gid [[thread_position_in_grid]], constant FrontierSimUniforms& u [[buffer( 0 )]],
	constant FrontierPhysicsUniforms& physU [[buffer( 1 )]],
	device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 2 )]],
	device FrontierVfxParticle* particles [[buffer( 3 )]], device const uint32_t* aliveIn [[buffer( 4 )]],
	device const float4* pbfDeltaPos [[buffer( 5 )]], device const float4* pbfOldPos [[buffer( 6 )]] ) {
	const uint totalActive = min( dispatchBlock->stepDispatch.activeCount, u.maxParticles );
	if ( gid >= totalActive ) {
		return;
	}
	const uint slot = aliveIn[gid];
	if ( slot >= u.maxParticles || pbfOldPos[slot].w < 0.0f ) {
		return;
	}
	FrontierVfxParticle p = particles[slot];
	float3 pos = unpackParticlePos( p ) + pbfDeltaPos[slot].xyz;
	const float sizeM = unpackParticleSize( p );
	if ( ( physU.demFloorAndBoxFlags & kFrontierDemFlagFloorEnabled ) != 0u ) {
		const float floorMinZ = physU.demFloorAndSubDt.x + max( sizeM * 0.5f, 0.002f );
		if ( pos.z < floorMinZ ) {
			pos.z = floorMinZ;
		}
	}
	if ( ( physU.demFloorAndBoxFlags & kFrontierDemFlagBoxXYEnabled ) != 0u ) {
		const float pad = max( sizeM * 0.5f, 0.002f );
		pos.x = clamp( pos.x, physU.pbfXsphAndBoxMin.y + pad, physU.pbfXsphAndBoxMin.w - pad );
		pos.y = clamp( pos.y, physU.pbfXsphAndBoxMin.z + pad, physU.weberParams.w - pad );
	}
	p.posX = pos.x;
	p.posY = pos.y;
	p.posZ = pos.z;
	particles[slot] = p;
}

kernel void frontierVfxPbfUpdateVelKernel(
	uint gid [[thread_position_in_grid]], constant FrontierSimUniforms& u [[buffer( 0 )]],
	device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 1 )]],
	device FrontierVfxParticle* particles [[buffer( 2 )]], device const uint32_t* aliveIn [[buffer( 3 )]],
	device float4* pbfOldPos [[buffer( 4 )]], device float4* pbfVelScratch [[buffer( 5 )]] ) {
	const uint totalActive = min( dispatchBlock->stepDispatch.activeCount, u.maxParticles );
	if ( gid >= totalActive ) {
		return;
	}
	const uint slot = aliveIn[gid];
	if ( slot >= u.maxParticles ) {
		return;
	}
	const float4 oldP = pbfOldPos[slot];
	if ( oldP.w < 0.0f ) {
		pbfVelScratch[slot] = float4( 0.0f );
		return;
	}
	const float invDt = 1.0f / max( u.timeAndRtParams.x, 1e-4f );
	FrontierVfxParticle p = particles[slot];
	const float3 curPos = unpackParticlePos( p );
	float3 vel = ( curPos - oldP.xyz ) * invDt;
	const float spd = length( vel );
	if ( spd > 50.0f ) {
		vel *= ( 50.0f / spd );
	}
	if ( !all( isfinite( vel ) ) ) {
		vel = float3( 0.0f );
	}
	pbfVelScratch[slot] = float4( vel, 1.0f );
	pbfOldPos[slot] = float4( curPos, 1.0f );
	p.velXyHalf = packHalf2Bits( vel.x, vel.y );
	p.velZSizeHalf = packHalf2Bits( vel.z, unpackParticleSize( p ) );
	particles[slot] = p;
}

kernel void frontierVfxPbfXsphKernel(
	uint gid [[thread_position_in_grid]], uint tid [[thread_index_in_threadgroup]],
	uint simdLane [[thread_index_in_simdgroup]], uint simdGroup [[simdgroup_index_in_threadgroup]],
	uint simdGroupCount [[simdgroups_per_threadgroup]], constant FrontierSimUniforms& u [[buffer( 0 )]],
	constant FrontierPhysicsUniforms& physU [[buffer( 1 )]],
	device const FrontierPhysicsModuleDescriptor* physModules [[buffer( 2 )]],
	device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 3 )]],
	device FrontierVfxParticle* particles [[buffer( 4 )]], device const uint32_t* aliveIn [[buffer( 5 )]],
	device const uint32_t* cellStart [[buffer( 6 )]], device const uint32_t* cellEnd [[buffer( 7 )]],
	device const uint32_t* sortedSlots [[buffer( 8 )]], device const uint32_t* sortedMortonKeys [[buffer( 9 )]],
	device const float2* pbfLambdaDensity [[buffer( 10 )]], device const float4* pbfVelScratch [[buffer( 11 )]],
	device const float4* pbfCurPosSnapshot [[buffer( 12 )]],
	device const VfxParticleThermo8* thermoSideband [[buffer( 13 )]],
	device fvfx_metal::FrontierPhysicsStatsAtomic* physStats [[buffer( 14 )]] ) {
	threadgroup uint tgPbfAct[8];
	const uint totalActive = min( dispatchBlock->stepDispatch.activeCount, u.maxParticles );
	uint isActivePbf = 0u;

	if ( gid < totalActive ) {
		const uint slot = aliveIn[gid];
		if ( slot < u.maxParticles && pbfVelScratch[slot].w > 0.5f ) {
			isActivePbf = 1u;
			FrontierVfxParticle p = particles[slot];
			const uint modId = min( unpackModuleId( p.metaPack ), max( u.moduleCount, 1u ) - 1u );
			const FrontierPhysicsModuleDescriptor pm = physModules[modId];
			const float h =
				max( ( pm.pbfParams.y > 1e-4f ) ? pm.pbfParams.y : physU.pbfGlobalParams.x, 0.004f );
			const float rho0 =
				max( ( pm.pbfParams.x > 10.0f ) ? pm.pbfParams.x : physU.pbfGlobalParams.y, 10.0f );
			float cXsph =
				clamp( ( pm.pbfParams.z > 0.0f ) ? pm.pbfParams.z : physU.pbfXsphAndBoxMin.x, 0.0f, 0.75f );
			if ( physU.hasThermoSideband != 0u ) {
				const float gelFrac = 1.0f - unpackThermoLiquidFraction( thermoSideband[slot] );
				cXsph = clamp( mix( cXsph, 0.65f, gelFrac ), 0.0f, 0.75f );
			}
			const float pMass = 0.125f * rho0 * h * h * h;
			const float h2 = h * h;
			const float3 posI = pbfCurPosSnapshot[slot].xyz;
			const float3 velI = pbfVelScratch[slot].xyz;
			float3 xsphDelta = float3( 0.0f );

			const int3 baseCell =
				mortonPosToCell( posI, physU.spatialOriginAndInvCell.xyz, physU.spatialOriginAndInvCell.w );
			for ( int dz = -1; dz <= 1; ++dz ) {
				const int cz = baseCell.z + dz;
				if ( cz < 0 || cz > int( kFrontierVfxMortonAxisMax ) ) {
					continue;
				}
				for ( int dy = -1; dy <= 1; ++dy ) {
					const int cy = baseCell.y + dy;
					if ( cy < 0 || cy > int( kFrontierVfxMortonAxisMax ) ) {
						continue;
					}
					for ( int dx = -1; dx <= 1; ++dx ) {
						const int cx = baseCell.x + dx;
						if ( cx < 0 || cx > int( kFrontierVfxMortonAxisMax ) ) {
							continue;
						}
						const uint nbMorton = mortonEncode3D10( uint( cx ), uint( cy ), uint( cz ) );
						const uint bucket = mortonBucketHash( nbMorton, physU.spatialHashTableMask,
															  physU.spatialHashTableBits );
						const uint cStart = cellStart[bucket];
						if ( cStart == kFrontierVfxMortonEmptyCell ) {
							continue;
						}
						const uint cEnd = cellEnd[bucket];
						for ( uint k = cStart; k < cEnd; ++k ) {
							if ( sortedMortonKeys[k] != nbMorton ) {
								continue;
							}
							const uint nbSlot = sortedSlots[k];
							if ( nbSlot == slot || nbSlot >= u.maxParticles ||
								 pbfVelScratch[nbSlot].w < 0.5f ) {
								continue;
							}
							const float3 rVec = posI - pbfCurPosSnapshot[nbSlot].xyz;
							const float r2 = dot( rVec, rVec );
							if ( r2 >= h2 ) {
								continue;
							}
							const float rhoJ = max( pbfLambdaDensity[nbSlot].y, 0.2f * rho0 );
							const float w = ( pMass / rhoJ ) * evalPbfPoly6( r2, h );
							xsphDelta += ( pbfVelScratch[nbSlot].xyz - velI ) * w;
						}
					}
				}
			}
			const float3 velFinal = velI + xsphDelta * cXsph;
			if ( all( isfinite( velFinal ) ) ) {
				p.velXyHalf = packHalf2Bits( velFinal.x, velFinal.y );
				p.velZSizeHalf = packHalf2Bits( velFinal.z, unpackParticleSize( p ) );
				particles[slot] = p;
			}
		}
	}

	const uint simdAct = simd_sum( isActivePbf );
	if ( simdLane == 0u && simdGroup < 8u ) {
		tgPbfAct[simdGroup] = simdAct;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );
	if ( tid == 0u ) {
		const uint numSg = min( simdGroupCount, 8u );
		uint tgAct = 0u;
		for ( uint s = 0u; s < numSg; ++s ) {
			tgAct += tgPbfAct[s];
		}
		if ( tgAct > 0u ) {
			atomic_fetch_add_explicit( &physStats->pbfActiveParticles, tgAct, memory_order_relaxed );
		}
	}
}

// ============================================================================
// Upgrade 6A: Lock-Free Low-Weber Droplet Coalescence (2 Race-Free Passes)
// ============================================================================
kernel void frontierVfxWeberMatchKernel(
	uint gid [[thread_position_in_grid]], constant FrontierSimUniforms& u [[buffer( 0 )]],
	constant FrontierPhysicsUniforms& physU [[buffer( 1 )]],
	device const FrontierModuleDescriptor* modules [[buffer( 2 )]],
	device const FrontierPhysicsModuleDescriptor* physModules [[buffer( 3 )]],
	device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 4 )]],
	device const FrontierVfxParticle* particles [[buffer( 5 )]], device const uint32_t* aliveIn [[buffer( 6 )]],
	device const uint32_t* cellStart [[buffer( 7 )]], device const uint32_t* cellEnd [[buffer( 8 )]],
	device const uint32_t* sortedSlots [[buffer( 9 )]],
	device const uint32_t* sortedMortonKeys [[buffer( 10 )]],
	device atomic_uint* coalesceClaim [[buffer( 11 )]], device uint32_t* coalescePartner [[buffer( 12 )]] ) {
	const uint totalActive = min( dispatchBlock->stepDispatch.activeCount, u.maxParticles );
	if ( gid >= totalActive ) {
		return;
	}
	const uint slot = aliveIn[gid];
	if ( slot >= u.maxParticles ) {
		return;
	}
	const FrontierVfxParticle pI = particles[slot];
	const uint modId = min( unpackModuleId( pI.metaPack ), max( u.moduleCount, 1u ) - 1u );
	if ( ( modules[modId].stageMask & kFrontierModWeberBreakup ) == 0u ) {
		return;
	}
	const FrontierPhysicsModuleDescriptor pm = physModules[modId];
	const float rhoLiq = max( pm.pbfParams.x, 100.0f );
	const float sigma = ( pm.demCapillary.y > 1e-5f ) ? pm.demCapillary.y : kFrontierVfxWaterSurfaceTensionNm;
	const float weCoalCrit = max( physU.weberParams.y, 0.1f );

	const float3 posI = unpackParticlePos( pI );
	const float3 velI = unpackParticleVel( pI );
	const float rI = max( unpackParticleSize( pI ), 1e-4f );
	const int3 baseCell =
		mortonPosToCell( posI, physU.spatialOriginAndInvCell.xyz, physU.spatialOriginAndInvCell.w );

	for ( int dz = -1; dz <= 1; ++dz ) {
		const int cz = baseCell.z + dz;
		if ( cz < 0 || cz > int( kFrontierVfxMortonAxisMax ) ) {
			continue;
		}
		for ( int dy = -1; dy <= 1; ++dy ) {
			const int cy = baseCell.y + dy;
			if ( cy < 0 || cy > int( kFrontierVfxMortonAxisMax ) ) {
				continue;
			}
			for ( int dx = -1; dx <= 1; ++dx ) {
				const int cx = baseCell.x + dx;
				if ( cx < 0 || cx > int( kFrontierVfxMortonAxisMax ) ) {
					continue;
				}
				const uint nbMorton = mortonEncode3D10( uint( cx ), uint( cy ), uint( cz ) );
				const uint bucket =
					mortonBucketHash( nbMorton, physU.spatialHashTableMask, physU.spatialHashTableBits );
				const uint cStart = cellStart[bucket];
				if ( cStart == kFrontierVfxMortonEmptyCell ) {
					continue;
				}
				const uint cEnd = cellEnd[bucket];
				for ( uint k = cStart; k < cEnd; ++k ) {
					if ( sortedMortonKeys[k] != nbMorton ) {
						continue;
					}
					const uint nbSlot = sortedSlots[k];
					if ( nbSlot == slot || nbSlot >= u.maxParticles ) {
						continue;
					}
					const FrontierVfxParticle pJ = particles[nbSlot];
					const uint nbModId = min( unpackModuleId( pJ.metaPack ), max( u.moduleCount, 1u ) - 1u );
					if ( nbModId != modId ) {
						continue;
					}
					const float rJ = max( unpackParticleSize( pJ ), 1e-4f );
					if ( !( rI > rJ || ( rI == rJ && slot < nbSlot ) ) ) {
						continue;
					}
					const float3 dPos = posI - unpackParticlePos( pJ );
					const float rSum = ( rI + rJ ) * 1.05f;
					const float dist2 = dot( dPos, dPos );
					if ( dist2 > rSum * rSum ) {
						continue;
					}
					const float3 vRel = velI - unpackParticleVel( pJ );
					if ( dot( vRel, dPos ) > 0.05f * rSum ) {
						continue;
					}
					const float weColl = evalWeberNumber( rhoLiq, length( vRel ), 2.0f * min( rI, rJ ), sigma );
					if ( weColl > weCoalCrit ) {
						continue;
					}
					if ( !fvfx_metal::tryClaimCoalesce( &coalesceClaim[slot], 1u ) ) {
						return;
					}
					if ( fvfx_metal::tryClaimCoalesce( &coalesceClaim[nbSlot], 2u ) ) {
						coalescePartner[slot] = nbSlot;
						return;
					}
					atomic_store_explicit( &coalesceClaim[slot], 0u, memory_order_relaxed );
				}
			}
		}
	}
}

kernel void frontierVfxWeberApplyKernel(
	uint gid [[thread_position_in_grid]], uint tid [[thread_index_in_threadgroup]],
	uint simdLane [[thread_index_in_simdgroup]], uint simdGroup [[simdgroup_index_in_threadgroup]],
	uint simdGroupCount [[simdgroups_per_threadgroup]], constant FrontierSimUniforms& u [[buffer( 0 )]],
	constant FrontierPhysicsUniforms& physU [[buffer( 1 )]],
	device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 2 )]],
	device FrontierVfxParticle* particles [[buffer( 3 )]], device const uint32_t* aliveIn [[buffer( 4 )]],
	device const uint32_t* coalesceClaim [[buffer( 5 )]],
	device const uint32_t* coalescePartner [[buffer( 6 )]],
	device VfxParticleThermo8* thermoSideband [[buffer( 7 )]],
	device fvfx_metal::FrontierPhysicsStatsAtomic* physStats [[buffer( 8 )]] ) {
	threadgroup uint tgWeberM[8];
	const uint totalActive = min( dispatchBlock->stepDispatch.activeCount, u.maxParticles );
	uint mergedNow = 0u;

	if ( gid < totalActive ) {
		const uint slot = aliveIn[gid];
		if ( slot < u.maxParticles && coalesceClaim[slot] == 1u ) {
			const uint nbSlot = coalescePartner[slot];
			if ( nbSlot < u.maxParticles && nbSlot != slot ) {
				FrontierVfxParticle pI = particles[slot];
				const FrontierVfxParticle pJ = particles[nbSlot];
				const float rI = max( unpackParticleSize( pI ), 1e-4f );
				const float rJ = max( unpackParticleSize( pJ ), 1e-4f );
				const float mI = rI * rI * rI;
				const float mJ = rJ * rJ * rJ;
				const float mTot = max( mI + mJ, 1e-18f );
				const float rNew = pow( mTot, 1.0f / 3.0f );
				const float3 posNew = ( unpackParticlePos( pI ) * mI + unpackParticlePos( pJ ) * mJ ) / mTot;
				const float3 velNew = ( unpackParticleVel( pI ) * mI + unpackParticleVel( pJ ) * mJ ) / mTot;

				pI.posX = posNew.x;
				pI.posY = posNew.y;
				pI.posZ = posNew.z;
				pI.velXyHalf = packHalf2Bits( velNew.x, velNew.y );
				pI.velZSizeHalf = packHalf2Bits( velNew.z, rNew );
				particles[slot] = pI;

				if ( physU.hasThermoSideband != 0u ) {
					const VfxParticleThermo8 tI = thermoSideband[slot];
					const VfxParticleThermo8 tJ = thermoSideband[nbSlot];
					const float tempNew =
						( unpackThermoTempK( tI ) * mI + unpackThermoTempK( tJ ) * mJ ) / mTot;
					const float liqNew =
						( unpackThermoLiquidFraction( tI ) * mI + unpackThermoLiquidFraction( tJ ) * mJ ) /
						mTot;
					thermoSideband[slot] = packThermo8( tempNew, liqNew, rNew, unpackThermoSpeciesId( tI ),
														unpackThermoFlags( tI ) );
				}
				mergedNow = 1u;
			}
		}
	}

	const uint simdM = simd_sum( mergedNow );
	if ( simdLane == 0u && simdGroup < 8u ) {
		tgWeberM[simdGroup] = simdM;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );
	if ( tid == 0u ) {
		const uint numSg = min( simdGroupCount, 8u );
		uint tgM = 0u;
		for ( uint s = 0u; s < numSg; ++s ) {
			tgM += tgWeberM[s];
		}
		if ( tgM > 0u ) {
			atomic_fetch_add_explicit( &physStats->weberCoalescedCount, tgM, memory_order_relaxed );
		}
	}
}

// ============================================================================
// Kernel 5: Specialized Stackable Module Step + Two-Way Fluid/Aero Coupling +
//           Metal Hardware RT Collision + Atomic Sub-Emit + SIMD Compaction
// ============================================================================
kernel void frontierVfxStepCompactKernel(
	uint gid [[thread_position_in_grid]], uint tid [[thread_index_in_threadgroup]],
	uint simdLane [[thread_index_in_simdgroup]], uint simdGroup [[simdgroup_index_in_threadgroup]],
	uint simdGroupCount [[simdgroups_per_threadgroup]], constant FrontierSimUniforms& u [[buffer( 0 )]],
	device const FrontierModuleDescriptor* modules [[buffer( 1 )]],
	device const FrontierStepDispatchBlock* dispatchBlock [[buffer( 2 )]],
	device FrontierVfxParticle* particles [[buffer( 3 )]], device const uint32_t* aliveIn [[buffer( 4 )]],
	device uint32_t* aliveOut [[buffer( 5 )]],
	device fvfx_metal::FrontierFreeListHeaderAtomic* freeHdr [[buffer( 6 )]],
	device const uint32_t* freeList [[buffer( 7 )]], device uint32_t* deadScratch [[buffer( 8 )]],
	device fvfx_metal::FrontierDrawIndexedIndirectArgsAtomic* nextDrawArgs [[buffer( 9 )]],
	device fvfx_metal::FrontierSimStatsAtomic* stats [[buffer( 10 )]],
	device const uint32_t* fluidBrickTable [[buffer( 11 )]],
	device const half4* fluidVelDivPool [[buffer( 12 )]], device atomic_int* fluidFeedbackMom [[buffer( 13 )]],
	device const FrontierAeroVortex* aeroVortices [[buffer( 14 )]],
	device const FrontierAeroShockwave* aeroShockwaves [[buffer( 16 )]],
	device const FrontierRtTriangleSurface* rtTriSurfaces [[buffer( 19 )]],
	raytracing::instance_acceleration_structure rtScene [[buffer( 20 )]],
	constant FrontierPhysicsUniforms& physU [[buffer( 21 )]],
	device const FrontierPhysicsModuleDescriptor* physModules [[buffer( 22 )]],
	device VfxParticleThermo8* thermoSideband [[buffer( 23 )]],
	device VfxParticleOrient16* orientSideband [[buffer( 25 )]],
	device SurfaceDepositEventGpu* depositRing [[buffer( 26 )]],
	device fvfx_metal::FrontierDepositRingHeaderAtomic* depositHdr [[buffer( 27 )]],
	device FrontierSurfaceDepositContactGpu* depositContacts [[buffer( 28 )]],
	device fvfx_metal::FrontierPhysicsStatsAtomic* physStats [[buffer( 29 )]],
	device const uint32_t* coalesceClaim [[buffer( 30 )]] ) {

	threadgroup FrontierAeroVortex aeroTile[fvfx_metal::kAeroTileSize];
	threadgroup FrontierAeroShockwave tgShockTile[32];
	threadgroup float3 tgMinPosSg[8];
	threadgroup float3 tgMaxPosSg[8];
	threadgroup uint tgAnyAeroSg[8];
	threadgroup uint tgShockCount;
	threadgroup atomic_uint tgFbKey[32];
	threadgroup atomic_int tgFbX[32];
	threadgroup atomic_int tgFbY[32];
	threadgroup atomic_int tgFbZ[32];
	threadgroup atomic_int tgFbC[32];
	threadgroup uint tgSimdWeber[8];
	threadgroup uint tgSimdDep[8];
	threadgroup uint tgSimdSub[8];
	threadgroup uint tgSimdAlive[8];
	threadgroup uint tgSimdDead[8];
	threadgroup uint tgSimdStats[7][8];
	threadgroup uint tgBases[4]; // reused sequentially across TG-batched reservations & compaction

	const uint numSg = min( simdGroupCount, 8u );
	const uint totalActive = min( dispatchBlock->stepDispatch.activeCount, u.maxParticles );
	const float dt = clamp( u.timeAndRtParams.x, 0.0f, 0.5f );
	const float simTimeS = u.timeAndRtParams.y;
	const float contactOffset = max( u.timeAndRtParams.z, 1e-4f );
	const float minSubEmitSpeed = u.timeAndRtParams.w;

	const bool validSlot = ( gid < totalActive );
	uint32_t slot = 0u;
	bool alive = false;
	bool collided = false;
	bool stuckNow = false;
	bool fluidCoupled = false;
	bool aeroCoupled = false;
	bool evaporatedNow = false;
	bool ignitedNow = false;
	bool weberBreakupNow = false;
	uint tid0Overflow = 0u;
	uint tid0DepCount = 0u;

	uint32_t fbBrick = kFrontierVfxVdbEmptyBrick;
	int3 fbMomFixed = int3( 0 );

	bool wantDeposit = false;
	SurfaceDepositEventGpu pendingDepEv{};
	FrontierSurfaceDepositContactGpu pendingDepContact{};

	uint subEmitWant = 0u;
	uint subEmitTriIdx = 0u;
	float3 subEmitWorldN = float3( 0.0f, 0.0f, 1.0f );
	float3 subEmitContactPos = float3( 0.0f );
	float3 subEmitReflVel = float3( 0.0f );

	FrontierVfxParticle p{};
	FrontierModuleDescriptor mod{};
	FrontierPhysicsModuleDescriptor pm{};
	float3 pos = float3( 0.0f );
	float3 vel = float3( 0.0f );
	float sizeM = 0.05f;
	float nextAgeNorm = 1.0f;
	float maxLifeS = 1.0f;
	uint32_t modId = 0u;
	uint32_t pFlags = 0u;
	float rotRad = 0.0f;

	// Opt-in sideband registers (dead-code eliminated when respective function constants are false).
	float thermoTempK = 293.15f;
	float thermoLiqFrac = 1.0f;
	float thermoRadiusM = 0.05f;
	uint32_t thermoSpeciesId = 0u;
	uint32_t thermoFlags = 0u;
	bool thermoLoaded = false;

	float4 orientQ = float4( 0.0f, 0.0f, 0.0f, 1.0f );
	float3 orientOmega = float3( 0.0f );
	float orientFlutter = 0.0f;
	bool orientLoaded = false;

	if ( validSlot ) {
		slot = aliveIn[gid];
		if ( slot < u.maxParticles ) {
			const bool absorbedByCoalesce =
				kEnableWeberBreakup && ( physU.spatialHashTableSize > 0u ) && ( coalesceClaim[slot] == 2u );
			if ( !absorbedByCoalesce ) {
				p = particles[slot];
				pos = unpackParticlePos( p );
				vel = unpackParticleVel( p );
				sizeM = unpackParticleSize( p );
				maxLifeS = max( unpackMaxLifeS( p.ageLifePack ), 1e-4f );
				const float curAgeNorm = unpackAgeNorm( p.ageLifePack );
				nextAgeNorm = curAgeNorm + ( dt / maxLifeS );
				modId = min( unpackModuleId( p.metaPack ), max( u.moduleCount, 1u ) - 1u );
				pFlags = unpackParticleFlags( p.metaPack );
				rotRad = unpackRotRad( p.metaPack );
				mod = modules[modId];

				if ( nextAgeNorm < 1.0f && all( isfinite( pos ) ) && all( isfinite( vel ) ) ) {
					alive = true;
				}
				if ( alive && ( kEnableThermoPhase || kEnableOrientFlutter || kEnableWeberBreakup ||
								kEnableSurfaceDeposit || kEnableDemGranular || kEnablePbfMicroFluid ) ) {
					pm = physModules[modId];
				}
				if ( alive && kEnableThermoPhase ) {
					const VfxParticleThermo8 t8 = thermoSideband[slot];
					thermoTempK = unpackThermoTempK( t8 );
					thermoLiqFrac = unpackThermoLiquidFraction( t8 );
					thermoRadiusM = unpackThermoRadiusM( t8 );
					thermoSpeciesId = unpackThermoSpeciesId( t8 );
					thermoFlags = unpackThermoFlags( t8 );
					if ( !isfinite( thermoTempK ) || thermoTempK < 1.0f ) {
						thermoTempK = physU.thermoAmbientParams.x;
					}
					if ( !isfinite( thermoRadiusM ) || thermoRadiusM <= 0.0f ) {
						thermoRadiusM = sizeM;
					}
					thermoLoaded = true;
				}
				if ( alive && kEnableOrientFlutter ) {
					const VfxParticleOrient16 o16 = orientSideband[slot];
					orientQ = unpackOrientQuat( o16 );
					orientOmega = unpackOrientOmega( o16 );
					orientFlutter = unpackOrientFlutter( o16 );
					if ( !all( isfinite( orientOmega ) ) ) {
						orientOmega = float3( 0.0f );
					}
					if ( !isfinite( orientFlutter ) ) {
						orientFlutter = 0.0f;
					}
					orientLoaded = true;
				}
			}
		}
	}

	const bool isStuck = ( ( pFlags & kFrontierFlagStuck ) != 0u );
	const bool canSim = alive && !isStuck;
	const bool handledByDem = kEnableDemGranular && ( ( mod.stageMask & kFrontierModDemGranular ) != 0u );
	const bool handledByPbf = kEnablePbfMicroFluid && ( ( mod.stageMask & kFrontierModPbfMicroFluid ) != 0u );
	const bool handledByContinuum = handledByDem || handledByPbf;

	// ---- Uniform Threadgroup-Tiled AeroVortexField Biot-Savart Evaluation ----
	float3 aeroVortexVel = float3( 0.0f );
	if ( kEnableAeroFieldCoupling && u.aeroVortexCount > 0u ) {
		const bool wantsAero = canSim && ( ( mod.stageMask & kFrontierModAeroFieldCoupling ) != 0u );
		for ( uint tileBase = 0u; tileBase < u.aeroVortexCount; tileBase += fvfx_metal::kAeroTileSize ) {
			if ( tid < fvfx_metal::kAeroTileSize ) {
				const uint vIdx = tileBase + tid;
				if ( vIdx < u.aeroVortexCount ) {
					aeroTile[tid] = aeroVortices[vIdx];
				} else {
					aeroTile[tid].velAndLifetimeS.w = 0.0f;
				}
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );

			if ( wantsAero ) {
				const uint tileCnt = min( fvfx_metal::kAeroTileSize, u.aeroVortexCount - tileBase );
				for ( uint j = 0u; j < tileCnt; ++j ) {
					const FrontierAeroVortex vp = aeroTile[j];
					if ( vp.velAndLifetimeS.w <= 0.0f ) {
						continue;
					}
					aeroVortexVel +=
						fvfx_metal::evalBiotSavart( pos, vp.posAndCoreRadiusM.xyz, vp.strengthAndAgeS.xyz,
													max( vp.posAndCoreRadiusM.w, 0.02f ) );
				}
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	}

	// ---- Uniform Threadgroup-Tiled & World-AABB-Culled AeroShockwave Evaluation ----
	float3 aeroShockVel = float3( 0.0f );
	if ( kEnableAeroFieldCoupling && u.aeroShockwaveCount > 0u ) {
		const bool wantsShock =
			canSim && !handledByContinuum && ( ( mod.stageMask & kFrontierModAeroFieldCoupling ) != 0u );
		const float3 pMinLane = wantsShock ? pos : float3( 1e30f );
		const float3 pMaxLane = wantsShock ? pos : float3( -1e30f );
		const float3 sgMin = float3( simd_min( pMinLane.x ), simd_min( pMinLane.y ), simd_min( pMinLane.z ) );
		const float3 sgMax = float3( simd_max( pMaxLane.x ), simd_max( pMaxLane.y ), simd_max( pMaxLane.z ) );
		const uint sgAny = simd_any( wantsShock ) ? 1u : 0u;
		if ( simdLane == 0u && simdGroup < 8u ) {
			tgMinPosSg[simdGroup] = sgMin;
			tgMaxPosSg[simdGroup] = sgMax;
			tgAnyAeroSg[simdGroup] = sgAny;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		uint tgAnyShock = 0u;
		float3 tgMinPos = float3( 1e30f );
		float3 tgMaxPos = float3( -1e30f );
		for ( uint s = 0u; s < numSg; ++s ) {
			if ( tgAnyAeroSg[s] != 0u ) {
				tgAnyShock = 1u;
				tgMinPos = min( tgMinPos, tgMinPosSg[s] );
				tgMaxPos = max( tgMaxPos, tgMaxPosSg[s] );
			}
		}

		if ( tgAnyShock != 0u ) {
			for ( uint sBase = 0u; sBase < u.aeroShockwaveCount; sBase += 32u ) {
				if ( simdGroup == 0u ) {
					const uint sIdx = sBase + simdLane;
					bool keep = false;
					FrontierAeroShockwave sw{};
					if ( sIdx < u.aeroShockwaveCount && simdLane < 32u ) {
						sw = aeroShockwaves[sIdx];
						if ( sw.radiiAndActive.z > 0.0f ) {
							const float elapsed = simTimeS - sw.originAndBirthTimeS.w;
							if ( elapsed >= 0.0f ) {
								const float cShock = max( 10.0f, sw.peakPressureAndTiming.w );
								const float rOuter = min( sw.radiiAndActive.y, elapsed * cShock ) + 1e-3f;
								const float tPos = max( 1e-4f, sw.peakPressureAndTiming.y );
								const float rInner = max( 0.0f, ( elapsed - 12.001f * tPos ) * cShock );
								if ( rOuter >= 0.0f && rInner <= rOuter ) {
									const float3 swOrg = sw.originAndBirthTimeS.xyz;
									const float3 closest = clamp( swOrg, tgMinPos, tgMaxPos );
									const float3 delta = swOrg - closest;
									if ( dot( delta, delta ) <= rOuter * rOuter ) {
										keep = true;
									}
								}
							}
						}
					}
					const uint compactIdx = simd_prefix_exclusive_sum( keep ? 1u : 0u );
					const uint tileKeepCnt = simd_sum( keep ? 1u : 0u );
					if ( keep ) {
						tgShockTile[compactIdx] = sw;
					}
					if ( simdLane == 0u ) {
						tgShockCount = tileKeepCnt;
					}
				}
				threadgroup_barrier( mem_flags::mem_threadgroup );

				const uint tileCnt = tgShockCount;
				if ( wantsShock && tileCnt > 0u ) {
					for ( uint j = 0u; j < tileCnt; ++j ) {
						aeroShockVel += fvfx_metal::evalFriedlanderShockVel( pos, simTimeS, tgShockTile[j],
																			 u.aeroEnvParams.x );
					}
				}
				threadgroup_barrier( mem_flags::mem_threadgroup );
			}
		}
	}

	if ( canSim ) {
		if ( !handledByContinuum ) {
			float3 accel = float3( 0.0f );

			// Stage 0: Gravity (compile-time eliminated when kEnableGravity == false)
			if ( kEnableGravity && ( ( mod.stageMask & kFrontierModGravity ) != 0u ) ) {
				accel += mod.gravityAndDrag.xyz;
			}

			// Stage 2: Divergence-Free 3D Curl Turbulence
			if ( kEnableCurlTurbulence && ( ( mod.stageMask & kFrontierModCurlTurbulence ) != 0u ) ) {
				const float amp = mod.curlAndVortex.x;
				if ( abs( amp ) > 1e-5f ) {
					accel += fvfx_metal::sampleAnalyticalCurlNoise( pos, mod.curlAndVortex.y,
																	u.ambientWindAndCurlT.w ) *
							 amp;
				}
			}

			// Stage 3: Local Vortex Swirl Module
			if ( kEnableVortexSwirl && ( ( mod.stageMask & kFrontierModVortexSwirl ) != 0u ) ) {
				const float strength = mod.curlAndVortex.z;
				if ( abs( strength ) > 1e-5f ) {
					const float3 r = pos - mod.vortexCenterAndGain.xyz;
					const float coreR = max( mod.curlAndVortex.w, 0.05f );
					const float r2 = dot( r.xy, r.xy ) + coreR * coreR;
					const float3 tangent = float3( -r.y, r.x, 0.0f );
					accel += tangent * ( strength / r2 );
				}
			}

			// Stage 7: Two-Way SparseFluidVdb 8x8x8 Brick Coupling
			if ( kEnableFluidVdbCoupling && ( ( mod.stageMask & kFrontierModFluidVdbCoupling ) != 0u ) ) {
				float4 fluidVelDiv = float4( 0.0f );
				uint32_t brickSlot = kFrontierVfxVdbEmptyBrick;
				if ( fvfx_metal::sampleSparseFluidVdb( fluidBrickTable, fluidVelDivPool, pos, u, fluidVelDiv,
													   brickSlot ) ) {
					const float gain = max( mod.vortexCenterAndGain.w, 0.0f );
					const float3 vFluid = fluidVelDiv.xyz;
					accel += ( vFluid - vel ) * gain;
					fluidCoupled = true;

					// Newton's 3rd law two-way particle -> fluid momentum deposit (staged for TG-SRAM coalescing)
					if ( u.hasFluidFeedback != 0u && brickSlot < u.fluidMaxFeedbackBricks &&
						 brickSlot != 0xFFFFFFFFu && mod.subEmitParams.w > 0.0f ) {
						const float3 reactMom = ( vel - vFluid ) * ( gain * dt * mod.subEmitParams.w );
						const float scale = u.aeroEnvParams.z;
						fbBrick = brickSlot;
						fbMomFixed = int3( int( round( reactMom.x * scale ) ), int( round( reactMom.y * scale ) ),
										   int( round( reactMom.z * scale ) ) );
					}
				}
			}

			// Stage 8: AeroVortexField Biot-Savart + Compressible Friedlander Shockwave Coupling
			if ( kEnableAeroFieldCoupling && ( ( mod.stageMask & kFrontierModAeroFieldCoupling ) != 0u ) ) {
				const float3 totalAirVel = u.ambientWindAndCurlT.xyz + aeroVortexVel + aeroShockVel;
				if ( dot( totalAirVel, totalAirVel ) > 1e-10f ) {
					const float gain = max( mod.vortexCenterAndGain.w, 0.0f );
					accel += ( totalAirVel - vel ) * gain;
					aeroCoupled = true;
				}
			}

			// Integrate velocity + optional exponential Drag stage
			vel += accel * dt;
			if ( kEnableDrag && ( ( mod.stageMask & kFrontierModDrag ) != 0u ) ) {
				const float drag = max( mod.gravityAndDrag.w, 0.0f );
				if ( drag > 0.0f ) {
					vel *= exp( -drag * dt );
				}
			}
		}

		// Stage 12: Opt-in 8-Byte Thermodynamic Phase-Change Sideband (d^2 Evap + T^4 Ember + Coagulation)
		if ( kEnableThermoPhase && thermoLoaded && ( ( mod.stageMask & kFrontierModThermoPhase ) != 0u ) ) {
			const float3 airVel = u.ambientWindAndCurlT.xyz + aeroVortexVel;
			const float relAirSpd = length( vel - airVel );
			const float ambTempK = physU.thermoAmbientParams.x;
			const float ambRh = saturate( physU.thermoAmbientParams.y );

			if ( ( ( thermoFlags & kFrontierThermoDropletEvap ) != 0u ) && thermoLiqFrac > 1e-4f ) {
				const float reNum = ( u.aeroEnvParams.x * relAirSpd * ( 2.0f * max( thermoRadiusM, 1e-5f ) ) ) /
									kFrontierVfxAirViscosityPaS;
				const float convBoost = 1.0f + 0.3f * sqrt( max( reNum, 0.0f ) );
				const float dryDrive = max( 0.05f, 1.0f - ambRh );
				const float kEvapEff =
					max( pm.thermoEvap.x, 0.0f ) * max( pm.thermoEvap.y, 0.01f ) * dryDrive * convBoost;
				const float rNew = evalDropletD2EvapRadius( thermoRadiusM, kEvapEff, dt );
				const float evapFrac = max( 0.0f, thermoRadiusM - rNew ) / max( thermoRadiusM, 1e-5f );
				thermoTempK = max( ambTempK - 8.0f, thermoTempK - 12.0f * evapFrac );
				thermoRadiusM = rNew;
				sizeM = max( rNew, 1e-5f );
				if ( rNew <= physU.thermoAmbientParams.w ) {
					thermoLiqFrac = 0.0f;
					alive = false;
					evaporatedNow = true;
				}
			}

			if ( alive && ( ( thermoFlags & kFrontierThermoEmberRadiative ) != 0u ) ) {
				const float hConv = 18.0f + 12.0f * sqrt( relAirSpd );
				thermoTempK = evalEmberStefanBoltzmannTempK(
					thermoTempK, ambTempK, max( thermoRadiusM, 2e-4f ), max( pm.orientTorque.w, 100.0f ),
					max( pm.thermoEmber.y, 200.0f ), clamp( pm.thermoEmber.x, 0.01f, 1.0f ), hConv, dt );
			}

			if ( alive && ( ( thermoFlags & kFrontierThermoCoagulating ) != 0u ) ) {
				const float tC = clamp( thermoTempK - kFrontierVfxZeroCelsiusK, -40.0f, 120.0f );
				const float fTemp = exp( 0.06931472f * clamp( tC - 20.0f, -35.0f, 60.0f ) );
				if ( pm.thermoEvap.z > 0.0f ) {
					thermoLiqFrac *= exp( -pm.thermoEvap.z * fTemp * dt );
				}
				if ( thermoTempK < pm.thermoEvap.w ) {
					thermoLiqFrac *= exp( -2.5f * dt );
				}
				thermoLiqFrac = saturate( thermoLiqFrac );
				const float gelFrac = 1.0f - thermoLiqFrac;
				const float gelDen = max( 1.0f - 0.92f * gelFrac, 0.08f );
				const float gelDrag = min( 0.5f / ( gelDen * gelDen ), 30.0f );
				vel *= exp( -gelDrag * dt * gelFrac );
			}
		}

		// Stage 13: Opt-in 16-Byte Oriented Flutter / Spin Sideband (Anisotropic Drag + Lift + Tumble)
		if ( alive && kEnableOrientFlutter && orientLoaded && !handledByDem &&
			 ( ( mod.stageMask & kFrontierModOrientFlutter ) != 0u ) ) {
			const float3 nBody = quatRotate( orientQ, float3( 0.0f, 0.0f, 1.0f ) );
			const float3 vRel = vel - ( u.ambientWindAndCurlT.xyz + aeroVortexVel );
			const float spd = length( vRel );
			if ( spd > 1e-4f ) {
				const float3 vHat = vRel / spd;
				const float sAlpha = dot( nBody, vHat );
				const float solidRho = max( pm.orientTorque.w, 50.0f );
				const float effThick = max( sizeM * 0.05f, 2e-4f );
				const float areaOverMass = 1.0f / max( solidRho * effThick, 0.02f );
				const float dynQ = 0.5f * u.aeroEnvParams.x * areaOverMass * spd;

				const float3 vNorm = nBody * dot( vRel, nBody );
				const float3 vTang = vRel - vNorm;
				const float3 aDrag =
					-( vNorm * max( pm.orientAero.x, 0.0f ) + vTang * max( pm.orientAero.y, 0.0f ) ) * dynQ;

				const float3 lPerp = nBody - vHat * sAlpha;
				const float3 aLift = lPerp * ( -orientFlutter * pm.orientAero.z * dynQ * spd * sAlpha );
				const float3 aMagnus =
					cross( orientOmega, vRel ) * ( orientFlutter * pm.orientAero.w * 0.5f * u.aeroEnvParams.x *
												   areaOverMass * max( sizeM, 0.002f ) );
				float3 aAero = aDrag + aLift + aMagnus;
				const float aLen = length( aAero );
				if ( aLen > 80.0f ) {
					aAero *= ( 80.0f / aLen );
				}
				if ( all( isfinite( aAero ) ) ) {
					vel += aAero * dt;
				}

				const float3 tauAxis = cross( nBody, vHat );
				float3 alphaPitch = tauAxis * ( orientFlutter * pm.orientTorque.x * dynQ * spd * sAlpha /
												max( sizeM, 0.005f ) );
				const float alLen = length( alphaPitch );
				if ( alLen > 400.0f ) {
					alphaPitch *= ( 400.0f / alLen );
				}
				if ( all( isfinite( alphaPitch ) ) ) {
					orientOmega += alphaPitch * dt;
				}
			}

			orientOmega *= exp( -max( pm.orientTorque.y, 0.0f ) * dt );
			const float wLen = length( orientOmega );
			if ( wLen > 120.0f ) {
				orientOmega *= ( 120.0f / wLen );
			}
			// Exact thin-plate rigid-body Euler angular-momentum-conserving midpoint step
			// (Perpendicular-Axis Theorem: I(n) = I_perp * (1 + n n^T), I(n)^-1 = (1 - 0.5 * n n^T) / I_perp).
			// Preserves world angular momentum L = I(n) * omega and produces authentic 3D tumbling precession.
			const float3 angMom = orientOmega + nBody * dot( orientOmega, nBody );
			const float4 qMid = integrateQuatExpMap( orientQ, orientOmega, 0.5f * dt );
			const float3 nMid = quatRotate( qMid, float3( 0.0f, 0.0f, 1.0f ) );
			const float3 omegaMid = angMom - nMid * ( 0.5f * dot( angMom, nMid ) );
			orientQ = integrateQuatExpMap( orientQ, omegaMid, dt );
			const float3 nNew = quatRotate( orientQ, float3( 0.0f, 0.0f, 1.0f ) );
			orientOmega = angMom - nNew * ( 0.5f * dot( angMom, nNew ) );
			rotRad += orientOmega.z * dt;
		}
	}

	// ---- Uniform SIMD + 32-Slot TG-SRAM Coalesced Two-Way Fluid Feedback Flush ----
	if ( kEnableFluidVdbCoupling && u.hasFluidFeedback != 0u ) {
		if ( tid < 32u ) {
			atomic_store_explicit( &tgFbKey[tid], 0xFFFFFFFFu, memory_order_relaxed );
			atomic_store_explicit( &tgFbX[tid], 0, memory_order_relaxed );
			atomic_store_explicit( &tgFbY[tid], 0, memory_order_relaxed );
			atomic_store_explicit( &tgFbZ[tid], 0, memory_order_relaxed );
			atomic_store_explicit( &tgFbC[tid], 0, memory_order_relaxed );
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		bool pendingFb = ( fbBrick < u.fluidMaxFeedbackBricks ) && ( fbBrick != 0xFFFFFFFFu );
		const uint32_t myBrick = pendingFb ? fbBrick : 0xFFFFFFFFu;
		while ( simd_any( pendingFb ) ) {
			const uint32_t targetBrick = simd_min( pendingFb ? myBrick : 0xFFFFFFFFu );
			const bool match = pendingFb && ( myBrick == targetBrick );
			const int sumX = simd_sum( match ? fbMomFixed.x : 0 );
			const int sumY = simd_sum( match ? fbMomFixed.y : 0 );
			const int sumZ = simd_sum( match ? fbMomFixed.z : 0 );
			const int sumC = simd_sum( match ? 1 : 0 );
			if ( simdLane == 0u && sumC > 0 && targetBrick < u.fluidMaxFeedbackBricks ) {
				const uint h = targetBrick & 31u;
				uint expected = 0xFFFFFFFFu;
				const bool claimed = atomic_compare_exchange_weak_explicit(
					&tgFbKey[h], &expected, targetBrick, memory_order_relaxed, memory_order_relaxed );
				if ( claimed || expected == targetBrick ) {
					atomic_fetch_add_explicit( &tgFbX[h], sumX, memory_order_relaxed );
					atomic_fetch_add_explicit( &tgFbY[h], sumY, memory_order_relaxed );
					atomic_fetch_add_explicit( &tgFbZ[h], sumZ, memory_order_relaxed );
					atomic_fetch_add_explicit( &tgFbC[h], sumC, memory_order_relaxed );
				} else {
					const uint base = targetBrick * 4u;
					atomic_fetch_add_explicit( &fluidFeedbackMom[base + 0u], sumX, memory_order_relaxed );
					atomic_fetch_add_explicit( &fluidFeedbackMom[base + 1u], sumY, memory_order_relaxed );
					atomic_fetch_add_explicit( &fluidFeedbackMom[base + 2u], sumZ, memory_order_relaxed );
					atomic_fetch_add_explicit( &fluidFeedbackMom[base + 3u], sumC, memory_order_relaxed );
				}
			}
			if ( match ) {
				pendingFb = false;
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( tid < 32u ) {
			const uint bKey = atomic_load_explicit( &tgFbKey[tid], memory_order_relaxed );
			if ( bKey < u.fluidMaxFeedbackBricks ) {
				const int c = atomic_load_explicit( &tgFbC[tid], memory_order_relaxed );
				if ( c > 0 ) {
					const uint base = bKey * 4u;
					atomic_fetch_add_explicit( &fluidFeedbackMom[base + 0u],
											   atomic_load_explicit( &tgFbX[tid], memory_order_relaxed ),
											   memory_order_relaxed );
					atomic_fetch_add_explicit( &fluidFeedbackMom[base + 1u],
											   atomic_load_explicit( &tgFbY[tid], memory_order_relaxed ),
											   memory_order_relaxed );
					atomic_fetch_add_explicit( &fluidFeedbackMom[base + 2u],
											   atomic_load_explicit( &tgFbZ[tid], memory_order_relaxed ),
											   memory_order_relaxed );
					atomic_fetch_add_explicit( &fluidFeedbackMom[base + 3u], c, memory_order_relaxed );
				}
			}
		}
	}

	// Stage 14: Weber-Number Secondary Atomization (TG-Batched, Leak-Proof Bounded CAS Reservation)
	if ( kEnableWeberBreakup ) {
		uint weberWant = 0u;
		float3 weberVRel = float3( 0.0f );
		float weberRDrop = 0.0f;
		if ( canSim && alive && ( ( mod.stageMask & kFrontierModWeberBreakup ) != 0u ) ) {
			weberVRel = vel - ( u.ambientWindAndCurlT.xyz + aeroVortexVel );
			weberRDrop = kEnableThermoPhase ? max( thermoRadiusM, 1e-5f ) : max( sizeM, 1e-5f );
			const float sigma =
				( pm.demCapillary.y > 1e-5f ) ? pm.demCapillary.y : kFrontierVfxWaterSurfaceTensionNm;
			const float weNum =
				evalWeberNumber( u.aeroEnvParams.x, length( weberVRel ), 2.0f * weberRDrop, sigma );
			const bool liquidEnough = !kEnableThermoPhase || ( thermoLiqFrac > 0.35f );
			if ( weNum > physU.weberParams.x && weberRDrop > physU.weberParams.z && liquidEnough ) {
				weberWant = clamp( pm.weberBreakupChildren, 1u, 4u );
			}
		}

		const uint weberLaneOff = simd_prefix_exclusive_sum( weberWant );
		const uint weberSimdTot = simd_sum( weberWant );
		if ( simdLane == 0u && simdGroup < 8u ) {
			tgSimdWeber[simdGroup] = weberSimdTot;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		uint weberGroupOff = 0u;
		uint weberTgTot = 0u;
		for ( uint s = 0u; s < numSg; ++s ) {
			if ( s < simdGroup ) {
				weberGroupOff += tgSimdWeber[s];
			}
			weberTgTot += tgSimdWeber[s];
		}

		if ( weberTgTot > 0u ) {
			if ( tid == 0u ) {
				int prevFree = 0;
				uint outBase = u.maxParticles;
				uint overflowCnt = 0u;
				const uint granted = fvfx_metal::reserveFreeAndAliveOutTg(
					weberTgTot, u.maxParticles, freeHdr, freeList, deadScratch, nextDrawArgs, stats, prevFree,
					outBase, overflowCnt );
				tgBases[0] = granted;
				tgBases[1] = uint( prevFree );
				tgBases[2] = outBase;
				tid0Overflow += overflowCnt;
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );

			const uint tgGranted = tgBases[0];
			const int tgPrevFree = int( tgBases[1] );
			const uint tgOutBase = tgBases[2];
			const uint myOff = weberGroupOff + weberLaneOff;
			if ( weberWant > 0u && myOff < tgGranted ) {
				const uint uAvail = min( weberWant, tgGranted - myOff );
				const uint totalDrops = 1u + uAvail;
				const float rDaughter = weberRDrop * pow( 1.0f / float( totalDrops ), 1.0f / 3.0f );
				const float3 vHat = fvfx_metal::safeNormalize( weberVRel, float3( 0.0f, 0.0f, 1.0f ) );
				const float3 upRef =
					( abs( vHat.z ) < 0.9f ) ? float3( 0.0f, 0.0f, 1.0f ) : float3( 1.0f, 0.0f, 0.0f );
				const float3 tA = fvfx_metal::safeNormalize( cross( upRef, vHat ), float3( 1, 0, 0 ) );
				const float3 tB = cross( vHat, tA );
				const float spreadSpd = clamp( 0.15f * length( weberVRel ), 0.15f, 4.0f );

				uint32_t wRng =
					fvfx_metal::pcgHash( slot * 2654435761u ^ ( u.frameIndex * 747796405u + 97u ) );
				const float basePhi = fvfx_metal::rand01( wRng ) * kFrontierVfxTwoPi;
				const float phiStep = kFrontierVfxTwoPi / float( totalDrops );
				const float3 baseVel = vel;
				const float4 pColor = unpackColorRgba8( p.colorRgba8 );

				// Symmetric N-way transverse velocity spread preserves exact total linear momentum.
				const float3 dir0 = tA * cos( basePhi ) + tB * sin( basePhi );
				vel = baseVel + dir0 * spreadSpd;
				sizeM = rDaughter;
				if ( kEnableThermoPhase ) {
					thermoRadiusM = rDaughter;
				}

				for ( uint j = 0u; j < uAvail; ++j ) {
					const uint freeIdx = uint( tgPrevFree - 1 - int( myOff + j ) );
					const uint childSlot = freeList[freeIdx];
					const float phi = basePhi + float( j + 1u ) * phiStep;
					const float3 dirK = tA * cos( phi ) + tB * sin( phi );
					const float3 childVel = baseVel + dirK * spreadSpd;
					const float3 childPos = pos + dirK * ( rDaughter * 1.25f );
					const uint outIdx = tgOutBase + myOff + j;
					if ( childSlot < u.maxParticles && outIdx < u.maxParticles ) {
						particles[childSlot] = packParticle( childPos, childVel, rDaughter, nextAgeNorm,
															 maxLifeS, pColor, modId, pFlags, phi );
						if ( kEnableThermoPhase ) {
							thermoSideband[childSlot] = packThermo8(
								thermoTempK, thermoLiqFrac, rDaughter, thermoSpeciesId, thermoFlags );
						}
						if ( kEnableOrientFlutter ) {
							orientSideband[childSlot] =
								packOrient16( orientQ, orientOmega + dirK * 2.0f, orientFlutter );
						}
						aliveOut[outIdx] = childSlot;
					}
				}
				weberBreakupNow = true;
			}
		}
	}

	if ( canSim && alive ) {
		// Stage 5: SizeVelocityStretch dynamic orientation & stretch flag maintenance
		if ( kEnableSizeVelocityStretch &&
			 ( ( mod.stageMask & kFrontierModSizeVelocityStretch ) != 0u ) ) {
			if ( mod.sizeAndHdrParams.z > 1e-4f && dot( vel, vel ) > 0.01f ) {
				pFlags |= kFrontierFlagVelocityStretch;
			}
			rotRad += dt * ( 0.5f + 0.15f * length( vel ) );
		}

		// Stage 9: Metal Hardware RT Ray-Swept Collision + Physical Restitution/Friction/Sticking +
		//          TG-Batched Secondary Spark Sub-Emission + SurfaceDepositEventGpu Handoff
		float3 nextPos = handledByContinuum ? pos : ( pos + vel * dt );
		if ( !handledByContinuum && kEnableRtCollision &&
			 ( ( pFlags & kFrontierFlagCollideRt ) != 0u ) &&
			 ( ( mod.stageMask & kFrontierModRtCollision ) != 0u ) && u.rtTriangleCount > 0u ) {
			raytracing::intersector<raytracing::triangle_data, raytracing::instancing,
									raytracing::world_space_data>
				inter;
			inter.assume_geometry_type( raytracing::geometry_type::triangle );
			inter.force_opacity( raytracing::forced_opacity::opaque );
			inter.accept_any_intersection( false );

			float3 curPos = pos;
			float remDt = dt;
			const uint maxSubBounces = clamp( u.rtMaxSubBounces, 1u, 8u );

			for ( uint bounce = 0u; bounce < maxSubBounces; ++bounce ) {
				const float3 disp = vel * remDt;
				const float dist = length( disp );
				if ( dist < 1e-6f ) {
					break;
				}
				const float3 dir = disp / dist;
				const raytracing::ray sweepRay( curPos, dir, 0.0f, dist + contactOffset );
				const auto hit = inter.intersect( sweepRay, rtScene, 0xFFu );
				if ( hit.type != raytracing::intersection_type::triangle ) {
					curPos += disp;
					break;
				}

				const uint triIdx = min( hit.primitive_id, u.rtTriangleCount - 1u );
				const FrontierRtTriangleSurface surf = rtTriSurfaces[triIdx];
				const float4x3 o2w = hit.object_to_world_transform;
				float3 worldN = surf.normalAndFrictionScale.x * o2w[0] +
								surf.normalAndFrictionScale.y * o2w[1] + surf.normalAndFrictionScale.z * o2w[2];
				worldN = fvfx_metal::safeNormalize( worldN, -dir );
				if ( dot( worldN, dir ) > 0.0f ) {
					worldN = -worldN;
				}

				const float3 hitPos = curPos + dir * hit.distance;
				const float3 contactPos = hitPos + worldN * contactOffset;

				const float restitution = saturate( mod.collisionPhysics.x * surf.restitutionAndPad.x );
				const float friction = max( 0.0f, mod.collisionPhysics.y * surf.normalAndFrictionScale.w );
				const float stickSpeed = max( 0.0f, mod.collisionPhysics.z );

				const float vDotN = dot( vel, worldN );
				const float3 vNormal = worldN * vDotN;
				const float3 vTan = vel - vNormal;
				const float3 vNormalOut = -restitution * vNormal;
				const float jN = ( 1.0f + restitution ) * max( -vDotN, 0.0f );
				const float vTanLen = length( vTan );
				const float3 vTanOut = ( vTanLen > 1e-5f )
										   ? ( vTan * ( max( 0.0f, vTanLen - friction * jN ) / vTanLen ) )
										   : float3( 0.0f );
				const float3 velOut = vNormalOut + vTanOut;

				collided = true;

				// Ember surface ignition threshold check on impact
				bool hotIgnitedHit = false;
				if ( kEnableThermoPhase && thermoLoaded &&
					 ( ( thermoFlags & kFrontierThermoEmberRadiative ) != 0u ) ) {
					const float ignThreshK =
						( pm.thermoEmber.z > 100.0f ) ? pm.thermoEmber.z : physU.thermoAmbientParams.z;
					if ( thermoTempK >= ignThreshK ) {
						hotIgnitedHit = true;
						if ( ( thermoFlags & kFrontierThermoSurfaceIgnited ) == 0u ) {
							thermoFlags |= kFrontierThermoSurfaceIgnited;
							ignitedNow = true;
						}
					}
				}

				// Opt-in SurfaceDepositEventGpu staging on HW-RT impact (flushed in TG batch below)
				if ( kEnableSurfaceDeposit && bounce == 0u &&
					 ( ( mod.stageMask & kFrontierModSurfaceDeposit ) != 0u ) &&
					 physU.depositRingCapacity > 0u ) {
					const float depRadius = kEnableThermoPhase ? max( thermoRadiusM, 1e-5f ) : sizeM;
					const float depTempK = kEnableThermoPhase ? thermoTempK : physU.thermoAmbientParams.x;
					const float depLiq = kEnableThermoPhase ? thermoLiqFrac : 1.0f;
					const uint32_t depSpecies =
						kEnableThermoPhase ? thermoSpeciesId : pm.defaultLiquidSpeciesId;
					const float sigma =
						( pm.demCapillary.y > 1e-5f ) ? pm.demCapillary.y : kFrontierVfxWaterSurfaceTensionNm;
					const float impWe = evalWeberNumber( max( pm.pbfParams.x, 998.0f ), length( vel ),
														 2.0f * depRadius, sigma );
					fvfx_metal::buildSurfaceDepositRecord(
						hitPos, worldN, vel, depRadius, depTempK, depLiq, depSpecies,
						impWe > physU.weberParams.x, hotIgnitedHit || ( depTempK > 333.15f ), slot, pendingDepEv,
						pendingDepContact );
					wantDeposit = true;
					if ( ( pm.physicsFlags & kFrontierPhysFlagAbsorbOnDeposit ) != 0u ) {
						alive = false;
						curPos = hitPos;
						break;
					}
				}

				// Secondary Spark Sub-Emission staging on Impact (TG-batched leak-proof reservation below)
				if ( kEnableSubEmitterOnImpact && bounce == 0u &&
					 ( ( mod.stageMask & kFrontierModSubEmitterOnImpact ) != 0u ) &&
					 ( ( pFlags & kFrontierFlagSubEmitted ) == 0u ) && mod.subEmitBurstCount > 0u &&
					 ( -vDotN ) >= minSubEmitSpeed ) {
					subEmitWant = min( mod.subEmitBurstCount, 16u );
					subEmitTriIdx = triIdx;
					subEmitWorldN = worldN;
					subEmitContactPos = contactPos;
					const float3 baseReflDir = fvfx_metal::safeNormalize( velOut, worldN );
					const float baseReflSpeed = max( length( velOut ), length( vel ) * 0.5f ) *
												max( mod.collisionPhysics.w, 0.1f );
					subEmitReflVel = baseReflDir * baseReflSpeed;
				}

				if ( length( velOut ) < stickSpeed ||
					 ( kEnableThermoPhase && ( ( thermoFlags & kFrontierThermoCoagulating ) != 0u ) &&
					   thermoLiqFrac < 0.25f ) ) {
					vel = float3( 0.0f );
					curPos = contactPos;
					pFlags |= kFrontierFlagStuck;
					stuckNow = true;
					break;
				}

				const float fracUsed = saturate( hit.distance / max( dist, 1e-6f ) );
				remDt = remDt * ( 1.0f - fracUsed );
				curPos = contactPos;
				vel = velOut;

				// Final anti-tunneling safety clamp if max sub-bounces reached with remaining dt
				if ( bounce + 1u == maxSubBounces && remDt > 1e-5f ) {
					const float3 tailDisp = vel * remDt;
					const float tailDist = length( tailDisp );
					if ( tailDist > 1e-6f ) {
						const float3 tailDir = tailDisp / tailDist;
						const auto tailHit =
							inter.intersect( raytracing::ray( curPos, tailDir, 0.0f, tailDist + contactOffset ),
											 rtScene, 0xFFu );
						if ( tailHit.type == raytracing::intersection_type::triangle ) {
							curPos = curPos + tailDir * max( 0.0f, tailHit.distance - contactOffset );
						} else {
							curPos += tailDisp;
						}
					}
				}
			}
			nextPos = curPos;
		} else if ( alive && ( kEnableSurfaceDeposit || kEnableThermoPhase ) &&
					( ( physU.demFloorAndBoxFlags & kFrontierDemFlagFloorEnabled ) != 0u ) ) {
			const float floorZ = physU.demFloorAndSubDt.x;
			if ( nextPos.z <= floorZ + max( sizeM, 0.002f ) && vel.z < -0.05f ) {
				const float3 hitPos = float3( nextPos.x, nextPos.y, floorZ );
				const float3 worldN = float3( 0.0f, 0.0f, 1.0f );
				bool hotIgnitedHit = false;
				if ( kEnableThermoPhase && thermoLoaded &&
					 ( ( thermoFlags & kFrontierThermoEmberRadiative ) != 0u ) ) {
					const float ignThreshK =
						( pm.thermoEmber.z > 100.0f ) ? pm.thermoEmber.z : physU.thermoAmbientParams.z;
					if ( thermoTempK >= ignThreshK ) {
						hotIgnitedHit = true;
						if ( ( thermoFlags & kFrontierThermoSurfaceIgnited ) == 0u ) {
							thermoFlags |= kFrontierThermoSurfaceIgnited;
							ignitedNow = true;
						}
					}
				}
				if ( kEnableSurfaceDeposit && ( ( mod.stageMask & kFrontierModSurfaceDeposit ) != 0u ) &&
					 physU.depositRingCapacity > 0u ) {
					const float depRadius = kEnableThermoPhase ? max( thermoRadiusM, 1e-5f ) : sizeM;
					const float depTempK = kEnableThermoPhase ? thermoTempK : physU.thermoAmbientParams.x;
					const float depLiq = kEnableThermoPhase ? thermoLiqFrac : 1.0f;
					const uint32_t depSpecies =
						kEnableThermoPhase ? thermoSpeciesId : pm.defaultLiquidSpeciesId;
					const float sigma =
						( pm.demCapillary.y > 1e-5f ) ? pm.demCapillary.y : kFrontierVfxWaterSurfaceTensionNm;
					const float impWe = evalWeberNumber( max( pm.pbfParams.x, 998.0f ), length( vel ),
														 2.0f * depRadius, sigma );
					fvfx_metal::buildSurfaceDepositRecord(
						hitPos, worldN, vel, depRadius, depTempK, depLiq, depSpecies,
						impWe > physU.weberParams.x, hotIgnitedHit || ( depTempK > 333.15f ), slot, pendingDepEv,
						pendingDepContact );
					wantDeposit = true;
					if ( ( pm.physicsFlags & kFrontierPhysFlagAbsorbOnDeposit ) != 0u ) {
						alive = false;
					}
				}
				if ( alive && !handledByContinuum ) {
					nextPos.z = floorZ + max( sizeM, 0.002f );
					vel.z = -vel.z * saturate( physU.demFloorAndSubDt.z );
					collided = true;
				}
			}
		}

		if ( alive ) {
			if ( all( isfinite( nextPos ) ) && all( isfinite( vel ) ) ) {
				pos = nextPos;
			} else {
				alive = false;
			}
		}
	}

	// ---- Uniform TG-Batched PhysicalFieldBus SurfaceDeposit Ring Emission ----
	if ( kEnableSurfaceDeposit && physU.depositRingCapacity > 0u ) {
		const uint depLane = wantDeposit ? 1u : 0u;
		const uint depLaneOff = simd_prefix_exclusive_sum( depLane );
		const uint depSimdTot = simd_sum( depLane );
		if ( simdLane == 0u && simdGroup < 8u ) {
			tgSimdDep[simdGroup] = depSimdTot;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		uint depGroupOff = 0u;
		uint depTgTot = 0u;
		for ( uint s = 0u; s < numSg; ++s ) {
			if ( s < simdGroup ) {
				depGroupOff += tgSimdDep[s];
			}
			depTgTot += tgSimdDep[s];
		}

		if ( depTgTot > 0u ) {
			if ( tid == 0u ) {
				uint curCnt = atomic_load_explicit( &depositHdr->count, memory_order_relaxed );
				uint depBase = physU.depositRingCapacity;
				uint depGranted = 0u;
				while ( curCnt < physU.depositRingCapacity ) {
					const uint take = min( physU.depositRingCapacity - curCnt, depTgTot );
					if ( atomic_compare_exchange_weak_explicit( &depositHdr->count, &curCnt, curCnt + take,
																memory_order_relaxed, memory_order_relaxed ) ) {
						depBase = curCnt;
						depGranted = take;
						break;
					}
				}
				const uint depOverflow = depTgTot - depGranted;
				if ( depOverflow > 0u ) {
					atomic_fetch_add_explicit( &depositHdr->overflow, depOverflow, memory_order_relaxed );
				}
				tgBases[0] = depBase;
				tgBases[1] = depGranted;
				tid0DepCount = depGranted;
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );

			const uint tgDepBase = tgBases[0];
			const uint tgDepGranted = tgBases[1];
			const uint myDepOff = depGroupOff + depLaneOff;
			if ( wantDeposit && myDepOff < tgDepGranted ) {
				const uint dstIdx = tgDepBase + myDepOff;
				depositRing[dstIdx] = pendingDepEv;
				if ( ( physU.demFloorAndBoxFlags & kFrontierDemFlagHasDepositContacts ) != 0u ) {
					depositContacts[dstIdx] = pendingDepContact;
				}
			}
		}
	}

	// ---- Uniform TG-Batched Leak-Proof RT Impact Secondary Spark Sub-Emission ----
	if ( kEnableSubEmitterOnImpact ) {
		const uint subLaneOff = simd_prefix_exclusive_sum( subEmitWant );
		const uint subSimdTot = simd_sum( subEmitWant );
		if ( simdLane == 0u && simdGroup < 8u ) {
			tgSimdSub[simdGroup] = subSimdTot;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		uint subGroupOff = 0u;
		uint subTgTot = 0u;
		for ( uint s = 0u; s < numSg; ++s ) {
			if ( s < simdGroup ) {
				subGroupOff += tgSimdSub[s];
			}
			subTgTot += tgSimdSub[s];
		}

		if ( subTgTot > 0u ) {
			if ( tid == 0u ) {
				int prevFree = 0;
				uint outBase = u.maxParticles;
				uint overflowCnt = 0u;
				const uint granted = fvfx_metal::reserveFreeAndAliveOutTg(
					subTgTot, u.maxParticles, freeHdr, freeList, deadScratch, nextDrawArgs, stats, prevFree,
					outBase, overflowCnt );
				tgBases[0] = granted;
				tgBases[1] = uint( prevFree );
				tgBases[2] = outBase;
				tid0Overflow += overflowCnt;
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );

			const uint tgGranted = tgBases[0];
			const int tgPrevFree = int( tgBases[1] );
			const uint tgOutBase = tgBases[2];
			const uint mySubOff = subGroupOff + subLaneOff;
			if ( subEmitWant > 0u && mySubOff < tgGranted ) {
				const uint uAvail = min( subEmitWant, tgGranted - mySubOff );
				const uint childModIdx = min( mod.subEmitModuleId, max( u.moduleCount, 1u ) - 1u );
				const FrontierModuleDescriptor childMod = modules[childModIdx];
				const float3 upAlt = ( abs( subEmitWorldN.z ) < 0.9f ) ? float3( 0.0f, 0.0f, 1.0f )
																	   : float3( 1.0f, 0.0f, 0.0f );
				const float3 tangA =
					fvfx_metal::safeNormalize( cross( upAlt, subEmitWorldN ), float3( 1, 0, 0 ) );
				const float3 tangB = cross( subEmitWorldN, tangA );
				const float spreadSpeed = max( mod.subEmitParams.z, 0.5f );
				const float childLife = max( mod.subEmitParams.x, 0.05f );
				const float childSize = max( mod.subEmitParams.y, 0.005f );

				uint32_t sRng = fvfx_metal::pcgHash(
					slot * 747796405u ^ ( u.frameIndex * 2654435761u ) ^ ( subEmitTriIdx + 131u ) );
				const uint32_t childFlags = kFrontierFlagSubEmitted | kFrontierFlagCollideRt |
											kFrontierFlagVelocityStretch | kFrontierFlagAdditive;

				for ( uint j = 0u; j < uAvail; ++j ) {
					const uint freeIdx = uint( tgPrevFree - 1 - int( mySubOff + j ) );
					const uint childSlot = freeList[freeIdx];
					const float phi = fvfx_metal::rand01( sRng ) * kFrontierVfxTwoPi;
					const float cosT = 0.25f + 0.75f * fvfx_metal::rand01( sRng );
					const float sinT = sqrt( max( 1.0f - cosT * cosT, 0.0f ) );
					const float3 hemi = tangA * ( cos( phi ) * sinT ) +
										tangB * ( sin( phi ) * sinT ) + subEmitWorldN * cosT;
					float3 childVel = subEmitReflVel + hemi * spreadSpeed;
					const float cDotN = dot( childVel, subEmitWorldN );
					if ( cDotN < 0.2f ) {
						childVel += subEmitWorldN * ( 0.2f - cDotN );
					}
					const float3 childPos = subEmitContactPos + subEmitWorldN * contactOffset;
					const uint outIdx = tgOutBase + mySubOff + j;
					if ( childSlot < u.maxParticles && outIdx < u.maxParticles ) {
						particles[childSlot] =
							packParticle( childPos, childVel, childSize, 0.0f, childLife,
										  childMod.colorStartRgba, childModIdx, childFlags, phi );
						if ( kEnableThermoPhase ) {
							const FrontierPhysicsModuleDescriptor cPm = physModules[childModIdx];
							const float cTemp = ( cPm.thermoEmber.w > 1.0f )
													? cPm.thermoEmber.w
													: physU.thermoAmbientParams.x;
							thermoSideband[childSlot] =
								packThermo8( cTemp, 1.0f, childSize, cPm.defaultLiquidSpeciesId,
											 cPm.defaultThermoFlags );
						}
						if ( kEnableOrientFlutter ) {
							orientSideband[childSlot] =
								packOrient16( float4( 0.0f, 0.0f, 0.0f, 1.0f ), hemi * 4.0f, 0.0f );
						}
						aliveOut[outIdx] = childSlot;
					}
				}
			}
		}
	}

	if ( alive ) {
		// Stage 4: ColorLifeCurve evaluation
		uint32_t finalColorPack = p.colorRgba8;
		if ( kEnableColorLifeCurve && ( ( mod.stageMask & kFrontierModColorLifeCurve ) != 0u ) ) {
			const float3 cRgb = fvfx_metal::evalColorCurve( nextAgeNorm, mod );
			const float cA = fvfx_metal::evalAlphaCurve( nextAgeNorm, mod );
			finalColorPack = packColorRgba8( float4( cRgb, cA ) );
		}

		FrontierVfxParticle outP;
		outP.posX = pos.x;
		outP.posY = pos.y;
		outP.posZ = pos.z;
		outP.velXyHalf = packHalf2Bits( vel.x, vel.y );
		outP.velZSizeHalf = packHalf2Bits( vel.z, sizeM );
		outP.ageLifePack = packAgeLife( nextAgeNorm, maxLifeS );
		outP.colorRgba8 = finalColorPack;
		outP.metaPack = packMeta( modId, pFlags, rotRad );
		particles[slot] = outP;

		if ( kEnableThermoPhase && thermoLoaded ) {
			thermoSideband[slot] =
				packThermo8( thermoTempK, thermoLiqFrac, thermoRadiusM, thermoSpeciesId, thermoFlags );
		}
		if ( kEnableOrientFlutter && orientLoaded && !handledByDem ) {
			orientSideband[slot] = packOrient16( orientQ, orientOmega, orientFlutter );
		}
	}

	// ========================================================================
	// Lock-Free 256-Thread SIMD+TG Stream Compaction & Coalesced Telemetry
	// At most 1 global atomic per counter per 256-thread TG + leak-proof aliveOut CAS!
	// ========================================================================
	const uint laneAlive = alive ? 1u : 0u;
	const uint laneDead = ( validSlot && !alive && slot < u.maxParticles ) ? 1u : 0u;
	const uint aliveOff = simd_prefix_exclusive_sum( laneAlive );
	const uint deadOff = simd_prefix_exclusive_sum( laneDead );
	const uint simdAliveTot = simd_sum( laneAlive );
	const uint simdDeadTot = simd_sum( laneDead );

	const uint simdCol = simd_sum( collided ? 1u : 0u );
	const uint simdStuck = simd_sum( stuckNow ? 1u : 0u );
	const uint simdFluid = simd_sum( fluidCoupled ? 1u : 0u );
	const uint simdAero = simd_sum( aeroCoupled ? 1u : 0u );
	const uint simdEvap = kEnableThermoPhase ? simd_sum( evaporatedNow ? 1u : 0u ) : 0u;
	const uint simdIgn = kEnableThermoPhase ? simd_sum( ignitedNow ? 1u : 0u ) : 0u;
	const uint simdWeberB = kEnableWeberBreakup ? simd_sum( weberBreakupNow ? 1u : 0u ) : 0u;

	if ( simdLane == 0u && simdGroup < 8u ) {
		tgSimdAlive[simdGroup] = simdAliveTot;
		tgSimdDead[simdGroup] = simdDeadTot;
		tgSimdStats[0][simdGroup] = simdCol;
		tgSimdStats[1][simdGroup] = simdStuck;
		tgSimdStats[2][simdGroup] = simdFluid;
		tgSimdStats[3][simdGroup] = simdAero;
		if ( kEnableThermoPhase ) {
			tgSimdStats[4][simdGroup] = simdEvap;
			tgSimdStats[5][simdGroup] = simdIgn;
		}
		if ( kEnableWeberBreakup ) {
			tgSimdStats[6][simdGroup] = simdWeberB;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	uint groupAliveBase = 0u;
	uint groupDeadBase = 0u;
	for ( uint s = 0u; s < simdGroup; ++s ) {
		groupAliveBase += tgSimdAlive[s];
		groupDeadBase += tgSimdDead[s];
	}

	if ( tid == 0u ) {
		uint tgAliveTot = 0u;
		uint tgDeadTot = 0u;
		uint tgCol = 0u;
		uint tgStuck = 0u;
		uint tgFluid = 0u;
		uint tgAero = 0u;
		uint tgEvap = 0u;
		uint tgIgn = 0u;
		uint tgWeberB = 0u;
		for ( uint s = 0u; s < numSg; ++s ) {
			tgAliveTot += tgSimdAlive[s];
			tgDeadTot += tgSimdDead[s];
			tgCol += tgSimdStats[0][s];
			tgStuck += tgSimdStats[1][s];
			tgFluid += tgSimdStats[2][s];
			tgAero += tgSimdStats[3][s];
			if ( kEnableThermoPhase ) {
				tgEvap += tgSimdStats[4][s];
				tgIgn += tgSimdStats[5][s];
			}
			if ( kEnableWeberBreakup ) {
				tgWeberB += tgSimdStats[6][s];
			}
		}

		// Leak-proof bounded CAS reservation for surviving particles in aliveOut:
		// any overflow past maxParticles is redirected to deadScratch + overflowCount instead of leaking.
		uint aliveOutBase = u.maxParticles;
		uint aliveGranted = 0u;
		if ( tgAliveTot > 0u ) {
			uint curOut = atomic_load_explicit( &nextDrawArgs->instanceCount, memory_order_relaxed );
			while ( curOut < u.maxParticles ) {
				const uint take = min( u.maxParticles - curOut, tgAliveTot );
				if ( atomic_compare_exchange_weak_explicit( &nextDrawArgs->instanceCount, &curOut, curOut + take,
															memory_order_relaxed, memory_order_relaxed ) ) {
					aliveOutBase = curOut;
					aliveGranted = take;
					break;
				}
			}
			if ( aliveGranted > 0u ) {
				atomic_fetch_add_explicit( &stats->aliveCount, aliveGranted, memory_order_relaxed );
			}
		}

		const uint aliveOverflow = tgAliveTot - aliveGranted;
		const uint totalDeadWrite = tgDeadTot + aliveOverflow;
		uint deadOutBase = u.maxParticles;
		if ( totalDeadWrite > 0u ) {
			deadOutBase =
				atomic_fetch_add_explicit( &freeHdr->deadCount, totalDeadWrite, memory_order_relaxed );
		}

		if ( tgCol > 0u ) {
			atomic_fetch_add_explicit( &stats->collidedCount, tgCol, memory_order_relaxed );
		}
		if ( tgStuck > 0u ) {
			atomic_fetch_add_explicit( &stats->stuckCount, tgStuck, memory_order_relaxed );
		}
		if ( tgFluid > 0u ) {
			atomic_fetch_add_explicit( &stats->fluidCoupledCount, tgFluid, memory_order_relaxed );
		}
		if ( tgAero > 0u ) {
			atomic_fetch_add_explicit( &stats->aeroCoupledCount, tgAero, memory_order_relaxed );
		}
		const uint totalOverflow = tid0Overflow + aliveOverflow;
		if ( totalOverflow > 0u ) {
			atomic_fetch_add_explicit( &stats->overflowCount, totalOverflow, memory_order_relaxed );
		}
		if ( kEnableThermoPhase ) {
			if ( tgEvap > 0u ) {
				atomic_fetch_add_explicit( &physStats->evaporatedCount, tgEvap, memory_order_relaxed );
			}
			if ( tgIgn > 0u ) {
				atomic_fetch_add_explicit( &physStats->ignitedCount, tgIgn, memory_order_relaxed );
			}
		}
		if ( kEnableWeberBreakup && tgWeberB > 0u ) {
			atomic_fetch_add_explicit( &physStats->weberBreakupCount, tgWeberB, memory_order_relaxed );
		}
		if ( kEnableSurfaceDeposit && tid0DepCount > 0u ) {
			atomic_fetch_add_explicit( &physStats->surfaceDepositsCount, tid0DepCount, memory_order_relaxed );
		}

		tgBases[0] = aliveOutBase;
		tgBases[1] = deadOutBase;
		tgBases[2] = aliveGranted;
		tgBases[3] = tgDeadTot;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( alive ) {
		const uint myAlive = groupAliveBase + aliveOff;
		if ( myAlive < tgBases[2] ) {
			aliveOut[tgBases[0] + myAlive] = slot;
		} else {
			const uint retDst = tgBases[1] + tgBases[3] + ( myAlive - tgBases[2] );
			if ( retDst < u.maxParticles ) {
				deadScratch[retDst] = slot;
			}
		}
	} else if ( laneDead != 0u ) {
		const uint deadDst = tgBases[1] + groupDeadBase + deadOff;
		if ( deadDst < u.maxParticles ) {
			deadScratch[deadDst] = slot;
		}
	}
}

// ============================================================================
// Graphics Pass A: 4-Layer Deep Opacity Map (DOM) Front-Surface Depth Prepass
// ============================================================================
struct DomVertOut {
	float4 position [[position]];
	float2 quadUv;
	float lightDepthM;
	float alpha;
};

vertex DomVertOut frontierVfxDomDepthVertex( uint vid [[vertex_id]], uint iid [[instance_id]],
											 constant FrontierRenderUniforms& u [[buffer( 0 )]],
											 device const FrontierVfxParticle* particles [[buffer( 1 )]],
											 device const uint32_t* aliveIndices [[buffer( 2 )]],
											 device const FrontierModuleDescriptor* modules [[buffer( 3 )]] ) {
	const float2 corners[4] = { float2( -1.0f, -1.0f ), float2( 1.0f, -1.0f ), float2( 1.0f, 1.0f ),
								float2( -1.0f, 1.0f ) };
	const float2 corner = corners[vid & 3u];
	const uint slot = aliveIndices[iid];
	const FrontierVfxParticle p = particles[slot];
	const uint pFlags = unpackParticleFlags( p.metaPack );
	const uint modId = min( unpackModuleId( p.metaPack ), max( u.moduleCount, 1u ) - 1u );
	const FrontierModuleDescriptor mod = modules[modId];

	DomVertOut out;
	if ( ( ( pFlags & kFrontierFlagCastDom ) == 0u ) &&
		 ( ( mod.renderFlags & kFrontierRenderCastDom ) == 0u ) ) {
		out.position = float4( 2.0f, 2.0f, 2.0f, 1.0f );
		out.quadUv = corner;
		out.lightDepthM = 0.0f;
		out.alpha = 0.0f;
		return out;
	}

	const float3 pos = unpackParticlePos( p );
	const float ageNorm = unpackAgeNorm( p.ageLifePack );
	const float baseSize =
		unpackParticleSize( p ) * mix( mod.sizeAndHdrParams.x, mod.sizeAndHdrParams.y, ageNorm );
	const float4 rgba = unpackColorRgba8( p.colorRgba8 );

	const float3 worldPos =
		pos + u.lightRightAndNear.xyz * ( corner.x * baseSize ) + u.lightUpAndFar.xyz * ( corner.y * baseSize );
	const float4 clip = u.lightViewProj * float4( worldPos, 1.0f );
	const float ndcZ = clip.z / max( abs( clip.w ), 1e-6f );
	const float lightNear = u.lightRightAndNear.w;
	const float lightFar = u.lightUpAndFar.w;

	out.position = clip;
	out.quadUv = corner;
	out.lightDepthM = lightNear + saturate( ndcZ ) * ( lightFar - lightNear );
	out.alpha = rgba.a;
	return out;
}

fragment void frontierVfxDomDepthFragment( DomVertOut in [[stage_in]] ) {
	const float r2 = dot( in.quadUv, in.quadUv );
	if ( r2 >= 1.0f || in.alpha <= 0.01f ) {
		discard_fragment();
	}
}

// ============================================================================
// Graphics Pass B: 4-Layer Deep Opacity Map Cumulative Optical Depth (RGBA16F)
// ============================================================================
fragment float4 frontierVfxDomAccumFragment( DomVertOut in [[stage_in]],
											 constant FrontierRenderUniforms& u [[buffer( 0 )]],
											 depth2d<float, access::read> domFrontDepth [[texture( 0 )]] ) {
	const float r2 = dot( in.quadUv, in.quadUv );
	if ( r2 >= 1.0f || in.alpha <= 0.005f ) {
		discard_fragment();
	}
	const float radialSoft = ( 1.0f - r2 );
	const float fragAlpha = saturate( in.alpha * radialSoft * radialSoft );
	if ( fragAlpha <= 0.002f ) {
		discard_fragment();
	}

	const uint2 px = min( uint2( in.position.xy ), uint2( u.domResolution - 1u ) );
	const float z0Ndc = domFrontDepth.read( px );
	if ( z0Ndc >= 0.9999f ) {
		discard_fragment();
	}

	const float lightNear = u.lightRightAndNear.w;
	const float lightFar = u.lightUpAndFar.w;
	const float z0M = lightNear + z0Ndc * ( lightFar - lightNear );
	const float dzM = max( 0.0f, in.lightDepthM - z0M );

	// Beer-Lambert optical depth tau = -ln(1 - alpha) * extinctionScale
	const float tau = -log( max( 1.0f - fragAlpha, 1e-3f ) ) * max( u.domWboitParams.x, 0.01f );
	const float4 d = u.domLayerDepthsM;

	float4 layerTau = float4( 0.0f );
	if ( dzM <= d.x ) {
		layerTau = float4( tau, tau, tau, tau );
	} else if ( dzM <= d.y ) {
		layerTau = float4( 0.0f, tau, tau, tau );
	} else if ( dzM <= d.z ) {
		layerTau = float4( 0.0f, 0.0f, tau, tau );
	} else if ( dzM <= d.w ) {
		layerTau = float4( 0.0f, 0.0f, 0.0f, tau );
	}
	return layerTau;
}

// ============================================================================
// Compute Pass C: Resolve 4-Layer DOM Optical Depth -> Beer-Lambert Transmittance
// ============================================================================
kernel void frontierVfxDomResolveKernel( uint2 gid [[thread_position_in_grid]],
										 constant FrontierRenderUniforms& u [[buffer( 0 )]],
										 texture2d<half, access::read_write> domTransmittance
										 [[texture( 0 )]] ) {
	if ( gid.x >= u.domResolution || gid.y >= u.domResolution ) {
		return;
	}
	const float4 tau = max( float4( domTransmittance.read( gid ) ), float4( 0.0f ) );
	const float4 trans = exp( -min( tau, float4( 32.0f ) ) );
	domTransmittance.write( half4( trans ), gid );
}

// ============================================================================
// Graphics Pass D: Order-Independent Transparency (WBOIT MRT: RGBA16F + R8Unorm)
//                  with 4-Layer Deep Opacity Map Volumetric Self-Shadowing
// ============================================================================
struct WboitVertOut {
	float4 position [[position]];
	float3 worldPos;
	float2 quadUv;
	float4 colorRgba;
	float linearDepthM;
	float hdrGain;
	uint flags;
};

struct WboitFragOut {
	float4 accum [[color( 0 )]];
	float reveal [[color( 1 )]];
};

vertex WboitVertOut frontierVfxWboitVertex( uint vid [[vertex_id]], uint iid [[instance_id]],
											constant FrontierRenderUniforms& u [[buffer( 0 )]],
											device const FrontierVfxParticle* particles [[buffer( 1 )]],
											device const uint32_t* aliveIndices [[buffer( 2 )]],
											device const FrontierModuleDescriptor* modules [[buffer( 3 )]],
											device const VfxParticleOrient16* orientSideband [[buffer( 4 )]] ) {
	const float2 corners[4] = { float2( -1.0f, -1.0f ), float2( 1.0f, -1.0f ), float2( 1.0f, 1.0f ),
								float2( -1.0f, 1.0f ) };
	const float2 corner = corners[vid & 3u];
	const uint slot = aliveIndices[iid];
	const FrontierVfxParticle p = particles[slot];

	const float3 pos = unpackParticlePos( p );
	const float3 vel = unpackParticleVel( p );
	const float ageNorm = unpackAgeNorm( p.ageLifePack );
	const uint modId = min( unpackModuleId( p.metaPack ), max( u.moduleCount, 1u ) - 1u );
	const uint pFlags = unpackParticleFlags( p.metaPack );
	const float rotRad = unpackRotRad( p.metaPack );
	const FrontierModuleDescriptor mod = modules[modId];

	const float baseSize =
		unpackParticleSize( p ) * mix( mod.sizeAndHdrParams.x, mod.sizeAndHdrParams.y, ageNorm );
	const float3 camR = u.camRightAndFov.xyz;
	const float3 camU = u.camUpAndAspect.xyz;
	const float3 camF = u.camForwardAndNear.xyz;

	float3 axisU = camR;
	float3 axisV = camU;
	float radU = baseSize;
	float radV = baseSize;

	const bool wantStretch = ( ( ( pFlags & kFrontierFlagVelocityStretch ) != 0u ) ||
							   ( ( mod.renderFlags & kFrontierRenderVelocityStretch ) != 0u ) ) &&
							 ( mod.sizeAndHdrParams.z > 1e-4f );
	if ( kEnableOrientFlutter && ( ( mod.stageMask & kFrontierModOrientFlutter ) != 0u ) ) {
		const float4 q = unpackOrientQuat( orientSideband[slot] );
		axisU = quatRotate( q, float3( 1.0f, 0.0f, 0.0f ) );
		axisV = quatRotate( q, float3( 0.0f, 1.0f, 0.0f ) );
	} else if ( wantStretch ) {
		const float3 vPlane = camR * dot( vel, camR ) + camU * dot( vel, camU );
		const float vpLen = length( vPlane );
		if ( vpLen > 0.1f ) {
			axisU = vPlane / vpLen;
			axisV = fvfx_metal::safeNormalize( cross( camF, axisU ), camU );
			radU = baseSize * ( 1.0f + length( vel ) * mod.sizeAndHdrParams.z );
		}
	} else {
		const float c = cos( rotRad );
		const float s = sin( rotRad );
		axisU = camR * c + camU * s;
		axisV = -camR * s + camU * c;
	}

	const float3 worldPos = pos + axisU * ( corner.x * radU ) + axisV * ( corner.y * radV );
	const float4 clip = u.viewProj * float4( worldPos, 1.0f );
	const float linDepth = max( dot( worldPos - u.camPosAndFar.xyz, camF ), 0.05f );

	uint combinedFlags = pFlags;
	if ( ( mod.renderFlags & kFrontierRenderReceiveDom ) != 0u ) {
		combinedFlags |= kFrontierFlagReceiveDom;
	}
	if ( ( mod.renderFlags & kFrontierRenderAdditive ) != 0u ) {
		combinedFlags |= kFrontierFlagAdditive;
	}

	WboitVertOut out;
	out.position = clip;
	out.worldPos = worldPos;
	out.quadUv = corner;
	out.colorRgba = unpackColorRgba8( p.colorRgba8 );
	out.linearDepthM = linDepth;
	out.hdrGain = max( mod.sizeAndHdrParams.w, 0.01f );
	out.flags = combinedFlags;
	return out;
}

inline float evalDomTapTransmittance( float z0Ndc, float4 T4, float zFragM, float lightNear, float lightFar,
										float4 d ) {
	if ( z0Ndc >= 0.9999f ) {
		return 1.0f;
	}
	const float z0M = lightNear + z0Ndc * ( lightFar - lightNear );
	const float dzM = max( 0.0f, zFragM - z0M );
	if ( dzM <= 1e-4f ) {
		return 1.0f;
	}
	if ( dzM <= d.x ) {
		return mix( 1.0f, T4.x, dzM / max( d.x, 1e-4f ) );
	}
	if ( dzM <= d.y ) {
		return mix( T4.x, T4.y, ( dzM - d.x ) / max( d.y - d.x, 1e-4f ) );
	}
	if ( dzM <= d.z ) {
		return mix( T4.y, T4.z, ( dzM - d.y ) / max( d.z - d.y, 1e-4f ) );
	}
	if ( dzM <= d.w ) {
		return mix( T4.z, T4.w, ( dzM - d.z ) / max( d.w - d.z, 1e-4f ) );
	}
	return T4.w;
}

// Joint 2x2 PCF Deep Opacity Map evaluation: samples domFrontDepth and domTransmittance at each exact
// texel center in the 2x2 footprint, evaluates each tap's transmittance at zFragM in its OWN z0M frame,
// and only THEN bilinearly blends the 4 scalar transmittances (eliminating nearest-depth vs linear-T4 halo!).
inline float sampleDomTransmittance( float3 worldPos, constant FrontierRenderUniforms& u,
									 depth2d<float, access::sample> domFrontDepth,
									 texture2d<half, access::sample> domTransmittance ) {
	constexpr sampler nearestClamp( coord::normalized, address::clamp_to_edge, filter::nearest );

	const float4 lightClip = u.lightViewProj * float4( worldPos, 1.0f );
	const float3 lightNdc = lightClip.xyz / max( abs( lightClip.w ), 1e-6f );
	const float2 lightUv = float2( lightNdc.x * 0.5f + 0.5f, 0.5f - lightNdc.y * 0.5f );
	if ( lightUv.x < 0.0f || lightUv.x > 1.0f || lightUv.y < 0.0f || lightUv.y > 1.0f || lightNdc.z < 0.0f ||
		 lightNdc.z > 1.0f ) {
		return 1.0f;
	}

	const float2 domDims = float2( float( domFrontDepth.get_width() ), float( domFrontDepth.get_height() ) );
	const float2 maxCoord = max( domDims - 1.0f, float2( 0.0f ) );
	const float2 invDims = 1.0f / max( domDims, float2( 1.0f ) );
	const float2 fc = clamp( lightUv * domDims - 0.5f, float2( 0.0f ), maxCoord );
	const float2 c0 = floor( fc );
	const float2 c1 = min( c0 + 1.0f, maxCoord );
	const float2 frac = saturate( fc - c0 );

	const float2 uv00 = ( float2( c0.x, c0.y ) + 0.5f ) * invDims;
	const float2 uv10 = ( float2( c1.x, c0.y ) + 0.5f ) * invDims;
	const float2 uv01 = ( float2( c0.x, c1.y ) + 0.5f ) * invDims;
	const float2 uv11 = ( float2( c1.x, c1.y ) + 0.5f ) * invDims;

	const float lightNear = u.lightRightAndNear.w;
	const float lightFar = u.lightUpAndFar.w;
	const float zFragM = lightNear + lightNdc.z * ( lightFar - lightNear );
	const float4 d = u.domLayerDepthsM;

	const float z00 = domFrontDepth.sample( nearestClamp, uv00 );
	const float z10 = domFrontDepth.sample( nearestClamp, uv10 );
	const float z01 = domFrontDepth.sample( nearestClamp, uv01 );
	const float z11 = domFrontDepth.sample( nearestClamp, uv11 );

	const float4 t4_00 =
		clamp( float4( domTransmittance.sample( nearestClamp, uv00 ) ), float4( 0.0f ), float4( 1.0f ) );
	const float4 t4_10 =
		clamp( float4( domTransmittance.sample( nearestClamp, uv10 ) ), float4( 0.0f ), float4( 1.0f ) );
	const float4 t4_01 =
		clamp( float4( domTransmittance.sample( nearestClamp, uv01 ) ), float4( 0.0f ), float4( 1.0f ) );
	const float4 t4_11 =
		clamp( float4( domTransmittance.sample( nearestClamp, uv11 ) ), float4( 0.0f ), float4( 1.0f ) );

	const float s00 = evalDomTapTransmittance( z00, t4_00, zFragM, lightNear, lightFar, d );
	const float s10 = evalDomTapTransmittance( z10, t4_10, zFragM, lightNear, lightFar, d );
	const float s01 = evalDomTapTransmittance( z01, t4_01, zFragM, lightNear, lightFar, d );
	const float s11 = evalDomTapTransmittance( z11, t4_11, zFragM, lightNear, lightFar, d );

	return mix( mix( s00, s10, frac.x ), mix( s01, s11, frac.x ), frac.y );
}

fragment WboitFragOut frontierVfxWboitFragment( WboitVertOut in [[stage_in]],
												constant FrontierRenderUniforms& u [[buffer( 0 )]],
												depth2d<float, access::sample> domFrontDepth [[texture( 0 )]],
												texture2d<half, access::sample> domTransmittance
												[[texture( 1 )]] ) {
	const float r2 = dot( in.quadUv, in.quadUv );
	if ( r2 >= 1.0f ) {
		discard_fragment();
	}
	const float soft = 1.0f - r2;
	const float alpha = saturate( in.colorRgba.a * soft * soft );
	if ( alpha <= 0.002f ) {
		discard_fragment();
	}

	float3 shadedRgb = in.colorRgba.rgb * in.hdrGain;
	if ( ( in.flags & kFrontierFlagAdditive ) == 0u ) {
		float domT = 1.0f;
		if ( u.domResolution > 0u && ( in.flags & kFrontierFlagReceiveDom ) != 0u ) {
			domT = sampleDomTransmittance( in.worldPos, u, domFrontDepth, domTransmittance );
		}
		const float amb = saturate( u.domWboitParams.y );
		const float litFactor = mix( amb, 1.0f, domT );
		shadedRgb *= u.sunColorAndIntensity.rgb * ( u.sunColorAndIntensity.w * litFactor );
	}

	// McGuire & Bavoil (2013) depth-aware WBOIT weight scaled by 1/64 into RGBA16F.
	// Because WBOIT composite divides accum.rgb / accum.a, uniform scaling is mathematically
	// invariant while giving 10x+ FP16 headroom (320+ stacked 5x HDR sparks) at half the VRAM.
	const float zScaled = in.linearDepthM / max( u.domWboitParams.z, 0.05f );
	const float z2 = zScaled * zScaled;
	const float zFar = zScaled * 0.025f;
	const float zFar2 = zFar * zFar;
	const float zFar6 = zFar2 * zFar2 * zFar2;
	const float depthWeight = 10.0f / ( 1e-5f + z2 + zFar6 );
	const float w = clamp( alpha * depthWeight * 0.015625f, 1e-3f,
						   min( max( u.domWboitParams.w, 1.0f ) * 0.015625f, 48.0f ) );

	WboitFragOut out;
	out.accum = float4( shadedRgb * ( alpha * w ), alpha * w );
	out.reveal = alpha;
	return out;
}

// ============================================================================
// Compute Pass E: WBOIT Composite Over Background Scene Color (RGBA16F)
// ============================================================================
kernel void frontierVfxWboitCompositeKernel( uint2 gid [[thread_position_in_grid]],
											 constant FrontierRenderUniforms& u [[buffer( 0 )]],
											 texture2d<float, access::read> wboitAccum [[texture( 0 )]],
											 texture2d<half, access::read> wboitReveal [[texture( 1 )]],
											 texture2d<half, access::read> bgColor [[texture( 2 )]],
											 texture2d<half, access::write> outColor [[texture( 3 )]] ) {
	if ( gid.x >= u.wboitWidth || gid.y >= u.wboitHeight ) {
		return;
	}
	const float4 accum = float4( wboitAccum.read( gid ) );
	const float reveal = saturate( float( wboitReveal.read( gid ).r ) );
	const float4 bg = float4( bgColor.read( gid ) );

	const float coverage = 1.0f - reveal;
	if ( coverage <= 1e-5f || accum.a <= 1e-6f ) {
		outColor.write( half4( bg ), gid );
		return;
	}
	const float3 avgColor = accum.rgb / max( accum.a, 1e-6f );
	const float3 finalRgb = bg.rgb * reveal + avgColor * coverage;
	outColor.write( half4( half3( min( finalRgb, float3( 65000.0f ) ) ), half( 1.0f ) ), gid );
}
