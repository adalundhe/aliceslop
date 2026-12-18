// ============================================================================
// OrraCliNativeTest.mm — In-Process Native Verification Suite for `orra` CLI
//
// Compiles `Engine/CLI/OrraCli.mm` with ORRA_CLI_LIBRARY_MODE and exercises
// `engine::cli::runOrraCli` / `runOrraCliWithInput` across all 15 native
// Engine subsystem dispatchers, mirrored config round-trip, streaming
// JSON-line protocol (`graph once`), strict RFC 8259 JSON validation, and
// negative error handling — with zero child-process spawning.
//
// Compiles cleanly under -std=c++20 -O2 -Wall -Wextra -Werror -fobjc-arc.
// ============================================================================

#define ORRA_CLI_LIBRARY_MODE
#include "Engine/CLI/OrraCli.mm"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#endif

namespace orra_cli_test {

struct TestCounters {
	int passed = 0;
	int failed = 0;

	void check( bool cond, std::string_view label, std::string_view detail = {} ) {
		if ( cond ) {
			++passed;
		} else {
			++failed;
			std::cerr << "[FAIL] " << label;
			if ( !detail.empty() ) {
				std::cerr << " :: " << detail;
			}
			std::cerr << '\n';
		}
	}
};

struct ScopedTempDir {
	std::filesystem::path path{};

	explicit ScopedTempDir( std::string_view prefix ) {
		std::error_code ec;
		const auto base = std::filesystem::temp_directory_path( ec );
		path = ( ec ? std::filesystem::path( "/tmp" ) : base ) /
			   ( std::string( prefix ) + "_" + std::to_string( static_cast<long long>( ::getpid() ) ) );
		std::filesystem::remove_all( path, ec );
		std::filesystem::create_directories( path, ec );
	}

	~ScopedTempDir() {
		if ( !path.empty() ) {
			std::error_code ec;
			std::filesystem::remove_all( path, ec );
		}
	}

