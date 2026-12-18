#pragma once
#ifndef ORRA_ENGINE_TOOLS_FRONTIER_MULTI_DOMAIN_GRAPHS_OPEN_ASSETS_AND_TELEMETRY_HPP_INCLUDED
#define ORRA_ENGINE_TOOLS_FRONTIER_MULTI_DOMAIN_GRAPHS_OPEN_ASSETS_AND_TELEMETRY_HPP_INCLUDED

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <optional>
#include <queue>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::tools::frontier {

// ============================================================================
// Strict Mirrored Config Schema
// Mirrors: OrraMetal/Engine/Config/Tools/Frontier/
//          multi_domain_graphs_open_assets_and_telemetry_config.json
// ============================================================================

struct MultiDomainGraphsOpenAssetsAndTelemetryConfig {
	bool enabled = true;

	struct GraphConfig {
		uint32_t maxNodes = 4096u;
		uint32_t maxEdges = 8192u;
		uint32_t maxBytecodeInstructions = 4096u;
		size_t maxShaderSourceBytes = 262144u;
		bool enableDeadNodePruning = true;
		bool strictTypeChecking = true;
		uint32_t audioSampleRateHz = 48000u;
		float pcgDefaultCellSizeM = 4.0f;
	} graph{};

	struct AssetsConfig {
		uint32_t maxVertices = 2000000u;
		uint32_t maxIndices = 6000000u;
		uint32_t maxSceneNodes = 65536u;
		uint32_t maxMaterials = 4096u;
		size_t maxGlbBytes = 268435456u;
		float vdbDefaultVoxelSizeM = 0.25f;
		uint32_t vdbMaxLeafNodes = 131072u;
	} assets{};

	struct TelemetryConfig {
		double hdrMinUs = 10.0;
		double hdrMaxUs = 1000000.0;
		uint32_t hdrSubBucketBits = 4u;
		float heatmapCellSizeM = 16.0f;
		uint32_t heatmapMaxCells = 65536u;
		float hotspotFrameTimeMs = 16.6667f;
		uint32_t hotspotDrawCallThreshold = 2500u;
		uint32_t hotspotStuckEventsThreshold = 3u;
		double regressionP95PctThreshold = 5.0;
		double regressionP99PctThreshold = 8.0;
		double regressionDrawCallPctThreshold = 10.0;
		uint32_t regressionMinSamples = 32u;
	} telemetry{};

	struct PresetsConfig {
		bool enforceStrictValidation = true;
		uint32_t defaultTargetFps = 60u;
		uint32_t maxOverlayLayers = 16u;
	} presets{};

	[[nodiscard]] static engine::core::ConfigResult<MultiDomainGraphsOpenAssetsAndTelemetryConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		MultiDomainGraphsOpenAssetsAndTelemetryConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );

		r.requireObject( "graph", [&]( engine::core::ConfigReader& g ) {
			cfg.graph.maxNodes = g.requireUint( "max_nodes", 1u, 1048576u );
			cfg.graph.maxEdges = g.requireUint( "max_edges", 1u, 2097152u );
			cfg.graph.maxBytecodeInstructions = g.requireUint( "max_bytecode_instructions", 1u, 1048576u );
			cfg.graph.maxShaderSourceBytes = g.requireSizeAtLeast( "max_shader_source_bytes", 256u );
			cfg.graph.enableDeadNodePruning = g.requireBool( "enable_dead_node_pruning" );
			cfg.graph.strictTypeChecking = g.requireBool( "strict_type_checking" );
			cfg.graph.audioSampleRateHz = g.requireUint( "audio_sample_rate_hz", 8000u, 384000u );
			cfg.graph.pcgDefaultCellSizeM = g.requireFloat( "pcg_default_cell_size_m", 0.05f, 10000.0f );
		} );

		r.requireObject( "assets", [&]( engine::core::ConfigReader& a ) {
			cfg.assets.maxVertices = a.requireUint( "max_vertices", 3u, 67108864u );
			cfg.assets.maxIndices = a.requireUint( "max_indices", 3u, 134217728u );
			cfg.assets.maxSceneNodes = a.requireUint( "max_scene_nodes", 1u, 1048576u );
			cfg.assets.maxMaterials = a.requireUint( "max_materials", 1u, 65536u );
			cfg.assets.maxGlbBytes = a.requireSizeAtLeast( "max_glb_bytes", 64u );
			cfg.assets.vdbDefaultVoxelSizeM = a.requireFloat( "vdb_default_voxel_size_m", 0.0001f, 1000.0f );
			cfg.assets.vdbMaxLeafNodes = a.requireUint( "vdb_max_leaf_nodes", 1u, 16777216u );
		} );

		r.requireObject( "telemetry", [&]( engine::core::ConfigReader& t ) {
			cfg.telemetry.hdrMinUs = t.requireDouble( "hdr_min_us", 0.001, 1.0e8 );
			cfg.telemetry.hdrMaxUs = t.requireDouble( "hdr_max_us", 0.01, 1.0e10 );
			cfg.telemetry.hdrSubBucketBits = t.requireUint( "hdr_sub_bucket_bits", 2u, kMaxHdrSubBucketBits );
			cfg.telemetry.heatmapCellSizeM = t.requireFloat( "heatmap_cell_size_m", 0.1f, 100000.0f );
			cfg.telemetry.heatmapMaxCells = t.requireUint( "heatmap_max_cells", 1u, 4194304u );
			cfg.telemetry.hotspotFrameTimeMs = t.requireFloat( "hotspot_frame_time_ms", 0.1f, 10000.0f );
			cfg.telemetry.hotspotDrawCallThreshold =
				t.requireUint( "hotspot_draw_call_threshold", 1u, 10000000u );
			cfg.telemetry.hotspotStuckEventsThreshold =
				t.requireUint( "hotspot_stuck_events_threshold", 1u, 1000000u );
			cfg.telemetry.regressionP95PctThreshold =
				t.requireDouble( "regression_p95_pct_threshold", 0.01, 500.0 );
			cfg.telemetry.regressionP99PctThreshold =
				t.requireDouble( "regression_p99_pct_threshold", 0.01, 500.0 );
			cfg.telemetry.regressionDrawCallPctThreshold =
				t.requireDouble( "regression_draw_call_pct_threshold", 0.01, 500.0 );
			cfg.telemetry.regressionMinSamples = t.requireUint( "regression_min_samples", 1u, 10000000u );
			if ( t.ok() && cfg.telemetry.hdrMaxUs <= cfg.telemetry.hdrMinUs ) {
				t.fail( engine::core::ConfigErrorCode::RangeViolation, "hdr_max_us",
						"hdr_max_us must be strictly greater than hdr_min_us" );
			}
		} );

		r.requireObject( "presets", [&]( engine::core::ConfigReader& p ) {
			cfg.presets.enforceStrictValidation = p.requireBool( "enforce_strict_validation" );
			cfg.presets.defaultTargetFps = p.requireUint( "default_target_fps", 15u, 480u );
			cfg.presets.maxOverlayLayers = p.requireUint( "max_overlay_layers", 1u, 128u );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<MultiDomainGraphsOpenAssetsAndTelemetryConfig>(
				std::move( st ).error() );
		}
		return engine::core::configOk<MultiDomainGraphsOpenAssetsAndTelemetryConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MultiDomainGraphsOpenAssetsAndTelemetryConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MultiDomainGraphsOpenAssetsAndTelemetryConfig>(
			"Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry" );
	}
};

// ============================================================================
// Internal Numeric, String, CRC32 & Base64 Helpers
// ============================================================================

namespace detail {

inline constexpr float kTwoPiF = 6.28318530717958647692f;
inline constexpr float kDegToRadF = 0.01745329251994329577f;

[[nodiscard]] inline bool isFiniteVec2( const Vec2f& v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y );
}

[[nodiscard]] inline bool isFiniteVec3( const Vec3f& v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

[[nodiscard]] inline bool isFiniteVec3d( const Vec3d& v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

[[nodiscard]] inline bool isFiniteVec4( const Vec4f& v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ) && std::isfinite( v.w );
}

[[nodiscard]] inline bool isFiniteQuat( const Quatf& q ) noexcept {
	return std::isfinite( q.w ) && std::isfinite( q.x ) && std::isfinite( q.y ) && std::isfinite( q.z );
}

[[nodiscard]] inline uint32_t xorshift32( uint32_t& state ) noexcept {
	uint32_t x = ( state == 0u ) ? 0x9E3779B9u : state;
	x ^= x << 13u;
	x ^= x >> 17u;
	x ^= x << 5u;
	state = x;
	return x;
}

[[nodiscard]] inline float rand01( uint32_t& state ) noexcept {
	return static_cast<float>( xorshift32( state ) & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f );
}

[[nodiscard]] inline uint32_t crc32Compute( std::span<const uint8_t> data ) noexcept {
	uint32_t crc = 0xFFFFFFFFu;
	for ( const uint8_t b : data ) {
		crc ^= static_cast<uint32_t>( b );
		for ( uint32_t bit = 0u; bit < 8u; ++bit ) {
			const uint32_t mask = static_cast<uint32_t>( -static_cast<int32_t>( crc & 1u ) );
			crc = ( crc >> 1u ) ^ ( 0xEDB88320u & mask );
		}
	}
	return ~crc;
}

[[nodiscard]] inline std::string formatMetalFloat( float v ) {
	if ( !std::isfinite( v ) ) {
		return "0.0f";
	}
	if ( v == 0.0f ) {
		return "0.0f";
	}
	char buf[64]{};
	std::snprintf( buf, sizeof( buf ), "%.7g", static_cast<double>( v ) );
	std::string s( buf );
	if ( s.find( '.' ) == std::string::npos && s.find( 'e' ) == std::string::npos &&
		 s.find( 'E' ) == std::string::npos ) {
		s.append( ".0" );
	}
	s.push_back( 'f' );
	return s;
}

[[nodiscard]] inline std::string formatJsonNumber( double v ) {
	if ( !std::isfinite( v ) || v == 0.0 ) {
		return "0.0";
	}
	char buf[64]{};
	std::snprintf( buf, sizeof( buf ), "%.9g", v );
	std::string s( buf );
	if ( s.find( '.' ) == std::string::npos && s.find( 'e' ) == std::string::npos &&
		 s.find( 'E' ) == std::string::npos ) {
		s.append( ".0" );
	}
	return s;
}

[[nodiscard]] inline std::string escapeJsonString( std::string_view input ) {
	std::string out;
	out.reserve( input.size() + 4u );
	for ( const char ch : input ) {
		switch ( ch ) {
			case '"':
				out.append( "\\\"" );
				break;
			case '\\':
				out.append( "\\\\" );
				break;
			case '\n':
				out.append( "\\n" );
				break;
			case '\r':
				out.append( "\\r" );
				break;
			case '\t':
				out.append( "\\t" );
				break;
			default:
				if ( static_cast<unsigned char>( ch ) < 0x20u ) {
					char esc[8]{};
					std::snprintf( esc, sizeof( esc ), "\\u%04x", static_cast<unsigned int>( ch ) );
					out.append( esc );
				} else {
					out.push_back( ch );
				}
				break;
		}
	}
	return out;
}

[[nodiscard]] inline std::string base64Encode( std::span<const uint8_t> data ) {
	static constexpr char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	out.reserve( ( ( data.size() + 2u ) / 3u ) * 4u );
	size_t i = 0u;
	while ( i + 2u < data.size() ) {
		const uint32_t triple = ( static_cast<uint32_t>( data[i] ) << 16u ) |
								( static_cast<uint32_t>( data[i + 1u] ) << 8u ) |
								static_cast<uint32_t>( data[i + 2u] );
		out.push_back( kAlphabet[( triple >> 18u ) & 0x3Fu] );
		out.push_back( kAlphabet[( triple >> 12u ) & 0x3Fu] );
		out.push_back( kAlphabet[( triple >> 6u ) & 0x3Fu] );
		out.push_back( kAlphabet[triple & 0x3Fu] );
		i += 3u;
	}
	const size_t rem = data.size() - i;
	if ( rem == 1u ) {
		const uint32_t triple = static_cast<uint32_t>( data[i] ) << 16u;
		out.push_back( kAlphabet[( triple >> 18u ) & 0x3Fu] );
		out.push_back( kAlphabet[( triple >> 12u ) & 0x3Fu] );
		out.push_back( '=' );
		out.push_back( '=' );
	} else if ( rem == 2u ) {
		const uint32_t triple =
			( static_cast<uint32_t>( data[i] ) << 16u ) | ( static_cast<uint32_t>( data[i + 1u] ) << 8u );
		out.push_back( kAlphabet[( triple >> 18u ) & 0x3Fu] );
		out.push_back( kAlphabet[( triple >> 12u ) & 0x3Fu] );
		out.push_back( kAlphabet[( triple >> 6u ) & 0x3Fu] );
		out.push_back( '=' );
	}
	return out;
}

[[nodiscard]] inline bool base64Decode( std::string_view encoded, std::vector<uint8_t>& out ) {
	out.clear();
	auto decodeChar = []( unsigned char c ) -> int {
		if ( c >= 'A' && c <= 'Z' )
			return static_cast<int>( c - 'A' );
		if ( c >= 'a' && c <= 'z' )
			return static_cast<int>( c - 'a' ) + 26;
		if ( c >= '0' && c <= '9' )
			return static_cast<int>( c - '0' ) + 52;
		if ( c == '+' )
			return 62;
		if ( c == '/' )
			return 63;
		return -1;
	};

	if ( ( encoded.size() % 4u ) != 0u ) {
		return false;
	}
	out.reserve( ( encoded.size() / 4u ) * 3u );
	for ( size_t i = 0u; i < encoded.size(); i += 4u ) {
		const unsigned char c0 = static_cast<unsigned char>( encoded[i] );
		const unsigned char c1 = static_cast<unsigned char>( encoded[i + 1u] );
		const unsigned char c2 = static_cast<unsigned char>( encoded[i + 2u] );
		const unsigned char c3 = static_cast<unsigned char>( encoded[i + 3u] );
		const int v0 = decodeChar( c0 );
		const int v1 = decodeChar( c1 );
		if ( v0 < 0 || v1 < 0 ) {
			return false;
		}
		const bool pad2 = ( c2 == '=' );
		const bool pad3 = ( c3 == '=' );
		if ( pad2 && !pad3 ) {
			return false;
		}
		const int v2 = pad2 ? 0 : decodeChar( c2 );
		const int v3 = pad3 ? 0 : decodeChar( c3 );
		if ( v2 < 0 || v3 < 0 ) {
			return false;
		}
		if ( ( pad2 || pad3 ) && ( i + 4u != encoded.size() ) ) {
			return false;
		}
		const uint32_t triple = ( static_cast<uint32_t>( v0 ) << 18u ) |
								( static_cast<uint32_t>( v1 ) << 12u ) | ( static_cast<uint32_t>( v2 ) << 6u ) |
								static_cast<uint32_t>( v3 );
		out.push_back( static_cast<uint8_t>( ( triple >> 16u ) & 0xFFu ) );
		if ( !pad2 ) {
			out.push_back( static_cast<uint8_t>( ( triple >> 8u ) & 0xFFu ) );
		}
		if ( !pad3 ) {
			out.push_back( static_cast<uint8_t>( triple & 0xFFu ) );
		}
	}
	return true;
}

template <class T> inline void appendPodBytes( std::vector<uint8_t>& buf, const T& value ) {
	static_assert( std::is_trivially_copyable_v<T> );
	const size_t offset = buf.size();
	buf.resize( offset + sizeof( T ) );
	std::memcpy( buf.data() + offset, &value, sizeof( T ) );
}

template <class T>
[[nodiscard]] inline bool readPodBytes( std::span<const uint8_t> buf, size_t& cursor, T& out ) {
	static_assert( std::is_trivially_copyable_v<T> );
	if ( cursor > buf.size() || sizeof( T ) > ( buf.size() - cursor ) ) {
		return false;
	}
	std::memcpy( &out, buf.data() + cursor, sizeof( T ) );
	cursor += sizeof( T );
	return true;
}

[[nodiscard]] inline int32_t floorDivPow2( int32_t v, uint32_t shift ) noexcept {
	const int64_t d = int64_t{ 1 } << shift;
	const int64_t x = static_cast<int64_t>( v );
	const int64_t q = ( x >= 0 ) ? ( x / d ) : ( -( ( -x + d - 1 ) / d ) );
	return static_cast<int32_t>( q );
}

[[nodiscard]] inline uint32_t floorModPow2( int32_t v, uint32_t shift ) noexcept {
	const int64_t d = int64_t{ 1 } << shift;
	const int64_t q = static_cast<int64_t>( floorDivPow2( v, shift ) );
	return static_cast<uint32_t>( static_cast<int64_t>( v ) - q * d );
}

[[nodiscard]] inline uint64_t packSigned3DKey( int32_t x, int32_t y, int32_t z ) noexcept {
	constexpr uint64_t kMask21 = ( uint64_t{ 1 } << 21u ) - 1ull;
	const uint64_t ux = static_cast<uint64_t>( static_cast<int64_t>( x ) + ( 1 << 20 ) ) & kMask21;
	const uint64_t uy = static_cast<uint64_t>( static_cast<int64_t>( y ) + ( 1 << 20 ) ) & kMask21;
	const uint64_t uz = static_cast<uint64_t>( static_cast<int64_t>( z ) + ( 1 << 20 ) ) & kMask21;
	return ( ux << 42u ) | ( uy << 21u ) | uz;
}

[[nodiscard]] inline float hash2DNoise01( int32_t ix, int32_t iz, uint32_t seed ) noexcept {
	uint32_t h = static_cast<uint32_t>( ix ) * 374761393u + static_cast<uint32_t>( iz ) * 668265263u +
				 seed * 1442695041u;
	h = ( h ^ ( h >> 13u ) ) * 1274126177u;
	h ^= ( h >> 16u );
	return static_cast<float>( h & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f );
}

inline constexpr float kSafeInt32CoordLimitF = 1.0e9f;
inline constexpr double kSafeInt32CoordLimitD = 1.0e9;

[[nodiscard]] inline int32_t safeFloorToInt32( double v ) noexcept {
	if ( !std::isfinite( v ) ) {
		return 0;
	}
	const double clamped = std::clamp( v, -kSafeInt32CoordLimitD, kSafeInt32CoordLimitD );
	return static_cast<int32_t>( std::floor( clamped ) );
}

[[nodiscard]] inline int32_t safeCeilToInt32( double v ) noexcept {
	if ( !std::isfinite( v ) ) {
		return 0;
	}
	const double clamped = std::clamp( v, -kSafeInt32CoordLimitD, kSafeInt32CoordLimitD );
	return static_cast<int32_t>( std::ceil( clamped ) );
}

[[nodiscard]] inline float valueNoise2D( float x, float z, uint32_t seed ) noexcept {
	if ( !std::isfinite( x ) || !std::isfinite( z ) ) {
		return 0.0f;
	}
	const float cx = std::clamp( x, -kSafeInt32CoordLimitF, kSafeInt32CoordLimitF );
	const float cz = std::clamp( z, -kSafeInt32CoordLimitF, kSafeInt32CoordLimitF );
	const int32_t ix = static_cast<int32_t>( std::floor( cx ) );
	const int32_t iz = static_cast<int32_t>( std::floor( cz ) );
	const float fx = std::clamp( cx - static_cast<float>( ix ), 0.0f, 1.0f );
	const float fz = std::clamp( cz - static_cast<float>( iz ), 0.0f, 1.0f );
	const float u = fx * fx * ( 3.0f - 2.0f * fx );
	const float v = fz * fz * ( 3.0f - 2.0f * fz );
	const float n00 = hash2DNoise01( ix, iz, seed );
	const float n10 = hash2DNoise01( ix + 1, iz, seed );
	const float n01 = hash2DNoise01( ix, iz + 1, seed );
	const float n11 = hash2DNoise01( ix + 1, iz + 1, seed );
	const float nx0 = n00 + ( n10 - n00 ) * u;
	const float nx1 = n01 + ( n11 - n01 ) * u;
	return nx0 + ( nx1 - nx0 ) * v;
}

} // namespace detail

// ============================================================================
// 1. Multi-Domain Typed NodeGraph Compiler Dialects
// ============================================================================

struct DialectGraphDiagnostic {
	DialectGraphError code = DialectGraphError::None;
	uint32_t nodeId = kInvalidNodeId;
	std::string detail{};
};

template <class T> using DialectGraphResult = engine::fx::Result<T, DialectGraphDiagnostic>;

template <class T> [[nodiscard]] inline DialectGraphResult<T> graphOk( T value ) {
	return DialectGraphResult<T>::success( std::move( value ) );
}

template <class T>
[[nodiscard]] inline DialectGraphResult<T> graphErr( DialectGraphError code, std::string detail,
													 uint32_t nodeId = kInvalidNodeId ) {
	return DialectGraphResult<T>::failure( DialectGraphDiagnostic{ code, nodeId, std::move( detail ) } );
}

struct NodeOpSignature {
	bool isSharedMath = false;
	GraphDialect dialect = GraphDialect::ShaderMaterial;
	uint8_t inputCount = 0u;
	std::array<PinType, 4> inputTypes{};
	std::array<bool, 4> inputRequired{};
	uint8_t outputCount = 0u;
	std::array<PinType, 2> outputTypes{};
	bool isTerminalOutput = false;
};

[[nodiscard]] inline constexpr NodeOpSignature getOpSignature( GraphOp op ) noexcept {
	NodeOpSignature s{};
	switch ( op ) {
		case GraphOp::ConstScalar:
			s.isSharedMath = true;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Scalar;
			return s;
		case GraphOp::ConstVec3:
			s.isSharedMath = true;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Vec3;
			return s;
		case GraphOp::ConstVec4:
			s.isSharedMath = true;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Vec4;
			return s;
		case GraphOp::AddScalar:
		case GraphOp::MulScalar:
			s.isSharedMath = true;
			s.inputCount = 2u;
			s.inputTypes = { PinType::Scalar, PinType::Scalar, PinType::Scalar, PinType::Scalar };
			s.inputRequired = { true, true, false, false };
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Scalar;
			return s;
		case GraphOp::MixScalar:
			s.isSharedMath = true;
			s.inputCount = 3u;
			s.inputTypes = { PinType::Scalar, PinType::Scalar, PinType::Scalar, PinType::Scalar };
			s.inputRequired = { true, true, true, false };
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Scalar;
			return s;
		case GraphOp::Clamp01Scalar:
		case GraphOp::SinScalar:
			s.isSharedMath = true;
			s.inputCount = 1u;
			s.inputTypes[0] = PinType::Scalar;
			s.inputRequired[0] = true;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Scalar;
			return s;
		case GraphOp::AddVec3:
		case GraphOp::MulVec3:
			s.isSharedMath = true;
			s.inputCount = 2u;
			s.inputTypes = { PinType::Vec3, PinType::Vec3, PinType::Scalar, PinType::Scalar };
			s.inputRequired = { true, true, false, false };
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Vec3;
			return s;
		case GraphOp::MixVec3:
			s.isSharedMath = true;
			s.inputCount = 3u;
			s.inputTypes = { PinType::Vec3, PinType::Vec3, PinType::Scalar, PinType::Scalar };
			s.inputRequired = { true, true, true, false };
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Vec3;
			return s;
		case GraphOp::ScaleVec3:
			s.isSharedMath = true;
			s.inputCount = 2u;
			s.inputTypes = { PinType::Vec3, PinType::Scalar, PinType::Scalar, PinType::Scalar };
			s.inputRequired = { true, true, false, false };
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Vec3;
			return s;

		// Shader / Material dialect
		case GraphOp::ShaderInputUv:
			s.dialect = GraphDialect::ShaderMaterial;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Vec2;
			return s;
		case GraphOp::ShaderInputNormal:
		case GraphOp::ShaderInputViewDir:
			s.dialect = GraphDialect::ShaderMaterial;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Vec3;
			return s;
		case GraphOp::ShaderInputTime:
			s.dialect = GraphDialect::ShaderMaterial;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Scalar;
			return s;
		case GraphOp::ShaderFresnel:
			s.dialect = GraphDialect::ShaderMaterial;
			s.inputCount = 3u;
			s.inputTypes = { PinType::Vec3, PinType::Vec3, PinType::Scalar, PinType::Scalar };
			s.inputRequired = { true, true, false, false };
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Scalar;
			return s;
		case GraphOp::ShaderChecker:
			s.dialect = GraphDialect::ShaderMaterial;
			s.inputCount = 2u;
			s.inputTypes = { PinType::Vec2, PinType::Scalar, PinType::Scalar, PinType::Scalar };
			s.inputRequired = { true, false, false, false };
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Scalar;
			return s;
		case GraphOp::ShaderOutputPbr:
			s.dialect = GraphDialect::ShaderMaterial;
			s.inputCount = 4u;
			s.inputTypes = { PinType::Vec3, PinType::Scalar, PinType::Scalar, PinType::Vec3 };
			s.inputRequired = { true, false, false, false };
			s.isTerminalOutput = true;
			return s;

		// Audio DSP dialect
		case GraphOp::AudioOscSine:
		case GraphOp::AudioOscSaw:
		case GraphOp::AudioWhiteNoise:
			s.dialect = GraphDialect::AudioDsp;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::AudioBuffer;
			return s;
		case GraphOp::AudioGain:
		case GraphOp::AudioLowPass:
		case GraphOp::AudioSoftClip:
			s.dialect = GraphDialect::AudioDsp;
			s.inputCount = 1u;
			s.inputTypes[0] = PinType::AudioBuffer;
			s.inputRequired[0] = true;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::AudioBuffer;
			return s;
		case GraphOp::AudioMix:
			s.dialect = GraphDialect::AudioDsp;
			s.inputCount = 2u;
			s.inputTypes = { PinType::AudioBuffer, PinType::AudioBuffer, PinType::Scalar, PinType::Scalar };
			s.inputRequired = { true, true, false, false };
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::AudioBuffer;
			return s;
		case GraphOp::AudioOutputMaster:
			s.dialect = GraphDialect::AudioDsp;
			s.inputCount = 1u;
			s.inputTypes[0] = PinType::AudioBuffer;
			s.inputRequired[0] = true;
			s.isTerminalOutput = true;
			return s;

		// VFX Emitter dialect
		case GraphOp::VfxSpawnRate:
			s.dialect = GraphDialect::VfxEmitter;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::ParticleStream;
			return s;
		case GraphOp::VfxInitVelocityCone:
		case GraphOp::VfxForceGravity:
		case GraphOp::VfxDrag:
		case GraphOp::VfxTurbulence:
		case GraphOp::VfxColorOverLife:
		case GraphOp::VfxSizeOverLife:
			s.dialect = GraphDialect::VfxEmitter;
			s.inputCount = 1u;
			s.inputTypes[0] = PinType::ParticleStream;
			s.inputRequired[0] = true;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::ParticleStream;
			return s;
		case GraphOp::VfxOutputEmitter:
			s.dialect = GraphDialect::VfxEmitter;
			s.inputCount = 1u;
			s.inputTypes[0] = PinType::ParticleStream;
			s.inputRequired[0] = true;
			s.isTerminalOutput = true;
			return s;

		// Animation Blend dialect
		case GraphOp::AnimClipSampler:
			s.dialect = GraphDialect::AnimationBlend;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Pose;
			return s;
		case GraphOp::AnimParamScalar:
			s.dialect = GraphDialect::AnimationBlend;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Scalar;
			return s;
		case GraphOp::AnimBlend1D:
		case GraphOp::AnimAdditiveBlend:
		case GraphOp::AnimLayeredMask:
			s.dialect = GraphDialect::AnimationBlend;
			s.inputCount = 3u;
			s.inputTypes = { PinType::Pose, PinType::Pose, PinType::Scalar, PinType::Scalar };
			s.inputRequired = { true, true, false, false };
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::Pose;
			return s;
		case GraphOp::AnimOutputPose:
			s.dialect = GraphDialect::AnimationBlend;
			s.inputCount = 1u;
			s.inputTypes[0] = PinType::Pose;
			s.inputRequired[0] = true;
			s.isTerminalOutput = true;
			return s;

		// Quest / Narrative dialect
		case GraphOp::QuestStart:
			s.dialect = GraphDialect::QuestNarrative;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::QuestFlow;
			return s;
		case GraphOp::QuestObjective:
			s.dialect = GraphDialect::QuestNarrative;
			s.inputCount = 1u;
			s.inputTypes[0] = PinType::QuestFlow;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::QuestFlow;
			return s;
		case GraphOp::QuestBranchChoice:
			s.dialect = GraphDialect::QuestNarrative;
			s.inputCount = 1u;
			s.inputTypes[0] = PinType::QuestFlow;
			s.outputCount = 2u;
			s.outputTypes = { PinType::QuestFlow, PinType::QuestFlow };
			return s;
		case GraphOp::QuestJoin:
			s.dialect = GraphDialect::QuestNarrative;
			s.inputCount = 2u;
			s.inputTypes = { PinType::QuestFlow, PinType::QuestFlow, PinType::QuestFlow, PinType::QuestFlow };
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::QuestFlow;
			return s;
		case GraphOp::QuestEnding:
			s.dialect = GraphDialect::QuestNarrative;
			s.inputCount = 1u;
			s.inputTypes[0] = PinType::QuestFlow;
			s.isTerminalOutput = true;
			return s;

		// PCG Biome / Scatter dialect
		case GraphOp::PcgHeightRange:
		case GraphOp::PcgSlopeMask:
		case GraphOp::PcgBiomeNoise:
		case GraphOp::PcgExclusionRadius:
			s.dialect = GraphDialect::PcgBiomeScatter;
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::SpatialField;
			return s;
		case GraphOp::PcgFieldMultiply:
		case GraphOp::PcgFieldSubtract:
			s.dialect = GraphDialect::PcgBiomeScatter;
			s.inputCount = 2u;
			s.inputTypes = { PinType::SpatialField, PinType::SpatialField, PinType::Scalar, PinType::Scalar };
			s.inputRequired = { true, true, false, false };
			s.outputCount = 1u;
			s.outputTypes[0] = PinType::SpatialField;
			return s;
		case GraphOp::PcgOutputScatter:
			s.dialect = GraphDialect::PcgBiomeScatter;
			s.inputCount = 1u;
			s.inputTypes[0] = PinType::SpatialField;
			s.inputRequired[0] = true;
			s.isTerminalOutput = true;
			return s;
	}
	return s;
}

struct GraphNode {
	uint32_t id = 0u;
	GraphOp op = GraphOp::ConstScalar;
	std::array<float, 8> fParams{};
	std::array<uint32_t, 4> uParams{};
	std::string label{};
};

struct GraphEdge {
	uint32_t srcNode = kInvalidNodeId;
	uint8_t srcPort = 0u;
	uint32_t dstNode = kInvalidNodeId;
	uint8_t dstPort = 0u;
};

struct MultiDomainGraph {
	GraphDialect dialect = GraphDialect::ShaderMaterial;
	std::string name{};
	std::vector<GraphNode> nodes{};
	std::vector<GraphEdge> edges{};

	uint32_t addNode( uint32_t id, GraphOp op, std::array<float, 8> fParams = {},
					  std::array<uint32_t, 4> uParams = {}, std::string label = {} ) {
		nodes.push_back( GraphNode{ id, op, fParams, uParams, std::move( label ) } );
		return id;
	}

