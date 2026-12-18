#pragma once
#ifndef ORRA_ENGINE_LIGHTING_LIGHT_SURVEY_READER_HPP_INCLUDED
#define ORRA_ENGINE_LIGHTING_LIGHT_SURVEY_READER_HPP_INCLUDED

// Pure C++20 header-only implementation of OrraMetal's Receipted Binary
// <16f>/<I> & JSON Scene Light Survey Reader, Camera Projection Witness,
// Emitter/Probe Extractor, and Round-Trip Package Writer.
//
// Zero Objective-C, Metal, or project-specific dependencies. Compiles cleanly
// under both pure C++20 (-x c++) and Objective-C++ (-x objective-c++) with
// -std=c++20 -Wall -Wextra -Werror.

#include "Engine/Core/Config.hpp"
#include "Engine/Lighting/LightSurveyReader.h"
#include "Engine/Persistence/Frontier/Sha256.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace engine::lighting {

namespace survey_detail {

inline constexpr double kSurveyPi = 3.14159265358979323846;

[[nodiscard]] inline std::string sha256Hex( std::span<const uint8_t> bytes ) {
	const auto digest = engine::persistence::frontier::Sha256::hash( bytes );
	static constexpr char kHex[] = "0123456789abcdef";
	std::string out( 64u, '0' );
	for ( size_t i = 0u; i < digest.size(); ++i ) {
		out[i * 2u] = kHex[( digest[i] >> 4u ) & 0x0Fu];
		out[i * 2u + 1u] = kHex[digest[i] & 0x0Fu];
	}
	return out;
}

[[nodiscard]] inline bool isLowerHex64( std::string_view s ) noexcept {
	if ( s.size() != 64u )
		return false;
	for ( const char ch : s ) {
		if ( !( ( ch >= '0' && ch <= '9' ) || ( ch >= 'a' && ch <= 'f' ) ) )
			return false;
	}
	return true;
}

[[nodiscard]] inline bool isValidReceiptString( std::string_view note, std::string_view expectedPrefix,
												bool requirePrefixMatch ) noexcept {
	constexpr std::string_view kBuild = " build ";
	constexpr std::string_view kShot = " shot ";
	constexpr std::string_view kTake = " take ";
	const size_t buildPos = note.find( kBuild );
	if ( buildPos == std::string_view::npos || buildPos == 0u )
		return false;
	if ( requirePrefixMatch && note.substr( 0u, buildPos ) != expectedPrefix )
		return false;
	const size_t buildHexPos = buildPos + kBuild.size();
	const size_t shotPos = buildHexPos + 64u;
	const size_t shotHexPos = shotPos + kShot.size();
	const size_t takePos = shotHexPos + 64u;
	const size_t takeHexPos = takePos + kTake.size();
	if ( takeHexPos + 64u != note.size() )
		return false;
	if ( note.substr( shotPos, kShot.size() ) != kShot || note.substr( takePos, kTake.size() ) != kTake )
		return false;
	return isLowerHex64( note.substr( buildHexPos, 64u ) ) && isLowerHex64( note.substr( shotHexPos, 64u ) ) &&
		   isLowerHex64( note.substr( takeHexPos, 64u ) );
}

[[nodiscard]] inline uint32_t readBe32( const uint8_t* p ) noexcept {
	return ( static_cast<uint32_t>( p[0] ) << 24u ) | ( static_cast<uint32_t>( p[1] ) << 16u ) |
		   ( static_cast<uint32_t>( p[2] ) << 8u ) | static_cast<uint32_t>( p[3] );
}

[[nodiscard]] inline uint32_t readLe32( const uint8_t* p ) noexcept {
	return static_cast<uint32_t>( p[0] ) | ( static_cast<uint32_t>( p[1] ) << 8u ) |
		   ( static_cast<uint32_t>( p[2] ) << 16u ) | ( static_cast<uint32_t>( p[3] ) << 24u );
}

[[nodiscard]] inline float readLeF32( const uint8_t* p ) noexcept {
	const uint32_t raw = readLe32( p );
	float v = 0.0f;
	std::memcpy( &v, &raw, sizeof( v ) );
	return v;
}

inline void appendLe32( std::vector<uint8_t>& out, uint32_t v ) {
	out.push_back( static_cast<uint8_t>( v & 0xFFu ) );
	out.push_back( static_cast<uint8_t>( ( v >> 8u ) & 0xFFu ) );
	out.push_back( static_cast<uint8_t>( ( v >> 16u ) & 0xFFu ) );
	out.push_back( static_cast<uint8_t>( ( v >> 24u ) & 0xFFu ) );
}

inline void appendLeF32( std::vector<uint8_t>& out, float v ) {
	uint32_t raw = 0u;
	std::memcpy( &raw, &v, sizeof( raw ) );
	appendLe32( out, raw );
}

[[nodiscard]] inline double dot3( const SurveyVec3d& a, const SurveyVec3d& b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] inline double dot4Row( const std::array<double, 4>& row, const SurveyVec3d& q ) noexcept {
	return row[0] * q.x + row[1] * q.y + row[2] * q.z + row[3];
}

[[nodiscard]] inline bool isFiniteVec3( const SurveyVec3d& v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

[[nodiscard]] inline bool withinBounds( const SurveyVec3d& v, double maxAbs ) noexcept {
	return isFiniteVec3( v ) && std::abs( v.x ) <= maxAbs && std::abs( v.y ) <= maxAbs &&
		   std::abs( v.z ) <= maxAbs;
}

[[nodiscard]] inline SurveyResult<std::vector<uint8_t>> readBoundedRegularFile( const std::filesystem::path& path,
																				size_t maxBytes ) {
	struct stat st{};
	if ( ::lstat( path.c_str(), &st ) != 0 ) {
		return surveyErr<std::vector<uint8_t>>( SurveyStatus::IoError, path.string(),
												std::string( "lstat failed: " ) + std::strerror( errno ) );
	}
	if ( !S_ISREG( st.st_mode ) ) {
		return surveyErr<std::vector<uint8_t>>( SurveyStatus::IoError, path.string(),
												"expected a regular non-symlink file" );
	}
	if ( st.st_size <= 0 || static_cast<size_t>( st.st_size ) > maxBytes ) {
		return surveyErr<std::vector<uint8_t>>( SurveyStatus::IoError, path.string(),
												"file is empty or exceeds maximum allowed size" );
	}
	const int fd = ::open( path.c_str(), O_RDONLY | O_NONBLOCK | O_NOFOLLOW | O_CLOEXEC );
	if ( fd < 0 ) {
		return surveyErr<std::vector<uint8_t>>( SurveyStatus::IoError, path.string(),
												std::string( "open failed: " ) + std::strerror( errno ) );
	}
	const size_t total = static_cast<size_t>( st.st_size );
	std::vector<uint8_t> out( total );
	size_t done = 0u;
	while ( done < total ) {
		const ssize_t n = ::read( fd, out.data() + done, total - done );
		if ( n < 0 ) {
			if ( errno == EINTR )
				continue;
			const int err = errno;
			::close( fd );
			return surveyErr<std::vector<uint8_t>>( SurveyStatus::IoError, path.string(),
													std::string( "read failed: " ) + std::strerror( err ) );
		}
		if ( n == 0 )
			break;
		done += static_cast<size_t>( n );
	}
	::close( fd );
	if ( done != total ) {
		return surveyErr<std::vector<uint8_t>>( SurveyStatus::IoError, path.string(), "incomplete file read" );
	}
	return surveyOk<std::vector<uint8_t>>( std::move( out ) );
}

[[nodiscard]] inline SurveyResult<std::vector<double>>
extractFiniteNumberArray( const engine::core::ConfigObject& obj, std::string_view key, size_t minLen,
						  size_t maxLen, bool required ) {
	const auto* val = obj.find( key );
	if ( val == nullptr ) {
		if ( required ) {
			return surveyErr<std::vector<double>>( SurveyStatus::ParseError, std::string( key ),
												   "missing required numeric array" );
		}
		return surveyOk<std::vector<double>>( {} );
	}
	if ( !val->isArray() ) {
		return surveyErr<std::vector<double>>( SurveyStatus::ParseError, std::string( key ),
											   "expected JSON array" );
	}
	const auto& arr = val->asArray();
	if ( arr.size() < minLen || arr.size() > maxLen ) {
		return surveyErr<std::vector<double>>( SurveyStatus::ParseError, std::string( key ),
											   "numeric array length out of range" );
	}
	std::vector<double> out;
	out.reserve( arr.size() );
	for ( size_t i = 0u; i < arr.size(); ++i ) {
		if ( !arr[i].isNumber() ) {
			return surveyErr<std::vector<double>>( SurveyStatus::ParseError, std::string( key ),
												   "array element is not numeric" );
		}
		const double v = arr[i].asNumber();
		if ( !std::isfinite( v ) ) {
			return surveyErr<std::vector<double>>( SurveyStatus::NonFiniteData, std::string( key ),
												   "non-finite numeric value" );
		}
		out.push_back( v );
	}
	return surveyOk<std::vector<double>>( std::move( out ) );
}

inline void appendJsonString( std::ostream& os, std::string_view text ) {
	os << '"';
	for ( const char ch : text ) {
		if ( ch == '"' || ch == '\\' )
			os << '\\';
		os << ch;
	}
	os << '"';
}

inline void appendJsonNumArray( std::ostream& os, std::span<const double> vals ) {
	os << '[';
	for ( size_t i = 0u; i < vals.size(); ++i ) {
		if ( i > 0u )
			os << ',';
		os << vals[i];
	}
	os << ']';
}

} // namespace survey_detail

// ============================================================================
// LightSurveyReader
// ============================================================================

class LightSurveyReader {
	LightSurveyReaderConfig cfg_{};

