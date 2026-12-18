#pragma once

#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace engine::core {

// ============================================================================
// Curated Preset & Option Profile Library (engine::core::PresetLibrary)
//
// Zero-bloat, stackable preset orchestration layer built directly on top of
// Config.hpp's strict RFC 8259 parser and 4-layer deep-JSON override engine:
//
//   1. Every preset directory under `Engine/Presets/**` (at any nesting depth,
//      including `<Category>/<Name>` AND `Subsystems/<Domain>/<Name>`) holds a
//      `preset_manifest.json` alongside partial deep-JSON overlay files
//      (`<Subdir>/<module>_config.json`) overriding only targeted keys.
//   2. Presets work both via `ORRA_CONFIG_OVERRIDES=dir1:dir2` (zero C++ code)
//      and via 1-line C++ (`PresetLibrary::applyStack({...})`).
//   3. Strict schema auditing (`auditDirectorySchema`) guarantees every overlay
//      maps to a live `Engine/Config/**` base file, matches `schema_version`,
//      and contains zero unknown keys or mismatched value kinds.
//   4. Transactional apply/applyStack: any invalid preset ID, schema failure,
//      or reload failure rolls back `ConfigRegistry` cleanly to its prior state.
// ============================================================================

struct PresetLibraryConfig {
	uint32_t schemaVersion = 1u;
	std::string defaultPresetsRelativeDir = "Engine/Presets";
	std::string manifestFilename = "preset_manifest.json";
	uint32_t expectedManifestSchemaVersion = 1u;
	uint32_t maxDiscoveryDepth = 8u;
	uint32_t maxStackDepth = 32u;
	uint32_t maxPresetsDiscovered = 4096u;
	bool strictManifestFields = true;
	bool allowExtendedManifestKeys = true;
	bool auditSchemaOnApply = true;
	bool rollbackOnReloadError = true;
	bool allowNumericIntToDoubleWidening = true;

	[[nodiscard]] static ConfigResult<PresetLibraryConfig> fromConfig( const ConfigObject& obj,
																	   std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		PresetLibraryConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.defaultPresetsRelativeDir = r.requireString( "default_presets_relative_dir", false );
		cfg.manifestFilename = r.requireString( "manifest_filename", false );
		cfg.expectedManifestSchemaVersion = r.requireUint( "expected_manifest_schema_version", 1u, 1024u );
		cfg.maxDiscoveryDepth = r.requireUint( "max_discovery_depth", 1u, 64u );
		cfg.maxStackDepth = r.requireUint( "max_stack_depth", 1u, 1024u );
		cfg.maxPresetsDiscovered = r.requireUint( "max_presets_discovered", 1u, 1048576u );
		cfg.strictManifestFields = r.requireBool( "strict_manifest_fields" );
		cfg.allowExtendedManifestKeys = r.requireBool( "allow_extended_manifest_keys" );
		cfg.auditSchemaOnApply = r.requireBool( "audit_schema_on_apply" );
		cfg.rollbackOnReloadError = r.requireBool( "rollback_on_reload_error" );
		cfg.allowNumericIntToDoubleWidening = r.requireBool( "allow_numeric_int_to_double_widening" );
		if ( auto st = r.finishStrict(); !st )
			return configErr<PresetLibraryConfig>( std::move( st ).error() );
		return configOk<PresetLibraryConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static ConfigResult<const PresetLibraryConfig*>
	loadDefaultConfig( ConfigRegistry& registry ) {
		return registry.loadEngine<PresetLibraryConfig>( "Core/PresetLibrary" );
	}
};

using CatalogOverrideEntry = ConfigPresetModule;

using CatalogOverrideList = std::vector<CatalogOverrideEntry>;

struct PresetManifest {
	uint32_t schemaVersion = 1u;
	std::string id{};
	std::string category{};
	std::string title{};
	std::string summary{};
	uint32_t recommendedStackLayer = 0u;
	std::string recommendedStackLayerLabel{};
	std::vector<std::string> tags{};
	std::string targetHardware{};
	std::string memoryBudgetNote{};
	std::string frameBudgetNote{};
	std::vector<std::string> overriddenModules{};

	// Extended metadata & compact multi-preset catalog backing (zero-copy via shared_ptr).
	std::string domain{};
	std::string catalogId{};
	std::string cpuImpact{};
	std::string gpuImpact{};
	std::string memoryImpact{};
	std::string tradeoffNotes{};
	bool isCatalogPreset = false;
	std::shared_ptr<const CatalogOverrideList> catalogOverrides{};

	std::shared_ptr<const std::string> inputFingerprint{};

	// Populated on load from filesystem (not serialized in JSON).
	std::filesystem::path directory{};
	std::filesystem::path manifestPath{};

	[[nodiscard]] static std::string_view stackLayerName( uint32_t layer ) noexcept {
		switch ( layer ) {
			case 1u:
				return "Performance / Hardware";
			case 2u:
				return "Genre / Gameplay";
			case 3u:
				return "LookDev / Art Direction";
			case 4u:
				return "Authoring / Studio Workflow";
			case 5u:
				return "Subsystem Override";
			default:
				return "Custom";
		}
	}

	[[nodiscard]] static ConfigResult<PresetManifest> fromConfig( const ConfigObject& obj,
																  std::string_view filePath ) {
		return parseFromObject( obj, filePath, /*strictSchema=*/true, /*expectedSchemaVersion=*/1u,
								/*allowExtendedKeys=*/false );
	}

	[[nodiscard]] static ConfigResult<PresetManifest>
	parseFromObject( const ConfigObject& obj, std::string_view filePath, bool strictSchema,
					 uint32_t expectedSchemaVersion = 1u, bool allowExtendedKeys = true ) {
		if ( strictSchema ) {
			ConfigReader r( obj, filePath );
			PresetManifest out{};
			out.schemaVersion = r.requireSchemaVersion( expectedSchemaVersion );
			out.id = r.requireString( "id", false );
			out.category = r.requireString( "category", false );
			out.title = r.requireString( "title", false );
			out.summary = r.requireString( "summary", false );
			out.recommendedStackLayer = r.requireUint( "recommended_stack_layer", 0u, 100u );
			out.recommendedStackLayerLabel = std::string( stackLayerName( out.recommendedStackLayer ) );
			out.tags = r.requireStringVector( "tags", 0u, 64u, false );
			out.targetHardware = r.requireString( "target_hardware", false );
			out.memoryBudgetNote = r.requireString( "memory_budget_note", false );
			out.frameBudgetNote = r.requireString( "frame_budget_note", false );
			out.overriddenModules = r.requireStringVector( "overridden_modules", 1u, 512u, false );
			if ( auto st = r.finishStrict(); !st )
				return configErr<PresetManifest>( std::move( st ).error() );
			return configOk<PresetManifest>( std::move( out ) );
		}

		// Forward-compatible parser for heterogeneous preset trees (e.g. Subsystems/**):
		// still enforces strict RFC 8259 types on every recognized key, schema_version equality
		// when present, and required core identity fields (`id`, `category`, `title`, `summary`).
		PresetManifest out{};
		out.schemaVersion = expectedSchemaVersion;

		auto makeErr = [&]( ConfigErrorCode code, std::string keyPath, const ConfigValue* val,
							std::string msg ) -> ConfigError {
			return ConfigError{
				code,
				std::string( filePath ),
				std::move( keyPath ),
				val ? val->line() : 0u,
				val ? val->column() : 0u,
				std::move( msg ),
			};
		};

		if ( const ConfigValue* sv = obj.find( "schema_version" ) ) {
			if ( !sv->isInt() ) {
				return configErr<PresetManifest>( makeErr( ConfigErrorCode::TypeMismatch, "schema_version", sv,
														   "expected integer schema_version" ) );
			}
			const int64_t raw = sv->asInt();
			if ( raw < 0 || static_cast<uint64_t>( raw ) != static_cast<uint64_t>( expectedSchemaVersion ) ) {
				return configErr<PresetManifest>(
					makeErr( ConfigErrorCode::SchemaVersionMismatch, "schema_version", sv,
							 "expected schema_version " + std::to_string( expectedSchemaVersion ) + ", got " +
								 std::to_string( raw ) ) );
			}
			out.schemaVersion = expectedSchemaVersion;
		}

		auto readReqString = [&]( std::string_view key, std::string& dst ) -> ConfigResult<engine::fx::Unit> {
			const ConfigValue* v = obj.find( key );
			if ( v == nullptr ) {
				return configErr<engine::fx::Unit>( makeErr( ConfigErrorCode::MissingRequiredKey,
															 std::string( key ), nullptr,
															 "missing required key" ) );
			}
			if ( !v->isString() ) {
				return configErr<engine::fx::Unit>(
					makeErr( ConfigErrorCode::TypeMismatch, std::string( key ), v,
							 "expected string, got " + std::string( configValueKindName( v->kind() ) ) ) );
			}
			if ( v->asString().empty() ) {
				return configErr<engine::fx::Unit>( makeErr(
					ConfigErrorCode::RangeViolation, std::string( key ), v, "string must not be empty" ) );
			}
			dst = v->asString();
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		};

		auto readOptString = [&]( std::string_view key, std::string& dst ) -> ConfigResult<engine::fx::Unit> {
			const ConfigValue* v = obj.find( key );
			if ( v == nullptr )
				return configOk<engine::fx::Unit>( engine::fx::Unit{} );
			if ( !v->isString() ) {
				return configErr<engine::fx::Unit>(
					makeErr( ConfigErrorCode::TypeMismatch, std::string( key ), v,
							 "expected string, got " + std::string( configValueKindName( v->kind() ) ) ) );
			}
			dst = v->asString();
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		};

		auto readOptStringVec = [&]( std::string_view key,
									 std::vector<std::string>& dst ) -> ConfigResult<engine::fx::Unit> {
			const ConfigValue* v = obj.find( key );
			if ( v == nullptr )
				return configOk<engine::fx::Unit>( engine::fx::Unit{} );
			if ( !v->isArray() ) {
				return configErr<engine::fx::Unit>( makeErr(
					ConfigErrorCode::TypeMismatch, std::string( key ), v,
					"expected string array, got " + std::string( configValueKindName( v->kind() ) ) ) );
			}
			const ConfigArray& arr = v->asArray();
			dst.clear();
			dst.reserve( arr.size() );
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				const ConfigValue& item = arr[i];
				if ( !item.isString() ) {
					return configErr<engine::fx::Unit>( makeErr( ConfigErrorCode::TypeMismatch,
																 detail::joinConfigIndexPath( key, i ), &item,
																 "expected string element in array" ) );
				}
				if ( item.asString().empty() ) {
					return configErr<engine::fx::Unit>( makeErr( ConfigErrorCode::RangeViolation,
																 detail::joinConfigIndexPath( key, i ), &item,
																 "string array element must not be empty" ) );
				}
				dst.push_back( item.asString() );
			}
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		};

		if ( auto st = readReqString( "id", out.id ); !st )
			return configErr<PresetManifest>( std::move( st ).error() );
		if ( auto st = readReqString( "category", out.category ); !st )
			return configErr<PresetManifest>( std::move( st ).error() );
		if ( auto st = readReqString( "title", out.title ); !st )
			return configErr<PresetManifest>( std::move( st ).error() );
		if ( auto st = readReqString( "summary", out.summary ); !st )
			return configErr<PresetManifest>( std::move( st ).error() );

		if ( const ConfigValue* lv = obj.find( "recommended_stack_layer" ) ) {
			if ( lv->isInt() ) {
				const int64_t raw = lv->asInt();
				if ( raw < 0 || raw > 100 ) {
					return configErr<PresetManifest>( makeErr( ConfigErrorCode::RangeViolation,
															   "recommended_stack_layer", lv,
															   "value out of allowed range [0, 100]" ) );
				}
				out.recommendedStackLayer = static_cast<uint32_t>( raw );
				out.recommendedStackLayerLabel = std::string( stackLayerName( out.recommendedStackLayer ) );
			} else if ( lv->isString() ) {
				out.recommendedStackLayerLabel = lv->asString();
				std::string lower = lv->asString();
				for ( char& ch : lower )
					ch = static_cast<char>( std::tolower( static_cast<unsigned char>( ch ) ) );
				if ( lower.find( "perf" ) != std::string::npos || lower.find( "hard" ) != std::string::npos )
					out.recommendedStackLayer = 1u;
				else if ( lower.find( "genre" ) != std::string::npos )
					out.recommendedStackLayer = 2u;
				else if ( lower.find( "look" ) != std::string::npos )
					out.recommendedStackLayer = 3u;
				else if ( lower.find( "author" ) != std::string::npos )
					out.recommendedStackLayer = 4u;
				else
					out.recommendedStackLayer = 5u;
			} else {
				return configErr<PresetManifest>(
					makeErr( ConfigErrorCode::TypeMismatch, "recommended_stack_layer", lv,
							 "expected integer or string for recommended_stack_layer" ) );
			}
		} else {
			out.recommendedStackLayer = 5u;
			out.recommendedStackLayerLabel = std::string( stackLayerName( 5u ) );
		}

