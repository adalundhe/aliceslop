#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::animation {

using engine::core::V2;
using engine::core::V3;
using engine::core::V4;

// ============================================================================
// OrraMetal Asset-Agnostic Animation Runtime, Inertialization & Motion Matching
//
// - Decima Resource / Instance split:
//     * SkeletonResource      (engine::core::Resource<SkeletonData>, immutable)
//     * AnimationClipResource (engine::core::Resource<AnimationClipData>, immutable,
//                              48-bit smallest-three quantized quaternions +
//                              16-bit quantized animated translation tracks)
//     * SkeletonInstance / SoA PoseBuffer (aligned for 4-wide ARM64 NEON)
// - Zero-alloc pose evaluation, layered bone-mask blending, additive montages,
//   root-motion extraction with wraparound, and 4-wide NEON FK chain evaluation.
// - Bollo GDC 2018 Cubic-Hermite & Critically-Damped Spring-Damper
//   Inertialization (O(1) per-bone memory, zero dual-pose evaluation, exact C1
//   value & velocity continuity).
// - Real Motion Matching engine (27-float feature vector padded to 32 floats
//   for 8x 4-wide NEON L2 distance + 2-level 16/256-frame AABB acceleration
//   with exact lower-bound pruning for 100% parity with brute-force search).
// ============================================================================

inline constexpr float kAnimPi = 3.14159265358979323846f;
inline constexpr float kInvSqrt2 = 0.70710678118654752440f;

enum class AnimError : uint8_t {
	None = 0,
	NullResource = 1,
	NilUuid = 2,
	InvalidBoneHierarchy = 3,
	BoneCountMismatch = 4,
	EmptyClip = 5,
	InvalidParameter = 6,
	EmptyDatabase = 7,
};

// ============================================================================
// Quaternion & Transform Math (Scalar + 4-Wide ARM64 NEON SoA)
// ============================================================================

struct alignas( 16 ) Quat {
	float x = 0.f;
	float y = 0.f;
	float z = 0.f;
	float w = 1.f;

	static constexpr Quat identity() noexcept { return { 0.f, 0.f, 0.f, 1.f }; }
	V4 toV4() const noexcept { return V4{ x, y, z, w }; }
	static Quat fromV4( V4 v ) noexcept { return { v.x, v.y, v.z, v.w }; }
};
static_assert( sizeof( Quat ) == 16 && alignof( Quat ) == 16 );

struct Transform {
	V3 pos{};
	Quat rot = Quat::identity();
	V3 scale{ 1.f, 1.f, 1.f };
};

inline Quat quatNormalize( Quat q ) noexcept {
	const float n2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( !( n2 > 1.e-16f && std::isfinite( n2 ) ) )
		return Quat::identity();
	const float inv = 1.f / std::sqrt( n2 );
	return { q.x * inv, q.y * inv, q.z * inv, q.w * inv };
}

inline Quat quatConj( Quat q ) noexcept {
	return { -q.x, -q.y, -q.z, q.w };
}