	[[nodiscard]] SurveyResult<SurveyVec3d> normalizeAxis( const SurveyVec3d& v, std::string_view label ) const {
		if ( !survey_detail::isFiniteVec3( v ) ) {
			return surveyErr<SurveyVec3d>( SurveyStatus::NonFiniteData, std::string( label ),
										   "non-finite camera basis vector" );
		}
		const double len = std::sqrt( survey_detail::dot3( v, v ) );
		if ( !( len > cfg_.minAxisLength ) ) {
			return surveyErr<SurveyVec3d>( SurveyStatus::CollapsedCameraAxis, std::string( label ),
										   "collapsed camera axis" );
		}
		const double inv = 1.0 / len;
		return surveyOk<SurveyVec3d>( SurveyVec3d{ v.x * inv, v.y * inv, v.z * inv } );
	}

	[[nodiscard]] SurveyResult<SurveyCamera>
	extractCamera( const engine::core::ConfigObject& spec, uint32_t viewportW, uint32_t viewportH ) const {
		const auto* clipVal = spec.find( "clip" );
		if ( clipVal == nullptr || !clipVal->isArray() || clipVal->asArray().size() != 4u ) {
			return surveyErr<SurveyCamera>( SurveyStatus::ParseError, "clip",
											"expected 4x4 clip matrix array" );
		}
		SurveyCamera cam{};
		cam.viewportWidth = viewportW;
		cam.viewportHeight = viewportH;

		for ( size_t rowIdx = 0u; rowIdx < 4u; ++rowIdx ) {
			const auto& rowVal = clipVal->asArray()[rowIdx];
			if ( !rowVal.isArray() || rowVal.asArray().size() != 4u ) {
				return surveyErr<SurveyCamera>( SurveyStatus::ParseError, "clip",
												"each clip row must contain 4 numbers" );
			}
			for ( size_t colIdx = 0u; colIdx < 4u; ++colIdx ) {
				const auto& cell = rowVal.asArray()[colIdx];
				if ( !cell.isNumber() ) {
					return surveyErr<SurveyCamera>( SurveyStatus::ParseError, "clip",
													"clip matrix entry must be numeric" );
				}
				const double v = cell.asNumber();
				if ( !std::isfinite( v ) ) {
					return surveyErr<SurveyCamera>( SurveyStatus::NonFiniteData, "clip",
													"non-finite clip matrix entry" );
				}
				cam.clipRows[rowIdx][colIdx] = v;
			}
		}

		auto eyeRes = survey_detail::extractFiniteNumberArray( spec, "eye", 4u, 4u, true );
		if ( !eyeRes )
			return surveyErr<SurveyCamera>( std::move( eyeRes ).error() );
		const auto& eye = eyeRes.value();
		cam.eyeCm = SurveyVec3d{ eye[0], eye[1], eye[2] };
		cam.focalPx = eye[3];
		if ( !survey_detail::withinBounds( cam.eyeCm, cfg_.maxWorldCoordCm ) ) {
			return surveyErr<SurveyCamera>( SurveyStatus::BoundsViolation, "eye",
											"camera eye position exceeds world coordinate bounds" );
		}
		if ( !( cam.focalPx > 0.0 ) ) {
			return surveyErr<SurveyCamera>( SurveyStatus::InvalidArgument, "eye",
											"camera focal length in pixels must be positive" );
		}

		// Orthogonalize camera basis and reject shear (exact ReadSurvey.py::basis algorithm).
		auto fwdRes = normalizeAxis(
			SurveyVec3d{ cam.clipRows[3][0], cam.clipRows[3][1], cam.clipRows[3][2] }, "clip.forward" );
		if ( !fwdRes )
			return surveyErr<SurveyCamera>( std::move( fwdRes ).error() );
		cam.forwardAxis = fwdRes.value();

		const SurveyVec3d rawRight{ cam.clipRows[0][0], cam.clipRows[0][1], cam.clipRows[0][2] };
		const SurveyVec3d rawUp{ cam.clipRows[1][0], cam.clipRows[1][1], cam.clipRows[1][2] };
		cam.jitter[0] = survey_detail::dot3( rawRight, cam.forwardAxis );
		cam.jitter[1] = survey_detail::dot3( rawUp, cam.forwardAxis );

		auto rightRes = normalizeAxis(
			SurveyVec3d{ rawRight.x - cam.jitter[0] * cam.forwardAxis.x,
						 rawRight.y - cam.jitter[0] * cam.forwardAxis.y,
						 rawRight.z - cam.jitter[0] * cam.forwardAxis.z },
			"clip.right" );
		if ( !rightRes )
			return surveyErr<SurveyCamera>( std::move( rightRes ).error() );
		cam.rightAxis = rightRes.value();

		auto upRes = normalizeAxis(
			SurveyVec3d{ rawUp.x - cam.jitter[1] * cam.forwardAxis.x,
						 rawUp.y - cam.jitter[1] * cam.forwardAxis.y,
						 rawUp.z - cam.jitter[1] * cam.forwardAxis.z },
			"clip.up" );
		if ( !upRes )
			return surveyErr<SurveyCamera>( std::move( upRes ).error() );
		cam.upAxis = upRes.value();

		if ( std::abs( survey_detail::dot3( cam.rightAxis, cam.upAxis ) ) >= cfg_.maxCameraShearDot ) {
			return surveyErr<SurveyCamera>( SurveyStatus::CameraShearViolation, "clip",
											"camera right/up axes exhibit shear exceeding tolerance" );
		}

		cam.lensMm = cam.focalPx * cfg_.sensorWidthMm / static_cast<double>( viewportW );
		cam.sensorShift[0] = -0.5 * cam.jitter[0];
		cam.sensorShift[1] =
			-0.5 * cam.jitter[1] * static_cast<double>( viewportH ) / static_cast<double>( viewportW );

		auto vpRes = survey_detail::extractFiniteNumberArray( spec, "viewport", 2u, 4u, true );
		if ( vpRes && vpRes.value().size() >= 4u )
			cam.cocPx = vpRes.value()[3];
		auto focusRes = survey_detail::extractFiniteNumberArray( spec, "focus", 1u, 4u, false );
		if ( !focusRes )
			return surveyErr<SurveyCamera>( std::move( focusRes ).error() );
		if ( !focusRes.value().empty() )
			cam.focusDistanceCm = focusRes.value()[0];
		if ( focusRes.value().size() >= 3u )
			cam.exposureGain = focusRes.value()[2];

		return surveyOk<SurveyCamera>( cam );
	}