	void connect( uint32_t srcNode, uint8_t srcPort, uint32_t dstNode, uint8_t dstPort ) {
		edges.push_back( GraphEdge{ srcNode, srcPort, dstNode, dstPort } );
	}
};

struct CompiledDagIr {
	GraphDialect dialect = GraphDialect::ShaderMaterial;
	std::vector<GraphNode> topoNodes{};
	std::vector<GraphEdge> liveEdges{};
	std::vector<uint32_t> prunedNodeIds{};
	std::unordered_map<uint32_t, uint32_t> nodeIdToTopoIndex{};
};

[[nodiscard]] inline DialectGraphResult<CompiledDagIr>
compileGraphIr( const MultiDomainGraph& graph, const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg,
				bool allowPrune = true ) {
	if ( !cfg.enabled ) {
		return graphErr<CompiledDagIr>( DialectGraphError::Disabled, "subsystem disabled in config" );
	}
	if ( graph.nodes.empty() ) {
		return graphErr<CompiledDagIr>( DialectGraphError::EmptyGraph, "graph contains zero nodes" );
	}
	if ( graph.nodes.size() > cfg.graph.maxNodes ) {
		return graphErr<CompiledDagIr>( DialectGraphError::BudgetExceeded, "node count exceeds max_nodes" );
	}
	if ( graph.edges.size() > cfg.graph.maxEdges ) {
		return graphErr<CompiledDagIr>( DialectGraphError::BudgetExceeded, "edge count exceeds max_edges" );
	}

	std::unordered_map<uint32_t, size_t> idToIndex;
	idToIndex.reserve( graph.nodes.size() );
	std::vector<size_t> terminalIndices;

	for ( size_t i = 0u; i < graph.nodes.size(); ++i ) {
		const GraphNode& node = graph.nodes[i];
		if ( node.id == kInvalidNodeId ) {
			return graphErr<CompiledDagIr>( DialectGraphError::InvalidNodeId, "reserved invalid node ID",
											node.id );
		}
		if ( !idToIndex.emplace( node.id, i ).second ) {
			return graphErr<CompiledDagIr>( DialectGraphError::DuplicateNodeId, "duplicate node ID", node.id );
		}
		for ( const float fp : node.fParams ) {
			if ( !std::isfinite( fp ) ) {
				return graphErr<CompiledDagIr>( DialectGraphError::NonFiniteParameter,
												"non-finite float parameter in node", node.id );
			}
		}
		const NodeOpSignature sig = getOpSignature( node.op );
		if ( !sig.isSharedMath && sig.dialect != graph.dialect ) {
			return graphErr<CompiledDagIr>( DialectGraphError::DialectMismatch,
											"node op does not belong to graph dialect", node.id );
		}
		if ( sig.isTerminalOutput ) {
			terminalIndices.push_back( i );
		}
	}

	if ( terminalIndices.empty() && graph.dialect != GraphDialect::QuestNarrative ) {
		return graphErr<CompiledDagIr>( DialectGraphError::MissingTerminalOutput,
										"graph has no terminal output node" );
	}

	const size_t n = graph.nodes.size();
	std::vector<std::vector<size_t>> adj( n );
	std::vector<std::vector<size_t>> revAdj( n );
	std::vector<std::array<bool, 4>> inputBound( n, std::array<bool, 4>{ false, false, false, false } );

	for ( const GraphEdge& e : graph.edges ) {
		const auto srcIt = idToIndex.find( e.srcNode );
		if ( srcIt == idToIndex.end() ) {
			return graphErr<CompiledDagIr>( DialectGraphError::InvalidNodeId, "edge source node not found",
											e.srcNode );
		}
		const auto dstIt = idToIndex.find( e.dstNode );
		if ( dstIt == idToIndex.end() ) {
			return graphErr<CompiledDagIr>( DialectGraphError::InvalidNodeId, "edge destination node not found",
											e.dstNode );
		}
		const size_t si = srcIt->second;
		const size_t di = dstIt->second;
		const NodeOpSignature srcSig = getOpSignature( graph.nodes[si].op );
		const NodeOpSignature dstSig = getOpSignature( graph.nodes[di].op );
		if ( e.srcPort >= srcSig.outputCount ) {
			return graphErr<CompiledDagIr>( DialectGraphError::InvalidPortIndex,
											"source output port out of range", e.srcNode );
		}
		if ( e.dstPort >= dstSig.inputCount ) {
			return graphErr<CompiledDagIr>( DialectGraphError::InvalidPortIndex,
											"destination input port out of range", e.dstNode );
		}
		if ( cfg.graph.strictTypeChecking && srcSig.outputTypes[e.srcPort] != dstSig.inputTypes[e.dstPort] ) {
			std::ostringstream oss;
			oss << "port type mismatch: " << pinTypeName( srcSig.outputTypes[e.srcPort] ) << " -> "
				<< pinTypeName( dstSig.inputTypes[e.dstPort] );
			return graphErr<CompiledDagIr>( DialectGraphError::TypeMismatch, oss.str(), e.dstNode );
		}
		adj[si].push_back( di );
		revAdj[di].push_back( si );
		if ( e.dstPort < 4u ) {
			inputBound[di][e.dstPort] = true;
		}
	}

	// Deterministic Kahn topological sort over the full graph to reject any cycles everywhere.
	std::vector<uint32_t> inDegree( n, 0u );
	for ( size_t u = 0u; u < n; ++u ) {
		for ( const size_t v : adj[u] ) {
			++inDegree[v];
		}
	}
	using QueueItem = std::pair<uint32_t, size_t>;
	std::priority_queue<QueueItem, std::vector<QueueItem>, std::greater<QueueItem>> ready;
	for ( size_t i = 0u; i < n; ++i ) {
		if ( inDegree[i] == 0u ) {
			ready.emplace( graph.nodes[i].id, i );
		}
	}
	std::vector<size_t> fullTopo;
	fullTopo.reserve( n );
	while ( !ready.empty() ) {
		const size_t u = ready.top().second;
		ready.pop();
		fullTopo.push_back( u );
		for ( const size_t v : adj[u] ) {
			if ( --inDegree[v] == 0u ) {
				ready.emplace( graph.nodes[v].id, v );
			}
		}
	}
	if ( fullTopo.size() != n ) {
		uint32_t cycleNodeId = kInvalidNodeId;
		for ( size_t i = 0u; i < n; ++i ) {
			if ( inDegree[i] > 0u ) {
				if ( cycleNodeId == kInvalidNodeId || graph.nodes[i].id < cycleNodeId ) {
					cycleNodeId = graph.nodes[i].id;
				}
			}
		}
		return graphErr<CompiledDagIr>( DialectGraphError::CycleDetected, "cycle detected in DAG IR",
										cycleNodeId );
	}

	// Dead-node pruning (reverse reachability from terminal outputs).
	std::vector<uint8_t> live( n, 1u );
	if ( allowPrune && cfg.graph.enableDeadNodePruning && !terminalIndices.empty() ) {
		std::fill( live.begin(), live.end(), 0u );
		std::queue<size_t> q;
		for ( const size_t ti : terminalIndices ) {
			live[ti] = 1u;
			q.push( ti );
		}
		while ( !q.empty() ) {
			const size_t cur = q.front();
			q.pop();
			for ( const size_t prev : revAdj[cur] ) {
				if ( !live[prev] ) {
					live[prev] = 1u;
					q.push( prev );
				}
			}
		}
	}

	// Verify required inputs on every live node.
	for ( size_t i = 0u; i < n; ++i ) {
		if ( !live[i] ) {
			continue;
		}
		const NodeOpSignature sig = getOpSignature( graph.nodes[i].op );
		for ( uint8_t p = 0u; p < sig.inputCount; ++p ) {
			if ( sig.inputRequired[p] && !inputBound[i][p] ) {
				return graphErr<CompiledDagIr>( DialectGraphError::MissingRequiredInput,
												"missing required input connection on live node",
												graph.nodes[i].id );
			}
		}
	}

	CompiledDagIr out{};
	out.dialect = graph.dialect;
	out.topoNodes.reserve( n );
	for ( const size_t idx : fullTopo ) {
		if ( live[idx] ) {
			const uint32_t topoIdx = static_cast<uint32_t>( out.topoNodes.size() );
			out.nodeIdToTopoIndex.emplace( graph.nodes[idx].id, topoIdx );
			out.topoNodes.push_back( graph.nodes[idx] );
		} else {
			out.prunedNodeIds.push_back( graph.nodes[idx].id );
		}
	}
	std::sort( out.prunedNodeIds.begin(), out.prunedNodeIds.end() );

	out.liveEdges.reserve( graph.edges.size() );
	for ( const GraphEdge& e : graph.edges ) {
		if ( out.nodeIdToTopoIndex.contains( e.srcNode ) && out.nodeIdToTopoIndex.contains( e.dstNode ) ) {
			out.liveEdges.push_back( e );
		}
	}
	return graphOk<CompiledDagIr>( std::move( out ) );
}

// ----------------------------------------------------------------------------
// Dialect 1: Shader / Material Graph -> Metal 3.1 Shading Language (.metal)
// ----------------------------------------------------------------------------

struct CompiledShaderProgram {
	std::string metalSource{};
	std::string entryFunctionName = "evaluateMaterialGraph";
	std::string kernelFunctionName = "evaluateMaterialGraphKernel";
	uint32_t liveNodeCount = 0u;
	uint32_t prunedNodeCount = 0u;
	std::vector<uint32_t> prunedNodeIds{};
};

[[nodiscard]] inline DialectGraphResult<CompiledShaderProgram>
compileShaderDialect( const MultiDomainGraph& graph,
					  const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( graph.dialect != GraphDialect::ShaderMaterial ) {
		return graphErr<CompiledShaderProgram>( DialectGraphError::DialectMismatch,
												"expected ShaderMaterial dialect" );
	}
	auto irRes = compileGraphIr( graph, cfg, true );
	if ( !irRes ) {
		return DialectGraphResult<CompiledShaderProgram>::failure( std::move( irRes ).error() );
	}
	const CompiledDagIr& ir = irRes.value();
	const size_t n = ir.topoNodes.size();

	std::vector<std::array<uint32_t, 4>> inputSrcTopo(
		n, std::array<uint32_t, 4>{ kInvalidIndex, kInvalidIndex, kInvalidIndex, kInvalidIndex } );
	std::vector<uint32_t> useCount( n, 0u );

	for ( const GraphEdge& e : ir.liveEdges ) {
		const uint32_t si = ir.nodeIdToTopoIndex.at( e.srcNode );
		const uint32_t di = ir.nodeIdToTopoIndex.at( e.dstNode );
		if ( e.dstPort < 4u ) {
			inputSrcTopo[di][e.dstPort] = si;
			++useCount[si];
		}
	}

	auto varName = []( uint32_t idx ) -> std::string { return "v_" + std::to_string( idx ); };

	bool usesInputStruct = false;
	for ( const GraphNode& node : ir.topoNodes ) {
		if ( node.op == GraphOp::ShaderInputUv || node.op == GraphOp::ShaderInputNormal ||
			 node.op == GraphOp::ShaderInputViewDir || node.op == GraphOp::ShaderInputTime ) {
			usesInputStruct = true;
			break;
		}
	}

	std::ostringstream oss;
	oss << "#include <metal_stdlib>\n";
	oss << "using namespace metal;\n\n";
	oss << "struct CompiledPbrSurfaceInput {\n";
	oss << "    float2 uv;\n";
	oss << "    float3 normal;\n";
	oss << "    float3 viewDir;\n";
	oss << "    float timeSec;\n";
	oss << "};\n\n";
	oss << "struct CompiledPbrSurfaceOutput {\n";
	oss << "    float3 baseColor;\n";
	oss << "    float metallic;\n";
	oss << "    float roughness;\n";
	oss << "    float3 emissive;\n";
	oss << "};\n\n";
	oss << "inline CompiledPbrSurfaceOutput evaluateMaterialGraph(CompiledPbrSurfaceInput in) {\n";
	if ( !usesInputStruct ) {
		oss << "    (void)in;\n";
	}
	oss << "    CompiledPbrSurfaceOutput out;\n";
	oss << "    out.baseColor = float3(0.0f);\n";
	oss << "    out.metallic = 0.0f;\n";
	oss << "    out.roughness = 0.5f;\n";
	oss << "    out.emissive = float3(0.0f);\n";

	for ( size_t i = 0u; i < n; ++i ) {
		const GraphNode& node = ir.topoNodes[i];
		const uint32_t idx = static_cast<uint32_t>( i );
		const auto& inIdx = inputSrcTopo[i];
		const std::string vn = varName( idx );
		bool emittedLocal = true;

		switch ( node.op ) {
			case GraphOp::ConstScalar:
				oss << "    const float " << vn << " = " << detail::formatMetalFloat( node.fParams[0] )
					<< ";\n";
				break;
			case GraphOp::ConstVec3:
				oss << "    const float3 " << vn << " = float3(" << detail::formatMetalFloat( node.fParams[0] )
					<< ", " << detail::formatMetalFloat( node.fParams[1] ) << ", "
					<< detail::formatMetalFloat( node.fParams[2] ) << ");\n";
				break;
			case GraphOp::ConstVec4:
				oss << "    const float4 " << vn << " = float4(" << detail::formatMetalFloat( node.fParams[0] )
					<< ", " << detail::formatMetalFloat( node.fParams[1] ) << ", "
					<< detail::formatMetalFloat( node.fParams[2] ) << ", "
					<< detail::formatMetalFloat( node.fParams[3] ) << ");\n";
				break;
			case GraphOp::AddScalar:
				oss << "    const float " << vn << " = " << varName( inIdx[0] ) << " + " << varName( inIdx[1] )
					<< ";\n";
				break;
			case GraphOp::MulScalar:
				oss << "    const float " << vn << " = " << varName( inIdx[0] ) << " * " << varName( inIdx[1] )
					<< ";\n";
				break;
			case GraphOp::MixScalar:
				oss << "    const float " << vn << " = mix(" << varName( inIdx[0] ) << ", "
					<< varName( inIdx[1] ) << ", clamp(" << varName( inIdx[2] ) << ", 0.0f, 1.0f));\n";
				break;
			case GraphOp::Clamp01Scalar:
				oss << "    const float " << vn << " = clamp(" << varName( inIdx[0] ) << ", 0.0f, 1.0f);\n";
				break;
			case GraphOp::SinScalar:
				oss << "    const float " << vn << " = sin(" << varName( inIdx[0] ) << ");\n";
				break;
			case GraphOp::AddVec3:
				oss << "    const float3 " << vn << " = " << varName( inIdx[0] ) << " + " << varName( inIdx[1] )
					<< ";\n";
				break;
			case GraphOp::MulVec3:
				oss << "    const float3 " << vn << " = " << varName( inIdx[0] ) << " * " << varName( inIdx[1] )
					<< ";\n";
				break;
			case GraphOp::MixVec3:
				oss << "    const float3 " << vn << " = mix(" << varName( inIdx[0] ) << ", "
					<< varName( inIdx[1] ) << ", float3(clamp(" << varName( inIdx[2] ) << ", 0.0f, 1.0f)));\n";
				break;
			case GraphOp::ScaleVec3:
				oss << "    const float3 " << vn << " = " << varName( inIdx[0] ) << " * " << varName( inIdx[1] )
					<< ";\n";
				break;
			case GraphOp::ShaderInputUv:
				oss << "    const float2 " << vn << " = in.uv;\n";
				break;
			case GraphOp::ShaderInputNormal:
				oss << "    const float3 " << vn << " = normalize(in.normal);\n";
				break;
			case GraphOp::ShaderInputViewDir:
				oss << "    const float3 " << vn << " = normalize(in.viewDir);\n";
				break;
			case GraphOp::ShaderInputTime:
				oss << "    const float " << vn << " = in.timeSec;\n";
				break;
			case GraphOp::ShaderFresnel: {
				const std::string pExpr =
					( inIdx[2] != kInvalidIndex )
						? varName( inIdx[2] )
						: detail::formatMetalFloat( node.fParams[0] > 0.0f ? node.fParams[0] : 5.0f );
				oss << "    const float " << vn << " = pow(1.0f - clamp(dot(normalize(" << varName( inIdx[0] )
					<< "), normalize(" << varName( inIdx[1] ) << ")), 0.0f, 1.0f), max(" << pExpr
					<< ", 1.0e-4f));\n";
				break;
			}
			case GraphOp::ShaderChecker: {
				const std::string scExpr =
					( inIdx[1] != kInvalidIndex )
						? varName( inIdx[1] )
						: detail::formatMetalFloat( node.fParams[0] > 0.0f ? node.fParams[0] : 4.0f );
				oss << "    const float2 cell_" << idx << " = floor(" << varName( inIdx[0] ) << " * " << scExpr
					<< ");\n";
				oss << "    const float " << vn << " = (fmod(fabs(cell_" << idx << ".x + cell_" << idx
					<< ".y), 2.0f) >= 1.0f) ? 1.0f : 0.0f;\n";
				break;
			}
			case GraphOp::ShaderOutputPbr: {
				emittedLocal = false;
				const std::string metExpr = ( inIdx[1] != kInvalidIndex )
												? varName( inIdx[1] )
												: detail::formatMetalFloat( node.fParams[0] );
				const std::string roughExpr = ( inIdx[2] != kInvalidIndex )
												  ? varName( inIdx[2] )
												  : detail::formatMetalFloat( node.fParams[1] );
				const std::string emisExpr =
					( inIdx[3] != kInvalidIndex ) ? varName( inIdx[3] ) : "float3(0.0f)";
				oss << "    out.baseColor = clamp(" << varName( inIdx[0] )
					<< ", float3(0.0f), float3(1.0f));\n";
				oss << "    out.metallic = clamp(" << metExpr << ", 0.0f, 1.0f);\n";
				oss << "    out.roughness = clamp(" << roughExpr << ", 0.02f, 1.0f);\n";
				oss << "    out.emissive = max(" << emisExpr << ", float3(0.0f));\n";
				break;
			}
			default:
				return graphErr<CompiledShaderProgram>( DialectGraphError::DialectMismatch,
														"unsupported op in ShaderMaterial codegen", node.id );
		}
		if ( emittedLocal && useCount[i] == 0u ) {
			oss << "    (void)" << vn << ";\n";
		}
	}

	oss << "    return out;\n";
	oss << "}\n\n";
	oss << "kernel void evaluateMaterialGraphKernel(\n";
	oss << "    device const CompiledPbrSurfaceInput* inputs [[buffer(0)]],\n";
	oss << "    device CompiledPbrSurfaceOutput* outputs [[buffer(1)]],\n";
	oss << "    constant uint& count [[buffer(2)]],\n";
	oss << "    uint gid [[thread_position_in_grid]]) {\n";
	oss << "    if (gid >= count) {\n";
	oss << "        return;\n";
	oss << "    }\n";
	oss << "    outputs[gid] = evaluateMaterialGraph(inputs[gid]);\n";
	oss << "}\n";

	std::string src = oss.str();
	if ( src.size() > cfg.graph.maxShaderSourceBytes ) {
		return graphErr<CompiledShaderProgram>( DialectGraphError::CodegenLimitExceeded,
												"emitted Metal source exceeds max_shader_source_bytes" );
	}

	CompiledShaderProgram prog{};
	prog.metalSource = std::move( src );
	prog.liveNodeCount = static_cast<uint32_t>( ir.topoNodes.size() );
	prog.prunedNodeCount = static_cast<uint32_t>( ir.prunedNodeIds.size() );
	prog.prunedNodeIds = ir.prunedNodeIds;
	return graphOk<CompiledShaderProgram>( std::move( prog ) );
}

// ----------------------------------------------------------------------------
// Dialect 2: Audio DSP Graph -> Flat Zero-Alloc Execution Bytecode & VM
// ----------------------------------------------------------------------------

struct CompiledAudioProgram {
	std::vector<AudioBytecodeOp> instructions{};
	uint32_t registerCount = 0u;
	uint32_t stateSlotCount = 0u;
	uint8_t outputRegister = 0u;
	uint32_t prunedNodeCount = 0u;
};

[[nodiscard]] inline DialectGraphResult<CompiledAudioProgram>
compileAudioDspDialect( const MultiDomainGraph& graph,
						const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( graph.dialect != GraphDialect::AudioDsp ) {
		return graphErr<CompiledAudioProgram>( DialectGraphError::DialectMismatch,
											   "expected AudioDsp dialect" );
	}
	auto irRes = compileGraphIr( graph, cfg, true );
	if ( !irRes ) {
		return DialectGraphResult<CompiledAudioProgram>::failure( std::move( irRes ).error() );
	}
	const CompiledDagIr& ir = irRes.value();
	const size_t n = ir.topoNodes.size();
	if ( n > kMaxAudioRegisters ) {
		return graphErr<CompiledAudioProgram>( DialectGraphError::BudgetExceeded,
											   "live AudioDsp registers exceed fixed VM capacity" );
	}
	if ( n > cfg.graph.maxBytecodeInstructions ) {
		return graphErr<CompiledAudioProgram>( DialectGraphError::BudgetExceeded,
											   "AudioDsp bytecode exceeds max_bytecode_instructions" );
	}

	std::vector<std::array<uint8_t, 2>> inRegs( n, std::array<uint8_t, 2>{ 0u, 0u } );
	for ( const GraphEdge& e : ir.liveEdges ) {
		const uint32_t si = ir.nodeIdToTopoIndex.at( e.srcNode );
		const uint32_t di = ir.nodeIdToTopoIndex.at( e.dstNode );
		if ( e.dstPort < 2u ) {
			inRegs[di][e.dstPort] = static_cast<uint8_t>( si );
		}
	}

	CompiledAudioProgram prog{};
	prog.instructions.reserve( n );
	prog.registerCount = static_cast<uint32_t>( n );
	prog.prunedNodeCount = static_cast<uint32_t>( ir.prunedNodeIds.size() );
	uint32_t nextStateSlot = 0u;

	for ( size_t i = 0u; i < n; ++i ) {
		const GraphNode& node = ir.topoNodes[i];
		AudioBytecodeOp op{};
		op.dstReg = static_cast<uint8_t>( i );
		op.srcRegA = inRegs[i][0];
		op.srcRegB = inRegs[i][1];

		switch ( node.op ) {
			case GraphOp::AudioOscSine:
				op.opcode = AudioVmOpcode::OscSine;
				op.stateSlot = nextStateSlot++;
				op.paramA = std::clamp( node.fParams[0], 1.0f, 24000.0f );
				op.paramB = ( node.fParams[1] == 0.0f ) ? 1.0f : node.fParams[1];
				break;
			case GraphOp::AudioOscSaw:
				op.opcode = AudioVmOpcode::OscSaw;
				op.stateSlot = nextStateSlot++;
				op.paramA = std::clamp( node.fParams[0], 1.0f, 24000.0f );
				op.paramB = ( node.fParams[1] == 0.0f ) ? 1.0f : node.fParams[1];
				break;
			case GraphOp::AudioWhiteNoise:
				op.opcode = AudioVmOpcode::WhiteNoise;
				op.stateSlot = nextStateSlot++;
				op.paramA = ( node.fParams[0] == 0.0f ) ? 1.0f : node.fParams[0];
				op.flags = ( node.uParams[0] == 0u ) ? 0x12345678u : node.uParams[0];
				break;
			case GraphOp::AudioGain:
				op.opcode = AudioVmOpcode::Gain;
				op.paramA = node.fParams[0];
				break;
			case GraphOp::AudioMix:
				op.opcode = AudioVmOpcode::Mix;
				op.paramA = std::clamp( node.fParams[0], 0.0f, 1.0f );
				break;
			case GraphOp::AudioLowPass:
				op.opcode = AudioVmOpcode::LowPass;
				op.stateSlot = nextStateSlot++;
				op.paramA = std::clamp( node.fParams[0], 20.0f, 22000.0f );
				break;
			case GraphOp::AudioSoftClip:
				op.opcode = AudioVmOpcode::SoftClip;
				op.paramA = std::max( node.fParams[0], 0.05f );
				break;
			case GraphOp::AudioOutputMaster:
				op.opcode = AudioVmOpcode::Output;
				prog.outputRegister = op.srcRegA;
				break;
			default:
				return graphErr<CompiledAudioProgram>( DialectGraphError::DialectMismatch,
													   "unsupported op in AudioDsp bytecode compiler",
													   node.id );
		}
		prog.instructions.push_back( op );
	}
	prog.stateSlotCount = nextStateSlot;
	return graphOk<CompiledAudioProgram>( std::move( prog ) );
}

class AudioDspVm {
	std::array<float, kMaxAudioRegisters> regs_{};
	std::array<float, kMaxAudioRegisters> floatState_{};
	std::array<uint32_t, kMaxAudioRegisters> rngState_{};
	bool initialized_ = false;

public:
	void reset( const CompiledAudioProgram& prog ) noexcept {
		regs_.fill( 0.0f );
		floatState_.fill( 0.0f );
		rngState_.fill( 0u );
		for ( const AudioBytecodeOp& op : prog.instructions ) {
			if ( op.opcode == AudioVmOpcode::WhiteNoise && op.stateSlot < kMaxAudioRegisters ) {
				rngState_[op.stateSlot] = ( op.flags == 0u ) ? 0x12345678u : op.flags;
			}
		}
		initialized_ = true;
	}

	// Executes flat bytecode with strictly zero heap allocations.
	void processBlock( const CompiledAudioProgram& prog, std::span<float> outSamples,
					   uint32_t sampleRateHz ) noexcept {
		if ( outSamples.empty() || prog.instructions.empty() || sampleRateHz == 0u ) {
			return;
		}
		if ( !initialized_ ) {
			reset( prog );
		}
		const float invSr = 1.0f / static_cast<float>( sampleRateHz );

		for ( float& outSample : outSamples ) {
			float masterOut = 0.0f;
			for ( const AudioBytecodeOp& op : prog.instructions ) {
				switch ( op.opcode ) {
					case AudioVmOpcode::Nop:
						break;
					case AudioVmOpcode::OscSine: {
						if ( op.stateSlot >= kMaxAudioRegisters ) {
							regs_[op.dstReg] = 0.0f;
							break;
						}
						float& phase = floatState_[op.stateSlot];
						regs_[op.dstReg] = std::sin( detail::kTwoPiF * phase ) * op.paramB;
						phase += op.paramA * invSr;
						if ( phase >= 1.0f ) {
							phase -= std::floor( phase );
						}
						break;
					}
					case AudioVmOpcode::OscSaw: {
						if ( op.stateSlot >= kMaxAudioRegisters ) {
							regs_[op.dstReg] = 0.0f;
							break;
						}
						float& phase = floatState_[op.stateSlot];
						regs_[op.dstReg] = ( 2.0f * phase - 1.0f ) * op.paramB;
						phase += op.paramA * invSr;
						if ( phase >= 1.0f ) {
							phase -= std::floor( phase );
						}
						break;
					}
					case AudioVmOpcode::WhiteNoise: {
						if ( op.stateSlot >= kMaxAudioRegisters ) {
							regs_[op.dstReg] = 0.0f;
							break;
						}
						const float r = detail::rand01( rngState_[op.stateSlot] ) * 2.0f - 1.0f;
						regs_[op.dstReg] = r * op.paramA;
						break;
					}
					case AudioVmOpcode::Gain:
						regs_[op.dstReg] = regs_[op.srcRegA] * op.paramA;
						break;
					case AudioVmOpcode::Mix:
						regs_[op.dstReg] =
							regs_[op.srcRegA] * ( 1.0f - op.paramA ) + regs_[op.srcRegB] * op.paramA;
						break;
					case AudioVmOpcode::LowPass: {
						if ( op.stateSlot >= kMaxAudioRegisters ) {
							regs_[op.dstReg] = 0.0f;
							break;
						}
						const float alpha = 1.0f - std::exp( -detail::kTwoPiF * op.paramA * invSr );
						float& prev = floatState_[op.stateSlot];
						prev += alpha * ( regs_[op.srcRegA] - prev );
						regs_[op.dstReg] = prev;
						break;
					}
					case AudioVmOpcode::SoftClip:
						regs_[op.dstReg] = std::tanh( regs_[op.srcRegA] * op.paramA );
						break;
					case AudioVmOpcode::Output:
						masterOut = regs_[op.srcRegA];
						break;
				}
			}
			outSample = std::isfinite( masterOut ) ? masterOut : 0.0f;
		}
	}
};

// ----------------------------------------------------------------------------
// Dialect 3: VFX Emitter Graph -> Particle Spawn/Update Descriptor & Preview Sim
// ----------------------------------------------------------------------------

struct CompiledVfxProgram {
	CompiledVfxEmitterDescriptor descriptor{};
	uint32_t liveNodeCount = 0u;
	uint32_t prunedNodeCount = 0u;
};

[[nodiscard]] inline DialectGraphResult<CompiledVfxProgram>
compileVfxDialect( const MultiDomainGraph& graph, const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( graph.dialect != GraphDialect::VfxEmitter ) {
		return graphErr<CompiledVfxProgram>( DialectGraphError::DialectMismatch,
											 "expected VfxEmitter dialect" );
	}
	auto irRes = compileGraphIr( graph, cfg, true );
	if ( !irRes ) {
		return DialectGraphResult<CompiledVfxProgram>::failure( std::move( irRes ).error() );
	}
	const CompiledDagIr& ir = irRes.value();

	CompiledVfxProgram prog{};
	prog.liveNodeCount = static_cast<uint32_t>( ir.topoNodes.size() );
	prog.prunedNodeCount = static_cast<uint32_t>( ir.prunedNodeIds.size() );

	for ( const GraphNode& node : ir.topoNodes ) {
		switch ( node.op ) {
			case GraphOp::VfxSpawnRate: {
				const uint32_t maxBurstBudget = std::min<uint32_t>( cfg.assets.maxVertices, 65536u );
				prog.descriptor.spawnRatePerSec = std::clamp( node.fParams[0], 0.0f, 1000000.0f );
				prog.descriptor.burstCount = std::min<uint32_t>( node.uParams[0], maxBurstBudget );
				prog.descriptor.lifetimeSec = std::max( node.fParams[1], 0.01f );
				prog.descriptor.activeStagesMask |= ( 1u << 0u );
				break;
			}
			case GraphOp::VfxInitVelocityCone: {
				const float dx = node.fParams[0];
				const float dy = node.fParams[1];
				const float dz = node.fParams[2];
				const float len = std::sqrt( dx * dx + dy * dy + dz * dz );
				if ( len > 1.0e-6f ) {
					prog.descriptor.velocityDir = Vec3f{ dx / len, dy / len, dz / len };
				}
				prog.descriptor.speedMinMps = std::max( node.fParams[3], 0.0f );
				prog.descriptor.speedMaxMps = std::max( node.fParams[4], prog.descriptor.speedMinMps );
				prog.descriptor.coneAngleDeg = std::clamp( node.fParams[5], 0.0f, 180.0f );
				prog.descriptor.activeStagesMask |= ( 1u << 1u );
				break;
			}
			case GraphOp::VfxForceGravity:
				prog.descriptor.gravityMps2 = Vec3f{ node.fParams[0], node.fParams[1], node.fParams[2] };
				prog.descriptor.activeStagesMask |= ( 1u << 2u );
				break;
			case GraphOp::VfxDrag:
				prog.descriptor.dragCoeff = std::max( node.fParams[0], 0.0f );
				prog.descriptor.activeStagesMask |= ( 1u << 3u );
				break;
			case GraphOp::VfxTurbulence:
				prog.descriptor.turbulenceFreq = std::max( node.fParams[0], 0.0f );
				prog.descriptor.turbulenceStrength = std::max( node.fParams[1], 0.0f );
				prog.descriptor.activeStagesMask |= ( 1u << 4u );
				break;
			case GraphOp::VfxColorOverLife:
				prog.descriptor.colorStartRgba = Vec4f{
					std::clamp( node.fParams[0], 0.0f, 1.0f ), std::clamp( node.fParams[1], 0.0f, 1.0f ),
					std::clamp( node.fParams[2], 0.0f, 1.0f ), std::clamp( node.fParams[3], 0.0f, 1.0f ) };
				prog.descriptor.colorEndRgba = Vec4f{
					std::clamp( node.fParams[4], 0.0f, 1.0f ), std::clamp( node.fParams[5], 0.0f, 1.0f ),
					std::clamp( node.fParams[6], 0.0f, 1.0f ), std::clamp( node.fParams[7], 0.0f, 1.0f ) };
				prog.descriptor.activeStagesMask |= ( 1u << 5u );
				break;
			case GraphOp::VfxSizeOverLife:
				prog.descriptor.sizeStartM = std::max( node.fParams[0], 0.001f );
				prog.descriptor.sizeEndM = std::max( node.fParams[1], 0.001f );
				prog.descriptor.activeStagesMask |= ( 1u << 6u );
				break;
			case GraphOp::VfxOutputEmitter:
				break;
			default:
				return graphErr<CompiledVfxProgram>( DialectGraphError::DialectMismatch,
													 "unsupported op in VfxEmitter compiler", node.id );
		}
	}
	return graphOk<CompiledVfxProgram>( std::move( prog ) );
}

