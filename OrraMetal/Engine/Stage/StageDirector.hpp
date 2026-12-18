#pragma once

// Engine-owned Performing Stage Director & Registry:
//   - Canonical catalog of all 60 Engine/Studio stage kinds plus extensible custom registration.
//   - Launch option parser (--stage <kind>, --stage=<kind>, --stage-seed <n>, --stage-ticks <n>)
//     with fail-loudly UnsupportedKind rejection and Levenshtein closest-match suggestions.
//   - Deterministic per-tick stage evaluation with bit-exact 64-bit state hashing.
//   - Real-time WCAG 2.3.1 / ITU-R BT.1702 photosensitive safety governor (<= 3.0 Hz flash & strobe).
//   - Built-in JSON-RPC 2.0 handler (stage.list, stage.load, stage.tick, stage.status, stage.unload,
//     stage.audit_safety) shared by both live Engine/runtime callers and remote stage/MCP bridges.

#include "Engine/Remote/Json.hpp"
#include "Engine/Stage/StageDirector.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::stage {

namespace detail {

inline constexpr double kStageTwoPi = 6.283185307179586476925286766559;
inline constexpr double kStageDegToRad = 0.01745329251994329576923690768489;

[[nodiscard]] inline uint64_t splitmix64( uint64_t& state ) noexcept {
	state += 0x9e3779b97f4a7c15ull;
	uint64_t z = state;
	z = ( z ^ ( z >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
	z = ( z ^ ( z >> 27u ) ) * 0x94d049bb133111ebull;
	return z ^ ( z >> 31u );
}

[[nodiscard]] inline double unit01FromU64( uint64_t bits ) noexcept {
	constexpr double kInv53 = 1.0 / 9007199254740992.0;
	return static_cast<double>( bits >> 11u ) * kInv53;
}

[[nodiscard]] inline uint64_t fnv1a64( std::string_view text ) noexcept {
	uint64_t h = 14695981039346656037ull;
	for ( const unsigned char ch : text ) {
		h ^= static_cast<uint64_t>( ch );
		h *= 1099511628211ull;
	}
	return h;
}

inline void hashMixU64( uint64_t& h, uint64_t value ) noexcept {
	uint64_t v = value + 0x9e3779b97f4a7c15ull;
	v = ( v ^ ( v >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
	v = ( v ^ ( v >> 27u ) ) * 0x94d049bb133111ebull;
	v ^= ( v >> 31u );
	h ^= v + 0x9e3779b97f4a7c15ull + ( h << 6u ) + ( h >> 2u );
}

inline void hashMixDouble( uint64_t& h, double value ) noexcept {
	static_assert( sizeof( double ) == sizeof( uint64_t ) );
	const double normalized = ( value == 0.0 ) ? 0.0 : value;
	uint64_t bits = 0ull;
	std::memcpy( &bits, &normalized, sizeof( bits ) );
	hashMixU64( h, bits );
}

inline void hashMixBool( uint64_t& h, bool value ) noexcept {
	hashMixU64( h, value ? 1ull : 0ull );
}

inline void hashMixString( uint64_t& h, std::string_view text ) noexcept {
	hashMixU64( h, static_cast<uint64_t>( text.size() ) );
	hashMixU64( h, fnv1a64( text ) );
}

[[nodiscard]] inline std::string formatHexU64( uint64_t value ) {
	char buf[24]{};
	std::snprintf( buf, sizeof( buf ), "0x%016llx", static_cast<unsigned long long>( value ) );
	return std::string( buf );
}

[[nodiscard]] inline std::string formatFixed( double value, int decimals = 2 ) {
	char buf[64]{};
	std::snprintf( buf, sizeof( buf ), "%.*f", decimals, value );
	return std::string( buf );
}

[[nodiscard]] inline std::string toLowerAscii( std::string_view input ) {
	std::string out;
	out.reserve( input.size() );
	for ( const unsigned char ch : input ) {
		out.push_back( static_cast<char>( std::tolower( ch ) ) );
	}
	return out;
}

[[nodiscard]] inline size_t editDistanceInsensitive( std::string_view a, std::string_view b ) {
	const std::string la = toLowerAscii( a );
	const std::string lb = toLowerAscii( b );
	const size_t n = la.size();
	const size_t m = lb.size();
	std::vector<size_t> prev( m + 1u, 0u );
	std::vector<size_t> curr( m + 1u, 0u );
	for ( size_t j = 0u; j <= m; ++j ) {
		prev[j] = j;
	}
	for ( size_t i = 1u; i <= n; ++i ) {
		curr[0u] = i;
		for ( size_t j = 1u; j <= m; ++j ) {
			const size_t cost = ( la[i - 1u] == lb[j - 1u] ) ? 0u : 1u;
			curr[j] = std::min( prev[j] + 1u, std::min( curr[j - 1u] + 1u, prev[j - 1u] + cost ) );
		}
		prev.swap( curr );
	}
	return prev[m];
}

[[nodiscard]] inline bool parseUint64Strict( std::string_view text, uint64_t& out ) noexcept {
	if ( text.empty() ) {
		return false;
	}
	for ( const char ch : text ) {
		if ( ch < '0' || ch > '9' ) {
			return false;
		}
	}
	uint64_t value = 0ull;
	const auto [ptr, ec] = std::from_chars( text.data(), text.data() + text.size(), value );
	if ( ec != std::errc() || ptr != text.data() + text.size() ) {
		return false;
	}
	out = value;
	return true;
}

[[nodiscard]] inline StageVec3 cctToLinearRgb( double kelvin ) noexcept {
	const double k = std::clamp( kelvin, 1000.0, 20000.0 ) / 100.0;
	double r = 255.0;
	double g = 255.0;
	double b = 255.0;
	if ( k <= 66.0 ) {
		r = 255.0;
		g = std::clamp( 99.4708025861 * std::log( std::max( k, 1.0 ) ) - 161.1195681661, 0.0, 255.0 );
		if ( k <= 19.0 ) {
			b = 0.0;
		} else {
			b = std::clamp( 138.5177312231 * std::log( k - 10.0 ) - 305.0447927307, 0.0, 255.0 );
		}
	} else {
		r = std::clamp( 329.698727446 * std::pow( k - 60.0, -0.1332047592 ), 0.0, 255.0 );
		g = std::clamp( 288.1221695283 * std::pow( k - 60.0, -0.0755148492 ), 0.0, 255.0 );
		b = 255.0;
	}
	const auto srgbToLinear = []( double s ) noexcept {
		const double c = std::clamp( s / 255.0, 0.0, 1.0 );
		return c <= 0.04045 ? ( c / 12.92 ) : std::pow( ( c + 0.055 ) / 1.055, 2.4 );
	};
	return StageVec3{ srgbToLinear( r ), srgbToLinear( g ), srgbToLinear( b ) };
}

[[nodiscard]] inline double compositeRelativeLuminance( double keyDimmer, double fillDimmer, double rimDimmer,
														double exposureEv ) noexcept {
	const double k = std::max( 0.0, keyDimmer );
	const double fi = std::max( 0.0, fillDimmer );
	const double r = std::max( 0.0, rimDimmer );
	const double rawBase = 0.65 * k + 0.23 * fi + 0.12 * r;
	const double energy = std::max( 0.0, rawBase * std::exp2( std::clamp( exposureEv, -12.0, 12.0 ) ) );
	return std::clamp( energy / ( 1.0 + energy ), 0.0, 1.0 );
}

// Online WCAG 2.3.1 / ITU-R BT.1702 opposing relative-luminance transition tracker.
// One general flash equals two opposing transitions where |delta L| >= threshold and darker state < 0.80.
struct WcagFlashMonitor {
	bool initialized = false;
	int direction = 0; // 0 = undecided, +1 = last transition rising, -1 = falling
	double minL = 0.0;
	double maxL = 0.0;
	double extremeL = 0.0;
	std::deque<double> transitionTimes{};
	double peakFlashesPerSec = 0.0;
	uint32_t totalTransitions = 0u;

	void reset() noexcept {
		initialized = false;
		direction = 0;
		minL = 0.0;
		maxL = 0.0;
		extremeL = 0.0;
		transitionTimes.clear();
		peakFlashesPerSec = 0.0;
		totalTransitions = 0u;
	}

	void pruneWindow( double nowSec ) noexcept {
		while ( !transitionTimes.empty() &&
				( nowSec - transitionTimes.front() ) >= kWcagSlidingWindowSeconds - 1.0e-6 ) {
			transitionTimes.pop_front();
		}
	}

	[[nodiscard]] int classifyCandidateTransition( double candidateLum, double thresh ) const noexcept {
		if ( !initialized ) {
			return 0;
		}
		const double curL = std::clamp( candidateLum, 0.0, 1.0 );
		if ( direction == 0 ) {
			if ( curL - minL >= thresh && minL < kWcagDarkStateRelativeLuminanceCeiling ) {
				return 1;
			}
			if ( maxL - curL >= thresh && curL < kWcagDarkStateRelativeLuminanceCeiling ) {
				return -1;
			}
			return 0;
		}
		if ( direction > 0 ) {
			if ( extremeL - curL >= thresh && curL < kWcagDarkStateRelativeLuminanceCeiling ) {
				return -1;
			}
			return 0;
		}
		if ( curL - extremeL >= thresh && extremeL < kWcagDarkStateRelativeLuminanceCeiling ) {
			return 1;
		}
		return 0;
	}

	[[nodiscard]] double clampToPreventTransition( double candidateLum, double thresh ) const noexcept {
		const double safeDelta = thresh * 0.85;
		const int dir = classifyCandidateTransition( candidateLum, thresh );
		if ( dir == 0 ) {
			return std::clamp( candidateLum, 0.0, 1.0 );
		}
		if ( direction == 0 ) {
			if ( dir > 0 ) {
				return std::clamp( minL + safeDelta, 0.0, 1.0 );
			}
			return std::clamp( maxL - safeDelta, 0.0, 1.0 );
		}
		if ( dir < 0 ) {
			return std::clamp( extremeL - safeDelta, 0.0, 1.0 );
		}
		return std::clamp( extremeL + safeDelta, 0.0, 1.0 );
	}

	[[nodiscard]] bool observe( double nowSec, double lum01, double thresh ) {
		const double curL = std::clamp( lum01, 0.0, 1.0 );
		pruneWindow( nowSec );
		if ( !initialized ) {
			initialized = true;
			direction = 0;
			minL = curL;
			maxL = curL;
			extremeL = curL;
			return false;
		}
		bool triggered = false;
		if ( direction == 0 ) {
			if ( curL - minL >= thresh && minL < kWcagDarkStateRelativeLuminanceCeiling ) {
				direction = 1;
				extremeL = curL;
				triggered = true;
			} else if ( maxL - curL >= thresh && curL < kWcagDarkStateRelativeLuminanceCeiling ) {
				direction = -1;
				extremeL = curL;
				triggered = true;
			} else {
				minL = std::min( minL, curL );
				maxL = std::max( maxL, curL );
			}
		} else if ( direction > 0 ) {
			if ( curL > extremeL ) {
				extremeL = curL;
			} else if ( extremeL - curL >= thresh && curL < kWcagDarkStateRelativeLuminanceCeiling ) {
				direction = -1;
				extremeL = curL;
				triggered = true;
			}
		} else {
			if ( curL < extremeL ) {
				extremeL = curL;
			} else if ( curL - extremeL >= thresh && extremeL < kWcagDarkStateRelativeLuminanceCeiling ) {
				direction = 1;
				extremeL = curL;
				triggered = true;
			}
		}
		if ( triggered ) {
			transitionTimes.push_back( nowSec );
			++totalTransitions;
		}
		const double currentHz = 0.5 * static_cast<double>( transitionTimes.size() );
		if ( currentHz > peakFlashesPerSec ) {
			peakFlashesPerSec = currentHz;
		}
		return triggered;
	}

	[[nodiscard]] double currentWindowFlashesPerSec() const noexcept {
		return 0.5 * static_cast<double>( transitionTimes.size() );
	}
};

struct StageParsedParams {
	bool hasStrobeRateHz = false;
	double strobeRateHz = 0.0;
	bool hasFlashRateHz = false;
	double flashRateHz = 0.0;
	bool hasFlashAmplitude = false;
	double flashAmplitude = 0.85;
	bool hasKeyDimmer = false;
	double keyDimmer = 1.0;
	bool hasFillDimmer = false;
	double fillDimmer = 0.45;
	bool hasRimDimmer = false;
	double rimDimmer = 0.35;
	bool hasKeyLux = false;
	double keyLux = 160.0;
	bool hasPortraitRatio = false;
	double portraitRatio = 2.5;
	bool hasNegativeFill = false;
	double negativeFill = 0.0;
	bool hasColorTemperatureK = false;
	double colorTemperatureK = 5600.0;
	bool hasExposureEv = false;
	double exposureEv = 0.0;
	bool hasFocalLengthMm = false;
	double focalLengthMm = 50.0;
	bool hasTStop = false;
	double tStop = 2.0;
	bool hasFocusDistanceM = false;
	double focusDistanceM = 3.5;
	bool hasAnamorphicSqueeze = false;
	double anamorphicSqueeze = 1.0;
	bool hasDutchRollDeg = false;
	double dutchRollDeg = 0.0;
	bool hasWindSpeedMps = false;
	double windSpeedMps = 12.0;
	bool hasWindAzimuthDeg = false;
	double windAzimuthDeg = 25.0;
	bool hasCloudCover = false;
	double cloudCover = 0.75;
	bool hasRainRateMmHr = false;
	double rainRateMmHr = 12.0;
	bool hasTemperatureC = false;
	double temperatureC = 12.0;
	bool hasHumidity = false;
	double humidity = 0.85;
	bool hasDischargeM3S = false;
	double dischargeM3S = 18.0;
	bool hasDecayMechanismId = false;
	uint32_t decayMechanismId = 0u;
	bool hasAgeYears = false;
	double ageYears = 15.0;
	bool hasMoisture = false;
	double moisture = 0.65;
	bool hasActorCount = false;
	uint32_t actorCount = 4u;
	bool hasBpm = false;
	double bpm = 120.0;
	bool hasFps = false;
	double fps = 24.0;
	bool reducedMotion = false;
};

[[nodiscard]] inline StageDiagnostic readOptionalNumber( const ::engine::remote::Json& obj, std::string_view keyA,
														 std::string_view keyB, double minVal, double maxVal,
														 bool& outPresent, double& outValue ) {
	const ::engine::remote::Json* found = obj.find( keyA );
	std::string_view usedKey = keyA;
	if ( !found && !keyB.empty() ) {
		found = obj.find( keyB );
		usedKey = keyB;
	}
	if ( !found ) {
		return StageDiagnostic::success();
	}
	if ( !found->isNumber() ) {
		return StageDiagnostic::failure( StageError::InvalidParameter,
										 "Parameter '" + std::string( usedKey ) + "' must be a finite number" );
	}
	const double v = found->number();
	if ( !std::isfinite( v ) || v < minVal || v > maxVal ) {
		return StageDiagnostic::failure( StageError::InvalidParameter,
										 "Parameter '" + std::string( usedKey ) + "' value " + formatFixed( v, 4 ) +
											 " is out of range [" + formatFixed( minVal, 2 ) + ", " +
											 formatFixed( maxVal, 2 ) + "]" );
	}
	outPresent = true;
	outValue = v;
	return StageDiagnostic::success();
}

[[nodiscard]] inline StageDiagnostic readOptionalUint( const ::engine::remote::Json& obj, std::string_view keyA,
													   std::string_view keyB, uint32_t minVal, uint32_t maxVal,
													   bool& outPresent, uint32_t& outValue ) {
	const ::engine::remote::Json* found = obj.find( keyA );
	std::string_view usedKey = keyA;
	if ( !found && !keyB.empty() ) {
		found = obj.find( keyB );
		usedKey = keyB;
	}
	if ( !found ) {
		return StageDiagnostic::success();
	}
	if ( !found->isNumber() || !found->isWhole() ) {
		return StageDiagnostic::failure( StageError::InvalidParameter,
										 "Parameter '" + std::string( usedKey ) + "' must be an integer" );
	}
	const int64_t raw = found->integer( -1 );
	if ( raw < static_cast<int64_t>( minVal ) || raw > static_cast<int64_t>( maxVal ) ) {
		return StageDiagnostic::failure( StageError::InvalidParameter,
										 "Parameter '" + std::string( usedKey ) + "' value " + std::to_string( raw ) +
											 " is out of range [" + std::to_string( minVal ) + ", " +
											 std::to_string( maxVal ) + "]" );
	}
	outPresent = true;
	outValue = static_cast<uint32_t>( raw );
	return StageDiagnostic::success();
}

[[nodiscard]] inline StageDiagnostic parseStageParamsObject( const ::engine::remote::Json& obj,
															 StageParsedParams& out ) {
	if ( !obj.isObject() ) {
		return StageDiagnostic::failure( StageError::InvalidParameter, "Stage params JSON must be a JSON object" );
	}
	out = StageParsedParams{};

	auto checkNum = [&]( std::string_view a, std::string_view b, double lo, double hi, bool& has, double& dst ) {
		return readOptionalNumber( obj, a, b, lo, hi, has, dst );
	};

	StageDiagnostic diag =
		checkNum( "strobe_rate_hz", "strobeRateHz", 0.0, 240.0, out.hasStrobeRateHz, out.strobeRateHz );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "flash_rate_hz", "flashRateHz", 0.0, 240.0, out.hasFlashRateHz, out.flashRateHz );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "flash_amplitude", "flashAmplitude", 0.0, 1.0, out.hasFlashAmplitude, out.flashAmplitude );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "key_dimmer", "keyDimmer", 0.0, 4.0, out.hasKeyDimmer, out.keyDimmer );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "fill_dimmer", "fillDimmer", 0.0, 4.0, out.hasFillDimmer, out.fillDimmer );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "rim_dimmer", "rimDimmer", 0.0, 4.0, out.hasRimDimmer, out.rimDimmer );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "key_lux", "keyLux", 0.01, 100000.0, out.hasKeyLux, out.keyLux );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "portrait_ratio", "portraitRatio", 1.0, 32.0, out.hasPortraitRatio, out.portraitRatio );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "negative_fill", "negativeFill", 0.0, 1.0, out.hasNegativeFill, out.negativeFill );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "color_temperature_k", "colorTemperatureK", 1000.0, 20000.0, out.hasColorTemperatureK,
					 out.colorTemperatureK );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "exposure_ev", "exposureEv", -12.0, 12.0, out.hasExposureEv, out.exposureEv );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "focal_length_mm", "focalLengthMm", 4.0, 2000.0, out.hasFocalLengthMm, out.focalLengthMm );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "t_stop", "tStop", 0.7, 64.0, out.hasTStop, out.tStop );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "focus_distance_m", "focusDistanceM", 0.05, 10000.0, out.hasFocusDistanceM, out.focusDistanceM );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "anamorphic_squeeze", "anamorphicSqueeze", 0.5, 4.0, out.hasAnamorphicSqueeze,
					 out.anamorphicSqueeze );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "dutch_roll_deg", "dutchRollDeg", -90.0, 90.0, out.hasDutchRollDeg, out.dutchRollDeg );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "wind_speed_mps", "windSpeedMps", 0.0, 150.0, out.hasWindSpeedMps, out.windSpeedMps );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "wind_azimuth_deg", "windAzimuthDeg", -360.0, 360.0, out.hasWindAzimuthDeg, out.windAzimuthDeg );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "cloud_cover", "cloudCover", 0.0, 1.0, out.hasCloudCover, out.cloudCover );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "rain_rate_mm_hr", "rainRateMmHr", 0.0, 500.0, out.hasRainRateMmHr, out.rainRateMmHr );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "temperature_c", "temperatureC", -80.0, 80.0, out.hasTemperatureC, out.temperatureC );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "humidity", "relativeHumidity", 0.0, 1.0, out.hasHumidity, out.humidity );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "discharge_m3s", "dischargeM3S", 0.0, 100000.0, out.hasDischargeM3S, out.dischargeM3S );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = readOptionalUint( obj, "decay_mechanism_id", "decayMechanismId", 0u, 47u, out.hasDecayMechanismId,
							 out.decayMechanismId );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "age_years", "ageYears", 0.0, 10000.0, out.hasAgeYears, out.ageYears );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "moisture", "moisture01", 0.0, 1.0, out.hasMoisture, out.moisture );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = readOptionalUint( obj, "actor_count", "actorCount", 0u, 10000u, out.hasActorCount, out.actorCount );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "bpm", "beatsPerMinute", 20.0, 300.0, out.hasBpm, out.bpm );
	if ( !diag.ok() ) {
		return diag;
	}
	diag = checkNum( "fps", "frameRate", 1.0, 240.0, out.hasFps, out.fps );
	if ( !diag.ok() ) {
		return diag;
	}
	if ( const auto* rm = obj.find( "reduced_motion" ) ) {
		if ( !rm->isBool() ) {
			return StageDiagnostic::failure( StageError::InvalidParameter,
											 "Parameter 'reduced_motion' must be a boolean" );
		}
		out.reducedMotion = rm->boolean();
	} else if ( const auto* rmCamel = obj.find( "reducedMotion" ) ) {
		if ( !rmCamel->isBool() ) {
			return StageDiagnostic::failure( StageError::InvalidParameter,
											 "Parameter 'reducedMotion' must be a boolean" );
		}
		out.reducedMotion = rmCamel->boolean();
	}
	return StageDiagnostic::success();
}