	[[nodiscard]] SurveyResult<engine::fx::Unit>
	extractEmittersAndProbes( const engine::core::ConfigObject& spec, LoadedLightSurvey& survey ) const {
		uint32_t nextEmitterId = 0u;

		// 1. Point lamps (lamps array + gasRGB / gasPower far-field scaling).
		auto gasRgbRes = survey_detail::extractFiniteNumberArray( spec, "gasRGB", 3u, 3u, false );
		if ( !gasRgbRes )
			return surveyErr<engine::fx::Unit>( std::move( gasRgbRes ).error() );
		std::array<double, 3> gasRgb{ 1.0, 1.0, 1.0 };
		if ( gasRgbRes.value().size() == 3u )
			gasRgb = { gasRgbRes.value()[0], gasRgbRes.value()[1], gasRgbRes.value()[2] };

		double gasPower = 1.0;
		if ( const auto* gp = spec.find( "gasPower" ) ) {
			if ( !gp->isNumber() || !std::isfinite( gp->asNumber() ) || gp->asNumber() < 0.0 ) {
				return surveyErr<engine::fx::Unit>( SurveyStatus::InvalidArgument, "gasPower",
													"gasPower must be a finite non-negative number" );
			}
			gasPower = gp->asNumber();
		}

		if ( const auto* lampsVal = spec.find( "lamps" ) ) {
			if ( !lampsVal->isArray() ) {
				return surveyErr<engine::fx::Unit>( SurveyStatus::ParseError, "lamps", "lamps must be an array" );
			}
			const auto& lamps = lampsVal->asArray();
			if ( lamps.size() > cfg_.maxEmitters ) {
				return surveyErr<engine::fx::Unit>( SurveyStatus::BoundsViolation, "lamps",
													"point emitter count exceeds configured limit" );
			}
			const double powerScale =
				( 4.0 * survey_detail::kSurveyPi * survey_detail::kSurveyPi * gasPower ) / 10000.0;
			for ( size_t i = 0u; i < lamps.size(); ++i ) {
				if ( !lamps[i].isArray() || lamps[i].asArray().size() < 4u ) {
					return surveyErr<engine::fx::Unit>( SurveyStatus::ParseError, "lamps",
														"each lamp entry must be [x, y, z, intensity]" );
				}
				const auto& l = lamps[i].asArray();
				std::array<double, 4> vals{};
				for ( size_t k = 0u; k < 4u; ++k ) {
					if ( !l[k].isNumber() ) {
						return surveyErr<engine::fx::Unit>( SurveyStatus::ParseError, "lamps",
															"lamp coordinate/intensity must be numeric" );
					}
					vals[k] = l[k].asNumber();
					if ( !std::isfinite( vals[k] ) ) {
						return surveyErr<engine::fx::Unit>( SurveyStatus::NonFiniteData, "lamps",
															"non-finite lamp coordinate or intensity" );
					}
				}
				const SurveyVec3d pos{ vals[0], vals[1], vals[2] };
				if ( !survey_detail::withinBounds( pos, cfg_.maxWorldCoordCm ) ) {
					return surveyErr<engine::fx::Unit>( SurveyStatus::BoundsViolation, "lamps",
														"lamp position exceeds world coordinate bounds" );
				}
				SurveyEmitter em{};
				em.kind = SurveyEmitterKind::Point;
				em.id = nextEmitterId++;
				em.positionCm = pos;
				em.colorRgb = gasRgb;
				em.intensity = vals[3];
				em.radiantPowerWatts = vals[3] * powerScale;
				em.radiusCm = cfg_.defaultPointEmitterRadiusCm;
				survey.emitters.push_back( em );
			}
		}

		// 2. Area aperture emitter (window + windowTint).
		auto winRes = survey_detail::extractFiniteNumberArray( spec, "window", 4u, 4u, false );
		if ( !winRes )
			return surveyErr<engine::fx::Unit>( std::move( winRes ).error() );
		if ( winRes.value().size() == 4u && winRes.value()[3] > 0.0 ) {
			const SurveyVec3d pos{ winRes.value()[0], winRes.value()[1], winRes.value()[2] };
			if ( !survey_detail::withinBounds( pos, cfg_.maxWorldCoordCm ) ) {
				return surveyErr<engine::fx::Unit>( SurveyStatus::BoundsViolation, "window",
													"area emitter position exceeds world bounds" );
			}
			auto tintRes = survey_detail::extractFiniteNumberArray( spec, "windowTint", 4u, 4u, false );
			if ( !tintRes )
				return surveyErr<engine::fx::Unit>( std::move( tintRes ).error() );
			SurveyEmitter area{};
			area.kind = SurveyEmitterKind::Area;
			area.id = nextEmitterId++;
			area.positionCm = pos;
			area.direction = SurveyVec3d{ 0.0, -1.0, 0.0 };
			area.intensity = winRes.value()[3];
			area.radiantPowerWatts = survey_detail::kSurveyPi * survey_detail::kSurveyPi * 310.0 * winRes.value()[3];
			if ( tintRes.value().size() == 4u ) {
				area.colorRgb = { tintRes.value()[0], tintRes.value()[1], tintRes.value()[2] };
				const double sideCm = std::max( 0.0, tintRes.value()[3] * 2.0 );
				area.areaExtentCm = { sideCm, sideCm };
			}
			survey.emitters.push_back( area );
		}

		// 3. Directional sky/sun/moon emitter (direct + moon/directional).
		auto directRes = survey_detail::extractFiniteNumberArray( spec, "direct", 3u, 4u, false );
		if ( !directRes )
			return surveyErr<engine::fx::Unit>( std::move( directRes ).error() );
		auto dirVecRes = spec.contains( "directional" )
							 ? survey_detail::extractFiniteNumberArray( spec, "directional", 3u, 4u, false )
							 : survey_detail::extractFiniteNumberArray( spec, "moon", 3u, 4u, false );
		if ( !dirVecRes )
			return surveyErr<engine::fx::Unit>( std::move( dirVecRes ).error() );
		if ( directRes.value().size() >= 3u ) {
			const double peakRgb =
				std::max( { directRes.value()[0], directRes.value()[1], directRes.value()[2] } );
			if ( peakRgb > 0.0 ) {
				SurveyEmitter sun{};
				sun.kind = SurveyEmitterKind::Directional;
				sun.id = nextEmitterId++;
				sun.colorRgb = { directRes.value()[0], directRes.value()[1], directRes.value()[2] };
				sun.intensity = peakRgb;
				sun.radiantPowerWatts = survey_detail::kSurveyPi * peakRgb;
				if ( dirVecRes.value().size() >= 3u ) {
					const SurveyVec3d rawDir{ -dirVecRes.value()[0], -dirVecRes.value()[1], -dirVecRes.value()[2] };
					const double len = std::sqrt( survey_detail::dot3( rawDir, rawDir ) );
					if ( len > cfg_.minAxisLength ) {
						sun.direction = SurveyVec3d{ rawDir.x / len, rawDir.y / len, rawDir.z / len };
					}
				}
				survey.emitters.push_back( sun );
			}
		}

		// 4. Emissive surface cluster emitters extracted directly from <16f> binary vertices.
		struct EmissiveClusterAccum {
			SurveyVec3d weightedPos{};
			std::array<double, 3> weightedRgb{};
			double totalStrength = 0.0;
			uint32_t triCount = 0u;
		};
		std::map<std::pair<uint32_t, int32_t>, EmissiveClusterAccum> clusters;
		for ( const auto& parcel : survey.parcels ) {
			const uint32_t triTotal = parcel.indexCount / 3u;
			for ( uint32_t t = 0u; t < triTotal; ++t ) {
				const uint32_t i0 = survey.indices[parcel.firstIndexOffset + t * 3u + 0u];
				const uint32_t i1 = survey.indices[parcel.firstIndexOffset + t * 3u + 1u];
				const uint32_t i2 = survey.indices[parcel.firstIndexOffset + t * 3u + 2u];
				const auto& v0 = survey.vertices[parcel.firstVertexOffset + i0];
				const auto& v1 = survey.vertices[parcel.firstVertexOffset + i1];
				const auto& v2 = survey.vertices[parcel.firstVertexOffset + i2];
				const double eStrength =
					( std::max( 0.0f, v0.emissiveStrength ) + std::max( 0.0f, v1.emissiveStrength ) +
					  std::max( 0.0f, v2.emissiveStrength ) ) /
					3.0;
				if ( eStrength <= 0.0 )
					continue;
				const int32_t tag = static_cast<int32_t>( std::llround( static_cast<double>( v0.materialTag ) ) );
				auto& acc = clusters[{ parcel.parcelIndex, tag }];
				const double cx = parcel.relativeCm.x + ( v0.px + v1.px + v2.px ) / 3.0;
				const double cy = parcel.relativeCm.y + ( v0.py + v1.py + v2.py ) / 3.0;
				const double cz = parcel.relativeCm.z + ( v0.pz + v1.pz + v2.pz ) / 3.0;
				acc.weightedPos.x += cx * eStrength;
				acc.weightedPos.y += cy * eStrength;
				acc.weightedPos.z += cz * eStrength;
				acc.weightedRgb[0] += ( ( v0.tintR + v1.tintR + v2.tintR ) / 3.0 ) * eStrength;
				acc.weightedRgb[1] += ( ( v0.tintG + v1.tintG + v2.tintG ) / 3.0 ) * eStrength;
				acc.weightedRgb[2] += ( ( v0.tintB + v1.tintB + v2.tintB ) / 3.0 ) * eStrength;
				acc.totalStrength += eStrength;
				++acc.triCount;
			}
		}
		for ( const auto& [key, acc] : clusters ) {
			if ( survey.emitters.size() >= cfg_.maxEmitters )
				break;
			const double invW = 1.0 / std::max( 1e-12, acc.totalStrength );
			SurveyEmitter em{};
			em.kind = SurveyEmitterKind::EmissiveSurface;
			em.id = nextEmitterId++;
			em.positionCm = SurveyVec3d{ acc.weightedPos.x * invW, acc.weightedPos.y * invW,
										 acc.weightedPos.z * invW };
			em.colorRgb = { acc.weightedRgb[0] * invW, acc.weightedRgb[1] * invW, acc.weightedRgb[2] * invW };
			em.intensity = acc.totalStrength / static_cast<double>( acc.triCount );
			em.radiantPowerWatts = acc.totalStrength;
			em.materialTag = key.second;
			em.triangleCount = acc.triCount;
			survey.emitters.push_back( em );
		}

		// 5. Explicit probes array (optional JSON extension) + calibrated environment sky probe.
		uint32_t nextProbeId = 0u;
		if ( const auto* probesVal = spec.find( "probes" ) ) {
			if ( !probesVal->isArray() ) {
				return surveyErr<engine::fx::Unit>( SurveyStatus::ParseError, "probes",
													"probes must be a JSON array" );
			}
			const auto& arr = probesVal->asArray();
			if ( arr.size() > cfg_.maxProbes ) {
				return surveyErr<engine::fx::Unit>( SurveyStatus::BoundsViolation, "probes",
													"probe count exceeds configured limit" );
			}
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				if ( !arr[i].isObject() ) {
					return surveyErr<engine::fx::Unit>( SurveyStatus::ParseError, "probes",
														"each probe entry must be an object" );
				}
				const auto& po = arr[i].asObject();
				auto posRes = survey_detail::extractFiniteNumberArray( po, "positionCm", 3u, 3u, true );
				if ( !posRes )
					return surveyErr<engine::fx::Unit>( std::move( posRes ).error() );
				const SurveyVec3d pPos{ posRes.value()[0], posRes.value()[1], posRes.value()[2] };
				if ( !survey_detail::withinBounds( pPos, cfg_.maxWorldCoordCm ) ) {
					return surveyErr<engine::fx::Unit>( SurveyStatus::BoundsViolation, "probes.positionCm",
														"probe position exceeds world bounds" );
				}
				const auto* radVal = po.find( "radiusCm" );
				if ( !radVal || !radVal->isNumber() || !std::isfinite( radVal->asNumber() ) ||
					 radVal->asNumber() <= 0.0 ) {
					return surveyErr<engine::fx::Unit>( SurveyStatus::InvalidArgument, "probes.radiusCm",
														"probe radiusCm must be finite and positive" );
				}
				auto skyRes = survey_detail::extractFiniteNumberArray( po, "skyIrradianceRgb", 3u, 3u, true );
				if ( !skyRes )
					return surveyErr<engine::fx::Unit>( std::move( skyRes ).error() );
				auto groundRes = survey_detail::extractFiniteNumberArray( po, "groundBounceRgb", 3u, 3u, false );
				if ( !groundRes )
					return surveyErr<engine::fx::Unit>( std::move( groundRes ).error() );

				SurveyProbe pr{};
				pr.id = nextProbeId++;
				pr.synthesizedFromEnvironment = false;
				pr.positionCm = pPos;
				pr.radiusCm = radVal->asNumber();
				pr.skyIrradianceRgb = { skyRes.value()[0], skyRes.value()[1], skyRes.value()[2] };
				if ( groundRes.value().size() == 3u ) {
					pr.groundBounceRgb = { groundRes.value()[0], groundRes.value()[1], groundRes.value()[2] };
				}
				if ( po.contains( "shL2Rgb" ) ) {
					auto shRes = survey_detail::extractFiniteNumberArray( po, "shL2Rgb", 27u, 27u, true );
					if ( !shRes )
						return surveyErr<engine::fx::Unit>( std::move( shRes ).error() );
					pr.hasExplicitSh = true;
					for ( size_t b = 0u; b < 9u; ++b ) {
						pr.shL2Rgb[b] = { shRes.value()[b * 3u + 0u], shRes.value()[b * 3u + 1u],
										  shRes.value()[b * 3u + 2u] };
					}
				}
				survey.probes.push_back( pr );
			}
		}