struct VfxPreviewParticle {
	Vec3f position{};
	Vec3f velocity{};
	Vec4f colorRgba{};
	float sizeM = 0.1f;
	float ageSec = 0.0f;
	float lifetimeSec = 1.0f;
};

inline constexpr uint32_t kDefaultMaxVfxPreviewParticles = 65536u;
inline constexpr uint32_t kMaxVfxPreviewSteps = 65536u;

[[nodiscard]] inline std::vector<VfxPreviewParticle>
simulateVfxPreview( const CompiledVfxEmitterDescriptor& desc, float dtSec, uint32_t steps, uint32_t seed,
					uint32_t maxParticles = kDefaultMaxVfxPreviewParticles ) {
	std::vector<VfxPreviewParticle> particles;
	if ( !std::isfinite( dtSec ) || dtSec <= 0.0f || steps == 0u || maxParticles == 0u ) {
		return particles;
	}
	const uint32_t clampedSteps = std::min<uint32_t>( steps, kMaxVfxPreviewSteps );
	uint32_t rng = ( seed == 0u ) ? 0x517CC1B7u : seed;
	auto spawnOne = [&]() {
		const float spd = desc.speedMinMps + ( desc.speedMaxMps - desc.speedMinMps ) * detail::rand01( rng );
		const float theta = detail::rand01( rng ) * detail::kTwoPiF;
		const float spread = std::sin( desc.coneAngleDeg * detail::kDegToRadF * 0.5f ) * detail::rand01( rng );
		Vec3f dir{ desc.velocityDir.x + std::cos( theta ) * spread, desc.velocityDir.y,
				   desc.velocityDir.z + std::sin( theta ) * spread };
		const float dlen = std::sqrt( dir.x * dir.x + dir.y * dir.y + dir.z * dir.z );
		if ( dlen > 1.0e-6f ) {
			dir.x /= dlen;
			dir.y /= dlen;
			dir.z /= dlen;
		}
		VfxPreviewParticle p{};
		p.velocity = Vec3f{ dir.x * spd, dir.y * spd, dir.z * spd };
		p.colorRgba = desc.colorStartRgba;
		p.sizeM = desc.sizeStartM;
		p.lifetimeSec =
			( std::isfinite( desc.lifetimeSec ) && desc.lifetimeSec > 0.0f ) ? desc.lifetimeSec : 0.01f;
		particles.push_back( p );
	};

	const uint32_t burstLimit = std::min<uint32_t>( desc.burstCount, maxParticles );
	particles.reserve( std::min<uint32_t>( burstLimit, 4096u ) );
	for ( uint32_t b = 0u; b < burstLimit; ++b ) {
		spawnOne();
	}
	const double safeSpawnRate =
		( std::isfinite( desc.spawnRatePerSec ) && desc.spawnRatePerSec > 0.0f )
			? std::min( static_cast<double>( desc.spawnRatePerSec ),
						static_cast<double>( maxParticles ) / std::max( static_cast<double>( dtSec ), 1.0e-4 ) )
			: 0.0;
	double spawnAccum = 0.0;
	const float safeDrag = ( std::isfinite( desc.dragCoeff ) && desc.dragCoeff > 0.0f ) ? desc.dragCoeff : 0.0f;
	const float dragDecay = std::exp( -safeDrag * dtSec );

	for ( uint32_t step = 0u; step < clampedSteps; ++step ) {
		spawnAccum += safeSpawnRate * static_cast<double>( dtSec );
		if ( !std::isfinite( spawnAccum ) ) {
			spawnAccum = 0.0;
		}
		if ( spawnAccum >= 1.0 ) {
			const double whole = std::floor( spawnAccum );
			const uint32_t remainingBudget = ( particles.size() < static_cast<size_t>( maxParticles ) )
												 ? static_cast<uint32_t>( maxParticles - particles.size() )
												 : 0u;
			const uint32_t wanted = ( whole >= static_cast<double>( maxParticles ) )
										? maxParticles
										: static_cast<uint32_t>( whole );
			const uint32_t toSpawn = std::min<uint32_t>( wanted, remainingBudget );
			spawnAccum = ( whole >= 1.0e12 ) ? 0.0 : ( spawnAccum - whole );
			if ( !std::isfinite( spawnAccum ) || spawnAccum < 0.0 ) {
				spawnAccum = 0.0;
			}
			for ( uint32_t s = 0u; s < toSpawn; ++s ) {
				spawnOne();
			}
		}
		for ( VfxPreviewParticle& p : particles ) {
			p.ageSec += dtSec;
			p.velocity.x = ( p.velocity.x + desc.gravityMps2.x * dtSec ) * dragDecay;
			p.velocity.y = ( p.velocity.y + desc.gravityMps2.y * dtSec ) * dragDecay;
			p.velocity.z = ( p.velocity.z + desc.gravityMps2.z * dtSec ) * dragDecay;
			if ( desc.turbulenceStrength > 0.0f && desc.turbulenceFreq > 0.0f ) {
				const float phase = ( p.position.x + p.position.z + p.ageSec ) * desc.turbulenceFreq;
				p.velocity.x += std::sin( phase ) * desc.turbulenceStrength * dtSec;
				p.velocity.z += std::cos( phase ) * desc.turbulenceStrength * dtSec;
			}
			p.position.x += p.velocity.x * dtSec;
			p.position.y += p.velocity.y * dtSec;
			p.position.z += p.velocity.z * dtSec;
			const float u = std::clamp( p.ageSec / std::max( p.lifetimeSec, 1.0e-4f ), 0.0f, 1.0f );
			p.sizeM = desc.sizeStartM + ( desc.sizeEndM - desc.sizeStartM ) * u;
			p.colorRgba.x = desc.colorStartRgba.x + ( desc.colorEndRgba.x - desc.colorStartRgba.x ) * u;
			p.colorRgba.y = desc.colorStartRgba.y + ( desc.colorEndRgba.y - desc.colorStartRgba.y ) * u;
			p.colorRgba.z = desc.colorStartRgba.z + ( desc.colorEndRgba.z - desc.colorStartRgba.z ) * u;
			p.colorRgba.w = desc.colorStartRgba.w + ( desc.colorEndRgba.w - desc.colorStartRgba.w ) * u;
		}
		particles.erase(
			std::remove_if( particles.begin(), particles.end(),
							[]( const VfxPreviewParticle& p ) { return p.ageSec >= p.lifetimeSec; } ),
			particles.end() );
	}
	return particles;
}

// ----------------------------------------------------------------------------
// Dialect 4: Animation Blend Graph -> Flat Evaluation Schedule & Evaluator
// ----------------------------------------------------------------------------

struct CompiledAnimBlendSchedule {
	std::vector<AnimEvalStep> steps{};
	uint32_t poseRegisterCount = 0u;
	uint8_t outputReg = 0u;
	uint32_t prunedNodeCount = 0u;
};

[[nodiscard]] inline DialectGraphResult<CompiledAnimBlendSchedule>
compileAnimationDialect( const MultiDomainGraph& graph,
						 const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( graph.dialect != GraphDialect::AnimationBlend ) {
		return graphErr<CompiledAnimBlendSchedule>( DialectGraphError::DialectMismatch,
													"expected AnimationBlend dialect" );
	}
	auto irRes = compileGraphIr( graph, cfg, true );
	if ( !irRes ) {
		return DialectGraphResult<CompiledAnimBlendSchedule>::failure( std::move( irRes ).error() );
	}
	const CompiledDagIr& ir = irRes.value();
	const size_t n = ir.topoNodes.size();

	std::vector<std::array<uint32_t, 3>> inTopo(
		n, std::array<uint32_t, 3>{ kInvalidIndex, kInvalidIndex, kInvalidIndex } );
	for ( const GraphEdge& e : ir.liveEdges ) {
		const uint32_t si = ir.nodeIdToTopoIndex.at( e.srcNode );
		const uint32_t di = ir.nodeIdToTopoIndex.at( e.dstNode );
		if ( e.dstPort < 3u ) {
			inTopo[di][e.dstPort] = si;
		}
	}

	std::vector<uint8_t> poseRegOfTopo( n, 0u );
	uint32_t nextPoseReg = 0u;
	CompiledAnimBlendSchedule sched{};
	sched.prunedNodeCount = static_cast<uint32_t>( ir.prunedNodeIds.size() );

	auto resolveScalarWeight = [&]( uint32_t scalarTopoIdx, float fallbackWeight, uint8_t& useParamOut,
									uint32_t& paramIdxOut, float& constWeightOut ) {
		useParamOut = 0u;
		paramIdxOut = 0u;
		constWeightOut = std::clamp( fallbackWeight, 0.0f, 1.0f );
		if ( scalarTopoIdx == kInvalidIndex ) {
			return;
		}
		const GraphNode& sn = ir.topoNodes[scalarTopoIdx];
		if ( sn.op == GraphOp::AnimParamScalar ) {
			useParamOut = 1u;
			paramIdxOut = sn.uParams[0];
			constWeightOut = std::clamp( sn.fParams[0], 0.0f, 1.0f );
		} else if ( sn.op == GraphOp::ConstScalar ) {
			constWeightOut = std::clamp( sn.fParams[0], 0.0f, 1.0f );
		}
	};

	for ( size_t i = 0u; i < n; ++i ) {
		const GraphNode& node = ir.topoNodes[i];
		if ( node.op == GraphOp::AnimParamScalar || node.op == GraphOp::ConstScalar ) {
			continue;
		}
		if ( nextPoseReg >= kMaxAnimRegisters && node.op != GraphOp::AnimOutputPose ) {
			return graphErr<CompiledAnimBlendSchedule>(
				DialectGraphError::BudgetExceeded, "animation blend pose register limit exceeded", node.id );
		}

		AnimEvalStep step{};
		switch ( node.op ) {
			case GraphOp::AnimClipSampler:
				poseRegOfTopo[i] = static_cast<uint8_t>( nextPoseReg++ );
				step.opcode = AnimEvalOpcode::SampleClip;
				step.dstReg = poseRegOfTopo[i];
				step.clipOrParamIndex = node.uParams[0];
				step.playbackRate = ( node.fParams[0] == 0.0f ) ? 1.0f : node.fParams[0];
				step.looping = static_cast<uint8_t>( node.uParams[1] != 0u ? 1u : 0u );
				break;
			case GraphOp::AnimBlend1D:
				poseRegOfTopo[i] = static_cast<uint8_t>( nextPoseReg++ );
				step.opcode = AnimEvalOpcode::Blend1D;
				step.dstReg = poseRegOfTopo[i];
				step.srcRegA = poseRegOfTopo[inTopo[i][0]];
				step.srcRegB = poseRegOfTopo[inTopo[i][1]];
				resolveScalarWeight( inTopo[i][2], node.fParams[0], step.useParamWeight, step.clipOrParamIndex,
									 step.constantWeight );
				break;
			case GraphOp::AnimAdditiveBlend:
				poseRegOfTopo[i] = static_cast<uint8_t>( nextPoseReg++ );
				step.opcode = AnimEvalOpcode::AdditiveBlend;
				step.dstReg = poseRegOfTopo[i];
				step.srcRegA = poseRegOfTopo[inTopo[i][0]];
				step.srcRegB = poseRegOfTopo[inTopo[i][1]];
				resolveScalarWeight( inTopo[i][2], node.fParams[0], step.useParamWeight, step.clipOrParamIndex,
									 step.constantWeight );
				break;
			case GraphOp::AnimLayeredMask:
				poseRegOfTopo[i] = static_cast<uint8_t>( nextPoseReg++ );
				step.opcode = AnimEvalOpcode::LayeredMask;
				step.dstReg = poseRegOfTopo[i];
				step.srcRegA = poseRegOfTopo[inTopo[i][0]];
				step.srcRegB = poseRegOfTopo[inTopo[i][1]];
				step.boneMaskBits = ( node.uParams[0] == 0u ) ? 0xFFFFFFFFu : node.uParams[0];
				resolveScalarWeight( inTopo[i][2], node.fParams[0], step.useParamWeight, step.clipOrParamIndex,
									 step.constantWeight );
				break;
			case GraphOp::AnimOutputPose:
				step.opcode = AnimEvalOpcode::OutputPose;
				step.srcRegA = poseRegOfTopo[inTopo[i][0]];
				sched.outputReg = step.srcRegA;
				break;
			default:
				return graphErr<CompiledAnimBlendSchedule>(
					DialectGraphError::DialectMismatch, "unsupported op in AnimationBlend compiler", node.id );
		}
		sched.steps.push_back( step );
	}
	sched.poseRegisterCount = nextPoseReg;
	return graphOk<CompiledAnimBlendSchedule>( std::move( sched ) );
}

inline void evaluateAnimSchedule( const CompiledAnimBlendSchedule& sched, std::span<const float> params,
								  std::span<const AnimPose> clipPoses, AnimPose& outPose ) noexcept {
	std::array<AnimPose, kMaxAnimRegisters> regs{};
	outPose = AnimPose{};

	auto evalWeight = [&]( const AnimEvalStep& st ) noexcept -> float {
		float w = st.constantWeight;
		if ( st.useParamWeight != 0u && st.clipOrParamIndex < params.size() &&
			 std::isfinite( params[st.clipOrParamIndex] ) ) {
			w = params[st.clipOrParamIndex];
		}
		return std::clamp( w, 0.0f, 1.0f );
	};

	for ( const AnimEvalStep& st : sched.steps ) {
		switch ( st.opcode ) {
			case AnimEvalOpcode::SampleClip:
				if ( st.dstReg >= kMaxAnimRegisters ) {
					break;
				}
				if ( st.clipOrParamIndex < clipPoses.size() ) {
					regs[st.dstReg] = clipPoses[st.clipOrParamIndex];
				} else {
					regs[st.dstReg] = AnimPose{};
				}
				break;
			case AnimEvalOpcode::Blend1D: {
				if ( st.dstReg >= kMaxAnimRegisters || st.srcRegA >= kMaxAnimRegisters ||
					 st.srcRegB >= kMaxAnimRegisters ) {
					break;
				}
				const float w = evalWeight( st );
				const AnimPose& a = regs[st.srcRegA];
				const AnimPose& b = regs[st.srcRegB];
				AnimPose& dst = regs[st.dstReg];
				for ( uint32_t ch = 0u; ch < kAnimPoseChannels; ++ch ) {
					dst.channels[ch] = a.channels[ch] + ( b.channels[ch] - a.channels[ch] ) * w;
				}
				dst.rootMotionZ = a.rootMotionZ + ( b.rootMotionZ - a.rootMotionZ ) * w;
				break;
			}
			case AnimEvalOpcode::AdditiveBlend: {
				if ( st.dstReg >= kMaxAnimRegisters || st.srcRegA >= kMaxAnimRegisters ||
					 st.srcRegB >= kMaxAnimRegisters ) {
					break;
				}
				const float w = evalWeight( st );
				const AnimPose& a = regs[st.srcRegA];
				const AnimPose& b = regs[st.srcRegB];
				AnimPose& dst = regs[st.dstReg];
				for ( uint32_t ch = 0u; ch < kAnimPoseChannels; ++ch ) {
					dst.channels[ch] = a.channels[ch] + b.channels[ch] * w;
				}
				dst.rootMotionZ = a.rootMotionZ + b.rootMotionZ * w;
				break;
			}
			case AnimEvalOpcode::LayeredMask: {
				if ( st.dstReg >= kMaxAnimRegisters || st.srcRegA >= kMaxAnimRegisters ||
					 st.srcRegB >= kMaxAnimRegisters ) {
					break;
				}
				const float w = evalWeight( st );
				const AnimPose& a = regs[st.srcRegA];
				const AnimPose& b = regs[st.srcRegB];
				AnimPose& dst = regs[st.dstReg];
				for ( uint32_t ch = 0u; ch < kAnimPoseChannels; ++ch ) {
					const bool masked = ( ( st.boneMaskBits >> ch ) & 1u ) != 0u;
					dst.channels[ch] =
						masked ? ( a.channels[ch] + ( b.channels[ch] - a.channels[ch] ) * w ) : a.channels[ch];
				}
				dst.rootMotionZ = a.rootMotionZ;
				break;
			}
			case AnimEvalOpcode::OutputPose:
				if ( st.srcRegA >= kMaxAnimRegisters ) {
					break;
				}
				outPose = regs[st.srcRegA];
				break;
		}
	}
}

// ----------------------------------------------------------------------------
// Dialect 5: Quest / Narrative Graph -> Reachability & Dead-End Trap Validator
// ----------------------------------------------------------------------------

struct CompiledQuestValidation {
	std::vector<uint32_t> startNodeIds{};
	std::vector<uint32_t> endingNodeIds{};
	std::vector<uint32_t> reachableNodeIds{};
	std::vector<uint32_t> unreachableNodeIds{};
	std::vector<uint32_t> reachableEndingIds{};
	std::vector<uint32_t> deadEndTrapNodeIds{};
	bool valid = false;
};

[[nodiscard]] inline DialectGraphResult<CompiledQuestValidation>
compileQuestDialect( const MultiDomainGraph& graph, const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( graph.dialect != GraphDialect::QuestNarrative ) {
		return graphErr<CompiledQuestValidation>( DialectGraphError::DialectMismatch,
												  "expected QuestNarrative dialect" );
	}
	// Run full DAG validation without pruning so unreachable nodes & dead-end traps remain visible.
	auto irRes = compileGraphIr( graph, cfg, false );
	if ( !irRes ) {
		return DialectGraphResult<CompiledQuestValidation>::failure( std::move( irRes ).error() );
	}
	const CompiledDagIr& ir = irRes.value();
	const size_t n = ir.topoNodes.size();

	std::vector<std::vector<size_t>> adj( n );
	std::vector<std::vector<size_t>> revAdj( n );
	for ( const GraphEdge& e : ir.liveEdges ) {
		const size_t si = ir.nodeIdToTopoIndex.at( e.srcNode );
		const size_t di = ir.nodeIdToTopoIndex.at( e.dstNode );
		adj[si].push_back( di );
		revAdj[di].push_back( si );
	}

	CompiledQuestValidation report{};
	std::vector<size_t> startIndices;
	std::vector<size_t> endingIndices;
	for ( size_t i = 0u; i < n; ++i ) {
		if ( ir.topoNodes[i].op == GraphOp::QuestStart ) {
			startIndices.push_back( i );
			report.startNodeIds.push_back( ir.topoNodes[i].id );
		} else if ( ir.topoNodes[i].op == GraphOp::QuestEnding ) {
			endingIndices.push_back( i );
			report.endingNodeIds.push_back( ir.topoNodes[i].id );
		}
	}

	if ( startIndices.empty() ) {
		return graphErr<CompiledQuestValidation>( DialectGraphError::QuestMissingStart,
												  "quest graph has no QuestStart node" );
	}
	if ( endingIndices.empty() ) {
		return graphErr<CompiledQuestValidation>( DialectGraphError::QuestMissingEnding,
												  "quest graph has no QuestEnding node" );
	}

	// Forward BFS from all QuestStart nodes.
	std::vector<uint8_t> reachableFromStart( n, 0u );
	std::queue<size_t> q;
	for ( const size_t si : startIndices ) {
		reachableFromStart[si] = 1u;
		q.push( si );
	}
	while ( !q.empty() ) {
		const size_t u = q.front();
		q.pop();
		for ( const size_t v : adj[u] ) {
			if ( !reachableFromStart[v] ) {
				reachableFromStart[v] = 1u;
				q.push( v );
			}
		}
	}

	// Backward BFS from all QuestEnding nodes.
	std::vector<uint8_t> canReachEnding( n, 0u );
	for ( const size_t ei : endingIndices ) {
		canReachEnding[ei] = 1u;
		q.push( ei );
	}
	while ( !q.empty() ) {
		const size_t u = q.front();
		q.pop();
		for ( const size_t prev : revAdj[u] ) {
			if ( !canReachEnding[prev] ) {
				canReachEnding[prev] = 1u;
				q.push( prev );
			}
		}
	}

	for ( size_t i = 0u; i < n; ++i ) {
		const uint32_t nid = ir.topoNodes[i].id;
		if ( reachableFromStart[i] ) {
			report.reachableNodeIds.push_back( nid );
			if ( ir.topoNodes[i].op == GraphOp::QuestEnding ) {
				report.reachableEndingIds.push_back( nid );
			}
			if ( !canReachEnding[i] ) {
				report.deadEndTrapNodeIds.push_back( nid );
			}
		} else {
			report.unreachableNodeIds.push_back( nid );
		}
	}

	std::sort( report.reachableNodeIds.begin(), report.reachableNodeIds.end() );
	std::sort( report.unreachableNodeIds.begin(), report.unreachableNodeIds.end() );
	std::sort( report.reachableEndingIds.begin(), report.reachableEndingIds.end() );
	std::sort( report.deadEndTrapNodeIds.begin(), report.deadEndTrapNodeIds.end() );

	if ( report.reachableEndingIds.empty() ) {
		return graphErr<CompiledQuestValidation>( DialectGraphError::QuestUnreachableEnding,
												  "no QuestEnding is reachable from QuestStart",
												  report.endingNodeIds[0] );
	}
	if ( !report.deadEndTrapNodeIds.empty() ) {
		return graphErr<CompiledQuestValidation>(
			DialectGraphError::QuestDeadEndTrap,
			"reachable quest node cannot reach any QuestEnding (dead-end trap)", report.deadEndTrapNodeIds[0] );
	}

	report.valid = true;
	return graphOk<CompiledQuestValidation>( std::move( report ) );
}

// ----------------------------------------------------------------------------
// Dialect 6: PCG Biome / Scatter Graph -> Spatial Density & Exclusion Pipeline
// ----------------------------------------------------------------------------

struct CompiledPcgPipeline {
	std::vector<PcgFieldStep> fieldSteps{};
	uint8_t densityOutputReg = 0u;
	uint32_t assetId = 0u;
	float targetDensityPer100m2 = 4.0f;
	float minSpacingM = 2.0f;
	uint32_t scatterSeed = 1u;
	float defaultCellSizeM = 4.0f;
	uint32_t prunedNodeCount = 0u;
};

[[nodiscard]] inline DialectGraphResult<CompiledPcgPipeline>
compilePcgDialect( const MultiDomainGraph& graph, const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( graph.dialect != GraphDialect::PcgBiomeScatter ) {
		return graphErr<CompiledPcgPipeline>( DialectGraphError::DialectMismatch,
											  "expected PcgBiomeScatter dialect" );
	}
	auto irRes = compileGraphIr( graph, cfg, true );
	if ( !irRes ) {
		return DialectGraphResult<CompiledPcgPipeline>::failure( std::move( irRes ).error() );
	}
	const CompiledDagIr& ir = irRes.value();
	const size_t n = ir.topoNodes.size();
	if ( n > kMaxAudioRegisters ) {
		return graphErr<CompiledPcgPipeline>( DialectGraphError::BudgetExceeded,
											  "PCG field register limit exceeded" );
	}

	std::vector<std::array<uint8_t, 2>> inRegs( n, std::array<uint8_t, 2>{ 0u, 0u } );
	for ( const GraphEdge& e : ir.liveEdges ) {
		const uint32_t si = ir.nodeIdToTopoIndex.at( e.srcNode );
		const uint32_t di = ir.nodeIdToTopoIndex.at( e.dstNode );
		if ( e.dstPort < 2u ) {
			inRegs[di][e.dstPort] = static_cast<uint8_t>( si );
		}
	}

	CompiledPcgPipeline pipe{};
	pipe.defaultCellSizeM = cfg.graph.pcgDefaultCellSizeM;
	pipe.prunedNodeCount = static_cast<uint32_t>( ir.prunedNodeIds.size() );

	for ( size_t i = 0u; i < n; ++i ) {
		const GraphNode& node = ir.topoNodes[i];
		PcgFieldStep st{};
		st.dstReg = static_cast<uint8_t>( i );
		st.srcRegA = inRegs[i][0];
		st.srcRegB = inRegs[i][1];

		switch ( node.op ) {
			case GraphOp::PcgHeightRange:
				st.opcode = PcgFieldOpcode::HeightRange;
				st.p0 = node.fParams[0];
				st.p1 = node.fParams[1];
				st.p2 = std::max( node.fParams[2], 0.01f );
				pipe.fieldSteps.push_back( st );
				break;
			case GraphOp::PcgSlopeMask:
				st.opcode = PcgFieldOpcode::SlopeMask;
				st.p0 = std::clamp( node.fParams[0], 0.0f, 90.0f );
				pipe.fieldSteps.push_back( st );
				break;
			case GraphOp::PcgBiomeNoise:
				st.opcode = PcgFieldOpcode::BiomeNoise;
				st.p0 = std::max( node.fParams[0], 1.0e-4f );
				st.p1 = std::clamp( node.fParams[1], 0.0f, 1.0f );
				st.seed = node.uParams[0];
				pipe.fieldSteps.push_back( st );
				break;
			case GraphOp::PcgExclusionRadius:
				st.opcode = PcgFieldOpcode::ExclusionRadius;
				st.p0 = node.fParams[0];
				st.p1 = node.fParams[1];
				st.p2 = std::max( node.fParams[2], 0.0f );
				pipe.fieldSteps.push_back( st );
				break;
			case GraphOp::PcgFieldMultiply:
				st.opcode = PcgFieldOpcode::Multiply;
				pipe.fieldSteps.push_back( st );
				break;
			case GraphOp::PcgFieldSubtract:
				st.opcode = PcgFieldOpcode::Subtract;
				pipe.fieldSteps.push_back( st );
				break;
			case GraphOp::PcgOutputScatter:
				pipe.densityOutputReg = st.srcRegA;
				pipe.assetId = node.uParams[0];
				pipe.targetDensityPer100m2 =
					( node.fParams[0] > 0.0f ) ? std::max( node.fParams[0], 0.01f ) : 0.0f;
				pipe.minSpacingM = std::max( node.fParams[1], 0.1f );
				if ( node.fParams[2] > 0.0f ) {
					pipe.defaultCellSizeM = std::max( node.fParams[2], 0.05f );
				}
				pipe.scatterSeed = ( node.uParams[1] == 0u ) ? 1337u : node.uParams[1];
				break;
			default:
				return graphErr<CompiledPcgPipeline>( DialectGraphError::DialectMismatch,
													  "unsupported op in PcgBiomeScatter compiler", node.id );
		}
	}
	return graphOk<CompiledPcgPipeline>( std::move( pipe ) );
}

[[nodiscard]] inline float evaluatePcgDensity( const CompiledPcgPipeline& pipe, float x, float z, float heightM,
											   float slopeDeg ) noexcept {
	std::array<float, kMaxAudioRegisters> regs{};
	for ( const PcgFieldStep& st : pipe.fieldSteps ) {
		float val = 0.0f;
		switch ( st.opcode ) {
			case PcgFieldOpcode::HeightRange: {
				if ( heightM < st.p0 - st.p2 || heightM > st.p1 + st.p2 ) {
					val = 0.0f;
				} else if ( heightM >= st.p0 && heightM <= st.p1 ) {
					val = 1.0f;
				} else if ( heightM < st.p0 ) {
					val = std::clamp( ( heightM - ( st.p0 - st.p2 ) ) / st.p2, 0.0f, 1.0f );
				} else {
					val = std::clamp( ( ( st.p1 + st.p2 ) - heightM ) / st.p2, 0.0f, 1.0f );
				}
				break;
			}
			case PcgFieldOpcode::SlopeMask:
				val = ( slopeDeg <= st.p0 ) ? 1.0f : 0.0f;
				break;
			case PcgFieldOpcode::BiomeNoise: {
				const float nVal = detail::valueNoise2D( x * st.p0, z * st.p0, st.seed );
				val = ( nVal >= st.p1 )
						  ? std::clamp( ( nVal - st.p1 ) / std::max( 1.0f - st.p1, 1.0e-4f ), 0.0f, 1.0f )
						  : 0.0f;
				break;
			}
			case PcgFieldOpcode::ExclusionRadius: {
				const float dx = x - st.p0;
				const float dz = z - st.p1;
				val = ( dx * dx + dz * dz < st.p2 * st.p2 ) ? 1.0f : 0.0f;
				break;
			}
			case PcgFieldOpcode::Multiply:
				val = std::clamp( regs[st.srcRegA] * regs[st.srcRegB], 0.0f, 1.0f );
				break;
			case PcgFieldOpcode::Subtract:
				val = std::clamp( regs[st.srcRegA] - regs[st.srcRegB], 0.0f, 1.0f );
				break;
		}
		regs[st.dstReg] = std::isfinite( val ) ? val : 0.0f;
	}
	return regs[pipe.densityOutputReg];
}

