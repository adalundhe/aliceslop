#pragma once

// ============================================================================
// OrraMetal Pillar #9: SceneRecipeDslAndPresetExplorer
//
// Declarative Fluent SceneRecipe Composition DSL + Runtime Fuzzy Preset Search,
// VRAM-Budget Filtering, Stack Override Diff, and Live Delta Preset Capture:
//   1. Strict Engine-only mirrored configuration:
//      `OrraMetal/Engine/Config/API/scene_recipe_dsl_and_preset_explorer_config.json`
//   2. Fluent `SceneRecipe` / `OrraSceneRecipe` + `SceneRecipeBuilder` DSL with
//      strict RFC 8259 JSON round-trip (`toJson()` / `fromJson()`) and
//      deterministic `SceneRecipeCompiler::compile(...)` + atomic
//      `SceneRecipeCompiler::applyToRegistry(...)`.
//   3. Zero-external-dependency in-engine `PresetExplorer` indexing all shipped
//      directory and compact catalog presets from `PresetLibrary`:
//      - Ranked multi-field token + fuzzy subsequence `search(...)`
//      - Leaf-level module JSON `diffPresets(presetIdA, presetIdB)`
//      - Ordered stack simulation `previewStack(...)` with `ShadowedKeyConflict`
//      - Minimal sparse live-diff `captureDeltaPreset(...)` ready for
//        `Tools/orra-presets.py validate`
//
// Design invariants:
//   - Pure C++20 (`-std=c++20 -Wall -Wextra -Werror`) — compiles identically
//     under both `-x c++` and `-x objective-c++`
//   - 100% engine-generic (zero project/game dependencies or symbols)
//   - Zero-cost disabled path (`enabled == false` allocates 0 bytes and performs
//     zero work)
// ============================================================================

#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PresetLibrary.hpp"
#include "Engine/Core/Units.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <charconv>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::api {

// ============================================================================
// 1. Strict Engine-Only Config Schema
//    (`Engine/Config/API/scene_recipe_dsl_and_preset_explorer_config.json`)
// ============================================================================
struct SceneRecipeDslAndPresetExplorerConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	float defaultVramCeilingMiB = 256.0f;
	uint32_t maxPresetsPerRecipe = 32u;
	uint32_t maxSearchResults = 32u;
	bool enableFuzzySubsequenceMatch = true;
	bool strictVramBudgetEnforcement = true;
	bool requireKnownPresets = true;

	[[nodiscard]] bool operator==( const SceneRecipeDslAndPresetExplorerConfig& ) const = default;

	[[nodiscard]] static engine::core::ConfigResult<SceneRecipeDslAndPresetExplorerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		SceneRecipeDslAndPresetExplorerConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.defaultVramCeilingMiB = r.requireFloat( "default_vram_ceiling_mib", 1.0f, 1048576.0f );
		cfg.maxPresetsPerRecipe = r.requireUint( "max_presets_per_recipe", 1u, 1024u );
		cfg.maxSearchResults = r.requireUint( "max_search_results", 1u, 4096u );
		cfg.enableFuzzySubsequenceMatch = r.requireBool( "enable_fuzzy_subsequence_match" );
		cfg.strictVramBudgetEnforcement = r.requireBool( "strict_vram_budget_enforcement" );
		cfg.requireKnownPresets = r.requireBool( "require_known_presets" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<SceneRecipeDslAndPresetExplorerConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<SceneRecipeDslAndPresetExplorerConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SceneRecipeDslAndPresetExplorerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SceneRecipeDslAndPresetExplorerConfig>(
			"API/SceneRecipeDslAndPresetExplorer" );
	}
};

// ============================================================================
// 2. Studio Enable Bitmask & Declarative Scene Studio Profiles
// ============================================================================
enum class SceneStudioBit : uint32_t {
	None = 0u,
	CoreAndStreaming = 1u << 0u,
	VisualsAndMaterials = 1u << 1u,
	Audio = 1u << 2u,
	Physics = 1u << 3u,
	AiAndGameplay = 1u << 4u,
	CharacterMotionAndBio = 1u << 5u,
	WorldAndWeather = 1u << 6u,
	CinemaAndAutomation = 1u << 7u,
	FrontierRender = 1u << 8u,
	ProductionAndPlatform = 1u << 9u,
};

[[nodiscard]] constexpr uint32_t toStudioMask( SceneStudioBit bit ) noexcept {
	return static_cast<uint32_t>( bit );
}

[[nodiscard]] constexpr uint32_t operator|( SceneStudioBit a, SceneStudioBit b ) noexcept {
	return toStudioMask( a ) | toStudioMask( b );
}

[[nodiscard]] constexpr uint32_t operator|( uint32_t mask, SceneStudioBit b ) noexcept {
	return mask | toStudioMask( b );
}

[[nodiscard]] constexpr bool hasStudioBit( uint32_t mask, SceneStudioBit bit ) noexcept {
	const uint32_t b = toStudioMask( bit );
	return b != 0u && ( mask & b ) == b;
}

inline constexpr std::array<SceneStudioBit, 10> kAllSceneStudioBits = {
	SceneStudioBit::CoreAndStreaming,	   SceneStudioBit::VisualsAndMaterials,
	SceneStudioBit::Audio,				   SceneStudioBit::Physics,
	SceneStudioBit::AiAndGameplay,		   SceneStudioBit::CharacterMotionAndBio,
	SceneStudioBit::WorldAndWeather,	   SceneStudioBit::CinemaAndAutomation,
	SceneStudioBit::FrontierRender,		   SceneStudioBit::ProductionAndPlatform,
};

[[nodiscard]] constexpr std::string_view studioBitName( SceneStudioBit bit ) noexcept {
	switch ( bit ) {
		case SceneStudioBit::None:
			return "None";
		case SceneStudioBit::CoreAndStreaming:
			return "CoreAndStreaming";
		case SceneStudioBit::VisualsAndMaterials:
			return "VisualsAndMaterials";
		case SceneStudioBit::Audio:
			return "Audio";
		case SceneStudioBit::Physics:
			return "Physics";
		case SceneStudioBit::AiAndGameplay:
			return "AiAndGameplay";
		case SceneStudioBit::CharacterMotionAndBio:
			return "CharacterMotionAndBio";
		case SceneStudioBit::WorldAndWeather:
			return "WorldAndWeather";
		case SceneStudioBit::CinemaAndAutomation:
			return "CinemaAndAutomation";
		case SceneStudioBit::FrontierRender:
			return "FrontierRender";
		case SceneStudioBit::ProductionAndPlatform:
			return "ProductionAndPlatform";
	}
	return "Unknown";
}

// Lean Apple Silicon TBDR / aliased-heap baseline VRAM estimate per enabled studio.
[[nodiscard]] constexpr float studioBaselineVramMiB( SceneStudioBit bit ) noexcept {
	switch ( bit ) {
		case SceneStudioBit::None:
			return 0.0f;
		case SceneStudioBit::CoreAndStreaming:
			return 2.0f;
		case SceneStudioBit::VisualsAndMaterials:
			return 6.0f;
		case SceneStudioBit::Audio:
			return 2.0f;
		case SceneStudioBit::Physics:
			return 4.0f;
		case SceneStudioBit::AiAndGameplay:
			return 2.0f;
		case SceneStudioBit::CharacterMotionAndBio:
			return 4.0f;
		case SceneStudioBit::WorldAndWeather:
			return 3.0f;
		case SceneStudioBit::CinemaAndAutomation:
			return 2.0f;
		case SceneStudioBit::FrontierRender:
			return 2.0f;
		case SceneStudioBit::ProductionAndPlatform:
			return 3.0f;
	}
	return 0.0f;
}

enum class SceneStudioProfile : uint8_t {
	HeadlessServer = 0u,
	MinimalLookDev = 1u,
	GameplayAction = 2u,
	OpenWorldExploration = 3u,
	CinematicProduction = 4u,
	FullStudio = 5u,
	Custom = 6u,
};

[[nodiscard]] constexpr std::string_view sceneStudioProfileName( SceneStudioProfile profile ) noexcept {
	switch ( profile ) {
		case SceneStudioProfile::HeadlessServer:
			return "HeadlessServer";
		case SceneStudioProfile::MinimalLookDev:
			return "MinimalLookDev";
		case SceneStudioProfile::GameplayAction:
			return "GameplayAction";
		case SceneStudioProfile::OpenWorldExploration:
			return "OpenWorldExploration";
		case SceneStudioProfile::CinematicProduction:
			return "CinematicProduction";
		case SceneStudioProfile::FullStudio:
			return "FullStudio";
		case SceneStudioProfile::Custom:
			return "Custom";
	}
	return "Unknown";
}

[[nodiscard]] inline std::optional<SceneStudioProfile>
parseSceneStudioProfile( std::string_view name ) noexcept {
	if ( name == "HeadlessServer" )
		return SceneStudioProfile::HeadlessServer;
	if ( name == "MinimalLookDev" )
		return SceneStudioProfile::MinimalLookDev;
	if ( name == "GameplayAction" )
		return SceneStudioProfile::GameplayAction;
	if ( name == "OpenWorldExploration" )
		return SceneStudioProfile::OpenWorldExploration;
	if ( name == "CinematicProduction" )
		return SceneStudioProfile::CinematicProduction;
	if ( name == "FullStudio" )
		return SceneStudioProfile::FullStudio;
	if ( name == "Custom" )
		return SceneStudioProfile::Custom;
	return std::nullopt;
}

[[nodiscard]] constexpr uint32_t studioMaskForProfile( SceneStudioProfile profile ) noexcept {
	switch ( profile ) {
		case SceneStudioProfile::HeadlessServer:
			return toStudioMask( SceneStudioBit::CoreAndStreaming );
		case SceneStudioProfile::MinimalLookDev:
			return SceneStudioBit::CoreAndStreaming | SceneStudioBit::VisualsAndMaterials;
		case SceneStudioProfile::GameplayAction:
			return SceneStudioBit::CoreAndStreaming | SceneStudioBit::VisualsAndMaterials |
				   SceneStudioBit::Audio | SceneStudioBit::Physics | SceneStudioBit::AiAndGameplay |
				   SceneStudioBit::CharacterMotionAndBio;
		case SceneStudioProfile::OpenWorldExploration:
			return SceneStudioBit::CoreAndStreaming | SceneStudioBit::VisualsAndMaterials |
				   SceneStudioBit::Audio | SceneStudioBit::Physics | SceneStudioBit::AiAndGameplay |
				   SceneStudioBit::CharacterMotionAndBio | SceneStudioBit::WorldAndWeather;
		case SceneStudioProfile::CinematicProduction:
			return SceneStudioBit::CoreAndStreaming | SceneStudioBit::VisualsAndMaterials |
				   SceneStudioBit::Audio | SceneStudioBit::WorldAndWeather |
				   SceneStudioBit::CinemaAndAutomation | SceneStudioBit::FrontierRender;
		case SceneStudioProfile::FullStudio:
			return SceneStudioBit::CoreAndStreaming | SceneStudioBit::VisualsAndMaterials |
				   SceneStudioBit::Audio | SceneStudioBit::Physics | SceneStudioBit::AiAndGameplay |
				   SceneStudioBit::CharacterMotionAndBio | SceneStudioBit::WorldAndWeather |
				   SceneStudioBit::CinemaAndAutomation | SceneStudioBit::FrontierRender |
				   SceneStudioBit::ProductionAndPlatform;
		case SceneStudioProfile::Custom:
			return toStudioMask( SceneStudioBit::CoreAndStreaming );
	}
	return toStudioMask( SceneStudioBit::CoreAndStreaming );
}

[[nodiscard]] inline SceneStudioBit inferStudioBitForModulePath( std::string_view modulePath ) noexcept {
	if ( modulePath.starts_with( "Audio/" ) )
		return SceneStudioBit::Audio;
	if ( modulePath.starts_with( "Physics/" ) )
		return SceneStudioBit::Physics;
	if ( modulePath.starts_with( "AI/" ) || modulePath.starts_with( "Combat/" ) )
		return SceneStudioBit::AiAndGameplay;
	if ( modulePath.starts_with( "Animation/" ) || modulePath.starts_with( "Rigging/" ) ||
		 modulePath.starts_with( "Biomechanics/" ) )
		return SceneStudioBit::CharacterMotionAndBio;
	if ( modulePath.starts_with( "World/" ) )
		return SceneStudioBit::WorldAndWeather;
	if ( modulePath.starts_with( "Camera/" ) || modulePath.starts_with( "Cinematics/" ) ||
		 modulePath.starts_with( "Core/Automation/" ) )
		return SceneStudioBit::CinemaAndAutomation;
	if ( modulePath.starts_with( "Render/Denoising/" ) || modulePath.starts_with( "Render/Frontier/" ) ||
		 modulePath.starts_with( "Render/Graph/" ) || modulePath.starts_with( "Render/Neural/" ) ||
		 modulePath.starts_with( "Render/WaveOptics/" ) || modulePath.starts_with( "Render/TAA/" ) ||
		 modulePath.starts_with( "Render/Modes/" ) || modulePath.starts_with( "Render/VFX/" ) ||
		 modulePath.starts_with( "VFX/" ) )
		return SceneStudioBit::FrontierRender;
	if ( modulePath.starts_with( "Render/" ) || modulePath.starts_with( "Color/" ) ||
		 modulePath.starts_with( "Materials/" ) )
		return SceneStudioBit::VisualsAndMaterials;
	if ( modulePath.starts_with( "Tools/" ) || modulePath.starts_with( "UI/" ) ||
		 modulePath.starts_with( "Platform/" ) || modulePath.starts_with( "Telemetry/" ) ||
		 modulePath.starts_with( "Cooker/" ) || modulePath.starts_with( "Build/" ) ||
		 modulePath.starts_with( "Network/Services/" ) )
		return SceneStudioBit::ProductionAndPlatform;
	return SceneStudioBit::CoreAndStreaming;
}

// ============================================================================
// 3. Internal Pure-C++20 Utilities (Canonical JSON, Hashing, Fuzzy Matching,
//    VRAM Parsing & Overlay Materialization)
// ============================================================================
namespace detail {

[[nodiscard]] inline std::string toLowerAscii( std::string_view input ) {
	std::string out;
	out.reserve( input.size() );
	for ( const unsigned char ch : input ) {
		out.push_back( static_cast<char>( std::tolower( ch ) ) );
	}
	return out;
}

[[nodiscard]] inline std::string_view trimAscii( std::string_view sv ) noexcept {
	while ( !sv.empty() && std::isspace( static_cast<unsigned char>( sv.front() ) ) ) {
		sv.remove_prefix( 1u );
	}
	while ( !sv.empty() && std::isspace( static_cast<unsigned char>( sv.back() ) ) ) {
		sv.remove_suffix( 1u );
	}
	return sv;
}

[[nodiscard]] inline bool isSearchDelimiter( unsigned char ch ) noexcept {
	return std::isspace( ch ) || ch == '_' || ch == '-' || ch == '/' || ch == '.' || ch == ',' || ch == ':';
}

[[nodiscard]] inline std::vector<std::string> tokenizeSearchTerms( std::string_view text ) {
	std::vector<std::string> tokens;
	std::string cur;
	for ( const unsigned char ch : text ) {
		if ( isSearchDelimiter( ch ) ) {
			if ( !cur.empty() ) {
				tokens.push_back( std::move( cur ) );
				cur.clear();
			}
		} else {
			cur.push_back( static_cast<char>( std::tolower( ch ) ) );
		}
	}
	if ( !cur.empty() ) {
		tokens.push_back( std::move( cur ) );
	}
	return tokens;
}

[[nodiscard]] inline bool isWordBoundaryAt( std::string_view text, size_t pos ) noexcept {
	if ( pos == 0u || pos >= text.size() ) {
		return true;
	}
	return isSearchDelimiter( static_cast<unsigned char>( text[pos - 1u] ) );
}

[[nodiscard]] inline bool isWordBoundaryAtOriginal( std::string_view original, size_t pos ) noexcept {
	if ( pos == 0u || pos >= original.size() ) {
		return true;
	}
	const unsigned char prev = static_cast<unsigned char>( original[pos - 1u] );
	const unsigned char curr = static_cast<unsigned char>( original[pos] );
	if ( isSearchDelimiter( prev ) ) {
		return true;
	}
	return std::isupper( curr ) && std::islower( prev );
}

[[nodiscard]] inline size_t findWithWordBoundaryPreference( std::string_view original,
															std::string_view haystackLower,
															std::string_view needleLower,
															bool& outOnBoundary ) noexcept {
	outOnBoundary = false;
	if ( needleLower.empty() ) {
		return std::string_view::npos;
	}
	size_t firstPos = std::string_view::npos;
	size_t searchFrom = 0u;
	while ( searchFrom <= haystackLower.size() ) {
		const size_t found = haystackLower.find( needleLower, searchFrom );
		if ( found == std::string_view::npos ) {
			break;
		}
		if ( firstPos == std::string_view::npos ) {
			firstPos = found;
		}
		if ( isWordBoundaryAtOriginal( original, found ) ) {
			outOnBoundary = true;
			return found;
		}
		searchFrom = found + 1u;
	}
	return firstPos;
}

// Optimal tight-span ordered fuzzy subsequence scorer (returns 0.0f if `needle` is not
// a compact subsequence of `haystack`). Tries starting at each occurrence of `needle[0]`.
[[nodiscard]] inline float fuzzySubsequenceScore( std::string_view needle, std::string_view haystack ) noexcept {
	if ( needle.size() < 3u || needle.size() > haystack.size() ) {
		return 0.0f;
	}
	float bestScore = 0.0f;
	for ( size_t start = 0u; start + needle.size() <= haystack.size(); ++start ) {
		if ( haystack[start] != needle[0u] ) {
			continue;
		}
		size_t ni = 0u;
		size_t firstMatch = std::string_view::npos;
		size_t lastMatch = 0u;
		size_t prevMatch = std::string_view::npos;
		size_t consecutiveRuns = 0u;
		size_t boundaryHits = 0u;

		for ( size_t hi = start; hi < haystack.size() && ni < needle.size(); ++hi ) {
			if ( haystack[hi] == needle[ni] ) {
				if ( firstMatch == std::string_view::npos ) {
					firstMatch = hi;
				}
				if ( prevMatch != std::string_view::npos && hi == prevMatch + 1u ) {
					++consecutiveRuns;
				}
				if ( isWordBoundaryAt( haystack, hi ) ) {
					++boundaryHits;
				}
				prevMatch = hi;
				lastMatch = hi;
				++ni;
			}
		}
		if ( ni == needle.size() && firstMatch != std::string_view::npos ) {
			const float span = static_cast<float>( ( lastMatch - firstMatch ) + 1u );
			const float compactness = static_cast<float>( needle.size() ) / std::max( 1.0f, span );
			if ( compactness >= 0.35f ) {
				const float runRatio =
					( needle.size() > 1u )
						? ( static_cast<float>( consecutiveRuns ) / static_cast<float>( needle.size() - 1u ) )
						: 0.0f;
				const float boundaryBonus = std::min( 6.0f, static_cast<float>( boundaryHits ) * 2.0f );
				const float candidate = 10.0f + compactness * 18.0f + runRatio * 10.0f + boundaryBonus;
				if ( candidate > bestScore ) {
					bestScore = candidate;
				}
			}
		}
	}
	return bestScore;
}

[[nodiscard]] inline std::string_view extractShortPresetName( std::string_view presetId ) noexcept {
	const size_t slash = presetId.find_last_of( '/' );
	return ( slash == std::string_view::npos ) ? presetId : presetId.substr( slash + 1u );
}

[[nodiscard]] inline std::string stripPresetPathPrefixes( std::string_view query ) {
	std::string_view trimmed = trimAscii( query );
	while ( !trimmed.empty() && trimmed.back() == '/' ) {
		trimmed.remove_suffix( 1u );
	}
	constexpr std::string_view kOrraPrefix = "OrraMetal/Engine/Presets/";
	constexpr std::string_view kEngPrefix = "Engine/Presets/";
	if ( trimmed.starts_with( kOrraPrefix ) ) {
		trimmed.remove_prefix( kOrraPrefix.size() );
	} else if ( trimmed.starts_with( kEngPrefix ) ) {
		trimmed.remove_prefix( kEngPrefix.size() );
	}
	return std::string( trimmed );
}

// Deterministic 64-bit FNV-1a + Murmur3 finalizer for recipe hashing.
inline constexpr uint64_t kFnvOffsetBasis64 = 14695981039346656037ull;
inline constexpr uint64_t kFnvPrime64 = 1099511628211ull;

inline void hash64MixBytes( uint64_t& h, std::string_view bytes ) noexcept {
	for ( const unsigned char ch : bytes ) {
		h ^= static_cast<uint64_t>( ch );
		h *= kFnvPrime64;
	}
}

inline void hash64MixU64( uint64_t& h, uint64_t v ) noexcept {
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		h ^= ( v >> ( i * 8u ) ) & 0xFFull;
		h *= kFnvPrime64;
	}
}

