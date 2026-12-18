#pragma once
#ifndef ORRA_ENGINE_WORLD_PLANETARY_AND_LIVING_ECOLOGY_H
#define ORRA_ENGINE_WORLD_PLANETARY_AND_LIVING_ECOLOGY_H

// Shared C++20 / Metal 3.1 POD ABI for OrraMetal's 64-Bit Planetary Large-World Coordinates,
// Spherical Planetary Frames, Mesoscale Weather Fronts & Living Ecology Engine.
// 32-bit camera-relative GPU PODs compile identically in C++20 and Metal 3.1;
// 64-bit double-precision world, geodetic, orbital, and ecology state structs are host-only.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_PLANET_CONST static constant constexpr
#define ORRA_PLANET_INIT( x )
#define ORRA_PLANET_NOEXCEPT
#define ORRA_PLANET_NODISCARD
#else
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_PLANET_CONST inline constexpr
#define ORRA_PLANET_INIT( x ) = x
#define ORRA_PLANET_NOEXCEPT noexcept
#define ORRA_PLANET_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace world {
namespace planetary {

// Immutable physical, astronomical & mathematical constants (SI / WGS84 / US76 / IAU 2015).
ORRA_PLANET_CONST float kPlanetaryPiF = 3.14159265358979323846f;
ORRA_PLANET_CONST uint32_t kMaxOriginShiftListeners = 32u;
ORRA_PLANET_CONST uint32_t kMaxActiveCyclones = 16u;
ORRA_PLANET_CONST uint32_t kMaxActiveWeatherFronts = 16u;
ORRA_PLANET_CONST uint32_t kMaxWeatherGridDim = 256u;

enum AtmosphereLayer : uint32_t {
	kAtmoTroposphere = 0u,
	kAtmoTropopause = 1u,
	kAtmoStratosphereLower = 2u,
	kAtmoStratosphereUpper = 3u,
	kAtmoStratopause = 4u,
	kAtmoMesosphereLower = 5u,
	kAtmoMesosphereUpper = 6u,
	kAtmoThermosphere = 7u,
	kAtmoExosphere = 8u,
};

enum SuccessionStage : uint32_t {
	kSuccessionAsh = 0u,
	kSuccessionPioneerGrass = 1u,
	kSuccessionShrubland = 2u,
	kSuccessionYoungForest = 3u,
	kSuccessionClimaxCanopy = 4u,
};

enum BiomeType : uint32_t {
	kBiomeBarrenRock = 0u,
	kBiomeTundraSnow = 1u,
	kBiomeDesertSteppe = 2u,
	kBiomeGrassland = 3u,
	kBiomeTemperateForest = 4u,
	kBiomeRainforest = 5u,
	kBiomeWetlandRiparian = 6u,
	kBiomeScorchedAsh = 7u,
};

enum WeatherFrontKind : uint32_t {
	kFrontWarm = 0u,
	kFrontCold = 1u,
	kFrontOccluded = 2u,
	kFrontStationary = 3u,
};

// Camera-relative render transform narrowed from WorldCoord64 after double subtraction (32 bytes exact).
struct CameraRelativeTransformGpu {
	float relPosX ORRA_PLANET_INIT( 0.0f );
	float relPosY ORRA_PLANET_INIT( 0.0f );
	float relPosZ ORRA_PLANET_INIT( 0.0f );
	float uniformScale ORRA_PLANET_INIT( 1.0f );
	float rotQuatX ORRA_PLANET_INIT( 0.0f );
	float rotQuatY ORRA_PLANET_INIT( 0.0f );
	float rotQuatZ ORRA_PLANET_INIT( 0.0f );
	float rotQuatW ORRA_PLANET_INIT( 1.0f );
};
static_assert( sizeof( CameraRelativeTransformGpu ) == 32, "CameraRelativeTransformGpu ABI must be 32 bytes" );

// Compact GPU synoptic weather texel/buffer record (32 bytes exact).
struct WeatherCellGpu {
	float windEastMps ORRA_PLANET_INIT( 0.0f );
	float windNorthMps ORRA_PLANET_INIT( 0.0f );
	float verticalVelMps ORRA_PLANET_INIT( 0.0f );
	float pressureAnomalyPa ORRA_PLANET_INIT( 0.0f );
	float temperatureK ORRA_PLANET_INIT( 288.15f );
	float precipRateMmHr ORRA_PLANET_INIT( 0.0f );
	float snowDepthM ORRA_PLANET_INIT( 0.0f );
	float lightningFlashRateHz ORRA_PLANET_INIT( 0.0f );
};
static_assert( sizeof( WeatherCellGpu ) == 32, "WeatherCellGpu ABI must be 32 bytes" );

// Compact GPU ecology & biome texel/buffer record (32 bytes exact).
struct EcologyCellGpu {
	float soilMoisture01 ORRA_PLANET_INIT( 0.0f );
	float riverDischargeM3S ORRA_PLANET_INIT( 0.0f );
	float vegetationBiomass01 ORRA_PLANET_INIT( 0.0f );
	float canopyCover01 ORRA_PLANET_INIT( 0.0f );
	float ashNutrients01 ORRA_PLANET_INIT( 0.0f );
	float preyDensity ORRA_PLANET_INIT( 0.0f );
	uint32_t successionStage ORRA_PLANET_INIT( kSuccessionAsh );
	uint32_t biomeType ORRA_PLANET_INIT( kBiomeBarrenRock );
};
static_assert( sizeof( EcologyCellGpu ) == 32, "EcologyCellGpu ABI must be 32 bytes" );

#ifndef __METAL_VERSION__

// Exact SI / WGS84 / US76 / IAU double-precision physical constants.
inline constexpr double kPlanetaryPi = 3.14159265358979323846;
inline constexpr double kPlanetaryTwoPi = 6.28318530717958647692;
inline constexpr double kPlanetaryHalfPi = 1.57079632679489661923;
inline constexpr double kPlanetaryDegToRad = kPlanetaryPi / 180.0;
inline constexpr double kPlanetaryRadToDeg = 180.0 / kPlanetaryPi;
inline constexpr double kZeroCelsiusKelvin = 273.15;
inline constexpr double kStdAtmPressurePa = 101325.0;
inline constexpr double kStdGravityMps2 = 9.80665;
inline constexpr double kDryAirGasConstant = 287.05287;
inline constexpr double kWaterVaporGasConstant = 461.52;
inline constexpr double kDryAirHeatCapacityCp = 1004.68506;
inline constexpr double kDryAirGamma = 1.4;
inline constexpr double kWaterLatentHeatVap = 2.501e6;
inline constexpr double kEarthEquatorialRadiusM = 6378137.0;
inline constexpr double kEarthFlatteningWgs84 = 1.0 / 298.257223563;
inline constexpr double kEarthMuM3S2 = 3.986004418e14;
inline constexpr double kEarthOmegaRadS = 7.2921150e-5;
inline constexpr double kSecondsPerDay = 86400.0;
inline constexpr double kDaysPerJulianYear = 365.2422;
inline constexpr double kSolarConstantIauWm2 = 1361.0;

// Double-precision 3D Cartesian vector (24 bytes exact, standard-layout POD).
struct Double3 {
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;

