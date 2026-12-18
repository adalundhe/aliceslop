#pragma once
#ifndef ORRA_PHYSICS_DEFORMATION_NESTED_CLIPMAP_H
#define ORRA_PHYSICS_DEFORMATION_NESTED_CLIPMAP_H

// ============================================================================
// Authoritative 3-Cascade Nested Toroidal Poroelastic Deformation Clipmap
// + Sparse Persistent Delta Page Cache Shared CPU (C++20) <-> Metal GPU (MSL) ABI.
//
// Unifies Terrain Rendering, Volumetric SDF, ParallelSolver rigid contacts, and
// FullBodyIK/TerrainIK feet under ONE authoritative deformation owner:
//   - Cascade 0 (Micro-Tread):      1.5 cm pitch (512x512 = 7.68 m x 7.68 m)
//                                   44.4x finer texel area than 10 cm!
//   - Cascade 1 (Mid-Field):        6.0 cm pitch (512x512 = 30.72 m x 30.72 m)
//   - Cascade 2 (Macro Persistent): 24.0 cm pitch (512x512 = 122.88 m x 122.88 m)
//
// Texture layout per cascade (RGBA16Float, 2.0 MiB each):
//   stateTex: x=plasticDepthMm (>=0), y=elasticDeflectionMm (>=0),
//             z=compaction01 [0..1],  w=porePressureKPa (signed: >0 Biot, <0 suction)
//   auxTex:   x=rimHeightMm (>=0),    y=squeezedWaterMm (>=0),
//             z=shearSlipXMm,         w=shearSlipYMm
// Net surface elevation offset: netDisplacementMm = aux.x - state.x - state.y
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_NDEF_CONST constant
#define ORRA_NDEF_THREAD thread
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_NDEF_CONST inline constexpr
#define ORRA_NDEF_THREAD
#endif