template <class HeightFn, class SlopeFn>
[[nodiscard]] inline std::vector<PcgScatterInstance>
executePcgScatter( const CompiledPcgPipeline& pipe, Vec2f boundsMinXZ, Vec2f boundsMaxXZ, HeightFn&& heightFn,
				   SlopeFn&& slopeFn, float cellSizeOverrideM = 0.0f ) {
	std::vector<PcgScatterInstance> placed;
	if ( !detail::isFiniteVec2( boundsMinXZ ) || !detail::isFiniteVec2( boundsMaxXZ ) ||
		 boundsMaxXZ.x <= boundsMinXZ.x || boundsMaxXZ.y <= boundsMinXZ.y ) {
		return placed;
	}
	const float safeMinSpacing =
		( std::isfinite( pipe.minSpacingM ) && pipe.minSpacingM > 0.0f ) ? pipe.minSpacingM : 0.1f;
	const float fallbackCellM = ( std::isfinite( pipe.defaultCellSizeM ) && pipe.defaultCellSizeM > 0.0f )
									? pipe.defaultCellSizeM
									: 4.0f;
	float cellStep = 0.0f;
	if ( std::isfinite( cellSizeOverrideM ) && cellSizeOverrideM > 0.0f ) {
		cellStep = std::max( safeMinSpacing, cellSizeOverrideM );
	} else {
		const float densityCell =
			( std::isfinite( pipe.targetDensityPer100m2 ) && pipe.targetDensityPer100m2 > 0.0f )
				? std::sqrt( 100.0f / std::max( pipe.targetDensityPer100m2, 0.01f ) )
				: 0.0f;
		cellStep = std::max( { safeMinSpacing, fallbackCellM, densityCell } );
	}
	cellStep = std::max( cellStep, 0.05f );

	const float minSpSq = safeMinSpacing * safeMinSpacing;
	const double spanX = static_cast<double>( boundsMaxXZ.x ) - static_cast<double>( boundsMinXZ.x );
	const double spanZ = static_cast<double>( boundsMaxXZ.y ) - static_cast<double>( boundsMinXZ.y );
	if ( !std::isfinite( spanX ) || !std::isfinite( spanZ ) ) {
		return placed;
	}
	constexpr int32_t kMaxPcgGridCellsPerAxis = 4096;
	const int32_t nx = std::clamp( detail::safeCeilToInt32( spanX / static_cast<double>( cellStep ) ), 1,
								   kMaxPcgGridCellsPerAxis );
	const int32_t nz = std::clamp( detail::safeCeilToInt32( spanZ / static_cast<double>( cellStep ) ), 1,
								   kMaxPcgGridCellsPerAxis );

	for ( int32_t iz = 0; iz < nz; ++iz ) {
		for ( int32_t ix = 0; ix < nx; ++ix ) {
			uint32_t cellSeed = pipe.scatterSeed ^ ( static_cast<uint32_t>( ix ) * 73856093u ) ^
								( static_cast<uint32_t>( iz ) * 19349663u );
			const float jx = detail::rand01( cellSeed );
			const float jz = detail::rand01( cellSeed );
			const float wx = boundsMinXZ.x + ( static_cast<float>( ix ) + jx ) * cellStep;
			const float wz = boundsMinXZ.y + ( static_cast<float>( iz ) + jz ) * cellStep;
			if ( wx < boundsMinXZ.x || wx > boundsMaxXZ.x || wz < boundsMinXZ.y || wz > boundsMaxXZ.y ) {
				continue;
			}
			const float h = static_cast<float>( heightFn( wx, wz ) );
			const float sl = static_cast<float>( slopeFn( wx, wz ) );
			if ( !std::isfinite( h ) || !std::isfinite( sl ) ) {
				continue;
			}
			const float density = evaluatePcgDensity( pipe, wx, wz, h, sl );
			if ( density <= 1.0e-4f ) {
				continue;
			}
			const float acceptRoll = detail::rand01( cellSeed );
			if ( acceptRoll > density ) {
				continue;
			}
			bool tooClose = false;
			for ( const PcgScatterInstance& prev : placed ) {
				const float dx = prev.positionM.x - wx;
				const float dz = prev.positionM.z - wz;
				if ( dx * dx + dz * dz < minSpSq ) {
					tooClose = true;
					break;
				}
			}
			if ( tooClose ) {
				continue;
			}
			PcgScatterInstance inst{};
			inst.positionM = Vec3f{ wx, h, wz };
			inst.yawRad = detail::rand01( cellSeed ) * detail::kTwoPiF;
			inst.scale = 0.85f + 0.30f * detail::rand01( cellSeed );
			inst.densityScore = density;
			inst.assetId = pipe.assetId;
			placed.push_back( inst );
		}
	}
	return placed;
}

// ============================================================================
// 2. Zero-Dependency OpenUSD (.usda), glTF 2.0 (.gltf/.glb) & Sparse VDB I/O
// ============================================================================

struct AssetIoDiagnostic {
	AssetIoError code = AssetIoError::None;
	size_t byteOrLineOffset = 0u;
	std::string detail{};
};

template <class T> using AssetIoResult = engine::fx::Result<T, AssetIoDiagnostic>;

template <class T> [[nodiscard]] inline AssetIoResult<T> assetOk( T value ) {
	return AssetIoResult<T>::success( std::move( value ) );
}

template <class T>
[[nodiscard]] inline AssetIoResult<T> assetErr( AssetIoError code, std::string detail, size_t offset = 0u ) {
	return AssetIoResult<T>::failure( AssetIoDiagnostic{ code, offset, std::move( detail ) } );
}

// ----------------------------------------------------------------------------
// 2A. OpenUSD ASCII (.usda) Scene Hierarchy Parser & Exporter
// ----------------------------------------------------------------------------

struct UsdTransform {
	Vec3d translate{ 0.0, 0.0, 0.0 };
	Vec3d scale{ 1.0, 1.0, 1.0 };
	Quatf orient{ 1.0f, 0.0f, 0.0f, 0.0f };
	bool hasTranslate = false;
	bool hasScale = false;
	bool hasOrient = false;
};

struct UsdMaterialData {
	Vec3f diffuseColor{ 0.8f, 0.8f, 0.8f };
	float metallic = 0.0f;
	float roughness = 0.5f;
};

struct UsdMeshData {
	std::vector<Vec3f> points{};
	std::vector<Vec3f> normals{};
	std::vector<Vec2f> uvs{};
	std::vector<int32_t> faceVertexCounts{};
	std::vector<int32_t> faceVertexIndices{};
	std::string materialBindingPath{};
};

struct UsdPrim {
	std::string name{};
	std::string path{};
	std::string typeName = "Xform";
	int32_t parentIndex = -1;
	std::vector<uint32_t> children{};
	UsdTransform transform{};
	UsdMeshData mesh{};
	UsdMaterialData material{};
};

struct UsdScene {
	std::string upAxis = "Y";
	double metersPerUnit = 1.0;
	std::string defaultPrim{};
	std::vector<UsdPrim> prims{};

	uint32_t addPrim( std::string name, std::string typeName, int32_t parentIdx = -1 ) {
		const uint32_t idx = static_cast<uint32_t>( prims.size() );
		UsdPrim p{};
		p.name = std::move( name );
		p.typeName = std::move( typeName );
		p.parentIndex = parentIdx;
		if ( parentIdx >= 0 && static_cast<size_t>( parentIdx ) < prims.size() ) {
			p.path = prims[static_cast<size_t>( parentIdx )].path + "/" + p.name;
			prims[static_cast<size_t>( parentIdx )].children.push_back( idx );
		} else {
			p.path = "/" + p.name;
		}
		prims.push_back( std::move( p ) );
		return idx;
	}

	[[nodiscard]] const UsdPrim* findByPath( std::string_view path ) const noexcept {
		for ( const UsdPrim& p : prims ) {
			if ( p.path == path ) {
				return &p;
			}
		}
		return nullptr;
	}
};

namespace detail {

inline constexpr uint32_t kMaxUsdaNestingDepth = 128u;

inline void writeUsdaPrimRecursive( const UsdScene& scene, uint32_t primIdx, uint32_t indent,
									std::ostringstream& oss ) {
	if ( indent > kMaxUsdaNestingDepth ) {
		return;
	}
	const UsdPrim& p = scene.prims[primIdx];
	const std::string pad( indent * 4u, ' ' );
	const std::string innerPad( ( indent + 1u ) * 4u, ' ' );

	oss << pad << "def " << p.typeName << " \"" << p.name << "\"\n";
	oss << pad << "{\n";

	std::vector<std::string> xformOrder;
	if ( p.transform.hasTranslate ) {
		oss << innerPad << "double3 xformOp:translate = (" << formatJsonNumber( p.transform.translate.x )
			<< ", " << formatJsonNumber( p.transform.translate.y ) << ", "
			<< formatJsonNumber( p.transform.translate.z ) << ")\n";
		xformOrder.push_back( "xformOp:translate" );
	}
	if ( p.transform.hasOrient ) {
		oss << innerPad << "quatf xformOp:orient = (" << formatJsonNumber( p.transform.orient.w ) << ", "
			<< formatJsonNumber( p.transform.orient.x ) << ", " << formatJsonNumber( p.transform.orient.y )
			<< ", " << formatJsonNumber( p.transform.orient.z ) << ")\n";
		xformOrder.push_back( "xformOp:orient" );
	}
	if ( p.transform.hasScale ) {
		oss << innerPad << "double3 xformOp:scale = (" << formatJsonNumber( p.transform.scale.x ) << ", "
			<< formatJsonNumber( p.transform.scale.y ) << ", " << formatJsonNumber( p.transform.scale.z )
			<< ")\n";
		xformOrder.push_back( "xformOp:scale" );
	}
	if ( !xformOrder.empty() ) {
		oss << innerPad << "uniform token[] xformOpOrder = [";
		for ( size_t i = 0u; i < xformOrder.size(); ++i ) {
			if ( i > 0u ) {
				oss << ", ";
			}
			oss << "\"" << xformOrder[i] << "\"";
		}
		oss << "]\n";
	}

	if ( p.typeName == "Mesh" ) {
		if ( !p.mesh.faceVertexCounts.empty() ) {
			oss << innerPad << "int[] faceVertexCounts = [";
			for ( size_t i = 0u; i < p.mesh.faceVertexCounts.size(); ++i ) {
				if ( i > 0u ) {
					oss << ", ";
				}
				oss << p.mesh.faceVertexCounts[i];
			}
			oss << "]\n";
		}
		if ( !p.mesh.faceVertexIndices.empty() ) {
			oss << innerPad << "int[] faceVertexIndices = [";
			for ( size_t i = 0u; i < p.mesh.faceVertexIndices.size(); ++i ) {
				if ( i > 0u ) {
					oss << ", ";
				}
				oss << p.mesh.faceVertexIndices[i];
			}
			oss << "]\n";
		}
		if ( !p.mesh.points.empty() ) {
			oss << innerPad << "point3f[] points = [";
			for ( size_t i = 0u; i < p.mesh.points.size(); ++i ) {
				if ( i > 0u ) {
					oss << ", ";
				}
				oss << "(" << formatJsonNumber( p.mesh.points[i].x ) << ", "
					<< formatJsonNumber( p.mesh.points[i].y ) << ", " << formatJsonNumber( p.mesh.points[i].z )
					<< ")";
			}
			oss << "]\n";
		}
		if ( !p.mesh.normals.empty() ) {
			oss << innerPad << "normal3f[] normals = [";
			for ( size_t i = 0u; i < p.mesh.normals.size(); ++i ) {
				if ( i > 0u ) {
					oss << ", ";
				}
				oss << "(" << formatJsonNumber( p.mesh.normals[i].x ) << ", "
					<< formatJsonNumber( p.mesh.normals[i].y ) << ", "
					<< formatJsonNumber( p.mesh.normals[i].z ) << ")";
			}
			oss << "]\n";
		}
		if ( !p.mesh.uvs.empty() ) {
			oss << innerPad << "texCoord2f[] primvars:st = [";
			for ( size_t i = 0u; i < p.mesh.uvs.size(); ++i ) {
				if ( i > 0u ) {
					oss << ", ";
				}
				oss << "(" << formatJsonNumber( p.mesh.uvs[i].x ) << ", " << formatJsonNumber( p.mesh.uvs[i].y )
					<< ")";
			}
			oss << "]\n";
		}
		if ( !p.mesh.materialBindingPath.empty() ) {
			oss << innerPad << "rel material:binding = <" << p.mesh.materialBindingPath << ">\n";
		}
	} else if ( p.typeName == "Material" ) {
		oss << innerPad << "color3f inputs:diffuseColor = (" << formatJsonNumber( p.material.diffuseColor.x )
			<< ", " << formatJsonNumber( p.material.diffuseColor.y ) << ", "
			<< formatJsonNumber( p.material.diffuseColor.z ) << ")\n";
		oss << innerPad << "float inputs:metallic = " << formatJsonNumber( p.material.metallic ) << "\n";
		oss << innerPad << "float inputs:roughness = " << formatJsonNumber( p.material.roughness ) << "\n";
	}

	for ( const uint32_t childIdx : p.children ) {
		writeUsdaPrimRecursive( scene, childIdx, indent + 1u, oss );
	}
	oss << pad << "}\n";
}

class UsdaCursor {
	std::string_view src_;
	size_t pos_ = 0u;

public:
	explicit UsdaCursor( std::string_view s ) noexcept : src_( s ) {}

	[[nodiscard]] size_t pos() const noexcept { return pos_; }
	[[nodiscard]] bool eof() const noexcept { return pos_ >= src_.size(); }

	void skipWhitespaceAndComments() noexcept {
		while ( pos_ < src_.size() ) {
			const char c = src_[pos_];
			if ( c == ' ' || c == '\t' || c == '\r' || c == '\n' ) {
				++pos_;
			} else if ( c == '#' ) {
				while ( pos_ < src_.size() && src_[pos_] != '\n' ) {
					++pos_;
				}
			} else {
				break;
			}
		}
	}

	[[nodiscard]] bool consumeChar( char expected ) noexcept {
		skipWhitespaceAndComments();
		if ( pos_ < src_.size() && src_[pos_] == expected ) {
			++pos_;
			return true;
		}
		return false;
	}

	[[nodiscard]] char peekChar() noexcept {
		skipWhitespaceAndComments();
		return ( pos_ < src_.size() ) ? src_[pos_] : '\0';
	}

	[[nodiscard]] bool readIdentifier( std::string& out ) {
		skipWhitespaceAndComments();
		out.clear();
		while ( pos_ < src_.size() ) {
			const unsigned char c = static_cast<unsigned char>( src_[pos_] );
			if ( std::isalnum( c ) || c == '_' || c == ':' || c == '.' || c == '[' || c == ']' ) {
				out.push_back( static_cast<char>( c ) );
				++pos_;
			} else {
				break;
			}
		}
		return !out.empty();
	}

	[[nodiscard]] bool readQuotedString( std::string& out ) {
		skipWhitespaceAndComments();
		out.clear();
		if ( pos_ >= src_.size() || src_[pos_] != '"' ) {
			return false;
		}
		++pos_;
		while ( pos_ < src_.size() && src_[pos_] != '"' ) {
			if ( src_[pos_] == '\\' && ( pos_ + 1u ) < src_.size() ) {
				++pos_;
			}
			out.push_back( src_[pos_++] );
		}
		if ( pos_ >= src_.size() || src_[pos_] != '"' ) {
			return false;
		}
		++pos_;
		return true;
	}

	[[nodiscard]] bool readAnglePath( std::string& out ) {
		skipWhitespaceAndComments();
		out.clear();
		if ( pos_ >= src_.size() || src_[pos_] != '<' ) {
			return false;
		}
		++pos_;
		while ( pos_ < src_.size() && src_[pos_] != '>' ) {
			out.push_back( src_[pos_++] );
		}
		if ( pos_ >= src_.size() || src_[pos_] != '>' ) {
			return false;
		}
		++pos_;
		return !out.empty();
	}

	[[nodiscard]] bool readDouble( double& out ) {
		skipWhitespaceAndComments();
		if ( pos_ >= src_.size() ) {
			return false;
		}
		std::string numStr;
		size_t scan = pos_;
		while ( scan < src_.size() ) {
			const unsigned char c = static_cast<unsigned char>( src_[scan] );
			if ( std::isdigit( c ) || c == '+' || c == '-' || c == '.' || c == 'e' || c == 'E' ) {
				numStr.push_back( static_cast<char>( c ) );
				++scan;
			} else {
				break;
			}
		}
		if ( numStr.empty() ) {
			return false;
		}
		char* endPtr = nullptr;
		const double parsed = std::strtod( numStr.c_str(), &endPtr );
		if ( endPtr == numStr.c_str() || static_cast<size_t>( endPtr - numStr.c_str() ) != numStr.size() ||
			 !std::isfinite( parsed ) ) {
			return false;
		}
		pos_ = scan;
		out = parsed;
		return true;
	}

	[[nodiscard]] bool readInt32( int32_t& out ) {
		double d = 0.0;
		if ( !readDouble( d ) ) {
			return false;
		}
		const double rounded = std::round( d );
		if ( std::fabs( d - rounded ) > 1.0e-9 ||
			 rounded < static_cast<double>( std::numeric_limits<int32_t>::min() ) ||
			 rounded > static_cast<double>( std::numeric_limits<int32_t>::max() ) ) {
			return false;
		}
		out = static_cast<int32_t>( rounded );
		return true;
	}

	[[nodiscard]] bool readTuple2f( Vec2f& out ) {
		double x = 0.0;
		double y = 0.0;
		if ( !consumeChar( '(' ) || !readDouble( x ) || !consumeChar( ',' ) || !readDouble( y ) ||
			 !consumeChar( ')' ) ) {
			return false;
		}
		out = Vec2f{ static_cast<float>( x ), static_cast<float>( y ) };
		return isFiniteVec2( out );
	}

	[[nodiscard]] bool readTuple3d( Vec3d& out ) {
		double x = 0.0;
		double y = 0.0;
		double z = 0.0;
		if ( !consumeChar( '(' ) || !readDouble( x ) || !consumeChar( ',' ) || !readDouble( y ) ||
			 !consumeChar( ',' ) || !readDouble( z ) || !consumeChar( ')' ) ) {
			return false;
		}
		out = Vec3d{ x, y, z };
		return isFiniteVec3d( out );
	}

	[[nodiscard]] bool readTuple4f( Quatf& out ) {
		double w = 0.0;
		double x = 0.0;
		double y = 0.0;
		double z = 0.0;
		if ( !consumeChar( '(' ) || !readDouble( w ) || !consumeChar( ',' ) || !readDouble( x ) ||
			 !consumeChar( ',' ) || !readDouble( y ) || !consumeChar( ',' ) || !readDouble( z ) ||
			 !consumeChar( ')' ) ) {
			return false;
		}
		out = Quatf{ static_cast<float>( w ), static_cast<float>( x ), static_cast<float>( y ),
					 static_cast<float>( z ) };
		return isFiniteQuat( out );
	}

	bool skipBracketedValue() {
		skipWhitespaceAndComments();
		if ( eof() ) {
			return false;
		}
		const char open = src_[pos_];
		char close = '\0';
		if ( open == '[' ) {
			close = ']';
		} else if ( open == '(' ) {
			close = ')';
		} else if ( open == '{' ) {
			close = '}';
		} else {
			while ( pos_ < src_.size() && src_[pos_] != '\n' ) {
				++pos_;
			}
			return true;
		}
		++pos_;
		int depth = 1;
		while ( pos_ < src_.size() && depth > 0 ) {
			if ( src_[pos_] == '"' ) {
				++pos_;
				while ( pos_ < src_.size() && src_[pos_] != '"' ) {
					if ( src_[pos_] == '\\' && pos_ + 1u < src_.size() ) {
						++pos_;
					}
					++pos_;
				}
				if ( pos_ < src_.size() ) {
					++pos_;
				}
				continue;
			}
			if ( src_[pos_] == open ) {
				++depth;
			} else if ( src_[pos_] == close ) {
				--depth;
			}
			++pos_;
		}
		return depth == 0;
	}
};

inline AssetIoResult<bool>
parseUsdaPrimBody( UsdaCursor& cur, UsdScene& scene, uint32_t primIdx,
				   const MultiDomainGraphsOpenAssetsAndTelemetryConfig::AssetsConfig& cfg,
				   uint32_t depth = 0u ) {
	if ( depth > kMaxUsdaNestingDepth ) {
		return assetErr<bool>( AssetIoError::BudgetExceeded, "USD prim nesting depth exceeds maximum limit",
							   cur.pos() );
	}
	if ( !cur.consumeChar( '{' ) ) {
		return assetErr<bool>( AssetIoError::MalformedSyntax, "expected '{' to open USD prim block",
							   cur.pos() );
	}

	while ( !cur.eof() ) {
		const char next = cur.peekChar();
		if ( next == '}' ) {
			(void)cur.consumeChar( '}' );
			return assetOk<bool>( true );
		}
		std::string kw;
		if ( !cur.readIdentifier( kw ) ) {
			return assetErr<bool>( AssetIoError::MalformedSyntax, "unexpected token inside USD prim block",
								   cur.pos() );
		}

		if ( kw == "def" ) {
			if ( scene.prims.size() >= cfg.maxSceneNodes ) {
				return assetErr<bool>( AssetIoError::BudgetExceeded, "USD prim count exceeds max_scene_nodes",
									   cur.pos() );
			}
			std::string typeName;
			std::string primName;
			if ( !cur.readIdentifier( typeName ) || !cur.readQuotedString( primName ) ) {
				return assetErr<bool>( AssetIoError::MalformedSyntax, "invalid nested def statement",
									   cur.pos() );
			}
			if ( cur.peekChar() == '(' && !cur.skipBracketedValue() ) {
				return assetErr<bool>( AssetIoError::MalformedSyntax, "unterminated prim metadata block",
									   cur.pos() );
			}
			const uint32_t childIdx =
				scene.addPrim( std::move( primName ), std::move( typeName ), static_cast<int32_t>( primIdx ) );
			auto subRes = parseUsdaPrimBody( cur, scene, childIdx, cfg, depth + 1u );
			if ( !subRes ) {
				return subRes;
			}
			continue;
		}

		// Optional qualifiers ("uniform", "custom")
		if ( kw == "uniform" || kw == "custom" ) {
			if ( !cur.readIdentifier( kw ) ) {
				return assetErr<bool>( AssetIoError::MalformedSyntax, "missing type after qualifier",
									   cur.pos() );
			}
		}

		if ( kw == "rel" ) {
			std::string relName;
			if ( !cur.readIdentifier( relName ) || !cur.consumeChar( '=' ) ) {
				return assetErr<bool>( AssetIoError::MalformedSyntax, "malformed USD relationship", cur.pos() );
			}
			std::string targetPath;
			if ( !cur.readAnglePath( targetPath ) ) {
				return assetErr<bool>( AssetIoError::MalformedSyntax, "expected <path> in USD relationship",
									   cur.pos() );
			}
			if ( relName == "material:binding" ) {
				scene.prims[primIdx].mesh.materialBindingPath = std::move( targetPath );
			}
			continue;
		}

		// Attribute declaration: <type> <attrName> = <value>
		std::string attrName;
		if ( !cur.readIdentifier( attrName ) || !cur.consumeChar( '=' ) ) {
			return assetErr<bool>( AssetIoError::MalformedSyntax, "malformed USD attribute assignment",
								   cur.pos() );
		}

		UsdPrim& prim = scene.prims[primIdx];
		if ( attrName == "xformOp:translate" ) {
			Vec3d tr{};
			if ( !cur.readTuple3d( tr ) ) {
				return assetErr<bool>( AssetIoError::NonFiniteValue, "invalid xformOp:translate tuple",
									   cur.pos() );
			}
			prim.transform.translate = tr;
			prim.transform.hasTranslate = true;
		} else if ( attrName == "xformOp:scale" ) {
			Vec3d sc{};
			if ( !cur.readTuple3d( sc ) ) {
				return assetErr<bool>( AssetIoError::NonFiniteValue, "invalid xformOp:scale tuple", cur.pos() );
			}
			prim.transform.scale = sc;
			prim.transform.hasScale = true;
		} else if ( attrName == "xformOp:orient" ) {
			Quatf q{};
			if ( !cur.readTuple4f( q ) ) {
				return assetErr<bool>( AssetIoError::NonFiniteValue, "invalid xformOp:orient quaternion",
									   cur.pos() );
			}
			prim.transform.orient = q;
			prim.transform.hasOrient = true;
		} else if ( attrName == "points" || attrName == "normals" ) {
			if ( !cur.consumeChar( '[' ) ) {
				return assetErr<bool>( AssetIoError::MalformedSyntax, "expected '[' for USD point array",
									   cur.pos() );
			}
			auto& dst = ( attrName == "points" ) ? prim.mesh.points : prim.mesh.normals;
			dst.clear();
			while ( cur.peekChar() != ']' ) {
				Vec3d pt{};
				if ( !cur.readTuple3d( pt ) ) {
					return assetErr<bool>( AssetIoError::NonFiniteValue, "invalid 3D point in USD array",
										   cur.pos() );
				}
				if ( dst.size() >= cfg.maxVertices ) {
					return assetErr<bool>( AssetIoError::BudgetExceeded,
										   "USD vertex count exceeds max_vertices", cur.pos() );
				}
				dst.push_back( Vec3f{ static_cast<float>( pt.x ), static_cast<float>( pt.y ),
									  static_cast<float>( pt.z ) } );
				(void)cur.consumeChar( ',' );
			}
			(void)cur.consumeChar( ']' );
		} else if ( attrName == "primvars:st" ) {
			if ( !cur.consumeChar( '[' ) ) {
				return assetErr<bool>( AssetIoError::MalformedSyntax, "expected '[' for primvars:st",
									   cur.pos() );
			}
			prim.mesh.uvs.clear();
			while ( cur.peekChar() != ']' ) {
				Vec2f uv{};
				if ( !cur.readTuple2f( uv ) ) {
					return assetErr<bool>( AssetIoError::NonFiniteValue, "invalid UV tuple in primvars:st",
										   cur.pos() );
				}
				if ( prim.mesh.uvs.size() >= cfg.maxVertices ) {
					return assetErr<bool>( AssetIoError::BudgetExceeded, "USD UV count exceeds max_vertices",
										   cur.pos() );
				}
				prim.mesh.uvs.push_back( uv );
				(void)cur.consumeChar( ',' );
			}
			(void)cur.consumeChar( ']' );
		} else if ( attrName == "faceVertexCounts" || attrName == "faceVertexIndices" ) {
			if ( !cur.consumeChar( '[' ) ) {
				return assetErr<bool>( AssetIoError::MalformedSyntax, "expected '[' for USD integer array",
									   cur.pos() );
			}
			auto& dst =
				( attrName == "faceVertexCounts" ) ? prim.mesh.faceVertexCounts : prim.mesh.faceVertexIndices;
			dst.clear();
			while ( cur.peekChar() != ']' ) {
				int32_t iv = 0;
				if ( !cur.readInt32( iv ) || iv < 0 ) {
					return assetErr<bool>( AssetIoError::MalformedSyntax,
										   "invalid non-negative integer in USD array", cur.pos() );
				}
				if ( dst.size() >= cfg.maxIndices ) {
					return assetErr<bool>( AssetIoError::BudgetExceeded, "USD index count exceeds max_indices",
										   cur.pos() );
				}
				dst.push_back( iv );
				(void)cur.consumeChar( ',' );
			}
			(void)cur.consumeChar( ']' );
		} else if ( attrName == "inputs:diffuseColor" ) {
			Vec3d c{};
			if ( !cur.readTuple3d( c ) ) {
				return assetErr<bool>( AssetIoError::NonFiniteValue, "invalid diffuseColor", cur.pos() );
			}
			prim.material.diffuseColor =
				Vec3f{ static_cast<float>( c.x ), static_cast<float>( c.y ), static_cast<float>( c.z ) };
		} else if ( attrName == "inputs:metallic" ) {
			double v = 0.0;
			if ( !cur.readDouble( v ) ) {
				return assetErr<bool>( AssetIoError::NonFiniteValue, "invalid metallic value", cur.pos() );
			}
			prim.material.metallic = static_cast<float>( v );
		} else if ( attrName == "inputs:roughness" ) {
			double v = 0.0;
			if ( !cur.readDouble( v ) ) {
				return assetErr<bool>( AssetIoError::NonFiniteValue, "invalid roughness value", cur.pos() );
			}
			prim.material.roughness = static_cast<float>( v );
		} else {
			if ( !cur.skipBracketedValue() ) {
				return assetErr<bool>( AssetIoError::MalformedSyntax,
									   "failed skipping unknown USD attribute value", cur.pos() );
			}
		}
	}
	return assetErr<bool>( AssetIoError::MalformedSyntax, "unterminated USD prim block (missing '}')",
						   cur.pos() );
}

} // namespace detail

[[nodiscard]] inline AssetIoResult<std::string>
exportUsda( const UsdScene& scene, const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( !cfg.enabled ) {
		return assetErr<std::string>( AssetIoError::Disabled, "subsystem disabled in config" );
	}
	if ( scene.prims.size() > cfg.assets.maxSceneNodes ) {
		return assetErr<std::string>( AssetIoError::BudgetExceeded, "USD prim count exceeds max_scene_nodes" );
	}
	if ( !std::isfinite( scene.metersPerUnit ) || scene.metersPerUnit <= 0.0 ) {
		return assetErr<std::string>( AssetIoError::NonFiniteValue, "invalid metersPerUnit" );
	}
	for ( const UsdPrim& p : scene.prims ) {
		if ( !detail::isFiniteVec3d( p.transform.translate ) || !detail::isFiniteVec3d( p.transform.scale ) ||
			 !detail::isFiniteQuat( p.transform.orient ) ) {
			return assetErr<std::string>( AssetIoError::NonFiniteValue, "non-finite prim transform" );
		}
		for ( const Vec3f& pt : p.mesh.points ) {
			if ( !detail::isFiniteVec3( pt ) ) {
				return assetErr<std::string>( AssetIoError::NonFiniteValue, "non-finite mesh point" );
			}
		}
	}

	std::ostringstream oss;
	oss << "#usda 1.0\n";
	oss << "(\n";
	oss << "    upAxis = \"" << scene.upAxis << "\"\n";
	oss << "    metersPerUnit = " << detail::formatJsonNumber( scene.metersPerUnit ) << "\n";
	if ( !scene.defaultPrim.empty() ) {
		oss << "    defaultPrim = \"" << scene.defaultPrim << "\"\n";
	}
	oss << ")\n\n";

	for ( size_t i = 0u; i < scene.prims.size(); ++i ) {
		if ( scene.prims[i].parentIndex < 0 ) {
			detail::writeUsdaPrimRecursive( scene, static_cast<uint32_t>( i ), 0u, oss );
		}
	}
	return assetOk<std::string>( oss.str() );
}