	ScopedTempDir( const ScopedTempDir& ) = delete;
	ScopedTempDir& operator=( const ScopedTempDir& ) = delete;
};

[[nodiscard]] engine::cli::CliCommandResult invokeCli( const std::vector<std::string>& args ) {
	std::vector<const char*> argv;
	argv.reserve( args.size() + 1u );
	argv.push_back( "orra" );
	for ( const auto& a : args ) {
		argv.push_back( a.c_str() );
	}
	engine::cli::CliCommandResult cap{};
	const int rc = engine::cli::runOrraCli( static_cast<int>( argv.size() ), argv.data(), &cap );
	if ( cap.exitCode != rc ) {
		cap.exitCode = rc;
	}
	return cap;
}

[[nodiscard]] engine::cli::CliCommandResult invokeCliWithStdin( const std::vector<std::string>& args,
																std::string_view stdinText ) {
	std::vector<const char*> argv;
	argv.reserve( args.size() + 1u );
	argv.push_back( "orra" );
	for ( const auto& a : args ) {
		argv.push_back( a.c_str() );
	}
	engine::cli::CliCommandResult cap{};
	const int rc =
		engine::cli::runOrraCliWithInput( static_cast<int>( argv.size() ), argv.data(), stdinText, &cap );
	if ( cap.exitCode != rc ) {
		cap.exitCode = rc;
	}
	return cap;
}

[[nodiscard]] std::optional<engine::core::ConfigObject>
expectStrictJson( TestCounters& t, std::string_view label, const engine::cli::CliCommandResult& res,
				  int expectedExitCode ) {
	t.check( res.exitCode == expectedExitCode, std::string( label ) + " exit_code",
			 "expected " + std::to_string( expectedExitCode ) + ", got " + std::to_string( res.exitCode ) +
				 " | stderr=" + res.stderrText + " | stdout=" + res.stdoutText.substr( 0u, 240u ) );
	auto parsed = engine::core::parseConfigJson( res.stdoutText, std::string( label ) );
	t.check( static_cast<bool>( parsed ), std::string( label ) + " strict RFC 8259 JSON",
			 parsed ? std::string{} : ( parsed.error().format() + " | raw=" + res.stdoutText.substr( 0u, 240u ) ) );
	if ( !parsed ) {
		return std::nullopt;
	}
	t.check( parsed.value().isObject(), std::string( label ) + " JSON root is object" );
	if ( !parsed.value().isObject() ) {
		return std::nullopt;
	}
	return parsed.value().asObject().clone();
}

void expectJsonBool( TestCounters& t, std::string_view label, const std::optional<engine::core::ConfigObject>& obj,
					 std::string_view key, bool expected ) {
	if ( !obj.has_value() ) {
		return;
	}
	const auto* v = obj->find( key );
	t.check( v != nullptr && v->isBool() && v->asBool() == expected,
			 std::string( label ) + " json." + std::string( key ) );
}

void expectJsonIntEq( TestCounters& t, std::string_view label, const std::optional<engine::core::ConfigObject>& obj,
					  std::string_view key, int64_t expected ) {
	if ( !obj.has_value() ) {
		return;
	}
	const auto* v = obj->find( key );
	t.check( v != nullptr && v->isInt() && v->asInt() == expected,
			 std::string( label ) + " json." + std::string( key ),
			 ( v != nullptr && v->isInt() ) ? ( "got " + std::to_string( v->asInt() ) ) : "missing or non-int" );
}

void expectJsonIntGe( TestCounters& t, std::string_view label, const std::optional<engine::core::ConfigObject>& obj,
					  std::string_view key, int64_t minVal ) {
	if ( !obj.has_value() ) {
		return;
	}
	const auto* v = obj->find( key );
	t.check( v != nullptr && v->isInt() && v->asInt() >= minVal,
			 std::string( label ) + " json." + std::string( key ) + " >= " + std::to_string( minVal ) );
}

void expectJsonStringEq( TestCounters& t, std::string_view label, const std::optional<engine::core::ConfigObject>& obj,
						 std::string_view key, std::string_view expected ) {
	if ( !obj.has_value() ) {
		return;
	}
	const auto* v = obj->find( key );
	t.check( v != nullptr && v->isString() && v->asString() == expected,
			 std::string( label ) + " json." + std::string( key ),
			 ( v != nullptr && v->isString() ) ? ( "got '" + v->asString() + "'" ) : "missing or non-string" );
}

[[nodiscard]] bool writeSimpleFile( const std::filesystem::path& p, std::string_view content ) {
	std::error_code ec;
	if ( p.has_parent_path() ) {
		std::filesystem::create_directories( p.parent_path(), ec );
	}
	std::ofstream ofs( p, std::ios::binary | std::ios::trunc );
	if ( !ofs ) {
		return false;
	}
	ofs.write( content.data(), static_cast<std::streamsize>( content.size() ) );
	return static_cast<bool>( ofs );
}

int runAllTests() {
	TestCounters t{};
	ScopedTempDir tmp( "orra_cli_native_test" );

	const std::filesystem::path orraRoot = engine::core::detail::discoverConfigRoot( {} );
	t.check( std::filesystem::is_directory( orraRoot / "Engine" / "Config" ), "discover OrraMetal config root",
			 orraRoot.string() );

	// ========================================================================
	// 0. Strict Config Mirror Round-Trip (`Engine/Config/CLI/orra_cli_config.json`)
	// ========================================================================
	{
		engine::core::ConfigRegistry reg( orraRoot );
		auto cfgRes = engine::cli::OrraCliConfig::loadDefaultConfig( reg );
		t.check( static_cast<bool>( cfgRes ), "OrraCliConfig::loadDefaultConfig",
				 cfgRes ? std::string{} : cfgRes.error().format() );
		if ( cfgRes ) {
			const auto& c = *cfgRes.value();
			t.check( c.schemaVersion == 1u, "OrraCliConfig.schemaVersion == 1" );
			t.check( c.defaultOutputFormat == "text", "OrraCliConfig.defaultOutputFormat == text" );
			t.check( !c.enableAnsiColor, "OrraCliConfig.enableAnsiColor == false" );
			t.check( c.defaultRepoRoot == ".", "OrraCliConfig.defaultRepoRoot == ." );
			t.check( c.defaultLockPath == "Saved/OrraMetal/MachineJob.lock", "OrraCliConfig.defaultLockPath" );
			t.check( c.defaultJsonIndent == 2u, "OrraCliConfig.defaultJsonIndent == 2" );
			t.check( c.strictExitCodes, "OrraCliConfig.strictExitCodes == true" );
		}

		// Negative config mirror test: invalid default_output_format must fail strict validation
		const auto badJson = engine::core::parseConfigJson(
			R"({"schema_version":1,"default_output_format":"yaml","enable_ansi_color":false,"default_repo_root":".","default_lock_path":"Saved/x.lock","default_json_indent":2,"strict_exit_codes":true})",
			"<bad_cli_cfg>" );
		t.check( static_cast<bool>( badJson ) && badJson.value().isObject(), "parse bad CLI config fixture" );
		if ( badJson && badJson.value().isObject() ) {
			auto badCfg = engine::cli::OrraCliConfig::fromConfig( badJson.value().asObject(), "<bad_cli_cfg>" );
			t.check( !badCfg, "OrraCliConfig rejects unsupported default_output_format" );
		}
	}

	// ========================================================================
	// Global Flags: --version & --help
	// ========================================================================
	{
		const auto vText = invokeCli( { "--version" } );
		t.check( vText.exitCode == 0 && vText.stdoutText.find( "orra 1.0.0" ) != std::string::npos,
				 "--version text output" );

		const auto vJson = expectStrictJson( t, "--version --json", invokeCli( { "--version", "--json" } ), 0 );
		expectJsonBool( t, "--version --json", vJson, "ok", true );
		expectJsonIntEq( t, "--version --json", vJson, "subcommand_groups", 15 );

		const auto hText = invokeCli( { "--help" } );
		t.check( hText.exitCode == 0 && hText.stdoutText.find( "15 native Engine subsystem groups" ) != std::string::npos,
				 "--help text output" );

		const auto hJson = expectStrictJson( t, "--help --json", invokeCli( { "--help", "--json" } ), 0 );
		expectJsonBool( t, "--help --json", hJson, "ok", true );
		if ( hJson.has_value() ) {
			const auto* cmds = hJson->find( "commands" );
			t.check( cmds != nullptr && cmds->isArray() && cmds->asArray().size() == 15u,
					 "--help --json lists all 15 command groups" );
		}
	}

	// ========================================================================
	// 1..7. EngineGovernance Subcommands
	//       (lint, mirror/boundaries, schema, index, explain, scaffold, doctor)
	// ========================================================================
	{
		// 1. lint
		const std::string cliHeaderPath = ( orraRoot / "Engine" / "CLI" / "OrraCli.h" ).string();
		const auto lintObj = expectStrictJson(
			t, "lint --json", invokeCli( { "lint", "--rule", "objc-leak-in-cpp-header", cliHeaderPath, "--json" } ), 0 );
		expectJsonBool( t, "lint --json", lintObj, "ok", true );
		expectJsonIntEq( t, "lint --json", lintObj, "errors", 0 );

		// 2. mirror & boundaries
		const auto mirrorObj = expectStrictJson( t, "mirror --json", invokeCli( { "mirror", "--json" } ), 0 );
		expectJsonBool( t, "mirror --json", mirrorObj, "ok", true );
		expectJsonIntEq( t, "mirror --json", mirrorObj, "mirror_violations", 0 );
		expectJsonIntEq( t, "mirror --json", mirrorObj, "boundary_violations", 0 );

		const auto bndObj = expectStrictJson( t, "boundaries --json", invokeCli( { "boundaries", "--json" } ), 0 );
		expectJsonBool( t, "boundaries --json", bndObj, "ok", true );
		expectJsonIntEq( t, "boundaries --json", bndObj, "boundary_violations", 0 );

		// 3. schema verify & dry-run generate
		const auto svObj = expectStrictJson( t, "schema verify --json", invokeCli( { "schema", "verify", "--json" } ), 0 );
		expectJsonBool( t, "schema verify --json", svObj, "ok", true );

		const auto sgObj = expectStrictJson(
			t, "schema generate --dry-run --json",
			invokeCli( { "schema", "generate", "--dry-run", "--filter", "CLI", "--json" } ), 0 );
		expectJsonBool( t, "schema generate --dry-run --json", sgObj, "ok", true );
		expectJsonIntGe( t, "schema generate --dry-run --json", sgObj, "schemas_emitted", 1 );

		// 4. index
		const auto idxObj = expectStrictJson( t, "index --json", invokeCli( { "index", "--json" } ), 0 );
		if ( idxObj.has_value() ) {
			t.check( idxObj->find( "summary" ) != nullptr && idxObj->find( "subsystems" ) != nullptr,
					 "index --json contains summary and subsystems" );
		}

		// 5. explain
		const auto expObj =
			expectStrictJson( t, "explain CLI/OrraCli --json", invokeCli( { "explain", "CLI/OrraCli", "--json" } ), 0 );
		expectJsonBool( t, "explain CLI/OrraCli --json", expObj, "ok", true );

		// 6. scaffold (--dry-run so workspace stays untouched)
		const auto scfObj = expectStrictJson(
			t, "scaffold --dry-run --json",
			invokeCli( { "scaffold", "Core/OrraCliSmokeModule", "--metal", "--dry-run", "--json" } ), 0 );
		expectJsonBool( t, "scaffold --dry-run --json", scfObj, "ok", true );
		expectJsonBool( t, "scaffold --dry-run --json", scfObj, "dry_run", true );

		// 7. doctor
		const auto docObj = expectStrictJson( t, "doctor --json", invokeCli( { "doctor", "--json" } ), 0 );
		expectJsonBool( t, "doctor --json", docObj, "ok", true );
		expectJsonIntEq( t, "doctor --json", docObj, "errors", 0 );
	}

	// ========================================================================
	// 8. PresetCatalogEngine (`presets`)
	// ========================================================================
	{
		const auto psObj = expectStrictJson( t, "presets stats --json", invokeCli( { "presets", "stats", "--json" } ), 0 );
		t.check( psObj.has_value(), "presets stats --json returns valid object" );

		const auto plObj = expectStrictJson(
			t, "presets list --limit 5 --json", invokeCli( { "presets", "list", "--limit", "5", "--json" } ), 0 );
		expectJsonBool( t, "presets list --limit 5 --json", plObj, "ok", true );

		const auto pvObj =
			expectStrictJson( t, "presets validate --json", invokeCli( { "presets", "validate", "--json" } ), 0 );
		expectJsonBool( t, "presets validate --json", pvObj, "ok", true );
	}

	// ========================================================================
	// 9. Native C++20 Shader Engine (`shader`)
	// ========================================================================
	{
		const auto cartObj = expectStrictJson(
			t, "shader cartridges --json", invokeCli( { "shader", "cartridges", "--json" } ), 0 );
		expectJsonBool( t, "shader cartridges --json", cartObj, "ok", true );
		expectJsonIntGe( t, "shader cartridges --json", cartObj, "total_catalog_count", 1 );

		const auto compObj =
			expectStrictJson( t, "shader compose --json", invokeCli( { "shader", "compose", "--json" } ), 0 );
		expectJsonBool( t, "shader compose --json", compObj, "ok", true );
		expectJsonBool( t, "shader compose --json", compObj, "energy_conserved", true );

		const auto chkObj =
			expectStrictJson( t, "shader check --json", invokeCli( { "shader", "check", "--json" } ), 0 );
		expectJsonBool( t, "shader check --json", chkObj, "ok", true );

		const auto exObj =
			expectStrictJson( t, "shader exchange --json", invokeCli( { "shader", "exchange", "--json" } ), 0 );
		expectJsonBool( t, "shader exchange --json", exObj, "ok", true );
		expectJsonBool( t, "shader exchange --json", exObj, "four_way_parity_passed", true );

		const auto oslCleanObj =
			expectStrictJson( t, "shader osl-check clean --json", invokeCli( { "shader", "osl-check", "--json" } ), 0 );
		expectJsonBool( t, "shader osl-check clean --json", oslCleanObj, "ok", true );
		expectJsonIntEq( t, "shader osl-check clean --json", oslCleanObj, "checker_violations", 0 );

		// Negative OSL test: nested script node must be caught and rejected (exit 1)
		const std::filesystem::path badOslPath = tmp.path / "nested_osl_graph.json";
		const std::string badOslPayload =
			std::string( "{\"name\":\"BadNested\",\"nodes\":[{\"name\":\"Group\",\"type\":\"ShaderNodeGroup\","
						 "\"children\":[{\"name\":\"BadScript\",\"type\":\"ShaderNode" ) +
			std::string( "Script\"}]}]}" );
		t.check( writeSimpleFile( badOslPath, badOslPayload ), "write negative OSL test fixture" );
		const auto oslBadObj = expectStrictJson(
			t, "shader osl-check negative --json",
			invokeCli( { "shader", "osl-check", badOslPath.string(), "--json" } ), 1 );
		expectJsonBool( t, "shader osl-check negative --json", oslBadObj, "ok", false );
		expectJsonIntGe( t, "shader osl-check negative --json", oslBadObj, "checker_violations", 1 );

		const auto irObj =
			expectStrictJson( t, "shader ir-info --json", invokeCli( { "shader", "ir-info", "--json" } ), 0 );
		expectJsonBool( t, "shader ir-info --json", irObj, "ok", true );
		expectJsonIntGe( t, "shader ir-info --json", irObj, "bytecode_instructions", 1 );
	}

	// ========================================================================
	// 10. Graph Authoring Service (`graph` + JSON-line `once`)
	// ========================================================================
	{
		const auto gChk = expectStrictJson( t, "graph check --json", invokeCli( { "graph", "check", "--json" } ), 0 );
		expectJsonBool( t, "graph check --json", gChk, "ok", true );
		expectJsonStringEq( t, "graph check --json", gChk, "name", "OrraSelfCheck" );

		const auto gComp =
			expectStrictJson( t, "graph compile --json", invokeCli( { "graph", "compile", "--json" } ), 0 );
		expectJsonBool( t, "graph compile --json", gComp, "ok", true );
		expectJsonIntGe( t, "graph compile --json", gComp, "cpp_bytes", 1 );

		const auto gInt =
			expectStrictJson( t, "graph interpret --json", invokeCli( { "graph", "interpret", "--json" } ), 0 );
		expectJsonBool( t, "graph interpret --json", gInt, "ok", true );
		expectJsonIntGe( t, "graph interpret --json", gInt, "sample_count", 1 );

		const auto gList = expectStrictJson( t, "graph list --json", invokeCli( { "graph", "list", "--json" } ), 0 );
		expectJsonBool( t, "graph list --json", gList, "ok", true );

		// JSON-line streaming protocol (`orra graph once`)
		const auto gOnceRes =
			invokeCliWithStdin( { "graph", "once" }, "{\"id\":1,\"command\":\"graph.list\"}\n" );
		const auto gOnceObj = expectStrictJson( t, "graph once JSON-line", gOnceRes, 0 );
		t.check( gOnceObj.has_value() && gOnceObj->find( "ok" ) != nullptr &&
					 ( gOnceObj->find( "ok" )->isObject() ||
					   ( gOnceObj->find( "ok" )->isBool() && gOnceObj->find( "ok" )->asBool() ) ),
				 "graph once JSON-line json.ok" );
	}

	// ========================================================================
	// 11. Decima HTN Compiler & Evaluator (`htn`)
	// ========================================================================
	{
		const auto htnText = invokeCli( { "htn", "check" } );
		t.check( htnText.exitCode == 0 && htnText.stdoutText.find( "OK" ) != std::string::npos,
				 "htn check text output" );

		const auto htnChk = expectStrictJson( t, "htn check --json", invokeCli( { "htn", "check", "--json" } ), 0 );
		expectJsonBool( t, "htn check --json", htnChk, "ok", true );
		expectJsonStringEq( t, "htn check --json", htnChk, "domain", "OrraSelfCheck" );

		const auto htnComp =
			expectStrictJson( t, "htn compile --json", invokeCli( { "htn", "compile", "--json" } ), 0 );
		expectJsonBool( t, "htn compile --json", htnComp, "ok", true );
		expectJsonIntGe( t, "htn compile --json", htnComp, "generated_bytes", 1 );

		const auto htnEval = expectStrictJson( t, "htn eval --json", invokeCli( { "htn", "eval", "--json" } ), 0 );
		expectJsonBool( t, "htn eval --json", htnEval, "ok", true );
		expectJsonIntGe( t, "htn eval --json", htnEval, "plan_steps", 1 );
	}

	// ========================================================================
	// 12. Asset Cooker, 18-Canary Validator & ORR1 Resources
	//     (`cook`, `validate`, `resources`)
	// ========================================================================
	{
		const auto valObj = expectStrictJson(
			t, "validate --run-canaries --json", invokeCli( { "validate", "--run-canaries", "--json" } ), 0 );
		expectJsonBool( t, "validate --run-canaries --json", valObj, "ok", true );
		expectJsonBool( t, "validate --run-canaries --json", valObj, "baseline_valid", true );
		expectJsonIntEq( t, "validate --run-canaries --json", valObj, "total_canaries", 18 );
		expectJsonIntEq( t, "validate --run-canaries --json", valObj, "caught_canaries", 18 );

		const auto resObj = expectStrictJson( t, "resources --json", invokeCli( { "resources", "--json" } ), 0 );
		expectJsonBool( t, "resources --json", resObj, "ok", true );
		expectJsonIntEq( t, "resources --json", resObj, "record_count", 1 );
		expectJsonIntGe( t, "resources --json", resObj, "orr_bytes", 1 );

		const auto cookHelp = invokeCli( { "cook", "--help" } );
		t.check( cookHelp.exitCode == 0, "cook --help exit 0" );
	}

	// ========================================================================
	// 13. Build Infrastructure (`lock`, `provenance`, `bind`, `package`)
	// ========================================================================
	{
		const std::filesystem::path lockFile = tmp.path / "orra_cli_test.lock";
		const auto lockObj = expectStrictJson(
			t, "lock --status --json",
			invokeCli( { "lock", "--status", "--lock", lockFile.string(), "--json" } ), 0 );
		expectJsonBool( t, "lock --status --json", lockObj, "ok", true );
		expectJsonStringEq( t, "lock --status --json", lockObj, "state", "free" );

		const auto provObj =
			expectStrictJson( t, "provenance hash --json", invokeCli( { "provenance", "hash", "--json" } ), 0 );
		expectJsonBool( t, "provenance hash --json", provObj, "ok", true );
		if ( provObj.has_value() ) {
			const auto* sha = provObj->find( "sha256" );
			t.check( sha != nullptr && sha->isString() && sha->asString().size() == 64u,
					 "provenance hash --json 64-hex sha256" );
		}

		const auto bindObj = expectStrictJson( t, "bind --json", invokeCli( { "bind", "--json" } ), 0 );
		expectJsonBool( t, "bind --json", bindObj, "ok", true );
		expectJsonStringEq( t, "bind --json", bindObj, "mode", "config_summary" );

		const std::filesystem::path artSrc = tmp.path / "sample_artifact.txt";
		t.check( writeSimpleFile( artSrc, "orra-native-package-smoke\n" ), "write package artifact fixture" );
		const std::filesystem::path pkgStage = tmp.path / "pkg_stage";
		const std::filesystem::path pkgInstall = tmp.path / "pkg_install";
		const auto pubObj = expectStrictJson(
			t, "package publish --json",
			invokeCli( { "package", "publish", "--package-id", "orra-cli-smoke", "--version-label", "1.0.0",
						 "--staging", pkgStage.string(), "--dir", pkgInstall.string(),
						 "--artifact", "bin/sample.txt=" + artSrc.string(), "--json" } ),
			0 );
		expectJsonBool( t, "package publish --json", pubObj, "ok", true );

		const auto verObj = expectStrictJson(
			t, "package verify --json",
			invokeCli( { "package", "verify", "--dir", pkgInstall.string(), "--json" } ), 0 );
		expectJsonBool( t, "package verify --json", verObj, "ok", true );
		expectJsonIntGe( t, "package verify --json", verObj, "verified_files", 1 );
	}

	// ========================================================================
	// 14. Native DCC Bridge & Live-Sync (`bridge`)
	// ========================================================================
	{
		const std::filesystem::path bridgeDest = tmp.path / "bridge_shims";
		const auto brBlender = expectStrictJson(
			t, "bridge install blender --json",
			invokeCli( { "bridge", "install", "blender", "--dest", bridgeDest.string(), "--json" } ), 0 );
		expectJsonBool( t, "bridge install blender --json", brBlender, "ok", true );
		if ( brBlender.has_value() ) {
			const auto* p = brBlender->find( "installed_path" );
			std::error_code ec;
			t.check( p != nullptr && p->isString() && std::filesystem::is_regular_file( p->asString(), ec ) &&
						 std::filesystem::file_size( p->asString(), ec ) > 0u,
					 "bridge install blender wrote non-empty shim file" );
		}

		const auto brMaya = expectStrictJson(
			t, "bridge install maya --json",
			invokeCli( { "bridge", "install", "maya", "--dest", bridgeDest.string(), "--json" } ), 0 );
		expectJsonBool( t, "bridge install maya --json", brMaya, "ok", true );

		const auto brMayaCpp = expectStrictJson(
			t, "bridge install maya-cpp --json",
			invokeCli( { "bridge", "install", "maya-cpp", "--dest", bridgeDest.string(), "--json" } ), 0 );
		expectJsonBool( t, "bridge install maya-cpp --json", brMayaCpp, "ok", true );

		const auto brOsl =
			expectStrictJson( t, "bridge check-osl --json", invokeCli( { "bridge", "check-osl", "--json" } ), 0 );
		expectJsonBool( t, "bridge check-osl --json", brOsl, "passed", true );

		const std::filesystem::path syncDir = tmp.path / "live_sync_staging";
		const auto brSync = expectStrictJson(
			t, "bridge live-sync --json",
			invokeCli( { "bridge", "live-sync", "--endpoint", syncDir.string(), "--json" } ), 0 );
		expectJsonBool( t, "bridge live-sync --json", brSync, "ok", true );
	}

	// ========================================================================
	// 15. Capture Studio & Native Test Runner (`capture`, `test`)
	// ========================================================================
	{
		const auto cadObj =
			expectStrictJson( t, "capture cadence --json", invokeCli( { "capture", "cadence", "--json" } ), 0 );
		expectJsonBool( t, "capture cadence --json", cadObj, "ok", true );
		expectJsonBool( t, "capture cadence --json", cadObj, "cadence_verified", true );

		const auto motObj = expectStrictJson(
			t, "capture audit-motion --json", invokeCli( { "capture", "audit-motion", "--json" } ), 0 );
		expectJsonBool( t, "capture audit-motion --json", motObj, "ok", true );
		expectJsonIntEq( t, "capture audit-motion --json", motObj, "anomaly_count", 0 );

		const auto prfObj = expectStrictJson(
			t, "capture verify-proof --json", invokeCli( { "capture", "verify-proof", "--json" } ), 0 );
		expectJsonBool( t, "capture verify-proof --json", prfObj, "ok", true );
		expectJsonIntGe( t, "capture verify-proof --json", prfObj, "png_bytes", 1 );
		{
			const auto movie = tmp.path / "trial.mp4";
			const auto root = tmp.path / "recording";
			const auto settings =
				root / "Engine/Config/Diagnostics/capture_proof_and_visual_regression_config.json";
			std::filesystem::create_directories( settings.parent_path() );
			const auto note = "Motion Studio build " + std::string( 64, '1' ) + " shot " + std::string( 64, '2' ) +
							  " take " + std::string( 64, '3' );
			auto frame = engine::diagnostics::CaptureProofVerifier::buildMinimalMp4ProofContainer( note );
			auto save = [&] {
				std::ofstream out( movie, std::ios::binary );
				out.write( reinterpret_cast<const char*>( frame.data() ), std::streamsize( frame.size() ) );
				t.check( out.good(), "write capture proof fixture" );
			};
			save();
			const char* name = "ORRA_CONFIG_OVERRIDES";
			const char* env = std::getenv( name );
			const std::string prior = env ? env : "";
			const bool hadEnv = env != nullptr;
			::setenv( name, root.c_str(), 1 );
			auto proof = [&] { return invokeCli( { "capture", "verify-proof", "--mp4", movie.string(), "--json" } ); };
			std::ofstream( settings ) << R"({"receipt_product_prefix":"Motion Studio"})";
			const auto got = expectStrictJson( t, "capture movie receipt", proof(), 0 );
			expectJsonStringEq( t, "movie receipt", got, "build_digest", std::string( 64, '1' ) );
			expectJsonStringEq( t, "movie receipt", got, "shot_digest", std::string( 64, '2' ) );
			expectJsonStringEq( t, "movie receipt", got, "take_digest", std::string( 64, '3' ) );
			t.check( invokeCli( { "capture", "verify-proof", "--mp4", movie.string(), "--receipt", note } ).exitCode ==
						 2, "capture rejects competing receipt" );
			std::ofstream( settings ) << R"({"receipt_product_prefix":"Different"})";
			t.check( proof().exitCode == 1, "capture rejects wrong application name" );
			std::ofstream( settings ) << R"({"receipt_product_prefix":"Motion Studio"})";
			frame.pop_back();
			save();
			t.check( proof().exitCode == 1, "capture rejects incomplete movie" );
			if ( hadEnv )
				::setenv( name, prior.c_str(), 1 );
			else
				::unsetenv( name );
		}

		const auto srvObj =
			expectStrictJson( t, "capture survey --json", invokeCli( { "capture", "survey", "--json" } ), 0 );
		expectJsonBool( t, "capture survey --json", srvObj, "ok", true );
		expectJsonIntEq( t, "capture survey --json", srvObj, "vertex_bytes", 64 );

		const auto bakeObj = expectStrictJson(
			t, "capture bake --json",
			invokeCli( { "capture", "bake", "--kind", "micro-pore", "--width", "16", "--height", "16", "--json" } ),
			0 );
		expectJsonBool( t, "capture bake --json", bakeObj, "ok", true );
		expectJsonBool( t, "capture bake --json", bakeObj, "all_finite", true );
		expectJsonBool( t, "capture bake --json", bakeObj, "seam_passed", true );

		const auto testHelp = invokeCli( { "test", "--help" } );
		t.check( testHelp.exitCode == 0 && testHelp.stdoutText.find( "orra test" ) != std::string::npos,
				 "test --help output" );

		const std::filesystem::path junitFile = tmp.path / "orra_cli_junit.xml";
		const auto testRunObj = expectStrictJson(
			t, "test run --json", invokeCli( { "test", "run", "--junit", junitFile.string(), "--json" } ), 0 );
		expectJsonBool( t, "test run --json", testRunObj, "ok", true );
		expectJsonIntEq( t, "test run --json", testRunObj, "passed", 1 );
		std::error_code ec;
		t.check( std::filesystem::is_regular_file( junitFile, ec ) && std::filesystem::file_size( junitFile, ec ) > 0u,
				 "test run wrote non-empty JUnit XML file" );
	}

	// ========================================================================
	// Negative Error Handling (Invalid Subcommand & Invalid Global Flag)
	// ========================================================================
	{
		const auto badSubRes = invokeCli( { "nonexistent-subcommand", "--json" } );
		const auto badSubObj = expectStrictJson( t, "invalid subcommand --json", badSubRes, 2 );
		expectJsonBool( t, "invalid subcommand --json", badSubObj, "ok", false );
		t.check( !badSubRes.stderrText.empty(), "invalid subcommand writes diagnostic to stderr" );

		const auto badOptRes = invokeCli( { "--no-such-global-flag", "--json" } );
		const auto badOptObj = expectStrictJson( t, "invalid global option --json", badOptRes, 2 );
		expectJsonBool( t, "invalid global option --json", badOptObj, "ok", false );
		t.check( !badOptRes.stderrText.empty(), "invalid global option writes diagnostic to stderr" );

		const auto badBridgeRes = invokeCli( { "bridge", "install", "unknown-dcc", "--dest", tmp.path.string(), "--json" } );
		const auto badBridgeObj = expectStrictJson( t, "invalid bridge target --json", badBridgeRes, 2 );
		expectJsonBool( t, "invalid bridge target --json", badBridgeObj, "ok", false );
	}

	std::cout << "OrraCliNativeTest: " << t.passed << " passed, " << t.failed << " failed\n";
	return ( t.failed == 0 ) ? 0 : 1;
}

} // namespace orra_cli_test

int main() {
#ifdef __OBJC__
	@autoreleasepool {
		return orra_cli_test::runAllTests();
	}
#else
	return orra_cli_test::runAllTests();
#endif
}