		if ( auto st = readOptStringVec( "tags", out.tags ); !st )
			return configErr<PresetManifest>( std::move( st ).error() );
		if ( auto st = readOptString( "domain", out.domain ); !st )
			return configErr<PresetManifest>( std::move( st ).error() );
		if ( auto st = readOptString( "target_hardware", out.targetHardware ); !st )
			return configErr<PresetManifest>( std::move( st ).error() );
		if ( auto st = readOptString( "memory_budget_note", out.memoryBudgetNote ); !st )
			return configErr<PresetManifest>( std::move( st ).error() );
		if ( auto st = readOptString( "frame_budget_note", out.frameBudgetNote ); !st )
			return configErr<PresetManifest>( std::move( st ).error() );
		if ( auto st = readOptStringVec( "overridden_modules", out.overriddenModules ); !st )
			return configErr<PresetManifest>( std::move( st ).error() );
		if ( const ConfigValue* tv = obj.find( "tradeoffs" ) ) {
			if ( !tv->isObject() ) {
				return configErr<PresetManifest>(
					makeErr( ConfigErrorCode::TypeMismatch, "tradeoffs", tv,
							 "expected object for tradeoffs, got " +
								 std::string( configValueKindName( tv->kind() ) ) ) );
			}
			const ConfigObject& tr = tv->asObject();
			auto readTrStr = [&]( std::string_view k, std::string& dst ) -> ConfigResult<engine::fx::Unit> {
				const ConfigValue* v = tr.find( k );
				if ( v == nullptr )
					return configOk<engine::fx::Unit>( engine::fx::Unit{} );
				if ( !v->isString() ) {
					return configErr<engine::fx::Unit>(
						makeErr( ConfigErrorCode::TypeMismatch, detail::joinConfigKeyPath( "tradeoffs", k ), v,
								 "expected string, got " + std::string( configValueKindName( v->kind() ) ) ) );
				}
				dst = v->asString();
				return configOk<engine::fx::Unit>( engine::fx::Unit{} );
			};
			if ( auto st = readTrStr( "cpu_impact", out.cpuImpact ); !st )
				return configErr<PresetManifest>( std::move( st ).error() );
			if ( auto st = readTrStr( "gpu_impact", out.gpuImpact ); !st )
				return configErr<PresetManifest>( std::move( st ).error() );
			if ( auto st = readTrStr( "memory_impact", out.memoryImpact ); !st )
				return configErr<PresetManifest>( std::move( st ).error() );
			if ( auto st = readTrStr( "notes", out.tradeoffNotes ); !st )
				return configErr<PresetManifest>( std::move( st ).error() );
		}

		if ( !allowExtendedKeys ) {
			static constexpr std::array<std::string_view, 11> kKnownKeys = {
				"schema_version",
				"id",
				"category",
				"title",
				"summary",
				"recommended_stack_layer",
				"tags",
				"target_hardware",
				"memory_budget_note",
				"frame_budget_note",
				"overridden_modules",
			};
			for ( size_t i = 0u; i < obj.size(); ++i ) {
				const ConfigMember& m = obj.memberAt( i );
				const bool known = std::find( kKnownKeys.begin(), kKnownKeys.end(), m.key ) != kKnownKeys.end();
				if ( !known ) {
					return configErr<PresetManifest>( ConfigError{
						ConfigErrorCode::UnknownKey,
						std::string( filePath ),
						m.key,
						m.keyLine,
						m.keyColumn,
						"unexpected/unknown preset manifest key '" + m.key + "'",
					} );
				}
			}
		}

		return configOk<PresetManifest>( std::move( out ) );
	}
};

struct SchemaAuditReport {
	std::filesystem::path presetDir{};
	size_t overlayFilesAudited = 0u;
	size_t leafKeysValidated = 0u;
	std::vector<std::string> auditedModules{};
};

struct CatalogAuditReport {
	std::filesystem::path catalogPath{};
	std::string catalogId{};
	size_t presetsAudited = 0u;
	size_t overlaysAudited = 0u;
	size_t leafKeysValidated = 0u;
};

namespace detail {

[[nodiscard]] inline bool isOverlayKindCompatible( ConfigValueKind baseKind, ConfigValueKind overlayKind,
												   bool allowIntToDoubleWidening ) noexcept {
	if ( baseKind == overlayKind )
		return true;
	if ( allowIntToDoubleWidening && baseKind == ConfigValueKind::Double &&
		 overlayKind == ConfigValueKind::Int )
		return true;
	return false;
}

[[nodiscard]] inline ConfigResult<size_t> auditOverlayObjectSubset( const ConfigObject& baseObj,
																	const ConfigObject& overlayObj,
																	std::string_view overlayFilePath,
																	std::string_view prefixPath, uint32_t depth,
																	bool allowIntToDoubleWidening ) {
	if ( depth > kMaxConfigJsonDepth ) {
		return configErr<size_t>( ConfigError{
			ConfigErrorCode::ParseError,
			std::string( overlayFilePath ),
			std::string( prefixPath ),
			0u,
			0u,
			"overlay JSON nesting exceeds maximum allowed depth",
		} );
	}

	size_t validatedLeaves = 0u;
	for ( size_t i = 0u; i < overlayObj.size(); ++i ) {
		const ConfigMember& om = overlayObj.memberAt( i );
		const std::string childPath = joinConfigKeyPath( prefixPath, om.key );

		if ( depth == 0u && om.key == "schema_version" ) {
			if ( !om.value.isInt() ) {
				return configErr<size_t>( ConfigError{
					ConfigErrorCode::TypeMismatch,
					std::string( overlayFilePath ),
					childPath,
					om.value.line(),
					om.value.column(),
					"expected integer schema_version in overlay, got " +
						std::string( configValueKindName( om.value.kind() ) ),
				} );
			}
			const ConfigValue* baseVer = baseObj.find( "schema_version" );
			if ( baseVer == nullptr || !baseVer->isInt() ) {
				return configErr<size_t>( ConfigError{
					ConfigErrorCode::SchemaVersionMismatch,
					std::string( overlayFilePath ),
					childPath,
					om.value.line(),
					om.value.column(),
					"base config does not define an integer schema_version",
				} );
			}
			if ( baseVer->asInt() != om.value.asInt() ) {
				return configErr<size_t>( ConfigError{
					ConfigErrorCode::SchemaVersionMismatch,
					std::string( overlayFilePath ),
					childPath,
					om.value.line(),
					om.value.column(),
					"overlay schema_version " + std::to_string( om.value.asInt() ) +
						" does not match base schema_version " + std::to_string( baseVer->asInt() ),
				} );
			}
			++validatedLeaves;
			continue;
		}

		const ConfigValue* baseVal = baseObj.find( om.key );
		if ( baseVal == nullptr ) {
			return configErr<size_t>( ConfigError{
				ConfigErrorCode::UnknownKey,
				std::string( overlayFilePath ),
				childPath,
				om.keyLine,
				om.keyColumn,
				"overlay key '" + childPath + "' does not exist in corresponding base Engine/Config file",
			} );
		}

		if ( baseVal->isObject() ) {
			if ( !om.value.isObject() ) {
				return configErr<size_t>( ConfigError{
					ConfigErrorCode::TypeMismatch,
					std::string( overlayFilePath ),
					childPath,
					om.value.line(),
					om.value.column(),
					"expected object to match base config, got " +
						std::string( configValueKindName( om.value.kind() ) ),
				} );
			}
			auto subCount = auditOverlayObjectSubset( baseVal->asObject(), om.value.asObject(), overlayFilePath,
													  childPath, depth + 1u, allowIntToDoubleWidening );
			if ( !subCount )
				return subCount;
			validatedLeaves += subCount.value();
			continue;
		}

		if ( !isOverlayKindCompatible( baseVal->kind(), om.value.kind(), allowIntToDoubleWidening ) ) {
			return configErr<size_t>( ConfigError{
				ConfigErrorCode::TypeMismatch,
				std::string( overlayFilePath ),
				childPath,
				om.value.line(),
				om.value.column(),
				"expected " + std::string( configValueKindName( baseVal->kind() ) ) +
					" to match base config, got " + std::string( configValueKindName( om.value.kind() ) ),
			} );
		}

		if ( baseVal->isArray() && om.value.isArray() ) {
			const ConfigArray& baseArr = baseVal->asArray();
			const ConfigArray& ovArr = om.value.asArray();
			if ( !baseArr.empty() && !ovArr.empty() ) {
				const ConfigValueKind elemBaseKind = baseArr[0u].kind();
				bool homogeneousBase = true;
				for ( size_t bi = 1u; bi < baseArr.size(); ++bi ) {
					if ( !isOverlayKindCompatible( elemBaseKind, baseArr[bi].kind(), true ) &&
						 !isOverlayKindCompatible( baseArr[bi].kind(), elemBaseKind, true ) ) {
						homogeneousBase = false;
						break;
					}
				}
				if ( homogeneousBase ) {
					const ConfigValueKind refKind =
						( elemBaseKind == ConfigValueKind::Int || elemBaseKind == ConfigValueKind::Double )
							? ( [&]() {
								  for ( size_t bi = 0u; bi < baseArr.size(); ++bi ) {
									  if ( baseArr[bi].isDouble() )
										  return ConfigValueKind::Double;
								  }
								  return ConfigValueKind::Int;
							  }() )
							: elemBaseKind;

					for ( size_t oi = 0u; oi < ovArr.size(); ++oi ) {
						const ConfigValue& ovElem = ovArr[oi];
						if ( !isOverlayKindCompatible( refKind, ovElem.kind(), allowIntToDoubleWidening ) ) {
							return configErr<size_t>( ConfigError{
								ConfigErrorCode::TypeMismatch,
								std::string( overlayFilePath ),
								joinConfigIndexPath( childPath, oi ),
								ovElem.line(),
								ovElem.column(),
								"array element type mismatch: expected " +
									std::string( configValueKindName( refKind ) ) + ", got " +
									std::string( configValueKindName( ovElem.kind() ) ),
							} );
						}
					}
				}
			}
		}

		++validatedLeaves;
	}
	return configOk<size_t>( validatedLeaves );
}

[[nodiscard]] inline std::filesystem::path
normalizeOverlayRelativeModulePath( const std::filesystem::path& rel ) {
	const std::string gen = rel.generic_string();
	if ( gen.size() > 14u && gen.substr( 0u, 14u ) == "Engine/Config/" )
		return std::filesystem::path( gen.substr( 14u ) );
	if ( gen.size() > 7u && gen.substr( 0u, 7u ) == "Engine/" )
		return std::filesystem::path( gen.substr( 7u ) );
	return rel;
}

[[nodiscard]] inline bool hasSuffix( std::string_view str, std::string_view suffix ) noexcept {
	return str.size() >= suffix.size() && str.substr( str.size() - suffix.size() ) == suffix;
}

inline constexpr std::string_view kCatalogFileSuffix = ".preset_catalog.json";

inline void appendJsonEscapedString( std::string& out, std::string_view str ) {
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
					out.push_back( kHex[( ch >> 4 ) & 0x0Fu] );
					out.push_back( kHex[ch & 0x0Fu] );
				} else {
					out.push_back( static_cast<char>( ch ) );
				}
				break;
		}
	}
	out.push_back( '"' );
}