[[nodiscard]] inline AssetIoResult<UsdScene>
parseUsda( std::string_view usdaText, const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( !cfg.enabled ) {
		return assetErr<UsdScene>( AssetIoError::Disabled, "subsystem disabled in config" );
	}
	if ( usdaText.size() < 9u || usdaText.substr( 0u, 9u ) != "#usda 1.0" ) {
		return assetErr<UsdScene>( AssetIoError::InvalidHeader, "missing '#usda 1.0' header", 0u );
	}

	detail::UsdaCursor cur( usdaText );
	UsdScene scene{};
	cur.skipWhitespaceAndComments();

	if ( cur.peekChar() == '(' ) {
		(void)cur.consumeChar( '(' );
		while ( !cur.eof() && cur.peekChar() != ')' ) {
			std::string key;
			if ( !cur.readIdentifier( key ) || !cur.consumeChar( '=' ) ) {
				return assetErr<UsdScene>( AssetIoError::MalformedSyntax, "invalid stage metadata entry",
										   cur.pos() );
			}
			if ( key == "upAxis" ) {
				if ( !cur.readQuotedString( scene.upAxis ) ) {
					return assetErr<UsdScene>( AssetIoError::MalformedSyntax, "invalid upAxis string",
											   cur.pos() );
				}
			} else if ( key == "defaultPrim" ) {
				if ( !cur.readQuotedString( scene.defaultPrim ) ) {
					return assetErr<UsdScene>( AssetIoError::MalformedSyntax, "invalid defaultPrim string",
											   cur.pos() );
				}
			} else if ( key == "metersPerUnit" ) {
				if ( !cur.readDouble( scene.metersPerUnit ) || scene.metersPerUnit <= 0.0 ) {
					return assetErr<UsdScene>( AssetIoError::NonFiniteValue, "invalid metersPerUnit",
											   cur.pos() );
				}
			} else {
				if ( !cur.skipBracketedValue() ) {
					return assetErr<UsdScene>( AssetIoError::MalformedSyntax,
											   "failed skipping stage metadata value", cur.pos() );
				}
			}
		}
		if ( !cur.consumeChar( ')' ) ) {
			return assetErr<UsdScene>( AssetIoError::MalformedSyntax, "unterminated stage metadata block",
									   cur.pos() );
		}
	}

	while ( !cur.eof() ) {
		cur.skipWhitespaceAndComments();
		if ( cur.eof() ) {
			break;
		}
		std::string kw;
		if ( !cur.readIdentifier( kw ) || kw != "def" ) {
			return assetErr<UsdScene>( AssetIoError::MalformedSyntax,
									   "expected top-level 'def' prim declaration", cur.pos() );
		}
		if ( scene.prims.size() >= cfg.assets.maxSceneNodes ) {
			return assetErr<UsdScene>( AssetIoError::BudgetExceeded, "USD prim count exceeds max_scene_nodes",
									   cur.pos() );
		}
		std::string typeName;
		std::string primName;
		if ( !cur.readIdentifier( typeName ) || !cur.readQuotedString( primName ) ) {
			return assetErr<UsdScene>( AssetIoError::MalformedSyntax, "invalid top-level def statement",
									   cur.pos() );
		}
		if ( cur.peekChar() == '(' && !cur.skipBracketedValue() ) {
			return assetErr<UsdScene>( AssetIoError::MalformedSyntax, "unterminated prim metadata block",
									   cur.pos() );
		}
		const uint32_t rootIdx = scene.addPrim( std::move( primName ), std::move( typeName ), -1 );
		auto bodyRes = detail::parseUsdaPrimBody( cur, scene, rootIdx, cfg.assets, 0u );
		if ( !bodyRes ) {
			return AssetIoResult<UsdScene>::failure( std::move( bodyRes ).error() );
		}
	}

	return assetOk<UsdScene>( std::move( scene ) );
}

// ----------------------------------------------------------------------------
// 2B. glTF 2.0 (.gltf JSON + Binary .glb Magic 0x46546C67) Parser & Exporter
// ----------------------------------------------------------------------------

struct GltfPbrMaterial {
	std::string name{};
	Vec4f baseColorFactor{ 1.0f, 1.0f, 1.0f, 1.0f };
	float metallicFactor = 0.0f;
	float roughnessFactor = 1.0f;
	Vec3f emissiveFactor{ 0.0f, 0.0f, 0.0f };
	bool doubleSided = false;
};

struct GltfPrimitive {
	std::vector<Vec3f> positions{};
	std::vector<Vec3f> normals{};
	std::vector<Vec2f> texcoords{};
	std::vector<uint32_t> indices{};
	int32_t materialIndex = -1;
};

struct GltfMesh {
	std::string name{};
	std::vector<GltfPrimitive> primitives{};
};

struct GltfNode {
	std::string name{};
	int32_t meshIndex = -1;
	std::vector<uint32_t> children{};
	Vec3f translation{ 0.0f, 0.0f, 0.0f };
	Vec4f rotation{ 0.0f, 0.0f, 0.0f, 1.0f }; // glTF xyzw quaternion
	Vec3f scale{ 1.0f, 1.0f, 1.0f };
};

struct GltfAsset {
	std::string generator = "OrraMetal";
	std::vector<GltfNode> nodes{};
	std::vector<uint32_t> sceneRootNodes{};
	std::vector<GltfMesh> meshes{};
	std::vector<GltfPbrMaterial> materials{};
};

namespace detail {

struct BuiltGltfPayload {
	std::string json{};
	std::vector<uint8_t> bin{};
};

[[nodiscard]] inline AssetIoResult<BuiltGltfPayload>
buildGltfPayload( const GltfAsset& asset,
				  const MultiDomainGraphsOpenAssetsAndTelemetryConfig::AssetsConfig& cfg,
				  bool embedBase64Uri ) {
	if ( asset.nodes.size() > cfg.maxSceneNodes ) {
		return assetErr<BuiltGltfPayload>( AssetIoError::BudgetExceeded,
										   "glTF node count exceeds max_scene_nodes" );
	}
	if ( asset.materials.size() > cfg.maxMaterials ) {
		return assetErr<BuiltGltfPayload>( AssetIoError::BudgetExceeded,
										   "glTF material count exceeds max_materials" );
	}

	struct BufferViewDesc {
		size_t byteOffset = 0u;
		size_t byteLength = 0u;
		uint32_t target = 0u;
	};
	struct AccessorDesc {
		uint32_t bufferView = 0u;
		uint32_t componentType = kGltfComponentFloat;
		size_t count = 0u;
		std::string type{};
		bool hasMinMax = false;
		Vec3f minVal{};
		Vec3f maxVal{};
	};
	struct BuiltPrimRef {
		int32_t posAcc = -1;
		int32_t normAcc = -1;
		int32_t uvAcc = -1;
		int32_t idxAcc = -1;
		int32_t matIdx = -1;
	};

	std::vector<uint8_t> bin;
	std::vector<BufferViewDesc> views;
	std::vector<AccessorDesc> accessors;
	std::vector<std::vector<BuiltPrimRef>> meshPrimRefs( asset.meshes.size() );

	auto alignBin4 = [&]() {
		while ( ( bin.size() % 4u ) != 0u ) {
			bin.push_back( 0u );
		}
	};

	size_t totalVerts = 0u;
	size_t totalIndices = 0u;

	for ( size_t mi = 0u; mi < asset.meshes.size(); ++mi ) {
		const GltfMesh& mesh = asset.meshes[mi];
		meshPrimRefs[mi].reserve( mesh.primitives.size() );
		for ( const GltfPrimitive& prim : mesh.primitives ) {
			totalVerts += prim.positions.size();
			totalIndices += prim.indices.size();
			if ( totalVerts > cfg.maxVertices || totalIndices > cfg.maxIndices ) {
				return assetErr<BuiltGltfPayload>( AssetIoError::BudgetExceeded,
												   "glTF geometry exceeds configured budgets" );
			}
			BuiltPrimRef ref{};
			ref.matIdx = prim.materialIndex;

			if ( !prim.positions.empty() ) {
				alignBin4();
				const size_t offset = bin.size();
				Vec3f minP{ std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
							std::numeric_limits<float>::max() };
				Vec3f maxP{ -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
							-std::numeric_limits<float>::max() };
				for ( const Vec3f& p : prim.positions ) {
					if ( !isFiniteVec3( p ) ) {
						return assetErr<BuiltGltfPayload>( AssetIoError::NonFiniteValue,
														   "non-finite glTF vertex position" );
					}
					minP.x = std::min( minP.x, p.x );
					minP.y = std::min( minP.y, p.y );
					minP.z = std::min( minP.z, p.z );
					maxP.x = std::max( maxP.x, p.x );
					maxP.y = std::max( maxP.y, p.y );
					maxP.z = std::max( maxP.z, p.z );
					appendPodBytes( bin, p );
				}
				const uint32_t bvIdx = static_cast<uint32_t>( views.size() );
				views.push_back( BufferViewDesc{ offset, bin.size() - offset, kGltfTargetArrayBuffer } );
				ref.posAcc = static_cast<int32_t>( accessors.size() );
				accessors.push_back( AccessorDesc{ bvIdx, kGltfComponentFloat, prim.positions.size(), "VEC3",
												   true, minP, maxP } );
			}

			if ( !prim.normals.empty() ) {
				alignBin4();
				const size_t offset = bin.size();
				for ( const Vec3f& n : prim.normals ) {
					if ( !isFiniteVec3( n ) ) {
						return assetErr<BuiltGltfPayload>( AssetIoError::NonFiniteValue,
														   "non-finite glTF vertex normal" );
					}
					appendPodBytes( bin, n );
				}
				const uint32_t bvIdx = static_cast<uint32_t>( views.size() );
				views.push_back( BufferViewDesc{ offset, bin.size() - offset, kGltfTargetArrayBuffer } );
				ref.normAcc = static_cast<int32_t>( accessors.size() );
				accessors.push_back(
					AccessorDesc{ bvIdx, kGltfComponentFloat, prim.normals.size(), "VEC3", false, {}, {} } );
			}

			if ( !prim.texcoords.empty() ) {
				alignBin4();
				const size_t offset = bin.size();
				for ( const Vec2f& uv : prim.texcoords ) {
					if ( !isFiniteVec2( uv ) ) {
						return assetErr<BuiltGltfPayload>( AssetIoError::NonFiniteValue,
														   "non-finite glTF texcoord" );
					}
					appendPodBytes( bin, uv );
				}
				const uint32_t bvIdx = static_cast<uint32_t>( views.size() );
				views.push_back( BufferViewDesc{ offset, bin.size() - offset, kGltfTargetArrayBuffer } );
				ref.uvAcc = static_cast<int32_t>( accessors.size() );
				accessors.push_back(
					AccessorDesc{ bvIdx, kGltfComponentFloat, prim.texcoords.size(), "VEC2", false, {}, {} } );
			}

			if ( !prim.indices.empty() ) {
				alignBin4();
				const size_t offset = bin.size();
				for ( const uint32_t idx : prim.indices ) {
					appendPodBytes( bin, idx );
				}
				const uint32_t bvIdx = static_cast<uint32_t>( views.size() );
				views.push_back( BufferViewDesc{ offset, bin.size() - offset, kGltfTargetElementArrayBuffer } );
				ref.idxAcc = static_cast<int32_t>( accessors.size() );
				accessors.push_back( AccessorDesc{
					bvIdx, kGltfComponentUnsignedInt, prim.indices.size(), "SCALAR", false, {}, {} } );
			}

			meshPrimRefs[mi].push_back( ref );
		}
	}

	for ( const GltfNode& node : asset.nodes ) {
		if ( !isFiniteVec3( node.translation ) || !isFiniteVec4( node.rotation ) ||
			 !isFiniteVec3( node.scale ) ) {
			return assetErr<BuiltGltfPayload>( AssetIoError::NonFiniteValue, "non-finite glTF node transform" );
		}
	}
	for ( const GltfPbrMaterial& mat : asset.materials ) {
		if ( !isFiniteVec4( mat.baseColorFactor ) || !std::isfinite( mat.metallicFactor ) ||
			 !std::isfinite( mat.roughnessFactor ) || !isFiniteVec3( mat.emissiveFactor ) ) {
			return assetErr<BuiltGltfPayload>( AssetIoError::NonFiniteValue, "non-finite glTF PBR factor" );
		}
	}

	std::ostringstream oss;
	oss << "{\"asset\":{\"version\":\"2.0\",\"generator\":\"" << escapeJsonString( asset.generator ) << "\"}";

	// Scene
	oss << ",\"scene\":0,\"scenes\":[{\"nodes\":[";
	for ( size_t i = 0u; i < asset.sceneRootNodes.size(); ++i ) {
		if ( i > 0u ) {
			oss << ",";
		}
		oss << asset.sceneRootNodes[i];
	}
	oss << "]}]";

	// Nodes
	oss << ",\"nodes\":[";
	for ( size_t i = 0u; i < asset.nodes.size(); ++i ) {
		const GltfNode& nd = asset.nodes[i];
		if ( i > 0u ) {
			oss << ",";
		}
		oss << "{\"name\":\"" << escapeJsonString( nd.name ) << "\"";
		if ( nd.meshIndex >= 0 ) {
			oss << ",\"mesh\":" << nd.meshIndex;
		}
		if ( !nd.children.empty() ) {
			oss << ",\"children\":[";
			for ( size_t ci = 0u; ci < nd.children.size(); ++ci ) {
				if ( ci > 0u ) {
					oss << ",";
				}
				oss << nd.children[ci];
			}
			oss << "]";
		}
		oss << ",\"translation\":[" << formatJsonNumber( nd.translation.x ) << ","
			<< formatJsonNumber( nd.translation.y ) << "," << formatJsonNumber( nd.translation.z ) << "]";
		oss << ",\"rotation\":[" << formatJsonNumber( nd.rotation.x ) << ","
			<< formatJsonNumber( nd.rotation.y ) << "," << formatJsonNumber( nd.rotation.z ) << ","
			<< formatJsonNumber( nd.rotation.w ) << "]";
		oss << ",\"scale\":[" << formatJsonNumber( nd.scale.x ) << "," << formatJsonNumber( nd.scale.y ) << ","
			<< formatJsonNumber( nd.scale.z ) << "]}";
	}
	oss << "]";

	// Meshes
	oss << ",\"meshes\":[";
	for ( size_t mi = 0u; mi < asset.meshes.size(); ++mi ) {
		if ( mi > 0u ) {
			oss << ",";
		}
		oss << "{\"name\":\"" << escapeJsonString( asset.meshes[mi].name ) << "\",\"primitives\":[";
		for ( size_t pi = 0u; pi < meshPrimRefs[mi].size(); ++pi ) {
			const BuiltPrimRef& ref = meshPrimRefs[mi][pi];
			if ( pi > 0u ) {
				oss << ",";
			}
			oss << "{\"attributes\":{";
			bool firstAttr = true;
			if ( ref.posAcc >= 0 ) {
				oss << "\"POSITION\":" << ref.posAcc;
				firstAttr = false;
			}
			if ( ref.normAcc >= 0 ) {
				if ( !firstAttr ) {
					oss << ",";
				}
				oss << "\"NORMAL\":" << ref.normAcc;
				firstAttr = false;
			}
			if ( ref.uvAcc >= 0 ) {
				if ( !firstAttr ) {
					oss << ",";
				}
				oss << "\"TEXCOORD_0\":" << ref.uvAcc;
			}
			oss << "}";
			if ( ref.idxAcc >= 0 ) {
				oss << ",\"indices\":" << ref.idxAcc;
			}
			if ( ref.matIdx >= 0 ) {
				oss << ",\"material\":" << ref.matIdx;
			}
			oss << "}";
		}
		oss << "]}";
	}
	oss << "]";

	// Materials
	oss << ",\"materials\":[";
	for ( size_t i = 0u; i < asset.materials.size(); ++i ) {
		const GltfPbrMaterial& m = asset.materials[i];
		if ( i > 0u ) {
			oss << ",";
		}
		oss << "{\"name\":\"" << escapeJsonString( m.name )
			<< "\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[" << formatJsonNumber( m.baseColorFactor.x )
			<< "," << formatJsonNumber( m.baseColorFactor.y ) << "," << formatJsonNumber( m.baseColorFactor.z )
			<< "," << formatJsonNumber( m.baseColorFactor.w )
			<< "],\"metallicFactor\":" << formatJsonNumber( m.metallicFactor )
			<< ",\"roughnessFactor\":" << formatJsonNumber( m.roughnessFactor ) << "},\"emissiveFactor\":["
			<< formatJsonNumber( m.emissiveFactor.x ) << "," << formatJsonNumber( m.emissiveFactor.y ) << ","
			<< formatJsonNumber( m.emissiveFactor.z )
			<< "],\"doubleSided\":" << ( m.doubleSided ? "true" : "false" ) << "}";
	}
	oss << "]";

	// Accessors
	oss << ",\"accessors\":[";
	for ( size_t i = 0u; i < accessors.size(); ++i ) {
		const AccessorDesc& acc = accessors[i];
		if ( i > 0u ) {
			oss << ",";
		}
		oss << "{\"bufferView\":" << acc.bufferView << ",\"componentType\":" << acc.componentType
			<< ",\"count\":" << acc.count << ",\"type\":\"" << acc.type << "\"";
		if ( acc.hasMinMax ) {
			oss << ",\"min\":[" << formatJsonNumber( acc.minVal.x ) << "," << formatJsonNumber( acc.minVal.y )
				<< "," << formatJsonNumber( acc.minVal.z ) << "],\"max\":[" << formatJsonNumber( acc.maxVal.x )
				<< "," << formatJsonNumber( acc.maxVal.y ) << "," << formatJsonNumber( acc.maxVal.z ) << "]";
		}
		oss << "}";
	}
	oss << "]";

	// BufferViews
	oss << ",\"bufferViews\":[";
	for ( size_t i = 0u; i < views.size(); ++i ) {
		const BufferViewDesc& bv = views[i];
		if ( i > 0u ) {
			oss << ",";
		}
		oss << "{\"buffer\":0,\"byteOffset\":" << bv.byteOffset << ",\"byteLength\":" << bv.byteLength;
		if ( bv.target != 0u ) {
			oss << ",\"target\":" << bv.target;
		}
		oss << "}";
	}
	oss << "]";

	// Buffers
	oss << ",\"buffers\":[{\"byteLength\":" << bin.size();
	if ( embedBase64Uri ) {
		oss << ",\"uri\":\"data:application/octet-stream;base64," << base64Encode( bin ) << "\"";
	}
	oss << "}]}";

	BuiltGltfPayload payload{};
	payload.json = oss.str();
	payload.bin = std::move( bin );
	return assetOk<BuiltGltfPayload>( std::move( payload ) );
}

} // namespace detail

[[nodiscard]] inline AssetIoResult<std::vector<uint8_t>>
exportGlb( const GltfAsset& asset, const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( !cfg.enabled ) {
		return assetErr<std::vector<uint8_t>>( AssetIoError::Disabled, "subsystem disabled in config" );
	}
	auto payloadRes = detail::buildGltfPayload( asset, cfg.assets, false );
	if ( !payloadRes ) {
		return AssetIoResult<std::vector<uint8_t>>::failure( std::move( payloadRes ).error() );
	}
	std::string json = std::move( payloadRes.value().json );
	std::vector<uint8_t> bin = std::move( payloadRes.value().bin );

	// Khronos glTF 2.0 §4.4: JSON chunk padded with spaces (0x20), BIN chunk padded with NUL (0x00).
	while ( ( json.size() % 4u ) != 0u ) {
		json.push_back( ' ' );
	}
	while ( ( bin.size() % 4u ) != 0u ) {
		bin.push_back( 0u );
	}

	const bool hasBin = !bin.empty();
	const size_t totalBytes = sizeof( GlbFileHeader ) + sizeof( GlbChunkHeader ) + json.size() +
							  ( hasBin ? ( sizeof( GlbChunkHeader ) + bin.size() ) : 0u );
	if ( totalBytes > cfg.assets.maxGlbBytes || totalBytes > std::numeric_limits<uint32_t>::max() ) {
		return assetErr<std::vector<uint8_t>>( AssetIoError::BudgetExceeded, "GLB size exceeds max_glb_bytes" );
	}

	std::vector<uint8_t> out;
	out.reserve( totalBytes );

	GlbFileHeader hdr{};
	hdr.magic = kGlbMagic;
	hdr.version = kGlbVersion2;
	hdr.length = static_cast<uint32_t>( totalBytes );
	detail::appendPodBytes( out, hdr );

	GlbChunkHeader jsonChunk{};
	jsonChunk.chunkLength = static_cast<uint32_t>( json.size() );
	jsonChunk.chunkType = kGlbChunkTypeJson;
	detail::appendPodBytes( out, jsonChunk );
	out.insert( out.end(), json.begin(), json.end() );

	if ( hasBin ) {
		GlbChunkHeader binChunk{};
		binChunk.chunkLength = static_cast<uint32_t>( bin.size() );
		binChunk.chunkType = kGlbChunkTypeBin;
		detail::appendPodBytes( out, binChunk );
		out.insert( out.end(), bin.begin(), bin.end() );
	}
	return assetOk<std::vector<uint8_t>>( std::move( out ) );
}

[[nodiscard]] inline AssetIoResult<std::string>
exportGltfJson( const GltfAsset& asset, const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( !cfg.enabled ) {
		return assetErr<std::string>( AssetIoError::Disabled, "subsystem disabled in config" );
	}
	auto payloadRes = detail::buildGltfPayload( asset, cfg.assets, true );
	if ( !payloadRes ) {
		return AssetIoResult<std::string>::failure( std::move( payloadRes ).error() );
	}
	return assetOk<std::string>( std::move( payloadRes.value().json ) );
}

