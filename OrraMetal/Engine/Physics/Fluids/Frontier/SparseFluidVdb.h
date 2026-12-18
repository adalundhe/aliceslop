#pragma once
// Sparse Brick-Allocated 3D VDB Gas, BFECC Advection & Reactive Combustion/Steam Solver
// Shared CPU (C++20) <-> Metal GPU (MSL) ABI.
//
// Memory architecture:
//   - Coarse brick indirection table over arbitrary open-world virtual voxel volumes
//     (e.g. 32x32x16 bricks = 256x256x128 = 8.39M virtual voxels -> 64 KiB page table).
//   - On-demand 8x8x8 = 512-voxel brick pool storing:
//       * half4 velDiv (4 KiB/brick): xyz = velocity (m/s), w = residual div / vorticity
//       * half4 chem   (4 KiB/brick): x = fuel, y = tempExcessK, z = soot, w = steam
//     Canonical active brick state = EXACTLY 8 KiB/brick, 0 B in empty space!
//   - Transient 8 KiB/brick scratch: scratchA (4 KiB FP32 float2[512] pressure/divergence) +
//     scratchB (4 KiB half4[512] BFECC forward pass) -> 24 KiB/brick working set (A + B + scratch).

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_VDB_CONST constant
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#define ORRA_VDB_CONST inline constexpr
#endif

namespace engine {
namespace physics {
namespace fluids {
namespace frontier {

#ifdef __METAL_VERSION__
using VdbVec2 = metal::float2;
using VdbVec3 = metal::float3;
using VdbVec4 = metal::float4;
using VdbUint4 = metal::uint4;
using VdbHalf4 = metal::half4;
#else
using VdbVec2 = simd_float2;
using VdbVec3 = simd_float3;
using VdbVec4 = simd_float4;
using VdbUint4 = simd_uint4;
struct alignas( 8 ) VdbHalf4 {
	uint16_t x;
	uint16_t y;
	uint16_t z;
	uint16_t w;
};
#endif

static_assert( sizeof( VdbHalf4 ) == 8, "VdbHalf4 must be exactly 8 bytes" );

// Immutable brick topology & NIST physical constants.
ORRA_VDB_CONST uint32_t kVdbBrickDim = 8u;
ORRA_VDB_CONST uint32_t kVdbBrickShift = 3u;
ORRA_VDB_CONST uint32_t kVdbBrickMask = 7u;
ORRA_VDB_CONST uint32_t kVdbBrickVoxelCount = 512u;						  // 8 * 8 * 8
ORRA_VDB_CONST uint32_t kVdbBrickChannelBytes = kVdbBrickVoxelCount * 8u; // 4096 B (half4[512])
ORRA_VDB_CONST uint32_t kVdbBrickStateBytes = kVdbBrickChannelBytes * 2u; // 8192 B = 8 KiB/brick!
ORRA_VDB_CONST uint32_t kVdbEmptyBrick = 0xFFFFFFFFu;
ORRA_VDB_CONST float kVdbAmbientTempK = 293.15f;
ORRA_VDB_CONST float kVdbBoilTempK = 373.15f;
ORRA_VDB_CONST float kVdbStefanBoltzmann = 5.670374419e-8f;
ORRA_VDB_CONST float kVdbGravityMps2 = 9.80665f;

enum VdbEmitterType : uint32_t {
	VdbEmitterFuelFire = 0u,	// Injects fuel + ignition heat + soot + exhaust vel
	VdbEmitterSmokeSteam = 1u,	// Injects smoke/steam + velocity
	VdbEmitterWaterQuench = 2u, // Liquid water spray quenching hot fire -> expanding steam
	VdbEmitterScalarPulse = 3u, // Pure passive scalar/fuel pulse (for advection sharp-gradient tests)
};

enum VdbBrickFlags : uint32_t {
	VdbBrickActive = 1u << 0u,
	VdbBrickHasHotFlame = 1u << 1u,
	VdbBrickHaloAllocated = 1u << 2u,
};

// Active brick descriptor (16 bytes).
struct VdbActiveBrickInfo {
	uint16_t bx;
	uint16_t by;
	uint16_t bz;
	uint16_t flags;
	uint32_t brickSlot;
	uint32_t idleFrames;
};
static_assert( sizeof( VdbActiveBrickInfo ) == 16, "VdbActiveBrickInfo ABI" );

// First 12 bytes match MTLDispatchThreadgroupsIndirectArguments exactly.
struct VdbIndirectDispatch {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
	uint32_t activeBrickCount;
	uint32_t peakBrickCount;
	uint32_t overflowCount;
	uint32_t activeHotBrickCount;
	uint32_t evictedBrickCount;
};
static_assert( sizeof( VdbIndirectDispatch ) == 32, "VdbIndirectDispatch ABI" );

// Parameters for GPU idle-brick sleep/eviction compaction kernel `vdbEvictIdleBricks` (16 bytes).
struct VdbEvictParams {
	uint32_t maxIdleFrames; // Evict bricks with idleFrames >= maxIdleFrames (0 = count hot bricks only)
	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
};
static_assert( sizeof( VdbEvictParams ) == 16, "VdbEvictParams ABI" );

// Combustion / Smoke / Water-Quench emitter descriptor (64 bytes).
struct VdbEmitterGpu {
	VdbVec4 posAndRadiusM;	 // xyz = world position (m), w = injection radius (m)
	VdbVec4 velAndWaterRate; // xyz = exhaust velocity (m/s), w = liquid water quench flux (kg/(m^3*s))
	VdbVec4 chemRates; // x = fuel rate (/s), y = target tempExcessK, z = soot rate (/s), w = steam rate (/s)
	VdbUint4 typeAndFlags; // x = VdbEmitterType, y = active (>0), z = overwriteVelocity (>0), w = pad
};
static_assert( sizeof( VdbEmitterGpu ) == 64, "VdbEmitterGpu ABI" );

// World-space radiant heat probe (compatible with ThermomechanicalPhase surface elements, 32 bytes).
struct VdbRadiantProbeGpu {
	VdbVec4 posAndRadiusM;		 // xyz = world position (m), w = integration radius (m)
	VdbVec4 normalAndEmissivity; // xyz = receiver unit normal, w = receiver emissivity [0..1]
};
static_assert( sizeof( VdbRadiantProbeGpu ) == 32, "VdbRadiantProbeGpu ABI" );

// Exported radiant & convective heat flux (compatible with ThermoEnvForcing::tempHeatRainQuench.y, 32 bytes).
struct VdbRadiantHeatSample {
	VdbVec4 heatFluxAndGasState; // x = radiantHeatFluxWm2, y = convectiveHeatFluxWm2, z = localGasTempK, w =
								 // localSteamDensity
	VdbVec4 sootFuelSpeedMask; // x = localSoot, y = localFuel, z = localGasSpeedMps, w = activeSampleMask (>0)
};
static_assert( sizeof( VdbRadiantHeatSample ) == 32, "VdbRadiantHeatSample ABI" );

enum VdbSolidObstacleType : uint32_t {
	VdbObstacleBox = 0u,
	VdbObstacleSphere = 1u,
	VdbObstacleCylinderZ = 2u,
	VdbObstaclePlane = 3u,
};

// Batty-Bridson cut-cell solid obstacle descriptor for SparseFluidVdb MGPCG (48 bytes).
struct VdbSolidObstacleGpu {
	VdbVec4 p0AndType;	  // xyz = center (m), w = bitcast<float>(VdbSolidObstacleType)
	VdbVec4 p1AndRadius;  // xyz = halfExtents / unit normal, w = radius (m) or plane offset d
	VdbVec4 velAndActive; // xyz = solid linear velocity (m/s), w = active (>0)
};
static_assert( sizeof( VdbSolidObstacleGpu ) == 48, "VdbSolidObstacleGpu ABI" );

// Matrix-free 4-level sparse brick MGPCG level/pass uniform block (64 bytes).
struct VdbMgpcgParams {
	uint32_t levelIndex;	  // 0 (8^3/brick), 1 (4^3/brick), 2 (2^3/brick), 3 (1^3/brick)
	uint32_t cellDimPerBrick; // 8, 4, 2, 1
	uint32_t cellShift;		  // 3, 2, 1, 0
	uint32_t cellMask;		  // 7, 3, 1, 0