inline float quatDot( Quat a, Quat b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

inline Quat quatMul( Quat a, Quat b ) noexcept {
	return {
		a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
		a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
		a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
		a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
	};
}

inline V3 quatRotate( Quat q, V3 v ) noexcept {
	const V3 u{ q.x, q.y, q.z };
	const V3 t = 2.f * simd_cross( u, v );
	return v + q.w * t + simd_cross( u, t );
}

inline Quat quatFromAxisAngle( V3 axis, float angleRad ) noexcept {
	const float l2 = simd_length_squared( axis );
	if ( l2 <= 1.e-12f )
		return Quat::identity();
	const V3 n = axis * ( 1.f / std::sqrt( l2 ) );
	const float half = 0.5f * angleRad;
	const float s = std::sin( half );
	const float c = std::cos( half );
	return quatNormalize( Quat{ n.x * s, n.y * s, n.z * s, c } );
}

inline float quatAngleBetween( Quat a, Quat b ) noexcept {
	a = quatNormalize( a );
	b = quatNormalize( b );
	if ( quatDot( a, b ) < 0.f ) {
		b.x = -b.x;
		b.y = -b.y;
		b.z = -b.z;
		b.w = -b.w;
	}
	// Numerically stable Kahan/Markley angle formula: avoids float32 acos(1 - eps) ULP blowup near 0!
	const float dx = a.x - b.x;
	const float dy = a.y - b.y;
	const float dz = a.z - b.z;
	const float dw = a.w - b.w;
	const float sx = a.x + b.x;
	const float sy = a.y + b.y;
	const float sz = a.z + b.z;
	const float sw = a.w + b.w;
	const float normDiff = std::sqrt( dx * dx + dy * dy + dz * dz + dw * dw );
	const float normSum = std::sqrt( sx * sx + sy * sy + sz * sz + sw * sw );
	return 4.f * std::atan2( normDiff, normSum );
}

// Shortest-arc normalized linear interpolation.
inline Quat quatNlerp( Quat a, Quat b, float t ) noexcept {
	if ( quatDot( a, b ) < 0.f ) {
		b.x = -b.x;
		b.y = -b.y;
		b.z = -b.z;
		b.w = -b.w;
	}
	return quatNormalize( Quat{
		a.x + ( b.x - a.x ) * t,
		a.y + ( b.y - a.y ) * t,
		a.z + ( b.z - a.z ) * t,
		a.w + ( b.w - a.w ) * t,
	} );
}

// Exact shortest-arc spherical linear interpolation.
inline Quat quatSlerp( Quat a, Quat b, float t ) noexcept {
	float d = quatDot( a, b );
	if ( d < 0.f ) {
		d = -d;
		b.x = -b.x;
		b.y = -b.y;
		b.z = -b.z;
		b.w = -b.w;
	}
	if ( d > 0.9995f )
		return quatNlerp( a, b, t );
	const float theta = std::acos( std::clamp( d, -1.f, 1.f ) );
	const float sinT = std::sin( theta );
	const float w0 = std::sin( ( 1.f - t ) * theta ) / sinT;
	const float w1 = std::sin( t * theta ) / sinT;
	return quatNormalize( Quat{
		w0 * a.x + w1 * b.x,
		w0 * a.y + w1 * b.y,
		w0 * a.z + w1 * b.z,
		w0 * a.w + w1 * b.w,
	} );
}

// Shortest-arc quaternion logarithm: returns rotation vector (axis * angleRad).
inline V3 quatToRotVec( Quat q ) noexcept {
	q = quatNormalize( q );
	if ( q.w < 0.f ) {
		q.x = -q.x;
		q.y = -q.y;
		q.z = -q.z;
		q.w = -q.w;
	}
	const V3 v{ q.x, q.y, q.z };
	const float sinHalf = simd_length( v );
	if ( sinHalf < 1.e-5f )
		return v * 2.f;
	const float angle = 2.f * std::atan2( sinHalf, q.w );
	return v * ( angle / sinHalf );
}

// Exponential map from rotation vector (axis * angleRad) to unit quaternion.
inline Quat rotVecToQuat( V3 r ) noexcept {
	const float sq = simd_length_squared( r );
	if ( sq < 1.e-8f ) {
		const float s = 0.5f - sq * ( 1.f / 48.f );
		const float c = 1.f - sq * 0.125f;
		return quatNormalize( Quat{ r.x * s, r.y * s, r.z * s, c } );
	}
	const float angle = std::sqrt( sq );
	const float half = 0.5f * angle;
	const float s = std::sin( half ) / angle;
	const float c = std::cos( half );
	return quatNormalize( Quat{ r.x * s, r.y * s, r.z * s, c } );
}

namespace neon_ops {

#if defined( __ARM_NEON ) || defined( __aarch64__ )
inline float32x4_t rsqrtAccurate( float32x4_t x ) noexcept {
	const float32x4_t safe = vmaxq_f32( x, vdupq_n_f32( 1.e-20f ) );
	float32x4_t est = vrsqrteq_f32( safe );
	est = vmulq_f32( est, vrsqrtsq_f32( vmulq_f32( safe, est ), est ) );
	est = vmulq_f32( est, vrsqrtsq_f32( vmulq_f32( safe, est ), est ) );
	return est;
}

inline void nlerpQuat4( const float* ax, const float* ay, const float* az, const float* aw, const float* bx,
						const float* by, const float* bz, const float* bw, float32x4_t vt, float* ox, float* oy,
						float* oz, float* ow ) noexcept {
	const float32x4_t vax = vld1q_f32( ax );
	const float32x4_t vay = vld1q_f32( ay );
	const float32x4_t vaz = vld1q_f32( az );
	const float32x4_t vaw = vld1q_f32( aw );

	float32x4_t vbx = vld1q_f32( bx );
	float32x4_t vby = vld1q_f32( by );
	float32x4_t vbz = vld1q_f32( bz );
	float32x4_t vbw = vld1q_f32( bw );

	const float32x4_t dot =
		vfmaq_f32( vfmaq_f32( vfmaq_f32( vmulq_f32( vax, vbx ), vay, vby ), vaz, vbz ), vaw, vbw );
	const uint32x4_t neg = vcltq_f32( dot, vdupq_n_f32( 0.f ) );
	vbx = vbslq_f32( neg, vnegq_f32( vbx ), vbx );
	vby = vbslq_f32( neg, vnegq_f32( vby ), vby );
	vbz = vbslq_f32( neg, vnegq_f32( vbz ), vbz );
	vbw = vbslq_f32( neg, vnegq_f32( vbw ), vbw );

	float32x4_t rx = vfmaq_f32( vax, vsubq_f32( vbx, vax ), vt );
	float32x4_t ry = vfmaq_f32( vay, vsubq_f32( vby, vay ), vt );
	float32x4_t rz = vfmaq_f32( vaz, vsubq_f32( vbz, vaz ), vt );
	float32x4_t rw = vfmaq_f32( vaw, vsubq_f32( vbw, vaw ), vt );

	const float32x4_t n2 = vfmaq_f32( vfmaq_f32( vfmaq_f32( vmulq_f32( rx, rx ), ry, ry ), rz, rz ), rw, rw );
	const float32x4_t inv = rsqrtAccurate( n2 );

	vst1q_f32( ox, vmulq_f32( rx, inv ) );
	vst1q_f32( oy, vmulq_f32( ry, inv ) );
	vst1q_f32( oz, vmulq_f32( rz, inv ) );
	vst1q_f32( ow, vmulq_f32( rw, inv ) );
}

inline void mulQuat4( const float* ax, const float* ay, const float* az, const float* aw, const float* bx,
					  const float* by, const float* bz, const float* bw, float* ox, float* oy, float* oz,
					  float* ow ) noexcept {
	const float32x4_t vax = vld1q_f32( ax );
	const float32x4_t vay = vld1q_f32( ay );
	const float32x4_t vaz = vld1q_f32( az );
	const float32x4_t vaw = vld1q_f32( aw );

	const float32x4_t vbx = vld1q_f32( bx );
	const float32x4_t vby = vld1q_f32( by );
	const float32x4_t vbz = vld1q_f32( bz );
	const float32x4_t vbw = vld1q_f32( bw );

	const float32x4_t rx =
		vfmsq_f32( vfmaq_f32( vfmaq_f32( vmulq_f32( vaw, vbx ), vax, vbw ), vay, vbz ), vaz, vby );
	const float32x4_t ry =
		vfmaq_f32( vfmaq_f32( vfmsq_f32( vmulq_f32( vaw, vby ), vax, vbz ), vay, vbw ), vaz, vbx );
	const float32x4_t rz =
		vfmaq_f32( vfmsq_f32( vfmaq_f32( vmulq_f32( vaw, vbz ), vax, vby ), vay, vbx ), vaz, vbw );
	const float32x4_t rw =
		vfmsq_f32( vfmsq_f32( vfmsq_f32( vmulq_f32( vaw, vbw ), vax, vbx ), vay, vby ), vaz, vbz );

	vst1q_f32( ox, rx );
	vst1q_f32( oy, ry );
	vst1q_f32( oz, rz );
	vst1q_f32( ow, rw );
}
#endif

} // namespace neon_ops

// ============================================================================
// 48-Bit Smallest-Three Quantized Quaternion & 16-Bit Quantized Translation
// ============================================================================

struct PackedQuat48 {
	uint8_t bytes[6]{};

	static PackedQuat48 encode( Quat q ) noexcept {
		q = quatNormalize( q );
		const float c[4] = { q.x, q.y, q.z, q.w };
		uint32_t maxIdx = 0;
		float maxAbs = std::fabs( c[0] );
		for ( uint32_t i = 1; i < 4; ++i ) {
			const float a = std::fabs( c[i] );
			if ( a > maxAbs ) {
				maxAbs = a;
				maxIdx = i;
			}
		}
		const float sign = ( c[maxIdx] < 0.f ) ? -1.f : 1.f;
		uint32_t qv[3]{};
		uint32_t out = 0;
		constexpr float kScale = 32767.f / ( 2.f * kInvSqrt2 );
		for ( uint32_t i = 0; i < 4; ++i ) {
			if ( i == maxIdx )
				continue;
			const float val = std::clamp( c[i] * sign, -kInvSqrt2, kInvSqrt2 );
			const float norm = ( val + kInvSqrt2 ) * kScale;
			qv[out++] = uint32_t( std::clamp( std::lround( norm ), 0L, 32767L ) );
		}
		const uint64_t bits = uint64_t( maxIdx & 3u ) | ( uint64_t( qv[0] & 0x7FFFu ) << 2 ) |
							  ( uint64_t( qv[1] & 0x7FFFu ) << 17 ) | ( uint64_t( qv[2] & 0x7FFFu ) << 32 );
		PackedQuat48 p{};
		for ( int b = 0; b < 6; ++b )
			p.bytes[b] = uint8_t( ( bits >> ( b * 8 ) ) & 0xFFu );
		return p;
	}

	Quat decode() const noexcept {
		uint64_t bits = 0;
		for ( int b = 0; b < 6; ++b )
			bits |= uint64_t( bytes[b] ) << ( b * 8 );

		const uint32_t maxIdx = uint32_t( bits & 3u );
		const uint32_t q0 = uint32_t( ( bits >> 2 ) & 0x7FFFu );
		const uint32_t q1 = uint32_t( ( bits >> 17 ) & 0x7FFFu );
		const uint32_t q2 = uint32_t( ( bits >> 32 ) & 0x7FFFu );

		constexpr float kInvScale = ( 2.f * kInvSqrt2 ) / 32767.f;
		const float vals[3] = {
			float( q0 ) * kInvScale - kInvSqrt2,
			float( q1 ) * kInvScale - kInvSqrt2,
			float( q2 ) * kInvScale - kInvSqrt2,
		};
		const float sqSum = vals[0] * vals[0] + vals[1] * vals[1] + vals[2] * vals[2];
		const float missing = std::sqrt( std::max( 0.f, 1.f - sqSum ) );

		float c[4]{};
		uint32_t in = 0;
		for ( uint32_t i = 0; i < 4; ++i )
			c[i] = ( i == maxIdx ) ? missing : vals[in++];
		return quatNormalize( Quat{ c[0], c[1], c[2], c[3] } );
	}
};
static_assert( sizeof( PackedQuat48 ) == 6 );

struct Vec3QuantBounds {
	V3 minV{};
	V3 extentV{};
};

struct PackedVec3_48 {
	uint16_t x = 0;
	uint16_t y = 0;
	uint16_t z = 0;

	static PackedVec3_48 encode( V3 v, const Vec3QuantBounds& b ) noexcept {
		auto quant = []( float val, float lo, float ext ) noexcept -> uint16_t {
			if ( ext <= 1.e-7f )
				return 0u;
			const float n = std::clamp( ( val - lo ) / ext, 0.f, 1.f );
			return uint16_t( std::clamp( std::lround( n * 65535.f ), 0L, 65535L ) );
		};
		return {
			quant( v.x, b.minV.x, b.extentV.x ),
			quant( v.y, b.minV.y, b.extentV.y ),
			quant( v.z, b.minV.z, b.extentV.z ),
		};
	}

	V3 decode( const Vec3QuantBounds& b ) const noexcept {
		constexpr float kInv = 1.f / 65535.f;
		return V3{
			b.minV.x + float( x ) * kInv * b.extentV.x,
			b.minV.y + float( y ) * kInv * b.extentV.y,
			b.minV.z + float( z ) * kInv * b.extentV.z,
		};
	}
};
static_assert( sizeof( PackedVec3_48 ) == 6 );

// ============================================================================
// Decima Immutable Resources: SkeletonResource & AnimationClipResource
// ============================================================================

struct BoneMask {
	uint32_t maskId = 0;
	std::vector<float> weights; // [0..1] per bone
};

struct SkeletonData {
	std::vector<int16_t> parentIndex; // Topological order: parent[0] == -1, parent[i] < i
	std::vector<V3> bindPos;
	std::vector<Quat> bindRot;
	std::vector<V3> bindScale;
	std::vector<V3> invBindPos;
	std::vector<Quat> invBindRot;
	std::vector<V3> invBindScale;
	std::vector<BoneMask> masks;

	uint32_t boneCount() const noexcept { return uint32_t( parentIndex.size() ); }

	fx::Result<fx::Unit, AnimError> validate() const noexcept {
		const size_t n = parentIndex.size();
		if ( n == 0 || bindPos.size() != n || bindRot.size() != n || bindScale.size() != n )
			return fx::Result<fx::Unit, AnimError>::failure( AnimError::InvalidBoneHierarchy );
		if ( parentIndex[0] != -1 )
			return fx::Result<fx::Unit, AnimError>::failure( AnimError::InvalidBoneHierarchy );
		for ( size_t i = 1; i < n; ++i ) {
			if ( parentIndex[i] < 0 || size_t( parentIndex[i] ) >= i )
				return fx::Result<fx::Unit, AnimError>::failure( AnimError::InvalidBoneHierarchy );
		}
		return fx::Result<fx::Unit, AnimError>::success( fx::Unit{} );
	}

	// Precompute inverse bind-pose transforms from topological bind pose.
	void computeInverseBindPose() {
		const size_t n = parentIndex.size();
		std::vector<V3> mPos( n );
		std::vector<Quat> mRot( n );
		std::vector<V3> mScale( n );
		invBindPos.resize( n );
		invBindRot.resize( n );
		invBindScale.resize( n );

		for ( size_t i = 0; i < n; ++i ) {
			const int16_t p = parentIndex[i];
			if ( p < 0 ) {
				mPos[i] = bindPos[i];
				mRot[i] = quatNormalize( bindRot[i] );
				mScale[i] = bindScale[i];
			} else {
				const size_t pi = size_t( p );
				mRot[i] = quatNormalize( quatMul( mRot[pi], bindRot[i] ) );
				mScale[i] = mScale[pi] * bindScale[i];
				mPos[i] = mPos[pi] + quatRotate( mRot[pi], bindPos[i] * mScale[pi] );
			}
			const Quat invR = quatConj( mRot[i] );
			const V3 invS{
				std::fabs( mScale[i].x ) > 1.e-6f ? 1.f / mScale[i].x : 1.f,
				std::fabs( mScale[i].y ) > 1.e-6f ? 1.f / mScale[i].y : 1.f,
				std::fabs( mScale[i].z ) > 1.e-6f ? 1.f / mScale[i].z : 1.f,
			};
			invBindRot[i] = invR;
			invBindScale[i] = invS;
			invBindPos[i] = quatRotate( invR, -mPos[i] ) * invS;
		}
	}
};

using SkeletonResource = engine::core::Resource<SkeletonData>;

struct AnimationClipData {
	uint32_t boneCount = 0;
	uint32_t frameCount = 0;
	float sampleRateHz = 60.f;
	float durationSec = 0.f;
	bool looping = true;

	// Packed 48-bit smallest-three rotations: [frame * boneCount + bone]
	std::vector<PackedQuat48> rotKeys;

	// Sparse 16-bit quantized translations: constant bones store 0 bytes/frame!
	std::vector<int16_t> boneToPosTrack; // -1 => constant (uses constPos[bone])
	std::vector<V3> constPos;
	std::vector<Vec3QuantBounds> posBounds;
	uint32_t animatedPosTrackCount = 0;
	std::vector<PackedVec3_48> posKeys; // [frame * animatedPosTrackCount + track]

	// Root endpoints for exact wrap-aware root-motion extraction
	V3 rootStartPos{};
	V3 rootEndPos{};
	Quat rootStartRot = Quat::identity();
	Quat rootEndRot = Quat::identity();

	size_t compressedBytes() const noexcept {
		return rotKeys.size() * sizeof( PackedQuat48 ) + posKeys.size() * sizeof( PackedVec3_48 ) +
			   posBounds.size() * sizeof( Vec3QuantBounds ) + constPos.size() * sizeof( V3 ) +
			   boneToPosTrack.size() * sizeof( int16_t );
	}

	// Comparison baseline: uncompressed AoS Transform (pos 16 B + rot 16 B + scale 16 B = 48 B/bone/frame).
	size_t uncompressedAosBytes() const noexcept {
		return size_t( frameCount ) * size_t( boneCount ) * sizeof( Transform );
	}
};

using AnimationClipResource = engine::core::Resource<AnimationClipData>;

// Compress a dense frame-major AoS clip [frame * boneCount + bone] into a compact
// AnimationClipData (48-bit quaternions + sparse 16-bit quantized translations).
inline fx::Result<AnimationClipData, AnimError> compressClip( std::span<const Transform> framesAoS,
															  uint32_t boneCount, uint32_t frameCount,
															  float sampleRateHz = 60.f, bool looping = true,
															  float posStaticEps = 1.e-4f ) {
	if ( boneCount == 0u || frameCount == 0u || sampleRateHz <= 0.f ||
		 framesAoS.size() != size_t( boneCount ) * size_t( frameCount ) ) {
		return fx::Result<AnimationClipData, AnimError>::failure( AnimError::EmptyClip );
	}

	AnimationClipData clip{};
	clip.boneCount = boneCount;
	clip.frameCount = frameCount;
	clip.sampleRateHz = sampleRateHz;
	clip.durationSec = ( frameCount > 1u ) ? float( frameCount - 1u ) / sampleRateHz : 0.f;
	clip.looping = looping;

	clip.rotKeys.resize( size_t( frameCount ) * size_t( boneCount ) );
	clip.boneToPosTrack.assign( boneCount, int16_t( -1 ) );
	clip.constPos.resize( boneCount );

	// 1. Detect constant vs animated translation tracks & compute per-track AABBs.
	for ( uint32_t b = 0; b < boneCount; ++b ) {
		V3 lo = framesAoS[b].pos;
		V3 hi = lo;
		for ( uint32_t f = 1; f < frameCount; ++f ) {
			const V3 p = framesAoS[size_t( f ) * boneCount + b].pos;
			lo = simd_min( lo, p );
			hi = simd_max( hi, p );
		}
		clip.constPos[b] = framesAoS[b].pos;
		const V3 ext = hi - lo;
		if ( ext.x > posStaticEps || ext.y > posStaticEps || ext.z > posStaticEps ) {
			clip.boneToPosTrack[b] = int16_t( clip.animatedPosTrackCount++ );
			clip.posBounds.push_back( Vec3QuantBounds{ lo, ext } );
		}
	}

	// 2. Pack rotations (48-bit smallest-three) & animated translations (48-bit quantized).
	clip.posKeys.resize( size_t( frameCount ) * size_t( clip.animatedPosTrackCount ) );
	for ( uint32_t f = 0; f < frameCount; ++f ) {
		for ( uint32_t b = 0; b < boneCount; ++b ) {
			const auto& xform = framesAoS[size_t( f ) * boneCount + b];
			clip.rotKeys[size_t( f ) * boneCount + b] = PackedQuat48::encode( xform.rot );
			const int16_t track = clip.boneToPosTrack[b];
			if ( track >= 0 ) {
				clip.posKeys[size_t( f ) * clip.animatedPosTrackCount + uint32_t( track )] =
					PackedVec3_48::encode( xform.pos, clip.posBounds[size_t( track )] );
			}
		}
	}

	clip.rootStartPos = framesAoS[0].pos;
	clip.rootStartRot = quatNormalize( framesAoS[0].rot );
	clip.rootEndPos = framesAoS[size_t( frameCount - 1u ) * boneCount].pos;
	clip.rootEndRot = quatNormalize( framesAoS[size_t( frameCount - 1u ) * boneCount].rot );
	return fx::Result<AnimationClipData, AnimError>::success( std::move( clip ) );
}

// ============================================================================
// NEON-Aligned SoA PoseBuffer & Mutable SkeletonInstance
// ============================================================================

struct PoseBuffer {
	uint32_t boneCount = 0;
	uint32_t paddedCount = 0; // Multiple of 4 for branchless 4-wide NEON loops

	// Local-space SoA arrays
	std::vector<float> posX, posY, posZ;
	std::vector<float> rotX, rotY, rotZ, rotW;
	std::vector<float> scaleX, scaleY, scaleZ;

	// Model-space FK SoA arrays
	std::vector<float> modelPosX, modelPosY, modelPosZ;
	std::vector<float> modelRotX, modelRotY, modelRotZ, modelRotW;
	std::vector<float> modelScaleX, modelScaleY, modelScaleZ;

	void resize( uint32_t bones ) {
		boneCount = bones;
		paddedCount = ( bones + 3u ) & ~3u;
		posX.assign( paddedCount, 0.f );
		posY.assign( paddedCount, 0.f );
		posZ.assign( paddedCount, 0.f );
		rotX.assign( paddedCount, 0.f );
		rotY.assign( paddedCount, 0.f );
		rotZ.assign( paddedCount, 0.f );
		rotW.assign( paddedCount, 1.f );
		scaleX.assign( paddedCount, 1.f );
		scaleY.assign( paddedCount, 1.f );
		scaleZ.assign( paddedCount, 1.f );

		modelPosX.assign( paddedCount, 0.f );
		modelPosY.assign( paddedCount, 0.f );
		modelPosZ.assign( paddedCount, 0.f );
		modelRotX.assign( paddedCount, 0.f );
		modelRotY.assign( paddedCount, 0.f );
		modelRotZ.assign( paddedCount, 0.f );
		modelRotW.assign( paddedCount, 1.f );
		modelScaleX.assign( paddedCount, 1.f );
		modelScaleY.assign( paddedCount, 1.f );
		modelScaleZ.assign( paddedCount, 1.f );
	}

	void setBindPose( const SkeletonData& skel ) noexcept {
		const uint32_t n = std::min( boneCount, skel.boneCount() );
		for ( uint32_t i = 0; i < n; ++i ) {
			posX[i] = skel.bindPos[i].x;
			posY[i] = skel.bindPos[i].y;
			posZ[i] = skel.bindPos[i].z;
			rotX[i] = skel.bindRot[i].x;
			rotY[i] = skel.bindRot[i].y;
			rotZ[i] = skel.bindRot[i].z;
			rotW[i] = skel.bindRot[i].w;
			scaleX[i] = skel.bindScale[i].x;
			scaleY[i] = skel.bindScale[i].y;
			scaleZ[i] = skel.bindScale[i].z;
		}
	}

	V3 localPos( uint32_t i ) const noexcept { return { posX[i], posY[i], posZ[i] }; }
	Quat localRot( uint32_t i ) const noexcept { return { rotX[i], rotY[i], rotZ[i], rotW[i] }; }
	V3 localScale( uint32_t i ) const noexcept { return { scaleX[i], scaleY[i], scaleZ[i] }; }

	void setLocal( uint32_t i, V3 p, Quat q, V3 s = { 1.f, 1.f, 1.f } ) noexcept {
		posX[i] = p.x;
		posY[i] = p.y;
		posZ[i] = p.z;
		rotX[i] = q.x;
		rotY[i] = q.y;
		rotZ[i] = q.z;
		rotW[i] = q.w;
		scaleX[i] = s.x;
		scaleY[i] = s.y;
		scaleZ[i] = s.z;
	}

	V3 modelPos( uint32_t i ) const noexcept { return { modelPosX[i], modelPosY[i], modelPosZ[i] }; }
	Quat modelRot( uint32_t i ) const noexcept {
		return { modelRotX[i], modelRotY[i], modelRotZ[i], modelRotW[i] };
	}
};

struct RootMotionDelta {
	V3 deltaPos{};
	Quat deltaRot = Quat::identity();
};

// Zero-alloc compressed clip evaluation into pre-sized SoA PoseBuffer.
inline void evaluateClip( const AnimationClipData& clip, float timeSec, PoseBuffer& outPose,
						  bool useSlerp = false ) noexcept {
	if ( clip.boneCount == 0u || clip.frameCount == 0u || outPose.boneCount < clip.boneCount )
		return;

	float t = timeSec;
	if ( clip.durationSec > 0.f ) {
		if ( clip.looping ) {
			t = std::fmod( t, clip.durationSec );
			if ( t < 0.f )
				t += clip.durationSec;
		} else {
			t = std::clamp( t, 0.f, clip.durationSec );
		}
	} else {
		t = 0.f;
	}

	const float fPos = t * clip.sampleRateHz;
	const uint32_t f0 = std::min( uint32_t( fPos ), clip.frameCount - 1u );
	const uint32_t f1 = std::min( f0 + 1u, clip.frameCount - 1u );
	const float alpha = std::clamp( fPos - float( f0 ), 0.f, 1.f );

	const size_t baseRot0 = size_t( f0 ) * clip.boneCount;
	const size_t baseRot1 = size_t( f1 ) * clip.boneCount;
	const size_t basePos0 = size_t( f0 ) * clip.animatedPosTrackCount;
	const size_t basePos1 = size_t( f1 ) * clip.animatedPosTrackCount;

	for ( uint32_t b = 0; b < clip.boneCount; ++b ) {
		const Quat q0 = clip.rotKeys[baseRot0 + b].decode();
		const Quat q1 = clip.rotKeys[baseRot1 + b].decode();
		const Quat q = useSlerp ? quatSlerp( q0, q1, alpha ) : quatNlerp( q0, q1, alpha );
		outPose.rotX[b] = q.x;
		outPose.rotY[b] = q.y;
		outPose.rotZ[b] = q.z;
		outPose.rotW[b] = q.w;

		const int16_t tr = clip.boneToPosTrack[b];
		if ( tr < 0 ) {
			const V3 p = clip.constPos[b];
			outPose.posX[b] = p.x;
			outPose.posY[b] = p.y;
			outPose.posZ[b] = p.z;
		} else {
			const auto& bnd = clip.posBounds[size_t( tr )];
			const V3 p0 = clip.posKeys[basePos0 + uint32_t( tr )].decode( bnd );
			const V3 p1 = clip.posKeys[basePos1 + uint32_t( tr )].decode( bnd );
			const V3 p = p0 + ( p1 - p0 ) * alpha;
			outPose.posX[b] = p.x;
			outPose.posY[b] = p.y;
			outPose.posZ[b] = p.z;
		}
		outPose.scaleX[b] = 1.f;
		outPose.scaleY[b] = 1.f;
		outPose.scaleZ[b] = 1.f;
	}
}

// Sample root bone (index 0) transform at arbitrary clip time (zero allocs).
inline Transform sampleRootTransform( const AnimationClipData& clip, float timeSec ) noexcept {
	Transform out{};
	if ( clip.boneCount == 0u || clip.frameCount == 0u )
		return out;
	float t = ( clip.durationSec > 0.f ) ? std::clamp( timeSec, 0.f, clip.durationSec ) : 0.f;
	const float fPos = t * clip.sampleRateHz;
	const uint32_t f0 = std::min( uint32_t( fPos ), clip.frameCount - 1u );
	const uint32_t f1 = std::min( f0 + 1u, clip.frameCount - 1u );
	const float alpha = std::clamp( fPos - float( f0 ), 0.f, 1.f );

	const Quat q0 = clip.rotKeys[size_t( f0 ) * clip.boneCount].decode();
	const Quat q1 = clip.rotKeys[size_t( f1 ) * clip.boneCount].decode();
	out.rot = quatSlerp( q0, q1, alpha );

	const int16_t tr = clip.boneToPosTrack[0];
	if ( tr < 0 ) {
		out.pos = clip.constPos[0];
	} else {
		const auto& bnd = clip.posBounds[size_t( tr )];
		const V3 p0 = clip.posKeys[size_t( f0 ) * clip.animatedPosTrackCount + uint32_t( tr )].decode( bnd );
		const V3 p1 = clip.posKeys[size_t( f1 ) * clip.animatedPosTrackCount + uint32_t( tr )].decode( bnd );
		out.pos = p0 + ( p1 - p0 ) * alpha;
	}
	return out;
}

// Extract root-motion delta between [t0, t1], handling seamless looping wraparound.
inline RootMotionDelta extractRootMotion( const AnimationClipData& clip, float t0, float t1 ) noexcept {
	RootMotionDelta delta{};
	if ( clip.boneCount == 0u || clip.frameCount < 2u || clip.durationSec <= 0.f || !std::isfinite( t0 ) ||
		 !std::isfinite( t1 ) )
		return delta;

	if ( !clip.looping ) {
		const Transform a = sampleRootTransform( clip, t0 );
		const Transform b = sampleRootTransform( clip, t1 );
		delta.deltaPos = b.pos - a.pos;
		delta.deltaRot = quatNormalize( quatMul( b.rot, quatConj( a.rot ) ) );
		return delta;
	}

	const double dur = double( clip.durationSec );
	const int64_t c0 = int64_t( std::floor( double( t0 ) / dur ) );
	const int64_t c1 = int64_t( std::floor( double( t1 ) / dur ) );
	const float w0 = std::clamp( float( double( t0 ) - double( c0 ) * dur ), 0.f, clip.durationSec );
	const float w1 = std::clamp( float( double( t1 ) - double( c1 ) * dur ), 0.f, clip.durationSec );
	const Transform a = sampleRootTransform( clip, w0 );
	const Transform b = sampleRootTransform( clip, w1 );
	const int64_t cycles = c1 - c0;

	if ( cycles == 0 ) {
		delta.deltaPos = b.pos - a.pos;
		delta.deltaRot = quatNormalize( quatMul( b.rot, quatConj( a.rot ) ) );
		return delta;
	}

	const V3 cyclePos = clip.rootEndPos - clip.rootStartPos;
	const Quat cycleRot = quatNormalize( quatMul( clip.rootEndRot, quatConj( clip.rootStartRot ) ) );
	auto quatPow = []( Quat base, uint64_t exp ) noexcept -> Quat {
		Quat acc = Quat::identity();
		Quat cur = quatNormalize( base );
		while ( exp > 0u ) {
			if ( ( exp & 1u ) != 0u )
				acc = quatNormalize( quatMul( cur, acc ) );
			exp >>= 1u;
			if ( exp > 0u )
				cur = quatNormalize( quatMul( cur, cur ) );
		}
		return acc;
	};

	delta.deltaPos = ( b.pos - a.pos ) + cyclePos * float( cycles );
	if ( cycles > 0 ) {
		const Quat tailRot = quatNormalize( quatMul( clip.rootEndRot, quatConj( a.rot ) ) );
		const Quat midRot = quatPow( cycleRot, uint64_t( cycles - 1 ) );
		const Quat headRot = quatNormalize( quatMul( b.rot, quatConj( clip.rootStartRot ) ) );
		delta.deltaRot = quatNormalize( quatMul( headRot, quatMul( midRot, tailRot ) ) );
	} else {
		const Quat tailRot = quatNormalize( quatMul( clip.rootStartRot, quatConj( a.rot ) ) );
		const Quat midRot = quatPow( quatConj( cycleRot ), uint64_t( -( cycles + 1 ) ) );
		const Quat headRot = quatNormalize( quatMul( b.rot, quatConj( clip.rootEndRot ) ) );
		delta.deltaRot = quatNormalize( quatMul( headRot, quatMul( midRot, tailRot ) ) );
	}
	return delta;
}

// 4-wide ARM64 NEON uniform pose blend (zero allocs).
inline void blendPoses( const PoseBuffer& a, const PoseBuffer& b, float alpha, PoseBuffer& out ) noexcept {
	const uint32_t n = std::min( { a.boneCount, b.boneCount, out.boneCount } );
	const float t = std::clamp( alpha, 0.f, 1.f );
	uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
	const float32x4_t vt = vdupq_n_f32( t );
	for ( ; i + 4u <= n; i += 4u ) {
		auto lerp4 = [&]( const float* pa, const float* pb, float* po ) noexcept {
			const float32x4_t va = vld1q_f32( pa + i );
			const float32x4_t vb = vld1q_f32( pb + i );
			vst1q_f32( po + i, vfmaq_f32( va, vsubq_f32( vb, va ), vt ) );
		};
		lerp4( a.posX.data(), b.posX.data(), out.posX.data() );
		lerp4( a.posY.data(), b.posY.data(), out.posY.data() );
		lerp4( a.posZ.data(), b.posZ.data(), out.posZ.data() );
		lerp4( a.scaleX.data(), b.scaleX.data(), out.scaleX.data() );
		lerp4( a.scaleY.data(), b.scaleY.data(), out.scaleY.data() );
		lerp4( a.scaleZ.data(), b.scaleZ.data(), out.scaleZ.data() );
		neon_ops::nlerpQuat4( a.rotX.data() + i, a.rotY.data() + i, a.rotZ.data() + i, a.rotW.data() + i,
							  b.rotX.data() + i, b.rotY.data() + i, b.rotZ.data() + i, b.rotW.data() + i, vt,
							  out.rotX.data() + i, out.rotY.data() + i, out.rotZ.data() + i,
							  out.rotW.data() + i );
	}
#endif
	for ( ; i < n; ++i ) {
		const V3 p = a.localPos( i ) + ( b.localPos( i ) - a.localPos( i ) ) * t;
		const V3 s = a.localScale( i ) + ( b.localScale( i ) - a.localScale( i ) ) * t;
		const Quat q = quatNlerp( a.localRot( i ), b.localRot( i ), t );
		out.setLocal( i, p, q, s );
	}
}

// Layered per-bone masked pose blending (e.g., upper-body sword slash over lower-body run).
inline void blendPosesMasked( const PoseBuffer& base, const PoseBuffer& layer,
							  std::span<const float> boneWeights, float layerAlpha, PoseBuffer& out ) noexcept {
	const uint32_t n = std::min( { base.boneCount, layer.boneCount, out.boneCount } );
	const float globalW = std::clamp( layerAlpha, 0.f, 1.f );
	for ( uint32_t i = 0; i < n; ++i ) {
		const float mw = ( i < boneWeights.size() ) ? std::clamp( boneWeights[i], 0.f, 1.f ) : 0.f;
		const float w = mw * globalW;
		if ( w <= 1.e-6f ) {
			out.setLocal( i, base.localPos( i ), base.localRot( i ), base.localScale( i ) );
		} else if ( w >= 1.f - 1.e-6f ) {
			out.setLocal( i, layer.localPos( i ), layer.localRot( i ), layer.localScale( i ) );
		} else {
			const V3 p = base.localPos( i ) + ( layer.localPos( i ) - base.localPos( i ) ) * w;
			const V3 s = base.localScale( i ) + ( layer.localScale( i ) - base.localScale( i ) ) * w;
			const Quat q = quatNlerp( base.localRot( i ), layer.localRot( i ), w );
			out.setLocal( i, p, q, s );
		}
	}
}

// Additive montage application: base += weight * (additive - refPose).
inline void applyAdditivePose( PoseBuffer& baseInOut, const PoseBuffer& additive, const PoseBuffer& refPose,
							   float weight, std::span<const float> boneWeights = {} ) noexcept {
	const uint32_t n = std::min( { baseInOut.boneCount, additive.boneCount, refPose.boneCount } );
	const float globalW = std::clamp( weight, 0.f, 1.f );
	if ( globalW <= 1.e-6f )
		return;
	for ( uint32_t i = 0; i < n; ++i ) {
		const float mw = boneWeights.empty()
							 ? 1.f
							 : ( i < boneWeights.size() ? std::clamp( boneWeights[i], 0.f, 1.f ) : 0.f );
		const float w = globalW * mw;
		if ( w <= 1.e-6f )
			continue;
		const V3 dp = additive.localPos( i ) - refPose.localPos( i );
		const Quat dq = quatNormalize( quatMul( additive.localRot( i ), quatConj( refPose.localRot( i ) ) ) );
		const Quat scaledDq = quatNlerp( Quat::identity(), dq, w );
		const V3 ds = additive.localScale( i ) - refPose.localScale( i );
		baseInOut.setLocal( i, baseInOut.localPos( i ) + dp * w,
							quatNormalize( quatMul( scaledDq, baseInOut.localRot( i ) ) ),
							baseInOut.localScale( i ) + ds * w );
	}
}

// Topological local-to-model FK traversal (parent[i] < i guaranteed).
inline void computeModelSpaceFK( const SkeletonData& skel, PoseBuffer& pose ) noexcept {
	const uint32_t n = std::min( skel.boneCount(), pose.boneCount );
	if ( n == 0u )
		return;

	// Root bone 0
	pose.modelPosX[0] = pose.posX[0];
	pose.modelPosY[0] = pose.posY[0];
	pose.modelPosZ[0] = pose.posZ[0];
	pose.modelRotX[0] = pose.rotX[0];
	pose.modelRotY[0] = pose.rotY[0];
	pose.modelRotZ[0] = pose.rotZ[0];
	pose.modelRotW[0] = pose.rotW[0];
	pose.modelScaleX[0] = pose.scaleX[0];
	pose.modelScaleY[0] = pose.scaleY[0];
	pose.modelScaleZ[0] = pose.scaleZ[0];

	for ( uint32_t i = 1; i < n; ++i ) {
		const int16_t pi = skel.parentIndex[i];
		if ( pi < 0 || uint32_t( pi ) >= i )
			continue;
		const uint32_t p = uint32_t( pi );
		const Quat pRot{ pose.modelRotX[p], pose.modelRotY[p], pose.modelRotZ[p], pose.modelRotW[p] };
		const V3 pPos{ pose.modelPosX[p], pose.modelPosY[p], pose.modelPosZ[p] };
		const V3 pScale{ pose.modelScaleX[p], pose.modelScaleY[p], pose.modelScaleZ[p] };

		const Quat lRot{ pose.rotX[i], pose.rotY[i], pose.rotZ[i], pose.rotW[i] };
		const V3 lPos{ pose.posX[i], pose.posY[i], pose.posZ[i] };
		const V3 lScale{ pose.scaleX[i], pose.scaleY[i], pose.scaleZ[i] };

		const Quat mRot = quatNormalize( quatMul( pRot, lRot ) );
		const V3 mScale = pScale * lScale;
		const V3 mPos = pPos + quatRotate( pRot, lPos * pScale );

		pose.modelPosX[i] = mPos.x;
		pose.modelPosY[i] = mPos.y;
		pose.modelPosZ[i] = mPos.z;
		pose.modelRotX[i] = mRot.x;
		pose.modelRotY[i] = mRot.y;
		pose.modelRotZ[i] = mRot.z;
		pose.modelRotW[i] = mRot.w;
		pose.modelScaleX[i] = mScale.x;
		pose.modelScaleY[i] = mScale.y;
		pose.modelScaleZ[i] = mScale.z;
	}
}

// Decima mutable SkeletonInstance referencing an immutable SkeletonResource.
class SkeletonInstance {
	const SkeletonResource* resource = nullptr;

public:
	PoseBuffer pose{};
	PoseBuffer scratch{};

	fx::Result<fx::Unit, AnimError> bind( const SkeletonResource* res ) {
		if ( !res )
			return fx::Result<fx::Unit, AnimError>::failure( AnimError::NullResource );
		if ( !res->uuid )
			return fx::Result<fx::Unit, AnimError>::failure( AnimError::NilUuid );
		auto valid = res->data.validate();
		if ( !valid )
			return valid;
		resource = res;
		pose.resize( res->data.boneCount() );
		scratch.resize( res->data.boneCount() );
		pose.setBindPose( res->data );
		computeModelSpaceFK( res->data, pose );
		return fx::Result<fx::Unit, AnimError>::success( fx::Unit{} );
	}

	const SkeletonResource* skeleton() const noexcept { return resource; }
	bool isBound() const noexcept { return resource != nullptr; }

	void updateFK() noexcept {
		if ( resource )
			computeModelSpaceFK( resource->data, pose );
	}
};

// ============================================================================
// Inertialization (GDC 2018 Bollo Cubic-Hermite & Spring-Damper)
// O(1) per-bone memory, ZERO dual-pose evaluation cost, exact C1 continuity!
// ============================================================================

enum class InertializeMode : uint8_t {
	CubicHermite = 0, // Finite-time C1 polynomial reaching exact 0 at t = durationSec
	SpringDamper = 1, // Critically-damped spring supporting infinite chained interruptions
};

class PoseInertializer {
	struct BoneOffset {
		V3 pos0{};
		V3 posVel0{};
		V3 rot0{}; // Shortest-arc rotation vector log(q_src * conj(q_dst))
		V3 angVel0{};
	};

	std::vector<BoneOffset> offsets;
	InertializeMode mode = InertializeMode::CubicHermite;
	float elapsedSec = 0.f;
	float durationSec = 0.2f;
	bool active = false;

	static void stepSpring( V3& x, V3& v, float w, float dt ) noexcept {
		const float e = std::exp( -w * dt );
		const V3 j1 = v + x * w;
		x = ( x + j1 * dt ) * e;
		v = ( v - j1 * ( w * dt ) ) * e;
	}

public:
	void reserve( uint32_t boneCount ) { offsets.resize( boneCount ); }

	void reset() noexcept {
		active = false;
		elapsedSec = 0.f;
		std::fill( offsets.begin(), offsets.end(), BoneOffset{} );
	}

	bool isActive() const noexcept { return active; }
	float elapsed() const noexcept { return elapsedSec; }
	float duration() const noexcept { return durationSec; }

	// Begin C1 inertialized transition from finite-difference source/target pose pairs.
	// Pass srcAlreadyInertialized = true when srcPrev/srcCurr already include active inertialization
	// (e.g. post-apply pose caches) so chained transitions overwrite with exact residuals instead of
	// double-counting the live spring offset & velocity.
	void beginTransition( const PoseBuffer& srcPrev, const PoseBuffer& srcCurr, float srcDt,
						  const PoseBuffer& dstCurr, const PoseBuffer& dstNext, float dstDt,
						  float transitionDurationOrHalfLifeSec,
						  InertializeMode inertialMode = InertializeMode::CubicHermite,
						  bool srcAlreadyInertialized = false ) noexcept {
		const uint32_t n = std::min( { uint32_t( offsets.size() ), srcPrev.boneCount, srcCurr.boneCount,
									   dstCurr.boneCount, dstNext.boneCount } );
		if ( n == 0u || transitionDurationOrHalfLifeSec <= 1.e-4f ) {
			active = false;
			return;
		}
		const float invSrcDt = ( srcDt > 1.e-6f ) ? ( 1.f / srcDt ) : 0.f;
		const float invDstDt = ( dstDt > 1.e-6f ) ? ( 1.f / dstDt ) : 0.f;

		for ( uint32_t i = 0; i < n; ++i ) {
			const V3 srcP = srcCurr.localPos( i );
			const V3 dstP = dstCurr.localPos( i );
			const V3 srcV = ( srcP - srcPrev.localPos( i ) ) * invSrcDt;
			const V3 dstV = ( dstNext.localPos( i ) - dstP ) * invDstDt;

			const Quat srcQ = srcCurr.localRot( i );
			const Quat dstQ = dstCurr.localRot( i );
			const V3 srcW = quatToRotVec( quatMul( srcQ, quatConj( srcPrev.localRot( i ) ) ) ) * invSrcDt;
			const V3 dstW = quatToRotVec( quatMul( dstNext.localRot( i ), quatConj( dstQ ) ) ) * invDstDt;

			const V3 dx = srcP - dstP;
			const V3 dv = srcV - dstV;
			const V3 dr = quatToRotVec( quatMul( srcQ, quatConj( dstQ ) ) );
			const V3 dw = srcW - dstW;

			if ( !srcAlreadyInertialized && active && inertialMode == InertializeMode::SpringDamper &&
				 mode == InertializeMode::SpringDamper ) {
				// Chained interruption from raw (pre-inertialized) source poses stacks onto live offset &
				// velocity continuously, composing residual SO(3) rotation via quaternion multiplication.
				const V3 prevRot = offsets[i].rot0;
				offsets[i].pos0 += dx;
				offsets[i].posVel0 += dv;
				offsets[i].rot0 = quatToRotVec( quatMul( rotVecToQuat( prevRot ), rotVecToQuat( dr ) ) );
				offsets[i].angVel0 += dw;
			} else {
				offsets[i] = BoneOffset{ dx, dv, dr, dw };
			}
		}

		mode = inertialMode;
		elapsedSec = 0.f;
		durationSec = transitionDurationOrHalfLifeSec;
		active = true;
	}

	// Exact velocity overload for analytical C1 testing or physics-coupled poses.
	void beginTransitionExact( std::span<const V3> srcPos, std::span<const V3> srcVel,
							   std::span<const Quat> srcRot, std::span<const V3> srcAngVel,
							   std::span<const V3> dstPos, std::span<const V3> dstVel,
							   std::span<const Quat> dstRot, std::span<const V3> dstAngVel,
							   float transitionDurationOrHalfLifeSec,
							   InertializeMode inertialMode = InertializeMode::CubicHermite ) noexcept {
		const uint32_t n =
			std::min( { uint32_t( offsets.size() ), uint32_t( srcPos.size() ), uint32_t( srcVel.size() ),
						uint32_t( srcRot.size() ), uint32_t( srcAngVel.size() ), uint32_t( dstPos.size() ),
						uint32_t( dstVel.size() ), uint32_t( dstRot.size() ), uint32_t( dstAngVel.size() ) } );
		if ( n == 0u || transitionDurationOrHalfLifeSec <= 1.e-4f ) {
			active = false;
			return;
		}
		for ( uint32_t i = 0; i < n; ++i ) {
			offsets[i].pos0 = srcPos[i] - dstPos[i];
			offsets[i].posVel0 = srcVel[i] - dstVel[i];
			offsets[i].rot0 = quatToRotVec( quatMul( srcRot[i], quatConj( dstRot[i] ) ) );
			offsets[i].angVel0 = srcAngVel[i] - dstAngVel[i];
		}
		mode = inertialMode;
		elapsedSec = 0.f;
		durationSec = transitionDurationOrHalfLifeSec;
		active = true;
	}

	// Advance offset by dt and apply directly onto single evaluated target PoseBuffer (0 allocs!).
	void apply( PoseBuffer& targetInOut, float dt ) noexcept {
		if ( !active )
			return;
		const uint32_t n = std::min( uint32_t( offsets.size() ), targetInOut.boneCount );
		const float stepDt = std::max( 0.f, dt );

		if ( mode == InertializeMode::CubicHermite ) {
			elapsedSec += stepDt;
			if ( elapsedSec >= durationSec ) {
				active = false;
				return;
			}
			const float T = durationSec;
			const float s = elapsedSec / T;
			const float s2 = s * s;
			const float s3 = s2 * s;
			// Exact C1 Cubic-Hermite basis: h00(0)=1, h00'(0)=0, h10(0)=0, h10'(0)=1; both 0 & deriv 0 at s=1!
			const float h00 = 2.f * s3 - 3.f * s2 + 1.f;
			const float h10 = ( s3 - 2.f * s2 + s ) * T;

			for ( uint32_t i = 0; i < n; ++i ) {
				const auto& o = offsets[i];
				const V3 dp = o.pos0 * h00 + o.posVel0 * h10;
				const V3 dr = o.rot0 * h00 + o.angVel0 * h10;
				targetInOut.setLocal( i, targetInOut.localPos( i ) + dp,
									  quatNormalize( quatMul( rotVecToQuat( dr ), targetInOut.localRot( i ) ) ),
									  targetInOut.localScale( i ) );
			}
		} else {
			// Critically-damped spring-damper: omega = 2 * ln(2) / halfLife
			const float w = ( 2.f * 0.69314718f ) / std::max( 0.005f, durationSec );
			elapsedSec += stepDt;
			float maxResidual = 0.f;
			for ( uint32_t i = 0; i < n; ++i ) {
				auto& o = offsets[i];
				if ( stepDt > 0.f ) {
					stepSpring( o.pos0, o.posVel0, w, stepDt );
					stepSpring( o.rot0, o.angVel0, w, stepDt );
				}
				maxResidual =
					std::max( maxResidual, simd_length_squared( o.pos0 ) + simd_length_squared( o.rot0 ) +
											   0.01f * ( simd_length_squared( o.posVel0 ) +
														 simd_length_squared( o.angVel0 ) ) );
				targetInOut.setLocal(
					i, targetInOut.localPos( i ) + o.pos0,
					quatNormalize( quatMul( rotVecToQuat( o.rot0 ), targetInOut.localRot( i ) ) ),
					targetInOut.localScale( i ) );
			}
			if ( maxResidual < 1.e-10f )
				active = false;
		}
	}
};

// ============================================================================
// Motion Matching Engine (27-Float Padded to 32-Float NEON + 2-Level AABB)
// ============================================================================

struct alignas( 16 ) MotionFeature {
	static constexpr uint32_t kActiveDims = 27;
	static constexpr uint32_t kPaddedDims = 32;

	// Layout:
	//  [0..5]   Future root XY positions at +0.2s, +0.4s, +0.6s (character-local)
	//  [6..11]  Future root XY facing dirs at +0.2s, +0.4s, +0.6s (character-local)
	//  [12..14] Left foot local XYZ position
	//  [15..17] Right foot local XYZ position
	//  [18..20] Left foot local XYZ velocity
	//  [21..23] Right foot local XYZ velocity
	//  [24..26] Hip/pelvis local XYZ velocity
	//  [27..31] Zero padding for exact 8x 4-wide NEON alignment
	alignas( 16 ) float v[kPaddedDims]{};

	void setFuturePos( uint32_t sampleIdx, V2 xy ) noexcept {
		if ( sampleIdx < 3u ) {
			v[sampleIdx * 2u] = xy.x;
			v[sampleIdx * 2u + 1u] = xy.y;
		}
	}
	void setFutureFacing( uint32_t sampleIdx, V2 dirXY ) noexcept {
		if ( sampleIdx < 3u ) {
			v[6u + sampleIdx * 2u] = dirXY.x;
			v[6u + sampleIdx * 2u + 1u] = dirXY.y;
		}
	}
	void setLeftFootPos( V3 p ) noexcept {
		v[12] = p.x;
		v[13] = p.y;
		v[14] = p.z;
	}
	void setRightFootPos( V3 p ) noexcept {
		v[15] = p.x;
		v[16] = p.y;
		v[17] = p.z;
	}
	void setLeftFootVel( V3 vel ) noexcept {
		v[18] = vel.x;
		v[19] = vel.y;
		v[20] = vel.z;
	}
	void setRightFootVel( V3 vel ) noexcept {
		v[21] = vel.x;
		v[22] = vel.y;
		v[23] = vel.z;
	}
	void setHipVel( V3 vel ) noexcept {
		v[24] = vel.x;
		v[25] = vel.y;
		v[26] = vel.z;
	}
};
static_assert( sizeof( MotionFeature ) == 128 && alignof( MotionFeature ) == 16 );

struct MotionFeatureWeights {
	float trajectoryPos = 1.5f;
	float trajectoryFacing = 1.0f;
	float footPos = 0.85f;
	float footVel = 1.0f;
	float hipVel = 1.1f;

	std::array<float, MotionFeature::kPaddedDims> toPerDimWeights() const noexcept {
		std::array<float, MotionFeature::kPaddedDims> w{};
		for ( uint32_t i = 0; i < 6; ++i )
			w[i] = trajectoryPos;
		for ( uint32_t i = 6; i < 12; ++i )
			w[i] = trajectoryFacing;
		for ( uint32_t i = 12; i < 18; ++i )
			w[i] = footPos;
		for ( uint32_t i = 18; i < 24; ++i )
			w[i] = footVel;
		for ( uint32_t i = 24; i < 27; ++i )
			w[i] = hipVel;
		for ( uint32_t i = 27; i < 32; ++i )
			w[i] = 0.f;
		return w;
	}
};

struct MotionFrameMeta {
	uint16_t clipId = 0;
	uint16_t flags = 0;
	uint32_t clipFrame = 0;
};

struct MotionMatchResult {
	uint32_t frameIndex = 0;
	MotionFrameMeta meta{};
	float costSq = std::numeric_limits<float>::infinity();
	uint32_t coarseBlocksPruned = 0;
	uint32_t fineBlocksPruned = 0;
	uint32_t framesEvaluated = 0;
};

class MotionDatabase {
public:
	static constexpr uint32_t kFineBlockSize = 16;
	static constexpr uint32_t kCoarseGroupFine = 16; // 16 * 16 = 256 frames per coarse AABB!
	static constexpr uint32_t kCoarseBlockSize = kFineBlockSize * kCoarseGroupFine;

private:
	struct alignas( 16 ) FeatureBox {
		alignas( 16 ) float lo[MotionFeature::kPaddedDims]{};
		alignas( 16 ) float hi[MotionFeature::kPaddedDims]{};
	};

	std::vector<MotionFeature> rawFeatures;
	std::vector<MotionFeature> normFeatures;
	std::vector<MotionFrameMeta> metadata;
	std::vector<FeatureBox> fineBoxes;
	std::vector<FeatureBox> coarseBoxes;

	alignas( 16 ) float mean[MotionFeature::kPaddedDims]{};
	alignas( 16 ) float scale[MotionFeature::kPaddedDims]{}; // sqrt(weight) / stdDev
	bool built = false;
	bool rawFeaturesReleased = false;

	void ensureRawFeatures() {
		if ( !rawFeaturesReleased )
			return;
		const size_t n = normFeatures.size();
		rawFeatures.resize( n );
		for ( size_t i = 0; i < n; ++i ) {
			for ( uint32_t d = 0; d < MotionFeature::kActiveDims; ++d ) {
				const float invS = ( scale[d] > 1.e-12f ) ? ( 1.f / scale[d] ) : 0.f;
				rawFeatures[i].v[d] = normFeatures[i].v[d] * invS + mean[d];
			}
			for ( uint32_t d = MotionFeature::kActiveDims; d < MotionFeature::kPaddedDims; ++d )
				rawFeatures[i].v[d] = 0.f;
		}
		rawFeaturesReleased = false;
	}

	static float distSq32( const float* a, const float* b ) noexcept {
#if defined( __ARM_NEON ) || defined( __aarch64__ )
		float32x4_t acc0 = vdupq_n_f32( 0.f );
		float32x4_t acc1 = vdupq_n_f32( 0.f );
		for ( uint32_t d = 0; d < 32; d += 8 ) {
			const float32x4_t d0 = vsubq_f32( vld1q_f32( a + d ), vld1q_f32( b + d ) );
			const float32x4_t d1 = vsubq_f32( vld1q_f32( a + d + 4 ), vld1q_f32( b + d + 4 ) );
			acc0 = vfmaq_f32( acc0, d0, d0 );
			acc1 = vfmaq_f32( acc1, d1, d1 );
		}
		return vaddvq_f32( vaddq_f32( acc0, acc1 ) );
#else
		float s = 0.f;
		for ( uint32_t d = 0; d < MotionFeature::kActiveDims; ++d ) {
			const float diff = a[d] - b[d];
			s += diff * diff;
		}
		return s;
#endif
	}

	// Exact lower bound on L2^2 distance from query q to 32-D AABB [lo, hi].
	// Uses early-out after first 16 trajectory+foot dimensions (~4 NEON ops)!
	static float boxLowerBoundSq32( const float* q, const FeatureBox& box, float rejectThreshold ) noexcept {
#if defined( __ARM_NEON ) || defined( __aarch64__ )
		float32x4_t acc0 = vdupq_n_f32( 0.f );
		float32x4_t acc1 = vdupq_n_f32( 0.f );
		for ( uint32_t d = 0; d < 16; d += 8 ) {
			const float32x4_t q0 = vld1q_f32( q + d );
			const float32x4_t c0 =
				vminq_f32( vmaxq_f32( q0, vld1q_f32( box.lo + d ) ), vld1q_f32( box.hi + d ) );
			const float32x4_t diff0 = vsubq_f32( q0, c0 );
			acc0 = vfmaq_f32( acc0, diff0, diff0 );

			const float32x4_t q1 = vld1q_f32( q + d + 4 );
			const float32x4_t c1 =
				vminq_f32( vmaxq_f32( q1, vld1q_f32( box.lo + d + 4 ) ), vld1q_f32( box.hi + d + 4 ) );
			const float32x4_t diff1 = vsubq_f32( q1, c1 );
			acc1 = vfmaq_f32( acc1, diff1, diff1 );
		}
		const float halfSum = vaddvq_f32( vaddq_f32( acc0, acc1 ) );
		if ( halfSum > rejectThreshold )
			return halfSum;

		for ( uint32_t d = 16; d < 32; d += 8 ) {
			const float32x4_t q0 = vld1q_f32( q + d );
			const float32x4_t c0 =
				vminq_f32( vmaxq_f32( q0, vld1q_f32( box.lo + d ) ), vld1q_f32( box.hi + d ) );
			const float32x4_t diff0 = vsubq_f32( q0, c0 );
			acc0 = vfmaq_f32( acc0, diff0, diff0 );

			const float32x4_t q1 = vld1q_f32( q + d + 4 );
			const float32x4_t c1 =
				vminq_f32( vmaxq_f32( q1, vld1q_f32( box.lo + d + 4 ) ), vld1q_f32( box.hi + d + 4 ) );
			const float32x4_t diff1 = vsubq_f32( q1, c1 );
			acc1 = vfmaq_f32( acc1, diff1, diff1 );
		}
		return vaddvq_f32( vaddq_f32( acc0, acc1 ) );
#else
		float s = 0.f;
		for ( uint32_t d = 0; d < MotionFeature::kActiveDims; ++d ) {
			const float c = std::clamp( q[d], box.lo[d], box.hi[d] );
			const float diff = q[d] - c;
			s += diff * diff;
			if ( s > rejectThreshold )
				return s;
		}
		return s;
#endif
	}

	void normalizeQuery( const MotionFeature& raw, MotionFeature& out ) const noexcept {
		for ( uint32_t d = 0; d < MotionFeature::kActiveDims; ++d )
			out.v[d] = ( raw.v[d] - mean[d] ) * scale[d];
		for ( uint32_t d = MotionFeature::kActiveDims; d < MotionFeature::kPaddedDims; ++d )
			out.v[d] = 0.f;
	}

public:
	void clear() {
		rawFeatures.clear();
		normFeatures.clear();
		metadata.clear();
		fineBoxes.clear();
		coarseBoxes.clear();
		built = false;
		rawFeaturesReleased = false;
	}

	void reserve( size_t frameCapacity ) {
		rawFeatures.reserve( frameCapacity );
		metadata.reserve( frameCapacity );
	}

	void addFrame( const MotionFeature& feature, MotionFrameMeta meta ) {
		ensureRawFeatures();
		rawFeatures.push_back( feature );
		metadata.push_back( meta );
		built = false;
	}

	size_t frameCount() const noexcept { return metadata.size(); }
	bool isBuilt() const noexcept { return built; }

	float frameCostSq( const MotionFeature& rawQuery, uint32_t frameIdx ) const noexcept {
		if ( !built || frameIdx >= normFeatures.size() )
			return std::numeric_limits<float>::infinity();
		MotionFeature q{};
		normalizeQuery( rawQuery, q );
		return distSq32( q.v, normFeatures[frameIdx].v );
	}

	MotionFrameMeta frameMeta( uint32_t frameIdx ) const noexcept {
		return ( frameIdx < metadata.size() ) ? metadata[frameIdx] : MotionFrameMeta{};
	}

	// Compute Z-score normalization, apply weights, and construct 2-level AABB hierarchy!
	fx::Result<fx::Unit, AnimError> buildIndex( const MotionFeatureWeights& weights = {} ) {
		ensureRawFeatures();
		const size_t n = rawFeatures.size();
		if ( n == 0 )
			return fx::Result<fx::Unit, AnimError>::failure( AnimError::EmptyDatabase );

		// 1. Mean & std-dev in double precision for exact conditioning across 100k+ frames.
		std::array<double, MotionFeature::kPaddedDims> sum{};
		for ( const auto& f : rawFeatures ) {
			for ( uint32_t d = 0; d < MotionFeature::kActiveDims; ++d )
				sum[d] += double( f.v[d] );
		}
		for ( uint32_t d = 0; d < MotionFeature::kActiveDims; ++d )
			mean[d] = float( sum[d] / double( n ) );
		for ( uint32_t d = MotionFeature::kActiveDims; d < MotionFeature::kPaddedDims; ++d )
			mean[d] = 0.f;

		std::array<double, MotionFeature::kPaddedDims> var{};
		for ( const auto& f : rawFeatures ) {
			for ( uint32_t d = 0; d < MotionFeature::kActiveDims; ++d ) {
				const double diff = double( f.v[d] ) - double( mean[d] );
				var[d] += diff * diff;
			}
		}

		const auto perDimW = weights.toPerDimWeights();
		for ( uint32_t d = 0; d < MotionFeature::kActiveDims; ++d ) {
			const float stdDev = std::max( 1.e-3f, float( std::sqrt( var[d] / double( n ) ) ) );
			scale[d] = std::sqrt( std::max( 0.f, perDimW[d] ) ) / stdDev;
		}
		for ( uint32_t d = MotionFeature::kActiveDims; d < MotionFeature::kPaddedDims; ++d )
			scale[d] = 0.f;

		// 2. Store pre-normalized weighted feature vectors.
		normFeatures.resize( n );
		for ( size_t i = 0; i < n; ++i )
			normalizeQuery( rawFeatures[i], normFeatures[i] );

		// 3. Build Level-1 fine AABBs (16 frames/block).
		const size_t numFine = ( n + kFineBlockSize - 1 ) / kFineBlockSize;
		fineBoxes.resize( numFine );
		for ( size_t b = 0; b < numFine; ++b ) {
			const size_t start = b * kFineBlockSize;
			const size_t end = std::min( n, start + kFineBlockSize );
			FeatureBox& box = fineBoxes[b];
			for ( uint32_t d = 0; d < MotionFeature::kPaddedDims; ++d ) {
				box.lo[d] = normFeatures[start].v[d];
				box.hi[d] = normFeatures[start].v[d];
			}
			for ( size_t i = start + 1; i < end; ++i ) {
				for ( uint32_t d = 0; d < MotionFeature::kActiveDims; ++d ) {
					box.lo[d] = std::min( box.lo[d], normFeatures[i].v[d] );
					box.hi[d] = std::max( box.hi[d], normFeatures[i].v[d] );
				}
			}
		}

		// 4. Build Level-2 coarse AABBs (16 fine blocks = 256 frames/super-block).
		const size_t numCoarse = ( numFine + kCoarseGroupFine - 1 ) / kCoarseGroupFine;
		coarseBoxes.resize( numCoarse );
		for ( size_t c = 0; c < numCoarse; ++c ) {
			const size_t fbStart = c * kCoarseGroupFine;
			const size_t fbEnd = std::min( numFine, fbStart + kCoarseGroupFine );
			FeatureBox& cBox = coarseBoxes[c];
			cBox = fineBoxes[fbStart];
			for ( size_t fb = fbStart + 1; fb < fbEnd; ++fb ) {
				for ( uint32_t d = 0; d < MotionFeature::kActiveDims; ++d ) {
					cBox.lo[d] = std::min( cBox.lo[d], fineBoxes[fb].lo[d] );
					cBox.hi[d] = std::max( cBox.hi[d], fineBoxes[fb].hi[d] );
				}
			}
		}

		// Release duplicate raw feature slab once normalized features are built
		// (cuts MotionDatabase RAM nearly in half; reconstructed lazily if ever rebuilt!).
		bool canReleaseRaw = true;
		for ( uint32_t d = 0; d < MotionFeature::kActiveDims; ++d ) {
			if ( scale[d] <= 1.e-12f ) {
				canReleaseRaw = false;
				break;
			}
		}
		if ( canReleaseRaw ) {
			std::vector<MotionFeature>{}.swap( rawFeatures );
			rawFeaturesReleased = true;
		}

		built = true;
		return fx::Result<fx::Unit, AnimError>::success( fx::Unit{} );
	}

	// Exact brute-force NEON linear scan (reference oracle for parity verification).
	MotionMatchResult searchBruteForce( const MotionFeature& rawQuery ) const noexcept {
		MotionMatchResult res{};
		if ( !built || normFeatures.empty() )
			return res;
		MotionFeature q{};
		normalizeQuery( rawQuery, q );
		float best = std::numeric_limits<float>::infinity();
		uint32_t bestIdx = 0;
		const uint32_t n = uint32_t( normFeatures.size() );
		for ( uint32_t i = 0; i < n; ++i ) {
			const float d2 = distSq32( q.v, normFeatures[i].v );
			if ( d2 < best ) {
				best = d2;
				bestIdx = i;
			}
		}
		res.frameIndex = bestIdx;
		res.meta = metadata[bestIdx];
		res.costSq = best;
		res.framesEvaluated = n;
		return res;
	}

	// 2-Level AABB-accelerated NEON Motion Matching search (ZERO heap allocations,
	// mathematically exact lower-bound pruning -> 100% parity with brute-force!).
	MotionMatchResult searchAccelerated( const MotionFeature& rawQuery,
										 uint32_t temporalHintFrame = UINT32_MAX ) const noexcept {
		MotionMatchResult res{};
		if ( !built || normFeatures.empty() )
			return res;

		MotionFeature q{};
		normalizeQuery( rawQuery, q );

		const uint32_t n = uint32_t( normFeatures.size() );
		const uint32_t numFine = uint32_t( fineBoxes.size() );
		const uint32_t numCoarse = uint32_t( coarseBoxes.size() );

		float best = std::numeric_limits<float>::infinity();
		uint32_t bestIdx = 0;

		// Seed upper bound with temporally coherent continuation frame if supplied!
		if ( temporalHintFrame < n ) {
			best = distSq32( q.v, normFeatures[temporalHintFrame].v );
			bestIdx = temporalHintFrame;
			++res.framesEvaluated;
		}

		for ( uint32_t c = 0; c < numCoarse; ++c ) {
			const float reject = best * ( 1.f + 1.e-5f ) + 1.e-6f;
			if ( boxLowerBoundSq32( q.v, coarseBoxes[c], reject ) > reject ) {
				++res.coarseBlocksPruned;
				continue;
			}
			const uint32_t fbStart = c * kCoarseGroupFine;
			const uint32_t fbEnd = std::min( numFine, fbStart + kCoarseGroupFine );
			for ( uint32_t fb = fbStart; fb < fbEnd; ++fb ) {
				const float fineReject = best * ( 1.f + 1.e-5f ) + 1.e-6f;
				if ( boxLowerBoundSq32( q.v, fineBoxes[fb], fineReject ) > fineReject ) {
					++res.fineBlocksPruned;
					continue;
				}
				const uint32_t fStart = fb * kFineBlockSize;
				const uint32_t fEnd = std::min( n, fStart + kFineBlockSize );
				for ( uint32_t i = fStart; i < fEnd; ++i ) {
					const float d2 = distSq32( q.v, normFeatures[i].v );
					++res.framesEvaluated;
					if ( d2 < best || ( d2 == best && i < bestIdx ) ) {
						best = d2;
						bestIdx = i;
					}
				}
			}
		}

		res.frameIndex = bestIdx;
		res.meta = metadata[bestIdx];
		res.costSq = best;
		return res;
	}
};

// High-level stateful MotionMatcher with hysteresis & automatic Inertialization trigger.
class MotionMatcher {
	const MotionDatabase* db = nullptr;
	uint32_t currentFrame = 0;
	float timeSinceSwitchSec = 10.f;
	float minSwitchIntervalSec = 0.08f;
	float switchCostBenefitRatio = 0.88f; // New frame must beat continuation by >= 12%

public:
	void bindDatabase( const MotionDatabase* database ) noexcept {
		db = database;
		currentFrame = 0;
		timeSinceSwitchSec = 10.f;
	}

	void setHysteresis( float minIntervalSec, float benefitRatio ) noexcept {
		minSwitchIntervalSec = std::max( 0.f, minIntervalSec );
		switchCostBenefitRatio = std::clamp( benefitRatio, 0.1f, 1.0f );
	}

	uint32_t activeFrame() const noexcept { return currentFrame; }

	// Zero-allocation match query returning {matchResult, didSwitch}.
	std::pair<MotionMatchResult, bool> update( const MotionFeature& query, float dtSec,
											   bool forceSearch = false ) noexcept {
		MotionMatchResult empty{};
		if ( !db || !db->isBuilt() || db->frameCount() == 0 )
			return { empty, false };

		timeSinceSwitchSec += std::max( 0.f, dtSec );
		const uint32_t nextCont =
			( currentFrame + 1u < uint32_t( db->frameCount() ) ) ? ( currentFrame + 1u ) : 0u;

		if ( !forceSearch && timeSinceSwitchSec < minSwitchIntervalSec ) {
			currentFrame = nextCont;
			MotionMatchResult cont{};
			cont.frameIndex = currentFrame;
			cont.meta = db->frameMeta( currentFrame );
			cont.costSq = db->frameCostSq( query, currentFrame );
			return { cont, false };
		}

		const float contCost = db->frameCostSq( query, nextCont );
		const MotionMatchResult best = db->searchAccelerated( query, nextCont );
		const uint32_t frameGap =
			( best.frameIndex > nextCont ) ? ( best.frameIndex - nextCont ) : ( nextCont - best.frameIndex );

		if ( forceSearch || ( frameGap > 2u && best.costSq < contCost * switchCostBenefitRatio ) ) {
			currentFrame = best.frameIndex;
			timeSinceSwitchSec = 0.f;
			return { best, true };
		}

		currentFrame = nextCont;
		MotionMatchResult stayed{};
		stayed.frameIndex = currentFrame;
		stayed.meta = db->frameMeta( currentFrame );
		stayed.costSq = contCost;
		stayed.coarseBlocksPruned = best.coarseBlocksPruned;
		stayed.fineBlocksPruned = best.fineBlocksPruned;
		stayed.framesEvaluated = best.framesEvaluated;
		return { stayed, false };
	}
};

struct AnimationRuntimeConfig {
	MotionFeatureWeights motionWeights{};
	float minSwitchIntervalSec = 0.08f;
	float switchCostBenefitRatio = 0.88f;
	float defaultInertializeDurationSec = 0.18f;
	float defaultClipSampleRateHz = 60.0f;

	[[nodiscard]] static engine::core::ConfigResult<AnimationRuntimeConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		AnimationRuntimeConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		r.requireObject( "motion_weights", [&]( engine::core::ConfigReader& w ) {
			cfg.motionWeights.trajectoryPos = w.requireFloat( "trajectory_pos", 0.f, 100.f );
			cfg.motionWeights.trajectoryFacing = w.requireFloat( "trajectory_facing", 0.f, 100.f );
			cfg.motionWeights.footPos = w.requireFloat( "foot_pos", 0.f, 100.f );
			cfg.motionWeights.footVel = w.requireFloat( "foot_vel", 0.f, 100.f );
			cfg.motionWeights.hipVel = w.requireFloat( "hip_vel", 0.f, 100.f );
		} );
		cfg.minSwitchIntervalSec = r.requireFloat( "min_switch_interval_sec", 0.f, 5.f );
		cfg.switchCostBenefitRatio = r.requireFloat( "switch_cost_benefit_ratio", 0.1f, 1.f );
		cfg.defaultInertializeDurationSec = r.requireFloat( "default_inertialize_duration_sec", 0.01f, 2.f );
		cfg.defaultClipSampleRateHz = r.requireFloat( "default_clip_sample_rate_hz", 10.f, 240.f );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<AnimationRuntimeConfig>( std::move( status ).error() );
		return engine::core::configOk<AnimationRuntimeConfig>( cfg );
	}
};

} // namespace engine::animation
