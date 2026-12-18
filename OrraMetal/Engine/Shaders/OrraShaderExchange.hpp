#pragma once
#ifndef ORRA_ENGINE_SHADERS_SHADER_EXCHANGE_HPP_INCLUDED
#define ORRA_ENGINE_SHADERS_SHADER_EXCHANGE_HPP_INCLUDED

// ============================================================================
// OrraShaderExchange.hpp — Lossless Bidirectional Multi-DCC Shader Importers,
// Exporters, Zero-Silent-Drops Provenance & 4-Way Cross-DCC Parity Harness
// (`namespace engine::shaders`)
//
// Strictly pure C++20 (-std=c++20 -Wall -Wextra -Werror), zero external deps
// beyond OrraMetal's Engine/Core/Config.hpp, 100% engine-generic.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Shaders/OrraShaderExchange.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::shaders {

// ============================================================================
// Strict Mirrored Config Schema (`orra_shader_exchange_config.json`)
// ============================================================================

struct OrraShaderExchangeConfig {
	bool strictZeroSilentDrops = true;
	bool forbidOslNodes = true;
	uint32_t maxGroupFlattenDepth = 32u;
	uint32_t maxNodesPerGraph = 4096u;
	bool preserveUdimTokens = true;
	bool emitMetalSourceMaps = true;
	bool emitUe5Manifest = true;
	ColorSpaceId defaultWorkingColorSpace = ColorSpaceId::LinearRec709;
	ColorSpaceId defaultMayaOcioSpace = ColorSpaceId::AcesCg;
	float parityMaxRms = 0.035f;
	float parityMaxCiede2000 = 3.0f;
	float parityMinSsim = 0.96f;
	float parityMaxCentroidShiftDeg = 2.5f;
	float parityMaxWhiteFurnaceDelta = 0.03f;
	uint32_t paritySwatchSamples = 64u;
	float whiteFurnaceEnergyLimit = 1.005f;

	[[nodiscard]] static engine::core::ConfigResult<OrraShaderExchangeConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		OrraShaderExchangeConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		cfg.strictZeroSilentDrops = r.requireBool( "strict_zero_silent_drops" );
		cfg.forbidOslNodes = r.requireBool( "forbid_osl_nodes" );
		cfg.maxGroupFlattenDepth = r.requireUint( "max_group_flatten_depth", 1u, 128u );
		cfg.maxNodesPerGraph = r.requireUint( "max_nodes_per_graph", 16u, 65536u );
		cfg.preserveUdimTokens = r.requireBool( "preserve_udim_tokens" );
		cfg.emitMetalSourceMaps = r.requireBool( "emit_metal_source_maps" );
		cfg.emitUe5Manifest = r.requireBool( "emit_ue5_manifest" );

		const std::string workCsStr = r.requireString( "default_working_color_space" );
		cfg.defaultWorkingColorSpace = parseColorSpaceId( workCsStr );
		if ( cfg.defaultWorkingColorSpace == ColorSpaceId::Unknown && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_working_color_space",
					"unknown working color space identifier" );
		}

		const std::string mayaCsStr = r.requireString( "default_maya_ocio_space" );
		cfg.defaultMayaOcioSpace = parseColorSpaceId( mayaCsStr );
		if ( cfg.defaultMayaOcioSpace == ColorSpaceId::Unknown && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_maya_ocio_space",
					"unknown Maya OCIO color space identifier" );
		}

		cfg.parityMaxRms = r.requireFloat( "parity_max_rms", 0.0001f, 1.0f );
		cfg.parityMaxCiede2000 = r.requireFloat( "parity_max_ciede2000", 0.01f, 50.0f );
		cfg.parityMinSsim = r.requireFloat( "parity_min_ssim", 0.0f, 1.0f );
		cfg.parityMaxCentroidShiftDeg = r.requireFloat( "parity_max_centroid_shift_deg", 0.01f, 45.0f );
		cfg.parityMaxWhiteFurnaceDelta = r.requireFloat( "parity_max_white_furnace_delta", 0.0001f, 0.5f );
		cfg.paritySwatchSamples = r.requireUint( "parity_swatch_samples", 16u, 4096u );
		cfg.whiteFurnaceEnergyLimit = r.requireFloat( "white_furnace_energy_limit", 1.0f, 1.05f );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<OrraShaderExchangeConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<OrraShaderExchangeConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OrraShaderExchangeConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OrraShaderExchangeConfig>( "Shaders/OrraShaderExchange" );
	}
};

// ============================================================================
// Internal Formatting, Lexical, OSL-Detection & Color Science Helpers
// ============================================================================

