#pragma once
#ifndef ORRA_ENGINE_WORLD_WEATHER_FRONTIER_ATMOSPHERIC_WEATHER_CORE_H
#define ORRA_ENGINE_WORLD_WEATHER_FRONTIER_ATMOSPHERIC_WEATHER_CORE_H

// ============================================================================
// OrraMetal Frontier Weather Engine — Lane 1: AtmosphericWeatherCore
//
// Shared C++20 / Metal 3.1 POD ABI & Single-Source-of-Truth Physics Kernels:
//   - Exact GPU POD layouts (static_assert verified in both C++20 & Metal 3.1):
//       WeatherSample3D                 ( 64 B, alignas(16))
//       ShelterCellGpu                  ( 16 B, alignas(16))
//       ShelterAuxCellGpu               ( 16 B, alignas(16))
//       WeatherProbeQuery               ( 16 B, alignas(16))
//       WindVortexRecord                ( 48 B, alignas(16))
//       MicroclimateZone                ( 64 B, alignas(16))
//       WeatherAtmosphereCouplingPacket ( 64 B, alignas(16))
//       WeatherCoreUniforms             (256 B, alignas(16))
//   - 3D Shelter, Wind-Slanted Rain-Shadow (atan(v_wind / v_fall)), Canopy
//     Porosity & Leeward Windbreak Cone Evaluator
//   - Multi-Scale 3D Atmospheric Wind Field:
//       1. Synoptic mean wind + Monin-Obukhov ABL log-law vertical shear
//       2. Orographic lift + Venturi canyon speedup + leeward wake recirculation
//       3. Divergence-free multi-octave von Karman / Dryden curl gust turbulence
//       4. Exact Burgers-Rott / Rankine-Vatistas vortices (tornadoes, dust
//          devils, waterspouts, microbursts) + cyclostrophic pressure deficit
//       5. Bagnold saltation dust/sandstorm flux above friction threshold u*_t
//   - Multi-Regime Physical Local Fog (Magnus-Tetens dew point depression,
//     terrain hollow pooling, 7 fog regimes, Koschmieder visibility
//     V = 3.912 / sigma_ext) + Beer-Lambert cloud-shadow modulation
//
// OrraMetal coordinate conventions:
//   - Right-handed Z-up (+Z altitude, +X East/forward, +Y North/lateral)
//   - Pure SI units: m, s, K, Pa, m/s, mm/hr, kg/m^3, m^-1
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_WTH_CONST static constant constexpr
#define ORRA_WTH_THREAD thread
#define ORRA_WTH_DEV_PTR device const
#define ORRA_WTH_CONST_REF constant
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_WTH_CONST inline constexpr
#define ORRA_WTH_THREAD
#define ORRA_WTH_DEV_PTR const
#define ORRA_WTH_CONST_REF const
#endif

#if defined( __METAL_VERSION__ ) || defined( __clang__ )
#define ORRA_WTH_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_WTH_NO_FP_CONTRACT
#endif

namespace engine {
namespace world {
namespace weather {

#ifdef __METAL_VERSION__
using WeatherF2 = float2;
using WeatherF3 = float3;
using WeatherF4 = float4;
#else
using WeatherF2 = simd_float2;
using WeatherF3 = simd_float3;
using WeatherF4 = simd_float4;
#endif

// Immutable mathematical & SI atmospheric constants.
ORRA_WTH_CONST float kWeatherPi = 3.14159265358979323846f;
ORRA_WTH_CONST float kWeatherTwoPi = 6.28318530717958647692f;
ORRA_WTH_CONST float kWeatherHalfPi = 1.57079632679489661923f;
ORRA_WTH_CONST float kWeatherDegToRad = 0.01745329251994329577f;
ORRA_WTH_CONST float kWeatherStdGravityMps2 = 9.80665f;
ORRA_WTH_CONST float kWeatherStdAtmPa = 101325.0f;
ORRA_WTH_CONST float kWeatherZeroCelsiusK = 273.15f;
ORRA_WTH_CONST float kWeatherDryAirGasConstant = 287.058f;
ORRA_WTH_CONST float kWeatherVonKarmanKappa = 0.40f;
ORRA_WTH_CONST float kWeatherKoschmiederConst = 3.9120230054f; // -ln(0.02)
ORRA_WTH_CONST float kWeatherBurgersRottAlpha = 1.2564312086f; // root of 1 + 2a = exp(a)
ORRA_WTH_CONST float kWeatherBurgersRottInvNorm = 1.3979525368f; // 1 / (1 - exp(-alpha))
ORRA_WTH_CONST float kWeatherMaxPackedTurbidity = 64.0f;
ORRA_WTH_CONST float kWeatherMaxVisibilityM = 100000.0f;

// Feature flags in WeatherCoreUniforms::flags.
enum WeatherCoreFeatureFlags : uint32_t {
	kWeatherFlagNone = 0u,
	kWeatherFlagShelterRainShadow = 1u << 0u,
	kWeatherFlagAblWindShear = 1u << 1u,
	kWeatherFlagObstacleDeflection = 1u << 2u,
	kWeatherFlagGustTurbulence = 1u << 3u,
	kWeatherFlagVortices = 1u << 4u,
	kWeatherFlagSaltationDust = 1u << 5u,
	kWeatherFlagLocalFog = 1u << 6u,
	kWeatherFlagCloudShadow = 1u << 7u,
	kWeatherFlagDiurnalCycle = 1u << 8u,
};

// Per-cell shelter & terrain surface flags (packed in high 16 bits of ShelterCellGpu::porosityAndFlags).
enum ShelterCellFlags : uint32_t {
	kShelterNone = 0u,
	kShelterHasRoof = 1u << 0u,
	kShelterHasCanopy = 1u << 1u,
	kShelterHasWindbreak = 1u << 2u,
	kShelterIndoorEnclosed = 1u << 3u,
	kShelterWaterSurface = 1u << 4u,
	kShelterValleyHollow = 1u << 5u,
};

// Atmospheric vortex classifications.
enum WindVortexKind : uint32_t {
	kVortexTornado = 0u,
	kVortexDustDevil = 1u,
	kVortexWaterspout = 2u,
	kVortexMicroburst = 3u,
};

// Vortex profile & spin flags (packed in bits [24..30] of WindVortexRecord::debrisKindFlagsPack).
enum WindVortexFlags : uint32_t {
	kVortexFlagBurgersRott = 0u,
	kVortexFlagRankineVatistas = 1u << 0u,
	kVortexFlagAnticyclonic = 1u << 1u,
};

// Physical local fog & obscuration regimes.
enum FogRegime : uint32_t {
	kFogRegimeClear = 0u,
	kFogRegimeRadiationValleyFog = 1u,
	kFogRegimeAdvectionSeaFog = 2u,
	kFogRegimeSteamFog = 3u,
	kFogRegimeFreezingRimeFog = 4u,
	kFogRegimeDustHaboob = 5u,
	kFogRegimeWhiteoutBlizzard = 6u,
	kFogRegimeCount = 7u,
};

// Microclimate zone flags.
enum MicroclimateZoneFlags : uint32_t {
	kMicroclimateFlagNone = 0u,
	kMicroclimateFlagActive = 1u << 0u,
	kMicroclimateFlagOverrideFogRegime = 1u << 1u,
};

// Baroclinic synoptic weather state machine regimes.
enum WeatherStateKind : uint32_t {
	kWeatherStateClear = 0u,
	kWeatherStateFairCumulus = 1u,
	kWeatherStateOvercast = 2u,
	kWeatherStateLightRain = 3u,
	kWeatherStateDownpour = 4u,
	kWeatherStateSupercellThunderstorm = 5u,
	kWeatherStateSquallLine = 6u,
	kWeatherStateSleetFreezingRain = 7u,
	kWeatherStateSnowfall = 8u,
	kWeatherStateWhiteoutBlizzard = 9u,
	kWeatherStateRadiationFog = 10u,
	kWeatherStateSandstormHaboob = 11u,
	kWeatherStateTornadoSupercell = 12u,
	kWeatherStateCount = 13u,
};

// ============================================================================
// Shared C++20 / Metal 3.1 POD ABI Structs
// ============================================================================

// Exact 64-byte (alignas(16)) 3D point weather evaluation result.
// Packed 16-bit normalized channels achieve 1.5e-5 precision with identical CPU/GPU packing:
//   exposurePorosityPack : [ 0..15] skyExposure01,      [16..31] canopyPorosity01
//   shelterHumidityPack  : [ 0..15] windbreakShelter01, [16..31] relativeHumidity01
//   opticsPack           : [ 0..15] cloudShadow01,      [16..31] aerosolTurbidity / 64.0
struct alignas( 16 ) WeatherSample3D {
	float windXMps;
	float windYMps;
	float windZMps;
	float gustTurbulenceMps;

	float temperatureK;
	float dewPointK;
	float barometricPressurePa;
	float rainRateMmHr;

	float snowRateMmHr;
	float hailRateMmHr;
	float fogExtinctionPerM;
	float dustSaltationKgM3;

	float visibilityM;
	uint32_t exposurePorosityPack;
	uint32_t shelterHumidityPack;
	uint32_t opticsPack;
};
static_assert( sizeof( WeatherSample3D ) == 64u, "WeatherSample3D must be exactly 64 bytes" );
static_assert( alignof( WeatherSample3D ) == 16u, "WeatherSample3D must be 16-byte aligned" );

// Exact 16-byte (alignas(16)) 2D shelter, canopy & windbreak map cell.
//   porosityAndFlags : [0..15] canopyPorosity01 (unorm16), [16..31] ShelterCellFlags
struct alignas( 16 ) ShelterCellGpu {
	float topOccluderHeightM;
	float overhangCeilingHeightM;
	float windbreakHeightM;
	uint32_t porosityAndFlags;
};
static_assert( sizeof( ShelterCellGpu ) == 16u, "ShelterCellGpu must be exactly 16 bytes" );
static_assert( alignof( ShelterCellGpu ) == 16u, "ShelterCellGpu must be 16-byte aligned" );

// Exact 16-byte (alignas(16)) derived terrain-slope & hollow-pooling cell produced by
// weatherUpdateShelterAndMicroclimate (CPU and Metal share identical derivation).
struct alignas( 16 ) ShelterAuxCellGpu {
	float terrainGradX;
	float terrainGradY;
	float hollowDepthM;
	float ridgeExcessM;
};
static_assert( sizeof( ShelterAuxCellGpu ) == 16u, "ShelterAuxCellGpu must be exactly 16 bytes" );
static_assert( alignof( ShelterAuxCellGpu ) == 16u, "ShelterAuxCellGpu must be 16-byte aligned" );

// Exact 16-byte (alignas(16)) 3D world-space probe input for weatherBatchSample3D.
struct alignas( 16 ) WeatherProbeQuery {
	float worldXM;
	float worldYM;
	float worldZM;
	uint32_t flags;
};
static_assert( sizeof( WeatherProbeQuery ) == 16u, "WeatherProbeQuery must be exactly 16 bytes" );
static_assert( alignof( WeatherProbeQuery ) == 16u, "WeatherProbeQuery must be 16-byte aligned" );

// Exact 48-byte (alignas(16)) atmospheric vortex descriptor (tornado, dust devil, waterspout, microburst).
//   debrisKindFlagsPack : [0..15] debrisDustLoad01 (unorm16), [16..23] WindVortexKind,
//                         [24..30] WindVortexFlags, [31] active bit
struct alignas( 16 ) WindVortexRecord {
	float centerXM;
	float centerYM;
	float centerZM;
	float coreRadiusM;