[[nodiscard]] inline AssetIoResult<GltfAsset>
parseGltfJson( std::string_view jsonText, std::span<const uint8_t> externalBin,
			   const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( !cfg.enabled ) {
		return assetErr<GltfAsset>( AssetIoError::Disabled, "subsystem disabled in config" );
	}
	auto parsedRes = engine::core::parseConfigJson( jsonText, "<gltf>" );
	if ( !parsedRes || !parsedRes.value().isObject() ) {
		return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "invalid glTF JSON root object" );
	}
	const engine::core::ConfigObject& root = parsedRes.value().asObject();

	const engine::core::ConfigValue* assetVal = root.find( "asset" );
	if ( !assetVal || !assetVal->isObject() ) {
		return assetErr<GltfAsset>( AssetIoError::InvalidHeader, "missing glTF 'asset' object" );
	}
	const engine::core::ConfigValue* verVal = assetVal->asObject().find( "version" );
	if ( !verVal || !verVal->isString() || verVal->asString().rfind( "2.", 0u ) != 0u ) {
		return assetErr<GltfAsset>( AssetIoError::UnsupportedVersion,
									"unsupported glTF version (expected 2.x)" );
	}

	GltfAsset out{};
	if ( const engine::core::ConfigValue* genVal = assetVal->asObject().find( "generator" );
		 genVal && genVal->isString() ) {
		out.generator = genVal->asString();
	}

	// Resolve binary buffer 0 (either external GLB BIN chunk or embedded base64 data URI).
	std::vector<uint8_t> ownedBin;
	std::span<const uint8_t> binSpan = externalBin;
	if ( binSpan.empty() ) {
		if ( const engine::core::ConfigValue* bufsVal = root.find( "buffers" );
			 bufsVal && bufsVal->isArray() && !bufsVal->asArray().empty() ) {
			const engine::core::ConfigValue& b0 = bufsVal->asArray()[0];
			if ( b0.isObject() ) {
				if ( const engine::core::ConfigValue* uriVal = b0.asObject().find( "uri" );
					 uriVal && uriVal->isString() ) {
					const std::string& uri = uriVal->asString();
					const size_t commaPos = uri.find( "base64," );
					if ( commaPos == std::string::npos ) {
						return assetErr<GltfAsset>( AssetIoError::InvalidBase64,
													"non-embedded external buffer URI not supplied" );
					}
					if ( !detail::base64Decode( std::string_view( uri ).substr( commaPos + 7u ), ownedBin ) ) {
						return assetErr<GltfAsset>( AssetIoError::InvalidBase64,
													"malformed base64 buffer URI in glTF" );
					}
					binSpan = ownedBin;
				}
			}
		}
	}

	struct ParsedView {
		size_t byteOffset = 0u;
		size_t byteLength = 0u;
		size_t byteStride = 0u;
	};
	std::vector<ParsedView> views;
	if ( const engine::core::ConfigValue* bvVal = root.find( "bufferViews" ); bvVal && bvVal->isArray() ) {
		for ( size_t i = 0u; i < bvVal->asArray().size(); ++i ) {
			const engine::core::ConfigValue& item = bvVal->asArray()[i];
			if ( !item.isObject() ) {
				return assetErr<GltfAsset>( AssetIoError::MalformedSyntax,
											"bufferView element must be object" );
			}
			const auto& obj = item.asObject();
			ParsedView pv{};
			if ( const auto* off = obj.find( "byteOffset" ); off ) {
				if ( !off->isInt() || off->asInt() < 0 ) {
					return assetErr<GltfAsset>( AssetIoError::MalformedSyntax,
												"invalid bufferView byteOffset" );
				}
				pv.byteOffset = static_cast<size_t>( off->asInt() );
			}
			const auto* len = obj.find( "byteLength" );
			if ( !len || !len->isInt() || len->asInt() < 0 ) {
				return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "missing bufferView byteLength" );
			}
			pv.byteLength = static_cast<size_t>( len->asInt() );
			if ( const auto* st = obj.find( "byteStride" ); st ) {
				if ( !st->isInt() || st->asInt() < 0 ) {
					return assetErr<GltfAsset>( AssetIoError::MalformedSyntax,
												"invalid bufferView byteStride" );
				}
				pv.byteStride = static_cast<size_t>( st->asInt() );
			}
			if ( pv.byteOffset > binSpan.size() || pv.byteLength > ( binSpan.size() - pv.byteOffset ) ) {
				return assetErr<GltfAsset>( AssetIoError::OutOfBoundsAccessor,
											"bufferView exceeds binary buffer length" );
			}
			views.push_back( pv );
		}
	}

	struct ParsedAccessor {
		size_t bufferView = 0u;
		size_t byteOffset = 0u;
		uint32_t componentType = 0u;
		size_t count = 0u;
		std::string type{};
	};
	std::vector<ParsedAccessor> accessors;
	if ( const engine::core::ConfigValue* accVal = root.find( "accessors" ); accVal && accVal->isArray() ) {
		for ( size_t i = 0u; i < accVal->asArray().size(); ++i ) {
			const engine::core::ConfigValue& item = accVal->asArray()[i];
			if ( !item.isObject() ) {
				return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "accessor must be object" );
			}
			const auto& obj = item.asObject();
			const auto* bv = obj.find( "bufferView" );
			const auto* ct = obj.find( "componentType" );
			const auto* cnt = obj.find( "count" );
			const auto* tp = obj.find( "type" );
			if ( !bv || !bv->isInt() || bv->asInt() < 0 || !ct || !ct->isInt() || !cnt || !cnt->isInt() ||
				 cnt->asInt() < 0 || !tp || !tp->isString() ) {
				return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "incomplete glTF accessor" );
			}
			ParsedAccessor pa{};
			pa.bufferView = static_cast<size_t>( bv->asInt() );
			if ( const auto* off = obj.find( "byteOffset" ); off ) {
				if ( !off->isInt() || off->asInt() < 0 ) {
					return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "invalid accessor byteOffset" );
				}
				pa.byteOffset = static_cast<size_t>( off->asInt() );
			}
			pa.componentType = static_cast<uint32_t>( ct->asInt() );
			pa.count = static_cast<size_t>( cnt->asInt() );
			pa.type = tp->asString();
			if ( pa.bufferView >= views.size() ) {
				return assetErr<GltfAsset>( AssetIoError::OutOfBoundsAccessor,
											"accessor bufferView out of range" );
			}
			accessors.push_back( std::move( pa ) );
		}
	}

	auto validateAccessorSpan = []( const ParsedAccessor& pa, const ParsedView& pv, size_t elemSize,
									size_t& outStride ) -> bool {
		if ( pa.byteOffset > pv.byteLength ) {
			return false;
		}
		if ( pv.byteStride > 0u && pv.byteStride > pv.byteLength ) {
			return false;
		}
		const size_t stride = ( pv.byteStride > 0u ) ? pv.byteStride : elemSize;
		if ( pa.count == 0u ) {
			outStride = stride;
			return true;
		}
		if ( stride < elemSize || stride > pv.byteLength ) {
			return false;
		}
		const size_t remaining = pv.byteLength - pa.byteOffset;
		if ( remaining < elemSize ) {
			return false;
		}
		if ( ( pa.count - 1u ) > ( ( remaining - elemSize ) / stride ) ) {
			return false;
		}
		outStride = stride;
		return true;
	};

	auto readVec3Accessor = [&]( size_t accIdx, size_t maxAllowedCount,
								 std::vector<Vec3f>& dst ) -> AssetIoResult<bool> {
		if ( accIdx >= accessors.size() ) {
			return assetErr<bool>( AssetIoError::OutOfBoundsAccessor, "VEC3 accessor index out of range" );
		}
		const ParsedAccessor& pa = accessors[accIdx];
		if ( pa.componentType != kGltfComponentFloat || pa.type != "VEC3" ) {
			return assetErr<bool>( AssetIoError::MalformedSyntax, "expected FLOAT VEC3 accessor" );
		}
		if ( pa.count > cfg.assets.maxVertices || pa.count > maxAllowedCount ) {
			return assetErr<bool>( AssetIoError::BudgetExceeded, "glTF vertex count exceeds max_vertices" );
		}
		const ParsedView& pv = views[pa.bufferView];
		size_t stride = 0u;
		if ( !validateAccessorSpan( pa, pv, sizeof( Vec3f ), stride ) ) {
			return assetErr<bool>( AssetIoError::OutOfBoundsAccessor, "VEC3 accessor overflows bufferView" );
		}
		dst.resize( pa.count );
		for ( size_t i = 0u; i < pa.count; ++i ) {
			const size_t off = pv.byteOffset + pa.byteOffset + i * stride;
			std::memcpy( &dst[i], binSpan.data() + off, sizeof( Vec3f ) );
			if ( !detail::isFiniteVec3( dst[i] ) ) {
				return assetErr<bool>( AssetIoError::NonFiniteValue, "non-finite VEC3 value in binary buffer" );
			}
		}
		return assetOk<bool>( true );
	};

	auto readVec2Accessor = [&]( size_t accIdx, size_t maxAllowedCount,
								 std::vector<Vec2f>& dst ) -> AssetIoResult<bool> {
		if ( accIdx >= accessors.size() ) {
			return assetErr<bool>( AssetIoError::OutOfBoundsAccessor, "VEC2 accessor index out of range" );
		}
		const ParsedAccessor& pa = accessors[accIdx];
		if ( pa.componentType != kGltfComponentFloat || pa.type != "VEC2" ) {
			return assetErr<bool>( AssetIoError::MalformedSyntax, "expected FLOAT VEC2 accessor" );
		}
		if ( pa.count > cfg.assets.maxVertices || pa.count > maxAllowedCount ) {
			return assetErr<bool>( AssetIoError::BudgetExceeded, "glTF vertex count exceeds max_vertices" );
		}
		const ParsedView& pv = views[pa.bufferView];
		size_t stride = 0u;
		if ( !validateAccessorSpan( pa, pv, sizeof( Vec2f ), stride ) ) {
			return assetErr<bool>( AssetIoError::OutOfBoundsAccessor, "VEC2 accessor overflows bufferView" );
		}
		dst.resize( pa.count );
		for ( size_t i = 0u; i < pa.count; ++i ) {
			const size_t off = pv.byteOffset + pa.byteOffset + i * stride;
			std::memcpy( &dst[i], binSpan.data() + off, sizeof( Vec2f ) );
			if ( !detail::isFiniteVec2( dst[i] ) ) {
				return assetErr<bool>( AssetIoError::NonFiniteValue, "non-finite VEC2 value in binary buffer" );
			}
		}
		return assetOk<bool>( true );
	};

	auto readIndexAccessor = [&]( size_t accIdx, size_t maxAllowedCount,
								  std::vector<uint32_t>& dst ) -> AssetIoResult<bool> {
		if ( accIdx >= accessors.size() ) {
			return assetErr<bool>( AssetIoError::OutOfBoundsAccessor, "index accessor out of range" );
		}
		const ParsedAccessor& pa = accessors[accIdx];
		if ( pa.type != "SCALAR" ) {
			return assetErr<bool>( AssetIoError::MalformedSyntax, "index accessor must be SCALAR" );
		}
		if ( pa.count > cfg.assets.maxIndices || pa.count > maxAllowedCount ) {
			return assetErr<bool>( AssetIoError::BudgetExceeded, "glTF index count exceeds max_indices" );
		}
		size_t elemSize = 0u;
		if ( pa.componentType == kGltfComponentUnsignedInt ) {
			elemSize = 4u;
		} else if ( pa.componentType == kGltfComponentUnsignedShort ) {
			elemSize = 2u;
		} else if ( pa.componentType == kGltfComponentUnsignedByte ) {
			elemSize = 1u;
		} else {
			return assetErr<bool>( AssetIoError::MalformedSyntax, "unsupported index componentType" );
		}
		const ParsedView& pv = views[pa.bufferView];
		size_t stride = 0u;
		if ( !validateAccessorSpan( pa, pv, elemSize, stride ) ) {
			return assetErr<bool>( AssetIoError::OutOfBoundsAccessor, "index accessor overflows bufferView" );
		}
		dst.resize( pa.count );
		for ( size_t i = 0u; i < pa.count; ++i ) {
			const size_t off = pv.byteOffset + pa.byteOffset + i * stride;
			if ( elemSize == 4u ) {
				uint32_t v = 0u;
				std::memcpy( &v, binSpan.data() + off, 4u );
				dst[i] = v;
			} else if ( elemSize == 2u ) {
				uint16_t v = 0u;
				std::memcpy( &v, binSpan.data() + off, 2u );
				dst[i] = static_cast<uint32_t>( v );
			} else {
				dst[i] = static_cast<uint32_t>( binSpan[off] );
			}
		}
		return assetOk<bool>( true );
	};

	auto readJsonFloatTuple = []( const engine::core::ConfigArray& arr, float* dst, size_t count ) -> bool {
		if ( arr.size() != count ) {
			return false;
		}
		for ( size_t i = 0u; i < count; ++i ) {
			if ( !arr[i].isNumber() ) {
				return false;
			}
			const float v = static_cast<float>( arr[i].asNumber() );
			if ( !std::isfinite( v ) ) {
				return false;
			}
			dst[i] = v;
		}
		return true;
	};

	// Materials
	if ( const engine::core::ConfigValue* matsVal = root.find( "materials" ); matsVal && matsVal->isArray() ) {
		if ( matsVal->asArray().size() > cfg.assets.maxMaterials ) {
			return assetErr<GltfAsset>( AssetIoError::BudgetExceeded,
										"glTF material count exceeds max_materials" );
		}
		for ( size_t i = 0u; i < matsVal->asArray().size(); ++i ) {
			const engine::core::ConfigValue& item = matsVal->asArray()[i];
			if ( !item.isObject() ) {
				return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "material entry must be object" );
			}
			const auto& obj = item.asObject();
			GltfPbrMaterial m{};
			if ( const auto* nm = obj.find( "name" ); nm && nm->isString() ) {
				m.name = nm->asString();
			}
			if ( const auto* pbr = obj.find( "pbrMetallicRoughness" ); pbr && pbr->isObject() ) {
				const auto& po = pbr->asObject();
				if ( const auto* bc = po.find( "baseColorFactor" ); bc ) {
					float tmp[4]{};
					if ( !bc->isArray() || !readJsonFloatTuple( bc->asArray(), tmp, 4u ) ) {
						return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "invalid baseColorFactor" );
					}
					m.baseColorFactor = Vec4f{ tmp[0], tmp[1], tmp[2], tmp[3] };
				}
				if ( const auto* mf = po.find( "metallicFactor" ); mf ) {
					if ( !mf->isNumber() || !std::isfinite( mf->asNumber() ) ) {
						return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "invalid metallicFactor" );
					}
					m.metallicFactor = static_cast<float>( mf->asNumber() );
				}
				if ( const auto* rf = po.find( "roughnessFactor" ); rf ) {
					if ( !rf->isNumber() || !std::isfinite( rf->asNumber() ) ) {
						return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "invalid roughnessFactor" );
					}
					m.roughnessFactor = static_cast<float>( rf->asNumber() );
				}
			}
			if ( const auto* ef = obj.find( "emissiveFactor" ); ef ) {
				float tmp[3]{};
				if ( !ef->isArray() || !readJsonFloatTuple( ef->asArray(), tmp, 3u ) ) {
					return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "invalid emissiveFactor" );
				}
				m.emissiveFactor = Vec3f{ tmp[0], tmp[1], tmp[2] };
			}
			if ( const auto* ds = obj.find( "doubleSided" ); ds && ds->isBool() ) {
				m.doubleSided = ds->asBool();
			}
			out.materials.push_back( std::move( m ) );
		}
	}

	// Meshes (enforcing cumulative vertex/index budgets across all meshes and primitives)
	size_t totalVertices = 0u;
	size_t totalIndices = 0u;
	if ( const engine::core::ConfigValue* meshesVal = root.find( "meshes" );
		 meshesVal && meshesVal->isArray() ) {
		for ( size_t mi = 0u; mi < meshesVal->asArray().size(); ++mi ) {
			const engine::core::ConfigValue& mVal = meshesVal->asArray()[mi];
			if ( !mVal.isObject() ) {
				return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "mesh entry must be object" );
			}
			const auto& mo = mVal.asObject();
			GltfMesh mesh{};
			if ( const auto* nm = mo.find( "name" ); nm && nm->isString() ) {
				mesh.name = nm->asString();
			}
			if ( const auto* primsVal = mo.find( "primitives" ); primsVal && primsVal->isArray() ) {
				for ( size_t pi = 0u; pi < primsVal->asArray().size(); ++pi ) {
					const engine::core::ConfigValue& pVal = primsVal->asArray()[pi];
					if ( !pVal.isObject() ) {
						return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "primitive must be object" );
					}
					const auto& po = pVal.asObject();
					GltfPrimitive prim{};
					const size_t remainingVerts = static_cast<size_t>( cfg.assets.maxVertices ) - totalVertices;
					const size_t remainingIndices = static_cast<size_t>( cfg.assets.maxIndices ) - totalIndices;
					if ( const auto* attrs = po.find( "attributes" ); attrs && attrs->isObject() ) {
						const auto& ao = attrs->asObject();
						if ( const auto* pos = ao.find( "POSITION" );
							 pos && pos->isInt() && pos->asInt() >= 0 ) {
							auto res = readVec3Accessor( static_cast<size_t>( pos->asInt() ), remainingVerts,
														 prim.positions );
							if ( !res ) {
								return AssetIoResult<GltfAsset>::failure( std::move( res ).error() );
							}
						}
						if ( const auto* nrm = ao.find( "NORMAL" ); nrm && nrm->isInt() && nrm->asInt() >= 0 ) {
							auto res = readVec3Accessor( static_cast<size_t>( nrm->asInt() ), remainingVerts,
														 prim.normals );
							if ( !res ) {
								return AssetIoResult<GltfAsset>::failure( std::move( res ).error() );
							}
						}
						if ( const auto* uv = ao.find( "TEXCOORD_0" ); uv && uv->isInt() && uv->asInt() >= 0 ) {
							auto res = readVec2Accessor( static_cast<size_t>( uv->asInt() ), remainingVerts,
														 prim.texcoords );
							if ( !res ) {
								return AssetIoResult<GltfAsset>::failure( std::move( res ).error() );
							}
						}
					}
					if ( const auto* idx = po.find( "indices" ); idx && idx->isInt() && idx->asInt() >= 0 ) {
						auto res = readIndexAccessor( static_cast<size_t>( idx->asInt() ), remainingIndices,
													  prim.indices );
						if ( !res ) {
							return AssetIoResult<GltfAsset>::failure( std::move( res ).error() );
						}
					}
					const size_t primVerts =
						std::max( { prim.positions.size(), prim.normals.size(), prim.texcoords.size() } );
					if ( primVerts > remainingVerts ) {
						return assetErr<GltfAsset>( AssetIoError::BudgetExceeded,
													"cumulative glTF vertex count exceeds max_vertices" );
					}
					totalVertices += primVerts;
					if ( prim.indices.size() > remainingIndices ) {
						return assetErr<GltfAsset>( AssetIoError::BudgetExceeded,
													"cumulative glTF index count exceeds max_indices" );
					}
					totalIndices += prim.indices.size();
					if ( const auto* mat = po.find( "material" ); mat && mat->isInt() ) {
						prim.materialIndex = static_cast<int32_t>( mat->asInt() );
					}
					mesh.primitives.push_back( std::move( prim ) );
				}
			}
			out.meshes.push_back( std::move( mesh ) );
		}
	}

	// Nodes
	if ( const engine::core::ConfigValue* nodesVal = root.find( "nodes" ); nodesVal && nodesVal->isArray() ) {
		if ( nodesVal->asArray().size() > cfg.assets.maxSceneNodes ) {
			return assetErr<GltfAsset>( AssetIoError::BudgetExceeded,
										"glTF node count exceeds max_scene_nodes" );
		}
		for ( size_t ni = 0u; ni < nodesVal->asArray().size(); ++ni ) {
			const engine::core::ConfigValue& nVal = nodesVal->asArray()[ni];
			if ( !nVal.isObject() ) {
				return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "node must be object" );
			}
			const auto& no = nVal.asObject();
			GltfNode nd{};
			if ( const auto* nm = no.find( "name" ); nm && nm->isString() ) {
				nd.name = nm->asString();
			}
			if ( const auto* m = no.find( "mesh" ); m && m->isInt() ) {
				nd.meshIndex = static_cast<int32_t>( m->asInt() );
			}
			if ( const auto* ch = no.find( "children" ); ch && ch->isArray() ) {
				for ( size_t ci = 0u; ci < ch->asArray().size(); ++ci ) {
					if ( ch->asArray()[ci].isInt() && ch->asArray()[ci].asInt() >= 0 ) {
						nd.children.push_back( static_cast<uint32_t>( ch->asArray()[ci].asInt() ) );
					}
				}
			}
			if ( const auto* tr = no.find( "translation" ); tr ) {
				float tmp[3]{};
				if ( !tr->isArray() || !readJsonFloatTuple( tr->asArray(), tmp, 3u ) ) {
					return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "invalid node translation" );
				}
				nd.translation = Vec3f{ tmp[0], tmp[1], tmp[2] };
			}
			if ( const auto* rt = no.find( "rotation" ); rt ) {
				float tmp[4]{};
				if ( !rt->isArray() || !readJsonFloatTuple( rt->asArray(), tmp, 4u ) ) {
					return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "invalid node rotation" );
				}
				nd.rotation = Vec4f{ tmp[0], tmp[1], tmp[2], tmp[3] };
			}
			if ( const auto* sc = no.find( "scale" ); sc ) {
				float tmp[3]{};
				if ( !sc->isArray() || !readJsonFloatTuple( sc->asArray(), tmp, 3u ) ) {
					return assetErr<GltfAsset>( AssetIoError::MalformedSyntax, "invalid node scale" );
				}
				nd.scale = Vec3f{ tmp[0], tmp[1], tmp[2] };
			}
			out.nodes.push_back( std::move( nd ) );
		}
	}

	// Scene root nodes
	if ( const engine::core::ConfigValue* scenesVal = root.find( "scenes" );
		 scenesVal && scenesVal->isArray() && !scenesVal->asArray().empty() ) {
		const engine::core::ConfigValue& s0 = scenesVal->asArray()[0];
		if ( s0.isObject() ) {
			if ( const auto* rnodes = s0.asObject().find( "nodes" ); rnodes && rnodes->isArray() ) {
				for ( size_t i = 0u; i < rnodes->asArray().size(); ++i ) {
					if ( rnodes->asArray()[i].isInt() && rnodes->asArray()[i].asInt() >= 0 ) {
						out.sceneRootNodes.push_back( static_cast<uint32_t>( rnodes->asArray()[i].asInt() ) );
					}
				}
			}
		}
	}

	return assetOk<GltfAsset>( std::move( out ) );
}

[[nodiscard]] inline AssetIoResult<GltfAsset>
parseGlb( std::span<const uint8_t> bytes, const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( !cfg.enabled ) {
		return assetErr<GltfAsset>( AssetIoError::Disabled, "subsystem disabled in config" );
	}
	if ( bytes.size() > cfg.assets.maxGlbBytes ) {
		return assetErr<GltfAsset>( AssetIoError::BudgetExceeded, "GLB exceeds max_glb_bytes" );
	}
	size_t cursor = 0u;
	GlbFileHeader hdr{};
	if ( !detail::readPodBytes( bytes, cursor, hdr ) ) {
		return assetErr<GltfAsset>( AssetIoError::TruncatedBuffer, "truncated GLB header" );
	}
	if ( hdr.magic != kGlbMagic ) {
		return assetErr<GltfAsset>( AssetIoError::InvalidHeader, "invalid GLB magic (expected 0x46546C67)" );
	}
	if ( hdr.version != kGlbVersion2 ) {
		return assetErr<GltfAsset>( AssetIoError::UnsupportedVersion, "unsupported GLB version (expected 2)" );
	}
	if ( hdr.length > bytes.size() || hdr.length < sizeof( GlbFileHeader ) + sizeof( GlbChunkHeader ) ) {
		return assetErr<GltfAsset>( AssetIoError::TruncatedBuffer, "GLB length header exceeds buffer size" );
	}

	GlbChunkHeader jsonHdr{};
	if ( !detail::readPodBytes( bytes, cursor, jsonHdr ) || jsonHdr.chunkType != kGlbChunkTypeJson ) {
		return assetErr<GltfAsset>( AssetIoError::InvalidHeader, "first GLB chunk must be JSON" );
	}
	if ( jsonHdr.chunkLength > ( hdr.length - cursor ) ) {
		return assetErr<GltfAsset>( AssetIoError::TruncatedBuffer, "truncated GLB JSON chunk" );
	}
	const std::string_view jsonView( reinterpret_cast<const char*>( bytes.data() + cursor ),
									 jsonHdr.chunkLength );
	cursor += jsonHdr.chunkLength;

	std::span<const uint8_t> binSpan{};
	if ( cursor < hdr.length ) {
		GlbChunkHeader binHdr{};
		if ( !detail::readPodBytes( bytes, cursor, binHdr ) ) {
			return assetErr<GltfAsset>( AssetIoError::TruncatedBuffer, "truncated GLB BIN chunk header" );
		}
		if ( binHdr.chunkLength > ( hdr.length - cursor ) ) {
			return assetErr<GltfAsset>( AssetIoError::TruncatedBuffer, "truncated GLB BIN chunk payload" );
		}
		if ( binHdr.chunkType == kGlbChunkTypeBin ) {
			binSpan = bytes.subspan( cursor, binHdr.chunkLength );
		}
	}

	return parseGltfJson( jsonView, binSpan, cfg );
}

// ----------------------------------------------------------------------------
// 2C. OpenVDB-Compatible 3-Level Sparse Hierarchical 3D Volumetric Grid
//     Root -> Internal (4x4x4 tiles/children = 32^3 span) -> Leaf (8x8x8 bitmask)
// ----------------------------------------------------------------------------

class SparseVdbGrid {
public:
	enum class ChildKind : uint8_t {
		Background = 0u,
		ConstantTile = 1u,
		Leaf = 2u,
	};

	struct LeafNode {
		std::array<uint64_t, kVdbLeafMaskWords> activeMask{};
		std::array<uint16_t, kVdbLeafMaskWords> prefixPop{};
		std::vector<float> activeValues{};

		[[nodiscard]] static constexpr uint32_t localIndex( uint32_t lx, uint32_t ly, uint32_t lz ) noexcept {
			return ( ( lx & 7u ) << 6u ) | ( ( ly & 7u ) << 3u ) | ( lz & 7u );
		}

		[[nodiscard]] uint32_t activeCount() const noexcept {
			return static_cast<uint32_t>( activeValues.size() );
		}

		[[nodiscard]] bool isActive( uint32_t lidx ) const noexcept {
			const uint32_t w = lidx >> 6u;
			const uint32_t b = lidx & 63u;
			return ( ( activeMask[w] >> b ) & 1ull ) != 0ull;
		}

		[[nodiscard]] uint32_t rankOf( uint32_t lidx ) const noexcept {
			const uint32_t w = lidx >> 6u;
			const uint32_t b = lidx & 63u;
			const uint64_t belowMask = ( b == 0u ) ? 0ull : ( ( uint64_t{ 1 } << b ) - 1ull );
			return static_cast<uint32_t>( prefixPop[w] ) +
				   static_cast<uint32_t>( std::popcount( activeMask[w] & belowMask ) );
		}

		[[nodiscard]] float get( uint32_t lidx, float background ) const noexcept {
			if ( !isActive( lidx ) ) {
				return background;
			}
			return activeValues[rankOf( lidx )];
		}

		void set( uint32_t lidx, float value ) {
			const uint32_t w = lidx >> 6u;
			const uint32_t b = lidx & 63u;
			const uint64_t bit = uint64_t{ 1 } << b;
			const uint32_t rank = rankOf( lidx );
			if ( ( activeMask[w] & bit ) != 0ull ) {
				activeValues[rank] = value;
				return;
			}
			activeMask[w] |= bit;
			activeValues.insert( activeValues.begin() + static_cast<std::ptrdiff_t>( rank ), value );
			for ( uint32_t k = w + 1u; k < kVdbLeafMaskWords; ++k ) {
				++prefixPop[k];
			}
		}

		bool deactivate( uint32_t lidx ) {
			const uint32_t w = lidx >> 6u;
			const uint32_t b = lidx & 63u;
			const uint64_t bit = uint64_t{ 1 } << b;
			if ( ( activeMask[w] & bit ) == 0ull ) {
				return false;
			}
			const uint32_t rank = rankOf( lidx );
			activeMask[w] &= ~bit;
			activeValues.erase( activeValues.begin() + static_cast<std::ptrdiff_t>( rank ) );
			for ( uint32_t k = w + 1u; k < kVdbLeafMaskWords; ++k ) {
				--prefixPop[k];
			}
			return true;
		}

		void rebuildPrefix() noexcept {
			uint16_t acc = 0u;
			for ( uint32_t w = 0u; w < kVdbLeafMaskWords; ++w ) {
				prefixPop[w] = acc;
				acc = static_cast<uint16_t>( acc + std::popcount( activeMask[w] ) );
			}
		}

		[[nodiscard]] size_t memoryBytes() const noexcept {
			return sizeof( activeMask ) + sizeof( prefixPop ) + sizeof( activeValues ) +
				   activeValues.capacity() * sizeof( float );
		}
	};

	struct InternalNode {
		int32_t originX = 0;
		int32_t originY = 0;
		int32_t originZ = 0;
		std::array<ChildKind, kVdbInternalChildCount> childKind{};
		std::array<uint32_t, kVdbInternalChildCount> leafIdx{};
		std::array<float, kVdbInternalChildCount> tileVal{};

		[[nodiscard]] static constexpr uint32_t childSlot( uint32_t cx, uint32_t cy, uint32_t cz ) noexcept {
			return ( ( cx & 3u ) << 4u ) | ( ( cy & 3u ) << 2u ) | ( cz & 3u );
		}
	};

private:
	float background_ = 0.0f;
	SparseVdbTransform transform_{};
	std::vector<InternalNode> internals_{};
	std::vector<LeafNode> leaves_{};
	std::vector<uint32_t> freeLeaves_{};
	std::unordered_map<uint64_t, uint32_t> rootMap_{};
	std::vector<std::pair<std::string, std::string>> metadata_{};

	void recycleLeaf( uint32_t leafId ) {
		if ( leafId < leaves_.size() ) {
			LeafNode& lf = leaves_[leafId];
			lf.activeMask.fill( 0ull );
			lf.prefixPop.fill( 0u );
			lf.activeValues.clear();
			lf.activeValues.shrink_to_fit();
			freeLeaves_.push_back( leafId );
		}
	}

	[[nodiscard]] uint32_t findOrCreateInternal( int32_t ix, int32_t iy, int32_t iz ) {
		const int32_t rx = detail::floorDivPow2( ix, kVdbTotalLog2 );
		const int32_t ry = detail::floorDivPow2( iy, kVdbTotalLog2 );
		const int32_t rz = detail::floorDivPow2( iz, kVdbTotalLog2 );
		const uint64_t key = detail::packSigned3DKey( rx, ry, rz );
		if ( const auto it = rootMap_.find( key ); it != rootMap_.end() ) {
			return it->second;
		}
		const uint32_t idx = static_cast<uint32_t>( internals_.size() );
		InternalNode node{};
		node.originX = rx * static_cast<int32_t>( 1u << kVdbTotalLog2 );
		node.originY = ry * static_cast<int32_t>( 1u << kVdbTotalLog2 );
		node.originZ = rz * static_cast<int32_t>( 1u << kVdbTotalLog2 );
		node.leafIdx.fill( kInvalidIndex );
		internals_.push_back( node );
		rootMap_.emplace( key, idx );
		return idx;
	}

	[[nodiscard]] const InternalNode* findInternal( int32_t ix, int32_t iy, int32_t iz ) const noexcept {
		const int32_t rx = detail::floorDivPow2( ix, kVdbTotalLog2 );
		const int32_t ry = detail::floorDivPow2( iy, kVdbTotalLog2 );
		const int32_t rz = detail::floorDivPow2( iz, kVdbTotalLog2 );
		const uint64_t key = detail::packSigned3DKey( rx, ry, rz );
		const auto it = rootMap_.find( key );
		return ( it == rootMap_.end() ) ? nullptr : &internals_[it->second];
	}

public:
	explicit SparseVdbGrid( float background = 0.0f, SparseVdbTransform xform = {} ) noexcept
		: background_( background ), transform_( xform ) {}

	[[nodiscard]] float background() const noexcept { return background_; }
	[[nodiscard]] const SparseVdbTransform& transform() const noexcept { return transform_; }
	void setTransform( SparseVdbTransform xform ) noexcept { transform_ = xform; }

	void setMetadata( std::string key, std::string value ) {
		for ( auto& kv : metadata_ ) {
			if ( kv.first == key ) {
				kv.second = std::move( value );
				return;
			}
		}
		metadata_.emplace_back( std::move( key ), std::move( value ) );
	}

	[[nodiscard]] std::optional<std::string_view> getMetadata( std::string_view key ) const noexcept {
		for ( const auto& kv : metadata_ ) {
			if ( kv.first == key ) {
				return kv.second;
			}
		}
		return std::nullopt;
	}

	[[nodiscard]] const std::vector<std::pair<std::string, std::string>>& metadata() const noexcept {
		return metadata_;
	}

	[[nodiscard]] const std::vector<InternalNode>& internalNodes() const noexcept { return internals_; }
	[[nodiscard]] const std::vector<LeafNode>& leafNodes() const noexcept { return leaves_; }

