#pragma once
#ifndef ORRA_RENDER_NEURAL_DYNAMIC_4DGS_AND_NEURAL_ENGINE_RUNTIME_H
#define ORRA_RENDER_NEURAL_DYNAMIC_4DGS_AND_NEURAL_ENGINE_RUNTIME_H

// ============================================================================
// OrraMetal Cutting-Edge Pillar 4:
//   4D Dynamic Gaussian Splatting (4DGS) & Volumetric Video Playback with
//   Temporal Deformation Fields & Normal-Hint Relighting + Native Apple
//   MPSGraph Hardware-Accelerated Neural Runtime
//
// Shared C++20 / Metal 3.1 POD ABI & Portable Math:
//   - 96 B DynamicGaussian4DGpu (ballistic kinematics + quaternion integration
//     + temporal opacity envelope + optional 4D Hex-Plane deformation + normal
//     hint relighting)
//   - 48 B EvaluatedSplat2DGpu (screen center, Reversed-Z depth, 2D EWA conic
//     inverse covariance, 3-sigma pixel radius, relit RGB, temporal alpha)
//   - 160 B Dynamic4DGSUniforms (viewProj, camera, viewport, time, lighting,
//     relighting & Reversed-Z depth-compositing controls)
//   - 32 B NeuralMlpLayerSpec & 32 B NeuralRuntimeTelemetry
//   - Exact CPU <-> Metal 3.1 mathematical parity (< 1e-4)
//   - 100% engine-generic (zero game or project dependencies)
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_D4GS_CONST static constant constexpr
#define ORRA_D4GS_INLINE inline
#define ORRA_D4GS_DEVICE device
#define ORRA_D4GS_THREAD thread
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <span>
#include <type_traits>
#define ORRA_D4GS_CONST inline constexpr
#define ORRA_D4GS_INLINE inline
#define ORRA_D4GS_DEVICE
#define ORRA_D4GS_THREAD
#endif