		// Synthesize a boundary sky/environment probe from climate when present.
		auto climateRes = survey_detail::extractFiniteNumberArray( spec, "climate", 1u, 4u, false );
		if ( !climateRes )
			return surveyErr<engine::fx::Unit>( std::move( climateRes ).error() );
		if ( !climateRes.value().empty() && survey.probes.size() < cfg_.maxProbes ) {
			const double day = std::clamp( climateRes.value()[0], 0.0, 1.0 );
			SurveyProbe envProbe{};
			envProbe.id = nextProbeId++;
			envProbe.synthesizedFromEnvironment = true;
			envProbe.positionCm = survey.camera.eyeCm;
			envProbe.radiusCm = cfg_.maxWorldCoordCm;
			envProbe.daylightFactor = day;
			envProbe.skyIrradianceRgb = {
				0.18 * ( 1.0 - day ) + 1.08 * day,
				0.25 * ( 1.0 - day ) + 1.43 * day,
				0.39 * ( 1.0 - day ) + 1.91 * day,
			};
			envProbe.groundBounceRgb = {
				envProbe.skyIrradianceRgb[0] * 0.18,
				envProbe.skyIrradianceRgb[1] * 0.18,
				envProbe.skyIrradianceRgb[2] * 0.18,
			};
			survey.probes.push_back( envProbe );
		}

		survey.receipt.emitterCount = static_cast<uint32_t>( survey.emitters.size() );
		survey.receipt.probeCount = static_cast<uint32_t>( survey.probes.size() );
		return surveyOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

public:
	LightSurveyReader() = default;
	explicit LightSurveyReader( LightSurveyReaderConfig cfg ) noexcept : cfg_( std::move( cfg ) ) {}

	[[nodiscard]] const LightSurveyReaderConfig& config() const noexcept { return cfg_; }

	// Coordinate reflection matching ReadSurvey.py::transform (handedness conversion).
	[[nodiscard]] static constexpr SurveyVec3d transformPoint( const SurveyVec3d& point,
															   SurveyCoordinateTarget target ) noexcept {
		switch ( target ) {
			case SurveyCoordinateTarget::Native:
				return point;
			case SurveyCoordinateTarget::RightHandedZUp:
				return SurveyVec3d{ point.x, -point.y, point.z };
			case SurveyCoordinateTarget::RightHandedYUp:
				return SurveyVec3d{ point.x, point.z, point.y };
		}
		return point;
	}

	// Projects a 3D point (cm) to normalized [0, 1]^2 screen coordinates using survey clip rows.
	[[nodiscard]] std::optional<std::array<double, 2>> projectToScreen01( const SurveyCamera& cam,
																		  const SurveyVec3d& pointCm ) const noexcept {
		const double x = survey_detail::dot4Row( cam.clipRows[0], pointCm );
		const double y = survey_detail::dot4Row( cam.clipRows[1], pointCm );
		const double z = survey_detail::dot4Row( cam.clipRows[3], pointCm );
		if ( !std::isfinite( x ) || !std::isfinite( y ) || !std::isfinite( z ) || z <= cfg_.minClipW )
			return std::nullopt;
		return std::array<double, 2>{ 0.5 + 0.5 * ( x / z ), 0.5 + 0.5 * ( y / z ) };
	}