inline void hash64MixString( uint64_t& h, std::string_view str ) noexcept {
	hash64MixU64( h, static_cast<uint64_t>( str.size() ) );
	hash64MixBytes( h, str );
	h ^= 0xFFull;
	h *= kFnvPrime64;
}

inline void hash64MixFloat( uint64_t& h, float v ) noexcept {
	const float normalized = ( v == 0.0f ) ? 0.0f : v;
	hash64MixU64( h, static_cast<uint64_t>( std::bit_cast<uint32_t>( normalized ) ) );
}

[[nodiscard]] inline uint64_t hash64Finalize( uint64_t h ) noexcept {
	h ^= h >> 33u;
	h *= 0xff51afd7ed558ccdull;
	h ^= h >> 33u;
	h *= 0xc4ceb9fe1a85ec53ull;
	h ^= h >> 33u;
	return h;
}

// Canonical RFC 8259 JSON serialization with deterministic sorted object keys.
inline void appendJsonEscaped( std::string& out, std::string_view str ) {
	out.push_back( '"' );
	for ( const unsigned char ch : str ) {
		switch ( ch ) {
			case '"':
				out.append( "\\\"" );
				break;
			case '\\':
				out.append( "\\\\" );
				break;
			case '\b':
				out.append( "\\b" );
				break;
			case '\f':
				out.append( "\\f" );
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
				if ( ch < 0x20u ) {
					static constexpr char kHex[] = "0123456789abcdef";
					out.append( "\\u00" );
					out.push_back( kHex[( ch >> 4u ) & 0x0Fu] );
					out.push_back( kHex[ch & 0x0Fu] );
				} else {
					out.push_back( static_cast<char>( ch ) );
				}
				break;
		}
	}
	out.push_back( '"' );
}

inline bool appendJsonInt64( std::string& out, int64_t v ) {
	std::array<char, 32> buf{};
	auto [ptr, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), v );
	if ( ec != std::errc{} ) {
		return false;
	}
	out.append( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
	return true;
}

inline bool appendJsonUint64( std::string& out, uint64_t v ) {
	std::array<char, 32> buf{};
	auto [ptr, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), v );
	if ( ec != std::errc{} ) {
		return false;
	}
	out.append( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
	return true;
}

inline bool appendJsonDouble( std::string& out, double d ) {
	if ( !std::isfinite( d ) ) {
		return false;
	}
	if ( d == 0.0 ) {
		d = 0.0; // Normalize -0.0 -> 0.0
	}
	std::array<char, 64> buf{};
	auto [ptr, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), d, std::chars_format::general );
	if ( ec != std::errc{} ) {
		return false;
	}
	const std::string_view tok( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
	out.append( tok );
	if ( tok.find_first_of( ".eE" ) == std::string_view::npos ) {
		out.append( ".0" );
	}
	return true;
}

[[nodiscard]] inline engine::core::ConfigResult<engine::fx::Unit>
appendCanonicalConfigValue( std::string& out, const engine::core::ConfigValue& val, uint32_t depth ) {
	using namespace engine::core;
	if ( depth > kMaxConfigJsonDepth ) {
		return configErr<engine::fx::Unit>( ConfigError{
			ConfigErrorCode::ParseError,
			{},
			{},
			val.line(),
			val.column(),
			"canonical JSON serialization exceeds maximum nesting depth",
		} );
	}
	switch ( val.kind() ) {
		case ConfigValueKind::Null:
			out.append( "null" );
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		case ConfigValueKind::Bool:
			out.append( val.asBool() ? "true" : "false" );
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		case ConfigValueKind::Int:
			if ( !appendJsonInt64( out, val.asInt() ) ) {
				return configErr<engine::fx::Unit>( ConfigError{
					ConfigErrorCode::ParseError, {}, {}, val.line(), val.column(),
					"failed to serialize integer value",
				} );
			}
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		case ConfigValueKind::Double:
			if ( !appendJsonDouble( out, val.asNumber() ) ) {
				return configErr<engine::fx::Unit>( ConfigError{
					ConfigErrorCode::ParseError, {}, {}, val.line(), val.column(),
					"cannot serialize non-finite floating-point value to RFC 8259 JSON",
				} );
			}
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		case ConfigValueKind::String:
			appendJsonEscaped( out, val.asString() );
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		case ConfigValueKind::Array: {
			const ConfigArray& arr = val.asArray();
			out.push_back( '[' );
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				if ( i > 0u ) {
					out.push_back( ',' );
				}
				if ( auto st = appendCanonicalConfigValue( out, arr[i], depth + 1u ); !st ) {
					return st;
				}
			}
			out.push_back( ']' );
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		case ConfigValueKind::Object: {
			const ConfigObject& obj = val.asObject();
			std::vector<size_t> order( obj.size() );
			for ( size_t i = 0u; i < obj.size(); ++i ) {
				order[i] = i;
			}
			std::sort( order.begin(), order.end(), [&]( size_t a, size_t b ) {
				return obj.memberAt( a ).key < obj.memberAt( b ).key;
			} );
			out.push_back( '{' );
			for ( size_t i = 0u; i < order.size(); ++i ) {
				if ( i > 0u ) {
					out.push_back( ',' );
				}
				const ConfigMember& m = obj.memberAt( order[i] );
				appendJsonEscaped( out, m.key );
				out.push_back( ':' );
				if ( auto st = appendCanonicalConfigValue( out, m.value, depth + 1u ); !st ) {
					return st;
				}
			}
			out.push_back( '}' );
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
	}
	return configOk<engine::fx::Unit>( engine::fx::Unit{} );
}

[[nodiscard]] inline engine::core::ConfigResult<std::string>
serializeConfigValueCanonical( const engine::core::ConfigValue& val ) {
	std::string out;
	out.reserve( 64u );
	if ( auto st = appendCanonicalConfigValue( out, val, 0u ); !st ) {
		return engine::core::configErr<std::string>( std::move( st ).error() );
	}
	return engine::core::configOk<std::string>( std::move( out ) );
}

[[nodiscard]] inline engine::core::ConfigResult<std::string>
serializeConfigObjectCanonical( const engine::core::ConfigObject& obj ) {
	std::vector<size_t> order( obj.size() );
	for ( size_t i = 0u; i < obj.size(); ++i ) {
		order[i] = i;
	}
	std::sort( order.begin(), order.end(), [&]( size_t a, size_t b ) {
		return obj.memberAt( a ).key < obj.memberAt( b ).key;
	} );
	std::string out;
	out.reserve( 128u );
	out.push_back( '{' );
	for ( size_t i = 0u; i < order.size(); ++i ) {
		if ( i > 0u ) {
			out.push_back( ',' );
		}
		const engine::core::ConfigMember& m = obj.memberAt( order[i] );
		appendJsonEscaped( out, m.key );
		out.push_back( ':' );
		if ( auto st = appendCanonicalConfigValue( out, m.value, 1u ); !st ) {
			return engine::core::configErr<std::string>( std::move( st ).error() );
		}
	}
	out.push_back( '}' );
	return engine::core::configOk<std::string>( std::move( out ) );
}

[[nodiscard]] inline bool configValuesEqual( const engine::core::ConfigValue& a,
											 const engine::core::ConfigValue& b, uint32_t depth = 0u ) noexcept {
	using namespace engine::core;
	if ( depth > kMaxConfigJsonDepth ) {
		return false;
	}
	if ( a.isNumber() && b.isNumber() ) {
		if ( a.isInt() && b.isInt() ) {
			return a.asInt() == b.asInt();
		}
		return a.asNumber() == b.asNumber();
	}
	if ( a.kind() != b.kind() ) {
		return false;
	}
	switch ( a.kind() ) {
		case ConfigValueKind::Null:
			return true;
		case ConfigValueKind::Bool:
			return a.asBool() == b.asBool();
		case ConfigValueKind::Int:
			return a.asInt() == b.asInt();
		case ConfigValueKind::Double:
			return a.asNumber() == b.asNumber();
		case ConfigValueKind::String:
			return a.asString() == b.asString();
		case ConfigValueKind::Array: {
			const ConfigArray& aa = a.asArray();
			const ConfigArray& ba = b.asArray();
			if ( aa.size() != ba.size() ) {
				return false;
			}
			for ( size_t i = 0u; i < aa.size(); ++i ) {
				if ( !configValuesEqual( aa[i], ba[i], depth + 1u ) ) {
					return false;
				}
			}
			return true;
		}
		case ConfigValueKind::Object: {
			const ConfigObject& ao = a.asObject();
			const ConfigObject& bo = b.asObject();
			if ( ao.size() != bo.size() ) {
				return false;
			}
			for ( size_t i = 0u; i < ao.size(); ++i ) {
				const ConfigMember& am = ao.memberAt( i );
				const ConfigValue* bv = bo.find( am.key );
				if ( bv == nullptr || !configValuesEqual( am.value, *bv, depth + 1u ) ) {
					return false;
				}
			}
			return true;
		}
	}
	return false;
}

struct FlattenedLeaf {
	std::string keyPath{};
	const engine::core::ConfigValue* value = nullptr;
};

inline void flattenConfigObjectLeaves( const engine::core::ConfigObject& obj, std::string_view prefix,
									   std::vector<FlattenedLeaf>& out, uint32_t depth = 0u ) {
	if ( depth > engine::core::kMaxConfigJsonDepth ) {
		return;
	}
	std::vector<size_t> order( obj.size() );
	for ( size_t i = 0u; i < obj.size(); ++i ) {
		order[i] = i;
	}
	std::sort( order.begin(), order.end(), [&]( size_t a, size_t b ) {
		return obj.memberAt( a ).key < obj.memberAt( b ).key;
	} );
	for ( const size_t idx : order ) {
		const engine::core::ConfigMember& m = obj.memberAt( idx );
		const std::string childPath = engine::core::detail::joinConfigKeyPath( prefix, m.key );
		if ( m.value.isObject() && !m.value.asObject().empty() ) {
			flattenConfigObjectLeaves( m.value.asObject(), childPath, out, depth + 1u );
		} else {
			out.push_back( FlattenedLeaf{ childPath, &m.value } );
		}
	}
}

// Parses byte-unit quantities (GiB/GB/MiB/MB/KiB/KB/B) from a text span into MiB.
// Returns std::nullopt when no byte-unit quantity is found.
[[nodiscard]] inline std::optional<float> parseByteQuantitiesInSpanMiB( std::string_view span ) {
	// If the clause has a leading summary followed by " for ", only parse before " for "
	// so parenthetical/enumerated sub-items are not double-counted.
	const std::string lower = toLowerAscii( span );
	std::string_view effective = span;
	if ( const size_t forPos = lower.find( " for " ); forPos != std::string::npos ) {
		const std::string_view beforeFor = span.substr( 0u, forPos );
		// Only restrict if there is at least one digit before " for ".
		bool hasDigit = false;
		for ( const char ch : beforeFor ) {
			if ( ch >= '0' && ch <= '9' ) {
				hasDigit = true;
				break;
			}
		}
		if ( hasDigit ) {
			effective = beforeFor;
		}
	}

	double totalMiB = 0.0;
	bool foundAny = false;
	size_t i = 0u;
	while ( i < effective.size() ) {
		const unsigned char ch = static_cast<unsigned char>( effective[i] );
		const bool startsNum = ( ch >= '0' && ch <= '9' );
		if ( !startsNum ) {
			++i;
			continue;
		}
		if ( i > 0u ) {
			const unsigned char prev = static_cast<unsigned char>( effective[i - 1u] );
			if ( std::isalnum( prev ) || prev == '_' ) {
				while ( i < effective.size() &&
						std::isalnum( static_cast<unsigned char>( effective[i] ) ) ) {
					++i;
				}
				continue;
			}
		}

		const size_t numStart = i;
		bool sawDot = false;
		while ( i < effective.size() ) {
			const unsigned char c = static_cast<unsigned char>( effective[i] );
			if ( c >= '0' && c <= '9' ) {
				++i;
			} else if ( c == '.' && !sawDot && i + 1u < effective.size() &&
						effective[i + 1u] >= '0' && effective[i + 1u] <= '9' ) {
				sawDot = true;
				++i;
			} else {
				break;
			}
		}
		const std::string_view numTok = effective.substr( numStart, i - numStart );

		size_t j = i;
		while ( j < effective.size() && ( effective[j] == ' ' || effective[j] == '\t' ) ) {
			++j;
		}
		const size_t unitStart = j;
		while ( j < effective.size() && std::isalpha( static_cast<unsigned char>( effective[j] ) ) ) {
			++j;
		}
		const std::string_view unitTok = effective.substr( unitStart, j - unitStart );
		if ( unitTok.empty() ) {
			continue;
		}

		double scaleMiB = -1.0;
		const std::string unitLower = toLowerAscii( unitTok );
		if ( unitLower == "gib" || unitLower == "gb" ) {
			scaleMiB = 1024.0;
		} else if ( unitLower == "mib" || unitLower == "mb" ) {
			scaleMiB = 1.0;
		} else if ( unitLower == "kib" || unitLower == "kb" ) {
			scaleMiB = 1.0 / 1024.0;
		} else if ( unitTok == "B" ) {
			scaleMiB = 1.0 / ( 1024.0 * 1024.0 );
		}

		if ( scaleMiB > 0.0 ) {
			double parsedVal = 0.0;
			if ( engine::core::detail::parseStrictDouble( numTok, parsedVal ) && std::isfinite( parsedVal ) &&
				 parsedVal >= 0.0 ) {
				totalMiB += parsedVal * scaleMiB;
				foundAny = true;
			}
			i = j;
		}
	}

	if ( !foundAny ) {
		return std::nullopt;
	}
	return static_cast<float>( totalMiB );
}

[[nodiscard]] inline std::optional<float> parseMemoryTextToMiB( std::string_view text ) {
	if ( text.empty() ) {
		return std::nullopt;
	}
	const size_t openParen = text.find( '(' );
	if ( openParen != std::string_view::npos ) {
		// Prefer explicit figure outside parenthetical breakdown to avoid double counting.
		if ( auto outside = parseByteQuantitiesInSpanMiB( text.substr( 0u, openParen ) ); outside.has_value() ) {
			return outside;
		}
		const size_t closeParen = text.find( ')', openParen + 1u );
		const std::string_view inside =
			( closeParen != std::string_view::npos )
				? text.substr( openParen + 1u, closeParen - openParen - 1u )
				: text.substr( openParen + 1u );
		if ( auto inner = parseByteQuantitiesInSpanMiB( inside ); inner.has_value() ) {
			return inner;
		}
	}
	return parseByteQuantitiesInSpanMiB( text );
}

[[nodiscard]] inline std::optional<float> parseMemoryTierHeuristicMiB( std::string_view text ) {
	if ( text.empty() ) {
		return std::nullopt;
	}
	const std::string lower = toLowerAscii( trimAscii( text ) );
	if ( lower.starts_with( "negligible" ) || lower.starts_with( "neutral" ) ||
		 lower.starts_with( "huge savings" ) ) {
		return 1.0f;
	}
	if ( lower.starts_with( "very low" ) || lower.starts_with( "very-low" ) || lower.starts_with( "lean" ) ) {
		return 4.0f;
	}
	if ( lower.starts_with( "low-medium" ) ) {
		return 16.0f;
	}
	if ( lower.starts_with( "low" ) ) {
		return 8.0f;
	}
	if ( lower.starts_with( "medium-high" ) ) {
		return 64.0f;
	}
	if ( lower.starts_with( "medium" ) || lower.starts_with( "moderate" ) || lower.starts_with( "balanced" ) ) {
		return 32.0f;
	}
	if ( lower.starts_with( "very high" ) || lower.starts_with( "very-high" ) ) {
		return 512.0f;
	}
	if ( lower.starts_with( "high" ) || lower.starts_with( "expansive" ) || lower.starts_with( "full" ) ) {
		return 128.0f;
	}
	if ( lower.starts_with( "profile-dependent" ) ) {
		return 16.0f;
	}
	return std::nullopt;
}

[[nodiscard]] inline float estimatePresetVramMiB( const engine::core::PresetManifest& manifest,
												  std::string& outSource ) {
	if ( auto fromNote = parseMemoryTextToMiB( manifest.memoryBudgetNote ); fromNote.has_value() ) {
		outSource = "memory_budget_note";
		return *fromNote;
	}
	if ( auto fromImpact = parseMemoryTextToMiB( manifest.memoryImpact ); fromImpact.has_value() ) {
		outSource = "memory_impact";
		return *fromImpact;
	}
	if ( auto fromImpactTier = parseMemoryTierHeuristicMiB( manifest.memoryImpact );
		 fromImpactTier.has_value() ) {
		outSource = "memory_impact_tier";
		return *fromImpactTier;
	}
	if ( auto fromNoteTier = parseMemoryTierHeuristicMiB( manifest.memoryBudgetNote );
		 fromNoteTier.has_value() ) {
		outSource = "memory_budget_tier";
		return *fromNoteTier;
	}
	outSource = "module_count_fallback";
	return static_cast<float>( std::max<size_t>( 1u, manifest.overriddenModules.size() ) ) * 2.0f;
}

inline void accumulatePatchVramMiB( const engine::core::ConfigObject& obj, double& accumMiB,
									uint32_t depth = 0u ) {
	if ( depth > engine::core::kMaxConfigJsonDepth ) {
		return;
	}
	for ( size_t i = 0u; i < obj.size(); ++i ) {
		const engine::core::ConfigMember& m = obj.memberAt( i );
		if ( m.value.isObject() ) {
			accumulatePatchVramMiB( m.value.asObject(), accumMiB, depth + 1u );
			continue;
		}
		if ( !m.value.isNumber() ) {
			continue;
		}
		const double val = m.value.asNumber();
		if ( !std::isfinite( val ) || val <= 0.0 ) {
			continue;
		}
		const std::string keyLower = toLowerAscii( m.key );
		if ( keyLower.find( "reference_baseline" ) != std::string::npos ||
			 keyLower.find( "ceiling" ) != std::string::npos ) {
			continue;
		}
		if ( keyLower.ends_with( "_mib" ) ) {
			accumMiB += val;
		} else if ( keyLower.ends_with( "_gib" ) ) {
			accumMiB += val * 1024.0;
		} else if ( keyLower.ends_with( "_kib" ) ) {
			accumMiB += val / 1024.0;
		} else if ( keyLower.ends_with( "_bytes" ) &&
					( keyLower.find( "vram" ) != std::string::npos ||
					  keyLower.find( "budget" ) != std::string::npos ||
					  keyLower.find( "heap" ) != std::string::npos ||
					  keyLower.find( "pool" ) != std::string::npos ) ) {
			accumMiB += val / ( 1024.0 * 1024.0 );
		}
	}
}

[[nodiscard]] inline float estimateConfigPatchVramMiB( const engine::core::ConfigObject& patchObj ) {
	double accum = 0.0;
	accumulatePatchVramMiB( patchObj, accum, 0u );
	return static_cast<float>( accum );
}

[[nodiscard]] inline StudioResult<std::string> normalizeModulePath( std::string_view rawModulePath ) {
	if ( rawModulePath.empty() ) {
		return studioErr<std::string>( StudioError{
			StudioErrorCode::InvalidArgument,
			"SceneRecipeDslAndPresetExplorer",
			"config module path must not be empty",
		} );
	}
	std::string_view cleaned = rawModulePath;
	if ( cleaned.starts_with( "OrraMetal/Engine/Config/" ) ) {
		cleaned.remove_prefix( 24u );
	} else if ( cleaned.starts_with( "Engine/Config/" ) ) {
		cleaned.remove_prefix( 14u );
	} else if ( cleaned.starts_with( "Engine/" ) ) {
		cleaned.remove_prefix( 7u );
	}
	auto relRes = engine::core::detail::normalizeMirroredRelativeConfigPath( cleaned );
	if ( !relRes ) {
		return studioConfigErr<std::string>( "SceneRecipeDslAndPresetExplorer", std::move( relRes ).error() );
	}
	return studioOk<std::string>( relRes.value().generic_string() );
}

struct LoadedModuleOverlay {
	std::string moduleRelPath{};
	engine::core::ConfigObject patch{};
};

[[nodiscard]] inline StudioResult<std::vector<LoadedModuleOverlay>>
loadPresetModuleOverlays( const engine::core::PresetManifest& manifest ) {
	std::vector<LoadedModuleOverlay> out;
	if ( manifest.isCatalogPreset ) {
		if ( manifest.catalogOverrides != nullptr ) {
			out.reserve( manifest.catalogOverrides->size() );
			for ( const auto& entry : *manifest.catalogOverrides ) {
				out.push_back( LoadedModuleOverlay{ entry.moduleRelPath, entry.patch.clone() } );
			}
		}
		std::sort( out.begin(), out.end(), []( const LoadedModuleOverlay& a, const LoadedModuleOverlay& b ) {
			return a.moduleRelPath < b.moduleRelPath;
		} );
		return studioOk<std::vector<LoadedModuleOverlay>>( std::move( out ) );
	}

	if ( manifest.directory.empty() ) {
		return studioErr<std::vector<LoadedModuleOverlay>>( StudioError{
			StudioErrorCode::PresetFailure,
			"PresetExplorer",
			"directory preset '" + manifest.id + "' has no directory path",
		} );
	}
	std::error_code ec;
	if ( !std::filesystem::exists( manifest.directory, ec ) ||
		 !std::filesystem::is_directory( manifest.directory, ec ) ) {
		return studioErr<std::vector<LoadedModuleOverlay>>( StudioError{
			StudioErrorCode::PresetFailure,
			"PresetExplorer",
			"preset directory does not exist for '" + manifest.id + "': " + manifest.directory.string(),
		} );
	}

	std::vector<std::pair<std::string, std::filesystem::path>> files;
	std::error_code recEc;
	for ( std::filesystem::recursive_directory_iterator it( manifest.directory, recEc );
		  !recEc && it != std::filesystem::recursive_directory_iterator(); it.increment( recEc ) ) {
		const auto& entry = *it;
		const std::string fname = entry.path().filename().generic_string();
		if ( fname.empty() || fname[0] == '.' ) {
			if ( entry.is_directory( ec ) ) {
				it.disable_recursion_pending();
			}
			continue;
		}
		if ( !entry.is_regular_file( ec ) || ec ) {
			continue;
		}
		if ( !engine::core::detail::hasSuffix( fname, "_config.json" ) ) {
			continue;
		}
		const std::filesystem::path rel = std::filesystem::relative( entry.path(), manifest.directory, ec );
		if ( ec ) {
			continue;
		}
		const std::string modRel =
			engine::core::detail::normalizeOverlayRelativeModulePath( rel ).generic_string();
		files.emplace_back( modRel, entry.path() );
	}
	if ( recEc ) {
		return studioErr<std::vector<LoadedModuleOverlay>>( StudioError{
			StudioErrorCode::PresetFailure,
			"PresetExplorer",
			"failed scanning overlay directory for preset '" + manifest.id + "': " + recEc.message(),
		} );
	}

	std::sort( files.begin(), files.end(),
			   []( const auto& a, const auto& b ) { return a.first < b.first; } );

	out.reserve( files.size() );
	for ( const auto& [modRel, filePath] : files ) {
		auto doc = engine::core::parseConfigFile( filePath );
		if ( !doc ) {
			return studioConfigErr<std::vector<LoadedModuleOverlay>>( "PresetExplorer",
																	  std::move( doc ).error() );
		}
		if ( !doc.value().isObject() ) {
			return studioErr<std::vector<LoadedModuleOverlay>>( StudioError{
				StudioErrorCode::PresetFailure,
				"PresetExplorer",
				"overlay file root must be a JSON object: " + filePath.string(),
			} );
		}
		engine::core::ConfigValue val = std::move( doc ).value();
		out.push_back( LoadedModuleOverlay{ modRel, std::move( val.asObjectMutable() ) } );
	}
	return studioOk<std::vector<LoadedModuleOverlay>>( std::move( out ) );
}

[[nodiscard]] inline uint32_t inferStackLayerFromCategory( std::string_view category ) {
	const std::string lower = toLowerAscii( category );
	if ( lower.find( "perf" ) != std::string::npos || lower.find( "hard" ) != std::string::npos ) {
		return 1u;
	}
	if ( lower.find( "genre" ) != std::string::npos ) {
		return 2u;
	}
	if ( lower.find( "look" ) != std::string::npos ) {
		return 3u;
	}
	if ( lower.find( "author" ) != std::string::npos ) {
		return 4u;
	}
	return 5u;
}

} // namespace detail