[[nodiscard]] inline ConfigResult<engine::fx::Unit>
serializeConfigValueInto( std::string& out, const ConfigValue& val, uint32_t depth ) {
	if ( depth > kMaxConfigJsonDepth ) {
		return configErr<engine::fx::Unit>( ConfigError{
			ConfigErrorCode::ParseError,
			{},
			{},
			val.line(),
			val.column(),
			"config JSON serialization depth exceeds maximum allowed depth",
		} );
	}
	switch ( val.kind() ) {
		case ConfigValueKind::Null:
			out.append( "null" );
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		case ConfigValueKind::Bool:
			out.append( val.asBool() ? "true" : "false" );
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		case ConfigValueKind::Int: {
			std::array<char, 32> buf{};
			auto [ptr, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), val.asInt() );
			if ( ec != std::errc{} ) {
				return configErr<engine::fx::Unit>( ConfigError{ ConfigErrorCode::ParseError,
																 {},
																 {},
																 val.line(),
																 val.column(),
																 "failed to serialize integer config value" } );
			}
			out.append( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		case ConfigValueKind::Double: {
			const double d = val.asNumber();
			if ( !std::isfinite( d ) ) {
				return configErr<engine::fx::Unit>(
					ConfigError{ ConfigErrorCode::ParseError,
								 {},
								 {},
								 val.line(),
								 val.column(),
								 "cannot serialize non-finite floating-point value to RFC 8259 JSON" } );
			}
			std::array<char, 64> buf{};
			auto [ptr, ec] =
				std::to_chars( buf.data(), buf.data() + buf.size(), d, std::chars_format::general );
			if ( ec != std::errc{} ) {
				return configErr<engine::fx::Unit>(
					ConfigError{ ConfigErrorCode::ParseError,
								 {},
								 {},
								 val.line(),
								 val.column(),
								 "failed to serialize floating-point config value" } );
			}
			const std::string_view tok( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
			out.append( tok );
			if ( tok.find_first_of( ".eE" ) == std::string_view::npos )
				out.append( ".0" );
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		case ConfigValueKind::String:
			appendJsonEscapedString( out, val.asString() );
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		case ConfigValueKind::Array: {
			const ConfigArray& arr = val.asArray();
			out.push_back( '[' );
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				if ( i > 0u )
					out.push_back( ',' );
				if ( auto st = serializeConfigValueInto( out, arr[i], depth + 1u ); !st )
					return st;
			}
			out.push_back( ']' );
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		case ConfigValueKind::Object: {
			const ConfigObject& obj = val.asObject();
			out.push_back( '{' );
			for ( size_t i = 0u; i < obj.size(); ++i ) {
				if ( i > 0u )
					out.push_back( ',' );
				const ConfigMember& m = obj.memberAt( i );
				appendJsonEscapedString( out, m.key );
				out.push_back( ':' );
				if ( auto st = serializeConfigValueInto( out, m.value, depth + 1u ); !st )
					return st;
			}
			out.push_back( '}' );
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
	}
	return configOk<engine::fx::Unit>( engine::fx::Unit{} );
}

[[nodiscard]] inline ConfigResult<std::string> serializeConfigObjectToJson( const ConfigObject& obj ) {
	std::string out;
	out.reserve( 256u );
	out.push_back( '{' );
	for ( size_t i = 0u; i < obj.size(); ++i ) {
		if ( i > 0u )
			out.push_back( ',' );
		const ConfigMember& m = obj.memberAt( i );
		appendJsonEscapedString( out, m.key );
		out.push_back( ':' );
		if ( auto st = serializeConfigValueInto( out, m.value, 1u ); !st )
			return configErr<std::string>( std::move( st ).error() );
	}
	out.push_back( '}' );
	return configOk<std::string>( std::move( out ) );
}

struct BaseConfigCache {
	std::vector<std::pair<std::string, ConfigValue>> entries{};
	FlatHashMap<uint64_t, uint32_t> buckets{};
	std::vector<uint32_t> nextInBucket{};

	[[nodiscard]] ConfigResult<const ConfigObject*>
	loadBaseObject( const std::filesystem::path& baseEngineConfigDir, std::string_view moduleRel,
					std::string_view sourceRef ) {
		const uint64_t h = hashConfigKey64( moduleRel );
		if ( const uint32_t* head = buckets.findPtr( h ) ) {
			uint32_t idx = *head;
			while ( idx != kInvalidConfigSlot ) {
				if ( entries[idx].first == moduleRel )
					return configOk<const ConfigObject*>( &entries[idx].second.asObject() );
				idx = nextInBucket[idx];
			}
		}

		const std::filesystem::path basePath = baseEngineConfigDir / std::filesystem::path( moduleRel );
		std::error_code ec;
		if ( !std::filesystem::exists( basePath, ec ) || !std::filesystem::is_regular_file( basePath, ec ) ) {
			return configErr<const ConfigObject*>( ConfigError{
				ConfigErrorCode::FileNotFound,
				std::string( sourceRef ),
				std::string( moduleRel ),
				0u,
				0u,
				"overlay does not map to any base config under " + baseEngineConfigDir.string() +
					" (expected " + basePath.string() + ")",
			} );
		}

		auto baseDoc = parseConfigFile( basePath );
		if ( !baseDoc )
			return configErr<const ConfigObject*>( std::move( baseDoc ).error() );
		if ( !baseDoc.value().isObject() ) {
			return configErr<const ConfigObject*>( ConfigError{
				ConfigErrorCode::TypeMismatch,
				basePath.string(),
				{},
				baseDoc.value().line(),
				baseDoc.value().column(),
				"base config root JSON value must be an object",
			} );
		}

		const uint32_t newIdx = static_cast<uint32_t>( entries.size() );
		uint32_t prevHead = kInvalidConfigSlot;
		if ( const uint32_t* existingHead = buckets.findPtr( h ) )
			prevHead = *existingHead;
		entries.emplace_back( std::string( moduleRel ), std::move( baseDoc ).value() );
		nextInBucket.push_back( prevHead );
		buckets.insert_or_assign( h, newIdx );
		return configOk<const ConfigObject*>( &entries[newIdx].second.asObject() );
	}
};

[[nodiscard]] inline std::vector<std::filesystem::path>
findDirectoryOverlayFilesForModule( const std::filesystem::path& presetDir, std::string_view moduleRel ) {
	std::vector<std::filesystem::path> matches;
	const std::filesystem::path rel( moduleRel );
	const std::array<std::filesystem::path, 3> candidates = {
		presetDir / rel,
		presetDir / "Engine" / rel,
		presetDir / "Engine" / "Config" / rel,
	};
	for ( const auto& cand : candidates ) {
		std::error_code ec;
		if ( std::filesystem::exists( cand, ec ) && !ec && std::filesystem::is_regular_file( cand, ec ) && !ec )
			matches.push_back( cand );
	}
	return matches;
}

} // namespace detail

// ============================================================================
// PresetLibrary: Discovery, Schema Auditing & Stackable Override Orchestration
// ============================================================================

class PresetLibrary {
	struct RegistryPatchSnapshot {
		std::vector<std::pair<std::string, std::string>> enginePatches{};
		uint64_t lastGeneration = 0u;
	};

	struct State {
		mutable std::mutex mutex{};
		PresetLibraryConfig config{};
		std::filesystem::path presetsRoot{};
		std::vector<PresetManifest> presets{};
		FlatHashMap<uint64_t, uint32_t> idBuckets{};
		std::vector<uint32_t> idNext{};
		bool discovered = false;
		ConfigRegistry* boundRegistry = nullptr;
		std::vector<std::string> activeStack{};
		std::vector<std::pair<uint64_t, RegistryPatchSnapshot>> registrySnapshots{};
	};

	static void onRegistryDestroyed( uint64_t instanceId ) noexcept {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		for ( auto it = s.registrySnapshots.begin(); it != s.registrySnapshots.end(); ++it ) {
			if ( it->first == instanceId ) {
				s.registrySnapshots.erase( it );
				return;
			}
		}
	}

	static State& state() {
		alignas( State ) static std::byte storage[sizeof( State )];
		static State* const ptr = []() {
			State* s = ::new ( static_cast<void*>( storage ) ) State();
			ConfigRegistry::registerDestroyHook( &onRegistryDestroyed );
			return s;
		}();
		return *ptr;
	}

	static ConfigRegistry& internalDefaultRegistry() {
		static ConfigRegistry reg{};
		return reg;
	}

	static void rebuildIdIndexUnlocked( State& s ) {
		s.idBuckets.clear();
		s.idNext.assign( s.presets.size(), kInvalidConfigSlot );
		for ( size_t i = 0u; i < s.presets.size(); ++i ) {
			const uint64_t h = detail::hashConfigKey64( s.presets[i].id );
			uint32_t prevHead = kInvalidConfigSlot;
			if ( const uint32_t* head = s.idBuckets.findPtr( h ) )
				prevHead = *head;
			s.idNext[i] = prevHead;
			s.idBuckets.insert_or_assign( h, static_cast<uint32_t>( i ) );
		}
	}

	[[nodiscard]] static const PresetManifest* findUnlocked( const State& s,
															 std::string_view presetId ) noexcept {
		const uint64_t h = detail::hashConfigKey64( presetId );
		const uint32_t* head = s.idBuckets.findPtr( h );
		if ( head == nullptr )
			return nullptr;
		uint32_t idx = *head;
		while ( idx != kInvalidConfigSlot ) {
			if ( s.presets[idx].id == presetId )
				return &s.presets[idx];
			idx = s.idNext[idx];
		}
		return nullptr;
	}

	static void ensureDiscoveredUnlocked( State& s ) {
		if ( s.discovered )
			return;
		const std::filesystem::path root =
			detail::discoverConfigRoot( {} ) / s.config.defaultPresetsRelativeDir;
		auto res = discoverIntoVector( root, s.config );
		if ( res ) {
			s.presetsRoot = root;
			s.presets = std::move( res ).value();
			rebuildIdIndexUnlocked( s );
			s.discovered = true;
		}
	}

	[[nodiscard]] static std::vector<std::pair<std::string, std::string>>
	snapshotRegistryPatches( const ConfigRegistry& registry ) {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		const uint64_t regId = registry.instanceId();
		for ( auto it = s.registrySnapshots.begin(); it != s.registrySnapshots.end(); ++it ) {
			if ( it->first == regId ) {
				return it->second.enginePatches;
			}
		}
		return {};
	}

	static void storeRegistryPatches( const ConfigRegistry& registry,
									  std::vector<std::pair<std::string, std::string>> patches ) {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		const uint64_t regId = registry.instanceId();
		const uint64_t gen = registry.generation();
		for ( auto& [id, snap] : s.registrySnapshots ) {
			if ( id == regId ) {
				snap.enginePatches = std::move( patches );
				snap.lastGeneration = gen;
				return;
			}
		}
		s.registrySnapshots.emplace_back( regId, RegistryPatchSnapshot{ std::move( patches ), gen } );
	}

	static void eraseRegistryPatches( const ConfigRegistry& registry ) {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		const uint64_t regId = registry.instanceId();
		for ( auto it = s.registrySnapshots.begin(); it != s.registrySnapshots.end(); ++it ) {
			if ( it->first == regId ) {
				s.registrySnapshots.erase( it );
				return;
			}
		}
	}

	[[nodiscard]] static ConfigResult<uint32_t> parseStackLayerValue( const ConfigValue& lv,
																	  std::string_view filePath,
																	  std::string_view keyPath,
																	  std::string& outLabel ) {
		if ( lv.isInt() ) {
			const int64_t raw = lv.asInt();
			if ( raw < 0 || raw > 100 ) {
				return configErr<uint32_t>( ConfigError{
					ConfigErrorCode::RangeViolation,
					std::string( filePath ),
					std::string( keyPath ),
					lv.line(),
					lv.column(),
					"recommended_stack_layer out of allowed range [0, 100]",
				} );
			}
			const uint32_t layer = static_cast<uint32_t>( raw );
			outLabel = std::string( PresetManifest::stackLayerName( layer ) );
			return configOk<uint32_t>( layer );
		}
		if ( lv.isString() ) {
			if ( lv.asString().empty() ) {
				return configErr<uint32_t>( ConfigError{
					ConfigErrorCode::RangeViolation,
					std::string( filePath ),
					std::string( keyPath ),
					lv.line(),
					lv.column(),
					"recommended_stack_layer string must not be empty",
				} );
			}
			outLabel = lv.asString();
			std::string lower = lv.asString();
			for ( char& ch : lower )
				ch = static_cast<char>( std::tolower( static_cast<unsigned char>( ch ) ) );
			if ( lower.find( "perf" ) != std::string::npos || lower.find( "hard" ) != std::string::npos )
				return configOk<uint32_t>( 1u );
			if ( lower.find( "genre" ) != std::string::npos )
				return configOk<uint32_t>( 2u );
			if ( lower.find( "look" ) != std::string::npos )
				return configOk<uint32_t>( 3u );
			if ( lower.find( "author" ) != std::string::npos )
				return configOk<uint32_t>( 4u );
			return configOk<uint32_t>( 5u );
		}
		return configErr<uint32_t>( ConfigError{
			ConfigErrorCode::TypeMismatch,
			std::string( filePath ),
			std::string( keyPath ),
			lv.line(),
			lv.column(),
			"expected integer or string for recommended_stack_layer",
		} );
	}

	static ConfigResult<std::vector<PresetManifest>>
	discoverIntoVector( const std::filesystem::path& rootDir, const PresetLibraryConfig& cfg,
						ConfigFingerprint identify = nullptr ) {
		std::error_code ec;
		if ( !std::filesystem::exists( rootDir, ec ) || !std::filesystem::is_directory( rootDir, ec ) ) {
			return configErr<std::vector<PresetManifest>>( ConfigError{
				ConfigErrorCode::FileNotFound,
				rootDir.string(),
				{},
				0u,
				0u,
				"preset library root directory does not exist",
			} );
		}

		std::vector<std::filesystem::path> manifestPaths;
		std::vector<std::filesystem::path> catalogPaths;
		auto walkDir = [&]( auto&& self, const std::filesystem::path& dir,
							uint32_t depth ) -> ConfigResult<engine::fx::Unit> {
			if ( depth > cfg.maxDiscoveryDepth )
				return configOk<engine::fx::Unit>( engine::fx::Unit{} );

			std::vector<std::filesystem::directory_entry> entries;
			std::error_code itEc;
			for ( std::filesystem::directory_iterator it( dir, itEc );
				  !itEc && it != std::filesystem::directory_iterator(); it.increment( itEc ) ) {
				entries.push_back( *it );
			}
			if ( itEc ) {
				return configErr<engine::fx::Unit>( ConfigError{
					ConfigErrorCode::ReadError,
					dir.string(),
					{},
					0u,
					0u,
					"failed to iterate preset directory: " + itEc.message(),
				} );
			}

			std::sort(
				entries.begin(), entries.end(),
				[]( const std::filesystem::directory_entry& a, const std::filesystem::directory_entry& b ) {
					return a.path().filename().generic_string() < b.path().filename().generic_string();
				} );

			for ( const auto& entry : entries ) {
				const std::string name = entry.path().filename().generic_string();
				if ( name.empty() || name[0] == '.' )
					continue;
				std::error_code entryEc;
				if ( entry.is_regular_file( entryEc ) && !entryEc ) {
					if ( name == cfg.manifestFilename ) {
						manifestPaths.push_back( entry.path() );
						if ( manifestPaths.size() > cfg.maxPresetsDiscovered ) {
							return configErr<engine::fx::Unit>( ConfigError{
								ConfigErrorCode::RangeViolation,
								entry.path().string(),
								"max_presets_discovered",
								0u,
								0u,
								"discovered preset count exceeds max_presets_discovered (" +
									std::to_string( cfg.maxPresetsDiscovered ) + ")",
							} );
						}
					} else if ( detail::hasSuffix( name, detail::kCatalogFileSuffix ) ) {
						catalogPaths.push_back( entry.path() );
					}
				} else if ( entry.is_directory( entryEc ) && !entryEc ) {
					auto sub = self( self, entry.path(), depth + 1u );
					if ( !sub )
						return sub;
				}
			}
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		};

		if ( auto walkRes = walkDir( walkDir, rootDir, 0u ); !walkRes )
			return configErr<std::vector<PresetManifest>>( std::move( walkRes ).error() );

		// Parse catalog bundles in parallel across up to 4 worker threads when multiple
		// independent catalogs exist, then merge in strict deterministic sorted path order.
		std::vector<std::optional<ConfigResult<std::vector<PresetManifest>>>> parsedCatalogs(
			catalogPaths.size() );
		if ( catalogPaths.size() >= 2u ) {
			const size_t numWorkers = std::min<size_t>( catalogPaths.size(), 4u );
			std::atomic<size_t> nextIdx{ 0u };
			std::vector<std::thread> workers;
			workers.reserve( numWorkers );
			struct ThreadJoinGuard {
				std::vector<std::thread>& list;
				~ThreadJoinGuard() noexcept {
					for ( auto& th : list ) {
						if ( th.joinable() )
							th.join();
					}
				}
			} joinGuard{ workers };
			for ( size_t w = 0u; w < numWorkers; ++w ) {
				workers.emplace_back( [&]() {
					while ( true ) {
						const size_t ci = nextIdx.fetch_add( 1u, std::memory_order_relaxed );
						if ( ci >= catalogPaths.size() )
							break;
						parsedCatalogs[ci].emplace( parseCatalogFile( catalogPaths[ci], cfg, identify ) );
					}
				} );
			}
		} else if ( catalogPaths.size() == 1u ) {
			parsedCatalogs[0u].emplace( parseCatalogFile( catalogPaths[0u], cfg, identify ) );
		}

		size_t totalEstimated = manifestPaths.size();
		for ( size_t ci = 0u; ci < parsedCatalogs.size(); ++ci ) {
			auto& slot = parsedCatalogs[ci];
			if ( !slot.has_value() || !*slot )
				return configErr<std::vector<PresetManifest>>( std::move( *slot ).error() );
			totalEstimated += slot->value().size();
		}

		std::vector<PresetManifest> out;
		out.reserve( totalEstimated );
		FlatHashMap<uint64_t, uint32_t> seenBuckets;
		std::vector<uint32_t> seenNext;
		seenNext.reserve( totalEstimated );

		auto registerUnique = [&]( PresetManifest manifest ) -> ConfigResult<engine::fx::Unit> {
			if ( out.size() >= cfg.maxPresetsDiscovered ) {
				return configErr<engine::fx::Unit>( ConfigError{
					ConfigErrorCode::RangeViolation,
					manifest.manifestPath.string(),
					"max_presets_discovered",
					0u,
					0u,
					"discovered preset count exceeds max_presets_discovered (" +
						std::to_string( cfg.maxPresetsDiscovered ) + ")",
				} );
			}
			const uint64_t h = detail::hashConfigKey64( manifest.id );
			uint32_t prevHead = kInvalidConfigSlot;
			if ( const uint32_t* existingHead = seenBuckets.findPtr( h ) ) {
				prevHead = *existingHead;
				uint32_t idx = prevHead;
				while ( idx != kInvalidConfigSlot ) {
					if ( out[idx].id == manifest.id ) {
						return configErr<engine::fx::Unit>( ConfigError{
							ConfigErrorCode::ParseError,
							manifest.manifestPath.string(),
							"id",
							0u,
							0u,
							"duplicate preset id '" + manifest.id + "' (also defined in " +
								out[idx].manifestPath.string() + ")",
						} );
					}
					idx = seenNext[idx];
				}
			}
			const uint32_t newIdx = static_cast<uint32_t>( out.size() );
			out.push_back( std::move( manifest ) );
			seenNext.push_back( prevHead );
			seenBuckets.insert_or_assign( h, newIdx );
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		};

		const bool strictDuringDiscovery = cfg.strictManifestFields && !cfg.allowExtendedManifestKeys;
		for ( const auto& mPath : manifestPaths ) {
			auto parsed = parseManifestFile( mPath, strictDuringDiscovery, cfg, identify );
			if ( !parsed )
				return configErr<std::vector<PresetManifest>>( std::move( parsed ).error() );
			if ( auto st = registerUnique( std::move( parsed ).value() ); !st )
				return configErr<std::vector<PresetManifest>>( std::move( st ).error() );
		}

		for ( auto& slot : parsedCatalogs ) {
			for ( auto& manifest : slot->value() ) {
				if ( auto st = registerUnique( std::move( manifest ) ); !st )
					return configErr<std::vector<PresetManifest>>( std::move( st ).error() );
			}
		}

		std::sort( out.begin(), out.end(), []( const PresetManifest& a, const PresetManifest& b ) {
			if ( a.recommendedStackLayer != b.recommendedStackLayer )
				return a.recommendedStackLayer < b.recommendedStackLayer;
			return a.id < b.id;
		} );
		return configOk<std::vector<PresetManifest>>( std::move( out ) );
	}

	static void restoreRegistryState( ConfigRegistry& registry,
									  const std::vector<std::filesystem::path>& priorRoots,
									  const std::vector<std::pair<std::string, std::string>>& priorProgrammatic,
									  const std::vector<std::pair<std::string, std::string>>& priorPatches ) {
		registry.replaceOverrides( priorRoots, priorProgrammatic );
		(void)registry.reloadAllModified();
		storeRegistryPatches( registry, priorPatches );
	}

	[[nodiscard]] static std::filesystem::path resolveBaseEngineConfigDir( const ConfigRegistry& registry ) {
		return detail::discoverConfigRoot( registry.rootOverride() ) / "Engine" / "Config";
	}

	[[nodiscard]] static ConfigResult<SchemaAuditReport>
	auditCatalogManifestWithCache( const PresetManifest& manifest,
								   const std::filesystem::path& baseEngineConfigDir,
								   const PresetLibraryConfig& cfg, detail::BaseConfigCache& baseCache ) {
		if ( !manifest.isCatalogPreset || manifest.catalogOverrides == nullptr ||
			 manifest.catalogOverrides->empty() ) {
			return configErr<SchemaAuditReport>( ConfigError{
				ConfigErrorCode::FileNotFound,
				manifest.manifestPath.string(),
				manifest.id,
				0u,
				0u,
				"catalog preset '" + manifest.id + "' contains zero module overrides",
			} );
		}

		SchemaAuditReport report{};
		report.presetDir = manifest.directory;
		const std::string sourceLabel = manifest.manifestPath.string() + "#" + manifest.id;

		for ( const auto& entry : *manifest.catalogOverrides ) {
			auto baseObjRes = baseCache.loadBaseObject( baseEngineConfigDir, entry.moduleRelPath, sourceLabel );
			if ( !baseObjRes )
				return configErr<SchemaAuditReport>( std::move( baseObjRes ).error() );

			auto leafCount = detail::auditOverlayObjectSubset( *baseObjRes.value(), entry.patch, sourceLabel,
															   {}, 0u, cfg.allowNumericIntToDoubleWidening );
			if ( !leafCount )
				return configErr<SchemaAuditReport>( std::move( leafCount ).error() );

			++report.overlayFilesAudited;
			report.leafKeysValidated += leafCount.value();
			report.auditedModules.push_back( entry.moduleRelPath );
		}

		return configOk<SchemaAuditReport>( std::move( report ) );
	}

	[[nodiscard]] static ConfigResult<std::vector<std::pair<std::string, std::string>>>
	buildMergedStackPatches( const std::vector<PresetManifest>& resolved ) {
		// Identify every module touched by at least one catalog preset, along with the earliest
		// stack index where a catalog preset touches that module.
		std::vector<std::pair<std::string, size_t>> catalogModules;
		for ( size_t i = 0u; i < resolved.size(); ++i ) {
			if ( !resolved[i].isCatalogPreset || resolved[i].catalogOverrides == nullptr )
				continue;
			for ( const auto& entry : *resolved[i].catalogOverrides ) {
				auto it = std::find_if( catalogModules.begin(), catalogModules.end(),
										[&]( const auto& pair ) { return pair.first == entry.moduleRelPath; } );
				if ( it == catalogModules.end() )
					catalogModules.emplace_back( entry.moduleRelPath, i );
			}
		}

		std::vector<std::pair<std::string, std::string>> patches;
		patches.reserve( catalogModules.size() );

		for ( const auto& [modRel, firstIdx] : catalogModules ) {
			ConfigObject merged{};
			for ( size_t i = firstIdx; i < resolved.size(); ++i ) {
				const PresetManifest& m = resolved[i];
				if ( m.isCatalogPreset && m.catalogOverrides != nullptr ) {
					for ( const auto& entry : *m.catalogOverrides ) {
						if ( entry.moduleRelPath == modRel ) {
							const std::string src = m.manifestPath.string() + "#" + m.id;
							auto st = detail::mergeConfigObjectInPlace( merged, entry.patch, src, {}, 0u );
							if ( !st )
								return configErr<std::vector<std::pair<std::string, std::string>>>(
									std::move( st ).error() );
						}
					}
				} else if ( !m.isCatalogPreset && !m.directory.empty() ) {
					// Directory preset placed AFTER a catalog preset touching `modRel`:
					// deep-merge its overlay into the programmatic patch so later directory layers
					// still beat earlier catalog layers!
					const auto dirOverlays = detail::findDirectoryOverlayFilesForModule( m.directory, modRel );
					for ( const auto& ovPath : dirOverlays ) {
						auto ovDoc = parseConfigFile( ovPath );
						if ( !ovDoc )
							return configErr<std::vector<std::pair<std::string, std::string>>>(
								std::move( ovDoc ).error() );
						if ( !ovDoc.value().isObject() ) {
							return configErr<std::vector<std::pair<std::string, std::string>>>( ConfigError{
								ConfigErrorCode::TypeMismatch,
								ovPath.string(),
								modRel,
								ovDoc.value().line(),
								ovDoc.value().column(),
								"overlay config root JSON value must be an object",
							} );
						}
						auto st = detail::mergeConfigObjectInPlace( merged, ovDoc.value().asObject(),
																	ovPath.string(), {}, 0u );
						if ( !st )
							return configErr<std::vector<std::pair<std::string, std::string>>>(
								std::move( st ).error() );
					}
				}
			}

			auto serialized = detail::serializeConfigObjectToJson( merged );
			if ( !serialized )
				return configErr<std::vector<std::pair<std::string, std::string>>>(
					std::move( serialized ).error() );
			patches.emplace_back( modRel, std::move( serialized ).value() );
		}

		return configOk<std::vector<std::pair<std::string, std::string>>>( std::move( patches ) );
	}

public:
	static ConfigRegistry& defaultRegistry() {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		return s.boundRegistry != nullptr ? *s.boundRegistry : internalDefaultRegistry();
	}

	static void bindRegistry( ConfigRegistry* registry ) {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		s.boundRegistry = registry;
	}

	static void setConfig( PresetLibraryConfig cfg ) {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		s.config = std::move( cfg );
	}

	[[nodiscard]] static PresetLibraryConfig config() {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		return s.config;
	}

	[[nodiscard]] static ConfigResult<const PresetLibraryConfig*>
	loadConfigFromRegistry( ConfigRegistry& registry ) {
		auto res = PresetLibraryConfig::loadDefaultConfig( registry );
		if ( !res )
			return res;
		setConfig( *res.value() );
		return res;
	}

	[[nodiscard]] static ConfigResult<PresetManifest>
	parseManifestFile( const std::filesystem::path& manifestPath, bool strictSchema = true,
					   const PresetLibraryConfig& cfg = {}, ConfigFingerprint identify = nullptr ) {
		std::vector<ConfigInput> inputs;
		auto doc = parseConfigFile( manifestPath, identify, inputs );
		auto fingerprint = inputs.empty()
							   ? nullptr
							   : std::make_shared<const std::string>( std::move( inputs.front().fingerprint ) );
		if ( !doc )
			return configErr<PresetManifest>( std::move( doc ).error() );
		if ( !doc.value().isObject() ) {
			return configErr<PresetManifest>( ConfigError{
				ConfigErrorCode::TypeMismatch,
				manifestPath.string(),
				{},
				doc.value().line(),
				doc.value().column(),
				"preset manifest root JSON value must be an object",
			} );
		}
		auto parsed =
			PresetManifest::parseFromObject( doc.value().asObject(), manifestPath.string(), strictSchema,
											 cfg.expectedManifestSchemaVersion, cfg.allowExtendedManifestKeys );
		if ( !parsed )
			return parsed;
		PresetManifest m = std::move( parsed ).value();
		m.manifestPath = manifestPath;
		m.inputFingerprint = fingerprint;
		m.directory = manifestPath.parent_path();
		return configOk<PresetManifest>( std::move( m ) );
	}

	// Parses a compact multi-preset `.preset_catalog.json` bundle in a single zero-copy pass.
	[[nodiscard]] static ConfigResult<std::vector<PresetManifest>>
	parseCatalogFile( const std::filesystem::path& catalogPath, const PresetLibraryConfig& cfg = {},
					  ConfigFingerprint identify = nullptr ) {
		std::vector<ConfigInput> inputs;
		auto doc = parseConfigFile( catalogPath, identify, inputs );
		auto fingerprint = inputs.empty()
							   ? nullptr
							   : std::make_shared<const std::string>( std::move( inputs.front().fingerprint ) );
		if ( !doc )
			return configErr<std::vector<PresetManifest>>( std::move( doc ).error() );
		if ( !doc.value().isObject() ) {
			return configErr<std::vector<PresetManifest>>( ConfigError{
				ConfigErrorCode::TypeMismatch,
				catalogPath.string(),
				{},
				doc.value().line(),
				doc.value().column(),
				"preset catalog root JSON value must be an object",
			} );
		}

		const std::string fileStr = catalogPath.string();
		ConfigValue docVal = std::move( doc ).value();
		ConfigObject& root = docVal.asObjectMutable();

		auto makeErr = [&]( ConfigErrorCode code, std::string keyPath, const ConfigValue* val,
							std::string msg ) -> ConfigError {
			return ConfigError{
				code,
				fileStr,
				std::move( keyPath ),
				val ? val->line() : 0u,
				val ? val->column() : 0u,
				std::move( msg ),
			};
		};

		// Strict catalog root key check.
		static constexpr std::array<std::string_view, 6> kCatalogRootKeys = {
			"schema_version", "catalog_id", "category", "domain", "description", "presets",
		};
		for ( size_t i = 0u; i < root.size(); ++i ) {
			const ConfigMember& m = root.memberAt( i );
			const bool known =
				std::find( kCatalogRootKeys.begin(), kCatalogRootKeys.end(), m.key ) != kCatalogRootKeys.end();
			if ( !known ) {
				return configErr<std::vector<PresetManifest>>( ConfigError{
					ConfigErrorCode::UnknownKey,
					fileStr,
					m.key,
					m.keyLine,
					m.keyColumn,
					"unexpected/unknown preset catalog root key '" + m.key + "'",
				} );
			}
		}

		const ConfigValue* sv = root.find( "schema_version" );
		if ( sv == nullptr ) {
			return configErr<std::vector<PresetManifest>>(
				makeErr( ConfigErrorCode::MissingRequiredKey, "schema_version", nullptr,
						 "missing required catalog schema_version" ) );
		}
		if ( !sv->isInt() ) {
			return configErr<std::vector<PresetManifest>>( makeErr(
				ConfigErrorCode::TypeMismatch, "schema_version", sv, "expected integer schema_version" ) );
		}
		if ( sv->asInt() < 0 || static_cast<uint64_t>( sv->asInt() ) !=
									static_cast<uint64_t>( cfg.expectedManifestSchemaVersion ) ) {
			return configErr<std::vector<PresetManifest>>(
				makeErr( ConfigErrorCode::SchemaVersionMismatch, "schema_version", sv,
						 "expected schema_version " + std::to_string( cfg.expectedManifestSchemaVersion ) +
							 ", got " + std::to_string( sv->asInt() ) ) );
		}

		auto readRootStr = [&]( std::string_view key, std::string& dst ) -> ConfigResult<engine::fx::Unit> {
			const ConfigValue* v = root.find( key );
			if ( v == nullptr ) {
				return configErr<engine::fx::Unit>( makeErr( ConfigErrorCode::MissingRequiredKey,
															 std::string( key ), nullptr,
															 "missing required key" ) );
			}
			if ( !v->isString() ) {
				return configErr<engine::fx::Unit>(
					makeErr( ConfigErrorCode::TypeMismatch, std::string( key ), v,
							 "expected string, got " + std::string( configValueKindName( v->kind() ) ) ) );
			}
			if ( v->asString().empty() ) {
				return configErr<engine::fx::Unit>( makeErr(
					ConfigErrorCode::RangeViolation, std::string( key ), v, "string must not be empty" ) );
			}
			dst = v->asString();
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );
		};

		std::string catalogId;
		std::string defaultCategory;
		std::string defaultDomain;
		std::string description;
		if ( auto st = readRootStr( "catalog_id", catalogId ); !st )
			return configErr<std::vector<PresetManifest>>( std::move( st ).error() );
		if ( auto st = readRootStr( "category", defaultCategory ); !st )
			return configErr<std::vector<PresetManifest>>( std::move( st ).error() );
		if ( auto st = readRootStr( "domain", defaultDomain ); !st )
			return configErr<std::vector<PresetManifest>>( std::move( st ).error() );
		if ( auto st = readRootStr( "description", description ); !st )
			return configErr<std::vector<PresetManifest>>( std::move( st ).error() );
		(void)description;

		ConfigValue* presetsVal = root.findMutable( "presets" );
		if ( presetsVal == nullptr ) {
			return configErr<std::vector<PresetManifest>>( makeErr(
				ConfigErrorCode::MissingRequiredKey, "presets", nullptr, "missing required presets array" ) );
		}
		if ( !presetsVal->isArray() ) {
			return configErr<std::vector<PresetManifest>>(
				makeErr( ConfigErrorCode::TypeMismatch, "presets", presetsVal,
						 "expected array for presets, got " +
							 std::string( configValueKindName( presetsVal->kind() ) ) ) );
		}
		ConfigArray& presetsArr = presetsVal->asArrayMutable();
		if ( presetsArr.empty() ) {
			return configErr<std::vector<PresetManifest>>(
				makeErr( ConfigErrorCode::RangeViolation, "presets", presetsVal,
						 "catalog presets array must not be empty" ) );
		}

		static constexpr std::array<std::string_view, 9> kEntryKeys = {
			"id",		 "title",	  "summary",
			"category",	 "domain",	  "tags",
			"tradeoffs", "overrides", "recommended_stack_layer",
		};

		std::vector<PresetManifest> out;
		out.reserve( presetsArr.size() );
		const std::filesystem::path catalogDir = catalogPath.parent_path();

		for ( size_t idx = 0u; idx < presetsArr.size(); ++idx ) {
			auto entryPath = [&]() { return detail::joinConfigIndexPath( "presets", idx ); };
			auto entryKeyPath = [&]( std::string_view k ) {
				return detail::joinConfigKeyPath( entryPath(), k );
			};
			ConfigValue& elemVal = presetsArr.elements[idx];
			if ( !elemVal.isObject() ) {
				return configErr<std::vector<PresetManifest>>(
					makeErr( ConfigErrorCode::TypeMismatch, entryPath(), &elemVal,
							 "expected object element in catalog presets array" ) );
			}
			ConfigObject& entryObj = elemVal.asObjectMutable();

			for ( size_t mi = 0u; mi < entryObj.size(); ++mi ) {
				const ConfigMember& m = entryObj.memberAt( mi );
				const bool known = std::find( kEntryKeys.begin(), kEntryKeys.end(), m.key ) != kEntryKeys.end();
				if ( !known ) {
					return configErr<std::vector<PresetManifest>>( ConfigError{
						ConfigErrorCode::UnknownKey,
						fileStr,
						entryKeyPath( m.key ),
						m.keyLine,
						m.keyColumn,
						"unexpected/unknown catalog preset key '" + m.key + "'",
					} );
				}
			}

			auto readEntryReqStr = [&]( std::string_view k,
										std::string& dst ) -> ConfigResult<engine::fx::Unit> {
				const ConfigValue* v = entryObj.find( k );
				if ( v == nullptr ) {
					return configErr<engine::fx::Unit>( makeErr( ConfigErrorCode::MissingRequiredKey,
																 entryKeyPath( k ), nullptr,
																 "missing required key" ) );
				}
				if ( !v->isString() ) {
					return configErr<engine::fx::Unit>(
						makeErr( ConfigErrorCode::TypeMismatch, entryKeyPath( k ), v,
								 "expected string, got " + std::string( configValueKindName( v->kind() ) ) ) );
				}
				if ( v->asString().empty() ) {
					return configErr<engine::fx::Unit>( makeErr(
						ConfigErrorCode::RangeViolation, entryKeyPath( k ), v, "string must not be empty" ) );
				}
				dst = v->asString();
				return configOk<engine::fx::Unit>( engine::fx::Unit{} );
			};

			auto readEntryOptStr = [&]( std::string_view k,
										std::string& dst ) -> ConfigResult<engine::fx::Unit> {
				const ConfigValue* v = entryObj.find( k );
				if ( v == nullptr )
					return configOk<engine::fx::Unit>( engine::fx::Unit{} );
				if ( !v->isString() ) {
					return configErr<engine::fx::Unit>(
						makeErr( ConfigErrorCode::TypeMismatch, entryKeyPath( k ), v,
								 "expected string, got " + std::string( configValueKindName( v->kind() ) ) ) );
				}
				if ( v->asString().empty() ) {
					return configErr<engine::fx::Unit>( makeErr(
						ConfigErrorCode::RangeViolation, entryKeyPath( k ), v, "string must not be empty" ) );
				}
				dst = v->asString();
				return configOk<engine::fx::Unit>( engine::fx::Unit{} );
			};

			PresetManifest m{};
			m.schemaVersion = cfg.expectedManifestSchemaVersion;
			m.category = defaultCategory;
			m.domain = defaultDomain;
			m.catalogId = catalogId;
			m.isCatalogPreset = true;
			m.directory = catalogDir;
			m.manifestPath = catalogPath;
			m.inputFingerprint = fingerprint;

			if ( auto st = readEntryReqStr( "id", m.id ); !st )
				return configErr<std::vector<PresetManifest>>( std::move( st ).error() );
			if ( auto st = readEntryReqStr( "title", m.title ); !st )
				return configErr<std::vector<PresetManifest>>( std::move( st ).error() );
			if ( auto st = readEntryReqStr( "summary", m.summary ); !st )
				return configErr<std::vector<PresetManifest>>( std::move( st ).error() );
			if ( auto st = readEntryOptStr( "category", m.category ); !st )
				return configErr<std::vector<PresetManifest>>( std::move( st ).error() );
			if ( auto st = readEntryOptStr( "domain", m.domain ); !st )
				return configErr<std::vector<PresetManifest>>( std::move( st ).error() );

			if ( const ConfigValue* lv = entryObj.find( "recommended_stack_layer" ) ) {
				if ( lv->isInt() && lv->asInt() >= 0 && lv->asInt() <= 100 ) {
					m.recommendedStackLayer = static_cast<uint32_t>( lv->asInt() );
					m.recommendedStackLayerLabel =
						std::string( PresetManifest::stackLayerName( m.recommendedStackLayer ) );
				} else {
					auto layerRes = parseStackLayerValue(
						*lv, fileStr, entryKeyPath( "recommended_stack_layer" ), m.recommendedStackLayerLabel );
					if ( !layerRes )
						return configErr<std::vector<PresetManifest>>( std::move( layerRes ).error() );
					m.recommendedStackLayer = layerRes.value();
				}
			} else {
				m.recommendedStackLayer = 5u;
				m.recommendedStackLayerLabel = std::string( PresetManifest::stackLayerName( 5u ) );
			}

			if ( const ConfigValue* tv = entryObj.find( "tags" ) ) {
				if ( !tv->isArray() ) {
					return configErr<std::vector<PresetManifest>>(
						makeErr( ConfigErrorCode::TypeMismatch, entryKeyPath( "tags" ), tv,
								 "expected string array for tags" ) );
				}
				const ConfigArray& tArr = tv->asArray();
				if ( tArr.size() > 64u ) {
					return configErr<std::vector<PresetManifest>>( makeErr( ConfigErrorCode::RangeViolation,
																			entryKeyPath( "tags" ), tv,
																			"tags array exceeds 64 entries" ) );
				}
				m.tags.reserve( tArr.size() );
				for ( size_t ti = 0u; ti < tArr.size(); ++ti ) {
					if ( !tArr[ti].isString() || tArr[ti].asString().empty() ) {
						return configErr<std::vector<PresetManifest>>(
							makeErr( ConfigErrorCode::TypeMismatch,
									 detail::joinConfigIndexPath( entryKeyPath( "tags" ), ti ), &tArr[ti],
									 "tag must be a non-empty string" ) );
					}
					m.tags.push_back( tArr[ti].asString() );
				}
			}

			if ( const ConfigValue* trv = entryObj.find( "tradeoffs" ) ) {
				if ( !trv->isObject() ) {
					return configErr<std::vector<PresetManifest>>( makeErr( ConfigErrorCode::TypeMismatch,
																			entryKeyPath( "tradeoffs" ), trv,
																			"expected object for tradeoffs" ) );
				}
				const ConfigObject& trObj = trv->asObject();
				for ( size_t ti = 0u; ti < trObj.size(); ++ti ) {
					const ConfigMember& tm = trObj.memberAt( ti );
					if ( !tm.value.isString() || tm.value.asString().empty() ) {
						return configErr<std::vector<PresetManifest>>(
							makeErr( ConfigErrorCode::TypeMismatch,
									 detail::joinConfigKeyPath( entryKeyPath( "tradeoffs" ), tm.key ),
									 &tm.value, "tradeoffs field must be a non-empty string" ) );
					}
					if ( tm.key == "cpu_impact" )
						m.cpuImpact = tm.value.asString();
					else if ( tm.key == "gpu_impact" )
						m.gpuImpact = tm.value.asString();
					else if ( tm.key == "memory_impact" )
						m.memoryImpact = tm.value.asString();
					else if ( tm.key == "notes" )
						m.tradeoffNotes = tm.value.asString();
					else {
						return configErr<std::vector<PresetManifest>>( ConfigError{
							ConfigErrorCode::UnknownKey,
							fileStr,
							detail::joinConfigKeyPath( entryKeyPath( "tradeoffs" ), tm.key ),
							tm.keyLine,
							tm.keyColumn,
							"unknown tradeoffs key '" + tm.key + "'",
						} );
					}
				}
			}

			ConfigValue* ovVal = entryObj.findMutable( "overrides" );
			if ( ovVal == nullptr ) {
				return configErr<std::vector<PresetManifest>>( makeErr( ConfigErrorCode::MissingRequiredKey,
																		entryKeyPath( "overrides" ), nullptr,
																		"missing required overrides object" ) );
			}
			if ( !ovVal->isObject() ) {
				return configErr<std::vector<PresetManifest>>( makeErr( ConfigErrorCode::TypeMismatch,
																		entryKeyPath( "overrides" ), ovVal,
																		"overrides must be an object" ) );
			}
			ConfigObject& ovObj = ovVal->asObjectMutable();
			if ( ovObj.empty() ) {
				return configErr<std::vector<PresetManifest>>(
					makeErr( ConfigErrorCode::RangeViolation, entryKeyPath( "overrides" ), ovVal,
							 "overrides object must not be empty" ) );
			}

			auto ovList = std::make_shared<CatalogOverrideList>();
			ovList->reserve( ovObj.size() );
			for ( size_t oi = 0u; oi < ovObj.size(); ++oi ) {
				ConfigMember& om = ovObj.memberAtMutable( oi );
				if ( om.key.empty() || om.key.front() == '/' || om.key.front() == '\\' ||
					 om.key.find( ".." ) != std::string::npos ) {
					return configErr<std::vector<PresetManifest>>( ConfigError{
						ConfigErrorCode::RangeViolation,
						fileStr,
						detail::joinConfigKeyPath( entryKeyPath( "overrides" ), om.key ),
						om.keyLine,
						om.keyColumn,
						"invalid override module path '" + om.key + "'",
					} );
				}
				std::string normMod;
				if ( om.key.find( '\\' ) != std::string::npos ) {
					normMod = detail::normalizeOverlayRelativeModulePath( std::filesystem::path( om.key ) )
								  .generic_string();
				} else if ( om.key.size() > 14u && om.key.compare( 0u, 14u, "Engine/Config/" ) == 0 ) {
					normMod = om.key.substr( 14u );
				} else if ( om.key.size() > 7u && om.key.compare( 0u, 7u, "Engine/" ) == 0 ) {
					normMod = om.key.substr( 7u );
				} else {
					normMod = om.key;
				}
				if ( !detail::hasSuffix( normMod, "_config.json" ) ) {
					return configErr<std::vector<PresetManifest>>( ConfigError{
						ConfigErrorCode::UnknownKey,
						fileStr,
						detail::joinConfigKeyPath( entryKeyPath( "overrides" ), om.key ),
						om.keyLine,
						om.keyColumn,
						"override module path must end with '_config.json' (got '" + normMod + "')",
					} );
				}
				if ( !om.value.isObject() ) {
					return configErr<std::vector<PresetManifest>>(
						makeErr( ConfigErrorCode::TypeMismatch,
								 detail::joinConfigKeyPath( entryKeyPath( "overrides" ), om.key ), &om.value,
								 "module override payload must be a JSON object" ) );
				}
				ovList->push_back(
					CatalogOverrideEntry{ std::move( normMod ), std::move( om.value.asObjectMutable() ) } );
			}

			if ( ovList->size() > 1u ) {
				std::sort( ovList->begin(), ovList->end(),
						   []( const CatalogOverrideEntry& a, const CatalogOverrideEntry& b ) {
							   return a.moduleRelPath < b.moduleRelPath;
						   } );
			}
			m.overriddenModules.reserve( ovList->size() );
			for ( const auto& entry : *ovList )
				m.overriddenModules.push_back( entry.moduleRelPath );
			m.catalogOverrides = std::move( ovList );

			out.push_back( std::move( m ) );
		}

		return configOk<std::vector<PresetManifest>>( std::move( out ) );
	}

	// Recursively discovers presets at ANY depth under `rootDir` (directory presets with
	// `preset_manifest.json` AND compact multi-preset `*.preset_catalog.json` bundles).
	// Passing an empty path auto-discovers `<configRoot>/Engine/Presets`.
	[[nodiscard]] static ConfigResult<std::vector<PresetManifest>>
	discover( const std::filesystem::path& rootDir = {} ) {
		PresetLibraryConfig cfgCopy{};
		{
			State& s = state();
			std::lock_guard<std::mutex> lock( s.mutex );
			cfgCopy = s.config;
		}
		const std::filesystem::path effectiveRoot =
			rootDir.empty() ? ( detail::discoverConfigRoot( {} ) / cfgCopy.defaultPresetsRelativeDir )
							: rootDir;
		auto res = discoverIntoVector( effectiveRoot, cfgCopy );
		if ( !res )
			return res;
		{
			State& s = state();
			std::lock_guard<std::mutex> lock( s.mutex );
			s.presetsRoot = effectiveRoot;
			s.presets = res.value();
			rebuildIdIndexUnlocked( s );
			s.discovered = true;
		}
		return res;
	}

	[[nodiscard]] static std::vector<PresetManifest> listPresets() {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		ensureDiscoveredUnlocked( s );
		return s.presets;
	}

	[[nodiscard]] static size_t presetCount() {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		ensureDiscoveredUnlocked( s );
		return s.presets.size();
	}

	[[nodiscard]] static std::vector<PresetManifest> listByCategory( std::string_view category ) {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		ensureDiscoveredUnlocked( s );
		std::vector<PresetManifest> filtered;
		for ( const auto& p : s.presets ) {
			if ( p.category == category )
				filtered.push_back( p );
		}
		return filtered;
	}

	[[nodiscard]] static std::vector<PresetManifest> listByDomain( std::string_view domain ) {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		ensureDiscoveredUnlocked( s );
		std::vector<PresetManifest> filtered;
		for ( const auto& p : s.presets ) {
			if ( p.domain == domain )
				filtered.push_back( p );
		}
		return filtered;
	}

	[[nodiscard]] static std::vector<PresetManifest> listByCatalog( std::string_view catalogId ) {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		ensureDiscoveredUnlocked( s );
		std::vector<PresetManifest> filtered;
		for ( const auto& p : s.presets ) {
			if ( p.isCatalogPreset && p.catalogId == catalogId )
				filtered.push_back( p );
		}
		return filtered;
	}

	[[nodiscard]] static std::optional<PresetManifest> find( std::string_view presetId ) {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		ensureDiscoveredUnlocked( s );
		if ( const PresetManifest* found = findUnlocked( s, presetId ) )
			return *found;
		return std::nullopt;
	}

	[[nodiscard]] static ConfigResult<std::string> describe( std::string_view presetId ) {
		const auto found = find( presetId );
		if ( !found.has_value() ) {
			return configErr<std::string>( ConfigError{
				ConfigErrorCode::FileNotFound,
				{},
				std::string( presetId ),
				0u,
				0u,
				"unknown preset id '" + std::string( presetId ) + "'",
			} );
		}
		const PresetManifest& m = *found;
		std::ostringstream oss;
		oss << m.id << " — " << m.title << '\n';
		oss << "  Category: " << m.category;
		if ( !m.domain.empty() && m.domain != m.category )
			oss << " | Domain: " << m.domain;
		if ( m.isCatalogPreset && !m.catalogId.empty() )
			oss << " | Catalog: " << m.catalogId;
		oss << " | Stack Layer: " << m.recommendedStackLayer << " (" << m.recommendedStackLayerLabel << ")\n";
		oss << "  Summary:  " << m.summary << '\n';
		if ( !m.targetHardware.empty() )
			oss << "  Hardware: " << m.targetHardware << '\n';
		if ( !m.frameBudgetNote.empty() )
			oss << "  Frame:    " << m.frameBudgetNote << '\n';
		if ( !m.memoryBudgetNote.empty() )
			oss << "  Memory:   " << m.memoryBudgetNote << '\n';
		if ( !m.cpuImpact.empty() || !m.gpuImpact.empty() || !m.memoryImpact.empty() ) {
			oss << "  Impact:   CPU=" << ( m.cpuImpact.empty() ? "n/a" : m.cpuImpact )
				<< " | GPU=" << ( m.gpuImpact.empty() ? "n/a" : m.gpuImpact )
				<< " | Mem=" << ( m.memoryImpact.empty() ? "n/a" : m.memoryImpact ) << '\n';
		}
		if ( !m.tradeoffNotes.empty() )
			oss << "  Notes:    " << m.tradeoffNotes << '\n';
		if ( !m.tags.empty() ) {
			oss << "  Tags:     ";
			for ( size_t i = 0u; i < m.tags.size(); ++i ) {
				if ( i > 0u )
					oss << ", ";
				oss << m.tags[i];
			}
			oss << '\n';
		}
		oss << "  Modules (" << m.overriddenModules.size() << "): ";
		for ( size_t i = 0u; i < m.overriddenModules.size(); ++i ) {
			if ( i > 0u )
				oss << ", ";
			oss << m.overriddenModules[i];
		}
		oss << '\n';
		oss << "  Path:     " << ( m.isCatalogPreset ? m.manifestPath.string() : m.directory.string() );
		return configOk<std::string>( oss.str() );
	}

	// Recursively audits every overlay `*_config.json` inside `presetDir` against live
	// base configs under `baseEngineConfigDir`:
	//   - Every JSON overlay maps to an existing base config file under `baseEngineConfigDir`.
	//   - Every overlay parses as strict RFC 8259 JSON (no duplicate keys, comments, or NaN/Inf).
	//   - `schema_version`, when specified, matches the base config.
	//   - Zero unknown keys at any nesting depth (strict deep key-tree subset check).
	//   - Every leaf value kind matches the base config's value kind.
	[[nodiscard]] static ConfigResult<SchemaAuditReport>
	auditDirectorySchema( const std::filesystem::path& presetDir,
						  const std::filesystem::path& baseEngineConfigDir,
						  const PresetLibraryConfig& cfg = {} ) {
		std::error_code ec;
		if ( !std::filesystem::exists( presetDir, ec ) || !std::filesystem::is_directory( presetDir, ec ) ) {
			return configErr<SchemaAuditReport>( ConfigError{
				ConfigErrorCode::FileNotFound,
				presetDir.string(),
				{},
				0u,
				0u,
				"preset directory does not exist",
			} );
		}
		if ( !std::filesystem::exists( baseEngineConfigDir, ec ) ||
			 !std::filesystem::is_directory( baseEngineConfigDir, ec ) ) {
			return configErr<SchemaAuditReport>( ConfigError{
				ConfigErrorCode::FileNotFound,
				baseEngineConfigDir.string(),
				{},
				0u,
				0u,
				"base Engine/Config directory does not exist",
			} );
		}

		std::vector<std::filesystem::path> overlayFiles;
		std::error_code recEc;
		for ( std::filesystem::recursive_directory_iterator it( presetDir, recEc );
			  !recEc && it != std::filesystem::recursive_directory_iterator(); it.increment( recEc ) ) {
			const auto& entry = *it;
			const std::string fname = entry.path().filename().generic_string();
			if ( fname.empty() || fname[0] == '.' ) {
				if ( entry.is_directory( ec ) )
					it.disable_recursion_pending();
				continue;
			}
			if ( !entry.is_regular_file( ec ) || ec )
				continue;
			if ( entry.path().parent_path() == presetDir && fname == cfg.manifestFilename )
				continue;
			if ( !detail::hasSuffix( fname, ".json" ) )
				continue;
			if ( !detail::hasSuffix( fname, "_config.json" ) ) {
				return configErr<SchemaAuditReport>( ConfigError{
					ConfigErrorCode::UnknownKey,
					entry.path().string(),
					fname,
					0u,
					0u,
					"unexpected non-config JSON file inside preset directory (expected '*_config.json')",
				} );
			}
			overlayFiles.push_back( entry.path() );
		}
		if ( recEc ) {
			return configErr<SchemaAuditReport>( ConfigError{
				ConfigErrorCode::ReadError,
				presetDir.string(),
				{},
				0u,
				0u,
				"failed while scanning preset directory: " + recEc.message(),
			} );
		}

		std::sort( overlayFiles.begin(), overlayFiles.end() );
		if ( overlayFiles.empty() ) {
			return configErr<SchemaAuditReport>( ConfigError{
				ConfigErrorCode::FileNotFound,
				presetDir.string(),
				{},
				0u,
				0u,
				"preset directory contains zero '*_config.json' overlay files",
			} );
		}

		SchemaAuditReport report{};
		report.presetDir = presetDir;

		for ( const auto& ovPath : overlayFiles ) {
			const std::filesystem::path rawRel = std::filesystem::relative( ovPath, presetDir, ec );
			const std::filesystem::path moduleRel = detail::normalizeOverlayRelativeModulePath( rawRel );
			const std::filesystem::path basePath = baseEngineConfigDir / moduleRel;

			if ( !std::filesystem::exists( basePath, ec ) ||
				 !std::filesystem::is_regular_file( basePath, ec ) ) {
				return configErr<SchemaAuditReport>( ConfigError{
					ConfigErrorCode::FileNotFound,
					ovPath.string(),
					moduleRel.generic_string(),
					0u,
					0u,
					"overlay does not map to any base config under " + baseEngineConfigDir.string() +
						" (expected " + basePath.string() + ")",
				} );
			}

			auto baseDoc = parseConfigFile( basePath );
			if ( !baseDoc )
				return configErr<SchemaAuditReport>( std::move( baseDoc ).error() );
			if ( !baseDoc.value().isObject() ) {
				return configErr<SchemaAuditReport>( ConfigError{
					ConfigErrorCode::TypeMismatch,
					basePath.string(),
					{},
					baseDoc.value().line(),
					baseDoc.value().column(),
					"base config root JSON value must be an object",
				} );
			}

			auto ovDoc = parseConfigFile( ovPath );
			if ( !ovDoc )
				return configErr<SchemaAuditReport>( std::move( ovDoc ).error() );
			if ( !ovDoc.value().isObject() ) {
				return configErr<SchemaAuditReport>( ConfigError{
					ConfigErrorCode::TypeMismatch,
					ovPath.string(),
					{},
					ovDoc.value().line(),
					ovDoc.value().column(),
					"overlay config root JSON value must be an object",
				} );
			}

			auto leafCount = detail::auditOverlayObjectSubset( baseDoc.value().asObject(),
															   ovDoc.value().asObject(), ovPath.string(), {},
															   0u, cfg.allowNumericIntToDoubleWidening );
			if ( !leafCount )
				return configErr<SchemaAuditReport>( std::move( leafCount ).error() );

			++report.overlayFilesAudited;
			report.leafKeysValidated += leafCount.value();
			report.auditedModules.push_back( moduleRel.generic_string() );
		}

		return configOk<SchemaAuditReport>( std::move( report ) );
	}

	// Audits a single resolved preset (either directory-backed or catalog-backed) against live base configs.
	[[nodiscard]] static ConfigResult<SchemaAuditReport>
	auditPresetSchema( const PresetManifest& manifest, const std::filesystem::path& baseEngineConfigDir,
					   const PresetLibraryConfig& cfg = {} ) {
		if ( !manifest.isCatalogPreset )
			return auditDirectorySchema( manifest.directory, baseEngineConfigDir, cfg );
		detail::BaseConfigCache baseCache{};
		return auditCatalogManifestWithCache( manifest, baseEngineConfigDir, cfg, baseCache );
	}

	// Strictly audits every preset inside a `.preset_catalog.json` bundle using cached base configs.
	[[nodiscard]] static ConfigResult<CatalogAuditReport>
	auditCatalogSchema( const std::filesystem::path& catalogPath,
						const std::filesystem::path& baseEngineConfigDir,
						const PresetLibraryConfig& cfg = {} ) {
		std::error_code ec;
		if ( !std::filesystem::exists( baseEngineConfigDir, ec ) ||
			 !std::filesystem::is_directory( baseEngineConfigDir, ec ) ) {
			return configErr<CatalogAuditReport>( ConfigError{
				ConfigErrorCode::FileNotFound,
				baseEngineConfigDir.string(),
				{},
				0u,
				0u,
				"base Engine/Config directory does not exist",
			} );
		}

		auto parsed = parseCatalogFile( catalogPath, cfg );
		if ( !parsed )
			return configErr<CatalogAuditReport>( std::move( parsed ).error() );

		CatalogAuditReport report{};
		report.catalogPath = catalogPath;
		if ( !parsed.value().empty() )
			report.catalogId = parsed.value().front().catalogId;

		detail::BaseConfigCache baseCache{};
		for ( const auto& manifest : parsed.value() ) {
			auto one = auditCatalogManifestWithCache( manifest, baseEngineConfigDir, cfg, baseCache );
			if ( !one )
				return configErr<CatalogAuditReport>( std::move( one ).error() );
			++report.presetsAudited;
			report.overlaysAudited += one.value().overlayFilesAudited;
			report.leafKeysValidated += one.value().leafKeysValidated;
		}
		return configOk<CatalogAuditReport>( std::move( report ) );
	}

	// Applies a single preset (directory OR catalog) onto `registry` and triggers hot-reload of
	// loaded configs. Rolls back BOTH search roots and programmatic patches atomically on error.
	[[nodiscard]] static ConfigResult<PresetManifest> apply( ConfigRegistry& registry,
															 std::string_view presetId ) {
		const auto found = find( presetId );
		if ( !found.has_value() ) {
			return configErr<PresetManifest>( ConfigError{
				ConfigErrorCode::FileNotFound,
				{},
				std::string( presetId ),
				0u,
				0u,
				"unknown preset id '" + std::string( presetId ) + "'",
			} );
		}
		const PresetManifest manifest = *found;
		const PresetLibraryConfig cfg = config();

		if ( cfg.auditSchemaOnApply ) {
			const std::filesystem::path baseDir = resolveBaseEngineConfigDir( registry );
			std::error_code ec;
			if ( std::filesystem::is_directory( baseDir, ec ) ) {
				auto auditRes = auditPresetSchema( manifest, baseDir, cfg );
				if ( !auditRes )
					return configErr<PresetManifest>( std::move( auditRes ).error() );
			}
		}

		const auto priorRoots = registry.overrideSearchRoots();
		const auto priorProgrammatic = registry.programmaticOverridesSnapshot();
		const auto priorPatches = snapshotRegistryPatches( registry );
		auto nextPatches = priorPatches;

		if ( !manifest.isCatalogPreset ) {
			registry.addOverrideSearchRoot( manifest.directory );
			// Preserve exact precedence if earlier catalog presets had programmatic patches on a module
			// that this later directory preset also overrides.
			for ( auto& [modRel, existingJson] : nextPatches ) {
				const auto dirOverlays =
					detail::findDirectoryOverlayFilesForModule( manifest.directory, modRel );
				if ( dirOverlays.empty() )
					continue;
				auto basePatchDoc = parseConfigJson( existingJson, "<prior_catalog_patch>" );
				if ( !basePatchDoc || !basePatchDoc.value().isObject() )
					continue;
				ConfigValue basePatchVal = std::move( basePatchDoc ).value();
				ConfigObject merged = std::move( basePatchVal.asObjectMutable() );
				for ( const auto& ovPath : dirOverlays ) {
					auto ovDoc = parseConfigFile( ovPath );
					if ( !ovDoc ) {
						if ( cfg.rollbackOnReloadError )
							restoreRegistryState( registry, priorRoots, priorProgrammatic, priorPatches );
						return configErr<PresetManifest>( std::move( ovDoc ).error() );
					}
					if ( !ovDoc.value().isObject() ) {
						if ( cfg.rollbackOnReloadError )
							restoreRegistryState( registry, priorRoots, priorProgrammatic, priorPatches );
						return configErr<PresetManifest>( ConfigError{
							ConfigErrorCode::TypeMismatch,
							ovPath.string(),
							modRel,
							ovDoc.value().line(),
							ovDoc.value().column(),
							"overlay config root JSON value must be an object",
						} );
					}
					auto st = detail::mergeConfigObjectInPlace( merged, ovDoc.value().asObject(),
																ovPath.string(), {}, 0u );
					if ( !st ) {
						if ( cfg.rollbackOnReloadError )
							restoreRegistryState( registry, priorRoots, priorProgrammatic, priorPatches );
						return configErr<PresetManifest>( std::move( st ).error() );
					}
				}
				auto ser = detail::serializeConfigObjectToJson( merged );
				if ( !ser ) {
					if ( cfg.rollbackOnReloadError )
						restoreRegistryState( registry, priorRoots, priorProgrammatic, priorPatches );
					return configErr<PresetManifest>( std::move( ser ).error() );
				}
				existingJson = std::move( ser ).value();
				registry.setEngineOverrideJson( modRel, existingJson );
			}
		} else if ( manifest.catalogOverrides != nullptr ) {
			const std::string srcLabel = manifest.manifestPath.string() + "#" + manifest.id;
			for ( const auto& entry : *manifest.catalogOverrides ) {
				auto it = std::find_if( nextPatches.begin(), nextPatches.end(),
										[&]( const auto& pair ) { return pair.first == entry.moduleRelPath; } );
				std::string serializedPatch;
				if ( it != nextPatches.end() ) {
					auto prevDoc = parseConfigJson( it->second, "<prior_catalog_patch>" );
					if ( !prevDoc || !prevDoc.value().isObject() ) {
						if ( cfg.rollbackOnReloadError )
							restoreRegistryState( registry, priorRoots, priorProgrammatic, priorPatches );
						return configErr<PresetManifest>( ConfigError{
							ConfigErrorCode::ParseError,
							srcLabel,
							entry.moduleRelPath,
							0u,
							0u,
							"failed to parse prior programmatic catalog patch during merge",
						} );
					}
					auto merged = mergeConfigObject( prevDoc.value().asObject(), entry.patch, srcLabel );
					if ( !merged ) {
						if ( cfg.rollbackOnReloadError )
							restoreRegistryState( registry, priorRoots, priorProgrammatic, priorPatches );
						return configErr<PresetManifest>( std::move( merged ).error() );
					}
					auto ser = detail::serializeConfigObjectToJson( merged.value() );
					if ( !ser ) {
						if ( cfg.rollbackOnReloadError )
							restoreRegistryState( registry, priorRoots, priorProgrammatic, priorPatches );
						return configErr<PresetManifest>( std::move( ser ).error() );
					}
					serializedPatch = std::move( ser ).value();
					it->second = serializedPatch;
				} else {
					auto ser = detail::serializeConfigObjectToJson( entry.patch );
					if ( !ser ) {
						if ( cfg.rollbackOnReloadError )
							restoreRegistryState( registry, priorRoots, priorProgrammatic, priorPatches );
						return configErr<PresetManifest>( std::move( ser ).error() );
					}
					serializedPatch = std::move( ser ).value();
					nextPatches.emplace_back( entry.moduleRelPath, serializedPatch );
				}
				registry.setEngineOverrideJson( entry.moduleRelPath, std::move( serializedPatch ) );
			}
		}

		const ReloadAllSummary summary = registry.reloadAllModified();
		if ( !summary.errors.empty() ) {
			if ( cfg.rollbackOnReloadError )
				restoreRegistryState( registry, priorRoots, priorProgrammatic, priorPatches );
			return configErr<PresetManifest>( summary.errors.front() );
		}

		storeRegistryPatches( registry, std::move( nextPatches ) );
		{
			State& s = state();
			std::lock_guard<std::mutex> lock( s.mutex );
			s.activeStack.push_back( manifest.id );
		}
		return configOk<PresetManifest>( manifest );
	}

	[[nodiscard]] static ConfigResult<PresetManifest> apply( std::string_view presetId ) {
		return apply( defaultRegistry(), presetId );
	}

private:
	using ResolvedStack = std::vector<PresetManifest>;
	template <class Lookup>
	[[nodiscard]] static ConfigResult<ResolvedStack>
	resolveStack( const ConfigRegistry& registry, std::span<const std::string_view> presetIds,
				  const PresetLibraryConfig& cfg, Lookup lookup ) {
		if ( presetIds.size() > cfg.maxStackDepth ) {
			return configErr<ResolvedStack>( ConfigError{
				ConfigErrorCode::RangeViolation,
				{},
				"preset_stack",
				0u,
				0u,
				"preset stack size " + std::to_string( presetIds.size() ) + " exceeds max_stack_depth (" +
					std::to_string( cfg.maxStackDepth ) + ")",
			} );
		}

		// Phase 1: Validate every preset ID and (when configured) schema-audit every overlay
		// BEFORE mutating `registry`, guaranteeing zero partial mutation on bad IDs.
		std::vector<PresetManifest> resolved;
		resolved.reserve( presetIds.size() );
		const std::filesystem::path baseDir = resolveBaseEngineConfigDir( registry );
		std::error_code ec;
		const bool canAudit = cfg.auditSchemaOnApply && std::filesystem::is_directory( baseDir, ec );
		detail::BaseConfigCache baseCache{};

		for ( const std::string_view id : presetIds ) {
			const auto found = lookup( id );
			if ( !found ) {
				return configErr<ResolvedStack>( ConfigError{
					ConfigErrorCode::FileNotFound,
					{},
					std::string( id ),
					0u,
					0u,
					"unknown preset id '" + std::string( id ) + "' in preset stack",
				} );
			}
			if ( canAudit ) {
				auto auditRes = found->isCatalogPreset
									? auditCatalogManifestWithCache( *found, baseDir, cfg, baseCache )
									: auditDirectorySchema( found->directory, baseDir, cfg );
				if ( !auditRes )
					return configErr<ResolvedStack>( std::move( auditRes ).error() );
			}
			resolved.push_back( *found );
		}
		return configOk<ResolvedStack>( std::move( resolved ) );
	}

public:
	// Resolve from *this* registry's root, without changing discovery state
	// or the active stack of any other session in the process.
	[[nodiscard]] static ConfigResult<ResolvedStack>
	applyDefaults( ConfigRegistry& registry, std::span<const std::string_view> presetIds ) {
		auto input = PresetLibraryConfig::loadDefaultConfig( registry );
		if ( !input )
			return configErr<ResolvedStack>( std::move( input ).error() );
		const auto& cfg = *input.value();
		const auto root = detail::discoverConfigRoot( registry.rootOverride() ) / cfg.defaultPresetsRelativeDir;
		ResolvedStack catalog;
		if ( !presetIds.empty() ) {
			auto all = discoverIntoVector( root, cfg, registry.fingerprintFunction() );
			if ( !all )
				return configErr<ResolvedStack>( std::move( all ).error() );
			catalog = std::move( all ).value();
		}
		auto stack =
			resolveStack( registry, presetIds, cfg, [&]( std::string_view id ) -> const PresetManifest* {
				for ( const auto& m : catalog )
					if ( m.id == id )
						return &m;
				return nullptr;
			} );
		if ( !stack )
			return stack;
		// Keep the precedence of every directory and catalog even when
		// their fields overlap. Session patches remain above project data.
		auto layers = std::make_shared<std::vector<ConfigPresetLayer>>();
		layers->reserve( stack.value().size() );
		for ( const auto& item : stack.value() ) {
			layers->push_back(
				{ item.id,
				  { item.manifestPath, item.inputFingerprint ? *item.inputFingerprint : std::string{} },
				  item.catalogOverrides } );
		}
		auto previous = registry.replacePresetDefaults( std::move( layers ) );
		const auto status = registry.reloadAllModified();
		if ( !status.errors.empty() ) {
			(void)registry.replacePresetDefaults( std::move( previous ) );
			(void)registry.reloadAllModified();
			return configErr<ResolvedStack>( status.errors.front() );
		}
		return stack;
	}

	// Applies an ordered stack of presets (any mix of directory and catalog presets; later
	// overrides earlier). Fails loudly and rolls back atomically if ANY preset ID is unknown,
	// fails schema audit, or fails strict reload on any loaded subsystem.
	[[nodiscard]] static ConfigResult<size_t> applyStack( ConfigRegistry& registry,
														  std::span<const std::string_view> presetIds ) {
		const PresetLibraryConfig cfg = config();
		auto stack = resolveStack( registry, presetIds, cfg, []( std::string_view id ) { return find( id ); } );
		if ( !stack )
			return configErr<size_t>( std::move( stack ).error() );
		const auto& resolved = stack.value();
		// Pre-merge all catalog patches (including any subsequent directory overlays touching the
		// same module) BEFORE mutating `registry`.
		auto mergedPatchesRes = buildMergedStackPatches( resolved );
		if ( !mergedPatchesRes )
			return configErr<size_t>( std::move( mergedPatchesRes ).error() );
		auto newPatches = std::move( mergedPatchesRes ).value();
		// Phase 2: Apply stack atomically to `registry` in ascending precedence order.
		const auto priorRoots = registry.overrideSearchRoots();
		const auto priorProgrammatic = registry.programmaticOverridesSnapshot();
		const auto priorPatches = snapshotRegistryPatches( registry );

		registry.clearOverrides();
		for ( const auto& manifest : resolved ) {
			if ( !manifest.isCatalogPreset )
				registry.addOverrideSearchRoot( manifest.directory );
		}
		for ( const auto& [modPath, jsonStr] : newPatches )
			registry.setEngineOverrideJson( modPath, jsonStr );

		const ReloadAllSummary summary = registry.reloadAllModified();
		if ( !summary.errors.empty() ) {
			if ( cfg.rollbackOnReloadError )
				restoreRegistryState( registry, priorRoots, priorProgrammatic, priorPatches );
			return configErr<size_t>( summary.errors.front() );
		}

		storeRegistryPatches( registry, std::move( newPatches ) );
		{
			State& s = state();
			std::lock_guard<std::mutex> lock( s.mutex );
			s.activeStack.clear();
			s.activeStack.reserve( resolved.size() );
			for ( const auto& manifest : resolved )
				s.activeStack.push_back( manifest.id );
		}
		return configOk<size_t>( resolved.size() );
	}

	[[nodiscard]] static ConfigResult<size_t> applyStack( ConfigRegistry& registry,
														  std::initializer_list<std::string_view> presetIds ) {
		return applyStack( registry, std::span<const std::string_view>( presetIds.begin(), presetIds.size() ) );
	}

	[[nodiscard]] static ConfigResult<size_t> applyStack( std::span<const std::string_view> presetIds ) {
		return applyStack( defaultRegistry(), presetIds );
	}

	[[nodiscard]] static ConfigResult<size_t> applyStack( std::initializer_list<std::string_view> presetIds ) {
		return applyStack( defaultRegistry(),
						   std::span<const std::string_view>( presetIds.begin(), presetIds.size() ) );
	}

	static ReloadAllSummary resetToDefaults( ConfigRegistry& registry ) {
		registry.clearOverrides();
		const ReloadAllSummary summary = registry.reloadAllModified();
		eraseRegistryPatches( registry );
		{
			State& s = state();
			std::lock_guard<std::mutex> lock( s.mutex );
			s.activeStack.clear();
		}
		return summary;
	}

	static ReloadAllSummary resetToDefaults() { return resetToDefaults( defaultRegistry() ); }

	[[nodiscard]] static std::vector<std::string> activePresetStack() {
		State& s = state();
		std::lock_guard<std::mutex> lock( s.mutex );
		return s.activeStack;
	}
};

} // namespace engine::core