[[nodiscard]] inline uint64_t computeFrameStateHash( const StageTickFrameOutput& out ) noexcept {
	uint64_t h = 0xcbf29ce484222325ull;
	hashMixString( h, out.stageKind );
	hashMixU64( h, static_cast<uint64_t>( out.category ) );
	hashMixU64( h, out.seed );
	hashMixU64( h, out.tickIndex );
	hashMixDouble( h, out.elapsedSeconds );
	hashMixDouble( h, out.dtSeconds );

	const auto mixVec3 = [&]( const StageVec3& v ) noexcept {
		hashMixDouble( h, v.x );
		hashMixDouble( h, v.y );
		hashMixDouble( h, v.z );
	};

	mixVec3( out.camera.positionCm );
	mixVec3( out.camera.lookAtCm );
	hashMixDouble( h, out.camera.focalLengthMm );
	hashMixDouble( h, out.camera.apertureTStop );
	hashMixDouble( h, out.camera.focusDistanceM );
	hashMixDouble( h, out.camera.dutchRollDeg );
	hashMixDouble( h, out.camera.fovWarpFactor );
	hashMixDouble( h, out.camera.handheldTrauma01 );
	hashMixDouble( h, out.camera.exposureBiasEv );
	hashMixDouble( h, out.camera.anamorphicSqueeze );
	hashMixU64( h, out.camera.activeCameraRigIndex );
	hashMixBool( h, out.camera.lineOfActionCompliant );

	const auto mixLight = [&]( const StageLightChannelState& l ) noexcept {
		hashMixDouble( h, l.dimmer01 );
		hashMixDouble( h, l.commandedDimmer01 );
		hashMixDouble( h, l.luminanceNits );
		hashMixDouble( h, l.colorTemperatureK );
		hashMixDouble( h, l.strobeRateHz );
		hashMixDouble( h, l.commandedStrobeRateHz );
		mixVec3( l.positionCm );
		mixVec3( l.linearColorRgb );
	};
	mixLight( out.lighting.key );
	mixLight( out.lighting.fill );
	mixLight( out.lighting.rim );
	hashMixDouble( h, out.lighting.portraitKeyToFillRatio );
	hashMixDouble( h, out.lighting.negativeFillOcclusion01 );
	hashMixDouble( h, out.lighting.compositeRelativeLuminance01 );
	hashMixDouble( h, out.lighting.commandedRelativeLuminance01 );
	hashMixDouble( h, out.lighting.diPowerWindowLumaIre );

	hashMixDouble( h, out.weather.windSpeedMps );
	hashMixDouble( h, out.weather.windAzimuthDeg );
	hashMixDouble( h, out.weather.cloudCover01 );
	hashMixDouble( h, out.weather.rainRateMmHr );
	hashMixDouble( h, out.weather.temperatureC );
	hashMixDouble( h, out.weather.relativeHumidity01 );
	hashMixDouble( h, out.weather.fogExtinctionPerM );
	hashMixDouble( h, out.weather.visibilityM );
	hashMixDouble( h, out.weather.hydrologyDischargeM3S );
	hashMixDouble( h, out.weather.surfaceLiquidFilmMm );

	hashMixU64( h, out.materialDecay.decayMechanismId );
	hashMixDouble( h, out.materialDecay.ageYears );
	hashMixDouble( h, out.materialDecay.moisture01 );
	hashMixDouble( h, out.materialDecay.roughnessDelta );
	hashMixDouble( h, out.materialDecay.erosionDepthMm );
	hashMixDouble( h, out.materialDecay.porosity01 );
	hashMixDouble( h, out.materialDecay.thermalStressK );
	hashMixDouble( h, out.materialDecay.fractureDamage01 );

	hashMixU64( h, out.riggingAndCrowd.activeActorCount );
	hashMixDouble( h, out.riggingAndCrowd.ikPelvisHeightCm );
	hashMixDouble( h, out.riggingAndCrowd.ikSolveErrorMm );
	hashMixDouble( h, out.riggingAndCrowd.formationCohesion01 );
	hashMixDouble( h, out.riggingAndCrowd.audioSidechainGainDb );
	hashMixDouble( h, out.riggingAndCrowd.beatPhase01 );
	hashMixDouble( h, out.riggingAndCrowd.stlRobustness );
	hashMixU64( h, out.riggingAndCrowd.smpteFrameNumber );

	hashMixBool( h, out.safetyAudit.governorEnabled );
	hashMixBool( h, out.safetyAudit.flashClampedThisTick );
	hashMixBool( h, out.safetyAudit.strobeClampedThisTick );
	hashMixBool( h, out.safetyAudit.luminanceTransitionDetected );
	hashMixBool( h, out.safetyAudit.wcagCompliant );
	hashMixBool( h, out.safetyAudit.inputStimulusViolated );
	hashMixDouble( h, out.safetyAudit.effectiveStrobeRateHz );
	hashMixDouble( h, out.safetyAudit.windowFlashesPerSec );
	hashMixDouble( h, out.safetyAudit.peakFlashesPerSec );
	hashMixDouble( h, out.safetyAudit.peakCommandedFlashesPerSec );
	hashMixU64( h, out.safetyAudit.transitionsInLastSecond );
	hashMixU64( h, out.safetyAudit.totalSafetyInterventions );
	hashMixU64( h, out.safetyAudit.strobeClampCount );
	hashMixU64( h, out.safetyAudit.flashClampCount );
	hashMixU64( h, out.safetyAudit.firstInterventionTick );
	return h;
}

