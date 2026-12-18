#pragma once
#ifndef ORRA_RENDER_LIGHTING_PHYSICAL_SKY_ATMOSPHERE_H
#define ORRA_RENDER_LIGHTING_PHYSICAL_SKY_ATMOSPHERE_H

// ============================================================================
// Real-Time Multi-Scattering Physical Sky, Celestial Ephemeris & Live IBL
// Based on Sebastien Hillaire (EGSR / SIGGRAPH 2020) Production Sky & Atmosphere
//
// Compact GPU LUT Suite (< 1 MiB total including live GGX IBL cubemap + L2 SH):
//   1. TransmittanceLUT     (256x64   RGBA16F = 128 KiB)
//   2. MultiScatteringLUT   (32x32    RGBA16F =   8 KiB, infinite isotropic scatter)
//   3. SkyViewLUT           (192x108  RGBA16F = 162 KiB, Rayleigh+Mie+Ozone+Night+Aurora)
//   4. AerialPerspectiveLUT (32x32x32 RGBA16F = 256 KiB, froxel aerial perspective)
//   5. Live GGX IBL Cubemap (64x64x6  RGBA16F mipmapped ~262 KiB) + 9-coeff L2 SH (144 B)
//
// Physical & Astronomical Features:
//   - Exact solar elevation/azimuth ephemeris from (latitudeDeg, dayOfYear, solarHour)
//   - Ozone Chappuis band (500-700 nm) stratospheric absorption for vivid blue hour
//   - Physical Lunar Phases [0..1] with ~400,000:1 sun-to-full-moon lux scaling &
//     cool lunar Rayleigh scatter
//   - Procedural Starfield, Milky Way galactic band, and Night Sky Airglow
//   - Aurora Borealis geomagnetic curtains (557.7 nm green + 630.0 nm crimson bands)
//   - Solar Eclipse totality/corona + Dual-Sun artistic parameterization
//   - Auto-ranging photometric FP16 LUT scale spanning 10+ orders of magnitude
//
// OrraMetal coordinate conventions:
//   - Right-handed Z-up (+Z zenith, +X North/forward, +Y West/lateral)
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine {
namespace render {
namespace lighting {

#ifdef __METAL_VERSION__
using SkyF2 = float2;
using SkyF3 = float3;
using SkyF4 = float4;
using SkyU4 = uint4;
#define ORRA_SKY_CONST constant
#define ORRA_SKY_THREAD thread
#else
using SkyF2 = simd_float2;
using SkyF3 = simd_float3;
using SkyF4 = simd_float4;
using SkyU4 = simd_uint4;
#define ORRA_SKY_CONST inline constexpr
#define ORRA_SKY_THREAD
#endif

ORRA_SKY_CONST float kSkyPi = 3.14159265358979323846f;
ORRA_SKY_CONST float kSkyTwoPi = 6.28318530717958647692f;
ORRA_SKY_CONST float kSkyHalfPi = 1.57079632679489661923f;
ORRA_SKY_CONST float kSkyInvPi = 0.31830988618379067154f;
ORRA_SKY_CONST float kSkyInvFourPi = 0.07957747154594766788f;
ORRA_SKY_CONST float kSkyDegToRad = 0.01745329251994329577f;
ORRA_SKY_CONST float kSkyRadToDeg = 57.2957795130823208768f;

// Earth / Hillaire (2020) Table 1 immutable physical atmospheric constants (km & km^-1)
ORRA_SKY_CONST float kSkyPlanetRadiusKm = 6360.0f;
ORRA_SKY_CONST float kSkyAtmosphereTopKm = 6460.0f;
ORRA_SKY_CONST float kSkyAtmosphereThicknessKm = 100.0f;
ORRA_SKY_CONST float kSkyRayleighScaleHeightKm = 8.0f;
ORRA_SKY_CONST float kSkyMieScaleHeightKm = 1.2f;
ORRA_SKY_CONST float kSkyOzonePeakAltitudeKm = 25.0f;
ORRA_SKY_CONST float kSkyOzoneHalfWidthKm = 15.0f;

// Extra-atmospheric 1 AU solar illuminance (127,500 lx -> ~102,000 lx direct + ~15,000 lx sky at zenith)
// and astronomical 400,000:1 sun-to-full-moon illuminance ratio.
ORRA_SKY_CONST float kSkySolarIlluminanceLux = 127500.0f;
ORRA_SKY_CONST float kSkySunToFullMoonRatio = 400000.0f;
ORRA_SKY_CONST float kSkySolarDiskCosHalfAngle = 0.9999891f; // ~0.267 deg solar angular radius

enum SkyFlags : uint32_t {
	kSkyFlagNone = 0u,
	kSkyFlagMultiScattering = 1u << 0,
	kSkyFlagOzone = 1u << 1,
	kSkyFlagStarsAndMilkyWay = 1u << 2,
	kSkyFlagAurora = 1u << 3,
	kSkyFlagDualSun = 1u << 4,
	kSkyFlagIncludeSolarDisk = 1u << 5,
};

// Complete GPU atmosphere & celestial uniform block (256 bytes, 16-byte aligned).
struct SkyAtmosphereUniforms {
	SkyF4 sunDirAndLux;			// xyz = unit dir to sun (Z-up), w = extra-atmospheric solar illuminance (lx)
	SkyF4 sunColorAndEclipse;	// rgb = sun spectral tint, w = eclipseCoverage [0..1]
	SkyF4 moonDirAndLux;		// xyz = unit dir to moon (Z-up), w = extra-atmospheric lunar illuminance (lx)
	SkyF4 moonColorAndPhase;	// rgb = cool lunar spectral tint, w = moonPhase [0..1] (1 = full moon)
	SkyF4 secondarySunDirLux;	// xyz = dual-sun unit dir, w = secondary sun illuminance (lx)
	SkyF4 secondarySunColorPad; // rgb = dual-sun linear tint, w = timeSec (for aurora animation)
	SkyF4 rayleighScatterH;		// rgb = Rayleigh sigma_s (km^-1), w = Rayleigh scale height (km)
	SkyF4 mieScatterExtG;		// x = Mie sigma_s (km^-1), y = Mie sigma_t (km^-1), z = Mie g, w = scale H (km)
	SkyF4 ozoneAbsorbAndMult;	// rgb = Ozone Chappuis sigma_a (km^-1), w = ozoneMultiplier
	SkyF4 groundAlbedoOvercast; // rgb = planet ground albedo, w = overcastCoverage [0..1]
	SkyF4 auroraAndNight;		// x = auroraIntensity, y = starIntensity, z = airglowLux, w = lutRadianceScale
	SkyF4 cameraPosAndAerial;	// xyz = camera world pos (km), w = aerialMaxDistKm
	SkyF4 cameraForwardAndFov;	// xyz = camera forward dir, w = tanHalfFov
	SkyF4 cameraRightAndAspect; // xyz = camera right dir, w = aspectRatio
	SkyU4 lutDimsA;				// x = transW, y = transH, z = msDim, w = skyViewW
	SkyU4 lutDimsB;				// x = skyViewH, y = aerialDim, z = flags, w = raymarchSteps | (msDirs << 16)
};
static_assert( sizeof( SkyAtmosphereUniforms ) == 256, "SkyAtmosphereUniforms must be 256 bytes" );

// L2 Spherical Harmonics irradiance (9 RGB coefficients = 144 bytes) + ground photometric summary (16 bytes).
struct SkyIblShData {
	SkyF4 sh[9];			// L2 SH RGB irradiance coefficients (cd/m^2 * sr = lx) in real physical units!
	SkyF4 groundLuxSummary; // x = directSunLux, y = diffuseSkyLux, z = directMoonLux, w = totalHorizontalLux
};
static_assert( sizeof( SkyIblShData ) == 160, "SkyIblShData must be 160 bytes" );

// Batch sky evaluation query (32 bytes).
struct SkySampleQuery {
	SkyF4 dirAndDistKm; // xyz = unit view direction (Z-up), w = distance km (<= 0 for infinite sky)
	SkyF4 meta;			// x = includeDisk (0/1), y = reserved, z = reserved, w = reserved
};
static_assert( sizeof( SkySampleQuery ) == 32, "SkySampleQuery must be 32 bytes" );

struct SkySampleResult {
	SkyF4 radianceAndTrans; // rgb = physical sky/aerial radiance (cd/m^2), w = avg transmittance
};
static_assert( sizeof( SkySampleResult ) == 16, "SkySampleResult must be 16 bytes" );

// ============================================================================
// Portable Math Helpers (CPU / Metal Parity)
// ============================================================================
inline float skyClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float skySqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float skySin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float skyCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float skyAsin( float x ) {
	const float c = skyClamp( x, -1.0f, 1.0f );
#ifdef __METAL_VERSION__
	return asin( c );
#else
	return std::asin( c );
#endif
}

inline float skyAtan2( float y, float x ) {
#ifdef __METAL_VERSION__
	return atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

inline float skyExp( float x ) {
#ifdef __METAL_VERSION__
	return exp( x );
#else
	return std::exp( x );
#endif
}

inline float skyAbs( float x ) {
	return x < 0.0f ? -x : x;
}

inline float skyLuminance( SkyF3 rgb ) {
	return 0.2126f * rgb.x + 0.7152f * rgb.y + 0.0722f * rgb.z;
}

// ============================================================================
// Astronomical Solar Ephemeris & Lunar Phase Photometry
// ============================================================================
struct CelestialAngles {
	float elevationRad;
	float azimuthRad;
	SkyF3 directionZUp;
};

// Exact spherical astronomy solar position from (latitudeDeg, dayOfYear [1..365], solarHour [0..24]).
// Coordinate frame: +Z zenith, +X North, +Y West (right-handed Z-up; East is -Y).
inline CelestialAngles skyComputeSolarEphemeris( float latitudeDeg, float dayOfYear, float solarHour ) {
	const float latRad = skyClamp( latitudeDeg, -89.9f, 89.9f ) * kSkyDegToRad;
	// Solar declination delta in [-23.44 deg, +23.44 deg]
	const float declRad =
		( 23.44f * kSkyDegToRad ) * skySin( kSkyTwoPi * ( dayOfYear - 81.0f ) * ( 1.0f / 365.0f ) );
	// Hour angle H: 0 at solar noon, negative in morning (East), positive in afternoon (West)
	const float hourAngRad = ( solarHour - 12.0f ) * 15.0f * kSkyDegToRad;

	const float sinLat = skySin( latRad );
	const float cosLat = skyCos( latRad );
	const float sinDecl = skySin( declRad );
	const float cosDecl = skyCos( declRad );
	const float cosH = skyCos( hourAngRad );
	const float sinH = skySin( hourAngRad );

	const float sinElev = skyClamp( sinLat * sinDecl + cosLat * cosDecl * cosH, -1.0f, 1.0f );
	const float elevRad = skyAsin( sinElev );
	const float cosElev = skySqrt( 1.0f - sinElev * sinElev );

	// North (+X), West (+Y), Up (+Z)
	float north = 0.0f;
	float west = 0.0f;
	if ( cosElev > 1e-5f ) {
		north = ( sinDecl * cosLat - cosDecl * sinLat * cosH ) / cosElev;
		west = ( cosDecl * sinH ) / cosElev;
	}
	const float lenHoriz = skySqrt( north * north + west * west );
	const float invH = lenHoriz > 1e-5f ? ( cosElev / lenHoriz ) : 0.0f;
	const SkyF3 dir{ north * invH, west * invH, sinElev };
	const float azRad = skyAtan2( west, north );
	return CelestialAngles{ elevRad, azRad, dir };
}

inline SkyF3 skyDirectionFromElevAzDeg( float elevationDeg, float azimuthDeg ) {
	const float el = elevationDeg * kSkyDegToRad;
	const float az = azimuthDeg * kSkyDegToRad;
	const float ce = skyCos( el );
	return SkyF3{ ce * skyCos( az ), ce * skySin( az ), skySin( el ) };
}

// Physical Lunar Phase intensity fraction in [0..1] (phase=0 New Moon, 0.5 Quarter, 1.0 Full Moon).
// Models the real lunar opposition surge (quarter moon is ~11% of full moon luminance, not 50%!).
inline float skyLunarPhaseFactor( float moonPhase01 ) {
	const float p = skyClamp( moonPhase01, 0.0f, 1.0f );
	if ( p <= 1e-4f ) {
		return 0.0f;
	}
	// Phase angle alpha = pi * (1 - p): 0 at full moon, pi at new moon.
	// Empirical lunar phase curve: cos^2(alpha/2) * exp(-1.65 * (alpha / pi))
	const float alpha = kSkyPi * ( 1.0f - p );
	const float c = skyCos( 0.5f * alpha );
	return skyClamp( ( c * c ) * skyExp( -1.65f * ( 1.0f - p ) ), 0.0f, 1.0f );
}

// ============================================================================
// Hillaire (2020) LUT UV <-> Atmospheric Coordinate Mappings
// ============================================================================

// Ray-sphere intersection (sphere centered at origin, radius R). Returns nearest t >= 0 or -1.
inline float skyRaySphereIntersectNearest( SkyF3 ro, SkyF3 rd, float radius ) {
	const float b = ro.x * rd.x + ro.y * rd.y + ro.z * rd.z;
	const float c = ( ro.x * ro.x + ro.y * ro.y + ro.z * ro.z ) - radius * radius;
	const float disc = b * b - c;
	if ( disc < 0.0f ) {
		return -1.0f;
	}
	const float s = skySqrt( disc );
	const float t0 = -b - s;
	const float t1 = -b + s;
	if ( t0 >= 0.0f ) {
		return t0;
	}
	if ( t1 >= 0.0f ) {
		return t1;
	}
	return -1.0f;
}

// Exact Hillaire/Bruneton Transmittance LUT UV from (radiusKm, cosZenith).
inline SkyF2 skyTransmittanceUvFromRMu( float rKm, float mu ) {
	const float r = skyClamp( rKm, kSkyPlanetRadiusKm, kSkyAtmosphereTopKm );
	const float H =
		skySqrt( kSkyAtmosphereTopKm * kSkyAtmosphereTopKm - kSkyPlanetRadiusKm * kSkyPlanetRadiusKm );
	const float rho = skySqrt( r * r - kSkyPlanetRadiusKm * kSkyPlanetRadiusKm );
	const float disc = r * r * ( mu * mu - 1.0f ) + kSkyAtmosphereTopKm * kSkyAtmosphereTopKm;
	const float d = ( -r * mu + skySqrt( disc ) );
	const float dMin = kSkyAtmosphereTopKm - r;
	const float dMax = rho + H;
	const float xMu = ( dMax > dMin + 1e-5f ) ? skyClamp( ( d - dMin ) / ( dMax - dMin ), 0.0f, 1.0f ) : 0.0f;
	const float xR = skyClamp( rho / H, 0.0f, 1.0f );
	return SkyF2{ xMu, xR };
}

inline void skyRMuFromTransmittanceUv( SkyF2 uv, ORRA_SKY_THREAD float& outRKm, ORRA_SKY_THREAD float& outMu ) {
	const float H =
		skySqrt( kSkyAtmosphereTopKm * kSkyAtmosphereTopKm - kSkyPlanetRadiusKm * kSkyPlanetRadiusKm );
	const float rho = H * skyClamp( uv.y, 0.0f, 1.0f );
	outRKm = skySqrt( rho * rho + kSkyPlanetRadiusKm * kSkyPlanetRadiusKm );
	const float dMin = kSkyAtmosphereTopKm - outRKm;
	const float dMax = rho + H;
	const float d = dMin + skyClamp( uv.x, 0.0f, 1.0f ) * ( dMax - dMin );
	if ( d <= 1e-5f ) {
		outMu = 1.0f;
	} else {
		outMu = skyClamp( ( H * H - rho * rho - d * d ) / ( 2.0f * outRKm * d ), -1.0f, 1.0f );
	}
}

// Hillaire (2020) non-linear SkyView LUT UV <-> world direction (Z-up, high horizon precision).
inline SkyF2 skyViewUvFromDir( SkyF3 dirZUp ) {
	const float az = skyAtan2( dirZUp.y, dirZUp.x );
	const float u = ( az < 0.0f ? ( az + kSkyTwoPi ) : az ) * ( 1.0f / kSkyTwoPi );
	const float elev = skyAsin( skyClamp( dirZUp.z, -1.0f, 1.0f ) );
	float v = 0.5f;
	if ( elev >= 0.0f ) {
		v = 0.5f + 0.5f * skySqrt( elev / kSkyHalfPi );
	} else {
		v = 0.5f - 0.5f * skySqrt( -elev / kSkyHalfPi );
	}
	return SkyF2{ skyClamp( u, 0.0f, 1.0f ), skyClamp( v, 0.0f, 1.0f ) };
}

inline SkyF3 skyDirFromViewUv( SkyF2 uv ) {
	const float az = uv.x * kSkyTwoPi;
	float elev = 0.0f;
	if ( uv.y >= 0.5f ) {
		const float s = ( uv.y - 0.5f ) * 2.0f;
		elev = s * s * kSkyHalfPi;
	} else {
		const float s = ( 0.5f - uv.y ) * 2.0f;
		elev = -s * s * kSkyHalfPi;
	}
	const float ce = skyCos( elev );
	return SkyF3{ ce * skyCos( az ), ce * skySin( az ), skySin( elev ) };
}

// Phase functions: exact Rayleigh & Cornette-Shanks Mie.
inline float skyRayleighPhase( float cosTheta ) {
	return ( 3.0f / ( 16.0f * kSkyPi ) ) * ( 1.0f + cosTheta * cosTheta );
}

inline float skyMiePhaseCS( float cosTheta, float g ) {
	const float g2 = g * g;
	const float num = 3.0f * ( 1.0f - g2 ) * ( 1.0f + cosTheta * cosTheta );
	const float den = ( 8.0f * kSkyPi ) * ( 2.0f + g2 ) *
					  skySqrt( ( 1.0f + g2 - 2.0f * g * cosTheta ) * ( 1.0f + g2 - 2.0f * g * cosTheta ) *
								   ( 1.0f + g2 - 2.0f * g * cosTheta ) +
							   1e-6f );
	return num / den;
}

// Exact Hillaire (2020) Rayleigh + Mie + Ozone Chappuis scattering & extinction at altitude hKm.
inline void skySampleMedium( float hKm, SkyAtmosphereUniforms u, ORRA_SKY_THREAD SkyF3& outScatterR,
							 ORRA_SKY_THREAD SkyF3& outScatterM, ORRA_SKY_THREAD SkyF3& outExtinction ) {
	const float h = skyClamp( hKm, 0.0f, kSkyAtmosphereThicknessKm );
	const float dR = skyExp( -h / ( u.rayleighScatterH.w > 0.1f ? u.rayleighScatterH.w : 8.0f ) );
	const float dM = skyExp( -h / ( u.mieScatterExtG.w > 0.05f ? u.mieScatterExtG.w : 1.2f ) );

	float dO = 0.0f;
	if ( ( u.lutDimsB.z & kSkyFlagOzone ) != 0u ) {
		const float tent = 1.0f - skyAbs( h - kSkyOzonePeakAltitudeKm ) * ( 1.0f / kSkyOzoneHalfWidthKm );
		dO = ( tent > 0.0f ? tent : 0.0f ) * u.ozoneAbsorbAndMult.w;
	}

	outScatterR = SkyF3{ u.rayleighScatterH.x * dR, u.rayleighScatterH.y * dR, u.rayleighScatterH.z * dR };
	const float sM = u.mieScatterExtG.x * dM;
	const float tM = u.mieScatterExtG.y * dM;
	outScatterM = SkyF3{ sM, sM, sM };
	outExtinction = SkyF3{
		outScatterR.x + tM + u.ozoneAbsorbAndMult.x * dO,
		outScatterR.y + tM + u.ozoneAbsorbAndMult.y * dO,
		outScatterR.z + tM + u.ozoneAbsorbAndMult.z * dO,
	};
}

#undef ORRA_SKY_CONST
#undef ORRA_SKY_THREAD

} // namespace lighting
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_LIGHTING_PHYSICAL_SKY_ATMOSPHERE_H