	[[nodiscard]] constexpr bool operator==( const Double3& ) const noexcept = default;
	[[nodiscard]] constexpr Double3 operator+() const noexcept { return *this; }
	[[nodiscard]] constexpr Double3 operator-() const noexcept { return { -x, -y, -z }; }
	[[nodiscard]] constexpr Double3 operator+( const Double3& rhs ) const noexcept {
		return { x + rhs.x, y + rhs.y, z + rhs.z };
	}
	[[nodiscard]] constexpr Double3 operator-( const Double3& rhs ) const noexcept {
		return { x - rhs.x, y - rhs.y, z - rhs.z };
	}
	[[nodiscard]] constexpr Double3 operator*( double s ) const noexcept { return { x * s, y * s, z * s }; }
	[[nodiscard]] constexpr Double3 operator/( double s ) const noexcept { return { x / s, y / s, z / s }; }
	constexpr Double3& operator+=( const Double3& rhs ) noexcept {
		x += rhs.x;
		y += rhs.y;
		z += rhs.z;
		return *this;
	}
	constexpr Double3& operator-=( const Double3& rhs ) noexcept {
		x -= rhs.x;
		y -= rhs.y;
		z -= rhs.z;
		return *this;
	}
	constexpr Double3& operator*=( double s ) noexcept {
		x *= s;
		y *= s;
		z *= s;
		return *this;
	}
};
static_assert( sizeof( Double3 ) == 24, "Double3 must be 24 bytes" );

[[nodiscard]] constexpr Double3 operator*( double s, const Double3& v ) noexcept {
	return { s * v.x, s * v.y, s * v.z };
}

[[nodiscard]] constexpr double dot3( const Double3& a, const Double3& b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] constexpr Double3 cross3( const Double3& a, const Double3& b ) noexcept {
	return {
		a.y * b.z - a.z * b.y,
		a.z * b.x - a.x * b.z,
		a.x * b.y - a.y * b.x,
	};
}

[[nodiscard]] constexpr double lengthSq3( const Double3& v ) noexcept {
	return dot3( v, v );
}

[[nodiscard]] inline double length3( const Double3& v ) noexcept {
	return std::sqrt( lengthSq3( v ) );
}

[[nodiscard]] inline Double3 normalize3( const Double3& v,
										 const Double3& fallback = { 0.0, 0.0, 1.0 } ) noexcept {
	const double len = length3( v );
	if ( len > 1e-15 && std::isfinite( len ) ) {
		return v / len;
	}
	return fallback;
}

[[nodiscard]] inline bool isFinite3( const Double3& v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

// Integer 64-bit spatial sector index for jitter-free solar-system rebasing.
struct SectorIndex {
	int64_t x = 0;
	int64_t y = 0;
	int64_t z = 0;

	[[nodiscard]] constexpr bool operator==( const SectorIndex& ) const noexcept = default;
	[[nodiscard]] constexpr SectorIndex operator+( const SectorIndex& rhs ) const noexcept {
		return { x + rhs.x, y + rhs.y, z + rhs.z };
	}
	[[nodiscard]] constexpr SectorIndex operator-( const SectorIndex& rhs ) const noexcept {
		return { x - rhs.x, y - rhs.y, z - rhs.z };
	}
};
static_assert( sizeof( SectorIndex ) == 24, "SectorIndex must be 24 bytes" );

// Canonical 64-bit large-world coordinate: integer sector index + sector-local double3 meters.
struct WorldCoord64 {
	SectorIndex sector{};
	Double3 localM{};

	[[nodiscard]] constexpr bool operator==( const WorldCoord64& ) const noexcept = default;
};
static_assert( sizeof( WorldCoord64 ) == 48, "WorldCoord64 must be 48 bytes" );

struct OriginShiftEvent {
	SectorIndex previousOriginSector{};
	SectorIndex newOriginSector{};
	Double3 previousOriginLocalM{};
	Double3 newOriginLocalM{};
	Double3 shiftDeltaM{};
	uint64_t shiftSequence = 0ull;
};

using OriginShiftCallbackFn = void ( * )( void* ctx, const OriginShiftEvent& event ) noexcept;

struct GeodeticCoord {
	double latitudeRad = 0.0;
	double longitudeRad = 0.0;
	double altitudeM = 0.0;
};

struct EnuTangentFrame {
	Double3 east{ 0.0, 1.0, 0.0 };
	Double3 north{ 0.0, 0.0, 1.0 };
	Double3 up{ 1.0, 0.0, 0.0 };
	Double3 originEcefM{};
};

struct AtmosphereSample {
	double altitudeM = 0.0;
	double temperatureK = 288.15;
	double pressurePa = kStdAtmPressurePa;
	double densityKgM3 = 1.225;
	double speedOfSoundMps = 340.294;
	double scaleHeightM = 8434.5;
	uint32_t layer = kAtmoTroposphere;
	uint32_t reserved = 0u;
};

struct PlanetaryGravitySample {
	Double3 accelEcefMps2{};
	double magnitudeMps2 = kStdGravityMps2;
	double radiusM = kEarthEquatorialRadiusM;
	double altitudeM = 0.0;
	double horizonDistanceM = 0.0;
	double escapeVelocityMps = 11186.0;
};

struct OrbitalState {
	Double3 positionEcefM{};
	Double3 velocityEcefMps{};
	double massKg = 1000.0;
	double ballisticCoeffKgM2 = 500.0;
	double noseRadiusM = 1.0;
	double accumulatedHeatJPerM2 = 0.0;
};

struct OrbitalElements {
	double semiMajorAxisM = 0.0;
	double eccentricity = 0.0;
	double inclinationRad = 0.0;
	double raanRad = 0.0;
	double argPeriapsisRad = 0.0;
	double trueAnomalyRad = 0.0;
	double periapsisRadiusM = 0.0;
	double apoapsisRadiusM = 0.0;
	double periapsisAltM = 0.0;
	double apoapsisAltM = 0.0;
	double specificEnergyJPerKg = 0.0;
	double specificAngularMomentumM2S = 0.0;
	double orbitalPeriodSec = 0.0;
	uint32_t boundOrbit = 0u;
	uint32_t inSoi = 1u;
};

struct ReentryHeatingSample {
	double altitudeM = 0.0;
	double speedMps = 0.0;
	double airDensityKgM3 = 0.0;
	double machNumber = 0.0;
	double dynamicPressurePa = 0.0;
	double convectiveHeatFluxWm2 = 0.0;
	double radiativeHeatFluxWm2 = 0.0;
	double totalHeatFluxWm2 = 0.0;
	double dragAccelMps2 = 0.0;
};

struct PatchedConicBody {
	Double3 positionM{};
	Double3 velocityMps{};
	double muM3S2 = kEarthMuM3S2;
	double bodyRadiusM = kEarthEquatorialRadiusM;
	double soiRadiusM = 9.24e8;
	uint32_t bodyId = 0u;
	uint32_t parentId = 0u;
};

struct SolarEphemerisSample {
	double dayOfYear = 80.0;
	double solarDeclinationRad = 0.0;
	double equationOfTimeSec = 0.0;
	double earthSunDistanceAu = 1.0;
	double extraterrestrialFluxWm2 = kSolarConstantIauWm2;
	double solarElevationRad = 0.0;
	double solarAzimuthRad = 0.0;
	double daylightHours = 12.0;
	double surfaceInsolationWm2 = 0.0;
};

struct CycloneFeature {
	float centerXM = 0.0f;
	float centerYM = 0.0f;
	float coreRadiusM = 45000.0f;
	float pressureDropPa = 3200.0f;
	float steeringVelEastMps = 4.0f;
	float steeringVelNorthMps = 0.0f;
	float moistureBoostKgKg = 0.004f;
	uint32_t active = 1u;
};

struct WeatherFrontFeature {
	float anchorXM = 0.0f;
	float anchorYM = 0.0f;
	float normalEast = 1.0f;
	float normalNorth = 0.0f;
	float halfWidthM = 28000.0f;
	float tempContrastK = 10.0f;
	float pressureTroughPa = 1400.0f;
	float convergenceVelMps = 10.0f;
	float propagationSpeedMps = 6.0f;
	uint32_t kind = kFrontCold;
	uint32_t active = 1u;
};

struct WeatherCellState {
	float elevationM = 0.0f;
	float surfacePressurePa = static_cast<float>( kStdAtmPressurePa );
	float temperatureK = 288.15f;
	float specificHumidityKgKg = 0.008f;
	float cloudWaterKgKg = 0.0f;
	float windEastMps = 0.0f;
	float windNorthMps = 0.0f;
	float verticalVelMps = 0.0f;
	float precipRateMmHr = 0.0f;
	float snowRateMmHr = 0.0f;
	float snowDepthM = 0.0f;
	float lightningFlashRateHz = 0.0f;
	float frontConvergencePerS = 0.0f;
	float snowlineAltitudeM = 2300.0f;
};

struct WeatherPointSample {
	float temperatureK = 288.15f;
	float pressurePa = static_cast<float>( kStdAtmPressurePa );
	float densityKgM3 = 1.225f;
	float relativeHumidity01 = 0.5f;
	float windEastMps = 0.0f;
	float windNorthMps = 0.0f;
	float verticalVelMps = 0.0f;
	float precipRateMmHr = 0.0f;
	float snowRateMmHr = 0.0f;
	float lightningFlashRateHz = 0.0f;
	float snowlineAltitudeM = 2300.0f;
	float frontConvergencePerS = 0.0f;
	float solarInsolationWm2 = 0.0f;
};

struct EcologyCellState {
	float soilMoisture01 = 0.45f;
	float surfaceWaterDepthM = 0.0f;
	float riverDischargeM3S = 0.0f;
	float ashNutrients01 = 0.0f;
	float vegetationBiomass01 = 0.65f;
	float canopyCover01 = 0.55f;
	float successionAgeYears = 25.0f;
	float detritusMass = 5.0f;
	float preyDensity = 40.0f;
	float predatorDensity = 6.0f;
	float scavengerDensity = 8.0f;
	float pollinatorDensity = 80.0f;
	uint32_t successionStage = kSuccessionYoungForest;
	uint32_t biomeType = kBiomeTemperateForest;
};

struct PlanetaryTelemetry {
	uint64_t weatherSteps = 0ull;
	uint64_t ecologySteps = 0ull;
	uint64_t originShiftCount = 0ull;
	double meanSoilMoisture01 = 0.0;
	double maxRiverDischargeM3S = 0.0;
	double meanVegetationBiomass01 = 0.0;
	double meanCanopyCover01 = 0.0;
	double totalPrey = 0.0;
	double totalPredator = 0.0;
	double totalScavenger = 0.0;
	double totalPollinator = 0.0;
	double maxWindSpeedMps = 0.0;
	double maxPrecipRateMmHr = 0.0;
	double totalLightningFlashHz = 0.0;
	uint32_t nonFiniteCount = 0u;
	uint32_t activeCycloneCount = 0u;
	uint32_t activeFrontCount = 0u;
};

static_assert( std::is_trivially_copyable_v<CameraRelativeTransformGpu> &&
			   std::is_standard_layout_v<CameraRelativeTransformGpu> );
static_assert( std::is_trivially_copyable_v<WeatherCellGpu> && std::is_standard_layout_v<WeatherCellGpu> );
static_assert( std::is_trivially_copyable_v<EcologyCellGpu> && std::is_standard_layout_v<EcologyCellGpu> );
static_assert( std::is_trivially_copyable_v<Double3> && std::is_standard_layout_v<Double3> );
static_assert( std::is_trivially_copyable_v<SectorIndex> && std::is_standard_layout_v<SectorIndex> );
static_assert( std::is_trivially_copyable_v<WorldCoord64> && std::is_standard_layout_v<WorldCoord64> );
static_assert( std::is_trivially_copyable_v<WeatherCellState> && std::is_standard_layout_v<WeatherCellState> );
static_assert( std::is_trivially_copyable_v<EcologyCellState> && std::is_standard_layout_v<EcologyCellState> );

#endif // __METAL_VERSION__

} // namespace planetary
} // namespace world
} // namespace engine

#undef ORRA_PLANET_CONST
#undef ORRA_PLANET_INIT
#undef ORRA_PLANET_NOEXCEPT
#undef ORRA_PLANET_NODISCARD

#endif // ORRA_ENGINE_WORLD_PLANETARY_AND_LIVING_ECOLOGY_H