// ============================================================================
// 4. Preset Diff, Stack Simulation & Live Delta Capture Data Types
// ============================================================================
enum class LeafDiffKind : uint8_t {
	Added = 0u,
	Removed = 1u,
	Changed = 2u,
};

[[nodiscard]] constexpr std::string_view leafDiffKindName( LeafDiffKind kind ) noexcept {
	switch ( kind ) {
		case LeafDiffKind::Added:
			return "Added";
		case LeafDiffKind::Removed:
			return "Removed";
		case LeafDiffKind::Changed:
			return "Changed";
	}
	return "Unknown";
}

struct PresetLeafDiff {
	std::string moduleRelPath{};
	std::string keyPath{};
	LeafDiffKind kind = LeafDiffKind::Changed;
	std::string valueA{};
	std::string valueB{};
};

struct ModulePresetDiff {
	std::string moduleRelPath{};
	std::vector<PresetLeafDiff> added{};
	std::vector<PresetLeafDiff> removed{};
	std::vector<PresetLeafDiff> changed{};
	size_t unchangedCount = 0u;
};

struct PresetDiffReport {
	std::string presetIdA{};
	std::string presetIdB{};
	std::vector<ModulePresetDiff> modules{};
	std::vector<PresetLeafDiff> added{};
	std::vector<PresetLeafDiff> removed{};
	std::vector<PresetLeafDiff> changed{};
	size_t unchangedLeafCount = 0u;

	[[nodiscard]] size_t totalDifferences() const noexcept {
		return added.size() + removed.size() + changed.size();
	}

	[[nodiscard]] const ModulePresetDiff* findModule( std::string_view moduleRelPath ) const noexcept {
		for ( const auto& m : modules ) {
			if ( m.moduleRelPath == moduleRelPath ) {
				return &m;
			}
		}
		return nullptr;
	}
};

struct ShadowedKeyConflict {
	std::string moduleRelPath{};
	std::string keyPath{};
	std::string shadowedPresetId{};
	std::string shadowedValueJson{};
	std::string winningPresetId{};
	std::string winningValueJson{};
	bool valueChanged = true;
};

struct StackResolvedLeaf {
	std::string moduleRelPath{};
	std::string keyPath{};
	std::string finalValueJson{};
	std::string winningPresetId{};
	size_t winningLayerIndex = 0u;
	size_t overwriteCount = 0u;
};

struct PresetStackPreview {
	std::vector<std::string> resolvedPresetIds{};
	std::vector<std::string> touchedModules{};
	std::vector<StackResolvedLeaf> resolvedLeaves{};
	std::vector<ShadowedKeyConflict> shadowedConflicts{};
	std::vector<std::pair<std::string, std::string>> mergedModuleJson{};
	float totalEstimatedVramMiB = 0.0f;

	[[nodiscard]] const StackResolvedLeaf* findLeaf( std::string_view moduleRelPath,
													 std::string_view keyPath ) const noexcept {
		for ( const auto& leaf : resolvedLeaves ) {
			if ( leaf.moduleRelPath == moduleRelPath && leaf.keyPath == keyPath ) {
				return &leaf;
			}
		}
		return nullptr;
	}

	[[nodiscard]] size_t valueConflictCount() const noexcept {
		size_t count = 0u;
		for ( const auto& c : shadowedConflicts ) {
			if ( c.valueChanged ) {
				++count;
			}
		}
		return count;
	}
};

struct CapturedModuleOverlay {
	std::string moduleRelPath{};
	std::string sparseOverlayJson{};
	std::vector<std::string> modifiedLeafPaths{};
};

struct CapturedPresetManifest {
	uint32_t schemaVersion = 1u;
	std::string id{};
	std::string category{};
	std::string domain{};
	std::string title{};
	std::string summary{};
	uint32_t recommendedStackLayer = 5u;
	std::vector<std::string> tags{};
	std::string targetHardware = "All Apple Silicon GPUs";
	std::string memoryBudgetNote = "Captured sparse runtime delta overlay.";
	std::string frameBudgetNote = "Captured live configuration delta.";
	std::vector<std::string> overriddenModules{};
	std::vector<CapturedModuleOverlay> moduleOverlays{};
	std::string manifestJson{};
	size_t totalModifiedLeaves = 0u;

	[[nodiscard]] bool hasChanges() const noexcept {
		return totalModifiedLeaves > 0u && !moduleOverlays.empty();
	}

	[[nodiscard]] const CapturedModuleOverlay*
	findModuleOverlay( std::string_view moduleRelPath ) const noexcept {
		for ( const auto& ov : moduleOverlays ) {
			if ( ov.moduleRelPath == moduleRelPath ) {
				return &ov;
			}
		}
		return nullptr;
	}

	[[nodiscard]] std::string toManifestJson() const {
		std::string out;
		out.reserve( 512u );
		out.append( "{\n" );
		out.append( "  \"schema_version\": " );
		(void)detail::appendJsonUint64( out, schemaVersion );
		out.append( ",\n  \"id\": " );
		detail::appendJsonEscaped( out, id );
		out.append( ",\n  \"category\": " );
		detail::appendJsonEscaped( out, category );
		out.append( ",\n  \"title\": " );
		detail::appendJsonEscaped( out, title );
		out.append( ",\n  \"summary\": " );
		detail::appendJsonEscaped( out, summary );
		out.append( ",\n  \"recommended_stack_layer\": " );
		(void)detail::appendJsonUint64( out, recommendedStackLayer );
		out.append( ",\n  \"tags\": [" );
		for ( size_t i = 0u; i < tags.size(); ++i ) {
			if ( i > 0u ) {
				out.append( ", " );
			}
			detail::appendJsonEscaped( out, tags[i] );
		}
		out.append( "],\n  \"target_hardware\": " );
		detail::appendJsonEscaped( out, targetHardware );
		out.append( ",\n  \"memory_budget_note\": " );
		detail::appendJsonEscaped( out, memoryBudgetNote );
		out.append( ",\n  \"frame_budget_note\": " );
		detail::appendJsonEscaped( out, frameBudgetNote );
		out.append( ",\n  \"overridden_modules\": [" );
		for ( size_t i = 0u; i < overriddenModules.size(); ++i ) {
			if ( i > 0u ) {
				out.append( ", " );
			}
			detail::appendJsonEscaped( out, overriddenModules[i] );
		}
		out.append( "]\n}\n" );
		return out;
	}

	// Produces a `.preset_catalog.json` document compatible with `PresetLibrary::parseCatalogFile`
	// and `Tools/orra-presets.py validate`.
	[[nodiscard]] StudioResult<std::string>
	toCatalogJson( std::string_view catalogId, std::string_view catalogDescription =
												   "Captured live delta preset catalog" ) const {
		if ( catalogId.empty() ) {
			return studioErr<std::string>( StudioError{
				StudioErrorCode::InvalidArgument,
				"PresetExplorer",
				"catalogId must not be empty",
			} );
		}
		if ( !hasChanges() ) {
			return studioErr<std::string>( StudioError{
				StudioErrorCode::InvalidArgument,
				"PresetExplorer",
				"cannot emit catalog JSON for a captured delta preset with zero modified leaves",
			} );
		}
		const std::string_view effDomain = domain.empty() ? std::string_view( category ) : std::string_view( domain );
		std::string out;
		out.reserve( 1024u );
		out.append( "{\n  \"schema_version\": 1,\n  \"catalog_id\": " );
		detail::appendJsonEscaped( out, catalogId );
		out.append( ",\n  \"category\": " );
		detail::appendJsonEscaped( out, category );
		out.append( ",\n  \"domain\": " );
		detail::appendJsonEscaped( out, effDomain );
		out.append( ",\n  \"description\": " );
		detail::appendJsonEscaped( out, catalogDescription.empty() ? std::string_view( "Captured delta catalog" )
																   : catalogDescription );
		out.append( ",\n  \"presets\": [\n    {\n      \"id\": " );
		detail::appendJsonEscaped( out, id );
		out.append( ",\n      \"title\": " );
		detail::appendJsonEscaped( out, title );
		out.append( ",\n      \"summary\": " );
		detail::appendJsonEscaped( out, summary );
		out.append( ",\n      \"category\": " );
		detail::appendJsonEscaped( out, category );
		out.append( ",\n      \"domain\": " );
		detail::appendJsonEscaped( out, effDomain );
		out.append( ",\n      \"recommended_stack_layer\": " );
		(void)detail::appendJsonUint64( out, recommendedStackLayer );
		if ( !tags.empty() ) {
			out.append( ",\n      \"tags\": [" );
			for ( size_t i = 0u; i < tags.size(); ++i ) {
				if ( i > 0u ) {
					out.append( ", " );
				}
				detail::appendJsonEscaped( out, tags[i] );
			}
			out.push_back( ']' );
		}
		out.append( ",\n      \"overrides\": {\n" );
		for ( size_t i = 0u; i < moduleOverlays.size(); ++i ) {
			if ( i > 0u ) {
				out.append( ",\n" );
			}
			out.append( "        " );
			detail::appendJsonEscaped( out, moduleOverlays[i].moduleRelPath );
			out.append( ": " );
			out.append( moduleOverlays[i].sparseOverlayJson );
		}
		out.append( "\n      }\n    }\n  ]\n}\n" );
		return studioOk<std::string>( std::move( out ) );
	}