	uint32_t obstacleCount;
	uint32_t smootherSweeps;
	uint32_t reverseParity; // 0 = Red->Black (pre-smooth), 1 = Black->Red (symmetric post-smooth)
	uint32_t pcgMode;		// 0 = init r=b, 1 = x+=alpha*d; r-=alpha*q, 2 = d=z+beta*d

	float omega;
	float cutCellMinTheta;
	float invDxM;
	float dxM;

	uint32_t activeBrickLimit;
	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
};
static_assert( sizeof( VdbMgpcgParams ) == 64, "VdbMgpcgParams ABI" );

// GPU-resident PCG scalar state (32 bytes) avoiding CPU/GPU synchronization stalls inside MGPCG loops.
struct VdbPcgScalarsGpu {
	float rzCurrent;
	float rzPrev;
	float dqDot;
	float alpha;
	float beta;
	float residualNormSq;
	float rhsNormSq;
	uint32_t iterIndex;
};
static_assert( sizeof( VdbPcgScalarsGpu ) == 32, "VdbPcgScalarsGpu ABI" );

// Unified Sparse VDB simulation parameters (176 bytes, 16-byte aligned).
struct VdbSimParams {
	uint32_t brickDimX;
	uint32_t brickDimY;
	uint32_t brickDimZ;
	uint32_t maxActiveBricks;

	uint32_t emitterCount;
	uint32_t probeCount;
	uint32_t useBfecc;
	uint32_t parity;

	uint32_t pressureIters;
	uint32_t stepIndex;
	uint32_t enableCombustion;
	uint32_t enableVorticity;

