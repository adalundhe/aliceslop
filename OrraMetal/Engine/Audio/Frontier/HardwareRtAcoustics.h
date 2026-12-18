#pragma once
// Next-Gen Metal Hardware-RT Acoustic Raytracing Engine — Shared CPU/GPU ABI
//
// Shared between C++20/ObjC++ host (HardwareRtAcoustics.hpp) and Metal 3.1+
// compute raytracing kernels (HardwareRtAcoustics.metal).
//
// Compute-only binding contract (zero collisions with render pipeline bindings:
// fragment 15/24, vertex 17/18, textures 48-51 are completely untouched):
//   Compute buffer(0) : instance_acceleration_structure (TLAS)
//   Compute buffer(1) : AcousticRayTraceParams (constant)
//   Compute buffer(2) : float4 vertices (world/local vertex positions)
//   Compute buffer(3) : uint32_t indices (triangle index triplets)
//   Compute buffer(4) : AcousticInstanceMetaGpu (per-instance transform + material)
//   Compute buffer(5) : uint32_t triangleMaterialIds (optional per-triangle overrides)
//   Compute buffer(6) : AcousticMaterialGpu (8-band 125 Hz - 16 kHz material table)
//   Compute buffer(7) : AcousticEmitterGpu (active emitters)
//   Compute buffer(8) : AcousticGroupStatsGpu (per-threadgroup deterministic reduction)
//   Compute buffer(9) : AcousticEarlyTapGpu (candidate early reflection taps)
//   Compute buffer(10): atomic_uint tapCounter[4] (0=total candidate taps, 1=overflow count)
//   Compute buffer(11): AcousticEmitterTraceOutGpu (direct occlusion & diffraction)

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine {
namespace audio {
namespace frontier {

#ifdef __METAL_VERSION__
using AcousticVec3 = metal::float3;
using AcousticVec4 = metal::float4;
constant uint32_t kAcousticBandCount = 8u;
constant uint32_t kAcousticInvalidOffset = 0xFFFFFFFFu;
constant uint32_t kAcousticThreadgroupSize = 64u;
constant uint32_t kAcousticMaxTapsPerRay = 3u;
constant uint32_t kAcousticMaxTapsPerThreadgroup = kAcousticThreadgroupSize * kAcousticMaxTapsPerRay;
constant uint32_t kAcousticTapCounterTotalIdx = 0u;
constant uint32_t kAcousticTapCounterOverflowIdx = 1u;
constant uint32_t kAcousticTapCounterWords = 4u;
constant float kAcousticPi = 3.14159265358979323846f;
constant float kAcousticTwoPi = 6.28318530717958647692f;
constant float kAcousticGoldenAngle = 2.39996322972865332f;
constant float kAcousticBandCenterHz[8] = {
	125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 16000.0f,
};
// ISO 9613-1 air absorption (dB / m) at 20 C, 50% RH for 125 Hz .. 16 kHz octave bands.
constant float kAcousticAirAbsorptionDbPerM[8] = {
	0.00041f, 0.00113f, 0.00237f, 0.00478f, 0.01100f, 0.02980f, 0.09560f, 0.28500f,
};
#else
using AcousticVec3 = simd_float3;
using AcousticVec4 = simd_float4;
inline constexpr uint32_t kAcousticBandCount = 8u;
inline constexpr uint32_t kAcousticInvalidOffset = 0xFFFFFFFFu;
inline constexpr uint32_t kAcousticThreadgroupSize = 64u;
inline constexpr uint32_t kAcousticMaxTapsPerRay = 3u;
inline constexpr uint32_t kAcousticMaxTapsPerThreadgroup = kAcousticThreadgroupSize * kAcousticMaxTapsPerRay;
inline constexpr uint32_t kAcousticTapCounterTotalIdx = 0u;
inline constexpr uint32_t kAcousticTapCounterOverflowIdx = 1u;
inline constexpr uint32_t kAcousticTapCounterWords = 4u;
inline constexpr float kAcousticPi = 3.14159265358979323846f;
inline constexpr float kAcousticTwoPi = 6.28318530717958647692f;
inline constexpr float kAcousticGoldenAngle = 2.39996322972865332f;
inline constexpr float kAcousticBandCenterHz[8] = {
	125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 16000.0f,
};
inline constexpr float kAcousticAirAbsorptionDbPerM[8] = {
	0.00041f, 0.00113f, 0.00237f, 0.00478f, 0.01100f, 0.02980f, 0.09560f, 0.28500f,
};
#endif

enum AcousticArchetypeFlag : uint32_t {
	AcousticArchetypeCustom = 0u,
	AcousticArchetypeStone = 1u << 0u,
	AcousticArchetypeWood = 1u << 1u,
	AcousticArchetypeCloth = 1u << 2u,
	AcousticArchetypeWater = 1u << 3u,
	AcousticArchetypeMetal = 1u << 4u,
};

// 8-band octave acoustic material record (80 bytes, 16-byte aligned).
struct AcousticMaterialGpu {
	float absorption[8];	  // [0.005 .. 0.999] energy absorption for 125 Hz .. 16 kHz
	float scattering[8];	  // [0.02 .. 0.95] diffuse scattering ratio for 125 Hz .. 16 kHz
	float transmissionDbPerM; // Mass-law slab attenuation base (dB / m) at 125 Hz
	float impedanceRayl;	  // Characteristic acoustic impedance Z = rho * c (Rayl)
	uint32_t archetypeFlags;  // AcousticArchetypeFlag bitmask
	uint32_t pad0;
};
static_assert( sizeof( AcousticMaterialGpu ) == 80, "AcousticMaterialGpu ABI must be 80 bytes" );

// Per-instance geometry metadata & 3x4 affine object-to-world transform (64 bytes).
struct AcousticInstanceMetaGpu {
	AcousticVec4 row0;				 // World X row: (m00, m01, m02, tx)
	AcousticVec4 row1;				 // World Y row: (m10, m11, m12, ty)
	AcousticVec4 row2;				 // World Z row: (m20, m21, m22, tz)
	uint32_t materialId;			 // Default material index into AcousticMaterialGpu table
	uint32_t vertexOffset;			 // Starting vertex offset into global float4 vertex buffer
	uint32_t indexOffset;			 // Starting uint32 index offset into global index buffer
	uint32_t triangleMaterialOffset; // Optional per-triangle material buffer offset (or Invalid)
};
static_assert( sizeof( AcousticInstanceMetaGpu ) == 64, "AcousticInstanceMetaGpu ABI must be 64 bytes" );

// Active sound emitter descriptor for GPU NEE reflections & direct/diffraction trace (32 bytes).
struct AcousticEmitterGpu {
	AcousticVec4 posAndRadiusM;		// xyz = world position (m), w = capture radius (m)
	AcousticVec4 dirAndDirectivity; // xyz = forward unit dir, w = directivity [0=omni..1=cardioid]
};
static_assert( sizeof( AcousticEmitterGpu ) == 32, "AcousticEmitterGpu ABI must be 32 bytes" );

// Shared raytracing dispatch uniforms (128 bytes).
struct AcousticRayTraceParams {
	AcousticVec4 listenerPosAndNearM;		 // xyz = listener pos (m), w = ray near epsilon (m)
	AcousticVec4 listenerForwardAndMaxDistM; // xyz = listener forward, w = max ray distance (m)
	AcousticVec4 listenerRightAndSoundSpeed; // xyz = listener right, w = speed of sound (m/s)
	AcousticVec4 listenerUpAndSampleRateHz;	 // xyz = listener up, w = sample rate (Hz)
	uint32_t rayCount;
	uint32_t maxBounces;
	uint32_t emitterCount;
	uint32_t materialCount;
	uint32_t maxEarlyTapCandidates;
	uint32_t sampleSeed;
	uint32_t diffractionProbeCount;
	uint32_t flags;
	float earlyWindowSec;
	float diffractionProbeRadiusM;
	float airHumidity01;
	float outdoorSkyAbsorption;
	float maxDiffractionLossDb;
	float rirDurationSec;
	uint32_t rirEchogramBins;
	uint32_t pad0;
};
static_assert( sizeof( AcousticRayTraceParams ) == 128, "AcousticRayTraceParams ABI must be 128 bytes" );

// Deterministic per-threadgroup reduced room acoustics statistics (128 bytes).
// Eliminates global float atomic contention across 40 GPU cores!
struct AcousticGroupStatsGpu {
	float hitAbsorptionSum[8];		// Sum of hit material absorption[b] across all bounces
	float bounceEnergySum[8];		// Sum of reflected energy[b] across hits
	float primaryDistSumM;			// Sum of bounce-0 hit distances (m)
	float primaryDistCubeSumM3;		// Sum of r_0^3 for exact spherical-integral volume V = (4pi/3)*E[r^3]
	float bounceChordSumM;			// Sum of wall-to-wall bounce chord lengths (b >= 1) -> exact 4V/S
	float bounceHitWeightSum;		// Total bounce-chord sample count (float for clean weighting)
	uint32_t totalHitCount;			// Total surface hits (b >= 0)
	uint32_t bounceHitCount;		// Wall-to-wall hits (b >= 1)
	uint32_t primaryHitCount;		// Bounce-0 hits
	uint32_t primaryMissCount;		// Bounce-0 sky escapes
	uint32_t upwardPrimaryCount;	// Bounce-0 rays directed upward (dir.z > 0.25)
	uint32_t ceilingHitCount;		// Bounce-0 upward rays that hit a ceiling/overhang
	uint32_t escapedRayCount;		// Rays that escaped to open sky on any bounce
	uint32_t totalInteractionCount; // totalHitCount + escapedRayCount
	uint32_t pad0[4];
};
static_assert( sizeof( AcousticGroupStatsGpu ) == 128, "AcousticGroupStatsGpu ABI must be 128 bytes" );

// Early reflection tap candidate emitted by Metal Hardware RT (64 bytes).
struct AcousticEarlyTapGpu {
	AcousticVec4 arrivalDirAndDelaySec; // xyz = unit arrival dir at listener, w = delay (s)
	float bandEnergy[8];				// 8-band attenuated acoustic energy [125 Hz .. 16 kHz]
	float distanceM;					// Total acoustic path length (m)
	uint32_t emitterIndex;				// Emitter index (or 0xFFFFFFFF for listener room probe)
	uint32_t bounceOrder;				// Reflection order (1 .. maxBounces)
	uint32_t valid;						// 1 if valid tap
};
static_assert( sizeof( AcousticEarlyTapGpu ) == 64, "AcousticEarlyTapGpu ABI must be 64 bytes" );

// Per-emitter direct-path occlusion & UTD edge-diffraction output (96 bytes).
struct AcousticEmitterTraceOutGpu {
	float directBandGain[8];	  // Direct-path transmitted amplitude gain per band [0..1]
	float diffractedBandGain[8];  // Best UTD edge-diffraction amplitude gain per band [0..1]
	float directOcclusion01;	  // [0=unoccluded .. 1=fully occluded]
	float edgeDiffractionRatio01; // Fraction / strength of open diffraction bypass around obstacles
	float directDistanceM;		  // Euclidean listener-to-emitter distance (m)
	float wallThicknessM;		  // Measured intervening obstacle thickness (m)
	uint32_t directHitCount;	  // 0 if clear LOS, >= 1 if occluded
	uint32_t openDiffractionPaths;
	uint32_t totalDiffractionProbes;
	uint32_t pad0;
};
static_assert( sizeof( AcousticEmitterTraceOutGpu ) == 96, "AcousticEmitterTraceOutGpu ABI must be 96 bytes" );

namespace rt_detail {

#ifdef __METAL_VERSION__
inline float rtClamp( float x, float lo, float hi ) {
	return metal::clamp( x, lo, hi );
}
inline float rtSqrt( float x ) {
	return metal::sqrt( metal::max( 0.0f, x ) );
}
inline float rtSin( float x ) {
	return metal::sin( x );
}
inline float rtCos( float x ) {
	return metal::cos( x );
}
inline float rtPow10( float x ) {
	return metal::exp2( x * 3.3219280948873623f );
}
inline float rtLog10( float x ) {
	return metal::log2( metal::max( 1.0e-12f, x ) ) * 0.3010299956639812f;
}
#else
inline float rtClamp( float x, float lo, float hi ) noexcept {
	return x < lo ? lo : ( x > hi ? hi : x );
}
inline float rtSqrt( float x ) noexcept {
	return std::sqrt( x > 0.0f ? x : 0.0f );
}
inline float rtSin( float x ) noexcept {
	return std::sin( x );
}
inline float rtCos( float x ) noexcept {
	return std::cos( x );
}
inline float rtPow10( float x ) noexcept {
	return std::pow( 10.0f, x );
}
inline float rtLog10( float x ) noexcept {
	return std::log10( x > 1.0e-12f ? x : 1.0e-12f );
}
#endif

// Deterministic PCG/Feistel hash for quasi-random acoustic ray jitter & hemisphere scattering.
inline uint32_t rtHashU32( uint32_t x ) {
	x = ( x ^ ( x >> 16u ) ) * 0x7feb352du;
	x = ( x ^ ( x >> 15u ) ) * 0x846ca68bu;
	return x ^ ( x >> 16u );
}

inline float rtHash01( uint32_t seed ) {
	return float( rtHashU32( seed ) >> 8u ) * ( 1.0f / 16777216.0f );
}

// Stratified Spherical Fibonacci unit direction on S^2 with golden-angle uniformity.
inline AcousticVec3 fibonacciSphereDirection( uint32_t idx, uint32_t count, float azimuthOffsetRad ) {
	const float n = float( count > 0u ? count : 1u );
	const float z = 1.0f - ( 2.0f * ( float( idx ) + 0.5f ) ) / n;
	const float r = rtSqrt( 1.0f - z * z );
	const float phi = float( idx ) * kAcousticGoldenAngle + azimuthOffsetRad;
	return AcousticVec3{ r * rtCos( phi ), r * rtSin( phi ), z };
}

// Uniform Theory of Diffraction (UTD / Maekawa Fresnel wedge) attenuation in dB.
inline float utdDiffractionLossDb( float pathDetourM, float freqHz, float speedOfSoundMps, float maxLossDb ) {
	if ( pathDetourM <= 1.0e-5f )
		return 0.0f;
	const float lambdaM = speedOfSoundMps / ( freqHz > 20.0f ? freqHz : 20.0f );
	const float fresnelN = ( 2.0f * pathDetourM ) / lambdaM;
	const float lossDb = 10.0f * rtLog10( 1.0f + 2.0f * rtSqrt( fresnelN ) + 20.0f * fresnelN );
	return rtClamp( lossDb, 0.0f, maxLossDb );
}

// ISO 9613-1 distance air attenuation factor (energy domain, [0..1]) for band b in 0..7.
inline float airEnergyAttenuation( float distanceM, uint32_t bandIdx, float humidity01 ) {
	// Higher humidity slightly reduces ultrasonic air absorption (empirical ISO 9613-1 scaling).
	const float humScale = rtClamp( 1.35f - 0.70f * humidity01, 0.65f, 1.35f );
	const float dbLoss = kAcousticAirAbsorptionDbPerM[bandIdx] * humScale * distanceM;
	return rtPow10( -0.1f * dbLoss );
}

} // namespace rt_detail

} // namespace frontier
} // namespace audio
} // namespace engine