	// Writes `preset_manifest.json` and sparse `<module>_config.json` overlays under `targetDir`.
	[[nodiscard]] StudioResult<engine::fx::Unit>
	writeToDirectory( const std::filesystem::path& targetDir ) const {
		if ( targetDir.empty() ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::InvalidArgument,
				"PresetExplorer",
				"targetDir must not be empty",
			} );
		}
		if ( !hasChanges() ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::InvalidArgument,
				"PresetExplorer",
				"cannot write captured delta preset with zero modified leaves",
			} );
		}
		std::error_code ec;
		std::filesystem::create_directories( targetDir, ec );
		if ( ec ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::PresetFailure,
				"PresetExplorer",
				"failed to create preset output directory '" + targetDir.string() + "': " + ec.message(),
			} );
		}

		auto writeFile = [&]( const std::filesystem::path& p,
							  std::string_view content ) -> StudioResult<engine::fx::Unit> {
			std::error_code dirEc;
			std::filesystem::create_directories( p.parent_path(), dirEc );
			if ( dirEc ) {
				return studioErr<engine::fx::Unit>( StudioError{
					StudioErrorCode::PresetFailure,
					"PresetExplorer",
					"failed to create parent directory for '" + p.string() + "': " + dirEc.message(),
				} );
			}
			std::ofstream ofs( p, std::ios::binary | std::ios::trunc );
			if ( !ofs.is_open() ) {
				return studioErr<engine::fx::Unit>( StudioError{
					StudioErrorCode::PresetFailure,
					"PresetExplorer",
					"failed to open file for writing: " + p.string(),
				} );
			}
			ofs.write( content.data(), static_cast<std::streamsize>( content.size() ) );
			if ( !ofs.good() ) {
				return studioErr<engine::fx::Unit>( StudioError{
					StudioErrorCode::PresetFailure,
					"PresetExplorer",
					"I/O failure while writing: " + p.string(),
				} );
			}
			return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
		};

		const std::string manifestText = manifestJson.empty() ? toManifestJson() : manifestJson;
		if ( auto st = writeFile( targetDir / "preset_manifest.json", manifestText ); !st ) {
			return st;
		}
		for ( const auto& ov : moduleOverlays ) {
			std::string body = ov.sparseOverlayJson;
			body.push_back( '\n' );
			if ( auto st = writeFile( targetDir / std::filesystem::path( ov.moduleRelPath ), body ); !st ) {
				return st;
			}
		}
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}
};

using ModuleJsonMap = std::map<std::string, std::string>;

// ============================================================================
// 5. Runtime PresetExplorer (Search, Budget Filter, Diff, Stack Preview &
//    Live Delta Capture Over All Shipped Directory + Catalog Presets)
// ============================================================================
struct PresetSearchQuery {
	std::string text{};
	std::string category{};
	std::string domain{};
	std::vector<std::string> requiredTags{};
	std::optional<float> maxEstimatedVramMiB{};
	std::string touchedModuleSubstring{};
	std::optional<uint32_t> stackLayer{};
	uint32_t limit = 0u; // 0 -> default to config.maxSearchResults
};

struct PresetSearchHit {
	std::string id{};
	std::string title{};
	std::string category{};
	std::string domain{};
	std::string summary{};
	uint32_t recommendedStackLayer = 0u;
	float estimatedVramMiB = 0.0f;
	float score = 0.0f;
	std::vector<std::string> tags{};
	std::vector<std::string> overriddenModules{};
	std::vector<std::string> matchedFields{};
};

struct IndexedPresetEntry {
	engine::core::PresetManifest manifest{};
	std::string idLower{};
	std::string shortNameLower{};
	std::string categoryLower{};
	std::string domainLower{};
	std::string titleLower{};
	std::string summaryLower{};
	std::vector<std::string> tagsLower{};
	std::vector<std::string> modulesLower{};
	float estimatedVramMiB = 0.0f;
	std::string vramEstimateSource{};
};

class PresetExplorer {
	SceneRecipeDslAndPresetExplorerConfig config_{};
	std::vector<IndexedPresetEntry> entries_{};
	std::unordered_map<std::string, size_t> exactIdIndex_{};
	std::unordered_map<std::string, std::vector<size_t>> lowerIdIndex_{};
	std::unordered_map<std::string, std::vector<size_t>> shortNameIndex_{};

	void clearIndex() noexcept {
		entries_.clear();
		exactIdIndex_.clear();
		lowerIdIndex_.clear();
		shortNameIndex_.clear();
	}

	static StudioResult<engine::core::ConfigObject>
	computeSparseObjectDelta( const engine::core::ConfigObject& baseObj,
							  const engine::core::ConfigObject& liveObj, std::string_view moduleRelPath,
							  std::string_view prefixPath, std::vector<std::string>& outModifiedLeaves,
							  uint32_t depth ) {
		using namespace engine::core;
		if ( depth > kMaxConfigJsonDepth ) {
			return studioErr<ConfigObject>( StudioError{
				StudioErrorCode::ConfigFailure,
				"PresetExplorer.captureDeltaPreset",
				"JSON nesting depth exceeded maximum allowed depth in module '" + std::string( moduleRelPath ) +
					"'",
			} );
		}

		ConfigObject delta{};
		std::vector<size_t> order( liveObj.size() );
		for ( size_t i = 0u; i < liveObj.size(); ++i ) {
			order[i] = i;
		}
		std::sort( order.begin(), order.end(), [&]( size_t a, size_t b ) {
			return liveObj.memberAt( a ).key < liveObj.memberAt( b ).key;
		} );

		for ( const size_t idx : order ) {
			const ConfigMember& lm = liveObj.memberAt( idx );
			const std::string childPath = engine::core::detail::joinConfigKeyPath( prefixPath, lm.key );
			const ConfigValue* baseVal = baseObj.find( lm.key );
			if ( baseVal == nullptr ) {
				return studioConfigErr<ConfigObject>(
					"PresetExplorer.captureDeltaPreset",
					ConfigError{
						ConfigErrorCode::UnknownKey,
						std::string( moduleRelPath ),
						childPath,
						lm.keyLine,
						lm.keyColumn,
						"live config key '" + childPath + "' does not exist in base Engine/Config schema",
					} );
			}

			if ( baseVal->isObject() && lm.value.isObject() ) {
				auto childRes = computeSparseObjectDelta( baseVal->asObject(), lm.value.asObject(),
														  moduleRelPath, childPath, outModifiedLeaves,
														  depth + 1u );
				if ( !childRes ) {
					return childRes;
				}
				if ( !childRes.value().empty() ) {
					ConfigObjectPtr childPtr( new ConfigObject( std::move( childRes ).value() ) );
					(void)delta.emplaceUnique(
						lm.key, lm.keyLine, lm.keyColumn,
						ConfigValue::makeObject( std::move( childPtr ), lm.value.line(), lm.value.column() ) );
				}
				continue;
			}

			if ( baseVal->isObject() != lm.value.isObject() ) {
				return studioConfigErr<ConfigObject>(
					"PresetExplorer.captureDeltaPreset",
					ConfigError{
						ConfigErrorCode::TypeMismatch,
						std::string( moduleRelPath ),
						childPath,
						lm.value.line(),
						lm.value.column(),
						"live config value kind (" + std::string( configValueKindName( lm.value.kind() ) ) +
							") does not match base schema kind (" +
							std::string( configValueKindName( baseVal->kind() ) ) + ")",
					} );
			}

			if ( !engine::core::detail::isOverlayKindCompatible( baseVal->kind(), lm.value.kind(), true ) ) {
				return studioConfigErr<ConfigObject>(
					"PresetExplorer.captureDeltaPreset",
					ConfigError{
						ConfigErrorCode::TypeMismatch,
						std::string( moduleRelPath ),
						childPath,
						lm.value.line(),
						lm.value.column(),
						"live config value kind (" + std::string( configValueKindName( lm.value.kind() ) ) +
							") is incompatible with base schema kind (" +
							std::string( configValueKindName( baseVal->kind() ) ) + ")",
					} );
			}

			if ( !detail::configValuesEqual( *baseVal, lm.value ) ) {
				(void)delta.emplaceUnique( lm.key, lm.keyLine, lm.keyColumn, lm.value.clone() );
				outModifiedLeaves.push_back( childPath );
			}
		}

		return studioOk<ConfigObject>( std::move( delta ) );
	}

public:
	PresetExplorer() = default;

