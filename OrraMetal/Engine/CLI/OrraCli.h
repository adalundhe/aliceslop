#pragma once
#ifndef ORRA_ENGINE_CLI_ORRA_CLI_H_INCLUDED
#define ORRA_ENGINE_CLI_ORRA_CLI_H_INCLUDED

// ============================================================================
// OrraCli.h — Unified Native C++20 Engine CLI Contracts & Mirrored Config
//
// Strictly pure C++20 (zero Objective-C syntax, zero external third-party
// libraries, zero project/game-layer references).
//
// Mirrors:
//   OrraMetal/Engine/Config/CLI/orra_cli_config.json
// ============================================================================

#include "Engine/Core/Config.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace engine::cli {

inline constexpr uint32_t kOrraCliSchemaVersion = 1u;
inline constexpr std::string_view kOrraCliVersion = "1.0.0";
inline constexpr uint32_t kOrraCliSubcommandGroupCount = 15u;

// ============================================================================
// Strict Mirrored CLI Configuration (`Engine/Config/CLI/orra_cli_config.json`)
// ============================================================================

struct OrraCliConfig {
	uint32_t schemaVersion = kOrraCliSchemaVersion;
	std::string defaultOutputFormat = "text";
	bool enableAnsiColor = false;
	std::string defaultRepoRoot = ".";
	std::string defaultLockPath = "Saved/OrraMetal/MachineJob.lock";
	uint32_t defaultJsonIndent = 2u;
	bool strictExitCodes = true;

	[[nodiscard]] bool operator==( const OrraCliConfig& ) const = default;

	[[nodiscard]] static engine::core::ConfigResult<OrraCliConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		OrraCliConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.defaultOutputFormat = r.requireString( "default_output_format", false );
		if ( r.ok() && cfg.defaultOutputFormat != "text" && cfg.defaultOutputFormat != "json" ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_output_format",
					"expected one of: text, json" );
		}
		cfg.enableAnsiColor = r.requireBool( "enable_ansi_color" );
		cfg.defaultRepoRoot = r.requireString( "default_repo_root", false );
		cfg.defaultLockPath = r.requireString( "default_lock_path", false );
		cfg.defaultJsonIndent = r.requireUint( "default_json_indent", 0u, 8u );
		cfg.strictExitCodes = r.requireBool( "strict_exit_codes" );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<OrraCliConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<OrraCliConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OrraCliConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OrraCliConfig>( "CLI/OrraCli" );
	}

	[[nodiscard]] static engine::core::ConfigResult<OrraCliConfig>
	loadEngineDefault( const std::filesystem::path& explicitRoot = {} ) {
		engine::core::ConfigRegistry registry( explicitRoot );
		auto loaded = loadDefaultConfig( registry );
		if ( !loaded ) {
			return engine::core::configErr<OrraCliConfig>( std::move( loaded ).error() );
		}
		return engine::core::configOk<OrraCliConfig>( *loaded.value() );
	}
};

// ============================================================================
// In-Process Command Result & Dispatch Context
// ============================================================================

struct CliCommandResult {
	int exitCode = 0;
	std::string stdoutText{};
	std::string stderrText{};
};

struct CliDispatchContext {
	std::filesystem::path repoRoot{};
	std::filesystem::path orraRoot{};
	bool jsonOutput = false;
	bool captureOutput = false;
	OrraCliConfig config{};
	std::optional<std::string> stdinOverride{};
};

// ============================================================================
// Native Unified CLI Entry Points (In-Process & Standalone Binary)
// ============================================================================

// Executes one native `orra` CLI invocation. When `capture` is non-null, all
// stdout and stderr output is written into `*capture` instead of std::cout /
// std::cerr, enabling zero-spawn in-process unit testing across all 15
// native Engine subsystem dispatchers.
[[nodiscard]] int runOrraCli( int argc, const char* const* argv, CliCommandResult* capture = nullptr );

// Same as `runOrraCli`, additionally feeding `stdinText` as standard input
// for streaming subcommands such as `orra graph once` and `orra graph serve`.
[[nodiscard]] int runOrraCliWithInput( int argc, const char* const* argv, std::string_view stdinText,
									   CliCommandResult* capture = nullptr );

} // namespace engine::cli

#endif // ORRA_ENGINE_CLI_ORRA_CLI_H_INCLUDED
