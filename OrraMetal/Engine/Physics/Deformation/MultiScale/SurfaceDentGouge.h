#pragma once
#ifndef ORRA_PHYSICS_DEFORMATION_SURFACE_DENT_GOUGE_H
#define ORRA_PHYSICS_DEFORMATION_SURFACE_DENT_GOUGE_H

// ============================================================================
// Arbitrary 3D Object Surface Dent, Gouge & Plastic Strain Field
// Shared CPU (C++20) <-> Metal GPU (MSL) ABI & Evaluators.
//
// Extends deformation off flat ground onto ANY 3D object (steel armor/shields,
// painted/charred wooden doors & beams, stone pillars, brick walls, soft tissue):
//  - Compact EXACTLY 32-byte `SurfaceDentStamp` (4 stamps per 128 B M5 cache line!)
//    storing object-local position, octahedral 3D impact axis & strike tangent,
//    dent depth (mm), gouge length/width (mm), plastic rim ratio, exposed interior
//    stratum depth (mm), and Inglis-Neuber fracture stress concentration factor K_t!
//  - Outputs displaced 3D surface position, analytical perturbed normal, exposed
//    interior stratum depth (feeding StratifiedInterior to reveal bright steel
//    under rust or heartwood under paint/char!), equivalent plastic strain, and
//    accumulated fracture stress concentration K_t (feeding DestructionSystem!).
//  - Runs identically on 18-core CPU and 40-core Metal GPU with 0 steady-state allocs!
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_DENT_CONST constant
#define ORRA_DENT_DEV const device
#define ORRA_DENT_THREAD thread
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_DENT_CONST inline constexpr
#define ORRA_DENT_DEV const
#define ORRA_DENT_THREAD
#endif