	explicit PresetExplorer( SceneRecipeDslAndPresetExplorerConfig cfg ) : config_( cfg ) {}

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( engine::core::ConfigRegistry& registry ) {
		auto cfgRes = SceneRecipeDslAndPresetExplorerConfig::loadDefaultConfig( registry );
		if ( !cfgRes ) {
			return studioConfigErr<engine::fx::Unit>( "PresetExplorer", std::move( cfgRes ).error() );
		}
		configure( *cfgRes.value() );
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	void configure( SceneRecipeDslAndPresetExplorerConfig cfg ) noexcept {
		config_ = cfg;
		if ( !config_.enabled ) {
			clearIndex();
		}
	}

	[[nodiscard]] const SceneRecipeDslAndPresetExplorerConfig& config() const noexcept { return config_; }
	[[nodiscard]] bool isEnabled() const noexcept { return config_.enabled; }
	[[nodiscard]] size_t presetCount() const noexcept { return entries_.size(); }
	[[nodiscard]] bool empty() const noexcept { return entries_.empty(); }
	[[nodiscard]] const std::vector<IndexedPresetEntry>& entries() const noexcept { return entries_; }

	[[nodiscard]] StudioResult<size_t> indexFromManifests( std::vector<engine::core::PresetManifest> manifests ) {
		if ( !config_.enabled ) {
			clearIndex();
			return studioOk<size_t>( 0u );
		}
		clearIndex();
		entries_.reserve( manifests.size() );
		exactIdIndex_.reserve( manifests.size() );
		lowerIdIndex_.reserve( manifests.size() );
		shortNameIndex_.reserve( manifests.size() );

		for ( auto& m : manifests ) {
			IndexedPresetEntry entry{};
			entry.idLower = detail::toLowerAscii( m.id );
			entry.shortNameLower = detail::toLowerAscii( detail::extractShortPresetName( m.id ) );
			entry.categoryLower = detail::toLowerAscii( m.category );
			entry.domainLower = detail::toLowerAscii( m.domain.empty() ? m.category : m.domain );
			entry.titleLower = detail::toLowerAscii( m.title );
			entry.summaryLower = detail::toLowerAscii( m.summary );
			entry.tagsLower.reserve( m.tags.size() );
			for ( const auto& t : m.tags ) {
				entry.tagsLower.push_back( detail::toLowerAscii( t ) );
			}
			entry.modulesLower.reserve( m.overriddenModules.size() );
			for ( const auto& mod : m.overriddenModules ) {
				entry.modulesLower.push_back( detail::toLowerAscii( mod ) );
			}
			entry.estimatedVramMiB = detail::estimatePresetVramMiB( m, entry.vramEstimateSource );
			entry.manifest = std::move( m );

			const size_t idx = entries_.size();
			exactIdIndex_.emplace( entry.manifest.id, idx );
			lowerIdIndex_[entry.idLower].push_back( idx );
			shortNameIndex_[entry.shortNameLower].push_back( idx );
			entries_.push_back( std::move( entry ) );
		}
		return studioOk<size_t>( entries_.size() );
	}

	[[nodiscard]] StudioResult<size_t> indexFromLibrary( const engine::core::PresetLibrary& library ) {
		(void)library;
		if ( !config_.enabled ) {
			clearIndex();
			return studioOk<size_t>( 0u );
		}
		if ( engine::core::PresetLibrary::presetCount() == 0u ) {
			auto disc = engine::core::PresetLibrary::discover();
			if ( !disc ) {
				return studioConfigErr<size_t>( "PresetExplorer", std::move( disc ).error() );
			}
		}
		return indexFromManifests( engine::core::PresetLibrary::listPresets() );
	}

	[[nodiscard]] StudioResult<size_t> indexFromLibrary() {
		const engine::core::PresetLibrary lib{};
		return indexFromLibrary( lib );
	}

	[[nodiscard]] StudioResult<size_t> indexFromDirectory( const std::filesystem::path& presetsRoot ) {
		if ( !config_.enabled ) {
			clearIndex();
			return studioOk<size_t>( 0u );
		}
		auto disc = engine::core::PresetLibrary::discover( presetsRoot );
		if ( !disc ) {
			return studioConfigErr<size_t>( "PresetExplorer", std::move( disc ).error() );
		}
		return indexFromManifests( std::move( disc ).value() );
	}

	[[nodiscard]] StudioResult<const IndexedPresetEntry*>
	resolvePreset( std::string_view presetQuery ) const {
		if ( !config_.enabled ) {
			return studioErr<const IndexedPresetEntry*>( StudioError{
				StudioErrorCode::PresetFailure,
				"PresetExplorer",
				"PresetExplorer is disabled by configuration",
			} );
		}
		const std::string cleaned = detail::stripPresetPathPrefixes( presetQuery );
		if ( cleaned.empty() ) {
			return studioErr<const IndexedPresetEntry*>( StudioError{
				StudioErrorCode::InvalidArgument,
				"PresetExplorer",
				"preset identifier must not be empty",
			} );
		}

		// Tier 1: Exact canonical ID match.
		if ( auto it = exactIdIndex_.find( cleaned ); it != exactIdIndex_.end() ) {
			return studioOk<const IndexedPresetEntry*>( &entries_[it->second] );
		}

		const std::string lower = detail::toLowerAscii( cleaned );

		// Tier 2: Case-insensitive canonical ID match.
		if ( auto it = lowerIdIndex_.find( lower ); it != lowerIdIndex_.end() ) {
			if ( it->second.size() == 1u ) {
				return studioOk<const IndexedPresetEntry*>( &entries_[it->second.front()] );
			}
			std::string msg = "ambiguous preset identifier '" + cleaned + "'; matches:";
			for ( size_t k = 0u; k < std::min<size_t>( it->second.size(), 8u ); ++k ) {
				msg += " " + entries_[it->second[k]].manifest.id;
			}
			return studioErr<const IndexedPresetEntry*>( StudioError{
				StudioErrorCode::PresetFailure,
				"PresetExplorer",
				std::move( msg ),
			} );
		}

		// Tier 3: Unique trailing short-name match (e.g. "NoirRain_Anamorphic_5222").
		if ( auto it = shortNameIndex_.find( lower ); it != shortNameIndex_.end() ) {
			if ( it->second.size() == 1u ) {
				return studioOk<const IndexedPresetEntry*>( &entries_[it->second.front()] );
			}
			std::string msg = "ambiguous short preset identifier '" + cleaned + "'; matches:";
			for ( size_t k = 0u; k < std::min<size_t>( it->second.size(), 8u ); ++k ) {
				msg += " " + entries_[it->second[k]].manifest.id;
			}
			return studioErr<const IndexedPresetEntry*>( StudioError{
				StudioErrorCode::PresetFailure,
				"PresetExplorer",
				std::move( msg ),
			} );
		}

		return studioErr<const IndexedPresetEntry*>( StudioError{
			StudioErrorCode::PresetFailure,
			"PresetExplorer",
			"unknown preset id '" + cleaned + "'",
		} );
	}

	[[nodiscard]] std::optional<IndexedPresetEntry> findPreset( std::string_view presetQuery ) const {
		auto res = resolvePreset( presetQuery );
		if ( !res ) {
			return std::nullopt;
		}
		return *res.value();
	}

	// Ranked fuzzy/token search over preset ID, category, domain, title, tags,
	// description/summary, and touched config modules with optional filters.
	[[nodiscard]] std::vector<PresetSearchHit> search( const PresetSearchQuery& query ) const {
		if ( !config_.enabled || entries_.empty() ) {
			return {};
		}

		const uint32_t effectiveLimit =
			( query.limit == 0u ) ? config_.maxSearchResults : std::min( query.limit, config_.maxSearchResults );
		if ( effectiveLimit == 0u ) {
			return {};
		}

		const std::string catFilter = detail::toLowerAscii( detail::trimAscii( query.category ) );
		const std::string domFilter = detail::toLowerAscii( detail::trimAscii( query.domain ) );
		const std::string modFilter = detail::toLowerAscii( detail::trimAscii( query.touchedModuleSubstring ) );
		std::vector<std::string> reqTagsLower;
		reqTagsLower.reserve( query.requiredTags.size() );
		for ( const auto& t : query.requiredTags ) {
			const std::string_view trimmed = detail::trimAscii( t );
			if ( !trimmed.empty() ) {
				reqTagsLower.push_back( detail::toLowerAscii( trimmed ) );
			}
		}

		const std::string fullQueryLower = detail::toLowerAscii( detail::trimAscii( query.text ) );
		const std::vector<std::string> tokens = detail::tokenizeSearchTerms( query.text );

		struct ScoredCandidate {
			size_t entryIdx = 0u;
			float score = 0.0f;
			uint8_t fieldMask = 0u; // bit0=id, bit1=title, bit2=category, bit3=domain, bit4=tags, bit5=summary, bit6=modules
		};
		std::vector<ScoredCandidate> scored;
		scored.reserve( std::min<size_t>( entries_.size(), 256u ) );

		for ( size_t ei = 0u; ei < entries_.size(); ++ei ) {
			const IndexedPresetEntry& e = entries_[ei];

			// Hard filters
			if ( !catFilter.empty() && e.categoryLower != catFilter &&
				 e.categoryLower.find( catFilter ) == std::string::npos ) {
				continue;
			}
			if ( !domFilter.empty() && e.domainLower != domFilter &&
				 e.domainLower.find( domFilter ) == std::string::npos ) {
				continue;
			}
			if ( query.stackLayer.has_value() && e.manifest.recommendedStackLayer != *query.stackLayer ) {
				continue;
			}
			if ( query.maxEstimatedVramMiB.has_value() && e.estimatedVramMiB > *query.maxEstimatedVramMiB ) {
				continue;
			}
			if ( !reqTagsLower.empty() ) {
				bool allTagsPresent = true;
				for ( const auto& reqTag : reqTagsLower ) {
					bool foundTag = false;
					for ( const auto& et : e.tagsLower ) {
						if ( et == reqTag ) {
							foundTag = true;
							break;
						}
					}
					if ( !foundTag ) {
						allTagsPresent = false;
						break;
					}
				}
				if ( !allTagsPresent ) {
					continue;
				}
			}
			if ( !modFilter.empty() ) {
				bool modMatched = false;
				for ( const auto& mod : e.modulesLower ) {
					if ( mod.find( modFilter ) != std::string::npos ) {
						modMatched = true;
						break;
					}
				}
				if ( !modMatched ) {
					continue;
				}
			}

			if ( tokens.empty() ) {
				scored.push_back( ScoredCandidate{ ei, 1.0f, 0u } );
				continue;
			}

			float score = 0.0f;
			uint8_t fieldMask = 0u;

			// Exact & phrase boosts
			if ( e.idLower == fullQueryLower || e.shortNameLower == fullQueryLower ) {
				score += 1000.0f;
				fieldMask |= ( 1u << 0u );
			} else if ( e.shortNameLower.starts_with( fullQueryLower ) ||
						e.idLower.starts_with( fullQueryLower ) ) {
				score += 260.0f;
				fieldMask |= ( 1u << 0u );
			} else if ( fullQueryLower.size() >= 3u &&
						e.shortNameLower.find( fullQueryLower ) != std::string::npos ) {
				score += 150.0f;
				fieldMask |= ( 1u << 0u );
			}
			if ( fullQueryLower.size() >= 3u ) {
				if ( e.titleLower.find( fullQueryLower ) != std::string::npos ) {
					score += 110.0f;
					fieldMask |= ( 1u << 1u );
				}
				if ( e.summaryLower.find( fullQueryLower ) != std::string::npos ) {
					score += 45.0f;
					fieldMask |= ( 1u << 5u );
				}
			}

			const std::string_view shortOrig = detail::extractShortPresetName( e.manifest.id );
			size_t matchedTokens = 0u;
			size_t exactSubstringTokens = 0u;
			for ( const std::string& tok : tokens ) {
				float tokScore = 0.0f;
				bool tokExact = false;

				// 1. Preset ID / short name (preserving CamelCase + delimiter boundaries)
				bool boundary = false;
				if ( detail::findWithWordBoundaryPreference( shortOrig, e.shortNameLower, tok, boundary ) !=
					 std::string_view::npos ) {
					tokScore += boundary ? 135.0f : 95.0f;
					fieldMask |= ( 1u << 0u );
					tokExact = true;
				} else if ( e.idLower.find( tok ) != std::string::npos ) {
					tokScore += 70.0f;
					fieldMask |= ( 1u << 0u );
					tokExact = true;
				}

				// 2. Tags
				float bestTagScore = 0.0f;
				for ( const auto& tag : e.tagsLower ) {
					if ( tag == tok ) {
						bestTagScore = std::max( bestTagScore, 125.0f );
					} else if ( tag.find( tok ) != std::string::npos ) {
						bestTagScore = std::max( bestTagScore, 50.0f );
					}
				}
				if ( bestTagScore > 0.0f ) {
					tokScore += bestTagScore;
					fieldMask |= ( 1u << 4u );
					tokExact = true;
				}

				// 3. Title (preserving CamelCase + delimiter boundaries)
				if ( detail::findWithWordBoundaryPreference( e.manifest.title, e.titleLower, tok, boundary ) !=
					 std::string_view::npos ) {
					tokScore += boundary ? 90.0f : 60.0f;
					fieldMask |= ( 1u << 1u );
					tokExact = true;
				}

				// 4. Category & Domain
				if ( e.categoryLower == tok ) {
					tokScore += 55.0f;
					fieldMask |= ( 1u << 2u );
					tokExact = true;
				} else if ( e.categoryLower.find( tok ) != std::string::npos ) {
					tokScore += 24.0f;
					fieldMask |= ( 1u << 2u );
					tokExact = true;
				}
				if ( e.domainLower == tok ) {
					tokScore += 55.0f;
					fieldMask |= ( 1u << 3u );
					tokExact = true;
				} else if ( e.domainLower.find( tok ) != std::string::npos ) {
					tokScore += 24.0f;
					fieldMask |= ( 1u << 3u );
					tokExact = true;
				}

				// 5. Summary / Description
				if ( e.summaryLower.find( tok ) != std::string::npos ) {
					tokScore += 32.0f;
					fieldMask |= ( 1u << 5u );
					tokExact = true;
				}

				// 6. Touched config modules
				for ( const auto& mod : e.modulesLower ) {
					if ( mod.find( tok ) != std::string::npos ) {
						tokScore += 28.0f;
						fieldMask |= ( 1u << 6u );
						tokExact = true;
						break;
					}
				}

				// 7. Fuzzy subsequence fallback (compact identifiers only)
				if ( !tokExact && config_.enableFuzzySubsequenceMatch && tok.size() >= 3u ) {
					float bestFuzzy = detail::fuzzySubsequenceScore( tok, e.shortNameLower );
					uint8_t fuzzyBit = ( bestFuzzy > 0.0f ) ? static_cast<uint8_t>( 1u << 0u ) : 0u;
					if ( const float titleFuzzy = detail::fuzzySubsequenceScore( tok, e.titleLower ) * 0.85f;
						 titleFuzzy > bestFuzzy ) {
						bestFuzzy = titleFuzzy;
						fuzzyBit = static_cast<uint8_t>( 1u << 1u );
					}
					for ( const auto& tag : e.tagsLower ) {
						if ( const float tagFuzzy = detail::fuzzySubsequenceScore( tok, tag ) * 0.95f;
							 tagFuzzy > bestFuzzy ) {
							bestFuzzy = tagFuzzy;
							fuzzyBit = static_cast<uint8_t>( 1u << 4u );
						}
					}
					if ( bestFuzzy > 0.0f ) {
						tokScore += bestFuzzy;
						fieldMask |= fuzzyBit;
					}
				}

				if ( tokScore > 0.0f ) {
					++matchedTokens;
					if ( tokExact ) {
						++exactSubstringTokens;
					}
					score += tokScore;
				}
			}

			if ( matchedTokens == 0u ) {
				continue;
			}
			if ( tokens.size() > 1u ) {
				if ( matchedTokens == tokens.size() ) {
					score = score * 2.0f + 180.0f;
					if ( exactSubstringTokens == tokens.size() ) {
						score += 120.0f;
					}
				} else {
					const float cov = static_cast<float>( matchedTokens ) / static_cast<float>( tokens.size() );
					score *= ( 0.25f * cov );
				}
			}
			// Slight preference for curated top-level / lookdev presets on ties
			if ( !e.manifest.isCatalogPreset ) {
				score += 4.0f;
			}

			scored.push_back( ScoredCandidate{ ei, score, fieldMask } );
		}

		auto cmp = [&]( const ScoredCandidate& a, const ScoredCandidate& b ) {
			if ( a.score != b.score ) {
				return a.score > b.score;
			}
			const auto& ea = entries_[a.entryIdx];
			const auto& eb = entries_[b.entryIdx];
			if ( ea.manifest.recommendedStackLayer != eb.manifest.recommendedStackLayer ) {
				return ea.manifest.recommendedStackLayer < eb.manifest.recommendedStackLayer;
			}
			return ea.manifest.id < eb.manifest.id;
		};

		const size_t resultCount = std::min<size_t>( scored.size(), static_cast<size_t>( effectiveLimit ) );
		if ( resultCount < scored.size() ) {
			std::partial_sort( scored.begin(), scored.begin() + static_cast<std::ptrdiff_t>( resultCount ),
							   scored.end(), cmp );
			scored.resize( resultCount );
		} else {
			std::sort( scored.begin(), scored.end(), cmp );
		}

		std::vector<PresetSearchHit> hits;
		hits.reserve( scored.size() );
		for ( const auto& cand : scored ) {
			const IndexedPresetEntry& e = entries_[cand.entryIdx];
			PresetSearchHit hit{};
			hit.id = e.manifest.id;
			hit.title = e.manifest.title;
			hit.category = e.manifest.category;
			hit.domain = e.manifest.domain.empty() ? e.manifest.category : e.manifest.domain;
			hit.summary = e.manifest.summary;
			hit.recommendedStackLayer = e.manifest.recommendedStackLayer;
			hit.estimatedVramMiB = e.estimatedVramMiB;
			hit.score = cand.score;
			hit.tags = e.manifest.tags;
			hit.overriddenModules = e.manifest.overriddenModules;
			if ( cand.fieldMask & ( 1u << 0u ) )
				hit.matchedFields.push_back( "id" );
			if ( cand.fieldMask & ( 1u << 1u ) )
				hit.matchedFields.push_back( "title" );
			if ( cand.fieldMask & ( 1u << 2u ) )
				hit.matchedFields.push_back( "category" );
			if ( cand.fieldMask & ( 1u << 3u ) )
				hit.matchedFields.push_back( "domain" );
			if ( cand.fieldMask & ( 1u << 4u ) )
				hit.matchedFields.push_back( "tags" );
			if ( cand.fieldMask & ( 1u << 5u ) )
				hit.matchedFields.push_back( "summary" );
			if ( cand.fieldMask & ( 1u << 6u ) )
				hit.matchedFields.push_back( "modules" );
			hits.push_back( std::move( hit ) );
		}
		return hits;
	}

	// Exact leaf-level JSON diff (added, removed, changed) per target config module.
	[[nodiscard]] StudioResult<PresetDiffReport> diffPresets( std::string_view presetIdA,
															  std::string_view presetIdB ) const {
		if ( !config_.enabled ) {
			return studioErr<PresetDiffReport>( StudioError{
				StudioErrorCode::PresetFailure,
				"PresetExplorer",
				"PresetExplorer is disabled by configuration",
			} );
		}
		auto resA = resolvePreset( presetIdA );
		if ( !resA ) {
			return studioErr<PresetDiffReport>( std::move( resA ).error() );
		}
		auto resB = resolvePreset( presetIdB );
		if ( !resB ) {
			return studioErr<PresetDiffReport>( std::move( resB ).error() );
		}

		auto ovARes = detail::loadPresetModuleOverlays( resA.value()->manifest );
		if ( !ovARes ) {
			return studioErr<PresetDiffReport>( std::move( ovARes ).error() );
		}
		auto ovBRes = detail::loadPresetModuleOverlays( resB.value()->manifest );
		if ( !ovBRes ) {
			return studioErr<PresetDiffReport>( std::move( ovBRes ).error() );
		}

		std::map<std::string, const engine::core::ConfigObject*> modsA;
		std::map<std::string, const engine::core::ConfigObject*> modsB;
		std::map<std::string, bool> allModules;
		for ( const auto& ov : ovARes.value() ) {
			modsA[ov.moduleRelPath] = &ov.patch;
			allModules[ov.moduleRelPath] = true;
		}
		for ( const auto& ov : ovBRes.value() ) {
			modsB[ov.moduleRelPath] = &ov.patch;
			allModules[ov.moduleRelPath] = true;
		}

		PresetDiffReport report{};
		report.presetIdA = resA.value()->manifest.id;
		report.presetIdB = resB.value()->manifest.id;

		for ( const auto& [modRel, unusedFlag] : allModules ) {
			(void)unusedFlag;
			std::vector<detail::FlattenedLeaf> leavesA;
			std::vector<detail::FlattenedLeaf> leavesB;
			if ( auto it = modsA.find( modRel ); it != modsA.end() ) {
				detail::flattenConfigObjectLeaves( *it->second, {}, leavesA );
			}
			if ( auto it = modsB.find( modRel ); it != modsB.end() ) {
				detail::flattenConfigObjectLeaves( *it->second, {}, leavesB );
			}

			std::map<std::string, const engine::core::ConfigValue*> mapA;
			std::map<std::string, const engine::core::ConfigValue*> mapB;
			std::map<std::string, bool> allKeys;
			for ( const auto& l : leavesA ) {
				mapA[l.keyPath] = l.value;
				allKeys[l.keyPath] = true;
			}
			for ( const auto& l : leavesB ) {
				mapB[l.keyPath] = l.value;
				allKeys[l.keyPath] = true;
			}

			ModulePresetDiff modDiff{};
			modDiff.moduleRelPath = modRel;

			for ( const auto& [kPath, unusedKeyFlag] : allKeys ) {
				(void)unusedKeyFlag;
				const auto itA = mapA.find( kPath );
				const auto itB = mapB.find( kPath );
				const bool inA = ( itA != mapA.end() );
				const bool inB = ( itB != mapB.end() );

				if ( !inA && inB ) {
					auto serB = detail::serializeConfigValueCanonical( *itB->second );
					if ( !serB ) {
						return studioConfigErr<PresetDiffReport>( "PresetExplorer.diffPresets",
																  std::move( serB ).error() );
					}
					PresetLeafDiff d{ modRel, kPath, LeafDiffKind::Added, {}, std::move( serB ).value() };
					modDiff.added.push_back( d );
					report.added.push_back( std::move( d ) );
				} else if ( inA && !inB ) {
					auto serA = detail::serializeConfigValueCanonical( *itA->second );
					if ( !serA ) {
						return studioConfigErr<PresetDiffReport>( "PresetExplorer.diffPresets",
																  std::move( serA ).error() );
					}
					PresetLeafDiff d{ modRel, kPath, LeafDiffKind::Removed, std::move( serA ).value(), {} };
					modDiff.removed.push_back( d );
					report.removed.push_back( std::move( d ) );
				} else if ( inA && inB ) {
					if ( detail::configValuesEqual( *itA->second, *itB->second ) ) {
						++modDiff.unchangedCount;
						++report.unchangedLeafCount;
					} else {
						auto serA = detail::serializeConfigValueCanonical( *itA->second );
						if ( !serA ) {
							return studioConfigErr<PresetDiffReport>( "PresetExplorer.diffPresets",
																	  std::move( serA ).error() );
						}
						auto serB = detail::serializeConfigValueCanonical( *itB->second );
						if ( !serB ) {
							return studioConfigErr<PresetDiffReport>( "PresetExplorer.diffPresets",
																	  std::move( serB ).error() );
						}
						PresetLeafDiff d{ modRel, kPath, LeafDiffKind::Changed, std::move( serA ).value(),
										  std::move( serB ).value() };
						modDiff.changed.push_back( d );
						report.changed.push_back( std::move( d ) );
					}
				}
			}
			report.modules.push_back( std::move( modDiff ) );
		}

		return studioOk<PresetDiffReport>( std::move( report ) );
	}

	// Simulates applying an ordered preset stack and reports every final leaf,
	// winning preset, merged module JSON, and shadowed key conflicts.
	[[nodiscard]] StudioResult<PresetStackPreview>
	previewStack( std::span<const std::string_view> presetIds ) const {
		if ( !config_.enabled ) {
			return studioErr<PresetStackPreview>( StudioError{
				StudioErrorCode::PresetFailure,
				"PresetExplorer",
				"PresetExplorer is disabled by configuration",
			} );
		}

		PresetStackPreview preview{};
		preview.resolvedPresetIds.reserve( presetIds.size() );

		struct LeafProvenance {
			std::string valueJson{};
			std::string winningPresetId{};
			size_t winningLayerIndex = 0u;
			size_t overwriteCount = 0u;
			engine::core::ConfigValue valueCopy{};
		};

		// moduleRelPath -> (keyPath -> LeafProvenance)
		std::map<std::string, std::map<std::string, LeafProvenance>> moduleLeaves;
		std::map<std::string, engine::core::ConfigObject> mergedObjects;

		for ( size_t layerIdx = 0u; layerIdx < presetIds.size(); ++layerIdx ) {
			auto resolvedRes = resolvePreset( presetIds[layerIdx] );
			if ( !resolvedRes ) {
				return studioErr<PresetStackPreview>( std::move( resolvedRes ).error() );
			}
			const IndexedPresetEntry& entry = *resolvedRes.value();
			preview.resolvedPresetIds.push_back( entry.manifest.id );
			preview.totalEstimatedVramMiB += entry.estimatedVramMiB;

			auto overlaysRes = detail::loadPresetModuleOverlays( entry.manifest );
			if ( !overlaysRes ) {
				return studioErr<PresetStackPreview>( std::move( overlaysRes ).error() );
			}

			for ( const auto& ov : overlaysRes.value() ) {
				// Deep-merge into canonical merged object per module
				auto mIt = mergedObjects.find( ov.moduleRelPath );
				if ( mIt == mergedObjects.end() ) {
					mergedObjects.emplace( ov.moduleRelPath, ov.patch.clone() );
				} else {
					auto merged = engine::core::mergeConfigObject( mIt->second, ov.patch, entry.manifest.id );
					if ( !merged ) {
						return studioConfigErr<PresetStackPreview>( "PresetExplorer.previewStack",
																	std::move( merged ).error() );
					}
					mIt->second = std::move( merged ).value();
				}

				std::vector<detail::FlattenedLeaf> leaves;
				detail::flattenConfigObjectLeaves( ov.patch, {}, leaves );
				auto& leafMap = moduleLeaves[ov.moduleRelPath];

				for ( const auto& lf : leaves ) {
					auto serVal = detail::serializeConfigValueCanonical( *lf.value );
					if ( !serVal ) {
						return studioConfigErr<PresetStackPreview>( "PresetExplorer.previewStack",
																	std::move( serVal ).error() );
					}

					auto existing = leafMap.find( lf.keyPath );
					if ( existing != leafMap.end() ) {
						const bool changed = !detail::configValuesEqual( existing->second.valueCopy, *lf.value );
						if ( lf.keyPath != "schema_version" ) {
							preview.shadowedConflicts.push_back( ShadowedKeyConflict{
								ov.moduleRelPath,
								lf.keyPath,
								existing->second.winningPresetId,
								existing->second.valueJson,
								entry.manifest.id,
								serVal.value(),
								changed,
							} );
						}
						existing->second.valueJson = std::move( serVal ).value();
						existing->second.winningPresetId = entry.manifest.id;
						existing->second.winningLayerIndex = layerIdx;
						existing->second.overwriteCount += 1u;
						existing->second.valueCopy = lf.value->clone();
					} else {
						leafMap.emplace(
							lf.keyPath,
							LeafProvenance{ std::move( serVal ).value(), entry.manifest.id, layerIdx, 0u,
											lf.value->clone() } );
					}
				}
			}
		}

		preview.touchedModules.reserve( mergedObjects.size() );
		preview.mergedModuleJson.reserve( mergedObjects.size() );
		for ( const auto& [modRel, mergedObj] : mergedObjects ) {
			preview.touchedModules.push_back( modRel );
			auto serMod = detail::serializeConfigObjectCanonical( mergedObj );
			if ( !serMod ) {
				return studioConfigErr<PresetStackPreview>( "PresetExplorer.previewStack",
															std::move( serMod ).error() );
			}
			preview.mergedModuleJson.emplace_back( modRel, std::move( serMod ).value() );
		}

		for ( const auto& [modRel, leafMap] : moduleLeaves ) {
			for ( const auto& [kPath, prov] : leafMap ) {
				preview.resolvedLeaves.push_back( StackResolvedLeaf{
					modRel,
					kPath,
					prov.valueJson,
					prov.winningPresetId,
					prov.winningLayerIndex,
					prov.overwriteCount,
				} );
			}
		}

		return studioOk<PresetStackPreview>( std::move( preview ) );
	}

	[[nodiscard]] StudioResult<PresetStackPreview>
	previewStack( std::initializer_list<std::string_view> presetIds ) const {
		return previewStack( std::span<const std::string_view>( presetIds.begin(), presetIds.size() ) );
	}

	[[nodiscard]] StudioResult<PresetStackPreview>
	previewStack( std::span<const std::string> presetIds ) const {
		std::vector<std::string_view> views;
		views.reserve( presetIds.size() );
		for ( const auto& s : presetIds ) {
			views.emplace_back( s );
		}
		return previewStack( std::span<const std::string_view>( views.data(), views.size() ) );
	}

	// Diffs live tuned config JSONs against base Engine JSONs and produces a minimal
	// sparse preset overlay containing ONLY genuinely modified leaves (0 unchanged
	// keys leaked), strictly valid RFC 8259 JSON ready for `Tools/orra-presets.py validate`.
	[[nodiscard]] static StudioResult<CapturedPresetManifest>
	captureDeltaPreset( const ModuleJsonMap& baseJsonByModule, const ModuleJsonMap& liveJsonByModule,
						std::string_view newPresetId, std::string_view category,
						std::vector<std::string> tags = {}, std::string_view title = {},
						std::string_view summary = {} ) {
		const std::string_view trimmedId = detail::trimAscii( newPresetId );
		const std::string_view trimmedCat = detail::trimAscii( category );
		if ( trimmedId.empty() ) {
			return studioErr<CapturedPresetManifest>( StudioError{
				StudioErrorCode::InvalidArgument,
				"PresetExplorer.captureDeltaPreset",
				"newPresetId must not be empty",
			} );
		}
		if ( trimmedCat.empty() ) {
			return studioErr<CapturedPresetManifest>( StudioError{
				StudioErrorCode::InvalidArgument,
				"PresetExplorer.captureDeltaPreset",
				"category must not be empty",
			} );
		}
		if ( tags.size() > 64u ) {
			return studioErr<CapturedPresetManifest>( StudioError{
				StudioErrorCode::InvalidArgument,
				"PresetExplorer.captureDeltaPreset",
				"tags count exceeds 64",
			} );
		}
		for ( const auto& tag : tags ) {
			if ( detail::trimAscii( tag ).empty() ) {
				return studioErr<CapturedPresetManifest>( StudioError{
					StudioErrorCode::InvalidArgument,
					"PresetExplorer.captureDeltaPreset",
					"tag entries must be non-empty strings",
				} );
			}
		}

		// Normalize module keys on both base and live maps.
		ModuleJsonMap normBase;
		for ( const auto& [rawMod, jsonStr] : baseJsonByModule ) {
			auto normRes = detail::normalizeModulePath( rawMod );
			if ( !normRes ) {
				return studioErr<CapturedPresetManifest>( std::move( normRes ).error() );
			}
			normBase.emplace( std::move( normRes ).value(), jsonStr );
		}

		ModuleJsonMap normLive;
		for ( const auto& [rawMod, jsonStr] : liveJsonByModule ) {
			auto normRes = detail::normalizeModulePath( rawMod );
			if ( !normRes ) {
				return studioErr<CapturedPresetManifest>( std::move( normRes ).error() );
			}
			normLive.emplace( std::move( normRes ).value(), jsonStr );
		}

		CapturedPresetManifest out{};
		out.schemaVersion = 1u;
		out.id = std::string( trimmedId );
		out.category = std::string( trimmedCat );
		out.domain = std::string( trimmedCat );
		out.title = title.empty() ? std::string( detail::extractShortPresetName( trimmedId ) ) : std::string( title );
		out.summary = summary.empty()
						  ? ( "Captured live sparse delta preset '" + out.id + "'." )
						  : std::string( summary );
		out.recommendedStackLayer = detail::inferStackLayerFromCategory( trimmedCat );
		out.tags = std::move( tags );

		for ( const auto& [modRel, liveJson] : normLive ) {
			const auto baseIt = normBase.find( modRel );
			if ( baseIt == normBase.end() ) {
				return studioErr<CapturedPresetManifest>( StudioError{
					StudioErrorCode::InvalidArgument,
					"PresetExplorer.captureDeltaPreset",
					"live module '" + modRel + "' has no matching base Engine config JSON",
				} );
			}

			auto baseDoc = engine::core::parseConfigJson( baseIt->second, "<base:" + modRel + ">" );
			if ( !baseDoc ) {
				return studioConfigErr<CapturedPresetManifest>( "PresetExplorer.captureDeltaPreset",
																 std::move( baseDoc ).error() );
			}
			if ( !baseDoc.value().isObject() ) {
				return studioErr<CapturedPresetManifest>( StudioError{
					StudioErrorCode::ConfigFailure,
					"PresetExplorer.captureDeltaPreset",
					"base JSON for module '" + modRel + "' must be a JSON object",
				} );
			}

			auto liveDoc = engine::core::parseConfigJson( liveJson, "<live:" + modRel + ">" );
			if ( !liveDoc ) {
				return studioConfigErr<CapturedPresetManifest>( "PresetExplorer.captureDeltaPreset",
																 std::move( liveDoc ).error() );
			}
			if ( !liveDoc.value().isObject() ) {
				return studioErr<CapturedPresetManifest>( StudioError{
					StudioErrorCode::ConfigFailure,
					"PresetExplorer.captureDeltaPreset",
					"live JSON for module '" + modRel + "' must be a JSON object",
				} );
			}

			std::vector<std::string> modifiedLeaves;
			auto deltaObjRes = computeSparseObjectDelta( baseDoc.value().asObject(), liveDoc.value().asObject(),
														 modRel, {}, modifiedLeaves, 0u );
			if ( !deltaObjRes ) {
				return studioErr<CapturedPresetManifest>( std::move( deltaObjRes ).error() );
			}

			if ( deltaObjRes.value().empty() ) {
				continue;
			}

			auto serDelta = detail::serializeConfigObjectCanonical( deltaObjRes.value() );
			if ( !serDelta ) {
				return studioConfigErr<CapturedPresetManifest>( "PresetExplorer.captureDeltaPreset",
																 std::move( serDelta ).error() );
			}

			out.totalModifiedLeaves += modifiedLeaves.size();
			out.overriddenModules.push_back( modRel );
			out.moduleOverlays.push_back( CapturedModuleOverlay{
				modRel,
				std::move( serDelta ).value(),
				std::move( modifiedLeaves ),
			} );
		}

		out.manifestJson = out.toManifestJson();
		return studioOk<CapturedPresetManifest>( std::move( out ) );
	}

	template <class MapT>
		requires( !std::same_as<std::remove_cvref_t<MapT>, ModuleJsonMap> ) &&
				requires( const MapT& m ) {
					m.begin();
					m.end();
				}
	[[nodiscard]] static StudioResult<CapturedPresetManifest>
	captureDeltaPreset( const MapT& baseJsonByModule, const MapT& liveJsonByModule, std::string_view newPresetId,
						std::string_view category, std::vector<std::string> tags = {},
						std::string_view title = {}, std::string_view summary = {} ) {
		ModuleJsonMap baseMap;
		for ( const auto& [k, v] : baseJsonByModule ) {
			baseMap.emplace( k, v );
		}
		ModuleJsonMap liveMap;
		for ( const auto& [k, v] : liveJsonByModule ) {
			liveMap.emplace( k, v );
		}
		return captureDeltaPreset( baseMap, liveMap, newPresetId, category, std::move( tags ), title, summary );
	}
};

// ============================================================================
// 6. Declarative Fluent Scene Recipe DSL
//    (`SceneRecipe` / `OrraSceneRecipe` + `SceneRecipeBuilder`)
// ============================================================================
struct CameraLensRecipeSpec {
	engine::units::Meters focalLengthM{ 0.050f };
	float apertureTStop = 2.0f;
	std::optional<engine::units::Meters> focusDistanceM{};