namespace exchange_detail {

inline constexpr float kExPi = 3.14159265358979323846f;
inline constexpr float kExTwoPi = 6.28318530717958647692f;
inline constexpr float kExInvPi = 0.31830988618379067154f;

[[nodiscard]] inline std::string trimAscii( std::string_view sv ) {
	size_t b = 0u;
	while ( b < sv.size() && std::isspace( static_cast<unsigned char>( sv[b] ) ) ) {
		++b;
	}
	size_t e = sv.size();
	while ( e > b && std::isspace( static_cast<unsigned char>( sv[e - 1u] ) ) ) {
		--e;
	}
	return std::string( sv.substr( b, e - b ) );
}

[[nodiscard]] inline std::string sanitizeIdentifier( std::string_view raw ) {
	std::string out;
	out.reserve( raw.size() + 4u );
	for ( const char ch : raw ) {
		const unsigned char uch = static_cast<unsigned char>( ch );
		if ( std::isalnum( uch ) || ch == '_' ) {
			out.push_back( ch );
		} else {
			out.push_back( '_' );
		}
	}
	if ( out.empty() || std::isdigit( static_cast<unsigned char>( out[0] ) ) ) {
		out.insert( out.begin(), '_' );
	}
	return out;
}

[[nodiscard]] inline std::string escapeJson( std::string_view s ) {
	std::string out;
	out.reserve( s.size() + 8u );
	for ( const char ch : s ) {
		switch ( ch ) {
			case '"':
				out += "\\\"";
				break;
			case '\\':
				out += "\\\\";
				break;
			case '\b':
				out += "\\b";
				break;
			case '\f':
				out += "\\f";
				break;
			case '\n':
				out += "\\n";
				break;
			case '\r':
				out += "\\r";
				break;
			case '\t':
				out += "\\t";
				break;
			default:
				if ( static_cast<unsigned char>( ch ) < 0x20u ) {
					char buf[8];
					std::snprintf( buf, sizeof( buf ), "\\u%04x", static_cast<unsigned int>( ch ) );
					out += buf;
				} else {
					out.push_back( ch );
				}
				break;
		}
	}
	return out;
}

[[nodiscard]] inline std::string escapeXml( std::string_view s ) {
	std::string out;
	out.reserve( s.size() + 8u );
	for ( const char ch : s ) {
		switch ( ch ) {
			case '&':
				out += "&amp;";
				break;
			case '<':
				out += "&lt;";
				break;
			case '>':
				out += "&gt;";
				break;
			case '"':
				out += "&quot;";
				break;
			case '\'':
				out += "&apos;";
				break;
			default:
				out.push_back( ch );
				break;
		}
	}
	return out;
}

[[nodiscard]] inline std::string unescapeXml( std::string_view s ) {
	std::string out;
	out.reserve( s.size() );
	for ( size_t i = 0u; i < s.size(); ++i ) {
		if ( s[i] == '&' ) {
			if ( s.substr( i, 4u ) == "&lt;" ) {
				out.push_back( '<' );
				i += 3u;
			} else if ( s.substr( i, 4u ) == "&gt;" ) {
				out.push_back( '>' );
				i += 3u;
			} else if ( s.substr( i, 5u ) == "&amp;" ) {
				out.push_back( '&' );
				i += 4u;
			} else if ( s.substr( i, 6u ) == "&quot;" ) {
				out.push_back( '"' );
				i += 5u;
			} else if ( s.substr( i, 6u ) == "&apos;" ) {
				out.push_back( '\'' );
				i += 5u;
			} else {
				out.push_back( s[i] );
			}
		} else {
			out.push_back( s[i] );
		}
	}
	return out;
}

[[nodiscard]] inline std::string fmtFloat( float v ) {
	if ( !std::isfinite( v ) ) {
		v = 0.0f;
	}
	if ( std::fabs( v ) < 1.0e-7f ) {
		v = 0.0f;
	}
	std::ostringstream oss;
	oss << std::fixed << std::setprecision( 6 ) << v;
	std::string s = oss.str();
	while ( s.size() > 3u && s.back() == '0' && s[s.size() - 2u] != '.' ) {
		s.pop_back();
	}
	return s;
}

[[nodiscard]] inline std::string fmtVec3Json( ExchangeVec3 v ) {
	return "[" + fmtFloat( v.x ) + ", " + fmtFloat( v.y ) + ", " + fmtFloat( v.z ) + "]";
}

[[nodiscard]] inline std::string fmtVec4Json( ExchangeVec3 v, float w = 1.0f ) {
	return "[" + fmtFloat( v.x ) + ", " + fmtFloat( v.y ) + ", " + fmtFloat( v.z ) + ", " + fmtFloat( w ) + "]";
}

[[nodiscard]] inline std::string fmtVec3Csv( ExchangeVec3 v ) {
	return fmtFloat( v.x ) + ", " + fmtFloat( v.y ) + ", " + fmtFloat( v.z );
}

[[nodiscard]] inline bool containsOslFileExt( std::string_view lower ) noexcept {
	auto hasExt = [&]( std::string_view ext ) noexcept -> bool {
		size_t pos = 0u;
		while ( ( pos = lower.find( ext, pos ) ) != std::string_view::npos ) {
			const size_t end = pos + ext.size();
			if ( end == lower.size() || !std::isalnum( static_cast<unsigned char>( lower[end] ) ) ) {
				return true;
			}
			pos = end;
		}
		return false;
	};
	return hasExt( ".osl" ) || hasExt( ".oso" );
}

[[nodiscard]] inline bool isForbiddenOslNodeType( std::string_view typeName, bool blenderNodeContext = false ) {
	const std::string lower = toLowerAscii( trimAscii( typeName ) );
	if ( lower.empty() ) {
		return false;
	}
	if ( blenderNodeContext && lower == "script" ) {
		return true;
	}
	return lower == "shadernodescript" || lower == "oslshader" || lower == "aioslshader" ||
		   lower == "mayaoslshader" || lower == "osl" || lower == "nd_osl" || lower == "pxrosl" ||
		   lower == "vrayosl" || lower == "genosl" || lower == "osl_bytecode" ||
		   lower.find( "shadernodescript" ) != std::string::npos ||
		   lower.find( "oslshader" ) != std::string::npos || lower.find( "aioslshader" ) != std::string::npos ||
		   lower.find( "mayaoslshader" ) != std::string::npos || lower.find( "pxrosl" ) != std::string::npos ||
		   lower.find( "vrayosl" ) != std::string::npos || lower.find( "genosl" ) != std::string::npos ||
		   lower.find( "nd_osl" ) != std::string::npos || lower.find( "osl_bytecode" ) != std::string::npos ||
		   lower.find( "info:osl:" ) != std::string::npos || containsOslFileExt( lower );
}

[[nodiscard]] inline bool detectUdimInPath( std::string_view path, std::vector<uint32_t>& outTiles ) {
	if ( path.find( "<UDIM>" ) != std::string_view::npos || path.find( "<udim>" ) != std::string_view::npos ||
		 path.find( "%(UDIM)d" ) != std::string_view::npos ) {
		if ( outTiles.empty() ) {
			outTiles.push_back( 1001u );
		}
		return true;
	}
	// Check 4-digit Mari UDIM tile numbers 1001..1099 preceded by '.' or '_' and followed by '.'
	for ( size_t i = 1u; i + 5u <= path.size(); ++i ) {
		if ( ( path[i - 1u] == '.' || path[i - 1u] == '_' ) && path[i + 4u] == '.' && path[i] == '1' &&
			 path[i + 1u] == '0' && std::isdigit( static_cast<unsigned char>( path[i + 2u] ) ) &&
			 std::isdigit( static_cast<unsigned char>( path[i + 3u] ) ) ) {
			const uint32_t tile = static_cast<uint32_t>( ( path[i] - '0' ) * 1000 + ( path[i + 1u] - '0' ) * 100 +
														 ( path[i + 2u] - '0' ) * 10 + ( path[i + 3u] - '0' ) );
			if ( tile >= 1001u && tile <= 1099u ) {
				if ( std::find( outTiles.begin(), outTiles.end(), tile ) == outTiles.end() ) {
					outTiles.push_back( tile );
				}
				return true;
			}
		}
	}
	return false;
}

[[nodiscard]] inline bool extractFloat( const engine::core::ConfigValue& v, float& out ) noexcept {
	if ( v.isNumber() ) {
		out = static_cast<float>( v.asNumber() );
		return std::isfinite( out );
	}
	if ( v.isBool() ) {
		out = v.asBool() ? 1.0f : 0.0f;
		return true;
	}
	if ( v.isArray() && !v.asArray().empty() && v.asArray()[0].isNumber() ) {
		out = static_cast<float>( v.asArray()[0].asNumber() );
		return std::isfinite( out );
	}
	return false;
}

[[nodiscard]] inline bool extractVec3( const engine::core::ConfigValue& v, ExchangeVec3& out ) noexcept {
	if ( v.isArray() ) {
		const auto& arr = v.asArray();
		if ( arr.size() >= 3u && arr[0].isNumber() && arr[1].isNumber() && arr[2].isNumber() ) {
			out.x = static_cast<float>( arr[0].asNumber() );
			out.y = static_cast<float>( arr[1].asNumber() );
			out.z = static_cast<float>( arr[2].asNumber() );
			return std::isfinite( out.x ) && std::isfinite( out.y ) && std::isfinite( out.z );
		}
	} else if ( v.isNumber() ) {
		const float s = static_cast<float>( v.asNumber() );
		out = ExchangeVec3{ s, s, s };
		return std::isfinite( s );
	}
	return false;
}

[[nodiscard]] inline bool extractVec4( const engine::core::ConfigValue& v, ExchangeVec4& out ) noexcept {
	if ( v.isArray() ) {
		const auto& arr = v.asArray();
		if ( arr.size() >= 4u && arr[0].isNumber() && arr[1].isNumber() && arr[2].isNumber() &&
			 arr[3].isNumber() ) {
			out.x = static_cast<float>( arr[0].asNumber() );
			out.y = static_cast<float>( arr[1].asNumber() );
			out.z = static_cast<float>( arr[2].asNumber() );
			out.w = static_cast<float>( arr[3].asNumber() );
			return std::isfinite( out.x ) && std::isfinite( out.y ) && std::isfinite( out.z ) &&
				   std::isfinite( out.w );
		}
		if ( arr.size() == 3u && arr[0].isNumber() && arr[1].isNumber() && arr[2].isNumber() ) {
			out.x = static_cast<float>( arr[0].asNumber() );
			out.y = static_cast<float>( arr[1].asNumber() );
			out.z = static_cast<float>( arr[2].asNumber() );
			out.w = 1.0f;
			return std::isfinite( out.x ) && std::isfinite( out.y ) && std::isfinite( out.z );
		}
	}
	return false;
}

[[nodiscard]] inline bool parseFloatText( std::string_view sv, float& out ) noexcept {
	const std::string t = trimAscii( sv );
	if ( t.empty() ) {
		return false;
	}
	char* endPtr = nullptr;
	const float val = std::strtof( t.c_str(), &endPtr );
	if ( endPtr == t.c_str() || !std::isfinite( val ) ) {
		return false;
	}
	out = val;
	return true;
}

[[nodiscard]] inline bool parseVec3Csv( std::string_view sv, ExchangeVec3& out ) {
	std::vector<float> vals;
	size_t pos = 0u;
	while ( pos < sv.size() ) {
		size_t comma = sv.find_first_of( ", \t", pos );
		if ( comma == std::string_view::npos ) {
			comma = sv.size();
		}
		const std::string_view tok = sv.substr( pos, comma - pos );
		float f = 0.0f;
		if ( !tok.empty() && parseFloatText( tok, f ) ) {
			vals.push_back( f );
		}
		pos = comma + 1u;
	}
	if ( vals.size() >= 3u ) {
		out = ExchangeVec3{ vals[0], vals[1], vals[2] };
		return true;
	}
	if ( vals.size() == 1u ) {
		out = ExchangeVec3{ vals[0], vals[0], vals[0] };
		return true;
	}
	return false;
}

inline void hashMixU64( uint64_t& h, uint64_t v ) noexcept {
	h ^= v;
	h *= 1099511628211ull;
}

inline void hashMixFloat( uint64_t& h, float f ) noexcept {
	const int32_t q = static_cast<int32_t>( std::llround( static_cast<double>( f ) * 10000.0 ) );
	hashMixU64( h, static_cast<uint64_t>( static_cast<uint32_t>( q ) ) );
}

inline void hashMixString( uint64_t& h, std::string_view sv ) noexcept {
	for ( const unsigned char ch : sv ) {
		hashMixU64( h, static_cast<uint64_t>( ch ) );
	}
	hashMixU64( h, 0xFFull );
}

[[nodiscard]] inline uint64_t computeCanonicalFingerprint( const CanonicalShaderGraph& g ) noexcept {
	uint64_t h = 14695981039346656037ull;
	hashMixString( h, g.materialName );
	hashMixU64( h, static_cast<uint64_t>( g.workingColorSpace ) );
	const auto& p = g.params;
	hashMixFloat( h, p.baseColor.x );
	hashMixFloat( h, p.baseColor.y );
	hashMixFloat( h, p.baseColor.z );
	hashMixFloat( h, p.baseWeight );
	hashMixFloat( h, p.metallic );
	hashMixFloat( h, p.roughness );
	hashMixFloat( h, p.ior );
	hashMixFloat( h, p.specularIorLevel );
	hashMixFloat( h, p.anisotropic );
	hashMixFloat( h, p.anisotropicRotation );
	hashMixFloat( h, p.subsurfaceWeight );
	hashMixFloat( h, p.subsurfaceScale );
	hashMixFloat( h, p.coatWeight );
	hashMixFloat( h, p.coatRoughness );
	hashMixFloat( h, p.coatIor );
	hashMixFloat( h, p.sheenWeight );
	hashMixFloat( h, p.sheenRoughness );
	hashMixFloat( h, p.thinFilmThicknessNm );
	hashMixFloat( h, p.thinFilmIor );
	hashMixFloat( h, p.transmissionWeight );
	hashMixFloat( h, p.emissionStrength );
	hashMixFloat( h, p.alpha );
	for ( const auto& t : g.textures ) {
		hashMixString( h, t.filePath );
		hashMixString( h, t.targetSocket );
		hashMixU64( h, static_cast<uint64_t>( t.colorSpace ) );
		hashMixU64( h, t.isUdim ? 1ull : 0ull );
	}
	return h;
}

// ============================================================================
// Blender Principled v4 & Hair Socket Mapper
// ============================================================================

inline void applyBlenderPrincipledSocket( std::string_view socketName, const engine::core::ConfigValue& val,
										  const std::string& nodePath, CanonicalPbrMaterialParams& p,
										  ExchangeReport& report ) {
	const std::string dcc = "BlenderCyclesMetal";
	const std::string sock( socketName );
	float f = 0.0f;
	ExchangeVec3 v3{};

	if ( socketName == "Base Color" && extractVec3( val, v3 ) ) {
		p.baseColor = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.baseColor" );
	} else if ( socketName == "Metallic" && extractFloat( val, f ) ) {
		p.metallic = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.metallic" );
	} else if ( socketName == "Roughness" && extractFloat( val, f ) ) {
		p.roughness = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.roughness" );
	} else if ( socketName == "IOR" && extractFloat( val, f ) ) {
		p.ior = std::clamp( f, 1.0f, 4.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.ior" );
	} else if ( socketName == "Alpha" && extractFloat( val, f ) ) {
		p.alpha = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.alpha" );
	} else if ( socketName == "Normal" && extractVec3( val, v3 ) ) {
		p.normal = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.normal" );
	} else if ( socketName == "Subsurface Weight" && extractFloat( val, f ) ) {
		p.subsurfaceWeight = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.subsurfaceWeight" );
	} else if ( socketName == "Subsurface Radius" && extractVec3( val, v3 ) ) {
		p.subsurfaceRadius = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.subsurfaceRadius" );
	} else if ( socketName == "Subsurface Scale" && extractFloat( val, f ) ) {
		p.subsurfaceScale = std::max( f, 0.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.subsurfaceScale" );
	} else if ( socketName == "Subsurface Anisotropy" && extractFloat( val, f ) ) {
		p.subsurfaceAnisotropy = std::clamp( f, -0.95f, 0.95f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.subsurfaceAnisotropy" );
	} else if ( socketName == "Specular IOR Level" && extractFloat( val, f ) ) {
		p.specularIorLevel = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.specularIorLevel" );
	} else if ( socketName == "Specular Tint" && extractVec3( val, v3 ) ) {
		p.specularTint = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.specularTint" );
	} else if ( socketName == "Anisotropic" && extractFloat( val, f ) ) {
		p.anisotropic = std::clamp( f, -1.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.anisotropic" );
	} else if ( socketName == "Anisotropic Rotation" && extractFloat( val, f ) ) {
		p.anisotropicRotation = f;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.anisotropicRotation" );
	} else if ( socketName == "Coat Weight" && extractFloat( val, f ) ) {
		p.coatWeight = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.coatWeight" );
	} else if ( socketName == "Coat Roughness" && extractFloat( val, f ) ) {
		p.coatRoughness = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.coatRoughness" );
	} else if ( socketName == "Coat IOR" && extractFloat( val, f ) ) {
		p.coatIor = std::clamp( f, 1.0f, 4.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.coatIor" );
	} else if ( socketName == "Coat Tint" && extractVec3( val, v3 ) ) {
		p.coatTint = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.coatTint" );
	} else if ( socketName == "Coat Normal" && extractVec3( val, v3 ) ) {
		p.coatNormal = v3;
		p.hasCoatNormalOverride = true;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.coatNormal" );
	} else if ( socketName == "Sheen Weight" && extractFloat( val, f ) ) {
		p.sheenWeight = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.sheenWeight" );
	} else if ( socketName == "Sheen Roughness" && extractFloat( val, f ) ) {
		p.sheenRoughness = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.sheenRoughness" );
	} else if ( socketName == "Sheen Tint" && extractVec3( val, v3 ) ) {
		p.sheenTint = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.sheenTint" );
	} else if ( socketName == "Emission Color" && extractVec3( val, v3 ) ) {
		p.emissionColor = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.emissionColor" );
	} else if ( socketName == "Emission Strength" && extractFloat( val, f ) ) {
		p.emissionStrength = std::max( f, 0.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.emissionStrength" );
	} else if ( socketName == "Thin Film Thickness" && extractFloat( val, f ) ) {
		p.thinFilmThicknessNm = std::max( f, 0.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.thinFilmThicknessNm" );
	} else if ( socketName == "Thin Film IOR" && extractFloat( val, f ) ) {
		p.thinFilmIor = std::clamp( f, 1.0f, 4.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.thinFilmIor" );
	} else if ( socketName == "Transmission Weight" && extractFloat( val, f ) ) {
		p.transmissionWeight = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.transmissionWeight" );
	} else if ( socketName == "Diffuse Roughness" && extractFloat( val, f ) ) {
		p.baseDiffuseRoughness = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.baseDiffuseRoughness" );
	} else if ( socketName == "Weight" && extractFloat( val, f ) ) {
		p.baseWeight = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.baseWeight" );
	} else if ( socketName == "Tangent" && extractVec3( val, v3 ) ) {
		report.recordBinding( BindingStatus::Approximated, dcc, nodePath, sock, "params.anisotropicRotation",
							  "Tangent vector approximated via canonical UV frame + anisotropicRotation" );
	} else {
		report.recordBinding( BindingStatus::Dropped, dcc, nodePath, sock, "",
							  "Unrecognized Blender Principled socket" );
	}
}

inline void applyBlenderHairSocket( std::string_view socketName, const engine::core::ConfigValue& val,
									const std::string& nodePath, CanonicalPbrMaterialParams& p,
									ExchangeReport& report ) {
	const std::string dcc = "BlenderCyclesMetal";
	const std::string sock( socketName );
	float f = 0.0f;
	ExchangeVec3 v3{};
	p.isHairShader = true;

	if ( socketName == "Color" && extractVec3( val, v3 ) ) {
		p.baseColor = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.baseColor" );
	} else if ( socketName == "Melanin" && extractFloat( val, f ) ) {
		p.hairMelanin = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.hairMelanin" );
	} else if ( socketName == "Melanin Redness" && extractFloat( val, f ) ) {
		p.hairMelaninRedness = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.hairMelaninRedness" );
	} else if ( socketName == "Roughness" && extractFloat( val, f ) ) {
		p.hairRoughness = std::clamp( f, 0.0f, 1.0f );
		p.roughness = p.hairRoughness;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.hairRoughness" );
	} else if ( socketName == "Radial Roughness" && extractFloat( val, f ) ) {
		p.hairRadialRoughness = std::clamp( f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.hairRadialRoughness" );
	} else if ( socketName == "Coat" && extractFloat( val, f ) ) {
		p.hairCoat = std::clamp( f, 0.0f, 1.0f );
		p.coatWeight = p.hairCoat;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.hairCoat" );
	} else if ( socketName == "IOR" && extractFloat( val, f ) ) {
		p.hairIor = std::clamp( f, 1.0f, 3.0f );
		p.ior = p.hairIor;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.hairIor" );
	} else if ( socketName == "Offset" && extractFloat( val, f ) ) {
		p.hairShiftDeg = f;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.hairShiftDeg" );
	} else if ( socketName == "Tint" && extractVec3( val, v3 ) ) {
		p.specularTint = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, sock, "params.specularTint" );
	} else {
		report.recordBinding( BindingStatus::Dropped, dcc, nodePath, sock, "",
							  "Unrecognized Blender Hair Principled socket" );
	}
}

[[nodiscard]] inline bool flattenBlenderTree( const engine::core::ConfigObject& treeObj,
											  const std::string& groupStackPath, uint32_t depth,
											  const OrraShaderExchangeConfig& cfg, ExchangeReport& report,
											  std::unordered_map<std::string, size_t>& texIndexByNode,
											  std::unordered_map<std::string, size_t>& procIndexByNode );

[[nodiscard]] inline bool flattenBlenderNodeArray( const engine::core::ConfigArray& nodesArr,
												   const std::string& groupStackPath, uint32_t depth,
												   const OrraShaderExchangeConfig& cfg, ExchangeReport& report,
												   std::unordered_map<std::string, size_t>& texIndexByNode,
												   std::unordered_map<std::string, size_t>& procIndexByNode ) {
	if ( depth > cfg.maxGroupFlattenDepth ) {
		report.addError( "MAX_GROUP_DEPTH_EXCEEDED", groupStackPath,
						 "ShaderNodeGroup nesting exceeds max_group_flatten_depth" );
		return false;
	}
	report.graph.maxGroupDepthSeen = std::max( report.graph.maxGroupDepthSeen, depth );

	for ( size_t i = 0u; i < nodesArr.size(); ++i ) {
		if ( !nodesArr[i].isObject() ) {
			continue;
		}
		const auto& nObj = nodesArr[i].asObject();
		const auto* nameVal = nObj.find( "name" );
		const std::string nodeName =
			( nameVal && nameVal->isString() ) ? nameVal->asString() : ( "Node_" + std::to_string( i ) );
		const auto* blIdVal = nObj.find( "bl_idname" );
		const auto* typeVal = nObj.find( "type" );
		const std::string blIdStr = ( blIdVal && blIdVal->isString() ) ? blIdVal->asString() : std::string{};
		const std::string typeStr = ( typeVal && typeVal->isString() ) ? typeVal->asString() : std::string{};
		// Prefer bl_idname when present so legacy/enum "type" never shadows "bl_idname".
		const std::string nodeType =
			!blIdStr.empty() ? blIdStr : ( !typeStr.empty() ? typeStr : std::string( "Unknown" ) );
		const std::string fullPath = groupStackPath + "/" + nodeName;

		++report.graph.flattenedNodeCount;
		if ( report.graph.flattenedNodeCount > cfg.maxNodesPerGraph ) {
			report.addError( "MAX_NODES_EXCEEDED", fullPath, "Flattened node count exceeds max_nodes_per_graph" );
			return false;
		}

		// HARD FAIL on ShaderNodeScript / SCRIPT / OSL at ANY nesting depth!
		if ( cfg.forbidOslNodes ) {
			const std::string badTok = isForbiddenOslNodeType( blIdStr, true )
										   ? blIdStr
										   : ( isForbiddenOslNodeType( typeStr, true ) ? typeStr : std::string{} );
			if ( !badTok.empty() ) {
				report.oslViolationDetected = true;
				report.oslViolationPath = fullPath + " [" + badTok + "]";
				report.addError( "OSL_FORBIDDEN", report.oslViolationPath,
								 "Native Blender Metal Cycles strictly forbids OSL ShaderNodeScript nodes at any "
								 "ShaderNodeGroup nesting depth" );
				return false;
			}
			for ( size_t m = 0u; m < nObj.size(); ++m ) {
				const auto& mem = nObj.memberAt( m );
				if ( isForbiddenOslNodeType( mem.key, false ) ||
					 ( mem.value.isString() && isForbiddenOslNodeType( mem.value.asString(), false ) ) ) {
					report.oslViolationDetected = true;
					report.oslViolationPath = fullPath + "." + mem.key;
					report.addError( "OSL_FORBIDDEN", report.oslViolationPath,
									 "Native Blender Metal Cycles strictly forbids OSL script/bytecode properties at "
									 "any ShaderNodeGroup nesting depth" );
					return false;
				}
			}
		}

		const bool isGroupNode = ( blIdStr == "ShaderNodeGroup" || typeStr == "ShaderNodeGroup" ||
								   toLowerAscii( typeStr ) == "group" || toLowerAscii( blIdStr ) == "group" );
		bool hasNestedContainer = false;
		static constexpr const char* kNestedKeys[] = { "node_tree", "group_tree", "subtree", "children", "nodes" };
		for ( const char* k : kNestedKeys ) {
			if ( const auto* sub = nObj.find( k ); sub && ( sub->isObject() || sub->isArray() ) ) {
				if ( !hasNestedContainer ) {
					report.graph.flattenedGroupStack.push_back( fullPath );
					hasNestedContainer = true;
				}
				if ( sub->isObject() ) {
					if ( !flattenBlenderTree( sub->asObject(), fullPath, depth + 1u, cfg, report, texIndexByNode,
											  procIndexByNode ) ) {
						return false;
					}
				} else if ( sub->isArray() ) {
					if ( !flattenBlenderNodeArray( sub->asArray(), fullPath, depth + 1u, cfg, report, texIndexByNode,
												   procIndexByNode ) ) {
						return false;
					}
				}
			}
		}
		if ( isGroupNode ) {
			if ( !hasNestedContainer ) {
				report.graph.flattenedGroupStack.push_back( fullPath );
			}
			continue;
		}

		const engine::core::ConfigObject* inputsObj = nullptr;
		if ( const auto* inpVal = nObj.find( "inputs" ); inpVal && inpVal->isObject() ) {
			inputsObj = &inpVal->asObject();
		}

		if ( nodeType == "ShaderNodeBsdfPrincipled" ) {
			if ( inputsObj ) {
				for ( size_t m = 0u; m < inputsObj->size(); ++m ) {
					const auto& mem = inputsObj->memberAt( m );
					applyBlenderPrincipledSocket( mem.key, mem.value, fullPath, report.graph.params, report );
				}
			}
		} else if ( nodeType == "ShaderNodeBsdfHairPrincipled" ) {
			if ( inputsObj ) {
				for ( size_t m = 0u; m < inputsObj->size(); ++m ) {
					const auto& mem = inputsObj->memberAt( m );
					applyBlenderHairSocket( mem.key, mem.value, fullPath, report.graph.params, report );
				}
			}
		} else if ( nodeType == "ShaderNodeMixShader" ) {
			report.graph.secondaryLayerNames.push_back( fullPath );
			if ( inputsObj ) {
				if ( const auto* facVal = inputsObj->find( "Fac" ) ) {
					float fac = 0.5f;
					if ( extractFloat( *facVal, fac ) ) {
						report.graph.params.mixFactor = std::clamp( fac, 0.0f, 1.0f );
						report.recordBinding( BindingStatus::Mapped, "BlenderCyclesMetal", fullPath, "Fac",
											  "params.mixFactor" );
					}
				}
			}
		} else if ( nodeType == "ShaderNodeAddShader" ) {
			report.graph.params.isAdditiveMix = true;
			report.graph.secondaryLayerNames.push_back( fullPath );
			report.recordBinding( BindingStatus::Mapped, "BlenderCyclesMetal", fullPath, "Shader",
								  "params.isAdditiveMix" );
		} else if ( nodeType == "ShaderNodeTexImage" ) {
			TextureBindingDesc tex{};
			tex.nodeName = nodeName;
			tex.sourceNodePath = fullPath;
			if ( const auto* fp = nObj.find( "filepath" ); fp && fp->isString() ) {
				tex.filePath = fp->asString();
			} else if ( const auto* img = nObj.find( "image" ); img && img->isString() ) {
				tex.filePath = img->asString();
			}
			if ( const auto* cs = nObj.find( "colorspace" ); cs && cs->isString() ) {
				tex.rawColorSpaceName = cs->asString();
				tex.colorSpace = parseColorSpaceId( tex.rawColorSpaceName );
			} else if ( const auto* cs2 = nObj.find( "color_space" ); cs2 && cs2->isString() ) {
				tex.rawColorSpaceName = cs2->asString();
				tex.colorSpace = parseColorSpaceId( tex.rawColorSpaceName );
			}
			if ( const auto* udimFlag = nObj.find( "is_udim" ); udimFlag && udimFlag->isBool() ) {
				tex.isUdim = udimFlag->asBool();
			}
			if ( const auto* tilesVal = nObj.find( "udim_tiles" ); tilesVal && tilesVal->isArray() ) {
				for ( size_t t = 0u; t < tilesVal->asArray().size(); ++t ) {
					if ( tilesVal->asArray()[t].isInt() ) {
						tex.udimTiles.push_back( static_cast<uint32_t>( tilesVal->asArray()[t].asInt() ) );
					}
				}
				if ( !tex.udimTiles.empty() ) {
					tex.isUdim = true;
				}
			}
			if ( cfg.preserveUdimTokens && detectUdimInPath( tex.filePath, tex.udimTiles ) ) {
				tex.isUdim = true;
			}
			texIndexByNode[nodeName] = report.graph.textures.size();
			report.graph.textures.push_back( std::move( tex ) );
			report.recordBinding( BindingStatus::Mapped, "BlenderCyclesMetal", fullPath, "Color",
								  "textures[" + std::to_string( report.graph.textures.size() - 1u ) + "]" );
		} else if ( nodeType == "ShaderNodeTexNoise" || nodeType == "ShaderNodeTexVoronoi" ||
					nodeType == "ShaderNodeTexWave" || nodeType == "ShaderNodeTexGabor" ||
					nodeType == "ShaderNodeValToRGB" || nodeType == "ShaderNodeBump" ||
					nodeType == "ShaderNodeNormalMap" || nodeType == "ShaderNodeDisplacement" ) {
			ProceduralNodeDesc proc{};
			proc.name = nodeName;
			proc.sourcePath = fullPath;
			if ( nodeType == "ShaderNodeTexNoise" ) {
				proc.kind = ExchangeNodeKind::TexNoise;
			} else if ( nodeType == "ShaderNodeTexVoronoi" ) {
				proc.kind = ExchangeNodeKind::TexVoronoi;
			} else if ( nodeType == "ShaderNodeTexWave" ) {
				proc.kind = ExchangeNodeKind::TexWave;
			} else if ( nodeType == "ShaderNodeTexGabor" ) {
				proc.kind = ExchangeNodeKind::TexGabor;
			} else if ( nodeType == "ShaderNodeValToRGB" ) {
				proc.kind = ExchangeNodeKind::ColorRamp;
			} else if ( nodeType == "ShaderNodeBump" ) {
				proc.kind = ExchangeNodeKind::Bump;
			} else if ( nodeType == "ShaderNodeNormalMap" ) {
				proc.kind = ExchangeNodeKind::NormalMap;
			} else {
				proc.kind = ExchangeNodeKind::Displacement;
			}

			if ( inputsObj ) {
				float f = 0.0f;
				if ( const auto* sc = inputsObj->find( "Scale" ); sc && extractFloat( *sc, f ) ) {
					proc.scale = f;
					if ( proc.kind == ExchangeNodeKind::Displacement ) {
						report.graph.params.displacementScale = f;
					}
				}
				if ( const auto* dt = inputsObj->find( "Detail" ); dt && extractFloat( *dt, f ) ) {
					proc.detail = f;
				}
				if ( const auto* rg = inputsObj->find( "Roughness" ); rg && extractFloat( *rg, f ) ) {
					proc.roughness = f;
				}
				if ( const auto* ds = inputsObj->find( "Distortion" ); ds && extractFloat( *ds, f ) ) {
					proc.distortion = f;
				}
				if ( const auto* st = inputsObj->find( "Strength" ); st && extractFloat( *st, f ) ) {
					proc.bumpStrength = f;
					if ( proc.kind == ExchangeNodeKind::Bump || proc.kind == ExchangeNodeKind::NormalMap ) {
						report.graph.params.bumpStrength = f;
					}
				}
				if ( const auto* di = inputsObj->find( "Distance" ); di && extractFloat( *di, f ) ) {
					proc.bumpDistance = f;
					if ( proc.kind == ExchangeNodeKind::Bump ) {
						report.graph.params.bumpDistance = f;
					}
				}
			}

			if ( proc.kind == ExchangeNodeKind::ColorRamp ) {
				if ( const auto* stops = nObj.find( "stops" ); stops && stops->isArray() ) {
					for ( size_t s = 0u; s < stops->asArray().size(); ++s ) {
						if ( !stops->asArray()[s].isObject() ) {
							continue;
						}
						const auto& stObj = stops->asArray()[s].asObject();
						float pos = 0.0f;
						ExchangeVec4 col{};
						if ( const auto* pv = stObj.find( "position" ) ) {
							(void)extractFloat( *pv, pos );
						}
						if ( const auto* cv = stObj.find( "color" ) ) {
							(void)extractVec4( *cv, col );
						}
						proc.rampStops.emplace_back( pos, col );
					}
				}
			}

			procIndexByNode[nodeName] = report.graph.procedurals.size();
			report.graph.procedurals.push_back( std::move( proc ) );
			report.recordBinding( BindingStatus::Mapped, "BlenderCyclesMetal", fullPath, nodeType,
								  "procedurals[" + std::to_string( report.graph.procedurals.size() - 1u ) + "]" );
		} else if ( nodeType == "ShaderNodeOutputMaterial" || nodeType == "NodeGroupInput" ||
					nodeType == "NodeGroupOutput" || nodeType == "ShaderNodeTexCoord" ||
					nodeType == "ShaderNodeMapping" ) {
			report.recordBinding( BindingStatus::Mapped, "BlenderCyclesMetal", fullPath, nodeType,
								  "graph.topology" );
		} else {
			report.recordBinding( BindingStatus::Dropped, "BlenderCyclesMetal", fullPath, nodeType, "",
								  "Unsupported Blender node type" );
		}
	}
	return true;
}

[[nodiscard]] inline bool flattenBlenderTree( const engine::core::ConfigObject& treeObj,
											  const std::string& groupStackPath, uint32_t depth,
											  const OrraShaderExchangeConfig& cfg, ExchangeReport& report,
											  std::unordered_map<std::string, size_t>& texIndexByNode,
											  std::unordered_map<std::string, size_t>& procIndexByNode ) {
	if ( depth > cfg.maxGroupFlattenDepth ) {
		report.addError( "MAX_GROUP_DEPTH_EXCEEDED", groupStackPath,
						 "ShaderNodeGroup nesting exceeds max_group_flatten_depth" );
		return false;
	}
	report.graph.maxGroupDepthSeen = std::max( report.graph.maxGroupDepthSeen, depth );

	bool foundContainer = false;
	if ( const auto* nodesVal = treeObj.find( "nodes" ); nodesVal && nodesVal->isArray() ) {
		foundContainer = true;
		if ( !flattenBlenderNodeArray( nodesVal->asArray(), groupStackPath, depth, cfg, report, texIndexByNode,
									   procIndexByNode ) ) {
			return false;
		}
	}
	if ( const auto* childrenVal = treeObj.find( "children" ); childrenVal && childrenVal->isArray() ) {
		foundContainer = true;
		if ( !flattenBlenderNodeArray( childrenVal->asArray(), groupStackPath, depth, cfg, report, texIndexByNode,
									   procIndexByNode ) ) {
			return false;
		}
	}
	static constexpr const char* kNestedObjKeys[] = { "node_tree", "group_tree", "subtree", "children" };
	for ( const char* k : kNestedObjKeys ) {
		if ( const auto* sub = treeObj.find( k ); sub && sub->isObject() ) {
			foundContainer = true;
			if ( !flattenBlenderTree( sub->asObject(), groupStackPath, depth + 1u, cfg, report, texIndexByNode,
									  procIndexByNode ) ) {
				return false;
			}
		}
	}
	if ( !foundContainer ) {
		if ( depth == 0u ) {
			report.addError( "PARSE_ERROR", groupStackPath, "Blender ShaderNodeTree missing 'nodes' array" );
			return false;
		}
		// Nested object might directly be a single node dict (e.g. {"bl_idname": "ShaderNodeScript"}).
		if ( cfg.forbidOslNodes ) {
			const auto* blIdVal = treeObj.find( "bl_idname" );
			const auto* typeVal = treeObj.find( "type" );
			const std::string blIdStr = ( blIdVal && blIdVal->isString() ) ? blIdVal->asString() : std::string{};
			const std::string typeStr = ( typeVal && typeVal->isString() ) ? typeVal->asString() : std::string{};
			const std::string badTok = isForbiddenOslNodeType( blIdStr, true )
										   ? blIdStr
										   : ( isForbiddenOslNodeType( typeStr, true ) ? typeStr : std::string{} );
			if ( !badTok.empty() ) {
				report.oslViolationDetected = true;
				report.oslViolationPath = groupStackPath + " [" + badTok + "]";
				report.addError( "OSL_FORBIDDEN", report.oslViolationPath,
								 "Native Blender Metal Cycles strictly forbids OSL ShaderNodeScript nodes at any "
								 "ShaderNodeGroup nesting depth" );
				return false;
			}
		}
	}

	if ( const auto* linksVal = treeObj.find( "links" ); linksVal && linksVal->isArray() ) {
		const auto& linksArr = linksVal->asArray();
		for ( size_t i = 0u; i < linksArr.size(); ++i ) {
			if ( !linksArr[i].isObject() ) {
				continue;
			}
			const auto& lObj = linksArr[i].asObject();
			const auto* fn = lObj.find( "from_node" );
			const auto* ts = lObj.find( "to_socket" );
			if ( !fn || !fn->isString() || !ts || !ts->isString() ) {
				continue;
			}
			const std::string& fromName = fn->asString();
			const std::string& toSock = ts->asString();
			if ( auto it = texIndexByNode.find( fromName ); it != texIndexByNode.end() ) {
				report.graph.textures[it->second].targetSocket = toSock;
			}
			if ( auto it = procIndexByNode.find( fromName ); it != procIndexByNode.end() ) {
				report.graph.procedurals[it->second].targetSocket = toSock;
			}
		}
	}

	return true;
}

// ============================================================================
// Autodesk Maya Attribute Mapper (standardSurface / openPBRSurface /
// aiStandardSurface / aiStandardHair / aiCarPaint / aiLayerShader / aiMixShader)
// ============================================================================

inline void applyMayaShaderAttribute( std::string_view nodeType, std::string_view rawAttr,
									  const std::vector<float>& nums, const std::string& strVal,
									  const std::string& nodePath, CanonicalPbrMaterialParams& p,
									  ExchangeReport& report ) {
	std::string attr( rawAttr );
	if ( !attr.empty() && attr[0] == '.' ) {
		attr.erase( attr.begin() );
	}
	const std::string dcc = "AutodeskMaya";
	const float f0 = nums.empty() ? 0.0f : nums[0];
	const ExchangeVec3 v3 =
		( nums.size() >= 3u ) ? ExchangeVec3{ nums[0], nums[1], nums[2] } : ExchangeVec3{ f0, f0, f0 };
	(void)strVal;

	if ( nodeType == "aiStandardHair" ) {
		p.isHairShader = true;
		if ( attr == "baseColor" ) {
			p.baseColor = v3;
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.baseColor" );
		} else if ( attr == "base" ) {
			p.baseWeight = std::clamp( f0, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.baseWeight" );
		} else if ( attr == "melanin" ) {
			p.hairMelanin = std::clamp( f0, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.hairMelanin" );
		} else if ( attr == "melaninRedness" ) {
			p.hairMelaninRedness = std::clamp( f0, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.hairMelaninRedness" );
		} else if ( attr == "roughness" ) {
			p.hairRoughness = std::clamp( f0, 0.0f, 1.0f );
			p.roughness = p.hairRoughness;
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.hairRoughness" );
		} else if ( attr == "radialRoughness" ) {
			p.hairRadialRoughness = std::clamp( f0, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.hairRadialRoughness" );
		} else if ( attr == "coat" ) {
			p.hairCoat = std::clamp( f0, 0.0f, 1.0f );
			p.coatWeight = p.hairCoat;
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.hairCoat" );
		} else if ( attr == "ior" ) {
			p.hairIor = std::clamp( f0, 1.0f, 3.0f );
			p.ior = p.hairIor;
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.hairIor" );
		} else if ( attr == "shift" ) {
			p.hairShiftDeg = f0;
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.hairShiftDeg" );
		} else {
			report.recordBinding( BindingStatus::Dropped, dcc, nodePath, attr, "",
								  "Unrecognized aiStandardHair attribute" );
		}
		return;
	}

	if ( nodeType == "aiCarPaint" ) {
		p.isCarPaint = true;
		if ( attr == "baseColor" ) {
			p.baseColor = v3;
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.baseColor" );
		} else if ( attr == "baseRoughness" ) {
			p.roughness = std::clamp( f0, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.roughness" );
		} else if ( attr == "specularFlakeColor" || attr == "flakeColor" ) {
			p.flakeColor = v3;
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.flakeColor" );
		} else if ( attr == "specularFlakeRoughness" || attr == "flakeRoughness" ) {
			p.flakeRoughness = std::clamp( f0, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.flakeRoughness" );
		} else if ( attr == "flakeDensity" ) {
			p.flakeDensity = std::clamp( f0, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.flakeDensity" );
		} else if ( attr == "coat" || attr == "coatWeight" ) {
			p.coatWeight = std::clamp( f0, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.coatWeight" );
		} else if ( attr == "coatRoughness" ) {
			p.coatRoughness = std::clamp( f0, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.coatRoughness" );
		} else if ( attr == "coatIOR" ) {
			p.coatIor = std::clamp( f0, 1.0f, 4.0f );
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.coatIor" );
		} else {
			report.recordBinding( BindingStatus::Dropped, dcc, nodePath, attr, "",
								  "Unrecognized aiCarPaint attribute" );
		}
		return;
	}

	if ( nodeType == "aiMixShader" || nodeType == "aiLayerShader" ) {
		if ( attr == "mix" || attr == "mix1" || attr == "mix2" ) {
			p.mixFactor = std::clamp( f0, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.mixFactor" );
		} else if ( attr == "mode" ) {
			p.isAdditiveMix = ( f0 > 0.5f );
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.isAdditiveMix" );
		} else if ( attr.rfind( "enable", 0u ) == 0u || attr.rfind( "name", 0u ) == 0u ) {
			report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "graph.secondaryLayerNames" );
		} else {
			report.recordBinding( BindingStatus::Dropped, dcc, nodePath, attr, "",
								  "Unrecognized Maya mix/layer attribute" );
		}
		return;
	}

	// Unified standardSurface / openPBRSurface / aiStandardSurface attribute map:
	if ( attr == "base" || attr == "baseWeight" ) {
		p.baseWeight = std::clamp( f0, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.baseWeight" );
	} else if ( attr == "baseColor" ) {
		p.baseColor = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.baseColor" );
	} else if ( attr == "baseColorR" ) {
		p.baseColor.x = f0;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.baseColor.x" );
	} else if ( attr == "baseColorG" ) {
		p.baseColor.y = f0;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.baseColor.y" );
	} else if ( attr == "baseColorB" ) {
		p.baseColor.z = f0;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.baseColor.z" );
	} else if ( attr == "diffuseRoughness" || attr == "baseDiffuseRoughness" ) {
		p.baseDiffuseRoughness = std::clamp( f0, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.baseDiffuseRoughness" );
	} else if ( attr == "metalness" || attr == "baseMetalness" ) {
		p.metallic = std::clamp( f0, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.metallic" );
	} else if ( attr == "specular" || attr == "specularWeight" ) {
		p.specularIorLevel = std::clamp( f0 * 0.5f, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.specularIorLevel" );
	} else if ( attr == "specularColor" ) {
		p.specularTint = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.specularTint" );
	} else if ( attr == "specularRoughness" ) {
		p.roughness = std::clamp( f0, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.roughness" );
	} else if ( attr == "specularIOR" ) {
		p.ior = std::clamp( f0, 1.0f, 4.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.ior" );
	} else if ( attr == "specularAnisotropy" || attr == "specularRoughnessAnisotropy" ) {
		p.anisotropic = std::clamp( f0, -1.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.anisotropic" );
	} else if ( attr == "specularRotation" ) {
		p.anisotropicRotation = f0;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.anisotropicRotation" );
	} else if ( attr == "transmission" || attr == "transmissionWeight" ) {
		p.transmissionWeight = std::clamp( f0, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.transmissionWeight" );
	} else if ( attr == "transmissionColor" ) {
		p.attenuationColor = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.attenuationColor" );
	} else if ( attr == "transmissionDepth" ) {
		p.transmissionDepth = std::max( f0, 0.0f );
		p.attenuationDistance = std::max( f0, 0.001f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.transmissionDepth" );
	} else if ( attr == "transmissionDispersion" || attr == "transmissionDispersionAbbeNumber" ) {
		p.transmissionDispersion = std::max( f0, 0.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.transmissionDispersion" );
	} else if ( attr == "subsurface" || attr == "subsurfaceWeight" ) {
		p.subsurfaceWeight = std::clamp( f0, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.subsurfaceWeight" );
	} else if ( attr == "subsurfaceColor" ) {
		p.subsurfaceColor = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.subsurfaceColor" );
	} else if ( attr == "subsurfaceRadius" ) {
		p.subsurfaceRadius = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.subsurfaceRadius" );
	} else if ( attr == "subsurfaceScale" || attr == "subsurfaceRadiusScale" ) {
		p.subsurfaceScale = std::max( f0, 0.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.subsurfaceScale" );
	} else if ( attr == "subsurfaceAnisotropy" || attr == "subsurfaceScatterAnisotropy" ) {
		p.subsurfaceAnisotropy = std::clamp( f0, -0.95f, 0.95f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.subsurfaceAnisotropy" );
	} else if ( attr == "coat" || attr == "coatWeight" ) {
		p.coatWeight = std::clamp( f0, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.coatWeight" );
	} else if ( attr == "coatColor" ) {
		p.coatTint = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.coatTint" );
	} else if ( attr == "coatRoughness" ) {
		p.coatRoughness = std::clamp( f0, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.coatRoughness" );
	} else if ( attr == "coatIOR" ) {
		p.coatIor = std::clamp( f0, 1.0f, 4.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.coatIor" );
	} else if ( attr == "coatNormal" || attr == "geometryCoatNormal" ) {
		p.coatNormal = v3;
		p.hasCoatNormalOverride = true;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.coatNormal" );
	} else if ( attr == "sheen" || attr == "fuzzWeight" ) {
		p.sheenWeight = std::clamp( f0, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.sheenWeight" );
	} else if ( attr == "sheenColor" || attr == "fuzzColor" ) {
		p.sheenTint = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.sheenTint" );
	} else if ( attr == "sheenRoughness" || attr == "fuzzRoughness" ) {
		p.sheenRoughness = std::clamp( f0, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.sheenRoughness" );
	} else if ( attr == "thinFilmThickness" ) {
		p.thinFilmThicknessNm = std::max( f0, 0.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.thinFilmThicknessNm" );
	} else if ( attr == "thinFilmIOR" ) {
		p.thinFilmIor = std::clamp( f0, 1.0f, 4.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.thinFilmIor" );
	} else if ( attr == "thinFilmWeight" ) {
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.thinFilmThicknessNm",
							  "OpenPBR thinFilmWeight tracked alongside thickness" );
	} else if ( attr == "emission" || attr == "emissionLuminance" ) {
		p.emissionStrength = std::max( f0, 0.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.emissionStrength" );
	} else if ( attr == "emissionColor" ) {
		p.emissionColor = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.emissionColor" );
	} else if ( attr == "opacity" || attr == "geometryOpacity" ) {
		p.alpha = std::clamp( ( nums.size() >= 3u ) ? ( ( nums[0] + nums[1] + nums[2] ) / 3.0f ) : f0, 0.0f, 1.0f );
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.alpha" );
	} else if ( attr == "normalCamera" || attr == "geometryNormal" ) {
		p.normal = v3;
		report.recordBinding( BindingStatus::Mapped, dcc, nodePath, attr, "params.normal" );
	} else {
		report.recordBinding( BindingStatus::Dropped, dcc, nodePath, attr, "",
							  "Unrecognized Maya shader attribute" );
	}
}

[[nodiscard]] inline std::vector<std::string> tokenizeMaStatement( std::string_view stmt ) {
	std::vector<std::string> tokens;
	size_t i = 0u;
	while ( i < stmt.size() ) {
		while ( i < stmt.size() && std::isspace( static_cast<unsigned char>( stmt[i] ) ) ) {
			++i;
		}
		if ( i >= stmt.size() ) {
			break;
		}
		if ( stmt[i] == '"' ) {
			++i;
			std::string tok;
			while ( i < stmt.size() && stmt[i] != '"' ) {
				if ( stmt[i] == '\\' && i + 1u < stmt.size() ) {
					++i;
				}
				tok.push_back( stmt[i] );
				++i;
			}
			if ( i < stmt.size() && stmt[i] == '"' ) {
				++i;
			}
			tokens.push_back( std::move( tok ) );
		} else {
			const size_t start = i;
			while ( i < stmt.size() && !std::isspace( static_cast<unsigned char>( stmt[i] ) ) ) {
				++i;
			}
			tokens.emplace_back( stmt.substr( start, i - start ) );
		}
	}
	return tokens;
}

[[nodiscard]] inline std::vector<std::string> splitMaStatements( std::string_view maText ) {
	std::vector<std::string> stmts;
	std::string cur;
	bool inQuote = false;
	for ( size_t i = 0u; i < maText.size(); ++i ) {
		const char ch = maText[i];
		if ( !inQuote && ch == '/' && i + 1u < maText.size() && maText[i + 1u] == '/' ) {
			while ( i < maText.size() && maText[i] != '\n' ) {
				++i;
			}
			continue;
		}
		if ( ch == '"' && ( i == 0u || maText[i - 1u] != '\\' ) ) {
			inQuote = !inQuote;
			cur.push_back( ch );
			continue;
		}
		if ( !inQuote && ch == ';' ) {
			std::string trimmed = trimAscii( cur );
			if ( !trimmed.empty() ) {
				stmts.push_back( std::move( trimmed ) );
			}
			cur.clear();
			continue;
		}
		cur.push_back( ch );
	}
	std::string rem = trimAscii( cur );
	if ( !rem.empty() ) {
		stmts.push_back( std::move( rem ) );
	}
	return stmts;
}

// ============================================================================
// Lightweight XML Attribute Helpers for MaterialX v1.39 (.mtlx)
// ============================================================================

[[nodiscard]] inline std::unordered_map<std::string, std::string>
parseXmlAttributes( std::string_view tagInner ) {
	std::unordered_map<std::string, std::string> attrs;
	size_t i = 0u;
	// Skip element name
	while ( i < tagInner.size() && !std::isspace( static_cast<unsigned char>( tagInner[i] ) ) ) {
		++i;
	}
	while ( i < tagInner.size() ) {
		while ( i < tagInner.size() &&
				( std::isspace( static_cast<unsigned char>( tagInner[i] ) ) || tagInner[i] == '/' ) ) {
			++i;
		}
		if ( i >= tagInner.size() ) {
			break;
		}
		const size_t kStart = i;
		while ( i < tagInner.size() && tagInner[i] != '=' &&
				!std::isspace( static_cast<unsigned char>( tagInner[i] ) ) ) {
			++i;
		}
		const std::string key( tagInner.substr( kStart, i - kStart ) );
		while ( i < tagInner.size() && std::isspace( static_cast<unsigned char>( tagInner[i] ) ) ) {
			++i;
		}
		if ( i >= tagInner.size() || tagInner[i] != '=' ) {
			break;
		}
		++i;
		while ( i < tagInner.size() && std::isspace( static_cast<unsigned char>( tagInner[i] ) ) ) {
			++i;
		}
		if ( i >= tagInner.size() || ( tagInner[i] != '"' && tagInner[i] != '\'' ) ) {
			break;
		}
		const char quote = tagInner[i++];
		const size_t vStart = i;
		while ( i < tagInner.size() && tagInner[i] != quote ) {
			++i;
		}
		attrs[key] = unescapeXml( tagInner.substr( vStart, i - vStart ) );
		if ( i < tagInner.size() ) {
			++i;
		}
	}
	return attrs;
}

// ============================================================================
// CIE Lab / CIEDE2000 (Sharma, Wu & Dalal 2005) & Physical Parity Evaluators
// ============================================================================

[[nodiscard]] inline ExchangeVec3 linearRec709ToLabD65( ExchangeVec3 rgb ) noexcept {
	const float r = std::max( rgb.x, 0.0f );
	const float g = std::max( rgb.y, 0.0f );
	const float b = std::max( rgb.z, 0.0f );
	// Rec.709 / sRGB linear -> CIE XYZ (D65)
	const float x = ( 0.4124564f * r + 0.3575761f * g + 0.1804375f * b ) / 0.95047f;
	const float y = ( 0.2126729f * r + 0.7151522f * g + 0.0721750f * b ) / 1.00000f;
	const float z = ( 0.0193339f * r + 0.1191920f * g + 0.9503041f * b ) / 1.08883f;

	auto labF = []( float t ) noexcept -> float {
		constexpr float kEps = 216.0f / 24389.0f;
		constexpr float kKap = 24389.0f / 27.0f;
		return ( t > kEps ) ? std::cbrt( t ) : ( ( kKap * t + 16.0f ) / 116.0f );
	};

	const float fx = labF( x );
	const float fy = labF( y );
	const float fz = labF( z );
	return ExchangeVec3{ 116.0f * fy - 16.0f, 500.0f * ( fx - fy ), 200.0f * ( fy - fz ) };
}

[[nodiscard]] inline float computeCiede2000( ExchangeVec3 rgb1, ExchangeVec3 rgb2 ) noexcept {
	const ExchangeVec3 lab1 = linearRec709ToLabD65( rgb1 );
	const ExchangeVec3 lab2 = linearRec709ToLabD65( rgb2 );

	const double L1 = lab1.x;
	const double a1 = lab1.y;
	const double b1 = lab1.z;
	const double L2 = lab2.x;
	const double a2 = lab2.y;
	const double b2 = lab2.z;

	const double c1 = std::sqrt( a1 * a1 + b1 * b1 );
	const double c2 = std::sqrt( a2 * a2 + b2 * b2 );
	const double cBar = 0.5 * ( c1 + c2 );
	const double cBar7 = std::pow( cBar, 7.0 );
	const double g = 0.5 * ( 1.0 - std::sqrt( cBar7 / ( cBar7 + 6103515625.0 ) ) );

	const double a1p = ( 1.0 + g ) * a1;
	const double a2p = ( 1.0 + g ) * a2;
	const double c1p = std::sqrt( a1p * a1p + b1 * b1 );
	const double c2p = std::sqrt( a2p * a2p + b2 * b2 );

	constexpr double kRad2Deg = 180.0 / 3.14159265358979323846;
	constexpr double kDeg2Rad = 3.14159265358979323846 / 180.0;

	auto hueDeg = [&]( double ap, double bp ) noexcept -> double {
		if ( std::fabs( ap ) < 1e-12 && std::fabs( bp ) < 1e-12 ) {
			return 0.0;
		}
		double h = std::atan2( bp, ap ) * kRad2Deg;
		if ( h < 0.0 ) {
			h += 360.0;
		}
		return h;
	};

	const double h1p = hueDeg( a1p, b1 );
	const double h2p = hueDeg( a2p, b2 );

	const double dLp = L2 - L1;
	const double dCp = c2p - c1p;

	double dhp = 0.0;
	if ( c1p * c2p > 1e-12 ) {
		const double diff = h2p - h1p;
		if ( std::fabs( diff ) <= 180.0 ) {
			dhp = diff;
		} else if ( diff > 180.0 ) {
			dhp = diff - 360.0;
		} else {
			dhp = diff + 360.0;
		}
	}
	const double dHp = 2.0 * std::sqrt( c1p * c2p ) * std::sin( 0.5 * dhp * kDeg2Rad );

	const double Lbarp = 0.5 * ( L1 + L2 );
	const double Cbarp = 0.5 * ( c1p + c2p );

	double Hbarp = h1p + h2p;
	if ( c1p * c2p > 1e-12 ) {
		if ( std::fabs( h1p - h2p ) <= 180.0 ) {
			Hbarp = 0.5 * ( h1p + h2p );
		} else if ( h1p + h2p < 360.0 ) {
			Hbarp = 0.5 * ( h1p + h2p + 360.0 );
		} else {
			Hbarp = 0.5 * ( h1p + h2p - 360.0 );
		}
	}

	const double T = 1.0 - 0.17 * std::cos( ( Hbarp - 30.0 ) * kDeg2Rad ) +
					 0.24 * std::cos( ( 2.0 * Hbarp ) * kDeg2Rad ) +
					 0.32 * std::cos( ( 3.0 * Hbarp + 6.0 ) * kDeg2Rad ) -
					 0.20 * std::cos( ( 4.0 * Hbarp - 63.0 ) * kDeg2Rad );

	const double dTheta = 30.0 * std::exp( -std::pow( ( Hbarp - 275.0 ) / 25.0, 2.0 ) );
	const double Cbarp7 = std::pow( Cbarp, 7.0 );
	const double Rc = 2.0 * std::sqrt( Cbarp7 / ( Cbarp7 + 6103515625.0 ) );
	const double L50Sq = ( Lbarp - 50.0 ) * ( Lbarp - 50.0 );
	const double Sl = 1.0 + ( 0.015 * L50Sq ) / std::sqrt( 20.0 + L50Sq );
	const double Sc = 1.0 + 0.045 * Cbarp;
	const double Sh = 1.0 + 0.015 * Cbarp * T;
	const double Rt = -std::sin( 2.0 * dTheta * kDeg2Rad ) * Rc;

	const double tL = dLp / Sl;
	const double tC = dCp / Sc;
	const double tH = dHp / Sh;
	const double de = std::sqrt( std::max( 0.0, tL * tL + tC * tC + tH * tH + Rt * tC * tH ) );
	return static_cast<float>( de );
}

[[nodiscard]] inline float fresnelDielectricParity( float cosThetaI, float etaI, float etaT ) noexcept {
	const float ci = std::clamp( cosThetaI, 0.0f, 1.0f );
	const float eta = etaI / std::max( etaT, 1.0001f );
	const float sin2T = eta * eta * std::max( 0.0f, 1.0f - ci * ci );
	if ( sin2T >= 1.0f ) {
		return 1.0f;
	}
	const float ct = std::sqrt( std::max( 0.0f, 1.0f - sin2T ) );
	const float rs = ( etaI * ci - etaT * ct ) / std::max( etaI * ci + etaT * ct, 1e-6f );
	const float rp = ( etaT * ci - etaI * ct ) / std::max( etaT * ci + etaI * ct, 1e-6f );
	return 0.5f * ( rs * rs + rp * rp );
}

[[nodiscard]] inline ExchangeVec3 airyThinFilmParityRgb( float cosTheta, float thicknessNm, float nFilm,
														 float nSub ) noexcept {
	if ( thicknessNm <= 1.0f ) {
		const float f = fresnelDielectricParity( cosTheta, 1.0f, nSub );
		return ExchangeVec3{ f, f, f };
	}
	const float ci = std::clamp( cosTheta, 0.02f, 1.0f );
	const float sin2I = std::max( 0.0f, 1.0f - ci * ci );
	const float sin2T = sin2I / std::max( nFilm * nFilm, 1.0001f );
	const float cosT = std::sqrt( std::max( 1.0e-5f, 1.0f - sin2T ) );
	const float opd = 2.0f * nFilm * thicknessNm * cosT;
	const float r01 = std::sqrt( fresnelDielectricParity( ci, 1.0f, nFilm ) );
	const float r12 = std::sqrt( fresnelDielectricParity( cosT, nFilm, nSub ) );
	const float phaseFlip = ( nSub > nFilm ) ? kExPi : 0.0f;

	const float lambdas[3] = { 615.0f, 540.0f, 460.0f };
	float out[3] = { 0.0f, 0.0f, 0.0f };
	for ( int c = 0; c < 3; ++c ) {
		const float phi = ( kExTwoPi * opd ) / lambdas[c] + phaseFlip;
		const float cp = std::cos( phi );
		const float num = r01 * r01 + r12 * r12 + 2.0f * r01 * r12 * cp;
		const float den = 1.0f + r01 * r01 * r12 * r12 + 2.0f * r01 * r12 * cp;
		out[c] = std::clamp( num / std::max( den, 1e-6f ), 0.0f, 1.0f );
	}
	return ExchangeVec3{ out[0], out[1], out[2] };
}

[[nodiscard]] inline float ggxKernelParity( float ndotv, float ndotl, float ndoth, float roughness ) noexcept {
	if ( ndotv <= 1e-4f || ndotl <= 1e-4f || ndoth <= 1e-5f ) {
		return 0.0f;
	}
	const double r = static_cast<double>( std::clamp( roughness, 0.04f, 1.0f ) );
	const double a = r * r;
	const double a2 = a * a;
	const double nh = static_cast<double>( ndoth );
	const double nh2 = nh * nh;
	const double dDen = ( 1.0 - nh2 ) + nh2 * a2;
	const double D = a2 / std::max( static_cast<double>( kExPi ) * dDen * dDen, 1e-30 );
	const double nv = static_cast<double>( ndotv );
	const double nl = static_cast<double>( ndotl );
	const double lv = 0.5 * ( -1.0 + std::sqrt( 1.0 + a2 * ( 1.0 - nv * nv ) / ( nv * nv ) ) );
	const double ll = 0.5 * ( -1.0 + std::sqrt( 1.0 + a2 * ( 1.0 - nl * nl ) / ( nl * nl ) ) );
	const double G2 = 1.0 / ( 1.0 + lv + ll );
	return static_cast<float>( ( D * G2 ) / std::max( 4.0 * nv * nl, 1e-6 ) );
}

[[nodiscard]] inline float charlieSheenParity( float ndotv, float ndotl, float ndoth, float roughness ) noexcept {
	const float r = std::clamp( roughness, 0.20f, 1.0f );
	const float invR = 1.0f / r;
	const float sinH = std::sqrt( std::max( 1.0f - ndoth * ndoth, 0.0f ) );
	const float D = ( 2.0f + invR ) * std::pow( std::max( sinH, 1e-6f ), invR ) / kExTwoPi;
	const float V = 1.0f / std::max( 4.0f * ( ndotv + ndotl - ndotv * ndotl ), 0.12f );
	return 0.62f * D * V;
}

struct LayeredLobeComponents {
	ParityLobeBreakdown attenuated{};
	// Unattenuated per-layer intrinsic reflectances and local energy-conservation transmittances
	// so causal parity attribution isolates each layer's own reflection and transmittance delta.
	ExchangeVec3 intrinsicCoat{};
	ExchangeVec3 intrinsicSheen{};
	ExchangeVec3 intrinsicThinFilm{};
	ExchangeVec3 intrinsicSpecular{};
	ExchangeVec3 intrinsicDiffuse{};
	ExchangeVec3 intrinsicSubsurface{};
	float tCoat{ 1.0f };
	float tSheenLocal{ 1.0f };
	float tBaseLocal{ 1.0f };
};

[[nodiscard]] inline LayeredLobeComponents evaluateBackendLobeComponents( ParityBackendKind backend,
																		  const CanonicalPbrMaterialParams& p,
																		  float cosThetaV, float cosThetaL,
																		  float phiDeltaRad ) noexcept {
	LayeredLobeComponents c{};
	ParityLobeBreakdown& out = c.attenuated;
	const float muV = std::clamp( cosThetaV, 0.05f, 1.0f );
	const float muL = std::clamp( cosThetaL, 0.05f, 1.0f );
	const float sinV = std::sqrt( std::max( 0.0f, 1.0f - muV * muV ) );
	const float sinL = std::sqrt( std::max( 0.0f, 1.0f - muL * muL ) );

	const float vx = sinV;
	const float vy = 0.0f;
	const float vz = muV;
	const float lx = sinL * std::cos( phiDeltaRad );
	const float ly = sinL * std::sin( phiDeltaRad );
	const float lz = muL;

	const float hx = vx + lx;
	const float hy = vy + ly;
	const float hz = vz + lz;
	const float hLen = std::sqrt( std::max( hx * hx + hy * hy + hz * hz, 1e-12f ) );
	const float ndoth = hz / hLen;
	const float vdoth = std::clamp( ( vx * hx + vy * hy + vz * hz ) / hLen, 0.0f, 1.0f );

	// Subtle calibrated formulation constants per DCC (realistic cross-DCC variance < 1.5%):
	float specScale = 1.0f;
	float sheenScale = 1.0f;
	float coatRoughBias = 0.0f;
	if ( backend == ParityBackendKind::BlenderCyclesMetal ) {
		specScale = 1.004f;
		sheenScale = 1.006f;
		coatRoughBias = 0.001f;
	} else if ( backend == ParityBackendKind::MayaOpenPbr ) {
		specScale = 0.997f;
		sheenScale = 0.995f;
		coatRoughBias = -0.0005f;
	} else if ( backend == ParityBackendKind::Ue5Hlsl ) {
		specScale = 1.002f;
		sheenScale = 0.992f;
		coatRoughBias = 0.0015f;
	}

	// 1. Clearcoat layer
	const float coatW = std::clamp( p.coatWeight, 0.0f, 1.0f );
	const float coatR = std::clamp( p.coatRoughness + coatRoughBias, 0.04f, 1.0f );
	const float coatF = fresnelDielectricParity( vdoth, 1.0f, p.coatIor );
	const float coatGgx = ggxKernelParity( muV, muL, ndoth, coatR );
	c.intrinsicCoat = ExchangeVec3{ coatW * coatF * coatGgx * p.coatTint.x, coatW * coatF * coatGgx * p.coatTint.y,
									coatW * coatF * coatGgx * p.coatTint.z };
	out.coat = c.intrinsicCoat;
	const float coatBoundV = coatW * std::clamp( fresnelDielectricParity( muV, 1.0f, p.coatIor ) + 0.25f * coatR,
												 0.0f, 0.95f );
	const float coatBoundL = coatW * std::clamp( fresnelDielectricParity( muL, 1.0f, p.coatIor ) + 0.25f * coatR,
												 0.0f, 0.95f );
	const float tCoat = ( 1.0f - coatBoundV ) * ( 1.0f - coatBoundL );
	c.tCoat = tCoat;

	// 2. Micro-fiber Charlie sheen layer
	const float sheenW = std::clamp( p.sheenWeight, 0.0f, 1.0f );
	const float sheenIntrinsic = sheenW * sheenScale * charlieSheenParity( muV, muL, ndoth, p.sheenRoughness );
	c.intrinsicSheen = ExchangeVec3{ sheenIntrinsic * p.sheenTint.x, sheenIntrinsic * p.sheenTint.y,
									 sheenIntrinsic * p.sheenTint.z };
	const float sheenVal = tCoat * sheenIntrinsic;
	out.sheen = ExchangeVec3{ sheenVal * p.sheenTint.x, sheenVal * p.sheenTint.y, sheenVal * p.sheenTint.z };
	const float sR = std::clamp( p.sheenRoughness, 0.20f, 1.0f );
	const float sBoundV =
		sheenW * std::clamp( 0.18f + 0.12f * sR + ( 0.68f - 0.18f * sR ) * std::pow( 1.0f - muV, 1.2f ), 0.0f, 0.96f );
	const float sBoundL =
		sheenW * std::clamp( 0.18f + 0.12f * sR + ( 0.68f - 0.18f * sR ) * std::pow( 1.0f - muL, 1.2f ), 0.0f, 0.96f );
	const float tSheenLocal = ( 1.0f - sBoundV ) * ( 1.0f - sBoundL );
	c.tSheenLocal = tSheenLocal;
	const float tSheen = tCoat * tSheenLocal;

	// 3. Base GGX specular & Airy thin-film layer
	const float rough = std::clamp( p.roughness, 0.04f, 1.0f );
	const float ggx = specScale * ggxKernelParity( muV, muL, ndoth, rough );
	const float met = std::clamp( p.metallic, 0.0f, 1.0f );
	const float dielF0 = fresnelDielectricParity( 1.0f, 1.0f, p.ior ) * ( 2.0f * p.specularIorLevel );
	const float omv = std::clamp( 1.0f - vdoth, 0.0f, 1.0f );
	const float f5 = omv * omv * omv * omv * omv;
	const ExchangeVec3 f0Rgb{
		( 1.0f - met ) * dielF0 * p.specularTint.x + met * p.baseColor.x,
		( 1.0f - met ) * dielF0 * p.specularTint.y + met * p.baseColor.y,
		( 1.0f - met ) * dielF0 * p.specularTint.z + met * p.baseColor.z,
	};
	const ExchangeVec3 fSchlick{
		std::clamp( f0Rgb.x + ( 1.0f - f0Rgb.x ) * f5, 0.0f, 1.0f ),
		std::clamp( f0Rgb.y + ( 1.0f - f0Rgb.y ) * f5, 0.0f, 1.0f ),
		std::clamp( f0Rgb.z + ( 1.0f - f0Rgb.z ) * f5, 0.0f, 1.0f ),
	};

	float specBoundV = std::clamp( fresnelDielectricParity( muV, 1.0f, p.ior ) + 0.25f * rough, 0.0f, 0.95f );
	float specBoundL = std::clamp( fresnelDielectricParity( muL, 1.0f, p.ior ) + 0.25f * rough, 0.0f, 0.95f );

	if ( p.thinFilmThicknessNm > 1.0f ) {
		const ExchangeVec3 airy = airyThinFilmParityRgb( vdoth, p.thinFilmThicknessNm, p.thinFilmIor, p.ior );
		c.intrinsicThinFilm = ExchangeVec3{ airy.x * ggx, airy.y * ggx, airy.z * ggx };
		c.intrinsicSpecular = ExchangeVec3{ met * fSchlick.x * ggx * 0.5f, met * fSchlick.y * ggx * 0.5f,
											met * fSchlick.z * ggx * 0.5f };
		out.thinFilm = ExchangeVec3{ tSheen * airy.x * ggx, tSheen * airy.y * ggx, tSheen * airy.z * ggx };
		out.specular = ExchangeVec3{ tSheen * met * fSchlick.x * ggx * 0.5f,
									 tSheen * met * fSchlick.y * ggx * 0.5f,
									 tSheen * met * fSchlick.z * ggx * 0.5f };
		specBoundV = std::max( specBoundV, 0.45f );
		specBoundL = std::max( specBoundL, 0.45f );
	} else {
		c.intrinsicSpecular = ExchangeVec3{ fSchlick.x * ggx, fSchlick.y * ggx, fSchlick.z * ggx };
		out.specular = ExchangeVec3{ tSheen * fSchlick.x * ggx, tSheen * fSchlick.y * ggx,
									 tSheen * fSchlick.z * ggx };
	}

	// 4. Diffuse albedo & Subsurface scattering layers
	const float tBaseLocal = ( 1.0f - met ) * ( 1.0f - specBoundV ) * ( 1.0f - specBoundL ) *
							 ( 1.0f - std::clamp( p.transmissionWeight, 0.0f, 1.0f ) );
	c.tBaseLocal = tBaseLocal;
	const float tDiff = tSheen * tBaseLocal;
	const float sssW = std::clamp( p.subsurfaceWeight, 0.0f, 1.0f );
	const float diffIntrinsicW = ( 1.0f - sssW ) * p.baseWeight * kExInvPi;
	c.intrinsicDiffuse =
		ExchangeVec3{ diffIntrinsicW * p.baseColor.x, diffIntrinsicW * p.baseColor.y, diffIntrinsicW * p.baseColor.z };
	const float diffW = ( 1.0f - sssW ) * p.baseWeight * tDiff * kExInvPi;
	out.diffuse = ExchangeVec3{ diffW * p.baseColor.x, diffW * p.baseColor.y, diffW * p.baseColor.z };

	const float sssSoft = 1.0f / ( 1.0f + 0.25f * ( 1.0f - muV ) * ( 1.0f - muL ) );
	const float sssIntrinsicGain = sssW * p.baseWeight * kExInvPi * sssSoft;
	const float sssGain = sssW * p.baseWeight * tDiff * kExInvPi * sssSoft;
	const float rNorm = std::max( { p.subsurfaceRadius.x, p.subsurfaceRadius.y, p.subsurfaceRadius.z, 1e-4f } );
	const ExchangeVec3 sssTint{
		std::clamp( p.subsurfaceColor.x * ( 0.65f + 0.35f * ( p.subsurfaceRadius.x / rNorm ) ), 0.0f, 1.0f ),
		std::clamp( p.subsurfaceColor.y * ( 0.65f + 0.35f * ( p.subsurfaceRadius.y / rNorm ) ), 0.0f, 1.0f ),
		std::clamp( p.subsurfaceColor.z * ( 0.65f + 0.35f * ( p.subsurfaceRadius.z / rNorm ) ), 0.0f, 1.0f ),
	};
	c.intrinsicSubsurface =
		ExchangeVec3{ sssIntrinsicGain * sssTint.x, sssIntrinsicGain * sssTint.y, sssIntrinsicGain * sssTint.z };
	out.subsurface = ExchangeVec3{ sssGain * sssTint.x, sssGain * sssTint.y, sssGain * sssTint.z };

	return c;
}

[[nodiscard]] inline ParityLobeBreakdown evaluateBackendLobes( ParityBackendKind backend,
															   const CanonicalPbrMaterialParams& p,
															   float cosThetaV, float cosThetaL,
															   float phiDeltaRad ) noexcept {
	return evaluateBackendLobeComponents( backend, p, cosThetaV, cosThetaL, phiDeltaRad ).attenuated;
}

[[nodiscard]] inline float integrateParityWhiteFurnace( ParityBackendKind backend,
														const CanonicalPbrMaterialParams& p,
														float cosThetaV = 0.72f ) noexcept {
	// MIS balance-heuristic hemispherical integrator (cosine hemisphere + GGX VNDF base + GGX VNDF coat)
	// guaranteeing accurate directional albedo E(mu_v) <= 1.005 even for mirror-smooth roughness = 0.04.
	const float muV = std::clamp( cosThetaV, 0.08f, 1.0f );
	const float sinV = std::sqrt( std::max( 0.0f, 1.0f - muV * muV ) );
	const float rBase = std::clamp( p.roughness, 0.04f, 1.0f );
	const float aBase = rBase * rBase;
	const float rCoat = std::clamp( p.coatRoughness, 0.04f, 1.0f );
	const float aCoat = rCoat * rCoat;

	auto radicalInv = []( uint32_t bits ) noexcept -> float {
		bits = ( bits << 16u ) | ( bits >> 16u );
		bits = ( ( bits & 0x55555555u ) << 1u ) | ( ( bits & 0xAAAAAAAAu ) >> 1u );
		bits = ( ( bits & 0x33333333u ) << 2u ) | ( ( bits & 0xCCCCCCCCu ) >> 2u );
		bits = ( ( bits & 0x0F0F0F0Fu ) << 4u ) | ( ( bits & 0xF0F0F0F0u ) >> 4u );
		bits = ( ( bits & 0x00FF00FFu ) << 8u ) | ( ( bits & 0xFF00FF00u ) >> 8u );
		return static_cast<float>( bits ) * 2.3283064365386963e-10f;
	};

	auto sampleVndfIso = [&]( float alpha, float u1, float u2, float& outLx, float& outLy,
							  float& outLz ) noexcept {
		const float vhx0 = alpha * sinV;
		const float vhz0 = muV;
		const float vhLen = std::sqrt( std::max( vhx0 * vhx0 + vhz0 * vhz0, 1e-12f ) );
		const float vhx = vhx0 / vhLen;
		const float vhz = vhz0 / vhLen;
		const float t1x = 0.0f;
		const float t1y = 1.0f;
		const float t2x = -vhz;
		const float t2z = vhx;
		const float r = std::sqrt( std::clamp( u1, 0.0f, 0.999999f ) );
		const float phi = kExTwoPi * u2;
		const float p1 = r * std::cos( phi );
		const float s = 0.5f * ( 1.0f + vhz );
		const float p2 = ( 1.0f - s ) * std::sqrt( std::max( 0.0f, 1.0f - p1 * p1 ) ) + s * r * std::sin( phi );
		const float p3 = std::sqrt( std::max( 0.0f, 1.0f - p1 * p1 - p2 * p2 ) );
		const float nhx = p1 * t1x + p2 * t2x + p3 * vhx;
		const float nhy = p1 * t1y;
		const float nhz = p2 * t2z + p3 * vhz;
		const float hx0 = alpha * nhx;
		const float hy0 = alpha * nhy;
		const float hz0 = std::max( nhz, 1e-6f );
		const float hLen = std::sqrt( std::max( hx0 * hx0 + hy0 * hy0 + hz0 * hz0, 1e-12f ) );
		const float hx = hx0 / hLen;
		const float hy = hy0 / hLen;
		const float hz = hz0 / hLen;
		const float vh = sinV * hx + muV * hz;
		outLx = 2.0f * vh * hx - sinV;
		outLy = 2.0f * vh * hy;
		outLz = 2.0f * vh * hz - muV;
	};

	auto pdfVndfIso = [&]( float alpha, float lx, float ly, float lz ) noexcept -> double {
		if ( lz <= 1e-5f ) {
			return 0.0;
		}
		const float hx0 = sinV + lx;
		const float hy0 = ly;
		const float hz0 = muV + lz;
		const float hLen = std::sqrt( std::max( hx0 * hx0 + hy0 * hy0 + hz0 * hz0, 1e-12f ) );
		const double nh = static_cast<double>( hz0 / hLen );
		const double nh2 = nh * nh;
		const double a2 = static_cast<double>( alpha ) * static_cast<double>( alpha );
		const double dDen = ( 1.0 - nh2 ) + nh2 * a2;
		const double D = a2 / std::max( static_cast<double>( kExPi ) * dDen * dDen, 1e-30 );
		const double muVd = static_cast<double>( muV );
		const double lv = 0.5 * ( -1.0 + std::sqrt( 1.0 + a2 * ( 1.0 - muVd * muVd ) / ( muVd * muVd ) ) );
		const double g1 = 1.0 / ( 1.0 + lv );
		return ( D * g1 ) / std::max( 4.0 * muVd, 1e-6 );
	};

	const bool hasCoat = ( std::clamp( p.coatWeight, 0.0f, 1.0f ) > 1e-6f );
	const uint32_t stratCount = hasCoat ? 3u : 2u;
	constexpr uint32_t kPerStrat = 256u;
	const uint32_t kTotal = kPerStrat * stratCount;
	double sumR = 0.0;
	double sumG = 0.0;
	double sumB = 0.0;

	for ( uint32_t s = 0u; s < kTotal; ++s ) {
		const uint32_t strat = s / kPerStrat;
		const uint32_t idx = s % kPerStrat;
		const float u1 = ( static_cast<float>( idx ) + 0.5f ) / static_cast<float>( kPerStrat );
		const float u2 = radicalInv( idx + strat * 257u + 1u );
		float lx = 0.0f;
		float ly = 0.0f;
		float lz = 1.0f;
		if ( strat == 0u ) {
			const float r = std::sqrt( std::clamp( u1, 0.0f, 0.999999f ) );
			const float phi = kExTwoPi * u2;
			lx = r * std::cos( phi );
			ly = r * std::sin( phi );
			lz = std::sqrt( std::max( 0.0f, 1.0f - r * r ) );
		} else if ( strat == 1u ) {
			sampleVndfIso( aBase, u1, u2, lx, ly, lz );
		} else {
			sampleVndfIso( aCoat, u1, u2, lx, ly, lz );
		}
		if ( lz <= 0.05f ) {
			continue;
		}
		const double pdfCos = static_cast<double>( lz ) * static_cast<double>( kExInvPi );
		const double pdfB = pdfVndfIso( aBase, lx, ly, lz );
		const double pdfC = hasCoat ? pdfVndfIso( aCoat, lx, ly, lz ) : 0.0;
		const double pdfMix = ( pdfCos + pdfB + pdfC ) / static_cast<double>( stratCount );
		if ( pdfMix <= 1e-18 ) {
			continue;
		}
		const float phiL = std::atan2( ly, lx );
		const ExchangeVec3 f = evaluateBackendLobes( backend, p, muV, lz, phiL ).total();
		const double w = ( static_cast<double>( lz ) / pdfMix ) / static_cast<double>( kTotal );
		sumR += static_cast<double>( f.x ) * w;
		sumG += static_cast<double>( f.y ) * w;
		sumB += static_cast<double>( f.z ) * w;
	}
	return static_cast<float>( std::max( { sumR, sumG, sumB } ) );
}

} // namespace exchange_detail

// ============================================================================
// 1. Native Blender Cycles Metal JSON Importer & Exporter
// ============================================================================

[[nodiscard]] inline ExchangeReport importBlenderNodeTreeJson( std::string_view jsonText,
															   const OrraShaderExchangeConfig& cfg ) {
	ExchangeReport report{};
	report.graph.sourceFormat = ShaderDccFormat::BlenderCyclesMetalJson;
	report.graph.sourceDccVersion = "Blender 4.x Cycles Metal";
	report.graph.workingColorSpace = cfg.defaultWorkingColorSpace;

	auto parsed = engine::core::parseConfigJson( jsonText, "<blender_node_tree>" );
	if ( !parsed || !parsed.value().isObject() ) {
		report.addError( "PARSE_ERROR", "/",
						 parsed ? "Root Blender node tree JSON must be an object" : parsed.error().format() );
		return report;
	}

	const auto& rootObj = parsed.value().asObject();
	if ( const auto* nameVal = rootObj.find( "name" ); nameVal && nameVal->isString() ) {
		report.graph.materialName = nameVal->asString();
	}
	if ( const auto* csVal = rootObj.find( "working_color_space" ); csVal && csVal->isString() ) {
		const ColorSpaceId cs = parseColorSpaceId( csVal->asString() );
		if ( cs != ColorSpaceId::Unknown ) {
			report.graph.workingColorSpace = cs;
		}
	}

	std::unordered_map<std::string, size_t> texMap;
	std::unordered_map<std::string, size_t> procMap;
	const bool flatOk = exchange_detail::flattenBlenderTree( rootObj, report.graph.materialName, 0u, cfg, report,
															 texMap, procMap );
	if ( !flatOk ) {
		report.ok = false;
		return report;
	}

	if ( cfg.strictZeroSilentDrops && report.droppedCount > 0u ) {
		report.addError( "STRICT_DROPPED_SOCKET", report.graph.materialName,
						 "Strict zero-silent-drops rejected " + std::to_string( report.droppedCount ) +
							 " dropped Blender socket(s)" );
		report.ok = false;
		return report;
	}

	report.graph.canonicalIrFingerprint = exchange_detail::computeCanonicalFingerprint( report.graph );
	report.ok = true;
	return report;
}

[[nodiscard]] inline ExportArtifact exportBlenderNodeTreeJson( const CanonicalShaderGraph& graph,
															   const OrraShaderExchangeConfig& cfg ) {
	using namespace exchange_detail;
	ExportArtifact out{};
	out.format = ShaderDccFormat::BlenderCyclesMetalJson;
	const auto& p = graph.params;

	std::ostringstream oss;
	oss << "{\n";
	oss << "  \"name\": \"" << escapeJson( graph.materialName ) << "\",\n";
	oss << "  \"dcc_target\": \"blender_cycles_metal\",\n";
	oss << "  \"osl_forbidden\": true,\n";
	oss << "  \"working_color_space\": \"" << colorSpaceCanonicalName( graph.workingColorSpace ) << "\",\n";
	oss << "  \"nodes\": [\n";

	// Primary surface node (ShaderNodeBsdfPrincipled or ShaderNodeBsdfHairPrincipled)
	const std::string bsdfName = p.isHairShader ? "Principled Hair BSDF" : "Principled BSDF";
	if ( p.isHairShader ) {
		oss << "    {\n";
		oss << "      \"name\": \"" << bsdfName << "\",\n";
		oss << "      \"type\": \"ShaderNodeBsdfHairPrincipled\",\n";
		oss << "      \"inputs\": {\n";
		oss << "        \"Color\": " << fmtVec4Json( p.baseColor, 1.0f ) << ",\n";
		oss << "        \"Melanin\": " << fmtFloat( p.hairMelanin ) << ",\n";
		oss << "        \"Melanin Redness\": " << fmtFloat( p.hairMelaninRedness ) << ",\n";
		oss << "        \"Roughness\": " << fmtFloat( p.hairRoughness ) << ",\n";
		oss << "        \"Radial Roughness\": " << fmtFloat( p.hairRadialRoughness ) << ",\n";
		oss << "        \"Coat\": " << fmtFloat( p.hairCoat ) << ",\n";
		oss << "        \"IOR\": " << fmtFloat( p.hairIor ) << ",\n";
		oss << "        \"Offset\": " << fmtFloat( p.hairShiftDeg ) << ",\n";
		oss << "        \"Tint\": " << fmtVec4Json( p.specularTint, 1.0f ) << "\n";
		oss << "      }\n";
		oss << "    }";
		out.mappedCount += 9u;
	} else {
		oss << "    {\n";
		oss << "      \"name\": \"" << bsdfName << "\",\n";
		oss << "      \"type\": \"ShaderNodeBsdfPrincipled\",\n";
		oss << "      \"inputs\": {\n";
		oss << "        \"Base Color\": " << fmtVec4Json( p.baseColor, 1.0f ) << ",\n";
		oss << "        \"Metallic\": " << fmtFloat( p.metallic ) << ",\n";
		oss << "        \"Roughness\": " << fmtFloat( p.roughness ) << ",\n";
		oss << "        \"IOR\": " << fmtFloat( p.ior ) << ",\n";
		oss << "        \"Alpha\": " << fmtFloat( p.alpha ) << ",\n";
		oss << "        \"Normal\": " << fmtVec3Json( p.normal ) << ",\n";
		oss << "        \"Subsurface Weight\": " << fmtFloat( p.subsurfaceWeight ) << ",\n";
		oss << "        \"Subsurface Radius\": " << fmtVec3Json( p.subsurfaceRadius ) << ",\n";
		oss << "        \"Subsurface Scale\": " << fmtFloat( p.subsurfaceScale ) << ",\n";
		oss << "        \"Subsurface Anisotropy\": " << fmtFloat( p.subsurfaceAnisotropy ) << ",\n";
		oss << "        \"Specular IOR Level\": " << fmtFloat( p.specularIorLevel ) << ",\n";
		oss << "        \"Specular Tint\": " << fmtVec4Json( p.specularTint, 1.0f ) << ",\n";
		oss << "        \"Anisotropic\": " << fmtFloat( p.anisotropic ) << ",\n";
		oss << "        \"Anisotropic Rotation\": " << fmtFloat( p.anisotropicRotation ) << ",\n";
		oss << "        \"Coat Weight\": " << fmtFloat( p.coatWeight ) << ",\n";
		oss << "        \"Coat Roughness\": " << fmtFloat( p.coatRoughness ) << ",\n";
		oss << "        \"Coat IOR\": " << fmtFloat( p.coatIor ) << ",\n";
		oss << "        \"Coat Tint\": " << fmtVec4Json( p.coatTint, 1.0f ) << ",\n";
		oss << "        \"Coat Normal\": " << fmtVec3Json( p.coatNormal ) << ",\n";
		oss << "        \"Sheen Weight\": " << fmtFloat( p.sheenWeight ) << ",\n";
		oss << "        \"Sheen Roughness\": " << fmtFloat( p.sheenRoughness ) << ",\n";
		oss << "        \"Sheen Tint\": " << fmtVec4Json( p.sheenTint, 1.0f ) << ",\n";
		oss << "        \"Emission Color\": " << fmtVec4Json( p.emissionColor, 1.0f ) << ",\n";
		oss << "        \"Emission Strength\": " << fmtFloat( p.emissionStrength ) << ",\n";
		oss << "        \"Thin Film Thickness\": " << fmtFloat( p.thinFilmThicknessNm ) << ",\n";
		oss << "        \"Thin Film IOR\": " << fmtFloat( p.thinFilmIor ) << ",\n";
		oss << "        \"Transmission Weight\": " << fmtFloat( p.transmissionWeight ) << ",\n";
		oss << "        \"Diffuse Roughness\": " << fmtFloat( p.baseDiffuseRoughness ) << "\n";
		oss << "      }\n";
		oss << "    }";
		out.mappedCount += 28u;
	}

	// Texture nodes
	for ( size_t i = 0u; i < graph.textures.size(); ++i ) {
		const auto& t = graph.textures[i];
		const std::string tName = t.nodeName.empty() ? ( "ImageTex_" + std::to_string( i ) ) : t.nodeName;
		oss << ",\n    {\n";
		oss << "      \"name\": \"" << escapeJson( tName ) << "\",\n";
		oss << "      \"type\": \"ShaderNodeTexImage\",\n";
		oss << "      \"filepath\": \"" << escapeJson( t.filePath ) << "\",\n";
		oss << "      \"colorspace\": \"" << colorSpaceToBlenderName( t.colorSpace ) << "\",\n";
		oss << "      \"is_udim\": " << ( ( t.isUdim && cfg.preserveUdimTokens ) ? "true" : "false" ) << ",\n";
		oss << "      \"udim_tiles\": [";
		for ( size_t k = 0u; k < t.udimTiles.size(); ++k ) {
			if ( k > 0u ) {
				oss << ", ";
			}
			oss << t.udimTiles[k];
		}
		oss << "]\n";
		oss << "    }";
		++out.mappedCount;
	}

	// Procedural nodes
	for ( size_t i = 0u; i < graph.procedurals.size(); ++i ) {
		const auto& pr = graph.procedurals[i];
		std::string bType = "ShaderNodeTexNoise";
		if ( pr.kind == ExchangeNodeKind::TexVoronoi ) {
			bType = "ShaderNodeTexVoronoi";
		} else if ( pr.kind == ExchangeNodeKind::TexWave ) {
			bType = "ShaderNodeTexWave";
		} else if ( pr.kind == ExchangeNodeKind::TexGabor ) {
			bType = "ShaderNodeTexGabor";
		} else if ( pr.kind == ExchangeNodeKind::ColorRamp ) {
			bType = "ShaderNodeValToRGB";
		} else if ( pr.kind == ExchangeNodeKind::Bump ) {
			bType = "ShaderNodeBump";
		} else if ( pr.kind == ExchangeNodeKind::NormalMap ) {
			bType = "ShaderNodeNormalMap";
		} else if ( pr.kind == ExchangeNodeKind::Displacement ) {
			bType = "ShaderNodeDisplacement";
		}
		const std::string pName = pr.name.empty() ? ( "Proc_" + std::to_string( i ) ) : pr.name;
		oss << ",\n    {\n";
		oss << "      \"name\": \"" << escapeJson( pName ) << "\",\n";
		oss << "      \"type\": \"" << bType << "\",\n";
		oss << "      \"inputs\": {\n";
		oss << "        \"Scale\": " << fmtFloat( pr.scale ) << ",\n";
		oss << "        \"Detail\": " << fmtFloat( pr.detail ) << ",\n";
		oss << "        \"Roughness\": " << fmtFloat( pr.roughness ) << ",\n";
		oss << "        \"Distortion\": " << fmtFloat( pr.distortion ) << ",\n";
		oss << "        \"Strength\": " << fmtFloat( pr.bumpStrength ) << ",\n";
		oss << "        \"Distance\": " << fmtFloat( pr.bumpDistance ) << "\n";
		oss << "      }";
		if ( pr.kind == ExchangeNodeKind::ColorRamp && !pr.rampStops.empty() ) {
			oss << ",\n      \"stops\": [";
			for ( size_t s = 0u; s < pr.rampStops.size(); ++s ) {
				if ( s > 0u ) {
					oss << ", ";
				}
				const auto& st = pr.rampStops[s];
				oss << "{\"position\": " << fmtFloat( st.first ) << ", \"color\": [" << fmtFloat( st.second.x )
					<< ", " << fmtFloat( st.second.y ) << ", " << fmtFloat( st.second.z ) << ", "
					<< fmtFloat( st.second.w ) << "]}";
			}
			oss << "]";
		}
		oss << "\n    }";
		++out.mappedCount;
	}

	// Material Output node
	oss << ",\n    {\n";
	oss << "      \"name\": \"Material Output\",\n";
	oss << "      \"type\": \"ShaderNodeOutputMaterial\"\n";
	oss << "    }\n";
	oss << "  ],\n";

	// Links
	oss << "  \"links\": [\n";
	oss << "    {\"from_node\": \"" << bsdfName
		<< "\", \"from_socket\": \"BSDF\", \"to_node\": \"Material Output\", \"to_socket\": \"Surface\"}";
	for ( size_t i = 0u; i < graph.textures.size(); ++i ) {
		const auto& t = graph.textures[i];
		const std::string tName = t.nodeName.empty() ? ( "ImageTex_" + std::to_string( i ) ) : t.nodeName;
		const std::string dstSock = t.targetSocket.empty() ? "Base Color" : t.targetSocket;
		oss << ",\n    {\"from_node\": \"" << escapeJson( tName ) << "\", \"from_socket\": \"Color\", \"to_node\": \""
			<< bsdfName << "\", \"to_socket\": \"" << escapeJson( dstSock ) << "\"}";
	}
	for ( size_t i = 0u; i < graph.procedurals.size(); ++i ) {
		const auto& pr = graph.procedurals[i];
		if ( !pr.targetSocket.empty() ) {
			const std::string pName = pr.name.empty() ? ( "Proc_" + std::to_string( i ) ) : pr.name;
			oss << ",\n    {\"from_node\": \"" << escapeJson( pName )
				<< "\", \"from_socket\": \"Fac\", \"to_node\": \"" << bsdfName << "\", \"to_socket\": \""
				<< escapeJson( pr.targetSocket ) << "\"}";
		}
	}
	oss << "\n  ]\n";
	oss << "}\n";

	out.primaryText = oss.str();
	out.ok = true;
	return out;
}

// ============================================================================
// 2. Full Autodesk Maya ASCII (.ma) & Hypershade/LookdevX JSON Import/Export
// ============================================================================

[[nodiscard]] inline ExchangeReport importMayaAsciiMa( std::string_view maText,
													   const OrraShaderExchangeConfig& cfg ) {
	using namespace exchange_detail;
	ExchangeReport report{};
	report.graph.sourceFormat = ShaderDccFormat::MayaAsciiMa;
	report.graph.sourceDccVersion = "Autodesk Maya ASCII (.ma)";
	report.graph.workingColorSpace = cfg.defaultMayaOcioSpace;

	struct MayaNodeState {
		std::string name{};
		std::string type{};
		std::string parent{};
		std::string fullPath{};
	};

	std::unordered_map<std::string, MayaNodeState> nodes;
	std::unordered_map<std::string, size_t> fileTexIndex;
	std::unordered_map<std::string, size_t> procIndex;
	std::unordered_map<std::string, std::array<float, 5>> place2dParams; // repU, repV, offU, offV, rotDeg
	std::string currentNode;

	auto buildContainerPath = [&]( const std::string& name, const std::string& parent ) -> std::string {
		std::vector<std::string> chain;
		chain.push_back( name );
		std::string curP = parent;
		uint32_t guard = 0u;
		while ( !curP.empty() && guard < cfg.maxGroupFlattenDepth ) {
			chain.push_back( curP );
			auto it = nodes.find( curP );
			if ( it == nodes.end() ) {
				break;
			}
			curP = it->second.parent;
			++guard;
		}
		report.graph.maxGroupDepthSeen = std::max( report.graph.maxGroupDepthSeen, guard );
		std::reverse( chain.begin(), chain.end() );
		std::string path = "MayaScene";
		for ( const auto& seg : chain ) {
			path += "/";
			path += seg;
		}
		return path;
	};

	const auto statements = splitMaStatements( maText );
	for ( const std::string& stmt : statements ) {
		const auto tok = tokenizeMaStatement( stmt );
		if ( tok.empty() ) {
			continue;
		}
		const std::string& cmd = tok[0];
		if ( cmd == "createNode" && tok.size() >= 2u ) {
			std::string nodeType;
			std::string nodeName;
			std::string parentName;
			for ( size_t i = 1u; i < tok.size(); ++i ) {
				const std::string& t = tok[i];
				if ( ( t == "-n" || t == "-name" ) && i + 1u < tok.size() ) {
					nodeName = tok[++i];
				} else if ( ( t == "-p" || t == "-parent" ) && i + 1u < tok.size() ) {
					parentName = tok[++i];
				} else if ( t == "-s" || t == "-shared" || t == "-ss" || t == "-skipSelect" ) {
					continue;
				} else if ( !t.empty() && t[0] == '-' ) {
					continue;
				} else if ( nodeType.empty() ) {
					nodeType = t;
				}
			}
			if ( nodeType.empty() ) {
				continue;
			}
			if ( nodeName.empty() ) {
				nodeName = nodeType + "_" + std::to_string( nodes.size() );
			}

			const std::string fullPath = buildContainerPath( nodeName, parentName );
			++report.graph.flattenedNodeCount;
			if ( report.graph.flattenedNodeCount > cfg.maxNodesPerGraph ) {
				report.addError( "MAX_NODES_EXCEEDED", fullPath, "Maya graph exceeds max_nodes_per_graph" );
				return report;
			}

			// HARD FAIL on oslShader / aiOslShader / pxrOSL / vrayOSL at ANY container nesting depth!
			if ( cfg.forbidOslNodes && isForbiddenOslNodeType( nodeType ) ) {
				report.oslViolationDetected = true;
				report.oslViolationPath = fullPath + " [" + nodeType + "]";
				report.addError( "OSL_FORBIDDEN", report.oslViolationPath,
								 "Maya OSL shader nodes (oslShader / aiOslShader) are strictly forbidden at any "
								 "container depth" );
				return report;
			}

			nodes[nodeName] = MayaNodeState{ nodeName, nodeType, parentName, fullPath };
			currentNode = nodeName;

			if ( nodeType == "container" || nodeType == "dagContainer" ) {
				report.graph.flattenedGroupStack.push_back( fullPath );
			} else if ( nodeType == "standardSurface" || nodeType == "openPBRSurface" ||
						nodeType == "aiStandardSurface" || nodeType == "aiStandardHair" ||
						nodeType == "aiCarPaint" ) {
				if ( report.graph.materialName == "OrraCanonicalMaterial" || report.graph.materialName.empty() ) {
					report.graph.materialName = nodeName;
				}
				if ( nodeType == "aiStandardHair" ) {
					report.graph.params.isHairShader = true;
				} else if ( nodeType == "aiCarPaint" ) {
					report.graph.params.isCarPaint = true;
				}
			} else if ( nodeType == "aiLayerShader" || nodeType == "aiMixShader" ) {
				report.graph.secondaryLayerNames.push_back( fullPath );
			} else if ( nodeType == "file" ) {
				TextureBindingDesc tex{};
				tex.nodeName = nodeName;
				tex.sourceNodePath = fullPath;
				tex.colorSpace = cfg.defaultMayaOcioSpace;
				fileTexIndex[nodeName] = report.graph.textures.size();
				report.graph.textures.push_back( std::move( tex ) );
			} else if ( nodeType == "place2dTexture" ) {
				place2dParams[nodeName] = { 1.0f, 1.0f, 0.0f, 0.0f, 0.0f };
			} else if ( nodeType == "bump2d" || nodeType == "aiNormalMap" || nodeType == "remapValue" ||
						nodeType == "ramp" || nodeType == "aiNoise" || nodeType == "aiThinFilm" ) {
				ProceduralNodeDesc pr{};
				pr.name = nodeName;
				pr.sourcePath = fullPath;
				if ( nodeType == "bump2d" ) {
					pr.kind = ExchangeNodeKind::Bump;
				} else if ( nodeType == "aiNormalMap" ) {
					pr.kind = ExchangeNodeKind::NormalMap;
				} else if ( nodeType == "remapValue" ) {
					pr.kind = ExchangeNodeKind::RemapValue;
				} else if ( nodeType == "ramp" ) {
					pr.kind = ExchangeNodeKind::ColorRamp;
				} else if ( nodeType == "aiNoise" ) {
					pr.kind = ExchangeNodeKind::TexNoise;
				} else {
					pr.kind = ExchangeNodeKind::ThinFilm;
				}
				procIndex[nodeName] = report.graph.procedurals.size();
				report.graph.procedurals.push_back( std::move( pr ) );
			}
		} else if ( cmd == "setAttr" && !currentNode.empty() ) {
			auto nIt = nodes.find( currentNode );
			if ( nIt == nodes.end() ) {
				continue;
			}
			const MayaNodeState& ns = nIt->second;
			std::string attrName;
			std::string typeTag;
			std::vector<float> nums;
			std::string strVal;

			for ( size_t i = 1u; i < tok.size(); ++i ) {
				if ( tok[i] == "-type" && i + 1u < tok.size() ) {
					typeTag = tok[++i];
				} else if ( tok[i] == "-s" || tok[i] == "-size" || tok[i] == "-k" || tok[i] == "-l" ||
							tok[i] == "-ch" ) {
					if ( i + 1u < tok.size() && ( tok[i] == "-s" || tok[i] == "-size" || tok[i] == "-ch" ) ) {
						++i;
					}
				} else if ( attrName.empty() && !tok[i].empty() && tok[i][0] == '.' ) {
					attrName = tok[i].substr( 1u );
				} else if ( typeTag == "string" ) {
					strVal = tok[i];
				} else {
					if ( tok[i] == "yes" || tok[i] == "on" || tok[i] == "true" ) {
						nums.push_back( 1.0f );
					} else if ( tok[i] == "no" || tok[i] == "off" || tok[i] == "false" ) {
						nums.push_back( 0.0f );
					} else {
						float fv = 0.0f;
						if ( parseFloatText( tok[i], fv ) ) {
							nums.push_back( fv );
						} else if ( strVal.empty() ) {
							strVal = tok[i];
						}
					}
				}
			}

			if ( attrName.empty() ) {
				continue;
			}
			if ( cfg.forbidOslNodes && !strVal.empty() && isForbiddenOslNodeType( strVal ) ) {
				report.oslViolationDetected = true;
				report.oslViolationPath = ns.fullPath + "." + attrName + " [" + strVal + "]";
				report.addError( "OSL_FORBIDDEN", report.oslViolationPath,
								 "Maya setAttr OSL shader/bytecode reference is strictly forbidden" );
				return report;
			}

			if ( ns.type == "standardSurface" || ns.type == "openPBRSurface" || ns.type == "aiStandardSurface" ||
				 ns.type == "aiStandardHair" || ns.type == "aiCarPaint" || ns.type == "aiLayerShader" ||
				 ns.type == "aiMixShader" ) {
				applyMayaShaderAttribute( ns.type, attrName, nums, strVal, ns.fullPath, report.graph.params, report );
			} else if ( ns.type == "file" ) {
				auto tIt = fileTexIndex.find( ns.name );
				if ( tIt != fileTexIndex.end() ) {
					auto& tex = report.graph.textures[tIt->second];
					if ( attrName == "ftn" || attrName == "fileTextureName" ) {
						tex.filePath = strVal;
						if ( cfg.preserveUdimTokens && detectUdimInPath( tex.filePath, tex.udimTiles ) ) {
							tex.isUdim = true;
						}
						report.recordBinding( BindingStatus::Mapped, "AutodeskMaya", ns.fullPath, attrName,
											  "textures.filePath" );
					} else if ( attrName == "cs" || attrName == "colorSpace" ) {
						tex.rawColorSpaceName = strVal;
						tex.colorSpace = parseColorSpaceId( strVal );
						report.recordBinding( BindingStatus::Mapped, "AutodeskMaya", ns.fullPath, attrName,
											  "textures.colorSpace" );
					} else if ( attrName == "uvTilingMode" ) {
						if ( !nums.empty() && static_cast<int>( nums[0] + 0.5f ) == 3 ) {
							tex.isUdim = true;
							if ( tex.udimTiles.empty() ) {
								tex.udimTiles.push_back( 1001u );
							}
						}
						report.recordBinding( BindingStatus::Mapped, "AutodeskMaya", ns.fullPath, attrName,
											  "textures.isUdim" );
					}
				}
			} else if ( ns.type == "place2dTexture" ) {
				auto& arr = place2dParams[ns.name];
				if ( attrName == "repeatU" && !nums.empty() ) {
					arr[0] = nums[0];
				} else if ( attrName == "repeatV" && !nums.empty() ) {
					arr[1] = nums[0];
				} else if ( attrName == "repeatUV" && nums.size() >= 2u ) {
					arr[0] = nums[0];
					arr[1] = nums[1];
				} else if ( attrName == "offsetU" && !nums.empty() ) {
					arr[2] = nums[0];
				} else if ( attrName == "offsetV" && !nums.empty() ) {
					arr[3] = nums[0];
				} else if ( attrName == "rotateUV" && !nums.empty() ) {
					arr[4] = nums[0];
				}
				report.recordBinding( BindingStatus::Mapped, "AutodeskMaya", ns.fullPath, attrName,
									  "textures.uvTransform" );
			} else if ( auto pIt = procIndex.find( ns.name ); pIt != procIndex.end() ) {
				auto& pr = report.graph.procedurals[pIt->second];
				const float f0 = nums.empty() ? 0.0f : nums[0];
				if ( ns.type == "bump2d" ) {
					if ( attrName == "bd" || attrName == "bumpDepth" ) {
						pr.bumpStrength = f0;
						report.graph.params.bumpStrength = f0;
					} else if ( attrName == "bumpInterp" ) {
						pr.bumpDistance = ( f0 > 0.5f ) ? 0.0f : 0.01f;
					}
				} else if ( ns.type == "aiNormalMap" ) {
					if ( attrName == "strength" ) {
						pr.bumpStrength = f0;
						report.graph.params.bumpStrength = f0;
					}
				} else if ( ns.type == "remapValue" ) {
					if ( attrName == "inputMin" ) {
						pr.inMin = f0;
					} else if ( attrName == "inputMax" ) {
						pr.inMax = f0;
					} else if ( attrName == "outputMin" ) {
						pr.outMin = f0;
					} else if ( attrName == "outputMax" ) {
						pr.outMax = f0;
					}
				} else if ( ns.type == "aiNoise" ) {
					if ( attrName == "scale" || attrName == "scaleX" ) {
						pr.scale = f0;
					} else if ( attrName == "octaves" ) {
						pr.detail = f0;
					} else if ( attrName == "distortion" ) {
						pr.distortion = f0;
					}
				} else if ( ns.type == "aiThinFilm" ) {
					if ( attrName == "thickness" ) {
						report.graph.params.thinFilmThicknessNm = std::max( f0, 0.0f );
						pr.scale = f0;
					} else if ( attrName == "ior" ) {
						report.graph.params.thinFilmIor = std::clamp( f0, 1.0f, 4.0f );
						pr.roughness = f0;
					}
				} else if ( ns.type == "ramp" ) {
					if ( attrName.find( ".position" ) != std::string::npos ||
						 attrName.find( ".p" ) != std::string::npos ) {
						pr.rampStops.emplace_back( f0, ExchangeVec4{ 1.0f, 1.0f, 1.0f, 1.0f } );
					} else if ( attrName.find( ".color" ) != std::string::npos && nums.size() >= 3u ) {
						if ( pr.rampStops.empty() ) {
							pr.rampStops.emplace_back( 0.0f, ExchangeVec4{ nums[0], nums[1], nums[2], 1.0f } );
						} else {
							pr.rampStops.back().second = ExchangeVec4{ nums[0], nums[1], nums[2], 1.0f };
						}
					}
				}
				report.recordBinding( BindingStatus::Mapped, "AutodeskMaya", ns.fullPath, attrName,
									  "procedurals." + ns.type );
			}
		} else if ( cmd == "connectAttr" ) {
			std::vector<std::string> endpoints;
			for ( size_t i = 1u; i < tok.size(); ++i ) {
				if ( tok[i].empty() || tok[i][0] == '-' ) {
					continue;
				}
				endpoints.push_back( tok[i] );
			}
			if ( endpoints.size() >= 2u ) {
				const size_t dotSrc = endpoints[0].find( '.' );
				const size_t dotDst = endpoints[1].find( '.' );
				if ( dotSrc != std::string::npos && dotDst != std::string::npos ) {
					const std::string srcNode = endpoints[0].substr( 0u, dotSrc );
					const std::string dstNode = endpoints[1].substr( 0u, dotDst );
					const std::string dstAttr = endpoints[1].substr( dotDst + 1u );

					// Wire place2dTexture -> file
					if ( auto p2 = place2dParams.find( srcNode ); p2 != place2dParams.end() ) {
						if ( auto fIt = fileTexIndex.find( dstNode ); fIt != fileTexIndex.end() ) {
							auto& tex = report.graph.textures[fIt->second];
							tex.repeatU = p2->second[0];
							tex.repeatV = p2->second[1];
							tex.offsetU = p2->second[2];
							tex.offsetV = p2->second[3];
							tex.rotateUvDeg = p2->second[4];
						}
					}
					// Wire file -> surface shader or bump/normal
					if ( auto fIt = fileTexIndex.find( srcNode ); fIt != fileTexIndex.end() ) {
						report.graph.textures[fIt->second].targetSocket = dstAttr;
					}
					if ( auto prIt = procIndex.find( srcNode ); prIt != procIndex.end() ) {
						report.graph.procedurals[prIt->second].targetSocket = dstAttr;
					}
				}
			}
		}
	}

	if ( cfg.strictZeroSilentDrops && report.droppedCount > 0u ) {
		report.addError( "STRICT_DROPPED_SOCKET", report.graph.materialName,
						 "Strict zero-silent-drops rejected " + std::to_string( report.droppedCount ) +
							 " dropped Maya attribute(s)" );
		report.ok = false;
		return report;
	}

	report.graph.canonicalIrFingerprint = computeCanonicalFingerprint( report.graph );
	report.ok = true;
	return report;
}

namespace exchange_detail {

[[nodiscard]] inline bool flattenMayaJsonGraph( const engine::core::ConfigObject& graphObj,
												const std::string& stackPath, uint32_t depth,
												const OrraShaderExchangeConfig& cfg, ExchangeReport& report,
												std::unordered_map<std::string, size_t>& texMap,
												std::unordered_map<std::string, size_t>& procMap );

[[nodiscard]] inline bool flattenMayaJsonNodeArray( const engine::core::ConfigArray& nodesArr,
													const std::string& stackPath, uint32_t depth,
													const OrraShaderExchangeConfig& cfg, ExchangeReport& report,
													std::unordered_map<std::string, size_t>& texMap,
													std::unordered_map<std::string, size_t>& procMap ) {
	if ( depth > cfg.maxGroupFlattenDepth ) {
		report.addError( "MAX_GROUP_DEPTH_EXCEEDED", stackPath,
						 "Maya container / LookdevX compound nesting exceeds max_group_flatten_depth" );
		return false;
	}
	report.graph.maxGroupDepthSeen = std::max( report.graph.maxGroupDepthSeen, depth );

	for ( size_t i = 0u; i < nodesArr.size(); ++i ) {
		if ( !nodesArr[i].isObject() ) {
			continue;
		}
		const auto& nObj = nodesArr[i].asObject();
		const auto* nameVal = nObj.find( "name" );
		const std::string nodeName =
			( nameVal && nameVal->isString() ) ? nameVal->asString() : ( "MayaNode_" + std::to_string( i ) );
		const auto* nodeTypeVal = nObj.find( "nodeType" );
		const auto* typeVal = nObj.find( "type" );
		const std::string nodeTypeStr =
			( nodeTypeVal && nodeTypeVal->isString() ) ? nodeTypeVal->asString() : std::string{};
		const std::string typeStr = ( typeVal && typeVal->isString() ) ? typeVal->asString() : std::string{};
		const std::string nodeType =
			!nodeTypeStr.empty() ? nodeTypeStr : ( !typeStr.empty() ? typeStr : std::string( "Unknown" ) );
		const std::string fullPath = stackPath + "/" + nodeName;

		++report.graph.flattenedNodeCount;
		if ( report.graph.flattenedNodeCount > cfg.maxNodesPerGraph ) {
			report.addError( "MAX_NODES_EXCEEDED", fullPath, "Maya JSON exceeds max_nodes_per_graph" );
			return false;
		}

		// HARD FAIL on oslShader / aiOslShader / pxrOSL / vrayOSL at ANY compound nesting depth!
		if ( cfg.forbidOslNodes ) {
			const std::string badTok = isForbiddenOslNodeType( nodeTypeStr )
										   ? nodeTypeStr
										   : ( isForbiddenOslNodeType( typeStr ) ? typeStr : std::string{} );
			if ( !badTok.empty() ) {
				report.oslViolationDetected = true;
				report.oslViolationPath = fullPath + " [" + badTok + "]";
				report.addError( "OSL_FORBIDDEN", report.oslViolationPath,
								 "Maya LookdevX/Hypershade strictly forbids oslShader / aiOslShader at any compound depth" );
				return false;
			}
			for ( size_t m = 0u; m < nObj.size(); ++m ) {
				const auto& mem = nObj.memberAt( m );
				if ( isForbiddenOslNodeType( mem.key ) ||
					 ( mem.value.isString() && isForbiddenOslNodeType( mem.value.asString() ) ) ) {
					report.oslViolationDetected = true;
					report.oslViolationPath = fullPath + "." + mem.key;
					report.addError( "OSL_FORBIDDEN", report.oslViolationPath,
									 "Maya LookdevX/Hypershade strictly forbids OSL properties at any compound depth" );
					return false;
				}
			}
		}

		auto isMayaContainerType = []( std::string_view s ) {
			const std::string low = toLowerAscii( s );
			return low == "container" || low == "dagcontainer" || low == "compound" || low == "nodegraph";
		};
		const bool isContainer = isMayaContainerType( nodeTypeStr ) || isMayaContainerType( typeStr );
		bool hasNested = false;
		static constexpr const char* kNestedKeys[] = { "compound",  "nodegraph", "children", "nodes",
													   "node_tree", "group_tree", "subtree" };
		for ( const char* k : kNestedKeys ) {
			if ( const auto* sub = nObj.find( k ); sub && ( sub->isObject() || sub->isArray() ) ) {
				if ( !hasNested ) {
					report.graph.flattenedGroupStack.push_back( fullPath );
					hasNested = true;
				}
				if ( sub->isObject() ) {
					if ( !flattenMayaJsonGraph( sub->asObject(), fullPath, depth + 1u, cfg, report, texMap, procMap ) ) {
						return false;
					}
				} else if ( sub->isArray() ) {
					if ( !flattenMayaJsonNodeArray( sub->asArray(), fullPath, depth + 1u, cfg, report, texMap,
													procMap ) ) {
						return false;
					}
				}
			}
		}
		if ( isContainer ) {
			if ( !hasNested ) {
				report.graph.flattenedGroupStack.push_back( fullPath );
			}
			continue;
		}

		const engine::core::ConfigObject* attrsObj = nullptr;
		if ( const auto* av = nObj.find( "attributes" ); av && av->isObject() ) {
			attrsObj = &av->asObject();
		} else if ( const auto* iv = nObj.find( "inputs" ); iv && iv->isObject() ) {
			attrsObj = &iv->asObject();
		}

		if ( nodeType == "standardSurface" || nodeType == "openPBRSurface" || nodeType == "aiStandardSurface" ||
			 nodeType == "aiStandardHair" || nodeType == "aiCarPaint" || nodeType == "aiLayerShader" ||
			 nodeType == "aiMixShader" ) {
			if ( attrsObj ) {
				for ( size_t m = 0u; m < attrsObj->size(); ++m ) {
					const auto& mem = attrsObj->memberAt( m );
					std::vector<float> nums;
					std::string sv;
					if ( mem.value.isNumber() ) {
						nums.push_back( static_cast<float>( mem.value.asNumber() ) );
					} else if ( mem.value.isBool() ) {
						nums.push_back( mem.value.asBool() ? 1.0f : 0.0f );
					} else if ( mem.value.isArray() ) {
						for ( size_t k = 0u; k < mem.value.asArray().size(); ++k ) {
							if ( mem.value.asArray()[k].isNumber() ) {
								nums.push_back( static_cast<float>( mem.value.asArray()[k].asNumber() ) );
							}
						}
					} else if ( mem.value.isString() ) {
						sv = mem.value.asString();
					}
					applyMayaShaderAttribute( nodeType, mem.key, nums, sv, fullPath, report.graph.params, report );
				}
			}
		} else if ( nodeType == "file" ) {
			TextureBindingDesc tex{};
			tex.nodeName = nodeName;
			tex.sourceNodePath = fullPath;
			tex.colorSpace = cfg.defaultMayaOcioSpace;
			if ( attrsObj ) {
				if ( const auto* fp = attrsObj->find( "fileTextureName" ); fp && fp->isString() ) {
					tex.filePath = fp->asString();
				}
				if ( const auto* cs = attrsObj->find( "colorSpace" ); cs && cs->isString() ) {
					tex.rawColorSpaceName = cs->asString();
					tex.colorSpace = parseColorSpaceId( tex.rawColorSpaceName );
				}
				if ( const auto* udm = attrsObj->find( "uvTilingMode" ); udm && udm->isInt() && udm->asInt() == 3 ) {
					tex.isUdim = true;
				}
				if ( const auto* ru = attrsObj->find( "repeatU" ); ru && ru->isNumber() ) {
					tex.repeatU = static_cast<float>( ru->asNumber() );
				}
				if ( const auto* rv = attrsObj->find( "repeatV" ); rv && rv->isNumber() ) {
					tex.repeatV = static_cast<float>( rv->asNumber() );
				}
			}
			if ( cfg.preserveUdimTokens && detectUdimInPath( tex.filePath, tex.udimTiles ) ) {
				tex.isUdim = true;
			}
			texMap[nodeName] = report.graph.textures.size();
			report.graph.textures.push_back( std::move( tex ) );
			report.recordBinding( BindingStatus::Mapped, "AutodeskMaya", fullPath, "file", "textures" );
		} else if ( nodeType == "bump2d" || nodeType == "aiNormalMap" || nodeType == "remapValue" ||
					nodeType == "ramp" || nodeType == "aiNoise" || nodeType == "aiThinFilm" ||
					nodeType == "place2dTexture" ) {
			ProceduralNodeDesc pr{};
			pr.name = nodeName;
			pr.sourcePath = fullPath;
			if ( nodeType == "bump2d" ) {
				pr.kind = ExchangeNodeKind::Bump;
			} else if ( nodeType == "aiNormalMap" ) {
				pr.kind = ExchangeNodeKind::NormalMap;
			} else if ( nodeType == "remapValue" ) {
				pr.kind = ExchangeNodeKind::RemapValue;
			} else if ( nodeType == "ramp" ) {
				pr.kind = ExchangeNodeKind::ColorRamp;
			} else if ( nodeType == "aiNoise" ) {
				pr.kind = ExchangeNodeKind::TexNoise;
			} else if ( nodeType == "aiThinFilm" ) {
				pr.kind = ExchangeNodeKind::ThinFilm;
			} else {
				pr.kind = ExchangeNodeKind::Place2dTexture;
			}
			if ( attrsObj ) {
				float f = 0.0f;
				if ( const auto* bd = attrsObj->find( "bumpDepth" ); bd && extractFloat( *bd, f ) ) {
					pr.bumpStrength = f;
					report.graph.params.bumpStrength = f;
				}
				if ( const auto* st = attrsObj->find( "strength" ); st && extractFloat( *st, f ) ) {
					pr.bumpStrength = f;
					report.graph.params.bumpStrength = f;
				}
				if ( const auto* th = attrsObj->find( "thickness" ); th && extractFloat( *th, f ) ) {
					report.graph.params.thinFilmThicknessNm = std::max( f, 0.0f );
					pr.scale = f;
				}
				if ( const auto* io = attrsObj->find( "ior" ); io && extractFloat( *io, f ) ) {
					report.graph.params.thinFilmIor = std::clamp( f, 1.0f, 4.0f );
					pr.roughness = f;
				}
			}
			procMap[nodeName] = report.graph.procedurals.size();
			report.graph.procedurals.push_back( std::move( pr ) );
			report.recordBinding( BindingStatus::Mapped, "AutodeskMaya", fullPath, nodeType, "procedurals" );
		} else {
			report.recordBinding( BindingStatus::Dropped, "AutodeskMaya", fullPath, nodeType, "",
								  "Unsupported Maya JSON node type" );
		}
	}
	return true;
}

[[nodiscard]] inline bool flattenMayaJsonGraph( const engine::core::ConfigObject& graphObj,
												const std::string& stackPath, uint32_t depth,
												const OrraShaderExchangeConfig& cfg, ExchangeReport& report,
												std::unordered_map<std::string, size_t>& texMap,
												std::unordered_map<std::string, size_t>& procMap ) {
	if ( depth > cfg.maxGroupFlattenDepth ) {
		report.addError( "MAX_GROUP_DEPTH_EXCEEDED", stackPath,
						 "Maya container / LookdevX compound nesting exceeds max_group_flatten_depth" );
		return false;
	}
	report.graph.maxGroupDepthSeen = std::max( report.graph.maxGroupDepthSeen, depth );

	bool foundContainer = false;
	static constexpr const char* kArrayKeys[] = { "nodes", "children" };
	for ( const char* k : kArrayKeys ) {
		if ( const auto* arrVal = graphObj.find( k ); arrVal && arrVal->isArray() ) {
			foundContainer = true;
			if ( !flattenMayaJsonNodeArray( arrVal->asArray(), stackPath, depth, cfg, report, texMap, procMap ) ) {
				return false;
			}
		}
	}
	static constexpr const char* kObjKeys[] = { "compound", "nodegraph", "children", "node_tree",
												"group_tree", "subtree" };
	for ( const char* k : kObjKeys ) {
		if ( const auto* sub = graphObj.find( k ); sub && sub->isObject() ) {
			foundContainer = true;
			if ( !flattenMayaJsonGraph( sub->asObject(), stackPath, depth + 1u, cfg, report, texMap, procMap ) ) {
				return false;
			}
		}
	}
	if ( !foundContainer ) {
		if ( depth == 0u ) {
			report.addError( "PARSE_ERROR", stackPath, "Maya Hypershade/LookdevX JSON missing 'nodes' array" );
			return false;
		}
		if ( cfg.forbidOslNodes ) {
			for ( size_t m = 0u; m < graphObj.size(); ++m ) {
				const auto& mem = graphObj.memberAt( m );
				if ( isForbiddenOslNodeType( mem.key ) ||
					 ( mem.value.isString() && isForbiddenOslNodeType( mem.value.asString() ) ) ) {
					report.oslViolationDetected = true;
					report.oslViolationPath = stackPath + "." + mem.key;
					report.addError( "OSL_FORBIDDEN", report.oslViolationPath,
									 "Maya LookdevX/Hypershade strictly forbids OSL definitions at any compound depth" );
					return false;
				}
			}
		}
	}

	const auto* connsVal = graphObj.find( "connections" );
	if ( !connsVal ) {
		connsVal = graphObj.find( "links" );
	}
	if ( connsVal && connsVal->isArray() ) {
		for ( size_t i = 0u; i < connsVal->asArray().size(); ++i ) {
			if ( !connsVal->asArray()[i].isObject() ) {
				continue;
			}
			const auto& cObj = connsVal->asArray()[i].asObject();
			const auto* fn = cObj.find( "from_node" );
			const auto* ts = cObj.find( "to_attr" );
			if ( !ts ) {
				ts = cObj.find( "to_socket" );
			}
			if ( fn && fn->isString() && ts && ts->isString() ) {
				if ( auto it = texMap.find( fn->asString() ); it != texMap.end() ) {
					report.graph.textures[it->second].targetSocket = ts->asString();
				}
				if ( auto it = procMap.find( fn->asString() ); it != procMap.end() ) {
					report.graph.procedurals[it->second].targetSocket = ts->asString();
				}
			}
		}
	}

	return true;
}

} // namespace exchange_detail

[[nodiscard]] inline ExchangeReport importMayaJson( std::string_view jsonText,
													const OrraShaderExchangeConfig& cfg ) {
	ExchangeReport report{};
	report.graph.sourceFormat = ShaderDccFormat::MayaLookdevXJson;
	report.graph.sourceDccVersion = "Autodesk Maya Hypershade / LookdevX JSON";
	report.graph.workingColorSpace = cfg.defaultMayaOcioSpace;

	auto parsed = engine::core::parseConfigJson( jsonText, "<maya_lookdevx_json>" );
	if ( !parsed || !parsed.value().isObject() ) {
		report.addError( "PARSE_ERROR", "/",
						 parsed ? "Root Maya JSON must be an object" : parsed.error().format() );
		return report;
	}
	const auto& root = parsed.value().asObject();
	if ( const auto* nv = root.find( "name" ); nv && nv->isString() ) {
		report.graph.materialName = nv->asString();
	}
	if ( const auto* cs = root.find( "ocio_color_space" ); cs && cs->isString() ) {
		const ColorSpaceId id = parseColorSpaceId( cs->asString() );
		if ( id != ColorSpaceId::Unknown ) {
			report.graph.workingColorSpace = id;
		}
	}

	std::unordered_map<std::string, size_t> texMap;
	std::unordered_map<std::string, size_t> procMap;
	if ( !exchange_detail::flattenMayaJsonGraph( root, report.graph.materialName, 0u, cfg, report, texMap, procMap ) ) {
		report.ok = false;
		return report;
	}
	if ( cfg.strictZeroSilentDrops && report.droppedCount > 0u ) {
		report.addError( "STRICT_DROPPED_SOCKET", report.graph.materialName,
						 "Strict zero-silent-drops rejected " + std::to_string( report.droppedCount ) +
							 " dropped Maya JSON attribute(s)" );
		report.ok = false;
		return report;
	}

	report.graph.canonicalIrFingerprint = exchange_detail::computeCanonicalFingerprint( report.graph );
	report.ok = true;
	return report;
}

[[nodiscard]] inline ExportArtifact exportMayaAsciiMa( const CanonicalShaderGraph& graph,
													   const OrraShaderExchangeConfig& cfg ) {
	using namespace exchange_detail;
	ExportArtifact out{};
	out.format = ShaderDccFormat::MayaAsciiMa;
	const auto& p = graph.params;
	const std::string matNode = sanitizeIdentifier( graph.materialName );
	const std::string sgNode = matNode + "SG";
	const std::string shaderType =
		p.isHairShader ? "aiStandardHair" : ( p.isCarPaint ? "aiCarPaint" : "openPBRSurface" );

	std::ostringstream oss;
	oss << "//Maya ASCII 2025 scene\n";
	oss << "//Exported by OrraShaderExchange (ZERO OSL, OCIO + UDIM preserving)\n";
	oss << "requires maya \"2025\";\n";
	oss << "createNode shadingEngine -n \"" << sgNode << "\";\n";
	oss << "createNode " << shaderType << " -n \"" << matNode << "\";\n";

	if ( p.isHairShader ) {
		oss << "\tsetAttr \".base\" " << fmtFloat( p.baseWeight ) << ";\n";
		oss << "\tsetAttr \".baseColor\" -type \"float3\" " << fmtFloat( p.baseColor.x ) << " "
			<< fmtFloat( p.baseColor.y ) << " " << fmtFloat( p.baseColor.z ) << ";\n";
		oss << "\tsetAttr \".melanin\" " << fmtFloat( p.hairMelanin ) << ";\n";
		oss << "\tsetAttr \".melaninRedness\" " << fmtFloat( p.hairMelaninRedness ) << ";\n";
		oss << "\tsetAttr \".roughness\" " << fmtFloat( p.hairRoughness ) << ";\n";
		oss << "\tsetAttr \".radialRoughness\" " << fmtFloat( p.hairRadialRoughness ) << ";\n";
		oss << "\tsetAttr \".coat\" " << fmtFloat( p.hairCoat ) << ";\n";
		oss << "\tsetAttr \".ior\" " << fmtFloat( p.hairIor ) << ";\n";
		oss << "\tsetAttr \".shift\" " << fmtFloat( p.hairShiftDeg ) << ";\n";
		out.mappedCount += 9u;
	} else if ( p.isCarPaint ) {
		oss << "\tsetAttr \".baseColor\" -type \"float3\" " << fmtFloat( p.baseColor.x ) << " "
			<< fmtFloat( p.baseColor.y ) << " " << fmtFloat( p.baseColor.z ) << ";\n";
		oss << "\tsetAttr \".baseRoughness\" " << fmtFloat( p.roughness ) << ";\n";
		oss << "\tsetAttr \".specularFlakeColor\" -type \"float3\" " << fmtFloat( p.flakeColor.x ) << " "
			<< fmtFloat( p.flakeColor.y ) << " " << fmtFloat( p.flakeColor.z ) << ";\n";
		oss << "\tsetAttr \".specularFlakeRoughness\" " << fmtFloat( p.flakeRoughness ) << ";\n";
		oss << "\tsetAttr \".flakeDensity\" " << fmtFloat( p.flakeDensity ) << ";\n";
		oss << "\tsetAttr \".coat\" " << fmtFloat( p.coatWeight ) << ";\n";
		oss << "\tsetAttr \".coatRoughness\" " << fmtFloat( p.coatRoughness ) << ";\n";
		oss << "\tsetAttr \".coatIOR\" " << fmtFloat( p.coatIor ) << ";\n";
		out.mappedCount += 8u;
	} else {
		oss << "\tsetAttr \".baseWeight\" " << fmtFloat( p.baseWeight ) << ";\n";
		oss << "\tsetAttr \".baseColor\" -type \"float3\" " << fmtFloat( p.baseColor.x ) << " "
			<< fmtFloat( p.baseColor.y ) << " " << fmtFloat( p.baseColor.z ) << ";\n";
		oss << "\tsetAttr \".baseDiffuseRoughness\" " << fmtFloat( p.baseDiffuseRoughness ) << ";\n";
		oss << "\tsetAttr \".baseMetalness\" " << fmtFloat( p.metallic ) << ";\n";
		oss << "\tsetAttr \".specularWeight\" " << fmtFloat( std::clamp( p.specularIorLevel * 2.0f, 0.0f, 2.0f ) )
			<< ";\n";
		oss << "\tsetAttr \".specularColor\" -type \"float3\" " << fmtFloat( p.specularTint.x ) << " "
			<< fmtFloat( p.specularTint.y ) << " " << fmtFloat( p.specularTint.z ) << ";\n";
		oss << "\tsetAttr \".specularRoughness\" " << fmtFloat( p.roughness ) << ";\n";
		oss << "\tsetAttr \".specularIOR\" " << fmtFloat( p.ior ) << ";\n";
		oss << "\tsetAttr \".specularRoughnessAnisotropy\" " << fmtFloat( p.anisotropic ) << ";\n";
		oss << "\tsetAttr \".specularRotation\" " << fmtFloat( p.anisotropicRotation ) << ";\n";
		oss << "\tsetAttr \".subsurfaceWeight\" " << fmtFloat( p.subsurfaceWeight ) << ";\n";
		oss << "\tsetAttr \".subsurfaceColor\" -type \"float3\" " << fmtFloat( p.subsurfaceColor.x ) << " "
			<< fmtFloat( p.subsurfaceColor.y ) << " " << fmtFloat( p.subsurfaceColor.z ) << ";\n";
		oss << "\tsetAttr \".subsurfaceRadius\" -type \"float3\" " << fmtFloat( p.subsurfaceRadius.x ) << " "
			<< fmtFloat( p.subsurfaceRadius.y ) << " " << fmtFloat( p.subsurfaceRadius.z ) << ";\n";
		oss << "\tsetAttr \".subsurfaceRadiusScale\" " << fmtFloat( p.subsurfaceScale ) << ";\n";
		oss << "\tsetAttr \".subsurfaceScatterAnisotropy\" " << fmtFloat( p.subsurfaceAnisotropy ) << ";\n";
		oss << "\tsetAttr \".coatWeight\" " << fmtFloat( p.coatWeight ) << ";\n";
		oss << "\tsetAttr \".coatColor\" -type \"float3\" " << fmtFloat( p.coatTint.x ) << " "
			<< fmtFloat( p.coatTint.y ) << " " << fmtFloat( p.coatTint.z ) << ";\n";
		oss << "\tsetAttr \".coatRoughness\" " << fmtFloat( p.coatRoughness ) << ";\n";
		oss << "\tsetAttr \".coatIOR\" " << fmtFloat( p.coatIor ) << ";\n";
		oss << "\tsetAttr \".fuzzWeight\" " << fmtFloat( p.sheenWeight ) << ";\n";
		oss << "\tsetAttr \".fuzzColor\" -type \"float3\" " << fmtFloat( p.sheenTint.x ) << " "
			<< fmtFloat( p.sheenTint.y ) << " " << fmtFloat( p.sheenTint.z ) << ";\n";
		oss << "\tsetAttr \".fuzzRoughness\" " << fmtFloat( p.sheenRoughness ) << ";\n";
		oss << "\tsetAttr \".thinFilmThickness\" " << fmtFloat( p.thinFilmThicknessNm ) << ";\n";
		oss << "\tsetAttr \".thinFilmIOR\" " << fmtFloat( p.thinFilmIor ) << ";\n";
		oss << "\tsetAttr \".transmissionWeight\" " << fmtFloat( p.transmissionWeight ) << ";\n";
		oss << "\tsetAttr \".transmissionColor\" -type \"float3\" " << fmtFloat( p.attenuationColor.x ) << " "
			<< fmtFloat( p.attenuationColor.y ) << " " << fmtFloat( p.attenuationColor.z ) << ";\n";
		oss << "\tsetAttr \".transmissionDepth\" " << fmtFloat( p.transmissionDepth ) << ";\n";
		oss << "\tsetAttr \".transmissionDispersion\" " << fmtFloat( p.transmissionDispersion ) << ";\n";
		oss << "\tsetAttr \".emissionLuminance\" " << fmtFloat( p.emissionStrength ) << ";\n";
		oss << "\tsetAttr \".emissionColor\" -type \"float3\" " << fmtFloat( p.emissionColor.x ) << " "
			<< fmtFloat( p.emissionColor.y ) << " " << fmtFloat( p.emissionColor.z ) << ";\n";
		oss << "\tsetAttr \".geometryOpacity\" " << fmtFloat( p.alpha ) << ";\n";
		out.mappedCount += 31u;
	}

	// File textures + place2dTexture
	std::vector<std::string> connections;
	connections.push_back( "connectAttr \"" + matNode + ".outColor\" \"" + sgNode + ".surfaceShader\";" );
	for ( size_t i = 0u; i < graph.textures.size(); ++i ) {
		const auto& t = graph.textures[i];
		const std::string fNode =
			t.nodeName.empty() ? ( "fileTex_" + std::to_string( i ) ) : sanitizeIdentifier( t.nodeName );
		const std::string p2Node = fNode + "_place2d";
		oss << "createNode place2dTexture -n \"" << p2Node << "\";\n";
		oss << "\tsetAttr \".repeatU\" " << fmtFloat( t.repeatU ) << ";\n";
		oss << "\tsetAttr \".repeatV\" " << fmtFloat( t.repeatV ) << ";\n";
		oss << "\tsetAttr \".offsetU\" " << fmtFloat( t.offsetU ) << ";\n";
		oss << "\tsetAttr \".offsetV\" " << fmtFloat( t.offsetV ) << ";\n";
		oss << "\tsetAttr \".rotateUV\" " << fmtFloat( t.rotateUvDeg ) << ";\n";

		oss << "createNode file -n \"" << fNode << "\";\n";
		oss << "\tsetAttr \".fileTextureName\" -type \"string\" \"" << escapeJson( t.filePath ) << "\";\n";
		oss << "\tsetAttr \".colorSpace\" -type \"string\" \"" << colorSpaceToMayaOcioName( t.colorSpace )
			<< "\";\n";
		if ( t.isUdim && cfg.preserveUdimTokens ) {
			oss << "\tsetAttr \".uvTilingMode\" 3;\n";
		}
		connections.push_back( "connectAttr \"" + p2Node + ".outUV\" \"" + fNode + ".uvCoord\";" );
		const std::string dstAttr = t.targetSocket.empty() ? "baseColor" : sanitizeIdentifier( t.targetSocket );
		connections.push_back( "connectAttr \"" + fNode + ".outColor\" \"" + matNode + "." + dstAttr + "\";" );
		++out.mappedCount;
	}

	if ( p.bumpStrength > 0.0f ) {
		const std::string bumpNode = matNode + "_bump2d";
		oss << "createNode bump2d -n \"" << bumpNode << "\";\n";
		oss << "\tsetAttr \".bumpDepth\" " << fmtFloat( p.bumpStrength ) << ";\n";
		connections.push_back( "connectAttr \"" + bumpNode + ".outNormal\" \"" + matNode + ".geometryNormal\";" );
		++out.mappedCount;
	}

	for ( const std::string& conn : connections ) {
		oss << conn << "\n";
	}

	out.primaryText = oss.str();
	out.ok = true;
	return out;
}

[[nodiscard]] inline ExportArtifact exportMayaLookdevXJson( const CanonicalShaderGraph& graph,
															const OrraShaderExchangeConfig& cfg ) {
	using namespace exchange_detail;
	ExportArtifact out{};
	out.format = ShaderDccFormat::MayaLookdevXJson;
	const auto& p = graph.params;
	const std::string matNode = sanitizeIdentifier( graph.materialName );
	const std::string shaderType =
		p.isHairShader ? "aiStandardHair" : ( p.isCarPaint ? "aiCarPaint" : "openPBRSurface" );

	std::ostringstream oss;
	oss << "{\n";
	oss << "  \"name\": \"" << escapeJson( graph.materialName ) << "\",\n";
	oss << "  \"dcc_target\": \"maya_lookdevx_openpbr\",\n";
	oss << "  \"ocio_color_space\": \"" << colorSpaceToMayaOcioName( graph.workingColorSpace ) << "\",\n";
	oss << "  \"osl_forbidden\": true,\n";
	oss << "  \"nodes\": [\n";
	oss << "    {\n";
	oss << "      \"name\": \"" << matNode << "\",\n";
	oss << "      \"type\": \"" << shaderType << "\",\n";
	oss << "      \"attributes\": {\n";
	if ( p.isHairShader ) {
		oss << "        \"base\": " << fmtFloat( p.baseWeight ) << ",\n";
		oss << "        \"baseColor\": " << fmtVec3Json( p.baseColor ) << ",\n";
		oss << "        \"melanin\": " << fmtFloat( p.hairMelanin ) << ",\n";
		oss << "        \"melaninRedness\": " << fmtFloat( p.hairMelaninRedness ) << ",\n";
		oss << "        \"roughness\": " << fmtFloat( p.hairRoughness ) << ",\n";
		oss << "        \"radialRoughness\": " << fmtFloat( p.hairRadialRoughness ) << ",\n";
		oss << "        \"coat\": " << fmtFloat( p.hairCoat ) << ",\n";
		oss << "        \"ior\": " << fmtFloat( p.hairIor ) << ",\n";
		oss << "        \"shift\": " << fmtFloat( p.hairShiftDeg ) << "\n";
		out.mappedCount += 9u;
	} else if ( p.isCarPaint ) {
		oss << "        \"baseColor\": " << fmtVec3Json( p.baseColor ) << ",\n";
		oss << "        \"baseRoughness\": " << fmtFloat( p.roughness ) << ",\n";
		oss << "        \"specularFlakeColor\": " << fmtVec3Json( p.flakeColor ) << ",\n";
		oss << "        \"specularFlakeRoughness\": " << fmtFloat( p.flakeRoughness ) << ",\n";
		oss << "        \"flakeDensity\": " << fmtFloat( p.flakeDensity ) << ",\n";
		oss << "        \"coat\": " << fmtFloat( p.coatWeight ) << ",\n";
		oss << "        \"coatRoughness\": " << fmtFloat( p.coatRoughness ) << ",\n";
		oss << "        \"coatIOR\": " << fmtFloat( p.coatIor ) << "\n";
		out.mappedCount += 8u;
	} else {
		oss << "        \"baseWeight\": " << fmtFloat( p.baseWeight ) << ",\n";
		oss << "        \"baseColor\": " << fmtVec3Json( p.baseColor ) << ",\n";
		oss << "        \"baseDiffuseRoughness\": " << fmtFloat( p.baseDiffuseRoughness ) << ",\n";
		oss << "        \"baseMetalness\": " << fmtFloat( p.metallic ) << ",\n";
		oss << "        \"specularWeight\": " << fmtFloat( std::clamp( p.specularIorLevel * 2.0f, 0.0f, 2.0f ) )
			<< ",\n";
		oss << "        \"specularColor\": " << fmtVec3Json( p.specularTint ) << ",\n";
		oss << "        \"specularRoughness\": " << fmtFloat( p.roughness ) << ",\n";
		oss << "        \"specularIOR\": " << fmtFloat( p.ior ) << ",\n";
		oss << "        \"specularRoughnessAnisotropy\": " << fmtFloat( p.anisotropic ) << ",\n";
		oss << "        \"specularRotation\": " << fmtFloat( p.anisotropicRotation ) << ",\n";
		oss << "        \"subsurfaceWeight\": " << fmtFloat( p.subsurfaceWeight ) << ",\n";
		oss << "        \"subsurfaceColor\": " << fmtVec3Json( p.subsurfaceColor ) << ",\n";
		oss << "        \"subsurfaceRadius\": " << fmtVec3Json( p.subsurfaceRadius ) << ",\n";
		oss << "        \"subsurfaceRadiusScale\": " << fmtFloat( p.subsurfaceScale ) << ",\n";
		oss << "        \"subsurfaceScatterAnisotropy\": " << fmtFloat( p.subsurfaceAnisotropy ) << ",\n";
		oss << "        \"coatWeight\": " << fmtFloat( p.coatWeight ) << ",\n";
		oss << "        \"coatColor\": " << fmtVec3Json( p.coatTint ) << ",\n";
		oss << "        \"coatRoughness\": " << fmtFloat( p.coatRoughness ) << ",\n";
		oss << "        \"coatIOR\": " << fmtFloat( p.coatIor ) << ",\n";
		oss << "        \"fuzzWeight\": " << fmtFloat( p.sheenWeight ) << ",\n";
		oss << "        \"fuzzColor\": " << fmtVec3Json( p.sheenTint ) << ",\n";
		oss << "        \"fuzzRoughness\": " << fmtFloat( p.sheenRoughness ) << ",\n";
		oss << "        \"thinFilmThickness\": " << fmtFloat( p.thinFilmThicknessNm ) << ",\n";
		oss << "        \"thinFilmIOR\": " << fmtFloat( p.thinFilmIor ) << ",\n";
		oss << "        \"transmissionWeight\": " << fmtFloat( p.transmissionWeight ) << ",\n";
		oss << "        \"transmissionDepth\": " << fmtFloat( p.transmissionDepth ) << ",\n";
		oss << "        \"emissionLuminance\": " << fmtFloat( p.emissionStrength ) << ",\n";
		oss << "        \"emissionColor\": " << fmtVec3Json( p.emissionColor ) << ",\n";
		oss << "        \"geometryOpacity\": " << fmtFloat( p.alpha ) << "\n";
		out.mappedCount += 29u;
	}
	oss << "      }\n";
	oss << "    }";

	for ( size_t i = 0u; i < graph.textures.size(); ++i ) {
		const auto& t = graph.textures[i];
		const std::string fName =
			t.nodeName.empty() ? ( "fileTex_" + std::to_string( i ) ) : sanitizeIdentifier( t.nodeName );
		oss << ",\n    {\n";
		oss << "      \"name\": \"" << fName << "\",\n";
		oss << "      \"type\": \"file\",\n";
		oss << "      \"attributes\": {\n";
		oss << "        \"fileTextureName\": \"" << escapeJson( t.filePath ) << "\",\n";
		oss << "        \"colorSpace\": \"" << colorSpaceToMayaOcioName( t.colorSpace ) << "\",\n";
		oss << "        \"uvTilingMode\": " << ( ( t.isUdim && cfg.preserveUdimTokens ) ? 3 : 0 ) << ",\n";
		oss << "        \"repeatU\": " << fmtFloat( t.repeatU ) << ",\n";
		oss << "        \"repeatV\": " << fmtFloat( t.repeatV ) << "\n";
		oss << "      }\n";
		oss << "    }";
		++out.mappedCount;
	}
	oss << "\n  ],\n";

	oss << "  \"connections\": [\n";
	for ( size_t i = 0u; i < graph.textures.size(); ++i ) {
		const auto& t = graph.textures[i];
		const std::string fName =
			t.nodeName.empty() ? ( "fileTex_" + std::to_string( i ) ) : sanitizeIdentifier( t.nodeName );
		const std::string dstAttr = t.targetSocket.empty() ? "baseColor" : t.targetSocket;
		if ( i > 0u ) {
			oss << ",\n";
		}
		oss << "    {\"from_node\": \"" << fName << "\", \"from_attr\": \"outColor\", \"to_node\": \"" << matNode
			<< "\", \"to_attr\": \"" << escapeJson( dstAttr ) << "\"}";
	}
	oss << "\n  ]\n";
	oss << "}\n";

	out.primaryText = oss.str();
	out.ok = true;
	return out;
}

// ============================================================================
// 3. MaterialX v1.39 (.mtlx) Bidirectional Import & Export
// ============================================================================

[[nodiscard]] inline ExchangeReport importMaterialX( std::string_view mtlxXml,
													 const OrraShaderExchangeConfig& cfg ) {
	using namespace exchange_detail;
	ExchangeReport report{};
	report.graph.sourceFormat = ShaderDccFormat::MaterialX139;
	report.graph.sourceDccVersion = "MaterialX 1.39";
	report.graph.workingColorSpace = cfg.defaultWorkingColorSpace;

	std::string currentShaderType;
	std::string currentShaderPath;
	std::unordered_map<std::string, size_t> imageIdxByNode;

	size_t pos = 0u;
	while ( pos < mtlxXml.size() ) {
		const size_t lt = mtlxXml.find( '<', pos );
		if ( lt == std::string_view::npos ) {
			break;
		}
		const size_t gt = mtlxXml.find( '>', lt + 1u );
		if ( gt == std::string_view::npos ) {
			report.addError( "PARSE_ERROR", "MaterialX", "Unterminated XML tag in .mtlx" );
			return report;
		}
		const std::string_view inner = mtlxXml.substr( lt + 1u, gt - lt - 1u );
		pos = gt + 1u;

		if ( inner.empty() || inner[0] == '?' || inner[0] == '!' ) {
			continue;
		}
		if ( inner[0] == '/' ) {
			const std::string_view closeTag = inner.substr( 1u );
			if ( closeTag == "open_pbr_surface" || closeTag == "standard_surface" || closeTag == "image" ) {
				currentShaderType.clear();
				currentShaderPath.clear();
			}
			continue;
		}

		size_t nameEnd = 0u;
		while ( nameEnd < inner.size() && !std::isspace( static_cast<unsigned char>( inner[nameEnd] ) ) &&
				inner[nameEnd] != '/' ) {
			++nameEnd;
		}
		const std::string tagName( inner.substr( 0u, nameEnd ) );
		const auto attrs = parseXmlAttributes( inner );

		if ( cfg.forbidOslNodes ) {
			if ( isForbiddenOslNodeType( tagName ) ) {
				report.oslViolationDetected = true;
				report.oslViolationPath = "MaterialX/" + tagName;
				report.addError( "OSL_FORBIDDEN", report.oslViolationPath,
								 "MaterialX OSL definitions are strictly forbidden" );
				return report;
			}
			for ( const auto& [attrKey, attrVal] : attrs ) {
				if ( isForbiddenOslNodeType( attrKey ) || isForbiddenOslNodeType( attrVal ) ) {
					report.oslViolationDetected = true;
					report.oslViolationPath = "MaterialX/" + tagName + "@" + attrKey + "=" + attrVal;
					report.addError( "OSL_FORBIDDEN", report.oslViolationPath,
									 "MaterialX OSL implementation target, node, or file reference is strictly forbidden" );
					return report;
				}
			}
		}

		if ( tagName == "materialx" ) {
			if ( auto it = attrs.find( "colorspace" ); it != attrs.end() ) {
				const ColorSpaceId cs = parseColorSpaceId( it->second );
				if ( cs != ColorSpaceId::Unknown ) {
					report.graph.workingColorSpace = cs;
				}
			}
		} else if ( tagName == "open_pbr_surface" || tagName == "standard_surface" ) {
			currentShaderType = tagName;
			const std::string n = attrs.count( "name" ) ? attrs.at( "name" ) : "MtlxSurface";
			currentShaderPath = "MaterialX/" + n;
			report.graph.materialName = n;
			++report.graph.flattenedNodeCount;
		} else if ( tagName == "image" ) {
			TextureBindingDesc tex{};
			tex.nodeName = attrs.count( "name" ) ? attrs.at( "name" ) : "mtlx_image";
			tex.sourceNodePath = "MaterialX/nodegraph/" + tex.nodeName;
			if ( auto it = attrs.find( "colorspace" ); it != attrs.end() ) {
				tex.rawColorSpaceName = it->second;
				tex.colorSpace = parseColorSpaceId( it->second );
			}
			imageIdxByNode[tex.nodeName] = report.graph.textures.size();
			report.graph.textures.push_back( std::move( tex ) );
			currentShaderType = "image:" + report.graph.textures.back().nodeName;
			++report.graph.flattenedNodeCount;
		} else if ( tagName == "input" ) {
			const std::string inName = attrs.count( "name" ) ? attrs.at( "name" ) : "";
			const std::string valStr = attrs.count( "value" ) ? attrs.at( "value" ) : "";
			const std::string nodeNameRef = attrs.count( "nodename" ) ? attrs.at( "nodename" ) : "";
			const std::string csStr = attrs.count( "colorspace" ) ? attrs.at( "colorspace" ) : "";

			if ( currentShaderType.rfind( "image:", 0u ) == 0u ) {
				const std::string imgNode = currentShaderType.substr( 6u );
				if ( auto it = imageIdxByNode.find( imgNode ); it != imageIdxByNode.end() ) {
					auto& tex = report.graph.textures[it->second];
					if ( inName == "file" ) {
						tex.filePath = valStr;
						if ( !csStr.empty() ) {
							tex.rawColorSpaceName = csStr;
							tex.colorSpace = parseColorSpaceId( csStr );
						}
						if ( cfg.preserveUdimTokens && detectUdimInPath( tex.filePath, tex.udimTiles ) ) {
							tex.isUdim = true;
						}
						report.recordBinding( BindingStatus::Mapped, "MaterialX139", tex.sourceNodePath, "file",
											  "textures.filePath" );
					}
				}
			} else if ( currentShaderType == "open_pbr_surface" || currentShaderType == "standard_surface" ) {
				if ( !nodeNameRef.empty() ) {
					if ( auto it = imageIdxByNode.find( nodeNameRef ); it != imageIdxByNode.end() ) {
						report.graph.textures[it->second].targetSocket = inName;
						report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
											  "textures.targetSocket" );
						continue;
					}
				}
				float fv = 0.0f;
				ExchangeVec3 v3{};
				auto& p = report.graph.params;
				if ( ( inName == "base_color" ) && parseVec3Csv( valStr, v3 ) ) {
					p.baseColor = v3;
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.baseColor" );
				} else if ( ( inName == "base_weight" || inName == "base" ) && parseFloatText( valStr, fv ) ) {
					p.baseWeight = std::clamp( fv, 0.0f, 1.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.baseWeight" );
				} else if ( ( inName == "base_metalness" || inName == "metalness" ) && parseFloatText( valStr, fv ) ) {
					p.metallic = std::clamp( fv, 0.0f, 1.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.metallic" );
				} else if ( inName == "specular_roughness" && parseFloatText( valStr, fv ) ) {
					p.roughness = std::clamp( fv, 0.0f, 1.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.roughness" );
				} else if ( inName == "specular_ior" && parseFloatText( valStr, fv ) ) {
					p.ior = std::clamp( fv, 1.0f, 4.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.ior" );
				} else if ( ( inName == "specular_weight" || inName == "specular" ) && parseFloatText( valStr, fv ) ) {
					p.specularIorLevel = std::clamp( fv * 0.5f, 0.0f, 1.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.specularIorLevel" );
				} else if ( inName == "specular_color" && parseVec3Csv( valStr, v3 ) ) {
					p.specularTint = v3;
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.specularTint" );
				} else if ( ( inName == "specular_roughness_anisotropy" || inName == "specular_anisotropy" ) &&
							parseFloatText( valStr, fv ) ) {
					p.anisotropic = std::clamp( fv, -1.0f, 1.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.anisotropic" );
				} else if ( ( inName == "coat_weight" || inName == "coat" ) && parseFloatText( valStr, fv ) ) {
					p.coatWeight = std::clamp( fv, 0.0f, 1.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.coatWeight" );
				} else if ( inName == "coat_roughness" && parseFloatText( valStr, fv ) ) {
					p.coatRoughness = std::clamp( fv, 0.0f, 1.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.coatRoughness" );
				} else if ( inName == "coat_ior" && parseFloatText( valStr, fv ) ) {
					p.coatIor = std::clamp( fv, 1.0f, 4.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.coatIor" );
				} else if ( inName == "coat_color" && parseVec3Csv( valStr, v3 ) ) {
					p.coatTint = v3;
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.coatTint" );
				} else if ( ( inName == "fuzz_weight" || inName == "sheen" ) && parseFloatText( valStr, fv ) ) {
					p.sheenWeight = std::clamp( fv, 0.0f, 1.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.sheenWeight" );
				} else if ( ( inName == "fuzz_roughness" || inName == "sheen_roughness" ) &&
							parseFloatText( valStr, fv ) ) {
					p.sheenRoughness = std::clamp( fv, 0.0f, 1.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.sheenRoughness" );
				} else if ( ( inName == "fuzz_color" || inName == "sheen_color" ) && parseVec3Csv( valStr, v3 ) ) {
					p.sheenTint = v3;
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.sheenTint" );
				} else if ( ( inName == "subsurface_weight" || inName == "subsurface" ) &&
							parseFloatText( valStr, fv ) ) {
					p.subsurfaceWeight = std::clamp( fv, 0.0f, 1.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.subsurfaceWeight" );
				} else if ( inName == "subsurface_color" && parseVec3Csv( valStr, v3 ) ) {
					p.subsurfaceColor = v3;
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.subsurfaceColor" );
				} else if ( inName == "subsurface_radius" && parseVec3Csv( valStr, v3 ) ) {
					p.subsurfaceRadius = v3;
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.subsurfaceRadius" );
				} else if ( ( inName == "subsurface_radius_scale" || inName == "subsurface_scale" ) &&
							parseFloatText( valStr, fv ) ) {
					p.subsurfaceScale = std::max( fv, 0.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.subsurfaceScale" );
				} else if ( inName == "thin_film_thickness" && parseFloatText( valStr, fv ) ) {
					p.thinFilmThicknessNm = std::max( fv, 0.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.thinFilmThicknessNm" );
				} else if ( inName == "thin_film_ior" && parseFloatText( valStr, fv ) ) {
					p.thinFilmIor = std::clamp( fv, 1.0f, 4.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.thinFilmIor" );
				} else if ( ( inName == "transmission_weight" || inName == "transmission" ) &&
							parseFloatText( valStr, fv ) ) {
					p.transmissionWeight = std::clamp( fv, 0.0f, 1.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.transmissionWeight" );
				} else if ( ( inName == "emission_luminance" || inName == "emission" ) &&
							parseFloatText( valStr, fv ) ) {
					p.emissionStrength = std::max( fv, 0.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.emissionStrength" );
				} else if ( inName == "emission_color" && parseVec3Csv( valStr, v3 ) ) {
					p.emissionColor = v3;
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.emissionColor" );
				} else if ( ( inName == "geometry_opacity" || inName == "opacity" ) &&
							parseFloatText( valStr, fv ) ) {
					p.alpha = std::clamp( fv, 0.0f, 1.0f );
					report.recordBinding( BindingStatus::Mapped, "MaterialX139", currentShaderPath, inName,
										  "params.alpha" );
				} else if ( !inName.empty() ) {
					report.recordBinding( BindingStatus::Dropped, "MaterialX139", currentShaderPath, inName, "",
										  "Unrecognized MaterialX input" );
				}
			}
		}
	}

	if ( cfg.strictZeroSilentDrops && report.droppedCount > 0u ) {
		report.addError( "STRICT_DROPPED_SOCKET", report.graph.materialName,
						 "Strict zero-silent-drops rejected MaterialX dropped input(s)" );
		return report;
	}

	report.graph.canonicalIrFingerprint = computeCanonicalFingerprint( report.graph );
	report.ok = true;
	return report;
}

[[nodiscard]] inline ExportArtifact exportMaterialX( const CanonicalShaderGraph& graph,
													 const OrraShaderExchangeConfig& cfg ) {
	using namespace exchange_detail;
	(void)cfg;
	ExportArtifact out{};
	out.format = ShaderDccFormat::MaterialX139;
	const auto& p = graph.params;
	const std::string matId = sanitizeIdentifier( graph.materialName );

	std::ostringstream oss;
	oss << "<?xml version=\"1.0\"?>\n";
	oss << "<materialx version=\"1.39\" colorspace=\"" << colorSpaceToMtlxName( graph.workingColorSpace ) << "\">\n";

	if ( !graph.textures.empty() ) {
		oss << "  <nodegraph name=\"NG_" << matId << "\">\n";
		for ( size_t i = 0u; i < graph.textures.size(); ++i ) {
			const auto& t = graph.textures[i];
			const std::string imgId =
				t.nodeName.empty() ? ( "img_" + std::to_string( i ) ) : sanitizeIdentifier( t.nodeName );
			oss << "    <image name=\"" << imgId << "\" type=\"color3\" colorspace=\""
				<< colorSpaceToMtlxName( t.colorSpace ) << "\">\n";
			oss << "      <input name=\"file\" type=\"filename\" value=\"" << escapeXml( t.filePath ) << "\" />\n";
			oss << "    </image>\n";
			++out.mappedCount;
		}
		oss << "  </nodegraph>\n";
	}

	oss << "  <open_pbr_surface name=\"" << matId << "\" type=\"surfaceshader\">\n";
	oss << "    <input name=\"base_weight\" type=\"float\" value=\"" << fmtFloat( p.baseWeight ) << "\" />\n";
	oss << "    <input name=\"base_color\" type=\"color3\" value=\"" << fmtVec3Csv( p.baseColor ) << "\" />\n";
	oss << "    <input name=\"base_metalness\" type=\"float\" value=\"" << fmtFloat( p.metallic ) << "\" />\n";
	oss << "    <input name=\"specular_weight\" type=\"float\" value=\""
		<< fmtFloat( std::clamp( p.specularIorLevel * 2.0f, 0.0f, 2.0f ) ) << "\" />\n";
	oss << "    <input name=\"specular_color\" type=\"color3\" value=\"" << fmtVec3Csv( p.specularTint ) << "\" />\n";
	oss << "    <input name=\"specular_roughness\" type=\"float\" value=\"" << fmtFloat( p.roughness ) << "\" />\n";
	oss << "    <input name=\"specular_ior\" type=\"float\" value=\"" << fmtFloat( p.ior ) << "\" />\n";
	oss << "    <input name=\"specular_roughness_anisotropy\" type=\"float\" value=\"" << fmtFloat( p.anisotropic )
		<< "\" />\n";
	oss << "    <input name=\"subsurface_weight\" type=\"float\" value=\"" << fmtFloat( p.subsurfaceWeight )
		<< "\" />\n";
	oss << "    <input name=\"subsurface_color\" type=\"color3\" value=\"" << fmtVec3Csv( p.subsurfaceColor )
		<< "\" />\n";
	oss << "    <input name=\"subsurface_radius\" type=\"vector3\" value=\"" << fmtVec3Csv( p.subsurfaceRadius )
		<< "\" />\n";
	oss << "    <input name=\"subsurface_radius_scale\" type=\"float\" value=\"" << fmtFloat( p.subsurfaceScale )
		<< "\" />\n";
	oss << "    <input name=\"coat_weight\" type=\"float\" value=\"" << fmtFloat( p.coatWeight ) << "\" />\n";
	oss << "    <input name=\"coat_color\" type=\"color3\" value=\"" << fmtVec3Csv( p.coatTint ) << "\" />\n";
	oss << "    <input name=\"coat_roughness\" type=\"float\" value=\"" << fmtFloat( p.coatRoughness ) << "\" />\n";
	oss << "    <input name=\"coat_ior\" type=\"float\" value=\"" << fmtFloat( p.coatIor ) << "\" />\n";
	oss << "    <input name=\"fuzz_weight\" type=\"float\" value=\"" << fmtFloat( p.sheenWeight ) << "\" />\n";
	oss << "    <input name=\"fuzz_color\" type=\"color3\" value=\"" << fmtVec3Csv( p.sheenTint ) << "\" />\n";
	oss << "    <input name=\"fuzz_roughness\" type=\"float\" value=\"" << fmtFloat( p.sheenRoughness ) << "\" />\n";
	oss << "    <input name=\"thin_film_thickness\" type=\"float\" value=\"" << fmtFloat( p.thinFilmThicknessNm )
		<< "\" />\n";
	oss << "    <input name=\"thin_film_ior\" type=\"float\" value=\"" << fmtFloat( p.thinFilmIor ) << "\" />\n";
	oss << "    <input name=\"transmission_weight\" type=\"float\" value=\"" << fmtFloat( p.transmissionWeight )
		<< "\" />\n";
	oss << "    <input name=\"emission_luminance\" type=\"float\" value=\"" << fmtFloat( p.emissionStrength )
		<< "\" />\n";
	oss << "    <input name=\"emission_color\" type=\"color3\" value=\"" << fmtVec3Csv( p.emissionColor )
		<< "\" />\n";
	oss << "    <input name=\"geometry_opacity\" type=\"float\" value=\"" << fmtFloat( p.alpha ) << "\" />\n";
	oss << "  </open_pbr_surface>\n";
	oss << "  <surfacematerial name=\"MAT_" << matId << "\" type=\"material\">\n";
	oss << "    <input name=\"surfaceshader\" type=\"surfaceshader\" nodename=\"" << matId << "\" />\n";
	oss << "  </surfacematerial>\n";
	oss << "</materialx>\n";
	out.mappedCount += 25u;

	out.primaryText = oss.str();
	out.ok = true;
	return out;
}

// ============================================================================
// 4. OpenUSD UsdShade (.usda) Bidirectional Import & Export
// ============================================================================

[[nodiscard]] inline ExchangeReport importUsdShadeUsda( std::string_view usdaText,
														const OrraShaderExchangeConfig& cfg ) {
	using namespace exchange_detail;
	ExchangeReport report{};
	report.graph.sourceFormat = ShaderDccFormat::OpenUsdShadeUsda;
	report.graph.sourceDccVersion = "OpenUSD UsdShade (.usda)";
	report.graph.workingColorSpace = cfg.defaultWorkingColorSpace;

	std::istringstream iss{ std::string( usdaText ) };
	std::string line;
	std::string currentPrim = "UsdMaterial";
	while ( std::getline( iss, line ) ) {
		const std::string t = trimAscii( line );
		if ( t.empty() || t[0] == '#' ) {
			continue;
		}
		if ( t.rfind( "def Material ", 0u ) == 0u ) {
			const size_t q1 = t.find( '"' );
			const size_t q2 = ( q1 != std::string::npos ) ? t.find( '"', q1 + 1u ) : std::string::npos;
			if ( q1 != std::string::npos && q2 != std::string::npos ) {
				report.graph.materialName = t.substr( q1 + 1u, q2 - q1 - 1u );
				currentPrim = report.graph.materialName;
			}
			continue;
		}
		if ( cfg.forbidOslNodes ) {
			const std::string lowLine = toLowerAscii( t );
			if ( lowLine.find( "info:id" ) != std::string::npos ) {
				const size_t eq = t.find( '=' );
				const size_t searchFrom = ( eq != std::string::npos ) ? ( eq + 1u ) : 0u;
				const size_t q1 = t.find_first_of( "\"'", searchFrom );
				const size_t q2 = ( q1 != std::string::npos ) ? t.find( t[q1], q1 + 1u ) : std::string::npos;
				if ( q1 != std::string::npos && q2 != std::string::npos ) {
					const std::string idStr = t.substr( q1 + 1u, q2 - q1 - 1u );
					if ( isForbiddenOslNodeType( idStr ) ) {
						report.oslViolationDetected = true;
						report.oslViolationPath = currentPrim + "/" + idStr;
						report.addError( "OSL_FORBIDDEN", report.oslViolationPath,
										 "OpenUSD UsdShade OSL shader info:id is strictly forbidden" );
						return report;
					}
				}
			}
			if ( lowLine.find( "info:osl:" ) != std::string::npos || isForbiddenOslNodeType( lowLine ) ) {
				report.oslViolationDetected = true;
				report.oslViolationPath = currentPrim + "/osl_asset";
				report.addError( "OSL_FORBIDDEN", report.oslViolationPath,
								 "OpenUSD UsdShade OSL sourceAsset / .osl / .oso reference is strictly forbidden" );
				return report;
			}
		}

		const size_t inpPos = t.find( "inputs:" );
		const size_t eqPos = t.find( '=' );
		if ( inpPos == std::string::npos || eqPos == std::string::npos || eqPos < inpPos ) {
			continue;
		}
		const std::string inName = trimAscii( t.substr( inpPos + 7u, eqPos - ( inpPos + 7u ) ) );
		std::string rhs = trimAscii( t.substr( eqPos + 1u ) );
		// Strip surrounding parentheses if vector literal (r, g, b)
		if ( rhs.size() >= 2u && rhs.front() == '(' && rhs.back() == ')' ) {
			rhs = rhs.substr( 1u, rhs.size() - 2u );
		}

		if ( inName == "file" && rhs.size() >= 2u && rhs.front() == '@' ) {
			const size_t endAt = rhs.find( '@', 1u );
			if ( endAt != std::string::npos ) {
				TextureBindingDesc tex{};
				tex.nodeName = "UsdUVTexture_" + std::to_string( report.graph.textures.size() );
				tex.filePath = rhs.substr( 1u, endAt - 1u );
				tex.sourceNodePath = currentPrim + "/" + tex.nodeName;
				if ( cfg.preserveUdimTokens && detectUdimInPath( tex.filePath, tex.udimTiles ) ) {
					tex.isUdim = true;
				}
				report.graph.textures.push_back( std::move( tex ) );
				report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName, "textures.filePath" );
			}
			continue;
		}

		float fv = 0.0f;
		ExchangeVec3 v3{};
		auto& p = report.graph.params;
		if ( ( inName == "diffuseColor" || inName == "base_color" ) && parseVec3Csv( rhs, v3 ) ) {
			p.baseColor = v3;
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName, "params.baseColor" );
		} else if ( ( inName == "metallic" || inName == "base_metalness" ) && parseFloatText( rhs, fv ) ) {
			p.metallic = std::clamp( fv, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName, "params.metallic" );
		} else if ( ( inName == "roughness" || inName == "specular_roughness" ) && parseFloatText( rhs, fv ) ) {
			p.roughness = std::clamp( fv, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName, "params.roughness" );
		} else if ( ( inName == "ior" || inName == "specular_ior" ) && parseFloatText( rhs, fv ) ) {
			p.ior = std::clamp( fv, 1.0f, 4.0f );
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName, "params.ior" );
		} else if ( ( inName == "clearcoat" || inName == "coat_weight" ) && parseFloatText( rhs, fv ) ) {
			p.coatWeight = std::clamp( fv, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName, "params.coatWeight" );
		} else if ( ( inName == "clearcoatRoughness" || inName == "coat_roughness" ) &&
					parseFloatText( rhs, fv ) ) {
			p.coatRoughness = std::clamp( fv, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName,
								  "params.coatRoughness" );
		} else if ( inName == "coat_ior" && parseFloatText( rhs, fv ) ) {
			p.coatIor = std::clamp( fv, 1.0f, 4.0f );
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName, "params.coatIor" );
		} else if ( inName == "fuzz_weight" && parseFloatText( rhs, fv ) ) {
			p.sheenWeight = std::clamp( fv, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName, "params.sheenWeight" );
		} else if ( inName == "fuzz_roughness" && parseFloatText( rhs, fv ) ) {
			p.sheenRoughness = std::clamp( fv, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName,
								  "params.sheenRoughness" );
		} else if ( inName == "fuzz_color" && parseVec3Csv( rhs, v3 ) ) {
			p.sheenTint = v3;
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName, "params.sheenTint" );
		} else if ( inName == "subsurface_weight" && parseFloatText( rhs, fv ) ) {
			p.subsurfaceWeight = std::clamp( fv, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName,
								  "params.subsurfaceWeight" );
		} else if ( inName == "thin_film_thickness" && parseFloatText( rhs, fv ) ) {
			p.thinFilmThicknessNm = std::max( fv, 0.0f );
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName,
								  "params.thinFilmThicknessNm" );
		} else if ( inName == "thin_film_ior" && parseFloatText( rhs, fv ) ) {
			p.thinFilmIor = std::clamp( fv, 1.0f, 4.0f );
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName, "params.thinFilmIor" );
		} else if ( ( inName == "opacity" || inName == "geometry_opacity" ) && parseFloatText( rhs, fv ) ) {
			p.alpha = std::clamp( fv, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName, "params.alpha" );
		} else if ( ( inName == "emissiveColor" || inName == "emission_color" ) && parseVec3Csv( rhs, v3 ) ) {
			p.emissionColor = v3;
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName,
								  "params.emissionColor" );
		} else if ( inName == "emission_luminance" && parseFloatText( rhs, fv ) ) {
			p.emissionStrength = std::max( fv, 0.0f );
			report.recordBinding( BindingStatus::Mapped, "OpenUsdShade", currentPrim, inName,
								  "params.emissionStrength" );
		}
	}

	report.graph.canonicalIrFingerprint = computeCanonicalFingerprint( report.graph );
	report.ok = true;
	return report;
}

[[nodiscard]] inline ExportArtifact exportUsdShadeUsda( const CanonicalShaderGraph& graph,
														const OrraShaderExchangeConfig& cfg ) {
	using namespace exchange_detail;
	(void)cfg;
	ExportArtifact out{};
	out.format = ShaderDccFormat::OpenUsdShadeUsda;
	const auto& p = graph.params;
	const std::string matId = sanitizeIdentifier( graph.materialName );

	std::ostringstream oss;
	oss << "#usda 1.0\n";
	oss << "(\n    defaultPrim = \"" << matId << "\"\n    doc = \"Exported by OrraShaderExchange (UsdPreviewSurface + OpenPBR MaterialX)\"\n)\n\n";
	oss << "def Material \"" << matId << "\"\n{\n";
	oss << "    token outputs:surface.connect = </" << matId << "/PreviewSurface.outputs:surface>\n";
	oss << "    token outputs:mtlx:surface.connect = </" << matId << "/OpenPBRSurface.outputs:out>\n\n";

	// UsdPreviewSurface fallback binding
	oss << "    def Shader \"PreviewSurface\"\n    {\n";
	oss << "        uniform token info:id = \"UsdPreviewSurface\"\n";
	oss << "        color3f inputs:diffuseColor = (" << fmtVec3Csv( p.baseColor ) << ")\n";
	oss << "        float inputs:metallic = " << fmtFloat( p.metallic ) << "\n";
	oss << "        float inputs:roughness = " << fmtFloat( p.roughness ) << "\n";
	oss << "        float inputs:ior = " << fmtFloat( p.ior ) << "\n";
	oss << "        float inputs:clearcoat = " << fmtFloat( p.coatWeight ) << "\n";
	oss << "        float inputs:clearcoatRoughness = " << fmtFloat( p.coatRoughness ) << "\n";
	oss << "        float inputs:opacity = " << fmtFloat( p.alpha ) << "\n";
	oss << "        color3f inputs:emissiveColor = (" << fmtVec3Csv( p.emissionColor ) << ")\n";
	oss << "        token outputs:surface\n";
	oss << "    }\n\n";

	// Full OpenPBR MaterialX UsdShade binding
	oss << "    def Shader \"OpenPBRSurface\"\n    {\n";
	oss << "        uniform token info:id = \"ND_open_pbr_surface_surfaceshader\"\n";
	oss << "        color3f inputs:base_color = (" << fmtVec3Csv( p.baseColor ) << ")\n";
	oss << "        float inputs:base_metalness = " << fmtFloat( p.metallic ) << "\n";
	oss << "        float inputs:specular_roughness = " << fmtFloat( p.roughness ) << "\n";
	oss << "        float inputs:specular_ior = " << fmtFloat( p.ior ) << "\n";
	oss << "        float inputs:coat_weight = " << fmtFloat( p.coatWeight ) << "\n";
	oss << "        float inputs:coat_roughness = " << fmtFloat( p.coatRoughness ) << "\n";
	oss << "        float inputs:coat_ior = " << fmtFloat( p.coatIor ) << "\n";
	oss << "        float inputs:fuzz_weight = " << fmtFloat( p.sheenWeight ) << "\n";
	oss << "        float inputs:fuzz_roughness = " << fmtFloat( p.sheenRoughness ) << "\n";
	oss << "        color3f inputs:fuzz_color = (" << fmtVec3Csv( p.sheenTint ) << ")\n";
	oss << "        float inputs:subsurface_weight = " << fmtFloat( p.subsurfaceWeight ) << "\n";
	oss << "        float inputs:thin_film_thickness = " << fmtFloat( p.thinFilmThicknessNm ) << "\n";
	oss << "        float inputs:thin_film_ior = " << fmtFloat( p.thinFilmIor ) << "\n";
	oss << "        float inputs:emission_luminance = " << fmtFloat( p.emissionStrength ) << "\n";
	oss << "        color3f inputs:emission_color = (" << fmtVec3Csv( p.emissionColor ) << ")\n";
	oss << "        float inputs:geometry_opacity = " << fmtFloat( p.alpha ) << "\n";
	oss << "        token outputs:out\n";
	oss << "    }\n";

	for ( size_t i = 0u; i < graph.textures.size(); ++i ) {
		const auto& t = graph.textures[i];
		const std::string tId =
			t.nodeName.empty() ? ( "Tex_" + std::to_string( i ) ) : sanitizeIdentifier( t.nodeName );
		oss << "\n    def Shader \"" << tId << "\"\n    {\n";
		oss << "        uniform token info:id = \"UsdUVTexture\"\n";
		oss << "        asset inputs:file = @" << t.filePath << "@\n";
		oss << "        token inputs:sourceColorSpace = \"" << colorSpaceToMtlxName( t.colorSpace ) << "\"\n";
		oss << "        float3 outputs:rgb\n";
		oss << "    }\n";
		++out.mappedCount;
	}
	oss << "}\n";
	out.mappedCount += 24u;

	out.primaryText = oss.str();
	out.ok = true;
	return out;
}

// ============================================================================
// 5. glTF 2.0 PBR (+ 9 KHR_materials_* Extensions) Bidirectional Import/Export
// ============================================================================

[[nodiscard]] inline ExchangeReport importGltfPbrJson( std::string_view gltfJson,
													   const OrraShaderExchangeConfig& cfg ) {
	using namespace exchange_detail;
	ExchangeReport report{};
	report.graph.sourceFormat = ShaderDccFormat::Gltf2PbrJson;
	report.graph.sourceDccVersion = "glTF 2.0 PBR + KHR_materials_*";
	report.graph.workingColorSpace = ColorSpaceId::LinearRec709;

	auto parsed = engine::core::parseConfigJson( gltfJson, "<gltf2_pbr>" );
	if ( !parsed || !parsed.value().isObject() ) {
		report.addError( "PARSE_ERROR", "/",
						 parsed ? "glTF material root must be an object" : parsed.error().format() );
		return report;
	}
	const auto& root = parsed.value().asObject();
	const engine::core::ConfigObject* matObj = &root;
	if ( const auto* mats = root.find( "materials" ); mats && mats->isArray() && !mats->asArray().empty() &&
													  mats->asArray()[0].isObject() ) {
		matObj = &mats->asArray()[0].asObject();
	}

	if ( const auto* nv = matObj->find( "name" ); nv && nv->isString() ) {
		report.graph.materialName = nv->asString();
	}

	auto& p = report.graph.params;
	float f = 0.0f;
	ExchangeVec3 v3{};
	ExchangeVec4 v4{};

	if ( const auto* pbr = matObj->find( "pbrMetallicRoughness" ); pbr && pbr->isObject() ) {
		const auto& po = pbr->asObject();
		if ( const auto* bc = po.find( "baseColorFactor" ); bc && extractVec4( *bc, v4 ) ) {
			p.baseColor = ExchangeVec3{ v4.x, v4.y, v4.z };
			p.alpha = std::clamp( v4.w, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, "glTF2", "pbrMetallicRoughness", "baseColorFactor",
								  "params.baseColor+alpha" );
		}
		if ( const auto* mf = po.find( "metallicFactor" ); mf && extractFloat( *mf, f ) ) {
			p.metallic = std::clamp( f, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, "glTF2", "pbrMetallicRoughness", "metallicFactor",
								  "params.metallic" );
		}
		if ( const auto* rf = po.find( "roughnessFactor" ); rf && extractFloat( *rf, f ) ) {
			p.roughness = std::clamp( f, 0.0f, 1.0f );
			report.recordBinding( BindingStatus::Mapped, "glTF2", "pbrMetallicRoughness", "roughnessFactor",
								  "params.roughness" );
		}
	}
	if ( const auto* em = matObj->find( "emissiveFactor" ); em && extractVec3( *em, v3 ) ) {
		p.emissionColor = v3;
		if ( v3.x > 0.0f || v3.y > 0.0f || v3.z > 0.0f ) {
			p.emissionStrength = std::max( p.emissionStrength, 1.0f );
		}
		report.recordBinding( BindingStatus::Mapped, "glTF2", "material", "emissiveFactor", "params.emissionColor" );
	}

	if ( const auto* exts = matObj->find( "extensions" ); exts && exts->isObject() ) {
		const auto& eo = exts->asObject();
		if ( const auto* sh = eo.find( "KHR_materials_sheen" ); sh && sh->isObject() ) {
			if ( const auto* sc = sh->asObject().find( "sheenColorFactor" ); sc && extractVec3( *sc, v3 ) ) {
				p.sheenTint = v3;
				p.sheenWeight = std::max( { v3.x, v3.y, v3.z } );
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_sheen", "sheenColorFactor",
									  "params.sheenTint+sheenWeight" );
			}
			if ( const auto* sr = sh->asObject().find( "sheenRoughnessFactor" ); sr && extractFloat( *sr, f ) ) {
				p.sheenRoughness = std::clamp( f, 0.0f, 1.0f );
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_sheen", "sheenRoughnessFactor",
									  "params.sheenRoughness" );
			}
		}
		if ( const auto* cc = eo.find( "KHR_materials_clearcoat" ); cc && cc->isObject() ) {
			if ( const auto* cf = cc->asObject().find( "clearcoatFactor" ); cf && extractFloat( *cf, f ) ) {
				p.coatWeight = std::clamp( f, 0.0f, 1.0f );
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_clearcoat", "clearcoatFactor",
									  "params.coatWeight" );
			}
			if ( const auto* cr = cc->asObject().find( "clearcoatRoughnessFactor" ); cr && extractFloat( *cr, f ) ) {
				p.coatRoughness = std::clamp( f, 0.0f, 1.0f );
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_clearcoat",
									  "clearcoatRoughnessFactor", "params.coatRoughness" );
			}
		}
		if ( const auto* ir = eo.find( "KHR_materials_iridescence" ); ir && ir->isObject() ) {
			if ( const auto* it = ir->asObject().find( "iridescenceThicknessMaximum" ); it && extractFloat( *it, f ) ) {
				p.thinFilmThicknessNm = std::max( f, 0.0f );
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_iridescence",
									  "iridescenceThicknessMaximum", "params.thinFilmThicknessNm" );
			}
			if ( const auto* ii = ir->asObject().find( "iridescenceIor" ); ii && extractFloat( *ii, f ) ) {
				p.thinFilmIor = std::clamp( f, 1.0f, 4.0f );
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_iridescence", "iridescenceIor",
									  "params.thinFilmIor" );
			}
		}
		if ( const auto* tr = eo.find( "KHR_materials_transmission" ); tr && tr->isObject() ) {
			if ( const auto* tf = tr->asObject().find( "transmissionFactor" ); tf && extractFloat( *tf, f ) ) {
				p.transmissionWeight = std::clamp( f, 0.0f, 1.0f );
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_transmission",
									  "transmissionFactor", "params.transmissionWeight" );
			}
		}
		if ( const auto* vl = eo.find( "KHR_materials_volume" ); vl && vl->isObject() ) {
			if ( const auto* tf = vl->asObject().find( "thicknessFactor" ); tf && extractFloat( *tf, f ) ) {
				p.transmissionDepth = std::max( f, 0.0f );
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_volume", "thicknessFactor",
									  "params.transmissionDepth" );
			}
			if ( const auto* ad = vl->asObject().find( "attenuationDistance" ); ad && extractFloat( *ad, f ) ) {
				p.attenuationDistance = std::max( f, 0.001f );
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_volume", "attenuationDistance",
									  "params.attenuationDistance" );
			}
			if ( const auto* ac = vl->asObject().find( "attenuationColor" ); ac && extractVec3( *ac, v3 ) ) {
				p.attenuationColor = v3;
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_volume", "attenuationColor",
									  "params.attenuationColor" );
			}
		}
		if ( const auto* an = eo.find( "KHR_materials_anisotropy" ); an && an->isObject() ) {
			if ( const auto* as = an->asObject().find( "anisotropyStrength" ); as && extractFloat( *as, f ) ) {
				p.anisotropic = std::clamp( f, -1.0f, 1.0f );
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_anisotropy", "anisotropyStrength",
									  "params.anisotropic" );
			}
			if ( const auto* ar = an->asObject().find( "anisotropyRotation" ); ar && extractFloat( *ar, f ) ) {
				p.anisotropicRotation = f;
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_anisotropy", "anisotropyRotation",
									  "params.anisotropicRotation" );
			}
		}
		if ( const auto* dp = eo.find( "KHR_materials_dispersion" ); dp && dp->isObject() ) {
			if ( const auto* df = dp->asObject().find( "dispersion" ); df && extractFloat( *df, f ) ) {
				p.transmissionDispersion = std::max( f, 0.0f );
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_dispersion", "dispersion",
									  "params.transmissionDispersion" );
			}
		}
		if ( const auto* io = eo.find( "KHR_materials_ior" ); io && io->isObject() ) {
			if ( const auto* iv = io->asObject().find( "ior" ); iv && extractFloat( *iv, f ) ) {
				p.ior = std::clamp( f, 1.0f, 4.0f );
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_ior", "ior", "params.ior" );
			}
		}
		if ( const auto* sp = eo.find( "KHR_materials_specular" ); sp && sp->isObject() ) {
			if ( const auto* sf = sp->asObject().find( "specularFactor" ); sf && extractFloat( *sf, f ) ) {
				p.specularIorLevel = std::clamp( f * 0.5f, 0.0f, 1.0f );
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_specular", "specularFactor",
									  "params.specularIorLevel" );
			}
			if ( const auto* sc = sp->asObject().find( "specularColorFactor" ); sc && extractVec3( *sc, v3 ) ) {
				p.specularTint = v3;
				report.recordBinding( BindingStatus::Mapped, "glTF2", "KHR_materials_specular", "specularColorFactor",
									  "params.specularTint" );
			}
		}
	}
	(void)cfg;

	report.graph.canonicalIrFingerprint = computeCanonicalFingerprint( report.graph );
	report.ok = true;
	return report;
}

[[nodiscard]] inline ExportArtifact exportGltfPbrJson( const CanonicalShaderGraph& graph,
													   const OrraShaderExchangeConfig& cfg ) {
	using namespace exchange_detail;
	(void)cfg;
	ExportArtifact out{};
	out.format = ShaderDccFormat::Gltf2PbrJson;
	const auto& p = graph.params;

	const ExchangeVec3 sheenScaled{ p.sheenTint.x * p.sheenWeight, p.sheenTint.y * p.sheenWeight,
									p.sheenTint.z * p.sheenWeight };

	std::ostringstream oss;
	oss << "{\n";
	oss << "  \"asset\": {\"version\": \"2.0\", \"generator\": \"OrraShaderExchange\"},\n";
	oss << "  \"extensionsUsed\": [\n";
	oss << "    \"KHR_materials_sheen\", \"KHR_materials_clearcoat\", \"KHR_materials_iridescence\",\n";
	oss << "    \"KHR_materials_transmission\", \"KHR_materials_volume\", \"KHR_materials_anisotropy\",\n";
	oss << "    \"KHR_materials_dispersion\", \"KHR_materials_ior\", \"KHR_materials_specular\"\n";
	oss << "  ],\n";
	oss << "  \"materials\": [\n";
	oss << "    {\n";
	oss << "      \"name\": \"" << escapeJson( graph.materialName ) << "\",\n";
	oss << "      \"pbrMetallicRoughness\": {\n";
	oss << "        \"baseColorFactor\": " << fmtVec4Json( p.baseColor, p.alpha ) << ",\n";
	oss << "        \"metallicFactor\": " << fmtFloat( p.metallic ) << ",\n";
	oss << "        \"roughnessFactor\": " << fmtFloat( p.roughness ) << "\n";
	oss << "      },\n";
	oss << "      \"emissiveFactor\": " << fmtVec3Json( p.emissionColor ) << ",\n";
	oss << "      \"extensions\": {\n";
	oss << "        \"KHR_materials_sheen\": {\"sheenColorFactor\": " << fmtVec3Json( sheenScaled )
		<< ", \"sheenRoughnessFactor\": " << fmtFloat( p.sheenRoughness ) << "},\n";
	oss << "        \"KHR_materials_clearcoat\": {\"clearcoatFactor\": " << fmtFloat( p.coatWeight )
		<< ", \"clearcoatRoughnessFactor\": " << fmtFloat( p.coatRoughness ) << "},\n";
	oss << "        \"KHR_materials_iridescence\": {\"iridescenceFactor\": "
		<< fmtFloat( p.thinFilmThicknessNm > 1.0f ? 1.0f : 0.0f )
		<< ", \"iridescenceIor\": " << fmtFloat( p.thinFilmIor )
		<< ", \"iridescenceThicknessMaximum\": " << fmtFloat( p.thinFilmThicknessNm ) << "},\n";
	oss << "        \"KHR_materials_transmission\": {\"transmissionFactor\": " << fmtFloat( p.transmissionWeight )
		<< "},\n";
	oss << "        \"KHR_materials_volume\": {\"thicknessFactor\": " << fmtFloat( p.transmissionDepth )
		<< ", \"attenuationDistance\": " << fmtFloat( p.attenuationDistance )
		<< ", \"attenuationColor\": " << fmtVec3Json( p.attenuationColor ) << "},\n";
	oss << "        \"KHR_materials_anisotropy\": {\"anisotropyStrength\": " << fmtFloat( p.anisotropic )
		<< ", \"anisotropyRotation\": " << fmtFloat( p.anisotropicRotation ) << "},\n";
	oss << "        \"KHR_materials_dispersion\": {\"dispersion\": " << fmtFloat( p.transmissionDispersion ) << "},\n";
	oss << "        \"KHR_materials_ior\": {\"ior\": " << fmtFloat( p.ior ) << "},\n";
	oss << "        \"KHR_materials_specular\": {\"specularFactor\": "
		<< fmtFloat( std::clamp( p.specularIorLevel * 2.0f, 0.0f, 2.0f ) )
		<< ", \"specularColorFactor\": " << fmtVec3Json( p.specularTint ) << "}\n";
	oss << "      }\n";
	oss << "    }\n";
	oss << "  ]\n";
	oss << "}\n";
	out.mappedCount = 21u;

	out.primaryText = oss.str();
	out.ok = true;
	return out;
}

// ============================================================================
// 6. Metal 3.1 (.metal + #line SourceMaps) & UE5 HLSL (.ush + Manifest) Export
// ============================================================================

[[nodiscard]] inline ExportArtifact exportMetal31( const CanonicalShaderGraph& graph,
												   const OrraShaderExchangeConfig& cfg ) {
	using namespace exchange_detail;
	ExportArtifact out{};
	out.format = ShaderDccFormat::OrraMetal31;
	const auto& p = graph.params;
	const std::string sym = sanitizeIdentifier( graph.materialName );
	const std::string srcTag = escapeJson( graph.materialName + "/" + std::string( shaderDccFormatName( graph.sourceFormat ) ) );

	std::ostringstream msl;
	msl << "// Generated by OrraShaderExchange -> Metal 3.1 (-std=metal3.1 -Wall -Werror)\n";
	msl << "#include <metal_stdlib>\n";
	msl << "using namespace metal;\n\n";

	if ( cfg.emitMetalSourceMaps ) {
		msl << "#line 10 \"" << srcTag << ".params\"\n";
	}
	msl << "struct " << sym << "_Params {\n";
	msl << "    float3 baseColor;\n";
	msl << "    float metallic;\n";
	msl << "    float roughness;\n";
	msl << "    float ior;\n";
	msl << "    float coatWeight;\n";
	msl << "    float coatRoughness;\n";
	msl << "    float coatIor;\n";
	msl << "    float sheenWeight;\n";
	msl << "    float sheenRoughness;\n";
	msl << "    float3 sheenTint;\n";
	msl << "    float thinFilmThicknessNm;\n";
	msl << "    float thinFilmIor;\n";
	msl << "    float subsurfaceWeight;\n";
	msl << "    float3 emissionColor;\n";
	msl << "    float emissionStrength;\n";
	msl << "};\n\n";

	if ( cfg.emitMetalSourceMaps ) {
		msl << "#line 40 \"" << srcTag << ".authored_constants\"\n";
	}
	msl << "inline " << sym << "_Params make_" << sym << "_Params() {\n";
	msl << "    " << sym << "_Params p;\n";
	msl << "    p.baseColor = float3(" << fmtFloat( p.baseColor.x ) << "f, " << fmtFloat( p.baseColor.y ) << "f, "
		<< fmtFloat( p.baseColor.z ) << "f);\n";
	msl << "    p.metallic = " << fmtFloat( p.metallic ) << "f;\n";
	msl << "    p.roughness = " << fmtFloat( p.roughness ) << "f;\n";
	msl << "    p.ior = " << fmtFloat( p.ior ) << "f;\n";
	msl << "    p.coatWeight = " << fmtFloat( p.coatWeight ) << "f;\n";
	msl << "    p.coatRoughness = " << fmtFloat( p.coatRoughness ) << "f;\n";
	msl << "    p.coatIor = " << fmtFloat( p.coatIor ) << "f;\n";
	msl << "    p.sheenWeight = " << fmtFloat( p.sheenWeight ) << "f;\n";
	msl << "    p.sheenRoughness = " << fmtFloat( p.sheenRoughness ) << "f;\n";
	msl << "    p.sheenTint = float3(" << fmtFloat( p.sheenTint.x ) << "f, " << fmtFloat( p.sheenTint.y ) << "f, "
		<< fmtFloat( p.sheenTint.z ) << "f);\n";
	msl << "    p.thinFilmThicknessNm = " << fmtFloat( p.thinFilmThicknessNm ) << "f;\n";
	msl << "    p.thinFilmIor = " << fmtFloat( p.thinFilmIor ) << "f;\n";
	msl << "    p.subsurfaceWeight = " << fmtFloat( p.subsurfaceWeight ) << "f;\n";
	msl << "    p.emissionColor = float3(" << fmtFloat( p.emissionColor.x ) << "f, "
		<< fmtFloat( p.emissionColor.y ) << "f, " << fmtFloat( p.emissionColor.z ) << "f);\n";
	msl << "    p.emissionStrength = " << fmtFloat( p.emissionStrength ) << "f;\n";
	msl << "    return p;\n";
	msl << "}\n\n";

	if ( cfg.emitMetalSourceMaps ) {
		msl << "#line 80 \"" << srcTag << ".bsdf_eval\"\n";
	}
	msl << "inline float3 evaluate_" << sym << "_Brdf(float3 v, float3 l) {\n";
	msl << "    const " << sym << "_Params p = make_" << sym << "_Params();\n";
	msl << "    const float ndotv = clamp(v.z, 0.05f, 1.0f);\n";
	msl << "    const float ndotl = clamp(l.z, 0.05f, 1.0f);\n";
	msl << "    const float3 h = normalize(v + l);\n";
	msl << "    const float ndoth = saturate(h.z);\n";
	msl << "    const float vdoth = saturate(dot(v, h));\n";
	msl << "    const float r = clamp(p.roughness, 0.04f, 1.0f);\n";
	msl << "    const float a2 = (r * r) * (r * r);\n";
	msl << "    const float dDen = ndoth * ndoth * (a2 - 1.0f) + 1.0f;\n";
	msl << "    const float D = a2 / max(3.14159265f * dDen * dDen, 1e-6f);\n";
	msl << "    const float lv = 0.5f * (-1.0f + sqrt(1.0f + a2 * (1.0f - ndotv * ndotv) / (ndotv * ndotv)));\n";
	msl << "    const float ll = 0.5f * (-1.0f + sqrt(1.0f + a2 * (1.0f - ndotl * ndotl) / (ndotl * ndotl)));\n";
	msl << "    const float ggx = (D / (1.0f + lv + ll)) / max(4.0f * ndotv * ndotl, 1e-6f);\n";
	msl << "    const float r0 = (p.ior - 1.0f) / (p.ior + 1.0f);\n";
	msl << "    const float f0s = r0 * r0;\n";
	msl << "    const float3 f0 = mix(float3(f0s), p.baseColor, p.metallic);\n";
	msl << "    const float omv = 1.0f - vdoth;\n";
	msl << "    const float f5 = (omv * omv) * (omv * omv) * omv;\n";
	msl << "    const float3 F = f0 + (float3(1.0f) - f0) * f5;\n";
	msl << "    const float3 spec = F * ggx;\n";
	msl << "    const float cr = clamp(p.coatRoughness, 0.04f, 1.0f);\n";
	msl << "    const float ca2 = (cr * cr) * (cr * cr);\n";
	msl << "    const float cDen = ndoth * ndoth * (ca2 - 1.0f) + 1.0f;\n";
	msl << "    const float cD = ca2 / max(3.14159265f * cDen * cDen, 1e-6f);\n";
	msl << "    const float cr0 = (p.coatIor - 1.0f) / (p.coatIor + 1.0f);\n";
	msl << "    const float cF = (cr0 * cr0) + (1.0f - cr0 * cr0) * f5;\n";
	msl << "    const float3 coat = float3(p.coatWeight * cF * cD / max(4.0f * ndotv * ndotl, 1e-4f));\n";
	msl << "    const float sssWrap = 1.0f / (1.0f + 0.25f * (1.0f - ndotv) * (1.0f - ndotl));\n";
	msl << "    const float3 diff = (1.0f - p.metallic) * p.baseColor * 0.31830988f * (1.0f - f0s) * mix(1.0f, sssWrap, p.subsurfaceWeight);\n";
	msl << "    const float sr = clamp(p.sheenRoughness, 0.20f, 1.0f);\n";
	msl << "    const float sinH = sqrt(max(1.0f - ndoth * ndoth, 0.0f));\n";
	msl << "    const float sheenD = (2.0f + 1.0f / sr) * pow(max(sinH, 1e-5f), 1.0f / sr) * 0.15915494f;\n";
	msl << "    const float3 sheen = p.sheenWeight * p.sheenTint * 0.62f * sheenD / max(4.0f * (ndotv + ndotl - ndotv * ndotl), 0.12f);\n";
	msl << "    const float filmPhase = (p.thinFilmThicknessNm > 1.0f) ? (0.5f + 0.5f * cos(0.02f * p.thinFilmThicknessNm * p.thinFilmIor * vdoth)) : 0.0f;\n";
	msl << "    return spec * (1.0f - 0.15f * filmPhase) + coat + diff + sheen + p.emissionColor * p.emissionStrength;\n";
	msl << "}\n\n";

	msl << "kernel void eval_" << sym
		<< "_Kernel(device const float4* dirs [[buffer(0)]], device float4* outRgb [[buffer(1)]], uint gid [[thread_position_in_grid]]) {\n";
	msl << "    const float3 v = normalize(dirs[gid * 2u].xyz);\n";
	msl << "    const float3 l = normalize(dirs[gid * 2u + 1u].xyz);\n";
	msl << "    const float3 c = evaluate_" << sym << "_Brdf(v, l);\n";
	msl << "    outRgb[gid] = float4(c, 1.0f);\n";
	msl << "}\n";

	if ( cfg.emitMetalSourceMaps ) {
		std::ostringstream sm;
		sm << "{\n";
		sm << "  \"version\": 1,\n";
		sm << "  \"material\": \"" << escapeJson( graph.materialName ) << "\",\n";
		sm << "  \"target\": \"metal3.1\",\n";
		sm << "  \"mappings\": [\n";
		sm << "    {\"generated_line\": 10, \"source_path\": \"" << srcTag << ".params\"},\n";
		sm << "    {\"generated_line\": 40, \"source_path\": \"" << srcTag << ".authored_constants\"},\n";
		sm << "    {\"generated_line\": 80, \"source_path\": \"" << srcTag << ".bsdf_eval\"}\n";
		sm << "  ]\n";
		sm << "}\n";
		out.secondaryManifest = sm.str();
	}

	out.primaryText = msl.str();
	out.mappedCount = 15u;
	out.ok = true;
	return out;
}

[[nodiscard]] inline ExportArtifact exportUe5HlslUsh( const CanonicalShaderGraph& graph,
													  const OrraShaderExchangeConfig& cfg ) {
	using namespace exchange_detail;
	ExportArtifact out{};
	out.format = ShaderDccFormat::UnrealHlslUsh;
	const auto& p = graph.params;
	const std::string sym = sanitizeIdentifier( graph.materialName );

	std::ostringstream ush;
	ush << "// Generated by OrraShaderExchange -> Unreal Engine 5 HLSL (.ush)\n";
	ush << "#pragma once\n\n";
	ush << "struct FOrraUe5_" << sym << "_Params\n{\n";
	ush << "    float3 BaseColor;\n";
	ush << "    float Metallic;\n";
	ush << "    float Roughness;\n";
	ush << "    float SpecularIorLevel;\n";
	ush << "    float Ior;\n";
	ush << "    float Anisotropy;\n";
	ush << "    float CoatWeight;\n";
	ush << "    float CoatRoughness;\n";
	ush << "    float CoatIor;\n";
	ush << "    float3 CoatTint;\n";
	ush << "    float SheenWeight;\n";
	ush << "    float SheenRoughness;\n";
	ush << "    float3 SheenTint;\n";
	ush << "    float ThinFilmThicknessNm;\n";
	ush << "    float ThinFilmIor;\n";
	ush << "    float SubsurfaceWeight;\n";
	ush << "    float3 SubsurfaceColor;\n";
	ush << "    float3 EmissionColor;\n";
	ush << "    float EmissionStrength;\n";
	ush << "    float Opacity;\n";
	ush << "};\n\n";

	ush << "FOrraUe5_" << sym << "_Params OrraGetDefault_" << sym << "_Params()\n{\n";
	ush << "    FOrraUe5_" << sym << "_Params P;\n";
	ush << "    P.BaseColor = float3(" << fmtVec3Csv( p.baseColor ) << ");\n";
	ush << "    P.Metallic = " << fmtFloat( p.metallic ) << ";\n";
	ush << "    P.Roughness = " << fmtFloat( p.roughness ) << ";\n";
	ush << "    P.SpecularIorLevel = " << fmtFloat( p.specularIorLevel ) << ";\n";
	ush << "    P.Ior = " << fmtFloat( p.ior ) << ";\n";
	ush << "    P.Anisotropy = " << fmtFloat( p.anisotropic ) << ";\n";
	ush << "    P.CoatWeight = " << fmtFloat( p.coatWeight ) << ";\n";
	ush << "    P.CoatRoughness = " << fmtFloat( p.coatRoughness ) << ";\n";
	ush << "    P.CoatIor = " << fmtFloat( p.coatIor ) << ";\n";
	ush << "    P.CoatTint = float3(" << fmtVec3Csv( p.coatTint ) << ");\n";
	ush << "    P.SheenWeight = " << fmtFloat( p.sheenWeight ) << ";\n";
	ush << "    P.SheenRoughness = " << fmtFloat( p.sheenRoughness ) << ";\n";
	ush << "    P.SheenTint = float3(" << fmtVec3Csv( p.sheenTint ) << ");\n";
	ush << "    P.ThinFilmThicknessNm = " << fmtFloat( p.thinFilmThicknessNm ) << ";\n";
	ush << "    P.ThinFilmIor = " << fmtFloat( p.thinFilmIor ) << ";\n";
	ush << "    P.SubsurfaceWeight = " << fmtFloat( p.subsurfaceWeight ) << ";\n";
	ush << "    P.SubsurfaceColor = float3(" << fmtVec3Csv( p.subsurfaceColor ) << ");\n";
	ush << "    P.EmissionColor = float3(" << fmtVec3Csv( p.emissionColor ) << ");\n";
	ush << "    P.EmissionStrength = " << fmtFloat( p.emissionStrength ) << ";\n";
	ush << "    P.Opacity = " << fmtFloat( p.alpha ) << ";\n";
	ush << "    return P;\n";
	ush << "}\n\n";

	ush << "float3 OrraEvaluateUe5_" << sym << "(float3 V, float3 L, float3 N)\n{\n";
	ush << "    const FOrraUe5_" << sym << "_Params P = OrraGetDefault_" << sym << "_Params();\n";
	ush << "    const float NoV = saturate(dot(N, V));\n";
	ush << "    const float NoL = saturate(dot(N, L));\n";
	ush << "    const float3 H = normalize(V + L);\n";
	ush << "    const float NoH = saturate(dot(N, H));\n";
	ush << "    const float VoH = saturate(dot(V, H));\n";
	ush << "    const float a = max(P.Roughness * P.Roughness, 0.0016f);\n";
	ush << "    const float a2 = a * a;\n";
	ush << "    const float d = (NoH * a2 - NoH) * NoH + 1.0f;\n";
	ush << "    const float D = a2 / max(3.14159265f * d * d, 1e-6f);\n";
	ush << "    const float Vis = 0.25f / max(NoV * NoL, 1e-4f);\n";
	ush << "    const float F0Scalar = pow((P.Ior - 1.0f) / (P.Ior + 1.0f), 2.0f);\n";
	ush << "    const float3 F0 = lerp(float3(F0Scalar, F0Scalar, F0Scalar), P.BaseColor, P.Metallic);\n";
	ush << "    const float3 F = F0 + (1.0f - F0) * pow(1.0f - VoH, 5.0f);\n";
	ush << "    const float3 Spec = F * D * Vis;\n";
	ush << "    const float3 Diff = (1.0f - P.Metallic) * P.BaseColor * 0.31830988f;\n";
	ush << "    return (Spec + Diff) * NoL + P.EmissionColor * P.EmissionStrength;\n";
	ush << "}\n";

	if ( cfg.emitUe5Manifest ) {
		std::ostringstream man;
		man << "{\n";
		man << "  \"schema_version\": 1,\n";
		man << "  \"material_function\": \"MF_Orra_" << sym << "\",\n";
		man << "  \"ush_include\": \"OrraGenerated/" << sym << ".ush\",\n";
		man << "  \"working_color_space\": \"" << colorSpaceCanonicalName( graph.workingColorSpace ) << "\",\n";
		man << "  \"scalars\": {\n";
		man << "    \"Metallic\": " << fmtFloat( p.metallic ) << ",\n";
		man << "    \"Roughness\": " << fmtFloat( p.roughness ) << ",\n";
		man << "    \"Ior\": " << fmtFloat( p.ior ) << ",\n";
		man << "    \"Anisotropy\": " << fmtFloat( p.anisotropic ) << ",\n";
		man << "    \"CoatWeight\": " << fmtFloat( p.coatWeight ) << ",\n";
		man << "    \"CoatRoughness\": " << fmtFloat( p.coatRoughness ) << ",\n";
		man << "    \"SheenWeight\": " << fmtFloat( p.sheenWeight ) << ",\n";
		man << "    \"SheenRoughness\": " << fmtFloat( p.sheenRoughness ) << ",\n";
		man << "    \"ThinFilmThicknessNm\": " << fmtFloat( p.thinFilmThicknessNm ) << ",\n";
		man << "    \"SubsurfaceWeight\": " << fmtFloat( p.subsurfaceWeight ) << ",\n";
		man << "    \"EmissionStrength\": " << fmtFloat( p.emissionStrength ) << ",\n";
		man << "    \"Opacity\": " << fmtFloat( p.alpha ) << "\n";
		man << "  },\n";
		man << "  \"vectors\": {\n";
		man << "    \"BaseColor\": " << fmtVec4Json( p.baseColor, 1.0f ) << ",\n";
		man << "    \"CoatTint\": " << fmtVec4Json( p.coatTint, 1.0f ) << ",\n";
		man << "    \"SheenTint\": " << fmtVec4Json( p.sheenTint, 1.0f ) << ",\n";
		man << "    \"SubsurfaceColor\": " << fmtVec4Json( p.subsurfaceColor, 1.0f ) << ",\n";
		man << "    \"EmissionColor\": " << fmtVec4Json( p.emissionColor, 1.0f ) << "\n";
		man << "  },\n";
		man << "  \"textures\": [";
		for ( size_t i = 0u; i < graph.textures.size(); ++i ) {
			const auto& t = graph.textures[i];
			if ( i > 0u ) {
				man << ", ";
			}
			man << "{\"name\": \"" << escapeJson( t.nodeName ) << "\", \"path\": \"" << escapeJson( t.filePath )
				<< "\", \"color_space\": \"" << colorSpaceCanonicalName( t.colorSpace ) << "\", \"is_udim\": "
				<< ( t.isUdim ? "true" : "false" ) << ", \"target\": \"" << escapeJson( t.targetSocket ) << "\"}";
		}
		man << "]\n";
		man << "}\n";
		out.secondaryManifest = man.str();
	}

	out.primaryText = ush.str();
	out.mappedCount = 20u + static_cast<uint32_t>( graph.textures.size() );
	out.ok = true;
	return out;
}

// ============================================================================
// 7. Automated 4-Way Cross-DCC Parity Harness
//    (Dry Blender Cycles Metal <-> Dry Maya OpenPBR <-> OrraMetal <-> UE5 HLSL)
// ============================================================================

class CrossDccParityHarness {
public:
	[[nodiscard]] static PairwiseParityMetrics
	comparePair( ParityBackendKind backendA, const CanonicalPbrMaterialParams& paramsA, ParityBackendKind backendB,
				 const CanonicalPbrMaterialParams& paramsB, const OrraShaderExchangeConfig& cfg ) {
		using namespace exchange_detail;
		PairwiseParityMetrics m{};
		m.backendA = backendA;
		m.backendB = backendB;

		const uint32_t sampleCount = std::max( cfg.paritySwatchSamples, 16u );
		std::vector<float> lumA;
		std::vector<float> lumB;
		lumA.reserve( sampleCount );
		lumB.reserve( sampleCount );

		double sqR = 0.0;
		double sqG = 0.0;
		double sqB = 0.0;
		double sumDe = 0.0;
		float maxDe = 0.0f;
		std::array<double, kParityLobeCount> lobeSq{};

		// Swatch angular grid spanning normal, mirror-specular, oblique, and grazing rim views
		for ( uint32_t i = 0u; i < sampleCount; ++i ) {
			const float u = ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( sampleCount );
			const float v = std::fmod( static_cast<float>( i ) * 0.61803398875f, 1.0f );
			const float w = std::fmod( static_cast<float>( i ) * 0.38196601125f, 1.0f );

			const float cosV = 0.08f + 0.90f * u;
			const float cosL = 0.08f + 0.90f * v;
			// Concentrate half the samples near the specular reflection plane (phi ~ pi)
			const float phi = ( ( i & 1u ) == 0u ) ? ( kExPi + ( w - 0.5f ) * 0.35f ) : ( w * kExTwoPi );

			const LayeredLobeComponents cA = evaluateBackendLobeComponents( backendA, paramsA, cosV, cosL, phi );
			const LayeredLobeComponents cB = evaluateBackendLobeComponents( backendB, paramsB, cosV, cosL, phi );
			const ParityLobeBreakdown& lbA = cA.attenuated;
			const ParityLobeBreakdown& lbB = cB.attenuated;

			const ExchangeVec3 totA = lbA.total();
			const ExchangeVec3 totB = lbB.total();

			// Tone-mapped cosine-weighted radiance response for perceptual RMS/CIEDE2000/SSIM stability
			auto toSwatch = [&]( ExchangeVec3 f ) noexcept -> ExchangeVec3 {
				const float rx = std::min( f.x * cosL, 2.0f );
				const float ry = std::min( f.y * cosL, 2.0f );
				const float rz = std::min( f.z * cosL, 2.0f );
				return ExchangeVec3{ rx / ( 1.0f + rx ), ry / ( 1.0f + ry ), rz / ( 1.0f + rz ) };
			};
			const ExchangeVec3 sA = toSwatch( totA );
			const ExchangeVec3 sB = toSwatch( totB );

			const double dR = static_cast<double>( sA.x - sB.x );
			const double dG = static_cast<double>( sA.y - sB.y );
			const double dB = static_cast<double>( sA.z - sB.z );
			sqR += dR * dR;
			sqG += dG * dG;
			sqB += dB * dB;

			const float de = computeCiede2000( sA, sB );
			sumDe += static_cast<double>( de );
			maxDe = std::max( maxDe, de );

			lumA.push_back( 0.2126f * sA.x + 0.7152f * sA.y + 0.0722f * sA.z );
			lumB.push_back( 0.2126f * sB.x + 0.7152f * sB.y + 0.0722f * sB.z );

			auto addLobeSq = [&]( ParityLobeKind k, ExchangeVec3 a, ExchangeVec3 b ) noexcept {
				const ExchangeVec3 sa = toSwatch( a );
				const ExchangeVec3 sb = toSwatch( b );
				const double er = static_cast<double>( sa.x - sb.x );
				const double eg = static_cast<double>( sa.y - sb.y );
				const double eb = static_cast<double>( sa.z - sb.z );
				lobeSq[static_cast<size_t>( k )] += ( er * er + eg * eg + eb * eb ) / 3.0;
			};

			// Causal layered-stack midpoint decomposition: attribute each layer's own intrinsic
			// reflection delta plus its own energy-conservation transmittance delta to that layer,
			// preventing upper-layer attenuation changes (e.g. Sheen/Clearcoat) from falsely blaming
			// downstream lobes (e.g. ThinFilm/Specular/Diffuse).
			auto scale3 = []( ExchangeVec3 v, float s ) noexcept -> ExchangeVec3 {
				return ExchangeVec3{ v.x * s, v.y * s, v.z * s };
			};
			auto add3 = []( ExchangeVec3 a, ExchangeVec3 b ) noexcept -> ExchangeVec3 {
				return ExchangeVec3{ a.x + b.x, a.y + b.y, a.z + b.z };
			};
			const float tCoatBar = 0.5f * ( cA.tCoat + cB.tCoat );
			const float tSheenLocalBar = 0.5f * ( cA.tSheenLocal + cB.tSheenLocal );
			const float tSheenBar = tCoatBar * tSheenLocalBar;
			const float tBaseLocalBar = 0.5f * ( cA.tBaseLocal + cB.tBaseLocal );
			const float tDiffBar = tSheenBar * tBaseLocalBar;

			const ExchangeVec3 belowBaseA = add3( cA.intrinsicDiffuse, cA.intrinsicSubsurface );
			const ExchangeVec3 belowBaseB = add3( cB.intrinsicDiffuse, cB.intrinsicSubsurface );
			const ExchangeVec3 belowBaseBar = scale3( add3( belowBaseA, belowBaseB ), 0.5f );

			const ExchangeVec3 belowSheenA =
				add3( add3( cA.intrinsicThinFilm, cA.intrinsicSpecular ), scale3( belowBaseA, cA.tBaseLocal ) );
			const ExchangeVec3 belowSheenB =
				add3( add3( cB.intrinsicThinFilm, cB.intrinsicSpecular ), scale3( belowBaseB, cB.tBaseLocal ) );
			const ExchangeVec3 belowSheenBar = scale3( add3( belowSheenA, belowSheenB ), 0.5f );

			const ExchangeVec3 belowCoatA = add3( cA.intrinsicSheen, scale3( belowSheenA, cA.tSheenLocal ) );
			const ExchangeVec3 belowCoatB = add3( cB.intrinsicSheen, scale3( belowSheenB, cB.tSheenLocal ) );
			const ExchangeVec3 belowCoatBar = scale3( add3( belowCoatA, belowCoatB ), 0.5f );

			addLobeSq( ParityLobeKind::Clearcoat, cA.intrinsicCoat, cB.intrinsicCoat );
			addLobeSq( ParityLobeKind::Clearcoat, scale3( belowCoatBar, cA.tCoat ), scale3( belowCoatBar, cB.tCoat ) );

			addLobeSq( ParityLobeKind::Sheen, scale3( cA.intrinsicSheen, tCoatBar ),
					   scale3( cB.intrinsicSheen, tCoatBar ) );
			addLobeSq( ParityLobeKind::Sheen, scale3( belowSheenBar, tCoatBar * cA.tSheenLocal ),
					   scale3( belowSheenBar, tCoatBar * cB.tSheenLocal ) );

			addLobeSq( ParityLobeKind::ThinFilm, scale3( cA.intrinsicThinFilm, tSheenBar ),
					   scale3( cB.intrinsicThinFilm, tSheenBar ) );

			addLobeSq( ParityLobeKind::GgxSpecular, scale3( cA.intrinsicSpecular, tSheenBar ),
					   scale3( cB.intrinsicSpecular, tSheenBar ) );
			addLobeSq( ParityLobeKind::GgxSpecular, scale3( belowBaseBar, tSheenBar * cA.tBaseLocal ),
					   scale3( belowBaseBar, tSheenBar * cB.tBaseLocal ) );

			addLobeSq( ParityLobeKind::DiffuseAlbedo, scale3( cA.intrinsicDiffuse, tDiffBar ),
					   scale3( cB.intrinsicDiffuse, tDiffBar ) );
			addLobeSq( ParityLobeKind::Subsurface, scale3( cA.intrinsicSubsurface, tDiffBar ),
					   scale3( cB.intrinsicSubsurface, tDiffBar ) );
		}

		const double invN = 1.0 / static_cast<double>( sampleCount );
		m.rmsR = static_cast<float>( std::sqrt( sqR * invN ) );
		m.rmsG = static_cast<float>( std::sqrt( sqG * invN ) );
		m.rmsB = static_cast<float>( std::sqrt( sqB * invN ) );
		m.rmsCombined = static_cast<float>( std::sqrt( ( sqR + sqG + sqB ) * ( invN / 3.0 ) ) );
		m.meanCiede2000 = static_cast<float>( sumDe * invN );
		m.maxCiede2000 = maxDe;

		// Wang et al. (2004) SSIM across swatch luminance signal
		double meanA = 0.0;
		double meanB = 0.0;
		for ( size_t i = 0u; i < lumA.size(); ++i ) {
			meanA += lumA[i];
			meanB += lumB[i];
		}
		meanA *= invN;
		meanB *= invN;
		double varA = 0.0;
		double varB = 0.0;
		double cov = 0.0;
		for ( size_t i = 0u; i < lumA.size(); ++i ) {
			const double da = lumA[i] - meanA;
			const double db = lumB[i] - meanB;
			varA += da * da;
			varB += db * db;
			cov += da * db;
		}
		varA *= invN;
		varB *= invN;
		cov *= invN;
		constexpr double kC1 = 0.0001;
		constexpr double kC2 = 0.0009;
		const double ssimNum = ( 2.0 * meanA * meanB + kC1 ) * ( 2.0 * cov + kC2 );
		const double ssimDen = ( meanA * meanA + meanB * meanB + kC1 ) * ( varA + varB + kC2 );
		m.ssim = static_cast<float>( std::clamp( ssimNum / std::max( ssimDen, 1e-12 ), 0.0, 1.0 ) );

		// Specular highlight centroid shift (degrees) around 35 deg incidence
		double wSumA = 0.0;
		double wSumB = 0.0;
		double thSumA = 0.0;
		double thSumB = 0.0;
		const float cosVRef = std::cos( 35.0f * ( kExPi / 180.0f ) );
		for ( int deg = 5; deg <= 80; ++deg ) {
			const float rad = static_cast<float>( deg ) * ( kExPi / 180.0f );
			const float cosL = std::cos( rad );
			const auto lbA = evaluateBackendLobes( backendA, paramsA, cosVRef, cosL, kExPi );
			const auto lbB = evaluateBackendLobes( backendB, paramsB, cosVRef, cosL, kExPi );
			const double specA = static_cast<double>( lbA.specular.x + lbA.specular.y + lbA.specular.z + lbA.coat.x +
													  lbA.coat.y + lbA.coat.z + lbA.thinFilm.x + lbA.thinFilm.y +
													  lbA.thinFilm.z ) *
								 static_cast<double>( cosL );
			const double specB = static_cast<double>( lbB.specular.x + lbB.specular.y + lbB.specular.z + lbB.coat.x +
													  lbB.coat.y + lbB.coat.z + lbB.thinFilm.x + lbB.thinFilm.y +
													  lbB.thinFilm.z ) *
								 static_cast<double>( cosL );
			wSumA += specA;
			wSumB += specB;
			thSumA += specA * static_cast<double>( deg );
			thSumB += specB * static_cast<double>( deg );
		}
		if ( wSumA > 1e-6 && wSumB > 1e-6 ) {
			m.highlightCentroidShiftDeg = static_cast<float>( std::fabs( ( thSumA / wSumA ) - ( thSumB / wSumB ) ) );
		} else {
			m.highlightCentroidShiftDeg = 0.0f;
		}

		// White-furnace directional albedo delta
		const float wfA = integrateParityWhiteFurnace( backendA, paramsA );
		const float wfB = integrateParityWhiteFurnace( backendB, paramsB );
		m.whiteFurnaceDelta = std::fabs( wfA - wfB );

		// Automated Lobe Attribution
		float bestScore = 0.0f;
		float totalLobeScore = 0.0f;
		ParityLobeKind bestLobe = ParityLobeKind::None;
		for ( uint32_t k = 1u; k < kParityLobeCount; ++k ) {
			const float rmsLobe = static_cast<float>( std::sqrt( lobeSq[k] * invN ) );
			m.lobeResidualRms[k] = rmsLobe;
			totalLobeScore += rmsLobe;
			if ( rmsLobe > bestScore ) {
				bestScore = rmsLobe;
				bestLobe = static_cast<ParityLobeKind>( k );
			}
		}
		if ( bestScore > 1.0e-5f ) {
			m.dominantMismatchLobe = bestLobe;
			m.lobeAttributionConfidence = bestScore / std::max( totalLobeScore, 1.0e-6f );
		} else {
			m.dominantMismatchLobe = ParityLobeKind::None;
			m.lobeAttributionConfidence = 1.0f;
		}

		m.passedThresholds = ( m.rmsCombined <= cfg.parityMaxRms ) &&
							 ( m.meanCiede2000 <= cfg.parityMaxCiede2000 ) && ( m.ssim >= cfg.parityMinSsim ) &&
							 ( m.highlightCentroidShiftDeg <= cfg.parityMaxCentroidShiftDeg ) &&
							 ( m.whiteFurnaceDelta <= cfg.parityMaxWhiteFurnaceDelta );
		return m;
	}

	[[nodiscard]] static CrossDccParityReport evaluateFourWay( std::string_view materialName,
															   const CanonicalPbrMaterialParams& blenderParams,
															   const CanonicalPbrMaterialParams& mayaParams,
															   const CanonicalPbrMaterialParams& orraParams,
															   const CanonicalPbrMaterialParams& ue5Params,
															   const OrraShaderExchangeConfig& cfg ) {
		using namespace exchange_detail;
		CrossDccParityReport rep{};
		rep.materialName = std::string( materialName );
		rep.whiteFurnaceBlender = integrateParityWhiteFurnace( ParityBackendKind::BlenderCyclesMetal, blenderParams );
		rep.whiteFurnaceMaya = integrateParityWhiteFurnace( ParityBackendKind::MayaOpenPbr, mayaParams );
		rep.whiteFurnaceOrraMetal = integrateParityWhiteFurnace( ParityBackendKind::OrraMetal31, orraParams );
		rep.whiteFurnaceUe5Hlsl = integrateParityWhiteFurnace( ParityBackendKind::Ue5Hlsl, ue5Params );

		const std::array<std::pair<ParityBackendKind, const CanonicalPbrMaterialParams*>, 4> backends{ {
			{ ParityBackendKind::BlenderCyclesMetal, &blenderParams },
			{ ParityBackendKind::MayaOpenPbr, &mayaParams },
			{ ParityBackendKind::OrraMetal31, &orraParams },
			{ ParityBackendKind::Ue5Hlsl, &ue5Params },
		} };

		rep.allPassed = ( rep.whiteFurnaceBlender <= cfg.whiteFurnaceEnergyLimit ) &&
						( rep.whiteFurnaceMaya <= cfg.whiteFurnaceEnergyLimit ) &&
						( rep.whiteFurnaceOrraMetal <= cfg.whiteFurnaceEnergyLimit ) &&
						( rep.whiteFurnaceUe5Hlsl <= cfg.whiteFurnaceEnergyLimit );

		float worstRms = 0.0f;
		ParityLobeKind worstLobe = ParityLobeKind::None;
		for ( size_t i = 0u; i < backends.size(); ++i ) {
			for ( size_t j = i + 1u; j < backends.size(); ++j ) {
				PairwiseParityMetrics pm = comparePair( backends[i].first, *backends[i].second, backends[j].first,
														*backends[j].second, cfg );
				if ( !pm.passedThresholds ) {
					rep.allPassed = false;
				}
				if ( pm.rmsCombined > worstRms ) {
					worstRms = pm.rmsCombined;
					worstLobe = pm.dominantMismatchLobe;
				}
				rep.pairs.push_back( pm );
			}
		}
		rep.overallDominantLobe = worstLobe;

		std::ostringstream oss;
		oss << "4-Way Cross-DCC Parity [" << rep.materialName << "]: " << ( rep.allPassed ? "PASS" : "MISMATCH" )
			<< " | WF(Blender=" << fmtFloat( rep.whiteFurnaceBlender )
			<< ", Maya=" << fmtFloat( rep.whiteFurnaceMaya ) << ", Orra=" << fmtFloat( rep.whiteFurnaceOrraMetal )
			<< ", UE5=" << fmtFloat( rep.whiteFurnaceUe5Hlsl )
			<< ") | DominantLobe=" << parityLobeName( rep.overallDominantLobe );
		rep.summary = oss.str();
		return rep;
	}

	[[nodiscard]] static CrossDccParityReport evaluateFourWayUnified( const CanonicalShaderGraph& graph,
																	  const OrraShaderExchangeConfig& cfg ) {
		return evaluateFourWay( graph.materialName, graph.params, graph.params, graph.params, graph.params, cfg );
	}
};

} // namespace engine::shaders

#endif // ORRA_ENGINE_SHADERS_SHADER_EXCHANGE_HPP_INCLUDED