[[nodiscard]] inline ::engine::remote::Json vec3ToJson( const StageVec3& v ) {
	return ::engine::remote::Json::array().push( v.x ).push( v.y ).push( v.z );
}

[[nodiscard]] inline ::engine::remote::Json lightChannelToJson( const StageLightChannelState& l ) {
	return ::engine::remote::Json::object()
		.set( "dimmer01", l.dimmer01 )
		.set( "commanded_dimmer01", l.commandedDimmer01 )
		.set( "luminance_nits", l.luminanceNits )
		.set( "color_temperature_k", l.colorTemperatureK )
		.set( "strobe_rate_hz", l.strobeRateHz )
		.set( "commanded_strobe_rate_hz", l.commandedStrobeRateHz )
		.set( "position_cm", vec3ToJson( l.positionCm ) )
		.set( "linear_color_rgb", vec3ToJson( l.linearColorRgb ) );
}

[[nodiscard]] inline ::engine::remote::Json safetyAuditToJson( const StagePhotosensitiveAudit& a ) {
	return ::engine::remote::Json::object()
		.set( "standard", "WCAG 2.3.1 / ITU-R BT.1702" )
		.set( "governor_enabled", a.governorEnabled )
		.set( "output_wcag_compliant", a.wcagCompliant )
		.set( "input_stimulus_violated", a.inputStimulusViolated )
		.set( "flash_clamped_this_tick", a.flashClampedThisTick )
		.set( "strobe_clamped_this_tick", a.strobeClampedThisTick )
		.set( "luminance_transition_detected", a.luminanceTransitionDetected )
		.set( "max_flashes_per_second", a.maxAllowedFlashesPerSec )
		.set( "max_luminance_delta_per_flash", a.luminanceDeltaThreshold )
		.set( "dark_state_ceiling", kWcagDarkStateRelativeLuminanceCeiling )
		.set( "commanded_strobe_rate_hz", a.commandedStrobeRateHz )
		.set( "effective_strobe_rate_hz", a.effectiveStrobeRateHz )
		.set( "window_flashes_per_sec", a.windowFlashesPerSec )
		.set( "peak_governed_flashes_per_sec", a.peakFlashesPerSec )
		.set( "commanded_window_flashes_per_sec", a.commandedWindowFlashesPerSec )
		.set( "peak_commanded_flashes_per_sec", a.peakCommandedFlashesPerSec )
		.set( "transitions_in_last_second", a.transitionsInLastSecond )
		.set( "total_safety_interventions", a.totalSafetyInterventions )
		.set( "strobe_clamp_count", a.strobeClampCount )
		.set( "flash_clamp_count", a.flashClampCount )
		.set( "first_intervention_tick", a.firstInterventionTick )
		.set( "summary", a.summary );
}

[[nodiscard]] inline ::engine::remote::Json tickFrameToJson( const StageTickFrameOutput& frame ) {
	return ::engine::remote::Json::object()
		.set( "stage_kind", frame.stageKind )
		.set( "category", stageCategoryName( frame.category ) )
		.set( "seed", static_cast<int64_t>( frame.seed ) )
		.set( "tick_index", static_cast<int64_t>( frame.tickIndex ) )
		.set( "elapsed_seconds", frame.elapsedSeconds )
		.set( "dt_seconds", frame.dtSeconds )
		.set( "frame_state_hash", formatHexU64( frame.frameStateHash ) )
		.set( "camera", ::engine::remote::Json::object()
							.set( "position_cm", vec3ToJson( frame.camera.positionCm ) )
							.set( "look_at_cm", vec3ToJson( frame.camera.lookAtCm ) )
							.set( "focal_length_mm", frame.camera.focalLengthMm )
							.set( "aperture_t_stop", frame.camera.apertureTStop )
							.set( "focus_distance_m", frame.camera.focusDistanceM )
							.set( "dutch_roll_deg", frame.camera.dutchRollDeg )
							.set( "fov_warp_factor", frame.camera.fovWarpFactor )
							.set( "handheld_trauma01", frame.camera.handheldTrauma01 )
							.set( "exposure_bias_ev", frame.camera.exposureBiasEv )
							.set( "anamorphic_squeeze", frame.camera.anamorphicSqueeze )
							.set( "active_camera_rig_index", frame.camera.activeCameraRigIndex )
							.set( "line_of_action_compliant", frame.camera.lineOfActionCompliant ) )
		.set( "lighting", ::engine::remote::Json::object()
							  .set( "key", lightChannelToJson( frame.lighting.key ) )
							  .set( "fill", lightChannelToJson( frame.lighting.fill ) )
							  .set( "rim", lightChannelToJson( frame.lighting.rim ) )
							  .set( "portrait_key_to_fill_ratio", frame.lighting.portraitKeyToFillRatio )
							  .set( "negative_fill_occlusion01", frame.lighting.negativeFillOcclusion01 )
							  .set( "composite_relative_luminance01", frame.lighting.compositeRelativeLuminance01 )
							  .set( "commanded_relative_luminance01", frame.lighting.commandedRelativeLuminance01 )
							  .set( "di_power_window_luma_ire", frame.lighting.diPowerWindowLumaIre ) )
		.set( "weather", ::engine::remote::Json::object()
							 .set( "wind_speed_mps", frame.weather.windSpeedMps )
							 .set( "wind_azimuth_deg", frame.weather.windAzimuthDeg )
							 .set( "cloud_cover01", frame.weather.cloudCover01 )
							 .set( "rain_rate_mm_hr", frame.weather.rainRateMmHr )
							 .set( "temperature_c", frame.weather.temperatureC )
							 .set( "relative_humidity01", frame.weather.relativeHumidity01 )
							 .set( "fog_extinction_per_m", frame.weather.fogExtinctionPerM )
							 .set( "visibility_m", frame.weather.visibilityM )
							 .set( "hydrology_discharge_m3s", frame.weather.hydrologyDischargeM3S )
							 .set( "surface_liquid_film_mm", frame.weather.surfaceLiquidFilmMm ) )
		.set( "material_decay", ::engine::remote::Json::object()
									.set( "decay_mechanism_id", frame.materialDecay.decayMechanismId )
									.set( "age_years", frame.materialDecay.ageYears )
									.set( "moisture01", frame.materialDecay.moisture01 )
									.set( "roughness_delta", frame.materialDecay.roughnessDelta )
									.set( "erosion_depth_mm", frame.materialDecay.erosionDepthMm )
									.set( "porosity01", frame.materialDecay.porosity01 )
									.set( "thermal_stress_k", frame.materialDecay.thermalStressK )
									.set( "fracture_damage01", frame.materialDecay.fractureDamage01 ) )
		.set( "rigging_and_crowd",
			  ::engine::remote::Json::object()
				  .set( "active_actor_count", frame.riggingAndCrowd.activeActorCount )
				  .set( "ik_pelvis_height_cm", frame.riggingAndCrowd.ikPelvisHeightCm )
				  .set( "ik_solve_error_mm", frame.riggingAndCrowd.ikSolveErrorMm )
				  .set( "formation_cohesion01", frame.riggingAndCrowd.formationCohesion01 )
				  .set( "audio_sidechain_gain_db", frame.riggingAndCrowd.audioSidechainGainDb )
				  .set( "beat_phase01", frame.riggingAndCrowd.beatPhase01 )
				  .set( "stl_robustness", frame.riggingAndCrowd.stlRobustness )
				  .set( "smpte_frame_number", static_cast<int64_t>( frame.riggingAndCrowd.smpteFrameNumber ) ) )
		.set( "safety_audit", safetyAuditToJson( frame.safetyAudit ) );
}

[[nodiscard]] inline ::engine::remote::Json metadataToJson( const StageKindMetadata& meta ) {
	return ::engine::remote::Json::object()
		.set( "kind", meta.kindName )
		.set( "category", stageCategoryName( meta.category ) )
		.set( "title", meta.title )
		.set( "domain_owner", meta.domainOwner )
		.set( "supports_live_tick", meta.supportsLiveTick )
		.set( "requires_gpu", meta.requiresGpu )
		.set( "default_duration_ticks", meta.defaultDurationTicks )
		.set( "canonical", meta.isCanonical );
}

} // namespace detail

// ============================================================================
// StageRegistry: Canonical 60-Kind Catalog + Extensible Application Stages
// ============================================================================

class StageRegistry {
public:
	StageRegistry() { registerCanonicalKinds(); }

	[[nodiscard]] size_t count() const noexcept { return kinds_.size(); }
	[[nodiscard]] size_t canonicalCount() const noexcept { return canonicalCount_; }
	[[nodiscard]] size_t customCount() const noexcept { return kinds_.size() - canonicalCount_; }

	[[nodiscard]] const std::vector<StageKindMetadata>& all() const noexcept { return kinds_; }

	[[nodiscard]] std::vector<StageKindMetadata> byCategory( StageCategory category ) const {
		std::vector<StageKindMetadata> out;
		for ( const StageKindMetadata& meta : kinds_ ) {
			if ( meta.category == category ) {
				out.push_back( meta );
			}
		}
		return out;
	}

	[[nodiscard]] const StageKindMetadata* find( std::string_view kindName,
												 bool caseInsensitive = false ) const noexcept {
		const auto exact = indexByKind_.find( kindName );
		if ( exact != indexByKind_.end() ) {
			return &kinds_[exact->second];
		}
		if ( caseInsensitive ) {
			const std::string lower = detail::toLowerAscii( kindName );
			const auto folded = indexByLower_.find( lower );
			if ( folded != indexByLower_.end() ) {
				return &kinds_[folded->second];
			}
		}
		return nullptr;
	}

	[[nodiscard]] bool contains( std::string_view kindName, bool caseInsensitive = false ) const noexcept {
		return find( kindName, caseInsensitive ) != nullptr;
	}

	[[nodiscard]] const StageEvaluatorFn* findCustomEvaluator( std::string_view kindName ) const noexcept {
		const auto it = customEvaluators_.find( kindName );
		return it == customEvaluators_.end() ? nullptr : &it->second;
	}

	[[nodiscard]] StageDiagnostic registerCustomStage( StageKindMetadata metadata, StageEvaluatorFn evaluator = {} ) {
		if ( metadata.kindName.empty() ) {
			return StageDiagnostic::failure( StageError::InvalidParameter,
											 "Custom stage kindName must not be empty" );
		}
		for ( const unsigned char ch : metadata.kindName ) {
			if ( std::isspace( ch ) != 0 ) {
				return StageDiagnostic::failure( StageError::InvalidParameter,
												 "Custom stage kindName '" + metadata.kindName +
													 "' must not contain whitespace" );
			}
		}
		if ( contains( metadata.kindName, true ) ) {
			return StageDiagnostic::failure( StageError::InvalidParameter,
											 "Stage kind '" + metadata.kindName + "' is already registered" );
		}
		if ( metadata.title.empty() ) {
			metadata.title = metadata.kindName;
		}
		if ( metadata.domainOwner.empty() ) {
			const size_t dot = metadata.kindName.find( '.' );
			metadata.domainOwner =
				( dot == std::string::npos ) ? std::string( "custom" ) : metadata.kindName.substr( 0u, dot );
		}
		if ( metadata.defaultDurationTicks == 0u ) {
			metadata.defaultDurationTicks = 600u;
		}
		metadata.isCanonical = false;

		const size_t idx = kinds_.size();
		const std::string key = metadata.kindName;
		const std::string lower = detail::toLowerAscii( key );
		kinds_.push_back( std::move( metadata ) );
		indexByKind_.emplace( key, idx );
		indexByLower_.emplace( lower, idx );
		if ( evaluator ) {
			customEvaluators_.emplace( key, std::move( evaluator ) );
		}
		return StageDiagnostic::success();
	}