	[[nodiscard]] constexpr float focalLengthMm() const noexcept {
		return focalLengthM.toMillimeters().raw();
	}

	[[nodiscard]] constexpr bool operator==( const CameraLensRecipeSpec& rhs ) const noexcept {
		return focalLengthM == rhs.focalLengthM && apertureTStop == rhs.apertureTStop &&
			   focusDistanceM == rhs.focusDistanceM;
	}
};

struct SceneConfigPatch {
	std::string modulePath{};
	std::string jsonPatch{};

	[[nodiscard]] bool operator==( const SceneConfigPatch& ) const = default;
};

class SceneRecipeBuilder;

struct SceneRecipe {
	uint32_t schemaVersion = 1u;
	std::string name{};
	std::string description{};
	SceneStudioProfile profile = SceneStudioProfile::MinimalLookDev;
	uint32_t explicitStudioEnableMask = 0u;
	uint32_t explicitStudioDisableMask = 0u;
	std::vector<std::string> presetIds{};
	std::optional<std::string> weatherPreset{};
	std::optional<std::string> directorIntent{};
	std::optional<std::string> audioProfile{};
	std::optional<CameraLensRecipeSpec> cameraLens{};
	std::optional<float> vramCeilingMiB{};
	std::vector<SceneConfigPatch> configPatches{};
	std::vector<std::string> tags{};
	bool rejectPresetConflicts = false;

	[[nodiscard]] bool operator==( const SceneRecipe& ) const = default;

	[[nodiscard]] static SceneRecipeBuilder create( std::string recipeName );

	[[nodiscard]] std::string toJson() const {
		std::string out;
		out.reserve( 512u );
		out.append( "{\n" );
		out.append( "  \"schema_version\": " );
		(void)detail::appendJsonUint64( out, schemaVersion );
		out.append( ",\n  \"name\": " );
		detail::appendJsonEscaped( out, name );
		if ( !description.empty() ) {
			out.append( ",\n  \"description\": " );
			detail::appendJsonEscaped( out, description );
		}
		out.append( ",\n  \"profile\": " );
		detail::appendJsonEscaped( out, sceneStudioProfileName( profile ) );
		if ( explicitStudioEnableMask != 0u ) {
			out.append( ",\n  \"studio_enable_mask\": " );
			(void)detail::appendJsonUint64( out, explicitStudioEnableMask );
		}
		if ( explicitStudioDisableMask != 0u ) {
			out.append( ",\n  \"studio_disable_mask\": " );
			(void)detail::appendJsonUint64( out, explicitStudioDisableMask );
		}
		out.append( ",\n  \"presets\": [" );
		for ( size_t i = 0u; i < presetIds.size(); ++i ) {
			if ( i > 0u ) {
				out.append( ", " );
			}
			detail::appendJsonEscaped( out, presetIds[i] );
		}
		out.push_back( ']' );
		if ( weatherPreset.has_value() ) {
			out.append( ",\n  \"weather_preset\": " );
			detail::appendJsonEscaped( out, *weatherPreset );
		}
		if ( directorIntent.has_value() ) {
			out.append( ",\n  \"director_intent\": " );
			detail::appendJsonEscaped( out, *directorIntent );
		}
		if ( audioProfile.has_value() ) {
			out.append( ",\n  \"audio_profile\": " );
			detail::appendJsonEscaped( out, *audioProfile );
		}
		if ( cameraLens.has_value() ) {
			out.append( ",\n  \"camera_lens\": {\n    \"focal_length_m\": " );
			(void)detail::appendJsonDouble( out, static_cast<double>( cameraLens->focalLengthM.raw() ) );
			out.append( ",\n    \"aperture_t_stop\": " );
			(void)detail::appendJsonDouble( out, static_cast<double>( cameraLens->apertureTStop ) );
			if ( cameraLens->focusDistanceM.has_value() ) {
				out.append( ",\n    \"focus_distance_m\": " );
				(void)detail::appendJsonDouble( out, static_cast<double>( cameraLens->focusDistanceM->raw() ) );
			}
			out.append( "\n  }" );
		}
		if ( vramCeilingMiB.has_value() ) {
			out.append( ",\n  \"vram_ceiling_mib\": " );
			(void)detail::appendJsonDouble( out, static_cast<double>( *vramCeilingMiB ) );
		}
		if ( !configPatches.empty() ) {
			out.append( ",\n  \"config_patches\": [\n" );
			for ( size_t i = 0u; i < configPatches.size(); ++i ) {
				if ( i > 0u ) {
					out.append( ",\n" );
				}
				out.append( "    {\n      \"module\": " );
				detail::appendJsonEscaped( out, configPatches[i].modulePath );
				auto parsedPatch = engine::core::parseConfigJson( configPatches[i].jsonPatch, "<recipe_patch>" );
				if ( parsedPatch && parsedPatch.value().isObject() ) {
					auto canonical = detail::serializeConfigObjectCanonical( parsedPatch.value().asObject() );
					if ( canonical ) {
						out.append( ",\n      \"patch\": " );
						out.append( canonical.value() );
					} else {
						out.append( ",\n      \"patch_json\": " );
						detail::appendJsonEscaped( out, configPatches[i].jsonPatch );
					}
				} else {
					out.append( ",\n      \"patch_json\": " );
					detail::appendJsonEscaped( out, configPatches[i].jsonPatch );
				}
				out.append( "\n    }" );
			}
			out.append( "\n  ]" );
		}
		if ( !tags.empty() ) {
			out.append( ",\n  \"tags\": [" );
			for ( size_t i = 0u; i < tags.size(); ++i ) {
				if ( i > 0u ) {
					out.append( ", " );
				}
				detail::appendJsonEscaped( out, tags[i] );
			}
			out.push_back( ']' );
		}
		if ( rejectPresetConflicts ) {
			out.append( ",\n  \"reject_preset_conflicts\": true" );
		}
		out.append( "\n}\n" );
		return out;
	}

	[[nodiscard]] static StudioResult<SceneRecipe>
	fromJson( std::string_view jsonText, std::string_view sourcePath = "<scene_recipe>" ) {
		using namespace engine::core;
		auto doc = parseConfigJson( jsonText, sourcePath );
		if ( !doc ) {
			return studioConfigErr<SceneRecipe>( "SceneRecipe.fromJson", std::move( doc ).error() );
		}
		if ( !doc.value().isObject() ) {
			return studioConfigErr<SceneRecipe>(
				"SceneRecipe.fromJson",
				ConfigError{
					ConfigErrorCode::TypeMismatch,
					std::string( sourcePath ),
					{},
					doc.value().line(),
					doc.value().column(),
					"scene recipe root JSON value must be an object",
				} );
		}

		const ConfigObject& root = doc.value().asObject();
		ConfigReader r( root, sourcePath );
		SceneRecipe out{};
		out.schemaVersion = r.requireSchemaVersion( 1u );
		out.name = r.requireString( "name", false );

		if ( root.contains( "description" ) ) {
			out.description = r.requireString( "description", true );
		}
		if ( root.contains( "profile" ) ) {
			const std::string profStr = r.requireString( "profile", false );
			if ( r.ok() ) {
				auto parsedProf = parseSceneStudioProfile( profStr );
				if ( !parsedProf.has_value() ) {
					r.fail( ConfigErrorCode::RangeViolation, "profile",
							"unknown SceneStudioProfile '" + profStr + "'" );
				} else {
					out.profile = *parsedProf;
				}
			}
		}
		if ( root.contains( "studio_enable_mask" ) ) {
			out.explicitStudioEnableMask = r.requireUint( "studio_enable_mask", 0u, 0x3FFu );
		}
		if ( root.contains( "studio_disable_mask" ) ) {
			out.explicitStudioDisableMask = r.requireUint( "studio_disable_mask", 0u, 0x3FFu );
		}
		if ( root.contains( "presets" ) ) {
			out.presetIds = r.requireStringVector( "presets", 0u, 1024u, false );
		}
		if ( root.contains( "weather_preset" ) ) {
			out.weatherPreset = r.requireString( "weather_preset", false );
		}
		if ( root.contains( "director_intent" ) ) {
			out.directorIntent = r.requireString( "director_intent", false );
		}
		if ( root.contains( "audio_profile" ) ) {
			out.audioProfile = r.requireString( "audio_profile", false );
		}
		if ( root.contains( "camera_lens" ) ) {
			CameraLensRecipeSpec lens{};
			const ConfigValue* lensVal = root.find( "camera_lens" );
			r.requireObject( "camera_lens", [&]( ConfigReader& lr ) {
				const float focalM = lr.requireFloat( "focal_length_m", 0.001f, 2.0f );
				const float tStop = lr.requireFloat( "aperture_t_stop", 0.5f, 128.0f );
				lens.focalLengthM = engine::units::Meters{ focalM };
				lens.apertureTStop = tStop;
				if ( lensVal != nullptr && lensVal->isObject() &&
					 lensVal->asObject().contains( "focus_distance_m" ) ) {
					lens.focusDistanceM =
						engine::units::Meters{ lr.requireFloat( "focus_distance_m", 0.01f, 100000.0f ) };
				}
			} );
			out.cameraLens = lens;
		}
		if ( root.contains( "vram_ceiling_mib" ) ) {
			out.vramCeilingMiB = r.requireFloat( "vram_ceiling_mib", 1.0f, 1048576.0f );
		}
		if ( root.contains( "config_patches" ) ) {
			const ConfigArray* patchArr = r.requireArray( "config_patches", 0u, 512u );
			if ( patchArr != nullptr ) {
				out.configPatches.reserve( patchArr->size() );
				for ( size_t i = 0u; i < patchArr->size(); ++i ) {
					const ConfigValue& elem = ( *patchArr )[i];
					const std::string elemPath = engine::core::detail::joinConfigIndexPath( "config_patches", i );
					if ( !elem.isObject() ) {
						r.fail( ConfigErrorCode::TypeMismatch, "config_patches",
								"expected object element at " + elemPath, elem.line(), elem.column() );
						break;
					}
					const ConfigObject& pObj = elem.asObject();
					// Strict key check for each config patch element
					for ( size_t mi = 0u; mi < pObj.size(); ++mi ) {
						const std::string& k = pObj.memberAt( mi ).key;
						if ( k != "module" && k != "patch" && k != "patch_json" ) {
							return studioConfigErr<SceneRecipe>(
								"SceneRecipe.fromJson",
								ConfigError{
									ConfigErrorCode::UnknownKey,
									std::string( sourcePath ),
									engine::core::detail::joinConfigKeyPath( elemPath, k ),
									pObj.memberAt( mi ).keyLine,
									pObj.memberAt( mi ).keyColumn,
									"unexpected key '" + k + "' in config_patches entry",
								} );
						}
					}
					const ConfigValue* modVal = pObj.find( "module" );
					if ( modVal == nullptr || !modVal->isString() || modVal->asString().empty() ) {
						return studioConfigErr<SceneRecipe>(
							"SceneRecipe.fromJson",
							ConfigError{
								modVal == nullptr ? ConfigErrorCode::MissingRequiredKey
												  : ConfigErrorCode::TypeMismatch,
								std::string( sourcePath ),
								engine::core::detail::joinConfigKeyPath( elemPath, "module" ),
								modVal ? modVal->line() : elem.line(),
								modVal ? modVal->column() : elem.column(),
								"config_patches entry requires non-empty string 'module'",
							} );
					}
					const ConfigValue* patchObjVal = pObj.find( "patch" );
					const ConfigValue* patchStrVal = pObj.find( "patch_json" );
					if ( ( patchObjVal == nullptr ) == ( patchStrVal == nullptr ) ) {
						return studioConfigErr<SceneRecipe>(
							"SceneRecipe.fromJson",
							ConfigError{
								ConfigErrorCode::MissingRequiredKey,
								std::string( sourcePath ),
								elemPath,
								elem.line(),
								elem.column(),
								"config_patches entry must specify exactly one of 'patch' (object) or "
								"'patch_json' (string)",
							} );
					}
					std::string patchJson;
					if ( patchObjVal != nullptr ) {
						if ( !patchObjVal->isObject() ) {
							return studioConfigErr<SceneRecipe>(
								"SceneRecipe.fromJson",
								ConfigError{
									ConfigErrorCode::TypeMismatch,
									std::string( sourcePath ),
									engine::core::detail::joinConfigKeyPath( elemPath, "patch" ),
									patchObjVal->line(),
									patchObjVal->column(),
									"config_patches 'patch' must be a JSON object",
								} );
						}
						auto ser = detail::serializeConfigObjectCanonical( patchObjVal->asObject() );
						if ( !ser ) {
							return studioConfigErr<SceneRecipe>( "SceneRecipe.fromJson",
																 std::move( ser ).error() );
						}
						patchJson = std::move( ser ).value();
					} else {
						if ( !patchStrVal->isString() || patchStrVal->asString().empty() ) {
							return studioConfigErr<SceneRecipe>(
								"SceneRecipe.fromJson",
								ConfigError{
									ConfigErrorCode::TypeMismatch,
									std::string( sourcePath ),
									engine::core::detail::joinConfigKeyPath( elemPath, "patch_json" ),
									patchStrVal->line(),
									patchStrVal->column(),
									"config_patches 'patch_json' must be a non-empty string",
								} );
						}
						patchJson = patchStrVal->asString();
					}
					out.configPatches.push_back( SceneConfigPatch{ modVal->asString(), std::move( patchJson ) } );
				}
			}
		}
		if ( root.contains( "tags" ) ) {
			out.tags = r.requireStringVector( "tags", 0u, 64u, false );
		}
		if ( root.contains( "reject_preset_conflicts" ) ) {
			out.rejectPresetConflicts = r.requireBool( "reject_preset_conflicts" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return studioConfigErr<SceneRecipe>( "SceneRecipe.fromJson", std::move( st ).error() );
		}
		return studioOk<SceneRecipe>( std::move( out ) );
	}
};

using OrraSceneRecipe = SceneRecipe;

class SceneRecipeBuilder {
	SceneRecipe recipe_{};

public:
	explicit SceneRecipeBuilder( std::string recipeName ) { recipe_.name = std::move( recipeName ); }