	// Generates frustum + visible subsampled parcel vertex witness points (ReadSurvey.py::points).
	[[nodiscard]] std::vector<SurveyVec3d> generateWitnessPoints( const LoadedLightSurvey& survey ) const {
		std::vector<SurveyVec3d> pts;
		static constexpr std::array<double, 5> kDepths = { 5.0, 130.0, 870.0, 18000.0, 97000.0 };
		static constexpr std::array<std::array<double, 2>, 4> kNdc = {
			std::array<double, 2>{ 0.0, 0.0 },
			std::array<double, 2>{ -0.94, 0.90 },
			std::array<double, 2>{ 0.87, -0.85 },
			std::array<double, 2>{ 0.54, 0.39 },
		};
		const auto& cam = survey.camera;
		for ( const double z : kDepths ) {
			for ( const auto& xy : kNdc ) {
				const double dx = 0.5 * static_cast<double>( cam.viewportWidth ) * xy[0] / cam.focalPx;
				const double dy = 0.5 * static_cast<double>( cam.viewportHeight ) * xy[1] / cam.focalPx;
				const SurveyVec3d q{
					cam.eyeCm.x + z * ( cam.forwardAxis.x + dx * cam.rightAxis.x + dy * cam.upAxis.x ),
					cam.eyeCm.y + z * ( cam.forwardAxis.y + dx * cam.rightAxis.y + dy * cam.upAxis.y ),
					cam.eyeCm.z + z * ( cam.forwardAxis.z + dx * cam.rightAxis.z + dy * cam.upAxis.z ),
				};
				if ( projectToScreen01( cam, q ).has_value() )
					pts.push_back( q );
			}
		}

		for ( const auto& p : survey.parcels ) {
			const uint32_t stride = std::max<uint32_t>( 1u, p.vertexCount / 32u );
			for ( uint32_t i = 0u; i < p.vertexCount; i += stride ) {
				const auto& v = survey.vertices[p.firstVertexOffset + i];
				const SurveyVec3d q{
					static_cast<double>( v.px ) + p.relativeCm.x,
					static_cast<double>( v.py ) + p.relativeCm.y,
					static_cast<double>( v.pz ) + p.relativeCm.z,
				};
				const auto uv = projectToScreen01( cam, q );
				if ( uv.has_value() && ( *uv )[0] > 0.001 && ( *uv )[0] < 0.999 && ( *uv )[1] > 0.001 &&
					 ( *uv )[1] < 0.999 ) {
					pts.push_back( q );
				}
			}
		}
		return pts;
	}

	// Checks an external projector callback against the survey clip projection (ReadSurvey.py::check_camera).
	template <class ProjectorFn>
	[[nodiscard]] SurveyResult<ProjectionCalibrationResult>
	verifyCameraProjection( const LoadedLightSurvey& survey, ProjectorFn&& projectFn ) const {
		const auto witnesses = generateWitnessPoints( survey );
		double worstPx = 0.0;
		uint32_t count = 0u;
		for ( const auto& q : witnesses ) {
			const auto expectedOpt = projectToScreen01( survey.camera, q );
			if ( !expectedOpt.has_value() )
				continue;
			const std::array<double, 2> actual = projectFn( q );
			if ( !std::isfinite( actual[0] ) || !std::isfinite( actual[1] ) ) {
				return surveyErr<ProjectionCalibrationResult>( SurveyStatus::ProjectionCalibrationFailed, "camera",
															   "projector returned non-finite coordinates" );
			}
			const double errX =
				std::abs( ( *expectedOpt )[0] - actual[0] ) * static_cast<double>( survey.camera.viewportWidth );
			const double errY =
				std::abs( ( *expectedOpt )[1] - actual[1] ) * static_cast<double>( survey.camera.viewportHeight );
			worstPx = std::max( { worstPx, errX, errY } );
			++count;
		}
		if ( count < cfg_.minProjectionWitnessPoints || worstPx > cfg_.maxProjectionErrorPx ) {
			return surveyErr<ProjectionCalibrationResult>(
				SurveyStatus::ProjectionCalibrationFailed, "camera",
				"camera witness calibration failed (count=" + std::to_string( count ) +
					", peakErrorPx=" + std::to_string( worstPx ) + ")" );
		}
		return surveyOk<ProjectionCalibrationResult>( ProjectionCalibrationResult{ count, worstPx, true } );
	}

	// Loads and fully validates a light survey from raw survey.json and mesh.bin byte spans.
	[[nodiscard]] SurveyResult<LoadedLightSurvey>
	readFromBuffers( std::span<const uint8_t> specBytes, std::span<const uint8_t> meshBytes,
					 std::string_view contextLabel = "<memory>" ) const {
		if ( specBytes.empty() || specBytes.size() > cfg_.maxSpecBytes ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::InvalidArgument, std::string( contextLabel ),
												 "survey.json size out of valid bounds" );
		}
		if ( meshBytes.empty() || meshBytes.size() > cfg_.maxMeshBytes ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::InvalidArgument, std::string( contextLabel ),
												 "mesh.bin size out of valid bounds" );
		}

		const std::string specSha = survey_detail::sha256Hex( specBytes );
		const std::string actualMeshSha = survey_detail::sha256Hex( meshBytes );

