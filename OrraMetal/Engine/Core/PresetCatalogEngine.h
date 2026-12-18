#pragma once
#ifndef ORRA_ENGINE_CORE_PRESET_CATALOG_ENGINE_H_INCLUDED
#define ORRA_ENGINE_CORE_PRESET_CATALOG_ENGINE_H_INCLUDED

// Pure C++20 trivially-copyable PODs, enums, ABI constants, and constexpr name
// helpers for OrraMetal's Native Preset Catalog Engine (`engine::core::presets`).
//
// Zero external dependencies, zero Objective-C/Metal coupling, 100% Engine-generic.
// Compiles cleanly under pure C++20 (-std=c++20 -Wall -Wextra -Werror).

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace engine {
namespace core {
namespace presets {

inline constexpr uint32_t kPresetCatalogEngineSchemaVersion = 1u;
inline constexpr uint32_t kMaxPresetCatalogJsonDepth = 128u;
inline constexpr uint32_t kComposeAxisCount = 7u;
inline constexpr uint32_t kStackLayerCount = 5u;

enum class PresetSourceKind : uint8_t {
	Directory = 0u,
	Catalog = 1u,
};

[[nodiscard]] constexpr std::string_view presetSourceKindName( PresetSourceKind kind ) noexcept {
	switch ( kind ) {
		case PresetSourceKind::Directory:
			return "directory";
		case PresetSourceKind::Catalog:
			return "catalog";
	}
	return "unknown";
}

enum class PresetStackLayer : uint8_t {
	Custom = 0u,
	PerformanceHardware = 1u,
	GenreGameplay = 2u,
	LookDevArtDirection = 3u,
	AuthoringWorkflow = 4u,
	SubsystemOverride = 5u,
};

[[nodiscard]] constexpr std::string_view presetStackLayerLabel( uint32_t layer ) noexcept {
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

enum class PresetValidationCode : uint8_t {
	ParseError = 0u,
	BaseParseError = 1u,
	MissingRequiredKey = 2u,
	TypeMismatch = 3u,
	RangeViolation = 4u,
	UnknownKey = 5u,
	SchemaVersionMismatch = 6u,
	DuplicatePresetId = 7u,
	DuplicateEntry = 8u,
	DuplicateOverridesSignature = 9u,
	MissingBaseConfig = 10u,
	FileNotFound = 11u,
	UndeclaredOverlay = 12u,
	UnexpectedJsonFile = 13u,
	EmptyPreset = 14u,
	MaxDepthExceeded = 15u,
};

[[nodiscard]] constexpr std::string_view presetValidationCodeName( PresetValidationCode code ) noexcept {
	switch ( code ) {
		case PresetValidationCode::ParseError:
			return "ParseError";
		case PresetValidationCode::BaseParseError:
			return "BaseParseError";
		case PresetValidationCode::MissingRequiredKey:
			return "MissingRequiredKey";
		case PresetValidationCode::TypeMismatch:
			return "TypeMismatch";
		case PresetValidationCode::RangeViolation:
			return "RangeViolation";
		case PresetValidationCode::UnknownKey:
			return "UnknownKey";
		case PresetValidationCode::SchemaVersionMismatch:
			return "SchemaVersionMismatch";
		case PresetValidationCode::DuplicatePresetId:
			return "DuplicatePresetId";
		case PresetValidationCode::DuplicateEntry:
			return "DuplicateEntry";
		case PresetValidationCode::DuplicateOverridesSignature:
			return "DuplicateOverridesSignature";
		case PresetValidationCode::MissingBaseConfig:
			return "MissingBaseConfig";
		case PresetValidationCode::FileNotFound:
			return "FileNotFound";
		case PresetValidationCode::UndeclaredOverlay:
			return "UndeclaredOverlay";
		case PresetValidationCode::UnexpectedJsonFile:
			return "UnexpectedJsonFile";
		case PresetValidationCode::EmptyPreset:
			return "EmptyPreset";
		case PresetValidationCode::MaxDepthExceeded:
			return "MaxDepthExceeded";
	}
	return "Unknown";
}

enum class PresetLeafDiffKind : uint8_t {
	OnlyInA = 0u,
	OnlyInB = 1u,
	Changed = 2u,
	Identical = 3u,
};

[[nodiscard]] constexpr std::string_view presetLeafDiffKindName( PresetLeafDiffKind kind ) noexcept {
	switch ( kind ) {
		case PresetLeafDiffKind::OnlyInA:
			return "only_in_a";
		case PresetLeafDiffKind::OnlyInB:
			return "only_in_b";
		case PresetLeafDiffKind::Changed:
			return "changed";
		case PresetLeafDiffKind::Identical:
			return "identical";
	}
	return "unknown";
}

enum class ComposeAxis : uint8_t {
	Perf = 0u,
	Genre = 1u,
	Camera = 2u,
	Color = 3u,
	Lighting = 4u,
	World = 5u,
	Authoring = 6u,
};

[[nodiscard]] constexpr std::string_view composeAxisName( ComposeAxis axis ) noexcept {
	switch ( axis ) {
		case ComposeAxis::Perf:
			return "perf";
		case ComposeAxis::Genre:
			return "genre";
		case ComposeAxis::Camera:
			return "camera";
		case ComposeAxis::Color:
			return "color";
		case ComposeAxis::Lighting:
			return "lighting";
		case ComposeAxis::World:
			return "world";
		case ComposeAxis::Authoring:
			return "authoring";
	}
	return "unknown";
}

struct PresetValidationCountsPod {
	uint64_t totalPresets = 0u;
	uint64_t directoryPresets = 0u;
	uint64_t catalogFiles = 0u;
	uint64_t catalogPresets = 0u;
	uint64_t overlaysValidated = 0u;
	uint64_t leafKeysValidated = 0u;
	uint64_t errorCount = 0u;
	double elapsedMs = 0.0;
};
static_assert( std::is_trivially_copyable_v<PresetValidationCountsPod>,
			   "PresetValidationCountsPod must be trivially copyable" );

struct PresetCatalogCountsPod {
	uint64_t totalPresets = 0u;
	uint64_t matchedPresets = 0u;
	uint64_t directoryPresets = 0u;
	uint64_t catalogPresets = 0u;
	uint64_t catalogFiles = 0u;
	uint64_t uniqueModulesTouched = 0u;
	uint64_t catalogLeafOverrides = 0u;
	double loadTimeMs = 0.0;
};
static_assert( std::is_trivially_copyable_v<PresetCatalogCountsPod>,
			   "PresetCatalogCountsPod must be trivially copyable" );

} // namespace presets
} // namespace core
} // namespace engine

#endif // ORRA_ENGINE_CORE_PRESET_CATALOG_ENGINE_H_INCLUDED