	SceneRecipeBuilder& profile( SceneStudioProfile studioProfile ) noexcept {
		recipe_.profile = studioProfile;
		return *this;
	}

	SceneRecipeBuilder& description( std::string text ) {
		recipe_.description = std::move( text );
		return *this;
	}

	SceneRecipeBuilder& withPreset( std::string presetId ) {
		recipe_.presetIds.push_back( std::move( presetId ) );
		return *this;
	}

	SceneRecipeBuilder& withPresets( std::initializer_list<std::string_view> ids ) {
		recipe_.presetIds.reserve( recipe_.presetIds.size() + ids.size() );
		for ( const std::string_view pid : ids ) {
			recipe_.presetIds.emplace_back( pid );
		}
		return *this;
	}

	SceneRecipeBuilder& withWeatherPreset( std::string weatherName ) {
		recipe_.weatherPreset = std::move( weatherName );
		return *this;
	}

	SceneRecipeBuilder& withDirectorIntent( std::string intent ) {
		recipe_.directorIntent = std::move( intent );
		return *this;
	}

	SceneRecipeBuilder& withAudioProfile( std::string audioName ) {
		recipe_.audioProfile = std::move( audioName );
		return *this;
	}

	SceneRecipeBuilder& withCameraLens( engine::units::Meters focalLength, float apertureTStop ) noexcept {
		recipe_.cameraLens = CameraLensRecipeSpec{ focalLength, apertureTStop, std::nullopt };
		return *this;
	}

	SceneRecipeBuilder& withCameraLens( engine::units::Meters focalLength, float apertureTStop,
										engine::units::Meters focusDistance ) noexcept {
		recipe_.cameraLens = CameraLensRecipeSpec{ focalLength, apertureTStop, focusDistance };
		return *this;
	}

	SceneRecipeBuilder& withCameraLens( engine::units::Millimeters focalLength, float apertureTStop ) noexcept {
		recipe_.cameraLens = CameraLensRecipeSpec{ focalLength.toMeters(), apertureTStop, std::nullopt };
		return *this;
	}

	SceneRecipeBuilder& withVramCeilingMiB( float ceilingMiB ) noexcept {
		recipe_.vramCeilingMiB = ceilingMiB;
		return *this;
	}

	SceneRecipeBuilder& withConfigPatch( std::string modulePath, std::string jsonPatch ) {
		recipe_.configPatches.push_back( SceneConfigPatch{ std::move( modulePath ), std::move( jsonPatch ) } );
		return *this;
	}

	SceneRecipeBuilder& withStudio( SceneStudioBit bit ) noexcept {
		recipe_.explicitStudioEnableMask |= toStudioMask( bit );
		recipe_.explicitStudioDisableMask &= ~toStudioMask( bit );
		return *this;
	}

	SceneRecipeBuilder& withoutStudio( SceneStudioBit bit ) noexcept {
		recipe_.explicitStudioDisableMask |= toStudioMask( bit );
		recipe_.explicitStudioEnableMask &= ~toStudioMask( bit );
		return *this;
	}

	SceneRecipeBuilder& withCustomStudioMask( uint32_t mask ) noexcept {
		recipe_.profile = SceneStudioProfile::Custom;
		recipe_.explicitStudioEnableMask = mask | toStudioMask( SceneStudioBit::CoreAndStreaming );
		recipe_.explicitStudioDisableMask = 0u;
		return *this;
	}

	SceneRecipeBuilder& withTag( std::string tag ) {
		recipe_.tags.push_back( std::move( tag ) );
		return *this;
	}

	SceneRecipeBuilder& withTags( std::initializer_list<std::string_view> tagList ) {
		recipe_.tags.reserve( recipe_.tags.size() + tagList.size() );
		for ( const std::string_view t : tagList ) {
			recipe_.tags.emplace_back( t );
		}
		return *this;
	}

	SceneRecipeBuilder& rejectPresetConflicts( bool strict = true ) noexcept {
		recipe_.rejectPresetConflicts = strict;
		return *this;
	}

	[[nodiscard]] SceneRecipe build() const { return recipe_; }
};

using OrraSceneRecipeBuilder = SceneRecipeBuilder;

inline SceneRecipeBuilder SceneRecipe::create( std::string recipeName ) {
	return SceneRecipeBuilder( std::move( recipeName ) );
}

// ============================================================================
// 7. CompiledScenePlan & SceneRecipeCompiler (Validation, VRAM Budget
//    Accounting, Conflict Detection, Deterministic Hashing & Atomic Apply)
// ============================================================================
struct VramBudgetItem {
	std::string label{};
	float estimatedMiB = 0.0f;
	std::string category{};
};

struct VramBudgetBreakdown {
	float studioBaselineMiB = 0.0f;
	float presetOverlaysMiB = 0.0f;
	float configPatchesMiB = 0.0f;
	float estimatedTotalMiB = 0.0f;
	float ceilingMiB = 0.0f;
	float headroomMiB = 0.0f;
	bool withinBudget = true;
	std::vector<VramBudgetItem> items{};
};

struct MergedConfigPatch {
	std::string moduleRelPath{};
	std::string mergedJson{};
	std::vector<std::string> sourceModules{};
};

struct CompiledScenePlan {
	bool disabled = false;
	std::string recipeName{};
	SceneStudioProfile profile = SceneStudioProfile::MinimalLookDev;
	uint32_t studioEnableMask = 0u;
	std::vector<std::string> resolvedPresetIds{};
	std::vector<engine::core::PresetManifest> resolvedManifests{};
	std::optional<std::string> weatherProfile{};
	std::optional<std::string> directorIntent{};
	std::optional<std::string> audioProfile{};
	std::optional<CameraLensRecipeSpec> cameraLens{};
	std::vector<MergedConfigPatch> mergedConfigPatches{};
	std::vector<ShadowedKeyConflict> overlayConflicts{};
	VramBudgetBreakdown vramBudget{};
	std::vector<std::string> warnings{};
	uint64_t recipeHash64 = 0u;

	[[nodiscard]] bool hasStudio( SceneStudioBit bit ) const noexcept {
		return hasStudioBit( studioEnableMask, bit );
	}

	[[nodiscard]] const MergedConfigPatch* findConfigPatch( std::string_view modulePath ) const {
		auto normRes = detail::normalizeModulePath( modulePath );
		const std::string_view target = normRes ? std::string_view( normRes.value() ) : modulePath;
		for ( const auto& p : mergedConfigPatches ) {
			if ( p.moduleRelPath == target ) {
				return &p;
			}
		}
		return nullptr;
	}
};

class SceneRecipeCompiler {
	struct ResolvedPresetCandidate {
		engine::core::PresetManifest manifest{};
		float estimatedVramMiB = 0.0f;
	};

	[[nodiscard]] static StudioResult<ResolvedPresetCandidate>
	resolveFromPresetLibrary( std::string_view presetQuery,
							  std::optional<std::vector<engine::core::PresetManifest>>& cachedAll ) {
		const std::string cleaned = detail::stripPresetPathPrefixes( presetQuery );
		if ( cleaned.empty() ) {
			return studioErr<ResolvedPresetCandidate>( StudioError{
				StudioErrorCode::InvalidArgument,
				"SceneRecipeCompiler",
				"preset identifier in recipe must not be empty",
			} );
		}

		// Fast path: exact canonical ID in PresetLibrary hash table.
		if ( auto exact = engine::core::PresetLibrary::find( cleaned ); exact.has_value() ) {
			std::string src;
			const float vram = detail::estimatePresetVramMiB( *exact, src );
			return studioOk<ResolvedPresetCandidate>(
				ResolvedPresetCandidate{ std::move( *exact ), vram } );
		}

		// Fallback: unique case-insensitive ID or trailing short-name match.
		if ( !cachedAll.has_value() ) {
			cachedAll = engine::core::PresetLibrary::listPresets();
		}
		const std::string lower = detail::toLowerAscii( cleaned );
		std::vector<const engine::core::PresetManifest*> matches;
		for ( const auto& m : *cachedAll ) {
			const std::string idLow = detail::toLowerAscii( m.id );
			const std::string shortLow = detail::toLowerAscii( detail::extractShortPresetName( m.id ) );
			if ( idLow == lower || shortLow == lower ) {
				matches.push_back( &m );
			}
		}
		if ( matches.size() == 1u ) {
			std::string src;
			const float vram = detail::estimatePresetVramMiB( *matches.front(), src );
			return studioOk<ResolvedPresetCandidate>(
				ResolvedPresetCandidate{ *matches.front(), vram } );
		}
		if ( matches.size() > 1u ) {
			std::string msg = "ambiguous preset id '" + cleaned + "' in scene recipe; candidates:";
			for ( size_t i = 0u; i < std::min<size_t>( matches.size(), 8u ); ++i ) {
				msg += " " + matches[i]->id;
			}
			return studioErr<ResolvedPresetCandidate>( StudioError{
				StudioErrorCode::PresetFailure,
				"SceneRecipeCompiler",
				std::move( msg ),
			} );
		}
		return studioErr<ResolvedPresetCandidate>( StudioError{
			StudioErrorCode::PresetFailure,
			"SceneRecipeCompiler",
			"unknown preset id '" + cleaned + "' referenced by scene recipe",
		} );
	}