	[[nodiscard]] std::vector<std::string> suggestClosest( std::string_view rejectedKind,
														   size_t maxSuggestions = 3u ) const {
		if ( kinds_.empty() || maxSuggestions == 0u ) {
			return {};
		}
		const std::string queryLower = detail::toLowerAscii( rejectedKind );
		struct Scored {
			size_t score = 0u;
			std::string kind{};
		};
		std::vector<Scored> ranked;
		ranked.reserve( kinds_.size() );
		for ( const StageKindMetadata& meta : kinds_ ) {
			const std::string candLower = detail::toLowerAscii( meta.kindName );
			size_t dist = detail::editDistanceInsensitive( queryLower, candLower );
			if ( !queryLower.empty() && candLower.find( queryLower ) != std::string::npos ) {
				dist = ( dist > 2u ) ? ( dist - 2u ) : 0u;
			}
			if ( !queryLower.empty() && queryLower.find( candLower ) != std::string::npos ) {
				dist = ( dist > 1u ) ? ( dist - 1u ) : 0u;
			}
			ranked.push_back( Scored{ dist, meta.kindName } );
		}
		std::sort( ranked.begin(), ranked.end(), []( const Scored& a, const Scored& b ) {
			if ( a.score != b.score ) {
				return a.score < b.score;
			}
			return a.kind < b.kind;
		} );
		const size_t take = std::min( maxSuggestions, ranked.size() );
		std::vector<std::string> out;
		out.reserve( take );
		for ( size_t i = 0u; i < take; ++i ) {
			out.push_back( std::move( ranked[i].kind ) );
		}
		return out;
	}

	[[nodiscard]] StageDiagnostic buildUnsupportedKindDiagnostic( std::string_view rejectedKind ) const {
		std::vector<std::string> suggestions = suggestClosest( rejectedKind, 3u );
		std::string msg = "Unsupported stage kind '" + std::string( rejectedKind ) + "'.";
		if ( !suggestions.empty() ) {
			msg += " Closest valid kinds: ";
			for ( size_t i = 0u; i < suggestions.size(); ++i ) {
				if ( i > 0u ) {
					msg += ", ";
				}
				msg += suggestions[i];
			}
			msg += ".";
		}
		msg += " Use stage.list to inspect all " + std::to_string( kinds_.size() ) + " registered stage kinds.";
		return StageDiagnostic::failure( StageError::UnsupportedKind, std::move( msg ), std::string( rejectedKind ),
										 std::move( suggestions ) );
	}

private:
	void registerCanonicalKinds() {
		const auto specs = canonicalStageKindSpecs();
		kinds_.reserve( specs.size() );
		for ( const CanonicalStageKindSpec& spec : specs ) {
			StageKindMetadata meta{};
			meta.kindName = std::string( spec.kindName );
			meta.category = spec.category;
			meta.title = std::string( spec.title );
			meta.domainOwner = std::string( spec.domainOwner );
			meta.supportsLiveTick = spec.supportsLiveTick;
			meta.requiresGpu = spec.requiresGpu;
			meta.defaultDurationTicks = spec.defaultDurationTicks;
			meta.isCanonical = true;

			const size_t idx = kinds_.size();
			const std::string lower = detail::toLowerAscii( meta.kindName );
			indexByKind_.emplace( meta.kindName, idx );
			indexByLower_.emplace( lower, idx );
			kinds_.push_back( std::move( meta ) );
		}
		canonicalCount_ = kinds_.size();
	}

	std::vector<StageKindMetadata> kinds_{};
	std::map<std::string, size_t, std::less<>> indexByKind_{};
	std::map<std::string, size_t, std::less<>> indexByLower_{};
	std::map<std::string, StageEvaluatorFn, std::less<>> customEvaluators_{};
	size_t canonicalCount_ = 0u;
};

// ============================================================================
// StageDirector: Per-Tick Performing Core, Safety Governor & Remote JSON-RPC
// ============================================================================

class StageDirector {
public:
	static constexpr std::string_view kPrimarySlot = "primary";

	explicit StageDirector( StageDirectorConfig config = {} ) : config_( config ), registry_() {}

	StageDirector( StageDirectorConfig config, StageRegistry registry )
		: config_( config ), registry_( std::move( registry ) ) {}

	[[nodiscard]] static ::engine::core::ConfigResult<StageDirector>
	fromConfigRegistry( ::engine::core::ConfigRegistry& configRegistry ) {
		auto loaded = loadStageDirectorConfig( configRegistry );
		if ( !loaded ) {
			return ::engine::core::configErr<StageDirector>( std::move( loaded ).error() );
		}
		return ::engine::core::configOk<StageDirector>( StageDirector( *loaded.value() ) );
	}

	[[nodiscard]] const StageDirectorConfig& config() const noexcept { return config_; }
	[[nodiscard]] StageRegistry& registry() noexcept { return registry_; }
	[[nodiscard]] const StageRegistry& registry() const noexcept { return registry_; }

	[[nodiscard]] bool isLoaded( std::string_view slot = kPrimarySlot ) const noexcept {
		return slots_.find( slot ) != slots_.end();
	}

	[[nodiscard]] size_t activeStageCount() const noexcept { return slots_.size(); }
	[[nodiscard]] const std::string& activeSlot() const noexcept { return activeSlot_; }

	[[nodiscard]] const StageTickFrameOutput* lastFrame( std::string_view slot = kPrimarySlot ) const noexcept {
		const auto it = slots_.find( slot );
		if ( it == slots_.end() || !it->second.hasLastFrame ) {
			return nullptr;
		}
		return &it->second.lastFrame;
	}

	// ------------------------------------------------------------------------
	// Launch Option Parsing (--stage <kind>, --stage=<kind>, --stage-seed, --stage-ticks)
	// ------------------------------------------------------------------------

	[[nodiscard]] StageDiagnostic parseLaunchOption( int argc, const char* const* argv,
													 StageLaunchOption& outOption ) const {
		if ( argc < 0 || ( argc > 0 && argv == nullptr ) ) {
			return StageDiagnostic::failure( StageError::InvalidLaunchArg, "Null argv passed to parseLaunchOption" );
		}
		std::vector<std::string_view> views;
		views.reserve( static_cast<size_t>( argc ) );
		for ( int i = 0; i < argc; ++i ) {
			views.emplace_back( argv[i] != nullptr ? argv[i] : "" );
		}
		return parseLaunchOption( std::span<const std::string_view>( views.data(), views.size() ), outOption );
	}

	[[nodiscard]] StageDiagnostic parseLaunchOption( std::span<const std::string_view> args,
													 StageLaunchOption& outOption ) const {
		outOption = StageLaunchOption{};
		outOption.seed = config_.deterministicDefaultSeed;

		bool sawStageArg = false;
		bool sawAuxStageArg = false;

		for ( size_t i = 0u; i < args.size(); ++i ) {
			const std::string_view arg = args[i];
			if ( arg == "--stage" ) {
				if ( i + 1u >= args.size() || args[i + 1u].empty() || args[i + 1u].starts_with( "--" ) ) {
					return StageDiagnostic::failure( StageError::InvalidLaunchArg,
													 "Launch option '--stage' requires a stage kind argument" );
				}
				sawStageArg = true;
				outOption.stageKind = std::string( args[++i] );
			} else if ( arg.starts_with( "--stage=" ) ) {
				const std::string_view val = arg.substr( 8u );
				if ( val.empty() ) {
					return StageDiagnostic::failure( StageError::InvalidLaunchArg,
													 "Launch option '--stage=' requires a non-empty stage kind" );
				}
				sawStageArg = true;
				outOption.stageKind = std::string( val );
			} else if ( arg == "--stage-seed" || arg.starts_with( "--stage-seed=" ) ) {
				std::string_view raw;
				if ( arg == "--stage-seed" ) {
					if ( i + 1u >= args.size() ) {
						return StageDiagnostic::failure( StageError::InvalidLaunchArg,
														 "Launch option '--stage-seed' requires an integer seed" );
					}
					raw = args[++i];
				} else {
					raw = arg.substr( 13u );
				}
				uint64_t parsedSeed = 0ull;
				if ( !detail::parseUint64Strict( raw, parsedSeed ) ) {
					return StageDiagnostic::failure( StageError::InvalidLaunchArg,
													 "Invalid '--stage-seed' value '" + std::string( raw ) +
														 "': expected non-negative integer" );
				}
				sawAuxStageArg = true;
				outOption.seed = parsedSeed;
				outOption.hasExplicitSeed = true;
			} else if ( arg == "--stage-ticks" || arg.starts_with( "--stage-ticks=" ) ) {
				std::string_view raw;
				if ( arg == "--stage-ticks" ) {
					if ( i + 1u >= args.size() ) {
						return StageDiagnostic::failure( StageError::InvalidLaunchArg,
														 "Launch option '--stage-ticks' requires a positive integer" );
					}
					raw = args[++i];
				} else {
					raw = arg.substr( 14u );
				}
				uint64_t parsedTicks = 0ull;
				if ( !detail::parseUint64Strict( raw, parsedTicks ) || parsedTicks == 0ull ||
					 parsedTicks > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) ) {
					return StageDiagnostic::failure( StageError::InvalidLaunchArg,
													 "Invalid '--stage-ticks' value '" + std::string( raw ) +
														 "': expected positive 32-bit integer" );
				}
				sawAuxStageArg = true;
				outOption.tickCount = static_cast<uint32_t>( parsedTicks );
				outOption.hasExplicitTickCount = true;
			} else if ( arg == "--stage-params" || arg.starts_with( "--stage-params=" ) ) {
				std::string_view raw;
				if ( arg == "--stage-params" ) {
					if ( i + 1u >= args.size() ) {
						return StageDiagnostic::failure( StageError::InvalidLaunchArg,
														 "Launch option '--stage-params' requires a JSON object" );
					}
					raw = args[++i];
				} else {
					raw = arg.substr( 15u );
				}
				sawAuxStageArg = true;
				outOption.paramsJson = std::string( raw );
			}
		}

		if ( !sawStageArg ) {
			if ( sawAuxStageArg ) {
				return StageDiagnostic::failure(
					StageError::InvalidLaunchArg,
					"Stage launch modifiers (--stage-seed / --stage-ticks / --stage-params) require '--stage <kind>'" );
			}
			outOption.requested = false;
			return StageDiagnostic::success();
		}

		const bool allowCaseFold = !config_.strictRejectUnknownKind;
		const StageKindMetadata* meta = registry_.find( outOption.stageKind, allowCaseFold );
		if ( !meta ) {
			return registry_.buildUnsupportedKindDiagnostic( outOption.stageKind );
		}

		// Validate paramsJson eagerly so bad launch JSON fails immediately at startup.
		if ( !outOption.paramsJson.empty() ) {
			auto parsed = ::engine::remote::Json::parse( outOption.paramsJson );
			if ( !parsed ) {
				return StageDiagnostic::failure( StageError::InvalidLaunchArg,
												 "Invalid JSON in '--stage-params': " + parsed.error().message );
			}
			detail::StageParsedParams checked{};
			StageDiagnostic paramDiag = detail::parseStageParamsObject( parsed.value(), checked );
			if ( !paramDiag.ok() ) {
				return StageDiagnostic::failure( StageError::InvalidLaunchArg, paramDiag.message );
			}
		}