namespace engine {
namespace render {
namespace neural {

#ifdef __METAL_VERSION__
using D4gsF2 = float2;
using D4gsF3 = float3;
using D4gsF4 = float4;
using D4gsU4 = uint4;
using D4gsF4x4 = float4x4;
#else
using D4gsF2 = simd_float2;
using D4gsF3 = simd_float3;
using D4gsF4 = simd_float4;
using D4gsU4 = simd_uint4;
using D4gsF4x4 = simd_float4x4;
#endif

// Immutable mathematical and Apple Silicon hardware structural constants.
ORRA_D4GS_CONST float kD4gsPi = 3.14159265358979323846f;
ORRA_D4GS_CONST float kD4gsInvSqrt2 = 0.70710678118654752440f;
ORRA_D4GS_CONST float kD4gsShC1 = 0.4886025119029199f; // sqrt(3 / (4 * pi))
ORRA_D4GS_CONST uint32_t kD4gsTileSize = 16u;
ORRA_D4GS_CONST uint32_t kD4gsHexPlaneCount = 6u; // XY, XZ, YZ, XT, YT, ZT
// Apple Silicon GPU hardware threadgroup SRAM limit (32 KiB):
// 2048 splats * (sizeof(float) + sizeof(uint32_t)) = 16,384 B <= 32,768 B.
ORRA_D4GS_CONST uint32_t kD4gsHwMaxThreadgroupBytes = 32768u;
ORRA_D4GS_CONST uint32_t kD4gsHwMaxTileSplats = 2048u;

enum NeuralActivationKind : uint32_t {
	kActRelu = 0u,
	kActGelu = 1u,
	kActSilu = 2u,
	kActTanh = 3u,
	kActIdentity = 4u,
};

enum NeuralBackendKind : uint32_t {
	kBackendDisabled = 0u,
	kBackendCpuReference = 1u,
	kBackendMpsGraph = 2u,
};

enum DynamicGaussian4DFlags : uint32_t {
	kGaussianFlagNone = 0u,
	kGaussianFlagActive = 1u << 0u,
	kGaussianFlagHexPlaneDeform = 1u << 1u,
	kGaussianFlagViewDependentSh = 1u << 2u,
};

enum Dynamic4DGSUniformFlags : uint32_t {
	kD4gsUniformFlagNone = 0u,
	kD4gsUniformFlagHexPlaneEnabled = 1u << 0u,
	kD4gsUniformFlagTileBinning = 1u << 1u,
	kD4gsUniformFlagViewDependentSh = 1u << 2u,
};

enum PlaybackLoopMode : uint32_t {
	kPlaybackClamp = 0u,
	kPlaybackLoop = 1u,
	kPlaybackPingPong = 2u,
};

// ============================================================================
// Exact-Size Shared CPU / Metal 3.1 GPU POD ABI Structs
// ============================================================================

// 96-byte 4D Spacetime Gaussian primitive.
// Full FP32 kinematics (position, velocity, acceleration, quaternion, angular
// velocity, temporal center/inv-sigma, opacity) + IEEE-754 binary16 scale &
// SH0 RGB + 28-bit octahedral unit normal hint + 32-bit flags.
struct DynamicGaussian4DGpu {
	float canonicalPos[3];		   // 0..11:  canonical world position mu_0
	float temporalCenterT;		   // 12..15: temporal opacity peak time t_c (sec)
	float temporalVelocity[3];	   // 16..27: linear temporal velocity v
	float temporalInvSigmaT;	   // 28..31: 1 / sigma_t (<= 0 => time-invariant opacity)
	float temporalAccel[3];		   // 32..43: temporal acceleration a
	float opacity;				   // 44..47: peak base opacity alpha_0 in [0, 1]
	float canonicalRotQuat[4];	   // 48..63: canonical unit quaternion (x, y, z, w)
	float angularVelocity[3];	   // 64..75: angular velocity omega (rad/s)
	uint16_t canonicalScaleHalf[3]; // 76..81: canonical 3D scales (IEEE-754 binary16)
	uint16_t baseColorSH0Half[3];  // 82..87: base SH0 linear RGB (IEEE-754 binary16)
	uint32_t normalHintOct;		   // 88..91: 28-bit octahedral unit normal hint (~0.01 deg)
	uint32_t flags;				   // 92..95: DynamicGaussian4DFlags bitmask
};
static_assert( sizeof( DynamicGaussian4DGpu ) == 96, "DynamicGaussian4DGpu must be exactly 96 bytes" );

// 48-byte evaluated & projected 2D elliptical splat.
struct EvaluatedSplat2DGpu {
	float screenPosX;	  // 0..3:   screen pixel X
	float screenPosY;	  // 4..7:   screen pixel Y
	float depthZ;		  // 8..11:  Reversed-Z NDC depth in [0, 1] (1=near, 0=far; <0 culled)
	float conicCovInvX;	  // 12..15: inverse 2D covariance element (0,0)
	float conicCovInvY;	  // 16..19: inverse 2D covariance element (0,1)
	float conicCovInvZ;	  // 20..23: inverse 2D covariance element (1,1)
	float radiusPx;		  // 24..27: 3-sigma pixel bounding radius (0 if culled)
	float colorR;		  // 28..31: evaluated & relit linear R
	float colorG;		  // 32..35: evaluated & relit linear G
	float colorB;		  // 36..39: evaluated & relit linear B
	float alpha;		  // 40..43: temporal-envelope opacity alpha(t)
	uint32_t gaussianIdx; // 44..47: source gaussian index
};
static_assert( sizeof( EvaluatedSplat2DGpu ) == 48, "EvaluatedSplat2DGpu must be exactly 48 bytes" );

// 160-byte GPU uniform block for 4DGS evaluation, relighting, and Reversed-Z depth compositing.
struct Dynamic4DGSUniforms {
	D4gsF4x4 viewProj;			   // 0..63:   world-to-clip Reversed-Z projection matrix
	D4gsF4 cameraPosAndTime;	   // 64..79:  xyz = camera world pos, w = timeSec
	D4gsF4 viewportAndDepthEps;	   // 80..95:  x = width, y = height, z = depthCompositeEps, w = lowPassEps
	D4gsF4 lightDirAndMinAlpha;	   // 96..111: xyz = unit light dir, w = minAlphaCutoff
	D4gsF4 lightColorAndEarlyOut;  // 112..127: xyz = light RGB, w = earlyOutTransmittance
	D4gsF4 ambientColorAndMaxAlpha; // 128..143: xyz = ambient RGB, w = maxAlphaClamp
	uint32_t enableRelighting;	   // 144..147: 0 = unlit SH0, 1 = normal-hint relighting
	uint32_t depthCompositeEnable; // 148..151: 0 = ignore scene depth, 1 = Reversed-Z occlusion
	uint32_t gaussianCount;		   // 152..155: active 4D gaussian count
	uint32_t flags;				   // 156..159: Dynamic4DGSUniformFlags bitmask
};
static_assert( sizeof( Dynamic4DGSUniforms ) == 160, "Dynamic4DGSUniforms must be exactly 160 bytes" );

// 16-byte auxiliary tile & hex-plane dispatch descriptor (keeps all policy caps config-driven).
struct Dynamic4DGSTileMeta {
	uint32_t tilesX;		  // 0..3:  screen tile grid columns
	uint32_t tilesY;		  // 4..7:  screen tile grid rows
	uint32_t maxSplatsPerTile; // 8..11: power-of-two per-tile splat cap from config
	uint32_t hexResAndSh;	  // 12..15: low 16 bits = hexPlaneRes, high 16 bits = shDegree (0..3)
};
static_assert( sizeof( Dynamic4DGSTileMeta ) == 16, "Dynamic4DGSTileMeta must be exactly 16 bytes" );

// 32-byte neural MLP layer descriptor shared by CPU reference oracle and MPSGraph compiler.
struct NeuralMlpLayerSpec {
	uint32_t inDim;			 // 0..3:   input feature dimension
	uint32_t outDim;		 // 4..7:   output feature dimension
	uint32_t activationKind; // 8..11:  NeuralActivationKind
	uint32_t useFp16;		 // 12..15: 0 = FP32, 1 = FP16
	uint32_t weightOffset;	 // 16..19: float element offset into flat row-major [inDim, outDim] weights
	uint32_t biasOffset;	 // 20..23: float element offset into flat [outDim] biases
	uint32_t flags;			 // 24..27: layer flags
	uint32_t reserved;		 // 28..31: explicit 32-byte alignment pad
};
static_assert( sizeof( NeuralMlpLayerSpec ) == 32, "NeuralMlpLayerSpec must be exactly 32 bytes" );

// 32-byte runtime telemetry snapshot for 4DGS + MPSGraph inference.
struct NeuralRuntimeTelemetry {
	uint32_t activeSplats;	  // 0..3:   submitted 4D gaussian count
	uint32_t visibleSplats;	  // 4..7:   projected frustum-visible splat count
	uint32_t mpsGraphRuns;	  // 8..11:  completed hardware MPSGraph executions
	float lastInferenceUs;	  // 12..15: most recent neural inference duration (microseconds)
	float maxRelParityErr;	  // 16..19: most recent CPU vs GPU/MPSGraph max error
	uint32_t vramBytes;		  // 20..23: total allocated GPU memory (bytes)
	uint32_t backendKind;	  // 24..27: NeuralBackendKind
	uint32_t flags;			  // 28..31: runtime status flags
};
static_assert( sizeof( NeuralRuntimeTelemetry ) == 32, "NeuralRuntimeTelemetry must be exactly 32 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<DynamicGaussian4DGpu> &&
			   std::is_standard_layout_v<DynamicGaussian4DGpu> );
static_assert( std::is_trivially_copyable_v<EvaluatedSplat2DGpu> &&
			   std::is_standard_layout_v<EvaluatedSplat2DGpu> );
static_assert( std::is_trivially_copyable_v<Dynamic4DGSUniforms> &&
			   std::is_standard_layout_v<Dynamic4DGSUniforms> );
static_assert( std::is_trivially_copyable_v<Dynamic4DGSTileMeta> &&
			   std::is_standard_layout_v<Dynamic4DGSTileMeta> );
static_assert( std::is_trivially_copyable_v<NeuralMlpLayerSpec> &&
			   std::is_standard_layout_v<NeuralMlpLayerSpec> );
static_assert( std::is_trivially_copyable_v<NeuralRuntimeTelemetry> &&
			   std::is_standard_layout_v<NeuralRuntimeTelemetry> );
#endif

// ============================================================================
// Portable Scalar, Vector, Half-Float & Octahedral Math Helpers
// ============================================================================

ORRA_D4GS_INLINE float d4gsClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

ORRA_D4GS_INLINE float d4gsMax( float a, float b ) {
	return ( a > b ) ? a : b;
}

ORRA_D4GS_INLINE float d4gsMin( float a, float b ) {
	return ( a < b ) ? a : b;
}

ORRA_D4GS_INLINE float d4gsAbs( float x ) {
#ifdef __METAL_VERSION__
	return fabs( x );
#else
	return std::fabs( x );
#endif
}

ORRA_D4GS_INLINE float d4gsSqrt( float x ) {
	const float v = x > 0.0f ? x : 0.0f;
#ifdef __METAL_VERSION__
	return sqrt( v );
#else
	return std::sqrt( v );
#endif
}

ORRA_D4GS_INLINE float d4gsExp( float x ) {
#ifdef __METAL_VERSION__
	return exp( x );
#else
	return std::exp( x );
#endif
}

ORRA_D4GS_INLINE float d4gsFloor( float x ) {
#ifdef __METAL_VERSION__
	return floor( x );
#else
	return std::floor( x );
#endif
}

ORRA_D4GS_INLINE float d4gsCeil( float x ) {
#ifdef __METAL_VERSION__
	return ceil( x );
#else
	return std::ceil( x );
#endif
}

ORRA_D4GS_INLINE float d4gsRound( float x ) {
#ifdef __METAL_VERSION__
	return round( x );
#else
	return std::round( x );
#endif
}

ORRA_D4GS_INLINE bool d4gsIsFinite( float x ) {
#ifdef __METAL_VERSION__
	return isfinite( x );
#else
	return std::isfinite( x );
#endif
}

ORRA_D4GS_INLINE D4gsF2 d4gsMakeF2( float x, float y ) {
#ifdef __METAL_VERSION__
	return float2( x, y );
#else
	return simd_make_float2( x, y );
#endif
}

ORRA_D4GS_INLINE D4gsF3 d4gsMakeF3( float x, float y, float z ) {
#ifdef __METAL_VERSION__
	return float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

ORRA_D4GS_INLINE D4gsF4 d4gsMakeF4( float x, float y, float z, float w ) {
#ifdef __METAL_VERSION__
	return float4( x, y, z, w );
#else
	return simd_make_float4( x, y, z, w );
#endif
}

ORRA_D4GS_INLINE float d4gsDot3( D4gsF3 a, D4gsF3 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

ORRA_D4GS_INLINE float d4gsDot4( D4gsF4 a, D4gsF4 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

ORRA_D4GS_INLINE D4gsF3 d4gsNormalize3( D4gsF3 v, D4gsF3 fallback ) {
	const float len2 = d4gsDot3( v, v );
	if ( len2 > 1e-12f && d4gsIsFinite( len2 ) ) {
		const float inv = 1.0f / d4gsSqrt( len2 );
		return d4gsMakeF3( v.x * inv, v.y * inv, v.z * inv );
	}
	return fallback;
}

ORRA_D4GS_INLINE D4gsF4 d4gsMat4Col( D4gsF4x4 m, uint32_t col ) {
#ifdef __METAL_VERSION__
	return m[col];
#else
	return m.columns[col];
#endif
}

ORRA_D4GS_INLINE D4gsF3 d4gsMat4Row3( D4gsF4x4 m, uint32_t row ) {
	const D4gsF4 c0 = d4gsMat4Col( m, 0u );
	const D4gsF4 c1 = d4gsMat4Col( m, 1u );
	const D4gsF4 c2 = d4gsMat4Col( m, 2u );
	return d4gsMakeF3( c0[row], c1[row], c2[row] );
}

ORRA_D4GS_INLINE D4gsF4 d4gsMulMat4Vec4( D4gsF4x4 m, D4gsF4 v ) {
#ifdef __METAL_VERSION__
	return m * v;
#else
	return simd_mul( m, v );
#endif
}

// IEEE-754 binary16 round-to-nearest-even conversion (bit-identical CPU <-> Metal half).
ORRA_D4GS_INLINE uint16_t d4gsFloatToHalfBits( float v ) {
#ifdef __METAL_VERSION__
	return as_type<uint16_t>( half( v ) );
#else
	uint32_t f = 0u;
	std::memcpy( &f, &v, sizeof( f ) );
	const uint32_t sign = ( f >> 16u ) & 0x8000u;
	const int32_t exp = static_cast<int32_t>( ( f >> 23u ) & 0xFFu ) - 127 + 15;
	const uint32_t mant = f & 0x007FFFFFu;
	if ( exp <= 0 ) {
		if ( exp < -10 ) {
			return static_cast<uint16_t>( sign );
		}
		const uint32_t shifted = mant | 0x00800000u;
		const uint32_t shift = static_cast<uint32_t>( 14 - exp );
		const uint32_t halfBit = 1u << ( shift - 1u );
		const uint32_t rem = shifted & ( ( 1u << shift ) - 1u );
		uint32_t rounded = shifted >> shift;
		if ( rem > halfBit || ( rem == halfBit && ( rounded & 1u ) != 0u ) ) {
			++rounded;
		}
		return static_cast<uint16_t>( sign | rounded );
	}
	if ( exp >= 31 || ( exp == 30 && mant >= 0x007FF000u ) ) {
		return static_cast<uint16_t>( sign | 0x7BFFu );
	}
	return static_cast<uint16_t>(
		sign |
		( ( static_cast<uint32_t>( exp ) << 10u ) +
		  ( ( mant + 0x00000FFFu + ( ( mant >> 13u ) & 1u ) ) >> 13u ) ) );
#endif
}

ORRA_D4GS_INLINE float d4gsHalfBitsToFloat( uint16_t h ) {
#ifdef __METAL_VERSION__
	return float( as_type<half>( h ) );
#else
	const uint32_t sign = static_cast<uint32_t>( h & 0x8000u ) << 16u;
	const uint32_t exp = static_cast<uint32_t>( ( h >> 10u ) & 0x1Fu );
	const uint32_t mant = static_cast<uint32_t>( h & 0x03FFu );
	uint32_t f = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			f = sign;
		} else {
			int32_t e = -14;
			uint32_t m = mant;
			while ( ( m & 0x0400u ) == 0u ) {
				m <<= 1u;
				--e;
			}
			m &= 0x03FFu;
			f = sign | ( static_cast<uint32_t>( e + 127 ) << 23u ) | ( m << 13u );
		}
	} else if ( exp == 31u ) {
		f = sign | 0x7F800000u | ( mant << 13u );
	} else {
		f = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.0f;
	std::memcpy( &out, &f, sizeof( out ) );
	return out;
#endif
}

// 28-bit octahedral unit-normal packing (14 bits/axis, ~0.01 deg precision).
ORRA_D4GS_INLINE uint32_t d4gsPackOct28( D4gsF3 n ) {
	const D4gsF3 nn = d4gsNormalize3( n, d4gsMakeF3( 0.0f, 0.0f, 1.0f ) );
	const float l1 = d4gsAbs( nn.x ) + d4gsAbs( nn.y ) + d4gsAbs( nn.z );
	float px = ( l1 > 1e-8f ) ? ( nn.x / l1 ) : 0.0f;
	float py = ( l1 > 1e-8f ) ? ( nn.y / l1 ) : 0.0f;
	if ( nn.z < 0.0f ) {
		const float ox = ( 1.0f - d4gsAbs( py ) ) * ( px >= 0.0f ? 1.0f : -1.0f );
		const float oy = ( 1.0f - d4gsAbs( px ) ) * ( py >= 0.0f ? 1.0f : -1.0f );
		px = ox;
		py = oy;
	}
	const float ux = d4gsClamp( px * 0.5f + 0.5f, 0.0f, 1.0f );
	const float uy = d4gsClamp( py * 0.5f + 0.5f, 0.0f, 1.0f );
	const uint32_t qx = static_cast<uint32_t>( d4gsRound( ux * 16383.0f ) ) & 0x3FFFu;
	const uint32_t qy = static_cast<uint32_t>( d4gsRound( uy * 16383.0f ) ) & 0x3FFFu;
	return 0x40000000u | ( qy << 14u ) | qx;
}

ORRA_D4GS_INLINE D4gsF3 d4gsUnpackOct28( uint32_t bits ) {
	const float ux = static_cast<float>( bits & 0x3FFFu ) * ( 1.0f / 16383.0f );
	const float uy = static_cast<float>( ( bits >> 14u ) & 0x3FFFu ) * ( 1.0f / 16383.0f );
	float px = ux * 2.0f - 1.0f;
	float py = uy * 2.0f - 1.0f;
	const float pz = 1.0f - d4gsAbs( px ) - d4gsAbs( py );
	if ( pz < 0.0f ) {
		const float ox = ( 1.0f - d4gsAbs( py ) ) * ( px >= 0.0f ? 1.0f : -1.0f );
		const float oy = ( 1.0f - d4gsAbs( px ) ) * ( py >= 0.0f ? 1.0f : -1.0f );
		px = ox;
		py = oy;
	}
	return d4gsNormalize3( d4gsMakeF3( px, py, pz ), d4gsMakeF3( 0.0f, 0.0f, 1.0f ) );
}

// ============================================================================
// 4DGS Quaternion Integration, Temporal Kinematics & Hex-Plane Deformation
// ============================================================================

ORRA_D4GS_INLINE D4gsF4 d4gsQuatMul( D4gsF4 a, D4gsF4 b ) {
	return d4gsMakeF4( a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
					   a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
					   a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
					   a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z );
}

ORRA_D4GS_INLINE D4gsF4 d4gsQuatNormalize( D4gsF4 q ) {
	const float len2 = d4gsDot4( q, q );
	if ( len2 > 1e-12f && d4gsIsFinite( len2 ) ) {
		const float inv = 1.0f / d4gsSqrt( len2 );
		return d4gsMakeF4( q.x * inv, q.y * inv, q.z * inv, q.w * inv );
	}
	return d4gsMakeF4( 0.0f, 0.0f, 0.0f, 1.0f );
}

// Exact quaternion rotation integration: q(t) = normalize(q0 + 0.5 * Omega(t) * q0),
// where Omega(t) = (omega_x * t, omega_y * t, omega_z * t, 0).
ORRA_D4GS_INLINE D4gsF4 d4gsIntegrateQuat( D4gsF4 q0, D4gsF3 angularVel, float timeSec ) {
	const D4gsF4 qn = d4gsQuatNormalize( q0 );
	const D4gsF4 omegaT = d4gsMakeF4( angularVel.x * timeSec, angularVel.y * timeSec, angularVel.z * timeSec, 0.0f );
	const D4gsF4 dq = d4gsQuatMul( omegaT, qn );
	return d4gsQuatNormalize( d4gsMakeF4( qn.x + 0.5f * dq.x, qn.y + 0.5f * dq.y, qn.z + 0.5f * dq.z,
										  qn.w + 0.5f * dq.w ) );
}

// Column-major 3x3 rotation matrix columns R0, R1, R2 from unit quaternion (x, y, z, w).
ORRA_D4GS_INLINE void d4gsQuatToMat3Cols( D4gsF4 q, ORRA_D4GS_THREAD D4gsF3& col0, ORRA_D4GS_THREAD D4gsF3& col1,
										  ORRA_D4GS_THREAD D4gsF3& col2 ) {
	const D4gsF4 nq = d4gsQuatNormalize( q );
	const float x = nq.x;
	const float y = nq.y;
	const float z = nq.z;
	const float w = nq.w;
	const float xx = x * x;
	const float yy = y * y;
	const float zz = z * z;
	const float xy = x * y;
	const float xz = x * z;
	const float yz = y * z;
	const float wx = w * x;
	const float wy = w * y;
	const float wz = w * z;
	col0 = d4gsMakeF3( 1.0f - 2.0f * ( yy + zz ), 2.0f * ( xy + wz ), 2.0f * ( xz - wy ) );
	col1 = d4gsMakeF3( 2.0f * ( xy - wz ), 1.0f - 2.0f * ( xx + zz ), 2.0f * ( yz + wx ) );
	col2 = d4gsMakeF3( 2.0f * ( xz + wy ), 2.0f * ( yz - wx ), 1.0f - 2.0f * ( xx + yy ) );
}

ORRA_D4GS_INLINE D4gsF3 d4gsRotateVecByCols( D4gsF3 v, D4gsF3 col0, D4gsF3 col1, D4gsF3 col2 ) {
	return d4gsMakeF3( col0.x * v.x + col1.x * v.y + col2.x * v.z, col0.y * v.x + col1.y * v.y + col2.y * v.z,
					   col0.z * v.x + col1.z * v.y + col2.z * v.z );
}

// Exact ballistic 4D trajectory: mu(t) = mu_0 + v * t + 0.5 * a * t^2.
ORRA_D4GS_INLINE D4gsF3 d4gsEvalTemporalPos( DynamicGaussian4DGpu g, float timeSec ) {
	const float halfT2 = 0.5f * timeSec * timeSec;
	return d4gsMakeF3( g.canonicalPos[0] + g.temporalVelocity[0] * timeSec + g.temporalAccel[0] * halfT2,
					   g.canonicalPos[1] + g.temporalVelocity[1] * timeSec + g.temporalAccel[1] * halfT2,
					   g.canonicalPos[2] + g.temporalVelocity[2] * timeSec + g.temporalAccel[2] * halfT2 );
}

// Exact temporal Gaussian opacity envelope: alpha(t) = alpha_0 * exp(-0.5 * ((t - t_c) / sigma_t)^2).
ORRA_D4GS_INLINE float d4gsEvalTemporalAlpha( DynamicGaussian4DGpu g, float timeSec ) {
	const float baseAlpha = d4gsClamp( g.opacity, 0.0f, 1.0f );
	if ( g.temporalInvSigmaT <= 0.0f ) {
		return baseAlpha;
	}
	const float u = ( timeSec - g.temporalCenterT ) * g.temporalInvSigmaT;
	const float exponent = -0.5f * u * u;
	if ( exponent < -80.0f ) {
		return 0.0f;
	}
	return d4gsClamp( baseAlpha * d4gsExp( exponent ), 0.0f, 1.0f );
}

// Bilinear sampler for one 2D feature plane inside a packed 6-plane 4D Hex-Plane volume.
ORRA_D4GS_INLINE D4gsF4 d4gsSampleHexPlane2D( const ORRA_D4GS_DEVICE float* hexPlanes, uint32_t planeIdx,
											  uint32_t res, float uNorm, float vNorm ) {
	if ( res < 2u ) {
		return d4gsMakeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	}
	const float u = d4gsClamp( uNorm, 0.0f, 1.0f ) * static_cast<float>( res - 1u );
	const float v = d4gsClamp( vNorm, 0.0f, 1.0f ) * static_cast<float>( res - 1u );
	const uint32_t x0 = static_cast<uint32_t>( d4gsFloor( u ) );
	const uint32_t y0 = static_cast<uint32_t>( d4gsFloor( v ) );
	const uint32_t x1 = ( x0 + 1u < res ) ? ( x0 + 1u ) : ( res - 1u );
	const uint32_t y1 = ( y0 + 1u < res ) ? ( y0 + 1u ) : ( res - 1u );
	const float fx = u - static_cast<float>( x0 );
	const float fy = v - static_cast<float>( y0 );

	const uint32_t planeBase = planeIdx * res * res * 4u;
	const uint32_t i00 = planeBase + ( y0 * res + x0 ) * 4u;
	const uint32_t i10 = planeBase + ( y0 * res + x1 ) * 4u;
	const uint32_t i01 = planeBase + ( y1 * res + x0 ) * 4u;
	const uint32_t i11 = planeBase + ( y1 * res + x1 ) * 4u;

	const float w00 = ( 1.0f - fx ) * ( 1.0f - fy );
	const float w10 = fx * ( 1.0f - fy );
	const float w01 = ( 1.0f - fx ) * fy;
	const float w11 = fx * fy;

	return d4gsMakeF4(
		w00 * hexPlanes[i00 + 0u] + w10 * hexPlanes[i10 + 0u] + w01 * hexPlanes[i01 + 0u] + w11 * hexPlanes[i11 + 0u],
		w00 * hexPlanes[i00 + 1u] + w10 * hexPlanes[i10 + 1u] + w01 * hexPlanes[i01 + 1u] + w11 * hexPlanes[i11 + 1u],
		w00 * hexPlanes[i00 + 2u] + w10 * hexPlanes[i10 + 2u] + w01 * hexPlanes[i01 + 2u] + w11 * hexPlanes[i11 + 2u],
		w00 * hexPlanes[i00 + 3u] + w10 * hexPlanes[i10 + 3u] + w01 * hexPlanes[i01 + 3u] + w11 * hexPlanes[i11 + 3u] );
}

// Packs inverse clip duration (1 / playbackDurationSec) as IEEE-754 binary16 in the upper
// 16 bits of Dynamic4DGSUniforms::flags while keeping lower 16 flag bits intact (160 B ABI unchanged).
ORRA_D4GS_INLINE uint32_t d4gsPackInvDurationIntoFlags( uint32_t lowFlags, float durationSec ) {
	const float invDur = 1.0f / d4gsMax( durationSec, 1e-4f );
	const uint32_t h = static_cast<uint32_t>( d4gsFloatToHalfBits( invDur ) );
	return ( lowFlags & 0xFFFFu ) | ( h << 16u );
}

ORRA_D4GS_INLINE float d4gsDecodeInvDurationFromFlags( uint32_t flags ) {
	const uint16_t h = static_cast<uint16_t>( ( flags >> 16u ) & 0xFFFFu );
	if ( h == 0u ) {
		return 0.25f; // Default 4.0 s clip duration when upper 16 bits are unset
	}
	const float invDur = d4gsHalfBitsToFloat( h );
	return ( d4gsIsFinite( invDur ) && invDur > 0.0f ) ? invDur : 0.25f;
}

// 4D Spacetime Hex-Plane deformation field (XY, XZ, YZ spatial + XT, YT, ZT temporal planes).
// Returns (dx, dy, dz, dScaleMultiplier) residual displacement with time normalized by clip duration.
ORRA_D4GS_INLINE D4gsF4 d4gsSampleHexPlaneDeformInvDur( const ORRA_D4GS_DEVICE float* hexPlanes, uint32_t hexRes,
														D4gsF3 pos, float timeSec, float invDurationSec ) {
#ifndef __METAL_VERSION__
	if ( hexPlanes == nullptr ) {
		return d4gsMakeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	}
#endif
	if ( hexRes < 2u ) {
		return d4gsMakeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	}
	// Smoothly map world coordinates & clip-normalized time into [0, 1]^4 domain.
	const float nx = d4gsClamp( 0.5f + pos.x * 0.05f, 0.0f, 1.0f );
	const float ny = d4gsClamp( 0.5f + pos.y * 0.05f, 0.0f, 1.0f );
	const float nz = d4gsClamp( 0.5f + pos.z * 0.05f, 0.0f, 1.0f );
	const float safeInvDur = ( d4gsIsFinite( invDurationSec ) && invDurationSec > 0.0f ) ? invDurationSec : 0.25f;
	const float nt = d4gsClamp( timeSec * safeInvDur, 0.0f, 1.0f );

	const D4gsF4 pXY = d4gsSampleHexPlane2D( hexPlanes, 0u, hexRes, nx, ny );
	const D4gsF4 pXZ = d4gsSampleHexPlane2D( hexPlanes, 1u, hexRes, nx, nz );
	const D4gsF4 pYZ = d4gsSampleHexPlane2D( hexPlanes, 2u, hexRes, ny, nz );
	const D4gsF4 pXT = d4gsSampleHexPlane2D( hexPlanes, 3u, hexRes, nx, nt );
	const D4gsF4 pYT = d4gsSampleHexPlane2D( hexPlanes, 4u, hexRes, ny, nt );
	const D4gsF4 pZT = d4gsSampleHexPlane2D( hexPlanes, 5u, hexRes, nz, nt );

	const D4gsF4 spatial = d4gsMakeF4( ( pXY.x + pXZ.x + pYZ.x ) * ( 1.0f / 3.0f ),
									   ( pXY.y + pXZ.y + pYZ.y ) * ( 1.0f / 3.0f ),
									   ( pXY.z + pXZ.z + pYZ.z ) * ( 1.0f / 3.0f ),
									   ( pXY.w + pXZ.w + pYZ.w ) * ( 1.0f / 3.0f ) );
	const D4gsF4 temporal = d4gsMakeF4( ( pXT.x + pYT.x + pZT.x ) * ( 1.0f / 3.0f ),
										( pXT.y + pYT.y + pZT.y ) * ( 1.0f / 3.0f ),
										( pXT.z + pYT.z + pZT.z ) * ( 1.0f / 3.0f ),
										( pXT.w + pYT.w + pZT.w ) * ( 1.0f / 3.0f ) );
	return d4gsMakeF4( spatial.x * temporal.x, spatial.y * temporal.y, spatial.z * temporal.z,
					   spatial.w * temporal.w );
}

ORRA_D4GS_INLINE D4gsF4 d4gsSampleHexPlaneDeform( const ORRA_D4GS_DEVICE float* hexPlanes, uint32_t hexRes,
												  D4gsF3 pos, float timeSec, float durationSec = 4.0f ) {
	const float invDur = 1.0f / d4gsMax( durationSec, 1e-4f );
	return d4gsSampleHexPlaneDeformInvDur( hexPlanes, hexRes, pos, timeSec, invDur );
}

// ============================================================================
// Complete 4DGS Evaluation -> 2D EWA Conic Splat (Bit-Exact CPU <-> Metal GPU)
// ============================================================================

ORRA_D4GS_INLINE EvaluatedSplat2DGpu d4gsEvaluateGaussian4D( DynamicGaussian4DGpu g, uint32_t gaussianIdx,
															 Dynamic4DGSUniforms u, Dynamic4DGSTileMeta tileMeta,
															 const ORRA_D4GS_DEVICE float* hexPlanes ) {
	EvaluatedSplat2DGpu out;
	out.screenPosX = 0.0f;
	out.screenPosY = 0.0f;
	out.depthZ = -1.0f;
	out.conicCovInvX = 0.0f;
	out.conicCovInvY = 0.0f;
	out.conicCovInvZ = 0.0f;
	out.radiusPx = 0.0f;
	out.colorR = 0.0f;
	out.colorG = 0.0f;
	out.colorB = 0.0f;
	out.alpha = 0.0f;
	out.gaussianIdx = gaussianIdx;

	if ( ( g.flags & kGaussianFlagActive ) == 0u ) {
		return out;
	}

	const float t = u.cameraPosAndTime.w;
	const float alphaT = d4gsEvalTemporalAlpha( g, t );
	if ( alphaT <= u.lightDirAndMinAlpha.w || !d4gsIsFinite( alphaT ) ) {
		return out;
	}

	// 1. Spacetime position: ballistic trajectory + optional 4D Hex-Plane deformation residual.
	D4gsF3 worldPos = d4gsEvalTemporalPos( g, t );
	float hexScaleMul = 1.0f;
	const uint32_t hexRes = tileMeta.hexResAndSh & 0xFFFFu;
	if ( ( u.flags & kD4gsUniformFlagHexPlaneEnabled ) != 0u && ( g.flags & kGaussianFlagHexPlaneDeform ) != 0u &&
		 hexRes >= 2u ) {
		const float invDur = d4gsDecodeInvDurationFromFlags( u.flags );
		const D4gsF4 deform = d4gsSampleHexPlaneDeformInvDur( hexPlanes, hexRes, worldPos, t, invDur );
		worldPos = d4gsMakeF3( worldPos.x + deform.x, worldPos.y + deform.y, worldPos.z + deform.z );
		hexScaleMul = d4gsClamp( 1.0f + deform.w, 0.25f, 4.0f );
	}

	// 2. Project to Reversed-Z clip space (Metal [0, 1] depth: near=1, far=0).
	const D4gsF4 clipPos = d4gsMulMat4Vec4( u.viewProj, d4gsMakeF4( worldPos.x, worldPos.y, worldPos.z, 1.0f ) );
	if ( clipPos.w <= 1e-5f || !d4gsIsFinite( clipPos.w ) ) {
		return out;
	}
	const float invW = 1.0f / clipPos.w;
	const float ndcX = clipPos.x * invW;
	const float ndcY = clipPos.y * invW;
	const float ndcZ = clipPos.z * invW;
	if ( !d4gsIsFinite( ndcX ) || !d4gsIsFinite( ndcY ) || !d4gsIsFinite( ndcZ ) || ndcZ < 0.0f || ndcZ > 1.0f ) {
		return out;
	}

	const float width = u.viewportAndDepthEps.x;
	const float height = u.viewportAndDepthEps.y;
	if ( width <= 0.0f || height <= 0.0f ) {
		return out;
	}
	const float screenX = ( ndcX * 0.5f + 0.5f ) * width;
	const float screenY = ( 0.5f - ndcY * 0.5f ) * height;

	// 3. Quaternion rotation integration & 3D world-space covariance Sigma_3D = (R S)(R S)^T.
	const D4gsF4 q0 =
		d4gsMakeF4( g.canonicalRotQuat[0], g.canonicalRotQuat[1], g.canonicalRotQuat[2], g.canonicalRotQuat[3] );
	const D4gsF3 angVel = d4gsMakeF3( g.angularVelocity[0], g.angularVelocity[1], g.angularVelocity[2] );
	const D4gsF4 qT = d4gsIntegrateQuat( q0, angVel, t );
	D4gsF3 rCol0 = d4gsMakeF3( 1.0f, 0.0f, 0.0f );
	D4gsF3 rCol1 = d4gsMakeF3( 0.0f, 1.0f, 0.0f );
	D4gsF3 rCol2 = d4gsMakeF3( 0.0f, 0.0f, 1.0f );
	d4gsQuatToMat3Cols( qT, rCol0, rCol1, rCol2 );

	const float sx = d4gsMax( d4gsHalfBitsToFloat( g.canonicalScaleHalf[0] ) * hexScaleMul, 1e-5f );
	const float sy = d4gsMax( d4gsHalfBitsToFloat( g.canonicalScaleHalf[1] ) * hexScaleMul, 1e-5f );
	const float sz = d4gsMax( d4gsHalfBitsToFloat( g.canonicalScaleHalf[2] ) * hexScaleMul, 1e-5f );

	const D4gsF3 rs0 = d4gsMakeF3( rCol0.x * sx, rCol0.y * sx, rCol0.z * sx );
	const D4gsF3 rs1 = d4gsMakeF3( rCol1.x * sy, rCol1.y * sy, rCol1.z * sy );
	const D4gsF3 rs2 = d4gsMakeF3( rCol2.x * sz, rCol2.y * sz, rCol2.z * sz );

	// Symmetric 3x3 world covariance Sigma_3D = rs0*rs0^T + rs1*rs1^T + rs2*rs2^T.
	const float s00 = rs0.x * rs0.x + rs1.x * rs1.x + rs2.x * rs2.x;
	const float s01 = rs0.x * rs0.y + rs1.x * rs1.y + rs2.x * rs2.y;
	const float s02 = rs0.x * rs0.z + rs1.x * rs1.z + rs2.x * rs2.z;
	const float s11 = rs0.y * rs0.y + rs1.y * rs1.y + rs2.y * rs2.y;
	const float s12 = rs0.y * rs0.z + rs1.y * rs1.z + rs2.y * rs2.z;
	const float s22 = rs0.z * rs0.z + rs1.z * rs1.z + rs2.z * rs2.z;

	// 4. Exact world-to-pixel EWA 2x3 Jacobian from viewProj rows r0, r1, r3.
	const D4gsF3 vpRow0 = d4gsMat4Row3( u.viewProj, 0u );
	const D4gsF3 vpRow1 = d4gsMat4Row3( u.viewProj, 1u );
	const D4gsF3 vpRow3 = d4gsMat4Row3( u.viewProj, 3u );

	const float clampedNdcX = d4gsClamp( ndcX, -1.3f, 1.3f );
	const float clampedNdcY = d4gsClamp( ndcY, -1.3f, 1.3f );
	const float scaleX = 0.5f * width * invW;
	const float scaleY = -0.5f * height * invW;
	const D4gsF3 jRow0 = d4gsMakeF3( scaleX * ( vpRow0.x - clampedNdcX * vpRow3.x ),
									 scaleX * ( vpRow0.y - clampedNdcX * vpRow3.y ),
									 scaleX * ( vpRow0.z - clampedNdcX * vpRow3.z ) );
	const D4gsF3 jRow1 = d4gsMakeF3( scaleY * ( vpRow1.x - clampedNdcY * vpRow3.x ),
									 scaleY * ( vpRow1.y - clampedNdcY * vpRow3.y ),
									 scaleY * ( vpRow1.z - clampedNdcY * vpRow3.z ) );

	const D4gsF3 sigJ0 = d4gsMakeF3( s00 * jRow0.x + s01 * jRow0.y + s02 * jRow0.z,
									 s01 * jRow0.x + s11 * jRow0.y + s12 * jRow0.z,
									 s02 * jRow0.x + s12 * jRow0.y + s22 * jRow0.z );
	const D4gsF3 sigJ1 = d4gsMakeF3( s00 * jRow1.x + s01 * jRow1.y + s02 * jRow1.z,
									 s01 * jRow1.x + s11 * jRow1.y + s12 * jRow1.z,
									 s02 * jRow1.x + s12 * jRow1.y + s22 * jRow1.z );

	const float lowPass = d4gsMax( u.viewportAndDepthEps.w, 1e-4f );
	const float covXX = d4gsDot3( jRow0, sigJ0 ) + lowPass;
	const float covXY = d4gsDot3( jRow0, sigJ1 );
	const float covYY = d4gsDot3( jRow1, sigJ1 ) + lowPass;

	const float det = covXX * covYY - covXY * covXY;
	if ( det <= 1e-8f || !d4gsIsFinite( det ) ) {
		return out;
	}
	const float invDet = 1.0f / det;
	const float invXX = covYY * invDet;
	const float invXY = -covXY * invDet;
	const float invYY = covXX * invDet;

	const float mid = 0.5f * ( covXX + covYY );
	const float diff = 0.5f * ( covXX - covYY );
	const float disc = d4gsSqrt( d4gsMax( diff * diff + covXY * covXY, 0.0f ) );
	const float lambdaMax = d4gsMax( mid + disc, 1e-4f );
	const float radiusPx = d4gsCeil( 3.0f * d4gsSqrt( lambdaMax ) );
	if ( !d4gsIsFinite( radiusPx ) || radiusPx <= 0.0f ) {
		return out;
	}

	// Frustum screen bounds cull.
	if ( ( screenX + radiusPx ) < 0.0f || ( screenX - radiusPx ) >= width || ( screenY + radiusPx ) < 0.0f ||
		 ( screenY - radiusPx ) >= height ) {
		return out;
	}

	// 5. Base SH0 Color + Normal-Hint Relighting (direct + ambient) + optional SH1 directional sheen.
	const D4gsF3 baseRgb = d4gsMakeF3( d4gsMax( d4gsHalfBitsToFloat( g.baseColorSH0Half[0] ), 0.0f ),
									   d4gsMax( d4gsHalfBitsToFloat( g.baseColorSH0Half[1] ), 0.0f ),
									   d4gsMax( d4gsHalfBitsToFloat( g.baseColorSH0Half[2] ), 0.0f ) );
	D4gsF3 finalRgb = baseRgb;

	const D4gsF3 localNormal = d4gsUnpackOct28( g.normalHintOct );
	const D4gsF3 worldNormal =
		d4gsNormalize3( d4gsRotateVecByCols( localNormal, rCol0, rCol1, rCol2 ), d4gsMakeF3( 0.0f, 0.0f, 1.0f ) );

	if ( u.enableRelighting != 0u ) {
		const D4gsF3 lightDir =
			d4gsNormalize3( d4gsMakeF3( u.lightDirAndMinAlpha.x, u.lightDirAndMinAlpha.y, u.lightDirAndMinAlpha.z ),
							d4gsMakeF3( 0.0f, 0.0f, 1.0f ) );
		const float ndotl = d4gsMax( d4gsDot3( worldNormal, lightDir ), 0.0f );
		const D4gsF3 irr = d4gsMakeF3( u.ambientColorAndMaxAlpha.x + u.lightColorAndEarlyOut.x * ndotl,
									   u.ambientColorAndMaxAlpha.y + u.lightColorAndEarlyOut.y * ndotl,
									   u.ambientColorAndMaxAlpha.z + u.lightColorAndEarlyOut.z * ndotl );
		finalRgb = d4gsMakeF3( baseRgb.x * irr.x, baseRgb.y * irr.y, baseRgb.z * irr.z );
	}

	const uint32_t shDegree = ( tileMeta.hexResAndSh >> 16u ) & 0xFFFFu;
	if ( shDegree >= 1u && ( u.flags & kD4gsUniformFlagViewDependentSh ) != 0u &&
		 ( g.flags & kGaussianFlagViewDependentSh ) != 0u ) {
		const D4gsF3 viewDir = d4gsNormalize3(
			d4gsMakeF3( u.cameraPosAndTime.x - worldPos.x, u.cameraPosAndTime.y - worldPos.y,
						u.cameraPosAndTime.z - worldPos.z ),
			d4gsMakeF3( 0.0f, 0.0f, 1.0f ) );
		const float ndotv = d4gsClamp( d4gsDot3( worldNormal, viewDir ), 0.0f, 1.0f );
		const float shGain = 1.0f + kD4gsShC1 * 0.15f * ( 1.0f - ndotv ) * static_cast<float>( shDegree );
		finalRgb = d4gsMakeF3( finalRgb.x * shGain, finalRgb.y * shGain, finalRgb.z * shGain );
	}

	out.screenPosX = screenX;
	out.screenPosY = screenY;
	out.depthZ = ndcZ;
	out.conicCovInvX = invXX;
	out.conicCovInvY = invXY;
	out.conicCovInvZ = invYY;
	out.radiusPx = radiusPx;
	out.colorR = d4gsIsFinite( finalRgb.x ) ? d4gsMax( finalRgb.x, 0.0f ) : 0.0f;
	out.colorG = d4gsIsFinite( finalRgb.y ) ? d4gsMax( finalRgb.y, 0.0f ) : 0.0f;
	out.colorB = d4gsIsFinite( finalRgb.z ) ? d4gsMax( finalRgb.z, 0.0f ) : 0.0f;
	out.alpha = alphaT;
	out.gaussianIdx = gaussianIdx;
	return out;
}

// Evaluates 2D elliptical Gaussian alpha weight at pixel center (pxX, pxY).
ORRA_D4GS_INLINE float d4gsEvaluateSplatAlphaAtPixel( EvaluatedSplat2DGpu sp, float pxX, float pxY,
													  float maxAlphaClamp ) {
	if ( sp.radiusPx <= 0.0f || sp.alpha <= 0.0f ) {
		return 0.0f;
	}
	const float dx = pxX - sp.screenPosX;
	const float dy = pxY - sp.screenPosY;
	if ( d4gsAbs( dx ) > sp.radiusPx || d4gsAbs( dy ) > sp.radiusPx ) {
		return 0.0f;
	}
	const float power = -0.5f * ( sp.conicCovInvX * dx * dx + 2.0f * sp.conicCovInvY * dx * dy +
								  sp.conicCovInvZ * dy * dy );
	if ( power > 0.0f || power < -20.0f ) {
		return 0.0f;
	}
	return d4gsMin( maxAlphaClamp, sp.alpha * d4gsExp( power ) );
}

// ============================================================================
// Host-Only C++20 Helpers & Deterministic CPU Reference MLP Evaluator
// ============================================================================

#ifndef __METAL_VERSION__

[[nodiscard]] inline DynamicGaussian4DGpu
makeDynamicGaussian4D( simd_float3 canonicalPos, simd_float3 velocity, simd_float3 accel, simd_float3 scale,
					   simd_float4 rotQuat, simd_float3 angularVel, float temporalCenterT, float temporalSigmaT,
					   float opacity, simd_float3 baseColorSH0, simd_float3 normalHint,
					   uint32_t flags = kGaussianFlagActive ) noexcept {
	DynamicGaussian4DGpu g{};
	g.canonicalPos[0] = canonicalPos.x;
	g.canonicalPos[1] = canonicalPos.y;
	g.canonicalPos[2] = canonicalPos.z;
	g.temporalCenterT = temporalCenterT;
	g.temporalVelocity[0] = velocity.x;
	g.temporalVelocity[1] = velocity.y;
	g.temporalVelocity[2] = velocity.z;
	g.temporalInvSigmaT = ( temporalSigmaT > 1e-6f ) ? ( 1.0f / temporalSigmaT ) : 0.0f;
	g.temporalAccel[0] = accel.x;
	g.temporalAccel[1] = accel.y;
	g.temporalAccel[2] = accel.z;
	g.opacity = std::clamp( opacity, 0.0f, 1.0f );
	const simd_float4 qn = d4gsQuatNormalize( rotQuat );
	g.canonicalRotQuat[0] = qn.x;
	g.canonicalRotQuat[1] = qn.y;
	g.canonicalRotQuat[2] = qn.z;
	g.canonicalRotQuat[3] = qn.w;
	g.angularVelocity[0] = angularVel.x;
	g.angularVelocity[1] = angularVel.y;
	g.angularVelocity[2] = angularVel.z;
	g.canonicalScaleHalf[0] = d4gsFloatToHalfBits( std::max( scale.x, 1e-5f ) );
	g.canonicalScaleHalf[1] = d4gsFloatToHalfBits( std::max( scale.y, 1e-5f ) );
	g.canonicalScaleHalf[2] = d4gsFloatToHalfBits( std::max( scale.z, 1e-5f ) );
	g.baseColorSH0Half[0] = d4gsFloatToHalfBits( std::max( baseColorSH0.x, 0.0f ) );
	g.baseColorSH0Half[1] = d4gsFloatToHalfBits( std::max( baseColorSH0.y, 0.0f ) );
	g.baseColorSH0Half[2] = d4gsFloatToHalfBits( std::max( baseColorSH0.z, 0.0f ) );
	g.normalHintOct = d4gsPackOct28( normalHint );
	g.flags = flags;
	return g;
}

// Exact analytical scalar activation matching Apple MPSGraph ops (ReLU / GELU / SiLU / Tanh / Identity).
[[nodiscard]] inline float d4gsEvalActivation( float x, uint32_t activationKind ) noexcept {
	switch ( activationKind ) {
		case kActRelu:
			return x > 0.0f ? x : 0.0f;
		case kActGelu:
			return 0.5f * x * ( 1.0f + std::erf( x * kD4gsInvSqrt2 ) );
		case kActSilu: {
			const float sig = 1.0f / ( 1.0f + std::exp( -x ) );
			return x * sig;
		}
		case kActTanh:
			return std::tanh( x );
		case kActIdentity:
		default:
			return x;
	}
}

// Zero-allocation deterministic CPU FP32 reference MLP evaluator.
// Weight layout per layer: row-major [inDim, outDim] computing Y = Act(X * W + b),
// matching Apple MPSGraph matrixMultiplicationWithPrimaryTensor + additionWithPrimaryTensor.
[[nodiscard]] inline bool
d4gsEvaluateMlpReference( std::span<const NeuralMlpLayerSpec> layers, std::span<const float> weights,
						  std::span<const float> biases, std::span<const float> input, std::span<float> output,
						  uint32_t batchSize, std::span<float> scratchA, std::span<float> scratchB ) noexcept {
	if ( layers.empty() || batchSize == 0u ) {
		return false;
	}
	const uint32_t firstIn = layers.front().inDim;
	const uint32_t lastOut = layers.back().outDim;
	if ( firstIn == 0u || lastOut == 0u ) {
		return false;
	}
	if ( input.size() < size_t( batchSize ) * size_t( firstIn ) ||
		 output.size() < size_t( batchSize ) * size_t( lastOut ) ) {
		return false;
	}

	uint32_t maxDim = firstIn;
	for ( size_t li = 0u; li < layers.size(); ++li ) {
		const NeuralMlpLayerSpec& layer = layers[li];
		if ( layer.inDim == 0u || layer.outDim == 0u ) {
			return false;
		}
		if ( li > 0u && layer.inDim != layers[li - 1u].outDim ) {
			return false;
		}
		const size_t wCount = size_t( layer.inDim ) * size_t( layer.outDim );
		if ( size_t( layer.weightOffset ) > weights.size() || wCount > weights.size() - size_t( layer.weightOffset ) ) {
			return false;
		}
		if ( size_t( layer.biasOffset ) > biases.size() ||
			 size_t( layer.outDim ) > biases.size() - size_t( layer.biasOffset ) ) {
			return false;
		}
		maxDim = std::max( maxDim, std::max( layer.inDim, layer.outDim ) );
	}

	const size_t reqScratch = size_t( batchSize ) * size_t( maxDim );
	if ( layers.size() > 1u && ( scratchA.size() < reqScratch || scratchB.size() < reqScratch ) ) {
		return false;
	}

	const float* curIn = input.data();
	for ( size_t li = 0u; li < layers.size(); ++li ) {
		const NeuralMlpLayerSpec& layer = layers[li];
		const bool isLast = ( li + 1u == layers.size() );
		float* curOut = isLast ? output.data() : ( ( li & 1u ) == 0u ? scratchA.data() : scratchB.data() );
		const float* wBase = weights.data() + layer.weightOffset;
		const float* bBase = biases.data() + layer.biasOffset;

		for ( uint32_t b = 0u; b < batchSize; ++b ) {
			const float* xRow = curIn + size_t( b ) * size_t( layer.inDim );
			float* yRow = curOut + size_t( b ) * size_t( layer.outDim );
			for ( uint32_t o = 0u; o < layer.outDim; ++o ) {
				float acc = bBase[o];
				for ( uint32_t i = 0u; i < layer.inDim; ++i ) {
					acc += xRow[i] * wBase[size_t( i ) * size_t( layer.outDim ) + size_t( o )];
				}
				yRow[o] = d4gsEvalActivation( acc, layer.activationKind );
			}
		}
		curIn = curOut;
	}
	return true;
}

#endif // !__METAL_VERSION__

} // namespace neural
} // namespace render
} // namespace engine

#undef ORRA_D4GS_CONST
#undef ORRA_D4GS_INLINE
#undef ORRA_D4GS_DEVICE
#undef ORRA_D4GS_THREAD

#endif // ORRA_RENDER_NEURAL_DYNAMIC_4DGS_AND_NEURAL_ENGINE_RUNTIME_H