	template <class ResolveFn>
	[[nodiscard]] static StudioResult<CompiledScenePlan>
	compileImpl( const SceneRecipe& recipe, const SceneRecipeDslAndPresetExplorerConfig& cfg,
				 const std::filesystem::path& configRootOverride, ResolveFn&& resolvePresetFn ) {
		// Zero-cost disabled short-circuit (0 heap allocations).
		if ( !cfg.enabled ) {
			CompiledScenePlan disabledPlan{};
			disabledPlan.disabled = true;
			return studioOk<CompiledScenePlan>( std::move( disabledPlan ) );
		}

		if ( recipe.schemaVersion != 1u ) {
			return studioErr<CompiledScenePlan>( StudioError{
				StudioErrorCode::InvalidArgument,
				"SceneRecipeCompiler",
				"unsupported scene recipe schema_version " + std::to_string( recipe.schemaVersion ) +
					" (expected 1)",
			} );
		}
		if ( detail::trimAscii( recipe.name ).empty() ) {
			return studioErr<CompiledScenePlan>( StudioError{
				StudioErrorCode::InvalidArgument,
				"SceneRecipeCompiler",
				"scene recipe name must not be empty",
			} );
		}
		if ( recipe.presetIds.size() > cfg.maxPresetsPerRecipe ) {
			return studioErr<CompiledScenePlan>( StudioError{
				StudioErrorCode::InvalidArgument,
				"SceneRecipeCompiler",
				"recipe preset count (" + std::to_string( recipe.presetIds.size() ) +
					") exceeds max_presets_per_recipe (" + std::to_string( cfg.maxPresetsPerRecipe ) + ")",
			} );
		}

		// Validate camera lens if specified.
		if ( recipe.cameraLens.has_value() ) {
			const float focalM = recipe.cameraLens->focalLengthM.raw();
			const float tStop = recipe.cameraLens->apertureTStop;
			if ( !std::isfinite( focalM ) || focalM < 0.001f || focalM > 2.0f ) {
				return studioErr<CompiledScenePlan>( StudioError{
					StudioErrorCode::InvalidArgument,
					"SceneRecipeCompiler",
					"camera lens focal_length_m out of valid range [0.001, 2.0]",
				} );
			}
			if ( !std::isfinite( tStop ) || tStop < 0.5f || tStop > 128.0f ) {
				return studioErr<CompiledScenePlan>( StudioError{
					StudioErrorCode::InvalidArgument,
					"SceneRecipeCompiler",
					"camera lens aperture_t_stop out of valid range [0.5, 128.0]",
				} );
			}
			if ( recipe.cameraLens->focusDistanceM.has_value() ) {
				const float focusM = recipe.cameraLens->focusDistanceM->raw();
				if ( !std::isfinite( focusM ) || focusM <= 0.0f ) {
					return studioErr<CompiledScenePlan>( StudioError{
						StudioErrorCode::InvalidArgument,
						"SceneRecipeCompiler",
						"camera lens focus_distance_m must be finite and positive",
					} );
				}
			}
		}

		const float effectiveCeilingMiB = recipe.vramCeilingMiB.value_or( cfg.defaultVramCeilingMiB );
		if ( !std::isfinite( effectiveCeilingMiB ) || effectiveCeilingMiB <= 0.0f ) {
			return studioErr<CompiledScenePlan>( StudioError{
				StudioErrorCode::InvalidArgument,
				"SceneRecipeCompiler",
				"vramCeilingMiB must be finite and positive",
			} );
		}

		CompiledScenePlan plan{};
		plan.disabled = false;
		plan.recipeName = recipe.name;
		plan.profile = recipe.profile;
		plan.weatherProfile = recipe.weatherPreset;
		plan.directorIntent = recipe.directorIntent;
		plan.audioProfile = recipe.audioProfile;
		plan.cameraLens = recipe.cameraLens;

		// 1. Compute studio enable bitmask from profile + declared capabilities + explicit overrides.
		uint32_t studioMask = studioMaskForProfile( recipe.profile );
		if ( recipe.profile != SceneStudioProfile::Custom ) {
			if ( recipe.weatherPreset.has_value() ) {
				studioMask |= toStudioMask( SceneStudioBit::WorldAndWeather );
			}
			if ( recipe.directorIntent.has_value() ) {
				studioMask |= toStudioMask( SceneStudioBit::CinemaAndAutomation );
			}
			if ( recipe.audioProfile.has_value() ) {
				studioMask |= toStudioMask( SceneStudioBit::Audio );
			}
			if ( recipe.cameraLens.has_value() ) {
				studioMask |= toStudioMask( SceneStudioBit::VisualsAndMaterials );
			}
		}

		// 2. Resolve & validate presets + detect duplicate preset IDs and shadowed leaf conflicts.
		std::map<std::string, size_t> seenCanonicalPresets;
		struct LeafOwner {
			std::string presetId{};
			std::string valueJson{};
			engine::core::ConfigValue valueCopy{};
		};
		std::map<std::string, std::map<std::string, LeafOwner>> leafOwnersByModule;

		plan.resolvedPresetIds.reserve( recipe.presetIds.size() );
		plan.resolvedManifests.reserve( recipe.presetIds.size() );

		for ( size_t pi = 0u; pi < recipe.presetIds.size(); ++pi ) {
			const std::string& requestedId = recipe.presetIds[pi];
			auto res = resolvePresetFn( requestedId );
			if ( !res ) {
				if ( cfg.requireKnownPresets ) {
					return studioErr<CompiledScenePlan>( std::move( res ).error() );
				}
				plan.warnings.push_back( "unverified preset id '" + requestedId +
										 "' allowed because require_known_presets is false" );
				plan.resolvedPresetIds.push_back( requestedId );
				continue;
			}

			ResolvedPresetCandidate cand = std::move( res ).value();
			const std::string& canonId = cand.manifest.id;
			if ( seenCanonicalPresets.contains( canonId ) ) {
				return studioErr<CompiledScenePlan>( StudioError{
					StudioErrorCode::PresetFailure,
					"SceneRecipeCompiler",
					"duplicate preset overlay '" + canonId + "' in scene recipe '" + recipe.name + "'",
				} );
			}
			seenCanonicalPresets.emplace( canonId, pi );

			// Infer any studios touched by preset modules when profile != Custom.
			if ( recipe.profile != SceneStudioProfile::Custom ) {
				for ( const auto& mod : cand.manifest.overriddenModules ) {
					studioMask |= toStudioMask( inferStudioBitForModulePath( mod ) );
				}
			}

			// Load overlays to detect leaf-level conflicts across stacked presets.
			if ( recipe.presetIds.size() > 1u ) {
				auto overlaysRes = detail::loadPresetModuleOverlays( cand.manifest );
				if ( !overlaysRes ) {
					return studioErr<CompiledScenePlan>( std::move( overlaysRes ).error() );
				}
				for ( const auto& ov : overlaysRes.value() ) {
					std::vector<detail::FlattenedLeaf> leaves;
					detail::flattenConfigObjectLeaves( ov.patch, {}, leaves );
					auto& owners = leafOwnersByModule[ov.moduleRelPath];
					for ( const auto& lf : leaves ) {
						auto ser = detail::serializeConfigValueCanonical( *lf.value );
						if ( !ser ) {
							return studioConfigErr<CompiledScenePlan>( "SceneRecipeCompiler",
																	   std::move( ser ).error() );
						}
						if ( auto it = owners.find( lf.keyPath ); it != owners.end() ) {
							const bool changed = !detail::configValuesEqual( it->second.valueCopy, *lf.value );
							if ( lf.keyPath != "schema_version" ) {
								plan.overlayConflicts.push_back( ShadowedKeyConflict{
									ov.moduleRelPath,
									lf.keyPath,
									it->second.presetId,
									it->second.valueJson,
									canonId,
									ser.value(),
									changed,
								} );
							}
							it->second.presetId = canonId;
							it->second.valueJson = std::move( ser ).value();
							it->second.valueCopy = lf.value->clone();
						} else {
							owners.emplace(
								lf.keyPath,
								LeafOwner{ canonId, std::move( ser ).value(), lf.value->clone() } );
						}
					}
				}
			}

			plan.vramBudget.presetOverlaysMiB += cand.estimatedVramMiB;
			plan.vramBudget.items.push_back(
				VramBudgetItem{ "preset:" + canonId, cand.estimatedVramMiB, "preset" } );
			plan.resolvedPresetIds.push_back( canonId );
			plan.resolvedManifests.push_back( std::move( cand.manifest ) );
		}

		if ( recipe.rejectPresetConflicts ) {
			for ( const auto& conflict : plan.overlayConflicts ) {
				if ( conflict.valueChanged ) {
					return studioErr<CompiledScenePlan>( StudioError{
						StudioErrorCode::PresetFailure,
						"SceneRecipeCompiler",
						"conflicting preset overlay leaf '" + conflict.moduleRelPath + "::" + conflict.keyPath +
							"' ('" + conflict.shadowedPresetId + "'=" + conflict.shadowedValueJson + " vs '" +
							conflict.winningPresetId + "'=" + conflict.winningValueJson + ")",
					} );
				}
			}
		}

		// 3. Parse, schema-audit (when base file exists), and deep-merge config patches.
		const std::filesystem::path baseEngineConfigDir =
			engine::core::detail::discoverConfigRoot( configRootOverride ) / "Engine" / "Config";
		std::error_code dirEc;
		const bool hasBaseConfigDir = std::filesystem::is_directory( baseEngineConfigDir, dirEc );
		engine::core::detail::BaseConfigCache baseCache{};

		struct MergedPatchWork {
			engine::core::ConfigObject mergedObj{};
			std::vector<std::string> sourceModules{};
		};
		std::map<std::string, MergedPatchWork> mergedPatchesByMod;

		for ( size_t i = 0u; i < recipe.configPatches.size(); ++i ) {
			const auto& patchEntry = recipe.configPatches[i];
			auto normModRes = detail::normalizeModulePath( patchEntry.modulePath );
			if ( !normModRes ) {
				return studioErr<CompiledScenePlan>( std::move( normModRes ).error() );
			}
			const std::string& normMod = normModRes.value();

			auto parsedPatch =
				engine::core::parseConfigJson( patchEntry.jsonPatch, "<recipe_patch:" + normMod + ">" );
			if ( !parsedPatch ) {
				return studioConfigErr<CompiledScenePlan>( "SceneRecipeCompiler",
														   std::move( parsedPatch ).error() );
			}
			if ( !parsedPatch.value().isObject() ) {
				return studioErr<CompiledScenePlan>( StudioError{
					StudioErrorCode::InvalidArgument,
					"SceneRecipeCompiler",
					"config patch for module '" + normMod + "' must be a JSON object",
				} );
			}

			if ( hasBaseConfigDir ) {
				const std::filesystem::path baseFilePath =
					baseEngineConfigDir / std::filesystem::path( normMod );
				std::error_code fEc;
				if ( std::filesystem::is_regular_file( baseFilePath, fEc ) && !fEc ) {
					auto baseObjRes = baseCache.loadBaseObject( baseEngineConfigDir, normMod,
																"<recipe_patch:" + normMod + ">" );
					if ( !baseObjRes ) {
						return studioConfigErr<CompiledScenePlan>( "SceneRecipeCompiler",
																   std::move( baseObjRes ).error() );
					}
					auto auditRes = engine::core::detail::auditOverlayObjectSubset(
						*baseObjRes.value(), parsedPatch.value().asObject(),
						"<recipe_patch:" + normMod + ">", {}, 0u, true );
					if ( !auditRes ) {
						return studioConfigErr<CompiledScenePlan>( "SceneRecipeCompiler",
																   std::move( auditRes ).error() );
					}
				}
			}

			if ( recipe.profile != SceneStudioProfile::Custom ) {
				studioMask |= toStudioMask( inferStudioBitForModulePath( normMod ) );
			}

			auto it = mergedPatchesByMod.find( normMod );
			if ( it == mergedPatchesByMod.end() ) {
				engine::core::ConfigValue val = std::move( parsedPatch ).value();
				MergedPatchWork work{};
				work.mergedObj = std::move( val.asObjectMutable() );
				work.sourceModules.push_back( patchEntry.modulePath );
				mergedPatchesByMod.emplace( normMod, std::move( work ) );
			} else {
				auto merged = engine::core::mergeConfigObject( it->second.mergedObj,
															   parsedPatch.value().asObject(),
															   "<recipe_patch:" + normMod + ">" );
				if ( !merged ) {
					return studioConfigErr<CompiledScenePlan>( "SceneRecipeCompiler",
															   std::move( merged ).error() );
				}
				it->second.mergedObj = std::move( merged ).value();
				it->second.sourceModules.push_back( patchEntry.modulePath );
			}
		}

		// Apply explicit enable/disable studio masks (CoreAndStreaming stays always on).
		studioMask |= recipe.explicitStudioEnableMask;
		studioMask &= ~recipe.explicitStudioDisableMask;
		studioMask |= toStudioMask( SceneStudioBit::CoreAndStreaming );
		plan.studioEnableMask = studioMask;

		// 4. Compute per-studio baseline VRAM and config patch VRAM breakdown.
		for ( const SceneStudioBit bit : kAllSceneStudioBits ) {
			if ( hasStudioBit( plan.studioEnableMask, bit ) ) {
				const float baseMiB = studioBaselineVramMiB( bit );
				plan.vramBudget.studioBaselineMiB += baseMiB;
				plan.vramBudget.items.push_back(
					VramBudgetItem{ "studio:" + std::string( studioBitName( bit ) ), baseMiB, "studio" } );
			}
		}

		plan.mergedConfigPatches.reserve( mergedPatchesByMod.size() );
		for ( auto& [modRel, work] : mergedPatchesByMod ) {
			const float patchMiB = detail::estimateConfigPatchVramMiB( work.mergedObj );
			if ( patchMiB > 0.0f ) {
				plan.vramBudget.configPatchesMiB += patchMiB;
				plan.vramBudget.items.push_back(
					VramBudgetItem{ "patch:" + modRel, patchMiB, "config_patch" } );
			}
			auto ser = detail::serializeConfigObjectCanonical( work.mergedObj );
			if ( !ser ) {
				return studioConfigErr<CompiledScenePlan>( "SceneRecipeCompiler", std::move( ser ).error() );
			}
			plan.mergedConfigPatches.push_back( MergedConfigPatch{
				modRel,
				std::move( ser ).value(),
				std::move( work.sourceModules ),
			} );
		}

		plan.vramBudget.estimatedTotalMiB = plan.vramBudget.studioBaselineMiB +
											plan.vramBudget.presetOverlaysMiB +
											plan.vramBudget.configPatchesMiB;
		plan.vramBudget.ceilingMiB = effectiveCeilingMiB;
		plan.vramBudget.headroomMiB = effectiveCeilingMiB - plan.vramBudget.estimatedTotalMiB;
		plan.vramBudget.withinBudget = ( plan.vramBudget.estimatedTotalMiB <= effectiveCeilingMiB );

		if ( !plan.vramBudget.withinBudget ) {
			std::ostringstream oss;
			oss << "scene recipe '" << recipe.name << "' estimated VRAM ("
				<< plan.vramBudget.estimatedTotalMiB << " MiB = studios " << plan.vramBudget.studioBaselineMiB
				<< " + presets " << plan.vramBudget.presetOverlaysMiB << " + patches "
				<< plan.vramBudget.configPatchesMiB << ") exceeds VRAM ceiling (" << effectiveCeilingMiB
				<< " MiB)";
			if ( cfg.strictVramBudgetEnforcement ) {
				return studioErr<CompiledScenePlan>( StudioError{
					StudioErrorCode::InvalidArgument,
					"SceneRecipeCompiler",
					oss.str(),
				} );
			}
			plan.warnings.push_back( oss.str() );
		}

		// 5. Compute deterministic 64-bit recipe plan hash.
		uint64_t h = detail::kFnvOffsetBasis64;
		detail::hash64MixU64( h, recipe.schemaVersion );
		detail::hash64MixString( h, plan.recipeName );
		detail::hash64MixU64( h, static_cast<uint64_t>( plan.profile ) );
		detail::hash64MixU64( h, static_cast<uint64_t>( plan.studioEnableMask ) );
		detail::hash64MixU64( h, static_cast<uint64_t>( plan.resolvedPresetIds.size() ) );
		for ( const auto& pid : plan.resolvedPresetIds ) {
			detail::hash64MixString( h, pid );
		}
		detail::hash64MixU64( h, plan.weatherProfile.has_value() ? 1ull : 0ull );
		if ( plan.weatherProfile.has_value() ) {
			detail::hash64MixString( h, *plan.weatherProfile );
		}
		detail::hash64MixU64( h, plan.directorIntent.has_value() ? 1ull : 0ull );
		if ( plan.directorIntent.has_value() ) {
			detail::hash64MixString( h, *plan.directorIntent );
		}
		detail::hash64MixU64( h, plan.audioProfile.has_value() ? 1ull : 0ull );
		if ( plan.audioProfile.has_value() ) {
			detail::hash64MixString( h, *plan.audioProfile );
		}
		detail::hash64MixU64( h, plan.cameraLens.has_value() ? 1ull : 0ull );
		if ( plan.cameraLens.has_value() ) {
			detail::hash64MixFloat( h, plan.cameraLens->focalLengthM.raw() );
			detail::hash64MixFloat( h, plan.cameraLens->apertureTStop );
			detail::hash64MixU64( h, plan.cameraLens->focusDistanceM.has_value() ? 1ull : 0ull );
			if ( plan.cameraLens->focusDistanceM.has_value() ) {
				detail::hash64MixFloat( h, plan.cameraLens->focusDistanceM->raw() );
			}
		}
		detail::hash64MixFloat( h, plan.vramBudget.ceilingMiB );
		detail::hash64MixU64( h, static_cast<uint64_t>( plan.mergedConfigPatches.size() ) );
		for ( const auto& patch : plan.mergedConfigPatches ) {
			detail::hash64MixString( h, patch.moduleRelPath );
			detail::hash64MixString( h, patch.mergedJson );
		}
		plan.recipeHash64 = detail::hash64Finalize( h );

		return studioOk<CompiledScenePlan>( std::move( plan ) );
	}

public:
	// Compiles a SceneRecipe against PresetLibrary + ConfigRegistry (loading strict
	// `API/SceneRecipeDslAndPresetExplorer` config from `configRegistry`).
	[[nodiscard]] static StudioResult<CompiledScenePlan>
	compile( const SceneRecipe& recipe, const engine::core::PresetLibrary& presetLibrary,
			 engine::core::ConfigRegistry& configRegistry ) {
		(void)presetLibrary;
		auto cfgRes = SceneRecipeDslAndPresetExplorerConfig::loadDefaultConfig( configRegistry );
		if ( !cfgRes ) {
			return studioConfigErr<CompiledScenePlan>( "SceneRecipeCompiler", std::move( cfgRes ).error() );
		}
		const SceneRecipeDslAndPresetExplorerConfig cfg = *cfgRes.value();
		if ( !cfg.enabled ) {
			CompiledScenePlan disabledPlan{};
			disabledPlan.disabled = true;
			return studioOk<CompiledScenePlan>( std::move( disabledPlan ) );
		}

		if ( engine::core::PresetLibrary::presetCount() == 0u ) {
			const std::filesystem::path presetsDir =
				engine::core::detail::discoverConfigRoot( configRegistry.rootOverride() ) / "Engine" / "Presets";
			std::error_code ec;
			if ( std::filesystem::is_directory( presetsDir, ec ) ) {
				auto disc = engine::core::PresetLibrary::discover( presetsDir );
				if ( !disc ) {
					return studioConfigErr<CompiledScenePlan>( "SceneRecipeCompiler",
															   std::move( disc ).error() );
				}
			}
		}

		std::optional<std::vector<engine::core::PresetManifest>> cachedAll{};
		return compileImpl( recipe, cfg, configRegistry.rootOverride(), [&]( std::string_view reqId ) {
			return resolveFromPresetLibrary( reqId, cachedAll );
		} );
	}

	// Compiles a SceneRecipe using an already-indexed PresetExplorer (O(1) lookup).
	[[nodiscard]] static StudioResult<CompiledScenePlan>
	compile( const SceneRecipe& recipe, const PresetExplorer& explorer,
			 engine::core::ConfigRegistry& configRegistry ) {
		auto cfgRes = SceneRecipeDslAndPresetExplorerConfig::loadDefaultConfig( configRegistry );
		if ( !cfgRes ) {
			return studioConfigErr<CompiledScenePlan>( "SceneRecipeCompiler", std::move( cfgRes ).error() );
		}
		return compileWithConfig( recipe, explorer, *cfgRes.value(), configRegistry.rootOverride() );
	}

	// Direct-config compile entry point (strictly 0 heap allocations when `!cfg.enabled`).
	[[nodiscard]] static StudioResult<CompiledScenePlan>
	compileWithConfig( const SceneRecipe& recipe, const PresetExplorer& explorer,
					   const SceneRecipeDslAndPresetExplorerConfig& cfg,
					   const std::filesystem::path& configRootOverride = {} ) {
		if ( !cfg.enabled ) {
			CompiledScenePlan disabledPlan{};
			disabledPlan.disabled = true;
			return studioOk<CompiledScenePlan>( std::move( disabledPlan ) );
		}
		return compileImpl(
			recipe, cfg, configRootOverride,
			[&]( std::string_view reqId ) -> StudioResult<ResolvedPresetCandidate> {
				auto found = explorer.resolvePreset( reqId );
				if ( !found ) {
					return studioErr<ResolvedPresetCandidate>( std::move( found ).error() );
				}
				return studioOk<ResolvedPresetCandidate>( ResolvedPresetCandidate{
					found.value()->manifest,
					found.value()->estimatedVramMiB,
				} );
			} );
	}

	// Atomically applies the compiled preset stack + merged config patches onto `configRegistry`.
	// Rolls back preset layers, override roots, and programmatic patches cleanly on any error.
	// Returns the number of applied layers (presets + config patches).
	[[nodiscard]] static StudioResult<size_t>
	applyToRegistry( const CompiledScenePlan& plan, engine::core::ConfigRegistry& configRegistry ) {
		if ( plan.disabled ) {
			return studioOk<size_t>( 0u );
		}

		// Pre-validate every patch JSON before mutating `configRegistry`.
		for ( const auto& patch : plan.mergedConfigPatches ) {
			auto doc = engine::core::parseConfigJson( patch.mergedJson, "<plan_patch:" + patch.moduleRelPath + ">" );
			if ( !doc ) {
				return studioConfigErr<size_t>( "SceneRecipeCompiler.applyToRegistry",
												std::move( doc ).error() );
			}
			if ( !doc.value().isObject() ) {
				return studioErr<size_t>( StudioError{
					StudioErrorCode::InvalidArgument,
					"SceneRecipeCompiler.applyToRegistry",
					"merged config patch for '" + patch.moduleRelPath + "' must be a JSON object",
				} );
			}
		}

		// Build native ConfigPresetLayer stack (preserves exact directory + catalog ordering).
		auto layers = std::make_shared<std::vector<engine::core::ConfigPresetLayer>>();
		layers->reserve( plan.resolvedManifests.size() );
		for ( const auto& m : plan.resolvedManifests ) {
			layers->push_back( engine::core::ConfigPresetLayer{
				m.id,
				engine::core::ConfigInput{
					m.manifestPath,
					m.inputFingerprint ? *m.inputFingerprint : std::string{},
				},
				m.catalogOverrides,
			} );
		}

		// Snapshot prior registry state for atomic rollback.
		const auto priorPresetLayers = configRegistry.presetLayers();
		const auto priorRoots = configRegistry.overrideSearchRoots();
		const auto priorProgrammatic = configRegistry.programmaticOverridesSnapshot();

		(void)configRegistry.replacePresetDefaults( std::move( layers ) );
		for ( const auto& patch : plan.mergedConfigPatches ) {
			configRegistry.setEngineOverrideJson( patch.moduleRelPath, patch.mergedJson );
		}

		const engine::core::ReloadAllSummary summary = configRegistry.reloadAllModified();
		if ( !summary.errors.empty() ) {
			(void)configRegistry.replacePresetDefaults( priorPresetLayers );
			configRegistry.replaceOverrides( priorRoots, priorProgrammatic );
			(void)configRegistry.reloadAllModified();
			return studioConfigErr<size_t>( "SceneRecipeCompiler.applyToRegistry", summary.errors.front() );
		}

		return studioOk<size_t>( plan.resolvedManifests.size() + plan.mergedConfigPatches.size() );
	}
};

} // namespace engine::api