		outOption.requested = true;
		outOption.stageKind = meta->kindName;
		if ( !outOption.hasExplicitTickCount ) {
			outOption.tickCount = meta->defaultDurationTicks;
		}
		return StageDiagnostic::success();
	}

	[[nodiscard]] StageDiagnostic loadFromLaunchOption( const StageLaunchOption& option,
														std::string_view slot = kPrimarySlot ) {
		if ( !option.requested ) {
			return StageDiagnostic::failure( StageError::InvalidLaunchArg,
											 "StageLaunchOption was not requested (--stage not provided)" );
		}
		return loadStageSlot( slot, option.stageKind, option.paramsJson, option.seed );
	}

	// ------------------------------------------------------------------------
	// Lifecycle: Load / Per-Tick Evaluation / Unload / Status / Safety Audit
	// ------------------------------------------------------------------------

	[[nodiscard]] StageDiagnostic loadStage( std::string_view kind, std::string_view paramsJson = "{}",
											 std::optional<uint64_t> seed = std::nullopt ) {
		return loadStageSlot( kPrimarySlot, kind, paramsJson, seed );
	}

	[[nodiscard]] StageDiagnostic loadStageSlot( std::string_view slotName, std::string_view kind,
												 std::string_view paramsJson = "{}",
												 std::optional<uint64_t> seed = std::nullopt ) {
		if ( slotName.empty() ) {
			return StageDiagnostic::failure( StageError::InvalidParameter, "Stage slot name must not be empty" );
		}
		if ( kind.empty() ) {
			return registry_.buildUnsupportedKindDiagnostic( kind );
		}
		const bool allowCaseFold = !config_.strictRejectUnknownKind;
		const StageKindMetadata* meta = registry_.find( kind, allowCaseFold );
		if ( !meta ) {
			return registry_.buildUnsupportedKindDiagnostic( kind );
		}

		const bool replacingExisting = ( slots_.find( slotName ) != slots_.end() );
		if ( !replacingExisting && slots_.size() >= static_cast<size_t>( config_.maxActiveStages ) ) {
			return StageDiagnostic::failure(
				StageError::InvalidParameter,
				"Active stage slot capacity reached (" + std::to_string( config_.maxActiveStages ) +
					" max_active_stages); unload a stage before loading slot '" + std::string( slotName ) + "'" );
		}

		const std::string normalizedParams = paramsJson.empty() ? std::string( "{}" ) : std::string( paramsJson );
		auto parsedJson = ::engine::remote::Json::parse( normalizedParams );
		if ( !parsedJson ) {
			return StageDiagnostic::failure( StageError::InvalidParameter,
											 "Malformed stage params JSON: " + parsedJson.error().message );
		}
		detail::StageParsedParams parsedParams{};
		StageDiagnostic paramDiag = detail::parseStageParamsObject( parsedJson.value(), parsedParams );
		if ( !paramDiag.ok() ) {
			return paramDiag;
		}

		const uint64_t effectiveSeed = seed.value_or( config_.deterministicDefaultSeed );
		SlotState state{};
		state.slotName = std::string( slotName );
		state.metadata = *meta;
		state.paramsJson = parsedJson.value().text();
		state.params = parsedParams;
		state.seed = effectiveSeed;
		state.rngState = effectiveSeed ^ detail::fnv1a64( meta->kindName ) ^ detail::fnv1a64( state.paramsJson );
		if ( state.rngState == 0ull ) {
			state.rngState = 0x9e3779b97f4a7c15ull;
		}
		state.tickIndex = 0ull;
		state.elapsedSeconds = 0.0;
		state.governedFlashMonitor.reset();
		state.commandedFlashMonitor.reset();
		state.totalSafetyInterventions = 0u;
		state.strobeClampCount = 0u;
		state.flashClampCount = 0u;
		state.firstInterventionTick = 0u;
		state.inputStimulusViolated = false;
		state.hasLastFrame = false;

		slots_.insert_or_assign( std::string( slotName ), std::move( state ) );
		activeSlot_ = std::string( slotName );
		return StageDiagnostic::success();
	}

	[[nodiscard]] StageDiagnostic tick( StageTickFrameOutput& outFrame ) {
		return tickSlot( activeSlot_, 1.0 / config_.defaultTickHz, outFrame );
	}

	[[nodiscard]] StageDiagnostic tick( double dtSeconds, StageTickFrameOutput& outFrame ) {
		return tickSlot( activeSlot_, dtSeconds, outFrame );
	}

	[[nodiscard]] StageDiagnostic tickSlot( std::string_view slotName, double dtSeconds,
											StageTickFrameOutput& outFrame ) {
		const auto it = slots_.find( slotName );
		if ( it == slots_.end() ) {
			return StageDiagnostic::failure( StageError::NotLoaded,
											 "No stage is loaded in slot '" + std::string( slotName ) +
												 "'; call loadStage or stage.load first" );
		}
		if ( !std::isfinite( dtSeconds ) || dtSeconds <= 0.0 || dtSeconds > 10.0 ) {
			return StageDiagnostic::failure( StageError::InvalidParameter,
											 "Tick dtSeconds must be finite and in (0, 10]" );
		}

		SlotState& slot = it->second;
		++slot.tickIndex;
		slot.elapsedSeconds += dtSeconds;

		const uint64_t sample64 = detail::splitmix64( slot.rngState );
		const double unit01 = detail::unit01FromU64( sample64 );

		StageTickFrameOutput frame{};
		frame.stageKind = slot.metadata.kindName;
		frame.category = slot.metadata.category;
		frame.seed = slot.seed;
		frame.tickIndex = slot.tickIndex;
		frame.elapsedSeconds = slot.elapsedSeconds;
		frame.dtSeconds = dtSeconds;

		evaluateCanonicalState( slot, sample64, unit01, frame );

		if ( const StageEvaluatorFn* customEval = registry_.findCustomEvaluator( slot.metadata.kindName ) ) {
			StageEvalContext ctx{};
			ctx.stageKind = slot.metadata.kindName;
			ctx.category = slot.metadata.category;
			ctx.seed = slot.seed;
			ctx.tickIndex = slot.tickIndex;
			ctx.elapsedSeconds = slot.elapsedSeconds;
			ctx.dtSeconds = dtSeconds;
			ctx.deterministicSample64 = sample64;
			ctx.deterministicUnit01 = unit01;
			ctx.paramsJson = slot.paramsJson;
			( *customEval )( ctx, frame );
		}

		applyWcagPhotosensitiveGovernor( slot, frame );
		frame.frameStateHash = detail::computeFrameStateHash( frame );

		slot.lastFrame = frame;
		slot.hasLastFrame = true;
		outFrame = std::move( frame );
		return StageDiagnostic::success();
	}

	[[nodiscard]] StageDiagnostic unloadStage() { return unloadStageSlot( activeSlot_ ); }

	[[nodiscard]] StageDiagnostic unloadStageSlot( std::string_view slotName ) {
		const auto it = slots_.find( slotName );
		if ( it == slots_.end() ) {
			return StageDiagnostic::failure( StageError::NotLoaded,
											 "Cannot unload slot '" + std::string( slotName ) + "': no stage loaded" );
		}
		slots_.erase( it );
		if ( activeSlot_ == slotName ) {
			activeSlot_ = slots_.empty() ? std::string( kPrimarySlot ) : slots_.begin()->first;
		}
		return StageDiagnostic::success();
	}

	void unloadAllStages() noexcept {
		slots_.clear();
		activeSlot_ = std::string( kPrimarySlot );
	}

	[[nodiscard]] StageDiagnostic auditSafety( StagePhotosensitiveAudit& outAudit,
											   std::string_view slotName = {} ) const {
		const std::string_view target = slotName.empty() ? std::string_view( activeSlot_ ) : slotName;
		const auto it = slots_.find( target );
		if ( it == slots_.end() ) {
			return StageDiagnostic::failure( StageError::NotLoaded,
											 "No stage loaded in slot '" + std::string( target ) + "' for safety audit" );
		}
		const SlotState& slot = it->second;
		if ( slot.hasLastFrame ) {
			outAudit = slot.lastFrame.safetyAudit;
		} else {
			outAudit = StagePhotosensitiveAudit{};
			outAudit.governorEnabled = config_.enforceWcagPhotosensitiveGovernor;
			outAudit.maxAllowedFlashesPerSec = config_.maxFlashesPerSecond;
			outAudit.luminanceDeltaThreshold = config_.maxLuminanceDeltaPerFlash;
			outAudit.wcagCompliant = true;
			outAudit.summary = "Stage loaded; awaiting first tick for WCAG 2.3.1 / ITU-R BT.1702 audit.";
		}
		return StageDiagnostic::success();
	}

	[[nodiscard]] std::string statusJson( std::string_view slotName = {} ) const {
		return buildStatusJsonObject( slotName ).text();
	}

	// Runs two isolated StageDirector evaluations with identical config, kind, params, and seed
	// and proves bit-identical frameStateHash at every tick.
	[[nodiscard]] StageDiagnostic verifyDeterminism( std::string_view kind, std::string_view paramsJson, uint64_t seed,
													 uint32_t ticks, double dtSeconds,
													 std::vector<uint64_t>* outHashes = nullptr ) const {
		if ( ticks == 0u || !std::isfinite( dtSeconds ) || dtSeconds <= 0.0 ) {
			return StageDiagnostic::failure( StageError::InvalidParameter,
											 "verifyDeterminism requires ticks >= 1 and finite dtSeconds > 0" );
		}
		StageDirector runA( config_, registry_ );
		StageDirector runB( config_, registry_ );
		if ( StageDiagnostic d = runA.loadStage( kind, paramsJson, seed ); !d.ok() ) {
			return d;
		}
		if ( StageDiagnostic d = runB.loadStage( kind, paramsJson, seed ); !d.ok() ) {
			return d;
		}
		if ( outHashes != nullptr ) {
			outHashes->clear();
			outHashes->reserve( ticks );
		}
		for ( uint32_t i = 0u; i < ticks; ++i ) {
			StageTickFrameOutput frameA{};
			StageTickFrameOutput frameB{};
			if ( StageDiagnostic d = runA.tick( dtSeconds, frameA ); !d.ok() ) {
				return d;
			}
			if ( StageDiagnostic d = runB.tick( dtSeconds, frameB ); !d.ok() ) {
				return d;
			}
			if ( frameA.frameStateHash != frameB.frameStateHash ) {
				return StageDiagnostic::failure(
					StageError::DeterministicMismatch,
					"Deterministic mismatch on kind '" + std::string( kind ) + "' at tick " + std::to_string( i + 1u ) +
						": runA=" + detail::formatHexU64( frameA.frameStateHash ) +
						" vs runB=" + detail::formatHexU64( frameB.frameStateHash ) );
			}
			if ( outHashes != nullptr ) {
				outHashes->push_back( frameA.frameStateHash );
			}
		}
		return StageDiagnostic::success();
	}

	// ------------------------------------------------------------------------
	// Remote JSON-RPC 2.0 Surface:
	//   stage.list | stage.load | stage.tick | stage.status | stage.unload | stage.audit_safety
	// ------------------------------------------------------------------------

	[[nodiscard]] StageRemoteRpcResponse handleRemoteRpc( std::string_view method,
														  std::string_view paramsJson = "{}" ) {
		::engine::remote::Json params = ::engine::remote::Json::object();
		if ( !paramsJson.empty() ) {
			auto parsed = ::engine::remote::Json::parse( paramsJson );
			if ( !parsed ) {
				return makeRpcError( rpc_code::kParseError, StageError::InvalidParameter,
									 "JSON-RPC params parse error: " + parsed.error().message );
			}
			if ( !parsed.value().isObject() ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "JSON-RPC params must be a JSON object" );
			}
			params = std::move( parsed ).value();
		}

		if ( method == "stage.list" ) {
			return handleRpcList( params );
		}
		if ( method == "stage.load" ) {
			return handleRpcLoad( params );
		}
		if ( method == "stage.tick" ) {
			return handleRpcTick( params );
		}
		if ( method == "stage.status" ) {
			return handleRpcStatus( params );
		}
		if ( method == "stage.unload" ) {
			return handleRpcUnload( params );
		}
		if ( method == "stage.audit_safety" ) {
			return handleRpcAuditSafety( params );
		}
		return makeRpcError( rpc_code::kMethodNotFound, StageError::InvalidParameter,
							 "Unknown stage JSON-RPC method '" + std::string( method ) + "'" );
	}

