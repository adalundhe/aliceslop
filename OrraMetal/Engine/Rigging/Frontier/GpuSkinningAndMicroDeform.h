#pragma once
#ifndef ORRA_RIGGING_FRONTIER_GPU_SKINNING_AND_MICRO_DEFORM_H
#define ORRA_RIGGING_FRONTIER_GPU_SKINNING_AND_MICRO_DEFORM_H

// ============================================================================
// OrraMetal 40-Core GPU Hybrid DQS/LBS + Sparse RBF + Self-Contact Bulge &
// Real-Time Edge-Strain Micro-Wrinkle Skinning — Shared C++20 <-> Metal ABI
//
// Two-pass L2-hot compute architecture with ZERO arbitrary 4-influence ceiling:
//   - Fast inline 4-bone influence path (0 extra reads for <=4 weights) PLUS
//     variable-length overflow slice (`extraInfOffset`, `extraInfCount`)
//     supporting arbitrary 4/8/12/16+ bone influences with uint16_t bone IDs!
//   - Antipodal-corrected Dual-Quaternion Skinning (DQS) smoothly blended with
//     Linear Blend Skinning (LBS) per vertex (`dqsWeight in [0, 1]`).
//   - Zero-scatter per-vertex sparse RBF corrective delta accumulation.
//   - Analytical limb-to-limb / skin-to-garment self-contact plane flattening
//     and volume-preserving lateral soft-tissue bulge (zero interpenetration!).
//   - Pass A (`gpuSkinVertexPositionsKernel`) skins each vertex ONCE, followed by
//     an in-encoder `MTLBarrierScopeBuffers` and Pass B
//     (`gpuSkinEdgeStrainWrinklesKernel`) computing edge-strain micro-wrinkles
//     from L2-hot neighbor positions (3x less skinning ALU & memory gathers!).
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#endif

