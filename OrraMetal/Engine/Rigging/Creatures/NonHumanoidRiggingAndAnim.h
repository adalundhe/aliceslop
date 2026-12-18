#pragma once
#ifndef ORRA_ENGINE_RIGGING_CREATURES_NON_HUMANOID_RIGGING_AND_ANIM_H_INCLUDED
#define ORRA_ENGINE_RIGGING_CREATURES_NON_HUMANOID_RIGGING_AND_ANIM_H_INCLUDED

// Shared C++20 / Metal 3.1 POD ABI for non-humanoid creature rigging,
// stylized animation modifiers, compact FP16 VAT crowd sampling, and secondary dynamics.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_CREATURE_CONST static constant constexpr
#define ORRA_CREATURE_INIT( x )
#define ORRA_CREATURE_INLINE inline
#define ORRA_CREATURE_NOEXCEPT
#define ORRA_CREATURE_NODISCARD
#else
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_CREATURE_CONST inline constexpr
#define ORRA_CREATURE_INIT( x ) = x
#define ORRA_CREATURE_INLINE inline
#define ORRA_CREATURE_NOEXCEPT noexcept
#define ORRA_CREATURE_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace rigging {
namespace creatures {

ORRA_CREATURE_CONST float kCreaturePi = 3.14159265358979323846f;
ORRA_CREATURE_CONST float kCreatureTwoPi = 6.28318530717958647692f;
ORRA_CREATURE_CONST float kCreatureHalfPi = 1.57079632679489661923f;
ORRA_CREATURE_CONST float kCreatureEps = 1.0e-6f;
ORRA_CREATURE_CONST float kCreatureStandardGravityMps2 = 9.80665f;

// Fixed-capacity ABI limits for zero-allocation stack/GPU buffers.
ORRA_CREATURE_CONST uint32_t kQuadrupedLegCount = 4u;
ORRA_CREATURE_CONST uint32_t kQuadrupedMaxSpineSegments = 16u;
ORRA_CREATURE_CONST uint32_t kMaxArthropodLegs = 16u;
ORRA_CREATURE_CONST uint32_t kMaxSerpentineSegments = 64u;
ORRA_CREATURE_CONST uint32_t kMaxWingPrimaryFeathers = 24u;
ORRA_CREATURE_CONST uint32_t kMaxTentacleSegments = 64u;
ORRA_CREATURE_CONST uint32_t kMaxCentaurTorsoSegments = 12u;
ORRA_CREATURE_CONST uint32_t kMaxSecondaryChainNodes = 64u;
ORRA_CREATURE_CONST uint32_t kMaxSecondaryColliders = 32u;

enum QuadrupedGaitId : uint32_t {
	kQuadGaitWalk = 0u,
	kQuadGaitTrot = 1u,
	kQuadGaitCanter = 2u,
	kQuadGaitTransverseGallop = 3u,
};

enum QuadrupedLegIndex : uint32_t {
	kQuadLegFrontLeft = 0u,
	kQuadLegFrontRight = 1u,
	kQuadLegHindLeft = 2u,
	kQuadLegHindRight = 3u,
};

enum ArthropodGaitMode : uint32_t {
	kArthropodGaitAlternatingTripod = 0u,
	kArthropodGaitMetachronalWave = 1u,
};

enum SecondaryColliderKind : uint32_t {
	kSecondaryColliderSphere = 0u,
	kSecondaryColliderCapsule = 1u,
};

enum SteppedCurveMode : uint32_t {
	kSteppedCurveHold = 0u,
	kSteppedCurveAnticipationHold = 1u,
};

enum VatClipFlags : uint32_t {
	kVatClipFlagNone = 0u,
	kVatClipFlagLooping = 1u << 0u,
	kVatClipFlagNormalizedBounds = 1u << 1u,
};

enum VatInstanceFlags : uint32_t {
	kVatInstanceFlagNone = 0u,
	kVatInstanceFlagActive = 1u << 0u,
	kVatInstanceFlagLooping = 1u << 1u,
};

// Compact 16-byte FP16 position + unit normal VAT texel (identical layout in C++20 and Metal 3.1).
struct VatTexelFp16 {
	uint16_t posX ORRA_CREATURE_INIT( 0u );
	uint16_t posY ORRA_CREATURE_INIT( 0u );
	uint16_t posZ ORRA_CREATURE_INIT( 0u );
	uint16_t metaBits ORRA_CREATURE_INIT( 0u );
	uint16_t normX ORRA_CREATURE_INIT( 0u );
	uint16_t normY ORRA_CREATURE_INIT( 0u );
	uint16_t normZ ORRA_CREATURE_INIT( 0u );
	uint16_t pad0 ORRA_CREATURE_INIT( 0u );
};

// Per-clip VAT metadata header (64 bytes).
struct VatClipHeaderGpu {
	float boundsMinX ORRA_CREATURE_INIT( 0.0f );
	float boundsMinY ORRA_CREATURE_INIT( 0.0f );
	float boundsMinZ ORRA_CREATURE_INIT( 0.0f );
	float durationSec ORRA_CREATURE_INIT( 1.0f );
	float boundsExtentX ORRA_CREATURE_INIT( 1.0f );
	float boundsExtentY ORRA_CREATURE_INIT( 1.0f );
	float boundsExtentZ ORRA_CREATURE_INIT( 1.0f );
	float frameRateHz ORRA_CREATURE_INIT( 30.0f );
	uint32_t vertexCount ORRA_CREATURE_INIT( 0u );
	uint32_t frameCount ORRA_CREATURE_INIT( 0u );
	uint32_t texelOffset ORRA_CREATURE_INIT( 0u );
	uint32_t flags ORRA_CREATURE_INIT( kVatClipFlagLooping | kVatClipFlagNormalizedBounds );
	uint32_t clipId ORRA_CREATURE_INIT( 0u );
	uint32_t pad0 ORRA_CREATURE_INIT( 0u );
	uint32_t pad1 ORRA_CREATURE_INIT( 0u );
	uint32_t pad2 ORRA_CREATURE_INIT( 0u );
};

// Compact per-instance crowd entry for 10,000+ skinning-free VAT creatures (48 bytes).
struct VatCrowdInstanceGpu {
	float worldPosX ORRA_CREATURE_INIT( 0.0f );
	float worldPosY ORRA_CREATURE_INIT( 0.0f );
	float worldPosZ ORRA_CREATURE_INIT( 0.0f );
	float uniformScale ORRA_CREATURE_INIT( 1.0f );
	float rotQuatX ORRA_CREATURE_INIT( 0.0f );
	float rotQuatY ORRA_CREATURE_INIT( 0.0f );
	float rotQuatZ ORRA_CREATURE_INIT( 0.0f );
	float rotQuatW ORRA_CREATURE_INIT( 1.0f );
	float animTimeSec ORRA_CREATURE_INIT( 0.0f );
	float playbackRate ORRA_CREATURE_INIT( 1.0f );
	uint32_t clipIndex ORRA_CREATURE_INIT( 0u );
	uint32_t flags ORRA_CREATURE_INIT( kVatInstanceFlagActive | kVatInstanceFlagLooping );
};

// Decoded VAT vertex output (32 bytes).
struct VatSampledVertex {
	float posX ORRA_CREATURE_INIT( 0.0f );
	float posY ORRA_CREATURE_INIT( 0.0f );
	float posZ ORRA_CREATURE_INIT( 0.0f );
	float valid ORRA_CREATURE_INIT( 0.0f );
	float normX ORRA_CREATURE_INIT( 0.0f );
	float normY ORRA_CREATURE_INIT( 0.0f );
	float normZ ORRA_CREATURE_INIT( 1.0f );
	float frameFrac ORRA_CREATURE_INIT( 0.0f );
};

// Sphere or capsule self-collider for secondary spring-damper chains (32 bytes).
struct SecondaryColliderGpu {
	float ax ORRA_CREATURE_INIT( 0.0f );
	float ay ORRA_CREATURE_INIT( 0.0f );
	float az ORRA_CREATURE_INIT( 0.0f );
	float radius ORRA_CREATURE_INIT( 0.0f );
	float bx ORRA_CREATURE_INIT( 0.0f );
	float by ORRA_CREATURE_INIT( 0.0f );
	float bz ORRA_CREATURE_INIT( 0.0f );
	uint32_t kind ORRA_CREATURE_INIT( kSecondaryColliderSphere );
};

#ifndef __METAL_VERSION__
static_assert( sizeof( VatTexelFp16 ) == 16u, "VatTexelFp16 must be 16 bytes" );
static_assert( sizeof( VatClipHeaderGpu ) == 64u, "VatClipHeaderGpu must be 64 bytes" );
static_assert( sizeof( VatCrowdInstanceGpu ) == 48u, "VatCrowdInstanceGpu must be 48 bytes" );
static_assert( sizeof( VatSampledVertex ) == 32u, "VatSampledVertex must be 32 bytes" );
static_assert( sizeof( SecondaryColliderGpu ) == 32u, "SecondaryColliderGpu must be 32 bytes" );
static_assert( std::is_trivially_copyable_v<VatTexelFp16> );
static_assert( std::is_trivially_copyable_v<VatClipHeaderGpu> );
static_assert( std::is_trivially_copyable_v<VatCrowdInstanceGpu> );
static_assert( std::is_trivially_copyable_v<VatSampledVertex> );
static_assert( std::is_trivially_copyable_v<SecondaryColliderGpu> );
#endif

// IEEE-754 binary16 round-to-nearest-even encoder with overflow/NaN clamping to finite half range.
ORRA_CREATURE_NODISCARD ORRA_CREATURE_INLINE uint16_t floatToHalfBits( float value ) ORRA_CREATURE_NOEXCEPT {
#ifdef __METAL_VERSION__
	if ( !isfinite( value ) ) {
		return 0u;
	}
	const float clamped = clamp( value, -65504.0f, 65504.0f );
	return as_type<uint16_t>( half( clamped ) );
#else
	if ( !std::isfinite( value ) ) {
		return 0u;
	}
	if ( value > 65504.0f ) {
		value = 65504.0f;
	} else if ( value < -65504.0f ) {
		value = -65504.0f;
	}
	const uint32_t bits = std::bit_cast<uint32_t>( value );
	const uint32_t sign = ( bits >> 16u ) & 0x8000u;
	const uint32_t absBits = bits & 0x7fffffffu;
	const int32_t exp = static_cast<int32_t>( ( absBits >> 23u ) & 0xffu ) - 127;
	const uint32_t mant = absBits & 0x007fffffu;

	if ( exp > 15 ) {
		return static_cast<uint16_t>( sign | 0x7bffu );
	}
	if ( exp >= -14 ) {
		const uint32_t hExp = static_cast<uint32_t>( exp + 15 ) << 10u;
		uint32_t hMant = mant >> 13u;
		const uint32_t roundBits = mant & 0x1fffu;
		if ( roundBits > 0x1000u || ( roundBits == 0x1000u && ( hMant & 1u ) != 0u ) ) {
			++hMant;
			if ( hMant == 0x0400u ) {
				hMant = 0u;
				const uint32_t bumped = hExp + ( 1u << 10u );
				if ( bumped >= 0x7c00u ) {
					return static_cast<uint16_t>( sign | 0x7bffu );
				}
				return static_cast<uint16_t>( sign | bumped );
			}
		}
		return static_cast<uint16_t>( sign | hExp | hMant );
	}
	if ( exp < -25 ) {
		return static_cast<uint16_t>( sign );
	}
	const uint32_t fullMant = 0x00800000u | mant;
	const uint32_t shift = static_cast<uint32_t>( -14 - exp ) + 13u;
	uint32_t hMant = fullMant >> shift;
	const uint32_t remMask = ( 1u << shift ) - 1u;
	const uint32_t halfway = 1u << ( shift - 1u );
	const uint32_t rem = fullMant & remMask;
	if ( rem > halfway || ( rem == halfway && ( hMant & 1u ) != 0u ) ) {
		++hMant;
	}
	return static_cast<uint16_t>( sign | hMant );
#endif
}

// IEEE-754 binary16 decoder returning strictly finite float32.
ORRA_CREATURE_NODISCARD ORRA_CREATURE_INLINE float halfBitsToFloat( uint16_t bits ) ORRA_CREATURE_NOEXCEPT {
#ifdef __METAL_VERSION__
	const float v = float( as_type<half>( bits ) );
	return isfinite( v ) ? v : 0.0f;
#else
	const uint32_t sign = static_cast<uint32_t>( bits & 0x8000u ) << 16u;
	const uint32_t exp = static_cast<uint32_t>( ( bits >> 10u ) & 0x1fu );
	const uint32_t mant = static_cast<uint32_t>( bits & 0x03ffu );
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			return std::bit_cast<float>( sign );
		}
		uint32_t m = mant;
		int32_t e = -14;
		while ( ( m & 0x0400u ) == 0u ) {
			m <<= 1u;
			--e;
		}
		m &= 0x03ffu;
		const uint32_t fBits = sign | ( static_cast<uint32_t>( e + 127 ) << 23u ) | ( m << 13u );
		return std::bit_cast<float>( fBits );
	}
	if ( exp == 31u ) {
		return 0.0f;
	}
	const uint32_t fBits = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	return std::bit_cast<float>( fBits );