namespace engine {
namespace physics {
namespace deformation {
namespace multiscale {

#ifdef __METAL_VERSION__
using DentF3 = metal::float3;
using DentF4 = metal::float4;
#else
using DentF3 = simd_float3;
using DentF4 = simd_float4;
#endif

ORRA_DENT_CONST uint32_t kMaxSurfaceDentStampsPerObject = 64u;
ORRA_DENT_CONST float kDentRimRatioMax = 1.5f;

enum SurfaceDentArchetype : uint8_t {
	DentArchetypeSteelArmor = 0u,
	DentArchetypeWoodTimber = 1u,
	DentArchetypeStoneMasonry = 2u,
	DentArchetypeSoftTissue = 3u,
};

enum SurfaceDentShape : uint8_t {
	DentShapeBluntImpact = 0u, // Circular/elliptical armor dent or stone spall crater
	DentShapeSwordGouge = 1u,  // Elongated sharp capsule slash/scratch exposing deep strata
};

// EXACTLY 32 bytes (4 stamps per 128 B Apple Silicon cache line, zero wasted padding!).
struct SurfaceDentStamp {
	float posLocalXCm;			   // 0..3
	float posLocalYCm;			   // 4..7
	float posLocalZCm;			   // 8..11
	int16_t impactAxisOctX;		   // 12..13 (octahedral snorm16 unit impact normal)
	int16_t impactAxisOctY;		   // 14..15
	int16_t strikeTangentOctX;	   // 16..17 (octahedral snorm16 unit gouge strike tangent)
	int16_t strikeTangentOctY;	   // 18..19
	uint16_t dentDepth10um;		   // 20..21 (0.01 mm step, range [0..655.35 mm])
	uint16_t gougeLength100um;	   // 22..23 (0.1 mm step, range [0..6553.5 mm])
	uint16_t gougeWidth100um;	   // 24..25 (0.1 mm step, range [0..6553.5 mm])
	uint16_t exposedStratum10um;   // 26..27 (0.01 mm step, exposed interior stratum depth)
	uint16_t stressConcQ88;		   // 28..29 (Q8.8 Inglis-Neuber K_t >= 1.0)
	uint8_t rimRatioUnorm8;		   // 30     (plastic rim heave ratio in [0..1.5])
	uint8_t shapeAndMaterialFlags; // 31     ([0..3]=archetype, [4..7]=shape)
};
static_assert( sizeof( SurfaceDentStamp ) == 32, "SurfaceDentStamp MUST be exactly 32 bytes" );

// Evaluation parameters shared across CPU & Metal GPU (32 bytes).
struct SurfaceDentEvalParams {
	uint32_t sampleCount;
	uint32_t stampCount;
	float rimWidthScale;
	float maxStressConcentrationKt;
	float plasticStrainDepthRefMm;
	float maxDentDepthMm;
	float pad0;
	float pad1;
};
static_assert( sizeof( SurfaceDentEvalParams ) == 32, "SurfaceDentEvalParams ABI mismatch" );

// Surface sample query in object-local coordinates (32 bytes).
struct SurfaceDentQueryInput {
	DentF4 posLocalCmAndBaseDepthMm; // xyz = object-local pos (cm), w = pre-existing weathered depth (mm)
	DentF4 baseNormalLocalAndPad;	 // xyz = unit object-local base surface normal, w = unused
};
static_assert( sizeof( SurfaceDentQueryInput ) == 32, "SurfaceDentQueryInput ABI mismatch" );

// Evaluated 3D dent/gouge displacement, normal, stratigraphy & fracture coupling (48 bytes).
struct SurfaceDentEvalOutput {
	DentF4 displacedPosLocalAndHeightMm; // xyz = displaced local pos (cm), w = signed height delta (mm)
	DentF4 perturbedNormalAndStratumMm;	 // xyz = perturbed unit normal, w = exposedStratumDepthMm ->
										 // StratifiedInterior!
	DentF4 strainKtRimDent;				 // x = plasticStrain01, y = fractureStressConcKt -> DestructionSystem!,
										 // z = rimHeaveMm (>=0), w = dentDepthMm (>=0)
};
static_assert( sizeof( SurfaceDentEvalOutput ) == 48, "SurfaceDentEvalOutput ABI mismatch" );

namespace dent_detail {

inline float dentAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::abs( x );
#endif
}

inline float dentMin( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return std::min( a, b );
#endif
}

inline float dentMax( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return std::max( a, b );
#endif
}

inline float dentClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return metal::clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float dentSqrt( float x ) {
#ifdef __METAL_VERSION__
	return metal::sqrt( x );
#else
	return std::sqrt( x );
#endif
}

inline float dentRound( float x ) {
#ifdef __METAL_VERSION__
	return metal::rint( x );
#else
	return std::nearbyint( x );
#endif
}

inline float dentDot3( DentF3 a, DentF3 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline DentF3 dentCross3( DentF3 a, DentF3 b ) {
	return DentF3{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

inline DentF3 dentNormalize3( DentF3 v ) {
	const float len = dentSqrt( dentDot3( v, v ) );
	if ( len > 1e-7f ) {
		const float inv = 1.0f / len;
		return DentF3{ v.x * inv, v.y * inv, v.z * inv };
	}
	return DentF3{ 0.0f, 0.0f, 1.0f };
}

inline void encodeOctUnit3( DentF3 v, ORRA_DENT_THREAD int16_t& outX, ORRA_DENT_THREAD int16_t& outY ) {
	const DentF3 n = dentNormalize3( v );
	const float invL1 = 1.0f / dentMax( 1e-7f, dentAbs( n.x ) + dentAbs( n.y ) + dentAbs( n.z ) );
	float ox = n.x * invL1;
	float oy = n.y * invL1;
	if ( n.z < 0.0f ) {
		const float sx = ( ox >= 0.0f ) ? 1.0f : -1.0f;
		const float sy = ( oy >= 0.0f ) ? 1.0f : -1.0f;
		const float tx = ( 1.0f - dentAbs( oy ) ) * sx;
		const float ty = ( 1.0f - dentAbs( ox ) ) * sy;
		ox = tx;
		oy = ty;
	}
	outX = int16_t( dentClamp( dentRound( ox * 32767.0f ), -32767.0f, 32767.0f ) );
	outY = int16_t( dentClamp( dentRound( oy * 32767.0f ), -32767.0f, 32767.0f ) );
}

inline DentF3 decodeOctUnit3( int16_t ix, int16_t iy ) {
	const float ox = float( ix ) * ( 1.0f / 32767.0f );
	const float oy = float( iy ) * ( 1.0f / 32767.0f );
	const float nz = 1.0f - dentAbs( ox ) - dentAbs( oy );
	float nx = ox;
	float ny = oy;
	if ( nz < 0.0f ) {
		const float sx = ( ox >= 0.0f ) ? 1.0f : -1.0f;
		const float sy = ( oy >= 0.0f ) ? 1.0f : -1.0f;
		nx = ( 1.0f - dentAbs( oy ) ) * sx;
		ny = ( 1.0f - dentAbs( ox ) ) * sy;
	}
	return dentNormalize3( DentF3{ nx, ny, nz } );
}

} // namespace dent_detail

inline SurfaceDentStamp packSurfaceDentStamp( DentF3 posLocalCm, DentF3 impactAxisLocal,
											  DentF3 strikeTangentLocal, float dentDepthMm, float gougeLengthMm,
											  float gougeWidthMm, float plasticRimRatio,
											  float exposedStratumDepthMm, float stressConcentrationKt,
											  SurfaceDentArchetype archetype, SurfaceDentShape shape ) {
	SurfaceDentStamp s{};
	s.posLocalXCm = posLocalCm.x;
	s.posLocalYCm = posLocalCm.y;
	s.posLocalZCm = posLocalCm.z;
	const DentF3 axis = dent_detail::dentNormalize3( impactAxisLocal );
	dent_detail::encodeOctUnit3( axis, s.impactAxisOctX, s.impactAxisOctY );
	const float rawTDotA = dent_detail::dentDot3( strikeTangentLocal, axis );
	const DentF3 projT{ strikeTangentLocal.x - axis.x * rawTDotA, strikeTangentLocal.y - axis.y * rawTDotA,
						strikeTangentLocal.z - axis.z * rawTDotA };
	DentF3 orthoT{};
	if ( dent_detail::dentDot3( projT, projT ) > 1e-6f ) {
		orthoT = dent_detail::dentNormalize3( projT );
	} else {
		const DentF3 ref =
			( dent_detail::dentAbs( axis.z ) < 0.9f ) ? DentF3{ 0.0f, 0.0f, 1.0f } : DentF3{ 1.0f, 0.0f, 0.0f };
		orthoT = dent_detail::dentNormalize3( dent_detail::dentCross3( ref, axis ) );
	}
	dent_detail::encodeOctUnit3( orthoT, s.strikeTangentOctX, s.strikeTangentOctY );
	s.dentDepth10um =
		uint16_t( dent_detail::dentClamp( dent_detail::dentRound( dentDepthMm * 100.0f ), 0.0f, 65535.0f ) );
	s.gougeLength100um =
		uint16_t( dent_detail::dentClamp( dent_detail::dentRound( gougeLengthMm * 10.0f ), 1.0f, 65535.0f ) );
	s.gougeWidth100um =
		uint16_t( dent_detail::dentClamp( dent_detail::dentRound( gougeWidthMm * 10.0f ), 1.0f, 65535.0f ) );
	s.exposedStratum10um = uint16_t(
		dent_detail::dentClamp( dent_detail::dentRound( exposedStratumDepthMm * 100.0f ), 0.0f, 65535.0f ) );
	s.stressConcQ88 = uint16_t(
		dent_detail::dentClamp( dent_detail::dentRound( stressConcentrationKt * 256.0f ), 256.0f, 65535.0f ) );
	s.rimRatioUnorm8 = uint8_t( dent_detail::dentClamp(
		dent_detail::dentRound( ( plasticRimRatio / kDentRimRatioMax ) * 255.0f ), 0.0f, 255.0f ) );
	s.shapeAndMaterialFlags =
		uint8_t( ( uint8_t( archetype ) & 0x0Fu ) | ( ( uint8_t( shape ) & 0x0Fu ) << 4u ) );
	return s;
}

// Evaluates arbitrary 3D object dent/gouge field at `(posLocalCm, baseNormalLocal)`
// identically on 18-core CPU and 40-core Metal GPU!
inline SurfaceDentEvalOutput evaluateSurfaceDentField( SurfaceDentQueryInput query,
													   ORRA_DENT_DEV SurfaceDentStamp* stamps,
													   SurfaceDentEvalParams params ) {
	const DentF3 posCm{ query.posLocalCmAndBaseDepthMm.x, query.posLocalCmAndBaseDepthMm.y,
						query.posLocalCmAndBaseDepthMm.z };
	const DentF3 baseN = dent_detail::dentNormalize3(
		DentF3{ query.baseNormalLocalAndPad.x, query.baseNormalLocalAndPad.y, query.baseNormalLocalAndPad.z } );

	float totalDentMm = 0.0f;
	float totalRimMm = 0.0f;
	float maxExposedStratumMm = dent_detail::dentMax( 0.0f, query.posLocalCmAndBaseDepthMm.w );
	float accumKtExcessSq = 0.0f;
	DentF3 gradSum{ 0.0f, 0.0f, 0.0f }; // d(heightCm)/d(posLocalCm) tangential gradient

	const uint32_t count = ( params.stampCount < kMaxSurfaceDentStampsPerObject )
							   ? params.stampCount
							   : kMaxSurfaceDentStampsPerObject;
	const float rimWidthScale = dent_detail::dentMax( 0.25f, params.rimWidthScale );

	for ( uint32_t i = 0u; i < count; ++i ) {
		const SurfaceDentStamp st = stamps[i];
		const float depthMm = float( st.dentDepth10um ) * 0.01f;
		if ( depthMm <= 1e-4f )
			continue;

		const float halfLenCm = 0.5f * ( float( st.gougeLength100um ) * 0.01f ); // 0.1 mm -> 0.01 cm
		const float halfWidCm = dent_detail::dentMax( 0.05f, 0.5f * ( float( st.gougeWidth100um ) * 0.01f ) );
		const float rimBandCm = dent_detail::dentMax( 0.15f, halfWidCm * rimWidthScale );
		const float maxReachCm = dent_detail::dentMax( halfLenCm, halfWidCm ) + rimBandCm + 0.5f;

		const DentF3 rel{ posCm.x - st.posLocalXCm, posCm.y - st.posLocalYCm, posCm.z - st.posLocalZCm };
		if ( dent_detail::dentAbs( rel.x ) > maxReachCm || dent_detail::dentAbs( rel.y ) > maxReachCm ||
			 dent_detail::dentAbs( rel.z ) > maxReachCm )
			continue;

		const DentF3 axis = dent_detail::decodeOctUnit3( st.impactAxisOctX, st.impactAxisOctY );
		// Only affect faces aligned with the impact hemisphere (prevents denting opposite side of a thin
		// shield!).
		const float alignN = dent_detail::dentDot3( baseN, axis );
		if ( alignN <= 0.15f )
			continue;
		const float normalDepthCm = dent_detail::dentDot3( rel, axis );
		if ( dent_detail::dentAbs( normalDepthCm ) > maxReachCm )
			continue;

		// Build orthonormal local tangent frame (T, B, axis) with perpendicular fallback if
		// degenerate/parallel.
		DentF3 rawT = dent_detail::decodeOctUnit3( st.strikeTangentOctX, st.strikeTangentOctY );
		const float tDotA = dent_detail::dentDot3( rawT, axis );
		const DentF3 projT{ rawT.x - axis.x * tDotA, rawT.y - axis.y * tDotA, rawT.z - axis.z * tDotA };
		DentF3 tang{};
		if ( dent_detail::dentDot3( projT, projT ) > 1e-6f ) {
			tang = dent_detail::dentNormalize3( projT );
		} else {
			const DentF3 ref = ( dent_detail::dentAbs( axis.z ) < 0.9f ) ? DentF3{ 0.0f, 0.0f, 1.0f }
																		 : DentF3{ 1.0f, 0.0f, 0.0f };
			tang = dent_detail::dentNormalize3( dent_detail::dentCross3( ref, axis ) );
		}
		const DentF3 bitang = dent_detail::dentNormalize3( dent_detail::dentCross3( axis, tang ) );

		const float uCm = dent_detail::dentDot3( rel, tang );
		const float vCm = dent_detail::dentDot3( rel, bitang );

		// Exact 2D capsule distance along gouge segment [-segHalfL, +segHalfL].
		const float segHalfL = dent_detail::dentMax( 0.0f, halfLenCm - halfWidCm );
		const float clampedU = dent_detail::dentClamp( uCm, -segHalfL, segHalfL );
		const float du = uCm - clampedU;
		const float distCm = dent_detail::dentSqrt( du * du + vCm * vCm );
		const float r = distCm / halfWidCm;
		const float dr = rimBandCm / halfWidCm;
		const float rOut = 1.0f + dr;
		if ( r >= rOut )
			continue;

		// Radial direction in the tangent plane for analytical normal perturbation.
		DentF3 radDir{ 0.0f, 0.0f, 0.0f };
		if ( distCm > 1e-5f ) {
			const float invD = 1.0f / distCm;
			radDir = DentF3{ ( tang.x * du + bitang.x * vCm ) * invD, ( tang.y * du + bitang.y * vCm ) * invD,
							 ( tang.z * du + bitang.z * vCm ) * invD };
		}

		const float rimRatio = float( st.rimRatioUnorm8 ) * ( kDentRimRatioMax / 255.0f );
		const float stampExposedMm = float( st.exposedStratum10um ) * 0.01f;
		const float stampKt = float( st.stressConcQ88 ) * ( 1.0f / 256.0f );
		const float hemiWeight = dent_detail::dentClamp( ( alignN - 0.15f ) / 0.85f, 0.0f, 1.0f );

		if ( r < 1.0f ) {
			// C1-smooth quartic trough: h(r) = -depthMm * (1 - r^2)^2 -> dh/ddist = 4 * depthMm * r * (1 - r^2) / halfWidCm.
			// Matches h(1-) = 0 and dh/dr(1-) = 0 identically with the plastic rim's h(1+) = 0, dh/dr(1+) = 0!
			const float oneMinusR2 = 1.0f - r * r;
			const float profile = oneMinusR2 * oneMinusR2;
			const float localDent = depthMm * profile * hemiWeight;
			totalDentMm += localDent;
			// Exposed interior stratum peaks across the cut trough & exposes deeper core strata!
			const float exposedHere =
				stampExposedMm * dent_detail::dentClamp( oneMinusR2 * 1.15f, 0.0f, 1.0f ) * hemiWeight;
			maxExposedStratumMm = dent_detail::dentMax( maxExposedStratumMm, exposedHere );
			// Stress concentration peaks near the notch root (center of trough!).
			// Inglis-Neuber quadrature: (K_t - 1)^2 = 4*a/rho scales linearly with cumulative depth / energy,
			// so N repeated taps of energy E/N yield the same K_t as one blow of energy E.
			const float ktExcess = dent_detail::dentMax( 0.0f, stampKt - 1.0f );
			accumKtExcessSq += ktExcess * ktExcess * profile * hemiWeight;

			const float dhCm_dDistCm = ( 4.0f * ( depthMm * 0.1f ) * r * oneMinusR2 / halfWidCm ) * hemiWeight;
			gradSum.x += radDir.x * dhCm_dDistCm;
			gradSum.y += radDir.y * dhCm_dDistCm;
			gradSum.z += radDir.z * dhCm_dDistCm;
		} else {
			// Displaced plastic rim heave: w(s) = 16 * s^2 * (1-s)^2, s = (r-1)/dr in [0, 1].
			const float s = ( r - 1.0f ) / dent_detail::dentMax( 1e-4f, dr );
			const float om = 1.0f - s;
			const float wRim = 16.0f * s * s * om * om;
			const float rimPeakMm = depthMm * rimRatio * hemiWeight;
			totalRimMm += rimPeakMm * wRim;
			// Derivative dw/ds = 32 * s * (1 - s) * (1 - 2s)
			const float dw_ds = 32.0f * s * om * ( 1.0f - 2.0f * s );
			const float dhCm_dDistCm = ( rimPeakMm * 0.1f ) * dw_ds / dent_detail::dentMax( 0.05f, rimBandCm );
			gradSum.x += radDir.x * dhCm_dDistCm;
			gradSum.y += radDir.y * dhCm_dDistCm;
			gradSum.z += radDir.z * dhCm_dDistCm;
		}
	}

	totalDentMm = dent_detail::dentMin( totalDentMm, params.maxDentDepthMm );
	const float netHeightMm = totalRimMm - totalDentMm;
	const float netHeightCm = netHeightMm * 0.1f;
	const DentF3 dispPos{ posCm.x + baseN.x * netHeightCm, posCm.y + baseN.y * netHeightCm,
						  posCm.z + baseN.z * netHeightCm };
	const float gradDotN = dent_detail::dentDot3( gradSum, baseN );
	const DentF3 gradTan{ gradSum.x - baseN.x * gradDotN, gradSum.y - baseN.y * gradDotN,
						  gradSum.z - baseN.z * gradDotN };
	const DentF3 perturbedN =
		dent_detail::dentNormalize3( DentF3{ baseN.x - gradTan.x, baseN.y - gradTan.y, baseN.z - gradTan.z } );
	const float strain01 = dent_detail::dentClamp(
		totalDentMm / dent_detail::dentMax( 0.5f, params.plasticStrainDepthRefMm ), 0.0f, 1.0f );
	const float kt = dent_detail::dentClamp( 1.0f + dent_detail::dentSqrt( accumKtExcessSq ), 1.0f,
											 dent_detail::dentMax( 1.0f, params.maxStressConcentrationKt ) );

	SurfaceDentEvalOutput out{};
	out.displacedPosLocalAndHeightMm = DentF4{ dispPos.x, dispPos.y, dispPos.z, netHeightMm };
	out.perturbedNormalAndStratumMm = DentF4{ perturbedN.x, perturbedN.y, perturbedN.z, maxExposedStratumMm };
	out.strainKtRimDent = DentF4{ strain01, kt, totalRimMm, totalDentMm };
	return out;
}

#undef ORRA_DENT_CONST
#undef ORRA_DENT_DEV
#undef ORRA_DENT_THREAD

} // namespace multiscale
} // namespace deformation
} // namespace physics
} // namespace engine

#endif // ORRA_PHYSICS_DEFORMATION_SURFACE_DENT_GOUGE_H