	// Sets a uniform 8x8x8 active tile without allocating any leaf memory.
	bool setTileConstant( int32_t ix, int32_t iy, int32_t iz, float value ) {
		if ( !std::isfinite( value ) ) {
			return false;
		}
		const uint32_t intIdx = findOrCreateInternal( ix, iy, iz );
		InternalNode& in = internals_[intIdx];
		const uint32_t cx = detail::floorModPow2( ix, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t cy = detail::floorModPow2( iy, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t cz = detail::floorModPow2( iz, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t slot = InternalNode::childSlot( cx, cy, cz );
		if ( in.childKind[slot] == ChildKind::Leaf ) {
			recycleLeaf( in.leafIdx[slot] );
		}
		in.childKind[slot] = ChildKind::ConstantTile;
		in.tileVal[slot] = value;
		in.leafIdx[slot] = kInvalidIndex;
		return true;
	}

	bool setVoxel( int32_t ix, int32_t iy, int32_t iz, float value, uint32_t maxLeaves = 131072u ) {
		if ( !std::isfinite( value ) ) {
			return false;
		}
		const uint32_t intIdx = findOrCreateInternal( ix, iy, iz );
		InternalNode& in = internals_[intIdx];
		const uint32_t cx = detail::floorModPow2( ix, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t cy = detail::floorModPow2( iy, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t cz = detail::floorModPow2( iz, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t slot = InternalNode::childSlot( cx, cy, cz );

		uint32_t leafId = in.leafIdx[slot];
		if ( in.childKind[slot] != ChildKind::Leaf ) {
			const uint32_t liveLeaves = ( leaves_.size() >= freeLeaves_.size() )
											? static_cast<uint32_t>( leaves_.size() - freeLeaves_.size() )
											: 0u;
			if ( liveLeaves >= maxLeaves ) {
				return false;
			}
			const bool wasConstTile = ( in.childKind[slot] == ChildKind::ConstantTile );
			const float oldTileVal = in.tileVal[slot];
			if ( !freeLeaves_.empty() ) {
				leafId = freeLeaves_.back();
				freeLeaves_.pop_back();
				leaves_[leafId] = LeafNode{};
			} else {
				leafId = static_cast<uint32_t>( leaves_.size() );
				leaves_.emplace_back();
			}
			if ( wasConstTile ) {
				LeafNode& lf = leaves_[leafId];
				lf.activeMask.fill( 0xFFFFFFFFFFFFFFFFull );
				lf.activeValues.assign( kVdbLeafVoxelCount, oldTileVal );
				lf.rebuildPrefix();
			}
			in.childKind[slot] = ChildKind::Leaf;
			in.leafIdx[slot] = leafId;
		}

		const uint32_t lx = detail::floorModPow2( ix, kVdbLeafLog2 );
		const uint32_t ly = detail::floorModPow2( iy, kVdbLeafLog2 );
		const uint32_t lz = detail::floorModPow2( iz, kVdbLeafLog2 );
		leaves_[leafId].set( LeafNode::localIndex( lx, ly, lz ), value );
		return true;
	}

	bool deactivateVoxel( int32_t ix, int32_t iy, int32_t iz ) {
		const int32_t rx = detail::floorDivPow2( ix, kVdbTotalLog2 );
		const int32_t ry = detail::floorDivPow2( iy, kVdbTotalLog2 );
		const int32_t rz = detail::floorDivPow2( iz, kVdbTotalLog2 );
		const auto it = rootMap_.find( detail::packSigned3DKey( rx, ry, rz ) );
		if ( it == rootMap_.end() ) {
			return false;
		}
		InternalNode& in = internals_[it->second];
		const uint32_t cx = detail::floorModPow2( ix, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t cy = detail::floorModPow2( iy, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t cz = detail::floorModPow2( iz, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t slot = InternalNode::childSlot( cx, cy, cz );
		if ( in.childKind[slot] != ChildKind::Leaf ) {
			return false;
		}
		const uint32_t lx = detail::floorModPow2( ix, kVdbLeafLog2 );
		const uint32_t ly = detail::floorModPow2( iy, kVdbLeafLog2 );
		const uint32_t lz = detail::floorModPow2( iz, kVdbLeafLog2 );
		const uint32_t leafId = in.leafIdx[slot];
		LeafNode& lf = leaves_[leafId];
		const bool removed = lf.deactivate( LeafNode::localIndex( lx, ly, lz ) );
		if ( removed && lf.activeCount() == 0u ) {
			in.childKind[slot] = ChildKind::Background;
			in.leafIdx[slot] = kInvalidIndex;
			recycleLeaf( leafId );
		}
		return removed;
	}

	[[nodiscard]] bool isVoxelActive( int32_t ix, int32_t iy, int32_t iz ) const noexcept {
		const InternalNode* in = findInternal( ix, iy, iz );
		if ( !in ) {
			return false;
		}
		const uint32_t cx = detail::floorModPow2( ix, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t cy = detail::floorModPow2( iy, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t cz = detail::floorModPow2( iz, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t slot = InternalNode::childSlot( cx, cy, cz );
		if ( in->childKind[slot] == ChildKind::ConstantTile ) {
			return true;
		}
		if ( in->childKind[slot] == ChildKind::Leaf ) {
			const uint32_t lx = detail::floorModPow2( ix, kVdbLeafLog2 );
			const uint32_t ly = detail::floorModPow2( iy, kVdbLeafLog2 );
			const uint32_t lz = detail::floorModPow2( iz, kVdbLeafLog2 );
			return leaves_[in->leafIdx[slot]].isActive( LeafNode::localIndex( lx, ly, lz ) );
		}
		return false;
	}

	[[nodiscard]] float getVoxel( int32_t ix, int32_t iy, int32_t iz ) const noexcept {
		const InternalNode* in = findInternal( ix, iy, iz );
		if ( !in ) {
			return background_;
		}
		const uint32_t cx = detail::floorModPow2( ix, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t cy = detail::floorModPow2( iy, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t cz = detail::floorModPow2( iz, kVdbTotalLog2 ) >> kVdbLeafLog2;
		const uint32_t slot = InternalNode::childSlot( cx, cy, cz );
		if ( in->childKind[slot] == ChildKind::ConstantTile ) {
			return in->tileVal[slot];
		}
		if ( in->childKind[slot] == ChildKind::Leaf ) {
			const uint32_t lx = detail::floorModPow2( ix, kVdbLeafLog2 );
			const uint32_t ly = detail::floorModPow2( iy, kVdbLeafLog2 );
			const uint32_t lz = detail::floorModPow2( iz, kVdbLeafLog2 );
			return leaves_[in->leafIdx[slot]].get( LeafNode::localIndex( lx, ly, lz ), background_ );
		}
		return background_;
	}

	[[nodiscard]] Vec3f worldToIndex( Vec3f worldM ) const noexcept {
		return Vec3f{ ( worldM.x - transform_.originWorldM.x ) / std::max( transform_.voxelSizeM.x, 1.0e-6f ),
					  ( worldM.y - transform_.originWorldM.y ) / std::max( transform_.voxelSizeM.y, 1.0e-6f ),
					  ( worldM.z - transform_.originWorldM.z ) / std::max( transform_.voxelSizeM.z, 1.0e-6f ) };
	}

	[[nodiscard]] Vec3f indexToWorld( Vec3f indexCoord ) const noexcept {
		return Vec3f{ transform_.originWorldM.x + indexCoord.x * transform_.voxelSizeM.x,
					  transform_.originWorldM.y + indexCoord.y * transform_.voxelSizeM.y,
					  transform_.originWorldM.z + indexCoord.z * transform_.voxelSizeM.z };
	}

	[[nodiscard]] float sampleWorldNearest( Vec3f worldM ) const noexcept {
		if ( !detail::isFiniteVec3( worldM ) ) {
			return background_;
		}
		const Vec3f idx = worldToIndex( worldM );
		if ( !detail::isFiniteVec3( idx ) ) {
			return background_;
		}
		return getVoxel( detail::safeFloorToInt32( static_cast<double>( idx.x ) + 0.5 ),
						 detail::safeFloorToInt32( static_cast<double>( idx.y ) + 0.5 ),
						 detail::safeFloorToInt32( static_cast<double>( idx.z ) + 0.5 ) );
	}

	[[nodiscard]] float sampleWorldTrilinear( Vec3f worldM ) const noexcept {
		if ( !detail::isFiniteVec3( worldM ) ) {
			return background_;
		}
		const Vec3f idx = worldToIndex( worldM );
		if ( !detail::isFiniteVec3( idx ) ) {
			return background_;
		}
		const float cx = std::clamp( idx.x, -detail::kSafeInt32CoordLimitF, detail::kSafeInt32CoordLimitF );
		const float cy = std::clamp( idx.y, -detail::kSafeInt32CoordLimitF, detail::kSafeInt32CoordLimitF );
		const float cz = std::clamp( idx.z, -detail::kSafeInt32CoordLimitF, detail::kSafeInt32CoordLimitF );
		const int32_t x0 = static_cast<int32_t>( std::floor( cx ) );
		const int32_t y0 = static_cast<int32_t>( std::floor( cy ) );
		const int32_t z0 = static_cast<int32_t>( std::floor( cz ) );
		const float fx = std::clamp( cx - static_cast<float>( x0 ), 0.0f, 1.0f );
		const float fy = std::clamp( cy - static_cast<float>( y0 ), 0.0f, 1.0f );
		const float fz = std::clamp( cz - static_cast<float>( z0 ), 0.0f, 1.0f );

		const float c000 = getVoxel( x0, y0, z0 );
		const float c100 = getVoxel( x0 + 1, y0, z0 );
		const float c010 = getVoxel( x0, y0 + 1, z0 );
		const float c110 = getVoxel( x0 + 1, y0 + 1, z0 );
		const float c001 = getVoxel( x0, y0, z0 + 1 );
		const float c101 = getVoxel( x0 + 1, y0, z0 + 1 );
		const float c011 = getVoxel( x0, y0 + 1, z0 + 1 );
		const float c111 = getVoxel( x0 + 1, y0 + 1, z0 + 1 );

		const float c00 = c000 + ( c100 - c000 ) * fx;
		const float c10 = c010 + ( c110 - c010 ) * fx;
		const float c01 = c001 + ( c101 - c001 ) * fx;
		const float c11 = c011 + ( c111 - c011 ) * fx;
		const float c0 = c00 + ( c10 - c00 ) * fy;
		const float c1 = c01 + ( c11 - c01 ) * fy;
		return c0 + ( c1 - c0 ) * fz;
	}

	void compact() {
		std::vector<LeafNode> compactedLeaves;
		compactedLeaves.reserve( leaves_.size() );
		for ( InternalNode& in : internals_ ) {
			for ( uint32_t s = 0u; s < kVdbInternalChildCount; ++s ) {
				if ( in.childKind[s] == ChildKind::Leaf && in.leafIdx[s] < leaves_.size() ) {
					LeafNode lf = std::move( leaves_[in.leafIdx[s]] );
					if ( lf.activeCount() == 0u ) {
						in.childKind[s] = ChildKind::Background;
						in.leafIdx[s] = kInvalidIndex;
					} else {
						lf.activeValues.shrink_to_fit();
						in.leafIdx[s] = static_cast<uint32_t>( compactedLeaves.size() );
						compactedLeaves.push_back( std::move( lf ) );
					}
				}
			}
		}
		leaves_ = std::move( compactedLeaves );
		leaves_.shrink_to_fit();
		freeLeaves_.clear();
		freeLeaves_.shrink_to_fit();
	}

	[[nodiscard]] uint64_t activeVoxelCount() const noexcept {
		uint64_t total = 0ull;
		for ( const InternalNode& in : internals_ ) {
			for ( uint32_t s = 0u; s < kVdbInternalChildCount; ++s ) {
				if ( in.childKind[s] == ChildKind::ConstantTile ) {
					total += kVdbLeafVoxelCount;
				} else if ( in.childKind[s] == ChildKind::Leaf && in.leafIdx[s] < leaves_.size() ) {
					total += leaves_[in.leafIdx[s]].activeCount();
				}
			}
		}
		return total;
	}

	[[nodiscard]] uint32_t constantTileCount() const noexcept {
		uint32_t cnt = 0u;
		for ( const InternalNode& in : internals_ ) {
			for ( uint32_t s = 0u; s < kVdbInternalChildCount; ++s ) {
				if ( in.childKind[s] == ChildKind::ConstantTile ) {
					++cnt;
				}
			}
		}
		return cnt;
	}

	[[nodiscard]] uint32_t leafCount() const noexcept {
		return ( leaves_.size() >= freeLeaves_.size() )
				   ? static_cast<uint32_t>( leaves_.size() - freeLeaves_.size() )
				   : 0u;
	}
	[[nodiscard]] uint32_t internalNodeCount() const noexcept {
		return static_cast<uint32_t>( internals_.size() );
	}

	[[nodiscard]] size_t memoryUsageBytes() const noexcept {
		size_t bytes = sizeof( SparseVdbGrid );
		bytes += internals_.size() * sizeof( InternalNode );
		for ( const LeafNode& lf : leaves_ ) {
			bytes += lf.memoryBytes();
		}
		bytes += freeLeaves_.capacity() * sizeof( uint32_t );
		bytes += rootMap_.size() * ( sizeof( uint64_t ) + sizeof( uint32_t ) + 16u );
		return bytes;
	}

	[[nodiscard]] static constexpr size_t denseEquivalentBytes( uint32_t dimX, uint32_t dimY,
																uint32_t dimZ ) noexcept {
		return static_cast<size_t>( dimX ) * static_cast<size_t>( dimY ) * static_cast<size_t>( dimZ ) *
			   sizeof( float );
	}

	void emplaceInternalForDeserialize( InternalNode node ) {
		const int32_t rx = detail::floorDivPow2( node.originX, kVdbTotalLog2 );
		const int32_t ry = detail::floorDivPow2( node.originY, kVdbTotalLog2 );
		const int32_t rz = detail::floorDivPow2( node.originZ, kVdbTotalLog2 );
		const uint32_t idx = static_cast<uint32_t>( internals_.size() );
		internals_.push_back( node );
		rootMap_.emplace( detail::packSigned3DKey( rx, ry, rz ), idx );
	}

	void emplaceLeafForDeserialize( LeafNode leaf ) { leaves_.push_back( std::move( leaf ) ); }
};

[[nodiscard]] inline AssetIoResult<std::vector<uint8_t>>
exportSparseVdbBinary( const SparseVdbGrid& grid, const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( !cfg.enabled ) {
		return assetErr<std::vector<uint8_t>>( AssetIoError::Disabled, "subsystem disabled in config" );
	}
	if ( grid.leafCount() > cfg.assets.vdbMaxLeafNodes ) {
		return assetErr<std::vector<uint8_t>>( AssetIoError::BudgetExceeded,
											   "sparse VDB leaf count exceeds vdb_max_leaf_nodes" );
	}

	// Build dense live-leaf remapping so recycled free-list slots are omitted from serialized output.
	const auto& allLeaves = grid.leafNodes();
	std::vector<uint32_t> leafRemap( allLeaves.size(), kInvalidIndex );
	std::vector<uint32_t> exportLeafIndices;
	exportLeafIndices.reserve( grid.leafCount() );
	for ( const SparseVdbGrid::InternalNode& in : grid.internalNodes() ) {
		for ( uint32_t s = 0u; s < kVdbInternalChildCount; ++s ) {
			if ( in.childKind[s] == SparseVdbGrid::ChildKind::Leaf && in.leafIdx[s] < allLeaves.size() ) {
				const uint32_t oldIdx = in.leafIdx[s];
				if ( leafRemap[oldIdx] == kInvalidIndex ) {
					leafRemap[oldIdx] = static_cast<uint32_t>( exportLeafIndices.size() );
					exportLeafIndices.push_back( oldIdx );
				}
			}
		}
	}
	if ( exportLeafIndices.size() > cfg.assets.vdbMaxLeafNodes ) {
		return assetErr<std::vector<uint8_t>>( AssetIoError::BudgetExceeded,
											   "sparse VDB leaf count exceeds vdb_max_leaf_nodes" );
	}

	std::vector<uint8_t> payload;
	// Metadata
	for ( const auto& kv : grid.metadata() ) {
		const uint32_t kLen = static_cast<uint32_t>( kv.first.size() );
		const uint32_t vLen = static_cast<uint32_t>( kv.second.size() );
		detail::appendPodBytes( payload, kLen );
		payload.insert( payload.end(), kv.first.begin(), kv.first.end() );
		detail::appendPodBytes( payload, vLen );
		payload.insert( payload.end(), kv.second.begin(), kv.second.end() );
	}

	// Internal nodes
	for ( const SparseVdbGrid::InternalNode& in : grid.internalNodes() ) {
		detail::appendPodBytes( payload, in.originX );
		detail::appendPodBytes( payload, in.originY );
		detail::appendPodBytes( payload, in.originZ );
		for ( uint32_t s = 0u; s < kVdbInternalChildCount; ++s ) {
			const uint8_t kind = static_cast<uint8_t>( in.childKind[s] );
			detail::appendPodBytes( payload, kind );
			if ( in.childKind[s] == SparseVdbGrid::ChildKind::ConstantTile ) {
				detail::appendPodBytes( payload, in.tileVal[s] );
			} else if ( in.childKind[s] == SparseVdbGrid::ChildKind::Leaf ) {
				const uint32_t remapped =
					( in.leafIdx[s] < leafRemap.size() ) ? leafRemap[in.leafIdx[s]] : kInvalidIndex;
				detail::appendPodBytes( payload, remapped );
			}
		}
	}

	// Leaf nodes (compact active bitmask + active values only)
	for ( const uint32_t oldIdx : exportLeafIndices ) {
		const SparseVdbGrid::LeafNode& lf = allLeaves[oldIdx];
		for ( const uint64_t w : lf.activeMask ) {
			detail::appendPodBytes( payload, w );
		}
		for ( const float v : lf.activeValues ) {
			detail::appendPodBytes( payload, v );
		}
	}

	SparseVdbBinaryHeader hdr{};
	hdr.magic = kVdbBinaryMagic;
	hdr.version = kVdbBinaryVersion;
	hdr.backgroundValue = grid.background();
	hdr.transform = grid.transform();
	hdr.metadataCount = static_cast<uint32_t>( grid.metadata().size() );
	hdr.internalNodeCount = grid.internalNodeCount();
	hdr.leafNodeCount = static_cast<uint32_t>( exportLeafIndices.size() );
	hdr.payloadCrc32 = detail::crc32Compute( payload );

	std::vector<uint8_t> out;
	out.reserve( sizeof( SparseVdbBinaryHeader ) + payload.size() );
	detail::appendPodBytes( out, hdr );
	out.insert( out.end(), payload.begin(), payload.end() );
	return assetOk<std::vector<uint8_t>>( std::move( out ) );
}

[[nodiscard]] inline AssetIoResult<SparseVdbGrid>
parseSparseVdbBinary( std::span<const uint8_t> bytes,
					  const MultiDomainGraphsOpenAssetsAndTelemetryConfig& cfg ) {
	if ( !cfg.enabled ) {
		return assetErr<SparseVdbGrid>( AssetIoError::Disabled, "subsystem disabled in config" );
	}
	size_t cursor = 0u;
	SparseVdbBinaryHeader hdr{};
	if ( !detail::readPodBytes( bytes, cursor, hdr ) ) {
		return assetErr<SparseVdbGrid>( AssetIoError::TruncatedBuffer, "truncated sparse VDB header" );
	}
	if ( hdr.magic != kVdbBinaryMagic ) {
		return assetErr<SparseVdbGrid>( AssetIoError::InvalidHeader, "invalid sparse VDB magic" );
	}
	if ( hdr.version != kVdbBinaryVersion ) {
		return assetErr<SparseVdbGrid>( AssetIoError::UnsupportedVersion, "unsupported sparse VDB version" );
	}
	if ( !std::isfinite( hdr.backgroundValue ) || !detail::isFiniteVec3( hdr.transform.voxelSizeM ) ||
		 !detail::isFiniteVec3( hdr.transform.originWorldM ) || hdr.transform.voxelSizeM.x <= 0.0f ||
		 hdr.transform.voxelSizeM.y <= 0.0f || hdr.transform.voxelSizeM.z <= 0.0f ) {
		return assetErr<SparseVdbGrid>( AssetIoError::NonFiniteValue,
										"invalid sparse VDB transform/background" );
	}
	if ( hdr.leafNodeCount > cfg.assets.vdbMaxLeafNodes ) {
		return assetErr<SparseVdbGrid>( AssetIoError::BudgetExceeded,
										"sparse VDB leaf count exceeds vdb_max_leaf_nodes" );
	}

	const std::span<const uint8_t> payload = bytes.subspan( cursor );
	if ( detail::crc32Compute( payload ) != hdr.payloadCrc32 ) {
		return assetErr<SparseVdbGrid>( AssetIoError::ChecksumMismatch, "sparse VDB CRC32 checksum mismatch" );
	}

	SparseVdbGrid grid( hdr.backgroundValue, hdr.transform );

	// Metadata
	for ( uint32_t m = 0u; m < hdr.metadataCount; ++m ) {
		uint32_t kLen = 0u;
		if ( !detail::readPodBytes( bytes, cursor, kLen ) || kLen > ( bytes.size() - cursor ) ) {
			return assetErr<SparseVdbGrid>( AssetIoError::TruncatedBuffer, "truncated VDB metadata key" );
		}
		std::string key( reinterpret_cast<const char*>( bytes.data() + cursor ), kLen );
		cursor += kLen;
		uint32_t vLen = 0u;
		if ( !detail::readPodBytes( bytes, cursor, vLen ) || vLen > ( bytes.size() - cursor ) ) {
			return assetErr<SparseVdbGrid>( AssetIoError::TruncatedBuffer, "truncated VDB metadata value" );
		}
		std::string val( reinterpret_cast<const char*>( bytes.data() + cursor ), vLen );
		cursor += vLen;
		grid.setMetadata( std::move( key ), std::move( val ) );
	}

	// Internal nodes
	for ( uint32_t i = 0u; i < hdr.internalNodeCount; ++i ) {
		SparseVdbGrid::InternalNode in{};
		in.leafIdx.fill( kInvalidIndex );
		if ( !detail::readPodBytes( bytes, cursor, in.originX ) ||
			 !detail::readPodBytes( bytes, cursor, in.originY ) ||
			 !detail::readPodBytes( bytes, cursor, in.originZ ) ) {
			return assetErr<SparseVdbGrid>( AssetIoError::TruncatedBuffer, "truncated VDB internal origin" );
		}
		for ( uint32_t s = 0u; s < kVdbInternalChildCount; ++s ) {
			uint8_t kind = 0u;
			if ( !detail::readPodBytes( bytes, cursor, kind ) ) {
				return assetErr<SparseVdbGrid>( AssetIoError::TruncatedBuffer, "truncated VDB child kind" );
			}
			if ( kind == static_cast<uint8_t>( SparseVdbGrid::ChildKind::ConstantTile ) ) {
				in.childKind[s] = SparseVdbGrid::ChildKind::ConstantTile;
				if ( !detail::readPodBytes( bytes, cursor, in.tileVal[s] ) ||
					 !std::isfinite( in.tileVal[s] ) ) {
					return assetErr<SparseVdbGrid>( AssetIoError::NonFiniteValue,
													"invalid VDB constant tile value" );
				}
			} else if ( kind == static_cast<uint8_t>( SparseVdbGrid::ChildKind::Leaf ) ) {
				in.childKind[s] = SparseVdbGrid::ChildKind::Leaf;
				if ( !detail::readPodBytes( bytes, cursor, in.leafIdx[s] ) ||
					 in.leafIdx[s] >= hdr.leafNodeCount ) {
					return assetErr<SparseVdbGrid>( AssetIoError::OutOfBoundsAccessor,
													"VDB leaf index out of range" );
				}
			} else if ( kind == static_cast<uint8_t>( SparseVdbGrid::ChildKind::Background ) ) {
				in.childKind[s] = SparseVdbGrid::ChildKind::Background;
			} else {
				return assetErr<SparseVdbGrid>( AssetIoError::MalformedSyntax, "unknown VDB child kind" );
			}
		}
		grid.emplaceInternalForDeserialize( in );
	}

	// Leaf nodes
	for ( uint32_t li = 0u; li < hdr.leafNodeCount; ++li ) {
		SparseVdbGrid::LeafNode lf{};
		uint32_t popTotal = 0u;
		for ( uint32_t w = 0u; w < kVdbLeafMaskWords; ++w ) {
			if ( !detail::readPodBytes( bytes, cursor, lf.activeMask[w] ) ) {
				return assetErr<SparseVdbGrid>( AssetIoError::TruncatedBuffer, "truncated VDB leaf bitmask" );
			}
			popTotal += static_cast<uint32_t>( std::popcount( lf.activeMask[w] ) );
		}
		lf.rebuildPrefix();
		lf.activeValues.resize( popTotal );
		for ( uint32_t k = 0u; k < popTotal; ++k ) {
			if ( !detail::readPodBytes( bytes, cursor, lf.activeValues[k] ) ||
				 !std::isfinite( lf.activeValues[k] ) ) {
				return assetErr<SparseVdbGrid>( AssetIoError::NonFiniteValue, "invalid VDB voxel float" );
			}
		}
		grid.emplaceLeafForDeserialize( std::move( lf ) );
	}

	return assetOk<SparseVdbGrid>( std::move( grid ) );
}

// ============================================================================
// 3. Fleet-Scale HDR Latency Histogram, 2D/3D Spatial Heatmap & Regression
// ============================================================================

class HdrLatencyHistogram {
	// Config permits hdr_min_us in [0.001, 1e8] and hdr_max_us in [0.01, 1e10],
	// spanning up to log2(1e13) = 43.19 -> 44 octaves; 48 octaves covers the entire valid range.
	static constexpr uint32_t kMaxSupportedHdrOctaves = 48u;
	static constexpr uint32_t kMaxSupportedHdrBins = ( 1u << kMaxHdrSubBucketBits ) * kMaxSupportedHdrOctaves;

	double minUs_ = 10.0;
	double maxUs_ = 1000000.0;
	uint32_t subBucketBits_ = 4u;
	uint32_t subBucketsPerOctave_ = 16u;
	uint32_t numOctaves_ = 17u;
	uint32_t activeBins_ = 272u;

	uint64_t totalCount_ = 0ull;
	uint64_t invalidCount_ = 0ull;
	double sumUs_ = 0.0;
	double minObservedUs_ = std::numeric_limits<double>::max();
	double maxObservedUs_ = 0.0;
	std::array<uint64_t, kMaxSupportedHdrBins> bins_{};

	[[nodiscard]] uint32_t binIndexFor( double clampedUs ) const noexcept {
		const double ratio = std::max( clampedUs / minUs_, 1.0 );
		const double lg = std::log2( ratio );
		const double clampedOct =
			std::isfinite( lg ) ? std::clamp( std::floor( lg ), 0.0, static_cast<double>( numOctaves_ - 1u ) )
								: 0.0;
		const uint32_t octave = std::min( static_cast<uint32_t>( clampedOct ), numOctaves_ - 1u );
		const double octLo = minUs_ * std::ldexp( 1.0, static_cast<int>( octave ) );
		const double frac = ( clampedUs - octLo ) / std::max( octLo, 1.0e-12 );
		const double scaledSub = frac * static_cast<double>( subBucketsPerOctave_ );
		const double clampedSub =
			std::isfinite( scaledSub )
				? std::clamp( std::floor( scaledSub ), 0.0, static_cast<double>( subBucketsPerOctave_ - 1u ) )
				: 0.0;
		const uint32_t sub = std::min( static_cast<uint32_t>( clampedSub ), subBucketsPerOctave_ - 1u );
		return std::min( octave * subBucketsPerOctave_ + sub, activeBins_ - 1u );
	}

public:
	HdrLatencyHistogram() noexcept { configure( 10.0, 1000000.0, 4u ); }

	void configure( double minUs, double maxUs, uint32_t subBucketBits ) noexcept {
		minUs_ = ( std::isfinite( minUs ) && minUs > 0.0 ) ? minUs : 10.0;
		maxUs_ = ( std::isfinite( maxUs ) && maxUs > minUs_ ) ? maxUs : ( minUs_ * 100000.0 );
		subBucketBits_ = std::clamp( subBucketBits, 2u, kMaxHdrSubBucketBits );
		subBucketsPerOctave_ = 1u << subBucketBits_;
		const double octs = std::ceil( std::log2( maxUs_ / minUs_ ) );
		const uint32_t clampedOcts =
			( std::isfinite( octs ) && octs >= 1.0 )
				? static_cast<uint32_t>( std::min( octs, static_cast<double>( kMaxSupportedHdrOctaves ) ) )
				: 1u;
		numOctaves_ = std::clamp( clampedOcts, 1u, kMaxSupportedHdrOctaves );
		activeBins_ = std::min( numOctaves_ * subBucketsPerOctave_, kMaxSupportedHdrBins );
		reset();
	}

	void reset() noexcept {
		totalCount_ = 0ull;
		invalidCount_ = 0ull;
		sumUs_ = 0.0;
		minObservedUs_ = std::numeric_limits<double>::max();
		maxObservedUs_ = 0.0;
		bins_.fill( 0ull );
	}

	// Zero heap allocations. Rejects NaN, Inf, and negative latencies.
	bool record( double latencyUs ) noexcept {
		if ( !std::isfinite( latencyUs ) || latencyUs < 0.0 ) {
			++invalidCount_;
			return false;
		}
		const double clamped = std::clamp( latencyUs, minUs_, maxUs_ );
		const uint32_t bin = binIndexFor( clamped );
		++bins_[bin];
		++totalCount_;
		sumUs_ += latencyUs;
		minObservedUs_ = std::min( minObservedUs_, latencyUs );
		maxObservedUs_ = std::max( maxObservedUs_, latencyUs );
		return true;
	}

	bool merge( const HdrLatencyHistogram& other ) noexcept {
		if ( other.activeBins_ != activeBins_ || other.subBucketBits_ != subBucketBits_ ||
			 std::fabs( other.minUs_ - minUs_ ) > 1.0e-9 ) {
			return false;
		}
		for ( uint32_t i = 0u; i < activeBins_; ++i ) {
			bins_[i] += other.bins_[i];
		}
		totalCount_ += other.totalCount_;
		invalidCount_ += other.invalidCount_;
		sumUs_ += other.sumUs_;
		if ( other.totalCount_ > 0ull ) {
			minObservedUs_ = std::min( minObservedUs_, other.minObservedUs_ );
			maxObservedUs_ = std::max( maxObservedUs_, other.maxObservedUs_ );
		}
		return true;
	}

	[[nodiscard]] double percentile( double pct ) const noexcept {
		if ( totalCount_ == 0ull || !std::isfinite( pct ) ) {
			return 0.0;
		}
		const double clampedPct = std::clamp( pct, 0.0, 100.0 );
		if ( clampedPct <= 0.0 ) {
			return minObservedUs_;
		}
		if ( clampedPct >= 100.0 ) {
			return maxObservedUs_;
		}
		const double targetRank = ( clampedPct / 100.0 ) * static_cast<double>( totalCount_ );
		uint64_t cum = 0ull;
		for ( uint32_t i = 0u; i < activeBins_; ++i ) {
			const uint64_t c = bins_[i];
			if ( c == 0ull ) {
				continue;
			}
			if ( static_cast<double>( cum + c ) >= targetRank ) {
				const uint32_t octave = i / subBucketsPerOctave_;
				const uint32_t sub = i % subBucketsPerOctave_;
				const double octLo = minUs_ * std::ldexp( 1.0, static_cast<int>( octave ) );
				const double step = octLo / static_cast<double>( subBucketsPerOctave_ );
				const double binLo = octLo + static_cast<double>( sub ) * step;
				const double binHi = binLo + step;
				const double frac = std::clamp(
					( targetRank - static_cast<double>( cum ) ) / static_cast<double>( c ), 0.0, 1.0 );
				return std::clamp( binLo + frac * ( binHi - binLo ), minObservedUs_, maxObservedUs_ );
			}
			cum += c;
		}
		return maxObservedUs_;
	}

	[[nodiscard]] HdrSummary computeSummary() const noexcept {
		HdrSummary s{};
		s.count = totalCount_;
		s.invalidCount = invalidCount_;
		if ( totalCount_ == 0ull ) {
			return s;
		}
		s.minUs = minObservedUs_;
		s.meanUs = sumUs_ / static_cast<double>( totalCount_ );
		s.p50Us = percentile( 50.0 );
		s.p95Us = percentile( 95.0 );
		s.p99Us = percentile( 99.0 );
		s.p999Us = percentile( 99.9 );
		s.maxUs = maxObservedUs_;
		return s;
	}
};

class SpatialHeatmapAggregator {
	bool enabled_ = false;
	bool use3D_ = false;
	MultiDomainGraphsOpenAssetsAndTelemetryConfig::TelemetryConfig cfg_{};
	std::vector<SpatialHeatmapCell> table_{};
	uint32_t tableMask_ = 0u;
	uint32_t activeCellCount_ = 0u;
	uint64_t droppedCellEvents_ = 0ull;
	HdrLatencyHistogram frameLatencyHist_{};

	[[nodiscard]] static uint64_t hashCellCoords( int32_t cx, int32_t cy, int32_t cz ) noexcept {
		uint64_t h = static_cast<uint64_t>( static_cast<uint32_t>( cx ) ) * 0x9E3779B185EBCA87ull;
		h ^= static_cast<uint64_t>( static_cast<uint32_t>( cy ) ) * 0xC2B2AE3D27D4EB4Full;
		h ^= static_cast<uint64_t>( static_cast<uint32_t>( cz ) ) * 0x165667B19E3779F9ull;
		h ^= h >> 33u;
		h *= 0xFF51AFD7ED558CCDull;
		h ^= h >> 33u;
		return h;
	}

	[[nodiscard]] SpatialHeatmapCell* findOrInsertCell( Vec3f worldPos ) noexcept {
		if ( !enabled_ || table_.empty() || !detail::isFiniteVec3( worldPos ) ) {
			return nullptr;
		}
		const double invCell = 1.0 / static_cast<double>( std::max( cfg_.heatmapCellSizeM, 0.1f ) );
		const int32_t cx = detail::safeFloorToInt32( static_cast<double>( worldPos.x ) * invCell );
		const int32_t cy = use3D_ ? detail::safeFloorToInt32( static_cast<double>( worldPos.y ) * invCell ) : 0;
		const int32_t cz = detail::safeFloorToInt32( static_cast<double>( worldPos.z ) * invCell );

		uint32_t slot = static_cast<uint32_t>( hashCellCoords( cx, cy, cz ) ) & tableMask_;
		const uint32_t cap = static_cast<uint32_t>( table_.size() );
		for ( uint32_t probe = 0u; probe < cap; ++probe ) {
			SpatialHeatmapCell& cell = table_[slot];
			if ( cell.occupied == 0u ) {
				if ( activeCellCount_ >= cfg_.heatmapMaxCells ) {
					++droppedCellEvents_;
					return nullptr;
				}
				cell = SpatialHeatmapCell{};
				cell.cellX = cx;
				cell.cellY = cy;
				cell.cellZ = cz;
				cell.occupied = 1u;
				++activeCellCount_;
				return &cell;
			}
			if ( cell.cellX == cx && cell.cellY == cy && cell.cellZ == cz ) {
				return &cell;
			}
			slot = ( slot + 1u ) & tableMask_;
		}
		++droppedCellEvents_;
		return nullptr;
	}

public:
	SpatialHeatmapAggregator() noexcept = default;

	void init( const MultiDomainGraphsOpenAssetsAndTelemetryConfig& fullCfg, bool use3D = false ) {
		cfg_ = fullCfg.telemetry;
		use3D_ = use3D;
		enabled_ = fullCfg.enabled;
		activeCellCount_ = 0u;
		droppedCellEvents_ = 0ull;
		frameLatencyHist_.configure( cfg_.hdrMinUs, cfg_.hdrMaxUs, cfg_.hdrSubBucketBits );
		if ( !enabled_ ) {
			table_.clear();
			tableMask_ = 0u;
			return;
		}
		// Power-of-two capacity at <= 50% load factor for fast linear probing and zero runtime allocs.
		uint64_t pow2 = 16ull;
		const uint64_t target = static_cast<uint64_t>( cfg_.heatmapMaxCells ) * 2ull;
		while ( pow2 < target && pow2 < ( 1ull << 24u ) ) {
			pow2 <<= 1u;
		}
		table_.assign( static_cast<size_t>( pow2 ), SpatialHeatmapCell{} );
		tableMask_ = static_cast<uint32_t>( pow2 - 1ull );
	}

	void reset() noexcept {
		for ( SpatialHeatmapCell& c : table_ ) {
			c = SpatialHeatmapCell{};
		}
		activeCellCount_ = 0u;
		droppedCellEvents_ = 0ull;
		frameLatencyHist_.reset();
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] uint32_t activeCellCount() const noexcept { return activeCellCount_; }
	[[nodiscard]] uint64_t droppedCellEvents() const noexcept { return droppedCellEvents_; }
	[[nodiscard]] const HdrLatencyHistogram& frameLatencyHistogram() const noexcept {
		return frameLatencyHist_;
	}

	// Zero heap allocations in steady state.
	bool recordFrameSample( Vec3f worldPos, float frameTimeMs, uint32_t drawCalls ) noexcept {
		if ( !enabled_ || !std::isfinite( frameTimeMs ) || frameTimeMs < 0.0f ) {
			return false;
		}
		(void)frameLatencyHist_.record( static_cast<double>( frameTimeMs ) * 1000.0 );
		SpatialHeatmapCell* cell = findOrInsertCell( worldPos );
		if ( !cell ) {
			return false;
		}
		++cell->frameSamples;
		cell->frameTimeMsSum += static_cast<double>( frameTimeMs );
		cell->frameTimeMsMax = std::max( cell->frameTimeMsMax, static_cast<double>( frameTimeMs ) );
		cell->drawCallSum += static_cast<uint64_t>( drawCalls );
		cell->drawCallMax = std::max( cell->drawCallMax, drawCalls );
		if ( drawCalls >= cfg_.hotspotDrawCallThreshold ) {
			++cell->drawCallSpikeCount;
		}
		return true;
	}

	bool recordPlayerDeath( Vec3f worldPos ) noexcept {
		SpatialHeatmapCell* cell = findOrInsertCell( worldPos );
		if ( !cell ) {
			return false;
		}
		++cell->deathCount;
		return true;
	}

	bool recordStuckPlayer( Vec3f worldPos ) noexcept {
		SpatialHeatmapCell* cell = findOrInsertCell( worldPos );
		if ( !cell ) {
			return false;
		}
		++cell->stuckPlayerCount;
		return true;
	}

	[[nodiscard]] std::vector<SpatialHeatmapCell> collectSortedCells() const {
		std::vector<SpatialHeatmapCell> cells;
		cells.reserve( activeCellCount_ );
		for ( const SpatialHeatmapCell& c : table_ ) {
			if ( c.occupied != 0u ) {
				cells.push_back( c );
			}
		}
		std::sort( cells.begin(), cells.end(), []( const SpatialHeatmapCell& a, const SpatialHeatmapCell& b ) {
			if ( a.cellX != b.cellX )
				return a.cellX < b.cellX;
			if ( a.cellY != b.cellY )
				return a.cellY < b.cellY;
			return a.cellZ < b.cellZ;
		} );
		return cells;
	}

	[[nodiscard]] std::vector<SpatialHotspot> detectHotspots() const {
		std::vector<SpatialHotspot> hotspots;
		for ( const SpatialHeatmapCell& c : table_ ) {
			if ( c.occupied == 0u ) {
				continue;
			}
			uint32_t flags = kHotspotNone;
			double severity = 0.0;
			const double meanMs = c.meanFrameTimeMs();
			if ( meanMs >= static_cast<double>( cfg_.hotspotFrameTimeMs ) ||
				 c.frameTimeMsMax >= static_cast<double>( cfg_.hotspotFrameTimeMs ) * 1.5 ) {
				flags |= kHotspotFrameTimeSpike;
				severity += ( meanMs / std::max( static_cast<double>( cfg_.hotspotFrameTimeMs ), 0.1 ) ) * 2.0;
			}
			if ( c.drawCallMax >= cfg_.hotspotDrawCallThreshold ) {
				flags |= kHotspotDrawCallSpike;
				severity += static_cast<double>( c.drawCallMax ) /
							std::max( static_cast<double>( cfg_.hotspotDrawCallThreshold ), 1.0 );
			}
			if ( c.deathCount >= cfg_.hotspotStuckEventsThreshold ) {
				flags |= kHotspotDeathCluster;
				severity += static_cast<double>( c.deathCount );
			}
			if ( c.stuckPlayerCount >= cfg_.hotspotStuckEventsThreshold ) {
				flags |= kHotspotStuckPlayerTrap;
				severity += static_cast<double>( c.stuckPlayerCount ) * 1.5;
			}
			if ( flags != kHotspotNone ) {
				SpatialHotspot hs{};
				hs.cellX = c.cellX;
				hs.cellY = c.cellY;
				hs.cellZ = c.cellZ;
				hs.flags = flags;
				hs.severityScore = severity;
				hs.meanFrameTimeMs = meanMs;
				hs.maxFrameTimeMs = c.frameTimeMsMax;
				hs.meanDrawCalls = c.meanDrawCalls();
				hs.maxDrawCalls = c.drawCallMax;
				hs.deathCount = c.deathCount;
				hs.stuckPlayerCount = c.stuckPlayerCount;
				hotspots.push_back( hs );
			}
		}
		std::sort( hotspots.begin(), hotspots.end(), []( const SpatialHotspot& a, const SpatialHotspot& b ) {
			if ( std::fabs( a.severityScore - b.severityScore ) > 1.0e-9 ) {
				return a.severityScore > b.severityScore;
			}
			if ( a.cellX != b.cellX )
				return a.cellX < b.cellX;
			if ( a.cellY != b.cellY )
				return a.cellY < b.cellY;
			return a.cellZ < b.cellZ;
		} );
		return hotspots;
	}

	[[nodiscard]] std::string exportJson() const {
		const HdrSummary hdr = frameLatencyHist_.computeSummary();
		const auto cells = collectSortedCells();
		const auto hotspots = detectHotspots();

		std::ostringstream oss;
		oss << "{\"schema_version\":1,\"cell_size_m\":" << detail::formatJsonNumber( cfg_.heatmapCellSizeM )
			<< ",\"use_3d\":" << ( use3D_ ? "true" : "false" ) << ",\"hdr_latency_us\":{\"count\":" << hdr.count
			<< ",\"min\":" << detail::formatJsonNumber( hdr.minUs )
			<< ",\"mean\":" << detail::formatJsonNumber( hdr.meanUs )
			<< ",\"p50\":" << detail::formatJsonNumber( hdr.p50Us )
			<< ",\"p95\":" << detail::formatJsonNumber( hdr.p95Us )
			<< ",\"p99\":" << detail::formatJsonNumber( hdr.p99Us )
			<< ",\"p999\":" << detail::formatJsonNumber( hdr.p999Us )
			<< ",\"max\":" << detail::formatJsonNumber( hdr.maxUs ) << "},\"cells\":[";
		for ( size_t i = 0u; i < cells.size(); ++i ) {
			const SpatialHeatmapCell& c = cells[i];
			if ( i > 0u ) {
				oss << ",";
			}
			oss << "{\"x\":" << c.cellX << ",\"y\":" << c.cellY << ",\"z\":" << c.cellZ
				<< ",\"samples\":" << c.frameSamples
				<< ",\"mean_frame_ms\":" << detail::formatJsonNumber( c.meanFrameTimeMs() )
				<< ",\"max_frame_ms\":" << detail::formatJsonNumber( c.frameTimeMsMax )
				<< ",\"mean_draw_calls\":" << detail::formatJsonNumber( c.meanDrawCalls() )
				<< ",\"max_draw_calls\":" << c.drawCallMax << ",\"draw_call_spikes\":" << c.drawCallSpikeCount
				<< ",\"deaths\":" << c.deathCount << ",\"stuck_events\":" << c.stuckPlayerCount << "}";
		}
		oss << "],\"hotspots\":[";
		for ( size_t i = 0u; i < hotspots.size(); ++i ) {
			const SpatialHotspot& h = hotspots[i];
			if ( i > 0u ) {
				oss << ",";
			}
			oss << "{\"x\":" << h.cellX << ",\"y\":" << h.cellY << ",\"z\":" << h.cellZ
				<< ",\"flags\":" << h.flags << ",\"severity\":" << detail::formatJsonNumber( h.severityScore )
				<< ",\"mean_frame_ms\":" << detail::formatJsonNumber( h.meanFrameTimeMs )
				<< ",\"max_draw_calls\":" << h.maxDrawCalls << ",\"deaths\":" << h.deathCount
				<< ",\"stuck_events\":" << h.stuckPlayerCount << "}";
		}
		oss << "]}";
		return oss.str();
	}

	[[nodiscard]] std::string exportCsv() const {
		const auto cells = collectSortedCells();
		std::ostringstream oss;
		oss << "cell_x,cell_y,cell_z,samples,mean_frame_ms,max_frame_ms,mean_draw_calls,max_draw_calls,"
			   "draw_call_spikes,deaths,stuck_events\n";
		for ( const SpatialHeatmapCell& c : cells ) {
			oss << c.cellX << "," << c.cellY << "," << c.cellZ << "," << c.frameSamples << ","
				<< detail::formatJsonNumber( c.meanFrameTimeMs() ) << ","
				<< detail::formatJsonNumber( c.frameTimeMsMax ) << ","
				<< detail::formatJsonNumber( c.meanDrawCalls() ) << "," << c.drawCallMax << ","
				<< c.drawCallSpikeCount << "," << c.deathCount << "," << c.stuckPlayerCount << "\n";
		}
		return oss.str();
	}
};

struct BuildTelemetrySnapshot {
	std::string buildId{};
	HdrSummary frameTimeUs{};
	double meanDrawCalls = 0.0;
	uint32_t hotspotCount = 0u;
	uint32_t stuckEvents = 0u;
};

struct RegressionReport {
	bool sufficientSamples = false;
	bool regressed = false;
	double p95DeltaPct = 0.0;
	double p99DeltaPct = 0.0;
	double drawCallDeltaPct = 0.0;
	std::vector<RegressionAlert> alerts{};
};

[[nodiscard]] inline RegressionReport
detectBuildRegression( const BuildTelemetrySnapshot& baseline, const BuildTelemetrySnapshot& candidate,
					   const MultiDomainGraphsOpenAssetsAndTelemetryConfig::TelemetryConfig& cfg ) {
	RegressionReport rep{};
	if ( baseline.frameTimeUs.count < cfg.regressionMinSamples ||
		 candidate.frameTimeUs.count < cfg.regressionMinSamples ) {
		rep.sufficientSamples = false;
		return rep;
	}
	rep.sufficientSamples = true;

	auto pctIncrease = []( double base, double cand ) noexcept -> double {
		if ( !std::isfinite( base ) || !std::isfinite( cand ) || base <= 1.0e-9 ) {
			return 0.0;
		}
		return ( ( cand - base ) / base ) * 100.0;
	};

	rep.p95DeltaPct = pctIncrease( baseline.frameTimeUs.p95Us, candidate.frameTimeUs.p95Us );
	rep.p99DeltaPct = pctIncrease( baseline.frameTimeUs.p99Us, candidate.frameTimeUs.p99Us );
	rep.drawCallDeltaPct = pctIncrease( baseline.meanDrawCalls, candidate.meanDrawCalls );

	auto checkMetric = [&]( RegressionMetric metric, double baseVal, double candVal, double deltaPct,
							double threshPct ) {
		if ( deltaPct > threshPct ) {
			AlertSeverity sev =
				( deltaPct > threshPct * 2.0 ) ? AlertSeverity::Critical : AlertSeverity::Warning;
			rep.alerts.push_back( RegressionAlert{ metric, sev, baseVal, candVal, deltaPct, threshPct } );
			rep.regressed = true;
		}
	};

	checkMetric( RegressionMetric::FrameTimeP95, baseline.frameTimeUs.p95Us, candidate.frameTimeUs.p95Us,
				 rep.p95DeltaPct, cfg.regressionP95PctThreshold );
	checkMetric( RegressionMetric::FrameTimeP99, baseline.frameTimeUs.p99Us, candidate.frameTimeUs.p99Us,
				 rep.p99DeltaPct, cfg.regressionP99PctThreshold );
	checkMetric( RegressionMetric::MeanDrawCalls, baseline.meanDrawCalls, candidate.meanDrawCalls,
				 rep.drawCallDeltaPct, cfg.regressionDrawCallPctThreshold );

	if ( candidate.hotspotCount > baseline.hotspotCount ) {
		const double baseH = static_cast<double>( std::max( baseline.hotspotCount, 1u ) );
		const double deltaH =
			( static_cast<double>( candidate.hotspotCount - baseline.hotspotCount ) / baseH ) * 100.0;
		rep.alerts.push_back( RegressionAlert{ RegressionMetric::HotspotCount, AlertSeverity::Warning,
											   static_cast<double>( baseline.hotspotCount ),
											   static_cast<double>( candidate.hotspotCount ), deltaH, 0.0 } );
		rep.regressed = true;
	}
	return rep;
}

// ============================================================================
// 4. Composable Genre Starter Preset Packs (10 Distinct Genres)
// ============================================================================

struct GenreStarterPreset {
	GenreId id = GenreId::ActionRpgSoulslike;
	std::string key{};
	std::string displayName{};
	std::string description{};
	GenreRenderProfile render{};
	GenreSimulationProfile simulation{};
	GenreCameraProfile camera{};
	GenreInputAudioProfile inputAudio{};
	GenreTelemetryProfile telemetry{};
	uint32_t appliedOverlayCount = 0u;
};

struct GenrePresetOverlay {
	std::string overlayName{};
	std::optional<uint32_t> targetFps{};
	std::optional<float> renderScale{};
	std::optional<uint32_t> maxDrawCalls{};
	std::optional<bool> enableRayTracedGi{};
	std::optional<bool> enableVolumetricFog{};
	std::optional<bool> enableCelShading{};
	std::optional<bool> enableStereoXr{};
	std::optional<uint32_t> fixedSimHz{};
	std::optional<bool> enableRollbackNetcode{};
	std::optional<uint32_t> rollbackWindowFrames{};
	std::optional<float> verticalFovDeg{};
	std::optional<float> hotspotFrameTimeMs{};
	std::optional<float> heatmapCellSizeM{};
};

enum class PresetValidationError : uint8_t {
	None = 0u,
	NonFiniteValue = 1u,
	InvalidFrameRate = 2u,
	FrameBudgetMismatch = 3u,
	InvalidRenderScale = 4u,
	InvalidCameraPlanes = 5u,
	InvalidSimulationRate = 6u,
	InvalidRollbackConfig = 7u,
	InvalidXrFrameRate = 8u,
	OverlayLimitExceeded = 9u,
	EmptyIdentifier = 10u,
};

struct PresetDiagnostic {
	PresetValidationError code = PresetValidationError::None;
	std::string detail{};
};

template <class T> using PresetResult = engine::fx::Result<T, PresetDiagnostic>;

[[nodiscard]] inline PresetResult<bool> validateGenrePreset( const GenreStarterPreset& p ) {
	if ( p.key.empty() || p.displayName.empty() ) {
		return PresetResult<bool>::failure( PresetDiagnostic{ PresetValidationError::EmptyIdentifier,
															  "preset key/displayName must not be empty" } );
	}
	const bool allFinite =
		std::isfinite( p.render.frameBudgetMs ) && std::isfinite( p.render.renderScale ) &&
		std::isfinite( p.render.maxViewDistanceM ) && std::isfinite( p.simulation.streamingLookaheadM ) &&
		std::isfinite( p.camera.verticalFovDeg ) && std::isfinite( p.camera.nearPlaneM ) &&
		std::isfinite( p.camera.farPlaneM ) && std::isfinite( p.inputAudio.inputBufferMs ) &&
		std::isfinite( p.telemetry.hotspotFrameTimeMs ) && std::isfinite( p.telemetry.heatmapCellSizeM );
	if ( !allFinite ) {
		return PresetResult<bool>::failure( PresetDiagnostic{ PresetValidationError::NonFiniteValue,
															  "non-finite value in genre starter preset" } );
	}
	if ( p.render.targetFps < 15u || p.render.targetFps > 480u ) {
		return PresetResult<bool>::failure(
			PresetDiagnostic{ PresetValidationError::InvalidFrameRate, "targetFps outside [15, 480]" } );
	}
	const float idealBudgetMs = 1000.0f / static_cast<float>( p.render.targetFps );
	if ( p.render.frameBudgetMs <= 0.0f || p.render.frameBudgetMs > idealBudgetMs * 1.05f ) {
		return PresetResult<bool>::failure( PresetDiagnostic{
			PresetValidationError::FrameBudgetMismatch, "frameBudgetMs exceeds 1000/targetFps ceiling" } );
	}
	if ( p.render.renderScale < 0.25f || p.render.renderScale > 2.0f ) {
		return PresetResult<bool>::failure(
			PresetDiagnostic{ PresetValidationError::InvalidRenderScale, "renderScale outside [0.25, 2.0]" } );
	}
	if ( p.camera.nearPlaneM <= 0.0f || p.camera.farPlaneM <= p.camera.nearPlaneM ||
		 p.camera.verticalFovDeg < 10.0f || p.camera.verticalFovDeg > 140.0f ) {
		return PresetResult<bool>::failure( PresetDiagnostic{ PresetValidationError::InvalidCameraPlanes,
															  "invalid camera clip planes or FOV" } );
	}
	if ( p.simulation.fixedSimHz < 15u || p.simulation.fixedSimHz > 1000u || p.simulation.maxSubsteps == 0u ) {
		return PresetResult<bool>::failure( PresetDiagnostic{ PresetValidationError::InvalidSimulationRate,
															  "invalid fixedSimHz or maxSubsteps" } );
	}
	if ( p.simulation.enableRollbackNetcode &&
		 ( p.simulation.rollbackWindowFrames == 0u || p.simulation.rollbackWindowFrames > 32u ) ) {
		return PresetResult<bool>::failure(
			PresetDiagnostic{ PresetValidationError::InvalidRollbackConfig,
							  "rollback netcode requires window in [1, 32] frames" } );
	}
	if ( p.render.enableStereoXr && p.render.targetFps < 72u ) {
		return PresetResult<bool>::failure( PresetDiagnostic{
			PresetValidationError::InvalidXrFrameRate, "stereo XR presets require targetFps >= 72 Hz" } );
	}
	if ( p.telemetry.heatmapCellSizeM <= 0.0f || p.telemetry.hotspotFrameTimeMs <= 0.0f ) {
		return PresetResult<bool>::failure( PresetDiagnostic{ PresetValidationError::NonFiniteValue,
															  "telemetry thresholds must be positive" } );
	}
	return PresetResult<bool>::success( true );
}

[[nodiscard]] inline GenreStarterPreset getGenreStarterPreset( GenreId id ) {
	GenreStarterPreset p{};
	p.id = id;
	p.key = std::string( genreIdKey( id ) );

	switch ( id ) {
		case GenreId::ActionRpgSoulslike:
			p.displayName = "Action-RPG / Soulslike";
			p.description = "Deterministic 120 Hz melee combat sim, tight input buffering, moody GI & shadows.";
			p.render =
				GenreRenderProfile{ 60u, 16.6667f, 2800u, 1.0f, 1500.0f, true, true, false, false, true };
			p.simulation = GenreSimulationProfile{ 120u, 4u, 2048u, 250.0f, 0u, false, false, false };
			p.camera = GenreCameraProfile{ PresetCameraMode::ThirdPersonOrbit, 58.0f, 0.08f, 1800.0f };
			p.inputAudio = GenreInputAudioProfile{ 130.0f, 96u, true, true, true };
			p.telemetry = GenreTelemetryProfile{ 16.6667f, 2800u, 16.0f };
			break;

		case GenreId::TacticalFpsBallistics:
			p.displayName = "Tactical FPS / Ballistics";
			p.description =
				"120 fps low-latency competitive rendering with 128 Hz sub-frame ballistics & lag comp.";
			p.render =
				GenreRenderProfile{ 120u, 8.3333f, 2200u, 1.0f, 2500.0f, false, false, false, false, true };
			p.simulation = GenreSimulationProfile{ 128u, 4u, 4096u, 350.0f, 6u, true, false, true };
			p.camera = GenreCameraProfile{ PresetCameraMode::FirstPerson, 74.0f, 0.05f, 3000.0f };
			p.inputAudio = GenreInputAudioProfile{ 16.0f, 128u, true, true, true };
			p.telemetry = GenreTelemetryProfile{ 8.3333f, 2200u, 12.0f };
			break;

		case GenreId::OpenWorldRacing:
			p.displayName = "Open-World Racing";
			p.description = "240 Hz tire/suspension physics, aggressive streaming lookahead, high-speed TAA.";
			p.render =
				GenreRenderProfile{ 60u, 16.6667f, 3200u, 1.0f, 6000.0f, false, true, false, false, true };
			p.simulation = GenreSimulationProfile{ 240u, 8u, 4096u, 1200.0f, 0u, false, true, false };
			p.camera = GenreCameraProfile{ PresetCameraMode::ChaseCockpit, 68.0f, 0.1f, 8000.0f };
			p.inputAudio = GenreInputAudioProfile{ 30.0f, 96u, true, false, true };
			p.telemetry = GenreTelemetryProfile{ 16.6667f, 3200u, 64.0f };
			break;

		case GenreId::FlightSpaceSim:
			p.displayName = "Flight / Space Sim";
			p.description = "64-bit origin-shifted planetary scale, volumetric atmosphere, 6-DOF cockpit.";
			p.render =
				GenreRenderProfile{ 60u, 16.6667f, 3000u, 1.0f, 150000.0f, false, true, false, false, true };
			p.simulation = GenreSimulationProfile{ 120u, 6u, 8192u, 25000.0f, 0u, false, true, false };
			p.camera = GenreCameraProfile{ PresetCameraMode::SixDofCockpit, 65.0f, 0.25f, 250000.0f };
			p.inputAudio = GenreInputAudioProfile{ 25.0f, 64u, true, false, true };
			p.telemetry = GenreTelemetryProfile{ 16.6667f, 3000u, 512.0f };
			break;

		case GenreId::CityBuilderRts:
			p.displayName = "City-Builder / RTS";
			p.description = "Massive GPU-instanced crowd/building scale with 30 Hz deterministic macro sim.";
			p.render =
				GenreRenderProfile{ 60u, 16.6667f, 4500u, 1.0f, 5000.0f, false, false, false, false, true };
			p.simulation = GenreSimulationProfile{ 30u, 2u, 131072u, 1500.0f, 0u, false, false, false };
			p.camera = GenreCameraProfile{ PresetCameraMode::TopDownRts, 42.0f, 1.0f, 6000.0f };
			p.inputAudio = GenreInputAudioProfile{ 50.0f, 64u, false, false, false };
			p.telemetry = GenreTelemetryProfile{ 16.6667f, 4500u, 32.0f };
			break;

		case GenreId::Cozy2dPlatformer:
			p.displayName = "Cozy 2D Platformer";
			p.description =
				"Crisp orthographic 2D camera, generous coyote/jump buffering, lightweight 120 fps budget.";
			p.render =
				GenreRenderProfile{ 120u, 8.3333f, 800u, 1.0f, 250.0f, false, false, false, false, false };
			p.simulation = GenreSimulationProfile{ 120u, 4u, 1024u, 80.0f, 0u, false, false, false };
			p.camera = GenreCameraProfile{ PresetCameraMode::Ortho2DSide, 45.0f, 0.1f, 400.0f };
			p.inputAudio = GenreInputAudioProfile{ 140.0f, 32u, true, false, true };
			p.telemetry = GenreTelemetryProfile{ 8.3333f, 800u, 8.0f };
			break;

		case GenreId::SurvivalHorror:
			p.displayName = "Survival Horror";
			p.description =
				"Dense volumetric fog, dynamic shadow cone, acoustic occlusion priority, deliberate pacing.";
			p.render = GenreRenderProfile{ 60u, 16.6667f, 2600u, 1.0f, 800.0f, true, true, false, false, true };
			p.simulation = GenreSimulationProfile{ 60u, 4u, 1024u, 160.0f, 0u, false, false, false };
			p.camera = GenreCameraProfile{ PresetCameraMode::OverShoulder, 52.0f, 0.06f, 1000.0f };
			p.inputAudio = GenreInputAudioProfile{ 80.0f, 128u, false, true, true };
			p.telemetry = GenreTelemetryProfile{ 16.6667f, 2600u, 8.0f };
			break;

		case GenreId::StylizedCelShadedAdventure:
			p.displayName = "Stylized Cel-Shaded Adventure";
			p.description =
				"Quantized cel-band lighting & crisp ink contours with vibrant open-terrain vistas.";
			p.render =
				GenreRenderProfile{ 60u, 16.6667f, 2400u, 1.0f, 4000.0f, false, true, true, false, true };
			p.simulation = GenreSimulationProfile{ 60u, 4u, 4096u, 600.0f, 0u, false, false, false };
			p.camera = GenreCameraProfile{ PresetCameraMode::ThirdPersonOrbit, 60.0f, 0.1f, 5000.0f };
			p.inputAudio = GenreInputAudioProfile{ 110.0f, 64u, false, true, true };
			p.telemetry = GenreTelemetryProfile{ 16.6667f, 2400u, 24.0f };
			break;

		case GenreId::FightingRollbackCompetitive:
			p.displayName = "Fighting / Rollback Competitive";
			p.description = "Locked 60 fps zero-jitter deterministic frame loop with 8-frame rollback netcode.";
			p.render =
				GenreRenderProfile{ 60u, 16.6667f, 1400u, 1.0f, 300.0f, false, false, false, false, false };
			p.simulation = GenreSimulationProfile{ 60u, 1u, 256u, 50.0f, 8u, true, false, false };
			p.camera = GenreCameraProfile{ PresetCameraMode::Side25DFighting, 38.0f, 0.1f, 500.0f };
			p.inputAudio = GenreInputAudioProfile{ 50.0f, 48u, true, false, true };
			p.telemetry = GenreTelemetryProfile{ 16.0f, 1400u, 4.0f };
			break;

		case GenreId::XrArchitecturalShowcase:
			p.displayName = "XR Architectural Showcase";
			p.description =
				"90 Hz stereo XR foveated rendering with path-traced GI and strict 11.1 ms frame budget.";
			p.render =
				GenreRenderProfile{ 90u, 11.1111f, 2000u, 1.0f, 1200.0f, true, false, false, true, true };
			p.simulation = GenreSimulationProfile{ 90u, 2u, 2048u, 120.0f, 0u, false, false, false };
			p.camera = GenreCameraProfile{ PresetCameraMode::StereoXr, 96.0f, 0.04f, 1500.0f };
			p.inputAudio = GenreInputAudioProfile{ 11.0f, 64u, true, true, true };
			p.telemetry = GenreTelemetryProfile{ 11.1111f, 2000u, 4.0f };
			break;
	}
	return p;
}

[[nodiscard]] inline std::array<GenreStarterPreset, kGenreStarterCount> getAllGenreStarterPresets() {
	return std::array<GenreStarterPreset, kGenreStarterCount>{
		getGenreStarterPreset( GenreId::ActionRpgSoulslike ),
		getGenreStarterPreset( GenreId::TacticalFpsBallistics ),
		getGenreStarterPreset( GenreId::OpenWorldRacing ),
		getGenreStarterPreset( GenreId::FlightSpaceSim ),
		getGenreStarterPreset( GenreId::CityBuilderRts ),
		getGenreStarterPreset( GenreId::Cozy2dPlatformer ),
		getGenreStarterPreset( GenreId::SurvivalHorror ),
		getGenreStarterPreset( GenreId::StylizedCelShadedAdventure ),
		getGenreStarterPreset( GenreId::FightingRollbackCompetitive ),
		getGenreStarterPreset( GenreId::XrArchitecturalShowcase ),
	};
}

[[nodiscard]] inline PresetResult<GenreStarterPreset>
composeGenrePreset( const GenreStarterPreset& base, std::span<const GenrePresetOverlay> overlays,
					const MultiDomainGraphsOpenAssetsAndTelemetryConfig::PresetsConfig& cfg ) {
	if ( overlays.size() > cfg.maxOverlayLayers ) {
		return PresetResult<GenreStarterPreset>::failure( PresetDiagnostic{
			PresetValidationError::OverlayLimitExceeded, "overlay stack exceeds max_overlay_layers" } );
	}
	GenreStarterPreset out = base;
	for ( const GenrePresetOverlay& ov : overlays ) {
		if ( ov.targetFps.has_value() ) {
			out.render.targetFps = *ov.targetFps;
			if ( out.render.targetFps > 0u ) {
				out.render.frameBudgetMs = 1000.0f / static_cast<float>( out.render.targetFps );
			}
		}
		if ( ov.renderScale.has_value() ) {
			out.render.renderScale = *ov.renderScale;
		}
		if ( ov.maxDrawCalls.has_value() ) {
			out.render.maxDrawCalls = *ov.maxDrawCalls;
		}
		if ( ov.enableRayTracedGi.has_value() ) {
			out.render.enableRayTracedGi = *ov.enableRayTracedGi;
		}
		if ( ov.enableVolumetricFog.has_value() ) {
			out.render.enableVolumetricFog = *ov.enableVolumetricFog;
		}
		if ( ov.enableCelShading.has_value() ) {
			out.render.enableCelShading = *ov.enableCelShading;
		}
		if ( ov.enableStereoXr.has_value() ) {
			out.render.enableStereoXr = *ov.enableStereoXr;
		}
		if ( ov.fixedSimHz.has_value() ) {
			out.simulation.fixedSimHz = *ov.fixedSimHz;
		}
		if ( ov.enableRollbackNetcode.has_value() ) {
			out.simulation.enableRollbackNetcode = *ov.enableRollbackNetcode;
		}
		if ( ov.rollbackWindowFrames.has_value() ) {
			out.simulation.rollbackWindowFrames = *ov.rollbackWindowFrames;
		}
		if ( ov.verticalFovDeg.has_value() ) {
			out.camera.verticalFovDeg = *ov.verticalFovDeg;
		}
		if ( ov.hotspotFrameTimeMs.has_value() ) {
			out.telemetry.hotspotFrameTimeMs = *ov.hotspotFrameTimeMs;
		}
		if ( ov.heatmapCellSizeM.has_value() ) {
			out.telemetry.heatmapCellSizeM = *ov.heatmapCellSizeM;
		}
		++out.appliedOverlayCount;
	}
	if ( cfg.enforceStrictValidation ) {
		auto valRes = validateGenrePreset( out );
		if ( !valRes ) {
			return PresetResult<GenreStarterPreset>::failure( std::move( valRes ).error() );
		}
	}
	return PresetResult<GenreStarterPreset>::success( std::move( out ) );
}

[[nodiscard]] inline std::string exportGenrePresetJson( const GenreStarterPreset& p ) {
	std::ostringstream oss;
	oss << "{\"schema_version\":1,\"key\":\"" << detail::escapeJsonString( p.key ) << "\",\"display_name\":\""
		<< detail::escapeJsonString( p.displayName ) << "\",\"description\":\""
		<< detail::escapeJsonString( p.description ) << "\",\"applied_overlays\":" << p.appliedOverlayCount
		<< ",\"render\":{\"target_fps\":" << p.render.targetFps
		<< ",\"frame_budget_ms\":" << detail::formatJsonNumber( p.render.frameBudgetMs )
		<< ",\"max_draw_calls\":" << p.render.maxDrawCalls
		<< ",\"render_scale\":" << detail::formatJsonNumber( p.render.renderScale )
		<< ",\"max_view_distance_m\":" << detail::formatJsonNumber( p.render.maxViewDistanceM )
		<< ",\"enable_ray_traced_gi\":" << ( p.render.enableRayTracedGi ? "true" : "false" )
		<< ",\"enable_volumetric_fog\":" << ( p.render.enableVolumetricFog ? "true" : "false" )
		<< ",\"enable_cel_shading\":" << ( p.render.enableCelShading ? "true" : "false" )
		<< ",\"enable_stereo_xr\":" << ( p.render.enableStereoXr ? "true" : "false" )
		<< ",\"enable_temporal_aa\":" << ( p.render.enableTemporalAa ? "true" : "false" )
		<< "},\"simulation\":{\"fixed_sim_hz\":" << p.simulation.fixedSimHz
		<< ",\"max_substeps\":" << p.simulation.maxSubsteps
		<< ",\"max_active_entities\":" << p.simulation.maxActiveEntities
		<< ",\"streaming_lookahead_m\":" << detail::formatJsonNumber( p.simulation.streamingLookaheadM )
		<< ",\"rollback_window_frames\":" << p.simulation.rollbackWindowFrames
		<< ",\"enable_rollback_netcode\":" << ( p.simulation.enableRollbackNetcode ? "true" : "false" )
		<< ",\"enable_large_world_origin_shift\":"
		<< ( p.simulation.enableLargeWorldOriginShift ? "true" : "false" )
		<< ",\"enable_subframe_ballistics\":" << ( p.simulation.enableSubframeBallistics ? "true" : "false" )
		<< "},\"camera\":{\"mode\":" << static_cast<uint32_t>( p.camera.mode )
		<< ",\"vertical_fov_deg\":" << detail::formatJsonNumber( p.camera.verticalFovDeg )
		<< ",\"near_plane_m\":" << detail::formatJsonNumber( p.camera.nearPlaneM )
		<< ",\"far_plane_m\":" << detail::formatJsonNumber( p.camera.farPlaneM )
		<< "},\"input_audio\":{\"input_buffer_ms\":" << detail::formatJsonNumber( p.inputAudio.inputBufferMs )
		<< ",\"max_audio_voices\":" << p.inputAudio.maxAudioVoices
		<< ",\"enable_subframe_input\":" << ( p.inputAudio.enableSubframeInput ? "true" : "false" )
		<< ",\"enable_acoustic_occlusion\":" << ( p.inputAudio.enableAcousticOcclusion ? "true" : "false" )
		<< ",\"enable_adaptive_haptics\":" << ( p.inputAudio.enableAdaptiveHaptics ? "true" : "false" )
		<< "},\"telemetry\":{\"hotspot_frame_time_ms\":"
		<< detail::formatJsonNumber( p.telemetry.hotspotFrameTimeMs )
		<< ",\"hotspot_draw_call_threshold\":" << p.telemetry.hotspotDrawCallThreshold
		<< ",\"heatmap_cell_size_m\":" << detail::formatJsonNumber( p.telemetry.heatmapCellSizeM ) << "}}";
	return oss.str();
}

} // namespace engine::tools::frontier

#endif // ORRA_ENGINE_TOOLS_FRONTIER_MULTI_DOMAIN_GRAPHS_OPEN_ASSETS_AND_TELEMETRY_HPP_INCLUDED