	float originX;
	float originY;
	float originZ;
	float voxelDxM;

	float invVoxelDxM;
	float dtS;
	float velocityDamping;
	float scalarDamping;

	float vorticityEps;
	float bfeccClampStrength;
	float ignitionTempK;
	float ignitionSoftBandK;

	float arrheniusPreExpPerS;
	float arrheniusActivationK;
	float combustionHeatReleaseK;
	float sootYieldPerFuel;

	float combustionExpansionScale;
	float maxTempExcessK;
	float quenchLatentCoolingK;
	float quenchDirectCoolingK;

	float quenchFuelSuppression;
	float steamYieldPerWater;
	float steamExpansionScale;
	float sootO2Depletion;

	float steamO2Depletion;
	float thermalBuoyancyMps2PerK;
	float steamBuoyancyMps2;
	float sootGravityMps2;

	float radiativeCoolingRatePerS;
	float ambientTempK;
	float sorOmega;
	float haloActivationEps;
};
static_assert( sizeof( VdbSimParams ) == 176, "VdbSimParams ABI" );

namespace detail {

#ifdef __METAL_VERSION__
inline VdbHalf4 vdbPackHalf4( VdbVec4 v ) {
	return metal::half4( v );
}
inline VdbVec4 vdbUnpackHalf4( VdbHalf4 h ) {
	return metal::float4( h );
}
#else
inline uint16_t vdbFloatToHalfBits( float x ) noexcept {
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	const uint32_t sign = ( bits >> 16u ) & 0x8000u;
	const int32_t exp = int32_t( ( bits >> 23u ) & 0xFFu ) - 127 + 15;
	const uint32_t mant = bits & 0x007FFFFFu;
	if ( exp <= 0 ) {
		if ( exp < -10 )
			return uint16_t( sign );
		const uint32_t fullMant = 0x00800000u | mant;
		const uint32_t shift = uint32_t( 14 - exp );
		const uint32_t roundBias = ( ( 1u << ( shift - 1u ) ) - 1u ) + ( ( fullMant >> shift ) & 1u );
		return uint16_t( sign | ( ( fullMant + roundBias ) >> shift ) );
	}
	if ( exp >= 31 )
		return uint16_t( sign | 0x7BFFu ); // Clamp to finite max half (65504)
	const uint32_t roundBias = 0x00000FFFu + ( ( mant >> 13u ) & 1u );
	const uint32_t rounded = ( uint32_t( exp ) << 10u ) + ( ( mant + roundBias ) >> 13u );
	if ( rounded >= 0x7C00u )
		return uint16_t( sign | 0x7BFFu );
	return uint16_t( sign | rounded );
}

inline float vdbHalfBitsToFloat( uint16_t h ) noexcept {
	const uint32_t sign = uint32_t( h & 0x8000u ) << 16u;
	const uint32_t exp = ( h >> 10u ) & 0x1Fu;
	const uint32_t mant = h & 0x03FFu;
	uint32_t bits = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			bits = sign;
		} else {
			uint32_t m = mant;
			int32_t e = -14;
			while ( ( m & 0x0400u ) == 0u ) {
				m <<= 1u;
				--e;
			}
			m &= 0x03FFu;
			bits = sign | ( uint32_t( e + 127 ) << 23u ) | ( m << 13u );
		}
	} else if ( exp == 31u ) {
		bits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		bits = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.f;
	std::memcpy( &out, &bits, sizeof( out ) );
	return out;
}

inline VdbHalf4 vdbPackHalf4( VdbVec4 v ) noexcept {
	return VdbHalf4{
		vdbFloatToHalfBits( v.x ),
		vdbFloatToHalfBits( v.y ),
		vdbFloatToHalfBits( v.z ),
		vdbFloatToHalfBits( v.w ),
	};
}

inline VdbVec4 vdbUnpackHalf4( VdbHalf4 h ) noexcept {
	return VdbVec4{
		vdbHalfBitsToFloat( h.x ),
		vdbHalfBitsToFloat( h.y ),
		vdbHalfBitsToFloat( h.z ),
		vdbHalfBitsToFloat( h.w ),
	};
}
#endif

inline uint32_t vdbCoarseIndex( uint32_t bx, uint32_t by, uint32_t bz, uint32_t dimX, uint32_t dimY ) {
	return ( bz * dimY + by ) * dimX + bx;
}

inline uint32_t vdbLocalVoxelIndex( uint32_t lx, uint32_t ly, uint32_t lz ) {
	return ( lz << 6u ) | ( ly << 3u ) | lx;
}

inline uint32_t vdbPoolVoxelOffset( uint32_t brickSlot, uint32_t lx, uint32_t ly, uint32_t lz ) {
	return ( brickSlot << 9u ) | ( ( lz << 6u ) | ( ly << 3u ) | lx );
}

} // namespace detail

} // namespace frontier
} // namespace fluids
} // namespace physics
} // namespace engine