	float axisX;
	float axisY;
	float axisZ;
	float maxTangentialVelMps;

	float updraftVelMps;
	float pressureDeficitPa;
	float coreExponent;
	uint32_t debrisKindFlagsPack;
};
static_assert( sizeof( WindVortexRecord ) == 48u, "WindVortexRecord must be exactly 48 bytes" );
static_assert( alignof( WindVortexRecord ) == 16u, "WindVortexRecord must be 16-byte aligned" );

// Exact 64-byte (alignas(16)) localized spatial microclimate & fog regime volume.
struct alignas( 16 ) MicroclimateZone {
	float centerXM;
	float centerYM;
	float centerZM;
	float radiusM;

	float falloffWidthM;
	float minAltitudeM;
	float maxAltitudeM;
	float tempOffsetK;

	float humidityOffset;
	float windAttenuation;
	float precipMultiplier;
	float fogDensityScale;

	float blendWeight01;
	uint32_t fogRegime;
	uint32_t priority;
	uint32_t flags;
};
static_assert( sizeof( MicroclimateZone ) == 64u, "MicroclimateZone must be exactly 64 bytes" );
static_assert( alignof( MicroclimateZone ) == 16u, "MicroclimateZone must be 16-byte aligned" );

// Exact 64-byte (alignas(16)) uniform bridge packet translating live weather into NubisClouds,
// PhysicalSkyAtmosphere, PostProcess froxel fog, WeatheringField & PhysicalFieldBus.
//   fogAlbedoAndRegimePack : [0..7] R, [8..15] G, [16..23] B (unorm8), [24..31] FogRegime
//   cloudTypeAndVortexPack : [0..15] cloudTypeBias01, [16..31] superstormVortexIntensity01 (unorm16)
//   windDirAndStatePack    : [0..15] windAzimuthRad / 2pi (unorm16), [16..23] WeatherStateKind,
//                            [24..31] cloudShadow01 (unorm8)
struct alignas( 16 ) WeatherAtmosphereCouplingPacket {
	float cloudCoverage01;
	float cloudPrecipitation01;
	float skyMieTurbidity;
	float skyOvercast01;

	float fogBaseDensityPerM;
	float fogHeightFalloffPerM;
	float fogAnisotropyG;
	float visibilityDistanceM;

	float ambientTempK;
	float relativeHumidity01;
	float rainRateMmHr;
	float snowRateMmHr;

	float windSpeedMps;
	uint32_t fogAlbedoAndRegimePack;
	uint32_t cloudTypeAndVortexPack;
	uint32_t windDirAndStatePack;
};
static_assert( sizeof( WeatherAtmosphereCouplingPacket ) == 64u,
			   "WeatherAtmosphereCouplingPacket must be exactly 64 bytes" );
static_assert( alignof( WeatherAtmosphereCouplingPacket ) == 16u,
			   "WeatherAtmosphereCouplingPacket must be 16-byte aligned" );

// Exact 256-byte (alignas(16)) GPU & CPU atmospheric simulation uniform block.
struct alignas( 16 ) WeatherCoreUniforms {
	// Row 0
	float worldOriginXM;
	float worldOriginYM;
	float worldOriginZM;
	float shelterCellSizeM;

	// Row 1
	float worldSpanXM;
	float worldSpanYM;
	float worldSpanZM;
	float fogExtinctionOverridePerM;

	// Row 2
	uint32_t shelterDimX;
	uint32_t shelterDimY;
	uint32_t grid3dDimX;
	uint32_t grid3dDimY;

	// Row 3
	uint32_t grid3dDimZ;
	uint32_t vortexCount;
	uint32_t microclimateCount;
	uint32_t flags;

	// Row 4
	float timeSec;
	float timeOfDayHours;
	float advectedWindOffsetXM;
	float diurnalTempAmplitudeK;

	// Row 5
	float synopticWindXMps;
	float synopticWindYMps;
	float synopticWindZMps;
	float windReferenceHeightM;

	// Row 6
	float synopticTempK;
	float synopticRelativeHumidity01;
	float synopticPressurePa;
	float environmentalLapseRateKPerM;

	// Row 7
	float synopticRainRateMmHr;
	float synopticSnowRateMmHr;
	float synopticHailRateMmHr;
	float cloudCoverage01;

	// Row 8
	float roughnessLengthZ0M;
	float obukhovStabilityInvL;
	float gustIntensityScale;
	float gustIntegralLengthM;

	// Row 9
	float orographicLiftGain;
	float venturiSpeedupGain;
	float leeWakeRecirculationGain;
	float windbreakConeLengthRatio;

	// Row 10
	float rainTerminalVelMps;
	float snowTerminalVelMps;
	float hailTerminalVelMps;
	float canopyWindAttenuation;

	// Row 11
	float saltationThresholdFrictionVelMps;
	float saltationCoeff;
	float saltationScaleHeightM;
	float vortexDebrisDensityScaleKgM3;

	// Row 12
	float fogBaseExtinctionPerM;
	float fogDewPointThresholdK;
	float fogRadiationHollowGain;
	float fogRadiationScaleHeightM;

	// Row 13
	float fogDustExtinctionPerKgM3;
	float fogSnowExtinctionPerMmHr;
	float fogRainExtinctionPerMmHr;
	float fogMaxExtinctionPerM;

	// Row 14
	float sunDirX;
	float sunDirY;
	float sunDirZ;
	float cloudOpticalDepthMax;