		const std::string_view specText( reinterpret_cast<const char*>( specBytes.data() ), specBytes.size() );
		auto parsedDoc = engine::core::parseConfigJson( specText, contextLabel );
		if ( !parsedDoc ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::ParseError, std::string( contextLabel ),
												 parsedDoc.error().format() );
		}
		if ( !parsedDoc.value().isObject() ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::ParseError, std::string( contextLabel ),
												 "survey.json root value must be an object" );
		}
		const auto& spec = parsedDoc.value().asObject();

		const auto* verVal = spec.find( "version" );
		if ( !verVal || !verVal->isInt() ||
			 verVal->asInt() != static_cast<int64_t>( cfg_.expectedSurveyVersion ) ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::UnsupportedVersion, "version",
												 "unsupported survey version" );
		}

		const auto* recVal = spec.find( "receipt" );
		if ( !recVal || !recVal->isString() ||
			 !survey_detail::isValidReceiptString( recVal->asString(), cfg_.receiptProductPrefix,
												   cfg_.requireProductPrefixMatch ) ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::ReceiptMismatch, "receipt",
												 "malformed or mismatched survey receipt identifier" );
		}

		const auto* frameVal = spec.find( "frame" );
		if ( !frameVal || !frameVal->isInt() || frameVal->asInt() < 0 ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::ParseError, "frame",
												 "survey missing non-negative integer frame index" );
		}

		const auto* meshShaVal = spec.find( "meshSha256" );
		if ( !meshShaVal || !meshShaVal->isString() || !survey_detail::isLowerHex64( meshShaVal->asString() ) ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::ParseError, "meshSha256",
												 "invalid or missing meshSha256 digest" );
		}
		if ( meshShaVal->asString() != actualMeshSha ) {
			return surveyErr<LoadedLightSurvey>(
				SurveyStatus::MeshDigestMismatch, "meshSha256",
				"mesh.bin SHA-256 mismatch: expected " + meshShaVal->asString() + ", got " + actualMeshSha );
		}

		auto vpRes = survey_detail::extractFiniteNumberArray( spec, "viewport", 2u, 4u, true );
		if ( !vpRes )
			return surveyErr<LoadedLightSurvey>( std::move( vpRes ).error() );
		const double vpW = vpRes.value()[0];
		const double vpH = vpRes.value()[1];
		if ( vpW < 1.0 || vpW > 16384.0 || vpH < 1.0 || vpH > 16384.0 || std::floor( vpW ) != vpW ||
			 std::floor( vpH ) != vpH ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::InvalidArgument, "viewport",
												 "viewport dimensions must be positive integers <= 16384" );
		}
		const uint32_t viewportW = static_cast<uint32_t>( vpW );
		const uint32_t viewportH = static_cast<uint32_t>( vpH );

		auto camRes = extractCamera( spec, viewportW, viewportH );
		if ( !camRes )
			return surveyErr<LoadedLightSurvey>( std::move( camRes ).error() );

		const auto* parcelsVal = spec.find( "parcels" );
		if ( !parcelsVal || !parcelsVal->isArray() || parcelsVal->asArray().empty() ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::ParcelLayoutInvalid, "parcels",
												 "survey must contain at least one geometry parcel" );
		}
		const auto& parcelsArr = parcelsVal->asArray();
		if ( parcelsArr.size() > cfg_.maxParcels ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::BoundsViolation, "parcels",
												 "parcel count exceeds configured limit" );
		}

		LoadedLightSurvey out{};
		out.camera = camRes.value();
		out.receipt.surveyVersion = cfg_.expectedSurveyVersion;
		out.receipt.receiptNote = recVal->asString();
		out.receipt.specSha256Hex = specSha;
		out.receipt.meshSha256Hex = actualMeshSha;
		out.receipt.frameIndex = static_cast<uint32_t>( frameVal->asInt() );

		auto originRes = survey_detail::extractFiniteNumberArray( spec, "originCm", 3u, 3u, false );
		if ( !originRes )
			return surveyErr<LoadedLightSurvey>( std::move( originRes ).error() );
		if ( originRes.value().size() == 3u ) {
			out.originCm = SurveyVec3d{ originRes.value()[0], originRes.value()[1], originRes.value()[2] };
			if ( !survey_detail::withinBounds( out.originCm, cfg_.maxWorldCoordCm ) ) {
				return surveyErr<LoadedLightSurvey>( SurveyStatus::BoundsViolation, "originCm",
													 "originCm exceeds world bounds" );
			}
		}

		// First pass over parcel headers: validate contiguous byte spans and total mesh extent.
		uint64_t cursor = 0u;
		uint64_t totalVerts = 0u;
		uint64_t totalIdxs = 0u;
		out.parcels.reserve( parcelsArr.size() );

		for ( size_t pIdx = 0u; pIdx < parcelsArr.size(); ++pIdx ) {
			if ( !parcelsArr[pIdx].isObject() ) {
				return surveyErr<LoadedLightSurvey>( SurveyStatus::ParcelLayoutInvalid, "parcels",
													 "parcel entry must be an object" );
			}
			const auto& po = parcelsArr[pIdx].asObject();
			const auto* vCntVal = po.find( "vertices" );
			const auto* iCntVal = po.find( "indices" );
			const auto* offVal = po.find( "offset" );
			const auto* lodVal = po.find( "lod" );
			if ( !vCntVal || !vCntVal->isInt() || !iCntVal || !iCntVal->isInt() || !offVal || !offVal->isInt() ) {
				return surveyErr<LoadedLightSurvey>( SurveyStatus::ParcelLayoutInvalid, "parcels",
													 "parcel missing integer vertices/indices/offset fields" );
			}
			const int64_t vCnt = vCntVal->asInt();
			const int64_t iCnt = iCntVal->asInt();
			const int64_t offI = offVal->asInt();
			if ( vCnt <= 0 || iCnt <= 0 || ( iCnt % 3 ) != 0 || offI < 0 ||
				 static_cast<uint64_t>( offI ) != cursor ) {
				return surveyErr<LoadedLightSurvey>( SurveyStatus::ParcelLayoutInvalid, "parcels",
													 "invalid parcel vertex/index count or non-contiguous offset" );
			}
			auto relRes = survey_detail::extractFiniteNumberArray( po, "relativeCm", 3u, 3u, true );
			if ( !relRes )
				return surveyErr<LoadedLightSurvey>( std::move( relRes ).error() );
			const SurveyVec3d relCm{ relRes.value()[0], relRes.value()[1], relRes.value()[2] };
			if ( !survey_detail::withinBounds( relCm, cfg_.maxWorldCoordCm ) ) {
				return surveyErr<LoadedLightSurvey>( SurveyStatus::BoundsViolation, "parcels.relativeCm",
													 "parcel relativeCm exceeds world bounds" );
			}

			const uint64_t vBytes = static_cast<uint64_t>( vCnt ) * kSurveyVertexBytes;
			const uint64_t iBytes = static_cast<uint64_t>( iCnt ) * kSurveyIndexBytes;
			if ( cursor + vBytes + iBytes > static_cast<uint64_t>( meshBytes.size() ) ) {
				return surveyErr<LoadedLightSurvey>( SurveyStatus::MeshTruncatedOrTrailing, "mesh.bin",
													 "parcel span exceeds mesh.bin byte length" );
			}

			SurveyParcelMeta meta{};
			meta.parcelIndex = static_cast<uint32_t>( pIdx );
			meta.lod = ( lodVal && lodVal->isInt() && lodVal->asInt() >= 0 )
						   ? static_cast<uint32_t>( lodVal->asInt() )
						   : 0u;
			meta.relativeCm = relCm;
			meta.vertexCount = static_cast<uint32_t>( vCnt );
			meta.indexCount = static_cast<uint32_t>( iCnt );
			meta.byteOffset = cursor;
			meta.firstVertexOffset = static_cast<uint32_t>( totalVerts );
			meta.firstIndexOffset = static_cast<uint32_t>( totalIdxs );
			out.parcels.push_back( meta );

			cursor += vBytes + iBytes;
			totalVerts += static_cast<uint64_t>( vCnt );
			totalIdxs += static_cast<uint64_t>( iCnt );
		}

		if ( cursor != static_cast<uint64_t>( meshBytes.size() ) ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::MeshTruncatedOrTrailing, "mesh.bin",
												 "trailing bytes remain past final parcel in mesh.bin" );
		}

		// Second pass: unpack <16f> vertices and <I> indices, validating finiteness,
		// world bounds, index bounds, and per-triangle material uniformity.
		out.vertices.resize( static_cast<size_t>( totalVerts ) );
		out.indices.resize( static_cast<size_t>( totalIdxs ) );

		SurveyVec3d globalMin{ std::numeric_limits<double>::max(), std::numeric_limits<double>::max(),
							   std::numeric_limits<double>::max() };
		SurveyVec3d globalMax{ std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest(),
							   std::numeric_limits<double>::lowest() };
		std::map<int32_t, uint64_t> matTriCounts;

		for ( auto& p : out.parcels ) {
			const uint8_t* vBase = meshBytes.data() + p.byteOffset;
			const uint8_t* iBase = vBase + static_cast<size_t>( p.vertexCount ) * kSurveyVertexBytes;

			SurveyVec3d pMin{ std::numeric_limits<double>::max(), std::numeric_limits<double>::max(),
							  std::numeric_limits<double>::max() };
			SurveyVec3d pMax{ std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest(),
							  std::numeric_limits<double>::lowest() };

			for ( uint32_t vi = 0u; vi < p.vertexCount; ++vi ) {
				const uint8_t* src = vBase + static_cast<size_t>( vi ) * kSurveyVertexBytes;
				float f[16]{};
				for ( size_t k = 0u; k < 16u; ++k ) {
					f[k] = survey_detail::readLeF32( src + k * 4u );
					if ( !std::isfinite( f[k] ) ) {
						return surveyErr<LoadedLightSurvey>(
							SurveyStatus::NonFiniteData, "mesh.bin",
							"non-finite float in parcel " + std::to_string( p.parcelIndex ) + " vertex " +
								std::to_string( vi ) + " field " + std::to_string( k ) );
					}
				}
				const SurveyVec3d worldPos{
					static_cast<double>( f[0] ) + p.relativeCm.x,
					static_cast<double>( f[1] ) + p.relativeCm.y,
					static_cast<double>( f[2] ) + p.relativeCm.z,
				};
				if ( !survey_detail::withinBounds( worldPos, cfg_.maxWorldCoordCm ) ) {
					return surveyErr<LoadedLightSurvey>(
						SurveyStatus::BoundsViolation, "mesh.bin",
						"vertex world position exceeds maxWorldCoordCm in parcel " +
							std::to_string( p.parcelIndex ) );
				}

				pMin.x = std::min( pMin.x, worldPos.x );
				pMin.y = std::min( pMin.y, worldPos.y );
				pMin.z = std::min( pMin.z, worldPos.z );
				pMax.x = std::max( pMax.x, worldPos.x );
				pMax.y = std::max( pMax.y, worldPos.y );
				pMax.z = std::max( pMax.z, worldPos.z );

				SurveyVertex16f v{};
				v.px = f[0];
				v.py = f[1];
				v.pz = f[2];
				v.materialTag = f[3];
				v.nx = f[4];
				v.ny = f[5];
				v.nz = f[6];
				v.roughness = f[7];
				v.tintR = f[8];
				v.tintG = f[9];
				v.tintB = f[10];
				v.emissiveStrength = f[11];
				v.u = f[12];
				v.v = f[13];
				v.aux = f[14];
				v.uvFlags = f[15];
				out.vertices[p.firstVertexOffset + vi] = v;
			}
			p.boundsMinCm = pMin;
			p.boundsMaxCm = pMax;
			globalMin.x = std::min( globalMin.x, pMin.x );
			globalMin.y = std::min( globalMin.y, pMin.y );
			globalMin.z = std::min( globalMin.z, pMin.z );
			globalMax.x = std::max( globalMax.x, pMax.x );
			globalMax.y = std::max( globalMax.y, pMax.y );
			globalMax.z = std::max( globalMax.z, pMax.z );

			for ( uint32_t ii = 0u; ii < p.indexCount; ++ii ) {
				const uint32_t idx = survey_detail::readLe32( iBase + static_cast<size_t>( ii ) * kSurveyIndexBytes );
				if ( idx >= p.vertexCount ) {
					return surveyErr<LoadedLightSurvey>(
						SurveyStatus::IndexOutOfBounds, "mesh.bin",
						"index " + std::to_string( idx ) + " >= vertexCount " + std::to_string( p.vertexCount ) +
							" in parcel " + std::to_string( p.parcelIndex ) );
				}
				out.indices[p.firstIndexOffset + ii] = idx;
			}

			const uint32_t triTotal = p.indexCount / 3u;
			for ( uint32_t t = 0u; t < triTotal; ++t ) {
				const auto& v0 = out.vertices[p.firstVertexOffset + out.indices[p.firstIndexOffset + t * 3u + 0u]];
				const auto& v1 = out.vertices[p.firstVertexOffset + out.indices[p.firstIndexOffset + t * 3u + 1u]];
				const auto& v2 = out.vertices[p.firstVertexOffset + out.indices[p.firstIndexOffset + t * 3u + 2u]];
				if ( cfg_.validateTriangleMaterialUniformity &&
					 ( v0.materialTag != v1.materialTag || v0.materialTag != v2.materialTag ) ) {
					return surveyErr<LoadedLightSurvey>(
						SurveyStatus::MixedTriangleMaterial, "mesh.bin",
						"triangle " + std::to_string( t ) + " in parcel " + std::to_string( p.parcelIndex ) +
							" mixes distinct material tags" );
				}
				const int32_t tag = static_cast<int32_t>( std::llround( static_cast<double>( v0.materialTag ) ) );
				++matTriCounts[tag];
			}
		}

		out.receipt.parcelCount = static_cast<uint32_t>( out.parcels.size() );
		out.receipt.totalVertices = totalVerts;
		out.receipt.totalIndices = totalIdxs;
		out.receipt.totalTriangles = totalIdxs / 3u;
		out.receipt.worldBoundsMinCm = globalMin;
		out.receipt.worldBoundsMaxCm = globalMax;
		for ( const auto& [tag, cnt] : matTriCounts )
			out.materialTriangleCounts.push_back( SurveyMaterialCount{ tag, cnt } );

		auto epRes = extractEmittersAndProbes( spec, out );
		if ( !epRes )
			return surveyErr<LoadedLightSurvey>( std::move( epRes ).error() );

		return surveyOk<LoadedLightSurvey>( std::move( out ) );
	}

	// Loads a `.survey` directory from disk and optionally verifies its companion
	// `<base>/frames.json` and final captured PNG dimensions + SHA-256 digest.
	[[nodiscard]] SurveyResult<LoadedLightSurvey>
	readSurveyDirectory( const std::filesystem::path& surveyDir ) const {
		std::error_code ec;
		if ( surveyDir.extension() != ".survey" || !std::filesystem::is_directory( surveyDir, ec ) ||
			 std::filesystem::is_symlink( surveyDir, ec ) ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::InvalidArgument, surveyDir.string(),
												 "expected a non-symlink .survey directory" );
		}

		auto specRes = survey_detail::readBoundedRegularFile( surveyDir / "survey.json", cfg_.maxSpecBytes );
		if ( !specRes )
			return surveyErr<LoadedLightSurvey>( std::move( specRes ).error() );
		auto meshRes = survey_detail::readBoundedRegularFile( surveyDir / "mesh.bin", cfg_.maxMeshBytes );
		if ( !meshRes )
			return surveyErr<LoadedLightSurvey>( std::move( meshRes ).error() );

		auto loadedRes = readFromBuffers( specRes.value(), meshRes.value(), ( surveyDir / "survey.json" ).string() );
		if ( !loadedRes )
			return loadedRes;

		if ( !cfg_.requireCompanionFrameReceipt )
			return loadedRes;

		LoadedLightSurvey loaded = std::move( loadedRes ).value();
		std::filesystem::path sourceDir = surveyDir;
		sourceDir.replace_extension();

		auto framesBytesRes =
			survey_detail::readBoundedRegularFile( sourceDir / "frames.json", cfg_.maxSpecBytes );
		if ( !framesBytesRes ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::FrameReceiptMismatch,
												 ( sourceDir / "frames.json" ).string(),
												 framesBytesRes.error().message );
		}
		const std::string_view framesText( reinterpret_cast<const char*>( framesBytesRes.value().data() ),
										   framesBytesRes.value().size() );
		auto framesDoc = engine::core::parseConfigJson( framesText, ( sourceDir / "frames.json" ).string() );
		if ( !framesDoc || !framesDoc.value().isObject() ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::FrameReceiptMismatch,
												 ( sourceDir / "frames.json" ).string(),
												 "malformed companion frames.json" );
		}
		const auto& fObj = framesDoc.value().asObject();
		const auto* fVer = fObj.find( "version" );
		const auto* fSparse = fObj.find( "sparse" );
		const auto* fRec = fObj.find( "receipt" );
		const auto* fArr = fObj.find( "frames" );
		if ( !fVer || !fVer->isInt() || fVer->asInt() != 1 || !fSparse || !fSparse->isBool() || fSparse->asBool() ||
			 !fRec || !fRec->isString() || fRec->asString() != loaded.receipt.receiptNote || !fArr ||
			 !fArr->isArray() || fArr->asArray().empty() ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::FrameReceiptMismatch,
												 ( sourceDir / "frames.json" ).string(),
												 "companion frames.json disagrees with survey receipt or is sparse" );
		}

		const auto& lastRowVal = fArr->asArray()[fArr->asArray().size() - 1u];
		if ( !lastRowVal.isArray() || lastRowVal.asArray().size() != 3u || !lastRowVal.asArray()[0].isInt() ||
			 !lastRowVal.asArray()[1].isString() || !lastRowVal.asArray()[2].isString() ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::FrameReceiptMismatch,
												 ( sourceDir / "frames.json" ).string(),
												 "malformed final frame row in frames.json" );
		}
		const uint32_t lastFrameNo = static_cast<uint32_t>( lastRowVal.asArray()[0].asInt() );
		std::ostringstream expectedNameOss;
		expectedNameOss << std::setw( 4 ) << std::setfill( '0' ) << lastFrameNo << ".png";
		if ( lastFrameNo != loaded.receipt.frameIndex || lastRowVal.asArray()[1].asString() != expectedNameOss.str() ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::FrameReceiptMismatch,
												 ( sourceDir / "frames.json" ).string(),
												 "final frame index or filename disagrees with survey.json" );
		}

		const std::filesystem::path pngPath = sourceDir / expectedNameOss.str();
		auto pngBytesRes = survey_detail::readBoundedRegularFile( pngPath, 128u * 1024u * 1024u );
		if ( !pngBytesRes )
			return surveyErr<LoadedLightSurvey>( SurveyStatus::FrameReceiptMismatch, pngPath.string(),
												 pngBytesRes.error().message );
		const auto& pngBytes = pngBytesRes.value();
		static constexpr std::array<uint8_t, 8> kPngSig = { 0x89u, 'P', 'N', 'G', 0x0Du, 0x0Au, 0x1Au, 0x0Au };
		if ( pngBytes.size() < 24u || std::memcmp( pngBytes.data(), kPngSig.data(), 8u ) != 0 ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::FrameReceiptMismatch, pngPath.string(),
												 "companion frame is not a valid PNG" );
		}
		const uint32_t pngW = survey_detail::readBe32( pngBytes.data() + 16u );
		const uint32_t pngH = survey_detail::readBe32( pngBytes.data() + 20u );
		const std::string actualPngSha = survey_detail::sha256Hex( pngBytes );
		if ( pngW != loaded.camera.viewportWidth || pngH != loaded.camera.viewportHeight ||
			 actualPngSha != lastRowVal.asArray()[2].asString() ) {
			return surveyErr<LoadedLightSurvey>( SurveyStatus::FrameReceiptMismatch, pngPath.string(),
												 "companion PNG dimensions or SHA-256 mismatch" );
		}

		loaded.receipt.companionFrameSha256Hex = actualPngSha;
		loaded.receipt.companionFrameVerified = true;
		return surveyOk<LoadedLightSurvey>( std::move( loaded ) );
	}

	// Deterministic serializer for <16f>/<I> mesh.bin + SHA-256-sealed survey.json.
	[[nodiscard]] static std::pair<std::vector<uint8_t>, std::vector<uint8_t>>
	serializeSurveyPackage( const SurveyWritePackage& pkg ) {
		std::vector<uint8_t> meshBin;
		std::vector<uint64_t> offsets;
		offsets.reserve( pkg.parcels.size() );
		for ( const auto& p : pkg.parcels ) {
			offsets.push_back( static_cast<uint64_t>( meshBin.size() ) );
			for ( const auto& v : p.vertices ) {
				survey_detail::appendLeF32( meshBin, v.px );
				survey_detail::appendLeF32( meshBin, v.py );
				survey_detail::appendLeF32( meshBin, v.pz );
				survey_detail::appendLeF32( meshBin, v.materialTag );
				survey_detail::appendLeF32( meshBin, v.nx );
				survey_detail::appendLeF32( meshBin, v.ny );
				survey_detail::appendLeF32( meshBin, v.nz );
				survey_detail::appendLeF32( meshBin, v.roughness );
				survey_detail::appendLeF32( meshBin, v.tintR );
				survey_detail::appendLeF32( meshBin, v.tintG );
				survey_detail::appendLeF32( meshBin, v.tintB );
				survey_detail::appendLeF32( meshBin, v.emissiveStrength );
				survey_detail::appendLeF32( meshBin, v.u );
				survey_detail::appendLeF32( meshBin, v.v );
				survey_detail::appendLeF32( meshBin, v.aux );
				survey_detail::appendLeF32( meshBin, v.uvFlags );
			}
			for ( const uint32_t idx : p.indices )
				survey_detail::appendLe32( meshBin, idx );
		}

		const std::string meshSha = survey_detail::sha256Hex( meshBin );
		std::ostringstream os;
		os << std::setprecision( 15 );
		os << "{\"version\":1,\"receipt\":";
		survey_detail::appendJsonString( os, pkg.receiptNote );
		os << ",\"frame\":" << pkg.frameIndex << ",\"meshSha256\":";
		survey_detail::appendJsonString( os, meshSha );
		os << ",\"originCm\":[" << pkg.originCm.x << ',' << pkg.originCm.y << ',' << pkg.originCm.z << ']';
		os << ",\"eye\":[" << pkg.eyeCm.x << ',' << pkg.eyeCm.y << ',' << pkg.eyeCm.z << ',' << pkg.focalPx << ']';
		os << ",\"focus\":[" << pkg.focusDistanceCm << ",0," << pkg.exposureGain << ",0]";
		os << ",\"viewport\":[" << pkg.viewportWidth << ',' << pkg.viewportHeight << ",0," << pkg.cocPx << ']';
		os << ",\"clip\":[";
		for ( size_t r = 0u; r < 4u; ++r ) {
			if ( r > 0u )
				os << ',';
			survey_detail::appendJsonNumArray( os, pkg.clipRows[r] );
		}
		os << ']';
		os << ",\"climate\":[" << pkg.daylightFactor << ",0,0,0]";
		os << ",\"direct\":[" << pkg.directRgb[0] << ',' << pkg.directRgb[1] << ',' << pkg.directRgb[2] << ",0]";
		os << ",\"directional\":[" << pkg.directDirection.x << ',' << pkg.directDirection.y << ','
		   << pkg.directDirection.z << ",0]";
		os << ",\"gasPower\":" << pkg.gasPower;
		os << ",\"gasRGB\":[" << pkg.gasRgb[0] << ',' << pkg.gasRgb[1] << ',' << pkg.gasRgb[2] << ']';
		os << ",\"lamps\":[";
		for ( size_t i = 0u; i < pkg.pointLamps.size(); ++i ) {
			if ( i > 0u )
				os << ',';
			survey_detail::appendJsonNumArray( os, pkg.pointLamps[i] );
		}
		os << ']';
		os << ",\"window\":";
		survey_detail::appendJsonNumArray( os, pkg.windowSource );
		os << ",\"windowTint\":";
		survey_detail::appendJsonNumArray( os, pkg.windowTint );
		os << ",\"parcels\":[";
		for ( size_t i = 0u; i < pkg.parcels.size(); ++i ) {
			if ( i > 0u )
				os << ',';
			const auto& p = pkg.parcels[i];
			os << "{\"lod\":" << p.lod << ",\"relativeCm\":[" << p.relativeCm.x << ',' << p.relativeCm.y << ','
			   << p.relativeCm.z << "],\"vertices\":" << p.vertices.size() << ",\"indices\":" << p.indices.size()
			   << ",\"offset\":" << offsets[i] << '}';
		}
		os << ']';
		if ( !pkg.explicitProbes.empty() ) {
			os << ",\"probes\":[";
			for ( size_t i = 0u; i < pkg.explicitProbes.size(); ++i ) {
				if ( i > 0u )
					os << ',';
				const auto& pr = pkg.explicitProbes[i];
				os << "{\"positionCm\":[" << pr.positionCm.x << ',' << pr.positionCm.y << ',' << pr.positionCm.z
				   << "],\"radiusCm\":" << pr.radiusCm << ",\"skyIrradianceRgb\":[" << pr.skyIrradianceRgb[0]
				   << ',' << pr.skyIrradianceRgb[1] << ',' << pr.skyIrradianceRgb[2] << "],\"groundBounceRgb\":["
				   << pr.groundBounceRgb[0] << ',' << pr.groundBounceRgb[1] << ',' << pr.groundBounceRgb[2] << ']';
				if ( pr.hasExplicitSh ) {
					os << ",\"shL2Rgb\":[";
					for ( size_t b = 0u; b < 9u; ++b ) {
						if ( b > 0u )
							os << ',';
						os << pr.shL2Rgb[b][0] << ',' << pr.shL2Rgb[b][1] << ',' << pr.shL2Rgb[b][2];
					}
					os << ']';
				}
				os << '}';
			}
			os << ']';
		}
		os << '}';

		const std::string jsonStr = os.str();
		std::vector<uint8_t> specBytes( jsonStr.begin(), jsonStr.end() );
		return { std::move( specBytes ), std::move( meshBin ) };
	}

	// Writes a complete `.survey` directory on disk (survey.json + mesh.bin).
	[[nodiscard]] static SurveyResult<std::string> writeSurveyDirectory( const std::filesystem::path& surveyDir,
																		 const SurveyWritePackage& pkg ) {
		if ( surveyDir.extension() != ".survey" ) {
			return surveyErr<std::string>( SurveyStatus::InvalidArgument, surveyDir.string(),
										   "survey output directory must end with .survey" );
		}
		std::error_code ec;
		std::filesystem::create_directories( surveyDir, ec );
		if ( ec ) {
			return surveyErr<std::string>( SurveyStatus::IoError, surveyDir.string(),
										   "failed to create survey directory: " + ec.message() );
		}
		auto [specBytes, meshBytes] = serializeSurveyPackage( pkg );
		auto writeAll = []( const std::filesystem::path& p,
							std::span<const uint8_t> bytes ) -> SurveyResult<engine::fx::Unit> {
			std::ofstream ofs( p, std::ios::binary | std::ios::trunc );
			if ( !ofs )
				return surveyErr<engine::fx::Unit>( SurveyStatus::IoError, p.string(), "failed to open for writing" );
			ofs.write( reinterpret_cast<const char*>( bytes.data() ), static_cast<std::streamsize>( bytes.size() ) );
			if ( !ofs.good() )
				return surveyErr<engine::fx::Unit>( SurveyStatus::IoError, p.string(), "write failed" );
			return surveyOk<engine::fx::Unit>( engine::fx::Unit{} );
		};
		if ( auto w1 = writeAll( surveyDir / "mesh.bin", meshBytes ); !w1 )
			return surveyErr<std::string>( std::move( w1 ).error() );
		if ( auto w2 = writeAll( surveyDir / "survey.json", specBytes ); !w2 )
			return surveyErr<std::string>( std::move( w2 ).error() );
		return surveyOk<std::string>( survey_detail::sha256Hex( specBytes ) );
	}
};

} // namespace engine::lighting

#endif // ORRA_ENGINE_LIGHTING_LIGHT_SURVEY_READER_HPP_INCLUDED