private:
	struct SlotState {
		std::string slotName{};
		StageKindMetadata metadata{};
		std::string paramsJson = "{}";
		detail::StageParsedParams params{};
		uint64_t seed = 1337ull;
		uint64_t rngState = 0x9e3779b97f4a7c15ull;
		uint64_t tickIndex = 0ull;
		double elapsedSeconds = 0.0;
		detail::WcagFlashMonitor governedFlashMonitor{};
		detail::WcagFlashMonitor commandedFlashMonitor{};
		uint32_t totalSafetyInterventions = 0u;
		uint32_t strobeClampCount = 0u;
		uint32_t flashClampCount = 0u;
		uint32_t firstInterventionTick = 0u;
		bool inputStimulusViolated = false;
		bool hasLastFrame = false;
		StageTickFrameOutput lastFrame{};
	};

	void evaluateCanonicalState( const SlotState& slot, uint64_t sample64, double unit01,
								 StageTickFrameOutput& out ) const noexcept {
		const detail::StageParsedParams& p = slot.params;
		const double t = slot.elapsedSeconds;
		const double kindPhase = static_cast<double>( detail::fnv1a64( slot.metadata.kindName ) & 0xFFFFu ) / 65536.0 *
								 detail::kStageTwoPi;
		const double slowWave = std::sin( t * 0.75 + kindPhase );
		const double medWave = std::cos( t * 1.10 + kindPhase * 0.5 );
		const double microJitter = ( unit01 - 0.5 ) * 0.002;
		(void)sample64;

		// Baseline camera pose.
		out.camera.positionCm = StageVec3{ 60.0 * std::sin( t * 0.45 + kindPhase ),
										   -350.0 + 40.0 * std::cos( t * 0.35 + kindPhase ), 160.0 + 8.0 * slowWave };
		out.camera.lookAtCm = StageVec3{ 0.0, 0.0, 150.0 };
		out.camera.focalLengthMm = p.hasFocalLengthMm ? p.focalLengthMm : 50.0;
		out.camera.apertureTStop = p.hasTStop ? p.tStop : 2.0;
		out.camera.focusDistanceM = p.hasFocusDistanceM ? p.focusDistanceM : 3.5;
		out.camera.anamorphicSqueeze = p.hasAnamorphicSqueeze ? p.anamorphicSqueeze : 1.0;
		out.camera.exposureBiasEv = p.hasExposureEv ? p.exposureEv : 0.0;
		out.camera.dutchRollDeg = p.hasDutchRollDeg ? p.dutchRollDeg : 0.0;
		if ( p.reducedMotion ) {
			out.camera.dutchRollDeg = std::clamp( out.camera.dutchRollDeg, -3.0, 3.0 );
		}
		out.camera.fovWarpFactor = 1.0;
		out.camera.handheldTrauma01 = 0.0;
		out.camera.activeCameraRigIndex = 1u;
		out.camera.lineOfActionCompliant = true;

		// Baseline three-point photometric lighting state.
		const double baseCctK = p.hasColorTemperatureK ? p.colorTemperatureK : 5600.0;
		const double baseKeyDimmer = p.hasKeyDimmer ? p.keyDimmer : 0.85;
		const double baseRatio = p.hasPortraitRatio ? p.portraitRatio : 2.5;
		const double baseFillDimmer =
			p.hasFillDimmer ? p.fillDimmer : std::clamp( baseKeyDimmer / std::max( baseRatio, 1.0 ), 0.05, 1.0 );
		const double baseRimDimmer = p.hasRimDimmer ? p.rimDimmer : 0.35;
		const double baseKeyLux = p.hasKeyLux ? p.keyLux : 160.0;

		out.lighting.key.dimmer01 = baseKeyDimmer;
		out.lighting.key.commandedDimmer01 = baseKeyDimmer;
		out.lighting.key.luminanceNits = baseKeyLux * baseKeyDimmer;
		out.lighting.key.colorTemperatureK = baseCctK;
		out.lighting.key.positionCm = StageVec3{ 180.0, -220.0, 260.0 };
		out.lighting.key.linearColorRgb = detail::cctToLinearRgb( baseCctK );

		out.lighting.fill.dimmer01 = baseFillDimmer;
		out.lighting.fill.commandedDimmer01 = baseFillDimmer;
		out.lighting.fill.luminanceNits = ( baseKeyLux / std::max( baseRatio, 1.0 ) ) * baseFillDimmer;
		out.lighting.fill.colorTemperatureK = baseCctK + 300.0;
		out.lighting.fill.positionCm = StageVec3{ -210.0, -180.0, 190.0 };
		out.lighting.fill.linearColorRgb = detail::cctToLinearRgb( baseCctK + 300.0 );

		out.lighting.rim.dimmer01 = baseRimDimmer;
		out.lighting.rim.commandedDimmer01 = baseRimDimmer;
		out.lighting.rim.luminanceNits = baseKeyLux * 0.55 * baseRimDimmer;
		out.lighting.rim.colorTemperatureK = baseCctK + 700.0;
		out.lighting.rim.positionCm = StageVec3{ -120.0, 240.0, 280.0 };
		out.lighting.rim.linearColorRgb = detail::cctToLinearRgb( baseCctK + 700.0 );

		out.lighting.portraitKeyToFillRatio = baseRatio;
		out.lighting.negativeFillOcclusion01 = p.hasNegativeFill ? p.negativeFill : 0.0;

		// Baseline atmospheric weather & hydrology state.
		out.weather.windSpeedMps = p.hasWindSpeedMps ? p.windSpeedMps : 3.0;
		out.weather.windAzimuthDeg = p.hasWindAzimuthDeg ? p.windAzimuthDeg : 25.0;
		out.weather.cloudCover01 = p.hasCloudCover ? p.cloudCover : 0.25;
		out.weather.rainRateMmHr = p.hasRainRateMmHr ? p.rainRateMmHr : 0.0;
		out.weather.temperatureC = p.hasTemperatureC ? p.temperatureC : 18.0;
		out.weather.relativeHumidity01 = p.hasHumidity ? p.humidity : 0.55;
		out.weather.fogExtinctionPerM = 0.0004 + 0.004 * out.weather.cloudCover01;
		out.weather.visibilityM = std::clamp( 3.912 / std::max( out.weather.fogExtinctionPerM, 1.0e-5 ), 20.0, 50000.0 );
		out.weather.hydrologyDischargeM3S = p.hasDischargeM3S ? p.dischargeM3S : 0.0;
		out.weather.surfaceLiquidFilmMm = out.weather.rainRateMmHr * 0.015;

		// Baseline material decay & aging state.
		out.materialDecay.decayMechanismId = p.hasDecayMechanismId ? p.decayMechanismId : 0u;
		out.materialDecay.ageYears = p.hasAgeYears ? p.ageYears : 0.0;
		out.materialDecay.moisture01 = p.hasMoisture ? p.moisture : 0.0;
		out.materialDecay.roughnessDelta = 0.0;
		out.materialDecay.erosionDepthMm = 0.0;
		out.materialDecay.porosity01 = 0.15;
		out.materialDecay.thermalStressK = 0.0;
		out.materialDecay.fractureDamage01 = 0.0;

		// Baseline rigging, crowds, audio & virtual production telemetry.
		const double bpm = p.hasBpm ? p.bpm : 120.0;
		const double fps = p.hasFps ? p.fps : 24.0;
		out.riggingAndCrowd.activeActorCount = p.hasActorCount ? p.actorCount : 0u;
		out.riggingAndCrowd.ikPelvisHeightCm = 94.0;
		out.riggingAndCrowd.ikSolveErrorMm = 0.0;
		out.riggingAndCrowd.formationCohesion01 = 1.0;
		out.riggingAndCrowd.audioSidechainGainDb = 0.0;
		out.riggingAndCrowd.beatPhase01 = std::fmod( t * ( bpm / 60.0 ), 1.0 );
		out.riggingAndCrowd.stlRobustness = 1.0;
		out.riggingAndCrowd.smpteFrameNumber = static_cast<uint64_t>( std::floor( t * fps + 1.0e-6 ) );

		// Domain-specialized deterministic physical stage evaluation.
		switch ( slot.metadata.category ) {
			case StageCategory::Rendering: {
				const double orbitRad = t * 0.55 + kindPhase;
				out.camera.positionCm = StageVec3{ 260.0 * std::sin( orbitRad ), -340.0 * std::cos( orbitRad ),
												   155.0 + 18.0 * slowWave };
				out.camera.focusDistanceM = std::clamp(
					std::hypot( out.camera.positionCm.x, out.camera.positionCm.y ) * 0.01, 0.5, 50.0 );
				out.camera.fovWarpFactor = 1.0 + 0.015 * slowWave;
				out.lighting.key.dimmer01 = std::clamp( baseKeyDimmer + 0.03 * slowWave + microJitter, 0.05, 1.0 );
				break;
			}
			case StageCategory::Optics: {
				const double breathe = 1.0 + 0.04 * ( 0.5 + 0.5 * slowWave );
				out.camera.focalLengthMm = ( p.hasFocalLengthMm ? p.focalLengthMm : 50.0 ) * breathe;
				out.camera.apertureTStop = p.hasTStop ? p.tStop : 1.8;
				out.camera.focusDistanceM = std::max( 0.35, ( p.hasFocusDistanceM ? p.focusDistanceM : 3.5 ) +
																0.65 * slowWave );
				out.camera.anamorphicSqueeze = p.hasAnamorphicSqueeze ? p.anamorphicSqueeze : 2.0;
				out.camera.exposureBiasEv = ( p.hasExposureEv ? p.exposureEv : 0.15 ) + 0.05 * medWave;
				break;
			}
			case StageCategory::Lighting: {
				const double panRad = t * 0.6 + kindPhase;
				out.lighting.key.positionCm =
					StageVec3{ 240.0 * std::cos( panRad ), -220.0 + 60.0 * std::sin( panRad ), 280.0 };
				out.lighting.key.dimmer01 = std::clamp( baseKeyDimmer + 0.04 * slowWave + microJitter, 0.05, 1.0 );
				out.lighting.fill.dimmer01 = std::clamp( baseFillDimmer + 0.02 * medWave, 0.02, 1.0 );
				out.lighting.rim.dimmer01 = std::clamp( baseRimDimmer + 0.03 * slowWave, 0.02, 1.0 );
				break;
			}
			case StageCategory::CinemaGafferDi: {
				const double negFill = p.hasNegativeFill ? p.negativeFill : 0.32;
				out.lighting.negativeFillOcclusion01 = negFill;
				const double fillAtten = std::clamp( 1.0 - 0.65 * negFill, 0.15, 1.0 );
				out.lighting.fill.dimmer01 = std::clamp( baseFillDimmer * fillAtten, 0.02, 1.0 );
				out.lighting.portraitKeyToFillRatio =
					out.lighting.key.dimmer01 / std::max( out.lighting.fill.dimmer01, 0.02 );
				if ( slot.metadata.kindName == "director.editorial" ) {
					out.camera.activeCameraRigIndex = 1u + static_cast<uint32_t>( std::floor( t / 2.4 ) ) % 3u;
					out.camera.lineOfActionCompliant = true;
				}
				if ( slot.metadata.kindName == "vp.livelink" ) {
					out.riggingAndCrowd.smpteFrameNumber =
						static_cast<uint64_t>( 86400ull + static_cast<uint64_t>( std::floor( t * fps + 1.0e-6 ) ) );
				}
				break;
			}
			case StageCategory::Weather: {
				const double gust = 1.0 + 0.18 * std::sin( t * 0.9 + kindPhase ) + microJitter;
				out.weather.windSpeedMps = std::max( 0.0, ( p.hasWindSpeedMps ? p.windSpeedMps : 12.0 ) * gust );
				out.weather.cloudCover01 = p.hasCloudCover ? p.cloudCover : 0.78;
				out.weather.rainRateMmHr = p.hasRainRateMmHr ? p.rainRateMmHr : 14.0;
				out.weather.temperatureC = ( p.hasTemperatureC ? p.temperatureC : 11.5 ) - 0.02 * t;
				out.weather.relativeHumidity01 = std::clamp( p.hasHumidity ? p.humidity : 0.88, 0.0, 1.0 );
				out.weather.fogExtinctionPerM =
					0.002 + 0.012 * out.weather.cloudCover01 + 0.0005 * out.weather.rainRateMmHr;
				out.weather.visibilityM = std::clamp( 3.912 / out.weather.fogExtinctionPerM, 30.0, 20000.0 );
				out.weather.surfaceLiquidFilmMm =
					std::min( 8.0, 0.05 * out.weather.rainRateMmHr * std::min( t, 20.0 ) );
				out.materialDecay.thermalStressK = std::abs( out.weather.temperatureC - 20.0 );
				break;
			}
			case StageCategory::Fluids: {
				out.weather.hydrologyDischargeM3S =
					( p.hasDischargeM3S ? p.dischargeM3S : 18.0 ) * ( 1.0 + 0.08 * slowWave );
				out.weather.surfaceLiquidFilmMm =
					std::clamp( 0.8 + 0.35 * ( 0.5 + 0.5 * medWave ) + microJitter, 0.0, 25.0 );
				out.weather.windSpeedMps = p.hasWindSpeedMps ? p.windSpeedMps : 6.5;
				out.materialDecay.moisture01 = std::clamp( p.hasMoisture ? p.moisture : 0.82, 0.0, 1.0 );
				break;
			}
			case StageCategory::Destruction: {
				const double baseAge = p.hasAgeYears ? p.ageYears : 18.0;
				out.materialDecay.ageYears = baseAge + t * 0.25;
				out.materialDecay.moisture01 = p.hasMoisture ? p.moisture : 0.65;
				out.materialDecay.roughnessDelta =
					std::clamp( 0.08 + 0.012 * out.materialDecay.ageYears + 0.15 * out.materialDecay.moisture01, 0.0,
								0.85 );
				out.materialDecay.erosionDepthMm =
					0.4 * out.materialDecay.ageYears * ( 0.35 + out.materialDecay.moisture01 );
				out.materialDecay.fractureDamage01 =
					std::clamp( 0.12 + 0.015 * t + 0.04 * ( 0.5 + 0.5 * slowWave ), 0.0, 1.0 );
				out.camera.handheldTrauma01 = p.reducedMotion ? 0.02 : ( 0.06 * ( 0.5 + 0.5 * std::abs( slowWave ) ) );
				break;
			}
			case StageCategory::Rigging: {
				out.riggingAndCrowd.activeActorCount = p.hasActorCount ? p.actorCount : 1u;
				out.riggingAndCrowd.ikPelvisHeightCm = 94.0 + 4.5 * slowWave + microJitter * 10.0;
				out.riggingAndCrowd.ikSolveErrorMm = 0.18 + 0.08 * std::abs( medWave );
				break;
			}
			case StageCategory::Crowds: {
				out.riggingAndCrowd.activeActorCount = p.hasActorCount ? p.actorCount : 12u;
				out.riggingAndCrowd.formationCohesion01 = std::clamp( 0.92 - 0.05 * std::abs( slowWave ), 0.0, 1.0 );
				out.riggingAndCrowd.ikPelvisHeightCm = 93.5 + 2.0 * medWave;
				break;
			}
			case StageCategory::AI: {
				out.riggingAndCrowd.activeActorCount = p.hasActorCount ? p.actorCount : 4u;
				out.riggingAndCrowd.formationCohesion01 = std::clamp( 0.88 + 0.06 * medWave, 0.0, 1.0 );
				out.riggingAndCrowd.ikPelvisHeightCm = 94.0 + 1.8 * slowWave;
				break;
			}
			case StageCategory::Audio: {
				out.riggingAndCrowd.audioSidechainGainDb = -3.5 * ( 0.5 + 0.5 * std::sin( t * bpm / 60.0 *
																						  detail::kStageTwoPi ) );
				out.riggingAndCrowd.beatPhase01 = std::fmod( t * ( bpm / 60.0 ), 1.0 );
				break;
			}
			case StageCategory::OpenWorld: {
				out.weather.visibilityM = 8500.0 + 300.0 * slowWave;
				out.materialDecay.porosity01 = 0.28 + 0.04 * ( 0.5 + 0.5 * medWave );
				break;
			}
			case StageCategory::Shaders: {
				out.materialDecay.porosity01 = 0.35 + 0.05 * slowWave;
				out.materialDecay.roughnessDelta = 0.10 + 0.03 * ( 0.5 + 0.5 * medWave );
				break;
			}
			case StageCategory::ModernFrontier: {
				out.camera.exposureBiasEv = ( p.hasExposureEv ? p.exposureEv : 0.0 ) + 0.08 * slowWave;
				out.riggingAndCrowd.stlRobustness = std::clamp( 2.2 - std::abs( out.camera.exposureBiasEv ), -5.0, 5.0 );
				break;
			}
			case StageCategory::Custom: {
				out.lighting.key.dimmer01 = std::clamp( baseKeyDimmer + 0.02 * slowWave + microJitter, 0.05, 1.0 );
				break;
			}
		}

		// Apply explicit strobe or flash modulation requested in stage parameters (commanded signal
		// before WCAG 2.3.1 / ITU-R BT.1702 photosensitive safety clamping).
		const double commandedStrobeHz = p.hasStrobeRateHz ? p.strobeRateHz : 0.0;
		const double activeOscHz = p.hasFlashRateHz ? p.flashRateHz : commandedStrobeHz;
		const double oscAmp = p.hasFlashAmplitude ? p.flashAmplitude : ( activeOscHz > 0.0 ? 0.90 : 0.0 );

		out.lighting.key.commandedStrobeRateHz = commandedStrobeHz;
		out.lighting.fill.commandedStrobeRateHz = commandedStrobeHz * 0.5;
		out.lighting.rim.commandedStrobeRateHz = commandedStrobeHz * 0.5;

		if ( activeOscHz > 0.0 && oscAmp > 0.0 ) {
			const double carrier = 0.5 + 0.5 * std::sin( detail::kStageTwoPi * activeOscHz * t );
			const double modulatedKey =
				std::clamp( ( 1.0 - oscAmp ) * out.lighting.key.dimmer01 + oscAmp * carrier, 0.0, 1.0 );
			out.lighting.key.dimmer01 = modulatedKey;
			out.lighting.fill.dimmer01 = std::clamp( out.lighting.fill.dimmer01 * ( 0.35 + 0.65 * carrier ), 0.0, 1.0 );
		}

		out.lighting.key.commandedDimmer01 = out.lighting.key.dimmer01;
		out.lighting.fill.commandedDimmer01 = out.lighting.fill.dimmer01;
		out.lighting.rim.commandedDimmer01 = out.lighting.rim.dimmer01;
		out.lighting.commandedRelativeLuminance01 = detail::compositeRelativeLuminance(
			out.lighting.key.commandedDimmer01, out.lighting.fill.commandedDimmer01,
			out.lighting.rim.commandedDimmer01, out.camera.exposureBiasEv );
		out.lighting.compositeRelativeLuminance01 = out.lighting.commandedRelativeLuminance01;
		out.lighting.diPowerWindowLumaIre = out.lighting.compositeRelativeLuminance01 * 100.0;
	}

	void applyWcagPhotosensitiveGovernor( SlotState& slot, StageTickFrameOutput& out ) const {
		const double limitHz = config_.maxFlashesPerSecond;
		const double lumThresh = config_.maxLuminanceDeltaPerFlash;
		const bool enforce = config_.enforceWcagPhotosensitiveGovernor;
		const double nowSec = slot.elapsedSeconds;

		// 1. Strobe cadence clamping (<= maxFlashesPerSecond).
		const double commandedStrobeHz = std::max( 0.0, out.lighting.key.commandedStrobeRateHz );
		double effectiveStrobeHz = commandedStrobeHz;
		bool strobeClamped = false;
		if ( commandedStrobeHz > limitHz + 1.0e-6 ) {
			slot.inputStimulusViolated = true;
			if ( enforce ) {
				effectiveStrobeHz = limitHz;
				strobeClamped = true;
				++slot.strobeClampCount;
			}
		}
		out.lighting.key.strobeRateHz = effectiveStrobeHz;
		out.lighting.fill.strobeRateHz = enforce ? std::min( out.lighting.fill.commandedStrobeRateHz, limitHz )
												 : out.lighting.fill.commandedStrobeRateHz;
		out.lighting.rim.strobeRateHz = enforce ? std::min( out.lighting.rim.commandedStrobeRateHz, limitHz )
												: out.lighting.rim.commandedStrobeRateHz;

		// 2. Observe unclamped commanded relative luminance stream for full audit transparency.
		const double commandedLum = std::clamp( out.lighting.commandedRelativeLuminance01, 0.0, 1.0 );
		(void)slot.commandedFlashMonitor.observe( nowSec, commandedLum, lumThresh );
		const double commandedWindowHz = slot.commandedFlashMonitor.currentWindowFlashesPerSec();
		if ( commandedWindowHz > limitHz + 1.0e-6 ) {
			slot.inputStimulusViolated = true;
		}

		// 3. Governed opposing-transition limiter: prevent > 2 * limitHz opposing transitions
		//    in any sliding 1.0-second window when the WCAG governor is enabled.
		slot.governedFlashMonitor.pruneWindow( nowSec );
		double effectiveLum = commandedLum;
		bool flashClamped = false;
		const int candTransition = slot.governedFlashMonitor.classifyCandidateTransition( commandedLum, lumThresh );
		if ( candTransition != 0 ) {
			const double projectedFlashesPerSec =
				0.5 * static_cast<double>( slot.governedFlashMonitor.transitionTimes.size() + 1u );
			if ( projectedFlashesPerSec > limitHz + 1.0e-6 ) {
				slot.inputStimulusViolated = true;
				if ( enforce ) {
					effectiveLum = slot.governedFlashMonitor.clampToPreventTransition( commandedLum, lumThresh );
					flashClamped = true;
					++slot.flashClampCount;
				}
			}
		}

		if ( flashClamped ) {
			if ( commandedLum > 1.0e-6 ) {
				const double lumScale = std::clamp( effectiveLum / commandedLum, 0.0, 4.0 );
				out.lighting.key.dimmer01 = std::clamp( out.lighting.key.commandedDimmer01 * lumScale, 0.0, 1.0 );
				out.lighting.fill.dimmer01 = std::clamp( out.lighting.fill.commandedDimmer01 * lumScale, 0.0, 1.0 );
				out.lighting.rim.dimmer01 = std::clamp( out.lighting.rim.commandedDimmer01 * lumScale, 0.0, 1.0 );
			} else {
				out.lighting.key.dimmer01 = std::clamp( effectiveLum, 0.0, 1.0 );
				out.lighting.fill.dimmer01 = std::clamp( effectiveLum * 0.5, 0.0, 1.0 );
				out.lighting.rim.dimmer01 = std::clamp( effectiveLum * 0.35, 0.0, 1.0 );
			}
			out.lighting.key.luminanceNits =
				( slot.params.hasKeyLux ? slot.params.keyLux : 160.0 ) * out.lighting.key.dimmer01;
		}
		out.lighting.compositeRelativeLuminance01 = effectiveLum;
		out.lighting.diPowerWindowLumaIre = effectiveLum * 100.0;

		const bool transitionRecorded = slot.governedFlashMonitor.observe( nowSec, effectiveLum, lumThresh );
		if ( strobeClamped || flashClamped ) {
			++slot.totalSafetyInterventions;
			if ( slot.firstInterventionTick == 0u ) {
				slot.firstInterventionTick = static_cast<uint32_t>( slot.tickIndex );
			}
		}

		const double windowHz = slot.governedFlashMonitor.currentWindowFlashesPerSec();
		const double peakHz = slot.governedFlashMonitor.peakFlashesPerSec;
		const bool compliant =
			( peakHz <= limitHz + 1.0e-6 ) && ( effectiveStrobeHz <= limitHz + 1.0e-6 );

		StagePhotosensitiveAudit& audit = out.safetyAudit;
		audit.governorEnabled = enforce;
		audit.flashClampedThisTick = flashClamped;
		audit.strobeClampedThisTick = strobeClamped;
		audit.luminanceTransitionDetected = transitionRecorded;
		audit.wcagCompliant = compliant;
		audit.inputStimulusViolated = slot.inputStimulusViolated;
		audit.maxAllowedFlashesPerSec = limitHz;
		audit.luminanceDeltaThreshold = lumThresh;
		audit.commandedStrobeRateHz = commandedStrobeHz;
		audit.effectiveStrobeRateHz = effectiveStrobeHz;
		audit.windowFlashesPerSec = windowHz;
		audit.peakFlashesPerSec = peakHz;
		audit.commandedWindowFlashesPerSec = commandedWindowHz;
		audit.peakCommandedFlashesPerSec = slot.commandedFlashMonitor.peakFlashesPerSec;
		audit.transitionsInLastSecond = static_cast<uint32_t>( slot.governedFlashMonitor.transitionTimes.size() );
		audit.totalSafetyInterventions = slot.totalSafetyInterventions;
		audit.strobeClampCount = slot.strobeClampCount;
		audit.flashClampCount = slot.flashClampCount;
		audit.firstInterventionTick = slot.firstInterventionTick;

		if ( !compliant ) {
			audit.summary = "WCAG 2.3.1 / ITU-R BT.1702 VIOLATION: output peak " + detail::formatFixed( peakHz ) +
							" flashes/s (strobe " + detail::formatFixed( effectiveStrobeHz ) + " Hz) exceeds " +
							detail::formatFixed( limitHz ) + " Hz limit.";
		} else if ( slot.totalSafetyInterventions > 0u ) {
			audit.summary = "WCAG 2.3.1 / ITU-R BT.1702 governor active: clamped " +
							std::to_string( slot.totalSafetyInterventions ) + " tick(s) (strobe clamps=" +
							std::to_string( slot.strobeClampCount ) + ", flash clamps=" +
							std::to_string( slot.flashClampCount ) + "); peak governed rate " +
							detail::formatFixed( peakHz ) + " Hz <= " + detail::formatFixed( limitHz ) + " Hz.";
		} else {
			audit.summary = "WCAG 2.3.1 / ITU-R BT.1702 compliant: peak " + detail::formatFixed( peakHz ) +
							" flashes/s <= " + detail::formatFixed( limitHz ) + " Hz limit.";
		}
	}

	[[nodiscard]] ::engine::remote::Json buildStatusJsonObject( std::string_view slotName ) const {
		const std::string_view target = slotName.empty() ? std::string_view( activeSlot_ ) : slotName;
		const auto it = slots_.find( target );
		const bool loaded = ( it != slots_.end() );

		::engine::remote::Json slotsArr = ::engine::remote::Json::array();
		for ( const auto& [name, st] : slots_ ) {
			slotsArr.push( ::engine::remote::Json::object()
							   .set( "slot", name )
							   .set( "kind", st.metadata.kindName )
							   .set( "category", stageCategoryName( st.metadata.category ) )
							   .set( "seed", static_cast<int64_t>( st.seed ) )
							   .set( "tick_index", static_cast<int64_t>( st.tickIndex ) )
							   .set( "elapsed_seconds", st.elapsedSeconds ) );
		}

		::engine::remote::Json out =
			::engine::remote::Json::object()
				.set( "loaded", loaded )
				.set( "active_slot", activeSlot_ )
				.set( "queried_slot", std::string( target ) )
				.set( "active_stage_count", static_cast<int64_t>( slots_.size() ) )
				.set( "max_active_stages", static_cast<int64_t>( config_.maxActiveStages ) )
				.set( "registered_kind_count", static_cast<int64_t>( registry_.count() ) )
				.set( "default_tick_hz", config_.defaultTickHz )
				.set( "strict_reject_unknown_kind", config_.strictRejectUnknownKind )
				.set( "enforce_wcag_photosensitive_governor", config_.enforceWcagPhotosensitiveGovernor )
				.set( "slots", std::move( slotsArr ) );

		if ( loaded ) {
			const SlotState& st = it->second;
			out.set( "stage_kind", st.metadata.kindName )
				.set( "category", stageCategoryName( st.metadata.category ) )
				.set( "seed", static_cast<int64_t>( st.seed ) )
				.set( "tick_index", static_cast<int64_t>( st.tickIndex ) )
				.set( "elapsed_seconds", st.elapsedSeconds )
				.set( "last_frame_hash",
					  st.hasLastFrame ? detail::formatHexU64( st.lastFrame.frameStateHash ) : std::string( "0x0" ) );
			if ( st.hasLastFrame ) {
				out.set( "safety_audit", detail::safetyAuditToJson( st.lastFrame.safetyAudit ) );
			}
		}
		return out;
	}

	[[nodiscard]] static StageRemoteRpcResponse makeRpcOk( const ::engine::remote::Json& resultObj ) {
		StageRemoteRpcResponse resp{};
		resp.ok = true;
		resp.errorCode = 0;
		resp.stageError = StageError::Ok;
		resp.resultJson = resultObj.text();
		resp.envelopeJson = ::engine::remote::Json::object()
								.set( "jsonrpc", "2.0" )
								.set( "result", resultObj )
								.text();
		return resp;
	}

	[[nodiscard]] static StageRemoteRpcResponse makeRpcError( int32_t code, StageError err, std::string message,
															  const ::engine::remote::Json& extraData = {} ) {
		::engine::remote::Json errObj = ::engine::remote::Json::object()
											.set( "code", code )
											.set( "message", message );
		::engine::remote::Json data = extraData.isObject() ? extraData : ::engine::remote::Json::object();
		data.set( "stage_error", stageErrorName( err ) );
		errObj.set( "data", std::move( data ) );

		StageRemoteRpcResponse resp{};
		resp.ok = false;
		resp.errorCode = code;
		resp.stageError = err;
		resp.errorMessage = std::move( message );
		resp.resultJson = {};
		resp.envelopeJson = ::engine::remote::Json::object()
								.set( "jsonrpc", "2.0" )
								.set( "error", std::move( errObj ) )
								.text();
		return resp;
	}

	[[nodiscard]] static StageRemoteRpcResponse makeRpcFromDiagnostic( const StageDiagnostic& diag ) {
		::engine::remote::Json data = ::engine::remote::Json::object();
		if ( !diag.rejectedKind.empty() ) {
			data.set( "rejected_kind", diag.rejectedKind );
		}
		if ( !diag.suggestions.empty() ) {
			::engine::remote::Json sugg = ::engine::remote::Json::array();
			for ( const std::string& s : diag.suggestions ) {
				sugg.push( s );
			}
			data.set( "suggestions", std::move( sugg ) );
		}
		return makeRpcError( stageErrorToRpcCode( diag.code ), diag.code, diag.message, data );
	}

	[[nodiscard]] StageRemoteRpcResponse handleRpcList( const ::engine::remote::Json& params ) const {
		std::optional<StageCategory> filterCat;
		if ( const auto* catJson = params.find( "category" ) ) {
			if ( !catJson->isString() ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "Parameter 'category' must be a string" );
			}
			filterCat = parseStageCategory( catJson->string() );
			if ( !filterCat.has_value() ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "Unknown stage category '" + std::string( catJson->string() ) + "'" );
			}
		}
		::engine::remote::Json kindsArr = ::engine::remote::Json::array();
		size_t listedCount = 0u;
		for ( const StageKindMetadata& meta : registry_.all() ) {
			if ( filterCat.has_value() && meta.category != *filterCat ) {
				continue;
			}
			kindsArr.push( detail::metadataToJson( meta ) );
			++listedCount;
		}
		::engine::remote::Json result = ::engine::remote::Json::object()
											.set( "count", static_cast<int64_t>( listedCount ) )
											.set( "canonical_count", static_cast<int64_t>( registry_.canonicalCount() ) )
											.set( "custom_count", static_cast<int64_t>( registry_.customCount() ) )
											.set( "kinds", std::move( kindsArr ) );
		return makeRpcOk( result );
	}

	[[nodiscard]] StageRemoteRpcResponse handleRpcLoad( const ::engine::remote::Json& params ) {
		const auto* kindVal = params.find( "kind" );
		if ( !kindVal || !kindVal->isString() || kindVal->string().empty() ) {
			return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
								 "stage.load requires a non-empty string parameter 'kind'" );
		}

		std::string slotName = std::string( kPrimarySlot );
		if ( const auto* slotVal = params.find( "slot" ) ) {
			if ( !slotVal->isString() || slotVal->string().empty() ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "Parameter 'slot' must be a non-empty string" );
			}
			slotName = std::string( slotVal->string() );
		}

		std::optional<uint64_t> seedOpt;
		if ( const auto* seedVal = params.find( "seed" ) ) {
			if ( !seedVal->isNumber() || !seedVal->isWhole() || seedVal->integer( -1 ) < 0 ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "Parameter 'seed' must be a non-negative integer" );
			}
			seedOpt = static_cast<uint64_t>( seedVal->integer( 0 ) );
		}

		std::string nestedParamsJson = "{}";
		if ( const auto* subParams = params.find( "params" ) ) {
			if ( !subParams->isObject() ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "Parameter 'params' must be a JSON object" );
			}
			nestedParamsJson = subParams->text();
		}

		StageDiagnostic diag = loadStageSlot( slotName, kindVal->string(), nestedParamsJson, seedOpt );
		if ( !diag.ok() ) {
			return makeRpcFromDiagnostic( diag );
		}

		const SlotState& st = slots_.at( slotName );
		::engine::remote::Json result = ::engine::remote::Json::object()
											.set( "loaded", true )
											.set( "slot", st.slotName )
											.set( "kind", st.metadata.kindName )
											.set( "category", stageCategoryName( st.metadata.category ) )
											.set( "seed", static_cast<int64_t>( st.seed ) )
											.set( "default_duration_ticks", st.metadata.defaultDurationTicks )
											.set( "active_stage_count", static_cast<int64_t>( slots_.size() ) );
		return makeRpcOk( result );
	}

	[[nodiscard]] StageRemoteRpcResponse handleRpcTick( const ::engine::remote::Json& params ) {
		std::string slotName = activeSlot_;
		if ( const auto* slotVal = params.find( "slot" ) ) {
			if ( !slotVal->isString() || slotVal->string().empty() ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "Parameter 'slot' must be a non-empty string" );
			}
			slotName = std::string( slotVal->string() );
		}

		double dtSeconds = 1.0 / config_.defaultTickHz;
		if ( const auto* dtVal = params.find( "dt_seconds" ) ) {
			if ( !dtVal->isNumber() || !std::isfinite( dtVal->number() ) || dtVal->number() <= 0.0 ||
				 dtVal->number() > 10.0 ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "Parameter 'dt_seconds' must be a finite number in (0, 10]" );
			}
			dtSeconds = dtVal->number();
		}

		uint32_t steps = 1u;
		if ( const auto* stepsVal = params.find( "steps" ) ) {
			if ( !stepsVal->isNumber() || !stepsVal->isWhole() ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "Parameter 'steps' must be an integer in [1, 7200]" );
			}
			const int64_t s = stepsVal->integer( -1 );
			if ( s < 1 || s > 7200 ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "Parameter 'steps' must be in [1, 7200]" );
			}
			steps = static_cast<uint32_t>( s );
		}

		StageTickFrameOutput frame{};
		for ( uint32_t i = 0u; i < steps; ++i ) {
			StageDiagnostic diag = tickSlot( slotName, dtSeconds, frame );
			if ( !diag.ok() ) {
				return makeRpcFromDiagnostic( diag );
			}
		}

		::engine::remote::Json result = detail::tickFrameToJson( frame );
		result.set( "slot", slotName ).set( "steps_executed", static_cast<int64_t>( steps ) );
		return makeRpcOk( result );
	}

	[[nodiscard]] StageRemoteRpcResponse handleRpcStatus( const ::engine::remote::Json& params ) const {
		std::string slotName;
		if ( const auto* slotVal = params.find( "slot" ) ) {
			if ( !slotVal->isString() ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "Parameter 'slot' must be a string" );
			}
			slotName = std::string( slotVal->string() );
		}
		return makeRpcOk( buildStatusJsonObject( slotName ) );
	}

	[[nodiscard]] StageRemoteRpcResponse handleRpcUnload( const ::engine::remote::Json& params ) {
		bool unloadAll = false;
		if ( const auto* allVal = params.find( "all" ) ) {
			if ( !allVal->isBool() ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "Parameter 'all' must be a boolean" );
			}
			unloadAll = allVal->boolean();
		}
		if ( unloadAll ) {
			const size_t prior = slots_.size();
			unloadAllStages();
			return makeRpcOk( ::engine::remote::Json::object()
								  .set( "unloaded", true )
								  .set( "unloaded_count", static_cast<int64_t>( prior ) )
								  .set( "active_stage_count", 0 ) );
		}

		std::string slotName = activeSlot_;
		if ( const auto* slotVal = params.find( "slot" ) ) {
			if ( !slotVal->isString() || slotVal->string().empty() ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "Parameter 'slot' must be a non-empty string" );
			}
			slotName = std::string( slotVal->string() );
		}

		const auto it = slots_.find( slotName );
		if ( it == slots_.end() ) {
			return makeRpcFromDiagnostic( StageDiagnostic::failure(
				StageError::NotLoaded, "Cannot unload slot '" + slotName + "': no stage loaded" ) );
		}
		const std::string prevKind = it->second.metadata.kindName;
		StageDiagnostic diag = unloadStageSlot( slotName );
		if ( !diag.ok() ) {
			return makeRpcFromDiagnostic( diag );
		}
		return makeRpcOk( ::engine::remote::Json::object()
							  .set( "unloaded", true )
							  .set( "slot", slotName )
							  .set( "previous_kind", prevKind )
							  .set( "active_stage_count", static_cast<int64_t>( slots_.size() ) ) );
	}

	[[nodiscard]] StageRemoteRpcResponse handleRpcAuditSafety( const ::engine::remote::Json& params ) const {
		std::string slotName;
		if ( const auto* slotVal = params.find( "slot" ) ) {
			if ( !slotVal->isString() ) {
				return makeRpcError( rpc_code::kInvalidParams, StageError::InvalidParameter,
									 "Parameter 'slot' must be a string" );
			}
			slotName = std::string( slotVal->string() );
		}
		StagePhotosensitiveAudit audit{};
		StageDiagnostic diag = auditSafety( audit, slotName );
		if ( !diag.ok() ) {
			return makeRpcFromDiagnostic( diag );
		}
		const std::string_view resolvedSlot = slotName.empty() ? std::string_view( activeSlot_ ) : slotName;
		::engine::remote::Json result = detail::safetyAuditToJson( audit );
		result.set( "slot", std::string( resolvedSlot ) );
		if ( const auto it = slots_.find( resolvedSlot ); it != slots_.end() ) {
			result.set( "stage_kind", it->second.metadata.kindName )
				.set( "tick_index", static_cast<int64_t>( it->second.tickIndex ) );
		}
		return makeRpcOk( result );
	}

	StageDirectorConfig config_{};
	StageRegistry registry_{};
	std::map<std::string, SlotState, std::less<>> slots_{};
	std::string activeSlot_{ kPrimarySlot };
};

} // namespace engine::stage