#endif
}

ORRA_CREATURE_NODISCARD ORRA_CREATURE_INLINE VatTexelFp16
packVatTexelFp16( float normPosX, float normPosY, float normPosZ, float normalX, float normalY, float normalZ,
				  uint16_t metaBits ) ORRA_CREATURE_NOEXCEPT {
	VatTexelFp16 t;
	t.posX = floatToHalfBits( normPosX );
	t.posY = floatToHalfBits( normPosY );
	t.posZ = floatToHalfBits( normPosZ );
	t.metaBits = metaBits;
	t.normX = floatToHalfBits( normalX );
	t.normY = floatToHalfBits( normalY );
	t.normZ = floatToHalfBits( normalZ );
	t.pad0 = 0u;
	return t;
}

#ifdef __METAL_VERSION__
ORRA_CREATURE_NODISCARD ORRA_CREATURE_INLINE VatSampledVertex
sampleVatClipAtTime( VatClipHeaderGpu header, const device VatTexelFp16* texels, uint32_t texelCount,
					 uint32_t vertexIndex, float timeSec, bool looping ) ORRA_CREATURE_NOEXCEPT
#else
ORRA_CREATURE_NODISCARD ORRA_CREATURE_INLINE VatSampledVertex
sampleVatClipAtTime( const VatClipHeaderGpu& header, const VatTexelFp16* texels, uint32_t texelCount,
					 uint32_t vertexIndex, float timeSec, bool looping ) ORRA_CREATURE_NOEXCEPT