	// Row 15
	uint32_t globalFogRegime;
	float advectedWindOffsetYM;
	uint32_t weatherSeed;
	float maxWindSpeedMps;
};
static_assert( sizeof( WeatherCoreUniforms ) == 256u, "WeatherCoreUniforms must be exactly 256 bytes" );
static_assert( alignof( WeatherCoreUniforms ) == 16u, "WeatherCoreUniforms must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<WeatherSample3D> && std::is_standard_layout_v<WeatherSample3D>,
			   "WeatherSample3D must be trivially copyable standard layout" );
static_assert( std::is_trivially_copyable_v<ShelterCellGpu> && std::is_standard_layout_v<ShelterCellGpu>,
			   "ShelterCellGpu must be trivially copyable standard layout" );
static_assert( std::is_trivially_copyable_v<ShelterAuxCellGpu> && std::is_standard_layout_v<ShelterAuxCellGpu>,
			   "ShelterAuxCellGpu must be trivially copyable standard layout" );
static_assert( std::is_trivially_copyable_v<WeatherProbeQuery> && std::is_standard_layout_v<WeatherProbeQuery>,
			   "WeatherProbeQuery must be trivially copyable standard layout" );
static_assert( std::is_trivially_copyable_v<WindVortexRecord> && std::is_standard_layout_v<WindVortexRecord>,
			   "WindVortexRecord must be trivially copyable standard layout" );
static_assert( std::is_trivially_copyable_v<MicroclimateZone> && std::is_standard_layout_v<MicroclimateZone>,
			   "MicroclimateZone must be trivially copyable standard layout" );
static_assert( std::is_trivially_copyable_v<WeatherAtmosphereCouplingPacket> &&
				   std::is_standard_layout_v<WeatherAtmosphereCouplingPacket>,
			   "WeatherAtmosphereCouplingPacket must be trivially copyable standard layout" );
static_assert( std::is_trivially_copyable_v<WeatherCoreUniforms> &&
				   std::is_standard_layout_v<WeatherCoreUniforms>,
			   "WeatherCoreUniforms must be trivially copyable standard layout" );
#endif

// ============================================================================
// Portable Scalar & Packing Helpers (Identical C++20 <-> Metal 3.1)
// ============================================================================

namespace weather_math {

inline float wAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::abs( x );
#else
	return std::fabs( x );
#endif
}

inline float wMin( float a, float b ) {
	return a < b ? a : b;
}

inline float wMax( float a, float b ) {
	return a > b ? a : b;
}

inline float wClamp( float x, float lo, float hi ) {
	return wMin( wMax( x, lo ), hi );
}

inline float wSaturate( float x ) {
	return wClamp( x, 0.0f, 1.0f );
}

inline float wMix( float a, float b, float t ) {
	ORRA_WTH_NO_FP_CONTRACT
	return a + ( b - a ) * t;
}

inline float wSmoothstep( float e0, float e1, float x ) {
	ORRA_WTH_NO_FP_CONTRACT
	const float denom = e1 - e0;
	const float t = ( wAbs( denom ) > 1.0e-7f ) ? wSaturate( ( x - e0 ) / denom ) : ( x >= e1 ? 1.0f : 0.0f );
	return t * t * ( 3.0f - 2.0f * t );
}

inline float wSqrt( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float wExp( float x ) {
	const float cx = wClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

inline float wLog( float x ) {
	const float cx = wMax( x, 1.0e-20f );
#ifdef __METAL_VERSION__
	return metal::precise::log( cx );
#else
	return std::log( cx );
#endif
}

inline float wFloor( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::floor( x );
#else
	return std::floor( x );
#endif
}

inline float wWrapAngleRad( float rad ) {
	ORRA_WTH_NO_FP_CONTRACT
	return rad - kWeatherTwoPi * wFloor( ( rad + kWeatherPi ) * ( 1.0f / kWeatherTwoPi ) );
}

inline float wSin( float x ) {
	const float wrapped = wWrapAngleRad( x );
#ifdef __METAL_VERSION__
	return metal::precise::sin( wrapped );
#else
	return std::sin( wrapped );
#endif
}

inline float wCos( float x ) {
	const float wrapped = wWrapAngleRad( x );
#ifdef __METAL_VERSION__
	return metal::precise::cos( wrapped );
#else
	return std::cos( wrapped );
#endif
}

inline float wAtan( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::atan( x );
#else
	return std::atan( x );
#endif
}

inline float wAtan2( float y, float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

inline float wPowPos( float base, float exponent ) {
	const float b = wMax( base, 0.0f );
	if ( b <= 1.0e-20f ) {
		return exponent <= 0.0f ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

inline bool wIsFinite( float x ) {
#ifdef __METAL_VERSION__
	return ( as_type<uint32_t>( x ) & 0x7F800000u ) != 0x7F800000u;
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	return ( bits & 0x7F800000u ) != 0x7F800000u;
#endif
}

inline float wFiniteOr( float x, float fallback ) {
	return wIsFinite( x ) ? x : fallback;
}

inline uint32_t wPackUnorm16( float v01 ) {
	ORRA_WTH_NO_FP_CONTRACT
	const float clamped = wSaturate( wFiniteOr( v01, 0.0f ) );
	return static_cast<uint32_t>( wFloor( clamped * 65535.0f + 0.5f ) ) & 0xFFFFu;
}

inline float wUnpackUnorm16( uint32_t raw ) {
	return static_cast<float>( raw & 0xFFFFu ) * ( 1.0f / 65535.0f );
}

inline uint32_t wPackUnorm8( float v01 ) {
	ORRA_WTH_NO_FP_CONTRACT
	const float clamped = wSaturate( wFiniteOr( v01, 0.0f ) );
	return static_cast<uint32_t>( wFloor( clamped * 255.0f + 0.5f ) ) & 0xFFu;
}

inline float wUnpackUnorm8( uint32_t raw ) {
	return static_cast<float>( raw & 0xFFu ) * ( 1.0f / 255.0f );
}

inline uint32_t wHashU32( uint32_t x ) {
	x ^= x >> 16u;
	x *= 0x7FEB352Du;
	x ^= x >> 15u;
	x *= 0x846CA68Bu;
	x ^= x >> 16u;
	return x;
}

inline float wHashUnitSigned( uint32_t x ) {
	return static_cast<float>( wHashU32( x ) & 0x00FFFFFFu ) * ( 2.0f / 16777215.0f ) - 1.0f;
}

inline uint32_t wClampIndex( int32_t idx, uint32_t dim ) {
	if ( dim == 0u ) {
		return 0u;
	}
	if ( idx < 0 ) {
		return 0u;
	}
	const uint32_t u = static_cast<uint32_t>( idx );
	return u >= dim ? ( dim - 1u ) : u;
}

} // namespace weather_math

// ============================================================================
// Bit-Packing Accessors (Identical CPU & Metal 3.1)
// ============================================================================

inline uint32_t packShelterPorosityAndFlags( float canopyPorosity01, uint32_t shelterFlags ) {
	return weather_math::wPackUnorm16( canopyPorosity01 ) | ( ( shelterFlags & 0xFFFFu ) << 16u );
}

inline float shelterCanopyPorosity01( ShelterCellGpu c ) {
	return weather_math::wUnpackUnorm16( c.porosityAndFlags );
}

inline uint32_t shelterCellFlags( ShelterCellGpu c ) {
	return ( c.porosityAndFlags >> 16u ) & 0xFFFFu;
}

inline ShelterCellGpu makeOpenSkyShelterCell() {
	ShelterCellGpu c;
	c.topOccluderHeightM = -1.0e6f;
	c.overhangCeilingHeightM = -1.0e6f;
	c.windbreakHeightM = -1.0e6f;
	c.porosityAndFlags = packShelterPorosityAndFlags( 1.0f, kShelterNone );
	return c;
}

inline uint32_t packVortexMeta( bool active, uint32_t kind, uint32_t flags, float debrisDustLoad01 ) {
	return weather_math::wPackUnorm16( debrisDustLoad01 ) | ( ( kind & 0xFFu ) << 16u ) |
		   ( ( flags & 0x7Fu ) << 24u ) | ( active ? ( 1u << 31u ) : 0u );
}

inline bool vortexIsActive( WindVortexRecord v ) {
	return ( v.debrisKindFlagsPack & ( 1u << 31u ) ) != 0u;
}

inline uint32_t vortexKind( WindVortexRecord v ) {
	return ( v.debrisKindFlagsPack >> 16u ) & 0xFFu;
}

inline uint32_t vortexFlags( WindVortexRecord v ) {
	return ( v.debrisKindFlagsPack >> 24u ) & 0x7Fu;
}

inline float vortexDebrisLoad01( WindVortexRecord v ) {
	return weather_math::wUnpackUnorm16( v.debrisKindFlagsPack );
}

inline WindVortexRecord makeWindVortexRecord( WeatherF3 centerM, WeatherF3 axis, float coreRadiusM,
											  float maxTangentialVelMps, float updraftVelMps,
											  float pressureDeficitPa, float coreExponent,
											  float debrisDustLoad01, uint32_t kind, uint32_t flags,
											  bool active ) {
	WindVortexRecord v;
	v.centerXM = centerM.x;
	v.centerYM = centerM.y;
	v.centerZM = centerM.z;
	v.coreRadiusM = weather_math::wMax( coreRadiusM, 0.25f );
	v.axisX = axis.x;
	v.axisY = axis.y;
	v.axisZ = axis.z;
	v.maxTangentialVelMps = maxTangentialVelMps;
	v.updraftVelMps = updraftVelMps;
	v.pressureDeficitPa = weather_math::wMax( pressureDeficitPa, 0.0f );
	v.coreExponent = weather_math::wClamp( coreExponent, 0.5f, 8.0f );
	v.debrisKindFlagsPack = packVortexMeta( active, kind, flags, debrisDustLoad01 );
	return v;
}

inline float weatherSampleSkyExposure01( WeatherSample3D s ) {
	return weather_math::wUnpackUnorm16( s.exposurePorosityPack );
}

inline float weatherSampleCanopyPorosity01( WeatherSample3D s ) {
	return weather_math::wUnpackUnorm16( s.exposurePorosityPack >> 16u );
}

inline float weatherSampleWindbreakShelter01( WeatherSample3D s ) {
	return weather_math::wUnpackUnorm16( s.shelterHumidityPack );
}

inline float weatherSampleRelativeHumidity01( WeatherSample3D s ) {
	return weather_math::wUnpackUnorm16( s.shelterHumidityPack >> 16u );
}

inline float weatherSampleCloudShadow01( WeatherSample3D s ) {
	return weather_math::wUnpackUnorm16( s.opticsPack );
}

inline float weatherSampleCloudTransmittance01( WeatherSample3D s ) {
	return 1.0f - weatherSampleCloudShadow01( s );
}

inline float weatherSampleAerosolTurbidity( WeatherSample3D s ) {
	return weather_math::wUnpackUnorm16( s.opticsPack >> 16u ) * kWeatherMaxPackedTurbidity;
}

inline void packWeatherSampleChannels( ORRA_WTH_THREAD WeatherSample3D& s, float skyExposure01,
									   float canopyPorosity01, float windbreakShelter01,
									   float relativeHumidity01, float cloudShadow01,
									   float aerosolTurbidity ) {
	using namespace weather_math;
	s.exposurePorosityPack = wPackUnorm16( skyExposure01 ) | ( wPackUnorm16( canopyPorosity01 ) << 16u );
	s.shelterHumidityPack = wPackUnorm16( windbreakShelter01 ) | ( wPackUnorm16( relativeHumidity01 ) << 16u );
	const float normTurb = wSaturate( aerosolTurbidity / kWeatherMaxPackedTurbidity );
	s.opticsPack = wPackUnorm16( cloudShadow01 ) | ( wPackUnorm16( normTurb ) << 16u );
}

inline WeatherF3 couplingFogAlbedo( WeatherAtmosphereCouplingPacket p ) {
	using namespace weather_math;
	return WeatherF3{
		wUnpackUnorm8( p.fogAlbedoAndRegimePack ),
		wUnpackUnorm8( p.fogAlbedoAndRegimePack >> 8u ),
		wUnpackUnorm8( p.fogAlbedoAndRegimePack >> 16u ),
	};
}

inline uint32_t couplingFogRegime( WeatherAtmosphereCouplingPacket p ) {
	return ( p.fogAlbedoAndRegimePack >> 24u ) & 0xFFu;
}

inline float couplingCloudTypeBias01( WeatherAtmosphereCouplingPacket p ) {
	return weather_math::wUnpackUnorm16( p.cloudTypeAndVortexPack );
}

inline float couplingSuperstormVortex01( WeatherAtmosphereCouplingPacket p ) {
	return weather_math::wUnpackUnorm16( p.cloudTypeAndVortexPack >> 16u );
}

inline WeatherF2 couplingWindDirXY( WeatherAtmosphereCouplingPacket p ) {
	const float az = weather_math::wUnpackUnorm16( p.windDirAndStatePack ) * kWeatherTwoPi;
	return WeatherF2{ weather_math::wCos( az ), weather_math::wSin( az ) };
}

inline uint32_t couplingWeatherStateKind( WeatherAtmosphereCouplingPacket p ) {
	return ( p.windDirAndStatePack >> 16u ) & 0xFFu;
}

inline float couplingCloudShadow01( WeatherAtmosphereCouplingPacket p ) {
	return weather_math::wUnpackUnorm8( p.windDirAndStatePack >> 24u );
}

inline float couplingAerialExtinctionPerM( WeatherAtmosphereCouplingPacket p ) {
	return kWeatherKoschmiederConst / weather_math::wMax( p.visibilityDistanceM, 1.0f );
}

// ============================================================================
// Physical Thermodynamics & Atmosphere Helpers (Identical CPU & Metal 3.1)
// ============================================================================

// Alduchov & Eskridge (1996) Magnus-Tetens dew point [K] from temperature [K] and RH [0..1].
inline float computeDewPointKelvin( float temperatureK, float relativeHumidity01 ) {
	ORRA_WTH_NO_FP_CONTRACT
	using namespace weather_math;
	const float tK = wClamp( wFiniteOr( temperatureK, 288.15f ), 180.0f, 360.0f );
	const float tC = tK - kWeatherZeroCelsiusK;
	const float rh = wClamp( wFiniteOr( relativeHumidity01, 0.5f ), 1.0e-4f, 1.0f );
	const float a = 17.625f;
	const float b = 243.04f;
	const float denomT = wMax( b + tC, 1.0f );
	const float gamma = wLog( rh ) + ( a * tC ) / denomT;
	const float tdC = ( b * gamma ) / wMax( a - gamma, 0.25f );
	return wClamp( tdC + kWeatherZeroCelsiusK, 150.0f, tK );
}

// Ideal gas dry-air density [kg/m^3] from pressure [Pa] and temperature [K].
inline float computeAirDensityKgM3( float pressurePa, float temperatureK ) {
	ORRA_WTH_NO_FP_CONTRACT
	using namespace weather_math;
	const float p = wClamp( wFiniteOr( pressurePa, kWeatherStdAtmPa ), 10000.0f, 200000.0f );
	const float t = wClamp( wFiniteOr( temperatureK, 288.15f ), 150.0f, 400.0f );
	return wClamp( p / ( kWeatherDryAirGasConstant * t ), 0.1f, 3.0f );
}

// Diurnal radiative temperature offset [K]: peaks ~15:00 local solar time, trough ~03:00-04:00.
inline float computeDiurnalTempOffsetK( float timeOfDayHours, float diurnalAmplitudeK ) {
	ORRA_WTH_NO_FP_CONTRACT
	using namespace weather_math;
	if ( diurnalAmplitudeK <= 0.0f ) {
		return 0.0f;
	}
	const float phase = ( timeOfDayHours - 15.0f ) * ( kWeatherTwoPi / 24.0f );
	return diurnalAmplitudeK * wCos( phase );
}

// Monin-Obukhov integrated stability function psi_m(zeta), zeta = z / L_MO.
inline float computeMoninObukhovPsiM( float zeta ) {
	ORRA_WTH_NO_FP_CONTRACT
	using namespace weather_math;
	if ( wAbs( zeta ) < 1.0e-5f ) {
		return 0.0f;
	}
	if ( zeta > 0.0f ) {
		// Businger-Dyer stable boundary layer (capped to keep profile physical).
		return -4.7f * wMin( zeta, 1.0f );
	}
	// Paulson (1970) unstable convective boundary layer.
	const float zc = wMax( zeta, -2.0f );
	const float x = wPowPos( 1.0f - 16.0f * zc, 0.25f );
	return 2.0f * wLog( 0.5f * ( 1.0f + x ) ) + wLog( 0.5f * ( 1.0f + x * x ) ) - 2.0f * wAtan( x ) +
		   kWeatherHalfPi;
}

// Dimensionless Monin-Obukhov log-profile phi(z) = ln((z + z0) / z0) - psi_m(z / L).
inline float computeAblProfilePhi( float zAglM, float z0M, float invObukhovL ) {
	ORRA_WTH_NO_FP_CONTRACT
	using namespace weather_math;
	const float z = wMax( zAglM, 0.05f );
	const float z0 = wClamp( z0M, 1.0e-4f, 10.0f );
	const float raw = wLog( ( z + z0 ) / z0 ) - computeMoninObukhovPsiM( z * invObukhovL );
	return wMax( raw, 0.15f );
}

// ============================================================================
// Grid Indexing & Derived Terrain/Hollow Pass (Kernel 1 Shared Body)
// ============================================================================

inline uint32_t shelterGridIndex( uint32_t x, uint32_t y, ORRA_WTH_CONST_REF WeatherCoreUniforms& u ) {
	return y * u.shelterDimX + x;
}

inline void worldXYToShelterCoords( float worldX, float worldY, ORRA_WTH_CONST_REF WeatherCoreUniforms& u,
									ORRA_WTH_THREAD int32_t& outIx, ORRA_WTH_THREAD int32_t& outIy ) {
	ORRA_WTH_NO_FP_CONTRACT
	using namespace weather_math;
	const float invSpanX = 1.0f / wMax( u.worldSpanXM, 1.0e-4f );
	const float invSpanY = 1.0f / wMax( u.worldSpanYM, 1.0e-4f );
	const float gx = ( worldX - u.worldOriginXM ) * invSpanX * static_cast<float>( u.shelterDimX );
	const float gy = ( worldY - u.worldOriginYM ) * invSpanY * static_cast<float>( u.shelterDimY );
	outIx = static_cast<int32_t>( wFloor( gx ) );
	outIy = static_cast<int32_t>( wFloor( gy ) );
}

inline ShelterCellGpu fetchShelterCell( float worldX, float worldY,
										ORRA_WTH_DEV_PTR ShelterCellGpu* shelterCells,
										ORRA_WTH_CONST_REF WeatherCoreUniforms& u ) {
	if ( u.shelterDimX == 0u || u.shelterDimY == 0u ) {
		return makeOpenSkyShelterCell();
	}
	int32_t ix = 0;
	int32_t iy = 0;
	worldXYToShelterCoords( worldX, worldY, u, ix, iy );
	const uint32_t cx = weather_math::wClampIndex( ix, u.shelterDimX );
	const uint32_t cy = weather_math::wClampIndex( iy, u.shelterDimY );
	return shelterCells[shelterGridIndex( cx, cy, u )];
}

inline float fetchTerrainHeightM( float worldX, float worldY, ORRA_WTH_DEV_PTR float* terrainHeights,
								  ORRA_WTH_CONST_REF WeatherCoreUniforms& u ) {
	if ( u.shelterDimX == 0u || u.shelterDimY == 0u ) {
		return u.worldOriginZM;
	}
	int32_t ix = 0;
	int32_t iy = 0;
	worldXYToShelterCoords( worldX, worldY, u, ix, iy );
	const uint32_t cx = weather_math::wClampIndex( ix, u.shelterDimX );
	const uint32_t cy = weather_math::wClampIndex( iy, u.shelterDimY );
	return terrainHeights[shelterGridIndex( cx, cy, u )];
}

inline ShelterAuxCellGpu fetchShelterAuxCell( float worldX, float worldY,
											  ORRA_WTH_DEV_PTR ShelterAuxCellGpu* shelterAux,
											  ORRA_WTH_CONST_REF WeatherCoreUniforms& u ) {
	if ( u.shelterDimX == 0u || u.shelterDimY == 0u ) {
		ShelterAuxCellGpu z;
		z.terrainGradX = 0.0f;
		z.terrainGradY = 0.0f;
		z.hollowDepthM = 0.0f;
		z.ridgeExcessM = 0.0f;
		return z;
	}
	int32_t ix = 0;
	int32_t iy = 0;
	worldXYToShelterCoords( worldX, worldY, u, ix, iy );
	const uint32_t cx = weather_math::wClampIndex( ix, u.shelterDimX );
	const uint32_t cy = weather_math::wClampIndex( iy, u.shelterDimY );
	return shelterAux[shelterGridIndex( cx, cy, u )];
}

// Kernel 1 single-cell evaluator: terrain slope gradient + multi-radius valley hollow / ridge metric.
inline ShelterAuxCellGpu evalShelterAuxCell( uint32_t x, uint32_t y, ORRA_WTH_DEV_PTR float* terrainHeights,
											 ORRA_WTH_CONST_REF WeatherCoreUniforms& u ) {
	ORRA_WTH_NO_FP_CONTRACT
	using namespace weather_math;
	ShelterAuxCellGpu out;
	out.terrainGradX = 0.0f;
	out.terrainGradY = 0.0f;
	out.hollowDepthM = 0.0f;
	out.ridgeExcessM = 0.0f;
	if ( u.shelterDimX == 0u || u.shelterDimY == 0u ) {
		return out;
	}
	const float cellDx = u.worldSpanXM / wMax( static_cast<float>( u.shelterDimX ), 1.0f );
	const float cellDy = u.worldSpanYM / wMax( static_cast<float>( u.shelterDimY ), 1.0f );

	const uint32_t xL = x > 0u ? ( x - 1u ) : 0u;
	const uint32_t xR = ( x + 1u < u.shelterDimX ) ? ( x + 1u ) : ( u.shelterDimX - 1u );
	const uint32_t yD = y > 0u ? ( y - 1u ) : 0u;
	const uint32_t yU = ( y + 1u < u.shelterDimY ) ? ( y + 1u ) : ( u.shelterDimY - 1u );

	const float hC = terrainHeights[shelterGridIndex( x, y, u )];
	const float hL = terrainHeights[shelterGridIndex( xL, y, u )];
	const float hR = terrainHeights[shelterGridIndex( xR, y, u )];
	const float hD = terrainHeights[shelterGridIndex( x, yD, u )];
	const float hU = terrainHeights[shelterGridIndex( x, yU, u )];

	const float spanX = static_cast<float>( xR - xL ) * cellDx;
	const float spanY = static_cast<float>( yU - yD ) * cellDy;
	out.terrainGradX = ( spanX > 1.0e-5f ) ? ( ( hR - hL ) / spanX ) : 0.0f;
	out.terrainGradY = ( spanY > 1.0e-5f ) ? ( ( hU - hD ) / spanY ) : 0.0f;

	// Multi-scale surrounding ring mean elevation to detect terrain hollows (valleys) vs ridges.
	float ringSum = 0.0f;
	float ringCount = 0.0f;
	const int32_t ix = static_cast<int32_t>( x );
	const int32_t iy = static_cast<int32_t>( y );
	const int32_t radii[3] = { 4, 12, 24 };
	for ( int rIdx = 0; rIdx < 3; ++rIdx ) {
		const int32_t rad = radii[rIdx];
		const int32_t dxs[8] = { rad, -rad, 0, 0, rad, -rad, rad, -rad };
		const int32_t dys[8] = { 0, 0, rad, -rad, rad, rad, -rad, -rad };
		for ( int k = 0; k < 8; ++k ) {
			const uint32_t sx = wClampIndex( ix + dxs[k], u.shelterDimX );
			const uint32_t sy = wClampIndex( iy + dys[k], u.shelterDimY );
			ringSum += terrainHeights[shelterGridIndex( sx, sy, u )];
			ringCount += 1.0f;
		}
	}
	const float ringMean = ( ringCount > 0.0f ) ? ( ringSum / ringCount ) : hC;
	out.hollowDepthM = wMax( 0.0f, ringMean - hC );
	out.ridgeExcessM = wMax( 0.0f, hC - ringMean );
	return out;
}

// ============================================================================
// 3D Shelter, Wind-Slanted Rain-Shadow, Canopy Porosity & Leeward Windbreak
// ============================================================================

struct ShelterEvalResult {
	float skyExposure01;
	float canopyPorosity01;
	float windbreakShelter01;
	float localCanopyAtten;
	uint32_t localFlags;
	bool indoorEnclosed;
};

inline ShelterEvalResult evalShelterAndWindbreak3D( WeatherF3 worldPosM, WeatherF2 localWindXY,
													float precipFallSpeedMps,
													ORRA_WTH_DEV_PTR ShelterCellGpu* shelterCells,
													ORRA_WTH_DEV_PTR float* terrainHeights,
													ORRA_WTH_CONST_REF WeatherCoreUniforms& u ) {
	ORRA_WTH_NO_FP_CONTRACT
	using namespace weather_math;
	ShelterEvalResult res;
	res.skyExposure01 = 1.0f;
	res.canopyPorosity01 = 1.0f;
	res.windbreakShelter01 = 0.0f;
	res.localCanopyAtten = 1.0f;
	res.localFlags = kShelterNone;
	res.indoorEnclosed = false;

	if ( ( u.flags & kWeatherFlagShelterRainShadow ) == 0u || u.shelterDimX == 0u || u.shelterDimY == 0u ) {
		return res;
	}

	const ShelterCellGpu localCell = fetchShelterCell( worldPosM.x, worldPosM.y, shelterCells, u );
	const uint32_t localFlags = shelterCellFlags( localCell );
	const float localPorosity = shelterCanopyPorosity01( localCell );
	res.localFlags = localFlags;

	// Track canopy porosity directly overhead for foliage queries and wind attenuation.
	if ( ( localFlags & kShelterHasCanopy ) != 0u && worldPosM.z <= localCell.topOccluderHeightM ) {
		res.canopyPorosity01 = localPorosity;
		res.localCanopyAtten = 1.0f - u.canopyWindAttenuation * ( 1.0f - localPorosity );
	}

	// Enclosed indoor spaces are fully sheltered from precipitation, wind, vortices and dust.
	if ( ( localFlags & kShelterIndoorEnclosed ) != 0u && worldPosM.z <= localCell.topOccluderHeightM ) {
		res.skyExposure01 = 0.0f;
		res.windbreakShelter01 = 1.0f;
		res.localCanopyAtten = 0.0f;
		res.indoorEnclosed = true;
		return res;
	}

	// 1. Angle-dependent wind-slanted rain-shadow raymarch along incoming trajectory:
	//    d_up = (-wx / v_fall, -wy / v_fall, +1.0), exact angle theta = atan(|v_wind| / v_fall).
	const float vFall = wMax( precipFallSpeedMps, 0.25f );
	const float windMagH = wSqrt( localWindXY.x * localWindXY.x + localWindXY.y * localWindXY.y );
	float skyTrans = 1.0f;
	bool blockedSolid = false;

	if ( windMagH <= 1.0e-4f ) {
		if ( ( localFlags & kShelterHasRoof ) != 0u && worldPosM.z <= localCell.topOccluderHeightM ) {
			blockedSolid = true;
		} else if ( ( localFlags & kShelterHasCanopy ) != 0u && worldPosM.z <= localCell.topOccluderHeightM ) {
			skyTrans = wMin( skyTrans, localPorosity );
		}
	} else {
		float slopeX = -localWindXY.x / vFall;
		float slopeY = -localWindXY.y / vFall;
		const float rawSlopeLen = wSqrt( slopeX * slopeX + slopeY * slopeY );
		const float maxSlope = 8.0f;
		if ( rawSlopeLen > maxSlope ) {
			const float sc = maxSlope / rawSlopeLen;
			slopeX *= sc;
			slopeY *= sc;
		}
		const float slopeLen = wMin( rawSlopeLen, maxSlope );
		const float dirX = slopeX / wMax( slopeLen, 1.0e-5f );
		const float dirY = slopeY / wMax( slopeLen, 1.0e-5f );

		// Analytical exact ceiling-plane crossing test for local overhang / doorway intrusion.
		if ( ( ( localFlags & kShelterHasRoof ) != 0u || ( localFlags & kShelterHasCanopy ) != 0u ) &&
			 worldPosM.z <= localCell.topOccluderHeightM ) {
			const float zPlane = wMax( worldPosM.z, localCell.overhangCeilingHeightM );
			const float dzPlane = zPlane - worldPosM.z;
			const float hitX = worldPosM.x + slopeX * dzPlane;
			const float hitY = worldPosM.y + slopeY * dzPlane;
			const ShelterCellGpu hitCell = fetchShelterCell( hitX, hitY, shelterCells, u );
			const uint32_t hitFlags = shelterCellFlags( hitCell );
			if ( ( hitFlags & kShelterHasRoof ) != 0u && zPlane <= hitCell.topOccluderHeightM + 1.0e-3f &&
				 zPlane >= hitCell.overhangCeilingHeightM - 1.0e-3f ) {
				blockedSolid = true;
			} else if ( ( hitFlags & kShelterHasCanopy ) != 0u &&
						zPlane <= hitCell.topOccluderHeightM + 1.0e-3f &&
						zPlane >= hitCell.overhangCeilingHeightM - 1.0e-3f ) {
				skyTrans = wMin( skyTrans, shelterCanopyPorosity01( hitCell ) );
			}
		}

		// Bounded upwind slanted raymarch catching upwind walls, overhangs, roofs & canopies.
		if ( !blockedSolid ) {
			const float ds = 0.5f * wMax( u.shelterCellSizeM, 0.25f );
			const float domainTopZ = u.worldOriginZM + u.worldSpanZM;
			const float maxVertSpanM = wMax( wMin( domainTopZ - worldPosM.z, 32.0f ), 8.0f );
			const float maxHorizReachM =
				wMin( maxVertSpanM * slopeLen, wMax( u.worldSpanXM, u.worldSpanYM ) * 0.25f );
			const int rawSteps = static_cast<int>( wFloor( maxHorizReachM / ds ) ) + 2;
			const int maxSteps = ( rawSteps < 24 ) ? 24 : ( ( rawSteps > 96 ) ? 96 : rawSteps );
			float prevDistH = 0.0f;
			for ( int step = 1; step <= maxSteps; ++step ) {
				const float distH = static_cast<float>( step ) * ds;
				const float zPrev = worldPosM.z + prevDistH / wMax( slopeLen, 1.0e-4f );
				const float zCurr = worldPosM.z + distH / wMax( slopeLen, 1.0e-4f );
				if ( zPrev > domainTopZ ) {
					break;
				}
				const float sx = worldPosM.x + dirX * distH;
				const float sy = worldPosM.y + dirY * distH;
				const ShelterCellGpu c = fetchShelterCell( sx, sy, shelterCells, u );
				const uint32_t cf = shelterCellFlags( c );
				const float tz = fetchTerrainHeightM( sx, sy, terrainHeights, u );

				// Check exact ray height zCurr at the wall sample point (sx, sy), not zPrev!
				if ( ( cf & kShelterHasWindbreak ) != 0u && c.windbreakHeightM > tz + 0.05f &&
					 zCurr <= c.windbreakHeightM ) {
					blockedSolid = true;
					break;
				}
				if ( ( cf & kShelterHasRoof ) != 0u && zCurr >= c.overhangCeilingHeightM &&
					 zPrev <= c.topOccluderHeightM ) {
					// Refine crossing at overhang plane to keep doorway geometry exact.
					const float zCross = wClamp( c.overhangCeilingHeightM, zPrev, zCurr );
					const float dzCross = zCross - worldPosM.z;
					const ShelterCellGpu cRef = fetchShelterCell( worldPosM.x + slopeX * dzCross,
																  worldPosM.y + slopeY * dzCross,
																  shelterCells, u );
					if ( ( shelterCellFlags( cRef ) & kShelterHasRoof ) != 0u &&
						 zCross <= cRef.topOccluderHeightM + 1.0e-3f ) {
						blockedSolid = true;
						break;
					}
				}
				if ( ( cf & kShelterHasCanopy ) != 0u && zCurr >= c.overhangCeilingHeightM &&
					 zPrev <= c.topOccluderHeightM ) {
					skyTrans = wMin( skyTrans, shelterCanopyPorosity01( c ) );
				}
				prevDistH = distH;
			}
		}
	}

	res.skyExposure01 = blockedSolid ? 0.0f : wSaturate( skyTrans );

	// 2. Leeward windbreak shadow cone (upwind search along -windDir up to windbreakConeLengthRatio * H).
	if ( windMagH > 1.0e-4f && u.windbreakConeLengthRatio > 0.1f ) {
		const float upX = -localWindXY.x / windMagH;
		const float upY = -localWindXY.y / windMagH;
		const float stepM = wMax( u.shelterCellSizeM, 0.5f );
		float maxShelter = 0.0f;
		// Check 24 upwind steps (adaptive step widens slightly for long cones while resolving near walls).
		for ( int s = 1; s <= 24; ++s ) {
			const float dist = ( s <= 12 ) ? ( static_cast<float>( s ) * stepM )
										   : ( 12.0f * stepM + static_cast<float>( s - 12 ) * ( 2.5f * stepM ) );
			const float ux = worldPosM.x + upX * dist;
			const float uy = worldPosM.y + upY * dist;
			const ShelterCellGpu c = fetchShelterCell( ux, uy, shelterCells, u );
			const uint32_t cf = shelterCellFlags( c );
			if ( ( cf & kShelterHasWindbreak ) == 0u ) {
				continue;
			}
			const float tz = fetchTerrainHeightM( ux, uy, terrainHeights, u );
			const float hObs = c.windbreakHeightM - tz;
			if ( hObs <= 0.25f ) {
				continue;
			}
			const float coneLen = u.windbreakConeLengthRatio * hObs;
			if ( dist >= coneLen ) {
				continue;
			}
			const float coneFrac = 1.0f - dist / wMax( coneLen, 1.0e-4f );
			const float coneTopZ = tz + hObs * coneFrac;
			if ( worldPosM.z < coneTopZ ) {
				const float vFrac = wSaturate( ( coneTopZ - worldPosM.z ) / wMax( 0.45f * hObs, 0.25f ) );
				const float opacity =
					( ( cf & kShelterHasCanopy ) != 0u ) ? ( 1.0f - 0.6f * shelterCanopyPorosity01( c ) ) : 1.0f;
				const float sh = wSaturate( coneFrac * vFrac * opacity );
				maxShelter = wMax( maxShelter, sh );
			}
		}
		res.windbreakShelter01 = maxShelter;
	}

	return res;
}

// ============================================================================
// Divergence-Free Multi-Octave von Karman / Dryden Curl Gust Turbulence
// ============================================================================

inline WeatherF3 evalVonKarmanCurlGustAdvected( WeatherF3 worldPosM, WeatherF3 meanWindMps,
												WeatherF2 advectedOffsetXYM, float integralLengthM,
												float gustScale, uint32_t seed ) {
	ORRA_WTH_NO_FP_CONTRACT
	using namespace weather_math;
	if ( gustScale <= 1.0e-5f || integralLengthM <= 0.25f ) {
		return WeatherF3{ 0.0f, 0.0f, 0.0f };
	}
	const float speedMean = wSqrt( meanWindMps.x * meanWindMps.x + meanWindMps.y * meanWindMps.y +
								   meanWindMps.z * meanWindMps.z );
	const float sigma = gustScale * ( speedMean + 0.5f );

	// Taylor's frozen turbulence advection using spatially-uniform integrated synoptic wind displacement:
	// q = p - (advectedOffsetXY, 0), preserving exact Jacobian dq/dp === I (zero d(meanWind)/dz pollution
	// so div(curl(Psi)) === 0 strictly holds even on Day 1+).
	const float qx = worldPosM.x - advectedOffsetXYM.x;
	const float qy = worldPosM.y - advectedOffsetXYM.y;
	const float qz = worldPosM.z;

	const float kBase = kWeatherTwoPi / wMax( integralLengthM, 1.0f );
	// 3 spectral octaves with von Karman inertial subrange amplitude k^(-5/6) -> E(k) ~ k^(-5/3).
	const float octFreq[3] = { 1.0f, 2.2f, 5.0f };
	const float octAmp[3] = { 0.62f, 0.32f, 0.16f };

	// Exact analytical curl of Fourier vector potential Psi_m = a_m * sin(k_m . q + phi_m):
	//   curl(Psi_m) = (k_m x a_m) * cos(k_m . q + phi_m), identically divergence-free (div === 0)!
	WeatherF3 gust{ 0.0f, 0.0f, 0.0f };
	for ( uint32_t oct = 0u; oct < 3u; ++oct ) {
		const float kScale = kBase * octFreq[oct];
		const float amp = sigma * octAmp[oct];
		for ( uint32_t mode = 0u; mode < 2u; ++mode ) {
			const uint32_t hBase = seed * 747796405u + oct * 2891336453u + mode * 1664525u + 1013904223u;
			float kx = wHashUnitSigned( hBase + 1u );
			float ky = wHashUnitSigned( hBase + 2u );
			float kz = wHashUnitSigned( hBase + 3u );
			const float kLen = wMax( wSqrt( kx * kx + ky * ky + kz * kz ), 0.1f );
			kx = ( kx / kLen ) * kScale;
			ky = ( ky / kLen ) * kScale;
			kz = ( kz / kLen ) * kScale;

			// Bias vector potential toward vertical axis before curl so vertical fluctuations are
			// naturally boundary-layer damped while preserving exact div(curl(Psi)) === 0.
			const float ax = wHashUnitSigned( hBase + 4u ) * 0.45f;
			const float ay = wHashUnitSigned( hBase + 5u ) * 0.45f;
			const float az = wHashUnitSigned( hBase + 6u );
			const float phi = wHashUnitSigned( hBase + 7u ) * kWeatherPi;

			// Cross product c = k_hat x a (normalized so velocity amplitude equals amp).
			const float cx = ( ky * az - kz * ay ) / wMax( kScale, 1.0e-5f );
			const float cy = ( kz * ax - kx * az ) / wMax( kScale, 1.0e-5f );
			const float cz = ( kx * ay - ky * ax ) / wMax( kScale, 1.0e-5f );
			const float cLen = wMax( wSqrt( cx * cx + cy * cy + cz * cz ), 1.0e-4f );
			const float invC = amp / cLen;

			const float phase = kx * qx + ky * qy + kz * qz + phi;
			const float cPhase = wCos( phase );
			gust.x += ( cx * invC ) * cPhase;
			gust.y += ( cy * invC ) * cPhase;
			gust.z += ( cz * invC ) * cPhase;
		}
	}
	return gust;
}

inline WeatherF3 evalVonKarmanCurlGust( WeatherF3 worldPosM, WeatherF3 meanWindMps, float timeSec,
										float integralLengthM, float gustScale, uint32_t seed ) {
	ORRA_WTH_NO_FP_CONTRACT
	return evalVonKarmanCurlGustAdvected(
		worldPosM, meanWindMps, WeatherF2{ meanWindMps.x * timeSec, meanWindMps.y * timeSec },
		integralLengthM, gustScale, seed );
}

// ============================================================================
// Exact Rankine / Burgers-Rott Vortex & Cyclostrophic Pressure Evaluator
// ============================================================================

struct VortexContribution {
	WeatherF3 velocityMps;
	float pressureDeficitPa;
	float debrisDensityKgM3;
	float vorticityMagPerS;
};

inline VortexContribution evalVortices3D( WeatherF3 worldPosM, float airDensityKgM3,
										  ORRA_WTH_DEV_PTR WindVortexRecord* vortices,
										  ORRA_WTH_CONST_REF WeatherCoreUniforms& u ) {
	ORRA_WTH_NO_FP_CONTRACT
	using namespace weather_math;
	VortexContribution acc;
	acc.velocityMps = WeatherF3{ 0.0f, 0.0f, 0.0f };
	acc.pressureDeficitPa = 0.0f;
	acc.debrisDensityKgM3 = 0.0f;
	acc.vorticityMagPerS = 0.0f;

	if ( ( u.flags & kWeatherFlagVortices ) == 0u || u.vortexCount == 0u ) {
		return acc;
	}

	for ( uint32_t i = 0u; i < u.vortexCount; ++i ) {
		const WindVortexRecord v = vortices[i];
		if ( !vortexIsActive( v ) || v.coreRadiusM <= 1.0e-3f ) {
			continue;
		}
		const float axLen = wSqrt( v.axisX * v.axisX + v.axisY * v.axisY + v.axisZ * v.axisZ );
		const float ax = ( axLen > 1.0e-5f ) ? ( v.axisX / axLen ) : 0.0f;
		const float ay = ( axLen > 1.0e-5f ) ? ( v.axisY / axLen ) : 0.0f;
		const float az = ( axLen > 1.0e-5f ) ? ( v.axisZ / axLen ) : 1.0f;

		const float rx = worldPosM.x - v.centerXM;
		const float ry = worldPosM.y - v.centerYM;
		const float rz = worldPosM.z - v.centerZM;

		const float zAxial = rx * ax + ry * ay + rz * az;
		const float px = rx - zAxial * ax;
		const float py = ry - zAxial * ay;
		const float pz = rz - zAxial * az;
		const float r = wSqrt( px * px + py * py + pz * pz );
		const float rc = wMax( v.coreRadiusM, 0.25f );
		const float x = r / rc;

		const uint32_t kind = vortexKind( v );
		const uint32_t vFlags = vortexFlags( v );

		// Smooth axial envelope (exact 1.0 at zAxial == 0).
		const float topScale = ( kind == kVortexDustDevil ) ? ( 8.0f * rc ) : ( 16.0f * rc );
		float envZ = 1.0f;
		if ( zAxial >= 0.0f ) {
			const float zn = zAxial / wMax( topScale, 1.0f );
			envZ = wExp( -zn * zn );
		} else {
			const float zn = zAxial / wMax( rc, 1.0f );
			envZ = wExp( -zn * zn );
		}
		if ( envZ < 1.0e-5f ) {
			continue;
		}

		const float pExp = wClamp( v.coreExponent, 0.5f, 8.0f );
		float vTheta = 0.0f;
		if ( ( vFlags & kVortexFlagRankineVatistas ) != 0u ) {
			// Generalized Rankine-Vatistas vortex: exact peak v_theta(R_c) == v_max.
			const float x2p = wPowPos( x, 2.0f * pExp );
			const float denom = wPowPos( 0.5f * ( 1.0f + x2p ), 1.0f / pExp );
			vTheta = v.maxTangentialVelMps * ( x / wMax( denom, 1.0e-5f ) );
		} else {
			// Exact Burgers-Rott tangential profile (exact peak v_theta(R_c) == v_max at x == 1).
			if ( x < 1.0e-4f ) {
				vTheta = v.maxTangentialVelMps * kWeatherBurgersRottInvNorm * kWeatherBurgersRottAlpha *
						 wPowPos( x, pExp );
			} else {
				const float x2p = wPowPos( x, 2.0f * pExp );
				const float xp = wPowPos( x, pExp );
				vTheta = v.maxTangentialVelMps * kWeatherBurgersRottInvNorm *
						 ( ( 1.0f - wExp( -kWeatherBurgersRottAlpha * x2p ) ) / wMax( xp, 1.0e-5f ) );
			}
		}

		const float spinSign = ( ( vFlags & kVortexFlagAnticyclonic ) != 0u ) ? -1.0f : 1.0f;
		const float vThetaSigned = vTheta * spinSign * envZ;

		// Radial unit vector rHat and tangential unit vector tHat = axis x rHat.
		float rHatX = 0.0f;
		float rHatY = 0.0f;
		float rHatZ = 0.0f;
		float tHatX = 0.0f;
		float tHatY = 0.0f;
		float tHatZ = 0.0f;
		if ( r > 1.0e-5f ) {
			const float invR = 1.0f / r;
			rHatX = px * invR;
			rHatY = py * invR;
			rHatZ = pz * invR;
			tHatX = ay * rHatZ - az * rHatY;
			tHatY = az * rHatX - ax * rHatZ;
			tHatZ = ax * rHatY - ay * rHatX;
		}

		float vAxial = 0.0f;
		float vRadial = 0.0f;
		if ( kind == kVortexMicroburst ) {
			// Microburst: intense core downdraft + radial ground wall-jet outflow peaking near r = R_c.
			vAxial = v.updraftVelMps * wExp( -x * x ) * envZ;
			const float groundJet = wExp( -( zAxial / wMax( rc, 1.0f ) ) * ( zAxial / wMax( rc, 1.0f ) ) );
			vRadial = wAbs( v.updraftVelMps ) * ( 2.0f * x / ( 1.0f + x * x * x ) ) * groundJet;
		} else {
			// Tornado / dust devil / waterspout: core/eyewall updraft + low-level converging inflow.
			vAxial = ( v.updraftVelMps / ( 1.0f + x * x ) ) * envZ;
			const float inflowHeight = wExp( -wMax( zAxial, 0.0f ) / wMax( 2.0f * rc, 1.0f ) );
			vRadial = -0.18f * vTheta * inflowHeight * envZ;
		}

		acc.velocityMps.x += tHatX * vThetaSigned + rHatX * vRadial + ax * vAxial;
		acc.velocityMps.y += tHatY * vThetaSigned + rHatY * vRadial + ay * vAxial;
		acc.velocityMps.z += tHatZ * vThetaSigned + rHatZ * vRadial + az * vAxial;

		// Cyclostrophic core pressure deficit: DeltaP(0) = -rho * v_max^2 (or explicit deficit).
		const float cyclostrophicPeak =
			( v.pressureDeficitPa > 0.0f ) ? v.pressureDeficitPa
										   : ( airDensityKgM3 * v.maxTangentialVelMps * v.maxTangentialVelMps );
		const float pProfile = 1.0f / ( 1.0f + x * x );
		acc.pressureDeficitPa -= cyclostrophicPeak * pProfile * envZ;

		// Debris & dust funnel density concentrated around core/eyewall.
		const float dLoad = vortexDebrisLoad01( v ) * u.vortexDebrisDensityScaleKgM3;
		if ( dLoad > 0.0f ) {
			const float eyewallRing = ( 2.0f * x ) / ( 1.0f + x * x * x );
			acc.debrisDensityKgM3 += dLoad * ( eyewallRing + 0.35f * pProfile ) * envZ;
		}

		acc.vorticityMagPerS += ( 2.0f * wAbs( v.maxTangentialVelMps ) / rc ) * wExp( -x * x ) * envZ;
	}

	return acc;
}

// ============================================================================
// Venturi Canyon Channeling Helper
// ============================================================================

inline float evalVenturiSpeedupFactor( WeatherF3 worldPosM, WeatherF2 windXY,
									   ORRA_WTH_DEV_PTR ShelterCellGpu* shelterCells,
									   ORRA_WTH_CONST_REF WeatherCoreUniforms& u ) {
	ORRA_WTH_NO_FP_CONTRACT
	using namespace weather_math;
	if ( ( u.flags & kWeatherFlagObstacleDeflection ) == 0u || u.venturiSpeedupGain <= 1.0e-5f ||
		 u.shelterDimX == 0u || u.shelterDimY == 0u ) {
		return 1.0f;
	}
	const float speed = wSqrt( windXY.x * windXY.x + windXY.y * windXY.y );
	if ( speed <= 1.0e-3f ) {
		return 1.0f;
	}
	// Lateral unit normal perpendicular to mean horizontal wind.
	const float perpX = -windXY.y / speed;
	const float perpY = windXY.x / speed;
	const float stepM = wMax( u.shelterCellSizeM, 0.5f );

	float leftBlock = 0.0f;
	float rightBlock = 0.0f;
	for ( int k = 1; k <= 5; ++k ) {
		const float offset = static_cast<float>( k ) * stepM;
		const float prox = 1.0f - ( static_cast<float>( k - 1 ) * 0.18f );

		const ShelterCellGpu cL =
			fetchShelterCell( worldPosM.x + perpX * offset, worldPosM.y + perpY * offset, shelterCells, u );
		if ( ( shelterCellFlags( cL ) & kShelterHasWindbreak ) != 0u && cL.windbreakHeightM > worldPosM.z ) {
			const float vFactor = wSaturate( ( cL.windbreakHeightM - worldPosM.z ) / 2.0f );
			leftBlock = wMax( leftBlock, prox * vFactor );
		}
		const ShelterCellGpu cR =
			fetchShelterCell( worldPosM.x - perpX * offset, worldPosM.y - perpY * offset, shelterCells, u );
		if ( ( shelterCellFlags( cR ) & kShelterHasWindbreak ) != 0u && cR.windbreakHeightM > worldPosM.z ) {
			const float vFactor = wSaturate( ( cR.windbreakHeightM - worldPosM.z ) / 2.0f );
			rightBlock = wMax( rightBlock, prox * vFactor );
		}
	}
	// True Venturi constriction requires bounding walls on BOTH flanks of the flow corridor.
	const float canyonConstriction = wMin( leftBlock, rightBlock );
	return 1.0f + u.venturiSpeedupGain * canyonConstriction;
}

// ============================================================================
// Beer-Lambert Cloud Shadow Modulation (God-Rays & Cloud Footprints)
// ============================================================================

inline float evalCloudShadow01( WeatherF3 worldPosM, ORRA_WTH_CONST_REF WeatherCoreUniforms& u ) {
	ORRA_WTH_NO_FP_CONTRACT
	using namespace weather_math;
	if ( ( u.flags & kWeatherFlagCloudShadow ) == 0u || u.cloudCoverage01 <= 1.0e-4f ||
		 u.cloudOpticalDepthMax <= 1.0e-4f ) {
		return 0.0f;
	}
	const float cov = wSaturate( u.cloudCoverage01 );
	const float sunZ = wMax( u.sunDirZ, 0.08f );
	const float cloudBaseM = 1500.0f;
	const float tProj = wMax( 0.0f, ( cloudBaseM - worldPosM.z ) / sunZ );
	const float sx = worldPosM.x + u.sunDirX * tProj - u.advectedWindOffsetXM;
	const float sy = worldPosM.y + u.sunDirY * tProj - u.advectedWindOffsetYM;

	const float seedShift = static_cast<float>( u.weatherSeed & 0x3FFu ) * 0.137f;
	const float k1 = 0.012f;
	const float k2 = 0.029f;
	const float w1 = 0.5f + 0.5f * ( wSin( sx * k1 + seedShift ) * wCos( sy * k1 * 0.87f - seedShift ) );
	const float w2 = 0.5f + 0.5f * wSin( ( sx * 0.73f - sy * 0.68f ) * k2 + 1.3f * seedShift );
	const float field = wSaturate( 0.68f * w1 + 0.32f * w2 );

	// Broken cumulus produces crisp alternating sunlit gaps & cloud shadows; overcast stratus
	// closes in continuously only above ~68% coverage so broken clouds preserve clear god-ray gaps!
	const float brokenDensity = wSaturate( ( field - ( 1.0f - cov ) ) / wMax( cov, 0.05f ) );
	const float overcastFloor = wSmoothstep( 0.68f, 0.96f, cov ) * ( cov * cov );
	const float effDensity = wMax( brokenDensity, overcastFloor );
	const float opticalDepth = u.cloudOpticalDepthMax * effDensity * cov;
	const float transmittance = wExp( -opticalDepth );
	return wSaturate( 1.0f - transmittance );
}

// ============================================================================
// Unified 3D Weather Sample Evaluator (Identical CPU & Metal 3.1 Single Source)
// ============================================================================

inline WeatherSample3D evaluateWeatherSample3D( WeatherF3 worldPosM,
												ORRA_WTH_DEV_PTR ShelterCellGpu* shelterCells,
												ORRA_WTH_DEV_PTR float* terrainHeights,
												ORRA_WTH_DEV_PTR ShelterAuxCellGpu* shelterAux,
												ORRA_WTH_DEV_PTR WindVortexRecord* vortices,
												ORRA_WTH_DEV_PTR MicroclimateZone* zones,
												ORRA_WTH_CONST_REF WeatherCoreUniforms& u ) {
	ORRA_WTH_NO_FP_CONTRACT
	using namespace weather_math;

	const float terrainZ = fetchTerrainHeightM( worldPosM.x, worldPosM.y, terrainHeights, u );
	const ShelterAuxCellGpu aux = fetchShelterAuxCell( worldPosM.x, worldPosM.y, shelterAux, u );
	const float zAgl = wMax( worldPosM.z - terrainZ, 0.05f );

	// 1. Evaluate overlapping MicroclimateZones.
	float mcWeightSum = 0.0f;
	float mcTempOffset = 0.0f;
	float mcHumidityOffset = 0.0f;
	float mcWindAttenSum = 0.0f;
	float mcPrecipMultSum = 0.0f;
	float mcFogScaleSum = 0.0f;
	uint32_t activeFogRegime = u.globalFogRegime;
	uint32_t bestFogPriority = 0u;
	bool fogOverridden = false;

	for ( uint32_t i = 0u; i < u.microclimateCount; ++i ) {
		const MicroclimateZone z = zones[i];
		if ( ( z.flags & kMicroclimateFlagActive ) == 0u || z.blendWeight01 <= 1.0e-5f ) {
			continue;
		}
		const float dx = worldPosM.x - z.centerXM;
		const float dy = worldPosM.y - z.centerYM;
		const float distH = wSqrt( dx * dx + dy * dy );
		const float rIn = wMax( z.radiusM, 0.1f );
		const float falloff = wMax( z.falloffWidthM, 0.1f );
		const float wRad = 1.0f - wSmoothstep( rIn, rIn + falloff, distH );
		if ( wRad <= 1.0e-5f ) {
			continue;
		}
		const float altMargin = wMax( 0.25f * falloff, 1.0f );
		const float wAltLo = wSmoothstep( z.minAltitudeM - altMargin, z.minAltitudeM, worldPosM.z );
		const float wAltHi = 1.0f - wSmoothstep( z.maxAltitudeM, z.maxAltitudeM + altMargin, worldPosM.z );
		const float w = wRad * wAltLo * wAltHi * wSaturate( z.blendWeight01 );
		if ( w <= 1.0e-5f ) {
			continue;
		}
		mcWeightSum += w;
		mcTempOffset += z.tempOffsetK * w;
		mcHumidityOffset += z.humidityOffset * w;
		mcWindAttenSum += z.windAttenuation * w;
		mcPrecipMultSum += z.precipMultiplier * w;
		mcFogScaleSum += z.fogDensityScale * w;

		if ( ( z.flags & kMicroclimateFlagOverrideFogRegime ) != 0u && w >= 0.25f ) {
			if ( !fogOverridden || z.priority >= bestFogPriority ) {
				activeFogRegime = z.fogRegime;
				bestFogPriority = z.priority;
				fogOverridden = true;
			}
		}
	}

	const float blendT = wSaturate( mcWeightSum );
	const float invW = ( mcWeightSum > 1.0e-5f ) ? ( 1.0f / mcWeightSum ) : 0.0f;
	const float effTempOffset = ( mcWeightSum > 1.0e-5f ) ? ( mcTempOffset * invW * blendT ) : 0.0f;
	const float effHumOffset = ( mcWeightSum > 1.0e-5f ) ? ( mcHumidityOffset * invW * blendT ) : 0.0f;
	const float effWindMult = ( mcWeightSum > 1.0e-5f ) ? wMix( 1.0f, mcWindAttenSum * invW, blendT ) : 1.0f;
	const float effPrecipMult = ( mcWeightSum > 1.0e-5f ) ? wMix( 1.0f, mcPrecipMultSum * invW, blendT ) : 1.0f;
	const float effFogScale = ( mcWeightSum > 1.0e-5f ) ? wMix( 1.0f, mcFogScaleSum * invW, blendT ) : 1.0f;

	// 2. Local Temperature, Pressure, Dew Point & Air Density.
	const float diurnalOffset =
		( ( u.flags & kWeatherFlagDiurnalCycle ) != 0u )
			? computeDiurnalTempOffsetK( u.timeOfDayHours, u.diurnalTempAmplitudeK )
			: 0.0f;
	// Nocturnal cold-air drainage deepens cooling inside terrain hollows.
	const float hollowColdPoolK =
		( activeFogRegime == kFogRegimeRadiationValleyFog ) ? ( -0.06f * wMin( aux.hollowDepthM, 30.0f ) ) : 0.0f;
	const float altAboveOrigin = worldPosM.z - u.worldOriginZM;
	const float temperatureK = wClamp(
		u.synopticTempK + diurnalOffset - u.environmentalLapseRateKPerM * altAboveOrigin + effTempOffset +
			hollowColdPoolK,
		180.0f, 360.0f );
	const float relativeHumidity01 = wSaturate( u.synopticRelativeHumidity01 + effHumOffset );
	const float dewPointK = computeDewPointKelvin( temperatureK, relativeHumidity01 );

	// Hypsometric barometric altitude scaling.
	const float basePressurePa =
		u.synopticPressurePa *
		wExp( -( kWeatherStdGravityMps2 * altAboveOrigin ) / ( kWeatherDryAirGasConstant * temperatureK ) );
	const float airDensityKgM3 = computeAirDensityKgM3( basePressurePa, temperatureK );

	// 3. Multi-Scale 3D Wind Field: Scale 1 (Synoptic + Monin-Obukhov ABL Log-Law).
	float ablScale = 1.0f;
	float phiZ = 1.0f;
	if ( ( u.flags & kWeatherFlagAblWindShear ) != 0u ) {
		phiZ = computeAblProfilePhi( zAgl, u.roughnessLengthZ0M, u.obukhovStabilityInvL );
		const float phiRef =
			computeAblProfilePhi( u.windReferenceHeightM, u.roughnessLengthZ0M, u.obukhovStabilityInvL );
		ablScale = wClamp( phiZ / phiRef, 0.10f, 2.50f );
	} else {
		phiZ = computeAblProfilePhi( u.windReferenceHeightM, u.roughnessLengthZ0M, 0.0f );
	}

	WeatherF3 meanWind{
		u.synopticWindXMps * ablScale * effWindMult,
		u.synopticWindYMps * ablScale * effWindMult,
		u.synopticWindZMps * effWindMult,
	};

	// Effective precipitation terminal velocity for wind-slanted rain shadow.
	const float totalPrecip = u.synopticRainRateMmHr + u.synopticSnowRateMmHr + u.synopticHailRateMmHr;
	float effFallVel = u.rainTerminalVelMps;
	if ( totalPrecip > 1.0e-4f ) {
		effFallVel = ( u.synopticRainRateMmHr * u.rainTerminalVelMps +
					   u.synopticSnowRateMmHr * u.snowTerminalVelMps +
					   u.synopticHailRateMmHr * u.hailTerminalVelMps ) /
					 totalPrecip;
	}

	// 4. 3D Shelter, Wind-Slanted Rain-Shadow, Canopy Porosity & Windbreak Cone.
	const ShelterEvalResult sh = evalShelterAndWindbreak3D(
		worldPosM, WeatherF2{ meanWind.x, meanWind.y }, effFallVel, shelterCells, terrainHeights, u );

	// Enclosed indoor spaces suppress mean wind, Venturi speedup, wake recirculation, gusts,
	// vortices, and Bagnold saltation dust cleanly to zero.
	WeatherF3 gustVel{ 0.0f, 0.0f, 0.0f };
	VortexContribution vort;
	vort.velocityMps = WeatherF3{ 0.0f, 0.0f, 0.0f };
	vort.pressureDeficitPa = 0.0f;
	vort.debrisDensityKgM3 = 0.0f;
	vort.vorticityMagPerS = 0.0f;

	if ( sh.indoorEnclosed ) {
		meanWind = WeatherF3{ 0.0f, 0.0f, 0.0f };
	} else {
		// Scale 2: Obstacle Deflection — Venturi Canyon Speed-Up, Orographic Lift & Leeward Wake Recirculation.
		if ( ( u.flags & kWeatherFlagObstacleDeflection ) != 0u ) {
			const float venturi =
				evalVenturiSpeedupFactor( worldPosM, WeatherF2{ meanWind.x, meanWind.y }, shelterCells, u );
			meanWind.x *= venturi;
			meanWind.y *= venturi;

			// Orographic lift along terrain slope gradient: w_oro = gain * (u . grad(h)) * exp(-zAgl / 40 m).
			const float oroDecay = wExp( -zAgl * 0.025f );
			meanWind.z += u.orographicLiftGain * ( meanWind.x * aux.terrainGradX + meanWind.y * aux.terrainGradY ) *
						  oroDecay;
		}

		// Apply canopy drag & leeward windbreak wake attenuation + recirculation eddy.
		const float wakeScale = ( 1.0f - 0.85f * sh.windbreakShelter01 ) * sh.localCanopyAtten;
		const float recircCoeff =
			( ( u.flags & kWeatherFlagObstacleDeflection ) != 0u )
				? ( u.leeWakeRecirculationGain * sh.windbreakShelter01 * sh.windbreakShelter01 )
				: 0.0f;
		const float preWakeX = meanWind.x;
		const float preWakeY = meanWind.y;
		meanWind.x = preWakeX * wakeScale - preWakeX * recircCoeff;
		meanWind.y = preWakeY * wakeScale - preWakeY * recircCoeff;
		meanWind.z =
			meanWind.z * wakeScale - 0.12f * recircCoeff * wSqrt( preWakeX * preWakeX + preWakeY * preWakeY );

		// Scale 3: Divergence-Free Multi-Octave von Karman / Dryden Curl Gust Turbulence.
		if ( ( u.flags & kWeatherFlagGustTurbulence ) != 0u && sh.localCanopyAtten > 0.0f ) {
			const float gustAtten = ( 1.0f - 0.65f * sh.windbreakShelter01 ) * sh.localCanopyAtten;
			gustVel = evalVonKarmanCurlGustAdvected(
				worldPosM, meanWind, WeatherF2{ u.advectedWindOffsetXM, u.advectedWindOffsetYM },
				u.gustIntegralLengthM, u.gustIntensityScale * gustAtten, u.weatherSeed );
		}

		// Scale 4: Rankine / Burgers-Rott Vortex Superposition & Cyclostrophic Pressure Deficit.
		vort = evalVortices3D( worldPosM, airDensityKgM3, vortices, u );
	}
	const float gustMag = wSqrt( gustVel.x * gustVel.x + gustVel.y * gustVel.y + gustVel.z * gustVel.z );

	WeatherF3 totalWind{
		meanWind.x + gustVel.x + vort.velocityMps.x,
		meanWind.y + gustVel.y + vort.velocityMps.y,
		meanWind.z + gustVel.z + vort.velocityMps.z,
	};
	const float totalWindSpeed =
		wSqrt( totalWind.x * totalWind.x + totalWind.y * totalWind.y + totalWind.z * totalWind.z );
	const float maxWind = wMax( u.maxWindSpeedMps, 1.0f );
	if ( totalWindSpeed > maxWind ) {
		const float clampScale = maxWind / totalWindSpeed;
		totalWind.x *= clampScale;
		totalWind.y *= clampScale;
		totalWind.z *= clampScale;
	}

	const float finalPressurePa = wClamp( basePressurePa + vort.pressureDeficitPa, 50000.0f, 120000.0f );

	// Local Sheltered Precipitation Rates (rain/snow/hail modulated by skyExposure01 & microclimate).
	const float precipFactor = sh.skyExposure01 * effPrecipMult;
	const float localRainMmHr = wMax( 0.0f, u.synopticRainRateMmHr * precipFactor );
	const float localSnowMmHr = wMax( 0.0f, u.synopticSnowRateMmHr * precipFactor );
	const float localHailMmHr = wMax( 0.0f, u.synopticHailRateMmHr * precipFactor );

	// Scale 5: Bagnold Saltation Dust / Sandstorm Flux (Q ~ u*^3 * (1 - u_t^2 / u*^2)).
	float dustDensityKgM3 = vort.debrisDensityKgM3;
	const float windHoriz = wSqrt( totalWind.x * totalWind.x + totalWind.y * totalWind.y );
	if ( !sh.indoorEnclosed && ( u.flags & kWeatherFlagSaltationDust ) != 0u ) {
		const float uStar = kWeatherVonKarmanKappa * windHoriz / wMax( phiZ, 0.5f );
		const float uThresh = wMax( u.saltationThresholdFrictionVelMps, 0.01f );
		if ( uStar > uThresh ) {
			const float ratio = uThresh / uStar;
			const float wetnessSuppress = wExp( -localRainMmHr * 0.35f );
			const float saltFluxQ = u.saltationCoeff * ( airDensityKgM3 / kWeatherStdGravityMps2 ) *
									( uStar * uStar * uStar ) * ( 1.0f - ratio * ratio ) * wetnessSuppress;
			const float hSalt = wMax( u.saltationScaleHeightM, 1.0f );
			const float suspendedDust =
				( saltFluxQ / ( wMax( windHoriz, 1.0f ) * hSalt ) ) * wExp( -zAgl / hSalt );
			dustDensityKgM3 += suspendedDust;
		}
		if ( activeFogRegime == kFogRegimeDustHaboob ) {
			const float hSalt = wMax( u.saltationScaleHeightM, 1.0f );
			dustDensityKgM3 += 0.0012f * effFogScale * wExp( -zAgl / ( 2.5f * hSalt ) );
		}
	}

	// 5. Multi-Regime Physical Local Fog & Koschmieder Visibility (V = 3.912 / sigma_ext).
	float fogExt = u.fogBaseExtinctionPerM * ( 1.0f + 1.2f * relativeHumidity01 * relativeHumidity01 );
	if ( ( u.flags & kWeatherFlagLocalFog ) != 0u ) {
		const float dewDepK = wMax( 0.0f, temperatureK - dewPointK );
		const float dewTrigger = wSmoothstep( wMax( u.fogDewPointThresholdK, 0.1f ), 0.0f, dewDepK );
		const float hRad = wMax( u.fogRadiationScaleHeightM, 1.0f );

		float regimeExt = 0.0f;
		if ( activeFogRegime == kFogRegimeClear ) {
			regimeExt = 0.0015f * dewTrigger * wExp( -zAgl / hRad );
		} else if ( activeFogRegime == kFogRegimeRadiationValleyFog ) {
			// Pools densely in terrain hollows; suppressed on elevated ridges & dispersed by strong wind.
			const float hollowNorm = wMin( aux.hollowDepthM / hRad, 3.0f );
			const float hollowFlagBoost = ( ( sh.localFlags & kShelterValleyHollow ) != 0u ) ? 1.0f : 0.0f;
			const float hollowFactor = 0.18f + u.fogRadiationHollowGain * ( hollowNorm + hollowFlagBoost );
			const float ridgeSuppress = wExp( -aux.ridgeExcessM / wMax( 0.5f * hRad, 1.0f ) );
			const float windDisp = 1.0f / ( 1.0f + 0.06f * windHoriz * windHoriz );
			regimeExt = 0.018f * dewTrigger * hollowFactor * ridgeSuppress * windDisp * wExp( -zAgl / hRad );
		} else if ( activeFogRegime == kFogRegimeAdvectionSeaFog ) {
			regimeExt = 0.014f * ( 0.35f + 0.65f * dewTrigger ) * wExp( -zAgl / ( 3.5f * hRad ) );
		} else if ( activeFogRegime == kFogRegimeSteamFog ) {
			const float waterBoost = ( ( sh.localFlags & kShelterWaterSurface ) != 0u ) ? 1.8f : 1.0f;
			const float coldAirBoost = wSmoothstep( 288.0f, 270.0f, temperatureK );
			regimeExt = 0.022f * waterBoost * ( 0.3f + 0.7f * coldAirBoost ) *
						( 0.25f + 0.75f * relativeHumidity01 ) * wExp( -zAgl / ( 0.65f * hRad ) );
		} else if ( activeFogRegime == kFogRegimeFreezingRimeFog ) {
			const float freezeFactor = wSmoothstep( 275.0f, 268.0f, temperatureK );
			regimeExt = 0.025f * freezeFactor * ( 0.3f + 0.7f * dewTrigger ) * wExp( -zAgl / ( 1.5f * hRad ) );
		} else if ( activeFogRegime == kFogRegimeDustHaboob ) {
			regimeExt = 0.012f * wExp( -zAgl / ( 3.0f * hRad ) );
		} else if ( activeFogRegime == kFogRegimeWhiteoutBlizzard ) {
			regimeExt = 0.028f * ( 0.5f + 0.5f * wSaturate( windHoriz * 0.05f ) ) * wExp( -zAgl / ( 2.5f * hRad ) );
		}

		const float precipDustExt = dustDensityKgM3 * u.fogDustExtinctionPerKgM3 +
									localSnowMmHr * u.fogSnowExtinctionPerMmHr * ( 1.0f + 0.06f * windHoriz ) +
									localRainMmHr * u.fogRainExtinctionPerMmHr +
									localHailMmHr * ( 0.6f * u.fogRainExtinctionPerMmHr );

		fogExt = wClamp( fogExt + regimeExt * effFogScale + precipDustExt, 1.0e-5f,
						 wMax( u.fogMaxExtinctionPerM, 1.0e-4f ) );
	}

	// Honor plumbed AutomationWeatherOverride::fogExtinctionOverridePerM consistently on CPU and GPU.
	const float fogOverrideBlend01 = wUnpackUnorm16( u.flags >> 16u );
	if ( fogOverrideBlend01 > 1.0e-5f && u.fogExtinctionOverridePerM >= 0.0f ) {
		fogExt = wClamp( wMix( fogExt, u.fogExtinctionOverridePerM, fogOverrideBlend01 ), 1.0e-5f,
						 wMax( u.fogMaxExtinctionPerM, 1.0e-4f ) );
	}

	const float visibilityM = wClamp( kWeatherKoschmiederConst / wMax( fogExt, 1.0e-5f ), 1.0f,
									  kWeatherMaxVisibilityM );
	const float aerosolTurbidity =
		wClamp( 1.0f + fogExt * 180.0f + dustDensityKgM3 * 120.0f, 1.0f, kWeatherMaxPackedTurbidity );

	// 6. Beer-Lambert Cloud Shadow Modulation.
	const float cloudShadow01 = evalCloudShadow01( worldPosM, u );

	WeatherSample3D out;
	out.windXMps = totalWind.x;
	out.windYMps = totalWind.y;
	out.windZMps = totalWind.z;
	out.gustTurbulenceMps = gustMag;
	out.temperatureK = temperatureK;
	out.dewPointK = dewPointK;
	out.barometricPressurePa = finalPressurePa;
	out.rainRateMmHr = localRainMmHr;
	out.snowRateMmHr = localSnowMmHr;
	out.hailRateMmHr = localHailMmHr;
	out.fogExtinctionPerM = fogExt;
	out.dustSaltationKgM3 = dustDensityKgM3;
	out.visibilityM = visibilityM;
	packWeatherSampleChannels( out, sh.skyExposure01, sh.canopyPorosity01, sh.windbreakShelter01,
							   relativeHumidity01, cloudShadow01, aerosolTurbidity );
	return out;
}

} // namespace weather
} // namespace world
} // namespace engine

#undef ORRA_WTH_CONST
#undef ORRA_WTH_THREAD
#undef ORRA_WTH_DEV_PTR
#undef ORRA_WTH_CONST_REF
#undef ORRA_WTH_NO_FP_CONTRACT

#endif // ORRA_ENGINE_WORLD_WEATHER_FRONTIER_ATMOSPHERIC_WEATHER_CORE_H