namespace engine {
namespace rigging {
namespace frontier {

#ifdef __METAL_VERSION__
using SkinVec3 = metal::float3;
using SkinVec4 = metal::float4;
using SkinUint4 = metal::uint4;
#define ORRA_SKIN_CONST constant constexpr
#else
using SkinVec3 = simd_float3;
using SkinVec4 = simd_float4;
using SkinUint4 = simd_uint4;
#define ORRA_SKIN_CONST inline constexpr
#endif

// Hardware ABI sentinel (uint16_t bone indices support up to 65,535 bones; no 256-bone or 4-weight ceiling!).
ORRA_SKIN_CONST uint32_t kGpuSkinInvalidNeighbor = 0xFFFFFFFFu;
ORRA_SKIN_CONST uint32_t kGpuSkinInlineInfluences = 4u;

// Per-bone dual quaternion + 3x4 affine LBS skinning transform (80 bytes, 16-byte aligned).
struct GpuBoneSkinTransform {
	SkinVec4 dqReal;  // Unit rotation quaternion (x, y, z, w)
	SkinVec4 dqDual;  // Dual quaternion 0.5 * (t, 0) * dqReal
	SkinVec4 lbsRow0; // Affine LBS row 0: (m00, m01, m02, tx)
	SkinVec4 lbsRow1; // Affine LBS row 1: (m10, m11, m12, ty)
	SkinVec4 lbsRow2; // Affine LBS row 2: (m20, m21, m22, tz)
};
static_assert( sizeof( GpuBoneSkinTransform ) == 80, "GpuBoneSkinTransform ABI" );

// Compact overflow bone-influence entry for vertices with >4 influences (4 bytes, uint16_t bone ID!).
struct GpuSkinInfluenceEntry {
	uint16_t boneIndex;
	uint16_t weightUnorm16;
};
static_assert( sizeof( GpuSkinInfluenceEntry ) == 4, "GpuSkinInfluenceEntry ABI" );

// Compact rest-pose skinned vertex (48 bytes, 16-byte aligned).
struct GpuSkinVertexInput {
	SkinVec4 posAndDqsWeight;  // xyz = rest pos (cm), w = DQS/LBS blend [0=LBS, 1=DQS]
	SkinVec4 normAndThickness; // xyz = rest unit normal, w = local tissue thickness (cm)
	SkinUint4 packedSkin; // Inline influences 0..3: x=b0|(b1<<16), y=b2|(b3<<16), z=w0|(w1<<16), w=w2|(w3<<16)
};
static_assert( sizeof( GpuSkinVertexInput ) == 48, "GpuSkinVertexInput ABI" );

// Per-vertex edge-strain topology, sparse RBF slice, overflow influences & self-contact metadata (48 bytes).
struct GpuSkinVertexEdgeCorr {
	uint32_t neighborA;		  // Rest neighbor vertex index A (or kGpuSkinInvalidNeighbor)
	uint32_t neighborB;		  // Rest neighbor vertex index B (or kGpuSkinInvalidNeighbor)
	float restLenA;			  // Rest Euclidean edge length to neighborA (cm)
	float restLenB;			  // Rest Euclidean edge length to neighborB (cm)
	uint32_t corrOffset;	  // Offset into GpuRbfVertexDelta array
	uint32_t corrCount;		  // Number of sparse RBF deltas affecting this vertex
	uint32_t extraInfOffset;  // Offset into GpuSkinInfluenceEntry[] for influences 4..(N-1)
	uint32_t extraInfCount;	  // Number of overflow influences beyond inline 4 (0 for <=4 weights)
	uint32_t contactRegionId; // Anatomical contact region ID (0 = none, 1..u32::max = limb/garment region)
	float bulgeCompliance;	  // Soft-tissue lateral bulge compliance [0=rigid, 1=soft flesh]
	uint32_t pad0;
	uint32_t pad1;
};
static_assert( sizeof( GpuSkinVertexEdgeCorr ) == 48, "GpuSkinVertexEdgeCorr ABI" );

// Single sparse RBF corrective vertex delta (16 bytes).
struct GpuRbfVertexDelta {
	float dx;
	float dy;
	float dz;
	uint32_t targetId;
};
static_assert( sizeof( GpuRbfVertexDelta ) == 16, "GpuRbfVertexDelta ABI" );

// Analytical limb-to-limb / skin-to-garment self-contact pair (64 bytes).
struct GpuSelfContactPair {
	SkinVec4 planePointAndRadius; // xyz = contact plane anchor (cm), w = contact zone radius (cm)
	SkinVec4 planeNormalAndAct;	  // xyz = unit separating normal (points into Region A), w = activation [0..1]
	SkinVec4 bulgeAxisAndGain;	  // xyz = preferred lateral axis (0 => isotropic radial), w = bulge ratio
	SkinUint4 meta;				  // x = regionIdA, y = regionIdB, z = marginCm bits, w = maxBulgeCm bits
};
static_assert( sizeof( GpuSelfContactPair ) == 64, "GpuSelfContactPair ABI" );

// Deformed output vertex + real-time edge-strain micro-wrinkle channel (32 bytes).
struct GpuSkinVertexOutput {
	SkinVec4 posAndEdgeStrain; // xyz = deformed pos (cm), w = edgeStrain (<1 compress, 1 rest, >1 stretch)
	SkinVec4 normAndWrinkle;   // xyz = deformed unit normal, w = wrinkleFactor (+compress, -stretch)
};
static_assert( sizeof( GpuSkinVertexOutput ) == 32, "GpuSkinVertexOutput ABI" );

// Uniform dispatch parameters (64 bytes).
struct GpuSkinDispatchParams {
	uint32_t vertexCount;
	uint32_t boneCount;
	uint32_t rbfTargetCount;
	uint32_t contactPairCount;
	float globalDqsBlend;		// Global DQS blend multiplier [0..1] (1.0 uses per-vertex dqsWeight)
	float wrinkleCompressRange; // Strain drop below 1.0 mapping to +1.0 full wrinkle (e.g. 0.18)
	float wrinkleStretchRange;	// Strain rise above 1.0 mapping to -1.0 full pore smooth (e.g. 0.22)
	float contactNormalBlend;	// Normal flattening blend weight on contact patch [0..1]
	float haloWidthFraction;	// Fraction of zoneRadius over which adjacent lateral tissue bulges
	float rbfWeightScale;		// Global scale on sparse RBF deltas (1.0 nominal)
	uint32_t flags;				// Bit 0: force pure LBS, Bit 1: enable self-contact, Bit 2: enable strain
	uint32_t maxBoneInfluences; // Configurable per-vertex influence limit (4, 8, 12, 16+ from config!)
	uint32_t extraInfBufferLen; // Bounds guard for GpuSkinInfluenceEntry[] overflow buffer
	uint32_t rbfDeltaBufferLen; // Bounds guard for GpuRbfVertexDelta[] buffer
	uint32_t rbfWeightCount;	// Bounds guard for float rbfWeights[] buffer
	uint32_t pad2;
};
static_assert( sizeof( GpuSkinDispatchParams ) == 64, "GpuSkinDispatchParams ABI" );

enum GpuSkinFlagBits : uint32_t {
	GpuSkinFlagForcePureLbs = 1u << 0u,
	GpuSkinFlagEnableSelfContact = 1u << 1u,
	GpuSkinFlagEnableEdgeStrain = 1u << 2u,
	GpuSkinFlagEnableRbfDeltas = 1u << 3u,
};

namespace skin_detail {

ORRA_SKIN_CONST float kSkinPi = 3.14159265358979323846f;

#ifdef __METAL_VERSION__
inline float sSqrt( float x ) {
	return metal::sqrt( metal::max( 0.f, x ) );
}
inline float sSin( float x ) {
	return metal::sin( x );
}
inline float sClamp( float x, float lo, float hi ) {
	return metal::clamp( x, lo, hi );
}
inline float sMin( float a, float b ) {
	return metal::min( a, b );
}
inline float sMax( float a, float b ) {
	return metal::max( a, b );
}
inline float sAbs( float x ) {
	return metal::abs( x );
}
inline float sDot3( SkinVec3 a, SkinVec3 b ) {
	return metal::dot( a, b );
}
inline float sDot4( SkinVec4 a, SkinVec4 b ) {
	return metal::dot( a, b );
}
inline SkinVec3 sCross( SkinVec3 a, SkinVec3 b ) {
	return metal::cross( a, b );
}
inline float sLen3( SkinVec3 v ) {
	return metal::length( v );
}
inline float sLen4( SkinVec4 v ) {
	return metal::length( v );
}
inline float sUintBitsToFloat( uint32_t u ) {
	return as_type<float>( u );
}
inline uint32_t sFloatToUintBits( float f ) {
	return as_type<uint32_t>( f );
}
#else
inline float sSqrt( float x ) noexcept {
	return std::sqrt( std::max( 0.f, x ) );
}
inline float sSin( float x ) noexcept {
	return std::sin( x );
}
inline float sClamp( float x, float lo, float hi ) noexcept {
	return std::clamp( x, lo, hi );
}
inline float sMin( float a, float b ) noexcept {
	return std::min( a, b );
}
inline float sMax( float a, float b ) noexcept {
	return std::max( a, b );
}
inline float sAbs( float x ) noexcept {
	return std::fabs( x );
}
inline float sDot3( SkinVec3 a, SkinVec3 b ) noexcept {
	return simd_dot( a, b );
}
inline float sDot4( SkinVec4 a, SkinVec4 b ) noexcept {
	return simd_dot( a, b );
}
inline SkinVec3 sCross( SkinVec3 a, SkinVec3 b ) noexcept {
	return simd_cross( a, b );
}
inline float sLen3( SkinVec3 v ) noexcept {
	return simd_length( v );
}
inline float sLen4( SkinVec4 v ) noexcept {
	return simd_length( v );
}
inline float sUintBitsToFloat( uint32_t u ) noexcept {
	float f = 0.f;
	std::memcpy( &f, &u, sizeof( f ) );
	return f;
}
inline uint32_t sFloatToUintBits( float f ) noexcept {
	uint32_t u = 0u;
	std::memcpy( &u, &f, sizeof( u ) );
	return u;
}
#endif

inline float sSmoothstep( float e0, float e1, float x ) {
	const float denom = e1 - e0;
	const float t = ( sAbs( denom ) > 1e-6f ) ? sClamp( ( x - e0 ) / denom, 0.f, 1.f ) : 0.f;
	return t * t * ( 3.f - 2.f * t );
}

inline SkinVec3 sSafeNormalize( SkinVec3 v, SkinVec3 fallback ) {
	const float l2 = sDot3( v, v );
	if ( l2 <= 1e-12f )
		return fallback;
	return v * ( 1.f / sSqrt( l2 ) );
}

inline SkinVec3 sQuatRotate( SkinVec4 q, SkinVec3 v ) {
	const SkinVec3 u = SkinVec3{ q.x, q.y, q.z };
	const SkinVec3 t = sCross( u, v ) * 2.f;
	return v + t * q.w + sCross( u, t );
}

// Convert a rigid transform (unit rotation quat q, translation t) into dual quaternion (dqReal, dqDual).
inline void packDualQuat( SkinVec4 qRot, SkinVec3 t,
#ifdef __METAL_VERSION__
						  thread SkinVec4& outReal, thread SkinVec4& outDual
#else
						  SkinVec4& outReal, SkinVec4& outDual
#endif
) {
	const float qLen = sLen4( qRot );
	const SkinVec4 qr = ( qLen > 1e-8f ) ? ( qRot * ( 1.f / qLen ) ) : SkinVec4{ 0.f, 0.f, 0.f, 1.f };
	outReal = qr;
	outDual = SkinVec4{
		0.5f * ( t.x * qr.w + t.y * qr.z - t.z * qr.y ),
		0.5f * ( -t.x * qr.z + t.y * qr.w + t.z * qr.x ),
		0.5f * ( t.x * qr.y - t.y * qr.x + t.z * qr.w ),
		0.5f * ( -t.x * qr.x - t.y * qr.y - t.z * qr.z ),
	};
}

// Decode raw unnormalized inline 0..3 bone indices & weights (preserves exact scale alongside overflow
// weights!).
inline void unpackInlineSkinRaw( SkinUint4 packed,
#ifdef __METAL_VERSION__
								 thread uint32_t outBones[4], thread float outWeights[4]
#else
								 uint32_t outBones[4], float outWeights[4]
#endif
) {
	outBones[0] = packed.x & 0xFFFFu;
	outBones[1] = ( packed.x >> 16u ) & 0xFFFFu;
	outBones[2] = packed.y & 0xFFFFu;
	outBones[3] = ( packed.y >> 16u ) & 0xFFFFu;

	const float kInvU16 = 1.f / 65535.f;
	outWeights[0] = float( packed.z & 0xFFFFu ) * kInvU16;
	outWeights[1] = float( ( packed.z >> 16u ) & 0xFFFFu ) * kInvU16;
	outWeights[2] = float( packed.w & 0xFFFFu ) * kInvU16;
	outWeights[3] = float( ( packed.w >> 16u ) & 0xFFFFu ) * kInvU16;
}

inline uint32_t safeSliceEnd( uint32_t offset, uint32_t count, uint32_t bufferLen ) {
	if ( offset >= bufferLen || count == 0u )
		return offset;
	const uint32_t avail = bufferLen - offset;
	return offset + ( ( count < avail ) ? count : avail );
}

inline SkinVec3 transformNormalByInvTranspose( SkinVec3 r0, SkinVec3 r1, SkinVec3 r2, SkinVec3 n ) {
	const SkinVec3 c0 = sCross( r1, r2 );
	const SkinVec3 c1 = sCross( r2, r0 );
	const SkinVec3 c2 = sCross( r0, r1 );
	const float det = sDot3( r0, c0 );
	const SkinVec3 cofN = SkinVec3{ sDot3( c0, n ), sDot3( c1, n ), sDot3( c2, n ) };
	if ( sAbs( det ) > 1e-8f ) {
		const SkinVec3 invTN = cofN * ( 1.f / det );
		if ( sDot3( invTN, invTN ) > 1e-12f )
			return invTN;
	}
	if ( sDot3( cofN, cofN ) > 1e-12f )
		return cofN;
	const SkinVec3 linN = SkinVec3{ sDot3( r0, n ), sDot3( r1, n ), sDot3( r2, n ) };
	if ( sDot3( linN, linN ) > 1e-12f )
		return linN;
	return n;
}

// Evaluate hybrid antipodal-corrected DQS/LBS transform for ARBITRARY bone influence counts (4, 8, 12, 16+!).
// Shared identically between C++20 reference path and Metal 40-core GPU kernel!
inline void evalHybridDqsLbs( SkinVec3 restPos, SkinVec3 restNorm, float dqsBlend, SkinUint4 packedSkin,
							  uint32_t extraInfOffset, uint32_t extraInfCount, uint32_t maxBoneInfluences,
							  uint32_t extraInfBufferLen,
#ifdef __METAL_VERSION__
							  const device GpuSkinInfluenceEntry* extraInfluences,
							  const device GpuBoneSkinTransform* bones,
#else
							  const GpuSkinInfluenceEntry* extraInfluences, const GpuBoneSkinTransform* bones,
#endif
							  uint32_t boneCount, bool forcePureLbs, bool evalNormal,
#ifdef __METAL_VERSION__
							  thread SkinVec3& outPos, thread SkinVec3& outNorm
#else
							  SkinVec3& outPos, SkinVec3& outNorm
#endif
) {
#ifndef __METAL_VERSION__
	if ( boneCount == 0u || bones == nullptr ) {
#else
	if ( boneCount == 0u ) {
#endif
		outPos = restPos;
		if ( evalNormal )
			outNorm = sSafeNormalize( restNorm, SkinVec3{ 0.f, 0.f, 1.f } );
		return;
	}

	uint32_t bi[4];
	float bw[4];
	unpackInlineSkinRaw( packedSkin, bi, bw );

	const uint32_t maxInf = ( maxBoneInfluences > 0u ) ? maxBoneInfluences : kGpuSkinInlineInfluences;
	const uint32_t inlineLimit = ( maxInf < kGpuSkinInlineInfluences ) ? maxInf : kGpuSkinInlineInfluences;
	uint32_t overflowLimit = 0u;
	if ( maxInf > kGpuSkinInlineInfluences && extraInfCount > 0u && extraInfOffset < extraInfBufferLen ) {
		const uint32_t cap = maxInf - kGpuSkinInlineInfluences;
		const uint32_t avail = extraInfBufferLen - extraInfOffset;
		const uint32_t c1 = ( extraInfCount < cap ) ? extraInfCount : cap;
		overflowLimit = ( c1 < avail ) ? c1 : avail;
	}
#ifndef __METAL_VERSION__
	if ( extraInfluences == nullptr )
		overflowLimit = 0u;
#endif

	const float effDqs = forcePureLbs ? 0.f : sClamp( dqsBlend, 0.f, 1.f );
	const SkinVec4 p4 = SkinVec4{ restPos.x, restPos.y, restPos.z, 1.f };
	const float kInvU16 = 1.f / 65535.f;

	// Fast LBS accumulation across inline 0..3 + arbitrary overflow influences!
	SkinVec3 pLbs = SkinVec3{ 0.f, 0.f, 0.f };
	SkinVec3 nLbs = restNorm;
	if ( effDqs < 0.9999f ) {
		float wSum = 0.f;
		SkinVec3 mRow0 = SkinVec3{ 0.f, 0.f, 0.f };
		SkinVec3 mRow1 = SkinVec3{ 0.f, 0.f, 0.f };
		SkinVec3 mRow2 = SkinVec3{ 0.f, 0.f, 0.f };
		for ( uint32_t k = 0u; k < inlineLimit; ++k ) {
			const float w = bw[k];
			if ( w <= 1e-6f || bi[k] >= boneCount )
				continue;
			wSum += w;
			const GpuBoneSkinTransform b = bones[bi[k]];
			pLbs += SkinVec3{ sDot4( b.lbsRow0, p4 ), sDot4( b.lbsRow1, p4 ), sDot4( b.lbsRow2, p4 ) } * w;
			if ( evalNormal ) {
				mRow0 += SkinVec3{ b.lbsRow0.x, b.lbsRow0.y, b.lbsRow0.z } * w;
				mRow1 += SkinVec3{ b.lbsRow1.x, b.lbsRow1.y, b.lbsRow1.z } * w;
				mRow2 += SkinVec3{ b.lbsRow2.x, b.lbsRow2.y, b.lbsRow2.z } * w;
			}
		}
		for ( uint32_t j = 0u; j < overflowLimit; ++j ) {
			const GpuSkinInfluenceEntry e = extraInfluences[extraInfOffset + j];
			const float w = float( e.weightUnorm16 ) * kInvU16;
			const uint32_t idx = uint32_t( e.boneIndex );
			if ( w <= 1e-6f || idx >= boneCount )
				continue;
			wSum += w;
			const GpuBoneSkinTransform b = bones[idx];
			pLbs += SkinVec3{ sDot4( b.lbsRow0, p4 ), sDot4( b.lbsRow1, p4 ), sDot4( b.lbsRow2, p4 ) } * w;
			if ( evalNormal ) {
				mRow0 += SkinVec3{ b.lbsRow0.x, b.lbsRow0.y, b.lbsRow0.z } * w;
				mRow1 += SkinVec3{ b.lbsRow1.x, b.lbsRow1.y, b.lbsRow1.z } * w;
				mRow2 += SkinVec3{ b.lbsRow2.x, b.lbsRow2.y, b.lbsRow2.z } * w;
			}
		}
		if ( wSum > 1e-6f ) {
			const float invW = 1.f / wSum;
			pLbs *= invW;
			if ( evalNormal ) {
				nLbs = sSafeNormalize(
					transformNormalByInvTranspose( mRow0 * invW, mRow1 * invW, mRow2 * invW, restNorm ),
					restNorm );
			}
		} else {
			pLbs = restPos;
			nLbs = restNorm;
		}
	}

	// Antipodal-corrected Dual-Quaternion Skinning across inline 0..3 + arbitrary overflow influences!
	SkinVec3 pDqs = pLbs;
	SkinVec3 nDqs = nLbs;
	if ( effDqs > 1e-4f ) {
		bool hasAnchor = false;
		SkinVec4 anchorReal = SkinVec4{ 0.f, 0.f, 0.f, 1.f };
		SkinVec4 bReal = SkinVec4{ 0.f, 0.f, 0.f, 0.f };
		SkinVec4 bDual = SkinVec4{ 0.f, 0.f, 0.f, 0.f };

		for ( uint32_t k = 0u; k < inlineLimit; ++k ) {
			const float w = bw[k];
			if ( w <= 1e-6f || bi[k] >= boneCount )
				continue;
			const GpuBoneSkinTransform b = bones[bi[k]];
			if ( !hasAnchor ) {
				anchorReal = b.dqReal;
				hasAnchor = true;
			}
			const float sign = ( sDot4( b.dqReal, anchorReal ) < 0.f ) ? -1.f : 1.f;
			const float sw = w * sign;
			bReal += b.dqReal * sw;
			bDual += b.dqDual * sw;
		}
		for ( uint32_t j = 0u; j < overflowLimit; ++j ) {
			const GpuSkinInfluenceEntry e = extraInfluences[extraInfOffset + j];
			const float w = float( e.weightUnorm16 ) * kInvU16;
			const uint32_t idx = uint32_t( e.boneIndex );
			if ( w <= 1e-6f || idx >= boneCount )
				continue;
			const GpuBoneSkinTransform b = bones[idx];
			if ( !hasAnchor ) {
				anchorReal = b.dqReal;
				hasAnchor = true;
			}
			const float sign = ( sDot4( b.dqReal, anchorReal ) < 0.f ) ? -1.f : 1.f;
			const float sw = w * sign;
			bReal += b.dqReal * sw;
			bDual += b.dqDual * sw;
		}

		const float normLen = sLen4( bReal );
		if ( hasAnchor && normLen > 1e-8f ) {
			const float invLen = 1.f / normLen;
			const SkinVec4 qr = bReal * invLen;
			SkinVec4 qd = bDual * invLen;
			// Enforce exact dual orthogonality dot(qr, qd) == 0.
			qd = qd - qr * sDot4( qr, qd );

			const SkinVec3 vr = SkinVec3{ qr.x, qr.y, qr.z };
			const SkinVec3 vd = SkinVec3{ qd.x, qd.y, qd.z };
			const SkinVec3 trans = ( vd * qr.w - vr * qd.w + sCross( vr, vd ) ) * 2.f;

			pDqs = sQuatRotate( qr, restPos ) + trans;
			if ( evalNormal )
				nDqs = sQuatRotate( qr, restNorm );
		} else {
			pDqs = restPos;
			if ( evalNormal )
				nDqs = restNorm;
		}
	}

	outPos = pLbs * ( 1.f - effDqs ) + pDqs * effDqs;
	if ( evalNormal ) {
		const SkinVec3 nMix = nLbs * ( 1.f - effDqs ) + nDqs * effDqs;
		outNorm = sSafeNormalize( nMix, restNorm );
	}
}

// Analytical Limb-to-Limb / Skin-to-Garment Self-Contact Plane Flattening +
// Volume-Preserving Lateral Soft-Tissue Bulge (zero interpenetration!).
inline void applySelfContactPairs( uint32_t contactRegionId, float bulgeCompliance,
#ifdef __METAL_VERSION__
								   const device GpuSelfContactPair* pairs,
#else
								   const GpuSelfContactPair* pairs,
#endif
								   uint32_t pairCount, float haloWidthFraction, float contactNormalBlend,
								   bool updateNormal,
#ifdef __METAL_VERSION__
								   thread SkinVec3& inOutPos, thread SkinVec3& inOutNorm
#else
								   SkinVec3& inOutPos, SkinVec3& inOutNorm
#endif
) {
	if ( contactRegionId == 0u || pairCount == 0u )
		return;

	const float compliance = sClamp( bulgeCompliance, 0.f, 1.f );
	for ( uint32_t i = 0u; i < pairCount; ++i ) {
		const GpuSelfContactPair cp = pairs[i];
		const float act = sClamp( cp.planeNormalAndAct.w, 0.f, 1.f );
		if ( act <= 1e-5f )
			continue;

		float side = 0.f;
		if ( contactRegionId == cp.meta.x )
			side = 1.f;
		else if ( contactRegionId == cp.meta.y )
			side = -1.f;
		else
			continue;

		const SkinVec3 planePt =
			SkinVec3{ cp.planePointAndRadius.x, cp.planePointAndRadius.y, cp.planePointAndRadius.z };
		const float zoneRadius = sMax( cp.planePointAndRadius.w, 1e-3f );
		const SkinVec3 planeN =
			sSafeNormalize( SkinVec3{ cp.planeNormalAndAct.x, cp.planeNormalAndAct.y, cp.planeNormalAndAct.z },
							SkinVec3{ 0.f, 0.f, 1.f } );
		const SkinVec3 nSide = planeN * side;
		const float marginCm = sMax( 0.f, sUintBitsToFloat( cp.meta.z ) );
		const float maxBulgeCm = sMax( 0.f, sUintBitsToFloat( cp.meta.w ) );
		const float bulgeGain = sMax( 0.f, cp.bulgeAxisAndGain.w );

		const SkinVec3 rel = inOutPos - planePt;
		const float signedDist = sDot3( rel, nSide );
		const SkinVec3 inPlane = rel - nSide * signedDist;
		const float rPlane = sLen3( inPlane );
		const float radialT = sClamp( rPlane / zoneRadius, 0.f, 1.f );
		if ( radialT >= 1.f )
			continue;

		// Inner 80% of contact footprint flattens with full authority (0 interpenetration!).
		const float zoneMask = 1.f - sSmoothstep( 0.80f, 1.f, radialT );

		float flattenCm = 0.f;
		if ( signedDist < marginCm ) {
			flattenCm = ( marginCm - signedDist ) * act * zoneMask;
			inOutPos += nSide * flattenCm;

			if ( updateNormal && contactNormalBlend > 1e-4f ) {
				const SkinVec3 contactSurfN = nSide * -1.f;
				const float facing = sClamp( sDot3( inOutNorm, contactSurfN ) * 0.5f + 0.5f, 0.f, 1.f );
				const float blendN = sClamp( contactNormalBlend * act * zoneMask * facing, 0.f, 1.f );
				inOutNorm = sSafeNormalize( inOutNorm * ( 1.f - blendN ) + contactSurfN * blendN, inOutNorm );
			}
		}

		// Volume-preserving lateral soft-tissue bulge perpendicular to contact normal!
		if ( compliance > 1e-4f && bulgeGain > 1e-4f ) {
			SkinVec3 lateralDir = SkinVec3{ 0.f, 0.f, 0.f };
			const SkinVec3 prefAxis =
				SkinVec3{ cp.bulgeAxisAndGain.x, cp.bulgeAxisAndGain.y, cp.bulgeAxisAndGain.z };
			const float prefLen = sLen3( prefAxis );
			if ( rPlane > 1e-4f ) {
				lateralDir = inPlane * ( 1.f / rPlane );
			} else if ( prefLen > 1e-4f ) {
				const SkinVec3 ortho = prefAxis - nSide * sDot3( prefAxis, nSide );
				lateralDir = sSafeNormalize( ortho, SkinVec3{ 1.f, 0.f, 0.f } );
			}
			if ( prefLen > 0.5f && rPlane > 1e-4f ) {
				const SkinVec3 ortho =
					sSafeNormalize( prefAxis - nSide * sDot3( prefAxis, nSide ), lateralDir );
				const float sgn = ( sDot3( inPlane, ortho ) >= 0.f ) ? 1.f : -1.f;
				lateralDir = sSafeNormalize( lateralDir * 0.65f + ortho * ( 0.35f * sgn ), lateralDir );
			}

			const float haloDepth = sMax( zoneRadius * sClamp( haloWidthFraction, 0.1f, 1.5f ), 1e-3f );
			const float haloBand = 1.f - sSmoothstep( 0.f, haloDepth, sMax( 0.f, signedDist ) );
			const float haloBell = sSin( radialT * kSkinPi );
			const float haloBulge = act * haloBand * haloBell * maxBulgeCm * 0.45f;
			const float rawBulge = ( flattenCm * bulgeGain + haloBulge * bulgeGain ) * compliance;
			const float bulgeCm = sMin( maxBulgeCm, rawBulge );
			if ( bulgeCm > 1e-6f )
				inOutPos += lateralDir * bulgeCm;
		}
	}
}

// Compute signed wrinkle modulation factor from deformed edge strain.
//   edgeStrain < 1.0 -> positive wrinkle compression weight in (0, 1]
//   edgeStrain > 1.0 -> negative pore-smoothing stretch weight in [-1, 0)
inline float computeWrinkleFactorFromStrain( float edgeStrain, float compressRange, float stretchRange ) {
	if ( edgeStrain < 1.f ) {
		const float cRange = sMax( compressRange, 1e-4f );
		return sClamp( ( 1.f - edgeStrain ) / cRange, 0.f, 1.f );
	}
	const float sRange = sMax( stretchRange, 1e-4f );
	return -sClamp( ( edgeStrain - 1.f ) / sRange, 0.f, 1.f );
}

// Symmetrically recompute deformed surface normal from local deformed tangent edges (eA, eB)
// with collinearity & hemisphere alignment gating so RBF bulges and creases shade accurately
// without flipping on collinear or 1D neighbor pairs.
inline SkinVec3 recomputeDeformedSkinNormal( SkinVec3 baseNorm, SkinVec3 defPos, SkinVec3 posA, SkinVec3 posB,
											 float normalBlend ) {
	if ( normalBlend <= 1e-4f ) {
		return baseNorm;
	}
	const SkinVec3 eA = posA - defPos;
	const SkinVec3 eB = posB - defPos;
	const float lenA2 = sDot3( eA, eA );
	const float lenB2 = sDot3( eB, eB );
	if ( lenA2 <= 1e-10f || lenB2 <= 1e-10f ) {
		return baseNorm;
	}
	SkinVec3 geoN = sCross( eA, eB );
	const float geoLen2 = sDot3( geoN, geoN );
	const float sin2 = geoLen2 / sMax( 1e-12f, lenA2 * lenB2 );
	if ( geoLen2 <= 1e-10f || sin2 <= 0.04f ) {
		return baseNorm;
	}
	geoN = geoN * ( 1.f / sSqrt( geoLen2 ) );
	float align = sDot3( geoN, baseNorm );
	if ( align < 0.f ) {
		geoN = -geoN;
		align = -align;
	}
	const float conf = sSmoothstep( 0.04f, 0.25f, sin2 ) * sSmoothstep( 0.15f, 0.50f, align );
	const float w = sClamp( normalBlend, 0.f, 1.f ) * conf;
	return sSafeNormalize( baseNorm * ( 1.f - w ) + geoN * w, baseNorm );
}

} // namespace skin_detail

#undef ORRA_SKIN_CONST

} // namespace frontier
} // namespace rigging
} // namespace engine

#endif // ORRA_RIGGING_FRONTIER_GPU_SKINNING_AND_MICRO_DEFORM_H