#endif
{
	VatSampledVertex out;
	out.posX = 0.0f;
	out.posY = 0.0f;
	out.posZ = 0.0f;
	out.valid = 0.0f;
	out.normX = 0.0f;
	out.normY = 0.0f;
	out.normZ = 1.0f;
	out.frameFrac = 0.0f;

	if ( texels == nullptr || header.vertexCount == 0u || header.frameCount == 0u ||
		 vertexIndex >= header.vertexCount ) {
		return out;
	}
#ifdef __METAL_VERSION__
	const float safeTime = isfinite( timeSec ) ? timeSec : 0.0f;
	const float safeFps =
		( isfinite( header.frameRateHz ) && header.frameRateHz > kCreatureEps ) ? header.frameRateHz : 30.0f;
#else
	const float safeTime = std::isfinite( timeSec ) ? timeSec : 0.0f;
	const float safeFps = ( std::isfinite( header.frameRateHz ) && header.frameRateHz > kCreatureEps )
							  ? header.frameRateHz
							  : 30.0f;
#endif

	const float frameCountF = static_cast<float>( header.frameCount );
	float framePos = safeTime * safeFps;
	uint32_t f0 = 0u;
	uint32_t f1 = 0u;
	float frac = 0.0f;

	if ( header.frameCount == 1u ) {
		f0 = 0u;
		f1 = 0u;
		frac = 0.0f;
	} else if ( looping ) {
#ifdef __METAL_VERSION__
		float wrapped = fmod( framePos, frameCountF );
#else
		float wrapped = std::fmod( framePos, frameCountF );
#endif
		if ( wrapped < 0.0f ) {
			wrapped += frameCountF;
		}
		f0 = static_cast<uint32_t>( wrapped );
		if ( f0 >= header.frameCount ) {
			f0 = 0u;
		}
		f1 = ( f0 + 1u ) % header.frameCount;
		frac = wrapped - static_cast<float>( f0 );
		if ( frac < 0.0f ) {
			frac = 0.0f;
		} else if ( frac > 1.0f ) {
			frac = 1.0f;
		}
	} else {
		const float maxFrame = frameCountF - 1.0f;
		if ( framePos <= 0.0f ) {
			f0 = 0u;
			f1 = 0u;
			frac = 0.0f;
		} else if ( framePos >= maxFrame ) {
			f0 = header.frameCount - 1u;
			f1 = f0;
			frac = 0.0f;
		} else {
			f0 = static_cast<uint32_t>( framePos );
			f1 = f0 + 1u;
			if ( f1 >= header.frameCount ) {
				f1 = header.frameCount - 1u;
			}
			frac = framePos - static_cast<float>( f0 );
		}
	}

	const uint64_t idx0 = static_cast<uint64_t>( header.texelOffset ) +
						  static_cast<uint64_t>( f0 ) * static_cast<uint64_t>( header.vertexCount ) +
						  static_cast<uint64_t>( vertexIndex );
	const uint64_t idx1 = static_cast<uint64_t>( header.texelOffset ) +
						  static_cast<uint64_t>( f1 ) * static_cast<uint64_t>( header.vertexCount ) +
						  static_cast<uint64_t>( vertexIndex );
	if ( idx0 >= static_cast<uint64_t>( texelCount ) || idx1 >= static_cast<uint64_t>( texelCount ) ) {
		return out;
	}

	const VatTexelFp16 t0 = texels[static_cast<uint32_t>( idx0 )];
	const VatTexelFp16 t1 = texels[static_cast<uint32_t>( idx1 )];
	const float invFrac = 1.0f - frac;

	const float uX = halfBitsToFloat( t0.posX ) * invFrac + halfBitsToFloat( t1.posX ) * frac;
	const float uY = halfBitsToFloat( t0.posY ) * invFrac + halfBitsToFloat( t1.posY ) * frac;
	const float uZ = halfBitsToFloat( t0.posZ ) * invFrac + halfBitsToFloat( t1.posZ ) * frac;

	if ( ( header.flags & kVatClipFlagNormalizedBounds ) != 0u ) {
		out.posX = header.boundsMinX + uX * header.boundsExtentX;
		out.posY = header.boundsMinY + uY * header.boundsExtentY;
		out.posZ = header.boundsMinZ + uZ * header.boundsExtentZ;
	} else {
		out.posX = uX;
		out.posY = uY;
		out.posZ = uZ;
	}

	const float nX = halfBitsToFloat( t0.normX ) * invFrac + halfBitsToFloat( t1.normX ) * frac;
	const float nY = halfBitsToFloat( t0.normY ) * invFrac + halfBitsToFloat( t1.normY ) * frac;
	const float nZ = halfBitsToFloat( t0.normZ ) * invFrac + halfBitsToFloat( t1.normZ ) * frac;
	const float nLenSq = nX * nX + nY * nY + nZ * nZ;
	if ( nLenSq > 1.0e-12f ) {
#ifdef __METAL_VERSION__
		const float invLen = rsqrt( nLenSq );
#else
		const float invLen = 1.0f / std::sqrt( nLenSq );
#endif
		out.normX = nX * invLen;
		out.normY = nY * invLen;
		out.normZ = nZ * invLen;
	}

	out.valid = 1.0f;
	out.frameFrac = frac;
	return out;
}

} // namespace creatures
} // namespace rigging
} // namespace engine

#endif