namespace engine {
namespace physics {
namespace deformation {
namespace multiscale {

#ifdef __METAL_VERSION__
using NdefF2 = metal::float2;
using NdefF4 = metal::float4;
#else
using NdefF2 = simd_float2;
using NdefF4 = simd_float4;
#endif

ORRA_NDEF_CONST uint32_t kNestedCascadeCount = 3u;
ORRA_NDEF_CONST uint32_t kNestedGridSize = 512u;
ORRA_NDEF_CONST uint32_t kNestedGridMask = 511u;
ORRA_NDEF_CONST uint32_t kNestedTileSize = 16u;
ORRA_NDEF_CONST uint32_t kNestedTileCells = kNestedTileSize * kNestedTileSize; // 256
ORRA_NDEF_CONST uint32_t kNestedTilesPerAxis = 32u;
ORRA_NDEF_CONST uint32_t kNestedTotalTiles = 1024u;
ORRA_NDEF_CONST uint32_t kNestedActiveMaskWords = 32u;
ORRA_NDEF_CONST uint32_t kNestedMaxRelaxSubsteps = 4u;
ORRA_NDEF_CONST uint32_t kNestedMaxStampsPerDispatch = 64u;
ORRA_NDEF_CONST float kNestedPi = 3.14159265358979323846f;

enum NestedSubstrateKind : uint32_t {
	NestedSubstrateSoilMud = 0u,
	NestedSubstrateSnow = 1u,
	NestedSubstrateTurf = 2u,
	NestedSubstrateSandGravel = 3u,
	NestedSubstratePaving = 4u,
};

enum NestedStampShape : uint32_t {
	NestedShapeEllipse = 0u,
	NestedShapeCapsule = 1u,
	NestedShapeBootSole = 2u,	// Anatomical heel + arch bridge + forefoot/toe-off + tread lugs
	NestedShapeBladeGouge = 3u, // Narrow dragged weapon / steel furrow with side berms
};

// Multi-scale poroelastic deformation stamp (96 bytes, identical across all 3 cascades).
struct NestedDeformStamp {
	NdefF4 centerAndRadius; // xy = world cm, z = halfLengthCm, w = halfWidthCm
	NdefF4 dirAndShear;		// xy = unit forward dir, zw = shear traction force XY (N)
	NdefF4 loadAndSuction;	// x = normalForceN, y = durationS, z = liftVelMps, w = rimWidthCm
	NdefF4 mechanical;		// x = youngsModulusPa, y = yieldStressPa, z = compliancePerPa, w = layerThicknessMm
	NdefF4 poroelastic;		// x = porosity, y = hydraulicConductivityMps, z = saturation01, w = cohesionPa
	uint32_t substrateKind;
	uint32_t shapeKind;
	float rimAreaScale; // Exact analytical I_in / I_rim volume-conserving berm height ratio
	float treadLugAmp;	// Boot sole lug modulation [0..0.35] or blade furrow sharpness
};
static_assert( sizeof( NestedDeformStamp ) == 96, "NestedDeformStamp ABI mismatch" );

// Per-cascade toroidal window + precomputed poroelastic relaxation parameters (112 bytes).
struct NestedCascadeParams {
	int32_t originCellX; // Always aligned to kNestedTileSize (16) for exact tile persistence!
	int32_t originCellY;
	int32_t oldOriginCellX;
	int32_t oldOriginCellY;
	uint32_t cascadeIndex;
	uint32_t stampCount;
	uint32_t gridSize;
	float pitchCm;
	float dt;
	float elasticRelaxTauS;
	float poreDiffusivityM2S;
	float verticalDrainRatePerS;
	float storageMmPerKPa;
	float snowSinterRatePerS;
	float rainWashRatePerS;
	float snowFillMmPerS;
	float ambientTempK;
	uint32_t substeps;
	uint32_t useActiveTiles;
	float elasticDecay;
	float drainDecay;
	float sinterGain;
	float washDecay;
	float poreAlpha;
	float snowFillStep;
	float pad0;
	float pad1;
	float pad2;
};
static_assert( sizeof( NestedCascadeParams ) == 112, "NestedCascadeParams ABI mismatch" );

// Indirect dispatch arguments matching MTLDispatchThreadgroupsIndirectArguments (16 bytes).
struct NestedDeformIndirectArgs {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
	uint32_t activeTileCount;
};
static_assert( sizeof( NestedDeformIndirectArgs ) == 16, "NestedDeformIndirectArgs ABI mismatch" );

// Quantized lossless-precision (0.01 mm = 10 micron) persistent delta cell (8 bytes).
struct PackedDeformCell {
	uint16_t plasticDepth10um; // 0.01 mm step, range [0..655.35 mm]
	uint16_t rimHeight10um;	   // 0.01 mm step, range [0..655.35 mm]
	uint8_t compactionU8;	   // [0..1] * 255
	uint8_t water100um;		   // 0.1 mm step, range [0..25.5 mm]
	int8_t shearX100um;		   // 0.1 mm step, range [-12.7..12.7 mm]
	int8_t shearY100um;		   // 0.1 mm step, range [-12.7..12.7 mm]
};
static_assert( sizeof( PackedDeformCell ) == 8, "PackedDeformCell ABI mismatch" );

ORRA_NDEF_CONST uint32_t kDeformTileFlagMarkActive = 1u << 0u;
ORRA_NDEF_CONST uint32_t kDeformTileFlagHasLogicalTile = 1u << 1u;

inline uint32_t packDeformRestoreFlags( bool markActive, uint32_t logicalTileX, uint32_t logicalTileY ) {
	if ( !markActive )
		return 0u;
	return kDeformTileFlagMarkActive | kDeformTileFlagHasLogicalTile | ( ( logicalTileX & 0xFFu ) << 8u ) |
		   ( ( logicalTileY & 0xFFu ) << 16u );
}

// Descriptor for GPU evict / restore / clear of a single 16x16 toroidal tile (16 bytes).
struct DeformTileTransferDesc {
	uint32_t physTileX;	   // physical tile X in [0..31]
	uint32_t physTileY;	   // physical tile Y in [0..31]
	uint32_t stagingIndex; // index into staging cell buffer (0xFFFFFFFFu = zero-clear tile)
	uint32_t flags; // bit 0 = mark active after restore; bit 1 = logicalTileXY packed in [8..15]/[16..23]
};
static_assert( sizeof( DeformTileTransferDesc ) == 16, "DeformTileTransferDesc ABI mismatch" );

// Unified authoritative surface deformation sample returned to Terrain, Volumetric SDF, Physics & IK (32
// bytes).
struct NestedDeformSample {
	float netDisplacementMm; // aux.x - state.x - state.y (positive = raised rim, negative = depression)
	float plasticDepthMm;
	float rimHeightMm;
	float squeezedWaterMm;
	float compaction01;
	float porePressureKPa;
	uint32_t cascadeIndex; // 0 = 1.5 cm micro, 1 = 6 cm mid, 2 = 24 cm macro, 3 = outside all cascades
	float validWeight;	   // [0..1]
};
static_assert( sizeof( NestedDeformSample ) == 32, "NestedDeformSample ABI mismatch" );

// Compact descriptor for all 3 cascades used by unified GPU sampling (64 bytes).
struct NestedClipmapLookupUniforms {
	int32_t originCellX[4]; // [0..2] = cascade 0..2, [3] = unused
	int32_t originCellY[4]; // [0..2] = cascade 0..2, [3] = unused
	float pitchCm[4];		// [0..2] = cascade 0..2, [3] = cascadeBlendTiles (in 16-cell tiles)
	float invPitchCm[4];	// [0..2] = cascade 0..2, [3] = cascadeBlendCells (cascadeBlendTiles * 16)
};
static_assert( sizeof( NestedClipmapLookupUniforms ) == 64, "NestedClipmapLookupUniforms ABI mismatch" );

namespace ndef_detail {

inline float ndefClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return metal::clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float ndefMax( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return std::max( a, b );
#endif
}

inline float ndefMin( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return std::min( a, b );
#endif
}

inline float ndefAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::abs( x );
#endif
}

inline float ndefSqrt( float x ) {
#ifdef __METAL_VERSION__
	return metal::sqrt( x );
#else
	return std::sqrt( x );
#endif
}

inline float ndefCos( float x ) {
#ifdef __METAL_VERSION__
	return metal::cos( x );
#else
	return std::cos( x );
#endif
}

inline float ndefRound( float x ) {
#ifdef __METAL_VERSION__
	return metal::rint( x );
#else
	return std::nearbyint( x );
#endif
}

inline float ndefExp( float x ) {
#ifdef __METAL_VERSION__
	return metal::exp( x );
#else
	return std::exp( x );
#endif
}

} // namespace ndef_detail

// Exact packing/unpacking of persistent 16x16 delta cells (sub-0.01 mm precision).
inline PackedDeformCell packDeformCell( NdefF4 state, NdefF4 aux ) {
	PackedDeformCell c{};
	c.plasticDepth10um =
		uint16_t( ndef_detail::ndefClamp( ndef_detail::ndefRound( state.x * 100.0f ), 0.0f, 65535.0f ) );
	c.rimHeight10um =
		uint16_t( ndef_detail::ndefClamp( ndef_detail::ndefRound( aux.x * 100.0f ), 0.0f, 65535.0f ) );
	c.compactionU8 =
		uint8_t( ndef_detail::ndefClamp( ndef_detail::ndefRound( state.z * 255.0f ), 0.0f, 255.0f ) );
	c.water100um = uint8_t( ndef_detail::ndefClamp( ndef_detail::ndefRound( aux.y * 10.0f ), 0.0f, 255.0f ) );
	c.shearX100um =
		int8_t( ndef_detail::ndefClamp( ndef_detail::ndefRound( aux.z * 10.0f ), -127.0f, 127.0f ) );
	c.shearY100um =
		int8_t( ndef_detail::ndefClamp( ndef_detail::ndefRound( aux.w * 10.0f ), -127.0f, 127.0f ) );
	return c;
}

inline void unpackDeformCell( PackedDeformCell c, ORRA_NDEF_THREAD NdefF4& outState,
							  ORRA_NDEF_THREAD NdefF4& outAux ) {
	outState =
		NdefF4{ float( c.plasticDepth10um ) * 0.01f, 0.0f, float( c.compactionU8 ) * ( 1.0f / 255.0f ), 0.0f };
	outAux = NdefF4{ float( c.rimHeight10um ) * 0.01f, float( c.water100um ) * 0.1f,
					 float( c.shearX100um ) * 0.1f, float( c.shearY100um ) * 0.1f };
}

inline float nestedNetDisplacementMm( NdefF4 state, NdefF4 aux ) {
	return aux.x - state.x - state.y;
}

inline float nestedComputeRimAreaScale( float halfLengthCm, float halfWidthCm, float rimWidthCm ) {
	const float minR = ndef_detail::ndefMax( 1.0f, ndef_detail::ndefMin( halfLengthCm, halfWidthCm ) );
	const float dr = ndef_detail::ndefMax( 0.25f, rimWidthCm / minR );
	return 15.0f / ( 32.0f * dr * ( 1.0f + 0.5f * dr ) );
}

// Evaluates normalized contact radius r (<= 1 inside footprint, (1, 1+dr) inside rim)
// and local anatomical/furrow pressure weighting wMod for all 4 stamp shapes!
inline void evalNestedStampProfile( uint32_t shapeKind, float uCm, float vCm, float halfL, float halfW,
									float treadLugAmp, ORRA_NDEF_THREAD float& outR,
									ORRA_NDEF_THREAD float& outWeightMod ) {
	outWeightMod = 1.0f;
	if ( shapeKind == NestedShapeBootSole ) {
		const float uNorm = uCm / halfL; // -1 = back of heel, 0 = arch, +1 = tip of toe
		// Anatomical sole width envelope: slightly pinched in the arch, widest across metatarsal ball.
		const float archPinch = ndef_detail::ndefExp( -( ( uNorm + 0.10f ) * ( uNorm + 0.10f ) ) / 0.07f );
		const float toeTaper =
			( uNorm > 0.65f ) ? ndef_detail::ndefClamp( 1.0f - ( uNorm - 0.65f ) * 0.85f, 0.45f, 1.0f ) : 1.0f;
		const float localHalfW = halfW * ( 1.0f - 0.28f * archPinch ) * toeTaper;
		const float rnU = uNorm;
		const float rnV = vCm / ndef_detail::ndefMax( 0.75f, localHalfW );
		// Superellipse sole outline (p = 2.6 gives crisp heel & forefoot silhouette vs blurry oval).
		const float aU = ndef_detail::ndefAbs( rnU );
		const float aV = ndef_detail::ndefAbs( rnV );
		outR = ndef_detail::ndefSqrt( aU * aU * ndef_detail::ndefSqrt( aU + 1e-5f ) +
									  aV * aV * ndef_detail::ndefSqrt( aV + 1e-5f ) );

		// Biomechanical pressure distribution: peak heel pad (-0.65), relieved arch (-0.08),
		// peak metatarsal ball (+0.48) & toe-off ridge (+0.82) + optional tread lug ribs.
		const float heelPad =
			1.15f * ndef_detail::ndefExp( -( ( uNorm + 0.62f ) * ( uNorm + 0.62f ) ) / 0.10f );
		const float ballPad =
			1.22f * ndef_detail::ndefExp( -( ( uNorm - 0.48f ) * ( uNorm - 0.48f ) ) / 0.14f );
		const float toeRidge =
			0.75f * ndef_detail::ndefExp( -( ( uNorm - 0.82f ) * ( uNorm - 0.82f ) ) / 0.03f );
		const float basePressure = 0.28f + heelPad + ballPad + toeRidge;
		const float lug = 1.0f + ndef_detail::ndefClamp( treadLugAmp, 0.0f, 0.35f ) *
									 ndef_detail::ndefCos( uCm * ( 2.0f * kNestedPi / 3.2f ) );
		outWeightMod = ndef_detail::ndefClamp( basePressure * lug, 0.22f, 1.55f );
		return;
	}
	if ( shapeKind == NestedShapeBladeGouge || shapeKind == NestedShapeCapsule ) {
		const float segHalfL = ndef_detail::ndefMax( 0.0f, halfL - halfW );
		const float clampedU = ndef_detail::ndefClamp( uCm, -segHalfL, segHalfL );
		const float du = uCm - clampedU;
		const float dist = ndef_detail::ndefSqrt( du * du + vCm * vCm );
		outR = dist / ndef_detail::ndefMax( 0.5f, halfW );
		if ( shapeKind == NestedShapeBladeGouge ) {
			// Taper slightly at blade entry/exit tips, razor-crisp center groove.
			const float tipFade =
				1.0f - 0.25f * ndef_detail::ndefClamp( ( ndef_detail::ndefAbs( uCm ) / halfL ) *
														   ( ndef_detail::ndefAbs( uCm ) / halfL ),
													   0.0f, 1.0f );
			outWeightMod = 1.15f * tipFade;
		}
		return;
	}
	// NestedShapeEllipse
	const float eu = uCm / halfL;
	const float ev = vCm / halfW;
	outR = ndef_detail::ndefSqrt( eu * eu + ev * ev );
}

#undef ORRA_NDEF_CONST
#undef ORRA_NDEF_THREAD

} // namespace multiscale
} // namespace deformation
} // namespace physics
} // namespace engine

#endif // ORRA_PHYSICS_DEFORMATION_NESTED_CLIPMAP_H
